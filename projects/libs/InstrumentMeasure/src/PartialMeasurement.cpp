/**
 * @file   PartialMeasurement.cpp
 * @brief  The calculation for `InstrumentMeasure/PartialMeasurement.hpp` (derivation there). Moved verbatim out of the
 *         unit test header (Instrumente_IC_Konzept.md, subplan 34e-1): into the .cpp so that the switches of
 *         E1 a (PRIVATE) apply.
 */
#include "InstrumentMeasure/PartialMeasurement.hpp"

#include <array>
#include <optional>

namespace lumi::measure
{

namespace detail
{

std::vector<double> blackmanHarris(std::size_t n)
{
    std::vector<double> w(n, 1.0);
    if (n < 2) return w;
    const double d = 2.0 * std::numbers::pi / static_cast<double>(n - 1);
    for (std::size_t i = 0; i < n; ++i)
    {
        const double x = d * static_cast<double>(i);
        w[i] = 0.35875 - 0.48829 * std::cos(x) + 0.14128 * std::cos(2.0 * x) - 0.01168 * std::cos(3.0 * x);
    }
    return w;
}

double db(double amplitude)
{
    return 20.0 * std::log10(std::max(amplitude, 1e-15));
}

Spectrum::Spectrum(const lumi::core_models::Fft& fft, std::size_t windowLength, std::size_t n)
    : m_fft(fft), m_window(blackmanHarris(windowLength)), m_time(n), m_spectrum(n / 2 + 1), m_db(n / 2 + 1)
{
    double sum = 0.0;
    for (const double w : m_window) sum += w;
    m_normalization = 2.0 / sum;
}

void Spectrum::compute(std::span<const double> tone, std::ptrdiff_t from)
{
    std::fill(m_time.begin(), m_time.end(), 0.0);
    for (std::size_t i = 0; i < m_window.size(); ++i)
    {
        const std::ptrdiff_t position = from + static_cast<std::ptrdiff_t>(i);
        if (position >= 0 && position < static_cast<std::ptrdiff_t>(tone.size()))
            m_time[i] = tone[static_cast<std::size_t>(position)] * m_window[i];
    }
    m_fft.forward(m_time, m_spectrum);
    for (std::size_t i = 0; i < m_spectrum.size(); ++i) m_db[i] = db(std::abs(m_spectrum[i]) * m_normalization);
}

std::pair<double, double> Spectrum::peak(std::size_t from, std::size_t to) const
{
    from = std::max<std::size_t>(from, 1);
    to = std::min(to, m_db.size() - 2);
    if (from > to) return {0.0, -300.0};
    std::size_t best = from;
    for (std::size_t i = from; i <= to; ++i)
        if (m_db[i] > m_db[best]) best = i;
    const double a = m_db[best - 1];
    const double b = m_db[best];
    const double c = m_db[best + 1];
    const double denominator = a - 2.0 * b + c;
    const double delta = denominator < 0.0 ? std::clamp(0.5 * (a - c) / denominator, -0.5, 0.5) : 0.0;
    return {static_cast<double>(best) + delta, b - 0.25 * (a - c) * delta};
}

StraightLines::StraightLines(std::span<const double> x, std::span<const double> y)
    : m_sx(x.size() + 1, 0.0), m_sy(m_sx), m_sxx(m_sx), m_sxy(m_sx), m_syy(m_sx)
{
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        m_sx[i + 1] = m_sx[i] + x[i];
        m_sy[i + 1] = m_sy[i] + y[i];
        m_sxx[i + 1] = m_sxx[i] + x[i] * x[i];
        m_sxy[i + 1] = m_sxy[i] + x[i] * y[i];
        m_syy[i + 1] = m_syy[i] + y[i] * y[i];
    }
}

StraightLines::StraightLine StraightLines::fitOver(std::size_t from, std::size_t to) const
{
    const double n = static_cast<double>(to - from);
    const double sx = m_sx[to] - m_sx[from];
    const double sy = m_sy[to] - m_sy[from];
    const double sxx = m_sxx[to] - m_sxx[from] - sx * sx / n;
    const double sxy = m_sxy[to] - m_sxy[from] - sx * sy / n;
    const double syy = m_syy[to] - m_syy[from] - sy * sy / n;
    StraightLine g;
    g.slope = sxx > 0.0 ? sxy / sxx : 0.0;
    g.intercept = (sy - g.slope * sx) / n;
    g.rest = std::max(0.0, syy - g.slope * sxy);
    return g;
}

Inharmonicity fitInharmonicity(const std::vector<int>& k, const std::vector<double>& f)
{
    Inharmonicity e;
    if (k.size() < 2) return e;
    std::vector<double> x(k.size());
    std::vector<double> y(k.size());
    for (std::size_t i = 0; i < k.size(); ++i)
    {
        x[i] = static_cast<double>(k[i]) * k[i];
        y[i] = (f[i] / k[i]) * (f[i] / k[i]);
    }
    const StraightLines straightLines(x, y);
    const StraightLines::StraightLine g = straightLines.fitOver(0, x.size());
    if (g.intercept <= 0.0) return e;
    e.detected = true;
    e.f0 = std::sqrt(g.intercept);
    e.b = g.slope / g.intercept;
    if (k.size() > 2)
    {
        double mx = 0.0;
        for (const double v : x) mx += v;
        mx /= static_cast<double>(x.size());
        double sxx = 0.0;
        for (const double v : x) sxx += (v - mx) * (v - mx);
        const double s2 = g.rest / static_cast<double>(k.size() - 2);
        e.bError = sxx > 0.0 ? std::sqrt(s2 / sxx) / g.intercept : 0.0;
    }
    return e;
}

Inharmonicity fitInharmonicityRobust(const std::vector<int>& k, const std::vector<double>& f, std::vector<bool>& valid)
{
    valid.assign(k.size(), true);
    Inharmonicity e;
    for (int round = 0; round < 5; ++round)
    {
        std::vector<int> kk;
        std::vector<double> ff;
        for (std::size_t i = 0; i < k.size(); ++i)
            if (valid[i])
            {
                kk.push_back(k[i]);
                ff.push_back(f[i]);
            }
        e = fitInharmonicity(kk, ff);
        if (!e.detected || kk.size() < 3) return e;
        std::vector<double> cent(k.size());
        std::vector<double> magnitudes;
        for (std::size_t i = 0; i < k.size(); ++i)
        {
            const double target = k[i] * e.f0 * std::sqrt(std::max(1e-12, 1.0 + e.b * k[i] * k[i]));
            cent[i] = std::abs(1200.0 * std::log2(f[i] / target));
            if (valid[i]) magnitudes.push_back(cent[i]);
        }
        const double limit = std::max(5.0, 4.0 * 1.4826 * median(magnitudes));
        std::vector<bool> fresh(k.size());
        std::size_t stays = 0;
        for (std::size_t i = 0; i < k.size(); ++i)
        {
            fresh[i] = cent[i] <= limit;
            stays += fresh[i] ? 1 : 0;
        }
        if (fresh == valid || stays < 2) return e;
        valid = fresh;
    }
    return e;
}

namespace
{

/// A small linear system A x = b (k x k, row-major) with pivoting; false if it is singular.
bool solveTiny(std::vector<double> A, std::vector<double> b, std::size_t k, std::vector<double>& x)
{
    for (std::size_t s = 0; s < k; ++s)
    {
        std::size_t p = s;
        for (std::size_t r = s + 1; r < k; ++r)
            if (std::abs(A[r * k + s]) > std::abs(A[p * k + s])) p = r;
        if (std::abs(A[p * k + s]) < 1e-300) return false;
        if (p != s)
        {
            for (std::size_t c = 0; c < k; ++c) std::swap(A[s * k + c], A[p * k + c]);
            std::swap(b[s], b[p]);
        }
        for (std::size_t r = s + 1; r < k; ++r)
        {
            const double f = A[r * k + s] / A[s * k + s];
            for (std::size_t c = s; c < k; ++c) A[r * k + c] -= f * A[s * k + c];
            b[r] -= f * b[s];
        }
    }
    x.assign(k, 0.0);
    for (std::size_t s = k; s-- > 0;)
    {
        double sum = b[s];
        for (std::size_t c = s + 1; c < k; ++c) sum -= A[s * k + c] * x[c];
        x[s] = sum / A[s * k + s];
    }
    return true;
}

struct TwoComponents
{
    double early = 0.0;   ///< slope of the fast component, dB/s
    double late = 0.0;   ///< slope of the slow one, dB/s
    double kinkS = 0.0;  ///< where both are equally loud, from the start of the range
};

/// KQ32 a (S203): two stages as the sum of two decaying components with a floor,
///     e_j = A1 · 10^(s1 t_j / 10) + A2 · 10^(s2 t_j / 10) + B,
/// fitted to the Schroeder curve (deviation in dB over the first `m` frames — the caller passes the whole
/// range, the floor is carried by B —, Levenberg–Marquardt in
/// ln A1, s1, ln A2, s2, ln B). Two straight lines with a kink estimate the early stage too flat when the kink is shallow,
/// because the slow component is already part of the sum before the kink (report 16 of the research workbench, case D:
/// 40 → 26 dB/s; on this code before 40 → 33 dB/s with a kink 20 dB below the peak). The Schroeder curve is smooth —
/// cancellations of a beating do not pull the fit. Starting values: the slopes of the straight lines, the late
/// component from the level behind the kink (`kink`), the early one from the residual at the start, the floor from the end.
/// Without a plausible result (both slopes negative, the early one at least 1.3 times as steep, the kink within the range)
/// std::nullopt — then the straight lines apply.
std::optional<TwoComponents> twoComponents(const std::vector<double>& e, const std::vector<double>& E, std::size_t m,
                                               std::size_t kink, double stepS, double sEarly, double sLate)
{
    const std::size_t n = e.size();
    if (m < 20 || kink + 5 > m || E.size() < n + 1 || !(sEarly < 0.0) || !(sLate < 0.0) || !(sEarly < sLate))
        return std::nullopt;
    const auto factor = [stepS](double s) { return std::pow(10.0, s * stepS / 10.0); };

    // Starting values: the late component from the level behind the kink (intercept at the slope of the straight line),
    // the early one from the residual at the start, the floor from the level at the end of the range
    double intercept = 0.0;
    for (std::size_t j = kink; j < m; ++j)
        intercept += 10.0 * std::log10(std::max(e[j], 1e-300)) - sLate * static_cast<double>(j) * stepS;
    intercept /= static_cast<double>(m - kink);
    const double a2 = std::pow(10.0, intercept / 10.0);
    const double a1 = std::max(e[0] - a2, 0.5 * e[0]);
    double noiseFloor = 0.0;
    const std::size_t last = std::max<std::size_t>(1, n / 20);
    for (std::size_t j = n - last; j < n; ++j) noiseFloor += e[j];
    noiseFloor = std::max(0.1 * noiseFloor / static_cast<double>(last), 1e-15 * a1);
    if (!(a1 > 0.0) || !(a2 > 0.0)) return std::nullopt;
    std::array<double, 5> p = {std::log(a1), sEarly, std::log(a2), sLate, std::log(noiseFloor)};

    std::vector<double> Ed(m);
    for (std::size_t j = 0; j < m; ++j) Ed[j] = 10.0 * std::log10(std::max(E[j], 1e-300));
    std::vector<double> model(n + 1);
    const auto residuals = [&](const std::array<double, 5>& q, std::vector<double>& r) {
        const double a1 = std::exp(q[0]);
        const double a2 = std::exp(q[2]);
        const double b = std::exp(q[4]);
        const double r1 = factor(q[1]);
        const double r2 = factor(q[3]);
        // energy per frame forward, then summed backward (Schroeder)
        double x1 = a1;
        double x2 = a2;
        for (std::size_t j = 0; j < n; ++j, x1 *= r1, x2 *= r2) model[j] = x1 + x2 + b;
        model[n] = 0.0;
        for (std::size_t j = n; j-- > 0;) model[j] += model[j + 1];
        r.resize(m);
        double cost = 0.0;
        for (std::size_t j = 0; j < m; ++j)
        {
            r[j] = 10.0 * std::log10(std::max(model[j], 1e-300)) - Ed[j];
            cost += r[j] * r[j];
        }
        return cost;
    };

    std::vector<double> r;
    std::vector<double> rh;
    double cost = residuals(p, r);
    double lambda = 1e-3;
    std::vector<double> J(m * 5);
    for (int iteration = 0; iteration < 60; ++iteration)
    {
        for (std::size_t k = 0; k < 5; ++k)
        {
            std::array<double, 5> q = p;
            const double h = (k == 1 || k == 3) ? 1e-4 * std::max(1.0, std::abs(p[k])) : 1e-4;
            q[k] += h;
            residuals(q, rh);
            for (std::size_t j = 0; j < m; ++j) J[j * 5 + k] = (rh[j] - r[j]) / h;
        }
        std::vector<double> JtJ(25, 0.0);
        std::vector<double> Jtr(5, 0.0);
        for (std::size_t j = 0; j < m; ++j)
            for (std::size_t a = 0; a < 5; ++a)
            {
                Jtr[a] -= J[j * 5 + a] * r[j];
                for (std::size_t c = 0; c < 5; ++c) JtJ[a * 5 + c] += J[j * 5 + a] * J[j * 5 + c];
            }
        bool better = false;
        for (int attempt = 0; attempt < 10 && !better; ++attempt)
        {
            std::vector<double> A = JtJ;
            double largest = 0.0;
            for (std::size_t a = 0; a < 5; ++a) largest = std::max(largest, JtJ[a * 5 + a]);
            for (std::size_t a = 0; a < 5; ++a) A[a * 5 + a] += lambda * std::max(JtJ[a * 5 + a], 1e-6 * largest);
            std::vector<double> d;
            if (!solveTiny(A, Jtr, 5, d)) break;
            std::array<double, 5> q = p;
            for (std::size_t a = 0; a < 5; ++a) q[a] += d[a];
            const double fresh = residuals(q, rh);
            if (std::isfinite(fresh) && fresh < cost)
            {
                const double improvement = cost - fresh;
                p = q;
                r = rh;
                cost = fresh;
                lambda = std::max(lambda * 0.3, 1e-9);
                better = true;
                if (improvement < 1e-10 * std::max(cost, 1e-30)) iteration = 1000;
            }
            else
                lambda *= 10.0;
        }
        if (!better) break;
    }

    TwoComponents z;
    z.early = p[1];
    z.late = p[3];
    if (!(z.early < 0.0) || !(z.late < 0.0) || z.early >= 1.3 * z.late) return std::nullopt;
    // equally loud where 10 lg A1 + s1 t = 10 lg A2 + s2 t
    z.kinkS = 10.0 * (p[0] - p[2]) / std::log(10.0) / (z.late - z.early);
    if (!(z.kinkS > 0.0) || z.kinkS >= static_cast<double>(m) * stepS) return std::nullopt;
    return z;
}

}  // namespace

Decay twoStage(std::span<const double> levelDb, double stepS, std::size_t from, std::size_t to)
{
    Decay a;
    if (to <= from || to - from < 20) return a;
    const std::size_t n = to - from;
    std::vector<double> e(n);
    for (std::size_t j = 0; j < n; ++j) e[j] = std::pow(10.0, levelDb[from + j] / 10.0);
    const std::size_t last = std::max<std::size_t>(1, n / 20);
    // at least 10 dB of decay of the partial: the energy of the first and the last 5 % of the range
    double startE = 0.0;
    double endE = 0.0;
    for (std::size_t j = 0; j < last; ++j)
    {
        startE += e[j];
        endE += e[n - 1 - j];
    }
    if (endE <= 0.0 || 10.0 * std::log10(startE / endE) < 10.0) return a;
    const double endLevel = median(std::vector<double>(levelDb.begin() + static_cast<std::ptrdiff_t>(to - last),
                                                       levelDb.begin() + static_cast<std::ptrdiff_t>(to)));
    std::size_t m = n;
    while (m > 0 && levelDb[from + m - 1] < endLevel + 10.0) --m;
    if (m < 20) m = n;  // a shallow falloff: without the cut before the end, otherwise too little would remain

    const auto schroeder = [](const std::vector<double>& energy) {
        std::vector<double> sum(energy.size() + 1, 0.0);
        for (std::size_t j = energy.size(); j-- > 0;) sum[j] = sum[j + 1] + energy[j];
        return sum;
    };
    const std::vector<double> E = schroeder(e);
    if (E[0] <= 0.0) return a;
    std::vector<double> t(m);
    std::vector<double> L(m);
    for (std::size_t j = 0; j < m; ++j)
    {
        t[j] = static_cast<double>(from + j) * stepS;
        L[j] = 10.0 * std::log10(std::max(E[j], 1e-300) / E[0]);
    }
    const StraightLines straightLines(t, L);
    const StraightLines::StraightLine singleLine = straightLines.fitOver(0, m);
    if (singleLine.slope >= 0.0) return a;
    a.detected = true;
    a.fromS = t[0];
    a.toS = static_cast<double>(to - 1) * stepS;
    a.t60Early = a.t60Late = -60.0 / singleLine.slope;

    // the early stage may be short (on the grand piano often one second out of twenty, finding S152 on
    // Salamander), the late one at least a fifth: otherwise the transition into the floor "detects" a
    // short second stage
    const std::size_t marginEarly = std::max<std::size_t>(10, m / 20);
    const std::size_t marginLate = std::max<std::size_t>(10, m / 5);
    if (marginEarly + marginLate > m) return a;
    double bestResidual = singleLine.rest;
    std::size_t kink = 0;
    StraightLines::StraightLine late;
    for (std::size_t j = marginEarly; j + marginLate <= m; ++j)
    {
        const StraightLines::StraightLine g1 = straightLines.fitOver(0, j);
        const StraightLines::StraightLine g2 = straightLines.fitOver(j, m);
        if (g1.rest + g2.rest < bestResidual)
        {
            bestResidual = g1.rest + g2.rest;
            kink = j;
            late = g2;
        }
    }
    if (kink == 0 || bestResidual >= 0.5 * singleLine.rest || late.slope >= 0.0) return a;

    // the early stage: subtract the energy of the late straight line, integrate the remainder again
    const double frameFactor = 1.0 - std::pow(10.0, late.slope * stepS / 10.0);
    std::vector<double> rest(n);
    for (std::size_t j = 0; j < n; ++j)
    {
        const double tj = static_cast<double>(from + j) * stepS;
        const double lateEnergy = E[0] * std::pow(10.0, (late.intercept + late.slope * tj) / 10.0) * frameFactor;
        rest[j] = std::max(e[j] - lateEnergy, 0.0);
    }
    const std::vector<double> R = schroeder(rest);
    if (R[0] <= 0.0) return a;
    std::vector<double> tf;
    std::vector<double> lf;
    for (std::size_t j = 0; j < m; ++j)
    {
        const double l = 10.0 * std::log10(std::max(R[j], 1e-300) / R[0]);
        if (l < -20.0 && tf.size() >= 5) break;
        tf.push_back(t[j]);
        lf.push_back(l);
    }
    const StraightLines::StraightLine early = StraightLines(tf, lf).fitOver(0, tf.size());
    if (early.slope >= 0.0 || early.slope >= 1.3 * late.slope) return a;

    // the late stage likewise: subtract the energy of the early straight line, integrate the remainder again —
    // otherwise the tail of the early one makes the late one steeper behind the kink
    const double earlyFactor = 1.0 - std::pow(10.0, early.slope * stepS / 10.0);
    std::vector<double> rest2(n);
    for (std::size_t j = 0; j < n; ++j)
    {
        const double tj = static_cast<double>(from + j) * stepS;
        const double earlyEnergy = R[0] * std::pow(10.0, (early.intercept + early.slope * tj) / 10.0) * earlyFactor;
        rest2[j] = std::max(e[j] - earlyEnergy, 0.0);
    }
    const std::vector<double> R2 = schroeder(rest2);
    double lateSlope = late.slope;
    if (R2[kink] > 0.0)
    {
        std::vector<double> ls(m - kink);
        for (std::size_t j = kink; j < m; ++j) ls[j - kink] = 10.0 * std::log10(std::max(R2[j], 1e-300) / R2[kink]);
        const StraightLines::StraightLine g = StraightLines(std::span<const double>(t).subspan(kink), ls).fitOver(0, ls.size());
        if (g.slope < 0.0) lateSlope = g.slope;
    }
    a.twoStage = true;
    a.kinkS = t[kink];
    a.t60Early = -60.0 / early.slope;
    a.t60Late = -60.0 / lateSlope;
    // KQ32 a: the straight lines are the starting value, the decay times and the kink come from the two components
    // over the whole range (n frames), not only up to `m`: the cut before the end keeps the floor out of the straight
    // lines, while the fit carries it itself (B) — with the cut, where the range ends while still in the late stage, it
    // lacked most of this stage (Salamander D#4 v12: m = 235 of 645 frames, kink 0.14 instead of 2.3 s; S203)
    if (const std::optional<TwoComponents> z = twoComponents(e, E, n, kink, stepS, early.slope, lateSlope))
    {
        a.t60Early = -60.0 / z->early;
        a.t60Late = -60.0 / z->late;
        a.kinkS = t[0] + z->kinkS;
    }
    return a;
}

std::vector<double> residualAroundSteps(std::span<const double> levelDb, double stepS, std::size_t from, std::size_t to,
                                        const Decay& a)
{
    std::vector<double> t(levelDb.size());
    for (std::size_t i = 0; i < t.size(); ++i) t[i] = static_cast<double>(i) * stepS;
    const StraightLines straightLines(t, levelDb);
    std::vector<double> rest;
    rest.reserve(to - from);
    if (a.twoStage)
    {
        const auto kink = static_cast<std::size_t>(std::lround(a.kinkS / stepS));
        const StraightLines::StraightLine g1 = straightLines.fitOver(from, kink);
        const StraightLines::StraightLine g2 = straightLines.fitOver(kink, to);
        for (std::size_t i = from; i < to; ++i)
        {
            const StraightLines::StraightLine& g = i < kink ? g1 : g2;
            rest.push_back(levelDb[i] - (g.intercept + g.slope * t[i]));
        }
    }
    else
    {
        const StraightLines::StraightLine g = straightLines.fitOver(from, to);
        for (std::size_t i = from; i < to; ++i) rest.push_back(levelDb[i] - (g.intercept + g.slope * t[i]));
    }
    return rest;
}

Forward envelopeForward(std::span<const double> levelDb, double stepS, std::size_t highest, std::size_t from,
                                     std::size_t to, double forwardS, const Decay& a)
{
    Forward v;
    to = std::min(to, levelDb.size());
    const auto frameCount = static_cast<std::size_t>(std::lround(forwardS / stepS));
    const std::size_t end = std::min(to, highest + frameCount + 1);
    if (end > highest + 10)
    {
        std::vector<double> zt;
        std::vector<double> zl;
        for (std::size_t j = highest; j < end; ++j)
        {
            zt.push_back(static_cast<double>(j) * stepS);
            zl.push_back(levelDb[j]);
        }
        const StraightLines::StraightLine g = StraightLines(zt, zl).fitOver(0, zt.size());
        if (g.slope < 0.0)
        {
            v.detected = true;
            v.t60 = -60.0 / g.slope;
            v.toS = static_cast<double>(end - highest) * stepS;
        }
    }
    if (a.twoStage && to > from)
    {
        const auto kink = static_cast<std::size_t>(std::lround(a.kinkS / stepS));
        if (kink > from && kink < to)
        {
            double total = 0.0;
            double rest = 0.0;
            for (std::size_t j = from; j < to; ++j)
            {
                const double e = std::pow(10.0, levelDb[j] / 10.0);
                total += e;
                if (j >= kink) rest += e;
            }
            if (total > 0.0 && rest > 0.0)
            {
                v.kinkDetected = true;
                v.kinkDepthDb = 10.0 * std::log10(rest / total);
            }
        }
    }
    return v;
}

Beating findBeating(std::span<const double> rest, double stepS, double toHz)
{
    Beating s;
    const double duration = static_cast<double>(rest.size()) * stepS;
    const double from = 2.0 / duration;
    const double to = std::min(toHz, 0.25 / stepS);
    if (rest.size() < 20 || from >= to) return s;
    const double step = 0.1 / duration;
    std::vector<double> power;
    std::vector<double> amplitude;
    for (double f = from; f <= to; f += step)
    {
        std::complex<double> sum{};
        const std::complex<double> rotate = std::polar(1.0, -2.0 * std::numbers::pi * f * stepS);
        std::complex<double> pointer{1.0, 0.0};
        for (const double r : rest)
        {
            sum += r * pointer;
            pointer *= rotate;
        }
        power.push_back(std::norm(sum));
        amplitude.push_back(2.0 * std::abs(sum) / static_cast<double>(rest.size()));
    }
    const auto best = static_cast<std::size_t>(std::max_element(power.begin(), power.end()) - power.begin());
    std::vector<double> sorted = power;
    std::nth_element(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(sorted.size() / 2), sorted.end());
    const double median = sorted[sorted.size() / 2];
    double delta = 0.0;
    if (best > 0 && best + 1 < power.size())
    {
        const double a = power[best - 1];
        const double b = power[best];
        const double c = power[best + 1];
        const double denominator = a - 2.0 * b + c;
        if (denominator < 0.0) delta = std::clamp(0.5 * (a - c) / denominator, -0.5, 0.5);
    }
    s.frequency = from + (static_cast<double>(best) + delta) * step;
    s.depthDb = 2.0 * amplitude[best];
    s.detected = s.depthDb >= 1.0 && power[best] >= 10.0 * median;
    if (!s.detected) return s;

    // the depth of the dips (TB1 a): every full period contains one peak and one dip
    const double period = 1.0 / (s.frequency * stepS);
    std::vector<double> depths;
    for (std::size_t i = 0;; ++i)
    {
        const auto start = static_cast<std::size_t>(std::lround(static_cast<double>(i) * period));
        const auto end = static_cast<std::size_t>(std::lround(static_cast<double>(i + 1) * period));
        if (end > rest.size() || end <= start) break;
        const auto [bottom, top] = std::minmax_element(rest.begin() + static_cast<std::ptrdiff_t>(start),
                                                       rest.begin() + static_cast<std::ptrdiff_t>(end));
        depths.push_back(*top - *bottom);
    }
    if (!depths.empty())
    {
        const auto center = depths.begin() + static_cast<std::ptrdiff_t>(depths.size() / 2);
        std::nth_element(depths.begin(), center, depths.end());
        s.dipDb = *center;
    }
    return s;
}

double median(std::vector<double> values)
{
    if (values.empty()) return 0.0;
    const auto center = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
    std::nth_element(values.begin(), center, values.end());
    return *center;
}
}  // namespace detail

