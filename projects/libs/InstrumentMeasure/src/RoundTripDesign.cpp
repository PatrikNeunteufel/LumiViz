/**
 * @file RoundTripDesign.cpp
 * @brief The design of the round-trip filter (UL3 a, UL3-1 a, ZK1 a; 34k-7c) — see header
 */
#include "InstrumentMeasure/RoundTripDesign.hpp"

#include "InstrumentMeasure/Cancellation.hpp"
#include "InstrumentCore/EigenDecomposition.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/LevenbergMarquardt.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <functional>
#include <numbers>
#include <numeric>
#include <stdexcept>

namespace lumi::measure::roundtrip
{

namespace
{
namespace ku = core_models::roundtrip;
using cplx = std::complex<double>;
using Vec = std::vector<double>;
constexpr double kPi = std::numbers::pi;
constexpr double kKf = 1200.0 / std::numbers::ln2;
constexpr std::size_t kGrid = 39999;     // 1 … 20 000 Hz in 0,5 Hz
// cepstrum of the target response (bank_voll.py NFFT 2^16 at 48 kHz) — the same resolution in Hz at every sample rate
// (SU1 a)
std::size_t nfftFor(double rate) { return (std::size_t{1} << 16) * static_cast<std::size_t>(std::llround(rate / 48000.0)); }
constexpr std::size_t kConstraints = 4097;  // weg2.py WG
constexpr std::size_t kCheckGrid = (1u << 16) + 1;  // bank_voll.py WD

// ------------------------------------------------------------------ grid
const Vec& gridF()
{
    static const Vec f = [] {
        Vec v(kGrid);
        for (std::size_t i = 0; i < kGrid; ++i) v[i] = 1.0 + 0.5 * static_cast<double>(i);
        return v;
    }();
    return f;
}

// since 0.7.0 in `InstrumentModels/common/RoundTrip` (the core uses it at runtime)
using ku::omegaOf;
using ku::sigmoid;
using ku::delayOf;
using ku::kLogitLimit;

// np.interp: xp ascending (non-decreasing), outside the range the edge value
double interp(double x, const Vec& xp, const Vec& fp)
{
    if (x <= xp.front()) return fp.front();
    if (x >= xp.back()) return fp.back();
    const auto it = std::upper_bound(xp.begin(), xp.end(), x);
    const std::size_t j = static_cast<std::size_t>(it - xp.begin()) - 1;
    const double d = xp[j + 1] - xp[j];
    return d == 0.0 ? fp[j + 1] : fp[j] + (x - xp[j]) * (fp[j + 1] - fp[j]) / d;
}

// on the uniform grid F (faster than searching)
double interpF(double hz, const Vec& fp)
{
    const double t = (hz - 1.0) / 0.5;
    if (t <= 0.0) return fp.front();
    if (t >= static_cast<double>(kGrid - 1)) return fp.back();
    const auto j = static_cast<std::size_t>(t);
    const double u = t - static_cast<double>(j);
    return fp[j] + u * (fp[j + 1] - fp[j]);
}

// np.gradient with equal spacing h
Vec gradient(const Vec& y, double h)
{
    const std::size_t n = y.size();
    Vec g(n, 0.0);
    if (n < 2) return g;
    g[0] = (y[1] - y[0]) / h;
    g[n - 1] = (y[n - 1] - y[n - 2]) / h;
    for (std::size_t i = 1; i + 1 < n; ++i) g[i] = (y[i + 1] - y[i - 1]) / (2.0 * h);
    return g;
}

// `delayOf` (−unwrap(angle(h))) and `sigmoid` with the limit ±40 (like np.clip in the original; the logit parameters of the
// chain are held at it during the fit, TK2 a) are in `InstrumentModels/common/RoundTrip`.

// ------------------------------------------------------------------ pchip (scipy PchipInterpolator)
struct Pchip
{
    Vec x, y, d;
    Pchip(Vec xs, Vec ys) : x(std::move(xs)), y(std::move(ys)), d(x.size(), 0.0)
    {
        const std::size_t n = x.size();
        if (n < 2) return;
        Vec h(n - 1), m(n - 1);
        for (std::size_t k = 0; k + 1 < n; ++k)
        {
            h[k] = x[k + 1] - x[k];
            m[k] = (y[k + 1] - y[k]) / h[k];
        }
        if (n == 2)
        {
            d[0] = d[1] = m[0];
            return;
        }
        for (std::size_t k = 1; k + 1 < n; ++k)
        {
            if (m[k - 1] * m[k] <= 0.0) continue;
            const double w1 = 2.0 * h[k] + h[k - 1], w2 = h[k] + 2.0 * h[k - 1];
            d[k] = (w1 + w2) / (w1 / m[k - 1] + w2 / m[k]);
        }
        auto rim = [](double h0, double h1, double m0, double m1) {
            double dd = ((2.0 * h0 + h1) * m0 - h0 * m1) / (h0 + h1);
            const auto sg = [](double v) { return (v > 0.0) - (v < 0.0); };
            if (sg(dd) != sg(m0)) dd = 0.0;
            else if (sg(m0) != sg(m1) && std::abs(dd) > 3.0 * std::abs(m0)) dd = 3.0 * m0;
            return dd;
        };
        d[0] = rim(h[0], h[1], m[0], m[1]);
        d[n - 1] = rim(h[n - 2], h[n - 3], m[n - 2], m[n - 3]);
    }
    double operator()(double t) const
    {
        const auto it = std::upper_bound(x.begin(), x.end(), t);
        std::size_t k = it == x.begin() ? 0 : static_cast<std::size_t>(it - x.begin()) - 1;
        k = std::min(k, x.size() - 2);
        const double h = x[k + 1] - x[k], s = (t - x[k]) / h;
        const double h00 = (1 + 2 * s) * (1 - s) * (1 - s), h10 = s * (1 - s) * (1 - s), h01 = s * s * (3 - 2 * s),
                     h11 = s * s * (s - 1);
        return h00 * y[k] + h10 * h * d[k] + h01 * y[k + 1] + h11 * h * d[k + 1];
    }
};

// ------------------------------------------------------------------ linear algebra (small)
// since InstrumentMeasure 0.8.0 in `InstrumentCore/LeastSquares` 0.10.0 (Householder QR, least squares, NNLS; the core
// uses it at runtime)
using core_models::Qr;
using core_models::leastSquares;
using core_models::nnls;

// the roots of a polynomial, c[0] for the highest power (np.roots; leading zeros removed)
std::vector<cplx> roots(Vec c)
{
    while (!c.empty() && c.front() == 0.0) c.erase(c.begin());
    std::size_t zeros = 0;
    while (!c.empty() && c.back() == 0.0)
    {
        c.pop_back();
        ++zeros;
    }
    std::vector<cplx> w(zeros, 0.0);
    const int n = static_cast<int>(c.size()) - 1;
    if (n < 1) return w;
    if (n > core_models::kSmallMatrixMax) throw std::runtime_error("polynomial degree above the limit of the eigen solver");
    core_models::SmallMatrix a(n);
    for (int j = 0; j < n; ++j) a(0, j) = -c[static_cast<std::size_t>(j) + 1] / c[0];
    for (int i = 1; i < n; ++i) a(i, i - 1) = 1.0;
    const core_models::EigenDecomposition z = core_models::decomposeSmall(a);
    w.insert(w.end(), z.values.begin(), z.values.end());
    return w;
}

// np.poly: coefficients from the roots (leading 1), taken as real
Vec polyFrom(const std::vector<cplx>& w)
{
    std::vector<cplx> p{1.0};
    for (const cplx& r : w)
    {
        std::vector<cplx> q(p.size() + 1, 0.0);
        for (std::size_t k = 0; k < p.size(); ++k)
        {
            q[k] += p[k];
            q[k + 1] -= r * p[k];
        }
        p = std::move(q);
    }
    Vec out(p.size());
    for (std::size_t k = 0; k < p.size(); ++k) out[k] = p[k].real();
    return out;
}

// ------------------------------------------------------------------ target and partials
struct Target
{
    Vec magnitude, delay;
};

Target targetOf(const StringValues& s, double length)
{
    const Vec& F = gridF();
    Target z{Vec(kGrid), Vec(kGrid)};
    for (std::size_t i = 0; i < kGrid; ++i)
    {
        const ku::RoundTripValue u = ku::roundTripOfString(s, length, F[i]);
        z.magnitude[i] = u.magnitude;
        z.delay[i] = u.delay;
    }
    return z;
}

struct Partials
{
    Vec hz, sigma;
};

Partials partialsOf(const Vec& magnitude, const Vec& delay)
{
    const Vec& F = gridF();
    Partials t;
    const int n = static_cast<int>(std::floor(delay.back() / (2.0 * kPi)));
    const Vec tau = gradient(delay, 2.0 * kPi * 0.5);
    for (int k = 1; k <= n; ++k)
    {
        const double f = interp(2.0 * kPi * k, delay, F);
        t.hz.push_back(f);
        t.sigma.push_back(-std::log(interpF(f, magnitude)) / interpF(f, tau));
    }
    return t;
}

// ------------------------------------------------------------------ loss (UL3 a)
struct Specification
{
    double rate = 0.0;
    Vec fk, g;
    std::vector<cplx> hd;
};

Specification specificationOf(const Vec& magnitude, const Partials& tt, double rate)
{
    const Vec& F = gridF();
    const std::size_t kNfft = nfftFor(rate);
    Specification v;
    v.rate = rate;
    for (double f : tt.hz)
        if (f < 0.45 * rate) v.fk.push_back(f);
    const double f0 = tt.hz.front();
    for (double f : v.fk)
    {
        double g = std::min(interp(f, F, magnitude), 1.0 - 1e-12);
        const double tau = -1.0 / (f0 * std::log(g));  // without smoothing: g stays (up to rounding)
        g = std::exp(-1.0 / (f0 * tau));
        v.g.push_back(g);
    }
    // magnitude on 0 … fs/2 (NFFT/2 + 1 positions), minimum phase through the cepstrum
    const std::size_t nh = kNfft / 2 + 1;
    std::vector<cplx> spectrum(nh);
    Vec gu(nh);
    std::optional<Pchip> ip;
    if (v.fk.size() >= 2) ip.emplace(v.fk, v.g);
    for (std::size_t i = 0; i < nh; ++i)
    {
        const double fu = static_cast<double>(i) * (rate / 2.0) / static_cast<double>(nh - 1);
        double w = fu < v.fk.front() ? v.g.front() : (fu > v.fk.back() ? v.g.back() : (ip ? (*ip)(fu) : v.g.front()));
        gu[i] = std::max(w, 1e-6);
        spectrum[i] = std::log(gu[i]);
    }
    const core_models::Fft& fft = core_models::fft();
    Vec c(kNfft);
    fft.backward(spectrum, c);
    for (std::size_t i = 1; i < kNfft / 2; ++i) c[i] *= 2.0;
    for (std::size_t i = kNfft / 2 + 1; i < kNfft; ++i) c[i] = 0.0;
    fft.forward(c, spectrum);
    // phase: unwrap(angle(exp(X))) = Im X, unwrapped
    std::vector<cplx> e(nh);
    for (std::size_t i = 0; i < nh; ++i) e[i] = std::exp(spectrum[i]);
    Vec ph = delayOf(e);
    for (double& p : ph) p = -p;
    Vec fu(nh);
    for (std::size_t i = 0; i < nh; ++i) fu[i] = static_cast<double>(i) * (rate / 2.0) / static_cast<double>(nh - 1);
    for (std::size_t k = 0; k < v.fk.size(); ++k) v.hd.push_back(v.g[k] * std::polar(1.0, interp(v.fk[k], fu, ph)));
    return v;
}

Vec weightRel(const Vec& g)
{
    Vec w(g.size());
    double mx = 0.0;
    for (std::size_t k = 0; k < g.size(); ++k)
    {
        const double l = g[k] * std::log(g[k]);
        w[k] = 1.0 / (l * l);
        mx = std::max(mx, w[k]);
    }
    for (double& x : w) x = std::sqrt(x / mx);
    return w;
}

void denominator(const Specification& v, int N, Vec& b, Vec& a)
{
    const Vec sw = weightRel(v.g);
    const std::size_t K = v.fk.size(), n = static_cast<std::size_t>(2 * N + 1);
    Matrix M(2 * K, n);
    Vec rr(2 * K);
    for (std::size_t k = 0; k < K; ++k)
    {
        const double x = omegaOf(v.fk[k], v.rate);
        for (int j = 0; j <= N; ++j)
        {
            const cplx e = std::polar(sw[k], -x * j);
            M(k, static_cast<std::size_t>(j)) = e.real();
            M(K + k, static_cast<std::size_t>(j)) = e.imag();
            if (j >= 1)
            {
                const cplx h = -v.hd[k] * e;
                M(k, static_cast<std::size_t>(N + j)) = h.real();
                M(K + k, static_cast<std::size_t>(N + j)) = h.imag();
            }
        }
        rr[k] = (v.hd[k] * sw[k]).real();
        rr[K + k] = (v.hd[k] * sw[k]).imag();
    }
    const Vec p = leastSquares(M, rr);
    b.assign(p.begin(), p.begin() + N + 1);
    a.assign(1, 1.0);
    a.insert(a.end(), p.begin() + N + 1, p.end());
    std::vector<cplx> r = roots(a);
    bool out = false;
    double part = 1.0;
    for (cplx& z : r)
        if (std::abs(z) >= 1.0)
        {
            out = true;
            part *= std::abs(z);
            z = 1.0 / std::conj(z);
        }
    if (out)
    {
        for (double& x : b) x /= part;
        a = polyFrom(r);
    }
}

// LSI → LDP → NNLS (weg2.py lsi): min ||E x − f|| with G x ≥ h
Vec lsi(const Matrix& E, const Vec& f, const Matrix& G, const Vec& h)
{
    const std::size_t n = E.columns;
    const Qr qr(E);
    Vec f1 = f;
    qr.qtTimes(f1);
    f1.resize(n);
    // Ri = R⁻¹ column by column
    Matrix Ri(n, n);
    for (std::size_t j = 0; j < n; ++j)
    {
        Vec e(n, 0.0);
        e[j] = 1.0;
        const Vec s = qr.back(e);
        for (std::size_t i = 0; i < n; ++i) Ri(i, j) = s[i];
    }
    const std::size_t m = G.rows;
    Matrix Em(n + 1, m);
    for (std::size_t r = 0; r < m; ++r)
    {
        double gf = 0.0;
        for (std::size_t j = 0; j < n; ++j)
        {
            double s = 0.0;
            for (std::size_t k = 0; k < n; ++k) s += G(r, k) * Ri(k, j);
            Em(j, r) = s;
            gf += s * f1[j];
        }
        Em(n, r) = h[r] - gf;
    }
    // every column (one constraint) scaled to length 1: the NNLS has the same solution up to the factor per column, but the
    // bound and the choice of the next column then measure all constraints equally (S220: divided by |A|² the columns on harp
    // T104 were orders of magnitude apart, and the solution violated the constraint by −234)
    Vec length(m, 1.0);
    for (std::size_t r = 0; r < m; ++r)
    {
        double s = 0.0;
        for (std::size_t i = 0; i <= n; ++i) s += Em(i, r) * Em(i, r);
        if (s > 0.0)
        {
            length[r] = std::sqrt(s);
            for (std::size_t i = 0; i <= n; ++i) Em(i, r) /= length[r];
        }
    }
    Vec fv(n + 1, 0.0);
    fv[n] = 1.0;
    const Vec u = nnls(Em, fv, &length);
    Vec rv(n + 1, 0.0);
    for (std::size_t i = 0; i <= n; ++i)
    {
        double s = -fv[i];
        for (std::size_t r = 0; r < m; ++r) s += Em(i, r) * u[r];
        rv[i] = s;
    }
    double nrm = 0.0;
    for (double x : rv) nrm += x * x;
    if (std::sqrt(nrm) < 1e-12) throw std::runtime_error("constraints incompatible");
    Vec z(n);
    for (std::size_t j = 0; j < n; ++j) z[j] = -rv[j] / rv[n] + f1[j];
    Vec x(n, 0.0);
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j) x[i] += Ri(i, j) * z[j];
    return x;
}

Vec spectralFactor(const Vec& r)
{
    const std::size_t N = r.size() - 1;
    Vec c;
    for (std::size_t k = N + 1; k-- > 0;) c.push_back(r[k]);
    for (std::size_t k = 1; k <= N; ++k) c.push_back(r[k]);
    std::vector<cplx> w = roots(c);
    // Roots on the unit circle: a double zero of R (R touches 0) splits in the computation into two roots on
    // the circle with slightly different angles; per pair one root with the mean angle (S220). The others as in
    // weg2.py: the N smallest magnitudes.
    constexpr double kCircle = 1e-5;
    std::vector<cplx> inner, circle;
    for (const cplx& x : w)
    {
        if (std::abs(std::abs(x) - 1.0) <= kCircle) circle.push_back(x);
        else if (std::abs(x) < 1.0) inner.push_back(x);
    }
    if (!circle.empty() && circle.size() % 2 == 0 && inner.size() + circle.size() / 2 == N)
    {
        // per root the nearest one still free (chord, hence also across ±π); the center placed on the circle
        w = inner;
        std::vector<bool> free(circle.size(), true);
        for (std::size_t i = 0; i < circle.size(); ++i)
        {
            if (!free[i]) continue;
            free[i] = false;
            std::size_t jb = i;
            double db = std::numeric_limits<double>::infinity();
            for (std::size_t j = 0; j < circle.size(); ++j)
                if (free[j] && std::abs(circle[j] - circle[i]) < db)
                {
                    db = std::abs(circle[j] - circle[i]);
                    jb = j;
                }
            free[jb] = false;
            const cplx center = 0.5 * (circle[i] + circle[jb]);
            w.push_back(std::abs(center) > 0.0 ? center / std::abs(center) : circle[i]);
        }
    }
    else
    {
        std::sort(w.begin(), w.end(), [](const cplx& x, const cplx& y) { return std::abs(x) < std::abs(y); });
        w.resize(N);
    }
    Vec b = polyFrom(w);
    double best = -std::numeric_limits<double>::infinity(), wj = 0.0;
    for (std::size_t i = 0; i < kConstraints; ++i)
    {
        const double om = kPi * static_cast<double>(i) / static_cast<double>(kConstraints - 1);
        double R = r[0];
        for (std::size_t k = 1; k <= N; ++k) R += 2.0 * std::cos(om * static_cast<double>(k)) * r[k];
        if (std::abs(R) > best)
        {
            best = std::abs(R);
            wj = om;
        }
    }
    double Rj = r[0];
    for (std::size_t k = 1; k <= N; ++k) Rj += 2.0 * std::cos(wj * static_cast<double>(k)) * r[k];
    cplx Bj = 0.0;
    for (std::size_t k = 0; k < b.size(); ++k) Bj += b[k] * std::polar(1.0, -wj * static_cast<double>(k));
    const double s = std::sqrt(Rj) / std::abs(Bj);
    for (double& x : b) x *= s;
    return b;
}

Vec numeratorPassive(const Specification& v, const Vec& a, int N)
{
    const double eps = 1e-7, delta = 1e-9;
    const std::size_t K = v.fk.size(), n = static_cast<std::size_t>(N + 1);
    const Vec sw0 = weightRel(v.g);
    auto magnitudeA2 = [&](double x) {
        cplx s = 0.0;
        for (std::size_t j = 0; j < a.size(); ++j) s += a[j] * std::polar(1.0, -x * static_cast<double>(j));
        return std::norm(s);
    };
    Matrix E(K, n);
    Vec f(K);
    for (std::size_t k = 0; k < K; ++k)
    {
        const double x = omegaOf(v.fk[k], v.rate);
        const double sw = sw0[k] / (2.0 * v.g[k]);
        const double ak2 = magnitudeA2(x);
        for (std::size_t j = 0; j < n; ++j) E(k, j) = (j == 0 ? 1.0 : 2.0) * std::cos(x * static_cast<double>(j)) / ak2 * sw;
        f[k] = v.g[k] * v.g[k] * sw;
    }
    // Positions of the constraint: the grid of weg2.py, plus, in the exchange, every position where the solution
    // violates it between the grid points (S220, harp T104: a pole with radius 0.998 at 2.80 rad — R became negative
    // between two
    // grid points, and the spectral factor then depended on rounding: |H| 1.00001 / 1.024 from the same R in Python,
    // 17 in C++)
    Vec positions(kConstraints);
    for (std::size_t i = 0; i < kConstraints; ++i) positions[i] = kPi * static_cast<double>(i) / static_cast<double>(kConstraints - 1);
    auto Rvon = [&](const Vec& r, double om) {
        double R = r[0];
        for (std::size_t k = 1; k < r.size(); ++k) R += 2.0 * std::cos(om * static_cast<double>(k)) * r[k];
        return R;
    };
    Vec r;
    for (int round = 0; round < 10; ++round)
    {
        checkCancel();
        const std::size_t m = positions.size();
        Matrix G(2 * m, n);
        Vec h(2 * m);
        for (std::size_t i = 0; i < m; ++i)
        {
            // δ |A|² ≤ R ≤ (1 − ε) |A|², every row divided by |A|² (the same feasible set as weg2.py): the LSI
            // then measures the violation in the ratio |H|², not absolutely — at a pole near z = 1 (|A(1)|² around 10⁻⁹,
            // lute course 1.1 fret 12) an absolute 7·10⁻¹² otherwise gave |H| = 1.0028 (S220)
            const double ag2 = magnitudeA2(positions[i]);
            for (std::size_t j = 0; j < n; ++j)
            {
                const double cg = (j == 0 ? 1.0 : 2.0) * std::cos(positions[i] * static_cast<double>(j)) / ag2;
                G(i, j) = cg;
                G(m + i, j) = -cg;
            }
            h[i] = delta;
            h[m + i] = -(1.0 - eps);
        }
        r = lsi(E, f, G, h);
        // Exchange: search the check grid for the local violations (ratio R / |A|² above 1 − ε/2 or below δ/2)
        const double step = kPi / static_cast<double>(kCheckGrid - 1);
        Vec q(kCheckGrid);
        for (std::size_t i = 0; i < kCheckGrid; ++i)
        {
            const double om = step * static_cast<double>(i);
            q[i] = Rvon(r, om) / magnitudeA2(om);
        }
        bool fresh = false;
        for (std::size_t i = 0; i < kCheckGrid; ++i)
        {
            const double l = i > 0 ? q[i - 1] : q[i], rr = i + 1 < kCheckGrid ? q[i + 1] : q[i];
            const bool top = q[i] > 1.0 - 0.5 * eps && q[i] >= l && q[i] >= rr;
            const bool bottom = q[i] < 0.5 * delta && q[i] <= l && q[i] <= rr;
            if (top || bottom)
            {
                positions.push_back(step * static_cast<double>(i));
                fresh = true;
            }
        }
        if (!fresh) break;
    }
    return spectralFactor(r);
}

// the loss of one position (VF1 a) — located after `trf`
bool lossDesign(const Vec& magnitude, const Partials& tt, double rate, ku::Loss& v);

// ------------------------------------------------------------------ one position
struct Position
{
    double rate = core_models::roundtrip::kRate;  // the sample rate of the design
    double placement = 0.0;  // frets
    double x = 0.0;     // placement / frets
    StringValues string;  // for the term at the fundamental (`ku::tuneAtFundamental`)
    double length = 0.0;
    Target target;
    Partials tt;
    Vec fz, wn, n, restN;
    ku::Loss loss;
    Vec lossMagnitude, lossDelay, rest;  // on F
    bool good = false;
};

void setLoss(Position& s)
{
    const Vec& F = gridF();
    std::vector<cplx> hl(kGrid);
    for (std::size_t i = 0; i < kGrid; ++i) hl[i] = s.loss.response(omegaOf(F[i], s.rate));
    s.lossMagnitude.resize(kGrid);
    for (std::size_t i = 0; i < kGrid; ++i) s.lossMagnitude[i] = std::abs(hl[i]);
    s.lossDelay = delayOf(hl);
    s.rest.resize(kGrid);
    for (std::size_t i = 0; i < kGrid; ++i) s.rest[i] = s.target.delay[i] - s.lossDelay[i];
    s.restN.clear();
    for (double f : s.fz) s.restN.push_back(interpF(f, s.rest));
}

// `lossSource`: nullptr = design it; otherwise the loss from the tied table
Position positionOf(const StringValues& sa, double scaleLength, double u, int frets, const StringTable* lossSource, double rate)
{
    Position s;
    s.rate = rate;
    s.placement = u;
    s.x = u / frets;
    s.string = sa;
    s.length = scaleLength * std::exp2(-u / 12.0);
    s.target = targetOf(sa, s.length);
    s.tt = partialsOf(s.target.magnitude, s.target.delay);
    if (s.tt.hz.empty()) return s;
    for (std::size_t k = 0; k < s.tt.hz.size(); ++k)
    {
        const double f = s.tt.hz[k], sg = s.tt.sigma[k];
        if (!(f < 0.45 * rate)) continue;
        if (sg <= kLimitDecay || (sg <= kExtra * kLimitDecay && f <= 19500.0)) s.fz.push_back(f);
    }
    for (std::size_t k = 0; k < s.fz.size(); ++k)
    {
        s.wn.push_back(omegaOf(s.fz[k], rate));
        s.n.push_back(static_cast<double>(k + 1));
    }
    if (lossSource == nullptr)
    {
        if (!lossDesign(s.target.magnitude, s.tt, rate, s.loss)) return s;
    }
    else
        s.loss = lossSource->lossAt(u);
    setLoss(s);
    s.good = !s.fz.empty();
    return s;
}

// ------------------------------------------------------------------ Abel & Smith on the residual phase (umlauf_umfang.py)
void abelSmith(const Vec& rest, double fd, double rate, Vec& alpha, Vec& cc, double beta = 0.85)
{
    checkCancel();
    const Vec& F = gridF();
    alpha.clear();
    cc.clear();
    const double wd = omegaOf(fd, rate);
    const double rd = interpF(fd, rest);
    Vec W(kGrid);
    for (std::size_t i = 0; i < kGrid; ++i) W[i] = omegaOf(F[i], rate);
    const Vec tau = gradient(rest, W[1] - W[0]);
    const double mu0 = interpF(fd, tau);
    const int nap = static_cast<int>(std::floor((rd - mu0 * wd) / (2.0 * kPi)));
    if (nap < 1) return;
    const double mu = (rd - 2.0 * kPi * nap) / wd;
    Vec psi, wm;
    double run = -std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < kGrid && F[i] <= fd; ++i)
    {
        run = std::max(run, rest[i] - mu * W[i]);
        psi.push_back(run);
        wm.push_back(W[i]);
    }
    Vec theta;
    for (int k = 1; k <= nap; ++k) theta.push_back(interp(kPi * (2 * k - 1), psi, wm));
    for (std::size_t k = 0; k < theta.size(); ++k)
    {
        const double delta = (theta[k] - (k == 0 ? -theta[0] : theta[k - 1])) / 2.0;
        const double eta = (1.0 - beta * std::cos(delta)) / (1.0 - beta);
        alpha.push_back(std::sqrt(eta * eta - 1.0) - eta);
        cc.push_back(std::cos(theta[k]));
    }
}

