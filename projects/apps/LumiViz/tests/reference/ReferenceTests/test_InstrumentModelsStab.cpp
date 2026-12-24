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

#include "TestPfade.hpp"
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
struct IcBezug
{
    std::map<std::string, std::string> abdruck;
    std::map<std::string, Curve> fenster;
};

const IcBezug& icBezug()
{
    static const IcBezug b = [] {
        IcBezug r;
        const std::filesystem::path pfad = testpfade::ordner() / "werte" / "stab_ic.txt";
        std::ifstream f(pfad);
        std::string zeile;
        while (std::getline(f, zeile))
        {
            std::istringstream z(zeile);
            std::string art, name;
            z >> art >> name;
            if (art == "abdruck")
                z >> r.abdruck[name];
            else if (art == "fenster")
            {
                Curve k;
                std::string paar;
                while (z >> paar)
                {
                    const auto gleich = paar.find('=');
                    k.points.push_back({std::stoi(paar.substr(0, gleich)), std::strtod(paar.c_str() + gleich + 1, nullptr)});
                }
                r.fenster[name] = k;
            }
        }
        return r;
    }();
    return b;
}

/// Das volle Stimmen am Modell (die Fenster des Bogens rechnen rund 150 s) nur mit `LUMIVIZ_34G_STIMMEN=1`; sonst nimmt
/// der Stimmer der Tests die Fenster aus IC (`werte/stab_ic.txt`) — gleich Bit fuer Bit, belegt mit dem vollen Lauf
/// (S178) und bei jedem Schreiben der Dateien durch `InstrumentTuneTool` (Waechter in `test_LoopStab.cpp`).
bool vollStimmen()
{
    const char* e = std::getenv("LUMIVIZ_34G_STIMMEN");
    return e != nullptr && std::string(e) == "1";
}

lumi::measure::Tuner testStimmer()
{
    if (vollStimmen()) return lumi::measure::toneBarTuner();
    return lumi::measure::Tuner{std::string(kCoreName), [](const Factory& f, const Values& w, const std::vector<std::string>& namen) {
                                      const bool bogen = performanceFrom(w).bow;
                                      std::vector<std::string> ohneFenster;
                                      for (const std::string& n : namen)
                                          if (!bogen || n == kPartnerLevel) ohneFenster.push_back(n);
                                      lumi::measure::TunedValues aus = lumi::measure::toneBarTuner().tune(f, w, ohneFenster);
                                      if (bogen)
                                          for (const std::string& n : namen)
                                              if (n != kPartnerLevel)
                                              {
                                                  Curve k = icBezug().fenster.at(n);
                                                  k.evidenceLevel = EvidenceLevel::Calculation;
                                                  k.sources = {"lumiviz"};
                                                  aus.emplace_back(n, k);
                                              }
                                      return aus;
                                  }};
}

/// Die Werte einer Vorlage, gestimmt und mit Bezug — wie `InstrumentTuneTool --all --reference` (einmal je Lauf).
const Values& fertigeWerte(const std::string& name)
{
    static std::mutex sperre;
    static std::map<std::string, Values> fertig;
    const std::lock_guard<std::mutex> g(sperre);
    if (const auto it = fertig.find(name); it != fertig.end()) return it->second;
    for (const Preset& v : templates())
        if (v.name == name)
        {
            Values w = valuesFrom(v.performance);
            const lumi::measure::TuningReport b = lumi::measure::tuneAndNormalize(cores(), {testStimmer()}, kCoreName, w, true, true);
            REQUIRE_MESSAGE(b.errorText.empty(), name << ": " << (b.errorText.empty() ? std::string() : b.errorText.front()));
            const std::vector<std::string> f = sanitizeValues(coreType().table, w);
            REQUIRE_MESSAGE(f.empty(), name << ": " << (f.empty() ? std::string() : f.front()));
            return fertig.emplace(name, std::move(w)).first->second;
        }
    FAIL("keine Vorlage " << name);
    static const Values leer;
    return leer;
}

