#pragma once

#include <string>
#include <variant>
#include <vector>

#include "rp/instruments.hpp"
#include "rp/options.hpp"

namespace rp {

struct Trade {
    std::string id;
    std::variant<VanillaSwap, CapFloor> instrument;
    double sign = 1.0;  // -1 for short option positions

    double pv(const DiscountCurve& curve) const;
    std::string type() const;
};

// Portfolio CSV with header `id,type,tenor,notional,rate,side,vol`:
//   SWAP rows: rate = fixed rate (decimal), side = PAYER | RECEIVER, vol ignored
//   CAP / FLOOR rows: rate = strike (decimal), side = LONG | SHORT, vol = Black volatility
// All trades start at spot (trade date + 2 TARGET days).
std::vector<Trade> loadPortfolioCsv(const std::string& path, const Date& tradeDate,
                                    const Conventions& conv = Conventions{});

}  // namespace rp