int abelSmithCount(const Position& s)
{
    Vec al, cc;
    abelSmith(s.rest, std::min(s.fz.back() * 1.02, 19500.0), s.rate, al, cc);
    return static_cast<int>(al.size());
}

void startFrom(const Vec& rest, double fd, double rate, int M, Vec& r, Vec& th)
{
    Vec al, cc;
    abelSmith(rest, fd, rate, al, cc);
    r.clear();
    th.clear();
    for (std::size_t k = 0; k < al.size(); ++k)
    {
        r.push_back(-al[k]);
        th.push_back(std::acos(std::clamp(cc[k], -1.0, 1.0)));
    }
    for (int k = 0; static_cast<int>(r.size()) < M; ++k)
    {
        r.push_back(0.45);
        th.push_back(0.02 + 0.03 * k);
    }
    r.resize(static_cast<std::size_t>(M));
    th.resize(static_cast<std::size_t>(M));
    for (int k = 0; k < M; ++k)
    {
        r[static_cast<std::size_t>(k)] = std::clamp(r[static_cast<std::size_t>(k)], 0.02, kRadiusMax - 1e-3);
        th[static_cast<std::size_t>(k)] = std::clamp(th[static_cast<std::size_t>(k)], 1e-3, kPi - 1e-3);
    }
}

