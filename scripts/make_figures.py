"""Builds the README figures and results/speedup.csv from the results/ files."""
import csv
import json
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
RES = os.path.join(ROOT, "results")
sys.path.insert(0, os.path.join(ROOT, "tests", "python"))
from conftest import ecb_snapshot  # noqa: E402

INK, MUTED, ACCENT, SECOND = "#1f2933", "#7b8794", "#2f6fdb", "#e07a1f"


def style(ax):
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    ax.spines["left"].set_color(MUTED)
    ax.spines["bottom"].set_color(MUTED)
    ax.tick_params(colors=INK, labelsize=9)
    ax.grid(axis="y", color="#e4e7eb", linewidth=0.8)
    ax.set_axisbelow(True)


def curve_figure():
    path, trade = ecb_snapshot()
    with open(path) as f:
        par = [(r["tenor"], float(r["par_yield_pct"])) for r in csv.DictReader(f)]
    with open(os.path.join(RES, "risk_report.csv.curve.csv")) as f:
        nodes = [(float(r["t"]), 100 * float(r["zero_rate"])) for r in csv.DictReader(f)]
    fig, ax = plt.subplots(figsize=(7, 3.6), dpi=150)
    style(ax)
    ax.plot([t for t, _ in nodes], [p for _, p in par], "o", color=SECOND, ms=4,
            label="ECB AAA par yield (input)")
    ax.plot([t for t, _ in nodes], [z for _, z in nodes], "-", color=ACCENT, lw=2,
            label="Bootstrapped zero rate (cont. comp.)")
    ax.set_xlabel("Maturity (years)", color=INK)
    ax.set_ylabel("Rate (%)", color=INK)
    ax.set_title(f"Euro-area AAA curve, {trade}", color=INK, fontsize=11, loc="left")
    ax.legend(frameon=False, fontsize=9)
    fig.tight_layout()
    fig.savefig(os.path.join(RES, "curve.png"))


def speedup_figure():
    with open(os.path.join(RES, "benchmark.json")) as f:
        bench = json.load(f)
    medians = {}
    for b in bench["benchmarks"]:
        if b.get("aggregate_name") != "median" or "/" not in b["run_name"]:
            continue
        name, arg = b["run_name"].split("/")[0], b["run_name"].split("/")[1]
        medians[(name, int(arg) if arg.isdigit() else arg)] = b["real_time"]
    rows = []
    for name in ("BM_Revalue", "BM_RiskReport"):
        base = medians[(name, 1)]
        for th in (1, 2, 4, 8):
            rows.append([name, th, medians[(name, th)], base / medians[(name, th)]])
    with open(os.path.join(RES, "speedup.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["benchmark", "threads", "median_ms", "speedup_vs_1_thread"])
        for r in rows:
            w.writerow([r[0], r[1], f"{r[2]:.3f}", f"{r[3]:.2f}"])
    fig, ax = plt.subplots(figsize=(7, 3.6), dpi=150)
    style(ax)
    for name, color, label in (("BM_Revalue", ACCENT, "PV of 10,000 swaps"),
                               ("BM_RiskReport", SECOND, "PV + DV01 + key-rate DV01")):
        pts = [(r[1], r[3]) for r in rows if r[0] == name]
        ax.plot([p[0] for p in pts], [p[1] for p in pts], "o-", color=color, lw=2, ms=5, label=label)
    ax.plot([1, 8], [1, 8], "--", color=MUTED, lw=1, label="Ideal")
    ax.set_xscale("log", base=2)
    ax.set_xticks([1, 2, 4, 8], labels=["1", "2", "4", "8"])
    ax.set_xlabel("Threads", color=INK)
    ax.set_ylabel("Speed-up vs 1 thread", color=INK)
    cpus = bench["context"].get("num_cpus")
    ax.set_title(f"Multithreaded revaluation ({cpus} CPUs)", color=INK, fontsize=11, loc="left")
    ax.legend(frameon=False, fontsize=9)
    fig.tight_layout()
    fig.savefig(os.path.join(RES, "speedup.png"))


if __name__ == "__main__":
    curve_figure()
    speedup_figure()
    print("figures written to results/")