/// Das fertige Spiel unter dem IC-Namen (Marimba, Xylophon …).
ToneBarPerformance instrument(const std::string& icName)
{
    for (const Preset& v : templates())
        if (v.performance.name == icName) return performanceFrom(fertigeWerte(v.name));
    FAIL("kein Instrument " << icName);
    return {};
}

ToneBarStroke anschlag(int note, int stufe)
{
    ToneBarStroke a;
    a.note = note;
    a.hz = 440.0 * std::exp2((note - 69) / 12.0);
    a.velocityLevel = stufe;
    return a;
}

double rms(std::span<const float> werte)
{
    if (werte.empty()) return 0.0;
    double s = 0.0;
    for (const float w : werte) s += static_cast<double>(w) * w;
    return std::sqrt(s / static_cast<double>(werte.size()));
}

double dB(double x)
{
    return x > 0.0 ? 20.0 * std::log10(x) : -300.0;
}

double spitze(const std::vector<float>& t)
{
    double s = 0.0;
    for (const float x : t) s = std::max(s, static_cast<double>(std::abs(x)));
    return s;
}

/// Der Betrag der DFT bei f ueber einen Ausschnitt (Hann-Fenster) — wie IC `test_stab.cpp`.
double bandBetrag(const std::vector<float>& x, std::size_t ab, std::size_t n, double f, double fs)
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
std::vector<float> mitteTon(const ToneBarPerformance& s)
{
    ToneBarStroke n = anschlag((s.noteMin + s.noteMax) / 2, -12);
    if (s.motor) n.motor = {{0.0, 3.0}};
    std::vector<float> aus;
    computeToneBarTone(s, n, aus, toneBarTail(s, n, 48000 * 3));
    return aus;
}

ToneBarStroke gestrichen(int note, double e)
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

TEST_CASE("InstrumentModels 34g Balken: frei–frei 1 : 2,757 : 5,404, f1 nach (βL)²·√(EI/ρA)/(2πL²), Kragbalken")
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
    double knoten = 0.0;
    for (int i = 1; i <= 40; ++i)
        if (formAn(m[0], b, (i - 1) * 0.25 / 40) * formAn(m[0], b, i * 0.25 / 40) <= 0.0) knoten = (i - 0.5) * 0.25 / 40;
    CHECK(knoten / 0.5 == doctest::Approx(0.2242).epsilon(0.02));
    b.left = Support::Clamped;
    const std::vector<BeamMode> k = bendingModes(b, 3);
    const std::vector<double> beta = cantileverBetaL(3);
    CHECK(beta[0] == doctest::Approx(1.8751).epsilon(1e-4));
    for (int i = 0; i < 3; ++i)
        CHECK(k[static_cast<std::size_t>(i)].hz ==
              doctest::Approx(beta[static_cast<std::size_t>(i)] * beta[static_cast<std::size_t>(i)] / (2.0 * std::numbers::pi * 0.25) * std::sqrt(ei / ra)).epsilon(1e-3));
}

