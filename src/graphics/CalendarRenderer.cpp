#include "dgc/graphics/CalendarRenderer.hpp"
#include "dgc/calendar/CalendarConverter.hpp"
#include "dgc/utilities/HResult.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace dgc {

namespace {

std::wstring FormatQuickOpacity(float opacity) {
    wchar_t buf[32]{};
    _snwprintf_s(buf, _TRUNCATE, L"%d%%", static_cast<int>(std::lround(opacity * 100.0f)));
    return buf;
}

std::wstring FormatQuickRadius(float radiusDip) {
    wchar_t buf[32]{};
    _snwprintf_s(buf, _TRUNCATE, L"%dpx", static_cast<int>(std::lround(radiusDip)));
    return buf;
}

D2D1_COLOR_F WithAlpha(D2D1_COLOR_F c, float alpha) noexcept {
    c.a = std::clamp(alpha, 0.0f, 1.0f);
    return c;
}

}  // namespace

bool CalendarRenderer::GridCacheKey::Matches(const GridCacheKey& other) const noexcept {
    return activeMonth == other.activeMonth &&
           firstDayOfWeek == other.firstDayOfWeek &&
           primarySystem == other.primarySystem &&
           persianNumerals == other.persianNumerals &&
           std::abs(cellWidthDip - other.cellWidthDip) < 0.25f &&
           std::abs(cellHeightDip - other.cellHeightDip) < 0.25f &&
           std::abs(cardWidthDip - other.cardWidthDip) < 0.5f;
}

HRESULT CalendarRenderer::Initialize(
    ID2D1DeviceContext* context,
    IDWriteFactory* dwriteFactory,
    const FontManager* fontManager) {
    if (!context || !dwriteFactory || !fontManager) {
        return E_INVALIDARG;
    }
    dwriteFactory_ = dwriteFactory;
    fontManager_ = fontManager;
    InvalidateDeviceResources();
    InvalidateTextCache();
    return EnsureDeviceResources(context);
}

void CalendarRenderer::InvalidateDeviceResources() {
    solidBrush_.Reset();
    sheenBrush_.Reset();
    borderBrush_.Reset();
    noiseBrush_.Reset();
    noiseBitmap_.Reset();
    liquidGlassSurface_.InvalidateDeviceResources();
    cachedBorderOpacity_ = -1.0f;
    deviceResourcesReady_ = false;
}

void CalendarRenderer::InvalidateTextCache() {
    headerTitleLayout_.Reset();
    headerYearLayout_.Reset();
    headerSubLayout_.Reset();
    for (auto& l : weekdayLayouts_) l.Reset();
    for (auto& l : cellPrimaryLayouts_) l.Reset();
    for (auto& l : cellSecondaryLayouts_) l.Reset();
    layoutsValid_ = false;
}

HRESULT CalendarRenderer::EnsureDeviceResources(ID2D1DeviceContext* context) {
    if (deviceResourcesReady_) {
        return S_OK;
    }
    DGC_RETURN_IF_FAILED(context->CreateSolidColorBrush(
        D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f),
        solidBrush_.ReleaseAndGetAddressOf()));
    DGC_RETURN_IF_FAILED(EnsureNoiseResources(context));
    deviceResourcesReady_ = true;
    return S_OK;
}

HRESULT CalendarRenderer::EnsureNoiseResources(ID2D1DeviceContext* context) {
    if (noiseBitmap_ && noiseBrush_) {
        return S_OK;
    }

    constexpr uint32_t kSize = 128;
    std::array<uint32_t, kSize * kSize> pixels{};
    uint32_t seed = 0x5A17C93Du;
    for (uint32_t i = 0; i < kSize * kSize; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const uint8_t v = static_cast<uint8_t>((seed >> 24) & 0xFFu);
        // Subtle monochrome grain (premultiplied alpha with light speckle)
        const uint8_t alpha = (v > 148) ? static_cast<uint8_t>((v - 148) / 2) : 0;
        // BGRA premultiplied white grain
        pixels[i] = (static_cast<uint32_t>(alpha) << 24) |
                    (static_cast<uint32_t>(alpha) << 16) |
                    (static_cast<uint32_t>(alpha) << 8) |
                    static_cast<uint32_t>(alpha);
    }

    const D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));

    DGC_RETURN_IF_FAILED(context->CreateBitmap(
        D2D1::SizeU(kSize, kSize),
        pixels.data(),
        kSize * sizeof(uint32_t),
        &props,
        noiseBitmap_.ReleaseAndGetAddressOf()));

    const D2D1_BITMAP_BRUSH_PROPERTIES1 brushProps = D2D1::BitmapBrushProperties1(
        D2D1_EXTEND_MODE_WRAP,
        D2D1_EXTEND_MODE_WRAP,
        D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR);

    DGC_RETURN_IF_FAILED(context->CreateBitmapBrush(
        noiseBitmap_.Get(),
        &brushProps,
        nullptr,
        noiseBrush_.ReleaseAndGetAddressOf()));

    return S_OK;
}

