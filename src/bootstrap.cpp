#include "rp/bootstrap.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <variant>

#include "rp/instruments.hpp"
#include "rp/solver.hpp"

namespace rp {

int parseTenorMonths(const std::string& tenor) {
    if (tenor.size() < 2) throw std::invalid_argument("bad tenor: " + tenor);
    const int n = std::stoi(tenor.substr(0, tenor.size() - 1));
    const char unit = static_cast<char>(std::toupper(static_cast<unsigned char>(tenor.back())));
    if (unit == 'M') return n;
    if (unit == 'Y') return 12 * n;
    throw std::invalid_argument("bad tenor: " + tenor);
}

std::vector<MarketQuote> loadParYieldCsv(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open " + path);
    std::string line;
    std::getline(in, line);  // header
    std::vector<MarketQuote> out;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::stringstream ss(line);
        std::string tenor, value;
        std::getline(ss, tenor, ',');
        std::getline(ss, value, ',');
        const int months = parseTenorMonths(tenor);
        const auto type = months < 12 ? MarketQuote::Type::Deposit : MarketQuote::Type::Swap;
        out.push_back({type, months, std::stod(value) / 100.0, tenor});
    }
    return out;
}

namespace {

using Helper = std::variant<Deposit, VanillaSwap>;

Helper makeHelper(const Date& tradeDate, const MarketQuote& q, const Conventions& conv) {
    if (q.type == MarketQuote::Type::Deposit)
        return Deposit::fromTenor(tradeDate, q.tenorMonths, q.rate, conv);
    return VanillaSwap::fromTenor(tradeDate, q.tenorMonths, q.rate, 1.0, SwapSide::Payer, conv);
}

Date maturityOf(const Helper& h) {
    return std::visit([](const auto& x) { return x.maturity(); }, h);
}

double impliedQuote(const Helper& h, const DiscountCurve& curve) {
    if (const auto* d = std::get_if<Deposit>(&h)) return d->impliedRate(curve);
    return std::get<VanillaSwap>(h).parRate(curve);
}

}  // namespace

DiscountCurve bootstrap(const Date& tradeDate, const std::vector<MarketQuote>& quotes,
                        const Conventions& conv, BootstrapStats* stats) {
    std::vector<Helper> helpers;
    helpers.reserve(quotes.size());
    for (const auto& q : quotes) helpers.push_back(makeHelper(tradeDate, q, conv));

    std::vector<std::size_t> order(quotes.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return maturityOf(helpers[a]) < maturityOf(helpers[b]);
    });

    DiscountCurve curve(tradeDate, conv.curveDayCount);
    BootstrapStats local;
    double previousRate = quotes.empty() ? 0.0 : quotes[order[0]].rate;
    for (std::size_t k = 0; k < order.size(); ++k) {
        const Helper& h = helpers[order[k]];
        const double target = quotes[order[k]].rate;
        const double t = curve.time(maturityOf(h));
        if (curve.size() > 0 && !(t > curve.nodeTime(curve.size() - 1)))
            throw std::invalid_argument("bootstrap: two instruments share a maturity");

        // Initial guess: extend the previous pillar at the quoted rate.
        const double tPrev = curve.size() ? curve.nodeTime(curve.size() - 1) : 0.0;
        const double dfPrev = curve.size() ? curve.nodeDiscount(curve.size() - 1) : 1.0;
        const double guess = dfPrev * std::exp(-0.5 * (target + previousRate) * (t - tPrev));
        curve.addNode(t, guess);
        const std::size_t idx = curve.size() - 1;

        auto objective = [&](double df) {
            curve.setNodeDiscount(idx, df);
            return impliedQuote(h, curve) - target;
        };
        const SolverResult r = newtonWithBrentFallback(objective, guess, 1e-6, 2.0, 1e-15);
        curve.setNodeDiscount(idx, r.x);
        local.newtonSolves += r.usedBrent ? 0 : 1;
        local.brentFallbacks += r.usedBrent ? 1 : 0;
        local.totalIterations += r.iterations;
        previousRate = target;
    }
    for (std::size_t i = 0; i < helpers.size(); ++i)
        local.maxRepricingError = std::max(
            local.maxRepricingError, std::abs(impliedQuote(helpers[i], curve) - quotes[i].rate));
    if (stats) *stats = local;
    return curve;
}

std::vector<double> impliedQuotes(const Date& tradeDate, const std::vector<MarketQuote>& quotes,
                                  const DiscountCurve& curve, const Conventions& conv) {
    std::vector<double> out;
    out.reserve(quotes.size());
    for (const auto& q : quotes) out.push_back(impliedQuote(makeHelper(tradeDate, q, conv), curve));
    return out;
}

}  // namespace rp
