#include "TestFramework.hpp"

#include "dgc/calendar/CalendarConverter.hpp"
#include "dgc/calendar/DualCalendarEngine.hpp"

#include <array>
#include <vector>

using namespace dgc::calendar;

namespace {

struct ReferencePair {
    GregorianDate g;
    JalaliDate j;
    Weekday weekday;
};

}  // namespace

TEST_CASE("Phase2: Gregorian leap years and month lengths") {
    CHECK(CalendarConverter::IsGregorianLeapYear(2000));
    CHECK(CalendarConverter::IsGregorianLeapYear(2020));
    CHECK(CalendarConverter::IsGregorianLeapYear(2024));
    CHECK(!CalendarConverter::IsGregorianLeapYear(1900));
    CHECK(!CalendarConverter::IsGregorianLeapYear(2023));
    CHECK(!CalendarConverter::IsGregorianLeapYear(2100));

    CHECK_EQ(CalendarConverter::DaysInGregorianMonth(2024, 2), 29);
    CHECK_EQ(CalendarConverter::DaysInGregorianMonth(2023, 2), 28);
    CHECK_EQ(CalendarConverter::DaysInGregorianMonth(2100, 2), 28);
    CHECK_EQ(CalendarConverter::DaysInGregorianMonth(2000, 2), 29);
    CHECK_EQ(CalendarConverter::DaysInGregorianMonth(2026, 11), 30);
    CHECK_EQ(CalendarConverter::DaysInGregorianMonth(2026, 12), 31);

    CHECK(CalendarConverter::IsValidGregorianDate({2024, 2, 29}));
    CHECK(!CalendarConverter::IsValidGregorianDate({2023, 2, 29}));
    CHECK(!CalendarConverter::IsValidGregorianDate({2026, 13, 1}));
    CHECK(!CalendarConverter::IsValidGregorianDate({2026, 4, 31}));
}

TEST_CASE("Phase2: Persian leap years including 1399, 1403, and 1408") {
    // 1395, 1399, 1403, 1408 are Persian leap years; 1400..1402, 1404..1407 are non-leap.
    // Note the 5-year gap between 1403 and 1408 (cannot be modeled by a naive fixed 4-year rule).
    CHECK(CalendarConverter::IsJalaliLeapYear(1375));
    CHECK(CalendarConverter::IsJalaliLeapYear(1379));
    CHECK(CalendarConverter::IsJalaliLeapYear(1383));
    CHECK(CalendarConverter::IsJalaliLeapYear(1387));
    CHECK(CalendarConverter::IsJalaliLeapYear(1391));
    CHECK(CalendarConverter::IsJalaliLeapYear(1395));
    CHECK(CalendarConverter::IsJalaliLeapYear(1399));
    CHECK(!CalendarConverter::IsJalaliLeapYear(1400));
    CHECK(!CalendarConverter::IsJalaliLeapYear(1401));
    CHECK(!CalendarConverter::IsJalaliLeapYear(1402));
    CHECK(CalendarConverter::IsJalaliLeapYear(1403));
    CHECK(!CalendarConverter::IsJalaliLeapYear(1404));
    CHECK(!CalendarConverter::IsJalaliLeapYear(1405));
    CHECK(!CalendarConverter::IsJalaliLeapYear(1406));
    CHECK(!CalendarConverter::IsJalaliLeapYear(1407));
    CHECK(CalendarConverter::IsJalaliLeapYear(1408));
    CHECK(!CalendarConverter::IsJalaliLeapYear(1409));

    // Month lengths
    for (int m = 1; m <= 6; ++m) {
        CHECK_EQ(CalendarConverter::DaysInJalaliMonth(1403, m), 31);
        CHECK_EQ(CalendarConverter::DaysInJalaliMonth(1404, m), 31);
    }
    for (int m = 7; m <= 11; ++m) {
        CHECK_EQ(CalendarConverter::DaysInJalaliMonth(1403, m), 30);
        CHECK_EQ(CalendarConverter::DaysInJalaliMonth(1404, m), 30);
    }
    CHECK_EQ(CalendarConverter::DaysInJalaliMonth(1399, 12), 30);
    CHECK_EQ(CalendarConverter::DaysInJalaliMonth(1403, 12), 30);
    CHECK_EQ(CalendarConverter::DaysInJalaliMonth(1404, 12), 29);
    CHECK_EQ(CalendarConverter::DaysInJalaliMonth(1405, 12), 29);

    CHECK(CalendarConverter::IsValidJalaliDate({1403, 12, 30}));
    CHECK(!CalendarConverter::IsValidJalaliDate({1404, 12, 30}));
    CHECK(!CalendarConverter::IsValidJalaliDate({1405, 7, 31}));
}

