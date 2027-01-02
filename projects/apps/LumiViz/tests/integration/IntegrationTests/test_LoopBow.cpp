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
 * - Since 36-8f the turns of the bow within a note (as planned by the core, against those it plays) and the editor: every
 *   choice of the menu, the keys, the *Bow* lane, the names of the steps, the reasons. `LUMIVIZ_EDITOR_BOW_IMAGE=<png>`
 *   writes a picture of the sketch.
 * - Since 36-8g the Creator: the group *Playing*, *Body*, *Play as*, *Retune* with the body. `LUMIVIZ_CREATOR_BOW_IMAGE=<png>`
 *   writes a picture of it (and `…_body`).
 *
 * - Since 36-9d the section (BO40 a): file, plan, tone and its lead through the loop core, Freeze and Bounce, the Creator with
 *   the group *Section* and several bodies. `LUMIVIZ_CREATOR_SECTION_IMAGE=<png>` writes a picture of it (and `…_body`).
 *
 * Without a window, without sound; computes tones with the body of the violin (some seconds).
 ****************************************************************************************
 */
#include <doctest.h>

#include "BowInstrument.hpp"
#include "InstrumentCore/Resampler.hpp"
#include "LoopWithoutEngine.hpp"
#include "InstrumentModels/bow/BowCore.hpp"
#include "UI/widgets/OperationHelp.hpp"  // setMenuObserverForTests
#include "audio/WavFile.hpp"
#include "loop/Bounce.hpp"
#include "loop/BowPlan.hpp"
#include "loop/BridgeTone.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/CoreView.hpp"
#include "loop/Freeze.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Keyboard.hpp"
#include "loop/MidiExport.hpp"
#include "loop/MidiLoop.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/Soundboard.hpp"
#include "loop/WavePattern.hpp"
#include "package/Collector.hpp"
#include "loop/WaveSound.hpp"
#include "loop/Waveform.hpp"

#include "loop/StringRow.hpp"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QFileInfo>
#include <QJsonArray>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QSlider>
#include <QTemporaryDir>
#include <QToolButton>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

using namespace lumi::loop;
namespace lk = lumi::core_models;

namespace
{

/// 4/4 at 120 BPM: a step lasts 125 ms.
Loop loopWith(std::vector<Note> notes, const QString& instrument = QStringLiteral("violin"), int repeats = 1, int bars = 1)
{
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("Line");
    m.kind = PatternKind::Instrument;
    m.instrument = instrument;
    m.bars = bars;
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
        CHECK(info.blownWays == 0);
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

TEST_CASE("Loop bow 36-8f: where the bow turns within a note — the core says it before it plays, and the alternation goes on from there")
{
    const Instrument& instrument = violin();
    const Layer& layer = instrument.layers.front();
    const std::shared_ptr<const lk::ToneCore> core = toneCoreFor(layer);
    REQUIRE(core != nullptr);
    const lk::BowTurns turns = lk::cores().type(std::string(lk::bow::kCoreName))->bowTurnsFrom(layer.coreValues);
    const std::shared_ptr<const SoundboardInSound> body = soundboardOf(layer.bodyRef);
    REQUIRE(body != nullptr);
    constexpr int kRate = 48000;
    for (const int level : {0, -8, -16})
    {
        CAPTURE(level);
        lk::ToneJob job = lk::singleNote(59, toneHz(59), level, 5 * kRate, 5 * kRate, kRate);
        job.bridge = body->bridge;
        std::vector<lk::BridgeForce> forces;
        lk::InnerQuantities inner;
        inner.requested = {std::string(lk::bow::kInnerChanges)};
        core->computeAtBridge(job, forces, &inner);
        const std::vector<double>& played = inner.result.front().values;
        const std::vector<lk::Frames> planned = turns(job);
        REQUIRE(planned.size() == played.size());
        if (level == 0) CHECK_FALSE(planned.empty());
        // the bow brakes and starts again: the turns come later than planned, by less than a fifth of a stroke
        for (std::size_t i = 0; i < played.size(); ++i) CHECK(std::abs(static_cast<double>(planned[i]) / kRate - played[i]) < 0.2 * 5.0 / (static_cast<double>(planned.size()) + 1.0));
    }
    // a style without a drawn bow has none
    lk::ToneJob plucked = lk::singleNote(59, toneHz(59), 0, 5 * kRate, 0, kRate);
    plucked.notes.front().bowStyle = lk::BowStyle::Pizzicato;
    CHECK(turns(plucked).empty());
    plucked.notes.front().bowStyle = lk::BowStyle::Tremolo;
    CHECK(turns(plucked).empty());

    // in the plan: a note of 7 s in ff turns, the next stroke goes the other way than the bow went last
    const InstrumentInfo info = infoOf(instrument);
    Loop loop = loopWith({note(0, 14, 59), note(14, 1, 62), note(15, 1, 64)});
    loop.bpm = 30.0;
    const BowPlan plan = bowedClip(loop, loop.pattern.front(), 1, 0, info).plan;
    const std::size_t count = at(plan, loop, 0, 59).turnsMs.size();
    CHECK(count >= 1);
    CHECK(at(plan, loop, 14, 62).turnsMs.empty());
    CHECK(at(plan, loop, 0, 59).direction == Direction::Down);
    CHECK(at(plan, loop, 14, 62).direction == (count % 2 == 0 ? Direction::Up : Direction::Down));
    CHECK(at(plan, loop, 15, 64).direction == (count % 2 == 0 ? Direction::Down : Direction::Up));
    // without a tempo the plan knows none
    CHECK(at(planBow(loop, loop.pattern.front(), info), loop, 0, 59).turnsMs.empty());
}

TEST_CASE("Loop bow 36-8f: the bow in the instrument editor after the sketch BO26 a — menu; keys; lane; reasons (LUMIVIZ_EDITOR_BOW_IMAGE)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const OwnViolin own;
    // bar 1: a long note, then single ones; bar 2: ways of playing; bar 3: a double stop, a broken chord, a rest
    Loop loop = loopWith({note(0, 8, 57), note(8, 2, 62), note(10, 2, 64), note(12, 2, 66), note(14, 2, 67), note(16, 2, 69), note(18, 2, 71), note(20, 4, 72),
                          note(24, 2, 74), note(26, 2, 76), note(28, 4, 79), note(32, 4, 62), note(32, 4, 71), note(36, 6, 55), note(36, 6, 62), note(36, 6, 71),
                          note(36, 6, 79), note(44, 4, 74)},
                         own.name, 1, 3);
    loop.bpm = 60.0;
    const QString name = loop.pattern.front().name;
    InstrumentEditor editor;
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
        reported << what;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, name));
    NoteGrid* grid = editor.grid();
    REQUIRE(grid->isBowed());
    CHECK_FALSE(grid->isSlurring());  // that is the brass
    grid->resize(1300, 800);
    grid->showPitch(66);
    const auto slotAt = [&](int step, int height = -1) {
        const std::vector<Note>& notes = grid->pattern().notes;
        for (std::size_t i = 0; i < notes.size(); ++i)
            if (notes[i].step == step && (height < 0 || notes[i].height == height)) return static_cast<int>(i);
        return -1;
    };
    const auto kindOf = [&](int step) { return grid->pattern().notes[static_cast<std::size_t>(slotAt(step))].articulations; };
    const auto mark = [&](std::vector<int> steps) {
        std::vector<NotePlace> markers;
        for (const int s : steps) markers.push_back({s, grid->pattern().notes[static_cast<std::size_t>(slotAt(s))].height});
        grid->mark(markers);
    };
    const auto rightClickOn = [&](int step) {
        const Note& n = grid->pattern().notes[static_cast<std::size_t>(slotAt(step))];
        const QPoint place(grid->xFromStep(n.step) + 4, grid->yOfPitch(n.height) + 4);
        QContextMenuEvent right(QContextMenuEvent::Mouse, place, grid->mapToGlobal(place));
        QCoreApplication::sendEvent(grid, &right);
    };
    const auto choose = [&](int step, const QString& object) {
        mark({step});
        lumi::ui::setMenuObserverForTests([object](QMenu& menu) -> QAction* { return menu.findChild<QAction*>(object); });
        rightClickOn(step);
        lumi::ui::setMenuObserverForTests({});
    };
    const auto press = [&](int key) {
        QKeyEvent pressure(QEvent::KeyPress, key, Qt::NoModifier);
        QCoreApplication::sendEvent(grid, &pressure);
    };