HRESULT CalendarRenderer::EnsureTextFormats(float cardWidthDip, float cellHeightDip) {
    const float scale = std::clamp(std::min(cardWidthDip / 396.0f, cellHeightDip / 46.0f), 0.78f, 1.45f);
    if (headerTitleFormat_ && std::abs(scale - cachedFormatScale_) < 0.02f) {
        return S_OK;
    }

    cachedFormatScale_ = scale;
    const std::wstring& latinFamily = fontManager_->GetLatinFontFamily();
    const std::wstring& persianFamily = fontManager_->GetPersianFontFamily();

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextFormat(
        latinFamily, false, DWRITE_FONT_WEIGHT_LIGHT, 22.0f * scale, L"en-US", false,
        headerTitleFormat_.ReleaseAndGetAddressOf()));
    headerTitleFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextFormat(
        persianFamily, true, DWRITE_FONT_WEIGHT_REGULAR, 20.0f * scale, L"fa-IR", true,
        headerTitleFaFormat_.ReleaseAndGetAddressOf()));
    headerTitleFaFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
    headerTitleFaFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextFormat(
        latinFamily, false, DWRITE_FONT_WEIGHT_NORMAL, 14.0f * scale, L"en-US", false,
        headerYearFormat_.ReleaseAndGetAddressOf()));
    headerYearFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextFormat(
        persianFamily, true, DWRITE_FONT_WEIGHT_REGULAR, 13.5f * scale, L"fa-IR", true,
        headerYearFaFormat_.ReleaseAndGetAddressOf()));
    headerYearFaFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
    headerYearFaFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextFormat(
        persianFamily, true, DWRITE_FONT_WEIGHT_REGULAR, 11.4f * scale, L"fa-IR", true,
        headerSubFormat_.ReleaseAndGetAddressOf()));
    // In DirectWrite RTL reading direction, TRAILING aligns flush-left under the English header title.
    headerSubFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
    headerSubFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextFormat(
        latinFamily, false, DWRITE_FONT_WEIGHT_NORMAL, 11.4f * scale, L"en-US", false,
        headerSubEnFormat_.ReleaseAndGetAddressOf()));
    headerSubEnFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    headerSubEnFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextFormat(
        latinFamily, false, DWRITE_FONT_WEIGHT_NORMAL, 11.2f * scale, L"en-US", false,
        weekdayFormat_.ReleaseAndGetAddressOf()));
    weekdayFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    weekdayFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextFormat(
        persianFamily, true, DWRITE_FONT_WEIGHT_MEDIUM, 11.2f * scale, L"fa-IR", true,
        weekdayFaFormat_.ReleaseAndGetAddressOf()));
    weekdayFaFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    weekdayFaFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextFormat(
        latinFamily, false, DWRITE_FONT_WEIGHT_MEDIUM, 15.5f * scale, L"en-US", false,
        cellPrimaryFormat_.ReleaseAndGetAddressOf()));
    cellPrimaryFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    cellPrimaryFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextFormat(
        persianFamily, true, DWRITE_FONT_WEIGHT_MEDIUM, 15.5f * scale, L"fa-IR", true,
        cellPrimaryFaFormat_.ReleaseAndGetAddressOf()));
    cellPrimaryFaFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    cellPrimaryFaFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextFormat(
        persianFamily, true, DWRITE_FONT_WEIGHT_REGULAR, 9.6f * scale, L"fa-IR", true,
        cellSecondaryFormat_.ReleaseAndGetAddressOf()));
    cellSecondaryFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    cellSecondaryFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextFormat(
        latinFamily, false, DWRITE_FONT_WEIGHT_REGULAR, 9.4f * scale, L"en-US", false,
        cellSecondaryEnFormat_.ReleaseAndGetAddressOf()));
    cellSecondaryEnFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    cellSecondaryEnFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextFormat(
        latinFamily, false, DWRITE_FONT_WEIGHT_MEDIUM, 10.5f, L"en-US", false,
        smallUiFormat_.ReleaseAndGetAddressOf()));
    smallUiFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    smallUiFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    InvalidateTextCache();
    return S_OK;
}

