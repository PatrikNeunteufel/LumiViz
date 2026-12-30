/**
 * 37-4 (S325): test bench in the time domain — a single reed under the lip against a tube, solved in the same sample.
 *
 * Reed, per area (pressure units), y towards the lay, gap h = H - y:
 *   M y'' + R y' + K y + k_c <y - (H - y_c)>^a (1 + r_c y') = dp - tongue,   dp = P_mouth - p
 *   central differences; damping and the damping of the contact implicit, contact force explicit
 * Flow into the mouthpiece: u = w max(h, 0) sqrt(2 |dp| / rho) sign(dp) + S_r y'
 * Volume V in parallel at the input (trapezoidal rule), then the tube: p = before + D u_tube
 *   (a cone: a mass in parallel as a second state, see `Reference`)
 *   reflection: p- = r * p+ with p+ = p- + Z_c u_tube, r as an FIR of fixed length (loop without a separate delay)
 *   modes:      p = 2 Re sum g_n z_n  (sampled form as in `ModalResonator`)
 * All three laws together give one quadratic equation for sqrt|dp| per sample.
 */
#pragma once

#include "InstrumentCore/Fft.hpp"
#include "InstrumentModels/common/ModalResonator.hpp"
#include "InstrumentModels/common/WaveLoop.hpp"
#include "InstrumentModels/woodwind/Bores.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <string>
#include <thread>
#include <vector>

