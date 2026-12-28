/**
 ****************************************************************************************
 * @file   test_LoopBow.cpp
 * @brief  Tests: the app plays the core `bowedString` (stage 36-8e, BO26 a to BO28 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * - Info: strings without frets (`BowInfo`), the lanes `contact` and `mute` with their steps, no pedal; the instrument as a
 *   file and back.
 * - Pattern: way of bowing and stroke at the note through the file (version 26) and through the name of the tone.
 * - Plan (`planBow`): string, alternating and set strokes, slurs, double stops, broken chords, and the reason why a note
 *   does not work that way.
 * - The tone of the app is sample by sample the tone of the core with a job built by hand: every way of bowing, a chain
 *   with lanes, tasto with mute, a double stop, a broken chord through planning and loop core.
 *
 * Without a window, without sound; computes tones with the body of the violin (some seconds).
 ****************************************************************************************
 */
#include <doctest.h>

#include "BowInstrument.hpp"
#include "InstrumentCore/Resampler.hpp"
#include "LoopWithoutEngine.hpp"
#include "loop/BowPlan.hpp"
#include "loop/BridgeTone.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/Soundboard.hpp"

#include <QJsonArray>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

using namespace lumi::loop;
namespace lk = lumi::core_models;

namespace
{

/// One bar of 4/4 at 120 BPM: a step lasts 125 ms.
Loop loopWith(std::vector<Note> notes, const QString& instrument = QStringLiteral("violin"), int repeats = 1)
{
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("Line");
    m.kind = PatternKind::Instrument;
    m.instrument = instrument;
    m.bars = 1;
    m.notes = std::move(notes);
    loop.pattern.push_back(m);
    loop.channels = {{QStringLiteral("Violin"), true, {{m.name, 0, repeats}}}};
    loop.sanitize();
    return loop;
}

Note note(int step, int length, int height, int articulations = 0, int stringIndex = -1)
{
    Note n{step, length, height};
    n.articulations = articulations;
    n.stringIndex = stringIndex;
    return n;
}

/// The plan by pitch of the notes (the pattern is sorted when sanitized).
const BowNote& at(const BowPlan& plan, const Loop& loop, int step, int height)
{
    const std::vector<Note>& notes = loop.pattern.front().notes;
    for (std::size_t i = 0; i < notes.size(); ++i)
        if (notes[i].step == step && notes[i].height == height) return plan.notes[i];
    FAIL("no such note");
    return plan.notes.front();
}

const Instrument& violin()
{
    static const Instrument v = bowtest::bowedInstrument("violin");
    return v;
}

/// The own instruments in a throwaway folder, with the violin as `user:bowed_violin`.
struct OwnViolin
{
    OwnViolin()
    {
        REQUIRE(folder.isValid());
        setOwnInstrumentFolderForTests(folder.path());
        REQUIRE(saveInstrument(violin(), folder.filePath(QStringLiteral("bowed_violin.lvinst"))));
    }
    ~OwnViolin() { setOwnInstrumentFolderForTests(QString()); }
    QTemporaryDir folder;
    QString name = QStringLiteral("user:bowed_violin");
};

}  // namespace

