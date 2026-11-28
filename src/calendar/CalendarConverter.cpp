#include "dgc/calendar/CalendarConverter.hpp"

#include <array>
#include <ctime>

namespace dgc::calendar {

namespace {

// Borkowski / jalaali-js break years where the 33-year subcycle shifts.
constexpr std::array<int, 20> kJalaliBreaks = {
    -61, 9, 38, 199, 426, 686, 756, 818, 1111, 1181,
    1210, 1635, 2060, 2097, 2192, 2262, 2324, 2394, 2456, 3178
};

// Floor division matching mathematical floor for negative numerators as well as positive.
constexpr int64_t FloorDiv(int64_t a, int64_t b) noexcept {
    int64_t q = a / b;
    const int64_t r = a % b;
    if (r != 0 && ((r < 0) != (b < 0))) {
        --q;
    }
    return q;
}

constexpr int64_t FloorMod(int64_t a, int64_t b) noexcept {
    return a - FloorDiv(a, b) * b;
}

struct JalCalResult {
    int leap = 0;   // Years since last leap year (0 == current year is leap)
    int gy = 0;     // Corresponding Gregorian year of Farvardin 1
    int march = 0;  // Day in March (1..31) when Farvardin 1 occurs
};

JalCalResult JalCal(int jy) noexcept {
    JalCalResult res{};
    const size_t bl = kJalaliBreaks.size();
    res.gy = jy + 621;

    int leapJ = -14;
    int jp = kJalaliBreaks[0];
    int jump = 0;

    for (size_t i = 1; i < bl; ++i) {
        const int jm = kJalaliBreaks[i];
        jump = jm - jp;
        if (jy < jm) {
            break;
        }
        leapJ = leapJ + (jump / 33) * 8 + ((jump % 33) / 4);
        jp = jm;
    }

    int n = jy - jp;
    leapJ = leapJ + (n / 33) * 8 + (((n % 33) + 3) / 4);
    if ((jump % 33) == 4 && (jump - n) == 4) {
        ++leapJ;
    }

    const int leapG = static_cast<int>(FloorDiv(res.gy, 4) - FloorDiv((FloorDiv(res.gy, 100) + 1) * 3, 4) - 150);
    res.march = 20 + leapJ - leapG;

    if ((jump - n) < 6) {
        n = n - jump + ((jump + 4) / 33) * 33;
    }
    int leap = (((n + 1) % 33) - 1) % 4;
    if (leap == -1) {
        leap = 4;
    }
    res.leap = leap;
    return res;
}

}  // namespace

int CalendarConverter::DaysInGregorianMonth(int year, int month) noexcept {
    static constexpr std::array<int, 12> kDays = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) {
        return 0;
    }
    if (month == 2 && IsGregorianLeapYear(year)) {
        return 29;
    }
    return kDays[static_cast<size_t>(month - 1)];
}

bool CalendarConverter::IsValidGregorianDate(const GregorianDate& date) noexcept {
    if (date.month < 1 || date.month > 12 || date.day < 1) {
        return false;
    }
    return date.day <= DaysInGregorianMonth(date.year, date.month);
}

int64_t CalendarConverter::GregorianToJdn(const GregorianDate& date) noexcept {
    const int64_t gy = date.year;
    const int64_t gm = date.month;
    const int64_t gd = date.day;
    const int64_t a = (gm - 8) / 6;
    const int64_t d = ((gy + a + 100100) * 1461) / 4 +
                      (153 * ((gm + 9) % 12) + 2) / 5 +
                      gd - 34840408;
    return d - (((gy + 100100 + a) / 100) * 3) / 4 + 752;
}

GregorianDate CalendarConverter::JdnToGregorian(int64_t jdn) noexcept {
    int64_t j = 4 * jdn + 139361631;
    j = j + (((4 * jdn + 183187720) / 146097) * 3) / 4 * 4 - 3908;
    const int64_t i = ((j % 1461) / 4) * 5 + 308;
    const int day = static_cast<int>((i % 153) / 5 + 1);
    const int month = static_cast<int>(((i / 153) % 12) + 1);
    const int year = static_cast<int>(j / 1461 - 100100 + (8 - month) / 6);
    return GregorianDate{year, month, day};
}

bool CalendarConverter::IsSupportedJalaliYear(int year) noexcept {
    return year >= kMinSupportedJalaliYear && year <= kMaxSupportedJalaliYear;
}

