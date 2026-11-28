#include "dgc/utilities/WindowsVersion.hpp"

#include <windows.h>
#include <cstdio>

namespace dgc {

namespace {

struct RtlOsVersionInfoW {
    ULONG dwOSVersionInfoSize;
    ULONG dwMajorVersion;
    ULONG dwMinorVersion;
    ULONG dwBuildNumber;
    ULONG dwPlatformId;
    WCHAR szCSDVersion[128];
};

using RtlGetVersionFn = LONG(WINAPI*)(RtlOsVersionInfoW*);

}  // namespace

std::wstring WindowsVersionInfo::ToString() const {
    wchar_t buf[64]{};
    _snwprintf_s(
        buf,
        _TRUNCATE,
        L"Windows %u.%u (Build %u)",
        major,
        minor,
        build);
    return buf;
}

WindowsVersionInfo QueryWindowsVersion() noexcept {
    WindowsVersionInfo info{};
    const HMODULE ntdll = ::GetModuleHandleW(L"ntdll.dll");
    if (ntdll != nullptr) {
        auto rtlGetVersion = reinterpret_cast<RtlGetVersionFn>(
            reinterpret_cast<void*>(::GetProcAddress(ntdll, "RtlGetVersion")));
        if (rtlGetVersion != nullptr) {
            RtlOsVersionInfoW osInfo{};
            osInfo.dwOSVersionInfoSize = sizeof(osInfo);
            if (rtlGetVersion(&osInfo) == 0) {
                info.major = osInfo.dwMajorVersion;
                info.minor = osInfo.dwMinorVersion;
                info.build = osInfo.dwBuildNumber;
                return info;
            }
        }
    }
    return info;
}

}  // namespace dgc