TEST_CASE("Loop bow 36-8e: info — strings without frets; lanes contact and mute; no pedal; file")
{
    for (const char* name : {"violin", "viola", "cello"})
    {
        CAPTURE(name);
        const Instrument i = std::string(name) == "violin" ? violin() : bowtest::bowedInstrument(name);
        CHECK_FALSE(i.strings.isStringInstrument());
        const InstrumentInfo info = infoOf(i);
        REQUIRE(info.bow.has_value());
        const std::vector<lk::BowedStringRange>& strings = info.bow->strings;
        REQUIRE(strings.size() == 4);
        for (std::size_t s = 1; s < 4; ++s) CHECK(strings[s].openNote - strings[s - 1].openNote == 7);  // fifths
        CHECK(strings.front().highest > 12);
        CHECK(info.soundingKeys.front() == strings.front().openNote);
        CHECK(info.slurs);
        CHECK_FALSE(info.ownLayers);
        CHECK_FALSE(info.blown);
        CHECK(info.switchesOverTime);
        REQUIRE(info.switches.size() == 2);
        CHECK(info.switches[0].name == QStringLiteral("contact"));
        CHECK(info.switches[0].steps == std::vector<QString>{QStringLiteral("tasto"), QStringLiteral("ordinary"), QStringLiteral("ponticello")});
        CHECK(info.switches[0].defaultValue == 1.0);
        CHECK(info.switches[1].name == QStringLiteral("mute"));
        CHECK(info.switches[1].steps == std::vector<QString>{QStringLiteral("open"), QStringLiteral("mute")});
        for (const ControlLane lane : {ControlLane::Expression, ControlLane::Pitch, ControlLane::Vibrato}) CHECK(carriesLane(i, lane));
        CHECK_FALSE(carriesLane(i, ControlLane::Sustain));
        CHECK_FALSE(carriesLane(i, ControlLane::Sostenuto));
        Instrument loaded;
        REQUIRE(fromJson(asJson(i), loaded));
        CHECK(loaded == i);
    }
    // whatever strings the file names: the bowed ones have no frets
    Instrument withFrets = violin();
    withFrets.strings.openNote = {40, 45};
    adoptCoreStrings(withFrets);
    CHECK(withFrets.strings == StringSet{});
    // any other instrument has no bow
    CHECK_FALSE(infoOf(Instrument{}).bow.has_value());
}

TEST_CASE("Loop bow 36-8e: way of bowing and stroke through the file and the name of the tone")
{
    Loop loop = loopWith({note(0, 2, 57, kSpiccato | kUpBow, 0), note(2, 2, 59, kTremolo), note(4, 2, 60, kColLegno | kDownBow), note(6, 2, 62, kPizzicato), note(8, 2, 64),
                          note(10, 2, 65, kLegato), note(12, 2, 67, kSlide)});
    loop.pattern.front().timeLanes.switchControl = {{QStringLiteral("contact"), {{0.0, 0.0}, {8.0, 2.0}}}, {QStringLiteral("mute"), {{0.0, 1.0}}}};
    loop.sanitize();
    const QJsonObject json = asJson(loop);
    CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
    Loop loaded;
    QStringList report;
    REQUIRE(fromJson(json, loaded, {}, &report));
    CHECK(report.isEmpty());
    CHECK(loaded == loop);
    const std::vector<Note>& n = loaded.pattern.front().notes;
    CHECK(n[0].articulations == (kSpiccato | kUpBow));
    CHECK(n[2].articulations == (kColLegno | kDownBow));

    // one way of bowing and one stroke per note
    const Loop both = loopWith({note(0, 2, 57, kTremolo | kPizzicato | kDownBow | kUpBow | kLegato)});
    CHECK(both.pattern.front().notes.front().articulations == (kTremolo | kDownBow | kLegato));

    for (const int style : {0, static_cast<int>(kSpiccato), static_cast<int>(kTremolo), static_cast<int>(kColLegno), static_cast<int>(kPizzicato)})
    {
        ToneSpec t;
        t.instrument = QStringLiteral("C:/a/violin.lvinst");
        t.height = 57;
        t.durationMs = 500;
        t.stringIndex = 0;
        t.direction = Direction::Up;
        t.articulations = style;
        t.seed = 7;
        t.endMs = 1000;
        ToneSpec back;
        REQUIRE(parseTone(toneSound(t), back));
        CHECK(back == t);
    }
}

