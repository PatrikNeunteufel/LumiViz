/**
 * @file ReedPipe.cpp
 * @brief Class 8: one note of a reed instrument (derivation in the header)
 */
#include "InstrumentModels/woodwind/ReedPipe.hpp"

#include "InstrumentModels/common/DotProduct.hpp"
#include "InstrumentModels/common/Fluctuation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <numbers>
#include <optional>
#include <utility>

namespace lumi::core_models::woodwind
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr std::size_t kGrid = kPipeRate / 1000;        // the player moves once per millisecond, linear in between
constexpr std::size_t kHold = 20 * kGrid;              // the tongue on the reed before the note
constexpr double kDriftSmoothHz = 10.0;                // see `Drift`
constexpr double kSoftWaitS = 0.010;                   // a soft note grows from here on

double geometric(double a, double b, double x) { return a * std::pow(b / a, x); }

/// Reads a signal of the calculation at places between its samples, band-limited for the rate of the output: windowed sinc (Kaiser, 100 dB),
/// passband up to 20 kHz as in the `Resampler`. `semitones`: the note runs up to this much faster than the calculation.
class Reader
{
public:
    [[nodiscard]] static std::shared_ptr<const Reader> at(int rate, int semitones)
    {
        static std::mutex guard;
        static std::map<std::pair<int, int>, std::shared_ptr<const Reader>> known;
        const std::lock_guard<std::mutex> lock(guard);
        std::shared_ptr<const Reader>& r = known[{rate, semitones}];
        if (r == nullptr) r = std::shared_ptr<const Reader>(new Reader(rate, semitones));
        return r;
    }
    /// Values on either side of a place.
    [[nodiscard]] std::size_t half() const { return m_half; }
    /// `x` needs `half()` values on either side of `place`.
    [[nodiscard]] double read(const std::vector<double>& x, double place) const
    {
        const double whole = std::floor(place), phase = (place - whole) * kPhases;
        const auto p = static_cast<std::size_t>(phase);
        const double part = phase - static_cast<double>(p);
        const double *h = m_h.data() + p * 2 * m_half, *from = x.data() + (static_cast<std::size_t>(whole) + 1 - m_half);
        const double a = dotProduct(h, from, 2 * m_half), b = dotProduct(h + 2 * m_half, from, 2 * m_half);
        return a + part * (b - a);
    }

private:
    static constexpr std::size_t kPhases = 512;
    static constexpr double kAttenuationDb = 100.0;

    Reader(int rate, int semitones)
    {
        const double slower = std::exp2(-semitones / 12.0), top = 0.5 * std::min(rate, kPipeRate) * slower;
        const double pass = std::min(20000.0 * slower, 0.907 * top), centre = (pass + top) / kPipeRate;
        const double width = 0.5 * (kAttenuationDb - 7.95) / (2.285 * 2.0 * kPi * (top - pass) / kPipeRate), beta = 0.1102 * (kAttenuationDb - 8.7);
        m_half = static_cast<std::size_t>(std::ceil(width));
        m_h.resize((kPhases + 1) * 2 * m_half);
        for (std::size_t p = 0; p <= kPhases; ++p)
        {
            double* h = m_h.data() + p * 2 * m_half;
            double sum = 0.0;
            for (std::size_t j = 0; j < 2 * m_half; ++j)
            {
                const double x = static_cast<double>(p) / kPhases + static_cast<double>(m_half) - 1.0 - static_cast<double>(j), u = x / width;
                if (std::abs(u) >= 1.0) continue;
                const double arg = kPi * centre * x;
                sum += h[j] = (std::abs(arg) < 1e-12 ? 1.0 : std::sin(arg) / arg) * bessel(beta * std::sqrt(1.0 - u * u));
            }
            for (std::size_t j = 0; j < 2 * m_half; ++j) h[j] /= sum;
        }
    }
    [[nodiscard]] static double bessel(double x)
    {
        double s = 1.0, g = 1.0;
        for (int k = 1; g > 1e-18 * s; ++k) s += g *= (x / (2.0 * k)) * (x / (2.0 * k));
        return s;
    }

    std::size_t m_half = 0;
    std::vector<double> m_h;  // per phase 2·half values
};