TEST_CASE("Phase2: Known reference dates and Nowruz / year boundaries") {
    const std::vector<ReferencePair> refs = {
        // Epoch & historical dates
        {{622, 3, 22},  {1, 1, 1},     Weekday::Friday},
        {{1979, 2, 11}, {1357, 11, 22}, Weekday::Sunday},
        {{1999, 12, 31},{1378, 10, 10}, Weekday::Friday},
        {{2000, 1, 1},  {1378, 10, 11}, Weekday::Saturday},
        {{2000, 2, 29}, {1378, 12, 10}, Weekday::Tuesday},
        // Nowruz & Persian year 1399 (leap year) boundaries
        {{2020, 3, 19}, {1398, 12, 29}, Weekday::Thursday},
        {{2020, 3, 20}, {1399, 1, 1},   Weekday::Friday},
        {{2021, 3, 20}, {1399, 12, 30}, Weekday::Saturday},
        {{2021, 3, 21}, {1400, 1, 1},   Weekday::Sunday},
        // Persian year 1403 (leap year) boundaries
        {{2024, 2, 29}, {1402, 12, 10}, Weekday::Thursday},
        {{2024, 3, 19}, {1402, 12, 29}, Weekday::Tuesday},
        {{2024, 3, 20}, {1403, 1, 1},   Weekday::Wednesday},
        {{2025, 3, 20}, {1403, 12, 30}, Weekday::Thursday},
        {{2025, 3, 21}, {1404, 1, 1},   Weekday::Friday},
        // Persian year 1404-1405 & Gregorian year boundaries
        {{2025, 12, 31},{1404, 10, 10}, Weekday::Wednesday},
        {{2026, 1, 1},  {1404, 10, 11}, Weekday::Thursday},
        {{2026, 3, 20}, {1404, 12, 29}, Weekday::Friday},
        {{2026, 3, 21}, {1405, 1, 1},   Weekday::Saturday},
        {{2026, 11, 28},{1405, 9, 7},   Weekday::Saturday},
        // Year 1408 (leap year after 5-year gap)
        {{2029, 3, 19}, {1407, 12, 29}, Weekday::Monday},
        {{2029, 3, 20}, {1408, 1, 1},   Weekday::Tuesday},
        {{2030, 3, 20}, {1408, 12, 30}, Weekday::Wednesday},
        {{2030, 3, 21}, {1409, 1, 1},   Weekday::Thursday},
    };

    for (const auto& r : refs) {
        const JalaliDate gotJ = CalendarConverter::GregorianToJalali(r.g);
        CHECK_EQ(gotJ, r.j);

        const GregorianDate gotG = CalendarConverter::JalaliToGregorian(r.j);
        CHECK_EQ(gotG, r.g);

        const int64_t gJdn = CalendarConverter::GregorianToJdn(r.g);
        const int64_t jJdn = CalendarConverter::JalaliToJdn(r.j);
        CHECK_EQ(gJdn, jJdn);
        CHECK_EQ(CalendarConverter::WeekdayFromJdn(gJdn), r.weekday);
    }
}

