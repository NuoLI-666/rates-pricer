// Builds the curve from an ECB par-yield snapshot, prices a portfolio and writes a CSV
// risk report (PV, parallel DV01, key-rate DV01 per input quote).
// Usage: risk_report <quotes.csv> <trade_date> <portfolio.csv> <report.csv> [threads]
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>

#include "rp/risk.hpp"

int main(int argc, char** argv) {
    if (argc < 5) {
        std::cerr << "usage: risk_report <quotes.csv> <trade_date> <portfolio.csv> <report.csv> "
                     "[threads]\n";
        return 1;
    }
    using namespace rp;
    const auto quotes = loadParYieldCsv(argv[1]);
    const Date trade = Date::parse(argv[2]);
    const unsigned threads = argc > 5 ? static_cast<unsigned>(std::atoi(argv[5])) : 1u;

    BootstrapStats stats;
    const DiscountCurve curve = bootstrap(trade, quotes, Conventions{}, &stats);
    const auto book = loadPortfolioCsv(argv[3], trade);

    const auto t0 = std::chrono::steady_clock::now();
    const RiskReport report = computeRisk(book, trade, quotes, Conventions{}, threads);
    const auto t1 = std::chrono::steady_clock::now();
    writeRiskCsv(report, book, argv[4]);

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "trade date        " << trade.iso() << " (spot "
              << Conventions{}.spotDate(trade).iso() << ")\n";
    std::cout << "quotes            " << quotes.size() << " (max repricing error "
              << std::scientific << std::setprecision(2) << stats.maxRepricingError << std::fixed
              << ", Newton " << stats.newtonSolves << ", Brent " << stats.brentFallbacks << ")\n";
    std::cout << "trades            " << book.size() << '\n';
    std::cout << "total PV (EUR)    " << report.totalPv << '\n';
    std::cout << "parallel DV01     " << report.totalDv01 << '\n';
    std::cout << "key-rate DV01:\n";
    for (std::size_t j = 0; j < report.bucketLabels.size(); ++j)
        std::cout << "  " << std::setw(4) << report.bucketLabels[j] << "  "
                  << report.totalKeyRate[j] << '\n';
    std::cout << "risk run          " << std::chrono::duration<double, std::milli>(t1 - t0).count()
              << " ms on " << threads << " thread(s), " << quotes.size() + 2 << " curves\n";
    std::cout << "report            " << argv[4] << '\n';

    // Curve nodes for plotting.
    std::ofstream nodes(std::string(argv[4]) + ".curve.csv");
    nodes << "t,discount,zero_rate\n" << std::setprecision(12);
    for (std::size_t i = 0; i < curve.size(); ++i)
        nodes << curve.nodeTime(i) << ',' << curve.nodeDiscount(i) << ','
              << curve.zeroRate(curve.nodeTime(i)) << '\n';
    return 0;
}
