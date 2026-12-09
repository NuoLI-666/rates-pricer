#include "rp/options.hpp"

#include <cmath>
#include <stdexcept>

#include "rp/schedule.hpp"

namespace rp {

double normCdf(double x) { return 0.5 * std::erfc(-x / std::sqrt(2.0)); }

double normPdf(double x) {
    static const double invSqrt2Pi = 0.3989422804014327;
    return invSqrt2Pi * std::exp(-0.5 * x * x);
}

double black76(OptionType type, double forward, double strike, double vol, double expiry,
               double discount) {
    if (expiry <= 0.0 || vol <= 0.0) {  // intrinsic value
        const double payoff = type == OptionType::Call ? forward - strike : strike - forward;
        return discount * (payoff > 0.0 ? payoff : 0.0);
    }
    if (forward <= 0.0 || strike <= 0.0)
        throw std::invalid_argument("black76: lognormal model needs positive forward and strike");
    const double sd = vol * std::sqrt(expiry);
    const double d1 = std::log(forward / strike) / sd + 0.5 * sd;
    const double d2 = d1 - sd;
    if (type == OptionType::Call) return discount * (forward * normCdf(d1) - strike * normCdf(d2));
    return discount * (strike * normCdf(-d2) - forward * normCdf(-d1));
}

Greeks blackScholes(OptionType type, double S, double K, double T, double r, double q, double vol) {
    if (S <= 0.0 || K <= 0.0 || T <= 0.0 || vol <= 0.0)
        throw std::invalid_argument("blackScholes: inputs must be positive");
    const double sqrtT = std::sqrt(T);
    const double d1 = (std::log(S / K) + (r - q + 0.5 * vol * vol) * T) / (vol * sqrtT);
    const double d2 = d1 - vol * sqrtT;
    const double dq = std::exp(-q * T);
    const double dr = std::exp(-r * T);
    const double pdf = normPdf(d1);

    Greeks g;
    g.gamma = dq * pdf / (S * vol * sqrtT);
    g.vega = S * dq * pdf * sqrtT;
    const double decay = -S * dq * pdf * vol / (2.0 * sqrtT);
    if (type == OptionType::Call) {
        g.price = S * dq * normCdf(d1) - K * dr * normCdf(d2);
        g.delta = dq * normCdf(d1);
        g.theta = decay - r * K * dr * normCdf(d2) + q * S * dq * normCdf(d1);
        g.rho = K * T * dr * normCdf(d2);
    } else {
        g.price = K * dr * normCdf(-d2) - S * dq * normCdf(-d1);
        g.delta = -dq * normCdf(-d1);
        g.theta = decay + r * K * dr * normCdf(-d2) - q * S * dq * normCdf(-d1);
        g.rho = -K * T * dr * normCdf(-d2);
    }
    return g;
}

CapFloor::CapFloor(OptionType type, const Date& start, const Date& unadjustedEnd, double strike,
                   double notional, double vol, const Conventions& conv)
    : type_(type),
      strike_(strike),
      notional_(notional),
      vol_(vol),
      floatDc_(conv.floatDayCount),
      dates_(makeSchedule(start, unadjustedEnd, conv.floatTenorMonths, conv.calendar, conv.bdc)) {}

CapFloor CapFloor::fromTenor(OptionType type, const Date& tradeDate, int tenorMonths, double strike,
                             double notional, double vol, const Conventions& conv) {
    const Date start = conv.spotDate(tradeDate);
    return CapFloor(type, start, start.addMonths(tenorMonths), strike, notional, vol, conv);
}

std::vector<double> CapFloor::capletPVs(const DiscountCurve& curve) const {
    std::vector<double> out;
    for (std::size_t i = 1; i + 1 < dates_.size(); ++i) {
        const Date& s = dates_[i];
        const Date& e = dates_[i + 1];
        const double tau = yearFraction(floatDc_, s, e);
        const double fwd = curve.forwardRate(s, e, floatDc_);
        const double expiry = curve.time(s);
        out.push_back(notional_ * tau *
                      black76(type_, fwd, strike_, vol_, expiry, curve.discount(e)));
    }
    return out;
}

double CapFloor::pv(const DiscountCurve& curve) const {
    double total = 0.0;
    for (double v : capletPVs(curve)) total += v;
    return total;
}

}  // namespace rp
