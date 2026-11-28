#include "dgc/graphics/DesktopBackdropSampler.hpp"
#include "dgc/utilities/HResult.hpp"
#include "dgc/utilities/Logger.hpp"
#include "dgc/utilities/WindowsVersion.hpp"

#include <algorithm>

namespace dgc {

namespace {

#ifndef WDA_EXCLUDEFROMCAPTURE
constexpr DWORD kWdaExcludeFromCapture = 0x00000011;
#else
constexpr DWORD kWdaExcludeFromCapture = WDA_EXCLUDEFROMCAPTURE;
#endif

}  // namespace

DesktopBackdropSampler::~DesktopBackdropSampler() {
    Shutdown();
}

bool DesktopBackdropSampler::SetExcludeFromCapture(HWND hwnd, bool exclude) {
    if (!hwnd || !::IsWindow(hwnd)) {
        return false;
    }
    const WindowsVersionInfo ver = QueryWindowsVersion();
    // WDA_EXCLUDEFROMCAPTURE requires Windows 10 Version 2004 (build 19041) or newer.
    if (ver.major < 10 || (ver.major == 10 && ver.build < 19041)) {
        excludeApplied_ = false;
        return false;
    }
    const BOOL ok = ::SetWindowDisplayAffinity(hwnd, exclude ? kWdaExcludeFromCapture : WDA_NONE);
    excludeApplied_ = (exclude && ok != FALSE);
    return ok != FALSE;
}

HRESULT DesktopBackdropSampler::Initialize(HWND hwnd, IDXGIDevice* dxgiDevice, ID2D1DeviceContext* d2dContext) {
    Shutdown();

    if (!dxgiDevice || !d2dContext) {
        return E_INVALIDARG;
    }

    dxgiDevice_ = dxgiDevice;
    d2dContext_ = d2dContext;
    DGC_RETURN_IF_FAILED(dxgiDevice_->QueryInterface(__uuidof(ID3D11Device), reinterpret_cast<void**>(d3dDevice_.ReleaseAndGetAddressOf())));
    d3dDevice_->GetImmediateContext(d3dContext_.ReleaseAndGetAddressOf());

    if (hwnd && !SetExcludeFromCapture(hwnd, true)) {
        supported_ = false;
        statusReason_ = L"WDA_EXCLUDEFROMCAPTURE unavailable (requires Win10 2004+)";
        Logger::Instance().Info(L"LiquidGlass", statusReason_);
        return S_FALSE;
    }

    const HRESULT hr = EnsureDuplicationForWindow(hwnd);
    if (FAILED(hr)) {
        supported_ = false;
        statusReason_ = L"Desktop Duplication unavailable (" + FormatHResult(hr) + L"); using Acrylic/Optical fallback";
        Logger::Instance().Info(L"LiquidGlass", statusReason_);
        return S_FALSE;
    }

    supported_ = true;
    statusReason_ = L"Live IDXGIOutputDuplication + WDA_EXCLUDEFROMCAPTURE active";
    Logger::Instance().Info(L"LiquidGlass", statusReason_);
    return S_OK;
}

void DesktopBackdropSampler::Shutdown() {
    backdropBitmap_.Reset();
    regionTexture_.Reset();
    duplication_.Reset();
    d2dContext_.Reset();
    d3dContext_.Reset();
    d3dDevice_.Reset();
    dxgiDevice_.Reset();
    duplicatedMonitor_ = nullptr;
    texWidth_ = 0;
    texHeight_ = 0;
    supported_ = false;
}

HRESULT DesktopBackdropSampler::EnsureDuplicationForWindow(HWND hwnd) {
    if (!dxgiDevice_ || !d3dDevice_) {
        return E_NOT_VALID_STATE;
    }

    const HMONITOR targetMonitor = hwnd
                                       ? ::MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY)
                                       : ::MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    if (duplication_ && targetMonitor == duplicatedMonitor_) {
        return S_OK;
    }

    duplication_.Reset();
    duplicatedMonitor_ = nullptr;

    ComPtr<IDXGIAdapter> adapter;
    DGC_RETURN_IF_FAILED(dxgiDevice_->GetAdapter(adapter.ReleaseAndGetAddressOf()));

    for (UINT i = 0;; ++i) {
        ComPtr<IDXGIOutput> output;
        if (adapter->EnumOutputs(i, output.ReleaseAndGetAddressOf()) == DXGI_ERROR_NOT_FOUND) {
            break;
        }
        DXGI_OUTPUT_DESC desc{};
        if (FAILED(output->GetDesc(&desc))) {
            continue;
        }
        if (desc.Monitor == targetMonitor || !hwnd) {
            ComPtr<IDXGIOutput1> output1;
            DGC_RETURN_IF_FAILED(output.As(&output1));
            DGC_RETURN_IF_FAILED(output1->DuplicateOutput(d3dDevice_.Get(), duplication_.ReleaseAndGetAddressOf()));
            duplicatedMonitor_ = desc.Monitor;
            outputDesktopBounds_ = desc.DesktopCoordinates;
            return S_OK;
        }
    }

