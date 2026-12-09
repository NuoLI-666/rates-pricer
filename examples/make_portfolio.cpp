// Generates a reproducible synthetic portfolio CSV.
// Usage: make_portfolio <n_trades> <seed> <out.csv> [option_share]
// Uses its own splitmix64 generator so the file is identical on every platform.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>

namespace {

struct SplitMix64 {
    std::uint64_t state;
    std::uint64_t next() {
        std::uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    double uniform() { return (next() >> 11) * (1.0 / 9007199254740992.0); }  // [0, 1)
    int integer(int lo, int hi) { return lo + static_cast<int>(uniform() * (hi - lo + 1)); }
};

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "usage: make_portfolio <n_trades> <seed> <out.csv> [option_share]\n";
        return 1;
    }
    const int n = std::atoi(argv[1]);
    SplitMix64 rng{static_cast<std::uint64_t>(std::strtoull(argv[2], nullptr, 10))};
    const double optionShare = argc > 4 ? std::atof(argv[4]) : 0.0;

    std::ofstream out(argv[3]);
    out << "id,type,tenor,notional,rate,side,vol\n";
    char buf[160];
    for (int i = 0; i < n; ++i) {
        const int years = rng.integer(1, 30);
        const double notional = 1e6 * rng.integer(1, 100);
        const bool option = rng.uniform() < optionShare;
        if (!option) {
            const double rate = 0.015 + 0.025 * rng.uniform();  // fixed rate in [1.5%, 4.0%)
            const char* side = rng.uniform() < 0.5 ? "PAYER" : "RECEIVER";
            std::snprintf(buf, sizeof buf, "T%05d,SWAP,%dY,%.0f,%.6f,%s,\n", i, years, notional,
                          rate, side);
        } else {
            const char* type = rng.uniform() < 0.5 ? "CAP" : "FLOOR";
            const double strike = 0.01 + 0.03 * rng.uniform();
            const double vol = 0.15 + 0.25 * rng.uniform();
            const char* side = rng.uniform() < 0.5 ? "LONG" : "SHORT";
            std::snprintf(buf, sizeof buf, "T%05d,%s,%dY,%.0f,%.6f,%s,%.4f\n", i, type,
                          years < 2 ? 2 : years, notional, strike, side, vol);
        }
        out << buf;
    }
    std::cout << "wrote " << n << " trades to " << argv[3] << '\n';
    return 0;
}