/// The slow fluctuation of the player, one step per point of the grid: the processes of `Fluctuation` behind a low-pass of first order, variance 1.
class Drift
{
public:
    Drift(std::uint32_t seed, double cornerHz) : m_random(seed), m_raw(m_random)
    {
        const double c = share(cornerHz), rest = std::sqrt(c - c * c);
        m_y1 = c * m_raw.first() + rest * m_random.normal();
        m_y2 = c * m_raw.second() + rest * m_random.normal();
        m_scale = 1.0 / std::sqrt(c);
    }
    void step(double cornerHz)
    {
        static const double part = 1.0 - std::exp(-2.0 * kPi * kDriftSmoothHz * 1e-3);
        for (int i = 0; i < kFluctuationInterval; ++i) m_raw.step(m_random, 1e-3 / kFluctuationInterval, cornerHz);  // one exact step of the processes
        m_y1 += part * (m_raw.first() - m_y1);
        m_y2 += part * (m_raw.second() - m_y2);
        m_scale = 1.0 / std::sqrt(share(cornerHz));
    }
    [[nodiscard]] double pitch() const { return m_scale * m_y1; }
    [[nodiscard]] double strength() const { return m_scale * m_y2; }

private:
    /// The variance that is left behind the low-pass, and the covariance with its input.
    static double share(double cornerHz) { return kDriftSmoothHz / (kDriftSmoothHz + cornerHz); }
    RandomSequence m_random;
    Fluctuation m_raw;
    double m_y1 = 0.0, m_y2 = 0.0, m_scale = 1.0;
};

/// What the player does at one point of the grid.
struct Move
{
    Embouchure embouchure;
    double level = 1.0;
    double noise = 0.0;  ///< ε of the turbulence
    double speed = 1.0;  ///< time of the calculation per time of the note
    double growl = 0.0;    ///< amplitude of the sung pressure
    double sungHz = 0.0;
};

/// 0 before a motion of `lengthS` that begins at `fromS`, 1 behind it, smooth in between.
double moved(double t, double fromS, double lengthS)
{
    if (t <= fromS) return 0.0;
    return t >= fromS + lengthS ? 1.0 : 0.5 - 0.5 * std::cos(kPi * (t - fromS) / lengthS);
}

/// The tongue touches the reed for a bound note `k` from here on.
double touchS(const ReedPipePerformance& p, const ReedPipeStroke& a, std::size_t k)
{
    const double before = k > 0 ? a.chain[k - 1].startS : 0.0;
    return a.chain[k].startS - std::min(p.softTongueS, 0.5 * (a.chain[k].startS - before));
}

/// Fingers and lip move from here on: at the start of a bound note, for a tongued one while the tongue is on the reed.
double changeS(const ReedPipePerformance& p, const ReedPipeStroke& a, std::size_t k)
{
    constexpr double kTouchS = 0.004;
    return a.chain[k].tongued ? std::min(a.chain[k].startS, touchS(p, a, k) + kTouchS) : a.chain[k].startS;
}

/// The time a motion at the start of link `k` may take: what it wants, but done well before the next note.
double motionS(const ReedPipePerformance& p, const ReedPipeStroke& a, std::size_t k, double wanted)
{
    if (a.chain[k].tongued) return std::max(1e-3, std::min(wanted, a.chain[k].startS - changeS(p, a, k)));
    const double end = k + 1 < a.chain.size() ? a.chain[k + 1].startS : a.holdS;
    return std::max(1e-3, std::min(wanted, 0.8 * (end - a.chain[k].startS)));
}

/// Fingers, lip and damping of the change to link `k`: a step of up to a whole tone is slow and needs no help, a leap is quick.
struct Change
{
    double fingerS, lipS, damping;
};
Change changeOf(const ReedPipePerformance& p, const ReedPipeStroke& a, std::size_t k)
{
    const int step = std::abs(a.chain[k].note - (k > 0 ? a.chain[k - 1].note : a.note));
    if (a.chain[k].tongued || step > 2) return {p.fingerS, p.lipMoveS, p.slurDamping};
    const double time = a.chain[k].gliding ? glideFingerS(p) : p.stepS;
    return {time, time, p.stepDamping};
}

