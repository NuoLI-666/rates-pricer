#!/usr/bin/env bash
# Prices data/portfolio_sample.csv on the ECB snapshot and writes results/risk_report.csv.
set -euo pipefail
cd "$(dirname "$0")/.."
snapshot=$(ls data/ecb_aaa_par_yields_*.csv | sort | tail -1)
date=$(basename "$snapshot" .csv | sed 's/ecb_aaa_par_yields_//')
./build/risk_report "$snapshot" "$date" data/portfolio_sample.csv results/risk_report.csv 1
