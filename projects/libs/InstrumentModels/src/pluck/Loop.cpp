/**
 * @file Loop.cpp
 * @brief The string loop of the core `pluckedString` algorithm version 2 (34k-7d-4 (a)) — see header
 */
#include "InstrumentModels/pluck/Loop.hpp"

#include "InstrumentCore/LeastSquares.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentModels/pluck/ModeStep.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <numbers>
#include <stdexcept>

namespace lumi::core_models::pluck
{

namespace
{
using cplx = std::complex<double>;
constexpr double kPi = std::numbers::pi;
constexpr cplx kI{0.0, 1.0};

/// ∫₀ᴸ y₀(x) e^(−i κ x) dx for the triangle y₀ (peak d at a, zero at both ends), in closed form.
cplx triangleIntegral(cplx kappa, double a, double L, double d)
{
    const cplx Ea = std::exp(-kI * kappa * a), EL = std::exp(-kI * kappa * L);
    return d * (Ea - 1.0) / (a * kappa * kappa) - d * (EL - Ea) / ((L - a) * kappa * kappa);
}

/// The impedance of the string at the bridge in the tick: fixed √(T μ), that of the long waves without stiffness.
double impedanceAtSample(const roundtrip::StringValues& sa)
{
    return std::sqrt(sa.tension * sa.mass);
}

/// The source g(ω) of a string (`source` of the reference, velocity as a force impulse); `filter` the factor of the
/// source filter at this ω (tilt per velocity level and band limit, causal: `causalSourceFilter`, VL2 a, VL5 a).
///
/// ZT1 a (S225): the force at the bridge is z (2 v⁺ − u) with fixed z (`impedanceAtSample`), the source v⁺ ∝ f / (2
/// z(ω)). With z(ω) = T k / ω of the reference the force contained z / z(ω) — on stiff strings above 4 kHz up to +2 dB
/// (harpsichord 36 +0.10 LU at the listening point). The source therefore takes out the share of the stiffness: it
/// computes with z(ω) · √(T′μ) / (T′ k_vf / ω). The loss stays in — it cancels with the one in k (with fixed z alone a
/// share ∝ 1/ω remained at low frequencies).
///
/// ZI1 a (S225): the stiff string is hinged at the bridge. Its force at the rigid bridge is f (1 + x) / (1 + 2 x) = f
/// v_ph / v_g with x = EI′ k² / T′ — the source carries this factor. The impedance at the bridge √(T μ) [(1 + x)^1.5 +
/// i x^1.5] / (1 + 2 x) lies close to the fixed √(T μ) (at the listening point ≤ 0.006 LU;
/// `proben/2026-11-29_S225_impedanz_steife_saite.txt`).
cplx sourceAt(const roundtrip::StringValues& sa, double L, const PluckSpec& z, cplx w, cplx filter, double R, double a,
               const roundtrip::CausalLossOnStraightLine& loss, const roundtrip::CausallyFitted& fitted)
{
    const Wave wl = waveAt(sa, w, loss, fitted);
    const cplx z0 = wl.z0 * wl.zLongWave / wl.zLossless * (1.0 + 2.0 * wl.stiffness) / (1.0 + wl.stiffness);
    const double T = sa.tension, m = sa.mass, xp = z.place, d = z.displacement;
    if (z.endTempo > 0.0)
    {
        // 34k-8d-3 (ZG8 a): the velocity of the string end (hammer-on, tapping), v_end e^(−i k L). With fixed z (ZT1 a) and
        // hinged stiffness (ZI1 a) the force at the bridge carries, like the force sources above, z_r / z_long with the
        // lossless z: the factor z_vf (1 + x)² / ((1 + 2 x) z_long)
        const double tau = z.endHeight / z.endTempo;
        const cplx x = wl.stiffness;
        const cplx v = -z.endHeight * (1.0 - std::exp(-kI * w * tau)) / (kI * w * tau) * filter;
        return v * std::exp(-kI * wl.k * L) * wl.zLossless * (1.0 + x) * (1.0 + x) / ((1.0 + 2.0 * x) * wl.zLongWave);
    }
    if (z.partial >= 2)
    {
        // 34k-8d-2 (ZG5 a): the flageolet — the n images of the same force step, plus the fingertip as a low-pass
        // (together with the finger width one Gaussian). An image at x_m = x_p + 2 L m / n (folded to 0 … 2 L)
        // contributes at the rigid nut, mirrored or not, (e^(−i k x_m) − e^(−i k (2 L − x_m))) / n (`flageoletImages`):
        // the phases as a series with the step e^(−i k 2 L / n), when folding times e^(2 i k L) = step^(−n). A
        // flageolet exists only with a string set, never with a buff stop
        const cplx arg2 = w * w * (z.width * z.width + z.fingertipWidth * z.fingertipWidth) / (T / m);
        const cplx fb = -(T * d * L / (xp * (L - xp))) / (kI * w) * std::exp(-arg2) * filter;
        const int n = z.partial;
        const cplx step = std::exp(-kI * wl.k * (2.0 * L / n));
        cplx roundTrip = step;
        for (int j = 1; j < n; ++j) roundTrip *= step;
        const cplx forwardStart = std::exp(-kI * wl.k * xp);
        cplx forward = forwardStart, her = roundTrip / forwardStart, sumForward{0.0}, sumBackward{0.0};  // her = e^(−i k (2 L − x_m))
        const cplx backwardStep = 1.0 / step;
        bool folded = false;
        for (int j = 0; j < n; ++j)
        {
            if (!folded && xp + 2.0 * L * j / n >= 2.0 * L)
            {
                forward *= 1.0 / roundTrip;  // x_m − 2 L
                her *= roundTrip;
                folded = true;
            }
            sumForward += forward;
            sumBackward += her;
            forward *= step;
            her *= backwardStep;
        }
        return fb / (2.0 * z0) * (sumForward - sumBackward) / static_cast<double>(n);
    }
    const cplx arg = w * z.width / std::sqrt(T / m);
    const cplx wide = std::exp(-(arg * arg)) * filter;
    const cplx f = -(T * d * L / (xp * (L - xp))) / (kI * w) * wide;
    const bool felt = R > 0.0;  // buff stop: the reflection at the nut
    const cplx rho = felt ? nutAt(wl.k, wl.z0, R, a) : cplx(-1.0);
    cplx g = felt ? f / (2.0 * z0) * (std::exp(-kI * wl.k * xp) + rho * std::exp(-kI * wl.k * (2.0 * L - xp)))
                  : f / (2.0 * z0) * (std::exp(-kI * wl.k * xp) - std::exp(-kI * wl.k * (2.0 * L - xp)));
    if (z.tempo != 0.0)
    {
        const cplx q = -m * (z.tempo / d) * wide;  // force impulse per length and displacement: μ v₀(x) = q y₀(x)
        g += q / (2.0 * z0) *
             (triangleIntegral(wl.k, xp, L, d) + (felt ? rho : cplx(-1.0)) * std::exp(-2.0 * kI * wl.k * L) * triangleIntegral(-wl.k, xp, L, d));
    }
    return g;
}

/// A mode in the tick, "exact for piecewise linear force" (`moden_diskret` "foh" of candidate S200).
struct SampleMode
{
    cplx pol, b0, b1;
};

SampleMode sampleMode(double hz, double eta)
{
    const double dt = 1.0 / kLoopRate;
    const double wn = 2.0 * kPi * hz;
    const double beta = eta * wn;
    const double wd = std::sqrt(std::max(1e-12, wn * wn - 0.25 * beta * beta));
    const cplx lam(-0.5 * beta, wd);
    const cplx c = lam / (kI * wd);  // h(t) = Re c exp(λ t), h(0) = 1
    const cplx pol = std::exp(lam * dt);
    const cplx x = lam * dt;
    SampleMode m;
    m.pol = pol;
    m.b0 = c * (pol - 1.0 - x) / (lam * x);
    m.b1 = c * (pol * (x - 1.0) + 1.0) / (lam * x);
    return m;
}
}  // namespace

std::vector<std::pair<double, double>> flageoletImages(double place, double length, int partial)
{
    std::vector<std::pair<double, double>> out;
    const int n = std::max(1, partial);
    for (int m = 0; m < n; ++m)
    {
        const double x = std::fmod(place + 2.0 * length * m / n, 2.0 * length);
        out.emplace_back(x <= length ? x : 2.0 * length - x, (x <= length ? 1.0 : -1.0) / n);
    }
    return out;
}

double conductanceForDecay(double z0, double roundTrips, double seconds)
{
    const double target = -std::log(1000.0) / std::max(roundTrips * seconds, 1e-12);  // ∫₀¹ ln ρ dx
    const auto integral = [](double a) { return -((1.0 - a) * std::log(1.0 - a) + (1.0 + a) * std::log(1.0 + a)) / a; };
    double lo = 1e-12, hi = 0.999;
    if (integral(hi) > target) return hi / z0;  // even the strongest damper does not suffice in the time
    for (int i = 0; i < 200; ++i)
    {
        const double center = 0.5 * (lo + hi);
        (integral(center) > target ? lo : hi) = center;
    }
    return 0.5 * (lo + hi) / z0;
}

Damper damperAt(const Bridge::Density& density, double spread)
{
    Damper d;
    d.spread = spread;
    if (density.density <= 0.0) return d;
    std::vector<double> f;
    for (double x = 500.0; x <= 4500.0; x += 250.0) f.push_back(x);
    for (double x = 5250.0; x <= 20000.0; x += 250.0) f.push_back(x);
    const std::size_t n = kDamperCenters.size();
    Matrix A(f.size(), n);
    std::vector<double> b(f.size());
    for (std::size_t i = 0; i < f.size(); ++i)
    {
        const double target = f[i] >= density.fromHz ? (density.density + density.rise * (f[i] - density.fromHz)) * spread * spread / 4.0 : 0.0;
        const double weight = f[i] < density.fromHz ? 3.0 : 1.0;
        const double w = 2.0 * kPi * f[i];
        for (std::size_t j = 0; j < n; ++j)
        {
            const double wn = 2.0 * kPi * kDamperCenters[j];
            A(i, j) = (kI * w / (wn * wn - w * w + kI * kDamperLoss * wn * w)).real() * weight;
        }
        b[i] = target * weight;
    }
    const std::vector<double> phi2 = nnls(A, b);
    for (std::size_t j = 0; j < n; ++j) d.weights[j] = phi2[j];
    return d;
}

Wave waveAt(const roundtrip::StringValues& s, double length, cplx w)
{
    return waveAt(s, w, *roundtrip::causalLossOn(s, -w.imag()), roundtrip::causallyFitted(s, length));
}

Wave waveAt(const roundtrip::StringValues& s, cplx w, const roundtrip::CausalLossOnStraightLine& v, const roundtrip::CausallyFitted& a)
{
    // VL7 a: the causal loss — the lossless wavenumber with fitted tension and bending stiffness, continued to the
    // line ω − i s₀, and Δk + i Im k continued there as one analytic function (`roundTrip::causalLossOn`;
    // `wellen_kausal` of the reference). z₀ with the tension of the string.
    const double T = s.tension, m = s.mass, EI = s.bendingStiffness;
    const cplx kvf = roundtrip::wavenumberLossless(T * a.tensionFactor, m, EI * a.stiffnessFactor, w);
    const cplx k = kvf + v.at(w.real());
    return {k, T * k / w, T * a.tensionFactor * kvf / w, std::sqrt(T * a.tensionFactor * m), EI * a.stiffnessFactor * kvf * kvf / (T * a.tensionFactor)};
}

std::shared_ptr<const std::vector<double>> causalSourceFilter(double tiltDb)
{
    // VL2 a, VL5 a: the magnitude 10^(p lb(max(f, 20 Hz) / 1 kHz) / 20) times the band limit (1 up to kBandPass, above
    // that with a half cosine until kBandStop to kBandFloorDb, above that the floor) on kTiltFine values of the real
    // axis, the real cepstrum folded (causal), h = IFFT(exp(FFT(folded))) — like `quellfilter` of the reference.
    // Computed once per p.
    static std::mutex lock;
    static std::map<double, std::shared_ptr<const std::vector<double>>> remembered;
    {
        const std::lock_guard<std::mutex> l(lock);
        if (const auto it = remembered.find(tiltDb); it != remembered.end()) return it->second;
    }
    const std::size_t N = kTiltFine;
    std::vector<cplx> spectrum(N / 2 + 1);
    for (std::size_t k = 0; k < spectrum.size(); ++k)
    {
        const double f = std::max(static_cast<double>(k) * kLoopRate / static_cast<double>(N), 20.0);
        const double fk = static_cast<double>(k) * kLoopRate / static_cast<double>(N);
        const double x = std::clamp((fk - kBandPass) / (kBandStop - kBandPass), 0.0, 1.0);
        const double db = tiltDb * std::log2(f / 1000.0) + kBandFloorDb * 0.5 * (1.0 - std::cos(kPi * x));
        spectrum[k] = db / 20.0 * std::numbers::ln10;  // ln |H|
    }
    std::vector<double> c(N);
    fft().backward(spectrum, c);
    for (std::size_t q = 1; q < N / 2; ++q) c[q] *= 2.0;
    for (std::size_t q = N / 2 + 1; q < N; ++q) c[q] = 0.0;
    fft().forward(c, spectrum);
    for (cplx& x : spectrum) x = std::exp(x);
    std::vector<double> h(N);
    fft().backward(spectrum, h);
    h.resize(kSourceLength);
    auto done = std::make_shared<const std::vector<double>>(std::move(h));
    const std::lock_guard<std::mutex> l(lock);
    return remembered.emplace(tiltDb, std::move(done)).first->second;
}

cplx nutAt(cplx k, cplx z0, double R, double a)
{
    if (R <= 0.0) return -1.0;
    const cplx zl = R + z0 / (kI * std::tan(k * a));
    return (z0 - zl) / (z0 + zl) * std::exp(2.0 * kI * k * a);
}

NutFilter nutFilterFor(const roundtrip::StringValues& sa, double R, double a)
{
    NutFilter f;
    if (R <= 0.0 || a <= 0.0) return f;
    const double z0 = std::sqrt(sa.tension * sa.mass), K = sa.tension / a, c2 = 2.0 * kLoopRate;
    const double n = (z0 + R) * c2 + K;
    f.b0 = -((z0 - R) * c2 - K) / n;
    f.b1 = ((z0 - R) * c2 + K) / n;
    f.a1 = (K - (z0 + R) * c2) / n;
    const double delta = 2.0 * a * kLoopRate / std::sqrt(sa.tension / sa.mass);
    f.advance = static_cast<std::size_t>(std::floor(delta + 0.3)) + 1;
    const double rest = static_cast<double>(f.advance) - delta;
    f.g = (1.0 - rest) / (1.0 + rest);
    return f;
}

std::vector<double> sourceInTick(const roundtrip::StringValues& stringIndex, double length, const PluckSpec& pluck, std::size_t frames, double preRoll,
                                 double nutResistance, double nutDistance)
{
    // VL3 a: the FFT depends on the source, not on the note — always kSourceLength values on the line
    // ω − i s₀ with s₀ · duration = 8 (like the reference: 4 s · 2 1/s); only the first half is used. What lies before the
    // release the FFT folds to the end (raised there by e^(s₀ n) = e⁸), what reaches beyond the end it folds to the
    // start, damped by e⁻⁸; both thus stay outside the used half or below −70 dB. Until S224 the FFT covered the note
    // (at most 2¹⁸) with s₀ = 2: on notes above 5.4 s the force jumped by 20–90 dB (`proben/2026-11-27_S224_vorlauf.txt`).
    // g itself is short (two steps at a distance of 2 (L − x_p) / c, smoothed), the tilt (VL2 a, causal) gives it a
    // tail that decays within half the FFT (2.7 s). The source filter (tilt and band limit, VL5 a) always applies.
    const std::size_t n = kSourceLength;
    if (preRoll * kLoopRate >= static_cast<double>(n / 2))
        throw std::invalid_argument("plucked string loop: the lead-in must be shorter than half the source window");
    const double s0 = kSourceS0;
    std::vector<cplx> filter(n / 2 + 1);
    {
        const std::shared_ptr<const std::vector<double>> h = causalSourceFilter(pluck.tilt * pluck.tiltPerLevel);
        std::vector<double> damped(n);
        for (std::size_t t = 0; t < n; ++t) damped[t] = (*h)[t] * std::exp(-s0 * static_cast<double>(t) / kLoopRate);
        fft().forward(damped, filter);
    }
    // RK2 a (S232): the remembered values of the loss once per string (previously per frequency, under a lock from a map)
    const std::shared_ptr<const roundtrip::CausalLossOnStraightLine> loss = roundtrip::causalLossOn(stringIndex, s0);
    const roundtrip::CausallyFitted fitted = roundtrip::causallyFitted(stringIndex, length);
    std::vector<cplx> spectrum(n / 2 + 1);
    for (std::size_t k = 0; k < spectrum.size(); ++k)
    {
        const cplx w(2.0 * kPi * static_cast<double>(k) * kLoopRate / static_cast<double>(n), -s0);
        spectrum[k] = sourceAt(stringIndex, length, pluck, w, filter[k], nutResistance, nutDistance, *loss, fitted) * std::exp(-kI * w * preRoll);
    }
    std::vector<double> time(n);
    fft().backward(spectrum, time);
    std::vector<double> g(frames, 0.0);
    for (std::size_t t = 0; t < std::min(frames, n / 2); ++t)
        g[t] = time[t] * kLoopRate * std::exp(s0 * static_cast<double>(t) / kLoopRate);
    return g;
}

// ---------------------------------------------------------------- 34k-8c: the placement over time (ZG3 b)

PlacementRun::PlacementRun(roundtrip::StringTable table, roundtrip::StringValues values, double placementStart, HandPath path, long long preRollFrames,
                   double slideLossDb)
    : m_table(std::move(table)), m_values(values), m_start(placementStart), m_path(std::move(path)), m_preRoll(preRollFrames)
{
    if (m_table.frets <= 0 || m_table.loss.empty()) return;
    // the grid over all placements that the path reaches, one point of margin on each side — before the glide windows:
    // their search reads the round trip from it (UB1 a, S238)
    {
        const double bottom = m_start + 12.0 * std::log2(m_path.lowest()) - kPlacementGrid;
        const double top = m_start + 12.0 * std::log2(m_path.highest()) + kPlacementGrid;
        m_from = std::floor(bottom / kPlacementGrid) * kPlacementGrid;
        const auto positions = static_cast<std::size_t>(std::ceil((top - m_from) / kPlacementGrid)) + 1;
        for (std::size_t i = 0; i < positions; ++i)
        {
            const double placement = m_from + kPlacementGrid * static_cast<double>(i);
            const double held = std::clamp(placement, 0.0, static_cast<double>(m_table.frets));
            roundtrip::RoundTripFilter f;
            f.rate = m_table.rate;
            f.chain = m_table.chainAt(held);
            f.loss = m_table.lossAt(held);
            const std::optional<roundtrip::TermTarget> z = roundtrip::termTargetAtFundamental(f, m_values, lengthAt(placement));
            if (!z || !roundtrip::tuneTerm(f, z->omega, z->target)) return;
            m_targets.push_back(*z);
            m_maxDelay = std::max(m_maxDelay, f.delayWhole);
        }
    }
    // 34k-8d-4 (ZG8 a, GW1 a): per slide a window over the glide duration, the peak searched to give the loss
    const long long ue = static_cast<long long>(kOversampling);
    for (const HandPath::Section& from : m_path.sections())
    {
        if (!from.glides || from.arrival <= from.start) continue;
        m_smooth = m_smooth || m_path.fretless();
        if (!(slideLossDb > 0.0)) continue;
        GlideWindow g;
        g.from = (from.start + m_preRoll) * ue;
        g.to = (from.arrival + m_preRoll) * ue;
        // GW2 a: at least one round trip before the arrival — if shorter, the resistance hits only the part of the wave
        // that is just passing at the end (E2, one fret in 5 ms: on average over the phase +0.06 instead of −2 dB);
        // S136 measures the 2 dB already at 5 ms
        g.from = std::min(g.from, g.to - static_cast<long long>(std::ceil(roundTripAt(g.to))));
        // The wave in the ring passes the end once per round trip: a position of phase φ (one round trip before the
        // window) at the times φ, φ + N(φ), … with N = f_s / f₁ at the placement (per kPlacementStep ticks, the way the
        // loop takes its filter). The loss is the energy afterwards, averaged over the phase: 10 lg ⟨Π r(t_k)²⟩ — if
        // the window is shorter than a round trip (5 ms on E2), the resistance hits only a part of the wave (the sum
        // over the round trips alone would be off there by up to 1.8 dB)
        const double n0 = roundTripAt(g.from);
        const auto phases = static_cast<long long>(std::ceil(n0));
        std::vector<std::vector<std::pair<long long, double>>> crossings(static_cast<std::size_t>(phases));  // per phase: tick, bell
        for (long long ph = 0; ph < phases; ++ph)
        {
            double t = static_cast<double>(g.from - phases + ph);
            while (t < static_cast<double>(g.to))
            {
                const auto ti = static_cast<long long>(std::floor(t));
                if (ti >= g.from)
                {
                    const double s = std::sin(kPi * static_cast<double>(ti - g.from) / static_cast<double>(g.to - g.from));
                    crossings[static_cast<std::size_t>(ph)].push_back({ti, s * s});
                }
                t += roundTripAt(ti);
            }
        }
        const auto lossDb = [&](double a) {
            double e = 0.0;
            for (const auto& d : crossings)
            {
                double p = 1.0;
                for (const auto& [ti, w] : d)
                {
                    const double r = (1.0 - a * w) / (1.0 + a * w);
                    p *= r * r;
                }
                e += p;
            }
            return 10.0 * std::log10(e / static_cast<double>(crossings.size()));
        };
        const double target = -slideLossDb;
        if (lossDb(kGlidePeakMax) > target)
        {
            g.peak = kGlidePeakMax;
            g.reached = false;
        }
        else
        {
            // by bisection: the loss decreases strictly with a
            double bottom = 0.0, top = kGlidePeakMax;
            for (int step = 0; step < 60 && top - bottom > 1e-14; ++step)
            {
                const double a = 0.5 * (bottom + top);
                if (lossDb(a) > target) bottom = a;
                else top = a;
            }
            g.peak = 0.5 * (bottom + top);
        }
        m_glides.push_back(g);
    }
    m_valid = true;
}

double PlacementRun::lengthAt(double placement) const { return m_table.scaleLength * std::exp2(-placement / 12.0); }

long long PlacementRun::frameAt(long long tick) const
{
    return std::max<long long>(0, tick / static_cast<long long>(kOversampling) - m_preRoll);
}

double PlacementRun::gripAt(long long tick) const { return m_start + m_path.toneAt(frameAt(tick)) - m_path.headPitch(); }

double PlacementRun::glideDamping(long long tick) const
{
    for (const GlideWindow& g : m_glides)
    {
        if (tick < g.from) break;
        if (tick >= g.to) continue;
        const double s = std::sin(kPi * static_cast<double>(tick - g.from) / static_cast<double>(g.to - g.from));
        return g.peak * s * s;
    }
    return 0.0;
}

double PlacementRun::roundTripAt(long long tick) const
{
    const long long block = tick - ((tick % kPlacementStep) + kPlacementStep) % kPlacementStep;
    if (m_targets.size() < 2) return kLoopRate / roundtrip::fundamentalOfString(m_values, lengthAt(placementAt(block)));
    // UB1 a (S238): the fundamental from the grid from which the term is tuned as well, linear in between — so N
    // matches the filter that the loop computes (the exact fundamental per block cost up to 156 % of real time on the
    // smooth slide of the oud)
    const double x = (placementAt(block) - m_from) / kPlacementGrid;
    const auto i = static_cast<std::size_t>(std::clamp(std::floor(x), 0.0, static_cast<double>(m_targets.size() - 2)));
    const double u = x - static_cast<double>(i);
    const double omega = m_targets[i].omega + u * (m_targets[i + 1].omega - m_targets[i].omega);
    return kLoopRate / (omega * m_table.rate / (2.0 * kPi));
}

bool PlacementRun::glidesSmoothlyAt(long long tick) const
{
    if (!m_smooth) return false;
    const long long frame = frameAt(tick);
    for (const HandPath::Section& from : m_path.sections())
        if (from.glides && from.arrival > from.start && frame > from.start && frame <= from.arrival) return true;
    return false;
}

double PlacementRun::glideMeasure(long long tick) const
{
    if (!m_smooth) return 0.0;
    const long long frame = frameAt(tick);
    double semitones = 0.0;
    for (const HandPath::Section& from : m_path.sections())
    {
        if (!from.glides || from.arrival <= from.start || frame <= from.start) continue;
        const double w = frame >= from.arrival ? 1.0 : HandPath::share(from, frame);
        semitones += m_path.glide(from.from, from.to, w) - static_cast<double>(from.from);
    }
    return semitones * std::log(2.0) / 12.0;
}

void restIntoCenter(std::vector<double>& ring, std::size_t position, std::size_t old, std::size_t fresh, std::size_t before)
{
    const std::size_t r = ring.size();
    if (!(old < fresh && fresh + before < r)) throw std::invalid_argument("plucked string loop: the ring cannot take this longer string");
    const std::size_t halfSize = old / 2, more = fresh - old;
    // GW5 a: the `before` ticks behind the oldest one move along (the term reads its inputs there), oldest first
    for (std::size_t k = before; k >= 1; --k) ring[(position + 2 * r - fresh - k) % r] = ring[(position + 2 * r - old - k) % r];
    for (std::size_t i = 0; i < halfSize; ++i) ring[(position + r - fresh + i) % r] = ring[(position + r - old + i) % r];
    for (std::size_t i = 0; i < more; ++i) ring[(position + r - fresh + halfSize + i) % r] = 0.0;
}

double PlacementRun::placementAt(long long tick) const { return m_start + m_path.semitonesAt(frameAt(tick)); }

std::optional<roundtrip::RoundTripFilter> PlacementRun::filterAt(double placement) const
{
    if (!m_valid) return std::nullopt;
    const double to = m_from + kPlacementGrid * static_cast<double>(m_targets.size() - 1);
    const double l = std::clamp(placement, m_from, to);
    const double t = (l - m_from) / kPlacementGrid;
    const std::size_t j = std::min(static_cast<std::size_t>(t), m_targets.size() - 1);
    const std::size_t k = std::min(j + 1, m_targets.size() - 1);
    const double u = t - static_cast<double>(j);
    const double held = std::clamp(l, 0.0, static_cast<double>(m_table.frets));
    roundtrip::RoundTripFilter f;
    f.rate = m_table.rate;
    f.chain = m_table.chainAt(held);
    f.loss = m_table.lossAt(held);
    const double omega = m_targets[j].omega + u * (m_targets[k].omega - m_targets[j].omega);
    const double target = m_targets[j].target + u * (m_targets[k].target - m_targets[j].target);
    if (!roundtrip::tuneTerm(f, omega, target)) return std::nullopt;
    return f;
}

/// Everything that persists from tick to tick, and what is computed once on construction.
struct Loop::State
{
    struct DamperMode
    {
        std::size_t d = 0;
        SampleMode t;
        double e = 0.0;
        cplx z = 0.0;
        double ef = 0.0;
    };
    /// A pluck at the loop rate.
    struct Source
    {
        std::vector<double> g;
        long long start = 0;  ///< Takt
        double cz = 1.0, sz = 0.0;

