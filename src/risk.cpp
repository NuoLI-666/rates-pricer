#include "rp/risk.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <thread>

namespace rp {

void parallelFor(std::size_t n, unsigned threads,
                 const std::function<void(std::size_t, std::size_t)>& fn) {
    threads = std::max(
        1u, std::min<unsigned>(threads, static_cast<unsigned>(std::max<std::size_t>(n, 1))));
    if (threads == 1) {
        fn(0, n);
        return;
    }
    std::vector<std::thread> pool;
    pool.reserve(threads);
    const std::size_t chunk = (n + threads - 1) / threads;
    for (unsigned t = 0; t < threads; ++t) {
        const std::size_t begin = t * chunk;
        const std::size_t end = std::min(n, begin + chunk);
        if (begin >= end) break;
        pool.emplace_back(fn, begin, end);
    }
    for (auto& th : pool) th.join();
}

std::vector<double> revalue(const std::vector<Trade>& trades, const DiscountCurve& curve,
                            unsigned threads) {
    std::vector<double> pv(trades.size());
    parallelFor(trades.size(), threads, [&](std::size_t b, std::size_t e) {
        for (std::size_t i = b; i < e; ++i) pv[i] = trades[i].pv(curve);
    });
    return pv;
}

std::vector<std::vector<double>> revalue(const std::vector<Trade>& trades,
                                         const std::vector<DiscountCurve>& curves,
                                         unsigned threads) {
    std::vector<std::vector<double>> pv(curves.size(), std::vector<double>(trades.size()));
    // Each thread owns a slice of trades and prices it on every curve (no shared writes).
    parallelFor(trades.size(), threads, [&](std::size_t b, std::size_t e) {
        for (std::size_t c = 0; c < curves.size(); ++c)
            for (std::size_t i = b; i < e; ++i) pv[c][i] = trades[i].pv(curves[c]);
    });
    return pv;
}

RiskReport computeRisk(const std::vector<Trade>& trades, const Date& tradeDate,
                       const std::vector<MarketQuote>& quotes, const Conventions& conv,
                       unsigned threads, double bumpBp) {
    const double bump = bumpBp * 1e-4;
    std::vector<DiscountCurve> curves;
    curves.reserve(quotes.size() + 2);
    curves.push_back(bootstrap(tradeDate, quotes, conv));
    auto shifted = quotes;
    for (auto& q : shifted) q.rate += bump;
    curves.push_back(bootstrap(tradeDate, shifted, conv));
    for (std::size_t j = 0; j < quotes.size(); ++j) {
        auto one = quotes;
        one[j].rate += bump;
        curves.push_back(bootstrap(tradeDate, one, conv));
    }

    const auto pv = revalue(trades, curves, threads);

    RiskReport r;
    for (const auto& q : quotes) r.bucketLabels.push_back(q.label);
    r.pv = pv[0];
    r.dv01.resize(trades.size());
    r.keyRate.assign(trades.size(), std::vector<double>(quotes.size()));
    r.totalKeyRate.assign(quotes.size(), 0.0);
    for (std::size_t i = 0; i < trades.size(); ++i) {
        r.dv01[i] = pv[1][i] - pv[0][i];
        r.totalPv += r.pv[i];
        r.totalDv01 += r.dv01[i];
        for (std::size_t j = 0; j < quotes.size(); ++j) {
            r.keyRate[i][j] = pv[j + 2][i] - pv[0][i];
            r.totalKeyRate[j] += r.keyRate[i][j];
        }
    }
    return r;
}

void writeRiskCsv(const RiskReport& report, const std::vector<Trade>& trades,
                  const std::string& path) {
    std::ofstream out(path);
    if (!out) throw std::runtime_error("cannot write " + path);
    out << std::fixed << std::setprecision(2);
    out << "id,type,pv,dv01";
    for (const auto& b : report.bucketLabels) out << ",kr_" << b;
    out << '\n';
    for (std::size_t i = 0; i < trades.size(); ++i) {
        out << trades[i].id << ',' << trades[i].type() << ',' << report.pv[i] << ','
            << report.dv01[i];
        for (double k : report.keyRate[i]) out << ',' << k;
        out << '\n';
    }
    out << "TOTAL,," << report.totalPv << ',' << report.totalDv01;
    for (double k : report.totalKeyRate) out << ',' << k;
    out << '\n';
}

}  // namespace rp