Result measureTone(std::span<const double> tone, int rate, double nominalFrequency, const lumi::core_models::Fft& fft,
                     const Settings& settings)
{
    Result e;
    e.rate = rate;
    e.stepS = settings.stepS;
    if (tone.empty() || rate <= 0 || nominalFrequency <= 0.0) return e;

    // 1. onset
    double peak = 0.0;
    for (const double x : tone) peak = std::max(peak, std::abs(x));
    if (peak <= 0.0) return e;
    std::size_t onset = 0;
    while (onset < tone.size() && std::abs(tone[onset]) <= 0.01 * peak) ++onset;
    e.onsetS = static_cast<double>(onset) / rate;

    // 2. frequencies and B from the long spectrum
    const auto longFrom = static_cast<std::ptrdiff_t>(onset + static_cast<std::size_t>(0.05 * rate));
    const std::size_t available = tone.size() > static_cast<std::size_t>(longFrom) ? tone.size() - static_cast<std::size_t>(longFrom) : 0;
    const auto longRequest = static_cast<std::size_t>(std::max(1.0, 40.0 / nominalFrequency) * rate);
    const std::size_t longLength = std::min(available, longRequest);
    if (longLength < 1024) return e;
    const std::size_t longN = 4 * lumi::core_models::powerOfTwoFrom(longLength);
    detail::Spectrum longSpectrum(fft, longLength, longN);
    longSpectrum.compute(tone, longFrom);
    std::vector<double> all(longSpectrum.bins());
    for (std::size_t i = 0; i < all.size(); ++i) all[i] = longSpectrum.binDb(i);
    const double baseDb = detail::median(all);
    const double binHz = static_cast<double>(rate) / static_cast<double>(longN);

    std::vector<int> ks;
    std::vector<double> fs;
    detail::Inharmonicity ih{true, nominalFrequency, 0.0, 0.0};
    int missingCount = 0;
    for (int k = 1; k <= settings.highestPartial && missingCount < 5; ++k)
    {
        const double expected = k * ih.f0 * std::sqrt(1.0 + ih.b * k * k);
        if (expected + 0.25 * ih.f0 >= 0.45 * rate) break;
        const double bottom = k * nominalFrequency * std::exp2(-settings.tuningCent / 1200.0);
        const double top = k * nominalFrequency * std::sqrt((1.0 + settings.bMax * k * k) / (1.0 + settings.bMax)) *
                            std::exp2(settings.tuningCent / 1200.0);
        const double fromHz = std::max(expected - 0.25 * ih.f0, bottom);
        const double toHz = std::min(expected + 0.25 * ih.f0, top);
        if (fromHz >= toHz)
        {
            ++missingCount;
            continue;
        }
        const auto from = static_cast<std::size_t>(std::max(0.0, fromHz / binHz));
        const auto to = static_cast<std::size_t>(toHz / binHz);
        const auto [position, level] = longSpectrum.peak(from, to);
        if (level < baseDb + settings.peakAboveMedianDb)
        {
            ++missingCount;
            continue;
        }
        ks.push_back(k);
        fs.push_back(position * binHz);
        if (ks.size() >= 2)
        {
            std::vector<bool> valid;
            const detail::Inharmonicity fresh = detail::fitInharmonicityRobust(ks, fs, valid);
            if (!valid.back())
            {
                // the peak does not fit into the series: a foreign one, not a partial
                ks.pop_back();
                fs.pop_back();
                ++missingCount;
                continue;
            }
            if (fresh.detected && fresh.b > -1e-3) ih = fresh;
        }
        else
            ih.f0 = fs.back() / k;
        missingCount = 0;
    }
    // finally without the outliers that only became visible with more partials
    if (ks.size() >= 3)
    {
        std::vector<bool> valid;
        (void)detail::fitInharmonicityRobust(ks, fs, valid);
        std::vector<int> kk;
        std::vector<double> ff;
        for (std::size_t i = 0; i < ks.size(); ++i)
            if (valid[i])
            {
                kk.push_back(ks[i]);
                ff.push_back(fs[i]);
            }
        ks = std::move(kk);
        fs = std::move(ff);
    }
    if (ks.empty()) return e;
    const detail::Inharmonicity end = detail::fitInharmonicity(ks, fs);
    e.f0 = end.detected ? end.f0 : fs.front() / ks.front();
    e.b = end.detected ? end.b : 0.0;
    e.bError = end.bError;
    e.detected = true;

    // 3. envelopes
    const double windowS = std::clamp(settings.windowPeriods / e.f0, 0.02, 0.5);
    const auto windowL = static_cast<std::size_t>(windowS * rate);
    const std::size_t shortN = lumi::core_models::powerOfTwoFrom(windowL);
    const double shortBinHz = static_cast<double>(rate) / static_cast<double>(shortN);
    const auto step = static_cast<std::size_t>(std::max(1.0, settings.stepS * rate));
    const std::size_t frameCount = (tone.size() - onset) / step;
    detail::Spectrum brief(fft, windowL, shortN);
    e.partials.resize(ks.size());
    for (std::size_t i = 0; i < ks.size(); ++i)
    {
        e.partials[i].k = ks[i];
        e.partials[i].frequency = fs[i];
        e.partials[i].levelDb.reserve(frameCount);
    }
    std::vector<std::vector<double>> whiteNoise(ks.size());
    for (std::size_t r = 0; r < frameCount; ++r)
    {
        const auto center = static_cast<std::ptrdiff_t>(onset + r * step);
        brief.compute(tone, center - static_cast<std::ptrdiff_t>(windowL / 2));
        for (std::size_t i = 0; i < ks.size(); ++i)
        {
            const double bin = fs[i] / shortBinHz;
            const auto [position, level] = brief.peak(static_cast<std::size_t>(std::max(0.0, bin - 1.0)),
                                                     static_cast<std::size_t>(bin + 1.0));
            (void)position;
            e.partials[i].levelDb.push_back(level);
            // the floor on both sides: noise and the leakage of the other partials
            const double bottom = i > 0 && ks[i - 1] == ks[i] - 1 ? fs[i - 1] : fs[i] - e.f0;
            const double top = i + 1 < ks.size() && ks[i + 1] == ks[i] + 1 ? fs[i + 1] : fs[i] + e.f0;
            double noiseFloor = -300.0;
            for (const double centerHz : {0.5 * (bottom + fs[i]), 0.5 * (fs[i] + top)})
            {
                const auto b = static_cast<std::ptrdiff_t>(std::lround(centerHz / shortBinHz));
                for (std::ptrdiff_t d = -1; d <= 1; ++d)
                    if (b + d > 0) noiseFloor = std::max(noiseFloor, brief.binDb(static_cast<std::size_t>(b + d)));
            }
            whiteNoise[i].push_back(noiseFloor);
        }
    }

    // 4. to 5. per partial
    const auto stroke = static_cast<std::size_t>(std::ceil(0.5 * windowS / settings.stepS));
    const auto startFrames = static_cast<std::size_t>(settings.startToS / settings.stepS);
    for (std::size_t i = 0; i < e.partials.size(); ++i)
    {
        Partial& t = e.partials[i];
        if (t.levelDb.empty()) continue;
        const std::vector<double>& r = whiteNoise[i];
        t.whiteNoiseDb = detail::median(std::vector<double>(r.begin() + static_cast<std::ptrdiff_t>(2 * r.size() / 3), r.end()));
        const std::size_t toStart = std::min(t.levelDb.size(), startFrames + 1);
        t.startDb = *std::max_element(t.levelDb.begin(), t.levelDb.begin() + static_cast<std::ptrdiff_t>(toStart));

        const std::size_t search = std::min(t.levelDb.size(), static_cast<std::size_t>(0.5 / settings.stepS) + 1);
        const auto highest = static_cast<std::size_t>(std::max_element(t.levelDb.begin(), t.levelDb.begin() + static_cast<std::ptrdiff_t>(search)) -
                                                        t.levelDb.begin());
        const std::size_t from = highest + stroke;
        // the range ends where the partial was last `limitDb` above the floor — the floor
        // falls along if it is leakage of the others; both averaged over ±5 frames, so that a
        // single peak in the noise does not keep the range open
        // averaged in energy, not in dB: the dips of a beating would pull a mean in dB far down and
        // end the range too early (finding S152, N1 a)
        const auto smooth = [](const std::vector<double>& v, std::size_t j) {
            const std::size_t a = j >= 5 ? j - 5 : 0;
            const std::size_t b = std::min(v.size(), j + 6);
            double s = 0.0;
            for (std::size_t m = a; m < b; ++m) s += std::pow(10.0, v[m] / 10.0);
            return 10.0 * std::log10(std::max(s / static_cast<double>(b - a), 1e-300));
        };
        std::size_t to = t.levelDb.size();
        while (to > from && smooth(t.levelDb, to - 1) <= smooth(r, to - 1) + settings.limitDb) --to;
        // US6 a: at most down to `lowerLimitDb` below the peak — from the end, so that a deep dip before it does not end
        // the range
        while (to > from && smooth(t.levelDb, to - 1) < t.levelDb[highest] - settings.lowerLimitDb) --to;
        // The middle between the partials lies in the zeros of the window towards the neighbors
        // and underestimates the floor at the partial. Hence also its own floor (after Lundeby): the
        // median of the last 10 % is the floor if a straight line down to `limitDb` above it would arrive clearly
        // below it at the end of the recording — otherwise the partial is still falling there.
        if (to > from)
        {
            const std::size_t tenths = std::max<std::size_t>(1, t.levelDb.size() / 10);
            const double own = detail::median(std::vector<double>(t.levelDb.end() - static_cast<std::ptrdiff_t>(tenths), t.levelDb.end()));
            std::size_t ownStart = to;
            while (ownStart > from && smooth(t.levelDb, ownStart - 1) <= own + settings.limitDb) --ownStart;
            if (ownStart > from + 10)
            {
                // the straight line over the last 30 % before the candidate: is the late part still falling? — over the
                // whole range a steep early stage would make it too steep, and the end of a tone still falling would be
                // taken for the floor (finding S152, N1 a)
                std::vector<double> times(t.levelDb.size());
                for (std::size_t j = 0; j < times.size(); ++j) times[j] = static_cast<double>(j) * settings.stepS;
                const std::size_t lateFrom = std::min(ownStart - 10, from + 7 * (ownStart - from) / 10);
                const detail::StraightLines::StraightLine g = detail::StraightLines(times, t.levelDb).fitOver(lateFrom, ownStart);
                if (g.intercept + g.slope * times.back() < own - 3.0)
                {
                    to = ownStart;
                    t.whiteNoiseDb = std::max(t.whiteNoiseDb, own);
                }
            }
        }
        t.floorDb = r;
        if (to > from)
        {
            t.rangeFrom = from;
            t.rangeTo = to;
        }
        // 7. the forward envelope (HU2 a): the straight line from the peak over `forwardS` — even without a decay time
        t.forward = detail::envelopeForward(t.levelDb, settings.stepS, highest, from, to, settings.forwardS, Decay{});
        if (to <= from || static_cast<double>(to - from) * settings.stepS < 0.3) continue;
        t.decay = detail::twoStage(t.levelDb, settings.stepS, from, to);
        // with two stages also the depth of the kink
        t.forward = detail::envelopeForward(t.levelDb, settings.stepS, highest, from, to, settings.forwardS, t.decay);
        if (!t.decay.detected) continue;
        const std::vector<double> rest = detail::residualAroundSteps(t.levelDb, settings.stepS, from, to, t.decay);
        t.beating = detail::findBeating(rest, settings.stepS, std::min(settings.beatingToHz, 0.5 / windowS));
    }

    // 6. decay over frequency
    std::vector<double> omega2;
    std::vector<double> sigma;
    for (const Partial& t : e.partials)
    {
        if (!t.decay.detected) continue;
        const double w = 2.0 * std::numbers::pi * t.frequency;
        omega2.push_back(w * w);
        sigma.push_back(std::log(1000.0) / t.decay.t60Early);
    }
    if (omega2.size() >= 3)
    {
        const detail::StraightLines straightLines(omega2, sigma);
        const detail::StraightLines::StraightLine g = straightLines.fitOver(0, omega2.size());
        e.sigmaB1 = g.intercept;
        e.sigmaB3 = g.slope;
        const double w1 = 2.0 * std::numbers::pi * e.f0 * std::sqrt(1.0 + e.b);
        const double s1 = g.intercept + g.slope * w1 * w1;
        const double s10 = g.intercept + g.slope * 100.0 * w1 * w1;
        if (s1 > 0.0 && s10 > 0.0)
        {
            e.highDetected = true;
            e.highDecay = s1 / s10;
        }
    }
    return e;
}