TEST_CASE("Loop bow 36-8e: the plan — string and stroke")
{
    const InstrumentInfo info = infoOf(violin());
    REQUIRE(info.bow->strings.front().openNote == 55);

    // the highest string that plays the note, the one set at the note if it does; down and up alternate
    Loop loop = loopWith({note(0, 4, 57), note(4, 4, 64), note(8, 4, 64, 0, 0), note(12, 4, 76), note(12, 4, 40)});
    BowPlan plan = planBow(loop, loop.pattern.front(), info);
    CHECK(at(plan, loop, 0, 57).stringIndex == 0);
    CHECK(at(plan, loop, 4, 64).stringIndex == 1);
    CHECK(at(plan, loop, 8, 64).stringIndex == 0);
    CHECK(at(plan, loop, 12, 76).stringIndex == 3);
    CHECK(at(plan, loop, 12, 40).obstacle == BowObstacle::Range);
    CHECK(at(plan, loop, 12, 40).stringIndex == -1);
    CHECK(at(plan, loop, 0, 57).direction == Direction::Down);
    CHECK(at(plan, loop, 4, 64).direction == Direction::Up);
    CHECK(at(plan, loop, 8, 64).direction == Direction::Down);
    CHECK(at(plan, loop, 12, 76).direction == Direction::Up);

    // a set stroke applies and the alternation goes on from it; pizzicato takes none
    loop = loopWith({note(0, 2, 57, kUpBow), note(2, 2, 59), note(4, 2, 60, kPizzicato), note(6, 2, 62), note(8, 2, 64, kUpBow)});
    plan = planBow(loop, loop.pattern.front(), info);
    CHECK(at(plan, loop, 0, 57).direction == Direction::Up);
    CHECK(at(plan, loop, 2, 59).direction == Direction::Down);
    CHECK_FALSE(at(plan, loop, 4, 60).stroke);
    CHECK(at(plan, loop, 6, 62).direction == Direction::Up);
    CHECK(at(plan, loop, 8, 64).direction == Direction::Up);

    // an open string gives way when the note shakes, as in the core
    loop = loopWith({note(0, 4, 69), note(8, 4, 69)});
    loop.pattern.front().timeLanes.from(ControlLane::Vibrato) = {{8.0, 30.0}};
    plan = planBow(loop, loop.pattern.front(), info);
    CHECK(at(plan, loop, 0, 69).stringIndex == 2);
    CHECK(at(plan, loop, 8, 69).stringIndex == 1);

    // without a bow: nothing
    CHECK(planBow(loop, loop.pattern.front(), InstrumentInfo{}).notes.empty());
    CHECK_FALSE(bowedClip(loop, loop.pattern.front(), 1, 0, InstrumentInfo{}).on());
}

TEST_CASE("Loop bow 36-8e: the plan — slurs lie under one stroke on one string")
{
    const InstrumentInfo info = infoOf(violin());
    Loop loop = loopWith({note(0, 2, 62), note(2, 2, 57, kLegato), note(4, 2, 59, kSlide), note(6, 2, 62), note(8, 2, 64, kPizzicato), note(10, 2, 65, kLegato),
                          note(12, 2, 55), note(14, 2, 100, kLegato)});
    const BowPlan plan = planBow(loop, loop.pattern.front(), info);
    // D4 would be the open D string; the chain needs the G string
    CHECK(at(plan, loop, 0, 62).stringIndex == 0);
    CHECK(at(plan, loop, 2, 57).stringIndex == 0);
    CHECK(at(plan, loop, 4, 59).stringIndex == 0);
    CHECK(at(plan, loop, 6, 62).stringIndex == 1);
    CHECK(plan.previous[1] == 0);
    CHECK(plan.previous[2] == 1);
    CHECK_FALSE(at(plan, loop, 2, 57).stroke);
    CHECK(at(plan, loop, 4, 59).direction == Direction::Down);
    CHECK(at(plan, loop, 6, 62).direction == Direction::Up);
    // a plucked note does not slur, nor two pitches without a common string: both start anew
    CHECK(at(plan, loop, 10, 65).obstacle == BowObstacle::SlurStyle);
    CHECK(at(plan, loop, 10, 65).stroke);
    CHECK(at(plan, loop, 14, 100).obstacle == BowObstacle::SlurString);
    CHECK(at(plan, loop, 14, 100).stringIndex == 3);
    CHECK(slursInPattern(loop, loop.pattern.front(), info) == plan.previous);
}