HRESULT CalendarRenderer::EnsureGridTextLayouts(
    const calendar::CalendarGrid& grid,
    const calendar::DualCalendarEngine& engine,
    const GlassAppearance& appearance,
    const D2D1_RECT_F& cardRect,
    float cellW,
    float cellH) {
    const float cardW = cardRect.right - cardRect.left;
    DGC_RETURN_IF_FAILED(EnsureTextFormats(cardW, cellH));

    const GridCacheKey nextKey{
        grid.activeMonth,
        grid.firstDayOfWeek,
        appearance.primarySystem,
        appearance.persianNumerals,
        cellW,
        cellH,
        cardW
    };
    if (layoutsValid_ && cacheKey_.Matches(nextKey)) {
        return S_OK;
    }

    cacheKey_ = nextKey;
    ++layoutRebuildCount_;

    const calendar::DualHeaderSpan span = engine.GetHeaderSpan();
    std::wstring primaryTitle;
    std::wstring primaryYear;
    std::wstring secondarySub;

    if (appearance.primarySystem == calendar::CalendarSystem::Gregorian) {
        primaryTitle = std::wstring(calendar::CalendarConverter::GetGregorianMonthNameEn(grid.activeMonth.month));
        primaryYear = std::to_wstring(grid.activeMonth.year);

        const std::wstring mStart(calendar::CalendarConverter::GetJalaliMonthNameFa(span.secondaryStartMonth));
        const std::wstring mEnd(calendar::CalendarConverter::GetJalaliMonthNameFa(span.secondaryEndMonth));
        const std::wstring yStr = calendar::CalendarConverter::FormatInteger(span.secondaryEndYear, appearance.persianNumerals);
        if (span.secondaryStartMonth == span.secondaryEndMonth) {
            secondarySub = mStart + L" " + yStr;
        } else {
            secondarySub = mStart + L" – " + mEnd + L" " + yStr;
        }
    } else {
        primaryTitle = std::wstring(calendar::CalendarConverter::GetJalaliMonthNameFa(grid.activeMonth.month));
        primaryYear = calendar::CalendarConverter::FormatInteger(grid.activeMonth.year, appearance.persianNumerals);

        const std::wstring mStart(calendar::CalendarConverter::GetGregorianMonthNameEn(span.secondaryStartMonth));
        const std::wstring mEnd(calendar::CalendarConverter::GetGregorianMonthNameEn(span.secondaryEndMonth));
        const std::wstring yStr = std::to_wstring(span.secondaryEndYear);
        if (span.secondaryStartMonth == span.secondaryEndMonth) {
            secondarySub = mStart + L" " + yStr;
        } else {
            secondarySub = mStart + L" – " + mEnd + L" " + yStr;
        }
    }

    const bool isJalaliPrimary = (appearance.primarySystem == calendar::CalendarSystem::Jalali);

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextLayout(
        primaryTitle,
        isJalaliPrimary ? headerTitleFaFormat_.Get() : headerTitleFormat_.Get(),
        cardW * 0.55f,
        30.0f,
        headerTitleLayout_.ReleaseAndGetAddressOf()));

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextLayout(
        primaryYear,
        isJalaliPrimary ? headerYearFaFormat_.Get() : headerYearFormat_.Get(),
        80.0f,
        24.0f,
        headerYearLayout_.ReleaseAndGetAddressOf()));

    DGC_RETURN_IF_FAILED(fontManager_->CreateTextLayout(
        secondarySub,
        isJalaliPrimary ? headerSubEnFormat_.Get() : headerSubFormat_.Get(),
        cardW * 0.65f,
        20.0f,
        headerSubLayout_.ReleaseAndGetAddressOf()));

    for (int col = 0; col < calendar::CalendarGrid::kCols; ++col) {
        const calendar::Weekday wd = grid.weekdayHeaders[static_cast<size_t>(col)];
        const std::wstring label(
            isJalaliPrimary
                ? calendar::CalendarConverter::GetWeekdayShortNameFa(wd)
                : calendar::CalendarConverter::GetWeekdayShortNameEn(wd));
        DGC_RETURN_IF_FAILED(fontManager_->CreateTextLayout(
            label,
            isJalaliPrimary ? weekdayFaFormat_.Get() : weekdayFormat_.Get(),
            cellW,
            24.0f,
            weekdayLayouts_[static_cast<size_t>(col)].ReleaseAndGetAddressOf()));
    }

    const float primaryH = std::max(14.0f, cellH * 0.56f);
    const float secondaryH = std::max(10.0f, cellH * 0.36f);

    for (size_t i = 0; i < grid.cells.size(); ++i) {
        const auto& cell = grid.cells[i];
        std::wstring primaryText;
        std::wstring secondaryText;

        if (!isJalaliPrimary) {
            primaryText = std::to_wstring(cell.date.gregorian.day);
            const std::wstring jDay = calendar::CalendarConverter::FormatInteger(cell.date.jalali.day, appearance.persianNumerals);
            const std::wstring jMonth(calendar::CalendarConverter::GetJalaliMonthNameFa(cell.date.jalali.month));
            secondaryText = jDay + L" " + jMonth;
        } else {
            primaryText = calendar::CalendarConverter::FormatInteger(cell.date.jalali.day, appearance.persianNumerals);
            const std::wstring gDay = std::to_wstring(cell.date.gregorian.day);
            const std::wstring gMonth(calendar::CalendarConverter::GetGregorianMonthNameEn(cell.date.gregorian.month).substr(0, 3));
            secondaryText = gDay + L" " + gMonth;
        }

        DGC_RETURN_IF_FAILED(fontManager_->CreateTextLayout(
            primaryText,
            isJalaliPrimary ? cellPrimaryFaFormat_.Get() : cellPrimaryFormat_.Get(),
            cellW,
            primaryH,
            cellPrimaryLayouts_[i].ReleaseAndGetAddressOf()));

        DGC_RETURN_IF_FAILED(fontManager_->CreateTextLayout(
            secondaryText,
            isJalaliPrimary ? cellSecondaryEnFormat_.Get() : cellSecondaryFormat_.Get(),
            cellW + 4.0f,
            secondaryH,
            cellSecondaryLayouts_[i].ReleaseAndGetAddressOf()));
    }

    layoutsValid_ = true;
    return S_OK;
}