DecayCurve schroederCurve(const Partial& t, double stepS, std::size_t from, std::size_t end, double gridS,
                                   bool subtractFloor, double marginS)
{
    DecayCurve k;
    k.gridS = gridS;
    end = std::min(end, t.levelDb.size());
    const auto q = static_cast<std::size_t>(std::max(1L, std::lround(gridS / stepS)));
    const std::size_t start = (from + q - 1) / q * q;
    k.firstPoint = start / q;
    if (start >= end) return k;
    std::size_t n = end - start;
    std::vector<double> sum(n + 1, 0.0);
    std::size_t lastEnergy = 0;  // behind the last frame with energy above the floor the curve is over
    for (std::size_t j = n; j-- > 0;)
    {
        double e = std::pow(10.0, t.levelDb[start + j] / 10.0);
        if (subtractFloor && start + j < t.floorDb.size()) e = std::max(0.0, e - std::pow(10.0, t.floorDb[start + j] / 10.0));
        if (e > 0.0 && lastEnergy == 0) lastEnergy = j + 1;
        sum[j] = sum[j + 1] + e;
    }
    if (sum[0] <= 0.0) return k;
    // if the partial falls below the floor before the end (on the model: partial 1 below the leakage of a slower neighbor,
    // finding S155 on MIDI 48), the curve ends there — otherwise it would stay flat afterwards, and a comparison of
    // truncated curves would divide zero by zero there
    n = lastEnergy;
    for (std::size_t j = 0; j < n; j += q) k.db.push_back(10.0 * std::log10(std::max(sum[j], 1e-300) / sum[0]));

    // K6-1 a: both sides are integrated up to the same end and carry the same truncation; only the last
    // points average over too few frames
    const auto rim = static_cast<std::size_t>(std::lround(marginS / stepS));
    const std::size_t validEnd = n > rim ? n - rim : 0;
    k.validCount = std::min(k.db.size(), (validEnd + q - 1) / q);
    return k;
}

