#include "rp/instruments.hpp"

#include "rp/schedule.hpp"

namespace rp {

Deposit::Deposit(const Date& start, const Date& end, double rate, double notional,
                 DayCount dayCount)
    : start_(start),
      end_(end),
      rate_(rate),
      notional_(notional),
      tau_(yearFraction(dayCount, start, end)) {}

Deposit Deposit::fromTenor(const Date& tradeDate, int tenorMonths, double rate,
                           const Conventions& conv, double notional) {
    const Date start = conv.spotDate(tradeDate);
    const Date end = conv.calendar.adjust(start.addMonths(tenorMonths), conv.bdc);
    return Deposit(start, end, rate, notional, conv.depositDayCount);
}

double Deposit::pv(const DiscountCurve& curve) const {
    return notional_ * ((1.0 + rate_ * tau_) * curve.discount(end_) - curve.discount(start_));
}

double Deposit::impliedRate(const DiscountCurve& curve) const {
    return (curve.discount(start_) / curve.discount(end_) - 1.0) / tau_;
}

VanillaSwap::VanillaSwap(const Date& start, const Date& unadjustedEnd, double fixedRate,
                         double notional, SwapSide side, const Conventions& conv)
    : fixedRate_(fixedRate), notional_(notional), side_(side) {
    fixedDates_ =
        makeSchedule(start, unadjustedEnd, conv.fixedTenorMonths, conv.calendar, conv.bdc);
    floatDates_ =
        makeSchedule(start, unadjustedEnd, conv.floatTenorMonths, conv.calendar, conv.bdc);
    for (std::size_t i = 1; i < fixedDates_.size(); ++i)
        fixedTau_.push_back(yearFraction(conv.fixedDayCount, fixedDates_[i - 1], fixedDates_[i]));
    for (std::size_t i = 1; i < floatDates_.size(); ++i)
        floatTau_.push_back(yearFraction(conv.floatDayCount, floatDates_[i - 1], floatDates_[i]));
}

VanillaSwap VanillaSwap::fromTenor(const Date& tradeDate, int tenorMonths, double fixedRate,
                                   double notional, SwapSide side, const Conventions& conv) {
    const Date start = conv.spotDate(tradeDate);
    return VanillaSwap(start, start.addMonths(tenorMonths), fixedRate, notional, side, conv);
}

double VanillaSwap::annuity(const DiscountCurve& curve) const {
    double a = 0.0;
    for (std::size_t i = 0; i < fixedTau_.size(); ++i)
        a += fixedTau_[i] * curve.discount(fixedDates_[i + 1]);
    return a;
}

double VanillaSwap::fixedLegPV(const DiscountCurve& curve) const {
    return notional_ * fixedRate_ * annuity(curve);
}

double VanillaSwap::floatLegPV(const DiscountCurve& curve) const {
    double pv = 0.0;
    double dfStart = curve.discount(floatDates_[0]);
    for (std::size_t i = 0; i < floatTau_.size(); ++i) {
        const double dfEnd = curve.discount(floatDates_[i + 1]);
        const double forward = (dfStart / dfEnd - 1.0) / floatTau_[i];
        pv += forward * floatTau_[i] * dfEnd;
        dfStart = dfEnd;
    }
    return notional_ * pv;
}

double VanillaSwap::pv(const DiscountCurve& curve) const {
    const double payer = floatLegPV(curve) - fixedLegPV(curve);
    return side_ == SwapSide::Payer ? payer : -payer;
}

double VanillaSwap::parRate(const DiscountCurve& curve) const {
    return floatLegPV(curve) / (notional_ * annuity(curve));
}

}  // namespace rp