namespace bench
{

using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
inline constexpr double kPi = std::numbers::pi;

inline double cents(double a, double b) { return 1200.0 * std::log2(a / b); }
inline double keyHz(int key) { return 440.0 * std::pow(2.0, (key - 69) / 12.0); }
inline std::string noteName(int key)
{
    static const char* const n[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return n[key % 12] + std::to_string(key / 12 - 1);
}
inline void parallel(std::size_t n, const std::function<void(std::size_t)>& f, std::size_t threads = 10)
{
    std::vector<std::jthread> pool;
    for (std::size_t t = 0; t < threads; ++t)
        pool.emplace_back([&, t] {
            for (std::size_t i = t; i < n; i += threads) f(i);
        });
}

struct Reed
{
    double mass = 0.269;       ///< M [kg/m^2]
    double resistance = 1.0e3; ///< R [Pa s/m]
    double stiffness = 4.8e6;  ///< K [Pa/m]
    double area = 1.0e-4;      ///< S_r [m^2]
    double gap = 0.64e-3;      ///< H [m]
    double width = 0.012;      ///< w [m]
    double contact = 7.0e11;   ///< k_c [Pa/m^a]
    double contactGap = 0.036e-3;  ///< y_c: the contact begins at this gap [m]
    double contactPower = 2.0;
    double contactDamping = 0.0;   ///< r_c [s/m]
    bool signedGap = false;        ///< the opening may become negative (Eq. 2 of Chatziioannou et al. 2024 as printed)

    [[nodiscard]] double closingPressure() const { return stiffness * gap + contact * std::pow(contactGap, contactPower); }
    [[nodiscard]] double hz() const { return std::sqrt(stiffness / mass) / (2.0 * kPi); }
    [[nodiscard]] double q() const { return resistance / std::sqrt(stiffness * mass); }
    /// The volume of air with the same compliance as the reed at rest.
    [[nodiscard]] double equivalentVolume(const Air& air) const { return area / stiffness * air.density * air.speedOfSound * air.speedOfSound; }
};

/// The parts of the tube that do not depend on the reed.
struct TubeFilters
{
    double zc = 0.0;
    double inertance = 0.0;          ///< the mass in parallel at the input, 0 = none
    std::vector<double> reflection;  ///< p- per p+ at the input
    std::vector<double> radiation;   ///< mean pressure at 1 m per p+ (minimum phase)
    std::vector<Complex> r;          ///< spectrum of the reflection before the truncation
    std::size_t n = 0;
    int rate = 48000;
};

inline constexpr std::size_t kN = std::size_t{1} << 14;

/// Against what the reflection is taken. A cone behaves like a cylinder with a mass in parallel at its input (Kergomard); taken
/// out of the impedance as a state of its own it leaves a short reflection. Taking it out changes no real part: still passive.
struct Reference
{
    double factor = 1.0;     ///< of the wave impedance at the input
    double inertance = 0.0;  ///< [kg/m^4], 0 = none
};

/// What the matrices give per bin: impedance and radiated pressure per Pa at the input.
struct TubeResponse
{
    std::vector<Complex> z;
    std::vector<double> radiated;
    double zc = 0.0;
    std::size_t n = 0;
    int rate = 48000;
};

inline TubeResponse tubeResponse(const Bore& b, int rate, const Air& air, bool radiation, std::size_t n = kN)
{
    Bore bare = b;
    bare.inputVolumeM3 = 0.0;
    TubeResponse t;
    t.zc = waveImpedance(bare, air);
    t.n = n;
    t.rate = rate;
    t.z.resize(n / 2 + 1);
    if (radiation) t.radiated.resize(n / 2 + 1);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const double hz = std::max(0.5, static_cast<double>(k) * rate / static_cast<double>(n));
        t.z[k] = inputImpedance(bare, hz, air);
        if (radiation) t.radiated[k] = 0.5 * air.density * hz * radiatingFlow(openingFlows(bare, hz, air), hz, air);
    }
    return t;
}

/// The admittance of the mass as the time step computes it (trapezoidal rule).
inline Complex massAdmittance(double inertance, double hz, int rate)
{
    if (inertance <= 0.0) return 0.0;
    const Complex z = std::polar(1.0, -2.0 * kPi * hz / rate);
    return 0.5 / (rate * inertance) * (1.0 + z) / (1.0 - z);
}

inline TubeFilters filtersFrom(const TubeResponse& t, const Reference& ref, std::size_t taps, std::size_t radiationTaps)
{
    TubeFilters f;
    f.zc = t.zc * ref.factor;
    f.inertance = ref.inertance;
    f.n = t.n;
    f.rate = t.rate;
    const std::size_t n = t.n;
    std::vector<Complex> r(n / 2 + 1), logMagnitude(n / 2 + 1);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const double hz = std::max(0.5, static_cast<double>(k) * t.rate / static_cast<double>(n));
        const Complex y = f.zc * (1.0 / t.z[k] - massAdmittance(ref.inertance, hz, t.rate));
        r[k] = (1.0 - y) / (1.0 + y);
        if (radiationTaps > 0) logMagnitude[k] = std::log(std::max(1e-12, t.radiated[k] * std::abs(1.0 + r[k])));
        // the last tenth of the band fades out (no step at the Nyquist frequency)
        const double x = static_cast<double>(k) / static_cast<double>(n / 2);
        if (x > 0.9) r[k] *= 0.5 + 0.5 * std::cos(kPi * (x - 0.9) / 0.1);
    }
    r[0] = r[0].real();
    r[n / 2] = r[n / 2].real();
    f.r = r;
    f.reflection = fixedFir(r, n, taps);
    if (radiationTaps > 0)
    {
        std::vector<double> c(n);
        fft().backward(logMagnitude, c);
        for (std::size_t k = 1; k < n / 2; ++k) c[k] *= 2.0;
        for (std::size_t k = n / 2 + 1; k < n; ++k) c[k] = 0.0;
        std::vector<Complex> m(n / 2 + 1);
        fft().forward(c, m);
        for (Complex& x : m) x = std::exp(x);
        f.radiation = fixedFir(m, n, radiationTaps);
    }
    return f;
}

inline TubeFilters tubeFilters(const Bore& b, int rate, const Air& air, std::size_t taps, std::size_t radiationTaps, std::size_t n = kN,
                               const Reference& ref = {})
{
    return filtersFrom(tubeResponse(b, rate, air, radiationTaps > 0, n), ref, taps, radiationTaps);
}

/// The impedance the time step has with these filters.
inline Complex impedanceOf(const TubeFilters& f, double hz)
{
    const Complex r = firResponse(f.reflection, hz, f.rate);
    return 1.0 / ((1.0 - r) / (1.0 + r) / f.zc + massAdmittance(f.inertance, hz, f.rate));
}

