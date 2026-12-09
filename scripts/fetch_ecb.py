"""Download a snapshot of the ECB euro-area AAA par-yield curve (dataset YC).

Usage: python scripts/fetch_ecb.py YYYY-MM-DD [ecb_export.csv]
With a second argument, an ECB CSV export already downloaded (format=csvdata) is used
instead of the API; it may contain several dates, only YYYY-MM-DD is kept.
Writes data/raw/ecb_yc_<date>.csv (API download, untouched) and
data/ecb_aaa_par_yields_<date>.csv (tenor,par_yield_pct,series_key) used by the library.
Series key: YC/B.U2.EUR.4F.G_N_A.SV_C_YM.PY_<tenor> (Svensson par yields, AAA-rated
central government bonds, all euro-area issuers).
"""
import csv
import io
import os
import sys
import urllib.request

TENORS = ["3M", "6M", "9M", "1Y", "2Y", "3Y", "4Y", "5Y", "6Y", "7Y", "8Y", "9Y", "10Y",
          "12Y", "15Y", "20Y", "25Y", "30Y"]
BASE = "https://data-api.ecb.europa.eu/service/data/YC/B.U2.EUR.4F.G_N_A.SV_C_YM."
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))


def main(date: str, local: str = None) -> None:
    if local:
        with open(local, encoding="utf-8") as f:
            raw = f.read()
    else:
        key = "+".join("PY_" + t for t in TENORS)
        url = f"{BASE}{key}?format=csvdata&startPeriod={date}&endPeriod={date}"
        with urllib.request.urlopen(url, timeout=60) as r:
            raw = r.read().decode("utf-8")
    if not local:
        os.makedirs(os.path.join(ROOT, "data", "raw"), exist_ok=True)
        with open(os.path.join(ROOT, "data", "raw", f"ecb_yc_{date}.csv"), "w") as f:
            f.write(raw)
    rows = {}
    for row in csv.DictReader(io.StringIO(raw)):
        if row["TIME_PERIOD"] != date:
            continue
        tenor = row["DATA_TYPE_FM"].split("_", 1)[1]
        rows[tenor] = (row["OBS_VALUE"], row["KEY"])
    missing = [t for t in TENORS if t not in rows]
    if missing:
        sys.exit(f"no ECB observation on {date} for {missing}")
    out = os.path.join(ROOT, "data", f"ecb_aaa_par_yields_{date}.csv")
    with open(out, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["tenor", "par_yield_pct", "series_key"])
        for t in TENORS:
            w.writerow([t, rows[t][0], rows[t][1]])
    print("wrote", out)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None)