/// The pitch a glide wants at `t`; `hz` without one.
double glidingHz(const ReedPipePerformance& p, const ReedPipeStroke& a, double t, double hz)
{
    for (const ReedPipeStroke::Glide& g : a.glides)
    {
        if (t < g.fromS || (t >= g.toS && !g.end)) continue;
        const double x = std::min(1.0, (t - g.fromS) / std::max(1e-3, g.toS - g.fromS)), way = g.end ? x * x : 0.5 - 0.5 * std::cos(kPi * x);
        return geometric(hz, geometric(g.fromHz, g.toHz, way), p.slideSmooth);
    }
    return hz;
}

std::vector<Move> movesOf(const ReedPipePerformance& p, const ReedPipeStroke& a, std::size_t count)
{
    std::vector<Move> moves(count);
    std::optional<Drift> drift;
    if (a.seed != 0 && (p.pitchSpreadCent.any() || p.strengthSpread.any())) drift.emplace(a.seed, p.spreadCornerHz.at(std::clamp(a.strength.at(0), 0.0, 1.0)));
    std::size_t links = 0;  // that have begun
    for (std::size_t g = 0; g < count; ++g)
    {
        const double t = static_cast<double>(g) * 1e-3;
        const auto frame = static_cast<Frames>(std::llround(t * a.rate));
        /// What note `n` of the chain wants (0 = the first).
        const auto strengthOf = [&](std::size_t n) {
            double strength = std::clamp((n == 0 ? a.strength : a.chain[n - 1].strength).at(frame), 0.0, 1.0);
            if (n == 0 && a.soft && !a.slap && strength > p.softStrength)
            {
                const double x = p.softS > 0.0 ? std::clamp((t - kSoftWaitS) / p.softS, 0.0, 1.0) : 1.0;
                strength = p.softStrength + (strength - p.softStrength) * (0.5 - 0.5 * std::cos(kPi * x));
            }
            return strength;
        };
        const auto moveOf = [&](std::size_t n, double strength) {
            const int note = n == 0 ? a.note : a.chain[n - 1].note;
            const double hz = glidingHz(p, a, t, n == 0 ? a.hz : a.chain[n - 1].hz);
            Move m;
            double cent = 0.0, rest = 1.0;
            const ReedPipeStroke::Colour& colour = n == 0 ? a.colour : a.chain[n - 1].colour;
            if (colour.subtone) strength *= p.subtoneStrength;
            if (colour.flutter)
            {
                // a soft note takes more air than its level asks for
                const double loud = std::max(strength, p.flutterDepth);
                rest = std::pow(10.0, (strength - loud) * valueAtNote(p.dynamicsDb, note, Scale::Linear) / 20.0);
                strength = loud - p.flutterDepth * (0.5 - 0.5 * std::cos(2.0 * kPi * p.flutterHz * t));
            }
            if (a.seed != 0) m.noise = p.jetNoise.at(strength);
            if (drift)
            {
                cent = p.pitchSpreadCent.at(strength) * drift->pitch();
                strength += p.strengthSpread.at(strength) * drift->strength();  // beyond pp and ff the geometric way goes on
            }
            m.embouchure = embouchureAt(p, n > 0 && a.chain[n - 1].lipNote >= 0 ? a.chain[n - 1].lipNote : note, strength, a.lip.at(frame));
            if (a.slap) m.embouchure.lip.damping *= std::pow(p.slapDamping, 1.0 - moved(t, 0.0, p.slurDampingS));
            if (colour.subtone) m.embouchure.lip.openingM *= p.subtoneOpening, m.embouchure.pressurePa *= p.subtonePressure, m.noise *= p.subtoneNoise;
            if (colour.growl) m.growl = p.growlDepth;
            m.sungHz = hz * std::exp2(p.growlInterval / 12.0);
            m.level = rest * (n == 0 ? a.level : a.chain[n - 1].level).at(frame);
            cent += a.pitchCent.at(frame) + a.vibratoCent.at(frame) * std::sin(2.0 * kPi * a.vibratoHz * t + a.vibratoPhase) + correctionAt(p, note, strength);
            m.speed = std::clamp(hz / (440.0 * std::exp2((note - 69) / 12.0)) * std::exp2(cent / 1200.0), 0.25, 4.0);
            return m;
        };
        while (links < a.chain.size() && t > changeS(p, a, links)) ++links;
        const double strength = strengthOf(links);
        if (drift && g > 0) drift->step(p.spreadCornerHz.at(strength));
        moves[g] = moveOf(links, strength);
        if (links == 0) continue;
        const Change change = changeOf(p, a, links - 1);
        const double began = changeS(p, a, links - 1), x = moved(t, began, motionS(p, a, links - 1, change.lipS));
        if (!a.chain[links - 1].tongued)
            moves[g].embouchure.lip.damping *= std::pow(change.damping, 1.0 - moved(t, began, motionS(p, a, links - 1, p.slurDampingS)));
        if (x >= 1.0) continue;
        const Move from = moveOf(links - 1, strengthOf(links - 1));
        Move& m = moves[g];
        m.embouchure.pressurePa = geometric(from.embouchure.pressurePa, m.embouchure.pressurePa, x);
        m.embouchure.lip.closingPressurePa = geometric(from.embouchure.lip.closingPressurePa, m.embouchure.lip.closingPressurePa, x);
        m.embouchure.lip.openingM = geometric(from.embouchure.lip.openingM, m.embouchure.lip.openingM, x);
        m.embouchure.lip.resonanceHz = geometric(from.embouchure.lip.resonanceHz, m.embouchure.lip.resonanceHz, x);
        m.embouchure.lip.damping = geometric(from.embouchure.lip.damping, m.embouchure.lip.damping, x);
        m.level = from.level + x * (m.level - from.level);
        m.noise = from.noise + x * (m.noise - from.noise);
        m.growl = from.growl + x * (m.growl - from.growl);
        m.sungHz = geometric(from.sungHz, m.sungHz, x);
        m.speed = geometric(from.speed, m.speed, x);
    }
    return moves;
}

