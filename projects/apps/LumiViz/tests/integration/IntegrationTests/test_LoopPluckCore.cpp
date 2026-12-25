/**
 ****************************************************************************************
 * @file   test_LoopPluckCore.cpp
 * @brief  Tests: the app plays the core `pluckedString` with a string set (stage 34k-8e, ZG2 a, EX1 a)
 *
 * @details
 * - 34k-8e-1 (S240): an instrument with a core layer whose core supports a string set (guitar, lute, oud)
 *   takes open strings, scale length, fretless and the limit of the frets from the core (`adoptCoreStrings`); the file
 *   carries only capo, string choice and strum of that; a note is reachable up to the limit of the instrument.
 * - 34k-8e-2 (S240): the job from the spec of the tone (`jobAtBridge`) equals one built by hand: direction,
 *   palm mute, tapping, flageolet (fret at the fretted position), chain with legato and slide, bend and vibrato as lanes,
 *   onset, offset, harp without an articulation; the tone of the app is bit for bit the tone of the core with this job; the
 *   lanes in the editor according to the info of the core (EX1 a).
 * - 34k-8e-3 (S240): the instrument as a file of its own, loaded as in the program, through planning (string choice,
 *   chain as one tone `:p1`) and compute core; the links play nothing without a layer with Own note, a note above the
 *   limit gets no string.
 * - 34k-8f-1 (S240): the instrument editor with a lute of the core: eight tab lines, typing frets up to the limit of the
 *   instrument (12, less with a capo); `LUMIVIZ_EDITOR_CORE_IMAGE=<datei.png>` stores an image.
 * - 34k-8f-2 (S240, GR1 a): guard: for every instrument of the core with a string set there is a bundled collection
 *   with exactly its tuning; only chord diagrams within the limit (fewer with a capo); the window Chords with a lute of the
 *   core. `LUMIVIZ_CHORD_CORE_IMAGE=<datei.png>` stores an image.
 * - 34k-8f-3 (S240, sketch approved): the creator with a lute of the core: the Tuning row names the core and locks
 *   its set, Capo and String choice stay (saved and loaded again), no Tremolo arm, Frets 12; Play as
 *   Hammer-on plays two notes. `LUMIVIZ_CREATOR_CORE_VALUES_IMAGE=<datei.png>` stores an image.
 * - 34k-8g-1 (S241): measurement case `LUMIVIZ_8G_MEASUREMENT=<file.md>`: all articulations (down, up, palm mute,
 *   flageolet, tapping, hammer-on, pull-off, slide, bend, vibrato, strum down / up, with capo) on guitar, lute, oud
 *   through planning and compute core: loudness, peak, compute time; without the variable only a message.
 * - GS-5-1 (S258, GS12 a): the switch lanes of a pattern set the lanes of the core at the start of every note: the
 *   pedals of the harp; without points every tone is named as before.
 * - GS-5-4 (S259, GS13 a): *Harmonic* on the harp: the planning gives partial 2 (name `:h2`, job to the core).
 * - GS-5-5 (S259, GS14 a): *Let ring* on the harp: until the next pluck of the same string under the diagram or until the
 *   change of its pedal, like the string plan across the seam of the pass.
 * - GS-5-3 (S258, GS15 a): the instrument editor with the lane Pedals of the harp: change, suggestion, red notes, the
 *   window through a click into the lane. `LUMIVIZ_HARP_PEDALS_IMAGE=<datei.png>` stores an image.
 * - S304 (31g, RG1 a, RG2 a): the registers of the harpsichord: info, the manual on the note through file, planning and
 *   tone, silent without a register; the instrument editor with the five lanes, the menu Manual and the hint line.
 *   `LUMIVIZ_HARPSICHORD_REGISTER_IMAGE=<datei.png>` stores an image.
 *
 * Without a window; the 8e-2 cases compute tones of the core with body (a few seconds).
 ****************************************************************************************
 */
#include <doctest.h>

#include "PluckInstrument.hpp"
#include "InstrumentCore/Strike.hpp"
#include "InstrumentCore/Resampler.hpp"
#include "loop/Soundboard.hpp"
#include "LoopWithoutEngine.hpp"  // soundsWithoutEngine
#include "loop/Chord.hpp"
#include "loop/ChordWindow.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/StringRow.hpp"
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/StringSets.hpp"
#include "loop/StringPlan.hpp"
#include "loop/BridgeTone.hpp"
#include "loop/StrumRow.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QContextMenuEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QRadioButton>
#include "UI/widgets/OperationHelp.hpp"
#include "InstrumentModels/pluck/Pedals.hpp"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QKeyEvent>
#include <QLabel>
#include <QSettings>
#include <QJsonObject>
#include <QString>
#include <QTemporaryDir>

#include "AudioCore/Loudness.hpp"
#include "loop/Articulation.hpp"
#include "loop/TimeLane.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using lumi::loop::Instrument;
using lumi::loop::StringSet;

TEST_CASE("Loop 34k-8e-1 String set from the core (ZG2 a)")
{
    const QJsonObject inst = plucktest::tunedInstruments();

    // guitar, lute, oud: the set of the core; capo, string choice and strum stay
    struct Case
    {
        const char* name;
        int frets;
        bool fretless;
        double scaleLengthMm;
    };
    for (const Case& f : {Case{"classical_guitar", 19, false, 650.0}, Case{"lute", 12, false, 625.0}, Case{"oud", 16, true, 600.0}})  // Oud GS7-3-1 a (S260)
    {
        CAPTURE(f.name);
        Instrument i = plucktest::pluckInstrument(f.name, inst, QStringLiteral("lib:") + QString::fromLatin1(f.name));
        REQUIRE(lumi::loop::stringsFromCore(i));
        const lumi::core_models::CoreStringSet set = lumi::loop::coreStringSet(i);
        REQUIRE(set.isStringSet());
        CHECK_FALSE(i.strings.isStringInstrument());  // the helper does not adopt by itself
        i.strings.capo = 2;
        i.strings.choice = lumi::loop::StringChoice::Hand;
        i.strings.strum.spreadMs = 12.0;
        i.strings.tremoloArmDownHt = 2.0;  // a tremolo arm the core does not have is dropped
        i.strings.openNote = {40, 45};      // whatever else the file names is lost
        lumi::loop::adoptCoreStrings(i);
        CHECK(i.strings.openNote == set.openStrings);
        CHECK(i.strings.scaleLengthMm == doctest::Approx(f.scaleLengthMm));
        CHECK(i.strings.fretless == f.fretless);
        CHECK(i.strings.frets == f.frets);
        CHECK(i.strings.tremoloArmDownHt == 0.0);
        CHECK(i.strings.tremoloArmUpHt == 0.0);
        CHECK(i.strings.capo == 2);
        CHECK(i.strings.choice == lumi::loop::StringChoice::Hand);
        CHECK(i.strings.strum.spreadMs == doctest::Approx(12.0));

        // the file: only capo, string choice, strum; when read it is the same instrument
        const QJsonObject o = lumi::loop::asJson(i);
        const QJsonObject strings = o.value(QStringLiteral("strings")).toObject();
        CHECK(strings.contains(QStringLiteral("capo")));
        CHECK(strings.contains(QStringLiteral("stringChoice")));
        CHECK(strings.contains(QStringLiteral("strum")));
        for (const char* path : {"open", "scale", "fretless", "tremoloDown", "tremoloUp"})
        {
            CAPTURE(path);
            CHECK_FALSE(strings.contains(QString::fromLatin1(path)));
        }
        Instrument loaded;
        REQUIRE(lumi::loop::fromJson(o, loaded));
        CHECK(loaded.strings == i.strings);
        CHECK(loaded == i);

        // reachable up to the limit of the instrument, counted without the capo; with capo 2, frets − 2 remain
        // above it
        const int highest = static_cast<int>(set.openStrings.size()) - 1;
        const int empty = set.openStrings.back();
        CHECK(lumi::loop::highestFret(i.strings) == f.frets - 2);
        CHECK(lumi::loop::grabbableOn(i.strings, highest, empty + f.frets));
        CHECK_FALSE(lumi::loop::grabbableOn(i.strings, highest, empty + f.frets + 1));
        i.strings.capo = 0;
        CHECK(lumi::loop::grabbableOn(i.strings, highest, empty + f.frets));
        CHECK_FALSE(lumi::loop::grabbableOn(i.strings, highest, empty + f.frets + 1));
        // an artificial flageolet only as long as the node lies on the fretboard
        CHECK(lumi::loop::flageoletOn(i.strings, highest, empty + f.frets).partial > 0);
        CHECK(lumi::loop::flageoletOn(i.strings, highest, empty + f.frets + 1).partial == 0);
    }

    // harp and harpsichord: no string set of the core; the strings stay as they are
    for (const char* name : {"concert_harp", "harpsichord"})
    {
        CAPTURE(name);
        Instrument i = plucktest::pluckInstrument(name, inst, {});
        CHECK_FALSE(lumi::loop::stringsFromCore(i));
        CHECK_FALSE(lumi::loop::coreStringSet(i).isStringSet());
        lumi::loop::adoptCoreStrings(i);
        CHECK(i.strings == StringSet{});
    }

    // an instrument without a core: no limit of the instrument, 24 frets from the capo as before
    StringSet guitar;
    guitar.openNote = {40, 45, 50, 55, 59, 64};
    guitar.capo = 3;
    CHECK(lumi::loop::highestFret(guitar) == lumi::loop::kFretsMax);
    CHECK(lumi::loop::grabbableOn(guitar, 5, 64 + 3 + lumi::loop::kFretsMax));
    CHECK_FALSE(lumi::loop::grabbableOn(guitar, 5, 64 + 3 + lumi::loop::kFretsMax + 1));

    // the string choice respects the limit: on the lute E5 (76) lies on no string within 12 frets
    Instrument lute = plucktest::pluckInstrument("lute", inst, {});
    lumi::loop::adoptCoreStrings(lute);
    const int highestOpen = lute.strings.openNote.back();
    bool anywhere = false;
    for (int s = 0; s < lute.strings.count(); ++s) anywhere = anywhere || lumi::loop::grabbableOn(lute.strings, s, highestOpen + 13);
    CHECK_FALSE(anywhere);
}

namespace
{
namespace lk = lumi::core_models;

/// A note like `core::singleNote` at 48 kHz, held for `end` frames, on `stringIndex` at `fret`.
lk::ToneJob note(int height, int stringIndex, int fret, lk::Frames end = 48000, int velocityLevel = 0)
{
    lk::ToneJob a = lk::singleNote(height, lumi::loop::toneHz(height), velocityLevel, end, 0, 48000.0);
    a.notes.front().stringIndex = stringIndex;
    a.notes.front().fret = fret;
    return a;
}

/// A slurred link after the last note: the previous one ends at `start`.
void term(lk::ToneJob& a, lk::Frames start, int height, int fret, lk::Slur slur)
{
    lk::ChainNote n = a.notes.back();
    a.notes.back().end = start;
    n.start = start;
    n.note = height;
    n.hz = lumi::loop::toneHz(height);
    n.fret = fret;
    n.slur = slur;
    n.tapped = false;
    n.partial = 1;
    a.notes.push_back(n);
}
}  // namespace

