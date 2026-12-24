/**
 * @file test_LoopAufnahmeUhr.cpp
 * @brief Loop, Stufe 15k-1: Aufnahme an der Wiedergabe — Uhr, Latenz, Take, Fenster
 *        (docs/audio/Loop_Konzept.md §4p; Entscheide Patrik WV10-1 a, WR1 a, Skizze SK15k-1 a)
 *
 * - `uhrVersatz`: der Median ueber die Bloecke, an denen die Uhr lief.
 * - `messeLatenz` an einer gerechneten Aufnahme mit bekannter Latenz; zu wenige Klicks: keine.
 * - `schneideTake`: der Take sitzt an seiner Stelle, was vor der Aufnahme laege, ist still.
 * - `aufnahmeFassung`: Einzaehlen vor Takt 0 rueckt die Clips, der Klick als eigener Kanal.
 * - Die Latenz je Paar aus Eingang und Ausgang wird gemerkt.
 * - Das Fenster *Measure latency* und der Modus fuer Wave-Clips im Fenster *Record sample*,
 *   gegen eine Engine aus Pappe, die ein ideales Geraet spielt: was gespielt wird, kommt nach
 *   genau L Abtastwerten zurueck — gemessen wird L, der Take sitzt genau im Takt.
 * - Das Loop-Panel: *Record wave clip...* und *Record...* oeffnen das Fenster, *Keep take*
 *   legt den Clip an oder ersetzt die Datei des Musters.
 *
 * Ohne Ton und ohne gezeigtes Fenster.
 */

#include <doctest.h>

#include "FakeRecording.hpp"
#include "loop/RecordingWindow.hpp"
#include "loop/RecordingClock.hpp"
#include "loop/LatencyWindow.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/Sample.hpp"
#include "loop/BarRuler.hpp"
#include "services/ServiceContainer.hpp"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QLabel>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

using namespace lumi::loop;
using Marke = IAudioEngine::RecordClockMark;

namespace
{

struct Anwendung
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

struct EigeneEinstellungen
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    EigeneEinstellungen()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopAufnahmeUhr"));
        QSettings().clear();
    }
    ~EigeneEinstellungen()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

constexpr int kRate = 48000;
constexpr int kBlock = 480;

