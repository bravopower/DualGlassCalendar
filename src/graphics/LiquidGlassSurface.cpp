#include "dgc/graphics/LiquidGlassSurface.hpp"
#include "dgc/utilities/HResult.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace dgc {

HRESULT LiquidGlassSurface::EnsureResources(ID2D1DeviceContext* context, ID2D1Factory1* factory) {
    if (!context || !factory) {
        return E_INVALIDARG;
    }
    if (!solidBrush_) {
        DGC_RETURN_IF_FAILED(context->CreateSolidColorBrush(
            D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f),
            solidBrush_.ReleaseAndGetAddressOf()));
    }
    if (!effectsReady_) {
        DGC_RETURN_IF_FAILED(context->CreateEffect(CLSID_D2D1GaussianBlur, blurEffect_.ReleaseAndGetAddressOf()));
        DGC_RETURN_IF_FAILED(context->CreateEffect(CLSID_D2D1Saturation, saturationEffect_.ReleaseAndGetAddressOf()));
        DGC_RETURN_IF_FAILED(context->CreateEffect(CLSID_D2D1DisplacementMap, displacementEffect_.ReleaseAndGetAddressOf()));

        constexpr UINT32 kBlurOptSpeed = 0;       // D2D1_GAUSSIANBLUR_OPTIMIZATION_SPEED
        constexpr UINT32 kSaturationProp = 0;     // D2D1_SATURATION_PROP_SATURATION

        blurEffect_->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 9.0f);
        blurEffect_->SetValue(D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION, kBlurOptSpeed);
        blurEffect_->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_BORDER_MODE_HARD);

        saturationEffect_->SetValue(kSaturationProp, 1.32f);
        saturationEffect_->SetInputEffect(0, blurEffect_.Get());

        displacementEffect_->SetValue(D2D1_DISPLACEMENTMAP_PROP_SCALE, 26.0f);
        displacementEffect_->SetValue(D2D1_DISPLACEMENTMAP_PROP_X_CHANNEL_SELECT, D2D1_CHANNEL_SELECTOR_R);
        displacementEffect_->SetValue(D2D1_DISPLACEMENTMAP_PROP_Y_CHANNEL_SELECT, D2D1_CHANNEL_SELECTOR_G);
        displacementEffect_->SetInputEffect(0, saturationEffect_.Get());

        effectsReady_ = true;
    }
    return S_OK;
}

void LiquidGlassSurface::InvalidateDeviceResources() {
    displacementEffect_.Reset();
    saturationEffect_.Reset();
    blurEffect_.Reset();
    effectsReady_ = false;
    normalMapBitmap_.Reset();
    normalMapWidthPx_ = 0;
    normalMapHeightPx_ = 0;
    solidBrush_.Reset();
    bodySheenBrush_.Reset();
    outerSpecularBrush_.Reset();
    innerChromaticBrush_.Reset();
    pointerLightBrush_.Reset();
    cachedBrushRect_ = {};
}

HRESULT LiquidGlassSurface::EnsureCardGeometry(
    ID2D1Factory1* factory,
    const D2D1_RECT_F& cardRect,
    float cornerRadiusDip) {
    if (cardGeometry_ &&
        std::abs(cachedGeomRect_.left - cardRect.left) < 0.25f &&
        std::abs(cachedGeomRect_.top - cardRect.top) < 0.25f &&
        std::abs(cachedGeomRect_.right - cardRect.right) < 0.25f &&
        std::abs(cachedGeomRect_.bottom - cardRect.bottom) < 0.25f &&
        std::abs(cachedGeomRadius_ - cornerRadiusDip) < 0.25f) {
        return S_OK;
    }

    cachedGeomRect_ = cardRect;
    cachedGeomRadius_ = cornerRadiusDip;
    const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(cardRect, cornerRadiusDip, cornerRadiusDip);
    return factory->CreateRoundedRectangleGeometry(&rr, cardGeometry_.ReleaseAndGetAddressOf());
}

