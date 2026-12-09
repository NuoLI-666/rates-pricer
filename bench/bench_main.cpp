// Google Benchmark suite:
//   BM_Bootstrap            - curve bootstrap from the ECB snapshot
//   BM_Revalue/threads      - PV of the 10,000-swap portfolio on one curve
//   BM_RiskReport/threads   - PV + parallel DV01 + key-rate DV01 (bump-and-reprice)
// Inputs: data/ecb_aaa_par_yields_<date>.csv and data/portfolio_10k.csv.
#include <benchmark/benchmark.h>

#include <filesystem>
#include <string>

#include "rp/risk.hpp"

namespace {

using namespace rp;

struct Market {
    Date trade;
    std::vector<MarketQuote> quotes;
    std::vector<Trade> book;
};

const Market& market() {
    static const Market m = [] {
        Market x;
        std::string snapshot;
        for (const auto& e : std::filesystem::directory_iterator(RP_DATA_DIR)) {
            const std::string name = e.path().filename().string();
            if (name.rfind("ecb_aaa_par_yields_", 0) == 0 && e.path().string() > snapshot)
                snapshot = e.path().string();
        }
        const std::string stem = std::filesystem::path(snapshot).stem().string();
        x.trade = Date::parse(stem.substr(stem.size() - 10));
        x.quotes = loadParYieldCsv(snapshot);
        x.book = loadPortfolioCsv(std::string(RP_DATA_DIR) + "/portfolio_10k.csv", x.trade);
        return x;
    }();
    return m;
}

void BM_Bootstrap(benchmark::State& state) {
    const Market& m = market();
    for (auto _ : state) benchmark::DoNotOptimize(bootstrap(m.trade, m.quotes));
    state.counters["quotes"] = static_cast<double>(m.quotes.size());
}
BENCHMARK(BM_Bootstrap)->Unit(benchmark::kMicrosecond);

void BM_Revalue(benchmark::State& state) {
    const Market& m = market();
    const DiscountCurve curve = bootstrap(m.trade, m.quotes);
    const unsigned threads = static_cast<unsigned>(state.range(0));
    for (auto _ : state) benchmark::DoNotOptimize(revalue(m.book, curve, threads));
    state.counters["trades"] = static_cast<double>(m.book.size());
    state.counters["trades_per_s"] = benchmark::Counter(
        static_cast<double>(m.book.size()), benchmark::Counter::kIsIterationInvariantRate);
}
BENCHMARK(BM_Revalue)->Arg(1)->Arg(2)->Arg(4)->Arg(8)->Unit(benchmark::kMillisecond)->UseRealTime();

void BM_RiskReport(benchmark::State& state) {
    const Market& m = market();
    const unsigned threads = static_cast<unsigned>(state.range(0));
    for (auto _ : state)
        benchmark::DoNotOptimize(computeRisk(m.book, m.trade, m.quotes, Conventions{}, threads));
    state.counters["curves"] = static_cast<double>(m.quotes.size() + 2);
}
BENCHMARK(BM_RiskReport)
    ->Arg(1)
    ->Arg(2)
    ->Arg(4)
    ->Arg(8)
    ->Unit(benchmark::kMillisecond)
    ->UseRealTime();

}  // namespace

BENCHMARK_MAIN();
