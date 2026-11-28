#include "dgc/calendar/DualCalendarEngine.hpp"

#include <algorithm>

namespace dgc::calendar {

DualCalendarEngine::DualCalendarEngine()
    : DualCalendarEngine(CalendarConverter::GetLocalTodayGregorian()) {}

DualCalendarEngine::DualCalendarEngine(const GregorianDate& initialToday) {
    today_ = CalendarConverter::FromGregorian(initialToday);
    selectedDate_ = today_;
    activeMonth_ = MonthYearFromDualDate(today_, primarySystem_);
}

MonthYear DualCalendarEngine::MonthYearFromDualDate(const DualDate& d, CalendarSystem sys) noexcept {
    if (sys == CalendarSystem::Gregorian) {
        return MonthYear{CalendarSystem::Gregorian, d.gregorian.year, d.gregorian.month};
    }
    return MonthYear{CalendarSystem::Jalali, d.jalali.year, d.jalali.month};
}

void DualCalendarEngine::SetPrimarySystem(CalendarSystem system) {
    if (primarySystem_ == system) {
        return;
    }

    // Anchor on the currently selected date if it lies inside the active month,
    // otherwise anchor on the 15th (midpoint) of the currently displayed month.
    DualDate anchor = CalendarConverter::FromJdn(FirstDayJdnOfActiveMonth() + 14);
    if (selectedDate_.has_value()) {
        const MonthYear selMonth = MonthYearFromDualDate(*selectedDate_, primarySystem_);
        if (selMonth == activeMonth_) {
            anchor = *selectedDate_;
        }
    }

    primarySystem_ = system;
    activeMonth_ = MonthYearFromDualDate(anchor, primarySystem_);
}

bool DualCalendarEngine::IsWeekend(Weekday day) const noexcept {
    return (weekendMask_ & (1u << static_cast<uint8_t>(day))) != 0;
}

bool DualCalendarEngine::RefreshToday() {
    const GregorianDate localToday = CalendarConverter::GetLocalTodayGregorian();
    const int64_t newJdn = CalendarConverter::GregorianToJdn(localToday);
    if (newJdn == today_.jdn) {
        return false;
    }
    today_ = CalendarConverter::FromJdn(newJdn);
    return true;
}

void DualCalendarEngine::SetTodayForTesting(const GregorianDate& today) {
    today_ = CalendarConverter::FromGregorian(today);
}

void DualCalendarEngine::SelectDateByJdn(int64_t jdn) {
    selectedDate_ = CalendarConverter::FromJdn(jdn);
}

void DualCalendarEngine::SelectGregorianDate(const GregorianDate& date) {
    if (!CalendarConverter::IsValidGregorianDate(date)) {
        return;
    }
    selectedDate_ = CalendarConverter::FromGregorian(date);
}

void DualCalendarEngine::SelectJalaliDate(const JalaliDate& date) {
    if (!CalendarConverter::IsValidJalaliDate(date)) {
        return;
    }
    selectedDate_ = CalendarConverter::FromJalali(date);
}

void DualCalendarEngine::NavigateNextMonth() {
    NavigateByMonths(1);
}

void DualCalendarEngine::NavigatePreviousMonth() {
    NavigateByMonths(-1);
}

void DualCalendarEngine::NavigateByMonths(int deltaMonths) {
    const int totalMonths = activeMonth_.year * 12 + (activeMonth_.month - 1) + deltaMonths;
    int nextYear = totalMonths / 12;
    int nextMonthIndex = totalMonths % 12;
    if (nextMonthIndex < 0) {
        nextMonthIndex += 12;
        --nextYear;
    }
    NavigateToMonth(nextYear, nextMonthIndex + 1);
}

void DualCalendarEngine::NavigateToMonth(int year, int month) {
    month = std::clamp(month, 1, 12);
    if (primarySystem_ == CalendarSystem::Jalali) {
        year = std::clamp(
            year,
            CalendarConverter::kMinSupportedJalaliYear,
            CalendarConverter::kMaxSupportedJalaliYear);
    }
    activeMonth_ = MonthYear{primarySystem_, year, month};
}

void DualCalendarEngine::NavigateToToday() {
    activeMonth_ = MonthYearFromDualDate(today_, primarySystem_);
    selectedDate_ = today_;
}

int64_t DualCalendarEngine::FirstDayJdnOfActiveMonth() const noexcept {
    if (activeMonth_.system == CalendarSystem::Gregorian) {
        return CalendarConverter::GregorianToJdn(GregorianDate{activeMonth_.year, activeMonth_.month, 1});
    }
    return CalendarConverter::JalaliToJdn(JalaliDate{activeMonth_.year, activeMonth_.month, 1});
}

int DualCalendarEngine::DaysInActiveMonth() const noexcept {
    if (activeMonth_.system == CalendarSystem::Gregorian) {
        return CalendarConverter::DaysInGregorianMonth(activeMonth_.year, activeMonth_.month);
    }
    return CalendarConverter::DaysInJalaliMonth(activeMonth_.year, activeMonth_.month);
}

CalendarGrid DualCalendarEngine::BuildMonthGrid() const {
    CalendarGrid grid{};
    grid.activeMonth = activeMonth_;
    grid.firstDayOfWeek = firstDayOfWeek_;

    for (int col = 0; col < CalendarGrid::kCols; ++col) {
        grid.weekdayHeaders[static_cast<size_t>(col)] =
            static_cast<Weekday>((static_cast<int>(firstDayOfWeek_) + col) % 7);
    }

    const int64_t monthStartJdn = FirstDayJdnOfActiveMonth();
    const int daysInMonth = DaysInActiveMonth();
    const Weekday monthStartWeekday = CalendarConverter::WeekdayFromJdn(monthStartJdn);

    const int leadingDays =
        (static_cast<int>(monthStartWeekday) - static_cast<int>(firstDayOfWeek_) + 7) % 7;
    const int64_t gridStartJdn = monthStartJdn - leadingDays;

    // Determine the week range containing today_ for current-week highlighting
    const int todayOffsetFromWeekStart =
        (static_cast<int>(today_.weekday) - static_cast<int>(firstDayOfWeek_) + 7) % 7;
    const int64_t currentWeekStartJdn = today_.jdn - todayOffsetFromWeekStart;
    const int64_t currentWeekEndJdn = currentWeekStartJdn + 6;

    for (int row = 0; row < CalendarGrid::kRows; ++row) {
        const int64_t rowStartJdn = gridStartJdn + row * 7;
        const DualDate rowStartDate = CalendarConverter::FromJdn(rowStartJdn);
        grid.weekNumbers[static_cast<size_t>(row)] =
            (activeMonth_.system == CalendarSystem::Jalali)
                ? CalendarConverter::JalaliWeekNumber(rowStartDate.jalali)
                : CalendarConverter::IsoWeekNumber(rowStartDate.gregorian);

        for (int col = 0; col < CalendarGrid::kCols; ++col) {
            const int idx = row * CalendarGrid::kCols + col;
            const int64_t cellJdn = rowStartJdn + col;
            const DualDate cellDate = CalendarConverter::FromJdn(cellJdn);

            CalendarGridCell& cell = grid.cells[static_cast<size_t>(idx)];
            cell.date = cellDate;
            cell.row = row;
            cell.col = col;
            cell.isCurrentMonth = (cellJdn >= monthStartJdn) && (cellJdn < monthStartJdn + daysInMonth);
            cell.isToday = (cellJdn == today_.jdn);
            cell.isSelected = selectedDate_.has_value() && (cellJdn == selectedDate_->jdn);
            cell.isWeekend = IsWeekend(cellDate.weekday);
            cell.isCurrentWeek = (cellJdn >= currentWeekStartJdn) && (cellJdn <= currentWeekEndJdn);
        }
    }

    return grid;
}

DualHeaderSpan DualCalendarEngine::GetHeaderSpan() const {
    const int64_t startJdn = FirstDayJdnOfActiveMonth();
    const int64_t endJdn = startJdn + DaysInActiveMonth() - 1;
    const DualDate startDate = CalendarConverter::FromJdn(startJdn);
    const DualDate endDate = CalendarConverter::FromJdn(endJdn);

    DualHeaderSpan span{};
    span.primaryMonth = activeMonth_;
    if (activeMonth_.system == CalendarSystem::Gregorian) {
        span.secondaryStartYear = startDate.jalali.year;
        span.secondaryStartMonth = startDate.jalali.month;
        span.secondaryEndYear = endDate.jalali.year;
        span.secondaryEndMonth = endDate.jalali.month;
    } else {
        span.secondaryStartYear = startDate.gregorian.year;
        span.secondaryStartMonth = startDate.gregorian.month;
        span.secondaryEndYear = endDate.gregorian.year;
        span.secondaryEndMonth = endDate.gregorian.month;
    }
    return span;
}

}  // namespace dgc::calendar
