#pragma once

#include <functional>

namespace rp {

struct SolverResult {
    double x = 0.0;
    int iterations = 0;
    bool usedBrent = false;
};

// Brent's method on a bracket [lo, hi] with f(lo) * f(hi) <= 0.
SolverResult brent(const std::function<double(double)>& f, double lo, double hi,
                   double tolerance = 1e-14, int maxIterations = 200);

// Newton's method with a central finite-difference derivative, starting at `guess`.
// Falls back to Brent on [lo, hi] if an iterate leaves the bracket, the derivative
// vanishes, or Newton has not converged after `maxNewton` steps.
SolverResult newtonWithBrentFallback(const std::function<double(double)>& f, double guess,
                                     double lo, double hi, double tolerance = 1e-14,
                                     int maxNewton = 50);

}  // namespace rp