HRESULT LiquidGlassSurface::EnsureNormalMap(
    ID2D1DeviceContext* context,
    const D2D1_RECT_F& cardRect,
    float cornerRadiusDip,
    float dpi) {
    const float scale = dpi / 96.0f;
    const D2D1_SIZE_F targetDip = context->GetSize();
    const uint32_t wPx = std::max<uint32_t>(4, static_cast<uint32_t>(std::lround(targetDip.width * scale)));
    const uint32_t hPx = std::max<uint32_t>(4, static_cast<uint32_t>(std::lround(targetDip.height * scale)));

    if (normalMapBitmap_ &&
        normalMapWidthPx_ == wPx &&
        normalMapHeightPx_ == hPx &&
        std::abs(normalMapRadiusDip_ - cornerRadiusDip) < 0.25f &&
        std::abs(normalMapDpi_ - dpi) < 0.5f) {
        return S_OK;
    }

    std::vector<uint32_t> pixels(static_cast<size_t>(wPx) * hPx, 0xFF008080u);
    const float centerX = ((cardRect.left + cardRect.right) * 0.5f) * scale;
    const float centerY = ((cardRect.top + cardRect.bottom) * 0.5f) * scale;
    const float halfW = ((cardRect.right - cardRect.left) * 0.5f) * scale;
    const float halfH = ((cardRect.bottom - cardRect.top) * 0.5f) * scale;
    const float rPx = std::max(2.0f, cornerRadiusDip * scale);
    const float bx = std::max(1.0f, halfW - rPx);
    const float by = std::max(1.0f, halfH - rPx);
    // Keep optical refraction restricted to the outer 18 DIP glass bevel so calendar text stays sharp.
    const float rimWidthPx = std::max(4.0f, 18.0f * scale);

    for (uint32_t py = 0; py < hPx; ++py) {
        const float y = static_cast<float>(py) + 0.5f - centerY;
        const float ay = std::abs(y);
        const float sy = (y >= 0.0f) ? 1.0f : -1.0f;
        const float qy = ay - by;

        for (uint32_t px = 0; px < wPx; ++px) {
            const float x = static_cast<float>(px) + 0.5f - centerX;
            const float ax = std::abs(x);
            const float sx = (x >= 0.0f) ? 1.0f : -1.0f;
            const float qx = ax - bx;

            const float ox = std::max(qx, 0.0f);
            const float oy = std::max(qy, 0.0f);
            const float outLen = std::sqrt(ox * ox + oy * oy);
            const float sdf = outLen + std::min(std::max(qx, qy), 0.0f) - rPx;

            // Inward distance from card boundary
            const float inwardDist = -sdf;
            if (inwardDist <= 0.0f || inwardDist >= rimWidthPx) {
                continue;  // Zero displacement (R=128, G=128)
            }

            // Compute unit outward normal (nx, ny)
            float nx = 0.0f;
            float ny = 0.0f;
            if (outLen > 0.0001f) {
                nx = sx * (ox / outLen);
                ny = sy * (oy / outLen);
            } else if (qx > qy) {
                nx = sx;
            } else {
                ny = sy;
            }

            // Smooth lens refraction profile strongest near the glass edge, tapering to zero before text zone
            const float t = 1.0f - (inwardDist / rimWidthPx);
            const float mag = t * t * (3.0f - 2.0f * t);

            const int rVal = std::clamp(static_cast<int>(std::lround(128.0f + nx * mag * 127.0f)), 0, 255);
            const int gVal = std::clamp(static_cast<int>(std::lround(128.0f + ny * mag * 127.0f)), 0, 255);
            pixels[static_cast<size_t>(py) * wPx + px] =
                (0xFFu << 24) |
                (static_cast<uint32_t>(rVal) << 16) |
                (static_cast<uint32_t>(gVal) << 8) |
                0x80u;
        }
    }

    const D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
        dpi,
        dpi);

    DGC_RETURN_IF_FAILED(context->CreateBitmap(
        D2D1::SizeU(wPx, hPx),
        pixels.data(),
        wPx * sizeof(uint32_t),
        &props,
        normalMapBitmap_.ReleaseAndGetAddressOf()));

    normalMapWidthPx_ = wPx;
    normalMapHeightPx_ = hPx;
    normalMapRadiusDip_ = cornerRadiusDip;
    normalMapDpi_ = dpi;
    return S_OK;
}

