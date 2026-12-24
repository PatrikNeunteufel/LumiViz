/**
 ****************************************************************************************
 * @file   test_LoopSaiteExpression.cpp
 * @brief  Loop, Stufe 28c-2b: Expression an einem Instrument mit Saiten
 *         (docs/audio/Spielweisen_Konzept.md §3, Entscheide Patrik S140/S141: SF6 a,
 *         SF7 a, SK4 a, SK8 a, SK9 a, SK12 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Dateien aus dem Repo; gemessen an gerechneten Toenen.
 *
 * - Der Name: `:x…` (Spur des Musters) und `:y…` (Kurve am Clip), Tausendstel 0 … 1000,
 *   zerlegt sich wieder; ohne Expression derselbe Name wie vorher.
 * - Die Saite: mit Tonabnehmer e = 0,5 → −12 dB; ohne Tonabnehmer und *Extended KS* Bit
 *   fuer Bit wie ohne (SF6 a). Mit Drive sitzt der Pegel davor (SK12 a): der Ton wird
 *   weniger leise als e².
 * - Jede andere Schicht nimmt Expression immer (SF7 a), auch im Ausklang.
 * - Die Planung: die Toene tragen Spur und Kurve ab ihrem Anschlag bis zum Ende des Clips
 *   oder ihrem eigenen; zwei Clips mit verschiedenen Kurven haben verschiedene Toene; der
 *   Rechenkern legt bei Saiten keinen zweiten Pegel darueber.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/StringSets.hpp"
#include "loop/StringPlan.hpp"

#include "StringMeasurement.hpp"  // kSaitenRate

#include <QSet>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>
#include <vector>

using namespace lumi::loop;
using namespace saitentest;

namespace
{

constexpr int kRate = kSaitenRate;

StringSet gitarre()
{
    StringSet satz;
    satz.openNote = tuningTemplates()[0].openNote;  // E2 A2 D3 G3 B3 E4
    satz.scaleLengthMm = 648.0;
    return satz;
}

/// Eine Gitarre mit einer Saite *Waveguide*, mit einem Single coil am Steg oder akustisch.
Instrument welle(bool abnehmer, double drive = 0.0)
{
    Instrument instrument;
    instrument.strings = gitarre();
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::String;
    s.stringModel = StringModel::Waveguide;
    s.attackMs = 1.0;
    s.ringSeconds = 2.0;
    s.stringVariation = 0.0;
    if (abnehmer)
    {
        s.pickupBridge = Pickup{PickupKind::SingleCoil, 40.0};
        s.pickupSelection = PickupSelection::Bridge;
    }
    if (drive > 0.0) s.holeDrive().value = drive;
    return instrument;
}

/// Eine Gitarre mit einer Saite *Extended KS*.
Instrument ks()
{
    Instrument instrument = welle(false);
    instrument.layers[0].stringModel = StringModel::ExtendedKs;
    return instrument;
}

/// Ein Instrument mit Saiten und einer Sinus-Schicht, die nach dem Loslassen lange ausklingt.
Instrument sinus()
{
    Instrument instrument;
    instrument.strings = gitarre();
    Layer& s = instrument.layers[0];
    s.attackMs = 1.0;
    s.decayMs = 0.0;
    s.hold = 1.0;
    s.releaseMs = 1500.0;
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

/// Der Effektivwert der linken Seite ab `vonS`, `langS` lang.
double effektiv(const Sound& klang, double vonS, double langS)
{
    const auto von = static_cast<std::int64_t>(vonS * kRate);
    const auto bis = std::min(klang.frames(), von + static_cast<std::int64_t>(langS * kRate));
    double summe = 0.0;
    std::int64_t n = 0;
    for (std::int64_t f = von; f < bis; ++f, ++n)
    {
        const double w = klang.data[static_cast<std::size_t>(2 * f)];
        summe += w * w;
    }
    return n > 0 ? std::sqrt(summe / static_cast<double>(n)) : 0.0;
}

Pattern gitarrenMuster(std::vector<Note> noten)
{
    Pattern m;
    m.name = QStringLiteral("G");
    m.art = PatternKind::Instrument;
    m.bars = 1;
    m.instrument = QStringLiteral("probe");
    m.notes = std::move(noten);
    return m;
}

}  // namespace

TEST_SUITE("LoopSaiteExpression")
{
    TEST_CASE("Loop Saite Expression 28c-2b: der Name mit :x und :y")
    {
        ToneSpec a = ton(64, 5, 500);
        const QString ohne = toneSound(a);
        a.patternExpression = {{0, 1000}, {500, 250}};
        a.clipExpression = {{0, 800}, {2000, 0}};
        a.endMs = 1200;
        const QString name = toneSound(a);
        CHECK(name == QStringLiteral("inst:probe:64:500:s5:x0=1000,500=250:y0=800,2000=0:e1200"));
        ToneSpec gelesen;
        REQUIRE(parseTone(name, gelesen));
        CHECK(gelesen == a);
        // ausserhalb von 0 … 1000 ist es kein Ton
        CHECK_FALSE(parseTone(QStringLiteral("inst:probe:64:500:x0=1001"), gelesen));
        // ohne Expression derselbe Name wie bis Stufe 28c-2a
        CHECK(ohne == QStringLiteral("inst:probe:64:500:s5"));
    }

    TEST_CASE("Loop Saite Expression 28c-2b: an der Saite nur mit Tonabnehmer — gemessen")
    {
        ToneSpec halb = ton(64, 5);
        halb.patternExpression = {{0, 500}};
        // mit Tonabnehmer: der Pegel e² = 0,25, Wert fuer Wert (ohne Drive ist die Reihe linear)
        const Sound voll = renderTone(welle(true), ton(64, 5), kRate);
        const Sound leise = renderTone(welle(true), halb, kRate);
        REQUIRE(voll.frames() == leise.frames());
        const double verhaeltnis = effektiv(leise, 0.0, 1.0) / effektiv(voll, 0.0, 1.0);
        MESSAGE("Tonabnehmer, e = 0,5: " << db(verhaeltnis) << " dB");
        CHECK(verhaeltnis == doctest::Approx(0.25).epsilon(1e-4));
        // akustisch und Extended KS: die Saite ueberhoert Expression, Bit fuer Bit
        CHECK(renderTone(welle(false), halb, kRate).data == renderTone(welle(false), ton(64, 5), kRate).data);
        CHECK(renderTone(ks(), halb, kRate).data == renderTone(ks(), ton(64, 5), kRate).data);
    }

    TEST_CASE("Loop Saite Expression 28c-2b: mit Drive sitzt der Pegel vor dem Drive (SK12 a)")
    {
        ToneSpec halb = ton(64, 5);
        halb.patternExpression = {{0, 500}};
        const Sound voll = renderTone(welle(true, 0.75), ton(64, 5), kRate);
        const Sound leise = renderTone(welle(true, 0.75), halb, kRate);
        const double verhaeltnis = effektiv(leise, 0.0, 1.0) / effektiv(voll, 0.0, 1.0);
        MESSAGE("Tonabnehmer mit Drive 0,75, e = 0,5: " << db(verhaeltnis) << " dB");
        // der Drive drueckt den lauten Ton mehr als den leisen: weniger leise als −12 dB
        CHECK(verhaeltnis > 0.255);
        CHECK(verhaeltnis < 1.0);
    }

    TEST_CASE("Loop Saite Expression 28c-2b: jede andere Schicht immer, auch im Ausklang")
    {
        // eine Sinus-Schicht neben der akustischen Saite: nur sie wird leiser
        Instrument beide = welle(false);
        Layer s = sinus().layers[0];
        s.onsetMs = 0.0;
        beide.layers.push_back(s);
        Instrument nurSaite = welle(false);
        Instrument nurSinus = sinus();
        ToneSpec halb = ton(64, 5);
        halb.patternExpression = {{0, 500}};
        const Sound mit = renderTone(beide, halb, kRate);
        const Sound saite = renderTone(nurSaite, ton(64, 5), kRate);
        const Sound klar = renderTone(nurSinus, ton(64, 5), kRate);
        double abweichung = 0.0;
        const auto frames = std::min({mit.frames(), saite.frames(), klar.frames()});
        for (std::int64_t f = 0; f < frames; ++f)
        {
            const auto i = static_cast<std::size_t>(2 * f);
            abweichung = std::max(abweichung, std::abs(mit.data[i] - saite.data[i] - 0.25 * klar.data[i]));
        }
        MESSAGE("Saite + 0,25 · Sinus, groesste Abweichung: " << abweichung);
        CHECK(abweichung < 1e-5);

        // im Ausklang: die Kurve am Clip faellt von 1 auf 0 ueber zwei Sekunden, die Note ist
        // nach 0,3 s zu Ende — bei 1,0 s ist e = 0,5 und der Ausklang ein Viertel so laut
        ToneSpec kurz = ton(69, 4, 300);
        ToneSpec fallend = kurz;
        fallend.clipExpression = {{0, 1000}, {2000, 0}};
        const Sound ohneKurve = renderTone(nurSinus, kurz, kRate);
        const Sound mitKurve = renderTone(nurSinus, fallend, kRate);
        const double imAusklang = effektiv(mitKurve, 0.99, 0.02) / effektiv(ohneKurve, 0.99, 0.02);
        MESSAGE("Ausklang bei 1,0 s: " << imAusklang);
        CHECK(imAusklang == doctest::Approx(0.25).epsilon(0.02));
    }

    TEST_CASE("Loop Saite Expression 28c-2b: die Planung — Spur und Kurve ueber jedem Ton")
    {
        Loop loop;
        // E2 nur auf der tiefsten Saite, E4 auf einer anderen: keiner daempft den anderen im Clip
        Pattern m = gitarrenMuster({Note{0, 8, 40}, Note{8, 8, 64}});
        m.timeLanes.from(ControlLane::Expression) = {{0.0, 1.0}, {8.0, 0.5}};
        loop.pattern = {m};
        LoopClip mitKurve(QStringLiteral("G"), 0, 1);
        mitKurve.expression = {{0.0, 1.0}, {1.0, 0.0}};
        loop.channels = {Channel{QStringLiteral("K"), true, {mitKurve, LoopClip(QStringLiteral("G"), 1, 1)}}};
        loop.sanitize();
        REQUIRE(loop.bpm == 120.0);
        REQUIRE(loop.stepsPerBeat == 4);
        const InstrumentLookup saiten = [](const QString&) { return gitarre(); };
        const std::vector<ClipTones> toene = tonesInChannel(loop, 0, saiten);
        REQUIRE(toene.size() == 2);
        REQUIRE(toene[0].size() == 1);
        const PlannedTone& erste = toene[0][0][0];
        REQUIRE(erste.stringIndex != toene[0][0][1].stringIndex);
        REQUIRE(erste.offsetMs == 0.0);
        REQUIRE(erste.endMs >= 2000);  // die Saite wird im Clip nicht wieder angeschlagen
        REQUIRE(toene[0][0][1].endMs >= 1000);
        // ein Schritt = 125 ms, der Clip ist 2000 ms lang
        CHECK(erste.patternExpression == std::vector<LevelPoint>{{0, 1000}, {1000, 500}, {2000, 500}});
        CHECK(erste.clipExpression == std::vector<LevelPoint>{{0, 1000}, {2000, 0}});
        const PlannedTone& zweite = toene[0][0][1];
        CHECK(zweite.patternExpression == std::vector<LevelPoint>{{0, 500}, {1000, 500}});
        CHECK(zweite.clipExpression == std::vector<LevelPoint>{{0, 500}, {1000, 0}});
        // der zweite Clip hat keine Kurve: nur die Spur, und andere Toene
        const PlannedTone& ohneKurve = toene[1][0][0];
        CHECK(ohneKurve.clipExpression.empty());
        CHECK(ohneKurve.patternExpression == erste.patternExpression);
        CHECK(toneSound(ohneKurve) != toneSound(erste));
        const QStringList namen = loop.soundNames(saiten);
        CHECK(namen.contains(toneSound(erste)));
        CHECK(namen.contains(toneSound(ohneKurve)));
        // der Rechenkern legt bei Saiten keinen zweiten Pegel darueber
        const Procedure ablauf = plane(loop, kRate, saiten);
        CHECK(ablauf.expressions.empty());
        for (const Voice& stimme : ablauf.voices)
            for (const Strike& schlag : stimme.strikes) CHECK(schlag.expression < 0);

        // ohne Spur und Kurve: kein Verlauf, derselbe Name wie vorher
        Loop ohne = loop;
        ohne.pattern.front().timeLanes = TimeLanes{};
        ohne.channels.front().clips.front().expression.clear();
        const std::vector<ClipTones> schlicht = tonesInChannel(ohne, 0, saiten);
        CHECK(schlicht[0][0][0].patternExpression.empty());
        CHECK(schlicht[0][0][0].clipExpression.empty());
        CHECK_FALSE(toneSound(schlicht[0][0][0]).contains(QStringLiteral(":x")));
        // eine Spur, die ueberall 1 ist, aendert den Namen nicht
        Loop eins = ohne;
        eins.pattern.front().timeLanes.from(ControlLane::Expression) = {{0.0, 1.0}, {4.0, 1.0}};
        CHECK(toneSound(tonesInChannel(eins, 0, saiten)[0][0][0]) == toneSound(schlicht[0][0][0]));
    }

    TEST_CASE("Loop Saite Expression 28c-2b: ein Ton mit Ende traegt den Verlauf nur bis dorthin")
    {
        // zweimal dieselbe Tonhoehe: dieselbe Saite, der erste Ton endet beim zweiten Anschlag
        Loop loop;
        Pattern m = gitarrenMuster({Note{0, 2, 64}, Note{4, 2, 64}});
        m.timeLanes.from(ControlLane::Expression) = {{0.0, 1.0}, {15.0, 0.0}};
        loop.pattern = {m};
        loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("G"), 0, 1)}}};
        loop.sanitize();
        const InstrumentLookup saiten = [](const QString&) { return gitarre(); };
        const std::vector<ClipTones> toene = tonesInChannel(loop, 0, saiten);
        const PlannedTone& erste = toene[0][0][0];
        REQUIRE(erste.endMs == 500);
        REQUIRE_FALSE(erste.patternExpression.empty());
        CHECK(erste.patternExpression.back().ms == 500);
        // linear von 1 bei Schritt 0 auf 0 bei Schritt 15: bei Schritt 4 4/15 weniger
        CHECK(erste.patternExpression.back().thousandths == 733);

        // Rechenzeit: ein Muster von 16 Noten mit Spur gegen ohne (meldet nur Zahlen)
        std::vector<Note> sechzehn;
        for (int i = 0; i < 16; ++i) sechzehn.push_back(Note{i, 1, 52 + (i % 4) * 5});
        Loop dicht;
        Pattern d = gitarrenMuster(sechzehn);
        dicht.pattern = {d};
        dicht.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("G"), 0, 1)}}};
        dicht.sanitize();
        Loop mitSpur = dicht;
        mitSpur.pattern.front().timeLanes.from(ControlLane::Expression) = {{0.0, 0.2}, {15.0, 1.0}};
        Instrument instrument = welle(true);
        const auto miss = [&](const Loop& l) {
            const QStringList namen = l.soundNames(saiten);
            QSet<QString> eigen(namen.begin(), namen.end());
            const auto start = std::chrono::steady_clock::now();
            for (const QString& name : eigen)
            {
                ToneSpec t;
                if (parseTone(name, t)) (void)renderTone(instrument, t, kRate);
            }
            const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            return std::pair<qsizetype, double>{eigen.size(), ms};
        };
        const auto [toeneOhne, msOhne] = miss(dicht);
        const auto [toeneMit, msMit] = miss(mitSpur);
        MESSAGE("16 Noten ohne Expression: " << toeneOhne << " Toene in " << msOhne << " ms, mit: " << toeneMit
                                             << " Toene in " << msMit << " ms");
        CHECK(toeneMit >= toeneOhne);
    }
}