TEST_CASE("Loop bow 36-8e: the plan — double stops; broken chords; what does not work (BO28 a)")
{
    const InstrumentInfo info = infoOf(violin());
    // sixth on the two middle strings: one stroke
    Loop loop = loopWith({note(0, 4, 62), note(0, 4, 71)});
    BowPlan plan = planBow(loop, loop.pattern.front(), info);
    CHECK(at(plan, loop, 0, 62).stringIndex == 1);
    CHECK(at(plan, loop, 0, 71).stringIndex == 2);
    for (const BowNote& x : plan.notes)
    {
        CHECK(x.obstacle == BowObstacle::Nothing);
        CHECK(x.direction == Direction::Down);
        CHECK_FALSE(x.late);
    }

    // four notes: the two low ones, then the two high ones
    loop = loopWith({note(0, 8, 55), note(0, 8, 62), note(0, 8, 71), note(0, 8, 79), note(8, 4, 57, kLegato)});
    plan = planBow(loop, loop.pattern.front(), info);
    CHECK(at(plan, loop, 0, 55).cut);
    CHECK(at(plan, loop, 0, 62).cut);
    CHECK(at(plan, loop, 0, 71).late);
    CHECK(at(plan, loop, 0, 79).late);
    CHECK(at(plan, loop, 8, 57).obstacle == BowObstacle::SlurBroken);  // the bow has left the low note
    CHECK(at(plan, loop, 8, 57).stroke);
    const BowedClip clip = bowedClip(loop, loop.pattern.front(), 1, 0, info);
    REQUIRE(clip.on());
    const Pattern& played = clip.at(loop.pattern.front(), 0);
    const double delay = kBowBreakMs / 125.0;
    CHECK(noteStart(played.notes[0]) == 0.0);
    CHECK(noteDuration(played.notes[0]) == doctest::Approx(delay));
    CHECK(noteStart(played.notes[3]) == doctest::Approx(delay));
    CHECK(noteStart(played.notes[3]) + noteDuration(played.notes[3]) == doctest::Approx(8.0));
    // a short chord breaks within half of its length
    loop = loopWith({note(0, 1, 62), note(0, 1, 69), note(0, 1, 76)});
    CHECK(noteStart(bowedClip(loop, loop.pattern.front(), 1, 0, info).at(loop.pattern.front(), 0).notes[2]) == doctest::Approx(0.5));
    plan = planBow(loop, loop.pattern.front(), info);
    CHECK(at(plan, loop, 0, 62).cut);
    CHECK(at(plan, loop, 0, 69).late);

    // two notes that only the G string plays; two strings that are not neighbours; a third note beside a held double stop
    loop = loopWith({note(0, 4, 55), note(0, 4, 57)});
    plan = planBow(loop, loop.pattern.front(), info);
    CHECK((at(plan, loop, 0, 55).obstacle == BowObstacle::NoString) != (at(plan, loop, 0, 57).obstacle == BowObstacle::NoString));
    loop = loopWith({note(0, 8, 55), note(4, 4, 98)});
    plan = planBow(loop, loop.pattern.front(), info);
    CHECK(at(plan, loop, 0, 55).obstacle == BowObstacle::Nothing);
    CHECK(at(plan, loop, 4, 98).obstacle == BowObstacle::Reach);
    loop = loopWith({note(0, 8, 62), note(0, 8, 69), note(4, 4, 76)});
    plan = planBow(loop, loop.pattern.front(), info);
    CHECK(at(plan, loop, 4, 76).obstacle == BowObstacle::Reach);
    // plucked: four strings at once without a bow, nothing is broken
    loop = loopWith({note(0, 8, 55, kPizzicato), note(0, 8, 62, kPizzicato), note(0, 8, 71, kPizzicato), note(0, 8, 79, kPizzicato)});
    plan = planBow(loop, loop.pattern.front(), info);
    for (const BowNote& x : plan.notes)
    {
        CHECK(x.obstacle == BowObstacle::Nothing);
        CHECK_FALSE(x.late);
    }
}

