#pragma once

#include <windows.h>
#include <shellapi.h>
#include <string>

namespace dgc {

/// Manages the Windows notification area (system tray) icon and context menu actions.
class TrayIcon {
public:
    enum CommandId : UINT {
        CmdShowHide = 1001,
        CmdAlwaysOnTop = 1002,
        CmdLockPosition = 1003,
        CmdBackdropAcrylic = 1010,
        CmdBackdropMica = 1011,
        CmdBackdropMicaAlt = 1012,
        CmdBackdropFallback = 1013,
        CmdBackdropLiquidGlass = 1014,
        CmdExit = 1099
    };

    TrayIcon() = default;
    ~TrayIcon();

    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    bool Create(HWND ownerHwnd, UINT callbackMessage, HICON icon, const std::wstring& tooltip);
    bool ReaddAfterExplorerRestart();
    void Destroy();

    [[nodiscard]] bool IsCreated() const noexcept { return added_; }

private:
    HWND ownerHwnd_ = nullptr;
    UINT callbackMessage_ = 0;
    HICON icon_ = nullptr;
    std::wstring tooltip_;
    NOTIFYICONDATAW nid_{};
    bool added_ = false;
};

}  // namespace dgc
