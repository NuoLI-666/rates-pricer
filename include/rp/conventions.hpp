#pragma once

#include "rp/calendar.hpp"
#include "rp/daycount.hpp"

namespace rp {

// Market conventions for a single-curve EUR setup.
// Defaults: T+2 spot on TARGET, Modified Following; deposits ACT/360;
// swaps pay an annual 30/360 fixed leg against a semi-annual ACT/360 floating leg;
// curve time is measured in ACT/365F from the trade date.
struct Conventions {
    Calendar calendar = Calendar::target();
    BusinessDayConvention bdc = BusinessDayConvention::ModifiedFollowing;
    int spotLag = 2;
    DayCount depositDayCount = DayCount::Act360;
    DayCount fixedDayCount = DayCount::Thirty360;
    int fixedTenorMonths = 12;
    DayCount floatDayCount = DayCount::Act360;
    int floatTenorMonths = 6;
    DayCount curveDayCount = DayCount::Act365F;

    Date spotDate(const Date& tradeDate) const {
        return calendar.advanceBusinessDays(
            calendar.adjust(tradeDate, BusinessDayConvention::Following), spotLag);
    }
};

}  // namespace rp