TEST_CASE("Loop 34k-8e-2 Job from the spec of the tone (ZG1 a; ZG3 b)")
{
    using lumi::loop::ToneSpec;
    const QJsonObject inst = plucktest::tunedInstruments();
    Instrument guitar = plucktest::pluckInstrument("classical_guitar", inst, QStringLiteral("lib:classical_guitar"));
    lumi::loop::adoptCoreStrings(guitar);
    REQUIRE(guitar.strings.openNote == std::vector<int>{40, 45, 50, 55, 59, 64});
    const lumi::loop::Layer& s = guitar.layers.front();
    REQUIRE(lumi::loop::corePlaysStrings(s));
    REQUIRE(lumi::loop::layerFollowsString(s));
    const auto job = [&](const ToneSpec& a, int tone, std::int64_t onset = 0) {
        return lumi::loop::jobAtBridge(guitar, s, tone, lumi::loop::toneHz(tone), &a, 48000, onset, 48000, 48000);
    };
    ToneSpec g;  // G string (3), 2nd fret
    g.instrument = QStringLiteral("x");
    g.height = 57;
    g.durationMs = 1000;
    g.stringIndex = 3;

    SUBCASE("Down; Up; Palm mute; Tapping")
    {
        CHECK(job(g, 57) == note(57, 3, 2));
        ToneSpec up = g;
        up.direction = lumi::loop::Direction::Up;
        lk::ToneJob e = note(57, 3, 2);
        e.notes.front().direction = lk::StrokeDirection::Up;
        CHECK(job(up, 57) == e);
        ToneSpec pm = g;
        pm.articulations = lumi::loop::kPalmMute | lumi::loop::kTapping;
        e = note(57, 3, 2);
        e.notes.front().damped = true;
        e.notes.front().tapped = true;
        CHECK(job(pm, 57) == e);
    }
    SUBCASE("Flageolet: the fret counts the fretted position")
    {
        ToneSpec h = g;  // E string (5), natural at the 12th fret: sounds 76, fingered open
        h.stringIndex = 5;
        h.height = 76;
        h.partial = 2;
        lk::ToneJob e = note(76, 5, 0);
        e.notes.front().partial = 2;
        CHECK(job(h, 76) == e);
        h.height = 64 + 2 + 19;  // fretted at the 2nd fret, partial 3
        h.partial = 3;
        e = note(85, 5, 2);
        e.notes.front().partial = 3;
        CHECK(job(h, 85) == e);
    }
    SUBCASE("Chain: Hammer-on then Slide back; velocity level; onset; offset")
    {
        ToneSpec k = g;
        k.velocityLevel = -6;
        k.contour = {{250, 59, false}, {500, 57, true}, {1200, 60, false}};  // the last one lies behind the end
        lk::ToneJob e = note(57, 3, 2, 48000, -6);
        term(e, 12000, 59, 4, lk::Slur::Legato);
        term(e, 24000, 57, 2, lk::Slur::Slide);
        CHECK(job(k, 57) == e);
        CHECK(lk::checkJob(job(k, 57)).empty());
        // the layer starts 100 ms later: the changes move forward, the end counts from the onset
        e = note(57, 3, 2, 48000, -6);
        term(e, 12000 - 4800, 59, 4, lk::Slur::Legato);
        term(e, 24000 - 4800, 57, 2, lk::Slur::Slide);
        CHECK(job(k, 57, 4800) == e);
        // an offset layer: without string and fret, the chain higher by the offset
        e = note(69, -1, -1, 48000, -6);
        term(e, 12000, 71, -1, lk::Slur::Legato);
        term(e, 24000, 69, -1, lk::Slur::Slide);
        CHECK(job(k, 69) == e);
        // palm mute stays on over the chain, a tapped head does not slur the links to it
        k.articulations = lumi::loop::kPalmMute | lumi::loop::kTapping;
        const lk::ToneJob sympathetic = job(k, 57);
        REQUIRE(sympathetic.notes.size() == 3);
        CHECK(sympathetic.notes[0].tapped);
        CHECK(sympathetic.notes[1].damped);
        CHECK_FALSE(sympathetic.notes[1].tapped);
    }
    SUBCASE("Bend and Vibrato as lanes but not Pitch")
    {
        ToneSpec b = g;
        b.bend = {{0, 0}, {200, 4}};
        b.vibrato = {{100, 30}};
        b.pitch = {{0, 100}};
        b.coreTracks = {};
        lk::ToneJob e = note(57, 3, 2);
        e.lanes.push_back({std::string(lk::lane::kBend), {{0, 0.0}, {9600, 200.0}}});
        e.lanes.push_back({std::string(lk::lane::kVibrato), {{4800, 30.0}}});
        CHECK(job(b, 57) == e);
    }
    SUBCASE("Harp: it does not read string and fret; there is no articulation and no chain")
    {
        const Instrument harp = plucktest::pluckInstrument("concert_harp", inst, {});
        const lumi::loop::Layer& h = harp.layers.front();
        CHECK_FALSE(lumi::loop::corePlaysStrings(h));
        CHECK_FALSE(lumi::loop::layerFollowsString(h));
        ToneSpec a = g;
        a.direction = lumi::loop::Direction::Up;
        a.contour = {{250, 59, false}};
        a.bend = {{0, 0}, {200, 4}};
        CHECK(lumi::loop::jobAtBridge(harp, h, 57, lumi::loop::toneHz(57), &a, 48000, 0, 48000, 48000) ==
              lk::singleNote(57, lumi::loop::toneHz(57), 0, 48000, 0, 48000.0));
    }
    SUBCASE("Lanes in the editor by the info of the core (EX1 a)")
    {
        CHECK_FALSE(lumi::loop::carriesLane(guitar, lumi::loop::ControlLane::Expression));
        CHECK_FALSE(lumi::loop::carriesLane(guitar, lumi::loop::ControlLane::Pitch));
        CHECK(lumi::loop::carriesLane(guitar, lumi::loop::ControlLane::Vibrato));
        CHECK_FALSE(lumi::loop::carriesLane(guitar, lumi::loop::ControlLane::Sustain));
        // a layer with Own note next to it carries it as before
        Instrument sympathetic = guitar;
        sympathetic.layers.push_back(lumi::loop::Layer{});
        CHECK(lumi::loop::carriesLane(sympathetic, lumi::loop::ControlLane::Expression));
        CHECK(lumi::loop::carriesLane(sympathetic, lumi::loop::ControlLane::Pitch));
    }
}

TEST_CASE("Loop 34k-8e-2 the tone of the app is the tone of the core (bit for bit)")
{
    using lumi::loop::ToneSpec;
    const QJsonObject inst = plucktest::tunedInstruments();
    Instrument guitar = plucktest::pluckInstrument("classical_guitar", inst, QStringLiteral("lib:classical_guitar"));
    lumi::loop::adoptCoreStrings(guitar);
    const lumi::loop::Layer& s = guitar.layers.front();
    const std::shared_ptr<const lumi::core_models::ToneCore> core = lumi::loop::toneCoreFor(s);
    REQUIRE(core != nullptr);
    const std::shared_ptr<const lumi::loop::SoundboardInSound> noiseFloor = lumi::loop::soundboardOf(s.bodyRef);
    REQUIRE(noiseFloor != nullptr);
    constexpr int kRate = 48000;
    const auto limit = static_cast<std::int64_t>(lumi::loop::kToneMaxSeconds * kRate);

    ToneSpec g;
    g.instrument = QStringLiteral("x");
    g.height = 57;
    g.durationMs = 1000;
    g.stringIndex = 3;
    ToneSpec chain = g;  // hammer-on, slide, bend and vibrato, with up and palm mute
    chain.direction = lumi::loop::Direction::Up;
    chain.articulations = lumi::loop::kPalmMute;
    chain.contour = {{250, 59, false}, {500, 57, true}};
    chain.bend = {{600, 0}, {800, 4}};
    chain.vibrato = {{0, 20}};
    ToneSpec flageolet = g;
    flageolet.stringIndex = 5;
    flageolet.height = 76;
    flageolet.partial = 2;
    for (const ToneSpec* a : {&g, &chain, &flageolet})
    {
        CAPTURE(a->height);
        CAPTURE(a->contour.size());
        lumi::core_models::ToneJob job =
            lumi::loop::jobAtBridge(guitar, s, a->height, lumi::loop::toneHz(a->height), a, std::llround(a->durationMs * kRate / 1000.0), 0, kRate, kRate);
        job.bridge = noiseFloor->bridge;
        std::vector<float> target = lumi::core_models::resample(lumi::loop::computeBridgeTone(*core, job, *noiseFloor, limit).stereo, 2, kRate, kRate);
        const lumi::loop::Sound actual = lumi::loop::renderTone(guitar, *a, kRate);
        REQUIRE(actual.frames() > kRate);
        CHECK(actual.data == target);
        MESSAGE(a->height << " with " << a->contour.size() << " changes: " << static_cast<double>(actual.frames()) / kRate << " s");
    }
    // the articulation reaches the tone: up, the chain and the flageolet sound different from the note itself
    const lumi::loop::Sound note = lumi::loop::renderTone(guitar, g, kRate);
    ToneSpec up = g;
    up.direction = lumi::loop::Direction::Up;
    CHECK(lumi::loop::renderTone(guitar, up, kRate).data != note.data);
    CHECK(lumi::loop::renderTone(guitar, chain, kRate).data != note.data);
}

TEST_CASE("Loop 34k-8e-3 the instrument in the program: file; planning; loop core")
{
    using namespace lumi::loop;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    setOwnInstrumentFolderForTests(folder.path());
    struct Restore
    {
        ~Restore() { setOwnInstrumentFolderForTests(QString()); }
    } back;

    // the file: saved without the set, loaded with the set of the core
    const QJsonObject inst = plucktest::tunedInstruments();
    Instrument guitar = plucktest::pluckInstrument("classical_guitar", inst, QStringLiteral("lib:classical_guitar"));
    adoptCoreStrings(guitar);
    REQUIRE(saveInstrument(guitar, folder.filePath(QStringLiteral("kern_gitarre.lvinst"))));
    const QString name = QStringLiteral("user:kern_gitarre");
    Instrument loaded;
    REQUIRE(fetchInstrument(name, loaded));
    Instrument expected = guitar;  // loading sets name and title from the file
    expected.name = name;
    expected.title = QStringLiteral("kern_gitarre");
    CHECK(loaded == expected);
    const InstrumentLookup info = instrumentInfo();
    CHECK(info(name).strings == guitar.strings);
    CHECK(info(name).velocityLevelInName);

    // a run: A3 on the G string, hammer-on to B3, slide back; plus C6, above the 19th fret of the E string
    Loop loop;  // 120 BPM: a step 125 ms
    Pattern m;
    m.name = QStringLiteral("Lauf");
    m.kind = PatternKind::Instrument;
    m.instrument = name;
    m.bars = 1;
    Note hammer{2, 2, 59};
    hammer.articulations = kLegato;
    Note slide{4, 4, 57};
    slide.articulations = kSlide;
    m.notes = {Note{0, 2, 57}, hammer, slide, Note{10, 4, 84}};
    loop.pattern.push_back(m);
    loop.channels = {{QStringLiteral("Gitarre"), true, {{m.name, 0, 1}}}};
    loop.sanitize();

    const std::vector<ClipTones> tones = tonesInChannel(loop, 0, info);
    REQUIRE(tones.size() == 1);
    REQUIRE(tones[0].size() == 1);
    const std::vector<PlannedTone>& round = tones[0][0];
    REQUIRE(round.size() == 4);
    REQUIRE(round[0].extra.size() == 1);
    const ToneSpec& stringIndex = round[0].extra.front();
    CHECK(stringIndex.part == TonePart::Following);
    CHECK(stringIndex.stringIndex == 3);
    CHECK(stringIndex.contour == std::vector<ToneChange>{{250, 59, false}, {500, 57, true}});
    // the job of the head: three notes on the G string, slurred
    const Layer& s = loaded.layers.front();
    const lumi::core_models::ToneJob a = jobAtBridge(loaded, s, 57, toneHz(57), &stringIndex, std::llround(stringIndex.durationMs * 48.0), 0, 48000, 48000);
    REQUIRE(a.notes.size() == 3);
    CHECK(a.notes[1].slur == lumi::core_models::Slur::Legato);
    CHECK(a.notes[2].slur == lumi::core_models::Slur::Slide);
    for (const lumi::core_models::ChainNote& n : a.notes) CHECK(n.stringIndex == 3);
    // C6 lies on no string within 19 frets: to the core without string and fret
    const lumi::core_models::ToneJob high = jobAtBridge(loaded, s, 84, toneHz(84), &round[3], 48000, 0, 48000, 48000);
    CHECK(high.notes.front().stringIndex == -1);
    CHECK(high.notes.front().fret == -1);

    // the sounds as in the program: the tone of the string is the tone of the chain, the links play nothing (no layer
    // with Own note)
    const Procedure procedure = plane(loop, 48000, info);
    const Sounds sounds = looptest::soundsWithoutEngine(procedure);
    REQUIRE(sounds.size() == static_cast<std::size_t>(procedure.soundNames.size()));
    int following = 0, own = 0;
    for (qsizetype i = 0; i < procedure.soundNames.size(); ++i)
    {
        ToneSpec t;
        REQUIRE(parseTone(procedure.soundNames[i], t));
        CAPTURE(procedure.soundNames[i].toStdString());
        const std::shared_ptr<const Sound>& k = sounds[static_cast<std::size_t>(i)];
        REQUIRE(k != nullptr);
        double peak = 0.0;
        for (const float v : k->data) peak = std::max(peak, std::abs(static_cast<double>(v)));
        if (t.part == TonePart::Following)
        {
            ++following;
            CHECK(peak > 1e-3);
            CHECK(k->data == renderTone(guitar, t, 48000).data);
        }
        else if (t.part == TonePart::Own)
        {
            ++own;
            CHECK(peak == 0.0);
        }
        MESSAGE(procedure.soundNames[i].toStdString() << ": peak " << peak);
    }
    CHECK(following == 1);
    CHECK(own > 0);  // head and links each with their layers with Own note (equal names appear once)

    // the compute core plays the pass
    REQUIRE(procedure.passFrames > 0);
    std::vector<float> out(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
    compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), out.data());
    double peak = 0.0;
    for (const float v : out) peak = std::max(peak, std::abs(static_cast<double>(v)));
    CHECK(peak > 1e-3);
}

