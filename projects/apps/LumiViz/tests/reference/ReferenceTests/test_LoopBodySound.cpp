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

double sekundenSeit(std::chrono::steady_clock::time_point t)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
}

}  // namespace

TEST_CASE("Loop Koerper 31c-7 Antwort: ein Einmassenschwinger")
{
    // eine Mode bei 100 Hz, η = 2 %, φ = 2, G = 0,5: H = φG·(−ω²)/(ω_n² − ω² + jηω_nω)
    kp::ModeInBody m;
    m.frequencyHz = 100.0;
    m.lossFactor = 0.02;
    m.atBridgePoint = {2.0};
    m.radiation = {std::complex<double>(0.5, 0.0)};
    const std::vector<kp::ModeInBody> moden{m};
    const int rate = 48000;
    const double t = 1.0 / rate;
    const std::vector<double> mitVorlauf = soundboardResponse(moden, 0, 0, rate, 1.0);
    const std::size_t vor = soundboardPreRoll(rate);
    REQUIRE(vor == 960);  // 20 ms (VB1 a)
    REQUIRE(mitVorlauf.size() == vor + static_cast<std::size_t>(rate));
    // mit reellem G ist die Antwort kausal: vor t = 0 nur das Nachschwingen des Sprungs (unter 1 % des ersten Werts)
    double vorher = 0.0;
    for (std::size_t k = 0; k + 1 < vor; ++k) vorher = std::max(vorher, std::abs(mitVorlauf[k]));
    MESSAGE("Einmassenschwinger vor t = 0: groesster Wert ", vorher, " (ohne den letzten vor dem Sprung)");
    CHECK(vorher < 0.01);
    const std::vector<double> h(mitVorlauf.begin() + static_cast<std::ptrdiff_t>(vor), mitVorlauf.end());
    // geschlossen: g'' = e^(−σt)·((σ² − ω_d²) sin ω_d t − 2σω_d cos ω_d t)/ω_d, je Abtastwert mal T
    const double wn = 2.0 * std::numbers::pi * 100.0, sigma = 0.5 * 0.02 * wn, wd = wn * std::sqrt(1.0 - 0.0001);
    // g'' springt bei t = 0 um 2σ; das bandbegrenzte Signal gibt den Sprung mit einem Nachschwingen wieder,
    // das wie 1/k abklingt (bei k = 1 rund 0,6 % des groessten Werts) — verglichen wird ab 1 ms, dort
    // rund 10⁻⁴; die ersten Werte werden berichtet
    double groesste = 0.0, fehler = 0.0, fehlerAnfang = 0.0;
    std::size_t wo = 0;
    for (std::size_t k = 1; k < 4800; ++k)
    {
        const double tk = static_cast<double>(k) * t;
        const double g2 = std::exp(-sigma * tk) * ((sigma * sigma - wd * wd) * std::sin(wd * tk) - 2.0 * sigma * wd * std::cos(wd * tk)) / wd;
        const double soll = 1.0 * g2 * t;
        groesste = std::max(groesste, std::abs(soll));
        if (k < 48)
            fehlerAnfang = std::max(fehlerAnfang, std::abs(h[k] - soll));
        else if (std::abs(h[k] - soll) > fehler)
        {
            fehler = std::abs(h[k] - soll);
            wo = k;
        }
    }
    MESSAGE("Einmassenschwinger: groesster Fehler ab 1 ms ", fehler / groesste, " vom groessten Wert (bei k = ", wo,
            "), davor ", fehlerAnfang / groesste);
    CHECK(fehler < 1e-3 * groesste);
    // der Stoss traegt a·δ: der erste Wert ist rund φG = 1
    CHECK(h[0] == doctest::Approx(1.0).epsilon(0.01));
    // Kraft → Druck: ein Impuls von einer Einheit (kHammerKraftBezug N) gibt die Antwort mal 200
    std::vector<float> stoss(10, 0.0f);
    stoss[0] = 1.0f;
    const std::vector<double> p = soundPressure(stoss, mitVorlauf, rate);
    REQUIRE(p.size() == stoss.size() + h.size() - 1);
    for (std::size_t k = 0; k < 1000; ++k) CHECK(p[k] == doctest::Approx(kHammerForceReference * h[k]).epsilon(1e-9).scale(1e-9));
}

