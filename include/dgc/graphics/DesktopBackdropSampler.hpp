#pragma once

#include "dgc/utilities/ComPtr.hpp"

#include <d2d1_1.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <windows.h>
#include <cstdint>
#include <string>

namespace dgc {

/// On-demand, event-driven desktop region sampler for optical Liquid Glass refraction.
/// Uses WDA_EXCLUDEFROMCAPTURE (Win10 2004+) + IDXGIOutputDuplication with GPU subresource
/// cropping so no feedback loops or 60 FPS polling occur.
/// Gracefully reports unavailable on unsupported builds, RDP, hybrid-GPU, or isolated desktops.
class DesktopBackdropSampler {
public:
    DesktopBackdropSampler() = default;
    ~DesktopBackdropSampler();

    DesktopBackdropSampler(const DesktopBackdropSampler&) = delete;
    DesktopBackdropSampler& operator=(const DesktopBackdropSampler&) = delete;

    HRESULT Initialize(HWND hwnd, IDXGIDevice* dxgiDevice, ID2D1DeviceContext* d2dContext);
    void Shutdown();

    /// Captures the desktop region directly behind `hwnd` into an ID2D1Bitmap1 on the GPU.
    /// Returns S_OK when a fresh snapshot was acquired; S_FALSE or error if unavailable.
    HRESULT CaptureBehindWindow(HWND hwnd);

    /// Sets or clears WDA_EXCLUDEFROMCAPTURE on `hwnd` to prevent capture feedback loops.
    bool SetExcludeFromCapture(HWND hwnd, bool exclude);

    [[nodiscard]] bool IsDesktopSamplingSupported() const noexcept { return supported_; }
    [[nodiscard]] ID2D1Bitmap1* GetBackdropBitmap() const noexcept { return backdropBitmap_.Get(); }
    [[nodiscard]] const std::wstring& GetStatusReason() const noexcept { return statusReason_; }

private:
    HRESULT EnsureDuplicationForWindow(HWND hwnd);
    HRESULT EnsureRegionTexture(uint32_t widthPx, uint32_t heightPx, float dpi);

    ComPtr<ID3D11Device> d3dDevice_;
    ComPtr<ID3D11DeviceContext> d3dContext_;
    ComPtr<ID2D1DeviceContext> d2dContext_;
    ComPtr<IDXGIDevice> dxgiDevice_;
    ComPtr<IDXGIOutputDuplication> duplication_;
    HMONITOR duplicatedMonitor_ = nullptr;
    RECT outputDesktopBounds_{};

    ComPtr<ID3D11Texture2D> regionTexture_;
    ComPtr<ID2D1Bitmap1> backdropBitmap_;
    uint32_t texWidth_ = 0;
    uint32_t texHeight_ = 0;

    bool excludeApplied_ = false;
    bool supported_ = false;
    std::wstring statusReason_ = L"Not initialized";
};

}  // namespace dgc