    // the four menus with their choices; what applies is checked
    QStringList entries;
    mark({8});
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        for (const char* object : {"instrumentBowingMenu", "instrumentBowBindMenu", "instrumentBowStrokeMenu", "instrumentStringMenu"})
        {
            const auto* sub = menu.findChild<QMenu*>(QLatin1String(object));
            REQUIRE(sub != nullptr);
            for (QAction* a : sub->actions()) entries << a->text() + (a->isChecked() ? QStringLiteral(" [x]") : QString()) + (a->isEnabled() ? QString() : QStringLiteral(" [-]"));
        }
        for (const QAction* a : menu.actions()) CHECK_FALSE(a->text().startsWith(QStringLiteral("Soft tongue")));
        return nullptr;
    });
    rightClickOn(8);
    lumi::ui::setMenuObserverForTests({});
    CHECK(entries.join(QLatin1Char('|')).toStdString() ==
          "Arco [x]|Spiccato|Tremolo|Col legno|Pizzicato|New stroke [x]|Legato|Slide|Alternate [x]|Down  ⊓|Up  V|Auto (now 3) [x]|1 · E5 (not playable) [-]|"
          "2 · A4 (not playable) [-]|3 · D4|4 · G3");
    CHECK(reported.isEmpty());

    // every way of bowing through the menu; one excludes the other
    const std::pair<int, const char*> kStyles[] = {{kSpiccato, "Sp"}, {kTremolo, "Tr"}, {kColLegno, "CL"}, {kPizzicato, "Pz"}};
    for (const auto& [bit, abbreviation] : kStyles)
    {
        CAPTURE(bit);
        choose(10, QStringLiteral("instrumentBowing%1").arg(bit));
        CHECK(kindOf(10) == bit);
        CHECK(reported.back() == NoteGrid::bowStyleName(bit));
        CHECK(NoteGrid::bowAbbreviation(kindOf(10), false) == QLatin1String(abbreviation));
        CHECK(grid->bowPlan().notes[static_cast<std::size_t>(slotAt(10))].stroke == (bit != kPizzicato));
        CHECK(grid->bowText(slotAt(10)).contains(NoteGrid::bowStyleName(bit)));
    }
    choose(10, QStringLiteral("instrumentBowing0"));
    CHECK(kindOf(10) == 0);

    // binding: legato and slide lie under one stroke
    choose(10, QStringLiteral("instrumentBowBind%1").arg(kLegato));
    CHECK(kindOf(10) == kLegato);
    choose(12, QStringLiteral("instrumentBowBind%1").arg(kSlide));
    CHECK(kindOf(12) == kSlide);
    CHECK(grid->bowPlan().previous[static_cast<std::size_t>(slotAt(10))] == slotAt(8));
    CHECK(grid->bowPlan().previous[static_cast<std::size_t>(slotAt(12))] == slotAt(10));
    CHECK(grid->bowText(slotAt(12)).contains(QStringLiteral("Slide from E4: glides into this note")));
    {
        int strokes = 0;
        for (const NoteGrid::BowSection& s : grid->bowSections())
            if (s.from >= 8.0 && s.from < 14.0)
            {
                ++strokes;
                CHECK(s.to == 14.0);
            }
        CHECK(strokes == 1);
    }
    choose(12, QStringLiteral("instrumentBowBind0"));
    CHECK(kindOf(12) == 0);
    CHECK(reported.back() == QStringLiteral("New stroke"));

    // the string: the G string for D4; back to automatic
    lumi::ui::setMenuObserverForTests([](QMenu& menu) -> QAction* { return menu.findChild<QMenu*>(QStringLiteral("instrumentStringMenu"))->actions().at(4); });
    mark({8});
    rightClickOn(8);
    lumi::ui::setMenuObserverForTests({});
    CHECK(grid->pattern().notes[static_cast<std::size_t>(slotAt(8))].stringIndex == 0);
    CHECK(reported.back() == QStringLiteral("String 4"));
    CHECK(grid->bowText(slotAt(8)).startsWith(QStringLiteral("String 4 — set by you")));

    // the stroke through the menu, then through a click into the lane: Alternate, Down, Up
    const auto direction = [&](int step) { return grid->bowPlan().notes[static_cast<std::size_t>(slotAt(step))].direction; };
    choose(14, QStringLiteral("instrumentBowStroke%1").arg(kUpBow));
    CHECK(kindOf(14) == kUpBow);
    CHECK(direction(14) == Direction::Up);
    CHECK(direction(16) == Direction::Down);
    CHECK(reported.back() == QStringLiteral("Stroke: Up"));
    choose(14, QStringLiteral("instrumentBowStroke0"));
    CHECK(kindOf(14) == 0);
    CHECK(grid->strumHeight() == NoteGrid::kBowHeight);
    const auto clickLane = [&](int step) {
        const QPointF place(grid->xFromStep(step) + 6, grid->strumTop() + 10);
        QMouseEvent down(QEvent::MouseButtonPress, place, grid->mapToGlobal(place), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(grid, &down);
        QMouseEvent up(QEvent::MouseButtonRelease, place, grid->mapToGlobal(place), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(grid, &up);
    };
    clickLane(32);  // a double stop: both notes
    CHECK(grid->pattern().notes[static_cast<std::size_t>(slotAt(32, 62))].articulations == kDownBow);
    CHECK(grid->pattern().notes[static_cast<std::size_t>(slotAt(32, 71))].articulations == kDownBow);
    CHECK(grid->strokeText(slotAt(32, 62)) == QStringLiteral("Down-bow — set by you"));
    clickLane(32);
    CHECK(grid->pattern().notes[static_cast<std::size_t>(slotAt(32, 71))].articulations == kUpBow);
    clickLane(32);
    CHECK(grid->pattern().notes[static_cast<std::size_t>(slotAt(32, 62))].articulations == 0);
    const std::size_t before = static_cast<std::size_t>(reported.size());
    clickLane(43);  // a rest
    CHECK(static_cast<std::size_t>(reported.size()) == before);

    // the keys L, S, P; T is that of the brass and does nothing here
    mark({24});
    press(Qt::Key_P);
    CHECK(kindOf(24) == kPizzicato);
    press(Qt::Key_P);
    CHECK(kindOf(24) == 0);
    mark({18});
    press(Qt::Key_L);
    CHECK(kindOf(18) == kLegato);
    press(Qt::Key_S);
    CHECK(kindOf(18) == kSlide);
    press(Qt::Key_S);
    CHECK(kindOf(18) == 0);
    press(Qt::Key_T);
    CHECK(kindOf(18) == 0);

    // what does not work and why: after a rest, after pizzicato, a pitch below the range
    mark({44});
    press(Qt::Key_L);
    CHECK(grid->bowObstacle(slotAt(44)) == QStringLiteral("Legato has no effect: there is a rest of 1 step or more before it — it starts with a new stroke"));
    CHECK(NoteGrid::bowAbbreviation(kindOf(44), false) == QStringLiteral("L"));
    choose(24, QStringLiteral("instrumentBowing%1").arg(kPizzicato));
    mark({26});
    press(Qt::Key_S);
    CHECK(grid->bowObstacle(slotAt(26)) == QStringLiteral("Slide has no effect: only arco notes can be bound — it starts with a new stroke"));
    CHECK(grid->bowObstacle(slotAt(8)).isEmpty());
    CHECK(grid->bowText(slotAt(36, 79)).contains(QStringLiteral("Broken chord: starts after the low notes")));
    CHECK(grid->bowText(slotAt(36, 55)).contains(QStringLiteral("Broken chord: the bow leaves this note")));

    // the lanes: Bow first with its check box, contact and mute by the names of their steps, no Sustain
    auto* bow = editor.findChild<QCheckBox*>(QStringLiteral("editorBow"));
    REQUIRE(bow != nullptr);
    CHECK_FALSE(bow->isHidden());
    const int top = grid->gridTop();
    bow->setChecked(false);
    CHECK(grid->gridTop() == top - NoteGrid::kBowHeight);
    CHECK(grid->bowStrokeAt({grid->xFromStep(32) + 6, grid->strumTop() + 10}) == -1);
    bow->setChecked(true);
    CHECK(grid->gridTop() == top);
    QStringList lanes;
    for (const NoteGrid::StripLane& lane : grid->offeredLanes())
    {
        lanes << NoteGrid::laneName(lane);
        if (lane.switchControl == QStringLiteral("contact"))
        {
            CHECK(grid->laneValueText(lane, 0.0) == QStringLiteral("Tasto"));
            CHECK(grid->laneValueText(lane, 1.0) == QStringLiteral("Ord."));
            CHECK(grid->laneValueText(lane, 2.0) == QStringLiteral("Pont."));
        }
        if (lane.switchControl == QStringLiteral("mute")) CHECK(grid->laneValueText(lane, 1.0) == QStringLiteral("Mute"));
    }
    CHECK(lanes.contains(QStringLiteral("contact")));
    CHECK(lanes.contains(QStringLiteral("mute")));
    CHECK(lanes.contains(QStringLiteral("Expression")));
    CHECK_FALSE(lanes.contains(QStringLiteral("Sustain")));
    auto* hint = editor.findChild<QLabel*>(QStringLiteral("instrumentBowHint"));
    REQUIRE(hint != nullptr);
    CHECK_FALSE(hint->isHidden());
    CHECK(editor.findChild<QLabel*>(QStringLiteral("instrumentBindHint"))->isHidden());

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_BOW_IMAGE"); !target.isEmpty())
    {
        choose(14, QStringLiteral("instrumentBowing%1").arg(kSpiccato));
        choose(16, QStringLiteral("instrumentBowing%1").arg(kColLegno));
        choose(12, QStringLiteral("instrumentBowBind%1").arg(kSlide));
        choose(20, QStringLiteral("instrumentBowing%1").arg(kTremolo));
        choose(28, QStringLiteral("instrumentBowStroke%1").arg(kUpBow));
        for (const NoteGrid::StripLane& lane : grid->offeredLanes())
            if (!lane.switchControl.isEmpty()) grid->setLaneVisible(lane, true);
        grid->mark({});
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1400, 860);
        editor.show();
        grid->showPitch(66);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(target));
    }

    // another instrument: no bow, no lane, the choices do nothing
    Loop piano = loopWith({note(0, 4, 60), note(4, 4, 62)}, QStringLiteral("grand_piano"));
    InstrumentEditor other;
    REQUIRE(other.showState(piano, piano.pattern.front().name));
    CHECK_FALSE(other.grid()->isBowed());
    CHECK(other.grid()->strumHeight() == 0);
    CHECK(other.findChild<QCheckBox*>(QStringLiteral("editorBow"))->isHidden());
    CHECK(other.findChild<QLabel*>(QStringLiteral("instrumentBowHint"))->isHidden());
    other.grid()->markAll();
    CHECK_FALSE(other.grid()->setBowStyle(kPizzicato));
    CHECK_FALSE(other.grid()->setBowSlur(kLegato));
    CHECK_FALSE(other.grid()->setBowStroke(kUpBow));
}

