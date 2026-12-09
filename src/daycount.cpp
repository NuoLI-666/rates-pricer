#include "rp/daycount.hpp"

namespace rp {

int dayCount(DayCount dc, const Date& d1, const Date& d2) {
    if (dc != DayCount::Thirty360) return d2 - d1;
    int dd1 = d1.day();
    int dd2 = d2.day();
    if (dd1 == 31) dd1 = 30;
    if (dd2 == 31 && dd1 >= 30) dd2 = 30;
    return 360 * (d2.year() - d1.year()) + 30 * (d2.month() - d1.month()) + (dd2 - dd1);
}

double yearFraction(DayCount dc, const Date& d1, const Date& d2) {
    switch (dc) {
        case DayCount::Act360:
            return (d2 - d1) / 360.0;
        case DayCount::Act365F:
            return (d2 - d1) / 365.0;
        case DayCount::Thirty360:
            return dayCount(dc, d1, d2) / 360.0;
    }
    return 0.0;
}

std::string toString(DayCount dc) {
    switch (dc) {
        case DayCount::Act360:
            return "ACT/360";
        case DayCount::Act365F:
            return "ACT/365F";
        case DayCount::Thirty360:
            return "30/360";
    }
    return "?";
}

}  // namespace rp