    return DXGI_ERROR_NOT_FOUND;
}

HRESULT DesktopBackdropSampler::EnsureRegionTexture(uint32_t widthPx, uint32_t heightPx, float dpi) {
    widthPx = std::max<uint32_t>(1, widthPx);
    heightPx = std::max<uint32_t>(1, heightPx);

    if (regionTexture_ && backdropBitmap_ && texWidth_ == widthPx && texHeight_ == heightPx) {
        return S_OK;
    }

    backdropBitmap_.Reset();
    regionTexture_.Reset();

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = widthPx;
    desc.Height = heightPx;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    DGC_RETURN_IF_FAILED(d3dDevice_->CreateTexture2D(&desc, nullptr, regionTexture_.ReleaseAndGetAddressOf()));

    ComPtr<IDXGISurface> surface;
    DGC_RETURN_IF_FAILED(regionTexture_.As(&surface));

    const D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
        dpi,
        dpi);

    DGC_RETURN_IF_FAILED(d2dContext_->CreateBitmapFromDxgiSurface(surface.Get(), &props, backdropBitmap_.ReleaseAndGetAddressOf()));
    texWidth_ = widthPx;
    texHeight_ = heightPx;
    return S_OK;
}

HRESULT DesktopBackdropSampler::CaptureBehindWindow(HWND hwnd) {
    if (!supported_ || !excludeApplied_ || !hwnd || !::IsWindow(hwnd)) {
        return S_FALSE;
    }

    if (FAILED(EnsureDuplicationForWindow(hwnd))) {
        supported_ = false;
        return S_FALSE;
    }

    RECT winRect{};
    if (!::GetWindowRect(hwnd, &winRect)) {
        return HRESULT_FROM_WIN32(::GetLastError());
    }
    const int winW = std::max<int>(1, winRect.right - winRect.left);
    const int winH = std::max<int>(1, winRect.bottom - winRect.top);

    float dpiX = 96.0f, dpiY = 96.0f;
    d2dContext_->GetDpi(&dpiX, &dpiY);
    DGC_RETURN_IF_FAILED(EnsureRegionTexture(static_cast<uint32_t>(winW), static_cast<uint32_t>(winH), dpiX));

    DXGI_OUTDUPL_FRAME_INFO frameInfo{};
    ComPtr<IDXGIResource> desktopRes;
    HRESULT hr = duplication_->AcquireNextFrame(16, &frameInfo, desktopRes.ReleaseAndGetAddressOf());
    if (hr == DXGI_ERROR_WAIT_TIMEOUT) {
        // Desktop has not changed since last captured frame; existing backdropBitmap_ remains valid.
        return S_OK;
    }
    if (hr == DXGI_ERROR_ACCESS_LOST) {
        duplication_.Reset();
        return S_FALSE;
    }
    if (FAILED(hr)) {
        return hr;
    }

    ComPtr<ID3D11Texture2D> desktopTex;
    hr = desktopRes.As(&desktopTex);
    if (SUCCEEDED(hr) && desktopTex) {
        D3D11_TEXTURE2D_DESC dtDesc{};
        desktopTex->GetDesc(&dtDesc);

        const LONG relLeft = winRect.left - outputDesktopBounds_.left;
        const LONG relTop = winRect.top - outputDesktopBounds_.top;
        const UINT srcLeft = static_cast<UINT>(std::clamp<LONG>(relLeft, 0, static_cast<LONG>(dtDesc.Width - 1)));
        const UINT srcTop = static_cast<UINT>(std::clamp<LONG>(relTop, 0, static_cast<LONG>(dtDesc.Height - 1)));
        const UINT srcRight = static_cast<UINT>(std::clamp<LONG>(relLeft + winW, static_cast<LONG>(srcLeft + 1), static_cast<LONG>(dtDesc.Width)));
        const UINT srcBottom = static_cast<UINT>(std::clamp<LONG>(relTop + winH, static_cast<LONG>(srcTop + 1), static_cast<LONG>(dtDesc.Height)));

        D3D11_BOX srcBox{srcLeft, srcTop, 0, srcRight, srcBottom, 1};
        d3dContext_->CopySubresourceRegion(regionTexture_.Get(), 0, 0, 0, 0, desktopTex.Get(), 0, &srcBox);
    }

    duplication_->ReleaseFrame();
    return hr;
}

}  // namespace dgc