void CalendarRenderer::DrawCardSurface(
    ID2D1DeviceContext* context,
    const D2D1_RECT_F& cardRect,
    float cornerRadius,
    const GlassAppearance& appearance,
    const BackdropStatus& backdropStatus) {
    const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(cardRect, cornerRadius, cornerRadius);

    // Soft outer drop shadow when rendering in per-pixel alpha fallback (outside DWM shadow)
    // Kept strictly within outerMargin (14 DIP) so swap-chain edges never clip the shadow.
    if (!backdropStatus.systemBackdropApplied && appearance.shadowIntensity > 0.01f) {
        for (int s = 5; s >= 1; --s) {
            const float spread = static_cast<float>(s) * 2.0f;
            const float alpha = (0.042f * appearance.shadowIntensity) * static_cast<float>(6 - s) / 5.0f;
            solidBrush_->SetColor(D2D1::ColorF(0.01f, 0.008f, 0.03f, alpha));
            const D2D1_ROUNDED_RECT shadowRect = D2D1::RoundedRect(
                D2D1::RectF(
                    cardRect.left - spread * 0.65f,
                    cardRect.top - spread * 0.25f + 1.5f,
                    cardRect.right + spread * 0.65f,
                    cardRect.bottom + spread * 0.85f + 1.5f),
                cornerRadius + spread * 0.4f,
                cornerRadius + spread * 0.4f);
            context->FillRoundedRectangle(shadowRect, solidBrush_.Get());
        }
    }

    // Base frosted tint layer
    const float effectiveOpacity = backdropStatus.systemBackdropApplied
                                       ? std::clamp(appearance.opacity * 0.78f, 0.12f, 0.92f)
                                       : std::clamp(0.45f + appearance.opacity * 0.50f, 0.35f, 0.96f);

    const float tintFactor = std::clamp(appearance.tintIntensity, 0.0f, 1.0f);
    D2D1_COLOR_F baseTint = appearance.tintColor;
    baseTint.r *= (0.4f + 0.6f * tintFactor);
    baseTint.g *= (0.4f + 0.6f * tintFactor);
    baseTint.b *= (0.4f + 0.6f * tintFactor);
    baseTint.a = effectiveOpacity;

    solidBrush_->SetColor(baseTint);
    context->FillRoundedRectangle(rr, solidBrush_.Get());

    const bool needCardBrushes =
        !sheenBrush_ || !borderBrush_ ||
        std::abs(cachedBrushCardRect_.left - cardRect.left) > 0.5f ||
        std::abs(cachedBrushCardRect_.top - cardRect.top) > 0.5f ||
        std::abs(cachedBrushCardRect_.right - cardRect.right) > 0.5f ||
        std::abs(cachedBrushCardRect_.bottom - cardRect.bottom) > 0.5f ||
        std::abs(cachedBorderOpacity_ - appearance.borderOpacity) > 0.01f ||
        cachedSystemBackdrop_ != backdropStatus.systemBackdropApplied;

    if (needCardBrushes) {
        cachedBrushCardRect_ = cardRect;
        cachedBorderOpacity_ = appearance.borderOpacity;
        cachedSystemBackdrop_ = backdropStatus.systemBackdropApplied;

        ComPtr<ID2D1GradientStopCollection> sheenStops;
        const D2D1_GRADIENT_STOP stops[3] = {
            {0.0f, D2D1::ColorF(0.86f, 0.84f, 0.96f, backdropStatus.systemBackdropApplied ? 0.14f : 0.20f)},
            {0.48f, D2D1::ColorF(0.45f, 0.40f, 0.65f, 0.05f)},
            {1.0f, D2D1::ColorF(0.04f, 0.03f, 0.08f, 0.12f)}
        };
        if (SUCCEEDED(context->CreateGradientStopCollection(stops, 3, sheenStops.ReleaseAndGetAddressOf()))) {
            context->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(
                    D2D1::Point2F(cardRect.left, cardRect.top),
                    D2D1::Point2F(cardRect.right, cardRect.bottom)),
                sheenStops.Get(),
                sheenBrush_.ReleaseAndGetAddressOf());
        }

        const float bo = std::clamp(appearance.borderOpacity, 0.0f, 1.0f);
        ComPtr<ID2D1GradientStopCollection> borderStops;
        const D2D1_GRADIENT_STOP bStops[3] = {
            {0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, std::min(1.0f, bo * 1.35f))},
            {0.55f, D2D1::ColorF(0.85f, 0.82f, 0.98f, bo * 0.55f)},
            {1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, bo * 0.35f)}
        };
        if (SUCCEEDED(context->CreateGradientStopCollection(bStops, 3, borderStops.ReleaseAndGetAddressOf()))) {
            context->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(
                    D2D1::Point2F(cardRect.left, cardRect.top),
                    D2D1::Point2F(cardRect.right, cardRect.bottom)),
                borderStops.Get(),
                borderBrush_.ReleaseAndGetAddressOf());
        }
    }

    // Reference-inspired soft diagonal frosted ambient sheen
    if (sheenBrush_) {
        context->FillRoundedRectangle(rr, sheenBrush_.Get());
    }

    // Subtle frosted glass micro-noise texture
    if (noiseBrush_ && appearance.noiseIntensity > 0.002f) {
        noiseBrush_->SetOpacity(std::clamp(appearance.noiseIntensity * 2.2f, 0.0f, 0.45f));
        context->FillRoundedRectangle(rr, noiseBrush_.Get());
    }

    // Specular 1px glass rim (brighter top-left highlight fading to subtle bottom-right rim)
    if (borderBrush_ && appearance.borderOpacity > 0.005f) {
        context->DrawRoundedRectangle(rr, borderBrush_.Get(), 1.0f);
    }
}