/// The tube as a reflection.
class ReflectionTube
{
public:
    explicit ReflectionTube(const TubeFilters& f)
        : m_r(f.reflection.begin() + 1, f.reflection.end()), m_out(f.radiation), m_forward(std::max(m_r.size(), m_out.size())), m_zc(f.zc),
          m_r0(f.reflection.front()), m_inertance(f.inertance)
    {
    }
    [[nodiscard]] double previous() const { return 2.0 * m_past / (1.0 - m_r0); }
    [[nodiscard]] double passThrough() const { return m_zc * (1.0 + m_r0) / (1.0 - m_r0); }
    [[nodiscard]] double inertance() const { return m_inertance; }
    /// Enter the flow; returns the radiated pressure.
    double after(double u)
    {
        m_forward.push((m_past + m_zc * u) / (1.0 - m_r0));
        const double out = m_out.empty() ? 0.0 : dotProduct(m_out.data(), m_forward.data(), m_out.size());
        m_past = dotProduct(m_r.data(), m_forward.data(), m_r.size());
        return out;
    }

private:
    std::vector<double> m_r, m_out;
    History m_forward;
    double m_zc, m_r0, m_inertance, m_past = 0.0;
};

/// The tube as a sum of modes; the output takes p+ = (p + Z_c u)/2 through the same radiation filter.
class ModalTube
{
public:
    ModalTube(const ModeSum& m, const TubeFilters& f) : m_core(m), m_out(f.radiation), m_forward(std::max<std::size_t>(1, m_out.size())), m_zc(f.zc) {}
    [[nodiscard]] double previous() const { return m_core.previous(); }
    [[nodiscard]] double passThrough() const { return m_core.passThrough(); }
    [[nodiscard]] double inertance() const { return 0.0; }
    double after(double u)
    {
        double out = 0.0;
        if (!m_out.empty())
        {
            m_forward.push(0.5 * (m_core.previous() + m_core.passThrough() * u + m_zc * u));
            out = dotProduct(m_out.data(), m_forward.data(), m_out.size());
        }
        m_core.after(u);
        return out;
    }

private:
    ModalCore m_core;
    std::vector<double> m_out;
    History m_forward;
    double m_zc;
};

enum class Onset
{
    Breath,  ///< the mouth pressure rises linearly in `riseS`
    Tongue,  ///< the pressure stands, the tongue holds the reed closed and lets go within `riseS`
    Guided,  ///< breath, and for the first `guideS` a sinusoid at `guideHz` on the mouth pressure (is the register stable at all?)
};

struct Play
{
    double pressure = 4000.0;
    double seconds = 0.8;
    Onset onset = Onset::Breath;
    double riseS = 0.004;
    double guideHz = 0.0;
    double guideS = 0.2;
    double volumeM3 = 0.0;
    double sweepTo = 0.0;    ///< > 0: the pressure moves linearly there from `sweepFromS` to the end
    double sweepFromS = 0.5;
};

struct Signals
{
    std::vector<double> p;    ///< mouthpiece pressure
    std::vector<double> gap;  ///< reed opening, not below 0
    std::vector<double> out;  ///< radiated pressure
};

