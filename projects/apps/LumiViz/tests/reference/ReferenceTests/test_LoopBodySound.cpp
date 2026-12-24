/**
 ****************************************************************************************
 * @file   test_LoopKoerperKlang.cpp
 * @brief  Loop, Stufe 31c-7: die Antwort des Bodens und der Messteil (docs/audio/
 *         Spielweisen_Konzept.md §4.1, Entscheide Patrik S149/S150: AW1 a, FT1 a, PG1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung; der Steinway wird vom Arbeitsordner aus gelesen (die
 * Test-Exe aus dem Projekt-Root starten).
 *
 * - Ein Einmassenschwinger: die Antwort als Zeitreihe gegen die geschlossene Loesung
 *   a·(g''(t) + δ(t)), g(t) = e^(−σt) sin(ω_d t)/ω_d; der Weg Kraft → Druck.
 * - Die Laenge der Antwort am Steinway (AW1 a: tiefste Mode 38 Hz, η 1,1 % → rund 5 s); eine Mode, die 22 s
 *   klingt (AW2 a, S151: keine Grenze 8 s mehr); die schnelle Antwort auf dem Raster gegen die exakte (AW3-1 a,
 *   S151) an jedem mitgelieferten Koerper, unter −80 dB der Spitze.
 * - Der Vorlauf der Antwort (VB1 a, S225): 20 ms vor t = 0 gehoeren zu ihr; davor bleibt sie an jedem mitgelieferten
 *   Koerper unter −60 dB der Spitze, und mit ihm ist ihre Summe (die Antwort auf eine statische Kraft) klein.
 * - Ein Ton durch den Boden (Schritt 3): um die Antwort laenger, Stereo (Hoerorte `left`/`right`),
 *   links gleich der Faltung von Hand, die Antwort beim zweiten Ton aus dem Tonspeicher, ein
 *   fehlender Koerper aendert nichts. Leert den Tonspeicher vorher und nachher.
 * - „Body not found“ (SB1 a): ein Instrument in einem Wegwerf-Ordner, dessen Koerper es nicht gibt —
 *   der Bericht des Tonauftrags sagt es einmal, der Ton klingt ohne Boden.
 * - `LUMIVIZ_31C_WAV=<Ordner>` legt Hoerproben ab (ZA1 a, VA1 a: A0, C2, C4, C6, C8 bei mf, C4 bei pp/mf/ff;
 *   Familie Steinway ohne Boden, mit Boden und mit den zwei Glasboeden durch das Instrument; Familie MAESSTRO
 *   RP gegen MP1–MP3 ueber die Bausteine) mit einer Liste `liste.txt` — Patrik hoert sie gesammelt spaeter.
 * - **Messteil** nur mit `LUMIVIZ_31C7_MESSUNG=1` (Release-clang, einige Minuten): Zeit und Speicher je
 *   Antwort, Rechenzeit der Faltung je Ton, Schalldruck am Hoerort fuer alle 88 Tasten bei der
 *   hoechsten Anschlagstufe → der Wert von `kSchalldruckBezug` (PG1 a). Meldet nur Zahlen. Seit S151 (31c-8)
 *   fuer jeden mitgelieferten Koerper, mit dem lautesten Ton in dBFS beim festen Bezug (Kipppunkt von PG1 a).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentBody/Response.hpp"
#include "loop/Soundboard.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"
#include "InstrumentModels/hammer/BackReaction.hpp"
#include "loop/Instrument.hpp"
#include "loop/Recording.hpp"  // schreibeWav
#include "loop/Kit.hpp"
#include "loop/Body.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneCache.hpp"
#include "GrandPianoLayer.hpp"
#include "FakeTone.hpp"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtGlobal>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <future>
#include <numbers>
#include <vector>

using namespace lumi::loop;
using namespace lumi::core_models::hammer;
namespace kp = lumi::body;

namespace
{

double secondsSince(std::chrono::steady_clock::time_point t)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
}

}  // namespace

TEST_CASE("Loop body 31c-7 response: a single-mass oscillator")
{
    // eine Mode bei 100 Hz, η = 2 %, φ = 2, G = 0,5: H = φG·(−ω²)/(ω_n² − ω² + jηω_nω)
    kp::ModeInBody m;
    m.frequencyHz = 100.0;
    m.lossFactor = 0.02;
    m.atBridgePoint = {2.0};
    m.radiation = {std::complex<double>(0.5, 0.0)};
    const std::vector<kp::ModeInBody> modes{m};
    const int rate = 48000;
    const double t = 1.0 / rate;
    const std::vector<double> withPreRoll = soundboardResponse(modes, 0, 0, rate, 1.0);
    const std::size_t before = soundboardPreRoll(rate);
    REQUIRE(before == 960);  // 20 ms (VB1 a)
    REQUIRE(withPreRoll.size() == before + static_cast<std::size_t>(rate));
    // mit reellem G ist die Antwort kausal: vor t = 0 nur das Nachschwingen des Sprungs (unter 1 % des ersten Werts)
    double previous = 0.0;
    for (std::size_t k = 0; k + 1 < before; ++k) previous = std::max(previous, std::abs(withPreRoll[k]));
    MESSAGE("Single-mass oscillator before t = 0: largest value ", previous, " (without the last one before the jump)");
    CHECK(previous < 0.01);
    const std::vector<double> h(withPreRoll.begin() + static_cast<std::ptrdiff_t>(before), withPreRoll.end());
    // geschlossen: g'' = e^(−σt)·((σ² − ω_d²) sin ω_d t − 2σω_d cos ω_d t)/ω_d, je Abtastwert mal T
    const double wn = 2.0 * std::numbers::pi * 100.0, sigma = 0.5 * 0.02 * wn, wd = wn * std::sqrt(1.0 - 0.0001);
    // g'' springt bei t = 0 um 2σ; das bandbegrenzte Signal gibt den Sprung mit einem Nachschwingen wieder,
    // das wie 1/k abklingt (bei k = 1 rund 0,6 % des groessten Werts) — verglichen wird ab 1 ms, dort
    // rund 10⁻⁴; die ersten Werte werden berichtet
    double largest = 0.0, errorText = 0.0, errorStart = 0.0;
    std::size_t wo = 0;
    for (std::size_t k = 1; k < 4800; ++k)
    {
        const double tk = static_cast<double>(k) * t;
        const double g2 = std::exp(-sigma * tk) * ((sigma * sigma - wd * wd) * std::sin(wd * tk) - 2.0 * sigma * wd * std::cos(wd * tk)) / wd;
        const double target = 1.0 * g2 * t;
        largest = std::max(largest, std::abs(target));
        if (k < 48)
            errorStart = std::max(errorStart, std::abs(h[k] - target));
        else if (std::abs(h[k] - target) > errorText)
        {
            errorText = std::abs(h[k] - target);
            wo = k;
        }
    }
    MESSAGE("Single-mass oscillator: largest error from 1 ms on ", errorText / largest, " of the largest value (at k = ", wo,
            "), before that ", errorStart / largest);
    CHECK(errorText < 1e-3 * largest);
    // der Stoss traegt a·δ: der erste Wert ist rund φG = 1
    CHECK(h[0] == doctest::Approx(1.0).epsilon(0.01));
    // Kraft → Druck: ein Impuls von einer Einheit (kHammerKraftBezug N) gibt die Antwort mal 200
    std::vector<float> impulse(10, 0.0f);
    impulse[0] = 1.0f;
    const std::vector<double> p = soundPressure(impulse, withPreRoll, rate);
    REQUIRE(p.size() == impulse.size() + h.size() - 1);
    for (std::size_t k = 0; k < 1000; ++k) CHECK(p[k] == doctest::Approx(kHammerForceReference * h[k]).epsilon(1e-9).scale(1e-9));
}

TEST_CASE("Loop body 31c-7 response: length on the Steinway")
{
    kp::Body body;
    REQUIRE_MESSAGE(loadBody(QStringLiteral("asset/loop/instrument_bodies/steinway_d.lvinstbody"), body),
                    "start the test exe from the project root");
    const double length = kp::responseLengthS(allModes(body));
    MESSAGE("Length of the response on the Steinway: ", length, " s");
    // bis S160 ueber 4 s (langsamste Mode 38 Hz mit eta 1,1 %); seit HU4-1 a faellt sie mit eta 3 % — rund 1,9 s
    CHECK(length > 1.5);
    CHECK(length <= 4.0);
    CHECK(bridgePointOf(body, 21) == 0);
    CHECK(bridgePointOf(body, 108) == 87);
    CHECK(bridgePointOf(body, 20) == -1);
}

TEST_CASE("Loop body 31c-8 response fast against exact (AW3-1 a)")
{
    // das Raster mit exaktem Kern schmaler Resonanzen gegen jede Mode an jedem Punkt — an jedem mitgelieferten Koerper,
    // je an zwei Stegpunkten und beiden Hoerorten, mit der vollen Laenge und den gezogenen Moden wie in der App:
    // groesster Fehler unter −80 dB der Spitze
    const QDir folder(QStringLiteral("asset/loop/instrument_bodies"));
    const QStringList names = folder.entryList({QStringLiteral("*.lvinstbody")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(names.size() >= 3, "start the test exe from the project root");
    const int rate = 48000;
    for (const QString& name : names)
    {
        CAPTURE(name.toStdString());
        kp::Body body;
        REQUIRE(loadBody(folder.filePath(name), body));
        const std::vector<kp::ModeInBody> modes = allModes(body);
        const std::size_t n = lumi::core_models::powerOfTwoFrom(static_cast<std::size_t>(std::ceil(kp::responseLengthS(modes) * rate)));
        double timeExact = 0.0, timeFast = 0.0, worst = 0.0;
        // die Tasten 30 und 80, wo der Koerper sie hat (Fluegel); sonst sein erster und letzter Stegpunkt (Oud: 36, 60)
        REQUIRE_FALSE(body.bridgeKeys.empty());
        REQUIRE_FALSE(body.listeningPoints.empty());
        const bool both = bridgePointOf(body, 30) >= 0 && bridgePointOf(body, 80) >= 0;
        const int keys[2] = {both ? 30 : body.bridgeKeys.front(), both ? 80 : body.bridgeKeys.back()};
        int responses = 0;
        for (const int key : keys)
            for (std::size_t o = 0; o < std::min<std::size_t>(2, body.listeningPoints.size()); ++o)
            {
                REQUIRE(bridgePointOf(body, key) >= 0);
                ++responses;
                const auto j = static_cast<std::size_t>(bridgePointOf(body, key));
                auto t0 = std::chrono::steady_clock::now();
                const auto exact = kp::responseSpectrumExact(modes, j, o, rate, n);
                timeExact += secondsSince(t0);
                t0 = std::chrono::steady_clock::now();
                const auto fast = kp::responseSpectrum(modes, j, o, rate, n);
                timeFast += secondsSince(t0);
                REQUIRE(fast.size() == exact.size());
                double peak = 0.0, errorText = 0.0;
                for (std::size_t k = 0; k < exact.size(); ++k)
                {
                    peak = std::max(peak, std::abs(exact[k]));
                    errorText = std::max(errorText, std::abs(fast[k] - exact[k]));
                }
                worst = std::max(worst, errorText / peak);
            }
        MESSAGE(name.toStdString(), ": FFT ", n, ", largest error ", 20.0 * std::log10(worst), " dB of the peak; exact ",
                timeExact / responses, " s, fast ", timeFast / responses, " s per response (", timeExact / timeFast, "x)");
        CHECK(worst > 0.0);  // eine Antwort aus lauter Nullen prueft nichts
        CHECK(worst < 1e-4);
    }
}

TEST_CASE("Loop body 31c-8 response: longer than 8 s (AW2 a)")
{
    // eine Mode bei 20 Hz, η = 0,5 % (wie die tiefste des duennen Glasbodens): bis −60 dB rund 22 s — die Antwort
    // reicht so weit (keine Grenze 8 s mehr), und am Anfang faltet sich nichts vom Ende zurueck
    kp::ModeInBody m;
    m.frequencyHz = 20.0;
    m.lossFactor = 0.005;
    m.atBridgePoint = {2.0};
    m.radiation = {std::complex<double>(0.5, 0.0)};
    const std::vector<kp::ModeInBody> modes{m};
    const double wn = 2.0 * std::numbers::pi * 20.0, sigma = 0.5 * 0.005 * wn;
    const double length = kp::responseLengthS(modes);
    CHECK(length == doctest::Approx(std::log(1000.0) / sigma));
    CHECK(length > 20.0);
    const int rate = 8000;  // eine kleine Rate genuegt fuer 20 Hz und haelt den Fall kurz
    const double t = 1.0 / rate;
    const std::vector<double> withPreRoll = soundboardResponse(modes, 0, 0, rate, length);
    const std::size_t before = soundboardPreRoll(rate);
    REQUIRE(withPreRoll.size() == before + static_cast<std::size_t>(std::ceil(length * rate)));
    const std::vector<double> h(withPreRoll.begin() + static_cast<std::ptrdiff_t>(before), withPreRoll.end());
    // gegen die geschlossene Loesung (wie beim Einmassenschwinger) in der ersten Sekunde und um 8 s, ab 1 ms
    const double wd = wn * std::sqrt(1.0 - 0.005 * 0.005 / 4.0);
    double largest = 0.0, errorText = 0.0;
    for (const auto& [from, to] : {std::pair{8, rate}, std::pair{8 * rate - 400, 8 * rate + 400}})
        for (int k = from; k < to; ++k)
        {
            const double tk = k * t;
            const double target =
                std::exp(-sigma * tk) * ((sigma * sigma - wd * wd) * std::sin(wd * tk) - 2.0 * sigma * wd * std::cos(wd * tk)) / wd * t;
            largest = std::max(largest, std::abs(target));
            errorText = std::max(errorText, std::abs(h[static_cast<std::size_t>(k)] - target));
        }
    MESSAGE("Response ", length, " s; largest error against the closed-form solution ", errorText / largest, " of the largest value");
    CHECK(errorText < 1e-3 * largest);
    // um 8 s klingt sie noch deutlich (rund −22 dB des Anfangs) — frueher endete sie dort
    double um8 = 0.0;
    for (int k = 8 * rate - 400; k < 8 * rate + 400; ++k) um8 = std::max(um8, std::abs(h[static_cast<std::size_t>(k)]));
    CHECK(um8 > 0.05 * largest);
}

TEST_CASE("Loop body pre-roll of the response (VB1 a)")
{
    // an jedem mitgelieferten Koerper, je an zwei Stegpunkten und beiden Hoerorten: die Antwort auf 0,5 s mehr gerechnet —
    // was vor t = 0 liegt, steht am Ende der periodischen Antwort. Vor −20 ms (dem Vorlauf) bleibt sie unter −60 dB der
    // Spitze; die Summe der Antwort mit Vorlauf (= H(0), die Antwort auf eine statische Kraft) ist klein gegen die ohne
    const QDir folder(QStringLiteral("asset/loop/instrument_bodies"));
    const QStringList names = folder.entryList({QStringLiteral("*.lvinstbody")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(names.size() >= 3, "start the test exe from the project root");
    const int rate = 48000;
    const std::size_t before = soundboardPreRoll(rate);
    const auto space = static_cast<std::size_t>(rate / 2);
    for (const QString& name : names)
    {
        CAPTURE(name.toStdString());
        kp::Body body;
        REQUIRE(loadBody(folder.filePath(name), body));
        const std::vector<kp::ModeInBody> modes = allModes(body);
        const double lengthS = kp::responseLengthS(modes);
        const auto frames = static_cast<std::size_t>(std::ceil(lengthS * rate));
        const std::size_t n = lumi::core_models::powerOfTwoFrom(frames + space);
        REQUIRE_FALSE(body.bridgeKeys.empty());
        const bool both = bridgePointOf(body, 30) >= 0 && bridgePointOf(body, 80) >= 0;
        const int keys[2] = {both ? 30 : body.bridgeKeys.front(), both ? 80 : body.bridgeKeys.back()};
        double early = 0.0, energyBefore = 0.0, sumWithout = 0.0, sumWith = 0.0;
        for (const int key : keys)
            for (std::size_t o = 0; o < std::min<std::size_t>(2, body.listeningPoints.size()); ++o)
            {
                const auto j = static_cast<std::size_t>(bridgePointOf(body, key));
                std::vector<double> time(n);
                lumi::core_models::fft().backward(kp::responseSpectrum(modes, j, o, rate, n), time);
                double peak = 0.0, previous = 0.0, ev = 0.0, en = 0.0;
                for (std::size_t k = 0; k < frames; ++k) peak = std::max(peak, std::abs(time[k]));
                for (std::size_t k = n - space; k < n - before; ++k) previous = std::max(previous, std::abs(time[k]));
                for (std::size_t k = n - before; k < n; ++k) ev += time[k] * time[k];
                for (std::size_t k = 0; k < before; ++k) en += time[k] * time[k];
                early = std::max(early, previous / peak);
                energyBefore = std::max(energyBefore, ev / en);
                // die Antwort, wie das Programm sie nimmt: mit Vorlauf, und ohne ihn (bis S224)
                const std::vector<double> h = soundboardResponse(modes, j, o, rate, lengthS);
                REQUIRE(h.size() == before + frames);
                double without = 0.0, with = 0.0;
                for (std::size_t k = 0; k < h.size(); ++k)
                {
                    with += h[k];
                    if (k >= before) without += h[k];
                }
                sumWithout = std::max(sumWithout, std::abs(without));
                sumWith = std::max(sumWith, std::abs(with));
            }
        MESSAGE(name.toStdString(), ": before −20 ms at most ", 20.0 * std::log10(std::max(early, 1e-300)),
                " dB of the peak; energy of the 20 ms before t = 0 against the 20 ms after it at most ", 10.0 * std::log10(std::max(energyBefore, 1e-300)),
                " dB; sum of the response (Pa/N) without pre-roll up to ", sumWithout, ", with ", sumWith);
        CHECK(early < 1e-3);
        CHECK(sumWith <= std::max(0.05 * sumWithout, 1e-4));
    }
}

TEST_CASE("Loop body 31c-7 tone through the soundboard (AW1 a; FT1 a; PG1 a)")
{
    toneCache().clear();  // die Antwort liegt im Tonspeicher des ganzen Programms
    Instrument without;
    without.layers[0] = grandpianotest::grandPianoLayer();
    without.keyboard = Keyboard{};
    Instrument with = without;
    with.layers[0].bodyRef = QStringLiteral("lib:steinway_d");
    const int rate = 48000;
    const std::shared_ptr<const SoundboardInSound> noiseFloor = soundboardOf(QStringLiteral("lib:steinway_d"));
    REQUIRE_MESSAGE(noiseFloor, "steinway_d.lvinstbody not found — start the test exe from the project root");
    CHECK(noiseFloor->body.listeningPoints[static_cast<std::size_t>(noiseFloor->left)] == "left");
    CHECK(noiseFloor->body.listeningPoints[static_cast<std::size_t>(noiseFloor->right)] == "right");
    CHECK(soundboardOf(QStringLiteral("lib:steinway_d")).get() == noiseFloor.get());  // einmal geladen

    const Sound a = renderTone(without, 60, 500.0, rate);
    auto t0 = std::chrono::steady_clock::now();
    const Sound b = renderTone(with, 60, 500.0, rate);
    MESSAGE("Tone with soundboard: ", secondsSince(t0), " s (with building the response)");
    // 31i-8 (LT2 a): der Ton klingt durch den bespannten Boden, die Datei bleibt der blanke
    const std::shared_ptr<const SoundboardInSound> strung = soundboardFor(with.layers[0]);
    REQUIRE(strung);
    CHECK(soundboardFor(with.layers[0]).get() == strung.get());  // einmal gerechnet
    CHECK(strung->fingerprint != noiseFloor->fingerprint);
    REQUIRE(strung->body.modes.size() == noiseFloor->body.modes.size());
    for (std::size_t i = 0; i < noiseFloor->body.modes.size(); ++i)
        REQUIRE(strung->body.modes[i].lossFactor > noiseFloor->body.modes[i].lossFactor);
    const std::shared_ptr<const Sound> response = soundboardResponseFor(*strung, 60, rate);
    REQUIRE(response);
    // ohne Boden die Kraft auf beiden Seiten gleich; mit Boden um die Antwort laenger und Stereo
    REQUIRE(b.frames() == a.frames() + soundboardReleaseTail(*response, rate));
    REQUIRE(soundboardReleaseTail(*response, rate) == response->frames() - 1 - static_cast<std::int64_t>(soundboardPreRoll(rate)));
    double difference = 0.0, peak = 0.0;
    for (std::int64_t i = 0; i < b.frames(); ++i)
    {
        difference = std::max(difference, static_cast<double>(std::abs(b.data[2 * i] - b.data[2 * i + 1])));
        peak = std::max(peak, static_cast<double>(std::abs(b.data[2 * i])));
    }
    MESSAGE("Peak left ", 20.0 * std::log10(peak), " dBFS, largest difference left/right ", difference);
    CHECK(difference > 0.01 * peak);
    CHECK(peak < 1.0);
    // links gegen die Faltung von Hand: die Kraft des Kerns, vom Boden gebremst, mit der Antwort links; ohne Boden im Auftrag
    // ist sie die linke Seite des Tons ohne Koerper
    const std::shared_ptr<const lumi::core_models::ToneCore> toneCore = toneCoreFor(without.layers[0]);
    REQUIRE(toneCore);
    lumi::core_models::ToneJob job = lumi::core_models::singleNote(60, toneHz(60), 0, rate / 2, a.frames(), rate);
    std::vector<float> force;
    toneCore->compute(job, force);
    REQUIRE(force.size() == static_cast<std::size_t>(a.frames()));
    double withoutSoundboard = 0.0;
    for (std::size_t i = 0; i < force.size(); ++i) withoutSoundboard = std::max(withoutSoundboard, static_cast<double>(std::abs(force[i] - a.data[2 * i])));
    CHECK(withoutSoundboard < 1e-6);
    // die Bremsung je Taste rechnet der Kern einmal je Instrument (nur Zahlen)
    for (const int key : {21, 40, 60, 84})
    {
        t0 = std::chrono::steady_clock::now();
        const std::size_t partials = backReaction(defaultHammerString(), key, *strung->bridge).size();
        MESSAGE("Braking at key ", key, ": ", partials, " partials, ", 1000.0 * secondsSince(t0), " ms");
    }
    t0 = std::chrono::steady_clock::now();
    CHECK(soundboardFor(with.layers[0]) == strung);
    MESSAGE("soundboardFor from the remembered data: ", 1000.0 * secondsSince(t0), " ms");
    job.bridge = strung->bridge;
    toneCore->compute(job, force);
    std::vector<double> hLeft(static_cast<std::size_t>(response->frames()));
    for (std::size_t i = 0; i < hLeft.size(); ++i) hLeft[i] = response->data[2 * i];
    const std::vector<double> p = soundPressure(force, hLeft, rate);
    REQUIRE(p.size() == static_cast<std::size_t>(b.frames()));
    double errorText = 0.0;
    for (std::size_t i = 0; i < p.size(); ++i) errorText = std::max(errorText, std::abs(p[i] / kSoundPressureReference - b.data[2 * i]));
    MESSAGE("left against the convolution by hand: ", errorText / peak, " of the peak");
    CHECK(errorText < 1e-5 * peak);
    // der zweite Ton nimmt die Antwort aus dem Tonspeicher und gleicht dem ersten Bit fuer Bit
    const std::uint64_t previous = toneCache().status().matches;
    const Sound c = renderTone(with, 60, 500.0, rate);
    CHECK(toneCache().status().matches > previous);
    CHECK(c.data == b.data);
    // einen Koerper, den es nicht gibt, hat der Ton nicht: er klingt wie ohne Boden
    Instrument wrongButton = without;
    wrongButton.layers[0].bodyRef = QStringLiteral("lib:gibt_es_nicht");
    CHECK(soundboardOf(QStringLiteral("lib:gibt_es_nicht")) == nullptr);
    CHECK(renderTone(wrongButton, 60, 500.0, rate).data == a.data);
    toneCache().clear();
}

TEST_CASE("Loop Koerper 31c-7 Body not found (SB1 a)")
{
    // ein Instrument, dessen Koerper es nicht gibt: der Ton klingt ohne Boden, der Bericht sagt es einmal
    toneCache().clear();
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    Instrument instrument;
    instrument.layers[0] = grandpianotest::grandPianoLayer(defaultHammerString(), QStringLiteral("lib:gibt_es_nicht"));
    instrument.keyboard = Keyboard{};
    const QString filePath = tmp.filePath(QStringLiteral("fluegel.lvinst"));
    REQUIRE(saveInstrument(instrument, filePath));
    fake::FakeEngine engine;
    QStringList report;
    const Sounds sounds = loadSounds({toneSound(filePath, 60, 200), toneSound(filePath, 62, 200)}, engine, 48000, &report);
    REQUIRE(sounds.size() == 2);
    REQUIRE(sounds[0] != nullptr);
    CHECK(sounds[0]->frames() > 0);
    CHECK(report == QStringList{QStringLiteral("Body not found: lib:gibt_es_nicht")});
    toneCache().clear();
}

TEST_CASE("Loop body 31c listening samples (LUMIVIZ_31C_WAV)")
{
    // ZA1 a, VA1 a: je Koerper A0, C2, C4, C6, C8 bei mf, dazu C4 bei pp, mf, ff, Stereo; je Familie gegen ihre
    // Grundlage — der Steinway ohne Boden, mit Boden, mit den zwei Glasboeden (wie im Programm, `rendereTon`);
    // der MAESSTRO-Pruefstein RP gegen MP1–MP3 (Testdaten, nicht ueber `lib:` erreichbar — ueber die Bausteine
    // des Programms: Kraft der Hammer-Saite, Antwort aus dem Tonspeicher, Faltung)
    const QString folder = qEnvironmentVariable("LUMIVIZ_31C_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_31C_WAV=<folder> stores listening samples");
        return;
    }
    REQUIRE(QDir().mkpath(folder));
    toneCache().clear();
    const int rate = 48000;
    const std::vector<std::pair<int, int>> mf{{21, -12}, {36, -12}, {60, -12}, {84, -12}, {108, -12}};
    const std::vector<std::pair<int, int>> c4{{60, -26}, {60, -12}, {60, 0}};
    // je Ton 1,2 s gehalten, alle 2,5 s einer; der Nachklang laeuft ueber den naechsten
    const auto distance = static_cast<std::size_t>(2.5 * rate);
    const auto write = [&](const QString& name, const std::vector<float>& sequence) {
        float peak = 0.0f;
        for (const float v : sequence) peak = std::max(peak, std::abs(v));
        REQUIRE(writeWav(QDir(folder).filePath(name + QStringLiteral(".wav")), sequence, rate));
        MESSAGE(name.toStdString(), ": peak ", 20.0 * std::log10(std::max(peak, 1e-9f)), " dBFS");
    };
    const auto place = [&](const QString& name, const auto& tone, const std::vector<std::pair<int, int>>& tones) {
        std::vector<float> sequence;
        std::size_t position = 0;
        for (const auto& [height, velocityLevel] : tones)
        {
            const std::vector<float> k = tone(height, velocityLevel);
            const std::size_t ab = 2 * position * distance;
            if (sequence.size() < ab + k.size()) sequence.resize(ab + k.size(), 0.0f);
            for (std::size_t i = 0; i < k.size(); ++i) sequence[ab + i] += k[i];
            ++position;
        }
        write(name, sequence);
    };

    // Familie Steinway: durch das Instrument wie im Programm
    Instrument without;
    without.layers[0] = grandpianotest::grandPianoLayer();
    without.keyboard = Keyboard{};
    const auto withBody = [&](const char* link) {
        Instrument i = without;
        i.layers[0].bodyRef = QLatin1String(link);
        REQUIRE_MESSAGE(soundboardOf(QLatin1String(link)), link, " not found — start the test exe from the project root");
        return i;
    };
    const std::vector<std::pair<QString, Instrument>> steinway{
        {QStringLiteral("ohne_boden"), without},
        {QStringLiteral("steinway_d"), withBody("lib:steinway_d")},
        {QStringLiteral("glas_wie_holz"), withBody("lib:steinway_d_glass")},
        {QStringLiteral("glas_gleiche_masse"), withBody("lib:steinway_d_glass_same_mass")}};
    int nr = 1;
    for (const auto& [part, set] : {std::pair{QStringLiteral("mf"), mf}, std::pair{QStringLiteral("c4_pp_mf_ff"), c4}})
        for (const auto& [name, instrument] : steinway)
        {
            const Instrument& in = instrument;
            place(QStringLiteral("%1_steinway_%2_%3").arg(nr++, 2, 10, QLatin1Char('0')).arg(part, name),
                 [&](int height, int velocityLevel) {
                     ToneSpec spec;
                     spec.height = height;
                     spec.durationMs = 1200;
                     spec.velocityLevel = velocityLevel;
                     return renderTone(in, spec, rate).data;
                 },
                 set);
        }

    // Familie MAESSTRO: die Kraft der Hammer-Saite (wie `rendereTon`: gehalten 1,2 s, Daempfer unter
    // `ungedaempftAb`), gefaltet mit der Antwort des Koerpers je Hoerort
    const QString testData = QStringLiteral("projects/apps/LumiViz/tests/common/TestSupport/koerper/");
    const int undampedFrom = kDefaultUndampedFrom;
    for (const auto& [part, set] : {std::pair{QStringLiteral("mf"), mf}, std::pair{QStringLiteral("c4_pp_mf_ff"), c4}})
        for (const char* file : {"maesstro_rp", "maesstro_mp1", "maesstro_mp2", "maesstro_mp3"})
        {
            auto noiseFloor = std::make_shared<SoundboardInSound>();
            REQUIRE_MESSAGE(loadBody(testData + QLatin1String(file) + QStringLiteral(".lvinstbody"), noiseFloor->body), file);
            REQUIRE(noiseFloor->body.listeningPoints.size() == 2);  // left, right wie im Programm
            noiseFloor->modes = allModes(noiseFloor->body);
            noiseFloor->lengthS = kp::responseLengthS(noiseFloor->modes);
            noiseFloor->fingerprint = QStringLiteral("test:") + QLatin1String(file);
            noiseFloor->left = 0;
            noiseFloor->right = 1;
            place(QStringLiteral("%1_%2_%3").arg(nr++, 2, 10, QLatin1Char('0')).arg(QLatin1String(file).mid(9), part),
                 [&](int height, int velocityLevel) {
                     HammerStrike a;
                     a.key = height;
                     a.hz = toneHz(height);
                     a.velocityLevel = velocityLevel;
                     a.hold = static_cast<std::int64_t>(1.2 * rate);
                     a.damped = height < undampedFrom;
                     a.rate = rate;
                     std::vector<float> force;
                     computeHammerTone(defaultHammerString(), a, force, a.hold + hammerTail(defaultHammerString(), a, std::int64_t{30} * rate));
                     const std::shared_ptr<const Sound> response = soundboardResponseFor(*noiseFloor, height, rate);
                     REQUIRE(response);
                     std::vector<float> stereo;
                     convolveWithSoundboard(force, *response, rate, stereo);
                     return stereo;
                 },
                 set);
        }

    QFile list(QDir(folder).filePath(QStringLiteral("liste.txt")));
    REQUIRE(list.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    list.write("Hoerproben 31c (S151, ZA1 a, VA1 a): die Hammer-Saite des Steinway D durch verschiedene Resonanzboeden.\n"
                "Je Ton 1,2 s gehalten, alle 2,5 s einer; 48 kHz, Stereo (Hoerorte left/right 12 cm ueber den Saiten an\n"
                "MIDI 43 und 86). Teil mf: A0, C2, C4, C6, C8 bei mf (Stufe -12). Teil c4_pp_mf_ff: C4 bei pp, mf, ff\n"
                "(Stufen -26, -12, 0).\n\n"
                "Familie Steinway (01-08, durch das Instrument wie im Programm), je Teil gegeneinander hoeren:\n"
                "  ohne_boden          die Stegkraft, beide Seiten gleich (Einheiten von 200 N - nicht gleich laut gestellt)\n"
                "  steinway_d          der Fichtenboden nach RT-0425 (Grundlage)\n"
                "  glas_wie_holz       Platte aus Floatglas, Dicke wie Holz (6-10 mm), Rippen und Steg Holz\n"
                "  glas_gleiche_masse  Platte aus Floatglas mit der Masse der Holzplatte (0,9-1,5 mm)\n"
                "  Gedachte Instrumente: Bruch nicht gerechnet, in der Daempfung des Glases fehlen Rand und Abstrahlung -\n"
                "  sie klingen vermutlich laenger als echt (DM1 a).\n\n"
                "Familie MAESSTRO (09-16, ueber die Bausteine: Kraft, Antwort, Faltung), je Teil gegeneinander hoeren:\n"
                "  rp   der vereinfachte Steinway von MAESSTRO (Platte 8 mm, zwei Stege, 17 Rippen; Grundlage)\n"
                "  mp1  Platte 16 mm (steifer)\n"
                "  mp2  jede zweite Rippe (doppelter Rippenabstand)\n"
                "  mp3  ohne Rippen\n\n"
                "Pegel mit Boden in Einheiten von 97,3 Pa (kSchalldruckBezug), unnormiert: ob ein Boden lauter oder leiser\n"
                "klingt, gehoert zu ihm. Die Familien sind untereinander nicht gleich gestellt (MAESSTRO ohne Huellkurve der\n"
                "Schicht).\n");
    toneCache().clear();
}

namespace
{

/// Der Messteil an einem Koerper: Zeit je Antwort, Ton, Faltung und Schalldruck je Taste.
void measureBody(const kp::Body& body)
{
    const int rate = 48000;
    auto t0 = std::chrono::steady_clock::now();
    const std::vector<kp::ModeInBody> modes = allModes(body);
    MESSAGE("Modes: ", body.modes.size(), " computed, ", modes.size() - body.modes.size(), " drawn; drawing ",
            secondsSince(t0), " s");
    const double lengthS = kp::responseLengthS(modes);
    const auto frames = static_cast<std::size_t>(std::ceil(lengthS * rate));
    MESSAGE("Response: ", lengthS, " s, ", frames, " samples, FFT ", lumi::core_models::powerOfTwoFrom(frames), "; als float ",
            frames * 4.0 / 1048576.0, " MB per response, 88 x 2 listening points ", 176.0 * frames * 4.0 / 1048576.0, " MB");

    // (1) Zeit je Antwort, ein Thread
    for (const int key : {21, 40, 41, 60, 88, 108})
    {
        t0 = std::chrono::steady_clock::now();
        const std::vector<double> h = soundboardResponse(modes, static_cast<std::size_t>(bridgePointOf(body, key)), 0, rate, lengthS);
        MESSAGE("Response key ", key, ": ", secondsSince(t0), " s");
    }

    // (2) Ton, Faltung und Schalldruck je Taste bei der hoechsten Anschlagstufe (0), eine Sekunde gehalten
    const HammerString& stringIndex = defaultHammerString();
    const int undampedFrom = kDefaultUndampedFrom;
    struct Result
    {
        int key = 0;
        double peakPa[2] = {0.0, 0.0};
        double toneS = 0.0, responseS = 0.0, convolutionS = 0.0;
        std::size_t toneFrames = 0;
    };
    const auto compute = [&](int key) {
        Result e;
        e.key = key;
        HammerStrike a;
        a.key = key;
        a.hz = toneHz(key);
        a.velocityLevel = 0;
        a.hold = rate;
        a.damped = key < undampedFrom;
        a.rate = rate;
        auto t = std::chrono::steady_clock::now();
        const std::int64_t frames = a.hold + hammerTail(stringIndex, a, std::int64_t{30} * rate);
        std::vector<float> force;
        computeHammerTone(stringIndex, a, force, frames);
        e.toneS = secondsSince(t);
        e.toneFrames = force.size();
        const auto j = static_cast<std::size_t>(bridgePointOf(body, key));
        for (std::size_t o = 0; o < 2; ++o)
        {
            t = std::chrono::steady_clock::now();
            const std::vector<double> h = soundboardResponse(modes, j, o, rate, lengthS);
            e.responseS += secondsSince(t);
            t = std::chrono::steady_clock::now();
            const std::vector<double> p = soundPressure(force, h, rate);
            e.convolutionS += secondsSince(t);
            for (const double v : p) e.peakPa[o] = std::max(e.peakPa[o], std::abs(v));
        }
        return e;
    };
    t0 = std::chrono::steady_clock::now();
    std::vector<Result> all;
    for (int from = 21; from <= 108; from += 8)  // je acht zugleich — eine Taste braucht rund 70 MB
    {
        std::vector<std::future<Result>> running;
        for (int key = from; key < from + 8 && key <= 108; ++key) running.push_back(std::async(std::launch::async, compute, key));
        for (auto& f : running) all.push_back(f.get());
    }
    MESSAGE("88 keys, eight each at once: ", secondsSince(t0), " s");
    const Result* loudest = &all.front();
    double convolutionMax = 0.0, responseMax = 0.0;
    std::size_t toneMax = 0;
    for (const Result& e : all)
    {
        if (std::max(e.peakPa[0], e.peakPa[1]) > std::max(loudest->peakPa[0], loudest->peakPa[1])) loudest = &e;
        convolutionMax = std::max(convolutionMax, e.convolutionS / 2.0);
        responseMax = std::max(responseMax, e.responseS / 2.0);
        toneMax = std::max(toneMax, e.toneFrames);
        if (e.key % 12 == 0 || e.key == 21 || e.key == 108)
            MESSAGE("Key ", e.key, ": peak ", 20.0 * std::log10(e.peakPa[0] / 20e-6), " / ",
                    20.0 * std::log10(e.peakPa[1] / 20e-6), " dB SPL (left / right), tone ", e.toneFrames / double(rate),
                    " s, response per listening point ", e.responseS / 2.0, " s, convolution per listening point ", e.convolutionS / 2.0, " s");
    }
    const double peak = std::max(loudest->peakPa[0], loudest->peakPa[1]);
    MESSAGE("loudest tone: key ", loudest->key, ", peak ", peak, " Pa = ", 20.0 * std::log10(peak / 20e-6),
            " dB SPL; kSoundPressureReference for −6 dBFS peak: ", peak / std::pow(10.0, -6.0 / 20.0), " Pa");
    MESSAGE("at most (measured in parallel): response ", responseMax, " s, convolution ", convolutionMax, " s; longest tone ",
            toneMax / double(rate), " s");
    MESSAGE("with the fixed reference (kSoundPressureReference ", kSoundPressureReference, " Pa): loudest tone ",
            20.0 * std::log10(peak / kSoundPressureReference), " dBFS");
}

}  // namespace

TEST_CASE("Loop body 31c-7 measuring part (AW1 a; FT1 a; PG1 a)")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_31C7_MESSUNG") != 1)
    {
        MESSAGE("LUMIVIZ_31C7_MESSUNG not set — the measuring part does not run");
        return;
    }
    // jeder mitgelieferte Koerper (S151, 31c-8: PG1 a kippt, wenn eine Variante beim festen Bezug ueber 0 dBFS geht)
    const QDir folder(QStringLiteral("asset/loop/instrument_bodies"));
    const QStringList names = folder.entryList({QStringLiteral("*.lvinstbody")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(!names.isEmpty(), "start the test exe from the project root");
    for (const QString& name : names)
    {
        MESSAGE("=== ", name.toStdString());
        kp::Body body;
        REQUIRE(loadBody(folder.filePath(name), body));
        measureBody(body);
    }
}