Autocovariance autocovariance(const Partial& t, double stepS, std::size_t from, std::size_t to, double toS,
                                   double gridS, double smoothS)
{
    Autocovariance a;
    a.gridS = gridS;
    to = std::min(to, t.levelDb.size());
    if (to <= from + 2) return a;
    const std::size_t n = to - from;
    std::vector<double> sum(n + 1, 0.0);
    for (std::size_t j = 0; j < n; ++j) sum[j + 1] = sum[j] + t.levelDb[from + j];
    const auto half = static_cast<std::size_t>(std::lround(0.5 * smoothS / stepS));
    std::vector<double> rest(n);
    for (std::size_t j = 0; j < n; ++j)
    {
        // the mean in dB, centered and shortened symmetrically at the edge: a decay that is straight in dB leaves no
        // residual
        const std::size_t h = std::min({half, j, n - 1 - j});
        const double mean = (sum[j + h + 1] - sum[j - h]) / static_cast<double>(2 * h + 1);
        rest[j] = t.levelDb[from + j] - mean;
    }
    double meanValue = 0.0;
    for (const double r : rest) meanValue += r;
    meanValue /= static_cast<double>(n);
    for (double& r : rest) r -= meanValue;
    const auto q = static_cast<std::size_t>(std::max(1L, std::lround(gridS / stepS)));
    const auto maximum = static_cast<std::size_t>(std::min(toS / stepS, 0.5 * static_cast<double>(n)));
    for (std::size_t tau = 0; tau <= maximum; tau += q)
    {
        double s = 0.0;
        for (std::size_t j = 0; j + tau < n; ++j) s += rest[j] * rest[j + tau];
        a.db2.push_back(s / static_cast<double>(n - tau));
    }
    return a;
}