template <class Tube>
Signals simulate(Tube tube, const Reed& reed, const Play& play, int rate, const Air& air)
{
    const auto n = static_cast<std::size_t>(play.seconds * rate);
    Signals s;
    s.p.resize(n);
    s.gap.resize(n);
    s.out.resize(n);
    const double h = 1.0 / rate, h2 = 2.0 * h;
    const double kappaW = reed.width * std::sqrt(2.0 / air.density);
    const double begin = reed.gap - reed.contactGap;
    constexpr double kTongue = 2.0e8;  // Pa/m, stiff against the reed
    const double c = play.volumeM3 / (air.density * air.speedOfSound * air.speedOfSound);
    const double yVolume = 2.0 * c / h, yMass = tube.inertance() > 0.0 ? 0.5 * h / tube.inertance() : 0.0;
    double mass = 0.0;  // flow into the mass
    double y = play.onset == Onset::Tongue ? reed.gap : 0.0, y1 = y, p1 = 0.0, q1 = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double t = static_cast<double>(i) * h;
        double mouth = play.pressure;
        if (play.sweepTo > 0.0 && t > play.sweepFromS)
            mouth += (play.sweepTo - play.pressure) * (t - play.sweepFromS) / (play.seconds - play.sweepFromS);
        if (play.onset != Onset::Tongue) mouth *= std::min(1.0, t / play.riseS);
        else mouth *= std::min(1.0, t / 0.005);
        if (play.onset == Onset::Guided && t < play.guideS)
            mouth += 0.5 * play.pressure * std::sin(2.0 * kPi * play.guideHz * t) * std::min(1.0, 4.0 * (1.0 - t / play.guideS));
        // the reed: y+ = a0 + a1 dp
        const double over = y - begin;
        const double fc = over > 0.0 ? reed.contact * (reed.contactPower == 2.0 ? over * over : std::pow(over, reed.contactPower)) : 0.0;
        double tongue = 0.0;
        if (play.onset == Onset::Tongue)
        {
            const double position = t < 0.02 ? reed.gap : reed.gap * (1.0 - (t - 0.02) / play.riseS);
            if (position > y && position > 0.0) tongue = std::min(kTongue * (position - y), 5.0e4);
        }
        const double damp = (reed.resistance + fc * reed.contactDamping) / h2;
        const double lead = 1.0 / (reed.mass / (h * h) + damp);
        const double a0 = lead * (reed.mass / (h * h) * (2.0 * y - y1) + damp * y1 - reed.stiffness * y - fc + tongue);
        const double ua = reed.area * (a0 - y1) / h2, ub = reed.area * lead / h2;
        // the tube with volume and mass in parallel (trapezoidal rule): p = b + d u
        const double bTube = tube.previous(), dTube = tube.passThrough();
        const double d = 1.0 / (1.0 / dTube + yVolume + yMass);
        const double b = d * (bTube / dTube + yVolume * p1 + q1 - mass - yMass * p1);
        const double x = mouth - b - d * ua;
        const double open = reed.signedGap ? reed.gap - y : std::max(0.0, reed.gap - y), kappa = kappaW * open;
        const double e = 1.0 + d * ub;
        const double root = (-d * kappa + std::sqrt(d * d * kappa * kappa + 4.0 * e * std::abs(x))) / (2.0 * e);
        const double dp = x >= 0.0 ? root * root : -root * root;
        const double u = (x >= 0.0 ? kappa * root : -kappa * root) + ua + ub * dp;
        const double p = b + d * u;
        q1 = yVolume * (p - p1) - q1;
        mass += yMass * (p + p1);
        s.out[i] = tube.after((p - bTube) / dTube);
        s.p[i] = p;
        s.gap[i] = open;
        p1 = p;
        const double y2 = a0 + lead * dp;
        y1 = y;
        y = y2;
    }
    return s;
}

struct Verdict
{
    double hz = 0.0;         ///< 0 = no periodic oscillation
    double periodicity = 0.0;
    double peak = 0.0;       ///< half of max - min of the mouthpiece pressure
    double closed = 0.0;     ///< share of the time with less than 5 % of the opening
};

