"""Cross-checks rates-pricer against QuantLib-Python on the ECB snapshot in data/."""
import math

import pytest
import pyrates
from conftest import ecb_snapshot
from ql_reference import build_curve, swap_npv

DF_TOL = 1e-11           # discount factors
PV_TOL_PER_UNIT = 1e-11  # swap NPV per unit of notional
NOTIONAL = 1e7

OFF_MARKET_SWAPS = [("2Y", 0.020), ("4Y", 0.030), ("6Y", 0.025), ("8Y", 0.020), ("12Y", 0.035),
                    ("15Y", 0.010), ("25Y", 0.030), ("30Y", 0.028)]


@pytest.fixture(scope="module")
def market():
    path, trade_date = ecb_snapshot()
    quotes = pyrates.load_par_yield_csv(path)
    return trade_date, quotes, pyrates.bootstrap(trade_date, quotes), build_curve(trade_date, quotes)


def test_bootstrap_reprices_inputs(market):
    trade_date, quotes, curve, _ = market
    implied = pyrates.implied_quotes(trade_date, quotes, curve)
    assert max(abs(a - q) for a, (_, q) in zip(implied, quotes)) < 1e-10


def test_discount_factors_match_quantlib(market):
    _, _, curve, qlc = market
    for t, df in curve.nodes():
        assert abs(df - qlc.discount(t)) < DF_TOL
    for t in [0.1, 0.75, 1.3, 4.2, 9.9, 17.5, 28.0]:  # between pillars
        assert abs(curve.discount_t(t) - qlc.discount(t)) < DF_TOL


@pytest.mark.parametrize("tenor,rate", OFF_MARKET_SWAPS)
@pytest.mark.parametrize("payer", [True, False])
def test_swap_npv_matches_quantlib(market, tenor, rate, payer):
    trade_date, _, curve, qlc = market
    ours = pyrates.swap(curve, trade_date, tenor, rate, NOTIONAL, "payer" if payer else "receiver")
    ql_npv, ql_fair = swap_npv(qlc, tenor, rate, NOTIONAL, payer)
    assert abs(ours["pv"] - ql_npv) < PV_TOL_PER_UNIT * NOTIONAL
    assert abs(ours["par_rate"] - ql_fair) < 1e-12


def test_black_scholes_put_call_parity():
    S, K, T, r, q, v = 100.0, 95.0, 1.5, 0.025, 0.01, 0.22
    c = pyrates.black_scholes("call", S, K, T, r, q, v)["price"]
    p = pyrates.black_scholes("put", S, K, T, r, q, v)["price"]
    assert abs((c - p) - (S * math.exp(-q * T) - K * math.exp(-r * T))) < 1e-12


def test_cap_minus_floor_is_positive_when_forwards_above_strike(market):
    trade_date, _, curve, _ = market
    cap = pyrates.cap_floor(curve, trade_date, "5Y", 0.001, 1e6, 0.3, True)
    floor = pyrates.cap_floor(curve, trade_date, "5Y", 0.001, 1e6, 0.3, False)
    assert cap > floor > 0.0