bool CalendarConverter::IsJalaliLeapYear(int year) noexcept {
    if (!IsSupportedJalaliYear(year)) {
        return false;
    }
    return JalCal(year).leap == 0;
}

int CalendarConverter::DaysInJalaliMonth(int year, int month) noexcept {
    if (month < 1 || month > 12) {
        return 0;
    }
    if (month <= 6) {
        return 31;
    }
    if (month <= 11) {
        return 30;
    }
    return IsJalaliLeapYear(year) ? 30 : 29;
}

bool CalendarConverter::IsValidJalaliDate(const JalaliDate& date) noexcept {
    if (!IsSupportedJalaliYear(date.year)) {
        return false;
    }
    if (date.month < 1 || date.month > 12 || date.day < 1) {
        return false;
    }
    return date.day <= DaysInJalaliMonth(date.year, date.month);
}

int64_t CalendarConverter::JalaliToJdn(const JalaliDate& date) noexcept {
    const JalCalResult r = JalCal(date.year);
    const int64_t marchJdn = GregorianToJdn(GregorianDate{r.gy, 3, r.march});
    const int64_t monthDays = (date.month - 1) * 31 - (date.month / 7) * (date.month - 7);
    return marchJdn + monthDays + (date.day - 1);
}

JalaliDate CalendarConverter::JdnToJalali(int64_t jdn) noexcept {
    const GregorianDate g = JdnToGregorian(jdn);
    int jy = g.year - 621;
    const JalCalResult r = JalCal(jy);
    const int64_t jdn1f = GregorianToJdn(GregorianDate{g.year, 3, r.march});
    int64_t k = jdn - jdn1f;

    if (k >= 0) {
        if (k <= 185) {
            const int jm = 1 + static_cast<int>(k / 31);
            const int jd = static_cast<int>(k % 31) + 1;
            return JalaliDate{jy, jm, jd};
        }
        k -= 186;
    } else {
        --jy;
        k += 179;
        if (r.leap == 1) {
            ++k;
        }
    }

    const int jm = 7 + static_cast<int>(k / 30);
    const int jd = static_cast<int>(k % 30) + 1;
    return JalaliDate{jy, jm, jd};
}

JalaliDate CalendarConverter::GregorianToJalali(const GregorianDate& date) noexcept {
    return JdnToJalali(GregorianToJdn(date));
}

GregorianDate CalendarConverter::JalaliToGregorian(const JalaliDate& date) noexcept {
    return JdnToGregorian(JalaliToJdn(date));
}

DualDate CalendarConverter::FromJdn(int64_t jdn) noexcept {
    return DualDate{
        JdnToGregorian(jdn),
        JdnToJalali(jdn),
        WeekdayFromJdn(jdn),
        jdn
    };
}

DualDate CalendarConverter::FromGregorian(const GregorianDate& date) noexcept {
    return FromJdn(GregorianToJdn(date));
}

DualDate CalendarConverter::FromJalali(const JalaliDate& date) noexcept {
    return FromJdn(JalaliToJdn(date));
}

Weekday CalendarConverter::WeekdayFromJdn(int64_t jdn) noexcept {
    // JDN 0 was Monday; (jdn + 1) mod 7 maps 0=Sunday .. 6=Saturday.
    return static_cast<Weekday>(FloorMod(jdn + 1, 7));
}

int CalendarConverter::IsoWeekNumber(const GregorianDate& date) noexcept {
    const int64_t jdn = GregorianToJdn(date);
    // ISO weekday: Monday=0 .. Sunday=6
    const int isoDow = static_cast<int>(FloorMod(jdn, 7));
    const int64_t thursdayJdn = jdn + (3 - isoDow);
    const GregorianDate thursdayDate = JdnToGregorian(thursdayJdn);
    const int64_t jan1Jdn = GregorianToJdn(GregorianDate{thursdayDate.year, 1, 1});
    const int dayOfYear = static_cast<int>(thursdayJdn - jan1Jdn);
    return (dayOfYear / 7) + 1;
}

int CalendarConverter::JalaliWeekNumber(const JalaliDate& date) noexcept {
    const int64_t jdn = JalaliToJdn(date);
    const int64_t farvardin1Jdn = JalaliToJdn(JalaliDate{date.year, 1, 1});
    // Iranian week starts on Saturday (Weekday::Saturday == 6).
    const int firstDayOffset = (static_cast<int>(WeekdayFromJdn(farvardin1Jdn)) + 1) % 7;
    const int dayOfYearZeroBased = static_cast<int>(jdn - farvardin1Jdn);
    return ((dayOfYearZeroBased + firstDayOffset) / 7) + 1;
}

