/**
 * @file Membrane.cpp
 * @brief InstrumentModels, common: modes of circular membranes with air load and kettle; derivation and origin in the
 *        header of `Membrane.hpp`
 */
#include "InstrumentModels/common/Membrane.hpp"

#include "InstrumentCore/EigenDecomposition.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::core_models
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr double kRho = 1.2041;
constexpr double kC = 343.0;

double jm(int m, double x)
{
    return std::cyl_bessel_j(static_cast<double>(m), x);
}

/// W_n(κ) = ∫₀^a J_m(α r)·J_m(κ r)·r dr with α = j/a, J_m(j) = 0 (Lommel).
double hankel(int m, double j, double a, double kappa)
{
    const double alpha = j / a;
    const double jPrime = -jm(m + 1, j);  // J_m′(j) at the zero
    if (std::abs(alpha - kappa) < 1e-7 * alpha) return 0.5 * a * a * jPrime * jPrime;
    return -a * alpha * jPrime * jm(m, kappa * a) / (alpha * alpha - kappa * kappa);
}

/// Cholesky A = L·Lᵀ (n × n, row by row), L lower; false if not positive.
bool cholesky(int n, const std::vector<double>& a, std::vector<double>& l)
{
    l.assign(static_cast<std::size_t>(n * n), 0.0);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j <= i; ++j)
        {
            double s = a[static_cast<std::size_t>(i * n + j)];
            for (int k = 0; k < j; ++k) s -= l[static_cast<std::size_t>(i * n + k)] * l[static_cast<std::size_t>(j * n + k)];
            if (i == j)
            {
                if (s <= 0.0) return false;
                l[static_cast<std::size_t>(i * n + i)] = std::sqrt(s);
            }
            else
                l[static_cast<std::size_t>(i * n + j)] = s / l[static_cast<std::size_t>(j * n + j)];
        }
    return true;
}

/// K·x = λ·M·x (symmetric, M positive): values ascending, vectors in columns (row by row n × n).
SymmetricDecomposition generalized(int n, const std::vector<double>& k, const std::vector<double>& mm)
{
    std::vector<double> l;
    SymmetricDecomposition empty;
    if (!cholesky(n, mm, l)) return empty;
    // B = L⁻¹·K·L⁻ᵀ
    std::vector<double> y(static_cast<std::size_t>(n * n), 0.0);  // Y = L⁻¹·K
    for (int c = 0; c < n; ++c)
        for (int i = 0; i < n; ++i)
        {
            double s = k[static_cast<std::size_t>(i * n + c)];
            for (int j = 0; j < i; ++j) s -= l[static_cast<std::size_t>(i * n + j)] * y[static_cast<std::size_t>(j * n + c)];
            y[static_cast<std::size_t>(i * n + c)] = s / l[static_cast<std::size_t>(i * n + i)];
        }
    std::vector<double> b(static_cast<std::size_t>(n * n), 0.0);  // B = Y·L⁻ᵀ = (L⁻¹·Yᵀ)ᵀ
    for (int r = 0; r < n; ++r)
        for (int i = 0; i < n; ++i)
        {
            double s = y[static_cast<std::size_t>(r * n + i)];
            for (int j = 0; j < i; ++j) s -= l[static_cast<std::size_t>(i * n + j)] * b[static_cast<std::size_t>(r * n + j)];
            b[static_cast<std::size_t>(r * n + i)] = s / l[static_cast<std::size_t>(i * n + i)];
        }
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < i; ++j)
        {
            const double m = 0.5 * (b[static_cast<std::size_t>(i * n + j)] + b[static_cast<std::size_t>(j * n + i)]);
            b[static_cast<std::size_t>(i * n + j)] = b[static_cast<std::size_t>(j * n + i)] = m;
        }
    SymmetricDecomposition z = decomposeSymmetric(n, b);
    // x = L⁻ᵀ·v
    std::vector<double> v = z.vectors;
    for (int c = 0; c < n; ++c)
        for (int i = n - 1; i >= 0; --i)
        {
            double s = v[static_cast<std::size_t>(i * n + c)];
            for (int j = i + 1; j < n; ++j) s -= l[static_cast<std::size_t>(j * n + i)] * z.vectors[static_cast<std::size_t>(j * n + c)];
            z.vectors[static_cast<std::size_t>(i * n + c)] = s / l[static_cast<std::size_t>(i * n + i)];
        }
    return z;
}