HRESULT LiquidGlassSurface::EnsureBrushes(
    ID2D1DeviceContext* context,
    const D2D1_RECT_F& cardRect,
    const GlassAppearance& appearance) {
    if (bodySheenBrush_ && outerSpecularBrush_ && innerChromaticBrush_ && pointerLightBrush_ &&
        std::abs(cachedBrushRect_.left - cardRect.left) < 0.5f &&
        std::abs(cachedBrushRect_.top - cardRect.top) < 0.5f &&
        std::abs(cachedBrushRect_.right - cardRect.right) < 0.5f &&
        std::abs(cachedBrushRect_.bottom - cardRect.bottom) < 0.5f) {
        return S_OK;
    }
    cachedBrushRect_ = cardRect;

    // 1. Optical glass internal caustic / light gradient
    {
        ComPtr<ID2D1GradientStopCollection> stops;
        const D2D1_GRADIENT_STOP s[4] = {
            {0.00f, D2D1::ColorF(0.92f, 0.94f, 1.00f, 0.22f)},
            {0.28f, D2D1::ColorF(0.75f, 0.78f, 0.98f, 0.08f)},
            {0.72f, D2D1::ColorF(0.16f, 0.14f, 0.28f, 0.06f)},
            {1.00f, D2D1::ColorF(0.72f, 0.68f, 0.96f, 0.14f)}
        };
        if (SUCCEEDED(context->CreateGradientStopCollection(s, 4, stops.ReleaseAndGetAddressOf()))) {
            context->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(
                    D2D1::Point2F(cardRect.left, cardRect.top),
                    D2D1::Point2F(cardRect.right, cardRect.bottom)),
                stops.Get(),
                bodySheenBrush_.ReleaseAndGetAddressOf());
        }
    }

    // 2. Crisp specular outer glass edge highlight
    {
        const float bo = std::clamp(appearance.borderOpacity + 0.22f, 0.20f, 0.90f);
        ComPtr<ID2D1GradientStopCollection> stops;
        const D2D1_GRADIENT_STOP s[4] = {
            {0.00f, D2D1::ColorF(1.00f, 1.00f, 1.00f, std::min(1.0f, bo * 1.45f))},
            {0.35f, D2D1::ColorF(0.82f, 0.90f, 1.00f, bo * 0.52f)},
            {0.68f, D2D1::ColorF(0.68f, 0.64f, 0.90f, bo * 0.30f)},
            {1.00f, D2D1::ColorF(0.96f, 0.94f, 1.00f, bo * 0.95f)}
        };
        if (SUCCEEDED(context->CreateGradientStopCollection(s, 4, stops.ReleaseAndGetAddressOf()))) {
            context->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(
                    D2D1::Point2F(cardRect.left, cardRect.top),
                    D2D1::Point2F(cardRect.right, cardRect.bottom)),
                stops.Get(),
                outerSpecularBrush_.ReleaseAndGetAddressOf());
        }
    }

    // 3. Secondary subtle chromatic dispersion rim (cool cyan -> soft violet)
    {
        ComPtr<ID2D1GradientStopCollection> stops;
        const D2D1_GRADIENT_STOP s[3] = {
            {0.00f, D2D1::ColorF(0.68f, 0.90f, 1.00f, 0.26f)},
            {0.50f, D2D1::ColorF(0.95f, 0.95f, 1.00f, 0.06f)},
            {1.00f, D2D1::ColorF(0.88f, 0.70f, 1.00f, 0.22f)}
        };
        if (SUCCEEDED(context->CreateGradientStopCollection(s, 3, stops.ReleaseAndGetAddressOf()))) {
            context->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(
                    D2D1::Point2F(cardRect.left, cardRect.top),
                    D2D1::Point2F(cardRect.right, cardRect.bottom)),
                stops.Get(),
                innerChromaticBrush_.ReleaseAndGetAddressOf());
        }
    }

    // 4. Pointer-responsive radial specular sheen
    {
        ComPtr<ID2D1GradientStopCollection> stops;
        const D2D1_GRADIENT_STOP s[2] = {
            {0.0f, D2D1::ColorF(0.94f, 0.96f, 1.00f, 0.14f)},
            {1.0f, D2D1::ColorF(0.94f, 0.96f, 1.00f, 0.00f)}
        };
        if (SUCCEEDED(context->CreateGradientStopCollection(s, 2, stops.ReleaseAndGetAddressOf()))) {
            context->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties(D2D1::Point2F(0.0f, 0.0f), D2D1::Point2F(0.0f, 0.0f), 145.0f, 145.0f),
                stops.Get(),
                pointerLightBrush_.ReleaseAndGetAddressOf());
        }
    }

    return S_OK;
}

