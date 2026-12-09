#include "rp/curve.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace rp {

DiscountCurve::DiscountCurve(const Date& referenceDate, DayCount dayCount)
    : ref_(referenceDate), dc_(dayCount), t_{0.0}, logDf_{0.0} {}

DiscountCurve::DiscountCurve(const Date& referenceDate, const std::vector<double>& times,
                             const std::vector<double>& discounts, DayCount dayCount)
    : DiscountCurve(referenceDate, dayCount) {
    if (times.size() != discounts.size()) throw std::invalid_argument("curve: size mismatch");
    for (std::size_t i = 0; i < times.size(); ++i) addNode(times[i], discounts[i]);
}

void DiscountCurve::addNode(double t, double discount) {
    if (!(t > t_.back())) throw std::invalid_argument("curve: node times must increase");
    if (!(discount > 0.0)) throw std::invalid_argument("curve: discount must be positive");
    t_.push_back(t);
    logDf_.push_back(std::log(discount));
}

void DiscountCurve::setNodeDiscount(std::size_t i, double discount) {
    if (!(discount > 0.0)) throw std::invalid_argument("curve: discount must be positive");
    logDf_.at(i + 1) = std::log(discount);
}

double DiscountCurve::nodeDiscount(std::size_t i) const { return std::exp(logDf_.at(i + 1)); }

double DiscountCurve::discount(double t) const {
    if (t_.size() == 1) return 1.0;
    // Segment [t_k, t_{k+1}] containing t; clamped to the first/last segment for extrapolation.
    const auto it = std::upper_bound(t_.begin(), t_.end(), t);
    std::size_t k = it == t_.begin() ? 0 : static_cast<std::size_t>(it - t_.begin()) - 1;
    k = std::min(k, t_.size() - 2);
    const double w = (t - t_[k]) / (t_[k + 1] - t_[k]);
    return std::exp(logDf_[k] + w * (logDf_[k + 1] - logDf_[k]));
}

double DiscountCurve::zeroRate(double t) const {
    if (t <= 0.0) t = 1e-6;
    return -std::log(discount(t)) / t;
}

double DiscountCurve::forwardRate(const Date& d1, const Date& d2, DayCount dc) const {
    const double tau = yearFraction(dc, d1, d2);
    return (discount(d1) / discount(d2) - 1.0) / tau;
}

}  // namespace rp
