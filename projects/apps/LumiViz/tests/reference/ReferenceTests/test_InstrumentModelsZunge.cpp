/**
 ****************************************************************************************
 * @file   test_InstrumentModelsZunge.cpp
 * @brief  InstrumentModels, Stufe 34j: Klasse 10 (durchschlagende Zunge) — der Kern `freeReed`
 *         (docs/audio/Instrumente_IC_Konzept.md 34j-2, 34j-6, ZV1 a, ZV4 a–ZV7 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine.
 *
 * - Tafel, Fabrik, Vorlagen, Werte hin und zurueck; die Kurven je Taste lesen an jeder Taste ihr Gesetz (34j-6).
 * - Die Abdruecke aus `werte/zunge_ic.txt` Bit fuer Bit, mit der Stimmung und dem Bezug aus derselben Datei, ueber den
 *   direkten Aufruf und ueber den Kern. **Seit Rechenfassung 2 (S191) rechnet der Kern selbst die Datei** — neu schreiben
 *   mit `LUMIVIZ_ZUNGE_BEZUG_SCHREIBEN=1` (stimmt alle vier, einige Sekunden); bis S190 trug sie den Beleg der IC-Vorlage
 *   (34j-1, Journal J66, J70).
 * - Der Bezug: `kern::normiereNachTafel` gleich den Zeilen `bezugLv`.
 * - Die Faelle aus IC `test_zunge` (`4409088`), angepasst an Rechenfassung 2 (Journal J70).
 * - Der Waechter „jede Taste deckt den Windbereich“ (34j-6): alle vier Instrumente, jede Taste bei `windMin`, in der
 *   Mitte und bei `windMax`, die Messkette des Pruefstands S190.
 * - Der Stimmer: die Melodica Bit fuer Bit gleich der Datei, Waechter fuer veraltete Werte; alle vier nur mit
 *   `LUMIVIZ_34J_STIMMEN=1`.
 * - Messfall `LUMIVIZ_34J_MESSUNG=<datei.md>`: je Instrument und Taste die Zielgroessen von 34j-5 wie der Pruefstand
 *   (`docs/modellierung/zunge/proben/2026-11-11_S190_pruefstand_ergebnisse.txt`), dazu die Lautheit des ganzen Tons
 *   ueber den Umfang (Befund S188) und der Bend ueber das Ventil; ohne Variable nur eine Meldung.
 * - Messfall `LUMIVIZ_ZV12_MESSUNG=<datei.md>` (ZV12 a, ZV14 a, S192): die Klangfarbe ueber dem Druck an der Sollfrequenz
 *   und an der gemessenen Tonhoehe, je Zunge und ganzer Ton, dazu Varianten am unteren Diskant des Akkordeons.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPfade.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentMeasure/ReedTuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/reed/ReedCore.hpp"

#include "AudioCore/Loudness.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::reed;

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr Frames kFrames = 28800;  // wie der Beleg: 0,6 s bei 48 kHz

double hzVon(int n) { return 440.0 * std::exp2((n - 69) / 12.0); }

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

bool variable(const char* name)
{
    const char* e = std::getenv(name);
    return e != nullptr && std::string(e) == "1";
}

std::filesystem::path bezugsDatei()
{
    return testpfade::ordner() / "werte" / "zunge_ic.txt";
}

/// Die Bezugsdatei (`werte/zunge_ic.txt`).
struct Beleg
{
    std::map<std::string, std::string> abdruck;
    std::map<std::string, std::string> bezugLv;
    /// je Name des Instruments und gestimmtem Wert die Punkte
    std::map<std::string, std::map<std::string, std::vector<NoteValue>>> kurven;
};

Beleg liesBeleg()
{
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
}

const Beleg& beleg()
{
    static const Beleg b = liesBeleg();
    return b;
}

const Preset& vorlage(std::string_view name)
{
    for (const Preset& v : templates())
        if (v.name == name) return v;
    FAIL("keine Vorlage " << name);
    return templates().front();
}

Curve kurveAus(const std::vector<NoteValue>& punkte)
{
    Curve c;
    c.points = punkte;
    c.evidenceLevel = EvidenceLevel::Calculation;
    c.origin = "werte/zunge_ic.txt";
    return c;
}

/// Die Werte einer Vorlage mit der Stimmung aus der Datei; mit `mitBezug` der Bezug aus der Datei, sonst 1.
Values gestimmteWerte(const Preset& v, bool mitBezug)
{
    Values w = valuesFrom(v.performance);
    for (const std::string& n : tunedNames()) w.set(n, kurveAus(beleg().kurven.at(v.performance.name).at(n)));
    w.set(std::string(kReference), mitBezug ? ausHex(beleg().bezugLv.at(v.performance.name)) : 1.0);
    const std::vector<std::string> f = sanitizeValues(coreType().table, w);
    REQUIRE_MESSAGE(f.empty(), v.name << ": " << (f.empty() ? std::string() : f.front()));
    return w;
}

/// Das Spiel gestimmt, mit Bezug — ueber die Tafel, wie die App es baut.
ReedPerformance spielGestimmt(std::string_view name)
{
    ReedPerformance s = performanceFrom(gestimmteWerte(vorlage(name), true));
    s.name = vorlage(name).performance.name;
    return s;
}

const ReedPerformance& akkordeon()
{
    static const ReedPerformance a = spielGestimmt("accordion");
    return a;
}

ReedStroke ton(int note, double e, double haltenS = 0.8)
{
    ReedStroke a;
    a.note = note;
    a.expression = e;
    a.holdS = haltenS;
    return a;
}

std::string abdruckVon(const ReedPerformance& s, const ReedStroke& a, std::int64_t frames = kFrames)
{
    std::vector<float> t;
    computeReedTone(s, a, t, frames);
    return fingerprint(t);
}

/// Die Faelle der Abdruecke: Name und Anschlag, je Spiel (Namen wie der IC-Beleg; `_bend` mit −20 Cent).
std::vector<std::pair<std::string, ReedStroke>> abdruckFaelle(const ReedPerformance& s)
{
    std::vector<std::pair<std::string, ReedStroke>> f;
    const std::string basis = "zunge_" + s.name + "_m";
    const int tief = std::max(s.noteMin, s.bassAb);
    const int mitte = (tief + s.noteMax) / 2;
    const struct
    {
        const char* name;
        double e;
    } stufen[] = {{"e0", 0.0}, {"e05", 0.5}, {"e1", 1.0}};
    for (const int n : {tief, mitte, s.noteMax})
        for (const auto& st : stufen) f.emplace_back(basis + std::to_string(n) + "_" + st.name, ton(n, st.e, 0.4));
    ReedStroke vib = ton(mitte, 0.5, 0.4);
    vib.vibratoCent = 20.0;
    vib.vibratoHz = 5.5;
    f.emplace_back(basis + std::to_string(mitte) + "_vibrato", vib);
    ReedStroke bend = ton(mitte, 0.5, 0.4);
    bend.pitchCent = -20.0;
    f.emplace_back(basis + std::to_string(mitte) + "_bend", bend);
    // ZV10 a (S192): Stufe −10 dB ohne Spur — die Staerke aus der gestimmten Kurve der Taste
    f.emplace_back(basis + std::to_string(mitte) + "_stufe10", ton(mitte, strengthAt(s, mitte, -10.0), 0.4));
    if (s.bassAb > 0)
    {
        for (const int n : {29, 40, 52}) f.emplace_back("zunge_" + s.name + "_bass_m" + std::to_string(n) + "_e05", ton(n, 0.5, 0.4));
        ReedStroke w = ton(69, 0.5, 0.4);
        w.bellowsChangeS = 0.2;
        f.emplace_back("zunge_" + s.name + "_m69_balgwechsel", w);
        f.emplace_back("zunge_" + s.name + "_m69_mf", ton(69, 0.5, 0.8));
    }
    return f;
}

/// Ein Ton ueber den Kern (Rechenweg Note, beginn 0) mit den Werten aus der Datei.
std::string kernAbdruck(std::string_view name, int note, Frames halten, std::vector<Lane> spuren, int stufe = 0)
{
    std::vector<std::string> fehler;
    const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, gestimmteWerte(vorlage(name), true), &fehler);
    REQUIRE_MESSAGE(k != nullptr, (fehler.empty() ? std::string() : fehler.front()));
    ToneJob a = singleNote(note, hzVon(note), stufe, halten, kFrames, 48000.0);
    a.lanes = std::move(spuren);
    std::vector<float> t;
    k->compute(a, t);
    return fingerprint(t);
}

Lane spurAm(std::string_view name, double wert) { return Lane{std::string(name), {LanePoint{0, wert}}}; }

double rms(const std::vector<float>& t)
{
    double s = 0.0;
    for (const float x : t) s += double(x) * double(x);
    return t.empty() ? 0.0 : std::sqrt(s / static_cast<double>(t.size()));
}

double band(const std::vector<float>& t, std::size_t ab, std::size_t n, double f)
{
    std::complex<double> s(0.0, 0.0);
    for (std::size_t i = 0; i < n && ab + i < t.size(); ++i)
        s += (0.5 - 0.5 * std::cos(2.0 * kPi * i / n)) * double(t[ab + i]) * std::exp(std::complex<double>(0.0, -2.0 * kPi * f * (ab + i) / 48000.0));
    return std::abs(s);
}

double centVon(double hz, int note) { return hz > 0.0 ? 1200.0 * std::log2(hz / hzVon(note)) : 0.0; }

/// Die gestimmten Kurven einer Stimmung mit ihren Namen, in der Reihenfolge der Tafel.
std::vector<std::pair<std::string, Curve>> gestimmteKurven(const lumi::measure::ReedTuning& st)
{
    std::vector<std::pair<std::string, Curve>> v = {{std::string(kNaturalFrequency), st.naturalFrequency}};
    for (int k = 0; k < kBendSteps; ++k) v.emplace_back(bendStepName(k), st.bendCentPerStep[static_cast<std::size_t>(k)]);
    v.emplace_back(std::string(kBendLimitOpening), st.bendLimitOpening);
    v.emplace_back(std::string(kBendLimitCent), st.bendLimitCent);
    for (int k = 0; k < kStrengthLevels; ++k) v.emplace_back(strengthLevelName(k), st.strengthPerLevel[static_cast<std::size_t>(k)]);
    v.emplace_back(std::string(dynamics::kDynamics), st.dynamics);  // BD3 a (S272)
    v.emplace_back(std::string(kTail), st.tail);
    return v;
}

}  // namespace

TEST_CASE("InstrumentModels 34j-6 Kern freeReed: die Bezugsdatei neu schreiben (LUMIVIZ_ZUNGE_BEZUG_SCHREIBEN=1)")
{
    if (!variable("LUMIVIZ_ZUNGE_BEZUG_SCHREIBEN"))
    {
        MESSAGE("LUMIVIZ_ZUNGE_BEZUG_SCHREIBEN=1 stimmt alle vier Instrumente und schreibt werte/zunge_ic.txt neu");
        return;
    }
    std::ostringstream o;
    o << "# Bezug des Kerns freeReed, Rechenfassung 2 (34j-6, S191) — gerechnet vom Kern in LumiViz (test_InstrumentModelsZunge,\n"
         "# LUMIVIZ_ZUNGE_BEZUG_SCHREIBEN=1, Release-clang; Testing-MSVC gibt dieselben Zeilen) — nicht von Hand aendern\n"
         "# Vermerk: bis S190 trug diese Datei den Beleg der IC-Vorlage (34j-1, Journal J66; Stand in Git bis 4d6ada93); mit\n"
         "#   Rechenfassung 2 (Groessen je Taste, ein Wind, f0 am mittleren Druck) sind alle Zeilen bewusst neu (Journal J70)\n"
         "# abdruck <name> <sha256>: 28800 Frames bei 48 kHz; _e0/_e05/_e1 = Expression; 0,4 s gehalten, ausser _m69_mf (0,8 s);\n"
         "#   _bend = pitch -20 Cent (ueber die gestimmte Kurve der Taste); der Bezug aus der Zeile bezugLv\n"
         "# bezugLv <name> <hex der 64 Bit> <Zahl>: ausgangBezug nach kern::normiereNachTafel (Mitte noteMin…noteMax, 1 s)\n"
         "# kurve <name> <gestimmter Wert> <note> <hex> <Zahl>: die Stimmung (zungenStimmung, am mittleren Druck) — reedFrequency,\n"
         "#   bendStep1 … bendStep7, bendLimitOpening, bendLimitCent, strengthAtLevel2 … strengthAtLevel20 (ZV10 a), dynamicRange\n"
         "#   (BD3 a, seit S272), releaseTime (ZV11 a, ZV13 a; mit den Stufen seit 34j-7, S192)\n";
    std::vector<std::string> kurven, bezuege, abdruecke;
    for (const Preset& v : templates())
    {
        const auto beginn = std::chrono::steady_clock::now();
        const lumi::measure::ReedTuning st = lumi::measure::reedTuning(v.performance);
        CHECK_MESSAGE(st.muted.empty(), v.name << ": spricht am mittleren Druck nicht an " << st.muted.size() << " Tasten");
        Values w = valuesFrom(v.performance);
        for (const auto& [n, k] : gestimmteKurven(st)) w.set(n, k);
        REQUIRE(sanitizeValues(coreType().table, w).empty());
        std::vector<std::string> fehler;
        const double bezug = normalizeByTable(cores(), kCoreName, w, &fehler);
        REQUIRE_MESSAGE(fehler.empty(), (fehler.empty() ? std::string() : fehler.front()));
        w.set(std::string(kReference), bezug);
        ReedPerformance s = performanceFrom(w);
        s.name = v.performance.name;
        for (const auto& [n, k] : gestimmteKurven(st))
            for (const NoteValue& p : k.points)
            {
                char z[200];
                std::snprintf(z, sizeof z, "kurve %s %s %d %s %.17g", s.name.c_str(), n.c_str(), p.note, hexVon(p.value).c_str(), p.value);
                kurven.emplace_back(z);
            }
        char b[160];
        std::snprintf(b, sizeof b, "bezugLv %s %s %.17g", s.name.c_str(), hexVon(bezug).c_str(), bezug);
        bezuege.emplace_back(b);
        for (const auto& [name, a] : abdruckFaelle(s)) abdruecke.push_back("abdruck " + name + " " + abdruckVon(s, a));
        MESSAGE(v.name << ": gestimmt in " << std::chrono::duration<double>(std::chrono::steady_clock::now() - beginn).count()
                       << " s, Bezug " << bezug);
    }
    for (const auto* liste : {&abdruecke, &bezuege, &kurven})
        for (const std::string& z : *liste) o << z << "\n";
    std::ofstream f(bezugsDatei(), std::ios::binary);
    f << o.str();
    REQUIRE(f.good());
    MESSAGE("geschrieben: " << bezugsDatei().string() << " (" << abdruecke.size() << " Abdruecke, " << kurven.size() << " Kurvenpunkte)");
}

TEST_CASE("InstrumentModels 34j-2 Kern freeReed: Tafel, Fabrik, Vorlagen, Werte hin und zurueck")
{
    const CoreType& t = coreType();
    const std::vector<std::string> fehler = checkTable(t.table);
    CHECK_MESSAGE(fehler.empty(), (fehler.empty() ? std::string() : fehler.front()));
    REQUIRE(cores().type(kCoreName) != nullptr);
    CHECK(t.table.algorithmVersion == 2);
    CHECK(t.table.referenceValue == kReference);
    CHECK(t.table.keyRangeFrom == "noteMin");
    CHECK(t.table.keyRangeTo == "noteMax");
    CHECK(t.table.groups == std::vector<std::string>{"Keys", "Reed", "Chamber", "Wind", "Ranks", "Bass ranks", "Case", "Tunable", "Output"});
    CHECK(t.info.computePath == ComputePath::Note);
    CHECK_FALSE(t.info.bodyOnLayer);
    CHECK(t.info.lanes == std::vector<std::string>{"expression", "pitch", "vibrato", "bellows"});
    CHECK(t.info.continuousExcitation);
    CHECK(t.info.innerQuantities == std::vector<std::string>{std::string(kInnerTip)});
    std::vector<std::string> gestimmt, kurven;
    for (const ParameterSpec& a : t.table.values)
    {
        CAPTURE(a.name);
        CHECK_FALSE(a.sources.empty());
        CHECK_FALSE(a.origin.empty());
        if (a.tuned) gestimmt.push_back(a.name);
        else if (a.art == ValueKind::Curve) kurven.push_back(a.name);
    }
    CHECK(gestimmt == tunedNames());
    CHECK(gestimmt == std::vector<std::string>{"reedFrequency", "bendStep1", "bendStep2", "bendStep3", "bendStep4", "bendStep5", "bendStep6",
                                               "bendStep7", "bendLimitOpening", "bendLimitCent", "strengthAtLevel2", "strengthAtLevel4",
                                               "strengthAtLevel6", "strengthAtLevel8", "strengthAtLevel10", "strengthAtLevel12",
                                               "strengthAtLevel14", "strengthAtLevel16", "strengthAtLevel18", "strengthAtLevel20",
                                               "dynamicRange", "releaseTime"});
    CHECK(kurven == std::vector<std::string>{"reedLength", "reedWidth", "reedMassPerArea", "reedDamping", "reedRest", "sideGap", "chamberVolume",
                                             "channelLength", "channelArea", "valveArea"});

    std::vector<std::string> namen;
    for (const Preset& v : templates()) namen.push_back(v.name);
    CHECK(namen == std::vector<std::string>{"accordion", "harmonium", "melodica", "harmonica"});
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        // ungestimmt fehlen die gestimmten Werte (IK2-11 a: ein Fehler, kein stiller Ersatz)
        Values roh = valuesFrom(v.performance);
        CHECK(sanitizeValues(t.table, roh).size() == tunedNames().size());
        // jede Kurve je Taste traegt Stuetzpunkte im Umfang, Herkunft und Quellen
        for (const ParameterSpec& a : t.table.values)
            if (a.art == ValueKind::Curve && !a.tuned)
            {
                CAPTURE(a.name);
                const Curve& k = roh.curve(a.name);
                REQUIRE_FALSE(k.points.empty());
                CHECK(k.points.front().note == v.performance.noteMin);
                CHECK(k.points.back().note == v.performance.noteMax);
                CHECK_FALSE(k.origin.empty());
                CHECK_FALSE(k.sources.empty());
            }
        // gestimmt: die Vorgaben liegen in den Grenzen, Richten aendert nichts, zurueck ins Spiel und wieder in Werte gleich
        Values w = valuesFrom(v.performance);
        const Values g = gestimmteWerte(v, true);
        for (const std::string& n : tunedNames()) w.set(n, *g.find(n));
        w.set(std::string(kReference), *g.find(kReference));
        const Values vorher = w;
        const std::vector<std::string> f = sanitizeValues(t.table, w);
        CHECK_MESSAGE(f.empty(), (f.empty() ? std::string() : f.front()));
        CHECK(w == vorher);
        CHECK(valuesFrom(performanceFrom(w)) == w);
    }
    // die Choere als Listen: das Akkordeon Musette und die Bass-Seite 8′ + 4′ (ZV6 a)
    const ReedPerformance& a = akkordeon();
    REQUIRE(a.courses.size() == 2);
    CHECK(a.courses[1].beatingA4Hz == 2.0);
    REQUIRE(a.bassCourses.size() == 2);
    CHECK(a.bassCourses[0].semitones == 0);
    CHECK(a.bassCourses[1].semitones == 12);
    CHECK(a.bassCourses[1].level == 0.7);
    CHECK(a.bassAb == 53);
    CHECK(a.windMinPa == 200.0);
    CHECK(a.windMaxPa == 1600.0);
}

TEST_CASE("InstrumentModels 34j-6 Kern freeReed: die Kurven je Taste lesen an jeder Taste ihr Gesetz")
{
    // S190 34j-5 §3, §4: Wert an C4 mal (f/f_C4)^Exponent; die Kurve trifft das Gesetz an jeder Taste, auch am Knick F3
    const ReedPerformance s = vorlage("accordion").performance;
    const auto gesetz = [](double c4, double hoch, int n) { return c4 * std::pow(hzVon(n) / hzVon(60), hoch); };
    double groessteAbweichung = 0.0;
    for (int n = s.noteMin; n <= s.noteMax; ++n)
    {
        CAPTURE(n);
        const ReedAtKey z = reedAt(s, n);
        const bool bass = n < 53;
        const double soll[] = {gesetz(32.8e-3, -0.42, n), gesetz(3.45e-3, -0.2, n), bass ? gesetz(0.288e-3, -0.8, n) : gesetz(0.3e-3, -0.7, n),
                               bass ? gesetz(0.14e-3, -0.4, n) : gesetz(0.14e-3, -0.7, n), gesetz(60e-3, -0.42, n), gesetz(6e-6, -0.9, n),
                               gesetz(1e-6, -0.9, n)};
        const double ist[] = {z.length, z.width, z.rest, z.gap, z.channelLength, z.valve, z.reedChamber};
        for (std::size_t i = 0; i < std::size(soll); ++i) groessteAbweichung = std::max(groessteAbweichung, std::abs(ist[i] / soll[i] - 1.0));
        const double mu = (bass ? gesetz(2.388, -1.2, n) : gesetz(2.92, -0.7, n));
        groessteAbweichung = std::max(groessteAbweichung, std::abs(z.mass / (mu * 0.5 * z.length * z.width) - 1.0));
        CHECK(z.zeta == doctest::Approx(0.003).epsilon(1e-12));
    }
    MESSAGE("Akkordeon: groesste Abweichung der Kurven vom Gesetz " << groessteAbweichung);
    CHECK(groessteAbweichung < 1e-12);
    // die Masse an C4 ist die der Zunge von Adachi et al. 2026 Tab. 1: (2/3) · 0,248 g
    CHECK(reedAt(s, 60).mass == doctest::Approx(2.0 / 3.0 * 0.248e-3).epsilon(1e-3));
    // der Wind: geometrisch ueber die Expression, die Mitte am mittleren Druck
    CHECK(windAt(s, 0.0) == 200.0);
    CHECK(windAt(s, 1.0) == doctest::Approx(1600.0).epsilon(1e-12));
    CHECK(windCenter(s) == doctest::Approx(std::sqrt(200.0 * 1600.0)).epsilon(1e-12));
}

TEST_CASE("InstrumentModels 34j-6 Kern freeReed: die Abdruecke aus werte/zunge_ic.txt Bit fuer Bit")
{
    const Beleg& b = beleg();
    REQUIRE(b.abdruck.size() == 53);
    int geprueft = 0;
    for (const Preset& v : templates())
    {
        const ReedPerformance s = spielGestimmt(v.name);
        for (const auto& [name, a] : abdruckFaelle(s))
        {
            CAPTURE(name);
            REQUIRE(b.abdruck.count(name) == 1);
            CHECK(abdruckVon(s, a) == b.abdruck.at(name));
            ++geprueft;
        }
    }
    CHECK(geprueft == 53);

    // ueber den Kern: Expression und Bass-Seite als Spuren am Beginn (Stufe 0). Seit XB1 a (S296) wirkt die Expression auf der
    // Stufe in dB — Staerke und Rest aus `anStufeMitFaktor`, hier derselbe Ton direkt gerechnet
    const auto direkt = [&](const Preset& v, int n, double stufe, double e, double haltenS, double pitchCent = 0.0) {
        const ReedPerformance s = spielGestimmt(v.name);
        const dynamics::AtLevel an = dynamics::atLevelWithFactor(s.strengthPerLevel, s.dynamicsDb, n, stufe, e);
        ReedStroke a = ton(n, an.strength, haltenS);
        a.level = an.level;
        a.pitchCent = pitchCent;
        return abdruckVon(s, a);
    };
    const auto ueberKern = [&](const Preset& v, int n, double e, Frames halten, std::vector<Lane> mehr = {}) {
        std::vector<Lane> spuren = {spurAm(lane::kExpression, e)};
        for (Lane& x : mehr) spuren.push_back(std::move(x));
        return kernAbdruck(v.name, n, halten, std::move(spuren));
    };
    CHECK(ueberKern(vorlage("accordion"), 69, 0.5, 38400) == direkt(vorlage("accordion"), 69, 0.0, 0.5, 0.8));
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const int tief = std::max(v.performance.noteMin, v.performance.bassAb);
        const int mitte = (tief + v.performance.noteMax) / 2;
        const std::string basis = "zunge_" + v.performance.name + "_m";
        for (const int n : {tief, mitte, v.performance.noteMax})
        {
            CHECK(ueberKern(v, n, 1.0, 19200) == b.abdruck.at(basis + std::to_string(n) + "_e1"));
            CHECK(ueberKern(v, n, 0.5, 19200) == direkt(v, n, 0.0, 0.5, 0.4));
        }
        // ZV9 a: `pitch` am Beginn ueber die gestimmte Kurve; ohne Bend (Harmonium, Mundharmonika) klingt er wie ohne Spur
        const std::string bend = basis + std::to_string(mitte) + "_bend", ohne = basis + std::to_string(mitte) + "_e05";
        CHECK(ueberKern(v, mitte, 0.5, 19200, {spurAm(lane::kPitch, -20.0)}) == direkt(v, mitte, 0.0, 0.5, 0.4, -20.0));
        CHECK((b.abdruck.at(bend) == b.abdruck.at(ohne)) == !v.performance.bendByValve);
        // ZV10 a: die Stufe ueber den Kern wie die Staerke der Kurve; mit Spur beide auf der Stufe (XB1 a)
        CHECK(kernAbdruck(v.name, mitte, 19200, {}, -10) == b.abdruck.at(basis + std::to_string(mitte) + "_stufe10"));
        CHECK(kernAbdruck(v.name, mitte, 19200, {spurAm(lane::kExpression, 0.5)}, -10) == direkt(v, mitte, -10.0, 0.5, 0.4));
    }
    CHECK(ueberKern(vorlage("accordion"), 40, 0.5, 19200) == direkt(vorlage("accordion"), 40, 0.0, 0.5, 0.4));
    // ohne Spur `expression` die volle Staerke (SK4 a)
    CHECK(kernAbdruck("melodica", 68, 19200, {}) == b.abdruck.at("zunge_Melodica_m68_e1"));
    // das Vibrato des Kerns: 5 Hz (IC-Vorgabe), sonst wie der direkte Aufruf
    {
        ReedStroke vib = ton(68, 1.0, 0.4);
        vib.vibratoCent = 20.0;
        CHECK(ueberKern(vorlage("melodica"), 68, 1.0, 19200, {spurAm(lane::kVibrato, 20.0)}) == abdruckVon(spielGestimmt("melodica"), vib));
    }
}

TEST_CASE("InstrumentModels 34j-2 Kern freeReed: der Bezug nach der Tafel")
{
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        std::vector<std::string> fehler;
        const double lv = normalizeByTable(cores(), kCoreName, gestimmteWerte(v, false), &fehler);
        REQUIRE_MESSAGE(fehler.empty(), (fehler.empty() ? std::string() : fehler.front()));
        CHECK(hexVon(lv) == beleg().bezugLv.at(v.performance.name));
        MESSAGE(v.name << ": Bezug " << lv);
    }
}

TEST_CASE("InstrumentModels 34j-2 IC test_zunge: spricht selbst an und schwingt etwas unter f0, klingt nach dem Wind aus")
{
    const ReedPerformance& s = akkordeon();
    const double f0 = valueAtNote(s.naturalFrequencyPerNote, 60, Scale::Logarithmic);
    std::vector<double> t;
    const lumi::measure::ReedTone m = lumi::measure::measureOneReed(s, f0, 60, ton(60, 0.5), 48000, &t);
    REQUIRE(m.isOscillating);
    MESSAGE("Zunge C4: f0 " << f0 << " Hz, spielt " << m.playingHz << " Hz, Amplitude " << 100.0 * m.amplitudeRel << " % (Cottingham: 15 %)");
    CHECK(m.playingHz < f0);
    CHECK(m.playingHz > 0.97 * f0);
    CHECK(m.amplitudeRel > 0.02);
    double halt = 0.0, nach = 0.0;
    for (std::size_t i = 28800; i < 33600; ++i) halt += t[i] * t[i];
    for (std::size_t i = 43200; i < 48000; ++i) nach += t[i] * t[i];
    CHECK(nach < 0.01 * halt);
}

TEST_CASE("InstrumentModels 34j-6 IC test_zunge: Akkordeon jede dritte Diskantnote in der Mitte auf ±10 Cent, ff schneller da")
{
    // ZV5 a: ±10 Cent am mittleren Druck; die Tonhoehe folgt dem Druck (bei pp hoeher, bei ff tiefer — Berichtsgroesse)
    const ReedPerformance& s = akkordeon();
    int getroffen = 0, gesamt = 0;
    double ppHoch = -1e9, ffTief = 1e9;
    for (int note = s.bassAb; note <= s.noteMax; note += 3)
    {
        CAPTURE(note);
        const lumi::measure::ReedTone pp = lumi::measure::measureFirstReed(s, ton(note, 0.0), 38400);
        const lumi::measure::ReedTone mf = lumi::measure::measureFirstReed(s, ton(note, 0.5), 38400);
        const lumi::measure::ReedTone ff = lumi::measure::measureFirstReed(s, ton(note, 1.0), 38400);
        REQUIRE(pp.isOscillating);
        REQUIRE(mf.isOscillating);
        REQUIRE(ff.isOscillating);
        ++gesamt;
        if (std::abs(centVon(mf.playingHz, note)) < 10.0) ++getroffen;
        ppHoch = std::max(ppHoch, centVon(pp.playingHz, note));
        ffTief = std::min(ffTief, centVon(ff.playingHz, note));
        CHECK(ff.attackTransientS <= pp.attackTransientS + 0.02);
    }
    MESSAGE("Akkordeon (YIN, M-Chor): " << getroffen << " von " << gesamt << " in der Mitte auf ±10 Cent; pp bis " << ppHoch << ", ff bis " << ffTief
                                        << " Cent");
    CHECK(getroffen == gesamt);
}

TEST_CASE("InstrumentModels 34j-2 IC test_zunge: Akkordeon Musette schwebt mit 2 Hz an A4 (Hergert)")
{
    std::vector<float> t;
    computeReedTone(akkordeon(), ton(69, 0.5, 3.0), t, 144000);
    std::vector<double> h;
    for (std::size_t i = 24000; i + 2400 <= 120000; i += 2400) h.push_back(band(t, i, 2400, 440.0));
    double best = 0.0, bestHz = 0.0;
    for (double fm = 0.5; fm <= 6.0; fm += 0.05)
    {
        std::complex<double> s(0.0, 0.0);
        double mittel = 0.0;
        for (const double x : h) mittel += x / h.size();
        for (std::size_t i = 0; i < h.size(); ++i) s += (h[i] - mittel) * std::exp(std::complex<double>(0.0, -2.0 * kPi * fm * i * 0.05));
        if (std::abs(s) > best)
        {
            best = std::abs(s);
            bestHz = fm;
        }
    }
    MESSAGE("Akkordeon A4 Musette: Schwebung " << bestHz << " Hz");
    CHECK(bestHz == doctest::Approx(2.0).epsilon(0.15));
}

TEST_CASE("InstrumentModels 34j-6 IC test_zunge: das Ventil senkt die Tonhoehe, Bass-Seite 8′ und 4′, Balgwechsel")
{
    const ReedPerformance& s = akkordeon();
    std::vector<float> t0;
    const lumi::measure::ReedTone m0 = lumi::measure::measureFirstReed(s, ton(64, 0.6), 38400);
    computeReedTone(s, ton(64, 0.6), t0, 38400);
    ReedStroke b = ton(64, 0.6);
    b.valveFactor = 0.5;
    const lumi::measure::ReedTone mb = lumi::measure::measureFirstReed(s, b, 38400);
    MESSAGE("Akkordeon E4: Ventil halb ergibt " << 1200.0 * std::log2(mb.playingHz / m0.playingHz) << " Cent");
    REQUIRE(mb.isOscillating);
    CHECK(mb.playingHz < m0.playingHz * std::exp2(-2.0 / 1200.0));
    // die Bass-Seite: beide Fusslagen klingen (ZV6 a: 8′ auf der Note, 4′ eine Oktave darueber)
    for (const int n : {29, 40, 52})
    {
        CAPTURE(n);
        std::vector<float> bass;
        computeReedTone(s, ton(n, 0.5), bass, 38400);
        CHECK(rms(bass) > 0.0);
        CHECK(band(bass, 14400, 16384, hzVon(n)) > 0.0);
        CHECK(band(bass, 14400, 16384, hzVon(n + 12)) > 0.0);
    }
    ReedStroke w = ton(64, 0.6);
    w.bellowsChangeS = 0.4;
    std::vector<float> tw;
    computeReedTone(s, w, tw, 38400);
    CHECK(tw != t0);
}

TEST_CASE("InstrumentModels 34j-2 IC test_zunge: Harmonium, Melodica, Mundharmonika spielen ihre Mitte auf ±10 Cent")
{
    for (const char* name : {"harmonium", "melodica", "harmonica"})
    {
        CAPTURE(name);
        const ReedPerformance s = spielGestimmt(name);
        const int n = (s.noteMin + s.noteMax) / 2;
        const lumi::measure::ReedTone m = lumi::measure::measureFirstReed(s, ton(n, 0.5), 38400);
        REQUIRE(m.isOscillating);
        CHECK(std::abs(centVon(m.playingHz, n)) < 10.0);
    }
}

TEST_CASE("InstrumentModels 34j-2 IC test_zunge: Determinismus ueber Threads, Innere Groesse reedTip")
{
    const ReedPerformance& s = akkordeon();
    std::vector<float> a;
    computeReedTone(s, ton(69, 0.5), a, 28800);
    std::vector<std::vector<float>> q(2);
    parallelJe(2, [&](std::size_t i) { computeReedTone(s, ton(69, 0.5), q[i], 28800); }, 2);
    CHECK(a == q[0]);
    CHECK(a == q[1]);
    CHECK(fingerprint(a) == beleg().abdruck.at("zunge_Akkordeon_m69_mf"));
    // die innere Groesse ueber den Kern: gleich der Messung der ersten Zunge
    std::vector<std::string> fehler;
    const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, gestimmteWerte(vorlage("accordion"), true), &fehler);
    REQUIRE(k != nullptr);
    ToneJob auftrag = singleNote(69, hzVon(69), 0, 38400, 28800, 48000.0);
    InnerQuantities innere;  // ohne Spur: die volle Staerke
    innere.requested = {std::string(kInnerTip)};
    std::vector<float> t;
    k->compute(auftrag, t, &innere);
    REQUIRE(innere.result.size() == 1);
    REQUIRE(innere.result.front().values.size() == 1);
    CHECK(innere.result.front().values.front() == lumi::measure::measureFirstReed(s, ton(69, 1.0), 28800).amplitudeRel);
    CHECK(innere.result.front().values.front() > 0.02);
    // der Nachklang ist der gestimmte Ausklang der Taste (ZV11 a), hoechstens `hoechstens`; ohne Note still
    const auto ausklang = static_cast<Frames>(std::ceil(tailAt(s, 69) * 48000.0));
    CHECK(ausklang > 100);
    CHECK(k->tail(auftrag, 1'000'000) == ausklang);
    CHECK(k->tail(auftrag, 100) == 100);
    ToneJob leer;
    leer.frames = 10;
    k->compute(leer, t);
    CHECK(t == std::vector<float>(10, 0.0f));
}

TEST_CASE("InstrumentModels 34j-7 Kern freeReed: laufender Wind — konstante Spur Bit fuer Bit, Balgwechsel als Spur")
{
    // eine Spur mit gleichen Punkten rechnet wie ein fester Wert (34j-7: „konstante Spur Bit fuer Bit wie 34j-6“)
    const Beleg& b = beleg();
    const auto zwei = [](std::string_view name, double w) { return Lane{std::string(name), {LanePoint{0, w}, LanePoint{12000, w}}}; };
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const int tief = std::max(v.performance.noteMin, v.performance.bassAb), mitte = (tief + v.performance.noteMax) / 2;
        const std::string basis = "zunge_" + v.performance.name + "_m" + std::to_string(mitte);
        CHECK(kernAbdruck(v.name, mitte, 19200, {zwei(lane::kExpression, 1.0)}) == b.abdruck.at(basis + "_e1"));
        // seit XB1 a (S296) ist Expression 0,5 nicht mehr die Staerke 0,5 des Belegs: gegen den festen Wert
        const Lane fest = spurAm(lane::kExpression, 0.5);
        const std::string e05 = kernAbdruck(v.name, mitte, 19200, {fest});
        CHECK(kernAbdruck(v.name, mitte, 19200, {zwei(lane::kExpression, 0.5)}) == e05);
        CHECK(kernAbdruck(v.name, mitte, 19200, {zwei(lane::kExpression, 0.5), zwei(lane::kPitch, -20.0)}) ==
              kernAbdruck(v.name, mitte, 19200, {fest, spurAm(lane::kPitch, -20.0)}));
        CHECK(kernAbdruck(v.name, mitte, 19200, {zwei(lane::kExpression, 0.5), zwei(kLaneBellows, 0.0)}) == e05);
    }
    // das Vibrato als konstante Spur gleich dem festen Wert
    CHECK(kernAbdruck("melodica", 68, 19200, {zwei(lane::kExpression, 0.5), zwei(lane::kVibrato, 20.0)}) ==
          kernAbdruck("melodica", 68, 19200, {spurAm(lane::kExpression, 0.5), spurAm(lane::kVibrato, 20.0)}));
    // der Balgwechsel als Spur (0 → 1 bei 0,2 s): der Druck bricht ein wie beim festen Wechsel `balgwechselS`, nur an
    // diesem Frame; davor gleich dem Ton ohne Wechsel
    ReedStroke w = ton(69, 0.5, 0.4);
    w.bellowsContour = Lane{std::string(kLaneBellows), {LanePoint{0, 0.0}, LanePoint{9600, 0.0}, LanePoint{9600, 1.0}}};
    std::vector<float> mit, ohne, fest;
    computeReedTone(akkordeon(), w, mit, kFrames);
    computeReedTone(akkordeon(), ton(69, 0.5, 0.4), ohne, kFrames);
    ReedStroke f = ton(69, 0.5, 0.4);
    f.bellowsChangeS = 0.2;
    computeReedTone(akkordeon(), f, fest, kFrames);
    CHECK(std::equal(mit.begin(), mit.begin() + 9600, ohne.begin()));
    CHECK(mit != ohne);
    const auto energie = [](const std::vector<float>& t, std::size_t von, std::size_t bis) {
        double e = 0.0;
        for (std::size_t i = von; i < bis; ++i) e += double(t[i]) * double(t[i]);
        return e;
    };
    // im Einbruch leiser, und so tief wie der feste Wechsel (auf 1 %)
    CHECK(energie(mit, 10080, 12480) < 0.8 * energie(ohne, 10080, 12480));
    CHECK(energie(mit, 9600, 19200) == doctest::Approx(energie(fest, 9600, 19200)).epsilon(0.01));
}

TEST_CASE("InstrumentModels 34j-7 Kern freeReed: die Stufe setzt die Staerke je Taste, der Nachklang ist der Ausklang (ZV10 a, ZV11 a)")
{
    // ZV10 a: an jeder Taste faellt die Staerke mit der Stufe, 1 bei 0 dB, 0 unter der Dynamik; am Ton nachgemessen klingt
    // eine Note bei −x dB x LU leiser, hoechstens bis zur Dynamik der Taste (TM1 a) — gemessen S191 mit dem Raster 1,8 LU.
    // ZV11 a: nach dem Nachklang ist der Ton bei jeder Staerke 60 dB unter dem gehaltenen (nichts abgeschnitten).
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const ReedPerformance s = spielGestimmt(v.name);
        REQUIRE(static_cast<int>(s.strengthPerLevel.size()) == kStrengthLevels);
        int nichtMonoton = 0;
        for (int n = s.noteMin; n <= s.noteMax; ++n)
        {
            CAPTURE(n);
            CHECK(strengthAt(s, n, 0.0) == 1.0);
            double vorher = 1.0;
            for (int k = 0; k < kStrengthLevels; ++k)
            {
                const double st = valueAtNote(s.strengthPerLevel[static_cast<std::size_t>(k)], n, Scale::Linear);
                CHECK(st >= 0.0);
                CHECK(st <= 1.0);
                if (st > vorher + 1e-9) ++nichtMonoton;
                vorher = st;
                CHECK(strengthAt(s, n, strengthLevelDb(k)) == doctest::Approx(st).epsilon(1e-12));
            }
            // zwischen den Stufen linear; BD3 a (S272): unter der Dynamik der Taste Staerke 0 und der Rest als Pegel
            const double s2 = strengthAt(s, n, -2.0);
            CHECK(strengthAt(s, n, -1.0) == doctest::Approx(0.5 * (1.0 + s2)).epsilon(1e-12));
            const double dyn = valueAtNote(s.dynamicsDb, n, Scale::Linear);
            CHECK(dyn > 0.0);
            const dynamics::AtLevel unten = levelAt(s, n, -dyn - 6.0);
            CHECK(unten.strength == 0.0);
            CHECK(unten.level == doctest::Approx(std::pow(10.0, -6.0 / 20.0)).epsilon(1e-12));
            CHECK(levelAt(s, n, -0.5 * dyn).level == 1.0);
            CHECK(tailAt(s, n) > 0.01);
        }
        CHECK(nichtMonoton == 0);
        // am Ton nachgemessen, jede vierte Taste
        std::vector<int> noten;
        for (int n = s.noteMin; n <= s.noteMax; n += 4) noten.push_back(n);
        const std::vector<double> stufen = {-1.0, -3.0, -6.0, -10.0, -15.0, -20.0};
        const std::size_t je = stufen.size() + 2;
        std::vector<double> l(noten.size() * je);
        parallelJe(l.size(), [&](std::size_t k) {
            const int n = noten[k / je];
            const std::size_t j = k % je;
            const double e = j == 0 ? 1.0 : j == 1 ? 0.0 : strengthAt(s, n, stufen[j - 2]);
            l[k] = lumi::measure::toneLoudness(s, n, e);
        });
        double fehler = 0.0;
        for (std::size_t i = 0; i < noten.size(); ++i)
        {
            const double voll = l[i * je], boden = l[i * je + 1] - voll;
            for (std::size_t j = 0; j < stufen.size(); ++j)
                fehler = std::max(fehler, std::abs(l[i * je + 2 + j] - voll - std::max(stufen[j], boden)));
        }
        MESSAGE(v.name << ": Stufe → Staerke am Ton bis " << fehler << " LU neben dem Ziel");
        CHECK(fehler < 2.0);
        // der Nachklang (ZV13 a): der Stimmer misst (ohne Bezug, wie er stimmt) Bit fuer Bit, was die Kurve traegt; bei
        // jeder Haltedauer und Staerke ist der Ton danach 60 dB unter der lautesten Stelle derselben Note
        ReedPerformance ohneBezug = s;
        ohneBezug.outputReference = 1.0;
        const std::vector<int> drei = {noten.front(), noten[noten.size() / 2], noten.back()};
        const double halten[] = {0.25, 1.0, 4.0}, staerke[] = {0.0, 0.5, 1.0};
        std::vector<double> gemessen(drei.size()), rest(drei.size() * 9), spitze(drei.size() * 9);
        parallelJe(drei.size() * 10, [&](std::size_t k) {
            const std::size_t i = k / 10, j = k % 10;
            const int n = drei[i];
            if (j == 0)
            {
                gemessen[i] = lumi::measure::measureTail(ohneBezug, n);
                return;
            }
            const double h = halten[(j - 1) / 3], e = staerke[(j - 1) % 3];
            const auto ende = static_cast<std::size_t>(std::llround(h * 48000.0));
            const auto nach = static_cast<std::size_t>(std::ceil(tailAt(s, n) * 48000.0));
            std::vector<float> t;
            computeReedTone(s, ton(n, e, h), t, static_cast<std::int64_t>(ende + nach + 12000));
            double hoch = 0.0, danach = 0.0;
            for (std::size_t b = 0; b + 240 <= t.size(); b += 240)
            {
                double x = 0.0;
                for (std::size_t q = 0; q < 240; ++q) x += double(t[b + q]) * double(t[b + q]);
                hoch = std::max(hoch, x / 240.0);
                if (b >= ende + nach) danach = std::max(danach, x / 240.0);
            }
            spitze[i * 9 + j - 1] = hoch;
            rest[i * 9 + j - 1] = danach;
        });
        double laengster = 0.0;
        for (std::size_t i = 0; i < drei.size(); ++i)
        {
            CAPTURE(drei[i]);
            CHECK(gemessen[i] == doctest::Approx(tailAt(s, drei[i])).epsilon(1e-12));
            laengster = std::max(laengster, tailAt(s, drei[i]));
            for (std::size_t j = 0; j < 9; ++j)
            {
                CAPTURE(j);
                CHECK(rest[i * 9 + j] <= spitze[i * 9 + j] * 1e-6);
            }
        }
        MESSAGE(v.name << ": Nachklang an drei Tasten bis " << laengster << " s");
    }
}

TEST_CASE("InstrumentModels 34j-6 Waechter freeReed: jede Taste deckt den Windbereich")
{
    // 34j-6: jede Zunge spricht bei windMin, in der Mitte und bei windMax an; in der Mitte auf ±10 Cent (ZV5 a); die
    // Lautheit der Zungen ueber den Umfang hoechstens 15 LU (LP3 a) — die Messkette des Pruefstands S190.
    // Benannte Ausnahme (S190 §4, §8 „F1 bei 200 Pa“): die tiefste Basszunge F1 waechst bei windMin nach 1 s noch — sie
    // spricht, nur langsamer als die Messung wartet; geprueft wird, dass sie waechst und es die einzige ist.
    const auto ausnahme = [](std::string_view name, int note, int stufe) { return name == "accordion" && note == 29 && stufe == 0; };
    const auto beginn = std::chrono::steady_clock::now();
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const ReedPerformance s = spielGestimmt(v.name);
        const lumi::measure::ReedWindRange w = lumi::measure::measureWindRange(s);
        int spricht[3] = {0, 0, 0};
        double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9}, centMitte = 0.0;
        for (std::size_t i = 0; i < w.notes.size(); ++i)
        {
            const lumi::measure::ReedKey* m[3] = {&w.min[i], &w.center[i], &w.max[i]};
            for (int j = 0; j < 3; ++j)
            {
                CAPTURE(w.notes[i]);
                CAPTURE(j);
                if (ausnahme(v.name, w.notes[i], j))
                {
                    CHECK(m[j]->isGrowing);
                    CHECK(m[j]->ampPerRest > 0.25);
                    continue;
                }
                CHECK(m[j]->speaks);
                if (!m[j]->speaks) continue;
                ++spricht[j];
                lo[j] = std::min(lo[j], m[j]->lufs);
                hi[j] = std::max(hi[j], m[j]->lufs);
            }
            centMitte = std::max(centMitte, std::abs(centVon(w.center[i].hz, w.notes[i])));
        }
        MESSAGE(v.name << ": spricht " << spricht[0] << " / " << spricht[1] << " / " << spricht[2] << " von " << w.notes.size()
                       << ", Lautheit ueber den Umfang " << hi[0] - lo[0] << " / " << hi[1] - lo[1] << " / " << hi[2] - lo[2]
                       << " LU, in der Mitte bis " << centMitte << " Cent");
        CHECK(centMitte < 10.0);
        for (int j = 0; j < 3; ++j) CHECK(hi[j] - lo[j] <= 15.0);
    }
    MESSAGE("Windbereich aller vier in " << std::chrono::duration<double>(std::chrono::steady_clock::now() - beginn).count() << " s");
}

TEST_CASE("InstrumentModels 34j-6 Waechter freeReed: der Bend je Taste — monoton, Grenze, Umkehrung (ZV7 a–ZV9 a)")
{
    for (const char* name : {"accordion", "melodica"})
    {
        CAPTURE(name);
        const ReedPerformance s = spielGestimmt(name);
        REQUIRE(s.bendByValve);
        int nichtMonoton = 0;
        double groessterFehler = 0.0;
        for (int n = s.noteMin; n <= s.noteMax; ++n)
        {
            CAPTURE(n);
            const double grenzeF = valueAtNote(s.bendLimitOpening, n, Scale::Logarithmic);
            const double grenzeC = valueAtNote(s.bendLimitCent, n, Scale::Linear);
            CHECK(grenzeC <= 0.0);
            CHECK(grenzeF <= 1.0);
            // die Kurve faellt mit der Oeffnung (eindeutig umkehrbar — Kipppunkt von ZV7 a), bis zur Grenze
            double vorher = 0.0;
            for (int k = 0; k < kBendSteps && bendStep(k) > grenzeF; ++k)
            {
                const double c = valueAtNote(s.bendCentPerStep[static_cast<std::size_t>(k)], n, Scale::Linear);
                if (c > vorher + 0.5) ++nichtMonoton;
                vorher = c;
            }
            if (grenzeC > vorher + 0.5) ++nichtMonoton;
            // die Umkehrung: −5 / −10 / −20 Cent am mittleren Druck, gemessen gegen offen, auf 2,5 Cent (ZV8 a: Ablage bis 2 Cent)
            if (n % 4 != 1) continue;
            const double f0 = valueAtNote(s.naturalFrequencyPerNote, n, Scale::Logarithmic);
            const double offen = lumi::measure::measureReedKey(s, f0, n, windCenter(s)).hz;
            for (const double ziel : {-5.0, -10.0, -20.0})
            {
                const double f = valveForCent(s, n, ziel);
                CHECK(f <= 1.0);
                CHECK(f >= grenzeF * (1.0 - 1e-12));
                const lumi::measure::ReedKey m = lumi::measure::measureReedKey(s, f0, n, windCenter(s), f);
                REQUIRE(m.speaks);
                const double ist = 1200.0 * std::log2(m.hz / offen);
                groessterFehler = std::max(groessterFehler, std::abs(ist - std::max(ziel, grenzeC)));
            }
            CHECK(valveForCent(s, n, 20.0) == 1.0);  // nur abwaerts
            CHECK(valveForCent(s, n, 0.0) == 1.0);
        }
        // ZV7 a: an F3 tief (S190 §7: bis −33 Cent bei 0,35; eingegabelt rund −60), ab C♯6 kein Bend
        CHECK(valueAtNote(s.bendLimitCent, 53, Scale::Linear) < -40.0);
        if (s.noteMax >= 85) CHECK(valueAtNote(s.bendLimitCent, 85, Scale::Linear) > -2.0);
        MESSAGE(std::string(name) << ": Grenze an F3 " << valueAtNote(s.bendLimitCent, 53, Scale::Linear) << " Cent bei Oeffnung "
                     << valueAtNote(s.bendLimitOpening, 53, Scale::Logarithmic) << ", Umkehrung bis " << groessterFehler << " Cent daneben");
        CHECK(nichtMonoton == 0);
        CHECK(groessterFehler < 2.5);
    }
    // ohne Bend: die Kurven flach, `pitch` laesst das Ventil offen
    for (const char* name : {"harmonium", "harmonica"})
    {
        const ReedPerformance s = spielGestimmt(name);
        CHECK_FALSE(s.bendByValve);
        CHECK(valveForCent(s, (s.noteMin + s.noteMax) / 2, -50.0) == 1.0);
    }
}

TEST_CASE("InstrumentModels 34j-6 Stimmer freeReed: Melodica Bit fuer Bit wie die Datei, Bezug, Waechter fuer veraltete Werte")
{
    const std::vector<std::string> eins = tunedNames();  // alle gestimmten Werte entstehen zusammen
    REQUIRE(lumi::measure::tunerFor(lumi::measure::tuners(), kCoreName) != nullptr);
    Values w = valuesFrom(vorlage("melodica").performance);
    const auto beginn = std::chrono::steady_clock::now();
    const lumi::measure::TuningReport b = lumi::measure::tuneAndNormalize(cores(), lumi::measure::tuners(), kCoreName, w, true, true);
    const double dauer = std::chrono::duration<double>(std::chrono::steady_clock::now() - beginn).count();
    MESSAGE("Melodica gestimmt und normiert in " << dauer << " s auf " << poolThreads() << " Threads (32 Tasten)");
    CHECK_MESSAGE(b.errorText.empty(), (b.errorText.empty() ? std::string() : b.errorText.front()));
    CHECK(b.tuned == eins);
    REQUIRE(b.withReference);
    CHECK(hexVon(b.reference) == beleg().bezugLv.at("Melodica"));
    for (const std::string& n : eins)
    {
        CAPTURE(n);
        CHECK(w.curve(n).points == beleg().kurven.at("Melodica").at(n));
    }
    CHECK(sanitizeValues(coreType().table, w).empty());
    // der Waechter (IK2-11 a): frisch gestimmt nichts veraltet, der Bezug passt
    CHECK(lumi::measure::staleValues(cores(), kCoreName, w).empty());
    CHECK_FALSE(lumi::measure::referenceStale(cores(), kCoreName, w));
    // absichtlich veraltet: eine Kurve der Zunge geaendert — die gestimmte Kurve meldet sich
    Values alt = w;
    Curve d = alt.curve("reedDamping");
    for (NoteValue& p : d.points) p.value *= 1.5;
    alt.set("reedDamping", d);
    CHECK(lumi::measure::staleValues(cores(), kCoreName, alt) == eins);
    // ein fremder Abdruck an einem gestimmten Wert genuegt
    Values fremd = w;
    fremd.rememberFingerprint(std::string(kNaturalFrequency), "0000");
    CHECK(lumi::measure::staleValues(cores(), kCoreName, fremd) == std::vector<std::string>{std::string(kNaturalFrequency)});
    // ein falscher Bezug faellt auf
    Values bezug = w;
    bezug.set(std::string(kReference), b.reference * 1.01);
    CHECK(lumi::measure::referenceStale(cores(), kCoreName, bezug));
}

TEST_CASE("InstrumentModels 34j-6 Stimmer freeReed: alle vier Bit fuer Bit wie die Datei (LUMIVIZ_34J_STIMMEN=1)")
{
    if (!variable("LUMIVIZ_34J_STIMMEN"))
    {
        MESSAGE("LUMIVIZ_34J_STIMMEN=1 stimmt alle vier Instrumente am Modell (Melodica laeuft immer, im Fall davor)");
        return;
    }
    double gesamt = 0.0;
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const auto beginn = std::chrono::steady_clock::now();
        const lumi::measure::ReedTuning st = lumi::measure::reedTuning(v.performance);
        const double dauer = std::chrono::duration<double>(std::chrono::steady_clock::now() - beginn).count();
        gesamt += dauer;
        MESSAGE(v.name << ": " << (v.performance.noteMax - v.performance.noteMin + 1) << " Tasten in " << dauer << " s");
        CHECK(st.muted.empty());
        for (const auto& [n, k] : gestimmteKurven(st))
        {
            CAPTURE(n);
            CHECK(k.points == beleg().kurven.at(v.performance.name).at(n));
        }
    }
    MESSAGE("alle vier in " << gesamt << " s auf " << poolThreads() << " Threads");
}

namespace
{

/// Die Lautheit des ganzen Tons (alle Choere, Gehaeuse, Bezug) bei einer Expression: 1 s gehalten, Momentary ueber
/// die letzten 0,4 s des Haltens — die Groesse des Befunds S188 (Lautheit ueber den Umfang des Instruments).
double tonLufs(const ReedPerformance& s, int note, double e)
{
    return lumi::measure::toneLoudness(s, note, e);
}

/// ZV12 a: die Klangfarbe einer Zunge oder des ganzen Tons bei einer Expression — Teiltoene 1 … 20 (Hann, 9600 Werte
/// ab 0,6 s, 1 s gehalten) einmal an der Sollfrequenz der Taste (wie die Messung S191) und einmal an der gemessenen
/// Tonhoehe der ersten Zunge (Nulldurchgaenge der Auslenkung im letzten halben Halten).
struct Klangfarbe
{
    double fSoll = 0.0, fIst = 0.0;
    double schwerSoll = 0.0, schwerIst = 0.0;  ///< Schwerpunkt der Teiltoene (Hz), gewichtet mit dem Betrag
    std::vector<double> dbIst;                 ///< Pegel der Teiltoene gegen den ersten (dB), an der gemessenen Tonhoehe
    double ampRuhe = 0.0;                      ///< halbe Spanne der Auslenkung / Ruheoeffnung
};

const Course& ersterChor(const ReedPerformance& s, int note)
{
    const bool bass = s.bassAb > 0 && note < s.bassAb;
    return (bass ? s.bassCourses : s.courses).front();
}

Klangfarbe klangfarbe(const ReedPerformance& s, int note, double e, bool ganzerTon)
{
    Klangfarbe k;
    const ReedOfCourse z = reedOfCourse(s, ersterChor(s, note), note);
    std::vector<double> aus, y;
    ReedMeasurement m;
    m.displacement = &y;
    computeOneReed(s, z.f0, z.note, ton(note, e, 1.0), aus, 57600, &m);
    // die Tonhoehe aus den aufsteigenden Nulldurchgaengen um die Mitte, 0,5 … 1 s
    double lo = 1e30, hi = -1e30;
    for (std::size_t i = 24000; i < 48000; ++i)
    {
        lo = std::min(lo, y[i]);
        hi = std::max(hi, y[i]);
    }
    const double mitte = 0.5 * (lo + hi);
    k.ampRuhe = 0.5 * (hi - lo) / reedAt(s, z.note).rest;
    double erster = -1.0, letzter = -1.0;
    int zahl = 0;
    for (std::size_t i = 24001; i < 48000; ++i)
    {
        const double u = y[i - 1] - mitte, v = y[i] - mitte;
        if (u < 0.0 && v >= 0.0)
        {
            const double t = (static_cast<double>(i - 1) + u / (u - v)) / 48000.0;
            if (zahl == 0) erster = t;
            letzter = t;
            ++zahl;
        }
    }
    k.fIst = zahl >= 3 ? (zahl - 1) / (letzter - erster) : 0.0;
    k.fSoll = z.hz;
    std::vector<float> t;
    if (ganzerTon)
        computeReedTone(s, ton(note, e, 1.0), t, 57600);
    else
        t.assign(aus.begin(), aus.end());
    const auto schwer = [&](double f, std::vector<double>* db) {
        double summe = 0.0, gewicht = 0.0, eins = 0.0;
        for (int h = 1; h <= 20 && h * f < 20000.0; ++h)
        {
            const double b = band(t, 28800, 9600, h * f);
            if (h == 1) eins = b;
            summe += h * f * b;
            gewicht += b;
            if (db != nullptr) db->push_back(20.0 * std::log10(std::max(b, 1e-30) / std::max(eins, 1e-30)));
        }
        return gewicht > 0.0 ? summe / gewicht : 0.0;
    };
    k.schwerSoll = schwer(k.fSoll, nullptr);
    k.schwerIst = k.fIst > 0.0 ? schwer(k.fIst, &k.dbIst) : 0.0;
    return k;
}

}  // namespace

TEST_CASE("InstrumentModels ZV12 Messfall freeReed: Klangfarbe ueber dem Druck (LUMIVIZ_ZV12_MESSUNG=<datei.md>)")
{
    const char* ziel = std::getenv("LUMIVIZ_ZV12_MESSUNG");
    if (ziel == nullptr || *ziel == '\0')
    {
        MESSAGE("LUMIVIZ_ZV12_MESSUNG=<datei.md> misst die Klangfarbe ueber dem Druck an Sollfrequenz und gemessener Tonhoehe");
        return;
    }
    std::ostringstream o;
    o << "# ZV12 a: Klangfarbe ueber dem Druck am Kern freeReed (S192)\n\n"
         "> test_InstrumentModelsZunge, `LUMIVIZ_ZV12_MESSUNG`. Schwerpunkt der Teiltoene 1–20 (Hann, 9600 Werte ab 0,6 s, 1 s "
         "gehalten), Staerke 1 gegen 0. **Soll:** an h · Sollfrequenz der Taste (wie S191); **Ist:** an h · gemessener Tonhoehe der "
         "ersten Zunge (Nulldurchgaenge der Auslenkung). Je Zunge = die erste Zunge allein; ganzer Ton = alle Choere und Gehaeuse.\n";
    for (const Preset& v : templates())
    {
        const ReedPerformance s = spielGestimmt(v.name);
        std::vector<int> noten;
        for (int n = s.noteMin; n <= s.noteMax; n += 4) noten.push_back(n);
        const double stufen[] = {0.0, 0.5, 1.0};
        std::vector<Klangfarbe> zunge(noten.size() * 3), ganz(noten.size() * 3);
        parallelJe(2 * zunge.size(), [&](std::size_t k) {
            const std::size_t i = k / 6, j = (k / 2) % 3;
            (k % 2 == 0 ? zunge : ganz)[i * 3 + j] = klangfarbe(s, noten[i], stufen[j], k % 2 == 1);
        });
        int hellerSoll[2] = {0, 0}, hellerIst[2] = {0, 0};
        o << "\n## " << s.name << "\n\n| Note | Cent pp / mf / ff gegen Soll | Zunge: ff/pp Soll | Ist | ganzer Ton: Soll | Ist | Amplitude/Ruhe pp / ff | "
             "Teiltoene 2/3/5/10 gegen 1 bei pp (dB) | bei ff |\n|---|---|---|---|---|---|---|---|---|\n";
        for (std::size_t i = 0; i < noten.size(); ++i)
        {
            const Klangfarbe& pp = zunge[i * 3];
            const Klangfarbe& mf = zunge[i * 3 + 1];
            const Klangfarbe& ff = zunge[i * 3 + 2];
            const double rz[2] = {ff.schwerSoll / pp.schwerSoll, ff.schwerIst / pp.schwerIst};
            const double rg[2] = {ganz[i * 3 + 2].schwerSoll / ganz[i * 3].schwerSoll, ganz[i * 3 + 2].schwerIst / ganz[i * 3].schwerIst};
            hellerSoll[0] += rz[0] > 1.0;
            hellerIst[0] += rz[1] > 1.0;
            hellerSoll[1] += rg[0] > 1.0;
            hellerIst[1] += rg[1] > 1.0;
            const auto db = [](const Klangfarbe& k, std::size_t h) { return h < k.dbIst.size() ? k.dbIst[h] : -999.0; };
            const auto cent = [](const Klangfarbe& k) { return k.fIst > 0.0 ? 1200.0 * std::log2(k.fIst / k.fSoll) : 0.0; };
            char z[400];
            std::snprintf(z, sizeof z, "| %d | %+.1f / %+.1f / %+.1f | %.2f | %.2f | %.2f | %.2f | %.2f / %.2f | %.0f / %.0f / %.0f / %.0f | %.0f / %.0f / %.0f / %.0f |\n",
                          noten[i], cent(pp), cent(mf), cent(ff), rz[0], rz[1], rg[0], rg[1], pp.ampRuhe, ff.ampRuhe, db(pp, 1), db(pp, 2), db(pp, 4),
                          db(pp, 9), db(ff, 1), db(ff, 2), db(ff, 4), db(ff, 9));
            o << z;
        }
        char zs[300];
        std::snprintf(zs, sizeof zs, "%s: heller bei ff — je Zunge Soll %d / Ist %d, ganzer Ton Soll %d / Ist %d von %zu", s.name.c_str(), hellerSoll[0],
                      hellerIst[0], hellerSoll[1], hellerIst[1], noten.size());
        o << "\n" << zs << "\n";
        MESSAGE(std::string(zs));
    }
    // die Ursache am Rest (Akkordeon E3–A3, Melodica F3–A3: mit mehr Wind kleinere Amplitude, dunkler): je Groesse der
    // Kanzelle, des Kanals und des Ventils mal 4 und mal 1/4, die erste Zunge allein, Staerke 0 gegen 1
    o << "\n## Ursache am Rest: Varianten an Akkordeon 45 / 49 / 53 / 57 (erste Zunge, Ist)\n\n| Variante | Note | ff/pp Schwerpunkt | "
         "Amplitude/Ruhe pp / ff | mittlere Lage/Ruhe pp / ff | Cent ff gegen mf |\n|---|---|---|---|---|---|\n";
    {
        const ReedPerformance basis = spielGestimmt("accordion");
        struct Variante
        {
            const char* name;
            Curve ReedPerformance::* feld;
            double faktor;
        };
        const Variante varianten[] = {{"wie gestimmt", nullptr, 1.0},
                                      {"Ventil x4", &ReedPerformance::valveAreaM2, 4.0},
                                      {"Ventil x1/4", &ReedPerformance::valveAreaM2, 0.25},
                                      {"Kanzelle x4", &ReedPerformance::reedChamberM3, 4.0},
                                      {"Kanzelle x1/4", &ReedPerformance::reedChamberM3, 0.25},
                                      {"Kanal-Laenge x4", &ReedPerformance::channelLengthM, 4.0},
                                      {"Kanal-Laenge x1/4", &ReedPerformance::channelLengthM, 0.25},
                                      {"Daempfung x4", &ReedPerformance::zeta, 4.0},
                                      {"Ruheoeffnung x2", &ReedPerformance::restM, 2.0}};
        const int noten[] = {45, 49, 53, 57};
        constexpr std::size_t kV = std::size(varianten), kN = std::size(noten);
        std::vector<Klangfarbe> r(kV * kN * 3);
        std::vector<double> lage(kV * kN * 3);
        parallelJe(r.size(), [&](std::size_t k) {
            const std::size_t vi = k / (kN * 3), ni = (k / 3) % kN, ei = k % 3;
            ReedPerformance s = basis;
            if (varianten[vi].feld != nullptr)
                for (NoteValue& p : (s.*varianten[vi].feld).points) p.value *= varianten[vi].faktor;
            r[k] = klangfarbe(s, noten[ni], ei * 0.5, false);
            // die mittlere Lage der Zunge (gegen die Ruheoeffnung; negativ = zum Schlitz hin)
            const ReedOfCourse z = reedOfCourse(s, ersterChor(s, noten[ni]), noten[ni]);
            std::vector<double> aus, y;
            ReedMeasurement m;
            m.displacement = &y;
            computeOneReed(s, z.f0, z.note, ton(noten[ni], ei * 0.5, 1.0), aus, 57600, &m);
            double summe = 0.0;
            for (std::size_t i = 24000; i < 48000; ++i) summe += y[i];
            lage[k] = summe / 24000.0 / reedAt(s, z.note).rest;
        });
        for (std::size_t vi = 0; vi < kV; ++vi)
            for (std::size_t ni = 0; ni < kN; ++ni)
            {
                const std::size_t k = (vi * kN + ni) * 3;
                char z[300];
                std::snprintf(z, sizeof z, "| %s | %d | %.2f | %.2f / %.2f | %+.2f / %+.2f | %+.1f |\n", varianten[vi].name, noten[ni],
                              r[k + 2].schwerIst / r[k].schwerIst, r[k].ampRuhe, r[k + 2].ampRuhe, lage[k], lage[k + 2],
                              r[k + 2].fIst > 0.0 && r[k + 1].fIst > 0.0 ? 1200.0 * std::log2(r[k + 2].fIst / r[k + 1].fIst) : 0.0);
                o << z;
            }
    }
    std::ofstream f(ziel, std::ios::binary);
    f << o.str();
    CHECK(f.good());
    MESSAGE("geschrieben: " << std::string(ziel));
}

TEST_CASE("InstrumentModels 34j-6 Messfall freeReed: die Zielgroessen von 34j-5 am Kern (LUMIVIZ_34J_MESSUNG=<datei.md>)")
{
    const char* ziel = std::getenv("LUMIVIZ_34J_MESSUNG");
    if (ziel == nullptr || std::string(ziel).empty())
    {
        MESSAGE("LUMIVIZ_34J_MESSUNG=<datei.md> misst je Instrument und Taste die Zielgroessen von 34j-5 am gestimmten Kern");
        return;
    }
    std::ostringstream o;
    o << "# 34j-6 Messung am Kern freeReed (Rechenfassung 2)\n\n"
         "> test_InstrumentModelsZunge, `LUMIVIZ_34J_MESSUNG`. Je Zunge die Messkette des Pruefstands S190 (1 s gehalten, Tonhoehe aus den "
         "Nulldurchgaengen der Auslenkung, Lautheit mit AudioCore ueber die letzten 0,4 s, Einschwingen bis −5 dB der Endhuelle); gestimmt "
         "aus `werte/zunge_ic.txt`. Dazu die Lautheit des ganzen Tons (alle Choere, Gehaeuse) ueber den Umfang und der Bend ueber das "
         "Ventil.\n";
    for (const Preset& v : templates())
    {
        const ReedPerformance s = spielGestimmt(v.name);
        const lumi::measure::ReedWindRange w = lumi::measure::measureWindRange(s);
        const double druck[3] = {s.windMinPa, windCenter(s), s.windMaxPa};
        char kopf[256];
        std::snprintf(kopf, sizeof kopf, "\n## %s — Wind %.0f / %.0f / %.0f Pa, Noten %d–%d\n\n", s.name.c_str(), druck[0], druck[1], druck[2], s.noteMin,
                      s.noteMax);
        o << kopf << "| Note | f0/f ct | min: ct | LUFS | ein ms | A/L % | Mitte: ct | LUFS | ein ms | A/L % | max: ct | LUFS | ein ms | A/L % |\n"
                     "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        int ok[3] = {0, 0, 0};
        double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9}, cent[3] = {0, 0, 0}, einLo = 1e9, einHi = 0, dynLo = 1e9, dynHi = -1e9;
        double steigLo = 1e9, steigHi = -1e9;
        for (std::size_t i = 0; i < w.notes.size(); ++i)
        {
            const int n = w.notes[i];
            const lumi::measure::ReedKey* m[3] = {&w.min[i], &w.center[i], &w.max[i]};
            char z[512];
            std::snprintf(z, sizeof z, "| %d | %+.1f |", n, 1200.0 * std::log2(valueAtNote(s.naturalFrequencyPerNote, n, Scale::Logarithmic) / hzVon(n)));
            o << z;
            bool alle = true;
            for (int j = 0; j < 3; ++j)
            {
                const double c = centVon(m[j]->hz, n);
                std::snprintf(z, sizeof z, " %s%+.1f | %.1f | %.0f | %.1f |", m[j]->speaks ? "" : (m[j]->isGrowing ? "~" : "x"), c, m[j]->lufs,
                              1e3 * m[j]->speakS, 100.0 * m[j]->ampPerLength);
                o << z;
                if (m[j]->speaks)
                {
                    ++ok[j];
                    lo[j] = std::min(lo[j], m[j]->lufs);
                    hi[j] = std::max(hi[j], m[j]->lufs);
                    cent[j] = std::max(cent[j], std::abs(c));
                }
                else
                    alle = false;
            }
            o << "\n";
            if (alle)
            {
                dynLo = std::min(dynLo, m[2]->lufs - m[0]->lufs);
                dynHi = std::max(dynHi, m[2]->lufs - m[0]->lufs);
                einLo = std::min(einLo, m[1]->speakS);
                einHi = std::max(einHi, m[1]->speakS);
                const double steig = 1200.0 * std::log2(m[2]->hz / m[0]->hz) / (1e-3 * (druck[2] - druck[0]));
                steigLo = std::min(steigLo, steig);
                steigHi = std::max(steigHi, steig);
            }
        }
        char zz[640];
        std::snprintf(zz, sizeof zz,
                      "\n**ZIEL %s:** spricht min/mitte/max %d/%d/%d von %zu | Lautheit ueber den Umfang %.1f / %.1f / %.1f LU | groesste "
                      "Abweichung %.1f / %.1f / %.1f ct | Dynamik %.1f … %.1f LU | Einschwingen Mitte %.0f … %.0f ms | Tonhoehe ueber Druck "
                      "%.1f … %.1f ct/kPa\n",
                      s.name.c_str(), ok[0], ok[1], ok[2], w.notes.size(), hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2], cent[0], cent[1], cent[2],
                      dynLo, dynHi, 1e3 * einLo, 1e3 * einHi, steigLo, steigHi);
        o << zz;
        MESSAGE(zz);
        // die Lautheit des ganzen Tons ueber den Umfang (Befund S188), jede Taste
        const int anzahl = s.noteMax - s.noteMin + 1;
        std::vector<double> l(static_cast<std::size_t>(3 * anzahl));
        parallelJe(l.size(), [&](std::size_t k) { l[k] = tonLufs(s, s.noteMin + static_cast<int>(k / 3), 0.5 * static_cast<double>(k % 3)); });
        double tlo[3] = {1e9, 1e9, 1e9}, thi[3] = {-1e9, -1e9, -1e9};
        int still = 0;
        for (std::size_t k = 0; k < l.size(); ++k)
        {
            if (l[k] <= lumi::audio::kLufsSilence + 1.0)
            {
                ++still;
                continue;
            }
            tlo[k % 3] = std::min(tlo[k % 3], l[k]);
            thi[k % 3] = std::max(thi[k % 3], l[k]);
        }
        std::snprintf(zz, sizeof zz, "**Ton %s** (alle Choere, Gehaeuse, Bezug): Lautheit ueber den Umfang bei Expression 0 / 0,5 / 1: %.1f / %.1f / %.1f LU, "
                      "%d still\n",
                      s.name.c_str(), thi[0] - tlo[0], thi[1] - tlo[1], thi[2] - tlo[2], still);
        o << zz;
        MESSAGE(zz);
    }
    // der Bend ueber das Ventil (S190 §7): am mittleren Druck, gestimmt mit offenem Ventil; Cent gegen offen, dB gegen offen
    const std::vector<double> faktor = {1.0, 0.7, 0.5, 0.35, 0.25, 0.18, 0.12};
    for (const char* name : {"accordion", "melodica"})
    {
        const ReedPerformance s = spielGestimmt(name);
        o << "\n## Bend " << s.name << " — Ventilflaeche mal Faktor am mittleren Druck; je Feld Cent / dB gegen offen (x = spricht nicht)\n\n| Note |";
        for (const double f : faktor) o << " " << f << " |";
        o << "\n|---|";
        for (std::size_t i = 0; i < faktor.size(); ++i) o << "---|";
        o << "\n";
        const int von = std::max(s.noteMin, s.bassAb > 0 ? s.bassAb : s.noteMin);
        std::vector<int> noten;
        for (int n = von; n <= s.noteMax; ++n) noten.push_back(n);
        std::vector<lumi::measure::ReedKey> m(noten.size() * faktor.size());
        parallelJe(m.size(), [&](std::size_t k) {
            const int n = noten[k / faktor.size()];
            m[k] = lumi::measure::measureReedKey(s, valueAtNote(s.naturalFrequencyPerNote, n, Scale::Logarithmic), n, windCenter(s), faktor[k % faktor.size()]);
        });
        int nichtMonoton = 0;
        for (std::size_t i = 0; i < noten.size(); ++i)
        {
            const lumi::measure::ReedKey& offen = m[i * faktor.size()];
            o << "| " << noten[i] << " |";
            double vorher = 1e9;
            for (std::size_t j = 0; j < faktor.size(); ++j)
            {
                const lumi::measure::ReedKey& x = m[i * faktor.size() + j];
                const double c = x.hz > 0.0 && offen.hz > 0.0 ? 1200.0 * std::log2(x.hz / offen.hz) : 0.0;
                char z[64];
                std::snprintf(z, sizeof z, " %s%+.0f / %+.1f |", x.speaks ? "" : "x", c, x.lufs - offen.lufs);
                o << z;
                if (x.speaks)
                {
                    if (c > vorher + 0.5) ++nichtMonoton;
                    vorher = c;
                }
            }
            o << "\n";
        }
        o << "\nnicht monoton (ein kleineres Ventil hoeher als das groessere, ueber 0,5 Cent): " << nichtMonoton << "\n";
        MESSAGE(s.name << ": Bend nicht monoton an " << nichtMonoton << " Stellen");

        // Wie genau trifft eine Ablage der Kurve Oeffnung → Cent den Bend? Wahrheit: Raster 2^(−1/8) bis zur Grenze,
        // die Grenze (letzte Oeffnung, die anspricht) auf 1 % genau eingegabelt. Abgelegt: (1; 0), die Rasterpunkte
        // ueber der Grenze und die Grenze selbst; dazwischen linear in ln(Oeffnung).
        struct Ablage
        {
            const char* name;
            std::vector<double> raster;
        };
        std::vector<Ablage> ablagen = {{"0,7 / 0,5 / 0,35 und Grenze", {0.7, 0.5, 0.35}}, {"2^(-1/4) und Grenze", {}}, {"nur Grenze", {}}};
        for (int k = 1; k <= 12; ++k) ablagen[1].raster.push_back(std::exp2(-k / 4.0));
        std::vector<double> groesster(ablagen.size(), 0.0), grenzeCent(noten.size(), 0.0), grenzeOeffnung(noten.size(), 1.0);
        std::vector<std::vector<double>> fehler(noten.size(), std::vector<double>(ablagen.size(), 0.0));
        parallelJe(noten.size(), [&](std::size_t i) {
            const int n = noten[i];
            const double f0 = valueAtNote(s.naturalFrequencyPerNote, n, Scale::Logarithmic);
            const auto miss = [&](double f) { return lumi::measure::measureReedKey(s, f0, n, windCenter(s), f); };
            const double offenHz = miss(1.0).hz;
            std::vector<std::pair<double, double>> wahr = {{1.0, 0.0}};
            double letzte = 1.0, erste = 0.0;
            for (int k = 1; k <= 32; ++k)
            {
                const double f = std::exp2(-k / 8.0);
                const lumi::measure::ReedKey x = miss(f);
                if (!x.speaks)
                {
                    erste = f;
                    break;
                }
                wahr.emplace_back(f, 1200.0 * std::log2(x.hz / offenHz));
                letzte = f;
            }
            double gutF = letzte, gutC = wahr.back().second;
            for (int r = 0; r < 12 && erste > 0.0 && gutF / erste > 1.01; ++r)
            {
                const double mitte = std::sqrt(gutF * erste);
                const lumi::measure::ReedKey x = miss(mitte);
                if (x.speaks)
                {
                    gutF = mitte;
                    gutC = 1200.0 * std::log2(x.hz / offenHz);
                }
                else
                    erste = mitte;
            }
            grenzeOeffnung[i] = gutF;
            grenzeCent[i] = gutC;
            for (std::size_t a = 0; a < ablagen.size(); ++a)
            {
                std::vector<std::pair<double, double>> p = {{1.0, 0.0}};
                for (const double f : ablagen[a].raster)
                    if (f > gutF)
                    {
                        const auto it = std::find_if(wahr.begin(), wahr.end(), [&](const auto& w) { return std::abs(w.first / f - 1.0) < 1e-9; });
                        p.emplace_back(f, it != wahr.end() ? it->second : 1200.0 * std::log2(miss(f).hz / offenHz));
                    }
                p.emplace_back(gutF, gutC);
                for (const auto& [f, c] : wahr)
                {
                    std::size_t j = 1;
                    while (j + 1 < p.size() && p[j].first > f) ++j;
                    const double u = (std::log(f) - std::log(p[j - 1].first)) / (std::log(p[j].first) - std::log(p[j - 1].first));
                    fehler[i][a] = std::max(fehler[i][a], std::abs(p[j - 1].second + u * (p[j].second - p[j - 1].second) - c));
                }
            }
        });
        o << "\n### Ablage der Kurve Oeffnung → Cent: groesster Fehler gegen das Raster 2^(-1/8) (Cent)\n\n| Note | Grenze Oeffnung | Grenze Cent |";
        for (const Ablage& a : ablagen) o << " " << a.name << " |";
        o << "\n|---|---|---|---|---|---|\n";
        for (std::size_t i = 0; i < noten.size(); ++i)
        {
            char z[200];
            std::snprintf(z, sizeof z, "| %d | %.3f | %+.1f | %.2f | %.2f | %.2f |\n", noten[i], grenzeOeffnung[i], grenzeCent[i], fehler[i][0], fehler[i][1],
                          fehler[i][2]);
            o << z;
            for (std::size_t a = 0; a < ablagen.size(); ++a) groesster[a] = std::max(groesster[a], fehler[i][a]);
        }
        o << "\ngroesster Fehler:";
        for (std::size_t a = 0; a < ablagen.size(); ++a) o << " " << ablagen[a].name << " " << groesster[a] << " ct;";
        o << "\n";
        MESSAGE(s.name << ": Fehler der Ablage " << groesster[0] << " / " << groesster[1] << " / " << groesster[2] << " Cent");
    }
    // 34j-7: der Pegel ueber der Staerke (Stufe → Staerke, SK4 a, TM1 a) und der Ausklang nach dem Wind (Nachklang)
    o << "\n## 34j-7 Pegel ueber der Staerke — ganzer Ton, Lautheit gegen Staerke 1 (LU), jede vierte Taste\n";
    for (const Preset& v : templates())
    {
        const ReedPerformance s = spielGestimmt(v.name);
        std::vector<int> noten;
        for (int n = s.noteMin; n <= s.noteMax; n += 4) noten.push_back(n);
        constexpr int kStufen = 11;
        std::vector<double> l(noten.size() * kStufen);
        parallelJe(l.size(), [&](std::size_t k) { l[k] = tonLufs(s, noten[k / kStufen], static_cast<double>(k % kStufen) / 10.0); });
        std::vector<double> mittel(kStufen, 0.0), lo(kStufen, 1e9), hi(kStufen, -1e9);
        for (std::size_t i = 0; i < noten.size(); ++i)
            for (int j = 0; j < kStufen; ++j)
            {
                const double d = l[i * kStufen + j] - l[i * kStufen + kStufen - 1];
                mittel[j] += d / static_cast<double>(noten.size());
                lo[j] = std::min(lo[j], d);
                hi[j] = std::max(hi[j], d);
            }
        const double dyn = -mittel[0];
        double abweichung = 0.0;
        for (int j = 0; j < kStufen; ++j) abweichung = std::max(abweichung, std::abs(mittel[j] + dyn * (1.0 - j / 10.0)));
        o << "\n### " << s.name << "\n\n| Staerke | Mittel | von | bis |\n|---|---|---|---|\n";
        for (int j = 0; j < kStufen; ++j)
        {
            char z[120];
            std::snprintf(z, sizeof z, "| %.1f | %+.1f | %+.1f | %+.1f |\n", j / 10.0, mittel[j], lo[j], hi[j]);
            o << z;
        }
        // die Stufe, an der die gemessene Kurve den Pegel trifft, gegen die Gerade s = 1 + Stufe/Dynamik
        o << "\nDynamik (Staerke 0 → 1) " << dyn << " LU; groesste Abweichung der Kurve von der Geraden " << abweichung << " LU\n\n| Stufe | Staerke aus der Kurve | aus der Geraden |\n|---|---|---|\n";
        for (const double stufe : {-3.0, -6.0, -12.0, -20.0, -30.0})
        {
            double sk = 0.0;
            for (int j = kStufen - 1; j > 0; --j)
                if (mittel[j - 1] <= stufe && stufe <= mittel[j])
                {
                    sk = (j - 1 + (stufe - mittel[j - 1]) / (mittel[j] - mittel[j - 1])) / 10.0;
                    break;
                }
            char z[120];
            std::snprintf(z, sizeof z, "| %.0f | %.3f | %.3f |\n", stufe, sk, std::max(0.0, 1.0 + stufe / dyn));
            o << z;
        }
        MESSAGE(s.name << ": Dynamik " << dyn << " LU, Abweichung von der Geraden " << abweichung << " LU");
    }
    // Drei Abbildungen Stufe → Staerke gegen das Ziel „eine Note bei −x dB klingt x LU leiser, hoechstens bis zur
    // Dynamik der Taste“, am Ton nachgemessen: a je Taste an ihrer Kurve (seit S192 die gestimmten Kurven `staerkeBei`,
    // ZV10 a; S191 aus dem Raster 0,05 abgelesen), b an der mittleren Kurve des Instruments, c die Gerade
    // s = 1 + Stufe/Dynamik
    o << "\n## 34j-7 Stufe → Staerke: Fehler gegen das Ziel (LU), am Ton nachgemessen, jede zweite Taste\n\n"
         "| Instrument | a gestimmt je Taste (ZV10 a) | b mittlere Kurve | c Gerade |\n|---|---|---|---|\n";
    for (const Preset& v : templates())
    {
        const ReedPerformance s = spielGestimmt(v.name);
        std::vector<int> noten;
        for (int n = s.noteMin; n <= s.noteMax; n += 2) noten.push_back(n);
        constexpr int kRaster = 21;  // Staerke 0, 0,05 … 1
        std::vector<double> kurve(noten.size() * kRaster);
        parallelJe(kurve.size(), [&](std::size_t k) { kurve[k] = tonLufs(s, noten[k / kRaster], static_cast<double>(k % kRaster) / 20.0); });
        // relativ zu Staerke 1; die Staerke zu einem Pegel: von oben die erste Stelle, an der die Kurve ihn erreicht
        const auto staerkeFuer = [](const std::vector<double>& l, double ziel) {
            if (ziel >= 0.0) return 1.0;
            for (int j = kRaster - 1; j > 0; --j)
                if (l[static_cast<std::size_t>(j - 1)] <= ziel && ziel <= l[static_cast<std::size_t>(j)])
                {
                    const double u = (ziel - l[static_cast<std::size_t>(j - 1)]) / (l[static_cast<std::size_t>(j)] - l[static_cast<std::size_t>(j - 1)]);
                    return (j - 1 + u) / 20.0;
                }
            return 0.0;
        };
        std::vector<std::vector<double>> rel(noten.size(), std::vector<double>(kRaster));
        std::vector<double> mittel(kRaster, 0.0);
        for (std::size_t i = 0; i < noten.size(); ++i)
            for (int j = 0; j < kRaster; ++j)
            {
                rel[i][static_cast<std::size_t>(j)] = kurve[i * kRaster + j] - kurve[i * kRaster + kRaster - 1];
                mittel[static_cast<std::size_t>(j)] += rel[i][static_cast<std::size_t>(j)] / static_cast<double>(noten.size());
            }
        const double dyn = -mittel[0];
        const std::vector<double> stufen = {-1.0, -3.0, -5.0, -7.0, -11.0, -15.0, -19.0};
        std::vector<double> soll(noten.size() * stufen.size()), sk[3];
        for (auto& x : sk) x.resize(soll.size());
        for (std::size_t i = 0; i < noten.size(); ++i)
            for (std::size_t j = 0; j < stufen.size(); ++j)
            {
                const double st = stufen[j];
                const std::size_t k = i * stufen.size() + j;
                soll[k] = std::max(st, rel[i].front());
                // a: die gestimmten Kurven je Taste (Stufen −2 … −20 dB, dazwischen linear)
                sk[0][k] = strengthAt(s, noten[i], st);
                sk[1][k] = staerkeFuer(mittel, st);
                sk[2][k] = std::max(0.0, 1.0 + st / dyn);
            }
        std::vector<double> ist(3 * soll.size());
        parallelJe(ist.size(), [&](std::size_t k) {
            const std::size_t a = k / soll.size(), m = k % soll.size();
            const std::size_t i = m / stufen.size();
            ist[k] = tonLufs(s, noten[i], sk[a][m]) - kurve[i * kRaster + kRaster - 1];
        });
        double fehler[3] = {0, 0, 0};
        for (std::size_t k = 0; k < ist.size(); ++k) fehler[k / soll.size()] = std::max(fehler[k / soll.size()], std::abs(ist[k] - soll[k % soll.size()]));
        char z[200];
        std::snprintf(z, sizeof z, "| %s | %.2f | %.2f | %.2f |\n", s.name.c_str(), fehler[0], fehler[1], fehler[2]);
        o << z;
        MESSAGE(s.name << ": Stufe → Staerke, groesster Fehler a " << fehler[0] << " / b " << fehler[1] << " / c " << fehler[2] << " LU");
    }
    // die Helligkeit ueber der Staerke: Schwerpunkt der ersten zwanzig Teiltoene bei Staerke 0 und 1 (ganzer Ton) — seit
    // ZV14 a (S192) an der gemessenen Tonhoehe (`klangfarbe`), S191 an der Sollfrequenz (Messfehler, ZV12 a)
    o << "\n## 34j-7 Helligkeit ueber der Staerke — Schwerpunkt der Teiltoene 1–20 an der gemessenen Tonhoehe, Staerke 1 gegen 0\n\n"
         "| Instrument | Verhaeltnis min … max | Tasten heller |\n|---|---|---|\n";
    for (const Preset& v : templates())
    {
        const ReedPerformance s = spielGestimmt(v.name);
        std::vector<int> noten;
        for (int n = s.noteMin; n <= s.noteMax; n += 4) noten.push_back(n);
        std::vector<double> sp(2 * noten.size());
        parallelJe(sp.size(), [&](std::size_t k) { sp[k] = klangfarbe(s, noten[k / 2], k % 2 == 0 ? 0.0 : 1.0, true).schwerIst; });
        double lo = 1e9, hi = 0.0;
        int heller = 0;
        for (std::size_t i = 0; i < noten.size(); ++i)
        {
            const double r = sp[2 * i + 1] / sp[2 * i];
            lo = std::min(lo, r);
            hi = std::max(hi, r);
            heller += r > 1.0 ? 1 : 0;
        }
        char z[200];
        std::snprintf(z, sizeof z, "| %s | %.2f … %.2f | %d von %zu |\n", s.name.c_str(), lo, hi, heller, noten.size());
        o << z;
        MESSAGE(s.name << ": Schwerpunkt ff/pp " << lo << " … " << hi << ", heller an " << heller << " von " << noten.size());
    }
    o << "\n## 34j-7 Ausklang nach dem Wind — bis −60 dB des gehaltenen Tons (Expression 0,5, ganzer Ton), gegen 6,9 / (ζ·ω₀)\n\n"
         "| Instrument | gemessen min … max (ms) | Formel min … max (ms) | ueber 1 s |\n|---|---|---|---|\n";
    for (const Preset& v : templates())
    {
        const ReedPerformance s = spielGestimmt(v.name);
        const int anzahl = s.noteMax - s.noteMin + 1;
        std::vector<double> gemessen(static_cast<std::size_t>(anzahl)), formel(static_cast<std::size_t>(anzahl));
        std::vector<double> beiPp(static_cast<std::size_t>(anzahl)), beiFf(static_cast<std::size_t>(anzahl));
        const auto ausklang = [&](int n, double e) {
            std::vector<float> t;
            computeReedTone(s, ton(n, e, 0.5), t, 48000 * 21 / 2);
            const std::size_t block = 240;
            double ref = 0.0;
            for (std::size_t k = 19200; k < 24000; ++k) ref += double(t[k]) * double(t[k]);
            ref /= 4800.0;
            std::size_t letzter = 24000;
            for (std::size_t k = 24000; k + block <= t.size(); k += block)
            {
                double x = 0.0;
                for (std::size_t j = 0; j < block; ++j) x += double(t[k + j]) * double(t[k + j]);
                if (x / block > ref * 1e-6) letzter = k + block;
            }
            return 1e3 * static_cast<double>(letzter - 24000) / 48000.0;
        };
        parallelJe(gemessen.size(), [&](std::size_t i) {
            const int n = s.noteMin + static_cast<int>(i);
            beiPp[i] = ausklang(n, 0.0);
            beiFf[i] = ausklang(n, 1.0);
            std::vector<float> t;
            computeReedTone(s, ton(n, 0.5, 0.5), t, 48000 * 21 / 2);
            const std::size_t block = 240;
            double ref = 0.0;
            for (std::size_t k = 19200; k < 24000; ++k) ref += double(t[k]) * double(t[k]);
            ref /= 4800.0;
            std::size_t letzter = 24000;
            for (std::size_t k = 24000; k + block <= t.size(); k += block)
            {
                double e = 0.0;
                for (std::size_t j = 0; j < block; ++j) e += double(t[k + j]) * double(t[k + j]);
                if (e / block > ref * 1e-6) letzter = k + block;
            }
            gemessen[i] = 1e3 * static_cast<double>(letzter - 24000) / 48000.0;
            const double f0 = valueAtNote(s.naturalFrequencyPerNote, n, Scale::Logarithmic);
            formel[i] = 1e3 * 6.9078 / (reedAt(s, n).zeta * 2.0 * kPi * f0);
        });
        int ueber = 0;
        for (const double g : gemessen) ueber += g > 1000.0 ? 1 : 0;
        char z[200];
        std::snprintf(z, sizeof z, "| %s | %.0f … %.0f | %.0f … %.0f | %d von %d |\n", s.name.c_str(), *std::min_element(gemessen.begin(), gemessen.end()),
                      *std::max_element(gemessen.begin(), gemessen.end()), *std::min_element(formel.begin(), formel.end()),
                      *std::max_element(formel.begin(), formel.end()), ueber, anzahl);
        o << z;
        MESSAGE(z);
        double vonPp = 1e9, bisPp = 0.0, vonFf = 1e9, bisFf = 0.0, anteilLo = 1e9, anteilHi = 0.0;
        for (std::size_t i = 0; i < gemessen.size(); ++i)
        {
            vonPp = std::min(vonPp, beiPp[i] / gemessen[i]);
            bisPp = std::max(bisPp, beiPp[i] / gemessen[i]);
            vonFf = std::min(vonFf, beiFf[i] / gemessen[i]);
            bisFf = std::max(bisFf, beiFf[i] / gemessen[i]);
            anteilLo = std::min(anteilLo, gemessen[i] / formel[i]);
            anteilHi = std::max(anteilHi, gemessen[i] / formel[i]);
        }
        char zz0[240];
        std::snprintf(zz0, sizeof zz0, "%s: Ausklang bei Expression 0 / 1 gegen 0,5: %.2f … %.2f / %.2f … %.2f; gemessen gegen die Formel %.2f … %.2f",
                      s.name.c_str(), vonPp, bisPp, vonFf, bisFf, anteilLo, anteilHi);
        o << "\n" << zz0 << "\n";
        MESSAGE(zz0);
        // ZV11 a (S192): der gestimmte Ausklang (bei Expression 0, 1 s gehalten) gegen den gemessenen in der Mitte
        double gLo = 1e9, gHi = 0.0, rLo = 1e9, rHi = 0.0;
        for (std::size_t i = 0; i < gemessen.size(); ++i)
        {
            const double g = 1e3 * tailAt(s, s.noteMin + static_cast<int>(i));
            gLo = std::min(gLo, g);
            gHi = std::max(gHi, g);
            rLo = std::min(rLo, g / gemessen[i]);
            rHi = std::max(rHi, g / gemessen[i]);
        }
        char zz1[240];
        std::snprintf(zz1, sizeof zz1, "%s: releaseTime %.0f … %.0f ms, gegen die Mitte %.2f … %.2f", s.name.c_str(), gLo, gHi, rLo, rHi);
        o << "\n" << zz1 << "\n";
        MESSAGE(zz1);
        o << "\n<details><summary>je Taste (" << s.name << ")</summary>\n\n| Note | gemessen ms | Expression 0 | Expression 1 | Formel ms |\n|---|---|---|---|---|\n";
        for (int i = 0; i < anzahl; i += 3)
        {
            const auto k = static_cast<std::size_t>(i);
            char zz[120];
            std::snprintf(zz, sizeof zz, "| %d | %.0f | %.0f | %.0f | %.0f |\n", s.noteMin + i, gemessen[k], beiPp[k], beiFf[k], formel[k]);
            o << zz;
        }
        o << "\n</details>\n";
    }
    // ZV13 a (S192): der Ausklang haengt auch an der Haltedauer — je Haltedauer und Staerke in drei Lesarten gegen den
    // gestimmten `releaseTime` (seit ZV13 a die Huelle der Lesart Spitze ueber diese Haltedauern und Staerken), jede zweite
    // Taste; die Lesart Spitze ist `messeNachklang`, die beiden anderen rechnet der Messfall selbst
    o << "\n## 34j-7 Ausklang ueber Haltedauer und Staerke gegen releaseTime (S192, ZV13 a), jede zweite Taste\n\n"
         "Je Lesart: Tasten laenger als releaseTime / groesstes Verhaeltnis / groesster Ueberschuss in ms. Eigener Bezug: −60 dB unter\n"
         "dem gehaltenen Ton dieser Note (letzte 0,1 s des Haltens). Fester Bezug: −60 dB unter dem eingeschwungenen Ton derselben\n"
         "Staerke (1 s gehalten). Spitze: −60 dB unter dem lautesten 5-ms-Block der Note selbst (auch nach dem Wind).\n\n"
         "| Instrument | gehalten s | Staerke | eigener Bezug | fester Bezug | Spitze |\n|---|---|---|---|---|---|\n";
    for (const Preset& v : templates())
    {
        ReedPerformance s = spielGestimmt(v.name);
        s.outputReference = 1.0;  // wie der Stimmer
        std::vector<int> noten;
        for (int n = s.noteMin; n <= s.noteMax; n += 2) noten.push_back(n);
        const double halten[] = {0.1, 0.25, 0.5, 1.0, 2.0, 4.0};
        const double staerke[] = {0.0, 0.5, 1.0};
        constexpr std::size_t kH = std::size(halten), kS = std::size(staerke);
        // je Ton zwei Lesarten: −60 dB unter dem eigenen gehaltenen Ton (messeNachklang) und unter dem eingeschwungenen
        // Ton derselben Staerke (1 s gehalten, fester Bezug) — dieselben 5-ms-Bloecke
        std::vector<double> r(noten.size() * kH * kS), fest(noten.size() * kH * kS), spitze(noten.size() * kH * kS);
        std::vector<double> bezugJe(noten.size() * kS);
        const auto energieAmEnde = [](const std::vector<float>& t, std::size_t ende) {
            const std::size_t von = ende - std::min<std::size_t>(4800, ende);
            double x = 0.0;
            for (std::size_t i = von; i < ende; ++i) x += double(t[i]) * double(t[i]);
            return x / static_cast<double>(ende - von);
        };
        parallelJe(bezugJe.size(), [&](std::size_t k) {
            std::vector<float> t;
            computeReedTone(s, ton(noten[k / kS], staerke[k % kS], 1.0), t, 57600);
            bezugJe[k] = energieAmEnde(t, 48000);
        });
        parallelJe(r.size(), [&](std::size_t k) {
            const std::size_t i = k / (kH * kS), h = (k / kS) % kH, e = k % kS;
            spitze[k] = lumi::measure::measureTail(s, noten[i], halten[h], staerke[e]);  // ZV13 a
            std::vector<float> t;
            const auto ende = static_cast<std::size_t>(std::llround(halten[h] * 48000.0));
            computeReedTone(s, ton(noten[i], staerke[e], halten[h]), t, static_cast<std::int64_t>(ende + 48000 * 16));
            std::vector<double> bloecke;
            for (std::size_t b = 0; b + 240 <= t.size(); b += 240)
            {
                double x = 0.0;
                for (std::size_t j = 0; j < 240; ++j) x += double(t[b + j]) * double(t[b + j]);
                bloecke.push_back(x / 240.0);
            }
            const double eigen = energieAmEnde(t, ende);
            std::size_t letzter = ende, letzterEigen = ende;
            for (std::size_t b = ende / 240; b < bloecke.size(); ++b)
            {
                if (bloecke[b] > bezugJe[i * kS + e] * 1e-6) letzter = (b + 1) * 240;
                if (bloecke[b] > eigen * 1e-6) letzterEigen = (b + 1) * 240;
            }
            fest[k] = static_cast<double>(letzter - ende) / 48000.0;
            r[k] = static_cast<double>(letzterEigen - ende) / 48000.0;
        });
        double maxJe[3] = {0.0, 0.0, 0.0};
        for (std::size_t h = 0; h < kH; ++h)
            for (std::size_t e = 0; e < kS; ++e)
            {
                int laenger[3] = {0, 0, 0};
                double verh[3] = {0.0, 0.0, 0.0}, ueber[3] = {0.0, 0.0, 0.0};
                for (std::size_t i = 0; i < noten.size(); ++i)
                {
                    const std::size_t k = (i * kH + h) * kS + e;
                    const double g = tailAt(s, noten[i]);
                    const double x[3] = {r[k], fest[k], spitze[k]};
                    for (int a = 0; a < 3; ++a)
                    {
                        laenger[a] += x[a] > g + 1e-9 ? 1 : 0;
                        verh[a] = std::max(verh[a], x[a] / g);
                        ueber[a] = std::max(ueber[a], 1e3 * (x[a] - g));
                    }
                }
                for (int a = 0; a < 3; ++a) maxJe[a] = std::max(maxJe[a], verh[a]);
                char z[320];
                std::snprintf(z, sizeof z, "| %s | %.2f | %.1f | %d / %.2f / %+.0f | %d / %.2f / %+.0f | %d / %.2f / %+.0f |\n", s.name.c_str(), halten[h],
                              staerke[e], laenger[0], verh[0], ueber[0], laenger[1], verh[1], ueber[1], laenger[2], verh[2], ueber[2]);
                o << z;
            }
        // je Taste der laengste Ausklang ueber alle Haltedauern und Staerken (Lesart Spitze) gegen releaseTime
        double extraRechnung = 0.0, gestimmtSumme = 0.0, formelSumme = 0.0;
        int formelZuKurz = 0;
        for (std::size_t i = 0; i < noten.size(); ++i)
        {
            double m = 0.0;
            for (std::size_t k = i * kH * kS; k < (i + 1) * kH * kS; ++k) m = std::max(m, spitze[k]);
            extraRechnung += m;
            gestimmtSumme += tailAt(s, noten[i]);
            const double f0 = valueAtNote(s.naturalFrequencyPerNote, noten[i], Scale::Logarithmic);
            const double formel = 6.9078 / (reedAt(s, noten[i]).zeta * 2.0 * kPi * f0);
            formelSumme += formel;
            formelZuKurz += formel < m ? 1 : 0;
        }
        char zs[320];
        std::snprintf(zs, sizeof zs,
                      "\n%s: Huelle der Lesart Spitze ueber alle Haltedauern und Staerken im Mittel %.2f mal releaseTime (Summe %.1f gegen %.1f s); "
                      "die Formel 6,9/(zeta w0) Summe %.1f s, an %d von %zu Tasten kuerzer als die Huelle\n\n",
                      s.name.c_str(), extraRechnung / gestimmtSumme, extraRechnung, gestimmtSumme, formelSumme, formelZuKurz, noten.size());
        o << zs;
        MESSAGE(s.name << ": Ausklang ueber Haltedauer und Staerke bis " << maxJe[0] << " / " << maxJe[1] << " / " << maxJe[2]
                       << " mal releaseTime (eigener Bezug / fester Bezug / Spitze); " << std::string(zs));
    }
    std::ofstream f(ziel, std::ios::binary);
    f << o.str();
    CHECK(f.good());
    MESSAGE("geschrieben: " << std::string(ziel));
}
