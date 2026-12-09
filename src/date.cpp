#include "rp/date.hpp"

#include <cstdio>
#include <stdexcept>

namespace rp {
namespace {

// Civil-date <-> day-count conversions (H. Hinnant, "chrono-compatible low-level date algorithms").
int daysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const int yoe = y - era * 400;
    const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void civilFromDays(int z, int& y, int& m, int& d) {
    z += 719468;
    const int era = (z >= 0 ? z : z - 146096) / 146097;
    const int doe = z - era * 146097;
    const int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp + (mp < 10 ? 3 : -9);
    y = yoe + era * 400 + (m <= 2);
}

}  // namespace

bool Date::isLeap(int year) { return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0; }

int Date::daysInMonth(int year, int month) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && isLeap(year)) return 29;
    return days[month - 1];
}

Date::Date(int year, int month, int day) {
    if (month < 1 || month > 12 || day < 1 || day > daysInMonth(year, month))
        throw std::invalid_argument("invalid date");
    serial_ = daysFromCivil(year, month, day);
}

Date Date::fromSerial(int serial) {
    Date d;
    d.serial_ = serial;
    return d;
}

Date Date::parse(const std::string& iso) {
    int y = 0, m = 0, d = 0;
    if (std::sscanf(iso.c_str(), "%d-%d-%d", &y, &m, &d) != 3)
        throw std::invalid_argument("cannot parse date: " + iso);
    return Date(y, m, d);
}

int Date::year() const {
    int y, m, d;
    civilFromDays(serial_, y, m, d);
    return y;
}

int Date::month() const {
    int y, m, d;
    civilFromDays(serial_, y, m, d);
    return m;
}

int Date::day() const {
    int y, m, d;
    civilFromDays(serial_, y, m, d);
    return d;
}

int Date::weekday() const {
    // 1970-01-01 was a Thursday (ISO 4).
    const int w = ((serial_ % 7) + 7 + 3) % 7;  // 0 = Monday
    return w + 1;
}

bool Date::isEndOfMonth() const {
    int y, m, d;
    civilFromDays(serial_, y, m, d);
    return d == daysInMonth(y, m);
}

Date Date::addMonths(int n) const {
    int y, m, d;
    civilFromDays(serial_, y, m, d);
    int total = y * 12 + (m - 1) + n;
    int ny = total >= 0 ? total / 12 : (total - 11) / 12;
    int nm = total - ny * 12 + 1;
    int nd = d > daysInMonth(ny, nm) ? daysInMonth(ny, nm) : d;
    return Date(ny, nm, nd);
}

std::string Date::iso() const {
    int y, m, d;
    civilFromDays(serial_, y, m, d);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d", y, m, d);
    return buf;
}

}  // namespace rp
