#include "rp/calendar.hpp"

namespace rp {

Date Calendar::easterSunday(int year) {
    const int a = year % 19;
    const int b = year / 100;
    const int c = year % 100;
    const int d = b / 4;
    const int e = b % 4;
    const int f = (b + 8) / 25;
    const int g = (b - f + 1) / 3;
    const int h = (19 * a + b - d - g + 15) % 30;
    const int i = c / 4;
    const int k = c % 4;
    const int l = (32 + 2 * e + 2 * i - h - k) % 7;
    const int m = (a + 11 * h + 22 * l) / 451;
    const int month = (h + l - 7 * m + 114) / 31;
    const int day = ((h + l - 7 * m + 114) % 31) + 1;
    return Date(year, month, day);
}

bool Calendar::isHoliday(const Date& d) const {
    if (kind_ == Kind::WeekendsOnly) return false;
    const int m = d.month();
    const int day = d.day();
    if ((m == 1 && day == 1) || (m == 5 && day == 1) || (m == 12 && (day == 25 || day == 26)))
        return true;
    const Date easter = easterSunday(d.year());
    return d == easter.addDays(-2) || d == easter.addDays(1);  // Good Friday, Easter Monday
}

Date Calendar::adjust(const Date& d, BusinessDayConvention c) const {
    if (c == BusinessDayConvention::Unadjusted || isBusinessDay(d)) return d;
    if (c == BusinessDayConvention::Preceding) {
        Date x = d;
        while (!isBusinessDay(x)) x = x.addDays(-1);
        return x;
    }
    Date x = d;
    while (!isBusinessDay(x)) x = x.addDays(1);
    if (c == BusinessDayConvention::ModifiedFollowing && x.month() != d.month()) {
        x = d;
        while (!isBusinessDay(x)) x = x.addDays(-1);
    }
    return x;
}

Date Calendar::advanceBusinessDays(const Date& d, int n) const {
    Date x = d;
    const int step = n >= 0 ? 1 : -1;
    for (int left = n >= 0 ? n : -n; left > 0;) {
        x = x.addDays(step);
        if (isBusinessDay(x)) --left;
    }
    return x;
}

}  // namespace rp