        [[nodiscard]] double at(long long tick) const
        {
            const long long i = tick - start;
            return i >= 0 && i < static_cast<long long>(g.size()) ? g[static_cast<std::size_t>(i)] : 0.0;
        }
    };

    /// 34k-8d (ZG7 a): the points in the ring of one polarization — per piece up to the last point an outward and a
    /// return path of equal length (what gets read was written that many ticks before), per point the scattering.
    struct Hand
    {
        struct Piece
        {
            std::vector<double> forward, her;
            std::size_t i = 0;
        };
        std::vector<Piece> pieces;
        std::vector<double> reflection, transmission;  ///< per point −ρ / (2 + ρ), 2 / (2 + ρ)
        long long advance = 0;                   ///< the distance of the last point, ticks
        double back = 0.0;                        ///< what the ring returns in this tick (after filter and damper)
        std::vector<double> forwardOut, backwardOut;        ///< the outputs of the pieces in this tick
    };

    std::size_t S = 0, P = 0, K = 0, D = 0, N = 0;
    std::vector<LoopString> strings;
    std::vector<Hand> hand;  ///< per polarization; empty = no points
    std::vector<Damper> damper;
    std::vector<double> polR, polI, b0R, b0I, b1R, b1I, zR, zI, ef, e;
    std::vector<std::size_t> rowLength;  ///< LS3-2 a: per direction the modes it couples to (at the front; N = all)
    std::vector<DamperMode> width;
    Matrix M{1, 1};
    std::vector<double> z0, A;
    std::vector<std::size_t> direction;
    std::vector<std::vector<Source>> sources;  ///< per string
    std::vector<roundtrip::RoundTripRunner> runners;
    std::vector<NutFilter> nut;
    std::vector<std::vector<double>> ring;
    std::vector<std::size_t> position;
    /// 34k-8c: where reading happens — `delay` ticks behind `position`; with a fixed delay the ring is as long as the
    /// delay, then `readIndices` = `position` (bit for bit as before)
    std::vector<std::size_t> readIndices;
    std::vector<std::size_t> withPlacement;  ///< the strings with changing placement
    std::vector<long long> lastPlacement; ///< per string the rounded placement (`kPlacementParts`)
    std::vector<double> lastGrip;  ///< 34k-8d-3: per string the fretted placement at the last step
    std::vector<std::map<long long, roundtrip::RoundTripFilter>> remembered;  ///< per string the filters per rounded placement
    /// 34k-8d-4: the strings with a slide (loss at the string end or smooth glide), per polarization the factor of the
    /// smooth glide exp(m(t) − m(t − N)) (anew every `kPlacementStep` ticks), per string (1 − a) / (1 + a) of the loss
    /// in this tick
    std::vector<std::size_t> withSlide;
    std::vector<double> smooth;
    std::vector<double> slideFactor;
    bool impulse = false;
    double impulsePeak = 0.0, impulseWidth = 0.0, preRoll = 0.0;
    std::vector<double> v, w, uf, force;  ///< w = 2 v⁺ − u: the force per impedance
    long long tick = 0;

