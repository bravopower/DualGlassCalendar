#include "dgc/graphics/GraphicsDevice.hpp"
#include "dgc/utilities/HResult.hpp"
#include "dgc/utilities/Logger.hpp"

#include <algorithm>
#include <string>

namespace dgc {

GraphicsDevice::~GraphicsDevice() {
    Shutdown();
}

HRESULT GraphicsDevice::Initialize(uint32_t widthPx, uint32_t heightPx, float dpi) {
    Shutdown();

    widthPx_ = std::max<uint32_t>(1, widthPx);
    heightPx_ = std::max<uint32_t>(1, heightPx);
    dpi_ = dpi > 0.0f ? dpi : 96.0f;

    DGC_RETURN_IF_FAILED(CreateDeviceIndependentResources());
    DGC_RETURN_IF_FAILED(CreateDeviceDependentResources(widthPx_, heightPx_, dpi_));

    initialized_ = true;
    Logger::Instance().Info(L"Graphics", L"GraphicsDevice initialized (D3D11 + DXGI Composition SwapChain + Direct2D + DirectWrite)");
    return S_OK;
}

void GraphicsDevice::Shutdown() {
    initialized_ = false;
    if (d2dContext_) {
        d2dContext_->SetTarget(nullptr);
    }
    targetBitmap_.Reset();
    swapChain_.Reset();
    d2dContext_.Reset();
    d2dDevice_.Reset();
    dxgiFactory_.Reset();
    dxgiDevice_.Reset();
    d3dContext_.Reset();
    d3dDevice_.Reset();
    dwriteFactory_.Reset();
    d2dFactory_.Reset();
}

HRESULT GraphicsDevice::CreateDeviceIndependentResources() {
    D2D1_FACTORY_OPTIONS options{};
#if defined(_DEBUG)
    options.debugLevel = D2D1_DEBUG_LEVEL_WARNING;
#endif
    HRESULT hr = ::D2D1CreateFactory(
        D2D1_FACTORY_TYPE_SINGLE_THREADED,
        __uuidof(ID2D1Factory1),
        &options,
        reinterpret_cast<void**>(d2dFactory_.ReleaseAndGetAddressOf()));
    if (FAILED(hr)) {
        Logger::Instance().Error(L"Graphics", L"D2D1CreateFactory failed: " + FormatHResult(hr));
        return hr;
    }

    hr = ::DWriteCreateFactory(
        DWRITE_FACTORY_TYPE_SHARED,
        __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(dwriteFactory_.ReleaseAndGetAddressOf()));
    if (FAILED(hr)) {
        Logger::Instance().Error(L"Graphics", L"DWriteCreateFactory failed: " + FormatHResult(hr));
        return hr;
    }

    return S_OK;
}

HRESULT GraphicsDevice::CreateDeviceDependentResources(uint32_t widthPx, uint32_t heightPx, float dpi) {
    UINT creationFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#if defined(_DEBUG)
    creationFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    static constexpr D3D_FEATURE_LEVEL featureLevels[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0
    };

    D3D_FEATURE_LEVEL createdLevel{};
    HRESULT hr = ::D3D11CreateDevice(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        creationFlags,
        featureLevels,
        ARRAYSIZE(featureLevels),
        D3D11_SDK_VERSION,
        d3dDevice_.ReleaseAndGetAddressOf(),
        &createdLevel,
        d3dContext_.ReleaseAndGetAddressOf());

#if defined(_DEBUG)
    // Retry without debug layer if Graphics Tools optional feature is not installed
    if (FAILED(hr) && (creationFlags & D3D11_CREATE_DEVICE_DEBUG)) {
        creationFlags &= ~D3D11_CREATE_DEVICE_DEBUG;
        hr = ::D3D11CreateDevice(
            nullptr,
            D3D_DRIVER_TYPE_HARDWARE,
            nullptr,
            creationFlags,
            featureLevels,
            ARRAYSIZE(featureLevels),
            D3D11_SDK_VERSION,
            d3dDevice_.ReleaseAndGetAddressOf(),
            &createdLevel,
            d3dContext_.ReleaseAndGetAddressOf());
    }
#endif

    if (FAILED(hr)) {
        // Fallback to WARP software rasterizer if hardware D3D11 device is unavailable
        Logger::Instance().Warn(L"Graphics", L"Hardware D3D11CreateDevice failed (" + FormatHResult(hr) + L"); trying WARP");
        hr = ::D3D11CreateDevice(
            nullptr,
            D3D_DRIVER_TYPE_WARP,
            nullptr,
            creationFlags,
            featureLevels,
            ARRAYSIZE(featureLevels),
            D3D11_SDK_VERSION,
            d3dDevice_.ReleaseAndGetAddressOf(),
            &createdLevel,
            d3dContext_.ReleaseAndGetAddressOf());
        if (FAILED(hr)) {
            Logger::Instance().Error(L"Graphics", L"WARP D3D11CreateDevice failed: " + FormatHResult(hr));
            return hr;
        }
    }

    DGC_RETURN_IF_FAILED(d3dDevice_.As(&dxgiDevice_));

    ComPtr<IDXGIAdapter> dxgiAdapter;
    DGC_RETURN_IF_FAILED(dxgiDevice_->GetAdapter(dxgiAdapter.ReleaseAndGetAddressOf()));
    DGC_RETURN_IF_FAILED(dxgiAdapter->GetParent(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(dxgiFactory_.ReleaseAndGetAddressOf())));

    DGC_RETURN_IF_FAILED(d2dFactory_->CreateDevice(dxgiDevice_.Get(), d2dDevice_.ReleaseAndGetAddressOf()));
    DGC_RETURN_IF_FAILED(d2dDevice_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, d2dContext_.ReleaseAndGetAddressOf()));

