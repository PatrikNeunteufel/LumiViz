/**
 * @file ReedPipeTuning.cpp
 * @brief Measuring and tuning of the core `reedPipe` (derivation in the header of `ReedPipeTuning.hpp`)
 */
#include "InstrumentMeasure/ReedPipeTuning.hpp"

#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentMeasure/Cancellation.hpp"
#include "InstrumentModels/common/Fluctuation.hpp"
#include "InstrumentModels/woodwind/ReedPipeCore.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <string>
#include <utility>

namespace lumi::measure
{

namespace wood = core_models::woodwind;
using core_models::Curve;
using core_models::Frames;
using wood::PipeSet;
using wood::ReedPipeGoal;
using wood::ReedPipePerformance;

namespace
{

constexpr int kRate = kPipeToneRate;

double keyHz(int key) { return 440.0 * std::exp2((key - 69) / 12.0); }

wood::ReedPipeStroke strokeOf(int key, const PipePlay& play)
{
    wood::ReedPipeStroke a;
    a.rate = kRate, a.note = key, a.hz = keyHz(key), a.holdS = play.seconds, a.soft = play.soft, a.seed = play.seed;
    a.strength.value = play.strength, a.lip.value = play.lip;
    return a;
}

}  // namespace

PipeTone measurePipeTone(const ReedPipePerformance& p, const PipeSet& pipes, int key, const PipePlay& play)
{
    checkCancel();
    std::vector<float> tone;
    wood::ReedPipeInner inner;
    wood::computeReedPipe(p, pipes, strokeOf(key, play), static_cast<Frames>(std::llround(play.seconds * kRate)), tone, &inner);
    double hz = 0.0;
    PipeTone o = pipeToneAtEnd(tone, inner.mouthpiecePa, keyHz(key), hz);
    if (hz > 0.0) o.onsetMs = pipeOnsetMs(tone, hz);
    return o;
}

PipeSlur measurePipeSlur(const ReedPipePerformance& p, const PipeSet& pipes, int key, int next, const PipePlay& play, bool tongued)
{
    checkCancel();
    wood::ReedPipeStroke a = strokeOf(key, play);
    a.holdS = 2.0 * play.seconds;
    wood::ReedPipeStroke::Link l;
    l.startS = play.seconds, l.note = next, l.hz = keyHz(next), l.tongued = tongued, l.strength.value = play.strength;
    a.chain.push_back(l);
    std::vector<float> tone;
    wood::ReedPipeInner inner;
    wood::computeReedPipe(p, pipes, a, static_cast<Frames>(std::llround(a.holdS * kRate)), tone, &inner);
    return pipeSlurOf(tone, inner.mouthpiecePa, a.hz, l.hz, play.seconds);
}

namespace
{

/// Closing pressure, opening, resonance and damping at ff; blowing pressure at pp and ff; opening and damping at pp relative to ff.
constexpr std::size_t kWay = 8;
using Way = std::array<double, kWay>;
constexpr double kDamping[2] = {0.1, 1.3}, kMoreDamping = 4.0;

struct Bounds
{
    Way from{}, to{};
    [[nodiscard]] double width(std::size_t q) const { return std::log(to[q] / from[q]); }
};

Bounds boundsAt(const ReedPipeGoal& g, int key)
{
    ReedPipeGoal::Pressure at;
    if (!g.pressure.empty())
    {
        const auto& all = g.pressure;
        std::size_t k = 1;
        while (k + 1 < all.size() && all[k].key < key) ++k;
        const auto &a = all[std::min(k, all.size()) - 1], &b = all[std::min(k, all.size() - 1)];
        const double x = b.key > a.key ? std::clamp(static_cast<double>(key - a.key) / (b.key - a.key), 0.0, 1.0) : 0.0;
        const auto mix = [x](double u, double v) { return u + x * (v - u); };
        at = {key, mix(a.ppFrom, b.ppFrom), mix(a.ppTo, b.ppTo), mix(a.ffFrom, b.ffFrom), mix(a.ffTo, b.ffTo)};
    }
    return {{g.closingPa.from, g.openingM.from, g.resonanceHz.from, kDamping[0], at.ppFrom, at.ffFrom, g.leastOpening, 1.0},
            {g.closingPa.to, g.openingM.to, g.resonanceHz.to, kDamping[1], at.ppTo, at.ffTo, 1.0, kMoreDamping}};
}

/// The way as the ends at pp and ff that the performance carries, as the curves of one key.
struct Ends
{
    double pressure[2], closing[2], opening[2], resonance, damping[2];
};
Ends endsOf(const Way& x) { return {{x[4], x[5]}, {x[0] * x[6], x[0]}, {x[1] * x[6], x[1]}, x[2], {x[3] * x[7], x[3]}}; }

void write(ReedPipePerformance& p, int key, const Ends& e)
{
    const auto add = [key](Curve& c, double value) { c.points.push_back({key, value}); };
    add(p.pressurePp, e.pressure[0]), add(p.pressureFf, e.pressure[1]);
    add(p.closingPp, e.closing[0]), add(p.closingFf, e.closing[1]);
    add(p.openingPp, e.opening[0]), add(p.openingFf, e.opening[1]);
    add(p.resonance, e.resonance);
    add(p.dampingPp, e.damping[0]), add(p.dampingFf, e.damping[1]);
}

std::array<Curve*, 9> wayCurves(ReedPipePerformance& p)
{
    return {&p.pressurePp, &p.pressureFf, &p.closingPp, &p.closingFf, &p.openingPp, &p.openingFf, &p.resonance, &p.dampingPp, &p.dampingFf};
}

/// The performance with this way at every key and without a correction: one key is played with it.
ReedPipePerformance withWay(const ReedPipePerformance& still, int key, const Way& x)
{
    ReedPipePerformance p = still;
    write(p, key, endsOf(x));
    return p;
}

/// `p` without what the search sets.
ReedPipePerformance bare(const ReedPipePerformance& p)
{
    ReedPipePerformance s = p;
    for (Curve* c : wayCurves(s)) c->points.clear();
    for (Curve* c : {&s.correctionPp, &s.correctionMf, &s.correctionFf}) c->points = {{60, 0.0}};
    s.outputReference = 1.0;
    return s;
}

const ReedPipeGoal::Timbre* timbreAt(const ReedPipeGoal& g, int resonance, double strength)
{
    for (const auto& t : g.timbre)
        if (t.resonance == resonance && std::abs(t.strength - strength) < 0.01) return &t;
    return nullptr;
}

/// What the search weighs more or less from one generation to the next.
struct Weights
{
    /// every partial and the centroid per register and strength (pp, mf, ff)
    std::array<std::array<std::array<double, 11>, 3>, 3> timbre;
    std::array<double, 5> loudness;  ///< per strength
    Weights()
    {
        for (auto& r : timbre)
            for (auto& s : r) s.fill(1.0);
        loudness.fill(1.0);
    }
    static void follow(double& weight, bool missed) { weight = std::clamp(weight * (missed ? 1.4 : 0.9), 1.0, 8.0); }
};

double toleranceDb(const ReedPipeGoal& g, std::size_t partial) { return (partial < 4 ? 3.0 : 5.0) * g.timbreTolerance; }

struct Judged
{
    double cost = 1e9;
    bool misses = false;                      ///< a tone without its register or too far out of tune, the line `lip` aside
    std::array<PipeTone, 5> tones{};  ///< at the strengths 0, 0.25 … 1
};

constexpr double kMissed = 400.0, kOutOfTune = 150.0, kMissedPlaying = 40.0;  // above everything the weights can make of the timbre of a tone

double softMinimum(double x, double most) { return std::min(x, most); }

double betweenCost(const PipeTone& t)
{
    // −40 dB is calm: the recordings have −40 to −50 dB of breath noise per octave there
    return softMinimum(std::pow(std::max(0.0, t.betweenDb + 42.0) / 2.0, 2.0), 150.0);
}

/// Stops above `limit` (the cost is then only known to be larger).
Judged judge(const ReedPipePerformance& still, const PipeSet& pipes, const wood::Fingering& f, const Way& x, const Weights& weights, double level, bool strict,
             double limit, std::uint32_t seeds = 3, double mostCent = 1e9)
{
    const ReedPipeGoal& g = still.goal;
    ReedPipePerformance p = withWay(still, f.key, x);
    if (strict)
    {
        // with the correction of the pitch that the way will get: it moves the reed against the tube
        Curve* const corrections[] = {&p.correctionPp, &p.correctionMf, &p.correctionFf};
        double cent[3] = {};
        for (std::size_t s = 0; s < 3; ++s)
            if (const PipeTone t = measurePipeTone(p, pipes, f.key, {0.5 * static_cast<double>(s), 0.0, false, 0, 1.0}); t.inRegister) cent[s] = t.cent;
        for (std::size_t s = 0; s < 3; ++s) corrections[s]->points = {{f.key, -cent[s]}};
    }
    const double line = level + g.tiltDbPerOctave * (f.key - 60) / 12.0, seconds = strict ? 1.0 : 0.6;
    Judged o;
    o.cost = 0.0;
    for (const std::size_t s : {4U, 0U, 2U, 1U, 3U})
    {
        const double strength = 0.25 * static_cast<double>(s);
        PipeTone& t = o.tones[s];
        t = measurePipeTone(p, pipes, f.key, {strength, 0.0, false, 0, seconds});
        if (!t.inRegister)
        {
            o.cost += kMissed;
            o.misses = true;
            if (o.cost > limit) return o;
            continue;
        }
        o.cost += weights.loudness[s] * softMinimum(std::pow((t.loudnessDb - line + g.dynamicsDb * (1.0 - strength)) / 2.5, 2.0), 40.0);
        o.cost += std::pow(t.cent / 60.0, 2.0) + betweenCost(t);
        if (std::abs(t.cent) > mostCent) o.misses = true, o.cost += kOutOfTune;
        if (s >= 2 && (t.onsetMs < 0.0 || t.onsetMs > 90.0)) o.cost += t.onsetMs < 0.0 ? 25.0 : softMinimum((t.onsetMs - 90.0) / 4.0, 25.0);
        const auto* goal = s % 2 == 0 ? timbreAt(g, f.resonance, strength) : nullptr;
        if (goal != nullptr)
        {
            const auto& weight = weights.timbre[static_cast<std::size_t>(std::clamp(f.resonance, 1, 3) - 1)][s / 2];
            double colour = 0.0;
            for (std::size_t h = 0; h < 10; ++h)
            {
                // a partial far below the tone counts less than its tolerance says
                const double tolerance = toleranceDb(g, h) * (goal->partialDb[h] < -35.0 ? 1.5 : 1.0);
                colour += 0.1 * weight[h] * softMinimum(std::pow((t.partialDb[h] - goal->partialDb[h]) / tolerance, 2.0), 9.0);
            }
            colour += weight[10] / 3.0 * softMinimum(std::pow(std::log(t.centroid / goal->centroid) / (0.2 * g.timbreTolerance), 2.0), 9.0);
            o.cost += 2.0 * colour;
        }
        if (o.cost > limit) return o;
    }
    // the correction runs linearly between pp, mf and ff
    for (const std::size_t s : {1U, 3U})
        if (o.tones[s - 1].inRegister && o.tones[s].inRegister && o.tones[s + 1].inRegister)
            o.cost += softMinimum(std::pow((o.tones[s].cent - 0.5 * (o.tones[s - 1].cent + o.tones[s + 1].cent)) / 6.0, 2.0), 10.0);
    if (!strict) return o;
    const auto also = [&](const PipePlay& play, double price) {
        const PipeTone t = measurePipeTone(p, pipes, f.key, play);
        o.cost += t.inRegister ? 0.25 * (play.seed == 0 ? betweenCost(t) : 0.0) : price;
        o.misses = o.misses || (!t.inRegister && price == kMissed);
        if (t.inRegister && play.seed == 0 && price == kMissed && std::abs(t.cent) > mostCent) o.misses = true, o.cost += kOutOfTune;
        return o.cost <= limit;
    };
    for (const double s : {0.125, 0.375, 0.625, 0.875})
        if (!also({s, 0.0, false, 0, 1.0}, kMissed)) return o;
    for (const double s : {0.5, 0.75, 1.0})
        if (!also({s, 0.0, true, 0, 1.0}, kMissed)) return o;
    for (const double s : {0.0, 0.5, 1.0})
        for (const double lip : {-1.0, 1.0})
            if (!also({s, lip, false, 0, 1.0}, kMissedPlaying)) return o;
    // half as much randomness again: a reserve for the seeds that are not tried
    for (wood::PerStrength* spread : {&p.pitchSpreadCent, &p.strengthSpread, &p.jetNoise}) spread->pp *= 1.5, spread->mf *= 1.5, spread->ff *= 1.5;
    for (const double s : {0.0, 0.5, 1.0})
        for (std::uint32_t seed = 1; seed <= seeds; ++seed)
            if (!also({s, 0.0, false, seed * 7919 + static_cast<std::uint32_t>(f.key), 1.0}, kMissed)) return o;
    return o;
}

/// The way that the curves of `p` have at a key, clamped to the range; false without curves.
bool wayFrom(const ReedPipePerformance& p, int key, const Bounds& b, Way& x)
{
    ReedPipePerformance q = p;
    for (const Curve* c : wayCurves(q))
        if (c->points.empty()) return false;
    const wood::Embouchure pp = wood::embouchureAt(p, key, 0.0), ff = wood::embouchureAt(p, key, 1.0);
    x = {ff.lip.closingPressurePa, ff.lip.openingM, ff.lip.resonanceHz, ff.lip.damping, pp.pressurePa, ff.pressurePa, pp.lip.openingM / ff.lip.openingM,
         pp.lip.damping / ff.lip.damping};
    for (std::size_t q2 = 0; q2 < kWay; ++q2) x[q2] = std::clamp(x[q2], b.from[q2], b.to[q2]);
    return true;
}

double medianOf(std::vector<double> x)
{
    const auto middle = x.begin() + static_cast<std::ptrdiff_t>(x.size() / 2);
    std::nth_element(x.begin(), middle, x.end());
    return *middle;
}

}  // namespace

ReedPipePerformance searchReedPipe(const ReedPipePerformance& p, const PipeSet& pipes, const ReedPipeSearch& search)
{
    const std::vector<wood::Fingering>& keys = pipes.instrument().fingerings;
    const ReedPipePerformance still = bare(p);
    const std::size_t count = keys.size();
    if (count == 0) return p;
    std::vector<int> all;
    for (const wood::Fingering& f : keys) all.push_back(f.key);
    pipes.prepare(all);

    std::vector<Bounds> bounds;
    for (const wood::Fingering& f : keys) bounds.push_back(boundsAt(p.goal, f.key));
    core_models::RandomSequence random(search.seed);
    std::vector<Way> best(count);
    std::vector<Judged> of(count);
    std::vector<char> kept(count, 0);  // plays as `p` has it
    for (std::size_t i = 0; i < count; ++i)
        kept[i] = !search.only.empty() && std::find(search.only.begin(), search.only.end(), keys[i].key) == search.only.end() && wayFrom(p, keys[i].key, bounds[i], best[i]);
    Weights weights;
    double level = 0.0;  // of the instrument at key 60 and ff; not known before the first generation
    const auto neighbours = [&](std::size_t i, auto&& visit) {
        for (const std::ptrdiff_t d : {-2, -1, 1, 2})
        {
            const std::ptrdiff_t j = static_cast<std::ptrdiff_t>(i) + d;
            if (j >= 0 && j < static_cast<std::ptrdiff_t>(count) && keys[static_cast<std::size_t>(j)].resonance == keys[i].resonance)
                visit(static_cast<std::size_t>(j));
        }
    };

    // how far a way jumps against the neighbouring keys
    const auto rough = [&](std::size_t i, const Way& x) {
        double sum = 0.0;
        for (std::size_t q = 0; q < kWay; ++q)
        {
            double mean = 0.0;
            int n = 0;
            neighbours(i, [&](std::size_t j) { mean += std::log(best[j][q]), ++n; });
            if (n > 0) sum += std::pow((std::log(x[q]) - mean / n) / bounds[i].width(q), 2.0);
        }
        return 25.0 * sum;
    };

    for (int gen = 0; gen < search.generations; ++gen)
    {
        const bool start = gen == 0, strict = gen + search.strict >= search.generations;
        const auto many = static_cast<std::size_t>(start ? search.first : search.perGeneration);
        std::vector<Way> ways(count * many);
        for (std::size_t i = 0; i < count; ++i)
            for (std::size_t k = 0; k < many; ++k)
            {
                Way& x = ways[i * many + k];
                const Bounds& b = bounds[i];
                if (kept[i])
                {
                    x = best[i];
                    continue;
                }
                if (start)
                {
                    if (k == 0 && wayFrom(p, keys[i].key, b, x)) continue;
                    for (std::size_t q = 0; q < kWay; ++q) x[q] = b.from[q] * std::pow(b.to[q] / b.from[q], random.uniform());
                    continue;
                }
                std::size_t from = i;
                if (k > 0)
                {
                    std::vector<std::size_t> near{i, i};
                    neighbours(i, [&](std::size_t j) { near.push_back(j); });
                    from = near[std::min(near.size() - 1, static_cast<std::size_t>(random.uniform() * static_cast<double>(near.size())))];
                }
                // a key whose best way fails only when played strictly looks further away again
                const double width = k == 0 ? 0.0 : 0.25 * (strict && of[i].cost >= kMissedPlaying ? 1.0 : std::pow(0.9, gen));
                for (std::size_t q = 0; q < kWay; ++q)
                    x[q] = std::clamp(best[from][q] * std::exp(b.width(q) * width * (k == 0 ? 0.0 : random.normal())), b.from[q], b.to[q]);
            }
        std::vector<Judged> judged(ways.size());
        std::vector<double> total(ways.size());
        const auto play = [&](std::size_t j, double limit) {
            if (kept[j / many] && j % many != 0)
            {
                total[j] = 1e30;
                return;
            }
            const double unlike = start ? 0.0 : std::min(1.0, gen / 6.0) * rough(j / many, ways[j]);
            judged[j] = judge(still, pipes, keys[j / many], ways[j], weights, level, strict, limit - unlike);
            total[j] = judged[j].cost + unlike;
        };
        if (start)
            parallelCancellable(ways.size(), [&](std::size_t j) { play(j, 1e9); });
        else
        {
            // the last best one of every key first: whatever costs more than it need not be played to its end
            parallelCancellable(count, [&](std::size_t i) { play(i * many, 1e9); });
            parallelCancellable(count * (many - 1), [&](std::size_t n) {
                const std::size_t i = n / (many - 1);
                play(i * many + 1 + n % (many - 1), total[i * many]);
            });
        }
        if (start)
        {
            // the level of the instrument: what most ways that play at all reach at ff
            std::vector<double> at;
            for (std::size_t j = 0; j < ways.size(); ++j)
                if (judged[j].tones[4].inRegister) at.push_back(judged[j].tones[4].loudnessDb - p.goal.tiltDbPerOctave * (keys[j / many].key - 60) / 12.0);
            if (at.empty()) return p;
            level = medianOf(std::move(at));
            for (std::size_t j = 0; j < ways.size(); ++j)
                for (std::size_t s = 0; s < 5; ++s)
                    if (const PipeTone& t = judged[j].tones[s]; t.inRegister)
                    {
                        const double line = p.goal.tiltDbPerOctave * (keys[j / many].key - 60) / 12.0 - p.goal.dynamicsDb * (1.0 - 0.25 * static_cast<double>(s));
                        total[j] += softMinimum(std::pow((t.loudnessDb - level - line) / 2.5, 2.0), 40.0) - softMinimum(std::pow((t.loudnessDb - line) / 2.5, 2.0), 40.0);
                    }
        }
        std::vector<double> levels;
        for (std::size_t i = 0; i < count; ++i)
        {
            std::size_t k = i * many;
            for (std::size_t j = k; j < (i + 1) * many; ++j)
                if (total[j] < total[k]) k = j;
            best[i] = ways[k];
            of[i] = judged[k];
            for (std::size_t s = 0; s < 5; ++s)
                if (of[i].tones[s].inRegister)
                    levels.push_back(of[i].tones[s].loudnessDb - p.goal.tiltDbPerOctave * (keys[i].key - 60) / 12.0 + p.goal.dynamicsDb * (1.0 - 0.25 * static_cast<double>(s)));
        }
        if (!levels.empty()) level = medianOf(std::move(levels));
        // what the median of a register misses weighs more, and the loudness where its slope or the dynamics are off; in the strict generations the
        // weights of the timbre stay
        if (start) continue;
        std::vector<double> dynamics;
        for (const Judged& j : of)
            if (j.tones[0].inRegister && j.tones[4].inRegister) dynamics.push_back(j.tones[4].loudnessDb - j.tones[0].loudnessDb);
        const bool flat = !dynamics.empty() && std::abs(medianOf(std::move(dynamics)) - p.goal.dynamicsDb) > 0.1 * p.goal.dynamicsDb;
        for (std::size_t s = 0; s < 5; ++s)
        {
            double n = 0.0, x = 0.0, y = 0.0, xx = 0.0, xy = 0.0;
            for (std::size_t i = 0; i < count; ++i)
                if (const PipeTone& t = of[i].tones[s]; t.inRegister)
                {
                    const double octave = (keys[i].key - 60) / 12.0;
                    n += 1.0, x += octave, y += t.loudnessDb, xx += octave * octave, xy += octave * t.loudnessDb;
                }
            const double spread = n * xx - x * x;
            // the loudness follows to the end
            const bool tilted = spread > 0.0 && std::abs((n * xy - x * y) / spread - p.goal.tiltDbPerOctave) > (p.goal.tiltDbPerOctave > 2.0 ? 0.5 : 1.3);
            Weights::follow(weights.loudness[s], tilted || (flat && s != 2));
        }
        if (strict) continue;
        for (std::size_t r = 0; r < 3; ++r)
            for (std::size_t s = 0; s < 3; ++s)
            {
                const auto* goal = timbreAt(p.goal, static_cast<int>(r) + 1, 0.5 * static_cast<double>(s));
                if (goal == nullptr) continue;
                for (std::size_t h = 0; h < 11; ++h)
                {
                    std::vector<double> miss;
                    for (std::size_t i = 0; i < count; ++i)
                        if (const PipeTone& t = of[i].tones[2 * s]; keys[i].resonance == static_cast<int>(r) + 1 && t.inRegister)
                            miss.push_back(h < 10 ? (t.partialDb[h] - goal->partialDb[h]) / toleranceDb(p.goal, h)
                                                  : std::log(t.centroid / goal->centroid) / std::log(1.0 + 0.22 * p.goal.timbreTolerance));
                    if (miss.empty()) continue;
                    Weights::follow(weights.timbre[r][s][h], std::abs(medianOf(std::move(miss))) > 0.7);
                }
            }
    }

    // the keys whose way is not safe with more seeds, or out of tune between pp, mf and ff or in the soft attack, go on alone: far away until one is
    // found, then ever closer to it
    constexpr std::uint32_t kSeeds = 8;
    constexpr double kMostCent = 8.0;
    constexpr std::size_t kMany = 48;
    std::vector<double> cost(count);
    const auto check = [&](std::size_t i, const Way& x, double limit, Judged& j) {
        const double unlike = rough(i, x);
        j = judge(still, pipes, keys[i], x, weights, level, true, limit - unlike, kSeeds, kMostCent);
        return j.cost + unlike;
    };
    parallelCancellable(count, [&](std::size_t i) {
        if (!kept[i]) cost[i] = check(i, best[i], 1e9, of[i]);
    });
    std::vector<std::size_t> open;
    for (std::size_t i = 0; i < count; ++i)
        if (of[i].misses && !kept[i]) open.push_back(i);
    std::vector<double> width(count, 0.25);
    for (int round = 0; round < search.repair && !open.empty(); ++round)
    {
        std::vector<Way> ways(open.size() * kMany);
        for (std::size_t n = 0; n < ways.size(); ++n)
        {
            const std::size_t i = open[n / kMany];
            const Bounds& b = bounds[i];
            std::vector<std::size_t> near{i, i};
            neighbours(i, [&](std::size_t j) { near.push_back(j); });
            const std::size_t from = near[std::min(near.size() - 1, static_cast<std::size_t>(random.uniform() * static_cast<double>(near.size())))];
            const bool anywhere = of[i].misses && n % 4 == 0;
            for (std::size_t q = 0; q < kWay; ++q)
                ways[n][q] = anywhere ? b.from[q] * std::pow(b.to[q] / b.from[q], random.uniform())
                                      : std::clamp(best[from][q] * std::exp(b.width(q) * width[i] * random.normal()), b.from[q], b.to[q]);
        }
        std::vector<Judged> judged(ways.size());
        std::vector<double> total(ways.size());
        parallelCancellable(ways.size(), [&](std::size_t n) {
            const std::size_t i = open[n / kMany];
            total[n] = check(i, ways[n], cost[i], judged[n]);
        });
        for (std::size_t o = 0; o < open.size(); ++o)
        {
            const std::size_t i = open[o];
            for (std::size_t n = o * kMany; n < (o + 1) * kMany; ++n)
                if (total[n] < cost[i]) cost[i] = total[n], best[i] = ways[n], of[i] = judged[n];
            if (!of[i].misses) width[i] *= 0.8;
        }
    }

    ReedPipePerformance tuned = p;
    for (Curve* c : wayCurves(tuned)) c->points.clear();
    for (std::size_t i = 0; i < count; ++i) write(tuned, keys[i].key, endsOf(best[i]));
    for (std::size_t i = 0; i < count; ++i)
        if (kept[i])  // to the last bit
        {
            ReedPipePerformance from = p;
            const auto old = wayCurves(from), now = wayCurves(tuned);
            for (std::size_t c = 0; c < now.size(); ++c) now[c]->points[i].value = valueAtNote(*old[c], keys[i].key, core_models::Scale::Linear);
        }
    return tuned;
}

double measureAirFlow(const ReedPipePerformance& p, const PipeSet& pipes, int key, const PipePlay& play, const wood::ReedPipeStroke::Colour& colour)
{
    wood::ReedPipeStroke a;
    a.rate = kRate, a.note = key, a.hz = keyHz(key), a.holdS = 1.0, a.strength.value = play.strength, a.lip.value = play.lip, a.seed = play.seed, a.colour = colour;
    std::vector<float> tone;
    wood::ReedPipeInner inner;
    wood::computeReedPipe(p, pipes, a, static_cast<Frames>(0.9 * kRate), tone, &inner);
    const auto from = inner.flowM3S.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(inner.flowM3S.size(), static_cast<std::size_t>(0.4 * kRate)));
    if (from == inner.flowM3S.end()) return 0.0;
    return 1000.0 * std::accumulate(from, inner.flowM3S.end(), 0.0) / static_cast<double>(inner.flowM3S.end() - from);
}

