#include "dgc/composition/BackdropController.hpp"
#include "dgc/utilities/HResult.hpp"
#include "dgc/utilities/Logger.hpp"

#include <dwmapi.h>

namespace dgc {

namespace {

enum class AccentState : int {
    Disabled = 0,
    EnableGradient = 1,
    EnableTransparentGradient = 2,
    EnableBlurBehind = 3,
    EnableAcrylicBlurBehind = 4,
    InvalidState = 5
};

struct AccentPolicy {
    AccentState accentState;
    DWORD accentFlags;
    DWORD gradientColor;  // ABGR
    DWORD animationId;
};

struct WindowCompositionAttribData {
    int attrib;
    void* pvData;
    SIZE_T cbData;
};

constexpr int kWcaAccentPolicy = 19;
using SetWindowCompositionAttributeFn = BOOL(WINAPI*)(HWND, WindowCompositionAttribData*);

constexpr DWMWINDOWATTRIBUTE kAttrUseImmersiveDarkMode = static_cast<DWMWINDOWATTRIBUTE>(20);
constexpr DWMWINDOWATTRIBUTE kAttrWindowCornerPreference = static_cast<DWMWINDOWATTRIBUTE>(33);
constexpr DWMWINDOWATTRIBUTE kAttrBorderColor = static_cast<DWMWINDOWATTRIBUTE>(34);
constexpr DWMWINDOWATTRIBUTE kAttrSystemBackdropType = static_cast<DWMWINDOWATTRIBUTE>(38);
constexpr COLORREF kDwmColorNone = 0xFFFFFFFEu;

}  // namespace

const wchar_t* BackdropController::ModeToDisplayName(BackdropMode mode) noexcept {
    switch (mode) {
        case BackdropMode::Acrylic:          return L"Acrylic";
        case BackdropMode::Mica:             return L"Mica";
        case BackdropMode::MicaAlt:          return L"Mica Alt";
        case BackdropMode::Direct2DFallback: return L"Direct2D Glass";
        case BackdropMode::LiquidGlass:      return L"Liquid Glass";
    }
    return L"Direct2D Glass";
}

BackdropMode BackdropController::NextMode(BackdropMode current) noexcept {
    switch (current) {
        case BackdropMode::Acrylic:          return BackdropMode::Mica;
        case BackdropMode::Mica:             return BackdropMode::MicaAlt;
        case BackdropMode::MicaAlt:          return BackdropMode::Direct2DFallback;
        case BackdropMode::Direct2DFallback: return BackdropMode::LiquidGlass;
        case BackdropMode::LiquidGlass:      return BackdropMode::Acrylic;
    }
    return BackdropMode::Acrylic;
}

BackdropStatus BackdropController::Apply(HWND hwnd, BackdropMode mode, bool darkMode, bool liquidGlassUsesSystemBackdrop) {
    BackdropStatus status{};
    status.requestedMode = mode;

    if (!hwnd || !::IsWindow(hwnd)) {
        status.lastHResult = E_INVALIDARG;
        return status;
    }

    const WindowsVersionInfo ver = QueryWindowsVersion();
    const bool wantsSystemBackdrop =
        (mode == BackdropMode::Acrylic || mode == BackdropMode::Mica || mode == BackdropMode::MicaAlt) ||
        (mode == BackdropMode::LiquidGlass && liquidGlassUsesSystemBackdrop);

    // Suppress DWM's default 1px rectangular/window border color in all modes so our
    // Direct2D specular glass rim is the sole clean outline without duplicate borders.
    if (ver.SupportsDwmRoundedCorners()) {
        const COLORREF noBorder = kDwmColorNone;
        ::DwmSetWindowAttribute(hwnd, kAttrBorderColor, &noBorder, sizeof(noBorder));
    }

    if (!wantsSystemBackdrop) {
        // Direct2D Glass & per-pixel-alpha Liquid Glass:
        // Disable DWM frame extension and DWM corner rounding so DWM does NOT draw an
        // outer rectangular/8px box border around the HWND bounds outside the inset shadow.
        const MARGINS zeroMargins{0, 0, 0, 0};
        ::DwmExtendFrameIntoClientArea(hwnd, &zeroMargins);

        if (ver.SupportsDwmRoundedCorners()) {
            const DWM_WINDOW_CORNER_PREFERENCE noRound = DWMWCP_DONOTROUND;
            ::DwmSetWindowAttribute(hwnd, kAttrWindowCornerPreference, &noRound, sizeof(noRound));
        }
        if (ver.SupportsDwmSystemBackdrop()) {
            const DWM_SYSTEMBACKDROP_TYPE noneType = DWMSBT_NONE;
            ::DwmSetWindowAttribute(hwnd, kAttrSystemBackdropType, &noneType, sizeof(noneType));
        }
        ClearWindows10Accent(hwnd);
        status.effectiveMode = mode;
        status.systemBackdropApplied = false;
        status.dwmRoundedCornersApplied = false;
        status.lastHResult = S_OK;
        return status;
    }

    // System backdrop modes (Acrylic / Mica / Mica Alt / Hybrid Liquid Glass)
    const MARGINS extendAll{-1, -1, -1, -1};
    ::DwmExtendFrameIntoClientArea(hwnd, &extendAll);

    if (ver.SupportsDwmRoundedCorners()) {
        const DWM_WINDOW_CORNER_PREFERENCE cornerPref = DWMWCP_ROUND;
        const HRESULT cornerHr = ::DwmSetWindowAttribute(
            hwnd,
            kAttrWindowCornerPreference,
            &cornerPref,
            sizeof(cornerPref));
        status.dwmRoundedCornersApplied = SUCCEEDED(cornerHr);
    }

    const BackdropMode systemTarget = (mode == BackdropMode::LiquidGlass) ? BackdropMode::Acrylic : mode;

    if (ver.SupportsDwmSystemBackdrop()) {
        ClearWindows10Accent(hwnd);
        const HRESULT hr = ApplyWindows11Backdrop(hwnd, systemTarget, darkMode);
        status.lastHResult = hr;
        if (SUCCEEDED(hr)) {
            status.effectiveMode = mode;
            status.systemBackdropApplied = true;
            return status;
        }
        Logger::Instance().Warn(
            L"Backdrop",
            L"DWMWA_SYSTEMBACKDROP_TYPE failed (" + FormatHResult(hr) + L"), falling back to Direct2D glass");
    } else if (systemTarget == BackdropMode::Acrylic && ver.SupportsAccentAcrylic()) {
        if (ApplyWindows10Acrylic(hwnd)) {
            status.effectiveMode = mode;
            status.systemBackdropApplied = true;
            status.lastHResult = S_OK;
            return status;
        }
        Logger::Instance().Warn(L"Backdrop", L"Windows 10 SetWindowCompositionAttribute failed; using Direct2D fallback");
    } else {
        Logger::Instance().Info(L"Backdrop", L"Requested mode not supported on " + ver.ToString() + L"; using Direct2D fallback");
    }

    // Fallback: restore non-extended margins and disable DWM box rounding
    const MARGINS zeroMargins{0, 0, 0, 0};
    ::DwmExtendFrameIntoClientArea(hwnd, &zeroMargins);
    if (ver.SupportsDwmRoundedCorners()) {
        const DWM_WINDOW_CORNER_PREFERENCE noRound = DWMWCP_DONOTROUND;
        ::DwmSetWindowAttribute(hwnd, kAttrWindowCornerPreference, &noRound, sizeof(noRound));
    }
    status.effectiveMode = (mode == BackdropMode::LiquidGlass) ? BackdropMode::LiquidGlass : BackdropMode::Direct2DFallback;
    status.systemBackdropApplied = false;
    status.dwmRoundedCornersApplied = false;
    return status;
}

HRESULT BackdropController::ApplyWindows11Backdrop(HWND hwnd, BackdropMode mode, bool darkMode) {
    const BOOL useDark = darkMode ? TRUE : FALSE;
    ::DwmSetWindowAttribute(hwnd, kAttrUseImmersiveDarkMode, &useDark, sizeof(useDark));

    DWM_SYSTEMBACKDROP_TYPE dwmType = DWMSBT_TRANSIENTWINDOW;
    switch (mode) {
        case BackdropMode::Acrylic:          dwmType = DWMSBT_TRANSIENTWINDOW; break;
        case BackdropMode::Mica:             dwmType = DWMSBT_MAINWINDOW; break;
        case BackdropMode::MicaAlt:          dwmType = DWMSBT_TABBEDWINDOW; break;
        case BackdropMode::Direct2DFallback:
        case BackdropMode::LiquidGlass:      dwmType = DWMSBT_NONE; break;
    }

    return ::DwmSetWindowAttribute(hwnd, kAttrSystemBackdropType, &dwmType, sizeof(dwmType));
}

bool BackdropController::ApplyWindows10Acrylic(HWND hwnd) {
    const HMODULE user32 = ::GetModuleHandleW(L"user32.dll");
    if (!user32) {
        return false;
    }
    auto fn = reinterpret_cast<SetWindowCompositionAttributeFn>(
        reinterpret_cast<void*>(::GetProcAddress(user32, "SetWindowCompositionAttribute")));
    if (!fn) {
        return false;
    }

    AccentPolicy policy{};
    policy.accentState = AccentState::EnableAcrylicBlurBehind;
    policy.accentFlags = 2;
    policy.gradientColor = 0x661C1014;

    WindowCompositionAttribData data{};
    data.attrib = kWcaAccentPolicy;
    data.pvData = &policy;
    data.cbData = sizeof(policy);
    return fn(hwnd, &data) != FALSE;
}

void BackdropController::ClearWindows10Accent(HWND hwnd) {
    const HMODULE user32 = ::GetModuleHandleW(L"user32.dll");
    if (!user32) {
        return;
    }
    auto fn = reinterpret_cast<SetWindowCompositionAttributeFn>(
        reinterpret_cast<void*>(::GetProcAddress(user32, "SetWindowCompositionAttribute")));
    if (!fn) {
        return;
    }

    AccentPolicy policy{};
    policy.accentState = AccentState::Disabled;
    WindowCompositionAttribData data{};
    data.attrib = kWcaAccentPolicy;
    data.pvData = &policy;
    data.cbData = sizeof(policy);
    fn(hwnd, &data);
}

}  // namespace dgc
