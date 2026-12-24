/**
 ****************************************************************************************
 * @file   test_LoopPedal.cpp
 * @brief  Loop, stage 28b: sustain and sostenuto hold notes in the planning
 *         (docs/audio/Spielweisen_Konzept.md §3, decisions by Patrik S140: SK5 a, SK6 a,
 *         SF6 a, SF7 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without audio, without a window, without engine, without files from the repo: the tones are computed by
 * an instrument that the test builds itself.
 *
 * - The rule: sustain holds until the release, across the seam only with a pressed
 *   point at the start, never beyond the end of the clip; the threshold 0.5 (SK6 a); sostenuto
 *   catches only what sounds when it is pressed; the same tone takes over from the held one.
 * - The names: without pedal as up to stage 27, with pedal per occurrence; `plane` finds
 *   every sound that `soundNames` names.
 * - The sound: past the end of the note the held tone goes on sounding, the other one
 *   is silent — measured on computed tones.
 * - Half pedal on the hammer string (S306, HP7-3 a, HP7-4 a): 0 and 1 as before, in between the contour in the tone.
 * - With strings: the string does not hold (SF6 a); the layers with Own note hold as a
 *   tone of their own (SF7 a).
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Editing.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/StringPlan.hpp"

#include "GrandPianoLayer.hpp"

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

/// One bar (16 steps) of the instrument "probe" with these notes, as a clip with `times`
/// repeats; 120 BPM — one step is 125 ms.
Loop pedalLoop(std::vector<Note> notes, int times = 1)
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("P");
    m.kind = PatternKind::Instrument;
    m.bars = 1;
    m.instrument = QStringLiteral("probe");
    m.notes = std::move(notes);
    loop.pattern = {m};
    loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), 0, times)}}};
    loop.sanitize();
    return loop;
}

Pattern& pattern(Loop& loop)
{
    return loop.pattern.front();
}

/// SPT-1: a pedal thought of as steps (a value applies until the next one) — since version 19 written as a line with
/// jumps, the way an older file is converted when it is read.
std::vector<LanePoint> asStep(std::vector<LanePoint> points)
{
    stepToLine(points);
    return points;
}

double to(const Loop& loop, int round, std::size_t note)
{
    return heldUntil(loop, loop.pattern.front(), loop.channels.front().clips.front().repeats, round, note);
}

/// A sine without strings, with a short release tail.
Instrument probe()
{
    Instrument instrument;
    instrument.name = QStringLiteral("probe");
    instrument.layers[0].releaseMs = 50.0;
    return instrument;
}

/// The pass, computed: `probe()` computes the sounds from their names.
std::vector<float> computeLoop(const Loop& loop)
{
    const Procedure procedure = plane(loop, kRate);
    Sounds sounds;
    for (const QString& name : procedure.soundNames)
    {
        ToneSpec tone;
        REQUIRE(parseTone(name, tone));
        sounds.push_back(std::make_shared<const Sound>(renderTone(probe(), tone, kRate)));
    }
    std::vector<float> out(static_cast<std::size_t>(procedure.passFrames) * 2);
    compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), out.data());
    return out;
}

/// The RMS value on the left between two positions in ms.
double effective(const std::vector<float>& out, double fromMs, double toMs)
{
    const auto from = static_cast<std::size_t>(fromMs * kRate / 1000.0);
    const auto to = std::min(out.size() / 2, static_cast<std::size_t>(toMs * kRate / 1000.0));
    double sum = 0.0;
    for (std::size_t f = from; f < to; ++f) sum += static_cast<double>(out[2 * f]) * out[2 * f];
    return to > from ? std::sqrt(sum / static_cast<double>(to - from)) : 0.0;
}

}  // namespace

TEST_SUITE("LoopPedal")
{
    TEST_CASE("Loop pedal 28b: Sustain holds until the release — seam; clip end; threshold; the same tone")
    {
        // without pedal: the end of the note
        Loop loop = pedalLoop({Note{0, 4, 60}, Note{14, 2, 64}}, 2);
        CHECK_FALSE(hasPedal(pattern(loop)));
        CHECK(to(loop, 0, 0) == 4.0);

        // pressed at 2, released at 10: the note (end 4) holds until 10
        pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 1.0}, {10.0, 0.0}});
        CHECK(hasPedal(pattern(loop)));
        CHECK(to(loop, 0, 0) == 10.0);
        CHECK(to(loop, 1, 0) == 26.0);  // just the same in the second repeat

        // never released, but no point at the start: at the seam it is up (SK5 a)
        pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 1.0}});
        CHECK(to(loop, 0, 1) == 16.0);
        // a pressed point at the start: the note holds across the seam until the same tone is struck again
        pattern(loop).timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}};
        CHECK(to(loop, 0, 1) == 30.0);  // the 64 is struck again at 16 + 14
        CHECK(to(loop, 0, 0) == 16.0);  // the 60 is struck again at 16
        // at the last end of the clip it is released
        CHECK(to(loop, 1, 1) == 32.0);
        CHECK(to(loop, 1, 0) == 32.0);

        // the threshold on a synth layer (SK6 a): 0.4 does not hold, 0.5 holds
        pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 0.4}, {10.0, 0.0}});
        CHECK(to(loop, 0, 0) == 4.0);
        pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 0.5}, {10.0, 0.0}});
        CHECK(to(loop, 0, 0) == 10.0);

        // released exactly at the end of the note: not held
        pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 1.0}, {4.0, 0.0}});
        CHECK(to(loop, 0, 0) == 4.0);
    }

    TEST_CASE("Loop pedal 28b: Sostenuto catches only what sounds when it is pressed")
    {
        // A sounds when the pedal is pressed (2), D is struck at the same moment, C only afterwards
        Loop loop = pedalLoop({Note{0, 4, 60}, Note{2, 2, 72}, Note{3, 2, 67}});
        pattern(loop).timeLanes.from(ControlLane::Sostenuto) = asStep({{2.0, 1.0}, {12.0, 0.0}});
        loop.sanitize();
        // after `sanitize` sorted by step, then pitch: 60 (0), 72 (2), 67 (3)
        REQUIRE(pattern(loop).notes[1].height == 72);
        CHECK(to(loop, 0, 0) == 12.0);
        CHECK(to(loop, 0, 1) == 12.0);
        CHECK(to(loop, 0, 2) == 5.0);
        // sustain and sostenuto together: the longer hold applies
        pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{4.5, 1.0}, {14.0, 0.0}});
        CHECK(to(loop, 0, 2) == 14.0);
        CHECK(to(loop, 0, 0) == 12.0);  // ends at 4, sustain comes only at 4.5
    }

    TEST_CASE("Loop pedal 28b: names and planning — without a pedal as before; with a pedal per occurrence")
    {
        Loop without = pedalLoop({Note{0, 4, 60}}, 2);
        CHECK(without.soundNames() == QStringList{toneSound(QStringLiteral("probe"), 60, without.noteMs(without.pattern.front().notes.front()))});
        CHECK(heldMs(without, without.pattern.front(), 2, 0, 0) == 500);

        Loop with = without;
        pattern(with).timeLanes.from(ControlLane::Sustain) = asStep({{0.0, 1.0}, {8.0, 0.0}});
        with.sanitize();
        // 0 to 8 steps = 1000 ms; the same in both repeats, so one name
        CHECK(heldMs(with, with.pattern.front(), 2, 0, 0) == 1000);
        CHECK(with.soundNames() == QStringList{toneSound(QStringLiteral("probe"), 60, 1000)});

        // the planning finds every sound that the names name — one note from step 2, the pedal
        // always pressed: in the first repeat until the new onset (16 steps), in the
        // second until the end of the clip (14) — two durations
        Loop two = pedalLoop({Note{2, 4, 60}}, 2);
        pattern(two).timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}};
        two.sanitize();
        CHECK(heldMs(two, two.pattern.front(), 2, 0, 0) == 2000);
        CHECK(heldMs(two, two.pattern.front(), 2, 1, 0) == 1750);
        const Procedure procedure = plane(two, kRate);
        CHECK(procedure.soundNames.size() == 2);
        for (const Voice& voice : procedure.voices)
        {
            CHECK(voice.sound >= 0);
            CHECK(voice.sound < procedure.soundNames.size());
        }
    }

    TEST_CASE("Loop pedal 28b: measured — past the end of the note only the held tone sounds")
    {
        // a note of 4 steps (500 ms), the pedal until step 12 (1500 ms)
        Loop without = pedalLoop({Note{0, 4, 69}});
        Loop with = without;
        pattern(with).timeLanes.from(ControlLane::Sustain) = asStep({{0.0, 1.0}, {12.0, 0.0}});
        with.sanitize();
        const std::vector<float> dry = computeLoop(without);
        const std::vector<float> held = computeLoop(with);
        // equal before the end of the note (the same tone, only held longer)
        const double front = effective(dry, 100.0, 400.0);
        REQUIRE(front > 0.0);
        CHECK(effective(held, 100.0, 400.0) == doctest::Approx(front).epsilon(0.01));
        // between the end of the release tail (500 + 50 ms) and the release
        const double silent = effective(dry, 700.0, 1400.0);
        const double isPlaying = effective(held, 700.0, 1400.0);
        MESSAGE("RMS value: front " << front << ", 700 to 1400 ms without pedal " << silent << ", with " << isPlaying);
        CHECK(silent < 0.01 * front);
        CHECK(isPlaying > 0.5 * front);
        // silent after the release (1500 ms) and the release tail
        CHECK(effective(held, 1700.0, 1990.0) < 0.01 * front);
    }

    TEST_CASE("Loop pedal 28b: with strings the string does not hold; the layers with Own note do as a tone of their own")
    {
        const InstrumentLookup strings = [](const QString&) {
            StringSet set;
            set.openNote = tuningTemplates()[0].openNote;
            set.scaleLengthMm = 648.0;
            return set;
        };
        Loop loop = pedalLoop({Note{0, 4, 64}, Note{8, 2, 69}});
        pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 1.0}, {7.0, 0.0}});
        loop.sanitize();
        const std::vector<ClipTones> tones = tonesInChannel(loop, 0, strings);
        REQUIRE(tones.size() == 1);
        REQUIRE(tones[0].size() == 1);
        const PlannedTone& held = tones[0][0][0];
        CHECK(held.part == TonePart::Following);  // the string and what follows it
        CHECK(held.durationMs == loop.noteMs(pattern(loop).notes[0]));
        REQUIRE(held.extra.size() == 1);
        CHECK(held.extra[0].part == TonePart::Own);
        CHECK(held.extra[0].durationMs == 875);  // 7 steps of 125 ms
        CHECK(held.extra[0].endMs == 0);     // no string damps it
        const PlannedTone& free = tones[0][0][1];  // ends at 10, the pedal is up
        CHECK(free.part == TonePart::All);
        CHECK(free.extra.empty());

        // the names and the planning match
        const QStringList names = loop.soundNames(strings);
        CHECK(names.contains(toneSound(held.extra[0])));
        const Procedure procedure = plane(loop, kRate, strings);
        for (const Voice& voice : procedure.voices) CHECK(voice.sound >= 0);
    }

    TEST_CASE("Loop pedal SPT-1: the pedal as a line — a ramp switches where it crosses the threshold and a jump at once")
    {
        // a note until step 3; the pedal falls from 1 (step 0) to 0 (step 8): below 0.5 from step 4 (SK6 a)
        Loop ramp = pedalLoop({Note{0, 3, 60}});
        pattern(ramp).timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}, {8.0, 0.0}};
        ramp.sanitize();
        CHECK(to(ramp, 0, 0) == doctest::Approx(4.0));

        // if the ramp rises only from step 4 to 12, it crosses at 8 — the note (end 3) falls before that, no hold
        Loop late = pedalLoop({Note{0, 3, 60}});
        pattern(late).timeLanes.from(ControlLane::Sustain) = {{4.0, 0.0}, {12.0, 1.0}};
        late.sanitize();
        CHECK(to(late, 0, 0) == doctest::Approx(3.0));

        // a jump: at step 6 from 1 to 0 — held until exactly there
        Loop jump = pedalLoop({Note{0, 3, 60}});
        pattern(jump).timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}, {6.0, 1.0}, {6.0, 0.0}};
        jump.sanitize();
        CHECK(to(jump, 0, 0) == doctest::Approx(6.0));

        // before the first point the default (up, SV1 a): a first point at 2 with 1 does not hold the note until 3
        // beyond its end, but does hold one that still sounds at 2
        Loop defaultValue = pedalLoop({Note{0, 1, 60}, Note{0, 4, 62}});
        pattern(defaultValue).timeLanes.from(ControlLane::Sustain) = {{2.0, 1.0}, {10.0, 1.0}, {10.0, 0.0}};
        defaultValue.sanitize();
        CHECK(to(defaultValue, 0, 0) == doctest::Approx(1.0));
        CHECK(to(defaultValue, 0, 1) == doctest::Approx(10.0));
    }

    TEST_CASE("Loop pedal S306: on the hammer string the tone carries a half pedal as a contour; 0 and 1 stay as they were (HP7-3 a)")
    {
        Instrument grandPiano;
        grandPiano.name = QStringLiteral("probe");
        grandPiano.layers = {grandpianotest::grandPianoLayer()};
        const InstrumentInfo info = infoOf(grandPiano);
        REQUIRE(info.damper);
        CHECK(info.damper->lane == QStringLiteral("damper"));
        CHECK_FALSE(info.damper->otherLayers);
        // no lane of its own in the editor
        CHECK(info.lines.empty());
        CHECK(std::none_of(info.switches.begin(), info.switches.end(), [](const CoreSwitch& k) { return k.name == QStringLiteral("damper"); }));
        InstrumentInfo previous = info;  // as before S306: the pedal only switches
        previous.damper.reset();
        const auto names = [](const Loop& loop, const InstrumentInfo& a) { return loop.soundNames([a](const QString&) { return a; }); };

        // a lane with 0 and 1: the same names and the same stretches
        Loop loop = pedalLoop({Note{0, 4, 60}, Note{2, 3, 55}, Note{9, 3, 60}}, 2);
        for (const std::vector<LanePoint>& lane : {std::vector<LanePoint>{{2.0, 1.0}, {10.0, 0.0}, {10.5, 1.0}}, std::vector<LanePoint>{{0.0, 1.0}}})
        {
            pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep(lane);
            loop.sanitize();
            CHECK(names(loop, info) == names(loop, previous));
            const auto pressed = sustainPressed(loop, pattern(loop), 2);
            const auto steps = sustainSteps(loop, pattern(loop), 2);
            REQUIRE(steps.size() == pressed.size());
            for (std::size_t i = 0; i < steps.size(); ++i) CHECK(steps[i] == SustainStretch{pressed[i].first, pressed[i].second, 16});
        }

        // 0.5 from step 2 to 14: the note (end 4) is released at 500 ms and carries the contour
        Loop half = pedalLoop({Note{0, 4, 60}});
        pattern(half).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 0.5}, {14.0, 0.0}});
        half.sanitize();
        const ToneSpec tone = toneInClip(half, pattern(half), 1, 0, 0, info);
        CHECK(tone.durationMs == 500);
        REQUIRE(tone.switchContour.size() == 1);
        CHECK(tone.switchContour[0].name == QStringLiteral("damper"));
        CHECK(tone.switchContour[0].points == std::vector<SwitchPoint>{{500, 0.5}, {1750, 0.0}});
        CHECK(toneSound(tone).contains(QStringLiteral(":zdamper@500=0.5,1750=0")));
        ToneSpec back;
        REQUIRE(parseTone(toneSound(tone), back));
        CHECK(back.switchContour == tone.switchContour);
        CHECK(names(half, info) == QStringList{toneSound(tone)});
        const Procedure procedure = plane(half, kRate, [&](const QString&) { return info; });
        for (const Voice& voice : procedure.voices) CHECK(voice.sound >= 0);
        // the pedal comes only when the damped key is silent: as before
        Loop late = pedalLoop({Note{0, 1, 84}});
        pattern(late).timeLanes.from(ControlLane::Sustain) = asStep({{12.0, 0.5}});
        late.sanitize();
        CHECK(toneInClip(late, pattern(late), 1, 0, 0, info).switchContour.empty());
        // a key without a damper: as before
        Loop high = pedalLoop({Note{0, 4, 96}});
        pattern(high).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 0.5}, {14.0, 0.0}});
        high.sanitize();
        CHECK(names(high, info) == names(high, previous));

        // the same tone is struck again: there the damper rests fully; sostenuto holds the key
        Loop fresh = pedalLoop({Note{0, 4, 60}, Note{8, 2, 60}});
        pattern(fresh).timeLanes.from(ControlLane::Sustain) = asStep({{0.0, 0.75}});
        fresh.sanitize();
        CHECK(damperContour(fresh, pattern(fresh), 1, 0, 0, *info.damper) == std::vector<SwitchPoint>{{500, 0.75}, {1000, 0.0}});
        pattern(fresh).timeLanes.from(ControlLane::Sostenuto) = asStep({{2.0, 1.0}, {6.0, 0.0}});
        fresh.sanitize();
        CHECK(damperContour(fresh, pattern(fresh), 1, 0, 0, *info.damper) == std::vector<SwitchPoint>{{750, 0.75}, {1000, 0.0}});

        // a ramp from 1 to 0 between steps 4 and 12 gives levels where it crosses a half one (62.5 ms per level)
        Loop ramp = pedalLoop({Note{0, 4, 48}});
        pattern(ramp).timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}, {4.0, 1.0}, {12.0, 0.0}};
        ramp.sanitize();
        const std::vector<SwitchPoint> steps = damperContour(ramp, pattern(ramp), 1, 0, 0, *info.damper);
        REQUIRE(steps.size() == 17);
        CHECK(steps.front() == SwitchPoint{500, 1.0});
        for (std::size_t i = 1; i < steps.size(); ++i)
        {
            CHECK(steps[i].value == doctest::Approx(1.0 - static_cast<double>(i) / 16.0));
            CHECK(std::abs(steps[i].ms - (500.0 + 62.5 * (static_cast<double>(i) - 0.5))) <= 1.0);
        }
        CHECK(sustainSteps(ramp, pattern(ramp), 1).size() == 16);

        // next to a synth layer the pedal still holds it from the threshold up (SK6 a), the core releases the key earlier
        grandPiano.layers.push_back(probe().layers[0]);
        const InstrumentInfo both = infoOf(grandPiano);
        REQUIRE(both.damper);
        CHECK(both.damper->otherLayers);
        const ToneSpec mixed = toneInClip(half, pattern(half), 1, 0, 0, both);
        CHECK(mixed.durationMs == 1750);
        CHECK(mixed.switchContour == tone.switchContour);
    }

    TEST_CASE("Loop pedal S306: measured — a half pedal sounds longer than none and shorter than a full one")
    {
        Instrument grandPiano;
        grandPiano.name = QStringLiteral("probe");
        grandPiano.layers = {grandpianotest::grandPianoLayer()};
        const InstrumentInfo info = infoOf(grandPiano);
        const auto level = [&](double pedal) {
            Loop loop = pedalLoop({Note{0, 4, 55}});
            pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{0.0, pedal}});
            loop.sanitize();
            const Sound k = renderTone(grandPiano, toneInClip(loop, pattern(loop), 1, 0, 0, info), kRate);
            return 20.0 * std::log10((effective(k.data, 800.0, 900.0) + 1e-12) / effective(k.data, 300.0, 480.0));
        };
        const double without = level(0.0), quarter = level(0.25), half = level(0.5), threeQuarters = level(0.75), whole = level(1.0);
        MESSAGE("G3, 0.3 s after the release: without " << without << ", 0,25 " << quarter << ", 0,5 " << half << ", 0,75 " << threeQuarters << ", full " << whole << " dB");
        CHECK(without < quarter - 3.0);
        CHECK(quarter < half - 3.0);
        CHECK(half < threeQuarters - 3.0);
        CHECK(threeQuarters < whole);
    }

    TEST_CASE("Loop breath 34m-10f-2: a breath mark shortens the note before it by its duration (AZ1 a)")
    {
        // 120 BPM, one step 125 ms. Without breath marks exactly as before
        Loop without = pedalLoop({Note{0, 4, 60}, Note{4, 4, 62}, Note{8, 8, 64}}, 2);
        const Pattern& m0 = without.pattern.front();
        for (std::size_t i = 0; i < 3; ++i) CHECK(heldMs(without, m0, 2, 0, i) == without.noteMs(m0.notes[i]));
        CHECK_FALSE(playsPerOccurrence(m0));

        // a mark at step 4 (0.3 s): the note 0 … 4 ends 300 ms before it, the one at 4 stays
        Loop a = without;
        pattern(a).timeLanes.breath = {{4.0, 0.3}};
        a.sanitize();
        CHECK(playsPerOccurrence(pattern(a)));
        CHECK(heldMs(a, pattern(a), 2, 0, 0) == 200);
        CHECK(heldMs(a, pattern(a), 2, 0, 1) == 500);
        CHECK(heldMs(a, pattern(a), 2, 1, 0) == 200);  // in every repeat
        CHECK(toneInClip(a, pattern(a), 2, 0, 0, false, 0).durationMs == 200);
        // the note across a mark ends before it (8 … 16, mark at 12 with 0.25 s)
        pattern(a).timeLanes.breath = {{12.0, 0.25}};
        a.sanitize();
        CHECK(heldMs(a, pattern(a), 2, 0, 2) == 250);
        CHECK(heldMs(a, pattern(a), 2, 0, 0) == 500);  // ends long before the breath: stays

        // a mark at the start of the pattern applies at the end of the previous repeat and at the end of the clip
        Loop start = pedalLoop({Note{12, 4, 60}}, 2);
        pattern(start).timeLanes.breath = {{0.0, 0.3}};
        start.sanitize();
        CHECK(heldMs(start, pattern(start), 2, 0, 0) == 200);
        CHECK(heldMs(start, pattern(start), 2, 1, 0) == 200);

        // the note sounds only partly into the breath: it ends 300 ms before the mark (375 → 200)
        Loop part = pedalLoop({Note{0, 3, 60}});
        pattern(part).timeLanes.breath = {{4.0, 0.3}};
        part.sanitize();
        CHECK(heldMs(part, pattern(part), 1, 0, 0) == 200);
        // shorter than the breath: the onset stays with kBreathNoteMinMs
        Loop brief = pedalLoop({Note{0, 1, 60}});
        pattern(brief).timeLanes.breath = {{1.0, 0.3}};
        brief.sanitize();
        CHECK(heldMs(brief, pattern(brief), 1, 0, 0) == kBreathNoteMinMs);

        // with pedal too: held, but over before the breath
        Loop pedal = pedalLoop({Note{0, 2, 60}});
        pattern(pedal).timeLanes.from(ControlLane::Sustain) = asStep({{0.0, 1.0}, {10.0, 0.0}});
        pattern(pedal).timeLanes.breath = {{8.0, 0.5}};
        pedal.sanitize();
        CHECK(heldMs(pedal, pattern(pedal), 1, 0, 0) == 500);

        // names and planning: every sound that the planning names is in the names, the duration is shortened
        Loop plan = pedalLoop({Note{0, 4, 60}, Note{4, 4, 62}}, 2);
        pattern(plan).timeLanes.breath = {{4.0, 0.3}};
        plan.sanitize();
        const Procedure procedure = plane(plan, kRate);
        const QStringList names = plan.soundNames();
        for (const QString& n : procedure.soundNames) CHECK(names.contains(n));
        for (const Voice& voice : procedure.voices)
        {
            CHECK(voice.sound >= 0);
            CHECK(voice.sound < procedure.soundNames.size());
        }
        ToneSpec shortened;
        bool found = false;
        for (const QString& n : procedure.soundNames)
            if (parseTone(n, shortened) && shortened.height == 60) found = shortened.durationMs == 200;
        CHECK(found);
    }

    TEST_CASE("Loop lungs 34m-10f-3: the air supply sinks with the flow and refills at gaps and breath marks; when empty the tone ends (LV1 a)")
    {
        // an instrument that blows 0.5 l/s times the factor of the lanes
        InstrumentInfo a;
        a.flow = FlowInfo{std::make_shared<const lumi::core_models::FlowLaw>([](int, double, double f, double) { return 0.5 * f; }), {}};
        const std::vector<Note> four = {Note{0, 4, 60}, Note{4, 4, 62}, Note{8, 4, 64}, Note{12, 4, 65}};  // je 500 ms, 0,25 l

        // off: nothing; on without flow: nothing — bit for bit as before
        Loop out = pedalLoop(four, 2);
        CHECK(lungsInClip(out, pattern(out), out.channels[0].clips[0], a).empty());
        CHECK_FALSE(playsPerOccurrence(pattern(out), a));
        Loop on = out;
        pattern(on).lungs = Lungs{true, 0.9};
        on.sanitize();
        CHECK(lungsInClip(on, pattern(on), on.channels[0].clips[0], InstrumentInfo{}).empty());
        CHECK(playsPerOccurrence(pattern(on), a));

        // 0.9 l: the fourth note still gets 0.15 l (300 ms); in the second repeat no breath after a 200 ms gap —
        // the first note silent, full before the second (700 ms gap), then it is enough
        const LoopClip& clip = on.channels[0].clips[0];
        CHECK(lungsInClip(on, pattern(on), clip, a) == std::vector<int>{-1, -1, -1, 300, 0, -1, -1, -1});
        const std::vector<LungsState> st = lungsStatesInClip(on, pattern(on), clip, a);
        REQUIRE(st.size() == 8);
        CHECK(st[0].previous == doctest::Approx(0.9));
        CHECK(st[0].after == doctest::Approx(0.65));
        CHECK(st[3].endMs == doctest::Approx(300.0));
        CHECK(st[3].after == doctest::Approx(0.0));
        CHECK(st[4].endMs == 0.0);
        CHECK(st[5].previous == doctest::Approx(0.9));
        // the tone: shortened, silent
        const std::vector<int> lungs = lungsInClip(on, pattern(on), clip, a);
        CHECK(toneInClip(on, pattern(on), 2, 0, 3, a, {}, 0, 0, &lungs).durationMs == 300);
        CHECK(toneInClip(on, pattern(on), 2, 1, 0, a, {}, 0, 0, &lungs).durationMs == 0);
        CHECK(toneInClip(on, pattern(on), 2, 0, 0, a, {}, 0, 0, &lungs).durationMs == 500);
        // the planning leaves out the silent tone, names and planning agree
        const InstrumentLookup from = [&](const QString&) { return a; };
        const Procedure procedure = plane(on, kRate, from);
        std::size_t beats = 0;
        for (const Voice& s : procedure.voices)
        {
            CHECK(s.sound >= 0);
            beats += s.strikes.size();
        }
        CHECK(beats == 7);
        const QStringList names = on.soundNames(from);
        for (const QString& n : procedure.soundNames) CHECK(names.contains(n));

        // a breath mark fills even without a long gap (0.6 l, mark at 8 with 0.1 s)
        Loop character = pedalLoop(four, 1);
        pattern(character).lungs = Lungs{true, 0.6};
        pattern(character).timeLanes.breath = {{8.0, 0.1}};
        character.sanitize();
        CHECK(lungsInClip(character, pattern(character), character.channels[0].clips[0], a) == std::vector<int>{-1, -1, -1, -1});
        // without the mark: the third note empty after 200 ms, a 300 ms gap before the fourth — full
        pattern(character).timeLanes.breath.clear();
        character.sanitize();
        CHECK(lungsInClip(character, pattern(character), character.channels[0].clips[0], a) == std::vector<int>{-1, -1, 200, -1});

        // the factor: Expression 0.6 blows 0.3 l/s — with 0.5 l the supply lasts until 167 ms into the fourth note
        Loop soft = pedalLoop(four, 1);
        pattern(soft).lungs = Lungs{true, 0.5};
        pattern(soft).timeLanes.from(ControlLane::Expression) = {{0.0, 0.6}};
        soft.sanitize();
        CHECK(lungsInClip(soft, pattern(soft), soft.channels[0].clips[0], a) == std::vector<int>{-1, -1, -1, 167});
    }

    TEST_CASE("Loop breath 34m-10f-4: Breathe from notes — no effect at gaps; in phrases after the longest note (AZ2 a; AZ3 a)")
    {
        InstrumentInfo a;
        a.flow = FlowInfo{std::make_shared<const lumi::core_models::FlowLaw>([](int, double, double f, double) { return 0.5 * f; }), {}};
        const auto set = [](Loop& loop, std::vector<Note> notes, int times, double airSupply) {
            loop = pedalLoop(std::move(notes), times);
            pattern(loop).lungs = Lungs{false, airSupply};  // off: the command computes with lungs nevertheless
            loop.sanitize();
        };

        // gaps of 500 ms before the second note and up to the end of the clip: two marks, no tone changes
        Loop gaps;
        set(gaps, {Note{0, 4, 60}, Note{8, 4, 62}}, 2, 4.0);
        const BreathPrefill l = breathFromNotes(gaps, QStringLiteral("P"), a);
        CHECK(l.atGaps == 2);
        CHECK(l.inPhrases == 0);
        REQUIRE(l.breath.size() == 2);
        CHECK(l.breath[0].position == 0.0);
        CHECK(l.breath[1].position == 8.0);
        Loop with = gaps;
        pattern(with).timeLanes.breath = l.breath;
        with.sanitize();
        for (int r = 0; r < 2; ++r)
            for (std::size_t i = 0; i < 2; ++i) CHECK(heldMs(with, pattern(with), 2, r, i) == heldMs(gaps, pattern(gaps), 2, r, i));

        // a phrase of 2 s (1.0 l) at 0.9 l: after the longest note in the second half — the first one, 1 s long (AZ2 a);
        // as late as possible would be before the last one (step 12)
        Loop phrase;
        set(phrase, {Note{0, 8, 60}, Note{8, 2, 62}, Note{10, 2, 64}, Note{12, 4, 65}}, 1, 0.9);
        const BreathPrefill p = breathFromNotes(phrase, QStringLiteral("P"), a);
        CHECK(p.atGaps == 0);
        CHECK(p.inPhrases == 1);
        REQUIRE(p.breath.size() == 1);
        CHECK(p.breath[0].position == 8.0);
        CHECK(p.breath[0].duration == kDefaultBreathDurationS);
        // after that the supply is enough: no tone ends empty
        Loop healed = phrase;
        pattern(healed).timeLanes.breath = p.breath;
        pattern(healed).lungs.on = true;
        healed.sanitize();
        for (const int e : lungsInClip(healed, pattern(healed), healed.channels[0].clips[0], a)) CHECK(e < 0);

        // only when half is used up: with short notes at the start the longest one after that
        Loop late;
        set(late, {Note{0, 4, 60}, Note{4, 2, 62}, Note{6, 6, 64}, Note{12, 4, 65}}, 1, 0.9);
        const BreathPrefill s = breathFromNotes(late, QStringLiteral("P"), a);
        REQUIRE(s.breath.size() == 1);
        CHECK(s.breath[0].position == 12.0);

        // a note that alone needs more than the full supply: no mark helps
        Loop longLength;
        set(longLength, {Note{0, 16, 60}}, 1, 0.9);
        const BreathPrefill o = breathFromNotes(longLength, QStringLiteral("P"), a);
        CHECK(o.withoutRemedy == 1);
        CHECK(o.inPhrases == 0);

        // an instrument that does not breathe: nothing; existing marks stay
        Loop foreign;
        set(foreign, {Note{0, 4, 60}, Note{8, 4, 62}}, 1, 4.0);
        pattern(foreign).timeLanes.breath = {{4.0, 0.2}};
        foreign.sanitize();
        const BreathPrefill f = breathFromNotes(foreign, QStringLiteral("P"), InstrumentInfo{});
        CHECK(f.atGaps + f.inPhrases == 0);
        CHECK(f.breath == pattern(foreign).timeLanes.breath);
    }

    TEST_CASE("Loop breath 34m-10f-2: file; sanitize; repeat and grid take the breath marks along")
    {
        Loop old = pedalLoop({Note{0, 4, 60}, Note{4, 4, 62}});
        // sanitizing: past the end dropped, one per position (the later one), the duration within its limits
        pattern(old).timeLanes.breath = {{4.0, 9.0}, {16.0, 0.3}, {2.0, 0.3}, {2.0, 0.01}};
        old.sanitize();
        REQUIRE(pattern(old).timeLanes.breath.size() == 2);
        CHECK(pattern(old).timeLanes.breath[0].position == 2.0);
        CHECK(pattern(old).timeLanes.breath[0].duration == kBreathDurationMinS);
        CHECK(pattern(old).timeLanes.breath[1].position == 4.0);
        CHECK(pattern(old).timeLanes.breath[1].duration == kBreathDurationMaxS);
        CHECK_FALSE(pattern(old).timeLanes.empty());

        // the file: `breaths` in `lanes`, always written, round trip equal
        pattern(old).timeLanes.breath = {{4.0, 0.3}};
        old.sanitize();
        const QJsonObject json = asJson(old);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
        Loop fresh;
        REQUIRE(fromJson(json, fresh));
        CHECK(fresh.pattern.front().timeLanes.breath == pattern(old).timeLanes.breath);
        const QJsonObject empty = asJson(pedalLoop({Note{0, 4, 60}}));
        const QJsonObject lanes = empty.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("lanes")).toObject();
        CHECK(lanes.contains(QStringLiteral("breaths")));
        CHECK(lanes.value(QStringLiteral("breaths")).toArray().isEmpty());
        // 34m-10f-3: the lungs, always written, round trip equal, within their limits
        const QJsonObject lungsEmpty = empty.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("lungs")).toObject();
        CHECK(lungsEmpty.value(QStringLiteral("on")).toBool(true) == false);
        CHECK(lungsEmpty.value(QStringLiteral("capacity")).toDouble() == kLungsDefaultL);
        Loop withLungs = old;
        pattern(withLungs).lungs = Lungs{true, 3.2};
        withLungs.sanitize();
        Loop loaded;
        REQUIRE(fromJson(asJson(withLungs), loaded));
        CHECK(loaded.pattern.front().lungs == Lungs{true, 3.2});
        pattern(withLungs).lungs.airSupplyL = 99.0;
        withLungs.sanitize();
        CHECK(pattern(withLungs).lungs.airSupplyL == kLungsMaxL);

        // lengthening with repeating: the mark repeats with the notes
        Loop longLength = old;
        REQUIRE(setPatternBars(longLength, QStringLiteral("P"), 2, true));
        REQUIRE(pattern(longLength).timeLanes.breath.size() == 2);
        CHECK(pattern(longLength).timeLanes.breath[1].position == 20.0);
        // a different grid: the mark stays at the same position in the beat (4 steps per beat → 2)
        Loop grid = old;
        REQUIRE(setGrid(grid, 4, 2));
        REQUIRE(pattern(grid).timeLanes.breath.size() == 1);
        CHECK(pattern(grid).timeLanes.breath[0].position == 2.0);
        CHECK(pattern(grid).timeLanes.breath[0].duration == 0.3);
    }
}
