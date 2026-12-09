#pragma once

#include <vector>

#include "rp/conventions.hpp"
#include "rp/curve.hpp"

namespace rp {

enum class OptionType { Call, Put };

double normCdf(double x);
double normPdf(double x);

// Black-76 price of an option on a forward: discount * (F N(d1) - K N(d2)) for a call.
double black76(OptionType type, double forward, double strike, double vol, double expiry,
               double discount);

struct Greeks {
    double price = 0.0;
    double delta = 0.0;  // dV/dS
    double gamma = 0.0;  // d2V/dS2
    double vega = 0.0;   // dV/dsigma (per 1.00 of volatility)
    double theta = 0.0;  // dV/dt, calendar time, per year (= -dV/dT)
    double rho = 0.0;    // dV/dr (per 1.00 of rate)
};

// Black-Scholes European option with continuous dividend yield q, closed-form Greeks.
Greeks blackScholes(OptionType type, double spot, double strike, double expiry, double rate,
                    double dividendYield, double vol);

// Interest-rate cap (Call) or floor (Put) on the floating-leg periods of `conv`,
// each caplet priced with Black-76 and a flat volatility. The first period is excluded
// (its rate is fixed at the start date), as is usual for spot-starting caps.
// Simplification: fixing date = accrual start (no fixing lag), payment at accrual end.
class CapFloor {
public:
    CapFloor(OptionType type, const Date& start, const Date& unadjustedEnd, double strike,
             double notional, double vol, const Conventions& conv);
    static CapFloor fromTenor(OptionType type, const Date& tradeDate, int tenorMonths,
                              double strike, double notional, double vol, const Conventions& conv);

    double pv(const DiscountCurve& curve) const;
    std::vector<double> capletPVs(const DiscountCurve& curve) const;
    const Date& maturity() const { return dates_.back(); }
    std::size_t numberOfCaplets() const { return dates_.size() > 2 ? dates_.size() - 2 : 0; }

private:
    OptionType type_;
    double strike_, notional_, vol_;
    DayCount floatDc_;
    std::vector<Date> dates_;
};

}  // namespace rp