TEST_CASE("Loop bow 36-8e: the planned tones — chain; end on the same string; repeats; sounds of the program")
{
    const OwnViolin own;
    const InstrumentLookup lookup = instrumentInfo();
    const InstrumentInfo info = lookup(own.name);
    REQUIRE(info.bow.has_value());
    Loop loop = loopWith({note(0, 2, 57, kUpBow), note(2, 2, 60, kLegato), note(4, 4, 64, kSpiccato), note(8, 4, 59)}, own.name, 2);
    loop.pattern.front().timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}};  // a bow has no pedal
    loop.pattern.front().timeLanes.switchControl = {{QStringLiteral("contact"), {{0.0, 0.0}}}};
    loop.sanitize();
    const Pattern& m = loop.pattern.front();
    const LoopClip& c = loop.channels.front().clips.front();
    const BowedClip bowed = bowedClip(loop, m, c.repeats, c.startBar, info);
    const auto tones = [&](int round, std::size_t i) {
        return tonesInClip(loop, bowed.at(m, round), c.repeats, round, i, info, {}, c.startBar, seedBaseOf(loop.channels.front(), c), {}, slursInPattern(loop, m, info), &c,
                           bowed.planned());
    };
    const std::vector<ToneSpec> chain = tones(0, 0);
    REQUIRE(chain.size() == 1);
    CHECK(chain[0].durationMs == 500);
    CHECK(chain[0].stringIndex == 0);
    CHECK(chain[0].direction == Direction::Up);
    REQUIRE(chain[0].contour.size() == 1);
    CHECK(chain[0].contour[0].ms == 250);
    CHECK(chain[0].contour[0].height == 60);
    CHECK_FALSE(chain[0].contour[0].glides);
    CHECK(chain[0].endMs == 1000);  // the next note on the G string starts at step 8
    CHECK(chain[0].switchContour.size() == 1);
    CHECK(tones(0, 1).empty());  // the link sounds in it
    REQUIRE(tones(0, 2).size() == 1);
    CHECK(tones(0, 2)[0].articulations == kSpiccato);
    CHECK(tones(0, 2)[0].endMs == 2000);  // the D string again in the repeat
    CHECK(tones(0, 3)[0].endMs == 1000);
    CHECK(tones(1, 3)[0].endMs == 0);  // the last one on its string in the clip rings out

    // the names of the program: the same in both calculations, each once per occurrence (seed)
    const Procedure procedure = plane(loop, 48000, lookup);
    CHECK(procedure.soundNames == loop.soundNames(lookup));
    CHECK(procedure.soundNames.size() == 6);
}

TEST_CASE("Loop bow 36-8e: the tone of the app is the tone of the core sample by sample")
{
    const Instrument& instrument = violin();
    const Layer& layer = instrument.layers.front();
    const std::shared_ptr<const lk::ToneCore> core = toneCoreFor(layer);
    REQUIRE(core != nullptr);
    const std::shared_ptr<const SoundboardInSound> body = soundboardOf(layer.bodyRef);
    REQUIRE(body != nullptr);
    constexpr int kRate = 48000;
    const auto sameAs = [&](const ToneSpec& spec, lk::ToneJob job) {
        CHECK(jobAtBridge(instrument, layer, spec.height, toneHz(spec.height), &spec, std::llround(spec.durationMs * 48.0), 0, kRate, kRate) == job);
        CHECK(lk::checkJob(job).empty());
        job.bridge = body->bridge;
        const std::vector<float> target = computeBridgeTone(*core, job, *body, static_cast<std::int64_t>(kToneMaxSeconds * kRate)).stereo;
        const Sound actual = renderTone(instrument, spec, kRate);
        CHECK(actual.data == target);
        float peak = 0.0f;
        for (const float v : actual.data) peak = std::max(peak, std::abs(v));
        CHECK(peak > 1e-3f);
        return actual;
    };
    const auto single = [&](int key, int ms) {
        lk::ToneJob job = lk::singleNote(key, toneHz(key), -6, ms * 48, 0, kRate);
        job.seed = 11;
        return job;
    };
    ToneSpec g;
    g.instrument = QStringLiteral("x");
    g.height = 59;
    g.durationMs = 400;
    g.stringIndex = 0;
    g.velocityLevel = -6;
    g.seed = 11;

    const std::pair<int, lk::BowStyle> kStyles[] = {{0, lk::BowStyle::Arco},
                                                    {kSpiccato, lk::BowStyle::Spiccato},
                                                    {kTremolo, lk::BowStyle::Tremolo},
                                                    {kColLegno, lk::BowStyle::ColLegno},
                                                    {kPizzicato, lk::BowStyle::Pizzicato}};
    std::vector<std::vector<float>> sounds;
    for (const auto& [bits, style] : kStyles)
    {
        CAPTURE(bits);
        ToneSpec t = g;
        t.articulations = bits;
        t.direction = Direction::Up;
        lk::ToneJob job = single(59, 400);
        job.notes.front().stringIndex = 0;
        job.notes.front().bowStyle = style;
        job.notes.front().direction = lk::StrokeDirection::Up;
        sounds.push_back(sameAs(t, job).data);
    }
    for (std::size_t i = 1; i < sounds.size(); ++i) CHECK(sounds[i] != sounds[0]);

    // a chain with legato and slide, expression, vibrato, tasto with the mute
    ToneSpec k = g;
    k.durationMs = 900;
    k.contour = {{300, 62, false}, {600, 60, true}};
    k.contour[0].velocityLevel = -2;
    k.contour[1].velocityLevel = -8;
    k.patternExpression = {{0, 500}, {900, 1000}};
    k.vibrato = {{300, 0}, {600, 20}};
    k.switchContour = {{QStringLiteral("contact"), {{0, 0.0}}}, {QStringLiteral("mute"), {{0, 1.0}}}};
    lk::ToneJob job = single(59, 900);
    job.notes.front().stringIndex = 0;
    lk::ChainNote link = job.notes.front();
    job.notes.front().end = 300 * 48;
    link.start = 300 * 48;
    link.end = 600 * 48;
    link.note = 62;
    link.hz = toneHz(62);
    link.slur = lk::Slur::Legato;
    link.velocityLevel = -2;
    job.notes.push_back(link);
    link.start = 600 * 48;
    link.end = 900 * 48;
    link.note = 60;
    link.hz = toneHz(60);
    link.slur = lk::Slur::Slide;
    link.velocityLevel = -8;
    job.notes.push_back(link);
    job.lanes = {{std::string(lk::lane::kExpression), {{0, 0.5}, {900 * 48, 1.0}}},
                 {"contact", {{0, 0.0}}},
                 {"mute", {{0, 1.0}}},
                 {std::string(lk::lane::kVibrato), {{300 * 48, 0.0}, {600 * 48, 20.0}}}};
    sameAs(k, job);

    // a transposed layer: the core chooses its string itself
    CHECK(jobAtBridge(instrument, layer, 71, toneHz(71), &g, 400 * 48, 0, kRate, kRate).notes.front().stringIndex == -1);
}

