#include "dgc/app/Application.hpp"
#include "dgc/utilities/Logger.hpp"

#include <memory>
#include <objbase.h>
#include <shellscalingapi.h>

namespace dgc {

Application::~Application() {
    if (window_.Handle()) {
        SaveCurrentSettings();
    }
    trayIcon_.Destroy();
    window_.Destroy();
    if (appIcon_) {
        ::DestroyIcon(appIcon_);
        appIcon_ = nullptr;
    }
    Logger::Instance().Info(L"App", L"Application shut down cleanly");
    Logger::Instance().Shutdown();
}

void Application::EnablePerMonitorDpiAwareness() {
    using SetCtxFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
#ifdef DPI_AWARENESS_CONTEXT_PER_MONITOR_V2
    const auto perMonitorV2 = DPI_AWARENESS_CONTEXT_PER_MONITOR_V2;
#else
    const auto perMonitorV2 = reinterpret_cast<DPI_AWARENESS_CONTEXT>(static_cast<INT_PTR>(-4));
#endif
    const HMODULE user32 = ::GetModuleHandleW(L"user32.dll");
    if (user32) {
        auto setCtx = reinterpret_cast<SetCtxFn>(
            reinterpret_cast<void*>(::GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
        if (setCtx && setCtx(perMonitorV2)) {
            return;
        }
    }
    ::SetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE);
}

void Application::SaveCurrentSettings() {
    AppSettings s{};
    s.configVersion = AppSettings::kCurrentConfigVersion;
    s.appearance = window_.GetAppearance();
    s.hasSavedPosition = true;
    window_.ExportWindowGeometryAndState(
        &s.windowX,
        &s.windowY,
        &s.widthDip,
        &s.heightDip,
        &s.alwaysOnTop,
        &s.positionLocked,
        &s.showInTaskbar);
    settingsManager_.Save(s);
}

int Application::Run(HINSTANCE hInstance, int nCmdShow, bool enforceSingleInstance) {
    hInstance_ = hInstance;
    EnablePerMonitorDpiAwareness();

    const HRESULT comHr = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    struct ComScope {
        bool shouldUninit = false;
        ~ComScope() {
            if (shouldUninit) {
                ::CoUninitialize();
            }
        }
    } comScope{SUCCEEDED(comHr)};

    settingsManager_.InitializeForApplication(hInstance_);
    Logger::Instance().Initialize(settingsManager_.GetLogFilePath(), LogLevel::Info);
    Logger::Instance().Info(
        L"App",
        std::wstring(L"Starting Dual Glass Calendar v1.0.0 (") +
            (settingsManager_.IsPortableMode() ? L"Portable" : L"Installed") + L")");

    std::unique_ptr<SingleInstance> singleInstance;
    if (enforceSingleInstance) {
        singleInstance = std::make_unique<SingleInstance>(L"Local\\DualGlassCalendar_SingleInstance_Mutex");
        if (!singleInstance->IsPrimaryInstance()) {
            Logger::Instance().Info(L"App", L"Secondary instance detected; waking existing window");
            SingleInstance::NotifyExistingInstance(
                FloatingWindow::kWindowClassName,
                FloatingWindow::kMsgShowExisting);
            return 0;
        }
    }

    const AppSettings loaded = settingsManager_.Load();

    WindowConfig cfg{};
    cfg.x = loaded.hasSavedPosition ? loaded.windowX : CW_USEDEFAULT;
    cfg.y = loaded.hasSavedPosition ? loaded.windowY : CW_USEDEFAULT;
    cfg.widthDip = loaded.widthDip;
    cfg.heightDip = loaded.heightDip;
    cfg.minWidthDip = 320;
    cfg.minHeightDip = 336;
    cfg.alwaysOnTop = loaded.alwaysOnTop;
    cfg.positionLocked = loaded.positionLocked;
    cfg.showInTaskbar = loaded.showInTaskbar;
    cfg.useNoRedirectionBitmap = true;
    cfg.backdropMode = loaded.appearance.backdropMode;
    cfg.initialAppearance = loaded.appearance;

    window_.SetExitCallback([]() { ::PostQuitMessage(0); });
    window_.SetTrayMessageCallback([this](WPARAM wParam, LPARAM lParam) {
        HandleTrayMessage(wParam, lParam);
    });
    window_.SetTaskbarCreatedCallback([this]() {
        trayIcon_.ReaddAfterExplorerRestart();
    });
    window_.SetSettingsChangedCallback([this]() {
        SaveCurrentSettings();
    });

    if (!window_.Create(hInstance_, cfg)) {
        Logger::Instance().Error(L"App", L"Failed to create FloatingWindow");
        return 1;
    }

    appIcon_ = ::LoadIconW(hInstance_, MAKEINTRESOURCEW(101));
    if (!appIcon_) {
        appIcon_ = ::LoadIconW(nullptr, IDI_APPLICATION);
    }

    trayIcon_.Create(
        window_.Handle(),
        FloatingWindow::kMsgTrayCallback,
        appIcon_,
        L"Dual Glass Calendar");

    if (nCmdShow != SW_HIDE) {
        window_.Show();
    }

    MSG msg{};
    while (::GetMessageW(&msg, nullptr, 0, 0) > 0) {
        ::TranslateMessage(&msg);
        ::DispatchMessageW(&msg);
    }

    SaveCurrentSettings();
    return static_cast<int>(msg.wParam);
}

void Application::HandleTrayMessage(WPARAM /*wParam*/, LPARAM lParam) {
    const UINT eventMsg = LOWORD(lParam);
    if (eventMsg == WM_LBUTTONUP || eventMsg == WM_LBUTTONDBLCLK) {
        if (window_.IsVisible()) {
            window_.Hide();
        } else {
            window_.Show();
        }
        return;
    }

    if (eventMsg == WM_RBUTTONUP || eventMsg == WM_CONTEXTMENU) {
        ShowTrayContextMenu();
        return;
    }
}

void Application::ShowTrayContextMenu() {
    HMENU menu = ::CreatePopupMenu();
    if (!menu) {
        return;
    }

    ::AppendMenuW(
        menu,
        MF_STRING,
        TrayIcon::CmdShowHide,
        window_.IsVisible() ? L"Hide Calendar" : L"Show Calendar");
    ::AppendMenuW(
        menu,
        MF_STRING | (window_.IsAlwaysOnTop() ? MF_CHECKED : 0),
        TrayIcon::CmdAlwaysOnTop,
        L"Always on Top");
    ::AppendMenuW(
        menu,
        MF_STRING | (window_.IsPositionLocked() ? MF_CHECKED : 0),
        TrayIcon::CmdLockPosition,
        L"Lock Position");
    ::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    ::AppendMenuW(menu, MF_STRING, TrayIcon::CmdExit, L"Exit");

    POINT pt{};
    ::GetCursorPos(&pt);
    ::SetForegroundWindow(window_.Handle());
    const UINT cmd = ::TrackPopupMenu(
        menu,
        TPM_RETURNCMD | TPM_RIGHTBUTTON,
        pt.x,
        pt.y,
        0,
        window_.Handle(),
        nullptr);
    ::PostMessageW(window_.Handle(), WM_NULL, 0, 0);
    ::DestroyMenu(menu);

    switch (cmd) {
        case TrayIcon::CmdShowHide:
            if (window_.IsVisible()) {
                window_.Hide();
            } else {
                window_.Show();
            }
            break;
        case TrayIcon::CmdAlwaysOnTop:
            window_.SetAlwaysOnTop(!window_.IsAlwaysOnTop());
            break;
        case TrayIcon::CmdLockPosition:
            window_.SetPositionLocked(!window_.IsPositionLocked());
            break;
        case TrayIcon::CmdExit:
            ::PostQuitMessage(0);
            break;
        default:
            break;
    }
}

}  // namespace dgc
