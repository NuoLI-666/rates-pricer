#pragma once

#include <vector>

#include "rp/daycount.hpp"

namespace rp {

// Discount curve P(0, t) with log-linear interpolation on discount factors
// (i.e. piecewise-flat instantaneous forwards). The node (t = 0, P = 1) is implicit.
// Beyond the last node the last forward rate is extended.
class DiscountCurve {
public:
    explicit DiscountCurve(const Date& referenceDate, DayCount dayCount = DayCount::Act365F);
    DiscountCurve(const Date& referenceDate, const std::vector<double>& times,
                  const std::vector<double>& discounts, DayCount dayCount = DayCount::Act365F);

    const Date& referenceDate() const { return ref_; }
    DayCount dayCount() const { return dc_; }

    double time(const Date& d) const { return yearFraction(dc_, ref_, d); }
    double discount(double t) const;
    double discount(const Date& d) const { return discount(time(d)); }
    // Continuously compounded zero rate.
    double zeroRate(double t) const;
    // Simply compounded forward rate between d1 and d2 under the given day count.
    double forwardRate(const Date& d1, const Date& d2, DayCount dc) const;

    // Node access (index 0 is the first user node, the implicit t = 0 node is hidden).
    std::size_t size() const { return t_.size() - 1; }
    double nodeTime(std::size_t i) const { return t_[i + 1]; }
    double nodeDiscount(std::size_t i) const;
    void addNode(double t, double discount);
    void setNodeDiscount(std::size_t i, double discount);

private:
    Date ref_;
    DayCount dc_;
    std::vector<double> t_;
    std::vector<double> logDf_;
};

}  // namespace rp
