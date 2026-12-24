/**
 * @file Stab.cpp
 * @brief InstrumentModels, Klasse 4: der Ton eines Stabspiels (Herleitung und Herkunft im Kopf von `Stab.hpp`;
 *        uebernommen aus IC `rechnung/klassen/04_platte_stab/Stab.cpp`, `bb7e6d6`, die Rechnung wortgleich)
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
/// Am Ende blendet der Ton so lange aus (wie der Fluegel).
constexpr double kFadeOutS = 0.005;
/// Hoechstens so viele Torsionsmoden.
constexpr int kTorsionMax = 6;

/// Die Formen des gleichfoermigen Balkens (frei–frei oder eingespannt–frei), einmal gerechnet, je Knoten auf die
/// modale Masse 1 (Gesamtmasse 1 kg) normiert.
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

/// Die Oeffnung der Klappe beim Winkel θ: zwei Perioden je Umdrehung, Restoeffnung r.
double opening(double theta, double r)
{
    return r + (1.0 - r) * 0.5 * (1.0 + std::cos(2.0 * theta));
}

/// Die Drehzahl des Motors zur Zeit t (U/s): die Spur mit Hoch- und Auslauf (linear in `hochlauf`).
class Motor
{
public:
    Motor(const std::vector<MotorPoint>& lane, double runUp) : m_lane(lane), m_runUp(std::max(1e-3, runUp))
    {
        std::stable_sort(m_lane.begin(), m_lane.end(), [](const MotorPoint& a, const MotorPoint& b) { return a.timeS < b.timeS; });
    }

    [[nodiscard]] double rotationSpeed(double t) const
    {
        // vor der ersten Stelle steht der Motor; an jeder Stelle laeuft er linear vom Wert, den er hatte, zum neuen
        double value = 0.0;
        double ab = -1e9;
        double from = 0.0;
        double target = 0.0;
        for (const MotorPoint& s : m_lane)
        {
            if (s.timeS > t) break;
            from = valueAt(from, target, s.timeS - ab);
            ab = s.timeS;
            target = s.rotationSpeed;
        }
        value = valueAt(from, target, t - ab);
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
            // ueber der dritten Mode der Abstand des gleichfoermigen Balkens (offen.md)
            r = r3 * f.modes[static_cast<std::size_t>(k)].hz / f.modes[2].hz;
        }
        const double hz = f1 * r;
        if (hz >= limit) break;
        ToneBarMode m;
        m.hz = hz;
        const double xi = xi1 * std::pow(r, kappaXi);
        m.t60S = kLn1000 / (xi * 2.0 * kPi * hz);
        m.form = formAn(f.modes[static_cast<std::size_t>(k)], f.beam, position);
        m.pickup = formAn(f.modes[static_cast<std::size_t>(k)], f.beam, pickup);
        m.radiation = std::pow(static_cast<double>(k + 1), gExp);
        result.toneBar.push_back(m);
    }
    // Torsion: nur ausserhalb der Laengsachse angeregt
    const double offset = lin(s.transverseOffset, n);
    const double rt = lin(s.torsionRatio, n);
    // ohne Versatz bekommt die Torsion nichts — dann wird sie nicht gerechnet (die Wirkung ist exakt null)
    if (rt > 0.0 && offset != 0.0)
        for (int k = 1; k <= kTorsionMax; ++k)
        {
            const double hz = k * rt * f1;
            if (hz >= limit) break;
            ToneBarMode m;
            m.hz = hz;
            m.t60S = logw(s.torsionT60S, n);
            m.form = std::sqrt(24.0) * offset * std::cos(k * kPi * position);
            m.pickup = 0.0;
            m.radiation = std::pow(static_cast<double>(k), gExp);
            m.torsion = true;
            result.toneBar.push_back(m);
        }
    // Partner
    if (s.partner != PartnerArt::None)
    {
        const double fr = f1 * lin(s.partnerRatio, n);
        const double xiP = logw(s.partnerXi, n);
        const double kPerCritical = lin(s.couplingPerCritical, n);
        const double gP = logw(s.partnerRadiation, n);
        for (int m = 1; m <= (s.partner == PartnerArt::TubeClosed ? 12 : 1); ++m)
        {
            const double hz = (2 * m - 1) * fr;
            if (hz >= limit) break;
            PartnerMode p;
            p.hz = hz;
            p.t60S = kLn1000 / (xiP * 2.0 * kPi * hz);
            p.radiation = gP;
            // die naechste Biegemode im Fenster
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
            // gekoppelt: der langsamere der beiden Eigenwerte des Paars
            const PartnerMode& p = m.partner[static_cast<std::size_t>(sm.partner)];
            const Complex ls(-sig, 0.0), lp(-sigmaFromT60(p.t60S), 0.0);
            const Complex d = std::sqrt(0.25 * (ls - lp) * (ls - lp) - p.coupling * p.coupling);
            sig = -std::max((0.5 * (ls + lp) + d).real(), (0.5 * (ls + lp) - d).real());
        }
        if (std::abs(sm.form) > 1e-9) sigma = std::min(sigma, sig);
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
    // Steg (KA1 a): dieselbe Summe der Beschleunigungen, am Ende mal der Masse — die Kraft an der Einspannung
    const bool acoustic = s.pickupPoint == PickupPoint::Acoustic || s.pickupPoint == PickupPoint::Bridge;

    std::vector<Mode> modes;
    for (const ToneBarMode& m : sm.toneBar)
    {
        Mode mode = modeFrom(m.hz, m.t60S, mass, m.form, m.form, acoustic ? m.radiation : m.pickup,
                            acoustic ? Output::Acceleration : Output::Displacement);
        modes.push_back(mode);
    }
    ModalBank bank(modes, fs);
    std::vector<double> sum(static_cast<std::size_t>(frames), 0.0);
    std::int64_t n = 0;
    const bool bowed = s.bow && a.bowed;
    if (bowed)
    {
        // gestrichen: kein Anschlag — der Bogen wirkt im freien Lauf unten
    }
    else if (s.excitation == Excitation::Impulse)
    {
        const double tempo = s.tempoMax * std::pow(10.0, std::clamp(a.velocityLevel, -40, 0) / 20.0);
        std::vector<double> impulse;
        const ImpulseMeasurement st = applyImpulse(bank, s.mallet, tempo, impulse, s.oversampling);
        n = std::min<std::int64_t>(frames, st.frames);
        // waehrend des Kontakts nur die Ausgabe der Stabmoden (die Partner sind in 1 ms kaum beteiligt: κ·t ≪ 1);
        // beim Tonabnehmer ist sie die Auslenkung am Abnehmer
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
        // Zupfen (KA1 a, S183): die Zunge statisch mit der Kraft F = `zupfKraftN` bei Stufe 0 an der Stelle ausgelenkt, dann
        // frei: q_n(0) = F·φ_n/(m·ω_n²), q̇_n(0) = 0 → z = i·q(0) (Im(i·q·e^(λt)) = q·e^(−σt)·cos ωt). Der Weg δ = F/k folgt
        // aus der Steife der Zunge (bis S182 war δ = 1 mm an jeder Zunge fest — dann wuchs der Ausgang mit ω², 37 LU ueber
        // drei Oktaven; die Kraft am Steg ist bei fester Kraft ueber den Umfang eben)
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

    // --- frei: Takt fuer Takt (Partner, Motor, Daempfer, Tonabnehmer) ---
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
    // feste Paare ohne Motor: die Matrix einmal (mit und ohne Daempfer)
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
        // Schlitz (WU1 a): die Kapazitaet zwischen Zungen- und Schlitzkante als Glocke ueber der Plattenebene, Breite T = d,
        // Arbeitspunkt y0 — ohne Grenze: ein grosser Weg laeuft aus der Glocke heraus (Saettigung), er klemmt nicht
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
    // die Paare der quadratischen Kopplung (f_j ≈ 2·f_i, auf 3 %)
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
    // --- Bogen: die Formen am Bogenpunkt (Ende, auf der Achse — die Torsion bleibt still), v_B und F_B aus dem Weg ---
    std::vector<double> phiB(bm.size(), 0.0);
    double passThrough = 0.0;  // Δv am Bogenpunkt je N Kraft im Takt: Δt·Σφ²/m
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
        ToneBarStroke ab = a;
        ab.positionOffset = 0.0;
        const ToneBarModes smB = toneBarModes(sb, ab);
        for (std::size_t k = 0; k < bm.size() && k < smB.toneBar.size(); ++k)
        {
            phiB[k] = smB.toneBar[k].form;
            passThrough += phiB[k] * phiB[k] * dt / mass;
        }
        const double e = std::clamp(a.expression, 0.0, 1.0);
        vb = a.bowVbMS > 0.0 ? a.bowVbMS : s.bowVbPp * std::pow(s.bowVbFf / s.bowVbPp, e);
        if (a.bowForceN > 0.0)
            fbFull = a.bowForceN;
        else
        {
            // die Mitten der Fenster bei pp, mf, ff (fehlt eins, das naechste), stueckweise geometrisch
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
                // der Partner strahlt mit seiner Beschleunigung; Gewicht gegen den Stab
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
        // nicht gekoppelte Partnermoden klingen mit (vom Stab nicht angeregt, bleiben null)
        if (!acoustic)
        {
            if (measurement != nullptr) measurement->displacementPeakM = std::max(measurement->displacementPeakM, std::abs(y));
            const double phi = pickup(y);
            out = (phi - previous) * fs;
            previous = phi;
        }
        sum[static_cast<std::size_t>(i)] += out;
    }
    // Steg (KA1 a): die Kraft an der Einspannung — die Formen sind auf die modale Masse m normiert, die Summe der
    // Beschleunigungen mal m ist die Traegheitskraft, die das Brett treibt
    if (s.pickupPoint == PickupPoint::Bridge)
        for (double& x : sum) x *= mass;
    if (bowed && measurement != nullptr)
    {
        measurement->stickShare = measureCount > 0 ? static_cast<double>(stickCount) / static_cast<double>(measureCount) : 0.0;
        const auto holdF = static_cast<std::size_t>(std::min<std::int64_t>(frames, hold));
        const auto ab = static_cast<std::size_t>(0.5 * a.holdS * fs);
        // der gehaltene Teil fuer die Tonhoehe — gemessen wird im Stimmer (IK2-2 a; IC mass hier mit YIN)
        if (holdF > ab + 4800)
            measurement->held.assign(sum.begin() + static_cast<std::ptrdiff_t>(ab), sum.begin() + static_cast<std::ptrdiff_t>(holdF));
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

}  // namespace lumi::kern::stab
