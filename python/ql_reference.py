"""QuantLib reference implementation used to validate rates-pricer.

Builds the same single curve with QuantLib's PiecewiseLogLinearDiscount and the same
conventions as rates-pricer (T+2 TARGET spot, Modified Following, deposits ACT/360,
swaps annual 30/360 fixed vs 6M ACT/360 floating, curve time ACT/365F).
"""
import QuantLib as ql


def ql_date(iso: str) -> ql.Date:
    y, m, d = (int(x) for x in iso.split("-"))
    return ql.Date(d, m, y)


def _index(handle=None):
    args = ["EUR6M", ql.Period(6, ql.Months), 2, ql.EURCurrency(), ql.TARGET(),
            ql.ModifiedFollowing, False, ql.Actual360()]
    return ql.IborIndex(*args, handle) if handle is not None else ql.IborIndex(*args)


def build_curve(trade_date: str, quotes):
    """quotes: list of (tenor, rate); tenors below 1Y are deposits, others par swaps."""
    ql.Settings.instance().evaluationDate = ql_date(trade_date)
    cal = ql.TARGET()
    helpers = []
    for tenor, rate in quotes:
        period = ql.Period(tenor)
        q = ql.QuoteHandle(ql.SimpleQuote(rate))
        months = period.length() * (12 if period.units() == ql.Years else 1)
        if months < 12:
            helpers.append(ql.DepositRateHelper(q, period, 2, cal, ql.ModifiedFollowing, False,
                                                ql.Actual360()))
        else:
            helpers.append(ql.SwapRateHelper(q, period, cal, ql.Annual, ql.ModifiedFollowing,
                                             ql.Thirty360(ql.Thirty360.BondBasis), _index()))
    curve = ql.PiecewiseLogLinearDiscount(ql_date(trade_date), helpers, ql.Actual365Fixed())
    curve.enableExtrapolation()
    return curve


def swap_npv(curve, tenor: str, fixed_rate: float, notional: float, payer: bool = True):
    handle = ql.YieldTermStructureHandle(curve)
    swap = ql.MakeVanillaSwap(
        ql.Period(tenor), _index(handle), fixed_rate, ql.Period(0, ql.Days),
        fixedLegTenor=ql.Period(1, ql.Years),
        fixedLegDayCount=ql.Thirty360(ql.Thirty360.BondBasis),
        fixedLegConvention=ql.ModifiedFollowing, nominal=notional,
        swapType=ql.Swap.Payer if payer else ql.Swap.Receiver,
        pricingEngine=ql.DiscountingSwapEngine(handle))
    return swap.NPV(), swap.fairRate()
