/**
 ****************************************************************************************
 * @file   test_InstrumentModelsReedPipe.cpp
 * @brief  Stage 37-7d: the core `reedPipe` (`InstrumentModels/woodwind/ReedPipeCore`) — table, presets, what every lane does to the tone;
 *         docs/modellierung/rohrblatt-rohr/2026-12-30_S326_kern_reedpipe.md
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without a Qt application, without sound. The instruments play with their tuned curves (`ReedPipeTuned.hpp`, 37-7f); every key at every
 * strength is measured by `test_InstrumentMeasureReedPipe.cpp`, the ways of the lip once with the probe of the report.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/woodwind/ReedPipeCore.hpp"
#include "PeriodicTone.hpp"
#include "ReedPipeTuned.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;

namespace
{

constexpr int kRate = 48000;

/// The cores of the instruments, each built once: its tubes take the most time.
const wood::ReedPipeCore& core(const std::string& name)
{
    static std::map<std::string, std::unique_ptr<const wood::ReedPipeCore>> all;
    std::unique_ptr<const wood::ReedPipeCore>& c = all[name];
    if (c == nullptr) c = std::make_unique<const wood::ReedPipeCore>(reedpipe::performance(name));
    return *c;
}

double keyHz(int key) { return 440.0 * std::exp2((key - 69) / 12.0); }

ToneJob job(int key, double seconds = 0.5, int level = 0, int rate = kRate)
{
    return singleNote(key, keyHz(key), level, static_cast<Frames>(seconds * rate), static_cast<Frames>(seconds * rate), rate);
}

ToneJob with(ToneJob j, std::string_view lane, std::vector<LanePoint> points)
{
    j.lanes.push_back(Lane{std::string(lane), std::move(points)});
    return j;
}

std::vector<float> play(const std::string& name, const ToneJob& j)
{
    std::vector<float> tone;
    core(name).compute(j, tone);
    return tone;
}

double db(const std::vector<float>& x, double fromS, double toS, int rate = kRate)
{
    double e = 0.0;
    const auto from = static_cast<std::size_t>(fromS * rate), to = std::min(x.size(), static_cast<std::size_t>(toS * rate));
    for (std::size_t i = from; i < to; ++i) e += static_cast<double>(x[i]) * x[i];
    return 10.0 * std::log10(e / static_cast<double>(to - from) + 1e-30);
}

/// The pitch of the end against the key in cents; −9999 without a period.
double cents(const std::vector<float>& x, int key, int rate = kRate)
{
    const double hz = periodictone::fundamental(x, rate, 0.4 * keyHz(key), 5.0 * keyHz(key));
    return hz > 0.0 ? 1200.0 * std::log2(hz / keyHz(key)) : -9999.0;
}

/// The centroid of the partials below 16 kHz by amplitude, as a multiple of the fundamental (the measure of the report).
double centroid(const std::vector<float>& x, int key)
{
    constexpr std::size_t kWindow = 9600;
    constexpr double kTurn = 2.0 * 3.14159265358979;
    const double hz = keyHz(key) * std::exp2(cents(x, key) / 1200.0);
    const float* end = x.data() + (x.size() - kWindow);
    double weighted = 0.0, sum = 0.0;
    for (int h = 1; h <= 40 && h * hz < 16000.0; ++h)
    {
        double re = 0.0, im = 0.0;
        for (std::size_t i = 0; i < kWindow; ++i)
        {
            const double v = end[i] * (0.5 - 0.5 * std::cos(kTurn * static_cast<double>(i) / kWindow)), phase = kTurn * h * hz * static_cast<double>(i) / kRate;
            re += v * std::cos(phase), im += v * std::sin(phase);
        }
        const double amplitude = std::hypot(re, im);
        weighted += h * amplitude, sum += amplitude;
    }
    return weighted / sum;
}

const char* const kNames[] = {"clarinet", "soprano_saxophone", "alto_saxophone", "tenor_saxophone", "oboe", "bassoon"};

}  // namespace

TEST_CASE("InstrumentModels 37-7d core reedPipe: table, factory, presets, values there and back")
{
    const CoreType& t = wood::coreType();
    const std::vector<std::string> errors = checkTable(t.table);
    CHECK_MESSAGE(errors.empty(), (errors.empty() ? std::string() : errors.front()));
    REQUIRE(cores().type(wood::kCoreName) != nullptr);
    CHECK(t.table.title == "Reed pipe");

    std::vector<std::string> names;
    for (const wood::Preset& p : wood::presets())
    {
        CAPTURE(p.name);
        names.push_back(p.name);
        // not tuned: every tuned value is missing and nothing else is wrong
        Values untuned = wood::valuesOf(p);
        const auto tuned = std::count_if(t.table.values.begin(), t.table.values.end(), [](const ParameterSpec& a) { return a.tuned; });
        CHECK(static_cast<std::ptrdiff_t>(sanitizeValues(t.table, untuned).size()) == tuned);

        Values w = wood::valuesFrom(reedpipe::performance(p.name));
        const Values before = w;
        const std::vector<std::string> wrong = sanitizeValues(t.table, w);
        CHECK_MESSAGE(wrong.empty(), (wrong.empty() ? std::string() : wrong.front()));
        CHECK(w == before);
        CHECK(wood::valuesFrom(wood::performanceFrom(w)) == w);

        const std::vector<PlayableKey> keys = playableKeys(t, w);
        CHECK(keys.size() == p.performance.instrument.fingerings.size());
        CHECK(keys.front().note == p.performance.noteMin);
        CHECK(keys.back().note == p.performance.noteMax);
    }
    CHECK(names == std::vector<std::string>(std::begin(kNames), std::end(kNames)));
}

TEST_CASE("InstrumentModels 37-7d core reedPipe: the values carry everything the tone needs")
{
    // the oboe: channel, volume and mass of the cone; the bassoon: also the half open hole and the longer reflection
    for (const auto& [name, key] : {std::pair{"oboe", 60}, std::pair{"bassoon", 55}})
    {
        CAPTURE(name);
        const std::shared_ptr<const ToneCore> fromValues = wood::coreType().create(wood::valuesFrom(reedpipe::performance(name)));
        std::vector<float> tone;
        fromValues->compute(job(key, 0.2), tone);
        CHECK(tone == play(name, job(key, 0.2)));
    }
}

TEST_CASE("InstrumentModels 37-7d core reedPipe: every instrument plays both registers, at every rate alike")
{
    const int keys[][2] = {{52, 72}, {58, 78}, {51, 71}, {46, 66}, {62, 78}, {40, 60}};
    for (std::size_t i = 0; i < std::size(kNames); ++i)
        for (const int key : keys[i])
        {
            const std::string name = kNames[i];
            CAPTURE(name);
            CAPTURE(key);
            const std::vector<float> at48 = play(name, job(key)), at44 = play(name, job(key, 0.5, 0, 44100)), at96 = play(name, job(key, 0.5, 0, 96000));
            CHECK(std::abs(cents(at48, key)) < 3.0);
            CHECK(std::abs(cents(at44, key, 44100) - cents(at48, key)) < 0.5);
            CHECK(std::abs(db(at44, 0.3, 0.5, 44100) - db(at48, 0.3, 0.5)) < 0.05);
            CHECK(std::abs(cents(at96, key, 96000) - cents(at48, key)) < 0.5);
            CHECK(std::abs(db(at96, 0.3, 0.5, 96000) - db(at48, 0.3, 0.5)) < 0.05);
        }
}

TEST_CASE("InstrumentModels 37-7d core reedPipe: pitch and vibrato in cents")
{
    const double plain = cents(play("clarinet", job(60)), 60);
    CHECK(std::abs(cents(play("clarinet", with(job(60), lane::kPitch, {{0, 200.0}})), 60) - plain - 200.0) < 0.5);
    CHECK(std::abs(cents(play("clarinet", with(job(60), lane::kPitch, {{0, -700.0}})), 60) - plain + 700.0) < 0.5);
    // a slide of the lane arrives where a fixed one is
    CHECK(std::abs(cents(play("clarinet", with(job(60), lane::kPitch, {{0, 0.0}, {4800, 200.0}})), 60) - plain - 200.0) < 0.5);
    // the tuning of the app
    ToneJob low = job(60);
    low.notes.front().hz *= 415.0 / 440.0;
    CHECK(std::abs(cents(play("clarinet", low), 60) - plain - 1200.0 * std::log2(415.0 / 440.0)) < 0.5);
    // the tuned correction adds to it, at mf that of mf
    wood::ReedPipePerformance p = reedpipe::performance("clarinet");
    p.correctionMf.points = {{50, 30.0}, {82, 30.0}};
    p.correctionFf.points = {{50, 0.0}, {82, 0.0}};
    CHECK(wood::correctionAt(p, 60, 0.5) == doctest::Approx(30.0));
    CHECK(wood::correctionAt(p, 60, 0.75) == doctest::Approx(15.0));

    // vibrato: a slow one, so that the end of the note lies on its crest and in its trough
    ToneJob slow = with(job(60, 0.31), lane::kVibrato, {{0, 40.0}});
    slow.vibratoRate = 1.0;
    CHECK(std::abs(cents(play("clarinet", slow), 60) - plain - 39.0) < 2.0);
    slow.vibratoPhase = 3.14159265358979;
    CHECK(std::abs(cents(play("clarinet", slow), 60) - plain + 39.0) < 2.0);
}

TEST_CASE("InstrumentModels 37-7d core reedPipe: level, expression and breath are one strength (RO14 a)")
{
    const std::string name = "tenor_saxophone";
    const std::vector<float> ff = play(name, job(51)), soft = play(name, job(51, 0.5, -10));
    const double half = std::pow(10.0, -10.0 / 40.0);  // −10 dB on the level
    CHECK(db(soft, 0.3, 0.5) < db(ff, 0.3, 0.5) - 5.0);
    const auto same = [&](const std::vector<float>& x) {
        double most = 0.0;
        for (std::size_t i = 0; i < x.size(); ++i) most = std::max(most, std::abs(static_cast<double>(x[i]) - soft[i]));
        return most;
    };
    CHECK(same(play(name, with(job(51), lane::kExpression, {{0, half}}))) < 1e-6);
    CHECK(same(play(name, with(job(51), wood::kLaneBreath, {{0, half}}))) < 1e-6);
    // breath above 1 pushes up to ff, not further
    CHECK(play(name, with(job(51, 0.5, -10), wood::kLaneBreath, {{0, 2.0}})) == ff);
    // below pp the level alone: the same tone, 2 dB softer
    REQUIRE(valueAtNote(reedpipe::performance(name).dynamicsDb, 51, Scale::Linear) < 18.0);
    const std::vector<float> pp = play(name, job(51, 0.5, -18)), below = play(name, job(51, 0.5, -20));
    CHECK(db(below, 0.3, 0.5) - db(pp, 0.3, 0.5) == doctest::Approx(-2.0).epsilon(1e-4));

    // a crescendo: pressure and opening of the reed grow with it, and it ends where ff is
    ToneJob crescendo = with(job(51, 0.8), lane::kExpression, {{0, std::pow(10.0, -14.0 / 40.0)}, {24000, 1.0}});
    InnerQuantities inner{{std::string(wood::kInnerPressure), std::string(wood::kInnerOpening)}, {}};
    std::vector<float> tone;
    core(name).compute(crescendo, tone, &inner);
    CHECK(std::abs(db(tone, 0.6, 0.8) - db(play(name, job(51, 0.8)), 0.6, 0.8)) < 0.1);
    CHECK(db(tone, 0.1, 0.2) < db(tone, 0.6, 0.8) - 4.0);
    REQUIRE(inner.result.size() == 2);
    for (const InnerQuantity& q : inner.result)
    {
        REQUIRE(q.values.size() == tone.size());
        const auto most = [&](std::size_t from, std::size_t to) {
            return *std::max_element(q.values.begin() + static_cast<std::ptrdiff_t>(from), q.values.begin() + static_cast<std::ptrdiff_t>(to));
        };
        CAPTURE(q.name);
        CHECK(most(28800, 38400) > most(4800, 9600));
    }
}

TEST_CASE("InstrumentModels 37-7d core reedPipe: a firmer lip is darker and softer, a looser one brighter and louder")
{
    for (const auto& [name, key] : {std::pair{"clarinet", 60}, std::pair{"alto_saxophone", 57}, std::pair{"bassoon", 40}})
    {
        const std::string which = name;
        CAPTURE(which);
        const std::vector<float> plain = play(name, job(key, 0.5, -7)), firm = play(name, with(job(key, 0.5, -7), wood::kLaneLip, {{0, 1.0}})),
                                 loose = play(name, with(job(key, 0.5, -7), wood::kLaneLip, {{0, -1.0}}));
        CHECK(centroid(firm, key) < 0.97 * centroid(plain, key));
        CHECK(centroid(loose, key) > 1.02 * centroid(plain, key));
        CHECK(db(firm, 0.3, 0.5) < db(plain, 0.3, 0.5));
        CHECK(db(loose, 0.3, 0.5) > db(plain, 0.3, 0.5));
        CHECK(std::abs(cents(firm, key) - cents(plain, key)) < 30.0);
        CHECK(std::abs(cents(loose, key) - cents(plain, key)) < 30.0);
    }
}

TEST_CASE("InstrumentModels 37-7d core reedPipe: the soft attack starts at p and grows (RO21 a)")
{
    const std::string name = "clarinet";
    const std::vector<float> hard = play(name, job(60)), soft = play(name, with(job(60), wood::kLaneSoft, {{0, 1.0}}));
    CHECK(db(soft, 0.01, 0.04) < db(hard, 0.01, 0.04) - 3.0);
    CHECK(std::abs(db(soft, 0.3, 0.5) - db(hard, 0.3, 0.5)) < 0.1);
    CHECK(std::abs(cents(soft, 60) - cents(hard, 60)) < 1.0);
    // at pp there is nothing to grow
    CHECK(play(name, with(job(60, 0.2, -20), wood::kLaneSoft, {{0, 1.0}})) == play(name, job(60, 0.2, -20)));

    wood::ReedPipePerformance p = reedpipe::performance(name);
    CHECK_FALSE(wood::strokeFrom(job(60), p).soft);
    p.soft = 1;
    CHECK(wood::strokeFrom(job(60), p).soft);
    CHECK_FALSE(wood::strokeFrom(with(job(60), wood::kLaneSoft, {{0, 0.0}}), p).soft);
    CHECK(wood::strokeFrom(with(job(60), wood::kLaneSoft, {{100, 0.0}}), p).soft);  // the switch holds from its first point on
}

TEST_CASE("InstrumentModels 37-7e core reedPipe: fluctuation and breath noise only with a seed, every seed its own tone")
{
    const std::string name = "clarinet";
    const CoreType& t = wood::coreType();
    const wood::ReedPipePerformance p = reedpipe::performance(name);
    REQUIRE(t.randomPerOccurrenceFrom);
    CHECK(t.randomPerOccurrenceFrom(wood::valuesFrom(p)));
    int breath = 0;
    for (const ParameterSpec& a : t.table.values)
        if (a.group == "Breath")
        {
            CAPTURE(a.name);
            ++breath;
            CHECK_FALSE(a.inFingerprint);  // the tuner tunes without randomness
            CHECK(a.definesSound);
            CHECK(a.evidenceLevel == EvidenceLevel::Measured);
        }
    CHECK(breath == 14);

    // without a seed the tone of a core without these values, sample by sample
    wood::ReedPipePerformance still = p;
    still.pitchSpreadCent = still.strengthSpread = still.jetNoise = {};
    CHECK_FALSE(t.randomPerOccurrenceFrom(wood::valuesFrom(still)));
    const wood::ReedPipeCore stillCore(still);
    ToneJob j = job(60, 0.5, -7);
    std::vector<float> stillTone;
    stillCore.compute(j, stillTone);
    const std::vector<float> plain = play(name, j);
    CHECK(plain == stillTone);

    const auto seeded = [&](std::uint32_t seed) {
        ToneJob s = j;
        s.seed = seed;
        return play(name, s);
    };
    const std::vector<float> one = seeded(1);
    CHECK(one != plain);
    CHECK(one == seeded(1));
    CHECK(one != seeded(2));
    CHECK(std::abs(cents(one, 60) - cents(plain, 60)) < 15.0);
    CHECK(std::abs(db(one, 0.3, 0.5) - db(plain, 0.3, 0.5)) < 3.0);
    // a core without the values does not listen to the seed
    j.seed = 1;
    stillCore.compute(j, stillTone);
    CHECK(stillTone == plain);
}

TEST_CASE("InstrumentModels 37-7d core reedPipe: the end of a note, silent keys")
{
    ToneJob j = job(60, 0.3);
    const Frames tail = core("clarinet").tail(j, 10 * kRate);
    const double release = valueAtNote(reedpipe::performance("clarinet").tail, 60, Scale::Linear);
    CHECK(std::abs(static_cast<double>(tail) - release * kRate) <= 1.0);
    j.frames += tail;
    const std::vector<float> tone = play("clarinet", j);
    CHECK(db(tone, 0.3 + release - 0.01, 0.3 + release) < db(tone, 0.2, 0.3) - 50.0);

    const auto silent = [](const std::vector<float>& x) { return std::all_of(x.begin(), x.end(), [](float v) { return v == 0.0f; }); };
    CHECK(silent(play("clarinet", job(49, 0.05))));
    CHECK_FALSE(silent(play("clarinet", job(84, 0.05))));  // the third register (RO32 a)
    CHECK(silent(play("clarinet", job(85, 0.05))));
    std::vector<float> untuned;
    wood::ReedPipeCore(wood::presets().front().performance).compute(job(60, 0.05), untuned);
    CHECK(untuned.size() == 2400);
    CHECK(silent(untuned));
}

TEST_CASE("InstrumentModels 37-8a core reedPipe: bound notes are one tone, legato and soft tongue")
{
    /// Keys one after the other, half a second each, the later ones bound by `slur`.
    const auto chain = [](std::vector<int> keys, Slur slur) {
        const Frames length = kRate / 2;
        ToneJob j = job(keys.front());
        for (std::size_t k = 1; k < keys.size(); ++k)
        {
            ChainNote n = j.notes.front();
            n.start = j.notes.front().start + static_cast<Frames>(k) * length, n.end = n.start + length;
            n.note = keys[k], n.hz = keyHz(keys[k]), n.slur = slur;
            j.notes.push_back(n);
        }
        j.frames = static_cast<Frames>(keys.size()) * length;
        return j;
    };
    CHECK(wood::coreType().info.computePath == ComputePath::Chain);
    for (const char* name : kNames)
    {
        CAPTURE(std::string(name));
        const int key = std::string(name) == "bassoon" ? 48 : 62;
        const std::vector<float> plain = play(name, job(key)), legato = play(name, chain({key, key + 2}, Slur::Legato)), soft = play(name, chain({key, key + 2}, Slur::Soft));
        CHECK(std::abs(cents(legato, key + 2)) < 6.0);
        CHECK(std::abs(cents(soft, key + 2)) < 6.0);
        // the first note does not know of the second one until it comes
        bool same = true;
        for (std::size_t i = 0; i < static_cast<std::size_t>(0.45 * kRate); ++i) same = same && std::abs(legato[i] - plain[i]) < 1e-9 && std::abs(soft[i] - plain[i]) < 1e-9;
        CHECK(same);
        // the change adds nothing on top of the louder note, and the tongue interrupts more than the fingers
        const auto extreme = [&](const std::vector<float>& x, bool least) {
            double e = least ? 1e9 : -1e9;
            for (double t = 0.46; t < 0.56; t += 0.002) e = least ? std::min(e, db(x, t, t + 0.012)) : std::max(e, db(x, t, t + 0.012));
            return e;
        };
        const double louder = std::max(db(legato, 0.3, 0.45), db(legato, 0.8, 0.95));
        CHECK(extreme(legato, false) < louder + 3.0);
        CHECK(extreme(soft, true) < extreme(legato, true) - 3.0);
    }
    // four notes, the last one back at the first: same pitch and level
    const std::vector<float> round = play("clarinet", chain({60, 64, 67, 60}, Slur::Legato));
    CHECK(std::abs(cents(round, 60)) < 6.0);
    CHECK(std::abs(db(round, 1.8, 1.98) - db(round, 0.3, 0.48)) < 0.3);
    // the note without a fingering ends the chain
    const std::vector<float> ends = play("clarinet", chain({60, 30}, Slur::Legato));
    CHECK(db(ends, 0.8, 0.98) < db(ends, 0.3, 0.48) - 60.0);
    // a note bound at another level sounds at its own
    ToneJob quieter = chain({60, 62}, Slur::Legato);
    quieter.notes.back().velocityLevel = -14;
    CHECK(db(play("clarinet", quieter), 0.8, 0.98) < db(play("clarinet", chain({60, 62}, Slur::Legato)), 0.8, 0.98) - 7.0);
}

TEST_CASE("InstrumentModels 37-8b core reedPipe: slide, fall, doit, bend and trill reach their pitch")
{
    const auto after = [](ToneJob j, int key, double seconds, Slur slur) {
        ChainNote n = j.notes.front();
        n.start = j.notes.back().end, n.end = n.start + static_cast<Frames>(seconds * kRate);
        n.note = key, n.hz = keyHz(key), n.slur = slur, n.endGesture = EndGesture::None, n.trill = {};
        j.notes.push_back(n), j.frames = n.end;
        return j;
    };
    /// The first `seconds` of a tone, so that its end can be measured.
    const auto until = [](std::vector<float> x, double seconds) {
        x.resize(static_cast<std::size_t>(seconds * kRate));
        return x;
    };
    // the slide arrives at the start of the note: half of the way is gone in the middle of its time
    const std::vector<float> slide = play("clarinet", after(job(60, 1.0), 67, 0.5, Slur::Slide));
    CHECK(std::abs(cents(slide, 67)) < 6.0);
    CHECK(std::abs(cents(until(slide, 0.4), 60)) < 6.0);
    // the oboe runs through the keys, the clarinet glides between them
    CHECK(reedpipe::performance("clarinet").slideSmooth == 1.0);
    CHECK(reedpipe::performance("oboe").slideSmooth == 0.0);
    CHECK(std::abs(cents(play("oboe", after(job(62, 1.0), 69, 0.5, Slur::Slide)), 69)) < 6.0);

    // the gesture belongs to the end of the note: before it nothing changes
    const std::vector<float> plain = play("alto_saxophone", job(62, 0.8));
    for (const EndGesture e : {EndGesture::Fall, EndGesture::Doit})
    {
        ToneJob j = job(62, 0.8);
        j.notes.front().endGesture = e;
        const std::vector<float> x = play("alto_saxophone", j);
        bool same = true;
        for (std::size_t i = 0; i < static_cast<std::size_t>(0.5 * kRate); ++i) same = same && std::abs(x[i] - plain[i]) < 1e-3;  // a faster note reads through another filter
        CHECK(same);
        // close to the end the pitch is on its way to five semitones: the lag at which the last 12 ms look most like those before
        const std::size_t n = kRate * 12 / 1000, from = static_cast<std::size_t>(0.8 * kRate) - n;
        double best = -1.0, lag = 1.0;
        for (std::size_t d = static_cast<std::size_t>(kRate / keyHz(69)); d <= static_cast<std::size_t>(kRate / keyHz(55)); ++d)
        {
            double both = 0.0, one = 1e-30, other = 1e-30;
            for (std::size_t i = from; i < from + n; ++i) both += static_cast<double>(x[i]) * x[i - d], one += static_cast<double>(x[i]) * x[i], other += static_cast<double>(x[i - d]) * x[i - d];
            if (const double r = both / std::sqrt(one * other); r > best) best = r, lag = static_cast<double>(d);
        }
        const double cent = 1200.0 * std::log2(kRate / lag / keyHz(62));
        CAPTURE(cent);
        CHECK((e == EndGesture::Fall ? cent < -200.0 && cent > -600.0 : cent > 200.0 && cent < 600.0));
    }
    for (const double cent : {-400.0, 300.0})
        CHECK(std::abs(cents(play("tenor_saxophone", with(job(56, 0.8), lane::kPitch, {{kRate / 5, 0.0}, {2 * kRate / 5, cent}})), 56) - cent) < 6.0);

    // a trill of two turns per second: main note, upper note, back at the end
    ToneJob j = job(65, 2.2);
    j.notes.front().trill = {2, 2.0, 0.4};
    const std::vector<float> trill = play("clarinet", j);
    CHECK(std::abs(cents(until(trill, 0.39), 65)) < 6.0);
    CHECK(std::abs(cents(until(trill, 0.64), 67)) < 10.0);
    CHECK(std::abs(cents(until(trill, 0.89), 65)) < 10.0);
    CHECK(std::abs(cents(trill, 65)) < 6.0);
    // no room for a turn, no fingering for the upper note: the note itself
    ToneJob brief = job(65, 0.3);
    brief.notes.front().trill = {2, 2.0, 0.0};
    CHECK(play("clarinet", brief) == play("clarinet", job(65, 0.3)));
    const int top = reedpipe::performance("clarinet").noteMax;
    ToneJob high = job(top);
    high.notes.front().trill = {1, 5.0, 0.0};
    CHECK(play("clarinet", high) == play("clarinet", job(top)));

    ToneJob wrong = job(65);
    CHECK(checkJob(wrong).empty());
    wrong.notes.front().trill = {5, 5.0, 0.0};
    CHECK_FALSE(checkJob(wrong).empty());
    wrong.notes.front().trill = {1, 0.0, 0.0};
    CHECK_FALSE(checkJob(wrong).empty());
}

TEST_CASE("InstrumentModels 37-8d core reedPipe: the air flow follows the strength of the note, and the note does not read it")
{
    const CoreType& type = wood::coreType();
    CHECK(type.info.breathLine == wood::kLaneBreath);
    for (const std::string name : {"clarinet", "alto_saxophone", "oboe", "bassoon"})
    {
        CAPTURE(name);
        const Values w = reedpipe::values(name);
        const wood::ReedPipePerformance p = wood::performanceFrom(w);
        const FlowLaw law = type.flowLawFrom(w);
        REQUIRE(law);
        const int key = p.instrument.fingerings[8].key;
        const auto at = [&](const Curve& c) { return valueAtNote(c, key, Scale::Logarithmic); };
        const double pp = at(p.airFlowPp), mf = at(p.airFlowMf), ff = at(p.airFlowFf);
        CHECK(law(key, 0.0, 1.0, 1.0) == doctest::Approx(ff));
        CHECK(law(key, 0.0, 2.0, 1.0) == doctest::Approx(ff));  // no louder than ff
        CHECK(law(key, -90.0, 1.0, 1.0) == doctest::Approx(pp));
        CHECK(law(key, 0.0, 0.0, 1.0) == doctest::Approx(pp));
        CHECK(wood::airFlowAt(p, key, 0.5) == doctest::Approx(mf));
        CHECK(wood::airFlowAt(p, key, 0.25) == doctest::Approx(std::sqrt(pp * mf)));
        // factor and scale act on the level: half the line is 12 dB, and a level written at half scale means twice as much
        CHECK(law(key, 0.0, 0.5, 1.0) == doctest::Approx(law(key, 40.0 * std::log10(0.5), 1.0, 1.0)));
        CHECK(law(key, -5.0, 1.0, 0.5) == doctest::Approx(law(key, -10.0, 1.0, 1.0)));
        CHECK(law(key, -10.0, 1.5, 1.0) == doctest::Approx(law(key, -10.0 + 40.0 * std::log10(1.5), 1.0, 1.0)));
        CHECK(law(p.noteMin - 1, 0.0, 1.0, 1.0) == 0.0);

        // the core hands out the flow, and its mean in the held note is what stands in the curve
        ToneJob j = job(key, 0.9);
        std::vector<float> tone, other;
        InnerQuantities inner;
        inner.requested = {std::string(wood::kInnerFlow)};
        core(name).compute(j, tone, &inner);
        REQUIRE(inner.result.size() == 1);
        CHECK(inner.result.front().unit == "m³/s");
        const std::vector<double>& flow = inner.result.front().values;
        REQUIRE(flow.size() == tone.size());
        double mean = 0.0;
        const auto from = static_cast<std::size_t>(0.4 * kRate);
        for (std::size_t i = from; i < flow.size(); ++i) mean += 1000.0 * flow[i] / static_cast<double>(flow.size() - from);
        CHECK(mean == doctest::Approx(ff).epsilon(0.03));

        // ten times the air sounds the same; without the curves there are no lungs
        Values more = w;
        Curve c = std::get<Curve>(*w.find("airFlowFf"));
        for (auto& x : c.points) x.value *= 10.0;
        more.set("airFlowFf", c);
        wood::ReedPipeCore(wood::performanceFrom(more)).compute(j, other);
        CHECK(tone == other);
        more.set("airFlowFf", Curve{});
        CHECK_FALSE(type.flowLawFrom(more));
    }
}

TEST_CASE("InstrumentModels 37-8c core reedPipe: staccato, slap, flutter tongue, growl and subtone")
{
    const auto played = [](const std::string& name, ToneJob j, bool ChainNote::* way) {
        j.notes.front().*way = true;
        return play(name, j);
    };
    /// The amplitude of a component in the last 200 ms.
    const auto component = [](const std::vector<float>& x, double hz) {
        double re = 0.0, im = 0.0;
        constexpr std::size_t kWindow = 9600;
        for (std::size_t i = 0; i < kWindow; ++i)
        {
            const double t = static_cast<double>(i) / kWindow, v = x[x.size() - kWindow + i] * (0.5 - 0.5 * std::cos(6.283185307179586 * t));
            re += v * std::cos(6.283185307179586 * hz * static_cast<double>(i) / kRate), im += v * std::sin(6.283185307179586 * hz * static_cast<double>(i) / kRate);
        }
        return std::hypot(re, im);
    };
    for (const std::string name : {"clarinet", "alto_saxophone", "oboe", "bassoon"})
    {
        CAPTURE(name);
        const int key = name == "bassoon" ? 48 : 64;
        const std::vector<float> plain = play(name, job(key, 0.8));

        // staccato: the note itself, then the tongue stops it; a long note after 0.2 s, a short one at half its length
        const std::vector<float> brief = played(name, job(key, 0.8), &ChainNote::staccato);
        CHECK(std::equal(brief.begin(), brief.begin() + kRate / 5 - 200, plain.begin()));
        CHECK(db(brief, 0.4, 0.5) < db(plain, 0.4, 0.5) - 30.0);
        const std::vector<float> shorter = played(name, job(key, 0.24), &ChainNote::staccato);
        CHECK(db(shorter, 0.18, 0.22) < db(shorter, 0.08, 0.12) - 6.0);

        // the slap is there at once, then the note goes on as without it
        const std::vector<float> slap = played(name, job(key, 0.8), &ChainNote::slap);
        CHECK(db(slap, 0.0, 0.006) > db(plain, 0.0, 0.006) + 3.0);
        CHECK(std::abs(db(slap, 0.6, 0.8) - db(plain, 0.6, 0.8)) < 0.2);

        // flutter: within a turn (36 ms) the level swings, the pitch stays
        const std::vector<float> flutter = played(name, job(key, 0.8), &ChainNote::flutter);
        const auto swing = [&](const std::vector<float>& x) {
            double low = 1e9, high = -1e9;
            for (double t = 0.5; t < 0.7; t += 0.003) low = std::min(low, db(x, t, t + 2.0 / keyHz(key))), high = std::max(high, db(x, t, t + 2.0 / keyHz(key)));
            return high - low;
        };
        CAPTURE(swing(flutter));
        CHECK(swing(flutter) > 2.0);
        CHECK(swing(plain) < 0.5);
        CHECK(component(flutter, keyHz(key)) > 0.2 * component(plain, keyHz(key)));

        // growl: the voice an octave below stands between the partials
        const std::vector<float> growl = played(name, job(key, 0.8), &ChainNote::growl);
        const double half = 0.5 * keyHz(key);
        CHECK(component(growl, half) + component(growl, 3.0 * half) > 30.0 * (component(plain, half) + component(plain, 3.0 * half)));

        // subtone: softer and darker
        const std::vector<float> subtone = played(name, job(key, 0.8), &ChainNote::subtone);
        CHECK(db(subtone, 0.6, 0.8) < db(plain, 0.6, 0.8) - 4.0);
        CHECK(centroid(subtone, key) < 0.95 * centroid(plain, key));
        CHECK(std::abs(cents(subtone, key)) < 25.0);
    }

    // only the slap: the reed snaps back, nobody blows
    wood::ReedPipePerformance quiet = reedpipe::performance("clarinet");
    quiet.slapBlowing = 0.0;
    ToneJob j = job(64, 0.8);
    j.notes.front().slap = true;
    std::vector<float> only;
    wood::ReedPipeCore(quiet).compute(j, only);
    CHECK(db(only, 0.0, 0.01) > -40.0);
    CHECK(db(only, 0.6, 0.8) < db(only, 0.0, 0.01) - 60.0);

    // every note of a chain has its own way: the first one stays as it was, the second one growls, and the tongue stops it
    ToneJob pair = job(62, 0.4);
    ChainNote n = pair.notes.front();
    n.start = n.end, n.end = 2 * n.start, n.note = 64, n.hz = keyHz(64), n.slur = Slur::Legato;
    pair.notes.push_back(n), pair.frames = n.end;
    const std::vector<float> without = play("alto_saxophone", pair);
    pair.notes.back().growl = pair.notes.back().staccato = true;
    const std::vector<float> with = play("alto_saxophone", pair);
    CHECK(std::equal(with.begin(), with.begin() + n.start - 200, without.begin()));
    CHECK(db(with, 0.75, 0.8) < db(without, 0.75, 0.8) - 30.0);

    // the values are the player's: not in the fingerprint of the tuning, adjustable
    int values = 0;
    for (const ParameterSpec& a : wood::coreType().table.values)
        if (a.group == "Tongue and sound") values += !a.inFingerprint && a.adjustable ? 1 : 100;
    CHECK(values == 14);
}
