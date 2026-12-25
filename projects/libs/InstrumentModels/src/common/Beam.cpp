/**
 * @file Beam.cpp
 * @brief InstrumentModels, common: beams from finite elements (Euler–Bernoulli, Hermite); derivation and origin
 *        in the header of `Beam.hpp`
 */
#include "InstrumentModels/common/Beam.hpp"

#include "InstrumentCore/EigenDecomposition.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::core_models
{

namespace
{

double& at(std::vector<double>& a, int n, int z, int s)
{
    return a[static_cast<std::size_t>(z) * static_cast<std::size_t>(n) + static_cast<std::size_t>(s)];
}

double atC(const std::vector<double>& a, int n, int z, int s)
{
    return a[static_cast<std::size_t>(z) * static_cast<std::size_t>(n) + static_cast<std::size_t>(s)];
}

/// Zeros of f in [a, b] (n of them, ascending), each by bisection after a search for sign changes.
std::vector<double> zeroCrossings(const std::function<double(double)>& f, double from, int count)
{
    std::vector<double> x;
    double left = from;
    double fl = f(left);
    const double step = 0.01;
    while (static_cast<int>(x.size()) < count)
    {
        const double right = left + step;
        const double fr = f(right);
        if (fl * fr <= 0.0)
        {
            double a = left, b = right, fa = fl;
            for (int i = 0; i < 200; ++i)
            {
                const double m = 0.5 * (a + b);
                const double fm = f(m);
                if (fa * fm <= 0.0)
                    b = m;
                else
                {
                    a = m;
                    fa = fm;
                }
            }
            x.push_back(0.5 * (a + b));
        }
        left = right;
        fl = fr;
    }
    return x;
}

}  // namespace

std::vector<BeamMode> bendingModes(const Beam& b, int count)
{
    const int ne = std::max(2, b.elements);
    const int nk = ne + 1;
    const int nf = 2 * nk;  // per node displacement, slope
    std::vector<double> k(static_cast<std::size_t>(nf) * nf, 0.0);
    std::vector<double> m(static_cast<std::size_t>(nf) * nf, 0.0);
    const double l = b.lengthM / ne;
    for (int e = 0; e < ne; ++e)
    {
        const double x = (e + 0.5) * l;
        const double width = b.widthM(x);
        const double height = b.heightM(x);
        const double area = width * height;
        const double inertia = width * height * height * height / 12.0;
        const double ei = b.youngModulusPa * inertia;
        const double ra = b.densityKgM3 * area;
        const double ke[4][4] = {{12, 6 * l, -12, 6 * l}, {6 * l, 4 * l * l, -6 * l, 2 * l * l}, {-12, -6 * l, 12, -6 * l}, {6 * l, 2 * l * l, -6 * l, 4 * l * l}};
        const double me[4][4] = {{156, 22 * l, 54, -13 * l}, {22 * l, 4 * l * l, 13 * l, -3 * l * l}, {54, 13 * l, 156, -22 * l}, {-13 * l, -3 * l * l, -22 * l, 4 * l * l}};
        const double re[4][4] = {{36, 3 * l, -36, 3 * l}, {3 * l, 4 * l * l, -3 * l, -l * l}, {-36, -3 * l, 36, -3 * l}, {3 * l, -l * l, -3 * l, 4 * l * l}};
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
            {
                const int gi = 2 * e + i;
                const int gj = 2 * e + j;
                at(k, nf, gi, gj) += ei / (l * l * l) * ke[i][j];
                at(m, nf, gi, gj) += ra * l / 420.0 * me[i][j];
                if (b.rotaryInertia) at(m, nf, gi, gj) += b.densityKgM3 * inertia / (30.0 * l) * re[i][j];
            }
    }
    // the supports: constrained degrees of freedom are dropped
    std::vector<bool> fixed(static_cast<std::size_t>(nf), false);
    const auto applySupport = [&](Support support, int nodes) {
        if (support == Support::Hinged || support == Support::Clamped) fixed[static_cast<std::size_t>(2 * nodes)] = true;
        if (support == Support::Clamped) fixed[static_cast<std::size_t>(2 * nodes + 1)] = true;
    };
    applySupport(b.left, 0);
    applySupport(b.right, nk - 1);
    std::vector<int> free;
    for (int i = 0; i < nf; ++i)
        if (!fixed[static_cast<std::size_t>(i)]) free.push_back(i);
    const int n = static_cast<int>(free.size());
    std::vector<double> kr(static_cast<std::size_t>(n) * n), mr(static_cast<std::size_t>(n) * n);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
        {
            at(kr, n, i, j) = atC(k, nf, free[static_cast<std::size_t>(i)], free[static_cast<std::size_t>(j)]);
            at(mr, n, i, j) = atC(m, nf, free[static_cast<std::size_t>(i)], free[static_cast<std::size_t>(j)]);
        }
    // Cholesky M = L·Lᵀ
    std::vector<double> lc(static_cast<std::size_t>(n) * n, 0.0);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j <= i; ++j)
        {
            double s = atC(mr, n, i, j);
            for (int q = 0; q < j; ++q) s -= atC(lc, n, i, q) * atC(lc, n, j, q);
            at(lc, n, i, j) = i == j ? std::sqrt(std::max(s, 1e-300)) : s / atC(lc, n, j, j);
        }
    // A = L⁻¹·K·L⁻ᵀ: first Y = L⁻¹·K (forward per column), then A = Y·L⁻ᵀ = (L⁻¹·Yᵀ)ᵀ
    const auto forward = [&](std::vector<double>& x) {
        for (int i = 0; i < n; ++i)
        {
            double s = x[static_cast<std::size_t>(i)];
            for (int q = 0; q < i; ++q) s -= atC(lc, n, i, q) * x[static_cast<std::size_t>(q)];
            x[static_cast<std::size_t>(i)] = s / atC(lc, n, i, i);
        }
    };
    std::vector<double> y(static_cast<std::size_t>(n) * n);
    std::vector<double> column(static_cast<std::size_t>(n));
    for (int j = 0; j < n; ++j)
    {
        for (int i = 0; i < n; ++i) column[static_cast<std::size_t>(i)] = atC(kr, n, i, j);
        forward(column);
        for (int i = 0; i < n; ++i) at(y, n, i, j) = column[static_cast<std::size_t>(i)];
    }
    std::vector<double> a(static_cast<std::size_t>(n) * n);
    for (int i = 0; i < n; ++i)
    {
        for (int j = 0; j < n; ++j) column[static_cast<std::size_t>(j)] = atC(y, n, i, j);
        forward(column);
        for (int j = 0; j < n; ++j) at(a, n, i, j) = column[static_cast<std::size_t>(j)];
    }
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) at(a, n, i, j) = at(a, n, j, i) = 0.5 * (atC(a, n, i, j) + atC(a, n, j, i));
    const SymmetricDecomposition z = decomposeSymmetric(n, a);
    // the shape φ = L⁻ᵀ·v (backward), M-normalized because v is normalized in the Euclidean sense
    std::vector<BeamMode> modes;
    // rigid-body modes: free–free two (translation, rotation), free–hinged one (rotation about the support)
    const int fixedSupports = (b.left == Support::Free ? 0 : 1) + (b.right == Support::Free ? 0 : 1);
    const bool clamped = b.left == Support::Clamped || b.right == Support::Clamped;
    const int starr = clamped ? 0 : std::max(0, 2 - fixedSupports);
    for (int j = starr; j < n && static_cast<int>(modes.size()) < count; ++j)
    {
        const double omega = std::sqrt(std::max(0.0, z.values[static_cast<std::size_t>(j)]));
        std::vector<double> phi(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i) phi[static_cast<std::size_t>(i)] = atC(z.vectors, n, i, j);
        for (int i = n - 1; i >= 0; --i)
        {
            double s = phi[static_cast<std::size_t>(i)];
            for (int q = i + 1; q < n; ++q) s -= atC(lc, n, q, i) * phi[static_cast<std::size_t>(q)];
            phi[static_cast<std::size_t>(i)] = s / atC(lc, n, i, i);
        }
        BeamMode mode;
        mode.hz = omega / (2.0 * std::numbers::pi);
        mode.displacement.assign(static_cast<std::size_t>(nk), 0.0);
        for (int i = 0; i < n; ++i)
        {
            const int g = free[static_cast<std::size_t>(i)];
            if (g % 2 == 0) mode.displacement[static_cast<std::size_t>(g / 2)] = phi[static_cast<std::size_t>(i)];
        }
        // sign fixed: the largest displacement positive (deterministic)
        const auto largest = std::max_element(mode.displacement.begin(), mode.displacement.end(),
                                               [](double p, double q) { return std::abs(p) < std::abs(q); });
        if (*largest < 0.0)
            for (double& w : mode.displacement) w = -w;
        modes.push_back(std::move(mode));
    }
    return modes;
}

double shapeAt(const BeamMode& mode, const Beam& beam, double x)
{
    const auto nk = static_cast<int>(mode.displacement.size());
    if (nk < 2) return 0.0;
    const double t = std::clamp(x / beam.lengthM, 0.0, 1.0) * (nk - 1);
    const int i = std::min(nk - 2, static_cast<int>(t));
    const double r = t - i;
    return (1.0 - r) * mode.displacement[static_cast<std::size_t>(i)] + r * mode.displacement[static_cast<std::size_t>(i + 1)];
}

std::vector<double> freeFreeRatios(int count)
{
    const std::vector<double> bl = zeroCrossings([](double x) { return std::cos(x) * std::cosh(x) - 1.0; }, 1.0, count);
    std::vector<double> v;
    for (const double x : bl) v.push_back(x * x / (bl[0] * bl[0]));
    return v;
}

std::vector<double> cantileverBetaL(int count)
{
    return zeroCrossings([](double x) { return std::cos(x) * std::cosh(x) + 1.0; }, 0.5, count);
}

}  // namespace lumi::core_models
