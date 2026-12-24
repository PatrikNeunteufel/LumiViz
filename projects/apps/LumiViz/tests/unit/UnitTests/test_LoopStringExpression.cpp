/**
 ****************************************************************************************
 * @file   test_LoopStringExpression.cpp
 * @brief  Loop, stage 28c-2b: Expression on an instrument with strings
 *         (docs/audio/Spielweisen_Konzept.md §3, decisions by Patrik S140/S141: SF6 a,
 *         SF7 a, SK4 a, SK8 a, SK9 a, SK12 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without audio, without engine, without files from the repo; measured on computed tones.
 *
 * - The name: `:x…` (lane of the pattern) and `:y…` (curve on the clip), thousandths 0 … 1000,
 *   can be split again; without Expression the same name as before.
 * - The string: with a pickup e = 0.5 → −12 dB; without a pickup and *Extended KS* bit
 *   for bit as without (SF6 a). With Drive the level sits before it (SK12 a): the tone becomes
 *   softer by less than e².
 * - Every other layer always takes Expression (SF7 a), in the release tail too.
 * - The planning: the tones carry lane and curve from their onset to the end of the clip
 *   or to their own; two clips with different curves have different tones; for strings the
 *   compute core puts no second level on top.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/StringSets.hpp"
#include "loop/StringPlan.hpp"

#include "StringMeasurement.hpp"  // kStringRate

#include <QSet>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>
#include <vector>

using namespace lumi::loop;
using namespace stringtest;

namespace
{

constexpr int kRate = kStringRate;

StringSet guitar()
{
    StringSet set;
    set.openNote = tuningTemplates()[0].openNote;  // E2 A2 D3 G3 B3 E4
    set.scaleLengthMm = 648.0;
    return set;
}

/// A guitar with a *Waveguide* string, with a single coil at the bridge or acoustic.
Instrument waveform(bool pickup, double drive = 0.0)
{
    Instrument instrument;
    instrument.strings = guitar();
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::String;
    s.stringModel = StringModel::Waveguide;
    s.attackMs = 1.0;
    s.ringSeconds = 2.0;
    s.stringVariation = 0.0;
    if (pickup)
    {
        s.pickupBridge = Pickup{PickupKind::SingleCoil, 40.0};
        s.pickupSelection = PickupSelection::Bridge;
    }
    if (drive > 0.0) s.fetchDrive().value = drive;
    return instrument;
}

/// A guitar with an *Extended KS* string.
Instrument ks()
{
    Instrument instrument = waveform(false);
    instrument.layers[0].stringModel = StringModel::ExtendedKs;
    return instrument;
}

/// An instrument with strings and a sine layer that rings on for a long time after the release.
Instrument sine()
{
    Instrument instrument;
    instrument.strings = guitar();
    Layer& s = instrument.layers[0];
    s.attackMs = 1.0;
    s.decayMs = 0.0;
    s.hold = 1.0;
    s.releaseMs = 1500.0;
    return instrument;
}

ToneSpec tone(int height, int stringIndex, int durationMs = 1500)
{
    ToneSpec t;
    t.instrument = QStringLiteral("probe");
    t.height = height;
    t.durationMs = durationMs;
    t.stringIndex = stringIndex;
    return t;
}

/// The RMS value of the left side from `fromS`, `longS` long.
double effective(const Sound& sound, double fromS, double longS)
{
    const auto from = static_cast<std::int64_t>(fromS * kRate);
    const auto to = std::min(sound.frames(), from + static_cast<std::int64_t>(longS * kRate));
    double sum = 0.0;
    std::int64_t n = 0;
    for (std::int64_t f = from; f < to; ++f, ++n)
    {
        const double w = sound.data[static_cast<std::size_t>(2 * f)];
        sum += w * w;
    }
    return n > 0 ? std::sqrt(sum / static_cast<double>(n)) : 0.0;
}

Pattern guitarPattern(std::vector<Note> notes)
{
    Pattern m;
    m.name = QStringLiteral("G");
    m.kind = PatternKind::Instrument;
    m.bars = 1;
    m.instrument = QStringLiteral("probe");
    m.notes = std::move(notes);
    return m;
}

}  // namespace

TEST_SUITE("LoopStringExpression")
{
    TEST_CASE("Loop string Expression 28c-2b: the name with :x and :y")
    {
        ToneSpec a = tone(64, 5, 500);
        const QString without = toneSound(a);
        a.patternExpression = {{0, 1000}, {500, 250}};
        a.clipExpression = {{0, 800}, {2000, 0}};
        a.endMs = 1200;
        const QString name = toneSound(a);
        CHECK(name == QStringLiteral("inst:probe:64:500:s5:x0=1000,500=250:y0=800,2000=0:e1200"));
        ToneSpec loaded;
        REQUIRE(parseTone(name, loaded));
        CHECK(loaded == a);
        // outside 0 … 1000 it is not a tone
        CHECK_FALSE(parseTone(QStringLiteral("inst:probe:64:500:x0=1001"), loaded));
        // without Expression the same name as up to stage 28c-2a
        CHECK(without == QStringLiteral("inst:probe:64:500:s5"));
    }

    TEST_CASE("Loop string Expression 28c-2b: on the string only with a pickup — measured")
    {
        ToneSpec half = tone(64, 5);
        half.patternExpression = {{0, 500}};
        // with a pickup: the level e² = 0.25, value for value (without Drive the chain is linear)
        const Sound full = renderTone(waveform(true), tone(64, 5), kRate);
        const Sound soft = renderTone(waveform(true), half, kRate);
        REQUIRE(full.frames() == soft.frames());
        const double ratio = effective(soft, 0.0, 1.0) / effective(full, 0.0, 1.0);
        MESSAGE("pickup, e = 0.5: " << db(ratio) << " dB");
        CHECK(ratio == doctest::Approx(0.25).epsilon(1e-4));
        // acoustic and Extended KS: the string ignores Expression, bit for bit
        CHECK(renderTone(waveform(false), half, kRate).data == renderTone(waveform(false), tone(64, 5), kRate).data);
        CHECK(renderTone(ks(), half, kRate).data == renderTone(ks(), tone(64, 5), kRate).data);
    }

    TEST_CASE("Loop string Expression 28c-2b: with Drive the level sits before the drive (SK12 a)")
    {
        ToneSpec half = tone(64, 5);
        half.patternExpression = {{0, 500}};
        const Sound full = renderTone(waveform(true, 0.75), tone(64, 5), kRate);
        const Sound soft = renderTone(waveform(true, 0.75), half, kRate);
        const double ratio = effective(soft, 0.0, 1.0) / effective(full, 0.0, 1.0);
        MESSAGE("pickup with Drive 0.75, e = 0.5: " << db(ratio) << " dB");
        // Drive compresses the loud tone more than the soft one: softer by less than −12 dB
        CHECK(ratio > 0.255);
        CHECK(ratio < 1.0);
    }

    TEST_CASE("Loop string Expression 28c-2b: every other layer always; also in the release tail")
    {
        // a sine layer next to the acoustic string: only the layer becomes softer
        Instrument both = waveform(false);
        Layer s = sine().layers[0];
        s.onsetMs = 0.0;
        both.layers.push_back(s);
        Instrument stringOnly = waveform(false);
        Instrument sineOnly = sine();
        ToneSpec half = tone(64, 5);
        half.patternExpression = {{0, 500}};
        const Sound with = renderTone(both, half, kRate);
        const Sound stringIndex = renderTone(stringOnly, tone(64, 5), kRate);
        const Sound clear = renderTone(sineOnly, tone(64, 5), kRate);
        double deviation = 0.0;
        const auto frames = std::min({with.frames(), stringIndex.frames(), clear.frames()});
        for (std::int64_t f = 0; f < frames; ++f)
        {
            const auto i = static_cast<std::size_t>(2 * f);
            deviation = std::max(deviation, std::abs(with.data[i] - stringIndex.data[i] - 0.25 * clear.data[i]));
        }
        MESSAGE("string + 0.25 · sine, largest deviation: " << deviation);
        CHECK(deviation < 1e-5);

        // in the release tail: the curve on the clip falls from 1 to 0 over two seconds, the note is
        // over after 0.3 s — at 1.0 s e = 0.5 and the release tail is a quarter as loud
        ToneSpec brief = tone(69, 4, 300);
        ToneSpec falling = brief;
        falling.clipExpression = {{0, 1000}, {2000, 0}};
        const Sound withoutCurve = renderTone(sineOnly, brief, kRate);
        const Sound withCurve = renderTone(sineOnly, falling, kRate);
        const double inReleaseTail = effective(withCurve, 0.99, 0.02) / effective(withoutCurve, 0.99, 0.02);
        MESSAGE("release tail at 1.0 s: " << inReleaseTail);
        CHECK(inReleaseTail == doctest::Approx(0.25).epsilon(0.02));
    }

    TEST_CASE("Loop string Expression 28c-2b: the planning — lane and curve above every tone")
    {
        Loop loop;
        // E2 only on the lowest string, E4 on another one: neither damps the other in the clip
        Pattern m = guitarPattern({Note{0, 8, 40}, Note{8, 8, 64}});
        m.timeLanes.from(ControlLane::Expression) = {{0.0, 1.0}, {8.0, 0.5}};
        loop.pattern = {m};
        LoopClip withCurve(QStringLiteral("G"), 0, 1);
        withCurve.expression = {{0.0, 1.0}, {1.0, 0.0}};
        loop.channels = {Channel{QStringLiteral("K"), true, {withCurve, LoopClip(QStringLiteral("G"), 1, 1)}}};
        loop.sanitize();
        REQUIRE(loop.bpm == 120.0);
        REQUIRE(loop.stepsPerBeat == 4);
        const InstrumentLookup strings = [](const QString&) { return guitar(); };
        const std::vector<ClipTones> tones = tonesInChannel(loop, 0, strings);
        REQUIRE(tones.size() == 2);
        REQUIRE(tones[0].size() == 1);
        const PlannedTone& first = tones[0][0][0];
        REQUIRE(first.stringIndex != tones[0][0][1].stringIndex);
        REQUIRE(first.offsetMs == 0.0);
        REQUIRE(first.endMs >= 2000);  // the string is not struck again in the clip
        REQUIRE(tones[0][0][1].endMs >= 1000);
        // one step = 125 ms, the clip is 2000 ms long
        CHECK(first.patternExpression == std::vector<LevelPoint>{{0, 1000}, {1000, 500}, {2000, 500}});
        CHECK(first.clipExpression == std::vector<LevelPoint>{{0, 1000}, {2000, 0}});
        const PlannedTone& second = tones[0][0][1];
        CHECK(second.patternExpression == std::vector<LevelPoint>{{0, 500}, {1000, 500}});
        CHECK(second.clipExpression == std::vector<LevelPoint>{{0, 500}, {1000, 0}});
        // the second clip has no curve: only the lane, and different tones
        const PlannedTone& withoutCurve = tones[1][0][0];
        CHECK(withoutCurve.clipExpression.empty());
        CHECK(withoutCurve.patternExpression == first.patternExpression);
        CHECK(toneSound(withoutCurve) != toneSound(first));
        const QStringList names = loop.soundNames(strings);
        CHECK(names.contains(toneSound(first)));
        CHECK(names.contains(toneSound(withoutCurve)));
        // for strings the compute core puts no second level on top
        const Procedure procedure = plane(loop, kRate, strings);
        CHECK(procedure.expressions.empty());
        for (const Voice& voice : procedure.voices)
            for (const Strike& strike : voice.strikes) CHECK(strike.expression < 0);

        // without lane and curve: no contour, the same name as before
        Loop without = loop;
        without.pattern.front().timeLanes = TimeLanes{};
        without.channels.front().clips.front().expression.clear();
        const std::vector<ClipTones> simple = tonesInChannel(without, 0, strings);
        CHECK(simple[0][0][0].patternExpression.empty());
        CHECK(simple[0][0][0].clipExpression.empty());
        CHECK_FALSE(toneSound(simple[0][0][0]).contains(QStringLiteral(":x")));
        // a lane that is 1 everywhere does not change the name
        Loop one = without;
        one.pattern.front().timeLanes.from(ControlLane::Expression) = {{0.0, 1.0}, {4.0, 1.0}};
        CHECK(toneSound(tonesInChannel(one, 0, strings)[0][0][0]) == toneSound(simple[0][0][0]));
    }

    TEST_CASE("Loop string Expression 28c-2b: a tone with an end carries the contour only up to there")
    {
        // twice the same pitch: the same string, the first tone ends at the second onset
        Loop loop;
        Pattern m = guitarPattern({Note{0, 2, 64}, Note{4, 2, 64}});
        m.timeLanes.from(ControlLane::Expression) = {{0.0, 1.0}, {15.0, 0.0}};
        loop.pattern = {m};
        loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("G"), 0, 1)}}};
        loop.sanitize();
        const InstrumentLookup strings = [](const QString&) { return guitar(); };
        const std::vector<ClipTones> tones = tonesInChannel(loop, 0, strings);
        const PlannedTone& first = tones[0][0][0];
        REQUIRE(first.endMs == 500);
        REQUIRE_FALSE(first.patternExpression.empty());
        CHECK(first.patternExpression.back().ms == 500);
        // linear from 1 at step 0 to 0 at step 15: at step 4, 4/15 less
        CHECK(first.patternExpression.back().thousandths == 733);

        // Compute time: a pattern of 16 notes with a lane against one without (only reports numbers)
        std::vector<Note> sixteen;
        for (int i = 0; i < 16; ++i) sixteen.push_back(Note{i, 1, 52 + (i % 4) * 5});
        Loop dense;
        Pattern d = guitarPattern(sixteen);
        dense.pattern = {d};
        dense.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("G"), 0, 1)}}};
        dense.sanitize();
        Loop withLane = dense;
        withLane.pattern.front().timeLanes.from(ControlLane::Expression) = {{0.0, 0.2}, {15.0, 1.0}};
        Instrument instrument = waveform(true);
        const auto measureTone = [&](const Loop& l) {
            const QStringList names = l.soundNames(strings);
            QSet<QString> own(names.begin(), names.end());
            const auto start = std::chrono::steady_clock::now();
            for (const QString& name : own)
            {
                ToneSpec t;
                if (parseTone(name, t)) (void)renderTone(instrument, t, kRate);
            }
            const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            return std::pair<qsizetype, double>{own.size(), ms};
        };
        const auto [tonesWithout, msWithout] = measureTone(dense);
        const auto [tonesWith, msWith] = measureTone(withLane);
        MESSAGE("16 notes without Expression: " << tonesWithout << " tones in " << msWithout << " ms, with: " << tonesWith
                                             << " tones in " << msWith << " ms");
        CHECK(tonesWith >= tonesWithout);
    }
}
