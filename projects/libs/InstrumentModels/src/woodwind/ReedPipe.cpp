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
};

std::vector<Move> movesOf(const ReedPipePerformance& p, const ReedPipeStroke& a, std::size_t count)
{
    std::vector<Move> moves(count);
    const double keyHz = 440.0 * std::exp2((a.note - 69) / 12.0);
    std::optional<Drift> drift;
    if (a.seed != 0 && (p.pitchSpreadCent.any() || p.strengthSpread.any())) drift.emplace(a.seed, p.spreadCornerHz.at(std::clamp(a.strength.at(0), 0.0, 1.0)));
    for (std::size_t g = 0; g < count; ++g)
    {
        const double t = static_cast<double>(g) * 1e-3;
        const auto frame = static_cast<Frames>(std::llround(t * a.rate));
        double strength = std::clamp(a.strength.at(frame), 0.0, 1.0);
        if (a.soft && strength > p.softStrength)
        {
            const double x = p.softS > 0.0 ? std::clamp((t - kSoftWaitS) / p.softS, 0.0, 1.0) : 1.0;
            strength = p.softStrength + (strength - p.softStrength) * (0.5 - 0.5 * std::cos(kPi * x));
        }
        Move& m = moves[g];
        double cent = 0.0;
        if (a.seed != 0) m.noise = p.jetNoise.at(strength);
        if (drift)
        {
            if (g > 0) drift->step(p.spreadCornerHz.at(strength));
            cent = p.pitchSpreadCent.at(strength) * drift->pitch();
            strength += p.strengthSpread.at(strength) * drift->strength();  // beyond pp and ff the geometric way goes on
        }
        m.embouchure = embouchureAt(p, a.note, strength, a.lip.at(frame));
        m.level = a.level.at(frame);
        cent += a.pitchCent.at(frame) + a.vibratoCent.at(frame) * std::sin(2.0 * kPi * a.vibratoHz * t + a.vibratoPhase) + correctionAt(p, a.note, strength);
        m.speed = std::clamp(a.hz / keyHz * std::exp2(cent / 1200.0), 0.25, 4.0);
    }
    return moves;
}

}  // namespace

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

void computeReedPipe(const ReedPipePerformance& p, const PipeSet& pipes, const ReedPipeStroke& a, Frames frames, std::vector<float>& tone, ReedPipeInner* inner)
{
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
    std::vector<double> forward(steps), pressure, opening;
    if (inner != nullptr) pressure.resize(lead + steps), opening.resize(lead + steps);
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
            const double lift = i < kHold ? 0.0 : static_cast<double>(i - kHold) / (p.tongueS * kPipeRate);
            if (jet && i % 2 == 0)
            {
                jet->setVelocity(run.jetVelocity());
                jump0 = jump1;
                jump1 = (noise0 + x * (noise1 - noise0)) * 0.5 * density * jet->smoothed() * jet->smoothed() * jet->step(*random);
            }
            forward[i] = run.step(mouth, lift < 1.0 ? held * (1.0 - lift) : 0.0, i % 2 == 0 ? 0.5 * (jump0 + jump1) : jump1);
            if (inner != nullptr) pressure[lead + i] = run.mouthpiecePressure(), opening[lead + i] = run.opening();
        }
        now = next;
        t0 = t1;
        noise0 = noise1;
    }

    std::vector<double> outside = soundOutside(*filter, forward);
    outside.insert(outside.begin(), lead, 0.0);
    if (inner != nullptr) inner->mouthpiecePa.resize(tone.size()), inner->openingM.resize(tone.size());
    for (std::size_t i = 0; i < tone.size(); ++i)
    {
        const double t = 1000.0 * static_cast<double>(i) / a.rate;
        const auto g = static_cast<std::size_t>(t);
        const double x = t - static_cast<double>(g);
        const Move &from = moves[g], &to = moves[g + 1];
        const double place = static_cast<double>(lead) + clock[g] + kGrid * x * (from.speed + 0.5 * x * (to.speed - from.speed));
        tone[i] = static_cast<float>((from.level + x * (to.level - from.level)) * reader->read(outside, place) / p.outputReference);
        if (inner != nullptr) inner->mouthpiecePa[i] = reader->read(pressure, place), inner->openingM[i] = reader->read(opening, place);
    }
}

}  // namespace lumi::core_models::woodwind
