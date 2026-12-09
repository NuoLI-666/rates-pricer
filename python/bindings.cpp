// pybind11 module `pyrates`: curve construction and pricing from Python.
// Dates are passed as ISO strings ("YYYY-MM-DD"); quotes as (tenor, rate) pairs.
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include "rp/bootstrap.hpp"
#include "rp/options.hpp"
#include "rp/risk.hpp"

namespace py = pybind11;
using namespace rp;

namespace {

std::vector<MarketQuote> toQuotes(const std::vector<std::pair<std::string, double>>& raw) {
    std::vector<MarketQuote> out;
    for (const auto& [tenor, rate] : raw) {
        const int m = parseTenorMonths(tenor);
        out.push_back(
            {m < 12 ? MarketQuote::Type::Deposit : MarketQuote::Type::Swap, m, rate, tenor});
    }
    return out;
}

SwapSide toSide(const std::string& s) {
    if (s == "payer") return SwapSide::Payer;
    if (s == "receiver") return SwapSide::Receiver;
    throw std::invalid_argument("side must be 'payer' or 'receiver'");
}

OptionType toType(const std::string& s) {
    if (s == "call") return OptionType::Call;
    if (s == "put") return OptionType::Put;
    throw std::invalid_argument("option type must be 'call' or 'put'");
}

std::vector<std::string> isoDates(const std::vector<Date>& d) {
    std::vector<std::string> out;
    for (const auto& x : d) out.push_back(x.iso());
    return out;
}

}  // namespace

PYBIND11_MODULE(pyrates, m) {
    m.doc() = "Python bindings for the rates-pricer C++17 library";

    py::class_<DiscountCurve>(m, "DiscountCurve")
        .def(
            "discount",
            [](const DiscountCurve& c, const std::string& d) { return c.discount(Date::parse(d)); },
            py::arg("date"))
        .def("discount_t", py::overload_cast<double>(&DiscountCurve::discount, py::const_),
             py::arg("t"))
        .def("zero_rate", &DiscountCurve::zeroRate, py::arg("t"))
        .def("time",
             [](const DiscountCurve& c, const std::string& d) { return c.time(Date::parse(d)); })
        .def("forward_rate",
             [](const DiscountCurve& c, const std::string& d1, const std::string& d2) {
                 return c.forwardRate(Date::parse(d1), Date::parse(d2), DayCount::Act360);
             })
        .def_property_readonly("reference_date",
                               [](const DiscountCurve& c) { return c.referenceDate().iso(); })
        .def("nodes", [](const DiscountCurve& c) {
            std::vector<std::pair<double, double>> out;
            for (std::size_t i = 0; i < c.size(); ++i)
                out.emplace_back(c.nodeTime(i), c.nodeDiscount(i));
            return out;
        });

    m.def("spot_date", [](const std::string& trade) {
        return Conventions{}.spotDate(Date::parse(trade)).iso();
    });

    m.def("load_par_yield_csv", [](const std::string& path) {
        std::vector<std::pair<std::string, double>> out;
        for (const auto& q : loadParYieldCsv(path)) out.emplace_back(q.label, q.rate);
        return out;
    });

    m.def(
        "bootstrap",
        [](const std::string& trade, const std::vector<std::pair<std::string, double>>& quotes) {
            return bootstrap(Date::parse(trade), toQuotes(quotes));
        },
        py::arg("trade_date"), py::arg("quotes"),
        "Bootstrap a single discount curve from (tenor, rate) quotes: <1Y deposits, >=1Y par "
        "swaps.");

    m.def(
        "implied_quotes",
        [](const std::string& trade, const std::vector<std::pair<std::string, double>>& quotes,
           const DiscountCurve& curve) {
            return impliedQuotes(Date::parse(trade), toQuotes(quotes), curve);
        },
        py::arg("trade_date"), py::arg("quotes"), py::arg("curve"));

    m.def(
        "swap",
        [](const DiscountCurve& curve, const std::string& trade, const std::string& tenor,
           double fixedRate, double notional, const std::string& side) {
            const auto s = VanillaSwap::fromTenor(Date::parse(trade), parseTenorMonths(tenor),
                                                  fixedRate, notional, toSide(side), Conventions{});
            py::dict d;
            d["pv"] = s.pv(curve);
            d["par_rate"] = s.parRate(curve);
            d["fixed_leg_pv"] = s.fixedLegPV(curve);
            d["float_leg_pv"] = s.floatLegPV(curve);
            d["annuity"] = s.annuity(curve);
            d["fixed_dates"] = isoDates(s.fixedDates());
            d["float_dates"] = isoDates(s.floatDates());
            return d;
        },
        py::arg("curve"), py::arg("trade_date"), py::arg("tenor"), py::arg("fixed_rate"),
        py::arg("notional") = 1.0, py::arg("side") = "payer");

    m.def(
        "cap_floor",
        [](const DiscountCurve& curve, const std::string& trade, const std::string& tenor,
           double strike, double notional, double vol, bool isCap) {
            return CapFloor::fromTenor(isCap ? OptionType::Call : OptionType::Put,
                                       Date::parse(trade), parseTenorMonths(tenor), strike,
                                       notional, vol, Conventions{})
                .pv(curve);
        },
        py::arg("curve"), py::arg("trade_date"), py::arg("tenor"), py::arg("strike"),
        py::arg("notional"), py::arg("vol"), py::arg("is_cap") = true);

    m.def(
        "black76",
        [](const std::string& type, double F, double K, double vol, double T, double df) {
            return black76(toType(type), F, K, vol, T, df);
        },
        py::arg("type"), py::arg("forward"), py::arg("strike"), py::arg("vol"), py::arg("expiry"),
        py::arg("discount") = 1.0);

    m.def(
        "black_scholes",
        [](const std::string& type, double S, double K, double T, double r, double q, double vol) {
            const Greeks g = blackScholes(toType(type), S, K, T, r, q, vol);
            py::dict d;
            d["price"] = g.price;
            d["delta"] = g.delta;
            d["gamma"] = g.gamma;
            d["vega"] = g.vega;
            d["theta"] = g.theta;
            d["rho"] = g.rho;
            return d;
        },
        py::arg("type"), py::arg("spot"), py::arg("strike"), py::arg("expiry"), py::arg("rate"),
        py::arg("dividend_yield"), py::arg("vol"));

    m.def(
        "portfolio_risk",
        [](const std::string& trade, const std::vector<std::pair<std::string, double>>& quotes,
           const std::string& portfolioCsv, unsigned threads) {
            const Date t = Date::parse(trade);
            const auto book = loadPortfolioCsv(portfolioCsv, t);
            const RiskReport r = computeRisk(book, t, toQuotes(quotes), Conventions{}, threads);
            py::dict d;
            d["total_pv"] = r.totalPv;
            d["total_dv01"] = r.totalDv01;
            py::dict kr;
            for (std::size_t j = 0; j < r.bucketLabels.size(); ++j)
                kr[py::str(r.bucketLabels[j])] = r.totalKeyRate[j];
            d["key_rate_dv01"] = kr;
            return d;
        },
        py::arg("trade_date"), py::arg("quotes"), py::arg("portfolio_csv"), py::arg("threads") = 1);
}