std::size_t endBeforeFade(std::span<const double> tone, int rate)
{
    const auto frameCount = static_cast<std::size_t>(0.05 * rate);
    const std::size_t n = frameCount == 0 ? 0 : tone.size() / frameCount;
    if (n < 40) return tone.size();
    std::vector<double> t(n);
    std::vector<double> level(n);
    for (std::size_t r = 0; r < n; ++r)
    {
        double s = 0.0;
        for (std::size_t i = r * frameCount; i < (r + 1) * frameCount; ++i) s += tone[i] * tone[i];
        t[r] = static_cast<double>(r);
        level[r] = 10.0 * std::log10(std::max(s / static_cast<double>(frameCount), 1e-30));
    }
    const detail::StraightLines straightLines(t, level);
    const detail::StraightLines::StraightLine g = straightLines.fitOver(4 * n / 10, 7 * n / 10);
    // from the back: the largest upward deviation from each position on
    double highest = -1e9;
    std::size_t fade = n;
    for (std::size_t r = n; r-- > 7 * n / 10;)
    {
        highest = std::max(highest, level[r] - (g.intercept + g.slope * t[r]));
        if (highest < -3.0) fade = r;
    }
    if (fade == n) return tone.size();
    const std::size_t previous = fade * frameCount > static_cast<std::size_t>(rate) ? fade * frameCount - static_cast<std::size_t>(rate) : 0;
    return std::max(previous, 7 * n / 10 * frameCount);
}