TEST_CASE("InstrumentModels 34g Reibung: Galluzzo, Haften mit Hysterese, Gleitpunkt")
{
    // μ(0) = 0,4 + 0,45 + 0,35, fuer grosses |Δv| die Gleitreibung 0,35; dazwischen fallend
    CHECK(frictionCoefficientGalluzzo(0.0) == doctest::Approx(1.2).epsilon(1e-15));
    CHECK(frictionCoefficientGalluzzo(10.0) == doctest::Approx(0.35).epsilon(1e-12));
    CHECK(frictionCoefficientGalluzzo(0.01) > frictionCoefficientGalluzzo(0.1));

    // ohne Kraft keine Reibung, und das Haften endet
    bool haftet = true;
    double letzte = -1.0;
    CHECK(friction(0.1, 0.2, 0.0, 10.0, 1.2, haftet, letzte) == 0.0);
    CHECK_FALSE(haftet);

    // kleiner Unterschied, grosse Kraft: es haftet — die Kraft haelt v = v_B
    const double z = 10.0;
    haftet = false;
    letzte = -1.0;
    const double fh = friction(0.199, 0.2, 1.0, z, 1.2, haftet, letzte);
    CHECK(haftet);
    CHECK(fh == doctest::Approx(z * (0.2 - 0.199)).epsilon(1e-15));
    // Hysterese: haftet es, bleibt es haften, solange die Haftkraft reicht
    const double fh2 = friction(0.15, 0.2, 1.0, z, 1.2, haftet, letzte);
    CHECK(haftet);
    CHECK(fh2 == doctest::Approx(z * (0.2 - 0.15)).epsilon(1e-15));

    // grosser Unterschied: es gleitet; |Δv| = x loest x − d + (F_B/z)·μ(x) = 0, die Kraft F_B·μ(x) gegen v_h − v_B
    haftet = false;
    letzte = -1.0;
    const double vh = 0.8, vb = 0.2, fb = 0.5;
    const double f = friction(vh, vb, fb, z, 1.2, haftet, letzte);
    CHECK_FALSE(haftet);
    REQUIRE(letzte >= 0.0);
    const double d = std::abs(vh - vb);
    // die Halbierung des ersten Aufrufs (30 Schritte auf d/16) trifft den Schnitt auf rund 3e-11
    CHECK(std::abs(letzte - d + fb / z * frictionCoefficientGalluzzo(letzte)) < 1e-10);
    CHECK(f == doctest::Approx(-fb * frictionCoefficientGalluzzo(letzte)).epsilon(1e-15));
    CHECK(f < 0.0);
    // Newton ab dem letzten Gleitpunkt trifft denselben Punkt — genauer als die Halbierung des ersten Aufrufs
    // (30 Schritte auf d/16: rund 3e-11), darum die Grenze 1e-9
    const double vorher = letzte;
    const double f2 = friction(vh, vb, fb, z, 1.2, haftet, letzte);
    CHECK(letzte == doctest::Approx(vorher).epsilon(1e-9));
    CHECK(letzte - d + fb / z * frictionCoefficientGalluzzo(letzte) == doctest::Approx(0.0).epsilon(1e-12));
    CHECK(f2 == doctest::Approx(f).epsilon(1e-9));
}

// --- 34g-3: der Kern `bar` --------------------------------------------------------------------------------------

TEST_CASE("InstrumentModels 34g Kern bar: Tafel, Fabrik, Vorlagen, Werte hin und zurueck")
{
    const CoreType& t = coreType();
    const std::vector<std::string> fehler = checkTable(t.table);
    CHECK_MESSAGE(fehler.empty(), (fehler.empty() ? std::string() : fehler.front()));
    REQUIRE(cores().type(kCoreName) != nullptr);
    CHECK(cores().names() == std::vector<std::string>{"hammerString", "bar", "membrane", "struckString", "freeReed", "pluckedString", "lipReed"});  // 34m: lipReed
    CHECK(t.table.referenceValue == kReference);
    CHECK(t.table.keyRangeFrom == "noteMin");
    CHECK(t.info.computePath == ComputePath::Note);
    // die gestimmten Werte: der Pegel des Partners vor den Fenstern (KS2 a)
    std::vector<std::string> gestimmt;
    for (const ParameterSpec& a : t.table.values)
        if (a.tuned) gestimmt.push_back(a.name);
    CHECK(gestimmt == std::vector<std::string>{"partnerGain", "bowForceLowPp", "bowForceHighPp", "bowForceLowMf", "bowForceHighMf",
                                               "bowForceLowFf", "bowForceHighFf"});

    // KS4 a: die Namen; die Steeldrum geht nicht mit
    std::vector<std::string> namen, mit;
    for (const Preset& v : templates())
    {
        namen.push_back(v.name);
        if (v.shipped) mit.push_back(v.name);
    }
    CHECK(namen.size() == 10);
    CHECK(mit == std::vector<std::string>{"marimba", "xylophone", "vibraphone", "glockenspiel", "tubular_bells", "celesta", "kalimba",
                                          "tine_electric_piano", "reed_electric_piano"});
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        // hin und zurueck Bit fuer Bit (Werte → Spiel → Werte), an gerichteten Werten: der Wurlitzer erbt die
        // konstanten Kurven des Rhodes mit Punkten bei 28 und 100 — sie bleiben dort, auch ausserhalb seines Umfangs
        // 33 … 96 (KL4-1 a: der Umfang des Instruments verschiebt keine Stuetzpunkte)
        const Values w = valuesFrom(v.performance);
        Values gerichtet = fertigeWerte(v.name);
        gerichtet.tunedFrom.clear();
        Values zurueck = valuesFrom(performanceFrom(gerichtet));
        CHECK(sanitizeValues(t.table, zurueck).empty());  // in die Reihenfolge der Tafel
        CHECK(zurueck == gerichtet);
        for (const auto& [n, wert] : gerichtet.fields)
            if (const Value* z = zurueck.find(n); z == nullptr || !(*z == wert)) CHECK_MESSAGE(false, "anders: " << n << " " << valueAsText(wert) << " / " << (z ? valueAsText(*z) : std::string("-")));
        // der Umfang des Instruments (KS1 a)
        CHECK(keyRangeOf(t.table, w) == std::pair<int, int>{v.performance.noteMin, v.performance.noteMax});
        // jede Kurve traegt eine Quelle (WZ1 a)
        for (const auto& [n, wert] : w.fields)
            if (const Curve* k = std::get_if<Curve>(&wert); k != nullptr && !k->points.empty()) CHECK_MESSAGE(!k->sources.empty(), n);
    }
}

