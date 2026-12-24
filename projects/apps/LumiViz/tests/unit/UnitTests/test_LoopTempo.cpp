/**
 ****************************************************************************************
 * @file   test_LoopTempo.cpp
 * @brief  Loop, SPT-3: die Tempo-Spur und die Tempoachse Schritt <-> Zeit
 *         (docs/audio/Spielweisen_Konzept.md, Teilplan „Spuren und Tempo“;
 *         Entscheide Patrik TP1 a, SV2 a, TP1-1 a, TP1-2 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Engine, ohne Dateien aus dem Repo — nur das Modell.
 *
 * - Fest (ohne Punkte): jede Groesse genau der Ausdruck bis Fassung 19, Bit fuer Bit.
 * - Rampe: die Zeit gegen eine numerische Integration von Friberg & Sundberg Gl. (2)
 *   (Simpson, unabhaengig von der geschlossenen Form) und gegen die Tabelle in TP1-1 a
 *   (nachgerechnet S266: *poco rall.* q = 1 ist 1,1452, nicht 1,143).
 * - Umkehrung, Sprung (Fermate nach TP1-2 a), Accelerando, das Tempo an der Stelle.
 * - Richten und Datei: `tempo` immer geschrieben, Fassung `kLoopFassung`.
 * - SPT-4 (TP1-4 a): der Freeze-Abdruck traegt den Ausschnitt der Spur, den der Clip hoert
 *   (mit nachklingendem Echo bis ueber den Nachklang); (TP1-6 a) Laenge und Durchlauf im Composer.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Effects.hpp"
#include "loop/Freeze.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/OpenLoops.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Tempo.hpp"
#include "loop/WaveSound.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

using namespace lumi::loop;

namespace
{

/// Die Dauer einer Rampe relativ zur Dauer bei Anfangstempo, numerisch: das Integral von
/// 1 / v(x) mit v nach Friberg & Sundberg Gl. (2), Simpson mit 20 000 Intervallen.
double dauerVerhaeltnisNumerisch(double w, int q)
{
    const double k = std::pow(w, q) - 1.0;
    const auto f = [&](double u) { return std::pow(1.0 + k * u, -1.0 / q); };
    constexpr int n = 20000;
    double summe = f(0.0) + f(1.0);
    for (int i = 1; i < n; ++i) summe += (i % 2 == 1 ? 4.0 : 2.0) * f(static_cast<double>(i) / n);
    return summe / (3.0 * n);
}

}  // namespace

TEST_CASE("SPT-3 Tempoachse: ohne Punkte genau der Ausdruck bis Fassung 19")
{
    for (const double bpm : {120.0, 132.0, 59.0, 87.3, 176.0})
        for (const int raster : {1, 3, 4, 12, 16})
        {
            const TempoMap achse(bpm, raster);
            REQUIRE(achse.valid());
            CHECK(achse.fixed());
            const double schrittMs = 60000.0 / bpm / raster;
            for (const int rate : {44100, 48000, 96000})
            {
                const double schrittFrames = rate * 60.0 / bpm / raster;
                for (const double s : {0.0, 1.0, 7.5, 33.0 + 1.0 / 3.0, 1234.25, 98765.0})
                {
                    // Bit fuer Bit: == auf double
                    CHECK(achse.msAt(s) == s * schrittMs);
                    CHECK(achse.frameAt(s, rate) == s * schrittFrames);
                    CHECK(achse.stepFramesAt(s, rate) == schrittFrames);
                    CHECK(achse.stepMsAt(s) == schrittMs);
                    CHECK(achse.durationMs(s, 2.75) == 2.75 * 60000.0 / bpm / raster);
                    CHECK(achse.bpmAt(s) == bpm);
                }
            }
        }

    // der Loop: Durchlauf wie bis Fassung 19
    Loop loop;
    loop.bpm = 87.3;
    loop.stepsPerBeat = 12;
    Pattern m;
    m.name = QStringLiteral("A");
    m.bars = 3;
    loop.pattern.push_back(m);
    Channel kanal;
    LoopClip clip;
    clip.pattern = QStringLiteral("A");
    clip.repeats = 2;
    kanal.clips.push_back(clip);
    loop.channels.push_back(kanal);
    CHECK(loop.passMs() == loop.passSteps() * 60000.0 / loop.bpm / loop.stepsPerBeat);

    // ungueltig: alles 0
    const TempoMap kaputt(0.0, 4);
    CHECK_FALSE(kaputt.valid());
    CHECK(kaputt.msAt(10.0) == 0.0);
}

TEST_CASE("SPT-3 Tempoachse: Rampe gegen die Integration und die Tabelle aus TP1-1 a")
{
    struct Fall
    {
        double von, nach;
        double erwartet[3];  // q = 1, 2, 3
    };
    // nachgerechnet S266 (scipy quad); TP1-1 a nannte fuer poco rall. q = 1 1,143
    const Fall faelle[] = {
        {132.0, 100.0, {1.145231, 1.137931, 1.130760}},
        {132.0, 66.0, {1.386294, 1.333333, 1.285714}},
        {132.0, 44.0, {1.647918, 1.500000, 1.384615}},
    };
    constexpr int raster = 4;
    constexpr double anfang = 16.0;  // die Rampe beginnt nach einem Takt
    constexpr double laenge = 32.0;  // und dauert zwei Takte
    for (const Fall& f : faelle)
        for (int q = 1; q <= 3; ++q)
        {
            CAPTURE(f.von);
            CAPTURE(f.nach);
            CAPTURE(q);
            const TempoMap achse(f.von, raster,
                                  {TempoPoint{anfang, f.von, q}, TempoPoint{anfang + laenge, f.nach, q}});
            CHECK_FALSE(achse.fixed());
            const double schrittMs = 60000.0 / f.von / raster;
            const double dauer = achse.msAt(anfang + laenge) - achse.msAt(anfang);
            const double verhaeltnis = dauer / (laenge * schrittMs);
            CHECK(verhaeltnis == doctest::Approx(dauerVerhaeltnisNumerisch(f.nach / f.von, q)).epsilon(1e-10));
            CHECK(verhaeltnis == doctest::Approx(f.erwartet[q - 1]).epsilon(1e-6));
            // vor der Rampe das Tempo des Loops, danach das Endtempo
            CHECK(achse.msAt(anfang) == doctest::Approx(anfang * schrittMs).epsilon(1e-14));
            const double nachher = achse.msAt(anfang + laenge + 8.0) - achse.msAt(anfang + laenge);
            CHECK(nachher == doctest::Approx(8.0 * 60000.0 / f.nach / raster).epsilon(1e-12));
            CHECK(achse.bpmAt(anfang - 1.0) == f.von);
            CHECK(achse.bpmAt(anfang + laenge) == doctest::Approx(f.nach).epsilon(1e-12));
            CHECK(achse.bpmAt(anfang + laenge + 5.0) == f.nach);
            // ein Stueck der Rampe gegen die Integration bis dorthin
            const double halb = achse.msAt(anfang + laenge / 2.0) - achse.msAt(anfang);
            const double k = std::pow(f.nach / f.von, q) - 1.0;
            double soll = 0.0;
            constexpr int n = 20000;
            const auto g = [&](double u) { return std::pow(1.0 + k * u, -1.0 / q); };
            soll = g(0.0) + g(0.5);
            for (int i = 1; i < n; ++i) soll += (i % 2 == 1 ? 4.0 : 2.0) * g(0.5 * i / n);
            soll *= 0.5 / (3.0 * n) * laenge * schrittMs;
            CHECK(halb == doctest::Approx(soll).epsilon(1e-10));
        }
}

TEST_CASE("SPT-3 Tempoachse: q = 2 ist gleichmaessig in der Zeit")
{
    // F&S S. 1475: q = 2 — das Tempo ist eine lineare Funktion der Zeit
    const TempoMap achse(132.0, 4, {TempoPoint{0.0, 132.0, 2}, TempoPoint{32.0, 66.0, 2}});
    const double t0 = achse.msAt(0.0);
    const double t1 = achse.msAt(32.0);
    for (const double anteil : {0.1, 0.25, 0.5, 0.9})
    {
        const double s = achse.stepAtMs(t0 + anteil * (t1 - t0));
        CHECK(achse.bpmAt(s) == doctest::Approx(132.0 + anteil * (66.0 - 132.0)).epsilon(1e-10));
    }
}

TEST_CASE("SPT-3 Tempoachse: Umkehrung, Sprung, Accelerando")
{
    // eine Spur mit allem: Vorgabe 120, rit. nach 90 (q 3), Fermate als Sprung auf 45 und zurueck
    // (TP1-2 a), accel. nach 150 (q 1), dann fest
    const std::vector<TempoPoint> punkte{
        TempoPoint{16.0, 120.0, 3}, TempoPoint{32.0, 90.0, 3}, TempoPoint{40.0, 90.0, 3},
        TempoPoint{40.0, 45.0, 3},  TempoPoint{46.0, 45.0, 3}, TempoPoint{46.0, 90.0, 1},
        TempoPoint{64.0, 150.0, 2},
    };
    std::vector<TempoPoint> gerichtet = punkte;
    sanitizeTempo(gerichtet, kBpmMin, kBpmMax);
    CHECK(gerichtet == punkte);
    const TempoMap achse(120.0, 4, gerichtet);

    // Sprung: links das alte, rechts das neue Tempo; die Zeit laeuft stetig
    CHECK(achse.bpmAt(39.999) == doctest::Approx(90.0));
    CHECK(achse.bpmAt(40.0) == 45.0);
    CHECK(achse.bpmAt(46.0) == 90.0);
    CHECK(achse.msAt(40.0) == doctest::Approx(achse.msAt(40.0 - 1e-9)).epsilon(1e-9));
    // die Fermate: sechs Schritte bei 45 statt 90 — doppelt so lang
    CHECK(achse.msAt(46.0) - achse.msAt(40.0) == doctest::Approx(6.0 * 60000.0 / 45.0 / 4.0).epsilon(1e-12));
    // Accelerando wird schneller
    CHECK(achse.stepMsAt(50.0) < achse.stepMsAt(47.0));
    CHECK(achse.bpmAt(100.0) == 150.0);

    // die Zeit steigt streng, die Umkehrung trifft
    double vorher = -1.0;
    for (double s = 0.0; s <= 120.0; s += 0.37)
    {
        const double t = achse.msAt(s);
        CHECK(t > vorher);
        vorher = t;
        CHECK(achse.stepAtMs(t) == doctest::Approx(s).epsilon(1e-9));
        // Frames sind Millisekunden mal Rate
        CHECK(achse.frameAt(s, 48000) == doctest::Approx(t * 48.0).epsilon(1e-12));
    }
    // dauerMs ist die Differenz
    CHECK(achse.durationMs(20.0, 30.0) == doctest::Approx(achse.msAt(50.0) - achse.msAt(20.0)).epsilon(1e-12));

    // die Ableitung: die Laenge eines Schritts an der Stelle
    for (const double s : {20.0, 35.0, 43.0, 50.0, 70.0})
    {
        const double h = 1e-4;
        const double ableitung = (achse.msAt(s + h) - achse.msAt(s - h)) / (2.0 * h);
        CHECK(achse.stepMsAt(s) == doctest::Approx(ableitung).epsilon(1e-6));
    }
}

TEST_CASE("SPT-3 ein Loop mit Spur: Schlagzeiten und Tondauern an ihrer Stelle")
{
    // vier Takte, auf jedem Schlag eine Note von zwei Schritten, zweimal wiederholt; rit. 120 -> 60
    // von Schritt 16 bis 48 (q = 3), danach 60
    Loop loop;
    loop.bpm = 120.0;
    loop.stepsPerBeat = 4;
    Pattern m;
    m.name = QStringLiteral("A");
    m.art = PatternKind::Instrument;
    m.instrument = QStringLiteral("sine");
    m.bars = 4;
    for (int s = 0; s < 64; s += 4) m.notes.push_back(Note{s, 2, 60, 1.0});
    loop.pattern.push_back(m);
    Channel kanal;
    LoopClip clip;
    clip.pattern = QStringLiteral("A");
    clip.repeats = 2;
    kanal.clips.push_back(clip);
    loop.channels.push_back(kanal);
    loop.tempo = {TempoPoint{16.0, 120.0, 3}, TempoPoint{48.0, 60.0, 3}};
    loop.sanitize();
    REQUIRE(loop.tempo.size() == 2);

    constexpr int rate = 48000;
    const TempoMap achse = loop.timeline();
    const Procedure ablauf = plane(loop, rate, {}, {});
    std::vector<std::int64_t> frames;
    for (const Voice& stimme : ablauf.voices)
        for (const Strike& schlag : stimme.strikes) frames.push_back(schlag.frame);
    std::sort(frames.begin(), frames.end());
    REQUIRE(frames.size() == 32);
    for (std::size_t i = 0; i < frames.size(); ++i)
        CHECK(frames[i] == std::llround(achse.frameAt(4.0 * static_cast<double>(i), rate)));
    // vor der Rampe ein Schlag bei 120 (0,5 s), danach einer bei 60 (1 s)
    CHECK(frames[1] - frames[0] == 24000);
    CHECK(frames[20] - frames[19] == 48000);
    CHECK(ablauf.passFrames == std::llround(achse.frameAt(128.0, rate)));
    CHECK(loop.passMs() == doctest::Approx(achse.msAt(128.0)).epsilon(1e-12));

    // die Dauer eines Tons an seiner Stelle: zwei Schritte bei 120 sind 250 ms, bei 60 500 ms
    CHECK(toneInClip(loop, loop.pattern[0], 2, 0, 0, false, 0).durationMs == 250);
    CHECK(toneInClip(loop, loop.pattern[0], 2, 1, 0, false, 0).durationMs == 500);
    // in der Rampe dazwischen
    const int mitte = toneInClip(loop, loop.pattern[0], 2, 0, 8, false, 0).durationMs;
    CHECK(mitte > 250);
    CHECK(mitte < 500);
    CHECK(mitte == static_cast<int>(std::lround(achse.msAt(34.0) - achse.msAt(32.0))));
    // die Namen der Toene: je Vorkommen, mit beiden Dauern
    const QStringList namen = loop.soundNames();
    CHECK(namen.size() > 2);

    // ohne Spur: dieselben Schlaege wie bis Fassung 19
    Loop fest = loop;
    fest.tempo.clear();
    const Procedure ohne = plane(fest, rate, {}, {});
    for (const Voice& stimme : ohne.voices)
        for (const Strike& schlag : stimme.strikes) CHECK(schlag.frame % 24000 == 0);
}

TEST_CASE("SPT-3 Echo gleitet mit dem Tempo")
{
    // ein Viertel als Echo-Zeit: bei 120 BPM 24000 Abtastwerte, bei 60 48000
    ClipEcho werte;
    werte.an = true;
    werte.time = EchoTime::Quarter;
    werte.feedback = 0.0;
    werte.damping = 0.0;
    werte.mix = 1.0;
    constexpr int rate = 48000;

    const auto ersteWiederholung = [&](EchoEffect& echo, double bpm) {
        echo.setTempo(bpm, bpm);
        std::vector<float> block(2 * 60000, 0.0f);
        block[0] = 1.0f;
        block[1] = 1.0f;
        // in Bloecken wie der Klangerzeuger
        for (int ab = 0; ab < 60000; ab += 512)
        {
            echo.setTempo(bpm, bpm);
            echo.compute(block.data() + 2 * ab, std::min(512, 60000 - ab));
        }
        int spitze = -1;
        float hoechste = 0.0f;
        for (int f = 1; f < 60000; ++f)
            if (block[static_cast<std::size_t>(2 * f)] > hoechste)
            {
                hoechste = block[static_cast<std::size_t>(2 * f)];
                spitze = f;
            }
        return spitze;
    };

    EchoEffect fest;
    fest.setUp(werte, rate, 120.0);
    CHECK(fest.delay() == 24000);

    EchoEffect gleitend;
    gleitend.setUp(werte, rate, 120.0, 60.0);
    CHECK(ersteWiederholung(gleitend, 120.0) == 24000);
    gleitend.clear();
    CHECK(ersteWiederholung(gleitend, 60.0) == 48000);
    gleitend.clear();
    CHECK(ersteWiederholung(gleitend, 80.0) == 36000);
}

TEST_CASE("SPT-3 Ausschnitt der Spur (Play pattern, Freeze)")
{
    const std::vector<TempoPoint> spur{TempoPoint{16.0, 120.0, 2}, TempoPoint{48.0, 60.0, 2}, TempoPoint{64.0, 60.0, 3},
                                       TempoPoint{64.0, 90.0, 3}};
    const TempoMap ganz(100.0, 4, spur);
    // ohne Spur nichts
    CHECK(tempoExcerpt({}, 100.0, 4, 10.0, 20.0) == TempoExcerpt{100.0, {}});
    // vor der Rampe: die Vorgabe, die Punkte verschoben
    for (const auto& [von, bis] : std::vector<std::pair<double, double>>{{0.0, 32.0}, {24.0, 40.0}, {40.0, 80.0}, {8.0, 100.0}})
    {
        CAPTURE(von);
        CAPTURE(bis);
        const TempoExcerpt aus = tempoExcerpt(spur, 100.0, 4, von, bis);
        const TempoMap teil(aus.bpm, 4, aus.points);
        // im Ausschnitt laeuft die Zeit wie in der ganzen Spur
        for (double s = von; s <= bis; s += 1.25)
            CHECK(teil.msAt(s - von) == doctest::Approx(ganz.msAt(s) - ganz.msAt(von)).epsilon(1e-10));
        CHECK(teil.bpmAt(0.0) == doctest::Approx(ganz.bpmAt(von)).epsilon(1e-12));
    }
}

TEST_CASE("SPT3-1 a: Wave-Clip mit Follow tempo dehnt laufend nach der Spur")
{
    // die Datei: bei 120 BPM auf jedem Schlag (24000 Abtastwerte) ein kurzer Ton 1 kHz, 16 Schlaege
    constexpr int rate = 48000;
    std::vector<float> datei(2 * 16 * 24000, 0.0f);
    for (int schlag = 0; schlag < 16; ++schlag)
        for (int i = 0; i < 480; ++i)
        {
            const auto w = static_cast<float>(0.8 * std::sin(2.0 * 3.14159265358979 * 1000.0 * i / rate));
            datei[static_cast<std::size_t>(2 * (schlag * 24000 + i))] = w;
            datei[static_cast<std::size_t>(2 * (schlag * 24000 + i) + 1)] = w;
        }

    Loop loop;
    loop.bpm = 120.0;
    loop.stepsPerBeat = 4;
    Pattern m;
    m.name = QStringLiteral("W");
    m.art = PatternKind::Wave;
    m.bars = 4;
    m.wave.file = QStringLiteral("user:klicks");
    m.wave.referenceBpm = 120.0;
    m.wave.followsTempo = true;
    loop.pattern.push_back(m);
    Channel kanal;
    LoopClip clip;
    clip.pattern = QStringLiteral("W");
    kanal.clips.push_back(clip);
    loop.channels.push_back(kanal);
    loop.tempo = {TempoPoint{16.0, 120.0, 3}, TempoPoint{48.0, 60.0, 3}};

    const WaveSound k = waveSoundOf(loop, loop.pattern[0], 0, 0);
    CHECK(k.laneBpm == 120.0);
    CHECK(k.referenceBpm == 120.0);
    CHECK(k.stretched());
    // der Name zerlegt sich wieder
    WaveSound zurueck;
    REQUIRE(parseWaveSound(waveSoundName(k), zurueck));
    CHECK(zurueck == k);
    // die Laenge der Wiederholung an ihrer Stelle
    const TempoMap achse = loop.timeline();
    CHECK(k.lengthMs == doctest::Approx(achse.msAt(64.0)).epsilon(1e-12));

    // Gemessen am Schwerpunkt der Energie jedes Tons (Fenster ±2400 um die Stelle): der Dehner
    // verschmiert den Anfang eines Tons (Vorecho), eine Schwelle loeste bei doppelter Dehnung
    // schon mit dem Weg bis Fassung 19 rund 19 ms zu frueh aus. Soll: die Mitte des Tons, also
    // Schritt 4 · Schlag + 0,04 (480 Abtastwerte der Datei = 0,08 Schritte zum Bezugstempo).
    const auto schwerpunkt = [](const Sound& kl, std::int64_t um) {
        const auto n = static_cast<std::int64_t>(kl.data.size() / 2);
        double summe = 0.0;
        double gewichtet = 0.0;
        for (std::int64_t f = std::max<std::int64_t>(0, um - 2400); f < std::min(n, um + 2400); ++f)
        {
            const double e = static_cast<double>(kl.data[static_cast<std::size_t>(2 * f)]) * kl.data[static_cast<std::size_t>(2 * f)];
            summe += e;
            gewichtet += e * static_cast<double>(f);
        }
        return summe > 0.0 ? gewichtet / summe : -1.0;
    };
    // die Gegenprobe: fest 60 zum Bezug 120 (doppelte Dehnung), der Weg bis Fassung 19 — ihre
    // groesste Abweichung ist, was der Dehner selbst beitraegt
    Loop langsam = loop;
    langsam.tempo.clear();
    langsam.bpm = 60.0;
    const Sound gegen = computeWave(waveSoundOf(langsam, langsam.pattern[0]), datei, rate);
    const TempoMap achse60(60.0, 4);
    double dehnerSelbst = 0.0;
    for (int schlag = 0; schlag < 15; ++schlag)
    {
        const double soll = achse60.frameAt(4.0 * schlag + 0.04, rate);
        dehnerSelbst = std::max(dehnerSelbst, std::abs(schwerpunkt(gegen, std::llround(soll)) - soll));
    }
    MESSAGE("Dehner allein (fest, doppelt gedehnt): " << dehnerSelbst << " Abtastwerte");
    CHECK(dehnerSelbst < 480.0);  // der Dehner selbst haelt die Mitte auf 10 ms

    const Sound klang = computeWave(k, datei, rate);
    for (int schlag = 0; schlag < 15; ++schlag)
    {
        CAPTURE(schlag);
        const double soll = achse.frameAt(4.0 * schlag + 0.04, rate);
        const double ist = schwerpunkt(klang, std::llround(soll));
        REQUIRE(ist >= 0.0);
        // auf die Abweichung des Dehners selbst und 5 ms dazu
        CHECK(std::abs(ist - soll) <= dehnerSelbst + 240.0);
    }

    // ohne Spur: ein Faktor wie bis Fassung 19, kein Ausschnitt
    Loop fest = loop;
    fest.tempo.clear();
    const WaveSound ohne = waveSoundOf(fest, fest.pattern[0]);
    CHECK(ohne.laneBpm == 0.0);
    CHECK(ohne.tempo == 1.0);
    CHECK_FALSE(ohne.stretched());
    // die Klaenge des Loops: je Wiederholung einer
    loop.channels[0].clips[0].repeats = 2;
    int waves = 0;
    for (const QString& name : loop.soundNames())
        if (isWaveSound(name)) ++waves;
    CHECK(waves == 2);
}

TEST_CASE("SPT-3 Tempo-Spur: richten und in der Datei")
{
    std::vector<TempoPoint> punkte{
        TempoPoint{8.0, 1000.0, 7},  TempoPoint{-3.0, 90.0, 0}, TempoPoint{4.0, 80.0, 2},
        TempoPoint{4.0, 70.0, 3},    TempoPoint{4.0, 60.0, 1},  TempoPoint{12.0, 100.0, 2},
        TempoPoint{12.0, 100.0, 1},
    };
    CHECK(sanitizeTempo(punkte, kBpmMin, kBpmMax));
    const std::vector<TempoPoint> soll{
        TempoPoint{0.0, 90.0, 1},  TempoPoint{4.0, 80.0, 2}, TempoPoint{4.0, 60.0, 1},
        TempoPoint{8.0, kBpmMax, 3}, TempoPoint{12.0, 100.0, 1},
    };
    CHECK(punkte == soll);
    CHECK_FALSE(sanitizeTempo(punkte, kBpmMin, kBpmMax));

    Loop loop;
    loop.bpm = 66.0;
    loop.tempo = soll;
    const QJsonObject json = alsJson(loop);
    CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
    REQUIRE(json.value(QStringLiteral("tempo")).isArray());
    CHECK(json.value(QStringLiteral("tempo")).toArray().size() == 5);
    Loop zurueck;
    REQUIRE(fromJson(json, zurueck));
    CHECK(zurueck.tempo == soll);
    CHECK(zurueck.timeline().msAt(20.0) == loop.timeline().msAt(20.0));

    // leer immer geschrieben; eine Datei ohne `tempo` liest sich fest
    Loop fest;
    QJsonObject ohne = alsJson(fest);
    CHECK(ohne.value(QStringLiteral("tempo")).toArray().isEmpty());
    REQUIRE(ohne.contains(QStringLiteral("tempo")));
    ohne.remove(QStringLiteral("tempo"));
    Loop gelesen;
    gelesen.tempo = soll;
    REQUIRE(fromJson(ohne, gelesen));
    CHECK(gelesen.tempo.empty());
    CHECK(gelesen.timeline().fixed());
}

namespace
{

/// Ein Loop fuer SPT-4: Muster A (ein Takt, vier Viertel), Clips an Takt 0 und 4; ohne Spur.
Loop loopMitZweiClips(double bpm)
{
    Loop loop;
    loop.bpm = bpm;
    loop.stepsPerBeat = 4;
    Pattern m;
    m.name = QStringLiteral("A");
    m.art = PatternKind::Instrument;
    m.instrument = QStringLiteral("sine");
    m.bars = 1;
    for (int s = 0; s < 16; s += 4) m.notes.push_back(Note{s, 2, 60, 1.0});
    loop.pattern.push_back(m);
    Channel kanal;
    kanal.clips.push_back(LoopClip{QStringLiteral("A"), 0, 1});
    kanal.clips.push_back(LoopClip{QStringLiteral("A"), 4, 1});
    loop.channels.push_back(kanal);
    loop.sanitize();
    return loop;
}

/// Was in den Abdruck eingeht (ohne die Inhalte der Dateien): die Fassung als JSON und die Namen der Klaenge.
QByteArray abdruckEingaben(const Loop& loop, ClipPlace ort)
{
    const std::optional<Loop> fassung = fingerprintVersion(loop, ort, {});
    if (!fassung) return {};
    return QJsonDocument(alsJson(*fassung)).toJson(QJsonDocument::Compact) + '|' +
           fassung->soundNames().join(QLatin1Char('|')).toUtf8();
}

}  // namespace

TEST_CASE("SPT-4 Freeze-Abdruck: der Ausschnitt der Spur, den der Clip hoert (TP1-4 a)")
{
    // rit. 120 -> 90 von Takt 2 bis 3 (Schritte 32 … 48), danach 90: der Clip an Takt 4 hoert nur 90
    Loop loop = loopMitZweiClips(120.0);
    loop.tempo = {TempoPoint{32.0, 120.0, 3}, TempoPoint{48.0, 90.0, 3}};
    loop.sanitize();
    REQUIRE(loop.tempo.size() == 2);

    const std::optional<Loop> hinten = fingerprintVersion(loop, ClipPlace{0, 4}, {});
    REQUIRE(hinten);
    CHECK(hinten->bpm == 90.0);
    CHECK(hinten->tempo.empty());
    CHECK(hinten->channels.front().clips.front().startBar == 0);
    // ... gleich dem Clip in einem Loop mit festem Tempo 90: sie teilen eine Datei
    const QByteArray bei90 = abdruckEingaben(loopMitZweiClips(90.0), ClipPlace{0, 0});
    CHECK(abdruckEingaben(loop, ClipPlace{0, 4}) == bei90);
    // der vordere hoert 120 — wie im festen Loop mit 120
    CHECK(abdruckEingaben(loop, ClipPlace{0, 0}) == abdruckEingaben(loopMitZweiClips(120.0), ClipPlace{0, 0}));

    // ein Punkt ausserhalb friert nicht neu ein ...
    Loop anders = loop;
    anders.tempo = {TempoPoint{24.0, 120.0, 2}, TempoPoint{40.0, 90.0, 1}};
    anders.sanitize();
    CHECK(abdruckEingaben(anders, ClipPlace{0, 4}) == bei90);
    Loop dahinter = loop;
    dahinter.tempo.push_back(TempoPoint{96.0, 90.0, 3});  // ein Sprung auf 60 an Takt 6, hinter dem Clip
    dahinter.tempo.push_back(TempoPoint{96.0, 60.0, 3});
    dahinter.sanitize();
    CHECK(abdruckEingaben(dahinter, ClipPlace{0, 4}) == bei90);
    // ... einer im Clip schon
    Loop darin = loop;
    darin.tempo.push_back(TempoPoint{72.0, 90.0, 3});  // ein Sprung auf 100 mitten im Clip
    darin.tempo.push_back(TempoPoint{72.0, 100.0, 3});
    darin.sanitize();
    const std::optional<Loop> mitPunkt = fingerprintVersion(darin, ClipPlace{0, 4}, {});
    REQUIRE(mitPunkt);
    CHECK(mitPunkt->bpm == 90.0);
    REQUIRE_FALSE(mitPunkt->tempo.empty());
    CHECK(mitPunkt->timeline().bpmAt(8.0) == doctest::Approx(darin.timeline().bpmAt(72.0)).epsilon(1e-12));
    CHECK(abdruckEingaben(darin, ClipPlace{0, 4}) != bei90);

    // mit einem Echo reicht der Ausschnitt ueber den Nachklang: der Punkt dahinter friert neu ein
    ClipEcho echo;
    echo.an = true;
    for (Loop* l : {&loop, &dahinter}) l->channels[0].clips[1].effects.series = {echo};
    CHECK(abdruckEingaben(dahinter, ClipPlace{0, 4}) != abdruckEingaben(loop, ClipPlace{0, 4}));
    // ... ausgeschaltet nicht
    for (Loop* l : {&loop, &dahinter}) l->channels[0].clips[1].effectsOn = false;
    CHECK(abdruckEingaben(dahinter, ClipPlace{0, 4}) == abdruckEingaben(loop, ClipPlace{0, 4}));

    // ohne Spur unveraendert: Vorgabe und keine Punkte
    const std::optional<Loop> fest = fingerprintVersion(loopMitZweiClips(120.0), ClipPlace{0, 4}, {});
    REQUIRE(fest);
    CHECK(fest->bpm == 120.0);
    CHECK(fest->tempo.empty());
}

TEST_CASE("SPT-4 Composer: Laenge und Durchlauf aus der Spur (TP1-6 a)")
{
    // rit. 120 -> 60 ueber den Loop (fuenf Takte, Clips an 0 und 4): die Laenge ist die Dauer aus der Spur
    Loop loop = loopMitZweiClips(120.0);
    loop.tempo = {TempoPoint{16.0, 120.0, 3}, TempoPoint{80.0, 60.0, 3}};
    loop.sanitize();
    constexpr int rate = 48000;
    const TempoMap achse = loop.timeline();
    const double soll = achse.msAt(static_cast<double>(loop.passSteps()));
    CHECK(loop.passMs() == doctest::Approx(soll).epsilon(1e-12));
    CHECK(soll > loop.passSteps() * 60000.0 / 120.0 / 4.0 + 1000.0);  // laenger als fest bei 120

    // die Laenge im Composer (Song) und der Durchlauf des Klangerzeugers (Tonfuehrung)
    const TrackInfo song = loopAlsSong(loop, QStringLiteral("x.lvloop"), rate);
    CHECK(song.durationMs == static_cast<int>(std::lround(soll)));
    const auto programm = buildProgram(loop, rate, nullptr, {});
    REQUIRE(programm != nullptr);
    CHECK(programm->procedure.passFrames == std::llround(achse.frameAt(loop.passSteps(), rate)));

    // jeder Durchlauf spielt die Spur von vorn: die Schlaege des Clips an Takt 4 liegen im Durchlauf an
    // derselben Stelle, wie oft er auch wiederholt — zwei Loops mit gleicher Spur laufen zusammen
    const Procedure ablauf = plane(loop, rate, {}, {});
    std::vector<std::int64_t> frames;
    for (const Voice& stimme : ablauf.voices)
        for (const Strike& schlag : stimme.strikes) frames.push_back(schlag.frame);
    std::sort(frames.begin(), frames.end());
    REQUIRE(frames.size() == 8);
    CHECK(frames[4] == std::llround(achse.frameAt(64.0, rate)));
    for (const std::int64_t f : frames) CHECK(f < ablauf.passFrames);
}
