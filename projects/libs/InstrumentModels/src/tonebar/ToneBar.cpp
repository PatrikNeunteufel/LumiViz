/**
 * @file ToneBar.cpp
 * @brief InstrumentModels, family 4: the tone of a mallet percussion instrument (derivation and origin in the header of
 *        `ToneBar.hpp`; taken over from IC `rechnung/klassen/04_platte_stab/ToneBar.cpp`, `bb7e6d6`, the calculation
 *        verbatim)
 */
#include "InstrumentModels/tonebar/ToneBar.hpp"

#include "InstrumentModels/common/Beam.hpp"
#include "InstrumentModels/common/Friction.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace lumi::core_models::tonebar
{

namespace
{

constexpr double kPi = std::numbers::pi;
/// At its end the tone fades out for this long (like the grand piano).
constexpr double kFadeOutS = 0.005;
/// At most this many torsional modes.
constexpr int kTorsionMax = 6;

/// The shapes of the uniform beam (free–free or clamped–free), computed once, normalized per node to the
/// modal mass 1 (total mass 1 kg).
struct Shapes
{
    Beam beam;
    std::vector<BeamMode> modes;
};

const Shapes& shapes(bool overhang)
{
    static const Shapes free = [] {
        Shapes f;
        f.beam.lengthM = 1.0;
        f.beam.densityKgM3 = 1.0 / (0.05 * 0.02);  // ρ·A·L = 1 kg
        f.beam.elements = 120;
        f.modes = bendingModes(f.beam, kBendingModesMax);
        return f;
    }();
    static const Shapes overhangShapes = [] {
        Shapes f;
        f.beam.lengthM = 1.0;
        f.beam.densityKgM3 = 1.0 / (0.05 * 0.02);
        f.beam.elements = 120;
        f.beam.left = Support::Clamped;
        f.modes = bendingModes(f.beam, kBendingModesMax);
        return f;
    }();
    return overhang ? overhangShapes : free;
}

double lin(const Curve& k, int n)
{
    return valueAtNote(k, n, Scale::Linear);
}

double logw(const Curve& k, int n)
{
    return valueAtNote(k, n, Scale::Logarithmic);
}

/// The opening of the flap at angle θ: two periods per revolution, residual opening r.
double opening(double theta, double r)
{
    return r + (1.0 - r) * 0.5 * (1.0 + std::cos(2.0 * theta));
}

/// The speed of the motor at time t (rev/s): the lane with run-up and run-down (linear in `runUp`).
class Motor
{
public:
    Motor(const std::vector<MotorPoint>& lane, double runUp) : m_lane(lane), m_runUp(std::max(1e-3, runUp))
    {
        std::stable_sort(m_lane.begin(), m_lane.end(), [](const MotorPoint& a, const MotorPoint& b) { return a.timeS < b.timeS; });
    }

    [[nodiscard]] double rotationSpeed(double t) const
    {
        // before the first position the motor stands still; at each position it runs linearly from the value it had to
        // the new one
        double value = 0.0;
        double begin = -1e9;
        double from = 0.0;
        double target = 0.0;
        for (const MotorPoint& s : m_lane)
        {
            if (s.timeS > t) break;
            from = valueAt(from, target, s.timeS - begin);
            begin = s.timeS;
            target = s.rotationSpeed;
        }
        value = valueAt(from, target, t - begin);
        return value;
    }

private:
    [[nodiscard]] double valueAt(double from, double target, double since) const
    {
        const double step = (target - from) / m_runUp;
        const double t = std::clamp(since, 0.0, m_runUp);
        return from + step * t;
    }

    std::vector<MotorPoint> m_lane;
    double m_runUp;
};

}  // namespace

ToneBarModes toneBarModes(const ToneBarPerformance& s, const ToneBarStroke& a)
{
    ToneBarModes result;
    if (a.rate <= 0) return result;
    const int n = std::clamp(a.note, s.noteMin, s.noteMax);
    const double limit = kPartialLimit * a.rate;
    const double f1 = a.hz * lin(s.fundamentalPerNote, n);
    const Shapes& f = shapes(s.cantilever);
    const double position = std::clamp(lin(s.strikePosition, n) + a.positionOffset, 0.0, 1.0);
    const double pickup = std::clamp(lin(s.pickupPosition, n), 0.0, 1.0);
    const double r2 = lin(s.ratio2, n);
    const double r3 = lin(s.ratio3, n);
    const double xi1 = sigmaFromT60(logw(s.t60S, n)) / (2.0 * kPi * f1);
    const double kappaXi = lin(s.dampingExponent, n);
    const double gExp = lin(s.radiationExponent, n);
    const auto count = s.fixedRatios.empty() ? f.modes.size() : std::min(f.modes.size(), s.fixedRatios.size());
    for (int k = 0; k < static_cast<int>(count); ++k)
    {
        double r = 1.0;
        if (!s.fixedRatios.empty())
            r = s.fixedRatios[static_cast<std::size_t>(k)];
        else if (k == 1)
            r = r2;
        else if (k >= 2)
        {
            // above the third mode the distance of the uniform beam (offen.md)
            r = r3 * f.modes[static_cast<std::size_t>(k)].hz / f.modes[2].hz;
        }
        const double hz = f1 * r;
        if (hz >= limit) break;
        ToneBarMode m;
        m.hz = hz;
        const double xi = xi1 * std::pow(r, kappaXi);
        m.t60S = kLn1000 / (xi * 2.0 * kPi * hz);
        m.shape = shapeAt(f.modes[static_cast<std::size_t>(k)], f.beam, position);
        m.pickup = shapeAt(f.modes[static_cast<std::size_t>(k)], f.beam, pickup);
        m.radiation = std::pow(static_cast<double>(k + 1), gExp);
        result.toneBar.push_back(m);
    }
    // Torsion: excited only off the longitudinal axis
    const double offset = lin(s.transverseOffset, n);
    const double rt = lin(s.torsionRatio, n);
    // without an offset the torsion gets nothing — then it is not computed (the effect is exactly zero)
    if (rt > 0.0 && offset != 0.0)
        for (int k = 1; k <= kTorsionMax; ++k)
        {
            const double hz = k * rt * f1;
            if (hz >= limit) break;
            ToneBarMode m;
            m.hz = hz;
            m.t60S = logw(s.torsionT60S, n);
            m.shape = std::sqrt(24.0) * offset * std::cos(k * kPi * position);
            m.pickup = 0.0;
            m.radiation = std::pow(static_cast<double>(k), gExp);
            m.torsion = true;
            result.toneBar.push_back(m);
        }
    // Partner
    if (s.partner != PartnerKind::None)
    {
        const double fr = f1 * lin(s.partnerRatio, n);
        const double xiP = logw(s.partnerXi, n);
        const double kPerCritical = lin(s.couplingPerCritical, n);
        const double gP = logw(s.partnerRadiation, n);
        for (int m = 1; m <= (s.partner == PartnerKind::TubeClosed ? 12 : 1); ++m)
        {
            const double hz = (2 * m - 1) * fr;
            if (hz >= limit) break;
            PartnerMode p;
            p.hz = hz;
            p.t60S = kLn1000 / (xiP * 2.0 * kPi * hz);
            p.radiation = gP;
            // the nearest bending mode in the window
            int best = -1;
            double distance = kPairWindow;
            for (std::size_t i = 0; i < result.toneBar.size(); ++i)
            {
                const ToneBarMode& sm = result.toneBar[i];
                if (sm.torsion || sm.partner >= 0) continue;
                const double d = std::abs(sm.hz - hz) / sm.hz;
                if (d < distance)
                {
                    distance = d;
                    best = static_cast<int>(i);
                }
            }
            if (best >= 0)
            {
                ToneBarMode& sm = result.toneBar[static_cast<std::size_t>(best)];
                sm.partner = static_cast<int>(result.partner.size());
                const double critical = 0.5 * std::abs(sigmaFromT60(p.t60S) - sigmaFromT60(sm.t60S));
                p.coupling = kPerCritical * critical;
            }
            result.partner.push_back(p);
        }
    }
    return result;
}

std::int64_t toneBarTail(const ToneBarPerformance& s, const ToneBarStroke& a, std::int64_t maxFrames)
{
    const ToneBarModes m = toneBarModes(s, a);
    double sigma = 1e300;
    for (const ToneBarMode& sm : m.toneBar)
    {
        double sig = sigmaFromT60(sm.t60S);
        if (sm.partner >= 0)
        {
            // coupled: the slower of the two eigenvalues of the pair
            const PartnerMode& p = m.partner[static_cast<std::size_t>(sm.partner)];
            const Complex ls(-sig, 0.0), lp(-sigmaFromT60(p.t60S), 0.0);
            const Complex d = std::sqrt(0.25 * (ls - lp) * (ls - lp) - p.coupling * p.coupling);
            sig = -std::max((0.5 * (ls + lp) + d).real(), (0.5 * (ls + lp) - d).real());
        }
        if (std::abs(sm.shape) > 1e-9) sigma = std::min(sigma, sig);
    }
    if (!(sigma < 1e299)) return 1;
    return std::clamp<std::int64_t>(static_cast<std::int64_t>(std::ceil(kLn1000 / sigma * a.rate)), 1, std::max<std::int64_t>(1, maxFrames));
}

void computeToneBarTone(const ToneBarPerformance& s, const ToneBarStroke& a, std::vector<float>& mono, std::int64_t frames, ToneBarMeasurement* measurement)
{
    mono.assign(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 0.0f);
    if (frames <= 0 || a.rate <= 0) return;
    const int note = std::clamp(a.note, s.noteMin, s.noteMax);
    const double fs = a.rate;
    const double dt = 1.0 / fs;
    const ToneBarModes sm = toneBarModes(s, a);
    const double mass = logw(s.massKg, note);
    // Bridge (KA1 a): the same sum of the accelerations, at the end times the mass — the force at the clamping
    const bool acoustic = s.pickupPoint == PickupPoint::Acoustic || s.pickupPoint == PickupPoint::Bridge;

    std::vector<Mode> modes;
    for (const ToneBarMode& m : sm.toneBar)
    {
        Mode mode = modeFrom(m.hz, m.t60S, mass, m.shape, m.shape, acoustic ? m.radiation : m.pickup,
                            acoustic ? Output::Acceleration : Output::Displacement);
        modes.push_back(mode);
    }
    ModalBank bank(modes, fs);
    std::vector<double> sum(static_cast<std::size_t>(frames), 0.0);
    std::int64_t n = 0;
    const bool bowed = s.bow && a.bowed;
    if (bowed)
    {
        // bowed: no strike — the bow acts in the free run below
    }
    else if (s.excitation == Excitation::Impulse)
    {
        const double tempo = s.tempoMax * std::pow(10.0, std::clamp(a.velocityLevel, -40, 0) / 20.0);
        std::vector<double> impulse;
        const ImpulseMeasurement st = applyImpulse(bank, s.mallet, tempo, impulse, s.oversampling);
        n = std::min<std::int64_t>(frames, st.frames);
        // during the contact only the output of the bar modes (the partners are hardly involved within 1 ms: κ·t ≪ 1);
        // with a pickup it is the displacement at the pickup
        for (std::int64_t i = 0; i < n; ++i) sum[static_cast<std::size_t>(i)] = impulse[static_cast<std::size_t>(i)];
        if (measurement != nullptr)
        {
            measurement->contactS = st.contactS;
            measurement->forcePeakN = st.forcePeakN;
            measurement->contacts = st.contacts;
        }
    }
    else
    {
        // Plucking (KA1 a, S183): the tongue statically displaced at the position by the force F = `pluckForceN` at
        // velocity level 0, then free: q_n(0) = F·φ_n/(m·ω_n²), q̇_n(0) = 0 → z = i·q(0) (Im(i·q·e^(λt)) =
        // q·e^(−σt)·cos ωt). The travel δ = F/k follows from the stiffness of the tongue (until S182 δ = 1 mm was fixed
        // on every tongue — the output then grew with ω², 37 LU over three octaves; with a fixed force the force at the
        // bridge is even over the key range)
        const double force = s.pluckForceN * std::pow(10.0, std::clamp(a.velocityLevel, -40, 0) / 20.0);
        double delta = 0.0;
        for (Mode& m : bank.modes())
        {
            const double q0 = force * m.pickupPoint / (mass * std::norm(m.lambda));
            m.state = Complex(0.0, q0);
            delta += m.pickupPoint * q0;
        }
        if (measurement != nullptr)
        {
            measurement->forcePeakN = force;
            measurement->displacementPeakM = std::abs(delta);
        }
    }

    // --- free: tick by tick (partner, motor, damper, pickup) ---
    const Motor motor(a.motor, s.runUpS);
    const bool withMotor = s.motor && !a.motor.empty();
    double theta = a.motorPhaseStart;
    const double sigmaD = s.damper != DamperKind::None ? sigmaFromT60(logw(s.damperT60S, note)) * std::clamp(a.contactPressure, 0.0, 1.0) : 0.0;
    std::vector<Mode>& bm = bank.modes();
    std::vector<Complex> partner(sm.partner.size(), Complex(0.0, 0.0));
    std::vector<Complex> lambdaP;
    for (const PartnerMode& p : sm.partner) lambdaP.push_back(Complex(-sigmaFromT60(p.t60S), 2.0 * kPi * p.hz));
    std::vector<Complex> pol(bm.size()), polD(bm.size());
    for (std::size_t i = 0; i < bm.size(); ++i)
    {
        pol[i] = std::exp(bm[i].lambda * dt);
        polD[i] = std::exp(Complex(std::min(bm[i].lambda.real(), -sigmaD), bm[i].lambda.imag()) * dt);
    }
    // fixed pairs without a motor: the matrix once (with and without damper)
    std::vector<std::array<Complex, 4>> pair(bm.size()), pairD(bm.size());
    for (std::size_t i = 0; i < bm.size(); ++i)
    {
        const int p = sm.toneBar[i].partner;
        if (p < 0) continue;
        const double kappa = sm.partner[static_cast<std::size_t>(p)].coupling;
        pair[i] = pairStep(bm[i].lambda, lambdaP[static_cast<std::size_t>(p)], kappa, dt);
        pairD[i] = pairStep(Complex(std::min(bm[i].lambda.real(), -sigmaD), bm[i].lambda.imag()), lambdaP[static_cast<std::size_t>(p)], kappa, dt);
    }
    const double d = s.pickupDistanceM;
    const double y0 = s.pickupOffsetM;
    const auto pickup = [&](double y) {
        if (s.pickupPoint == PickupPoint::Magnetic) return 1.0 / std::sqrt((y - y0) * (y - y0) + d * d);
        if (s.pickupPoint == PickupPoint::Electrostatic) return 1.0 / (d - std::min(y, 0.9 * d));
        // Slot (WU1 a): the capacitance between the edges of reed and slot as a bell over the plate plane, width T = d,
        // working point y0 — without a limit: a large travel runs out of the bell (saturation), it does not clip
        if (s.pickupPoint == PickupPoint::Slot) return 1.0 / (1.0 + ((y - y0) / d) * ((y - y0) / d));
        return 0.0;
    };
    double previous = pickup(0.0);
    if (!acoustic)
        for (std::int64_t i = 0; i < n; ++i)
        {
            if (measurement != nullptr) measurement->displacementPeakM = std::max(measurement->displacementPeakM, std::abs(sum[static_cast<std::size_t>(i)]));
            const double phi = pickup(sum[static_cast<std::size_t>(i)]);
            sum[static_cast<std::size_t>(i)] = (phi - previous) * fs;
            previous = phi;
        }
    // the pairs of the quadratic coupling (f_j ≈ 2·f_i, within 3 %)
    struct Square
    {
        std::size_t i, j;
        double k;  // c·m·ω_j²/L0
    };
    std::vector<Square> squares;
    if (s.quadraticCoupling != 0.0)
        for (std::size_t i = 0; i < bm.size(); ++i)
            for (std::size_t j = 0; j < bm.size(); ++j)
                if (!sm.toneBar[i].torsion && !sm.toneBar[j].torsion && std::abs(sm.toneBar[j].hz / sm.toneBar[i].hz - 2.0) < 0.06)
                    squares.push_back({i, j, s.quadraticCoupling * mass * std::pow(2.0 * kPi * sm.toneBar[j].hz, 2.0) / 1e-3});
    std::vector<double> modalForce(bm.size(), 0.0);
    // --- bow: the shapes at the bow point (end, on the axis — the torsion stays silent), v_B and F_B from the path ---
    std::vector<double> phiB(bm.size(), 0.0);
    double passThrough = 0.0;  // Δv at the bow point per N of force in the tick: Δt·Σφ²/m
    double vb = 0.0, fbFull = 0.0;
    const auto hold = static_cast<std::int64_t>(std::llround(std::max(0.0, a.holdS) * fs));
    const double bowAttack = std::max(1e-3, s.bowAttackS);
    bool sticks = false;
    double last = -1.0;
    std::int64_t stickCount = 0, measureCount = 0;
    if (bowed)
    {
        ToneBarPerformance sb = s;
        sb.strikePosition = curveFromPoints({{note, std::clamp(s.bowPosition, 0.0, 1.0)}});
        sb.transverseOffset = curveFromPoints({{note, 0.0}});
        ToneBarStroke begin = a;
        begin.positionOffset = 0.0;
        const ToneBarModes smB = toneBarModes(sb, begin);
        for (std::size_t k = 0; k < bm.size() && k < smB.toneBar.size(); ++k)
        {
            phiB[k] = smB.toneBar[k].shape;
            passThrough += phiB[k] * phiB[k] * dt / mass;
        }
        const double e = std::clamp(a.expression, 0.0, 1.0);
        vb = a.bowVbMS > 0.0 ? a.bowVbMS : s.bowVbPp * std::pow(s.bowVbFf / s.bowVbPp, e);
        if (a.bowForceN > 0.0)
            fbFull = a.bowForceN;
        else
        {
            // the centers of the windows at pp, mf, ff (if one is missing, the nearest), piecewise geometric
            std::array<double, 3> center = {0.0, 0.0, 0.0};
            for (std::size_t k = 0; k < 3; ++k)
                if (!s.bowForceLow[k].points.empty() && !s.bowForceHigh[k].points.empty())
                    center[k] = std::sqrt(logw(s.bowForceLow[k], note) * logw(s.bowForceHigh[k], note));
            if (center[1] <= 0.0) center[1] = center[0] > 0.0 ? center[0] : center[2];
            if (center[0] <= 0.0) center[0] = center[1];
            if (center[2] <= 0.0) center[2] = center[1];
            if (center[1] > 0.0)
                fbFull = e < 0.5 ? center[0] * std::pow(center[1] / center[0], 2.0 * e) : center[1] * std::pow(center[2] / center[1], 2.0 * e - 1.0);
        }
    }
    for (std::int64_t i = n; i < frames; ++i)
    {
        if (bowed && passThrough > 0.0)
        {
            const double t = static_cast<double>(i) * dt;
            double envelope = std::min(1.0, t / bowAttack);
            if (i >= hold) envelope *= std::max(0.0, 1.0 - (t - a.holdS) / bowAttack);
            const double fb = fbFull * envelope;
            double vh = 0.0;
            for (std::size_t k = 0; k < bm.size(); ++k) vh += phiB[k] * (bm[k].lambda * bm[k].state).imag();
            const double f = friction(vh, vb, fb, 1.0 / passThrough, s.bowMuS, sticks, last);
            if (fb <= 0.0) sticks = false;
            for (std::size_t k = 0; k < bm.size(); ++k)
                if (phiB[k] != 0.0) bm[k].state += phiB[k] * f * dt / (mass * bm[k].lambda.imag());
            if (i >= hold / 2 && i < hold && fb > 0.0)
            {
                ++measureCount;
                if (sticks) ++stickCount;
            }
        }
        const bool damped = a.damperStart >= 0 && i >= a.damperStart && sigmaD > 0.0;
        double w = 1.0;
        if (withMotor)
        {
            const double t = static_cast<double>(i) * dt;
            theta += 2.0 * kPi * motor.rotationSpeed(t) * dt;
            w = opening(theta, s.residualOpening);
        }
        double out = 0.0;
        double y = 0.0;
        if (!squares.empty())
        {
            std::fill(modalForce.begin(), modalForce.end(), 0.0);
            for (const Square& q : squares)
            {
                const double qi = bm[q.i].state.imag();
                const double qj = bm[q.j].state.imag();
                modalForce[q.i] -= 2.0 * q.k * qi * qj;
                modalForce[q.j] -= q.k * qi * qi;
            }
            for (std::size_t k = 0; k < bm.size(); ++k)
                bm[k].state += modalForce[k] * dt / (mass * bm[k].lambda.imag());
        }
        for (std::size_t k = 0; k < bm.size(); ++k)
        {
            Mode& m = bm[k];
            const double value = (m.out * m.state).imag();
            if (acoustic)
                out += value;
            else
                y += value;
            const int p = sm.toneBar[k].partner;
            if (p < 0)
            {
                m.state *= damped ? polD[k] : pol[k];
                continue;
            }
            Complex& zp = partner[static_cast<std::size_t>(p)];
            const PartnerMode& pm = sm.partner[static_cast<std::size_t>(p)];
            if (acoustic)
            {
                // the partner radiates with its acceleration; weight relative to the bar
                const Complex lp = lambdaP[static_cast<std::size_t>(p)];
                out += (pm.radiation * w * lp * lp * zp).imag();
            }
            std::array<Complex, 4> e;
            if (withMotor)
            {
                const Complex ls = damped ? Complex(std::min(m.lambda.real(), -sigmaD), m.lambda.imag()) : m.lambda;
                e = pairStep(ls, lambdaP[static_cast<std::size_t>(p)], pm.coupling * w, dt);
            }
            else
                e = damped ? pairD[k] : pair[k];
            const Complex zs = m.state;
            m.state = e[0] * zs + e[1] * zp;
            zp = e[2] * zs + e[3] * zp;
        }
        // uncoupled partner modes sound along (not excited by the bar, they stay zero)
        if (!acoustic)
        {
            if (measurement != nullptr) measurement->displacementPeakM = std::max(measurement->displacementPeakM, std::abs(y));
            const double phi = pickup(y);
            out = (phi - previous) * fs;
            previous = phi;
        }
        sum[static_cast<std::size_t>(i)] += out;
    }
    // Bridge (KA1 a): the force at the clamping — the shapes are normalized to the modal mass m, the sum of the
    // accelerations times m is the inertial force that drives the board
    if (s.pickupPoint == PickupPoint::Bridge)
        for (double& x : sum) x *= mass;
    if (bowed && measurement != nullptr)
    {
        measurement->stickShare = measureCount > 0 ? static_cast<double>(stickCount) / static_cast<double>(measureCount) : 0.0;
        const auto holdF = static_cast<std::size_t>(std::min<std::int64_t>(frames, hold));
        const auto begin = static_cast<std::size_t>(0.5 * a.holdS * fs);
        // the sustained part for the pitch — measuring happens in the tuner (IK2-2 a; IC measured here with YIN)
        if (holdF > begin + 4800)
            measurement->held.assign(sum.begin() + static_cast<std::ptrdiff_t>(begin), sum.begin() + static_cast<std::ptrdiff_t>(holdF));
    }
    const auto fade = std::min<std::int64_t>(frames, std::max<std::int64_t>(1, std::llround(kFadeOutS * fs)));
    for (std::int64_t i = 0; i < frames; ++i)
    {
        double value = sum[static_cast<std::size_t>(i)] / s.outputReference;
        const std::int64_t rest = frames - 1 - i;
        if (rest < fade) value *= static_cast<double>(rest) / static_cast<double>(fade);
        mono[static_cast<std::size_t>(i)] = static_cast<float>(value);
    }
}

}  // namespace lumi::core_models::tonebar