/// The air of one side at ω for the basis of an order m: mass and resistance (N × N).
void air(int m, const std::vector<double>& zeros, double a, double omega, std::vector<double>& mass, std::vector<double>& resistance)
{
    const int n = static_cast<int>(zeros.size());
    mass.assign(static_cast<std::size_t>(n * n), 0.0);
    resistance.assign(static_cast<std::size_t>(n * n), 0.0);
    const double at = m == 0 ? 2.0 * kPi : kPi;
    const double k0 = std::max(omega / kC, 1e-6);
    std::vector<double> jPrime(static_cast<std::size_t>(n)), alpha(static_cast<std::size_t>(n)), w(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
    {
        jPrime[static_cast<std::size_t>(i)] = -jm(m + 1, zeros[static_cast<std::size_t>(i)]);
        alpha[static_cast<std::size_t>(i)] = zeros[static_cast<std::size_t>(i)] / a;
    }
    // W_n(κ) with one Bessel evaluation per sample point
    const auto fill = [&](double kappa) {
        const double jk = jm(m, kappa * a);
        for (int i = 0; i < n; ++i)
        {
            const double al = alpha[static_cast<std::size_t>(i)];
            const double js = jPrime[static_cast<std::size_t>(i)];
            w[static_cast<std::size_t>(i)] = std::abs(al - kappa) < 1e-7 * al ? 0.5 * a * a * js * js : -a * al * js * jk / (al * al - kappa * kappa);
        }
    };
    const auto add = [&](std::vector<double>& target, double g) {
        for (int i = 0; i < n; ++i)
        {
            const double wi = g * w[static_cast<std::size_t>(i)];
            for (int j = 0; j < n; ++j) target[static_cast<std::size_t>(i * n + j)] += wi * w[static_cast<std::size_t>(j)];
        }
    };
    // κ < k₀: κ = k₀·sin θ (the resistance, without a singularity)
    constexpr int kTheta = 120;
    const double dTheta = 0.5 * kPi / kTheta;
    for (int t = 0; t < kTheta; ++t)
    {
        const double kappa = k0 * std::sin((t + 0.5) * dTheta);
        fill(kappa);
        add(resistance, at * kRho * omega * kappa * dTheta);
    }
    // κ > k₀: κ = k₀·cosh u (the mass, without a singularity)
    const double kMax = std::max(6.0 * zeros.back() / a, 4.0 * k0);
    const double uMax = std::acosh(kMax / k0);
    constexpr int kU = 1500;
    const double dU = uMax / kU;
    for (int t = 0; t < kU; ++t)
    {
        const double kappa = k0 * std::cosh((t + 0.5) * dU);
        fill(kappa);
        add(mass, at * kRho * kappa * dU);
    }
}

}  // namespace

double besselNull(int m, int k)
{
    double x = 0.5 + m, before = jm(m, x);
    int found = 0;
    while (true)
    {
        const double fresh = x + 0.05;
        const double jn = jm(m, fresh);
        if ((before < 0.0) != (jn < 0.0))
        {
            if (++found == k)
            {
                double lo = x, hi = fresh;
                for (int i = 0; i < 60; ++i)
                {
                    const double mid = 0.5 * (lo + hi);
                    if ((jm(m, mid) < 0.0) == (before < 0.0))
                        lo = mid;
                    else
                        hi = mid;
                }
                return 0.5 * (lo + hi);
            }
        }
        x = fresh;
        before = jn;
    }
}

