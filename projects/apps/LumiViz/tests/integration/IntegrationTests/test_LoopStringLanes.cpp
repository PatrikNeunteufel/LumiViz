/**
 ****************************************************************************************
 * @file   test_LoopStringLanes.cpp
 * @brief  Loop, stage 28c-2a: vibrato and pitch on the string, the tremolo arm
 *         (docs/audio/Spielweisen_Konzept.md §3, decisions Patrik S140: SF6 a, SF7 a,
 *         SK3 a, SK10 a, SK11 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without an engine, without files from the repo; measured on computed tones
 * (`peak` from StringMeasurement.hpp).
 *
 * - The file: `tremoloDown`, `tremoloUp` always, version 15, clamped to their limits.
 * - The Tuning row: *Tremolo arm* on sets 2 down and 1 up, off sets both to 0.
 * - The string: pitch only with the arm, within its limits; vibrato always (the finger), without
 *   its own rate 5.5 Hz; without lanes the same tone bit for bit.
 * - What follows the string: with the arm within its limits, without it with its own pitch range;
 *   a layer with Own note always with its own.
 * - The planning: the tones of a string instrument carry the lanes.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/StringSets.hpp"
#include "loop/StringRow.hpp"
#include "loop/StringPlan.hpp"

#include "StringMeasurement.hpp"  // peak, cent

#include <QApplication>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace lumi::loop;
using namespace stringtest;

namespace
{

constexpr int kRate = kStringRate;

struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

StringSet guitar(double down = 0.0, double high = 0.0)
{
    StringSet set;
    set.openNote = tuningTemplates()[0].openNote;  // E2 A2 D3 G3 B3 E4
    set.scaleLengthMm = 648.0;
    set.tremoloArmDownHt = down;
    set.tremoloArmUpHt = high;
    return set;
}

/// A guitar with one *Extended KS* string, as in test_LoopArticulationSound.
Instrument stringIndex(double down = 0.0, double high = 0.0)
{
    Instrument instrument;
    instrument.strings = guitar(down, high);
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::String;
    s.stringModel = StringModel::ExtendedKs;
    s.attackMs = 1.0;
    s.releaseMs = 200.0;
    s.highDamping = 0.0;
    s.stiffness = 0.0;
    s.pluckHardness = 1.0;
    s.ringSeconds = 3.2;
    s.stringVariation = 0.0;
    return instrument;
}

/// An instrument with strings but only one sine layer, with or without Follow string.
Instrument follower(bool follows, double down = 0.0, double high = 0.0)
{
    Instrument instrument;
    instrument.strings = guitar(down, high);
    Layer& s = instrument.layers[0];
    s.attackMs = 1.0;
    s.decayMs = 0.0;
    s.hold = 1.0;
    s.followsString = follows;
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

/// The pitch between 0.2 and 0.7 s in cents against `target`.
double centAt(const Sound& sound, double target)
{
    return cent(peak(sound, target, 400.0, 0.2, 0.5), target);
}

}  // namespace

TEST_SUITE("LoopStringLanes")
{
    TEST_CASE("Loop string lanes 28c-2a: the tremolo arm in the file and in the row Tuning")
    {
        Instrument instrument = stringIndex(3.0, 1.5);
        const QJsonObject json = asJson(instrument);
        CHECK(kInstrumentFormatVersion >= 15);  // the arm exists since version 15
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // the latest one is written
        const QJsonObject strings = json.value(QStringLiteral("strings")).toObject();
        CHECK(strings.value(QStringLiteral("tremoloDown")).toDouble() == 3.0);
        CHECK(strings.value(QStringLiteral("tremoloUp")).toDouble() == 1.5);
        Instrument loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded.strings == instrument.strings);
        // without the arm both are there, as 0 (memory "Datei-Felder immer schreiben")
        CHECK(asJson(stringIndex()).value(QStringLiteral("strings")).toObject().contains(QStringLiteral("tremoloDown")));
        CHECK_FALSE(stringIndex().strings.hasTremoloArm());
        // clamped to their limits
        StringSet tooMuch = guitar(-1.0, 99.0);
        sanitizeStrings(tooMuch);
        CHECK(tooMuch.tremoloArmDownHt == 0.0);
        CHECK(tooMuch.tremoloArmUpHt == kTremoloArmMaxHt);

        // the Tuning row
        Application application;
        StringRow row;
        row.showState(guitar());
        auto* checkBox = row.findChild<QCheckBox*>(QStringLiteral("creatorTremoloArm"));
        auto* down = row.findChild<QDoubleSpinBox*>(QStringLiteral("creatorTremoloDown"));
        REQUIRE(checkBox != nullptr);
        REQUIRE(down != nullptr);
        CHECK_FALSE(checkBox->isChecked());
        StringSet reported;
        QObject::connect(&row, &StringRow::changed, [&reported](const StringSet& s) { reported = s; });
        checkBox->setChecked(true);
        CHECK(reported.tremoloArmDownHt == kTremoloArmDownDefault);
        CHECK(reported.tremoloArmUpHt == kTremoloArmUpDefault);
        down->setValue(4.5);
        CHECK(reported.tremoloArmDownHt == 4.5);
        checkBox->setChecked(false);
        CHECK_FALSE(reported.hasTremoloArm());
    }

    TEST_CASE("Loop string lanes 28c-2a: Pitch on the string only with an arm and within its limits — measured")
    {
        const double e4 = 440.0 * std::exp2((64 - 69) / 12.0);
        ToneSpec a = tone(64, 5);  // the high E string, open
        const Sound withoutLane = renderTone(stringIndex(2.0, 1.0), a, kRate);
        a.pitch = {{0, 100}};
        // without the arm: the string ignores the lane, bit for bit as without one
        const Sound withoutLever = renderTone(stringIndex(), a, kRate);
        CHECK(withoutLever.data == renderTone(stringIndex(), tone(64, 5), kRate).data);
        CHECK(std::abs(centAt(withoutLever, e4)) < 3.0);
        // with the arm: a semitone higher (the upper limit is 1)
        const double higher = centAt(renderTone(stringIndex(2.0, 1.0), a, kRate), e4);
        MESSAGE("Arm +1: " << higher << " ct");
        CHECK(higher == doctest::Approx(100.0).epsilon(0.05));
        // +3 semitones: clamped to the upper limit; −3: to the lower one (2)
        a.pitch = {{0, 300}};
        CHECK(centAt(renderTone(stringIndex(2.0, 1.0), a, kRate), e4) == doctest::Approx(100.0).epsilon(0.05));
        a.pitch = {{0, -300}};
        const double lower = centAt(renderTone(stringIndex(2.0, 1.0), a, kRate), e4);
        MESSAGE("Arm −3, limit 2: " << lower << " ct");
        CHECK(lower == doctest::Approx(-200.0).epsilon(0.05));
        // a deep drop: the ring grows along; the tone stays present and in tune
        a.pitch = {{0, -2400}};
        const Sound testCase = renderTone(stringIndex(24.0, 0.0), a, kRate);
        const double twoOctaves = centAt(testCase, e4 / 4.0);
        MESSAGE("Arm −24: " << twoOctaves << " ct off E2");
        CHECK(std::abs(twoOctaves) < 10.0);
        CHECK(withoutLane.frames() > 0);
    }

    TEST_CASE("Loop string lanes 28c-2a: vibrato on the string — 5.5 Hz without Rate; with the depth of the lane")
    {
        const double e4 = 440.0 * std::exp2((64 - 69) / 12.0);
        ToneSpec a = tone(64, 5, 2000);
        a.vibrato = {{0, 50}};
        const Sound sound = renderTone(stringIndex(), a, kRate);  // without the arm too: the finger
        double high = -1e9;
        double low = 1e9;
        for (double s = 0.2; s < 1.6; s += 0.02)
        {
            const double c = cent(peak(sound, e4, 120.0, s, 0.03), e4);
            high = std::max(high, c);
            low = std::min(low, c);
        }
        MESSAGE("Vibrato 50 ct on the string: " << low << " to " << high << " ct");
        CHECK(high > 30.0);
        CHECK(low < -30.0);
        // without a lane the tone stays steady
        const Sound silent = renderTone(stringIndex(), tone(64, 5, 2000), kRate);
        double h2 = -1e9;
        double t2 = 1e9;
        for (double s = 0.2; s < 1.6; s += 0.02)
        {
            const double c = cent(peak(silent, e4, 120.0, s, 0.03), e4);
            h2 = std::max(h2, c);
            t2 = std::min(t2, c);
        }
        CHECK(h2 - t2 < 15.0);
    }

    TEST_CASE("Loop string lanes 28c-2a: what follows the string — with an arm within its limits; without one with its own Pitch range")
    {
        ToneSpec a = tone(69, 4);  // 440 Hz
        a.pitch = {{0, 300}};
        // Follow string with the arm (1 up): follows the string
        CHECK(centAt(renderTone(follower(true, 2.0, 1.0), a, kRate), 440.0) == doctest::Approx(100.0).epsilon(0.02));
        // Follow string without the arm: computes itself, with its pitch range (2), SF7 a
        CHECK(centAt(renderTone(follower(true), a, kRate), 440.0) == doctest::Approx(200.0).epsilon(0.02));
        // Own note: always its own pitch range, even with the arm
        CHECK(centAt(renderTone(follower(false, 2.0, 1.0), a, kRate), 440.0) == doctest::Approx(200.0).epsilon(0.02));
    }

    TEST_CASE("Loop string lanes 28c-2a: the planning — the tones of a string instrument carry the lanes")
    {
        Loop loop;
        Pattern m;
        m.name = QStringLiteral("G");
        m.kind = PatternKind::Instrument;
        m.bars = 1;
        m.instrument = QStringLiteral("probe");
        m.notes = {Note{0, 8, 64}, Note{8, 8, 67}};
        m.timeLanes.from(ControlLane::Pitch) = {{0.0, 0.0}, {8.0, -1.0}};
        m.timeLanes.from(ControlLane::Vibrato) = {{0.0, 30.0}};
        loop.pattern = {m};
        loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("G"), 0, 1)}}};
        loop.sanitize();
        const InstrumentLookup strings = [](const QString&) { return guitar(2.0, 1.0); };
        const std::vector<ClipTones> tones = tonesInChannel(loop, 0, strings);
        REQUIRE(tones.size() == 1);
        const PlannedTone& first = tones[0][0][0];
        CHECK(first.pitch == std::vector<TonePoint>{{0, 0}, {1000, -100}});
        CHECK(first.vibrato == std::vector<TonePoint>{{0, 30}, {1000, 30}});
        const QStringList names = loop.soundNames(strings);
        CHECK(names.contains(toneSound(first)));
        const Procedure procedure = plane(loop, kRate, strings);
        for (const Voice& voice : procedure.voices) CHECK(voice.sound >= 0);
        // without lanes the same name as up to stage 27
        Loop without = loop;
        without.pattern.front().timeLanes = TimeLanes{};
        const std::vector<ClipTones> withoutTones = tonesInChannel(without, 0, strings);
        const PlannedTone& simple = withoutTones[0][0][0];
        CHECK(simple.pitch.empty());
        CHECK(simple.vibrato.empty());
    }
}
