#include "rp/schedule.hpp"

#include <algorithm>
#include <stdexcept>

namespace rp {

std::vector<Date> makeSchedule(const Date& start, const Date& unadjustedEnd, int tenorMonths,
                               const Calendar& cal, BusinessDayConvention convention) {
    if (!(start < unadjustedEnd)) throw std::invalid_argument("schedule: start must precede end");
    if (tenorMonths <= 0) throw std::invalid_argument("schedule: tenor must be positive");

    std::vector<Date> unadjusted{unadjustedEnd};
    for (int k = 1;; ++k) {
        // Each date is computed from the end date (not iteratively) to avoid day drift.
        const Date d = unadjustedEnd.addMonths(-k * tenorMonths);
        if (!(start < d)) break;
        unadjusted.push_back(d);
    }
    unadjusted.push_back(start);
    std::reverse(unadjusted.begin(), unadjusted.end());

    std::vector<Date> out;
    out.reserve(unadjusted.size());
    for (const Date& d : unadjusted) {
        const Date a = cal.adjust(d, convention);
        if (out.empty() || out.back() < a) out.push_back(a);
    }
    return out;
}

}  // namespace rp
