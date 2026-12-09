"""Compares rates-pricer with QuantLib on the ECB snapshot.

Writes results/quantlib_comparison.csv (one row per check) and
results/quantlib_summary.json (maximum absolute gaps).
"""
import csv
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
sys.path.insert(0, os.path.join(ROOT, "build"))
sys.path.insert(0, os.path.join(ROOT, "python"))
sys.path.insert(0, os.path.join(ROOT, "tests", "python"))

import pyrates  # noqa: E402
from conftest import ecb_snapshot  # noqa: E402
from ql_reference import build_curve, swap_npv  # noqa: E402

NOTIONAL = 1e7


def main():
    path, trade = ecb_snapshot()
    quotes = pyrates.load_par_yield_csv(path)
    curve = pyrates.bootstrap(trade, quotes)
    qlc = build_curve(trade, quotes)
    rows = []
    for (tenor, _), (t, df) in zip(quotes, curve.nodes()):
        rows.append(["discount_factor", tenor, f"{t:.6f}", df, qlc.discount(t), df - qlc.discount(t)])
    for years in range(1, 31):
        for k in (0.01, 0.025, 0.04):
            for payer in (True, False):
                ours = pyrates.swap(curve, trade, f"{years}Y", k, NOTIONAL,
                                    "payer" if payer else "receiver")["pv"]
                ref, _ = swap_npv(qlc, f"{years}Y", k, NOTIONAL, payer)
                rows.append(["swap_npv_eur", f"{years}Y {'payer' if payer else 'receiver'} {k:.3f}",
                             "", ours, ref, ours - ref])
    os.makedirs(os.path.join(ROOT, "results"), exist_ok=True)
    with open(os.path.join(ROOT, "results", "quantlib_comparison.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["check", "instrument", "t", "rates_pricer", "quantlib", "difference"])
        w.writerows(rows)
    df_gap = max(abs(r[5]) for r in rows if r[0] == "discount_factor")
    pv_rows = [r for r in rows if r[0] == "swap_npv_eur"]
    pv_gap = max(abs(r[5]) for r in pv_rows)
    summary = {
        "trade_date": trade,
        "snapshot": os.path.relpath(path, ROOT),
        "pillars": len(quotes),
        "max_abs_discount_factor_gap": df_gap,
        "swaps_compared": len(pv_rows),
        "swap_notional_eur": NOTIONAL,
        "max_abs_swap_npv_gap_eur": pv_gap,
        "max_abs_swap_npv_gap_per_unit_notional": pv_gap / NOTIONAL,
    }
    with open(os.path.join(ROOT, "results", "quantlib_summary.json"), "w") as f:
        json.dump(summary, f, indent=2)
    print(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
