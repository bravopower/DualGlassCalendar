#pragma once

#include "dgc/calendar/CalendarTypes.hpp"
#include "dgc/composition/BackdropController.hpp"

#include <d2d1.h>
#include <array>
#include <cstdint>

namespace dgc {

struct TintPreset {
    const wchar_t* name;
    D2D1_COLOR_F baseColor;
};

inline constexpr std::array<TintPreset, 4> kTintPresets = {{
    {L"Deep Violet",  D2D1_COLOR_F{0.082f, 0.067f, 0.145f, 1.0f}},
    {L"Midnight",     D2D1_COLOR_F{0.047f, 0.059f, 0.125f, 1.0f}},
    {L"Obsidian",     D2D1_COLOR_F{0.063f, 0.063f, 0.075f, 1.0f}},
    {L"Royal Plum",   D2D1_COLOR_F{0.118f, 0.063f, 0.149f, 1.0f}},
}};

struct SizePreset {
    const wchar_t* name;
    int widthDip;
    int heightDip;
};

inline constexpr std::array<SizePreset, 3> kSizePresets = {{
    {L"Compact",  356, 368},
    {L"Standard", 396, 412},
    {L"Expanded", 448, 464},
}};

/// Phase 3 appearance & calendar view configuration matching the Dark Glass reference design.
struct GlassAppearance {
    BackdropMode backdropMode = BackdropMode::Acrylic;
    D2D1_COLOR_F tintColor = kTintPresets[0].baseColor;
    uint32_t tintPresetIndex = 0;
    uint32_t sizePresetIndex = 1;  // Standard

    float opacity = 0.68f;          // 0.0 .. 1.0 (over Acrylic; auto-boosted in fallback)
    float tintIntensity = 0.80f;    // 0.0 .. 1.0
    float noiseIntensity = 0.045f;  // 0.0 .. 0.20
    float borderOpacity = 0.26f;    // 0.0 .. 1.0
    float cornerRadiusDip = 20.0f;  // 8.0 .. 28.0
    float shadowIntensity = 0.55f;  // 0.0 .. 1.0

    bool persianNumerals = true;
    bool showQuickControls = false;
    bool showCurrentWeekHighlight = false;
    bool pointerReactiveLighting = true;
    calendar::CalendarSystem primarySystem = calendar::CalendarSystem::Gregorian;
    calendar::Weekday firstDayOfWeek = calendar::Weekday::Sunday;
};

}  // namespace dgc
