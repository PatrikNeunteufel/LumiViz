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
double durationRatioNumeric(double w, int q)
{
    const double k = std::pow(w, q) - 1.0;
    const auto f = [&](double u) { return std::pow(1.0 + k * u, -1.0 / q); };
    constexpr int n = 20000;
    double sum = f(0.0) + f(1.0);
    for (int i = 1; i < n; ++i) sum += (i % 2 == 1 ? 4.0 : 2.0) * f(static_cast<double>(i) / n);
    return sum / (3.0 * n);
}

}  // namespace

TEST_CASE("SPT-3 Tempo map: without points exactly the expression up to version 19")
{
    for (const double bpm : {120.0, 132.0, 59.0, 87.3, 176.0})
        for (const int grid : {1, 3, 4, 12, 16})
        {
            const TempoMap tempoMap(bpm, grid);
            REQUIRE(tempoMap.valid());
            CHECK(tempoMap.fixed());
            const double stepMs = 60000.0 / bpm / grid;
            for (const int rate : {44100, 48000, 96000})
            {
                const double stepFrames = rate * 60.0 / bpm / grid;
                for (const double s : {0.0, 1.0, 7.5, 33.0 + 1.0 / 3.0, 1234.25, 98765.0})
                {
                    // Bit fuer Bit: == auf double
                    CHECK(tempoMap.msAt(s) == s * stepMs);
                    CHECK(tempoMap.frameAt(s, rate) == s * stepFrames);
                    CHECK(tempoMap.stepFramesAt(s, rate) == stepFrames);
                    CHECK(tempoMap.stepMsAt(s) == stepMs);
                    CHECK(tempoMap.durationMs(s, 2.75) == 2.75 * 60000.0 / bpm / grid);
                    CHECK(tempoMap.bpmAt(s) == bpm);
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
    Channel channel;
    LoopClip clip;
    clip.pattern = QStringLiteral("A");
    clip.repeats = 2;
    channel.clips.push_back(clip);
    loop.channels.push_back(channel);
    CHECK(loop.passMs() == loop.passSteps() * 60000.0 / loop.bpm / loop.stepsPerBeat);

    // ungueltig: alles 0
    const TempoMap broken(0.0, 4);
    CHECK_FALSE(broken.valid());
    CHECK(broken.msAt(10.0) == 0.0);
}

TEST_CASE("SPT-3 Tempo map: ramp against the integration and the table from TP1-1 a")
{
    struct Fall
    {
        double from, to;
        double expected[3];  // q = 1, 2, 3
    };
    // nachgerechnet S266 (scipy quad); TP1-1 a nannte fuer poco rall. q = 1 1,143
    const Fall cases[] = {
        {132.0, 100.0, {1.145231, 1.137931, 1.130760}},
        {132.0, 66.0, {1.386294, 1.333333, 1.285714}},
        {132.0, 44.0, {1.647918, 1.500000, 1.384615}},
    };
    constexpr int grid = 4;
    constexpr double start = 16.0;  // die Rampe beginnt nach einem Takt
    constexpr double length = 32.0;  // und dauert zwei Takte
    for (const Fall& f : cases)
        for (int q = 1; q <= 3; ++q)
        {
            CAPTURE(f.from);
            CAPTURE(f.to);
            CAPTURE(q);
            const TempoMap tempoMap(f.from, grid,
                                  {TempoPoint{start, f.from, q}, TempoPoint{start + length, f.to, q}});
            CHECK_FALSE(tempoMap.fixed());
            const double stepMs = 60000.0 / f.from / grid;
            const double duration = tempoMap.msAt(start + length) - tempoMap.msAt(start);
            const double ratio = duration / (length * stepMs);
            CHECK(ratio == doctest::Approx(durationRatioNumeric(f.to / f.from, q)).epsilon(1e-10));
            CHECK(ratio == doctest::Approx(f.expected[q - 1]).epsilon(1e-6));
            // vor der Rampe das Tempo des Loops, danach das Endtempo
            CHECK(tempoMap.msAt(start) == doctest::Approx(start * stepMs).epsilon(1e-14));
            const double after = tempoMap.msAt(start + length + 8.0) - tempoMap.msAt(start + length);
            CHECK(after == doctest::Approx(8.0 * 60000.0 / f.to / grid).epsilon(1e-12));
            CHECK(tempoMap.bpmAt(start - 1.0) == f.from);
            CHECK(tempoMap.bpmAt(start + length) == doctest::Approx(f.to).epsilon(1e-12));
            CHECK(tempoMap.bpmAt(start + length + 5.0) == f.to);
            // ein Stueck der Rampe gegen die Integration bis dorthin
            const double half = tempoMap.msAt(start + length / 2.0) - tempoMap.msAt(start);
            const double k = std::pow(f.to / f.from, q) - 1.0;
            double target = 0.0;
            constexpr int n = 20000;
            const auto g = [&](double u) { return std::pow(1.0 + k * u, -1.0 / q); };
            target = g(0.0) + g(0.5);
            for (int i = 1; i < n; ++i) target += (i % 2 == 1 ? 4.0 : 2.0) * g(0.5 * i / n);
            target *= 0.5 / (3.0 * n) * length * stepMs;
            CHECK(half == doctest::Approx(target).epsilon(1e-10));
        }
}

TEST_CASE("SPT-3 Tempo map: q = 2 is even in time")
{
    // F&S S. 1475: q = 2 — das Tempo ist eine lineare Funktion der Zeit
    const TempoMap tempoMap(132.0, 4, {TempoPoint{0.0, 132.0, 2}, TempoPoint{32.0, 66.0, 2}});
    const double t0 = tempoMap.msAt(0.0);
    const double t1 = tempoMap.msAt(32.0);
    for (const double share : {0.1, 0.25, 0.5, 0.9})
    {
        const double s = tempoMap.stepAtMs(t0 + share * (t1 - t0));
        CHECK(tempoMap.bpmAt(s) == doctest::Approx(132.0 + share * (66.0 - 132.0)).epsilon(1e-10));
    }
}

TEST_CASE("SPT-3 Tempo map: inversion; jump; accelerando")
{
    // eine Spur mit allem: Vorgabe 120, rit. nach 90 (q 3), Fermate als Sprung auf 45 und zurueck
    // (TP1-2 a), accel. nach 150 (q 1), dann fest
    const std::vector<TempoPoint> points{
        TempoPoint{16.0, 120.0, 3}, TempoPoint{32.0, 90.0, 3}, TempoPoint{40.0, 90.0, 3},
        TempoPoint{40.0, 45.0, 3},  TempoPoint{46.0, 45.0, 3}, TempoPoint{46.0, 90.0, 1},
        TempoPoint{64.0, 150.0, 2},
    };
    std::vector<TempoPoint> sanitized = points;
    sanitizeTempo(sanitized, kBpmMin, kBpmMax);
    CHECK(sanitized == points);
    const TempoMap tempoMap(120.0, 4, sanitized);

    // Sprung: links das alte, rechts das neue Tempo; die Zeit laeuft stetig
    CHECK(tempoMap.bpmAt(39.999) == doctest::Approx(90.0));
    CHECK(tempoMap.bpmAt(40.0) == 45.0);
    CHECK(tempoMap.bpmAt(46.0) == 90.0);
    CHECK(tempoMap.msAt(40.0) == doctest::Approx(tempoMap.msAt(40.0 - 1e-9)).epsilon(1e-9));
    // die Fermate: sechs Schritte bei 45 statt 90 — doppelt so lang
    CHECK(tempoMap.msAt(46.0) - tempoMap.msAt(40.0) == doctest::Approx(6.0 * 60000.0 / 45.0 / 4.0).epsilon(1e-12));
    // Accelerando wird schneller
    CHECK(tempoMap.stepMsAt(50.0) < tempoMap.stepMsAt(47.0));
    CHECK(tempoMap.bpmAt(100.0) == 150.0);

    // die Zeit steigt streng, die Umkehrung trifft
    double previous = -1.0;
    for (double s = 0.0; s <= 120.0; s += 0.37)
    {
        const double t = tempoMap.msAt(s);
        CHECK(t > previous);
        previous = t;
        CHECK(tempoMap.stepAtMs(t) == doctest::Approx(s).epsilon(1e-9));
        // Frames sind Millisekunden mal Rate
        CHECK(tempoMap.frameAt(s, 48000) == doctest::Approx(t * 48.0).epsilon(1e-12));
    }
    // dauerMs ist die Differenz
    CHECK(tempoMap.durationMs(20.0, 30.0) == doctest::Approx(tempoMap.msAt(50.0) - tempoMap.msAt(20.0)).epsilon(1e-12));

    // die Ableitung: die Laenge eines Schritts an der Stelle
    for (const double s : {20.0, 35.0, 43.0, 50.0, 70.0})
    {
        const double h = 1e-4;
        const double derivative = (tempoMap.msAt(s + h) - tempoMap.msAt(s - h)) / (2.0 * h);
        CHECK(tempoMap.stepMsAt(s) == doctest::Approx(derivative).epsilon(1e-6));
    }
}

TEST_CASE("SPT-3 a loop with a lane: strike times and tone durations at their position")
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
    Channel channel;
    LoopClip clip;
    clip.pattern = QStringLiteral("A");
    clip.repeats = 2;
    channel.clips.push_back(clip);
    loop.channels.push_back(channel);
    loop.tempo = {TempoPoint{16.0, 120.0, 3}, TempoPoint{48.0, 60.0, 3}};
    loop.sanitize();
    REQUIRE(loop.tempo.size() == 2);

    constexpr int rate = 48000;
    const TempoMap tempoMap = loop.timeline();
    const Procedure procedure = plane(loop, rate, {}, {});
    std::vector<std::int64_t> frames;
    for (const Voice& voice : procedure.voices)
        for (const Strike& strike : voice.strikes) frames.push_back(strike.frame);
    std::sort(frames.begin(), frames.end());
    REQUIRE(frames.size() == 32);
    for (std::size_t i = 0; i < frames.size(); ++i)
        CHECK(frames[i] == std::llround(tempoMap.frameAt(4.0 * static_cast<double>(i), rate)));
    // vor der Rampe ein Schlag bei 120 (0,5 s), danach einer bei 60 (1 s)
    CHECK(frames[1] - frames[0] == 24000);
    CHECK(frames[20] - frames[19] == 48000);
    CHECK(procedure.passFrames == std::llround(tempoMap.frameAt(128.0, rate)));
    CHECK(loop.passMs() == doctest::Approx(tempoMap.msAt(128.0)).epsilon(1e-12));

    // die Dauer eines Tons an seiner Stelle: zwei Schritte bei 120 sind 250 ms, bei 60 500 ms
    CHECK(toneInClip(loop, loop.pattern[0], 2, 0, 0, false, 0).durationMs == 250);
    CHECK(toneInClip(loop, loop.pattern[0], 2, 1, 0, false, 0).durationMs == 500);
    // in der Rampe dazwischen
    const int center = toneInClip(loop, loop.pattern[0], 2, 0, 8, false, 0).durationMs;
    CHECK(center > 250);
    CHECK(center < 500);
    CHECK(center == static_cast<int>(std::lround(tempoMap.msAt(34.0) - tempoMap.msAt(32.0))));
    // die Namen der Toene: je Vorkommen, mit beiden Dauern
    const QStringList names = loop.soundNames();
    CHECK(names.size() > 2);

    // ohne Spur: dieselben Schlaege wie bis Fassung 19
    Loop fixed = loop;
    fixed.tempo.clear();
    const Procedure without = plane(fixed, rate, {}, {});
    for (const Voice& voice : without.voices)
        for (const Strike& strike : voice.strikes) CHECK(strike.frame % 24000 == 0);
}

TEST_CASE("SPT-3 echo glides with the tempo")
{
    // ein Viertel als Echo-Zeit: bei 120 BPM 24000 Abtastwerte, bei 60 48000
    ClipEcho values;
    values.an = true;
    values.time = EchoTime::Quarter;
    values.feedback = 0.0;
    values.damping = 0.0;
    values.mix = 1.0;
    constexpr int rate = 48000;

    const auto firstRepeat = [&](EchoEffect& echo, double bpm) {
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
        int peak = -1;
        float highest = 0.0f;
        for (int f = 1; f < 60000; ++f)
            if (block[static_cast<std::size_t>(2 * f)] > highest)
            {
                highest = block[static_cast<std::size_t>(2 * f)];
                peak = f;
            }
        return peak;
    };

    EchoEffect fixed;
    fixed.setUp(values, rate, 120.0);
    CHECK(fixed.delay() == 24000);

    EchoEffect sliding;
    sliding.setUp(values, rate, 120.0, 60.0);
    CHECK(firstRepeat(sliding, 120.0) == 24000);
    sliding.clear();
    CHECK(firstRepeat(sliding, 60.0) == 48000);
    sliding.clear();
    CHECK(firstRepeat(sliding, 80.0) == 36000);
}

TEST_CASE("SPT-3 excerpt of the lane (Play pattern; Freeze)")
{
    const std::vector<TempoPoint> lane{TempoPoint{16.0, 120.0, 2}, TempoPoint{48.0, 60.0, 2}, TempoPoint{64.0, 60.0, 3},
                                       TempoPoint{64.0, 90.0, 3}};
    const TempoMap whole(100.0, 4, lane);
    // ohne Spur nichts
    CHECK(tempoExcerpt({}, 100.0, 4, 10.0, 20.0) == TempoExcerpt{100.0, {}});
    // vor der Rampe: die Vorgabe, die Punkte verschoben
    for (const auto& [from, to] : std::vector<std::pair<double, double>>{{0.0, 32.0}, {24.0, 40.0}, {40.0, 80.0}, {8.0, 100.0}})
    {
        CAPTURE(from);
        CAPTURE(to);
        const TempoExcerpt out = tempoExcerpt(lane, 100.0, 4, from, to);
        const TempoMap part(out.bpm, 4, out.points);
        // im Ausschnitt laeuft die Zeit wie in der ganzen Spur
        for (double s = from; s <= to; s += 1.25)
            CHECK(part.msAt(s - from) == doctest::Approx(whole.msAt(s) - whole.msAt(from)).epsilon(1e-10));
        CHECK(part.bpmAt(0.0) == doctest::Approx(whole.bpmAt(from)).epsilon(1e-12));
    }
}

TEST_CASE("SPT3-1 a: Wave clip with Follow tempo stretches continuously by the lane")
{
    // die Datei: bei 120 BPM auf jedem Schlag (24000 Abtastwerte) ein kurzer Ton 1 kHz, 16 Schlaege
    constexpr int rate = 48000;
    std::vector<float> file(2 * 16 * 24000, 0.0f);
    for (int strike = 0; strike < 16; ++strike)
        for (int i = 0; i < 480; ++i)
        {
            const auto w = static_cast<float>(0.8 * std::sin(2.0 * 3.14159265358979 * 1000.0 * i / rate));
            file[static_cast<std::size_t>(2 * (strike * 24000 + i))] = w;
            file[static_cast<std::size_t>(2 * (strike * 24000 + i) + 1)] = w;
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
    Channel channel;
    LoopClip clip;
    clip.pattern = QStringLiteral("W");
    channel.clips.push_back(clip);
    loop.channels.push_back(channel);
    loop.tempo = {TempoPoint{16.0, 120.0, 3}, TempoPoint{48.0, 60.0, 3}};

    const WaveSound k = waveSoundOf(loop, loop.pattern[0], 0, 0);
    CHECK(k.laneBpm == 120.0);
    CHECK(k.referenceBpm == 120.0);
    CHECK(k.stretched());
    // der Name zerlegt sich wieder
    WaveSound back;
    REQUIRE(parseWaveSound(waveSoundName(k), back));
    CHECK(back == k);
    // die Laenge der Wiederholung an ihrer Stelle
    const TempoMap tempoMap = loop.timeline();
    CHECK(k.lengthMs == doctest::Approx(tempoMap.msAt(64.0)).epsilon(1e-12));

    // Gemessen am Schwerpunkt der Energie jedes Tons (Fenster ±2400 um die Stelle): der Dehner
    // verschmiert den Anfang eines Tons (Vorecho), eine Schwelle loeste bei doppelter Dehnung
    // schon mit dem Weg bis Fassung 19 rund 19 ms zu frueh aus. Soll: die Mitte des Tons, also
    // Schritt 4 · Schlag + 0,04 (480 Abtastwerte der Datei = 0,08 Schritte zum Bezugstempo).
    const auto centroid = [](const Sound& kl, std::int64_t um) {
        const auto n = static_cast<std::int64_t>(kl.data.size() / 2);
        double sum = 0.0;
        double weighted = 0.0;
        for (std::int64_t f = std::max<std::int64_t>(0, um - 2400); f < std::min(n, um + 2400); ++f)
        {
            const double e = static_cast<double>(kl.data[static_cast<std::size_t>(2 * f)]) * kl.data[static_cast<std::size_t>(2 * f)];
            sum += e;
            weighted += e * static_cast<double>(f);
        }
        return sum > 0.0 ? weighted / sum : -1.0;
    };
    // die Gegenprobe: fest 60 zum Bezug 120 (doppelte Dehnung), der Weg bis Fassung 19 — ihre
    // groesste Abweichung ist, was der Dehner selbst beitraegt
    Loop slow = loop;
    slow.tempo.clear();
    slow.bpm = 60.0;
    const Sound counterpart = computeWave(waveSoundOf(slow, slow.pattern[0]), file, rate);
    const TempoMap tempoMap60(60.0, 4);
    double stretcherItself = 0.0;
    for (int strike = 0; strike < 15; ++strike)
    {
        const double target = tempoMap60.frameAt(4.0 * strike + 0.04, rate);
        stretcherItself = std::max(stretcherItself, std::abs(centroid(counterpart, std::llround(target)) - target));
    }
    MESSAGE("time stretcher alone (fixed, stretched to double): " << stretcherItself << " samples");
    CHECK(stretcherItself < 480.0);  // der Dehner selbst haelt die Mitte auf 10 ms

    const Sound sound = computeWave(k, file, rate);
    for (int strike = 0; strike < 15; ++strike)
    {
        CAPTURE(strike);
        const double target = tempoMap.frameAt(4.0 * strike + 0.04, rate);
        const double actual = centroid(sound, std::llround(target));
        REQUIRE(actual >= 0.0);
        // auf die Abweichung des Dehners selbst und 5 ms dazu
        CHECK(std::abs(actual - target) <= stretcherItself + 240.0);
    }

    // ohne Spur: ein Faktor wie bis Fassung 19, kein Ausschnitt
    Loop fixed = loop;
    fixed.tempo.clear();
    const WaveSound without = waveSoundOf(fixed, fixed.pattern[0]);
    CHECK(without.laneBpm == 0.0);
    CHECK(without.tempo == 1.0);
    CHECK_FALSE(without.stretched());
    // die Klaenge des Loops: je Wiederholung einer
    loop.channels[0].clips[0].repeats = 2;
    int waves = 0;
    for (const QString& name : loop.soundNames())
        if (isWaveSound(name)) ++waves;
    CHECK(waves == 2);
}

TEST_CASE("SPT-3 Tempo lane: sanitize and in the file")
{
    std::vector<TempoPoint> points{
        TempoPoint{8.0, 1000.0, 7},  TempoPoint{-3.0, 90.0, 0}, TempoPoint{4.0, 80.0, 2},
        TempoPoint{4.0, 70.0, 3},    TempoPoint{4.0, 60.0, 1},  TempoPoint{12.0, 100.0, 2},
        TempoPoint{12.0, 100.0, 1},
    };
    CHECK(sanitizeTempo(points, kBpmMin, kBpmMax));
    const std::vector<TempoPoint> target{
        TempoPoint{0.0, 90.0, 1},  TempoPoint{4.0, 80.0, 2}, TempoPoint{4.0, 60.0, 1},
        TempoPoint{8.0, kBpmMax, 3}, TempoPoint{12.0, 100.0, 1},
    };
    CHECK(points == target);
    CHECK_FALSE(sanitizeTempo(points, kBpmMin, kBpmMax));

    Loop loop;
    loop.bpm = 66.0;
    loop.tempo = target;
    const QJsonObject json = alsJson(loop);
    CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
    REQUIRE(json.value(QStringLiteral("tempo")).isArray());
    CHECK(json.value(QStringLiteral("tempo")).toArray().size() == 5);
    Loop back;
    REQUIRE(fromJson(json, back));
    CHECK(back.tempo == target);
    CHECK(back.timeline().msAt(20.0) == loop.timeline().msAt(20.0));

    // leer immer geschrieben; eine Datei ohne `tempo` liest sich fest
    Loop fixed;
    QJsonObject without = alsJson(fixed);
    CHECK(without.value(QStringLiteral("tempo")).toArray().isEmpty());
    REQUIRE(without.contains(QStringLiteral("tempo")));
    without.remove(QStringLiteral("tempo"));
    Loop loaded;
    loaded.tempo = target;
    REQUIRE(fromJson(without, loaded));
    CHECK(loaded.tempo.empty());
    CHECK(loaded.timeline().fixed());
}

namespace
{

/// Ein Loop fuer SPT-4: Muster A (ein Takt, vier Viertel), Clips an Takt 0 und 4; ohne Spur.
Loop loopWithTwoClips(double bpm)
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
    Channel channel;
    channel.clips.push_back(LoopClip{QStringLiteral("A"), 0, 1});
    channel.clips.push_back(LoopClip{QStringLiteral("A"), 4, 1});
    loop.channels.push_back(channel);
    loop.sanitize();
    return loop;
}

/// Was in den Abdruck eingeht (ohne die Inhalte der Dateien): die Fassung als JSON und die Namen der Klaenge.
QByteArray fingerprintInputs(const Loop& loop, ClipPlace place)
{
    const std::optional<Loop> version = fingerprintVersion(loop, place, {});
    if (!version) return {};
    return QJsonDocument(alsJson(*version)).toJson(QJsonDocument::Compact) + '|' +
           version->soundNames().join(QLatin1Char('|')).toUtf8();
}

}  // namespace

TEST_CASE("SPT-4 Freeze fingerprint: the excerpt of the lane that the clip hears (TP1-4 a)")
{
    // rit. 120 -> 90 von Takt 2 bis 3 (Schritte 32 … 48), danach 90: der Clip an Takt 4 hoert nur 90
    Loop loop = loopWithTwoClips(120.0);
    loop.tempo = {TempoPoint{32.0, 120.0, 3}, TempoPoint{48.0, 90.0, 3}};
    loop.sanitize();
    REQUIRE(loop.tempo.size() == 2);

    const std::optional<Loop> back = fingerprintVersion(loop, ClipPlace{0, 4}, {});
    REQUIRE(back);
    CHECK(back->bpm == 90.0);
    CHECK(back->tempo.empty());
    CHECK(back->channels.front().clips.front().startBar == 0);
    // ... gleich dem Clip in einem Loop mit festem Tempo 90: sie teilen eine Datei
    const QByteArray at90 = fingerprintInputs(loopWithTwoClips(90.0), ClipPlace{0, 0});
    CHECK(fingerprintInputs(loop, ClipPlace{0, 4}) == at90);
    // der vordere hoert 120 — wie im festen Loop mit 120
    CHECK(fingerprintInputs(loop, ClipPlace{0, 0}) == fingerprintInputs(loopWithTwoClips(120.0), ClipPlace{0, 0}));

    // ein Punkt ausserhalb friert nicht neu ein ...
    Loop different = loop;
    different.tempo = {TempoPoint{24.0, 120.0, 2}, TempoPoint{40.0, 90.0, 1}};
    different.sanitize();
    CHECK(fingerprintInputs(different, ClipPlace{0, 4}) == at90);
    Loop behind = loop;
    behind.tempo.push_back(TempoPoint{96.0, 90.0, 3});  // ein Sprung auf 60 an Takt 6, hinter dem Clip
    behind.tempo.push_back(TempoPoint{96.0, 60.0, 3});
    behind.sanitize();
    CHECK(fingerprintInputs(behind, ClipPlace{0, 4}) == at90);
    // ... einer im Clip schon
    Loop inside = loop;
    inside.tempo.push_back(TempoPoint{72.0, 90.0, 3});  // ein Sprung auf 100 mitten im Clip
    inside.tempo.push_back(TempoPoint{72.0, 100.0, 3});
    inside.sanitize();
    const std::optional<Loop> withPoint = fingerprintVersion(inside, ClipPlace{0, 4}, {});
    REQUIRE(withPoint);
    CHECK(withPoint->bpm == 90.0);
    REQUIRE_FALSE(withPoint->tempo.empty());
    CHECK(withPoint->timeline().bpmAt(8.0) == doctest::Approx(inside.timeline().bpmAt(72.0)).epsilon(1e-12));
    CHECK(fingerprintInputs(inside, ClipPlace{0, 4}) != at90);

    // mit einem Echo reicht der Ausschnitt ueber den Nachklang: der Punkt dahinter friert neu ein
    ClipEcho echo;
    echo.an = true;
    for (Loop* l : {&loop, &behind}) l->channels[0].clips[1].effects.series = {echo};
    CHECK(fingerprintInputs(behind, ClipPlace{0, 4}) != fingerprintInputs(loop, ClipPlace{0, 4}));
    // ... ausgeschaltet nicht
    for (Loop* l : {&loop, &behind}) l->channels[0].clips[1].effectsOn = false;
    CHECK(fingerprintInputs(behind, ClipPlace{0, 4}) == fingerprintInputs(loop, ClipPlace{0, 4}));

    // ohne Spur unveraendert: Vorgabe und keine Punkte
    const std::optional<Loop> fixed = fingerprintVersion(loopWithTwoClips(120.0), ClipPlace{0, 4}, {});
    REQUIRE(fixed);
    CHECK(fixed->bpm == 120.0);
    CHECK(fixed->tempo.empty());
}

TEST_CASE("SPT-4 Composer: length and pass from the lane (TP1-6 a)")
{
    // rit. 120 -> 60 ueber den Loop (fuenf Takte, Clips an 0 und 4): die Laenge ist die Dauer aus der Spur
    Loop loop = loopWithTwoClips(120.0);
    loop.tempo = {TempoPoint{16.0, 120.0, 3}, TempoPoint{80.0, 60.0, 3}};
    loop.sanitize();
    constexpr int rate = 48000;
    const TempoMap tempoMap = loop.timeline();
    const double target = tempoMap.msAt(static_cast<double>(loop.passSteps()));
    CHECK(loop.passMs() == doctest::Approx(target).epsilon(1e-12));
    CHECK(target > loop.passSteps() * 60000.0 / 120.0 / 4.0 + 1000.0);  // laenger als fest bei 120

    // die Laenge im Composer (Song) und der Durchlauf des Klangerzeugers (Tonfuehrung)
    const TrackInfo song = loopAlsSong(loop, QStringLiteral("x.lvloop"), rate);
    CHECK(song.durationMs == static_cast<int>(std::lround(target)));
    const auto program = buildProgram(loop, rate, nullptr, {});
    REQUIRE(program != nullptr);
    CHECK(program->procedure.passFrames == std::llround(tempoMap.frameAt(loop.passSteps(), rate)));

    // jeder Durchlauf spielt die Spur von vorn: die Schlaege des Clips an Takt 4 liegen im Durchlauf an
    // derselben Stelle, wie oft er auch wiederholt — zwei Loops mit gleicher Spur laufen zusammen
    const Procedure procedure = plane(loop, rate, {}, {});
    std::vector<std::int64_t> frames;
    for (const Voice& voice : procedure.voices)
        for (const Strike& strike : voice.strikes) frames.push_back(strike.frame);
    std::sort(frames.begin(), frames.end());
    REQUIRE(frames.size() == 8);
    CHECK(frames[4] == std::llround(tempoMap.frameAt(64.0, rate)));
    for (const std::int64_t f : frames) CHECK(f < procedure.passFrames);
}
