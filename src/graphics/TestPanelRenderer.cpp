#include "dgc/graphics/TestPanelRenderer.hpp"
#include "dgc/utilities/HResult.hpp"

#include <algorithm>
#include <cstdio>

namespace dgc {

HRESULT TestPanelRenderer::Initialize(ID2D1DeviceContext* context, IDWriteFactory* dwriteFactory) {
    if (!context || !dwriteFactory) {
        return E_INVALIDARG;
    }

    dwriteFactory_ = dwriteFactory;

    DGC_RETURN_IF_FAILED(dwriteFactory_->CreateTextFormat(
        L"Segoe UI Variable Display",
        nullptr,
        DWRITE_FONT_WEIGHT_SEMI_BOLD,
        DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        16.0f,
        L"en-US",
        titleFormat_.ReleaseAndGetAddressOf()));
    titleFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(dwriteFactory_->CreateTextFormat(
        L"Segoe UI",
        nullptr,
        DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        12.5f,
        L"en-US",
        bodyFormat_.ReleaseAndGetAddressOf()));

    DGC_RETURN_IF_FAILED(dwriteFactory_->CreateTextFormat(
        L"Segoe UI",
        nullptr,
        DWRITE_FONT_WEIGHT_MEDIUM,
        DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        11.5f,
        L"en-US",
        smallFormat_.ReleaseAndGetAddressOf()));
    smallFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    smallFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(dwriteFactory_->CreateTextFormat(
        L"Tahoma",
        nullptr,
        DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        14.0f,
        L"fa-IR",
        persianSampleFormat_.ReleaseAndGetAddressOf()));
    persianSampleFormat_->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);
    persianSampleFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    persianSampleFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    return EnsureResources(context);
}

void TestPanelRenderer::InvalidateDeviceResources() {
    surfaceBrush_.Reset();
    borderBrush_.Reset();
    textPrimaryBrush_.Reset();
    textSecondaryBrush_.Reset();
    accentBrush_.Reset();
    buttonBrush_.Reset();
    buttonHoverBrush_.Reset();
    resourcesReady_ = false;
}

HRESULT TestPanelRenderer::EnsureResources(ID2D1DeviceContext* context) {
    if (resourcesReady_) {
        return S_OK;
    }

    DGC_RETURN_IF_FAILED(context->CreateSolidColorBrush(
        D2D1::ColorF(0.08f, 0.06f, 0.12f, 0.72f),
        surfaceBrush_.ReleaseAndGetAddressOf()));
    DGC_RETURN_IF_FAILED(context->CreateSolidColorBrush(
        D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.14f),
        borderBrush_.ReleaseAndGetAddressOf()));
    DGC_RETURN_IF_FAILED(context->CreateSolidColorBrush(
        D2D1::ColorF(0.97f, 0.97f, 0.99f, 0.96f),
        textPrimaryBrush_.ReleaseAndGetAddressOf()));
    DGC_RETURN_IF_FAILED(context->CreateSolidColorBrush(
        D2D1::ColorF(0.75f, 0.73f, 0.84f, 0.85f),
        textSecondaryBrush_.ReleaseAndGetAddressOf()));
    DGC_RETURN_IF_FAILED(context->CreateSolidColorBrush(
        D2D1::ColorF(0.55f, 0.44f, 0.95f, 0.90f),
        accentBrush_.ReleaseAndGetAddressOf()));
    DGC_RETURN_IF_FAILED(context->CreateSolidColorBrush(
        D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.08f),
        buttonBrush_.ReleaseAndGetAddressOf()));
    DGC_RETURN_IF_FAILED(context->CreateSolidColorBrush(
        D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.17f),
        buttonHoverBrush_.ReleaseAndGetAddressOf()));

    resourcesReady_ = true;
    return S_OK;
}

