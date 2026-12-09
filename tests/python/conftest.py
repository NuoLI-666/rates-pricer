import glob
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
BUILD = os.environ.get("PYRATES_BUILD_DIR", os.path.join(ROOT, "build"))
sys.path.insert(0, BUILD)
sys.path.insert(0, os.path.join(ROOT, "python"))


def ecb_snapshot():
    files = sorted(glob.glob(os.path.join(ROOT, "data", "ecb_aaa_par_yields_*.csv")))
    if not files:
        raise FileNotFoundError("no ECB snapshot in data/")
    path = files[-1]
    trade_date = os.path.basename(path)[len("ecb_aaa_par_yields_"):-len(".csv")]
    return path, trade_date