TEST_CASE("Loop bow 36-8g: the Creator — Playing alone can be edited; Defaults per instrument; Body; Play as (LUMIVIZ_CREATOR_BOW_IMAGE)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const char* playing[] = {"bowLength", "slideTime", "contactTasto", "contactPonticello", "muteMass", "spiccatoContact", "tremoloRate", "vibratoRate"};
    for (const char* name : {"violin", "viola", "cello"})
    {
        CAPTURE(std::string(name));
        const Instrument inst = bowtest::bowedInstrument(name);
        InstrumentCreator creator;
        creator.openInstrument(inst);
        CoreView* view = creator.coreView();
        REQUIRE(view != nullptr);
        CHECK(view->groups().mid(0, 2) == QStringList{QStringLiteral("Section"), QStringLiteral("Playing")});
        CHECK_FALSE(view->groupClosed(QStringLiteral("Playing")));
        CHECK(view->groupClosed(QStringLiteral("Bowing")));
        CHECK(view->tuningHint().isEmpty());
        for (const char* n : playing)
        {
            CAPTURE(std::string(n));
            REQUIRE(view->sliderOf(QLatin1String(n)) != nullptr);
            CHECK(view->sliderOf(QLatin1String(n))->isEnabledTo(view));
        }
        // the other groups are shown and cannot be edited (BO26 a)
        for (const char* g : {"Strings", "Bowing", "Rosin"}) view->setGroupClosed(QLatin1String(g), false);
        CHECK(view->sliderOf(QStringLiteral("forceLimit")) == nullptr);
        CHECK(view->findChild<QPushButton*>(QStringLiteral("creatorCoreList_strings")) == nullptr);
        for (const char* g : {"Strings", "Bowing", "Rosin"}) view->setGroupClosed(QLatin1String(g), true);
        // the values of the viola and the cello are their own defaults, not a change of those of the violin
        for (const QString& row : view->rows())
            if (row.startsWith(QStringLiteral("Playing"))) CHECK_FALSE(row.contains(QStringLiteral("Set by you")));
        const auto number = [&](const char* n) { return creator.instrument().layers.front().coreValues.number(n); };

        // nothing is tuned with the rate of the vibrato
        view->sliderOf(QStringLiteral("vibratoRate"))->setValue(700);
        CHECK(number("vibratoRate") > 8.0);
        CHECK(view->tuningHint().isEmpty());
        CHECK(std::any_of(view->rows().begin(), view->rows().end(), [](const QString& r) { return r.startsWith(QStringLiteral("Playing / Vibrato rate")) && r.contains(QStringLiteral("Set by you")); }));
        // the ways of tasto are tuned at its distance, the spiccato at its contact
        view->sliderOf(QStringLiteral("contactTasto"))->setValue(700);
        CHECK(view->tuningHint().contains(QStringLiteral("tasto")));
        CHECK_FALSE(view->tuningHint().contains(QStringLiteral("Spiccato")));
        view->sliderOf(QStringLiteral("spiccatoContact"))->setValue(400);
        CHECK(view->tuningHint().contains(QStringLiteral("Spiccato")));
        auto* defaults = view->findChild<QPushButton*>(QStringLiteral("creatorCoreDefaults_Playing"));
        REQUIRE(defaults != nullptr);
        defaults->click();
        CHECK(creator.instrument().layers.front().coreValues == inst.layers.front().coreValues);
        CHECK(view->tuningHint().isEmpty());

        // another body: what was tuned no longer fits; back: it fits again
        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_BOW_IMAGE"); !target.isEmpty() && std::string(name) == "violin")
        {
            creator.setAttribute(Qt::WA_DontShowOnScreen);
            creator.resize(1500, 860);
            creator.show();
            QCoreApplication::processEvents();
            CHECK(creator.grab().save(target));
        }
        creator.selectPosition(InstrumentCreator::kPositionBody);
        auto* body = view->findChild<QComboBox*>(QStringLiteral("creatorCoreBody"));
        REQUIRE(body != nullptr);
        CHECK(body->currentData().toString() == inst.layers.front().bodyRef);
        CHECK(view->tuningHint().isEmpty());
        const QString other = QStringLiteral("lib:violin_levaggi");
        REQUIRE(body->findData(other) >= 0);
        body->setCurrentIndex(body->findData(other));
        CHECK(creator.instrument().layers.front().bodyRef == other);
        const std::shared_ptr<const SoundboardInSound> board = soundboardOf(other);
        REQUIRE(board != nullptr);
        CHECK(creator.instrument().layers.front().coreValues.integer(lk::bow::kBodyChecksum) ==
              lk::bow::bodyChecksum(lk::bow::performanceFrom(inst.layers.front().coreValues), board->bridge.get()));
        // a violin body has no bridge point for every string of a cello, but never the modes of the cello
        CHECK(view->tuningHint().contains(QStringLiteral("no longer fit")));
        CHECK_FALSE(view->findChild<QPushButton*>(QStringLiteral("creatorCoreRetune"))->isHidden());
        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_BOW_IMAGE"); !target.isEmpty() && std::string(name) == "violin")
        {
            QCoreApplication::processEvents();
            const QFileInfo info(target);
            CHECK(creator.grab().save(info.path() + QLatin1Char('/') + info.completeBaseName() + QStringLiteral("_body.") + info.suffix()));
        }
        body->setCurrentIndex(body->findData(inst.layers.front().bodyRef));
        CHECK(view->tuningHint().isEmpty());
        CHECK_FALSE(creator.changed());

        // Play as: the ways of the menu Bowing
        using PlayAs = InstrumentCreator::PlayAs;
        auto* playAs = creator.findChild<QComboBox*>(QStringLiteral("creatorPlayAs"));
        REQUIRE(playAs != nullptr);
        CHECK_FALSE(playAs->parentWidget()->isHidden());
        QStringList names;
        for (int i = 0; i < playAs->count(); ++i) names << playAs->itemText(i);
        CHECK(names == QStringList{QStringLiteral("Arco"), QStringLiteral("Spiccato"), QStringLiteral("Tremolo"), QStringLiteral("Col legno"), QStringLiteral("Pizzicato"),
                                   QStringLiteral("Legato"), QStringLiteral("Slide")});
        CHECK(creator.findChild<StringRow*>()->isHidden());  // no tuning with frets to choose
        const int lowest = bowOf(inst)->strings.front().openNote;
        const auto choose = [&](PlayAs as) {
            playAs->setCurrentIndex(playAs->findData(static_cast<int>(as)));
            Q_EMIT playAs->activated(playAs->currentIndex());
            CHECK(creator.playAs() == as);
        };
        for (const auto& [as, bit] : {std::pair{PlayAs::Normal, 0}, {PlayAs::Spiccato, kSpiccato}, {PlayAs::Tremolo, kTremolo}, {PlayAs::ColLegno, kColLegno}, {PlayAs::Pizzicato, kPizzicato}})
        {
            choose(as);
            const Pattern p = creator.previewNotes(lowest + 5);
            REQUIRE(p.notes.size() == 1);
            CHECK(p.notes.front().articulations == bit);
        }
        for (const auto& [as, bit] : {std::pair{PlayAs::Legato, kLegato}, {PlayAs::Slide, kSlide}})
        {
            choose(as);
            Pattern p = creator.previewNotes(lowest + 5);
            REQUIRE(p.notes.size() == 2);
            CHECK(p.notes[0].height == lowest + 3);
            CHECK(p.notes[1].articulations == bit);
            // on the lowest tone nothing lies below: from above; the plan binds it on one string
            p = creator.previewNotes(lowest);
            CHECK(p.notes[0].height == lowest + 2);
            const BowPlan plan = planBow(Loop{}, p, infoOf(inst));
            REQUIRE(plan.notes.size() == 2);
            CHECK(plan.notes[1].obstacle == BowObstacle::Nothing);
            CHECK(plan.previous[1] == 0);
        }
        // a way another instrument does not have
        creator.setPlayAs(PlayAs::PalmMute);
        CHECK(creator.playAs() == PlayAs::Normal);
        choose(PlayAs::Tremolo);
        Instrument guitar;
        REQUIRE(fetchInstrument(QStringLiteral("classical_guitar"), guitar));
        creator.openInstrument(guitar);
        CHECK(creator.playAs() == PlayAs::Normal);
        CHECK(playAs->findData(static_cast<int>(PlayAs::PalmMute)) >= 0);
        CHECK(playAs->findData(static_cast<int>(PlayAs::Tremolo)) < 0);
    }
}