namespace
{

/// The matrices of an order m with `nb` functions per membrane.
struct Order
{
    int m = 0, fz = 1, nb = 0, n = 0;
    std::vector<std::vector<double>> zeros;
    std::vector<double> kk, mm, cc;
    std::vector<double> table;  ///< J_m(j_i·r/200), r = 0 … 200, row by row (201 × nb)
};

Order buildOrder(const std::vector<Fell>& membranes, const Kettle& kettle, int m, int nb)
{
    Order o;
    o.m = m;
    o.fz = static_cast<int>(std::min<std::size_t>(2, membranes.size()));
    o.nb = nb;
    o.n = o.fz * nb;
    const int n = o.n;
    const double at = m == 0 ? 2.0 * kPi : kPi;
    o.zeros.resize(static_cast<std::size_t>(o.fz));
    for (int f = 0; f < o.fz; ++f)
        for (int k = 1; k <= nb; ++k) o.zeros[static_cast<std::size_t>(f)].push_back(besselNull(m, k));
    o.table.resize(static_cast<std::size_t>(201 * nb));
    for (int r = 0; r <= 200; ++r)
        for (int i = 0; i < nb; ++i) o.table[static_cast<std::size_t>(r * nb + i)] = jm(m, o.zeros.front()[static_cast<std::size_t>(i)] * r / 200.0);
    o.kk.assign(static_cast<std::size_t>(n * n), 0.0);
    o.mm.assign(static_cast<std::size_t>(n * n), 0.0);
    o.cc.assign(static_cast<std::size_t>(n * n), 0.0);
    std::vector<double> g(static_cast<std::size_t>(n), 0.0);
    for (int f = 0; f < o.fz; ++f)
    {
        const Fell& fe = membranes[static_cast<std::size_t>(f)];
        const double a = fe.radiusM;
        for (int i = 0; i < nb; ++i)
        {
            const double ji = o.zeros[static_cast<std::size_t>(f)][static_cast<std::size_t>(i)];
            const double norm = 0.5 * a * a * std::pow(jm(m + 1, ji), 2);
            const int ii = f * nb + i;
            o.kk[static_cast<std::size_t>(ii * n + ii)] = fe.tensionNm * at * (ji / a) * (ji / a) * norm;
            o.cc[static_cast<std::size_t>(ii * n + ii)] = at * norm * (fe.d1 + fe.d3 * (ji / a) * (ji / a));
            if (m == 0) g[static_cast<std::size_t>(ii)] = 2.0 * kPi * a * a * jm(1, ji) / ji;
            for (int j = 0; j < nb; ++j)
            {
                const double jj = o.zeros[static_cast<std::size_t>(f)][static_cast<std::size_t>(j)];
                double sum = 0.0;
                if (fe.padding)
                {
                    constexpr int kR = 400;
                    for (int r = 0; r < kR; ++r)
                    {
                        const double x = (r + 0.5) / kR;
                        sum += fe.padding(x) * jm(m, ji * x) * jm(m, jj * x) * x;
                    }
                    sum *= a * a / kR;
                }
                else if (i == j)
                    sum = norm;
                o.mm[static_cast<std::size_t>(ii * n + f * nb + j)] = fe.densityKgM2 * at * sum;
            }
        }
    }
    // the kettle (m = 0): the air spring via the same volume
    if (m == 0 && kettle.volumeM3 > 0.0)
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                o.kk[static_cast<std::size_t>(i * n + j)] += kRho * kC * kC / kettle.volumeM3 * g[static_cast<std::size_t>(i)] * g[static_cast<std::size_t>(j)];
    return o;
}

/// The mode `idx` of order `o` at ω (with air if `withAir`): fully evaluated.
FellMode valuesFrom(const std::vector<Fell>& membranes, const Order& o, int idx, bool withAir, double omegaStart, const SymmetricDecomposition& withoutAir)
{
    const int n = o.n, nb = o.nb, fz = o.fz, m = o.m;
    const double at = m == 0 ? 2.0 * kPi : kPi;
    double omega = omegaStart;
    std::vector<double> mges = o.mm, rges(static_cast<std::size_t>(n * n), 0.0);
    SymmetricDecomposition z = withoutAir;
    for (int round = 0; withAir && round < 6; ++round)
    {
        mges = o.mm;
        std::fill(rges.begin(), rges.end(), 0.0);
        for (int f = 0; f < fz; ++f)
        {
            const Fell& fe = membranes[static_cast<std::size_t>(f)];
            if (!fe.radiation && fe.innerAir <= 0.0) continue;
            std::vector<double> ml, rl;
            air(m, o.zeros[static_cast<std::size_t>(f)], fe.radiusM, omega, ml, rl);
            const double factor = (fe.radiation ? 1.0 : 0.0) + fe.innerAir;
            for (int i = 0; i < nb; ++i)
                for (int j = 0; j < nb; ++j)
                {
                    mges[static_cast<std::size_t>((f * nb + i) * n + f * nb + j)] += factor * ml[static_cast<std::size_t>(i * nb + j)];
                    if (fe.radiation) rges[static_cast<std::size_t>((f * nb + i) * n + f * nb + j)] += rl[static_cast<std::size_t>(i * nb + j)];
                }
        }
        z = generalized(n, o.kk, mges);
        if (z.values.empty()) break;
        const double fresh = std::sqrt(std::max(0.0, z.values[static_cast<std::size_t>(idx)]));
        const bool settled = std::abs(fresh - omega) < 1e-4 * omega;
        omega = fresh;
        if (settled) break;
    }
    FellMode fm;
    if (z.values.empty()) return fm;
    omega = std::sqrt(std::max(0.0, z.values[static_cast<std::size_t>(idx)]));
    fm.m = m;
    fm.membranes = fz;
    fm.hz = omega / (2.0 * kPi);
    fm.zeros = o.zeros.front();
    fm.coefficients.resize(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) fm.coefficients[static_cast<std::size_t>(i)] = z.vectors[static_cast<std::size_t>(i * n + idx)];
    // Normalization: the largest magnitude of the shape to 1 (positive)
    const auto shape = [&](int r, int f) {
        double w = 0.0;
        for (int i = 0; i < nb; ++i) w += fm.coefficients[static_cast<std::size_t>(f * nb + i)] * o.table[static_cast<std::size_t>(r * nb + i)];
        return w;
    };
    double largest = 0.0, sign = 1.0;
    for (int f = 0; f < fz; ++f)
        for (int r = 0; r <= 200; ++r)
        {
            const double w = shape(r, f);
            if (std::abs(w) > largest)
            {
                largest = std::abs(w);
                sign = w < 0.0 ? -1.0 : 1.0;
            }
        }
    for (double& x : fm.coefficients) x *= sign / std::max(largest, 1e-300);
    // the order n: sign changes in r on the stronger membrane, + 1
    int stronger = 0;
    double best = 0.0;
    for (int f = 0; f < fz; ++f)
    {
        double e = 0.0;
        for (int i = 0; i < nb; ++i) e += std::pow(fm.coefficients[static_cast<std::size_t>(f * nb + i)], 2);
        if (e > best)
        {
            best = e;
            stronger = f;
        }
    }
    int changes = 0;
    double before = shape(0, stronger);
    for (int r = 1; r < 200; ++r)
    {
        const double w = shape(r, stronger);
        if (std::abs(w) > 1e-6)
        {
            if ((w < 0.0) != (before < 0.0)) ++changes;
            before = w;
        }
    }
    fm.n = changes + 1;
    const auto quad = [&](const std::vector<double>& mat) {
        double sum = 0.0;
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) sum += fm.coefficients[static_cast<std::size_t>(i)] * mat[static_cast<std::size_t>(i * n + j)] * fm.coefficients[static_cast<std::size_t>(j)];
        return sum;
    };
    fm.massKg = quad(mges);
    const double sigma = (quad(o.cc) + quad(rges)) / (2.0 * fm.massKg);
    fm.t60S = std::log(1000.0) / std::max(sigma, 1e-6);
    // the far-field strength at 45°: Σ coefficient·W(k₀·sin 45°) over both membranes (both radiate outward)
    double s45 = 0.0;
    for (int f = 0; f < fz; ++f)
        for (int i = 0; i < nb; ++i)
            s45 += fm.coefficients[static_cast<std::size_t>(f * nb + i)] *
                   hankel(m, o.zeros[static_cast<std::size_t>(f)][static_cast<std::size_t>(i)], membranes[static_cast<std::size_t>(f)].radiusM, omega / kC * std::sqrt(0.5));
    fm.radiation = at * s45;
    return fm;
}

