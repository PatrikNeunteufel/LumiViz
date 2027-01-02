/**
 ****************************************************************************************
 * @file   test_LoopMidiLoop.cpp
 * @brief  Loop, stage 35c: an arrangement from a MIDI file (docs/audio/Loop_Konzept.md §4r;
 *         decisions MI1 a to MI4 a, Patrik S300)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without audio and without a window; the test builds `MidiFile` by hand (reading is checked by
 * test_LoopMidiFile). It reads the kits and instruments from the working folder. With
 * `LUMIVIZ_MIDI_FOLDER=<folder>` the last case converts every `.mid` below it and checks the
 * time of every note against the ticks; `LUMIVIZ_MIDI_LOOPS=<folder>` writes the `.lvloop` files there.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/MidiLoop.hpp"

#include <QDir>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>

using namespace lumi::loop;
using namespace lumi::loop::midi;

namespace
{

/// A file with 480 ticks per quarter and one voice on channel 1.
MidiFile file(std::vector<MidiNote> notes)
{
    MidiFile d;
    d.format = 1;
    d.lanes = 1;
    d.voices.push_back({0, 0, 0, "Piano", std::move(notes)});
    for (const MidiNote& n : d.voices[0].notes) d.end = std::max(d.end, n.end);
    return d;
}

MidiOptions all(const MidiFile& d, int steps = 4)
{
    MidiOptions o = suggestion(d);
    o.stepsPerBeat = steps;
    return o;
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

/// All notes of a channel as start, end (steps from the start of the loop) and pitch.
struct Played
{
    double start;
    double end;
    int height;
    double loudness;
};
std::vector<Played> played(const Loop& loop, const Channel& channel)
{
    std::vector<Played> out;
    for (const LoopClip& clip : channel.clips)
    {
        const Pattern* m = loop.findPattern(clip.pattern);
        REQUIRE(m != nullptr);
        for (const Note& n : m->notes)
        {
            const double a = clip.startBar * loop.stepsPerBar() + noteStart(n);
            out.push_back({a, a + noteDuration(n), n.height, n.loudness});
        }
    }
    return out;
}

}  // namespace

TEST_SUITE("Loop MIDI conversion")
{
    TEST_CASE("Loop MIDI 35c: notes exact; strength 40 lg; tempo and time signature")
    {
        MidiFile d = file({{0, 480, 60, 127}, {500, 730, 64, 64}, {960, 960, 67, 1}});
        d.tempo = {{0, 100.0}, {960, 80.0}};
        d.timeSignatures = {{0, 3, 4}};
        const auto [loop, m] = asLoop(d, all(d), QStringLiteral("Titel"));
        CHECK(m == MidiMessages{});
        CHECK(loop.beatsPerBar == 3);
        CHECK(loop.stepsPerBeat == 4);
        CHECK(loop.bpm == 100.0);
        CHECK(loop.tempo == std::vector<TempoPoint>{{8.0, 100.0}, {8.0, 80.0}});  // a jump
        CHECK(loop.tags.title == QStringLiteral("Titel"));
        REQUIRE(loop.channels.size() == 1);
        REQUIRE(loop.pattern.size() == 1);
        CHECK(loop.channels[0].name == QStringLiteral("Piano"));
        CHECK(loop.pattern[0].instrument == QStringLiteral("grand_piano"));
        CHECK(loop.pattern[0].bars == 1);
        const std::vector<Note>& notes = loop.pattern[0].notes;
        REQUIRE(notes.size() == 3);
        CHECK(notes[0].step == 0);
        CHECK(notes[0].length == 4);
        CHECK(notes[0].startOffset == 0.0);
        CHECK(notes[0].endOffset == 0.0);
        CHECK(notes[0].loudness == doctest::Approx(1.0));
        CHECK(notes[1].step == 4);
        CHECK(notes[1].startOffset == doctest::Approx(20.0 / 120.0));
        CHECK(noteDuration(notes[1]) == doctest::Approx(230.0 / 120.0));
        CHECK(20.0 * std::log10(notes[1].loudness) == doctest::Approx(40.0 * std::log10(64.0 / 127.0)));  // −11,9 dB
        CHECK(noteDuration(notes[2]) == doctest::Approx(0.05));  // length 0 stays audible
        CHECK(notes[2].loudness > 0.0);
    }

    TEST_CASE("Loop MIDI 35c: snap to the nearest step; the same twice becomes one")
    {
        const MidiFile d = file({{0, 100, 60, 80}, {50, 200, 60, 100}, {70, 490, 62, 90}});
        MidiOptions o = all(d);
        o.snap = true;
        const auto [loop, m] = asLoop(d, o);
        REQUIRE(loop.pattern.size() == 1);
        const std::vector<Note>& notes = loop.pattern[0].notes;
        REQUIRE(notes.size() == 2);
        CHECK(m.doubled == 1);
        CHECK(notes[0].loudness == doctest::Approx(std::pow(100.0 / 127.0, 2)));  // the louder one stays
        CHECK(notes[0].length == 2);
        CHECK(notes[1].step == 1);
        CHECK(notes[1].length == 3);
        for (const Note& n : notes) CHECK((n.startOffset == 0.0 && n.endOffset == 0.0));
    }

    TEST_CASE("Loop MIDI 35c: time signatures — eighths; too large ones; changes; very fast tempo")
    {
        MidiFile d = file({{0, 720, 60, 80}, {1440, 2880, 62, 80}});
        d.timeSignatures = {{0, 6, 8}, {1440, 6, 8}, {1500, 3, 4}, {9999, 2, 4}};
        d.tempo = {{0, 90.0}};
        {
            const auto [loop, m] = asLoop(d, all(d));
            CHECK(loop.beatsPerBar == 6);
            CHECK(loop.bpm == 180.0);  // the beat is the eighth
            CHECK(m.timeSignatureChanges == 1);  // the same one again and one past the end do not count
            CHECK(loop.timeline().msAt(played(loop, loop.channels[0])[1].start) == doctest::Approx(msOf(d, 1440)));
        }
        d.timeSignatures = {{0, 18, 16}};
        {
            const auto [loop, m] = asLoop(d, all(d));
            CHECK(loop.beatsPerBar == 9);
            CHECK_FALSE(m.timeSignatureReplaced);
            CHECK(loop.timeline().msAt(played(loop, loop.channels[0])[1].start) == doctest::Approx(msOf(d, 1440)));
        }
        d.timeSignatures = {{0, 19, 16}};
        CHECK(asLoop(d, all(d)).messages.timeSignatureReplaced);
        CHECK(asLoop(d, all(d)).loop.beatsPerBar == 4);
        d.timeSignatures = {{0, 12, 8}};
        d.tempo = {{0, 260.0}};  // 520 eighths per minute: count in quarters
        {
            const auto [loop, m] = asLoop(d, all(d));
            CHECK(loop.beatsPerBar == 6);
            CHECK(loop.bpm == 260.0);
            CHECK_FALSE(m.tempoClamped);
        }
        d.timeSignatures = {{0, 3, 4}};
        d.tempo = {{0, 500.0}};
        CHECK(asLoop(d, all(d)).messages.tempoClamped);
    }

    TEST_CASE("Loop MIDI 35c: pedals; Expression with Volume; Pitch Bend with its range")
    {
        MidiFile d = file({{0, 1920, 60, 80}});
        MidiChannel k;
        k.controllers = {{0, 7, 100},   {0, 101, 0},   {0, 100, 0},  {0, 6, 12},   {0, 10, 127},  {120, 64, 127},
                    {480, 64, 0},  {600, 11, 64}, {960, 7, 50}, {960, 67, 100}, {1000, 67, 100}, {1200, 1, 30}};
        k.bend = {{960, 0, 0}, {1000, 0, 2048}, {1040, 0, 4096}, {1800, 0, 0}};
        d.channels = {k};
        const auto [loop, m] = asLoop(d, all(d));
        const Pattern& pattern = loop.pattern.at(0);
        const TimeLanes& z = pattern.timeLanes;
        const auto value = [&](ControlLane lane, double tick) { return curveAt(z.from(lane), tick / 120.0, laneDefault(lane)); };
        CHECK(value(ControlLane::Sustain, 119) == 0.0);
        CHECK(value(ControlLane::Sustain, 121) == 1.0);
        CHECK(value(ControlLane::Sustain, 479) == 1.0);
        CHECK(value(ControlLane::Sustain, 481) == 0.0);
        CHECK(z.from(ControlLane::Sostenuto).empty());
        CHECK(value(ControlLane::Expression, 599) == 1.0);
        CHECK(value(ControlLane::Expression, 601) == doctest::Approx(64.0 / 127.0));
        CHECK(value(ControlLane::Expression, 961) == doctest::Approx(0.5 * 64.0 / 127.0));  // Volume 50 of 100
        CHECK(value(ControlLane::Pitch, 980) == doctest::Approx(1.5));                       // dense: a line
        CHECK(value(ControlLane::Pitch, 1040) == doctest::Approx(6.0));                      // half the way of 12 semitones
        CHECK(value(ControlLane::Pitch, 1799) == doctest::Approx(6.0));                      // holds, then it jumps
        CHECK(value(ControlLane::Pitch, 1801) == 0.0);
        CHECK(pattern.pan == 1.0);
        // the file carries everything: saved and loaded the same
        Loop again;
        REQUIRE(fromJson(asJson(loop), again));
        CHECK(again == loop);
        CHECK(m.modulation == 1);
        // Stage 35f (ME4 a): the grand piano knows Una corda — the lane `unaCorda`, pressed from tick 960, not reported
        CHECK(m.softPedal == 0);
        REQUIRE(z.switchControl.size() == 1);
        CHECK(z.switchControl[0].kind == QStringLiteral("unaCorda"));
        CHECK(levelAt(z.switchControl[0].points, 7.9) == 0.0);
        CHECK(levelAt(z.switchControl[0].points, 8.0) == 1.0);
        CHECK(levelAt(z.switchControl[0].points, 15.0) == 1.0);
        // an instrument without Una corda: reported, no lane
        MidiOptions flute = all(d);
        flute.voices[0].instrument = QStringLiteral("synth_flute");
        const auto [without, mWithout] = asLoop(d, flute);
        CHECK(mWithout.softPedal == 1);
        CHECK(without.pattern.at(0).timeLanes.switchControl.empty());
    }

    TEST_CASE("Loop MIDI 35c: a pedal with intermediate values stays a half one and the volume is on the fader")
    {
        MidiFile d = file({{0, 1920, 60, 80}});
        d.voices.push_back({1, 0, 1, "Bass", {{0, 1920, 40, 80}}});
        MidiChannel a;
        a.controllers = {{0, 7, 120}, {240, 64, 60}, {480, 64, 127}, {960, 64, 0}};
        MidiChannel b;
        b.channel = 1;
        b.controllers = {{0, 7, 60}};
        b.programme = {{0, 0, 33}};
        d.channels = {a, b};
        const auto [loop, m] = asLoop(d, all(d));
        REQUIRE(loop.channels.size() == 2);
        CHECK(curveAt(loop.pattern[0].timeLanes.from(ControlLane::Sustain), 3.0, 0.0) == doctest::Approx(60.0 / 127.0));
        CHECK(loop.channels[0].gainDb == 0.0);
        CHECK(loop.channels[1].gainDb == doctest::Approx(40.0 * std::log10(0.5)));
        CHECK(loop.pattern[1].instrument == QStringLiteral("finger_bass"));
        CHECK(loop.pattern[1].timeLanes.empty());
    }

    TEST_CASE("Loop MIDI 35c: tones outside and deselected voices are missing; a change of the instrument is reported")
    {
        MidiFile d = file({{0, 480, 20, 80}, {0, 480, 21, 80}, {0, 480, 108, 80}, {0, 480, 109, 80}});
        d.voices.push_back({1, 0, 1, "Piano", {{0, 480, 60, 80}}});
        MidiChannel k;
        k.programme = {{0, 0, 40}, {240, 0, 41}};
        d.channels = {k};
        CHECK(voiceNames(d) == QStringList{QStringLiteral("Piano (ch 1)"), QStringLiteral("Piano (ch 2)")});
        MidiOptions o = all(d);
        o.voices[1].on = false;
        const auto [loop, m] = asLoop(d, o);
        REQUIRE(loop.channels.size() == 1);
        CHECK(loop.pattern[0].notes.size() == 2);
        CHECK(loop.pattern[0].instrument == QStringLiteral("violin"));
        CHECK(m.outside == 2);
        CHECK(m.programChanges == 1);
        o.voices[0].on = false;
        CHECK(asLoop(d, o).loop.channels.empty());
    }

    TEST_CASE("Loop MIDI 35c: drums — roles; fallback; rounded and merged strikes")
    {
        MidiFile d;
        d.format = 1;
        // Kick, hat, hat 30 ticks off, snare twice on one step, crash (classic has none)
        d.voices.push_back({0, 0, kDrumChannel, "", {{0, 10, 36, 127}, {0, 10, 42, 64}, {0, 10, 49, 100}, {270, 280, 42, 64},
                                                          {480, 490, 38, 60}, {500, 510, 38, 120}, {1919, 1925, 36, 127}}});
        d.end = 1925;
        MidiOptions o = all(d);
        o.voices[0].kit = QStringLiteral("classic");
        const auto [loop, m] = asLoop(d, o);
        REQUIRE(loop.channels.size() == 1);
        CHECK(loop.channels[0].name == QStringLiteral("Drums"));
        const Pattern& pattern = loop.pattern.at(0);
        CHECK(pattern.kind == PatternKind::Drumkit);
        CHECK(pattern.kit == QStringLiteral("classic"));
        CHECK(pattern.bars == 2);  // the last beat rounds to the start of the second bar
        REQUIRE(pattern.lanes.size() == 4);
        CHECK(pattern.lanes[0].role == QStringLiteral("kick"));
        CHECK(pattern.lanes[3].name == QStringLiteral("Crash"));
        CHECK(pattern.lanes[3].role == QStringLiteral("crash"));
        DrumKit classic;
        REQUIRE(fetchKit(QStringLiteral("classic"), classic));
        CHECK(pattern.lanes[3].isPlaying() == trackFromKitSound(*classic.findFor({QStringLiteral("open hat"), 1})).isPlaying());
        CHECK(m.rolesReplaced == QStringList{QStringLiteral("Crash → open hat")});
        CHECK(pattern.rows[0][16] == doctest::Approx(1.0));
        CHECK(pattern.rows[1][4] == doctest::Approx(std::pow(120.0 / 127.0, 2)));  // the louder one stays
        CHECK(pattern.rows[2][2] > 0.0);
        CHECK(m.strikesShifted == 2);  // Hat and the second snare; one tick off does not count
        CHECK(m.strikesMerged == 1);
        CHECK(m.strikesWithoutSound == 0);
        Loop again;
        REQUIRE(fromJson(asJson(loop), again));
        CHECK(again == loop);
        // a kit that does not exist: every beat is reported, no empty channel
        o.voices[0].kit = QStringLiteral("gibt_es_nicht");
        const auto without = asLoop(d, o);
        CHECK(without.messages.strikesWithoutSound == 7);
        CHECK(without.loop.channels.empty());
        // the suggestion takes a kit with crash
        DrumKit selected;
        REQUIRE(fetchKit(suggestion(d).voices[0].kit, selected));
        CHECK(selected.findFor({QStringLiteral("crash"), 1}) != nullptr);
    }

    TEST_CASE("Loop MIDI 35c: long pieces are split where nothing sounds across")
    {
        std::vector<MidiNote> notes;
        for (int bar = 0; bar < 100; ++bar)
        {
            // every note sounds into the next bar, only the ones in the 50th and the last do not
            const std::int64_t a = bar * 1920;
            notes.push_back({a, a + (bar == 49 || bar == 99 ? 960 : 2000), 60, 80});
        }
        MidiFile d = file(notes);
        MidiChannel k;
        k.controllers = {{0, 11, 127}, {90000, 11, 60}};  // in bar 47
        d.channels = {k};
        const auto [loop, m] = asLoop(d, all(d));
        CHECK(m.shortened == 0);
        REQUIRE(loop.channels.size() == 1);
        REQUIRE(loop.channels[0].clips.size() == 2);
        CHECK(loop.channels[0].clips[1].startBar == 50);
        CHECK(loop.channels[0].clips[1].pattern == QStringLiteral("Piano 2"));
        CHECK(played(loop, loop.channels[0]).size() == 100);
        CHECK(played(loop, loop.channels[0])[70].start == doctest::Approx(70.0 * 16));
        // the expression continues to apply in the second pattern from the start
        CHECK(curveAt(loop.pattern[1].timeLanes.from(ControlLane::Expression), 0.0, 1.0) == doctest::Approx(60.0 / 127.0));
        // if something sounds above it everywhere, it is shortened and reported
        for (MidiNote& n : notes) n.end = n.start + 2000;
        notes.back().end = notes.back().start + 100;
        const auto [hard, message] = asLoop(file(notes), all(file(notes)));
        CHECK(message.shortened == 1);
        CHECK(hard.channels[0].clips[1].startBar == 64);
    }

    TEST_CASE("Loop MIDI 35c: preselection — grid and the table of the 128 programs")
    {
        CHECK(suggestion(file({{0, 10, 60, 80}, {480, 490, 60, 80}})).stepsPerBeat == 4);
        CHECK(suggestion(file({{0, 10, 60, 80}, {160, 170, 60, 80}, {320, 330, 60, 80}})).stepsPerBeat == 3);
        CHECK(suggestion(file({{0, 10, 60, 80}, {60, 70, 60, 80}, {160, 170, 60, 80}})).stepsPerBeat == 4);
        CHECK(suggestion(file({{0, 10, 60, 80}, {120, 130, 60, 80}, {160, 170, 60, 80}})).stepsPerBeat == 12);
        CHECK(gridShare(file({{0, 10, 60, 80}, {121, 170, 60, 80}, {150, 170, 60, 80}, {240, 250, 60, 80}}), 4) == 0.75);
        QStringList missing;
        for (int program = 0; program < 128; ++program)
        {
            if (findInstrument(instrumentForProgram(program)) == nullptr) missing << instrumentForProgram(program);
            CHECK_FALSE(programName(program).isEmpty());
        }
        INFO(missing.join(QStringLiteral(", ")).toStdString());
        CHECK(missing.isEmpty());
        CHECK(instrumentForProgram(-1) == QStringLiteral("grand_piano"));
        // 38-9 (FL41 a): the computed pipes play what lies on their keys, a voice beyond them gets the sound from before
        const auto instrumentOf = [](int program, int lowest, int highest) {
            MidiFile f = file({{0, 480, lowest, 80}, {480, 480, highest, 80}});
            MidiChannel channel;
            channel.programme = {{0, 0, program}};
            f.channels = {channel};
            return suggestion(f).voices.at(0).instrument;
        };
        CHECK(instrumentOf(73, 60, 96) == QStringLiteral("flute"));
        CHECK(instrumentOf(73, 59, 96) == QStringLiteral("synth_flute"));
        CHECK(instrumentOf(77, 62, 86) == QStringLiteral("shakuhachi"));
        CHECK(instrumentOf(77, 62, 87) == QStringLiteral("sampled_shakuhachi"));
        CHECK(instrumentOf(19, 36, 96) == QStringLiteral("pipe_organ"));
        CHECK(instrumentOf(19, 31, 72) == QStringLiteral("organ"));
        CHECK(instrumentOf(16, 48, 72) == QStringLiteral("organ"));  // Drawbar Organ
        CHECK(instrumentOf(74, 72, 84) == QStringLiteral("synth_flute"));  // Recorder (FL42 a)
        CHECK(instrumentOf(71, 40, 72) == QStringLiteral("synth_sax"));  // Clarinet below its range, as since 37-9
        CHECK(programName(0) == QStringLiteral("Acoustic Grand Piano"));
        CHECK(programName(127) == QStringLiteral("Gunshot"));
        CHECK(drumName(35) == QStringLiteral("Kick 2"));
        CHECK(drumName(56) == QStringLiteral("Cowbell"));
        CHECK(drumName(81) == QStringLiteral("Open triangle"));
        CHECK(drumName(24) == QStringLiteral("Drum 24"));
    }

    TEST_CASE("Loop MIDI 35c: tracks into an open loop (MI1 a)")
    {
        MidiFile d = file({{0, 480, 60, 80}, {1920, 2400, 64, 80}});
        d.tempo = {{0, 90.0}, {960, 70.0}};
        d.timeSignatures = {{0, 6, 8}};
        Loop target;
        target.bpm = 130.0;
        target.swing = 0.4;
        target.beatsPerBar = 4;
        target.stepsPerBeat = 3;
        Pattern own;
        own.name = QStringLiteral("Piano");
        own.kind = PatternKind::Instrument;
        target.pattern = {own};
        target.channels.resize(1);
        target.channels[0].clips = {LoopClip(QStringLiteral("Piano"), 0, 1)};
        target.sanitize();
        const Loop previous = target;

        MidiOptions o = all(d, target.stepsPerBeat);
        CHECK(insertTracks(target, asLoop(d, o).loop, 4) == 0);  // the grid of the file does not fit
        CHECK(target == previous);
        o.beatsPerBar = target.beatsPerBar;
        const Loop part = asLoop(d, o).loop;
        CHECK(insertTracks(target, part, 4) == 1);
        CHECK(target.bpm == 130.0);
        CHECK(target.tempo.empty());
        REQUIRE(target.channels.size() == 2);
        CHECK(target.channels[1].clips[0].startBar == 4);
        CHECK(target.channels[1].clips[0].pattern == QStringLiteral("Piano_2"));
        const std::vector<Played> tones = played(target, target.channels[1]);
        REQUIRE(tones.size() == 2);
        CHECK(tones[1].start == doctest::Approx(4 * 12 + 4 * 3));  // four quarters later: a quarter is a beat
        CHECK(swingOf(target, *target.findPattern(QStringLiteral("Piano_2"))) == doctest::Approx(0.0));
    }

    TEST_CASE("Loop MIDI 35c Measurement case: real files; the time of every note")
    {
        const char* folder = std::getenv("LUMIVIZ_MIDI_FOLDER");
        if (folder == nullptr)
        {
            MESSAGE("LUMIVIZ_MIDI_FOLDER not set - nothing converted");
            return;
        }
        const char* store = std::getenv("LUMIVIZ_MIDI_LOOPS");
        for (const auto& entry : std::filesystem::recursive_directory_iterator(folder))
        {
            if (entry.path().extension() != ".mid") continue;
            std::ifstream in(entry.path(), std::ios::binary);
            const std::string content{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
            const auto d = readMidi(content);
            const std::string name = entry.path().stem().string();
            INFO(name);
            REQUIRE(d);
            const MidiOptions o = suggestion(*d);
            const auto [loop, m] = asLoop(*d, o, QString::fromStdString(name));
            const TempoMap axis = loop.timeline();
            double largest = 0.0;
            std::size_t number = 0;
            std::size_t voice = 0;
            for (const Channel& channel : loop.channels)
            {
                // per start (to the hundredth of a tick) and pitch the note of the file can be found
                const QStringList names = voiceNames(*d);
                voice = static_cast<std::size_t>(names.indexOf(channel.name));
                REQUIRE(voice < d->voices.size());
                std::multimap<int, double> starts;
                for (const MidiNote& n : d->voices[voice].notes) starts.emplace(n.height, msOf(*d, static_cast<double>(n.start)));
                std::map<int, std::vector<double>> per;
                for (const auto& [height, ms] : starts) per[height].push_back(ms);
                for (auto& [height, list] : per) std::sort(list.begin(), list.end());
                for (const Played& g : played(loop, channel))
                {
                    const double ms = axis.msAt(g.start);
                    const std::vector<double>& list = per[g.height];
                    const auto it = std::lower_bound(list.begin(), list.end(), ms);
                    double from = 1e9;
                    if (it != list.end()) from = std::min(from, std::abs(*it - ms));
                    if (it != list.begin()) from = std::min(from, std::abs(*std::prev(it) - ms));
                    largest = std::max(largest, from);
                    ++number;
                }
            }
            CHECK(largest < 0.001);  // Milliseconds
            // the drums become a drum pattern without notes: their beats do not count here (S301, first band file)
            std::size_t tones = 0;
            for (const MidiVoice& s : d->voices)
                if (s.channel != kDrumChannel) tones += s.notes.size();
            CHECK(number + static_cast<std::size_t>(m.outside + m.doubled) == tones);
            MESSAGE(name << ": " << loop.pattern.size() << " patterns, " << loop.passBars() << " bars of " << loop.beatsPerBar
                         << ", grid " << loop.stepsPerBeat << " (" << std::lround(100.0 * gridShare(*d, loop.stepsPerBeat))
                         << " %), Tempo " << loop.bpm << " with " << loop.tempo.size() / 2 << " changes, outside " << m.outside
                         << ", double " << m.doubled << ", shortened " << m.shortened << ", Soft " << m.softPedal << ", time error "
                         << largest << " ms");
            if (store != nullptr)
                CHECK(saveLoop(loop, QDir(QString::fromLocal8Bit(store)).filePath(QString::fromStdString(name) + QStringLiteral(".lvloop"))));
        }
    }
}
