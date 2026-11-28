#include "dgc/system/TrayIcon.hpp"
#include "dgc/utilities/HResult.hpp"
#include "dgc/utilities/Logger.hpp"

#include <cwchar>

namespace dgc {

TrayIcon::~TrayIcon() {
    Destroy();
}

bool TrayIcon::Create(HWND ownerHwnd, UINT callbackMessage, HICON icon, const std::wstring& tooltip) {
    Destroy();

    ownerHwnd_ = ownerHwnd;
    callbackMessage_ = callbackMessage;
    icon_ = icon;
    tooltip_ = tooltip;

    nid_ = {};
    nid_.cbSize = sizeof(nid_);
    nid_.hWnd = ownerHwnd_;
    nid_.uID = 1;
    nid_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid_.uCallbackMessage = callbackMessage_;
    nid_.hIcon = icon_;
    wcsncpy_s(nid_.szTip, tooltip_.c_str(), _TRUNCATE);

    if (!::FindWindowW(L"Shell_TrayWnd", nullptr)) {
        Logger::Instance().Warn(L"Tray", L"Shell_TrayWnd not found in current desktop; tray icon deferred until TaskbarCreated");
        return false;
    }

    if (!::Shell_NotifyIconW(NIM_ADD, &nid_)) {
        const DWORD err = ::GetLastError();
        Logger::Instance().Error(
            L"Tray",
            L"Shell_NotifyIconW(NIM_ADD) failed: " + FormatHResult(HRESULT_FROM_WIN32(err)));
        return false;
    }

    nid_.uVersion = NOTIFYICON_VERSION_4;
    ::Shell_NotifyIconW(NIM_SETVERSION, &nid_);
    added_ = true;
    return true;
}

bool TrayIcon::ReaddAfterExplorerRestart() {
    if (!ownerHwnd_) {
        return false;
    }
    added_ = false;
    return Create(ownerHwnd_, callbackMessage_, icon_, tooltip_);
}

void TrayIcon::Destroy() {
    if (added_) {
        ::Shell_NotifyIconW(NIM_DELETE, &nid_);
        added_ = false;
    }
}

}  // namespace dgc