void LiquidGlassSurface::Render(
    ID2D1DeviceContext* context,
    ID2D1Factory1* factory,
    const D2D1_RECT_F& cardRect,
    float cornerRadiusDip,
    float dpi,
    const GlassAppearance& appearance,
    ID2D1Bitmap1* backdropBitmap,
    bool systemBackdropApplied,
    ID2D1BitmapBrush1* noiseBrush,
    bool pointerActive,
    D2D1_POINT_2F pointerDip) {
    if (FAILED(EnsureResources(context, factory)) ||
        FAILED(EnsureCardGeometry(factory, cardRect, cornerRadiusDip)) ||
        FAILED(EnsureBrushes(context, cardRect, appearance))) {
        return;
    }

    const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(cardRect, cornerRadiusDip, cornerRadiusDip);

    // 1. Soft outer drop shadow inside the 14 DIP swap-chain margin (only when DWM shadow is absent)
    if (!systemBackdropApplied && appearance.shadowIntensity > 0.01f) {
        for (int s = 5; s >= 1; --s) {
            const float spread = static_cast<float>(s) * 2.0f;
            const float alpha = (0.045f * appearance.shadowIntensity) * static_cast<float>(6 - s) / 5.0f;
            solidBrush_->SetColor(D2D1::ColorF(0.01f, 0.008f, 0.035f, alpha));
            const D2D1_ROUNDED_RECT shadowRect = D2D1::RoundedRect(
                D2D1::RectF(
                    cardRect.left - spread * 0.65f,
                    cardRect.top - spread * 0.25f + 1.5f,
                    cardRect.right + spread * 0.65f,
                    cardRect.bottom + spread * 0.85f + 1.5f),
                cornerRadiusDip + spread * 0.45f,
                cornerRadiusDip + spread * 0.45f);
            context->FillRoundedRectangle(shadowRect, solidBrush_.Get());
        }
    }

    // Clip all interior glass layers strictly to the rounded card geometry (clean AA boundary)
    D2D1_LAYER_PARAMETERS1 layerParams = D2D1::LayerParameters1(
        cardRect,
        cardGeometry_.Get(),
        D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
        D2D1::IdentityMatrix(),
        1.0f,
        nullptr,
        D2D1_LAYER_OPTIONS1_NONE);
    context->PushLayer(&layerParams, nullptr);

    // 2. Optical Backdrop Layer:
    //    If a desktop backdrop bitmap is available (from DesktopBackdropSampler or comparison test),
    //    run GPU GaussianBlur -> Saturation -> DisplacementMap(SDF Normal Map).
    if (backdropBitmap && effectsReady_ && SUCCEEDED(EnsureNormalMap(context, cardRect, cornerRadiusDip, dpi))) {
        blurEffect_->SetInput(0, backdropBitmap);
        displacementEffect_->SetInput(1, normalMapBitmap_.Get());
        context->DrawImage(displacementEffect_.Get(), D2D1::Point2F(0.0f, 0.0f));
    }

    // 3. Controlled dark translucent tint for crisp calendar text contrast
    D2D1_COLOR_F glassTint = appearance.tintColor;
    const float tintFactor = std::clamp(appearance.tintIntensity, 0.0f, 1.0f);
    glassTint.r *= (0.45f + 0.55f * tintFactor);
    glassTint.g *= (0.45f + 0.55f * tintFactor);
    glassTint.b *= (0.45f + 0.55f * tintFactor);
    glassTint.a = (backdropBitmap != nullptr || systemBackdropApplied)
                      ? std::clamp(appearance.opacity * 0.64f, 0.22f, 0.88f)
                      : std::clamp(0.48f + appearance.opacity * 0.44f, 0.40f, 0.94f);
    solidBrush_->SetColor(glassTint);
    context->FillRectangle(cardRect, solidBrush_.Get());

    // 4. Diagonal optical light sheen
    if (bodySheenBrush_) {
        context->FillRectangle(cardRect, bodySheenBrush_.Get());
    }

    // 5. Optional pointer-responsive radial specular highlight (event-driven on WM_MOUSEMOVE)
    if (pointerActive && appearance.pointerReactiveLighting && pointerLightBrush_) {
        pointerLightBrush_->SetCenter(pointerDip);
        pointerLightBrush_->SetGradientOriginOffset(D2D1::Point2F(0.0f, 0.0f));
        context->FillRectangle(cardRect, pointerLightBrush_.Get());
    }

    // 6. Subtle tactile glass micro-noise
    if (noiseBrush && appearance.noiseIntensity > 0.002f) {
        noiseBrush->SetOpacity(std::clamp(appearance.noiseIntensity * 1.8f, 0.0f, 0.35f));
        context->FillRectangle(cardRect, noiseBrush);
    }

    // 7. Soft inner shadows & optical bezel depth inside the rounded contour
    solidBrush_->SetColor(D2D1::ColorF(0.01f, 0.01f, 0.03f, 0.20f));
    context->DrawRoundedRectangle(
        D2D1::RoundedRect(
            D2D1::RectF(cardRect.left + 1.5f, cardRect.top + 1.5f, cardRect.right - 1.5f, cardRect.bottom - 1.5f),
            std::max(1.0f, cornerRadiusDip - 1.5f),
            std::max(1.0f, cornerRadiusDip - 1.5f)),
        solidBrush_.Get(),
        3.5f);

    // Chromatic inner dispersion rim
    if (innerChromaticBrush_) {
        context->DrawRoundedRectangle(
            D2D1::RoundedRect(
                D2D1::RectF(cardRect.left + 1.25f, cardRect.top + 1.25f, cardRect.right - 1.25f, cardRect.bottom - 1.25f),
                std::max(1.0f, cornerRadiusDip - 1.25f),
                std::max(1.0f, cornerRadiusDip - 1.25f)),
            innerChromaticBrush_.Get(),
            1.15f);
    }

    context->PopLayer();

    // 8. Crisp outer specular glass border
    if (outerSpecularBrush_) {
        context->DrawRoundedRectangle(rr, outerSpecularBrush_.Get(), 1.1f);
    }
}

}  // namespace dgc
