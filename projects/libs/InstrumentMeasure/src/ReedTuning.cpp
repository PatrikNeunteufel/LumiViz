/**
 * @file ReedTuning.cpp
 * @brief Measuring at the `freeReed` core (derivation in the header of `ReedTuning.hpp`)
 */
#include "InstrumentMeasure/ReedTuning.hpp"

#include "InstrumentMeasure/Cancellation.hpp"
#include "AudioCore/Loudness.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentModels/reed/ReedCore.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <string>
#include <utility>

namespace lumi::measure
{

using core_models::reed::Course;
using core_models::reed::ReedStroke;
using core_models::reed::ReedMeasurement;
using core_models::reed::ReedPerformance;

namespace
{

constexpr int kRate = 48000;
constexpr double kHoldS = 1.0;
constexpr std::int64_t kFrames = 57600;  // 1.2 s: hold and stop

double hzOf(double note)
{
    return 440.0 * std::exp2((note - 69.0) / 12.0);
}

bool contains(const std::vector<std::string>& names, std::string_view name)
{
    return std::find(names.begin(), names.end(), name) != names.end();
}

}  // namespace

ReedTone measureReedTone(std::span<const double> tone, double holdS, int rate, double amplitudeRel)
{
    // IC Reed.cpp:101–122 (the time points as there: `hold` in frames, rounded)
    ReedTone m;
    m.amplitudeRel = amplitudeRel;
    const auto frames = static_cast<std::int64_t>(tone.size());
    const auto holdF = static_cast<std::size_t>(std::min<std::int64_t>(frames, std::llround(holdS * rate)));
    const auto from = static_cast<std::size_t>(0.5 * holdS * rate);
    if (holdF > from + 4800)
    {
        const std::vector<double> piece(tone.begin() + static_cast<std::ptrdiff_t>(from), tone.begin() + static_cast<std::ptrdiff_t>(holdF));
        const Pitch th = pitch(piece, rate, 30.0, 3000.0);
        std::vector<double> hz;
        for (const double x : th.hz)
            if (x > 0.0) hz.push_back(x);
        if (hz.size() > th.hz.size() / 2)
        {
            std::nth_element(hz.begin(), hz.begin() + static_cast<std::ptrdiff_t>(hz.size() / 2), hz.end());
            m.playingHz = hz[hz.size() / 2];
            m.isOscillating = true;
        }
    }
    const std::vector<double> all(tone.begin(), tone.begin() + static_cast<std::ptrdiff_t>(holdF));
    m.attackTransientS = attackTransient(all, rate);
    return m;
}

ReedTone measureOneReed(const ReedPerformance& performance, double f0, int reedNote, const ReedStroke& a, std::int64_t frames, std::vector<double>* tone)
{
    std::vector<double> t;
    ReedMeasurement k;
    core_models::reed::computeOneReed(performance, f0, reedNote, a, t, frames, &k);
    const ReedTone m = measureReedTone(t, a.holdS, a.rate, k.amplitudeRel);
    if (tone != nullptr) *tone = std::move(t);
    return m;
}

ReedTone measureFirstReed(const ReedPerformance& performance, const ReedStroke& a, std::int64_t frames)
{
    const bool bass = performance.bassFrom > 0 && a.note < performance.bassFrom;
    const std::vector<Course>& courses = bass ? performance.bassCourses : performance.courses;
    if (courses.empty() || frames <= 0 || a.rate <= 0) return ReedTone{};
    const core_models::reed::ReedOfCourse z = core_models::reed::reedOfCourse(performance, courses.front(), a.note);
    return measureOneReed(performance, z.f0, z.note, a, frames);
}

ReedKey measureReedKey(const ReedPerformance& performance, double f0, int reedNote, double pressurePa, double valveFactor)
{
    checkCancel();
    // the measurement chain of the test bench S190 (`measure`), the loudness with AudioCore
    ReedStroke a;
    a.note = reedNote;
    a.pressurePa = pressurePa;
    a.holdS = kHoldS;
    a.valveFactor = valveFactor;
    a.rate = kRate;
    std::vector<double> out, y;
    ReedMeasurement k;
    k.displacement = &y;
    core_models::reed::computeOneReed(performance, f0, reedNote, a, out, kFrames, &k);
    const core_models::reed::ReedAtKey z = core_models::reed::reedAt(performance, reedNote);
    ReedKey m;
    const auto endFrame = static_cast<std::size_t>(kHoldS * kRate);
    const std::size_t quarter = kRate / 4;
    const auto span = [&](std::size_t from, std::size_t to, double& center) {
        double lo = 1e30, hi = -1e30;
        for (std::size_t i = from; i < to; ++i)
        {
            lo = std::min(lo, y[i]);
            hi = std::max(hi, y[i]);
        }
        center = 0.5 * (lo + hi);
        return 0.5 * (hi - lo);
    };
    double center = 0.0, centerBefore = 0.0;
    const double amp = span(endFrame - quarter, endFrame, center);
    const double ampBefore = span(endFrame - 2 * quarter, endFrame - quarter, centerBefore);
    m.ampPerLength = amp / z.length;
    m.ampPerRest = amp / z.rest;
    m.isGrowing = amp > 1.1 * ampBefore;
    m.speaks = amp >= 0.25 * z.rest && !m.isGrowing;
    // pitch: rising zero crossings around the center
    double first = -1.0, last = -1.0;
    int number = 0;
    for (std::size_t i = endFrame - quarter + 1; i < endFrame; ++i)
    {
        const double u = y[i - 1] - center, v = y[i] - center;
        if (u < 0.0 && v >= 0.0)
        {
            const double t = (static_cast<double>(i - 1) + u / (u - v)) / kRate;
            if (number == 0) first = t;
            last = t;
            ++number;
        }
    }
    if (number >= 3) m.hz = (number - 1) / (last - first);
    // loudness: momentary (0.4 s) over the end of the hold, mono as the left channel
    {
        const std::size_t window = kRate * 2 / 5;
        std::vector<float> stereo(2 * window, 0.0f);
        for (std::size_t i = 0; i < window; ++i) stereo[2 * i] = static_cast<float>(out[endFrame - window + i]);
        audio::LoudnessMeasurement l(kRate);
        l.feed(stereo.data(), window);
        m.lufs = l.result().momentaryMaxLufs;
    }
    // attack transient on the sound: peak per 5 ms
    {
        const std::size_t block = kRate / 200;
        std::vector<double> h;
        for (std::size_t i = 0; i + block <= endFrame; i += block)
        {
            double s = 0.0;
            for (std::size_t j = 0; j < block; ++j) s = std::max(s, std::abs(out[i + j]));
            h.push_back(s);
        }
        double end = 0.0;
        for (std::size_t i = h.size() - 50; i < h.size(); ++i) end = std::max(end, h[i]);
        double t5 = -1.0, t50 = -1.0;
        for (std::size_t i = 0; i < h.size(); ++i)
        {
            if (t50 < 0.0 && h[i] >= end * std::pow(10.0, -50.0 / 20.0)) t50 = 0.005 * static_cast<double>(i);
            if (t5 < 0.0 && h[i] >= end * std::pow(10.0, -5.0 / 20.0)) t5 = 0.005 * static_cast<double>(i);
        }
        m.speakS = t5;
        m.riseS = t5 - t50;
    }
    return m;
}

double tuneReed(const ReedPerformance& performance, int reedNote, double pressurePa, bool* speaks)
{
    const double f = hzOf(reedNote);
    double f0 = 1.02 * f;
    bool ok = true;
    for (int round = 0; round < 6; ++round)
    {
        const ReedKey m = measureReedKey(performance, f0, reedNote, pressurePa);
        if (m.ampPerRest < 0.25 || m.hz <= 0.0)
        {
            ok = false;
            break;
        }
        if (std::abs(1200.0 * std::log2(m.hz / f)) < 0.05) break;
        f0 *= f / m.hz;
    }
    if (speaks != nullptr) *speaks = ok;
    return f0;
}

ReedBend measureBend(const ReedPerformance& performance, double f0, int reedNote, double pressurePa)
{
    ReedBend b;
    const auto measureTone = [&](double f) { return measureReedKey(performance, f0, reedNote, pressurePa, f); };
    const ReedKey open = measureTone(1.0);
    const auto cent = [&](const ReedKey& x) { return std::min(0.0, 1200.0 * std::log2(x.hz / open.hz)); };
    if (!open.speaks || open.hz <= 0.0)
    {
        b.centPerStep.assign(core_models::reed::kBendSteps, 0.0);
        return b;
    }
    // the grid up to the first opening that no longer speaks (below the grid on in quarters, at most 2^(−4))
    double goodF = 1.0, goodC = 0.0, first = 0.0;
    std::vector<double> grid;
    for (int k = 0; k < 16; ++k)
    {
        const double f = core_models::reed::bendStep(k);
        const ReedKey x = measureTone(f);
        if (!x.speaks || x.hz <= 0.0)
        {
            first = f;
            break;
        }
        goodF = f;
        goodC = cent(x);
        if (k < core_models::reed::kBendSteps) grid.push_back(goodC);
    }
    for (int r = 0; r < 12 && first > 0.0 && goodF / first > 1.01; ++r)
    {
        const double center = std::sqrt(goodF * first);
        const ReedKey x = measureTone(center);
        if (x.speaks && x.hz > 0.0)
        {
            goodF = center;
            goodC = cent(x);
        }
        else
            first = center;
    }
    b.limitOpening = goodF;
    b.limitCent = goodC;
    b.centPerStep = grid;
    b.centPerStep.resize(core_models::reed::kBendSteps, goodC);
    return b;
}

double toneLoudness(const ReedPerformance& s, int note, double strength)
{
    checkCancel();
    ReedStroke a;
    a.note = note;
    a.expression = strength;
    a.holdS = kHoldS;
    a.rate = kRate;
    std::vector<float> t;
    core_models::reed::computeReedTone(s, a, t, kFrames);
    // momentary (0.4 s) over the end of the hold, on both channels
    const std::size_t window = kRate * 2 / 5, endFrame = static_cast<std::size_t>(kHoldS * kRate);
    std::vector<float> stereo(2 * window, 0.0f);
    for (std::size_t i = 0; i < window; ++i) stereo[2 * i] = stereo[2 * i + 1] = t[endFrame - window + i];
    audio::LoudnessMeasurement l(kRate);
    l.feed(stereo.data(), window);
    return l.result().momentaryMaxLufs;
}

Dynamics measureDynamics(const ReedPerformance& s, int note)
{
    return lumi::measure::measureDynamics([&](double strength) { return toneLoudness(s, note, strength); });
}

double measureTail(const ReedPerformance& s, int note)
{
    double longest = 0.0;
    for (const double h : kTailHold)
        for (const double e : kTailStrengths) longest = std::max(longest, measureTail(s, note, h, e));
    return longest;
}

double measureTail(const ReedPerformance& s, int note, double holdS, double strength)
{
    ReedStroke a;
    a.note = note;
    a.expression = strength;
    a.holdS = holdS;
    a.rate = kRate;
    const auto endFrame = static_cast<std::size_t>(std::llround(holdS * kRate));
    const std::size_t block = kRate / 200;
    std::vector<float> t;
    std::vector<double> blocks;
    double afterS = 8.0;
    for (;;)
    {
        checkCancel();
        core_models::reed::computeReedTone(s, a, t, static_cast<std::int64_t>(endFrame) + static_cast<std::int64_t>(afterS * kRate));
        // the blocks from the start of the tone; the loudest over the whole note, also after the wind (ZV13 a)
        blocks.clear();
        for (std::size_t k = 0; k + block <= t.size(); k += block)
        {
            double e = 0.0;
            for (std::size_t j = 0; j < block; ++j) e += double(t[k + j]) * double(t[k + j]);
            blocks.push_back(e / static_cast<double>(block));
        }
        const double ref = blocks.empty() ? 0.0 : *std::max_element(blocks.begin(), blocks.end());
        std::size_t last = endFrame;
        for (std::size_t b = endFrame / block; b < blocks.size(); ++b)
            if (blocks[b] > ref * 1e-6) last = (b + 1) * block;
        // died away if the last quarter second of the calculation is silent (the fade at the end does not count)
        if (last + kRate / 4 <= t.size() || afterS >= 32.0) return static_cast<double>(last - endFrame) / kRate;
        afterS *= 2.0;
    }
}

ReedTuning reedTuning(const ReedPerformance& s)
{
    const std::size_t count = static_cast<std::size_t>(std::max(0, s.noteMax - s.noteMin + 1));
    std::vector<double> f0(count, 0.0);
    std::vector<char> ok(count, 0);
    std::vector<ReedBend> bend(count);
    const double pressure = core_models::reed::windCenter(s);
    parallelCancellable(count, [&](std::size_t i) {
        bool speaks = false;
        const int note = s.noteMin + static_cast<int>(i);
        f0[i] = tuneReed(s, note, pressure, &speaks);
        ok[i] = speaks ? 1 : 0;
        if (s.bendByValve && speaks)
            bend[i] = measureBend(s, f0[i], note, pressure);
        else
            bend[i].centPerStep.assign(core_models::reed::kBendSteps, 0.0);
    });
    const auto tuned = [](std::string origin) {
        core_models::Curve k;
        k.evidenceLevel = core_models::EvidenceLevel::Calculation;
        k.origin = std::move(origin);
        k.sources = {"lumiviz"};
        return k;
    };
    ReedTuning st;
    st.naturalFrequency = tuned("tuned through the model: f0 of the reed so that it plays the key at the middle wind, within 0.05 cent "
                                "(ZV5 a; zungenStimmung)");
    const std::string bendOrigin = s.bendByValve ? "tuned through the model (ZV8 a; messeBend at the middle wind)" : "no bend (ZV7 a)";
    for (int k = 0; k < core_models::reed::kBendSteps; ++k) st.bendCentPerStep.push_back(tuned(bendOrigin));
    st.bendLimitOpening = tuned(bendOrigin);
    st.bendLimitCent = tuned(bendOrigin);
    for (std::size_t i = 0; i < count; ++i)
    {
        const int note = s.noteMin + static_cast<int>(i);
        st.naturalFrequency.points.push_back({note, f0[i]});
        for (std::size_t k = 0; k < st.bendCentPerStep.size(); ++k) st.bendCentPerStep[k].points.push_back({note, bend[i].centPerStep[k]});
        st.bendLimitOpening.points.push_back({note, bend[i].limitOpening});
        st.bendLimitCent.points.push_back({note, bend[i].limitCent});
        if (ok[i] == 0) st.muted.push_back(note);
    }
    // the second round on the whole tone (ZV10 a, ZV11 a): with the tuned f₀ of all notes — the footages of a key
    // play on other notes
    ReedPerformance withF0 = s;
    withF0.naturalFrequencyPerNote = st.naturalFrequency;
    withF0.bendCentPerStep = st.bendCentPerStep;
    withF0.bendLimitOpening = st.bendLimitOpening;
    withF0.bendLimitCent = st.bendLimitCent;
    // per key the dynamics and the 18 release tails (ZV13 a) as separate jobs on the pool
    constexpr std::size_t kH = std::size(kTailHold), kS = std::size(kTailStrengths), kPerStep = 1 + kH * kS;
    std::vector<Dynamics> dynamics(count);
    std::vector<double> releaseTail(count * kH * kS, 0.0);
    parallelCancellable(kPerStep * count, [&](std::size_t k) {
        const std::size_t i = k / kPerStep, j = k % kPerStep;
        const int note = s.noteMin + static_cast<int>(i);
        if (j == 0)
            dynamics[i] = measureDynamics(withF0, note);
        else
            releaseTail[i * kH * kS + j - 1] = measureTail(withF0, note, kTailHold[(j - 1) / kS], kTailStrengths[(j - 1) % kS]);
    });
    std::vector<double> tail(count, 0.0);
    for (std::size_t i = 0; i < count; ++i)
        tail[i] = *std::max_element(releaseTail.begin() + static_cast<std::ptrdiff_t>(i * kH * kS),
                                         releaseTail.begin() + static_cast<std::ptrdiff_t>((i + 1) * kH * kS));
    for (int k = 0; k < core_models::reed::kStrengthLevels; ++k)
        st.strengthPerLevel.push_back(tuned("tuned through the model (ZV10 a; messeDynamik: the whole tone of the key, within 0.05 LU)"));
    st.dynamics = tuned("tuned through the model (BD3 a; messeDynamik: the whole tone of the key at strength 0 against 1)");
    st.tail = tuned("tuned through the model (ZV11 a, ZV13 a; messeNachklang: the longest release over six hold times and three "
                            "strengths, down to -60 dB under the loudest 5 ms block of the note)");
    for (std::size_t i = 0; i < count; ++i)
    {
        const int note = s.noteMin + static_cast<int>(i);
        for (std::size_t k = 0; k < st.strengthPerLevel.size(); ++k) st.strengthPerLevel[k].points.push_back({note, dynamics[i].strengthPerLevel[k]});
        st.tail.points.push_back({note, tail[i]});
        st.dynamics.points.push_back({note, dynamics[i].dynamicsDb});
    }
    return st;
}

ReedWindRange measureWindRange(const ReedPerformance& s)
{
    ReedWindRange w;
    for (int n = s.noteMin; n <= s.noteMax; ++n) w.notes.push_back(n);
    const std::size_t count = w.notes.size();
    w.min.resize(count);
    w.center.resize(count);
    w.max.resize(count);
    const double pressure[3] = {s.windMinPa, core_models::reed::windCenter(s), s.windMaxPa};
    parallelCancellable(3 * count, [&](std::size_t k) {
        const std::size_t i = k / 3;
        const int note = w.notes[i];
        const double f0 = core_models::valueAtNote(s.naturalFrequencyPerNote, note, core_models::Scale::Logarithmic);
        const ReedKey m = measureReedKey(s, f0, note, pressure[k % 3]);
        (k % 3 == 0 ? w.min : k % 3 == 1 ? w.center : w.max)[i] = m;
    });
    return w;
}

Tuner reedTuner()
{
    using namespace core_models::reed;
    return Tuner{std::string(kCoreName), [](const core_models::Factory&, const core_models::Values& values, const std::vector<std::string>& names) {
                       TunedValues out;
                       const std::vector<std::string> all = tunedNames();
                       if (std::none_of(all.begin(), all.end(), [&](const std::string& n) { return contains(names, n); })) return out;
                       // all are produced together (the bend at the tuned f₀)
                       const ReedTuning st = reedTuning(performanceFrom(values));
                       const auto give = [&](const std::string& name, const core_models::Curve& k) {
                           if (contains(names, name)) out.emplace_back(name, k);
                       };
                       give(std::string(kNaturalFrequency), st.naturalFrequency);
                       for (int k = 0; k < kBendSteps; ++k) give(bendStepName(k), st.bendCentPerStep[static_cast<std::size_t>(k)]);
                       give(std::string(kBendLimitOpening), st.bendLimitOpening);
                       give(std::string(kBendLimitCent), st.bendLimitCent);
                       for (int k = 0; k < kStrengthLevels; ++k) give(strengthLevelName(k), st.strengthPerLevel[static_cast<std::size_t>(k)]);
                       give(std::string(core_models::dynamics::kDynamics), st.dynamics);
                       give(std::string(kTail), st.tail);
                       return out;
                   }};
}

}  // namespace lumi::measure
