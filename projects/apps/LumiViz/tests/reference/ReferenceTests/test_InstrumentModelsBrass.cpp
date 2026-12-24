/**
 ****************************************************************************************
 * @file   test_InstrumentModelsBlech.cpp
 * @brief  InstrumentModels, Stufe 34m: Klasse 7 (Lippe und Rohr) — der Kern `lipReed` in Rechenfassung 2 (34m-7b, LR28 a)
 *         (docs/audio/Instrumente_IC_Konzept.md §6, Teilplan 34m-7)
 *
 * @author Patrik Neunteufel
 * @date   Dezember 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine.
 *
 * - Tafel, Fabrik, Vorlagen, Werte hin und zurueck.
 * - Der Rohr-Kern unter `gemeinsam/Rohr` an geschlossenen Faellen (aus IC `test_gemeinsam`).
 * - Das Spiel: spielbare Tasten und Zielton (LR17 a, LR22 a, LR19 a, LR10 a), Ruhespalt als Gesetz (LR25 a), β_eff aus dem
 *   Brassiness-Potential gegen die Herleitung §7.3 (LR13 a), Blasdruck (LR14 a).
 * - **Der Kern gegen die Analyse an je drei Toenen** (fertig, wenn von 34m-7b): an der Lippenfrequenz des Tals der Analyse
 *   an der genauen Eingangsimpedanz die Schwelle des Kerns im Zeitbereich (Posaune und Trompete mit dem Mass des
 *   Pruefstands, das Alphorn am Ton nach §4.3) und ihr Ton, dazu der Pegel: der abgestrahlte Druck des Kerns je Fluss der
 *   Lippe an den Teiltoenen gegen die genaue Uebertragung mit dem Abstrahlgesetz nach LR26 a.
 * - Das Verhalten mit fester Steuerung: Schmettern hebt den Schwerpunkt (LR12 a, LR13 a), Kette mit Zug, Vibrato, Growl,
 *   Daempfer, Wah-Wah, Determinismus, innere Groesse ueber den Kern.
 *
 * Entfernt mit 34m-7b (LR28 a): die Abdruecke Bit fuer Bit gegen IC (`werte/blech_ic.txt`) und der Stimmer Bit fuer Bit
 * (BS1 a, `werte/blech_stimmung_ic.txt`) — sie belegten die Uebernahme der Rechenfassung 1 (S247, Journal J91–J93); die
 * Schleife mit Kessel (`Rohrschleife`); die IC-Faelle, die an der IC-Stimmung hingen (Posaune und Trompete auf ±10 Cent je
 * Note, Alphorn gegen Marcinnò mit der Bohrung der Vorlage) — der Waechter „jede Taste spricht an“ kam mit 34m-7e.
 *
 * Seit 34m-7c die Rechenzeit (skalar gegen AVX), seit 34m-7d der Stimmer, seit 34m-7e **der Waechter „jede Taste des
 * Umfangs spricht an“** (WB1 a): jedes Instrument durch seinen Stimmer gestimmt (rund 2½ min fuer alle drei), dann jede
 * Taste bei pp, mf, ff ueber den Kern — der Ton steht, liegt auf ±10 Cent, und pp < mf < ff im Pegel; die bekannten
 * Abweichungen mit Wert; rot bei absichtlich verstimmten Werten. Seit 34m-7f **die Bezugsdatei `werte/blech_ic.txt` der
 * Rechenfassung 2** (vom Kern geschrieben mit `LUMIVIZ_BLECH_BEZUG_SCHREIBEN=1`, Journal J95): 49 Abdruecke Bit fuer Bit mit
 * der Stimmung der Datei, die Stimmung selbst vergleicht der Waechter; und **der Messfall der Zielgroessen aus 34m-6**
 * (`LUMIVIZ_34M_MESSUNG=<datei.md>`). Seit S275 (K1) **der Waechter der Periodizitaet**: jede Taste bei pp, mf, ff, die
 * Energie neben den Teiltoenen; was ueber −40 dB liegt, steht mit Wert in `werte/blech_periodisch.txt` (bekannte
 * Abweichung bis K1-1, neu mit `LUMIVIZ_BLECH_PERIODISCH_SCHREIBEN=1`).
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "AudioCore/Loudness.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentMeasure/BlowingThreshold.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentMeasure/BrassMeasurement.hpp"
#include "InstrumentMeasure/BrassTuning.hpp"
#include "InstrumentMeasure/SustainedTone.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/brass/BrassCore.hpp"
#include "InstrumentModels/brass/Bores.hpp"
#include "InstrumentModels/common/ModalResonator.hpp"
#include "InstrumentModels/common/Tube.hpp"
#include "InstrumentModels/common/Polbank.hpp"
#include "InstrumentModels/common/DotProduct.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::brass;

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr int kRate = 48000;
const double kFis1 = 440.0 * std::exp2((30 - 69) / 12.0);

double cent(double a, double b) { return 1200.0 * std::log2(a / b); }

const Preset& vorlage(std::string_view name)
{
    for (const Preset& v : presets())
        if (v.name == name) return v;
    FAIL("keine Vorlage " << name);
    return presets().front();
}

/// Das Tal der Analyse an der genauen Eingangsimpedanz: Lippenfrequenz, Schwelle, Ton.
struct Ort
{
    double lippeHz = 0.0, druckPa = 0.0, hz = 0.0;
};

/// Je Spitze (1 … ) das Tal; `ziel` > 0: die Spitze naechst diesem Ton (Alphorn: n · Fis1).
Ort ortDerSpitze(const BrassPerformance& s, std::size_t spitze, double zusatz = 0.0)
{
    const std::vector<lumi::measure::PeakThreshold> je =
        lumi::measure::thresholdPerPeak(lumi::measure::gridOfBore(s, zusatz, 1400.0), lumi::measure::lipFrom(s));
    REQUIRE(je.size() >= spitze);
    const lumi::measure::Threshold& w = je[spitze - 1].threshold;
    REQUIRE(w.pressurePa > 0.0);
    return {w.lipHz, w.pressurePa, w.hz};
}

Ort ortAmTon(const BrassPerformance& s, double ziel)
{
    const std::vector<lumi::measure::PeakThreshold> je =
        lumi::measure::thresholdPerPeak(lumi::measure::gridOfBore(s, 0.0, 1400.0), lumi::measure::lipFrom(s));
    const lumi::measure::PeakThreshold* best = nullptr;
    for (const auto& x : je)
        if (x.threshold.pressurePa > 0.0 && (!best || std::abs(std::log(x.peak.hz / ziel)) < std::abs(std::log(best->peak.hz / ziel)))) best = &x;
    REQUIRE(best != nullptr);
    return {best->threshold.lipHz, best->threshold.pressurePa, best->threshold.hz};
}

int ersteTaste(const BrassPerformance& s) { return s.keys.empty() ? s.noteMin : s.keys.front().note; }

/// Ein Ton mit fester Lippe (`lippeHz`), festem Druck und Zusatzlaenge; innere Groessen gemerkt.
std::vector<float> spiele(const BrassPerformance& s, double lippeHz, double druckPa, double dauerS, BrassInner& innen, double zusatz = 0.0,
                          BrassStroke* aenderung = nullptr)
{
    BrassStroke a;
    a.chain = {{0.0, ersteTaste(s), lippeHz}};
    a.expression = 0.5;
    a.holdS = dauerS + 1.0;
    a.rate = kRate;
    if (aenderung != nullptr)
    {
        aenderung->chain.front().hz = lippeHz;
        a = *aenderung;
    }
    innen.rememberCup = true;
    std::vector<float> t;
    BrassController st;
    st.lipPerNote.assign(a.chain.size(), 1.0);
    st.extra.assign(a.chain.size(), zusatz);
    st.pressurePa = druckPa;
    computeBrassToneControlled(s, a, st, t, static_cast<std::int64_t>(dauerS * kRate), &innen);
    return t;
}

/// Die Antwort einer Folge bei f im Fenster [von, bis) s mit Hann-Fenster.
Complex fenster(const std::vector<double>& x, double hz, double vonS, double bisS)
{
    const auto i0 = static_cast<std::size_t>(vonS * kRate), i1 = std::min(x.size(), static_cast<std::size_t>(bisS * kRate));
    Complex s(0.0, 0.0);
    for (std::size_t i = i0; i < i1; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i - i0) / static_cast<double>(i1 - i0));
        s += w * x[i] * std::exp(Complex(0.0, -2.0 * kPi * hz * static_cast<double>(i) / kRate));
    }
    return s;
}

/// Der Pegel: an den Teiltoenen des Grundtons der abgestrahlte Druck des Kerns je Fluss der Lippe gegen die genaue
/// Uebertragung (`AbstrahlungJeFluss` der ganzen Bohrung, LR26 a); groesste Abweichung in dB an den Teiltoenen bis
/// `bisHz` mit Fluss ueber 1 % des staerksten. Linear (β = 0), damit der Weg vom Fluss zum Druck linear ist. Gemessen im
/// eingeschwungenen Ton (Fenster 3–4 s; bis S273 1,0–1,6 s — am Alphorn nach LR11-2 a lag das im Einschwingen, 0,68 statt
/// 0,23 dB bei einem Filter, das den Teilton auf 0,003 dB trifft: Proben `2026-12-14_S274_zr1.md` §5).
double pegelGegenUebertragung(BrassPerformance s, const Ort& o, double bisHz, std::string& zeilen)
{
    s.beta = 0.0;
    BrassInner innen;
    (void)spiele(s, o.lippeHz, 2.0 * o.druckPa, 4.0, innen);
    const std::vector<double>& u = innen.flow;
    std::vector<double> p = innen.sum;
    // der Grundton: groesster Betrag des Flusses um den Ton der Analyse
    double f0 = o.hz, best = 0.0;
    for (double f = 0.97 * o.hz; f <= 1.03 * o.hz; f += 0.02)
    {
        const double b = std::abs(fenster(u, f, 3.0, 4.0));
        if (b > best)
        {
            best = b;
            f0 = f;
        }
    }
    const RadiationPerFlow ziel(wholeBore(s, 0.0), kRate, s.air());
    std::vector<Complex> uk, pk;
    double groesstU = 0.0;
    for (int k = 1; k * f0 <= bisHz; ++k)
    {
        uk.push_back(fenster(u, k * f0, 3.0, 4.0));
        pk.push_back(fenster(p, k * f0, 3.0, 4.0));
        groesstU = std::max(groesstU, std::abs(uk.back()));
    }
    double groesste = 0.0;
    std::ostringstream o2;
    for (std::size_t k = 0; k < uk.size(); ++k)
    {
        if (std::abs(uk[k]) < 0.01 * groesstU) continue;
        const double f = (k + 1) * f0;
        const double db = 20.0 * std::log10(std::abs(pk[k] / uk[k]) / std::abs(ziel(f)));
        o2 << " " << k + 1 << ": " << db;
        groesste = std::max(groesste, std::abs(db));
    }
    zeilen = "Grundton " + std::to_string(f0) + " Hz, dB je Teilton:" + o2.str();
    return groesste;
}

double schwerpunkt(const std::vector<double>& t, double vonS, std::size_t n)
{
    const auto ab = static_cast<std::size_t>(vonS * kRate);
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = t[ab + i] * (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n)));
    std::vector<std::complex<double>> s(n / 2 + 1);
    fft().forward(x, s);
    double a = 0.0, b = 0.0;
    for (std::size_t k = 1; k < s.size(); ++k)
    {
        a += static_cast<double>(k) * std::norm(s[k]);
        b += std::norm(s[k]);
    }
    return a / b * kRate / static_cast<double>(n);
}

double rms(const std::vector<double>& t, double vonS, double bisS)
{
    double e = 0.0;
    const auto i0 = static_cast<std::size_t>(vonS * kRate), i1 = static_cast<std::size_t>(bisS * kRate);
    for (std::size_t i = i0; i < i1; ++i) e += t[i] * t[i];
    return std::sqrt(e / static_cast<double>(i1 - i0));
}

}  // namespace

TEST_CASE("InstrumentModels 34m-7b Kern lipReed: Tafel, Fabrik, Vorlagen, Werte hin und zurueck")
{
    const std::vector<std::string> namen = cores().names();
    CHECK(std::find(namen.begin(), namen.end(), std::string(kCoreName)) != namen.end());
    const CoreType& t = coreType();
    CHECK(checkTable(t.table).empty());
    CHECK(t.table.algorithmVersion == 4);  // S293 (34m-10g-3)
    CHECK(t.table.keyRangeFrom == "noteMin");
    CHECK(t.table.referenceValue == std::string(kReference));
    CHECK(t.info.computePath == ComputePath::Chain);
    REQUIRE(presets().size() == 3);
    CHECK(presets()[0].name == "trombone");
    CHECK(presets()[1].name == "alphorn");
    CHECK(presets()[2].name == "trumpet");
    for (const Preset& v : presets())
    {
        CAPTURE(v.name);
        Values w = valuesOf(v);
        // ungestimmt: richteWerte meldet genau die leeren gestimmten Kurven (seit 34m-8 zehn: dazu Oeffnung pp / mf / ff, Nachklang;
        // seit S272 21: dazu zehn Stufen und die Dynamik, BD1 a, BD3 a; seit S282 22: dazu der Anteil der Lippe, ST1-2 a)
        const std::vector<std::string> f = sanitizeValues(t.table, w);
        CHECK(f.size() == 22);
        for (const std::string& e : f) CHECK_MESSAGE(e.find("tuned value empty") != std::string::npos, e);
        const BrassPerformance s = performanceFrom(w);
        CHECK(valuesFrom(s) == valuesFrom(v.performance));
        CHECK(s.keys.size() == v.performance.keys.size());
        CHECK(s.valveM == v.performance.valveM);
        CHECK(s.bore.input.sections.size() == v.performance.bore.input.sections.size());
        CHECK(s.bore.rest.sections.size() == v.performance.bore.rest.sections.size());
        CHECK(s.bore.rest.end == Termination::Unflanged);
        REQUIRE(s.prepared != nullptr);
        if (s.resonator == Resonator::Modal)
        {
            // RT3 e: die Pole der Bohrung und zwei des Hochpasses ueber dem Band (K und der reelle Pol)
            CHECK(s.prepared->impedance.pol.size() == static_cast<std::size_t>(s.modalPole) + 2);
            CHECK(s.prepared->output.fir.size() == 1024);
        }
        else
        {
            CHECK(s.prepared->zu.size() == s.dampers.size() + 1);
            CHECK(s.prepared->term.zz.size() == 512);
            CHECK(s.prepared->zu.front().reflection.size() == 2048);
        }
    }
    CHECK(vorlage("alphorn").performance.resonator == Resonator::Modal);
    CHECK(vorlage("trombone").performance.resonator == Resonator::Loop);
}

TEST_CASE("InstrumentModels 34m-2 IC test_gemeinsam: Rohr — Zylinder offen und geschlossen, Kegel als Treppe, Kern trifft Z(w)")
{
    const Air luft;
    Bore b;
    b.sections = {{0.5, 0.01, 0.01}};
    b.losses = false;
    b.end = Termination::Ideal;
    const std::vector<ImpedanceMode> offen = impedanceModes(b, 1200.0, false, 1.0);
    REQUIRE(offen.size() >= 3);
    for (int n = 1; n <= 3; ++n) CHECK(offen[static_cast<std::size_t>(n - 1)].hz == doctest::Approx(cylinderPeakHz(0.5, n, true)).epsilon(1e-5));
    b.end = Termination::Closed;
    const std::vector<ImpedanceMode> zu = impedanceModes(b, 1100.0, false, 1.0);
    REQUIRE(zu.size() >= 3);
    for (int n = 1; n <= 3; ++n) CHECK(zu[static_cast<std::size_t>(n - 1)].hz == doctest::Approx(cylinderPeakHz(0.5, n, false)).epsilon(1e-5));
    // mit Verlusten und Abstrahlung: tiefer — Endkorrektur 0,6133·a und die langsamere Welle der Wandverluste
    b.losses = true;
    b.end = Termination::Open;
    const std::vector<ImpedanceMode> echt = impedanceModes(b, 1200.0, false, 1.0);
    const double f0 = luft.speedOfSound / (4.0 * (0.5 + 0.6133 * 0.01));
    const double rv = 0.01 * std::sqrt(2.0 * kPi * f0 * luft.density / luft.viscosity);
    const double eps = (1.0 + (luft.gamma - 1.0) / std::sqrt(luft.prandtl)) / (std::sqrt(2.0) * rv);
    CHECK(echt[0].hz == doctest::Approx(f0 / (1.0 + eps)).epsilon(1e-3));
    CHECK(echt[0].q > 10.0);
    CHECK(echt[0].q < 200.0);
    // ein Kegel: halbe Stufe aendert die Spitzen kaum
    Bore kegel;
    kegel.sections = {{0.6, 0.005, 0.03}};
    const std::vector<ImpedanceMode> k1 = impedanceModes(kegel, 1500.0, false, 1.0);
    Bore kegel2;
    kegel2.sections = {{0.3, 0.005, 0.0175}, {0.3, 0.0175, 0.03}};
    const std::vector<ImpedanceMode> k2 = impedanceModes(kegel2, 1500.0, false, 1.0);
    REQUIRE(k1.size() == k2.size());
    for (std::size_t i = 0; i < k1.size(); ++i) CHECK(k1[i].hz == doctest::Approx(k2[i].hz).epsilon(1e-3));
    // der Kern: Antwort auf einen Flussstoss gleich der Summe der Moden Σ C s/(s² + βs + ω²)
    TubeCore kern(echt, 48000.0);
    std::vector<double> p(48000);
    for (std::size_t i = 0; i < p.size(); ++i)
    {
        const double u = i == 0 ? 48000.0 : 0.0;
        p[i] = kern.previous() + kern.passThrough() * u;
        kern.after(u);
    }
    for (const double f : {echt[0].hz, 0.5 * (echt[0].hz + echt[1].hz)})
    {
        Complex s(0.0, 0.0);
        for (std::size_t i = 0; i < p.size(); ++i) s += p[i] * std::exp(Complex(0.0, -2.0 * kPi * f * i / 48000.0));
        s /= 48000.0;
        Complex z(0.0, 0.0);
        const Complex sw(0.0, 2.0 * kPi * f);
        for (const ImpedanceMode& m : echt)
        {
            const double wn = 2.0 * kPi * m.hz;
            z += m.peak * wn / m.q * sw / (sw * sw + wn / m.q * sw + wn * wn);
        }
        CHECK(std::abs(s) == doctest::Approx(std::abs(z)).epsilon(0.02));
    }
}

TEST_CASE("InstrumentModels 34m-7b Spiel: Tasten, Zielton, Ruhespalt, beta_eff, Blasdruck")
{
    const BrassPerformance& p = vorlage("trombone").performance;
    const BrassPerformance& al = vorlage("alphorn").performance;
    const BrassPerformance& tr = vorlage("trumpet").performance;
    // LR17 a: B♭1 und 41 … 74
    CHECK(playable(p, 34));
    for (int n = 35; n <= 40; ++n) CHECK_FALSE(playable(p, n));
    for (int n = 41; n <= 74; ++n) CHECK(playable(p, n));
    CHECK_FALSE(playable(p, 75));
    CHECK(targetToneHz(p, 69) == doctest::Approx(440.0));
    // LR22 a: 54 … 82 mit den Standardgriffen (34m-7d: Bit k = Ventil k; klingend, notiert zwei Halbtoene hoeher —
    // Dis4 (notiert F4) Griff 1, F4 und B♭4 offen, H3 (notiert Cis4) Griff 123, Fis3 (notiert Gis3) Griff 23)
    REQUIRE(tr.keys.size() == 29);
    for (const Key& t : tr.keys) CHECK(t.naturalTone == 0);
    const auto griffVon = [&](int note) {
        for (const Key& t : tr.keys)
            if (t.note == note) return t.grip;
        return -2;
    };
    CHECK(griffVon(63) == 1);
    CHECK(griffVon(65) == 0);
    CHECK(griffVon(70) == 0);
    CHECK(griffVon(59) == 7);
    CHECK(griffVon(54) == 6);
    CHECK(playable(tr, 54));
    CHECK(playable(tr, 82));
    CHECK_FALSE(playable(tr, 83));
    // BF2 a, LR10 a: Naturtoene 2 … 18 auf ihren Tasten, auf n · Fis1
    REQUIRE(al.keys.size() == 17);
    CHECK(playable(al, 42));
    CHECK_FALSE(playable(al, 43));
    CHECK(targetToneHz(al, 42) == doctest::Approx(2.0 * kFis1));
    CHECK(targetToneHz(al, 66) == doctest::Approx(8.0 * kFis1));
    CHECK(targetToneHz(al, 72) == doctest::Approx(11.0 * kFis1));  // das Alphorn-Fa, 49 Cent unter C5
    CHECK(targetToneHz(al, 80) == doctest::Approx(18.0 * kFis1));
    for (int n = 81; n <= 83; ++n) CHECK_FALSE(playable(al, n));
    // LR25 a, LW1 a, NG1 a: ein Lippengesetz fuer alle drei
    for (const BrassPerformance* x : {&p, &tr, &al})
    {
        CHECK(restGap(*x, 210.0) == doctest::Approx(0.49e-3));
        CHECK(restGap(*x, 420.0) == doctest::Approx(0.49e-3 * std::pow(2.0, -0.6)));
        CHECK(lipMass(*x, 210.0) == doctest::Approx(16.7));
        CHECK(lipMass(*x, 420.0) == doctest::Approx(16.7 * std::pow(2.0, -0.6)));
        CHECK(x->lipQFactor == 9.5);
        CHECK(x->lipTransverseRatio == 1.18);
        CHECK(x->lipTransverseQFactor == doctest::Approx(1.2 * 9.5));
        CHECK(transverseStrength(*x, 155.0) == doctest::Approx(1.1 * std::pow(2.0, -1.0 / 3.0)));
        CHECK(transverseStrength(*x, 1000.0) == doctest::Approx(1.1).epsilon(1e-4));
        CHECK(x->airC == 26.85);
        CHECK(x->pressureMaxPa == 25000.0);
    }
    CHECK(p.slideExtra == 0.02);  // NG2 a: nur die Posaune hat einen Zug
    CHECK(p.slidePositionCent == 30.0);
    CHECK(tr.slideExtra == 0.0);
    CHECK(al.slideExtra == 0.0);
    // LR13 a gegen die Herleitung §7.3 (Posaune 1. Lage 1,96, 7. Lage 1,63); das Alphorn ohne Schmettern
    MESSAGE("beta_eff Posaune 1. / 7. Lage " << effectiveBeta(p, 0.0) << " / " << effectiveBeta(p, kSlideConn88HM) << ", Trompete offen / alle Ventile "
                                             << effectiveBeta(tr, 0.0) << " / " << effectiveBeta(tr, kAllValvesM));
    CHECK(effectiveBeta(p, 0.0) == doctest::Approx(1.96).epsilon(0.01));
    CHECK(effectiveBeta(p, kSlideConn88HM) == doctest::Approx(1.63).epsilon(0.01));
    CHECK(effectiveBeta(tr, 0.0) > 1.2);
    CHECK(effectiveBeta(al, 0.0) == 0.0);
    // LR14 a
    BrassPerformance s = p;
    s.thresholdPerNote = curveFromPoints({{34, 1000.0}, {74, 1000.0}});
    CHECK(blowingPressure(s, 58, 0.0) == doctest::Approx(1250.0));
    CHECK(blowingPressure(s, 58, 1.0) == doctest::Approx(3400.0));
    CHECK(blowingPressure(s, 58, 0.5) == doctest::Approx(1250.0 * std::sqrt(3400.0 / 1250.0)));
    s.endPerNote = curveFromPoints({{34, 2000.0}, {74, 2000.0}});
    CHECK(blowingPressure(s, 58, 1.0) == doctest::Approx(2000.0));
    // eine nicht spielbare Taste klingt nicht
    BrassStroke a;
    a.chain = {{0.0, 37, 300.0}};
    std::vector<float> t;
    BrassController st{{1.0}, {0.0}, 2000.0};
    computeBrassToneControlled(p, a, st, t, 4800);
    CHECK(std::all_of(t.begin(), t.end(), [](float x) { return x == 0.0f; }));
}

TEST_CASE("InstrumentModels 34m-7b Kern gegen die Analyse an je drei Toenen: Ton, Schwelle, Pegel")
{
    struct Fall
    {
        std::string name;
        const BrassPerformance* spiel;
        std::size_t spitze;  ///< Posaune, Trompete: Spitze; Alphorn: Naturton
    };
    const BrassPerformance& p = vorlage("trombone").performance;
    const BrassPerformance& tr = vorlage("trumpet").performance;
    const BrassPerformance& al = vorlage("alphorn").performance;
    const std::vector<Fall> faelle = {{"Posaune", &p, 2}, {"Posaune", &p, 4}, {"Posaune", &p, 6}, {"Trompete", &tr, 2}, {"Trompete", &tr, 4},
                                      {"Trompete", &tr, 6}, {"Alphorn", &al, 4}, {"Alphorn", &al, 10}, {"Alphorn", &al, 16}};
    struct Ergebnis
    {
        Ort a;
        lumi::measure::CoreThreshold c;
        double pegel = 0.0;
        std::string zeilen;
    };
    std::vector<Ergebnis> e(faelle.size());
    parallelJe(faelle.size(), [&](std::size_t i) {
        const Fall& f = faelle[i];
        const bool modal = f.spiel->resonator == Resonator::Modal;
        e[i].a = modal ? ortAmTon(*f.spiel, static_cast<double>(f.spitze) * kFis1) : ortDerSpitze(*f.spiel, f.spitze);
        const Ort& a = e[i].a;
        e[i].c = modal ? lumi::measure::thresholdAtTone(*f.spiel, a.lippeHz, 0.0, a.hz, a.druckPa / 4.0, 4.0 * a.druckPa, 3.0)
                       : lumi::measure::coreThreshold(*f.spiel, a.lippeHz, 0.0, a.druckPa / 4.0, 4.0 * a.druckPa);
        e[i].pegel = pegelGegenUebertragung(*f.spiel, a, 6000.0, e[i].zeilen);
    });
    for (std::size_t i = 0; i < faelle.size(); ++i)
    {
        const Fall& f = faelle[i];
        const Ergebnis& r = e[i];
        const double faktor = r.c.pressurePa / r.a.druckPa;
        const double c = r.c.hz > 0.0 ? cent(r.c.hz, r.a.hz) : 1e9;
        MESSAGE(f.name << " " << f.spitze << ": A " << r.a.druckPa << " Pa bei f_L " << r.a.lippeHz << " Hz, Ton " << r.a.hz << " Hz | Kern C/A "
                       << faktor << ", Ton " << c << " Cent | Pegel gegen die Uebertragung hoechstens " << r.pegel << " dB (" << r.zeilen << ")");
        CAPTURE(f.name);
        CAPTURE(f.spitze);
        REQUIRE(r.c.pressurePa > 0.0);
        CHECK_FALSE(r.c.belowFrom);
        // §2.3: Posaune C/A 1,001–1,055, Ton +0,5 … +1,8 Cent; Trompete 0,984–1,008, −1,2 … +2,0; §10.2 Alphorn 1,008–1,039
        CHECK(faktor >= 0.97);
        CHECK(faktor <= 1.10);
        CHECK(std::abs(c) <= 4.0);
        // Rechenfassung 4 (S293): der Ton sitzt an der Resonanz, hohe Teiltoene laufen oefter um — die Daempfung der Huelle
        // cos²(πf/f_s) je Umlauf (J98) ist bei 5,6 kHz 1,2 dB; gemessen Trompete 1,11 / 1,13 / 1,20 dB, Posaune bis 0,75 dB, je am
        // hoechsten Teilton unter 6 kHz. Grenzen: an der Schleife ein Umlauf bei 6 kHz (1,4 dB), Alphorn (modal) 0,6 dB
        // SS1-1 a (S277): an der Trompete bekannte Abweichung bis 1,0 dB — die Huelle der Rechenfassung 3 setzt zwischen
        // zwei Stoessen das Mittel zweier Nachbarn an die Kante und daempft linear bis cos²(πf/f_s) je Umlauf (gemessen
        // 0,62 / 0,93 dB; Journal J98); Posaune und Alphorn weiter 0,6 dB
        CHECK(r.pegel <= (f.name == "Alphorn" ? 0.6 : 1.4));
    }
}

namespace
{
Values werteAusBeleg(const Preset& v);  // unten, aus werte/blech_ic.txt
}

TEST_CASE("InstrumentModels 34m-7b Verhalten: Schmettern, Kette mit Zug, Vibrato, Growl, Daempfer, Wah-Wah")
{
    const BrassPerformance& p = vorlage("trombone").performance;
    const Ort o4 = ortDerSpitze(p, 4);
    // Schmettern (LR12 a, LR13 a; §7.3: Schwerpunkt an Spitze 4 bei 3 x Schwelle 838 statt 619 Hz mit β = 1,2)
    {
        BrassPerformance linear = p;
        linear.beta = 0.0;
        BrassInner mit, ohne;
        (void)spiele(p, o4.lippeHz, 3.0 * o4.druckPa, 1.2, mit);
        (void)spiele(linear, o4.lippeHz, 3.0 * o4.druckPa, 1.2, ohne);
        const double sm = schwerpunkt(mit.sum, 0.8, 16384), so = schwerpunkt(ohne.sum, 0.8, 16384);
        MESSAGE("Schmettern an Spitze 4 bei 3 x Schwelle: Schwerpunkt " << sm << " Hz, linear " << so << " Hz");
        CHECK(sm > 1.1 * so);
    }
    // Kette mit Zug: zwei Noten, die zweite einen Ganzton tiefer ueber den Zug
    {
        const double laengeGanz = length(p.bore.input) + p.bore.cylinderLengthM + length(p.bore.rest);
        const double z2 = laengeGanz * (std::exp2(2.0 / 12.0) - 1.0);
        BrassStroke a;
        a.chain = {{0.0, 58, o4.lippeHz}, {0.6, 56, o4.lippeHz * std::exp2(-2.0 / 12.0)}};
        a.holdS = 1.2;
        a.rate = kRate;
        BrassController st{{1.0, 1.0}, {0.0, z2}, 2.0 * o4.druckPa};
        const lumi::measure::BrassTone m = lumi::measure::measureBrassControlled(p, a, st, static_cast<std::int64_t>(1.3 * kRate));
        REQUIRE(m.isOscillating);
        MESSAGE("Kette: zweite Note " << cent(m.playingHz, o4.hz * std::exp2(-2.0 / 12.0)) << " Cent neben einem Ganzton unter dem ersten Ton");
        CHECK(std::abs(cent(m.playingHz, o4.hz * std::exp2(-2.0 / 12.0))) < 15.0);
    }
    // Vibrato der Lippe moduliert den Ton
    {
        BrassStroke v;
        v.chain = {{0.0, 58, o4.lippeHz}};
        v.holdS = 2.5;
        v.vibratoCent = 30.0;
        v.vibratoHz = 5.0;
        BrassInner innen;
        const std::vector<float> t = spiele(p, o4.lippeHz, 2.0 * o4.druckPa, 1.5, innen, 0.0, &v);
        std::vector<double> x(t.begin() + 24000, t.begin() + 72000);
        const lumi::measure::Pitch th = lumi::measure::pitch(x, kRate, 0.5 * o4.hz, 2.0 * o4.hz);
        double lo = 1e9, hi = 0.0;
        for (const double f : th.hz)
            if (f > 0.0)
            {
                lo = std::min(lo, f);
                hi = std::max(hi, f);
            }
        CHECK(cent(hi, lo) > 5.0);
    }
    // Growl aendert den Ton; der Daempfer (Cup) ist leiser
    {
        BrassStroke g;
        g.chain = {{0.0, 58, o4.lippeHz, true}};
        g.holdS = 2.0;
        BrassInner mitG, ohneG;
        const std::vector<float> a = spiele(p, o4.lippeHz, 2.0 * o4.druckPa, 0.8, mitG, 0.0, &g);
        const std::vector<float> b = spiele(p, o4.lippeHz, 2.0 * o4.druckPa, 0.8, ohneG);
        CHECK(a != b);
        BrassStroke d;
        d.chain = {{0.0, 58, o4.lippeHz}};
        d.holdS = 2.0;
        d.dampers = 1;
        BrassInner mitD, ohneD;
        (void)spiele(p, o4.lippeHz, 2.0 * o4.druckPa, 0.8, mitD, 0.0, &d);
        (void)spiele(p, o4.lippeHz, 2.0 * o4.druckPa, 0.8, ohneD);
        MESSAGE("Cup bei fester Lippe: " << 20.0 * std::log10(rms(mitD.sum, 0.5, 0.8) / rms(ohneD.sum, 0.5, 0.8)) << " dB");
        CHECK(mitD.sum != ohneD.sum);
    }
    // die Daempfer am gestimmten Instrument (wie gespielt): je Daempfer der Pegel gegen offen und die Verstimmung
    {
        const BrassPerformance g = performanceFrom(werteAusBeleg(vorlage("trombone")));
        const std::vector<int> tasten = {41, 46, 50, 53, 58, 62, 65, 70};
        struct Lauf
        {
            double lk = -200.0, cent = 1e9;
        };
        std::vector<Lauf> l(tasten.size() * 12);
        parallelJe(l.size(), [&](std::size_t i) {
            const int note = tasten[i / 12];
            const int d = static_cast<int>(i % 4) - 1;
            const double e = 0.5 * static_cast<double>(i / 4 % 3);
            BrassStroke x;
            x.chain = {{0.0, note, targetToneHz(g, note)}};
            x.expression = e;
            x.holdS = 5.0;
            x.dampers = d;
            BrassInner innen;
            innen.rememberCup = true;
            std::vector<float> t;
            computeBrassTone(g, x, t, 4 * kRate, &innen);
            const lumi::measure::BrassRun m = lumi::measure::measureRun(innen, 4.0, blowingPressure(g, note, e));
            l[i] = {m.sound.lk, m.hz > 0.0 ? cent(m.hz, targetToneHz(g, note)) : 1e9};
        });
        const char* namen[] = {"straight", "cup", "harmon"};
        const char* st[] = {"pp", "mf", "ff"};
        for (std::size_t d = 1; d < 4; ++d)
            for (std::size_t k = 0; k < 3; ++k)
            {
                std::ostringstream o;
                std::vector<double> db;
                for (std::size_t n = 0; n < tasten.size(); ++n)
                {
                    const Lauf &m = l[12 * n + 4 * k + d], &offen = l[12 * n + 4 * k];
                    db.push_back(m.lk - offen.lk);
                    o << " " << tasten[n] << ": " << db.back() << " dB / " << m.cent << " Cent;";
                }
                std::sort(db.begin(), db.end());
                MESSAGE("Posaune gestimmt, " << std::string(namen[d - 1]) << " " << std::string(st[k]) << " gegen offen, Median " << db[db.size() / 2] << " dB:" << o.str());
                CHECK(db[db.size() / 2] < 0.0);
            }
    }
    // Wah-Wah am Harmon: die Hand schliesst und oeffnet, der Pegel folgt
    {
        REQUIRE(p.dampers.size() >= 3);
        BrassStroke w;
        w.chain = {{0.0, 58, o4.lippeHz}};
        w.holdS = 2.0;
        w.dampers = 2;
        w.wah = {{0.0, 0.0}, {0.55, 0.0}, {0.6, 1.0}};
        BrassStroke ohneWah = w;
        ohneWah.wah.clear();
        BrassInner mit, ohne;
        (void)spiele(p, o4.lippeHz, 2.0 * o4.druckPa, 1.2, mit, 0.0, &w);
        (void)spiele(p, o4.lippeHz, 2.0 * o4.druckPa, 1.2, ohne, 0.0, &ohneWah);
        const double zu = 20.0 * std::log10(rms(mit.sum, 0.35, 0.55)), offen = 20.0 * std::log10(rms(mit.sum, 0.85, 1.05)),
                     stets = 20.0 * std::log10(rms(ohne.sum, 0.85, 1.05));
        MESSAGE("Harmon Wah-Wah: zu " << zu << " dB, offen " << offen << " dB, ohne Wah " << stets << " dB");
        CHECK(offen - zu > 3.0);
        CHECK(std::abs(offen - stets) < 1.5);
    }
}

TEST_CASE("InstrumentModels 34m-7b Determinismus ueber Threads, innere Groesse mouthpiecePressure ueber den Kern")
{
    const BrassPerformance& p = vorlage("trombone").performance;
    const BrassPerformance& al = vorlage("alphorn").performance;
    const Ort op = ortDerSpitze(p, 4), oa = ortAmTon(al, 8.0 * kFis1);
    std::vector<std::vector<float>> a(2), b(2);
    const auto rechne = [&](std::size_t i, std::vector<float>& t) {
        BrassInner innen;
        t = i == 0 ? spiele(p, op.lippeHz, 2.0 * op.druckPa, 0.6, innen) : spiele(al, oa.lippeHz, 2.0 * oa.druckPa, 0.6, innen);
    };
    for (std::size_t i = 0; i < 2; ++i) rechne(i, a[i]);
    parallelJe(2, [&](std::size_t i) { rechne(i, b[i]); }, 2);
    for (std::size_t i = 0; i < 2; ++i) CHECK(a[i] == b[i]);
    // ueber den Kern mit gestimmten Werten (je Kurve ein Punkt: die Lippe am Tal der Analyse, Schwelle der Analyse)
    Values w = valuesOf(vorlage("trombone"));
    const int note = 58;
    const auto einPunkt = [&](double x) {
        Curve k = curveFromPoints({{note, x}});
        k.evidenceLevel = EvidenceLevel::Calculation;
        k.origin = "Test";
        return k;
    };
    const double r = op.lippeHz / targetToneHz(p, note);
    w.set(std::string(kLip), einPunkt(r));
    w.set(std::string(kLipSoft), einPunkt(r));
    w.set(std::string(kLipLoud), einPunkt(r));
    w.set(std::string(kSlide), einPunkt(0.0));
    w.set(std::string(kThreshold), einPunkt(op.druckPa));
    w.set(std::string(kEnd), einPunkt(1e5));
    // 34m-8: die Lippe beginnt in Ruhe (Oeffnung 0, wie vor LR16 a neu), Nachklang 1 s
    for (const std::string_view n : {kOpening, kOpeningSoft, kOpeningLoud}) w.set(std::string(n), einPunkt(0.0));
    w.set(std::string(kTail), einPunkt(1.0));
    // BD1 a, BD3 a (S272): Staerke je Stufe linear, Dynamik 20 dB — der Fall spielt Stufe 0
    for (int s = 0; s < dynamics::kLevels; ++s) w.set(dynamics::levelName(s), einPunkt(1.0 + dynamics::velocityLevelDb(s) / 20.0));
    w.set(std::string(dynamics::kDynamics), einPunkt(20.0));
    w.set(std::string(kLipShare), einPunkt(1.0));  // ST1-2 a (S282): geht nicht in den Ton ein
    const std::vector<std::string> f = sanitizeValues(coreType().table, w);
    REQUIRE_MESSAGE(f.empty(), (f.empty() ? std::string() : f.front()));
    std::vector<std::string> fehler;
    const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, w, &fehler);
    REQUIRE_MESSAGE(k != nullptr, (fehler.empty() ? std::string() : fehler.front()));
    ToneJob auftrag = singleNote(note, targetToneHz(p, note), 0, 19200, 28800, 48000.0);
    InnerQuantities innere;
    innere.requested = {std::string(kInnerCup)};
    std::vector<float> t;
    k->compute(auftrag, t, &innere);
    REQUIRE(innere.result.size() == 1);
    const std::vector<double>& kessel = innere.result.front().values;
    REQUIRE(kessel.size() == 28800);
    const BrassPerformance ps = performanceFrom(w);
    BrassStroke ka = strokeFrom(auftrag, ps);
    ka.outputCup = true;
    std::vector<float> kt;
    computeBrassTone(ps, ka, kt, 28800);
    for (std::size_t i = 0; i + 240 < kessel.size(); i += 997) CHECK(kt[i] == static_cast<float>(kessel[i] / ps.outputReference));
    // der Ton klingt
    double e = 0.0;
    for (const float x : t) e += double(x) * x;
    CHECK(e > 0.0);
}

namespace
{

/// 34m-7c: ein Ton mit fester Steuerung (Lippe, Zusatzlaenge, Blasdruck), wie er fuer die Rechenzeit gemessen wird.
struct ZeitFall
{
    std::string name;
    const BrassPerformance* spiel = nullptr;
    BrassStroke anschlag;
    BrassController steuerung;
    bool gesteuert = true;  ///< false: ueber den Weg der App (Kurven des Spiels, Expression je Frame, 34m-8)
};

Values werteAusBeleg(const Preset& v);

std::vector<float> rechneZeitFall(const ZeitFall& f, double dauerS)
{
    std::vector<float> t;
    if (!f.gesteuert)
    {
        computeBrassTone(*f.spiel, f.anschlag, t, static_cast<std::int64_t>(std::llround(dauerS * kRate)));
        return t;
    }
    computeBrassToneControlled(*f.spiel, f.anschlag, f.steuerung, t, static_cast<std::int64_t>(std::llround(dauerS * kRate)));
    return t;
}

/// Die Faelle der Rechenzeit: je Instrument ein ruhiger Ton, dazu die Posaune mit dem Zug zwischen den Saetzen (zwei Saetze
/// je Takt) und mit Harmon und halb geschlossener Hand (vier Saetze je Takt, der schwerste Fall der Schleife).
std::vector<ZeitFall> zeitFaelle()
{
    const BrassPerformance& p = vorlage("trombone").performance;
    const BrassPerformance& tr = vorlage("trumpet").performance;
    const BrassPerformance& al = vorlage("alphorn").performance;
    const double laengeGanz = length(p.bore.input) + p.bore.cylinderLengthM + length(p.bore.rest);
    const double z2 = laengeGanz * (std::exp2(2.0 / 12.0) - 1.0);
    const auto fall = [](std::string name, const BrassPerformance& s, const Ort& o, double zusatz, int daempfer, bool handHalb) {
        ZeitFall f;
        f.name = std::move(name);
        f.spiel = &s;
        f.anschlag.chain = {{0.0, ersteTaste(s), o.lippeHz}};
        f.anschlag.expression = 0.5;
        f.anschlag.holdS = 10.0;
        f.anschlag.rate = kRate;
        f.anschlag.dampers = daempfer;
        if (handHalb) f.anschlag.wah = {{0.0, 0.5}};
        f.steuerung.lipPerNote = {1.0};
        f.steuerung.extra = {zusatz};
        f.steuerung.pressurePa = 2.0 * o.druckPa;
        return f;
    };
    const Ort oz = ortDerSpitze(p, 4, z2);
    // die Hand stets in Bewegung: Wah-Wah 4 Hz von zu nach offen und zurueck, ueber den ganzen Ton
    ZeitFall bewegt = fall("Posaune, Zug zwei Halbtoene, Harmon mit Hand stets bewegt (Wah 4 Hz)", p, oz, z2, 2, true);
    bewegt.anschlag.wah.clear();
    for (int k = 0; k <= 80; ++k) bewegt.anschlag.wah.emplace_back(0.125 * k, k % 2 == 0 ? 0.0 : 1.0);
    // dazu der Zug stets in Bewegung: eine Kette von 8 Noten je Sekunde zwischen Zug zu und zwei Halbtoenen (der Zug
    // erreicht sein Ziel nicht ganz, er wandert fast jeden Takt)
    ZeitFall kette = bewegt;
    kette.name = "Posaune, Kette 8 Noten je s ueber den Zug, Harmon mit Hand stets bewegt (schwerster Fall)";
    const Ort o0 = ortDerSpitze(p, 4);
    kette.anschlag.chain.clear();
    kette.steuerung.lipPerNote.clear();
    kette.steuerung.extra.clear();
    for (int k = 0; k < 80; ++k)
    {
        const bool unten = k % 2 == 1;
        kette.anschlag.chain.push_back({0.125 * k, ersteTaste(p), unten ? oz.lippeHz : o0.lippeHz});
        kette.steuerung.lipPerNote.push_back(1.0);
        kette.steuerung.extra.push_back(unten ? z2 : 0.0);
    }
    // 34m-8 (S272): ueber den Weg der App mit den gestimmten Kurven aus werte/blech_ic.txt an der mittleren spielbaren
    // Taste — die Expression ruhend 0,5 und laufend (Crescendo 0 → 1 ueber 2 s: Blasdruck und Lippe je Frame)
    static const std::vector<BrassPerformance> gestimmt = [] {
        std::vector<BrassPerformance> v;
        for (const char* n : {"trombone", "trumpet", "alphorn"}) v.push_back(performanceFrom(werteAusBeleg(vorlage(n))));
        return v;
    }();
    std::vector<ZeitFall> app;
    const char* namen[] = {"Posaune", "Trompete", "Alphorn (modal)"};
    for (std::size_t i = 0; i < gestimmt.size(); ++i)
    {
        const BrassPerformance& s = gestimmt[i];
        std::vector<int> tasten;
        for (int n = s.noteMin; n <= s.noteMax; ++n)
            if (playable(s, n)) tasten.push_back(n);
        const int note = tasten[tasten.size() / 2];
        // je Fall die Punkte der Spur Expression: ruhend 0,5 und 1 (ein Punkt), laufend konstant 0,5 (zwei gleiche Punkte:
        // der Rechenweg ohne Aenderung der Physik), laufend Crescendo 0 → 1
        const std::vector<std::pair<std::string, std::vector<LanePoint>>> arten = {
            {"ruhend 0,5", {{0, 0.5}}},
            {"ruhend 1", {{0, 1.0}}},
            {"laufend konstant 0,5", {{0, 0.5}, {2 * kRate, 0.5}}},
            {"laufend (Crescendo 0 → 1)", {{0, 0.0}, {2 * kRate, 1.0}}}};
        for (const auto& [art, punkte] : arten)
        {
            ToneJob auf = singleNote(note, targetToneHz(s, note), 0, static_cast<Frames>(10 * kRate), static_cast<Frames>(10 * kRate), kRate);
            auf.lanes = {Lane{std::string(lane::kExpression), punkte}};
            ZeitFall f;
            f.name = std::string(namen[i]) + " Taste " + std::to_string(note) + ", Weg der App, Expression " + art;
            f.spiel = &s;
            f.anschlag = strokeFrom(auf, s);
            f.gesteuert = false;
            app.push_back(std::move(f));
        }
    }
    std::vector<ZeitFall> alle = {fall("Posaune, Zug zu", p, ortDerSpitze(p, 4), 0.0, -1, false),
            fall("Posaune, Zug zwei Halbtoene (zwei Saetze)", p, oz, z2, -1, false),
            fall("Posaune, Zug zwei Halbtoene, Harmon mit Hand halb (vier Saetze)", p, oz, z2, 2, true),
            bewegt,
            kette,
            fall("Trompete", tr, ortDerSpitze(tr, 4), 0.0, -1, false),
            fall("Alphorn (modal)", al, ortAmTon(al, 8.0 * kFis1), 0.0, -1, false)};
    for (ZeitFall& f : app) alle.push_back(std::move(f));
    return alle;
}

struct WegZurueck
{
    ~WegZurueck() { setTickPath(SimdSelection::Automatic); }
};

}  // namespace

TEST_CASE("InstrumentModels 34m-7c Skalarprodukt mit AVX Bit fuer Bit wie skalar, am FIR und am ganzen Ton")
{
    if (!avxPossible())
    {
        MESSAGE("dieser Rechner kann kein AVX - nur der skalare Weg wird gerechnet");
        CHECK(std::string(tickPath()) == "scalar");
        return;
    }
    const WegZurueck zurueck;
    CHECK(std::string(tickPath()) == "avx");
    // am Skalarprodukt: Laengen mit jedem Rest, die Laengen der Filter, Werte ueber viele Groessenordnungen
    std::uint64_t z = 0x9E3779B97F4A7C15ull;
    const auto zufall = [&] {
        z ^= z << 13;
        z ^= z >> 7;
        z ^= z << 17;
        const double u = static_cast<double>(z >> 11) / 9007199254740992.0;
        return (u - 0.5) * std::exp2(static_cast<double>(z % 41) - 20.0);
    };
    std::vector<double> a(2051), b(2051);
    for (double& x : a) x = zufall();
    for (double& x : b) x = zufall();
    for (std::size_t n : {0, 1, 2, 3, 4, 5, 7, 8, 15, 16, 17, 31, 32, 33, 511, 512, 513, 1023, 1024, 2047, 2048, 2051})
        for (std::size_t versatz : {0, 1, 3})
        {
            if (n + versatz > a.size()) continue;
            setTickPath(SimdSelection::Scalar);
            const double s = dotProduct(a.data() + versatz, b.data(), n);
            setTickPath(SimdSelection::Avx);
            const double v = dotProduct(a.data() + versatz, b.data(), n);
            CHECK_MESSAGE(s == v, "n " << n << ", Versatz " << versatz << ": " << s << " gegen " << v);
            // gegen die Summe in long double der Reihe nach: nur Rundung
            long double genau = 0.0L, betrag = 0.0L;
            for (std::size_t j = 0; j < n; ++j)
            {
                genau += static_cast<long double>(a[j + versatz]) * b[j];
                betrag += std::abs(static_cast<long double>(a[j + versatz]) * b[j]);
            }
            CHECK(std::abs(static_cast<long double>(s) - genau) <= 1e-14L * betrag);
            // das lineare Mischen zweier Filter (Zug, Hand)
            std::vector<double> ms(n), mv(n);
            setTickPath(SimdSelection::Scalar);
            mixLinear(a.data() + versatz, b.data(), 0.3, ms.data(), n);
            setTickPath(SimdSelection::Avx);
            mixLinear(a.data() + versatz, b.data(), 0.3, mv.data(), n);
            CHECK_MESSAGE(ms == mv, "Mischen n " << n << ", Versatz " << versatz);
        }
    // an der Polbank: Laengen mit jedem Rest bis zur Bank des Alphorns; je Takt skalar gegen AVX, beide gegen
    // std::complex mit der Summe der Reihe nach (dieselben Zustaende, die Summe nur in anderer Reihenfolge gerundet)
    for (std::size_t n : {0, 1, 3, 4, 5, 8, 113})
    {
        std::vector<Complex> pol(n), gewicht(n);
        for (std::size_t k = 0; k < n; ++k)
        {
            const double r = 0.999 - 0.01 * std::abs(zufall()) / std::exp2(20.0), w = 2.0 * kPi * (0.001 + 0.4 * static_cast<double>(k) / 113.0);
            pol[k] = std::polar(r, w);
            gewicht[k] = Complex(zufall(), zufall());
        }
        PoleBank bs(pol, gewicht), bv(pol, gewicht);
        std::vector<Complex> zust(n, Complex(0.0, 0.0));
        bool gleich = true, nahe = true;
        for (int t = 0; t < 4000; ++t)
        {
            const double e = t < 2000 ? zufall() : 0.0;
            setTickPath(SimdSelection::Scalar);
            const double s = bs.step(e);
            setTickPath(SimdSelection::Avx);
            const double v = bv.step(e);
            double r = 0.0, betrag = 0.0;
            for (std::size_t k = 0; k < n; ++k)
            {
                zust[k] = pol[k] * zust[k] + e;
                const double x = 2.0 * (gewicht[k] * zust[k]).real();
                r += x;
                betrag += std::abs(x);
            }
            gleich = gleich && s == v;
            nahe = nahe && std::abs(s - r) <= 1e-13 * betrag;
        }
        CHECK_MESSAGE(gleich, "Polbank " << n << " Pole: skalar gegen AVX");
        CHECK_MESSAGE(nahe, "Polbank " << n << " Pole: gegen std::complex");
        CHECK(bs.size() == n);
    }
    // am ganzen Ton: jede Art der Schleife und der modale Weg
    for (const ZeitFall& f : zeitFaelle())
    {
        setTickPath(SimdSelection::Scalar);
        CHECK(std::string(tickPath()) == "scalar");
        const std::vector<float> s = rechneZeitFall(f, 0.4);
        setTickPath(SimdSelection::Avx);
        const std::vector<float> v = rechneZeitFall(f, 0.4);
        double e = 0.0;
        for (const float x : s) e += double(x) * x;
        CHECK_MESSAGE(e > 0.0, f.name);
        CHECK_MESSAGE(s == v, f.name);
    }
}

TEST_CASE("InstrumentModels 34m-7c Messfall Rechenzeit (LUMIVIZ_34M7C_ZEIT)")
{
    const char* ziel = std::getenv("LUMIVIZ_34M7C_ZEIT");
    if (!ziel || !*ziel)
    {
        MESSAGE("LUMIVIZ_34M7C_ZEIT=<datei.md> nicht gesetzt — nichts gemessen");
        return;
    }
    const WegZurueck zurueck;
    const char* malText = std::getenv("LUMIVIZ_34M7C_MAL");
    const int mal = malText && *malText ? std::max(1, std::atoi(malText)) : 3;
    constexpr double dauerS = 2.0;
    std::ofstream md(ziel);
    REQUIRE(md.good());
    md << "# 34m-7c Rechenzeit der Klasse 7 (Messfall LUMIVIZ_34M7C_ZEIT)\n\n"
       << "Je Fall ein Ton von " << dauerS << " s auf einem Thread (die Vorbereitung vorher einmal, sie ist gemerkt), "
       << mal << " Runden, die Wege abwechselnd; je Weg die kleinste Zeit. AVX moeglich: " << (avxPossible() ? "ja" : "nein") << ".\n\n"
       << "| Fall | skalar s | skalar % Echtzeit | AVX s | AVX % Echtzeit | skalar / AVX |\n|---|---|---|---|---|---|\n";
    for (const ZeitFall& f : zeitFaelle())
    {
        (void)rechneZeitFall(f, 0.05);  // Vorbereitung gemerkt
        double best[2] = {1e300, 1e300};
        for (int r = 0; r < mal; ++r)
            for (int w = 0; w < 2; ++w)
            {
                if (w == 1 && !avxPossible()) continue;
                setTickPath(w == 0 ? SimdSelection::Scalar : SimdSelection::Avx);
                const auto t0 = std::chrono::steady_clock::now();
                const std::vector<float> t = rechneZeitFall(f, dauerS);
                const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                CHECK(t.size() == static_cast<std::size_t>(dauerS * kRate));
                best[w] = std::min(best[w], s);
            }
        const double ps = 100.0 * best[0] / dauerS, pa = 100.0 * best[1] / dauerS;
        md << "| " << f.name << " | " << best[0] << " | " << ps << " | " << (avxPossible() ? best[1] : 0.0) << " | " << (avxPossible() ? pa : 0.0) << " | "
           << (avxPossible() ? best[0] / best[1] : 0.0) << " |\n";
        md.flush();
        MESSAGE(f.name << ": skalar " << ps << " %, AVX " << pa << " % der Echtzeit");
    }
    MESSAGE("geschrieben: " << ziel);
}

TEST_CASE("InstrumentModels 34m-7d Stimmer an je zwei Tasten: pp, mf, ff auf ±10 Cent, Schwelle, Ende, Kurven")
{
    struct Fall
    {
        std::string vorlage;
        std::vector<int> tasten;
    };
    // Posaune B♭2 und F3 (der Zug stimmt); Trompete F4 (offen) und C5 (Griff 1); Alphorn Naturtoene 8 und 12
    const std::vector<Fall> faelle = {{"trombone", {46, 53}}, {"trumpet", {65, 72}}, {"alphorn", {66, 73}}};
    for (const Fall& f : faelle)
    {
        const BrassPerformance& s = vorlage(f.vorlage).performance;
        std::vector<lumi::measure::BrassKeyReport> bericht;
        const lumi::measure::BrassTuning st = lumi::measure::brassTuning(s, f.tasten, &bericht);
        REQUIRE(bericht.size() == f.tasten.size());
        for (const lumi::measure::BrassKeyReport& r : bericht)
        {
            INFO(f.vorlage << " Taste " << r.note);
            CHECK(r.thresholdPa > 0.0);
            // am Alphorn erreicht der Ton an der Schwelle nicht jeden Naturton (am 8. nicht, §6.2): dann vom Tal aus
            if (f.vorlage != "alphorn") CHECK(r.placeOnTone);
            for (std::size_t k = 0; k < 3; ++k)
            {
                INFO("Staerke " << k);
                CHECK(r.strength[k].isSteady);
                CHECK(std::abs(r.strength[k].cent) <= 10.0);
            }
            CHECK(r.endPa >= r.strength[1].pressurePa);
            CHECK(r.strength[0].levelDbA < r.strength[2].levelDbA);
            MESSAGE(f.vorlage << " " << r.note << ": Register " << r.peak << ", Zusatz " << r.extraM << " m, S " << r.thresholdPa << " Pa, Cent pp/mf/ff "
                              << r.strength[0].cent << " / " << r.strength[1].cent << " / " << r.strength[2].cent << ", dB(A) " << r.strength[0].levelDbA << " … "
                              << r.strength[2].levelDbA << ", Ende " << r.endFactor << " S (" << r.endReason << "), " << r.seconds << " s");
        }
        for (const Curve* k : {&st.lip, &st.lipSoft, &st.lipLoud, &st.tension, &st.threshold, &st.end}) CHECK(k->points.size() == f.tasten.size());
        // die gestimmten Werte spielen den Ton ueber den Kern: mf auf der Taste
        BrassPerformance g = s;
        g.lipPerNote = st.lip;
        g.lipPerNoteSoft = st.lipSoft;
        g.lipPerNoteLoud = st.lipLoud;
        g.slidePerNote = st.tension;
        g.thresholdPerNote = st.threshold;
        g.endPerNote = st.end;
        const int note = f.tasten.front();
        BrassStroke a;
        a.chain = {{0.0, note, targetToneHz(g, note)}};
        a.expression = 0.5;
        a.holdS = 5.0;
        CHECK(blowingPressure(g, note, 0.5) == doctest::Approx(bericht.front().strength[1].pressurePa).epsilon(1e-9));
        BrassInner innen;
        std::vector<float> t;
        computeBrassTone(g, a, t, 4 * kRate, &innen);
        const lumi::measure::BrassTone m = lumi::measure::measureBrassTone(innen, a, 4 * kRate);
        REQUIRE(m.isOscillating);
        MESSAGE(f.vorlage << " " << note << " ueber den Kern im mf: " << cent(m.playingHz, targetToneHz(g, note)) << " Cent");
        CHECK(std::abs(cent(m.playingHz, targetToneHz(g, note))) <= 10.0);
    }
}

TEST_CASE("InstrumentModels 34m-7d Messfall Stimmer ueber den Umfang (LUMIVIZ_34M7D_MESSUNG)")
{
    const char* ziel = std::getenv("LUMIVIZ_34M7D_MESSUNG");
    if (!ziel || !*ziel)
    {
        MESSAGE("LUMIVIZ_34M7D_MESSUNG=<datei.md> nicht gesetzt — nichts gemessen (LUMIVIZ_34M7D_NUR=trombone,trumpet,alphorn)");
        return;
    }
    const char* nurText = std::getenv("LUMIVIZ_34M7D_NUR");
    const std::string nur = nurText ? nurText : "";
    std::ofstream md(ziel);
    REQUIRE(md.good());
    md << "# 34m-7d Stimmer der Rechenfassung 2 ueber den Umfang (Messfall LUMIVIZ_34M7D_MESSUNG)\n\n"
       << "Je Taste: Register, Zug bzw. Griff, Schwelle S an der gestimmten mf-Lippe (BS2 a; * = kein Ort auf der Taste, das Kennfeld vom Tal aus), je Staerke "
          "der Ton gegen die Taste (Cent), der Pegel in 1 m (dB(A)), die Zeit bis zum halben Hub ohne Anstoss und die Stellen "
          "des Kennfelds (stehend / davon ±10 Cent); das Ende der Kennlinie in Vielfachen von S.\n";
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        if (!nur.empty() && nur.find(name) == std::string::npos) continue;
        const BrassPerformance& s = vorlage(name).performance;
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<lumi::measure::BrassKeyReport> bericht;
        (void)lumi::measure::brassTuning(s, {}, &bericht);
        const double sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        md << "\n## " << name << "\n\nGestimmt in " << sekunden << " s auf " << kPoolMax << " Threads.\n\n"
           << "| Taste | Hz | Reg. | Zusatz m | Tal Cent | S Pa | pp Cent | mf Cent | ff Cent | pp dB(A) | mf dB(A) | ff dB(A) | halb pp / mf / ff s | Stellen pp / mf / ff | Ende |\n"
           << "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        std::array<int, 3> traegt = {0, 0, 0};
        std::array<double, 3> lo = {1e9, 1e9, 1e9}, hi = {-1e9, -1e9, -1e9};
        std::array<std::string, 3> nicht;
        for (const lumi::measure::BrassKeyReport& r : bericht)
        {
            md << "| " << r.note << " | " << r.targetHz << " | " << r.peak << " | " << r.extraM << " | " << r.valleyCent << " | " << r.thresholdPa
               << (r.placeOnTone ? "" : "*") << " |";
            for (std::size_t k = 0; k < 3; ++k) md << " " << (r.strength[k].isSteady ? std::to_string(r.strength[k].cent) : std::string("–")) << " |";
            for (std::size_t k = 0; k < 3; ++k) md << " " << (r.strength[k].isSteady ? std::to_string(r.strength[k].levelDbA) : std::string("–")) << " |";
            md << " " << r.strength[0].halfS << " / " << r.strength[1].halfS << " / " << r.strength[2].halfS << " | " << r.strength[0].positions << "/"
               << r.strength[0].within << " · " << r.strength[1].positions << "/" << r.strength[1].within << " · " << r.strength[2].positions << "/"
               << r.strength[2].within << " | " << r.endFactor << " S, " << r.endReason << " |\n";
            for (std::size_t k = 0; k < 3; ++k)
            {
                if (r.strength[k].isSteady && std::abs(r.strength[k].cent) <= 10.0)
                {
                    ++traegt[k];
                    lo[k] = std::min(lo[k], r.strength[k].levelDbA);
                    hi[k] = std::max(hi[k], r.strength[k].levelDbA);
                }
                else
                    nicht[k] += " " + std::to_string(r.note);
            }
            md.flush();
        }
        md << "\n";
        const std::string st[3] = {"pp", "mf", "ff"};
        for (std::size_t k = 0; k < 3; ++k)
        {
            md << "- " << st[k] << ": " << traegt[k] << " von " << bericht.size() << " Tasten auf ±10 Cent; nicht:" << (nicht[k].empty() ? " –" : nicht[k])
               << "; Pegel ueber die tragenden " << hi[k] - lo[k] << " dB(A)\n";
            MESSAGE(name << " " << st[k] << ": " << traegt[k] << " / " << bericht.size() << " auf ±10 Cent, nicht:" << nicht[k]);
        }
        MESSAGE(name << ": gestimmt in " << sekunden << " s");
        md.flush();
    }
    MESSAGE("geschrieben: " << std::string(ziel));
}

// --- 34m-7f: die Bezugsdatei werte/blech_ic.txt der Rechenfassung 2 ---------------------------------------------------

namespace
{

constexpr std::int64_t kAbdruckFrames = 28800;  // 0,6 s bei 48 kHz, wie der Beleg der Rechenfassung 1

std::string hexVon(double x)
{
    std::uint64_t b = 0;
    std::memcpy(&b, &x, sizeof b);
    char t[32];
    std::snprintf(t, sizeof t, "%016llx", static_cast<unsigned long long>(b));
    return t;
}

double ausHex(const std::string& h)
{
    const std::uint64_t b = std::stoull(h, nullptr, 16);
    double x = 0.0;
    std::memcpy(&x, &b, sizeof x);
    return x;
}

std::filesystem::path bezugsDatei() { return testpfade::ordner() / "werte" / "blech_ic.txt"; }

const std::vector<std::string>& gestimmteNamen()
{
    static const std::vector<std::string> n = {std::string(kLip),     std::string(kLipSoft),    std::string(kLipLoud),
                                               std::string(kSlide),       std::string(kThreshold),      std::string(kEnd),
                                               std::string(kOpening),  std::string(kOpeningSoft), std::string(kOpeningLoud),
                                               std::string(kTail)};
    static const std::vector<std::string> mitStufen = [] {
        std::vector<std::string> v = n;
        for (int k = 0; k < dynamics::kLevels; ++k) v.push_back(dynamics::levelName(k));  // BD1 a (S272)
        v.emplace_back(dynamics::kDynamics);                                                  // BD3 a
        v.emplace_back(kLipShare);                                                      // ST1-2 a (S282)
        return v;
    }();
    return mitStufen;
}

/// Die Bezugsdatei: Abdruecke, je Instrument und gestimmtem Wert die Punkte.
struct Beleg
{
    std::map<std::string, std::string> abdruck;
    std::map<std::string, std::string> bezugLv;  ///< 34m-9 (NT1 a): je Instrument der Bezug als Hex der 64 Bit
    std::map<std::string, std::map<std::string, std::vector<NoteValue>>> kurven;
};

const Beleg& beleg()
{
    static const Beleg b = [] {
        Beleg r;
        std::ifstream f(bezugsDatei());
        std::string zeile;
        while (std::getline(f, zeile))
        {
            std::istringstream z(zeile);
            std::string art, name;
            z >> art >> name;
            if (art == "abdruck" || art == "bezugLv")
            {
                std::string wert;
                z >> wert;
                (art == "abdruck" ? r.abdruck : r.bezugLv)[name] = wert;
            }
            else if (art == "kurve")
            {
                std::string welche, hex;
                int note = 0;
                z >> welche >> note >> hex;
                r.kurven[name][welche].push_back(NoteValue{note, ausHex(hex)});
            }
        }
        return r;
    }();
    return b;
}

/// Die Werte einer Vorlage mit der Stimmung aus der Datei (Bezug 1).
Values werteAusBeleg(const Preset& v)
{
    Values w = valuesOf(v);
    for (const std::string& n : gestimmteNamen())
    {
        Curve k;
        k.points = beleg().kurven.at(v.name).at(n);
        k.evidenceLevel = EvidenceLevel::Calculation;
        k.origin = "werte/blech_ic.txt";
        w.set(n, k);
    }
    w.set(std::string(kReference), 1.0);  // der Bezug kommt mit 34m-9 (Kopf der Datei)
    const std::vector<std::string> f = sanitizeValues(coreType().table, w);
    REQUIRE_MESSAGE(f.empty(), v.name << ": " << (f.empty() ? std::string() : f.front()));
    return w;
}

/// Die Faelle der Abdruecke je Spiel: tief / mitte / hoch der spielbaren Tasten bei Expression 0 / 0,5 / 1 (0,4 s gehalten),
/// an der Mitte Vibrato, Bend, Kette, Fall, Doit, Growl, mit Schleife die Daempfer und Wah-Wah am Harmon.
std::vector<std::pair<std::string, BrassStroke>> abdruckFaelle(const std::string& name, const BrassPerformance& s)
{
    std::vector<int> tasten;
    for (int n = s.noteMin; n <= s.noteMax; ++n)
        if (playable(s, n)) tasten.push_back(n);
    const std::size_t im = tasten.size() / 2;
    const int tief = tasten.front(), mitte = tasten[im], hoch = tasten.back();
    const auto ton = [&](int note, double e) {
        BrassStroke a;
        a.chain = {{0.0, note, targetToneHz(s, note)}};
        a.expression = e;
        a.holdS = 0.4;
        return a;
    };
    std::vector<std::pair<std::string, BrassStroke>> f;
    const std::string basis = "blech_" + name + "_m";
    const struct
    {
        const char* name;
        double e;
    } stufen[] = {{"e0", 0.0}, {"e05", 0.5}, {"e1", 1.0}};
    for (const int n : {tief, mitte, hoch})
        for (const auto& st : stufen) f.emplace_back(basis + std::to_string(n) + "_" + st.name, ton(n, st.e));
    const std::string m = basis + std::to_string(mitte);
    BrassStroke a = ton(mitte, 0.5);
    a.vibratoCent = 20.0;
    a.vibratoHz = 5.5;
    f.emplace_back(m + "_vibrato", a);
    a = ton(mitte, 0.5);
    a.pitchCent = -50.0;
    f.emplace_back(m + "_bend", a);
    a = ton(mitte, 0.5);
    const int davor = tasten[im - 2];
    a.chain.push_back({0.2, davor, targetToneHz(s, davor)});
    f.emplace_back(m + "_kette", a);
    a = ton(mitte, 0.5);
    a.end = EndKind::Fall;
    f.emplace_back(m + "_fall", a);
    a.end = EndKind::Doit;
    f.emplace_back(m + "_doit", a);
    a = ton(mitte, 0.5);
    a.chain.front().growl = true;
    f.emplace_back(m + "_growl", a);
    // BD1 a, BD3 a (S272): die Anschlagstufe ueber den Auftrag — −6 dB ueber der Dynamik, −30 dB darunter (Rest als Pegel)
    for (const int stufe : {-6, -30})
    {
        const ToneJob auf = singleNote(mitte, targetToneHz(s, mitte), stufe, static_cast<Frames>(0.4 * kRate), static_cast<Frames>(0.4 * kRate), kRate);
        f.emplace_back(m + "_stufe" + std::to_string(-stufe), strokeFrom(auf, s));
    }
    if (s.resonator == Resonator::Loop)
        for (std::size_t d = 0; d < s.dampers.size(); ++d)
        {
            a = ton(mitte, 0.5);
            a.dampers = static_cast<int>(d);
            f.emplace_back(m + "_daempfer" + std::to_string(d), a);
            if (s.dampers[d].restZu > 0.0)
            {
                a.wah = {{0.0, 1.0}, {0.2, 0.0}, {0.4, 1.0}};
                f.emplace_back(m + "_wah" + std::to_string(d), a);
            }
        }
    return f;
}

std::string abdruckVon(const BrassPerformance& s, const BrassStroke& a)
{
    std::vector<float> t;
    computeBrassTone(s, a, t, kAbdruckFrames);
    return fingerprint(t);
}

}  // namespace

namespace
{

/// Was der Waechter an einer Taste bei einer Staerke hoert.
struct Gehoert
{
    int note = 0;
    std::size_t staerke = 0;  ///< 0 pp, 1 mf, 2 ff
    bool steht = false;
    double cent = 0.0, la = -200.0;
};

/// Die gestimmten Werte einer Vorlage, wie sie der Stimmer liefert (der Weg von `InstrumentTuneTool`).
Values gestimmt(const Preset& v)
{
    Values w = valuesOf(v);
    const std::vector<std::string>& namen = gestimmteNamen();
    const lumi::measure::TunedValues g = lumi::measure::brassTuner().tune(cores(), w, namen);
    REQUIRE(g.size() == namen.size());
    for (const auto& [name, wert] : g) w.set(name, wert);
    const std::vector<std::string> f = sanitizeValues(coreType().table, w);
    REQUIRE_MESSAGE(f.empty(), (f.empty() ? std::string() : f.front()));
    return w;
}

/// Jede spielbare Taste bei pp, mf, ff ueber den Kern (Blasdruck nach LR14 a aus den gestimmten Kurven), gemessen wie der
/// Stimmer: der Ton steht (Hub im Kessel ueber dem halben Blasdruck, das letzte Fenster von 0,6 s gegen das 1,2 s davor auf
/// 3 %), Grundton und Pegel in 1 m aus `BlechMessung`.
std::vector<Gehoert> hoereUmfang(const BrassPerformance& s)
{
    std::vector<Gehoert> h;
    for (int note = s.noteMin; note <= s.noteMax; ++note)
        if (playable(s, note))
            for (std::size_t k = 0; k < 3; ++k) h.push_back({note, k});
    const bool modal = s.resonator == Resonator::Modal;
    parallelJe(h.size(), [&](std::size_t i) {
        Gehoert& g = h[i];
        const double ziel = targetToneHz(s, g.note);
        const double dauer = modal ? 12.0 : (ziel < 300.0 ? 6.0 : 4.0);
        BrassStroke a;
        a.chain = {{0.0, g.note, ziel}};
        a.expression = 0.5 * static_cast<double>(g.staerke);
        a.holdS = dauer + 1.0;
        a.rate = kRate;
        BrassInner innen;
        innen.rememberCup = true;
        std::vector<float> t;
        computeBrassTone(s, a, t, static_cast<std::int64_t>(dauer * kRate), &innen);
        const lumi::measure::BrassRun l = lumi::measure::measureRun(innen, dauer, blowingPressure(s, g.note, a.expression));
        if (l.hz <= 0.0) return;
        g.cent = cent(l.hz, ziel);
        g.steht = l.isSteady;
        g.la = l.sound.la;
    });
    return h;
}

/// Die Befunde: Taste und Staerke, an denen der Ton nicht steht oder ±10 Cent verfehlt, und Tasten, an denen der Pegel
/// nicht pp < mf < ff steigt (Staerke 3).
std::vector<std::pair<int, std::size_t>> befunde(const std::vector<Gehoert>& h)
{
    std::vector<std::pair<int, std::size_t>> b;
    for (const Gehoert& g : h)
        if (!g.steht || std::abs(g.cent) > 10.0) b.emplace_back(g.note, g.staerke);
    for (std::size_t i = 0; i + 2 < h.size(); i += 3)
        if (h[i].steht && h[i + 1].steht && h[i + 2].steht && !(h[i].la < h[i + 1].la && h[i + 1].la < h[i + 2].la)) b.emplace_back(h[i].note, 3);
    return b;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-7e Waechter: jede Taste des Umfangs spricht an (WB1 a), rot bei verstimmten Werten")
{
    // die bekannten Abweichungen mit Wert (Messfall 34m-7d): Taste, Staerke (3 = Pegel nicht steigend), erwartete Cent
    // (NaN = steht nicht bzw. Pegel), Grund
    struct Bekannt
    {
        std::string vorlage;
        int note;
        std::size_t staerke;
        double cent;
        std::string grund;
    };
    const std::vector<Bekannt> bekannt = {
        // S293 (Rechenfassung 4): Trompete H3 mit Griff 123 (bis S292 +15,6 / +12,3 Cent) liegt jetzt auf ±10 Cent (LF2 a)
        {"alphorn", 80, 3, std::numeric_limits<double>::quiet_NaN(), "18. Naturton: mf und ff beide am Deckel 25 kPa (BF2 a)"},
        // S277 (34m-10c, SS1 a): Posaune D5 „ff am Ende der Kennlinie leiser als mf“ (§9.7 Punkt 5) besteht nicht mehr —
        // mit der Stossregel nach der Flaechenregel waechst das ff dort (dynamicRange 6,2 → 9,1 dB)
    };
    BrassPerformance verstimmt;
    for (const Preset& v : presets())
    {
        const auto t0 = std::chrono::steady_clock::now();
        const Values w = gestimmt(v);
        const double stimmS = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        // die Stimmung Bit fuer Bit wie in werte/blech_ic.txt (34m-7f; neu schreiben mit LUMIVIZ_BLECH_BEZUG_SCHREIBEN=1)
        for (const std::string& n : gestimmteNamen())
        {
            INFO(v.name << " " << n);
            REQUIRE(beleg().kurven.count(v.name) == 1);
            CHECK(std::get<Curve>(*w.find(n)).points == beleg().kurven.at(v.name).at(n));
        }
        const BrassPerformance s = performanceFrom(w);
        const std::vector<Gehoert> h = hoereUmfang(s);
        const std::vector<std::pair<int, std::size_t>> b = befunde(h);
        MESSAGE(v.name << ": gestimmt in " << stimmS << " s, " << h.size() / 3 << " Tasten, " << b.size() << " Befunde");
        for (const auto& [note, staerke] : b)
        {
            const auto treffer = std::find_if(bekannt.begin(), bekannt.end(),
                                              [&](const Bekannt& k) { return k.vorlage == v.name && k.note == note && k.staerke == staerke; });
            const auto gehoert = std::find_if(h.begin(), h.end(), [&](const Gehoert& g) { return g.note == note && g.staerke == std::min<std::size_t>(staerke, 2); });
            INFO(v.name << " Taste " << note << " Staerke " << staerke << ": steht " << gehoert->steht << ", " << gehoert->cent << " Cent");
            REQUIRE_MESSAGE(treffer != bekannt.end(), "unbekannte Abweichung");
            MESSAGE("bekannt: " << v.name << " " << note << " / " << staerke << " — " << treffer->grund << ", " << gehoert->cent << " Cent");
            if (!std::isnan(treffer->cent)) CHECK(std::abs(gehoert->cent - treffer->cent) <= 5.0);
        }
        // jede bekannte Abweichung besteht noch (sonst ist sie zu streichen)
        for (const Bekannt& k : bekannt)
            if (k.vorlage == v.name)
            {
                INFO(k.vorlage << " " << k.note << " / " << k.staerke << " (" << k.grund << ")");
                CHECK(std::find(b.begin(), b.end(), std::make_pair(k.note, k.staerke)) != b.end());
            }
        if (v.name == "trombone") verstimmt = s;
    }
    // rot bei absichtlich verstimmten Werten: die Lippe im mf an jeder Taste der Posaune um 5 % hoeher
    for (NoteValue& p : verstimmt.lipPerNote.points) p.value *= 1.05;
    const std::vector<std::pair<int, std::size_t>> rot = befunde(hoereUmfang(verstimmt));
    std::size_t mf = 0;
    for (const auto& [note, staerke] : rot)
        if (staerke == 1) ++mf;
    MESSAGE("verstimmt (Lippe im mf +5 %): " << mf << " Befunde im mf");
    CHECK(mf > 10);
}


TEST_CASE("InstrumentModels 34m-7f Kern lipReed: die Bezugsdatei neu schreiben (LUMIVIZ_BLECH_BEZUG_SCHREIBEN=1)")
{
    const char* an = std::getenv("LUMIVIZ_BLECH_BEZUG_SCHREIBEN");
    if (!an || std::string(an) != "1")
    {
        MESSAGE("LUMIVIZ_BLECH_BEZUG_SCHREIBEN=1 stimmt alle drei Instrumente (rund 2½ min) und schreibt werte/blech_ic.txt neu");
        return;
    }
    std::ostringstream o;
    o << "# Bezug des Kerns lipReed, Rechenfassung 4 (34m-10g-3, S293) — gerechnet vom Kern in LumiViz (test_InstrumentModelsBlech,\n"
         "# LUMIVIZ_BLECH_BEZUG_SCHREIBEN=1, Release-clang; Testing-MSVC gibt dieselben Zeilen) — nicht von Hand aendern\n"
         "# Vermerk: bis S269 trug diese Datei den Beleg der IC-Vorlage (34m-1, Journal J91; Stand in Git bis e5b70cee); mit\n"
         "#   Rechenfassung 2 (LR28 a: Mundstueck als Eingangsglied, Lippe mit Quelle, Alphorn modal, Stimmer 34m-7d) sind alle\n"
         "#   Zeilen bewusst neu (Journal J95); mit Rechenfassung 3 (SS1 a: die Laufstrecke im Zylinder als konkave Huelle,\n"
         "#   Spruenge und steile Knicke bandbegrenzt) die Zeilen von Posaune und Trompete bewusst neu (Journal J98); mit\n"
         "#   Rechenfassung 4 (LW1 a, NG1 a, LF1 a, LF2 a, BF2 a: Lippe mit zwei Schwingungen, Luft 26,85 Grad, Stimmzug\n"
         "#   21 mm, Alphorn Naturtoene 2 - 18) alle Zeilen bewusst neu (Journal J99); mit 34m-10h-1 (S295: Blasdruck, Ventile und\n"
         "#   Zug am Wechsel gebundener Noten) nur die drei Zeilen _kette bewusst neu (Journal J100); mit BH4 a (S297: Ventile\n"
         "#   10 statt 20 ms) nur blech_trumpet_m68_kette (Journal J103)\n"
         "# abdruck <name> <sha256>: 28800 Frames bei 48 kHz ueber rechneBlechTon mit den gestimmten Kurven dieser Datei und dem\n"
         "#   Bezug 1; _e0/_e05/_e1 = Expression, 0,4 s gehalten; an der Mitte _vibrato (20 Cent, 5,5 Hz), _bend (-50 Cent),\n"
         "#   _kette (ab 0,2 s die zweite spielbare Taste darunter), _fall, _doit, _growl, _stufe6 / _stufe30 (Anschlagstufe\n"
         "#   ueber den Auftrag, BD1 a, BD3 a), _daempferN, _wahN (Hand zu und auf)\n"
         "# bezugLv <name> <hex der 64 Bit> <Zahl>: ausgangBezug nach kern::normiereNachTafel an der mittleren spielbaren\n"
         "#   Taste (NT1 a, 34m-9: Posaune 54, Trompete 68, Alphorn 61), 1 s, Stufe 0\n"
         "# kurve <name> <gestimmter Wert> <note> <hex> <Zahl>: die Stimmung (blechStimmer, 34m-7d, BS2 a, 34m-8) — lipRatio,\n"
         "#   lipRatioPp, lipRatioFf, slideExtension, blowingThreshold, blowingEnd, lipOpening, lipOpeningPp, lipOpeningFf\n"
         "#   (LR16 a), releaseTime (BW4 a), strengthAtLevel2 … strengthAtLevel20 (BD1 a), dynamicRange (BD3 a), lipPitchShare\n"
         "#   (ST1-2 a, S282: gespielte Cent je Cent auf lip bei mf, ±10 Cent, tonhoeheNahe)\n";
    std::vector<std::string> kurven, abdruecke, bezuege;
    for (const Preset& v : presets())
    {
        const auto beginn = std::chrono::steady_clock::now();
        Values w = gestimmt(v);
        w.set(std::string(kReference), 1.0);
        {
            // 34m-9 (NT1 a): der Bezug an der mittleren spielbaren Taste, wie ihn InstrumentTuneTool --reference setzt
            std::vector<std::string> fehler;
            const double bezug = normalizeByTable(cores(), kCoreName, w, &fehler);
            REQUIRE_MESSAGE(fehler.empty(), (fehler.empty() ? std::string() : fehler.front()));
            char z[200];
            std::snprintf(z, sizeof z, "bezugLv %s %s %.17g", v.name.c_str(), hexVon(bezug).c_str(), bezug);
            bezuege.emplace_back(z);
        }
        for (const std::string& n : gestimmteNamen())
            for (const NoteValue& p : std::get<Curve>(*w.find(n)).points)
            {
                char z[200];
                std::snprintf(z, sizeof z, "kurve %s %s %d %s %.17g", v.name.c_str(), n.c_str(), p.note, hexVon(p.value).c_str(), p.value);
                kurven.emplace_back(z);
            }
        const BrassPerformance s = performanceFrom(w);
        for (const auto& [name, a] : abdruckFaelle(v.name, s)) abdruecke.push_back("abdruck " + name + " " + abdruckVon(s, a));
        MESSAGE(v.name << ": gestimmt in " << std::chrono::duration<double>(std::chrono::steady_clock::now() - beginn).count() << " s");
    }
    for (const auto* liste : {&abdruecke, &bezuege, &kurven})
        for (const std::string& z : *liste) o << z << "\n";
    std::ofstream f(bezugsDatei(), std::ios::binary);
    f << o.str();
    REQUIRE(f.good());
    MESSAGE("geschrieben: " << bezugsDatei().string() << " (" << abdruecke.size() << " Abdruecke, " << kurven.size() << " Kurvenpunkte)");
}

TEST_CASE("InstrumentModels 34m-7f Kern lipReed: die Abdruecke aus werte/blech_ic.txt Bit fuer Bit")
{
    std::size_t geprueft = 0;
    for (const Preset& v : presets())
    {
        const BrassPerformance s = performanceFrom(werteAusBeleg(v));
        for (const auto& [name, a] : abdruckFaelle(v.name, s))
        {
            CAPTURE(name);
            REQUIRE(beleg().abdruck.count(name) == 1);
            CHECK(abdruckVon(s, a) == beleg().abdruck.at(name));
            ++geprueft;
        }
    }
    CHECK(geprueft == beleg().abdruck.size());
    // 34m-9 (NT1 a): der Bezug an der mittleren spielbaren Taste Bit fuer Bit wie die Zeilen bezugLv
    const std::map<std::string, int> mitte = {{"trombone", 54}, {"trumpet", 68}, {"alphorn", 61}};
    for (const Preset& v : presets())
    {
        CAPTURE(v.name);
        const Values w = werteAusBeleg(v);
        CHECK(middlePlayableKey(coreType(), w) == mitte.at(v.name));
        REQUIRE_MESSAGE(beleg().bezugLv.count(v.name) == 1, "bezugLv fehlt — LUMIVIZ_BLECH_BEZUG_SCHREIBEN=1");
        CHECK(hexVon(normalizeByTable(cores(), kCoreName, w)) == beleg().bezugLv.at(v.name));
    }
    // ueber den Kern: dieselbe Mitte bei Stufe 0 wie direkt (Expression ohne Spur 1, SK4 a)
    const Preset& p = vorlage("trombone");
    const Values w = werteAusBeleg(p);
    std::vector<std::string> fehler;
    const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, w, &fehler);
    REQUIRE_MESSAGE(k != nullptr, (fehler.empty() ? std::string() : fehler.front()));
    const BrassPerformance s = performanceFrom(w);
    ToneJob auftrag = singleNote(58, targetToneHz(s, 58), 0, 19200, kAbdruckFrames, 48000.0);
    std::vector<float> ueberKern, direkt;
    k->compute(auftrag, ueberKern);
    computeBrassTone(s, strokeFrom(auftrag, s), direkt, kAbdruckFrames);
    CHECK(fingerprint(ueberKern) == fingerprint(direkt));
}

namespace
{

/// Die Schwelle der Tenorposaune nach Gilbert u. a. 2018 (HP6 a) und der Trompete nach Doc u. a. 2023 Tab. I, in ln f / ln p
/// zwischen den Naturtoenen (wie die Proben S252).
double loglog(const std::vector<std::pair<double, double>>& tab, double f)
{
    std::size_t i = 0;
    while (i + 2 < tab.size() && f > tab[i + 1].first) ++i;
    return std::exp(std::log(tab[i].second) + std::log(f / tab[i].first) * std::log(tab[i + 1].second / tab[i].second) / std::log(tab[i + 1].first / tab[i].first));
}

const std::vector<std::pair<double, double>> kGilbert = {{57.0, 751},    {116.5, 944},  {173.8, 1372}, {232.7, 1779},
                                                         {293.9, 2333}, {347.8, 2888}, {414.7, 3916}, {465.2, 5109}};
const std::vector<std::pair<double, double>> kDoc = {{233.08, 1047}, {349.23, 1788}, {466.16, 2477}, {587.33, 3158}, {698.46, 4109}};

/// Ein Ton der Messung: je Taste und Staerke ueber `rechneBlechTon` mit den gestimmten Kurven.
struct Zielton
{
    int note = 0;
    std::size_t staerke = 0;
    double druck = 0.0;
    lumi::measure::BrassRun lauf;
    double cent = 0.0;     ///< Grundton der Messkette
    double centYin = 0.0;  ///< unabhaengig: YIN am abgestrahlten Druck (`messeBlechTon`)
    bool yin = false;
};

}  // namespace

TEST_CASE("InstrumentModels 34m-7f Messfall Zielgroessen aus 34m-6 am gebauten Kern (LUMIVIZ_34M_MESSUNG)")
{
    const char* ziel = std::getenv("LUMIVIZ_34M_MESSUNG");
    if (!ziel || !*ziel)
    {
        MESSAGE("LUMIVIZ_34M_MESSUNG=<datei.md> nicht gesetzt — nichts gemessen");
        return;
    }
    std::ofstream md(ziel);
    REQUIRE(md.good());
    md << "# 34m-7f Zielgroessen aus 34m-6 am gebauten Kern (Messfall LUMIVIZ_34M_MESSUNG)\n\n"
       << "Die Stimmung aus `werte/blech_ic.txt` (34m-7d, BS2 a), Bezug 1. Je spielbare Taste pp / mf / ff ueber `rechneBlechTon` "
          "(Blasdruck nach LR14 a aus den gestimmten Kurven, ohne Anstoss), Lauf 4 s (unter 300 Hz 6 s, Alphorn 12 s), gemessen "
          "mit `BlechMessung::messeLauf` in den letzten 0,6 s; die Tonhoehe zweifach: Grundton des Flusses (FFT, Phase) und "
          "unabhaengig YIN am abgestrahlten Druck (`messeBlechTon`). Pegel in 1 m am Ausgang des Kerns (LR26 a).\n";
    const char* st[3] = {"pp", "mf", "ff"};
    for (const Preset& v : presets())
    {
        const BrassPerformance s = performanceFrom(werteAusBeleg(v));
        const bool modal = s.resonator == Resonator::Modal;
        std::vector<Zielton> t;
        for (int note = s.noteMin; note <= s.noteMax; ++note)
            if (playable(s, note))
                for (std::size_t k = 0; k < 3; ++k) t.push_back({note, k});
        parallelJe(t.size(), [&](std::size_t i) {
            Zielton& z = t[i];
            const double hz = targetToneHz(s, z.note);
            const double dauer = modal ? 12.0 : (hz < 300.0 ? 6.0 : 4.0);
            BrassStroke a;
            a.chain = {{0.0, z.note, hz}};
            a.expression = 0.5 * static_cast<double>(z.staerke);
            a.holdS = dauer + 1.0;
            a.rate = kRate;
            BrassInner innen;
            innen.rememberCup = true;
            std::vector<float> ton;
            const auto frames = static_cast<std::int64_t>(dauer * kRate);
            computeBrassTone(s, a, ton, frames, &innen);
            z.druck = blowingPressure(s, z.note, a.expression);
            z.lauf = lumi::measure::measureRun(innen, dauer, z.druck);
            if (z.lauf.hz > 0.0) z.cent = cent(z.lauf.hz, hz);
            const lumi::measure::BrassTone y = lumi::measure::measureBrassTone(innen, a, frames);
            z.yin = y.isOscillating;
            if (y.isOscillating) z.centYin = cent(y.playingHz, hz);
        });
        md << "\n## " << v.name << "\n\n| Taste | Hz | S Pa | S / Messung | Ende / S | pp Cent (YIN) | mf Cent (YIN) | ff Cent (YIN) | dB(A) pp / mf / ff | "
           << "LK pp / mf / ff | halb pp / mf / ff s | Kessel min ff kPa |\n|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        std::array<int, 3> traegt{}, traegtYin{};
        int nichtEndlich = 0;
        std::array<double, 3> lkLo{1e9, 1e9, 1e9}, lkHi{-1e9, -1e9, -1e9}, halbLo{1e9, 1e9, 1e9}, halbHi{-1e9, -1e9, -1e9};
        // der Bereich, ueber den der Pruefstand S252 die Lautheit nannte (§9.2 Posaune 41–72, §9.4 Alphorn Naturtoene 3–16,
        // §10.1 Trompete der ganze Umfang)
        const int pruefVon = v.name == "trombone" ? 41 : (v.name == "alphorn" ? 49 : s.noteMin);
        const int pruefBis = v.name == "trombone" ? 72 : (v.name == "alphorn" ? 77 : s.noteMax);
        std::array<double, 3> lkLoP{1e9, 1e9, 1e9}, lkHiP{-1e9, -1e9, -1e9};
        double dynLo = 1e9, dynHi = -1e9, kesselLo = 1e9, kesselHi = -1e9, sLo = 1e9, sHi = -1e9, endeLo = 1e9, endeHi = -1e9;
        int endeUnterFf = 0;
        for (std::size_t i = 0; i + 2 < t.size(); i += 3)
        {
            const int note = t[i].note;
            const double hz = targetToneHz(s, note);
            const double sPa = valueAtNote(s.thresholdPerNote, note, Scale::Logarithmic), endePa = valueAtNote(s.endPerNote, note, Scale::Logarithmic);
            double mess = 0.0;
            if (v.name == "trombone") mess = loglog(kGilbert, hz);
            if (v.name == "trumpet") mess = loglog(kDoc, hz);
            md << "| " << note << " | " << hz << " | " << sPa << " | " << (mess > 0.0 ? std::to_string(sPa / mess) : std::string("–")) << " | " << endePa / sPa << " |";
            if (mess > 0.0)
            {
                sLo = std::min(sLo, sPa / mess);
                sHi = std::max(sHi, sPa / mess);
            }
            endeLo = std::min(endeLo, endePa / sPa);
            endeHi = std::max(endeHi, endePa / sPa);
            if (endePa < s.ffFactor * sPa) ++endeUnterFf;
            for (std::size_t k = 0; k < 3; ++k)
            {
                const Zielton& z = t[i + k];
                if (!z.lauf.isFinite) ++nichtEndlich;
                const bool gut = z.lauf.isSteady && std::abs(z.cent) <= 10.0;
                if (gut) ++traegt[k];
                if (z.yin && std::abs(z.centYin) <= 10.0) ++traegtYin[k];
                if (gut && note >= pruefVon && note <= pruefBis)
                {
                    lkLoP[k] = std::min(lkLoP[k], z.lauf.sound.lk);
                    lkHiP[k] = std::max(lkHiP[k], z.lauf.sound.lk);
                }
                if (gut)
                {
                    lkLo[k] = std::min(lkLo[k], z.lauf.sound.lk);
                    lkHi[k] = std::max(lkHi[k], z.lauf.sound.lk);
                    if (z.lauf.attackTransientS >= 0.0)
                    {
                        halbLo[k] = std::min(halbLo[k], z.lauf.attackTransientS);
                        halbHi[k] = std::max(halbHi[k], z.lauf.attackTransientS);
                    }
                }
                md << " " << (z.lauf.isSteady ? std::to_string(z.cent) : std::string("–")) << " (" << (z.yin ? std::to_string(z.centYin) : std::string("–")) << ") |";
            }
            md << " " << t[i].lauf.sound.la << " / " << t[i + 1].lauf.sound.la << " / " << t[i + 2].lauf.sound.la << " | " << t[i].lauf.sound.lk << " / "
               << t[i + 1].lauf.sound.lk << " / " << t[i + 2].lauf.sound.lk << " | " << t[i].lauf.attackTransientS << " / " << t[i + 1].lauf.attackTransientS << " / "
               << t[i + 2].lauf.attackTransientS << " | " << t[i + 2].lauf.cupMinPa / 1e3 << " |\n";
            if (t[i].lauf.isSteady && t[i + 2].lauf.isSteady)
            {
                dynLo = std::min(dynLo, t[i + 2].lauf.sound.la - t[i].lauf.sound.la);
                dynHi = std::max(dynHi, t[i + 2].lauf.sound.la - t[i].lauf.sound.la);
                kesselLo = std::min(kesselLo, t[i + 2].lauf.cupMinPa / 1e3);
                kesselHi = std::max(kesselHi, t[i + 2].lauf.cupMinPa / 1e3);
            }
        }
        const std::size_t n = t.size() / 3;
        md << "\n- Tasten auf ±10 Cent (Grundton, steht) pp / mf / ff: " << traegt[0] << " / " << traegt[1] << " / " << traegt[2] << " von " << n
           << "; unabhaengig mit YIN: " << traegtYin[0] << " / " << traegtYin[1] << " / " << traegtYin[2] << "\n"
           << "- nicht endliche Laeufe: " << nichtEndlich << "\n";
        for (std::size_t k = 0; k < 3; ++k)
            md << "- " << st[k] << ": Lautheit ueber den Umfang (LK der tragenden Tasten) " << lkHi[k] - lkLo[k] << " LU, ueber den Bereich des "
               << "Pruefstands (Tasten " << pruefVon << "–" << pruefBis << ") " << lkHiP[k] - lkLoP[k] << " LU (Grenze der Klasse 22 LU, LR21 a, "
               << "gilt im Waechter LP3 a der App); Zeit bis zum halben Hub ohne Anstoss " << halbLo[k] << " … " << halbHi[k] << " s\n";
        md << "- Dynamik pp → ff je Taste " << dynLo << " … " << dynHi << " dB(A); Kessel im ff " << kesselLo << " … " << kesselHi << " kPa\n"
           << "- Ende der Kennlinie " << endeLo << " … " << endeHi << " · S, unter 3,4 · S an " << endeUnterFf << " Tasten\n";
        if (sHi > 0.0) md << "- Schwelle gegen die Messung (" << (v.name == "trombone" ? "Gilbert u. a. 2018, Tenor" : "Doc u. a. 2023 Tab. I") << "): " << sLo << " … " << sHi << "\n";
        if (v.name == "trumpet")
        {
            // Fletcher & Tarnopolsky 1999 Abb. 1, Spieler GC: groesster Blasdruck und dB(A) in 1 m (Herleitung §9.7 Punkt 2)
            const double gc[4][3] = {{60, 6.6, 102}, {65, 6.8, 103}, {72, 12.6, 108}, {77, 19.8, 112}};
            md << "- Fletcher GC am groessten Druck (Modell auf der Achse nicht gerechnet, LR26 a ueber alle Richtungen):";
            for (const auto& g : gc)
            {
                // wie der Pruefstand (§10.1): beim gemessenen Blasdruck die Lippe im Kennfeld um die ff-Lippe (±8 %,
                // Schritte 0,5 %), der stehende Ton der Taste am naechsten
                const int note = static_cast<int>(g[0]);
                const double hz = targetToneHz(s, note);
                BrassStroke a;
                a.chain = {{0.0, note, hz}};
                a.expression = 1.0;
                a.holdS = 5.0;
                const BrassController basis = controllerFrom(s, a);
                std::vector<double> lippen;
                for (double x = -0.08; x <= 0.0801; x += 0.005) lippen.push_back(basis.lipPerNote.front() * std::exp(x));
                std::vector<lumi::measure::BrassRun> l(lippen.size());
                parallelJe(lippen.size(), [&](std::size_t i) {
                    BrassController steuerung = basis;
                    steuerung.lipPerNote = {lippen[i]};
                    steuerung.pressurePa = g[1] * 1e3;
                    BrassInner innen;
                    innen.rememberCup = true;
                    std::vector<float> ton;
                    computeBrassToneControlled(s, a, steuerung, ton, 4 * kRate, &innen);
                    l[i] = lumi::measure::measureRun(innen, 4.0, steuerung.pressurePa);
                });
                const lumi::measure::BrassRun* best = nullptr;
                for (const lumi::measure::BrassRun& x : l)
                    if (x.isSteady && x.hz > 0.0 && (!best || std::abs(cent(x.hz, hz)) < std::abs(cent(best->hz, hz)))) best = &x;
                if (best)
                    md << " " << note << ": " << best->sound.la << " gegen " << g[2] << " dB(A) (" << (best->sound.la - g[2]) << ", " << cent(best->hz, hz) << " Cent);";
                else
                    md << " " << note << ": kein stehender Ton;";
            }
            md << "\n";
        }
        md.flush();
        MESSAGE(v.name << ": ±10 Cent " << traegt[0] << " / " << traegt[1] << " / " << traegt[2] << " von " << n << " (YIN " << traegtYin[0] << " / " << traegtYin[1]
                       << " / " << traegtYin[2] << "), nicht endlich " << nichtEndlich << ", LK-Spanne " << lkHi[0] - lkLo[0] << " / " << lkHi[1] - lkLo[1] << " / "
                       << lkHi[2] - lkLo[2] << " LU");
        CHECK(nichtEndlich == 0);
    }
    MESSAGE("geschrieben: " << std::string(ziel));
}

// ---------------------------------------------------------------------------------------------------------------------
// 34m-8: laufende Anregung (wie ZV3 a) und Spielweisen der Note (BW1 a, BW2 a, BW3 a)
// ---------------------------------------------------------------------------------------------------------------------

namespace
{

/// Ein Auftrag mit einer Note an der Taste, gehalten `haltenS`, `frames` Werte, dazu Spuren.
ToneJob auftragMit(const BrassPerformance& s, int note, double haltenS, std::int64_t frames, std::vector<Lane> spuren = {})
{
    ToneJob a = singleNote(note, targetToneHz(s, note), 0, static_cast<Frames>(haltenS * kRate), frames, kRate);
    a.lanes = std::move(spuren);
    return a;
}

std::vector<double> summeVon(const BrassPerformance& s, const BrassStroke& a, std::int64_t frames)
{
    BrassInner innen;
    std::vector<float> ton;
    computeBrassTone(s, a, ton, frames, &innen);
    return innen.sum;
}

int mittlereTaste(const BrassPerformance& s)
{
    for (const Key& t : s.keys)
        if (t.note >= 58) return t.note;
    return s.keys.empty() ? s.noteMin : s.keys.back().note;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-8 Kern lipReed: eine Spur, die nicht laeuft, gibt Bit fuer Bit den festen Wert")
{
    for (const char* name : {"trombone", "trumpet", "alphorn"})
    {
        CAPTURE(name);
        const BrassPerformance s = performanceFrom(werteAusBeleg(vorlage(name)));
        const int mitte = mittlereTaste(s);
        // zwei Punkte gleichen Werts: der Kern liest sie je Frame (Weg der laufenden Spur) und muss den festen Wert treffen
        const std::vector<Lane> laufend = {{std::string(lane::kExpression), {{0, 0.7}, {kAbdruckFrames, 0.7}}},
                                           {std::string(lane::kPitch), {{0, -20.0}, {kAbdruckFrames, -20.0}}},
                                           {std::string(lane::kVibrato), {{0, 15.0}, {kAbdruckFrames, 15.0}}}};
        const std::vector<Lane> fest = {{std::string(lane::kExpression), {{0, 0.7}}},
                                        {std::string(lane::kPitch), {{0, -20.0}}},
                                        {std::string(lane::kVibrato), {{0, 15.0}}}};
        const BrassStroke aL = strokeFrom(auftragMit(s, mitte, 0.4, kAbdruckFrames, laufend), s);
        const BrassStroke aF = strokeFrom(auftragMit(s, mitte, 0.4, kAbdruckFrames, fest), s);
        CHECK_FALSE(aL.expressionContour.points.empty());
        CHECK(aF.expressionContour.points.empty());
        std::vector<float> l, f;
        computeBrassTone(s, aL, l, kAbdruckFrames);
        computeBrassTone(s, aF, f, kAbdruckFrames);
        CHECK(fingerprint(l) == fingerprint(f));
    }
}

TEST_CASE("InstrumentModels 34m-8 Kern lipReed: ein Crescendo am gehaltenen Ton aendert Pegel und Teiltoene, Pitch zieht den Zug")
{
    // Crescendo an Trompete und Posaune: mf gehalten bis 1,5 s (das Einschwingen im mf dauert bis rund 1,2 s — LR16 offen),
    // dann Expression 0,5 → 1 bis 2,5 s, gehalten bis 3,0 s; gemessen mf in 1,1–1,45 s, ff in 2,6–2,95 s
    for (const char* name : {"trumpet", "trombone"})
    {
        CAPTURE(name);
        const BrassPerformance s = performanceFrom(werteAusBeleg(vorlage(name)));
        const int note = mittlereTaste(s);
        const auto frames = static_cast<std::int64_t>(3.0 * kRate);
        const ToneJob auf = auftragMit(s, note, 3.0, frames,
                                          {{std::string(lane::kExpression), {{0, 0.5}, {static_cast<Frames>(1.5 * kRate), 0.5},
                                                                             {static_cast<Frames>(2.5 * kRate), 1.0}}}});
        const std::vector<double> p = summeVon(s, strokeFrom(auf, s), frames);
        const double hz = targetToneHz(s, note);
        const lumi::measure::BrassSoundPressure mf = lumi::measure::brassSoundPressure(p, hz, 1.1, 1.45);
        const lumi::measure::BrassSoundPressure ff = lumi::measure::brassSoundPressure(p, hz, 2.6, 2.95);
        // dieselben Fenster mit festem mf bzw. ff (Lippe und Druck folgen der Expression)
        const auto fest = [&](double e, double von, double bis) {
            const ToneJob f = auftragMit(s, note, 3.0, frames, {{std::string(lane::kExpression), {{0, e}}}});
            return lumi::measure::brassSoundPressure(summeVon(s, strokeFrom(f, s), frames), hz, von, bis);
        };
        const lumi::measure::BrassSoundPressure mfFest = fest(0.5, 1.1, 1.45), ffFest = fest(1.0, 2.6, 2.95);
        MESSAGE(std::string(name) << " Taste " << note << ": mf " << mf.lk << " dB(K) (fest " << mfFest.lk << "), Schwerpunkt "
                                  << mf.centroidHz << " Hz; ff " << ff.lk << " dB(K) (fest " << ffFest.lk << "), "
                                  << ff.centroidHz << " Hz (fest " << ffFest.centroidHz << ")");
        CHECK(ff.lk > mf.lk + 3.0);
        CHECK(ff.centroidHz > mf.centroidHz * 1.1);
        CHECK(std::abs(mf.lk - mfFest.lk) < 0.5);
        CHECK(std::abs(ff.lk - ffFest.lk) < 1.0);
    }
    // Pitch an der Posaune: −100 Cent ab 0,5 s in 0,5 s — der Zug folgt, der Ton liegt am Ende einen Halbton tiefer
    {
        const BrassPerformance s = performanceFrom(werteAusBeleg(vorlage("trombone")));
        const int note = mittlereTaste(s);
        const auto frames = static_cast<std::int64_t>(2.5 * kRate);
        const ToneJob auf = auftragMit(s, note, 2.5, frames,
                                          {{std::string(lane::kPitch), {{0, 0.0}, {static_cast<Frames>(0.5 * kRate), 0.0},
                                                                        {static_cast<Frames>(1.0 * kRate), -100.0}}}});
        std::vector<double> p = summeVon(s, strokeFrom(auf, s), frames);
        p.resize(static_cast<std::size_t>(2.45 * kRate));
        const double c = cent(lumi::measure::fundamentalAtEnd(p), targetToneHz(s, note));
        MESSAGE("Posaune Taste " << note << " mit Pitch -100 Cent: " << c << " Cent");
        CHECK(std::abs(c + 100.0) < 25.0);
    }
}

TEST_CASE("InstrumentModels 34m-10e Kern lipReed: die Linien Atem und Lippe — Auskunft, ohne Punkte Bit fuer Bit, Atem mal Expression (AT3-1 a, AT3-2 a)")
{
    const CoreType& typ = coreType();
    for (const std::string_view n : {kLaneBreath, kLaneLip})
        CHECK(std::find(typ.info.lanes.begin(), typ.info.lanes.end(), std::string(n)) != typ.info.lanes.end());
    CHECK(typ.info.lines == std::vector<CoreLine>{CoreLine{std::string(kLaneBreath), 0.0, kBreathMax, 1.0, ""},  // SB1 a
                                                       CoreLine{std::string(kLaneLip), -kLipCentMax, kLipCentMax, 0.0, "cent"}});
    for (const char* name : {"trombone", "trumpet", "alphorn"})
    {
        CAPTURE(name);
        const BrassPerformance s = performanceFrom(werteAusBeleg(vorlage(name)));
        const int mitte = mittlereTaste(s);
        const auto ton = [&](std::vector<Lane> spuren) {
            std::vector<float> t;
            computeBrassTone(s, strokeFrom(auftragMit(s, mitte, 0.4, kAbdruckFrames, std::move(spuren)), s), t, kAbdruckFrames);
            return fingerprint(t);
        };
        const Lane ex07{std::string(lane::kExpression), {{0, 0.7}}};
        // ohne Punkte: nichts anders als ohne die Linien
        CHECK(ton({ex07, Lane{std::string(kLaneBreath), {}}, Lane{std::string(kLaneLip), {}}}) == ton({ex07}));
        // AT3-2 a: Atem 0,5 ohne Expression ist Expression 0,5; Expression 0,8 mal Atem 0,5 ist Expression 0,4 — Bit fuer Bit
        CHECK(ton({Lane{std::string(kLaneBreath), {{0, 0.5}}}}) == ton({Lane{std::string(lane::kExpression), {{0, 0.5}}}}));
        CHECK(ton({Lane{std::string(lane::kExpression), {{0, 0.8}}}, Lane{std::string(kLaneBreath), {{0, 0.5}}}}) ==
              ton({Lane{std::string(lane::kExpression), {{0, 0.4}}}}));
        // die Lippe fest und als Linie gleichen Werts: derselbe Ton
        CHECK(ton({ex07, Lane{std::string(kLaneLip), {{0, 30.0}}}}) ==
              ton({ex07, Lane{std::string(kLaneLip), {{0, 30.0}, {kAbdruckFrames, 30.0}}}}));
        CHECK(ton({ex07, Lane{std::string(kLaneLip), {{0, 30.0}}}}) != ton({ex07}));
    }
}

TEST_CASE("InstrumentModels 34m-10e Kern lipReed: ein laufender Atem klingt wie die laufende Expression, die Lippe zieht den Ton, nicht den Zug")
{
    // Crescendo 0,5 → 1 wie im Fall 34m-8, einmal ueber die Expression, einmal ueber den Atem (das Produkt je Millisekunde)
    const BrassPerformance s = performanceFrom(werteAusBeleg(vorlage("trumpet")));
    const int note = mittlereTaste(s);
    const auto frames = static_cast<std::int64_t>(3.0 * kRate);
    const std::vector<LanePoint> rampe = {{0, 0.5}, {static_cast<Frames>(1.5 * kRate), 0.5}, {static_cast<Frames>(2.5 * kRate), 1.0}};
    const double hz = targetToneHz(s, note);
    const auto schall = [&](const std::string& spurName, double von, double bis) {
        const ToneJob auf = auftragMit(s, note, 3.0, frames, {{spurName, rampe}});
        return lumi::measure::brassSoundPressure(summeVon(s, strokeFrom(auf, s), frames), hz, von, bis);
    };
    const lumi::measure::BrassSoundPressure mfE = schall(std::string(lane::kExpression), 1.1, 1.45);
    const lumi::measure::BrassSoundPressure ffE = schall(std::string(lane::kExpression), 2.6, 2.95);
    const lumi::measure::BrassSoundPressure mfA = schall(std::string(kLaneBreath), 1.1, 1.45);
    const lumi::measure::BrassSoundPressure ffA = schall(std::string(kLaneBreath), 2.6, 2.95);
    MESSAGE("Trompete Taste " << note << ": mf " << mfE.lk << " / " << mfA.lk << " dB(K), ff " << ffE.lk << " / " << ffA.lk
                              << " dB(K) (Expression / Atem)");
    CHECK(std::abs(mfA.lk - mfE.lk) < 0.05);
    CHECK(std::abs(ffA.lk - ffE.lk) < 0.05);
    CHECK(std::abs(ffA.centroidHz - ffE.centroidHz) < 0.01 * ffE.centroidHz);

    // die Lippe an der Posaune: −200 Cent senken den Ton (die Lippe zieht das Rohr mit), aber weit weniger als Pitch −200, der
    // auch den Zug bewegt (nach unten: der Zug wird laenger, nach oben stuende er schon an seinem Ende)
    const BrassPerformance p = performanceFrom(werteAusBeleg(vorlage("trombone")));
    const int taste = mittlereTaste(p);
    const auto lang = static_cast<std::int64_t>(2.0 * kRate);
    const auto grundton = [&](std::vector<Lane> spuren) {
        std::vector<double> x = summeVon(p, strokeFrom(auftragMit(p, taste, 2.0, lang, std::move(spuren)), p), lang);
        x.resize(static_cast<std::size_t>(1.95 * kRate));
        return cent(lumi::measure::fundamentalAtEnd(x), targetToneHz(p, taste));
    };
    const double ohne = grundton({});
    const double lippe = grundton({{std::string(kLaneLip), {{0, -200.0}}}});
    const double zug = grundton({{std::string(lane::kPitch), {{0, -200.0}}}});
    MESSAGE("Posaune Taste " << taste << ": ohne " << ohne << " Cent, Lippe -200 " << lippe << " Cent, Pitch -200 " << zug << " Cent");
    CHECK(lippe < ohne - 1.0);
    CHECK(lippe > zug + 50.0);
}

TEST_CASE("InstrumentModels 34m-10f-7 SB1 Messfall: Varianten des Schubs an pp, mf und f (nur Zahlen)")
{
    // a: Produkt (wie gebaut), b: Staerke zwischen heute und ff (e + (Atem − 1)(1 − e)), c: Stufe + 40 lg Atem (wie Expression
    // 0,5 = −12 dB), gekappt an 0 dB
    for (const char* name : {"trombone", "trumpet", "alphorn"})
    {
        const BrassPerformance s = performanceFrom(werteAusBeleg(vorlage(name)));
        const int note = mittlereTaste(s);
        const FlowLaw g = coreType().flowLawFrom(werteAusBeleg(vorlage(name)));
        for (const double stufe : {-22.0, -12.0, -6.0})
            for (const double atem : {1.0, 1.5, 2.0})
            {
                const dynamics::AtLevel an = levelAt(s, note, stufe);
                const double ea = std::min(1.0, an.strength * atem);
                const double eb = an.strength + (atem - 1.0) * (1.0 - an.strength);
                const double stufeC = std::min(0.0, stufe + 40.0 * std::log10(atem));
                const double ec = levelAt(s, note, stufeC).strength;
                MESSAGE(std::string(name) << " Taste " << note << " Stufe " << stufe << " dB (Staerke " << an.strength << ", Rest " << an.level
                             << ") Atem " << atem << ": a " << ea << ", b " << eb << ", c " << ec << " (Stufe " << stufeC << " dB, Rest "
                             << levelAt(s, note, stufeC).level << "); Fluss a " << g(note, stufe, atem, 1.0) << " c "
                             << g(note, stufeC, 1.0, 1.0) << " l/s");
            }
    }
}

TEST_CASE("InstrumentModels 34m-10f-7 SB1-1 a: der Atem ueber 1 als Schub auf der Stufe in dB, hoechstens ff")
{
    CHECK(kBreathMax == 2.0);
    const auto schubStufe = [](double stufe, double f) { return std::min(0.0, stufe + 40.0 * std::log10(f)); };
    int mitRest = 0;
    for (const char* name : {"trombone", "trumpet", "alphorn"})
    {
        CAPTURE(name);
        const BrassPerformance s = performanceFrom(werteAusBeleg(vorlage(name)));
        const int note = mittlereTaste(s);
        // stufeMitFaktor: die Stufe + 40 lg Faktor — ueber 1 ein Schub (SB1-1 a), seit S296 auch darunter (XB1 a)
        for (const double stufe : {-22.0, -12.0, -6.0, 0.0})
        {
            const dynamics::AtLevel an = levelAt(s, note, stufe);
            for (const double f : {0.8, 0.5, 0.1})
            {
                const dynamics::AtLevel soll = levelAt(s, note, schubStufe(stufe, f));
                CHECK(levelWithFactor(s, note, stufe, f).strength == soll.strength);
                CHECK(levelWithFactor(s, note, stufe, f).level == soll.level);
                // der Pegel sinkt um e² (SK9 a): an Staerke und Rest zusammen
                CHECK(levelDbAt(s, note, stufe, f) == doctest::Approx(stufe + 40.0 * std::log10(f)).epsilon(0.02));
            }
            CHECK(levelWithFactor(s, note, stufe, 1.0).strength == an.strength);
            for (const double f : {1.5, 2.0})
            {
                const dynamics::AtLevel soll = levelAt(s, note, schubStufe(stufe, f));
                CHECK(levelWithFactor(s, note, stufe, f).strength == soll.strength);
                CHECK(levelWithFactor(s, note, stufe, f).level == soll.level);
                CHECK(levelWithFactor(s, note, stufe, f).strength >= an.strength);
                CHECK(levelDbAt(s, note, stufe, f) == doctest::Approx(levelDbAt(s, note, schubStufe(stufe, f), 1.0)).epsilon(1e-12));
            }
            CHECK(levelWithFactor(s, note, stufe, 9.0).strength == levelWithFactor(s, note, stufe, 2.0).strength);
            if (levelAt(s, note, -22.0).level < 1.0) ++mitRest;
        }
        CHECK(levelWithFactor(s, note, -12.0, 2.0).strength == 1.0);  // −12 + 12,04 dB: an ff gekappt
        CHECK(levelWithFactor(s, note, -12.0, 2.0).level == 1.0);
        // der Anschlag: ein fester Atem ueber 1
        const auto anschlag = [&](double stufeDb, std::vector<Lane> spuren) {
            ToneJob a = auftragMit(s, note, 0.4, kAbdruckFrames, std::move(spuren));
            a.velocityLevel = stufeDb;
            return strokeFrom(a, s);
        };
        const BrassStroke ohne = anschlag(-12.0, {});
        const BrassStroke schub = anschlag(-12.0, {{std::string(kLaneBreath), {{0, 1.5}}}});
        CHECK(schub.expression == levelAt(s, note, schubStufe(-12.0, 1.5)).strength);
        CHECK(schub.level == levelAt(s, note, schubStufe(-12.0, 1.5)).level);
        CHECK(schub.expression > ohne.expression);  // auch an Trompete und Alphorn, wo −12 dB die Staerke 0 hat (S283)
        CHECK(schub.levelContour.points.empty());
        MESSAGE(std::string(name) << " Taste " << note << " −12 dB: Staerke " << ohne.expression << ", Rest " << ohne.level
                                  << " → mit Atem 1,5 " << schub.expression << ", Rest " << schub.level);
        // Expression und Atem zusammen: der Faktor ist ihr Produkt (0,5 × 2 = 1: wie ohne beide)
        const BrassStroke halb = anschlag(-12.0, {{std::string(lane::kExpression), {{0, 0.5}}}, {std::string(kLaneBreath), {{0, 2.0}}}});
        CHECK(halb.expression == doctest::Approx(ohne.expression).epsilon(1e-12));
        CHECK(halb.level == ohne.level);
        // ein fester Atem unter 1 auf der Stufe (XB1 a), kein Verlauf
        const BrassStroke unter = anschlag(-6.0, {{std::string(kLaneBreath), {{0, 0.8}}}});
        CHECK(unter.expression == doctest::Approx(levelAt(s, note, schubStufe(-6.0, 0.8)).strength).epsilon(1e-12));
        CHECK(unter.level == doctest::Approx(levelAt(s, note, schubStufe(-6.0, 0.8)).level).epsilon(1e-12));
        CHECK(unter.levelContour.points.empty());
        // ein laufender Schub 1 → 2 aus der Stufe −22 dB: Staerke und Rest folgen, am Ende ff
        const BrassStroke rampe =
            anschlag(-22.0, {{std::string(kLaneBreath), {{0, 1.0}, {kAbdruckFrames / 2, 2.0}, {kAbdruckFrames, 2.0}}}});
        REQUIRE_FALSE(rampe.expressionContour.points.empty());
        CHECK(rampe.expression == levelAt(s, note, -22.0).strength);
        CHECK(rampe.level == levelAt(s, note, -22.0).level);
        CHECK(rampe.expressionContour.points.back().value == levelAt(s, note, schubStufe(-22.0, 2.0)).strength);
        for (const LanePoint& p : rampe.expressionContour.points) CHECK(p.value <= 1.0);
        if (levelAt(s, note, -22.0).level < 1.0)
        {
            REQUIRE_FALSE(rampe.levelContour.points.empty());
            CHECK(rampe.levelContour.points.back().value == levelAt(s, note, schubStufe(-22.0, 2.0)).level);
        }
        // der Ton: ff mit Atem 2 Bit fuer Bit wie ff; der Schub klingt
        const auto ton = [&](double stufeDb, std::vector<Lane> spuren) {
            std::vector<float> t;
            computeBrassTone(s, anschlag(stufeDb, std::move(spuren)), t, kAbdruckFrames);
            return fingerprint(t);
        };
        CHECK(ton(0.0, {{std::string(kLaneBreath), {{0, 2.0}}}}) == ton(0.0, {}));
        CHECK(ton(-12.0, {{std::string(kLaneBreath), {{0, 1.5}}}}) != ton(-12.0, {}));
        // das Flussgesetz: der Schub auf der Stufe, an ff gekappt
        const FlowLaw g = coreType().flowLawFrom(werteAusBeleg(vorlage(name)));
        REQUIRE(g);
        CHECK(g(note, -12.0, 1.5, 1.0) == doctest::Approx(g(note, schubStufe(-12.0, 1.5), 1.0, 1.0)).epsilon(1e-12));
        CHECK(g(note, -12.0, 1.5, 1.0) > g(note, -12.0, 1.0, 1.0));
        CHECK(g(note, 0.0, 2.0, 1.0) == doctest::Approx(g(note, 0.0, 1.0, 1.0)).epsilon(1e-12));
        CHECK(g(note, -12.0, 9.0, 1.0) == doctest::Approx(g(note, -12.0, 2.0, 1.0)).epsilon(1e-12));
    }
    MESSAGE("Stufen mit Rest unter der Dynamik bei −22 dB (je Instrument und Stufe gezaehlt): " << mitRest);
}

TEST_CASE("InstrumentModels 34m-8 Kern lipReed: Daempfer, Wah, Fall, Doit und Growl ueber den Auftrag wie direkt (BW1 a bis BW3 a)")
{
    const CoreType& typ = coreType();
    CHECK(typ.info.continuousExcitation);
    for (const std::string_view n : {kLaneMute, kLaneWah})
    {
        CHECK(std::find(typ.info.lanes.begin(), typ.info.lanes.end(), std::string(n)) != typ.info.lanes.end());
        const ParameterSpec* a = findSpec(typ.table, n);
        REQUIRE(a != nullptr);
        CHECK(a->art == (n == kLaneMute ? ValueKind::Integer : ValueKind::Number));
    }
    const BrassPerformance s = performanceFrom(werteAusBeleg(vorlage("trombone")));
    REQUIRE(s.dampers.size() >= 3);
    const int note = mittlereTaste(s);
    const auto direkt = [&](const BrassStroke& a) {
        std::vector<float> t;
        computeBrassTone(s, a, t, kAbdruckFrames);
        return fingerprint(t);
    };
    const auto ueberAuftrag = [&](const ToneJob& auf) { return direkt(strokeFrom(auf, s)); };
    const ToneJob basis = auftragMit(s, note, 0.4, kAbdruckFrames);
    const BrassStroke a0 = strokeFrom(basis, s);
    CHECK(a0.dampers == -1);
    CHECK(a0.wah.empty());
    CHECK(a0.end == EndKind::Normal);
    // BW3 a: die Spur mute (2 = Cup) am Beginn der Kette
    {
        BrassStroke d = a0;
        d.dampers = 1;
        CHECK(ueberAuftrag(auftragMit(s, note, 0.4, kAbdruckFrames, {{std::string(kLaneMute), {{0, 2.0}}}})) == direkt(d));
        // ausserhalb der Liste: offen
        CHECK(strokeFrom(auftragMit(s, note, 0.4, kAbdruckFrames, {{std::string(kLaneMute), {{0, 7.0}}}}), s).dampers == -1);
    }
    // die Hand am Harmon ueber die Zeit
    {
        BrassStroke w = a0;
        w.dampers = 2;
        w.wah = {{0.0, 1.0}, {0.2, 0.0}, {0.4, 1.0}};
        const ToneJob auf = auftragMit(s, note, 0.4, kAbdruckFrames,
                                          {{std::string(kLaneMute), {{0, 3.0}}},
                                           {std::string(kLaneWah), {{0, 1.0}, {9600, 0.0}, {19200, 1.0}}}});
        CHECK(ueberAuftrag(auf) == direkt(w));
        CHECK(ueberAuftrag(auf) != ueberAuftrag(auftragMit(s, note, 0.4, kAbdruckFrames, {{std::string(kLaneMute), {{0, 3.0}}}})));
    }
    // BW1 a: Fall und Doit an der Note, die die Kette beendet
    for (const EndGesture g : {EndGesture::Fall, EndGesture::Doit})
    {
        ToneJob auf = basis;
        auf.notes.back().endGesture = g;
        CHECK(checkJob(auf).empty());
        BrassStroke e = a0;
        e.end = g == EndGesture::Fall ? EndKind::Fall : EndKind::Doit;
        CHECK(ueberAuftrag(auf) == direkt(e));
        CHECK(ueberAuftrag(auf) != direkt(a0));
    }
    // BW2 a: Growl je Note
    {
        ToneJob auf = basis;
        auf.notes.front().growl = true;
        BrassStroke g = a0;
        g.chain.front().growl = true;
        CHECK(ueberAuftrag(auf) == direkt(g));
        CHECK(ueberAuftrag(auf) != direkt(a0));
    }
}

TEST_CASE("InstrumentModels 34m-8 Messfall: Ausklang am Kern je Taste und Staerke (LUMIVIZ_34M8_NACHKLANG=<datei.md>)")
{
    const char* ziel = std::getenv("LUMIVIZ_34M8_NACHKLANG");
    if (!ziel || !*ziel)
    {
        MESSAGE("LUMIVIZ_34M8_NACHKLANG=<datei.md> misst den Ausklang nach dem Absetzen am Kern (jede dritte Taste, pp / mf / ff)");
        return;
    }
    std::ofstream md(ziel);
    md << "# 34m-8 Ausklang am Kern lipReed (S271)\n\n"
          "Gehalten 1,5 s, danach bis 6 s gerechnet; Bezug ist die Spitze des Drucks in 1 m in den letzten 0,2 s des Haltens; der "
          "Ausklang endet, wo der Betrag dauerhaft 60 dB darunter bleibt (Zeit ab dem Ende des Haltens, das Absetzen "
          "`pressureRelease` eingeschlossen), daneben die gestimmte Kurve `releaseTime` (BW4 a).\n\n"
          "| Instrument | Taste | pp s | mf s | ff s | releaseTime s |\n|---|---|---|---|---|---|\n";
    for (const Preset& v : presets())
    {
        const BrassPerformance s = performanceFrom(werteAusBeleg(v));
        std::vector<int> tasten;
        for (std::size_t i = 0; i < s.keys.size(); i += 3) tasten.push_back(s.keys[i].note);
        if (tasten.back() != s.keys.back().note) tasten.push_back(s.keys.back().note);
        std::vector<std::array<double, 3>> zeit(tasten.size());
        parallelJe(tasten.size() * 3, [&](std::size_t k) {
            const int note = tasten[k / 3];
            const double e = 0.5 * static_cast<double>(k % 3);
            BrassStroke a;
            a.chain = {{0.0, note, targetToneHz(s, note)}};
            a.expression = e;
            a.holdS = 1.5;
            const auto frames = static_cast<std::int64_t>(6.0 * kRate);
            const std::vector<double> p = summeVon(s, a, frames);
            const auto ende = static_cast<std::size_t>(1.5 * kRate);
            double bezug = 0.0;
            for (std::size_t i = ende - static_cast<std::size_t>(0.2 * kRate); i < ende; ++i) bezug = std::max(bezug, std::abs(p[i]));
            std::size_t letzte = ende;
            for (std::size_t i = ende; i < p.size(); ++i)
                if (std::abs(p[i]) > 1e-3 * bezug) letzte = i;
            zeit[k / 3][k % 3] = bezug > 0.0 ? static_cast<double>(letzte - ende) / kRate : -1.0;
        });
        double hoechst = 0.0;
        for (std::size_t i = 0; i < tasten.size(); ++i)
        {
            const double gestimmt =
                s.tailPerNote.points.empty() ? -1.0 : valueAtNote(s.tailPerNote, tasten[i], Scale::Logarithmic);
            md << "| " << v.name << " | " << tasten[i] << " | " << zeit[i][0] << " | " << zeit[i][1] << " | " << zeit[i][2] << " | " << gestimmt
               << " |\n";
            for (const double z : zeit[i]) hoechst = std::max(hoechst, z);
        }
        MESSAGE(v.name << ": Ausklang am Kern hoechstens " << hoechst << " s");
    }
    MESSAGE("geschrieben: " << std::string(ziel));
}

TEST_CASE("InstrumentModels 34m-8 Kern lipReed: der Nachklang reicht, bis der Ton ausgeklungen ist")
{
    for (const Preset& v : presets())
    {
        CAPTURE(v.name);
        const Values w = werteAusBeleg(v);
        std::vector<std::string> fehler;
        const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, w, &fehler);
        REQUIRE(k != nullptr);
        const BrassPerformance s = performanceFrom(w);
        const int mitte = mittlereTaste(s);
        const auto halten = static_cast<Frames>(0.5 * kRate);
        ToneJob auf = singleNote(mitte, targetToneHz(s, mitte), 0, halten, halten, kRate);
        const Frames nach = k->tail(auf, 20 * static_cast<Frames>(kRate));
        MESSAGE(v.name << ": Nachklang " << static_cast<double>(nach) / kRate << " s (Absetzen " << s.detachS << " s)");
        CHECK(nach > static_cast<Frames>(s.detachS * kRate));
        CHECK(nach < 8 * static_cast<Frames>(kRate));
        // am Ausgang vor der Ausblende (`BlechInnen::summe`): die Ausblende am Ende verdeckte, was abgeschnitten wird
        auf.frames = halten + nach;
        const std::vector<double> p = summeVon(s, strokeFrom(auf, s), auf.frames);
        double spitze = 0.0, rest = 0.0;
        for (std::size_t i = 0; i < p.size(); ++i)
        {
            spitze = std::max(spitze, std::abs(p[i]));
            if (i + static_cast<std::size_t>(0.02 * kRate) >= p.size()) rest = std::max(rest, std::abs(p[i]));
        }
        MESSAGE(v.name << ": Rest in den letzten 20 ms " << 20.0 * std::log10(std::max(1e-300, rest) / spitze) << " dB unter der Spitze");
        CHECK(rest < 1e-2 * spitze);
    }
}

namespace
{

/// Ein Lauf fuer den Messfall Stufe → Staerke: Pegel (K-bewertet in 1 m) am Dauerton (die letzten 0,6 s wie der Stimmer)
/// und ueber die erste Sekunde (mit dem Einschwingen), dazu der Schwerpunkt am Dauerton und ob der Ton steht.
struct StufenLauf
{
    double dauer = -200.0, ersteS = -200.0, schwer = 0.0;
    bool steht = false;
};

StufenLauf stufenLauf(const BrassPerformance& s, int note, double e)
{
    const double ziel = targetToneHz(s, note);
    const double dauer = s.resonator == Resonator::Modal ? 12.0 : (ziel < 300.0 ? 6.0 : 4.0);
    BrassStroke a;
    a.chain = {{0.0, note, ziel}};
    a.expression = e;
    a.holdS = dauer + 1.0;
    a.rate = kRate;
    BrassInner innen;
    innen.rememberCup = true;
    std::vector<float> t;
    computeBrassTone(s, a, t, static_cast<std::int64_t>(dauer * kRate), &innen);
    const lumi::measure::BrassRun l = lumi::measure::measureRun(innen, dauer, blowingPressure(s, note, e));
    StufenLauf r;
    r.steht = l.isSteady && l.hz > 0.0;
    r.dauer = l.sound.lk;
    r.schwer = l.sound.centroidHz;
    r.ersteS = lumi::measure::brassSoundPressure(innen.sum, l.hz > 0.0 ? l.hz : ziel, 0.0, 1.0).lk;
    return r;
}

/// Die Staerke zu einem Pegel `ziel` (dB gegen Staerke 1) an einer Kurve auf dem Raster `kRaster`: von oben die erste
/// Stelle, an der die Kurve ihn erreicht (wie der Messfall der Zunge S191); 0, wenn er unter der Kurve liegt.
double staerkeAnKurve(const std::vector<double>& rel, double ziel)
{
    const int n = static_cast<int>(rel.size());
    if (ziel >= 0.0) return 1.0;
    for (int j = n - 1; j > 0; --j)
    {
        const double lo = rel[static_cast<std::size_t>(j - 1)], hi = rel[static_cast<std::size_t>(j)];
        if (std::min(lo, hi) <= ziel && ziel <= std::max(lo, hi) && hi != lo)
            return (j - 1 + (ziel - lo) / (hi - lo)) / static_cast<double>(n - 1);
    }
    return 0.0;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-8 Messfall: Anschlagstufe → Staerke am Blech (LUMIVIZ_34M8_STUFE=<datei.md>)")
{
    const char* ziel = std::getenv("LUMIVIZ_34M8_STUFE");
    if (!ziel || !*ziel)
    {
        MESSAGE("LUMIVIZ_34M8_STUFE=<datei.md> misst je Taste den Pegel ueber der Expression und die Abbildungen Stufe → Staerke");
        return;
    }
    constexpr int kRaster = 21;  // Expression 0, 0,05 … 1
    const std::vector<double> stufen = {-2.0, -4.0, -6.0, -8.0, -10.0, -14.0, -20.0};
    std::ofstream md(ziel);
    md << "# 34m-8 Anschlagstufe → Staerke am Blech (S272)\n\n"
          "Je spielbare Taste der Pegel K-bewertet in 1 m (`BlechMessung`) ueber der Expression 0 … 1 im Raster 0,05, mit den "
          "gestimmten Werten aus `werte/blech_ic.txt`; am Dauerton (letzte 0,6 s, Laenge wie der Waechter) und ueber die erste "
          "Sekunde (mit dem Einschwingen). Relativ zu Expression 1. Ziel: eine Note bei −x dB klingt x dB leiser, hoechstens "
          "bis zur Dynamik der Taste (darunter traegt den Rest der Pegel).\n\n"
          "Optionen: **a** je Taste an ihrer Kurve (gestimmt wie ZV10 a; hier aus dem Raster abgelesen), **b** an der mittleren "
          "Kurve des Instruments, **c** die Gerade e = 1 + Stufe/Dynamik der Taste, **d** nur Pegel (Expression 1, Klang wie ff). "
          "Fehler am Ton nachgemessen.\n";
    for (const Preset& v : presets())
    {
        const BrassPerformance s = performanceFrom(werteAusBeleg(v));
        std::vector<int> noten;
        for (const Key& t : s.keys)
            if (playable(s, t.note)) noten.push_back(t.note);
        const std::size_t nT = noten.size();
        std::vector<StufenLauf> kurve(nT * kRaster);
        parallelJe(kurve.size(), [&](std::size_t k) {
            kurve[k] = stufenLauf(s, noten[k / kRaster], static_cast<double>(k % kRaster) / (kRaster - 1));
        });
        std::vector<std::vector<double>> rel(nT, std::vector<double>(kRaster)), relE(nT, std::vector<double>(kRaster));
        std::vector<double> mittel(kRaster, 0.0);
        int nichtSteht = 0, nichtMonoton = 0;
        std::vector<double> dyn(nT), dynE(nT);
        for (std::size_t i = 0; i < nT; ++i)
        {
            const StufenLauf& voll = kurve[i * kRaster + kRaster - 1];
            bool monoton = true;
            for (int j = 0; j < kRaster; ++j)
            {
                const StufenLauf& l = kurve[i * kRaster + static_cast<std::size_t>(j)];
                if (!l.steht) ++nichtSteht;
                rel[i][static_cast<std::size_t>(j)] = l.dauer - voll.dauer;
                relE[i][static_cast<std::size_t>(j)] = l.ersteS - voll.ersteS;
                mittel[static_cast<std::size_t>(j)] += rel[i][static_cast<std::size_t>(j)] / static_cast<double>(nT);
                if (j > 0 && rel[i][static_cast<std::size_t>(j)] < rel[i][static_cast<std::size_t>(j - 1)] - 0.1) monoton = false;
            }
            if (!monoton) ++nichtMonoton;
            dyn[i] = -rel[i].front();
            dynE[i] = -relE[i].front();
        }
        std::vector<double> dSort = dyn, eSort = dynE;
        std::sort(dSort.begin(), dSort.end());
        std::sort(eSort.begin(), eSort.end());
        // die mittlere Kurve: Pegel je Expression, von … bis ueber die Tasten
        md << "\n## " << v.name << " (" << nT << " Tasten)\n\n"
           << "Dynamik ff − pp am Dauerton " << dSort.front() << " … " << dSort[nT / 2] << " … " << dSort.back()
           << " dB (kleinste, Median, groesste); ueber die erste Sekunde " << eSort.front() << " … " << eSort[nT / 2] << " … "
           << eSort.back() << " dB. Nicht stehend: " << nichtSteht << " von " << kurve.size() << " Laeufen; nicht monoton (Abfall > 0,1 dB): "
           << nichtMonoton << " Tasten.\n\n| Expression | Dauerton Mittel | von | bis | erste Sekunde Mittel | Schwerpunkt Mittel / ff |\n|---|---|---|---|---|---|\n";
        for (int j = 0; j < kRaster; j += 2)
        {
            double lo = 1e9, hi = -1e9, mE = 0.0, sw = 0.0;
            for (std::size_t i = 0; i < nT; ++i)
            {
                lo = std::min(lo, rel[i][static_cast<std::size_t>(j)]);
                hi = std::max(hi, rel[i][static_cast<std::size_t>(j)]);
                mE += relE[i][static_cast<std::size_t>(j)] / static_cast<double>(nT);
                const double ff = kurve[i * kRaster + kRaster - 1].schwer;
                sw += (ff > 0.0 ? kurve[i * kRaster + static_cast<std::size_t>(j)].schwer / ff : 0.0) / static_cast<double>(nT);
            }
            char z[200];
            std::snprintf(z, sizeof z, "| %.2f | %+.1f | %+.1f | %+.1f | %+.1f | %.2f |\n", j / (kRaster - 1.0), mittel[static_cast<std::size_t>(j)], lo, hi, mE, sw);
            md << z;
        }
        // die drei Abbildungen, am Ton nachgemessen
        const std::size_t nS = stufen.size();
        std::vector<double> e[3];
        for (auto& x : e) x.resize(nT * nS);
        std::vector<double> soll(nT * nS);
        int unterPp = 0;
        for (std::size_t i = 0; i < nT; ++i)
            for (std::size_t j = 0; j < nS; ++j)
            {
                const double st = stufen[j];
                const std::size_t k = i * nS + j;
                soll[k] = std::max(st, rel[i].front());
                if (st < rel[i].front()) ++unterPp;
                e[0][k] = staerkeAnKurve(rel[i], st);
                e[1][k] = staerkeAnKurve(mittel, st);
                e[2][k] = std::max(0.0, 1.0 + st / dyn[i]);
            }
        std::vector<StufenLauf> ist(3 * soll.size());
        parallelJe(ist.size(), [&](std::size_t k) {
            const std::size_t o = k / soll.size(), m = k % soll.size();
            ist[k] = stufenLauf(s, noten[m / nS], e[o][m]);
        });
        md << "\n| Stufe | Ziel Mittel | a groesster Fehler | b | c | a mittel | b | c | erste Sekunde a | b | c | Schwerpunkt d / a |\n"
              "|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        double gesamt[3] = {0, 0, 0};
        for (std::size_t j = 0; j < nS; ++j)
        {
            double gross[3] = {0, 0, 0}, mitt[3] = {0, 0, 0}, grossE[3] = {0, 0, 0}, zielM = 0.0, swDa = 0.0;
            for (std::size_t i = 0; i < nT; ++i)
            {
                const std::size_t m = i * nS + j;
                const StufenLauf& voll = kurve[i * kRaster + kRaster - 1];
                zielM += soll[m] / static_cast<double>(nT);
                const double sollE = std::max(stufen[j], relE[i].front());
                for (int o = 0; o < 3; ++o)
                {
                    const StufenLauf& l = ist[static_cast<std::size_t>(o) * soll.size() + m];
                    const double f = std::abs(l.dauer - voll.dauer - soll[m]);
                    gross[o] = std::max(gross[o], f);
                    mitt[o] += f / static_cast<double>(nT);
                    grossE[o] = std::max(grossE[o], std::abs(l.ersteS - voll.ersteS - sollE));
                    gesamt[o] = std::max(gesamt[o], f);
                }
                const double sa = ist[m].schwer;  // a: der natuerliche Ton bei diesem Pegel
                swDa += (sa > 0.0 ? voll.schwer / sa : 0.0) / static_cast<double>(nT);
            }
            char z[300];
            std::snprintf(z, sizeof z, "| %.0f | %+.1f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f |\n", stufen[j], zielM, gross[0],
                          gross[1], gross[2], mitt[0], mitt[1], mitt[2], grossE[0], grossE[1], grossE[2], swDa);
            md << z;
        }
        md << "\nStufen unter der Dynamik der Taste (Rest als Pegel): " << unterPp << " von " << soll.size() << ".\n";
        MESSAGE(v.name << ": Dynamik " << dSort.front() << " … " << dSort.back() << " dB, groesster Fehler a " << gesamt[0] << " / b " << gesamt[1]
                       << " / c " << gesamt[2] << " dB");
    }
    MESSAGE("geschrieben: " << std::string(ziel));
}

TEST_CASE("InstrumentModels 34m-8 Kern lipReed: die Anschlagstufe setzt die Staerke je Taste, darunter der Rest als Pegel (BD1 a bis BD3 a)")
{
    // BD1 a: die Stufe −x dB laesst den Dauerton der Taste x dB leiser klingen (am Ton nachgemessen, BD2 a); BD3 a: unter der
    // Dynamik der Taste Expression 0 und der Rest als Pegel; ueber den Auftrag wie direkt
    for (const Preset& v : presets())
    {
        CAPTURE(v.name);
        const BrassPerformance s = performanceFrom(werteAusBeleg(v));
        REQUIRE(static_cast<int>(s.strengthPerLevel.size()) == dynamics::kLevels);
        const int note = mittlereTaste(s);
        const double dyn = valueAtNote(s.dynamicsDb, note, Scale::Linear);
        MESSAGE(v.name << ": Dynamik der Taste " << note << " " << dyn << " dB");
        REQUIRE(dyn > 2.0);
        const double voll = lumi::measure::sustainedToneLevel(s, note, 1.0);
        // ueber der Dynamik: die halbe Dynamik und eine Stufe dazwischen
        for (const double stufe : {-0.5 * dyn, -1.0})
        {
            CAPTURE(stufe);
            const dynamics::AtLevel a = levelAt(s, note, stufe);
            CHECK(a.level == 1.0);
            CHECK(a.strength > 0.0);
            CHECK(a.strength < 1.0);
            const double ist = lumi::measure::sustainedToneLevel(s, note, a.strength) - voll;
            MESSAGE(v.name << ": Stufe " << stufe << " dB klingt " << ist << " dB");
            CHECK(std::abs(ist - stufe) < 0.3);  // gestimmt auf 0,05 dB an den Stufen, dazwischen linear in der Expression
        }
        // darunter: Staerke 0, der Rest als Pegel
        const dynamics::AtLevel unten = levelAt(s, note, -dyn - 10.0);
        CHECK(unten.strength == 0.0);
        CHECK(20.0 * std::log10(unten.level) == doctest::Approx(-10.0).epsilon(1e-12));
        // ueber den Auftrag: Expression und Pegel wie direkt, die Spur Expression auf der Stufe in dB (XB1 a, S296)
        const auto halten = static_cast<Frames>(0.5 * kRate);
        for (const int stufe : {-4, -30})
        {
            CAPTURE(stufe);
            const dynamics::AtLevel d = levelAt(s, note, stufe);
            ToneJob auf = singleNote(note, targetToneHz(s, note), stufe, halten, halten, kRate);
            const BrassStroke a = strokeFrom(auf, s);
            CHECK(a.expression == d.strength);
            CHECK(a.level == d.level);
            auf.lanes = {Lane{std::string(lane::kExpression), {{0, 0.5}, {halten, 1.0}}}};
            const BrassStroke b = strokeFrom(auf, s);
            const dynamics::AtLevel halb = levelWithFactor(s, note, stufe, 0.5);
            CHECK(b.expression == doctest::Approx(halb.strength).epsilon(1e-12));
            CHECK(b.level == doctest::Approx(halb.level).epsilon(1e-12));
            REQUIRE(b.expressionContour.points.size() > 2);
            CHECK(b.expressionContour.points.back().value == doctest::Approx(d.strength).epsilon(1e-12));
            REQUIRE_FALSE(b.levelContour.points.empty());
            CHECK(b.levelContour.points.back().value == doctest::Approx(d.level).epsilon(1e-12));
        }
        // Stufe 0 Bit fuer Bit wie ohne Stufe
        const ToneJob null = singleNote(note, targetToneHz(s, note), 0, halten, halten, kRate);
        const BrassStroke n0 = strokeFrom(null, s);
        CHECK(n0.expression == 1.0);
        CHECK(n0.level == 1.0);
    }
}

TEST_CASE("InstrumentModels 34m-8 Messfall: Pruefsummen der Toene mit laufender Expression (LUMIVIZ_34M8_PRUEFSUMME=<datei>)")
{
    // S272: belegt, dass das Lesen der Kurven je Note statt je Frame den Ton nicht aendert â€” die Faelle der Rechenzeit auf
    // dem Weg der App (Expression ruhend und laufend) je 2 s, eine Zeile je Fall
    const char* ziel = std::getenv("LUMIVIZ_34M8_PRUEFSUMME");
    if (!ziel || !*ziel)
    {
        MESSAGE("LUMIVIZ_34M8_PRUEFSUMME=<datei> schreibt die Pruefsummen der Toene mit laufender Expression");
        return;
    }
    std::ofstream aus(ziel);
    for (const ZeitFall& f : zeitFaelle())
        if (!f.gesteuert)
        {
            const std::vector<float> t = rechneZeitFall(f, 2.0);
            aus << f.name << "\t" << fingerprint(t) << "\n";
        }
    REQUIRE(aus.good());
}

TEST_CASE("InstrumentModels 34m-8 Messfall: Anteile je Frame der laufenden Expression (LUMIVIZ_34M8_ANTEILE=1)")
{
    const char* an = std::getenv("LUMIVIZ_34M8_ANTEILE");
    if (!an || std::string(an) != "1")
    {
        MESSAGE("LUMIVIZ_34M8_ANTEILE=1 misst spurWert, pow und die Kurven je Frame");
        return;
    }
    constexpr int kN = 96000;
    const Lane sp{std::string(lane::kExpression), {{0, 0.5}, {2 * kRate, 0.5}}};
    const BrassPerformance s = performanceFrom(werteAusBeleg(vorlage("trombone")));
    volatile double senke = 0.0;
    const auto miss = [&](const char* name, auto&& f) {
        double best = 1e300;
        for (int r = 0; r < 5; ++r)
        {
            const auto t0 = std::chrono::steady_clock::now();
            double x = 0.0;
            for (int n = 0; n < kN; ++n) x += f(n);
            const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            senke = senke + x;
            best = std::min(best, sek);
        }
        MESSAGE(name << ": " << 1e9 * best / kN << " ns je Frame, " << 100.0 * best / 2.0 << " % der Echtzeit fuer 2 s");
    };
    miss("spurWert", [&](int n) { return laneValue(sp, n, 0.5); });
    miss("pow", [&](int n) { return std::pow(2.72, 0.5 + 1e-9 * n); });
    miss("blasdruck (Kurven je Frame)", [&](int n) { return blowingPressure(s, 57, 0.5 + 1e-9 * n); });
    miss("ruhespalt", [&](int n) { return restGap(s, 100.0 + 1e-6 * n); });
}

namespace
{

/// S273 (Rate, Option b): der Dauerton einer Taste bei einer Rate — Tonhoehe (Median der stimmhaften Rahmen) und Pegel der
/// letzten 0,6 s am Ausgang, und ob er steht (stimmhaft in neun von zehn Rahmen, Streuung unter 5 Cent).
struct RateTon
{
    double hz = 0.0;
    double db = -300.0;
    bool steht = false;
};

RateTon rateTon(const BrassPerformance& s, int note, std::size_t staerke, int rate)
{
    const double ziel = targetToneHz(s, note);
    const bool modal = s.resonator == Resonator::Modal;
    const double dauer = modal ? 12.0 : (ziel < 300.0 ? 6.0 : 4.0);
    BrassStroke a;
    a.chain = {{0.0, note, ziel}};
    a.expression = 0.5 * static_cast<double>(staerke);
    a.holdS = dauer + 1.0;
    a.rate = rate;
    std::vector<float> t;
    computeBrassTone(s, a, t, static_cast<std::int64_t>(dauer * rate));
    const auto von = static_cast<std::size_t>((dauer - 0.6) * rate);
    std::vector<double> stueck(t.begin() + static_cast<std::ptrdiff_t>(von), t.end());
    RateTon r;
    double e = 0.0;
    for (const double x : stueck) e += x * x;
    r.db = 10.0 * std::log10(e / static_cast<double>(std::max<std::size_t>(1, stueck.size())) + 1e-30);
    const lumi::measure::Pitch th = lumi::measure::pitch(stueck, rate, 0.5 * ziel, 2.0 * ziel);
    std::vector<double> hz;
    for (const double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    if (hz.empty()) return r;
    std::sort(hz.begin(), hz.end());
    r.hz = hz[hz.size() / 2];
    const double streuung = cent(hz[hz.size() * 9 / 10], hz[hz.size() / 10]);
    r.steht = hz.size() * 10 >= th.hz.size() * 9 && streuung < 5.0 && r.db > -80.0;
    return r;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-9 Messfall: die Stimmung bei 44,1 und 96 kHz gegen 48 kHz (LUMIVIZ_34M9_RATE=<datei.md>)")
{
    const char* ziel = std::getenv("LUMIVIZ_34M9_RATE");
    if (ziel == nullptr || *ziel == 0)
    {
        MESSAGE("LUMIVIZ_34M9_RATE=<datei.md> misst jede Taste bei pp, mf, ff bei 44,1, 48 und 96 kHz (rund 10 min)");
        return;
    }
    const std::array<int, 3> raten = {44100, 48000, 96000};
    std::ostringstream o;
    o << "# Messfall S273: Stimmung des Blechs je Rate (Option b: Filter je Rate)\n\n"
         "Je spielbare Taste und Staerke der Dauerton am Ausgang, letzte 0,6 s; Ton gegen den Zielton der Taste, steht = stimmhaft "
         "in 9 von 10 Rahmen und Streuung unter 5 Cent. Gestimmt bei 48 kHz (werte/blech_ic.txt), bei den anderen Raten ohne neu "
         "zu stimmen.\n\n";
    for (const Preset& v : presets())
    {
        const BrassPerformance s = performanceFrom(werteAusBeleg(v));
        struct Fall
        {
            int note;
            std::size_t staerke;
            std::array<RateTon, 3> je;
        };
        std::vector<Fall> f;
        for (int note = s.noteMin; note <= s.noteMax; ++note)
            if (playable(s, note))
                for (std::size_t k = 0; k < 3; ++k) f.push_back({note, k, {}});
        // die Saetze der Raten einmal vorab (nicht in jedem Thread)
        for (const int r : raten) (void)preparedAt(s, r);
        const auto t0 = std::chrono::steady_clock::now();
        parallelJe(f.size() * raten.size(), [&](std::size_t i) {
            Fall& x = f[i / raten.size()];
            x.je[i % raten.size()] = rateTon(s, x.note, x.staerke, raten[i % raten.size()]);
        });
        const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        o << "## " << v.name << " (" << f.size() << " Faelle, " << sek << " s)\n\n";
        o << "| Rate | steht | ±10 Cent | groesste Abweichung vom Ziel | groesste Abweichung von 48 kHz | Pegel gegen 48 kHz |\n|---|---|---|---|---|---|\n";
        for (std::size_t r = 0; r < raten.size(); ++r)
        {
            int steht = 0, treffen = 0;
            double maxZiel = 0.0, maxGegen = 0.0, dbMin = 1e9, dbMax = -1e9;
            for (const Fall& x : f)
            {
                const RateTon& t = x.je[r];
                const RateTon& b = x.je[1];
                if (!t.steht) continue;
                ++steht;
                const double c = cent(t.hz, targetToneHz(s, x.note));
                if (std::abs(c) <= 10.0) ++treffen;
                maxZiel = std::max(maxZiel, std::abs(c));
                if (b.steht)
                {
                    maxGegen = std::max(maxGegen, std::abs(cent(t.hz, b.hz)));
                    dbMin = std::min(dbMin, t.db - b.db);
                    dbMax = std::max(dbMax, t.db - b.db);
                }
            }
            char z[300];
            std::snprintf(z, sizeof z, "| %d | %d / %zu | %d | %.1f Cent | %.1f Cent | %+.2f … %+.2f dB |\n", raten[r], steht, f.size(), treffen,
                          maxZiel, maxGegen, dbMin, dbMax);
            o << z;
        }
        o << "\nTasten, die bei einer Rate anders stehen oder mehr als 5 Cent von 48 kHz abweichen:\n\n";
        int gelistet = 0;
        for (const Fall& x : f)
        {
            const RateTon& b = x.je[1];
            for (const std::size_t r : {std::size_t{0}, std::size_t{2}})
            {
                const RateTon& t = x.je[r];
                const bool anders = t.steht != b.steht || (t.steht && b.steht && std::abs(cent(t.hz, b.hz)) > 5.0);
                if (!anders || gelistet >= 60) continue;
                char z[300];
                std::snprintf(z, sizeof z, "- Taste %d, Staerke %zu, %d Hz: %s %.1f Cent / %.1f dB (48 kHz: %s %.1f Cent / %.1f dB)\n", x.note,
                              x.staerke, raten[r], t.steht ? "steht" : "steht nicht", t.hz > 0.0 ? cent(t.hz, targetToneHz(s, x.note)) : 0.0, t.db,
                              b.steht ? "steht" : "steht nicht", b.hz > 0.0 ? cent(b.hz, targetToneHz(s, x.note)) : 0.0, b.db);
                o << z;
                ++gelistet;
            }
        }
        o << "\n";
        MESSAGE(v.name << " gemessen in " << sek << " s");
    }
    std::ofstream aus(ziel, std::ios::binary);
    aus << o.str();
    REQUIRE(aus.good());
    MESSAGE("geschrieben: " << ziel);
}

// --- K1 (S275): schwingt die Lippe periodisch? ----------------------------------------------------------------------------

namespace
{

/// Grenze „periodisch“: Energie neben den Teiltoenen hoechstens so viel unter der auf den Teiltoenen (K1, S275).
constexpr double kPeriodischDb = -40.0;
/// So weit darf ein bekannter Wert wachsen, bevor der Waechter rot wird.
constexpr double kPeriodischSpielraumDb = 3.0;

std::filesystem::path periodischDatei() { return testpfade::ordner() / "werte" / "blech_periodisch.txt"; }

/// Energie neben den Teiltoenen (dB gegen die auf den Teiltoenen) der letzten Sekunde des Dauertons ueber den Weg der App
/// (`rechneBlechTon`, Expression 0 / 0,5 / 1 fuer pp / mf / ff; Dauer wie `rateTon`). Teiltoene: k · f0 ± max(2 % f0, 4 Hz)
/// mit dem gemessenen f0, Hann, ab Kanal 30 (30 Hz). +100 = kein Ton.
double nebenDb(const BrassPerformance& s, int note, std::size_t staerke)
{
    const double ziel = targetToneHz(s, note);
    const double dauer = s.resonator == Resonator::Modal ? 12.0 : (ziel < 300.0 ? 6.0 : 4.0);
    BrassStroke a;
    a.chain = {{0.0, note, ziel}};
    a.expression = 0.5 * static_cast<double>(staerke);
    a.holdS = dauer + 1.0;
    a.rate = kRate;
    a.seed = 0;  // 34m-10d-3: der Waechter misst die Periodizitaet ohne Zufall (ohne Saat wirken Schwankung und Rauschen nicht)
    std::vector<float> t;
    computeBrassTone(s, a, t, static_cast<std::int64_t>(dauer * kRate));
    const std::vector<double> stueck(t.end() - kRate, t.end());
    const lumi::measure::Pitch th = lumi::measure::pitch(stueck, kRate, 0.5 * ziel, 2.0 * ziel);
    std::vector<double> hz;
    for (const double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    if (hz.size() * 2 < th.hz.size()) return 100.0;
    std::sort(hz.begin(), hz.end());
    const double f0 = hz[hz.size() / 2];
    const std::size_t n = stueck.size();
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = stueck[i] * (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n)));
    std::vector<std::complex<double>> spektrum(n / 2 + 1);
    fft().forward(x, spektrum);
    const double breite = std::max(0.02 * f0, 4.0);
    double teil = 0.0, neben = 0.0;
    for (std::size_t k = 30; k < n / 2; ++k)
    {
        const double f = static_cast<double>(k) * kRate / static_cast<double>(n);
        const double h = std::round(f / f0);
        (h >= 1.0 && std::abs(f - h * f0) <= breite ? teil : neben) += std::norm(spektrum[k]);
    }
    return 10.0 * std::log10(neben / std::max(teil, 1e-300) + 1e-30);
}

struct NebenFall
{
    std::string vorlage;
    int note = 0;
    std::size_t staerke = 0;
    double db = 0.0;
};

/// Jede spielbare Taste jedes Instruments bei pp, mf, ff mit der Stimmung aus `werte/blech_ic.txt` (rund 10 s auf Threads).
std::vector<NebenFall> nebenUmfang()
{
    std::vector<NebenFall> f;
    std::vector<BrassPerformance> spiele;
    for (const Preset& v : presets()) spiele.push_back(performanceFrom(werteAusBeleg(v)));
    for (std::size_t i = 0; i < spiele.size(); ++i)
        for (int note = spiele[i].noteMin; note <= spiele[i].noteMax; ++note)
            if (playable(spiele[i], note))
                for (std::size_t k = 0; k < 3; ++k) f.push_back({presets()[i].name, note, k, 0.0});
    for (const BrassPerformance& s : spiele) (void)preparedAt(s, kRate);
    parallelJe(f.size(), [&](std::size_t i) {
        std::size_t j = 0;
        while (presets()[j].name != f[i].vorlage) ++j;
        f[i].db = nebenDb(spiele[j], f[i].note, f[i].staerke);
    });
    return f;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-K1 Waechter: der Dauerton ist periodisch, die bekannten Abweichungen mit Wert (werte/blech_periodisch.txt)")
{
    // K1 (S275): an Trompete und Posaune schwingt die Lippe im ff (3,4 · Schwelle, LR14 a) nicht periodisch — Nebentoene
    // neben jedem Teilton (Proben `docs/modellierung/lippe-rohr/proben/2026-12-14_S275_k1_ff_periodisch.md`). Die Abhilfe
    // im Modell steht aus (K1-1 a); bis dahin haelt dieser Waechter den Stand fest: jeder Fall ueber −40 dB steht mit Wert
    // in der Datei, keiner waechst um mehr als 3 dB, kein neuer kommt dazu, und ein Fall, der periodisch geworden ist,
    // wird gestrichen. Neu schreiben mit LUMIVIZ_BLECH_PERIODISCH_SCHREIBEN=1 (nach einer gewollten Aenderung, Diff pruefen).
    const auto t0 = std::chrono::steady_clock::now();
    const std::vector<NebenFall> f = nebenUmfang();
    const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::size_t ueber = 0;
    for (const NebenFall& x : f)
        if (x.db > kPeriodischDb) ++ueber;
    MESSAGE(f.size() << " Faelle in " << sek << " s, " << ueber << " ueber " << kPeriodischDb << " dB neben den Teiltoenen");
    const char* schreiben = std::getenv("LUMIVIZ_BLECH_PERIODISCH_SCHREIBEN");
    if (schreiben != nullptr && std::string(schreiben) == "1")
    {
        std::ofstream aus(periodischDatei(), std::ios::binary);
        aus << "# Blech: Faelle, deren Dauerton nicht periodisch ist (Energie neben den Teiltoenen ueber -40 dB), K1 S275.\n"
               "# Geschrieben vom Test \"InstrumentModels 34m-K1 Waechter\" mit LUMIVIZ_BLECH_PERIODISCH_SCHREIBEN=1 aus der\n"
               "# Stimmung in werte/blech_ic.txt — nicht von Hand aendern. Spalten: Instrument, Taste, Staerke (0 pp, 1 mf, 2 ff),\n"
               "# dB neben den Teiltoenen (100 = kein Ton).\n";
        for (const NebenFall& x : f)
            if (x.db > kPeriodischDb)
            {
                char z[120];
                std::snprintf(z, sizeof z, "%s %d %zu %.1f\n", x.vorlage.c_str(), x.note, x.staerke, x.db);
                aus << z;
            }
        REQUIRE(aus.good());
        MESSAGE("geschrieben: " << periodischDatei().string());
        return;
    }
    std::ifstream ein(periodischDatei());
    REQUIRE_MESSAGE(ein.good(), "werte/blech_periodisch.txt fehlt — LUMIVIZ_BLECH_PERIODISCH_SCHREIBEN=1");
    std::vector<NebenFall> bekannt;
    std::string zeile;
    while (std::getline(ein, zeile))
    {
        if (zeile.empty() || zeile[0] == '#') continue;
        std::istringstream z(zeile);
        NebenFall b;
        z >> b.vorlage >> b.note >> b.staerke >> b.db;
        bekannt.push_back(b);
    }
    for (const NebenFall& x : f)
    {
        const auto treffer = std::find_if(bekannt.begin(), bekannt.end(), [&](const NebenFall& b) {
            return b.vorlage == x.vorlage && b.note == x.note && b.staerke == x.staerke;
        });
        INFO(x.vorlage << " Taste " << x.note << " Staerke " << x.staerke << ": " << x.db << " dB neben den Teiltoenen");
        if (treffer == bekannt.end())
            CHECK_MESSAGE(x.db <= kPeriodischDb, "nicht periodisch und nicht bekannt");
        else
        {
            CHECK_MESSAGE(x.db <= treffer->db + kPeriodischSpielraumDb, "bekannt mit " << treffer->db << " dB, gewachsen");
            CHECK_MESSAGE(x.db > kPeriodischDb, "periodisch geworden — aus werte/blech_periodisch.txt streichen");
        }
    }
    CHECK(bekannt.size() == ueber);
}

// ---------------------------------------------------------------------------------------------------------------------
// 34m-10d-1: Schwankung im Dauerton und Strahlrauschen (AT1-1 a, AT1-2 a, AT2-1 a, SA1 a; Messbericht
// docs/modellierung/lippe-rohr/proben/2026-12-16_S279_at1_at2_messung.md)
// ---------------------------------------------------------------------------------------------------------------------

namespace
{

/// Das Spiel mit Schwankung (Lippe, Blasdruck, Ecke an allen drei Staerken gleich) und Strahlrauschen.
BrassPerformance mitSchwankung(BrassPerformance s, double lippe, double druck, double ecke, double strahl)
{
    s.lipSpreadPp = s.lipSpreadMf = s.lipSpreadFf = lippe;
    s.pressureSpreadPp = s.pressureSpreadMf = s.pressureSpreadFf = druck;
    s.spreadCornerPp = s.spreadCornerMf = s.spreadCornerFf = ecke;
    s.jetNoisePp = s.jetNoiseMf = s.jetNoiseFf = strahl;
    return s;
}

/// Das Spiel ohne Zufall (seit 34m-10d-2 tragen die Vorgaben Schwankung und Rauschen).
BrassPerformance ohneZufall(const BrassPerformance& s) { return mitSchwankung(s, 0.0, 0.0, 1.0, 0.0); }

BrassStroke dauerton(const BrassPerformance& s, int note, double haltenS, std::uint32_t saat)
{
    BrassStroke a;
    a.chain = {{0.0, note, targetToneHz(s, note)}};
    a.expression = 0.5;
    a.holdS = haltenS;
    a.seed = saat;
    return a;
}

/// Standardabweichung der Tonhoehe (B2, Rahmen 40 ms) in Cent und des Pegels in 50-ms-Rahmen in dB ab `vonS` — wie `miss`
/// der Proben S275 / S279.
std::pair<double, double> streuung(const std::vector<float>& ton, double ziel, double vonS)
{
    const auto von = static_cast<std::size_t>(vonS * kRate);
    std::vector<double> x(ton.begin() + static_cast<std::ptrdiff_t>(von), ton.end());
    const lumi::measure::Pitch th = lumi::measure::pitch(x, kRate, 0.5 * ziel, 2.0 * ziel);
    std::vector<double> hz;
    for (const double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    if (hz.size() < 10) return {-1.0, -1.0};
    std::vector<double> sortiert = hz;
    std::sort(sortiert.begin(), sortiert.end());
    const double f0 = sortiert[sortiert.size() / 2];
    double s1 = 0.0, s2 = 0.0;
    for (const double f : hz)
    {
        s1 += cent(f, f0);
        s2 += cent(f, f0) * cent(f, f0);
    }
    const double k = static_cast<double>(hz.size());
    const double sdCent = std::sqrt(std::max(0.0, s2 / k - (s1 / k) * (s1 / k)));
    const auto r = static_cast<std::size_t>(0.05 * kRate);
    double d1 = 0.0, d2 = 0.0, n = 0.0;
    for (std::size_t a = 0; a + r <= x.size(); a += r)
    {
        double p = 0.0;
        for (std::size_t i = a; i < a + r; ++i) p += x[i] * x[i];
        const double db = 10.0 * std::log10(p / static_cast<double>(r) + 1e-30);
        d1 += db;
        d2 += db * db;
        n += 1.0;
    }
    return {sdCent, std::sqrt(std::max(0.0, d2 / n - (d1 / n) * (d1 / n)))};
}

/// Leistung zwischen den Teiltoenen (mehr als ein Viertel f0 von jedem) gegen die ganze, dB — ein grobes Mass des Geraeuschs.
double zwischenDenTeiltoenenDb(const std::vector<float>& ton, double f0, double vonS)
{
    const auto von = static_cast<std::size_t>(vonS * kRate);
    std::size_t n = 1;
    while (n * 2 <= ton.size() - von) n *= 2;
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = ton[von + i] * (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n)));
    std::vector<std::complex<double>> X(n / 2 + 1);
    fft().forward(x, X);
    double alle = 0.0, zwischen = 0.0;
    for (std::size_t k = 1; k < X.size(); ++k)
    {
        const double f = static_cast<double>(k) * kRate / static_cast<double>(n);
        const double p = std::norm(X[k]);
        alle += p;
        if (std::abs(f - std::round(f / f0) * f0) > 0.25 * f0) zwischen += p;
    }
    return 10.0 * std::log10(zwischen / alle);
}

}  // namespace

TEST_CASE("InstrumentModels 34m-10d-1 Kern lipReed: ohne Saat Bit fuer Bit wie ohne Zufall, mit Saat wiederholbar und je Saat anders")
{
    for (const char* name : {"trombone", "trumpet", "alphorn"})
    {
        CAPTURE(name);
        const BrassPerformance vorgabe = performanceFrom(werteAusBeleg(vorlage(name)));
        CHECK(withRandom(vorgabe));  // 34m-10d-2: die Vorgaben tragen Schwankung und Rauschen
        const BrassPerformance s0 = ohneZufall(vorgabe);
        const BrassPerformance s1 = mitSchwankung(s0, 0.003, 0.03, 1.5, 0.02);
        CHECK_FALSE(withRandom(s0));
        CHECK(withRandom(s1));
        const int note = mittlereTaste(s0);
        const std::string ohne = abdruckVon(s0, dauerton(s0, note, 0.4, 0));
        // ohne Saat: die Werte wirken nicht; ohne Werte: die Saat wirkt nicht
        CHECK(abdruckVon(s1, dauerton(s1, note, 0.4, 0)) == ohne);
        CHECK(abdruckVon(s0, dauerton(s0, note, 0.4, 7)) == ohne);
        // mit beidem: jedes Mal gleich, je Saat anders
        const std::string sieben = abdruckVon(s1, dauerton(s1, note, 0.4, 7));
        CHECK(abdruckVon(s1, dauerton(s1, note, 0.4, 7)) == sieben);
        CHECK(sieben != ohne);
        CHECK(abdruckVon(s1, dauerton(s1, note, 0.4, 8)) != sieben);
    }
    // die Saat kommt ueber den Auftrag in den Anschlag
    const BrassPerformance s = performanceFrom(werteAusBeleg(vorlage("trumpet")));
    ToneJob auftrag = auftragMit(s, mittlereTaste(s), 0.4, kAbdruckFrames);
    auftrag.seed = 12345;
    CHECK(strokeFrom(auftrag, s).seed == 12345u);
}

TEST_CASE("InstrumentModels 34m-10d-1 Tafel: die Werte des Zufalls stehen in der Gruppe Breath und lassen nichts Gestimmtes veralten")
{
    const ParameterTable& t = coreType().table;
    for (const char* n : {"lipSpreadPp", "lipSpreadMf", "lipSpreadFf", "pressureSpreadPp", "pressureSpreadMf", "pressureSpreadFf",
                          "spreadCornerPp", "spreadCornerMf", "spreadCornerFf", "jetNoisePp", "jetNoiseMf", "jetNoiseFf", "jetNoiseQ",
                          "jetNoisePerVelocity"})
    {
        CAPTURE(n);
        const ParameterSpec* a = findSpec(t, n);
        REQUIRE(a != nullptr);
        CHECK(a->group == "Breath");
        CHECK_FALSE(a->inFingerprint);
    }
    const Values vorgabe = werteAusBeleg(vorlage("trumpet"));
    REQUIRE(coreType().randomPerOccurrenceFrom);
    CHECK(coreType().randomPerOccurrenceFrom(vorgabe));  // 34m-10d-2: die Vorgaben tragen Zufall
    Values w0 = vorgabe;
    for (const char* n : {"lipSpreadPp", "lipSpreadMf", "lipSpreadFf", "pressureSpreadPp", "pressureSpreadMf", "pressureSpreadFf", "jetNoisePp",
                          "jetNoiseMf", "jetNoiseFf"})
        w0.set(n, 0.0);
    Values w1 = w0;
    w1.set("lipSpreadMf", 0.002);
    w1.set("jetNoiseMf", 0.01);
    for (const std::string& g : gestimmteNamen()) CHECK(inputsFingerprint(t, w1, g) == inputsFingerprint(t, w0, g));
    // ein Wert, mit dem gestimmt wird, aendert den Abdruck weiter
    Values w2 = w0;
    w2.set("lipQ", 13.0);
    CHECK(inputsFingerprint(t, w2, std::string(kLip)) != inputsFingerprint(t, w0, std::string(kLip)));
    // Zufall je Vorkommen erst mit einer Streuung oder dem Strahlrauschen ueber 0 (SA1 a)
    CHECK_FALSE(coreType().randomPerOccurrenceFrom(w0));
    CHECK(coreType().randomPerOccurrenceFrom(w1));
    Values w3 = w0;
    w3.set("spreadCornerMf", 3.0);  // eine Ecke allein ist kein Zufall
    CHECK_FALSE(coreType().randomPerOccurrenceFrom(w3));
}

TEST_CASE("InstrumentModels 34m-10d-1 Kern lipReed: Schwankung und Strahlrauschen durch die Messkette wie in der Probe S279")
{
    // die Trompete mf mit dem besten Satz der Anpassung S279 (Lippe 0,20 %, Blasdruck 4 %, Ecke 1 Hz): die Probe gab an vier
    // Tasten im Median 2,3 Cent und 0,35 dB; ohne Zufall misst die Kette 0,01 Cent
    const BrassPerformance s0 = ohneZufall(performanceFrom(werteAusBeleg(vorlage("trumpet"))));
    const BrassPerformance s = mitSchwankung(s0, 0.002, 0.04, 1.0, 0.0);
    const int note = mittlereTaste(s0);
    const double ziel = targetToneHz(s0, note);
    constexpr double kDauerS = 4.0;
    const auto frames = static_cast<std::int64_t>(kDauerS * kRate);
    std::vector<double> cents(6), dbs(6);
    parallelJe(cents.size(), [&](std::size_t i) {
        std::vector<float> ton;
        computeBrassTone(s, dauerton(s, note, kDauerS, static_cast<std::uint32_t>(i + 1)), ton, frames);
        std::tie(cents[i], dbs[i]) = streuung(ton, ziel, 0.5);
    });
    std::sort(cents.begin(), cents.end());
    std::sort(dbs.begin(), dbs.end());
    const double sdCent = 0.5 * (cents[2] + cents[3]), sdDb = 0.5 * (dbs[2] + dbs[3]);
    MESSAGE("Trompete Taste " << note << " mf: Tonhoehe " << sdCent << " Cent, Pegel " << sdDb << " dB (Median ueber sechs Saaten)");
    CHECK(sdCent > 0.5);  // seit Rechenfassung 4 gibt die Lippe nur einen Teil ihres Versatzes weiter (lipPitchShare)
    CHECK(sdCent < 4.5);
    CHECK(sdDb > 0.1);
    CHECK(sdDb < 0.9);
    {
        std::vector<float> ton;
        computeBrassTone(s0, dauerton(s0, note, kDauerS, 1), ton, frames);
        CHECK(streuung(ton, ziel, 0.5).first < 0.1);
    }
    // das Strahlrauschen: doppeltes ε gibt rund 6 dB mehr Geraeusch zwischen den Teiltoenen (der Fluss ist linear in ε)
    const auto geraeusch = [&](double eps) {
        const BrassPerformance r = mitSchwankung(s0, 0.0, 0.0, 1.0, eps);
        std::vector<float> ton;
        computeBrassTone(r, dauerton(r, note, 2.5, 3), ton, static_cast<std::int64_t>(2.5 * kRate));
        return zwischenDenTeiltoenenDb(ton, ziel, 0.5);
    };
    const double ohne = geraeusch(0.0), eins = geraeusch(0.01), zwei = geraeusch(0.02);
    MESSAGE("zwischen den Teiltoenen: ohne " << ohne << " dB, eps 0,01 " << eins << " dB, eps 0,02 " << zwei << " dB");
    CHECK(eins > ohne + 6.0);
    CHECK(zwei - eins == doctest::Approx(6.0).epsilon(0.4));
}

TEST_CASE("InstrumentModels 34m-10d-2 Messfall: Toene des gebauten Kerns fuer die Messkette S279 (LUMIVIZ_34M10D_TOENE=<ordner>)")
{
    // Feinstimmung am gebauten Kern (PL-10d a): je Satz ein Ordner mit rohen float32-Toenen und `verzeichnis.tsv` im Format
    // der Probe `2026-12-16_S279_at1_messung.cpp`, die Kern und Aufnahmen mit derselben Kette misst.
    // LUMIVIZ_34M10D_GITTER = schwankung (Lippe × Blasdruck × Ecke, ohne Rauschen) | rauschen (K × Guete × ε bei mittlerer
    // Schwankung) | alphorn (beides am Alphorn)
    const char* ziel = std::getenv("LUMIVIZ_34M10D_TOENE");
    if (!ziel)
    {
        MESSAGE("LUMIVIZ_34M10D_TOENE=<ordner> mit LUMIVIZ_34M10D_GITTER=schwankung|rauschen|alphorn schreibt Toene fuer die Messkette");
        return;
    }
    const char* gitterText = std::getenv("LUMIVIZ_34M10D_GITTER");
    const std::string gitter = gitterText ? gitterText : "schwankung";
    struct Satz
    {
        std::string name;
        double lippe = 0.0, druck = 0.0, ecke = 1.0, eps = 0.0, q = 1.4, k = 8.0;
    };
    std::vector<Satz> saetze;
    char t[96];
    // die Listen des Gitters ueberschreibbar (LUMIVIZ_34M10D_ECKE / _LIPPE / _DRUCK, durch Komma getrennt; Lippe und Druck in %)
    const auto liste = [](const char* name, std::vector<double> vorgabe, double faktor) {
        const char* text = std::getenv(name);
        if (!text) return vorgabe;
        std::vector<double> v;
        std::stringstream ss(text);
        std::string teil;
        while (std::getline(ss, teil, ',')) v.push_back(std::stod(teil) * faktor);
        return v;
    };
    const std::vector<double> ecken = liste("LUMIVIZ_34M10D_ECKE", {0.75, 1.0, 1.5, 2.0}, 1.0);
    const std::vector<double> lippen = liste("LUMIVIZ_34M10D_LIPPE", {0.0015, 0.002, 0.0025, 0.003, 0.0035, 0.004}, 0.01);
    const std::vector<double> druecke = liste("LUMIVIZ_34M10D_DRUCK", {0.01, 0.02, 0.03, 0.04, 0.05, 0.06}, 0.01);
    const auto schwankungen = [&](const std::string& vor, double eps, double q, double k) {
        for (const double ecke : ecken)
            for (const double l : lippen)
                for (const double p : druecke)
                {
                    std::snprintf(t, sizeof t, "%sl%.3f_p%.1f_e%.2f", vor.c_str(), 100.0 * l, 100.0 * p, ecke);
                    saetze.push_back({t, l, p, ecke, eps, q, k});
                }
    };
    // die Listen des Rauschens ebenso (LUMIVIZ_34M10D_K / _Q / _EPS; ε als Zahl, nicht in %)
    const std::vector<double> ks = liste("LUMIVIZ_34M10D_K", {4.0, 6.0, 8.0, 10.0, 12.0}, 1.0);
    const std::vector<double> qs = liste("LUMIVIZ_34M10D_Q", {1.0, 1.4, 2.0}, 1.0);
    const std::vector<double> epss = liste("LUMIVIZ_34M10D_EPS", {0.005, 0.0075, 0.01, 0.015, 0.02, 0.03}, 1.0);
    const auto rauschen = [&](const std::string& vor, double l, double p, double ecke) {
        for (const double k : ks)
            for (const double q : qs)
                for (const double eps : epss)
                {
                    std::snprintf(t, sizeof t, "%sk%.1f_q%.1f_e%.4f", vor.c_str(), k, q, eps);
                    saetze.push_back({t, l, p, ecke, eps, q, k});
                }
    };
    saetze.push_back({"basis"});
    if (gitter == "rauschen") rauschen("r_", 0.0025, 0.03, 1.5);
    else if (gitter == "alphorn")
    {
        schwankungen("a_", 0.0, 1.4, 8.0);
        rauschen("ar_", 0.0025, 0.03, 1.5);
    }
    else schwankungen("s_", 0.0, 1.4, 8.0);
    std::vector<std::pair<std::string, std::vector<int>>> tasten;
    if (gitter == "alphorn")
    {
        const BrassPerformance a = performanceFrom(werteAusBeleg(vorlage("alphorn")));
        // vier spielbare Tasten ueber den Umfang (Naturtoene)
        std::vector<int> n;
        for (const Key& x : a.keys) n.push_back(x.note);
        tasten = {{"alphorn", {n[n.size() / 8], n[3 * n.size() / 8], n[5 * n.size() / 8], n[7 * n.size() / 8]}}};
    }
    else
        tasten = {{"trumpet", {58, 65, 72, 79}}, {"trombone", {46, 53, 60, 67}}};
    if (const char* nur = std::getenv("LUMIVIZ_34M10D_NUR"))  // nur dieses Instrument
        std::erase_if(tasten, [&](const auto& x) { return x.first != nur; });
    const std::vector<std::pair<std::string, double>> staerken = {{"pp", 0.0}, {"mf", 0.5}, {"ff", 1.0}};
    std::map<std::string, BrassPerformance> spiele;
    for (const auto& [inst, _] : tasten) spiele.emplace(inst, performanceFrom(werteAusBeleg(vorlage(inst))));
    struct Ton
    {
        std::size_t satz;
        std::string inst, st;
        int note;
        double e;
        int wiederholung = 0;  ///< LUMIVIZ_34M10D_SAATEN: derselbe Ton mit einer anderen Saat (der Zufall der Saat mittelt sich aus)
    };
    const char* saatenText = std::getenv("LUMIVIZ_34M10D_SAATEN");
    const int saaten = saatenText ? std::max(1, std::atoi(saatenText)) : 1;
    std::vector<Ton> toene;
    for (std::size_t k = 0; k < saetze.size(); ++k)
        for (const auto& [inst, noten] : tasten)
            for (const int n : noten)
                for (const auto& [st, e] : staerken)
                    for (int w = 0; w < saaten; ++w) toene.push_back({k, inst, st, n, e, w});
    const auto dateiVon = [](const Ton& x) {
        return x.inst + "_" + x.st + "_" + std::to_string(x.note) + (x.wiederholung > 0 ? "_s" + std::to_string(x.wiederholung) : "") + ".f32";
    };
    const std::filesystem::path wurzel = ziel;
    for (const Satz& s : saetze) std::filesystem::create_directories(wurzel / s.name);
    const auto vorlauf = static_cast<std::size_t>(0.3 * kRate);
    const auto frames = static_cast<std::int64_t>(4.0 * kRate);
    std::vector<std::size_t> laengen(toene.size());
    parallelJe(toene.size(), [&](std::size_t i) {
        const Ton& x = toene[i];
        const Satz& z = saetze[x.satz];
        BrassPerformance s = mitSchwankung(spiele.at(x.inst), z.lippe, z.druck, z.ecke, z.eps);
        s.jetNoiseQ = z.q;
        s.jetNoisePerU = z.k;
        BrassStroke a = dauerton(s, x.note, 4.0, static_cast<std::uint32_t>(1 + i % 100000));
        a.expression = x.e;
        std::vector<float> ton;
        computeBrassTone(s, a, ton, frames);
        std::vector<float> aus(vorlauf, 0.0f);
        aus.insert(aus.end(), ton.begin(), ton.end());
        std::ofstream f(wurzel / z.name / dateiVon(x), std::ios::binary);
        f.write(reinterpret_cast<const char*>(aus.data()), static_cast<std::streamsize>(aus.size() * sizeof(float)));
        laengen[i] = aus.size();
    });
    for (std::size_t k = 0; k < saetze.size(); ++k)
    {
        std::ofstream vz(wurzel / saetze[k].name / "verzeichnis.tsv");
        vz << "datei\tinstrument\tstaerke\tmidi\trate\tkanaele\trahmen\tsteady_a\tsteady_b\n";
        for (std::size_t i = 0; i < toene.size(); ++i)
            if (toene[i].satz == k)
                vz << dateiVon(toene[i]) << "\t" << toene[i].inst << "\t" << toene[i].st << "\t"
                   << toene[i].note << "\t" << kRate << "\t1\t" << laengen[i] << "\t" << vorlauf + static_cast<std::size_t>(2.3 * kRate) << "\t"
                   << vorlauf + static_cast<std::size_t>(2.93 * kRate) << "\n";
    }
    MESSAGE(saetze.size() << " Saetze, " << toene.size() << " Toene nach " << std::string(ziel));
}

// ---------------------------------------------------------------------------------------------------------------------
// 34m-10d-3: Waechter fuer Schwankung und Geraeusch je Instrument gegen den Messbericht
// (docs/modellierung/lippe-rohr/proben/2026-12-16_S279_at1_at2_messung.md) — mit der Messkette des Berichts
// (`InstrumentMeasure/Dauerton`)
// ---------------------------------------------------------------------------------------------------------------------

namespace
{

/// Die Aufnahmen je Instrument, Staerke und Quelle (Median ueber die Tasten, Messbericht §2 und `…_at1_aufnahmen.tsv`):
/// Iowa im gehaltenen Fenster, TU im Fenster `SteadyPart` — die Quellen, gegen die 34m-10d-2 gestimmt hat; das Alphorn das
/// Naturhorn der TU, mf dort als Mittel von pp und ff. Wo die Quellen sich widersprechen (Posaune ff, Messbericht §2),
/// genuegt eine.
struct AtemZiel
{
    const char* vorlage;
    const char* staerke;
    const char* quelle;
    double sdCent, sdDb, geraeuschDb;  ///< Geraeusch 0,1–2 kHz gegen den ganzen Ton
};
constexpr AtemZiel kAtemZiele[] = {
    {"trumpet", "pp", "Iowa", 2.75, 0.72, -35.8},  {"trumpet", "mf", "Iowa", 2.09, 0.46, -38.0},
    {"trumpet", "ff", "Iowa", 2.69, 0.47, -35.3},  {"trumpet", "ff", "TU", 3.08, 0.34, -38.0},
    {"trombone", "pp", "Iowa", 2.69, 0.86, -34.0}, {"trombone", "mf", "Iowa", 1.96, 0.71, -32.8},
    {"trombone", "ff", "Iowa", 2.60, 0.81, -30.8}, {"trombone", "ff", "TU", 1.34, 0.23, -30.2},
    {"alphorn", "pp", "TU", 2.31, 0.65, -40.4},    {"alphorn", "mf", "TU", 2.29, 0.54, -38.5},
    {"alphorn", "ff", "TU", 2.27, 0.43, -36.5},
};
/// So weit darf das Modell von der Aufnahme abweichen: Faktor in der Schwankung, dB im Geraeusch.
constexpr double kAtemFaktor = 2.0;
constexpr double kAtemGeraeuschDb = 8.0;
/// Saaten je Taste und Staerke (die Streuung zwischen Saaten ist gross, Messbericht §3d).
constexpr int kAtemSaaten = 4;

std::filesystem::path atemDatei() { return testpfade::ordner() / "werte" / "blech_atem.txt"; }

/// Median je Instrument und Staerke.
struct AtemFall
{
    std::string vorlage, staerke;
    double sdCent = 0.0, sdDb = 0.0, cent02 = 0.0, cent28 = 0.0, cent820 = 0.0, geraeuschDb = 0.0, geraeuschHochDb = 0.0;
};

double medianVon(std::vector<double> v)
{
    std::sort(v.begin(), v.end());
    return v.empty() ? 0.0 : 0.5 * (v[(v.size() - 1) / 2] + v[v.size() / 2]);
}

/// Je Instrument vier Tasten (Trompete und Posaune wie die Probe S279, das Alphorn vier Naturtoene ueber den Umfang wie die
/// Feinstimmung), je Staerke `kAtemSaaten` Saaten, 4 s mit 0,3 s Stille davor, gemessen wie im Messbericht: Trompete und
/// Posaune im gehaltenen Fenster, das Alphorn im Fenster 2,3–2,93 s (wie gegen `SteadyPart` der TU gestimmt).
std::vector<AtemFall> atemUmfang()
{
    const std::vector<std::pair<std::string, double>> staerken = {{"pp", 0.0}, {"mf", 0.5}, {"ff", 1.0}};
    std::vector<std::pair<std::string, std::vector<int>>> tasten = {{"trumpet", {58, 65, 72, 79}}, {"trombone", {46, 53, 60, 67}}};
    {
        const BrassPerformance a = performanceFrom(werteAusBeleg(vorlage("alphorn")));
        std::vector<int> n;
        for (const Key& x : a.keys) n.push_back(x.note);
        tasten.push_back({"alphorn", {n[n.size() / 8], n[3 * n.size() / 8], n[5 * n.size() / 8], n[7 * n.size() / 8]}});
    }
    std::map<std::string, BrassPerformance> spiele;
    for (const auto& [inst, _] : tasten) spiele.emplace(inst, performanceFrom(werteAusBeleg(vorlage(inst))));
    // Probe (S293): LUMIVIZ_BLECH_ATEM_PROBE=<instrument>:<Lippe pp,mf,ff>,<Druck pp,mf,ff>[,<Geraeusch pp,mf,ff>];… — die Werte
    // gehen nicht in die Stimmung ein, der Stand der Vorlage bleibt
    if (const char* probe = std::getenv("LUMIVIZ_BLECH_ATEM_PROBE"); probe && *probe)
    {
        std::istringstream teile{std::string(probe)};
        std::string teil;
        while (std::getline(teile, teil, ';'))
        {
            const std::size_t p = teil.find(':');
            REQUIRE(p != std::string::npos);
            BrassPerformance& s = spiele.at(teil.substr(0, p));
            std::vector<double> w;
            std::istringstream z{teil.substr(p + 1)};
            std::string x;
            while (std::getline(z, x, ',')) w.push_back(std::atof(x.c_str()));
            REQUIRE(w.size() >= 6);
            s.lipSpreadPp = w[0], s.lipSpreadMf = w[1], s.lipSpreadFf = w[2];
            s.pressureSpreadPp = w[3], s.pressureSpreadMf = w[4], s.pressureSpreadFf = w[5];
            if (w.size() >= 9) s.jetNoisePp = w[6], s.jetNoiseMf = w[7], s.jetNoiseFf = w[8];
        }
    }
    struct Ton
    {
        std::size_t fall;
        std::string inst;
        int note;
        double e;
        std::uint32_t saat;
        lumi::measure::SustainedTone m;
    };
    std::vector<AtemFall> faelle;
    std::vector<Ton> toene;
    for (std::size_t i = 0; i < tasten.size(); ++i)
        for (std::size_t k = 0; k < staerken.size(); ++k)
        {
            faelle.push_back({tasten[i].first, staerken[k].first});
            for (const int n : tasten[i].second)
                for (int w = 0; w < kAtemSaaten; ++w)
                    toene.push_back({faelle.size() - 1, tasten[i].first, n, staerken[k].second,
                                     static_cast<std::uint32_t>(1 + 1000 * i + 100 * k + 4 * (n % 25) + static_cast<std::uint32_t>(w)), {}});
        }
    const auto vorlauf = static_cast<std::size_t>(0.3 * kRate);
    const auto frames = static_cast<std::int64_t>(4.0 * kRate);
    parallelJe(toene.size(), [&](std::size_t i) {
        Ton& x = toene[i];
        const BrassPerformance& s = spiele.at(x.inst);
        BrassStroke a = dauerton(s, x.note, 4.0, x.saat);
        a.expression = x.e;
        std::vector<float> ton;
        computeBrassTone(s, a, ton, frames);
        std::vector<double> kanal(vorlauf, 0.0), leistung(vorlauf, 0.0);
        for (const float v : ton)
        {
            kanal.push_back(v);
            leistung.push_back(static_cast<double>(v) * v);
        }
        const double soll = targetToneHz(s, x.note);
        if (x.inst == "alphorn")
            x.m = lumi::measure::measureSustainedTone(kanal, leistung, vorlauf + static_cast<std::size_t>(2.3 * kRate),
                                               vorlauf + static_cast<std::size_t>(2.93 * kRate), kRate, soll);
        else if (const auto g = lumi::measure::heldWindow(leistung, kRate))
            x.m = lumi::measure::measureSustainedTone(kanal, leistung, g->from, g->to, kRate, soll);
    });
    for (std::size_t f = 0; f < faelle.size(); ++f)
    {
        std::vector<double> c, d, c02, c28, c820, n, nh;
        for (const Ton& x : toene)
            if (x.fall == f && x.m.valid)
            {
                c.push_back(x.m.sdCent);
                d.push_back(x.m.sdDbChannel);
                c02.push_back(x.m.centBand[0]);
                c28.push_back(x.m.centBand[1]);
                c820.push_back(x.m.centBand[2]);
                n.push_back(x.m.comb.againstToneDb[0]);
                nh.push_back(x.m.comb.againstToneDb[1]);
            }
        REQUIRE_MESSAGE(c.size() * 2 > static_cast<std::size_t>(4 * kAtemSaaten), faelle[f].vorlage << " " << faelle[f].staerke << ": zu wenige gueltige Toene");
        faelle[f].sdCent = medianVon(c);
        faelle[f].sdDb = medianVon(d);
        faelle[f].cent02 = medianVon(c02);
        faelle[f].cent28 = medianVon(c28);
        faelle[f].cent820 = medianVon(c820);
        faelle[f].geraeuschDb = medianVon(n);
        faelle[f].geraeuschHochDb = medianVon(nh);
    }
    return faelle;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-10d-3 Waechter: Schwankung und Geraeusch je Instrument gegen den Messbericht (werte/blech_atem.txt)")
{
    // Die Vorgaben aus 34m-10d-2 durch die Kette des Messberichts (`InstrumentMeasure/Dauerton`), je Instrument und Staerke
    // der Median ueber vier Tasten und vier Saaten. Zwei Pruefungen:
    // (1) gegen die Aufnahmen (`kAtemZiele`): Schwankung von Tonhoehe und Pegel innerhalb Faktor 2, Geraeusch 0,1–2 kHz
    //     innerhalb 8 dB;
    // (2) gegen `werte/blech_atem.txt` (der Stand nach der Feinstimmung): jede Zahl auf 5 % bzw. 0,5 dB. Neu schreiben mit
    //     LUMIVIZ_BLECH_ATEM_SCHREIBEN=1 (nach einer gewollten Aenderung an Kern, Vorgaben oder Messkette; Diff pruefen).
    const auto t0 = std::chrono::steady_clock::now();
    const std::vector<AtemFall> f = atemUmfang();
    MESSAGE(f.size() << " Faelle in " << std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() << " s");
    for (const AtemFall& x : f)
        MESSAGE(x.vorlage << " " << x.staerke << ": " << x.sdCent << " Cent (" << x.cent02 << " / " << x.cent28 << " / " << x.cent820
                          << "), " << x.sdDb << " dB, Geraeusch " << x.geraeuschDb << " / " << x.geraeuschHochDb << " dB");
    const auto imFaktor = [](double a, double b) { return a / b < kAtemFaktor && b / a < kAtemFaktor; };
    for (const AtemFall& x : f)
    {
        INFO(x.vorlage << " " << x.staerke);
        bool cent = false, pegel = false, geraeusch = false, ziel = false;
        std::ostringstream gegen;
        for (const AtemZiel& z : kAtemZiele)
            if (x.vorlage == z.vorlage && x.staerke == z.staerke)
            {
                ziel = true;
                cent = cent || imFaktor(x.sdCent, z.sdCent);
                pegel = pegel || imFaktor(x.sdDb, z.sdDb);
                geraeusch = geraeusch || std::abs(x.geraeuschDb - z.geraeuschDb) < kAtemGeraeuschDb;
                gegen << " " << z.quelle << " " << z.sdCent << " Cent / " << z.sdDb << " dB / " << z.geraeuschDb << " dB;";
            }
        REQUIRE(ziel);
        INFO("Aufnahmen:" << gegen.str());
        CHECK_MESSAGE(cent, "Tonhoehe " << x.sdCent << " Cent nicht im Faktor 2");
        CHECK_MESSAGE(pegel, "Pegel " << x.sdDb << " dB nicht im Faktor 2");
        CHECK_MESSAGE(geraeusch, "Geraeusch " << x.geraeuschDb << " dB nicht in 8 dB");
    }
    const char* schreiben = std::getenv("LUMIVIZ_BLECH_ATEM_SCHREIBEN");
    if (schreiben != nullptr && std::string(schreiben) == "1")
    {
        std::ofstream aus(atemDatei(), std::ios::binary);
        aus << "# Blech: Schwankung und Geraeusch der Vorgaben (34m-10d-2) durch die Kette des Messberichts S279, Median ueber\n"
               "# vier Tasten und vier Saaten. Geschrieben vom Test \"InstrumentModels 34m-10d-3 Waechter\" mit\n"
               "# LUMIVIZ_BLECH_ATEM_SCHREIBEN=1 — nicht von Hand aendern. Spalten: Instrument, Staerke, SD Cent, Cent 0-2 / 2-8 /\n"
               "# 8-20 Hz, SD dB, Geraeusch 0,1-2 kHz und 2-8 kHz gegen den ganzen Ton (dB).\n";
        for (const AtemFall& x : f)
        {
            char z[200];
            std::snprintf(z, sizeof z, "%s %s %.3f %.3f %.3f %.3f %.3f %.2f %.2f\n", x.vorlage.c_str(), x.staerke.c_str(), x.sdCent, x.cent02,
                          x.cent28, x.cent820, x.sdDb, x.geraeuschDb, x.geraeuschHochDb);
            aus << z;
        }
        REQUIRE(aus.good());
        MESSAGE("geschrieben: " << atemDatei().string());
        return;
    }
    std::ifstream ein(atemDatei());
    REQUIRE_MESSAGE(ein.good(), "werte/blech_atem.txt fehlt — LUMIVIZ_BLECH_ATEM_SCHREIBEN=1");
    std::size_t gelesen = 0;
    std::string zeile;
    while (std::getline(ein, zeile))
    {
        if (zeile.empty() || zeile[0] == '#') continue;
        std::istringstream z(zeile);
        AtemFall b;
        z >> b.vorlage >> b.staerke >> b.sdCent >> b.cent02 >> b.cent28 >> b.cent820 >> b.sdDb >> b.geraeuschDb >> b.geraeuschHochDb;
        const auto x = std::find_if(f.begin(), f.end(), [&](const AtemFall& a) { return a.vorlage == b.vorlage && a.staerke == b.staerke; });
        REQUIRE_MESSAGE(x != f.end(), b.vorlage << " " << b.staerke << " steht in der Datei, nicht im Umfang");
        ++gelesen;
        INFO(b.vorlage << " " << b.staerke);
        CHECK(x->sdCent == doctest::Approx(b.sdCent).epsilon(0.05));
        CHECK(x->cent02 == doctest::Approx(b.cent02).epsilon(0.05));
        CHECK(x->cent28 == doctest::Approx(b.cent28).epsilon(0.05));
        CHECK(x->cent820 == doctest::Approx(b.cent820).epsilon(0.05));
        CHECK(x->sdDb == doctest::Approx(b.sdDb).epsilon(0.05));
        CHECK(std::abs(x->geraeuschDb - b.geraeuschDb) < 0.5);
        CHECK(std::abs(x->geraeuschHochDb - b.geraeuschHochDb) < 0.5);
    }
    CHECK(gelesen == f.size());
}

namespace
{

/// 34m-10f-1: die Neigung der Ausgleichsgeraden ln Q ueber ln f (fuer die Probe ausserhalb der Punkte).
double neigungLnLn(const std::vector<std::pair<double, double>>& p)
{
    double mx = 0.0, my = 0.0;
    for (const auto& [f, q] : p) mx += std::log(f), my += std::log(q);
    mx /= static_cast<double>(p.size());
    my /= static_cast<double>(p.size());
    double sxy = 0.0, sxx = 0.0;
    for (const auto& [f, q] : p) sxy += (std::log(f) - mx) * (std::log(q) - my), sxx += (std::log(f) - mx) * (std::log(f) - mx);
    return sxy / sxx;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-10f-1 Flussgesetz: die Messpunkte des Berichts S281, dazwischen log-linear, Alphorn wie Posaune")
{
    const BrassPerformance& tr = vorlage("trumpet").performance;
    const BrassPerformance& po = vorlage("trombone").performance;
    const BrassPerformance& al = vorlage("alphorn").performance;
    REQUIRE(withFlow(tr));
    REQUIRE(withFlow(po));
    REQUIRE(withFlow(al));
    const auto genau = [](double x) { return doctest::Approx(x).epsilon(1e-12); };

    // Trompete, Fréour u. a. 2010 (Bericht §1.1, Mittel Q1): B♭3, D5, B♭5 je pp / mf / ff
    const struct
    {
        int note;
        double pp, mf, ff;
    } trompete[] = {{58, 0.134, 0.347, 0.477}, {74, 0.063, 0.197, 0.297}, {82, 0.028, 0.103, 0.187}};
    for (const auto& m : trompete)
    {
        CAPTURE(m.note);
        CHECK(flowLs(tr, m.note, 0.0) == genau(m.pp));
        CHECK(flowLs(tr, m.note, 0.5) == genau(m.mf));
        CHECK(flowLs(tr, m.note, 1.0) == genau(m.ff));
    }
    // zwischen den Staerken log Q linear, zwischen den Toenen log Q linear ueber log f (66 liegt genau zwischen 58 und 74)
    CHECK(flowLs(tr, 58, 0.25) == genau(std::sqrt(0.134 * 0.347)));
    CHECK(flowLs(tr, 58, 0.75) == genau(std::sqrt(0.347 * 0.477)));
    CHECK(flowLs(tr, 66, 0.5) == genau(std::sqrt(0.347 * 0.197)));
    // ausserhalb mit der Neigung der Ausgleichsgeraden der Staerke (die Trompete spielt ab F♯3 = 54)
    const auto hz = [](int n) { return 440.0 * std::exp2((n - 69) / 12.0); };
    const double a = neigungLnLn({{hz(58), 0.347}, {hz(74), 0.197}, {hz(82), 0.103}});
    // Bericht §2: mf a = 0,88 aus den beiden Endpunkten; die Ausgleichsgerade ueber alle drei Punkte gibt 0,84
    CHECK(a == doctest::Approx(-0.84).epsilon(0.01));
    CHECK(flowLs(tr, 54, 0.5) == doctest::Approx(0.347 * std::pow(hz(54) / hz(58), a)).epsilon(1e-12));
    CHECK(flowLs(tr, 54, 0.5) > flowLs(tr, 58, 0.5));  // der Fluss faellt mit der Tonhoehe (Kruger u. a. 2006)
    CHECK(flowLs(tr, 50, 0.5) == 0.0);                   // nicht spielbar
    CHECK(flowLs(tr, 58, -1.0) == genau(0.134));          // die Staerke auf 0 … 1
    CHECK(flowLs(tr, 58, 2.0) == genau(0.477));

    // Posaune, Fréour 2013 Fig. 6.12 (mf) und Fig. 6.13 (pp, ff) — je Staerke eigene Punkte
    CHECK(flowAtHz(po, 114.0, 0.0) == genau(0.12));
    CHECK(flowAtHz(po, 114.0, 0.5) == genau(0.320));
    CHECK(flowAtHz(po, 114.0, 1.0) == genau(0.78));
    CHECK(flowAtHz(po, 168.0, 0.0) == genau(0.19));
    CHECK(flowAtHz(po, 170.0, 0.5) == genau(0.345));
    CHECK(flowAtHz(po, 450.0, 1.0) == genau(0.49));
    CHECK(flowAtHz(po, 570.0, 0.5) == genau(0.197));
    // ff bei 570 Hz liegt ausserhalb der Punkte von ff (bis 450) — Neigung der Ausgleichsgeraden
    const double aFf = neigungLnLn({{114.0, 0.78}, {168.0, 0.78}, {228.0, 0.62}, {283.0, 0.61}, {340.0, 0.48}, {450.0, 0.49}});
    CHECK(flowAtHz(po, 570.0, 1.0) == doctest::Approx(0.49 * std::pow(570.0 / 450.0, aFf)).epsilon(1e-12));
    // im Spiel: Taste 46 (B♭2, 116,5 Hz) zwischen 114 und 168 / 170 Hz
    CHECK(flowLs(po, 46, 0.5) > 0.320);
    CHECK(flowLs(po, 46, 0.5) < 0.345);
    CHECK(flowLs(po, 37, 0.5) == 0.0);  // die Luecke 35–40

    // FG1 a: das Alphorn mit dem Gesetz der Posaune, auf seinen Naturtoenen (Taste 42 = 2 · Fis1)
    for (const double f : {92.5, 185.0, 300.0, 740.0, 971.0})
        for (const double e : {0.0, 0.3, 0.5, 1.0}) CHECK(flowAtHz(al, f, e) == flowAtHz(po, f, e));
    CHECK(flowLs(al, 42, 0.5) == flowAtHz(po, 2.0 * 440.0 * std::exp2((30 - 69) / 12.0), 0.5));
    CHECK(flowLs(al, 43, 0.5) == 0.0);  // kein Naturton

    // ohne Gesetz (oder mit einer Staerke ohne Punkt): 0
    BrassPerformance ohne = tr;
    ohne.flow.clear();
    CHECK_FALSE(withFlow(ohne));
    CHECK(flowLs(ohne, 58, 0.5) == 0.0);
    BrassPerformance ohneFf = tr;
    for (FlowPoint& p : ohneFf.flow) p.ff = 0.0;
    CHECK_FALSE(withFlow(ohneFf));
}

TEST_CASE("InstrumentModels 34m-10f-1 Tafel und Auskunft: airFlow in Breath mit Quelle, ausserhalb des Abdrucks, Fluss je Taste und Stufe")
{
    const ParameterTable& t = coreType().table;
    const ParameterSpec* a = findSpec(t, "airFlow");
    REQUIRE(a != nullptr);
    CHECK(a->group == "Breath");
    CHECK(a->art == ValueKind::List);
    CHECK(a->evidenceLevel == EvidenceLevel::Source);
    CHECK_FALSE(a->definesSound);
    CHECK_FALSE(a->inFingerprint);
    CHECK(a->fields.size() == 4);

    // die Quellen je Vorlage (QM1 a)
    for (const auto& [name, quelle] : {std::pair<const char*, const char*>{"trumpet", "freour2010"}, {"trombone", "freour2013"},
                                       {"alphorn", "freour2013"}})
    {
        CAPTURE(name);
        const Values w = valuesOf(vorlage(name));
        const std::vector<std::string>* q = w.sourcesOf("airFlow");
        REQUIRE(q != nullptr);
        CHECK(*q == std::vector<std::string>{quelle});
    }

    // ein anderes Gesetz laesst nichts Gestimmtes veralten
    const Values vorgabe = werteAusBeleg(vorlage("trumpet"));
    Values anders = vorgabe;
    anders.set("airFlow", List{});
    for (const std::string& g : gestimmteNamen()) CHECK(inputsFingerprint(t, anders, g) == inputsFingerprint(t, vorgabe, g));

    // Werte ↔ Spiel: das Gesetz kommt durch
    const BrassPerformance spiel = performanceFrom(vorgabe);
    REQUIRE(spiel.flow.size() == vorlage("trumpet").performance.flow.size());
    CHECK(flowLs(spiel, 74, 0.5) == flowLs(vorlage("trumpet").performance, 74, 0.5));

    // die Auskunft: Staerke wie im Ton — Stufe an der Taste (gestimmt) mal Faktor der Spuren
    REQUIRE(coreType().flowLawFrom);
    const FlowLaw gesetz = coreType().flowLawFrom(vorgabe);
    REQUIRE(gesetz);
    for (const int n : {54, 58, 66, 74, 82})
        for (const double stufe : {0.0, -6.0, -14.0})
            for (const double faktor : {1.0, 0.6, 0.0})
            {
                CAPTURE(n);
                CAPTURE(stufe);
                CAPTURE(faktor);
                // FS1 a: der Pegel (Stufe und Faktor ueber die gestimmten Kurven) gegen die gespielte Dynamik der Taste
                CHECK(gesetz(n, stufe, faktor, 1.0) ==
                      flowLs(spiel, n, flowStrengthAtLevel(spiel, n, levelDbAt(spiel, n, stufe, faktor))));
                // FS1-1 a: der Massstab des Musters teilt den Pegel
                CHECK(gesetz(n, stufe, faktor, 0.5) ==
                      flowLs(spiel, n, flowStrengthAtLevel(spiel, n, levelDbAt(spiel, n, stufe, faktor) / 0.5)));
            }
    CHECK(gesetz(50, 0.0, 1.0, 1.0) == 0.0);
    CHECK(gesetz(58, -14.0, 1.0, 1.0) < gesetz(58, 0.0, 1.0, 1.0));  // leiser blaest weniger Luft
    // ohne Tafel die Staerke des Kerns (wie 34m-10f-1)
    Values ohneTafel = vorgabe;
    ohneTafel.set("dynamicLevels", List{});
    const FlowLaw ohne = coreType().flowLawFrom(ohneTafel);
    REQUIRE(ohne);
    CHECK(ohne(66, -10.0, 0.8, 1.0) == flowLs(spiel, 66, levelAt(spiel, 66, -10.0).strength * 0.8));
    // ohne Gesetz atmet das Instrument nicht
    CHECK_FALSE(coreType().flowLawFrom(anders));
}

TEST_CASE("InstrumentModels 34m-10f-3 FS1 a: der Pegel eines Tons und die Staerke des Flusses aus der gespielten Dynamik")
{
    const ParameterTable& t = coreType().table;
    const ParameterSpec* a = findSpec(t, "dynamicLevels");
    REQUIRE(a != nullptr);
    CHECK(a->group == "Breath");
    CHECK(a->art == ValueKind::List);
    CHECK_FALSE(a->definesSound);
    CHECK_FALSE(a->inFingerprint);

    const BrassPerformance spiel = performanceFrom(werteAusBeleg(vorlage("trumpet")));
    REQUIRE(spiel.dynamicsTable.size() == 29);
    // bei Faktor 1 ist der Pegel genau die Stufe — ueber und unter der Dynamik der Taste
    for (const int n : {54, 58, 66, 74, 82})
        for (const double stufe : {0.0, -3.0, -9.0, -17.5, -30.0})
        {
            CAPTURE(n);
            CAPTURE(stufe);
            CHECK(levelDbAt(spiel, n, stufe, 1.0) == doctest::Approx(stufe).epsilon(1e-9).scale(1.0));
        }
    // ein kleinerer Faktor ist leiser, Faktor 0 hoechstens die Dynamik der Taste unter der Stufe
    CHECK(levelDbAt(spiel, 66, -6.0, 0.5) < -6.0);
    CHECK(levelDbAt(spiel, 66, -6.0, 0.0) < levelDbAt(spiel, 66, -6.0, 0.5));

    // die Staerke des Flusses an der Tafel der Taste 58 (pp −22,7, mf −8,9, ff 0)
    CHECK(flowStrengthAtLevel(spiel, 58, -30.0) == 0.0);
    CHECK(flowStrengthAtLevel(spiel, 58, -22.7) == 0.0);
    CHECK(flowStrengthAtLevel(spiel, 58, -8.9) == doctest::Approx(0.5));
    CHECK(flowStrengthAtLevel(spiel, 58, -15.8) == doctest::Approx(0.25));
    CHECK(flowStrengthAtLevel(spiel, 58, -4.45) == doctest::Approx(0.75));
    CHECK(flowStrengthAtLevel(spiel, 58, 0.0) == 1.0);
    // zwischen zwei Tasten linear, ausserhalb die naechste
    CHECK(flowStrengthAtLevel(spiel, 50, -10.0) == flowStrengthAtLevel(spiel, 54, -10.0));
    // eine mf-Note der Tafel blaest den gemessenen mf-Fluss (die Luecke, die FS1 a schliesst: ueber e nur 27–84 %)
    const FlowLaw g = coreType().flowLawFrom(werteAusBeleg(vorlage("trumpet")));
    REQUIRE(g);
    CHECK(g(58, -8.9, 1.0, 1.0) == doctest::Approx(0.347).epsilon(1e-9));
    CHECK(g(74, -9.0, 1.0, 1.0) == doctest::Approx(0.197).epsilon(1e-9));
    // FS1-1 a: dieselbe Note in einem Stueck mit gestauchter Dynamik (×0,5, −4,45 dB) blaest denselben Fluss
    CHECK(g(58, -4.45, 1.0, 0.5) == doctest::Approx(0.347).epsilon(1e-9));
    // das Alphorn: −21,5 / −9 / 0 dB an jedem Naturton (Annahme)
    const BrassPerformance alphorn = performanceFrom(werteAusBeleg(vorlage("alphorn")));
    REQUIRE(alphorn.dynamicsTable.size() == 17);  // BF2 a
    for (const DynamicsPoint& d : alphorn.dynamicsTable)
    {
        CHECK(d.pp == -21.5);
        CHECK(d.mf == -9.0);
        CHECK(d.ff == 0.0);
    }
}

TEST_CASE("InstrumentModels 34m-10f-5 ST1-1 a: Teilton je Taste aus Grundton und gestimmtem Zug, Streuung nach Bertsch 1998")
{
    const ParameterTable& t = coreType().table;
    // die Tafel: der Grundton in Bore, die Streuung als Liste in Breath — beide gehen nicht in den Ton ein
    const ParameterSpec* grund = findSpec(t, "openPipeFundamental");
    REQUIRE(grund != nullptr);
    CHECK(grund->group == "Bore");
    CHECK_FALSE(grund->definesSound);
    CHECK_FALSE(grund->inFingerprint);
    const ParameterSpec* a = findSpec(t, "intonationSpread");
    REQUIRE(a != nullptr);
    CHECK(a->group == "Breath");
    CHECK(a->art == ValueKind::List);
    CHECK(a->evidenceLevel == EvidenceLevel::Source);
    CHECK_FALSE(a->definesSound);
    CHECK_FALSE(a->inFingerprint);
    CHECK(a->fields.size() == 2);
    CHECK(coreType().info.spreadLine == std::string(kLaneLip));
    for (const std::string name : {"trumpet", "trombone", "alphorn"})
    {
        CAPTURE(name);
        const Values w = valuesOf(vorlage(name));  // q zeigt in w: w muss leben (S282, ein Zeiger in ein temporaeres Werte war rot)
        const std::vector<std::string>* q = w.sourcesOf("intonationSpread");
        REQUIRE(q != nullptr);
        CHECK(*q == std::vector<std::string>{"bertsch1998"});
        const std::vector<SpreadPoint>& s = vorlage(name).performance.spread;
        REQUIRE(s.size() == 5);
        CHECK(s.front().partial == 2);
        CHECK(s.front().cent == 14.0);
        CHECK(s.back().partial == 6);
        CHECK(s.back().cent == 8.3);
    }
    // ein anderer Grundton oder eine andere Streuung laesst nichts Gestimmtes veralten
    const Values trompeteW = werteAusBeleg(vorlage("trumpet"));
    Values anders = trompeteW;
    anders.set("intonationSpread", List{});
    anders.set("openPipeFundamental", 100.0);
    for (const std::string& g : gestimmteNamen()) CHECK(inputsFingerprint(t, anders, g) == inputsFingerprint(t, trompeteW, g));

    // der Teilton je Taste mit der gestimmten Zusatzlaenge (Kipppunkt ST1-1 a: eindeutig, die Posaune bleibt ueberall unter
    // einem halben Teilton Rest)
    const BrassPerformance trompete = performanceFrom(trompeteW);
    const std::map<int, int> trompeteSoll = {{54, 2}, {58, 2}, {59, 3}, {65, 3}, {66, 4}, {70, 4}, {71, 5}, {74, 5}, {75, 6}, {77, 6}, {78, 8}, {82, 8}};
    for (const auto& [n, soll] : trompeteSoll)
    {
        CAPTURE(n);
        CHECK(partialAt(trompete, n) == soll);
    }
    const BrassPerformance posaune = performanceFrom(werteAusBeleg(vorlage("trombone")));
    const std::map<int, int> posauneSoll = {{34, 1}, {41, 2}, {47, 2}, {48, 3}, {53, 3}, {54, 4}, {58, 4}, {59, 5}, {62, 5},
                                            {63, 6}, {65, 6}, {66, 7}, {68, 7}, {69, 8}, {70, 8}, {71, 9}, {72, 9}, {73, 10}, {74, 10}};
    for (const auto& [n, soll] : posauneSoll)
    {
        CAPTURE(n);
        CHECK(partialAt(posaune, n) == soll);
    }
    // das Alphorn: der Naturton der Taste
    const BrassPerformance& alphorn = vorlage("alphorn").performance;
    for (const Key& taste : alphorn.keys) CHECK(partialAt(alphorn, taste.note) == taste.naturalTone);
    // nicht spielbar oder ohne Grundton: unbekannt
    CHECK(partialAt(posaune, 38) == 0);
    BrassPerformance ohneGrund = trompete;
    ohneGrund.tubeFundamentalHz = 0.0;
    CHECK(partialAt(ohneGrund, 66) == 0);
    CHECK(spreadCent(ohneGrund, 66) == 0.0);

    // die Streuung nach dem Teilton: 2 → 14,0 · 3 → 9,9 · 4 → 7,4 · 5 → 6,7 · 6 → 8,3 Cent; ueber 6 wie 6, Teilton 1 wie 2
    CHECK(spreadCent(trompete, 56) == 14.0);
    CHECK(spreadCent(trompete, 62) == 9.9);
    CHECK(spreadCent(trompete, 68) == 7.4);
    CHECK(spreadCent(trompete, 72) == 6.7);
    CHECK(spreadCent(trompete, 76) == 8.3);
    CHECK(spreadCent(trompete, 80) == 8.3);
    CHECK(spreadCent(posaune, 34) == 14.0);
    CHECK(spreadCent(posaune, 74) == 8.3);
    CHECK(spreadCent(posaune, 38) == 0.0);
    CHECK(spreadCent(alphorn, 42) == 14.0);  // Naturton 2
    CHECK(spreadCent(alphorn, 54) == 7.4);   // Naturton 4
    CHECK(spreadCent(alphorn, 80) == 8.3);   // Naturton 18
    // Luecke in der Tafel: linear zwischen den Nachbarn
    BrassPerformance luecke = trompete;
    luecke.spread = {{2, 14.0}, {6, 6.0}};
    CHECK(spreadCent(luecke, 66) == doctest::Approx(10.0));  // Teilton 4

    // ST1-2 a: die SD auf der Lippe ist die Streuung durch den Betrag des gestimmten Anteils, hoechstens 50 Cent; ohne Stimmung
    // gleich der Streuung
    BrassPerformance anteil = trompete;
    anteil.lipSharePerNote = Curve{};
    CHECK(spreadOnLip(anteil, 66) == spreadCent(anteil, 66));
    anteil.lipSharePerNote.points = {{54, 0.5}, {66, 0.5}, {72, -0.25}, {80, 0.05}};
    CHECK(spreadOnLip(anteil, 66) == doctest::Approx(2.0 * 7.4));
    CHECK(spreadOnLip(anteil, 72) == doctest::Approx(4.0 * 6.7));
    CHECK(spreadOnLip(anteil, 80) == kSpreadLipMaxCent);
    CHECK(spreadOnLip(anteil, 38) == 0.0);
    // der gestimmte Anteil liegt im Beleg fuer jede spielbare Taste
    REQUIRE_FALSE(trompete.lipSharePerNote.points.empty());
    CHECK(trompete.lipSharePerNote.points.size() == trompete.keys.size());

    // die Auskunft des Kerns: dasselbe Gesetz aus den Werten (die SD auf der Lippe); ohne Tafel keines
    REQUIRE(coreType().spreadLawFrom);
    const SpreadLaw g = coreType().spreadLawFrom(trompeteW);
    REQUIRE(g);
    for (int n = 50; n <= 85; ++n) CHECK(g(n) == spreadOnLip(trompete, n));
    CHECK_FALSE(coreType().spreadLawFrom(anders));
}

// --- 34m-10g (LB1-1 a, S286): die zweite Schwingung der Lippe (Cullen u. a. 2000) ---------------------------------------

TEST_CASE("InstrumentModels 34m-10g Kern lipReed: die zweite Schwingung der Lippe — ohne Staerke Bit fuer Bit, mit ihr spielt die Lippe unter die Resonanz")
{
    // Herleitung docs/modellierung/lippe-rohr/2026-12-18_S286_herleitung_lippe_biegung.md: mit einer Schwingung nach aussen
    // bleibt der Ton ueber der Spitze der Impedanz; mit der zweiten (nach innen, 18 % hoeher) geht er stetig hindurch.
    // Seit Rechenfassung 4 traegt die Vorlage die zweite Schwingung; `s` ist dieselbe Posaune ohne sie.
    const BrassPerformance zwei = performanceFrom(werteAusBeleg(vorlage("trombone")));
    BrassPerformance s = zwei;
    s.lipTransverseStrength = 0.0;
    const int note = 58;
    const double ziel = targetToneHz(s, note);
    const auto ton = [&](const BrassPerformance& spiel, double lippeCent, double staerke = 0.5) {
        BrassStroke a;
        a.chain = {{0.0, note, ziel}};
        a.expression = staerke;
        a.holdS = 4.0;
        a.rate = kRate;
        a.lipCent = lippeCent;
        BrassInner innen;
        innen.rememberCup = true;
        std::vector<float> t;
        computeBrassTone(spiel, a, t, static_cast<std::int64_t>(3.0 * kRate), &innen);
        return std::pair{t, lumi::measure::measureRun(innen, 3.0, blowingPressure(spiel, note, staerke))};
    };
    // die Staerke 0 aendert nichts, was immer Verhaeltnis und Guete sagen
    BrassPerformance ohne = s;
    ohne.lipTransverseRatio = 1.3;
    ohne.lipTransverseQFactor = 5.0;
    ohne.lipTransverseAtHz = 0.0;
    CHECK(ton(s, 0.0).first == ton(ohne, 0.0).first);
    CHECK(ton(s, -150.0).first == ton(ohne, -150.0).first);
    // die Spitze der Bohrung unter dem Ton
    const lumi::measure::AdmittanceGrid raster =
        lumi::measure::gridFrom([&](double f) { return impedanceInCore(s, valueAtNote(s.slidePerNote, note, Scale::Linear), f); }, 15.0, 600.0, 0.1);
    double spitze = 0.0;
    for (const lumi::measure::ImpedancePeak& sp : lumi::measure::peaksFrom(raster))
        if (sp.hz < ziel) spitze = sp.hz;
    REQUIRE(spitze > 0.0);
    // mit einer Schwingung: wo immer der Ton steht, liegt er ueber einer Spitze hoechstens einen Halbton darunter — unter dieser
    // Spitze spielt sie nicht (Versatz der Lippe −400 … +100 Cent, Fortissimo)
    std::vector<double> versatz;
    for (double c = -400.0; c <= 100.0; c += 25.0) versatz.push_back(c);
    std::vector<lumi::measure::BrassRun> eine(versatz.size());
    parallelJe(versatz.size(), [&](std::size_t i) { eine[i] = ton(s, versatz[i], 1.0).second; });
    int stehend = 0;
    for (std::size_t i = 0; i < versatz.size(); ++i)
    {
        if (eine[i].hz <= 0.0 || !eine[i].isSteady || cent(eine[i].hz, spitze) < -250.0) continue;  // kein Ton oder das Register darunter
        ++stehend;
        CAPTURE(versatz[i]);
        CHECK(eine[i].hz > spitze);
    }
    MESSAGE("eine Schwingung: " << stehend << " von " << versatz.size() << " Versaetzen mit stehendem Ton im Register");
    CHECK(stehend > 0);
    // mit der zweiten (Cullen Tab. B, NG1 a): der Versatz traegt den Ton unter die Spitze, und er steht
    const lumi::measure::BrassRun unten = ton(zwei, -300.0).second;
    REQUIRE(unten.hz > 0.0);
    CHECK(unten.isSteady);
    CHECK(cent(unten.hz, spitze) < -40.0);
    // die Analyse kennt die zweite Schwingung: an einer Lippe 300 Cent unter der gestimmten liegt der Ton an der Schwelle
    // unter der Spitze (mit einer Schwingung darueber)
    const double fl = ziel * valueAtNote(s.lipPerNote, note, Scale::Linear) * std::exp2(-300.0 / 1200.0);
    const lumi::measure::Threshold a1 = lumi::measure::thresholdAt(raster, lumi::measure::lipFrom(s), fl);
    const lumi::measure::Threshold a2 = lumi::measure::thresholdAt(raster, lumi::measure::lipFrom(zwei), fl);
    REQUIRE(a1.pressurePa > 0.0);
    REQUIRE(a2.pressurePa > 0.0);
    CHECK(a1.hz > spitze);
    CHECK(a2.hz < spitze);
}

// --- 34m-10g-2a (LF1 a, LF2 a, S287): die Luft je Instrument ----------------------------------------------------------

TEST_CASE("InstrumentModels 34m-10g-2a LF1 a: die Luft des Instruments — 26,85 Grad in allen Vorlagen, waermere Luft hebt jede Resonanz um das Verhaeltnis von c")
{
    // die Werte nach Benade / Keefe bei 26,85 °C (Harrison-Harsley 2018 Tab. 2.4) und nahe 20 °C an den Lehrbuchwerten
    const Air warm = airAt(26.85);
    CHECK(warm.speedOfSound == doctest::Approx(347.23));
    CHECK(warm.density == doctest::Approx(1.1769));
    CHECK(warm.viscosity == doctest::Approx(1.846e-5));
    CHECK(warm.gamma == doctest::Approx(1.4017));
    CHECK(warm.prandtl == doctest::Approx(0.8410 * 0.8410));
    const Air kalt = airAt(20.0);
    CHECK(kalt.speedOfSound == doctest::Approx(Air{}.speedOfSound).epsilon(0.001));
    CHECK(kalt.density == doctest::Approx(Air{}.density).epsilon(0.001));
    // die Vorlagen tragen die Luft der gespielten Bohrung (Rechenfassung 4)
    for (const char* name : {"trombone", "trumpet", "alphorn"}) CHECK(vorlage(name).performance.air().speedOfSound == warm.speedOfSound);
    // waermere Luft: die Resonanzen der Bohrung und die Impedanz, die die Lippe im Kern sieht, steigen um c(T) / c
    const double erwartet = cent(warm.speedOfSound, kalt.speedOfSound);
    CHECK(erwartet == doctest::Approx(19.8).epsilon(0.01));
    for (const char* name : {"trumpet", "alphorn"})
    {
        const BrassPerformance& w = vorlage(name).performance;
        BrassPerformance s = w;
        s.airC = 20.0;
        prepare(s);
        const std::vector<double> a = registerPeaks(s, 0.0, 800.0), b = registerPeaks(w, 0.0, 800.0);
        REQUIRE(a.size() >= 6);
        REQUIRE(b.size() >= 6);
        for (std::size_t i = 1; i < 6; ++i) CHECK(cent(b[i], a[i]) == doctest::Approx(erwartet).epsilon(0.05));
        const auto spitzeImKern = [](const BrassPerformance& x, double umHz) {
            double best = 0.0, bestHz = 0.0;
            for (double f = umHz * 0.94; f <= umHz * 1.06; f += 0.05)
                if (const double z = std::abs(impedanceInCore(x, 0.0, f)); z > best) best = z, bestHz = f;
            return bestHz;
        };
        const double kalteSpitze = spitzeImKern(s, a[3]);
        const double warmeSpitze = spitzeImKern(w, b[3]);
        CHECK(cent(warmeSpitze, kalteSpitze) == doctest::Approx(erwartet).epsilon(0.1));
    }
    // LF2 a: Stimmzug und Kegel 1 als Argument; die Vorgaben geben die Bohrung wie bisher
    CHECK(trumpetSmithWatkins().cylinderLengthM == trumpetSmithWatkins(kTrumpetTuningSlideM).cylinderLengthM);
    CHECK(kTrumpetTuningSlideM == 0.021);
    CHECK(trumpetSmithWatkins(0.0581).cylinderLengthM == doctest::Approx(trumpetSmithWatkins().cylinderLengthM + 0.0371));
    CHECK(length(alphorn(0.750)) == doctest::Approx(length(alphorn()) - (kAlphornCone1M - 0.750)));
    // das Alphorn in der Spanne der Hersteller ohne Mundstueck (LF2 a: 3,40–3,47 m)
    const double ohneMundstueck = length(alphorn()) - vorlage("alphorn").performance.mouthpieceM;
    CHECK(ohneMundstueck >= 3.3995);
    CHECK(ohneMundstueck <= 3.47);
}

/// Proben 34m-10g-2d (S292) fuer beide Messfaelle: LUMIVIZ_34M10G_RUNDUNG=<p>, LUMIVIZ_34M10G_ZUGREGEL=<Anteil>,<Cent>,
/// LUMIVIZ_34M10G_STIMMDECKEL=<Pa>; ohne sie bleibt das Spiel, wie es ist. Gibt den Text fuer den Kopf der Messung.
static std::string stimmProbe(BrassPerformance& s)
{
    const auto text = [](const char* name) {
        const char* t = std::getenv(name);
        return std::string(t ? t : "");
    };
    std::string aus;
    if (const std::string t = text("LUMIVIZ_34M10G_RUNDUNG"); !t.empty()) s.lipTransverseRounding = std::atof(t.c_str()), aus += ", Rundung p " + t;
    if (const std::string t = text("LUMIVIZ_34M10G_ZUGREGEL"); t.find(',') != std::string::npos)
    {
        s.slideExtra = std::atof(t.c_str());
        s.slidePositionCent = std::atof(t.substr(t.find(',') + 1).c_str());
        aus += ", Zugregel " + t;
    }
    if (const std::string t = text("LUMIVIZ_34M10G_STIMMDECKEL"); !t.empty()) s.pressureMaxPa = std::atof(t.c_str()), aus += ", Stimmer mit Deckel " + t + " Pa";
    return aus;
}

TEST_CASE("InstrumentModels 34m-10g Messfall: die zweite Schwingung gestimmt gegen die Zielgroessen (LUMIVIZ_34M10G_MESSUNG=<datei.md>)")
{
    const char* ziel = std::getenv("LUMIVIZ_34M10G_MESSUNG");
    if (!ziel || !*ziel)
    {
        MESSAGE("LUMIVIZ_34M10G_MESSUNG=<datei.md> nicht gesetzt — nichts gemessen (LUMIVIZ_34M10G_QUER=<a2>,<f2/f1>,<Q2/Q1>; "
                "LUMIVIZ_34M10G_NUR=trombone,trumpet,alphorn; LUMIVIZ_34M10G_TASTEN=46,58,…)");
        return;
    }
    const auto liste = [](const char* text) {
        std::vector<double> r;
        if (!text) return r;
        std::istringstream z(text);
        std::string t;
        while (std::getline(z, t, ',')) r.push_back(std::atof(t.c_str()));
        return r;
    };
    std::vector<double> quer = liste(std::getenv("LUMIVIZ_34M10G_QUER"));
    if (quer.size() != 3) quer = {1.1, 1.18, 1.2};
    const char* nurText = std::getenv("LUMIVIZ_34M10G_NUR");
    const std::string nur = nurText ? nurText : "";
    std::vector<int> tasten;
    for (const double x : liste(std::getenv("LUMIVIZ_34M10G_TASTEN"))) tasten.push_back(static_cast<int>(x));
    std::ofstream md(ziel);
    REQUIRE(md.good());
    md << "# 34m-10g Messfall: die zweite Schwingung der Lippe gestimmt (LUMIVIZ_34M10G_MESSUNG)\n\n"
       << "Staerke a2 = " << quer[0] << ", f2/f1 = " << quer[1] << ", Q2 = " << quer[2] << " · Q (0 = eine Schwingung wie bisher). "
       << "Gestimmt mit `blechStimmung` aus der Vorlage; danach je Taste ueber `rechneBlechTon`: die Reichweite der Linie *lip* im mf "
          "(statisch je 25 Cent von −400 bis +250, Ton steht; Ende am Abriss oder an einem Sprung ueber 60 Cent), die Steigung um 0 "
          "(±10 Cent), die Energie neben den Teiltoenen (34m-K1) bei pp / mf / ff.\n";
    const char* st[3] = {"pp", "mf", "ff"};
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        if (!nur.empty() && nur.find(name) == std::string::npos) continue;
        BrassPerformance s = vorlage(name).performance;
        s.lipTransverseStrength = quer[0];
        s.lipTransverseRatio = quer[1];
        // Probe: Masse und Guete der ersten Schwingung (LUMIVIZ_34M10G_LIPPE=<µ kg/m²>,<Q>[,<bei Hz>,<Exponent>]; 0 = die der
        // Vorlage; mit vier Werten die Masse als Gesetz µ · (f_L / bei)^Exponent, 34m-10g-2b)
        if (const std::vector<double> lippe = liste(std::getenv("LUMIVIZ_34M10G_LIPPE")); lippe.size() == 2 || lippe.size() == 4)
        {
            if (lippe[0] > 0.0) s.lipMassPerArea = lippe[0];
            if (lippe[1] > 0.0) s.lipQFactor = lippe[1];
            if (lippe.size() == 4) s.lipMassAtHz = lippe[2], s.lipMassExponent = lippe[3];
        }
        // Probe: der Ruhespalt als Gesetz (LUMIVIZ_34M10G_SPALT=<H m>,<bei Hz>,<Exponent>; 34m-10g-2b)
        if (const std::vector<double> spalt = liste(std::getenv("LUMIVIZ_34M10G_SPALT")); spalt.size() == 3)
            s.lipGapM = spalt[0], s.lipGapAtHz = spalt[1], s.lipGapExponent = spalt[2];
        s.lipTransverseQFactor = quer[2] * s.lipQFactor;
        // Probe 34m-10g-2e (S291): a2 als Gesetz ueber der Lippenfrequenz (LUMIVIZ_34M10G_QUERGESETZ=<bei Hz>,<Exponent>,<hoechstens>)
        if (const std::vector<double> gesetz = liste(std::getenv("LUMIVIZ_34M10G_QUERGESETZ")); gesetz.size() == 3)
        {
            s.lipTransverseAtHz = gesetz[0], s.lipTransverseExponent = gesetz[1], s.lipTransverseMax = gesetz[2];
            md << "\na2 als Gesetz: a2 · (f_L / " << gesetz[0] << " Hz)^" << gesetz[1] << ", hoechstens " << gesetz[2] << "\n";
        }
        if (const std::string probe = stimmProbe(s); !probe.empty()) md << "\nStimmer 34m-10g-2d" << probe << "\n";
        md << "\nLippe: µ " << s.lipMassPerArea << " kg/m² (bei " << s.lipMassAtHz << " Hz, Exponent " << s.lipMassExponent << "), Q "
           << s.lipQFactor << ", Q2 " << s.lipTransverseQFactor << ", Ruhespalt " << s.lipGapM * 1e3 << " mm bei " << s.lipGapAtHz
           << " Hz, Exponent " << s.lipGapExponent << "\n";
        // Probe 34m-10g-2a (S287): der Stimmzug und die Luft in der gespielten Bohrung; ohne die Variablen rechnet nichts anders.
        // LUMIVIZ_34M10G_STIMMZUG=<m>: an der Trompete die Laenge des Stimmzugs (Vorgabe 0,0581 m, LR22 a), am Alphorn die
        // Laenge von Kegel 1 (Vorgabe kAlphornKegel1M, LR11-2 a); die Posaune stimmt der Zug.
        // LUMIVIZ_34M10G_LUFT=<°C>: die Luft des Instruments (LF1 a: `BlechSpiel::luftC`), die Ventile mit ihr.
        // Mit LUMIVIZ_34M10G_LUFT_ALS_LAENGE=1 wie in der Herleitung S287 vor dem Bau: waermere Luft als gleichwertig
        // kuerzere Bohrung — alle Laengen mal √(293,15 K / T), die Radien bleiben (ohne ρ·c −1,2 %, Wandverluste +2 %).
        const std::vector<double> stimmzug = liste(std::getenv("LUMIVIZ_34M10G_STIMMZUG"));
        const std::vector<double> luftC = liste(std::getenv("LUMIVIZ_34M10G_LUFT"));
        if (stimmzug.size() == 1 || luftC.size() == 1)
        {
            if (stimmzug.size() == 1 && name == "trumpet") s.bore.cylinderLengthM += stimmzug[0] - kTrumpetTuningSlideM;
            if (stimmzug.size() == 1 && name == "alphorn") s.bore.input = alphorn(stimmzug[0]);
            const char* alsLaengeText = std::getenv("LUMIVIZ_34M10G_LUFT_ALS_LAENGE");
            const bool alsLaenge = alsLaengeText && *alsLaengeText == '1';
            double k = 1.0;
            if (luftC.size() == 1 && alsLaenge)
            {
                k = std::sqrt(293.15 / (273.15 + luftC[0]));
                for (Section& x : s.bore.input.sections) x.lengthM *= k;
                for (Section& x : s.bore.rest.sections) x.lengthM *= k;
                s.bore.cylinderLengthM *= k;
                s.mouthpieceM *= k;
                s.slideMaxM *= k;
                for (double& v : s.valveM) v *= k;
            }
            else if (luftC.size() == 1)
            {
                const double vorher = s.air().speedOfSound;
                s.airC = luftC[0];
                for (double& v : s.valveM) v *= s.air().speedOfSound / vorher;
            }
            prepare(s);
            md << "Probe: Stimmzug " << (stimmzug.size() == 1 ? stimmzug[0] : -1.0) << " m (−1 = Vorgabe), Luft "
               << (luftC.size() == 1 ? luftC[0] : 20.0) << " °C " << (alsLaenge ? "als Laengen mal " : "als Luft des Instruments, c = ")
               << (alsLaenge ? k : s.air().speedOfSound) << "\n";
        }
        // Probe: nur die Lage der Resonanzen der Bohrung zum Zielton je Taste (LUMIVIZ_34M10G_NURSPITZEN=1; ohne Stimmen)
        if (const char* nurSpitzen = std::getenv("LUMIVIZ_34M10G_NURSPITZEN"); nurSpitzen && *nurSpitzen == '1')
        {
            md << "\n## " << name << " — Resonanzen der Bohrung zum Zielton\n\n| Taste | Ziel Hz | Griff / Naturton | Nr. | Spitze Hz | Cent zum Ziel |\n|---|---|---|---|---|---|\n";
            for (const Key& t : s.keys)
            {
                double zusatz = 0.0;
                for (std::size_t k = 0; k < s.valveM.size(); ++k)
                    if (t.grip >= 0 && (t.grip & (1 << k))) zusatz += s.valveM[k];
                const double hz = targetToneHz(s, t.note);
                const std::vector<double> spitzen = registerPeaks(s, zusatz, 1.5 * hz);
                std::size_t nah = 0;
                for (std::size_t i = 1; i < spitzen.size(); ++i)
                    if (std::abs(cent(spitzen[i], hz)) < std::abs(cent(spitzen[nah], hz))) nah = i;
                char z[200];
                std::snprintf(z, sizeof z, "| %d | %.2f | %d | %zu | %.2f | %+.1f |\n", t.note, hz, t.naturalTone > 0 ? t.naturalTone : t.grip, nah + 1,
                              spitzen.empty() ? 0.0 : spitzen[nah], spitzen.empty() ? 0.0 : cent(spitzen[nah], hz));
                md << z;
            }
            md.flush();
            continue;
        }
        const bool modal = s.resonator == Resonator::Modal;
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<lumi::measure::BrassKeyReport> bericht;
        const lumi::measure::BrassTuning g = lumi::measure::brassTuning(s, tasten, &bericht);
        const double sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        s.lipPerNote = g.lip;
        s.lipPerNoteSoft = g.lipSoft;
        s.lipPerNoteLoud = g.lipLoud;
        s.slidePerNote = g.tension;
        s.thresholdPerNote = g.threshold;
        s.endPerNote = g.end;
        s.openingPerNote = g.opening;
        s.openingPerNoteSoft = g.openingSoft;
        s.openingPerNoteLoud = g.openingLoud;
        s.tailPerNote = g.tail;
        // --- die Reichweite der Linie lip, die Steigung, die Periodizitaet
        struct Lage
        {
            int note = 0;
            double spitzeCent = 0.0, ton0 = 0.0, ab = 0.0, auf = 0.0, abBei = 0.0, aufBei = 0.0, steigAb = 0.0, steigAuf = 0.0;
            bool ton = false;
            std::array<double, 3> neben = {100.0, 100.0, 100.0};
        };
        std::vector<Lage> lagen(bericht.size());
        std::vector<double> versatz;
        for (double c = -400.0; c <= 250.0 + 1e-9; c += 25.0) versatz.push_back(c);
        const auto spiele = [&](int note, double e, double lippeCent) {
            const double hz = targetToneHz(s, note);
            const double dauer = modal ? 12.0 : (hz < 300.0 ? 6.0 : 4.0);
            BrassStroke a;
            a.chain = {{0.0, note, hz}};
            a.expression = e;
            a.holdS = dauer + 1.0;
            a.rate = kRate;
            a.lipCent = lippeCent;
            BrassInner innen;
            innen.rememberCup = true;
            std::vector<float> t;
            computeBrassTone(s, a, t, static_cast<std::int64_t>(dauer * kRate), &innen);
            const lumi::measure::BrassRun l = lumi::measure::measureRun(innen, dauer, blowingPressure(s, note, e));
            return l.hz > 0.0 && l.strokeRel > 0.3 ? cent(l.hz, hz) : 1e9;
        };
        for (std::size_t i = 0; i < bericht.size(); ++i) lagen[i].note = bericht[i].note;
        std::vector<std::vector<double>> toene(bericht.size(), std::vector<double>(versatz.size(), 1e9));
        parallelJe(bericht.size() * versatz.size(), [&](std::size_t k) {
            const std::size_t i = k / versatz.size(), j = k % versatz.size();
            if (bericht[i].strength[1].isSteady) toene[i][j] = spiele(bericht[i].note, 0.5, versatz[j]);
        });
        parallelJe(bericht.size(), [&](std::size_t i) {
            Lage& l = lagen[i];
            const lumi::measure::BrassKeyReport& r = bericht[i];
            if (!r.strength[1].isSteady) return;
            const double hz = r.targetHz;
            const lumi::measure::AdmittanceGrid raster =
                lumi::measure::gridFrom([&](double f) { return impedanceInCore(s, r.extraM, f); }, 15.0, 1.3 * hz, 0.1);
            double spitze = 0.0;
            for (const lumi::measure::ImpedancePeak& sp : lumi::measure::peaksFrom(raster))
                if (sp.hz < hz * std::exp2(100.0 / 1200.0) && (spitze == 0.0 || std::abs(cent(sp.hz, hz)) < std::abs(cent(spitze, hz)))) spitze = sp.hz;
            l.spitzeCent = spitze > 0.0 ? cent(spitze, hz) : 0.0;
            const std::size_t null = static_cast<std::size_t>(std::find(versatz.begin(), versatz.end(), 0.0) - versatz.begin());
            l.ton = toene[i][null] < 1e8;
            if (!l.ton) return;
            l.ton0 = toene[i][null];
            double letzter = l.ton0;
            l.ab = l.auf = l.ton0;
            for (std::size_t j = null; j-- > 0;)
            {
                if (toene[i][j] > 1e8 || std::abs(toene[i][j] - letzter) > 60.0) break;
                letzter = l.ab = toene[i][j];
                l.abBei = versatz[j];
            }
            letzter = l.ton0;
            for (std::size_t j = null + 1; j < versatz.size(); ++j)
            {
                if (toene[i][j] > 1e8 || std::abs(toene[i][j] - letzter) > 60.0) break;
                letzter = l.auf = toene[i][j];
                l.aufBei = versatz[j];
            }
            const double u = spiele(r.note, 0.5, -10.0), o = spiele(r.note, 0.5, 10.0);
            l.steigAb = u < 1e8 ? (l.ton0 - u) / 10.0 : 0.0;
            l.steigAuf = o < 1e8 ? (o - l.ton0) / 10.0 : 0.0;
            for (std::size_t k = 0; k < 3; ++k)
                if (r.strength[k].isSteady) l.neben[k] = nebenDb(s, r.note, k);
        });
        // --- der Bericht
        md << "\n## " << name << "\n\nGestimmt in " << sekunden << " s auf " << kPoolMax << " Threads.\n\n"
           << "| Taste | Reg. | Zusatz m | Spitze Cent | S Pa | pp / mf / ff Cent | pp / mf / ff dB(A) | halb s pp / mf / ff | lip ab (bei) | lip auf (bei) | "
              "Steigung ab / auf | neben dB pp / mf / ff |\n|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        std::array<int, 3> traegt = {0, 0, 0};
        std::array<double, 3> lo = {1e9, 1e9, 1e9}, hi = {-1e9, -1e9, -1e9};
        std::array<std::string, 3> nicht;
        std::vector<double> abAlle, aufAlle;
        int nebenUeber = 0;
        std::string nebenWo;
        char z[400];
        for (std::size_t i = 0; i < bericht.size(); ++i)
        {
            const lumi::measure::BrassKeyReport& r = bericht[i];
            const Lage& l = lagen[i];
            const auto c3 = [&](auto wert) {
                std::string t;
                for (std::size_t k = 0; k < 3; ++k)
                {
                    char w[32];
                    if (r.strength[k].isSteady)
                        std::snprintf(w, sizeof w, "%+.1f", wert(r.strength[k]));
                    else
                        std::snprintf(w, sizeof w, "–");
                    t += (k ? " / " : "") + std::string(w);
                }
                return t;
            };
            std::snprintf(z, sizeof z, "| %d | %d | %.4f | %+.0f | %.0f%s | ", r.note, r.peak, r.extraM, l.spitzeCent, r.thresholdPa, r.placeOnTone ? "" : "*");
            md << z << c3([](const lumi::measure::BrassStrengthReport& b) { return b.cent; }) << " | "
               << c3([](const lumi::measure::BrassStrengthReport& b) { return b.levelDbA; }) << " | "
               << c3([](const lumi::measure::BrassStrengthReport& b) { return b.halfS; }) << " | ";
            if (l.ton)
            {
                std::snprintf(z, sizeof z, "%+.0f (%+.0f) | %+.0f (%+.0f) | %.2f / %.2f | %.0f / %.0f / %.0f |\n", l.ab - l.ton0, l.abBei, l.auf - l.ton0,
                              l.aufBei, l.steigAb, l.steigAuf, l.neben[0], l.neben[1], l.neben[2]);
                abAlle.push_back(l.ab - l.ton0);
                aufAlle.push_back(l.auf - l.ton0);
            }
            else
                std::snprintf(z, sizeof z, "– | – | – | – |\n");
            md << z;
            for (std::size_t k = 0; k < 3; ++k)
            {
                if (r.strength[k].isSteady && std::abs(r.strength[k].cent) <= 10.0)
                {
                    ++traegt[k];
                    lo[k] = std::min(lo[k], r.strength[k].levelDbA);
                    hi[k] = std::max(hi[k], r.strength[k].levelDbA);
                }
                else
                    nicht[k] += " " + std::to_string(r.note);
                if (l.neben[k] < 99.0 && l.neben[k] > kPeriodischDb)
                {
                    ++nebenUeber;
                    nebenWo += " " + std::to_string(r.note) + st[k];
                }
            }
            md.flush();
        }
        md << "\n";
        for (std::size_t k = 0; k < 3; ++k)
        {
            md << "- " << st[k] << ": " << traegt[k] << " von " << bericht.size() << " Tasten auf ±10 Cent; nicht:" << (nicht[k].empty() ? " –" : nicht[k])
               << "; Pegel ueber die tragenden " << hi[k] - lo[k] << " dB(A)\n";
            MESSAGE(name << " " << st[k] << ": " << traegt[k] << " / " << bericht.size() << " auf ±10 Cent, nicht:" << nicht[k] << ", Pegel " << hi[k] - lo[k]
                         << " dB(A)");
        }
        const auto median = [](std::vector<double> v) {
            if (v.empty()) return 0.0;
            std::sort(v.begin(), v.end());
            return v[v.size() / 2];
        };
        std::sort(abAlle.begin(), abAlle.end());
        std::sort(aufAlle.begin(), aufAlle.end());
        if (!abAlle.empty())
        {
            std::snprintf(z, sizeof z, "- lip im mf: ab Median %.0f (%.0f … %.0f), auf Median %.0f (%.0f … %.0f) Cent\n", median(abAlle), abAlle.front(),
                          abAlle.back(), median(aufAlle), aufAlle.front(), aufAlle.back());
            md << z;
            MESSAGE(name << " " << z);
        }
        md << "- neben den Teiltoenen ueber −40 dB: " << nebenUeber << " Faelle:" << (nebenWo.empty() ? " –" : nebenWo) << "\n";
        // 34m-10g-2a (S287): der Ton im Tal der Schwelle je Taste (Cent zum Ziel) — daran wird der Stimmzug gestellt (wie LR22 a)
        md << "- Ton im Tal der Schwelle (Taste: Cent zum Ziel):";
        for (const lumi::measure::BrassKeyReport& r : bericht)
        {
            std::snprintf(z, sizeof z, " %d: %+.1f;", r.note, r.valleyCent);
            md << z;
        }
        md << "\n";
        md << "\nDer Ton im mf je Versatz der Linie *lip* (Cent zum Ziel; – = kein Ton):\n\n| Taste |";
        for (const double c : versatz) md << " " << c << " |";
        md << "\n|---|";
        for (std::size_t j = 0; j < versatz.size(); ++j) md << "---|";
        md << "\n";
        for (std::size_t i = 0; i < bericht.size(); ++i)
        {
            md << "| " << bericht[i].note << " |";
            for (std::size_t j = 0; j < versatz.size(); ++j)
            {
                if (toene[i][j] > 1e8)
                    md << " – |";
                else
                {
                    std::snprintf(z, sizeof z, " %+.0f |", toene[i][j]);
                    md << z;
                }
            }
            md << "\n";
        }
        MESSAGE(name << ": gestimmt in " << sekunden << " s, neben ueber -40 dB: " << nebenUeber << nebenWo);
        md.flush();
    }
    MESSAGE("geschrieben: " << std::string(ziel));
}

// --- 34m-10g-2b (S288): Lippenwerte beider Schwingungen gegen die gemessenen Schwellen -----------------------------------

TEST_CASE("InstrumentModels 34m-10g-2b Messfall: Lippensaetze an der Schwelle der Analyse gegen die Messung (LUMIVIZ_34M10G2B_SAETZE=<datei>)")
{
    // Je Zeile der Datei ein Satz: name instrument mu muExp Q a2 a2Exp r q2 H Hbei Hexp b
    //   mu(f) = mu · (f/Hbei)^muExp kg/m², a2(f) = a2 · (f/Hbei)^a2Exp, H(f) = H · (f/Hbei)^Hexp m, Q2 = q2 · Q, b in m
    // An der Bohrung der Entscheide LF1 a / LF2 a (Luft 26,85 °C, Trompete Stimmzug 21 mm); Posaune in erster Lage mit
    // LUMIVIZ_34M10G2B_ZUSATZ=<m> (Vorgabe 0,036: der Stimmzug 18 mm ausgezogen wie bei Boutin u. a. 2020).
    // Je Naturton der Messung: die Lippenfrequenz, bei der der Ton an der Schwelle auf dem gespielten Ton liegt, dort die
    // Schwelle S gegen die Messung, der Ruhespalt, der Abstand des Tons zur Resonanz, und der Bereich des Tons, in dem die
    // Schwelle unter 2,06 · S bleibt (der Blasdruck im mf nach LR14 a) — die Reichweite der Lippe nach der linearen Analyse.
    const char* datei = std::getenv("LUMIVIZ_34M10G2B_SAETZE");
    const char* ziel = std::getenv("LUMIVIZ_34M10G2B_MESSUNG");
    if (!datei || !*datei || !ziel || !*ziel)
    {
        MESSAGE("LUMIVIZ_34M10G2B_SAETZE=<datei> und LUMIVIZ_34M10G2B_MESSUNG=<datei.md> nicht gesetzt — nichts gemessen");
        return;
    }
    struct Messpunkt
    {
        int naturton;
        double hz, pa;
    };
    // Gilbert, Leblanc & Vergez 2018 Abb. 4, Tenorposaune (Recherche S249 §10): gespielt Hz, mittlerer Munddruck im piano
    const std::vector<Messpunkt> posaune = {{2, 116.5, 944}, {3, 173.8, 1372}, {4, 232.7, 1779}, {5, 293.9, 2333},
                                            {6, 347.8, 2888}, {7, 414.7, 3916}, {8, 465.2, 5109}};
    // Doc, Vergez & Hannebicq 2023 Tab. I, Trompete, Register 2–6 (Herleitung S250 §3.2)
    const std::vector<Messpunkt> trompete = {{2, 233.08, 1047}, {3, 349.23, 1788}, {4, 466.16, 2477}, {5, 587.33, 3158}, {6, 698.46, 4109}};
    // Alphorn: nichts gemessen — die Naturtoene 2, 4, 6, 8, 12, 16 ohne Ziel
    const std::vector<Messpunkt> alphornTon = {{2, 92.50, 0}, {4, 185.0, 0}, {6, 277.5, 0}, {8, 370.0, 0}, {12, 555.0, 0}, {16, 740.0, 0}};
    const char* zusatzText = std::getenv("LUMIVIZ_34M10G2B_ZUSATZ");
    const double zusatzPosaune = zusatzText && *zusatzText ? std::atof(zusatzText) : 0.036;
    std::map<std::string, BrassPerformance> spiele;
    std::map<std::string, lumi::measure::AdmittanceGrid> raster;
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        BrassPerformance s = vorlage(name).performance;
        if (name == "trumpet") s.bore = trumpetSmithWatkins(0.021);
        s.airC = 26.85;
        prepare(s);
        const double z = name == "trombone" ? zusatzPosaune : 0.0;
        raster[name] = lumi::measure::gridFrom([&](double f) { return impedanceInCore(s, z, f); }, 15.0, 1100.0, 0.05, impedanceInCore(s, z, 0.0).real());
        spiele[name] = s;
    }
    std::ifstream ein(datei);
    REQUIRE(ein.good());
    std::ofstream md(ziel);
    REQUIRE(md.good());
    md << "# 34m-10g-2b Messfall: Lippensaetze an der Schwelle der Analyse (LUMIVIZ_34M10G2B_SAETZE)\n\n"
       << "Bohrung nach LF1 a / LF2 a (26,85 °C; Trompete Stimmzug 21 mm; Posaune erste Lage mit Zusatz " << zusatzPosaune
       << " m). Je Naturton: Lippenfrequenz, bei der der Ton an der Schwelle auf dem gespielten Ton liegt; S dort; S zur Messung; "
          "Ruhespalt; Ton zur naechsten Resonanz; Bereich des Tons mit Schwelle ≤ 2,06 · S (Cent zum Ton).\n";
    std::string zeile;
    while (std::getline(ein, zeile))
    {
        if (zeile.empty() || zeile[0] == '#') continue;
        std::istringstream z(zeile);
        std::string satz, name;
        double mu = 0, muExp = 0, q = 0, a2 = 0, a2Exp = 0, r = 0, q2 = 0, h = 0, hBei = 0, hExp = 0, b = 0;
        z >> satz >> name >> mu >> muExp >> q >> a2 >> a2Exp >> r >> q2 >> h >> hBei >> hExp >> b;
        if (!z || spiele.find(name) == spiele.end()) continue;
        const lumi::measure::AdmittanceGrid& ra = raster[name];
        const std::vector<lumi::measure::ImpedancePeak> spitzen = lumi::measure::peaksFrom(ra);
        const auto lippeBei = [&](double fl) {
            lumi::measure::LipLinear l;
            l.massPerArea = mu * std::pow(fl / hBei, muExp);
            l.qFactor = q;
            l.widthM = b;
            l.gapM = h * std::pow(fl / hBei, hExp);
            l.gapTimesHz = 0.0;
            l.transverseStrength = a2 * std::pow(fl / hBei, a2Exp);
            l.transverseRatio = r;
            l.transverseQFactor = q2 * q;
            l.air = spiele[name].air();
            return l;
        };
        md << "\n## " << satz << " — " << name << "\n\nµ " << mu << " · (f/" << hBei << ")^" << muExp << " kg/m², Q " << q << ", a2 " << a2 << " · (f/" << hBei
           << ")^" << a2Exp << ", f2/f1 " << r << ", Q2 " << q2 * q << ", H " << h * 1e3 << " mm · (f/" << hBei << ")^" << hExp << ", b " << b * 1e3
           << " mm\n\n| Naturton | Ton Hz | f_L Hz | f_L / Ton | µ | a2 | H mm | S Pa | Messung Pa | S / Messung | Ton zur Resonanz Cent | Tal Pa (Cent) | Bereich ≤ 2,06·S Cent |\n"
              "|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        const std::vector<Messpunkt>& punkte = name == "trombone" ? posaune : (name == "trumpet" ? trompete : alphornTon);
        double logSumme = 0.0, logQuadrat = 0.0;
        int gezaehlt = 0;
        for (const Messpunkt& m : punkte)
        {
            // das Kennfeld der Lippenfrequenz um den Ton
            struct P
            {
                double fl, pm, hz;
            };
            std::vector<P> feld;
            for (double fl = 0.45 * m.hz; fl < 1.15 * m.hz; fl *= 1.001)
            {
                const lumi::measure::Threshold w = lumi::measure::thresholdAt(ra, lippeBei(fl), fl);
                feld.push_back({fl, w.pressurePa, w.hz});
            }
            // der Ort mit der kleinsten Schwelle, an dem der Ton auf dem gespielten Ton liegt
            std::ptrdiff_t ort = -1;
            double sBest = 0.0, flBest = 0.0;
            for (std::size_t i = 0; i + 1 < feld.size(); ++i)
            {
                const P &u = feld[i], &v = feld[i + 1];
                if (u.pm <= 0.0 || v.pm <= 0.0 || std::abs(cent(v.hz, u.hz)) > 8.0 || (u.hz - m.hz) * (v.hz - m.hz) > 0.0) continue;
                const double t = (m.hz - u.hz) / (v.hz - u.hz);
                const double pm = u.pm + t * (v.pm - u.pm);
                if (ort < 0 || pm < sBest)
                {
                    ort = static_cast<std::ptrdiff_t>(i);
                    sBest = pm;
                    flBest = u.fl + t * (v.fl - u.fl);
                }
            }
            double spitze = 0.0;
            for (const lumi::measure::ImpedancePeak& sp : spitzen)
                if (spitze == 0.0 || std::abs(cent(sp.hz, m.hz)) < std::abs(cent(spitze, m.hz))) spitze = sp.hz;
            char t[400];
            if (ort < 0)
            {
                std::snprintf(t, sizeof t, "| %d | %.1f | – | – | – | – | – | kein Ort | %.0f | – | Resonanz %+.0f | – | – |\n", m.naturton, m.hz, m.pa,
                              spitze > 0.0 ? cent(spitze, m.hz) : 0.0);
                md << t;
                continue;
            }
            // stetig vom Ort aus: das Tal und der Bereich mit Schwelle ≤ 2,06 · S
            double lo = 0.0, hi = 0.0, talPm = sBest, talCent = 0.0;
            for (const int schritt : {-1, 1})
            {
                double letzter = m.hz;
                bool imBereich = true;
                for (std::ptrdiff_t i = ort + (schritt > 0 ? 1 : 0); i >= 0 && i < static_cast<std::ptrdiff_t>(feld.size()); i += schritt)
                {
                    const P& p = feld[static_cast<std::size_t>(i)];
                    if (p.pm <= 0.0 || std::abs(cent(p.hz, letzter)) > 8.0) break;
                    letzter = p.hz;
                    if (p.pm < talPm) talPm = p.pm, talCent = cent(p.hz, m.hz);
                    if (p.pm > 2.06 * sBest) imBereich = false;
                    if (imBereich) (schritt < 0 ? lo : hi) = cent(p.hz, m.hz);
                }
            }
            if (lo > hi) std::swap(lo, hi);
            const lumi::measure::LipLinear l = lippeBei(flBest);
            if (m.pa > 0.0)
            {
                const double x = std::log(sBest / m.pa);
                logSumme += x;
                logQuadrat += x * x;
                ++gezaehlt;
            }
            char mess[40], verh[40];
            if (m.pa > 0.0)
                std::snprintf(mess, sizeof mess, "%.0f", m.pa), std::snprintf(verh, sizeof verh, "%.2f", sBest / m.pa);
            else
                std::snprintf(mess, sizeof mess, "–"), std::snprintf(verh, sizeof verh, "–");
            std::snprintf(t, sizeof t, "| %d | %.1f | %.1f | %.3f | %.1f | %.2f | %.3f | %.0f | %s | %s | %+.0f | %.0f (%+.0f) | %+.0f … %+.0f |\n", m.naturton, m.hz,
                          flBest, flBest / m.hz, l.massPerArea, l.transverseStrength, l.gapM * 1e3, sBest, mess, verh, cent(m.hz, spitze), talPm, talCent, lo, hi);
            md << t;
        }
        if (gezaehlt > 0)
        {
            char t[200];
            const double mittel = logSumme / gezaehlt;
            std::snprintf(t, sizeof t, "\nS / Messung: geometrisches Mittel %.2f, Streuung Faktor %.2f ueber %d Naturtoene\n", std::exp(mittel),
                          std::exp(std::sqrt(std::max(0.0, logQuadrat / gezaehlt - mittel * mittel))), gezaehlt);
            md << t;
            MESSAGE(satz << " " << name << ":" << t);
        }
        md.flush();
    }
    MESSAGE("geschrieben: " << std::string(ziel));
}

// --- 34m-10g-2c (S290): Blasdruck fuer pp und ff mit der Lippe mit zwei Schwingungen (LR14 a an LW1 a) -------------------

TEST_CASE("InstrumentModels 34m-10g-2c Messfall: Blasdruck pp und ff an der Lippe nach LW1 a — Kennlinie, Dynamik, Lautheit ueber den Umfang "
          "(LUMIVIZ_34M10G2C_MESSUNG=<datei.md>)")
{
    const char* ziel = std::getenv("LUMIVIZ_34M10G2C_MESSUNG");
    if (!ziel || !*ziel)
    {
        MESSAGE("LUMIVIZ_34M10G2C_MESSUNG=<datei.md> nicht gesetzt — nichts gemessen (LUMIVIZ_34M10G2C_NUR=trombone,trumpet,alphorn; "
                "…_FAKTOREN=<pp>,<ff>; …_LIPPE=<µ>,<Q>,<bei Hz>,<Exponent>; …_SPALT=<H m>,<bei Hz>,<Exponent>; …_DECKEL=<Pa>; …_QUER=<a2>; "
                "…_BREITE=<m>; …_VERH=<f2/f1>; …_GUETE2=<Q2/Q1>; …_QUERGESETZ=<bei Hz>,<Exponent>,<hoechstens>; …_TASTEN=46,58,…)");
        return;
    }
    const auto liste = [](const char* text) {
        std::vector<double> r;
        if (!text) return r;
        std::istringstream z(text);
        std::string t;
        while (std::getline(z, t, ',')) r.push_back(std::atof(t.c_str()));
        return r;
    };
    const char* nurText = std::getenv("LUMIVIZ_34M10G2C_NUR");
    const std::string nur = nurText ? nurText : "";
    std::vector<int> tasten;
    for (const double x : liste(std::getenv("LUMIVIZ_34M10G2C_TASTEN"))) tasten.push_back(static_cast<int>(x));
    std::vector<double> faktoren = liste(std::getenv("LUMIVIZ_34M10G2C_FAKTOREN"));
    if (faktoren.size() != 2) faktoren = {1.25, 3.4};  // LR14 a
    std::vector<double> lippe = liste(std::getenv("LUMIVIZ_34M10G2C_LIPPE"));
    if (lippe.size() != 4) lippe = {16.7, 9.5, 210.0, -0.6};  // LW1 a
    std::vector<double> spalt = liste(std::getenv("LUMIVIZ_34M10G2C_SPALT"));
    if (spalt.size() != 3) spalt = {0.49e-3, 210.0, -0.6};  // LW1 a
    const std::vector<double> deckelListe = liste(std::getenv("LUMIVIZ_34M10G2C_DECKEL"));
    const double deckel = deckelListe.size() == 1 ? deckelListe[0] : 25000.0;  // LW2 a: hoechster gemessener Blasdruck
    // Proben: die Staerke der zweiten Schwingung (0 = eine Schwingung) und die Breite der Lippe
    const std::vector<double> querListe = liste(std::getenv("LUMIVIZ_34M10G2C_QUER"));
    const double quer = querListe.size() == 1 ? querListe[0] : 1.1;
    const std::vector<double> breiteListe = liste(std::getenv("LUMIVIZ_34M10G2C_BREITE"));
    const double breite = breiteListe.size() == 1 ? breiteListe[0] : 0.012;
    // 34m-10g-2e (S291): f2/f1, Q2/Q1, a2 als Gesetz ueber der Lippenfrequenz (LQ1 a)
    const auto einer = [&](const char* name, double vorgabe) {
        const std::vector<double> l = liste(std::getenv(name));
        return l.size() == 1 ? l[0] : vorgabe;
    };
    const double verh = einer("LUMIVIZ_34M10G2C_VERH", 1.18);
    const double guete2 = einer("LUMIVIZ_34M10G2C_GUETE2", 1.2);
    const std::vector<double> querGesetz = liste(std::getenv("LUMIVIZ_34M10G2C_QUERGESETZ"));  // <bei Hz>,<Exponent>,<hoechstens>
    constexpr double kHoechstPa = 40000.0;                                      // darueber kein Punkt der Kennlinie
    // die Kennlinie in Vielfachen der Schwelle S der Taste (unter 1: haelt der Ton unter der Schwelle, wenn die Lippe offen beginnt?)
    const std::vector<double> mal = {0.6, 0.7, 0.8, 0.9, 0.96, 1.02, 1.05, 1.1, 1.15, 1.25, 1.5, 2.06, 2.75, 3.4, 4.5, 6.0, 8.0};
    std::ofstream md(ziel);
    REQUIRE(md.good());
    md << "# 34m-10g-2c Messfall: Blasdruck pp und ff mit zwei Schwingungen (LUMIVIZ_34M10G2C_MESSUNG)\n\n"
       << "Lippe nach LW1 a: µ " << lippe[0] << " kg/m² bei " << lippe[2] << " Hz, Exponent " << lippe[3] << ", Q " << lippe[1]
       << ", Ruhespalt " << spalt[0] * 1e3 << " mm bei " << spalt[1] << " Hz, Exponent " << spalt[2]
       << ", Breite " << breite * 1e3 << " mm, a2 " << quer << ", f2/f1 " << verh << ", Q2 = " << guete2 << " · Q"
       << (querGesetz.size() == 3 ? ", a2 ∝ (f_L / " + std::to_string(querGesetz[0]) + ")^" + std::to_string(querGesetz[1]) + " bis " + std::to_string(querGesetz[2]) : std::string())
       << "; Luft 26.85 °C (LF1 a), Trompete Stimmzug 21 mm (LF2 a). Blasdruck pp " << faktoren[0]
       << " · S, ff " << faktoren[1] << " · S (LR14 a: 1.25 / 3.4), mf geometrisch dazwischen. Deckel fuer die Auswertung " << deckel
       << " Pa.\n\nGestimmt mit `blechStimmung`. Je Taste: der Stimmer (Druck, Cent, dB(A) am gestimmten Ton), der Dauerton K-bewertet "
          "(`dauertonPegel`, BD2 a) bei Expression 0 / 0,5 / 1, die Lautheit eines Einzeltons bei Stufe −3 dB wie im Waechter LP3 a "
          "(Momentary-Maximum, 0,5 s und 2 s gehalten; ohne Bezug, nur die Spanne zaehlt), und die Kennlinie ueber dem Blasdruck "
          "(Lippe und Oeffnung wie im Ton zwischen den gestimmten Staerken, ausserhalb die naechste; `messeLauf`).\n";
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        if (!nur.empty() && nur.find(name) == std::string::npos) continue;
        BrassPerformance s = vorlage(name).performance;
        s.lipTransverseStrength = quer;
        s.lipTransverseRatio = verh;
        s.lipMassPerArea = lippe[0];
        s.lipQFactor = lippe[1];
        s.lipMassAtHz = lippe[2];
        s.lipMassExponent = lippe[3];
        s.lipTransverseQFactor = guete2 * s.lipQFactor;
        s.lipWidthM = breite;
        if (querGesetz.size() == 3)
        {
            s.lipTransverseAtHz = querGesetz[0];
            s.lipTransverseExponent = querGesetz[1];
            s.lipTransverseMax = querGesetz[2];
        }
        if (const std::string probe = stimmProbe(s); !probe.empty()) md << "\nStimmer 34m-10g-2d (" << name << ")" << probe << "\n";
        s.lipGapM = spalt[0];
        s.lipGapAtHz = spalt[1];
        s.lipGapExponent = spalt[2];
        s.ppFactor = faktoren[0];
        s.ffFactor = faktoren[1];
        if (name == "trumpet") s.bore.cylinderLengthM += 0.021 - kTrumpetTuningSlideM;
        {
            const double vorher = s.air().speedOfSound;
            s.airC = 26.85;
            for (double& v : s.valveM) v *= s.air().speedOfSound / vorher;
        }
        prepare(s);
        const bool modal = s.resonator == Resonator::Modal;
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<lumi::measure::BrassKeyReport> bericht;
        const lumi::measure::BrassTuning g = lumi::measure::brassTuning(s, tasten, &bericht);
        const double sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        s.lipPerNote = g.lip;
        s.lipPerNoteSoft = g.lipSoft;
        s.lipPerNoteLoud = g.lipLoud;
        s.slidePerNote = g.tension;
        s.thresholdPerNote = g.threshold;
        s.endPerNote = g.end;
        s.openingPerNote = g.opening;
        s.openingPerNoteSoft = g.openingSoft;
        s.openingPerNoteLoud = g.openingLoud;
        s.tailPerNote = g.tail;
        s.strengthPerLevel = g.strengthPerLevel;
        s.dynamicsDb = g.dynamics;
        const std::size_t n = bericht.size();
        const auto dauerVon = [&](double hz) { return modal ? 12.0 : (hz < 300.0 ? 6.0 : 4.0); };
        // --- 1. der Dauerton K-bewertet bei Expression 0 / 0,5 / 1 (BD2 a)
        std::vector<std::array<double, 3>> lk(n, {-200.0, -200.0, -200.0});
        parallelJe(n * 3, [&](std::size_t k) {
            const std::size_t i = k / 3, j = k % 3;
            if (bericht[i].thresholdPa > 0.0) lk[i][j] = lumi::measure::sustainedToneLevel(s, bericht[i].note, 0.5 * static_cast<double>(j));
        });
        // --- 2. die Lautheit des Einzeltons bei Stufe −3 dB (Kette des Waechters LP3 a am Kern), 0,5 s und 2 s gehalten
        std::vector<std::array<double, 2>> lufs(n, {-200.0, -200.0});
        parallelJe(n * 2, [&](std::size_t k) {
            const std::size_t i = k / 2, j = k % 2;
            if (bericht[i].thresholdPa <= 0.0) return;
            const int note = bericht[i].note;
            const lumi::core_models::dynamics::AtLevel an = levelAt(s, note, -3.0);
            const double halten = j == 0 ? 0.5 : 2.0;
            BrassStroke a;
            a.chain = {{0.0, note, targetToneHz(s, note)}};
            a.expression = an.strength;
            a.level = an.level;
            a.holdS = halten;
            a.rate = kRate;
            std::vector<float> t;
            computeBrassTone(s, a, t, static_cast<std::int64_t>((halten + 1.0) * kRate));
            std::vector<float> stereo(2 * t.size());
            for (std::size_t x = 0; x < t.size(); ++x) stereo[2 * x] = stereo[2 * x + 1] = t[x];
            lufs[i][j] = lumi::audio::measureLoudness(stereo, kRate).momentaryMaxLufs;
        });
        // --- 3. die Kennlinie: je Taste ueber dem Blasdruck, dazu ein Punkt am Deckel, wo ff darueber laege
        struct Punkt
        {
            double druckPa = 0.0;
            bool gerechnet = false, steht = false;
            double cent = 0.0, la = -200.0, lk = -200.0, einschwingS = -1.0, hubRel = 0.0, kesselMin = 0.0, flussLs = 0.0, schwerpunktHz = 0.0;
            double offen = 0.0, spaltMaxMm = 0.0, spaltMittelMm = 0.0, kesselMaxRel = 0.0, phaseGrad = 0.0, zMOhm = 0.0, flussSpitzeLs = 0.0;
        };
        const std::size_t spalten = mal.size() + 1;  // die letzte: der Deckel
        std::vector<std::vector<Punkt>> kenn(n, std::vector<Punkt>(spalten));
        parallelJe(n * spalten, [&](std::size_t k) {
            const std::size_t i = k / spalten, j = k % spalten;
            const lumi::measure::BrassKeyReport& r = bericht[i];
            if (r.thresholdPa <= 0.0 || !r.strength[1].isSteady) return;
            const double druck = j < mal.size() ? mal[j] * r.thresholdPa : deckel;
            if (druck > kHoechstPa) return;
            if (j == mal.size() && (deckel <= 0.6 * r.thresholdPa || deckel >= faktoren[1] * r.thresholdPa)) return;
            const double m = druck / r.thresholdPa;
            const double e = std::clamp(std::log(m / faktoren[0]) / std::log(faktoren[1] / faktoren[0]), 0.0, 1.0);
            const auto zwischen = [&](auto wert) {
                const auto x = [&](std::size_t q) { return r.strength[q].isSteady ? wert(r.strength[q]) : wert(r.strength[1]); };
                return e < 0.5 ? x(0) + (x(1) - x(0)) * e / 0.5 : x(1) + (x(2) - x(1)) * (e - 0.5) / 0.5;
            };
            const double hz = r.targetHz;
            const double dauer = dauerVon(hz);
            BrassStroke a;
            a.chain = {{0.0, r.note, hz}};
            a.expression = e;
            a.holdS = dauer + 1.0;
            a.rate = kRate;
            const BrassController st{{zwischen([](const lumi::measure::BrassStrengthReport& b) { return b.lip; })},
                                    {r.extraM},
                                    druck,
                                    std::max(0.0, zwischen([](const lumi::measure::BrassStrengthReport& b) { return b.opening; }))};
            BrassInner innen;
            innen.rememberCup = true;
            std::vector<float> t;
            computeBrassToneControlled(s, a, st, t, static_cast<std::int64_t>(dauer * kRate), &innen);
            const lumi::measure::BrassRun l = lumi::measure::measureRun(innen, dauer, druck);
            Punkt& p = kenn[i][j];
            p.druckPa = druck;
            p.gerechnet = true;
            p.steht = l.isFinite && l.hz > 0.0 && l.strokeRel > 0.3 && std::abs(cent(l.hz, hz)) < 60.0;
            p.cent = l.hz > 0.0 ? cent(l.hz, hz) : 0.0;
            p.la = l.sound.la;
            p.lk = l.sound.lk;
            p.einschwingS = l.attackTransientS;
            p.hubRel = l.strokeRel;
            p.kesselMin = l.cupMinPa;
            p.schwerpunktHz = l.sound.centroidHz;
            // der mittlere Fluss der Lippe in den letzten 0,6 s (gegen Fréour 2010 / 2013, Recherche S281 §1)
            const std::size_t bis = std::min(innen.flow.size(), static_cast<std::size_t>(dauer * kRate));
            const std::size_t von = bis > static_cast<std::size_t>(0.6 * kRate) ? bis - static_cast<std::size_t>(0.6 * kRate) : 0;
            double summe = 0.0;
            for (std::size_t x = von; x < bis; ++x) summe += innen.flow[x];
            p.flussLs = bis > von ? 1000.0 * summe / static_cast<double>(bis - von) : 0.0;
            // 34m-10g-2e: Spalt, Anteil offen, Kessel gegen den Blasdruck, Phase und Betrag von p1 / u1 am Grundton
            if (bis > von && l.hz > 0.0 && innen.gap.size() >= bis)
            {
                double hMax = 0.0, hSum = 0.0, pMax = -1e300, uMax = 0.0, pc = 0.0, ps = 0.0, uc = 0.0, us = 0.0;
                std::size_t offenZahl = 0;
                const double perioden = std::floor(static_cast<double>(bis - von) / kRate * l.hz);
                const std::size_t ende = std::min(bis, von + static_cast<std::size_t>(perioden / l.hz * kRate));
                for (std::size_t x = von; x < ende; ++x)
                {
                    const double hh = innen.gap[x];
                    hMax = std::max(hMax, hh);
                    hSum += hh;
                    if (hh > 0.0) ++offenZahl;
                    pMax = std::max(pMax, innen.cup[x]);
                    uMax = std::max(uMax, innen.flow[x]);
                    const double w = 2.0 * 3.14159265358979323846 * l.hz * static_cast<double>(x) / kRate;
                    pc += innen.cup[x] * std::cos(w), ps += innen.cup[x] * std::sin(w);
                    uc += innen.flow[x] * std::cos(w), us += innen.flow[x] * std::sin(w);
                }
                const double zahl = static_cast<double>(std::max<std::size_t>(1, ende - von));
                p.offen = static_cast<double>(offenZahl) / zahl;
                p.spaltMaxMm = 1000.0 * hMax;
                p.spaltMittelMm = 1000.0 * hSum / zahl;
                p.kesselMaxRel = pMax / druck;
                p.flussSpitzeLs = 1000.0 * uMax;
                p.phaseGrad = (std::atan2(ps, pc) - std::atan2(us, uc)) * 180.0 / 3.14159265358979323846;
                while (p.phaseGrad > 180.0) p.phaseGrad -= 360.0;
                while (p.phaseGrad < -180.0) p.phaseGrad += 360.0;
                p.zMOhm = std::hypot(pc, ps) / std::max(1e-30, std::hypot(uc, us)) / 1e6;
            }
        });
        const double sekundenAlles = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        // --- der Bericht
        char z[600];
        md << "\n## " << name << "\n\nGestimmt in " << sekunden << " s, alles in " << sekundenAlles << " s auf " << kPoolMax << " Threads.\n\n"
           << "| Taste | Hz | Reg. | S Pa | Ende Pa | Ende · S | Grund | Druck pp / mf / ff kPa | Cent pp / mf / ff | dB(A) pp / mf / ff | "
              "dB(K) e 0 / 0,5 / 1 | Dynamik dB(K) | dynamicRange dB | LUFS −3 dB 0,5 s | 2 s |\n|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        for (std::size_t i = 0; i < n; ++i)
        {
            const lumi::measure::BrassKeyReport& r = bericht[i];
            const auto c3 = [&](const char* format, auto wert) {
                std::string t;
                for (std::size_t k = 0; k < 3; ++k)
                {
                    char w[32];
                    if (r.strength[k].isSteady)
                        std::snprintf(w, sizeof w, format, wert(r.strength[k]));
                    else
                        std::snprintf(w, sizeof w, "–");
                    t += (k ? " / " : "") + std::string(w);
                }
                return t;
            };
            std::snprintf(z, sizeof z, "| %d | %.1f | %d | %.0f%s | %.0f | %.2f | %s | ", r.note, r.targetHz, r.peak, r.thresholdPa, r.placeOnTone ? "" : "*",
                          r.endPa, r.endFactor, r.endReason.c_str());
            md << z << c3("%.2f", [](const lumi::measure::BrassStrengthReport& b) { return b.pressurePa / 1000.0; }) << " | "
               << c3("%+.1f", [](const lumi::measure::BrassStrengthReport& b) { return b.cent; }) << " | "
               << c3("%.1f", [](const lumi::measure::BrassStrengthReport& b) { return b.levelDbA; }) << " | ";
            double dynamikKurve = 0.0;
            for (const auto& p : g.dynamics.points)
                if (static_cast<int>(std::lround(p.note)) == r.note) dynamikKurve = p.value;
            std::snprintf(z, sizeof z, "%.1f / %.1f / %.1f | %.1f | %.1f | %.1f | %.1f |\n", lk[i][0], lk[i][1], lk[i][2], lk[i][2] - lk[i][0], dynamikKurve,
                          lufs[i][0], lufs[i][1]);
            md << z;
        }
        const auto tabelle = [&](const char* titel, auto zelle) {
            md << "\n" << titel << "\n\n| Taste | S Pa |";
            for (const double m : mal) md << " " << m << " |";
            md << " Deckel |\n|---|---|";
            for (std::size_t j = 0; j < spalten; ++j) md << "---|";
            md << "\n";
            for (std::size_t i = 0; i < n; ++i)
            {
                md << "| " << bericht[i].note << " | " << static_cast<long long>(std::llround(bericht[i].thresholdPa)) << " |";
                for (std::size_t j = 0; j < spalten; ++j) md << " " << (kenn[i][j].gerechnet ? zelle(kenn[i][j]) : std::string("·")) << " |";
                md << "\n";
            }
        };
        const auto zahl = [](const char* format, double x) {
            char w[32];
            std::snprintf(w, sizeof w, format, x);
            return std::string(w);
        };
        tabelle("Kennlinie dB(A) in 1 m je Blasdruck in Vielfachen von S (– = kein stehender Ton des Registers, · = nicht gerechnet):",
                [&](const Punkt& p) { return p.steht ? zahl("%.1f", p.la) : std::string("–"); });
        tabelle("Kennlinie dB(K):", [&](const Punkt& p) { return p.steht ? zahl("%.1f", p.lk) : std::string("–"); });
        tabelle("Kennlinie Cent zum Ziel (Lippe zwischen den gestimmten Staerken, unter pp und ueber ff die naechste):",
                [&](const Punkt& p) { return p.steht ? zahl("%+.0f", p.cent) : std::string("–"); });
        tabelle("Kennlinie Einschwingen s (Hub dauerhaft ueber dem halben Endwert; die Lippe beginnt auf ihrer Oeffnung):",
                [&](const Punkt& p) { return p.steht ? zahl("%.2f", p.einschwingS) : std::string("–"); });
        tabelle("Kennlinie kleinster Kesseldruck kPa:", [&](const Punkt& p) { return p.steht ? zahl("%.1f", p.kesselMin / 1000.0) : std::string("–"); });
        tabelle("Kennlinie Fluss l/s (Mittel der letzten 0,6 s):", [&](const Punkt& p) { return p.steht ? zahl("%.3f", p.flussLs) : std::string("–"); });
        tabelle("Kennlinie Schwerpunkt Hz (des abgestrahlten Schalls):", [&](const Punkt& p) { return p.steht ? zahl("%.0f", p.schwerpunktHz) : std::string("–"); });
        tabelle("Kennlinie Anteil der Periode mit offenem Spalt:", [&](const Punkt& p) { return p.steht ? zahl("%.2f", p.offen) : std::string("–"); });
        tabelle("Kennlinie groesster Spalt mm:", [&](const Punkt& p) { return p.steht ? zahl("%.2f", p.spaltMaxMm) : std::string("–"); });
        tabelle("Kennlinie mittlerer Spalt mm:", [&](const Punkt& p) { return p.steht ? zahl("%.2f", p.spaltMittelMm) : std::string("–"); });
        tabelle("Kennlinie groesster Kesseldruck durch Blasdruck:", [&](const Punkt& p) { return p.steht ? zahl("%.2f", p.kesselMaxRel) : std::string("–"); });
        tabelle("Kennlinie Spitze des Flusses l/s:", [&](const Punkt& p) { return p.steht ? zahl("%.2f", p.flussSpitzeLs) : std::string("–"); });
        tabelle("Kennlinie Phase p1 gegen u1 am Grundton Grad (positiv: der Druck eilt vor):", [&](const Punkt& p) { return p.steht ? zahl("%+.0f", p.phaseGrad) : std::string("–"); });
        tabelle("Kennlinie Betrag p1 durch u1 am Grundton MOhm:", [&](const Punkt& p) { return p.steht ? zahl("%.1f", p.zMOhm) : std::string("–"); });
        // die Summen
        std::vector<double> dyn, dynA;
        std::array<double, 2> lo = {1e9, 1e9}, hi = {-1e9, -1e9}, lo3 = {1e9, 1e9}, hi3 = {-1e9, -1e9};
        int ueberDeckelPp = 0, ueberDeckelFf = 0;
        for (std::size_t i = 0; i < n; ++i)
        {
            const lumi::measure::BrassKeyReport& r = bericht[i];
            if (r.thresholdPa <= 0.0) continue;
            if (lk[i][0] > -199.0 && lk[i][2] > -199.0) dyn.push_back(lk[i][2] - lk[i][0]);
            if (r.strength[0].isSteady && r.strength[2].isSteady) dynA.push_back(r.strength[2].levelDbA - r.strength[0].levelDbA);
            if (faktoren[0] * r.thresholdPa > deckel) ++ueberDeckelPp;
            if (r.strength[2].isSteady && r.strength[2].pressurePa > deckel) ++ueberDeckelFf;
            for (std::size_t j = 0; j < 2; ++j)
            {
                if (lufs[i][j] < -150.0) continue;
                lo[j] = std::min(lo[j], lufs[i][j]);
                hi[j] = std::max(hi[j], lufs[i][j]);
                if ((r.note - s.noteMin) % 3 == 0) lo3[j] = std::min(lo3[j], lufs[i][j]), hi3[j] = std::max(hi3[j], lufs[i][j]);
            }
        }
        std::sort(dyn.begin(), dyn.end());
        std::sort(dynA.begin(), dynA.end());
        if (!dyn.empty() && !dynA.empty())
        {
            std::snprintf(z, sizeof z,
                          "\n- Dynamik am Dauerton pp → ff: dB(K) %.1f … %.1f … %.1f (kleinste, Median, groesste; %zu Tasten); dB(A) am gestimmten Ton "
                          "%.1f … %.1f … %.1f\n- Lautheit ueber den Umfang bei Stufe −3 dB: 0,5 s alle Tasten %.1f LU, jede dritte %.1f LU; 2 s alle "
                          "%.1f LU, jede dritte %.1f LU\n- Blasdruck ueber dem Deckel: pp an %d Tasten, ff an %d Tasten\n",
                          dyn.front(), dyn[dyn.size() / 2], dyn.back(), dyn.size(), dynA.front(), dynA[dynA.size() / 2], dynA.back(), hi[0] - lo[0],
                          hi3[0] - lo3[0], hi[1] - lo[1], hi3[1] - lo3[1], ueberDeckelPp, ueberDeckelFf);
            md << z;
            MESSAGE(name << ":" << z);
        }
        md.flush();
    }
    MESSAGE("geschrieben: " << std::string(ziel));
}

// --- 34m-10g-2d (S292): das gerundete Gesetz, die Zugregel und der Deckel im Stimmer --------------------------------------

TEST_CASE("InstrumentModels 34m-10g-2d Stimmer: a2 laeuft rund in den Hoechstwert, der Zug folgt der Regel, der Blasdruck endet am Deckel (BF2 a)")
{
    // das Gesetz: ohne Rundung der harte Knick, mit ihr darunter und stetig; weit weg vom Knick wie das harte
    CHECK(transverseLaw(1.1, 155.0, 2.0, 1.1, 0.0, 200.0) == 1.1);
    CHECK(transverseLaw(1.1, 155.0, 2.0, 1.1, 0.0, 77.5) == doctest::Approx(0.275));
    CHECK(transverseLaw(1.1, 155.0, 2.0, 1.1, 3.0, 155.0) == doctest::Approx(1.1 * std::pow(2.0, -1.0 / 3.0)));
    CHECK(transverseLaw(1.1, 155.0, 2.0, 1.1, 3.0, 60.0) == doctest::Approx(transverseLaw(1.1, 155.0, 2.0, 1.1, 0.0, 60.0)).epsilon(0.01));
    CHECK(transverseLaw(1.1, 155.0, 2.0, 1.1, 3.0, 400.0) == doctest::Approx(1.1).epsilon(0.01));
    // ohne Bezugsfrequenz ist die Staerke fest
    BrassPerformance s = vorlage("trombone").performance;
    s.lipTransverseAtHz = 0.0;
    CHECK(transverseStrength(s, 100.0) == s.lipTransverseStrength);
    s = vorlage("trombone").performance;  // seit Rechenfassung 4 mit allen Werten; hier zuerst ohne die Zugregel
    s.slideExtra = 0.0;
    std::vector<lumi::measure::BrassKeyReport> ohne, mit;
    const std::vector<int> tasten = {55, 74};
    (void)lumi::measure::brassTuning(s, tasten, &ohne);
    s.slideExtra = 0.02;
    s.slidePositionCent = 30.0;
    (void)lumi::measure::brassTuning(s, tasten, &mit);
    REQUIRE(ohne.size() == 2);
    REQUIRE(mit.size() == 2);
    for (std::size_t i = 0; i < 2; ++i)
    {
        CAPTURE(mit[i].note);
        CHECK(mit[i].extraM > ohne[i].extraM);  // laenger, im selben Register
        CHECK(mit[i].peak == ohne[i].peak);
        for (const auto& k : mit[i].strength)
        {
            CHECK(k.isSteady);
            CHECK(std::abs(k.cent) <= 10.0);
            CHECK(k.pressurePa <= 25000.0);
        }
    }
    // Taste 55 liegt nicht mehr im Knick: ihr Ton spricht im vierten Register an (mit dem harten Gesetz bei 185 Hz im dritten)
    CHECK(mit[0].peak == 4);
    // an Taste 74 laege ff ueber dem Deckel: dort gestimmt, das Ende der Kennlinie ebenso
    CHECK(3.4 * mit[1].thresholdPa > 25000.0);
    CHECK(mit[1].strength[2].pressurePa == 25000.0);
    CHECK(mit[1].endPa == doctest::Approx(25000.0));
}

// --- 34m-10g-2d (S292): Landkarte Staerke der zweiten Schwingung × Zuglage (LQ1 a nachstellen) ------------------------------

TEST_CASE("InstrumentModels 34m-10g-2d Messfall: Landkarte a2 × Zuglage an der Posaune — Schwelle und ff (LUMIVIZ_34M10G2D_KARTE=<datei.md>)")
{
    // Je Taste und fester Staerke a2 der Zug so, dass die Spitze des Registers d Cent neben der Taste liegt (d < 0: der Ton
    // ueber der Spitze); dort die Lippe mit der kleinsten Schwelle S, deren Ton auf der Taste liegt (Analyse), dann der Kern
    // bei 3,4 · S mit der Lippe auf ±2 Cent nachgestellt: S und der Pegel dB(K) in 1 m. Zeigt, ob eine Schwelle und eine
    // Lautheit zusammen erreichbar sind, gleich welche Zuglage der Stimmer waehlt.
    const char* ziel = std::getenv("LUMIVIZ_34M10G2D_KARTE");
    if (!ziel || !*ziel)
    {
        MESSAGE("LUMIVIZ_34M10G2D_KARTE=<datei.md> nicht gesetzt — nichts gemessen (LUMIVIZ_34M10G2D_TASTEN=46,55,… mit Register "
                "<taste>:<register>; LUMIVIZ_34M10G2D_A2=<liste>; LUMIVIZ_34M10G2D_MAL=<Vielfaches von S>)");
        return;
    }
    const auto teile = [](const char* text, const char* vorgabe) {
        std::vector<std::string> r;
        std::istringstream z(text && *text ? text : vorgabe);
        std::string t;
        while (std::getline(z, t, ',')) r.push_back(t);
        return r;
    };
    struct Ort
    {
        int note = 0, register1 = 0;
    };
    std::vector<Ort> orte;
    for (const std::string& t : teile(std::getenv("LUMIVIZ_34M10G2D_TASTEN"), "34:1,41:2,46:2,50:3,53:3,54:3,55:3,56:3,56:4,58:4"))
        orte.push_back({std::atoi(t.c_str()), std::atoi(t.substr(t.find(':') + 1).c_str())});
    std::vector<double> a2;
    for (const std::string& t : teile(std::getenv("LUMIVIZ_34M10G2D_A2"), "0.2,0.25,0.3,0.35,0.4,0.45,0.5,0.6,0.7,0.85,1.1")) a2.push_back(std::atof(t.c_str()));
    const std::vector<double> abstand = {-250, -200, -160, -130, -100, -75, -50, -30, -15, 0, 20, 45, 80};
    const double mal = std::atof(teile(std::getenv("LUMIVIZ_34M10G2D_MAL"), "3.4").front().c_str());
    BrassPerformance basis = vorlage("trombone").performance;
    basis.lipTransverseStrength = 1.1;
    basis.lipTransverseRatio = 1.18;
    basis.lipMassPerArea = 16.7;  // LW1 a
    basis.lipQFactor = 9.5;
    basis.lipMassAtHz = 210.0;
    basis.lipMassExponent = -0.6;
    basis.lipTransverseQFactor = 1.2 * basis.lipQFactor;
    basis.lipGapM = 0.49e-3;
    basis.lipGapAtHz = 210.0;
    basis.lipGapExponent = -0.6;
    basis.airC = 26.85;
    prepare(basis);
    const std::size_t nd = abstand.size(), na = a2.size();
    // der Zug je Taste und Abstand, und das Raster der Admittanz dort
    std::vector<double> zug(orte.size() * nd, -1.0);
    std::vector<lumi::measure::AdmittanceGrid> raster(orte.size() * nd);
    parallelJe(orte.size() * nd, [&](std::size_t k) {
        const Ort& o = orte[k / nd];
        const double hz = targetToneHz(basis, o.note), soll = hz * std::exp2(abstand[k % nd] / 1200.0);
        const auto rasterBei = [&](double z, double von, double bis, double schritt) {
            return lumi::measure::gridFrom([&](double f) { return impedanceInCore(basis, z, f); }, von, bis, schritt, impedanceInCore(basis, z, 0.0).real());
        };
        const auto spitze = [&](double z) {
            const std::vector<lumi::measure::ImpedancePeak> sp = lumi::measure::peaksFrom(rasterBei(z, 15.0, 1.3 * hz + 60.0, 0.25));
            return sp.size() >= static_cast<std::size_t>(o.register1) ? sp[static_cast<std::size_t>(o.register1 - 1)].hz : 0.0;
        };
        double lo = 0.0, hi = basis.slideMaxM;
        if (spitze(lo) < soll || spitze(hi) > soll) return;
        for (int i = 0; i < 18; ++i)
        {
            const double m = 0.5 * (lo + hi);
            (spitze(m) > soll ? lo : hi) = m;
        }
        zug[k] = 0.5 * (lo + hi);
        raster[k] = rasterBei(zug[k], 15.0, 1.5 * hz + 60.0, 0.1);
    });
    struct Punkt
    {
        double s = 0.0, fl = 0.0, lk = -200.0, cent = 0.0, fluss = 0.0;
        bool steht = false;
    };
    std::vector<Punkt> karte(orte.size() * na * nd);
    parallelJe(karte.size(), [&](std::size_t k) {
        const std::size_t io = k / (na * nd), ia = (k / nd) % na, id = k % nd;
        const double z = zug[io * nd + id];
        if (z < 0.0) return;
        const double hz = targetToneHz(basis, orte[io].note);
        BrassPerformance s = basis;
        s.lipTransverseStrength = a2[ia];
        const lumi::measure::LipLinear l = lumi::measure::lipFrom(s);
        Punkt& p = karte[k];
        double flVor = 0.0, pmVor = 0.0, hzVor = 0.0;
        for (double fl = 0.45 * hz; fl < 1.2 * hz; fl *= 1.001)
        {
            const lumi::measure::Threshold w = lumi::measure::thresholdAt(raster[io * nd + id], l, fl);
            if (w.pressurePa > 0.0 && pmVor > 0.0 && std::abs(cent(w.hz, hzVor)) < 8.0 && (w.hz - hz) * (hzVor - hz) <= 0.0 && w.hz != hzVor)
            {
                const double t = (hz - hzVor) / (w.hz - hzVor), pm = pmVor + t * (w.pressurePa - pmVor);
                if (p.s == 0.0 || pm < p.s) p.s = pm, p.fl = flVor + t * (fl - flVor);
            }
            flVor = fl, pmVor = w.pressurePa, hzVor = w.hz;
        }
        if (p.s <= 0.0) return;
        const double dauer = hz < 300.0 ? 6.0 : 4.0, druck = mal * p.s;
        const auto lauf = [&](double fl, Punkt& aus) {
            BrassStroke a;
            a.chain = {{0.0, orte[io].note, hz}};
            a.expression = 1.0;
            a.holdS = dauer + 1.0;
            a.rate = kRate;
            const BrassController st{{fl / hz}, {z}, druck, 3.0};
            BrassInner innen;
            innen.rememberCup = true;
            std::vector<float> t;
            computeBrassToneControlled(s, a, st, t, static_cast<std::int64_t>(dauer * kRate), &innen);
            const lumi::measure::BrassRun m = lumi::measure::measureRun(innen, dauer, druck);
            aus.steht = m.isFinite && m.isSteady && m.hz > 0.0 && std::abs(cent(m.hz, hz)) < 60.0;
            aus.cent = m.hz > 0.0 ? cent(m.hz, hz) : 999.0;
            aus.lk = m.sound.lk;
            aus.fl = fl;
            const std::size_t bis = std::min(innen.flow.size(), static_cast<std::size_t>(dauer * kRate)), von = bis - static_cast<std::size_t>(0.6 * kRate);
            double summe = 0.0;
            for (std::size_t x = von; x < bis; ++x) summe += innen.flow[x];
            aus.fluss = 1000.0 * summe / static_cast<double>(bis - von);
        };
        // die Lippe nachgestellt: Sekante in ln f_L, hoechstens acht Laeufe
        const double s0 = p.s;
        Punkt u, v;
        lauf(p.fl, u);
        double x0 = std::log(p.fl), x1 = x0 - std::clamp(u.cent, -60.0, 60.0) / 1200.0 * 1.5;
        Punkt best = u;
        for (int i = 0; i < 7 && !(best.steht && std::abs(best.cent) < 2.0); ++i)
        {
            lauf(std::exp(x1), v);
            if (v.steht && (!best.steht || std::abs(v.cent) < std::abs(best.cent))) best = v;
            const double steigung = std::abs(x1 - x0) > 1e-9 ? (v.cent - u.cent) / (x1 - x0) : 0.0;
            const double schritt = steigung > 50.0 ? -v.cent / steigung : -v.cent / 1200.0 * 1.5;
            x0 = x1, u = v;
            x1 += std::clamp(schritt, -0.05, 0.05);
        }
        p = best;
        p.s = s0;
    });
    std::ofstream md(ziel);
    REQUIRE(md.good());
    md << "# 34m-10g-2d Messfall: Landkarte a2 × Zuglage, Posaune (LUMIVIZ_34M10G2D_KARTE)\n\nLippe nach LW1 a (µ, Ruhespalt ∝ f_L^−0,6, Q 9,5, f2/f1 "
          "1,18, Q2 = 1,2 · Q), a2 fest je Zeile; Luft 26,85 °C. Je Zelle: S Pa / dB(K) in 1 m bei "
       << mal << " · S / f_L Hz / Fluss l/s (Cent, wenn ueber ±10; – = kein Ort oder kein stehender Ton). Spalten: die Spitze des Registers gegen die Taste in Cent.\n";
    for (std::size_t io = 0; io < orte.size(); ++io)
    {
        md << "\n## Taste " << orte[io].note << ", Register " << orte[io].register1 << "\n\n| a2 |";
        for (const double d : abstand) md << " " << d << " |";
        md << "\n|---|";
        for (std::size_t i = 0; i < nd; ++i) md << "---|";
        md << "\n";
        for (std::size_t ia = 0; ia < na; ++ia)
        {
            md << "| " << a2[ia] << " |";
            for (std::size_t id = 0; id < nd; ++id)
            {
                const Punkt& p = karte[(io * na + ia) * nd + id];
                char t[120];
                if (p.s <= 0.0)
                    std::snprintf(t, sizeof t, " – |");
                else if (!p.steht)
                    std::snprintf(t, sizeof t, " %.0f / – |", p.s);
                else if (std::abs(p.cent) > 10.0)
                    std::snprintf(t, sizeof t, " %.0f / %.1f / %.0f / %.2f (%+.0f) |", p.s, p.lk, p.fl, p.fluss, p.cent);
                else
                    std::snprintf(t, sizeof t, " %.0f / %.1f / %.0f / %.2f |", p.s, p.lk, p.fl, p.fluss);
                md << t;
            }
            md << "\n";
        }
    }
    MESSAGE("geschrieben: " << std::string(ziel));
}

TEST_CASE("InstrumentModels 34m-10g-2d Schnellprobe: Gesetze fuer a2 an der Posaune — Zugwahl der Analyse, ff am Kern (LUMIVIZ_34M10G2D_GESETZE=<liste>)")
{
    // Gesetze "<bei Hz>:<Exponent>:<Rundung>,…": a2 = 1,1 · (1 + (bei / f_L)^(n·p))^(−1/p) mit p = Rundung; p = 0 der harte Knick
    // min(1,1; 1,1 · (f_L / bei)^n). Je Taste Zug und Register wie `blechStimmung` (das Tal der Schwelle auf der Taste, der
    // kuerzeste Zug, einmal nachgestellt), die Lippe mit der kleinsten Schwelle S auf der Taste, dann der Kern bei 3,4 · S.
    const char* text = std::getenv("LUMIVIZ_34M10G2D_GESETZE");
    const char* ziel = std::getenv("LUMIVIZ_34M10G2D_AUS");
    if (!text || !*text || !ziel || !*ziel)
    {
        MESSAGE("LUMIVIZ_34M10G2D_GESETZE=<bei>:<n>:<p>,… und LUMIVIZ_34M10G2D_AUS=<datei.md> nicht gesetzt — nichts gemessen "
                "(LUMIVIZ_34M10G2D_TASTEN=46,55,…)");
        return;
    }
    struct Gesetz
    {
        double bei = 0.0, n = 0.0, p = 0.0;
        double a2(double fl) const
        {
            if (bei <= 0.0) return 1.1;
            return p > 0.0 ? 1.1 * std::pow(1.0 + std::pow(bei / fl, n * p), -1.0 / p) : 1.1 * std::min(1.0, std::pow(fl / bei, n));
        }
    };
    std::vector<Gesetz> gesetze;
    {
        std::istringstream z(text);
        std::string t;
        while (std::getline(z, t, ','))
        {
            Gesetz g;
            REQUIRE(std::sscanf(t.c_str(), "%lf:%lf:%lf", &g.bei, &g.n, &g.p) == 3);
            gesetze.push_back(g);
        }
    }
    std::vector<int> tasten;
    {
        const char* t = std::getenv("LUMIVIZ_34M10G2D_TASTEN");
        std::istringstream z(t && *t ? t : "41,43,45,46,47,48,50,52,53,54,55,56,57,58");
        std::string x;
        while (std::getline(z, x, ',')) tasten.push_back(std::atoi(x.c_str()));
    }
    BrassPerformance basis = vorlage("trombone").performance;
    basis.lipTransverseStrength = 1.1;
    basis.lipTransverseRatio = 1.18;
    basis.lipMassPerArea = 16.7;  // LW1 a
    basis.lipQFactor = 9.5;
    basis.lipMassAtHz = 210.0;
    basis.lipMassExponent = -0.6;
    basis.lipTransverseQFactor = 1.2 * basis.lipQFactor;
    basis.lipGapM = 0.49e-3;
    basis.lipGapAtHz = 210.0;
    basis.lipGapExponent = -0.6;
    basis.airC = 26.85;
    prepare(basis);
    const char* lageText = std::getenv("LUMIVIZ_34M10G2D_LAGE");
    const double lage = lageText && *lageText ? std::atof(lageText) : 0.0;
    const char* zugabeText = std::getenv("LUMIVIZ_34M10G2D_ZUGABE");
    const double zugabe = zugabeText && *zugabeText ? std::atof(zugabeText) : 0.0;
    constexpr std::size_t kGitter = 22;
    const double bisHz = 1.4 * targetToneHz(basis, tasten.back()) + 60.0;
    const auto rasterBei = [&](double z) {
        return lumi::measure::gridFrom([&](double f) { return impedanceInCore(basis, z, f); }, 15.0, bisHz, 0.1, impedanceInCore(basis, z, 0.0).real());
    };
    std::vector<lumi::measure::AdmittanceGrid> gitter(kGitter);
    parallelJe(kGitter, [&](std::size_t i) { gitter[i] = rasterBei(basis.slideMaxM * static_cast<double>(i) / (kGitter - 1)); });
    struct Stelle
    {
        double fl = 0.0, pm = 0.0, hz = 0.0;
        std::size_t n = 0;
    };
    // die Schwelle ueber der Lippenfrequenz mit a2 nach dem Gesetz, je Stelle die Spitze darunter
    const auto orte = [&](const lumi::measure::AdmittanceGrid& r, const std::vector<lumi::measure::ImpedancePeak>& sp, const Gesetz& g, double von,
                          double bis, double schritt) {
        std::vector<Stelle> aus;
        lumi::measure::LipLinear l = lumi::measure::lipFrom(basis);
        for (double fl = von; fl < bis; fl *= schritt)
        {
            l.transverseStrength = g.a2(fl);
            const lumi::measure::Threshold w = lumi::measure::thresholdAt(r, l, fl);
            if (w.pressurePa <= 0.0 || sp.empty()) continue;
            std::size_t n = 0;
            while (n + 1 < sp.size() && sp[n + 1].hz < w.hz) ++n;
            if (sp[n].hz <= w.hz) aus.push_back({fl, w.pressurePa, w.hz, n});
        }
        return aus;
    };
    const auto talVon = [](const std::vector<Stelle>& o, std::size_t n) {
        Stelle t;
        for (const Stelle& s : o)
            if (s.n == n && (t.pm == 0.0 || s.pm < t.pm)) t = s;
        return t;
    };
    const std::size_t ng = gesetze.size(), nt = tasten.size();
    std::vector<std::vector<double>> tal(ng * kGitter);
    parallelJe(ng * kGitter, [&](std::size_t k) {
        const auto& r = gitter[k % kGitter];
        const auto sp = lumi::measure::peaksFrom(r);
        const auto o = orte(r, sp, gesetze[k / kGitter], 25.0, 1.2 * targetToneHz(basis, tasten.back()), 1.002);
        for (std::size_t n = 0; n < sp.size(); ++n) tal[k].push_back(talVon(o, n).hz);
    });
    struct Punkt
    {
        double s = 0.0, fl = 0.0, spitzeCent = 0.0, lk = -200.0, cent = 999.0;
        int reg = 0;
        bool aufTon = false, steht = false;
    };
    std::vector<Punkt> punkte(ng * nt);
    parallelJe(ng * nt, [&](std::size_t k) {
        const Gesetz& g = gesetze[k / nt];
        const int note = tasten[k % nt];
        const double hz = targetToneHz(basis, note);
        Punkt& p = punkte[k];
        const auto talHz = [&](std::size_t i) -> const std::vector<double>& { return tal[(k / nt) * kGitter + i]; };
        double zug = 1e300;
        std::size_t spitze = 0;
        for (std::size_t n = 0; n < talHz(0).size(); ++n)
            for (std::size_t i = 0; i + 1 < kGitter; ++i)
            {
                if (n >= talHz(i).size() || n >= talHz(i + 1).size()) break;
                const double a = talHz(i)[n], b = talHz(i + 1)[n];
                if (a <= 0.0 || b <= 0.0 || (a - hz) * (b - hz) > 0.0) continue;
                const double z = basis.slideMaxM * (static_cast<double>(i) + std::log(a / hz) / std::log(a / b)) / (kGitter - 1);
                if (z < zug) zug = z, spitze = n;
                break;
            }
        const bool imTal = zug < 1e299;
        if (!imTal)
        {
            double nah = 1e300;
            for (const std::size_t i : {std::size_t{0}, kGitter - 1})
                for (std::size_t n = 0; n < talHz(i).size(); ++n)
                    if (const double a = talHz(i)[n]; a > 0.0 && std::abs(cent(a, hz)) < nah)
                        nah = std::abs(cent(a, hz)), spitze = n, zug = i == 0 ? 0.0 : basis.slideMaxM;
        }
        std::vector<Stelle> o;
        std::vector<lumi::measure::ImpedancePeak> sp;
        for (int runde = 0; runde < 2; ++runde)
        {
            const auto r = rasterBei(zug);
            sp = lumi::measure::peaksFrom(r);
            o = orte(r, sp, g, hz / 3.0, 1.2 * hz, 1.002);
            const Stelle t = talVon(o, spitze);
            if (runde == 1 || !imTal || t.pm <= 0.0) break;
            zug = std::clamp(zug + static_cast<double>(spitze + 1) * basis.air().speedOfSound / (2.0 * t.hz) * (t.hz / hz - 1.0), 0.0, basis.slideMaxM);
        }
        // die Lage (Probe S292): vom Tal aus den Zug laenger, solange die Schwelle auf der Taste hoechstens um `zugabe` steigt
        // und der Ton hoechstens `lage` Cent ueber der Spitze liegt (zugabe 0: fest bis `lage`)
        const auto aufTaste = [&](const std::vector<Stelle>& x) {
            double pm = 0.0;
            for (std::size_t i = 0; i + 1 < x.size(); ++i)
            {
                const Stelle &u = x[i], &v = x[i + 1];
                if (u.n != spitze || v.n != spitze || v.fl > u.fl * 1.003 || std::abs(cent(v.hz, u.hz)) > 5.0 || (u.hz - hz) * (v.hz - hz) > 0.0 || u.hz == v.hz)
                    continue;
                const double w = u.pm + (hz - u.hz) / (v.hz - u.hz) * (v.pm - u.pm);
                if (pm == 0.0 || w < pm) pm = w;
            }
            return pm;
        };
        if (lage > 0.0 && imTal && spitze < sp.size())
        {
            const double s0 = aufTaste(o);
            while (s0 > 0.0 && cent(sp[spitze].hz, hz) > -lage + 1.0)
            {
                const double jetzt = cent(sp[spitze].hz, hz), schritt = zugabe > 0.0 ? std::min(4.0, lage + jetzt) : lage + jetzt;
                const double z = zug + static_cast<double>(spitze + 1) * basis.air().speedOfSound / (2.0 * sp[spitze].hz) * (std::exp2(schritt / 1200.0) - 1.0);
                if (z > basis.slideMaxM) break;
                const auto r = rasterBei(z);
                const auto sp1 = lumi::measure::peaksFrom(r);
                const auto o1 = orte(r, sp1, g, hz / 3.0, 1.2 * hz, 1.002);
                const double s1 = aufTaste(o1);
                if (spitze >= sp1.size() || s1 <= 0.0 || (zugabe > 0.0 && s1 > (1.0 + zugabe) * s0)) break;
                zug = z, sp = sp1, o = o1;
            }
        }
        if (spitze >= sp.size()) return;
        p.reg = static_cast<int>(spitze) + 1;
        p.spitzeCent = cent(sp[spitze].hz, hz);
        for (std::size_t i = 0; i + 1 < o.size(); ++i)
        {
            const Stelle &u = o[i], &v = o[i + 1];
            if (u.n != spitze || v.n != spitze || v.fl > u.fl * 1.003 || std::abs(cent(v.hz, u.hz)) > 5.0 || (u.hz - hz) * (v.hz - hz) > 0.0 || u.hz == v.hz)
                continue;
            const double t = (hz - u.hz) / (v.hz - u.hz), pm = u.pm + t * (v.pm - u.pm);
            if (p.s == 0.0 || pm < p.s) p.s = pm, p.fl = u.fl + t * (v.fl - u.fl);
        }
        p.aufTon = p.s > 0.0;
        if (!p.aufTon)
        {
            const Stelle t = talVon(o, spitze);
            if (t.pm <= 0.0) return;
            p.s = t.pm, p.fl = t.fl;
        }
        const double dauer = hz < 300.0 ? 6.0 : 4.0, druck = 3.4 * p.s;
        const auto lauf = [&](double fl) {
            Punkt q = p;
            BrassPerformance s = basis;
            s.lipTransverseStrength = g.a2(fl);
            BrassStroke a;
            a.chain = {{0.0, note, hz}};
            a.expression = 1.0;
            a.holdS = dauer + 1.0;
            a.rate = kRate;
            const BrassController st{{fl / hz}, {zug}, druck, 3.0};
            BrassInner innen;
            innen.rememberCup = true;
            std::vector<float> t;
            computeBrassToneControlled(s, a, st, t, static_cast<std::int64_t>(dauer * kRate), &innen);
            const lumi::measure::BrassRun m = lumi::measure::measureRun(innen, dauer, druck);
            q.steht = m.isFinite && m.isSteady && m.hz > 0.0 && std::abs(cent(m.hz, hz)) < 60.0;
            q.cent = m.hz > 0.0 ? cent(m.hz, hz) : 999.0;
            q.lk = m.sound.lk;
            q.fl = fl;
            return q;
        };
        Punkt u = lauf(p.fl), best = u;
        double x0 = std::log(p.fl), x1 = x0 - std::clamp(u.cent, -60.0, 60.0) / 1200.0 * 1.5;
        for (int i = 0; i < 6 && !(best.steht && std::abs(best.cent) < 3.0); ++i)
        {
            const Punkt v = lauf(std::exp(x1));
            if (v.steht && (!best.steht || std::abs(v.cent) < std::abs(best.cent))) best = v;
            const double steigung = std::abs(x1 - x0) > 1e-9 ? (v.cent - u.cent) / (x1 - x0) : 0.0;
            const double schritt = steigung > 50.0 ? -v.cent / steigung : -v.cent / 1200.0 * 1.5;
            x0 = x1, u = v;
            x1 += std::clamp(schritt, -0.05, 0.05);
        }
        p = best;
    });
    // Lautheit bei Stufe −3 dB ≈ dB(K) im ff − 94,6 (an den 35 Tasten von S291 G1 auf 0,2 LU); Taste 74 liegt bei 17,5
    std::ofstream md(ziel);
    REQUIRE(md.good());
    md << "# 34m-10g-2d Schnellprobe: Gesetze fuer a2, Posaune (LUMIVIZ_34M10G2D_GESETZE)\n\nLippe nach LW1 a; a2 = 1,1 · (1 + (bei / f_L)^(n·p))^(−1/p), p = 0: "
          "harter Knick. Je Zelle: S Pa (* Ton an der Schwelle nicht auf der Taste), Register, Spitze gegen Taste Cent, Lautheit bei Stufe −3 dB geschaetzt aus "
          "dB(K) im ff (LU; Taste 74 liegt bei 17,5; – = kein stehender Ton; in Klammern Cent, wenn ueber ±10).\n\n| bei : n : p | S / Gilbert B♭2 | leiseste | Spanne bis 74 |";
    for (const int t : tasten) md << " " << t << " |";
    md << "\n|---|---|---|---|";
    for (std::size_t i = 0; i < nt; ++i) md << "---|";
    md << "\n";
    for (std::size_t ig = 0; ig < ng; ++ig)
    {
        double lo = 1e9, s46 = 0.0;
        int loTaste = 0;
        std::string zellen;
        for (std::size_t i = 0; i < nt; ++i)
        {
            const Punkt& p = punkte[ig * nt + i];
            if (tasten[i] == 46) s46 = p.s;
            char t[120], c[24] = "";
            const double lu = p.lk - 94.6;
            if (p.steht && std::abs(p.cent) > 10.0) std::snprintf(c, sizeof c, " (%+.0f)", p.cent);
            if (p.steht)
                std::snprintf(t, sizeof t, " %.0f%s / %d / %+.0f / %.1f%s |", p.s, p.aufTon ? "" : "*", p.reg, p.spitzeCent, lu, c);
            else
                std::snprintf(t, sizeof t, " %.0f%s / %d / %+.0f / – |", p.s, p.aufTon ? "" : "*", p.reg, p.spitzeCent);
            if (p.steht ? lu < lo : true) lo = p.steht ? lu : -99.0, loTaste = tasten[i];
            zellen += t;
        }
        char t[160];
        std::snprintf(t, sizeof t, "| %g : %g : %g | %.2f | %d (%.1f) | %.1f |", gesetze[ig].bei, gesetze[ig].n, gesetze[ig].p, s46 / 944.0, loTaste, lo, 17.5 - lo);
        md << t << zellen << "\n";
    }
    MESSAGE("geschrieben: " << std::string(ziel));
}
