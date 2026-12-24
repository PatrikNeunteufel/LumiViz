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
using namespace saitentest;

namespace
{

constexpr int kRate = kSaitenRate;

struct Anwendung
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

StringSet gitarre(double runter = 0.0, double hoch = 0.0)
{
    StringSet satz;
    satz.openNote = tuningTemplates()[0].openNote;  // E2 A2 D3 G3 B3 E4
    satz.scaleLengthMm = 648.0;
    satz.tremoloArmDownHt = runter;
    satz.tremoloArmUpHt = hoch;
    return satz;
}

/// Eine Gitarre mit einer Saite *Extended KS*, wie in test_LoopSpielweiseKlang.
Instrument saite(double runter = 0.0, double hoch = 0.0)
{
    Instrument instrument;
    instrument.strings = gitarre(runter, hoch);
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
Instrument folger(bool folgt, double runter = 0.0, double hoch = 0.0)
{
    Instrument instrument;
    instrument.strings = gitarre(runter, hoch);
    Layer& s = instrument.layers[0];
    s.attackMs = 1.0;
    s.decayMs = 0.0;
    s.hold = 1.0;
    s.followsString = folgt;
    return instrument;
}

ToneSpec ton(int hoehe, int saiteNr, int dauerMs = 1500)
{
    ToneSpec t;
    t.instrument = QStringLiteral("probe");
    t.height = hoehe;
    t.durationMs = dauerMs;
    t.stringIndex = saiteNr;
    return t;
}

/// Die Tonhoehe zwischen 0,2 und 0,7 s in Cent gegen `soll`.
double centBei(const Sound& klang, double soll)
{
    return cent(spitze(klang, soll, 400.0, 0.2, 0.5), soll);
}

}  // namespace

TEST_SUITE("LoopSaiteSpuren")
{
    TEST_CASE("Loop Saite Spuren 28c-2a: der Vibratohebel in der Datei und in der Zeile Tuning")
    {
        Instrument instrument = saite(3.0, 1.5);
        const QJsonObject json = alsJson(instrument);
        CHECK(kInstrumentFormatVersion >= 15);  // den Hebel gibt es seit Fassung 15
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // geschrieben wird die juengste
        const QJsonObject saiten = json.value(QStringLiteral("strings")).toObject();
        CHECK(saiten.value(QStringLiteral("tremoloDown")).toDouble() == 3.0);
        CHECK(saiten.value(QStringLiteral("tremoloUp")).toDouble() == 1.5);
        Instrument gelesen;
        REQUIRE(fromJson(json, gelesen));
        CHECK(gelesen.strings == instrument.strings);
        // ohne Hebel stehen beide da, als 0 (Memory „Datei-Felder immer schreiben")
        CHECK(alsJson(saite()).value(QStringLiteral("strings")).toObject().contains(QStringLiteral("tremoloDown")));
        CHECK_FALSE(saite().strings.hasTremoloArm());
        // in ihre Grenzen
        StringSet zuViel = gitarre(-1.0, 99.0);
        sanitizeStrings(zuViel);
        CHECK(zuViel.tremoloArmDownHt == 0.0);
        CHECK(zuViel.tremoloArmUpHt == kTremoloArmMaxHt);

        // die Zeile Tuning
        Anwendung anwendung;
        StringRow zeile;
        zeile.showState(gitarre());
        auto* haken = zeile.findChild<QCheckBox*>(QStringLiteral("creatorTremoloArm"));
        auto* runter = zeile.findChild<QDoubleSpinBox*>(QStringLiteral("creatorTremoloDown"));
        REQUIRE(haken != nullptr);
        REQUIRE(runter != nullptr);
        CHECK_FALSE(haken->isChecked());
        StringSet gemeldet;
        QObject::connect(&zeile, &StringRow::changed, [&gemeldet](const StringSet& s) { gemeldet = s; });
        haken->setChecked(true);
        CHECK(gemeldet.tremoloArmDownHt == kTremoloArmDownDefault);
        CHECK(gemeldet.tremoloArmUpHt == kTremoloArmUpDefault);
        runter->setValue(4.5);
        CHECK(gemeldet.tremoloArmDownHt == 4.5);
        haken->setChecked(false);
        CHECK_FALSE(gemeldet.hasTremoloArm());
    }

    TEST_CASE("Loop Saite Spuren 28c-2a: Pitch an der Saite nur mit Hebel, in seinen Grenzen — gemessen")
    {
        const double e4 = 440.0 * std::exp2((64 - 69) / 12.0);
        ToneSpec a = ton(64, 5);  // die hohe E-Saite, leer
        const Sound ohneSpur = renderTone(saite(2.0, 1.0), a, kRate);
        a.pitch = {{0, 100}};
        // ohne Hebel: die Saite ueberhoert die Spur — Bit fuer Bit wie ohne
        const Sound ohneHebel = renderTone(saite(), a, kRate);
        CHECK(ohneHebel.data == renderTone(saite(), ton(64, 5), kRate).data);
        CHECK(std::abs(centBei(ohneHebel, e4)) < 3.0);
        // mit Hebel: einen Halbton hoeher (die Grenze nach oben ist 1)
        const double hoeher = centBei(renderTone(saite(2.0, 1.0), a, kRate), e4);
        MESSAGE("Hebel +1: " << hoeher << " ct");
        CHECK(hoeher == doctest::Approx(100.0).epsilon(0.05));
        // +3 Halbtoene: auf die Grenze nach oben gekappt; −3: auf die nach unten (2)
        a.pitch = {{0, 300}};
        CHECK(centBei(renderTone(saite(2.0, 1.0), a, kRate), e4) == doctest::Approx(100.0).epsilon(0.05));
        a.pitch = {{0, -300}};
        const double tiefer = centBei(renderTone(saite(2.0, 1.0), a, kRate), e4);
        MESSAGE("Hebel −3, Grenze 2: " << tiefer << " ct");
        CHECK(tiefer == doctest::Approx(-200.0).epsilon(0.05));
        // ein tiefer Fall: der Ring waechst mit — der Ton bleibt da und rein
        a.pitch = {{0, -2400}};
        const Sound fall = renderTone(saite(24.0, 0.0), a, kRate);
        const double zweiOktaven = centBei(fall, e4 / 4.0);
        MESSAGE("Hebel −24: " << zweiOktaven << " ct neben E2");
        CHECK(std::abs(zweiOktaven) < 10.0);
        CHECK(ohneSpur.frames() > 0);
    }

    TEST_CASE("Loop Saite Spuren 28c-2a: Vibrato an der Saite — ohne Rate 5,5 Hz, mit der Tiefe der Spur")
    {
        const double e4 = 440.0 * std::exp2((64 - 69) / 12.0);
        ToneSpec a = ton(64, 5, 2000);
        a.vibrato = {{0, 50}};
        const Sound klang = renderTone(saite(), a, kRate);  // auch ohne Hebel: der Finger
        double hoch = -1e9;
        double tief = 1e9;
        for (double s = 0.2; s < 1.6; s += 0.02)
        {
            const double c = cent(spitze(klang, e4, 120.0, s, 0.03), e4);
            hoch = std::max(hoch, c);
            tief = std::min(tief, c);
        }
        MESSAGE("Vibrato 50 ct an der Saite: " << tief << " bis " << hoch << " ct");
        CHECK(hoch > 30.0);
        CHECK(tief < -30.0);
        // ohne Spur steht der Ton
        const Sound still = renderTone(saite(), ton(64, 5, 2000), kRate);
        double h2 = -1e9;
        double t2 = 1e9;
        for (double s = 0.2; s < 1.6; s += 0.02)
        {
            const double c = cent(spitze(still, e4, 120.0, s, 0.03), e4);
            h2 = std::max(h2, c);
            t2 = std::min(t2, c);
        }
        CHECK(h2 - t2 < 15.0);
    }

    TEST_CASE("Loop Saite Spuren 28c-2a: was der Saite folgt — mit Hebel in seinen Grenzen, ohne mit der eigenen Pitch range")
    {
        ToneSpec a = ton(69, 4);  // 440 Hz
        a.pitch = {{0, 300}};
        // Follow string mit Hebel (oben 1): folgt der Saite
        CHECK(centBei(renderTone(folger(true, 2.0, 1.0), a, kRate), 440.0) == doctest::Approx(100.0).epsilon(0.02));
        // Follow string ohne Hebel: rechnet selbst, mit ihrer Pitch range (2) — SF7 a
        CHECK(centBei(renderTone(folger(true), a, kRate), 440.0) == doctest::Approx(200.0).epsilon(0.02));
        // Own note: immer die eigene Pitch range, auch mit Hebel
        CHECK(centBei(renderTone(folger(false, 2.0, 1.0), a, kRate), 440.0) == doctest::Approx(200.0).epsilon(0.02));
    }

    TEST_CASE("Loop Saite Spuren 28c-2a: die Planung — die Toene eines Saiteninstruments tragen die Spuren")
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
        const InstrumentLookup saiten = [](const QString&) { return gitarre(2.0, 1.0); };
        const std::vector<ClipTones> toene = tonesInChannel(loop, 0, saiten);
        REQUIRE(toene.size() == 1);
        const PlannedTone& erste = toene[0][0][0];
        CHECK(erste.pitch == std::vector<TonePoint>{{0, 0}, {1000, -100}});
        CHECK(erste.vibrato == std::vector<TonePoint>{{0, 30}, {1000, 30}});
        const QStringList namen = loop.soundNames(saiten);
        CHECK(namen.contains(toneSound(erste)));
        const Procedure ablauf = plane(loop, kRate, saiten);
        for (const Voice& stimme : ablauf.voices) CHECK(stimme.sound >= 0);
        // ohne Spuren derselbe Name wie bis Stufe 27
        Loop ohne = loop;
        ohne.pattern.front().timeLanes = TimeLanes{};
        const std::vector<ClipTones> ohneToene = tonesInChannel(ohne, 0, saiten);
        const PlannedTone& schlicht = ohneToene[0][0][0];
        CHECK(schlicht.pitch.empty());
        CHECK(schlicht.vibrato.empty());
    }
}
