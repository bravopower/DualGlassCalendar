#pragma once

#include "dgc/calendar/CalendarTypes.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace dgc::calendar {

/// Gregorian <-> Jalali (Solar Hijri) bidirectional calendar conversion and date utilities.
///
/// Jalali conversion uses the Borkowski / jalaali-js algorithm:
/// - Supported Jalali year range: [-61, 3177] (approx. 560 CE to 3798 CE).
/// - Validated 100% against the astronomical Iranian calendar (.NET PersianCalendar)
///   across 1200..1501 SH (1821..2123 CE), including 1399 and 1403 leap years.
/// - Note: Borkowski's piecewise-linear break table diverges from astronomical equinox
///   calculations starting at 1502-1503 SH (2123-2124 CE).
class CalendarConverter {
public:
    static constexpr int kMinSupportedJalaliYear = -61;
    static constexpr int kMaxSupportedJalaliYear = 3177;

    // Gregorian helpers
    [[nodiscard]] static constexpr bool IsGregorianLeapYear(int year) noexcept {
        return (year % 4 == 0) && ((year % 100 != 0) || (year % 400 == 0));
    }

    [[nodiscard]] static int DaysInGregorianMonth(int year, int month) noexcept;
    [[nodiscard]] static bool IsValidGregorianDate(const GregorianDate& date) noexcept;
    [[nodiscard]] static int64_t GregorianToJdn(const GregorianDate& date) noexcept;
    [[nodiscard]] static GregorianDate JdnToGregorian(int64_t jdn) noexcept;

    // Jalali helpers
    [[nodiscard]] static bool IsSupportedJalaliYear(int year) noexcept;
    [[nodiscard]] static bool IsJalaliLeapYear(int year) noexcept;
    [[nodiscard]] static int DaysInJalaliMonth(int year, int month) noexcept;
    [[nodiscard]] static bool IsValidJalaliDate(const JalaliDate& date) noexcept;
    [[nodiscard]] static int64_t JalaliToJdn(const JalaliDate& date) noexcept;
    [[nodiscard]] static JalaliDate JdnToJalali(int64_t jdn) noexcept;

    // Bidirectional conversions
    [[nodiscard]] static JalaliDate GregorianToJalali(const GregorianDate& date) noexcept;
    [[nodiscard]] static GregorianDate JalaliToGregorian(const JalaliDate& date) noexcept;
    [[nodiscard]] static DualDate FromJdn(int64_t jdn) noexcept;
    [[nodiscard]] static DualDate FromGregorian(const GregorianDate& date) noexcept;
    [[nodiscard]] static DualDate FromJalali(const JalaliDate& date) noexcept;

    // Weekday & week number helpers
    [[nodiscard]] static Weekday WeekdayFromJdn(int64_t jdn) noexcept;
    [[nodiscard]] static int IsoWeekNumber(const GregorianDate& date) noexcept;
    [[nodiscard]] static int JalaliWeekNumber(const JalaliDate& date) noexcept;

    // Local system clock today (pure standard C++ time conversion)
    [[nodiscard]] static GregorianDate GetLocalTodayGregorian() noexcept;

    // Localized names & numerals (data-only; independent of rendering APIs)
    [[nodiscard]] static std::wstring_view GetGregorianMonthNameEn(int month) noexcept;
    [[nodiscard]] static std::wstring_view GetGregorianMonthNameFa(int month) noexcept;
    [[nodiscard]] static std::wstring_view GetJalaliMonthNameFa(int month) noexcept;
    [[nodiscard]] static std::wstring_view GetJalaliMonthNameEn(int month) noexcept;
    [[nodiscard]] static std::wstring_view GetWeekdayShortNameEn(Weekday day) noexcept;
    [[nodiscard]] static std::wstring_view GetWeekdayShortNameFa(Weekday day) noexcept;
    [[nodiscard]] static std::wstring_view GetWeekdayFullNameEn(Weekday day) noexcept;
    [[nodiscard]] static std::wstring_view GetWeekdayFullNameFa(Weekday day) noexcept;

    [[nodiscard]] static std::wstring ToPersianDigits(std::wstring_view input);
    [[nodiscard]] static std::wstring FormatInteger(int value, bool persianNumerals);
};

}  // namespace dgc::calendar
