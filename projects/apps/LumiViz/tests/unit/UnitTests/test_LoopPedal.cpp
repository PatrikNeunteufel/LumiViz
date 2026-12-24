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
Loop pedalLoop(std::vector<Note> notes, int times = 1)
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("P");
    m.art = PatternKind::Instrument;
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

/// SPT-1: ein Pedal als Stufe gedacht (ein Wert gilt bis zum naechsten) — seit Fassung 19 als Linie mit
/// Spruengen geschrieben, wie eine aeltere Datei beim Lesen umgestellt wird.
std::vector<LanePoint> asStep(std::vector<LanePoint> points)
{
    stepToLine(points);
    return points;
}

double to(const Loop& loop, int round, std::size_t note)
{
    return heldUntil(loop, loop.pattern.front(), loop.channels.front().clips.front().repeats, round, note);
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

/// Der Effektivwert links zwischen zwei Stellen in ms.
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
        // ohne Pedal: das Ende der Note
        Loop loop = pedalLoop({Note{0, 4, 60}, Note{14, 2, 64}}, 2);
        CHECK_FALSE(hasPedal(pattern(loop)));
        CHECK(to(loop, 0, 0) == 4.0);

        // gedrueckt bei 2, los bei 10: die Note (Ende 4) haelt bis 10
        pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 1.0}, {10.0, 0.0}});
        CHECK(hasPedal(pattern(loop)));
        CHECK(to(loop, 0, 0) == 10.0);
        CHECK(to(loop, 1, 0) == 26.0);  // in der zweiten Wiederholung genauso

        // nie losgelassen, aber kein Punkt am Anfang: an der Naht ist es oben (SK5 a)
        pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 1.0}});
        CHECK(to(loop, 0, 1) == 16.0);
        // ein gedrueckter Punkt am Anfang: die Note haelt ueber die Naht, bis derselbe Ton neu anschlaegt
        pattern(loop).timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}};
        CHECK(to(loop, 0, 1) == 30.0);  // die 64 schlaegt bei 16 + 14 wieder an
        CHECK(to(loop, 0, 0) == 16.0);  // die 60 schlaegt bei 16 wieder an
        // am letzten Ende des Clips wird es losgelassen
        CHECK(to(loop, 1, 1) == 32.0);
        CHECK(to(loop, 1, 0) == 32.0);

        // die Schwelle an einer Synth-Schicht (SK6 a): 0,4 haelt nicht, 0,5 haelt
        pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 0.4}, {10.0, 0.0}});
        CHECK(to(loop, 0, 0) == 4.0);
        pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 0.5}, {10.0, 0.0}});
        CHECK(to(loop, 0, 0) == 10.0);

        // losgelassen genau am Ende der Note: nicht gehalten
        pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 1.0}, {4.0, 0.0}});
        CHECK(to(loop, 0, 0) == 4.0);
    }

    TEST_CASE("Loop pedal 28b: Sostenuto catches only what sounds when it is pressed")
    {
        // A klingt beim Treten (2), D schlaegt im selben Moment an, C erst danach
        Loop loop = pedalLoop({Note{0, 4, 60}, Note{2, 2, 72}, Note{3, 2, 67}});
        pattern(loop).timeLanes.from(ControlLane::Sostenuto) = asStep({{2.0, 1.0}, {12.0, 0.0}});
        loop.sanitize();
        // nach `richte` nach Schritt, dann Tonhoehe sortiert: 60 (0), 72 (2), 67 (3)
        REQUIRE(pattern(loop).notes[1].height == 72);
        CHECK(to(loop, 0, 0) == 12.0);
        CHECK(to(loop, 0, 1) == 12.0);
        CHECK(to(loop, 0, 2) == 5.0);
        // Sustain und Sostenuto zusammen: das laengere Halten gilt
        pattern(loop).timeLanes.from(ControlLane::Sustain) = asStep({{4.5, 1.0}, {14.0, 0.0}});
        CHECK(to(loop, 0, 2) == 14.0);
        CHECK(to(loop, 0, 0) == 12.0);  // endet bei 4, Sustain kommt erst bei 4,5
    }

    TEST_CASE("Loop pedal 28b: names and planning — without a pedal as before; with a pedal per occurrence")
    {
        Loop without = pedalLoop({Note{0, 4, 60}}, 2);
        CHECK(without.soundNames() == QStringList{toneSound(QStringLiteral("probe"), 60, without.noteMs(without.pattern.front().notes.front()))});
        CHECK(heldMs(without, without.pattern.front(), 2, 0, 0) == 500);

        Loop with = without;
        pattern(with).timeLanes.from(ControlLane::Sustain) = asStep({{0.0, 1.0}, {8.0, 0.0}});
        with.sanitize();
        // 0 bis 8 Schritte = 1000 ms; in beiden Wiederholungen dasselbe, also ein Name
        CHECK(heldMs(with, with.pattern.front(), 2, 0, 0) == 1000);
        CHECK(with.soundNames() == QStringList{toneSound(QStringLiteral("probe"), 60, 1000)});

        // die Planung findet jeden Klang, den die Namen nennen — eine Note ab Schritt 2, das Pedal
        // immer gedrueckt: in der ersten Wiederholung bis zum neuen Anschlag (16 Schritte), in der
        // zweiten bis zum Ende des Clips (14) — zwei Dauern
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
        // eine Note von 4 Schritten (500 ms), das Pedal bis Schritt 12 (1500 ms)
        Loop without = pedalLoop({Note{0, 4, 69}});
        Loop with = without;
        pattern(with).timeLanes.from(ControlLane::Sustain) = asStep({{0.0, 1.0}, {12.0, 0.0}});
        with.sanitize();
        const std::vector<float> dry = computeLoop(without);
        const std::vector<float> held = computeLoop(with);
        // vor dem Ende der Note gleich (derselbe Ton, nur laenger gehalten)
        const double front = effective(dry, 100.0, 400.0);
        REQUIRE(front > 0.0);
        CHECK(effective(held, 100.0, 400.0) == doctest::Approx(front).epsilon(0.01));
        // zwischen dem Ende des Ausklangs (500 + 50 ms) und dem Loslassen
        const double still = effective(dry, 700.0, 1400.0);
        const double isPlaying = effective(held, 700.0, 1400.0);
        MESSAGE("RMS value: front " << front << ", 700 to 1400 ms without pedal " << still << ", with " << isPlaying);
        CHECK(still < 0.01 * front);
        CHECK(isPlaying > 0.5 * front);
        // nach dem Loslassen (1500 ms) und dem Ausklang still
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
        CHECK(held.part == TonePart::Following);  // die Saite und was ihr folgt
        CHECK(held.durationMs == loop.noteMs(pattern(loop).notes[0]));
        REQUIRE(held.extra.size() == 1);
        CHECK(held.extra[0].part == TonePart::Own);
        CHECK(held.extra[0].durationMs == 875);  // 7 Schritte zu 125 ms
        CHECK(held.extra[0].endMs == 0);     // keine Saite daempft sie
        const PlannedTone& free = tones[0][0][1];  // endet bei 10, das Pedal ist oben
        CHECK(free.part == TonePart::All);
        CHECK(free.extra.empty());

        // die Namen und die Planung passen zusammen
        const QStringList names = loop.soundNames(strings);
        CHECK(names.contains(toneSound(held.extra[0])));
        const Procedure procedure = plane(loop, kRate, strings);
        for (const Voice& voice : procedure.voices) CHECK(voice.sound >= 0);
    }

    TEST_CASE("Loop pedal SPT-1: the pedal as a line — a ramp switches where it crosses the threshold and a jump at once")
    {
        // eine Note bis Schritt 3; das Pedal faellt von 1 (Schritt 0) auf 0 (Schritt 8): unter 0,5 ab Schritt 4 (SK6 a)
        Loop ramp = pedalLoop({Note{0, 3, 60}});
        pattern(ramp).timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}, {8.0, 0.0}};
        ramp.sanitize();
        CHECK(to(ramp, 0, 0) == doctest::Approx(4.0));

        // steigt die Rampe erst ab Schritt 4 bis 12 an, kreuzt sie bei 8 — die Note (Ende 3) faellt vorher, kein Halten
        Loop late = pedalLoop({Note{0, 3, 60}});
        pattern(late).timeLanes.from(ControlLane::Sustain) = {{4.0, 0.0}, {12.0, 1.0}};
        late.sanitize();
        CHECK(to(late, 0, 0) == doctest::Approx(3.0));

        // ein Sprung: an Schritt 6 von 1 auf 0 — gehalten bis genau dort
        Loop jump = pedalLoop({Note{0, 3, 60}});
        pattern(jump).timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}, {6.0, 1.0}, {6.0, 0.0}};
        jump.sanitize();
        CHECK(to(jump, 0, 0) == doctest::Approx(6.0));

        // vor dem ersten Punkt die Vorgabe (oben, SV1 a): ein erster Punkt bei 2 mit 1 haelt die Note bis 3 nicht
        // ueber ihr Ende hinaus, wohl aber eine, die bei 2 noch klingt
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
        // keine eigene Spur im Editor
        CHECK(info.lines.empty());
        CHECK(std::none_of(info.switches.begin(), info.switches.end(), [](const CoreSwitch& k) { return k.name == QStringLiteral("damper"); }));
        InstrumentInfo previous = info;  // wie vor S306: das Pedal schaltet nur
        previous.damper.reset();
        const auto names = [](const Loop& loop, const InstrumentInfo& a) { return loop.soundNames([a](const QString&) { return a; }); };

        // eine Spur mit 0 und 1: dieselben Namen und dieselben Strecken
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

        // 0,5 ab Schritt 2 bis 14: die Note (Ende 4) wird bei 500 ms losgelassen und traegt den Verlauf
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
        // das Pedal kommt erst, wenn die gedaempfte Taste still ist: wie bisher
        Loop late = pedalLoop({Note{0, 1, 84}});
        pattern(late).timeLanes.from(ControlLane::Sustain) = asStep({{12.0, 0.5}});
        late.sanitize();
        CHECK(toneInClip(late, pattern(late), 1, 0, 0, info).switchContour.empty());
        // eine Taste ohne Daempfer: wie bisher
        Loop high = pedalLoop({Note{0, 4, 96}});
        pattern(high).timeLanes.from(ControlLane::Sustain) = asStep({{2.0, 0.5}, {14.0, 0.0}});
        high.sanitize();
        CHECK(names(high, info) == names(high, previous));

        // derselbe Ton schlaegt neu an: dort liegt der Daempfer ganz an; Sostenuto haelt die Taste
        Loop fresh = pedalLoop({Note{0, 4, 60}, Note{8, 2, 60}});
        pattern(fresh).timeLanes.from(ControlLane::Sustain) = asStep({{0.0, 0.75}});
        fresh.sanitize();
        CHECK(damperContour(fresh, pattern(fresh), 1, 0, 0, *info.damper) == std::vector<SwitchPoint>{{500, 0.75}, {1000, 0.0}});
        pattern(fresh).timeLanes.from(ControlLane::Sostenuto) = asStep({{2.0, 1.0}, {6.0, 0.0}});
        fresh.sanitize();
        CHECK(damperContour(fresh, pattern(fresh), 1, 0, 0, *info.damper) == std::vector<SwitchPoint>{{750, 0.75}, {1000, 0.0}});

        // eine Rampe von 1 auf 0 zwischen Schritt 4 und 12 gibt Stufen, wo sie eine halbe kreuzt (62,5 ms je Stufe)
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

        // neben einer Synth-Schicht haelt das Pedal sie weiter ab der Schwelle (SK6 a), der Kern laesst die Taste frueher los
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
        // 120 BPM, ein Schritt 125 ms. Ohne Atemzeichen genau wie bisher
        Loop without = pedalLoop({Note{0, 4, 60}, Note{4, 4, 62}, Note{8, 8, 64}}, 2);
        const Pattern& m0 = without.pattern.front();
        for (std::size_t i = 0; i < 3; ++i) CHECK(heldMs(without, m0, 2, 0, i) == without.noteMs(m0.notes[i]));
        CHECK_FALSE(playsPerOccurrence(m0));

        // ein Zeichen an Schritt 4 (0,3 s): die Note 0 … 4 endet 300 ms vor ihm, die bei 4 bleibt
        Loop a = without;
        pattern(a).timeLanes.breath = {{4.0, 0.3}};
        a.sanitize();
        CHECK(playsPerOccurrence(pattern(a)));
        CHECK(heldMs(a, pattern(a), 2, 0, 0) == 200);
        CHECK(heldMs(a, pattern(a), 2, 0, 1) == 500);
        CHECK(heldMs(a, pattern(a), 2, 1, 0) == 200);  // in jeder Wiederholung
        CHECK(toneInClip(a, pattern(a), 2, 0, 0, false, 0).durationMs == 200);
        // die Note ueber ein Zeichen hinweg endet vor ihm (8 … 16, Zeichen bei 12 mit 0,25 s)
        pattern(a).timeLanes.breath = {{12.0, 0.25}};
        a.sanitize();
        CHECK(heldMs(a, pattern(a), 2, 0, 2) == 250);
        CHECK(heldMs(a, pattern(a), 2, 0, 0) == 500);  // endet lange vor dem Atem: bleibt

        // ein Zeichen am Anfang des Musters gilt am Ende der vorigen Wiederholung und am Ende des Clips
        Loop start = pedalLoop({Note{12, 4, 60}}, 2);
        pattern(start).timeLanes.breath = {{0.0, 0.3}};
        start.sanitize();
        CHECK(heldMs(start, pattern(start), 2, 0, 0) == 200);
        CHECK(heldMs(start, pattern(start), 2, 1, 0) == 200);

        // die Note klingt nur zum Teil in den Atem: sie endet 300 ms vor dem Zeichen (375 → 200)
        Loop part = pedalLoop({Note{0, 3, 60}});
        pattern(part).timeLanes.breath = {{4.0, 0.3}};
        part.sanitize();
        CHECK(heldMs(part, pattern(part), 1, 0, 0) == 200);
        // kuerzer als der Atem: der Anschlag bleibt mit kAtemNoteMinMs
        Loop brief = pedalLoop({Note{0, 1, 60}});
        pattern(brief).timeLanes.breath = {{1.0, 0.3}};
        brief.sanitize();
        CHECK(heldMs(brief, pattern(brief), 1, 0, 0) == kBreathNoteMinMs);

        // auch mit Pedal: gehalten, aber vor dem Atem zu Ende
        Loop pedal = pedalLoop({Note{0, 2, 60}});
        pattern(pedal).timeLanes.from(ControlLane::Sustain) = asStep({{0.0, 1.0}, {10.0, 0.0}});
        pattern(pedal).timeLanes.breath = {{8.0, 0.5}};
        pedal.sanitize();
        CHECK(heldMs(pedal, pattern(pedal), 1, 0, 0) == 500);

        // Namen und Planung: jeder Klang, den die Planung nennt, steht in den Namen, die Dauer ist gekuerzt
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
        // ein Instrument, das 0,5 l/s mal dem Faktor der Spuren blaest
        InstrumentInfo a;
        a.flow = FlowInfo{std::make_shared<const lumi::core_models::FlowLaw>([](int, double, double f, double) { return 0.5 * f; }), {}};
        const std::vector<Note> four = {Note{0, 4, 60}, Note{4, 4, 62}, Note{8, 4, 64}, Note{12, 4, 65}};  // je 500 ms, 0,25 l

        // aus: nichts; an ohne Fluss: nichts — Bit fuer Bit wie vorher
        Loop out = pedalLoop(four, 2);
        CHECK(lungsInClip(out, pattern(out), out.channels[0].clips[0], a).empty());
        CHECK_FALSE(playsPerOccurrence(pattern(out), a));
        Loop an = out;
        pattern(an).lungs = Lungs{true, 0.9};
        an.sanitize();
        CHECK(lungsInClip(an, pattern(an), an.channels[0].clips[0], InstrumentInfo{}).empty());
        CHECK(playsPerOccurrence(pattern(an), a));

        // 0,9 l: die vierte Note bekommt noch 0,15 l (300 ms); in der zweiten Wiederholung nach 200 ms Luecke kein Atem —
        // die erste Note stumm, vor der zweiten (700 ms Luecke) voll, dann reicht es
        const LoopClip& clip = an.channels[0].clips[0];
        CHECK(lungsInClip(an, pattern(an), clip, a) == std::vector<int>{-1, -1, -1, 300, 0, -1, -1, -1});
        const std::vector<LungsState> st = lungsStatesInClip(an, pattern(an), clip, a);
        REQUIRE(st.size() == 8);
        CHECK(st[0].previous == doctest::Approx(0.9));
        CHECK(st[0].after == doctest::Approx(0.65));
        CHECK(st[3].endMs == doctest::Approx(300.0));
        CHECK(st[3].after == doctest::Approx(0.0));
        CHECK(st[4].endMs == 0.0);
        CHECK(st[5].previous == doctest::Approx(0.9));
        // der Ton: gekuerzt, stumm
        const std::vector<int> lungs = lungsInClip(an, pattern(an), clip, a);
        CHECK(toneInClip(an, pattern(an), 2, 0, 3, a, {}, 0, 0, &lungs).durationMs == 300);
        CHECK(toneInClip(an, pattern(an), 2, 1, 0, a, {}, 0, 0, &lungs).durationMs == 0);
        CHECK(toneInClip(an, pattern(an), 2, 0, 0, a, {}, 0, 0, &lungs).durationMs == 500);
        // die Planung laesst den stummen Ton weg, Namen und Planung stimmen ueberein
        const InstrumentLookup from = [&](const QString&) { return a; };
        const Procedure procedure = plane(an, kRate, from);
        std::size_t beats = 0;
        for (const Voice& s : procedure.voices)
        {
            CHECK(s.sound >= 0);
            beats += s.strikes.size();
        }
        CHECK(beats == 7);
        const QStringList names = an.soundNames(from);
        for (const QString& n : procedure.soundNames) CHECK(names.contains(n));

        // ein Atemzeichen fuellt auch ohne lange Luecke (0,6 l, Zeichen bei 8 mit 0,1 s)
        Loop character = pedalLoop(four, 1);
        pattern(character).lungs = Lungs{true, 0.6};
        pattern(character).timeLanes.breath = {{8.0, 0.1}};
        character.sanitize();
        CHECK(lungsInClip(character, pattern(character), character.channels[0].clips[0], a) == std::vector<int>{-1, -1, -1, -1});
        // ohne das Zeichen: die dritte Note nach 200 ms leer, vor der vierten 300 ms Luecke — voll
        pattern(character).timeLanes.breath.clear();
        character.sanitize();
        CHECK(lungsInClip(character, pattern(character), character.channels[0].clips[0], a) == std::vector<int>{-1, -1, 200, -1});

        // der Faktor: Expression 0,6 blaest 0,3 l/s — mit 0,5 l haelt der Vorrat bis 167 ms in die vierte Note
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
            pattern(loop).lungs = Lungs{false, airSupply};  // aus: der Befehl rechnet trotzdem mit Lunge
            loop.sanitize();
        };

        // Luecken von 500 ms vor der zweiten Note und bis zum Ende des Clips: zwei Zeichen, kein Ton aendert sich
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

        // eine Phrase von 2 s (1,0 l) bei 0,9 l: nach der laengsten Note in der zweiten Haelfte — der ersten, 1 s lang (AZ2 a);
        // so spaet wie moeglich waere vor der letzten (Schritt 12)
        Loop phrase;
        set(phrase, {Note{0, 8, 60}, Note{8, 2, 62}, Note{10, 2, 64}, Note{12, 4, 65}}, 1, 0.9);
        const BreathPrefill p = breathFromNotes(phrase, QStringLiteral("P"), a);
        CHECK(p.atGaps == 0);
        CHECK(p.inPhrases == 1);
        REQUIRE(p.breath.size() == 1);
        CHECK(p.breath[0].position == 8.0);
        CHECK(p.breath[0].duration == kDefaultBreathDurationS);
        // danach reicht der Vorrat: kein Ton endet leer
        Loop healed = phrase;
        pattern(healed).timeLanes.breath = p.breath;
        pattern(healed).lungs.an = true;
        healed.sanitize();
        for (const int e : lungsInClip(healed, pattern(healed), healed.channels[0].clips[0], a)) CHECK(e < 0);

        // nur wenn die Haelfte verbraucht ist: bei kurzen Noten am Anfang die laengste danach
        Loop late;
        set(late, {Note{0, 4, 60}, Note{4, 2, 62}, Note{6, 6, 64}, Note{12, 4, 65}}, 1, 0.9);
        const BreathPrefill s = breathFromNotes(late, QStringLiteral("P"), a);
        REQUIRE(s.breath.size() == 1);
        CHECK(s.breath[0].position == 12.0);

        // eine Note, die allein mehr braucht als der volle Vorrat: kein Zeichen hilft
        Loop longLength;
        set(longLength, {Note{0, 16, 60}}, 1, 0.9);
        const BreathPrefill o = breathFromNotes(longLength, QStringLiteral("P"), a);
        CHECK(o.withoutRemedy == 1);
        CHECK(o.inPhrases == 0);

        // ein Instrument, das nicht atmet: nichts; vorhandene Zeichen bleiben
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
        // richten: hinter dem Ende weg, je Stelle eines (das spaetere), die Dauer in ihren Grenzen
        pattern(old).timeLanes.breath = {{4.0, 9.0}, {16.0, 0.3}, {2.0, 0.3}, {2.0, 0.01}};
        old.sanitize();
        REQUIRE(pattern(old).timeLanes.breath.size() == 2);
        CHECK(pattern(old).timeLanes.breath[0].position == 2.0);
        CHECK(pattern(old).timeLanes.breath[0].duration == kBreathDurationMinS);
        CHECK(pattern(old).timeLanes.breath[1].position == 4.0);
        CHECK(pattern(old).timeLanes.breath[1].duration == kBreathDurationMaxS);
        CHECK_FALSE(pattern(old).timeLanes.empty());

        // die Datei: `breaths` in `lanes`, immer geschrieben, hin und zurueck gleich
        pattern(old).timeLanes.breath = {{4.0, 0.3}};
        old.sanitize();
        const QJsonObject json = alsJson(old);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
        Loop fresh;
        REQUIRE(fromJson(json, fresh));
        CHECK(fresh.pattern.front().timeLanes.breath == pattern(old).timeLanes.breath);
        const QJsonObject empty = alsJson(pedalLoop({Note{0, 4, 60}}));
        const QJsonObject lanes = empty.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("lanes")).toObject();
        CHECK(lanes.contains(QStringLiteral("breaths")));
        CHECK(lanes.value(QStringLiteral("breaths")).toArray().isEmpty());
        // 34m-10f-3: die Lunge, immer geschrieben, hin und zurueck gleich, in ihren Grenzen
        const QJsonObject lungsEmpty = empty.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("lungs")).toObject();
        CHECK(lungsEmpty.value(QStringLiteral("on")).toBool(true) == false);
        CHECK(lungsEmpty.value(QStringLiteral("capacity")).toDouble() == kLungsDefaultL);
        Loop withLungs = old;
        pattern(withLungs).lungs = Lungs{true, 3.2};
        withLungs.sanitize();
        Loop loaded;
        REQUIRE(fromJson(alsJson(withLungs), loaded));
        CHECK(loaded.pattern.front().lungs == Lungs{true, 3.2});
        pattern(withLungs).lungs.airSupplyL = 99.0;
        withLungs.sanitize();
        CHECK(pattern(withLungs).lungs.airSupplyL == kLungsMaxL);

        // Verlaengern mit Wiederholen: das Zeichen wiederholt sich mit den Noten
        Loop longLength = old;
        REQUIRE(setPatternBars(longLength, QStringLiteral("P"), 2, true));
        REQUIRE(pattern(longLength).timeLanes.breath.size() == 2);
        CHECK(pattern(longLength).timeLanes.breath[1].position == 20.0);
        // ein anderes Raster: das Zeichen bleibt an derselben Stelle im Schlag (4 Schritte je Schlag → 2)
        Loop grid = old;
        REQUIRE(setGrid(grid, 4, 2));
        REQUIRE(pattern(grid).timeLanes.breath.size() == 1);
        CHECK(pattern(grid).timeLanes.breath[0].position == 2.0);
        CHECK(pattern(grid).timeLanes.breath[0].duration == 0.3);
    }
}