TEST_CASE("Loop GS-5-1 Switch lanes reach the core: the pedals of the harp (GS12 a)")
{
    // The switch lanes of a pattern set the lanes of the core at the start of every note (`switchesAtOnset`): the info
    // names the switches of the core layer with the range of their spec in the table; before the first point the table
    // applies; without points every tone is named as before; the tone of the app is computed under the diagram of the lane.
    using namespace lumi::loop;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    setOwnInstrumentFolderForTests(folder.path());
    struct Restore
    {
        ~Restore() { setOwnInstrumentFolderForTests(QString()); }
    } back;
    const QJsonObject inst = plucktest::tunedInstruments();
    const Instrument harp = plucktest::pluckInstrument("concert_harp", inst, QStringLiteral("lib:concert_harp"));
    REQUIRE(saveInstrument(harp, folder.filePath(QStringLiteral("kern_harfe.lvinst"))));
    const QString name = QStringLiteral("user:kern_harfe");
    const InstrumentLookup info = instrumentInfo();
    const InstrumentInfo a = info(name);
    CHECK_FALSE(a.strings.isStringInstrument());
    for (const char* p : {"pedalA", "pedalB", "pedalC", "pedalD", "pedalE", "pedalF", "pedalG"})
    {
        CAPTURE(p);
        const auto k = std::find_if(a.switches.begin(), a.switches.end(), [&](const CoreSwitch& s) { return s.name == QLatin1String(p); });
        REQUIRE(k != a.switches.end());
        CHECK(k->from == -1.0);
        CHECK(k->to == 1.0);
        CHECK(k->integer);
    }
    for (const CoreSwitch& s : a.switches) CHECK(s.name != QLatin1String("bend"));  // control lanes are not switches

    // one bar: D♭4 at 0, 4 and 8; pedalC from 0 at ♯ (rounded from 1.4), from 4 at ♮; pedalD from 4 at ♭; pedalE
    // without points
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("Pedale");
    m.kind = PatternKind::Instrument;
    m.instrument = name;
    m.bars = 1;
    m.notes = {Note{0, 2, 61}, Note{4, 2, 61}, Note{8, 2, 61}};
    loop.pattern.push_back(m);
    loop.channels = {{QStringLiteral("Harfe"), true, {{m.name, 0, 1}}}};
    loop.sanitize();
    const Pattern without = loop.pattern.front();
    loop.pattern.front().timeLanes.switchControl = {SwitchLane{QStringLiteral("pedalD"), {{4.0, -1.0}}},
                                               SwitchLane{QStringLiteral("pedalC"), {{0.0, 1.4}, {4.0, 0.0}}},
                                               SwitchLane{QStringLiteral("pedalE"), {}}};
    const Pattern& sympathetic = loop.pattern.front();
    CHECK(playsPerOccurrence(sympathetic));
    CHECK_FALSE(playsPerOccurrence(without));
    CHECK(switchesAtOnset(sympathetic, 0, a.switches) == std::vector<CoreLaneValue>{{QStringLiteral("pedalC"), 1.0}});
    CHECK(switchesAtOnset(sympathetic, 1, a.switches) ==
          std::vector<CoreLaneValue>{{QStringLiteral("pedalC"), 0.0}, {QStringLiteral("pedalD"), -1.0}});
    CHECK(switchesAtOnset(sympathetic, 1, {}).empty());  // an instrument without these switches: no effect
    // without points the same tone as before (bit for bit the same name)
    for (std::size_t i = 0; i < without.notes.size(); ++i)
        CHECK(toneSound(toneInClip(loop, without, 1, 0, i, a)) == toneSound(toneInClip(loop, without, 1, 0, i, a.velocityLevelInName)));

    // the planning names the tones with the values, and the tone is computed under the diagram
    const Procedure procedure = plane(loop, 48000, info);
    int withD = 0;
    for (const QString& k : procedure.soundNames) withD += k.contains(QStringLiteral("pedalD=-1")) ? 1 : 0;
    CHECK(withD == 1);  // the notes at 4 and 8 are equal and appear once
    const ToneSpec front = toneInClip(loop, sympathetic, 1, 0, 0, a), rear = toneInClip(loop, sympathetic, 1, 0, 1, a);
    const Layer& s = harp.layers.front();
    const lumi::core_models::ToneJob av = jobAtBridge(harp, s, 61, toneHz(61), &front, 24000, 0, 48000, 48000);
    const lumi::core_models::ToneJob ah = jobAtBridge(harp, s, 61, toneHz(61), &rear, 24000, 0, 48000, 48000);
    const lumi::core_models::CoreType* type = lumi::core_models::cores().type("pluckedString");
    REQUIRE(type != nullptr);
    namespace kz = lumi::core_models::pluck;
    const kz::PluckPerformance performance = kz::performanceFrom(s.coreValues);
    CHECK(kz::diagramFrom(performance, av) == kz::Pedals{1, 0, 0, 0, 0, 0, 0});
    CHECK(kz::diagramFrom(performance, ah) == kz::Pedals{0, -1, 0, 0, 0, 0, 0});
    // D♭4 on the C string at ♯ against the D string at ♭: another bridge point, another tone
    CHECK(kz::playedHarpString(performance, 61, kz::diagramFrom(performance, av)) == kz::HarpString{60, 1});
    CHECK(kz::playedHarpString(performance, 61, kz::diagramFrom(performance, ah)) == kz::HarpString{62, -1});
    CHECK(renderTone(harp, front, 48000).data != renderTone(harp, rear, 48000).data);
}

TEST_CASE("Loop GS-5-4 Harmonic on the harp: the planning gives partial 2 (GS13 a)")
{
    // A note with *Harmonic* at sounding pitch: on the harp (pedal mechanism, no string set) its tone carries partial 2
    // in the name and in the job to the core; without *Harmonic* and on the harpsichord everything stays as before.
    using namespace lumi::loop;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    setOwnInstrumentFolderForTests(folder.path());
    struct Restore
    {
        ~Restore() { setOwnInstrumentFolderForTests(QString()); }
    } back;
    const QJsonObject inst = plucktest::tunedInstruments();
    const Instrument harp = plucktest::pluckInstrument("concert_harp", inst, QStringLiteral("lib:concert_harp"));
    const Instrument harpsichord = plucktest::pluckInstrument("harpsichord", inst, QStringLiteral("lib:harpsichord"));
    REQUIRE(saveInstrument(harp, folder.filePath(QStringLiteral("kern_harfe.lvinst"))));
    REQUIRE(saveInstrument(harpsichord, folder.filePath(QStringLiteral("kern_cembalo.lvinst"))));
    const InstrumentLookup info = instrumentInfo();
    const InstrumentInfo ah = info(QStringLiteral("user:kern_harfe")), ac = info(QStringLiteral("user:kern_cembalo"));
    REQUIRE(ah.harp.has_value());
    CHECK(ah.harp->noteMin < ah.harp->noteMax);
    CHECK(ah.harp->noteMin > 0);  // read from the table, not the default
    CHECK_FALSE(ac.harp.has_value());
    CHECK_FALSE(info(QStringLiteral("classical_guitar")).harp.has_value());  // the string plan plans the guitar

    // C5 sounding with Harmonic (the C4 string), after it C5 without
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("Flageolett");
    m.kind = PatternKind::Instrument;
    m.instrument = QStringLiteral("user:kern_harfe");
    m.bars = 1;
    Note flag{0, 4, 72};
    flag.articulations = kHarmonic;
    m.notes = {flag, Note{8, 4, 72}};
    loop.pattern.push_back(m);
    loop.channels = {{QStringLiteral("Harfe"), true, {{m.name, 0, 1}}}};
    loop.sanitize();
    const Pattern& mu = loop.pattern.front();
    const ToneSpec sympathetic = toneInClip(loop, mu, 1, 0, 0, ah), without = toneInClip(loop, mu, 1, 0, 1, ah);
    CHECK(sympathetic.partial == 2);
    CHECK(without.partial == 1);
    CHECK(toneSound(sympathetic).contains(QStringLiteral(":h2")));
    CHECK_FALSE(toneSound(without).contains(QStringLiteral(":h")));
    CHECK(toneInClip(loop, mu, 1, 0, 0, ac).partial == 1);  // no flageolet on the harpsichord
    // the planning names the tone with the partial
    // (without lanes `soundNames` takes a path of its own; every beat must find its sound there)
    const Procedure procedure = plane(loop, 48000, info);
    int withH = 0;
    for (const QString& k : procedure.soundNames) withH += k.contains(QStringLiteral(":h2")) ? 1 : 0;
    CHECK(withH == 1);
    REQUIRE_FALSE(procedure.voices.empty());
    for (const auto& voice : procedure.voices) CHECK(voice.sound >= 0);
    // the job to the core carries it, and the tone is a different one from C5 plucked
    const Layer& s = harp.layers.front();
    CHECK(jobAtBridge(harp, s, 72, toneHz(72), &sympathetic, 24000, 0, 48000, 48000).notes.front().partial == 2);
    CHECK(jobAtBridge(harp, s, 72, toneHz(72), &without, 24000, 0, 48000, 48000).notes.front().partial == 1);
    CHECK(renderTone(harp, sympathetic, 48000).data != renderTone(harp, without, 48000).data);
}

TEST_CASE("Loop S304 Stops of the harpsichord: the app names its switches only there (RG1 a; RG2 a)")
{
    const QJsonObject inst = plucktest::tunedInstruments();
    const auto switchOf = [&](const char* name) {
        return lumi::loop::coreSwitches(plucktest::pluckInstrument(name, inst, QStringLiteral("lib:") + QString::fromLatin1(name)));
    };
    const std::map<QString, double> defaults = {{QStringLiteral("buffStop"), 0.0}, {QStringLiteral("coupler"), 1.0},
                                                {QStringLiteral("eightBack"), 1.0}, {QStringLiteral("eightFront"), 0.0},
                                                {QStringLiteral("fourFoot"), 0.0}};
    int register_ = 0;
    for (const lumi::loop::CoreSwitch& k : switchOf("harpsichord"))
    {
        CAPTURE(k.name.toStdString());
        if (const auto v = defaults.find(k.name); v != defaults.end())
        {
            ++register_;
            CHECK(k.defaultValue == v->second);
            CHECK(k.from == 0.0);
            CHECK(k.to == 1.0);
            CHECK(k.integer);
        }
    }
    CHECK(register_ == 5);
    for (const char* other : {"concert_harp", "classical_guitar"})
        for (const lumi::loop::CoreSwitch& k : switchOf(other)) CHECK(defaults.count(k.name) == 0);
}

TEST_CASE("Loop GS-5-5 Let ring on the harp: until the next pluck of the same string or the change of its pedal (GS14 a)")
{
    // The string of a note under the diagram of the pedal lanes (the same rule as the core); *Let ring* holds until the
    // next stroke of the same string or until the next change of its pedal, after the last one in the clip the next
    // pass (like the string plan); there the tone is damped (`endMs`). Notes without *Let ring* stay as they were.
    using namespace lumi::loop;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    setOwnInstrumentFolderForTests(folder.path());
    struct Restore
    {
        ~Restore() { setOwnInstrumentFolderForTests(QString()); }
    } back;
    const QJsonObject inst = plucktest::tunedInstruments();
    const Instrument harp = plucktest::pluckInstrument("concert_harp", inst, QStringLiteral("lib:concert_harp"));
    REQUIRE(saveInstrument(harp, folder.filePath(QStringLiteral("kern_harfe.lvinst"))));
    const InstrumentLookup info = instrumentInfo();
    const InstrumentInfo a = info(QStringLiteral("user:kern_harfe"));
    REQUIRE(a.harp.has_value());
    REQUIRE(a.harp->table == std::array<int, 7>{0, 0, 0, 0, 0, 0, 0});

    Loop loop;
    REQUIRE(loop.stepsPerBar() >= 16);
    const double stepMs = 60000.0 / loop.bpm / loop.stepsPerBeat;
    const double passMs = loop.stepsPerBar() * stepMs;
    Pattern m;
    m.name = QStringLiteral("Klingen");
    m.kind = PatternKind::Instrument;
    m.instrument = QStringLiteral("user:kern_harfe");
    m.bars = 1;
    const auto isPlaying = [](int step, int length, int height) {
        Note n{step, length, height};
        n.articulations = kLetRing;
        return n;
    };
    m.notes = {isPlaying(0, 1, 60),   // C4: the C string plays nothing else: until the next pass
               isPlaying(2, 1, 64),   // E4: pedalE changes at 6
               isPlaying(4, 1, 62),   // D4: pedalD changes at 7, before the D♭4 on the same string at 8
               Note{8, 1, 61},     // D♭4 under D♭: the D string, not the C string
               isPlaying(10, 4, 67),  // G4, notated 4 steps: the next pluck of the G string at 12
               Note{12, 1, 67}};
    m.timeLanes.switchControl = {SwitchLane{QStringLiteral("pedalE"), {{6.0, -1.0}}}, SwitchLane{QStringLiteral("pedalD"), {{7.0, -1.0}}}};
    loop.pattern.push_back(m);
    loop.channels = {{QStringLiteral("Harfe"), true, {{m.name, 0, 1}}}};
    loop.sanitize();
    const Pattern& mu = loop.pattern.front();
    REQUIRE(mu.notes.size() == 6u);

    // the strings under the diagram at every start
    CHECK(harpDiagramAt(mu, 0.0, *a.harp) == std::array<int, 7>{0, 0, 0, 0, 0, 0, 0});
    CHECK(harpDiagramAt(mu, 8.0, *a.harp) == std::array<int, 7>{0, -1, -1, 0, 0, 0, 0});
    const std::array<int, 6> strings = {60, 64, 62, 62, 67, 67};
    for (std::size_t i = 0; i < strings.size(); ++i)
    {
        CAPTURE(i);
        CHECK(harpStringOfNote(mu, i, *a.harp) == strings[i]);
    }
    // the core chooses the same string (PD3 a)
    namespace kz = lumi::core_models::pluck;
    const kz::PluckPerformance performance = kz::performanceFrom(harp.layers.front().coreValues);
    CHECK(kz::playedHarpString(performance, 61, kz::Pedals{0, -1, -1, 0, 0, 0, 0}).naturalNote == 62);
    CHECK(kz::playedHarpString(performance, 61, kz::Pedals{1, 0, 0, 0, 0, 0, 0}).naturalNote == 60);

    // the end per note
    const auto ms = [&](double steps) { return static_cast<int>(std::lround(steps * stepMs)); };
    const std::array<int, 6> end = {static_cast<int>(std::lround(passMs)), ms(4), ms(3), 0, ms(2), 0};
    for (std::size_t i = 0; i < end.size(); ++i)
    {
        CAPTURE(i);
        const ToneSpec tone = toneInClip(loop, mu, 1, 0, i, a);
        CHECK(tone.endMs == end[i]);
        CHECK(tone.durationMs == std::max(loop.noteMs(mu.notes[i]), end[i]));
    }
    // without a harp (the same info without `harp`) Let ring holds nothing: the tone as before
    InstrumentInfo withoutHarp = a;
    withoutHarp.harp.reset();
    CHECK(toneInClip(loop, mu, 1, 0, 0, withoutHarp).endMs == 0);
    // two passes: the C string sounds until its stroke in the second one, E4 in the second one until the change there
    CHECK(toneInClip(loop, mu, 2, 0, 0, a).endMs == static_cast<int>(std::lround(passMs)));
    CHECK(toneInClip(loop, mu, 2, 1, 1, a).endMs == ms(4));

    // the planning names every tone the way the compute core strikes it
    CHECK(playsPerOccurrence(mu, a));
    const Procedure procedure = plane(loop, 48000, info);
    REQUIRE_FALSE(procedure.voices.empty());
    for (const auto& voice : procedure.voices) CHECK(voice.sound >= 0);
    int withEnd = 0;
    for (const QString& k : procedure.soundNames) withEnd += k.contains(QStringLiteral(":e")) ? 1 : 0;
    CHECK(withEnd == 4);

    // without pedal lanes: until now the pattern did not play per occurrence (simple path in `soundNames`); with Let
    // ring on the harp it does now, on no other instrument
    loop.pattern.front().timeLanes.switchControl.clear();
    const Pattern& withoutLanes = loop.pattern.front();
    CHECK_FALSE(playsPerOccurrence(withoutLanes));
    CHECK(playsPerOccurrence(withoutLanes, a));
    CHECK_FALSE(playsPerOccurrence(withoutLanes, withoutHarp));
    const Procedure without = plane(loop, 48000, info);
    for (const auto& voice : without.voices) CHECK(voice.sound >= 0);
    // the D string now holds until the D♭4 (without the pedal at D♭ it plays the C string: C4 ends there)
    CHECK(toneInClip(loop, withoutLanes, 1, 0, 0, a).endMs == ms(8));
    CHECK(toneInClip(loop, withoutLanes, 1, 0, 2, a).endMs == static_cast<int>(std::lround(passMs)));
}

