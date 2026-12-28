/**
 * @file BowedString.cpp
 * @brief InstrumentModels, family 3: the bowed string as the sum of its modes (see header)
 */
#include "InstrumentModels/bow/BowedString.hpp"

#include "InstrumentModels/common/Avx.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <stdexcept>

#if defined(LUMI_X64)
#include <immintrin.h>
#endif

namespace lumi::core_models::bow
{

namespace
{

using cplx = std::complex<double>;
constexpr double kPi = std::numbers::pi;

/// A mode over one tick, exact for a force that is linear between the ticks; its velocity answers an impulse with
/// Re c e^(λ t), c = λ / (i ω_d).
struct TickMode
{
    cplx lambda, pole, b0, b1;
};

TickMode tickMode(double omega, double decay, double dt)
{
    TickMode m;
    const double damped = std::sqrt(std::max(1e-12, omega * omega - decay * decay));
    m.lambda = cplx(-decay, damped);
    const cplx c = m.lambda / cplx(0.0, damped), x = m.lambda * dt;
    m.pole = std::exp(x);
    m.b0 = c * (m.pole - 1.0 - x) / (m.lambda * x);
    m.b1 = c * (m.pole * (x - 1.0) + 1.0) / (m.lambda * x);
    return m;
}

/// 1 in the band, cos² down to 0 at its end.
double bandWeight(double hz)
{
    if (hz <= BowedString::kBandPass) return 1.0;
    if (hz >= BowedString::kBandStop) return 0.0;
    const double c = std::cos(0.5 * kPi * (hz - BowedString::kBandPass) / (BowedString::kBandStop - BowedString::kBandPass));
    return c * c;
}

// --- one tick of the modes, n a multiple of four: scalar and AVX compute the same in the same order ---------------------

/// The fields of a family that the tick touches.
struct Fields
{
    double* zR;
    double* zI;
    const double *poleR, *poleI, *b0R, *b0I, *b1R, *b1I, *shape, *forceR, *forceI;
    std::size_t n;
};

/// Turns the modes by one tick with the old force; gives the velocity at the bow.
double turnScalar(const Fields& f, double force)
{
    double s[4] = {0.0, 0.0, 0.0, 0.0};
    for (std::size_t i = 0; i < f.n; ++i)
    {
        const double fe = f.shape[i] * force;
        const double r = f.zR[i] * f.poleR[i] - f.zI[i] * f.poleI[i] + f.b1R[i] * fe;
        f.zI[i] = f.zR[i] * f.poleI[i] + f.zI[i] * f.poleR[i] + f.b1I[i] * fe;
        f.zR[i] = r;
        s[i & 3] += f.shape[i] * r;
    }
    return (s[0] + s[1]) + (s[2] + s[3]);
}

/// Puts the new force in; gives the force on the bridge (0 for the torsion, whose force fields are zero).
double driveScalar(const Fields& f, double force)
{
    double s[4] = {0.0, 0.0, 0.0, 0.0};
    for (std::size_t i = 0; i < f.n; ++i)
    {
        const double fe = f.shape[i] * force;
        f.zR[i] += f.b0R[i] * fe;
        f.zI[i] += f.b0I[i] * fe;
        s[i & 3] += f.forceR[i] * f.zR[i] - f.forceI[i] * f.zI[i];
    }
    return (s[0] + s[1]) + (s[2] + s[3]);
}

#if defined(LUMI_X64)
LUMI_AVX double sumOf(__m256d s)
{
    alignas(32) double b[4];
    _mm256_store_pd(b, s);
    return (b[0] + b[1]) + (b[2] + b[3]);
}

LUMI_AVX double turnAvx(const Fields& f, double force)
{
    const __m256d k = _mm256_set1_pd(force);
    __m256d s = _mm256_setzero_pd();
    for (std::size_t i = 0; i < f.n; i += 4)
    {
        const __m256d r0 = _mm256_loadu_pd(f.zR + i), i0 = _mm256_loadu_pd(f.zI + i), pR = _mm256_loadu_pd(f.poleR + i), pI = _mm256_loadu_pd(f.poleI + i);
        const __m256d e = _mm256_loadu_pd(f.shape + i), fe = _mm256_mul_pd(e, k);
        const __m256d r = _mm256_add_pd(_mm256_sub_pd(_mm256_mul_pd(r0, pR), _mm256_mul_pd(i0, pI)), _mm256_mul_pd(_mm256_loadu_pd(f.b1R + i), fe));
        const __m256d m = _mm256_add_pd(_mm256_add_pd(_mm256_mul_pd(r0, pI), _mm256_mul_pd(i0, pR)), _mm256_mul_pd(_mm256_loadu_pd(f.b1I + i), fe));
        _mm256_storeu_pd(f.zI + i, m);
        _mm256_storeu_pd(f.zR + i, r);
        s = _mm256_add_pd(s, _mm256_mul_pd(e, r));
    }
    return sumOf(s);
}

LUMI_AVX double driveAvx(const Fields& f, double force)
{
    const __m256d k = _mm256_set1_pd(force);
    __m256d s = _mm256_setzero_pd();
    for (std::size_t i = 0; i < f.n; i += 4)
    {
        const __m256d fe = _mm256_mul_pd(_mm256_loadu_pd(f.shape + i), k);
        const __m256d r = _mm256_add_pd(_mm256_loadu_pd(f.zR + i), _mm256_mul_pd(_mm256_loadu_pd(f.b0R + i), fe));
        const __m256d m = _mm256_add_pd(_mm256_loadu_pd(f.zI + i), _mm256_mul_pd(_mm256_loadu_pd(f.b0I + i), fe));
        _mm256_storeu_pd(f.zR + i, r);
        _mm256_storeu_pd(f.zI + i, m);
        s = _mm256_add_pd(s, _mm256_sub_pd(_mm256_mul_pd(_mm256_loadu_pd(f.forceR + i), r), _mm256_mul_pd(_mm256_loadu_pd(f.forceI + i), m)));
    }
    return sumOf(s);
}
#endif

double turn(const Fields& f, double force)
{
#if defined(LUMI_X64)
    if (tickWithAvx()) return turnAvx(f, force);
#endif
    return turnScalar(f, force);
}

double drive(const Fields& f, double force)
{
#if defined(LUMI_X64)
    if (tickWithAvx()) return driveAvx(f, force);
#endif
    return driveScalar(f, force);
}

/// The bridge has changed its velocity: every transverse mode gets its share.
void kickScalar(double* zR, double* zI, const double* kickR, const double* kickI, std::size_t n, double change)
{
    for (std::size_t i = 0; i < n; ++i)
    {
        zR[i] -= kickR[i] * change;
        zI[i] -= kickI[i] * change;
    }
}

#if defined(LUMI_X64)
LUMI_AVX void kickAvx(double* zR, double* zI, const double* kickR, const double* kickI, std::size_t n, double change)
{
    const __m256d c = _mm256_set1_pd(change);
    for (std::size_t i = 0; i < n; i += 4)
    {
        _mm256_storeu_pd(zR + i, _mm256_sub_pd(_mm256_loadu_pd(zR + i), _mm256_mul_pd(_mm256_loadu_pd(kickR + i), c)));
        _mm256_storeu_pd(zI + i, _mm256_sub_pd(_mm256_loadu_pd(zI + i), _mm256_mul_pd(_mm256_loadu_pd(kickI + i), c)));
    }
}
#endif

void kick(double* zR, double* zI, const double* kickR, const double* kickI, std::size_t n, double change)
{
#if defined(LUMI_X64)
    if (tickWithAvx()) return kickAvx(zR, zI, kickR, kickI, n, change);
#endif
    kickScalar(zR, zI, kickR, kickI, n, change);
}

template <class M>
Fields fieldsOf(M& m)
{
    return {m.zR.data(), m.zI.data(), m.poleR.data(), m.poleI.data(), m.b0R.data(), m.b0I.data(), m.b1R.data(), m.b1I.data(),
            m.shape.data(), m.forceR.data(), m.forceI.data(), m.computed()};
}

}  // namespace

roundtrip::StringValues stoppedValues(const roundtrip::StringValues& string, double openLength, double length, const Finger& finger)
{
    roundtrip::StringValues s = string;
    // a length that misses the open one by rounding only is the open string
    if (length < openLength * (1.0 - 1e-6)) s.lossInner += finger.loss * std::pow(openLength / length, finger.place);
    return s;
}

double modeOmega(const roundtrip::StringValues& s, double length, int n)
{
    const double k2 = std::pow(n * kPi / length, 2);
    return std::sqrt((s.tension * k2 + s.bendingStiffness * k2 * k2) / s.mass);
}

double modeDecay(const roundtrip::StringValues& s, double length, int n)
{
    const double k2 = std::pow(n * kPi / length, 2), omega = modeOmega(s, length, n);
    return (s.tension * (s.lossInner * omega + s.lossAir) + s.bendingStiffness * s.lossBending * k2 * omega) /
           (2.0 * (s.tension + s.bendingStiffness * k2));
}

void BowedString::Modes::resize(std::size_t n)
{
    for (std::vector<double>* v :
         {&omega, &lambdaR, &lambdaI, &poleR, &poleI, &b0R, &b0I, &b1R, &b1I, &zR, &zI, &weight, &shape, &forceR, &forceI, &kickR, &kickI})
        v->assign((n + 3) & ~std::size_t{3}, 0.0);
}

BowedString::BowedString(const roundtrip::StringValues& string, const Torsion& torsion, double longest, double bowPlace, double rate,
                         const std::vector<BodyMode>& body, const Finger& finger)
    : m_string(string), m_torsion(torsion), m_finger(finger), m_longest(longest), m_length(longest), m_bowPlace(bowPlace)
{
    if (!(rate >= 2.0 * kBandStop) || !(string.tension > 0.0) || !(string.mass > 0.0) || !(longest > 0.0) || !(string.bendingStiffness >= 0.0) ||
        (torsion.speedRatio > 0.0 && (!(torsion.impedanceRatio > 0.0) || !(torsion.quality > 0.5))))
        throw std::invalid_argument("bowed string: tension, mass, length and torsion must be positive, the rate at least 40 kHz");
    m_dt = 1.0 / rate;
    int n = 0;
    while (modeOmega(string, longest, n + 1) < 2.0 * kPi * kBandStop) ++n;
    m_transverse.resize(static_cast<std::size_t>(n));
    if (torsion.speedRatio > 0.0)
        m_torsional.resize(static_cast<std::size_t>(kBandStop * 2.0 * longest / (torsion.speedRatio * std::sqrt(string.tension / string.mass))));
    m_body.resize(body.size());
    m_body.inBand = static_cast<int>(body.size());
    for (std::size_t i = 0; i < body.size(); ++i)
    {
        const BodyMode& b = body[i];
        const double omega = 2.0 * kPi * b.hz;
        const TickMode t = tickMode(omega, 0.5 * b.loss * omega, m_dt);
        m_body.poleR[i] = t.pole.real(), m_body.poleI[i] = t.pole.imag();
        m_body.b0R[i] = t.b0.real(), m_body.b0I[i] = t.b0.imag();
        m_body.b1R[i] = t.b1.real(), m_body.b1I[i] = t.b1.imag();
        m_body.shape[i] = b.shape;
        m_bodyThrough += b.shape * b.shape * t.b0.real();
    }
    tuneAll(false);
}

void BowedString::tune(Modes& m, bool transverse, bool gliding)
{
    const double speed = std::sqrt(m_string.tension / m_string.mass), z0 = std::sqrt(m_string.tension * m_string.mass);
    const double T = m_string.tension, EI = m_string.bendingStiffness, base = kPi / m_length;
    const double tOverM = T / m_string.mass, eOverM = EI / m_string.mass, torsional = m_torsion.speedRatio * speed,
                 inner = stoppedValues(m_string, m_longest, m_length, m_finger).lossInner,
                 air = m_string.lossAir, bending = m_string.lossBending, perQuality = 0.5 / m_torsion.quality, dt = m_dt;
    const auto omegaOf = [&](std::size_t i) {
        const double k = static_cast<double>(i + 1) * base, k2 = k * k;
        return transverse ? std::sqrt(tOverM * k2 + eOverM * k2 * k2) : torsional * k;
    };
    const auto was = static_cast<std::size_t>(gliding ? m.inBand : 0);
    constexpr double kStop = 2.0 * kPi * kBandStop;
    std::size_t n = static_cast<std::size_t>(m.inBand);
    while (n < m.size() && omegaOf(n) < kStop) ++n;
    while (n > 0 && omegaOf(n - 1) >= kStop) --n;
    const std::size_t kept = std::min(was, n);

    // slow change: each mode keeps E / ω; the pole turns on by the small difference
    double* __restrict omega = m.omega.data();
    double* __restrict lR = m.lambdaR.data();
    double* __restrict lI = m.lambdaI.data();
    double* __restrict zR = m.zR.data();
    double* __restrict zI = m.zI.data();
    double* __restrict moreR = m.b0R.data();
    double* __restrict moreI = m.b0I.data();
    const auto tuneMode = [&](std::size_t i, bool keep) {
        const double k = static_cast<double>(static_cast<int>(i) + 1) * base, k2 = k * k, stiff = EI * k2;
        const double w = transverse ? std::sqrt(tOverM * k2 + eOverM * k2 * k2) : torsional * k;
        const double decay = transverse ? (T * (inner * w + air) + stiff * bending * w) / (2.0 * (T + stiff)) : w * perQuality;
        const double damped = std::sqrt(w * w - decay * decay);
        if (keep)
        {
            const double f = std::sqrt(w / omega[i]);
            zR[i] *= f;
            zI[i] *= f;
            moreR[i] = (-decay - lR[i]) * dt;
            moreI[i] = (damped - lI[i]) * dt;
        }
        omega[i] = w;
        lR[i] = -decay;
        lI[i] = damped;
    };
    for (std::size_t i = 0; i < kept; ++i) tuneMode(i, true);
    for (std::size_t i = kept; i < n; ++i) tuneMode(i, false);
    m.inBand = static_cast<int>(n);
    for (std::size_t i = n; i < m.size(); ++i) m.zR[i] = m.zI[i] = m.shape[i] = m.forceR[i] = m.forceI[i] = m.kickR[i] = m.kickI[i] = 0.0;
    std::size_t edge = n;
    while (edge > 0 && omega[edge - 1] > 2.0 * kPi * kBandPass) --edge;
    std::fill_n(m.weight.begin(), static_cast<std::ptrdiff_t>(edge), 1.0);
    for (std::size_t i = edge; i < n; ++i) m.weight[i] = bandWeight(omega[i] / (2.0 * kPi));

    const std::size_t series = kept > 0 && std::abs(moreI[kept - 1]) < 0.02 ? kept : 0;
    double* __restrict poleR = m.poleR.data();
    double* __restrict poleI = m.poleI.data();
    for (std::size_t i = 0; i < series; ++i)
    {
        const double x = moreR[i], y = moreI[i], y2 = y * y;
        const double e = 1.0 + x * (1.0 + x * (0.5 + x * (1.0 / 6.0 + x * (1.0 / 24.0))));
        const double co = e * (1.0 - y2 * (0.5 - y2 * (1.0 / 24.0 - y2 * (1.0 / 720.0))));
        const double si = e * y * (1.0 - y2 * (1.0 / 6.0 - y2 * (1.0 / 120.0 - y2 * (1.0 / 5040.0))));
        const double r = poleR[i] * co - poleI[i] * si;
        poleI[i] = poleR[i] * si + poleI[i] * co;
        poleR[i] = r;
    }
    for (std::size_t i = series; i < n; ++i)
    {
        const double e = std::exp(lR[i] * dt), y = lI[i] * dt;
        poleR[i] = e * std::cos(y), poleI[i] = e * std::sin(y);
    }

    // the modal mass μ L / 2 (torsion: μ = Z_R / c_R)
    m.root = std::sqrt(0.5 * (transverse ? m_string.mass : m_torsion.impedanceRatio * z0 / (m_torsion.speedRatio * speed)) * m_length);
    double* __restrict b1R = m.b1R.data();
    double* __restrict b1I = m.b1I.data();
    const double perTick = 1.0 / dt;
    for (std::size_t i = 0; i < n; ++i)
    {
        // b₀ = g (p − 1 − x), b₁ = g (p (x − 1) + 1) with x = λ dt, g = 1 / (i ω_d λ dt)
        const double w = omega[i], xR = lR[i] * dt, xI = lI[i] * dt, pR = poleR[i], pI = poleI[i];
        const double both = 1.0 / (w * w * lI[i]);
        const double gR = -perTick * lI[i] * both, gI = -perTick * lR[i] * both;
        const double aR = pR - 1.0 - xR, aI = pI - xI;
        const double cR = pR * (xR - 1.0) - pI * xI + 1.0, cI = pR * xI + pI * (xR - 1.0);
        moreR[i] = gR * aR - gI * aI, moreI[i] = gR * aI + gI * aR;
        b1R[i] = gR * cR - gI * cI, b1I[i] = gR * cI + gI * cR;
    }
    if (!transverse) return;
    double* __restrict forceR = m.forceR.data();
    double* __restrict forceI = m.forceI.data();
    double* __restrict kickR = m.kickR.data();
    double* __restrict kickI = m.kickI.data();
    const double* __restrict weight = m.weight.data();
    const double scale = m_string.mass / (base * m.root);
    for (std::size_t i = 0; i < n; ++i)
    {
        // force on the bridge m ω² / (k λ) per z, drive m (p − 1) / (k λ dt) per change of the bridge velocity
        const double number = static_cast<double>(static_cast<int>(i) + 1), w2 = omega[i] * omega[i], both = scale * weight[i] / (number * w2);
        const double f = both * w2, d = both * perTick, cI = -lI[i], qR = poleR[i] - 1.0, qI = poleI[i];
        forceR[i] = f * lR[i], forceI[i] = f * cI;
        kickR[i] = d * (qR * lR[i] - qI * cI), kickI[i] = d * (qR * cI + qI * lR[i]);
    }
}

void BowedString::place(Modes& m)
{
    // sin(n β) by rotation
    const double beta = kPi * m_bowPlace / m_length, c = std::cos(beta), s = std::sin(beta);
    const double perRoot = 1.0 / m.root;
    double si = 0.0, co = 1.0;
    for (std::size_t i = 0; i < m.sounding(); ++i)
    {
        const double next = si * c + co * s;
        co = co * c - si * s;
        si = next;
        m.shape[i] = si * m.weight[i] * perRoot;
    }
}

void BowedString::updateAdmittance()
{
    m_admittance = 0.0;
    for (const Modes* m : {&m_transverse, &m_torsional})
        for (std::size_t i = 0; i < m->sounding(); ++i) m_admittance += m->shape[i] * m->shape[i] * m->b0R[i];
}

void BowedString::tuneAll(bool gliding)
{
    tune(m_transverse, true, gliding);
    tune(m_torsional, false, gliding);
    place(m_transverse);
    place(m_torsional);
    updateAdmittance();
    m_kick = 0.0;
    const Modes& m = m_transverse;
    for (std::size_t i = 0; i < m.sounding(); ++i) m_kick += m.forceR[i] * m.kickR[i] - m.forceI[i] * m.kickI[i];
}

double BowedString::approach() { return turn(fieldsOf(m_transverse), m_force) + turn(fieldsOf(m_torsional), m_force); }

double BowedString::apply(double force)
{
    double onBridge = drive(fieldsOf(m_transverse), force);
    if (m_torsional.inBand > 0) (void)drive(fieldsOf(m_torsional), force);
    m_force = force;
    Modes& m = m_transverse;
    if (m_body.inBand > 0)
    {
        const double free = turn(fieldsOf(m_body), m_bridgeForce);
        // F = F₀ − κ (v − v_old) − (T / L) (y_old + dt/2 (v + v_old)), v = v_free + D F
        const double spring = m_string.tension / m_length, half = 0.5 * m_dt, old = m_bridgeVelocity;
        double h = m_kick + half * spring;
        onBridge = onBridge + m_kick * old - spring * (m_bridgeDisplacement + half * old);
        if (m_mute > 0.0)
        {
            // the mass takes m (3 v − 4 v_old + v_older) / (2 dt)
            const double c = 0.5 * m_mute / m_dt;
            onBridge += c * (4.0 * old - m_olderVelocity);
            h += 3.0 * c;
            m_olderVelocity = old;
        }
        onBridge = (onBridge - h * free) / (1.0 + h * m_bodyThrough);
        m_bridgeVelocity = free + m_bodyThrough * onBridge;
        m_bridgeDisplacement += half * (m_bridgeVelocity + old);
        (void)drive(fieldsOf(m_body), onBridge);
        kick(m.zR.data(), m.zI.data(), m.kickR.data(), m.kickI.data(), m.computed(), m_bridgeVelocity - old);
    }
    m_bridgeForce = onBridge;
    return onBridge;
}

void BowedString::glideTo(double length)
{
    const double to = std::min(length, m_longest);
    if (!(to > 0.0) || to == m_length) return;
    m_length = to;
    tuneAll(true);
}

void BowedString::setBowPlace(double bowPlace)
{
    m_bowPlace = bowPlace;
    place(m_transverse);
    place(m_torsional);
    updateAdmittance();
}

void BowedString::jumpTo(double length)
{
    const double to = std::min(length, m_longest), from = m_length;
    if (!(to > 0.0) || to == from) return;
    // displacement and velocity per mode of the old length (m and m/s, without the mass)
    struct Shape
    {
        std::vector<double> u, v;
    };
    const auto read = [](const Modes& m) {
        Shape s{std::vector<double>(m.size(), 0.0), std::vector<double>(m.size(), 0.0)};
        for (std::size_t i = 0; i < m.sounding(); ++i)
        {
            s.v[i] = m.zR[i] / m.root;
            s.u[i] = (cplx(m.zR[i], m.zI[i]) / cplx(m.lambdaR[i], m.lambdaI[i])).real() / m.root;
        }
        return s;
    };
    const Shape before[2] = {read(m_transverse), read(m_torsional)};
    const double energyBefore = energy();
    m_length = to;
    tuneAll(false);
    const double common = std::min(from, to);
    Modes* const families[2] = {&m_transverse, &m_torsional};
    for (int family = 0; family < 2; ++family)
    {
        Modes& m = *families[family];
        const Shape& old = before[family];
        const std::size_t n = m.size();
        std::vector<double> sinOld(n), cosOld(n);
        double held = 0.0;  // the displacement where the finger takes the string
        for (std::size_t i = 0; i < n; ++i)
        {
            const double a = static_cast<double>(i + 1) * kPi / from * common;
            sinOld[i] = std::sin(a), cosOld[i] = std::cos(a);
            if (to < from) held += old.u[i] * sinOld[i];
        }
        for (std::size_t j = 0; j < m.sounding(); ++j)
        {
            const double kappa = static_cast<double>(j + 1) * kPi / to;
            const double sj = std::sin(kappa * common), cj = std::cos(kappa * common);
            double u = 0.0, v = 0.0;
            for (std::size_t i = 0; i < n; ++i)
            {
                // (2 / L) ∫₀^common sin(k x) sin(κ x) dx
                const double k = static_cast<double>(i + 1) * kPi / from, minus = k - kappa, plus = k + kappa;
                const double sPlus = sinOld[i] * cj + cosOld[i] * sj;
                const double sMinus = std::abs(minus) * common < 1e-6 ? common : (sinOld[i] * cj - cosOld[i] * sj) / minus;
                const double p = (sMinus - sPlus / plus) / to;
                u += p * old.u[i];
                v += p * old.v[i];
            }
            // the static triangle held · x / L of the finger: its share of mode j is 2 (−1)^(j+1) / (κ L)
            if (to < from) u -= held * 2.0 * (j % 2 == 0 ? 1.0 : -1.0) / (kappa * to);
            const double w2 = m.lambdaR[j] * m.lambdaR[j] + m.lambdaI[j] * m.lambdaI[j];
            u *= m.root, v *= m.root;
            m.zR[j] = v;
            m.zI[j] = (u * w2 - m.lambdaR[j] * v) / m.lambdaI[j];
        }
    }
    const double now = energy();
    if (now <= energyBefore) return;
    const double back = std::sqrt(energyBefore / now);
    for (Modes* m : families)
        for (std::size_t j = 0; j < m->sounding(); ++j) m->zR[j] *= back, m->zI[j] *= back;
}

double BowedString::modeEnergy(int n) const
{
    const auto i = static_cast<std::size_t>(n - 1);
    if (n < 1 || i >= m_transverse.sounding()) return 0.0;
    const cplx l(m_transverse.lambdaR[i], m_transverse.lambdaI[i]);
    const double v = m_transverse.zR[i], u = (cplx(m_transverse.zR[i], m_transverse.zI[i]) / l).real();
    return 0.5 * (v * v + std::norm(l) * u * u);
}

double BowedString::energy() const
{
    double e = 0.0;
    for (const Modes* m : {&m_transverse, &m_torsional})
        for (std::size_t i = 0; i < m->sounding(); ++i)
        {
            const cplx l(m->lambdaR[i], m->lambdaI[i]);
            const double u = (cplx(m->zR[i], m->zI[i]) / l).real();
            e += 0.5 * (m->zR[i] * m->zR[i] + std::norm(l) * u * u);
        }
    return e;
}

}  // namespace lumi::core_models::bow