TEST_CASE("InstrumentModels 34g Kern bar: gestimmt und normiert Bit fuer Bit wie IC (11 Abdruecke, Fenster aus Stimmung.inc)")
{
    const IcBezug& ic = icBezug();
    REQUIRE_MESSAGE(ic.abdruck.size() == 11, "werte/stab_ic.txt fehlt oder ist unvollstaendig");
    REQUIRE(ic.fenster.size() == 6);
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const ToneBarPerformance s = performanceFrom(fertigeWerte(v.name));
        const std::vector<float> ton = mitteTon(s);
        CHECK(spitze(ton) > 0.0);
        CHECK(std::isfinite(rms(ton)));
        CHECK(fingerprint(ton) == ic.abdruck.at("stab_" + v.performance.name + "_mitte_a-12"));
    }
    // die Fenster des Bogens, am Modell gestimmt (nur mit LUMIVIZ_34G_STIMMEN=1, sonst die aus IC), gegen die aus IC
    if (!vollStimmen()) MESSAGE("die Fenster des Bogens aus IC — am Modell gestimmt nur mit LUMIVIZ_34G_STIMMEN=1 (rund 150 s)");
    const Values& vib = fertigeWerte("vibraphone");
    for (const auto& [name, kurve] : ic.fenster)
    {
        CAPTURE(name);
        const Curve& k = vib.curve(name);
        CHECK(k.points == kurve.points);
        CHECK(k.evidenceLevel == EvidenceLevel::Calculation);
    }
    // der gestrichene Ton mit den Fenstern aus IC (unabhaengig davon, ob die eigenen gleich sind)
    ToneBarPerformance mitIc = performanceFrom(vib);
    for (int i = 0; i < 3; ++i)
    {
        mitIc.bowForceLow[static_cast<std::size_t>(i)] = ic.fenster.at(std::string(kBowLow[i]));
        mitIc.bowForceHigh[static_cast<std::size_t>(i)] = ic.fenster.at(std::string(kBowHigh[i]));
    }
    std::vector<float> g;
    computeToneBarTone(mitIc, gestrichen(72, 0.5), g, 48000);
    CHECK(fingerprint(g) == ic.abdruck.at("stab_Vibraphon_gestrichen_m72_mf"));
    computeToneBarTone(performanceFrom(vib), gestrichen(72, 0.5), g, 48000);
    CHECK(fingerprint(g) == ic.abdruck.at("stab_Vibraphon_gestrichen_m72_mf"));
}

