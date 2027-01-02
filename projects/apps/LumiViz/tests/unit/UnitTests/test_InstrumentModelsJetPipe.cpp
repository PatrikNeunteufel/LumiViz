/**
 ****************************************************************************************
 * @file   test_InstrumentModelsJetPipe.cpp
 * @brief  Stage 38-7: the core `jetPipe` (`InstrumentModels/woodwind/JetPipeCore`) — table, presets, what every lane does to the tone;
 *         docs/modellierung/luftstrahl-rohr/2027-01-01_S331_kern_jetpipe.md
 *
 * @author Patrik Neunteufel
 * @date   January 2027
 *
 * @details
 * Without a Qt application, without sound. The instruments play with their tuned curves (`JetPipeTuned.hpp`, 38-7e); every key at every strength is
 * measured by `test_InstrumentMeasureJetPipe.cpp`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/woodwind/JetPipeCore.hpp"
#include "JetPipeTuned.hpp"
#include "PeriodicTone.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
namespace jet = lumi::core_models::woodwind::jet;

namespace
{

constexpr int kRate = 48000;

/// The cores of the instruments, each built once: its tubes take the most time.
const jet::JetPipeCore& core(const std::string& name)
{
    static std::map<std::string, std::unique_ptr<const jet::JetPipeCore>> all;
    std::unique_ptr<const jet::JetPipeCore>& c = all[name];
    if (c == nullptr) c = std::make_unique<const jet::JetPipeCore>(jetpipe::performance(name));
    return *c;
}

double keyHz(int key) { return 440.0 * std::exp2((key - 69) / 12.0); }

ToneJob job(int key, double seconds = 0.8, int level = 0, int rate = kRate)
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

bool silent(const std::vector<float>& x)
{
    return std::all_of(x.begin(), x.end(), [](float v) { return v == 0.0f; });
}

}  // namespace

TEST_CASE("InstrumentModels 38-7c core jetPipe: table, factory, presets, values there and back")
{
    const CoreType& t = jet::coreType();
    const std::vector<std::string> errors = checkTable(t.table);
    CHECK_MESSAGE(errors.empty(), (errors.empty() ? std::string() : errors.front()));
    REQUIRE(cores().type(jet::kCoreName) != nullptr);
    CHECK(t.table.title == "Jet pipe");
    CHECK(t.info.breathLine == jet::kLaneBreath);
    CHECK(t.info.continuousExcitation);

    std::vector<std::string> names;
    for (const jet::Preset& p : jet::presets())
    {
        CAPTURE(p.name);
        names.push_back(p.name);
        // not tuned: every tuned value is missing and nothing else is wrong
        Values untuned = jet::valuesOf(p);
        const auto tuned = std::count_if(t.table.values.begin(), t.table.values.end(), [](const ParameterSpec& a) { return a.tuned; });
        CHECK(static_cast<std::ptrdiff_t>(sanitizeValues(t.table, untuned).size()) == tuned);

        Values w = jet::valuesFrom(jetpipe::performance(p.name));
        const Values before = w;
        const std::vector<std::string> wrong = sanitizeValues(t.table, w);
        CHECK_MESSAGE(wrong.empty(), (wrong.empty() ? std::string() : wrong.front()));
        CHECK(w == before);
        CHECK(jet::valuesFrom(jet::performanceFrom(w)) == w);

        const std::vector<PlayableKey> keys = playableKeys(t, w);
        CHECK(keys.size() == p.performance.instrument.fingerings.size());
        CHECK(keys.front().note == p.performance.noteMin);
        CHECK(keys.back().note == p.performance.noteMax);
    }
    CHECK(names == std::vector<std::string>(std::begin(jetpipe::kNames), std::end(jetpipe::kNames)));
}

TEST_CASE("InstrumentModels 38-7c core jetPipe: the values carry everything the tone needs")
{
    // the flute: mouth hole, cork, lips; the shakuhachi: also a half open hole with its own radius; the organ: the scale
    for (const auto& [name, key] : {std::pair{"flute", 62}, std::pair{"shakuhachi", 64}, std::pair{"pipe_organ", 60}})
    {
        CAPTURE(std::string(name));
        const std::shared_ptr<const ToneCore> fromValues = jet::coreType().create(jet::valuesFrom(jetpipe::performance(name)));
        std::vector<float> tone;
        fromValues->compute(job(key, 0.2), tone);
        CHECK(tone == play(name, job(key, 0.2)));
    }
}

TEST_CASE("InstrumentModels 38-7c core jetPipe: every instrument plays low and high, at every rate alike")
{
    const int keys[][2] = {{62, 86}, {57, 79}, {65, 81}, {55, 84}};
    for (std::size_t i = 0; i < std::size(jetpipe::kNames); ++i)
        for (const int key : keys[i])
        {
            const std::string name = jetpipe::kNames[i];
            CAPTURE(name);
            CAPTURE(key);
            const std::vector<float> at48 = play(name, job(key)), at44 = play(name, job(key, 0.8, 0, 44100)), at96 = play(name, job(key, 0.8, 0, 96000));
            CHECK(std::abs(cents(at48, key)) < 3.0);
            CHECK(std::abs(cents(at44, key, 44100) - cents(at48, key)) < 0.5);
            CHECK(std::abs(db(at44, 0.6, 0.8, 44100) - db(at48, 0.6, 0.8)) < 0.05);
            CHECK(std::abs(cents(at96, key, 96000) - cents(at48, key)) < 0.5);
            CHECK(std::abs(db(at96, 0.6, 0.8, 96000) - db(at48, 0.6, 0.8)) < 0.05);
        }
}

TEST_CASE("InstrumentModels 38-9a core jetPipe: a note speaks from its start, a sixteenth is heard (FL45 a)")
{
    const int keys[][3] = {{60, 72, 96}, {55, 67, 88}, {62, 71, 86}, {48, 60, 84}};
    for (std::size_t i = 0; i < std::size(jetpipe::kNames); ++i)
        for (const int key : keys[i])
        {
            const std::string name = jetpipe::kNames[i];
            CAPTURE(name);
            CAPTURE(key);
            // level 16 as in most loops; without the push of the tongue the flute stayed 11 to 55 dB below at 120 ms
            const std::vector<float> held = play(name, job(key, 0.8, 16)), brief = play(name, job(key, 0.12, 16));
            const double level = db(held, 0.6, 0.8);
            CHECK(db(held, 0.03, 0.05) > level - 30.0);
            CHECK(db(brief, 0.0, 0.12) > level - 12.0);
        }
}

TEST_CASE("InstrumentModels 38-7c core jetPipe: pitch and vibrato in cents")
{
    const double plain = cents(play("flute", job(69)), 69);
    for (const double cent : {200.0, -700.0})
    {
        CAPTURE(cent);
        CHECK(std::abs(cents(play("flute", with(job(69), lane::kPitch, {{0, cent}})), 69) - plain - cent) < 0.5);
    }
    // a slide of the lane arrives where a fixed one is
    CHECK(std::abs(cents(play("flute", with(job(69), lane::kPitch, {{0, 0.0}, {4800, 200.0}})), 69) - plain - 200.0) < 0.5);
    // the tuning of the app
    ToneJob low = job(69);
    low.notes.front().hz *= 415.0 / 440.0;
    CHECK(std::abs(cents(play("flute", low), 69) - plain - 1200.0 * std::log2(415.0 / 440.0)) < 0.5);

    // vibrato: a slow one, so that the end of the note lies on its crest and in its trough
    ToneJob slow = with(job(69, 0.31), lane::kVibrato, {{0, 17.0}});
    slow.vibratoRate = 1.0;
    const double brief = cents(play("flute", job(69, 0.31)), 69);
    CHECK(std::abs(cents(play("flute", slow), 69) - brief - 16.6) < 3.0);
    slow.vibratoPhase = 3.14159265358979;
    CHECK(std::abs(cents(play("flute", slow), 69) - brief + 16.6) < 3.0);
}

TEST_CASE("InstrumentModels 38-7c core jetPipe: level, expression and breath are one strength")
{
    const std::string name = "flute";
    constexpr int kKey = 69;
    const std::vector<float> ff = play(name, job(kKey)), soft = play(name, job(kKey, 0.8, -7));
    const double part = std::pow(10.0, -7.0 / 40.0);  // −7 dB on the level
    CHECK(db(soft, 0.6, 0.8) < db(ff, 0.6, 0.8) - 4.0);
    const auto same = [&](const std::vector<float>& x) {
        double most = 0.0;
        for (std::size_t i = 0; i < x.size(); ++i) most = std::max(most, std::abs(static_cast<double>(x[i]) - soft[i]));
        return most;
    };
    CHECK(same(play(name, with(job(kKey), lane::kExpression, {{0, part}}))) < 1e-6);
    CHECK(same(play(name, with(job(kKey), jet::kLaneBreath, {{0, part}}))) < 1e-6);
    // breath above 1 pushes up to ff, not further
    CHECK(play(name, with(job(kKey, 0.8, -7), jet::kLaneBreath, {{0, 2.0}})) == ff);
    // below pp the level alone: the same tone, 2 dB softer
    REQUIRE(valueAtNote(jetpipe::performance(name).dynamicsDb, kKey, Scale::Linear) < 22.0);
    CHECK(db(play(name, job(kKey, 0.8, -26)), 0.6, 0.8) - db(play(name, job(kKey, 0.8, -24)), 0.6, 0.8) == doctest::Approx(-2.0).epsilon(1e-4));

    // a crescendo: what is blown grows with it, and it ends where ff is
    ToneJob crescendo = with(job(kKey, 1.0), lane::kExpression, {{0, std::pow(10.0, -10.0 / 40.0)}, {24000, 1.0}});
    InnerQuantities inner{{std::string(jet::kInnerMouth), std::string(jet::kInnerJet), std::string(jet::kInnerFlow)}, {}};
    std::vector<float> tone;
    core(name).compute(crescendo, tone, &inner);
    CHECK(std::abs(db(tone, 0.8, 1.0) - db(play(name, job(kKey, 1.0)), 0.8, 1.0)) < 0.1);
    REQUIRE(inner.result.size() == 3);
    for (const InnerQuantity& q : inner.result) REQUIRE(q.values.size() == tone.size());
    CHECK(inner.result[2].values[40000] > 1.3 * inner.result[2].values[9600]);
}

TEST_CASE("InstrumentModels 38-7c core jetPipe: firmer lips are softer, looser ones louder; an organ pipe has none")
{
    for (const auto& [name, key] : {std::pair{"flute", 67}, std::pair{"alto_flute", 62}, std::pair{"shakuhachi", 69}})
    {
        CAPTURE(std::string(name));
        const std::vector<float> plain = play(name, job(key, 0.8, -4)), firm = play(name, with(job(key, 0.8, -4), jet::kLaneLip, {{0, 1.0}})),
                                 loose = play(name, with(job(key, 0.8, -4), jet::kLaneLip, {{0, -1.0}}));
        CHECK(db(firm, 0.6, 0.8) < db(plain, 0.6, 0.8) - 0.5);
        CHECK(db(loose, 0.6, 0.8) > db(plain, 0.6, 0.8) + 0.5);
        CHECK(std::abs(cents(firm, key) - cents(plain, key)) < 30.0);
        CHECK(std::abs(cents(loose, key) - cents(plain, key)) < 30.0);
    }
    CHECK(play("pipe_organ", with(job(60), jet::kLaneLip, {{0, 1.0}})) == play("pipe_organ", job(60)));
}

TEST_CASE("InstrumentModels 38-7c core jetPipe: an organ pipe has one timbre, its level alone follows the velocity")
{
    const std::vector<float> loud = play("pipe_organ", job(60)), soft = play("pipe_organ", job(60, 0.8, -12));
    const double factor = std::pow(10.0, -12.0 / 20.0);
    double most = 0.0;
    for (std::size_t i = 0; i < loud.size(); ++i) most = std::max(most, std::abs(soft[i] - factor * loud[i]));
    CHECK(most < 1e-6);
}

TEST_CASE("InstrumentModels 38-7d core jetPipe: fluctuation and breath noise only with a seed, every seed its own tone")
{
    const CoreType& t = jet::coreType();
    int breath = 0;
    for (const ParameterSpec& a : t.table.values)
        if (a.group == "Breath")
        {
            CAPTURE(a.name);
            ++breath;
            CHECK(a.inFingerprint);  // whether a key keeps its register depends on them
            CHECK(a.definesSound);
            CHECK(a.evidenceLevel == EvidenceLevel::Measured);
        }
    CHECK(breath == 12);
    for (const auto& [name, key] : {std::pair{"flute", 69}, std::pair{"alto_flute", 64}, std::pair{"shakuhachi", 69}, std::pair{"pipe_organ", 60}})
    {
        CAPTURE(std::string(name));
        const wood::JetPipePerformance p = jetpipe::performance(name);
        REQUIRE(t.randomPerOccurrenceFrom);
        CHECK(t.randomPerOccurrenceFrom(jet::valuesFrom(p)));
        // without a seed the tone of a core without these values, sample by sample
        wood::JetPipePerformance still = p;
        still.pitchSpreadCent = still.strengthSpread = {};
        still.pressureSpread = still.levelSpreadDb = still.jetNoise = 0.0;
        CHECK_FALSE(t.randomPerOccurrenceFrom(jet::valuesFrom(still)));
        const jet::JetPipeCore stillCore(still);
        ToneJob j = job(key, 0.8, -4);
        std::vector<float> stillTone;
        stillCore.compute(j, stillTone);
        const std::vector<float> plain = play(name, j);
        CHECK(plain == stillTone);

        const auto seeded = [&, which = std::string(name)](std::uint32_t seed) {
            ToneJob s = j;
            s.seed = seed;
            return play(which, s);
        };
        const std::vector<float> one = seeded(1);
        CHECK(one != plain);
        CHECK(one == seeded(1));
        CHECK(one != seeded(2));
        CHECK(std::abs(cents(one, key) - cents(plain, key)) < 25.0);
        CHECK(std::abs(db(one, 0.6, 0.8) - db(plain, 0.6, 0.8)) < 5.0);
        // a core without the values does not listen to the seed
        j.seed = 1;
        stillCore.compute(j, stillTone);
        CHECK(stillTone == plain);
    }
}

TEST_CASE("InstrumentModels 38-7c core jetPipe: the end of a note, silent keys")
{
    ToneJob j = job(69, 0.6);
    const Frames tail = core("flute").tail(j, 10 * kRate);
    const double release = valueAtNote(jetpipe::performance("flute").tail, 69, Scale::Linear);
    CHECK(std::abs(static_cast<double>(tail) - release * kRate) <= 1.0);
    j.frames += tail;
    const std::vector<float> tone = play("flute", j);
    CHECK(db(tone, 0.6 + release - 0.01, 0.6 + release) < db(tone, 0.5, 0.6) - 50.0);

    CHECK(silent(play("flute", job(59, 0.05))));
    CHECK_FALSE(silent(play("flute", job(96, 0.1))));
    CHECK(silent(play("flute", job(97, 0.05))));
    std::vector<float> untuned;
    jet::JetPipeCore(jet::presets().front().performance).compute(job(69, 0.05), untuned);
    CHECK(untuned.size() == 2400);
    CHECK(silent(untuned));
}

TEST_CASE("InstrumentModels 38-7c core jetPipe: the air flow follows the strength of the note; an organ does not breathe")
{
    const CoreType& type = jet::coreType();
    for (const std::string name : {"flute", "alto_flute", "shakuhachi"})
    {
        CAPTURE(name);
        const Values w = jetpipe::values(name);
        const wood::JetPipePerformance p = jet::performanceFrom(w);
        const FlowLaw law = type.flowLawFrom(w);
        REQUIRE(law);
        const int key = p.instrument.fingerings[8].key;
        const double pp = wood::airFlowAt(p, key, 0.0), ff = wood::airFlowAt(p, key, 1.0);
        CHECK(ff > pp);
        CHECK(ff < 1.5);  // l/s, what a player can give for a few seconds
        CHECK(law(key, 0.0, 1.0, 1.0) == doctest::Approx(ff));
        CHECK(law(key, 0.0, 2.0, 1.0) == doctest::Approx(ff));  // no louder than ff
        CHECK(law(key, -90.0, 1.0, 1.0) == doctest::Approx(pp));
        CHECK(law(key, 0.0, 0.0, 1.0) == doctest::Approx(pp));
        // factor and scale act on the level: half the line is 12 dB, and a level written at half scale means twice as much
        CHECK(law(key, 0.0, 0.5, 1.0) == doctest::Approx(law(key, 40.0 * std::log10(0.5), 1.0, 1.0)));
        CHECK(law(key, -5.0, 1.0, 0.5) == doctest::Approx(law(key, -10.0, 1.0, 1.0)));
        CHECK(law(p.noteMin - 1, 0.0, 1.0, 1.0) == 0.0);

        // the core hands out the flow, and its mean in the held note is what the law says
        ToneJob j = job(key, 0.9);
        std::vector<float> tone;
        InnerQuantities inner;
        inner.requested = {std::string(jet::kInnerFlow)};
        core(name).compute(j, tone, &inner);
        REQUIRE(inner.result.size() == 1);
        CHECK(inner.result.front().unit == "m³/s");
        const std::vector<double>& flow = inner.result.front().values;
        REQUIRE(flow.size() == tone.size());
        double mean = 0.0;
        const auto from = static_cast<std::size_t>(0.5 * kRate), to = static_cast<std::size_t>(0.85 * kRate);
        for (std::size_t i = from; i < to; ++i) mean += 1000.0 * flow[i] / static_cast<double>(to - from);
        CHECK(mean == doctest::Approx(ff).epsilon(0.01));
    }
    CHECK_FALSE(type.flowLawFrom(jetpipe::values("pipe_organ")));
    CHECK_FALSE(type.flowLawFrom(jet::valuesOf(jet::presets().front())));  // not tuned
}

// --- 38-8: the ways of playing ---------------------------------------------------------------------------------------------------------

namespace
{

/// `j` and after its last note another one of `seconds`, bound by `slur`.
ToneJob then(ToneJob j, int key, double seconds, Slur slur)
{
    ChainNote n = j.notes.front();
    n.start = j.notes.back().end, n.end = n.start + static_cast<Frames>(seconds * kRate);
    n.note = key, n.hz = keyHz(key), n.slur = slur, n.endGesture = EndGesture::None, n.trill = {};
    j.notes.push_back(n), j.frames = n.end;
    return j;
}

/// The first `seconds` of a tone, so that its end can be measured.
std::vector<float> until(std::vector<float> x, double seconds)
{
    x.resize(static_cast<std::size_t>(seconds * kRate));
    return x;
}

double largestDifference(const std::vector<float>& a, const std::vector<float>& b, std::size_t to)
{
    double most = 0.0;
    for (std::size_t i = 0; i < std::min({a.size(), b.size(), to}); ++i) most = std::max(most, std::abs(static_cast<double>(a[i]) - b[i]));
    return most;
}

const char* const kFlutes[] = {"flute", "alto_flute", "shakuhachi"};

}  // namespace

TEST_CASE("InstrumentModels 38-8a core jetPipe: bound notes are one tone, legato and soft tongue")
{
    CHECK(jet::coreType().info.computePath == ComputePath::Chain);
    for (const char* name : kFlutes)
    {
        CAPTURE(std::string(name));
        const int key = 69;
        const std::vector<float> plain = play(name, job(key, 0.5)), legato = play(name, then(job(key, 0.5), key + 2, 0.5, Slur::Legato)),
                                 soft = play(name, then(job(key, 0.5), key + 2, 0.5, Slur::Soft));
        CHECK(std::abs(cents(legato, key + 2)) < 6.0);
        CHECK(std::abs(cents(soft, key + 2)) < 6.0);
        // the first note does not know of the second one until it comes (the sound outside is a convolution over the whole tone)
        CHECK(largestDifference(plain, legato, static_cast<std::size_t>(0.44 * kRate)) < 1e-5);
        // soft tongue leaves a dip, legato a smaller one
        const auto least = [](const std::vector<float>& x) {
            double e = 1e9;
            for (double t = 0.46; t < 0.56; t += 0.002) e = std::min(e, db(x, t, t + 0.012));
            return e;
        };
        CHECK(least(soft) < least(legato) - 3.0);
    }
    // four notes, the last one back at the first: same pitch and level
    const std::vector<float> round = play("flute", then(then(then(job(69, 0.5), 72, 0.5, Slur::Legato), 76, 0.5, Slur::Legato), 69, 0.6, Slur::Legato));
    CHECK(std::abs(cents(round, 69)) < 6.0);
    CHECK(std::abs(db(round, 1.95, 2.08) - db(play("flute", job(69, 1.0)), 0.8, 0.95)) < 0.5);
    // the note without a fingering ends the chain
    const std::vector<float> ends = play("flute", then(job(69, 0.5), 30, 0.5, Slur::Legato));
    CHECK(db(ends, 0.85, 0.98) < db(ends, 0.3, 0.48) - 50.0);
    // a note bound at another level sounds at its own
    ToneJob quieter = then(job(69, 0.5), 71, 0.5, Slur::Legato);
    const std::vector<float> alike = play("flute", quieter);
    quieter.notes.back().velocityLevel = -7;
    CHECK(db(play("flute", quieter), 0.8, 0.98) < db(alike, 0.8, 0.98) - 4.0);
}

TEST_CASE("InstrumentModels 38-8b core jetPipe: slide, fall, doit and trill reach their pitch")
{
    const std::vector<float> slide = play("flute", then(job(69, 1.0), 76, 0.5, Slur::Slide));
    CHECK(std::abs(cents(slide, 76)) < 6.0);
    CHECK(std::abs(cents(until(slide, 0.4), 69)) < 6.0);

    const std::vector<float> plain = play("flute", job(69, 0.8));
    for (const EndGesture e : {EndGesture::Fall, EndGesture::Doit})
    {
        ToneJob j = job(69, 0.8);
        j.notes.front().endGesture = e;
        const std::vector<float> x = play("flute", j);
        CHECK(largestDifference(x, plain, static_cast<std::size_t>(0.5 * kRate)) < 1e-3);
        // close to the end the pitch is on its way to five semitones: the lag at which the last 12 ms look most like those before
        const std::size_t n = kRate * 12 / 1000, from = static_cast<std::size_t>(0.8 * kRate) - n;
        double best = -1.0, lag = 1.0;
        for (std::size_t d = static_cast<std::size_t>(kRate / keyHz(76)); d <= static_cast<std::size_t>(kRate / keyHz(62)); ++d)
        {
            double both = 0.0, one = 1e-30, other = 1e-30;
            for (std::size_t i = from; i < from + n; ++i) both += static_cast<double>(x[i]) * x[i - d], one += static_cast<double>(x[i]) * x[i], other += static_cast<double>(x[i - d]) * x[i - d];
            if (const double r = both / std::sqrt(one * other); r > best) best = r, lag = static_cast<double>(d);
        }
        const double way = 1200.0 * std::log2(kRate / lag / keyHz(69));
        CAPTURE(way);
        CHECK((e == EndGesture::Fall ? way < -200.0 && way > -600.0 : way > 200.0 && way < 600.0));
    }

    ToneJob j = job(69, 2.2);
    j.notes.front().trill = {2, 2.0, 0.4};
    const std::vector<float> trill = play("flute", j);
    CHECK(std::abs(cents(until(trill, 0.39), 69)) < 6.0);
    CHECK(std::abs(cents(until(trill, 0.64), 71)) < 10.0);
    CHECK(std::abs(cents(until(trill, 0.89), 69)) < 10.0);
    CHECK(std::abs(cents(trill, 69)) < 6.0);
    // no fingering for the upper note: the note itself
    const int top = jetpipe::performance("flute").noteMax;
    ToneJob high = job(top, 0.4);
    high.notes.front().trill = {1, 5.0, 0.0};
    CHECK(play("flute", high) == play("flute", job(top, 0.4)));
}

TEST_CASE("InstrumentModels 38-8c core jetPipe: staccato, flutter tongue, and nothing of what only a reed has")
{
    for (const char* name : kFlutes)
    {
        CAPTURE(std::string(name));
        const wood::JetPipePerformance p = jetpipe::performance(name);
        const std::vector<float> plain = play(name, job(69, 1.0));
        ToneJob j = job(69, 1.0);
        j.notes.front().staccato = true;
        const std::vector<float> brief = play(name, j);
        const double ends = std::min(p.staccatoPart, p.staccatoLongestS);
        CHECK(largestDifference(plain, brief, static_cast<std::size_t>((ends - 0.01) * kRate)) < 1e-5);
        CHECK(db(brief, ends + 0.25, ends + 0.3) < db(plain, 0.5, 0.9) - 30.0);

        j = job(69, 1.0);
        j.notes.front().flutter = true;
        const std::vector<float> flutter = play(name, j);
        CHECK(std::abs(cents(flutter, 69)) < 40.0);
        double most = -200.0, least = 200.0;
        for (double t = 0.6; t < 0.9; t += 0.002) most = std::max(most, db(flutter, t, t + 0.01)), least = std::min(least, db(flutter, t, t + 0.01));
        CHECK(most - least > 1.5);

        for (bool ChainNote::* bit : {&ChainNote::slap, &ChainNote::subtone, &ChainNote::growl})
        {
            j = job(69, 0.3);
            j.notes.front().*bit = true;
            CHECK(play(name, j) == play(name, job(69, 0.3)));
        }
    }
}

TEST_CASE("InstrumentModels 38-8c core jetPipe: the level swings with the vibrato (FL35 a), the same way up as the pitch")
{
    // a slow one: the crest and the trough at the end of the note
    ToneJob slow = with(job(69, 0.8, -4), lane::kVibrato, {{0, 17.0}});
    slow.vibratoRate = 0.3125;  // a quarter turn at the end
    const double plain = db(play("flute", job(69, 0.8, -4)), 0.7, 0.8), crest = db(play("flute", slow), 0.7, 0.8);
    slow.vibratoPhase = 3.14159265358979;
    const double trough = db(play("flute", slow), 0.7, 0.8);
    CHECK(crest > plain + 0.5);
    CHECK(trough < plain - 0.5);
}

TEST_CASE("InstrumentModels 38-8c core jetPipe: the head of the shakuhachi sets the pitch in semitones, lowered it is softer (FL37 a)")
{
    const double ff = db(play("shakuhachi", job(69)), 0.6, 0.8);
    for (const auto& [head, softer] : {std::pair{-2.0, 2.5}, {-1.0, 1.5}, {0.5, -5.0}})
    {
        CAPTURE(head);
        const std::vector<float> x = play("shakuhachi", with(job(69), jet::kLaneHead, {{0, head}}));
        CHECK(std::abs(cents(x, 69) - 100.0 * head) < 15.0);
        CHECK(db(x, 0.6, 0.8) < ff - softer);
    }
    // the others have no head
    CHECK(play("flute", with(job(69, 0.3), jet::kLaneHead, {{0, -2.0}})) == play("flute", job(69, 0.3)));
}

TEST_CASE("InstrumentModels 38-8c core jetPipe: an organ has swell and tremulant for all pipes and nothing for a single one (FL38 a)")
{
    const std::vector<float> plain = play("pipe_organ", job(60));
    ToneJob j = with(with(job(60), lane::kExpression, {{0, 0.3}}), lane::kPitch, {{0, 100.0}});
    j = with(with(j, lane::kVibrato, {{0, 30.0}}), jet::kLaneBreath, {{0, 0.3}});
    j.notes.front().staccato = j.notes.front().flutter = true;
    j.notes.front().trill = {2, 5.0, 0.0};
    j.notes.front().endGesture = EndGesture::Fall;
    CHECK(play("pipe_organ", j) == plain);
    CHECK(play("pipe_organ", with(job(60), jet::kLaneSwell, {{0, 1.0}})) == plain);
    // closed: as much softer as the table says, and duller
    const std::vector<float> closed = play("pipe_organ", with(job(60), jet::kLaneSwell, {{0, 0.0}}));
    const double less = db(closed, 0.6, 0.8) - db(plain, 0.6, 0.8);
    CHECK(less < jetpipe::performance("pipe_organ").swellClosedDb + 0.1);
    CHECK(less > jetpipe::performance("pipe_organ").swellClosedDb - 3.0);
    // the tremulant: two pipes that start at different times swing in the same beat
    const auto levels = [](double startS, double seconds) {
        ToneJob t = with(job(60, seconds), jet::kLaneTremulant, {{0, 1.0}});
        t.startS = startS;
        const std::vector<float> x = play("pipe_organ", t);
        std::vector<double> v;
        for (int k = 0; k < 20; ++k) v.push_back(db(x, 1.0 - startS + 0.02 * k, 1.0 - startS + 0.02 * k + 0.04));
        return v;
    };
    const std::vector<double> first = levels(0.0, 1.5), later = levels(0.37, 1.13);
    CHECK(*std::max_element(first.begin(), first.end()) - *std::min_element(first.begin(), first.end()) > 1.5);
    for (std::size_t k = 0; k < first.size(); ++k) CHECK(std::abs(first[k] - later[k]) < 0.4);
    // the flutes have neither
    CHECK(play("flute", with(with(job(69, 0.3), jet::kLaneSwell, {{0, 0.0}}), jet::kLaneTremulant, {{0, 1.0}})) == play("flute", job(69, 0.3)));
}

TEST_CASE("InstrumentModels 38-8 core jetPipe: what each instrument reads")
{
    const CoreType& t = jet::coreType();
    for (const char* name : jetpipe::kNames)
    {
        CAPTURE(std::string(name));
        const Values w = jetpipe::values(name);
        const bool organ = std::string(name) == "pipe_organ", head = std::string(name) == "shakuhachi";
        const BlownWays ways = blownWays(t, w);
        for (const bool on : {ways.slurs, ways.endGesture, ways.staccato, ways.flutter, ways.trill}) CHECK(on == !organ);
        for (const bool on : {ways.growl, ways.slap, ways.subtone}) CHECK_FALSE(on);
        CHECK(ways.none.empty() == !organ);
        for (const std::string& l : t.info.lanes)
        {
            CAPTURE(l);
            const bool division = l == jet::kLaneSwell || l == jet::kLaneTremulant;
            CHECK(t.readsLane(w, l) == (organ ? division : l == jet::kLaneHead ? head : l == jet::kLaneLip ? !head : !division));
        }
        // nothing is tuned with the ways of playing
        for (const ParameterSpec& a : t.table.values)
            if (a.group == "Bound notes" || a.group == "Tongue and sound" || a.group == "Swell and tremulant")
            {
                CAPTURE(a.name);
                CHECK(a.adjustable);
                CHECK_FALSE(a.inFingerprint);
                CHECK(t.withoutEffect(w, a.name).empty() == (organ == (a.group == "Swell and tremulant")));
            }
    }
    // the others say it in their info
    const BlownWays reed = blownWays(*cores().type("reedPipe"), {}), brass = blownWays(*cores().type("lipReed"), {});
    CHECK((reed.slurs && reed.growl && reed.slap && reed.subtone && reed.trill));
    CHECK((brass.slurs && brass.growl && brass.endGesture && !brass.staccato && !brass.trill));
    CHECK(blownWays(*cores().type("freeReed"), {}) == BlownWays{});
}
