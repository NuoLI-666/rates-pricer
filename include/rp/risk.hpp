#pragma once

#include <functional>
#include <string>
#include <vector>

#include "rp/bootstrap.hpp"
#include "rp/portfolio.hpp"

namespace rp {

// Runs fn(begin, end) over [0, n) split into `threads` contiguous chunks on std::threads.
void parallelFor(std::size_t n, unsigned threads,
                 const std::function<void(std::size_t, std::size_t)>& fn);

// PV of every trade against one curve, using `threads` worker threads.
std::vector<double> revalue(const std::vector<Trade>& trades, const DiscountCurve& curve,
                            unsigned threads = 1);

// PV of every trade against several curves; result[c][i] = PV of trade i on curve c.
std::vector<std::vector<double>> revalue(const std::vector<Trade>& trades,
                                         const std::vector<DiscountCurve>& curves,
                                         unsigned threads = 1);

struct RiskReport {
    std::vector<std::string> bucketLabels;     // one per input quote
    std::vector<double> pv;                    // per trade
    std::vector<double> dv01;                  // per trade, PV change for +1bp on all quotes
    std::vector<std::vector<double>> keyRate;  // [trade][bucket], PV change for +1bp on one quote
    double totalPv = 0.0;
    double totalDv01 = 0.0;
    std::vector<double> totalKeyRate;
};

// Bump-and-reprice risk: rebuilds the curve with every quote shifted by `bumpBp`
// (parallel DV01) and with one quote shifted at a time (key-rate DV01).
RiskReport computeRisk(const std::vector<Trade>& trades, const Date& tradeDate,
                       const std::vector<MarketQuote>& quotes,
                       const Conventions& conv = Conventions{}, unsigned threads = 1,
                       double bumpBp = 1.0);

void writeRiskCsv(const RiskReport& report, const std::vector<Trade>& trades,
                  const std::string& path);

}  // namespace rp