TEST_CASE("InstrumentModels 34g Stab: Moden aus den Kurven — 1 : 4 : 10 (Marimba), 1 : 3 : 9 (Xylophon), darueber der Balken")
{
    const ToneBarModes m = toneBarModes(instrument("Marimba"), anschlag(60, 0));
    REQUIRE(m.toneBar.size() >= 4);
    CHECK(m.toneBar[1].hz / m.toneBar[0].hz == doctest::Approx(4.0));
    CHECK(m.toneBar[2].hz / m.toneBar[0].hz == doctest::Approx(10.0));
    const std::vector<double> v = freeFreeRatios(4);
    CHECK(m.toneBar[3].hz / m.toneBar[2].hz == doctest::Approx(v[3] / v[2]).epsilon(1e-3));
    const ToneBarModes x = toneBarModes(instrument("Xylophon"), anschlag(72, 0));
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

TEST_CASE("InstrumentModels 34g Stab gegen Rucz & Ulveczki 2021: T60 ohne Rohr „close to 10 s“, mit Rohr 0,7 s, +15 dB, Kontakt 0,6 ms")
{
    const ToneBarPerformance s = instrument("Xylophon");
    ToneBarStroke a = anschlag(65, -6);
    a.hz = 348.8;  // der Stab der Arbeit
    const ToneBarModes m = toneBarModes(s, a);
    CHECK(m.toneBar[0].t60S == doctest::Approx(kLn1000 / (2.57e-4 * 2 * std::numbers::pi * 348.8)).epsilon(2e-3));
    CHECK(m.toneBar[0].t60S > 9.0);
    CHECK(m.toneBar[0].t60S < 13.0);
    const double sigmaPaar = 0.5 * (sigmaFromT60(m.toneBar[0].t60S) + sigmaFromT60(m.partner[0].t60S));
    CHECK(kLn1000 / sigmaPaar == doctest::Approx(0.7).epsilon(0.03));
    std::vector<float> ton;
    computeToneBarTone(s, a, ton, 48000);
    const double f0 = m.toneBar[0].hz;
    const double abfall = dB(bandBetrag(ton, 9600, 4800, f0, 48000.0) / bandBetrag(ton, 28800, 4800, f0, 48000.0));
    CHECK(abfall == doctest::Approx(0.4 * 60.0 / (kLn1000 / sigmaPaar)).epsilon(0.15));
    // +15 dB (gestimmt, KS2 a): mit Rohr gegen ohne, Effektivwert der ersten 0,5 s
    ToneBarPerformance ohne = s;
    ohne.partner = PartnerArt::None;
    std::vector<float> t1, t2;
    computeToneBarTone(s, a, t1, 24000);
    computeToneBarTone(ohne, a, t2, 24000);
    CHECK(dB(rms(t1) / rms(t2)) == doctest::Approx(15.0).epsilon(0.01));
    ToneBarPerformance eins = s;
    eins.tempoMax = 1.0;
    ToneBarMeasurement messung;
    ToneBarStroke b = a;
    b.velocityLevel = 0;
    computeToneBarTone(eins, b, ton, 4800, &messung);
    CHECK(messung.contactS == doctest::Approx(0.6e-3).epsilon(0.15));
    CHECK(messung.contacts == 1);
}

TEST_CASE("InstrumentModels 34g Stab: Konvergenz des Kontakts, Rhodes-Tine nach Falaize & Hélie, Grenzen (L11)")
{
    ToneBarPerformance s = instrument("Marimba");
    std::vector<float> a, b;
    ToneBarMeasurement ma, mb;
    computeToneBarTone(s, anschlag(60, 0), a, 4800, &ma);
    s.oversampling = 256;
    computeToneBarTone(s, anschlag(60, 0), b, 4800, &mb);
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

TEST_CASE("InstrumentModels 34g Stab: Motor, Daempferleiste, Tonabnehmer, Helligkeit")
{
    const ToneBarPerformance v = instrument("Vibraphon");
    // der Motor moduliert den Grundton mit der doppelten Drehzahl
    ToneBarStroke a = anschlag(65, -6);
    a.motor = {{-1.0, 4.0}};
    std::vector<float> ton;
    computeToneBarTone(v, a, ton, 96000);
    std::vector<double> huelle;
    for (std::size_t i = 4800; i + 240 < ton.size(); i += 240)
    {
        double s = 0.0;
        for (std::size_t k = 0; k < 240; ++k) s += std::abs(ton[i + k]);
        huelle.push_back(s);
    }
    const auto amp = [&](double f) {
        Complex s(0.0, 0.0);
        double mittel = 0.0;
        for (const double h : huelle) mittel += h;
        mittel /= static_cast<double>(huelle.size());
        for (std::size_t i = 0; i < huelle.size(); ++i) s += (huelle[i] - mittel) * std::exp(Complex(0.0, -2.0 * std::numbers::pi * f * i * 240.0 / 48000.0));
        return std::abs(s);
    };
    CHECK(amp(8.0) > 3.0 * amp(5.0));
    CHECK(amp(8.0) > 3.0 * amp(12.0));
    std::vector<float> ruhig;
    computeToneBarTone(v, anschlag(65, -6), ruhig, 96000);
    CHECK(ruhig != ton);

    // die Daempferleiste dampft ab der Stelle, das halbe Pedal halb so stark
    ToneBarStroke d = anschlag(69, -6);
    d.damperStart = 24000;
    std::vector<float> voll, halb, frei;
    computeToneBarTone(v, d, voll, 72000);
    d.contactPressure = 0.5;
    computeToneBarTone(v, d, halb, 72000);
    d.damperStart = -1;
    computeToneBarTone(v, d, frei, 72000);
    const auto spaet = [](const std::vector<float>& t) { return rms(std::span<const float>(t).subspan(36000, 12000)); };
    CHECK(spaet(voll) < spaet(halb));
    CHECK(spaet(halb) < spaet(frei));
    CHECK(dB(spaet(frei) / spaet(voll)) > 20.0);

    // der Tonabnehmer des Rhodes klirrt mit der Staerke
    const ToneBarPerformance r = instrument("Rhodes");
    const auto klirr = [&](int stufe) {
        std::vector<float> t;
        const ToneBarStroke k = anschlag(57, stufe);
        computeToneBarTone(r, k, t, 24000);
        return bandBetrag(t, 4800, 9600, 2 * k.hz, 48000.0) / bandBetrag(t, 4800, 9600, k.hz, 48000.0);
    };
    CHECK(klirr(0) > 1.5 * klirr(-30));

    // die Helligkeit steigt mit der Staerke (kuerzerer Kontakt)
    const auto schwerpunkt = [](const std::vector<float>& t) {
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
        std::vector<float> leise, laut;
        computeToneBarTone(s, anschlag(s.noteMin + 12, -30), leise, 8192);
        computeToneBarTone(s, anschlag(s.noteMin + 12, 0), laut, 8192);
        CHECK(schwerpunkt(laut) > schwerpunkt(leise));
    }
}

TEST_CASE("InstrumentModels 34g Vibraphon gestrichen (KS3 a): obere Lage bei pp und mf auf ±10 Cent; C4 ohne Resonator auch")
{
    const ToneBarPerformance v = instrument("Vibraphon");
    REQUIRE(v.bow);
    int getroffen = 0, gesamt = 0;
    for (int note = 63; note <= v.noteMax; note += 3)
        for (const double e : {0.0, 0.5})
        {
            const ToneBarStroke a = gestrichen(note, e);
            std::vector<float> t;
            ToneBarMeasurement m;
            computeToneBarTone(v, a, t, 48000, &m);
            ++gesamt;
            const double hz = lumi::measure::toneBarPlayingHz(m, a.rate);
            const double c = hz > 0.0 ? 1200.0 * std::log2(hz / a.hz) : 1e9;
            if (std::abs(c) < 10.0 && m.stickShare > 0.05) ++getroffen;
        }
    MESSAGE("Vibraphon gestrichen E♭4 … F6, pp und mf: " << getroffen << " von " << gesamt << " auf ±10 Cent");
    CHECK(getroffen * 10 >= gesamt * 9);
    // ohne Resonator spielt auch die tiefe Lage (mit ihm rastet sie auf die obere Mode der Kopplung ein, IC offen.md)
    ToneBarPerformance ohne = v;
    ohne.partner = PartnerArt::None;
    ToneBarStroke a = gestrichen(60, 0.5);
    a.bowForceN = 1.6;
    a.bowVbMS = 0.18;
    std::vector<float> t;
    ToneBarMeasurement m;
    computeToneBarTone(ohne, a, t, 48000, &m);
    const double hz = lumi::measure::toneBarPlayingHz(m, a.rate);
    REQUIRE(hz > 0.0);
    CHECK(std::abs(1200.0 * std::log2(hz / a.hz)) < 10.0);
    CHECK(m.stickShare > 0.05);
}

TEST_CASE("InstrumentModels 34g Kern bar: der Adapter — Daempfer am Ende der Note, Spuren, gestrichen ab bowedFrom, Nachklang")
{
    const Values& w = fertigeWerte("vibraphone");
    const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, w);
    REQUIRE(k);
    const ToneBarPerformance s = performanceFrom(w);
    CHECK(isUnmeasured(coreType().table, w));
    // eine Note: wie rechneStabTon mit dem Daempfer am Ende der Note
    const ToneJob auftrag = singleNote(69, 440.0, -6, 24000, 48000, 48000.0);
    std::vector<float> ueber, direkt;
    k->compute(auftrag, ueber);
    ToneBarStroke a = anschlag(69, -6);
    a.damperStart = 24000;
    computeToneBarTone(s, a, direkt, 48000);
    CHECK(ueber == direkt);
    // gestrichen: die Spur `bowed` ab bowedFrom (63); darunter angeschlagen
    ToneJob bogen = singleNote(72, 440.0 * std::exp2(3.0 / 12.0), 0, 48000, 48000, 48000.0);
    bogen.lanes.push_back(Lane{std::string(kLaneBowed), {{0, 1.0}}});
    bogen.lanes.push_back(Lane{std::string(lane::kExpression), {{0, 0.5}}});
    std::vector<float> g;
    k->compute(bogen, g);
    std::vector<float> gd;
    computeToneBarTone(s, gestrichen(72, 0.5), gd, 48000);
    CHECK(g == gd);
    ToneJob tief = bogen;
    tief.notes.front().note = 60;
    tief.notes.front().hz = 440.0 * std::exp2((60 - 69) / 12.0);
    std::vector<float> gt, at;
    k->compute(tief, gt);
    ToneBarStroke ta = anschlag(60, 0);
    ta.damperStart = 48000;
    computeToneBarTone(s, ta, at, 48000);
    CHECK(gt == at);
    // der Motor ueber die Spur
    ToneJob mitMotor = auftrag;
    mitMotor.lanes.push_back(Lane{std::string(kLaneMotor), {{0, 4.0}}});
    std::vector<float> mm, md;
    k->compute(mitMotor, mm);
    a.motor = {{0.0, 4.0}};
    computeToneBarTone(s, a, md, 48000);
    CHECK(mm == md);
    // Nachklang nach dem Ende der Note: unter der Daempferleiste hoechstens ihre Abklingzeit (0,3 s)
    const Frames n = k->tail(auftrag, 48000 * 10);
    CHECK(n >= 1);
    CHECK(n <= static_cast<Frames>(std::ceil(0.3 * 48000.0)) + 1);
    // die Kalimba ohne Daempfer klingt laenger nach
    const std::shared_ptr<const ToneCore> kal = cores().create(kCoreName, fertigeWerte("kalimba"));
    REQUIRE(kal);
    CHECK(kal->tail(singleNote(62, 293.66, 0, 4800, 48000, 48000.0), 48000 * 10) > 48000);
}

TEST_CASE("InstrumentModels 34g Rechenzeit: der schwerste Ton je Instrument und das Verhaeltnis zum Fluegel (meldet nur Zahlen)")
{
    // IK2-6 a: zwei Zahlen ohne Urteil — der Anteil an der Echtzeit und das Verhaeltnis zum einen Fluegel-Kern auf
    // derselben Maschine (Kennzahl); die Grenze von 4,6 % prueft Claude von Hand (RZ1-1 a: dreimal allein nach der
    // Taktprobe, Release-clang). Wie IC `test_stab.cpp`: der tiefste Ton, Stufe 0, 2 s, das Vibraphon mit dem Motor;
    // dazu gestrichen an `bowedFrom`. Je Ton das Beste aus drei Laeufen.
    const auto zeit = [](const std::function<void()>& f) {
        double best = 1e300;
        for (int i = 0; i < 3; ++i)
        {
            const auto a = std::chrono::steady_clock::now();
            f();
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count());
        }
        return best;
    };
    constexpr double kDauerS = 2.0;
    const auto frames = static_cast<std::int64_t>(kDauerS * 48000);
    // der Fluegel-Kern (ohne Boden) wie der Bezug der Grenze (`*31b-3 Rechenzeit*`, RZ1-1 a): Taste 21, Stufe 0, 4 s
    // gehalten, 4,8 s Ton — kuerzer schlaegt seine Vorbereitung je Ton durch (gemessen S178: 2 s gaben 4,2 … 5,8 %)
    const std::shared_ptr<const ToneCore> fluegel = cores().create("hammerString", defaults(cores().type("hammerString")->table));
    REQUIRE(fluegel);
    std::vector<float> f;
    constexpr double kFluegelS = 4.8;
    const double tFluegelGanz = zeit([&] { fluegel->compute(singleNote(21, 27.5, 0, 4 * 48000, static_cast<Frames>(kFluegelS * 48000), 48000.0), f); });
    const double tFluegel = tFluegelGanz / kFluegelS * kDauerS;  // auf 2 s Ton gerechnet: das Verhaeltnis der Anteile
    MESSAGE("Fluegel-Kern A0, 4 s gehalten, 4,8 s Ton: " << 100.0 * tFluegelGanz / kFluegelS << " % der Echtzeit");
    for (const Preset& v : templates())
    {
        const ToneBarPerformance s = performanceFrom(fertigeWerte(v.name));
        ToneBarStroke n = anschlag(s.noteMin, 0);
        if (s.motor) n.motor = {{0.0, 3.0}};
        std::vector<float> aus;
        const double t = zeit([&] { computeToneBarTone(s, n, aus, frames); });
        MESSAGE(v.name << " tiefster Ton " << s.noteMin << ": " << 100.0 * t / kDauerS << " % der Echtzeit, " << t / tFluegel
                       << " × Fluegel");
        if (s.bow)
        {
            ToneBarStroke g = gestrichen(s.bowFrom, 1.0);
            g.holdS = kDauerS;
            const double tg = zeit([&] { computeToneBarTone(s, g, aus, frames); });
            MESSAGE(v.name << " gestrichen an " << s.bowFrom << " (ff): " << 100.0 * tg / kDauerS << " % der Echtzeit, " << tg / tFluegel
                           << " × Fluegel");
        }
    }
    CHECK(tFluegel > 0.0);
}

