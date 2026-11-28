#pragma once

#include "dgc/calendar/CalendarConverter.hpp"
#include "dgc/calendar/CalendarTypes.hpp"

#include <cstdint>
#include <optional>

namespace dgc::calendar {

/// UI-independent controller for dual Gregorian/Jalali month navigation,
/// selection state, today detection, and 6x7 calendar grid construction.
class DualCalendarEngine {
public:
    DualCalendarEngine();
    explicit DualCalendarEngine(const GregorianDate& initialToday);

    // Configuration
    void SetPrimarySystem(CalendarSystem system);
    [[nodiscard]] CalendarSystem GetPrimarySystem() const noexcept { return primarySystem_; }

    void SetFirstDayOfWeek(Weekday firstDay) noexcept { firstDayOfWeek_ = firstDay; }
    [[nodiscard]] Weekday GetFirstDayOfWeek() const noexcept { return firstDayOfWeek_; }

    /// Bitmask of Weekday values (bit `1 << static_cast<int>(day)`).
    void SetWeekendMask(uint8_t mask) noexcept { weekendMask_ = mask; }
    [[nodiscard]] uint8_t GetWeekendMask() const noexcept { return weekendMask_; }
    [[nodiscard]] bool IsWeekend(Weekday day) const noexcept;

    // Today & selection state
    bool RefreshToday();
    void SetTodayForTesting(const GregorianDate& today);
    [[nodiscard]] const DualDate& GetToday() const noexcept { return today_; }

    void SelectDateByJdn(int64_t jdn);
    void SelectGregorianDate(const GregorianDate& date);
    void SelectJalaliDate(const JalaliDate& date);
    void ClearSelection() noexcept { selectedDate_.reset(); }
    [[nodiscard]] const std::optional<DualDate>& GetSelectedDate() const noexcept { return selectedDate_; }

    // Month navigation (operates in primarySystem_)
    void NavigateNextMonth();
    void NavigatePreviousMonth();
    void NavigateByMonths(int deltaMonths);
    void NavigateToMonth(int year, int month);
    void NavigateToToday();

    [[nodiscard]] const MonthYear& GetActiveMonth() const noexcept { return activeMonth_; }

    /// Builds the full 6x7 (42-cell) dual-date grid for the active month.
    [[nodiscard]] CalendarGrid BuildMonthGrid() const;

    /// Returns the primary month/year and the overlapping secondary month range.
    [[nodiscard]] DualHeaderSpan GetHeaderSpan() const;

private:
    static MonthYear MonthYearFromDualDate(const DualDate& d, CalendarSystem sys) noexcept;
    int64_t FirstDayJdnOfActiveMonth() const noexcept;
    int DaysInActiveMonth() const noexcept;

    CalendarSystem primarySystem_ = CalendarSystem::Gregorian;
    Weekday firstDayOfWeek_ = Weekday::Monday;
    uint8_t weekendMask_ = (1u << static_cast<uint8_t>(Weekday::Friday));

    DualDate today_{};
    std::optional<DualDate> selectedDate_;
    MonthYear activeMonth_{};
};

}  // namespace dgc::calendar
