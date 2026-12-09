#!/usr/bin/env bash
# Rebuilds everything and regenerates every file in results/.
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure | sed "s|$PWD/||" | tee results/ctest.txt
python3 -m pytest -q tests/python | tee results/pytest.txt
./build/make_portfolio 10000 20261209 data/portfolio_10k.csv
./build/make_portfolio 50 7 data/portfolio_sample.csv 0.2
./scripts/risk_report.sh | tee results/risk_report.txt
python3 scripts/compare_quantlib.py
./build/rp_bench --benchmark_repetitions=5 --benchmark_report_aggregates_only=true \
  --benchmark_out=results/benchmark.json --benchmark_out_format=json | tee results/benchmark.txt
python3 scripts/make_figures.py