double levelAtStart(std::span<const double> tone, int rate, double onsetS, double durationS)
{
    const auto from = static_cast<std::size_t>(onsetS * rate);
    const std::size_t to = std::min(tone.size(), from + static_cast<std::size_t>(durationS * rate));
    if (to <= from) return -300.0;
    double sum = 0.0;
    for (std::size_t i = from; i < to; ++i) sum += tone[i] * tone[i];
    return detail::db(std::sqrt(2.0 * sum / static_cast<double>(to - from)));
}

double directSoundDb(std::span<const double> tone, int rate, double onsetS, double shortS, double longS)
{
    const auto from = static_cast<std::size_t>(onsetS * rate);
    const std::size_t center = std::min(tone.size(), from + static_cast<std::size_t>(shortS * rate));
    const std::size_t to = std::min(tone.size(), from + static_cast<std::size_t>(longS * rate));
    if (center <= from || to <= center) return 0.0;
    double front = 0.0;
    double back = 0.0;
    for (std::size_t i = from; i < center; ++i) front += tone[i] * tone[i];
    for (std::size_t i = center; i < to; ++i) back += tone[i] * tone[i];
    front /= static_cast<double>(center - from);
    back /= static_cast<double>(to - center);
    return 10.0 * std::log10(std::max(front, 1e-30) / std::max(back, 1e-30));
}

