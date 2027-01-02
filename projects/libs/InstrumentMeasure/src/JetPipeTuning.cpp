/**
 * @file JetPipeTuning.cpp
 * @brief Measuring and tuning of the core `jetPipe` (derivation in the header of `JetPipeTuning.hpp`)
 */
#include "InstrumentMeasure/JetPipeTuning.hpp"

#include "InstrumentMeasure/Cancellation.hpp"
#include "InstrumentMeasure/Dynamics.hpp"
#include "InstrumentModels/common/Fluctuation.hpp"
#include "InstrumentModels/woodwind/JetPipeCore.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <string>
#include <utility>

namespace lumi::measure
{

namespace wood = core_models::woodwind;
using core_models::Curve;
using core_models::Frames;
using wood::FlutePipes;
using wood::JetPipeGoal;
using wood::JetPipePerformance;

namespace
{

constexpr int kRate = kPipeToneRate;
constexpr double kPeriodic = 0.75;  // the breath of a shakuhachi makes two periods less alike

double keyHz(int key) { return 440.0 * std::exp2((key - 69) / 12.0); }

/// Until a key at `hz` has settled: the pressure comes up over many periods, and in the bass the tone grows slowly.
double settledS(const JetPipePerformance& p, double hz) { return std::clamp(100.0 / hz, 0.3, 2.0) + std::min(p.attackS, p.attackPeriods / hz) + 0.25; }

/// Pressure at pp and ff, opening at pp and ff, way (logarithms, the way against Fletcher's rule), aim at pp and ff, air in the mouth.
constexpr std::size_t kWay = 8;
using Way = std::array<double, kWay>;
enum : std::size_t { kPpp, kPff, kOpp, kOff, kLength, kAimPp, kAimFf, kMass };

/// Fletcher 1975 eq. 2 [m].
double fletcherWay(int key) { return (1.8 + 100.0 / std::sqrt(keyHz(key))) * 1e-3; }

struct Bounds
{
    Way from{}, to{};
    Way step{}, like{};  ///< size of a step; how far neighbouring keys may lie apart
    [[nodiscard]] Way within(Way x) const
    {
        for (std::size_t q = 0; q < kWay; ++q) x[q] = std::clamp(x[q], from[q], to[q]);
        x[kPff] = std::max(x[kPff], x[kPpp]);  // it never blows less or opens less towards ff
        x[kOff] = std::max(x[kOff], x[kOpp]);
        return x;
    }
};

Bounds boundsAt(const JetPipeGoal& g, int key)
{
    constexpr double kSofter = 0.7;  // than the softest of the four players
    JetPipeGoal::Pressure at;
    if (!g.pressure.empty())
    {
        const auto& all = g.pressure;
        std::size_t k = 1;
        while (k + 1 < all.size() && all[k].key < key) ++k;
        const auto &a = all[std::min(k, all.size()) - 1], &b = all[std::min(k, all.size() - 1)];
        const double x = b.key > a.key ? std::clamp(static_cast<double>(key - a.key) / (b.key - a.key), 0.0, 1.0) : 0.0;
        at = {key, a.leastPa * std::pow(b.leastPa / a.leastPa, x), a.greatestPa * std::pow(b.greatestPa / a.greatestPa, x)};
    }
    const double lo = std::log(kSofter * at.leastPa), hi = std::log(at.greatestPa), narrow = std::log(g.openingM.from), wide = std::log(g.openingM.to);
    const double mass = g.massFactor.to - g.massFactor.from;
    Bounds b;
    b.from = {lo, lo, narrow, narrow, std::log(g.wayFactor.from), g.aim.from, g.aim.from, g.massFactor.from};
    b.to = {hi, hi, wide, wide, std::log(g.wayFactor.to), g.aim.to, g.aim.to, g.massFactor.to};
    b.step = {0.15, 0.15, 0.15, 0.15, 0.06, 0.15, 0.15, 0.04 * mass};
    b.like = {0.25, 0.25, 0.3, 0.3, 0.1, 0.35, 0.35, 0.2 * mass};
    return b;
}

std::array<Curve*, kWay> wayCurves(JetPipePerformance& p) { return {&p.pressurePp, &p.pressureFf, &p.openingPp, &p.openingFf, &p.way, &p.aimPp, &p.aimFf, &p.mass}; }

/// The values of the curves of a way, in the order of `wayCurves`.
Way valuesOf(const Way& x, int key)
{
    return {std::exp(x[kPpp]), std::exp(x[kPff]), std::exp(x[kOpp]), std::exp(x[kOff]), std::exp(x[kLength]) * fletcherWay(key), x[kAimPp], x[kAimFf], x[kMass]};
}

void write(JetPipePerformance& p, int key, const Way& values)
{
    const auto curves = wayCurves(p);
    for (std::size_t q = 0; q < kWay; ++q) curves[q]->points.push_back({key, values[q]});
}

/// `p` without what the search sets.
JetPipePerformance bare(const JetPipePerformance& p)
{
    JetPipePerformance s = p;
    for (Curve* c : wayCurves(s)) c->points.clear();
    for (Curve* c : {&s.correctionPp, &s.correctionMf, &s.correctionFf}) c->points = {{60, 0.0}};
    s.outputReference = 1.0;
    return s;
}

const JetPipeGoal::Timbre* timbreAt(const JetPipeGoal& g, int resonance, double strength)
{
    for (const auto& t : g.timbre)
        if (t.resonance == std::min(resonance, 3) && std::abs(t.strength - strength) < 0.01) return &t;
    return nullptr;
}

constexpr double kMissed = 80.0, kMissedSeed = 30.0;
constexpr double kFarCent = 50.0;  // from the key, with randomness
constexpr double kSoftening[5] = {1.0, 0.65, 0.35, 0.15, 0.0};  ///< of the dynamics at the strengths 0, 0.25 … 1

/// What a tone without randomness lacks at the strength `s`/4.
double lackOf(const JetPipeGoal& g, const wood::Fingering& f, const PipeTone& t, std::size_t s)
{
    if (!t.inRegister) return kMissed;
    double c = std::pow(t.cent / 12.0, 2.0);
    c += std::pow((t.loudnessDb - g.loudnessDb - g.tiltDbPerOctave * (f.key - 72) / 12.0 + g.dynamicsDb * kSoftening[s]) / 2.0, 2.0);
    c += t.onsetMs < 0.0 ? 30.0 : std::pow(std::max(0.0, t.onsetMs - (s == 0 ? 220.0 : 110.0)) / 35.0, 2.0);
    if (const auto* goal = s % 2 == 0 ? timbreAt(g, f.resonance, 0.25 * static_cast<double>(s)) : nullptr; goal != nullptr)
    {
        constexpr double kShare[8] = {1.0, 1.0, 1.0, 1.0, 0.7, 0.7, 0.5, 0.5}, kFloorDb = -60.0;
        for (std::size_t h = 0; h < 8; ++h)
        {
            const double off = std::abs(std::max(t.partialDb[h], kFloorDb) - std::max(goal->partialDb[h], kFloorDb)) / ((h < 4 ? 3.0 : 5.0) * g.timbreTolerance);
            c += kShare[h] * std::pow(std::min(off, 4.0), 2.0);
        }
        const double tolerance = std::log(g.timbreTolerance > 1.0 ? 1.5 : 1.22);
        c += 2.0 * std::pow(std::min(std::abs(std::log(t.centroid / goal->centroid)) / tolerance, 4.0), 2.0);
    }
    return std::min(c, kMissed - 1.0);
}

struct Judged
{
    double cost = 1e9;
    int misses = 0;  ///< tones out of their register
};

/// Stops above `limit` (the cost is then only known to be larger). `seeds`: per strength, with randomness.
Judged judge(const JetPipePerformance& still, const FlutePipes& pipes, const wood::Fingering& f, const Way& x, std::uint32_t seeds, double limit, double seededS = 0.0)
{
    JetPipePerformance p = still;
    write(p, f.key, valuesOf(x, f.key));
    Judged o;
    o.cost = 0.0;
    for (const std::size_t s : {4U, 0U, 2U, 1U, 3U})
    {
        const PipeTone t = measureJetTone(p, pipes, f.key, {0.25 * static_cast<double>(s), 0.0, 0, 0.0});
        o.cost += lackOf(p.goal, f, t, s);
        o.misses += !t.inRegister;
        if (o.cost > limit) return o;
    }
    // half as much randomness again: a reserve for the seeds that are not tried
    for (wood::PerStrength* spread : {&p.pitchSpreadCent, &p.strengthSpread}) spread->pp *= 1.5, spread->mf *= 1.5, spread->ff *= 1.5;
    p.jetNoise *= 1.5;
    for (std::uint32_t seed = 1; seed <= seeds; ++seed)
        for (const double s : {0.0, 1.0, 0.5})
        {
            const PipeTone t = measureJetTone(p, pipes, f.key, {s, 0.0, seed * 7919 + static_cast<std::uint32_t>(f.key), seededS});
            if (t.inRegister && std::abs(t.cent) < kFarCent) continue;
            ++o.misses;
            if ((o.cost += kMissedSeed) > limit) return o;
        }
    return o;
}

/// The way that the curves of `p` have at a key; false without curves.
bool wayFrom(const JetPipePerformance& p, int key, const Bounds& b, Way& x)
{
    if (!wood::isTuned(p)) return false;
    JetPipePerformance q = p;
    const auto c = wayCurves(q);
    for (std::size_t i = 0; i < kWay; ++i)
    {
        x[i] = valueAtNote(*c[i], key, core_models::Scale::Linear);
        if (i < kAimPp) x[i] = std::log(i == kLength ? x[i] / fletcherWay(key) : x[i]);
    }
    x = b.within(x);
    return true;
}

std::vector<int> keysOf(const std::vector<wood::Fingering>& fingerings)
{
    std::vector<int> v;
    for (const wood::Fingering& f : fingerings) v.push_back(f.key);
    return v;
}

}  // namespace

PipeTone measureJetTone(const JetPipePerformance& p, const FlutePipes& pipes, int key, const JetPlay& play)
{
    checkCancel();
    wood::JetPipeStroke a;
    a.rate = kRate, a.note = key, a.hz = keyHz(key), a.seed = play.seed;
    a.strength.value = play.strength, a.lip.value = play.lip, a.head.value = play.head;
    a.holdS = play.seconds > 0.0 ? play.seconds : settledS(p, a.hz);
    std::vector<float> tone;
    wood::JetPipeInner inner;
    wood::computeJetPipe(p, pipes, a, static_cast<Frames>(std::llround(a.holdS * kRate)), tone, &inner);
    double hz = 0.0;
    PipeTone o = pipeToneAtEnd(tone, inner.mouthFlowM3S, a.hz, hz, kPeriodic);
    if (hz > 0.0) o.onsetMs = pipeOnsetMs(tone, hz, &o.leadMs);
    return o;
}

PipeSlur measureJetSlur(const JetPipePerformance& p, const FlutePipes& pipes, int key, int next, const JetPlay& play, bool tongued)
{
    checkCancel();
    wood::JetPipeStroke a;
    a.rate = kRate, a.note = key, a.hz = keyHz(key), a.seed = play.seed;
    a.strength.value = play.strength, a.lip.value = play.lip, a.head.value = play.head;
    a.holdS = 2.0 * play.seconds;
    wood::ChainLink l;
    l.startS = play.seconds, l.note = next, l.hz = keyHz(next), l.tongued = tongued, l.strength.value = play.strength;
    a.chain.push_back(l);
    std::vector<float> tone;
    wood::JetPipeInner inner;
    wood::computeJetPipe(p, pipes, a, static_cast<Frames>(std::llround(a.holdS * kRate)), tone, &inner);
    return pipeSlurOf(tone, inner.mouthFlowM3S, a.hz, l.hz, play.seconds, kPeriodic);
}

JetPipePerformance searchJetPipe(const JetPipePerformance& p, const FlutePipes& pipes, const JetPipeSearch& search)
{
    const std::vector<wood::Fingering>& keys = p.instrument.fingerings;
    const std::size_t count = keys.size();
    if (count == 0) return p;
    const JetPipePerformance still = bare(p);
    pipes.prepare(keysOf(keys));

    std::vector<Bounds> bounds;
    for (const wood::Fingering& f : keys) bounds.push_back(boundsAt(p.goal, f.key));
    core_models::RandomSequence random(search.seed);
    std::vector<Way> best(count);
    std::vector<Judged> of(count);

    /// How far a way lies beside those of the neighbouring keys.
    const auto rough = [&](std::size_t i, const Way& x) {
        double c = 0.0;
        for (const std::size_t j : {i - 1, i + 1})
            if (j < count)
                for (std::size_t q = 0; q < kWay; ++q) c += std::pow((x[q] - best[j][q]) / bounds[i].like[q], 2.0);
        return c;
    };
    const auto anywhere = [&](std::size_t i) {
        Way x;
        for (std::size_t q = 0; q < kWay; ++q) x[q] = bounds[i].from[q] + random.uniform() * (bounds[i].to[q] - bounds[i].from[q]);
        if (x[kPff] < x[kPpp]) std::swap(x[kPff], x[kPpp]);
        if (x[kOff] < x[kOpp]) std::swap(x[kOff], x[kOpp]);
        return x;
    };
    /// Half of the values moved by a step of `size`.
    const auto beside = [&](std::size_t i, Way x, double size) {
        for (std::size_t q = 0; q < kWay; ++q)
            if (random.uniform() < 0.5) x[q] += size * bounds[i].step[q] * random.normal();
        return bounds[i].within(x);
    };

    // the first round: each key for itself
    {
        const auto many = static_cast<std::size_t>(std::max(1, search.first));
        std::vector<Way> ways(count * many);
        for (std::size_t i = 0; i < count; ++i)
            for (std::size_t k = 0; k < many; ++k)
                if (Way& x = ways[i * many + k]; k != 0 || !wayFrom(p, keys[i].key, bounds[i], x)) x = anywhere(i);
        std::vector<Judged> judged(ways.size());
        parallelCancellable(ways.size(), [&](std::size_t j) { judged[j] = judge(still, pipes, keys[j / many], ways[j], 0, 1e9); });
        for (std::size_t i = 0; i < count; ++i)
        {
            std::size_t k = i * many;
            for (std::size_t j = k; j < (i + 1) * many; ++j)
                if (judged[j].cost < judged[k].cost) k = j;
            best[i] = ways[k], of[i] = judged[k];
        }
    }
    /// The better ways of a round take the place of the old ones, judged against the neighbours of today.
    const auto take = [&](const std::vector<std::size_t>& at, std::size_t many, const std::vector<Way>& ways, const std::vector<Judged>& judged) {
        for (std::size_t n = 0; n < ways.size(); ++n)
        {
            const std::size_t i = at[n / many];
            if (judged[n].cost + rough(i, ways[n]) < of[i].cost + rough(i, best[i])) best[i] = ways[n], of[i] = judged[n];
        }
    };
    std::vector<std::size_t> all(count);
    for (std::size_t i = 0; i < count; ++i) all[i] = i;
    for (int round = 0; round < search.rounds; ++round)
    {
        const bool strict = round + search.strict >= search.rounds;
        const std::uint32_t seeds = strict ? 2 : 0;
        if (strict && round + search.strict == search.rounds)
            parallelCancellable(count, [&](std::size_t i) { of[i] = judge(still, pipes, keys[i], best[i], seeds, 1e9); });
        const double size = 1.2 * std::pow(0.15, static_cast<double>(round) / search.rounds);
        const auto many = static_cast<std::size_t>(std::max(1, search.perRound));
        std::vector<Way> ways(count * many);
        for (std::size_t i = 0; i < count; ++i)
            for (std::size_t k = 0; k < many; ++k)
            {
                Way& x = ways[i * many + k];
                if (k == 0 && i > 0 && i + 1 < count)
                {
                    for (std::size_t q = 0; q < kWay; ++q) x[q] = 0.5 * (best[i - 1][q] + best[i + 1][q]);
                    x = bounds[i].within(x);
                    continue;
                }
                // a way without its register looks beside those of the neighbours too
                std::size_t from = i;
                if (of[i].misses > 0 && k % 2 == 1) from = i == 0 || (i + 1 < count && random.uniform() < 0.5) ? std::min(i + 1, count - 1) : i - 1;
                x = beside(i, best[from], size);
            }
        std::vector<Judged> judged(ways.size());
        parallelCancellable(ways.size(), [&](std::size_t n) {
            const std::size_t i = n / many;
            judged[n] = judge(still, pipes, keys[i], ways[n], seeds, of[i].cost + rough(i, best[i]) - rough(i, ways[n]));
        });
        take(all, many, ways, judged);
    }

    // the keys whose way is not safe with more seeds over a long tone go on alone: everywhere and beside what they have
    constexpr std::uint32_t kSeeds = 24;  // a tone with two steady states takes the wrong one seldom (shakuhachi, key 85: one in ten)
    constexpr std::size_t kMany = 32;
    parallelCancellable(count, [&](std::size_t i) { of[i] = judge(still, pipes, keys[i], best[i], kSeeds, 1e9, kJetSteadyS); });
    for (int round = 0; round < search.repair; ++round)
    {
        std::vector<std::size_t> open;
        for (std::size_t i = 0; i < count; ++i)
            if (of[i].misses > 0) open.push_back(i);
        if (open.empty()) break;
        std::vector<Way> ways(open.size() * kMany);
        for (std::size_t n = 0; n < ways.size(); ++n)
        {
            const std::size_t i = open[n / kMany], k = n % kMany;
            ways[n] = k % 4 == 0 ? anywhere(i) : beside(i, k % 4 == 1 && i > 0 ? best[i - 1] : k % 4 == 2 && i + 1 < count ? best[i + 1] : best[i], k % 8 < 4 ? 1.2 : 0.5);
        }
        std::vector<Judged> judged(ways.size());
        parallelCancellable(ways.size(), [&](std::size_t n) {
            const std::size_t i = open[n / kMany];
            judged[n] = judge(still, pipes, keys[i], ways[n], kSeeds, of[i].cost + rough(i, best[i]) - rough(i, ways[n]), kJetSteadyS);
        });
        take(open, kMany, ways, judged);
    }

    JetPipePerformance tuned = p;
    for (Curve* c : wayCurves(tuned)) c->points.clear();
    for (std::size_t i = 0; i < count; ++i) write(tuned, keys[i].key, valuesOf(best[i], keys[i].key));
    return tuned;
}

JetPipePerformance windOfRank(const JetPipePerformance& p, const FlutePipes& pipes)
{
    JetPipePerformance tuned = p;
    for (Curve* c : wayCurves(tuned)) c->points.clear();
    const std::vector<int> keys = keysOf(p.instrument.fingerings);
    pipes.prepare(keys);
    for (const int key : keys)
    {
        const FlutePipes::Note* note = pipes.at(key);
        if (note == nullptr) continue;
        const double wind = p.goal.windPa * std::exp2(p.goal.windPerOctave * (key - 60) / 12.0);
        const double width = p.scale.mouthShare * 2.0 * std::numbers::pi * note->flute->bore.sections.front().radiusInM;
        write(tuned, key, {wind, wind, width, width, p.scale.cutUpShare * width, p.goal.windAim, p.goal.windAim, 1.0});
    }
    return tuned;
}

JetPipePerformance settleJetPipe(const JetPipePerformance& given, const FlutePipes& pipes)
{
    JetPipePerformance p = given;
    p.outputReference = 1.0;
    const std::vector<int> all = keysOf(p.instrument.fingerings);
    const std::size_t count = all.size();
    pipes.prepare(all);

    Curve* const corrections[] = {&p.correctionPp, &p.correctionMf, &p.correctionFf};
    for (Curve* c : corrections)
    {
        c->points.clear();
        for (const int key : all) c->points.push_back({key, 0.0});
    }
    for (int round = 0; round < 2; ++round)
    {
        std::vector<double> cent(3 * count, 0.0);
        parallelCancellable(cent.size(), [&](std::size_t j) {
            const PipeTone t = measureJetTone(p, pipes, all[j / 3], {0.5 * static_cast<double>(j % 3), 0.0, 0, kJetSteadyS});
            if (t.inRegister) cent[j] = t.cent;
        });
        for (std::size_t j = 0; j < cent.size(); ++j) corrections[j % 3]->points[j / 3].value -= cent[j];
    }

    // the head: what its air alone does to the pitch, at mf and no softer; 0 where the key leaves its register with it at pp, mf or ff
    p.headLowCent.points.clear(), p.headHighCent.points.clear();
    for (const int key : all) p.headLowCent.points.push_back({key, 0.0}), p.headHighCent.points.push_back({key, 0.0});
    if (p.headLow > 1.0)
    {
        JetPipePerformance still = p;
        still.headSoftDb = 0.0;
        for (auto* c : {&still.headLowCent, &still.headHighCent})
            for (auto& point : c->points) point.value = 1e-9;  // not 0: the air moves
        std::vector<double> cent(6 * count, 0.0);
        std::vector<char> holds(cent.size(), 0);
        parallelCancellable(cent.size(), [&](std::size_t j) {
            const double head = j % 2 == 0 ? -1.0 : 0.5;
            const PipeTone t = measureJetTone(still, pipes, all[j / 6], {0.5 * static_cast<double>(j / 2 % 3), 0.0, 0, kJetSteadyS, head});
            cent[j] = t.cent - 100.0 * head;
            holds[j] = std::abs(cent[j]) < 200.0;
        });
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto of = [&](std::size_t way) { return holds[6 * i + way] && holds[6 * i + 2 + way] && holds[6 * i + 4 + way] ? cent[6 * i + 2 + way] : 0.0; };
            p.headLowCent.points[i].value = std::min(of(0), 0.0), p.headHighCent.points[i].value = std::max(of(1), 0.0);
        }
    }