TEST_CASE("Phase2: End of each Persian month transitions cleanly to next month") {
    for (int jy : {1399, 1403, 1404, 1405, 1408}) {
        for (int jm = 1; jm <= 12; ++jm) {
            const int lastDay = CalendarConverter::DaysInJalaliMonth(jy, jm);
            const JalaliDate endOfMonth{jy, jm, lastDay};
            const int64_t endJdn = CalendarConverter::JalaliToJdn(endOfMonth);
            const DualDate nextDay = CalendarConverter::FromJdn(endJdn + 1);

            const int expectedNextYear = (jm == 12) ? (jy + 1) : jy;
            const int expectedNextMonth = (jm == 12) ? 1 : (jm + 1);
            CHECK_EQ(nextDay.jalali, (JalaliDate{expectedNextYear, expectedNextMonth, 1}));

            // Round-trip Gregorian <-> Jalali at month boundary
            CHECK_EQ(CalendarConverter::GregorianToJalali(nextDay.gregorian), nextDay.jalali);
            CHECK_EQ(CalendarConverter::JalaliToGregorian(endOfMonth),
                     CalendarConverter::JdnToGregorian(endJdn));
        }
    }
}

TEST_CASE("Phase2: Gregorian month transitions and leap-Feb boundaries") {
    for (int gy : {1900, 2000, 2024, 2025, 2026}) {
        for (int gm = 1; gm <= 12; ++gm) {
            const int lastDay = CalendarConverter::DaysInGregorianMonth(gy, gm);
            const int64_t endJdn = CalendarConverter::GregorianToJdn({gy, gm, lastDay});
            const DualDate nextDay = CalendarConverter::FromJdn(endJdn + 1);
            const int expectedYear = (gm == 12) ? (gy + 1) : gy;
            const int expectedMonth = (gm == 12) ? 1 : (gm + 1);
            CHECK_EQ(nextDay.gregorian, (GregorianDate{expectedYear, expectedMonth, 1}));
            CHECK_EQ(CalendarConverter::GregorianToJalali(nextDay.gregorian), nextDay.jalali);
        }
    }
}

TEST_CASE("Phase2: Exhaustive day-by-day bijection across 1821-2123 CE (1200-1501 SH)") {
    const int64_t startJdn = CalendarConverter::JalaliToJdn({1200, 1, 1});
    const int64_t endJdn = CalendarConverter::JalaliToJdn({1501, 12, 29});
    REQUIRE(endJdn > startJdn + 100000);

    for (int64_t jdn = startJdn; jdn <= endJdn; ++jdn) {
        const GregorianDate g = CalendarConverter::JdnToGregorian(jdn);
        const JalaliDate j = CalendarConverter::JdnToJalali(jdn);
        if (CalendarConverter::GregorianToJdn(g) != jdn ||
            CalendarConverter::JalaliToJdn(j) != jdn ||
            !CalendarConverter::IsValidGregorianDate(g) ||
            !CalendarConverter::IsValidJalaliDate(j)) {
            REQUIRE(false);
        }
    }
}

