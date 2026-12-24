/**
 * @file Reed.cpp
 * @brief InstrumentModels, family 10: the tone of a free reed (derivation and origin in the header of
 *        `Reed.hpp`)
 */
#include "InstrumentModels/reed/Reed.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::core_models::reed
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr double kRho = 1.2041, kC = 343.0;
constexpr int kOversampling = 4;

double hzOf(double note)
{
    return 440.0 * std::exp2((note - 69.0) / 12.0);
}

double on(const Curve& k, int note)
{
    return valueAtNote(k, note, Scale::Logarithmic);
}

/// Read a lane forward, frame by frame — the same values as `laneValue`, without searching every time.
class LaneReader
{
public:
    explicit LaneReader(const Lane& s) : m_p(s.points) {}
    double at(Frames f)
    {
        if (m_p.empty()) return 0.0;
        if (f <= m_p.front().frame) return m_p.front().value;
        if (f >= m_p.back().frame) return m_p.back().value;
        while (m_i + 1 < m_p.size() && m_p[m_i + 1].frame <= f) ++m_i;  // m_p[m_i].frame <= f < m_p[m_i + 1].frame
        const LanePoint& x = m_p[m_i];
        const LanePoint& y = m_p[m_i + 1];
        const double u = static_cast<double>(f - x.frame) / static_cast<double>(y.frame - x.frame);
        return x.value + u * (y.value - x.value);
    }

private:
    const std::vector<LanePoint>& m_p;
    std::size_t m_i = 0;
};

}  // namespace

ReedAtKey reedAt(const ReedPerformance& s, int reedNote)
{
    ReedAtKey z;
    z.length = on(s.lengthM, reedNote);
    z.width = on(s.widthM, reedNote);
    // the mass from the mass per effective area (the order as on the test bench S190)
    z.mass = on(s.arealMass, reedNote) * 0.5 * z.length * z.width;
    z.zeta = on(s.zeta, reedNote);
    z.rest = on(s.restM, reedNote);
    z.gap = on(s.sideGapM, reedNote);
    z.reedChamber = on(s.reedChamberM3, reedNote);
    z.channelLength = on(s.channelLengthM, reedNote);
    z.channelArea = on(s.channelAreaM2, reedNote);
    z.valve = on(s.valveAreaM2, reedNote);
    return z;
}

double windAt(const ReedPerformance& s, double expression)
{
    const double e = std::clamp(expression, 0.0, 1.0);
    return s.windMinPa * std::pow(s.windMaxPa / s.windMinPa, e);
}

double windCenter(const ReedPerformance& s)
{
    return windAt(s, 0.5);
}

double bendStep(int k)
{
    return std::exp2(-(k + 1) / 4.0);
}

KeyBend bendAt(const ReedPerformance& s, int note)
{
    KeyBend b;
    if (!s.bendByValve || s.bendLimitOpening.points.empty() || s.bendLimitCent.points.empty() ||
        static_cast<int>(s.bendCentPerStep.size()) != kBendSteps)
        return b;
    const int n = std::clamp(note, s.noteMin, s.noteMax);
    const double limitF = std::clamp(valueAtNote(s.bendLimitOpening, n, Scale::Logarithmic), 1e-6, 1.0);
    const double limitC = std::min(0.0, valueAtNote(s.bendLimitCent, n, Scale::Linear));
    b.isBending = limitC < 0.0;
    b.opening.push_back(1.0);
    b.cent.push_back(0.0);
    for (int k = 0; k < kBendSteps && bendStep(k) > limitF; ++k)
    {
        b.opening.push_back(bendStep(k));
        b.cent.push_back(std::min(0.0, valueAtNote(s.bendCentPerStep[static_cast<std::size_t>(k)], n, Scale::Linear)));
    }
    b.opening.push_back(limitF);
    b.cent.push_back(limitC);
    return b;
}

double openingFor(const KeyBend& b, double cent)
{
    if (!b.isBending || cent >= 0.0) return 1.0;
    const double target = std::max(cent, b.cent.back());
    if (target >= 0.0) return 1.0;
    // from the open valve to the limit: the first piece that reaches the bend
    double fPrevious = b.opening.front(), cPrevious = b.cent.front();
    for (std::size_t k = 1; k < b.opening.size(); ++k)
    {
        const double f = b.opening[k], c = b.cent[k];
        if (c <= target && c < cPrevious)
        {
            const double u = (target - cPrevious) / (c - cPrevious);
            return std::exp(std::log(fPrevious) + u * (std::log(f) - std::log(fPrevious)));
        }
        fPrevious = f;
        cPrevious = std::min(cPrevious, c);
    }
    return b.opening.back();
}

double valveForCent(const ReedPerformance& s, int note, double cent)
{
    return openingFor(bendAt(s, note), cent);
}

dynamics::AtLevel levelAt(const ReedPerformance& s, int note, double velocityLevelDb)
{
    return dynamics::atLevel(s.strengthPerLevel, s.dynamicsDb, std::clamp(note, s.noteMin, s.noteMax), velocityLevelDb);
}