    // where nothing changes from pp to ff the level alone carries the dynamics
    const bool one = p.rank;
    std::vector<Dynamics> dynamics(count);
    constexpr double kHolds[] = {0.2, 0.6}, kStrengths[] = {0.0, 0.5, 1.0};
    constexpr std::size_t kTails = std::size(kHolds) * std::size(kStrengths);
    std::vector<double> tail(kTails * count, 0.0);
    parallelCancellable(count * (1 + kTails), [&](std::size_t j) {
        const std::size_t i = j / (1 + kTails), k = j % (1 + kTails);
        if (k == 0)
        {
            if (one) dynamics[i].strengthPerLevel.assign(static_cast<std::size_t>(core_models::dynamics::kLevels), 0.0);
            else dynamics[i] = measureDynamics([&](double strength) { return measureJetTone(p, pipes, all[i], {strength, 0.0, 0, kJetSteadyS}).loudnessDb; });
            return;
        }
        checkCancel();
        wood::JetPipeStroke a;
        a.rate = kRate, a.note = all[i], a.hz = keyHz(all[i]), a.holdS = kHolds[(k - 1) / std::size(kStrengths)], a.strength.value = kStrengths[(k - 1) % std::size(kStrengths)];
        std::vector<float> tone;
        const auto held = static_cast<std::size_t>(a.holdS * kRate);
        wood::computeJetPipe(p, pipes, a, static_cast<Frames>(held) + 4 * kRate, tone);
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

Tuner jetPipeTuner()
{
    Tuner t;
    t.core = std::string(wood::jet::kCoreName);
    t.tune = [](const core_models::Factory&, const core_models::Values& values, const std::vector<std::string>& names) {
        TunedValues out;
        JetPipePerformance p = wood::jet::performanceFrom(values);
        const FlutePipes pipes = wood::pipesOf(p);
        const auto asked = [&](std::string_view name) { return std::find(names.begin(), names.end(), name) != names.end(); };
        constexpr std::string_view kSearched[] = {"blowingPressurePp", "blowingPressureFf", "jetWidthPp", "jetWidthFf", "jetLength", "jetAimPp", "jetAimFf", "mouthAir"};
        if (std::any_of(std::begin(kSearched), std::end(kSearched), asked)) p = p.rank ? windOfRank(p, pipes) : searchJetPipe(p, pipes);
        p = settleJetPipe(p, pipes);
        const core_models::Values tuned = wood::jet::valuesFrom(p);
        for (const core_models::ParameterSpec& a : wood::jet::coreType().table.values)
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