    DXGI_SWAP_CHAIN_DESC1 scDesc{};
    scDesc.Width = std::max<uint32_t>(1, widthPx);
    scDesc.Height = std::max<uint32_t>(1, heightPx);
    scDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    scDesc.Stereo = FALSE;
    scDesc.SampleDesc.Count = 1;
    scDesc.SampleDesc.Quality = 0;
    scDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scDesc.BufferCount = 2;
    scDesc.Scaling = DXGI_SCALING_STRETCH;
    scDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    scDesc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    scDesc.Flags = 0;

    hr = dxgiFactory_->CreateSwapChainForComposition(
        dxgiDevice_.Get(),
        &scDesc,
        nullptr,
        swapChain_.ReleaseAndGetAddressOf());
    if (FAILED(hr)) {
        Logger::Instance().Error(L"Graphics", L"CreateSwapChainForComposition failed: " + FormatHResult(hr));
        return hr;
    }

    DGC_RETURN_IF_FAILED(CreateSwapChainTargetBitmap(dpi));
    return S_OK;
}

HRESULT GraphicsDevice::CreateSwapChainTargetBitmap(float dpi) {
    ComPtr<IDXGISurface> surface;
    DGC_RETURN_IF_FAILED(swapChain_->GetBuffer(0, __uuidof(IDXGISurface), reinterpret_cast<void**>(surface.ReleaseAndGetAddressOf())));

    const D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        dpi,
        dpi);

    targetBitmap_.Reset();
    DGC_RETURN_IF_FAILED(d2dContext_->CreateBitmapFromDxgiSurface(surface.Get(), &props, targetBitmap_.ReleaseAndGetAddressOf()));
    d2dContext_->SetTarget(targetBitmap_.Get());
    d2dContext_->SetDpi(dpi, dpi);
    return S_OK;
}

HRESULT GraphicsDevice::Resize(uint32_t widthPx, uint32_t heightPx, float dpi) {
    if (!initialized_ || !swapChain_ || !d2dContext_) {
        return E_NOT_VALID_STATE;
    }

    widthPx_ = std::max<uint32_t>(1, widthPx);
    heightPx_ = std::max<uint32_t>(1, heightPx);
    dpi_ = dpi > 0.0f ? dpi : 96.0f;

    d2dContext_->SetTarget(nullptr);
    targetBitmap_.Reset();

    const HRESULT hr = swapChain_->ResizeBuffers(
        2,
        widthPx_,
        heightPx_,
        DXGI_FORMAT_B8G8R8A8_UNORM,
        0);
    if (FAILED(hr)) {
        Logger::Instance().Warn(L"Graphics", L"ResizeBuffers failed: " + FormatHResult(hr));
        return hr;
    }

    return CreateSwapChainTargetBitmap(dpi_);
}

HRESULT GraphicsDevice::RecoverDevice(uint32_t widthPx, uint32_t heightPx, float dpi) {
    Logger::Instance().Warn(L"Graphics", L"Recovering graphics device after device loss...");
    widthPx_ = std::max<uint32_t>(1, widthPx);
    heightPx_ = std::max<uint32_t>(1, heightPx);
    dpi_ = dpi > 0.0f ? dpi : 96.0f;

    if (d2dContext_) {
        d2dContext_->SetTarget(nullptr);
    }
    targetBitmap_.Reset();
    swapChain_.Reset();
    d2dContext_.Reset();
    d2dDevice_.Reset();
    dxgiFactory_.Reset();
    dxgiDevice_.Reset();
    d3dContext_.Reset();
    d3dDevice_.Reset();

    const HRESULT hr = CreateDeviceDependentResources(widthPx_, heightPx_, dpi_);
    initialized_ = SUCCEEDED(hr);
    return hr;
}

void GraphicsDevice::TrimMemory() noexcept {
    if (dxgiDevice_) {
        dxgiDevice_->Trim();
    }
}

HRESULT GraphicsDevice::Present(UINT syncInterval, UINT flags) noexcept {
    if (!swapChain_) {
        return E_NOT_VALID_STATE;
    }
    return swapChain_->Present(syncInterval, flags);
}

}  // namespace dgc