TEST_CASE("Loop bow 36-8g: Retune in the Creator tunes with the body; a missing body; Cancel")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    // one string with two keys: the tuning of a whole violin takes minutes
    Instrument small = violin();
    lk::Values& values = small.layers.front().coreValues;
    for (const std::string_view n : {std::string_view("strings"), lk::bow::kBowPath, lk::bow::kBowPathTasto, lk::bow::kBowPathMuted, lk::bow::kBowPathTastoMuted, lk::bow::kBowSpiccato})
    {
        lk::List list = values.list(n);
        list.entries.resize(1);
        if (n == "strings") list.entries.front().set("highest", std::int64_t{1});
        values.set(std::string(n), std::move(list));
    }
    values.set("noteMax", std::int64_t{56});
    // LUMIVIZ_BOW_TUNE_FILE=<lvinst>: the same instrument for a run of InstrumentTuneTool by hand
    if (const QString target = qEnvironmentVariable("LUMIVIZ_BOW_TUNE_FILE"); !target.isEmpty()) CHECK(saveInstrument(small, target));
    InstrumentCreator creator;
    creator.openInstrument(small);
    CoreView* view = creator.coreView();
    CHECK(view->tuningHint().contains(QStringLiteral("no longer fit")));
    REQUIRE(creator.retune());
    creator.waitForTuning();
    CAPTURE(view->tuningHint().toStdString());
    CHECK(view->tuningHint() == QStringLiteral("Tuned values fit"));
    const Layer& after = creator.instrument().layers.front();
    CHECK(lk::staleTunedValues(lk::bow::coreType().table, after.coreValues).empty());
    const std::shared_ptr<const SoundboardInSound> board = soundboardOf(after.bodyRef);
    REQUIRE(board != nullptr);
    const lk::bow::BowPerformance tuned = lk::bow::performanceFrom(after.coreValues);
    CHECK(tuned.bodyChecksum == lk::bow::bodyChecksum(tuned, board->bridge.get()));
    CHECK(tuned.bodyChecksum != 0);
    REQUIRE(tuned.path.size() == 1);
    CHECK(tuned.path.front().loudest.points.size() == 2);

    // Cancel within the design
    Instrument whole = violin();
    whole.layers.front().coreValues.set("contactTasto", 0.2);
    creator.reset();
    creator.openInstrument(whole);
    REQUIRE(creator.retune());
    const lk::Values before = creator.instrument().layers.front().coreValues;
    creator.cancelTuning();
    creator.waitForTuning();
    CHECK(creator.instrument().layers.front().coreValues == before);
    CHECK(view->tuningHint().startsWith(QStringLiteral("Retune cancelled")));

    // a body that is not there: no tuning at a rigid bridge in its place
    whole.layers.front().bodyRef = QStringLiteral("lib:no_such_body");
    creator.openInstrument(whole);
    CHECK_FALSE(creator.retune());
    CHECK_FALSE(creator.isTuning());
    CHECK(view->tuningHint().startsWith(QStringLiteral("Retune failed")));
}