double strengthAt(const ReedPerformance& s, int note, double velocityLevelDb)
{
    return levelAt(s, note, velocityLevelDb).strength;
}

double tailAt(const ReedPerformance& s, int note)
{
    if (s.tailS.points.empty()) return 1.0;
    return std::max(0.0, valueAtNote(s.tailS, std::clamp(note, s.noteMin, s.noteMax), Scale::Logarithmic));
}

void computeOneReed(const ReedPerformance& s, double f0, int reedNote, const ReedStroke& a, std::vector<double>& out, std::int64_t frames,
                     ReedMeasurement* measurement)
{
    out.assign(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 0.0);
    if (measurement != nullptr && measurement->displacement != nullptr) measurement->displacement->assign(out.size(), 0.0);
    if (frames <= 0 || f0 <= 0.0) return;
    const double fs = static_cast<double>(a.rate) * kOversampling, dt = 1.0 / fs;
    const ReedAtKey z = reedAt(s, reedNote);
    const double length = z.length, mass = z.mass;
    const double w0 = 2.0 * kPi * f0;
    const double stiffness = mass * w0 * w0, damping = 2.0 * z.zeta * mass * w0;
    const double sr = 0.5 * length * z.width;  // effective area for the force (open)
    double p0 = a.pressurePa > 0.0 ? a.pressurePa : windAt(s, a.expression);
    // the valve: the bend closes it (Adachi: smaller opening → lower); whatever the physics does not yield is dropped
    // (F-2 a: the model truncates)
    double valve = z.valve * (a.valveFactor > 0.0 ? std::min(1.0, a.valveFactor) : 1.0);
    const double inertia = kRho * z.channelLength / z.channelArea;
    const double kChamber = kRho * kC * kC / z.reedChamber;
    const auto hold = static_cast<std::int64_t>(std::llround(a.holdS * a.rate)) * kOversampling;
    double y = 0.0, v = 0.0, p1 = 0.0, u = 0.0, uPrevious = 0.0, phaseV = 0.0;
    double yMax = 0.0;
    std::vector<double> sum(static_cast<std::size_t>(frames), 0.0);
    std::vector<double>* lane = measurement != nullptr ? measurement->displacement : nullptr;
    // 34j-7 (ZV3 a): the contours, read per output value (the four steps in between hold it)
    const bool expressionRunning = a.pressurePa <= 0.0 && !a.expressionContour.points.empty();
    const bool pitchRunning = a.valveFactor <= 0.0 && !a.pitchContour.points.empty();
    const bool vibratoRunning = !a.vibratoContour.points.empty();
    const bool bellowsRunning = !a.bellowsContour.points.empty();
    const KeyBend bend = pitchRunning ? bendAt(s, a.note) : KeyBend{};
    LaneReader eReader(a.expressionContour), pReader(a.pitchContour), vReader(a.vibratoContour), bReader(a.bellowsContour);
    double vibratoCent = a.vibratoCent;
    int direction = bellowsRunning ? (bReader.at(0) >= 0.5 ? 1 : 0) : 0;
    double laneChangeS = -1.0;
    for (std::int64_t n = 0; n < frames * kOversampling; ++n)
    {
        const double t = static_cast<double>(n) * dt;
        if (n % kOversampling == 0)
        {
            const Frames i = n / kOversampling;
            if (expressionRunning) p0 = windAt(s, eReader.at(i));
            if (pitchRunning) valve = z.valve * openingFor(bend, pReader.at(i));
            if (vibratoRunning) vibratoCent = vReader.at(i);
            if (bellowsRunning)
                if (const int r = bReader.at(i) >= 0.5 ? 1 : 0; r != direction)
                {
                    direction = r;
                    laneChangeS = t;
                }
        }
        // the wind: rise 20 ms, release 30 ms (open), vibrato, bellows change (dip 60 ms, open)
        double env = std::min(1.0, t / 0.02);
        if (n >= hold) env *= std::max(0.0, 1.0 - (t - a.holdS) / 0.03);
        if (a.bellowsChangeS >= 0.0 && t >= a.bellowsChangeS && t < a.bellowsChangeS + 0.06)
            env *= 0.2 + 0.8 * std::abs(std::cos(kPi * (t - a.bellowsChangeS) / 0.06));
        if (laneChangeS >= 0.0 && t < laneChangeS + 0.06) env *= 0.2 + 0.8 * std::abs(std::cos(kPi * (t - laneChangeS) / 0.06));
        phaseV += 2.0 * kPi * a.vibratoHz * dt;
        const double p = p0 * env * (1.0 + 0.002 * vibratoCent * std::sin(phaseV));
        // the valve (Bernoulli): flow from the bellows into the reed chamber
        const double dpv = p - p1;
        const double uIn = valve * std::sqrt(2.0 * std::abs(dpv) / kRho) * (dpv >= 0.0 ? 1.0 : -1.0);
        // the slot: flow area and inertial flow
        const double su = z.width * std::sqrt((y + z.rest) * (y + z.rest) + z.gap * z.gap);
        // the pressure at the reed (behind the inertial channel): the jet through the slot, p₂ = ½ρ(U/S_u)²; U solved
        // in closed
        // form (implicit): T·(U′ − U)/Δt = p₁ − c·U′|U′| with c = ½ρ/S_u² — otherwise it became unstable with small inertance
        const double c = 0.5 * kRho / (su * su);
        const double rhs = u + dt * p1 / inertia, g = dt * c / inertia;
        u = rhs >= 0.0 ? (-1.0 + std::sqrt(1.0 + 4.0 * g * rhs)) / (2.0 * g) : (1.0 - std::sqrt(1.0 - 4.0 * g * rhs)) / (2.0 * g);
        const double p2 = c * u * std::abs(u);
        // the reed chamber: mass conserved; when the reed swings through outward (v < 0), the volume of the chamber grows
        // by S_r·|v| and its pressure falls (with the other sign the pitch rose when the valve closed —
        // finding IC session 4; Adachi: the effective stiffness drops)
        p1 += dt * kChamber * (uIn - u + sr * v);
        // the reed (symplectic): y negative towards the slot — p₂ pushes it in
        const double force = -sr * p2 - stiffness * y - damping * v;
        v += dt * force / mass;
        y += dt * v;
        if (n > hold / 2 && n < hold) yMax = std::max(yMax, std::abs(y));
        if (n % kOversampling == kOversampling - 1)
        {
            const auto i = static_cast<std::size_t>(n / kOversampling);
            sum[i] = kRho / (4.0 * kPi) * (u - uPrevious) * a.rate;
            uPrevious = u;
            if (lane != nullptr) (*lane)[i] = y;
        }
    }
    out = sum;
    if (measurement != nullptr) measurement->amplitudeRel = yMax / length;
}