void CalendarRenderer::DrawChevron(
    ID2D1DeviceContext* context,
    const D2D1_RECT_F& btnRect,
    bool leftArrow,
    bool hovered) {
    if (hovered) {
        solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.14f));
        const float cx = (btnRect.left + btnRect.right) * 0.5f;
        const float cy = (btnRect.top + btnRect.bottom) * 0.5f;
        const float r = std::min(btnRect.right - btnRect.left, btnRect.bottom - btnRect.top) * 0.46f;
        context->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), solidBrush_.Get());
    }

    const float cx = (btnRect.left + btnRect.right) * 0.5f;
    const float cy = (btnRect.top + btnRect.bottom) * 0.5f;
    const float dx = 3.2f;
    const float dy = 5.4f;

    solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, hovered ? 0.98f : 0.78f));
    if (leftArrow) {
        context->DrawLine(D2D1::Point2F(cx + dx, cy - dy), D2D1::Point2F(cx - dx, cy), solidBrush_.Get(), 1.5f);
        context->DrawLine(D2D1::Point2F(cx - dx, cy), D2D1::Point2F(cx + dx, cy + dy), solidBrush_.Get(), 1.5f);
    } else {
        context->DrawLine(D2D1::Point2F(cx - dx, cy - dy), D2D1::Point2F(cx + dx, cy), solidBrush_.Get(), 1.5f);
        context->DrawLine(D2D1::Point2F(cx + dx, cy), D2D1::Point2F(cx - dx, cy + dy), solidBrush_.Get(), 1.5f);
    }
}

void CalendarRenderer::DrawQuickControls(
    ID2D1DeviceContext* context,
    const D2D1_RECT_F& barRect,
    const GlassAppearance& appearance,
    const BackdropStatus& backdropStatus,
    const CalendarHitResult& hoveredHit) {
    solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.12f));
    context->DrawLine(
        D2D1::Point2F(barRect.left, barRect.top),
        D2D1::Point2F(barRect.right, barRect.top),
        solidBrush_.Get(),
        1.0f);

    const float w = barRect.right - barRect.left;
    const float gap = 6.0f;
    const float row1Y = barRect.top + 8.0f;
    const float rowH = 26.0f;
    const float chipW = (w - 2.0f * gap) / 3.0f;

    buttons_.push_back({
        CalendarHitKind::QuickBackdrop,
        D2D1::RectF(barRect.left, row1Y, barRect.left + chipW, row1Y + rowH),
        BackdropController::ModeToDisplayName(backdropStatus.effectiveMode)
    });
    buttons_.push_back({
        CalendarHitKind::QuickTint,
        D2D1::RectF(barRect.left + chipW + gap, row1Y, barRect.left + 2.0f * chipW + gap, row1Y + rowH),
        kTintPresets[appearance.tintPresetIndex % kTintPresets.size()].name
    });
    buttons_.push_back({
        CalendarHitKind::QuickSize,
        D2D1::RectF(barRect.left + 2.0f * (chipW + gap), row1Y, barRect.right, row1Y + rowH),
        kSizePresets[appearance.sizePresetIndex % kSizePresets.size()].name
    });

    const float row2Y = row1Y + rowH + 6.0f;
    const float halfW = (w - gap) * 0.5f;
    const float stepBtnW = 24.0f;

    // Opacity stepper (left half)
    const D2D1_RECT_F opLabelRect = D2D1::RectF(barRect.left, row2Y, barRect.left + halfW - 2.0f * stepBtnW - 6.0f, row2Y + rowH);
    buttons_.push_back({
        CalendarHitKind::QuickOpacityMinus,
        D2D1::RectF(opLabelRect.right + 2.0f, row2Y, opLabelRect.right + 2.0f + stepBtnW, row2Y + rowH),
        L"-"
    });
    buttons_.push_back({
        CalendarHitKind::QuickOpacityPlus,
        D2D1::RectF(opLabelRect.right + 4.0f + stepBtnW, row2Y, barRect.left + halfW, row2Y + rowH),
        L"+"
    });

    // Corner radius stepper (right half)
    const float rightStart = barRect.left + halfW + gap;
    const D2D1_RECT_F radLabelRect = D2D1::RectF(rightStart, row2Y, barRect.right - 2.0f * stepBtnW - 6.0f, row2Y + rowH);
    buttons_.push_back({
        CalendarHitKind::QuickRadiusMinus,
        D2D1::RectF(radLabelRect.right + 2.0f, row2Y, radLabelRect.right + 2.0f + stepBtnW, row2Y + rowH),
        L"-"
    });
    buttons_.push_back({
        CalendarHitKind::QuickRadiusPlus,
        D2D1::RectF(radLabelRect.right + 4.0f + stepBtnW, row2Y, barRect.right, row2Y + rowH),
        L"+"
    });

    // Draw labels
    solidBrush_->SetColor(D2D1::ColorF(0.86f, 0.84f, 0.96f, 0.80f));
    const std::wstring opStr = L"Opacity " + FormatQuickOpacity(appearance.opacity);
    context->DrawText(opStr.c_str(), static_cast<UINT32>(opStr.size()), smallUiFormat_.Get(), opLabelRect, solidBrush_.Get());
    const std::wstring radStr = L"Corner " + FormatQuickRadius(appearance.cornerRadiusDip);
    context->DrawText(radStr.c_str(), static_cast<UINT32>(radStr.size()), smallUiFormat_.Get(), radLabelRect, solidBrush_.Get());

    // Draw interactive quick buttons
    for (const auto& btn : buttons_) {
        if (static_cast<int>(btn.kind) < static_cast<int>(CalendarHitKind::QuickBackdrop)) {
            continue;
        }
        const bool hov = (hoveredHit.kind == btn.kind);
        const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(btn.rect, 7.0f, 7.0f);
        solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, hov ? 0.20f : 0.09f));
        context->FillRoundedRectangle(rr, solidBrush_.Get());
        solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, hov ? 0.42f : 0.16f));
        context->DrawRoundedRectangle(rr, solidBrush_.Get(), 0.75f);
        solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.92f));
        context->DrawText(btn.label.c_str(), static_cast<UINT32>(btn.label.size()), smallUiFormat_.Get(), btn.rect, solidBrush_.Get());
    }
}