TEST_CASE("Loop GS-5-5 Planning of the whole Faure in a short time (S259)")
{
    // S259: loading `impromptu_op86_demo` hung in the program (window not responding): for every note with *Let ring* the
    // planning recomputed the string of every other note (quadratic in the number of notes). The loop player plans on the
    // window thread when loading (`soundNames`, `plane`): both together must be done in a fraction of a second.
    using namespace lumi::loop;
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    Loop loop;
    QStringList errorText;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/full/impromptu_op86_demo.lvloop"), loop, &errorText));
    loop.sanitize();
    REQUIRE(loop.pattern.size() == 1u);
    // 3755 notes in the data; `sanitize` keeps the same pitch at the same position only once (bar 207: Db5 twice)
    REQUIRE(loop.pattern.front().notes.size() >= 3750u);
    const InstrumentLookup info = instrumentInfo();
    REQUIRE(info(QStringLiteral("concert_harp")).harp.has_value());
    const auto start = std::chrono::steady_clock::now();
    const QStringList names = loop.soundNames(info);
    const auto center = std::chrono::steady_clock::now();
    const Procedure procedure = plane(loop, 48000, info);
    const auto end = std::chrono::steady_clock::now();
    const double namesS = std::chrono::duration<double>(center - start).count();
    const double planS = std::chrono::duration<double>(end - center).count();
    MESSAGE("Faure: " << names.size() << " sounds, soundNames " << namesS << " s, plane " << planS << " s");
    CHECK(names.size() > 2000);
    CHECK(namesS + planS < 0.5);
    for (const Voice& voice : procedure.voices) CHECK(voice.sound >= 0);
}

TEST_CASE("Loop 34k-10 the velocity level at the core with string set: the tone carries it and the planning computes only the rest as level")
{
    // S244: the string plan did not set the level; for a core with `velocityLevelInName`, `plane` computes only the
    // remainder as the level (as on the hammer string), so guitar, lute, oud played every note at level 0. Now as
    // without strings: the note of loudness 0.25 carries the level of its stroke in the name, its tone is a different
    // one from that of the note of loudness 1 (the color follows `tiltPerStep`), and the ratio of the peaks in the pass
    // follows the stroke, not only the remainder.
    using namespace lumi::loop;
    const InstrumentLookup info = instrumentInfo();
    REQUIRE(info(QStringLiteral("classical_guitar")).velocityLevelInName);
    REQUIRE(info(QStringLiteral("classical_guitar")).strings.isStringInstrument());
    Loop loop;  // 120 BPM: a step 125 ms
    Pattern m;
    m.name = QStringLiteral("Staerke");
    m.kind = PatternKind::Instrument;
    m.instrument = QStringLiteral("classical_guitar");
    m.bars = 1;
    Note soft{0, 6, 57};
    soft.loudness = 0.25;
    soft.stringIndex = 3;
    Note loudness{8, 6, 57};
    loudness.loudness = 1.0;
    loudness.stringIndex = 3;
    m.notes = {soft, loudness};
    loop.pattern.push_back(m);
    loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
    loop.sanitize();

    const std::vector<ClipTones> tones = tonesInChannel(loop, 0, info);
    REQUIRE(tones.size() == 1);
    REQUIRE(tones[0].size() == 1);
    REQUIRE(tones[0][0].size() == 2);
    const int velocityLevel = lumi::core_models::velocityLevelOf(0.25);
    REQUIRE(velocityLevel < 0);
    CHECK(tones[0][0][0].velocityLevel == velocityLevel);
    CHECK(tones[0][0][1].velocityLevel == 0);
    bool withVelocityLevel = false;
    for (const QString& n : loop.soundNames(info))
        if (n.contains(QStringLiteral(":a%1").arg(velocityLevel))) withVelocityLevel = true;
    CHECK(withVelocityLevel);

    // the sounds: two different ones; the soft one is not just the loud one times a factor
    const Procedure procedure = plane(loop, 48000, info);
    const Sounds sounds = looptest::soundsWithoutEngine(procedure);
    REQUIRE(sounds.size() == 2);
    REQUIRE(sounds[0] != nullptr);
    REQUIRE(sounds[1] != nullptr);
    CHECK(sounds[0]->data != sounds[1]->data);
    const auto peak = [](const std::vector<float>& x, std::size_t from, std::size_t to) {
        double s = 0.0;
        for (std::size_t i = from; i < to && i < x.size(); ++i) s = std::max(s, std::abs(static_cast<double>(x[i])));
        return s;
    };
    // which sound is which: the soft one carries the level in the name
    const std::size_t iSoft = procedure.soundNames[0].contains(QStringLiteral(":a%1").arg(velocityLevel)) ? 0 : 1;
    const std::size_t iLoud = 1 - iSoft;
    REQUIRE(procedure.soundNames[static_cast<qsizetype>(iSoft)].contains(QStringLiteral(":a%1").arg(velocityLevel)));
    const double soundDistance = 20.0 * std::log10(peak(sounds[iLoud]->data, 0, sounds[iLoud]->data.size()) /
                                                  peak(sounds[iSoft]->data, 0, sounds[iSoft]->data.size()));
    std::vector<float> out(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
    compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), out.data());
    const std::size_t oneSecond = 2 * 48000;  // the loud note starts after 8 steps = 1 s (stereo)
    const double dbSoft = 20.0 * std::log10(peak(out, 0, oneSecond));
    const double dbLoud = 20.0 * std::log10(peak(out, oneSecond, out.size()));
    const double rest = 20.0 * std::log10(lumi::core_models::velocityRemainder(0.25, velocityLevel));
    MESSAGE("Velocity level " << velocityLevel << ": sounds " << soundDistance << " dB apart, rest " << rest << " dB; in the pass soft " << dbSoft
                     << " dB, loud " << dbLoud << " dB, difference " << dbLoud - dbSoft << " dB");
    CHECK(soundDistance > 6.0);  // the level is in the tone (without it both sounds would be equal)
    CHECK(std::abs((dbLoud - dbSoft) - (soundDistance - rest)) < 0.5);  // the pass: tone with level, plus only the
                                                                        // remainder
}

namespace
{
struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

void key(QWidget& imagePath, Qt::Key key, const QString& text)
{
    QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, text);
    QCoreApplication::sendEvent(&imagePath, &e);
}

/// A loop with "Mel" on `instrument`: one note on step 0.
lumi::loop::Loop probe(const QString& instrument, int height)
{
    using namespace lumi::loop;
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.kind = PatternKind::Instrument;
    mel.instrument = instrument;
    mel.notes = {Note{0, 4, height, 1.0, -1}};
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();
    return loop;
}
}  // namespace

TEST_CASE("Loop 34k-8f-1 Instrument editor: tabs of a lute of the core up to the limit of the instrument")
{
    using namespace lumi::loop;
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QJsonObject inst = plucktest::tunedInstruments();
    Instrument lute = plucktest::pluckInstrument("lute", inst, QStringLiteral("lib:lute"));
    adoptCoreStrings(lute);
    REQUIRE(lute.strings.count() == 8);
    REQUIRE(lute.strings.frets == 12);
    const int high = lute.strings.openNote.back();  // the highest course (g')
    const QString file = QDir(folder.path()).filePath(QStringLiteral("laute.lvinst"));
    REQUIRE(saveInstrument(lute, file));

    InstrumentEditor editor;
    Loop loop = probe(file, high);
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
        reported << what;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    NoteGrid* grid = editor.grid();
    grid->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);
    const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };
    const auto has = [&](int step, int height) {
        for (const Note& n : mel().notes)
            if (n.step == step && n.height == height) return true;
        return false;
    };

    // eight lines, one per course; the set comes from the core (the file does not carry it)
    CHECK(grid->tabOn());
    CHECK(grid->tabHeight() == 8 * NoteGrid::kTabRow + 2 * NoteGrid::kTabMargin);

    // "1", "2": the 12th fret is the last: one note
    grid->setTabMarker(8, 7);
    key(*grid, Qt::Key_1, QStringLiteral("1"));
    key(*grid, Qt::Key_2, QStringLiteral("2"));
    CHECK(reported == QStringList{QStringLiteral("Fret 1"), QStringLiteral("Fret 12")});
    CHECK(has(8, high + 12));
    // "1", "3": the 13th does not exist: the second digit starts anew (fret 3)
    grid->setTabMarker(10, 7);
    reported.clear();
    key(*grid, Qt::Key_1, QStringLiteral("1"));
    key(*grid, Qt::Key_3, QStringLiteral("3"));
    CHECK(reported == QStringList{QStringLiteral("Fret 1"), QStringLiteral("Fret 3")});
    CHECK_FALSE(has(10, high + 13));
    CHECK(has(10, high + 3));
    CHECK_FALSE(grid->setFret(13));
    CHECK(grid->setFret(12));

    // with capo 3, 9 frets remain above the capo
    lute.strings.capo = 3;
    const QString capoFile = QDir(folder.path()).filePath(QStringLiteral("laute_capo.lvinst"));
    REQUIRE(saveInstrument(lute, capoFile));
    InstrumentEditor withCapo;
    REQUIRE(withCapo.showState(probe(capoFile, high + 3), QStringLiteral("Mel")));
    withCapo.grid()->setTabMarker(8, 7);
    CHECK_FALSE(withCapo.grid()->setFret(10));
    CHECK(withCapo.grid()->setFret(9));

    if (const QString imagePath = qEnvironmentVariable("LUMIVIZ_EDITOR_CORE_IMAGE"); !imagePath.isEmpty())
    {
        grid->setTabMarker(12, 3);
        key(*grid, Qt::Key_5, QStringLiteral("5"));
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1280, 820);
        editor.show();  // the layout is only settled after showing; nothing reaches the screen
        grid->showPitch(high);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(imagePath));
    }
}