TEST_CASE("InstrumentModels 34g Kern bar: gestimmte Werte veralten in Reihenfolge — die Masse macht Pegel und Fenster alt")
{
    Values w = fertigeWerte("vibraphone");
    CHECK(lumi::measure::staleValues(cores(), kCoreName, w).empty());
    CHECK_FALSE(lumi::measure::referenceStale(cores(), kCoreName, w));
    // eine Groesse des Klangs: alle gestimmten Werte veralten
    Curve masse = w.curve("mass");
    masse.points.front().value *= 1.01;
    Values geaendert = w;
    geaendert.set("mass", masse);
    CHECK(lumi::measure::staleValues(cores(), kCoreName, geaendert).size() == 7);
    // nur der Pegel des Partners von Hand: die Fenster veralten (sie haengen an ihm), er selbst nicht
    Values pegel = w;
    Curve p = pegel.curve("partnerGain");
    p.points.front().value *= 1.01;
    pegel.set("partnerGain", p);
    const std::vector<std::string> alt = lumi::measure::staleValues(cores(), kCoreName, pegel);
    CHECK(alt.size() == 6);
    CHECK(std::find(alt.begin(), alt.end(), "partnerGain") == alt.end());
    // der Bezug haengt nicht am Abdruck, wohl am Ton
    Values bezug = w;
    bezug.set(std::string(kReference), w.number(std::string(kReference)) * 1.01);
    CHECK(lumi::measure::staleValues(cores(), kCoreName, bezug).empty());
    CHECK(lumi::measure::referenceStale(cores(), kCoreName, bezug));
}
