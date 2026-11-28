#include "dgc/composition/CompositionHost.hpp"
#include "dgc/utilities/HResult.hpp"
#include "dgc/utilities/Logger.hpp"

namespace dgc {

CompositionHost::~CompositionHost() {
    Shutdown();
}

HRESULT CompositionHost::Initialize(HWND hwnd, IDXGIDevice* dxgiDevice, IDXGISwapChain1* swapChain) {
    Shutdown();

    if (!hwnd || !dxgiDevice || !swapChain) {
        return E_INVALIDARG;
    }

    hwnd_ = hwnd;
    HRESULT hr = ::DCompositionCreateDevice(
        dxgiDevice,
        __uuidof(IDCompositionDevice),
        reinterpret_cast<void**>(dcompDevice_.ReleaseAndGetAddressOf()));
    if (FAILED(hr)) {
        Logger::Instance().Error(L"Composition", L"DCompositionCreateDevice failed: " + FormatHResult(hr));
        return hr;
    }

    hr = dcompDevice_->CreateTargetForHwnd(hwnd_, TRUE, dcompTarget_.ReleaseAndGetAddressOf());
    if (FAILED(hr)) {
        Logger::Instance().Error(L"Composition", L"CreateTargetForHwnd failed: " + FormatHResult(hr));
        return hr;
    }

    hr = dcompDevice_->CreateVisual(rootVisual_.ReleaseAndGetAddressOf());
    if (FAILED(hr)) {
        Logger::Instance().Error(L"Composition", L"CreateVisual failed: " + FormatHResult(hr));
        return hr;
    }

    DGC_RETURN_IF_FAILED(rootVisual_->SetContent(swapChain));
    DGC_RETURN_IF_FAILED(dcompTarget_->SetRoot(rootVisual_.Get()));
    DGC_RETURN_IF_FAILED(dcompDevice_->Commit());

    Logger::Instance().Info(L"Composition", L"DirectComposition visual tree committed");
    return S_OK;
}

HRESULT CompositionHost::RebindSwapChain(IDXGIDevice* dxgiDevice, IDXGISwapChain1* swapChain) {
    if (!hwnd_) {
        return E_NOT_VALID_STATE;
    }
    return Initialize(hwnd_, dxgiDevice, swapChain);
}

HRESULT CompositionHost::Commit() noexcept {
    if (!dcompDevice_) {
        return E_NOT_VALID_STATE;
    }
    return dcompDevice_->Commit();
}

void CompositionHost::Shutdown() {
    if (rootVisual_) {
        rootVisual_->SetContent(nullptr);
    }
    if (dcompTarget_) {
        dcompTarget_->SetRoot(nullptr);
    }
    if (dcompDevice_) {
        dcompDevice_->Commit();
    }
    rootVisual_.Reset();
    dcompTarget_.Reset();
    dcompDevice_.Reset();
    hwnd_ = nullptr;
}

}  // namespace dgc
