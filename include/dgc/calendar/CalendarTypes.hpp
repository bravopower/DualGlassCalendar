#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace dgc::calendar {

enum class CalendarSystem : uint8_t {
    Gregorian = 0,
    Jalali = 1
};

enum class Weekday : uint8_t {
    Sunday = 0,
    Monday = 1,
    Tuesday = 2,
    Wednesday = 3,
    Thursday = 4,
    Friday = 5,
    Saturday = 6
};

struct GregorianDate {
    int year = 2000;
    int month = 1;  // 1..12
    int day = 1;    // 1..31

    auto operator<=>(const GregorianDate&) const = default;
};

struct JalaliDate {
    int year = 1378;
    int month = 1;  // 1..12
    int day = 1;    // 1..31

    auto operator<=>(const JalaliDate&) const = default;
};

struct DualDate {
    GregorianDate gregorian{};
    JalaliDate jalali{};
    Weekday weekday = Weekday::Sunday;
    int64_t jdn = 0;

    bool operator==(const DualDate& other) const noexcept {
        return jdn == other.jdn;
    }
};

struct MonthYear {
    CalendarSystem system = CalendarSystem::Gregorian;
    int year = 2000;
    int month = 1;  // 1..12

    auto operator<=>(const MonthYear&) const = default;
};

struct CalendarGridCell {
    DualDate date{};
    bool isCurrentMonth = false;
    bool isToday = false;
    bool isSelected = false;
    bool isWeekend = false;
    bool isCurrentWeek = false;
    int row = 0;  // 0..5
    int col = 0;  // 0..6
};

struct CalendarGrid {
    static constexpr int kRows = 6;
    static constexpr int kCols = 7;
    static constexpr int kCellCount = kRows * kCols;

    MonthYear activeMonth{};
    Weekday firstDayOfWeek = Weekday::Saturday;
    std::array<Weekday, kCols> weekdayHeaders{};
    std::array<int, kRows> weekNumbers{};
    std::array<CalendarGridCell, kCellCount> cells{};
};

struct DualHeaderSpan {
    MonthYear primaryMonth{};
    int secondaryStartYear = 0;
    int secondaryStartMonth = 0;
    int secondaryEndYear = 0;
    int secondaryEndMonth = 0;
};

}  // namespace dgc::calendar