TEST_CASE("Loop bow 36-8e: a double stop and a broken chord through planning and loop core")
{
    const OwnViolin own;
    const InstrumentLookup lookup = instrumentInfo();
    const Loop loop = loopWith({note(0, 4, 62), note(0, 4, 71), note(8, 6, 55), note(8, 6, 62), note(8, 6, 71), note(8, 6, 79)}, own.name);
    const Procedure procedure = plane(loop, 48000, lookup);
    REQUIRE(procedure.soundNames.size() == 6);
    const Sounds sounds = looptest::soundsWithoutEngine(procedure);
    REQUIRE(sounds.size() == 6);
    std::vector<std::int64_t> starts;
    for (const Voice& v : procedure.voices)
        for (const Strike& s : v.strikes) starts.push_back(s.frame);
    std::sort(starts.begin(), starts.end());
    const std::int64_t late = std::llround(kBowBreakMs * 48.0);
    CHECK(starts == std::vector<std::int64_t>{0, 0, 48000, 48000, 48000 + late, 48000 + late});

    // the loop core adds up exactly the tones of the core
    std::vector<float> out(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
    compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), out.data());
    std::vector<double> sum(out.size(), 0.0);
    for (const Voice& v : procedure.voices)
        for (const Strike& s : v.strikes)
        {
            const Sound& k = *sounds[static_cast<std::size_t>(v.sound)];
            for (std::size_t i = 0; i < k.data.size() && 2 * static_cast<std::size_t>(s.frame) + i < sum.size(); ++i)
                sum[2 * static_cast<std::size_t>(s.frame) + i] += k.data[i] * static_cast<double>(i % 2 == 0 ? s.left : s.right);
        }
    double most = 0.0, peak = 0.0;
    // from the double stop into the chord; the wrapped tails of the pass before do not reach here
    for (std::size_t i = 2 * 24000; i < sum.size(); ++i)
    {
        most = std::max(most, std::abs(sum[i] - out[i]));
        peak = std::max(peak, std::abs(sum[i]));
    }
    CHECK(peak > 1e-3);
    CHECK(most < 1e-5);
}
