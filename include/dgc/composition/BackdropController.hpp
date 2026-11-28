#pragma once

#include "dgc/utilities/WindowsVersion.hpp"

#include <windows.h>
#include <string_view>

namespace dgc {

enum class BackdropMode {
    Acrylic = 0,
    Mica = 1,
    MicaAlt = 2,
    Direct2DFallback = 3,
    LiquidGlass = 4
};

struct BackdropStatus {
    BackdropMode requestedMode = BackdropMode::Acrylic;
    BackdropMode effectiveMode = BackdropMode::Direct2DFallback;
    bool systemBackdropApplied = false;
    bool dwmRoundedCornersApplied = false;
    HRESULT lastHResult = S_OK;
};

/// Configures OS-native glass/mica backdrops (Win11 DWMWA_SYSTEMBACKDROP_TYPE,
/// Win10 SetWindowCompositionAttribute) with clean DWM border suppression for
/// Direct2D per-pixel alpha and Liquid Glass modes.
class BackdropController {
public:
    BackdropController() = default;

    BackdropStatus Apply(HWND hwnd, BackdropMode mode, bool darkMode = true, bool liquidGlassUsesSystemBackdrop = false);

    [[nodiscard]] static const wchar_t* ModeToDisplayName(BackdropMode mode) noexcept;
    [[nodiscard]] static BackdropMode NextMode(BackdropMode current) noexcept;

private:
    HRESULT ApplyWindows11Backdrop(HWND hwnd, BackdropMode mode, bool darkMode);
    bool ApplyWindows10Acrylic(HWND hwnd);
    void ClearWindows10Accent(HWND hwnd);
};

}  // namespace dgc