TEST_CASE("Loop bow 36-9d: a section — file; one player is the instrument by itself; info; what does not fit is refused")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QCoreApplication app(argc, argv);
    const Instrument four = bowtest::violinSection(4);
    const Layer& s = four.layers.front();
    REQUIRE(s.otherBodies.size() == 2);
    CHECK(playersOf(s) == 4);
    CHECK(leadSecondsOf(s) == doctest::Approx(0.1));
    CHECK(infoOf(four).leadS == doctest::Approx(0.1));
    REQUIRE(infoOf(four).bow.has_value());
    CHECK(infoOf(four).bow->players == 4);
    CHECK(infoOf(violin()).leadS == 0.0);
    CHECK(infoOf(violin()).bow->players == 1);
    CHECK(CoreView::staleOf(s).empty());
    CHECK(bodiesOf(s) == std::vector<QString>{QStringLiteral("lib:violin_stoppani"), QStringLiteral("lib:violin_levaggi"), QStringLiteral("lib:violin_klimke")});
    // every body has its own way of the strength
    CHECK_FALSE(valuesAtBody(s, 1) == valuesAtBody(s, 0));
    CHECK_FALSE(valuesAtBody(s, 2) == valuesAtBody(s, 1));

    // the file and back
    const QTemporaryDir folder;
    const QString file = folder.filePath(QStringLiteral("section.lvinst"));
    REQUIRE(saveInstrument(four, file));
    Instrument back;
    REQUIRE(loadInstrument(file, back));
    CHECK(back.layers.front().otherBodies == s.otherBodies);
    CHECK(back.layers.front().coreValues == s.coreValues);
    // a value per body is missing: not readable, like a missing value of the core
    Layer broken = s;
    broken.otherBodies.front().values.fields.pop_back();
    std::vector<std::string> errors;
    sanitizeLayer(broken, &errors);
    REQUIRE_FALSE(errors.empty());
    CHECK(errors.front().find("body 2") != std::string::npos);

    // one player: the tone of the instrument by itself bit for bit, whatever stands at the other values
    Instrument one = bowtest::violinSection(1);
    one.layers.front().coreValues.set("sectionTuning", 30.0);
    CHECK(leadSecondsOf(one.layers.front()) == 0.0);
    ToneSpec tone;
    tone.instrument = QStringLiteral("violin");
    tone.height = 69;
    tone.durationMs = 400;
    const Sound alone = renderTone(violin(), tone, 48000);
    const Sound single = renderTone(one, tone, 48000);
    REQUIRE(alone.frames() > 0);
    CHECK(single.data == alone.data);
    CHECK(single.lead == 0);
    const Sound section = renderTone(four, tone, 48000);
    CHECK(section.lead == 4800);
    CHECK(section.data != alone.data);
}

TEST_CASE("Loop bow 36-9d: a section shares a chord — nothing broken, nothing out of reach, no marker")
{
    const InstrumentInfo solo = infoOf(violin());
    const InstrumentInfo section = infoOf(bowtest::violinSection(8));
    // four notes, two of them only on the lowest string
    const Loop loop = loopWith({note(0, 4, 55), note(0, 4, 57), note(0, 4, 76), note(0, 8, 84), note(4, 4, 74), note(4, 4, 79)});
    const BowPlan alone = planBow(loop, loop.pattern.front(), solo);
    const BowPlan shared = planBow(loop, loop.pattern.front(), section);
    CHECK(std::any_of(alone.notes.begin(), alone.notes.end(), [](const BowNote& n) { return n.obstacle != BowObstacle::Nothing || n.cut || n.late; }));
    for (const BowNote& n : shared.notes)
    {
        CHECK(n.obstacle == BowObstacle::Nothing);
        CHECK_FALSE(n.cut);
        CHECK_FALSE(n.late);
        CHECK(n.stringIndex >= 0);
    }
    CHECK(at(shared, loop, 0, 55).stringIndex == at(shared, loop, 0, 57).stringIndex);
    // the long note goes on under the next chord: it is another player's
    CHECK(at(shared, loop, 0, 84).next < 0);
    // single notes: the same strings as alone
    const Loop line = loopWith({note(0, 2, 60), note(2, 2, 69), note(4, 2, 78)});
    const BowPlan a = planBow(line, line.pattern.front(), solo);
    const BowPlan b = planBow(line, line.pattern.front(), section);
    for (std::size_t i = 0; i < a.notes.size(); ++i)
    {
        CHECK(a.notes[i].stringIndex == b.notes[i].stringIndex);
        CHECK(a.notes[i].direction == b.notes[i].direction);
    }
}

TEST_CASE("Loop bow 36-9d: the lead through file, name and wave pattern")
{
    const QTemporaryDir folder;
    const QString file = folder.filePath(QStringLiteral("lead.wav"));
    const std::vector<float> values{0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f};
    REQUIRE(lumi::audio::writeWav(file, values, 48000, lumi::audio::WavDepth::Float32, false, 2).written);
    const auto back = lumi::audio::readWav(file);
    REQUIRE(back.has_value());
    CHECK(back->lead == 2);
    CHECK(back->stereo == values);
    REQUIRE(lumi::audio::writeWav(file, values, 48000, lumi::audio::WavDepth::Float32).written);
    CHECK(lumi::audio::readWav(file)->lead == 0);

    // a wave pattern whose file carries the beat 100 ms behind its start
    Loop loop = loopWith({});
    Pattern& m = loop.pattern.front();
    m.kind = PatternKind::Wave;
    m.wave.file = QStringLiteral("probe.wav");
    m.wave.leadS = 0.1;
    m.wave.referenceBpm = loop.bpm;
    loop.sanitize();
    const WaveSound wave = waveSoundOf(loop, loop.pattern.front());
    CHECK(wave.leadMs == doctest::Approx(100.0));
    CHECK(wave.offsetMs == doctest::Approx(-100.0));
    WaveSound read;
    REQUIRE(parseWaveSound(waveSoundName(wave), read));
    CHECK(read == wave);
    std::vector<float> ramp(2 * 9600);
    for (std::size_t i = 0; i < ramp.size(); ++i) ramp[i] = static_cast<float>(i / 2 + 1) / 9600.0f;
    const Sound sound = computeWave(wave, ramp, 48000, nullptr);
    CHECK(sound.lead == 4800);
    CHECK(sound.data == ramp);  // the whole file, its sample 4800 on the beat
    // without a lead the name is the one from before
    loop.pattern.front().wave.leadS = 0.0;
    CHECK_FALSE(waveSoundName(waveSoundOf(loop, loop.pattern.front())).contains(QStringLiteral("lead")));
}