GregorianDate CalendarConverter::GetLocalTodayGregorian() noexcept {
    const std::time_t now = std::time(nullptr);
    std::tm localTm{};
    localtime_s(&localTm, &now);
    return GregorianDate{
        localTm.tm_year + 1900,
        localTm.tm_mon + 1,
        localTm.tm_mday
    };
}

std::wstring_view CalendarConverter::GetGregorianMonthNameEn(int month) noexcept {
    static constexpr std::array<std::wstring_view, 12> kNames = {
        L"January", L"February", L"March", L"April", L"May", L"June",
        L"July", L"August", L"September", L"October", L"November", L"December"
    };
    if (month < 1 || month > 12) return L"";
    return kNames[static_cast<size_t>(month - 1)];
}

std::wstring_view CalendarConverter::GetGregorianMonthNameFa(int month) noexcept {
    static constexpr std::array<std::wstring_view, 12> kNames = {
        L"ژانویه", L"فوریه", L"مارس", L"آوریل", L"مه", L"ژوئن",
        L"ژوئیه", L"اوت", L"سپتامبر", L"اکتبر", L"نوامبر", L"دسامبر"
    };
    if (month < 1 || month > 12) return L"";
    return kNames[static_cast<size_t>(month - 1)];
}

std::wstring_view CalendarConverter::GetJalaliMonthNameFa(int month) noexcept {
    static constexpr std::array<std::wstring_view, 12> kNames = {
        L"فروردین", L"اردیبهشت", L"خرداد", L"تیر", L"مرداد", L"شهریور",
        L"مهر", L"آبان", L"آذر", L"دی", L"بهمن", L"اسفند"
    };
    if (month < 1 || month > 12) return L"";
    return kNames[static_cast<size_t>(month - 1)];
}

std::wstring_view CalendarConverter::GetJalaliMonthNameEn(int month) noexcept {
    static constexpr std::array<std::wstring_view, 12> kNames = {
        L"Farvardin", L"Ordibehesht", L"Khordad", L"Tir", L"Mordad", L"Shahrivar",
        L"Mehr", L"Aban", L"Azar", L"Dey", L"Bahman", L"Esfand"
    };
    if (month < 1 || month > 12) return L"";
    return kNames[static_cast<size_t>(month - 1)];
}

std::wstring_view CalendarConverter::GetWeekdayShortNameEn(Weekday day) noexcept {
    static constexpr std::array<std::wstring_view, 7> kNames = {
        L"Sun", L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat"
    };
    return kNames[static_cast<size_t>(day) % 7];
}

std::wstring_view CalendarConverter::GetWeekdayShortNameFa(Weekday day) noexcept {
    static constexpr std::array<std::wstring_view, 7> kNames = {
        L"ی", L"د", L"س", L"چ", L"پ", L"ج", L"ش"
    };
    return kNames[static_cast<size_t>(day) % 7];
}

std::wstring_view CalendarConverter::GetWeekdayFullNameEn(Weekday day) noexcept {
    static constexpr std::array<std::wstring_view, 7> kNames = {
        L"Sunday", L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday"
    };
    return kNames[static_cast<size_t>(day) % 7];
}

std::wstring_view CalendarConverter::GetWeekdayFullNameFa(Weekday day) noexcept {
    static constexpr std::array<std::wstring_view, 7> kNames = {
        L"یکشنبه", L"دوشنبه", L"سه‌شنبه", L"چهارشنبه", L"پنج‌شنبه", L"جمعه", L"شنبه"
    };
    return kNames[static_cast<size_t>(day) % 7];
}

std::wstring CalendarConverter::ToPersianDigits(std::wstring_view input) {
    std::wstring out;
    out.reserve(input.size());
    for (wchar_t ch : input) {
        if (ch >= L'0' && ch <= L'9') {
            out.push_back(static_cast<wchar_t>(L'\u06F0' + (ch - L'0')));
        } else {
            out.push_back(ch);
        }
    }
    return out;
}

std::wstring CalendarConverter::FormatInteger(int value, bool persianNumerals) {
    std::wstring s = std::to_wstring(value);
    return persianNumerals ? ToPersianDigits(s) : s;
}

}  // namespace dgc::calendar
