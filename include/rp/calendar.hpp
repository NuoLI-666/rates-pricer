#pragma once

#include "rp/date.hpp"

namespace rp {

enum class BusinessDayConvention { Unadjusted, Following, ModifiedFollowing, Preceding };

// Holiday calendar. TARGET uses the fixed TARGET2 closing days
// (1 Jan, Good Friday, Easter Monday, 1 May, 25 and 26 Dec) on top of weekends;
// it ignores the historical one-off closures (e.g. 31 Dec 1999-2001).
class Calendar {
public:
    enum class Kind { WeekendsOnly, Target };

    explicit Calendar(Kind kind = Kind::Target) : kind_(kind) {}
    static Calendar target() { return Calendar(Kind::Target); }
    static Calendar weekendsOnly() { return Calendar(Kind::WeekendsOnly); }

    bool isHoliday(const Date& d) const;
    bool isBusinessDay(const Date& d) const { return !d.isWeekend() && !isHoliday(d); }

    Date adjust(const Date& d, BusinessDayConvention c) const;
    // Moves n business days forward (n > 0) or backward (n < 0).
    Date advanceBusinessDays(const Date& d, int n) const;

    // Easter Sunday of the given year (anonymous Gregorian algorithm).
    static Date easterSunday(int year);

private:
    Kind kind_;
};

}  // namespace rp