// ------------------------------------------------------------------ rating at one position (gs.werte)
struct Values
{
    Rating rating;
    RoundTripFilter filter;
};

std::optional<Values> valuesAt(const Position& s, const std::vector<Biquad>& chain, int order)
{
    const Vec& F = gridF();
    Vec kv(kGrid);
    for (std::size_t i = 0; i < kGrid; ++i) kv[i] = ku::chainDelay(chain, omegaOf(F[i], s.rate));
    Values w;
    w.filter.rate = s.rate;
    w.filter.termOrder = order;
    w.filter.chain = chain;
    w.filter.loss = s.loss;
    // the term at the fundamental, as the core tunes it at runtime (0.7.0: one calculation for both; the same numbers as
    // before interpF(f1, rest) − interpF(f1, kv) with f1 the first partial of the target)
    if (!ku::tuneAtFundamental(w.filter, s.string, s.length)) return std::nullopt;
    // delay of the model on F: loss + chain + term + N ω
    const Vec on = ku::thiranDenominator(w.filter.termDelay, order);
    const Vec bn(on.rbegin(), on.rend());
    std::vector<cplx> hf(kGrid);
    for (std::size_t i = 0; i < kGrid; ++i) hf[i] = ku::response(bn, on, omegaOf(F[i], s.rate));
    const Vec gv = delayOf(hf);
    // Partials are read where the phase grows. Above the last counting partial it may fall (S314, cello G: a zero of the loss
    // next to the unit circle at 17 kHz, where one round trip loses more than 100 dB); the reading ends there.
    std::size_t counting = 0;  // number of partials up to the last one that counts
    for (std::size_t k = 0; k < s.tt.hz.size(); ++k)
        if (s.tt.sigma[k] <= kLimitDecay) counting = k + 1;
    const double mustGrowTo = counting > 0 ? s.tt.hz[counting - 1] : F.back();
    Vec phm(kGrid);
    bool cut = false;
    for (std::size_t i = 0; i < kGrid; ++i)
    {
        phm[i] = cut ? phm[i - 1] : s.lossDelay[i] + kv[i] + gv[i] + omegaOf(F[i], s.rate) * w.filter.delayWhole;
        if (!cut && i > 0 && phm[i] <= phm[i - 1])
        {
            if (F[i] <= mustGrowTo) return std::nullopt;
            cut = true;
            phm[i] = phm[i - 1];
        }
    }
    const Partials tm = partialsOf(s.lossMagnitude, phm);
    const std::size_t n = std::min(s.tt.hz.size(), tm.hz.size());
    if (cut && n < counting) return std::nullopt;
    Rating& b = w.rating;
    b.evaluable = n > 0;
    b.centLargest = 0.0;
    b.decayLargest = 0.0;
    for (std::size_t k = 0; k < n; ++k)
    {
        const double c = 1200.0 * std::log2(tm.hz[k] / s.tt.hz[k]);
        const double p = 100.0 * (tm.sigma[k] / s.tt.sigma[k] - 1.0);
        if (k == 0) b.fundamentalCent = c;
        if (!(s.tt.sigma[k] <= kLimitDecay)) continue;
        ++b.counting;
        b.centLargest = std::max(b.centLargest, std::abs(c));
        b.decayLargest = std::max(b.decayLargest, std::abs(p));
        if (p >= kDecayLowerLimit && p <= kDecayUpperLimit) ++b.withinThreshold;
    }
    return w;
}

// ------------------------------------------------------------------ random numbers (own generator, not numpy)
struct Random
{
    std::uint64_t z;
    explicit Random(std::uint64_t s) : z(s) {}
    double same()
    {
        z += 0x9E3779B97F4A7C15ull;
        std::uint64_t x = z;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
        x ^= x >> 31;
        return (static_cast<double>(x >> 11) + 0.5) / 9007199254740992.0;
    }
    double normal(double mu, double sigma)
    {
        const double u1 = same(), u2 = same();
        return mu + sigma * std::sqrt(-2.0 * std::log(u1)) * std::cos(2.0 * kPi * u2);
    }
};

// ------------------------------------------------------------------ trf like scipy `least_squares` (S220)
// The probes compute with `least_squares(method="trf", x_scale="jac")`; an LM of our own found other local minima from the
// same starts (harpsichord T89, M 8: four biquads at the edge θ = 0, 9.4 cents instead of 0.004). Hence the same path here:
// trust region through the SVD (`solve_lsq_trust_region`), without limits `trf_no_bounds`, with limits `trf_bounds`
// (scaling after Coleman & Li, step reflected at the bound). ftol = xtol = gtol = 10⁻⁸.

double point(const Vec& a, const Vec& b)
{
    double s = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) s += a[i] * b[i];
    return s;
}
double norm2(const Vec& a) { return std::sqrt(point(a, a)); }

// one-sided Jacobi method (Hestenes): orthogonalize the columns `c`, the rotations collected in `w` (columns)
void jacobiColumns(std::vector<Vec>& c, std::vector<Vec>& w)
{
    const std::size_t q = c.size();
    w.assign(q, Vec(q, 0.0));
    for (std::size_t j = 0; j < q; ++j) w[j][j] = 1.0;
    for (int sweep = 0; sweep < 80; ++sweep)
    {
        checkCancel();
        bool rotated = false;
        for (std::size_t i = 0; i + 1 < q; ++i)
            for (std::size_t j = i + 1; j < q; ++j)
            {
                const double a = point(c[i], c[i]), b = point(c[j], c[j]), g = point(c[i], c[j]);
                if (g == 0.0 || std::abs(g) <= 1e-15 * std::sqrt(a * b)) continue;
                rotated = true;
                const double zeta = (b - a) / (2.0 * g);
                const double t = (zeta >= 0.0 ? 1.0 : -1.0) / (std::abs(zeta) + std::sqrt(1.0 + zeta * zeta));
                const double cs = 1.0 / std::sqrt(1.0 + t * t), sn = cs * t;
                for (std::size_t k = 0; k < c[i].size(); ++k)
                {
                    const double x = c[i][k], y = c[j][k];
                    c[i][k] = cs * x - sn * y;
                    c[j][k] = sn * x + cs * y;
                }
                for (std::size_t k = 0; k < q; ++k)
                {
                    const double x = w[i][k], y = w[j][k];
                    w[i][k] = cs * x - sn * y;
                    w[j][k] = sn * x + cs * y;
                }
            }
        if (!rotated) break;
    }
}

