#include "dgc/window/FloatingWindow.hpp"
#include "dgc/system/TrayIcon.hpp"
#include "dgc/utilities/HResult.hpp"
#include "dgc/utilities/Logger.hpp"

#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <string>

namespace dgc {

namespace {

enum ContextCmd : UINT {
    CtxGoToday = 2001,
    CtxTogglePrimary = 2002,
    CtxFirstDaySun = 2003,
    CtxFirstDayMon = 2004,
    CtxFirstDaySat = 2005,
    CtxToggleNumerals = 2006,
    CtxToggleQuickControls = 2007,
    CtxSizeCompact = 2010,
    CtxSizeStandard = 2011,
    CtxSizeExpanded = 2012
};

float QueryWindowDpi(HWND hwnd) noexcept {
    using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
    static const auto getDpiForWindow = reinterpret_cast<GetDpiForWindowFn>(
        reinterpret_cast<void*>(::GetProcAddress(::GetModuleHandleW(L"user32.dll"), "GetDpiForWindow")));
    if (getDpiForWindow && hwnd) {
        const UINT dpi = getDpiForWindow(hwnd);
        if (dpi > 0) {
            return static_cast<float>(dpi);
        }
    }
    const HDC hdc = ::GetDC(hwnd);
    const int dpiX = hdc ? ::GetDeviceCaps(hdc, LOGPIXELSX) : 96;
    if (hdc) {
        ::ReleaseDC(hwnd, hdc);
    }
    return dpiX > 0 ? static_cast<float>(dpiX) : 96.0f;
}

}  // namespace

FloatingWindow::~FloatingWindow() {
    Destroy();
}

bool FloatingWindow::Create(HINSTANCE hInstance, const WindowConfig& config) {
    if (hwnd_) {
        return true;
    }

    hInstance_ = hInstance;
    config_ = config;
    appearance_ = config.initialAppearance;
    appearance_.backdropMode = config.backdropMode;
    osVersion_ = QueryWindowsVersion();
    taskbarCreatedMsg_ = ::RegisterWindowMessageW(L"TaskbarCreated");
    SyncEngineWithAppearance();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &FloatingWindow::WindowProcSetup;
    wc.hInstance = hInstance_;
    wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kWindowClassName;

    if (!::GetClassInfoExW(hInstance_, kWindowClassName, &wc)) {
        if (!::RegisterClassExW(&wc)) {
            Logger::Instance().Error(L"Window", L"RegisterClassExW failed: " + FormatHResult(HRESULT_FROM_WIN32(::GetLastError())));
            return false;
        }
    }

    DWORD exStyle = 0;
    if (config_.useNoRedirectionBitmap) {
        exStyle |= WS_EX_NOREDIRECTIONBITMAP;
    }
    if (config_.alwaysOnTop) {
        exStyle |= WS_EX_TOPMOST;
    }
    if (!config_.showInTaskbar) {
        exStyle |= WS_EX_TOOLWINDOW;
    }

    int initX = config_.x;
    int initY = config_.y;
    const int initW = std::max(200, config_.widthDip);
    const int initH = std::max(200, config_.heightDip);

    if (initX == CW_USEDEFAULT || initY == CW_USEDEFAULT) {
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        const HMONITOR primary = ::MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
        if (::GetMonitorInfoW(primary, &mi)) {
            initX = mi.rcWork.right - initW - 28;
            initY = mi.rcWork.bottom - initH - 28;
        } else {
            initX = 100;
            initY = 100;
        }
    }

    hwnd_ = ::CreateWindowExW(
        exStyle,
        kWindowClassName,
        L"Dual Glass Calendar",
        WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        initX,
        initY,
        initW,
        initH,
        nullptr,
        nullptr,
        hInstance_,
        this);

    if (!hwnd_) {
        Logger::Instance().Error(L"Window", L"CreateWindowExW failed: " + FormatHResult(HRESULT_FROM_WIN32(::GetLastError())));
        return false;
    }

    dpi_ = QueryWindowDpi(hwnd_);

    const int scaledW = DipToPx(config_.widthDip);
    const int scaledH = DipToPx(config_.heightDip);
    if (config_.x == CW_USEDEFAULT || config_.y == CW_USEDEFAULT) {
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        const HMONITOR mon = ::MonitorFromWindow(hwnd_, MONITOR_DEFAULTTOPRIMARY);
        if (::GetMonitorInfoW(mon, &mi)) {
            const int margin = DipToPx(24);
            initX = mi.rcWork.right - scaledW - margin;
            initY = mi.rcWork.bottom - scaledH - margin;
        }
    }
    ::SetWindowPos(hwnd_, nullptr, initX, initY, scaledW, scaledH, SWP_NOZORDER | SWP_NOACTIVATE);
    EnsureVisibleOnAnyMonitor();
    UpdateSizeFromWindow();

    if (!InitializeGraphics()) {
        Logger::Instance().Error(L"Window", L"InitializeGraphics failed");
        Destroy();
        return false;
    }

    ApplyActiveBackdrop(true);
    UpdateWindowRegion();
    Logger::Instance().Info(
        L"Window",
        std::wstring(L"Window created. Effective backdrop: ") +
            BackdropController::ModeToDisplayName(backdropStatus_.effectiveMode));

    return true;
}

void FloatingWindow::Destroy() {
    backdropSampler_.Shutdown();
    calendarRenderer_.InvalidateDeviceResources();
    calendarRenderer_.InvalidateTextCache();
    fontManager_.Shutdown();
    composition_.Shutdown();
    graphics_.Shutdown();
    if (hwnd_) {
        ::DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

void FloatingWindow::Show() {
    if (!hwnd_) {
        return;
    }
    calendarEngine_.RefreshToday();
    EnsureVisibleOnAnyMonitor();
    if (appearance_.backdropMode == BackdropMode::LiquidGlass) {
        ApplyActiveBackdrop(true);
    }
    ::ShowWindow(hwnd_, SW_SHOW);
    ::SetForegroundWindow(hwnd_);
    InvalidateRender();
}

void FloatingWindow::Hide() {
    if (!hwnd_) {
        return;
    }
    ::ShowWindow(hwnd_, SW_HIDE);
    backdropSampler_.Shutdown();
    calendarRenderer_.InvalidateDeviceResources();
    graphics_.TrimMemory();
}

bool FloatingWindow::IsVisible() const noexcept {
    return hwnd_ != nullptr && ::IsWindowVisible(hwnd_) != FALSE;
}

void FloatingWindow::SetAlwaysOnTop(bool enable) {
    config_.alwaysOnTop = enable;
    if (hwnd_) {
        ::SetWindowPos(
            hwnd_,
            enable ? HWND_TOPMOST : HWND_NOTOPMOST,
            0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        InvalidateRender();
        if (onSettingsChanged_) onSettingsChanged_();
    }
}

void FloatingWindow::SetPositionLocked(bool locked) {
    config_.positionLocked = locked;
    InvalidateRender();
    if (onSettingsChanged_) onSettingsChanged_();
}

void FloatingWindow::SetShowInTaskbar(bool show) {
    config_.showInTaskbar = show;
    if (!hwnd_) {
        return;
    }
    const bool wasVisible = IsVisible();
    if (wasVisible) {
        ::ShowWindow(hwnd_, SW_HIDE);
    }
    LONG_PTR exStyle = ::GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
    if (show) {
        exStyle &= ~WS_EX_TOOLWINDOW;
        exStyle |= WS_EX_APPWINDOW;
    } else {
        exStyle &= ~WS_EX_APPWINDOW;
        exStyle |= WS_EX_TOOLWINDOW;
    }
    ::SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, exStyle);
    ::SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    if (wasVisible) {
        ::ShowWindow(hwnd_, SW_SHOW);
    }
    if (onSettingsChanged_) onSettingsChanged_();
}

void FloatingWindow::SetBackdropMode(BackdropMode mode) {
    config_.backdropMode = mode;
    appearance_.backdropMode = mode;
    if (hwnd_) {
        ApplyActiveBackdrop(true);
        UpdateWindowRegion();
        InvalidateRender();
        if (onSettingsChanged_) onSettingsChanged_();
    }
}

void FloatingWindow::SetAppearance(const GlassAppearance& appearance) {
    const bool backdropChanged = (appearance_.backdropMode != appearance.backdropMode);
    const bool radiusChanged = (std::abs(appearance_.cornerRadiusDip - appearance.cornerRadiusDip) > 0.2f);
    appearance_ = appearance;
    config_.backdropMode = appearance_.backdropMode;
    SyncEngineWithAppearance();

    if (hwnd_) {
        if (backdropChanged) {
            ApplyActiveBackdrop(true);
        }
        if (backdropChanged || radiusChanged) {
            UpdateWindowRegion();
        }
        InvalidateRender();
        if (onSettingsChanged_) onSettingsChanged_();
    }
}

void FloatingWindow::ApplyActiveBackdrop(bool refreshSample) {
    if (!hwnd_) {
        return;
    }
    if (appearance_.backdropMode == BackdropMode::LiquidGlass) {
        if (!backdropSampler_.IsDesktopSamplingSupported() && graphics_.IsInitialized()) {
            backdropSampler_.Initialize(hwnd_, graphics_.GetDXGIDevice(), graphics_.GetD2DContext());
        }
        const bool canSampleDesktop = backdropSampler_.IsDesktopSamplingSupported();
        if (canSampleDesktop && refreshSample && !inSizeMove_) {
            backdropSampler_.CaptureBehindWindow(hwnd_);
        }
        // When live desktop duplication is unavailable (e.g. RDP/hybrid GPU/isolated desktop),
        // fall back to hybrid System Acrylic behind the Liquid Glass optical bezel.
        backdropStatus_ = backdrop_.Apply(hwnd_, BackdropMode::LiquidGlass, true, !canSampleDesktop);
    } else {
        backdropSampler_.Shutdown();
        backdropStatus_ = backdrop_.Apply(hwnd_, appearance_.backdropMode, true, false);
    }
}

void FloatingWindow::SetWidgetSizeDip(int widthDip, int heightDip) {
    config_.widthDip = std::max(config_.minWidthDip, widthDip);
    config_.heightDip = std::max(config_.minHeightDip, heightDip);
    if (!hwnd_) {
        return;
    }
    const int pxW = DipToPx(config_.widthDip);
    const int pxH = DipToPx(config_.heightDip);
    ::SetWindowPos(hwnd_, nullptr, 0, 0, pxW, pxH, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    EnsureVisibleOnAnyMonitor();
    if (onSettingsChanged_) onSettingsChanged_();
}

void FloatingWindow::ExportWindowGeometryAndState(
    int* outX, int* outY, int* outWidthDip, int* outHeightDip,
    bool* outAlwaysOnTop, bool* outLocked, bool* outShowInTaskbar) const {
    if (hwnd_) {
        RECT rc{};
        if (::GetWindowRect(hwnd_, &rc)) {
            if (outX) *outX = rc.left;
            if (outY) *outY = rc.top;
        }
        if (outWidthDip) *outWidthDip = std::max(config_.minWidthDip, static_cast<int>(std::lround(PxToDip(static_cast<int>(widthPx_)))));
        if (outHeightDip) *outHeightDip = std::max(config_.minHeightDip, static_cast<int>(std::lround(PxToDip(static_cast<int>(heightPx_)))));
    } else {
        if (outX) *outX = config_.x;
        if (outY) *outY = config_.y;
        if (outWidthDip) *outWidthDip = config_.widthDip;
        if (outHeightDip) *outHeightDip = config_.heightDip;
    }
    if (outAlwaysOnTop) *outAlwaysOnTop = config_.alwaysOnTop;
    if (outLocked) *outLocked = config_.positionLocked;
    if (outShowInTaskbar) *outShowInTaskbar = config_.showInTaskbar;
}

void FloatingWindow::SyncEngineWithAppearance() {
    calendarEngine_.SetPrimarySystem(appearance_.primarySystem);
    calendarEngine_.SetFirstDayOfWeek(appearance_.firstDayOfWeek);
    if (appearance_.primarySystem == calendar::CalendarSystem::Jalali) {
        calendarEngine_.SetWeekendMask(1u << static_cast<uint8_t>(calendar::Weekday::Friday));
    } else {
        calendarEngine_.SetWeekendMask(
            (1u << static_cast<uint8_t>(calendar::Weekday::Saturday)) |
            (1u << static_cast<uint8_t>(calendar::Weekday::Sunday)));
    }
}

void FloatingWindow::InvalidateRender() {
    if (hwnd_) {
        ::InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void FloatingWindow::InvalidateDipRect(const D2D1_RECT_F& dipRect) {
    if (!hwnd_) {
        return;
    }
    const float scale = dpi_ / 96.0f;
    const int pad = DipToPx(4);
    RECT rc{
        static_cast<LONG>(std::floor(dipRect.left * scale)) - pad,
        static_cast<LONG>(std::floor(dipRect.top * scale)) - pad,
        static_cast<LONG>(std::ceil(dipRect.right * scale)) + pad,
        static_cast<LONG>(std::ceil(dipRect.bottom * scale)) + pad
    };
    ::InvalidateRect(hwnd_, &rc, FALSE);
}

bool FloatingWindow::InitializeGraphics() {
    HRESULT hr = graphics_.Initialize(widthPx_, heightPx_, dpi_);
    if (FAILED(hr)) {
        return false;
    }
    hr = composition_.Initialize(hwnd_, graphics_.GetDXGIDevice(), graphics_.GetSwapChain());
    if (FAILED(hr)) {
        return false;
    }

    hr = fontManager_.InitializeFromResources(graphics_.GetDWriteFactory(), hInstance_);
    if (FAILED(hr) || !fontManager_.HasPrivatePersianFont()) {
        // Fallback to disk path relative to executable if running standalone test binary without app.rc
        wchar_t exePath[MAX_PATH]{};
        ::GetModuleFileNameW(hInstance_, exePath, MAX_PATH);
        const std::filesystem::path exeDir = std::filesystem::path(exePath).parent_path();
        for (const auto& candidate : {
                 exeDir / L"resources" / L"fonts",
                 exeDir.parent_path() / L"resources" / L"fonts"}) {
            if (std::filesystem::exists(candidate)) {
                fontManager_.InitializeFromDirectory(graphics_.GetDWriteFactory(), candidate);
                break;
            }
        }
    }

    hr = calendarRenderer_.Initialize(graphics_.GetD2DContext(), graphics_.GetDWriteFactory(), &fontManager_);
    return SUCCEEDED(hr);
}

void FloatingWindow::UpdateSizeFromWindow() {
    if (!hwnd_) {
        return;
    }
    RECT rc{};
    ::GetClientRect(hwnd_, &rc);
    widthPx_ = static_cast<uint32_t>(std::max<LONG>(1, rc.right - rc.left));
    heightPx_ = static_cast<uint32_t>(std::max<LONG>(1, rc.bottom - rc.top));
}

void FloatingWindow::UpdateWindowRegion() {
    if (!hwnd_ || widthPx_ == 0 || heightPx_ == 0) {
        return;
    }
    // On Windows 11 with DWM system backdrop + DWMWCP_ROUND, keep HRGN null so DWM
    // preserves its native anti-aliased rounded corners and soft outer drop shadow.
    // Only use CreateRoundRectRgn on Windows 10 accent acrylic where DWMWCP_ROUND is unavailable.
    if (backdropStatus_.systemBackdropApplied && !backdropStatus_.dwmRoundedCornersApplied) {
        const int rPx = DipToPx(static_cast<int>(std::lround(appearance_.cornerRadiusDip)));
        HRGN rgn = ::CreateRoundRectRgn(
            0,
            0,
            static_cast<int>(widthPx_) + 1,
            static_cast<int>(heightPx_) + 1,
            rPx * 2,
            rPx * 2);
        if (rgn) {
            ::SetWindowRgn(hwnd_, rgn, TRUE);
        }
    } else {
        ::SetWindowRgn(hwnd_, nullptr, TRUE);
    }
}

void FloatingWindow::EnsureVisibleOnAnyMonitor() {
    if (!hwnd_) {
        return;
    }
    RECT rc{};
    ::GetWindowRect(hwnd_, &rc);
    const HMONITOR mon = ::MonitorFromRect(&rc, MONITOR_DEFAULTTONULL);
    if (mon == nullptr) {
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        const HMONITOR primary = ::MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
        if (::GetMonitorInfoW(primary, &mi)) {
            const int w = rc.right - rc.left;
            const int h = rc.bottom - rc.top;
            const int x = mi.rcWork.left + std::max(0L, (mi.rcWork.right - mi.rcWork.left - w) / 2);
            const int y = mi.rcWork.top + std::max(0L, (mi.rcWork.bottom - mi.rcWork.top - h) / 2);
            ::SetWindowPos(hwnd_, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
}

void FloatingWindow::RenderFrame() {
    if (!graphics_.IsInitialized()) {
        return;
    }

    const float widthDip = PxToDip(static_cast<int>(widthPx_));
    const float heightDip = PxToDip(static_cast<int>(heightPx_));

    HRESULT hr = calendarRenderer_.Render(
        graphics_.GetD2DContext(),
        widthDip,
        heightDip,
        calendarEngine_,
        appearance_,
        backdropStatus_,
        hoveredHit_,
        (appearance_.backdropMode == BackdropMode::LiquidGlass && !inSizeMove_)
            ? backdropSampler_.GetBackdropBitmap()
            : nullptr,
        pointerActive_,
        pointerDip_);
    if (SUCCEEDED(hr)) {
        hr = graphics_.Present(1, 0);
    }

    if (IsDeviceLostHResult(hr)) {
        Logger::Instance().Warn(L"Window", L"Device lost detected during render/present: " + FormatHResult(hr));
        backdropSampler_.Shutdown();
        calendarRenderer_.InvalidateDeviceResources();
        if (SUCCEEDED(graphics_.RecoverDevice(widthPx_, heightPx_, dpi_)) &&
            SUCCEEDED(composition_.RebindSwapChain(graphics_.GetDXGIDevice(), graphics_.GetSwapChain())) &&
            SUCCEEDED(calendarRenderer_.Initialize(graphics_.GetD2DContext(), graphics_.GetDWriteFactory(), &fontManager_))) {
            ApplyActiveBackdrop(true);
            calendarRenderer_.Render(
                graphics_.GetD2DContext(),
                widthDip,
                heightDip,
                calendarEngine_,
                appearance_,
                backdropStatus_,
                hoveredHit_,
                backdropSampler_.GetBackdropBitmap(),
                pointerActive_,
                pointerDip_);
            graphics_.Present(1, 0);
        }
    }
}

void FloatingWindow::HandleHitClick(const CalendarHitResult& hit) {
    switch (hit.kind) {
        case CalendarHitKind::PrevMonth:
            calendarEngine_.NavigatePreviousMonth();
            InvalidateRender();
            break;
        case CalendarHitKind::NextMonth:
            calendarEngine_.NavigateNextMonth();
            InvalidateRender();
            break;
        case CalendarHitKind::TodayButton:
            calendarEngine_.RefreshToday();
            calendarEngine_.NavigateToToday();
            InvalidateRender();
            break;
        case CalendarHitKind::QuickControlsToggle:
            appearance_.showQuickControls = !appearance_.showQuickControls;
            InvalidateRender();
            break;
        case CalendarHitKind::CalendarCell: {
            const auto grid = calendarEngine_.BuildMonthGrid();
            if (hit.cellIndex >= 0 && hit.cellIndex < static_cast<int>(grid.cells.size())) {
                const auto& cell = grid.cells[static_cast<size_t>(hit.cellIndex)];
                calendarEngine_.SelectDateByJdn(cell.date.jdn);
                if (!cell.isCurrentMonth) {
                    if (appearance_.primarySystem == calendar::CalendarSystem::Gregorian) {
                        calendarEngine_.NavigateToMonth(cell.date.gregorian.year, cell.date.gregorian.month);
                    } else {
                        calendarEngine_.NavigateToMonth(cell.date.jalali.year, cell.date.jalali.month);
                    }
                }
                InvalidateRender();
            }
            break;
        }
        case CalendarHitKind::QuickBackdrop:
            SetBackdropMode(BackdropController::NextMode(appearance_.backdropMode));
            break;
        case CalendarHitKind::QuickTint:
            appearance_.tintPresetIndex = (appearance_.tintPresetIndex + 1) % static_cast<uint32_t>(kTintPresets.size());
            appearance_.tintColor = kTintPresets[appearance_.tintPresetIndex].baseColor;
            InvalidateRender();
            if (onSettingsChanged_) onSettingsChanged_();
            break;
        case CalendarHitKind::QuickSize: {
            appearance_.sizePresetIndex = (appearance_.sizePresetIndex + 1) % static_cast<uint32_t>(kSizePresets.size());
            const auto& sz = kSizePresets[appearance_.sizePresetIndex];
            SetWidgetSizeDip(sz.widthDip, sz.heightDip);
            break;
        }
        case CalendarHitKind::QuickOpacityMinus:
            appearance_.opacity = std::clamp(appearance_.opacity - 0.08f, 0.0f, 1.0f);
            InvalidateRender();
            if (onSettingsChanged_) onSettingsChanged_();
            break;
        case CalendarHitKind::QuickOpacityPlus:
            appearance_.opacity = std::clamp(appearance_.opacity + 0.08f, 0.0f, 1.0f);
            InvalidateRender();
            if (onSettingsChanged_) onSettingsChanged_();
            break;
        case CalendarHitKind::QuickRadiusMinus:
            appearance_.cornerRadiusDip = std::clamp(appearance_.cornerRadiusDip - 2.0f, 8.0f, 28.0f);
            UpdateWindowRegion();
            InvalidateRender();
            if (onSettingsChanged_) onSettingsChanged_();
            break;
        case CalendarHitKind::QuickRadiusPlus:
            appearance_.cornerRadiusDip = std::clamp(appearance_.cornerRadiusDip + 2.0f, 8.0f, 28.0f);
            UpdateWindowRegion();
            InvalidateRender();
            if (onSettingsChanged_) onSettingsChanged_();
            break;
        case CalendarHitKind::None:
            break;
    }
}

void FloatingWindow::ShowContextMenu(int screenX, int screenY) {
    HMENU menu = ::CreatePopupMenu();
    if (!menu) {
        return;
    }

    ::AppendMenuW(menu, MF_STRING, CtxGoToday, L"Go to Today");
    ::AppendMenuW(
        menu,
        MF_STRING,
        CtxTogglePrimary,
        appearance_.primarySystem == calendar::CalendarSystem::Gregorian
            ? L"Primary: Gregorian (Switch to Jalali)"
            : L"Primary: Jalali (Switch to Gregorian)");
    ::AppendMenuW(
        menu,
        MF_STRING | (appearance_.persianNumerals ? MF_CHECKED : 0),
        CtxToggleNumerals,
        L"Persian Numerals (\u06F0-\u06F9)");
    ::AppendMenuW(
        menu,
        MF_STRING | (appearance_.showQuickControls ? MF_CHECKED : 0),
        CtxToggleQuickControls,
        L"Quick Appearance Controls");

    ::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    ::AppendMenuW(menu, MF_STRING | (appearance_.firstDayOfWeek == calendar::Weekday::Sunday ? MF_CHECKED : 0), CtxFirstDaySun, L"Week Starts: Sunday");
    ::AppendMenuW(menu, MF_STRING | (appearance_.firstDayOfWeek == calendar::Weekday::Monday ? MF_CHECKED : 0), CtxFirstDayMon, L"Week Starts: Monday");
    ::AppendMenuW(menu, MF_STRING | (appearance_.firstDayOfWeek == calendar::Weekday::Saturday ? MF_CHECKED : 0), CtxFirstDaySat, L"Week Starts: Saturday");

    ::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    ::AppendMenuW(menu, MF_STRING | (appearance_.backdropMode == BackdropMode::Acrylic ? MF_CHECKED : 0), TrayIcon::CmdBackdropAcrylic, L"Backdrop: Acrylic");
    ::AppendMenuW(menu, MF_STRING | (appearance_.backdropMode == BackdropMode::Mica ? MF_CHECKED : 0), TrayIcon::CmdBackdropMica, L"Backdrop: Mica");
    ::AppendMenuW(menu, MF_STRING | (appearance_.backdropMode == BackdropMode::MicaAlt ? MF_CHECKED : 0), TrayIcon::CmdBackdropMicaAlt, L"Backdrop: Mica Alt");
    ::AppendMenuW(menu, MF_STRING | (appearance_.backdropMode == BackdropMode::Direct2DFallback ? MF_CHECKED : 0), TrayIcon::CmdBackdropFallback, L"Backdrop: Direct2D Glass");
    ::AppendMenuW(menu, MF_STRING | (appearance_.backdropMode == BackdropMode::LiquidGlass ? MF_CHECKED : 0), TrayIcon::CmdBackdropLiquidGlass, L"Backdrop: Liquid Glass (Proto)");

    ::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    ::AppendMenuW(menu, MF_STRING | (appearance_.sizePresetIndex == 0 ? MF_CHECKED : 0), CtxSizeCompact, L"Size: Compact");
    ::AppendMenuW(menu, MF_STRING | (appearance_.sizePresetIndex == 1 ? MF_CHECKED : 0), CtxSizeStandard, L"Size: Standard");
    ::AppendMenuW(menu, MF_STRING | (appearance_.sizePresetIndex == 2 ? MF_CHECKED : 0), CtxSizeExpanded, L"Size: Expanded");

    ::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    ::AppendMenuW(menu, MF_STRING | (config_.alwaysOnTop ? MF_CHECKED : 0), TrayIcon::CmdAlwaysOnTop, L"Always on Top");
    ::AppendMenuW(menu, MF_STRING | (config_.positionLocked ? MF_CHECKED : 0), TrayIcon::CmdLockPosition, L"Lock Position");
    ::AppendMenuW(menu, MF_STRING, TrayIcon::CmdShowHide, L"Minimize to Tray");
    ::AppendMenuW(menu, MF_STRING, TrayIcon::CmdExit, L"Exit");

    ::SetForegroundWindow(hwnd_);
    const UINT cmd = ::TrackPopupMenu(
        menu,
        TPM_RETURNCMD | TPM_RIGHTBUTTON,
        screenX,
        screenY,
        0,
        hwnd_,
        nullptr);
    ::DestroyMenu(menu);

    switch (cmd) {
        case CtxGoToday:
            calendarEngine_.RefreshToday();
            calendarEngine_.NavigateToToday();
            InvalidateRender();
            break;
        case CtxTogglePrimary:
            appearance_.primarySystem = (appearance_.primarySystem == calendar::CalendarSystem::Gregorian)
                                            ? calendar::CalendarSystem::Jalali
                                            : calendar::CalendarSystem::Gregorian;
            appearance_.firstDayOfWeek = (appearance_.primarySystem == calendar::CalendarSystem::Jalali)
                                             ? calendar::Weekday::Saturday
                                             : calendar::Weekday::Sunday;
            SyncEngineWithAppearance();
            InvalidateRender();
            if (onSettingsChanged_) onSettingsChanged_();
            break;
        case CtxFirstDaySun:
            appearance_.firstDayOfWeek = calendar::Weekday::Sunday;
            SyncEngineWithAppearance();
            InvalidateRender();
            if (onSettingsChanged_) onSettingsChanged_();
            break;
        case CtxFirstDayMon:
            appearance_.firstDayOfWeek = calendar::Weekday::Monday;
            SyncEngineWithAppearance();
            InvalidateRender();
            if (onSettingsChanged_) onSettingsChanged_();
            break;
        case CtxFirstDaySat:
            appearance_.firstDayOfWeek = calendar::Weekday::Saturday;
            SyncEngineWithAppearance();
            InvalidateRender();
            if (onSettingsChanged_) onSettingsChanged_();
            break;
        case CtxToggleNumerals:
            appearance_.persianNumerals = !appearance_.persianNumerals;
            InvalidateRender();
            if (onSettingsChanged_) onSettingsChanged_();
            break;
        case CtxToggleQuickControls:
            appearance_.showQuickControls = !appearance_.showQuickControls;
            InvalidateRender();
            break;
        case CtxSizeCompact:
            appearance_.sizePresetIndex = 0;
            SetWidgetSizeDip(kSizePresets[0].widthDip, kSizePresets[0].heightDip);
            break;
        case CtxSizeStandard:
            appearance_.sizePresetIndex = 1;
            SetWidgetSizeDip(kSizePresets[1].widthDip, kSizePresets[1].heightDip);
            break;
        case CtxSizeExpanded:
            appearance_.sizePresetIndex = 2;
            SetWidgetSizeDip(kSizePresets[2].widthDip, kSizePresets[2].heightDip);
            break;
        case TrayIcon::CmdAlwaysOnTop:     SetAlwaysOnTop(!config_.alwaysOnTop); break;
        case TrayIcon::CmdLockPosition:    SetPositionLocked(!config_.positionLocked); break;
        case TrayIcon::CmdBackdropAcrylic: SetBackdropMode(BackdropMode::Acrylic); break;
        case TrayIcon::CmdBackdropMica:    SetBackdropMode(BackdropMode::Mica); break;
        case TrayIcon::CmdBackdropMicaAlt: SetBackdropMode(BackdropMode::MicaAlt); break;
        case TrayIcon::CmdBackdropFallback:SetBackdropMode(BackdropMode::Direct2DFallback); break;
        case TrayIcon::CmdBackdropLiquidGlass:SetBackdropMode(BackdropMode::LiquidGlass); break;
        case TrayIcon::CmdShowHide:        Hide(); break;
        case TrayIcon::CmdExit:
            if (onExitRequested_) {
                onExitRequested_();
            } else {
                ::PostQuitMessage(0);
            }
            break;
        default:
            break;
    }
}

LRESULT CALLBACK FloatingWindow::WindowProcSetup(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        auto* self = static_cast<FloatingWindow*>(cs->lpCreateParams);
        ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        ::SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&FloatingWindow::WindowProcThunk));
        self->hwnd_ = hwnd;
        return self->HandleMessage(msg, wParam, lParam);
    }
    return ::DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK FloatingWindow::WindowProcThunk(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<FloatingWindow*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self) {
        return self->HandleMessage(msg, wParam, lParam);
    }
    return ::DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT FloatingWindow::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    if (taskbarCreatedMsg_ != 0 && msg == taskbarCreatedMsg_) {
        if (onTaskbarCreated_) {
            onTaskbarCreated_();
        }
        return 0;
    }

    switch (msg) {
        case WM_NCCALCSIZE:
            if (wParam == TRUE) {
                return 0;
            }
            break;

        case WM_ERASEBKGND:
            return 1;

        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = DipToPx(config_.minWidthDip);
            mmi->ptMinTrackSize.y = DipToPx(config_.minHeightDip);
            return 0;
        }

        case WM_NCHITTEST: {
            POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ::ScreenToClient(hwnd_, &pt);

            RECT rc{};
            ::GetClientRect(hwnd_, &rc);

            if (!config_.positionLocked) {
                const int border = DipToPx(8);
                const bool left = pt.x < border;
                const bool right = pt.x >= (rc.right - border);
                const bool top = pt.y < border;
                const bool bottom = pt.y >= (rc.bottom - border);

                if (top && left) return HTTOPLEFT;
                if (top && right) return HTTOPRIGHT;
                if (bottom && left) return HTBOTTOMLEFT;
                if (bottom && right) return HTBOTTOMRIGHT;
                if (left) return HTLEFT;
                if (right) return HTRIGHT;
                if (top) return HTTOP;
                if (bottom) return HTBOTTOM;
            }

            const float xDip = PxToDip(pt.x);
            const float yDip = PxToDip(pt.y);
            if (calendarRenderer_.IsInteractivePoint(xDip, yDip)) {
                return HTCLIENT;
            }

            return config_.positionLocked ? HTCLIENT : HTCAPTION;
        }

        case WM_NCLBUTTONDBLCLK:
            if (wParam == HTCAPTION) {
                return 0;
            }
            break;

        case WM_MOUSEMOVE: {
            if (!trackingMouseLeave_) {
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd_, 0};
                ::TrackMouseEvent(&tme);
                trackingMouseLeave_ = true;
            }
            const float xDip = PxToDip(GET_X_LPARAM(lParam));
            const float yDip = PxToDip(GET_Y_LPARAM(lParam));
            pointerActive_ = true;
            pointerDip_ = D2D1::Point2F(xDip, yDip);

            const CalendarHitResult nextHover = calendarRenderer_.HitTest(xDip, yDip);
            if (!(nextHover == hoveredHit_)) {
                if (hoveredHit_.kind != CalendarHitKind::None) {
                    InvalidateDipRect(hoveredHit_.rect);
                }
                hoveredHit_ = nextHover;
                if (hoveredHit_.kind != CalendarHitKind::None) {
                    InvalidateDipRect(hoveredHit_.rect);
                }
            }
            if (appearance_.backdropMode == BackdropMode::LiquidGlass && appearance_.pointerReactiveLighting) {
                InvalidateRender();
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            trackingMouseLeave_ = false;
            pointerActive_ = false;
            if (hoveredHit_.kind != CalendarHitKind::None) {
                InvalidateDipRect(hoveredHit_.rect);
                hoveredHit_ = {};
            }
            if (appearance_.backdropMode == BackdropMode::LiquidGlass && appearance_.pointerReactiveLighting) {
                InvalidateRender();
            }
            return 0;

        case WM_ENTERSIZEMOVE:
            inSizeMove_ = true;
            return 0;

        case WM_EXITSIZEMOVE:
            inSizeMove_ = false;
            if (appearance_.backdropMode == BackdropMode::LiquidGlass) {
                if (backdropSampler_.IsDesktopSamplingSupported()) {
                    backdropSampler_.CaptureBehindWindow(hwnd_);
                }
                InvalidateRender();
            }
            if (onSettingsChanged_) onSettingsChanged_();
            return 0;

        case WM_LBUTTONUP: {
            const float xDip = PxToDip(GET_X_LPARAM(lParam));
            const float yDip = PxToDip(GET_Y_LPARAM(lParam));
            const CalendarHitResult hit = calendarRenderer_.HitTest(xDip, yDip);
            if (hit.kind != CalendarHitKind::None) {
                HandleHitClick(hit);
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            if (delta > 0) {
                calendarEngine_.NavigatePreviousMonth();
                InvalidateRender();
            } else if (delta < 0) {
                calendarEngine_.NavigateNextMonth();
                InvalidateRender();
            }
            return 0;
        }

        case WM_RBUTTONUP: {
            POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ::ClientToScreen(hwnd_, &pt);
            ShowContextMenu(pt.x, pt.y);
            return 0;
        }

        case WM_NCRBUTTONUP:
            if (wParam == HTCAPTION || wParam == HTCLIENT) {
                ShowContextMenu(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
                return 0;
            }
            break;

        case WM_ACTIVATE:
        case WM_TIMECHANGE:
            if (calendarEngine_.RefreshToday()) {
                InvalidateRender();
            }
            break;

        case WM_SIZE:
            UpdateSizeFromWindow();
            if (graphics_.IsInitialized() && widthPx_ > 0 && heightPx_ > 0) {
                if (SUCCEEDED(graphics_.Resize(widthPx_, heightPx_, dpi_))) {
                    composition_.Commit();
                }
                UpdateWindowRegion();
                InvalidateRender();
            }
            return 0;

        case WM_DPICHANGED: {
            dpi_ = static_cast<float>(HIWORD(wParam));
            const auto* suggested = reinterpret_cast<const RECT*>(lParam);
            ::SetWindowPos(
                hwnd_,
                nullptr,
                suggested->left,
                suggested->top,
                suggested->right - suggested->left,
                suggested->bottom - suggested->top,
                SWP_NOZORDER | SWP_NOACTIVATE);
            UpdateSizeFromWindow();
            if (graphics_.IsInitialized()) {
                graphics_.Resize(widthPx_, heightPx_, dpi_);
                composition_.Commit();
                UpdateWindowRegion();
                InvalidateRender();
            }
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            ::BeginPaint(hwnd_, &ps);
            RenderFrame();
            ::EndPaint(hwnd_, &ps);
            return 0;
        }

        case WM_DISPLAYCHANGE:
            EnsureVisibleOnAnyMonitor();
            InvalidateRender();
            return 0;

        case kMsgTrayCallback:
            if (onTrayMessage_) {
                onTrayMessage_(wParam, lParam);
            }
            return 0;

        case kMsgShowExisting:
            Show();
            return 0;

        case WM_CLOSE:
            Hide();
            return 0;

        case WM_DESTROY:
            ::PostQuitMessage(0);
            return 0;
    }

    return ::DefWindowProcW(hwnd_, msg, wParam, lParam);
}

}  // namespace dgc
