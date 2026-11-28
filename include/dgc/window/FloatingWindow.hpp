#pragma once

#include "dgc/calendar/DualCalendarEngine.hpp"
#include "dgc/composition/BackdropController.hpp"
#include "dgc/composition/CompositionHost.hpp"
#include "dgc/graphics/CalendarRenderer.hpp"
#include "dgc/graphics/DesktopBackdropSampler.hpp"
#include "dgc/graphics/FontManager.hpp"
#include "dgc/graphics/GlassAppearance.hpp"
#include "dgc/graphics/GraphicsDevice.hpp"
#include "dgc/utilities/WindowsVersion.hpp"

#include <windows.h>
#include <cstdint>
#include <functional>

namespace dgc {

struct WindowConfig {
    int x = CW_USEDEFAULT;
    int y = CW_USEDEFAULT;
    int widthDip = 396;
    int heightDip = 412;
    int minWidthDip = 320;
    int minHeightDip = 336;
    bool alwaysOnTop = false;
    bool positionLocked = false;
    bool showInTaskbar = false;
    bool useNoRedirectionBitmap = true;
    BackdropMode backdropMode = BackdropMode::Acrylic;
    GlassAppearance initialAppearance{};
};

/// Native borderless floating Win32 window backed by DXGI Flip-Model SwapChain + DirectComposition.
/// Hosts the Dual Glass Calendar renderer with event-driven updates (no 60Hz loop).
class FloatingWindow {
public:
    using TrayActionCallback = std::function<void()>;

    FloatingWindow() = default;
    ~FloatingWindow();

    FloatingWindow(const FloatingWindow&) = delete;
    FloatingWindow& operator=(const FloatingWindow&) = delete;

    bool Create(HINSTANCE hInstance, const WindowConfig& config);
    void Destroy();

    void Show();
    void Hide();
    [[nodiscard]] bool IsVisible() const noexcept;

    void SetAlwaysOnTop(bool enable);
    [[nodiscard]] bool IsAlwaysOnTop() const noexcept { return config_.alwaysOnTop; }

    void SetPositionLocked(bool locked);
    [[nodiscard]] bool IsPositionLocked() const noexcept { return config_.positionLocked; }

    void SetShowInTaskbar(bool show);
    [[nodiscard]] bool IsShownInTaskbar() const noexcept { return config_.showInTaskbar; }

    void SetBackdropMode(BackdropMode mode);
    [[nodiscard]] BackdropMode GetBackdropMode() const noexcept { return appearance_.backdropMode; }
    [[nodiscard]] BackdropStatus GetBackdropStatus() const noexcept { return backdropStatus_; }

    void SetAppearance(const GlassAppearance& appearance);
    [[nodiscard]] const GlassAppearance& GetAppearance() const noexcept { return appearance_; }

    void SetWidgetSizeDip(int widthDip, int heightDip);

    [[nodiscard]] calendar::DualCalendarEngine& CalendarEngine() noexcept { return calendarEngine_; }
    [[nodiscard]] const calendar::DualCalendarEngine& CalendarEngine() const noexcept { return calendarEngine_; }
    [[nodiscard]] const FontManager& GetFontManager() const noexcept { return fontManager_; }

    void SetHideToTrayCallback(TrayActionCallback cb) { onHideToTray_ = std::move(cb); }
    void SetExitCallback(TrayActionCallback cb) { onExitRequested_ = std::move(cb); }
    void SetTrayMessageCallback(std::function<void(WPARAM, LPARAM)> cb) { onTrayMessage_ = std::move(cb); }
    void SetTaskbarCreatedCallback(TrayActionCallback cb) { onTaskbarCreated_ = std::move(cb); }
    void SetSettingsChangedCallback(TrayActionCallback cb) { onSettingsChanged_ = std::move(cb); }

    void ExportWindowGeometryAndState(int* outX, int* outY, int* outWidthDip, int* outHeightDip,
                                      bool* outAlwaysOnTop, bool* outLocked, bool* outShowInTaskbar) const;

    void InvalidateRender();
    void InvalidateDipRect(const D2D1_RECT_F& dipRect);

    [[nodiscard]] HWND Handle() const noexcept { return hwnd_; }
    [[nodiscard]] float Dpi() const noexcept { return dpi_; }
    [[nodiscard]] uint32_t WidthPx() const noexcept { return widthPx_; }
    [[nodiscard]] uint32_t HeightPx() const noexcept { return heightPx_; }
    [[nodiscard]] bool IsGraphicsReady() const noexcept { return graphics_.IsInitialized() && composition_.IsInitialized(); }

    static constexpr const wchar_t* kWindowClassName = L"DualGlassCalendar_MainWindow";
    static constexpr UINT kMsgTrayCallback = WM_APP + 101;
    static constexpr UINT kMsgShowExisting = WM_APP + 102;

private:
    static LRESULT CALLBACK WindowProcSetup(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK WindowProcThunk(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    bool InitializeGraphics();
    void RenderFrame();
    void UpdateSizeFromWindow();
    void UpdateWindowRegion();
    void EnsureVisibleOnAnyMonitor();
    void ShowContextMenu(int screenX, int screenY);
    void HandleHitClick(const CalendarHitResult& hit);
    void SyncEngineWithAppearance();
    void ApplyActiveBackdrop(bool refreshSample);

    [[nodiscard]] float PxToDip(int px) const noexcept { return static_cast<float>(px) * 96.0f / dpi_; }
    [[nodiscard]] int DipToPx(int dip) const noexcept { return MulDiv(dip, static_cast<int>(dpi_), 96); }

    HWND hwnd_ = nullptr;
    HINSTANCE hInstance_ = nullptr;
    WindowConfig config_{};
    WindowsVersionInfo osVersion_{};

    float dpi_ = 96.0f;
    uint32_t widthPx_ = 0;
    uint32_t heightPx_ = 0;
    bool trackingMouseLeave_ = false;
    bool pointerActive_ = false;
    bool inSizeMove_ = false;
    D2D1_POINT_2F pointerDip_{};
    CalendarHitResult hoveredHit_{};
    UINT taskbarCreatedMsg_ = 0;

    GraphicsDevice graphics_;
    CompositionHost composition_;
    BackdropController backdrop_;
    BackdropStatus backdropStatus_{};
    DesktopBackdropSampler backdropSampler_;

    FontManager fontManager_;
    GlassAppearance appearance_{};
    calendar::DualCalendarEngine calendarEngine_;
    CalendarRenderer calendarRenderer_;

    TrayActionCallback onHideToTray_;
    TrayActionCallback onExitRequested_;
    TrayActionCallback onTaskbarCreated_;
    TrayActionCallback onSettingsChanged_;
    std::function<void(WPARAM, LPARAM)> onTrayMessage_;
};

}  // namespace dgc
