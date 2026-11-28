#pragma once

#include "dgc/composition/BackdropController.hpp"
#include "dgc/utilities/ComPtr.hpp"
#include "dgc/utilities/WindowsVersion.hpp"

#include <d2d1_1.h>
#include <dwrite.h>
#include <cstdint>
#include <string>
#include <vector>

namespace dgc {

enum class TestButtonId {
    None = 0,
    CycleBackdrop,
    ToggleTopMost,
    ToggleLock,
    HideToTray
};

struct TestPanelState {
    WindowsVersionInfo osVersion{};
    BackdropStatus backdrop{};
    float dpi = 96.0f;
    uint32_t widthPx = 0;
    uint32_t heightPx = 0;
    bool alwaysOnTop = false;
    bool positionLocked = false;
    bool noRedirectionBitmap = true;
    TestButtonId hoveredButton = TestButtonId::None;
    uint64_t renderCount = 0;
};

/// Phase 1 visual validation panel rendered with Direct2D + DirectWrite using premultiplied alpha.
class TestPanelRenderer {
public:
    TestPanelRenderer() = default;
    ~TestPanelRenderer() = default;

    HRESULT Initialize(ID2D1DeviceContext* context, IDWriteFactory* dwriteFactory);
    void InvalidateDeviceResources();

    HRESULT Render(
        ID2D1DeviceContext* context,
        float widthDip,
        float heightDip,
        const TestPanelState& state);

    [[nodiscard]] TestButtonId HitTestButton(float xDip, float yDip) const noexcept;
    [[nodiscard]] bool IsInteractivePoint(float xDip, float yDip) const noexcept;

private:
    struct ButtonRect {
        TestButtonId id = TestButtonId::None;
        D2D1_RECT_F rect{};
        std::wstring label;
    };

    HRESULT EnsureResources(ID2D1DeviceContext* context);

    ComPtr<IDWriteFactory> dwriteFactory_;
    ComPtr<IDWriteTextFormat> titleFormat_;
    ComPtr<IDWriteTextFormat> bodyFormat_;
    ComPtr<IDWriteTextFormat> smallFormat_;
    ComPtr<IDWriteTextFormat> persianSampleFormat_;

    ComPtr<ID2D1SolidColorBrush> surfaceBrush_;
    ComPtr<ID2D1SolidColorBrush> borderBrush_;
    ComPtr<ID2D1SolidColorBrush> textPrimaryBrush_;
    ComPtr<ID2D1SolidColorBrush> textSecondaryBrush_;
    ComPtr<ID2D1SolidColorBrush> accentBrush_;
    ComPtr<ID2D1SolidColorBrush> buttonBrush_;
    ComPtr<ID2D1SolidColorBrush> buttonHoverBrush_;

    std::vector<ButtonRect> buttons_;
    bool resourcesReady_ = false;
};

}  // namespace dgc
