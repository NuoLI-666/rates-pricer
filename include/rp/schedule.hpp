#pragma once

#include <vector>

#include "rp/calendar.hpp"

namespace rp {

// Payment schedule generated backward from the unadjusted end date in steps of
// `tenorMonths` (a short front stub appears if the term is not a whole number of periods).
// All dates, including start and end, are adjusted with `convention`.
std::vector<Date> makeSchedule(const Date& start, const Date& unadjustedEnd, int tenorMonths,
                               const Calendar& cal, BusinessDayConvention convention);

}  // namespace rp
