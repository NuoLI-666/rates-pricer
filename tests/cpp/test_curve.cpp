#include <gtest/gtest.h>

#include <cmath>

#include "rp/bootstrap.hpp"
#include "rp/instruments.hpp"
#include "rp/solver.hpp"

using namespace rp;

namespace {

std::vector<MarketQuote> syntheticQuotes() {
    using T = MarketQuote::Type;
    return {{T::Deposit, 3, 0.0195, "3M"}, {T::Deposit, 6, 0.0201, "6M"},
            {T::Deposit, 9, 0.0204, "9M"}, {T::Swap, 12, 0.0207, "1Y"},
            {T::Swap, 24, 0.0213, "2Y"},   {T::Swap, 36, 0.0222, "3Y"},
            {T::Swap, 60, 0.0241, "5Y"},   {T::Swap, 84, 0.0259, "7Y"},
            {T::Swap, 120, 0.0281, "10Y"}, {T::Swap, 180, 0.0305, "15Y"},
            {T::Swap, 240, 0.0316, "20Y"}, {T::Swap, 360, 0.0322, "30Y"}};
}

}  // namespace

TEST(Solver, NewtonFindsSquareRoot) {
    const auto r = newtonWithBrentFallback([](double x) { return x * x - 2.0; }, 1.0, 0.0, 3.0);
    EXPECT_NEAR(r.x, std::sqrt(2.0), 1e-13);
    EXPECT_FALSE(r.usedBrent);
}

TEST(Solver, FallsBackToBrentWhenNewtonDiverges) {
    // atan has a tiny slope far from 0: Newton from 20 jumps out of the bracket.
    const auto r =
        newtonWithBrentFallback([](double x) { return std::atan(x); }, 20.0, -25.0, 25.0);
    EXPECT_TRUE(r.usedBrent);
    EXPECT_NEAR(r.x, 0.0, 1e-12);
}

TEST(Solver, BrentRequiresBracket) {
    EXPECT_THROW(brent([](double x) { return x * x + 1.0; }, -1.0, 1.0), std::runtime_error);
}

TEST(Curve, LogLinearInterpolationOnDiscountFactors) {
    const DiscountCurve c(Date(2026, 1, 1), {1.0, 2.0}, {0.98, 0.95});
    EXPECT_DOUBLE_EQ(c.discount(0.0), 1.0);
    EXPECT_NEAR(c.discount(1.0), 0.98, 1e-15);
    EXPECT_NEAR(c.discount(1.5), std::sqrt(0.98 * 0.95), 1e-15);
    // Flat forward extrapolation past the last node.
    EXPECT_NEAR(c.discount(3.0), 0.95 * 0.95 / 0.98, 1e-15);
    EXPECT_NEAR(c.zeroRate(2.0), -std::log(0.95) / 2.0, 1e-15);
}

TEST(Curve, RejectsBadNodes) {
    DiscountCurve c(Date(2026, 1, 1));
    c.addNode(1.0, 0.99);
    EXPECT_THROW(c.addNode(0.5, 0.995), std::invalid_argument);
    EXPECT_THROW(c.addNode(2.0, -0.1), std::invalid_argument);
}

TEST(Bootstrap, RepricesEveryInputInstrument) {
    const Date trade(2026, 12, 9);
    const auto quotes = syntheticQuotes();
    BootstrapStats stats;
    const DiscountCurve curve = bootstrap(trade, quotes, Conventions{}, &stats);
    ASSERT_EQ(curve.size(), quotes.size());
    const auto implied = impliedQuotes(trade, quotes, curve);
    for (std::size_t i = 0; i < quotes.size(); ++i)
        EXPECT_LT(std::abs(implied[i] - quotes[i].rate), 1e-10) << quotes[i].label;
    EXPECT_LT(stats.maxRepricingError, 1e-10);
    // Input instruments have zero PV on the fitted curve.
    for (const auto& q : quotes) {
        if (q.type != MarketQuote::Type::Swap) continue;
        const auto s = VanillaSwap::fromTenor(trade, q.tenorMonths, q.rate, 1e6, SwapSide::Payer,
                                              Conventions{});
        EXPECT_LT(std::abs(s.pv(curve)), 1e-4) << q.label;
    }
}

TEST(Bootstrap, DiscountFactorsDecreaseForPositiveRates) {
    const DiscountCurve curve = bootstrap(Date(2026, 12, 9), syntheticQuotes());
    double prev = 1.0;
    for (std::size_t i = 0; i < curve.size(); ++i) {
        EXPECT_LT(curve.nodeDiscount(i), prev);
        prev = curve.nodeDiscount(i);
    }
}

TEST(Bootstrap, ParsesTenors) {
    EXPECT_EQ(parseTenorMonths("3M"), 3);
    EXPECT_EQ(parseTenorMonths("10Y"), 120);
    EXPECT_EQ(parseTenorMonths("1y"), 12);
    EXPECT_THROW(parseTenorMonths("5W"), std::invalid_argument);
}

TEST(Swap, SingleCurveFloatLegEqualsDiscountDifference) {
    const Date trade(2026, 12, 9);
    const DiscountCurve curve = bootstrap(trade, syntheticQuotes());
    const auto s = VanillaSwap::fromTenor(trade, 84, 0.03, 1.0, SwapSide::Payer, Conventions{});
    const double expected = curve.discount(s.start()) - curve.discount(s.maturity());
    EXPECT_NEAR(s.floatLegPV(curve), expected, 1e-14);
    EXPECT_NEAR(s.pv(curve), s.notional() * (s.parRate(curve) - 0.03) * s.annuity(curve), 1e-14);
}

TEST(Deposit, PvIsZeroAtImpliedRate) {
    const Date trade(2026, 12, 9);
    const DiscountCurve curve = bootstrap(trade, syntheticQuotes());
    const auto probe = Deposit::fromTenor(trade, 4, 0.0, Conventions{});
    const auto d = Deposit::fromTenor(trade, 4, probe.impliedRate(curve), Conventions{}, 1e6);
    EXPECT_NEAR(d.pv(curve), 0.0, 1e-8);
}
