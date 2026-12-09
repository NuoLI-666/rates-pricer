#include "rp/solver.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace rp {

SolverResult brent(const std::function<double(double)>& f, double lo, double hi, double tolerance,
                   int maxIterations) {
    double a = lo, b = hi;
    double fa = f(a), fb = f(b);
    if (fa * fb > 0.0) throw std::runtime_error("brent: root is not bracketed");
    if (std::abs(fa) < std::abs(fb)) {
        std::swap(a, b);
        std::swap(fa, fb);
    }
    double c = a, fc = fa, d = b - a;
    bool bisected = true;
    for (int it = 1; it <= maxIterations; ++it) {
        if (fb == 0.0 || std::abs(b - a) < tolerance) return {b, it, true};
        double s;
        if (fa != fc && fb != fc) {  // inverse quadratic interpolation
            s = a * fb * fc / ((fa - fb) * (fa - fc)) + b * fa * fc / ((fb - fa) * (fb - fc)) +
                c * fa * fb / ((fc - fa) * (fc - fb));
        } else {  // secant
            s = b - fb * (b - a) / (fb - fa);
        }
        const double mid = (3.0 * a + b) / 4.0;
        const bool outside = !((s > std::min(mid, b) && s < std::max(mid, b)));
        if (outside || (bisected && std::abs(s - b) >= std::abs(b - c) / 2.0) ||
            (!bisected && std::abs(s - b) >= std::abs(c - d) / 2.0)) {
            s = (a + b) / 2.0;
            bisected = true;
        } else {
            bisected = false;
        }
        const double fs = f(s);
        d = c;
        c = b;
        fc = fb;
        if (fa * fs < 0.0) {
            b = s;
            fb = fs;
        } else {
            a = s;
            fa = fs;
        }
        if (std::abs(fa) < std::abs(fb)) {
            std::swap(a, b);
            std::swap(fa, fb);
        }
        if (std::abs(fb) < tolerance) return {b, it, true};
    }
    throw std::runtime_error("brent: no convergence");
}

SolverResult newtonWithBrentFallback(const std::function<double(double)>& f, double guess,
                                     double lo, double hi, double tolerance, int maxNewton) {
    double x = guess;
    for (int it = 1; it <= maxNewton; ++it) {
        const double fx = f(x);
        if (std::abs(fx) < tolerance) return {x, it, false};
        const double h = 1e-7 * std::max(1.0, std::abs(x));
        const double dfx = (f(x + h) - f(x - h)) / (2.0 * h);
        if (!(std::abs(dfx) > std::numeric_limits<double>::min())) break;
        const double next = x - fx / dfx;
        if (!(next > lo && next < hi)) break;
        if (std::abs(next - x) < 1e-16) return {next, it, false};
        x = next;
    }
    SolverResult r = brent(f, lo, hi, tolerance);
    r.usedBrent = true;
    return r;
}

}  // namespace rp