/// The last `windowS` seconds: the first peak of the normalized autocorrelation that reaches `share` of the highest.
inline Verdict judge(const Signals& s, const Reed& reed, int rate, double lowest = 60.0, double windowS = 0.12, double share = 0.92)
{
    Verdict v;
    const auto w = static_cast<std::size_t>(windowS * rate);
    const auto lags = static_cast<std::size_t>(rate / lowest);
    if (s.p.size() < w + lags) return v;
    const double* x = s.p.data() + (s.p.size() - w - lags);
    double mean = 0.0, lo = 1e300, hi = -1e300;
    for (std::size_t i = 0; i < w + lags; ++i)
    {
        mean += x[i] / static_cast<double>(w + lags);
        lo = std::min(lo, x[i]);
        hi = std::max(hi, x[i]);
    }
    v.peak = 0.5 * (hi - lo);
    for (std::size_t i = s.gap.size() - w; i < s.gap.size(); ++i) v.closed += (s.gap[i] < 0.05 * reed.gap ? 1.0 : 0.0) / static_cast<double>(w);
    if (!(v.peak > 20.0)) return v;
    std::vector<double> z(w + lags);
    for (std::size_t i = 0; i < z.size(); ++i) z[i] = x[i] - mean;
    std::vector<double> nac(lags, 0.0);
    double e0 = 0.0, e1 = 0.0;
    for (std::size_t i = 0; i < w; ++i) e0 += z[i] * z[i];
    e1 = e0;
    for (std::size_t l = 0; l < lags; ++l)
    {
        nac[l] = 2.0 * dotProduct(z.data(), z.data() + l, w) / (e0 + e1);
        e1 += z[l + w] * z[l + w] - z[l] * z[l];
    }
    std::size_t from = 1;
    while (from + 1 < lags && nac[from] > 0.0) ++from;
    double best = 0.0;
    for (std::size_t l = from; l + 1 < lags; ++l) best = std::max(best, nac[l]);
    v.periodicity = best;
    if (best < 0.5) return v;
    for (std::size_t l = from; l + 1 < lags; ++l)
        if (nac[l] >= share * best && nac[l] >= nac[l - 1] && nac[l] > nac[l + 1])
        {
            const double den = nac[l - 1] - 2.0 * nac[l] + nac[l + 1];
            v.hz = rate / (static_cast<double>(l) + (den != 0.0 ? 0.5 * (nac[l - 1] - nac[l + 1]) / den : 0.0));
            break;
        }
    return v;
}

struct Case
{
    std::string id;
    Bore bore;       ///< without the volume of mouthpiece and reed
    double volume;   ///< at the input [m^3]
    Reed reed;
    double pressure;
    int key;
    int resonance;
    bool tenor;
};

inline Reed clarinetReed()
{
    Reed r;  // Chatziioannou et al. 2024 with the reading found in 37-4
    r.area = 98.6e-6;
    r.mass = 3.25e-6 / r.area;
    r.resistance = 3000.0 * r.mass;
    r.stiffness = 1.79e7;
    r.gap = 0.41e-3;
    r.contact = 6.0e6 / r.area;
    r.contactGap = 0.246e-3;
    r.contactDamping = 2.0;
    return r;
}

inline std::vector<Case> cases(const Air& air)
{
    std::vector<Case> all;
    const wood::Woodwind cl = wood::clarinet(), te = wood::tenorSaxophone();
    for (const wood::Fingering& f : cl.fingerings)
        all.push_back({"cl" + std::to_string(f.key), wood::fingeredBore(cl, f), 0.0, clarinetReed(), 4500.0, f.key, f.resonance, false});
    const Reed tenor;
    for (const wood::Fingering& f : te.fingerings)
        all.push_back({"te" + std::to_string(f.key), wood::fingeredBore(te, f), std::max(0.0, wood::kTenorReedVolumeM3 - tenor.equivalentVolume(air)), tenor,
                       3000.0, f.key, f.resonance, true});
    for (Case& c : all)
    {
        c.volume += c.bore.inputVolumeM3 > 0.0 && !c.tenor ? c.bore.inputVolumeM3 : 0.0;
        c.bore.inputVolumeM3 = 0.0;
    }
    return all;
}

/// The impedance with the volume and the compliance of the reed at rest in parallel.
inline Complex loaded(Complex z, const Case& c, double hz, const Air& air)
{
    const Complex y(0.0, 2.0 * kPi * hz * (c.volume + c.reed.equivalentVolume(air)) / (air.density * air.speedOfSound * air.speedOfSound));
    return 1.0 / (1.0 / z + y);
}

// the tenor against the mass of its cone, from `2026-12-30_S325_bauart.exe reference`
inline constexpr double kTenorFactor = 1.4, kTenorLength = 0.3;


/// The clarinet against its own bore, the tenor with the mass of its cone.
inline Reference referenceOf(bool tenor, const Bore& bore, const Air& air)
{
    if (!tenor) return {};
    return {kTenorFactor, kTenorLength * waveImpedance(bore, air) / air.speedOfSound};
}

}  // namespace bench
