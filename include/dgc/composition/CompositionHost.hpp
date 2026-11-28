#pragma once

#include "dgc/utilities/ComPtr.hpp"

#include <dcomp.h>
#include <dxgi1_2.h>
#include <windows.h>

namespace dgc {

/// Manages the DirectComposition device, HWND target, and root visual bound to a DXGI swap chain.
class CompositionHost {
public:
    CompositionHost() = default;
    ~CompositionHost();

    CompositionHost(const CompositionHost&) = delete;
    CompositionHost& operator=(const CompositionHost&) = delete;

    HRESULT Initialize(HWND hwnd, IDXGIDevice* dxgiDevice, IDXGISwapChain1* swapChain);
    HRESULT RebindSwapChain(IDXGIDevice* dxgiDevice, IDXGISwapChain1* swapChain);
    HRESULT Commit() noexcept;
    void Shutdown();

    [[nodiscard]] bool IsInitialized() const noexcept { return dcompDevice_ != nullptr; }

private:
    HWND hwnd_ = nullptr;
    ComPtr<IDCompositionDevice> dcompDevice_;
    ComPtr<IDCompositionTarget> dcompTarget_;
    ComPtr<IDCompositionVisual> rootVisual_;
};

}  // namespace dgc
