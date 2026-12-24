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

const Preset& templateValue(std::string_view name)
{
    for (const Preset& v : presets())
        if (v.name == name) return v;
    FAIL("no preset " << name);
    return presets().front();
}

/// Das Tal der Analyse an der genauen Eingangsimpedanz: Lippenfrequenz, Schwelle, Ton.
struct Place
{
    double lipHz = 0.0, pressurePa = 0.0, hz = 0.0;
};

/// Je Spitze (1 … ) das Tal; `ziel` > 0: die Spitze naechst diesem Ton (Alphorn: n · Fis1).
Place placeOfPeak(const BrassPerformance& s, std::size_t peak, double extra = 0.0)
{
    const std::vector<lumi::measure::PeakThreshold> je =
        lumi::measure::thresholdPerPeak(lumi::measure::gridOfBore(s, extra, 1400.0), lumi::measure::lipFrom(s));
    REQUIRE(je.size() >= peak);
    const lumi::measure::Threshold& w = je[peak - 1].threshold;
    REQUIRE(w.pressurePa > 0.0);
    return {w.lipHz, w.pressurePa, w.hz};
}

Place placeAtTone(const BrassPerformance& s, double target)
{
    const std::vector<lumi::measure::PeakThreshold> je =
        lumi::measure::thresholdPerPeak(lumi::measure::gridOfBore(s, 0.0, 1400.0), lumi::measure::lipFrom(s));
    const lumi::measure::PeakThreshold* best = nullptr;
    for (const auto& x : je)
        if (x.threshold.pressurePa > 0.0 && (!best || std::abs(std::log(x.peak.hz / target)) < std::abs(std::log(best->peak.hz / target)))) best = &x;
    REQUIRE(best != nullptr);
    return {best->threshold.lipHz, best->threshold.pressurePa, best->threshold.hz};
}

int firstKey(const BrassPerformance& s) { return s.keys.empty() ? s.noteMin : s.keys.front().note; }

/// Ein Ton mit fester Lippe (`lippeHz`), festem Druck und Zusatzlaenge; innere Groessen gemerkt.
std::vector<float> play(const BrassPerformance& s, double lipHz, double pressurePa, double durationS, BrassInner& inner, double extra = 0.0,
                          BrassStroke* modification = nullptr)
{
    BrassStroke a;
    a.chain = {{0.0, firstKey(s), lipHz}};
    a.expression = 0.5;
    a.holdS = durationS + 1.0;
    a.rate = kRate;
    if (modification != nullptr)
    {
        modification->chain.front().hz = lipHz;
        a = *modification;
    }
    inner.rememberCup = true;
    std::vector<float> t;
    BrassController st;
    st.lipPerNote.assign(a.chain.size(), 1.0);
    st.extra.assign(a.chain.size(), extra);
    st.pressurePa = pressurePa;
    computeBrassToneControlled(s, a, st, t, static_cast<std::int64_t>(durationS * kRate), &inner);
    return t;
}

/// Die Antwort einer Folge bei f im Fenster [von, bis) s mit Hann-Fenster.
Complex window(const std::vector<double>& x, double hz, double fromS, double toS)
{
    const auto i0 = static_cast<std::size_t>(fromS * kRate), i1 = std::min(x.size(), static_cast<std::size_t>(toS * kRate));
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
double levelAgainstTransfer(BrassPerformance s, const Place& o, double toHz, std::string& rows)
{
    s.beta = 0.0;
    BrassInner inner;
    (void)play(s, o.lipHz, 2.0 * o.pressurePa, 4.0, inner);
    const std::vector<double>& u = inner.flow;
    std::vector<double> p = inner.sum;
    // der Grundton: groesster Betrag des Flusses um den Ton der Analyse
    double f0 = o.hz, best = 0.0;
    for (double f = 0.97 * o.hz; f <= 1.03 * o.hz; f += 0.02)
    {
        const double b = std::abs(window(u, f, 3.0, 4.0));
        if (b > best)
        {
            best = b;
            f0 = f;
        }
    }
    const RadiationPerFlow target(wholeBore(s, 0.0), kRate, s.air());
    std::vector<Complex> uk, pk;
    double largestU = 0.0;
    for (int k = 1; k * f0 <= toHz; ++k)
    {
        uk.push_back(window(u, k * f0, 3.0, 4.0));
        pk.push_back(window(p, k * f0, 3.0, 4.0));
        largestU = std::max(largestU, std::abs(uk.back()));
    }
    double largest = 0.0;
    std::ostringstream o2;
    for (std::size_t k = 0; k < uk.size(); ++k)
    {
        if (std::abs(uk[k]) < 0.01 * largestU) continue;
        const double f = (k + 1) * f0;
        const double db = 20.0 * std::log10(std::abs(pk[k] / uk[k]) / std::abs(target(f)));
        o2 << " " << k + 1 << ": " << db;
        largest = std::max(largest, std::abs(db));
    }
    rows = "Grundton " + std::to_string(f0) + " Hz, dB je Teilton:" + o2.str();
    return largest;
}

double centroid(const std::vector<double>& t, double fromS, std::size_t n)
{
    const auto ab = static_cast<std::size_t>(fromS * kRate);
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

double rms(const std::vector<double>& t, double fromS, double toS)
{
    double e = 0.0;
    const auto i0 = static_cast<std::size_t>(fromS * kRate), i1 = static_cast<std::size_t>(toS * kRate);
    for (std::size_t i = i0; i < i1; ++i) e += t[i] * t[i];
    return std::sqrt(e / static_cast<double>(i1 - i0));
}

}  // namespace

TEST_CASE("InstrumentModels 34m-7b core lipReed: table; factory; presets; values there and back")
{
    const std::vector<std::string> names = cores().names();
    CHECK(std::find(names.begin(), names.end(), std::string(kCoreName)) != names.end());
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
    CHECK(templateValue("alphorn").performance.resonator == Resonator::Modal);
    CHECK(templateValue("trombone").performance.resonator == Resonator::Loop);
}

TEST_CASE("InstrumentModels 34m-2 IC test_gemeinsam: tube — cylinder open and closed; cone as a staircase; core hits Z(w)")
{
    const Air air;
    Bore b;
    b.sections = {{0.5, 0.01, 0.01}};
    b.losses = false;
    b.end = Termination::Ideal;
    const std::vector<ImpedanceMode> open = impedanceModes(b, 1200.0, false, 1.0);
    REQUIRE(open.size() >= 3);
    for (int n = 1; n <= 3; ++n) CHECK(open[static_cast<std::size_t>(n - 1)].hz == doctest::Approx(cylinderPeakHz(0.5, n, true)).epsilon(1e-5));
    b.end = Termination::Closed;
    const std::vector<ImpedanceMode> zu = impedanceModes(b, 1100.0, false, 1.0);
    REQUIRE(zu.size() >= 3);
    for (int n = 1; n <= 3; ++n) CHECK(zu[static_cast<std::size_t>(n - 1)].hz == doctest::Approx(cylinderPeakHz(0.5, n, false)).epsilon(1e-5));
    // mit Verlusten und Abstrahlung: tiefer — Endkorrektur 0,6133·a und die langsamere Welle der Wandverluste
    b.losses = true;
    b.end = Termination::Open;
    const std::vector<ImpedanceMode> real = impedanceModes(b, 1200.0, false, 1.0);
    const double f0 = air.speedOfSound / (4.0 * (0.5 + 0.6133 * 0.01));
    const double rv = 0.01 * std::sqrt(2.0 * kPi * f0 * air.density / air.viscosity);
    const double eps = (1.0 + (air.gamma - 1.0) / std::sqrt(air.prandtl)) / (std::sqrt(2.0) * rv);
    CHECK(real[0].hz == doctest::Approx(f0 / (1.0 + eps)).epsilon(1e-3));
    CHECK(real[0].q > 10.0);
    CHECK(real[0].q < 200.0);
    // ein Kegel: halbe Stufe aendert die Spitzen kaum
    Bore cone;
    cone.sections = {{0.6, 0.005, 0.03}};
    const std::vector<ImpedanceMode> k1 = impedanceModes(cone, 1500.0, false, 1.0);
    Bore cone2;
    cone2.sections = {{0.3, 0.005, 0.0175}, {0.3, 0.0175, 0.03}};
    const std::vector<ImpedanceMode> k2 = impedanceModes(cone2, 1500.0, false, 1.0);
    REQUIRE(k1.size() == k2.size());
    for (std::size_t i = 0; i < k1.size(); ++i) CHECK(k1[i].hz == doctest::Approx(k2[i].hz).epsilon(1e-3));
    // der Kern: Antwort auf einen Flussstoss gleich der Summe der Moden Σ C s/(s² + βs + ω²)
    TubeCore core(real, 48000.0);
    std::vector<double> p(48000);
    for (std::size_t i = 0; i < p.size(); ++i)
    {
        const double u = i == 0 ? 48000.0 : 0.0;
        p[i] = core.previous() + core.passThrough() * u;
        core.after(u);
    }
    for (const double f : {real[0].hz, 0.5 * (real[0].hz + real[1].hz)})
    {
        Complex s(0.0, 0.0);
        for (std::size_t i = 0; i < p.size(); ++i) s += p[i] * std::exp(Complex(0.0, -2.0 * kPi * f * i / 48000.0));
        s /= 48000.0;
        Complex z(0.0, 0.0);
        const Complex sw(0.0, 2.0 * kPi * f);
        for (const ImpedanceMode& m : real)
        {
            const double wn = 2.0 * kPi * m.hz;
            z += m.peak * wn / m.q * sw / (sw * sw + wn / m.q * sw + wn * wn);
        }
        CHECK(std::abs(s) == doctest::Approx(std::abs(z)).epsilon(0.02));
    }
}

TEST_CASE("InstrumentModels 34m-7b performance: keys; target tone; rest gap; beta_eff; blowing pressure")
{
    const BrassPerformance& p = templateValue("trombone").performance;
    const BrassPerformance& al = templateValue("alphorn").performance;
    const BrassPerformance& tr = templateValue("trumpet").performance;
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
    const auto gripOf = [&](int note) {
        for (const Key& t : tr.keys)
            if (t.note == note) return t.grip;
        return -2;
    };
    CHECK(gripOf(63) == 1);
    CHECK(gripOf(65) == 0);
    CHECK(gripOf(70) == 0);
    CHECK(gripOf(59) == 7);
    CHECK(gripOf(54) == 6);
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
    MESSAGE("beta_eff trombone 1st / 7th position " << effectiveBeta(p, 0.0) << " / " << effectiveBeta(p, kSlideConn88HM) << ", trumpet open / all valves "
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

TEST_CASE("InstrumentModels 34m-7b core against the analysis at three tones each: tone; threshold; level")
{
    struct Fall
    {
        std::string name;
        const BrassPerformance* performance;
        std::size_t peak;  ///< Posaune, Trompete: Spitze; Alphorn: Naturton
    };
    const BrassPerformance& p = templateValue("trombone").performance;
    const BrassPerformance& tr = templateValue("trumpet").performance;
    const BrassPerformance& al = templateValue("alphorn").performance;
    const std::vector<Fall> cases = {{"Posaune", &p, 2}, {"Posaune", &p, 4}, {"Posaune", &p, 6}, {"Trompete", &tr, 2}, {"Trompete", &tr, 4},
                                      {"Trompete", &tr, 6}, {"Alphorn", &al, 4}, {"Alphorn", &al, 10}, {"Alphorn", &al, 16}};
    struct Result
    {
        Place a;
        lumi::measure::CoreThreshold c;
        double level = 0.0;
        std::string rows;
    };
    std::vector<Result> e(cases.size());
    parallelJe(cases.size(), [&](std::size_t i) {
        const Fall& f = cases[i];
        const bool modal = f.performance->resonator == Resonator::Modal;
        e[i].a = modal ? placeAtTone(*f.performance, static_cast<double>(f.peak) * kFis1) : placeOfPeak(*f.performance, f.peak);
        const Place& a = e[i].a;
        e[i].c = modal ? lumi::measure::thresholdAtTone(*f.performance, a.lipHz, 0.0, a.hz, a.pressurePa / 4.0, 4.0 * a.pressurePa, 3.0)
                       : lumi::measure::coreThreshold(*f.performance, a.lipHz, 0.0, a.pressurePa / 4.0, 4.0 * a.pressurePa);
        e[i].level = levelAgainstTransfer(*f.performance, a, 6000.0, e[i].rows);
    });
    for (std::size_t i = 0; i < cases.size(); ++i)
    {
        const Fall& f = cases[i];
        const Result& r = e[i];
        const double factor = r.c.pressurePa / r.a.pressurePa;
        const double c = r.c.hz > 0.0 ? cent(r.c.hz, r.a.hz) : 1e9;
        MESSAGE(f.name << " " << f.peak << ": A " << r.a.pressurePa << " Pa at f_L " << r.a.lipHz << " Hz, tone " << r.a.hz << " Hz | core C/A "
                       << factor << ", tone " << c << " cents | level against the transfer at most " << r.level << " dB (" << r.rows << ")");
        CAPTURE(f.name);
        CAPTURE(f.peak);
        REQUIRE(r.c.pressurePa > 0.0);
        CHECK_FALSE(r.c.belowFrom);
        // §2.3: Posaune C/A 1,001–1,055, Ton +0,5 … +1,8 Cent; Trompete 0,984–1,008, −1,2 … +2,0; §10.2 Alphorn 1,008–1,039
        CHECK(factor >= 0.97);
        CHECK(factor <= 1.10);
        CHECK(std::abs(c) <= 4.0);
        // Rechenfassung 4 (S293): der Ton sitzt an der Resonanz, hohe Teiltoene laufen oefter um — die Daempfung der Huelle
        // cos²(πf/f_s) je Umlauf (J98) ist bei 5,6 kHz 1,2 dB; gemessen Trompete 1,11 / 1,13 / 1,20 dB, Posaune bis 0,75 dB, je am
        // hoechsten Teilton unter 6 kHz. Grenzen: an der Schleife ein Umlauf bei 6 kHz (1,4 dB), Alphorn (modal) 0,6 dB
        // SS1-1 a (S277): an der Trompete bekannte Abweichung bis 1,0 dB — die Huelle der Rechenfassung 3 setzt zwischen
        // zwei Stoessen das Mittel zweier Nachbarn an die Kante und daempft linear bis cos²(πf/f_s) je Umlauf (gemessen
        // 0,62 / 0,93 dB; Journal J98); Posaune und Alphorn weiter 0,6 dB
        CHECK(r.level <= (f.name == "Alphorn" ? 0.6 : 1.4));
    }
}

namespace
{
Values valuesFromEvidence(const Preset& v);  // unten, aus werte/blech_ic.txt
}

TEST_CASE("InstrumentModels 34m-7b behavior: brassiness; chain with slide; vibrato; growl; mutes; wah-wah")
{
    const BrassPerformance& p = templateValue("trombone").performance;
    const Place o4 = placeOfPeak(p, 4);
    // Schmettern (LR12 a, LR13 a; §7.3: Schwerpunkt an Spitze 4 bei 3 x Schwelle 838 statt 619 Hz mit β = 1,2)
    {
        BrassPerformance linear = p;
        linear.beta = 0.0;
        BrassInner with, without;
        (void)play(p, o4.lipHz, 3.0 * o4.pressurePa, 1.2, with);
        (void)play(linear, o4.lipHz, 3.0 * o4.pressurePa, 1.2, without);
        const double sm = centroid(with.sum, 0.8, 16384), so = centroid(without.sum, 0.8, 16384);
        MESSAGE("Brassiness at peak 4 at 3 x threshold: centroid " << sm << " Hz, linear " << so << " Hz");
        CHECK(sm > 1.1 * so);
    }
    // Kette mit Zug: zwei Noten, die zweite einen Ganzton tiefer ueber den Zug
    {
        const double wholeLength = length(p.bore.input) + p.bore.cylinderLengthM + length(p.bore.rest);
        const double z2 = wholeLength * (std::exp2(2.0 / 12.0) - 1.0);
        BrassStroke a;
        a.chain = {{0.0, 58, o4.lipHz}, {0.6, 56, o4.lipHz * std::exp2(-2.0 / 12.0)}};
        a.holdS = 1.2;
        a.rate = kRate;
        BrassController st{{1.0, 1.0}, {0.0, z2}, 2.0 * o4.pressurePa};
        const lumi::measure::BrassTone m = lumi::measure::measureBrassControlled(p, a, st, static_cast<std::int64_t>(1.3 * kRate));
        REQUIRE(m.isOscillating);
        MESSAGE("Chain: second note " << cent(m.playingHz, o4.hz * std::exp2(-2.0 / 12.0)) << " cents beside a whole tone below the first tone");
        CHECK(std::abs(cent(m.playingHz, o4.hz * std::exp2(-2.0 / 12.0))) < 15.0);
    }
    // Vibrato der Lippe moduliert den Ton
    {
        BrassStroke v;
        v.chain = {{0.0, 58, o4.lipHz}};
        v.holdS = 2.5;
        v.vibratoCent = 30.0;
        v.vibratoHz = 5.0;
        BrassInner inner;
        const std::vector<float> t = play(p, o4.lipHz, 2.0 * o4.pressurePa, 1.5, inner, 0.0, &v);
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
        g.chain = {{0.0, 58, o4.lipHz, true}};
        g.holdS = 2.0;
        BrassInner withG, withoutG;
        const std::vector<float> a = play(p, o4.lipHz, 2.0 * o4.pressurePa, 0.8, withG, 0.0, &g);
        const std::vector<float> b = play(p, o4.lipHz, 2.0 * o4.pressurePa, 0.8, withoutG);
        CHECK(a != b);
        BrassStroke d;
        d.chain = {{0.0, 58, o4.lipHz}};
        d.holdS = 2.0;
        d.dampers = 1;
        BrassInner withD, withoutD;
        (void)play(p, o4.lipHz, 2.0 * o4.pressurePa, 0.8, withD, 0.0, &d);
        (void)play(p, o4.lipHz, 2.0 * o4.pressurePa, 0.8, withoutD);
        MESSAGE("Cup with a fixed lip: " << 20.0 * std::log10(rms(withD.sum, 0.5, 0.8) / rms(withoutD.sum, 0.5, 0.8)) << " dB");
        CHECK(withD.sum != withoutD.sum);
    }
    // die Daempfer am gestimmten Instrument (wie gespielt): je Daempfer der Pegel gegen offen und die Verstimmung
    {
        const BrassPerformance g = performanceFrom(valuesFromEvidence(templateValue("trombone")));
        const std::vector<int> keys = {41, 46, 50, 53, 58, 62, 65, 70};
        struct Run
        {
            double lk = -200.0, cent = 1e9;
        };
        std::vector<Run> l(keys.size() * 12);
        parallelJe(l.size(), [&](std::size_t i) {
            const int note = keys[i / 12];
            const int d = static_cast<int>(i % 4) - 1;
            const double e = 0.5 * static_cast<double>(i / 4 % 3);
            BrassStroke x;
            x.chain = {{0.0, note, targetToneHz(g, note)}};
            x.expression = e;
            x.holdS = 5.0;
            x.dampers = d;
            BrassInner inner;
            inner.rememberCup = true;
            std::vector<float> t;
            computeBrassTone(g, x, t, 4 * kRate, &inner);
            const lumi::measure::BrassRun m = lumi::measure::measureRun(inner, 4.0, blowingPressure(g, note, e));
            l[i] = {m.sound.lk, m.hz > 0.0 ? cent(m.hz, targetToneHz(g, note)) : 1e9};
        });
        const char* names[] = {"straight", "cup", "harmon"};
        const char* st[] = {"pp", "mf", "ff"};
        for (std::size_t d = 1; d < 4; ++d)
            for (std::size_t k = 0; k < 3; ++k)
            {
                std::ostringstream o;
                std::vector<double> db;
                for (std::size_t n = 0; n < keys.size(); ++n)
                {
                    const Run &m = l[12 * n + 4 * k + d], &open = l[12 * n + 4 * k];
                    db.push_back(m.lk - open.lk);
                    o << " " << keys[n] << ": " << db.back() << " dB / " << m.cent << " Cent;";
                }
                std::sort(db.begin(), db.end());
                MESSAGE("Trombone tuned, " << std::string(names[d - 1]) << " " << std::string(st[k]) << " against open, median " << db[db.size() / 2] << " dB:" << o.str());
                CHECK(db[db.size() / 2] < 0.0);
            }
    }
    // Wah-Wah am Harmon: die Hand schliesst und oeffnet, der Pegel folgt
    {
        REQUIRE(p.dampers.size() >= 3);
        BrassStroke w;
        w.chain = {{0.0, 58, o4.lipHz}};
        w.holdS = 2.0;
        w.dampers = 2;
        w.wah = {{0.0, 0.0}, {0.55, 0.0}, {0.6, 1.0}};
        BrassStroke withoutWah = w;
        withoutWah.wah.clear();
        BrassInner with, without;
        (void)play(p, o4.lipHz, 2.0 * o4.pressurePa, 1.2, with, 0.0, &w);
        (void)play(p, o4.lipHz, 2.0 * o4.pressurePa, 1.2, without, 0.0, &withoutWah);
        const double zu = 20.0 * std::log10(rms(with.sum, 0.35, 0.55)), open = 20.0 * std::log10(rms(with.sum, 0.85, 1.05)),
                     always = 20.0 * std::log10(rms(without.sum, 0.85, 1.05));
        MESSAGE("Harmon Wah-Wah: closed " << zu << " dB, open " << open << " dB, without wah " << always << " dB");
        CHECK(open - zu > 3.0);
        CHECK(std::abs(open - always) < 1.5);
    }
}

TEST_CASE("InstrumentModels 34m-7b determinism across threads; inner quantity mouthpiecePressure through the core")
{
    const BrassPerformance& p = templateValue("trombone").performance;
    const BrassPerformance& al = templateValue("alphorn").performance;
    const Place op = placeOfPeak(p, 4), oa = placeAtTone(al, 8.0 * kFis1);
    std::vector<std::vector<float>> a(2), b(2);
    const auto compute = [&](std::size_t i, std::vector<float>& t) {
        BrassInner inner;
        t = i == 0 ? play(p, op.lipHz, 2.0 * op.pressurePa, 0.6, inner) : play(al, oa.lipHz, 2.0 * oa.pressurePa, 0.6, inner);
    };
    for (std::size_t i = 0; i < 2; ++i) compute(i, a[i]);
    parallelJe(2, [&](std::size_t i) { compute(i, b[i]); }, 2);
    for (std::size_t i = 0; i < 2; ++i) CHECK(a[i] == b[i]);
    // ueber den Kern mit gestimmten Werten (je Kurve ein Punkt: die Lippe am Tal der Analyse, Schwelle der Analyse)
    Values w = valuesOf(templateValue("trombone"));
    const int note = 58;
    const auto onePoint = [&](double x) {
        Curve k = curveFromPoints({{note, x}});
        k.evidenceLevel = EvidenceLevel::Calculation;
        k.origin = "Test";
        return k;
    };
    const double r = op.lipHz / targetToneHz(p, note);
    w.set(std::string(kLip), onePoint(r));
    w.set(std::string(kLipSoft), onePoint(r));
    w.set(std::string(kLipLoud), onePoint(r));
    w.set(std::string(kSlide), onePoint(0.0));
    w.set(std::string(kThreshold), onePoint(op.pressurePa));
    w.set(std::string(kEnd), onePoint(1e5));
    // 34m-8: die Lippe beginnt in Ruhe (Oeffnung 0, wie vor LR16 a neu), Nachklang 1 s
    for (const std::string_view n : {kOpening, kOpeningSoft, kOpeningLoud}) w.set(std::string(n), onePoint(0.0));
    w.set(std::string(kTail), onePoint(1.0));
    // BD1 a, BD3 a (S272): Staerke je Stufe linear, Dynamik 20 dB — der Fall spielt Stufe 0
    for (int s = 0; s < dynamics::kLevels; ++s) w.set(dynamics::levelName(s), onePoint(1.0 + dynamics::velocityLevelDb(s) / 20.0));
    w.set(std::string(dynamics::kDynamics), onePoint(20.0));
    w.set(std::string(kLipShare), onePoint(1.0));  // ST1-2 a (S282): geht nicht in den Ton ein
    const std::vector<std::string> f = sanitizeValues(coreType().table, w);
    REQUIRE_MESSAGE(f.empty(), (f.empty() ? std::string() : f.front()));
    std::vector<std::string> errorText;
    const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, w, &errorText);
    REQUIRE_MESSAGE(k != nullptr, (errorText.empty() ? std::string() : errorText.front()));
    ToneJob job = singleNote(note, targetToneHz(p, note), 0, 19200, 28800, 48000.0);
    InnerQuantities innerQuantities;
    innerQuantities.requested = {std::string(kInnerCup)};
    std::vector<float> t;
    k->compute(job, t, &innerQuantities);
    REQUIRE(innerQuantities.result.size() == 1);
    const std::vector<double>& cup = innerQuantities.result.front().values;
    REQUIRE(cup.size() == 28800);
    const BrassPerformance ps = performanceFrom(w);
    BrassStroke ka = strokeFrom(job, ps);
    ka.outputCup = true;
    std::vector<float> kt;
    computeBrassTone(ps, ka, kt, 28800);
    for (std::size_t i = 0; i + 240 < cup.size(); i += 997) CHECK(kt[i] == static_cast<float>(cup[i] / ps.outputReference));
    // der Ton klingt
    double e = 0.0;
    for (const float x : t) e += double(x) * x;
    CHECK(e > 0.0);
}

namespace
{

/// 34m-7c: ein Ton mit fester Steuerung (Lippe, Zusatzlaenge, Blasdruck), wie er fuer die Rechenzeit gemessen wird.
struct TimeCase
{
    std::string name;
    const BrassPerformance* performance = nullptr;
    BrassStroke stroke;
    BrassController controller;
    bool controlled = true;  ///< false: ueber den Weg der App (Kurven des Spiels, Expression je Frame, 34m-8)
};

Values valuesFromEvidence(const Preset& v);

std::vector<float> computeTimeCase(const TimeCase& f, double durationS)
{
    std::vector<float> t;
    if (!f.controlled)
    {
        computeBrassTone(*f.performance, f.stroke, t, static_cast<std::int64_t>(std::llround(durationS * kRate)));
        return t;
    }
    computeBrassToneControlled(*f.performance, f.stroke, f.controller, t, static_cast<std::int64_t>(std::llround(durationS * kRate)));
    return t;
}

/// Die Faelle der Rechenzeit: je Instrument ein ruhiger Ton, dazu die Posaune mit dem Zug zwischen den Saetzen (zwei Saetze
/// je Takt) und mit Harmon und halb geschlossener Hand (vier Saetze je Takt, der schwerste Fall der Schleife).
std::vector<TimeCase> timeCases()
{
    const BrassPerformance& p = templateValue("trombone").performance;
    const BrassPerformance& tr = templateValue("trumpet").performance;
    const BrassPerformance& al = templateValue("alphorn").performance;
    const double wholeLength = length(p.bore.input) + p.bore.cylinderLengthM + length(p.bore.rest);
    const double z2 = wholeLength * (std::exp2(2.0 / 12.0) - 1.0);
    const auto fall = [](std::string name, const BrassPerformance& s, const Place& o, double extra, int damper, bool handHalf) {
        TimeCase f;
        f.name = std::move(name);
        f.performance = &s;
        f.stroke.chain = {{0.0, firstKey(s), o.lipHz}};
        f.stroke.expression = 0.5;
        f.stroke.holdS = 10.0;
        f.stroke.rate = kRate;
        f.stroke.dampers = damper;
        if (handHalf) f.stroke.wah = {{0.0, 0.5}};
        f.controller.lipPerNote = {1.0};
        f.controller.extra = {extra};
        f.controller.pressurePa = 2.0 * o.pressurePa;
        return f;
    };
    const Place oz = placeOfPeak(p, 4, z2);
    // die Hand stets in Bewegung: Wah-Wah 4 Hz von zu nach offen und zurueck, ueber den ganzen Ton
    TimeCase moved = fall("Posaune, Zug zwei Halbtoene, Harmon mit Hand stets bewegt (Wah 4 Hz)", p, oz, z2, 2, true);
    moved.stroke.wah.clear();
    for (int k = 0; k <= 80; ++k) moved.stroke.wah.emplace_back(0.125 * k, k % 2 == 0 ? 0.0 : 1.0);
    // dazu der Zug stets in Bewegung: eine Kette von 8 Noten je Sekunde zwischen Zug zu und zwei Halbtoenen (der Zug
    // erreicht sein Ziel nicht ganz, er wandert fast jeden Takt)
    TimeCase chain = moved;
    chain.name = "Posaune, Kette 8 Noten je s ueber den Zug, Harmon mit Hand stets bewegt (schwerster Fall)";
    const Place o0 = placeOfPeak(p, 4);
    chain.stroke.chain.clear();
    chain.controller.lipPerNote.clear();
    chain.controller.extra.clear();
    for (int k = 0; k < 80; ++k)
    {
        const bool bottom = k % 2 == 1;
        chain.stroke.chain.push_back({0.125 * k, firstKey(p), bottom ? oz.lipHz : o0.lipHz});
        chain.controller.lipPerNote.push_back(1.0);
        chain.controller.extra.push_back(bottom ? z2 : 0.0);
    }
    // 34m-8 (S272): ueber den Weg der App mit den gestimmten Kurven aus werte/blech_ic.txt an der mittleren spielbaren
    // Taste — die Expression ruhend 0,5 und laufend (Crescendo 0 → 1 ueber 2 s: Blasdruck und Lippe je Frame)
    static const std::vector<BrassPerformance> tuned = [] {
        std::vector<BrassPerformance> v;
        for (const char* n : {"trombone", "trumpet", "alphorn"}) v.push_back(performanceFrom(valuesFromEvidence(templateValue(n))));
        return v;
    }();
    std::vector<TimeCase> app;
    const char* names[] = {"Posaune", "Trompete", "Alphorn (modal)"};
    for (std::size_t i = 0; i < tuned.size(); ++i)
    {
        const BrassPerformance& s = tuned[i];
        std::vector<int> keys;
        for (int n = s.noteMin; n <= s.noteMax; ++n)
            if (playable(s, n)) keys.push_back(n);
        const int note = keys[keys.size() / 2];
        // je Fall die Punkte der Spur Expression: ruhend 0,5 und 1 (ein Punkt), laufend konstant 0,5 (zwei gleiche Punkte:
        // der Rechenweg ohne Aenderung der Physik), laufend Crescendo 0 → 1
        const std::vector<std::pair<std::string, std::vector<LanePoint>>> kinds = {
            {"ruhend 0,5", {{0, 0.5}}},
            {"ruhend 1", {{0, 1.0}}},
            {"laufend konstant 0,5", {{0, 0.5}, {2 * kRate, 0.5}}},
            {"laufend (Crescendo 0 → 1)", {{0, 0.0}, {2 * kRate, 1.0}}}};
        for (const auto& [art, points] : kinds)
        {
            ToneJob isOpen = singleNote(note, targetToneHz(s, note), 0, static_cast<Frames>(10 * kRate), static_cast<Frames>(10 * kRate), kRate);
            isOpen.lanes = {Lane{std::string(lane::kExpression), points}};
            TimeCase f;
            f.name = std::string(names[i]) + " key " + std::to_string(note) + ", Weg der App, Expression " + art;
            f.performance = &s;
            f.stroke = strokeFrom(isOpen, s);
            f.controlled = false;
            app.push_back(std::move(f));
        }
    }
    std::vector<TimeCase> all = {fall("Posaune, Zug zu", p, placeOfPeak(p, 4), 0.0, -1, false),
            fall("Posaune, Zug zwei Halbtoene (zwei Saetze)", p, oz, z2, -1, false),
            fall("Posaune, Zug zwei Halbtoene, Harmon mit Hand halb (vier Saetze)", p, oz, z2, 2, true),
            moved,
            chain,
            fall("Trompete", tr, placeOfPeak(tr, 4), 0.0, -1, false),
            fall("Alphorn (modal)", al, placeAtTone(al, 8.0 * kFis1), 0.0, -1, false)};
    for (TimeCase& f : app) all.push_back(std::move(f));
    return all;
}

struct PathReset
{
    ~PathReset() { setTickPath(SimdSelection::Automatic); }
};

}  // namespace

TEST_CASE("InstrumentModels 34m-7c dot product with AVX bit for bit as scalar; on the FIR and on the whole tone")
{
    if (!avxPossible())
    {
        MESSAGE("this computer has no AVX - only the scalar path is computed");
        CHECK(std::string(tickPath()) == "scalar");
        return;
    }
    const PathReset back;
    CHECK(std::string(tickPath()) == "avx");
    // am Skalarprodukt: Laengen mit jedem Rest, die Laengen der Filter, Werte ueber viele Groessenordnungen
    std::uint64_t z = 0x9E3779B97F4A7C15ull;
    const auto random = [&] {
        z ^= z << 13;
        z ^= z >> 7;
        z ^= z << 17;
        const double u = static_cast<double>(z >> 11) / 9007199254740992.0;
        return (u - 0.5) * std::exp2(static_cast<double>(z % 41) - 20.0);
    };
    std::vector<double> a(2051), b(2051);
    for (double& x : a) x = random();
    for (double& x : b) x = random();
    for (std::size_t n : {0, 1, 2, 3, 4, 5, 7, 8, 15, 16, 17, 31, 32, 33, 511, 512, 513, 1023, 1024, 2047, 2048, 2051})
        for (std::size_t offset : {0, 1, 3})
        {
            if (n + offset > a.size()) continue;
            setTickPath(SimdSelection::Scalar);
            const double s = dotProduct(a.data() + offset, b.data(), n);
            setTickPath(SimdSelection::Avx);
            const double v = dotProduct(a.data() + offset, b.data(), n);
            CHECK_MESSAGE(s == v, "n " << n << ", offset " << offset << ": " << s << " against " << v);
            // gegen die Summe in long double der Reihe nach: nur Rundung
            long double exact = 0.0L, magnitude = 0.0L;
            for (std::size_t j = 0; j < n; ++j)
            {
                exact += static_cast<long double>(a[j + offset]) * b[j];
                magnitude += std::abs(static_cast<long double>(a[j + offset]) * b[j]);
            }
            CHECK(std::abs(static_cast<long double>(s) - exact) <= 1e-14L * magnitude);
            // das lineare Mischen zweier Filter (Zug, Hand)
            std::vector<double> ms(n), mv(n);
            setTickPath(SimdSelection::Scalar);
            mixLinear(a.data() + offset, b.data(), 0.3, ms.data(), n);
            setTickPath(SimdSelection::Avx);
            mixLinear(a.data() + offset, b.data(), 0.3, mv.data(), n);
            CHECK_MESSAGE(ms == mv, "Mixing n " << n << ", offset " << offset);
        }
    // an der Polbank: Laengen mit jedem Rest bis zur Bank des Alphorns; je Takt skalar gegen AVX, beide gegen
    // std::complex mit der Summe der Reihe nach (dieselben Zustaende, die Summe nur in anderer Reihenfolge gerundet)
    for (std::size_t n : {0, 1, 3, 4, 5, 8, 113})
    {
        std::vector<Complex> pol(n), weight(n);
        for (std::size_t k = 0; k < n; ++k)
        {
            const double r = 0.999 - 0.01 * std::abs(random()) / std::exp2(20.0), w = 2.0 * kPi * (0.001 + 0.4 * static_cast<double>(k) / 113.0);
            pol[k] = std::polar(r, w);
            weight[k] = Complex(random(), random());
        }
        PoleBank bs(pol, weight), bv(pol, weight);
        std::vector<Complex> stateVector(n, Complex(0.0, 0.0));
        bool same = true, isNear = true;
        for (int t = 0; t < 4000; ++t)
        {
            const double e = t < 2000 ? random() : 0.0;
            setTickPath(SimdSelection::Scalar);
            const double s = bs.step(e);
            setTickPath(SimdSelection::Avx);
            const double v = bv.step(e);
            double r = 0.0, magnitude = 0.0;
            for (std::size_t k = 0; k < n; ++k)
            {
                stateVector[k] = pol[k] * stateVector[k] + e;
                const double x = 2.0 * (weight[k] * stateVector[k]).real();
                r += x;
                magnitude += std::abs(x);
            }
            same = same && s == v;
            isNear = isNear && std::abs(s - r) <= 1e-13 * magnitude;
        }
        CHECK_MESSAGE(same, "Polbank " << n << " poles: scalar against AVX");
        CHECK_MESSAGE(isNear, "Polbank " << n << " poles: against std::complex");
        CHECK(bs.size() == n);
    }
    // am ganzen Ton: jede Art der Schleife und der modale Weg
    for (const TimeCase& f : timeCases())
    {
        setTickPath(SimdSelection::Scalar);
        CHECK(std::string(tickPath()) == "scalar");
        const std::vector<float> s = computeTimeCase(f, 0.4);
        setTickPath(SimdSelection::Avx);
        const std::vector<float> v = computeTimeCase(f, 0.4);
        double e = 0.0;
        for (const float x : s) e += double(x) * x;
        CHECK_MESSAGE(e > 0.0, f.name);
        CHECK_MESSAGE(s == v, f.name);
    }
}

TEST_CASE("InstrumentModels 34m-7c measurement case compute time (LUMIVIZ_34M7C_ZEIT)")
{
    const char* target = std::getenv("LUMIVIZ_34M7C_ZEIT");
    if (!target || !*target)
    {
        MESSAGE("LUMIVIZ_34M7C_ZEIT=<datei.md> not set — nothing measured");
        return;
    }
    const PathReset back;
    const char* timesText = std::getenv("LUMIVIZ_34M7C_MAL");
    const int times = timesText && *timesText ? std::max(1, std::atoi(timesText)) : 3;
    constexpr double durationS = 2.0;
    std::ofstream md(target);
    REQUIRE(md.good());
    md << "# 34m-7c Rechenzeit der Klasse 7 (Messfall LUMIVIZ_34M7C_ZEIT)\n\n"
       << "Je Fall ein Ton von " << durationS << " s auf einem Thread (die Vorbereitung vorher einmal, sie ist gemerkt), "
       << times << " Runden, die Wege abwechselnd; je Weg die kleinste Zeit. AVX moeglich: " << (avxPossible() ? "ja" : "nein") << ".\n\n"
       << "| Fall | skalar s | skalar % Echtzeit | AVX s | AVX % Echtzeit | skalar / AVX |\n|---|---|---|---|---|---|\n";
    for (const TimeCase& f : timeCases())
    {
        (void)computeTimeCase(f, 0.05);  // Vorbereitung gemerkt
        double best[2] = {1e300, 1e300};
        for (int r = 0; r < times; ++r)
            for (int w = 0; w < 2; ++w)
            {
                if (w == 1 && !avxPossible()) continue;
                setTickPath(w == 0 ? SimdSelection::Scalar : SimdSelection::Avx);
                const auto t0 = std::chrono::steady_clock::now();
                const std::vector<float> t = computeTimeCase(f, durationS);
                const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                CHECK(t.size() == static_cast<std::size_t>(durationS * kRate));
                best[w] = std::min(best[w], s);
            }
        const double ps = 100.0 * best[0] / durationS, pa = 100.0 * best[1] / durationS;
        md << "| " << f.name << " | " << best[0] << " | " << ps << " | " << (avxPossible() ? best[1] : 0.0) << " | " << (avxPossible() ? pa : 0.0) << " | "
           << (avxPossible() ? best[0] / best[1] : 0.0) << " |\n";
        md.flush();
        MESSAGE(f.name << ": scalar " << ps << " %, AVX " << pa << " % of real time");
    }
    MESSAGE("written: " << target);
}

TEST_CASE("InstrumentModels 34m-7d tuner at two keys each: pp; mf; ff to ±10 cents; threshold; end; curves")
{
    struct Fall
    {
        std::string templateValue;
        std::vector<int> keys;
    };
    // Posaune B♭2 und F3 (der Zug stimmt); Trompete F4 (offen) und C5 (Griff 1); Alphorn Naturtoene 8 und 12
    const std::vector<Fall> cases = {{"trombone", {46, 53}}, {"trumpet", {65, 72}}, {"alphorn", {66, 73}}};
    for (const Fall& f : cases)
    {
        const BrassPerformance& s = templateValue(f.templateValue).performance;
        std::vector<lumi::measure::BrassKeyReport> report;
        const lumi::measure::BrassTuning st = lumi::measure::brassTuning(s, f.keys, &report);
        REQUIRE(report.size() == f.keys.size());
        for (const lumi::measure::BrassKeyReport& r : report)
        {
            INFO(f.templateValue << " key " << r.note);
            CHECK(r.thresholdPa > 0.0);
            // am Alphorn erreicht der Ton an der Schwelle nicht jeden Naturton (am 8. nicht, §6.2): dann vom Tal aus
            if (f.templateValue != "alphorn") CHECK(r.placeOnTone);
            for (std::size_t k = 0; k < 3; ++k)
            {
                INFO("Strength " << k);
                CHECK(r.strength[k].isSteady);
                CHECK(std::abs(r.strength[k].cent) <= 10.0);
            }
            CHECK(r.endPa >= r.strength[1].pressurePa);
            CHECK(r.strength[0].levelDbA < r.strength[2].levelDbA);
            MESSAGE(f.templateValue << " " << r.note << ": Register " << r.peak << ", extra " << r.extraM << " m, S " << r.thresholdPa << " Pa, Cent pp/mf/ff "
                              << r.strength[0].cent << " / " << r.strength[1].cent << " / " << r.strength[2].cent << ", dB(A) " << r.strength[0].levelDbA << " … "
                              << r.strength[2].levelDbA << ", end " << r.endFactor << " S (" << r.endReason << "), " << r.seconds << " s");
        }
        for (const Curve* k : {&st.lip, &st.lipSoft, &st.lipLoud, &st.tension, &st.threshold, &st.end}) CHECK(k->points.size() == f.keys.size());
        // die gestimmten Werte spielen den Ton ueber den Kern: mf auf der Taste
        BrassPerformance g = s;
        g.lipPerNote = st.lip;
        g.lipPerNoteSoft = st.lipSoft;
        g.lipPerNoteLoud = st.lipLoud;
        g.slidePerNote = st.tension;
        g.thresholdPerNote = st.threshold;
        g.endPerNote = st.end;
        const int note = f.keys.front();
        BrassStroke a;
        a.chain = {{0.0, note, targetToneHz(g, note)}};
        a.expression = 0.5;
        a.holdS = 5.0;
        CHECK(blowingPressure(g, note, 0.5) == doctest::Approx(report.front().strength[1].pressurePa).epsilon(1e-9));
        BrassInner inner;
        std::vector<float> t;
        computeBrassTone(g, a, t, 4 * kRate, &inner);
        const lumi::measure::BrassTone m = lumi::measure::measureBrassTone(inner, a, 4 * kRate);
        REQUIRE(m.isOscillating);
        MESSAGE(f.templateValue << " " << note << " through the core at mf: " << cent(m.playingHz, targetToneHz(g, note)) << " Cent");
        CHECK(std::abs(cent(m.playingHz, targetToneHz(g, note))) <= 10.0);
    }
}

TEST_CASE("InstrumentModels 34m-7d measurement case tuner over the key range (LUMIVIZ_34M7D_MESSUNG)")
{
    const char* target = std::getenv("LUMIVIZ_34M7D_MESSUNG");
    if (!target || !*target)
    {
        MESSAGE("LUMIVIZ_34M7D_MESSUNG=<datei.md> not set — nothing measured (LUMIVIZ_34M7D_NUR=trombone,trumpet,alphorn)");
        return;
    }
    const char* textOnly = std::getenv("LUMIVIZ_34M7D_NUR");
    const std::string only = textOnly ? textOnly : "";
    std::ofstream md(target);
    REQUIRE(md.good());
    md << "# 34m-7d Stimmer der Rechenfassung 2 ueber den Umfang (Messfall LUMIVIZ_34M7D_MESSUNG)\n\n"
       << "Je Taste: Register, Zug bzw. Griff, Schwelle S an der gestimmten mf-Lippe (BS2 a; * = kein Ort auf der Taste, das Kennfeld vom Tal aus), je Staerke "
          "der Ton gegen die Taste (Cent), der Pegel in 1 m (dB(A)), die Zeit bis zum halben Hub ohne Anstoss und die Stellen "
          "des Kennfelds (stehend / davon ±10 Cent); das Ende der Kennlinie in Vielfachen von S.\n";
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        if (!only.empty() && only.find(name) == std::string::npos) continue;
        const BrassPerformance& s = templateValue(name).performance;
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<lumi::measure::BrassKeyReport> report;
        (void)lumi::measure::brassTuning(s, {}, &report);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        md << "\n## " << name << "\n\nGestimmt in " << seconds << " s auf " << kPoolMax << " Threads.\n\n"
           << "| Taste | Hz | Reg. | Zusatz m | Tal Cent | S Pa | pp Cent | mf Cent | ff Cent | pp dB(A) | mf dB(A) | ff dB(A) | halb pp / mf / ff s | Stellen pp / mf / ff | Ende |\n"
           << "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        std::array<int, 3> carries = {0, 0, 0};
        std::array<double, 3> lo = {1e9, 1e9, 1e9}, hi = {-1e9, -1e9, -1e9};
        std::array<std::string, 3> rejected;
        for (const lumi::measure::BrassKeyReport& r : report)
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
                    ++carries[k];
                    lo[k] = std::min(lo[k], r.strength[k].levelDbA);
                    hi[k] = std::max(hi[k], r.strength[k].levelDbA);
                }
                else
                    rejected[k] += " " + std::to_string(r.note);
            }
            md.flush();
        }
        md << "\n";
        const std::string st[3] = {"pp", "mf", "ff"};
        for (std::size_t k = 0; k < 3; ++k)
        {
            md << "- " << st[k] << ": " << carries[k] << " of " << report.size() << " Tasten auf ±10 Cent; nicht:" << (rejected[k].empty() ? " –" : rejected[k])
               << "; Pegel ueber die tragenden " << hi[k] - lo[k] << " dB(A)\n";
            MESSAGE(name << " " << st[k] << ": " << carries[k] << " / " << report.size() << " to ±10 cents, not:" << rejected[k]);
        }
        MESSAGE(name << ": tuned in " << seconds << " s");
        md.flush();
    }
    MESSAGE("written: " << std::string(target));
}