/// 120 BPM, 4/4, vier Schritte je Schlag: ein Takt = 2 s = 96 000 Abtastwerte bei 48 kHz.
Loop vierTakte()
{
    Loop loop;
    Pattern d;
    d.name = QStringLiteral("D");
    d.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    loop.pattern = {d};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("D"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_SUITE("LoopAufnahmeUhr")
{
    TEST_CASE("Loop Aufnahme 15k-1: Uhr, Latenz, Take, Fassung")
    {
        SUBCASE("uhrVersatz: der Median, nur waehrend die Uhr lief")
        {
            const std::vector<Marke> marken{{480, 0},     {960, 0},      // vor der Wiedergabe: steht still
                                            {1440, 1940}, {1920, 2420}, {2400, 2905}, {2880, 3380}, {3360, 3860}};
            CHECK(clockOffset(marken) == 500);
            CHECK_FALSE(clockOffset({}).has_value());
            CHECK_FALSE(clockOffset({{480, 7}, {960, 7}}).has_value());
        }
        SUBCASE("messeLatenz: die Klicks mit 37,5 ms Latenz wiedergefunden")
        {
            const std::int64_t versatz = 1000;
            const std::int64_t latenz = 1800;  // 37,5 ms
            const std::vector<std::int64_t> klicks = clickPositions(kRate);
            const auto n = static_cast<std::size_t>(measurementFrames(kRate));
            std::vector<float> aufnahme(2 * n, 0.0f);
            for (std::size_t k = 0; k < n; ++k)
            {
                // ein wenig Rauschen und jeder Klick, wo er ankommt: k = Klick − versatz + latenz
                float wert = (k % 7 == 0) ? 0.002f : 0.0f;
                for (const std::int64_t c : klicks) wert += clickValue(static_cast<std::int64_t>(k) - (c - versatz + latenz), kRate);
                aufnahme[2 * k] = wert;
                aufnahme[2 * k + 1] = wert;
            }
            const LatencyMeasurement m = measureLatency(aufnahme, versatz, klicks, kRate);
            REQUIRE(m.ms.has_value());
            CHECK(*m.ms == doctest::Approx(37.5).epsilon(0.005));
            CHECK(m.found == kLatencyClicks);
            CHECK(m.expected == kLatencyClicks);
            CHECK(m.spreadMs < 0.1);
            // nur zwei Klicks kommen an (ein leises Mikrofon): keine Messung
            std::vector<float> leise = aufnahme;
            for (std::size_t k = static_cast<std::size_t>(klicks[2] - versatz); k < n; ++k)
                leise[2 * k] = leise[2 * k + 1] = 0.0f;
            const LatencyMeasurement zuWenig = measureLatency(leise, versatz, klicks, kRate);
            CHECK_FALSE(zuWenig.ms.has_value());
            CHECK(zuWenig.found == 2);
        }
        SUBCASE("schneideTake: an seiner Stelle, vorn still, was fehlt")
        {
            // Abtastwert k traegt den Wert k; die Aufnahme liegt mit versatz 100 an der Uhr, Latenz 30
            std::vector<float> stereo;
            for (int k = 0; k < 1000; ++k) stereo.insert(stereo.end(), {static_cast<float>(k), static_cast<float>(-k)});
            const std::vector<float> take = cutTake(stereo, 100, 30, 200, 260);
            REQUIRE(take.size() == 2 * 60);
            CHECK(take[0] == 130.0f);  // k = 200 − 100 + 30
            CHECK(take[1] == -130.0f);
            CHECK(take[2 * 59] == 189.0f);
            // die Aufnahme begann zu spaet: vorn still
            const std::vector<float> spaet = cutTake(stereo, 100, 30, 50, 80);
            CHECK(spaet[0] == 0.0f);
            CHECK(spaet[2 * 20] == 0.0f);   // k = −20 + 20 = 0 → Wert 0
            CHECK(spaet[2 * 21] == 1.0f);
            CHECK(cutTake(stereo, 0, 0, 10, 10).empty());
        }
        SUBCASE("aufnahmeFassung: Einzaehlen, Klick, verschobene Clips")
        {
            const Loop loop = vierTakte();
            // ab Takt 0 mit einem Takt Einzaehlen: alles rueckt um einen Takt
            const RecordingVersion f = recordingVersion(loop, {0, 1, 2, Monitor::LoopAndClick});
            CHECK(f.playbackBar == 0);
            CHECK(f.recordingBar == 1);
            CHECK(f.loop.channels[0].clips[0].startBar == 1);
            REQUIRE(f.loop.channels.size() == 2);
            const LoopClip& klick = f.loop.channels[1].clips[0];
            CHECK(klick.startBar == 0);
            CHECK(klick.repeats == 3);  // Einzaehlen und zwei Takte Aufnahme
            const Pattern* klickMuster = f.loop.findPattern(klick.pattern);
            REQUIRE(klickMuster != nullptr);
            CHECK(klickMuster->lanes[0].sound == QStringLiteral("kit:hat_closed"));
            CHECK(klickMuster->rows[0][0] == 1.0);  // die Eins lauter
            CHECK(klickMuster->rows[0][4] == 0.6);
            // ab Takt 3 mit zwei Takten Einzaehlen, Click only bis Stop (MH1 a): nichts rueckt, der Loop
            // endet an Takt 3, der Klick reicht bis zur hoechsten Laenge des Takes
            const RecordingVersion g = recordingVersion(loop, {3, 2, 0, Monitor::ClickOnly});
            CHECK(g.playbackBar == 1);
            CHECK(g.recordingBar == 3);
            REQUIRE(g.loop.channels.size() == 2);
            REQUIRE(g.loop.channels[0].clips.size() == 1);
            const LoopClip& kurz = g.loop.channels[0].clips[0];
            CHECK(kurz.startBar == 0);
            CHECK(kurz.pattern == QStringLiteral("D (count-in)"));
            CHECK(g.loop.clipBars(kurz) == 3);
            REQUIRE(g.loop.channels[1].clips.size() == 1);
            CHECK(g.loop.channels[1].clips[0].startBar == 1);
            CHECK(g.loop.channels[1].clips[0].repeats == 2 + 301);  // Einzaehlen, 600 s bei 2 s je Takt und einer
            CHECK(g.loop.passBars() == 304);  // der Spieler springt waehrend des Takes nicht zurueck
            // Click only ab Takt 3 fuer zwei Takte: der Loop bis Takt 3, der Klick bis zum Ende des Takes
            const RecordingVersion h = recordingVersion(loop, {2, 1, 2, Monitor::ClickOnly});
            CHECK(h.loop.clipBars(h.loop.channels[0].clips[0]) == 2);
            REQUIRE(h.loop.channels[1].clips.size() == 1);
            CHECK(h.loop.channels[1].clips[0].startBar == 1);
            CHECK(h.loop.channels[1].clips[0].repeats == 3);
            // ohne Einzaehlen, Loop and click: der Loop bleibt ganz, der Klick nur im Take
            const RecordingVersion k = recordingVersion(loop, {2, 0, 1, Monitor::LoopAndClick});
            CHECK(k.loop.channels[0].clips[0] == loop.channels[0].clips[0]);
            CHECK(k.loop.channels[1].clips[0].startBar == 2);
            CHECK(k.loop.channels[1].clips[0].repeats == 1);
            CHECK(barFrames(loop, kRate) == doctest::Approx(96000.0));
        }
        SUBCASE("schneideAb: ganze Wiederholungen bleiben, die angeschnittene wird gekuerzt")
        {
            Loop loop = vierTakte();
            loop.pattern[0].rows[0][0] = 1.0;                       // Takt 1 des Musters
            loop.pattern[0].rows[0][3 * loop.stepsPerBar()] = 1.0;  // Takt 4 des Musters
            loop.channels[0].clips[0].repeats = 3;               // Takte 0 … 11
            loop.channels[0].clips[0].expression = {{5.0, 0.5}, {7.0, 1.0}};
            loop.channels[0].clips[0].frozen = QString(40, QLatin1Char('a'));
            loop.channels.push_back({QStringLiteral("L"), true, {{QStringLiteral("D"), 8, 1}}});  // ganz dahinter
            loop.sanitize();
            cutFrom(loop, 6);
            REQUIRE(loop.channels[0].clips.size() == 2);
            CHECK(loop.channels[0].clips[0].repeats == 1);
            CHECK(loop.channels[0].clips[0].frozen == QString(40, QLatin1Char('a')));  // unveraendert: bleibt eingefroren
            const LoopClip& kurz = loop.channels[0].clips[1];
            CHECK(kurz.startBar == 4);
            CHECK(loop.clipBars(kurz) == 2);
            CHECK(kurz.frozen.isEmpty());
            CHECK(kurz.expression == std::vector<LanePoint>{{1.0, 0.5}, {3.0, 1.0}});
            const Pattern* kurzMuster = loop.findPattern(kurz.pattern);
            REQUIRE(kurzMuster != nullptr);
            CHECK(kurzMuster->rows[0].size() == static_cast<std::size_t>(2 * loop.stepsPerBar()));
            CHECK(kurzMuster->rows[0][0] == 1.0);
            CHECK(loop.channels[1].clips.empty());
            CHECK(loop.passBars() == 6);
        }
        SUBCASE("die Leuchte (LD1 a): je Schlag kurz an, auf der Eins hell")
        {
            const Loop loop = vierTakte();  // 120 BPM, 4/4: ein Schlag 24 000, ein Takt 96 000
            const auto an = static_cast<std::int64_t>(kIndicatorLightS * kRate);  // 5760
            CHECK(indicatorLightAt(-1, loop, kRate) == IndicatorLight::Off);
            CHECK(indicatorLightAt(0, loop, kRate) == IndicatorLight::One);
            CHECK(indicatorLightAt(an - 1, loop, kRate) == IndicatorLight::One);
            CHECK(indicatorLightAt(an, loop, kRate) == IndicatorLight::Off);
            CHECK(indicatorLightAt(24000, loop, kRate) == IndicatorLight::Beat);
            CHECK(indicatorLightAt(72000 + 100, loop, kRate) == IndicatorLight::Beat);
            CHECK(indicatorLightAt(96000, loop, kRate) == IndicatorLight::One);
            CHECK(indicatorLightAt(5 * 96000 + 3 * 24000, loop, kRate) == IndicatorLight::Beat);
            Loop dreiViertel = loop;
            dreiViertel.beatsPerBar = 3;
            CHECK(indicatorLightAt(72000, dreiViertel, kRate) == IndicatorLight::One);
        }
        SUBCASE("GlatteUhr: zwischen den Bloecken fortgeschrieben, hoechstens 50 ms voraus")
        {
            SmoothClock uhr;
            CHECK(uhr.now(0, kRate) == 0);
            uhr.read(1000, 0);
            CHECK(uhr.now(10, kRate) == 1480);
            uhr.read(1000, 20);  // derselbe Stand: die Zeit bleibt die des Wechsels
            CHECK(uhr.now(20, kRate) == 1960);
            CHECK(uhr.now(100, kRate) == 1000 + 2400);
            uhr.read(2200, 30);
            CHECK(uhr.now(30, kRate) == 2200);
        }
        SUBCASE("die Latenz je Paar aus Eingang und Ausgang")
        {
            Anwendung anwendung;
            EigeneEinstellungen einstellungen;
            CHECK_FALSE(rememberedLatencyMs(QStringLiteral("Mic"), QStringLiteral("Speakers")).has_value());
            rememberLatencyMs(QStringLiteral("Mic"), QStringLiteral("Speakers"), 38.0);
            rememberLatencyMs(QStringLiteral("USB/In"), QStringLiteral("Speakers"), 12.0);
            CHECK(rememberedLatencyMs(QStringLiteral("Mic"), QStringLiteral("Speakers")) == 38.0);
            CHECK(rememberedLatencyMs(QStringLiteral("USB/In"), QStringLiteral("Speakers")) == 12.0);
            CHECK_FALSE(rememberedLatencyMs(QStringLiteral("Mic"), QStringLiteral("Headphones")).has_value());
        }
    }

    TEST_CASE("Loop Aufnahme 15k-1: Measure latency gegen ein ideales Geraet")
    {
        Anwendung anwendung;
        EigeneEinstellungen einstellungen;
        papp::AufnahmeEngine engine;
        engine.eingaenge = {papp::eingang(3, QStringLiteral("Mic"), true)};
        LatencyWindow fenster;
        fenster.set(&engine, 3, QStringLiteral("Mic"), QStringLiteral("Speakers"));
        REQUIRE(fenster.startMeasurement());
        REQUIRE(fenster.isMeasuring());
        REQUIRE(engine.generator == fenster.provider());
        // das ideale Geraet: was der Klickgeber spielt, kommt nach 1800 Abtastwerten (37,5 ms) an
        const std::int64_t latenz = 1800;
        std::vector<float> gespielt;
        std::vector<float> block(2 * kBlock);
        // bis das Fenster selbst beendet: danach gibt es keinen Klickgeber mehr
        while (fenster.isMeasuring())
        {
            engine.generator->render(block.data(), kBlock);
            gespielt.insert(gespielt.end(), block.begin(), block.end());
            std::vector<float> an(2 * kBlock, 0.0f);
            const auto ab = static_cast<std::int64_t>(engine.aufnahme.size() / 2);
            for (int i = 0; i < kBlock; ++i)
            {
                const std::int64_t quelle = ab + i - latenz;
                if (quelle >= 0) an[2 * i] = an[2 * i + 1] = gespielt[static_cast<std::size_t>(2 * quelle)];
            }
            engine.block(an);
            fenster.bar();
        }
        CHECK_FALSE(fenster.isMeasuring());
        REQUIRE(fenster.result().ms.has_value());
        CHECK(*fenster.result().ms == doctest::Approx(37.5).epsilon(0.005));
        CHECK(fenster.resultText().startsWith(QStringLiteral("Result: 38 ms (5 of 5 clicks found")));
        double gemeldet = -1.0;
        QObject::connect(&fenster, &LatencyWindow::latencySelected, [&gemeldet](double ms) { gemeldet = ms; });
        REQUIRE(fenster.take());
        CHECK(gemeldet == doctest::Approx(37.5).epsilon(0.005));
        CHECK(rememberedLatencyMs(QStringLiteral("Mic"), QStringLiteral("Speakers")).value_or(0.0) == doctest::Approx(37.5).epsilon(0.005));
    }

    TEST_CASE("Loop Aufnahme 15k-1: Record sample fuer Wave-Clips — der Take sitzt im Takt")
    {
        Anwendung anwendung;
        EigeneEinstellungen einstellungen;
        QTemporaryDir samples;
        REQUIRE(samples.isValid());
        setOwnSampleFolderForTests(samples.path());
        papp::AufnahmeEngine engine;
        engine.eingaenge = {papp::eingang(3, QStringLiteral("Mic"), true)};
        rememberLatencyMs(QStringLiteral("Mic"), QStringLiteral("Speakers"), 25.0);  // 1200 Abtastwerte

        // die Wiedergabe aus Pappe: die Uhr laeuft, wenn der Test sie stellt
        std::int64_t uhr = 0;
        bool bereit = false;
        Loop gespielt;
        int abspielTakt = -1;
        int gehalten = 0;
        RecordingWindow fenster;
        fenster.setEngine(&engine);
        RecordingWindow::WaveRecording auftrag;
        auftrag.loop = vierTakte();
        auftrag.plan = {2, 1, 0, Monitor::LoopAndClick};  // ab Takt 3, ein Takt Einzaehlen, bis Stop
        auftrag.output = QStringLiteral("Speakers");
        auftrag.rate = kRate;
        auftrag.play = [&](const Loop& fassung, int takt) {
            gespielt = fassung;
            abspielTakt = takt;
            return true;
        };
        auftrag.ready = [&] { return bereit; };
        auftrag.stop = [&] { ++gehalten; };
        auftrag.clock = [&] { return uhr; };
        fenster.beginWaveClip(auftrag);
        CHECK(fenster.waveMode());
        CHECK(fenster.windowTitle() == QStringLiteral("Record wave clip"));
        CHECK(fenster.latencyMs() == 25.0);  // gemerkt fuer Mic und Speakers
        CHECK(fenster.plan() == WaveRecordingPlan{2, 1, 0, Monitor::LoopAndClick});
        CHECK(fenster.stripText() == QStringLiteral("bar 2 · count-in | from bar 3 · recording until Stop, to the end of that bar"));

        REQUIRE(fenster.startRecording());
        CHECK(abspielTakt == 1);  // ab dem Einzaehltakt
        fenster.bar();           // der Loop laedt noch: keine Aufnahme
        CHECK(engine.rufe.isEmpty());
        uhr = 96000;  // dort beginnt die Wiedergabe (Takt 2)
        bereit = true;
        fenster.bar();
        REQUIRE(engine.rufe == QStringList{QStringLiteral("start 3 48000 600")});
        // das ideale Geraet: der Abtastwert, der zur gespielten Stelle s gehoert, kommt mit der
        // Latenz an — sein Wert ist s / 1 000 000, so ist zu sehen, ob der Take im Takt sitzt
        const std::int64_t latenz = 1200;
        const auto spiele = [&](int bloecke) {
            for (int b = 0; b < bloecke; ++b)
            {
                std::vector<float> an(2 * kBlock);
                for (int i = 0; i < kBlock; ++i)
                {
                    const auto wert = static_cast<float>(static_cast<double>(uhr + i - latenz) / 1.0e6);
                    an[2 * i] = an[2 * i + 1] = wert;
                }
                uhr += kBlock;
                engine.block(an);
                fenster.bar();
            }
        };
        spiele(250);  // 2,5 s: Takt 2 und die Haelfte von Takt 3 gehoert
        CHECK(fenster.stripText().contains(QStringLiteral("recording bar 3")));
        REQUIRE(fenster.stopRecording());  // Stop in Takt 3: der Take endet am Ende von Takt 3
        CHECK(fenster.stripText().contains(QStringLiteral("ends at the end of the bar")));
        spiele(300);
        REQUIRE(engine.rufe.contains(QStringLiteral("stop")));
        CHECK(gehalten == 1);
        CHECK(fenster.takeBars() == 1);
        REQUIRE(fenster.frames() == 96000);
        // der Take beginnt genau an Takt 3 (Uhr 192 000) und endet an Takt 4
        const std::vector<float> take = fenster.result();
        CHECK(take[0] == doctest::Approx(0.192));
        CHECK(take[2 * 95999] == doctest::Approx(0.287999));
        // die Fassung: Einzaehlen ab Takt 2, der Klick dazu
        CHECK(gespielt.channels.size() == 2);

        QString nennung;
        int start = -1;
        int takte = -1;
        QObject::connect(&fenster, &RecordingWindow::waveTakeKept, [&](const QString& n, int s, int t) {
            nennung = n;
            start = s;
            takte = t;
        });
        const QString behalten = fenster.keepTake();
        setOwnSampleFolderForTests(QString());
        CHECK(behalten == QStringLiteral("user:take_1"));
        CHECK(nennung == behalten);
        CHECK(start == 2);
        CHECK(takte == 1);
    }

    TEST_CASE("Loop Aufnahme 15k-1: Play while recording — gemerkt, mit Hinweis (MH1 a, MH2 a)")
    {
        Anwendung anwendung;
        EigeneEinstellungen einstellungen;
        papp::AufnahmeEngine engine;
        engine.eingaenge = {papp::eingang(3, QStringLiteral("Mic"), true)};
        Loop gespielt;
        RecordingWindow fenster;
        fenster.setEngine(&engine);
        RecordingWindow::WaveRecording auftrag;
        auftrag.loop = vierTakte();
        auftrag.plan = {2, 1, 2};  // mit der Vorgabe, wie das Panel ihn schickt
        auftrag.rate = kRate;
        auftrag.play = [&](const Loop& fassung, int) {
            gespielt = fassung;
            return true;
        };
        auftrag.clock = [] { return std::int64_t{0}; };
        fenster.beginWaveClip(auftrag);
        auto* wahl = fenster.findChild<QComboBox*>(QStringLiteral("recordPlayWhile"));
        REQUIRE(wahl != nullptr);
        CHECK(wahl->count() == 3);
        CHECK(wahl->currentText() == QStringLiteral("Nothing — record right away"));  // MH2 a: die Vorgabe
        auto* hinweis = fenster.findChild<QLabel*>(QStringLiteral("recordHeadphonesHint"));
        REQUIRE(hinweis != nullptr);
        CHECK(hinweis->text().startsWith(QStringLiteral("Without headphones the microphone hears the speakers")));
        // frei: die Leuchte zaehlt still ein (LD1 a), keine Latenz
        auto* einzaehlen = fenster.findChild<QComboBox*>(QStringLiteral("recordCountIn"));
        auto* latenz = fenster.findChild<QSpinBox*>(QStringLiteral("recordLatency"));
        REQUIRE(einzaehlen != nullptr);
        REQUIRE(latenz != nullptr);
        CHECK(einzaehlen->isEnabled());
        CHECK_FALSE(latenz->isEnabled());
        CHECK(fenster.stripText() ==
              QStringLiteral("the light counts in 1 bar | bar 3 – 4 · recording | nothing plays"));
        // Click only waehlen, wie mit der Maus: gemerkt, im Streifen gesagt, der Loop schweigt ab dem Take
        wahl->setCurrentIndex(1);
        Q_EMIT wahl->activated(1);
        CHECK(fenster.plan().monitor == Monitor::ClickOnly);
        CHECK(latenz->isEnabled());
        CHECK(fenster.stripText().endsWith(QStringLiteral("only the click plays")));
        REQUIRE(fenster.startRecording());
        REQUIRE(gespielt.channels.size() == 2);
        CHECK(gespielt.channels[0].clips[0].pattern == QStringLiteral("D (count-in)"));
        CHECK(gespielt.channels[1].clips[0].repeats == 3);  // Einzaehlen und zwei Takte Klick
        REQUIRE(fenster.stopRecording());  // noch beim Vorbereiten: nichts behalten
        CHECK_FALSE(fenster.stopRecording());  // wieder bereit

        // ein neuer Auftrag mit der Vorgabe: es bleibt bei Click only
        RecordingWindow zweites;
        zweites.setEngine(&engine);
        zweites.beginWaveClip(auftrag);
        CHECK(zweites.plan().monitor == Monitor::ClickOnly);
    }

    TEST_CASE("Loop Aufnahme MH2 a: Nothing — frei aufgenommen wie ein Sample, auf ganze Takte")
    {
        Anwendung anwendung;
        EigeneEinstellungen einstellungen;
        QTemporaryDir samples;
        REQUIRE(samples.isValid());
        setOwnSampleFolderForTests(samples.path());
        papp::AufnahmeEngine engine;
        engine.eingaenge = {papp::eingang(3, QStringLiteral("Mic"), true)};
        bool gespielt = false;
        RecordingWindow fenster;
        fenster.setEngine(&engine);
        RecordingWindow::WaveRecording auftrag;
        auftrag.loop = vierTakte();  // 2 s je Takt
        auftrag.plan = {4, 1, 0};
        auftrag.rate = kRate;
        auftrag.play = [&](const Loop&, int) {
            gespielt = true;
            return true;
        };
        auftrag.clock = [] { return std::int64_t{0}; };
        fenster.beginWaveClip(auftrag);
        REQUIRE(fenster.plan().monitor == Monitor::Free);
        REQUIRE(fenster.startRecording());
        CHECK_FALSE(gespielt);  // nichts spielt
        REQUIRE(engine.rufe == QStringList{QStringLiteral("start 3 48000 600")});
        CHECK(fenster.stripText() == QStringLiteral("counting in with the light… | nothing plays"));
        const auto haenge = [&engine](int frames, bool ton) {
            std::vector<float> an;
            for (int k = 0; k < frames; ++k)
            {
                const float wert = ton ? 0.5f * static_cast<float>(std::sin(2.0 * 3.14159265358979 * 220.0 * k / kRate)) : 0.0f;
                an.insert(an.end(), {wert, wert});
            }
            engine.block(an);
        };
        // LD1 a: die Aufnahme ist die Uhr — Abtastwert 0 ist die Eins des Einzaehltakts
        haenge(1000, false);
        fenster.indicatorLightTick();
        CHECK(fenster.indicatorLight() == IndicatorLight::One);
        haenge(kRate / 2 - 1000 + 100, false);  // knapp hinter Schlag 2
        fenster.indicatorLightTick();
        CHECK(fenster.indicatorLight() == IndicatorLight::Beat);
        // der Rest des Einzaehlens, dann 0,5 s Stille und 2,5 s Ton — der Einsatz liegt auf Schlag 2
        haenge(2 * kRate - kRate / 2 - 100, false);
        haenge(kRate / 2, false);
        haenge(kRate * 5 / 2, true);
        fenster.bar();
        CHECK(fenster.stripText().startsWith(QStringLiteral("recording bar 6")));
        // Stop in Takt 6: die Aufnahme laeuft bis zum Ende des Takts
        REQUIRE(fenster.stopRecording());
        CHECK_FALSE(engine.rufe.contains(QStringLiteral("stop")));
        CHECK(fenster.stripText().contains(QStringLiteral("ends at the end of the bar")));
        haenge(kRate + kRate / 20, false);  // bis hinter das Ende von Takt 6
        fenster.bar();
        CHECK(engine.rufe.contains(QStringLiteral("stop")));
        // der Take: zwei ganze Takte ab der Eins nach dem Einzaehlen; Trim silence nur hinten —
        // die halbe Sekunde vor dem Einsatz bleibt, sonst rueckte er auf die Eins
        CHECK(fenster.frames() == 4 * kRate);
        const std::vector<float> take = fenster.result();
        const auto bleibt = static_cast<double>(take.size() / 2) / kRate;
        CHECK(bleibt > 3.0);
        CHECK(bleibt < 3.2);
        CHECK(take[2 * (kRate / 4)] == 0.0f);                  // vor dem Einsatz still
        CHECK(std::abs(take[2 * (kRate / 2 + 60)]) > 0.01f);   // der Ton beginnt nach 0,5 s
        CHECK(fenster.takeBars() == 2);
        CHECK(fenster.stripText() == QStringLiteral("take: bar 5 – 6 (2 bars) | nothing plays"));

        QString nennung;
        int start = -1;
        int takte = -1;
        QObject::connect(&fenster, &RecordingWindow::waveTakeKept, [&](const QString& n, int s, int t) {
            nennung = n;
            start = s;
            takte = t;
        });
        const QString behalten = fenster.keepTake();
        setOwnSampleFolderForTests(QString());
        CHECK(behalten == QStringLiteral("user:take_1"));
        CHECK(start == 4);
        CHECK(takte == 2);
    }

    TEST_CASE("Loop Aufnahme 15k-1: das Panel — Record wave clip... und Keep take")
    {
        Anwendung anwendung;
        EigeneEinstellungen einstellungen;
        ServiceContainer dienste;
        dienste.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new papp::AufnahmeEngine); });
        LoopPanel panel(dienste);  // nicht gezeigt
        panel.fresh();
        REQUIRE(panel.recordWaveClip(0, 2, {}, false));
        RecordingWindow* fenster = panel.waveRecording();
        REQUIRE(fenster != nullptr);
        CHECK(fenster->waveMode());
        CHECK(fenster->plan().startBar == 2);
        CHECK(fenster->plan().bars == 0);
        // Keep take meldet: ein Wave-Clip ab Takt 3, zwei Takte lang
        Q_EMIT fenster->waveTakeKept(QStringLiteral("user:take_1"), 2, 2);
        const Pattern* take = panel.loop().findPattern(QStringLiteral("take_1"));
        REQUIRE(take != nullptr);
        CHECK(take->art == PatternKind::Wave);
        CHECK(take->bars == 2);
        CHECK(take->wave.file == QStringLiteral("user:take_1"));
        CHECK(panel.loop().channels[0].clips.back().startBar == 2);

        SUBCASE("Record... im Wave editor: der Take ersetzt die Datei des Musters")
        {
            REQUIRE(panel.recordWaveClip(-1, 0, QStringLiteral("take_1"), false));
            CHECK(fenster->plan().startBar == 2);  // der erste Clip des Musters
            CHECK(fenster->plan().bars == 2);      // so lang wie das Muster
            Q_EMIT fenster->waveTakeKept(QStringLiteral("user:take_2"), 2, 2);
            const Pattern* neu = panel.loop().findPattern(QStringLiteral("take_1"));
            REQUIRE(neu != nullptr);
            CHECK(neu->wave.file == QStringLiteral("user:take_2"));
            CHECK(neu->wave.start == 0.0);
            CHECK(neu->wave.offset == 0.0);
        }
    }
}