TEST_CASE("Loop GS-5-3 Instrument editor: the lane Pedals of the harp (GS15 a)")
{
    // The Pedals row appears only with a pedal mechanism; a change writes only the pedals that change; a note
    // that is not playable under the diagram stands out; the window sets and removes a change; a click into the
    // lane opens it at the step. `LUMIVIZ_HARP_PEDALS_IMAGE=<datei.png>` stores an image.
    using namespace lumi::loop;
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QJsonObject inst = plucktest::tunedInstruments();
    const Instrument harp = plucktest::pluckInstrument("concert_harp", inst, QStringLiteral("lib:concert_harp"));
    REQUIRE(harpPedals(harp) == std::array<int, 7>{0, 0, 0, 0, 0, 0, 0});
    const QString file = QDir(folder.path()).filePath(QStringLiteral("harfe.lvinst"));
    REQUIRE(saveInstrument(harp, file));
    Instrument lute = plucktest::pluckInstrument("lute", inst, QStringLiteral("lib:lute"));
    CHECK_FALSE(harpPedals(lute).has_value());

    // D♭4 at 0, D4 at 4, F4 at 8
    Loop loop = probe(file, 61);
    loop.pattern.front().notes.push_back(Note{4, 4, 62, 1.0, -1});
    loop.pattern.front().notes.push_back(Note{8, 4, 65, 1.0, -1});
    loop.sanitize();
    InstrumentEditor editor;
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
        reported << what;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    NoteGrid* grid = editor.grid();
    grid->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);
    REQUIRE(grid->hasHarpPedals());
    const NoteGrid::StripLane pedals{ControlLane::Sustain, {}, true};
    const std::vector<NoteGrid::StripLane> offered = grid->offeredLanes();
    CHECK(std::find(offered.begin(), offered.end(), pedals) != offered.end());
    CHECK_FALSE(grid->laneVisible(pedals));  // SK1 a: off without values
    grid->setLaneVisible(pedals, true);
    const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };
    const auto pointsOf = [&](const char* name) {
        for (const SwitchLane& s : mel().timeLanes.switchControl)
            if (s.kind == QLatin1String(name)) return s.points;
        return std::vector<LanePoint>{};
    };

    // C major of the table: D♭4 is not playable without a pedal (the core then takes the string of the key, PD3 a), D4
    // and F4 are
    CHECK(grid->pedalState(0.0) == std::array<int, 7>{0, 0, 0, 0, 0, 0, 0});
    CHECK_FALSE(grid->pedalPlayable(0));
    CHECK(grid->pedalPlayable(1));
    CHECK(grid->pedalPlayable(2));
    // D-flat major at 0: only D, E, G, A, B change; D4 is no longer playable
    const std::array<int, 7> dFlat = {0, -1, -1, 0, -1, -1, -1};
    REQUIRE(grid->setPedalChange(0.0, dFlat));
    CHECK(reported.back() == QStringLiteral("Pedals"));
    CHECK(pointsOf("pedalC").empty());
    CHECK(pointsOf("pedalD") == std::vector<LanePoint>{{0.0, -1.0}});
    CHECK(grid->pedalState(5.0) == dFlat);
    CHECK(grid->pedalChanges() == std::vector<double>{0.0});
    CHECK(grid->pedalPlayable(0));
    CHECK_FALSE(grid->pedalPlayable(1));
    CHECK(grid->pedalPlayable(2));
    CHECK_FALSE(grid->setPedalChange(0.0, dFlat));  // changes nothing
    // Suggest from notes at 4: D4 and F4 need D ♮
    const std::array<int, 7> suggestion = grid->pedalSuggestion(4.0);
    CHECK(lumi::core_models::pluck::playable(62, suggestion));
    CHECK(lumi::core_models::pluck::playable(65, suggestion));
    // at 4 only D ♮: one point, only in pedalD
    std::array<int, 7> withD = dFlat;
    withD[1] = 0;
    REQUIRE(grid->setPedalChange(4.0, withD));
    CHECK(pointsOf("pedalD") == std::vector<LanePoint>{{0.0, -1.0}, {4.0, 0.0}});
    CHECK(pointsOf("pedalE") == std::vector<LanePoint>{{0.0, -1.0}});
    CHECK(grid->pedalPlayable(1));

    // a click into the lane at step 8 opens the window there; Fa♯ set, OK
    const std::vector<NoteGrid::StripLane> visible = grid->visibleLanes();
    const int nr = static_cast<int>(std::find(visible.begin(), visible.end(), pedals) - visible.begin());
    REQUIRE(nr < static_cast<int>(visible.size()));
    QString title;
    lumi::ui::setDialogObserverForTests([&](QDialog& d) {
        title = d.windowTitle();
        auto* fis = d.findChild<QRadioButton*>(QStringLiteral("harpPedal_F_1"));
        REQUIRE(fis != nullptr);
        fis->setChecked(true);
        return static_cast<int>(QDialog::Accepted);
    });
    const QPoint place(grid->xOfPosition(8.0) + 4, grid->laneTop(nr) + NoteGrid::kLaneHeight / 2);
    QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(place), QPointF(grid->mapToGlobal(place)), Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
    QCoreApplication::sendEvent(grid, &pressure);
    CHECK(title == QStringLiteral("Pedals from bar 1"));
    CHECK(pointsOf("pedalF") == std::vector<LanePoint>{{8.0, 1.0}});
    CHECK_FALSE(grid->pedalPlayable(2));  // F4 under F♯ no longer
    // a click on the diagram at 8: Remove change
    lumi::ui::setDialogObserverForTests([&](QDialog& d) {
        auto* path = d.findChild<QPushButton*>(QStringLiteral("harpPedalsRemove"));
        REQUIRE(path != nullptr);
        CHECK(path->isEnabled());
        path->click();
        return d.result();
    });
    const QPoint onDiagram(grid->xOfPosition(8.0) + NoteGrid::kPedalWidth / 2, place.y());
    QMouseEvent second(QEvent::MouseButtonPress, QPointF(onDiagram), QPointF(grid->mapToGlobal(onDiagram)), Qt::LeftButton,
                        Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(grid, &second);
    lumi::ui::setDialogObserverForTests({});
    CHECK(pointsOf("pedalF").empty());
    CHECK(grid->pedalChanges() == std::vector<double>{0.0, 4.0});
    // no lane without a pedal mechanism
    grid->setHarpPedals(std::nullopt);
    const std::vector<NoteGrid::StripLane> without = grid->offeredLanes();
    CHECK(std::find(without.begin(), without.end(), pedals) == without.end());
    grid->setHarpPedals(harpPedals(harp));
    grid->setLaneVisible(pedals, true);

    if (const QString imagePath = qEnvironmentVariable("LUMIVIZ_HARP_PEDALS_IMAGE"); !imagePath.isEmpty())
    {
        REQUIRE(grid->setPedalChange(8.0, std::array<int, 7>{1, 0, -1, 1, -1, -1, -1}));  // Do♯ Fa♯: F4 red
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1280, 820);
        editor.show();
        grid->showPitch(63);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(imagePath));
    }
}

TEST_CASE("Loop S304 Manual: from the note to the tone; silent without a stop (RG1 a; RG2 a)")
{
    using namespace lumi::loop;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    setOwnInstrumentFolderForTests(folder.path());
    struct Restore
    {
        ~Restore() { setOwnInstrumentFolderForTests(QString()); }
    } back;
    const QJsonObject inst = plucktest::tunedInstruments();
    const Instrument harpsichord = plucktest::pluckInstrument("harpsichord", inst, QStringLiteral("lib:harpsichord"));
    REQUIRE(saveInstrument(harpsichord, folder.filePath(QStringLiteral("kern_cembalo.lvinst"))));
    const InstrumentLookup info = instrumentInfo();
    const InstrumentInfo a = info(QStringLiteral("user:kern_cembalo"));
    REQUIRE(hasManuals(a.switches));

    // the same key at the bottom at 0 and 8, at the top at 4 and 12; *8' front* only from 8
    Loop loop = probe(QStringLiteral("user:kern_cembalo"), 60);
    loop.pattern.front().notes = {Note{0, 2, 60}, Note{4, 2, 60, 1.0, -1, kUpperManual}, Note{8, 2, 60},
                                 Note{12, 2, 60, 1.0, -1, kUpperManual}};
    loop.pattern.front().timeLanes.switchControl = {SwitchLane{QStringLiteral("eightFront"), {{8.0, 1.0}}}};
    loop.sanitize();
    Loop loaded;
    REQUIRE(fromJson(asJson(loop), loaded));
    CHECK(loaded.pattern.front().notes == loop.pattern.front().notes);

    const Pattern& m = loop.pattern.front();
    const bool isPlaying[] = {true, false, true, true};
    std::vector<ToneSpec> tones;
    for (std::size_t i = 0; i < 4; ++i)
    {
        CAPTURE(i);
        CHECK(registerIsPlaying(m, i, a.switches) == isPlaying[i]);
        tones.push_back(toneInClip(loop, m, 1, 0, i, a));
        CHECK(((tones.back().articulations & kUpperManual) != 0) == (i % 2 == 1));
        const QString name = toneSound(tones.back());
        CHECK(name.contains(QStringLiteral(":o")) == (i % 2 == 1));
        ToneSpec readBack;
        REQUIRE(parseTone(name, readBack));
        CHECK(toneSound(readBack) == name);
        const lumi::core_models::ToneJob job = jobAtBridge(harpsichord, harpsichord.layers.front(), 60, toneHz(60), &tones.back(), 24000, 0, 48000, 48000);
        CHECK(job.notes.front().manual == (i % 2 == 1 ? lumi::core_models::Manual::Top : lumi::core_models::Manual::Bottom));
    }
    // the planning names each of the four tones once
    CHECK(plane(loop, 48000, info).soundNames.size() == 4);
    // only the bit, without a lane: two tones even then (the names come per occurrence)
    Loop bitOnly = loop;
    bitOnly.pattern.front().timeLanes.switchControl.clear();
    CHECK(playsPerOccurrence(bitOnly.pattern.front(), a));
    CHECK(plane(bitOnly, 48000, info).soundNames.size() == 2);
    // an instrument without manuals does not read the bit
    const Instrument harp = plucktest::pluckInstrument("concert_harp", inst, QStringLiteral("lib:concert_harp"));
    const InstrumentInfo h = infoOf(harp);
    CHECK_FALSE(hasManuals(h.switches));
    CHECK(registerIsPlaying(m, 1, h.switches));
    CHECK((toneInClip(loop, m, 1, 0, 1, h).articulations & kUpperManual) == 0);

    const auto peak = [&](const ToneSpec& t) {
        double s = 0.0;
        for (const float x : renderTone(harpsichord, t, 48000).data) s = std::max(s, static_cast<double>(std::abs(x)));
        return s;
    };
    const double bottom = peak(tones[0]), muted = peak(tones[1]), both = peak(tones[2]), top = peak(tones[3]);
    MESSAGE("Peaks: lower ", bottom, ", upper without stop ", muted, ", lower coupled ", both, ", upper ", top);
    CHECK(muted == 0.0);
    CHECK(bottom > 0.01);
    CHECK(top > 0.01);
    CHECK(both > bottom);
    CHECK(renderTone(harpsichord, tones[0], 48000).data != renderTone(harpsichord, tones[3], 48000).data);
}