ReedOfCourse reedOfCourse(const ReedPerformance& s, const Course& c, int note)
{
    const double n = std::clamp(note + c.semitones, s.noteMin - 24, s.noteMax + 24);
    const double target = hzOf(n) + c.beatingA4Hz * std::sqrt(hzOf(n) / 440.0);
    // f₀ from the tuning of the note, shifted by the beating (open: f₀ ∝ playing frequency nearby)
    const int n0 = std::clamp(static_cast<int>(n), s.noteMin, s.noteMax);
    const double ratio = s.naturalFrequencyPerNote.points.empty() ? 1.02 : valueAtNote(s.naturalFrequencyPerNote, n0, Scale::Logarithmic) / hzOf(n0);
    return ReedOfCourse{target * ratio, target, n0};
}

void computeReedTone(const ReedPerformance& s, const ReedStroke& a, std::vector<float>& mono, std::int64_t frames, ReedMeasurement* measurement)
{
    mono.assign(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 0.0f);
    if (frames <= 0 || a.rate <= 0) return;
    const bool bass = s.bassFrom > 0 && a.note < s.bassFrom;
    const std::vector<Course>& courses = bass ? s.bassCourses : s.courses;
    std::vector<double> sum(static_cast<std::size_t>(frames), 0.0), tone;
    // the valve of the key opens equally for all its reeds: the bend from the curve of the played note (ZV9 a)
    ReedStroke b = a;
    if (b.valveFactor <= 0.0 && a.pitchContour.points.empty()) b.valveFactor = valveForCent(s, a.note, a.pitchCent);
    bool first = true;
    for (const Course& c : courses)
    {
        const ReedOfCourse z = reedOfCourse(s, c, a.note);
        computeOneReed(s, z.f0, z.note, b, tone, frames, first ? measurement : nullptr);
        first = false;
        for (std::size_t i = 0; i < sum.size(); ++i) sum[i] += c.level * tone[i];
    }
    // casing (harmonium, cassotto): a first-order low-pass (open — DAFx23: 10 biquads, values not available)
    if (s.housingLowPassHz > 0.0)
    {
        const double k = 1.0 - std::exp(-2.0 * kPi * s.housingLowPassHz / a.rate);
        double z = 0.0;
        for (double& x : sum) x = (z += k * (x - z));
    }
    const auto fade = std::min<std::int64_t>(frames, std::max<std::int64_t>(1, std::llround(0.005 * a.rate)));
    LaneReader levelReader(a.levelContour);
    for (std::int64_t i = 0; i < frames; ++i)
    {
        // BD3 a: 1 except below the dynamics; XB1 a (S296): over time with a running expression
        const double level = a.levelContour.points.empty() ? a.level : levelReader.at(i);
        double w = sum[static_cast<std::size_t>(i)] / s.outputReference * level;
        const std::int64_t rest = frames - 1 - i;
        if (rest < fade) w *= static_cast<double>(rest) / static_cast<double>(fade);
        mono[static_cast<std::size_t>(i)] = static_cast<float>(w);
    }
}

}  // namespace lumi::core_models::reed