HRESULT CalendarRenderer::Render(
    ID2D1DeviceContext* context,
    float widthDip,
    float heightDip,
    const calendar::DualCalendarEngine& engine,
    const GlassAppearance& appearance,
    const BackdropStatus& backdropStatus,
    const CalendarHitResult& hoveredHit,
    ID2D1Bitmap1* liquidBackdropBitmap,
    bool pointerActive,
    D2D1_POINT_2F pointerDip) {
    if (!context || !fontManager_) {
        return E_INVALIDARG;
    }

    DGC_RETURN_IF_FAILED(EnsureDeviceResources(context));
    buttons_.clear();

    const float outerMargin = backdropStatus.systemBackdropApplied ? 0.5f : 14.0f;
    const D2D1_RECT_F cardRect = D2D1::RectF(
        outerMargin,
        outerMargin,
        std::max(outerMargin + 40.0f, widthDip - outerMargin),
        std::max(outerMargin + 40.0f, heightDip - outerMargin));

    const float cardW = cardRect.right - cardRect.left;
    const float cardH = cardRect.bottom - cardRect.top;
    // When Windows 11 DWMWCP_ROUND is active behind a system backdrop, align the D2D card
    // radius with DWM's native ~8 DIP antialiased corner so shadow and backdrop edges match cleanly.
    const float targetRadius = (backdropStatus.systemBackdropApplied && backdropStatus.dwmRoundedCornersApplied)
                                   ? 8.0f
                                   : appearance.cornerRadiusDip;
    const float cornerRadius = std::clamp(targetRadius, 4.0f, std::min(cardW, cardH) * 0.25f);

    const float padX = std::clamp(cardW * 0.068f, 16.0f, 32.0f);
    const float padTop = std::clamp(cardH * 0.058f, 16.0f, 28.0f);
    const float padBottom = std::clamp(cardH * 0.048f, 12.0f, 22.0f);
    const float quickBarH = appearance.showQuickControls ? 74.0f : 0.0f;

    const float contentLeft = cardRect.left + padX;
    const float contentRight = cardRect.right - padX;
    const float contentW = std::max(80.0f, contentRight - contentLeft);

    const float headerH = 44.0f;
    const float weekdayH = 24.0f;
    const float gridTop = cardRect.top + padTop + headerH + 6.0f + weekdayH + 4.0f;
    const float gridBottom = cardRect.bottom - padBottom - quickBarH;
    const float gridH = std::max(120.0f, gridBottom - gridTop);

    const float cellW = contentW / static_cast<float>(calendar::CalendarGrid::kCols);
    const float cellH = gridH / static_cast<float>(calendar::CalendarGrid::kRows);

    const calendar::CalendarGrid grid = engine.BuildMonthGrid();
    DGC_RETURN_IF_FAILED(EnsureGridTextLayouts(grid, engine, appearance, cardRect, cellW, cellH));

    context->BeginDraw();
    context->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));

    if (appearance.backdropMode == BackdropMode::LiquidGlass) {
        ComPtr<ID2D1Factory> baseFactory;
        context->GetFactory(baseFactory.ReleaseAndGetAddressOf());
        ComPtr<ID2D1Factory1> factory1;
        baseFactory.As(&factory1);

        float dpiX = 96.0f, dpiY = 96.0f;
        context->GetDpi(&dpiX, &dpiY);

        liquidGlassSurface_.Render(
            context,
            factory1.Get(),
            cardRect,
            cornerRadius,
            dpiX,
            appearance,
            liquidBackdropBitmap,
            backdropStatus.systemBackdropApplied,
            noiseBrush_.Get(),
            pointerActive,
            pointerDip);
    } else {
        DrawCardSurface(context, cardRect, cornerRadius, appearance, backdropStatus);
    }

    // Header navigation buttons on top-right
    const float navSize = 26.0f;
    const float navY = cardRect.top + padTop + 2.0f;
    const D2D1_RECT_F settingsRect = D2D1::RectF(contentRight - navSize, navY, contentRight, navY + navSize);
    const D2D1_RECT_F nextRect = D2D1::RectF(settingsRect.left - 4.0f - navSize, navY, settingsRect.left - 4.0f, navY + navSize);
    const D2D1_RECT_F prevRect = D2D1::RectF(nextRect.left - 2.0f - navSize, navY, nextRect.left - 2.0f, navY + navSize);
    const D2D1_RECT_F todayRect = D2D1::RectF(prevRect.left - 50.0f, navY + 2.0f, prevRect.left - 6.0f, navY + navSize - 2.0f);

    buttons_.push_back({CalendarHitKind::QuickControlsToggle, settingsRect, L""});
    buttons_.push_back({CalendarHitKind::NextMonth, nextRect, L""});
    buttons_.push_back({CalendarHitKind::PrevMonth, prevRect, L""});
    buttons_.push_back({CalendarHitKind::TodayButton, todayRect, L"Today"});

    // Header month + year + secondary Persian subtitle (top-left)
    if (headerTitleLayout_) {
        DWRITE_TEXT_METRICS tm{};
        headerTitleLayout_->GetMetrics(&tm);
        solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.94f));
        context->DrawTextLayout(
            D2D1::Point2F(contentLeft, cardRect.top + padTop),
            headerTitleLayout_.Get(),
            solidBrush_.Get());

        if (headerYearLayout_) {
            solidBrush_->SetColor(D2D1::ColorF(0.84f, 0.82f, 0.96f, 0.48f));
            context->DrawTextLayout(
                D2D1::Point2F(contentLeft + tm.left + tm.width + 8.0f, cardRect.top + padTop + 5.0f),
                headerYearLayout_.Get(),
                solidBrush_.Get());
        }
    }

    if (headerSubLayout_) {
        solidBrush_->SetColor(D2D1::ColorF(0.85f, 0.82f, 0.97f, 0.62f));
        context->DrawTextLayout(
            D2D1::Point2F(contentLeft, cardRect.top + padTop + 26.0f),
            headerSubLayout_.Get(),
            solidBrush_.Get());
    }

    // Today subtle pill
    {
        const bool todayHov = (hoveredHit.kind == CalendarHitKind::TodayButton);
        const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(todayRect, 11.0f, 11.0f);
        solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, todayHov ? 0.18f : 0.08f));
        context->FillRoundedRectangle(rr, solidBrush_.Get());
        solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, todayHov ? 0.40f : 0.14f));
        context->DrawRoundedRectangle(rr, solidBrush_.Get(), 0.75f);
        solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, todayHov ? 0.96f : 0.74f));
        context->DrawText(L"Today", 5, smallUiFormat_.Get(), todayRect, solidBrush_.Get());
    }

    // Minimalist chevrons (< >) matching reference
    DrawChevron(context, prevRect, true, hoveredHit.kind == CalendarHitKind::PrevMonth);
    DrawChevron(context, nextRect, false, hoveredHit.kind == CalendarHitKind::NextMonth);

    // Subtle 3-line sliders icon for Phase 3 quick appearance controls
    {
        const bool hov = (hoveredHit.kind == CalendarHitKind::QuickControlsToggle) || appearance.showQuickControls;
        if (hov) {
            solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, appearance.showQuickControls ? 0.22f : 0.14f));
            const float cx = (settingsRect.left + settingsRect.right) * 0.5f;
            const float cy = (settingsRect.top + settingsRect.bottom) * 0.5f;
            context->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 12.0f, 12.0f), solidBrush_.Get());
        }
        solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, hov ? 0.95f : 0.62f));
        const float cx = (settingsRect.left + settingsRect.right) * 0.5f;
        const float cy = (settingsRect.top + settingsRect.bottom) * 0.5f;
        for (int line = -1; line <= 1; ++line) {
            const float y = cy + static_cast<float>(line) * 4.2f;
            context->DrawLine(D2D1::Point2F(cx - 5.5f, y), D2D1::Point2F(cx + 5.5f, y), solidBrush_.Get(), 1.25f);
            const float knobX = cx + (line == 0 ? 2.2f : -2.2f);
            context->FillEllipse(D2D1::Ellipse(D2D1::Point2F(knobX, y), 1.8f, 1.8f), solidBrush_.Get());
        }
    }

    // Weekday headers
    const float weekdayY = cardRect.top + padTop + headerH + 4.0f;
    for (int col = 0; col < calendar::CalendarGrid::kCols; ++col) {
        const calendar::Weekday wd = grid.weekdayHeaders[static_cast<size_t>(col)];
        const bool isWknd = engine.IsWeekend(wd);
        solidBrush_->SetColor(isWknd
                                  ? D2D1::ColorF(0.86f, 0.76f, 1.0f, 0.80f)
                                  : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.68f));
        const float x = contentLeft + static_cast<float>(col) * cellW;
        if (weekdayLayouts_[static_cast<size_t>(col)]) {
            context->DrawTextLayout(
                D2D1::Point2F(x, weekdayY),
                weekdayLayouts_[static_cast<size_t>(col)].Get(),
                solidBrush_.Get());
        }
    }

    // Calendar 6x7 day cells
    for (size_t i = 0; i < grid.cells.size(); ++i) {
        const auto& cell = grid.cells[i];
        const float x = contentLeft + static_cast<float>(cell.col) * cellW;
        const float y = gridTop + static_cast<float>(cell.row) * cellH;
        const D2D1_RECT_F cRect = D2D1::RectF(x, y, x + cellW, y + cellH);
        cellRects_[i] = cRect;

        const float pillPadX = std::max(2.0f, cellW * 0.06f);
        const float pillPadY = std::max(1.5f, cellH * 0.035f);
        const D2D1_RECT_F pillRect = D2D1::RectF(
            cRect.left + pillPadX,
            cRect.top + pillPadY,
            cRect.right - pillPadX,
            cRect.bottom - pillPadY);
        const float pillRadius = std::min(pillRect.right - pillRect.left, pillRect.bottom - pillRect.top) * 0.42f;
        const D2D1_ROUNDED_RECT pillRR = D2D1::RoundedRect(pillRect, pillRadius, pillRadius);

        const bool isHovered = (hoveredHit.kind == CalendarHitKind::CalendarCell && hoveredHit.cellIndex == static_cast<int>(i));

        // Optional current-week subtle band behind non-highlighted days
        if (appearance.showCurrentWeekHighlight && cell.isCurrentWeek && !cell.isToday && !cell.isSelected && !isHovered) {
            solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.035f));
            context->FillRoundedRectangle(pillRR, solidBrush_.Get());
        }

        // Pill background by visual state (Today matches reference bright white pill!)
        if (cell.isToday) {
            if (cell.isSelected) {
                // Soft outer halo when Today is also the selected day
                const D2D1_ROUNDED_RECT haloRR = D2D1::RoundedRect(
                    D2D1::RectF(pillRect.left - 2.0f, pillRect.top - 2.0f, pillRect.right + 2.0f, pillRect.bottom + 2.0f),
                    pillRadius + 2.0f,
                    pillRadius + 2.0f);
                solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.24f));
                context->DrawRoundedRectangle(haloRR, solidBrush_.Get(), 1.25f);
            }
            solidBrush_->SetColor(D2D1::ColorF(0.98f, 0.98f, 1.0f, 0.98f));
            context->FillRoundedRectangle(pillRR, solidBrush_.Get());
        } else if (cell.isSelected) {
            solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, isHovered ? 0.26f : 0.20f));
            context->FillRoundedRectangle(pillRR, solidBrush_.Get());
            solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.55f));
            context->DrawRoundedRectangle(pillRR, solidBrush_.Get(), 1.0f);
        } else if (isHovered) {
            solidBrush_->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.11f));
            context->FillRoundedRectangle(pillRR, solidBrush_.Get());
        }

        // Text colors per state (elevated contrast for Persian secondary dates over Acrylic)
        D2D1_COLOR_F primaryColor;
        D2D1_COLOR_F secondaryColor;
        if (cell.isToday) {
            primaryColor = D2D1::ColorF(0.10f, 0.09f, 0.20f, 0.98f);
            secondaryColor = D2D1::ColorF(0.24f, 0.21f, 0.40f, 0.92f);
        } else if (!cell.isCurrentMonth) {
            primaryColor = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.32f);
            secondaryColor = D2D1::ColorF(0.86f, 0.84f, 0.96f, 0.26f);
        } else if (cell.isWeekend) {
            primaryColor = D2D1::ColorF(0.87f, 0.77f, 1.0f, 0.95f);
            secondaryColor = D2D1::ColorF(0.87f, 0.77f, 1.0f, 0.70f);
        } else {
            primaryColor = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.95f);
            secondaryColor = D2D1::ColorF(0.88f, 0.86f, 0.98f, 0.68f);
        }

        const float primaryY = cRect.top + cellH * 0.11f;
        const float secondaryY = cRect.top + cellH * 0.52f;

        if (cellPrimaryLayouts_[i]) {
            solidBrush_->SetColor(WithAlpha(primaryColor, primaryColor.a));
            context->DrawTextLayout(D2D1::Point2F(cRect.left, primaryY), cellPrimaryLayouts_[i].Get(), solidBrush_.Get());
        }
        if (cellSecondaryLayouts_[i]) {
            solidBrush_->SetColor(WithAlpha(secondaryColor, secondaryColor.a));
            context->DrawTextLayout(D2D1::Point2F(cRect.left - 2.0f, secondaryY), cellSecondaryLayouts_[i].Get(), solidBrush_.Get());
        }
    }

    if (appearance.showQuickControls) {
        const D2D1_RECT_F barRect = D2D1::RectF(
            contentLeft,
            cardRect.bottom - padBottom - quickBarH + 6.0f,
            contentRight,
            cardRect.bottom - padBottom);
        DrawQuickControls(context, barRect, appearance, backdropStatus, hoveredHit);
    }

    const HRESULT endHr = context->EndDraw();
    if (endHr == D2DERR_RECREATE_TARGET) {
        InvalidateDeviceResources();
    }
    return endHr;
}

