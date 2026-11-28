#pragma once

#include <cstdint>
#include <string>

namespace dgc {

struct WindowsVersionInfo {
    uint32_t major = 0;
    uint32_t minor = 0;
    uint32_t build = 0;

    [[nodiscard]] bool IsWindows10OrGreater() const noexcept {
        return major > 10 || (major == 10 && build >= 10240);
    }

    [[nodiscard]] bool IsWindows11() const noexcept {
        return major > 10 || (major == 10 && build >= 22000);
    }

    /// DWMWA_SYSTEMBACKDROP_TYPE (Mica, Acrylic, Tabbed) was introduced in Windows 11 22H2 (build 22621).
    [[nodiscard]] bool SupportsDwmSystemBackdrop() const noexcept {
        return major > 10 || (major == 10 && build >= 22621);
    }

    /// DWMWA_WINDOW_CORNER_PREFERENCE was introduced in Windows 11 21H2 (build 22000).
    [[nodiscard]] bool SupportsDwmRoundedCorners() const noexcept {
        return IsWindows11();
    }

    /// Windows 10 1803+ (build 17134) supports SetWindowCompositionAttribute acrylic accent reliably.
    [[nodiscard]] bool SupportsAccentAcrylic() const noexcept {
        return major > 10 || (major == 10 && build >= 17134);
    }

    [[nodiscard]] std::wstring ToString() const;
};

/// Queries the real OS build number via ntdll!RtlGetVersion (not subject to manifest lies).
[[nodiscard]] WindowsVersionInfo QueryWindowsVersion() noexcept;

}  // namespace dgc