int basisUpTo(const std::vector<Fell>& membranes, int m, double hz, int maximum)
{
    int nb = 0;
    for (std::size_t f = 0; f < std::min<std::size_t>(2, membranes.size()); ++f)
    {
        const double c = std::sqrt(membranes[f].tensionNm / membranes[f].densityKgM2);
        int k = 0;
        while (k < maximum && besselNull(m, k + 1) / (2.0 * kPi * membranes[f].radiusM) * c < hz) ++k;
        nb = std::max(nb, k);
    }
    return nb;
}

}  // namespace

std::vector<FellMode> membraneModes(const std::vector<Fell>& membranes, const Kettle& kettle, double toHz, double airToHz, int basis)
{
    std::vector<FellMode> out;
    if (membranes.empty()) return out;
    for (int m = 0;; ++m)
    {
        const int nbLarge = basisUpTo(membranes, m, 1.3 * toHz, basis);
        if (nbLarge == 0) break;
        // lower range (without air below `airToHz`): small basis with air, iterated per mode
        const int nbSmall = std::min(basis, std::max(4, basisUpTo(membranes, m, 1.3 * airToHz, basis) + 3));
        const Order smaller = buildOrder(membranes, kettle, m, nbSmall);
        const SymmetricDecomposition z0 = generalized(smaller.n, smaller.kk, smaller.mm);
        for (int idx = 0; idx < smaller.n && !z0.values.empty(); ++idx)
        {
            const double omega = std::sqrt(std::max(0.0, z0.values[static_cast<std::size_t>(idx)]));
            if (omega / (2.0 * kPi) >= airToHz) break;
            FellMode fm = valuesFrom(membranes, smaller, idx, true, omega, z0);
            if (fm.hz > 0.0 && fm.hz <= toHz) out.push_back(fm);
        }
        // upper range: large basis without air mass (radiation only from the shape, internal damping)
        if (airToHz < toHz)
        {
            const Order large = buildOrder(membranes, kettle, m, std::max(nbLarge + 2, 4));
            const SymmetricDecomposition zg = generalized(large.n, large.kk, large.mm);
            for (int idx = 0; idx < large.n && !zg.values.empty(); ++idx)
            {
                const double omega = std::sqrt(std::max(0.0, zg.values[static_cast<std::size_t>(idx)]));
                const double hz = omega / (2.0 * kPi);
                if (hz < airToHz) continue;
                if (hz > toHz) break;
                out.push_back(valuesFrom(membranes, large, idx, false, omega, zg));
            }
        }
    }
    std::sort(out.begin(), out.end(), [](const FellMode& x, const FellMode& y) { return x.hz < y.hz; });
    return out;
}

double shapeAt(const FellMode& mode, double rRel, int fell)
{
    const int nb = static_cast<int>(mode.coefficients.size()) / std::max(1, mode.membranes);
    double w = 0.0;
    for (int i = 0; i < nb && i < static_cast<int>(mode.zeros.size()); ++i)
        w += mode.coefficients[static_cast<std::size_t>(fell * nb + i)] * jm(mode.m, mode.zeros[static_cast<std::size_t>(i)] * rRel);
    return w;
}

}  // namespace lumi::core_models
