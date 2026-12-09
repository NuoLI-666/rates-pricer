#include <gtest/gtest.h>

#include <cmath>

#include "rp/bootstrap.hpp"
#include "rp/options.hpp"

using namespace rp;

namespace {

struct Case {
    double S, K, T, r, q, vol;
};

const Case kCases[] = {{100, 100, 1.0, 0.03, 0.00, 0.20},
                       {100, 80, 0.5, 0.02, 0.01, 0.35},
                       {100, 130, 2.0, 0.04, 0.02, 0.25},
                       {50, 55, 0.25, -0.005, 0.0, 0.40},
                       {200, 190, 5.0, 0.025, 0.03, 0.15}};

}  // namespace

TEST(BlackScholes, ReferenceValue) {
    // Hull, Options Futures and Other Derivatives: S=42, K=40, r=10%, sigma=20%, T=0.5.
    EXPECT_NEAR(blackScholes(OptionType::Call, 42, 40, 0.5, 0.10, 0.0, 0.20).price, 4.759422, 1e-6);
    EXPECT_NEAR(blackScholes(OptionType::Put, 42, 40, 0.5, 0.10, 0.0, 0.20).price, 0.808600, 1e-6);
}

TEST(BlackScholes, PutCallParity) {
    for (const auto& c : kCases) {
        const double call = blackScholes(OptionType::Call, c.S, c.K, c.T, c.r, c.q, c.vol).price;
        const double put = blackScholes(OptionType::Put, c.S, c.K, c.T, c.r, c.q, c.vol).price;
        const double rhs = c.S * std::exp(-c.q * c.T) - c.K * std::exp(-c.r * c.T);
        EXPECT_NEAR(call - put, rhs, 1e-12);
    }
}

TEST(BlackScholes, GreeksMatchFiniteDifferences) {
    for (const OptionType type : {OptionType::Call, OptionType::Put}) {
        for (const auto& c : kCases) {
            auto price = [&](double S, double T, double r, double vol) {
                return blackScholes(type, S, c.K, T, r, c.q, vol).price;
            };
            const Greeks g = blackScholes(type, c.S, c.K, c.T, c.r, c.q, c.vol);
            const double hS = 1e-3 * c.S, hV = 1e-5, hR = 1e-5, hT = 1e-5;
            const double fdDelta =
                (price(c.S + hS, c.T, c.r, c.vol) - price(c.S - hS, c.T, c.r, c.vol)) / (2 * hS);
            const double fdGamma = (price(c.S + hS, c.T, c.r, c.vol) - 2 * g.price +
                                    price(c.S - hS, c.T, c.r, c.vol)) /
                                   (hS * hS);
            const double fdVega =
                (price(c.S, c.T, c.r, c.vol + hV) - price(c.S, c.T, c.r, c.vol - hV)) / (2 * hV);
            const double fdRho =
                (price(c.S, c.T, c.r + hR, c.vol) - price(c.S, c.T, c.r - hR, c.vol)) / (2 * hR);
            const double fdTheta =
                -(price(c.S, c.T + hT, c.r, c.vol) - price(c.S, c.T - hT, c.r, c.vol)) / (2 * hT);
            EXPECT_NEAR(g.delta, fdDelta, 1e-6);
            EXPECT_NEAR(g.gamma, fdGamma, 1e-5);
            EXPECT_NEAR(g.vega, fdVega, 1e-5);
            EXPECT_NEAR(g.rho, fdRho, 1e-5);
            EXPECT_NEAR(g.theta, fdTheta, 1e-5);
        }
    }
}

TEST(Black76, CallPutParityOnForward) {
    const double F = 0.025, K = 0.03, vol = 0.3, T = 2.0, df = 0.95;
    const double call = black76(OptionType::Call, F, K, vol, T, df);
    const double put = black76(OptionType::Put, F, K, vol, T, df);
    EXPECT_NEAR(call - put, df * (F - K), 1e-15);
    EXPECT_DOUBLE_EQ(black76(OptionType::Call, F, 0.02, vol, 0.0, df), df * 0.005);
}

TEST(CapFloor, CapMinusFloorEqualsSwapletsAndCapletsArePositive) {
    const Date trade(2026, 12, 9);
    using T = MarketQuote::Type;
    const std::vector<MarketQuote> quotes = {{T::Deposit, 6, 0.020, "6M"},
                                             {T::Swap, 24, 0.022, "2Y"},
                                             {T::Swap, 60, 0.025, "5Y"},
                                             {T::Swap, 120, 0.028, "10Y"}};
    const DiscountCurve curve = bootstrap(trade, quotes);
    const Conventions conv;
    const double K = 0.025, N = 1e7;
    const auto cap = CapFloor::fromTenor(OptionType::Call, trade, 60, K, N, 0.30, conv);
    const auto floor = CapFloor::fromTenor(OptionType::Put, trade, 60, K, N, 0.30, conv);
    EXPECT_EQ(cap.numberOfCaplets(), 9u);
    for (double v : cap.capletPVs(curve)) EXPECT_GT(v, 0.0);

    // Cap - floor = forward-starting payer swap on the floating schedule (excluding period 1).
    const Date start = conv.spotDate(trade);
    double swaplets = 0.0;
    std::vector<Date> d;
    for (int k = 0; k <= 10; ++k)
        d.push_back(conv.calendar.adjust(start.addMonths(6 * k), conv.bdc));
    for (int k = 1; k < 10; ++k) {
        const double tau = yearFraction(DayCount::Act360, d[k], d[k + 1]);
        swaplets += N * tau * (curve.forwardRate(d[k], d[k + 1], DayCount::Act360) - K) *
                    curve.discount(d[k + 1]);
    }
    EXPECT_NEAR(cap.pv(curve) - floor.pv(curve), swaplets, 1e-6);
}

TEST(CapFloor, ValueIncreasesWithVolatility) {
    const Date trade(2026, 12, 9);
    const DiscountCurve curve(trade, {1.0, 5.0}, {0.98, 0.88});
    const Conventions conv;
    const double low =
        CapFloor::fromTenor(OptionType::Call, trade, 36, 0.03, 1e6, 0.1, conv).pv(curve);
    const double high =
        CapFloor::fromTenor(OptionType::Call, trade, 36, 0.03, 1e6, 0.4, conv).pv(curve);
    EXPECT_GT(high, low);
}