/// What one tube sends out: its forward wave from sample `from` on, and its gain (empty = 1).
struct Sounding
{
    std::shared_ptr<const PipeFilter> filter;
    std::size_t from = 0;
    std::vector<double> forward, gain;
};

/// The reed is covered this much by the tongue of a bound note [0 … 1] at `t`; it leaves the reed when the note begins.
double coveredAt(const ReedPipePerformance& p, const ReedPipeStroke& a, double t)
{
    constexpr double kTouchS = 0.004;
    for (std::size_t k = 0; k < a.chain.size(); ++k)
    {
        if (!a.chain[k].tongued) continue;
        const double start = a.chain[k].startS, touch = touchS(p, a, k);
        if (t < touch) return 0.0;
        if (t < start + p.tongueS) return p.softTongueDepth * std::min(1.0, (t - touch) / kTouchS) * std::min(1.0, (start + p.tongueS - t) / p.tongueS);
    }
    return 0.0;
}

}  // namespace

double glideFingerS(const ReedPipePerformance& p) { return 0.6 * p.slideS; }

Embouchure embouchureAt(const ReedPipePerformance& p, int note, double strength, double lip)
{
    const auto between = [&](const Curve& soft, const Curve& loud) {
        return geometric(valueAtNote(soft, note, Scale::Logarithmic), valueAtNote(loud, note, Scale::Logarithmic), strength);
    };
    const double close = std::pow(p.lipReach, -std::clamp(lip, -1.0, 1.0));
    Embouchure e;
    e.pressurePa = between(p.pressurePp, p.pressureFf);
    e.lip.closingPressurePa = between(p.closingPp, p.closingFf);
    e.lip.openingM = close * between(p.openingPp, p.openingFf);
    e.lip.resonanceHz = valueAtNote(p.resonance, note, Scale::Logarithmic);
    e.lip.damping = between(p.dampingPp, p.dampingFf);
    return e;
}

double correctionAt(const ReedPipePerformance& p, int note, double strength)
{
    const double mf = valueAtNote(p.correctionMf, note, Scale::Linear);
    const double end = valueAtNote(strength < 0.5 ? p.correctionPp : p.correctionFf, note, Scale::Linear);
    return mf + (end - mf) * std::abs(2.0 * strength - 1.0);
}