TEST_CASE("Loop bow 36-9d: planning, Freeze and Bounce keep the onsets of a section")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QCoreApplication app(argc, argv);
    const QTemporaryDir own;
    setOwnInstrumentFolderForTests(own.path());
    REQUIRE(saveInstrument(bowtest::violinSection(3), own.filePath(QStringLiteral("violins.lvinst"))));
    // the clip in bar 1, its first note on the first beat
    Loop loop = loopWith({note(0, 4, 69), note(8, 4, 76)}, QStringLiteral("user:violins"));
    loop.bpm = 240.0;
    loop.channels.front().clips.front().startBar = 1;
    loop.sanitize();
    const InstrumentLookup info = instrumentInfo();
    constexpr int kRate = 48000;
    constexpr std::int64_t kLead = kRate / 10;
    const Procedure live = plane(loop, kRate, info);
    REQUIRE_FALSE(live.voices.empty());
    for (const Voice& v : live.voices) CHECK(v.lead == kLead);
    const auto tones = std::make_shared<const Sounds>(looptest::soundsWithoutEngine(live));
    for (const Voice& v : live.voices) CHECK((*tones)[static_cast<std::size_t>(v.sound)]->lead == v.lead);

    // the first pass: the clip lies in bar 1, so its lead has room; in later ones a frozen tail is not cut (FV1 a)
    const auto pass = [&](const Procedure& procedure, const Sounds& sounds) {
        std::vector<float> out(static_cast<std::size_t>(2 * live.passFrames));
        compute(procedure, sounds, 0, static_cast<int>(live.passFrames), out.data());
        return out;
    };
    const auto apart = [](const std::vector<float>& a, const std::vector<float>& b) {
        REQUIRE(a.size() == b.size());
        double most = 0.0;
        double peak = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            most = std::max(most, static_cast<double>(std::abs(a[i] - b[i])));
            peak = std::max(peak, static_cast<double>(std::abs(a[i])));
        }
        REQUIRE(peak > 0.001);
        return most / peak;
    };
    const std::vector<float> heard = pass(live, *tones);
    // something sounds before the bar line, where the clip begins
    const auto bar = static_cast<std::size_t>(kRate);  // 240 BPM: one bar is 1 s
    double before = 0.0;
    for (std::size_t i = 2 * (bar - kLead); i < 2 * bar; ++i) before = std::max(before, static_cast<double>(std::abs(heard[i])));
    CHECK(before > 0.0);

    const ClipPlace place{0, 1};
    const std::optional<Waveform> waveform = computeClip(loop, place, kRate, tones, info, {}, ClipStart::WithLead);
    REQUIRE(waveform.has_value());
    CHECK(waveform->sound.lead == kLead);
    CHECK(waveform->clipFrames == kRate);
    // by itself, for a file: from the beat on
    const std::optional<Waveform> file = computeClip(loop, place, kRate, tones, info);
    REQUIRE(file.has_value());
    CHECK(file->sound.lead == 0);
    CHECK(file->clipFrames == kRate);

    // frozen: through the folder, as the tone job fetches it
    const QTemporaryDir folder;
    setFrozenFolderForTests(folder.path());
    const QByteArray fingerprint(40, 'c');
    REQUIRE(storeFrozen(fingerprint, waveform->sound.data, kRate, waveform->sound.lead));
    Sound stored;
    std::optional<std::vector<float>> data = fetchFrozen(fingerprint, kRate, &stored.lead);
    setFrozenFolderForTests(QString());
    REQUIRE(data.has_value());
    CHECK(stored.lead == kLead);
    stored.data = std::move(*data);
    const Procedure frozen = plane(loop, kRate, info, {{{0, 1}, QString::fromLatin1(fingerprint)}});
    REQUIRE(frozen.voices.size() == 1);
    CHECK(frozen.voices.front().lead == kLead);
    CHECK(apart(heard, pass(frozen, {std::make_shared<const Sound>(stored)})) < 1e-4);

    // bounced: a wave clip in its place
    Loop bounced = loop;
    REQUIRE_FALSE(insertBounce(bounced, place, QStringLiteral("probe.wav"), *waveform).isEmpty());
    const Procedure wave = plane(bounced, kRate, info);
    const Voice* voice = nullptr;
    for (const Voice& v : wave.voices)
        if (isWaveSound(wave.soundNames[v.sound])) voice = &v;
    REQUIRE(voice != nullptr);
    CHECK(voice->lead == kLead);
    WaveSound spec;
    REQUIRE(parseWaveSound(wave.soundNames[voice->sound], spec));
    Sounds sounds(static_cast<std::size_t>(wave.soundNames.size()));
    sounds[static_cast<std::size_t>(voice->sound)] = std::make_shared<const Sound>(computeWave(spec, waveform->sound.data, kRate, nullptr));
    CHECK(apart(heard, pass(wave, sounds)) < 1e-3);
    setOwnInstrumentFolderForTests(QString());
}