TEST_CASE("Loop Koerper 31c-7 Antwort: Laenge am Steinway")
{
    kp::Body koerper;
    REQUIRE_MESSAGE(loadBody(QStringLiteral("asset/loop/instrument_bodies/steinway_d.lvinstbody"), koerper),
                    "die Test-Exe aus dem Projekt-Root starten");
    const double laenge = kp::responseLengthS(allModes(koerper));
    MESSAGE("Laenge der Antwort am Steinway: ", laenge, " s");
    // bis S160 ueber 4 s (langsamste Mode 38 Hz mit eta 1,1 %); seit HU4-1 a faellt sie mit eta 3 % — rund 1,9 s
    CHECK(laenge > 1.5);
    CHECK(laenge <= 4.0);
    CHECK(bridgePointOf(koerper, 21) == 0);
    CHECK(bridgePointOf(koerper, 108) == 87);
    CHECK(bridgePointOf(koerper, 20) == -1);
}

TEST_CASE("Loop Koerper 31c-8 Antwort schnell gegen exakt (AW3-1 a)")
{
    // das Raster mit exaktem Kern schmaler Resonanzen gegen jede Mode an jedem Punkt — an jedem mitgelieferten Koerper,
    // je an zwei Stegpunkten und beiden Hoerorten, mit der vollen Laenge und den gezogenen Moden wie in der App:
    // groesster Fehler unter −80 dB der Spitze
    const QDir ordner(QStringLiteral("asset/loop/instrument_bodies"));
    const QStringList namen = ordner.entryList({QStringLiteral("*.lvinstbody")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(namen.size() >= 3, "die Test-Exe aus dem Projekt-Root starten");
    const int rate = 48000;
    for (const QString& name : namen)
    {
        CAPTURE(name.toStdString());
        kp::Body koerper;
        REQUIRE(loadBody(ordner.filePath(name), koerper));
        const std::vector<kp::ModeInBody> moden = allModes(koerper);
        const std::size_t n = lumi::core_models::powerOfTwoFrom(static_cast<std::size_t>(std::ceil(kp::responseLengthS(moden) * rate)));
        double zeitExakt = 0.0, zeitSchnell = 0.0, schlimmster = 0.0;
        // die Tasten 30 und 80, wo der Koerper sie hat (Fluegel); sonst sein erster und letzter Stegpunkt (Oud: 36, 60)
        REQUIRE_FALSE(koerper.bridgeKeys.empty());
        REQUIRE_FALSE(koerper.listeningPoints.empty());
        const bool beide = bridgePointOf(koerper, 30) >= 0 && bridgePointOf(koerper, 80) >= 0;
        const int tasten[2] = {beide ? 30 : koerper.bridgeKeys.front(), beide ? 80 : koerper.bridgeKeys.back()};
        int antworten = 0;
        for (const int taste : tasten)
            for (std::size_t o = 0; o < std::min<std::size_t>(2, koerper.listeningPoints.size()); ++o)
            {
                REQUIRE(bridgePointOf(koerper, taste) >= 0);
                ++antworten;
                const auto j = static_cast<std::size_t>(bridgePointOf(koerper, taste));
                auto t0 = std::chrono::steady_clock::now();
                const auto exakt = kp::responseSpectrumExact(moden, j, o, rate, n);
                zeitExakt += sekundenSeit(t0);
                t0 = std::chrono::steady_clock::now();
                const auto schnell = kp::responseSpectrum(moden, j, o, rate, n);
                zeitSchnell += sekundenSeit(t0);
                REQUIRE(schnell.size() == exakt.size());
                double spitze = 0.0, fehler = 0.0;
                for (std::size_t k = 0; k < exakt.size(); ++k)
                {
                    spitze = std::max(spitze, std::abs(exakt[k]));
                    fehler = std::max(fehler, std::abs(schnell[k] - exakt[k]));
                }
                schlimmster = std::max(schlimmster, fehler / spitze);
            }
        MESSAGE(name.toStdString(), ": FFT ", n, ", groesster Fehler ", 20.0 * std::log10(schlimmster), " dB der Spitze; exakt ",
                zeitExakt / antworten, " s, schnell ", zeitSchnell / antworten, " s je Antwort (", zeitExakt / zeitSchnell, "-fach)");
        CHECK(schlimmster > 0.0);  // eine Antwort aus lauter Nullen prueft nichts
        CHECK(schlimmster < 1e-4);
    }
}

TEST_CASE("Loop Koerper 31c-8 Antwort: laenger als 8 s (AW2 a)")
{
    // eine Mode bei 20 Hz, η = 0,5 % (wie die tiefste des duennen Glasbodens): bis −60 dB rund 22 s — die Antwort
    // reicht so weit (keine Grenze 8 s mehr), und am Anfang faltet sich nichts vom Ende zurueck
    kp::ModeInBody m;
    m.frequencyHz = 20.0;
    m.lossFactor = 0.005;
    m.atBridgePoint = {2.0};
    m.radiation = {std::complex<double>(0.5, 0.0)};
    const std::vector<kp::ModeInBody> moden{m};
    const double wn = 2.0 * std::numbers::pi * 20.0, sigma = 0.5 * 0.005 * wn;
    const double laenge = kp::responseLengthS(moden);
    CHECK(laenge == doctest::Approx(std::log(1000.0) / sigma));
    CHECK(laenge > 20.0);
    const int rate = 8000;  // eine kleine Rate genuegt fuer 20 Hz und haelt den Fall kurz
    const double t = 1.0 / rate;
    const std::vector<double> mitVorlauf = soundboardResponse(moden, 0, 0, rate, laenge);
    const std::size_t vor = soundboardPreRoll(rate);
    REQUIRE(mitVorlauf.size() == vor + static_cast<std::size_t>(std::ceil(laenge * rate)));
    const std::vector<double> h(mitVorlauf.begin() + static_cast<std::ptrdiff_t>(vor), mitVorlauf.end());
    // gegen die geschlossene Loesung (wie beim Einmassenschwinger) in der ersten Sekunde und um 8 s, ab 1 ms
    const double wd = wn * std::sqrt(1.0 - 0.005 * 0.005 / 4.0);
    double groesste = 0.0, fehler = 0.0;
    for (const auto& [von, bis] : {std::pair{8, rate}, std::pair{8 * rate - 400, 8 * rate + 400}})
        for (int k = von; k < bis; ++k)
        {
            const double tk = k * t;
            const double soll =
                std::exp(-sigma * tk) * ((sigma * sigma - wd * wd) * std::sin(wd * tk) - 2.0 * sigma * wd * std::cos(wd * tk)) / wd * t;
            groesste = std::max(groesste, std::abs(soll));
            fehler = std::max(fehler, std::abs(h[static_cast<std::size_t>(k)] - soll));
        }
    MESSAGE("Antwort ", laenge, " s; groesster Fehler gegen die geschlossene Loesung ", fehler / groesste, " vom groessten Wert");
    CHECK(fehler < 1e-3 * groesste);
    // um 8 s klingt sie noch deutlich (rund −22 dB des Anfangs) — frueher endete sie dort
    double um8 = 0.0;
    for (int k = 8 * rate - 400; k < 8 * rate + 400; ++k) um8 = std::max(um8, std::abs(h[static_cast<std::size_t>(k)]));
    CHECK(um8 > 0.05 * groesste);
}

TEST_CASE("Loop Koerper Vorlauf der Antwort (VB1 a)")
{
    // an jedem mitgelieferten Koerper, je an zwei Stegpunkten und beiden Hoerorten: die Antwort auf 0,5 s mehr gerechnet —
    // was vor t = 0 liegt, steht am Ende der periodischen Antwort. Vor −20 ms (dem Vorlauf) bleibt sie unter −60 dB der
    // Spitze; die Summe der Antwort mit Vorlauf (= H(0), die Antwort auf eine statische Kraft) ist klein gegen die ohne
    const QDir ordner(QStringLiteral("asset/loop/instrument_bodies"));
    const QStringList namen = ordner.entryList({QStringLiteral("*.lvinstbody")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(namen.size() >= 3, "die Test-Exe aus dem Projekt-Root starten");
    const int rate = 48000;
    const std::size_t vor = soundboardPreRoll(rate);
    const auto raum = static_cast<std::size_t>(rate / 2);
    for (const QString& name : namen)
    {
        CAPTURE(name.toStdString());
        kp::Body koerper;
        REQUIRE(loadBody(ordner.filePath(name), koerper));
        const std::vector<kp::ModeInBody> moden = allModes(koerper);
        const double laengeS = kp::responseLengthS(moden);
        const auto frames = static_cast<std::size_t>(std::ceil(laengeS * rate));
        const std::size_t n = lumi::core_models::powerOfTwoFrom(frames + raum);
        REQUIRE_FALSE(koerper.bridgeKeys.empty());
        const bool beide = bridgePointOf(koerper, 30) >= 0 && bridgePointOf(koerper, 80) >= 0;
        const int tasten[2] = {beide ? 30 : koerper.bridgeKeys.front(), beide ? 80 : koerper.bridgeKeys.back()};
        double frueh = 0.0, energieVor = 0.0, summeOhne = 0.0, summeMit = 0.0;
        for (const int taste : tasten)
            for (std::size_t o = 0; o < std::min<std::size_t>(2, koerper.listeningPoints.size()); ++o)
            {
                const auto j = static_cast<std::size_t>(bridgePointOf(koerper, taste));
                std::vector<double> zeit(n);
                lumi::core_models::fft().backward(kp::responseSpectrum(moden, j, o, rate, n), zeit);
                double spitze = 0.0, vorher = 0.0, ev = 0.0, en = 0.0;
                for (std::size_t k = 0; k < frames; ++k) spitze = std::max(spitze, std::abs(zeit[k]));
                for (std::size_t k = n - raum; k < n - vor; ++k) vorher = std::max(vorher, std::abs(zeit[k]));
                for (std::size_t k = n - vor; k < n; ++k) ev += zeit[k] * zeit[k];
                for (std::size_t k = 0; k < vor; ++k) en += zeit[k] * zeit[k];
                frueh = std::max(frueh, vorher / spitze);
                energieVor = std::max(energieVor, ev / en);
                // die Antwort, wie das Programm sie nimmt: mit Vorlauf, und ohne ihn (bis S224)
                const std::vector<double> h = soundboardResponse(moden, j, o, rate, laengeS);
                REQUIRE(h.size() == vor + frames);
                double ohne = 0.0, mit = 0.0;
                for (std::size_t k = 0; k < h.size(); ++k)
                {
                    mit += h[k];
                    if (k >= vor) ohne += h[k];
                }
                summeOhne = std::max(summeOhne, std::abs(ohne));
                summeMit = std::max(summeMit, std::abs(mit));
            }
        MESSAGE(name.toStdString(), ": vor −20 ms hoechstens ", 20.0 * std::log10(std::max(frueh, 1e-300)),
                " dB der Spitze; Energie der 20 ms vor t = 0 gegen die 20 ms danach hoechstens ", 10.0 * std::log10(std::max(energieVor, 1e-300)),
                " dB; Summe der Antwort (Pa/N) ohne Vorlauf bis ", summeOhne, ", mit ", summeMit);
        CHECK(frueh < 1e-3);
        CHECK(summeMit <= std::max(0.05 * summeOhne, 1e-4));
    }
}

TEST_CASE("Loop Koerper 31c-7 Ton durch den Boden (AW1 a, FT1 a, PG1 a)")
{
    toneCache().clear();  // die Antwort liegt im Tonspeicher des ganzen Programms
    Instrument ohne;
    ohne.layers[0] = fluegeltest::fluegelSchicht();
    ohne.keyboard = Keyboard{};
    Instrument mit = ohne;
    mit.layers[0].bodyRef = QStringLiteral("lib:steinway_d");
    const int rate = 48000;
    const std::shared_ptr<const SoundboardInSound> boden = soundboardOf(QStringLiteral("lib:steinway_d"));
    REQUIRE_MESSAGE(boden, "steinway_d.lvinstbody nicht gefunden — die Test-Exe aus dem Projekt-Root starten");
    CHECK(boden->body.listeningPoints[static_cast<std::size_t>(boden->left)] == "left");
    CHECK(boden->body.listeningPoints[static_cast<std::size_t>(boden->right)] == "right");
    CHECK(soundboardOf(QStringLiteral("lib:steinway_d")).get() == boden.get());  // einmal geladen

    const Sound a = renderTone(ohne, 60, 500.0, rate);
    auto t0 = std::chrono::steady_clock::now();
    const Sound b = renderTone(mit, 60, 500.0, rate);
    MESSAGE("Ton mit Boden: ", sekundenSeit(t0), " s (mit dem Bilden der Antwort)");
    // 31i-8 (LT2 a): der Ton klingt durch den bespannten Boden, die Datei bleibt der blanke
    const std::shared_ptr<const SoundboardInSound> bespannt = soundboardFor(mit.layers[0]);
    REQUIRE(bespannt);
    CHECK(soundboardFor(mit.layers[0]).get() == bespannt.get());  // einmal gerechnet
    CHECK(bespannt->fingerprint != boden->fingerprint);
    REQUIRE(bespannt->body.modes.size() == boden->body.modes.size());
    for (std::size_t i = 0; i < boden->body.modes.size(); ++i)
        REQUIRE(bespannt->body.modes[i].lossFactor > boden->body.modes[i].lossFactor);
    const std::shared_ptr<const Sound> antwort = soundboardResponseFor(*bespannt, 60, rate);
    REQUIRE(antwort);
    // ohne Boden die Kraft auf beiden Seiten gleich; mit Boden um die Antwort laenger und Stereo
    REQUIRE(b.frames() == a.frames() + soundboardReleaseTail(*antwort, rate));
    REQUIRE(soundboardReleaseTail(*antwort, rate) == antwort->frames() - 1 - static_cast<std::int64_t>(soundboardPreRoll(rate)));
    double unterschied = 0.0, spitze = 0.0;
    for (std::int64_t i = 0; i < b.frames(); ++i)
    {
        unterschied = std::max(unterschied, static_cast<double>(std::abs(b.data[2 * i] - b.data[2 * i + 1])));
        spitze = std::max(spitze, static_cast<double>(std::abs(b.data[2 * i])));
    }
    MESSAGE("Spitze links ", 20.0 * std::log10(spitze), " dBFS, groesster Unterschied links/rechts ", unterschied);
    CHECK(unterschied > 0.01 * spitze);
    CHECK(spitze < 1.0);
    // links gegen die Faltung von Hand: die Kraft des Kerns, vom Boden gebremst, mit der Antwort links; ohne Boden im Auftrag
    // ist sie die linke Seite des Tons ohne Koerper
    const std::shared_ptr<const lumi::core_models::ToneCore> tonkern = toneCoreFor(ohne.layers[0]);
    REQUIRE(tonkern);
    lumi::core_models::ToneJob auftrag = lumi::core_models::singleNote(60, toneHz(60), 0, rate / 2, a.frames(), rate);
    std::vector<float> kraft;
    tonkern->compute(auftrag, kraft);
    REQUIRE(kraft.size() == static_cast<std::size_t>(a.frames()));
    double ohneBoden = 0.0;
    for (std::size_t i = 0; i < kraft.size(); ++i) ohneBoden = std::max(ohneBoden, static_cast<double>(std::abs(kraft[i] - a.data[2 * i])));
    CHECK(ohneBoden < 1e-6);
    // die Bremsung je Taste rechnet der Kern einmal je Instrument (nur Zahlen)
    for (const int taste : {21, 40, 60, 84})
    {
        t0 = std::chrono::steady_clock::now();
        const std::size_t teiltoene = backReaction(defaultHammerString(), taste, *bespannt->bridge).size();
        MESSAGE("Bremsung an Taste ", taste, ": ", teiltoene, " Teiltoene, ", 1000.0 * sekundenSeit(t0), " ms");
    }
    t0 = std::chrono::steady_clock::now();
    CHECK(soundboardFor(mit.layers[0]) == bespannt);
    MESSAGE("bodenFuer aus dem Gemerkten: ", 1000.0 * sekundenSeit(t0), " ms");
    auftrag.bridge = bespannt->bridge;
    tonkern->compute(auftrag, kraft);
    std::vector<double> hLinks(static_cast<std::size_t>(antwort->frames()));
    for (std::size_t i = 0; i < hLinks.size(); ++i) hLinks[i] = antwort->data[2 * i];
    const std::vector<double> p = soundPressure(kraft, hLinks, rate);
    REQUIRE(p.size() == static_cast<std::size_t>(b.frames()));
    double fehler = 0.0;
    for (std::size_t i = 0; i < p.size(); ++i) fehler = std::max(fehler, std::abs(p[i] / kSoundPressureReference - b.data[2 * i]));
    MESSAGE("links gegen die Faltung von Hand: ", fehler / spitze, " von der Spitze");
    CHECK(fehler < 1e-5 * spitze);
    // der zweite Ton nimmt die Antwort aus dem Tonspeicher und gleicht dem ersten Bit fuer Bit
    const std::uint64_t vorher = toneCache().status().matches;
    const Sound c = renderTone(mit, 60, 500.0, rate);
    CHECK(toneCache().status().matches > vorher);
    CHECK(c.data == b.data);
    // einen Koerper, den es nicht gibt, hat der Ton nicht: er klingt wie ohne Boden
    Instrument falsch = ohne;
    falsch.layers[0].bodyRef = QStringLiteral("lib:gibt_es_nicht");
    CHECK(soundboardOf(QStringLiteral("lib:gibt_es_nicht")) == nullptr);
    CHECK(renderTone(falsch, 60, 500.0, rate).data == a.data);
    toneCache().clear();
}

TEST_CASE("Loop Koerper 31c-7 Body not found (SB1 a)")
{
    // ein Instrument, dessen Koerper es nicht gibt: der Ton klingt ohne Boden, der Bericht sagt es einmal
    toneCache().clear();
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    Instrument instrument;
    instrument.layers[0] = fluegeltest::fluegelSchicht(defaultHammerString(), QStringLiteral("lib:gibt_es_nicht"));
    instrument.keyboard = Keyboard{};
    const QString pfad = tmp.filePath(QStringLiteral("fluegel.lvinst"));
    REQUIRE(saveInstrument(instrument, pfad));
    papp::PappEngine engine;
    QStringList bericht;
    const Sounds klaenge = loadSounds({toneSound(pfad, 60, 200), toneSound(pfad, 62, 200)}, engine, 48000, &bericht);
    REQUIRE(klaenge.size() == 2);
    REQUIRE(klaenge[0] != nullptr);
    CHECK(klaenge[0]->frames() > 0);
    CHECK(bericht == QStringList{QStringLiteral("Body not found: lib:gibt_es_nicht")});
    toneCache().clear();
}

TEST_CASE("Loop Koerper 31c Hoerproben (LUMIVIZ_31C_WAV)")
{
    // ZA1 a, VA1 a: je Koerper A0, C2, C4, C6, C8 bei mf, dazu C4 bei pp, mf, ff, Stereo; je Familie gegen ihre
    // Grundlage — der Steinway ohne Boden, mit Boden, mit den zwei Glasboeden (wie im Programm, `rendereTon`);
    // der MAESSTRO-Pruefstein RP gegen MP1–MP3 (Testdaten, nicht ueber `lib:` erreichbar — ueber die Bausteine
    // des Programms: Kraft der Hammer-Saite, Antwort aus dem Tonspeicher, Faltung)
    const QString ordner = qEnvironmentVariable("LUMIVIZ_31C_WAV");
    if (ordner.isEmpty())
    {
        MESSAGE("LUMIVIZ_31C_WAV=<Ordner> legt Hoerproben ab");
        return;
    }
    REQUIRE(QDir().mkpath(ordner));
    toneCache().clear();
    const int rate = 48000;
    const std::vector<std::pair<int, int>> mf{{21, -12}, {36, -12}, {60, -12}, {84, -12}, {108, -12}};
    const std::vector<std::pair<int, int>> c4{{60, -26}, {60, -12}, {60, 0}};
    // je Ton 1,2 s gehalten, alle 2,5 s einer; der Nachklang laeuft ueber den naechsten
    const auto abstand = static_cast<std::size_t>(2.5 * rate);
    const auto schreibe = [&](const QString& name, const std::vector<float>& folge) {
        float spitze = 0.0f;
        for (const float v : folge) spitze = std::max(spitze, std::abs(v));
        REQUIRE(writeWav(QDir(ordner).filePath(name + QStringLiteral(".wav")), folge, rate));
        MESSAGE(name.toStdString(), ": Spitze ", 20.0 * std::log10(std::max(spitze, 1e-9f)), " dBFS");
    };
    const auto lege = [&](const QString& name, const auto& ton, const std::vector<std::pair<int, int>>& toene) {
        std::vector<float> folge;
        std::size_t stelle = 0;
        for (const auto& [hoehe, stufe] : toene)
        {
            const std::vector<float> k = ton(hoehe, stufe);
            const std::size_t ab = 2 * stelle * abstand;
            if (folge.size() < ab + k.size()) folge.resize(ab + k.size(), 0.0f);
            for (std::size_t i = 0; i < k.size(); ++i) folge[ab + i] += k[i];
            ++stelle;
        }
        schreibe(name, folge);
    };

    // Familie Steinway: durch das Instrument wie im Programm
    Instrument ohne;
    ohne.layers[0] = fluegeltest::fluegelSchicht();
    ohne.keyboard = Keyboard{};
    const auto mitKoerper = [&](const char* verweis) {
        Instrument i = ohne;
        i.layers[0].bodyRef = QLatin1String(verweis);
        REQUIRE_MESSAGE(soundboardOf(QLatin1String(verweis)), verweis, " nicht gefunden — die Test-Exe aus dem Projekt-Root starten");
        return i;
    };
    const std::vector<std::pair<QString, Instrument>> steinway{
        {QStringLiteral("ohne_boden"), ohne},
        {QStringLiteral("steinway_d"), mitKoerper("lib:steinway_d")},
        {QStringLiteral("glas_wie_holz"), mitKoerper("lib:steinway_d_glass")},
        {QStringLiteral("glas_gleiche_masse"), mitKoerper("lib:steinway_d_glass_same_mass")}};
    int nr = 1;
    for (const auto& [teil, satz] : {std::pair{QStringLiteral("mf"), mf}, std::pair{QStringLiteral("c4_pp_mf_ff"), c4}})
        for (const auto& [name, instrument] : steinway)
        {
            const Instrument& in = instrument;
            lege(QStringLiteral("%1_steinway_%2_%3").arg(nr++, 2, 10, QLatin1Char('0')).arg(teil, name),
                 [&](int hoehe, int stufe) {
                     ToneSpec angabe;
                     angabe.height = hoehe;
                     angabe.durationMs = 1200;
                     angabe.velocityLevel = stufe;
                     return renderTone(in, angabe, rate).data;
                 },
                 satz);
        }

    // Familie MAESSTRO: die Kraft der Hammer-Saite (wie `rendereTon`: gehalten 1,2 s, Daempfer unter
    // `ungedaempftAb`), gefaltet mit der Antwort des Koerpers je Hoerort
    const QString testdaten = QStringLiteral("projects/apps/LumiViz/tests/common/TestSupport/koerper/");
    const int ungedaempftAb = kDefaultUndampedFrom;
    for (const auto& [teil, satz] : {std::pair{QStringLiteral("mf"), mf}, std::pair{QStringLiteral("c4_pp_mf_ff"), c4}})
        for (const char* datei : {"maesstro_rp", "maesstro_mp1", "maesstro_mp2", "maesstro_mp3"})
        {
            auto boden = std::make_shared<SoundboardInSound>();
            REQUIRE_MESSAGE(loadBody(testdaten + QLatin1String(datei) + QStringLiteral(".lvinstbody"), boden->body), datei);
            REQUIRE(boden->body.listeningPoints.size() == 2);  // left, right wie im Programm
            boden->modes = allModes(boden->body);
            boden->lengthS = kp::responseLengthS(boden->modes);
            boden->fingerprint = QStringLiteral("test:") + QLatin1String(datei);
            boden->left = 0;
            boden->right = 1;
            lege(QStringLiteral("%1_%2_%3").arg(nr++, 2, 10, QLatin1Char('0')).arg(QLatin1String(datei).mid(9), teil),
                 [&](int hoehe, int stufe) {
                     HammerStrike a;
                     a.key = hoehe;
                     a.hz = toneHz(hoehe);
                     a.velocityLevel = stufe;
                     a.hold = static_cast<std::int64_t>(1.2 * rate);
                     a.damped = hoehe < ungedaempftAb;
                     a.rate = rate;
                     std::vector<float> kraft;
                     computeHammerTone(defaultHammerString(), a, kraft, a.hold + hammerTail(defaultHammerString(), a, std::int64_t{30} * rate));
                     const std::shared_ptr<const Sound> antwort = soundboardResponseFor(*boden, hoehe, rate);
                     REQUIRE(antwort);
                     std::vector<float> stereo;
                     convolveWithSoundboard(kraft, *antwort, rate, stereo);
                     return stereo;
                 },
                 satz);
        }

    QFile liste(QDir(ordner).filePath(QStringLiteral("liste.txt")));
    REQUIRE(liste.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    liste.write("Hoerproben 31c (S151, ZA1 a, VA1 a): die Hammer-Saite des Steinway D durch verschiedene Resonanzboeden.\n"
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
void messeKoerper(const kp::Body& koerper)
{
    const int rate = 48000;
    auto t0 = std::chrono::steady_clock::now();
    const std::vector<kp::ModeInBody> moden = allModes(koerper);
    MESSAGE("Moden: ", koerper.modes.size(), " gerechnet, ", moden.size() - koerper.modes.size(), " gezogen; Ziehen ",
            sekundenSeit(t0), " s");
    const double laengeS = kp::responseLengthS(moden);
    const auto frames = static_cast<std::size_t>(std::ceil(laengeS * rate));
    MESSAGE("Antwort: ", laengeS, " s, ", frames, " Abtastwerte, FFT ", lumi::core_models::powerOfTwoFrom(frames), "; als float ",
            frames * 4.0 / 1048576.0, " MB je Antwort, 88 x 2 Hoerorte ", 176.0 * frames * 4.0 / 1048576.0, " MB");

    // (1) Zeit je Antwort, ein Thread
    for (const int taste : {21, 40, 41, 60, 88, 108})
    {
        t0 = std::chrono::steady_clock::now();
        const std::vector<double> h = soundboardResponse(moden, static_cast<std::size_t>(bridgePointOf(koerper, taste)), 0, rate, laengeS);
        MESSAGE("Antwort Taste ", taste, ": ", sekundenSeit(t0), " s");
    }

    // (2) Ton, Faltung und Schalldruck je Taste bei der hoechsten Anschlagstufe (0), eine Sekunde gehalten
    const HammerString& saite = defaultHammerString();
    const int ungedaempftAb = kDefaultUndampedFrom;
    struct Ergebnis
    {
        int taste = 0;
        double spitzePa[2] = {0.0, 0.0};
        double tonS = 0.0, antwortS = 0.0, faltungS = 0.0;
        std::size_t tonFrames = 0;
    };
    const auto rechne = [&](int taste) {
        Ergebnis e;
        e.taste = taste;
        HammerStrike a;
        a.key = taste;
        a.hz = toneHz(taste);
        a.velocityLevel = 0;
        a.hold = rate;
        a.damped = taste < ungedaempftAb;
        a.rate = rate;
        auto t = std::chrono::steady_clock::now();
        const std::int64_t frames = a.hold + hammerTail(saite, a, std::int64_t{30} * rate);
        std::vector<float> kraft;
        computeHammerTone(saite, a, kraft, frames);
        e.tonS = sekundenSeit(t);
        e.tonFrames = kraft.size();
        const auto j = static_cast<std::size_t>(bridgePointOf(koerper, taste));
        for (std::size_t o = 0; o < 2; ++o)
        {
            t = std::chrono::steady_clock::now();
            const std::vector<double> h = soundboardResponse(moden, j, o, rate, laengeS);
            e.antwortS += sekundenSeit(t);
            t = std::chrono::steady_clock::now();
            const std::vector<double> p = soundPressure(kraft, h, rate);
            e.faltungS += sekundenSeit(t);
            for (const double v : p) e.spitzePa[o] = std::max(e.spitzePa[o], std::abs(v));
        }
        return e;
    };
    t0 = std::chrono::steady_clock::now();
    std::vector<Ergebnis> alle;
    for (int von = 21; von <= 108; von += 8)  // je acht zugleich — eine Taste braucht rund 70 MB
    {
        std::vector<std::future<Ergebnis>> laufend;
        for (int taste = von; taste < von + 8 && taste <= 108; ++taste) laufend.push_back(std::async(std::launch::async, rechne, taste));
        for (auto& f : laufend) alle.push_back(f.get());
    }
    MESSAGE("88 Tasten, je acht zugleich: ", sekundenSeit(t0), " s");
    const Ergebnis* lauteste = &alle.front();
    double faltungMax = 0.0, antwortMax = 0.0;
    std::size_t tonMax = 0;
    for (const Ergebnis& e : alle)
    {
        if (std::max(e.spitzePa[0], e.spitzePa[1]) > std::max(lauteste->spitzePa[0], lauteste->spitzePa[1])) lauteste = &e;
        faltungMax = std::max(faltungMax, e.faltungS / 2.0);
        antwortMax = std::max(antwortMax, e.antwortS / 2.0);
        tonMax = std::max(tonMax, e.tonFrames);
        if (e.taste % 12 == 0 || e.taste == 21 || e.taste == 108)
            MESSAGE("Taste ", e.taste, ": Spitze ", 20.0 * std::log10(e.spitzePa[0] / 20e-6), " / ",
                    20.0 * std::log10(e.spitzePa[1] / 20e-6), " dB SPL (left / right), Ton ", e.tonFrames / double(rate),
                    " s, Antwort je Hoerort ", e.antwortS / 2.0, " s, Faltung je Hoerort ", e.faltungS / 2.0, " s");
    }
    const double spitze = std::max(lauteste->spitzePa[0], lauteste->spitzePa[1]);
    MESSAGE("lautester Ton: Taste ", lauteste->taste, ", Spitze ", spitze, " Pa = ", 20.0 * std::log10(spitze / 20e-6),
            " dB SPL; kSchalldruckBezug fuer −6 dBFS Spitze: ", spitze / std::pow(10.0, -6.0 / 20.0), " Pa");
    MESSAGE("hoechstens (parallel gemessen): Antwort ", antwortMax, " s, Faltung ", faltungMax, " s; laengster Ton ",
            tonMax / double(rate), " s");
    MESSAGE("beim festen Bezug (kSchalldruckBezug ", kSoundPressureReference, " Pa): lautester Ton ",
            20.0 * std::log10(spitze / kSoundPressureReference), " dBFS");
}

}  // namespace

TEST_CASE("Loop Koerper 31c-7 Messteil (AW1 a, FT1 a, PG1 a)")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_31C7_MESSUNG") != 1)
    {
        MESSAGE("LUMIVIZ_31C7_MESSUNG nicht gesetzt — der Messteil laeuft nicht");
        return;
    }
    // jeder mitgelieferte Koerper (S151, 31c-8: PG1 a kippt, wenn eine Variante beim festen Bezug ueber 0 dBFS geht)
    const QDir ordner(QStringLiteral("asset/loop/instrument_bodies"));
    const QStringList namen = ordner.entryList({QStringLiteral("*.lvinstbody")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(!namen.isEmpty(), "die Test-Exe aus dem Projekt-Root starten");
    for (const QString& name : namen)
    {
        MESSAGE("=== ", name.toStdString());
        kp::Body koerper;
        REQUIRE(loadBody(ordner.filePath(name), koerper));
        messeKoerper(koerper);
    }
}