double airFlowAt(const ReedPipePerformance& p, int note, double strength)
{
    if (p.airFlowPp.points.empty() || p.airFlowMf.points.empty() || p.airFlowFf.points.empty() || fingeringFor(p.instrument, note) == nullptr) return 0.0;
    const double s = 2.0 * std::clamp(strength, 0.0, 1.0), mf = valueAtNote(p.airFlowMf, note, Scale::Logarithmic);
    return s < 1.0 ? geometric(valueAtNote(p.airFlowPp, note, Scale::Logarithmic), mf, s) : geometric(mf, valueAtNote(p.airFlowFf, note, Scale::Logarithmic), s - 1.0);
}

void computeReedPipe(const ReedPipePerformance& p, const PipeSet& pipes, const ReedPipeStroke& stroke, Frames frames, std::vector<float>& tone, ReedPipeInner* inner)
{
    std::optional<ReedPipeStroke> shorter;  // the chain up to the first note without a fingering
    for (std::size_t k = 0; k < stroke.chain.size() && !shorter; ++k)
        if (pipes.at(stroke.chain[k].note) == nullptr)
        {
            shorter = stroke;
            shorter->holdS = std::min(stroke.holdS, stroke.chain[k].startS);
            shorter->chain.resize(k);
        }
    const ReedPipeStroke& a = shorter ? *shorter : stroke;
    tone.assign(static_cast<std::size_t>(std::max<Frames>(0, frames)), 0.0f);
    const std::shared_ptr<const PipeFilter> filter = pipes.at(a.note);
    const Curve* needed[] = {&p.pressurePp, &p.pressureFf, &p.closingPp, &p.closingFf, &p.openingPp, &p.openingFf, &p.resonance, &p.dampingPp, &p.dampingFf};
    const bool tuned = std::none_of(std::begin(needed), std::end(needed), [](const Curve* c) { return c->points.empty(); });
    if (filter == nullptr || !tuned || tone.empty() || a.rate <= 0) return;

    const std::vector<Move> moves = movesOf(p, a, static_cast<std::size_t>(1000.0 * static_cast<double>(tone.size()) / a.rate) + 3);
    // the time of the calculation at every point of the grid; in between the speed runs linearly
    std::vector<double> clock(moves.size(), static_cast<double>(kHold));
    double fastest = moves.front().speed;
    for (std::size_t g = 1; g < moves.size(); ++g)
    {
        clock[g] = clock[g - 1] + 0.5 * kGrid * (moves[g - 1].speed + moves[g].speed);
        fastest = std::max(fastest, moves[g].speed);
    }
    // up to a quarter tone faster folds nothing back below 23 kHz
    const std::shared_ptr<const Reader> reader = Reader::at(a.rate, std::max(0, static_cast<int>(std::ceil(12.0 * std::log2(fastest) - 0.5))));
    const std::size_t lead = std::max(kHold, reader->half()) - kHold;  // silence in front of the calculation, for the reader

    const std::size_t steps = static_cast<std::size_t>(clock.back()) + reader->half() + 2;
    const auto move = [&](double t) {  // t in milliseconds of the note
        const double x = std::clamp(t, 0.0, static_cast<double>(moves.size() - 1));
        const auto g = std::min(static_cast<std::size_t>(x), moves.size() - 2);
        const Embouchure &e = moves[g].embouchure, &f = moves[g + 1].embouchure;
        const double w = x - static_cast<double>(g);
        const auto mix = [w](double from, double to) { return from + w * (to - from); };
        return Embouchure{mix(e.pressurePa, f.pressurePa), {mix(e.lip.closingPressurePa, f.lip.closingPressurePa), mix(e.lip.openingM, f.lip.openingM),
                                                            mix(e.lip.resonanceHz, f.lip.resonanceHz), mix(e.lip.damping, f.lip.damping)}};
    };
    const auto same = [](const Lip& x, const Lip& y) {
        return x.closingPressurePa == y.closingPressurePa && x.openingM == y.openingM && x.resonanceHz == y.resonanceHz && x.damping == y.damping;
    };
    const ReedShape& shape = p.instrument.reed;
    Embouchure now = move(0.0);
    const double held = now.lip.openingM;
    ReedRun run(reedUnder(shape, now.lip), p.instrument.playedVolumeM3, airAt(p.airC), Pipe(filter, p.jetLoss));
    run.close();
    std::optional<RandomSequence> random;
    std::optional<JetNoise> jet;
    if (a.seed != 0 && p.jetNoise.any()) random.emplace(std::uint64_t{a.seed} | std::uint64_t{1} << 32), jet.emplace(kPipeRate / 2, p.jetNoiseQ, p.jetNoisePerU);
    const double density = airAt(p.airC).density;
    double jump0 = 0.0, jump1 = 0.0;  // drawn every other sample, in between their mean
    std::vector<Sounding> sounding{{filter, 0, {}, {}}};
    sounding.front().forward.reserve(steps);
    std::size_t link = 0;  // the next change of the fingering …
    const auto due = [&](std::size_t k) { return k < a.chain.size() ? changeS(p, a, k) : std::numeric_limits<double>::infinity(); };
    double changeAt = due(0);  // … and its time
    const bool tongued = std::any_of(a.chain.begin(), a.chain.end(), [](const ReedPipeStroke::Link& l) { return l.tongued; });
    std::vector<double> pressure, opening, flow;
    if (inner != nullptr) pressure.resize(lead + steps), opening.resize(lead + steps), flow.resize(lead + steps);
    std::size_t now0 = 0;  // the point of the grid before the start of the block
    /// The time of the note in milliseconds; before the note and after the grid at the speed of the calculation.
    const auto timeAt = [&](std::size_t i) {
        const double x = static_cast<double>(i);
        if (x <= clock.front()) return (x - clock.front()) / kGrid;
        while (now0 + 1 < clock.size() && clock[now0 + 1] <= x) ++now0;
        const double left = (x - clock[now0]) / kGrid;
        if (now0 + 1 == clock.size()) return static_cast<double>(now0) + left;
        const double v = moves[now0].speed, rise = moves[now0 + 1].speed - v;
        return static_cast<double>(now0) + 2.0 * left / (v + std::sqrt(v * v + 2.0 * rise * left));
    };
    double t0 = timeAt(0), noise0 = moves.front().noise;
    const bool growls = a.colour.growl || std::any_of(a.chain.begin(), a.chain.end(), [](const ReedPipeStroke::Link& l) { return l.colour.growl; });
    double sung = 0.0;  // phase of the voice
    // the suction breaks at once: until then nothing moves, afterwards the slit is open to the whole pressure
    if (a.slap) run.pull(p.slapDepth * held * std::pow(10.0, (std::clamp(a.strength.at(0), 0.0, 1.0) - 1.0) * valueAtNote(p.dynamicsDb, a.note, Scale::Linear) / 20.0));
    for (std::size_t from = 0; from < steps; from += kGrid)
    {
        const double t1 = timeAt(from + kGrid);
        const Embouchure next = move(t1);
        const double noise1 = moves[static_cast<std::size_t>(std::clamp(t1, 0.0, static_cast<double>(moves.size() - 1)))].noise;
        if (from > 0 && !same(now.lip, next.lip)) run.setReed(reedUnder(shape, now.lip));
        for (std::size_t k = 0; k < kGrid && from + k < steps; ++k)
        {
            const std::size_t i = from + k;
            const double x = static_cast<double>(k) / kGrid, t = 1e-3 * (t0 + x * (t1 - t0));
            double mouth = now.pressurePa + x * (next.pressurePa - now.pressurePa);
            mouth *= std::min(1.0, static_cast<double>(i) / (p.attackS * kPipeRate));
            if (t > a.holdS) mouth *= t < a.holdS + p.releaseS ? 0.5 + 0.5 * std::cos(kPi * (t - a.holdS) / p.releaseS) : 0.0;
            if (a.slap) mouth *= p.slapBlowing;
            if (growls)
            {
                const auto at = std::clamp(t0 + x * (t1 - t0), 0.0, static_cast<double>(moves.size() - 2));
                const auto g = static_cast<std::size_t>(at);
                const double w = at - static_cast<double>(g);
                const Move &m0 = moves[g], &m1 = moves[g + 1];
                sung = std::fmod(sung + 2.0 * kPi * m0.sungHz * 1e-3 * (t1 - t0) / kGrid, 2.0 * kPi);
                mouth *= 1.0 + (m0.growl + w * (m1.growl - m0.growl)) * std::sin(sung);
            }
            if (a.slap && i < kHold)
            {
                sounding.back().forward.push_back(0.0);
                if (inner != nullptr) pressure[lead + i] = 0.0, opening[lead + i] = run.opening();
                continue;
            }
            const double lift = i < kHold ? 0.0 : static_cast<double>(i - kHold) / (p.tongueS * kPipeRate);
            double tongue = lift < 1.0 ? held * (1.0 - lift) : 0.0;
            if (a.slap) tongue = 0.0;
            if (a.tongueEnds && t > a.holdS)
            {
                // the pressure falls behind the closed reed
                const double shut = std::min(1.0, (t - a.holdS) / p.staccatoTongueS);
                tongue = std::max(tongue, shut * now.lip.openingM);
            }
            if (tongued && lift >= 1.0 && !(a.tongueEnds && t > a.holdS)) tongue = coveredAt(p, a, t) * now.lip.openingM;
            if (t >= changeAt)
            {
                if (!run.changing())
                {
                    const std::shared_ptr<const PipeFilter> next = pipes.at(a.chain[link].note);
                    run.beginChange(Pipe(next, p.jetLoss));
                    sounding.back().gain.resize(sounding.back().forward.size(), 1.0);
                    sounding.push_back({next, i, {}, {}});
                }
                const double part = (t - changeAt) / motionS(p, a, link, changeOf(p, a, link).fingerS);
                if (part < 1.0) run.turn(part);
                else run.endChange(), changeAt = due(++link);
            }
            if (jet && i % 2 == 0)
            {
                jet->setVelocity(run.jetVelocity());
                jump0 = jump1;
                jump1 = (noise0 + x * (noise1 - noise0)) * 0.5 * density * jet->smoothed() * jet->smoothed() * jet->step(*random);
            }
            const double wave = run.step(mouth, tongue, i % 2 == 0 ? 0.5 * (jump0 + jump1) : jump1);
            if (run.changing())
            {
                Sounding &old = sounding[sounding.size() - 2], &fresh = sounding.back();
                old.forward.push_back(wave), old.gain.push_back(run.oldGain());
                fresh.forward.push_back(run.nextForward()), fresh.gain.push_back(run.nextGain());
            }
            else sounding.back().forward.push_back(wave);
            if (inner != nullptr) pressure[lead + i] = run.mouthpiecePressure(), opening[lead + i] = run.opening(), flow[lead + i] = run.slitFlow();
        }
        now = next;
        t0 = t1;
        noise0 = noise1;
    }

    std::vector<double> outside;
    if (sounding.size() == 1) outside = soundOutside(*filter, sounding.front().forward);
    else
    {
        outside.assign(steps, 0.0);
        for (const Sounding& s : sounding)
        {
            const std::vector<double> x = soundOutside(*s.filter, s.forward);
            for (std::size_t i = 0; i < x.size(); ++i) outside[s.from + i] += (i < s.gain.size() ? s.gain[i] : 1.0) * x[i];
        }
    }
    outside.insert(outside.begin(), lead, 0.0);
    if (inner != nullptr) inner->mouthpiecePa.resize(tone.size()), inner->openingM.resize(tone.size()), inner->flowM3S.resize(tone.size());
    for (std::size_t i = 0; i < tone.size(); ++i)
    {
        const double t = 1000.0 * static_cast<double>(i) / a.rate;
        const auto g = static_cast<std::size_t>(t);
        const double x = t - static_cast<double>(g);
        const Move &from = moves[g], &to = moves[g + 1];
        const double place = static_cast<double>(lead) + clock[g] + kGrid * x * (from.speed + 0.5 * x * (to.speed - from.speed));
        tone[i] = static_cast<float>((from.level + x * (to.level - from.level)) * reader->read(outside, place) / p.outputReference);
        if (inner != nullptr) inner->mouthpiecePa[i] = reader->read(pressure, place), inner->openingM[i] = reader->read(opening, place), inner->flowM3S[i] = reader->read(flow, place);
    }
}

}  // namespace lumi::core_models::woodwind