TEST_CASE("Loop bow 36-9d: the Creator — Section, several bodies, Retune only where it does not fit (LUMIVIZ_CREATOR_SECTION_IMAGE)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    InstrumentCreator creator;
    creator.openInstrument(violin());
    CoreView* view = creator.coreView();
    CHECK(view->groups().front() == QStringLiteral("Section"));
    CHECK(view->groups().at(1) == QStringLiteral("Playing"));
    QSlider* players = view->sliderOf(QStringLiteral("sectionPlayers"));
    QSlider* spread = view->sliderOf(QStringLiteral("sectionTuning"));
    REQUIRE(players != nullptr);
    REQUIRE(spread != nullptr);
    CHECK(players->minimum() == 1);
    CHECK(players->maximum() == 16);
    CHECK(players->value() == 1);
    CHECK_FALSE(spread->isEnabled());
    const auto layer = [&]() -> const Layer& { return creator.instrument().layers.front(); };
    // dragging does not wait for the pictures: they follow once the slider rests
    const auto start = std::chrono::steady_clock::now();
    for (int n = 2; n <= 8; ++n) players->setValue(n);
    const double dragged = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    CAPTURE(dragged);
    CHECK(dragged < 1000.0);
    auto* peak = creator.findChild<QLabel*>(QStringLiteral("creatorPeak"));
    REQUIRE(peak != nullptr);
    const QString alone = peak->text();
    const auto rested = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    while (peak->text() == alone && std::chrono::steady_clock::now() < rested) QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents, 100);
    CHECK(peak->text() != alone);
    CHECK(layer().coreValues.integer("sectionPlayers") == 8);
    CHECK(spread->isEnabled());
    CHECK(view->tuningHint().isEmpty());  // nothing is tuned with it
    if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_SECTION_IMAGE"); !target.isEmpty())
    {
        creator.setAttribute(Qt::WA_DontShowOnScreen);
        creator.resize(1500, 860);
        creator.show();
        QCoreApplication::processEvents();
        CHECK(creator.grab().save(target));
    }

    // the bodies
    creator.selectPosition(InstrumentCreator::kPositionBody);
    const auto child = [&](const char* name) { return view->findChild<QWidget*>(QLatin1String(name)); };
    const auto press = [&](const char* name) {
        auto* button = qobject_cast<QAbstractButton*>(child(name));
        REQUIRE(button != nullptr);
        button->click();
        QCoreApplication::processEvents();  // the rows are rebuilt after the click
    };
    CHECK(view->rows() == QStringList{QStringLiteral("Body: lib:violin_stoppani · 8 players [Tuned]")});
    press("creatorCoreBodyAdd");
    press("creatorCoreBodyAdd");
    REQUIRE(layer().otherBodies.size() == 2);
    CHECK(view->rows() == QStringList{QStringLiteral("Body: lib:violin_stoppani · 3 players [Tuned]"), QStringLiteral("Body 2: lib:violin_klimke · 3 players [Changed]"),
                                      QStringLiteral("Body 3: lib:violin_levaggi · 2 players [Changed]")});
    CHECK(view->tuningHint() == QStringLiteral("violin_klimke, violin_levaggi: the tuned values do not fit"));
    if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_SECTION_IMAGE"); !target.isEmpty())
    {
        QCoreApplication::processEvents();
        const QFileInfo info(target);
        CHECK(creator.grab().save(info.path() + QLatin1Char('/') + info.completeBaseName() + QStringLiteral("_body.") + info.suffix()));
    }
    // the body of the first as a further one: its values fit there, too
    auto* second = qobject_cast<QComboBox*>(child("creatorCoreBody_2"));
    REQUIRE(second != nullptr);
    second->setCurrentIndex(second->findData(QStringLiteral("lib:violin_stoppani")));
    CHECK(layer().otherBodies.front().bodyRef == QStringLiteral("lib:violin_stoppani"));
    CHECK(view->rows().at(1).endsWith(QStringLiteral("[Tuned]")));
    press("creatorCoreBodyRemove_3");
    CHECK(layer().otherBodies.size() == 1);
    CHECK(view->tuningHint().isEmpty());
    press("creatorCoreBodyRemove_2");
    CHECK(layer().otherBodies.empty());

    // Retune: a small violin with two keys, first by itself, then with a second body
    Instrument small = violin();
    lk::Values& values = small.layers.front().coreValues;
    for (const std::string_view n : {std::string_view("strings"), lk::bow::kBowPath, lk::bow::kBowPathTasto, lk::bow::kBowPathMuted, lk::bow::kBowPathTastoMuted, lk::bow::kBowSpiccato})
    {
        lk::List list = values.list(n);
        list.entries.resize(1);
        if (n == "strings") list.entries.front().set("highest", std::int64_t{1});
        values.set(std::string(n), std::move(list));
    }
    values.set("noteMax", std::int64_t{56});
    small.layers.front().coreValues.set("sectionPlayers", std::int64_t{2});
    creator.reset();
    creator.openInstrument(small);
    REQUIRE(creator.retune());
    creator.waitForTuning();
    CHECK(view->tuningHint() == QStringLiteral("Tuned values fit"));
    CHECK(CoreView::staleOf(layer()).empty());
    // the second body: only it is tuned, the first keeps its values
    const lk::Values first = layer().coreValues;
    creator.selectPosition(InstrumentCreator::kPositionBody);
    press("creatorCoreBodyAdd");
    CHECK(view->tuningHint() == QStringLiteral("violin_klimke: the tuned values do not fit"));
    // LUMIVIZ_BOW_SECTION_TUNE_FILE=<lvinst>: the same instrument for a run of InstrumentTuneTool by hand
    if (const QString target = qEnvironmentVariable("LUMIVIZ_BOW_SECTION_TUNE_FILE"); !target.isEmpty()) CHECK(saveInstrument(creator.instrument(), target));
    REQUIRE(creator.retune());
    creator.waitForTuning();
    CHECK(view->tuningHint() == QStringLiteral("Tuned values fit"));
    REQUIRE(layer().otherBodies.size() == 1);
    CHECK(CoreView::staleOf(layer()).empty());
    for (const std::string_view n : {lk::bow::kBowPath, lk::bow::kBowPathTasto, lk::bow::kBowPathMuted, lk::bow::kBowPathTastoMuted, lk::bow::kBowSpiccato})
        CHECK(layer().coreValues.list(n) == first.list(n));
    CHECK_FALSE(valuesAtBody(layer(), 1).list(lk::bow::kBowPath) == valuesAtBody(layer(), 0).list(lk::bow::kBowPath));

    // a further body that is not there
    Instrument missing = bowtest::violinSection(3);
    missing.layers.front().otherBodies.back().bodyRef = QStringLiteral("lib:no_such_body");
    creator.reset();
    creator.openInstrument(missing);
    CHECK_FALSE(creator.retune());
    CHECK(view->tuningHint().startsWith(QStringLiteral("Retune failed: lib:no_such_body")));
}

// --- 36-10b: the bundled files (BO41 a); the double bass stays out of the repo (BO16 a) ----------------------------

namespace
{

/// The double bass and its section are in the local folder (36-10d).
QString bundledFile(const std::string& name)
{
    return (name.starts_with("double_bass") ? QStringLiteral("asset/loop/local/instruments/") : QStringLiteral("asset/loop/instruments/")) +
           QString::fromStdString(name) + QStringLiteral(".lvinst");
}

/// The instrument as the program writes it: the preset with its sources, the tuned ways from `werte/bow_path.json`, the reference.
/// `<preset>_section` (36-10c, BO42 a): eight players, the violins at their three bodies (BO39 a), viola and cello at one.
Instrument bundledBow(const std::string& name)
{
    const bool section = name.ends_with("_section");
    const std::string player = section ? name.substr(0, name.size() - std::string("_section").size()) : name;
    Instrument i = section && player == "violin" ? bowtest::violinSection(lk::bow::kSectionVoices) : bowtest::bowedInstrument(player);
    if (section) i.layers.front().coreValues.set("sectionPlayers", std::int64_t{lk::bow::kSectionVoices});
    for (const lk::bow::Preset& p : lk::bow::templates())
        if (p.name == player) i.title = QString::fromStdString(p.title) + (section ? QStringLiteral(" section") : QString());
    i.layers.front().name = i.title;
    return i;
}

/// Is the file of `name` what the program would write?
void checkBowFile(const std::string& name, const Instrument& target)
{
    const lk::ParameterTable& table = lk::bow::coreType().table;
    QFile file(bundledFile(name));
    REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), name << " not found - LUMIVIZ_BOW_INSTRUMENTS_WRITE=1");
    Instrument actual;
    REQUIRE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), actual));
    REQUIRE(actual.layers.size() == 1);
    const Layer& s = actual.layers.front();
    CHECK(actual.title == target.title);
    CHECK(s.name == target.title);
    CHECK(s.bodyRef == target.layers.front().bodyRef);
    CHECK(s.otherBodies == target.layers.front().otherBodies);
    CHECK(s.otherBodies.size() == (name == "violin_section" ? 2 : 0));  // BO39 a
    CHECK(playersOf(s) == (name.ends_with("_section") ? 8 : 1));        // BO42 a
    for (std::size_t b = 1; b <= s.otherBodies.size(); ++b)
        CHECK_MESSAGE(lk::staleTunedValues(table, valuesAtBody(s, b)).empty(), "stale - tune anew, then LUMIVIZ_BOW_INSTRUMENTS_WRITE=1");
    CHECK(actual.strings == target.strings);
    lk::Values sanitized = s.coreValues;
    CHECK(lk::sanitizeValues(table, sanitized).empty());  // completely tuned, with reference
    CHECK_MESSAGE(lk::staleTunedValues(table, s.coreValues).empty(), "stale - tune anew, then LUMIVIZ_BOW_INSTRUMENTS_WRITE=1");
    for (const lk::ParameterSpec& a : table.values)
    {
        CAPTURE(a.name);
        const lk::Value* is = s.coreValues.find(a.name);
        const lk::Value* wanted = target.layers.front().coreValues.find(a.name);
        REQUIRE(is != nullptr);
        REQUIRE(wanted != nullptr);
        CHECK_MESSAGE(*is == *wanted, "stale - LUMIVIZ_BOW_INSTRUMENTS_WRITE=1, then instrument_catalog.py");
    }
}

}  // namespace