std::vector<double> thirdOctaveCenters()
{
    std::vector<double> m;
    for (int i = -15; i <= 10; ++i) m.push_back(1000.0 * std::exp2(i / 3.0));
    return m;
}

std::vector<double> thirdOctaveLevels(std::span<const double> tone, int rate, double onsetS, const lumi::core_models::Fft& fft,
                                     double durationS)
{
    const auto from = static_cast<std::size_t>(onsetS * rate);
    const std::size_t length = std::min(tone.size() > from ? tone.size() - from : 0, static_cast<std::size_t>(durationS * rate));
    std::vector<double> level(thirdOctaveCenters().size(), -300.0);
    if (length < 256) return level;
    const std::size_t n = lumi::core_models::powerOfTwoFrom(length);
    std::vector<double> time(n, 0.0);
    for (std::size_t i = 0; i < length; ++i)
        time[i] = tone[from + i] * (0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(length - 1)));
    std::vector<std::complex<double>> spectrum(n / 2 + 1);
    fft.forward(time, spectrum);
    const double binHz = static_cast<double>(rate) / static_cast<double>(n);
    const std::vector<double> centers = thirdOctaveCenters();
    for (std::size_t b = 0; b < centers.size(); ++b)
    {
        const auto bottom = static_cast<std::size_t>(std::ceil(centers[b] * std::exp2(-1.0 / 6.0) / binHz));
        const auto top = static_cast<std::size_t>(std::floor(centers[b] * std::exp2(1.0 / 6.0) / binHz));
        double power = 0.0;
        for (std::size_t i = bottom; i <= std::min(top, spectrum.size() - 1); ++i) power += std::norm(spectrum[i]);
        level[b] = 10.0 * std::log10(std::max(power / static_cast<double>(length), 1e-30));
    }
    return level;
}

