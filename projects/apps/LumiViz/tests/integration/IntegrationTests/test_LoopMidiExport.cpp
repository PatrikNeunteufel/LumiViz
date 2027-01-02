/**
 ****************************************************************************************
 * @file   test_LoopMidiExport.cpp
 * @brief  Loop, stage 35f: a loop as a MIDI file: writing, export, there and back
 *         through the import, and through the panel (docs/audio/Loop_Konzept.md §4r; ME1 a to ME5 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without sound. The test reads the instruments and kits from the working directory. The last case goes
 * through the panel as in the program (button, right click, file choice replaced); no window appears.
 * `LUMIVIZ_MIDI_EXPORT_IMAGE=<datei.png>` stores an image of the panel and one of the channel menu
 * (`_menu`).
 ****************************************************************************************
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/MidiExport.hpp"
#include "loop/MidiWindow.hpp"
#include "loop/MidiLoop.hpp"
#include "loop/MidiWriter.hpp"
#include "loop/BarRuler.hpp"
#include "loop/ToneCache.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>

#include <algorithm>
#include <climits>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace lumi::loop;
using namespace lumi::loop::midi;

namespace
{

/// As in test_LoopMidiWindow: fake generators and fake decoding.
class FakeExportEngine : public fake::FakeMixEngine
{
public:
    [[nodiscard]] AudioStreamHandle mixerAddGenerator(AudioStreamHandle, IAudioGenerator*) override
    {
        Stream s;
        s.file = QStringLiteral("<generator>");
        s.duration = INT_MAX;
        s.holds = true;
        m_streams.push_back(s);
        return last();
    }
    [[nodiscard]] std::vector<float> decodeStereo(const QString&, int, double) override { return std::vector<float>(200, 0.5f); }
};

/// A note as it sounds: start and duration in steps from the start of the loop.
struct Played
{
    double start = 0.0;
    double duration = 0.0;
    int height = 60;
    double loudness = 1.0;
};

std::vector<Played> played(const Loop& loop, const QString& channelName)
{
    std::vector<Played> out;
    const int perBar = loop.stepsPerBar();
    for (const Channel& k : loop.channels)
    {
        if (k.name != channelName) continue;
        for (const LoopClip& clip : k.clips)
        {
            const Pattern* m = loop.findPattern(clip.pattern);
            if (m == nullptr || m->kind != PatternKind::Instrument) continue;
            for (int r = 0; r < clip.repeats; ++r)
                for (const Note& n : m->notes)
                    out.push_back({static_cast<double>((clip.startBar + r * m->bars) * perBar) + noteStart(n), noteDuration(n), n.height,
                                   n.loudness * m->loudness});
        }
    }
    std::sort(out.begin(), out.end(), [](const Played& a, const Played& b) { return a.start != b.start ? a.start < b.start : a.height < b.height; });
    return out;
}

/// Per strike of a drum channel: step from the start, kind of the role, volume.
struct DrumStrike
{
    int step = 0;
    QString kind;
    double loudness = 1.0;
};

std::vector<DrumStrike> beats(const Loop& loop, const QString& channelName)
{
    std::vector<DrumStrike> out;
    const int perBar = loop.stepsPerBar();
    for (const Channel& k : loop.channels)
    {
        if (k.name != channelName) continue;
        for (const LoopClip& clip : k.clips)
        {
            const Pattern* m = loop.findPattern(clip.pattern);
            if (m == nullptr || m->kind != PatternKind::Drumkit) continue;
            for (int r = 0; r < clip.repeats; ++r)
                for (std::size_t s = 0; s < m->rows.size() && s < m->lanes.size(); ++s)
                    for (std::size_t i = 0; i < m->rows[s].size(); ++i)
                        if (m->rows[s][i] > 0.0)
                            out.push_back({(clip.startBar + r * m->bars) * perBar + static_cast<int>(i), readRole(m->lanes[s].role)->kind,
                                           m->rows[s][i]});
        }
    }
    std::sort(out.begin(), out.end(), [](const DrumStrike& a, const DrumStrike& b) { return a.step != b.step ? a.step < b.step : a.kind < b.kind; });
    return out;
}

const Pattern& firstPattern(const Loop& loop, const QString& channelName)
{
    for (const Channel& k : loop.channels)
        if (k.name == channelName && !k.clips.empty())
            if (const Pattern* m = loop.findPattern(k.clips[0].pattern)) return *m;
    FAIL("no pattern for " << channelName.toStdString());
    static const Pattern kEmpty;
    return kEmpty;
}

/// The time of a tick in milliseconds according to the tempo of the file.
double msOf(const MidiFile& d, double tick)
{
    double ms = 0.0;
    double to = 0.0;
    double bpm = 120.0;
    for (const MidiTempo& t : d.tempo)
    {
        if (static_cast<double>(t.tick) >= tick) break;
        ms += (static_cast<double>(t.tick) - to) * 60000.0 / bpm / d.ticksPerQuarter;
        to = static_cast<double>(t.tick);
        bpm = t.bpm;
    }
    return ms + (tick - to) * 60000.0 / bpm / d.ticksPerQuarter;
}

Track trackFromKit(const DrumKit& kit, const char* kind)
{
    const KitSound* sound = kit.findFor(Role{QString::fromLatin1(kind), 1});
    REQUIRE(sound != nullptr);
    return trackFromKitSound(*sound);
}

/// Piano (2 bars, twice, with sustain, expression, una corda), flute (1 bar, three times from bar 2, with pitch), drums
/// from the kit `classic` (1 bar, four times), a channel switched off; 100 BPM, from bar 3 a jump to 120.
Loop probe()
{
    Loop loop;
    loop.tags.title = QStringLiteral("Probe");
    loop.bpm = 100.0;
    loop.tempo = {{32.0, 100.0}, {32.0, 120.0}};

    Pattern piano;
    piano.name = QStringLiteral("Klavier");
    piano.kind = PatternKind::Instrument;
    piano.instrument = QStringLiteral("grand_piano");
    piano.bars = 2;
    piano.pan = 0.5;
    Note n1{0, 4, 60};
    n1.loudness = 0.5;
    Note n2{2, 2, 64};
    n2.loudness = 0.81;
    n2.startOffset = 0.3;
    Note n3{5, 3, 67};
    n3.endOffset = -0.5;
    Note n4{16, 8, 48};
    n4.loudness = 0.2;
    piano.notes = {n1, n2, n3, n4};
    piano.timeLanes.from(ControlLane::Sustain) = {{4.0, 0.0}, {4.0, 1.0}, {20.0, 1.0}, {20.0, 0.0}};
    piano.timeLanes.from(ControlLane::Expression) = {{0.0, 1.0}, {8.0, 0.5}, {16.0, 0.5}, {16.0, 1.0}};
    piano.timeLanes.switchControl = {{QStringLiteral("unaCorda"), {{8.0, 1.0}, {24.0, 0.0}}}};

    Pattern flute;
    flute.name = QStringLiteral("Floete");
    flute.kind = PatternKind::Instrument;
    flute.instrument = QStringLiteral("synth_flute");
    flute.bars = 1;
    Note f1{0, 4, 72};
    Note f2{8, 8, 74};
    f2.loudness = 0.6;
    flute.notes = {f1, f2};
    flute.timeLanes.from(ControlLane::Pitch) = {{4.0, 0.0}, {12.0, 1.0}};

    DrumKit kit;
    REQUIRE(fetchKit(QStringLiteral("classic"), kit));
    Pattern drums;
    drums.name = QStringLiteral("Drums");
    drums.kind = PatternKind::Drumkit;
    drums.kit = QStringLiteral("classic");
    drums.bars = 1;
    drums.lanes = {trackFromKit(kit, "kick"), trackFromKit(kit, "snare"), trackFromKit(kit, "hat")};
    drums.rows = {std::vector<double>(16, 0.0), std::vector<double>(16, 0.0), std::vector<double>(16, 0.0)};
    drums.rows[0][0] = drums.rows[0][8] = 1.0;
    drums.rows[1][4] = drums.rows[1][12] = 0.7;
    for (std::size_t i = 0; i < 16; i += 2) drums.rows[2][i] = 0.5;

    loop.pattern = {piano, flute, drums};
    loop.channels = {{QStringLiteral("Klavier"), true, {{QStringLiteral("Klavier"), 0, 2}}},
                    {QStringLiteral("Floete"), true, {{QStringLiteral("Floete"), 1, 3}}},
                    {QStringLiteral("Drums"), true, {{QStringLiteral("Drums"), 0, 4}}},
                    {QStringLiteral("Aus"), false, {{QStringLiteral("Floete"), 0, 1}}}};
    loop.channels[0].gainDb = -6.0;
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_CASE("Loop MIDI 35f: writing and reading give the same file")
{
    MidiFile d;
    d.format = 1;
    d.lanes = 3;
    d.ticksPerQuarter = 960;
    d.title = "Titel mit Ümlaut";
    d.voices = {{1, 0, 0, "Piano", {{0, 960, 60, 100}, {0, 1920, 64, 90}, {960, 2880, 60, 1}}, {"lumiviz:instrument=grand_piano"}},
                 {2, 0, 2, "Mix", {{100, 200, 40, 127}}, {"lumiviz:instrument=bass", "lumiviz:kit=classic"}},
                 {2, 0, 9, "Mix", {{0, 240, 36, 80}, {480, 720, 38, 70}}, {"lumiviz:instrument=bass", "lumiviz:kit=classic"}}};
    MidiChannel piano;
    piano.controllers = {{0, 7, 100}, {0, 101, 0}, {0, 100, 0}, {0, 6, 12}, {0, 38, 50}, {480, 64, 127}, {480, 64, 0}, {960, 11, 3}};
    piano.bend = {{0, 0, -8192}, {500, 0, 8191}, {600, 0, 0}};
    piano.programme = {{0, 0, 5}, {1500, 0, 7}};
    MidiChannel bass;
    bass.channel = 2;
    bass.programme = {{0, 0, 33}};
    MidiChannel empty;  // a channel without notes: its values are in track 0
    empty.channel = 5;
    empty.controllers = {{10, 10, 0}};
    d.channels = {piano, bass, empty};
    d.tempo = {{0, 60'000'000.0 / 500'000.0}, {1920, 60'000'000.0 / 428'571.0}};
    d.timeSignatures = {{0, 3, 4}, {2880, 6, 8}};
    d.end = 2880;

    const std::string bytes = writeMidi(d);
    MidiError errorText = MidiError::None;
    const auto loaded = readMidi(bytes, &errorText);
    REQUIRE(loaded);
    CHECK(errorText == MidiError::None);
    CHECK(loaded->title == d.title);
    CHECK(loaded->voices == d.voices);
    CHECK(loaded->channels == d.channels);
    CHECK(loaded->tempo == d.tempo);
    CHECK(loaded->timeSignatures == d.timeSignatures);
    CHECK(*loaded == d);
    CHECK(bytes.substr(8, 6) == std::string("\0\x01\0\x03\x03\xC0", 6));  // format 1, three tracks, 960
}

TEST_CASE("Loop MIDI 35f: a loop as MIDI and back through the import")
{
    const Loop loop = probe();
    const MidiExport e = asMidi(loop);
    const MidiFile& d = e.file;
    CHECK(e.messages == MidiExportMessages{});

    // --- the file: track 0 and one per enabled channel; drums on 10
    CHECK(d.title == "Probe");
    CHECK(d.lanes == 4);
    REQUIRE(d.voices.size() == 3);
    CHECK(d.voices[0].name == "Klavier");
    CHECK(d.voices[0].channel == 0);
    CHECK(d.voices[0].texts == std::vector<std::string>{"lumiviz:instrument=grand_piano"});
    CHECK(d.voices[1].channel == 1);
    CHECK(d.voices[2].channel == kDrumChannel);
    CHECK(d.voices[2].texts == std::vector<std::string>{"lumiviz:kit=classic"});
    CHECK(d.voices[0].notes.size() == 8);  // two repeats
    CHECK(d.voices[1].notes.size() == 6);  // three
    CHECK(d.voices[2].notes.size() == 4 * (2 + 2 + 8));
    REQUIRE(d.tempo.size() == 2);
    CHECK(d.tempo[0].bpm == doctest::Approx(100.0));
    CHECK(d.tempo[1].tick == 32 * 240);
    CHECK(d.tempo[1].bpm == doctest::Approx(120.0));
    CHECK(d.timeSignatures == std::vector<MidiTimeSignature>{{0, 4, 4}});
    // velocity v = round(127 · √loud): 0.5 → 90, 0.81 → 114, 1 → 127, 0.2 → 57
    CHECK(d.voices[0].notes[0].strength == 90);
    // RPN 0 before the first pitch bend of the flute
    const MidiChannel* flute = d.findChannel(0, 1);
    REQUIRE(flute != nullptr);
    const double range = [] {
        Instrument f;
        REQUIRE(fetchInstrument(QStringLiteral("synth_flute"), f));
        return instrumentPitchRangeHt(f);
    }();
    REQUIRE(range > 0.0);
    CHECK(std::count_if(flute->controllers.begin(), flute->controllers.end(), [](const MidiValue& w) { return w.number == 101; }) == 2);
    CHECK(flute->programme == std::vector<MidiValue>{{0, 0, programFor(QStringLiteral("synth_flute"))}});

    // --- written and read: the same file
    const std::string bytes = writeMidi(d);
    const auto loaded = readMidi(bytes);
    REQUIRE(loaded);
    CHECK(*loaded == d);

    // --- through the import: the same instruments (via the texts), the same notes, contours, faders, tempo
    MidiOptions o = suggestion(*loaded);
    REQUIRE(o.voices.size() == 3);
    CHECK(o.voices[0].instrument == QStringLiteral("grand_piano"));
    CHECK(o.voices[1].instrument == QStringLiteral("synth_flute"));
    CHECK(o.voices[2].kit == QStringLiteral("classic"));
    o.stepsPerBeat = 4;
    const auto [again, m] = asLoop(*loaded, o);
    CHECK(m == MidiMessages{});
    CHECK(again.bpm == 100.0);
    REQUIRE(again.tempo.size() == 2);
    CHECK(again.tempo[0].position == doctest::Approx(32.0));
    CHECK(again.tempo[1].bpm == doctest::Approx(120.0));
    CHECK(again.tags.title == QStringLiteral("Probe"));
    REQUIRE(again.channels.size() == 3);
    CHECK(again.channels[0].name == QStringLiteral("Klavier"));
    CHECK(std::abs(again.channels[0].gainDb - -6.0) < 0.1);
    CHECK(again.channels[1].gainDb == 0.0);
    CHECK(std::abs(firstPattern(again, QStringLiteral("Klavier")).pan - 0.5) <= 1.0 / 63.0);

    double timeError = 0.0;
    double strengthError = 0.0;
    for (const QString& name : {QStringLiteral("Klavier"), QStringLiteral("Floete")})
    {
        const std::vector<Played> previous = played(loop, name);
        const std::vector<Played> after = played(again, name);
        REQUIRE(previous.size() == after.size());
        for (std::size_t i = 0; i < previous.size(); ++i)
        {
            CHECK(after[i].height == previous[i].height);
            timeError = std::max({timeError, std::abs(after[i].start - previous[i].start),
                                   std::abs(after[i].start + after[i].duration - previous[i].start - previous[i].duration)});
            strengthError = std::max(strengthError, std::abs(std::sqrt(after[i].loudness) - std::sqrt(previous[i].loudness)));
        }
    }
    MESSAGE("largest time error " << timeError * 240.0 << " ticks, strength " << strengthError * 127.0 << " steps of 127");
    CHECK(timeError <= 0.5 / 240.0 + 1e-9);   // half a tick
    CHECK(strengthError <= 0.5 / 127.0 + 1e-9);  // half a step

    // drums: the same strikes with the same roles
    const std::vector<DrumStrike> strikesBefore = beats(loop, QStringLiteral("Drums"));
    const std::vector<DrumStrike> strikesAfter = beats(again, QStringLiteral("Drums"));
    REQUIRE(strikesBefore.size() == strikesAfter.size());
    for (std::size_t i = 0; i < strikesBefore.size(); ++i)
    {
        CHECK(strikesAfter[i].step == strikesBefore[i].step);
        CHECK(strikesAfter[i].kind == strikesBefore[i].kind);
        CHECK(std::abs(std::sqrt(strikesAfter[i].loudness) - std::sqrt(strikesBefore[i].loudness)) <= 0.5 / 127.0 + 1e-9);
    }

    // contours: the same as before at every position (next to a jump, not exactly on it)
    const Pattern& piano = firstPattern(again, QStringLiteral("Klavier"));
    const Pattern& pianoBefore = firstPattern(loop, QStringLiteral("Klavier"));
    const auto compare = [&](const Pattern& a, const Pattern& b, ControlLane lane, double from, double to, double length, double limit) {
        double errorText = 0.0;
        for (double x = from; x < to; x += 0.25)
        {
            if (std::abs(x - std::round(x)) < 1e-9 && std::fmod(x, 4.0) == 0.0) continue;  // jumps lie on beats
            const double target = curveAt(b.timeLanes.from(lane), std::fmod(x - from, length), laneDefault(lane));
            const double actual = curveAt(a.timeLanes.from(lane), x, laneDefault(lane));
            errorText = std::max(errorText, std::abs(actual - target));
        }
        CHECK(errorText <= limit);
        return errorText;
    };
    CHECK(compare(piano, pianoBefore, ControlLane::Sustain, 0.0, 64.0, 32.0, 0.0) == 0.0);
    MESSAGE("Expression: largest error " << compare(piano, pianoBefore, ControlLane::Expression, 0.0, 64.0, 32.0, 0.01));
    const Pattern& flutePattern = firstPattern(again, QStringLiteral("Floete"));
    const Pattern& fluteBefore = firstPattern(loop, QStringLiteral("Floete"));
    // the flute starts at bar 2 (step 16); the import's pattern counts from the start of the loop
    MESSAGE("Pitch: largest error " << compare(flutePattern, fluteBefore, ControlLane::Pitch, 16.0, 64.0, 16.0, 0.01 * range));
    REQUIRE(piano.timeLanes.switchControl.size() == 1);
    const std::vector<LanePoint>& una = piano.timeLanes.switchControl[0].points;
    CHECK(levelAt(una, 7.5) == 0.0);
    CHECK(levelAt(una, 8.5) == 1.0);
    CHECK(levelAt(una, 24.5) == 0.0);
    CHECK(levelAt(una, 40.5) == 1.0);  // second repeat
}

TEST_CASE("Loop MIDI 35f: swing and tempo ramp — every note at the time of the loop core")
{
    Loop loop;
    loop.bpm = 90.0;
    loop.swing = 0.6;
    loop.tempo = {{0.0, 90.0, 3}, {32.0, 150.0, 3}};
    Pattern m;
    m.name = QStringLiteral("Lauf");
    m.kind = PatternKind::Instrument;
    m.instrument = QStringLiteral("synth_flute");
    m.bars = 3;
    for (int s = 0; s < 48; ++s)
    {
        Note n{s, 1, 60 + s % 12};
        n.startOffset = (s % 3) * 0.2;
        m.notes.push_back(n);
    }
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("Lauf"), true, {{QStringLiteral("Lauf"), 0, 1}}}};
    loop.sanitize();

    const MidiExport e = asMidi(loop);
    const MidiFile& d = e.file;
    REQUIRE(d.voices.size() == 1);
    CHECK(d.tempo.size() == 33);  // one per step of the ramp, fixed after that
    const TempoMap axis = loop.timeline();
    double stepError = 0.0;
    for (int k = 0; k <= 48; ++k) stepError = std::max(stepError, std::abs(msOf(d, k * 240.0) - axis.msAt(k)));
    double noteError = 0.0;
    for (std::size_t i = 0; i < m.notes.size(); ++i)
    {
        const Note& n = loop.pattern[0].notes[i];
        const double step = n.step;
        const bool shifted = n.step % 2 == 1;
        const double target =
            axis.msAt(step) + (shifted ? loop.swing * 0.5 * axis.stepMsAt(step) : 0.0) + n.startOffset * axis.stepMsAt(step);
        noteError = std::max(noteError, std::abs(msOf(d, static_cast<double>(d.voices[0].notes[i].start)) - target));
    }
    MESSAGE("Tempo ramp: steps up to " << stepError << " ms, notes up to " << noteError << " ms off the loop core");
    CHECK(stepError < 0.01);
    CHECK(noteError < 0.4);  // half a tick at 150 BPM: 0.21 ms
}

TEST_CASE("Loop MIDI 35f: messages; channels switched off; one channel alone; more than 15 channels")
{
    Loop loop;
    Pattern tone;
    tone.name = QStringLiteral("Ton");
    tone.kind = PatternKind::Instrument;
    tone.instrument = QStringLiteral("synth_flute");
    tone.bars = 1;
    Note a{0, 2, 60};
    a.articulations = 1;
    Note b{4, 2, 62};
    b.bend = {{0.0, 0.0}, {1.0, 2.0}};
    tone.notes = {a, b, Note{8, 2, 64}};
    tone.timeLanes.from(ControlLane::Vibrato) = {{0.0, 30.0}};
    Pattern waveform;
    waveform.name = QStringLiteral("Welle");
    waveform.kind = PatternKind::Wave;
    waveform.bars = 1;
    waveform.wave.file = QStringLiteral("gibt_es_nicht.wav");
    LoopClip withReverb(QStringLiteral("Ton"), 0, 2);
    withReverb.effects.series = {ClipHall{true}};
    loop.pattern = {tone, waveform};
    loop.channels = {{QStringLiteral("Eins"), true, {withReverb}},
                    {QStringLiteral("Welle"), true, {{QStringLiteral("Welle"), 0, 1}}},
                    {QStringLiteral("Aus"), false, {{QStringLiteral("Ton"), 0, 1}}}};
    loop.sanitize();

    const MidiExport e = asMidi(loop);
    MidiExportMessages expected;
    expected.waveClips = 1;
    expected.effects = 1;
    expected.articulations = 2;  // per played note
    expected.stringBend = 2;
    expected.otherLanes = 1;
    CHECK(e.messages == expected);
    CHECK(exportTexts(e.messages).size() == 5);
    REQUIRE(e.file.voices.size() == 1);  // the wave carries no notes, the channel switched off is missing
    CHECK(e.file.voices[0].name == "Eins");

    // a channel alone, even when switched off
    const MidiExport alone = asMidi(loop, QStringLiteral("Titel"), 2);
    REQUIRE(alone.file.voices.size() == 1);
    CHECK(alone.file.voices[0].name == "Aus");
    CHECK(alone.file.title == "Titel");
    CHECK(asMidi(loop, {}, 1).file.voices.empty());

    // 17 channels with notes and drums: 1 … 9, 11 … 16, then 1 and 2 again; the drums on 10
    Loop many;
    many.pattern = {tone};
    Pattern drums;
    drums.name = QStringLiteral("Drums");
    drums.kind = PatternKind::Drumkit;
    drums.bars = 1;
    drums.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick")}};
    drums.rows = {std::vector<double>(16, 0.0)};
    drums.rows[0][0] = 1.0;
    many.pattern.push_back(drums);
    for (int i = 0; i < 17; ++i) many.channels.push_back({QStringLiteral("K%1").arg(i), true, {{QStringLiteral("Ton"), 0, 1}}});
    many.channels.push_back({QStringLiteral("Drums"), true, {{QStringLiteral("Drums"), 0, 1}}});
    many.sanitize();
    const MidiExport v = asMidi(many);
    CHECK(v.messages.sharedChannels == 2);
    REQUIRE(v.file.voices.size() == 18);
    std::vector<int> channels;
    for (const MidiVoice& s : v.file.voices) channels.push_back(s.channel);
    CHECK(channels == std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15, 0, 1, 9});
    CHECK(v.file.voices.back().notes.at(0).height == 36);  // the kick on its key
}

TEST_CASE("Loop MIDI 35f: the program by the instrument")
{
    CHECK(programFor(QStringLiteral("grand_piano")) == 0);
    CHECK(programFor(QStringLiteral("synth_flute")) == 73);  // 38-9: Flute, not the first in the table (Piccolo)
    CHECK(programFor(QStringLiteral("finger_bass")) == 33);
    CHECK(programFor(QStringLiteral("gibt_es_nicht")) == 0);
    CHECK(programFor(QStringLiteral("clarinet")) == 71);  // 37-9
    CHECK(programFor(QStringLiteral("tenor_saxophone")) == 66);
    CHECK(programFor(QStringLiteral("synth_sax")) == 65);
    CHECK(programFor(QStringLiteral("sampled_alto_sax")) == 65);
    CHECK(programFor(QStringLiteral("flute")) == 73);  // 38-9
    CHECK(programFor(QStringLiteral("alto_flute")) == 73);  // none in General MIDI
    CHECK(programFor(QStringLiteral("sampled_alto_flute")) == 73);
    CHECK(programFor(QStringLiteral("shakuhachi")) == 77);
    CHECK(programFor(QStringLiteral("sampled_shakuhachi")) == 77);
    CHECK(programFor(QStringLiteral("pipe_organ")) == 19);
    CHECK(programFor(QStringLiteral("organ")) == 16);
    // the role of a key and back
    CHECK(roleForKey(42) == Role{QStringLiteral("hat"), 1});
    CHECK(roleForKey(46) == Role{QStringLiteral("open hat"), 1});
}

TEST_CASE("Loop MIDI 35f: Export MIDI... and Export track as MIDI... in the panel; saving suggests the name of the MIDI file")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    QTemporaryDir folder;
    REQUIRE(folder.isValid());

    const QString org = QCoreApplication::organizationName();
    const QString appName = QCoreApplication::applicationName();
    QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
    QCoreApplication::setApplicationName(QStringLiteral("LoopMidiExport"));
    QSettings().clear();
    ServiceContainer services;
    services.registerSingleton<IAudioEngine>([](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeExportEngine); });
    services.registerSingleton<IAudioPlayer>([](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new fake::FakePlayer); });
    services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });

    QString response;
    QString suggestion;
    QString filter;
    bool saving = false;
    QString select;
    QStringList messages;
    BarRuler::setFileChoiceForTests([&](bool s, const QString&, const QString& v, const QString& f) {
        saving = s;
        suggestion = v;
        filter = f;
        return response;
    });
    lumi::ui::setDialogObserverForTests([&](QDialog& dialog) {
        if (auto* box = qobject_cast<QMessageBox*>(&dialog)) messages << box->text();
        // the import window: the way it suggests
        return static_cast<int>(qobject_cast<MidiWindow*>(&dialog) != nullptr ? QDialog::Accepted : QDialog::Rejected);
    });
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        QString image = qEnvironmentVariable("LUMIVIZ_MIDI_EXPORT_IMAGE");
        if (!image.isEmpty())
        {
            image.insert(image.lastIndexOf(QLatin1Char('.')), QStringLiteral("_menu"));
            menu.adjustSize();
            CHECK(menu.grab().save(image));
        }
        for (QAction* a : menu.actions())
            if (a->text() == select) return a;
        return nullptr;
    });

    {
        LoopPanel panel(services);  // not shown
        panel.resize(1100, 320);
        auto* button = panel.findChild<QPushButton*>(QStringLiteral("loopExportMidi"));
        REQUIRE(button != nullptr);
        CHECK(button->text() == QStringLiteral("Export MIDI..."));
        button->click();  // without a loop: nothing
        CHECK(suggestion.isEmpty());

        // --- the probe as a MIDI file, without a title: the import takes the name of the file
        Loop source = probe();
        source.tags.title.clear();
        const std::string bytes = writeMidi(asMidi(source).file);
        const QString midiPath = folder.filePath(QStringLiteral("meine probe.mid"));
        {
            QFile f(midiPath);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(bytes.data(), static_cast<qint64>(bytes.size()));
        }
        QSettings().setValue(QStringLiteral("loop/lastDir"), folder.path());
        REQUIRE(panel.loadMidi(midiPath));
        CHECK(panel.loop().tags.title == QStringLiteral("meine probe"));
        CHECK(panel.suggestedName() == QStringLiteral("meine probe"));
        REQUIRE(panel.loop().channels.size() == 3);
        CHECK(panel.loop().findPattern(panel.loop().channels[1].clips[0].pattern)->instrument == QStringLiteral("synth_flute"));

        if (QString image = qEnvironmentVariable("LUMIVIZ_MIDI_EXPORT_IMAGE"); !image.isEmpty()) CHECK(panel.grab().save(image));

        // --- Save As...: the name of the MIDI file in the last folder of the loops
        response.clear();
        panel.findChild<QPushButton*>(QStringLiteral("loopSaveAs"))->click();
        CHECK(saving);
        CHECK(QFileInfo(suggestion) == QFileInfo(folder.filePath(QStringLiteral("meine probe.lvloop"))));

        // --- Export MIDI...: the name of the loop, filter MIDI; the file reads like the source
        response = folder.filePath(QStringLiteral("export.mid"));
        button->click();
        CHECK(saving);
        CHECK(QFileInfo(suggestion).fileName() == QStringLiteral("meine probe.mid"));
        CHECK(filter.contains(QStringLiteral("*.mid")));
        CHECK(messages.isEmpty());  // nothing left out
        QString message;
        const auto exported = readMidiFile(response, &message);
        INFO(message.toStdString());
        REQUIRE(exported);
        CHECK(exported->voices.size() == 3);
        CHECK(exported->title == "meine probe");

        // --- Export track as MIDI... on the name of the flute: suggested in the folder of the last export
        select = QStringLiteral("Export track as MIDI...");
        response = folder.filePath(QStringLiteral("floete"));  // without an extension: .mid is added
        BarRuler* axis = panel.barRuler();
        axis->resize(1100, 300);
        const QPoint place(10, axis->clipRectangle(1, 0).center().y());
        QContextMenuEvent event(QContextMenuEvent::Mouse, place, axis->mapToGlobal(place));
        QCoreApplication::sendEvent(axis, &event);
        CHECK(QFileInfo(suggestion) == QFileInfo(folder.filePath(QStringLiteral("meine probe - Floete.mid"))));
        const auto lane = readMidiFile(response + QStringLiteral(".mid"));
        REQUIRE(lane);
        REQUIRE(lane->voices.size() == 1);
        CHECK(lane->voices[0].name == "Floete");

        // --- Save: after that the file counts, no longer the name of the MIDI
        response = folder.filePath(QStringLiteral("gespeichert.lvloop"));
        panel.findChild<QPushButton*>(QStringLiteral("loopSave"))->click();
        CHECK(panel.file() == response);
        response.clear();
        panel.findChild<QPushButton*>(QStringLiteral("loopSaveAs"))->click();
        CHECK(QFileInfo(suggestion) == QFileInfo(folder.filePath(QStringLiteral("gespeichert.lvloop"))));
        CHECK(panel.suggestedName() == QStringLiteral("gespeichert"));
    }

    BarRuler::setFileChoiceForTests({});
    lumi::ui::setDialogObserverForTests({});
    lumi::ui::setMenuObserverForTests({});
    toneCache().clear();
    QSettings().clear();
    QCoreApplication::setOrganizationName(org);
    QCoreApplication::setApplicationName(appName);
}
