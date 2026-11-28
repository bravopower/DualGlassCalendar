#pragma once

#include "dgc/graphics/GlassAppearance.hpp"
#include "dgc/utilities/ComPtr.hpp"

#include <d2d1_1.h>
#include <d2d1effects.h>
#include <cstdint>

namespace dgc {

/// GPU-accelerated Liquid Glass optical surface renderer using Direct2D 1.1 effects:
///   Backdrop -> GaussianBlur -> Saturation -> DisplacementMap(SDF Bevel Normal Map)
/// Plus soft outer/inner shadows, dual specular/chromatic rim highlights, and optional
/// pointer-responsive radial sheen. All effects, geometries, and normal maps are cached.
class LiquidGlassSurface {
public:
    LiquidGlassSurface() = default;
    ~LiquidGlassSurface() = default;

    HRESULT EnsureResources(ID2D1DeviceContext* context, ID2D1Factory1* factory);
    void InvalidateDeviceResources();

    void Render(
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
        D2D1_POINT_2F pointerDip);

private:
    HRESULT EnsureCardGeometry(ID2D1Factory1* factory, const D2D1_RECT_F& cardRect, float cornerRadiusDip);
    HRESULT EnsureNormalMap(ID2D1DeviceContext* context, const D2D1_RECT_F& cardRect, float cornerRadiusDip, float dpi);
    HRESULT EnsureBrushes(ID2D1DeviceContext* context, const D2D1_RECT_F& cardRect, const GlassAppearance& appearance);

    ComPtr<ID2D1Effect> blurEffect_;
    ComPtr<ID2D1Effect> saturationEffect_;
    ComPtr<ID2D1Effect> displacementEffect_;
    bool effectsReady_ = false;

    ComPtr<ID2D1RoundedRectangleGeometry> cardGeometry_;
    D2D1_RECT_F cachedGeomRect_{};
    float cachedGeomRadius_ = -1.0f;

    ComPtr<ID2D1Bitmap1> normalMapBitmap_;
    uint32_t normalMapWidthPx_ = 0;
    uint32_t normalMapHeightPx_ = 0;
    float normalMapRadiusDip_ = -1.0f;
    float normalMapDpi_ = 0.0f;

    ComPtr<ID2D1SolidColorBrush> solidBrush_;
    ComPtr<ID2D1LinearGradientBrush> bodySheenBrush_;
    ComPtr<ID2D1LinearGradientBrush> outerSpecularBrush_;
    ComPtr<ID2D1LinearGradientBrush> innerChromaticBrush_;
    ComPtr<ID2D1RadialGradientBrush> pointerLightBrush_;
    D2D1_RECT_F cachedBrushRect_{};
};

}  // namespace dgc