std::vector<Phantom> phantoms(std::span<const double> tone, int rate, const Result& e, const lumi::core_models::Fft& fft,
                                     int toN, double durationS)
{
    std::vector<Phantom> list;
    if (!e.detected) return list;
    const auto from = static_cast<std::ptrdiff_t>((e.onsetS + 0.05) * rate);
    const std::size_t available = tone.size() > static_cast<std::size_t>(from) ? tone.size() - static_cast<std::size_t>(from) : 0;
    const std::size_t length = std::min(available, static_cast<std::size_t>(durationS * rate));
    if (length < 4096) return list;
    const std::size_t n = 2 * lumi::core_models::powerOfTwoFrom(length);
    detail::Spectrum spectrum(fft, length, n);
    spectrum.compute(tone, from);
    std::vector<double> all(spectrum.bins());
    for (std::size_t i = 0; i < all.size(); ++i) all[i] = spectrum.binDb(i);
    const double median = detail::median(all);
    const double binHz = static_cast<double>(rate) / static_cast<double>(n);
    const double resolution = 4.0 * static_cast<double>(rate) / static_cast<double>(length);
    for (int k = 4; k <= toN; k += 2)
    {
        const Partial* half = e.partial(k / 2);
        const Partial* transverse = e.partial(k);
        if (half == nullptr || transverse == nullptr) continue;
        const double fp = 2.0 * half->frequency;
        if (transverse->frequency - fp < resolution) continue;
        const double extent = 0.25 * resolution;
        const auto [sp, pp] = spectrum.peak(static_cast<std::size_t>((fp - extent) / binHz), static_cast<std::size_t>((fp + extent) / binHz));
        const auto [sq, pq] = spectrum.peak(static_cast<std::size_t>((transverse->frequency - extent) / binHz),
                                              static_cast<std::size_t>((transverse->frequency + extent) / binHz));
        (void)sq;
        if (pp < median + 10.0) continue;
        list.push_back({k, sp * binHz, pp - pq});
    }
    return list;
}

}  // namespace lumi::measure