TEST_CASE("Phase2: DualCalendarEngine navigation, selection, and 6x7 grid mapping") {
    DualCalendarEngine engine(GregorianDate{2026, 11, 28});
    CHECK_EQ(engine.GetToday().gregorian, (GregorianDate{2026, 11, 28}));
    CHECK_EQ(engine.GetToday().jalali, (JalaliDate{1405, 9, 7}));
    CHECK_EQ(engine.GetToday().weekday, Weekday::Saturday);
    REQUIRE(engine.GetSelectedDate().has_value());
    CHECK_EQ(engine.GetSelectedDate()->jdn, engine.GetToday().jdn);

    // Gregorian month navigation across year boundary
    engine.NavigateNextMonth();
    CHECK_EQ(engine.GetActiveMonth(), (MonthYear{CalendarSystem::Gregorian, 2026, 12}));
    engine.NavigateNextMonth();
    CHECK_EQ(engine.GetActiveMonth(), (MonthYear{CalendarSystem::Gregorian, 2027, 1}));
    engine.NavigatePreviousMonth();
    engine.NavigatePreviousMonth();
    CHECK_EQ(engine.GetActiveMonth(), (MonthYear{CalendarSystem::Gregorian, 2026, 11}));

    // Build Gregorian grid for Nov 2026 (Monday first, Friday weekend)
    engine.SetFirstDayOfWeek(Weekday::Monday);
    const CalendarGrid gGrid = engine.BuildMonthGrid();
    CHECK_EQ(gGrid.weekdayHeaders[0], Weekday::Monday);
    CHECK_EQ(gGrid.weekdayHeaders[6], Weekday::Sunday);

    int currentMonthCount = 0;
    int todayCount = 0;
    int selectedCount = 0;
    for (const auto& cell : gGrid.cells) {
        if (cell.isCurrentMonth) ++currentMonthCount;
        if (cell.isToday) {
            ++todayCount;
            CHECK_EQ(cell.date.gregorian, (GregorianDate{2026, 11, 28}));
            CHECK_EQ(cell.date.jalali, (JalaliDate{1405, 9, 7}));
            CHECK(cell.isCurrentWeek);
        }
        if (cell.isSelected) ++selectedCount;
        if (cell.date.weekday == Weekday::Friday) {
            CHECK(cell.isWeekend);
        }
    }
    CHECK_EQ(currentMonthCount, 30);
    CHECK_EQ(todayCount, 1);
    CHECK_EQ(selectedCount, 1);

    // Dual header span for November 2026: spans Aban 1405 -> Azar 1405
    const DualHeaderSpan gSpan = engine.GetHeaderSpan();
    CHECK_EQ(gSpan.secondaryStartMonth, 8);
    CHECK_EQ(gSpan.secondaryEndMonth, 9);
    CHECK_EQ(gSpan.secondaryStartYear, 1405);

    // Switch primary system to Jalali (anchors on selected 1405-09-07)
    engine.SetPrimarySystem(CalendarSystem::Jalali);
    engine.SetFirstDayOfWeek(Weekday::Saturday);
    CHECK_EQ(engine.GetActiveMonth(), (MonthYear{CalendarSystem::Jalali, 1405, 9}));

    // Navigate forward 4 months in Jalali -> 1406-01 (Nowruz transition)
    engine.NavigateByMonths(4);
    CHECK_EQ(engine.GetActiveMonth(), (MonthYear{CalendarSystem::Jalali, 1406, 1}));
    const CalendarGrid jGrid = engine.BuildMonthGrid();
    int farvardinCount = 0;
    for (const auto& cell : jGrid.cells) {
        if (cell.isCurrentMonth) ++farvardinCount;
    }
    CHECK_EQ(farvardinCount, 31);

    // Return to today
    engine.NavigateToToday();
    CHECK_EQ(engine.GetActiveMonth(), (MonthYear{CalendarSystem::Jalali, 1405, 9}));

    // Select a different Jalali date
    engine.SelectJalaliDate({1403, 12, 30});
    REQUIRE(engine.GetSelectedDate().has_value());
    CHECK_EQ(engine.GetSelectedDate()->gregorian, (GregorianDate{2025, 3, 20}));
}

TEST_CASE("Phase2: Localization names, Persian numerals, and week numbers") {
    CHECK_EQ(CalendarConverter::ToPersianDigits(L"1405/09/07"), L"\u06F1\u06F4\u06F0\u06F5/\u06F0\u06F9/\u06F0\u06F7");
    CHECK_EQ(CalendarConverter::FormatInteger(28, false), L"28");
    CHECK_EQ(CalendarConverter::FormatInteger(7, true), L"\u06F7");
    CHECK(!CalendarConverter::GetJalaliMonthNameFa(9).empty());
    CHECK(!CalendarConverter::GetGregorianMonthNameEn(11).empty());
    CHECK_EQ(CalendarConverter::IsoWeekNumber({2026, 1, 1}), 1);
    CHECK_EQ(CalendarConverter::IsoWeekNumber({2023, 1, 1}), 52);
    CHECK_EQ(CalendarConverter::JalaliWeekNumber({1405, 1, 1}), 1);
}