// thin SVD of A (m × n): singular values descending, V as columns (length n), plus uf = Uᵀ f
struct Svd
{
    Vec s, uf;
    std::vector<Vec> v;
};
Svd svdWith(const Matrix& A, const Vec& f)
{
    const std::size_t m = A.rows, n = A.columns;
    std::vector<Vec> c, w;
    Svd out;
    std::vector<std::pair<double, std::size_t>> ord;
    if (m >= n)
    {
        const Qr qr(A);
        Vec qf = f;
        qr.qtTimes(qf);
        c.assign(n, Vec(n, 0.0));
        for (std::size_t j = 0; j < n; ++j)
            for (std::size_t i = 0; i <= j; ++i) c[j][i] = qr.r(i, j);
        jacobiColumns(c, w);
        for (std::size_t j = 0; j < n; ++j) ord.emplace_back(norm2(c[j]), j);
        std::sort(ord.begin(), ord.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
        for (const auto& [sj, j] : ord)
        {
            out.s.push_back(sj);
            out.v.push_back(w[j]);
            double u = 0.0;
            if (sj > 0.0)
                for (std::size_t i = 0; i < n; ++i) u += c[j][i] / sj * qf[i];
            out.uf.push_back(u);
        }
    }
    else
    {
        // Aᵀ = U' S V'ᵀ  →  A = V' S U'ᵀ: U = V', V = U'
        c.assign(m, Vec(n, 0.0));
        for (std::size_t i = 0; i < m; ++i)
            for (std::size_t j = 0; j < n; ++j) c[i][j] = A(i, j);
        jacobiColumns(c, w);
        for (std::size_t j = 0; j < m; ++j) ord.emplace_back(norm2(c[j]), j);
        std::sort(ord.begin(), ord.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
        for (const auto& [sj, j] : ord)
        {
            out.s.push_back(sj);
            Vec vj(n, 0.0);
            if (sj > 0.0)
                for (std::size_t i = 0; i < n; ++i) vj[i] = c[j][i] / sj;
            out.v.push_back(std::move(vj));
            out.uf.push_back(sj > 0.0 ? point(w[j], f) : 0.0);
        }
    }
    return out;
}

// What a run of the fit is given: the switch for rank loss and the counters (RZ2 a).
struct Run
{
    RankLoss rankLoss = RankLoss::SmallestNorm;
    ComputeEffort* effort = nullptr;
};

using Clock = std::chrono::steady_clock;
double secondsSince(Clock::time_point t0) { return std::chrono::duration<double>(Clock::now() - t0).count(); }

// scipy `solve_lsq_trust_region` (Moré 1977): step in the trust region Δ from the SVD
Vec stepInRegion(std::size_t n, std::size_t m, const Svd& d, double Delta, double& alpha, RankLoss rankLoss)
{
    const std::size_t k = d.s.size();
    Vec suf(k);
    for (std::size_t i = 0; i < k; ++i) suf[i] = d.s[i] * d.uf[i];
    const double eps = std::numeric_limits<double>::epsilon();
    const bool fullRank = m >= n && k > 0 && d.s[k - 1] > eps * static_cast<double>(m) * d.s[0];
    auto fromV = [&](const Vec& coeff) {
        Vec p(n, 0.0);
        for (std::size_t i = 0; i < k; ++i)
            for (std::size_t j = 0; j < n; ++j) p[j] += d.v[i][j] * coeff[i];
        return p;
    };
    if (fullRank)
    {
        Vec kf(k);
        for (std::size_t i = 0; i < k; ++i) kf[i] = -d.uf[i] / d.s[i];
        Vec p = fromV(kf);
        if (norm2(p) <= Delta)
        {
            alpha = 0.0;
            return p;
        }
    }
    auto phi = [&](double al, double& derivative) {
        double pn = 0.0, s3 = 0.0;
        for (std::size_t i = 0; i < k; ++i)
        {
            const double den = d.s[i] * d.s[i] + al;
            pn += (suf[i] / den) * (suf[i] / den);
            s3 += suf[i] * suf[i] / (den * den * den);
        }
        pn = std::sqrt(pn);
        derivative = -s3 / pn;
        return pn - Delta;
    };
    if (!fullRank && rankLoss == RankLoss::SmallestNorm)
    {
        // TK2 a, deviating from scipy: on rank loss (a column of J exactly zero — a logit parameter at its
        // limit) the root of phi lies below 0 if the step of smallest norm is already within the region; scipy then
        // computes with alpha < 0 a step that enlarges the model (S220 harpsichord T73). Here: that smallest-norm step,
        // alpha 0.
        Vec kf(k, 0.0);
        for (std::size_t i = 0; i < k; ++i)
            if (d.s[i] > eps * static_cast<double>(std::max(m, n)) * d.s[0]) kf[i] = -d.uf[i] / d.s[i];
        Vec p = fromV(kf);
        if (norm2(p) <= Delta)
        {
            alpha = 0.0;
            return p;
        }
    }
    double top = norm2(suf) / Delta, bottom = 0.0;
    if (fullRank)
    {
        double from = 0.0;
        const double ph = phi(0.0, from);
        bottom = -ph / from;
    }
    if (!fullRank && alpha == 0.0) alpha = std::max(0.001 * top, std::sqrt(bottom * top));
    for (int it = 0; it < 10; ++it)
    {
        if (alpha < bottom || alpha > top) alpha = std::max(0.001 * top, std::sqrt(bottom * top));
        double from = 0.0;
        const double ph = phi(alpha, from);
        if (ph < 0.0) top = alpha;
        const double ratio = ph / from;
        bottom = std::max(bottom, alpha - ratio);
        alpha -= (ph + Delta) * ratio / Delta;
        if (std::abs(ph) < 0.01 * Delta) break;
    }
    Vec kf(k);
    for (std::size_t i = 0; i < k; ++i) kf[i] = -suf[i] / (d.s[i] * d.s[i] + alpha);
    Vec p = fromV(kf);
    const double pn = norm2(p);
    if (pn > 0.0)
        for (double& x : p) x *= Delta / pn;
    return p;
}

// ½‖J s‖² + ½ sᵀ diag(dg) s + gᵀ s
double quadratic(const Matrix& J, const Vec& g, const Vec& s, const Vec* dg)
{
    double q = 0.0;
    for (std::size_t i = 0; i < J.rows; ++i)
    {
        double t = 0.0;
        for (std::size_t j = 0; j < J.columns; ++j) t += J(i, j) * s[j];
        q += t * t;
    }
    if (dg != nullptr)
        for (std::size_t j = 0; j < s.size(); ++j) q += s[j] * s[j] * (*dg)[j];
    return 0.5 * q + point(g, s);
}

Matrix columnsTimes(const Matrix& J, const Vec& d)
{
    Matrix out = J;
    for (std::size_t i = 0; i < J.rows; ++i)
        for (std::size_t j = 0; j < J.columns; ++j) out(i, j) *= d[j];
    return out;
}

Vec gradientOf(const Matrix& J, const Vec& f)
{
    Vec g(J.columns, 0.0);
    for (std::size_t i = 0; i < J.rows; ++i)
        for (std::size_t j = 0; j < J.columns; ++j) g[j] += J(i, j) * f[i];
    return g;
}

void jacScale(const Matrix& J, Vec& scaleInv, bool first)
{
    Vec s(J.columns, 0.0);
    for (std::size_t i = 0; i < J.rows; ++i)
        for (std::size_t j = 0; j < J.columns; ++j) s[j] += J(i, j) * J(i, j);
    for (std::size_t j = 0; j < s.size(); ++j)
    {
        s[j] = std::sqrt(s[j]);
        if (first) scaleInv[j] = s[j] == 0.0 ? 1.0 : s[j];
        else scaleInv[j] = std::max(s[j], scaleInv[j]);
    }
}

// scipy `update_tr_radius`
double newRadius(double Delta, double actual, double previous, double stepNorm, bool atLimit, double& ratio)
{
    if (previous > 0.0) ratio = actual / previous;
    else if (previous == 0.0 && actual == 0.0) ratio = 1.0;
    else ratio = 0.0;
    if (ratio < 0.25) return 0.25 * stepNorm;
    if (ratio > 0.75 && atLimit) return 2.0 * Delta;
    return Delta;
}

bool doneAfter(double dF, double F, double dxNorm, double xNorm, double ratio)
{
    const bool ftol = dF < 1e-8 * F && ratio > 0.25;
    const bool xtol = dxNorm < 1e-8 * (1e-8 + xNorm);
    return ftol || xtol;
}

// scipy `step_size_to_bound`: smallest step t ≥ 0 to a limit; `matches` holds the sign per coordinate
double stepToLimit(const Vec& x, const Vec& s, const Vec& lb, const Vec& ub, std::vector<int>* matches)
{
    const std::size_t n = x.size();
    Vec st(n, std::numeric_limits<double>::infinity());
    for (std::size_t i = 0; i < n; ++i)
        if (s[i] != 0.0) st[i] = std::max((lb[i] - x[i]) / s[i], (ub[i] - x[i]) / s[i]);
    const double mn = *std::min_element(st.begin(), st.end());
    if (matches != nullptr)
    {
        matches->assign(n, 0);
        for (std::size_t i = 0; i < n; ++i)
            if (st[i] == mn) (*matches)[i] = (s[i] > 0.0) - (s[i] < 0.0);
    }
    return mn;
}

// scipy `minimize_quadratic_1d`
std::pair<double, double> minQuad1(double a, double b, double lo, double hi, double c)
{
    Vec t{lo, hi};
    if (a != 0.0)
    {
        const double e = -0.5 * b / a;
        if (lo < e && e < hi) t.push_back(e);
    }
    double bt = t[0], by = t[0] * (a * t[0] + b) + c;
    for (std::size_t i = 1; i < t.size(); ++i)
    {
        const double y = t[i] * (a * t[i] + b) + c;
        if (y < by)
        {
            by = y;
            bt = t[i];
        }
    }
    return {bt, by};
}

// scipy `least_squares(method="trf", x_scale="jac")`. `logits`: this many leading parameters pass through sigmoid and
// are held at ±kLogitLimit after every accepted step (TK2 a, deviating from scipy) — beyond that they change no
// value, but would let the norm of x grow and thus trigger the xtol termination (S220 harpsichord T73: 10¹²).
// With `RankLoss::LikeScipy` both as in scipy (RZ2 a, only for the cross-check).
Vec trf(const std::function<Vec(const Vec&)>& resRaw, const std::function<Matrix(const Vec&)>& jacRaw, Vec x, const Vec& lb,
        const Vec& ub, int maxNfev, std::size_t logits, const Run& run)
{
    ComputeEffort empty;
    ComputeEffort& aw = run.effort != nullptr ? *run.effort : empty;
    ++aw.fits;
    // the time also when an evaluation throws (the tied design catches this per start)
    struct Stopwatch
    {
        double& target;
        Clock::time_point t0 = Clock::now();
        ~Stopwatch() { target += secondsSince(t0); }
    } stopwatch{aw.secondsFitting};
    const auto res = [&](const Vec& p) {
        const auto t0 = Clock::now();
        Vec out = resRaw(p);
        aw.secondsResiduals += secondsSince(t0);
        ++aw.evaluations;
        return out;
    };
    const auto jac = [&](const Vec& p) {
        const auto t0 = Clock::now();
        Matrix out = jacRaw(p);
        aw.secondsDerivatives += secondsSince(t0);
        ++aw.derivatives;
        return out;
    };
    const auto decompose = [&](const Matrix& A, const Vec& b) {
        const auto t0 = Clock::now();
        Svd out = svdWith(A, b);
        aw.decompositionSeconds += secondsSince(t0);
        ++aw.decompositions;
        return out;
    };
    const std::size_t n = x.size();
    bool limits = false;
    for (std::size_t i = 0; i < n; ++i)
        if (std::isfinite(lb[i]) || std::isfinite(ub[i])) limits = true;
    Vec f = res(x);
    int nfev = 1;
    Matrix J = jac(x);
    const std::size_t m = f.size();
    double cost = 0.5 * point(f, f);
    Vec g = gradientOf(J, f);
    Vec scaleInv(n, 1.0);
    jacScale(J, scaleInv, true);
    double alpha = 0.0;
    bool done = false;

    auto clVector = [&](Vec& v, Vec& dv) {
        v.assign(n, 1.0);
        dv.assign(n, 0.0);
        for (std::size_t i = 0; i < n; ++i)
        {
            if (g[i] < 0.0 && std::isfinite(ub[i]))
            {
                v[i] = ub[i] - x[i];
                dv[i] = -1.0;
            }
            if (g[i] > 0.0 && std::isfinite(lb[i]))
            {
                v[i] = x[i] - lb[i];
                dv[i] = 1.0;
            }
        }
    };

    double Delta;
    if (!limits)
    {
        Vec t(n);
        for (std::size_t i = 0; i < n; ++i) t[i] = x[i] * scaleInv[i];
        Delta = norm2(t);
    }
    else
    {
        Vec v, dv;
        clVector(v, dv);
        Vec t(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            if (dv[i] != 0.0) v[i] *= scaleInv[i];
            t[i] = x[i] * scaleInv[i] / std::sqrt(v[i]);
        }
        Delta = norm2(t);
    }
    if (Delta == 0.0) Delta = 1.0;

    while (true)
    {
        checkCancel();
        Vec v(n, 1.0), dv(n, 0.0);
        double gNorm = 0.0;
        if (limits)
        {
            clVector(v, dv);
            for (std::size_t i = 0; i < n; ++i) gNorm = std::max(gNorm, std::abs(g[i] * v[i]));
        }
        else
            for (std::size_t i = 0; i < n; ++i) gNorm = std::max(gNorm, std::abs(g[i]));
        if (gNorm < 1e-8) done = true;
        if (done || nfev >= maxNfev) break;

        Vec d(n), gh(n), diagH(n, 0.0);
        for (std::size_t i = 0; i < n; ++i)
        {
            const double scale = 1.0 / scaleInv[i];
            if (limits)
            {
                if (dv[i] != 0.0) v[i] *= scaleInv[i];
                d[i] = std::sqrt(v[i]) * scale;
                diagH[i] = g[i] * dv[i] * scale;
            }
            else
                d[i] = scale;
            gh[i] = d[i] * g[i];
        }
        const Matrix Jh = columnsTimes(J, d);
        Svd sv;
        if (limits)
        {
            Matrix Ja(m + n, n);
            for (std::size_t i = 0; i < m; ++i)
                for (std::size_t j = 0; j < n; ++j) Ja(i, j) = Jh(i, j);
            for (std::size_t j = 0; j < n; ++j) Ja(m + j, j) = std::sqrt(diagH[j]);
            Vec fa(m + n, 0.0);
            std::copy(f.begin(), f.end(), fa.begin());
            sv = decompose(Ja, fa);
        }
        else
            sv = decompose(Jh, f);
        {
            // same rule as in stepInRegion
            const std::size_t k = sv.s.size();
            if (!(m >= n && k > 0 && sv.s[k - 1] > std::numeric_limits<double>::epsilon() * static_cast<double>(m) * sv.s[0]))
                ++aw.rankLosses;
        }
        const double theta = std::max(0.995, 1.0 - gNorm);

        double actual = -1.0, stepNorm = 0.0;
        Vec xNew, fNew;
        double costNew = cost;
        while (actual <= 0.0 && nfev < maxNfev)
        {
            checkCancel();
            Vec ph = stepInRegion(n, m, sv, Delta, alpha, run.rankLoss);
            Vec p(n), step, stepH;
            for (std::size_t i = 0; i < n; ++i) p[i] = d[i] * ph[i];
            double previous;
            if (!limits)
            {
                previous = -quadratic(Jh, gh, ph, nullptr);
                step = p;
                stepH = ph;
            }
            else
            {
                // scipy `select_step`
                bool inner = true;
                for (std::size_t i = 0; i < n; ++i)
                    if (!(x[i] + p[i] >= lb[i] && x[i] + p[i] <= ub[i])) inner = false;
                if (inner)
                {
                    previous = -quadratic(Jh, gh, ph, &diagH);
                    step = p;
                    stepH = ph;
                }
                else
                {
                    std::vector<int> tr;
                    const double pStride = stepToLimit(x, p, lb, ub, &tr);
                    Vec rh = ph;
                    for (std::size_t i = 0; i < n; ++i)
                        if (tr[i] != 0) rh[i] = -rh[i];
                    Vec r(n);
                    for (std::size_t i = 0; i < n; ++i) r[i] = d[i] * rh[i];
                    for (std::size_t i = 0; i < n; ++i)
                    {
                        p[i] *= pStride;
                        ph[i] *= pStride;
                    }
                    Vec xBoundary(n);
                    for (std::size_t i = 0; i < n; ++i) xBoundary[i] = x[i] + p[i];
                    // intersect_trust_region(p_h, r_h, Delta)
                    const double qa = point(rh, rh), qb = point(ph, rh), qc = point(ph, ph) - Delta * Delta;
                    double toTr = 0.0;
                    if (qa > 0.0 && qc <= 0.0)
                    {
                        const double dd = std::sqrt(qb * qb - qa * qc);
                        const double qq = -(qb + std::copysign(dd, qb));
                        const double t1 = qq / qa, t2 = qc / qq;
                        toTr = std::max(t1, t2);
                    }
                    const double toBound = stepToLimit(xBoundary, r, lb, ub, nullptr);
                    double rStride = std::min(toBound, toTr), rLo, rHi;
                    if (rStride > 0.0)
                    {
                        rLo = (1.0 - theta) * pStride / rStride;
                        rHi = rStride == toBound ? theta * toBound : toTr;
                    }
                    else
                    {
                        rLo = 0.0;
                        rHi = -1.0;
                    }
                    double rValue = std::numeric_limits<double>::infinity();
                    if (rLo <= rHi)
                    {
                        // build_quadratic_1d(J_h, g_h, r_h, s0=p_h, diag=diag_h)
                        Vec jv(m, 0.0), ju(m, 0.0);
                        for (std::size_t i = 0; i < m; ++i)
                            for (std::size_t j = 0; j < n; ++j)
                            {
                                jv[i] += Jh(i, j) * rh[j];
                                ju[i] += Jh(i, j) * ph[j];
                            }
                        double a = point(jv, jv), b = point(gh, rh), c = 0.5 * point(ju, ju) + point(gh, ph);
                        for (std::size_t j = 0; j < n; ++j)
                        {
                            a += rh[j] * rh[j] * diagH[j];
                            b += ph[j] * rh[j] * diagH[j];
                            c += 0.5 * ph[j] * ph[j] * diagH[j];
                        }
                        a *= 0.5;
                        b += point(ju, jv);
                        const auto [ts, ys] = minQuad1(a, b, rLo, rHi, c);
                        rValue = ys;
                        for (std::size_t i = 0; i < n; ++i)
                        {
                            rh[i] = rh[i] * ts + ph[i];
                            r[i] = rh[i] * d[i];
                        }
                    }
                    for (std::size_t i = 0; i < n; ++i)
                    {
                        p[i] *= theta;
                        ph[i] *= theta;
                    }
                    const double pValue = quadratic(Jh, gh, ph, &diagH);
                    Vec agh(n), ag(n);
                    for (std::size_t i = 0; i < n; ++i)
                    {
                        agh[i] = -gh[i];
                        ag[i] = d[i] * agh[i];
                    }
                    const double toTr2 = Delta / norm2(agh);
                    const double toB2 = stepToLimit(x, ag, lb, ub, nullptr);
                    const double agStrideMax = toB2 < toTr2 ? theta * toB2 : toTr2;
                    Vec jg(m, 0.0);
                    for (std::size_t i = 0; i < m; ++i)
                        for (std::size_t j = 0; j < n; ++j) jg[i] += Jh(i, j) * agh[j];
                    double a2 = point(jg, jg);
                    for (std::size_t j = 0; j < n; ++j) a2 += agh[j] * agh[j] * diagH[j];
                    a2 *= 0.5;
                    const auto [agS, agValue] = minQuad1(a2, point(gh, agh), 0.0, agStrideMax, 0.0);
                    for (std::size_t i = 0; i < n; ++i)
                    {
                        agh[i] *= agS;
                        ag[i] *= agS;
                    }
                    if (pValue < rValue && pValue < agValue)
                    {
                        step = p;
                        stepH = ph;
                        previous = -pValue;
                    }
                    else if (rValue < pValue && rValue < agValue)
                    {
                        step = r;
                        stepH = rh;
                        previous = -rValue;
                    }
                    else
                    {
                        step = ag;
                        stepH = agh;
                        previous = -agValue;
                    }
                }
            }
            xNew.assign(n, 0.0);
            for (std::size_t i = 0; i < n; ++i)
            {
                xNew[i] = x[i] + step[i];
                if (limits)  // make_strictly_feasible(rstep = 0)
                {
                    if (xNew[i] <= lb[i]) xNew[i] = std::nextafter(lb[i], ub[i]);
                    else if (xNew[i] >= ub[i]) xNew[i] = std::nextafter(ub[i], lb[i]);
                    if (xNew[i] < lb[i] || xNew[i] > ub[i]) xNew[i] = 0.5 * (lb[i] + ub[i]);
                }
            }
            fNew = res(xNew);
            ++nfev;
            const double stepHNorm = norm2(stepH);
            bool isFinite = true;
            for (double t : fNew)
                if (!std::isfinite(t)) isFinite = false;
            if (!isFinite)
            {
                ++aw.discarded;
                Delta = 0.25 * stepHNorm;
                continue;
            }
            costNew = 0.5 * point(fNew, fNew);
            actual = cost - costNew;
            if (actual <= 0.0) ++aw.discarded;
            double ratio = 0.0;
            const double DeltaNew = newRadius(Delta, actual, previous, stepHNorm, stepHNorm > 0.95 * Delta, ratio);
            stepNorm = norm2(step);
            if (doneAfter(actual, cost, stepNorm, norm2(x), ratio))
            {
                done = true;
                break;
            }
            alpha *= Delta / DeltaNew;
            Delta = DeltaNew;
        }
        if (actual > 0.0)
        {
            ++aw.steps;
            if (run.rankLoss == RankLoss::SmallestNorm)
                for (std::size_t i = 0; i < logits; ++i) xNew[i] = std::clamp(xNew[i], -kLogitLimit, kLogitLimit);
            x = std::move(xNew);
            f = std::move(fNew);
            cost = costNew;
            J = jac(x);
            g = gradientOf(J, f);
            jacScale(J, scaleInv, false);
        }
    }
    return x;
}

// ------------------------------------------------------------------ loss directly on ln|H| / ln|E| (VF1 a, S225)
// Parameters of one position: ln gain, per section p of the numerator, q of the numerator, p of the denominator, q of the
// denominator (`ku::sectionFrom`), n = 1 + 4 S. Residuals: per partial ln|H| / ln|E| − 1 (σ ≤ 150 1/s with weight 1, above
// that 0.3; divided by √K), plus 300 · max(ln|H| + 1e−6, 0) on a grid up to half the rate. The zeros lie inside the unit circle.
constexpr double kLossRest = 0.3;
constexpr double kLossFull = 150.0;
constexpr double kLossPenalty = 300.0;
constexpr double kLossMargin = 1e-6;
// minimum number of positions in the fit: |E| is also known between the partials. With only a few partials the fit hid
// sharp pole-zero pairs between them (harpsichord T89, 14 partials: 0.02 % error, 242 samples of
// group delay)
constexpr std::size_t kLossPoints = 64;

struct LossPosition
{
    Vec f, lg, weight;        // the partials, and with fewer than kLossPoints also evenly spaced intermediate positions
    std::size_t partials = 0;
    std::vector<cplx> z;       // e^{−iω} per partial
    std::vector<cplx> zg;      // per position of the grid
    Vec magnitude;
    Partials tt;
    double rate = 0.0;
    double x = 0.0;
};

LossPosition lossPositionOf(const Vec& magnitude, const Partials& tt, double rate)
{
    LossPosition s;
    s.magnitude = magnitude;
    s.tt = tt;
    s.rate = rate;
    std::size_t K = 0;
    while (K < tt.hz.size() && tt.hz[K] < 0.45 * rate) ++K;
    s.partials = K;
    const std::size_t partCount = K > 1 && K < kLossPoints ? (kLossPoints + K - 2) / (K - 1) : 1;
    for (std::size_t k = 0; k < K; ++k)
        for (std::size_t j = 0; j < (k + 1 < K ? partCount : 1); ++j)
        {
            const double t = static_cast<double>(j) / static_cast<double>(partCount);
            const double hz = j == 0 ? tt.hz[k] : tt.hz[k] + t * (tt.hz[k + 1] - tt.hz[k]);
            const double sigma = j == 0 ? tt.sigma[k] : tt.sigma[k] + t * (tt.sigma[k + 1] - tt.sigma[k]);
            s.f.push_back(hz);
            s.lg.push_back(std::log(std::min(interpF(hz, magnitude), 1.0 - 1e-12)));
            s.weight.push_back(sigma <= kLossFull ? 1.0 : kLossRest);
            s.z.push_back(std::polar(1.0, -omegaOf(hz, rate)));
        }
    for (double& w : s.weight) w /= std::sqrt(static_cast<double>(s.f.size()));
    const auto grid = [&](double hz) { s.zg.push_back(std::polar(1.0, -omegaOf(std::min(hz, 0.5 * rate), rate))); };
    for (int i = 0; i <= 40; ++i) grid(10.0 * i);
    const double top = 0.5 * rate;
    for (int i = 0; i < 120; ++i) grid(410.0 * std::pow(top / 410.0, i / 119.0));
    return s;
}

// ln|H| and on request the derivative with respect to the n parameters
double lnMagnitude(const double* q, std::size_t S, cplx z, double* from)
{
    double s = q[0];
    if (from != nullptr) from[0] = 1.0;
    for (int part = 0; part < 2; ++part)
    {
        const double vz = part == 0 ? 1.0 : -1.0;
        const double* pp = q + 1 + static_cast<std::size_t>(part) * 2 * S;
        for (std::size_t k = 0; k < S; ++k)
        {
            const double tp = std::tanh(pp[k]), c2 = std::tanh(pp[S + k]);
            const double c1 = (1.0 + c2) * tp;
            const cplx d = 1.0 + z * (c1 + c2 * z);
            const double n = std::max(std::norm(d), 1e-300);
            s += vz * 0.5 * std::log(n);
            if (from != nullptr)
            {
                const double g1 = (std::conj(d) * z).real() / n, g2 = (std::conj(d) * z * z).real() / n;
                const double d2 = 1.0 - c2 * c2;
                from[1 + static_cast<std::size_t>(part) * 2 * S + k] = vz * g1 * (1.0 + c2) * (1.0 - tp * tp);
                from[1 + static_cast<std::size_t>(part) * 2 * S + S + k] = vz * (g1 * tp + g2) * d2;
            }
        }
    }
    return s;
}

std::size_t rowsOf(const LossPosition& s) { return s.f.size() + s.zg.size(); }

// residuals of one position from `out` on, on request the derivative per row through `set(row, n derivatives)`
template <typename Setter>
void lossResiduals(const LossPosition& s, const double* q, std::size_t S, double* out, const Setter* set)
{
    Vec from(1 + 4 * S);
    double* pab = set != nullptr ? from.data() : nullptr;
    for (std::size_t k = 0; k < s.f.size(); ++k)
    {
        const double h = lnMagnitude(q, S, s.z[k], pab);
        out[k] = s.weight[k] * (h / s.lg[k] - 1.0);
        if (set != nullptr)
        {
            for (double& x : from) x *= s.weight[k] / s.lg[k];
            (*set)(k, from);
        }
    }
    for (std::size_t g = 0; g < s.zg.size(); ++g)
    {
        const double h = lnMagnitude(q, S, s.zg[g], pab) + kLossMargin;
        out[s.f.size() + g] = h > 0.0 ? kLossPenalty * h : 0.0;
        if (set != nullptr)
        {
            for (double& x : from) x *= h > 0.0 ? kLossPenalty : 0.0;
            (*set)(s.f.size() + g, from);
        }
    }
}
using SetRow = std::function<void(std::size_t, const Vec&)>;

double costOf(const Vec& r) { return 0.5 * point(r, r); }

// one position alone; with `neighbor`, 1e−3 (q − neighbor) keeps the solution close to the neighbor
Vec lossAlone(const LossPosition& s, std::size_t S, const Vec& start, int nfev, const Vec* neighbor, double* cost)
{
    const std::size_t n = 1 + 4 * S, rows = rowsOf(s), all = rows + (neighbor != nullptr ? n : 0);
    const auto res = [&](const Vec& q) {
        Vec r(all, 0.0);
        lossResiduals<SetRow>(s, q.data(), S, r.data(), nullptr);
        if (neighbor != nullptr)
            for (std::size_t i = 0; i < n; ++i) r[rows + i] = 1e-3 * (q[i] - (*neighbor)[i]);
        return r;
    };
    const auto jac = [&](const Vec& q) {
        Matrix J(all, n);
        Vec r(all, 0.0);
        const SetRow set = [&](std::size_t z, const Vec& from) {
            for (std::size_t i = 0; i < n; ++i) J(z, i) = from[i];
        };
        lossResiduals<SetRow>(s, q.data(), S, r.data(), &set);
        if (neighbor != nullptr)
            for (std::size_t i = 0; i < n; ++i) J(rows + i, i) = 1e-3;
        return J;
    };
    const Vec bottom(n, -std::numeric_limits<double>::infinity()), top(n, std::numeric_limits<double>::infinity());
    Vec q = trf(res, jac, start, bottom, top, nfev, 0, Run{});
    if (cost != nullptr) *cost = costOf(res(q));
    return q;
}

// sections from the coefficients of a polynomial (even degree): complex pairs, real roots paired by size
bool sectionsFrom(const Vec& c, std::size_t S, double* p, double* q)
{
    const std::vector<cplx> w = roots(c);
    if (w.size() != 2 * S) return false;
    std::vector<std::pair<double, double>> so;
    Vec realRoots;
    for (const cplx& x : w)
    {
        if (x.imag() > 1e-12) so.emplace_back(-2.0 * x.real(), std::norm(x));
        else if (x.imag() >= -1e-12) realRoots.push_back(x.real());
    }
    std::sort(realRoots.begin(), realRoots.end());
    for (std::size_t i = 0; i + 1 < realRoots.size(); i += 2) so.emplace_back(-(realRoots[i] + realRoots[i + 1]), realRoots[i] * realRoots[i + 1]);
    if (so.size() != S) return false;
    for (std::size_t k = 0; k < S; ++k)
    {
        const double c2 = std::clamp(so[k].second, -1.0 + 1e-9, 1.0 - 1e-9);
        p[k] = std::atanh(std::clamp(so[k].first / (1.0 + c2), -1.0 + 1e-9, 1.0 - 1e-9));
        q[k] = std::atanh(c2);
    }
    return true;
}

// the starts: real poles and zeros interleaved logarithmically (four placements, plus one perturbed version of each), the
// design after Bank & Vaelimaeki (equation error, the loss itself until S225)
std::vector<Vec> lossStarts(const LossPosition& s, std::size_t S)
{
    const std::size_t N = 2 * S, n = 1 + 4 * S;
    std::vector<Vec> out;
    for (const auto& [lo, v] : std::vector<std::pair<double, double>>{{0.7, 0.4}, {0.3, 0.3}, {1.5, 0.5}, {3.0, 0.4}})
    {
        const double from = std::max(s.f.front() * lo, 15.0);
        const double ratio = std::pow(21000.0 / from, 1.0 / static_cast<double>(N - 1));
        Vec q(n, 0.0);
        for (int part = 0; part < 2; ++part)
            for (std::size_t k = 0; k < S; ++k)
            {
                double r[2];
                for (std::size_t i = 0; i < 2; ++i)
                {
                    const double hz = from * std::pow(ratio, static_cast<double>(2 * k + i)) * (part == 0 ? std::pow(ratio, v) : 1.0);
                    r[i] = std::exp(-omegaOf(std::min(hz, 0.416 * s.rate), s.rate));
                }
                const double c2 = r[0] * r[1];
                q[1 + static_cast<std::size_t>(part) * N + k] = std::atanh(std::clamp(-(r[0] + r[1]) / (1.0 + c2), -1.0 + 1e-9, 1.0 - 1e-9));
                q[1 + static_cast<std::size_t>(part) * N + S + k] = std::atanh(std::clamp(c2, -1.0 + 1e-9, 1.0 - 1e-9));
            }
        q[0] = s.lg.front() - lnMagnitude(q.data(), S, s.z.front(), nullptr);
        out.push_back(std::move(q));
    }
    const std::size_t fixed = out.size();
    if (2 * N + 1 <= 2 * s.partials)
    {
        try
        {
            const Specification v = specificationOf(s.magnitude, s.tt, s.rate);
            Vec b, a;
            denominator(v, static_cast<int>(N), b, a);
            b = numeratorPassive(v, a, static_cast<int>(N));
            Vec q(n, 0.0);
            q[0] = std::log(std::abs(b.front()));
            if (std::isfinite(q[0]) && sectionsFrom(b, S, &q[1], &q[1 + S]) && sectionsFrom(a, S, &q[1 + N], &q[1 + N + S])) out.push_back(std::move(q));
        }
        catch (const std::exception&)
        {
        }
    }
    Random random(225);
    for (std::size_t i = 0; i < fixed; ++i)
    {
        Vec q = out[i];
        for (double& x : q) x += random.normal(0.0, 0.3);
        out.push_back(std::move(q));
    }
    return out;
}

struct LossSolution
{
    double cost = std::numeric_limits<double>::infinity();
    Vec q;
};

// all starts at one position, by quality
std::vector<LossSolution> lossSolutions(const LossPosition& s, std::size_t S)
{
    const std::vector<Vec> starts = lossStarts(s, S);
    std::vector<LossSolution> l(starts.size());
    parallelCancellable(starts.size(), [&](std::size_t i) {
        try
        {
            LossSolution x;
            x.q = lossAlone(s, S, starts[i], 250, nullptr, &x.cost);
            if (std::isfinite(x.cost)) l[i] = std::move(x);
        }
        catch (const std::exception&)
        {
        }
    });
    std::erase_if(l, [](const LossSolution& x) { return x.q.empty(); });
    std::stable_sort(l.begin(), l.end(), [](const LossSolution& x, const LossSolution& y) { return x.cost < y.cost; });
    return l;
}

ku::Loss lossFrom(const double* q, std::size_t S)
{
    ku::Loss v;
    v.gain = std::exp(q[0]);
    for (std::size_t k = 0; k < S; ++k)
    {
        const auto [b1, b2] = ku::sectionFrom(q[1 + k], q[1 + S + k]);
        const auto [a1, a2] = ku::sectionFrom(q[1 + 2 * S + k], q[1 + 3 * S + k]);
        v.sections.push_back({b1, b2, a1, a2});
    }
    return v;
}

// the largest magnitude on the check grid
double maxMagnitude(const ku::Loss& v)
{
    double best = 0.0;
    for (std::size_t i = 0; i < kCheckGrid; ++i) best = std::max(best, std::abs(v.response(kPi * static_cast<double>(i) / static_cast<double>(kCheckGrid - 1))));
    return best;
}

// four sections (order 8), two below 17 partials (≤ 0.3 % on harp and harpsichord); 0 below three partials
std::size_t sectionsFor(std::size_t K) { return K >= 17 ? 4 : K >= 3 ? 2 : 0; }

// the largest group delay up to 20 kHz in samples (magnitude), on a grid and at the angles of the poles and zeros
double largestTravelTime(const ku::Loss& v, double rate)
{
    constexpr int kGridTravelTime = 2000;
    constexpr double h = 1e-6;
    const double top = omegaOf(20000.0, rate);
    double best = 0.0;
    const auto check = [&](double w) {
        if (!(w > h && w < top)) return;
        best = std::max(best, std::abs(std::arg(v.response(w + h) / v.response(w - h))) / (2.0 * h));
    };
    for (int i = 0; i < kGridTravelTime; ++i) check(top * (i + 0.5) / kGridTravelTime);
    const auto angle = [&](double c1, double c2) {
        if (c1 * c1 < 4.0 * c2) check(std::acos(std::clamp(-c1 / (2.0 * std::sqrt(c2)), -1.0, 1.0)));
    };
    for (const ku::LossSection& a : v.sections)
    {
        angle(a.b1, a.b2);
        angle(a.a1, a.a2);
    }
    return best;
}

// the delay, relative to the round trip, that the loss may have: the fit does not see a sharp pole-zero pair next to the
// partials (harp T90: 787 samples at 51 Hz, round trip 65), and the chain of allpasses would have to carry it
constexpr double kLossTravelTime = 0.25;

bool lossDesign(const Vec& magnitude, const Partials& tt, double rate, ku::Loss& v)
{
    const LossPosition s = lossPositionOf(magnitude, tt, rate);
    const std::size_t S = sectionsFor(s.partials);
    if (S == 0) return false;
    const std::vector<LossSolution> l = lossSolutions(s, S);
    if (l.empty()) return false;
    // the best solution without a hidden pair, otherwise the best of all
    const double limit = kLossTravelTime * rate / tt.hz.front();
    const auto choice = std::find_if(l.begin(), l.end(), [&](const LossSolution& x) { return largestTravelTime(lossFrom(x.q.data(), S), rate) <= limit; });
    v = lossFrom((choice != l.end() ? choice : l.begin())->q.data(), S);
    const double mx = maxMagnitude(v);
    if (mx > 1.0) v.gain = v.gain / mx * (1.0 - 1e-12);
    return true;
}

// tied over the placement: per parameter a Legendre series of degree t.grad. Starts: at three frets (first, middle,
// last) the four best single solutions, continued from there fret by fret, the series through this chain (least
// squares), and the single solution as a constant series; the three best after a short fit are fitted to the end
bool lossConstrained(const StringValues& sa, double scaleLength, int nb, double rate, StringTable& t)
{
    const std::size_t nB = static_cast<std::size_t>(nb) + 1, P1 = static_cast<std::size_t>(t.degree) + 1;
    std::vector<LossPosition> st(nB);
    std::vector<Vec> V(nB);
    std::size_t kMin = std::numeric_limits<std::size_t>::max();
    for (std::size_t i = 0; i < nB; ++i)
    {
        const double u = static_cast<double>(i);
        const Target z = targetOf(sa, scaleLength * std::exp2(-u / 12.0));
        const Partials tt = partialsOf(z.magnitude, z.delay);
        if (tt.hz.empty()) return false;
        st[i] = lossPositionOf(z.magnitude, tt, rate);
        st[i].x = u / nb;
        V[i] = ku::legendre(2.0 * st[i].x - 1.0, t.degree);
        kMin = std::min(kMin, st[i].partials);
    }
    const std::size_t S = sectionsFor(kMin);
    if (S == 0) return false;
    const std::size_t n = 1 + 4 * S, npar = n * P1;
    std::vector<std::size_t> off(nB + 1, 0);
    for (std::size_t i = 0; i < nB; ++i) off[i + 1] = off[i] + rowsOf(st[i]);
    const std::size_t all = off[nB] + n * (P1 - 1);
    const auto qAt = [&](const Vec& c, std::size_t i) {
        Vec q(n, 0.0);
        for (std::size_t k = 0; k < n; ++k)
            for (std::size_t j = 0; j < P1; ++j) q[k] += c[k * P1 + j] * V[i][j];
        return q;
    };
    const auto res = [&](const Vec& c) {
        Vec r(all, 0.0);
        for (std::size_t i = 0; i < nB; ++i)
        {
            const Vec q = qAt(c, i);
            lossResiduals<SetRow>(st[i], q.data(), S, r.data() + off[i], nullptr);
        }
        std::size_t z = off[nB];
        for (std::size_t k = 0; k < n; ++k)
            for (std::size_t j = 1; j < P1; ++j) r[z++] = 1e-4 * c[k * P1 + j];
        return r;
    };
    const auto jac = [&](const Vec& c) {
        Matrix J(all, npar);
        Vec r(all, 0.0);
        for (std::size_t i = 0; i < nB; ++i)
        {
            const Vec q = qAt(c, i);
            const SetRow set = [&](std::size_t z, const Vec& from) {
                for (std::size_t k = 0; k < n; ++k)
                    for (std::size_t j = 0; j < P1; ++j) J(off[i] + z, k * P1 + j) = from[k] * V[i][j];
            };
            lossResiduals<SetRow>(st[i], q.data(), S, r.data() + off[i], &set);
        }
        std::size_t z = off[nB];
        for (std::size_t k = 0; k < n; ++k)
            for (std::size_t j = 1; j < P1; ++j) J(z++, k * P1 + j) = 1e-4;
        return J;
    };
    const Vec bottom(npar, -std::numeric_limits<double>::infinity()), top(npar, std::numeric_limits<double>::infinity());

    std::vector<std::pair<std::size_t, Vec>> rootSolutions;  // (fret, single solution)
    for (std::size_t m : {std::size_t{0}, nB / 2, nB - 1})
    {
        const std::vector<LossSolution> l = lossSolutions(st[m], S);
        for (std::size_t k = 0; k < std::min<std::size_t>(4, l.size()); ++k) rootSolutions.emplace_back(m, l[k].q);
    }
    std::vector<LossSolution> candidates(2 * rootSolutions.size());
    parallelCancellable(rootSolutions.size(), [&](std::size_t w) {
        const auto& [m, q0] = rootSolutions[w];
        std::vector<Vec> starts;
        try
        {
            std::vector<Vec> chain(nB);
            chain[m] = q0;
            for (std::size_t i = m + 1; i < nB; ++i) chain[i] = lossAlone(st[i], S, chain[i - 1], 40, &chain[i - 1], nullptr);
            for (std::size_t i = m; i-- > 0;) chain[i] = lossAlone(st[i], S, chain[i + 1], 40, &chain[i + 1], nullptr);
            Matrix A(nB, P1);
            for (std::size_t i = 0; i < nB; ++i)
                for (std::size_t j = 0; j < P1; ++j) A(i, j) = V[i][j];
            Vec c(npar, 0.0);
            for (std::size_t k = 0; k < n; ++k)
            {
                Vec y(nB);
                for (std::size_t i = 0; i < nB; ++i) y[i] = chain[i][k];
                const Vec x = leastSquares(A, y);
                for (std::size_t j = 0; j < P1; ++j) c[k * P1 + j] = x[j];
            }
            starts.push_back(std::move(c));
        }
        catch (const std::exception&)
        {
            starts.emplace_back();
        }
        Vec fixed(npar, 0.0);
        for (std::size_t k = 0; k < n; ++k) fixed[k * P1] = q0[k];
        starts.push_back(std::move(fixed));
        for (std::size_t i = 0; i < starts.size(); ++i)
        {
            if (starts[i].empty()) continue;
            try
            {
                LossSolution x;
                x.q = trf(res, jac, starts[i], bottom, top, 30, 0, Run{});
                x.cost = costOf(res(x.q));
                if (std::isfinite(x.cost)) candidates[2 * w + i] = std::move(x);
            }
            catch (const std::exception&)
            {
            }
        }
    });
    std::erase_if(candidates, [](const LossSolution& x) { return x.q.empty(); });
    if (candidates.empty()) return false;
    std::stable_sort(candidates.begin(), candidates.end(), [](const LossSolution& x, const LossSolution& y) { return x.cost < y.cost; });
    std::vector<LossSolution> solutions(std::min<std::size_t>(3, candidates.size()));
    parallelCancellable(solutions.size(), [&](std::size_t i) {
        solutions[i] = candidates[i];
        try
        {
            Vec c = trf(res, jac, candidates[i].q, bottom, top, 150, 0, Run{});
            const double k = costOf(res(c));
            if (k < solutions[i].cost) solutions[i] = {k, std::move(c)};
        }
        catch (const std::exception&)
        {
        }
    });
    const Vec c = std::min_element(solutions.begin(), solutions.end(), [](const LossSolution& x, const LossSolution& y) { return x.cost < y.cost; })->q;
    const auto series = [&](std::size_t k) { return Vec(c.begin() + static_cast<std::ptrdiff_t>(k * P1), c.begin() + static_cast<std::ptrdiff_t>((k + 1) * P1)); };
    t.lossLevel = series(0);
    t.loss.clear();
    for (std::size_t k = 0; k < S; ++k) t.loss.push_back({series(1 + k), series(1 + S + k), series(1 + 2 * S + k), series(1 + 3 * S + k)});
    // |H| ≤ 1 at every sixteenth of a fret
    std::vector<double> mx(static_cast<std::size_t>(16 * nb) + 1);
    parallelCancellable(mx.size(), [&](std::size_t i) { mx[i] = maxMagnitude(t.lossAt(static_cast<double>(i) / 16.0)); });
    const double m = *std::max_element(mx.begin(), mx.end());
    if (m > 1.0) t.lossLevel[0] -= std::log(m) + 1e-12;
    return true;
}

// ------------------------------------------------------------------ tied fit (gs.gebunden)
struct Series
{
    int M = 0, P = 0;
    Vec A, B;  // M × (P + 1)
    [[nodiscard]] std::vector<Biquad> on(double x) const
    {
        const Vec v = ku::legendre(2.0 * x - 1.0, P);
        std::vector<Biquad> k(static_cast<std::size_t>(M));
        for (int m = 0; m < M; ++m)
        {
            double sa = 0.0, sb = 0.0;
            for (int j = 0; j <= P; ++j)
            {
                sa += A[static_cast<std::size_t>(m * (P + 1) + j)] * v[static_cast<std::size_t>(j)];
                sb += B[static_cast<std::size_t>(m * (P + 1) + j)] * v[static_cast<std::size_t>(j)];
            }
            k[static_cast<std::size_t>(m)] = {kRadiusMax * sigmoid(sa), kPi * sigmoid(sb)};
        }
        return k;
    }
};

constexpr double kDelayReserve = 2.0;  // samples, for the positions between the fitted ones

Series bound(const std::vector<const Position*>& st, int M, int P, const Vec& r0, const Vec& th0, int order, double reg, const Run& run)
{
    const std::size_t K = st.size();
    const std::size_t P1 = static_cast<std::size_t>(P) + 1, nk = static_cast<std::size_t>(M) * P1, npar = 2 * nk + K;
    std::vector<Vec> V(K), kf(K);
    std::vector<std::size_t> off(K + 1, 0);
    for (std::size_t k = 0; k < K; ++k)
    {
        V[k] = ku::legendre(2.0 * st[k]->x - 1.0, P);
        for (double n : st[k]->n) kf[k].push_back(kKf / (2.0 * kPi * n) * (n == 1.0 ? 10.0 : 1.0));
        off[k + 1] = off[k] + st[k]->wn.size();
    }
    std::vector<std::size_t> idx;
    for (std::size_t i = 0; i < 2 * nk; ++i)
        if (i % P1) idx.push_back(i);
    const double lo = ku::delayLowerLimit(order);
    Vec Nint(K, 0.0);
    bool cleaned = true;

    auto rth = [&](const Vec& p, std::size_t k, Vec& r, Vec& th) {
        r.assign(static_cast<std::size_t>(M), 0.0);
        th.assign(static_cast<std::size_t>(M), 0.0);
        for (std::size_t m = 0; m < static_cast<std::size_t>(M); ++m)
        {
            double sa = 0.0, sb = 0.0;
            for (std::size_t j = 0; j < P1; ++j)
            {
                sa += p[m * P1 + j] * V[k][j];
                sb += p[nk + m * P1 + j] * V[k][j];
            }
            r[m] = kRadiusMax * sigmoid(sa);
            th[m] = kPi * sigmoid(sb);
        }
    };
    auto delayBq = [](const Vec& r, const Vec& th, double w) {
        double s = 0.0;
        for (std::size_t m = 0; m < r.size(); ++m)
            s += 2.0 * w + 2.0 * std::atan2(r[m] * std::sin(w - th[m]), 1.0 - r[m] * std::cos(w - th[m])) +
                 2.0 * std::atan2(r[m] * std::sin(w + th[m]), 1.0 - r[m] * std::cos(w + th[m]));
        return s;
    };
    auto vz = [&](std::size_t k, double D, double w) {
        return cleaned ? D * w : Nint[k] * w + ku::delayThiran(D, order, w);
    };
    auto residuals = [&](const Vec& p) {
        Vec out(off[K] + idx.size());
        for (std::size_t q = 0; q < idx.size(); ++q) out[off[K] + q] = reg * p[idx[q]];
        Vec r, th;
        for (std::size_t k = 0; k < K; ++k)
        {
            rth(p, k, r, th);
            const double D = p[2 * nk + k];
            const Position& s = *st[k];
            for (std::size_t i = 0; i < s.wn.size(); ++i)
                out[off[k] + i] = kf[k][i] * (vz(k, D, s.wn[i]) + delayBq(r, th, s.wn[i]) - s.restN[i]);
        }
        return out;
    };
    auto jacobi = [&](const Vec& p, const Vec&) {
        Matrix J(off[K] + idx.size(), npar);
        for (std::size_t q = 0; q < idx.size(); ++q) J(off[K] + q, idx[q]) = reg;
        Vec r, th;
        for (std::size_t k = 0; k < K; ++k)
        {
            rth(p, k, r, th);
            const double D = p[2 * nk + k];
            const Position& s = *st[k];
            for (std::size_t i = 0; i < s.wn.size(); ++i)
            {
                const double w = s.wn[i], c = kf[k][i];
                const std::size_t row = off[k] + i;
                for (std::size_t m = 0; m < static_cast<std::size_t>(M); ++m)
                {
                    const double rm = r[m], tm = th[m];
                    auto gr = [&](double u) { return std::sin(u) / (1.0 - 2.0 * rm * std::cos(u) + rm * rm); };
                    auto gu = [&](double u) { return (rm * std::cos(u) - rm * rm) / (1.0 - 2.0 * rm * std::cos(u) + rm * rm); };
                    const double dr = c * 2.0 * (gr(w - tm) + gr(w + tm)) * (rm * (1.0 - rm / kRadiusMax));
                    const double dt = c * 2.0 * (gu(w + tm) - gu(w - tm)) * (tm * (1.0 - tm / kPi));
                    for (std::size_t j = 0; j < P1; ++j)
                    {
                        J(row, m * P1 + j) = dr * V[k][j];
                        J(row, nk + m * P1 + j) = dt * V[k][j];
                    }
                }
                J(row, 2 * nk + k) = cleaned ? c * w : c * (ku::delayThiran(D + 1e-5, order, w) - ku::delayThiran(D - 1e-5, order, w)) / 2e-5;
            }
        }
        return J;
    };

    Vec p(npar, 0.0);
    for (std::size_t m = 0; m < static_cast<std::size_t>(M); ++m)
    {
        p[m * P1] = std::log(r0[m] / (kRadiusMax - r0[m]));
        p[nk + m * P1] = std::log(th0[m] / (kPi - th0[m]));
    }
    for (std::size_t k = 0; k < K; ++k)
        p[2 * nk + k] = (st[k]->restN[0] - delayBq(r0, th0, st[k]->wn[0])) / st[k]->wn[0];

    Vec bottom(npar, -std::numeric_limits<double>::infinity()), top(npar, std::numeric_limits<double>::infinity());
    const auto jac = [&](const Vec& q) { return jacobi(q, Vec{}); };
    // The core needs at least lo + 1 samples beside the chain (`tuneTerm`). Free, the fit may take more delay for the chain
    // than the round trip has (S314, double bass A and E: down to -90 samples in the high positions); only then the first
    // stage runs again with this limit, so that every other design keeps its numbers.
    const double least = lo + 1.0 + kDelayReserve;
    const Vec start = p;
    p = trf(residuals, jac, p, bottom, top, 600, 2 * nk, run);
    bool limited = false;
    for (std::size_t k = 0; k < K; ++k) limited = limited || p[2 * nk + k] < lo + 1.0;
    if (limited)
    {
        p = start;
        for (std::size_t k = 0; k < K; ++k)
        {
            bottom[2 * nk + k] = least;
            p[2 * nk + k] = std::max(p[2 * nk + k], least + 1.0);
        }
        p = trf(residuals, jac, p, bottom, top, 600, 2 * nk, run);
    }
    const double fewest = limited ? 1.0 : -std::numeric_limits<double>::infinity();

    cleaned = false;  // second stage: the term with its exact phase
    for (std::size_t k = 0; k < K; ++k)
    {
        Nint[k] = std::max(fewest, std::floor(p[2 * nk + k] - lo));
        p[2 * nk + k] -= Nint[k];
        bottom[2 * nk + k] = lo - 0.25;
        top[2 * nk + k] = lo + 1.25;
    }
    for (int round = 1; round <= 12; ++round)
    {
        for (std::size_t k = 0; k < K; ++k) p[2 * nk + k] = std::clamp(p[2 * nk + k], lo - 0.24, lo + 1.24);
        p = trf(residuals, jac, p, bottom, top, 400, 2 * nk, run);
        bool done = true;
        for (std::size_t k = 0; k < K; ++k)
        {
            const double dead = Nint[k] + p[2 * nk + k];
            const double fresh = std::max(fewest, std::floor(dead - lo));
            if (fresh != Nint[k]) done = false;
            Nint[k] = fresh;
            p[2 * nk + k] = dead - fresh;
        }
        if (done) break;
    }
    Series e;
    e.M = M;
    e.P = P;
    e.A.assign(p.begin(), p.begin() + static_cast<std::ptrdiff_t>(nk));
    e.B.assign(p.begin() + static_cast<std::ptrdiff_t>(nk), p.begin() + static_cast<std::ptrdiff_t>(2 * nk));
    return e;
}

bool better(const Values& fresh, const std::optional<Values>& old)
{
    if (!old) return true;
    const bool na = !fresh.rating.decayHolds(), aa = !old->rating.decayHolds();
    if (na != aa) return na < aa;
    return fresh.rating.centLargest < old->rating.centLargest;
}

}  // namespace

// ================================================================== public
Rating rate(const StringValues& string, double length, RoundTripFilter& filter)
{
    Position s;
    s.rate = filter.rate;
    s.string = string;
    s.length = length;
    s.target = targetOf(string, length);
    s.tt = partialsOf(s.target.magnitude, s.target.delay);
    if (s.tt.hz.empty()) return {};
    s.loss = filter.loss;
    setLoss(s);
    const std::optional<Values> w = valuesAt(s, filter.chain, filter.termOrder);
    if (!w) return {};
    filter = w->filter;
    return w->rating;
}

std::optional<TableKey> designPerKey(const StringValues& string, double length, const DesignOptions& options)
{
    const auto t0 = Clock::now();
    ComputeEffort effort;
    const Run run{options.rankLoss, &effort};
    const Position s = positionOf(string, length, 0.0, 1, nullptr, options.rate);
    if (!s.good) return std::nullopt;
    const int nap = abelSmithCount(s);
    std::vector<int> ladder;
    if (nap <= 1)
        ladder = {1, 2, 3, 4, 6, 8};
    else
    {
        ladder = {nap, nap + 2, static_cast<int>(std::ceil(1.5 * (nap + 2))), 2 * (nap + 2)};
        std::sort(ladder.begin(), ladder.end());
        ladder.erase(std::unique(ladder.begin(), ladder.end()), ladder.end());
    }
    Random random(205);
    std::optional<Values> best;
    const std::vector<const Position*> st{&s};
    // CE1 a: search on to kCentTarget; with chains above kChainTarget UL2 a is enough
    const auto enough = [](const Values& w, int M) { return w.rating.holds() && (w.rating.centLargest <= kCentTarget || M > kChainTarget); };
    for (int order : {5, 3, 1})
    {
        for (int M : ladder)
        {
            // CE1 a: longer chains only as long as UL2 a does not hold
            if (M > kChainTarget && best && best->rating.holds()) break;
            std::vector<std::pair<Vec, Vec>> starts;
            for (double factor : {1.02, 1.3})
            {
                Vec r0, th0;
                startFrom(s.rest, std::min(s.fz.back() * factor, 19500.0), s.rate, M, r0, th0);
                starts.emplace_back(r0, th0);
            }
            if (M <= 4)
                for (int i = 0; i < 10; ++i)
                {
                    Vec r0(static_cast<std::size_t>(M)), th0(static_cast<std::size_t>(M));
                    for (int m = 0; m < M; ++m) r0[static_cast<std::size_t>(m)] = std::clamp(kRadiusMax * sigmoid(random.normal(-0.5, 1.2)), 0.02, kRadiusMax - 1e-3);
                    for (int m = 0; m < M; ++m) th0[static_cast<std::size_t>(m)] = std::clamp(kPi * sigmoid(random.normal(-1.0, 1.5)), 1e-3, kPi - 1e-3);
                    starts.emplace_back(r0, th0);
                }
            std::optional<Values> current;
            for (const auto& [r0, th0] : starts)
            {
                Series series;
                try
                {
                    series = bound(st, M, 0, r0, th0, order, 0.0, run);
                }
                catch (const std::exception&)
                {
                    continue;
                }
                const std::optional<Values> w = valuesAt(s, series.on(0.0), order);
                if (w && better(*w, current)) current = w;
            }
            if (!current) continue;
            if (better(*current, best)) best = current;
            if (enough(*current, M)) break;
        }
        if (best && enough(*best, static_cast<int>(best->filter.chain.size()))) break;
    }
    if (!best) return std::nullopt;
    TableKey t;
    t.filter = best->filter;
    t.rating = best->rating;
    t.fundamentalHz = s.tt.hz.front();
    t.countingWithExtra = static_cast<int>(s.fz.size());
    t.abelSmith = nap;
    t.effort = effort;
    t.effort.secondsTotal = secondsSince(t0);
    return t;
}

// Since 0.7.0 the table inherits `TableString::chainAt` and `lossAt` from `core::roundTrip::StringTable`.

namespace
{
// the largest error over positions (gs.zeile); not evaluable if one position is not evaluable
Rating row(const std::vector<Position>& positions, const Series& series, int order)
{
    std::vector<std::optional<Values>> w(positions.size());
    parallelCancellable(positions.size(), [&](std::size_t i) { w[i] = valuesAt(positions[i], series.on(positions[i].x), order); });
    Rating b;
    b.evaluable = true;
    b.centLargest = 0.0;
    b.decayLargest = 0.0;
    for (const auto& x : w)
    {
        if (!x)
            return {};
        b.centLargest = std::max(b.centLargest, x->rating.centLargest);
        b.decayLargest = std::max(b.decayLargest, x->rating.decayLargest);
        b.counting += x->rating.counting;
        b.withinThreshold += x->rating.withinThreshold;
    }
    return b;
}

std::vector<Position> positionsOf(const StringValues& sa, double scaleLength, int nb, const Vec& placements, const StringTable* loss, double rate)
{
    std::vector<Position> s(placements.size());
    parallelCancellable(placements.size(), [&](std::size_t i) { s[i] = positionOf(sa, scaleLength, placements[i], nb, loss, rate); });
    return s;
}
}  // namespace

std::optional<TableString> designPerString(const StringValues& string, double scaleLength, int nb, const DesignOptions& options)
{
    if (options.degree < 1 || options.degree > kDegreeMax) return std::nullopt;
    const auto t0 = Clock::now();
    Vec lb, lh, l8, l16;
    for (int k = 0; k <= nb; ++k) lb.push_back(k);
    for (int k = 0; k < nb; ++k) lh.push_back(k + 0.5);
    for (int k = 0; k < nb; ++k)
        for (double q : {0.125, 0.25, 0.375, 0.625, 0.75, 0.875}) l8.push_back(k + q);
    for (int k = 0; k < nb; ++k)
        for (int q = 1; q < 16; q += 2) l16.push_back(k + q / 16.0);
    TableString t;
    t.rate = options.rate;
    t.frets = nb;
    t.scaleLength = scaleLength;
    t.degree = options.degree;
    if (!lossConstrained(string, scaleLength, nb, options.rate, t)) return std::nullopt;
    const std::vector<Position> fret = positionsOf(string, scaleLength, nb, lb, &t, options.rate);
    const std::vector<Position> half = positionsOf(string, scaleLength, nb, lh, &t, options.rate);
    for (const Position& s : fret)
        if (!s.good) return std::nullopt;
    for (const Position& s : half)
        if (!s.good) return std::nullopt;
    std::vector<Position> st;
    st.insert(st.end(), fret.begin(), fret.end());
    st.insert(st.end(), half.begin(), half.end());
    std::sort(st.begin(), st.end(), [](const Position& a, const Position& b) { return a.placement < b.placement; });
    const std::vector<Position> eighth = positionsOf(string, scaleLength, nb, l8, &t, options.rate);
    int napMax = 0;
    for (const Position& s : fret) napMax = std::max(napMax, abelSmithCount(s));
    const int M = std::max(8, napMax + 2);
    const int P = t.degree;
    std::vector<const Position*> pointers;
    for (const Position& s : st) pointers.push_back(&s);

    struct Candidate
    {
        double qFactor;
        Series series;
        double factor, reg;
        Rating b, h, a;
    };
    // the four starts side by side (S314), chosen in their order — the same table as one after another
    const std::vector<std::pair<double, double>> starts{{1.02, 0.05}, {1.02, 0.1}, {1.3, 0.05}, {1.3, 0.1}};
    std::vector<std::optional<Candidate>> candidates(starts.size());
    std::vector<ComputeEffort> efforts(starts.size());
    parallelCancellable(starts.size(), [&](std::size_t c) {
        const auto [factor, reg] = starts[c];
        const Run run{options.rankLoss, &efforts[c]};
        Vec r0, th0;
        startFrom(fret[0].rest, std::min(fret[0].fz.back() * factor, 19500.0), options.rate, M, r0, th0);
        Series series;
        try
        {
            series = bound(pointers, M, P, r0, th0, 5, reg, run);
        }
        catch (const std::exception&)
        {
            return;
        }
        const Rating eb = row(fret, series, 5), eh = row(half, series, 5), ea = row(eighth, series, 5);
        const double qFactor = (eb.evaluable && eh.evaluable && ea.evaluable)
                                 ? std::max({eb.centLargest, eh.centLargest, ea.centLargest})
                                 : std::numeric_limits<double>::infinity();
        candidates[c] = Candidate{qFactor, series, factor, reg, eb, eh, ea};
    });
    std::optional<Candidate> best;
    for (const std::optional<Candidate>& c : candidates)
        if (c && (!best || c->qFactor < best->qFactor)) best = c;
    ComputeEffort effort;  // summed over the starts, the seconds too
    for (const ComputeEffort& e : efforts)
    {
        effort.fits += e.fits;
        effort.steps += e.steps;
        effort.discarded += e.discarded;
        effort.evaluations += e.evaluations;
        effort.derivatives += e.derivatives;
        effort.decompositions += e.decompositions;
        effort.rankLosses += e.rankLosses;
        effort.secondsResiduals += e.secondsResiduals;
        effort.secondsDerivatives += e.secondsDerivatives;
        effort.decompositionSeconds += e.decompositionSeconds;
        effort.secondsFitting += e.secondsFitting;
    }
    if (!best) return std::nullopt;
    for (int m = 0; m < M; ++m)
    {
        t.radiusSeries.emplace_back(best->series.A.begin() + m * (P + 1), best->series.A.begin() + (m + 1) * (P + 1));
        t.angleSeries.emplace_back(best->series.B.begin() + m * (P + 1), best->series.B.begin() + (m + 1) * (P + 1));
    }
    t.startFactor = best->factor;
    t.damping = best->reg;
    t.fretsRating = best->b;
    t.halfRating = best->h;
    t.eighthRating = best->a;
    const std::vector<Position> foreign = positionsOf(string, scaleLength, nb, l16, &t, options.rate);
    t.foreignRating = row(foreign, best->series, 5);
    t.effort = effort;
    t.effort.secondsTotal = secondsSince(t0);
    return t;
}

std::optional<RoundTripFilter> filterAt(const TableString& table, const StringValues& string, double placement, Rating* rating)
{
    RoundTripFilter f;
    f.rate = table.rate;
    f.chain = table.chainAt(placement);
    f.loss = table.lossAt(placement);
    const Rating b = rate(string, table.scaleLength * std::exp2(-placement / 12.0), f);
    if (rating != nullptr) *rating = b;
    if (!b.evaluable) return std::nullopt;
    return f;
}

}  // namespace lumi::measure::roundtrip