// --- 34m-7f: die Bezugsdatei werte/blech_ic.txt der Rechenfassung 2 ---------------------------------------------------

namespace
{

constexpr std::int64_t kFingerprintFrames = 28800;  // 0,6 s bei 48 kHz, wie der Beleg der Rechenfassung 1

std::string hexOf(double x)
{
    std::uint64_t b = 0;
    std::memcpy(&b, &x, sizeof b);
    char t[32];
    std::snprintf(t, sizeof t, "%016llx", static_cast<unsigned long long>(b));
    return t;
}

double fromHex(const std::string& h)
{
    const std::uint64_t b = std::stoull(h, nullptr, 16);
    double x = 0.0;
    std::memcpy(&x, &b, sizeof x);
    return x;
}

std::filesystem::path referenceFile() { return testpaths::folder() / "werte" / "blech_ic.txt"; }

const std::vector<std::string>& tunedNames()
{
    static const std::vector<std::string> n = {std::string(kLip),     std::string(kLipSoft),    std::string(kLipLoud),
                                               std::string(kSlide),       std::string(kThreshold),      std::string(kEnd),
                                               std::string(kOpening),  std::string(kOpeningSoft), std::string(kOpeningLoud),
                                               std::string(kTail)};
    static const std::vector<std::string> withVelocityLevels = [] {
        std::vector<std::string> v = n;
        for (int k = 0; k < dynamics::kLevels; ++k) v.push_back(dynamics::levelName(k));  // BD1 a (S272)
        v.emplace_back(dynamics::kDynamics);                                                  // BD3 a
        v.emplace_back(kLipShare);                                                      // ST1-2 a (S282)
        return v;
    }();
    return withVelocityLevels;
}

/// Die Bezugsdatei: Abdruecke, je Instrument und gestimmtem Wert die Punkte.
struct Evidence
{
    std::map<std::string, std::string> fingerprint;
    std::map<std::string, std::string> referenceLv;  ///< 34m-9 (NT1 a): je Instrument der Bezug als Hex der 64 Bit
    std::map<std::string, std::map<std::string, std::vector<NoteValue>>> curves;
};

const Evidence& evidence()
{
    static const Evidence b = [] {
        Evidence r;
        std::ifstream f(referenceFile());
        std::string row;
        while (std::getline(f, row))
        {
            std::istringstream z(row);
            std::string art, name;
            z >> art >> name;
            if (art == "abdruck" || art == "bezugLv")
            {
                std::string value;
                z >> value;
                (art == "abdruck" ? r.fingerprint : r.referenceLv)[name] = value;
            }
            else if (art == "kurve")
            {
                std::string which, hex;
                int note = 0;
                z >> which >> note >> hex;
                r.curves[name][which].push_back(NoteValue{note, fromHex(hex)});
            }
        }
        return r;
    }();
    return b;
}

/// Die Werte einer Vorlage mit der Stimmung aus der Datei (Bezug 1).
Values valuesFromEvidence(const Preset& v)
{
    Values w = valuesOf(v);
    for (const std::string& n : tunedNames())
    {
        Curve k;
        k.points = evidence().curves.at(v.name).at(n);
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
std::vector<std::pair<std::string, BrassStroke>> fingerprintCases(const std::string& name, const BrassPerformance& s)
{
    std::vector<int> keys;
    for (int n = s.noteMin; n <= s.noteMax; ++n)
        if (playable(s, n)) keys.push_back(n);
    const std::size_t im = keys.size() / 2;
    const int low = keys.front(), center = keys[im], high = keys.back();
    const auto tone = [&](int note, double e) {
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
    } steps[] = {{"e0", 0.0}, {"e05", 0.5}, {"e1", 1.0}};
    for (const int n : {low, center, high})
        for (const auto& st : steps) f.emplace_back(basis + std::to_string(n) + "_" + st.name, tone(n, st.e));
    const std::string m = basis + std::to_string(center);
    BrassStroke a = tone(center, 0.5);
    a.vibratoCent = 20.0;
    a.vibratoHz = 5.5;
    f.emplace_back(m + "_vibrato", a);
    a = tone(center, 0.5);
    a.pitchCent = -50.0;
    f.emplace_back(m + "_bend", a);
    a = tone(center, 0.5);
    const int before = keys[im - 2];
    a.chain.push_back({0.2, before, targetToneHz(s, before)});
    f.emplace_back(m + "_kette", a);
    a = tone(center, 0.5);
    a.end = EndKind::Fall;
    f.emplace_back(m + "_fall", a);
    a.end = EndKind::Doit;
    f.emplace_back(m + "_doit", a);
    a = tone(center, 0.5);
    a.chain.front().growl = true;
    f.emplace_back(m + "_growl", a);
    // BD1 a, BD3 a (S272): die Anschlagstufe ueber den Auftrag — −6 dB ueber der Dynamik, −30 dB darunter (Rest als Pegel)
    for (const int velocityLevel : {-6, -30})
    {
        const ToneJob isOpen = singleNote(center, targetToneHz(s, center), velocityLevel, static_cast<Frames>(0.4 * kRate), static_cast<Frames>(0.4 * kRate), kRate);
        f.emplace_back(m + "_stufe" + std::to_string(-velocityLevel), strokeFrom(isOpen, s));
    }
    if (s.resonator == Resonator::Loop)
        for (std::size_t d = 0; d < s.dampers.size(); ++d)
        {
            a = tone(center, 0.5);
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

std::string fingerprintOf(const BrassPerformance& s, const BrassStroke& a)
{
    std::vector<float> t;
    computeBrassTone(s, a, t, kFingerprintFrames);
    return fingerprint(t);
}

}  // namespace

namespace
{

/// Was der Waechter an einer Taste bei einer Staerke hoert.
struct Heard
{
    int note = 0;
    std::size_t strength = 0;  ///< 0 pp, 1 mf, 2 ff
    bool isSteady = false;
    double cent = 0.0, la = -200.0;
};

/// Die gestimmten Werte einer Vorlage, wie sie der Stimmer liefert (der Weg von `InstrumentTuneTool`).
Values tuned(const Preset& v)
{
    Values w = valuesOf(v);
    const std::vector<std::string>& names = tunedNames();
    const lumi::measure::TunedValues g = lumi::measure::brassTuner().tune(cores(), w, names);
    REQUIRE(g.size() == names.size());
    for (const auto& [name, value] : g) w.set(name, value);
    const std::vector<std::string> f = sanitizeValues(coreType().table, w);
    REQUIRE_MESSAGE(f.empty(), (f.empty() ? std::string() : f.front()));
    return w;
}

/// Jede spielbare Taste bei pp, mf, ff ueber den Kern (Blasdruck nach LR14 a aus den gestimmten Kurven), gemessen wie der
/// Stimmer: der Ton steht (Hub im Kessel ueber dem halben Blasdruck, das letzte Fenster von 0,6 s gegen das 1,2 s davor auf
/// 3 %), Grundton und Pegel in 1 m aus `BlechMessung`.
std::vector<Heard> hearKeyRange(const BrassPerformance& s)
{
    std::vector<Heard> h;
    for (int note = s.noteMin; note <= s.noteMax; ++note)
        if (playable(s, note))
            for (std::size_t k = 0; k < 3; ++k) h.push_back({note, k});
    const bool modal = s.resonator == Resonator::Modal;
    parallelJe(h.size(), [&](std::size_t i) {
        Heard& g = h[i];
        const double target = targetToneHz(s, g.note);
        const double duration = modal ? 12.0 : (target < 300.0 ? 6.0 : 4.0);
        BrassStroke a;
        a.chain = {{0.0, g.note, target}};
        a.expression = 0.5 * static_cast<double>(g.strength);
        a.holdS = duration + 1.0;
        a.rate = kRate;
        BrassInner inner;
        inner.rememberCup = true;
        std::vector<float> t;
        computeBrassTone(s, a, t, static_cast<std::int64_t>(duration * kRate), &inner);
        const lumi::measure::BrassRun l = lumi::measure::measureRun(inner, duration, blowingPressure(s, g.note, a.expression));
        if (l.hz <= 0.0) return;
        g.cent = cent(l.hz, target);
        g.isSteady = l.isSteady;
        g.la = l.sound.la;
    });
    return h;
}

/// Die Befunde: Taste und Staerke, an denen der Ton nicht steht oder ±10 Cent verfehlt, und Tasten, an denen der Pegel
/// nicht pp < mf < ff steigt (Staerke 3).
std::vector<std::pair<int, std::size_t>> findings(const std::vector<Heard>& h)
{
    std::vector<std::pair<int, std::size_t>> b;
    for (const Heard& g : h)
        if (!g.isSteady || std::abs(g.cent) > 10.0) b.emplace_back(g.note, g.strength);
    for (std::size_t i = 0; i + 2 < h.size(); i += 3)
        if (h[i].isSteady && h[i + 1].isSteady && h[i + 2].isSteady && !(h[i].la < h[i + 1].la && h[i + 1].la < h[i + 2].la)) b.emplace_back(h[i].note, 3);
    return b;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-7e guard: every key of the range speaks (WB1 a) and it is red with detuned values")
{
    // die bekannten Abweichungen mit Wert (Messfall 34m-7d): Taste, Staerke (3 = Pegel nicht steigend), erwartete Cent
    // (NaN = steht nicht bzw. Pegel), Grund
    struct Known
    {
        std::string templateValue;
        int note;
        std::size_t strength;
        double cent;
        std::string reason;
    };
    const std::vector<Known> known = {
        // S293 (Rechenfassung 4): Trompete H3 mit Griff 123 (bis S292 +15,6 / +12,3 Cent) liegt jetzt auf ±10 Cent (LF2 a)
        {"alphorn", 80, 3, std::numeric_limits<double>::quiet_NaN(), "18. Naturton: mf und ff beide am Deckel 25 kPa (BF2 a)"},
        // S277 (34m-10c, SS1 a): Posaune D5 „ff am Ende der Kennlinie leiser als mf“ (§9.7 Punkt 5) besteht nicht mehr —
        // mit der Stossregel nach der Flaechenregel waechst das ff dort (dynamicRange 6,2 → 9,1 dB)
    };
    BrassPerformance detuned;
    for (const Preset& v : presets())
    {
        const auto t0 = std::chrono::steady_clock::now();
        const Values w = tuned(v);
        const double tuningS = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        // die Stimmung Bit fuer Bit wie in werte/blech_ic.txt (34m-7f; neu schreiben mit LUMIVIZ_BLECH_BEZUG_SCHREIBEN=1)
        for (const std::string& n : tunedNames())
        {
            INFO(v.name << " " << n);
            REQUIRE(evidence().curves.count(v.name) == 1);
            CHECK(std::get<Curve>(*w.find(n)).points == evidence().curves.at(v.name).at(n));
        }
        const BrassPerformance s = performanceFrom(w);
        const std::vector<Heard> h = hearKeyRange(s);
        const std::vector<std::pair<int, std::size_t>> b = findings(h);
        MESSAGE(v.name << ": tuned in " << tuningS << " s, " << h.size() / 3 << " keys, " << b.size() << " findings");
        for (const auto& [note, strength] : b)
        {
            const auto matches = std::find_if(known.begin(), known.end(),
                                              [&](const Known& k) { return k.templateValue == v.name && k.note == note && k.strength == strength; });
            const auto heard = std::find_if(h.begin(), h.end(), [&](const Heard& g) { return g.note == note && g.strength == std::min<std::size_t>(strength, 2); });
            INFO(v.name << " key " << note << " strength " << strength << ": stands " << heard->isSteady << ", " << heard->cent << " Cent");
            REQUIRE_MESSAGE(matches != known.end(), "unknown deviation");
            MESSAGE("known: " << v.name << " " << note << " / " << strength << " — " << matches->reason << ", " << heard->cent << " Cent");
            if (!std::isnan(matches->cent)) CHECK(std::abs(heard->cent - matches->cent) <= 5.0);
        }
        // jede bekannte Abweichung besteht noch (sonst ist sie zu streichen)
        for (const Known& k : known)
            if (k.templateValue == v.name)
            {
                INFO(k.templateValue << " " << k.note << " / " << k.strength << " (" << k.reason << ")");
                CHECK(std::find(b.begin(), b.end(), std::make_pair(k.note, k.strength)) != b.end());
            }
        if (v.name == "trombone") detuned = s;
    }
    // rot bei absichtlich verstimmten Werten: die Lippe im mf an jeder Taste der Posaune um 5 % hoeher
    for (NoteValue& p : detuned.lipPerNote.points) p.value *= 1.05;
    const std::vector<std::pair<int, std::size_t>> rot = findings(hearKeyRange(detuned));
    std::size_t mf = 0;
    for (const auto& [note, strength] : rot)
        if (strength == 1) ++mf;
    MESSAGE("detuned (lip at mf +5 %): " << mf << " findings at mf");
    CHECK(mf > 10);
}


TEST_CASE("InstrumentModels 34m-7f core lipReed: write the reference file anew (LUMIVIZ_BLECH_BEZUG_SCHREIBEN=1)")
{
    const char* an = std::getenv("LUMIVIZ_BLECH_BEZUG_SCHREIBEN");
    if (!an || std::string(an) != "1")
    {
        MESSAGE("LUMIVIZ_BLECH_BEZUG_SCHREIBEN=1 tunes all three instruments (about 2½ min) and writes werte/blech_ic.txt anew");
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
    std::vector<std::string> curves, fingerprints, references;
    for (const Preset& v : presets())
    {
        const auto start = std::chrono::steady_clock::now();
        Values w = tuned(v);
        w.set(std::string(kReference), 1.0);
        {
            // 34m-9 (NT1 a): der Bezug an der mittleren spielbaren Taste, wie ihn InstrumentTuneTool --reference setzt
            std::vector<std::string> errorText;
            const double reference = normalizeByTable(cores(), kCoreName, w, &errorText);
            REQUIRE_MESSAGE(errorText.empty(), (errorText.empty() ? std::string() : errorText.front()));
            char z[200];
            std::snprintf(z, sizeof z, "bezugLv %s %s %.17g", v.name.c_str(), hexOf(reference).c_str(), reference);
            references.emplace_back(z);
        }
        for (const std::string& n : tunedNames())
            for (const NoteValue& p : std::get<Curve>(*w.find(n)).points)
            {
                char z[200];
                std::snprintf(z, sizeof z, "kurve %s %s %d %s %.17g", v.name.c_str(), n.c_str(), p.note, hexOf(p.value).c_str(), p.value);
                curves.emplace_back(z);
            }
        const BrassPerformance s = performanceFrom(w);
        for (const auto& [name, a] : fingerprintCases(v.name, s)) fingerprints.push_back("abdruck " + name + " " + fingerprintOf(s, a));
        MESSAGE(v.name << ": tuned in " << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() << " s");
    }
    for (const auto* list : {&fingerprints, &references, &curves})
        for (const std::string& z : *list) o << z << "\n";
    std::ofstream f(referenceFile(), std::ios::binary);
    f << o.str();
    REQUIRE(f.good());
    MESSAGE("written: " << referenceFile().string() << " (" << fingerprints.size() << " fingerprints, " << curves.size() << " curve points)");
}

TEST_CASE("InstrumentModels 34m-7f core lipReed: the fingerprints from werte/blech_ic.txt bit for bit")
{
    std::size_t checked = 0;
    for (const Preset& v : presets())
    {
        const BrassPerformance s = performanceFrom(valuesFromEvidence(v));
        for (const auto& [name, a] : fingerprintCases(v.name, s))
        {
            CAPTURE(name);
            REQUIRE(evidence().fingerprint.count(name) == 1);
            CHECK(fingerprintOf(s, a) == evidence().fingerprint.at(name));
            ++checked;
        }
    }
    CHECK(checked == evidence().fingerprint.size());
    // 34m-9 (NT1 a): der Bezug an der mittleren spielbaren Taste Bit fuer Bit wie die Zeilen bezugLv
    const std::map<std::string, int> center = {{"trombone", 54}, {"trumpet", 68}, {"alphorn", 61}};
    for (const Preset& v : presets())
    {
        CAPTURE(v.name);
        const Values w = valuesFromEvidence(v);
        CHECK(middlePlayableKey(coreType(), w) == center.at(v.name));
        REQUIRE_MESSAGE(evidence().referenceLv.count(v.name) == 1, "bezugLv missing — LUMIVIZ_BLECH_BEZUG_SCHREIBEN=1");
        CHECK(hexOf(normalizeByTable(cores(), kCoreName, w)) == evidence().referenceLv.at(v.name));
    }
    // ueber den Kern: dieselbe Mitte bei Stufe 0 wie direkt (Expression ohne Spur 1, SK4 a)
    const Preset& p = templateValue("trombone");
    const Values w = valuesFromEvidence(p);
    std::vector<std::string> errorText;
    const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, w, &errorText);
    REQUIRE_MESSAGE(k != nullptr, (errorText.empty() ? std::string() : errorText.front()));
    const BrassPerformance s = performanceFrom(w);
    ToneJob job = singleNote(58, targetToneHz(s, 58), 0, 19200, kFingerprintFrames, 48000.0);
    std::vector<float> viaCore, direct;
    k->compute(job, viaCore);
    computeBrassTone(s, strokeFrom(job, s), direct, kFingerprintFrames);
    CHECK(fingerprint(viaCore) == fingerprint(direct));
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
struct TargetTone
{
    int note = 0;
    std::size_t strength = 0;
    double pressure = 0.0;
    lumi::measure::BrassRun run;
    double cent = 0.0;     ///< Grundton der Messkette
    double centYin = 0.0;  ///< unabhaengig: YIN am abgestrahlten Druck (`messeBlechTon`)
    bool yin = false;
};

}  // namespace

TEST_CASE("InstrumentModels 34m-7f measurement case target quantities from 34m-6 on the built core (LUMIVIZ_34M_MESSUNG)")
{
    const char* target = std::getenv("LUMIVIZ_34M_MESSUNG");
    if (!target || !*target)
    {
        MESSAGE("LUMIVIZ_34M_MESSUNG=<datei.md> not set — nothing measured");
        return;
    }
    std::ofstream md(target);
    REQUIRE(md.good());
    md << "# 34m-7f Zielgroessen aus 34m-6 am gebauten Kern (Messfall LUMIVIZ_34M_MESSUNG)\n\n"
       << "Die Stimmung aus `werte/blech_ic.txt` (34m-7d, BS2 a), Bezug 1. Je spielbare Taste pp / mf / ff ueber `rechneBlechTon` "
          "(Blasdruck nach LR14 a aus den gestimmten Kurven, ohne Anstoss), Lauf 4 s (unter 300 Hz 6 s, Alphorn 12 s), gemessen "
          "mit `BlechMessung::messeLauf` in den letzten 0,6 s; die Tonhoehe zweifach: Grundton des Flusses (FFT, Phase) und "
          "unabhaengig YIN am abgestrahlten Druck (`messeBlechTon`). Pegel in 1 m am Ausgang des Kerns (LR26 a).\n";
    const char* st[3] = {"pp", "mf", "ff"};
    for (const Preset& v : presets())
    {
        const BrassPerformance s = performanceFrom(valuesFromEvidence(v));
        const bool modal = s.resonator == Resonator::Modal;
        std::vector<TargetTone> t;
        for (int note = s.noteMin; note <= s.noteMax; ++note)
            if (playable(s, note))
                for (std::size_t k = 0; k < 3; ++k) t.push_back({note, k});
        parallelJe(t.size(), [&](std::size_t i) {
            TargetTone& z = t[i];
            const double hz = targetToneHz(s, z.note);
            const double duration = modal ? 12.0 : (hz < 300.0 ? 6.0 : 4.0);
            BrassStroke a;
            a.chain = {{0.0, z.note, hz}};
            a.expression = 0.5 * static_cast<double>(z.strength);
            a.holdS = duration + 1.0;
            a.rate = kRate;
            BrassInner inner;
            inner.rememberCup = true;
            std::vector<float> tone;
            const auto frames = static_cast<std::int64_t>(duration * kRate);
            computeBrassTone(s, a, tone, frames, &inner);
            z.pressure = blowingPressure(s, z.note, a.expression);
            z.run = lumi::measure::measureRun(inner, duration, z.pressure);
            if (z.run.hz > 0.0) z.cent = cent(z.run.hz, hz);
            const lumi::measure::BrassTone y = lumi::measure::measureBrassTone(inner, a, frames);
            z.yin = y.isOscillating;
            if (y.isOscillating) z.centYin = cent(y.playingHz, hz);
        });
        md << "\n## " << v.name << "\n\n| Taste | Hz | S Pa | S / Messung | Ende / S | pp Cent (YIN) | mf Cent (YIN) | ff Cent (YIN) | dB(A) pp / mf / ff | "
           << "LK pp / mf / ff | halb pp / mf / ff s | Kessel min ff kPa |\n|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        std::array<int, 3> carries{}, carriesYin{};
        int notFinite = 0;
        std::array<double, 3> lkLo{1e9, 1e9, 1e9}, lkHi{-1e9, -1e9, -1e9}, halfLo{1e9, 1e9, 1e9}, halfHi{-1e9, -1e9, -1e9};
        // der Bereich, ueber den der Pruefstand S252 die Lautheit nannte (§9.2 Posaune 41–72, §9.4 Alphorn Naturtoene 3–16,
        // §10.1 Trompete der ganze Umfang)
        const int checkFrom = v.name == "trombone" ? 41 : (v.name == "alphorn" ? 49 : s.noteMin);
        const int checkTo = v.name == "trombone" ? 72 : (v.name == "alphorn" ? 77 : s.noteMax);
        std::array<double, 3> lkLoP{1e9, 1e9, 1e9}, lkHiP{-1e9, -1e9, -1e9};
        double dynLo = 1e9, dynHi = -1e9, cupLo = 1e9, cupHi = -1e9, sLo = 1e9, sHi = -1e9, endLo = 1e9, endHi = -1e9;
        int endBelowFf = 0;
        for (std::size_t i = 0; i + 2 < t.size(); i += 3)
        {
            const int note = t[i].note;
            const double hz = targetToneHz(s, note);
            const double sPa = valueAtNote(s.thresholdPerNote, note, Scale::Logarithmic), endPa = valueAtNote(s.endPerNote, note, Scale::Logarithmic);
            double measuredText = 0.0;
            if (v.name == "trombone") measuredText = loglog(kGilbert, hz);
            if (v.name == "trumpet") measuredText = loglog(kDoc, hz);
            md << "| " << note << " | " << hz << " | " << sPa << " | " << (measuredText > 0.0 ? std::to_string(sPa / measuredText) : std::string("–")) << " | " << endPa / sPa << " |";
            if (measuredText > 0.0)
            {
                sLo = std::min(sLo, sPa / measuredText);
                sHi = std::max(sHi, sPa / measuredText);
            }
            endLo = std::min(endLo, endPa / sPa);
            endHi = std::max(endHi, endPa / sPa);
            if (endPa < s.ffFactor * sPa) ++endBelowFf;
            for (std::size_t k = 0; k < 3; ++k)
            {
                const TargetTone& z = t[i + k];
                if (!z.run.isFinite) ++notFinite;
                const bool good = z.run.isSteady && std::abs(z.cent) <= 10.0;
                if (good) ++carries[k];
                if (z.yin && std::abs(z.centYin) <= 10.0) ++carriesYin[k];
                if (good && note >= checkFrom && note <= checkTo)
                {
                    lkLoP[k] = std::min(lkLoP[k], z.run.sound.lk);
                    lkHiP[k] = std::max(lkHiP[k], z.run.sound.lk);
                }
                if (good)
                {
                    lkLo[k] = std::min(lkLo[k], z.run.sound.lk);
                    lkHi[k] = std::max(lkHi[k], z.run.sound.lk);
                    if (z.run.attackTransientS >= 0.0)
                    {
                        halfLo[k] = std::min(halfLo[k], z.run.attackTransientS);
                        halfHi[k] = std::max(halfHi[k], z.run.attackTransientS);
                    }
                }
                md << " " << (z.run.isSteady ? std::to_string(z.cent) : std::string("–")) << " (" << (z.yin ? std::to_string(z.centYin) : std::string("–")) << ") |";
            }
            md << " " << t[i].run.sound.la << " / " << t[i + 1].run.sound.la << " / " << t[i + 2].run.sound.la << " | " << t[i].run.sound.lk << " / "
               << t[i + 1].run.sound.lk << " / " << t[i + 2].run.sound.lk << " | " << t[i].run.attackTransientS << " / " << t[i + 1].run.attackTransientS << " / "
               << t[i + 2].run.attackTransientS << " | " << t[i + 2].run.cupMinPa / 1e3 << " |\n";
            if (t[i].run.isSteady && t[i + 2].run.isSteady)
            {
                dynLo = std::min(dynLo, t[i + 2].run.sound.la - t[i].run.sound.la);
                dynHi = std::max(dynHi, t[i + 2].run.sound.la - t[i].run.sound.la);
                cupLo = std::min(cupLo, t[i + 2].run.cupMinPa / 1e3);
                cupHi = std::max(cupHi, t[i + 2].run.cupMinPa / 1e3);
            }
        }
        const std::size_t n = t.size() / 3;
        md << "\n- Tasten auf ±10 Cent (Grundton, steht) pp / mf / ff: " << carries[0] << " / " << carries[1] << " / " << carries[2] << " of " << n
           << "; unabhaengig mit YIN: " << carriesYin[0] << " / " << carriesYin[1] << " / " << carriesYin[2] << "\n"
           << "- nicht endliche Laeufe: " << notFinite << "\n";
        for (std::size_t k = 0; k < 3; ++k)
            md << "- " << st[k] << ": Lautheit ueber den Umfang (LK der tragenden Tasten) " << lkHi[k] - lkLo[k] << " LU, ueber den Bereich des "
               << "Pruefstands (Tasten " << checkFrom << "–" << checkTo << ") " << lkHiP[k] - lkLoP[k] << " LU (Grenze der Klasse 22 LU, LR21 a, "
               << "gilt im Waechter LP3 a der App); Zeit bis zum halben Hub ohne Anstoss " << halfLo[k] << " … " << halfHi[k] << " s\n";
        md << "- Dynamik pp → ff je Taste " << dynLo << " … " << dynHi << " dB(A); Kessel im ff " << cupLo << " … " << cupHi << " kPa\n"
           << "- Ende der Kennlinie " << endLo << " … " << endHi << " · S, unter 3,4 · S an " << endBelowFf << " Tasten\n";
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
                std::vector<double> lips;
                for (double x = -0.08; x <= 0.0801; x += 0.005) lips.push_back(basis.lipPerNote.front() * std::exp(x));
                std::vector<lumi::measure::BrassRun> l(lips.size());
                parallelJe(lips.size(), [&](std::size_t i) {
                    BrassController controller = basis;
                    controller.lipPerNote = {lips[i]};
                    controller.pressurePa = g[1] * 1e3;
                    BrassInner inner;
                    inner.rememberCup = true;
                    std::vector<float> tone;
                    computeBrassToneControlled(s, a, controller, tone, 4 * kRate, &inner);
                    l[i] = lumi::measure::measureRun(inner, 4.0, controller.pressurePa);
                });
                const lumi::measure::BrassRun* best = nullptr;
                for (const lumi::measure::BrassRun& x : l)
                    if (x.isSteady && x.hz > 0.0 && (!best || std::abs(cent(x.hz, hz)) < std::abs(cent(best->hz, hz)))) best = &x;
                if (best)
                    md << " " << note << ": " << best->sound.la << " against " << g[2] << " dB(A) (" << (best->sound.la - g[2]) << ", " << cent(best->hz, hz) << " Cent);";
                else
                    md << " " << note << ": kein stehender Ton;";
            }
            md << "\n";
        }
        md.flush();
        MESSAGE(v.name << ": ±10 Cent " << carries[0] << " / " << carries[1] << " / " << carries[2] << " of " << n << " (YIN " << carriesYin[0] << " / " << carriesYin[1]
                       << " / " << carriesYin[2] << "), not finite " << notFinite << ", LK span " << lkHi[0] - lkLo[0] << " / " << lkHi[1] - lkLo[1] << " / "
                       << lkHi[2] - lkLo[2] << " LU");
        CHECK(notFinite == 0);
    }
    MESSAGE("written: " << std::string(target));
}

// ---------------------------------------------------------------------------------------------------------------------
// 34m-8: laufende Anregung (wie ZV3 a) und Spielweisen der Note (BW1 a, BW2 a, BW3 a)
// ---------------------------------------------------------------------------------------------------------------------

namespace
{

/// Ein Auftrag mit einer Note an der Taste, gehalten `haltenS`, `frames` Werte, dazu Spuren.
ToneJob jobWith(const BrassPerformance& s, int note, double holdS, std::int64_t frames, std::vector<Lane> lanes = {})
{
    ToneJob a = singleNote(note, targetToneHz(s, note), 0, static_cast<Frames>(holdS * kRate), frames, kRate);
    a.lanes = std::move(lanes);
    return a;
}

std::vector<double> sumOf(const BrassPerformance& s, const BrassStroke& a, std::int64_t frames)
{
    BrassInner inner;
    std::vector<float> tone;
    computeBrassTone(s, a, tone, frames, &inner);
    return inner.sum;
}

int middleKey(const BrassPerformance& s)
{
    for (const Key& t : s.keys)
        if (t.note >= 58) return t.note;
    return s.keys.empty() ? s.noteMin : s.keys.back().note;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-8 core lipReed: a lane that does not run gives the fixed value bit for bit")
{
    for (const char* name : {"trombone", "trumpet", "alphorn"})
    {
        CAPTURE(name);
        const BrassPerformance s = performanceFrom(valuesFromEvidence(templateValue(name)));
        const int center = middleKey(s);
        // zwei Punkte gleichen Werts: der Kern liest sie je Frame (Weg der laufenden Spur) und muss den festen Wert treffen
        const std::vector<Lane> running = {{std::string(lane::kExpression), {{0, 0.7}, {kFingerprintFrames, 0.7}}},
                                           {std::string(lane::kPitch), {{0, -20.0}, {kFingerprintFrames, -20.0}}},
                                           {std::string(lane::kVibrato), {{0, 15.0}, {kFingerprintFrames, 15.0}}}};
        const std::vector<Lane> fixed = {{std::string(lane::kExpression), {{0, 0.7}}},
                                        {std::string(lane::kPitch), {{0, -20.0}}},
                                        {std::string(lane::kVibrato), {{0, 15.0}}}};
        const BrassStroke aL = strokeFrom(jobWith(s, center, 0.4, kFingerprintFrames, running), s);
        const BrassStroke aF = strokeFrom(jobWith(s, center, 0.4, kFingerprintFrames, fixed), s);
        CHECK_FALSE(aL.expressionContour.points.empty());
        CHECK(aF.expressionContour.points.empty());
        std::vector<float> l, f;
        computeBrassTone(s, aL, l, kFingerprintFrames);
        computeBrassTone(s, aF, f, kFingerprintFrames);
        CHECK(fingerprint(l) == fingerprint(f));
    }
}

TEST_CASE("InstrumentModels 34m-8 core lipReed: a crescendo on the held tone changes level and partials and Pitch pulls the slide")
{
    // Crescendo an Trompete und Posaune: mf gehalten bis 1,5 s (das Einschwingen im mf dauert bis rund 1,2 s — LR16 offen),
    // dann Expression 0,5 → 1 bis 2,5 s, gehalten bis 3,0 s; gemessen mf in 1,1–1,45 s, ff in 2,6–2,95 s
    for (const char* name : {"trumpet", "trombone"})
    {
        CAPTURE(name);
        const BrassPerformance s = performanceFrom(valuesFromEvidence(templateValue(name)));
        const int note = middleKey(s);
        const auto frames = static_cast<std::int64_t>(3.0 * kRate);
        const ToneJob isOpen = jobWith(s, note, 3.0, frames,
                                          {{std::string(lane::kExpression), {{0, 0.5}, {static_cast<Frames>(1.5 * kRate), 0.5},
                                                                             {static_cast<Frames>(2.5 * kRate), 1.0}}}});
        const std::vector<double> p = sumOf(s, strokeFrom(isOpen, s), frames);
        const double hz = targetToneHz(s, note);
        const lumi::measure::BrassSoundPressure mf = lumi::measure::brassSoundPressure(p, hz, 1.1, 1.45);
        const lumi::measure::BrassSoundPressure ff = lumi::measure::brassSoundPressure(p, hz, 2.6, 2.95);
        // dieselben Fenster mit festem mf bzw. ff (Lippe und Druck folgen der Expression)
        const auto fixed = [&](double e, double from, double to) {
            const ToneJob f = jobWith(s, note, 3.0, frames, {{std::string(lane::kExpression), {{0, e}}}});
            return lumi::measure::brassSoundPressure(sumOf(s, strokeFrom(f, s), frames), hz, from, to);
        };
        const lumi::measure::BrassSoundPressure mfFixed = fixed(0.5, 1.1, 1.45), ffFixed = fixed(1.0, 2.6, 2.95);
        MESSAGE(std::string(name) << " key " << note << ": mf " << mf.lk << " dB(K) (fixed " << mfFixed.lk << "), centroid "
                                  << mf.centroidHz << " Hz; ff " << ff.lk << " dB(K) (fixed " << ffFixed.lk << "), "
                                  << ff.centroidHz << " Hz (fixed " << ffFixed.centroidHz << ")");
        CHECK(ff.lk > mf.lk + 3.0);
        CHECK(ff.centroidHz > mf.centroidHz * 1.1);
        CHECK(std::abs(mf.lk - mfFixed.lk) < 0.5);
        CHECK(std::abs(ff.lk - ffFixed.lk) < 1.0);
    }
    // Pitch an der Posaune: −100 Cent ab 0,5 s in 0,5 s — der Zug folgt, der Ton liegt am Ende einen Halbton tiefer
    {
        const BrassPerformance s = performanceFrom(valuesFromEvidence(templateValue("trombone")));
        const int note = middleKey(s);
        const auto frames = static_cast<std::int64_t>(2.5 * kRate);
        const ToneJob isOpen = jobWith(s, note, 2.5, frames,
                                          {{std::string(lane::kPitch), {{0, 0.0}, {static_cast<Frames>(0.5 * kRate), 0.0},
                                                                        {static_cast<Frames>(1.0 * kRate), -100.0}}}});
        std::vector<double> p = sumOf(s, strokeFrom(isOpen, s), frames);
        p.resize(static_cast<std::size_t>(2.45 * kRate));
        const double c = cent(lumi::measure::fundamentalAtEnd(p), targetToneHz(s, note));
        MESSAGE("Trombone key " << note << " with Pitch -100 cents: " << c << " Cent");
        CHECK(std::abs(c + 100.0) < 25.0);
    }
}

TEST_CASE("InstrumentModels 34m-10e core lipReed: the lines Breath and Lip — info; without points bit for bit; breath times expression (AT3-1 a; AT3-2 a)")
{
    const CoreType& type = coreType();
    for (const std::string_view n : {kLaneBreath, kLaneLip})
        CHECK(std::find(type.info.lanes.begin(), type.info.lanes.end(), std::string(n)) != type.info.lanes.end());
    CHECK(type.info.lines == std::vector<CoreLine>{CoreLine{std::string(kLaneBreath), 0.0, kBreathMax, 1.0, ""},  // SB1 a
                                                       CoreLine{std::string(kLaneLip), -kLipCentMax, kLipCentMax, 0.0, "cent"}});
    for (const char* name : {"trombone", "trumpet", "alphorn"})
    {
        CAPTURE(name);
        const BrassPerformance s = performanceFrom(valuesFromEvidence(templateValue(name)));
        const int center = middleKey(s);
        const auto tone = [&](std::vector<Lane> lanes) {
            std::vector<float> t;
            computeBrassTone(s, strokeFrom(jobWith(s, center, 0.4, kFingerprintFrames, std::move(lanes)), s), t, kFingerprintFrames);
            return fingerprint(t);
        };
        const Lane ex07{std::string(lane::kExpression), {{0, 0.7}}};
        // ohne Punkte: nichts anders als ohne die Linien
        CHECK(tone({ex07, Lane{std::string(kLaneBreath), {}}, Lane{std::string(kLaneLip), {}}}) == tone({ex07}));
        // AT3-2 a: Atem 0,5 ohne Expression ist Expression 0,5; Expression 0,8 mal Atem 0,5 ist Expression 0,4 — Bit fuer Bit
        CHECK(tone({Lane{std::string(kLaneBreath), {{0, 0.5}}}}) == tone({Lane{std::string(lane::kExpression), {{0, 0.5}}}}));
        CHECK(tone({Lane{std::string(lane::kExpression), {{0, 0.8}}}, Lane{std::string(kLaneBreath), {{0, 0.5}}}}) ==
              tone({Lane{std::string(lane::kExpression), {{0, 0.4}}}}));
        // die Lippe fest und als Linie gleichen Werts: derselbe Ton
        CHECK(tone({ex07, Lane{std::string(kLaneLip), {{0, 30.0}}}}) ==
              tone({ex07, Lane{std::string(kLaneLip), {{0, 30.0}, {kFingerprintFrames, 30.0}}}}));
        CHECK(tone({ex07, Lane{std::string(kLaneLip), {{0, 30.0}}}}) != tone({ex07}));
    }
}

TEST_CASE("InstrumentModels 34m-10e core lipReed: a running breath sounds like the running expression and the lip pulls the tone but not the slide")
{
    // Crescendo 0,5 → 1 wie im Fall 34m-8, einmal ueber die Expression, einmal ueber den Atem (das Produkt je Millisekunde)
    const BrassPerformance s = performanceFrom(valuesFromEvidence(templateValue("trumpet")));
    const int note = middleKey(s);
    const auto frames = static_cast<std::int64_t>(3.0 * kRate);
    const std::vector<LanePoint> ramp = {{0, 0.5}, {static_cast<Frames>(1.5 * kRate), 0.5}, {static_cast<Frames>(2.5 * kRate), 1.0}};
    const double hz = targetToneHz(s, note);
    const auto speedOfSound = [&](const std::string& laneName, double from, double to) {
        const ToneJob isOpen = jobWith(s, note, 3.0, frames, {{laneName, ramp}});
        return lumi::measure::brassSoundPressure(sumOf(s, strokeFrom(isOpen, s), frames), hz, from, to);
    };
    const lumi::measure::BrassSoundPressure mfE = speedOfSound(std::string(lane::kExpression), 1.1, 1.45);
    const lumi::measure::BrassSoundPressure ffE = speedOfSound(std::string(lane::kExpression), 2.6, 2.95);
    const lumi::measure::BrassSoundPressure mfA = speedOfSound(std::string(kLaneBreath), 1.1, 1.45);
    const lumi::measure::BrassSoundPressure ffA = speedOfSound(std::string(kLaneBreath), 2.6, 2.95);
    MESSAGE("Trumpet key " << note << ": mf " << mfE.lk << " / " << mfA.lk << " dB(K), ff " << ffE.lk << " / " << ffA.lk
                              << " dB(K) (expression / breath)");
    CHECK(std::abs(mfA.lk - mfE.lk) < 0.05);
    CHECK(std::abs(ffA.lk - ffE.lk) < 0.05);
    CHECK(std::abs(ffA.centroidHz - ffE.centroidHz) < 0.01 * ffE.centroidHz);

    // die Lippe an der Posaune: −200 Cent senken den Ton (die Lippe zieht das Rohr mit), aber weit weniger als Pitch −200, der
    // auch den Zug bewegt (nach unten: der Zug wird laenger, nach oben stuende er schon an seinem Ende)
    const BrassPerformance p = performanceFrom(valuesFromEvidence(templateValue("trombone")));
    const int key = middleKey(p);
    const auto longLength = static_cast<std::int64_t>(2.0 * kRate);
    const auto rootNote = [&](std::vector<Lane> lanes) {
        std::vector<double> x = sumOf(p, strokeFrom(jobWith(p, key, 2.0, longLength, std::move(lanes)), p), longLength);
        x.resize(static_cast<std::size_t>(1.95 * kRate));
        return cent(lumi::measure::fundamentalAtEnd(x), targetToneHz(p, key));
    };
    const double without = rootNote({});
    const double lip = rootNote({{std::string(kLaneLip), {{0, -200.0}}}});
    const double tension = rootNote({{std::string(lane::kPitch), {{0, -200.0}}}});
    MESSAGE("Trombone key " << key << ": without " << without << " cents, lip -200 " << lip << " Cent, Pitch -200 " << tension << " Cent");
    CHECK(lip < without - 1.0);
    CHECK(lip > tension + 50.0);
}

TEST_CASE("InstrumentModels 34m-10f-7 SB1 measurement case: variants of the push at pp; mf and f (numbers only)")
{
    // a: Produkt (wie gebaut), b: Staerke zwischen heute und ff (e + (Atem − 1)(1 − e)), c: Stufe + 40 lg Atem (wie Expression
    // 0,5 = −12 dB), gekappt an 0 dB
    for (const char* name : {"trombone", "trumpet", "alphorn"})
    {
        const BrassPerformance s = performanceFrom(valuesFromEvidence(templateValue(name)));
        const int note = middleKey(s);
        const FlowLaw g = coreType().flowLawFrom(valuesFromEvidence(templateValue(name)));
        for (const double velocityLevel : {-22.0, -12.0, -6.0})
            for (const double breath : {1.0, 1.5, 2.0})
            {
                const dynamics::AtLevel an = levelAt(s, note, velocityLevel);
                const double ea = std::min(1.0, an.strength * breath);
                const double eb = an.strength + (breath - 1.0) * (1.0 - an.strength);
                const double stepC = std::min(0.0, velocityLevel + 40.0 * std::log10(breath));
                const double ec = levelAt(s, note, stepC).strength;
                MESSAGE(std::string(name) << " key " << note << " velocity level " << velocityLevel << " dB (strength " << an.strength << ", residual " << an.level
                             << ") breath " << breath << ": a " << ea << ", b " << eb << ", c " << ec << " (velocity level " << stepC << " dB, residual "
                             << levelAt(s, note, stepC).level << "); flow a " << g(note, velocityLevel, breath, 1.0) << " c "
                             << g(note, stepC, 1.0, 1.0) << " l/s");
            }
    }
}

TEST_CASE("InstrumentModels 34m-10f-7 SB1-1 a: the breath above 1 as a push on the velocity level in dB — at most ff")
{
    CHECK(kBreathMax == 2.0);
    const auto thrustLevel = [](double velocityLevel, double f) { return std::min(0.0, velocityLevel + 40.0 * std::log10(f)); };
    int withRest = 0;
    for (const char* name : {"trombone", "trumpet", "alphorn"})
    {
        CAPTURE(name);
        const BrassPerformance s = performanceFrom(valuesFromEvidence(templateValue(name)));
        const int note = middleKey(s);
        // stufeMitFaktor: die Stufe + 40 lg Faktor — ueber 1 ein Schub (SB1-1 a), seit S296 auch darunter (XB1 a)
        for (const double velocityLevel : {-22.0, -12.0, -6.0, 0.0})
        {
            const dynamics::AtLevel an = levelAt(s, note, velocityLevel);
            for (const double f : {0.8, 0.5, 0.1})
            {
                const dynamics::AtLevel expected = levelAt(s, note, thrustLevel(velocityLevel, f));
                CHECK(levelWithFactor(s, note, velocityLevel, f).strength == expected.strength);
                CHECK(levelWithFactor(s, note, velocityLevel, f).level == expected.level);
                // der Pegel sinkt um e² (SK9 a): an Staerke und Rest zusammen
                CHECK(levelDbAt(s, note, velocityLevel, f) == doctest::Approx(velocityLevel + 40.0 * std::log10(f)).epsilon(0.02));
            }
            CHECK(levelWithFactor(s, note, velocityLevel, 1.0).strength == an.strength);
            for (const double f : {1.5, 2.0})
            {
                const dynamics::AtLevel expected = levelAt(s, note, thrustLevel(velocityLevel, f));
                CHECK(levelWithFactor(s, note, velocityLevel, f).strength == expected.strength);
                CHECK(levelWithFactor(s, note, velocityLevel, f).level == expected.level);
                CHECK(levelWithFactor(s, note, velocityLevel, f).strength >= an.strength);
                CHECK(levelDbAt(s, note, velocityLevel, f) == doctest::Approx(levelDbAt(s, note, thrustLevel(velocityLevel, f), 1.0)).epsilon(1e-12));
            }
            CHECK(levelWithFactor(s, note, velocityLevel, 9.0).strength == levelWithFactor(s, note, velocityLevel, 2.0).strength);
            if (levelAt(s, note, -22.0).level < 1.0) ++withRest;
        }
        CHECK(levelWithFactor(s, note, -12.0, 2.0).strength == 1.0);  // −12 + 12,04 dB: an ff gekappt
        CHECK(levelWithFactor(s, note, -12.0, 2.0).level == 1.0);
        // der Anschlag: ein fester Atem ueber 1
        const auto stroke = [&](double velocityLevelDb, std::vector<Lane> lanes) {
            ToneJob a = jobWith(s, note, 0.4, kFingerprintFrames, std::move(lanes));
            a.velocityLevel = velocityLevelDb;
            return strokeFrom(a, s);
        };
        const BrassStroke without = stroke(-12.0, {});
        const BrassStroke airThrust = stroke(-12.0, {{std::string(kLaneBreath), {{0, 1.5}}}});
        CHECK(airThrust.expression == levelAt(s, note, thrustLevel(-12.0, 1.5)).strength);
        CHECK(airThrust.level == levelAt(s, note, thrustLevel(-12.0, 1.5)).level);
        CHECK(airThrust.expression > without.expression);  // auch an Trompete und Alphorn, wo −12 dB die Staerke 0 hat (S283)
        CHECK(airThrust.levelContour.points.empty());
        MESSAGE(std::string(name) << " key " << note << " −12 dB: strength " << without.expression << ", residual " << without.level
                                  << " → with breath 1.5 " << airThrust.expression << ", residual " << airThrust.level);
        // Expression und Atem zusammen: der Faktor ist ihr Produkt (0,5 × 2 = 1: wie ohne beide)
        const BrassStroke half = stroke(-12.0, {{std::string(lane::kExpression), {{0, 0.5}}}, {std::string(kLaneBreath), {{0, 2.0}}}});
        CHECK(half.expression == doctest::Approx(without.expression).epsilon(1e-12));
        CHECK(half.level == without.level);
        // ein fester Atem unter 1 auf der Stufe (XB1 a), kein Verlauf
        const BrassStroke below = stroke(-6.0, {{std::string(kLaneBreath), {{0, 0.8}}}});
        CHECK(below.expression == doctest::Approx(levelAt(s, note, thrustLevel(-6.0, 0.8)).strength).epsilon(1e-12));
        CHECK(below.level == doctest::Approx(levelAt(s, note, thrustLevel(-6.0, 0.8)).level).epsilon(1e-12));
        CHECK(below.levelContour.points.empty());
        // ein laufender Schub 1 → 2 aus der Stufe −22 dB: Staerke und Rest folgen, am Ende ff
        const BrassStroke ramp =
            stroke(-22.0, {{std::string(kLaneBreath), {{0, 1.0}, {kFingerprintFrames / 2, 2.0}, {kFingerprintFrames, 2.0}}}});
        REQUIRE_FALSE(ramp.expressionContour.points.empty());
        CHECK(ramp.expression == levelAt(s, note, -22.0).strength);
        CHECK(ramp.level == levelAt(s, note, -22.0).level);
        CHECK(ramp.expressionContour.points.back().value == levelAt(s, note, thrustLevel(-22.0, 2.0)).strength);
        for (const LanePoint& p : ramp.expressionContour.points) CHECK(p.value <= 1.0);
        if (levelAt(s, note, -22.0).level < 1.0)
        {
            REQUIRE_FALSE(ramp.levelContour.points.empty());
            CHECK(ramp.levelContour.points.back().value == levelAt(s, note, thrustLevel(-22.0, 2.0)).level);
        }
        // der Ton: ff mit Atem 2 Bit fuer Bit wie ff; der Schub klingt
        const auto tone = [&](double velocityLevelDb, std::vector<Lane> lanes) {
            std::vector<float> t;
            computeBrassTone(s, stroke(velocityLevelDb, std::move(lanes)), t, kFingerprintFrames);
            return fingerprint(t);
        };
        CHECK(tone(0.0, {{std::string(kLaneBreath), {{0, 2.0}}}}) == tone(0.0, {}));
        CHECK(tone(-12.0, {{std::string(kLaneBreath), {{0, 1.5}}}}) != tone(-12.0, {}));
        // das Flussgesetz: der Schub auf der Stufe, an ff gekappt
        const FlowLaw g = coreType().flowLawFrom(valuesFromEvidence(templateValue(name)));
        REQUIRE(g);
        CHECK(g(note, -12.0, 1.5, 1.0) == doctest::Approx(g(note, thrustLevel(-12.0, 1.5), 1.0, 1.0)).epsilon(1e-12));
        CHECK(g(note, -12.0, 1.5, 1.0) > g(note, -12.0, 1.0, 1.0));
        CHECK(g(note, 0.0, 2.0, 1.0) == doctest::Approx(g(note, 0.0, 1.0, 1.0)).epsilon(1e-12));
        CHECK(g(note, -12.0, 9.0, 1.0) == doctest::Approx(g(note, -12.0, 2.0, 1.0)).epsilon(1e-12));
    }
    MESSAGE("Velocity levels with a rest below the dynamics at −22 dB (counted per instrument and velocity level): " << withRest);
}

TEST_CASE("InstrumentModels 34m-8 core lipReed: mutes; wah; fall; doit and growl through the job as directly (BW1 a to BW3 a)")
{
    const CoreType& type = coreType();
    CHECK(type.info.continuousExcitation);
    for (const std::string_view n : {kLaneMute, kLaneWah})
    {
        CHECK(std::find(type.info.lanes.begin(), type.info.lanes.end(), std::string(n)) != type.info.lanes.end());
        const ParameterSpec* a = findSpec(type.table, n);
        REQUIRE(a != nullptr);
        CHECK(a->art == (n == kLaneMute ? ValueKind::Integer : ValueKind::Number));
    }
    const BrassPerformance s = performanceFrom(valuesFromEvidence(templateValue("trombone")));
    REQUIRE(s.dampers.size() >= 3);
    const int note = middleKey(s);
    const auto direct = [&](const BrassStroke& a) {
        std::vector<float> t;
        computeBrassTone(s, a, t, kFingerprintFrames);
        return fingerprint(t);
    };
    const auto viaJob = [&](const ToneJob& isOpen) { return direct(strokeFrom(isOpen, s)); };
    const ToneJob basis = jobWith(s, note, 0.4, kFingerprintFrames);
    const BrassStroke a0 = strokeFrom(basis, s);
    CHECK(a0.dampers == -1);
    CHECK(a0.wah.empty());
    CHECK(a0.end == EndKind::Normal);
    // BW3 a: die Spur mute (2 = Cup) am Beginn der Kette
    {
        BrassStroke d = a0;
        d.dampers = 1;
        CHECK(viaJob(jobWith(s, note, 0.4, kFingerprintFrames, {{std::string(kLaneMute), {{0, 2.0}}}})) == direct(d));
        // ausserhalb der Liste: offen
        CHECK(strokeFrom(jobWith(s, note, 0.4, kFingerprintFrames, {{std::string(kLaneMute), {{0, 7.0}}}}), s).dampers == -1);
    }
    // die Hand am Harmon ueber die Zeit
    {
        BrassStroke w = a0;
        w.dampers = 2;
        w.wah = {{0.0, 1.0}, {0.2, 0.0}, {0.4, 1.0}};
        const ToneJob isOpen = jobWith(s, note, 0.4, kFingerprintFrames,
                                          {{std::string(kLaneMute), {{0, 3.0}}},
                                           {std::string(kLaneWah), {{0, 1.0}, {9600, 0.0}, {19200, 1.0}}}});
        CHECK(viaJob(isOpen) == direct(w));
        CHECK(viaJob(isOpen) != viaJob(jobWith(s, note, 0.4, kFingerprintFrames, {{std::string(kLaneMute), {{0, 3.0}}}})));
    }
    // BW1 a: Fall und Doit an der Note, die die Kette beendet
    for (const EndGesture g : {EndGesture::Fall, EndGesture::Doit})
    {
        ToneJob isOpen = basis;
        isOpen.notes.back().endGesture = g;
        CHECK(checkJob(isOpen).empty());
        BrassStroke e = a0;
        e.end = g == EndGesture::Fall ? EndKind::Fall : EndKind::Doit;
        CHECK(viaJob(isOpen) == direct(e));
        CHECK(viaJob(isOpen) != direct(a0));
    }
    // BW2 a: Growl je Note
    {
        ToneJob isOpen = basis;
        isOpen.notes.front().growl = true;
        BrassStroke g = a0;
        g.chain.front().growl = true;
        CHECK(viaJob(isOpen) == direct(g));
        CHECK(viaJob(isOpen) != direct(a0));
    }
}

TEST_CASE("InstrumentModels 34m-8 measurement case: release tail at the core per key and strength (LUMIVIZ_34M8_NACHKLANG=<datei.md>)")
{
    const char* target = std::getenv("LUMIVIZ_34M8_NACHKLANG");
    if (!target || !*target)
    {
        MESSAGE("LUMIVIZ_34M8_NACHKLANG=<datei.md> measures the release tail after the release at the core (every third key, pp / mf / ff)");
        return;
    }
    std::ofstream md(target);
    md << "# 34m-8 Ausklang am Kern lipReed (S271)\n\n"
          "Gehalten 1,5 s, danach bis 6 s gerechnet; Bezug ist die Spitze des Drucks in 1 m in den letzten 0,2 s des Haltens; der "
          "Ausklang endet, wo der Betrag dauerhaft 60 dB darunter bleibt (Zeit ab dem Ende des Haltens, das Absetzen "
          "`pressureRelease` eingeschlossen), daneben die gestimmte Kurve `releaseTime` (BW4 a).\n\n"
          "| Instrument | Taste | pp s | mf s | ff s | releaseTime s |\n|---|---|---|---|---|---|\n";
    for (const Preset& v : presets())
    {
        const BrassPerformance s = performanceFrom(valuesFromEvidence(v));
        std::vector<int> keys;
        for (std::size_t i = 0; i < s.keys.size(); i += 3) keys.push_back(s.keys[i].note);
        if (keys.back() != s.keys.back().note) keys.push_back(s.keys.back().note);
        std::vector<std::array<double, 3>> time(keys.size());
        parallelJe(keys.size() * 3, [&](std::size_t k) {
            const int note = keys[k / 3];
            const double e = 0.5 * static_cast<double>(k % 3);
            BrassStroke a;
            a.chain = {{0.0, note, targetToneHz(s, note)}};
            a.expression = e;
            a.holdS = 1.5;
            const auto frames = static_cast<std::int64_t>(6.0 * kRate);
            const std::vector<double> p = sumOf(s, a, frames);
            const auto end = static_cast<std::size_t>(1.5 * kRate);
            double reference = 0.0;
            for (std::size_t i = end - static_cast<std::size_t>(0.2 * kRate); i < end; ++i) reference = std::max(reference, std::abs(p[i]));
            std::size_t last = end;
            for (std::size_t i = end; i < p.size(); ++i)
                if (std::abs(p[i]) > 1e-3 * reference) last = i;
            time[k / 3][k % 3] = reference > 0.0 ? static_cast<double>(last - end) / kRate : -1.0;
        });
        double highest = 0.0;
        for (std::size_t i = 0; i < keys.size(); ++i)
        {
            const double tuned =
                s.tailPerNote.points.empty() ? -1.0 : valueAtNote(s.tailPerNote, keys[i], Scale::Logarithmic);
            md << "| " << v.name << " | " << keys[i] << " | " << time[i][0] << " | " << time[i][1] << " | " << time[i][2] << " | " << tuned
               << " |\n";
            for (const double z : time[i]) highest = std::max(highest, z);
        }
        MESSAGE(v.name << ": release tail at the core at most " << highest << " s");
    }
    MESSAGE("written: " << std::string(target));
}

TEST_CASE("InstrumentModels 34m-8 core lipReed: the tail lasts until the tone has died away")
{
    for (const Preset& v : presets())
    {
        CAPTURE(v.name);
        const Values w = valuesFromEvidence(v);
        std::vector<std::string> errorText;
        const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, w, &errorText);
        REQUIRE(k != nullptr);
        const BrassPerformance s = performanceFrom(w);
        const int center = middleKey(s);
        const auto hold = static_cast<Frames>(0.5 * kRate);
        ToneJob isOpen = singleNote(center, targetToneHz(s, center), 0, hold, hold, kRate);
        const Frames to = k->tail(isOpen, 20 * static_cast<Frames>(kRate));
        MESSAGE(v.name << ": tail " << static_cast<double>(to) / kRate << " s (release " << s.detachS << " s)");
        CHECK(to > static_cast<Frames>(s.detachS * kRate));
        CHECK(to < 8 * static_cast<Frames>(kRate));
        // am Ausgang vor der Ausblende (`BlechInnen::summe`): die Ausblende am Ende verdeckte, was abgeschnitten wird
        isOpen.frames = hold + to;
        const std::vector<double> p = sumOf(s, strokeFrom(isOpen, s), isOpen.frames);
        double peak = 0.0, rest = 0.0;
        for (std::size_t i = 0; i < p.size(); ++i)
        {
            peak = std::max(peak, std::abs(p[i]));
            if (i + static_cast<std::size_t>(0.02 * kRate) >= p.size()) rest = std::max(rest, std::abs(p[i]));
        }
        MESSAGE(v.name << ": rest in the last 20 ms " << 20.0 * std::log10(std::max(1e-300, rest) / peak) << " dB below the peak");
        CHECK(rest < 1e-2 * peak);
    }
}

namespace
{

/// Ein Lauf fuer den Messfall Stufe → Staerke: Pegel (K-bewertet in 1 m) am Dauerton (die letzten 0,6 s wie der Stimmer)
/// und ueber die erste Sekunde (mit dem Einschwingen), dazu der Schwerpunkt am Dauerton und ob der Ton steht.
struct StepRun
{
    double duration = -200.0, firstS = -200.0, centroid = 0.0;
    bool isSteady = false;
};

StepRun stepRun(const BrassPerformance& s, int note, double e)
{
    const double target = targetToneHz(s, note);
    const double duration = s.resonator == Resonator::Modal ? 12.0 : (target < 300.0 ? 6.0 : 4.0);
    BrassStroke a;
    a.chain = {{0.0, note, target}};
    a.expression = e;
    a.holdS = duration + 1.0;
    a.rate = kRate;
    BrassInner inner;
    inner.rememberCup = true;
    std::vector<float> t;
    computeBrassTone(s, a, t, static_cast<std::int64_t>(duration * kRate), &inner);
    const lumi::measure::BrassRun l = lumi::measure::measureRun(inner, duration, blowingPressure(s, note, e));
    StepRun r;
    r.isSteady = l.isSteady && l.hz > 0.0;
    r.duration = l.sound.lk;
    r.centroid = l.sound.centroidHz;
    r.firstS = lumi::measure::brassSoundPressure(inner.sum, l.hz > 0.0 ? l.hz : target, 0.0, 1.0).lk;
    return r;
}

/// Die Staerke zu einem Pegel `ziel` (dB gegen Staerke 1) an einer Kurve auf dem Raster `kRaster`: von oben die erste
/// Stelle, an der die Kurve ihn erreicht (wie der Messfall der Zunge S191); 0, wenn er unter der Kurve liegt.
double strengthOnCurve(const std::vector<double>& rel, double target)
{
    const int n = static_cast<int>(rel.size());
    if (target >= 0.0) return 1.0;
    for (int j = n - 1; j > 0; --j)
    {
        const double lo = rel[static_cast<std::size_t>(j - 1)], hi = rel[static_cast<std::size_t>(j)];
        if (std::min(lo, hi) <= target && target <= std::max(lo, hi) && hi != lo)
            return (j - 1 + (target - lo) / (hi - lo)) / static_cast<double>(n - 1);
    }
    return 0.0;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-8 measurement case: velocity level → strength on the brass (LUMIVIZ_34M8_STUFE=<datei.md>)")
{
    const char* target = std::getenv("LUMIVIZ_34M8_STUFE");
    if (!target || !*target)
    {
        MESSAGE("LUMIVIZ_34M8_STUFE=<datei.md> measures per key the level over the expression and the mappings velocity level → strength");
        return;
    }
    constexpr int kGrid = 21;  // Expression 0, 0,05 … 1
    const std::vector<double> steps = {-2.0, -4.0, -6.0, -8.0, -10.0, -14.0, -20.0};
    std::ofstream md(target);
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
        const BrassPerformance s = performanceFrom(valuesFromEvidence(v));
        std::vector<int> notes;
        for (const Key& t : s.keys)
            if (playable(s, t.note)) notes.push_back(t.note);
        const std::size_t nT = notes.size();
        std::vector<StepRun> curve(nT * kGrid);
        parallelJe(curve.size(), [&](std::size_t k) {
            curve[k] = stepRun(s, notes[k / kGrid], static_cast<double>(k % kGrid) / (kGrid - 1));
        });
        std::vector<std::vector<double>> rel(nT, std::vector<double>(kGrid)), relE(nT, std::vector<double>(kGrid));
        std::vector<double> mean(kGrid, 0.0);
        int notStanding = 0, notMonotonic = 0;
        std::vector<double> dyn(nT), dynE(nT);
        for (std::size_t i = 0; i < nT; ++i)
        {
            const StepRun& full = curve[i * kGrid + kGrid - 1];
            bool monotonic = true;
            for (int j = 0; j < kGrid; ++j)
            {
                const StepRun& l = curve[i * kGrid + static_cast<std::size_t>(j)];
                if (!l.isSteady) ++notStanding;
                rel[i][static_cast<std::size_t>(j)] = l.duration - full.duration;
                relE[i][static_cast<std::size_t>(j)] = l.firstS - full.firstS;
                mean[static_cast<std::size_t>(j)] += rel[i][static_cast<std::size_t>(j)] / static_cast<double>(nT);
                if (j > 0 && rel[i][static_cast<std::size_t>(j)] < rel[i][static_cast<std::size_t>(j - 1)] - 0.1) monotonic = false;
            }
            if (!monotonic) ++notMonotonic;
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
           << eSort.back() << " dB. Nicht stehend: " << notStanding << " of " << curve.size() << " Laeufen; nicht monoton (Abfall > 0,1 dB): "
           << notMonotonic << " Tasten.\n\n| Expression | Dauerton Mittel | von | bis | erste Sekunde Mittel | Schwerpunkt Mittel / ff |\n|---|---|---|---|---|---|\n";
        for (int j = 0; j < kGrid; j += 2)
        {
            double lo = 1e9, hi = -1e9, mE = 0.0, sw = 0.0;
            for (std::size_t i = 0; i < nT; ++i)
            {
                lo = std::min(lo, rel[i][static_cast<std::size_t>(j)]);
                hi = std::max(hi, rel[i][static_cast<std::size_t>(j)]);
                mE += relE[i][static_cast<std::size_t>(j)] / static_cast<double>(nT);
                const double ff = curve[i * kGrid + kGrid - 1].centroid;
                sw += (ff > 0.0 ? curve[i * kGrid + static_cast<std::size_t>(j)].centroid / ff : 0.0) / static_cast<double>(nT);
            }
            char z[200];
            std::snprintf(z, sizeof z, "| %.2f | %+.1f | %+.1f | %+.1f | %+.1f | %.2f |\n", j / (kGrid - 1.0), mean[static_cast<std::size_t>(j)], lo, hi, mE, sw);
            md << z;
        }
        // die drei Abbildungen, am Ton nachgemessen
        const std::size_t nS = steps.size();
        std::vector<double> e[3];
        for (auto& x : e) x.resize(nT * nS);
        std::vector<double> expected(nT * nS);
        int belowPp = 0;
        for (std::size_t i = 0; i < nT; ++i)
            for (std::size_t j = 0; j < nS; ++j)
            {
                const double st = steps[j];
                const std::size_t k = i * nS + j;
                expected[k] = std::max(st, rel[i].front());
                if (st < rel[i].front()) ++belowPp;
                e[0][k] = strengthOnCurve(rel[i], st);
                e[1][k] = strengthOnCurve(mean, st);
                e[2][k] = std::max(0.0, 1.0 + st / dyn[i]);
            }
        std::vector<StepRun> actual(3 * expected.size());
        parallelJe(actual.size(), [&](std::size_t k) {
            const std::size_t o = k / expected.size(), m = k % expected.size();
            actual[k] = stepRun(s, notes[m / nS], e[o][m]);
        });
        md << "\n| Stufe | Ziel Mittel | a groesster Fehler | b | c | a mittel | b | c | erste Sekunde a | b | c | Schwerpunkt d / a |\n"
              "|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        double total[3] = {0, 0, 0};
        for (std::size_t j = 0; j < nS; ++j)
        {
            double large[3] = {0, 0, 0}, means[3] = {0, 0, 0}, largestE[3] = {0, 0, 0}, targetM = 0.0, swDa = 0.0;
            for (std::size_t i = 0; i < nT; ++i)
            {
                const std::size_t m = i * nS + j;
                const StepRun& full = curve[i * kGrid + kGrid - 1];
                targetM += expected[m] / static_cast<double>(nT);
                const double targetE = std::max(steps[j], relE[i].front());
                for (int o = 0; o < 3; ++o)
                {
                    const StepRun& l = actual[static_cast<std::size_t>(o) * expected.size() + m];
                    const double f = std::abs(l.duration - full.duration - expected[m]);
                    large[o] = std::max(large[o], f);
                    means[o] += f / static_cast<double>(nT);
                    largestE[o] = std::max(largestE[o], std::abs(l.firstS - full.firstS - targetE));
                    total[o] = std::max(total[o], f);
                }
                const double sa = actual[m].centroid;  // a: der natuerliche Ton bei diesem Pegel
                swDa += (sa > 0.0 ? full.centroid / sa : 0.0) / static_cast<double>(nT);
            }
            char z[300];
            std::snprintf(z, sizeof z, "| %.0f | %+.1f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f |\n", steps[j], targetM, large[0],
                          large[1], large[2], means[0], means[1], means[2], largestE[0], largestE[1], largestE[2], swDa);
            md << z;
        }
        md << "\nStufen unter der Dynamik der Taste (Rest als Pegel): " << belowPp << " of " << expected.size() << ".\n";
        MESSAGE(v.name << ": dynamics " << dSort.front() << " … " << dSort.back() << " dB, largest error a " << total[0] << " / b " << total[1]
                       << " / c " << total[2] << " dB");
    }
    MESSAGE("written: " << std::string(target));
}

TEST_CASE("InstrumentModels 34m-8 core lipReed: the velocity level sets the strength per key and below it the rest as level (BD1 a to BD3 a)")
{
    // BD1 a: die Stufe −x dB laesst den Dauerton der Taste x dB leiser klingen (am Ton nachgemessen, BD2 a); BD3 a: unter der
    // Dynamik der Taste Expression 0 und der Rest als Pegel; ueber den Auftrag wie direkt
    for (const Preset& v : presets())
    {
        CAPTURE(v.name);
        const BrassPerformance s = performanceFrom(valuesFromEvidence(v));
        REQUIRE(static_cast<int>(s.strengthPerLevel.size()) == dynamics::kLevels);
        const int note = middleKey(s);
        const double dyn = valueAtNote(s.dynamicsDb, note, Scale::Linear);
        MESSAGE(v.name << ": dynamics of the key " << note << " " << dyn << " dB");
        REQUIRE(dyn > 2.0);
        const double full = lumi::measure::sustainedToneLevel(s, note, 1.0);
        // ueber der Dynamik: die halbe Dynamik und eine Stufe dazwischen
        for (const double velocityLevel : {-0.5 * dyn, -1.0})
        {
            CAPTURE(velocityLevel);
            const dynamics::AtLevel a = levelAt(s, note, velocityLevel);
            CHECK(a.level == 1.0);
            CHECK(a.strength > 0.0);
            CHECK(a.strength < 1.0);
            const double actual = lumi::measure::sustainedToneLevel(s, note, a.strength) - full;
            MESSAGE(v.name << ": velocity level " << velocityLevel << " dB sounds " << actual << " dB");
            CHECK(std::abs(actual - velocityLevel) < 0.3);  // gestimmt auf 0,05 dB an den Stufen, dazwischen linear in der Expression
        }
        // darunter: Staerke 0, der Rest als Pegel
        const dynamics::AtLevel bottom = levelAt(s, note, -dyn - 10.0);
        CHECK(bottom.strength == 0.0);
        CHECK(20.0 * std::log10(bottom.level) == doctest::Approx(-10.0).epsilon(1e-12));
        // ueber den Auftrag: Expression und Pegel wie direkt, die Spur Expression auf der Stufe in dB (XB1 a, S296)
        const auto hold = static_cast<Frames>(0.5 * kRate);
        for (const int velocityLevel : {-4, -30})
        {
            CAPTURE(velocityLevel);
            const dynamics::AtLevel d = levelAt(s, note, velocityLevel);
            ToneJob isOpen = singleNote(note, targetToneHz(s, note), velocityLevel, hold, hold, kRate);
            const BrassStroke a = strokeFrom(isOpen, s);
            CHECK(a.expression == d.strength);
            CHECK(a.level == d.level);
            isOpen.lanes = {Lane{std::string(lane::kExpression), {{0, 0.5}, {hold, 1.0}}}};
            const BrassStroke b = strokeFrom(isOpen, s);
            const dynamics::AtLevel half = levelWithFactor(s, note, velocityLevel, 0.5);
            CHECK(b.expression == doctest::Approx(half.strength).epsilon(1e-12));
            CHECK(b.level == doctest::Approx(half.level).epsilon(1e-12));
            REQUIRE(b.expressionContour.points.size() > 2);
            CHECK(b.expressionContour.points.back().value == doctest::Approx(d.strength).epsilon(1e-12));
            REQUIRE_FALSE(b.levelContour.points.empty());
            CHECK(b.levelContour.points.back().value == doctest::Approx(d.level).epsilon(1e-12));
        }
        // Stufe 0 Bit fuer Bit wie ohne Stufe
        const ToneJob null = singleNote(note, targetToneHz(s, note), 0, hold, hold, kRate);
        const BrassStroke n0 = strokeFrom(null, s);
        CHECK(n0.expression == 1.0);
        CHECK(n0.level == 1.0);
    }
}

TEST_CASE("InstrumentModels 34m-8 measurement case: checksums of the tones with running expression (LUMIVIZ_34M8_PRUEFSUMME=<file>)")
{
    // S272: belegt, dass das Lesen der Kurven je Note statt je Frame den Ton nicht aendert â€” die Faelle der Rechenzeit auf
    // dem Weg der App (Expression ruhend und laufend) je 2 s, eine Zeile je Fall
    const char* target = std::getenv("LUMIVIZ_34M8_PRUEFSUMME");
    if (!target || !*target)
    {
        MESSAGE("LUMIVIZ_34M8_PRUEFSUMME=<file> writes the checksums of the tones with running expression");
        return;
    }
    std::ofstream out(target);
    for (const TimeCase& f : timeCases())
        if (!f.controlled)
        {
            const std::vector<float> t = computeTimeCase(f, 2.0);
            out << f.name << "\t" << fingerprint(t) << "\n";
        }
    REQUIRE(out.good());
}

TEST_CASE("InstrumentModels 34m-8 measurement case: shares per frame of the running expression (LUMIVIZ_34M8_ANTEILE=1)")
{
    const char* an = std::getenv("LUMIVIZ_34M8_ANTEILE");
    if (!an || std::string(an) != "1")
    {
        MESSAGE("LUMIVIZ_34M8_ANTEILE=1 measures laneValue, pow and the curves per frame");
        return;
    }
    constexpr int kN = 96000;
    const Lane sp{std::string(lane::kExpression), {{0, 0.5}, {2 * kRate, 0.5}}};
    const BrassPerformance s = performanceFrom(valuesFromEvidence(templateValue("trombone")));
    volatile double sink = 0.0;
    const auto miss = [&](const char* name, auto&& f) {
        double best = 1e300;
        for (int r = 0; r < 5; ++r)
        {
            const auto t0 = std::chrono::steady_clock::now();
            double x = 0.0;
            for (int n = 0; n < kN; ++n) x += f(n);
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            sink = sink + x;
            best = std::min(best, seconds);
        }
        MESSAGE(name << ": " << 1e9 * best / kN << " ns per Frame, " << 100.0 * best / 2.0 << " % of real time for 2 s");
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
struct RateTone
{
    double hz = 0.0;
    double db = -300.0;
    bool isSteady = false;
};

RateTone rateTone(const BrassPerformance& s, int note, std::size_t strength, int rate)
{
    const double target = targetToneHz(s, note);
    const bool modal = s.resonator == Resonator::Modal;
    const double duration = modal ? 12.0 : (target < 300.0 ? 6.0 : 4.0);
    BrassStroke a;
    a.chain = {{0.0, note, target}};
    a.expression = 0.5 * static_cast<double>(strength);
    a.holdS = duration + 1.0;
    a.rate = rate;
    std::vector<float> t;
    computeBrassTone(s, a, t, static_cast<std::int64_t>(duration * rate));
    const auto from = static_cast<std::size_t>((duration - 0.6) * rate);
    std::vector<double> piece(t.begin() + static_cast<std::ptrdiff_t>(from), t.end());
    RateTone r;
    double e = 0.0;
    for (const double x : piece) e += x * x;
    r.db = 10.0 * std::log10(e / static_cast<double>(std::max<std::size_t>(1, piece.size())) + 1e-30);
    const lumi::measure::Pitch th = lumi::measure::pitch(piece, rate, 0.5 * target, 2.0 * target);
    std::vector<double> hz;
    for (const double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    if (hz.empty()) return r;
    std::sort(hz.begin(), hz.end());
    r.hz = hz[hz.size() / 2];
    const double spread = cent(hz[hz.size() * 9 / 10], hz[hz.size() / 10]);
    r.isSteady = hz.size() * 10 >= th.hz.size() * 9 && spread < 5.0 && r.db > -80.0;
    return r;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-9 measurement case: the tuning at 44.1 and 96 kHz against 48 kHz (LUMIVIZ_34M9_RATE=<datei.md>)")
{
    const char* target = std::getenv("LUMIVIZ_34M9_RATE");
    if (target == nullptr || *target == 0)
    {
        MESSAGE("LUMIVIZ_34M9_RATE=<datei.md> measures every key at pp, mf, ff at 44.1, 48 and 96 kHz (about 10 min)");
        return;
    }
    const std::array<int, 3> rates = {44100, 48000, 96000};
    std::ostringstream o;
    o << "# Messfall S273: Stimmung des Blechs je Rate (Option b: Filter je Rate)\n\n"
         "Je spielbare Taste und Staerke der Dauerton am Ausgang, letzte 0,6 s; Ton gegen den Zielton der Taste, steht = stimmhaft "
         "in 9 von 10 Rahmen und Streuung unter 5 Cent. Gestimmt bei 48 kHz (werte/blech_ic.txt), bei den anderen Raten ohne neu "
         "zu stimmen.\n\n";
    for (const Preset& v : presets())
    {
        const BrassPerformance s = performanceFrom(valuesFromEvidence(v));
        struct Fall
        {
            int note;
            std::size_t strength;
            std::array<RateTone, 3> je;
        };
        std::vector<Fall> f;
        for (int note = s.noteMin; note <= s.noteMax; ++note)
            if (playable(s, note))
                for (std::size_t k = 0; k < 3; ++k) f.push_back({note, k, {}});
        // die Saetze der Raten einmal vorab (nicht in jedem Thread)
        for (const int r : rates) (void)preparedAt(s, r);
        const auto t0 = std::chrono::steady_clock::now();
        parallelJe(f.size() * rates.size(), [&](std::size_t i) {
            Fall& x = f[i / rates.size()];
            x.je[i % rates.size()] = rateTone(s, x.note, x.strength, rates[i % rates.size()]);
        });
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        o << "## " << v.name << " (" << f.size() << " Faelle, " << seconds << " s)\n\n";
        o << "| Rate | steht | ±10 Cent | groesste Abweichung vom Ziel | groesste Abweichung von 48 kHz | Pegel gegen 48 kHz |\n|---|---|---|---|---|---|\n";
        for (std::size_t r = 0; r < rates.size(); ++r)
        {
            int isSteady = 0, hits = 0;
            double maxTarget = 0.0, maxAgainst = 0.0, dbMin = 1e9, dbMax = -1e9;
            for (const Fall& x : f)
            {
                const RateTone& t = x.je[r];
                const RateTone& b = x.je[1];
                if (!t.isSteady) continue;
                ++isSteady;
                const double c = cent(t.hz, targetToneHz(s, x.note));
                if (std::abs(c) <= 10.0) ++hits;
                maxTarget = std::max(maxTarget, std::abs(c));
                if (b.isSteady)
                {
                    maxAgainst = std::max(maxAgainst, std::abs(cent(t.hz, b.hz)));
                    dbMin = std::min(dbMin, t.db - b.db);
                    dbMax = std::max(dbMax, t.db - b.db);
                }
            }
            char z[300];
            std::snprintf(z, sizeof z, "| %d | %d / %zu | %d | %.1f Cent | %.1f Cent | %+.2f … %+.2f dB |\n", rates[r], isSteady, f.size(), hits,
                          maxTarget, maxAgainst, dbMin, dbMax);
            o << z;
        }
        o << "\nTasten, die bei einer Rate anders stehen oder mehr als 5 Cent von 48 kHz abweichen:\n\n";
        int listed = 0;
        for (const Fall& x : f)
        {
            const RateTone& b = x.je[1];
            for (const std::size_t r : {std::size_t{0}, std::size_t{2}})
            {
                const RateTone& t = x.je[r];
                const bool different = t.isSteady != b.isSteady || (t.isSteady && b.isSteady && std::abs(cent(t.hz, b.hz)) > 5.0);
                if (!different || listed >= 60) continue;
                char z[300];
                std::snprintf(z, sizeof z, "- Taste %d, Staerke %zu, %d Hz: %s %.1f Cent / %.1f dB (48 kHz: %s %.1f Cent / %.1f dB)\n", x.note,
                              x.strength, rates[r], t.isSteady ? "steht" : "steht nicht", t.hz > 0.0 ? cent(t.hz, targetToneHz(s, x.note)) : 0.0, t.db,
                              b.isSteady ? "steht" : "steht nicht", b.hz > 0.0 ? cent(b.hz, targetToneHz(s, x.note)) : 0.0, b.db);
                o << z;
                ++listed;
            }
        }
        o << "\n";
        MESSAGE(v.name << " measured in " << seconds << " s");
    }
    std::ofstream out(target, std::ios::binary);
    out << o.str();
    REQUIRE(out.good());
    MESSAGE("written: " << target);
}

// --- K1 (S275): schwingt die Lippe periodisch? ----------------------------------------------------------------------------

namespace
{

/// Grenze „periodisch“: Energie neben den Teiltoenen hoechstens so viel unter der auf den Teiltoenen (K1, S275).
constexpr double kPeriodicDb = -40.0;
/// So weit darf ein bekannter Wert wachsen, bevor der Waechter rot wird.
constexpr double kPeriodicMarginDb = 3.0;

std::filesystem::path periodicFile() { return testpaths::folder() / "werte" / "blech_periodisch.txt"; }

/// Energie neben den Teiltoenen (dB gegen die auf den Teiltoenen) der letzten Sekunde des Dauertons ueber den Weg der App
/// (`rechneBlechTon`, Expression 0 / 0,5 / 1 fuer pp / mf / ff; Dauer wie `rateTon`). Teiltoene: k · f0 ± max(2 % f0, 4 Hz)
/// mit dem gemessenen f0, Hann, ab Kanal 30 (30 Hz). +100 = kein Ton.
double secondaryDb(const BrassPerformance& s, int note, std::size_t strength)
{
    const double target = targetToneHz(s, note);
    const double duration = s.resonator == Resonator::Modal ? 12.0 : (target < 300.0 ? 6.0 : 4.0);
    BrassStroke a;
    a.chain = {{0.0, note, target}};
    a.expression = 0.5 * static_cast<double>(strength);
    a.holdS = duration + 1.0;
    a.rate = kRate;
    a.seed = 0;  // 34m-10d-3: der Waechter misst die Periodizitaet ohne Zufall (ohne Saat wirken Schwankung und Rauschen nicht)
    std::vector<float> t;
    computeBrassTone(s, a, t, static_cast<std::int64_t>(duration * kRate));
    const std::vector<double> piece(t.end() - kRate, t.end());
    const lumi::measure::Pitch th = lumi::measure::pitch(piece, kRate, 0.5 * target, 2.0 * target);
    std::vector<double> hz;
    for (const double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    if (hz.size() * 2 < th.hz.size()) return 100.0;
    std::sort(hz.begin(), hz.end());
    const double f0 = hz[hz.size() / 2];
    const std::size_t n = piece.size();
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = piece[i] * (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n)));
    std::vector<std::complex<double>> spectrum(n / 2 + 1);
    fft().forward(x, spectrum);
    const double width = std::max(0.02 * f0, 4.0);
    double part = 0.0, beside = 0.0;
    for (std::size_t k = 30; k < n / 2; ++k)
    {
        const double f = static_cast<double>(k) * kRate / static_cast<double>(n);
        const double h = std::round(f / f0);
        (h >= 1.0 && std::abs(f - h * f0) <= width ? part : beside) += std::norm(spectrum[k]);
    }
    return 10.0 * std::log10(beside / std::max(part, 1e-300) + 1e-30);
}

struct SecondaryCase
{
    std::string templateValue;
    int note = 0;
    std::size_t strength = 0;
    double db = 0.0;
};

/// Jede spielbare Taste jedes Instruments bei pp, mf, ff mit der Stimmung aus `werte/blech_ic.txt` (rund 10 s auf Threads).
std::vector<SecondaryCase> secondaryKeyRange()
{
    std::vector<SecondaryCase> f;
    std::vector<BrassPerformance> play;
    for (const Preset& v : presets()) play.push_back(performanceFrom(valuesFromEvidence(v)));
    for (std::size_t i = 0; i < play.size(); ++i)
        for (int note = play[i].noteMin; note <= play[i].noteMax; ++note)
            if (playable(play[i], note))
                for (std::size_t k = 0; k < 3; ++k) f.push_back({presets()[i].name, note, k, 0.0});
    for (const BrassPerformance& s : play) (void)preparedAt(s, kRate);
    parallelJe(f.size(), [&](std::size_t i) {
        std::size_t j = 0;
        while (presets()[j].name != f[i].templateValue) ++j;
        f[i].db = secondaryDb(play[j], f[i].note, f[i].strength);
    });
    return f;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-K1 guard: the sustained tone is periodic; the known deviations with their value (werte/blech_periodisch.txt)")
{
    // K1 (S275): an Trompete und Posaune schwingt die Lippe im ff (3,4 · Schwelle, LR14 a) nicht periodisch — Nebentoene
    // neben jedem Teilton (Proben `docs/modellierung/lippe-rohr/proben/2026-12-14_S275_k1_ff_periodisch.md`). Die Abhilfe
    // im Modell steht aus (K1-1 a); bis dahin haelt dieser Waechter den Stand fest: jeder Fall ueber −40 dB steht mit Wert
    // in der Datei, keiner waechst um mehr als 3 dB, kein neuer kommt dazu, und ein Fall, der periodisch geworden ist,
    // wird gestrichen. Neu schreiben mit LUMIVIZ_BLECH_PERIODISCH_SCHREIBEN=1 (nach einer gewollten Aenderung, Diff pruefen).
    const auto t0 = std::chrono::steady_clock::now();
    const std::vector<SecondaryCase> f = secondaryKeyRange();
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::size_t oversampling = 0;
    for (const SecondaryCase& x : f)
        if (x.db > kPeriodicDb) ++oversampling;
    MESSAGE(f.size() << " cases in " << seconds << " s, " << oversampling << " over " << kPeriodicDb << " dB beside the partials");
    const char* write = std::getenv("LUMIVIZ_BLECH_PERIODISCH_SCHREIBEN");
    if (write != nullptr && std::string(write) == "1")
    {
        std::ofstream out(periodicFile(), std::ios::binary);
        out << "# Blech: Faelle, deren Dauerton nicht periodisch ist (Energie neben den Teiltoenen ueber -40 dB), K1 S275.\n"
               "# Geschrieben vom Test \"InstrumentModels 34m-K1 Waechter\" mit LUMIVIZ_BLECH_PERIODISCH_SCHREIBEN=1 aus der\n"
               "# Stimmung in werte/blech_ic.txt — nicht von Hand aendern. Spalten: Instrument, Taste, Staerke (0 pp, 1 mf, 2 ff),\n"
               "# dB neben den Teiltoenen (100 = kein Ton).\n";
        for (const SecondaryCase& x : f)
            if (x.db > kPeriodicDb)
            {
                char z[120];
                std::snprintf(z, sizeof z, "%s %d %zu %.1f\n", x.templateValue.c_str(), x.note, x.strength, x.db);
                out << z;
            }
        REQUIRE(out.good());
        MESSAGE("written: " << periodicFile().string());
        return;
    }
    std::ifstream in(periodicFile());
    REQUIRE_MESSAGE(in.good(), "werte/blech_periodisch.txt missing — LUMIVIZ_BLECH_PERIODISCH_SCHREIBEN=1");
    std::vector<SecondaryCase> known;
    std::string row;
    while (std::getline(in, row))
    {
        if (row.empty() || row[0] == '#') continue;
        std::istringstream z(row);
        SecondaryCase b;
        z >> b.templateValue >> b.note >> b.strength >> b.db;
        known.push_back(b);
    }
    for (const SecondaryCase& x : f)
    {
        const auto matches = std::find_if(known.begin(), known.end(), [&](const SecondaryCase& b) {
            return b.templateValue == x.templateValue && b.note == x.note && b.strength == x.strength;
        });
        INFO(x.templateValue << " key " << x.note << " strength " << x.strength << ": " << x.db << " dB beside the partials");
        if (matches == known.end())
            CHECK_MESSAGE(x.db <= kPeriodicDb, "not periodic and not known");
        else
        {
            CHECK_MESSAGE(x.db <= matches->db + kPeriodicMarginDb, "known with " << matches->db << " dB, grown");
            CHECK_MESSAGE(x.db > kPeriodicDb, "has become periodic — remove from werte/blech_periodisch.txt");
        }
    }
    CHECK(known.size() == oversampling);
}

// ---------------------------------------------------------------------------------------------------------------------
// 34m-10d-1: Schwankung im Dauerton und Strahlrauschen (AT1-1 a, AT1-2 a, AT2-1 a, SA1 a; Messbericht
// docs/modellierung/lippe-rohr/proben/2026-12-16_S279_at1_at2_messung.md)
// ---------------------------------------------------------------------------------------------------------------------

namespace
{

/// Das Spiel mit Schwankung (Lippe, Blasdruck, Ecke an allen drei Staerken gleich) und Strahlrauschen.
BrassPerformance withFluctuation(BrassPerformance s, double lip, double pressure, double corner, double jet)
{
    s.lipSpreadPp = s.lipSpreadMf = s.lipSpreadFf = lip;
    s.pressureSpreadPp = s.pressureSpreadMf = s.pressureSpreadFf = pressure;
    s.spreadCornerPp = s.spreadCornerMf = s.spreadCornerFf = corner;
    s.jetNoisePp = s.jetNoiseMf = s.jetNoiseFf = jet;
    return s;
}

/// Das Spiel ohne Zufall (seit 34m-10d-2 tragen die Vorgaben Schwankung und Rauschen).
BrassPerformance withoutRandom(const BrassPerformance& s) { return withFluctuation(s, 0.0, 0.0, 1.0, 0.0); }

BrassStroke sustainedTone(const BrassPerformance& s, int note, double holdS, std::uint32_t seed)
{
    BrassStroke a;
    a.chain = {{0.0, note, targetToneHz(s, note)}};
    a.expression = 0.5;
    a.holdS = holdS;
    a.seed = seed;
    return a;
}

/// Standardabweichung der Tonhoehe (B2, Rahmen 40 ms) in Cent und des Pegels in 50-ms-Rahmen in dB ab `vonS` — wie `miss`
/// der Proben S275 / S279.
std::pair<double, double> spread(const std::vector<float>& tone, double target, double fromS)
{
    const auto from = static_cast<std::size_t>(fromS * kRate);
    std::vector<double> x(tone.begin() + static_cast<std::ptrdiff_t>(from), tone.end());
    const lumi::measure::Pitch th = lumi::measure::pitch(x, kRate, 0.5 * target, 2.0 * target);
    std::vector<double> hz;
    for (const double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    if (hz.size() < 10) return {-1.0, -1.0};
    std::vector<double> sorted = hz;
    std::sort(sorted.begin(), sorted.end());
    const double f0 = sorted[sorted.size() / 2];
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
double betweenPartialsDb(const std::vector<float>& tone, double f0, double fromS)
{
    const auto from = static_cast<std::size_t>(fromS * kRate);
    std::size_t n = 1;
    while (n * 2 <= tone.size() - from) n *= 2;
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = tone[from + i] * (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n)));
    std::vector<std::complex<double>> X(n / 2 + 1);
    fft().forward(x, X);
    double all = 0.0, interpolated = 0.0;
    for (std::size_t k = 1; k < X.size(); ++k)
    {
        const double f = static_cast<double>(k) * kRate / static_cast<double>(n);
        const double p = std::norm(X[k]);
        all += p;
        if (std::abs(f - std::round(f / f0) * f0) > 0.25 * f0) interpolated += p;
    }
    return 10.0 * std::log10(interpolated / all);
}

}  // namespace

TEST_CASE("InstrumentModels 34m-10d-1 core lipReed: without a seed bit for bit as without randomness; with a seed repeatable and different per seed")
{
    for (const char* name : {"trombone", "trumpet", "alphorn"})
    {
        CAPTURE(name);
        const BrassPerformance defaultValue = performanceFrom(valuesFromEvidence(templateValue(name)));
        CHECK(withRandom(defaultValue));  // 34m-10d-2: die Vorgaben tragen Schwankung und Rauschen
        const BrassPerformance s0 = withoutRandom(defaultValue);
        const BrassPerformance s1 = withFluctuation(s0, 0.003, 0.03, 1.5, 0.02);
        CHECK_FALSE(withRandom(s0));
        CHECK(withRandom(s1));
        const int note = middleKey(s0);
        const std::string without = fingerprintOf(s0, sustainedTone(s0, note, 0.4, 0));
        // ohne Saat: die Werte wirken nicht; ohne Werte: die Saat wirkt nicht
        CHECK(fingerprintOf(s1, sustainedTone(s1, note, 0.4, 0)) == without);
        CHECK(fingerprintOf(s0, sustainedTone(s0, note, 0.4, 7)) == without);
        // mit beidem: jedes Mal gleich, je Saat anders
        const std::string seven = fingerprintOf(s1, sustainedTone(s1, note, 0.4, 7));
        CHECK(fingerprintOf(s1, sustainedTone(s1, note, 0.4, 7)) == seven);
        CHECK(seven != without);
        CHECK(fingerprintOf(s1, sustainedTone(s1, note, 0.4, 8)) != seven);
    }
    // die Saat kommt ueber den Auftrag in den Anschlag
    const BrassPerformance s = performanceFrom(valuesFromEvidence(templateValue("trumpet")));
    ToneJob job = jobWith(s, middleKey(s), 0.4, kFingerprintFrames);
    job.seed = 12345;
    CHECK(strokeFrom(job, s).seed == 12345u);
}

TEST_CASE("InstrumentModels 34m-10d-1 table: the values of the randomness are in the group Breath and make nothing tuned stale")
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
    const Values defaultValue = valuesFromEvidence(templateValue("trumpet"));
    REQUIRE(coreType().randomPerOccurrenceFrom);
    CHECK(coreType().randomPerOccurrenceFrom(defaultValue));  // 34m-10d-2: die Vorgaben tragen Zufall
    Values w0 = defaultValue;
    for (const char* n : {"lipSpreadPp", "lipSpreadMf", "lipSpreadFf", "pressureSpreadPp", "pressureSpreadMf", "pressureSpreadFf", "jetNoisePp",
                          "jetNoiseMf", "jetNoiseFf"})
        w0.set(n, 0.0);
    Values w1 = w0;
    w1.set("lipSpreadMf", 0.002);
    w1.set("jetNoiseMf", 0.01);
    for (const std::string& g : tunedNames()) CHECK(inputsFingerprint(t, w1, g) == inputsFingerprint(t, w0, g));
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

TEST_CASE("InstrumentModels 34m-10d-1 core lipReed: fluctuation and jet noise through the measurement chain as in the probe S279")
{
    // die Trompete mf mit dem besten Satz der Anpassung S279 (Lippe 0,20 %, Blasdruck 4 %, Ecke 1 Hz): die Probe gab an vier
    // Tasten im Median 2,3 Cent und 0,35 dB; ohne Zufall misst die Kette 0,01 Cent
    const BrassPerformance s0 = withoutRandom(performanceFrom(valuesFromEvidence(templateValue("trumpet"))));
    const BrassPerformance s = withFluctuation(s0, 0.002, 0.04, 1.0, 0.0);
    const int note = middleKey(s0);
    const double target = targetToneHz(s0, note);
    constexpr double kDurationS = 4.0;
    const auto frames = static_cast<std::int64_t>(kDurationS * kRate);
    std::vector<double> cents(6), dbs(6);
    parallelJe(cents.size(), [&](std::size_t i) {
        std::vector<float> tone;
        computeBrassTone(s, sustainedTone(s, note, kDurationS, static_cast<std::uint32_t>(i + 1)), tone, frames);
        std::tie(cents[i], dbs[i]) = spread(tone, target, 0.5);
    });
    std::sort(cents.begin(), cents.end());
    std::sort(dbs.begin(), dbs.end());
    const double sdCent = 0.5 * (cents[2] + cents[3]), sdDb = 0.5 * (dbs[2] + dbs[3]);
    MESSAGE("Trumpet key " << note << " mf: pitch " << sdCent << " cents, level " << sdDb << " dB (median over six seeds)");
    CHECK(sdCent > 0.5);  // seit Rechenfassung 4 gibt die Lippe nur einen Teil ihres Versatzes weiter (lipPitchShare)
    CHECK(sdCent < 4.5);
    CHECK(sdDb > 0.1);
    CHECK(sdDb < 0.9);
    {
        std::vector<float> tone;
        computeBrassTone(s0, sustainedTone(s0, note, kDurationS, 1), tone, frames);
        CHECK(spread(tone, target, 0.5).first < 0.1);
    }
    // das Strahlrauschen: doppeltes ε gibt rund 6 dB mehr Geraeusch zwischen den Teiltoenen (der Fluss ist linear in ε)
    const auto noise = [&](double eps) {
        const BrassPerformance r = withFluctuation(s0, 0.0, 0.0, 1.0, eps);
        std::vector<float> tone;
        computeBrassTone(r, sustainedTone(r, note, 2.5, 3), tone, static_cast<std::int64_t>(2.5 * kRate));
        return betweenPartialsDb(tone, target, 0.5);
    };
    const double without = noise(0.0), one = noise(0.01), two = noise(0.02);
    MESSAGE("between the partials: without " << without << " dB, eps 0,01 " << one << " dB, eps 0,02 " << two << " dB");
    CHECK(one > without + 6.0);
    CHECK(two - one == doctest::Approx(6.0).epsilon(0.4));
}

TEST_CASE("InstrumentModels 34m-10d-2 measurement case: tones of the built core for the measurement chain S279 (LUMIVIZ_34M10D_TOENE=<folder>)")
{
    // Feinstimmung am gebauten Kern (PL-10d a): je Satz ein Ordner mit rohen float32-Toenen und `verzeichnis.tsv` im Format
    // der Probe `2026-12-16_S279_at1_messung.cpp`, die Kern und Aufnahmen mit derselben Kette misst.
    // LUMIVIZ_34M10D_GITTER = schwankung (Lippe × Blasdruck × Ecke, ohne Rauschen) | rauschen (K × Guete × ε bei mittlerer
    // Schwankung) | alphorn (beides am Alphorn)
    const char* target = std::getenv("LUMIVIZ_34M10D_TOENE");
    if (!target)
    {
        MESSAGE("LUMIVIZ_34M10D_TOENE=<folder> with LUMIVIZ_34M10D_GITTER=schwankung|rauschen|alphorn writes tones for the measurement chain");
        return;
    }
    const char* latticeText = std::getenv("LUMIVIZ_34M10D_GITTER");
    const std::string gridValue = latticeText ? latticeText : "schwankung";
    struct ParameterSet
    {
        std::string name;
        double lip = 0.0, pressure = 0.0, corner = 1.0, eps = 0.0, q = 1.4, k = 8.0;
    };
    std::vector<ParameterSet> parameterSets;
    char t[96];
    // die Listen des Gitters ueberschreibbar (LUMIVIZ_34M10D_ECKE / _LIPPE / _DRUCK, durch Komma getrennt; Lippe und Druck in %)
    const auto list = [](const char* name, std::vector<double> defaultValue, double factor) {
        const char* text = std::getenv(name);
        if (!text) return defaultValue;
        std::vector<double> v;
        std::stringstream ss(text);
        std::string part;
        while (std::getline(ss, part, ',')) v.push_back(std::stod(part) * factor);
        return v;
    };
    const std::vector<double> corners = list("LUMIVIZ_34M10D_ECKE", {0.75, 1.0, 1.5, 2.0}, 1.0);
    const std::vector<double> lips = list("LUMIVIZ_34M10D_LIPPE", {0.0015, 0.002, 0.0025, 0.003, 0.0035, 0.004}, 0.01);
    const std::vector<double> pressures = list("LUMIVIZ_34M10D_DRUCK", {0.01, 0.02, 0.03, 0.04, 0.05, 0.06}, 0.01);
    const auto fluctuations = [&](const std::string& before, double eps, double q, double k) {
        for (const double corner : corners)
            for (const double l : lips)
                for (const double p : pressures)
                {
                    std::snprintf(t, sizeof t, "%sl%.3f_p%.1f_e%.2f", before.c_str(), 100.0 * l, 100.0 * p, corner);
                    parameterSets.push_back({t, l, p, corner, eps, q, k});
                }
    };
    // die Listen des Rauschens ebenso (LUMIVIZ_34M10D_K / _Q / _EPS; ε als Zahl, nicht in %)
    const std::vector<double> ks = list("LUMIVIZ_34M10D_K", {4.0, 6.0, 8.0, 10.0, 12.0}, 1.0);
    const std::vector<double> qs = list("LUMIVIZ_34M10D_Q", {1.0, 1.4, 2.0}, 1.0);
    const std::vector<double> epss = list("LUMIVIZ_34M10D_EPS", {0.005, 0.0075, 0.01, 0.015, 0.02, 0.03}, 1.0);
    const auto whiteNoise = [&](const std::string& before, double l, double p, double corner) {
        for (const double k : ks)
            for (const double q : qs)
                for (const double eps : epss)
                {
                    std::snprintf(t, sizeof t, "%sk%.1f_q%.1f_e%.4f", before.c_str(), k, q, eps);
                    parameterSets.push_back({t, l, p, corner, eps, q, k});
                }
    };
    parameterSets.push_back({"basis"});
    if (gridValue == "rauschen") whiteNoise("r_", 0.0025, 0.03, 1.5);
    else if (gridValue == "alphorn")
    {
        fluctuations("a_", 0.0, 1.4, 8.0);
        whiteNoise("ar_", 0.0025, 0.03, 1.5);
    }
    else fluctuations("s_", 0.0, 1.4, 8.0);
    std::vector<std::pair<std::string, std::vector<int>>> keys;
    if (gridValue == "alphorn")
    {
        const BrassPerformance a = performanceFrom(valuesFromEvidence(templateValue("alphorn")));
        // vier spielbare Tasten ueber den Umfang (Naturtoene)
        std::vector<int> n;
        for (const Key& x : a.keys) n.push_back(x.note);
        keys = {{"alphorn", {n[n.size() / 8], n[3 * n.size() / 8], n[5 * n.size() / 8], n[7 * n.size() / 8]}}};
    }
    else
        keys = {{"trumpet", {58, 65, 72, 79}}, {"trombone", {46, 53, 60, 67}}};
    if (const char* only = std::getenv("LUMIVIZ_34M10D_NUR"))  // nur dieses Instrument
        std::erase_if(keys, [&](const auto& x) { return x.first != only; });
    const std::vector<std::pair<std::string, double>> strengths = {{"pp", 0.0}, {"mf", 0.5}, {"ff", 1.0}};
    std::map<std::string, BrassPerformance> play;
    for (const auto& [inst, _] : keys) play.emplace(inst, performanceFrom(valuesFromEvidence(templateValue(inst))));
    struct Audio
    {
        std::size_t preparedSet;
        std::string inst, st;
        int note;
        double e;
        int repeat = 0;  ///< LUMIVIZ_34M10D_SAATEN: derselbe Ton mit einer anderen Saat (der Zufall der Saat mittelt sich aus)
    };
    const char* seedsText = std::getenv("LUMIVIZ_34M10D_SAATEN");
    const int seeds = seedsText ? std::max(1, std::atoi(seedsText)) : 1;
    std::vector<Audio> tones;
    for (std::size_t k = 0; k < parameterSets.size(); ++k)
        for (const auto& [inst, notes] : keys)
            for (const int n : notes)
                for (const auto& [st, e] : strengths)
                    for (int w = 0; w < seeds; ++w) tones.push_back({k, inst, st, n, e, w});
    const auto fileOf = [](const Audio& x) {
        return x.inst + "_" + x.st + "_" + std::to_string(x.note) + (x.repeat > 0 ? "_s" + std::to_string(x.repeat) : "") + ".f32";
    };
    const std::filesystem::path root = target;
    for (const ParameterSet& s : parameterSets) std::filesystem::create_directories(root / s.name);
    const auto preRoll = static_cast<std::size_t>(0.3 * kRate);
    const auto frames = static_cast<std::int64_t>(4.0 * kRate);
    std::vector<std::size_t> lengths(tones.size());
    parallelJe(tones.size(), [&](std::size_t i) {
        const Audio& x = tones[i];
        const ParameterSet& z = parameterSets[x.preparedSet];
        BrassPerformance s = withFluctuation(play.at(x.inst), z.lip, z.pressure, z.corner, z.eps);
        s.jetNoiseQ = z.q;
        s.jetNoisePerU = z.k;
        BrassStroke a = sustainedTone(s, x.note, 4.0, static_cast<std::uint32_t>(1 + i % 100000));
        a.expression = x.e;
        std::vector<float> tone;
        computeBrassTone(s, a, tone, frames);
        std::vector<float> out(preRoll, 0.0f);
        out.insert(out.end(), tone.begin(), tone.end());
        std::ofstream f(root / z.name / fileOf(x), std::ios::binary);
        f.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size() * sizeof(float)));
        lengths[i] = out.size();
    });
    for (std::size_t k = 0; k < parameterSets.size(); ++k)
    {
        std::ofstream vz(root / parameterSets[k].name / "verzeichnis.tsv");
        vz << "datei\tinstrument\tstaerke\tmidi\trate\tkanaele\trahmen\tsteady_a\tsteady_b\n";
        for (std::size_t i = 0; i < tones.size(); ++i)
            if (tones[i].preparedSet == k)
                vz << fileOf(tones[i]) << "\t" << tones[i].inst << "\t" << tones[i].st << "\t"
                   << tones[i].note << "\t" << kRate << "\t1\t" << lengths[i] << "\t" << preRoll + static_cast<std::size_t>(2.3 * kRate) << "\t"
                   << preRoll + static_cast<std::size_t>(2.93 * kRate) << "\n";
    }
    MESSAGE(parameterSets.size() << " sets, " << tones.size() << " tones to " << std::string(target));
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
struct BreathTarget
{
    const char* templateValue;
    const char* strength;
    const char* source;
    double sdCent, sdDb, noiseDb;  ///< Geraeusch 0,1–2 kHz gegen den ganzen Ton
};
constexpr BreathTarget kBreathTargets[] = {
    {"trumpet", "pp", "Iowa", 2.75, 0.72, -35.8},  {"trumpet", "mf", "Iowa", 2.09, 0.46, -38.0},
    {"trumpet", "ff", "Iowa", 2.69, 0.47, -35.3},  {"trumpet", "ff", "TU", 3.08, 0.34, -38.0},
    {"trombone", "pp", "Iowa", 2.69, 0.86, -34.0}, {"trombone", "mf", "Iowa", 1.96, 0.71, -32.8},
    {"trombone", "ff", "Iowa", 2.60, 0.81, -30.8}, {"trombone", "ff", "TU", 1.34, 0.23, -30.2},
    {"alphorn", "pp", "TU", 2.31, 0.65, -40.4},    {"alphorn", "mf", "TU", 2.29, 0.54, -38.5},
    {"alphorn", "ff", "TU", 2.27, 0.43, -36.5},
};
/// So weit darf das Modell von der Aufnahme abweichen: Faktor in der Schwankung, dB im Geraeusch.
constexpr double kBreathFactor = 2.0;
constexpr double kBreathNoiseDb = 8.0;
/// Saaten je Taste und Staerke (die Streuung zwischen Saaten ist gross, Messbericht §3d).
constexpr int kBreathSeeds = 4;

std::filesystem::path breathFile() { return testpaths::folder() / "werte" / "blech_atem.txt"; }

/// Median je Instrument und Staerke.
struct BreathCase
{
    std::string templateValue, strength;
    double sdCent = 0.0, sdDb = 0.0, cent02 = 0.0, cent28 = 0.0, cent820 = 0.0, noiseDb = 0.0, noiseHighDb = 0.0;
};

double medianOf(std::vector<double> v)
{
    std::sort(v.begin(), v.end());
    return v.empty() ? 0.0 : 0.5 * (v[(v.size() - 1) / 2] + v[v.size() / 2]);
}

/// Je Instrument vier Tasten (Trompete und Posaune wie die Probe S279, das Alphorn vier Naturtoene ueber den Umfang wie die
/// Feinstimmung), je Staerke `kAtemSaaten` Saaten, 4 s mit 0,3 s Stille davor, gemessen wie im Messbericht: Trompete und
/// Posaune im gehaltenen Fenster, das Alphorn im Fenster 2,3–2,93 s (wie gegen `SteadyPart` der TU gestimmt).
std::vector<BreathCase> breathKeyRange()
{
    const std::vector<std::pair<std::string, double>> strengths = {{"pp", 0.0}, {"mf", 0.5}, {"ff", 1.0}};
    std::vector<std::pair<std::string, std::vector<int>>> keys = {{"trumpet", {58, 65, 72, 79}}, {"trombone", {46, 53, 60, 67}}};
    {
        const BrassPerformance a = performanceFrom(valuesFromEvidence(templateValue("alphorn")));
        std::vector<int> n;
        for (const Key& x : a.keys) n.push_back(x.note);
        keys.push_back({"alphorn", {n[n.size() / 8], n[3 * n.size() / 8], n[5 * n.size() / 8], n[7 * n.size() / 8]}});
    }
    std::map<std::string, BrassPerformance> play;
    for (const auto& [inst, _] : keys) play.emplace(inst, performanceFrom(valuesFromEvidence(templateValue(inst))));
    // Probe (S293): LUMIVIZ_BLECH_ATEM_PROBE=<instrument>:<Lippe pp,mf,ff>,<Druck pp,mf,ff>[,<Geraeusch pp,mf,ff>];… — die Werte
    // gehen nicht in die Stimmung ein, der Stand der Vorlage bleibt
    if (const char* probe = std::getenv("LUMIVIZ_BLECH_ATEM_PROBE"); probe && *probe)
    {
        std::istringstream parts{std::string(probe)};
        std::string part;
        while (std::getline(parts, part, ';'))
        {
            const std::size_t p = part.find(':');
            REQUIRE(p != std::string::npos);
            BrassPerformance& s = play.at(part.substr(0, p));
            std::vector<double> w;
            std::istringstream z{part.substr(p + 1)};
            std::string x;
            while (std::getline(z, x, ',')) w.push_back(std::atof(x.c_str()));
            REQUIRE(w.size() >= 6);
            s.lipSpreadPp = w[0], s.lipSpreadMf = w[1], s.lipSpreadFf = w[2];
            s.pressureSpreadPp = w[3], s.pressureSpreadMf = w[4], s.pressureSpreadFf = w[5];
            if (w.size() >= 9) s.jetNoisePp = w[6], s.jetNoiseMf = w[7], s.jetNoiseFf = w[8];
        }
    }
    struct Audio
    {
        std::size_t fall;
        std::string inst;
        int note;
        double e;
        std::uint32_t seed;
        lumi::measure::SustainedTone m;
    };
    std::vector<BreathCase> cases;
    std::vector<Audio> tones;
    for (std::size_t i = 0; i < keys.size(); ++i)
        for (std::size_t k = 0; k < strengths.size(); ++k)
        {
            cases.push_back({keys[i].first, strengths[k].first});
            for (const int n : keys[i].second)
                for (int w = 0; w < kBreathSeeds; ++w)
                    tones.push_back({cases.size() - 1, keys[i].first, n, strengths[k].second,
                                     static_cast<std::uint32_t>(1 + 1000 * i + 100 * k + 4 * (n % 25) + static_cast<std::uint32_t>(w)), {}});
        }
    const auto preRoll = static_cast<std::size_t>(0.3 * kRate);
    const auto frames = static_cast<std::int64_t>(4.0 * kRate);
    parallelJe(tones.size(), [&](std::size_t i) {
        Audio& x = tones[i];
        const BrassPerformance& s = play.at(x.inst);
        BrassStroke a = sustainedTone(s, x.note, 4.0, x.seed);
        a.expression = x.e;
        std::vector<float> tone;
        computeBrassTone(s, a, tone, frames);
        std::vector<double> channel(preRoll, 0.0), power(preRoll, 0.0);
        for (const float v : tone)
        {
            channel.push_back(v);
            power.push_back(static_cast<double>(v) * v);
        }
        const double expected = targetToneHz(s, x.note);
        if (x.inst == "alphorn")
            x.m = lumi::measure::measureSustainedTone(channel, power, preRoll + static_cast<std::size_t>(2.3 * kRate),
                                               preRoll + static_cast<std::size_t>(2.93 * kRate), kRate, expected);
        else if (const auto g = lumi::measure::heldWindow(power, kRate))
            x.m = lumi::measure::measureSustainedTone(channel, power, g->from, g->to, kRate, expected);
    });
    for (std::size_t f = 0; f < cases.size(); ++f)
    {
        std::vector<double> c, d, c02, c28, c820, n, nh;
        for (const Audio& x : tones)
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
        REQUIRE_MESSAGE(c.size() * 2 > static_cast<std::size_t>(4 * kBreathSeeds), cases[f].templateValue << " " << cases[f].strength << ": too few valid tones");
        cases[f].sdCent = medianOf(c);
        cases[f].sdDb = medianOf(d);
        cases[f].cent02 = medianOf(c02);
        cases[f].cent28 = medianOf(c28);
        cases[f].cent820 = medianOf(c820);
        cases[f].noiseDb = medianOf(n);
        cases[f].noiseHighDb = medianOf(nh);
    }
    return cases;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-10d-3 guard: fluctuation and noise per instrument against the measurement report (werte/blech_atem.txt)")
{
    // Die Vorgaben aus 34m-10d-2 durch die Kette des Messberichts (`InstrumentMeasure/Dauerton`), je Instrument und Staerke
    // der Median ueber vier Tasten und vier Saaten. Zwei Pruefungen:
    // (1) gegen die Aufnahmen (`kAtemZiele`): Schwankung von Tonhoehe und Pegel innerhalb Faktor 2, Geraeusch 0,1–2 kHz
    //     innerhalb 8 dB;
    // (2) gegen `werte/blech_atem.txt` (der Stand nach der Feinstimmung): jede Zahl auf 5 % bzw. 0,5 dB. Neu schreiben mit
    //     LUMIVIZ_BLECH_ATEM_SCHREIBEN=1 (nach einer gewollten Aenderung an Kern, Vorgaben oder Messkette; Diff pruefen).
    const auto t0 = std::chrono::steady_clock::now();
    const std::vector<BreathCase> f = breathKeyRange();
    MESSAGE(f.size() << " cases in " << std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() << " s");
    for (const BreathCase& x : f)
        MESSAGE(x.templateValue << " " << x.strength << ": " << x.sdCent << " Cent (" << x.cent02 << " / " << x.cent28 << " / " << x.cent820
                          << "), " << x.sdDb << " dB, noise " << x.noiseDb << " / " << x.noiseHighDb << " dB");
    const auto withinFactor = [](double a, double b) { return a / b < kBreathFactor && b / a < kBreathFactor; };
    for (const BreathCase& x : f)
    {
        INFO(x.templateValue << " " << x.strength);
        bool cent = false, level = false, noise = false, target = false;
        std::ostringstream versus;
        for (const BreathTarget& z : kBreathTargets)
            if (x.templateValue == z.templateValue && x.strength == z.strength)
            {
                target = true;
                cent = cent || withinFactor(x.sdCent, z.sdCent);
                level = level || withinFactor(x.sdDb, z.sdDb);
                noise = noise || std::abs(x.noiseDb - z.noiseDb) < kBreathNoiseDb;
                versus << " " << z.source << " " << z.sdCent << " Cent / " << z.sdDb << " dB / " << z.noiseDb << " dB;";
            }
        REQUIRE(target);
        INFO("recordings:" << versus.str());
        CHECK_MESSAGE(cent, "Pitch " << x.sdCent << " cents not within a factor of 2");
        CHECK_MESSAGE(level, "Level " << x.sdDb << " dB not within a factor of 2");
        CHECK_MESSAGE(noise, "Noise " << x.noiseDb << " dB not within 8 dB");
    }
    const char* write = std::getenv("LUMIVIZ_BLECH_ATEM_SCHREIBEN");
    if (write != nullptr && std::string(write) == "1")
    {
        std::ofstream out(breathFile(), std::ios::binary);
        out << "# Blech: Schwankung und Geraeusch der Vorgaben (34m-10d-2) durch die Kette des Messberichts S279, Median ueber\n"
               "# vier Tasten und vier Saaten. Geschrieben vom Test \"InstrumentModels 34m-10d-3 Waechter\" mit\n"
               "# LUMIVIZ_BLECH_ATEM_SCHREIBEN=1 — nicht von Hand aendern. Spalten: Instrument, Staerke, SD Cent, Cent 0-2 / 2-8 /\n"
               "# 8-20 Hz, SD dB, Geraeusch 0,1-2 kHz und 2-8 kHz gegen den ganzen Ton (dB).\n";
        for (const BreathCase& x : f)
        {
            char z[200];
            std::snprintf(z, sizeof z, "%s %s %.3f %.3f %.3f %.3f %.3f %.2f %.2f\n", x.templateValue.c_str(), x.strength.c_str(), x.sdCent, x.cent02,
                          x.cent28, x.cent820, x.sdDb, x.noiseDb, x.noiseHighDb);
            out << z;
        }
        REQUIRE(out.good());
        MESSAGE("written: " << breathFile().string());
        return;
    }
    std::ifstream in(breathFile());
    REQUIRE_MESSAGE(in.good(), "werte/blech_atem.txt missing — LUMIVIZ_BLECH_ATEM_SCHREIBEN=1");
    std::size_t loaded = 0;
    std::string row;
    while (std::getline(in, row))
    {
        if (row.empty() || row[0] == '#') continue;
        std::istringstream z(row);
        BreathCase b;
        z >> b.templateValue >> b.strength >> b.sdCent >> b.cent02 >> b.cent28 >> b.cent820 >> b.sdDb >> b.noiseDb >> b.noiseHighDb;
        const auto x = std::find_if(f.begin(), f.end(), [&](const BreathCase& a) { return a.templateValue == b.templateValue && a.strength == b.strength; });
        REQUIRE_MESSAGE(x != f.end(), b.templateValue << " " << b.strength << " is in the file but not in the key range");
        ++loaded;
        INFO(b.templateValue << " " << b.strength);
        CHECK(x->sdCent == doctest::Approx(b.sdCent).epsilon(0.05));
        CHECK(x->cent02 == doctest::Approx(b.cent02).epsilon(0.05));
        CHECK(x->cent28 == doctest::Approx(b.cent28).epsilon(0.05));
        CHECK(x->cent820 == doctest::Approx(b.cent820).epsilon(0.05));
        CHECK(x->sdDb == doctest::Approx(b.sdDb).epsilon(0.05));
        CHECK(std::abs(x->noiseDb - b.noiseDb) < 0.5);
        CHECK(std::abs(x->noiseHighDb - b.noiseHighDb) < 0.5);
    }
    CHECK(loaded == f.size());
}

namespace
{

/// 34m-10f-1: die Neigung der Ausgleichsgeraden ln Q ueber ln f (fuer die Probe ausserhalb der Punkte).
double tiltLnLn(const std::vector<std::pair<double, double>>& p)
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

TEST_CASE("InstrumentModels 34m-10f-1 flow law: the measuring points of the report S281; log-linear in between; alphorn like trombone")
{
    const BrassPerformance& tr = templateValue("trumpet").performance;
    const BrassPerformance& po = templateValue("trombone").performance;
    const BrassPerformance& al = templateValue("alphorn").performance;
    REQUIRE(withFlow(tr));
    REQUIRE(withFlow(po));
    REQUIRE(withFlow(al));
    const auto exact = [](double x) { return doctest::Approx(x).epsilon(1e-12); };

    // Trompete, Fréour u. a. 2010 (Bericht §1.1, Mittel Q1): B♭3, D5, B♭5 je pp / mf / ff
    const struct
    {
        int note;
        double pp, mf, ff;
    } trumpet[] = {{58, 0.134, 0.347, 0.477}, {74, 0.063, 0.197, 0.297}, {82, 0.028, 0.103, 0.187}};
    for (const auto& m : trumpet)
    {
        CAPTURE(m.note);
        CHECK(flowLs(tr, m.note, 0.0) == exact(m.pp));
        CHECK(flowLs(tr, m.note, 0.5) == exact(m.mf));
        CHECK(flowLs(tr, m.note, 1.0) == exact(m.ff));
    }
    // zwischen den Staerken log Q linear, zwischen den Toenen log Q linear ueber log f (66 liegt genau zwischen 58 und 74)
    CHECK(flowLs(tr, 58, 0.25) == exact(std::sqrt(0.134 * 0.347)));
    CHECK(flowLs(tr, 58, 0.75) == exact(std::sqrt(0.347 * 0.477)));
    CHECK(flowLs(tr, 66, 0.5) == exact(std::sqrt(0.347 * 0.197)));
    // ausserhalb mit der Neigung der Ausgleichsgeraden der Staerke (die Trompete spielt ab F♯3 = 54)
    const auto hz = [](int n) { return 440.0 * std::exp2((n - 69) / 12.0); };
    const double a = tiltLnLn({{hz(58), 0.347}, {hz(74), 0.197}, {hz(82), 0.103}});
    // Bericht §2: mf a = 0,88 aus den beiden Endpunkten; die Ausgleichsgerade ueber alle drei Punkte gibt 0,84
    CHECK(a == doctest::Approx(-0.84).epsilon(0.01));
    CHECK(flowLs(tr, 54, 0.5) == doctest::Approx(0.347 * std::pow(hz(54) / hz(58), a)).epsilon(1e-12));
    CHECK(flowLs(tr, 54, 0.5) > flowLs(tr, 58, 0.5));  // der Fluss faellt mit der Tonhoehe (Kruger u. a. 2006)
    CHECK(flowLs(tr, 50, 0.5) == 0.0);                   // nicht spielbar
    CHECK(flowLs(tr, 58, -1.0) == exact(0.134));          // die Staerke auf 0 … 1
    CHECK(flowLs(tr, 58, 2.0) == exact(0.477));

    // Posaune, Fréour 2013 Fig. 6.12 (mf) und Fig. 6.13 (pp, ff) — je Staerke eigene Punkte
    CHECK(flowAtHz(po, 114.0, 0.0) == exact(0.12));
    CHECK(flowAtHz(po, 114.0, 0.5) == exact(0.320));
    CHECK(flowAtHz(po, 114.0, 1.0) == exact(0.78));
    CHECK(flowAtHz(po, 168.0, 0.0) == exact(0.19));
    CHECK(flowAtHz(po, 170.0, 0.5) == exact(0.345));
    CHECK(flowAtHz(po, 450.0, 1.0) == exact(0.49));
    CHECK(flowAtHz(po, 570.0, 0.5) == exact(0.197));
    // ff bei 570 Hz liegt ausserhalb der Punkte von ff (bis 450) — Neigung der Ausgleichsgeraden
    const double aFf = tiltLnLn({{114.0, 0.78}, {168.0, 0.78}, {228.0, 0.62}, {283.0, 0.61}, {340.0, 0.48}, {450.0, 0.49}});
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
    BrassPerformance without = tr;
    without.flow.clear();
    CHECK_FALSE(withFlow(without));
    CHECK(flowLs(without, 58, 0.5) == 0.0);
    BrassPerformance withoutFf = tr;
    for (FlowPoint& p : withoutFf.flow) p.ff = 0.0;
    CHECK_FALSE(withFlow(withoutFf));
}

TEST_CASE("InstrumentModels 34m-10f-1 table and info: airFlow in Breath with its source; outside the fingerprint; flow per key and velocity level")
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
    for (const auto& [name, source] : {std::pair<const char*, const char*>{"trumpet", "freour2010"}, {"trombone", "freour2013"},
                                       {"alphorn", "freour2013"}})
    {
        CAPTURE(name);
        const Values w = valuesOf(templateValue(name));
        const std::vector<std::string>* q = w.sourcesOf("airFlow");
        REQUIRE(q != nullptr);
        CHECK(*q == std::vector<std::string>{source});
    }

    // ein anderes Gesetz laesst nichts Gestimmtes veralten
    const Values defaultValue = valuesFromEvidence(templateValue("trumpet"));
    Values different = defaultValue;
    different.set("airFlow", List{});
    for (const std::string& g : tunedNames()) CHECK(inputsFingerprint(t, different, g) == inputsFingerprint(t, defaultValue, g));

    // Werte ↔ Spiel: das Gesetz kommt durch
    const BrassPerformance performance = performanceFrom(defaultValue);
    REQUIRE(performance.flow.size() == templateValue("trumpet").performance.flow.size());
    CHECK(flowLs(performance, 74, 0.5) == flowLs(templateValue("trumpet").performance, 74, 0.5));

    // die Auskunft: Staerke wie im Ton — Stufe an der Taste (gestimmt) mal Faktor der Spuren
    REQUIRE(coreType().flowLawFrom);
    const FlowLaw law = coreType().flowLawFrom(defaultValue);
    REQUIRE(law);
    for (const int n : {54, 58, 66, 74, 82})
        for (const double velocityLevel : {0.0, -6.0, -14.0})
            for (const double factor : {1.0, 0.6, 0.0})
            {
                CAPTURE(n);
                CAPTURE(velocityLevel);
                CAPTURE(factor);
                // FS1 a: der Pegel (Stufe und Faktor ueber die gestimmten Kurven) gegen die gespielte Dynamik der Taste
                CHECK(law(n, velocityLevel, factor, 1.0) ==
                      flowLs(performance, n, flowStrengthAtLevel(performance, n, levelDbAt(performance, n, velocityLevel, factor))));
                // FS1-1 a: der Massstab des Musters teilt den Pegel
                CHECK(law(n, velocityLevel, factor, 0.5) ==
                      flowLs(performance, n, flowStrengthAtLevel(performance, n, levelDbAt(performance, n, velocityLevel, factor) / 0.5)));
            }
    CHECK(law(50, 0.0, 1.0, 1.0) == 0.0);
    CHECK(law(58, -14.0, 1.0, 1.0) < law(58, 0.0, 1.0, 1.0));  // leiser blaest weniger Luft
    // ohne Tafel die Staerke des Kerns (wie 34m-10f-1)
    Values withoutTable = defaultValue;
    withoutTable.set("dynamicLevels", List{});
    const FlowLaw without = coreType().flowLawFrom(withoutTable);
    REQUIRE(without);
    CHECK(without(66, -10.0, 0.8, 1.0) == flowLs(performance, 66, levelAt(performance, 66, -10.0).strength * 0.8));
    // ohne Gesetz atmet das Instrument nicht
    CHECK_FALSE(coreType().flowLawFrom(different));
}

TEST_CASE("InstrumentModels 34m-10f-3 FS1 a: the level of a tone and the strength of the flow from the played dynamics")
{
    const ParameterTable& t = coreType().table;
    const ParameterSpec* a = findSpec(t, "dynamicLevels");
    REQUIRE(a != nullptr);
    CHECK(a->group == "Breath");
    CHECK(a->art == ValueKind::List);
    CHECK_FALSE(a->definesSound);
    CHECK_FALSE(a->inFingerprint);

    const BrassPerformance performance = performanceFrom(valuesFromEvidence(templateValue("trumpet")));
    REQUIRE(performance.dynamicsTable.size() == 29);
    // bei Faktor 1 ist der Pegel genau die Stufe — ueber und unter der Dynamik der Taste
    for (const int n : {54, 58, 66, 74, 82})
        for (const double velocityLevel : {0.0, -3.0, -9.0, -17.5, -30.0})
        {
            CAPTURE(n);
            CAPTURE(velocityLevel);
            CHECK(levelDbAt(performance, n, velocityLevel, 1.0) == doctest::Approx(velocityLevel).epsilon(1e-9).scale(1.0));
        }
    // ein kleinerer Faktor ist leiser, Faktor 0 hoechstens die Dynamik der Taste unter der Stufe
    CHECK(levelDbAt(performance, 66, -6.0, 0.5) < -6.0);
    CHECK(levelDbAt(performance, 66, -6.0, 0.0) < levelDbAt(performance, 66, -6.0, 0.5));

    // die Staerke des Flusses an der Tafel der Taste 58 (pp −22,7, mf −8,9, ff 0)
    CHECK(flowStrengthAtLevel(performance, 58, -30.0) == 0.0);
    CHECK(flowStrengthAtLevel(performance, 58, -22.7) == 0.0);
    CHECK(flowStrengthAtLevel(performance, 58, -8.9) == doctest::Approx(0.5));
    CHECK(flowStrengthAtLevel(performance, 58, -15.8) == doctest::Approx(0.25));
    CHECK(flowStrengthAtLevel(performance, 58, -4.45) == doctest::Approx(0.75));
    CHECK(flowStrengthAtLevel(performance, 58, 0.0) == 1.0);
    // zwischen zwei Tasten linear, ausserhalb die naechste
    CHECK(flowStrengthAtLevel(performance, 50, -10.0) == flowStrengthAtLevel(performance, 54, -10.0));
    // eine mf-Note der Tafel blaest den gemessenen mf-Fluss (die Luecke, die FS1 a schliesst: ueber e nur 27–84 %)
    const FlowLaw g = coreType().flowLawFrom(valuesFromEvidence(templateValue("trumpet")));
    REQUIRE(g);
    CHECK(g(58, -8.9, 1.0, 1.0) == doctest::Approx(0.347).epsilon(1e-9));
    CHECK(g(74, -9.0, 1.0, 1.0) == doctest::Approx(0.197).epsilon(1e-9));
    // FS1-1 a: dieselbe Note in einem Stueck mit gestauchter Dynamik (×0,5, −4,45 dB) blaest denselben Fluss
    CHECK(g(58, -4.45, 1.0, 0.5) == doctest::Approx(0.347).epsilon(1e-9));
    // das Alphorn: −21,5 / −9 / 0 dB an jedem Naturton (Annahme)
    const BrassPerformance alphorn = performanceFrom(valuesFromEvidence(templateValue("alphorn")));
    REQUIRE(alphorn.dynamicsTable.size() == 17);  // BF2 a
    for (const DynamicsPoint& d : alphorn.dynamicsTable)
    {
        CHECK(d.pp == -21.5);
        CHECK(d.mf == -9.0);
        CHECK(d.ff == 0.0);
    }
}

TEST_CASE("InstrumentModels 34m-10f-5 ST1-1 a: partial per key from fundamental and tuned slide; spread after Bertsch 1998")
{
    const ParameterTable& t = coreType().table;
    // die Tafel: der Grundton in Bore, die Streuung als Liste in Breath — beide gehen nicht in den Ton ein
    const ParameterSpec* reason = findSpec(t, "openPipeFundamental");
    REQUIRE(reason != nullptr);
    CHECK(reason->group == "Bore");
    CHECK_FALSE(reason->definesSound);
    CHECK_FALSE(reason->inFingerprint);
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
        const Values w = valuesOf(templateValue(name));  // q zeigt in w: w muss leben (S282, ein Zeiger in ein temporaeres Werte war rot)
        const std::vector<std::string>* q = w.sourcesOf("intonationSpread");
        REQUIRE(q != nullptr);
        CHECK(*q == std::vector<std::string>{"bertsch1998"});
        const std::vector<SpreadPoint>& s = templateValue(name).performance.spread;
        REQUIRE(s.size() == 5);
        CHECK(s.front().partial == 2);
        CHECK(s.front().cent == 14.0);
        CHECK(s.back().partial == 6);
        CHECK(s.back().cent == 8.3);
    }
    // ein anderer Grundton oder eine andere Streuung laesst nichts Gestimmtes veralten
    const Values trumpetW = valuesFromEvidence(templateValue("trumpet"));
    Values different = trumpetW;
    different.set("intonationSpread", List{});
    different.set("openPipeFundamental", 100.0);
    for (const std::string& g : tunedNames()) CHECK(inputsFingerprint(t, different, g) == inputsFingerprint(t, trumpetW, g));

    // der Teilton je Taste mit der gestimmten Zusatzlaenge (Kipppunkt ST1-1 a: eindeutig, die Posaune bleibt ueberall unter
    // einem halben Teilton Rest)
    const BrassPerformance trumpet = performanceFrom(trumpetW);
    const std::map<int, int> trumpetExpected = {{54, 2}, {58, 2}, {59, 3}, {65, 3}, {66, 4}, {70, 4}, {71, 5}, {74, 5}, {75, 6}, {77, 6}, {78, 8}, {82, 8}};
    for (const auto& [n, expected] : trumpetExpected)
    {
        CAPTURE(n);
        CHECK(partialAt(trumpet, n) == expected);
    }
    const BrassPerformance trombone = performanceFrom(valuesFromEvidence(templateValue("trombone")));
    const std::map<int, int> tromboneExpected = {{34, 1}, {41, 2}, {47, 2}, {48, 3}, {53, 3}, {54, 4}, {58, 4}, {59, 5}, {62, 5},
                                            {63, 6}, {65, 6}, {66, 7}, {68, 7}, {69, 8}, {70, 8}, {71, 9}, {72, 9}, {73, 10}, {74, 10}};
    for (const auto& [n, expected] : tromboneExpected)
    {
        CAPTURE(n);
        CHECK(partialAt(trombone, n) == expected);
    }
    // das Alphorn: der Naturton der Taste
    const BrassPerformance& alphorn = templateValue("alphorn").performance;
    for (const Key& key : alphorn.keys) CHECK(partialAt(alphorn, key.note) == key.naturalTone);
    // nicht spielbar oder ohne Grundton: unbekannt
    CHECK(partialAt(trombone, 38) == 0);
    BrassPerformance withoutReason = trumpet;
    withoutReason.tubeFundamentalHz = 0.0;
    CHECK(partialAt(withoutReason, 66) == 0);
    CHECK(spreadCent(withoutReason, 66) == 0.0);

    // die Streuung nach dem Teilton: 2 → 14,0 · 3 → 9,9 · 4 → 7,4 · 5 → 6,7 · 6 → 8,3 Cent; ueber 6 wie 6, Teilton 1 wie 2
    CHECK(spreadCent(trumpet, 56) == 14.0);
    CHECK(spreadCent(trumpet, 62) == 9.9);
    CHECK(spreadCent(trumpet, 68) == 7.4);
    CHECK(spreadCent(trumpet, 72) == 6.7);
    CHECK(spreadCent(trumpet, 76) == 8.3);
    CHECK(spreadCent(trumpet, 80) == 8.3);
    CHECK(spreadCent(trombone, 34) == 14.0);
    CHECK(spreadCent(trombone, 74) == 8.3);
    CHECK(spreadCent(trombone, 38) == 0.0);
    CHECK(spreadCent(alphorn, 42) == 14.0);  // Naturton 2
    CHECK(spreadCent(alphorn, 54) == 7.4);   // Naturton 4
    CHECK(spreadCent(alphorn, 80) == 8.3);   // Naturton 18
    // Luecke in der Tafel: linear zwischen den Nachbarn
    BrassPerformance gap = trumpet;
    gap.spread = {{2, 14.0}, {6, 6.0}};
    CHECK(spreadCent(gap, 66) == doctest::Approx(10.0));  // Teilton 4

    // ST1-2 a: die SD auf der Lippe ist die Streuung durch den Betrag des gestimmten Anteils, hoechstens 50 Cent; ohne Stimmung
    // gleich der Streuung
    BrassPerformance share = trumpet;
    share.lipSharePerNote = Curve{};
    CHECK(spreadOnLip(share, 66) == spreadCent(share, 66));
    share.lipSharePerNote.points = {{54, 0.5}, {66, 0.5}, {72, -0.25}, {80, 0.05}};
    CHECK(spreadOnLip(share, 66) == doctest::Approx(2.0 * 7.4));
    CHECK(spreadOnLip(share, 72) == doctest::Approx(4.0 * 6.7));
    CHECK(spreadOnLip(share, 80) == kSpreadLipMaxCent);
    CHECK(spreadOnLip(share, 38) == 0.0);
    // der gestimmte Anteil liegt im Beleg fuer jede spielbare Taste
    REQUIRE_FALSE(trumpet.lipSharePerNote.points.empty());
    CHECK(trumpet.lipSharePerNote.points.size() == trumpet.keys.size());

    // die Auskunft des Kerns: dasselbe Gesetz aus den Werten (die SD auf der Lippe); ohne Tafel keines
    REQUIRE(coreType().spreadLawFrom);
    const SpreadLaw g = coreType().spreadLawFrom(trumpetW);
    REQUIRE(g);
    for (int n = 50; n <= 85; ++n) CHECK(g(n) == spreadOnLip(trumpet, n));
    CHECK_FALSE(coreType().spreadLawFrom(different));
}

// --- 34m-10g (LB1-1 a, S286): die zweite Schwingung der Lippe (Cullen u. a. 2000) ---------------------------------------

TEST_CASE("InstrumentModels 34m-10g core lipReed: the second oscillation of the lip — without strength bit for bit; with it the lip plays below the resonance")
{
    // Herleitung docs/modellierung/lippe-rohr/2026-12-18_S286_herleitung_lippe_biegung.md: mit einer Schwingung nach aussen
    // bleibt der Ton ueber der Spitze der Impedanz; mit der zweiten (nach innen, 18 % hoeher) geht er stetig hindurch.
    // Seit Rechenfassung 4 traegt die Vorlage die zweite Schwingung; `s` ist dieselbe Posaune ohne sie.
    const BrassPerformance two = performanceFrom(valuesFromEvidence(templateValue("trombone")));
    BrassPerformance s = two;
    s.lipTransverseStrength = 0.0;
    const int note = 58;
    const double target = targetToneHz(s, note);
    const auto tone = [&](const BrassPerformance& performance, double lipCent, double strength = 0.5) {
        BrassStroke a;
        a.chain = {{0.0, note, target}};
        a.expression = strength;
        a.holdS = 4.0;
        a.rate = kRate;
        a.lipCent = lipCent;
        BrassInner inner;
        inner.rememberCup = true;
        std::vector<float> t;
        computeBrassTone(performance, a, t, static_cast<std::int64_t>(3.0 * kRate), &inner);
        return std::pair{t, lumi::measure::measureRun(inner, 3.0, blowingPressure(performance, note, strength))};
    };
    // die Staerke 0 aendert nichts, was immer Verhaeltnis und Guete sagen
    BrassPerformance without = s;
    without.lipTransverseRatio = 1.3;
    without.lipTransverseQFactor = 5.0;
    without.lipTransverseAtHz = 0.0;
    CHECK(tone(s, 0.0).first == tone(without, 0.0).first);
    CHECK(tone(s, -150.0).first == tone(without, -150.0).first);
    // die Spitze der Bohrung unter dem Ton
    const lumi::measure::AdmittanceGrid grid =
        lumi::measure::gridFrom([&](double f) { return impedanceInCore(s, valueAtNote(s.slidePerNote, note, Scale::Linear), f); }, 15.0, 600.0, 0.1);
    double peak = 0.0;
    for (const lumi::measure::ImpedancePeak& sp : lumi::measure::peaksFrom(grid))
        if (sp.hz < target) peak = sp.hz;
    REQUIRE(peak > 0.0);
    // mit einer Schwingung: wo immer der Ton steht, liegt er ueber einer Spitze hoechstens einen Halbton darunter — unter dieser
    // Spitze spielt sie nicht (Versatz der Lippe −400 … +100 Cent, Fortissimo)
    std::vector<double> offset;
    for (double c = -400.0; c <= 100.0; c += 25.0) offset.push_back(c);
    std::vector<lumi::measure::BrassRun> one(offset.size());
    parallelJe(offset.size(), [&](std::size_t i) { one[i] = tone(s, offset[i], 1.0).second; });
    int standing = 0;
    for (std::size_t i = 0; i < offset.size(); ++i)
    {
        if (one[i].hz <= 0.0 || !one[i].isSteady || cent(one[i].hz, peak) < -250.0) continue;  // kein Ton oder das Register darunter
        ++standing;
        CAPTURE(offset[i]);
        CHECK(one[i].hz > peak);
    }
    MESSAGE("one oscillation: " << standing << " of " << offset.size() << " offsets with a standing tone in the register");
    CHECK(standing > 0);
    // mit der zweiten (Cullen Tab. B, NG1 a): der Versatz traegt den Ton unter die Spitze, und er steht
    const lumi::measure::BrassRun bottom = tone(two, -300.0).second;
    REQUIRE(bottom.hz > 0.0);
    CHECK(bottom.isSteady);
    CHECK(cent(bottom.hz, peak) < -40.0);
    // die Analyse kennt die zweite Schwingung: an einer Lippe 300 Cent unter der gestimmten liegt der Ton an der Schwelle
    // unter der Spitze (mit einer Schwingung darueber)
    const double fl = target * valueAtNote(s.lipPerNote, note, Scale::Linear) * std::exp2(-300.0 / 1200.0);
    const lumi::measure::Threshold a1 = lumi::measure::thresholdAt(grid, lumi::measure::lipFrom(s), fl);
    const lumi::measure::Threshold a2 = lumi::measure::thresholdAt(grid, lumi::measure::lipFrom(two), fl);
    REQUIRE(a1.pressurePa > 0.0);
    REQUIRE(a2.pressurePa > 0.0);
    CHECK(a1.hz > peak);
    CHECK(a2.hz < peak);
}

// --- 34m-10g-2a (LF1 a, LF2 a, S287): die Luft je Instrument ----------------------------------------------------------

TEST_CASE("InstrumentModels 34m-10g-2a LF1 a: the air of the instrument — 26.85 degrees in all presets; warmer air raises every resonance by the ratio of c")
{
    // die Werte nach Benade / Keefe bei 26,85 °C (Harrison-Harsley 2018 Tab. 2.4) und nahe 20 °C an den Lehrbuchwerten
    const Air warm = airAt(26.85);
    CHECK(warm.speedOfSound == doctest::Approx(347.23));
    CHECK(warm.density == doctest::Approx(1.1769));
    CHECK(warm.viscosity == doctest::Approx(1.846e-5));
    CHECK(warm.gamma == doctest::Approx(1.4017));
    CHECK(warm.prandtl == doctest::Approx(0.8410 * 0.8410));
    const Air cold = airAt(20.0);
    CHECK(cold.speedOfSound == doctest::Approx(Air{}.speedOfSound).epsilon(0.001));
    CHECK(cold.density == doctest::Approx(Air{}.density).epsilon(0.001));
    // die Vorlagen tragen die Luft der gespielten Bohrung (Rechenfassung 4)
    for (const char* name : {"trombone", "trumpet", "alphorn"}) CHECK(templateValue(name).performance.air().speedOfSound == warm.speedOfSound);
    // waermere Luft: die Resonanzen der Bohrung und die Impedanz, die die Lippe im Kern sieht, steigen um c(T) / c
    const double expected = cent(warm.speedOfSound, cold.speedOfSound);
    CHECK(expected == doctest::Approx(19.8).epsilon(0.01));
    for (const char* name : {"trumpet", "alphorn"})
    {
        const BrassPerformance& w = templateValue(name).performance;
        BrassPerformance s = w;
        s.airC = 20.0;
        prepare(s);
        const std::vector<double> a = registerPeaks(s, 0.0, 800.0), b = registerPeaks(w, 0.0, 800.0);
        REQUIRE(a.size() >= 6);
        REQUIRE(b.size() >= 6);
        for (std::size_t i = 1; i < 6; ++i) CHECK(cent(b[i], a[i]) == doctest::Approx(expected).epsilon(0.05));
        const auto peakInCore = [](const BrassPerformance& x, double umHz) {
            double best = 0.0, bestHz = 0.0;
            for (double f = umHz * 0.94; f <= umHz * 1.06; f += 0.05)
                if (const double z = std::abs(impedanceInCore(x, 0.0, f)); z > best) best = z, bestHz = f;
            return bestHz;
        };
        const double coldPeak = peakInCore(s, a[3]);
        const double warmPeak = peakInCore(w, b[3]);
        CHECK(cent(warmPeak, coldPeak) == doctest::Approx(expected).epsilon(0.1));
    }
    // LF2 a: Stimmzug und Kegel 1 als Argument; die Vorgaben geben die Bohrung wie bisher
    CHECK(trumpetSmithWatkins().cylinderLengthM == trumpetSmithWatkins(kTrumpetTuningSlideM).cylinderLengthM);
    CHECK(kTrumpetTuningSlideM == 0.021);
    CHECK(trumpetSmithWatkins(0.0581).cylinderLengthM == doctest::Approx(trumpetSmithWatkins().cylinderLengthM + 0.0371));
    CHECK(length(alphorn(0.750)) == doctest::Approx(length(alphorn()) - (kAlphornCone1M - 0.750)));
    // das Alphorn in der Spanne der Hersteller ohne Mundstueck (LF2 a: 3,40–3,47 m)
    const double withoutMouthpiece = length(alphorn()) - templateValue("alphorn").performance.mouthpieceM;
    CHECK(withoutMouthpiece >= 3.3995);
    CHECK(withoutMouthpiece <= 3.47);
}

/// Proben 34m-10g-2d (S292) fuer beide Messfaelle: LUMIVIZ_34M10G_RUNDUNG=<p>, LUMIVIZ_34M10G_ZUGREGEL=<Anteil>,<Cent>,
/// LUMIVIZ_34M10G_STIMMDECKEL=<Pa>; ohne sie bleibt das Spiel, wie es ist. Gibt den Text fuer den Kopf der Messung.
static std::string tuningProbe(BrassPerformance& s)
{
    const auto text = [](const char* name) {
        const char* t = std::getenv(name);
        return std::string(t ? t : "");
    };
    std::string out;
    if (const std::string t = text("LUMIVIZ_34M10G_RUNDUNG"); !t.empty()) s.lipTransverseRounding = std::atof(t.c_str()), out += ", Rundung p " + t;
    if (const std::string t = text("LUMIVIZ_34M10G_ZUGREGEL"); t.find(',') != std::string::npos)
    {
        s.slideExtra = std::atof(t.c_str());
        s.slidePositionCent = std::atof(t.substr(t.find(',') + 1).c_str());
        out += ", Zugregel " + t;
    }
    if (const std::string t = text("LUMIVIZ_34M10G_STIMMDECKEL"); !t.empty()) s.pressureMaxPa = std::atof(t.c_str()), out += ", Stimmer mit Deckel " + t + " Pa";
    return out;
}

TEST_CASE("InstrumentModels 34m-10g measurement case: the second oscillation tuned against the target quantities (LUMIVIZ_34M10G_MESSUNG=<datei.md>)")
{
    const char* target = std::getenv("LUMIVIZ_34M10G_MESSUNG");
    if (!target || !*target)
    {
        MESSAGE("LUMIVIZ_34M10G_MESSUNG=<datei.md> not set — nothing measured (LUMIVIZ_34M10G_QUER=<a2>,<f2/f1>,<Q2/Q1>; "
                "LUMIVIZ_34M10G_NUR=trombone,trumpet,alphorn; LUMIVIZ_34M10G_TASTEN=46,58,…)");
        return;
    }
    const auto list = [](const char* text) {
        std::vector<double> r;
        if (!text) return r;
        std::istringstream z(text);
        std::string t;
        while (std::getline(z, t, ',')) r.push_back(std::atof(t.c_str()));
        return r;
    };
    std::vector<double> transverse = list(std::getenv("LUMIVIZ_34M10G_QUER"));
    if (transverse.size() != 3) transverse = {1.1, 1.18, 1.2};
    const char* textOnly = std::getenv("LUMIVIZ_34M10G_NUR");
    const std::string only = textOnly ? textOnly : "";
    std::vector<int> keys;
    for (const double x : list(std::getenv("LUMIVIZ_34M10G_TASTEN"))) keys.push_back(static_cast<int>(x));
    std::ofstream md(target);
    REQUIRE(md.good());
    md << "# 34m-10g Messfall: die zweite Schwingung der Lippe gestimmt (LUMIVIZ_34M10G_MESSUNG)\n\n"
       << "Staerke a2 = " << transverse[0] << ", f2/f1 = " << transverse[1] << ", Q2 = " << transverse[2] << " · Q (0 = eine Schwingung wie bisher). "
       << "Gestimmt mit `blechStimmung` aus der Vorlage; danach je Taste ueber `rechneBlechTon`: die Reichweite der Linie *lip* im mf "
          "(statisch je 25 Cent von −400 bis +250, Ton steht; Ende am Abriss oder an einem Sprung ueber 60 Cent), die Steigung um 0 "
          "(±10 Cent), die Energie neben den Teiltoenen (34m-K1) bei pp / mf / ff.\n";
    const char* st[3] = {"pp", "mf", "ff"};
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        if (!only.empty() && only.find(name) == std::string::npos) continue;
        BrassPerformance s = templateValue(name).performance;
        s.lipTransverseStrength = transverse[0];
        s.lipTransverseRatio = transverse[1];
        // Probe: Masse und Guete der ersten Schwingung (LUMIVIZ_34M10G_LIPPE=<µ kg/m²>,<Q>[,<bei Hz>,<Exponent>]; 0 = die der
        // Vorlage; mit vier Werten die Masse als Gesetz µ · (f_L / bei)^Exponent, 34m-10g-2b)
        if (const std::vector<double> lip = list(std::getenv("LUMIVIZ_34M10G_LIPPE")); lip.size() == 2 || lip.size() == 4)
        {
            if (lip[0] > 0.0) s.lipMassPerArea = lip[0];
            if (lip[1] > 0.0) s.lipQFactor = lip[1];
            if (lip.size() == 4) s.lipMassAtHz = lip[2], s.lipMassExponent = lip[3];
        }
        // Probe: der Ruhespalt als Gesetz (LUMIVIZ_34M10G_SPALT=<H m>,<bei Hz>,<Exponent>; 34m-10g-2b)
        if (const std::vector<double> gap = list(std::getenv("LUMIVIZ_34M10G_SPALT")); gap.size() == 3)
            s.lipGapM = gap[0], s.lipGapAtHz = gap[1], s.lipGapExponent = gap[2];
        s.lipTransverseQFactor = transverse[2] * s.lipQFactor;
        // Probe 34m-10g-2e (S291): a2 als Gesetz ueber der Lippenfrequenz (LUMIVIZ_34M10G_QUERGESETZ=<bei Hz>,<Exponent>,<hoechstens>)
        if (const std::vector<double> law = list(std::getenv("LUMIVIZ_34M10G_QUERGESETZ")); law.size() == 3)
        {
            s.lipTransverseAtHz = law[0], s.lipTransverseExponent = law[1], s.lipTransverseMax = law[2];
            md << "\na2 als Gesetz: a2 · (f_L / " << law[0] << " Hz)^" << law[1] << ", hoechstens " << law[2] << "\n";
        }
        if (const std::string probe = tuningProbe(s); !probe.empty()) md << "\nStimmer 34m-10g-2d" << probe << "\n";
        md << "\nLippe: µ " << s.lipMassPerArea << " kg/m² (bei " << s.lipMassAtHz << " Hz, Exponent " << s.lipMassExponent << "), Q "
           << s.lipQFactor << ", Q2 " << s.lipTransverseQFactor << ", Ruhespalt " << s.lipGapM * 1e3 << " mm bei " << s.lipGapAtHz
           << " Hz, Exponent " << s.lipGapExponent << "\n";
        // Probe 34m-10g-2a (S287): der Stimmzug und die Luft in der gespielten Bohrung; ohne die Variablen rechnet nichts anders.
        // LUMIVIZ_34M10G_STIMMZUG=<m>: an der Trompete die Laenge des Stimmzugs (Vorgabe 0,0581 m, LR22 a), am Alphorn die
        // Laenge von Kegel 1 (Vorgabe kAlphornKegel1M, LR11-2 a); die Posaune stimmt der Zug.
        // LUMIVIZ_34M10G_LUFT=<°C>: die Luft des Instruments (LF1 a: `BlechSpiel::luftC`), die Ventile mit ihr.
        // Mit LUMIVIZ_34M10G_LUFT_ALS_LAENGE=1 wie in der Herleitung S287 vor dem Bau: waermere Luft als gleichwertig
        // kuerzere Bohrung — alle Laengen mal √(293,15 K / T), die Radien bleiben (ohne ρ·c −1,2 %, Wandverluste +2 %).
        const std::vector<double> tuningSlide = list(std::getenv("LUMIVIZ_34M10G_STIMMZUG"));
        const std::vector<double> airC = list(std::getenv("LUMIVIZ_34M10G_LUFT"));
        if (tuningSlide.size() == 1 || airC.size() == 1)
        {
            if (tuningSlide.size() == 1 && name == "trumpet") s.bore.cylinderLengthM += tuningSlide[0] - kTrumpetTuningSlideM;
            if (tuningSlide.size() == 1 && name == "alphorn") s.bore.input = alphorn(tuningSlide[0]);
            const char* asLengthText = std::getenv("LUMIVIZ_34M10G_LUFT_ALS_LAENGE");
            const bool asLength = asLengthText && *asLengthText == '1';
            double k = 1.0;
            if (airC.size() == 1 && asLength)
            {
                k = std::sqrt(293.15 / (273.15 + airC[0]));
                for (Section& x : s.bore.input.sections) x.lengthM *= k;
                for (Section& x : s.bore.rest.sections) x.lengthM *= k;
                s.bore.cylinderLengthM *= k;
                s.mouthpieceM *= k;
                s.slideMaxM *= k;
                for (double& v : s.valveM) v *= k;
            }
            else if (airC.size() == 1)
            {
                const double previous = s.air().speedOfSound;
                s.airC = airC[0];
                for (double& v : s.valveM) v *= s.air().speedOfSound / previous;
            }
            prepare(s);
            md << "Probe: Stimmzug " << (tuningSlide.size() == 1 ? tuningSlide[0] : -1.0) << " m (−1 = Vorgabe), Luft "
               << (airC.size() == 1 ? airC[0] : 20.0) << " °C " << (asLength ? "als Laengen mal " : "als Luft des Instruments, c = ")
               << (asLength ? k : s.air().speedOfSound) << "\n";
        }
        // Probe: nur die Lage der Resonanzen der Bohrung zum Zielton je Taste (LUMIVIZ_34M10G_NURSPITZEN=1; ohne Stimmen)
        if (const char* peaksOnly = std::getenv("LUMIVIZ_34M10G_NURSPITZEN"); peaksOnly && *peaksOnly == '1')
        {
            md << "\n## " << name << " — Resonanzen der Bohrung zum Zielton\n\n| Taste | Ziel Hz | Griff / Naturton | Nr. | Spitze Hz | Cent zum Ziel |\n|---|---|---|---|---|---|\n";
            for (const Key& t : s.keys)
            {
                double extra = 0.0;
                for (std::size_t k = 0; k < s.valveM.size(); ++k)
                    if (t.grip >= 0 && (t.grip & (1 << k))) extra += s.valveM[k];
                const double hz = targetToneHz(s, t.note);
                const std::vector<double> peaks = registerPeaks(s, extra, 1.5 * hz);
                std::size_t nearest = 0;
                for (std::size_t i = 1; i < peaks.size(); ++i)
                    if (std::abs(cent(peaks[i], hz)) < std::abs(cent(peaks[nearest], hz))) nearest = i;
                char z[200];
                std::snprintf(z, sizeof z, "| %d | %.2f | %d | %zu | %.2f | %+.1f |\n", t.note, hz, t.naturalTone > 0 ? t.naturalTone : t.grip, nearest + 1,
                              peaks.empty() ? 0.0 : peaks[nearest], peaks.empty() ? 0.0 : cent(peaks[nearest], hz));
                md << z;
            }
            md.flush();
            continue;
        }
        const bool modal = s.resonator == Resonator::Modal;
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<lumi::measure::BrassKeyReport> report;
        const lumi::measure::BrassTuning g = lumi::measure::brassTuning(s, keys, &report);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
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
        struct Placement
        {
            int note = 0;
            double peakCent = 0.0, tone0 = 0.0, ab = 0.0, isOpen = 0.0, downAt = 0.0, upAt = 0.0, slopeDown = 0.0, slopeUp = 0.0;
            bool tone = false;
            std::array<double, 3> beside = {100.0, 100.0, 100.0};
        };
        std::vector<Placement> placements(report.size());
        std::vector<double> offset;
        for (double c = -400.0; c <= 250.0 + 1e-9; c += 25.0) offset.push_back(c);
        const auto play = [&](int note, double e, double lipCent) {
            const double hz = targetToneHz(s, note);
            const double duration = modal ? 12.0 : (hz < 300.0 ? 6.0 : 4.0);
            BrassStroke a;
            a.chain = {{0.0, note, hz}};
            a.expression = e;
            a.holdS = duration + 1.0;
            a.rate = kRate;
            a.lipCent = lipCent;
            BrassInner inner;
            inner.rememberCup = true;
            std::vector<float> t;
            computeBrassTone(s, a, t, static_cast<std::int64_t>(duration * kRate), &inner);
            const lumi::measure::BrassRun l = lumi::measure::measureRun(inner, duration, blowingPressure(s, note, e));
            return l.hz > 0.0 && l.strokeRel > 0.3 ? cent(l.hz, hz) : 1e9;
        };
        for (std::size_t i = 0; i < report.size(); ++i) placements[i].note = report[i].note;
        std::vector<std::vector<double>> tones(report.size(), std::vector<double>(offset.size(), 1e9));
        parallelJe(report.size() * offset.size(), [&](std::size_t k) {
            const std::size_t i = k / offset.size(), j = k % offset.size();
            if (report[i].strength[1].isSteady) tones[i][j] = play(report[i].note, 0.5, offset[j]);
        });
        parallelJe(report.size(), [&](std::size_t i) {
            Placement& l = placements[i];
            const lumi::measure::BrassKeyReport& r = report[i];
            if (!r.strength[1].isSteady) return;
            const double hz = r.targetHz;
            const lumi::measure::AdmittanceGrid grid =
                lumi::measure::gridFrom([&](double f) { return impedanceInCore(s, r.extraM, f); }, 15.0, 1.3 * hz, 0.1);
            double peak = 0.0;
            for (const lumi::measure::ImpedancePeak& sp : lumi::measure::peaksFrom(grid))
                if (sp.hz < hz * std::exp2(100.0 / 1200.0) && (peak == 0.0 || std::abs(cent(sp.hz, hz)) < std::abs(cent(peak, hz)))) peak = sp.hz;
            l.peakCent = peak > 0.0 ? cent(peak, hz) : 0.0;
            const std::size_t null = static_cast<std::size_t>(std::find(offset.begin(), offset.end(), 0.0) - offset.begin());
            l.tone = tones[i][null] < 1e8;
            if (!l.tone) return;
            l.tone0 = tones[i][null];
            double last = l.tone0;
            l.ab = l.isOpen = l.tone0;
            for (std::size_t j = null; j-- > 0;)
            {
                if (tones[i][j] > 1e8 || std::abs(tones[i][j] - last) > 60.0) break;
                last = l.ab = tones[i][j];
                l.downAt = offset[j];
            }
            last = l.tone0;
            for (std::size_t j = null + 1; j < offset.size(); ++j)
            {
                if (tones[i][j] > 1e8 || std::abs(tones[i][j] - last) > 60.0) break;
                last = l.isOpen = tones[i][j];
                l.upAt = offset[j];
            }
            const double u = play(r.note, 0.5, -10.0), o = play(r.note, 0.5, 10.0);
            l.slopeDown = u < 1e8 ? (l.tone0 - u) / 10.0 : 0.0;
            l.slopeUp = o < 1e8 ? (o - l.tone0) / 10.0 : 0.0;
            for (std::size_t k = 0; k < 3; ++k)
                if (r.strength[k].isSteady) l.beside[k] = secondaryDb(s, r.note, k);
        });
        // --- der Bericht
        md << "\n## " << name << "\n\nGestimmt in " << seconds << " s auf " << kPoolMax << " Threads.\n\n"
           << "| Taste | Reg. | Zusatz m | Spitze Cent | S Pa | pp / mf / ff Cent | pp / mf / ff dB(A) | halb s pp / mf / ff | lip ab (bei) | lip auf (bei) | "
              "Steigung ab / auf | neben dB pp / mf / ff |\n|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        std::array<int, 3> carries = {0, 0, 0};
        std::array<double, 3> lo = {1e9, 1e9, 1e9}, hi = {-1e9, -1e9, -1e9};
        std::array<std::string, 3> rejected;
        std::vector<double> allDown, allUp;
        int secondaryAbove = 0;
        std::string secondaryWhere;
        char z[400];
        for (std::size_t i = 0; i < report.size(); ++i)
        {
            const lumi::measure::BrassKeyReport& r = report[i];
            const Placement& l = placements[i];
            const auto c3 = [&](auto value) {
                std::string t;
                for (std::size_t k = 0; k < 3; ++k)
                {
                    char w[32];
                    if (r.strength[k].isSteady)
                        std::snprintf(w, sizeof w, "%+.1f", value(r.strength[k]));
                    else
                        std::snprintf(w, sizeof w, "–");
                    t += (k ? " / " : "") + std::string(w);
                }
                return t;
            };
            std::snprintf(z, sizeof z, "| %d | %d | %.4f | %+.0f | %.0f%s | ", r.note, r.peak, r.extraM, l.peakCent, r.thresholdPa, r.placeOnTone ? "" : "*");
            md << z << c3([](const lumi::measure::BrassStrengthReport& b) { return b.cent; }) << " | "
               << c3([](const lumi::measure::BrassStrengthReport& b) { return b.levelDbA; }) << " | "
               << c3([](const lumi::measure::BrassStrengthReport& b) { return b.halfS; }) << " | ";
            if (l.tone)
            {
                std::snprintf(z, sizeof z, "%+.0f (%+.0f) | %+.0f (%+.0f) | %.2f / %.2f | %.0f / %.0f / %.0f |\n", l.ab - l.tone0, l.downAt, l.isOpen - l.tone0,
                              l.upAt, l.slopeDown, l.slopeUp, l.beside[0], l.beside[1], l.beside[2]);
                allDown.push_back(l.ab - l.tone0);
                allUp.push_back(l.isOpen - l.tone0);
            }
            else
                std::snprintf(z, sizeof z, "– | – | – | – |\n");
            md << z;
            for (std::size_t k = 0; k < 3; ++k)
            {
                if (r.strength[k].isSteady && std::abs(r.strength[k].cent) <= 10.0)
                {
                    ++carries[k];
                    lo[k] = std::min(lo[k], r.strength[k].levelDbA);
                    hi[k] = std::max(hi[k], r.strength[k].levelDbA);
                }
                else
                    rejected[k] += " " + std::to_string(r.note);
                if (l.beside[k] < 99.0 && l.beside[k] > kPeriodicDb)
                {
                    ++secondaryAbove;
                    secondaryWhere += " " + std::to_string(r.note) + st[k];
                }
            }
            md.flush();
        }
        md << "\n";
        for (std::size_t k = 0; k < 3; ++k)
        {
            md << "- " << st[k] << ": " << carries[k] << " of " << report.size() << " Tasten auf ±10 Cent; nicht:" << (rejected[k].empty() ? " –" : rejected[k])
               << "; Pegel ueber die tragenden " << hi[k] - lo[k] << " dB(A)\n";
            MESSAGE(name << " " << st[k] << ": " << carries[k] << " / " << report.size() << " to ±10 cents, not:" << rejected[k] << ", level " << hi[k] - lo[k]
                         << " dB(A)");
        }
        const auto median = [](std::vector<double> v) {
            if (v.empty()) return 0.0;
            std::sort(v.begin(), v.end());
            return v[v.size() / 2];
        };
        std::sort(allDown.begin(), allDown.end());
        std::sort(allUp.begin(), allUp.end());
        if (!allDown.empty())
        {
            std::snprintf(z, sizeof z, "- lip im mf: ab Median %.0f (%.0f … %.0f), auf Median %.0f (%.0f … %.0f) Cent\n", median(allDown), allDown.front(),
                          allDown.back(), median(allUp), allUp.front(), allUp.back());
            md << z;
            MESSAGE(name << " " << z);
        }
        md << "- neben den Teiltoenen ueber −40 dB: " << secondaryAbove << " Faelle:" << (secondaryWhere.empty() ? " –" : secondaryWhere) << "\n";
        // 34m-10g-2a (S287): der Ton im Tal der Schwelle je Taste (Cent zum Ziel) — daran wird der Stimmzug gestellt (wie LR22 a)
        md << "- Ton im Tal der Schwelle (Taste: Cent zum Ziel):";
        for (const lumi::measure::BrassKeyReport& r : report)
        {
            std::snprintf(z, sizeof z, " %d: %+.1f;", r.note, r.valleyCent);
            md << z;
        }
        md << "\n";
        md << "\nDer Ton im mf je Versatz der Linie *lip* (Cent zum Ziel; – = kein Ton):\n\n| Taste |";
        for (const double c : offset) md << " " << c << " |";
        md << "\n|---|";
        for (std::size_t j = 0; j < offset.size(); ++j) md << "---|";
        md << "\n";
        for (std::size_t i = 0; i < report.size(); ++i)
        {
            md << "| " << report[i].note << " |";
            for (std::size_t j = 0; j < offset.size(); ++j)
            {
                if (tones[i][j] > 1e8)
                    md << " – |";
                else
                {
                    std::snprintf(z, sizeof z, " %+.0f |", tones[i][j]);
                    md << z;
                }
            }
            md << "\n";
        }
        MESSAGE(name << ": tuned in " << seconds << " s, beside it above -40 dB: " << secondaryAbove << secondaryWhere);
        md.flush();
    }
    MESSAGE("written: " << std::string(target));
}

// --- 34m-10g-2b (S288): Lippenwerte beider Schwingungen gegen die gemessenen Schwellen -----------------------------------

TEST_CASE("InstrumentModels 34m-10g-2b measurement case: lip sets at the threshold of the analysis against the measurement (LUMIVIZ_34M10G2B_SAETZE=<file>)")
{
    // Je Zeile der Datei ein Satz: name instrument mu muExp Q a2 a2Exp r q2 H Hbei Hexp b
    //   mu(f) = mu · (f/Hbei)^muExp kg/m², a2(f) = a2 · (f/Hbei)^a2Exp, H(f) = H · (f/Hbei)^Hexp m, Q2 = q2 · Q, b in m
    // An der Bohrung der Entscheide LF1 a / LF2 a (Luft 26,85 °C, Trompete Stimmzug 21 mm); Posaune in erster Lage mit
    // LUMIVIZ_34M10G2B_ZUSATZ=<m> (Vorgabe 0,036: der Stimmzug 18 mm ausgezogen wie bei Boutin u. a. 2020).
    // Je Naturton der Messung: die Lippenfrequenz, bei der der Ton an der Schwelle auf dem gespielten Ton liegt, dort die
    // Schwelle S gegen die Messung, der Ruhespalt, der Abstand des Tons zur Resonanz, und der Bereich des Tons, in dem die
    // Schwelle unter 2,06 · S bleibt (der Blasdruck im mf nach LR14 a) — die Reichweite der Lippe nach der linearen Analyse.
    const char* file = std::getenv("LUMIVIZ_34M10G2B_SAETZE");
    const char* target = std::getenv("LUMIVIZ_34M10G2B_MESSUNG");
    if (!file || !*file || !target || !*target)
    {
        MESSAGE("LUMIVIZ_34M10G2B_SAETZE=<file> and LUMIVIZ_34M10G2B_MESSUNG=<datei.md> not set — nothing measured");
        return;
    }
    struct MeasuredPoint
    {
        int naturalTone;
        double hz, pa;
    };
    // Gilbert, Leblanc & Vergez 2018 Abb. 4, Tenorposaune (Recherche S249 §10): gespielt Hz, mittlerer Munddruck im piano
    const std::vector<MeasuredPoint> trombone = {{2, 116.5, 944}, {3, 173.8, 1372}, {4, 232.7, 1779}, {5, 293.9, 2333},
                                            {6, 347.8, 2888}, {7, 414.7, 3916}, {8, 465.2, 5109}};
    // Doc, Vergez & Hannebicq 2023 Tab. I, Trompete, Register 2–6 (Herleitung S250 §3.2)
    const std::vector<MeasuredPoint> trumpet = {{2, 233.08, 1047}, {3, 349.23, 1788}, {4, 466.16, 2477}, {5, 587.33, 3158}, {6, 698.46, 4109}};
    // Alphorn: nichts gemessen — die Naturtoene 2, 4, 6, 8, 12, 16 ohne Ziel
    const std::vector<MeasuredPoint> alphornTone = {{2, 92.50, 0}, {4, 185.0, 0}, {6, 277.5, 0}, {8, 370.0, 0}, {12, 555.0, 0}, {16, 740.0, 0}};
    const char* extraText = std::getenv("LUMIVIZ_34M10G2B_ZUSATZ");
    const double extraTrombone = extraText && *extraText ? std::atof(extraText) : 0.036;
    std::map<std::string, BrassPerformance> play;
    std::map<std::string, lumi::measure::AdmittanceGrid> grid;
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        BrassPerformance s = templateValue(name).performance;
        if (name == "trumpet") s.bore = trumpetSmithWatkins(0.021);
        s.airC = 26.85;
        prepare(s);
        const double z = name == "trombone" ? extraTrombone : 0.0;
        grid[name] = lumi::measure::gridFrom([&](double f) { return impedanceInCore(s, z, f); }, 15.0, 1100.0, 0.05, impedanceInCore(s, z, 0.0).real());
        play[name] = s;
    }
    std::ifstream in(file);
    REQUIRE(in.good());
    std::ofstream md(target);
    REQUIRE(md.good());
    md << "# 34m-10g-2b Messfall: Lippensaetze an der Schwelle der Analyse (LUMIVIZ_34M10G2B_SAETZE)\n\n"
       << "Bohrung nach LF1 a / LF2 a (26,85 °C; Trompete Stimmzug 21 mm; Posaune erste Lage mit Zusatz " << extraTrombone
       << " m). Je Naturton: Lippenfrequenz, bei der der Ton an der Schwelle auf dem gespielten Ton liegt; S dort; S zur Messung; "
          "Ruhespalt; Ton zur naechsten Resonanz; Bereich des Tons mit Schwelle ≤ 2,06 · S (Cent zum Ton).\n";
    std::string row;
    while (std::getline(in, row))
    {
        if (row.empty() || row[0] == '#') continue;
        std::istringstream z(row);
        std::string preparedSet, name;
        double mu = 0, muExp = 0, q = 0, a2 = 0, a2Exp = 0, r = 0, q2 = 0, h = 0, hAt = 0, hExp = 0, b = 0;
        z >> preparedSet >> name >> mu >> muExp >> q >> a2 >> a2Exp >> r >> q2 >> h >> hAt >> hExp >> b;
        if (!z || play.find(name) == play.end()) continue;
        const lumi::measure::AdmittanceGrid& ra = grid[name];
        const std::vector<lumi::measure::ImpedancePeak> peaks = lumi::measure::peaksFrom(ra);
        const auto lipAt = [&](double fl) {
            lumi::measure::LipLinear l;
            l.massPerArea = mu * std::pow(fl / hAt, muExp);
            l.qFactor = q;
            l.widthM = b;
            l.gapM = h * std::pow(fl / hAt, hExp);
            l.gapTimesHz = 0.0;
            l.transverseStrength = a2 * std::pow(fl / hAt, a2Exp);
            l.transverseRatio = r;
            l.transverseQFactor = q2 * q;
            l.air = play[name].air();
            return l;
        };
        md << "\n## " << preparedSet << " — " << name << "\n\nµ " << mu << " · (f/" << hAt << ")^" << muExp << " kg/m², Q " << q << ", a2 " << a2 << " · (f/" << hAt
           << ")^" << a2Exp << ", f2/f1 " << r << ", Q2 " << q2 * q << ", H " << h * 1e3 << " mm · (f/" << hAt << ")^" << hExp << ", b " << b * 1e3
           << " mm\n\n| Naturton | Ton Hz | f_L Hz | f_L / Ton | µ | a2 | H mm | S Pa | Messung Pa | S / Messung | Ton zur Resonanz Cent | Tal Pa (Cent) | Bereich ≤ 2,06·S Cent |\n"
              "|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        const std::vector<MeasuredPoint>& points = name == "trombone" ? trombone : (name == "trumpet" ? trumpet : alphornTone);
        double logSum = 0.0, logSquare = 0.0;
        int counted = 0;
        for (const MeasuredPoint& m : points)
        {
            // das Kennfeld der Lippenfrequenz um den Ton
            struct P
            {
                double fl, pm, hz;
            };
            std::vector<P> field;
            for (double fl = 0.45 * m.hz; fl < 1.15 * m.hz; fl *= 1.001)
            {
                const lumi::measure::Threshold w = lumi::measure::thresholdAt(ra, lipAt(fl), fl);
                field.push_back({fl, w.pressurePa, w.hz});
            }
            // der Ort mit der kleinsten Schwelle, an dem der Ton auf dem gespielten Ton liegt
            std::ptrdiff_t place = -1;
            double sBest = 0.0, flBest = 0.0;
            for (std::size_t i = 0; i + 1 < field.size(); ++i)
            {
                const P &u = field[i], &v = field[i + 1];
                if (u.pm <= 0.0 || v.pm <= 0.0 || std::abs(cent(v.hz, u.hz)) > 8.0 || (u.hz - m.hz) * (v.hz - m.hz) > 0.0) continue;
                const double t = (m.hz - u.hz) / (v.hz - u.hz);
                const double pm = u.pm + t * (v.pm - u.pm);
                if (place < 0 || pm < sBest)
                {
                    place = static_cast<std::ptrdiff_t>(i);
                    sBest = pm;
                    flBest = u.fl + t * (v.fl - u.fl);
                }
            }
            double peak = 0.0;
            for (const lumi::measure::ImpedancePeak& sp : peaks)
                if (peak == 0.0 || std::abs(cent(sp.hz, m.hz)) < std::abs(cent(peak, m.hz))) peak = sp.hz;
            char t[400];
            if (place < 0)
            {
                std::snprintf(t, sizeof t, "| %d | %.1f | – | – | – | – | – | kein Ort | %.0f | – | Resonanz %+.0f | – | – |\n", m.naturalTone, m.hz, m.pa,
                              peak > 0.0 ? cent(peak, m.hz) : 0.0);
                md << t;
                continue;
            }
            // stetig vom Ort aus: das Tal und der Bereich mit Schwelle ≤ 2,06 · S
            double lo = 0.0, hi = 0.0, valleyPm = sBest, valleyCent = 0.0;
            for (const int step : {-1, 1})
            {
                double last = m.hz;
                bool inRange = true;
                for (std::ptrdiff_t i = place + (step > 0 ? 1 : 0); i >= 0 && i < static_cast<std::ptrdiff_t>(field.size()); i += step)
                {
                    const P& p = field[static_cast<std::size_t>(i)];
                    if (p.pm <= 0.0 || std::abs(cent(p.hz, last)) > 8.0) break;
                    last = p.hz;
                    if (p.pm < valleyPm) valleyPm = p.pm, valleyCent = cent(p.hz, m.hz);
                    if (p.pm > 2.06 * sBest) inRange = false;
                    if (inRange) (step < 0 ? lo : hi) = cent(p.hz, m.hz);
                }
            }
            if (lo > hi) std::swap(lo, hi);
            const lumi::measure::LipLinear l = lipAt(flBest);
            if (m.pa > 0.0)
            {
                const double x = std::log(sBest / m.pa);
                logSum += x;
                logSquare += x * x;
                ++counted;
            }
            char measuredText[40], ratio[40];
            if (m.pa > 0.0)
                std::snprintf(measuredText, sizeof measuredText, "%.0f", m.pa), std::snprintf(ratio, sizeof ratio, "%.2f", sBest / m.pa);
            else
                std::snprintf(measuredText, sizeof measuredText, "–"), std::snprintf(ratio, sizeof ratio, "–");
            std::snprintf(t, sizeof t, "| %d | %.1f | %.1f | %.3f | %.1f | %.2f | %.3f | %.0f | %s | %s | %+.0f | %.0f (%+.0f) | %+.0f … %+.0f |\n", m.naturalTone, m.hz,
                          flBest, flBest / m.hz, l.massPerArea, l.transverseStrength, l.gapM * 1e3, sBest, measuredText, ratio, cent(m.hz, peak), valleyPm, valleyCent, lo, hi);
            md << t;
        }
        if (counted > 0)
        {
            char t[200];
            const double mean = logSum / counted;
            std::snprintf(t, sizeof t, "\nS / Messung: geometrisches Mittel %.2f, Streuung Faktor %.2f ueber %d Naturtoene\n", std::exp(mean),
                          std::exp(std::sqrt(std::max(0.0, logSquare / counted - mean * mean))), counted);
            md << t;
            MESSAGE(preparedSet << " " << name << ":" << t);
        }
        md.flush();
    }
    MESSAGE("written: " << std::string(target));
}

// --- 34m-10g-2c (S290): Blasdruck fuer pp und ff mit der Lippe mit zwei Schwingungen (LR14 a an LW1 a) -------------------

TEST_CASE("InstrumentModels 34m-10g-2c measurement case: blowing pressure pp and ff at the lip after LW1 a — characteristic curve; dynamics; loudness over the key range "
          "(LUMIVIZ_34M10G2C_MESSUNG=<datei.md>)")
{
    const char* target = std::getenv("LUMIVIZ_34M10G2C_MESSUNG");
    if (!target || !*target)
    {
        MESSAGE("LUMIVIZ_34M10G2C_MESSUNG=<datei.md> not set — nothing measured (LUMIVIZ_34M10G2C_NUR=trombone,trumpet,alphorn; "
                "…_FAKTOREN=<pp>,<ff>; …_LIPPE=<µ>,<Q>,<at Hz>,<exponent>; …_SPALT=<H m>,<at Hz>,<exponent>; …_DECKEL=<Pa>; …_QUER=<a2>; "
                "…_BREITE=<m>; …_VERH=<f2/f1>; …_GUETE2=<Q2/Q1>; …_QUERGESETZ=<at Hz>,<exponent>,<at most>; …_TASTEN=46,58,…)");
        return;
    }
    const auto list = [](const char* text) {
        std::vector<double> r;
        if (!text) return r;
        std::istringstream z(text);
        std::string t;
        while (std::getline(z, t, ',')) r.push_back(std::atof(t.c_str()));
        return r;
    };
    const char* textOnly = std::getenv("LUMIVIZ_34M10G2C_NUR");
    const std::string only = textOnly ? textOnly : "";
    std::vector<int> keys;
    for (const double x : list(std::getenv("LUMIVIZ_34M10G2C_TASTEN"))) keys.push_back(static_cast<int>(x));
    std::vector<double> factors = list(std::getenv("LUMIVIZ_34M10G2C_FAKTOREN"));
    if (factors.size() != 2) factors = {1.25, 3.4};  // LR14 a
    std::vector<double> lip = list(std::getenv("LUMIVIZ_34M10G2C_LIPPE"));
    if (lip.size() != 4) lip = {16.7, 9.5, 210.0, -0.6};  // LW1 a
    std::vector<double> gap = list(std::getenv("LUMIVIZ_34M10G2C_SPALT"));
    if (gap.size() != 3) gap = {0.49e-3, 210.0, -0.6};  // LW1 a
    const std::vector<double> capList = list(std::getenv("LUMIVIZ_34M10G2C_DECKEL"));
    const double cap = capList.size() == 1 ? capList[0] : 25000.0;  // LW2 a: hoechster gemessener Blasdruck
    // Proben: die Staerke der zweiten Schwingung (0 = eine Schwingung) und die Breite der Lippe
    const std::vector<double> transverseList = list(std::getenv("LUMIVIZ_34M10G2C_QUER"));
    const double transverse = transverseList.size() == 1 ? transverseList[0] : 1.1;
    const std::vector<double> widthList = list(std::getenv("LUMIVIZ_34M10G2C_BREITE"));
    const double width = widthList.size() == 1 ? widthList[0] : 0.012;
    // 34m-10g-2e (S291): f2/f1, Q2/Q1, a2 als Gesetz ueber der Lippenfrequenz (LQ1 a)
    const auto single = [&](const char* name, double defaultValue) {
        const std::vector<double> l = list(std::getenv(name));
        return l.size() == 1 ? l[0] : defaultValue;
    };
    const double ratio = single("LUMIVIZ_34M10G2C_VERH", 1.18);
    const double qFactor2 = single("LUMIVIZ_34M10G2C_GUETE2", 1.2);
    const std::vector<double> transverseLaw = list(std::getenv("LUMIVIZ_34M10G2C_QUERGESETZ"));  // <bei Hz>,<Exponent>,<hoechstens>
    constexpr double kMaxPa = 40000.0;                                      // darueber kein Punkt der Kennlinie
    // die Kennlinie in Vielfachen der Schwelle S der Taste (unter 1: haelt der Ton unter der Schwelle, wenn die Lippe offen beginnt?)
    const std::vector<double> times = {0.6, 0.7, 0.8, 0.9, 0.96, 1.02, 1.05, 1.1, 1.15, 1.25, 1.5, 2.06, 2.75, 3.4, 4.5, 6.0, 8.0};
    std::ofstream md(target);
    REQUIRE(md.good());
    md << "# 34m-10g-2c Messfall: Blasdruck pp und ff mit zwei Schwingungen (LUMIVIZ_34M10G2C_MESSUNG)\n\n"
       << "Lippe nach LW1 a: µ " << lip[0] << " kg/m² bei " << lip[2] << " Hz, Exponent " << lip[3] << ", Q " << lip[1]
       << ", Ruhespalt " << gap[0] * 1e3 << " mm bei " << gap[1] << " Hz, Exponent " << gap[2]
       << ", Breite " << width * 1e3 << " mm, a2 " << transverse << ", f2/f1 " << ratio << ", Q2 = " << qFactor2 << " · Q"
       << (transverseLaw.size() == 3 ? ", a2 ∝ (f_L / " + std::to_string(transverseLaw[0]) + ")^" + std::to_string(transverseLaw[1]) + " bis " + std::to_string(transverseLaw[2]) : std::string())
       << "; Luft 26.85 °C (LF1 a), Trompete Stimmzug 21 mm (LF2 a). Blasdruck pp " << factors[0]
       << " · S, ff " << factors[1] << " · S (LR14 a: 1.25 / 3.4), mf geometrisch dazwischen. Deckel fuer die Auswertung " << cap
       << " Pa.\n\nGestimmt mit `blechStimmung`. Je Taste: der Stimmer (Druck, Cent, dB(A) am gestimmten Ton), der Dauerton K-bewertet "
          "(`dauertonPegel`, BD2 a) bei Expression 0 / 0,5 / 1, die Lautheit eines Einzeltons bei Stufe −3 dB wie im Waechter LP3 a "
          "(Momentary-Maximum, 0,5 s und 2 s gehalten; ohne Bezug, nur die Spanne zaehlt), und die Kennlinie ueber dem Blasdruck "
          "(Lippe und Oeffnung wie im Ton zwischen den gestimmten Staerken, ausserhalb die naechste; `messeLauf`).\n";
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        if (!only.empty() && only.find(name) == std::string::npos) continue;
        BrassPerformance s = templateValue(name).performance;
        s.lipTransverseStrength = transverse;
        s.lipTransverseRatio = ratio;
        s.lipMassPerArea = lip[0];
        s.lipQFactor = lip[1];
        s.lipMassAtHz = lip[2];
        s.lipMassExponent = lip[3];
        s.lipTransverseQFactor = qFactor2 * s.lipQFactor;
        s.lipWidthM = width;
        if (transverseLaw.size() == 3)
        {
            s.lipTransverseAtHz = transverseLaw[0];
            s.lipTransverseExponent = transverseLaw[1];
            s.lipTransverseMax = transverseLaw[2];
        }
        if (const std::string probe = tuningProbe(s); !probe.empty()) md << "\nStimmer 34m-10g-2d (" << name << ")" << probe << "\n";
        s.lipGapM = gap[0];
        s.lipGapAtHz = gap[1];
        s.lipGapExponent = gap[2];
        s.ppFactor = factors[0];
        s.ffFactor = factors[1];
        if (name == "trumpet") s.bore.cylinderLengthM += 0.021 - kTrumpetTuningSlideM;
        {
            const double previous = s.air().speedOfSound;
            s.airC = 26.85;
            for (double& v : s.valveM) v *= s.air().speedOfSound / previous;
        }
        prepare(s);
        const bool modal = s.resonator == Resonator::Modal;
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<lumi::measure::BrassKeyReport> report;
        const lumi::measure::BrassTuning g = lumi::measure::brassTuning(s, keys, &report);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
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
        const std::size_t n = report.size();
        const auto durationOf = [&](double hz) { return modal ? 12.0 : (hz < 300.0 ? 6.0 : 4.0); };
        // --- 1. der Dauerton K-bewertet bei Expression 0 / 0,5 / 1 (BD2 a)
        std::vector<std::array<double, 3>> lk(n, {-200.0, -200.0, -200.0});
        parallelJe(n * 3, [&](std::size_t k) {
            const std::size_t i = k / 3, j = k % 3;
            if (report[i].thresholdPa > 0.0) lk[i][j] = lumi::measure::sustainedToneLevel(s, report[i].note, 0.5 * static_cast<double>(j));
        });
        // --- 2. die Lautheit des Einzeltons bei Stufe −3 dB (Kette des Waechters LP3 a am Kern), 0,5 s und 2 s gehalten
        std::vector<std::array<double, 2>> lufs(n, {-200.0, -200.0});
        parallelJe(n * 2, [&](std::size_t k) {
            const std::size_t i = k / 2, j = k % 2;
            if (report[i].thresholdPa <= 0.0) return;
            const int note = report[i].note;
            const lumi::core_models::dynamics::AtLevel an = levelAt(s, note, -3.0);
            const double hold = j == 0 ? 0.5 : 2.0;
            BrassStroke a;
            a.chain = {{0.0, note, targetToneHz(s, note)}};
            a.expression = an.strength;
            a.level = an.level;
            a.holdS = hold;
            a.rate = kRate;
            std::vector<float> t;
            computeBrassTone(s, a, t, static_cast<std::int64_t>((hold + 1.0) * kRate));
            std::vector<float> stereo(2 * t.size());
            for (std::size_t x = 0; x < t.size(); ++x) stereo[2 * x] = stereo[2 * x + 1] = t[x];
            lufs[i][j] = lumi::audio::measureLoudness(stereo, kRate).momentaryMaxLufs;
        });
        // --- 3. die Kennlinie: je Taste ueber dem Blasdruck, dazu ein Punkt am Deckel, wo ff darueber laege
        struct Point
        {
            double pressurePa = 0.0;
            bool computed = false, isSteady = false;
            double cent = 0.0, la = -200.0, lk = -200.0, attackTransientS = -1.0, strokeRel = 0.0, cupMin = 0.0, flowLs = 0.0, centroidHz = 0.0;
            double open = 0.0, gapMaxMm = 0.0, gapMeanMm = 0.0, cupMaxRel = 0.0, phaseDegrees = 0.0, zMOhm = 0.0, flowPeakLs = 0.0;
        };
        const std::size_t columns = times.size() + 1;  // die letzte: der Deckel
        std::vector<std::vector<Point>> kenn(n, std::vector<Point>(columns));
        parallelJe(n * columns, [&](std::size_t k) {
            const std::size_t i = k / columns, j = k % columns;
            const lumi::measure::BrassKeyReport& r = report[i];
            if (r.thresholdPa <= 0.0 || !r.strength[1].isSteady) return;
            const double pressure = j < times.size() ? times[j] * r.thresholdPa : cap;
            if (pressure > kMaxPa) return;
            if (j == times.size() && (cap <= 0.6 * r.thresholdPa || cap >= factors[1] * r.thresholdPa)) return;
            const double m = pressure / r.thresholdPa;
            const double e = std::clamp(std::log(m / factors[0]) / std::log(factors[1] / factors[0]), 0.0, 1.0);
            const auto interpolated = [&](auto value) {
                const auto x = [&](std::size_t q) { return r.strength[q].isSteady ? value(r.strength[q]) : value(r.strength[1]); };
                return e < 0.5 ? x(0) + (x(1) - x(0)) * e / 0.5 : x(1) + (x(2) - x(1)) * (e - 0.5) / 0.5;
            };
            const double hz = r.targetHz;
            const double duration = durationOf(hz);
            BrassStroke a;
            a.chain = {{0.0, r.note, hz}};
            a.expression = e;
            a.holdS = duration + 1.0;
            a.rate = kRate;
            const BrassController st{{interpolated([](const lumi::measure::BrassStrengthReport& b) { return b.lip; })},
                                    {r.extraM},
                                    pressure,
                                    std::max(0.0, interpolated([](const lumi::measure::BrassStrengthReport& b) { return b.opening; }))};
            BrassInner inner;
            inner.rememberCup = true;
            std::vector<float> t;
            computeBrassToneControlled(s, a, st, t, static_cast<std::int64_t>(duration * kRate), &inner);
            const lumi::measure::BrassRun l = lumi::measure::measureRun(inner, duration, pressure);
            Point& p = kenn[i][j];
            p.pressurePa = pressure;
            p.computed = true;
            p.isSteady = l.isFinite && l.hz > 0.0 && l.strokeRel > 0.3 && std::abs(cent(l.hz, hz)) < 60.0;
            p.cent = l.hz > 0.0 ? cent(l.hz, hz) : 0.0;
            p.la = l.sound.la;
            p.lk = l.sound.lk;
            p.attackTransientS = l.attackTransientS;
            p.strokeRel = l.strokeRel;
            p.cupMin = l.cupMinPa;
            p.centroidHz = l.sound.centroidHz;
            // der mittlere Fluss der Lippe in den letzten 0,6 s (gegen Fréour 2010 / 2013, Recherche S281 §1)
            const std::size_t to = std::min(inner.flow.size(), static_cast<std::size_t>(duration * kRate));
            const std::size_t from = to > static_cast<std::size_t>(0.6 * kRate) ? to - static_cast<std::size_t>(0.6 * kRate) : 0;
            double sum = 0.0;
            for (std::size_t x = from; x < to; ++x) sum += inner.flow[x];
            p.flowLs = to > from ? 1000.0 * sum / static_cast<double>(to - from) : 0.0;
            // 34m-10g-2e: Spalt, Anteil offen, Kessel gegen den Blasdruck, Phase und Betrag von p1 / u1 am Grundton
            if (to > from && l.hz > 0.0 && inner.gap.size() >= to)
            {
                double hMax = 0.0, hSum = 0.0, pMax = -1e300, uMax = 0.0, pc = 0.0, ps = 0.0, uc = 0.0, us = 0.0;
                std::size_t openCount = 0;
                const double periods = std::floor(static_cast<double>(to - from) / kRate * l.hz);
                const std::size_t end = std::min(to, from + static_cast<std::size_t>(periods / l.hz * kRate));
                for (std::size_t x = from; x < end; ++x)
                {
                    const double hh = inner.gap[x];
                    hMax = std::max(hMax, hh);
                    hSum += hh;
                    if (hh > 0.0) ++openCount;
                    pMax = std::max(pMax, inner.cup[x]);
                    uMax = std::max(uMax, inner.flow[x]);
                    const double w = 2.0 * 3.14159265358979323846 * l.hz * static_cast<double>(x) / kRate;
                    pc += inner.cup[x] * std::cos(w), ps += inner.cup[x] * std::sin(w);
                    uc += inner.flow[x] * std::cos(w), us += inner.flow[x] * std::sin(w);
                }
                const double number = static_cast<double>(std::max<std::size_t>(1, end - from));
                p.open = static_cast<double>(openCount) / number;
                p.gapMaxMm = 1000.0 * hMax;
                p.gapMeanMm = 1000.0 * hSum / number;
                p.cupMaxRel = pMax / pressure;
                p.flowPeakLs = 1000.0 * uMax;
                p.phaseDegrees = (std::atan2(ps, pc) - std::atan2(us, uc)) * 180.0 / 3.14159265358979323846;
                while (p.phaseDegrees > 180.0) p.phaseDegrees -= 360.0;
                while (p.phaseDegrees < -180.0) p.phaseDegrees += 360.0;
                p.zMOhm = std::hypot(pc, ps) / std::max(1e-30, std::hypot(uc, us)) / 1e6;
            }
        });
        const double secondsTotal = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        // --- der Bericht
        char z[600];
        md << "\n## " << name << "\n\nGestimmt in " << seconds << " s, alles in " << secondsTotal << " s auf " << kPoolMax << " Threads.\n\n"
           << "| Taste | Hz | Reg. | S Pa | Ende Pa | Ende · S | Grund | Druck pp / mf / ff kPa | Cent pp / mf / ff | dB(A) pp / mf / ff | "
              "dB(K) e 0 / 0,5 / 1 | Dynamik dB(K) | dynamicRange dB | LUFS −3 dB 0,5 s | 2 s |\n|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        for (std::size_t i = 0; i < n; ++i)
        {
            const lumi::measure::BrassKeyReport& r = report[i];
            const auto c3 = [&](const char* format, auto value) {
                std::string t;
                for (std::size_t k = 0; k < 3; ++k)
                {
                    char w[32];
                    if (r.strength[k].isSteady)
                        std::snprintf(w, sizeof w, format, value(r.strength[k]));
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
            double dynamicsCurve = 0.0;
            for (const auto& p : g.dynamics.points)
                if (static_cast<int>(std::lround(p.note)) == r.note) dynamicsCurve = p.value;
            std::snprintf(z, sizeof z, "%.1f / %.1f / %.1f | %.1f | %.1f | %.1f | %.1f |\n", lk[i][0], lk[i][1], lk[i][2], lk[i][2] - lk[i][0], dynamicsCurve,
                          lufs[i][0], lufs[i][1]);
            md << z;
        }
        const auto table = [&](const char* title, auto cell) {
            md << "\n" << title << "\n\n| Taste | S Pa |";
            for (const double m : times) md << " " << m << " |";
            md << " Deckel |\n|---|---|";
            for (std::size_t j = 0; j < columns; ++j) md << "---|";
            md << "\n";
            for (std::size_t i = 0; i < n; ++i)
            {
                md << "| " << report[i].note << " | " << static_cast<long long>(std::llround(report[i].thresholdPa)) << " |";
                for (std::size_t j = 0; j < columns; ++j) md << " " << (kenn[i][j].computed ? cell(kenn[i][j]) : std::string("·")) << " |";
                md << "\n";
            }
        };
        const auto number = [](const char* format, double x) {
            char w[32];
            std::snprintf(w, sizeof w, format, x);
            return std::string(w);
        };
        table("Kennlinie dB(A) in 1 m je Blasdruck in Vielfachen von S (– = kein stehender Ton des Registers, · = nicht gerechnet):",
                [&](const Point& p) { return p.isSteady ? number("%.1f", p.la) : std::string("–"); });
        table("Kennlinie dB(K):", [&](const Point& p) { return p.isSteady ? number("%.1f", p.lk) : std::string("–"); });
        table("Kennlinie Cent zum Ziel (Lippe zwischen den gestimmten Staerken, unter pp und ueber ff die naechste):",
                [&](const Point& p) { return p.isSteady ? number("%+.0f", p.cent) : std::string("–"); });
        table("Kennlinie Einschwingen s (Hub dauerhaft ueber dem halben Endwert; die Lippe beginnt auf ihrer Oeffnung):",
                [&](const Point& p) { return p.isSteady ? number("%.2f", p.attackTransientS) : std::string("–"); });
        table("Kennlinie kleinster Kesseldruck kPa:", [&](const Point& p) { return p.isSteady ? number("%.1f", p.cupMin / 1000.0) : std::string("–"); });
        table("Kennlinie Fluss l/s (Mittel der letzten 0,6 s):", [&](const Point& p) { return p.isSteady ? number("%.3f", p.flowLs) : std::string("–"); });
        table("Kennlinie Schwerpunkt Hz (des abgestrahlten Schalls):", [&](const Point& p) { return p.isSteady ? number("%.0f", p.centroidHz) : std::string("–"); });
        table("Kennlinie Anteil der Periode mit offenem Spalt:", [&](const Point& p) { return p.isSteady ? number("%.2f", p.open) : std::string("–"); });
        table("Kennlinie groesster Spalt mm:", [&](const Point& p) { return p.isSteady ? number("%.2f", p.gapMaxMm) : std::string("–"); });
        table("Kennlinie mittlerer Spalt mm:", [&](const Point& p) { return p.isSteady ? number("%.2f", p.gapMeanMm) : std::string("–"); });
        table("Kennlinie groesster Kesseldruck durch Blasdruck:", [&](const Point& p) { return p.isSteady ? number("%.2f", p.cupMaxRel) : std::string("–"); });
        table("Kennlinie Spitze des Flusses l/s:", [&](const Point& p) { return p.isSteady ? number("%.2f", p.flowPeakLs) : std::string("–"); });
        table("Kennlinie Phase p1 gegen u1 am Grundton Grad (positiv: der Druck eilt vor):", [&](const Point& p) { return p.isSteady ? number("%+.0f", p.phaseDegrees) : std::string("–"); });
        table("Kennlinie Betrag p1 durch u1 am Grundton MOhm:", [&](const Point& p) { return p.isSteady ? number("%.1f", p.zMOhm) : std::string("–"); });
        // die Summen
        std::vector<double> dyn, dynA;
        std::array<double, 2> lo = {1e9, 1e9}, hi = {-1e9, -1e9}, lo3 = {1e9, 1e9}, hi3 = {-1e9, -1e9};
        int aboveCapPp = 0, aboveCapFf = 0;
        for (std::size_t i = 0; i < n; ++i)
        {
            const lumi::measure::BrassKeyReport& r = report[i];
            if (r.thresholdPa <= 0.0) continue;
            if (lk[i][0] > -199.0 && lk[i][2] > -199.0) dyn.push_back(lk[i][2] - lk[i][0]);
            if (r.strength[0].isSteady && r.strength[2].isSteady) dynA.push_back(r.strength[2].levelDbA - r.strength[0].levelDbA);
            if (factors[0] * r.thresholdPa > cap) ++aboveCapPp;
            if (r.strength[2].isSteady && r.strength[2].pressurePa > cap) ++aboveCapFf;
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
                          hi3[0] - lo3[0], hi[1] - lo[1], hi3[1] - lo3[1], aboveCapPp, aboveCapFf);
            md << z;
            MESSAGE(name << ":" << z);
        }
        md.flush();
    }
    MESSAGE("written: " << std::string(target));
}

// --- 34m-10g-2d (S292): das gerundete Gesetz, die Zugregel und der Deckel im Stimmer --------------------------------------

TEST_CASE("InstrumentModels 34m-10g-2d tuner: a2 runs smoothly into the maximum; the slide follows the rule; the blowing pressure ends at the cap (BF2 a)")
{
    // das Gesetz: ohne Rundung der harte Knick, mit ihr darunter und stetig; weit weg vom Knick wie das harte
    CHECK(transverseLaw(1.1, 155.0, 2.0, 1.1, 0.0, 200.0) == 1.1);
    CHECK(transverseLaw(1.1, 155.0, 2.0, 1.1, 0.0, 77.5) == doctest::Approx(0.275));
    CHECK(transverseLaw(1.1, 155.0, 2.0, 1.1, 3.0, 155.0) == doctest::Approx(1.1 * std::pow(2.0, -1.0 / 3.0)));
    CHECK(transverseLaw(1.1, 155.0, 2.0, 1.1, 3.0, 60.0) == doctest::Approx(transverseLaw(1.1, 155.0, 2.0, 1.1, 0.0, 60.0)).epsilon(0.01));
    CHECK(transverseLaw(1.1, 155.0, 2.0, 1.1, 3.0, 400.0) == doctest::Approx(1.1).epsilon(0.01));
    // ohne Bezugsfrequenz ist die Staerke fest
    BrassPerformance s = templateValue("trombone").performance;
    s.lipTransverseAtHz = 0.0;
    CHECK(transverseStrength(s, 100.0) == s.lipTransverseStrength);
    s = templateValue("trombone").performance;  // seit Rechenfassung 4 mit allen Werten; hier zuerst ohne die Zugregel
    s.slideExtra = 0.0;
    std::vector<lumi::measure::BrassKeyReport> without, with;
    const std::vector<int> keys = {55, 74};
    (void)lumi::measure::brassTuning(s, keys, &without);
    s.slideExtra = 0.02;
    s.slidePositionCent = 30.0;
    (void)lumi::measure::brassTuning(s, keys, &with);
    REQUIRE(without.size() == 2);
    REQUIRE(with.size() == 2);
    for (std::size_t i = 0; i < 2; ++i)
    {
        CAPTURE(with[i].note);
        CHECK(with[i].extraM > without[i].extraM);  // laenger, im selben Register
        CHECK(with[i].peak == without[i].peak);
        for (const auto& k : with[i].strength)
        {
            CHECK(k.isSteady);
            CHECK(std::abs(k.cent) <= 10.0);
            CHECK(k.pressurePa <= 25000.0);
        }
    }
    // Taste 55 liegt nicht mehr im Knick: ihr Ton spricht im vierten Register an (mit dem harten Gesetz bei 185 Hz im dritten)
    CHECK(with[0].peak == 4);
    // an Taste 74 laege ff ueber dem Deckel: dort gestimmt, das Ende der Kennlinie ebenso
    CHECK(3.4 * with[1].thresholdPa > 25000.0);
    CHECK(with[1].strength[2].pressurePa == 25000.0);
    CHECK(with[1].endPa == doctest::Approx(25000.0));
}

// --- 34m-10g-2d (S292): Landkarte Staerke der zweiten Schwingung × Zuglage (LQ1 a nachstellen) ------------------------------

TEST_CASE("InstrumentModels 34m-10g-2d measurement case: map a2 × slide position on the trombone — threshold and ff (LUMIVIZ_34M10G2D_KARTE=<datei.md>)")
{
    // Je Taste und fester Staerke a2 der Zug so, dass die Spitze des Registers d Cent neben der Taste liegt (d < 0: der Ton
    // ueber der Spitze); dort die Lippe mit der kleinsten Schwelle S, deren Ton auf der Taste liegt (Analyse), dann der Kern
    // bei 3,4 · S mit der Lippe auf ±2 Cent nachgestellt: S und der Pegel dB(K) in 1 m. Zeigt, ob eine Schwelle und eine
    // Lautheit zusammen erreichbar sind, gleich welche Zuglage der Stimmer waehlt.
    const char* target = std::getenv("LUMIVIZ_34M10G2D_KARTE");
    if (!target || !*target)
    {
        MESSAGE("LUMIVIZ_34M10G2D_KARTE=<datei.md> not set — nothing measured (LUMIVIZ_34M10G2D_TASTEN=46,55,… with register "
                "<key>:<register>; LUMIVIZ_34M10G2D_A2=<list>; LUMIVIZ_34M10G2D_MAL=<multiple of S>)");
        return;
    }
    const auto parts = [](const char* text, const char* defaultValue) {
        std::vector<std::string> r;
        std::istringstream z(text && *text ? text : defaultValue);
        std::string t;
        while (std::getline(z, t, ',')) r.push_back(t);
        return r;
    };
    struct Place
    {
        int note = 0, register1 = 0;
    };
    std::vector<Place> places;
    for (const std::string& t : parts(std::getenv("LUMIVIZ_34M10G2D_TASTEN"), "34:1,41:2,46:2,50:3,53:3,54:3,55:3,56:3,56:4,58:4"))
        places.push_back({std::atoi(t.c_str()), std::atoi(t.substr(t.find(':') + 1).c_str())});
    std::vector<double> a2;
    for (const std::string& t : parts(std::getenv("LUMIVIZ_34M10G2D_A2"), "0.2,0.25,0.3,0.35,0.4,0.45,0.5,0.6,0.7,0.85,1.1")) a2.push_back(std::atof(t.c_str()));
    const std::vector<double> distance = {-250, -200, -160, -130, -100, -75, -50, -30, -15, 0, 20, 45, 80};
    const double times = std::atof(parts(std::getenv("LUMIVIZ_34M10G2D_MAL"), "3.4").front().c_str());
    BrassPerformance basis = templateValue("trombone").performance;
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
    const std::size_t nd = distance.size(), na = a2.size();
    // der Zug je Taste und Abstand, und das Raster der Admittanz dort
    std::vector<double> tension(places.size() * nd, -1.0);
    std::vector<lumi::measure::AdmittanceGrid> grid(places.size() * nd);
    parallelJe(places.size() * nd, [&](std::size_t k) {
        const Place& o = places[k / nd];
        const double hz = targetToneHz(basis, o.note), expected = hz * std::exp2(distance[k % nd] / 1200.0);
        const auto gridAt = [&](double z, double from, double to, double step) {
            return lumi::measure::gridFrom([&](double f) { return impedanceInCore(basis, z, f); }, from, to, step, impedanceInCore(basis, z, 0.0).real());
        };
        const auto peak = [&](double z) {
            const std::vector<lumi::measure::ImpedancePeak> sp = lumi::measure::peaksFrom(gridAt(z, 15.0, 1.3 * hz + 60.0, 0.25));
            return sp.size() >= static_cast<std::size_t>(o.register1) ? sp[static_cast<std::size_t>(o.register1 - 1)].hz : 0.0;
        };
        double lo = 0.0, hi = basis.slideMaxM;
        if (peak(lo) < expected || peak(hi) > expected) return;
        for (int i = 0; i < 18; ++i)
        {
            const double m = 0.5 * (lo + hi);
            (peak(m) > expected ? lo : hi) = m;
        }
        tension[k] = 0.5 * (lo + hi);
        grid[k] = gridAt(tension[k], 15.0, 1.5 * hz + 60.0, 0.1);
    });
    struct Point
    {
        double s = 0.0, fl = 0.0, lk = -200.0, cent = 0.0, flow = 0.0;
        bool isSteady = false;
    };
    std::vector<Point> map(places.size() * na * nd);
    parallelJe(map.size(), [&](std::size_t k) {
        const std::size_t io = k / (na * nd), ia = (k / nd) % na, id = k % nd;
        const double z = tension[io * nd + id];
        if (z < 0.0) return;
        const double hz = targetToneHz(basis, places[io].note);
        BrassPerformance s = basis;
        s.lipTransverseStrength = a2[ia];
        const lumi::measure::LipLinear l = lumi::measure::lipFrom(s);
        Point& p = map[k];
        double flBefore = 0.0, pmPrevious = 0.0, hzPrevious = 0.0;
        for (double fl = 0.45 * hz; fl < 1.2 * hz; fl *= 1.001)
        {
            const lumi::measure::Threshold w = lumi::measure::thresholdAt(grid[io * nd + id], l, fl);
            if (w.pressurePa > 0.0 && pmPrevious > 0.0 && std::abs(cent(w.hz, hzPrevious)) < 8.0 && (w.hz - hz) * (hzPrevious - hz) <= 0.0 && w.hz != hzPrevious)
            {
                const double t = (hz - hzPrevious) / (w.hz - hzPrevious), pm = pmPrevious + t * (w.pressurePa - pmPrevious);
                if (p.s == 0.0 || pm < p.s) p.s = pm, p.fl = flBefore + t * (fl - flBefore);
            }
            flBefore = fl, pmPrevious = w.pressurePa, hzPrevious = w.hz;
        }
        if (p.s <= 0.0) return;
        const double duration = hz < 300.0 ? 6.0 : 4.0, pressure = times * p.s;
        const auto run = [&](double fl, Point& out) {
            BrassStroke a;
            a.chain = {{0.0, places[io].note, hz}};
            a.expression = 1.0;
            a.holdS = duration + 1.0;
            a.rate = kRate;
            const BrassController st{{fl / hz}, {z}, pressure, 3.0};
            BrassInner inner;
            inner.rememberCup = true;
            std::vector<float> t;
            computeBrassToneControlled(s, a, st, t, static_cast<std::int64_t>(duration * kRate), &inner);
            const lumi::measure::BrassRun m = lumi::measure::measureRun(inner, duration, pressure);
            out.isSteady = m.isFinite && m.isSteady && m.hz > 0.0 && std::abs(cent(m.hz, hz)) < 60.0;
            out.cent = m.hz > 0.0 ? cent(m.hz, hz) : 999.0;
            out.lk = m.sound.lk;
            out.fl = fl;
            const std::size_t to = std::min(inner.flow.size(), static_cast<std::size_t>(duration * kRate)), from = to - static_cast<std::size_t>(0.6 * kRate);
            double sum = 0.0;
            for (std::size_t x = from; x < to; ++x) sum += inner.flow[x];
            out.flow = 1000.0 * sum / static_cast<double>(to - from);
        };
        // die Lippe nachgestellt: Sekante in ln f_L, hoechstens acht Laeufe
        const double s0 = p.s;
        Point u, v;
        run(p.fl, u);
        double x0 = std::log(p.fl), x1 = x0 - std::clamp(u.cent, -60.0, 60.0) / 1200.0 * 1.5;
        Point best = u;
        for (int i = 0; i < 7 && !(best.isSteady && std::abs(best.cent) < 2.0); ++i)
        {
            run(std::exp(x1), v);
            if (v.isSteady && (!best.isSteady || std::abs(v.cent) < std::abs(best.cent))) best = v;
            const double slope = std::abs(x1 - x0) > 1e-9 ? (v.cent - u.cent) / (x1 - x0) : 0.0;
            const double step = slope > 50.0 ? -v.cent / slope : -v.cent / 1200.0 * 1.5;
            x0 = x1, u = v;
            x1 += std::clamp(step, -0.05, 0.05);
        }
        p = best;
        p.s = s0;
    });
    std::ofstream md(target);
    REQUIRE(md.good());
    md << "# 34m-10g-2d Messfall: Landkarte a2 × Zuglage, Posaune (LUMIVIZ_34M10G2D_KARTE)\n\nLippe nach LW1 a (µ, Ruhespalt ∝ f_L^−0,6, Q 9,5, f2/f1 "
          "1,18, Q2 = 1,2 · Q), a2 fest je Zeile; Luft 26,85 °C. Je Zelle: S Pa / dB(K) in 1 m bei "
       << times << " · S / f_L Hz / Fluss l/s (Cent, wenn ueber ±10; – = kein Ort oder kein stehender Ton). Spalten: die Spitze des Registers gegen die Taste in Cent.\n";
    for (std::size_t io = 0; io < places.size(); ++io)
    {
        md << "\n## Taste " << places[io].note << ", Register " << places[io].register1 << "\n\n| a2 |";
        for (const double d : distance) md << " " << d << " |";
        md << "\n|---|";
        for (std::size_t i = 0; i < nd; ++i) md << "---|";
        md << "\n";
        for (std::size_t ia = 0; ia < na; ++ia)
        {
            md << "| " << a2[ia] << " |";
            for (std::size_t id = 0; id < nd; ++id)
            {
                const Point& p = map[(io * na + ia) * nd + id];
                char t[120];
                if (p.s <= 0.0)
                    std::snprintf(t, sizeof t, " – |");
                else if (!p.isSteady)
                    std::snprintf(t, sizeof t, " %.0f / – |", p.s);
                else if (std::abs(p.cent) > 10.0)
                    std::snprintf(t, sizeof t, " %.0f / %.1f / %.0f / %.2f (%+.0f) |", p.s, p.lk, p.fl, p.flow, p.cent);
                else
                    std::snprintf(t, sizeof t, " %.0f / %.1f / %.0f / %.2f |", p.s, p.lk, p.fl, p.flow);
                md << t;
            }
            md << "\n";
        }
    }
    MESSAGE("written: " << std::string(target));
}

TEST_CASE("InstrumentModels 34m-10g-2d quick probe: laws for a2 on the trombone — slide choice of the analysis; ff at the core (LUMIVIZ_34M10G2D_GESETZE=<list>)")
{
    // Gesetze "<bei Hz>:<Exponent>:<Rundung>,…": a2 = 1,1 · (1 + (bei / f_L)^(n·p))^(−1/p) mit p = Rundung; p = 0 der harte Knick
    // min(1,1; 1,1 · (f_L / bei)^n). Je Taste Zug und Register wie `blechStimmung` (das Tal der Schwelle auf der Taste, der
    // kuerzeste Zug, einmal nachgestellt), die Lippe mit der kleinsten Schwelle S auf der Taste, dann der Kern bei 3,4 · S.
    const char* text = std::getenv("LUMIVIZ_34M10G2D_GESETZE");
    const char* target = std::getenv("LUMIVIZ_34M10G2D_AUS");
    if (!text || !*text || !target || !*target)
    {
        MESSAGE("LUMIVIZ_34M10G2D_GESETZE=<at>:<n>:<p>,… and LUMIVIZ_34M10G2D_AUS=<datei.md> not set — nothing measured "
                "(LUMIVIZ_34M10G2D_TASTEN=46,55,…)");
        return;
    }
    struct Law
    {
        double at = 0.0, n = 0.0, p = 0.0;
        double a2(double fl) const
        {
            if (at <= 0.0) return 1.1;
            return p > 0.0 ? 1.1 * std::pow(1.0 + std::pow(at / fl, n * p), -1.0 / p) : 1.1 * std::min(1.0, std::pow(fl / at, n));
        }
    };
    std::vector<Law> laws;
    {
        std::istringstream z(text);
        std::string t;
        while (std::getline(z, t, ','))
        {
            Law g;
            REQUIRE(std::sscanf(t.c_str(), "%lf:%lf:%lf", &g.at, &g.n, &g.p) == 3);
            laws.push_back(g);
        }
    }
    std::vector<int> keys;
    {
        const char* t = std::getenv("LUMIVIZ_34M10G2D_TASTEN");
        std::istringstream z(t && *t ? t : "41,43,45,46,47,48,50,52,53,54,55,56,57,58");
        std::string x;
        while (std::getline(z, x, ',')) keys.push_back(std::atoi(x.c_str()));
    }
    BrassPerformance basis = templateValue("trombone").performance;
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
    const char* placementText = std::getenv("LUMIVIZ_34M10G2D_LAGE");
    const double placement = placementText && *placementText ? std::atof(placementText) : 0.0;
    const char* surplusText = std::getenv("LUMIVIZ_34M10G2D_ZUGABE");
    const double surplus = surplusText && *surplusText ? std::atof(surplusText) : 0.0;
    constexpr std::size_t kGridSize = 22;
    const double toHz = 1.4 * targetToneHz(basis, keys.back()) + 60.0;
    const auto gridAt = [&](double z) {
        return lumi::measure::gridFrom([&](double f) { return impedanceInCore(basis, z, f); }, 15.0, toHz, 0.1, impedanceInCore(basis, z, 0.0).real());
    };
    std::vector<lumi::measure::AdmittanceGrid> gridValue(kGridSize);
    parallelJe(kGridSize, [&](std::size_t i) { gridValue[i] = gridAt(basis.slideMaxM * static_cast<double>(i) / (kGridSize - 1)); });
    struct Position
    {
        double fl = 0.0, pm = 0.0, hz = 0.0;
        std::size_t n = 0;
    };
    // die Schwelle ueber der Lippenfrequenz mit a2 nach dem Gesetz, je Stelle die Spitze darunter
    const auto places = [&](const lumi::measure::AdmittanceGrid& r, const std::vector<lumi::measure::ImpedancePeak>& sp, const Law& g, double from,
                          double to, double step) {
        std::vector<Position> out;
        lumi::measure::LipLinear l = lumi::measure::lipFrom(basis);
        for (double fl = from; fl < to; fl *= step)
        {
            l.transverseStrength = g.a2(fl);
            const lumi::measure::Threshold w = lumi::measure::thresholdAt(r, l, fl);
            if (w.pressurePa <= 0.0 || sp.empty()) continue;
            std::size_t n = 0;
            while (n + 1 < sp.size() && sp[n + 1].hz < w.hz) ++n;
            if (sp[n].hz <= w.hz) out.push_back({fl, w.pressurePa, w.hz, n});
        }
        return out;
    };
    const auto valleyOf = [](const std::vector<Position>& o, std::size_t n) {
        Position t;
        for (const Position& s : o)
            if (s.n == n && (t.pm == 0.0 || s.pm < t.pm)) t = s;
        return t;
    };
    const std::size_t ng = laws.size(), nt = keys.size();
    std::vector<std::vector<double>> valley(ng * kGridSize);
    parallelJe(ng * kGridSize, [&](std::size_t k) {
        const auto& r = gridValue[k % kGridSize];
        const auto sp = lumi::measure::peaksFrom(r);
        const auto o = places(r, sp, laws[k / kGridSize], 25.0, 1.2 * targetToneHz(basis, keys.back()), 1.002);
        for (std::size_t n = 0; n < sp.size(); ++n) valley[k].push_back(valleyOf(o, n).hz);
    });
    struct Point
    {
        double s = 0.0, fl = 0.0, peakCent = 0.0, lk = -200.0, cent = 999.0;
        int reg = 0;
        bool onTone = false, isSteady = false;
    };
    std::vector<Point> points(ng * nt);
    parallelJe(ng * nt, [&](std::size_t k) {
        const Law& g = laws[k / nt];
        const int note = keys[k % nt];
        const double hz = targetToneHz(basis, note);
        Point& p = points[k];
        const auto valleyHz = [&](std::size_t i) -> const std::vector<double>& { return valley[(k / nt) * kGridSize + i]; };
        double tension = 1e300;
        std::size_t peak = 0;
        for (std::size_t n = 0; n < valleyHz(0).size(); ++n)
            for (std::size_t i = 0; i + 1 < kGridSize; ++i)
            {
                if (n >= valleyHz(i).size() || n >= valleyHz(i + 1).size()) break;
                const double a = valleyHz(i)[n], b = valleyHz(i + 1)[n];
                if (a <= 0.0 || b <= 0.0 || (a - hz) * (b - hz) > 0.0) continue;
                const double z = basis.slideMaxM * (static_cast<double>(i) + std::log(a / hz) / std::log(a / b)) / (kGridSize - 1);
                if (z < tension) tension = z, peak = n;
                break;
            }
        const bool inValley = tension < 1e299;
        if (!inValley)
        {
            double nearest = 1e300;
            for (const std::size_t i : {std::size_t{0}, kGridSize - 1})
                for (std::size_t n = 0; n < valleyHz(i).size(); ++n)
                    if (const double a = valleyHz(i)[n]; a > 0.0 && std::abs(cent(a, hz)) < nearest)
                        nearest = std::abs(cent(a, hz)), peak = n, tension = i == 0 ? 0.0 : basis.slideMaxM;
        }
        std::vector<Position> o;
        std::vector<lumi::measure::ImpedancePeak> sp;
        for (int round = 0; round < 2; ++round)
        {
            const auto r = gridAt(tension);
            sp = lumi::measure::peaksFrom(r);
            o = places(r, sp, g, hz / 3.0, 1.2 * hz, 1.002);
            const Position t = valleyOf(o, peak);
            if (round == 1 || !inValley || t.pm <= 0.0) break;
            tension = std::clamp(tension + static_cast<double>(peak + 1) * basis.air().speedOfSound / (2.0 * t.hz) * (t.hz / hz - 1.0), 0.0, basis.slideMaxM);
        }
        // die Lage (Probe S292): vom Tal aus den Zug laenger, solange die Schwelle auf der Taste hoechstens um `zugabe` steigt
        // und der Ton hoechstens `lage` Cent ueber der Spitze liegt (zugabe 0: fest bis `lage`)
        const auto onKey = [&](const std::vector<Position>& x) {
            double pm = 0.0;
            for (std::size_t i = 0; i + 1 < x.size(); ++i)
            {
                const Position &u = x[i], &v = x[i + 1];
                if (u.n != peak || v.n != peak || v.fl > u.fl * 1.003 || std::abs(cent(v.hz, u.hz)) > 5.0 || (u.hz - hz) * (v.hz - hz) > 0.0 || u.hz == v.hz)
                    continue;
                const double w = u.pm + (hz - u.hz) / (v.hz - u.hz) * (v.pm - u.pm);
                if (pm == 0.0 || w < pm) pm = w;
            }
            return pm;
        };
        if (placement > 0.0 && inValley && peak < sp.size())
        {
            const double s0 = onKey(o);
            while (s0 > 0.0 && cent(sp[peak].hz, hz) > -placement + 1.0)
            {
                const double now = cent(sp[peak].hz, hz), step = surplus > 0.0 ? std::min(4.0, placement + now) : placement + now;
                const double z = tension + static_cast<double>(peak + 1) * basis.air().speedOfSound / (2.0 * sp[peak].hz) * (std::exp2(step / 1200.0) - 1.0);
                if (z > basis.slideMaxM) break;
                const auto r = gridAt(z);
                const auto sp1 = lumi::measure::peaksFrom(r);
                const auto o1 = places(r, sp1, g, hz / 3.0, 1.2 * hz, 1.002);
                const double s1 = onKey(o1);
                if (peak >= sp1.size() || s1 <= 0.0 || (surplus > 0.0 && s1 > (1.0 + surplus) * s0)) break;
                tension = z, sp = sp1, o = o1;
            }
        }
        if (peak >= sp.size()) return;
        p.reg = static_cast<int>(peak) + 1;
        p.peakCent = cent(sp[peak].hz, hz);
        for (std::size_t i = 0; i + 1 < o.size(); ++i)
        {
            const Position &u = o[i], &v = o[i + 1];
            if (u.n != peak || v.n != peak || v.fl > u.fl * 1.003 || std::abs(cent(v.hz, u.hz)) > 5.0 || (u.hz - hz) * (v.hz - hz) > 0.0 || u.hz == v.hz)
                continue;
            const double t = (hz - u.hz) / (v.hz - u.hz), pm = u.pm + t * (v.pm - u.pm);
            if (p.s == 0.0 || pm < p.s) p.s = pm, p.fl = u.fl + t * (v.fl - u.fl);
        }
        p.onTone = p.s > 0.0;
        if (!p.onTone)
        {
            const Position t = valleyOf(o, peak);
            if (t.pm <= 0.0) return;
            p.s = t.pm, p.fl = t.fl;
        }
        const double duration = hz < 300.0 ? 6.0 : 4.0, pressure = 3.4 * p.s;
        const auto run = [&](double fl) {
            Point q = p;
            BrassPerformance s = basis;
            s.lipTransverseStrength = g.a2(fl);
            BrassStroke a;
            a.chain = {{0.0, note, hz}};
            a.expression = 1.0;
            a.holdS = duration + 1.0;
            a.rate = kRate;
            const BrassController st{{fl / hz}, {tension}, pressure, 3.0};
            BrassInner inner;
            inner.rememberCup = true;
            std::vector<float> t;
            computeBrassToneControlled(s, a, st, t, static_cast<std::int64_t>(duration * kRate), &inner);
            const lumi::measure::BrassRun m = lumi::measure::measureRun(inner, duration, pressure);
            q.isSteady = m.isFinite && m.isSteady && m.hz > 0.0 && std::abs(cent(m.hz, hz)) < 60.0;
            q.cent = m.hz > 0.0 ? cent(m.hz, hz) : 999.0;
            q.lk = m.sound.lk;
            q.fl = fl;
            return q;
        };
        Point u = run(p.fl), best = u;
        double x0 = std::log(p.fl), x1 = x0 - std::clamp(u.cent, -60.0, 60.0) / 1200.0 * 1.5;
        for (int i = 0; i < 6 && !(best.isSteady && std::abs(best.cent) < 3.0); ++i)
        {
            const Point v = run(std::exp(x1));
            if (v.isSteady && (!best.isSteady || std::abs(v.cent) < std::abs(best.cent))) best = v;
            const double slope = std::abs(x1 - x0) > 1e-9 ? (v.cent - u.cent) / (x1 - x0) : 0.0;
            const double step = slope > 50.0 ? -v.cent / slope : -v.cent / 1200.0 * 1.5;
            x0 = x1, u = v;
            x1 += std::clamp(step, -0.05, 0.05);
        }
        p = best;
    });
    // Lautheit bei Stufe −3 dB ≈ dB(K) im ff − 94,6 (an den 35 Tasten von S291 G1 auf 0,2 LU); Taste 74 liegt bei 17,5
    std::ofstream md(target);
    REQUIRE(md.good());
    md << "# 34m-10g-2d Schnellprobe: Gesetze fuer a2, Posaune (LUMIVIZ_34M10G2D_GESETZE)\n\nLippe nach LW1 a; a2 = 1,1 · (1 + (bei / f_L)^(n·p))^(−1/p), p = 0: "
          "harter Knick. Je Zelle: S Pa (* Ton an der Schwelle nicht auf der Taste), Register, Spitze gegen Taste Cent, Lautheit bei Stufe −3 dB geschaetzt aus "
          "dB(K) im ff (LU; Taste 74 liegt bei 17,5; – = kein stehender Ton; in Klammern Cent, wenn ueber ±10).\n\n| bei : n : p | S / Gilbert B♭2 | leiseste | Spanne bis 74 |";
    for (const int t : keys) md << " " << t << " |";
    md << "\n|---|---|---|---|";
    for (std::size_t i = 0; i < nt; ++i) md << "---|";
    md << "\n";
    for (std::size_t ig = 0; ig < ng; ++ig)
    {
        double lo = 1e9, s46 = 0.0;
        int loKey = 0;
        std::string cells;
        for (std::size_t i = 0; i < nt; ++i)
        {
            const Point& p = points[ig * nt + i];
            if (keys[i] == 46) s46 = p.s;
            char t[120], c[24] = "";
            const double lu = p.lk - 94.6;
            if (p.isSteady && std::abs(p.cent) > 10.0) std::snprintf(c, sizeof c, " (%+.0f)", p.cent);
            if (p.isSteady)
                std::snprintf(t, sizeof t, " %.0f%s / %d / %+.0f / %.1f%s |", p.s, p.onTone ? "" : "*", p.reg, p.peakCent, lu, c);
            else
                std::snprintf(t, sizeof t, " %.0f%s / %d / %+.0f / – |", p.s, p.onTone ? "" : "*", p.reg, p.peakCent);
            if (p.isSteady ? lu < lo : true) lo = p.isSteady ? lu : -99.0, loKey = keys[i];
            cells += t;
        }
        char t[160];
        std::snprintf(t, sizeof t, "| %g : %g : %g | %.2f | %d (%.1f) | %.1f |", laws[ig].at, laws[ig].n, laws[ig].p, s46 / 944.0, loKey, lo, 17.5 - lo);
        md << t << cells << "\n";
    }
    MESSAGE("written: " << std::string(target));
}
