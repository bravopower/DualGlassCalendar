#pragma once

#include <windows.h>
#include <string>

namespace dgc {

/// Formats an HRESULT code into a concise diagnostic string (hex code + system message).
inline std::wstring FormatHResult(HRESULT hr) {
    wchar_t* buffer = nullptr;
    const DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
    const DWORD len = ::FormatMessageW(
        flags,
        nullptr,
        static_cast<DWORD>(hr),
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&buffer),
        0,
        nullptr);

    wchar_t hexBuf[32]{};
    _snwprintf_s(hexBuf, _TRUNCATE, L"0x%08lX", static_cast<unsigned long>(hr));

    std::wstring result(hexBuf);
    if (len > 0 && buffer != nullptr) {
        std::wstring msg(buffer, len);
        while (!msg.empty() && (msg.back() == L'\r' || msg.back() == L'\n' || msg.back() == L' ')) {
            msg.pop_back();
        }
        if (!msg.empty()) {
            result += L" (";
            result += msg;
            result += L")";
        }
    }
    if (buffer != nullptr) {
        ::LocalFree(buffer);
    }
    return result;
}

/// Checks whether an HRESULT indicates DXGI device removal, reset, or Direct2D target recreation.
inline bool IsDeviceLostHResult(HRESULT hr) noexcept {
    constexpr HRESULT kDxgiDeviceRemoved = static_cast<HRESULT>(0x887A0005L);
    constexpr HRESULT kDxgiDeviceReset = static_cast<HRESULT>(0x887A0007L);
    constexpr HRESULT kD2dRecreateTarget = static_cast<HRESULT>(0x8899000CL);
    return hr == kDxgiDeviceRemoved ||
           hr == kDxgiDeviceReset ||
           hr == kD2dRecreateTarget;
}

}  // namespace dgc

#define DGC_RETURN_IF_FAILED(expr)      \
    do {                                \
        const HRESULT dgc_hr_ = (expr); \
        if (FAILED(dgc_hr_)) {          \
            return dgc_hr_;             \
        }                               \
    } while (false)
