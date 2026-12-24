/**
 ****************************************************************************************
 * @file   test_LoopPedal.cpp
 * @brief  Loop, Stufe 28b: Sustain und Sostenuto halten Noten in der Planung
 *         (docs/audio/Spielweisen_Konzept.md §3, Entscheide Patrik S140: SK5 a, SK6 a,
 *         SF6 a, SF7 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Engine, ohne Dateien aus dem Repo: die Toene rechnet
 * ein Instrument, das der Test selbst baut.
 *
 * - Die Regel: Sustain haelt bis zum Loslassen, an der Naht nur mit einem gedrueckten
 *   Punkt am Anfang, am Ende des Clips nie weiter; die Schwelle 0,5 (SK6 a); Sostenuto
 *   faengt nur, was beim Treten klingt; derselbe Ton nimmt den gehaltenen ab.
 * - Die Namen: ohne Pedal wie bis Stufe 27, mit Pedal je Vorkommen; `plane` findet
 *   jeden Klang, den `klangNamen` nennt.
 * - Der Klang: hinter dem Ende der Note klingt der gehaltene Ton weiter, der andere
 *   ist still — gemessen an gerechneten Toenen.
 * - Halbes Pedal an der Hammer-Saite (S306, HP7-3 a, HP7-4 a): 0 und 1 wie bisher, dazwischen der Verlauf im Ton.
 * - Mit Saiten: die Saite haelt nicht (SF6 a); die Schichten mit Own note halten als
 *   eigener Ton (SF7 a).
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

/// Ein Takt (16 Schritte) des Instruments „probe" mit diesen Noten, als Clip mit `mal`
/// Wiederholungen; 120 BPM — ein Schritt sind 125 ms.
Loop pedalLoop(std::vector<Note> noten, int mal = 1)
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("P");
    m.art = PatternKind::Instrument;
    m.bars = 1;
    m.instrument = QStringLiteral("probe");
    m.notes = std::move(noten);
    loop.pattern = {m};
    loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), 0, mal)}}};
    loop.sanitize();
    return loop;
}

Pattern& muster(Loop& loop)
{
    return loop.pattern.front();
}

/// SPT-1: ein Pedal als Stufe gedacht (ein Wert gilt bis zum naechsten) — seit Fassung 19 als Linie mit
/// Spruengen geschrieben, wie eine aeltere Datei beim Lesen umgestellt wird.
std::vector<LanePoint> alsStufe(std::vector<LanePoint> punkte)
{
    stepToLine(punkte);
    return punkte;
}

double bis(const Loop& loop, int runde, std::size_t note)
{
    return heldUntil(loop, loop.pattern.front(), loop.channels.front().clips.front().repeats, runde, note);
}

/// Ein Sinus ohne Saiten, mit kurzem Ausklang.
Instrument probe()
{
    Instrument instrument;
    instrument.name = QStringLiteral("probe");
    instrument.layers[0].releaseMs = 50.0;
    return instrument;
}

/// Der Durchlauf, gerechnet: die Klaenge rechnet `probe()` aus ihren Namen.
std::vector<float> rechneLoop(const Loop& loop)
{
    const Procedure ablauf = plane(loop, kRate);
    Sounds klaenge;
    for (const QString& name : ablauf.soundNames)
    {
        ToneSpec ton;
        REQUIRE(parseTone(name, ton));
        klaenge.push_back(std::make_shared<const Sound>(renderTone(probe(), ton, kRate)));
    }
    std::vector<float> aus(static_cast<std::size_t>(ablauf.passFrames) * 2);
    compute(ablauf, klaenge, 0, static_cast<int>(ablauf.passFrames), aus.data());
    return aus;
}

/// Der Effektivwert links zwischen zwei Stellen in ms.
double effektiv(const std::vector<float>& aus, double vonMs, double bisMs)
{
    const auto von = static_cast<std::size_t>(vonMs * kRate / 1000.0);
    const auto bis = std::min(aus.size() / 2, static_cast<std::size_t>(bisMs * kRate / 1000.0));
    double summe = 0.0;
    for (std::size_t f = von; f < bis; ++f) summe += static_cast<double>(aus[2 * f]) * aus[2 * f];
    return bis > von ? std::sqrt(summe / static_cast<double>(bis - von)) : 0.0;
}

}  // namespace

TEST_SUITE("LoopPedal")
{
    TEST_CASE("Loop Pedal 28b: Sustain haelt bis zum Loslassen — Naht, Clip-Ende, Schwelle, derselbe Ton")
    {
        // ohne Pedal: das Ende der Note
        Loop loop = pedalLoop({Note{0, 4, 60}, Note{14, 2, 64}}, 2);
        CHECK_FALSE(hasPedal(muster(loop)));
        CHECK(bis(loop, 0, 0) == 4.0);

        // gedrueckt bei 2, los bei 10: die Note (Ende 4) haelt bis 10
        muster(loop).timeLanes.from(ControlLane::Sustain) = alsStufe({{2.0, 1.0}, {10.0, 0.0}});
        CHECK(hasPedal(muster(loop)));
        CHECK(bis(loop, 0, 0) == 10.0);
        CHECK(bis(loop, 1, 0) == 26.0);  // in der zweiten Wiederholung genauso

        // nie losgelassen, aber kein Punkt am Anfang: an der Naht ist es oben (SK5 a)
        muster(loop).timeLanes.from(ControlLane::Sustain) = alsStufe({{2.0, 1.0}});
        CHECK(bis(loop, 0, 1) == 16.0);
        // ein gedrueckter Punkt am Anfang: die Note haelt ueber die Naht, bis derselbe Ton neu anschlaegt
        muster(loop).timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}};
        CHECK(bis(loop, 0, 1) == 30.0);  // die 64 schlaegt bei 16 + 14 wieder an
        CHECK(bis(loop, 0, 0) == 16.0);  // die 60 schlaegt bei 16 wieder an
        // am letzten Ende des Clips wird es losgelassen
        CHECK(bis(loop, 1, 1) == 32.0);
        CHECK(bis(loop, 1, 0) == 32.0);

        // die Schwelle an einer Synth-Schicht (SK6 a): 0,4 haelt nicht, 0,5 haelt
        muster(loop).timeLanes.from(ControlLane::Sustain) = alsStufe({{2.0, 0.4}, {10.0, 0.0}});
        CHECK(bis(loop, 0, 0) == 4.0);
        muster(loop).timeLanes.from(ControlLane::Sustain) = alsStufe({{2.0, 0.5}, {10.0, 0.0}});
        CHECK(bis(loop, 0, 0) == 10.0);

        // losgelassen genau am Ende der Note: nicht gehalten
        muster(loop).timeLanes.from(ControlLane::Sustain) = alsStufe({{2.0, 1.0}, {4.0, 0.0}});
        CHECK(bis(loop, 0, 0) == 4.0);
    }

    TEST_CASE("Loop Pedal 28b: Sostenuto faengt nur, was beim Treten klingt")
    {
        // A klingt beim Treten (2), D schlaegt im selben Moment an, C erst danach
        Loop loop = pedalLoop({Note{0, 4, 60}, Note{2, 2, 72}, Note{3, 2, 67}});
        muster(loop).timeLanes.from(ControlLane::Sostenuto) = alsStufe({{2.0, 1.0}, {12.0, 0.0}});
        loop.sanitize();
        // nach `richte` nach Schritt, dann Tonhoehe sortiert: 60 (0), 72 (2), 67 (3)
        REQUIRE(muster(loop).notes[1].height == 72);
        CHECK(bis(loop, 0, 0) == 12.0);
        CHECK(bis(loop, 0, 1) == 12.0);
        CHECK(bis(loop, 0, 2) == 5.0);
        // Sustain und Sostenuto zusammen: das laengere Halten gilt
        muster(loop).timeLanes.from(ControlLane::Sustain) = alsStufe({{4.5, 1.0}, {14.0, 0.0}});
        CHECK(bis(loop, 0, 2) == 14.0);
        CHECK(bis(loop, 0, 0) == 12.0);  // endet bei 4, Sustain kommt erst bei 4,5
    }

    TEST_CASE("Loop Pedal 28b: Namen und Planung — ohne Pedal wie bisher, mit Pedal je Vorkommen")
    {
        Loop ohne = pedalLoop({Note{0, 4, 60}}, 2);
        CHECK(ohne.soundNames() == QStringList{toneSound(QStringLiteral("probe"), 60, ohne.noteMs(ohne.pattern.front().notes.front()))});
        CHECK(heldMs(ohne, ohne.pattern.front(), 2, 0, 0) == 500);

        Loop mit = ohne;
        muster(mit).timeLanes.from(ControlLane::Sustain) = alsStufe({{0.0, 1.0}, {8.0, 0.0}});
        mit.sanitize();
        // 0 bis 8 Schritte = 1000 ms; in beiden Wiederholungen dasselbe, also ein Name
        CHECK(heldMs(mit, mit.pattern.front(), 2, 0, 0) == 1000);
        CHECK(mit.soundNames() == QStringList{toneSound(QStringLiteral("probe"), 60, 1000)});

        // die Planung findet jeden Klang, den die Namen nennen — eine Note ab Schritt 2, das Pedal
        // immer gedrueckt: in der ersten Wiederholung bis zum neuen Anschlag (16 Schritte), in der
        // zweiten bis zum Ende des Clips (14) — zwei Dauern
        Loop zwei = pedalLoop({Note{2, 4, 60}}, 2);
        muster(zwei).timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}};
        zwei.sanitize();
        CHECK(heldMs(zwei, zwei.pattern.front(), 2, 0, 0) == 2000);
        CHECK(heldMs(zwei, zwei.pattern.front(), 2, 1, 0) == 1750);
        const Procedure ablauf = plane(zwei, kRate);
        CHECK(ablauf.soundNames.size() == 2);
        for (const Voice& stimme : ablauf.voices)
        {
            CHECK(stimme.sound >= 0);
            CHECK(stimme.sound < ablauf.soundNames.size());
        }
    }

    TEST_CASE("Loop Pedal 28b: gemessen — hinter dem Ende der Note klingt nur der gehaltene Ton")
    {
        // eine Note von 4 Schritten (500 ms), das Pedal bis Schritt 12 (1500 ms)
        Loop ohne = pedalLoop({Note{0, 4, 69}});
        Loop mit = ohne;
        muster(mit).timeLanes.from(ControlLane::Sustain) = alsStufe({{0.0, 1.0}, {12.0, 0.0}});
        mit.sanitize();
        const std::vector<float> trocken = rechneLoop(ohne);
        const std::vector<float> gehalten = rechneLoop(mit);
        // vor dem Ende der Note gleich (derselbe Ton, nur laenger gehalten)
        const double vorn = effektiv(trocken, 100.0, 400.0);
        REQUIRE(vorn > 0.0);
        CHECK(effektiv(gehalten, 100.0, 400.0) == doctest::Approx(vorn).epsilon(0.01));
        // zwischen dem Ende des Ausklangs (500 + 50 ms) und dem Loslassen
        const double still = effektiv(trocken, 700.0, 1400.0);
        const double klingt = effektiv(gehalten, 700.0, 1400.0);
        MESSAGE("Effektivwert: vorn " << vorn << ", 700 bis 1400 ms ohne Pedal " << still << ", mit " << klingt);
        CHECK(still < 0.01 * vorn);
        CHECK(klingt > 0.5 * vorn);
        // nach dem Loslassen (1500 ms) und dem Ausklang still
        CHECK(effektiv(gehalten, 1700.0, 1990.0) < 0.01 * vorn);
    }

    TEST_CASE("Loop Pedal 28b: mit Saiten haelt die Saite nicht, die Schichten mit Own note als eigener Ton")
    {
        const InstrumentLookup saiten = [](const QString&) {
            StringSet satz;
            satz.openNote = tuningTemplates()[0].openNote;
            satz.scaleLengthMm = 648.0;
            return satz;
        };
        Loop loop = pedalLoop({Note{0, 4, 64}, Note{8, 2, 69}});
        muster(loop).timeLanes.from(ControlLane::Sustain) = alsStufe({{2.0, 1.0}, {7.0, 0.0}});
        loop.sanitize();
        const std::vector<ClipTones> toene = tonesInChannel(loop, 0, saiten);
        REQUIRE(toene.size() == 1);
        REQUIRE(toene[0].size() == 1);
        const PlannedTone& gehalten = toene[0][0][0];
        CHECK(gehalten.part == TonePart::Following);  // die Saite und was ihr folgt
        CHECK(gehalten.durationMs == loop.noteMs(muster(loop).notes[0]));
        REQUIRE(gehalten.extra.size() == 1);
        CHECK(gehalten.extra[0].part == TonePart::Own);
        CHECK(gehalten.extra[0].durationMs == 875);  // 7 Schritte zu 125 ms
        CHECK(gehalten.extra[0].endMs == 0);     // keine Saite daempft sie
        const PlannedTone& frei = toene[0][0][1];  // endet bei 10, das Pedal ist oben
        CHECK(frei.part == TonePart::All);
        CHECK(frei.extra.empty());

        // die Namen und die Planung passen zusammen
        const QStringList namen = loop.soundNames(saiten);
        CHECK(namen.contains(toneSound(gehalten.extra[0])));
        const Procedure ablauf = plane(loop, kRate, saiten);
        for (const Voice& stimme : ablauf.voices) CHECK(stimme.sound >= 0);
    }

    TEST_CASE("Loop Pedal SPT-1: das Pedal als Linie — eine Rampe schaltet, wo sie die Schwelle kreuzt, ein Sprung sofort")
    {
        // eine Note bis Schritt 3; das Pedal faellt von 1 (Schritt 0) auf 0 (Schritt 8): unter 0,5 ab Schritt 4 (SK6 a)
        Loop rampe = pedalLoop({Note{0, 3, 60}});
        muster(rampe).timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}, {8.0, 0.0}};
        rampe.sanitize();
        CHECK(bis(rampe, 0, 0) == doctest::Approx(4.0));

        // steigt die Rampe erst ab Schritt 4 bis 12 an, kreuzt sie bei 8 — die Note (Ende 3) faellt vorher, kein Halten
        Loop spaet = pedalLoop({Note{0, 3, 60}});
        muster(spaet).timeLanes.from(ControlLane::Sustain) = {{4.0, 0.0}, {12.0, 1.0}};
        spaet.sanitize();
        CHECK(bis(spaet, 0, 0) == doctest::Approx(3.0));

        // ein Sprung: an Schritt 6 von 1 auf 0 — gehalten bis genau dort
        Loop sprung = pedalLoop({Note{0, 3, 60}});
        muster(sprung).timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}, {6.0, 1.0}, {6.0, 0.0}};
        sprung.sanitize();
        CHECK(bis(sprung, 0, 0) == doctest::Approx(6.0));

        // vor dem ersten Punkt die Vorgabe (oben, SV1 a): ein erster Punkt bei 2 mit 1 haelt die Note bis 3 nicht
        // ueber ihr Ende hinaus, wohl aber eine, die bei 2 noch klingt
        Loop vorgabe = pedalLoop({Note{0, 1, 60}, Note{0, 4, 62}});
        muster(vorgabe).timeLanes.from(ControlLane::Sustain) = {{2.0, 1.0}, {10.0, 1.0}, {10.0, 0.0}};
        vorgabe.sanitize();
        CHECK(bis(vorgabe, 0, 0) == doctest::Approx(1.0));
        CHECK(bis(vorgabe, 0, 1) == doctest::Approx(10.0));
    }

    TEST_CASE("Loop Pedal S306: an der Hammer-Saite traegt der Ton ein halbes Pedal als Verlauf, 0 und 1 bleiben wie sie waren (HP7-3 a)")
    {
        Instrument fluegel;
        fluegel.name = QStringLiteral("probe");
        fluegel.layers = {fluegeltest::fluegelSchicht()};
        const InstrumentInfo auskunft = infoOf(fluegel);
        REQUIRE(auskunft.damper);
        CHECK(auskunft.damper->lane == QStringLiteral("damper"));
        CHECK_FALSE(auskunft.damper->otherLayers);
        // keine eigene Spur im Editor
        CHECK(auskunft.lines.empty());
        CHECK(std::none_of(auskunft.switches.begin(), auskunft.switches.end(), [](const CoreSwitch& k) { return k.name == QStringLiteral("damper"); }));
        InstrumentInfo vorher = auskunft;  // wie vor S306: das Pedal schaltet nur
        vorher.damper.reset();
        const auto namen = [](const Loop& loop, const InstrumentInfo& a) { return loop.soundNames([a](const QString&) { return a; }); };

        // eine Spur mit 0 und 1: dieselben Namen und dieselben Strecken
        Loop loop = pedalLoop({Note{0, 4, 60}, Note{2, 3, 55}, Note{9, 3, 60}}, 2);
        for (const std::vector<LanePoint>& spur : {std::vector<LanePoint>{{2.0, 1.0}, {10.0, 0.0}, {10.5, 1.0}}, std::vector<LanePoint>{{0.0, 1.0}}})
        {
            muster(loop).timeLanes.from(ControlLane::Sustain) = alsStufe(spur);
            loop.sanitize();
            CHECK(namen(loop, auskunft) == namen(loop, vorher));
            const auto getreten = sustainPressed(loop, muster(loop), 2);
            const auto stufen = sustainSteps(loop, muster(loop), 2);
            REQUIRE(stufen.size() == getreten.size());
            for (std::size_t i = 0; i < stufen.size(); ++i) CHECK(stufen[i] == SustainStretch{getreten[i].first, getreten[i].second, 16});
        }

        // 0,5 ab Schritt 2 bis 14: die Note (Ende 4) wird bei 500 ms losgelassen und traegt den Verlauf
        Loop halb = pedalLoop({Note{0, 4, 60}});
        muster(halb).timeLanes.from(ControlLane::Sustain) = alsStufe({{2.0, 0.5}, {14.0, 0.0}});
        halb.sanitize();
        const ToneSpec ton = toneInClip(halb, muster(halb), 1, 0, 0, auskunft);
        CHECK(ton.durationMs == 500);
        REQUIRE(ton.switchContour.size() == 1);
        CHECK(ton.switchContour[0].name == QStringLiteral("damper"));
        CHECK(ton.switchContour[0].points == std::vector<SwitchPoint>{{500, 0.5}, {1750, 0.0}});
        CHECK(toneSound(ton).contains(QStringLiteral(":zdamper@500=0.5,1750=0")));
        ToneSpec zurueck;
        REQUIRE(parseTone(toneSound(ton), zurueck));
        CHECK(zurueck.switchContour == ton.switchContour);
        CHECK(namen(halb, auskunft) == QStringList{toneSound(ton)});
        const Procedure ablauf = plane(halb, kRate, [&](const QString&) { return auskunft; });
        for (const Voice& stimme : ablauf.voices) CHECK(stimme.sound >= 0);
        // das Pedal kommt erst, wenn die gedaempfte Taste still ist: wie bisher
        Loop spaet = pedalLoop({Note{0, 1, 84}});
        muster(spaet).timeLanes.from(ControlLane::Sustain) = alsStufe({{12.0, 0.5}});
        spaet.sanitize();
        CHECK(toneInClip(spaet, muster(spaet), 1, 0, 0, auskunft).switchContour.empty());
        // eine Taste ohne Daempfer: wie bisher
        Loop hoch = pedalLoop({Note{0, 4, 96}});
        muster(hoch).timeLanes.from(ControlLane::Sustain) = alsStufe({{2.0, 0.5}, {14.0, 0.0}});
        hoch.sanitize();
        CHECK(namen(hoch, auskunft) == namen(hoch, vorher));

        // derselbe Ton schlaegt neu an: dort liegt der Daempfer ganz an; Sostenuto haelt die Taste
        Loop neu = pedalLoop({Note{0, 4, 60}, Note{8, 2, 60}});
        muster(neu).timeLanes.from(ControlLane::Sustain) = alsStufe({{0.0, 0.75}});
        neu.sanitize();
        CHECK(damperContour(neu, muster(neu), 1, 0, 0, *auskunft.damper) == std::vector<SwitchPoint>{{500, 0.75}, {1000, 0.0}});
        muster(neu).timeLanes.from(ControlLane::Sostenuto) = alsStufe({{2.0, 1.0}, {6.0, 0.0}});
        neu.sanitize();
        CHECK(damperContour(neu, muster(neu), 1, 0, 0, *auskunft.damper) == std::vector<SwitchPoint>{{750, 0.75}, {1000, 0.0}});

        // eine Rampe von 1 auf 0 zwischen Schritt 4 und 12 gibt Stufen, wo sie eine halbe kreuzt (62,5 ms je Stufe)
        Loop rampe = pedalLoop({Note{0, 4, 48}});
        muster(rampe).timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}, {4.0, 1.0}, {12.0, 0.0}};
        rampe.sanitize();
        const std::vector<SwitchPoint> stufen = damperContour(rampe, muster(rampe), 1, 0, 0, *auskunft.damper);
        REQUIRE(stufen.size() == 17);
        CHECK(stufen.front() == SwitchPoint{500, 1.0});
        for (std::size_t i = 1; i < stufen.size(); ++i)
        {
            CHECK(stufen[i].value == doctest::Approx(1.0 - static_cast<double>(i) / 16.0));
            CHECK(std::abs(stufen[i].ms - (500.0 + 62.5 * (static_cast<double>(i) - 0.5))) <= 1.0);
        }
        CHECK(sustainSteps(rampe, muster(rampe), 1).size() == 16);

        // neben einer Synth-Schicht haelt das Pedal sie weiter ab der Schwelle (SK6 a), der Kern laesst die Taste frueher los
        fluegel.layers.push_back(probe().layers[0]);
        const InstrumentInfo beide = infoOf(fluegel);
        REQUIRE(beide.damper);
        CHECK(beide.damper->otherLayers);
        const ToneSpec gemischt = toneInClip(halb, muster(halb), 1, 0, 0, beide);
        CHECK(gemischt.durationMs == 1750);
        CHECK(gemischt.switchContour == ton.switchContour);
    }

    TEST_CASE("Loop Pedal S306: gemessen — ein halbes Pedal klingt laenger als keines und kuerzer als ein ganzes")
    {
        Instrument fluegel;
        fluegel.name = QStringLiteral("probe");
        fluegel.layers = {fluegeltest::fluegelSchicht()};
        const InstrumentInfo auskunft = infoOf(fluegel);
        const auto pegel = [&](double pedal) {
            Loop loop = pedalLoop({Note{0, 4, 55}});
            muster(loop).timeLanes.from(ControlLane::Sustain) = alsStufe({{0.0, pedal}});
            loop.sanitize();
            const Sound k = renderTone(fluegel, toneInClip(loop, muster(loop), 1, 0, 0, auskunft), kRate);
            return 20.0 * std::log10((effektiv(k.data, 800.0, 900.0) + 1e-12) / effektiv(k.data, 300.0, 480.0));
        };
        const double ohne = pegel(0.0), viertel = pegel(0.25), halb = pegel(0.5), dreiviertel = pegel(0.75), ganz = pegel(1.0);
        MESSAGE("G3, 0,3 s nach dem Loslassen: ohne " << ohne << ", 0,25 " << viertel << ", 0,5 " << halb << ", 0,75 " << dreiviertel << ", ganz " << ganz << " dB");
        CHECK(ohne < viertel - 3.0);
        CHECK(viertel < halb - 3.0);
        CHECK(halb < dreiviertel - 3.0);
        CHECK(dreiviertel < ganz);
    }

    TEST_CASE("Loop Atem 34m-10f-2: ein Atemzeichen kuerzt die Note davor um seine Dauer (AZ1 a)")
    {
        // 120 BPM, ein Schritt 125 ms. Ohne Atemzeichen genau wie bisher
        Loop ohne = pedalLoop({Note{0, 4, 60}, Note{4, 4, 62}, Note{8, 8, 64}}, 2);
        const Pattern& m0 = ohne.pattern.front();
        for (std::size_t i = 0; i < 3; ++i) CHECK(heldMs(ohne, m0, 2, 0, i) == ohne.noteMs(m0.notes[i]));
        CHECK_FALSE(playsPerOccurrence(m0));

        // ein Zeichen an Schritt 4 (0,3 s): die Note 0 … 4 endet 300 ms vor ihm, die bei 4 bleibt
        Loop a = ohne;
        muster(a).timeLanes.breath = {{4.0, 0.3}};
        a.sanitize();
        CHECK(playsPerOccurrence(muster(a)));
        CHECK(heldMs(a, muster(a), 2, 0, 0) == 200);
        CHECK(heldMs(a, muster(a), 2, 0, 1) == 500);
        CHECK(heldMs(a, muster(a), 2, 1, 0) == 200);  // in jeder Wiederholung
        CHECK(toneInClip(a, muster(a), 2, 0, 0, false, 0).durationMs == 200);
        // die Note ueber ein Zeichen hinweg endet vor ihm (8 … 16, Zeichen bei 12 mit 0,25 s)
        muster(a).timeLanes.breath = {{12.0, 0.25}};
        a.sanitize();
        CHECK(heldMs(a, muster(a), 2, 0, 2) == 250);
        CHECK(heldMs(a, muster(a), 2, 0, 0) == 500);  // endet lange vor dem Atem: bleibt

        // ein Zeichen am Anfang des Musters gilt am Ende der vorigen Wiederholung und am Ende des Clips
        Loop anfang = pedalLoop({Note{12, 4, 60}}, 2);
        muster(anfang).timeLanes.breath = {{0.0, 0.3}};
        anfang.sanitize();
        CHECK(heldMs(anfang, muster(anfang), 2, 0, 0) == 200);
        CHECK(heldMs(anfang, muster(anfang), 2, 1, 0) == 200);

        // die Note klingt nur zum Teil in den Atem: sie endet 300 ms vor dem Zeichen (375 → 200)
        Loop teil = pedalLoop({Note{0, 3, 60}});
        muster(teil).timeLanes.breath = {{4.0, 0.3}};
        teil.sanitize();
        CHECK(heldMs(teil, muster(teil), 1, 0, 0) == 200);
        // kuerzer als der Atem: der Anschlag bleibt mit kAtemNoteMinMs
        Loop kurz = pedalLoop({Note{0, 1, 60}});
        muster(kurz).timeLanes.breath = {{1.0, 0.3}};
        kurz.sanitize();
        CHECK(heldMs(kurz, muster(kurz), 1, 0, 0) == kBreathNoteMinMs);

        // auch mit Pedal: gehalten, aber vor dem Atem zu Ende
        Loop pedal = pedalLoop({Note{0, 2, 60}});
        muster(pedal).timeLanes.from(ControlLane::Sustain) = alsStufe({{0.0, 1.0}, {10.0, 0.0}});
        muster(pedal).timeLanes.breath = {{8.0, 0.5}};
        pedal.sanitize();
        CHECK(heldMs(pedal, muster(pedal), 1, 0, 0) == 500);

        // Namen und Planung: jeder Klang, den die Planung nennt, steht in den Namen, die Dauer ist gekuerzt
        Loop plan = pedalLoop({Note{0, 4, 60}, Note{4, 4, 62}}, 2);
        muster(plan).timeLanes.breath = {{4.0, 0.3}};
        plan.sanitize();
        const Procedure ablauf = plane(plan, kRate);
        const QStringList namen = plan.soundNames();
        for (const QString& n : ablauf.soundNames) CHECK(namen.contains(n));
        for (const Voice& stimme : ablauf.voices)
        {
            CHECK(stimme.sound >= 0);
            CHECK(stimme.sound < ablauf.soundNames.size());
        }
        ToneSpec gekuerzt;
        bool gefunden = false;
        for (const QString& n : ablauf.soundNames)
            if (parseTone(n, gekuerzt) && gekuerzt.height == 60) gefunden = gekuerzt.durationMs == 200;
        CHECK(gefunden);
    }

    TEST_CASE("Loop Lunge 34m-10f-3: der Vorrat sinkt mit dem Fluss, fuellt sich an Luecke und Atemzeichen, leer endet der Ton (LV1 a)")
    {
        // ein Instrument, das 0,5 l/s mal dem Faktor der Spuren blaest
        InstrumentInfo a;
        a.flow = FlowInfo{std::make_shared<const lumi::core_models::FlowLaw>([](int, double, double f, double) { return 0.5 * f; }), {}};
        const std::vector<Note> vier = {Note{0, 4, 60}, Note{4, 4, 62}, Note{8, 4, 64}, Note{12, 4, 65}};  // je 500 ms, 0,25 l

        // aus: nichts; an ohne Fluss: nichts — Bit fuer Bit wie vorher
        Loop aus = pedalLoop(vier, 2);
        CHECK(lungsInClip(aus, muster(aus), aus.channels[0].clips[0], a).empty());
        CHECK_FALSE(playsPerOccurrence(muster(aus), a));
        Loop an = aus;
        muster(an).lungs = Lungs{true, 0.9};
        an.sanitize();
        CHECK(lungsInClip(an, muster(an), an.channels[0].clips[0], InstrumentInfo{}).empty());
        CHECK(playsPerOccurrence(muster(an), a));

        // 0,9 l: die vierte Note bekommt noch 0,15 l (300 ms); in der zweiten Wiederholung nach 200 ms Luecke kein Atem —
        // die erste Note stumm, vor der zweiten (700 ms Luecke) voll, dann reicht es
        const LoopClip& clip = an.channels[0].clips[0];
        CHECK(lungsInClip(an, muster(an), clip, a) == std::vector<int>{-1, -1, -1, 300, 0, -1, -1, -1});
        const std::vector<LungsState> st = lungsStatesInClip(an, muster(an), clip, a);
        REQUIRE(st.size() == 8);
        CHECK(st[0].previous == doctest::Approx(0.9));
        CHECK(st[0].after == doctest::Approx(0.65));
        CHECK(st[3].endMs == doctest::Approx(300.0));
        CHECK(st[3].after == doctest::Approx(0.0));
        CHECK(st[4].endMs == 0.0);
        CHECK(st[5].previous == doctest::Approx(0.9));
        // der Ton: gekuerzt, stumm
        const std::vector<int> lunge = lungsInClip(an, muster(an), clip, a);
        CHECK(toneInClip(an, muster(an), 2, 0, 3, a, {}, 0, 0, &lunge).durationMs == 300);
        CHECK(toneInClip(an, muster(an), 2, 1, 0, a, {}, 0, 0, &lunge).durationMs == 0);
        CHECK(toneInClip(an, muster(an), 2, 0, 0, a, {}, 0, 0, &lunge).durationMs == 500);
        // die Planung laesst den stummen Ton weg, Namen und Planung stimmen ueberein
        const InstrumentLookup von = [&](const QString&) { return a; };
        const Procedure ablauf = plane(an, kRate, von);
        std::size_t schlaege = 0;
        for (const Voice& s : ablauf.voices)
        {
            CHECK(s.sound >= 0);
            schlaege += s.strikes.size();
        }
        CHECK(schlaege == 7);
        const QStringList namen = an.soundNames(von);
        for (const QString& n : ablauf.soundNames) CHECK(namen.contains(n));

        // ein Atemzeichen fuellt auch ohne lange Luecke (0,6 l, Zeichen bei 8 mit 0,1 s)
        Loop zeichen = pedalLoop(vier, 1);
        muster(zeichen).lungs = Lungs{true, 0.6};
        muster(zeichen).timeLanes.breath = {{8.0, 0.1}};
        zeichen.sanitize();
        CHECK(lungsInClip(zeichen, muster(zeichen), zeichen.channels[0].clips[0], a) == std::vector<int>{-1, -1, -1, -1});
        // ohne das Zeichen: die dritte Note nach 200 ms leer, vor der vierten 300 ms Luecke — voll
        muster(zeichen).timeLanes.breath.clear();
        zeichen.sanitize();
        CHECK(lungsInClip(zeichen, muster(zeichen), zeichen.channels[0].clips[0], a) == std::vector<int>{-1, -1, 200, -1});

        // der Faktor: Expression 0,6 blaest 0,3 l/s — mit 0,5 l haelt der Vorrat bis 167 ms in die vierte Note
        Loop leise = pedalLoop(vier, 1);
        muster(leise).lungs = Lungs{true, 0.5};
        muster(leise).timeLanes.from(ControlLane::Expression) = {{0.0, 0.6}};
        leise.sanitize();
        CHECK(lungsInClip(leise, muster(leise), leise.channels[0].clips[0], a) == std::vector<int>{-1, -1, -1, 167});
    }

    TEST_CASE("Loop Atem 34m-10f-4: Breathe from notes — an Luecken ohne Wirkung, in Phrasen nach der laengsten Note (AZ2 a, AZ3 a)")
    {
        InstrumentInfo a;
        a.flow = FlowInfo{std::make_shared<const lumi::core_models::FlowLaw>([](int, double, double f, double) { return 0.5 * f; }), {}};
        const auto setze = [](Loop& loop, std::vector<Note> noten, int mal, double vorrat) {
            loop = pedalLoop(std::move(noten), mal);
            muster(loop).lungs = Lungs{false, vorrat};  // aus: der Befehl rechnet trotzdem mit Lunge
            loop.sanitize();
        };

        // Luecken von 500 ms vor der zweiten Note und bis zum Ende des Clips: zwei Zeichen, kein Ton aendert sich
        Loop luecken;
        setze(luecken, {Note{0, 4, 60}, Note{8, 4, 62}}, 2, 4.0);
        const BreathPrefill l = breathFromNotes(luecken, QStringLiteral("P"), a);
        CHECK(l.atGaps == 2);
        CHECK(l.inPhrases == 0);
        REQUIRE(l.breath.size() == 2);
        CHECK(l.breath[0].position == 0.0);
        CHECK(l.breath[1].position == 8.0);
        Loop mit = luecken;
        muster(mit).timeLanes.breath = l.breath;
        mit.sanitize();
        for (int r = 0; r < 2; ++r)
            for (std::size_t i = 0; i < 2; ++i) CHECK(heldMs(mit, muster(mit), 2, r, i) == heldMs(luecken, muster(luecken), 2, r, i));

        // eine Phrase von 2 s (1,0 l) bei 0,9 l: nach der laengsten Note in der zweiten Haelfte — der ersten, 1 s lang (AZ2 a);
        // so spaet wie moeglich waere vor der letzten (Schritt 12)
        Loop phrase;
        setze(phrase, {Note{0, 8, 60}, Note{8, 2, 62}, Note{10, 2, 64}, Note{12, 4, 65}}, 1, 0.9);
        const BreathPrefill p = breathFromNotes(phrase, QStringLiteral("P"), a);
        CHECK(p.atGaps == 0);
        CHECK(p.inPhrases == 1);
        REQUIRE(p.breath.size() == 1);
        CHECK(p.breath[0].position == 8.0);
        CHECK(p.breath[0].duration == kDefaultBreathDurationS);
        // danach reicht der Vorrat: kein Ton endet leer
        Loop geheilt = phrase;
        muster(geheilt).timeLanes.breath = p.breath;
        muster(geheilt).lungs.an = true;
        geheilt.sanitize();
        for (const int e : lungsInClip(geheilt, muster(geheilt), geheilt.channels[0].clips[0], a)) CHECK(e < 0);

        // nur wenn die Haelfte verbraucht ist: bei kurzen Noten am Anfang die laengste danach
        Loop spaet;
        setze(spaet, {Note{0, 4, 60}, Note{4, 2, 62}, Note{6, 6, 64}, Note{12, 4, 65}}, 1, 0.9);
        const BreathPrefill s = breathFromNotes(spaet, QStringLiteral("P"), a);
        REQUIRE(s.breath.size() == 1);
        CHECK(s.breath[0].position == 12.0);

        // eine Note, die allein mehr braucht als der volle Vorrat: kein Zeichen hilft
        Loop lang;
        setze(lang, {Note{0, 16, 60}}, 1, 0.9);
        const BreathPrefill o = breathFromNotes(lang, QStringLiteral("P"), a);
        CHECK(o.withoutRemedy == 1);
        CHECK(o.inPhrases == 0);

        // ein Instrument, das nicht atmet: nichts; vorhandene Zeichen bleiben
        Loop fremd;
        setze(fremd, {Note{0, 4, 60}, Note{8, 4, 62}}, 1, 4.0);
        muster(fremd).timeLanes.breath = {{4.0, 0.2}};
        fremd.sanitize();
        const BreathPrefill f = breathFromNotes(fremd, QStringLiteral("P"), InstrumentInfo{});
        CHECK(f.atGaps + f.inPhrases == 0);
        CHECK(f.breath == muster(fremd).timeLanes.breath);
    }

    TEST_CASE("Loop Atem 34m-10f-2: Datei, Richten, Wiederholen und Raster nehmen die Atemzeichen mit")
    {
        Loop alt = pedalLoop({Note{0, 4, 60}, Note{4, 4, 62}});
        // richten: hinter dem Ende weg, je Stelle eines (das spaetere), die Dauer in ihren Grenzen
        muster(alt).timeLanes.breath = {{4.0, 9.0}, {16.0, 0.3}, {2.0, 0.3}, {2.0, 0.01}};
        alt.sanitize();
        REQUIRE(muster(alt).timeLanes.breath.size() == 2);
        CHECK(muster(alt).timeLanes.breath[0].position == 2.0);
        CHECK(muster(alt).timeLanes.breath[0].duration == kBreathDurationMinS);
        CHECK(muster(alt).timeLanes.breath[1].position == 4.0);
        CHECK(muster(alt).timeLanes.breath[1].duration == kBreathDurationMaxS);
        CHECK_FALSE(muster(alt).timeLanes.empty());

        // die Datei: `breaths` in `lanes`, immer geschrieben, hin und zurueck gleich
        muster(alt).timeLanes.breath = {{4.0, 0.3}};
        alt.sanitize();
        const QJsonObject json = alsJson(alt);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
        Loop neu;
        REQUIRE(fromJson(json, neu));
        CHECK(neu.pattern.front().timeLanes.breath == muster(alt).timeLanes.breath);
        const QJsonObject leer = alsJson(pedalLoop({Note{0, 4, 60}}));
        const QJsonObject spuren = leer.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("lanes")).toObject();
        CHECK(spuren.contains(QStringLiteral("breaths")));
        CHECK(spuren.value(QStringLiteral("breaths")).toArray().isEmpty());
        // 34m-10f-3: die Lunge, immer geschrieben, hin und zurueck gleich, in ihren Grenzen
        const QJsonObject lungeLeer = leer.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("lungs")).toObject();
        CHECK(lungeLeer.value(QStringLiteral("on")).toBool(true) == false);
        CHECK(lungeLeer.value(QStringLiteral("capacity")).toDouble() == kLungsDefaultL);
        Loop mitLunge = alt;
        muster(mitLunge).lungs = Lungs{true, 3.2};
        mitLunge.sanitize();
        Loop gelesen;
        REQUIRE(fromJson(alsJson(mitLunge), gelesen));
        CHECK(gelesen.pattern.front().lungs == Lungs{true, 3.2});
        muster(mitLunge).lungs.airSupplyL = 99.0;
        mitLunge.sanitize();
        CHECK(muster(mitLunge).lungs.airSupplyL == kLungsMaxL);

        // Verlaengern mit Wiederholen: das Zeichen wiederholt sich mit den Noten
        Loop lang = alt;
        REQUIRE(setPatternBars(lang, QStringLiteral("P"), 2, true));
        REQUIRE(muster(lang).timeLanes.breath.size() == 2);
        CHECK(muster(lang).timeLanes.breath[1].position == 20.0);
        // ein anderes Raster: das Zeichen bleibt an derselben Stelle im Schlag (4 Schritte je Schlag → 2)
        Loop raster = alt;
        REQUIRE(setGrid(raster, 4, 2));
        REQUIRE(muster(raster).timeLanes.breath.size() == 1);
        CHECK(muster(raster).timeLanes.breath[0].position == 2.0);
        CHECK(muster(raster).timeLanes.breath[0].duration == 0.3);
    }
}