    explicit State(const LoopJob& a);
    LoopForce advance(std::size_t frames);
};

Loop::State::State(const LoopJob& a)
{
    if (a.strings.empty() || a.bridge == nullptr || a.points.empty())
        throw std::invalid_argument("plucked string loop: strings, bridge and bridge points are required");
    for (const Bridge::Point* p : a.points)
        if (p == nullptr || p->shape.size() != a.bridge->modes.size())
            throw std::invalid_argument("plucked string loop: a bridge point does not carry a value for every mode");
    S = a.strings.size(), P = 2 * S, K = a.points.size(), D = 2 * K, N = a.bridge->modes.size();
    for (const LoopString& s : a.strings)
    {
        if (s.filter.delayWhole < 1) throw std::invalid_argument("plucked string loop: the loop filter needs an integer delay of at least 1");
        if (s.nutResistance > 0.0 &&
            nutFilterFor(s.values, s.nutResistance, s.nutDistance).advance >= static_cast<std::size_t>(s.filter.delayWhole))
            throw std::invalid_argument("plucked string loop: the buff stop is too far from the nut for this string");
        if (s.point >= K) throw std::invalid_argument("plucked string loop: a string without a bridge point");
        if (s.placement && (!s.placement->valid() || s.nutResistance > 0.0))
            throw std::invalid_argument("plucked string loop: a moving string needs a valid path and no buff stop");
        if (!s.points.empty())
        {
            std::size_t previous = 0;
            for (const RingPoint& r : s.points)
            {
                if (r.ticks <= previous || !(r.rho >= 0.0))
                    throw std::invalid_argument("plucked string loop: points on the string must rise from one cycle on and resist with rho >= 0");
                previous = r.ticks;
            }
            if (s.nutResistance > 0.0 || static_cast<std::size_t>(s.filter.delayWhole) <= 2 * previous)
                throw std::invalid_argument("plucked string loop: points on the string need no buff stop and a loop longer than twice their distance");
        }
    }
    for (const PluckEvent& z : a.plucks)
        if (z.stringIndex >= S || z.start < 0) throw std::invalid_argument("plucked string loop: a pluck without a string or before the start");
    strings = a.strings;
    preRoll = a.preRoll;
    for (std::size_t k = 0; k < K; ++k) damper.push_back(damperAt(a.bridge->density, a.points[k]->spread));

    // the modes of the file, contiguous per field; the shape values per direction d (2 · point: vertical, + 1: parallel)
    for (std::vector<double>* field : {&polR, &polI, &b0R, &b0I, &b1R, &b1I, &zR, &zI, &ef}) field->assign(N, 0.0);
    e.assign(N * D, 0.0);
    for (std::size_t n = 0; n < N; ++n)
    {
        const Bridge::Mode& m = a.bridge->modes[n];
        const SampleMode t = sampleMode(m.hz, m.loss);
        polR[n] = t.pol.real(), polI[n] = t.pol.imag();
        b0R[n] = t.b0.real(), b0I[n] = t.b0.imag();
        b1R[n] = t.b1.real(), b1I[n] = t.b1.imag();
        const double angle = m.angleDegrees * kPi / 180.0;
        for (std::size_t k = 0; k < K; ++k)
        {
            e[2 * k * N + n] = a.points[k]->shape[n] * std::cos(angle);
            e[(2 * k + 1) * N + n] = a.points[k]->shape[n] * std::sin(angle);
        }
    }
    // LS3-2 a, LS3-2-1 a: at points without a plucked string the shape values above the limit are zero (before the
    // pass-through, which carries the same shapes), the row ends after the last nonzero value — rounded to a multiple
    // of 4, otherwise N
    rowLength.assign(D, N);
    if (std::any_of(a.bridge->modes.begin(), a.bridge->modes.end(), [&](const Bridge::Mode& m) { return m.hz > a.sympatheticToHz; }))
    {
        std::vector<bool> pluckedAt(K, false);
        if (a.plucks.empty())
        {
            for (const LoopString& s : a.strings)
                if (s.plucked) pluckedAt[s.point] = true;
        }
        else
            for (const PluckEvent& z : a.plucks) pluckedAt[a.strings[z.stringIndex].point] = true;
        const std::size_t N4 = N & ~std::size_t{3};
        for (std::size_t k = 0; k < K; ++k)
        {
            if (pluckedAt[k]) continue;
            std::size_t last = 0;  // one past the last nonzero value
            for (std::size_t n = 0; n < N; ++n)
                if (a.bridge->modes[n].hz > a.sympatheticToHz)
                    e[2 * k * N + n] = e[(2 * k + 1) * N + n] = 0.0;
                else if (e[2 * k * N + n] != 0.0 || e[(2 * k + 1) * N + n] != 0.0)
                    last = n + 1;
            const std::size_t rounded = (last + 3) & ~std::size_t{3};
            rowLength[2 * k] = rowLength[2 * k + 1] = rounded <= N4 ? rounded : N;
        }
    }
    // the damper, at each point on its own and only vertical
    for (std::size_t k = 0; k < K; ++k)
        for (std::size_t j = 0; j < kDamperCenters.size(); ++j)
            if (damper[k].weights[j] > 0.0)
                width.push_back({2 * k, sampleMode(kDamperCenters[j], kDamperLoss), std::sqrt(damper[k].weights[j])});

    // the pass-through over all points (DSP1 a): M = Σ Re B0 e eᵀ per pair of directions, A = (I + M Z)⁻¹ with Z per
    // string √(T m)
    M = Matrix(D, D);
    for (std::size_t c = 0; c < D; ++c)
        for (std::size_t d = 0; d < D; ++d)
        {
            double s = 0.0;
            for (std::size_t n = 0; n < N; ++n) s += b0R[n] * e[c * N + n] * e[d * N + n];
            M(c, d) = s;
        }
    for (const DamperMode& m : width) M(m.d, m.d) += m.t.b0.real() * m.e * m.e;
    z0.assign(P, 0.0);
    direction.assign(P, 0);
    for (std::size_t i = 0; i < S; ++i)
    {
        z0[2 * i] = z0[2 * i + 1] = impedanceAtSample(a.strings[i].values);
        direction[2 * i] = 2 * a.strings[i].point;
        direction[2 * i + 1] = 2 * a.strings[i].point + 1;
    }
    Matrix IMZ(P, P);
    for (std::size_t p = 0; p < P; ++p)
        for (std::size_t q = 0; q < P; ++q) IMZ(p, q) = (p == q ? 1.0 : 0.0) + M(direction[p], direction[q]) * z0[q];
    A.assign(P * P, 0.0);  // (I + M Z)⁻¹, column by column
    for (std::size_t q = 0; q < P; ++q)
    {
        std::vector<double> one(P, 0.0);
        one[q] = 1.0;
        const std::vector<double> x = solve(IMZ, one);
        std::copy(x.begin(), x.end(), A.begin() + static_cast<std::ptrdiff_t>(q * P));
    }

    // the source per pluck, the round trip per string and polarization. The source is zero from half the FFT on (VL3
    // a): this many values suffice for any length
    ring.resize(P);
    hand.resize(P);
    position.assign(P, 0);
    readIndices.assign(P, 0);
    lastPlacement.assign(S, std::numeric_limits<long long>::min());  // the first step sets the filter at the placement
    lastGrip.assign(S, 0.0);
    for (std::size_t i = 0; i < S; ++i)
        if (a.strings[i].placement) lastGrip[i] = a.strings[i].placement->gripAt(0);
    remembered.resize(S);
    sources.resize(S);
    const auto sourceFor = [&](std::size_t i, const PluckSpec& z, long long start, double length) {
        const LoopString& sa = strings[i];
        const double wz = z.angleDegrees * kPi / 180.0;
        sources[i].push_back({sourceInTick(sa.values, length > 0.0 ? length : sa.length, z, kSourceLength / 2, a.preRoll, sa.nutResistance,
                                           sa.nutDistance),
                              start * static_cast<long long>(kOversampling), std::cos(wz), std::sin(wz)});
    };
    for (std::size_t i = 0; i < S; ++i)
    {
        const LoopString& sa = strings[i];
        if (a.plucks.empty() && sa.plucked) sourceFor(i, a.pluck, 0, 0.0);
        for (const PluckEvent& z : a.plucks)
            if (z.stringIndex == i) sourceFor(i, z.pluck, z.start, z.length);
        for (int pol = 0; pol < 2; ++pol)
        {
            runners.emplace_back(sa.filter, sa.placement != nullptr);  // GW5 a: with changing placement in direct form
                                                                       // I at the ring
            nut.push_back(nutFilterFor(sa.values, sa.nutResistance, sa.nutDistance));
            const std::size_t p = 2 * i + static_cast<std::size_t>(pol);
            // 34k-8d (ZG7 a): the pieces up to the last point; the ring behind it is shorter by twice its distance
            Hand& h = hand[p];
            std::size_t front = 0;
            for (const RingPoint& r : sa.points)
            {
                Hand::Piece st;
                st.forward.assign(r.ticks - front, 0.0);
                st.her.assign(r.ticks - front, 0.0);
                h.pieces.push_back(std::move(st));
                h.reflection.push_back(-r.rho / (2.0 + r.rho));
                h.transmission.push_back(2.0 / (2.0 + r.rho));
                front = r.ticks;
            }
            h.advance = static_cast<long long>(front);
            h.forwardOut.assign(h.pieces.size(), 0.0);
            h.backwardOut.assign(h.pieces.size(), 0.0);
            const std::size_t delay = static_cast<std::size_t>(sa.filter.delayWhole) - nut.back().advance - 2 * front;
            // 34k-8c: with changing placement the ring holds the largest delay of the path; reading happens `delay` behind
            // (GW5 a: plus the ticks behind the read pointer at which the term reads)
            const std::size_t length =
                sa.placement ? std::max(delay, static_cast<std::size_t>(sa.placement->maxDelay())) + 2 + roundtrip::kTermTapsAtRing : delay;
            ring[p].assign(length, 0.0);
            readIndices[p] = (length - delay) % length;
        }
        if (sa.placement) withPlacement.push_back(i);
        if (sa.placement && (!sa.placement->glideWindows().empty() || sa.placement->glidesSmoothly())) withSlide.push_back(i);
    }
    smooth.assign(P, 1.0);
    slideFactor.assign(S, 1.0);

    // the key impulse (GZ10 a): a Gaussian around the pre-roll, vertical at the first point
    impulse = a.impulseMomentum != 0.0 && a.impulseWidth > 0.0;
    impulseWidth = a.impulseWidth;
    impulsePeak = impulse ? a.impulseMomentum / (a.impulseWidth * std::sqrt(2.0 * kPi)) : 0.0;

    v.assign(P, 0.0);
    w.assign(P, 0.0);
    uf.assign(D, 0.0);
    force.assign(D, 0.0);
}

LoopForce Loop::State::advance(std::size_t frames)
{
    // SU1 a: the loop at its own rate, the force one value per kOversampling ticks (above 24 kHz it carries nothing)
    const std::size_t ticks = frames * kOversampling;
    const long long ue = static_cast<long long>(kOversampling);
    LoopForce out;
    out.points.resize(K);
    for (std::size_t k = 0; k < K; ++k)
    {
        out.points[k].vertical.assign(frames, 0.0);
        out.points[k].parallel.assign(frames, 0.0);
        out.points[k].damper = damper[k];
    }
    // RK2 a: the modes via `ModenSchritt` (scalar or AVX, selected once per call, identical bit for bit); the arrays
    // do not change their size in `advance`
    const ModePath& modes = modePath();
    const ModeFields fields{zR.data(), zI.data(), ef.data(), polR.data(), polI.data(), b0R.data(), b0I.data(), b1R.data(), b1I.data(), e.data(), N, D, rowLength.data()};
    // RK1 a: the limits local (the compiler reads a field of the state again after every write, "uncountable loop"),
    // pointers without overlap
    const std::size_t nP = P;
    double* __restrict mw = w.data();
    const double* __restrict mA = A.data();
    for (std::size_t here = 0; here < ticks; ++here, ++tick)
    {
        const long long t = tick;
        // 34k-8c (ZG3 b): every `kPlacementStep` ticks the filter at the placement of the strings with changing
        // placement, plus the read pointer
        if (!withPlacement.empty() && t % kPlacementStep == 0)
            for (const std::size_t i : withPlacement)
            {
                const long long rounded = std::llround(strings[i].placement->placementAt(t) * kPlacementParts);
                // 34k-8d-3: if the string really gets longer (the hand, not the bend), the new piece is at rest —
                // unless the hand glides smoothly (34k-8d-4: then the wave is stretched, `glidesSmoothlyAt`)
                const double grip = strings[i].placement->gripAt(t);
                const bool longer = grip < lastGrip[i] && !strings[i].placement->glidesSmoothlyAt(t);
                lastGrip[i] = grip;
                if (rounded == lastPlacement[i]) continue;
                lastPlacement[i] = rounded;
                auto present = remembered[i].find(rounded);
                if (present == remembered[i].end())
                {
                    const std::optional<roundtrip::RoundTripFilter> fresh = strings[i].placement->filterAt(static_cast<double>(rounded) / kPlacementParts);
                    if (!fresh) continue;  // the term does not fit: the previous one stays
                    present = remembered[i].emplace(rounded, *fresh).first;
                }
                const roundtrip::RoundTripFilter* f = &present->second;
                for (std::size_t p = 2 * i; p < 2 * i + 2; ++p)
                {
                    runners[p].set(*f);
                    const std::size_t r = ring[p].size();
                    // 34k-8d: behind the points in the ring shorter by twice the distance of the last one (at least 1)
                    const long long whole = std::max<long long>(1, f->delayWhole - 2 * hand[p].advance);
                    const std::size_t delay = std::min(static_cast<std::size_t>(whole), r - 1 - roundtrip::kTermTapsAtRing);
                    const std::size_t old = (position[p] + r - readIndices[p]) % r;
                    if (longer && delay > old) restIntoCenter(ring[p], position[p], old, delay, roundtrip::kTermTapsAtRing);
                    readIndices[p] = (position[p] + r - delay) % r;
                }
            }
        // 34k-8d-4 (ZG8 a, GW1 a): the loss per slide in this tick; for the smooth glide every `kPlacementStep` ticks
        // the factor over the round trip that is just returning (N = f_s / f₁ at the placement: ring, term and chain;
        // with the delay of the ring alone the sum did not close, on the oud the factor took effect only to 70 %)
        for (const std::size_t i : withSlide)
        {
            const PlacementRun& l = *strings[i].placement;
            if (!l.glideWindows().empty())
            {
                const double ag = l.glideDamping(t);
                slideFactor[i] = (1.0 - ag) / (1.0 + ag);
            }
            if (l.glidesSmoothly() && t % kPlacementStep == 0)
            {
                const double now = l.glideMeasure(t);
                const auto n = static_cast<long long>(std::llround(l.roundTripAt(t)));
                const double factor = std::exp(now - l.glideMeasure(t - n));
                smooth[2 * i] = smooth[2 * i + 1] = factor;
            }
        }
        for (std::size_t p = 0; p < P; ++p)
        {
            const LoopString& sa = strings[p / 2];
            double back = runners[p].atRing() ? runners[p].stepAtRing(ring[p], readIndices[p]) : runners[p].step(ring[p][readIndices[p]]);
            if (sa.nutResistance > 0.0) back = nut[p].step(back);
            if (!withSlide.empty()) back *= smooth[p] * slideFactor[p / 2];
            if (sa.damperStart >= 0 && t >= sa.damperStart * ue)
            {
                const double share = sa.damperRamp > 0
                                          ? std::min(1.0, static_cast<double>(t - sa.damperStart * ue) / static_cast<double>(sa.damperRamp * ue))
                                          : 1.0;
                const double zg = z0[p] * sa.damperConductance * share;
                back *= (1.0 - zg) / (1.0 + zg);
            }
            const std::vector<Source>& q = sources[p / 2];
            Hand& h = hand[p];
            if (!h.pieces.empty())
            {
                // 34k-8d: at the bridge arrives what the first piece carries back; ring and source act at the last point
                h.back = back;
                const Hand::Piece& st = h.pieces.front();
                v[p] = st.her[st.i];
            }
            else if (q.empty())
                v[p] = -back;
            else
            {
                double sum = q.front().at(t) * (p % 2 == 0 ? q.front().cz : q.front().sz);
                for (std::size_t i = 1; i < q.size(); ++i) sum += q[i].at(t) * (p % 2 == 0 ? q[i].cz : q[i].sz);
                v[p] = sum - back;
            }
        }
        // the modes one tick further (`ef` is their force from the last tick), the motion per direction — summed in
        // four fixed lanes: the result does not depend on how it is vectorized (RK1 a, RK2 a: `ModenSchritt`)
        modes.before(fields, uf.data());
        for (DamperMode& m : width)
        {
            m.z = m.z * m.t.pol + m.t.b1 * m.ef;
            uf[m.d] += m.e * m.z.real();
        }
        double fImpulse = 0.0;
        if (impulse)
        {
            const double x = (static_cast<double>(t) / kLoopRate - preRoll) / impulseWidth;
            fImpulse = impulsePeak * std::exp(-0.5 * x * x);
            for (std::size_t d = 0; d < D; ++d) uf[d] += M(d, 0) * fImpulse;  // its pass-through
        }
        // F = Z A (2 v⁺ − u_free)
        for (std::size_t p = 0; p < nP; ++p) mw[p] = 0.0;
        for (std::size_t q = 0; q < nP; ++q)
        {
            const double x = 2.0 * v[q] - uf[direction[q]];
            const double* __restrict column = mA + q * nP;
            for (std::size_t p = 0; p < nP; ++p) mw[p] += column[p] * x;
        }
        std::fill(force.begin(), force.end(), 0.0);
        for (std::size_t p = 0; p < nP; ++p) force[direction[p]] += z0[p] * mw[p];
        if (impulse) force[0] += fImpulse;  // the soundboard carries string and impulse
        modes.back(fields, force.data());
        for (DamperMode& m : width)
        {
            m.ef = m.e * force[m.d];
            m.z += m.t.b0 * m.ef;
        }
        for (std::size_t p = 0; p < P; ++p)
        {
            Hand& h = hand[p];
            if (h.pieces.empty())
                ring[p][position[p]] = v[p] - mw[p];  // u − v⁺
            else
            {
                // 34k-8d (ZG7 a): first read all outputs, then scatter and write per point
                const std::size_t J = h.pieces.size();
                for (std::size_t j = 0; j < J; ++j)
                {
                    h.forwardOut[j] = h.pieces[j].forward[h.pieces[j].i];
                    h.backwardOut[j] = h.pieces[j].her[h.pieces[j].i];
                }
                // what runs towards the last point from behind it: the ring and the source, earlier by the distance
                const std::vector<Source>& q = sources[p / 2];
                double back = -h.back;
                for (const Source& z : q) back += z.at(t + h.advance) * (p % 2 == 0 ? z.cz : z.sz);
                double intoSegment = v[p] - mw[p];  // u − v⁺ into the first piece
                for (std::size_t j = 0; j < J; ++j)
                {
                    const double a = h.forwardOut[j];
                    const double b = j + 1 < J ? h.backwardOut[j + 1] : back;
                    Hand::Piece& st = h.pieces[j];
                    st.forward[st.i] = intoSegment;
                    st.her[st.i] = h.transmission[j] * b + h.reflection[j] * a;
                    intoSegment = h.transmission[j] * a + h.reflection[j] * b;
                    if (++st.i == st.forward.size()) st.i = 0;
                }
                ring[p][position[p]] = intoSegment;
            }
            if (++position[p] == ring[p].size()) position[p] = 0;
            if (++readIndices[p] == ring[p].size()) readIndices[p] = 0;
        }
        if (here % kOversampling == 0)
            for (std::size_t k = 0; k < K; ++k)
            {
                out.points[k].vertical[here / kOversampling] = force[2 * k];
                out.points[k].parallel[here / kOversampling] = force[2 * k + 1];
            }
    }
    return out;
}

Loop::Loop(const LoopJob& job) : m_z(std::make_unique<State>(job)) {}
Loop::~Loop() = default;
Loop::Loop(Loop&&) noexcept = default;
Loop& Loop::operator=(Loop&&) noexcept = default;

LoopForce Loop::advance(std::size_t frames)
{
    return m_z->advance(frames);
}

LoopForce computeLoop(const LoopJob& a)
{
    return Loop(a).advance(a.frames);
}

}  // namespace lumi::core_models::pluck