ReedPipePerformance settleReedPipe(const ReedPipePerformance& given, const PipeSet& pipes)
{
    ReedPipePerformance p = given;
    p.outputReference = 1.0;
    const std::vector<wood::Fingering>& keys = pipes.instrument().fingerings;
    const std::size_t count = keys.size();
    std::vector<int> all;
    for (const wood::Fingering& f : keys) all.push_back(f.key);
    pipes.prepare(all);

    // pitch: the correction moves the reed against the tube, so it is measured again with it
    Curve* const corrections[] = {&p.correctionPp, &p.correctionMf, &p.correctionFf};
    for (Curve* c : corrections)
    {
        c->points.clear();
        for (const int key : all) c->points.push_back({key, 0.0});
    }
    for (int round = 0; round < 3; ++round)
    {
        std::vector<double> cent(3 * count, 0.0);
        parallelCancellable(cent.size(), [&](std::size_t j) {
            const PipeTone t = measurePipeTone(p, pipes, all[j / 3], {0.5 * static_cast<double>(j % 3), 0.0, false, 0, 1.0});
            if (t.inRegister) cent[j] = t.cent;
        });
        for (std::size_t j = 0; j < cent.size(); ++j) corrections[j % 3]->points[j / 3].value -= cent[j];
    }

    Curve* const flows[] = {&p.airFlowPp, &p.airFlowMf, &p.airFlowFf};
    std::vector<double> flow(3 * count, 0.0);
    parallelCancellable(flow.size(), [&](std::size_t j) { flow[j] = measureAirFlow(p, pipes, all[j / 3], {0.5 * static_cast<double>(j % 3), 0.0, false, 0, 1.0}); });
    for (Curve* c : flows) c->points.clear();
    for (std::size_t j = 0; j < flow.size(); ++j) flows[j % 3]->points.push_back({all[j / 3], std::max(1e-4, flow[j])});

    std::vector<Dynamics> dynamics(count);
    constexpr double kHolds[] = {0.2, 0.6}, kStrengths[] = {0.0, 0.5, 1.0};
    constexpr std::size_t kTails = std::size(kHolds) * std::size(kStrengths);
    std::vector<double> tail(kTails * count, 0.0);
    parallelCancellable(count * (1 + kTails), [&](std::size_t j) {
        const std::size_t i = j / (1 + kTails), k = j % (1 + kTails);
        if (k == 0)
        {
            dynamics[i] = measureDynamics([&](double strength) { return measurePipeTone(p, pipes, all[i], {strength, 0.0, false, 0, 1.0}).loudnessDb; });
            return;
        }
        checkCancel();
        wood::ReedPipeStroke a;
        a.rate = kRate, a.note = all[i], a.hz = keyHz(all[i]), a.holdS = kHolds[(k - 1) / std::size(kStrengths)], a.strength.value = kStrengths[(k - 1) % std::size(kStrengths)];
        std::vector<float> tone;
        const auto held = static_cast<std::size_t>(a.holdS * kRate);
        wood::computeReedPipe(p, pipes, a, static_cast<Frames>(held) + 2 * kRate, tone);
        tail[i * kTails + k - 1] = pipeReleaseS(tone, held);
    });
    p.strengthPerLevel.assign(static_cast<std::size_t>(core_models::dynamics::kLevels), Curve{});
    p.dynamicsDb.points.clear();
    p.tail.points.clear();
    for (std::size_t i = 0; i < count; ++i)
    {
        for (std::size_t k = 0; k < p.strengthPerLevel.size(); ++k) p.strengthPerLevel[k].points.push_back({all[i], dynamics[i].strengthPerLevel[k]});
        p.dynamicsDb.points.push_back({all[i], std::max(0.0, dynamics[i].dynamicsDb)});
        const auto from = tail.begin() + static_cast<std::ptrdiff_t>(i * kTails);
        p.tail.points.push_back({all[i], std::max(0.02, *std::max_element(from, from + static_cast<std::ptrdiff_t>(kTails)))});
    }
    p.outputReference = given.outputReference;
    return p;
}

