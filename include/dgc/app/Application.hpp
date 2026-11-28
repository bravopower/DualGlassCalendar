#pragma once

#include "dgc/settings/SettingsManager.hpp"
#include "dgc/system/SingleInstance.hpp"
#include "dgc/system/TrayIcon.hpp"
#include "dgc/window/FloatingWindow.hpp"

#include <windows.h>

namespace dgc {

/// Top-level application lifecycle controller (DPI setup, single-instance guard,
/// floating window, tray icon, and Win32 event loop).
class Application {
public:
    Application() = default;
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    int Run(HINSTANCE hInstance, int nCmdShow, bool enforceSingleInstance = true);

private:
    void EnablePerMonitorDpiAwareness();
    void HandleTrayMessage(WPARAM wParam, LPARAM lParam);
    void ShowTrayContextMenu();
    void SaveCurrentSettings();

    HINSTANCE hInstance_ = nullptr;
    HICON appIcon_ = nullptr;
    SettingsManager settingsManager_;
    FloatingWindow window_;
    TrayIcon trayIcon_;
};

}  // namespace dgc