TEST_CASE("Loop S304 Instrument editor: lanes of the stops and menu Manual on the harpsichord (sketch S304)")
{
    using namespace lumi::loop;
    using StripLane = NoteGrid::StripLane;
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QJsonObject inst = plucktest::tunedInstruments();
    const QString file = QDir(folder.path()).filePath(QStringLiteral("cembalo.lvinst"));
    REQUIRE(saveInstrument(plucktest::pluckInstrument("harpsichord", inst, QStringLiteral("lib:harpsichord")), file));
    Loop loop = probe(file, 60);
    loop.pattern.front().notes = {Note{0, 4, 60}, Note{4, 4, 62}, Note{8, 4, 64}, Note{12, 4, 62}};
    loop.sanitize();
    InstrumentEditor editor;
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
        reported << what;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    NoteGrid* grid = editor.grid();
    grid->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);
    grid->showPitch(62);
    REQUIRE(grid->hasTwoManuals());

    // the five check boxes at the end, in a fixed order, with names, even when a register carries points
    const auto register_ = [&] {
        QStringList names;
        for (const StripLane& s : grid->offeredLanes())
            if (NoteGrid::registerSlot(s) >= 0) names << NoteGrid::laneName(s);
        return names;
    };
    const QStringList target = {QString::fromUtf8("8\u2032 back"), QString::fromUtf8("8\u2032 front"), QString::fromUtf8("4\u2032"),
                              QStringLiteral("Coupler"), QStringLiteral("Buff stop")};
    CHECK(register_() == target);
    for (const StripLane& s : grid->offeredLanes()) CHECK_FALSE(s.switchControl.startsWith(QStringLiteral("pedal")));
    REQUIRE(editor.laneCheckBoxes().size() == grid->offeredLanes().size());
    for (int i = 0; i < 5; ++i) CHECK(editor.laneCheckBoxes()[editor.laneCheckBoxes().size() - 5 + static_cast<std::size_t>(i)]->text().startsWith(target[i]));
    const StripLane front{ControlLane::Sustain, QStringLiteral("eightFront")}, rear{ControlLane::Sustain, QStringLiteral("eightBack")};
    CHECK(grid->laneValueText(front, 0.0) == QStringLiteral("Off"));
    CHECK(grid->laneValueText(front, 1.0) == QStringLiteral("On"));

    // a click at the top of the lane 8' front at step 4 draws the register
    grid->setLaneVisible(rear, true);
    grid->setLaneVisible(front, true);
    const std::vector<StripLane> visible = grid->visibleLanes();
    const int nr = static_cast<int>(std::find(visible.begin(), visible.end(), front) - visible.begin());
    const QPoint inLane(grid->xOfPosition(4.0) + 1, grid->laneTop(nr) + 5);
    for (const QEvent::Type kind : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease})
    {
        QMouseEvent mouse(kind, QPointF(inLane), QPointF(grid->mapToGlobal(inLane)), Qt::LeftButton,
                         kind == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(grid, &mouse);
    }
    const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };
    REQUIRE(mel().timeLanes.switchControl.size() == 1);
    CHECK(mel().timeLanes.switchControl.front().kind == QStringLiteral("eightFront"));
    CHECK(mel().timeLanes.switchControl.front().points == std::vector<LanePoint>{{4.0, 1.0}});
    CHECK(register_() == target);

    // the menu: Lower applies; Upper for two marked notes, of which the one at 0 is silent
    const auto rightClick = [&] {
        const QPoint place(grid->xFromStep(4) + 6, grid->yOfPitch(62) + NoteGrid::kRowHeight / 2);
        QContextMenuEvent right(QContextMenuEvent::Mouse, place, grid->mapToGlobal(place));
        QCoreApplication::sendEvent(grid, &right);
    };
    grid->mark({NotePlace{0, 60}, NotePlace{4, 62}});
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        auto* manual = menu.findChild<QMenu*>(QStringLiteral("instrumentManualMenu"));
        REQUIRE(manual != nullptr);
        REQUIRE(manual->actions().size() == 2);
        CHECK(manual->actions()[0]->text() == QStringLiteral("Lower"));
        CHECK(manual->actions()[0]->isChecked());
        CHECK_FALSE(manual->actions()[1]->isChecked());
        return manual->actions()[1];
    });
    rightClick();
    lumi::ui::setMenuObserverForTests({});
    CHECK(reported.back() == QStringLiteral("Upper manual"));
    CHECK((mel().notes[0].articulations & kUpperManual) != 0);
    CHECK((mel().notes[1].articulations & kUpperManual) != 0);
    CHECK((mel().notes[2].articulations & kUpperManual) == 0);
    CHECK_FALSE(grid->setManual(true));  // changes nothing
    CHECK_FALSE(grid->registerOn(0));
    CHECK(grid->registerOn(1));
    CHECK(grid->registerOn(2));
    CHECK(grid->manualText(0) == QString::fromUtf8("C4 · upper manual · silent — no stop of this manual is on"));
    CHECK(grid->manualText(1) == QString::fromUtf8("D4 · upper manual"));
    CHECK(grid->manualText(2) == QString::fromUtf8("E4 · lower manual"));

    // the hint line names the note under the mouse, otherwise the symbols
    auto* hint = editor.findChild<QLabel*>(QStringLiteral("instrumentManualHint"));
    REQUIRE(hint != nullptr);
    CHECK_FALSE(hint->isHidden());
    CHECK(hint->text().startsWith(QStringLiteral("U = upper manual")));
    const QPoint onNote(grid->xFromStep(0) + 6, grid->yOfPitch(60) + NoteGrid::kRowHeight / 2);
    QMouseEvent oversampling(QEvent::MouseMove, QPointF(onNote), QPointF(grid->mapToGlobal(onNote)), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(grid, &oversampling);
    CHECK(hint->text() == grid->manualText(0));

    if (const QString imagePath = qEnvironmentVariable("LUMIVIZ_HARPSICHORD_REGISTER_IMAGE"); !imagePath.isEmpty())
    {
        for (const char* n : {"fourFoot", "coupler"}) grid->setLaneVisible(StripLane{ControlLane::Sustain, QLatin1String(n)}, true);
        grid->mark({NotePlace{8, 64}});
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1280, 820);
        editor.show();
        grid->showPitch(62);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(imagePath));
    }

    // on the harp: no manuals, no menu, no hint line
    const QString harp = QDir(folder.path()).filePath(QStringLiteral("harfe.lvinst"));
    REQUIRE(saveInstrument(plucktest::pluckInstrument("concert_harp", inst, QStringLiteral("lib:concert_harp")), harp));
    InstrumentEditor other;
    REQUIRE(other.showState(probe(harp, 60), QStringLiteral("Mel")));
    CHECK_FALSE(other.grid()->hasTwoManuals());
    CHECK(other.findChild<QLabel*>(QStringLiteral("instrumentManualHint"))->isHidden());
    other.grid()->mark({NotePlace{0, 60}});
    CHECK_FALSE(other.grid()->setManual(true));
}

TEST_CASE("Loop 34k-8f-2 Chords: chord diagrams of the instruments of the core (GR1 a)")
{
    using namespace lumi::loop;
    Application application;
    QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
    QCoreApplication::setApplicationName(QStringLiteral("LoopZupfKernChords"));
    QSettings().clear();
    ChordWindow::setRememberPlayingStyle(false);
    const QJsonObject inst = plucktest::tunedInstruments();

    // the guard: for every instrument of the core with a string set a collection with its tuning, every chord diagram
    // within the limit
    struct Case
    {
        const char* templateValue;
        const char* collection;
        int number;
        int capo;  // so high that chord diagrams drop out (S260: the oud with 16 frets is fretted up to the 10th fret)
    };
    for (const Case& f : {Case{"classical_guitar", "guitar", 2069, 6}, Case{"lute", "lute", 468, 6}, Case{"oud", "oud", 468, 10}})
    {
        CAPTURE(f.templateValue);
        Instrument i = plucktest::pluckInstrument(f.templateValue, inst, {});
        adoptCoreStrings(i);
        REQUIRE(i.strings.isStringInstrument());
        const std::vector<Chord> all = bundledChords(i.strings);
        CHECK(static_cast<int>(all.size()) == f.number);  // red when the tuning in the core changes: update make_chords.py
        for (const Chord& a : all)
        {
            CAPTURE(a.name.toStdString());
            CHECK(a.name.startsWith(QLatin1String(f.collection) + QLatin1Char('/')));
            CHECK(a.isChordDiagram());
            CHECK(a.emptyStrings == i.strings.openNote);
            CHECK(*std::max_element(a.frets.begin(), a.frets.end()) <= i.strings.frets);
            CHECK(tonesOfChordDiagram(a, i.strings).has_value());
        }
        // with a capo only what lies within the limit above the capo
        i.strings.capo = f.capo;
        const std::vector<Chord> withCapo = bundledChords(i.strings);
        CHECK(withCapo.size() < all.size());
        CHECK_FALSE(withCapo.empty());
        for (const Chord& a : withCapo) CHECK(*std::max_element(a.frets.begin(), a.frets.end()) <= i.strings.frets - f.capo);
        MESSAGE(std::string(f.templateValue) << ": " << all.size() << " chord diagrams, with capo " << f.capo << " " << withCapo.size());
    }

    // the window with a lute of the core: the hand positions of the lute, none of the guitar
    Instrument lute = plucktest::pluckInstrument("lute", inst, {});
    adoptCoreStrings(lute);
    ChordWindow window;
    const Strum strum;
    window.setTarget(QStringLiteral("Mel"), QStringLiteral("Lute"), lute.strings, strum, 4);
    window.reread();
    REQUIRE(window.selectFolder(QStringLiteral("root:0:major")));
    CHECK(window.galleryRows() == QStringList{QStringLiteral("[C major · 3]"), QStringLiteral("lute/c_major_1"),
                                                 QStringLiteral("lute/c_major_2"), QStringLiteral("lute/c_major_3")});
    REQUIRE(window.select(QStringLiteral("lute/c_major_1")));
    auto* computed = window.findChild<QLabel*>(QStringLiteral("chordComputed"));
    REQUIRE(computed != nullptr);
    CHECK(computed->isVisibleTo(&window));
    // a capo that shifts the limit reads anew: only hand positions that still fit into the 12 frets above it
    StringSet capo = lute.strings;
    capo.capo = 9;
    window.setTarget(QStringLiteral("Mel"), QStringLiteral("Lute"), capo, strum, 4);
    REQUIRE(window.selectFolder(QStringLiteral("root:0")));
    for (const QString& row : window.galleryRows())
    {
        if (row.startsWith(QLatin1Char('['))) continue;
        Chord a;
        REQUIRE(getChord(row, a));
        CHECK(fitsWith(a, capo));
    }

    if (const QString imagePath = qEnvironmentVariable("LUMIVIZ_CHORD_CORE_IMAGE"); !imagePath.isEmpty())
    {
        window.setTarget(QStringLiteral("Mel"), QStringLiteral("Lute"), lute.strings, strum, 4);
        REQUIRE(window.selectFolder(QStringLiteral("root:0")));
        REQUIRE(window.select(QStringLiteral("lute/c_major_1")));
        window.setAttribute(Qt::WA_DontShowOnScreen);
        window.show();
        QCoreApplication::processEvents();
        CHECK(window.grab().save(imagePath));
        window.hide();
    }
    QSettings().clear();
}