TEST_CASE("Loop bow 36-10b: violin, viola, cello and their sections carry their preset and their tuning (LUMIVIZ_BOW_INSTRUMENTS_WRITE)")
{
    for (const std::string name : {"violin", "viola", "cello", "violin_section", "viola_section", "cello_section"})
    {
        CAPTURE(name);
        const Instrument target = bundledBow(name);
        if (qEnvironmentVariableIntValue("LUMIVIZ_BOW_INSTRUMENTS_WRITE") == 1)
        {
            QFile out(bundledFile(name));
            REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments not found - start from the project root");
            REQUIRE(out.write(QJsonDocument(asJson(target)).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(name << ".lvinst written - then instrument_catalog.py and make_instrument_credits.py");
        }
        checkBowFile(name, target);
    }
}

TEST_CASE("Loop bow 36-10c: the MIDI import gives a string ensemble to the section that plays all its notes; the loop core plays them")
{
    int argc = 1;
    char arg0[] = "IntegrationTests";
    char* argv[] = {arg0, nullptr};
    QCoreApplication app(argc, argv);
    // four voices of String Ensemble 1, a quarter each, on channels 1 to 4
    const auto fileOf = [](const std::vector<std::vector<int>>& voices, int program) {
        midi::MidiFile d;
        d.format = 1;
        d.lanes = static_cast<int>(voices.size());
        for (std::size_t v = 0; v < voices.size(); ++v)
        {
            midi::MidiVoice voice{static_cast<int>(v), 0, static_cast<int>(v), "", {}};
            for (std::size_t n = 0; n < voices[v].size(); ++n)
                voice.notes.push_back({static_cast<std::int64_t>(480 * n), static_cast<std::int64_t>(480 * n + 470), voices[v][n], 80});
            d.end = std::max(d.end, voice.notes.back().end);
            d.voices.push_back(voice);
            midi::MidiChannel channel;
            channel.channel = static_cast<int>(v);
            channel.programme.push_back({0, 0, program});
            d.channels.push_back(channel);
        }
        return d;
    };
    const std::vector<std::vector<int>> parts{{67, 72, 76, 79}, {55, 60, 53, 62}, {36, 43, 48, 52}, {30, 60, 72, 84}};
    const midi::MidiFile file = fileOf(parts, 48);
    const midi::MidiOptions options = midi::suggestion(file);
    REQUIRE(options.voices.size() == 4);
    CHECK(options.voices[0].instrument == QStringLiteral("violin_section"));
    CHECK(options.voices[1].instrument == QStringLiteral("viola_section"));  // F3 is below the violin
    CHECK(options.voices[2].instrument == QStringLiteral("cello_section"));
    CHECK(options.voices[3].instrument == QStringLiteral("synth_strings"));  // F#1 is below the cello: no section plays it all
    CHECK(midi::suggestion(fileOf(parts, 49)).voices[0].instrument == QStringLiteral("violin_section"));
    CHECK(midi::suggestion(fileOf(parts, 50)).voices[0].instrument == QStringLiteral("synth_strings"));  // Synth Strings 1 stay
    CHECK(midi::suggestion(fileOf(parts, 40)).voices[0].instrument == QStringLiteral("violin"));
    CHECK(midi::programFor(QStringLiteral("violin_section")) == 48);  // and back

    const Loop loop = midi::asLoop(file, options).loop;
    constexpr int kRate = 48000;
    const Procedure procedure = plane(loop, kRate, instrumentInfo());
    const Sounds sounds = looptest::soundsWithoutEngine(procedure);
    for (const char* name : {"violin_section", "viola_section", "cello_section"})
    {
        CAPTURE(name);
        int notes = 0;
        for (const Voice& v : procedure.voices)
        {
            const std::size_t at = static_cast<std::size_t>(v.sound);
            if (!procedure.soundNames[at].startsWith(QStringLiteral("inst:") + QLatin1String(name) + QLatin1Char(':'))) continue;
            ++notes;
            CHECK(v.lead == kRate / 10);  // the onsets around the beat (BO38 a)
            REQUIRE(sounds[at] != nullptr);
            float peak = 0.0f;
            for (const float x : sounds[at]->data) peak = std::max(peak, std::abs(x));
            CHECK(peak > 0.01f);
        }
        CHECK(notes == 4);
    }
}

TEST_CASE("Loop bow 36-10d: the double bass and its section, only on this computer (LUMIVIZ_LOCAL_BASS_WRITE)")
{
    int argc = 1;
    char arg0[] = "IntegrationTests";
    char* argv[] = {arg0, nullptr};
    QCoreApplication app(argc, argv);
    // LUMIVIZ_LOCAL_BASS_WRITE=1 with LUMIVIZ_EXTRA_BODIES=<folder of double_bass.lvinstbody and its bow_path.json>
    const QDir local(QStringLiteral("asset/loop/local"));
    const bool write = qEnvironmentVariableIntValue("LUMIVIZ_LOCAL_BASS_WRITE") == 1;
    if (write)
    {
        const QDir from(qEnvironmentVariable("LUMIVIZ_EXTRA_BODIES"));
        REQUIRE_MESSAGE(from.exists(QStringLiteral("double_bass.lvinstbody")), "LUMIVIZ_EXTRA_BODIES names the folder of the body");
        REQUIRE(QDir().mkpath(local.filePath(QStringLiteral("instruments"))));
        REQUIRE(QDir().mkpath(local.filePath(QStringLiteral("instrument_bodies"))));
        const std::vector<std::pair<QString, QString>> copies = {
            {QStringLiteral("double_bass.lvinstbody"), QStringLiteral("instrument_bodies/double_bass.lvinstbody")},
            {QStringLiteral("double_bass.lvinstbodyfit"), QStringLiteral("instrument_bodies/double_bass.lvinstbodyfit")},
            {QStringLiteral("bow_path.json"), QStringLiteral("bow_path.json")}};
        for (const auto& [source, target] : copies)
        {
            QFile::remove(local.filePath(target));
            REQUIRE(QFile::copy(from.filePath(source), local.filePath(target)));
        }
    }
    if (!write && !local.exists(QStringLiteral("instruments/double_bass.lvinst")))
    {
        MESSAGE("no double bass on this computer: its files are not in the repo (BO16 a)");
        return;
    }
    // the level at the reference, like asset/loop/instrument_levels.py for the bundled ones
    const std::vector<std::pair<std::string, double>> basses = {{"double_bass", 11.6829}, {"double_bass_section", 7.7965}};  // -34.751 and -31.238 LUFS at 1.0
    for (const auto& [name, level] : basses)
    {
        CAPTURE(name);
        Instrument target = bundledBow(name);
        target.kind = QStringLiteral("bass");  // the standard probe then plays from C2, where the instrument is at home
        target.loudness = level;
        target.description = QStringLiteral("Only on this computer: the licence of the measured body (Rau et al. 2023) is not settled.");
        if (write)
        {
            QFile out(bundledFile(name));
            REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
            REQUIRE(out.write(QJsonDocument(asJson(target)).toJson(QJsonDocument::Compact)) > 0);
            MESSAGE(name << ".lvinst written to asset/loop/local");
        }
        checkBowFile(name, target);
        Instrument actual;
        REQUIRE(loadInstrument(bundledFile(name), actual));
        CHECK(actual.loudness == doctest::Approx(level));
        CHECK(findInstrument(QString::fromStdString(name)) == nullptr);  // the tests see only what the repo holds
        CHECK_FALSE(isLocalInstrument(QString::fromStdString(name)));
        // as in the program: found with its body, and a package names it as missing instead of taking it along
        const bool before = localInstruments();
        setLocalInstruments(true);
        CHECK(isLocalInstrument(QString::fromStdString(name)));
        CHECK(QFileInfo::exists(soundboardFile(QStringLiteral("lib:double_bass"))));
        CHECK(lumi::package::findingOfRef(lumi::package::Kind::Instrument, QString::fromStdString(name), QString()) == lumi::package::Finding::Missing);
        CHECK(lumi::package::findingOfRef(lumi::package::Kind::Instrument, QStringLiteral("cello"), QString()) == lumi::package::Finding::Bundled);
        CHECK_FALSE(isLocalInstrument(QStringLiteral("cello")));
        setLocalInstruments(before);
    }
}
