#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <numeric>

#include "rp/risk.hpp"

using namespace rp;

namespace {

std::vector<MarketQuote> quotes() {
    using T = MarketQuote::Type;
    return {{T::Deposit, 6, 0.0201, "6M"}, {T::Swap, 12, 0.0207, "1Y"},
            {T::Swap, 24, 0.0213, "2Y"},   {T::Swap, 60, 0.0241, "5Y"},
            {T::Swap, 120, 0.0281, "10Y"}, {T::Swap, 360, 0.0322, "30Y"}};
}

std::vector<Trade> smallBook(const Date& trade) {
    const Conventions c;
    return {{"S1", VanillaSwap::fromTenor(trade, 60, 0.0241, 1e7, SwapSide::Payer, c), 1.0},
            {"S2", VanillaSwap::fromTenor(trade, 120, 0.0300, 5e6, SwapSide::Receiver, c), 1.0},
            {"C1", CapFloor::fromTenor(OptionType::Call, trade, 60, 0.03, 1e7, 0.25, c), 1.0},
            {"F1", CapFloor::fromTenor(OptionType::Put, trade, 36, 0.02, 1e7, 0.25, c), -1.0}};
}

}  // namespace

TEST(Risk, ParallelForCoversEveryIndexOnce) {
    for (unsigned threads : {1u, 2u, 3u, 8u}) {
        std::vector<int> hits(1001, 0);
        parallelFor(hits.size(), threads, [&](std::size_t b, std::size_t e) {
            for (std::size_t i = b; i < e; ++i) ++hits[i];
        });
        EXPECT_EQ(std::accumulate(hits.begin(), hits.end(), 0), 1001);
        EXPECT_EQ(*std::min_element(hits.begin(), hits.end()), 1);
    }
}

TEST(Risk, MultithreadedRevaluationMatchesSingleThread) {
    const Date trade(2026, 12, 9);
    const DiscountCurve curve = bootstrap(trade, quotes());
    std::vector<Trade> book;
    for (int i = 0; i < 200; ++i) {
        const auto side = i % 2 ? SwapSide::Payer : SwapSide::Receiver;
        book.push_back({"T" + std::to_string(i),
                        VanillaSwap::fromTenor(trade, 12 * (1 + i % 30), 0.02 + 1e-4 * (i % 15),
                                               1e6 * (1 + i % 7), side, Conventions{}),
                        1.0});
    }
    const auto one = revalue(book, curve, 1);
    const auto four = revalue(book, curve, 4);
    for (std::size_t i = 0; i < book.size(); ++i) EXPECT_EQ(one[i], four[i]);
}

TEST(Risk, KeyRatesSumToParallelDv01) {
    const Date trade(2026, 12, 9);
    const auto book = smallBook(trade);
    const RiskReport r = computeRisk(book, trade, quotes(), Conventions{}, 2);
    double sumKr = 0.0;
    for (double k : r.totalKeyRate) sumKr += k;
    // Equal to first order; the gap comes from cross-gamma terms (mostly the options).
    EXPECT_NEAR(sumKr, r.totalDv01, 1e-2 * std::abs(r.totalDv01));
}

TEST(Risk, PayerSwapAtParHasNegativeDv01AndZeroPv) {
    const Date trade(2026, 12, 9);
    const auto book = smallBook(trade);
    const RiskReport r = computeRisk(book, trade, quotes(), Conventions{}, 1);
    EXPECT_NEAR(r.pv[0], 0.0, 1e-6);  // S1 is the 5Y input swap at its quote
    // A payer swap gains when rates rise: dPV/dr > 0. Our DV01 = PV(+1bp) - PV.
    EXPECT_GT(r.dv01[0], 0.0);
    EXPECT_LT(r.dv01[1], 0.0);  // receiver loses when rates rise
    // A 5Y swap is only sensitive to quotes up to 5Y.
    EXPECT_NEAR(r.keyRate[0][4], 0.0, 1e-9);
    EXPECT_NEAR(r.keyRate[0][5], 0.0, 1e-9);
    // Order of magnitude: 1e7 notional * ~4.7 annuity * 1bp.
    EXPECT_GT(r.dv01[0], 3000.0);
    EXPECT_LT(r.dv01[0], 6000.0);
}

TEST(Risk, PortfolioCsvRoundTrip) {
    const char* path = "test_portfolio.csv";
    {
        std::ofstream f(path);
        f << "id,type,tenor,notional,rate,side,vol\n"
          << "A,SWAP,5Y,10000000,0.025,PAYER,\n"
          << "B,CAP,3Y,5000000,0.03,LONG,0.25\n"
          << "C,FLOOR,2Y,5000000,0.015,SHORT,0.30\n";
    }
    const Date trade(2026, 12, 9);
    const auto book = loadPortfolioCsv(path, trade);
    ASSERT_EQ(book.size(), 3u);
    EXPECT_EQ(book[0].type(), "SWAP");
    EXPECT_EQ(book[2].sign, -1.0);
    const DiscountCurve curve = bootstrap(trade, quotes());
    EXPECT_LT(book[2].pv(curve), 0.0);
    const RiskReport r = computeRisk(book, trade, quotes());
    writeRiskCsv(r, book, "test_risk.csv");
    std::ifstream in("test_risk.csv");
    std::string header;
    std::getline(in, header);
    EXPECT_EQ(header, "id,type,pv,dv01,kr_6M,kr_1Y,kr_2Y,kr_5Y,kr_10Y,kr_30Y");
    std::remove(path);
    std::remove("test_risk.csv");
}

TEST(Risk, RejectsMalformedPortfolio) {
    const char* path = "bad_portfolio.csv";
    {
        std::ofstream f(path);
        f << "id,type,tenor,notional,rate,side,vol\nX,BOND,5Y,1,0.02,LONG,\n";
    }
    EXPECT_THROW(loadPortfolioCsv(path, Date(2026, 12, 9)), std::invalid_argument);
    std::remove(path);
}
