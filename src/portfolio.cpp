#include "rp/portfolio.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

#include "rp/bootstrap.hpp"

namespace rp {

double Trade::pv(const DiscountCurve& curve) const {
    return sign * std::visit([&](const auto& x) { return x.pv(curve); }, instrument);
}

std::string Trade::type() const {
    if (std::holds_alternative<VanillaSwap>(instrument)) return "SWAP";
    return "CAPFLOOR";
}

std::vector<Trade> loadPortfolioCsv(const std::string& path, const Date& tradeDate,
                                    const Conventions& conv) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open " + path);
    std::string line;
    std::getline(in, line);  // header
    std::vector<Trade> out;
    int lineNo = 1;
    while (std::getline(in, line)) {
        ++lineNo;
        if (line.empty() || line[0] == '#') continue;
        std::stringstream ss(line);
        std::string id, type, tenor, notional, rate, side, vol;
        std::getline(ss, id, ',');
        std::getline(ss, type, ',');
        std::getline(ss, tenor, ',');
        std::getline(ss, notional, ',');
        std::getline(ss, rate, ',');
        std::getline(ss, side, ',');
        std::getline(ss, vol, ',');
        const int months = parseTenorMonths(tenor);
        const double n = std::stod(notional);
        const double r = std::stod(rate);
        if (type == "SWAP") {
            if (side != "PAYER" && side != "RECEIVER")
                throw std::invalid_argument("line " + std::to_string(lineNo) + ": bad swap side");
            const SwapSide s = side == "PAYER" ? SwapSide::Payer : SwapSide::Receiver;
            out.push_back({id, VanillaSwap::fromTenor(tradeDate, months, r, n, s, conv), 1.0});
        } else if (type == "CAP" || type == "FLOOR") {
            if (side != "LONG" && side != "SHORT")
                throw std::invalid_argument("line " + std::to_string(lineNo) + ": bad option side");
            const OptionType ot = type == "CAP" ? OptionType::Call : OptionType::Put;
            out.push_back({id,
                           CapFloor::fromTenor(ot, tradeDate, months, r, n, std::stod(vol), conv),
                           side == "LONG" ? 1.0 : -1.0});
        } else {
            throw std::invalid_argument("line " + std::to_string(lineNo) + ": unknown type " +
                                        type);
        }
    }
    return out;
}

}  // namespace rp