Tuner reedPipeTuner()
{
    Tuner t;
    t.core = std::string(wood::kCoreName);
    t.tune = [](const core_models::Factory&, const core_models::Values& values, const std::vector<std::string>& names) {
        TunedValues out;
        ReedPipePerformance p = wood::performanceFrom(values);
        const PipeSet pipes(p.instrument, core_models::airAt(p.airC));
        const auto asked = [&](std::string_view name) { return std::find(names.begin(), names.end(), name) != names.end(); };
        constexpr std::string_view kSearched[] = {"blowingPressurePp", "blowingPressureFf", "closingPressurePp", "closingPressureFf", "reedOpeningPp",
                                                  "reedOpeningFf",     "reedResonance",     "reedDampingPp",     "reedDampingFf"};
        if (std::any_of(std::begin(kSearched), std::end(kSearched), asked)) p = searchReedPipe(p, pipes);
        p = settleReedPipe(p, pipes);
        const core_models::Values tuned = wood::valuesFrom(p);
        for (const core_models::ParameterSpec& a : wood::coreType().table.values)
        {
            if (!a.tuned || !asked(a.name)) continue;
            core_models::Value v = *tuned.find(a.name);
            if (auto* c = std::get_if<Curve>(&v))
            {
                c->evidenceLevel = core_models::EvidenceLevel::Calculation;
                c->origin = a.origin;
                c->sources = {"lumiviz"};
            }
            out.emplace_back(a.name, std::move(v));
        }
        return out;
    };
    return t;
}

}  // namespace lumi::measure
