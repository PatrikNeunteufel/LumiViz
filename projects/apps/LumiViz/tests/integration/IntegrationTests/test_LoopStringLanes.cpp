/**
 ****************************************************************************************
 * @file   test_LoopSaiteSpuren.cpp
 * @brief  Loop, Stufe 28c-2a: Vibrato und Pitch an der Saite, der Vibratohebel
 *         (docs/audio/Spielweisen_Konzept.md §3, Entscheide Patrik S140: SF6 a, SF7 a,
 *         SK3 a, SK10 a, SK11 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Dateien aus dem Repo; gemessen an gerechneten Toenen
 * (`spitze` aus SaitenMessung.hpp).
 *
 * - Die Datei: `tremoloDown`, `tremoloUp` immer, Fassung 15, in ihre Grenzen.
 * - Die Zeile Tuning: *Tremolo arm* an setzt 2 nach unten und 1 nach oben, aus beide 0.
 * - Die Saite: Pitch nur mit Hebel, in seinen Grenzen; Vibrato immer (der Finger), ohne
 *   eigene Rate 5,5 Hz; ohne Spuren derselbe Ton Bit fuer Bit.
 * - Was der Saite folgt: mit Hebel in seinen Grenzen, ohne mit der eigenen Pitch range;
 *   eine Schicht mit Own note immer mit der eigenen.
 * - Die Planung: die Toene eines Saiteninstruments tragen die Spuren.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/StringSets.hpp"
#include "loop/StringRow.hpp"
#include "loop/StringPlan.hpp"

#include "StringMeasurement.hpp"  // spitze, cent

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

/// Eine Gitarre mit einer Saite *Extended KS*, wie in test_LoopSpielweiseKlang.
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

/// Ein Instrument mit Saiten, aber nur einer Sinus-Schicht — mit oder ohne Follow string.
Instrument folger(bool follows, double down = 0.0, double high = 0.0)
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

/// Die Tonhoehe zwischen 0,2 und 0,7 s in Cent gegen `soll`.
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
        const QJsonObject json = alsJson(instrument);
        CHECK(kInstrumentFormatVersion >= 15);  // den Hebel gibt es seit Fassung 15
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // geschrieben wird die juengste
        const QJsonObject strings = json.value(QStringLiteral("strings")).toObject();
        CHECK(strings.value(QStringLiteral("tremoloDown")).toDouble() == 3.0);
        CHECK(strings.value(QStringLiteral("tremoloUp")).toDouble() == 1.5);
        Instrument loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded.strings == instrument.strings);
        // ohne Hebel stehen beide da, als 0 (Memory „Datei-Felder immer schreiben")
        CHECK(alsJson(stringIndex()).value(QStringLiteral("strings")).toObject().contains(QStringLiteral("tremoloDown")));
        CHECK_FALSE(stringIndex().strings.hasTremoloArm());
        // in ihre Grenzen
        StringSet tooMuch = guitar(-1.0, 99.0);
        sanitizeStrings(tooMuch);
        CHECK(tooMuch.tremoloArmDownHt == 0.0);
        CHECK(tooMuch.tremoloArmUpHt == kTremoloArmMaxHt);

        // die Zeile Tuning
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
        ToneSpec a = tone(64, 5);  // die hohe E-Saite, leer
        const Sound withoutLane = renderTone(stringIndex(2.0, 1.0), a, kRate);
        a.pitch = {{0, 100}};
        // ohne Hebel: die Saite ueberhoert die Spur — Bit fuer Bit wie ohne
        const Sound withoutLever = renderTone(stringIndex(), a, kRate);
        CHECK(withoutLever.data == renderTone(stringIndex(), tone(64, 5), kRate).data);
        CHECK(std::abs(centAt(withoutLever, e4)) < 3.0);
        // mit Hebel: einen Halbton hoeher (die Grenze nach oben ist 1)
        const double higher = centAt(renderTone(stringIndex(2.0, 1.0), a, kRate), e4);
        MESSAGE("Arm +1: " << higher << " ct");
        CHECK(higher == doctest::Approx(100.0).epsilon(0.05));
        // +3 Halbtoene: auf die Grenze nach oben gekappt; −3: auf die nach unten (2)
        a.pitch = {{0, 300}};
        CHECK(centAt(renderTone(stringIndex(2.0, 1.0), a, kRate), e4) == doctest::Approx(100.0).epsilon(0.05));
        a.pitch = {{0, -300}};
        const double lower = centAt(renderTone(stringIndex(2.0, 1.0), a, kRate), e4);
        MESSAGE("Arm −3, limit 2: " << lower << " ct");
        CHECK(lower == doctest::Approx(-200.0).epsilon(0.05));
        // ein tiefer Fall: der Ring waechst mit — der Ton bleibt da und rein
        a.pitch = {{0, -2400}};
        const Sound fall = renderTone(stringIndex(24.0, 0.0), a, kRate);
        const double twoOctaves = centAt(fall, e4 / 4.0);
        MESSAGE("Arm −24: " << twoOctaves << " ct off E2");
        CHECK(std::abs(twoOctaves) < 10.0);
        CHECK(withoutLane.frames() > 0);
    }

    TEST_CASE("Loop string lanes 28c-2a: vibrato on the string — 5.5 Hz without Rate; with the depth of the lane")
    {
        const double e4 = 440.0 * std::exp2((64 - 69) / 12.0);
        ToneSpec a = tone(64, 5, 2000);
        a.vibrato = {{0, 50}};
        const Sound sound = renderTone(stringIndex(), a, kRate);  // auch ohne Hebel: der Finger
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
        // ohne Spur steht der Ton
        const Sound still = renderTone(stringIndex(), tone(64, 5, 2000), kRate);
        double h2 = -1e9;
        double t2 = 1e9;
        for (double s = 0.2; s < 1.6; s += 0.02)
        {
            const double c = cent(peak(still, e4, 120.0, s, 0.03), e4);
            h2 = std::max(h2, c);
            t2 = std::min(t2, c);
        }
        CHECK(h2 - t2 < 15.0);
    }

    TEST_CASE("Loop string lanes 28c-2a: what follows the string — with an arm within its limits; without one with its own Pitch range")
    {
        ToneSpec a = tone(69, 4);  // 440 Hz
        a.pitch = {{0, 300}};
        // Follow string mit Hebel (oben 1): folgt der Saite
        CHECK(centAt(renderTone(folger(true, 2.0, 1.0), a, kRate), 440.0) == doctest::Approx(100.0).epsilon(0.02));
        // Follow string ohne Hebel: rechnet selbst, mit ihrer Pitch range (2) — SF7 a
        CHECK(centAt(renderTone(folger(true), a, kRate), 440.0) == doctest::Approx(200.0).epsilon(0.02));
        // Own note: immer die eigene Pitch range, auch mit Hebel
        CHECK(centAt(renderTone(folger(false, 2.0, 1.0), a, kRate), 440.0) == doctest::Approx(200.0).epsilon(0.02));
    }

    TEST_CASE("Loop string lanes 28c-2a: the planning — the tones of a string instrument carry the lanes")
    {
        Loop loop;
        Pattern m;
        m.name = QStringLiteral("G");
        m.art = PatternKind::Instrument;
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
        // ohne Spuren derselbe Name wie bis Stufe 27
        Loop without = loop;
        without.pattern.front().timeLanes = TimeLanes{};
        const std::vector<ClipTones> withoutTones = tonesInChannel(without, 0, strings);
        const PlannedTone& simple = withoutTones[0][0][0];
        CHECK(simple.pitch.empty());
        CHECK(simple.vibrato.empty());
    }
}