TEST_CASE("Loop 34k-8f-3 Creator: the row Tuning of a lute of the core (ZG2 a)")
{
    using namespace lumi::loop;
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QJsonObject inst = plucktest::tunedInstruments();
    Instrument lute = plucktest::pluckInstrument("lute", inst, QStringLiteral("lib:lute"));
    const QString file = QDir(folder.path()).filePath(QStringLiteral("laute.lvinst"));
    REQUIRE(saveInstrument(lute, file));
    Instrument loaded;
    REQUIRE(fetchInstrument(file, loaded));

    InstrumentCreator creator;
    creator.openInstrument(loaded);
    CHECK_FALSE(creator.changed());
    StringRow* row = creator.stringRow();
    REQUIRE(row != nullptr);
    CHECK(row->fromCore());
    CHECK(row->strings().openNote == std::vector<int>{38, 41, 43, 48, 53, 57, 62, 67});

    // shown but locked: tuning (the core instead of the selection), strings, tones, Scale, Fretless; Frets 12; no
    // tremolo arm
    auto* core = row->findChild<QLabel*>(QStringLiteral("creatorTuningCore"));
    REQUIRE(core != nullptr);
    CHECK_FALSE(core->isHidden());
    CHECK(core->text() == QStringLiteral("From core: Plucked string"));
    CHECK(row->findChild<QComboBox*>(QStringLiteral("creatorTuning"))->isHidden());
    CHECK_FALSE(row->findChild<QSpinBox*>(QStringLiteral("creatorStringCount"))->isEnabled());
    for (int i = 1; i <= 8; ++i) CHECK_FALSE(row->findChild<QSpinBox*>(QStringLiteral("creatorString%1").arg(i))->isEnabled());
    CHECK_FALSE(row->findChild<QDoubleSpinBox*>(QStringLiteral("creatorScale"))->isEnabled());
    CHECK_FALSE(row->findChild<QCheckBox*>(QStringLiteral("creatorFretless"))->isEnabled());
    auto* frets = row->findChild<QSpinBox*>(QStringLiteral("creatorFrets"));
    REQUIRE(frets != nullptr);
    CHECK(frets->value() == 12);
    CHECK_FALSE(frets->isEnabled());
    CHECK(row->findChild<QCheckBox*>(QStringLiteral("creatorTremoloArm"))->isHidden());
    // what is locked cannot be changed through the setters either
    row->setTone(0, 40);
    row->setCount(6);
    row->setScaleLength(650.0);
    row->setTremoloArm(true);
    row->selectTemplate(0);
    CHECK(creator.instrument().strings == loaded.strings);
    CHECK_FALSE(creator.changed());

    // free: Capo (at most the frets of the instrument) and String choice; saved and loaded again
    auto* capo = row->findChild<QSpinBox*>(QStringLiteral("creatorCapo"));
    REQUIRE(capo != nullptr);
    CHECK(capo->isEnabled());
    capo->setValue(3);
    row->setChoice(StringChoice::Hand);
    CHECK(creator.instrument().strings.capo == 3);
    CHECK(creator.instrument().strings.choice == StringChoice::Hand);
    CHECK(creator.instrument().strings.openNote == loaded.strings.openNote);
    CHECK(creator.changed());
    REQUIRE(creator.save());
    Instrument again;
    REQUIRE(fetchInstrument(file, again));
    CHECK(again.strings.capo == 3);
    CHECK(again.strings.choice == StringChoice::Hand);
    CHECK(again.strings.openNote == loaded.strings.openNote);
    CHECK(again.strings.frets == 12);

    // Play as: Hammer-on plays two notes, the second slurred; Strum and the planning take the set of the core
    auto* choice = creator.findChild<QComboBox*>(QStringLiteral("creatorPlayAs"));
    REQUIRE(choice != nullptr);
    CHECK_FALSE(choice->isHidden());
    choice->setCurrentIndex(choice->findData(static_cast<int>(InstrumentCreator::PlayAs::HammerOn)));
    Q_EMIT choice->activated(choice->currentIndex());
    const Pattern m = creator.previewNotes(60);
    REQUIRE(m.notes.size() == 2);
    CHECK(m.notes[1].height == 60);
    CHECK(m.notes[1].articulations == kLegato);
    auto* strum = creator.findChild<StrumRow*>();
    REQUIRE(strum != nullptr);
    CHECK_FALSE(strum->isHidden());

    // without a core layer: the row is free again, the limit is dropped
    Instrument without = loaded;
    without.layers = {Layer{}};
    creator.openInstrument(without);
    CHECK_FALSE(row->fromCore());
    CHECK(creator.instrument().strings.frets == 0);
    CHECK(row->findChild<QSpinBox*>(QStringLiteral("creatorString1"))->isEnabled());
    CHECK(row->findChild<QSpinBox*>(QStringLiteral("creatorFrets"))->parentWidget()->isHidden());

    if (const QString imagePath = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_VALUES_IMAGE"); !imagePath.isEmpty())
    {
        creator.openInstrument(again);
        creator.setAttribute(Qt::WA_DontShowOnScreen);
        creator.resize(1400, 900);
        creator.show();  // the layout is only settled after showing; nothing reaches the screen
        QCoreApplication::processEvents();
        CHECK(creator.grab().save(imagePath));
        creator.hide();
    }
}

TEST_CASE("Loop 34k-8g-1b RA1 a: the core computes only to the end of the tone; what remains is the same bit for bit")
{
    // RA1 a (S241): a tone with an end (`endMs`) was computed down to −60 dB (up to 30 s) and only then cut off. Now the
    // calculation ends `kLimitAfterEndS` after the end. Expected: the tone without an end, damped by hand as in
    // `renderTone`.
    using namespace lumi::loop;
    const QJsonObject inst = plucktest::tunedInstruments();
    const auto dampedOff = [](Sound k, double endMs, int rate) {
        const std::int64_t end = std::max<std::int64_t>(1, std::llround(endMs * static_cast<double>(rate) / 1000.0));
        if (k.frames() <= end) return k;
        const std::int64_t fade = std::min<std::int64_t>(end, std::max<std::int64_t>(1, std::llround(kDampOutMs * rate / 1000.0)));
        for (std::int64_t f = end - fade; f < end; ++f)
        {
            const auto factor = static_cast<float>(static_cast<double>(end - f) / static_cast<double>(fade + 1));
            k.data[static_cast<std::size_t>(2 * f)] *= factor;
            k.data[static_cast<std::size_t>(2 * f + 1)] *= factor;
        }
        k.data.resize(static_cast<std::size_t>(2 * end));
        return k;
    };
    struct Case
    {
        const char* templateValue;
        int height, stringIndex;
        int durationMs, endMs;
        int articulations;
        int rate;
    };
    for (const Case& f : {Case{"classical_guitar", 57, 3, 1000, 2000, 0, 48000},     // sounds beyond the end
                          Case{"classical_guitar", 57, 3, 1000, 1000, 0, 44100},     // resampled, end with the note
                          Case{"classical_guitar", 57, 3, 1000, 6000, kPalmMute, 48000},  // ends by itself before that
                          Case{"lute", 55, 4, 500, 1500, 0, 48000},
                          Case{"oud", 52, 3, 500, 800, 0, 44100}})
    {
        CAPTURE(f.templateValue);
        CAPTURE(f.endMs);
        CAPTURE(f.rate);
        Instrument i = plucktest::pluckInstrument(f.templateValue, inst, QStringLiteral("lib:") + QString::fromLatin1(f.templateValue));
        adoptCoreStrings(i);
        ToneSpec t;
        t.instrument = QStringLiteral("x");
        t.height = f.height;
        t.stringIndex = f.stringIndex;
        t.durationMs = f.durationMs;
        t.articulations = f.articulations;
        ToneSpec withEnd = t;
        withEnd.endMs = f.endMs;
        const auto t0 = std::chrono::steady_clock::now();
        const Sound without = renderTone(i, t, f.rate);
        const auto t1 = std::chrono::steady_clock::now();
        const Sound sympathetic = renderTone(i, withEnd, f.rate);
        const auto t2 = std::chrono::steady_clock::now();
        REQUIRE(without.frames() > 0);
        const Sound target = dampedOff(without, f.endMs, f.rate);
        CHECK(sympathetic.frames() == target.frames());
        CHECK(sympathetic.data == target.data);
        MESSAGE(std::string(f.templateValue) << " " << f.height << ", end " << f.endMs << " ms, " << f.rate << " Hz: without end " << without.frames() / static_cast<double>(f.rate)
                          << " s in " << std::chrono::duration<double>(t1 - t0).count() << " s, with end " << sympathetic.frames() / static_cast<double>(f.rate)
                          << " s in " << std::chrono::duration<double>(t2 - t1).count() << " s");
    }
}

TEST_CASE("Loop 34k-8g-1 Measurement case: all articulations through the path of the app (LUMIVIZ_8G_MEASUREMENT)")
{
    // 8g-1 (S241): what only the app does: guitar, lute, oud as files of their own, loaded as in the program, one loop
    // per articulation (one bar, 120 BPM) through planning (string choice, strum, chain as one tone) and compute core,
    // with body and sympathetic strings. The note on the middle string at the 2nd fret, one second; the chord is the
    // first major chord of the bundled collection of the instrument, without and with capo 2. Per articulation:
    // - Loudness of the pass (EBU R128 from `AudioCore`): integrated, momentary maximum, against down by the momentary
    //   maximum (the flageolet against the open string); the loudest single tone with its note;
    // - Peak in dBFS and against down: the test instruments do not carry a measured level yet (it comes with the
    //   `.lvinst` in 34k-9), an absolute limit like LV1 a does not apply here;
    // - Compute time: the tones of the pass (`renderTone`, one thread), the smaller of two runs (the first loads body
    //   and table), against the duration of the computed tones.
    // Only this is checked: no pass silent, no number infinite. Result as a table to `<file.md>`; `LUMIVIZ_34K_ONLY`
    // selects instruments. Without the variable only this message.
    using namespace lumi::loop;
    const char* imagePath = std::getenv("LUMIVIZ_8G_MEASUREMENT");
    if (imagePath == nullptr || *imagePath == '\0')
    {
        MESSAGE("LUMIVIZ_8G_MEASUREMENT=<file.md> measures all articulations on guitar, lute, oud through planning and loop core (loudness, peak, compute time)");
        return;
    }
    const std::string only = std::getenv("LUMIVIZ_34K_ONLY") != nullptr ? std::getenv("LUMIVIZ_34K_ONLY") : "";
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    setOwnInstrumentFolderForTests(folder.path());
    struct Restore
    {
        ~Restore() { setOwnInstrumentFolderForTests(QString()); }
    } back;
    const QJsonObject inst = plucktest::tunedInstruments();
    constexpr int kRate = 48000;

    std::ofstream md(imagePath, std::ios::binary);
    REQUIRE(md.good());
    md << "# Gezupfte Saite — Spielweisen über den Weg der App (34k-8g-1)\n\n"
          "> Geschrieben vom Testfall `Loop 34k-8g-1 Messfall` (`LUMIVIZ_8G_MEASUREMENT`), nicht von Hand. Gitarre, Laute, Oud als eigene "
          "Datei, geladen wie im Programm; je Spielweise ein Loop (ein Takt, 120 BPM, 2 s) durch Planung und Rechenkern, mit Körper und "
          "mitschwingenden Saiten. Die Note auf der mittleren Saite am 2. Bund, 1 s; Ketten wechseln nach 250 ms; der Akkord ist der "
          "erste Dur-Akkord der mitgelieferten Sammlung. *gegen* = Momentary-Maximum gegen Down (das Flageolett gegen die leere "
          "Saite); *Spitze* = Sample-Spitze des Durchlaufs — die Testinstrumente tragen noch keinen gemessenen Pegel (der kommt mit "
          "der `.lvinst` in 34k-9), deshalb zählt nur *Spitze gegen Down*; *lautester Ton* = Momentary-Maximum des lautesten "
          "Einzeltons mit seiner Note; *Rechenzeit* = Töne des Durchlaufs auf einem Thread, das Kleinere aus zwei Läufen, gegen die "
          "Dauer der gerechneten Töne; *davon Kern* = derselbe Auftrag nur am Kern (Aufbau und Schleife über die Länge des Klangs, "
          "ohne Faltung mit dem Körper); *Steg s* = derselbe Auftrag durch `rechneStegTon` (Kern, Faltung, Ende am Druck); "
          "*Ton s* = `rendereTon` mit schon geladenem Instrument; *Tondauer* = Summe der Längen der gerechneten Klänge.\n\n";
    md << "| Instrument | Spielweise | Töne | LUFS integriert | Momentary max | gegen LU | Spitze dBFS | Spitze gegen Down dB | lautester Ton LUFS (Note) | Rechenzeit s (% der Tondauer) | davon Kern s (%) | Steg s | Ton s | Tondauer s |\n"
          "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
    const auto number = [](double x, int positions) {
        if (!std::isfinite(x) || x <= lumi::audio::kLufsSilence) return std::string("—");
        std::ostringstream o;
        o << std::fixed << std::setprecision(positions) << x;
        return o.str();
    };

    for (const std::string templateValue : {"classical_guitar", "lute", "oud"})
    {
        if (!only.empty() && ("," + only + ",").find("," + templateValue + ",") == std::string::npos) continue;
        CAPTURE(templateValue);
        // the instrument as a file of its own, once without and once with capo 2
        Instrument i = plucktest::pluckInstrument(templateValue, inst, QStringLiteral("lib:") + QString::fromStdString(templateValue));
        adoptCoreStrings(i);
        REQUIRE(i.strings.isStringInstrument());
        const QString file = QStringLiteral("kern_") + QString::fromStdString(templateValue);
        REQUIRE(saveInstrument(i, folder.filePath(file + QStringLiteral(".lvinst"))));
        Instrument withCapo = i;
        withCapo.strings.capo = 2;
        REQUIRE(saveInstrument(withCapo, folder.filePath(file + QStringLiteral("_capo.lvinst"))));
        const QString name = QStringLiteral("user:") + file, nameCapo = name + QStringLiteral("_capo");
        const InstrumentLookup info = instrumentInfo();
        REQUIRE(info(name).strings == i.strings);
        REQUIRE(info(nameCapo).strings.capo == 2);

        const int s = i.strings.count() / 2;
        const int h = i.strings.openNote[static_cast<std::size_t>(s)] + 2;
        const auto note = [&](int step, int length, int height, int kind = 0) {
            Note n{step, length, height};
            n.stringIndex = s;
            n.articulations = kind;
            return n;
        };
        // the first major chord of the collection that the instrument can play with and without a capo
        const std::vector<Chord> chords = bundledChords(withCapo.strings);
        const auto dur = std::find_if(chords.begin(), chords.end(), [](const Chord& a) { return a.kind == QLatin1String("major"); });
        REQUIRE(dur != chords.end());
        const std::vector<Note> grip = chordNotes(*dur, i.strings, 0, 8, 0), gripCapo = chordNotes(*dur, withCapo.strings, 0, 8, 0);
        REQUIRE(grip.size() >= 3);
        REQUIRE(gripCapo.size() == grip.size());

        struct Articulation
        {
            std::string name;
            bool capo = false;
            std::vector<Note> notes;
            std::vector<Stroke> strokes;
            std::vector<LanePoint> vibrato;
        };
        std::vector<Articulation> all;
        all.push_back({"Down", false, {note(0, 8, h)}, {}, {}});
        all.push_back({"Up", false, {note(0, 8, h)}, {Stroke{0, StrokeKind::Up, -1.0}}, {}});
        all.push_back({"Palm mute", false, {note(0, 8, h, kPalmMute)}, {}, {}});
        all.push_back({"Down leer", false, {note(0, 8, h - 2)}, {}, {}});
        all.push_back({"Harmonic (12. Bund)", false, {note(0, 8, h - 2 + 12, kHarmonic)}, {}, {}});
        all.push_back({"Tapping", false, {note(0, 8, h, kTapping)}, {}, {}});
        all.push_back({"Hammer-on 2 → 4", false, {note(0, 2, h), note(2, 6, h + 2, kLegato)}, {}, {}});
        all.push_back({"Pull-off 4 → 2", false, {note(0, 2, h + 2), note(2, 6, h, kLegato)}, {}, {}});
        all.push_back({"Slide 2 → 4", false, {note(0, 2, h), note(2, 6, h + 2, kSlide)}, {}, {}});
        Note bend = note(0, 8, h);
        bend.bend = {{0.0, 0.0}, {0.3, 1.0}};
        all.push_back({"Bend 1 Halbton", false, {bend}, {}, {}});
        all.push_back({"Vibrato 30 Cent", false, {note(0, 8, h)}, {}, {{0.0, 30.0}}});
        all.push_back({"Strum Down " + dur->title.toStdString(), false, grip, {Stroke{0, StrokeKind::Down, -1.0}}, {}});
        all.push_back({"Strum Up " + dur->title.toStdString(), false, grip, {Stroke{0, StrokeKind::Up, -1.0}}, {}});
        all.push_back({"Strum Down, Capo 2", true, gripCapo, {Stroke{0, StrokeKind::Down, -1.0}}, {}});

        double downMomentary = lumi::audio::kLufsSilence, downPeak = lumi::audio::kLufsSilence, openMomentary = lumi::audio::kLufsSilence;
        for (const Articulation& w : all)
        {
            CAPTURE(w.name);
            Loop loop;
            Pattern m;
            m.name = QStringLiteral("Probe");
            m.kind = PatternKind::Instrument;
            m.instrument = w.capo ? nameCapo : name;
            m.bars = 1;
            m.notes = w.notes;
            m.strokes = w.strokes;
            m.timeLanes.from(ControlLane::Vibrato) = w.vibrato;
            loop.pattern.push_back(m);
            loop.channels = {{QStringLiteral("Probe"), true, {{m.name, 0, 1}}}};
            loop.sanitize();

            const Procedure procedure = plane(loop, kRate, info);
            // computed twice, the smaller one: the first run of an instrument loads body and table
            Sounds sounds;
            double seconds = 1e9;
            for (int run = 0; run < 2; ++run)
            {
                const auto t0 = std::chrono::steady_clock::now();
                sounds = looptest::soundsWithoutEngine(procedure);
                seconds = std::min(seconds, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            }
            double toneDuration = 0.0, loudestTone = lumi::audio::kLufsSilence, coreAlone = 0.0, bridgeTone = 0.0, toneOnly = 0.0;
            int tones = 0;
            QString loudestName;
            for (std::size_t k = 0; k < sounds.size(); ++k)
            {
                const std::shared_ptr<const Sound>& sound = sounds[k];
                if (sound == nullptr || sound->frames() == 0) continue;
                toneDuration += static_cast<double>(sound->frames()) / kRate;
                ++tones;
                const QString& kname = procedure.soundNames[static_cast<qsizetype>(k)];
                const double single = lumi::audio::measureLoudness(sound->data, kRate).momentaryMaxLufs;
                if (single > loudestTone) loudestTone = single, loudestName = kname;
                // the same job on the core only (setup and loop over the length of the sound), without convolution with
                // the body
                ToneSpec ta;
                Instrument loaded;
                if (parseTone(kname, ta) && ta.part != TonePart::Own && fetchInstrument(ta.instrument, loaded))
                {
                    const Layer& sk = loaded.layers.front();
                    const std::shared_ptr<const lumi::core_models::ToneCore> tk = toneCoreFor(sk);
                    const std::shared_ptr<const SoundboardInSound> bk = soundboardOf(sk.bodyRef);
                    if (tk != nullptr && bk != nullptr)
                    {
                        // like `computeAtBridge` in Instrument.cpp: at the fixed rate of the core (RU1 a)
                        const double fixed = lumi::core_models::cores().type(sk.coreName.toStdString())->info.fixedRate;
                        const int coreRate = fixed > 0.0 ? static_cast<int>(fixed) : kRate;
                        lumi::core_models::ToneJob a = jobAtBridge(loaded, sk, ta.height, toneHz(ta.height), &ta, std::llround(ta.durationMs * kRate / 1000.0), 0,
                                                                 kRate, coreRate);
                        a.bridge = bk->bridge;
                        double best = 1e9;
                        for (int run = 0; run < 2; ++run)
                        {
                            const auto t0 = std::chrono::steady_clock::now();
                            const std::unique_ptr<lumi::core_models::BridgeCalculation> r = tk->beginAtBridge(a);
                            std::vector<lumi::core_models::BridgeForce> force;
                            if (r) r->advance(sound->frames() * coreRate / kRate, force);
                            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
                        }
                        coreAlone += best;
                        // the same job through `computeBridgeTone` (core, convolution with the body, end at the pressure)
                        double bestBridge = 1e9;
                        for (int run = 0; run < 2; ++run)
                        {
                            const auto t0 = std::chrono::steady_clock::now();
                            (void)computeBridgeTone(*tk, a, *bk, sound->frames() * coreRate / kRate);
                            bestBridge = std::min(bestBridge, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
                        }
                        bridgeTone += bestBridge;
                        // the whole tone with the instrument already loaded (without `fetchInstrument`)
                        double bestTone = 1e9;
                        for (int run = 0; run < 2; ++run)
                        {
                            const auto t0 = std::chrono::steady_clock::now();
                            (void)renderTone(loaded, ta, kRate);
                            bestTone = std::min(bestTone, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
                        }
                        toneOnly += bestTone;
                    }
                }
            }
            REQUIRE(procedure.passFrames > 0);
            std::vector<float> out(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
            compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), out.data());
            const lumi::audio::Loudness l = lumi::audio::measureLoudness(out, kRate);
            if (w.name == "Down") downMomentary = l.momentaryMaxLufs, downPeak = l.peakDb;
            if (w.name == "Down leer") openMomentary = l.momentaryMaxLufs;
            const bool flageolet = w.name.rfind("Harmonic", 0) == 0;
            const double reference = flageolet ? openMomentary : downMomentary;
            const double versusReference = w.name == "Down" ? std::nan("") : l.momentaryMaxLufs - reference;
            ToneSpec t;
            const int loudestPitch = parseTone(loudestName, t) ? t.height : -1;

            CHECK(l.momentaryMaxLufs > lumi::audio::kLufsSilence);
            CHECK(std::isfinite(l.peakDb));
            CHECK(std::isfinite(seconds));
            md << "| " << templateValue << " | " << w.name << " | " << tones << " | " << number(l.lufs, 1) << " | " << number(l.momentaryMaxLufs, 1)
               << " | " << number(versusReference, 1) << (flageolet ? " (leer)" : "") << " | " << number(l.peakDb, 1) << " | "
               << number(w.name == "Down" ? std::nan("") : l.peakDb - downPeak, 1) << " | " << number(loudestTone, 1) << " ("
               << loudestPitch << ") | " << number(seconds, 2) << " (" << number(toneDuration > 0.0 ? 100.0 * seconds / toneDuration : std::nan(""), 1)
               << " %) | " << number(coreAlone, 2) << " (" << number(toneDuration > 0.0 ? 100.0 * coreAlone / toneDuration : std::nan(""), 1) << " %) | "
               << number(bridgeTone, 2) << " | " << number(toneOnly, 2) << " | " << number(toneDuration, 2) << " |\n";
            md.flush();
            MESSAGE(templateValue << " " << w.name << ": " << tones << " tones, momentary max " << l.momentaryMaxLufs << " LUFS, peak " << l.peakDb
                            << " dBFS, " << seconds << " s for " << toneDuration << " s tone");
        }
    }
}

TEST_CASE("Loop GS-4 Measurement case: LU per dB of velocity level on the model (CA3; LUMIVIZ_CA3_MEASUREMENT)")
{
    // CA3 a (S262): the table of the Iowa guitar (GS7-4 a) is widened by the factor of the model (like GS7-4-1 a on the
    // oud). Eight placements per instrument, one tone of 1 s each through planning and compute core (the program
    // chooses the string), with strength 0 dB and −10 dB; LU per dB = difference of the momentary maximum / 10. The oud
    // is the counter-check of the method (S260: median 0.736). Without the variable only this message.
    using namespace lumi::loop;
    const char* imagePath = std::getenv("LUMIVIZ_CA3_MEASUREMENT");
    if (imagePath == nullptr || *imagePath == '\0')
    {
        MESSAGE("LUMIVIZ_CA3_MEASUREMENT=<file.md> measures LU per dB of velocity level on classical_guitar_6d and oud (median over eight placements)");
        return;
    }
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    constexpr int kRate = 48000;
    const InstrumentLookup info = instrumentInfo();
    std::ofstream md(imagePath, std::ios::binary);
    REQUIRE(md.good());
    md << "# LU je dB Stufe am Modell (CA3, S262)\n\n> Geschrieben vom Testfall `Loop GS-4 Messfall` (`LUMIVIZ_CA3_MEASUREMENT`). "
          "Je Lage ein Ton von 1 s (120 BPM, 8 Schritte) ueber Planung und Rechenkern, Staerke 0 und −10 dB; Momentary-Maximum "
          "(EBU R128).\n\n| Instrument | Note | 0 dB LUFS | −10 dB LUFS | LU je dB |\n|---|---|---|---|---|\n";
    const std::map<std::string, std::vector<int>> placements = {{"classical_guitar_6d", {40, 45, 50, 55, 60, 65, 70, 76}},
                                                           {"oud", {40, 45, 50, 55, 60, 65, 70, 74}}};
    for (const auto& [name, pitches] : placements)
    {
        CAPTURE(name);
        REQUIRE(info(QString::fromStdString(name)).strings.isStringInstrument());
        std::vector<double> factors;
        for (const int height : pitches)
        {
            double lufs[2] = {0.0, 0.0};
            for (int k = 0; k < 2; ++k)
            {
                Loop loop;
                Pattern m;
                m.name = QStringLiteral("Probe");
                m.kind = PatternKind::Instrument;
                m.instrument = QString::fromStdString(name);
                m.bars = 1;
                Note n{0, 8, height};
                n.loudness = k == 0 ? 1.0 : std::pow(10.0, -10.0 / 20.0);
                m.notes = {n};
                loop.pattern.push_back(m);
                loop.channels = {{QStringLiteral("Probe"), true, {{m.name, 0, 1}}}};
                loop.sanitize();
                const Procedure procedure = plane(loop, kRate, info);
                const Sounds sounds = looptest::soundsWithoutEngine(procedure);
                REQUIRE(procedure.passFrames > 0);
                std::vector<float> out(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
                compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), out.data());
                lufs[k] = lumi::audio::measureLoudness(out, kRate).momentaryMaxLufs;
                CHECK(lufs[k] > lumi::audio::kLufsSilence);
            }
            const double factor = (lufs[0] - lufs[1]) / 10.0;
            factors.push_back(factor);
            md << "| " << name << " | " << height << " | " << lufs[0] << " | " << lufs[1] << " | " << factor << " |\n";
        }
        std::sort(factors.begin(), factors.end());
        const double median = 0.5 * (factors[3] + factors[4]);
        md << "| " << name << " | **Median** | | | **" << median << "** |\n";
        md.flush();
        MESSAGE(name << ": Median " << median << " LU per dB (" << factors.front() << " … " << factors.back() << ")");
    }
}

TEST_CASE("Loop GS-4 Capricho: grips of the planning (CA1; S262)")
{
    // CA1 a (S262): Before building the strings from the hand position of the barre, count how many tones the planning
    // already puts on the string of that position. The case writes the grip of the planning per note (`gripNotes`) and
    // checks that every slurred note (legato, slide) finds its previous one on the same string and that the flageolets
    // at the 7th fret play the third partial. With `LUMIVIZ_CA1_GRIPS=<datei.tsv>` it writes the grips as a table.
    using namespace lumi::loop;
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    Loop loop;
    QStringList errorText;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/full/capricho_arabe_demo.lvloop"), loop, &errorText));
    loop.sanitize();
    REQUIRE(loop.pattern.size() == 1u);
    const Pattern& pattern = loop.pattern.front();
    const InstrumentLookup info = instrumentInfo();
    const StringSet strings = info(pattern.instrument).strings;
    REQUIRE(strings.count() == 6);
    CHECK(strings.openNote.front() == 38);  // D2: the sixth string in D
    const std::vector<Handle> grips = gripNotes(pattern, strings);
    REQUIRE(grips.size() == pattern.notes.size());
    int connected = 0, missing = 0, flageolets = 0;
    for (std::size_t i = 0; i < grips.size(); ++i)
    {
        const Note& n = pattern.notes[i];
        if ((n.articulations & kConnected) != 0)
        {
            ++connected;
            if (grips[i].connectionMissing)
            {
                ++missing;
                MESSAGE("without previous note: step " << n.step << " pitch " << n.height);
            }
        }
        if ((n.articulations & kHarmonic) != 0 && n.step == 0)
        {
            ++flageolets;
            CHECK(grips[i].partial == 3);
        }
    }
    CHECK(missing == 0);
    CHECK(flageolets == 3);
    MESSAGE(pattern.notes.size() << " notes, " << connected << " slurred, of these without previous note " << missing);

    const QString imagePath = qEnvironmentVariable("LUMIVIZ_CA1_GRIPS");
    if (imagePath.isEmpty())
    {
        MESSAGE("LUMIVIZ_CA1_GRIPS not set: no table written");
        return;
    }
    std::ofstream out(imagePath.toStdString());
    REQUIRE(out.good());
    out << "schritt\tversatz\thoehe\tartikulationen\tsaite_gesetzt\tsaite\tbund\tgreifbar\tteilton\n";
    for (std::size_t i = 0; i < grips.size(); ++i)
    {
        const Note& n = pattern.notes[i];
        const Handle& g = grips[i];
        out << n.step << '\t' << n.startOffset << '\t' << n.height << '\t' << n.articulations << '\t' << n.stringIndex << '\t'
            << g.stringIndex << '\t' << g.fret << '\t' << (g.playable ? 1 : 0) << '\t' << g.partial << '\n';
    }
}
