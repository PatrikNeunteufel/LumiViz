/**
 ****************************************************************************************
 * @file   test_InstrumentModelsStab.cpp
 * @brief  InstrumentModels, Stufe 34g: Klasse 4 (Platte und Stab) — die geteilten Bausteine Balken und Reibung
 *         (docs/audio/Instrumente_IC_Konzept.md 34g, KS3 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine.
 *
 * - Balken: der Fall aus IC `rechnung/gemeinsam/test_gemeinsam.cpp` (`bb7e6d6`) mit den IC-Grenzen — frei–frei
 *   1 : 2,757 : 5,404, f1 nach (βL)²·√(EI/ρA)/(2πL²), Knoten der ersten Mode, Kragbalken.
 * - Reibung: IC prueft sie nur ueber den gestrichenen Stab; hier die Kurve nach Galluzzo, Haften mit Hysterese und der
 *   Gleitpunkt als Loesung von x − d + (F_B/z)·μ(x) = 0.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentMeasure/ToneBarTuning.hpp"
#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/common/Beam.hpp"
#include "InstrumentModels/common/Friction.hpp"
#include "InstrumentModels/tonebar/ToneBarCore.hpp"

#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <numbers>
#include <span>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::tonebar;

namespace
{

/// Die Bezuege aus IC (`werte/stab_ic.txt`): Abdruecke der Toene und die Fenster des Bogens aus `Stimmung.inc`.
struct IcReference
{
    std::map<std::string, std::string> fingerprint;
    std::map<std::string, Curve> window;
};

const IcReference& icReference()
{
    static const IcReference b = [] {
        IcReference r;
        const std::filesystem::path filePath = testpaths::folder() / "werte" / "stab_ic.txt";
        std::ifstream f(filePath);
        std::string row;
        while (std::getline(f, row))
        {
            std::istringstream z(row);
            std::string art, name;
            z >> art >> name;
            if (art == "abdruck")
                z >> r.fingerprint[name];
            else if (art == "fenster")
            {
                Curve k;
                std::string pair;
                while (z >> pair)
                {
                    const auto same = pair.find('=');
                    k.points.push_back({std::stoi(pair.substr(0, same)), std::strtod(pair.c_str() + same + 1, nullptr)});
                }
                r.window[name] = k;
            }
        }
        return r;
    }();
    return b;
}

/// Das volle Stimmen am Modell (die Fenster des Bogens rechnen rund 150 s) nur mit `LUMIVIZ_34G_STIMMEN=1`; sonst nimmt
/// der Stimmer der Tests die Fenster aus IC (`werte/stab_ic.txt`) — gleich Bit fuer Bit, belegt mit dem vollen Lauf
/// (S178) und bei jedem Schreiben der Dateien durch `InstrumentTuneTool` (Waechter in `test_LoopStab.cpp`).
bool isFullTuning()
{
    const char* e = std::getenv("LUMIVIZ_34G_STIMMEN");
    return e != nullptr && std::string(e) == "1";
}

lumi::measure::Tuner testTuner()
{
    if (isFullTuning()) return lumi::measure::toneBarTuner();
    return lumi::measure::Tuner{std::string(kCoreName), [](const Factory& f, const Values& w, const std::vector<std::string>& names) {
                                      const bool bow = performanceFrom(w).bow;
                                      std::vector<std::string> withoutWindow;
                                      for (const std::string& n : names)
                                          if (!bow || n == kPartnerLevel) withoutWindow.push_back(n);
                                      lumi::measure::TunedValues out = lumi::measure::toneBarTuner().tune(f, w, withoutWindow);
                                      if (bow)
                                          for (const std::string& n : names)
                                              if (n != kPartnerLevel)
                                              {
                                                  Curve k = icReference().window.at(n);
                                                  k.evidenceLevel = EvidenceLevel::Calculation;
                                                  k.sources = {"lumiviz"};
                                                  out.emplace_back(n, k);
                                              }
                                      return out;
                                  }};
}

/// Die Werte einer Vorlage, gestimmt und mit Bezug — wie `InstrumentTuneTool --all --reference` (einmal je Lauf).
const Values& doneValues(const std::string& name)
{
    static std::mutex lock;
    static std::map<std::string, Values> done;
    const std::lock_guard<std::mutex> g(lock);
    if (const auto it = done.find(name); it != done.end()) return it->second;
    for (const Preset& v : templates())
        if (v.name == name)
        {
            Values w = valuesFrom(v.performance);
            const lumi::measure::TuningReport b = lumi::measure::tuneAndNormalize(cores(), {testTuner()}, kCoreName, w, true, true);
            REQUIRE_MESSAGE(b.errorText.empty(), name << ": " << (b.errorText.empty() ? std::string() : b.errorText.front()));
            const std::vector<std::string> f = sanitizeValues(coreType().table, w);
            REQUIRE_MESSAGE(f.empty(), name << ": " << (f.empty() ? std::string() : f.front()));
            return done.emplace(name, std::move(w)).first->second;
        }
    FAIL("no preset " << name);
    static const Values empty;
    return empty;
}

/// Das fertige Spiel unter dem IC-Namen (Marimba, Xylophon …).
ToneBarPerformance instrument(const std::string& icName)
{
    for (const Preset& v : templates())
        if (v.performance.name == icName) return performanceFrom(doneValues(v.name));
    FAIL("no instrument " << icName);
    return {};
}

ToneBarStroke stroke(int note, int velocityLevel)
{
    ToneBarStroke a;
    a.note = note;
    a.hz = 440.0 * std::exp2((note - 69) / 12.0);
    a.velocityLevel = velocityLevel;
    return a;
}

double rms(std::span<const float> values)
{
    if (values.empty()) return 0.0;
    double s = 0.0;
    for (const float w : values) s += static_cast<double>(w) * w;
    return std::sqrt(s / static_cast<double>(values.size()));
}

double dB(double x)
{
    return x > 0.0 ? 20.0 * std::log10(x) : -300.0;
}

double peak(const std::vector<float>& t)
{
    double s = 0.0;
    for (const float x : t) s = std::max(s, static_cast<double>(std::abs(x)));
    return s;
}

/// Der Betrag der DFT bei f ueber einen Ausschnitt (Hann-Fenster) — wie IC `test_stab.cpp`.
double bandMagnitude(const std::vector<float>& x, std::size_t ab, std::size_t n, double f, double fs)
{
    Complex s(0.0, 0.0);
    for (std::size_t i = 0; i < n && ab + i < x.size(); ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / n);
        s += w * x[ab + i] * std::exp(Complex(0.0, -2.0 * std::numbers::pi * f * (ab + i) / fs));
    }
    return std::abs(s);
}

/// Der Ton, den IC je Instrument abdrueckt: mittlere Note bei Stufe −12, das Vibraphon mit dem Motor auf 3 U/s, so lange
/// wie `stabNachklang` (hoechstens 3 s).
std::vector<float> centerTone(const ToneBarPerformance& s)
{
    ToneBarStroke n = stroke((s.noteMin + s.noteMax) / 2, -12);
    if (s.motor) n.motor = {{0.0, 3.0}};
    std::vector<float> out;
    computeToneBarTone(s, n, out, toneBarTail(s, n, 48000 * 3));
    return out;
}

ToneBarStroke bowed(int note, double e)
{
    ToneBarStroke a;
    a.note = note;
    a.hz = 440.0 * std::exp2((note - 69) / 12.0);
    a.bowed = true;
    a.expression = e;
    a.holdS = 1.0;
    return a;
}

}  // namespace

TEST_CASE("InstrumentModels 34g beam: free–free 1 : 2.757 : 5.404; f1 after (βL)²·√(EI/ρA)/(2πL²); cantilever beam")
{
    const std::vector<double> v = freeFreeRatios(4);
    CHECK(v[1] == doctest::Approx(2.7565).epsilon(1e-4));
    CHECK(v[2] == doctest::Approx(5.4039).epsilon(1e-4));
    Beam b;
    b.lengthM = 0.5;
    b.youngModulusPa = 7e10;
    b.densityKgM3 = 2700.0;
    b.elements = 80;
    const std::vector<BeamMode> m = bendingModes(b, 4);
    REQUIRE(m.size() == 4);
    const double ei = 7e10 * 0.05 * std::pow(0.02, 3) / 12.0;
    const double ra = 2700.0 * 0.05 * 0.02;
    const double f1 = 4.730040745 * 4.730040745 / (2.0 * std::numbers::pi * 0.25) * std::sqrt(ei / ra);
    CHECK(m[0].hz == doctest::Approx(f1).epsilon(1e-4));
    for (int i = 1; i < 4; ++i) CHECK(m[static_cast<std::size_t>(i)].hz / m[0].hz == doctest::Approx(v[static_cast<std::size_t>(i)]).epsilon(1e-3));
    // Knotenlinie der ersten Mode bei 0,2242·L (Lehrbuch)
    double nodes = 0.0;
    for (int i = 1; i <= 40; ++i)
        if (formAn(m[0], b, (i - 1) * 0.25 / 40) * formAn(m[0], b, i * 0.25 / 40) <= 0.0) nodes = (i - 0.5) * 0.25 / 40;
    CHECK(nodes / 0.5 == doctest::Approx(0.2242).epsilon(0.02));
    b.left = Support::Clamped;
    const std::vector<BeamMode> k = bendingModes(b, 3);
    const std::vector<double> beta = cantileverBetaL(3);
    CHECK(beta[0] == doctest::Approx(1.8751).epsilon(1e-4));
    for (int i = 0; i < 3; ++i)
        CHECK(k[static_cast<std::size_t>(i)].hz ==
              doctest::Approx(beta[static_cast<std::size_t>(i)] * beta[static_cast<std::size_t>(i)] / (2.0 * std::numbers::pi * 0.25) * std::sqrt(ei / ra)).epsilon(1e-3));
}

TEST_CASE("InstrumentModels 34g friction: Galluzzo; sticking with hysteresis; sliding point")
{
    // μ(0) = 0,4 + 0,45 + 0,35, fuer grosses |Δv| die Gleitreibung 0,35; dazwischen fallend
    CHECK(frictionCoefficientGalluzzo(0.0) == doctest::Approx(1.2).epsilon(1e-15));
    CHECK(frictionCoefficientGalluzzo(10.0) == doctest::Approx(0.35).epsilon(1e-12));
    CHECK(frictionCoefficientGalluzzo(0.01) > frictionCoefficientGalluzzo(0.1));

    // ohne Kraft keine Reibung, und das Haften endet
    bool sticks = true;
    double last = -1.0;
    CHECK(friction(0.1, 0.2, 0.0, 10.0, 1.2, sticks, last) == 0.0);
    CHECK_FALSE(sticks);

    // kleiner Unterschied, grosse Kraft: es haftet — die Kraft haelt v = v_B
    const double z = 10.0;
    sticks = false;
    last = -1.0;
    const double fh = friction(0.199, 0.2, 1.0, z, 1.2, sticks, last);
    CHECK(sticks);
    CHECK(fh == doctest::Approx(z * (0.2 - 0.199)).epsilon(1e-15));
    // Hysterese: haftet es, bleibt es haften, solange die Haftkraft reicht
    const double fh2 = friction(0.15, 0.2, 1.0, z, 1.2, sticks, last);
    CHECK(sticks);
    CHECK(fh2 == doctest::Approx(z * (0.2 - 0.15)).epsilon(1e-15));

    // grosser Unterschied: es gleitet; |Δv| = x loest x − d + (F_B/z)·μ(x) = 0, die Kraft F_B·μ(x) gegen v_h − v_B
    sticks = false;
    last = -1.0;
    const double vh = 0.8, vb = 0.2, fb = 0.5;
    const double f = friction(vh, vb, fb, z, 1.2, sticks, last);
    CHECK_FALSE(sticks);
    REQUIRE(last >= 0.0);
    const double d = std::abs(vh - vb);
    // die Halbierung des ersten Aufrufs (30 Schritte auf d/16) trifft den Schnitt auf rund 3e-11
    CHECK(std::abs(last - d + fb / z * frictionCoefficientGalluzzo(last)) < 1e-10);
    CHECK(f == doctest::Approx(-fb * frictionCoefficientGalluzzo(last)).epsilon(1e-15));
    CHECK(f < 0.0);
    // Newton ab dem letzten Gleitpunkt trifft denselben Punkt — genauer als die Halbierung des ersten Aufrufs
    // (30 Schritte auf d/16: rund 3e-11), darum die Grenze 1e-9
    const double previous = last;
    const double f2 = friction(vh, vb, fb, z, 1.2, sticks, last);
    CHECK(last == doctest::Approx(previous).epsilon(1e-9));
    CHECK(last - d + fb / z * frictionCoefficientGalluzzo(last) == doctest::Approx(0.0).epsilon(1e-12));
    CHECK(f2 == doctest::Approx(f).epsilon(1e-9));
}

// --- 34g-3: der Kern `bar` --------------------------------------------------------------------------------------

TEST_CASE("InstrumentModels 34g core bar: table; factory; presets; values there and back")
{
    const CoreType& t = coreType();
    const std::vector<std::string> errorText = checkTable(t.table);
    CHECK_MESSAGE(errorText.empty(), (errorText.empty() ? std::string() : errorText.front()));
    REQUIRE(cores().type(kCoreName) != nullptr);
    CHECK(cores().names() == std::vector<std::string>{"hammerString", "bar", "membrane", "struckString", "freeReed", "pluckedString", "lipReed"});  // 34m: lipReed
    CHECK(t.table.referenceValue == kReference);
    CHECK(t.table.keyRangeFrom == "noteMin");
    CHECK(t.info.computePath == ComputePath::Note);
    // die gestimmten Werte: der Pegel des Partners vor den Fenstern (KS2 a)
    std::vector<std::string> tuned;
    for (const ParameterSpec& a : t.table.values)
        if (a.tuned) tuned.push_back(a.name);
    CHECK(tuned == std::vector<std::string>{"partnerGain", "bowForceLowPp", "bowForceHighPp", "bowForceLowMf", "bowForceHighMf",
                                               "bowForceLowFf", "bowForceHighFf"});

    // KS4 a: die Namen; die Steeldrum geht nicht mit
    std::vector<std::string> names, with;
    for (const Preset& v : templates())
    {
        names.push_back(v.name);
        if (v.shipped) with.push_back(v.name);
    }
    CHECK(names.size() == 10);
    CHECK(with == std::vector<std::string>{"marimba", "xylophone", "vibraphone", "glockenspiel", "tubular_bells", "celesta", "kalimba",
                                          "tine_electric_piano", "reed_electric_piano"});
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        // hin und zurueck Bit fuer Bit (Werte → Spiel → Werte), an gerichteten Werten: der Wurlitzer erbt die
        // konstanten Kurven des Rhodes mit Punkten bei 28 und 100 — sie bleiben dort, auch ausserhalb seines Umfangs
        // 33 … 96 (KL4-1 a: der Umfang des Instruments verschiebt keine Stuetzpunkte)
        const Values w = valuesFrom(v.performance);
        Values sanitized = doneValues(v.name);
        sanitized.tunedFrom.clear();
        Values back = valuesFrom(performanceFrom(sanitized));
        CHECK(sanitizeValues(t.table, back).empty());  // in die Reihenfolge der Tafel
        CHECK(back == sanitized);
        for (const auto& [n, value] : sanitized.fields)
            if (const Value* z = back.find(n); z == nullptr || !(*z == value)) CHECK_MESSAGE(false, "different: " << n << " " << valueAsText(value) << " / " << (z ? valueAsText(*z) : std::string("-")));
        // der Umfang des Instruments (KS1 a)
        CHECK(keyRangeOf(t.table, w) == std::pair<int, int>{v.performance.noteMin, v.performance.noteMax});
        // jede Kurve traegt eine Quelle (WZ1 a)
        for (const auto& [n, value] : w.fields)
            if (const Curve* k = std::get_if<Curve>(&value); k != nullptr && !k->points.empty()) CHECK_MESSAGE(!k->sources.empty(), n);
    }
}

TEST_CASE("InstrumentModels 34g core bar: tuned and normalized bit for bit like IC (11 fingerprints; windows from Stimmung.inc)")
{
    const IcReference& ic = icReference();
    REQUIRE_MESSAGE(ic.fingerprint.size() == 11, "werte/stab_ic.txt is missing or incomplete");
    REQUIRE(ic.window.size() == 6);
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const ToneBarPerformance s = performanceFrom(doneValues(v.name));
        const std::vector<float> tone = centerTone(s);
        CHECK(peak(tone) > 0.0);
        CHECK(std::isfinite(rms(tone)));
        CHECK(fingerprint(tone) == ic.fingerprint.at("stab_" + v.performance.name + "_mitte_a-12"));
    }
    // die Fenster des Bogens, am Modell gestimmt (nur mit LUMIVIZ_34G_STIMMEN=1, sonst die aus IC), gegen die aus IC
    if (!isFullTuning()) MESSAGE("the windows of the bow from IC — tuned on the model only with LUMIVIZ_34G_STIMMEN=1 (about 150 s)");
    const Values& vib = doneValues("vibraphone");
    for (const auto& [name, curve] : ic.window)
    {
        CAPTURE(name);
        const Curve& k = vib.curve(name);
        CHECK(k.points == curve.points);
        CHECK(k.evidenceLevel == EvidenceLevel::Calculation);
    }
    // der gestrichene Ton mit den Fenstern aus IC (unabhaengig davon, ob die eigenen gleich sind)
    ToneBarPerformance withIc = performanceFrom(vib);
    for (int i = 0; i < 3; ++i)
    {
        withIc.bowForceLow[static_cast<std::size_t>(i)] = ic.window.at(std::string(kBowLow[i]));
        withIc.bowForceHigh[static_cast<std::size_t>(i)] = ic.window.at(std::string(kBowHigh[i]));
    }
    std::vector<float> g;
    computeToneBarTone(withIc, bowed(72, 0.5), g, 48000);
    CHECK(fingerprint(g) == ic.fingerprint.at("stab_Vibraphon_gestrichen_m72_mf"));
    computeToneBarTone(performanceFrom(vib), bowed(72, 0.5), g, 48000);
    CHECK(fingerprint(g) == ic.fingerprint.at("stab_Vibraphon_gestrichen_m72_mf"));
}

TEST_CASE("InstrumentModels 34g tone bar: modes from the curves — 1 : 4 : 10 (marimba); 1 : 3 : 9 (xylophone); above that the beam")
{
    const ToneBarModes m = toneBarModes(instrument("Marimba"), stroke(60, 0));
    REQUIRE(m.toneBar.size() >= 4);
    CHECK(m.toneBar[1].hz / m.toneBar[0].hz == doctest::Approx(4.0));
    CHECK(m.toneBar[2].hz / m.toneBar[0].hz == doctest::Approx(10.0));
    const std::vector<double> v = freeFreeRatios(4);
    CHECK(m.toneBar[3].hz / m.toneBar[2].hz == doctest::Approx(v[3] / v[2]).epsilon(1e-3));
    const ToneBarModes x = toneBarModes(instrument("Xylophon"), stroke(72, 0));
    CHECK(x.toneBar[1].hz / x.toneBar[0].hz == doctest::Approx(3.0));
    CHECK(x.toneBar[2].hz / x.toneBar[0].hz == doctest::Approx(9.0));
    // Mitte angeschlagen: die antisymmetrische zweite Mode bekommt nichts (La Favre, nur Bericht; hier Rechnung)
    CHECK(std::abs(m.toneBar[1].form) < 1e-6 * std::abs(m.toneBar[0].form));
    // das geschlossene Rohr: Partnermoden bei 1, 3, 5 … — beim Xylophon trifft 3 die zweite Stabmode (1 : 3 : 9)
    REQUIRE(x.partner.size() >= 2);
    CHECK(x.toneBar[0].partner == 0);
    CHECK(x.toneBar[1].partner == 1);
    CHECK(x.toneBar[2].partner == 4);  // 9·f_r
    // bei der Marimba haben nur Mode 1 (1) und keine weitere einen Partner (4 und 10 sind gerade)
    CHECK(m.toneBar[0].partner == 0);
    CHECK(m.toneBar[1].partner == -1);
}

TEST_CASE("InstrumentModels 34g tone bar against Rucz & Ulveczki 2021: T60 without tube „close to 10 s“; with tube 0.7 s; +15 dB; contact 0.6 ms")
{
    const ToneBarPerformance s = instrument("Xylophon");
    ToneBarStroke a = stroke(65, -6);
    a.hz = 348.8;  // der Stab der Arbeit
    const ToneBarModes m = toneBarModes(s, a);
    CHECK(m.toneBar[0].t60S == doctest::Approx(kLn1000 / (2.57e-4 * 2 * std::numbers::pi * 348.8)).epsilon(2e-3));
    CHECK(m.toneBar[0].t60S > 9.0);
    CHECK(m.toneBar[0].t60S < 13.0);
    const double sigmaPair = 0.5 * (sigmaFromT60(m.toneBar[0].t60S) + sigmaFromT60(m.partner[0].t60S));
    CHECK(kLn1000 / sigmaPair == doctest::Approx(0.7).epsilon(0.03));
    std::vector<float> tone;
    computeToneBarTone(s, a, tone, 48000);
    const double f0 = m.toneBar[0].hz;
    const double falloff = dB(bandMagnitude(tone, 9600, 4800, f0, 48000.0) / bandMagnitude(tone, 28800, 4800, f0, 48000.0));
    CHECK(falloff == doctest::Approx(0.4 * 60.0 / (kLn1000 / sigmaPair)).epsilon(0.15));
    // +15 dB (gestimmt, KS2 a): mit Rohr gegen ohne, Effektivwert der ersten 0,5 s
    ToneBarPerformance without = s;
    without.partner = PartnerArt::None;
    std::vector<float> t1, t2;
    computeToneBarTone(s, a, t1, 24000);
    computeToneBarTone(without, a, t2, 24000);
    CHECK(dB(rms(t1) / rms(t2)) == doctest::Approx(15.0).epsilon(0.01));
    ToneBarPerformance one = s;
    one.tempoMax = 1.0;
    ToneBarMeasurement measurement;
    ToneBarStroke b = a;
    b.velocityLevel = 0;
    computeToneBarTone(one, b, tone, 4800, &measurement);
    CHECK(measurement.contactS == doctest::Approx(0.6e-3).epsilon(0.15));
    CHECK(measurement.contacts == 1);
}

TEST_CASE("InstrumentModels 34g tone bar: convergence of the contact; Rhodes tine after Falaize & Hélie; limits (L11)")
{
    ToneBarPerformance s = instrument("Marimba");
    std::vector<float> a, b;
    ToneBarMeasurement ma, mb;
    computeToneBarTone(s, stroke(60, 0), a, 4800, &ma);
    s.oversampling = 256;
    computeToneBarTone(s, stroke(60, 0), b, 4800, &mb);
    CHECK(ma.forcePeakN == doctest::Approx(mb.forcePeakN).epsilon(0.01));
    CHECK(rms(a) == doctest::Approx(rms(b)).epsilon(0.01));

    Beam t;
    t.lengthM = 0.0783;
    t.youngModulusPa = 180e9;
    t.densityKgM3 = 7750.0;
    t.heightM = [](double) { return 0.002 * std::sqrt(3.0); };
    t.left = Support::Clamped;
    t.elements = 60;
    CHECK(bendingModes(t, 2)[0].hz == doctest::Approx(440.0).epsilon(0.005));

    ToneBarPerformance g = instrument("Marimba");
    const ToneBarPerformance v = g;
    g.ratio2 = curveFromPoints({{60, 100.0}});
    g.couplingPerCritical = curveFromPoints({{60, 1.0}});
    g.t60S = Curve{};
    g.oversampling = 0;
    sanitizeToneBarPerformance(g, v);
    CHECK(valueAtNote(g.ratio2, 60, Scale::Linear) == 20.0);
    CHECK(valueAtNote(g.couplingPerCritical, 60, Scale::Linear) == 1.05);
    CHECK(g.t60S == v.t60S);
    CHECK(g.oversampling == 1);
}

TEST_CASE("InstrumentModels 34g tone bar: motor; damper bar; pickup; brightness")
{
    const ToneBarPerformance v = instrument("Vibraphon");
    // der Motor moduliert den Grundton mit der doppelten Drehzahl
    ToneBarStroke a = stroke(65, -6);
    a.motor = {{-1.0, 4.0}};
    std::vector<float> tone;
    computeToneBarTone(v, a, tone, 96000);
    std::vector<double> envelope;
    for (std::size_t i = 4800; i + 240 < tone.size(); i += 240)
    {
        double s = 0.0;
        for (std::size_t k = 0; k < 240; ++k) s += std::abs(tone[i + k]);
        envelope.push_back(s);
    }
    const auto amp = [&](double f) {
        Complex s(0.0, 0.0);
        double mean = 0.0;
        for (const double h : envelope) mean += h;
        mean /= static_cast<double>(envelope.size());
        for (std::size_t i = 0; i < envelope.size(); ++i) s += (envelope[i] - mean) * std::exp(Complex(0.0, -2.0 * std::numbers::pi * f * i * 240.0 / 48000.0));
        return std::abs(s);
    };
    CHECK(amp(8.0) > 3.0 * amp(5.0));
    CHECK(amp(8.0) > 3.0 * amp(12.0));
    std::vector<float> quiet;
    computeToneBarTone(v, stroke(65, -6), quiet, 96000);
    CHECK(quiet != tone);

    // die Daempferleiste dampft ab der Stelle, das halbe Pedal halb so stark
    ToneBarStroke d = stroke(69, -6);
    d.damperStart = 24000;
    std::vector<float> full, half, free;
    computeToneBarTone(v, d, full, 72000);
    d.contactPressure = 0.5;
    computeToneBarTone(v, d, half, 72000);
    d.damperStart = -1;
    computeToneBarTone(v, d, free, 72000);
    const auto late = [](const std::vector<float>& t) { return rms(std::span<const float>(t).subspan(36000, 12000)); };
    CHECK(late(full) < late(half));
    CHECK(late(half) < late(free));
    CHECK(dB(late(free) / late(full)) > 20.0);

    // der Tonabnehmer des Rhodes klirrt mit der Staerke
    const ToneBarPerformance r = instrument("Rhodes");
    const auto harmonicDistortion = [&](int velocityLevel) {
        std::vector<float> t;
        const ToneBarStroke k = stroke(57, velocityLevel);
        computeToneBarTone(r, k, t, 24000);
        return bandMagnitude(t, 4800, 9600, 2 * k.hz, 48000.0) / bandMagnitude(t, 4800, 9600, k.hz, 48000.0);
    };
    CHECK(harmonicDistortion(0) > 1.5 * harmonicDistortion(-30));

    // die Helligkeit steigt mit der Staerke (kuerzerer Kontakt)
    const auto centroid = [](const std::vector<float>& t) {
        std::vector<double> x(8192, 0.0);
        for (std::size_t i = 0; i < x.size() && i < t.size(); ++i) x[i] = t[i];
        std::vector<std::complex<double>> sp(x.size() / 2 + 1);
        fft().forward(x, sp);
        double a1 = 0.0, b1 = 0.0;
        for (std::size_t k = 1; k < sp.size(); ++k)
        {
            a1 += k * std::norm(sp[k]);
            b1 += std::norm(sp[k]);
        }
        return a1 / b1 * 48000.0 / 8192.0;
    };
    for (const char* name : {"Marimba", "Xylophon", "Glockenspiel"})
    {
        CAPTURE(name);
        const ToneBarPerformance s = instrument(name);
        std::vector<float> soft, loudness;
        computeToneBarTone(s, stroke(s.noteMin + 12, -30), soft, 8192);
        computeToneBarTone(s, stroke(s.noteMin + 12, 0), loudness, 8192);
        CHECK(centroid(loudness) > centroid(soft));
    }
}

TEST_CASE("InstrumentModels 34g vibraphone bowed (KS3 a): upper range at pp and mf to ±10 cents; C4 without a resonator too")
{
    const ToneBarPerformance v = instrument("Vibraphon");
    REQUIRE(v.bow);
    int hit = 0, total = 0;
    for (int note = 63; note <= v.noteMax; note += 3)
        for (const double e : {0.0, 0.5})
        {
            const ToneBarStroke a = bowed(note, e);
            std::vector<float> t;
            ToneBarMeasurement m;
            computeToneBarTone(v, a, t, 48000, &m);
            ++total;
            const double hz = lumi::measure::toneBarPlayingHz(m, a.rate);
            const double c = hz > 0.0 ? 1200.0 * std::log2(hz / a.hz) : 1e9;
            if (std::abs(c) < 10.0 && m.stickShare > 0.05) ++hit;
        }
    MESSAGE("Vibraphone bowed E♭4 … F6, pp and mf: " << hit << " of " << total << " to ±10 cents");
    CHECK(hit * 10 >= total * 9);
    // ohne Resonator spielt auch die tiefe Lage (mit ihm rastet sie auf die obere Mode der Kopplung ein, IC offen.md)
    ToneBarPerformance without = v;
    without.partner = PartnerArt::None;
    ToneBarStroke a = bowed(60, 0.5);
    a.bowForceN = 1.6;
    a.bowVbMS = 0.18;
    std::vector<float> t;
    ToneBarMeasurement m;
    computeToneBarTone(without, a, t, 48000, &m);
    const double hz = lumi::measure::toneBarPlayingHz(m, a.rate);
    REQUIRE(hz > 0.0);
    CHECK(std::abs(1200.0 * std::log2(hz / a.hz)) < 10.0);
    CHECK(m.stickShare > 0.05);
}

TEST_CASE("InstrumentModels 34g core bar: the adapter — damper at the end of the note; lanes; bowed from bowedFrom on; tail")
{
    const Values& w = doneValues("vibraphone");
    const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, w);
    REQUIRE(k);
    const ToneBarPerformance s = performanceFrom(w);
    CHECK(isUnmeasured(coreType().table, w));
    // eine Note: wie rechneStabTon mit dem Daempfer am Ende der Note
    const ToneJob job = singleNote(69, 440.0, -6, 24000, 48000, 48000.0);
    std::vector<float> oversampling, direct;
    k->compute(job, oversampling);
    ToneBarStroke a = stroke(69, -6);
    a.damperStart = 24000;
    computeToneBarTone(s, a, direct, 48000);
    CHECK(oversampling == direct);
    // gestrichen: die Spur `bowed` ab bowedFrom (63); darunter angeschlagen
    ToneJob bow = singleNote(72, 440.0 * std::exp2(3.0 / 12.0), 0, 48000, 48000, 48000.0);
    bow.lanes.push_back(Lane{std::string(kLaneBowed), {{0, 1.0}}});
    bow.lanes.push_back(Lane{std::string(lane::kExpression), {{0, 0.5}}});
    std::vector<float> g;
    k->compute(bow, g);
    std::vector<float> gd;
    computeToneBarTone(s, bowed(72, 0.5), gd, 48000);
    CHECK(g == gd);
    ToneJob low = bow;
    low.notes.front().note = 60;
    low.notes.front().hz = 440.0 * std::exp2((60 - 69) / 12.0);
    std::vector<float> gt, at;
    k->compute(low, gt);
    ToneBarStroke ta = stroke(60, 0);
    ta.damperStart = 48000;
    computeToneBarTone(s, ta, at, 48000);
    CHECK(gt == at);
    // der Motor ueber die Spur
    ToneJob withMotor = job;
    withMotor.lanes.push_back(Lane{std::string(kLaneMotor), {{0, 4.0}}});
    std::vector<float> mm, md;
    k->compute(withMotor, mm);
    a.motor = {{0.0, 4.0}};
    computeToneBarTone(s, a, md, 48000);
    CHECK(mm == md);
    // Nachklang nach dem Ende der Note: unter der Daempferleiste hoechstens ihre Abklingzeit (0,3 s)
    const Frames n = k->tail(job, 48000 * 10);
    CHECK(n >= 1);
    CHECK(n <= static_cast<Frames>(std::ceil(0.3 * 48000.0)) + 1);
    // die Kalimba ohne Daempfer klingt laenger nach
    const std::shared_ptr<const ToneCore> kal = cores().create(kCoreName, doneValues("kalimba"));
    REQUIRE(kal);
    CHECK(kal->tail(singleNote(62, 293.66, 0, 4800, 48000, 48000.0), 48000 * 10) > 48000);
}

TEST_CASE("InstrumentModels 34g compute time: the heaviest tone per instrument and the ratio to the grand piano (reports numbers only)")
{
    // IK2-6 a: zwei Zahlen ohne Urteil — der Anteil an der Echtzeit und das Verhaeltnis zum einen Fluegel-Kern auf
    // derselben Maschine (Kennzahl); die Grenze von 4,6 % prueft Claude von Hand (RZ1-1 a: dreimal allein nach der
    // Taktprobe, Release-clang). Wie IC `test_stab.cpp`: der tiefste Ton, Stufe 0, 2 s, das Vibraphon mit dem Motor;
    // dazu gestrichen an `bowedFrom`. Je Ton das Beste aus drei Laeufen.
    const auto time = [](const std::function<void()>& f) {
        double best = 1e300;
        for (int i = 0; i < 3; ++i)
        {
            const auto a = std::chrono::steady_clock::now();
            f();
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count());
        }
        return best;
    };
    constexpr double kDurationS = 2.0;
    const auto frames = static_cast<std::int64_t>(kDurationS * 48000);
    // der Fluegel-Kern (ohne Boden) wie der Bezug der Grenze (`*31b-3 Rechenzeit*`, RZ1-1 a): Taste 21, Stufe 0, 4 s
    // gehalten, 4,8 s Ton — kuerzer schlaegt seine Vorbereitung je Ton durch (gemessen S178: 2 s gaben 4,2 … 5,8 %)
    const std::shared_ptr<const ToneCore> grandPiano = cores().create("hammerString", defaults(cores().type("hammerString")->table));
    REQUIRE(grandPiano);
    std::vector<float> f;
    constexpr double kGrandPianoS = 4.8;
    const double tGrandPianoWhole = time([&] { grandPiano->compute(singleNote(21, 27.5, 0, 4 * 48000, static_cast<Frames>(kGrandPianoS * 48000), 48000.0), f); });
    const double tGrandPiano = tGrandPianoWhole / kGrandPianoS * kDurationS;  // auf 2 s Ton gerechnet: das Verhaeltnis der Anteile
    MESSAGE("Grand piano core A0, 4 s held, 4.8 s tone: " << 100.0 * tGrandPianoWhole / kGrandPianoS << " % of real time");
    for (const Preset& v : templates())
    {
        const ToneBarPerformance s = performanceFrom(doneValues(v.name));
        ToneBarStroke n = stroke(s.noteMin, 0);
        if (s.motor) n.motor = {{0.0, 3.0}};
        std::vector<float> out;
        const double t = time([&] { computeToneBarTone(s, n, out, frames); });
        MESSAGE(v.name << " lowest tone " << s.noteMin << ": " << 100.0 * t / kDurationS << " % of real time, " << t / tGrandPiano
                       << " × grand piano");
        if (s.bow)
        {
            ToneBarStroke g = bowed(s.bowFrom, 1.0);
            g.holdS = kDurationS;
            const double tg = time([&] { computeToneBarTone(s, g, out, frames); });
            MESSAGE(v.name << " bowed at " << s.bowFrom << " (ff): " << 100.0 * tg / kDurationS << " % of real time, " << tg / tGrandPiano
                           << " × grand piano");
        }
    }
    CHECK(tGrandPiano > 0.0);
}

TEST_CASE("InstrumentModels 34g core bar: tuned values become stale in order — the mass makes level and window old")
{
    Values w = doneValues("vibraphone");
    CHECK(lumi::measure::staleValues(cores(), kCoreName, w).empty());
    CHECK_FALSE(lumi::measure::referenceStale(cores(), kCoreName, w));
    // eine Groesse des Klangs: alle gestimmten Werte veralten
    Curve mass = w.curve("mass");
    mass.points.front().value *= 1.01;
    Values changed = w;
    changed.set("mass", mass);
    CHECK(lumi::measure::staleValues(cores(), kCoreName, changed).size() == 7);
    // nur der Pegel des Partners von Hand: die Fenster veralten (sie haengen an ihm), er selbst nicht
    Values level = w;
    Curve p = level.curve("partnerGain");
    p.points.front().value *= 1.01;
    level.set("partnerGain", p);
    const std::vector<std::string> old = lumi::measure::staleValues(cores(), kCoreName, level);
    CHECK(old.size() == 6);
    CHECK(std::find(old.begin(), old.end(), "partnerGain") == old.end());
    // der Bezug haengt nicht am Abdruck, wohl am Ton
    Values reference = w;
    reference.set(std::string(kReference), w.number(std::string(kReference)) * 1.01);
    CHECK(lumi::measure::staleValues(cores(), kCoreName, reference).empty());
    CHECK(lumi::measure::referenceStale(cores(), kCoreName, reference));
}
