#pragma once

#include <string>

#include "rp/date.hpp"

namespace rp {

// Act360: actual days / 360. Act365F: actual days / 365.
// Thirty360: 30/360 Bond Basis (ISDA): D1 = min(D1, 30); D2 = 30 if D2 == 31 and D1 >= 30.
enum class DayCount { Act360, Act365F, Thirty360 };

double yearFraction(DayCount dc, const Date& d1, const Date& d2);
int dayCount(DayCount dc, const Date& d1, const Date& d2);
std::string toString(DayCount dc);

}  // namespace rp
