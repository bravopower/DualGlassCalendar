#pragma once

#include "dgc/utilities/ComPtr.hpp"

#include <d2d1_1.h>
#include <d3d11_1.h>
#include <dwrite.h>
#include <dxgi1_3.h>
#include <windows.h>
#include <cstdint>

namespace dgc {

/// Owns the Direct3D 11, DXGI Flip-Model Composition Swap Chain, Direct2D DeviceContext,
/// and DirectWrite factory. Designed for event-driven rendering with device-loss recovery.
class GraphicsDevice {
public:
    GraphicsDevice() = default;
    ~GraphicsDevice();

    GraphicsDevice(const GraphicsDevice&) = delete;
    GraphicsDevice& operator=(const GraphicsDevice&) = delete;

    HRESULT Initialize(uint32_t widthPx, uint32_t heightPx, float dpi);
    void Shutdown();

    /// Resizes the DXGI swap chain buffers and recreates the Direct2D target bitmap.
    HRESULT Resize(uint32_t widthPx, uint32_t heightPx, float dpi);

    /// Recreates all GPU resources after device loss (DXGI_ERROR_DEVICE_REMOVED / RESET).
    HRESULT RecoverDevice(uint32_t widthPx, uint32_t heightPx, float dpi);

    /// Trims unused DXGI memory (e.g. when widget is hidden to tray).
    void TrimMemory() noexcept;

    [[nodiscard]] bool IsInitialized() const noexcept { return initialized_; }
    [[nodiscard]] ID2D1DeviceContext* GetD2DContext() const noexcept { return d2dContext_.Get(); }
    [[nodiscard]] ID2D1Factory1* GetD2DFactory() const noexcept { return d2dFactory_.Get(); }
    [[nodiscard]] IDWriteFactory* GetDWriteFactory() const noexcept { return dwriteFactory_.Get(); }
    [[nodiscard]] IDXGIDevice3* GetDXGIDevice() const noexcept { return dxgiDevice_.Get(); }
    [[nodiscard]] IDXGISwapChain1* GetSwapChain() const noexcept { return swapChain_.Get(); }

    [[nodiscard]] uint32_t WidthPx() const noexcept { return widthPx_; }
    [[nodiscard]] uint32_t HeightPx() const noexcept { return heightPx_; }
    [[nodiscard]] float Dpi() const noexcept { return dpi_; }

    /// Presents the swap chain. Returns device-loss HRESULT if recovery is needed.
    HRESULT Present(UINT syncInterval = 1, UINT flags = 0) noexcept;

private:
    HRESULT CreateDeviceIndependentResources();
    HRESULT CreateDeviceDependentResources(uint32_t widthPx, uint32_t heightPx, float dpi);
    HRESULT CreateSwapChainTargetBitmap(float dpi);

    ComPtr<ID2D1Factory1> d2dFactory_;
    ComPtr<IDWriteFactory> dwriteFactory_;

    ComPtr<ID3D11Device> d3dDevice_;
    ComPtr<ID3D11DeviceContext> d3dContext_;
    ComPtr<IDXGIDevice3> dxgiDevice_;
    ComPtr<IDXGIFactory2> dxgiFactory_;
    ComPtr<IDXGISwapChain1> swapChain_;

    ComPtr<ID2D1Device> d2dDevice_;
    ComPtr<ID2D1DeviceContext> d2dContext_;
    ComPtr<ID2D1Bitmap1> targetBitmap_;

    uint32_t widthPx_ = 0;
    uint32_t heightPx_ = 0;
    float dpi_ = 96.0f;
    bool initialized_ = false;
};

}  // namespace dgc
