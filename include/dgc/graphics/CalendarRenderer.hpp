#pragma once

#include "dgc/calendar/DualCalendarEngine.hpp"
#include "dgc/composition/BackdropController.hpp"
#include "dgc/graphics/FontManager.hpp"
#include "dgc/graphics/GlassAppearance.hpp"
#include "dgc/graphics/LiquidGlassSurface.hpp"
#include "dgc/utilities/ComPtr.hpp"

#include <d2d1_1.h>
#include <dwrite.h>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dgc {

enum class CalendarHitKind {
    None = 0,
    PrevMonth,
    NextMonth,
    TodayButton,
    QuickControlsToggle,
    CalendarCell,
    QuickBackdrop,
    QuickTint,
    QuickSize,
    QuickOpacityMinus,
    QuickOpacityPlus,
    QuickRadiusMinus,
    QuickRadiusPlus
};

struct CalendarHitResult {
    CalendarHitKind kind = CalendarHitKind::None;
    int cellIndex = -1;  // 0..41 when kind == CalendarCell
    D2D1_RECT_F rect{};

    bool operator==(const CalendarHitResult& other) const noexcept {
        return kind == other.kind && cellIndex == other.cellIndex;
    }
};

/// Direct2D + DirectWrite renderer for the Dual Glass Calendar matching the Dark Glass reference.
/// Uses cached IDWriteTextLayout objects, reusable brushes/gradients, and a tiled noise texture.
class CalendarRenderer {
public:
    CalendarRenderer() = default;
    ~CalendarRenderer() = default;

    HRESULT Initialize(
        ID2D1DeviceContext* context,
        IDWriteFactory* dwriteFactory,
        const FontManager* fontManager);

    void InvalidateDeviceResources();
    void InvalidateTextCache();

    HRESULT Render(
        ID2D1DeviceContext* context,
        float widthDip,
        float heightDip,
        const calendar::DualCalendarEngine& engine,
        const GlassAppearance& appearance,
        const BackdropStatus& backdropStatus,
        const CalendarHitResult& hoveredHit,
        ID2D1Bitmap1* liquidBackdropBitmap = nullptr,
        bool pointerActive = false,
        D2D1_POINT_2F pointerDip = {});

    [[nodiscard]] CalendarHitResult HitTest(float xDip, float yDip) const noexcept;
    [[nodiscard]] bool IsInteractivePoint(float xDip, float yDip) const noexcept;
    [[nodiscard]] D2D1_RECT_F GetCellRect(int cellIndex) const noexcept;

    [[nodiscard]] size_t GetCachedLayoutRebuildCount() const noexcept { return layoutRebuildCount_; }

private:
    struct ControlButton {
        CalendarHitKind kind = CalendarHitKind::None;
        D2D1_RECT_F rect{};
        std::wstring label;
    };

    struct GridCacheKey {
        calendar::MonthYear activeMonth{};
        calendar::Weekday firstDayOfWeek = calendar::Weekday::Sunday;
        calendar::CalendarSystem primarySystem = calendar::CalendarSystem::Gregorian;
        bool persianNumerals = true;
        float cellWidthDip = 0.0f;
        float cellHeightDip = 0.0f;
        float cardWidthDip = 0.0f;

        bool Matches(const GridCacheKey& other) const noexcept;
    };

    HRESULT EnsureDeviceResources(ID2D1DeviceContext* context);
    HRESULT EnsureNoiseResources(ID2D1DeviceContext* context);
    HRESULT EnsureTextFormats(float cardWidthDip, float cellHeightDip);
    HRESULT EnsureGridTextLayouts(
        const calendar::CalendarGrid& grid,
        const calendar::DualCalendarEngine& engine,
        const GlassAppearance& appearance,
        const D2D1_RECT_F& cardRect,
        float cellW,
        float cellH);

    void DrawCardSurface(
        ID2D1DeviceContext* context,
        const D2D1_RECT_F& cardRect,
        float cornerRadius,
        const GlassAppearance& appearance,
        const BackdropStatus& backdropStatus);

    void DrawChevron(
        ID2D1DeviceContext* context,
        const D2D1_RECT_F& btnRect,
        bool leftArrow,
        bool hovered);

    void DrawQuickControls(
        ID2D1DeviceContext* context,
        const D2D1_RECT_F& barRect,
        const GlassAppearance& appearance,
        const BackdropStatus& backdropStatus,
        const CalendarHitResult& hoveredHit);

    ComPtr<IDWriteFactory> dwriteFactory_;
    const FontManager* fontManager_ = nullptr;

    // Reusable Direct2D device-dependent resources
    ComPtr<ID2D1SolidColorBrush> solidBrush_;
    ComPtr<ID2D1LinearGradientBrush> sheenBrush_;
    ComPtr<ID2D1LinearGradientBrush> borderBrush_;
    ComPtr<ID2D1Bitmap1> noiseBitmap_;
    ComPtr<ID2D1BitmapBrush1> noiseBrush_;
    LiquidGlassSurface liquidGlassSurface_;
    D2D1_RECT_F cachedBrushCardRect_{};
    float cachedBorderOpacity_ = -1.0f;
    bool cachedSystemBackdrop_ = false;
    bool deviceResourcesReady_ = false;

    // Text formats (rebuilt only on scale/font change)
    ComPtr<IDWriteTextFormat> headerTitleFormat_;
    ComPtr<IDWriteTextFormat> headerTitleFaFormat_;
    ComPtr<IDWriteTextFormat> headerYearFormat_;
    ComPtr<IDWriteTextFormat> headerYearFaFormat_;
    ComPtr<IDWriteTextFormat> headerSubFormat_;
    ComPtr<IDWriteTextFormat> headerSubEnFormat_;
    ComPtr<IDWriteTextFormat> weekdayFormat_;
    ComPtr<IDWriteTextFormat> weekdayFaFormat_;
    ComPtr<IDWriteTextFormat> cellPrimaryFormat_;
    ComPtr<IDWriteTextFormat> cellPrimaryFaFormat_;
    ComPtr<IDWriteTextFormat> cellSecondaryFormat_;
    ComPtr<IDWriteTextFormat> cellSecondaryEnFormat_;
    ComPtr<IDWriteTextFormat> smallUiFormat_;
    float cachedFormatScale_ = -1.0f;

    // Cached IDWriteTextLayout objects (rebuilt only on month/data/size change)
    ComPtr<IDWriteTextLayout> headerTitleLayout_;
    ComPtr<IDWriteTextLayout> headerYearLayout_;
    ComPtr<IDWriteTextLayout> headerSubLayout_;
    std::array<ComPtr<IDWriteTextLayout>, 7> weekdayLayouts_;
    std::array<ComPtr<IDWriteTextLayout>, calendar::CalendarGrid::kCellCount> cellPrimaryLayouts_;
    std::array<ComPtr<IDWriteTextLayout>, calendar::CalendarGrid::kCellCount> cellSecondaryLayouts_;
    GridCacheKey cacheKey_{};
    bool layoutsValid_ = false;
    size_t layoutRebuildCount_ = 0;

    // Cached hit-test geometry from last render
    std::array<D2D1_RECT_F, calendar::CalendarGrid::kCellCount> cellRects_{};
    std::vector<ControlButton> buttons_;
};

}  // namespace dgc
