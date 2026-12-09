#pragma once

#include <string>
#include <vector>

#include "rp/conventions.hpp"
#include "rp/curve.hpp"

namespace rp {

struct MarketQuote {
    enum class Type { Deposit, Swap };
    Type type;
    int tenorMonths;
    double rate;  // decimal, e.g. 0.0235
    std::string label;
};

// Parses "3M", "18M", "1Y", "10Y" into months.
int parseTenorMonths(const std::string& tenor);

// Reads quotes from a CSV with header `tenor,par_yield_pct[,...]` (ECB export format
// produced by scripts/fetch_ecb.py). Tenors below one year become deposits,
// one year and above become par swaps.
std::vector<MarketQuote> loadParYieldCsv(const std::string& path);

struct BootstrapStats {
    int newtonSolves = 0;
    int brentFallbacks = 0;
    int totalIterations = 0;
    double maxRepricingError = 0.0;  // max |implied quote - market quote| after the fit
};

// Sequential bootstrap: one pillar per instrument at its maturity date; each pillar's
// discount factor is solved (Newton, Brent fallback) so that the instrument reprices
// to its market quote given the pillars already fitted.
DiscountCurve bootstrap(const Date& tradeDate, const std::vector<MarketQuote>& quotes,
                        const Conventions& conv = Conventions{}, BootstrapStats* stats = nullptr);

// Market quote implied by `curve` for each input instrument (same order as `quotes`).
std::vector<double> impliedQuotes(const Date& tradeDate, const std::vector<MarketQuote>& quotes,
                                  const DiscountCurve& curve,
                                  const Conventions& conv = Conventions{});

}  // namespace rp