HRESULT TestPanelRenderer::Render(
    ID2D1DeviceContext* context,
    float widthDip,
    float heightDip,
    const TestPanelState& state) {
    if (!context) {
        return E_INVALIDARG;
    }
    DGC_RETURN_IF_FAILED(EnsureResources(context));

    // Adjust surface opacity depending on whether system backdrop is active behind us
    const float glassAlpha = state.backdrop.systemBackdropApplied ? 0.56f : 0.86f;
    surfaceBrush_->SetColor(D2D1::ColorF(0.075f, 0.055f, 0.115f, glassAlpha));

    context->BeginDraw();
    context->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));

    const float pad = 1.0f;
    const float radius = 14.0f;
    const D2D1_ROUNDED_RECT panelRect = D2D1::RoundedRect(
        D2D1::RectF(pad, pad, std::max(pad + 1.0f, widthDip - pad), std::max(pad + 1.0f, heightDip - pad)),
        radius,
        radius);

    context->FillRoundedRectangle(panelRect, surfaceBrush_.Get());
    context->DrawRoundedRectangle(panelRect, borderBrush_.Get(), 1.0f);

    // Header drag bar indicator
    const D2D1_ROUNDED_RECT dragPill = D2D1::RoundedRect(
        D2D1::RectF(widthDip * 0.5f - 22.0f, 9.0f, widthDip * 0.5f + 22.0f, 13.0f),
        2.0f,
        2.0f);
    context->FillRoundedRectangle(dragPill, borderBrush_.Get());

    const std::wstring title = L"Dual Glass Calendar  •  Phase 1";
    context->DrawText(
        title.c_str(),
        static_cast<UINT32>(title.size()),
        titleFormat_.Get(),
        D2D1::RectF(20.0f, 22.0f, widthDip - 20.0f, 52.0f),
        textPrimaryBrush_.Get());

    // Sample Dual-Date preview card to validate RTL + premultiplied alpha typography
    const D2D1_ROUNDED_RECT previewCard = D2D1::RoundedRect(
        D2D1::RectF(20.0f, 58.0f, widthDip - 20.0f, 122.0f),
        10.0f,
        10.0f);
    context->FillRoundedRectangle(previewCard, buttonBrush_.Get());
    context->DrawRoundedRectangle(previewCard, borderBrush_.Get(), 0.75f);

    const std::wstring previewLatin = L"28 Nov 2026";
    context->DrawText(
        previewLatin.c_str(),
        static_cast<UINT32>(previewLatin.size()),
        titleFormat_.Get(),
        D2D1::RectF(28.0f, 64.0f, widthDip - 28.0f, 90.0f),
        textPrimaryBrush_.Get());

    const std::wstring previewPersian = L"۷ آذر ۱۴۰۵  —  DirectWrite RTL";
    context->DrawText(
        previewPersian.c_str(),
        static_cast<UINT32>(previewPersian.size()),
        persianSampleFormat_.Get(),
        D2D1::RectF(28.0f, 90.0f, widthDip - 28.0f, 118.0f),
        textSecondaryBrush_.Get());

    // Diagnostic telemetry readout
    wchar_t infoBuf[512]{};
    _snwprintf_s(
        infoBuf,
        _TRUNCATE,
        L"OS: %s\n"
        L"Pipeline: DXGI Flip-Model + DirectComposition\n"
        L"WS_EX_NOREDIRECTIONBITMAP: %s\n"
        L"Backdrop Requested: %s\n"
        L"Backdrop Active: %s (%s)\n"
        L"DPI: %.0f (%.0f%%)   Size: %u x %u px\n"
        L"TopMost: %s   Locked: %s   Draws: %llu",
        state.osVersion.ToString().c_str(),
        state.noRedirectionBitmap ? L"Enabled" : L"Disabled",
        BackdropController::ModeToDisplayName(state.backdrop.requestedMode),
        BackdropController::ModeToDisplayName(state.backdrop.effectiveMode),
        state.backdrop.systemBackdropApplied ? L"DWM Active" : L"Fallback",
        state.dpi,
        (state.dpi / 96.0f) * 100.0f,
        state.widthPx,
        state.heightPx,
        state.alwaysOnTop ? L"Yes" : L"No",
        state.positionLocked ? L"Yes" : L"No",
        static_cast<unsigned long long>(state.renderCount));

    const std::wstring infoStr(infoBuf);
    context->DrawText(
        infoStr.c_str(),
        static_cast<UINT32>(infoStr.size()),
        bodyFormat_.Get(),
        D2D1::RectF(20.0f, 134.0f, widthDip - 20.0f, heightDip - 108.0f),
        textSecondaryBrush_.Get());

    // Interactive validation buttons (2x2 grid at bottom)
    buttons_.clear();
    const float marginX = 20.0f;
    const float gap = 8.0f;
    const float btnH = 34.0f;
    const float btnW = std::max(60.0f, (widthDip - 2.0f * marginX - gap) * 0.5f);
    const float row1Y = heightDip - 96.0f;
    const float row2Y = heightDip - 54.0f;

    buttons_.push_back({
        TestButtonId::CycleBackdrop,
        D2D1::RectF(marginX, row1Y, marginX + btnW, row1Y + btnH),
        std::wstring(L"Backdrop: ") + BackdropController::ModeToDisplayName(state.backdrop.effectiveMode)
    });
    buttons_.push_back({
        TestButtonId::ToggleTopMost,
        D2D1::RectF(marginX + btnW + gap, row1Y, marginX + 2.0f * btnW + gap, row1Y + btnH),
        state.alwaysOnTop ? L"TopMost: ON" : L"TopMost: OFF"
    });
    buttons_.push_back({
        TestButtonId::ToggleLock,
        D2D1::RectF(marginX, row2Y, marginX + btnW, row2Y + btnH),
        state.positionLocked ? L"Position: Locked" : L"Position: Free"
    });
    buttons_.push_back({
        TestButtonId::HideToTray,
        D2D1::RectF(marginX + btnW + gap, row2Y, marginX + 2.0f * btnW + gap, row2Y + btnH),
        L"Minimize to Tray"
    });

    for (const auto& btn : buttons_) {
        const bool hovered = (btn.id == state.hoveredButton);
        const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(btn.rect, 8.0f, 8.0f);
        context->FillRoundedRectangle(rr, hovered ? buttonHoverBrush_.Get() : buttonBrush_.Get());
        context->DrawRoundedRectangle(rr, hovered ? accentBrush_.Get() : borderBrush_.Get(), 1.0f);
        context->DrawText(
            btn.label.c_str(),
            static_cast<UINT32>(btn.label.size()),
            smallFormat_.Get(),
            btn.rect,
            textPrimaryBrush_.Get());
    }

    const HRESULT endHr = context->EndDraw();
    if (endHr == D2DERR_RECREATE_TARGET) {
        InvalidateDeviceResources();
    }
    return endHr;
}

TestButtonId TestPanelRenderer::HitTestButton(float xDip, float yDip) const noexcept {
    for (const auto& btn : buttons_) {
        if (xDip >= btn.rect.left && xDip <= btn.rect.right &&
            yDip >= btn.rect.top && yDip <= btn.rect.bottom) {
            return btn.id;
        }
    }
    return TestButtonId::None;
}

bool TestPanelRenderer::IsInteractivePoint(float xDip, float yDip) const noexcept {
    return HitTestButton(xDip, yDip) != TestButtonId::None;
}

}  // namespace dgc