CalendarHitResult CalendarRenderer::HitTest(float xDip, float yDip) const noexcept {
    for (const auto& btn : buttons_) {
        if (xDip >= btn.rect.left && xDip <= btn.rect.right &&
            yDip >= btn.rect.top && yDip <= btn.rect.bottom) {
            return CalendarHitResult{btn.kind, -1, btn.rect};
        }
    }
    for (size_t i = 0; i < cellRects_.size(); ++i) {
        const auto& r = cellRects_[i];
        if (xDip >= r.left && xDip <= r.right &&
            yDip >= r.top && yDip <= r.bottom) {
            return CalendarHitResult{CalendarHitKind::CalendarCell, static_cast<int>(i), r};
        }
    }
    return {};
}

bool CalendarRenderer::IsInteractivePoint(float xDip, float yDip) const noexcept {
    return HitTest(xDip, yDip).kind != CalendarHitKind::None;
}

D2D1_RECT_F CalendarRenderer::GetCellRect(int cellIndex) const noexcept {
    if (cellIndex < 0 || cellIndex >= static_cast<int>(cellRects_.size())) {
        return D2D1::RectF(0.0f, 0.0f, 0.0f, 0.0f);
    }
    return cellRects_[static_cast<size_t>(cellIndex)];
}

}  // namespace dgc
