#pragma once

#include <vector>

#include "rp/conventions.hpp"
#include "rp/curve.hpp"

namespace rp {

// Money-market deposit: lend `notional` at `start`, receive notional * (1 + r * tau) at `end`.
class Deposit {
public:
    Deposit(const Date& start, const Date& end, double rate, double notional, DayCount dayCount);
    static Deposit fromTenor(const Date& tradeDate, int tenorMonths, double rate,
                             const Conventions& conv, double notional = 1.0);

    double pv(const DiscountCurve& curve) const;
    double impliedRate(const DiscountCurve& curve) const;
    const Date& start() const { return start_; }
    const Date& maturity() const { return end_; }

private:
    Date start_, end_;
    double rate_, notional_, tau_;
};

enum class SwapSide { Payer, Receiver };  // Payer pays the fixed rate.

// Fixed-for-floating interest-rate swap in a single-curve framework:
// floating coupons are projected off the same curve used for discounting.
class VanillaSwap {
public:
    VanillaSwap(const Date& start, const Date& unadjustedEnd, double fixedRate, double notional,
                SwapSide side, const Conventions& conv);
    // Spot-starting swap with a tenor in months (e.g. 120 for 10Y).
    static VanillaSwap fromTenor(const Date& tradeDate, int tenorMonths, double fixedRate,
                                 double notional, SwapSide side, const Conventions& conv);

    double fixedLegPV(const DiscountCurve& curve) const;  // value of the fixed coupons
    double floatLegPV(const DiscountCurve& curve) const;  // value of the floating coupons
    double annuity(const DiscountCurve& curve) const;     // sum tau_i * P(t_i), per unit notional
    double pv(const DiscountCurve& curve) const;          // from the holder's side
    double parRate(const DiscountCurve& curve) const;

    const Date& start() const { return fixedDates_.front(); }
    const Date& maturity() const { return fixedDates_.back(); }
    double fixedRate() const { return fixedRate_; }
    double notional() const { return notional_; }
    SwapSide side() const { return side_; }
    const std::vector<Date>& fixedDates() const { return fixedDates_; }
    const std::vector<Date>& floatDates() const { return floatDates_; }

private:
    double fixedRate_, notional_;
    SwapSide side_;
    std::vector<Date> fixedDates_, floatDates_;
    std::vector<double> fixedTau_, floatTau_;
};

}  // namespace rp
