/**
 ****************************************************************************************
 * @file   test_InstrumentModelsZupfBezug.cpp
 * @brief  Stufe 34k-7d: der Kern `pluckedString` Rechenfassung 2 gegen die Bezugsdatei des Pruefstands
 *         (`werte/zupf_pruefstand.txt`, geschrieben von `docs/modellierung/gezupfte-saite/proben/2026-11-26_S222_bezug_zupf.py`;
 *         docs/audio/Instrumente_IC_Konzept.md Schnittfolge 34k-7d)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton.
 *
 * - 34k-7d-3: die Saiten der Vorgaben (`InstrumentModels/zupf/Saiten`) — je Fall der Bezugsdatei die Werte jeder Saite
 *   und ihre schwingende Laenge, auf 1e-12 relativ.
 * - 34k-7d-3: die Tafel des Umlauf-Filters als Liste (`InstrumentModels/zupf/UmlaufTafel`) hin und zurueck, als
 *   gestimmter Wert gerichtet und durch `coreParams`; das Filter daraus gleich dem des Entwurfs.
 * - Schreiber `LUMIVIZ_ZUPF_UMLAUF_SCHREIBEN=alle` oder `<instrument>[:<von>-<bis>],…` (`harpsichord`, `concert_harp`:
 *   Tasten; `classical_guitar`, `lute`, `oud`: Choere ab 1 von der tiefsten an): entwirft die Tafel und schreibt
 *   `werte/zupf_umlauf.json` (je Instrument die Liste wie in `coreParams`) nach jeder Taste bzw. jedem Chor, eine Zeile je
 *   Stelle ungepuffert nach stderr (S222: ein Absturz des Rechners mitten im Lauf liess nichts uebrig). Alle fuenf rund 2 h.
 *   Der Fall „Tafel aus werte/zupf_umlauf.json“ misst jede Stelle daraus nach UL2 a.
 * - 34k-7d-4 (b): der Koerper am Steg (`InstrumentBody/KoerperAmSteg`, `stegAus`) fuer alle fuenf gezupften Koerper —
 *   senkrecht wie die Datei, die Annahme nach Scherrer (SR1 a) an Stichmoden gegen den Pruefstand.
 * - 34k-7d-4 (a), (c): die Saitenschleife (`InstrumentModels/zupf/Schleife`) an allen 22 Faellen der Bezugsdatei samt
 *   Choeren — der Koerper aus `asset/loop/instrument_bodies/<koerper>.lvinstbody` ueber `stegAus`, die Note wie der Kern sie
 *   baut (`zupfNote` aus der Vorlage mit der Tafel aus `werte/zupf_umlauf.json`; Saiten, Stegpunkt und Zupf gleich den
 *   Zeilen `saite` und `zupf` des Bezugs); geprueft die Gewichte des Daempfers, die Teiltoene der
 *   Stegkraft senkrecht (gemessen wie `teiltoene` des Kandidaten S200; Lage, Pegel frueh, Abklingen nach UL2 a) und ihr
 *   Pegel im Band 20 Hz – 20 kHz (PK1 a, Zeile `kraftband`); der Pegel ueber das ganze Band nur als Meldung.
 *   `LUMIVIZ_34K7D4_TEILTOENE=1` meldet je Fall die Teiltoene und die Baender 1–3 s. Rund 3 s.
 * - 34k-7d-4 (d): Hoerort und Lautheit an allen 22 Faellen — die Note durch den Kern mit dem Koerper im Auftrag
 *   (`ZupfKern::rechneAmSteg`), gefaltet mit der Antwort des Bodens (`loop::bodenAntwort`) an allen Hoerorten des
 *   Koerpers, das Momentary-Maximum und der Pegel 1–2 s gegen 0–0,4 s. GH1 a (S225): gegen den Bezug geprueft mit
 *   geglaetteter Abstrahlung (|H|² ueber 1/3 Oktave, Zeile `hoerortglatt`); der Weg des Programms am genauen Hoerort gegen
 *   die genaue Rechnung an derselben Kraft; der Wert am genauen Hoerort gegen den Bezug (Zeile `hoerort`) nur als Meldung.
 * - VL1 a (S224): der Vorlauf der Note — die Quelle mit 2 ms (`kVorlauf`) gegen 20 ms Vorlauf je Instrument tief, mitte,
 *   hoch bei Stufe 0 und −40, vor dem Einsatz ≤ −80 dB (seit VL2 a, VL5 a, VL7 a kausal: gemessen ≤ −101,7 dB);
 *   `LUMIVIZ_VL1_MESSUNG=1` misst dazu die Vorlaeufer gegen 0,3 s und die Kraft einer Note von 6,5 s je 100 ms.
 * - 34k-7e (S229): blockweise Bit fuer Bit (NK1 a), Linearitaet des Clips (BZ1 a), Capo, der Ton am Steg in der App (Faltung je
 *   Stegpunkt, Ende am Druck, feste Rate RU1 a, Abdruck des Koerpers).
 * - HM2 a (S229): Messfall `LUMIVIZ_HM2_MESSUNG=<ordner>` — Toene der Harfe im Bass, Nachklang, Rechenzeit.
 * - 34k-7f (S230): Messfall `LUMIVIZ_34K_MESSUNG=<datei.md>` — die Zielgroessen je Taste am gebauten Kern.
 * - VL3 a (S224): eine Note laenger als die Quelle (12 s) klingt ohne Sprung aus (Pegel im Band je 100 ms ab 1 s ≤ +3 dB).
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentBody/Response.hpp"
#include "InstrumentBody/BodyAtBridge.hpp"
#include "InstrumentCore/Strike.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/Resampler.hpp"
#include "AudioCore/Loudness.hpp"
#include "InstrumentMeasure/Fundamental.hpp"
#include "InstrumentMeasure/RoundTripDesign.hpp"
#include "InstrumentMeasure/PluckTuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/pluck/Flageolet.hpp"
#include "InstrumentModels/pluck/Strings.hpp"
#include "InstrumentModels/pluck/ModeStep.hpp"
#include "InstrumentModels/pluck/Loop.hpp"
#include "InstrumentModels/pluck/RoundTripTable.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"
#include "loop/Soundboard.hpp"
#include "loop/Instrument.hpp"
#include "loop/CoreFile.hpp"
#include "loop/Body.hpp"
#include "loop/BridgeTone.hpp"
#include "loop/ToneCache.hpp"
#include "PluckInstrument.hpp"  // seit 34k-8e: Tafel, Spiel und Instrument der Vorlagen, geteilt mit test_LoopZupfKern

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <iomanip>
#include <numbers>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <tuple>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>  // LS3 Messfall: der Modenschritt in float als Probe
#endif

namespace
{
namespace kz = lumi::core_models::pluck;

/// Ein Fall der Bezugsdatei (was 34k-7d-3 davon liest).
struct Fall
{
    std::string name, instrument;
    int taste = 0, stegpunkt = 0;
    double stufe = 0.0;
    /// je Saite die Felder der Zeile `saite` (Name → Zahl)
    std::vector<std::map<std::string, double>> saiten;
    /// die Zeile `zupf` (Name → Zahl)
    std::map<std::string, double> zupf;
    /// `daempfer`: φ_rms senkrecht und φ² je Mitte
    double streuung = 0.0;
    std::vector<double> daempfer;
    /// je Teilton (Hz, Pegel frueh, Pegel spaet) der Stegkraft senkrecht
    std::vector<std::array<double, 3>> teiltoene;
    /// TL1 a (S231): dieselben mit dem Filter der Tafel statt des genauen Umlaufs — Laute und Oud mit zwei Saiten im Chor
    std::vector<std::array<double, 3>> teiltoeneFilter;
    /// Pegel der Stegkraft 0–0,1 / 0–1 / 1–3 s ab dem Vorlauf, dB re 1 N
    std::array<double, 3> kraft{};
    /// dieselben im Band 20 Hz – 20 kHz (S224, PK1 a)
    std::array<double, 3> kraftband{};
    /// 0,02–0,42 s in den Baendern 4–8 / 8–12 / 12–20 kHz (S225, ZT1 a)
    std::array<double, 3> kraftoben{};
    bool hatKraftoben = false;
    /// `hoerort`: Momentary-Maximum (LUFS, alle Hoerorte des Koerpers) und Pegel 1–2 s gegen 0–0,4 s ab dem Vorlauf (dB)
    std::array<double, 2> hoerort{};
    bool hatHoerort = false;
    /// dieselben mit geglaetteter Abstrahlung (S225, GH1 a)
    std::array<double, 2> hoerortGlatt{};
    bool hatHoerortGlatt = false;
};

std::vector<Fall> liesBezug()
{
    std::ifstream f(testpfade::ordner() / "werte" / "zupf_pruefstand.txt");
    REQUIRE(f.good());
    std::vector<Fall> faelle;
    std::string zeile;
    while (std::getline(f, zeile))
    {
        if (zeile.empty() || zeile[0] == '#') continue;
        std::istringstream z(zeile);
        std::string art;
        z >> art;
        if (art == "fall")
        {
            Fall x;
            std::string w;
            z >> x.name >> x.instrument >> w >> x.taste >> w >> x.stufe >> w >> x.stegpunkt;
            faelle.push_back(x);
        }
        else if (art == "saite")
        {
            REQUIRE(!faelle.empty());
            std::map<std::string, double> m;
            std::string index, name;
            z >> index;
            double wert = 0.0;
            while (z >> name >> wert) m[name] = wert;
            faelle.back().saiten.push_back(m);
        }
        else if (art == "zupf")
        {
            REQUIRE(!faelle.empty());
            std::string name;
            double wert = 0.0;
            while (z >> name >> wert) faelle.back().zupf[name] = wert;
        }
        else if (art == "daempfer")
        {
            REQUIRE(!faelle.empty());
            std::string w;
            z >> w >> faelle.back().streuung;
            double x = 0.0;
            while (z >> x) faelle.back().daempfer.push_back(x);
        }
        else if (art == "teilton")
        {
            REQUIRE(!faelle.empty());
            int n = 0;
            std::array<double, 3> t{};
            z >> n >> t[0] >> t[1] >> t[2];
            faelle.back().teiltoene.push_back(t);
        }
        else if (art == "teiltonfilter")
        {
            REQUIRE(!faelle.empty());
            int n = 0;
            std::array<double, 3> t{};
            z >> n >> t[0] >> t[1] >> t[2];
            faelle.back().teiltoeneFilter.push_back(t);
        }
        else if (art == "kraft")
        {
            REQUIRE(!faelle.empty());
            z >> faelle.back().kraft[0] >> faelle.back().kraft[1] >> faelle.back().kraft[2];
        }
        else if (art == "kraftband")
        {
            REQUIRE(!faelle.empty());
            z >> faelle.back().kraftband[0] >> faelle.back().kraftband[1] >> faelle.back().kraftband[2];
        }
        else if (art == "kraftoben")
        {
            REQUIRE(!faelle.empty());
            z >> faelle.back().kraftoben[0] >> faelle.back().kraftoben[1] >> faelle.back().kraftoben[2];
            faelle.back().hatKraftoben = !z.fail();
        }
        else if (art == "hoerort")
        {
            REQUIRE(!faelle.empty());
            z >> faelle.back().hoerort[0] >> faelle.back().hoerort[1];
            faelle.back().hatHoerort = !z.fail();
        }
        else if (art == "hoerortglatt")
        {
            REQUIRE(!faelle.empty());
            z >> faelle.back().hoerortGlatt[0] >> faelle.back().hoerortGlatt[1];
            faelle.back().hatHoerortGlatt = !z.fail();
        }
    }
    return faelle;
}

/// Die Saiten eines Falls aus den Vorgaben: Werte und schwingende Laenge, in der Reihenfolge der Bezugsdatei.
struct Saite
{
    kz::StringValues werte;
    double laenge = 0.0;
};

std::vector<Saite> saitenVon(const Fall& f, int& stegpunkt)
{
    std::vector<Saite> out;
    if (f.instrument == "harfe")
    {
        const auto t = kz::harpString(f.taste);
        REQUIRE(t);
        out.push_back({t->values, t->length});
        stegpunkt = t->bridgeKey;
    }
    else if (f.instrument == "cembalo")
    {
        const kz::KeyString t = kz::harpsichordString(f.taste);
        out.push_back({t.values, t.length});
        stegpunkt = t.bridgeKey;
    }
    else
    {
        const kz::StringSet satz = f.instrument == "gitarre" ? kz::guitarStringSet()
                                  : f.instrument == "laute" ? kz::luteStringSet()
                                                            : kz::oudStringSet();
        // ohne Angabe der Saite: die hoechste, deren leere Taste nicht ueber der Note liegt (wie der Pruefstand)
        std::size_t c = 0;
        for (std::size_t i = 0; i < satz.courses.size(); ++i)
            if (satz.courses[i].openNote <= f.taste) c = i;
        const double laenge = satz.scaleLength * std::exp2(-(f.taste - satz.courses[c].openNote) / 12.0);
        for (const kz::CourseString& s : satz.courses[c].strings) out.push_back({s.values, laenge * s.lengthFactor});
        stegpunkt = satz.courses[c].openNote;
    }
    return out;
}

void gleich(double ist, double soll, const char* was)
{
    CAPTURE(was);
    CHECK(ist == doctest::Approx(soll).epsilon(1e-12));
}

}  // namespace

TEST_CASE("InstrumentModels 34k-7d-3 die Saiten der Vorgaben gegen den Bezug des Pruefstands")
{
    const std::vector<Fall> faelle = liesBezug();
    CHECK(faelle.size() == 22);
    for (const Fall& f : faelle)
    {
        CAPTURE(f.name);
        int stegpunkt = -1;
        const std::vector<Saite> saiten = saitenVon(f, stegpunkt);
        CHECK(stegpunkt == f.stegpunkt);
        REQUIRE(saiten.size() == f.saiten.size());
        for (std::size_t i = 0; i < saiten.size(); ++i)
        {
            CAPTURE(i);
            const kz::StringValues& s = saiten[i].werte;
            const std::map<std::string, double>& b = f.saiten[i];
            gleich(saiten[i].laenge, b.at("laenge"), "laenge");
            gleich(s.tension, b.at("T"), "T");
            gleich(s.mass, b.at("m"), "m");
            gleich(s.bendingStiffness, b.at("EI"), "EI");
            gleich(s.lossBending, b.at("etaB"), "etaB");
            // monofil (Durchmesser, Dichte) oder nach Valette (η_F, η_A) — was die Bezugsdatei nicht nennt, ist 0
            gleich(s.diameter, b.count("d") ? b.at("d") : 0.0, "d");
            gleich(s.density, b.count("rho") ? b.at("rho") : 0.0, "rho");
            gleich(s.lossInner, b.count("etaF") ? b.at("etaF") : 0.0, "etaF");
            gleich(s.lossAir, b.count("etaA") ? b.at("etaA") : 0.0, "etaA");
        }
    }
}

namespace
{
namespace ku = lumi::core_models::roundtrip;
namespace mu = lumi::measure::roundtrip;
using lumi::core_models::List;
using lumi::core_models::ParameterTable;
using lumi::core_models::ParameterSpec;
using lumi::core_models::Values;

using zupftest::tafelDerListe;
using zupftest::umlaufDatei;

/// Die Instrumente in der Reihenfolge der Vorlagen: je Taste (Umfang) oder je Saite (Saitensatz).
struct Instrument
{
    std::string name;
    int von = 0, bis = -1;  ///< je Taste
    std::function<std::optional<kz::KeyString>(int)> saite;
    std::function<kz::StringSet()> satz;  ///< je Saite
};

/// S304: der Bezug (`werte/zupf_*.txt`) kennt nur das hintere 8' — ohne die mitschwingenden Saiten der stummen Register.
kz::PluckPerformance spielWieBezug(const std::string& name, const QJsonObject& inst)
{
    kz::PluckPerformance s = zupftest::spielMitTafel(name, inst);
    if (s.sympatheticResonance == kz::SympatheticResonance::Register) s.sympatheticResonance = kz::SympatheticResonance::None;
    return s;
}

const std::vector<Instrument>& instrumente()
{
    static const std::vector<Instrument> v = {
        {"harpsichord", 29, 89, [](int t) { return std::optional<kz::KeyString>(kz::harpsichordString(t)); }, {}},
        {"harpsichord_four_foot", 29, 89, [](int t) { return std::optional<kz::KeyString>(kz::harpsichordFourFoot(t)); }, {}},  // S304
        {"concert_harp", 25, 104, [](int t) { return kz::harpString(t); }, {}},
        {"concert_harp_pedals", 26, 103, {}, {}},  // PD4 a: nur der Schreiber (je weisse Taste die Stellungen ohne eigene Taste)
        {"classical_guitar", 0, -1, {}, [] { return kz::guitarStringSet(); }},
        {"classical_guitar_6d", 0, -1, {}, [] { return kz::guitar6DStringSet(); }},  // GS-4-1 a (S261)
        {"lute", 0, -1, {}, [] { return kz::luteStringSet(); }},
        {"oud", 0, -1, {}, [] { return kz::oudStringSet(); }},
    };
    return v;
}

}  // namespace

TEST_CASE("InstrumentModels 34k-7d-3 Tafel des Umlauf-Filters als Liste: hin und zurueck, gerichtet, durch coreParams")
{
    // je Taste: zwei Tasten der Harfe aus dem Entwurf (je rund eine Sekunde)
    const lumi::measure::RoundTripTableDesign e = lumi::measure::designRoundTripPerKey(46, 47, [](int t) { return kz::harpString(t); });
    REQUIRE(e.entries.size() == 2);
    CHECK(e.errorText.empty());
    for (const auto& [name, b] : e.ratings)
    {
        CAPTURE(name);
        CHECK(b.holds());
    }
    // je Saite: eine Tafel von Hand (den Entwurf je Saite, Minuten, rechnet der Schreiber)
    kz::RoundTripEntry s;
    s.course = 2;
    s.string = 1;
    s.table.degree = 3;
    s.table.radiusSeries = {{0.1, 0.2, -0.3, 0.04}, {-1.5, 0.5, 0.0, 0.25}};
    s.table.angleSeries = {{-2.0, 0.1, 0.02, -0.01}, {-0.5, -0.2, 0.3, 0.0}};
    s.table.lossLevel = {-0.01, 0.002, 0.0, 0.0001};
    s.table.loss = {{{-2.0, 0.1, 0.0, 0.0}, {0.5, 0.02, 0.0, 0.0}, {-2.1, 0.1, 0.01, 0.0}, {0.6, 0.02, 0.0, 0.0}}};
    // in der Ordnung der Liste (S244, InstrumentModels 0.32.1: Taste, Saitentaste, Chor, Saite — je Saite mit Taste −1 zuerst)
    std::vector<kz::RoundTripEntry> eintraege{s};
    eintraege.insert(eintraege.end(), e.entries.begin(), e.entries.end());
    constexpr std::size_t kErsteTaste = 1;

    const List l = kz::roundTripTableList(eintraege);
    CHECK(kz::roundTripTableEntries(l) == eintraege);
    // in anderer Folge uebergeben: dieselbe Liste
    std::vector<kz::RoundTripEntry> verdreht(eintraege.rbegin(), eintraege.rend());
    CHECK(kz::roundTripTableList(verdreht) == l);
    // als gestimmter Wert gerichtet (0.8.0: eine gestimmte Liste)
    const ParameterTable t = tafelDerListe();
    REQUIRE(lumi::core_models::checkTable(t).empty());
    Values w;
    w.set(std::string(kz::kRoundTripTable), l);
    CHECK(lumi::core_models::sanitizeValues(t, w).empty());
    CHECK(kz::roundTripTableEntries(w.list(kz::kRoundTripTable)) == eintraege);
    // durch `coreParams` der .lvinst und zurueck
    const Values z = lumi::loop::valuesFromJson(t, lumi::loop::valuesToJson(t, w));
    CHECK(z.fields == w.fields);
    // je Taste: der Kern stimmt das Glied aus der Liste — es haelt UL2 a wie im Entwurf
    for (std::size_t i = 0; i < 2; ++i)
    {
        const auto saite = kz::harpString(46 + static_cast<int>(i));
        REQUIRE(saite);
        ku::RoundTripFilter f = kz::roundTripTableEntries(z.list(kz::kRoundTripTable))[kErsteTaste + i].filter;
        REQUIRE(ku::tuneAtFundamental(f, saite->values, saite->length));
        mu::RoundTripFilter g = f;
        const mu::Rating b = mu::rate(saite->values, saite->length, g);
        CHECK(b.holds());
        CHECK(g == f);
        CHECK(b.centLargest == e.ratings[i].second.centLargest);
    }
}

TEST_CASE("InstrumentModels 34k-7d-3 Schreiber der Tafel (LUMIVIZ_ZUPF_UMLAUF_SCHREIBEN)")
{
    const char* was = std::getenv("LUMIVIZ_ZUPF_UMLAUF_SCHREIBEN");
    if (was == nullptr || std::string(was).empty())
    {
        MESSAGE("LUMIVIZ_ZUPF_UMLAUF_SCHREIBEN=<auswahl> entwirft die Tafel des Umlauf-Filters in werte/zupf_umlauf.json: "
                "alle | <instrument>[:<von>-<bis>],... (je Taste die Tasten, je Saite die Choere ab 1 von der tiefsten an), "
                "geschrieben nach jeder Taste bzw. jedem Chor (alle fuenf zusammen rund 2 h)");
        return;
    }
    // die Auswahl: je Instrument ein Bereich (je Taste Tasten, je Saite Choere ab 1); ohne Bereich das ganze Instrument
    struct Stueck
    {
        const Instrument* instrument;
        int von, bis;
    };
    std::vector<Stueck> stuecke;
    {
        std::string rest = was;
        while (!rest.empty())
        {
            const std::size_t komma = rest.find(',');
            const std::string teil = rest.substr(0, komma);
            rest = komma == std::string::npos ? std::string() : rest.substr(komma + 1);
            const std::size_t doppel = teil.find(':');
            const std::string name = teil.substr(0, doppel);
            for (const Instrument& i : instrumente())
            {
                if (name != "alle" && name != i.name) continue;
                int von = i.satz ? 1 : i.von, bis = i.satz ? static_cast<int>(i.satz().courses.size()) : i.bis;
                if (doppel != std::string::npos)
                {
                    const std::string bereich = teil.substr(doppel + 1);
                    const std::size_t strich = bereich.find('-');
                    von = std::stoi(bereich.substr(0, strich));
                    bis = strich == std::string::npos ? von : std::stoi(bereich.substr(strich + 1));
                }
                stuecke.push_back({&i, von, bis});
            }
        }
    }
    REQUIRE_MESSAGE(!stuecke.empty(), "unbekannte Auswahl: " << was);
    // S222: weniger Threads gegen die Waerme (der Rechner stuerzte unter 11 ab); die Ergebnisse haengen nicht daran
    if (const char* n = std::getenv("LUMIVIZ_POOL_THREADS"); n != nullptr && *n != '\0')
        lumi::core_models::setPoolMax(static_cast<unsigned>(std::stoul(n)));
    std::fprintf(stderr, "Threads: hoechstens %u\n", lumi::core_models::poolMax());
    const ParameterTable t = tafelDerListe();
    const QString pfad = QString::fromStdString(umlaufDatei().string());

    // je Taste bzw. Chor: entwerfen, in die Tafel des Instruments mischen (eine Stelle ersetzt dieselbe), sofort schreiben
    const auto mische = [&](const std::string& instrument, const std::vector<kz::RoundTripEntry>& neu) {
        QJsonObject alle;
        {
            QFile f(pfad);
            if (f.open(QIODevice::ReadOnly)) alle = QJsonDocument::fromJson(f.readAll()).object();
        }
        QJsonObject inst = alle.value(QStringLiteral("instruments")).toObject();
        std::vector<kz::RoundTripEntry> eintraege;
        const QString schluessel = QString::fromStdString(instrument);
        if (inst.contains(schluessel))
            eintraege = kz::roundTripTableEntries(lumi::loop::valuesFromJson(t, inst.value(schluessel).toObject()).list(kz::kRoundTripTable));
        for (const kz::RoundTripEntry& u : neu)
        {
            std::erase_if(eintraege, [&](const kz::RoundTripEntry& x) { return x.key == u.key && x.stringKey == u.stringKey && x.course == u.course && x.string == u.string; });
            eintraege.push_back(u);
        }
        Values w;  // umlaufTafelListe ordnet nach Taste, Saitentaste, Chor, Saite (S244)
        w.set(std::string(kz::kRoundTripTable), kz::roundTripTableList(eintraege));
        REQUIRE(lumi::core_models::sanitizeValues(t, w).empty());
        inst.insert(schluessel, lumi::loop::valuesToJson(t, w));
        alle.insert(QStringLiteral("format"), 2);  // VF1 a (S225): der Verlust als Abschnitte bzw. Reihen
        alle.insert(QStringLiteral("written by"),
                    QStringLiteral("test_InstrumentModelsZupfBezug.cpp, LUMIVIZ_ZUPF_UMLAUF_SCHREIBEN (34k-7d-3) - do not edit by hand"));
        alle.insert(QStringLiteral("instruments"), inst);
        // erst ganz geschrieben, dann ersetzt: ein Absturz laesst die alte Datei stehen. S225: das Ersetzen schlug nach 42 min
        // einmal fehl (ein anderer Prozess hielt die Datei kurz offen) — bis zu 20 Versuche im Abstand von 0,5 s
        const QByteArray text = QJsonDocument(alle).toJson(QJsonDocument::Indented);
        bool geschrieben = false;
        QString fehler;
        for (int versuch = 0; versuch < 20 && !geschrieben; ++versuch)
        {
            if (versuch > 0) std::this_thread::sleep_for(std::chrono::milliseconds(500));
            QSaveFile f(pfad);
            if (!f.open(QIODevice::WriteOnly))
            {
                fehler = f.errorString();
                continue;
            }
            f.write(text);
            geschrieben = f.commit();
            if (!geschrieben) fehler = f.errorString();
        }
        if (!fehler.isEmpty()) std::fprintf(stderr, "werte/zupf_umlauf.json: %s%s\n", fehler.toStdString().c_str(), geschrieben ? " (dann geschrieben)" : "");
        REQUIRE(geschrieben);
    };
    for (const Stueck& s : stuecke)
        for (int k = s.von; k <= s.bis; ++k)
        {
            const Instrument& i = *s.instrument;
            const bool pedale = i.name == "concert_harp_pedals";
            const lumi::measure::RoundTripTableDesign e = pedale ? lumi::measure::designRoundTripPedals(kz::buildDefaultHarp(), k, k)
                                                        : i.satz ? lumi::measure::designRoundTripPerString(i.satz(), k - 1, k - 1)
                                                                 : lumi::measure::designRoundTripPerKey(k, k, i.saite);
            if (e.entries.empty() && e.errorText.empty()) continue;  // eine Taste ohne Saite
            std::string zeile = i.name + (i.satz ? " Chor " : " T") + std::to_string(k) + ": " + std::to_string(e.seconds) + " s";
            for (const auto& [name, b] : e.ratings)
                zeile += " | " + name + (b.holds() ? " haelt " : " NICHT ") + std::to_string(b.centLargest) + " Cent " +
                         std::to_string(b.decayLargest) + " %";
            if (!e.errorText.empty()) zeile += " | OHNE ENTWURF";
            std::fprintf(stderr, "%s\n", zeile.c_str());  // ungepuffert: nach einem Absturz steht da, wie weit es kam
            std::fflush(stderr);
            CHECK(e.errorText.empty());
            mische(pedale ? std::string("concert_harp") : i.name, e.entries);
        }
    MESSAGE("geschrieben: " << umlaufDatei().string());
}

TEST_CASE("InstrumentModels 34k-7d-3 Tafel aus werte/zupf_umlauf.json: jede Stelle haelt UL2 a")
{
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    if (!datei.open(QIODevice::ReadOnly))
    {
        MESSAGE("werte/zupf_umlauf.json fehlt noch - LUMIVIZ_ZUPF_UMLAUF_SCHREIBEN=alle schreibt sie");
        return;
    }
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const ParameterTable t = tafelDerListe();
    for (const Instrument& i : instrumente())
    {
        if (i.name == "concert_harp_pedals") continue;  // bei der Harfe
        CAPTURE(i.name);
        if (!inst.contains(QString::fromStdString(i.name)))
        {
            MESSAGE(i.name << ": noch nicht in der Datei");
            continue;
        }
        const Values w = lumi::loop::valuesFromJson(t, inst.value(QString::fromStdString(i.name)).toObject());
        const std::vector<kz::RoundTripEntry> eintraege = kz::roundTripTableEntries(w.list(kz::kRoundTripTable));
        int stellen = 0;
        if (!i.satz)
        {
            // je Taste: jede Taste mit Saite hat einen Eintrag, und das Filter daraus haelt UL2 a
            for (int taste = i.von; taste <= i.bis; ++taste)
            {
                CAPTURE(taste);
                const auto saite = i.saite(taste);
                if (!saite) continue;
                const auto it = std::find_if(eintraege.begin(), eintraege.end(), [&](const kz::RoundTripEntry& u) { return u.key == taste && u.stringKey < 0; });
                CHECK_MESSAGE(it != eintraege.end(), "die Taste fehlt in der Tafel");
                if (it == eintraege.end()) continue;
                ku::RoundTripFilter f = it->filter;
                REQUIRE(ku::tuneAtFundamental(f, saite->values, saite->length));
                CHECK(mu::rate(saite->values, saite->length, f).holds());
                ++stellen;
            }
            // PD4 a: an der Harfe dazu je Saite die Stellungen, die nicht die Saite ihrer Taste sind
            if (i.name == "concert_harp")
            {
                const kz::PluckPerformance harfe = kz::buildDefaultHarp();
                CHECK(kz::pedalPositions(harfe).size() == 58u);
                CHECK(eintraege.size() == 138u);
                for (const kz::HarpString& h : kz::pedalPositions(harfe))
                {
                    CAPTURE(h.naturalNote);
                    CAPTURE(h.pedal);
                    const auto saite = kz::keyStringFrom(harfe, h);
                    REQUIRE(saite);
                    CHECK(saite->bridgeKey == h.naturalNote);
                    const auto it = std::find_if(eintraege.begin(), eintraege.end(), [&](const kz::RoundTripEntry& u) { return u.key == h.key() && u.stringKey == h.naturalNote; });
                    CHECK_MESSAGE(it != eintraege.end(), "die Stellung fehlt in der Tafel");
                    if (it == eintraege.end()) continue;
                    ku::RoundTripFilter f = it->filter;
                    REQUIRE(ku::tuneAtFundamental(f, saite->values, saite->length));
                    CHECK(mu::rate(saite->values, saite->length, f).holds());
                    ++stellen;
                }
            }
        }
        else
        {
            // je Saite: an jedem Bund und auf halbem Weg
            const kz::StringSet satz = i.satz();
            for (const kz::RoundTripEntry& u : eintraege)
            {
                CAPTURE(u.course);
                CAPTURE(u.string);
                REQUIRE(u.course >= 0);
                REQUIRE(static_cast<std::size_t>(u.course) < satz.courses.size());
                ku::StringTable tafel = u.table;
                tafel.frets = satz.frets;
                tafel.scaleLength = satz.scaleLength;
                const kz::StringValues& werte = satz.courses[static_cast<std::size_t>(u.course)].strings[static_cast<std::size_t>(u.string)].values;
                for (int k = 0; k <= 2 * satz.frets; ++k)
                {
                    const double lage = 0.5 * k;
                    CAPTURE(lage);
                    const std::optional<ku::RoundTripFilter> f = ku::filterAn(tafel, werte, lage);
                    REQUIRE(f);
                    mu::RoundTripFilter g = *f;
                    const mu::Rating b = mu::rate(werte, satz.scaleLength * std::exp2(-lage / 12.0), g);
                    CHECK(b.holds());  // seit SU1 a (96 kHz) ohne Ausnahme; bei 48 kHz verfehlte Laute Chor 8.1 (G4) bis 12,3 Cent
                    ++stellen;
                }
            }
            // jede Saite des Satzes hat eine Tafel (im Einklang die der ersten)
            for (std::size_t c = 0; c < satz.courses.size(); ++c)
                CHECK(std::any_of(eintraege.begin(), eintraege.end(), [&](const kz::RoundTripEntry& u) { return u.course == static_cast<int>(c) && u.string == 0; }));
        }
        MESSAGE(i.name << ": " << eintraege.size() << " Eintraege, " << stellen << " Stellen gemessen");
    }
}

// ---------------------------------------------------------------- 34k-7d-4 (a): die Schleife gegen den Bezug

namespace
{
constexpr double kFs = lumi::core_models::pluck::kCoreRate;      // der Takt des Kerns und des Bezugs
constexpr double kTakt = lumi::core_models::pluck::kLoopRate;  // der Takt der Schleife (SU1 a): Quelle und Umlauf-Filter
constexpr double kVorlauf = 0.02;                         // der Bezug beginnt den Ton bei 0,02 s (Pruefstand VORLAUF)
constexpr std::size_t kFrames = 180000;                   // 3,75 s wie `zeit` des Pruefstands (4 s ohne das letzte Viertel)
/// PK1 a: Pegel der Stegkraft im Band 20 Hz – 20 kHz gegen den Bezug, 0–0,1 / 0–1 / 1–3 s (je Fenster ohne Mittelwert mit
/// Hann-Fenster, `bandDb`). Gemessen S224 an allen 17 Faellen ≤ 0,08 / 0,08 / 0,40 dB (Oud 62 1–3 s).
constexpr std::array<double, 3> kBandGrenzeDb = {0.1, 0.1, 0.5};
/// ZT1 a (S225): die Baender der Zeile `kraftoben` (Hz) und ihre Grenze gegen den Bezug, frueh 0,02–0,42 s; geprueft, wo
/// das Band im Bezug hoechstens kObenAbstandDb unter dem Band 20 Hz – 20 kHz (0–1 s) liegt.
constexpr std::array<std::array<double, 2>, 3> kObenBaender = {{{4000.0, 8000.0}, {8000.0, 12000.0}, {12000.0, 20000.0}}};
constexpr double kObenGrenzeDb = 0.3;  // S225 bei 96 kHz (SU1 a): gemessen ≤ 0,20 dB (Cembalo 84), mit ZT1 a bei 48 kHz galt 0,6
constexpr double kObenAbstandDb = 60.0;
/// GH1 a (S225): der Weg des Programms (Faltung mit `bodenAntwort`) gegen die genaue Rechnung an derselben Kraft.
constexpr double kWegGrenzeLu = 0.005;

std::filesystem::path repoWurzel()
{
    std::filesystem::path p = std::filesystem::path(__FILE__).parent_path();  // tests/reference/ReferenceTests
    for (int i = 0; i < 6; ++i) p = p.parent_path();
    return p;
}

/// Der Koerper eines Instruments der Bezugsdatei (wie `KOERPER` des Bezugs).
std::string koerperName(const std::string& instrument)
{
    if (instrument == "gitarre") return "classical_guitar";
    if (instrument == "laute") return "lute";
    if (instrument == "oud") return "oud";
    if (instrument == "harfe") return "concert_harp";
    return "harpsichord";
}

lumi::body::Body ladeKoerperDatei(const std::string& name)
{
    lumi::body::Body k;
    REQUIRE(lumi::loop::loadBody(QString::fromStdString((repoWurzel() / "asset" / "loop" / "instrument_bodies" / (name + ".lvinstbody")).string()), k));
    return k;
}

/// np.hanning
std::vector<double> hann(std::size_t m)
{
    std::vector<double> w(m);
    for (std::size_t i = 0; i < m; ++i) w[i] = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(m - 1));
    return w;
}

/// Je Teilton Frequenz (Hann-Spektrum 0,1–1,1 s auf 2²⁰ Werten, Gipfel parabolisch im Logarithmus) und Pegel frueh
/// (0,05–0,45 s) und spaet (1–2 s) an dieser Frequenz — wie `teiltoene` des Kandidaten S200, mit dem der Bezug misst.
std::vector<std::array<double, 3>> teiltoene(const std::vector<double>& x, double f0, int anzahl = 12)
{
    const std::size_t a = static_cast<std::size_t>(0.1 * kFs), e = static_cast<std::size_t>(1.1 * kFs), N = std::size_t{1} << 20;
    const std::vector<double> w = hann(e - a);
    std::vector<double> buf(N, 0.0);
    for (std::size_t i = 0; i < e - a; ++i) buf[i] = x[a + i] * w[i];
    std::vector<std::complex<double>> X(N / 2 + 1);
    lumi::core_models::fft().forward(buf, X);
    std::vector<double> S(X.size());
    for (std::size_t i = 0; i < X.size(); ++i) S[i] = std::abs(X[i]);
    const double df = kFs / static_cast<double>(N);
    std::vector<std::array<double, 3>> aus;
    for (int n = 1; n <= anzahl; ++n)
    {
        if (f0 * n > 12000.0) break;
        std::size_t best = 0;
        double sb = -1.0;
        for (std::size_t i = 0; i < S.size(); ++i)
        {
            const double hz = static_cast<double>(i) * df;
            if (hz > f0 * (n - 0.3) && hz < f0 * (n + 0.3) && S[i] > sb)
            {
                sb = S[i];
                best = i;
            }
        }
        const double y0 = std::log(S[best - 1] + 1e-300), y1 = std::log(S[best] + 1e-300), y2 = std::log(S[best + 1] + 1e-300);
        const double fn = static_cast<double>(best) * df + 0.5 * (y0 - y2) / (y0 - 2.0 * y1 + y2) * df;
        std::array<double, 3> t{fn, 0.0, 0.0};
        int j = 1;
        for (const auto [von, bis] : {std::pair{0.05, 0.45}, std::pair{1.0, 2.0}})
        {
            const std::size_t s0 = static_cast<std::size_t>(von * kFs), s1 = static_cast<std::size_t>(bis * kFs);
            const std::vector<double> hw = hann(s1 - s0);
            std::complex<double> summe = 0.0;
            for (std::size_t i = s0; i < s1; ++i)
                summe += x[i] * std::polar(1.0, -2.0 * std::numbers::pi * fn * static_cast<double>(i) / kFs) * hw[i - s0];
            t[static_cast<std::size_t>(j++)] = 20.0 * std::log10(std::abs(summe / static_cast<double>(s1 - s0)) + 1e-300);
        }
        aus.push_back(t);
    }
    return aus;
}

/// Der Pegel im Fenster von … bis (s) im Band unten … oben (Vorgabe 20 Hz – 20 kHz): das Stueck ohne seinen Mittelwert
/// mit Hann-Fenster (die Leistung auf das Mittel des Fensters im Quadrat bezogen), eine FFT ueber das Stueck, ausserhalb
/// null (wie `band_db` des Bezugs; PK1 a, S224 — die statische Kraft und ihre Auslaeufer zaehlen nicht).
double bandDb(const std::vector<double>& x, double von, double bis, double unten = 20.0, double oben = 20000.0)
{
    const std::size_t a = static_cast<std::size_t>(von * kFs), e = static_cast<std::size_t>(bis * kFs), n = e - a;
    std::vector<double> s(x.begin() + static_cast<std::ptrdiff_t>(a), x.begin() + static_cast<std::ptrdiff_t>(e));
    double mittel = 0.0;
    for (double v : s) mittel += v;
    mittel /= static_cast<double>(n);
    const std::vector<double> w = hann(n);
    double ww = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        s[i] = (s[i] - mittel) * w[i];
        ww += w[i] * w[i];
    }
    std::vector<std::complex<double>> X(n / 2 + 1);
    lumi::core_models::fft().forward(s, X);
    for (std::size_t k = 0; k < X.size(); ++k)
    {
        const double hz = static_cast<double>(k) * kFs / static_cast<double>(n);
        if (hz < unten || hz > oben) X[k] = 0.0;
    }
    lumi::core_models::fft().backward(X, s);
    double q = 0.0;
    for (double v : s) q += v * v;
    return 10.0 * std::log10(q / ww + 1e-300);
}

/// Der Zeitverlauf nur mit von ≤ f ≤ bis (bzw. < bis), ueber eine FFT auf 2¹⁸ Werten (Meldung je Band).
std::vector<double> imBand(const std::vector<double>& x, double von = 20.0, double bis = 20000.0, bool bisOffen = false)
{
    const std::size_t N = std::size_t{1} << 18;
    std::vector<double> buf(N, 0.0);
    std::copy(x.begin(), x.end(), buf.begin());
    std::vector<std::complex<double>> X(N / 2 + 1);
    lumi::core_models::fft().forward(buf, X);
    for (std::size_t k = 0; k < X.size(); ++k)
    {
        const double hz = static_cast<double>(k) * kFs / static_cast<double>(N);
        if (hz < von || (bisOffen ? hz >= bis : hz > bis)) X[k] = 0.0;
    }
    lumi::core_models::fft().backward(X, buf);
    buf.resize(x.size());
    return buf;
}

double rmsDb(const std::vector<double>& x, double von, double bis)
{
    const std::size_t a = static_cast<std::size_t>(von * kFs), e = static_cast<std::size_t>(bis * kFs);
    double s = 0.0;
    for (std::size_t i = a; i < e; ++i) s += x[i] * x[i];
    return 10.0 * std::log10(s / static_cast<double>(e - a) + 1e-300);
}

// --- 34k-7d-4 (d): der Druck an den Hoerorten, gemessen wie der Bezug ---------------------------------------------

using zupftest::spielMitTafel;

/// Das Momentary-Maximum wie `momentary_max` des Pruefstands S199: K-Filter nach BS.1770 mit den festen Werten fuer
/// 48 kHz (zwei Abschnitte wie `scipy.signal.sosfilt`), die Quadrate aller Kanaele summiert, Fenster 0,4 s in Schritten
/// von 0,1 s ab dem ersten Wert. Nicht `AudioCore/Lautheit`: das misst Stereo und gleitet je Wert (Tech 3341) — der Bezug
/// misst anders, und verglichen wird mit derselben Messkette.
double momentaryMaxWieBezug(const std::vector<std::vector<double>>& kanaele)
{
    struct Abschnitt
    {
        double b0, b1, b2, a1, a2;
    };
    constexpr Abschnitt kK[2] = {{1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585},
                                 {1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621}};
    const std::size_t n = kanaele.front().size();
    std::vector<double> quadrate(n, 0.0);
    for (const std::vector<double>& x : kanaele)
    {
        double z[2][2] = {{0.0, 0.0}, {0.0, 0.0}};
        for (std::size_t i = 0; i < n; ++i)
        {
            double y = x[i];
            for (int s = 0; s < 2; ++s)
            {
                const Abschnitt& k = kK[s];
                const double aus = k.b0 * y + z[s][0];
                z[s][0] = k.b1 * y - k.a1 * aus + z[s][1];
                z[s][1] = k.b2 * y - k.a2 * aus;
                y = aus;
            }
            quadrate[i] += y * y;
        }
    }
    std::vector<double> c(n + 1, 0.0);
    for (std::size_t i = 0; i < n; ++i) c[i + 1] = c[i] + quadrate[i];
    const auto fenster = static_cast<std::size_t>(0.4 * kFs), schritt = static_cast<std::size_t>(0.1 * kFs);
    double groesstes = 0.0;
    for (std::size_t a = 0; a + fenster <= n; a += schritt) groesstes = std::max(groesstes, (c[a + fenster] - c[a]) / static_cast<double>(fenster));
    return -0.691 + 10.0 * std::log10(groesstes);
}

/// Der Pegel ueber alle Kanaele wie `rms_db` des Pruefstands: Mittel ueber die Werte der Summe der Quadrate, dB.
double rmsDbKanaele(const std::vector<std::vector<double>>& kanaele, double von, double bis)
{
    const std::size_t a = static_cast<std::size_t>(von * kFs), e = static_cast<std::size_t>(bis * kFs);
    double s = 0.0;
    for (const std::vector<double>& x : kanaele)
        for (std::size_t i = a; i < e; ++i) s += x[i] * x[i];
    return 10.0 * std::log10(s / static_cast<double>(e - a) + 1e-300);
}
}  // namespace

TEST_CASE("InstrumentModels 34k-7d-4 Steg aus der Koerperdatei (SR1 a)")
{
    // die Annahme nach Scherrer gegen `richtung_von` des Pruefstands S199 (Python, S224): je Koerper Index, f, tan θ
    struct Stich
    {
        const char* koerper;
        std::size_t n;
        double tan;
    };
    const Stich stiche[] = {{"harpsichord", 0, 0.03},          {"harpsichord", 2, -0.03},          {"harpsichord", 388, -0.4},
                            {"concert_harp", 1, 0.03334454192021048}, {"concert_harp", 2, -0.039690973676496905},
                            {"concert_harp", 3, -0.0562553695605329}, {"concert_harp", 166, -0.4},
                            // die Laute seit LK6 a (S232): 87 Moden, der letzte Index ist die letzte Mode der Datei
                            {"lute", 1, 0.042686550927442966}, {"lute", 3, -0.0918193934803805}, {"lute", 86, -0.4},
                            {"oud", 2, -0.044893574066026336}, {"oud", 97, -0.4},              {"oud", 193, 0.4}};
    for (const char* name : {"classical_guitar", "lute", "oud", "concert_harp", "harpsichord"})
    {
        CAPTURE(std::string(name));
        const lumi::body::Body k = ladeKoerperDatei(name);
        const lumi::core_models::Bridge s = lumi::body::bridgeFrom(k);
        CHECK(lumi::core_models::checkBridge(s).empty());
        REQUIRE(s.modes.size() == k.modes.size());
        REQUIRE(s.points.size() == k.bridgeKeys.size());
        CHECK(lumi::body::carriesDirection(k) == (std::string(name) == "classical_guitar"));
        CHECK(s.density.density == k.statistics.density);
        CHECK(s.density.fromHz == k.statistics.fromHz);
        for (std::size_t p = 0; p < s.points.size(); ++p)
        {
            CAPTURE(p);
            CHECK(s.points[p].key == k.bridgeKeys[p]);
            // senkrecht wie die Datei (der Formwert senkrecht zur Decke), parallel φ · tan θ
            for (std::size_t n = 0; n < s.modes.size(); ++n)
            {
                const double w = s.modes[n].angleDegrees * std::numbers::pi / 180.0;
                const double senk = s.points[p].form[n] * std::cos(w);
                if (std::abs(k.modes[n].bridgeAngleDegrees) == 90.0) continue;
                CHECK(senk == doctest::Approx(k.modes[n].verticalAt(p)).epsilon(1e-12));
            }
        }
        if (std::string(name) == "classical_guitar")
        {
            for (std::size_t n = 0; n < s.modes.size(); ++n)
            {
                CHECK(s.modes[n].angleDegrees == k.modes[n].bridgeAngleDegrees);
                CHECK(s.points[0].form[n] == k.modes[n].atBridgePoint[0]);
            }
        }
        for (const Stich& st : stiche)
        {
            if (std::string(st.koerper) != name) continue;
            CAPTURE(st.n);
            REQUIRE(st.n < s.modes.size());
            CHECK(std::tan(s.modes[st.n].angleDegrees * std::numbers::pi / 180.0) == doctest::Approx(st.tan).epsilon(1e-12));
        }
    }
}

TEST_CASE("InstrumentModels 34k-7d-4 Schleife gegen den Bezug: alle Faelle")
{
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    std::map<std::string, lumi::core_models::Bridge> stege;
    std::map<std::string, kz::PluckPerformance> spiele;
    int gerechnet = 0;
    for (const Fall& f : liesBezug())
    {
        CAPTURE(f.name);
        const std::string koerper = koerperName(f.instrument);
        if (!stege.count(koerper))
        {
            stege[koerper] = lumi::body::bridgeFrom(ladeKoerperDatei(koerper));
            // das Spiel der Vorlage mit der gestimmten Tafel (34k-7d-4 (c): der Weg des Kerns, `zupfNote`)
            spiele[koerper] = spielMitTafel(koerper, inst);
        }
        const lumi::core_models::Bridge& steg = stege[koerper];
        const kz::PluckPerformance& spiel = spiele[koerper];
        int stegTaste = -1;
        const std::vector<Saite> saiten = saitenVon(f, stegTaste);
        REQUIRE(saiten.size() == f.saiten.size());

        // die Note, wie der Kern sie baut (gehalten ueber den ganzen Ton: ohne Daempfer); ihre Saiten, ihr Stegpunkt und ihr
        // Zupf gleich den Eingaben des Bezugs
        const kz::PluckNote note = kz::pluckNote(spiel, f.taste, -1, static_cast<int>(f.stufe), static_cast<long long>(kFrames), kFs);
        REQUIRE_MESSAGE(note.errorText.empty(), note.errorText);
        REQUIRE(note.strings.size() == saiten.size());
        CHECK(note.bridgeKey == stegTaste);
        CHECK(note.bridgeKey == f.stegpunkt);
        for (std::size_t i = 0; i < saiten.size(); ++i)
        {
            CAPTURE(i);
            CHECK(note.strings[i].values == saiten[i].werte);
            gleich(note.strings[i].length, saiten[i].laenge, "laenge");
        }
        gleich(note.pluck.place, f.zupf.at("ort"), "ort");
        gleich(note.pluck.displacement, f.zupf.at("auslenkung"), "auslenkung");
        gleich(note.pluck.angleDegrees, f.zupf.at("winkel"), "winkel");
        gleich(note.pluck.width, f.zupf.at("breite"), "breite");
        gleich(note.pluck.tempo, f.zupf.at("tempo"), "tempo");
        CHECK(note.pluck.tilt == f.zupf.at("neigung"));
        CHECK(note.pluck.tiltPerLevel == f.zupf.at("kipp"));

        kz::LoopJob a;
        a.strings = note.strings;
        a.pluck = note.pluck;
        double verstimmung = 0.0;  // Cent zwischen den Saiten eines im Einklang verstimmten Chors
        if (spiel.perString() && saiten.size() == 2)
        {
            std::size_t c = 0;
            for (std::size_t i = 0; i < spiel.stringSet.courses.size(); ++i)
                if (spiel.stringSet.courses[i].openNote <= f.taste) c = i;
            const kz::StringCourse& chor = spiel.stringSet.courses[c];
            if (chor.strings[1].octave == 0) verstimmung = 1200.0 * std::abs(std::log2(chor.strings[1].lengthFactor / chor.strings[0].lengthFactor));
        }
        a.bridge = &steg;
        a.points = {steg.pointFor(stegTaste)};
        REQUIRE(a.points.front() != nullptr);
        a.frames = kFrames;
        a.preRoll = kVorlauf;
        const auto t0 = std::chrono::steady_clock::now();
        const kz::LoopForce k = kz::computeLoop(a);
        const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

        // der Daempfer: dieselbe Streuung und dieselben Gewichte wie der Bezug (scipy nnls)
        CHECK(k.points.front().damper.spread == doctest::Approx(f.streuung).epsilon(1e-12));
        REQUIRE(f.daempfer.size() == k.points.front().damper.weights.size());
        double groesstesGewicht = 0.0;
        for (double x : f.daempfer) groesstesGewicht = std::max(groesstesGewicht, x);
        for (std::size_t j = 0; j < f.daempfer.size(); ++j)
        {
            CAPTURE(j);
            CHECK(std::abs(k.points.front().damper.weights[j] - f.daempfer[j]) <= 1e-9 * groesstesGewicht);
        }

        // die Teiltoene der Stegkraft senkrecht
        const double f0 = 440.0 * std::exp2((f.taste - 69) / 12.0);
        const std::vector<std::array<double, 3>> tt = teiltoene(k.points.front().vertical, f0);
        REQUIRE(tt.size() == f.teiltoene.size());
        // Gezaehlt werden Teiltoene bis 60 dB unter dem staerksten (frueh) — darunter liegt der Rauschboden der Messung
        // (Gitarre 83: Teilton 12 bei −168 dB, 156 dB unter dem Grundton).
        // - Lage ≤ 1 Cent (UL2 a erlaubt 3; gemessen S224 ≤ 0,91); in einem im Einklang verstimmten Chor dazu die Verstimmung:
        //   an hohen Teiltoenen trennt die Messung die zwei Gipfel und greift einen davon (Laute 65 Teilton 10: 4,36 Cent bei
        //   4 Cent Verstimmung).
        // - Pegel frueh bis 40 dB unter dem staerksten ≤ 1 dB, darunter ≤ 2 dB (der Kandidat S200 mit genauem Umlauf traf die
        //   Gitarre pp an Teilton 11, 51 dB darunter, auf 1,53 dB).
        // - Abklingen nach UL2 a: der Abfall frueh → spaet (Mitten 0,25 / 1,5 s) im Verhaeltnis zum Bezug in −30,1 … +26,2 %
        //   (HW1 a), wo der Bezug spaet nicht mehr als 60 dB unter frueh liegt (wie `gegen_zeitschritt` des Bezugs). Gemessen
        //   S224 hoechstens Cembalo 84 an den hohen Teiltoenen (+1,2 … +2,7 dB spaet, rund 6 % langsamer).
        // TL1 a (S231): wo der Bezug die Rechnung mit dem Filter der Tafel traegt (Laute, Oud mit zwei Saiten im Chor), gelten
        // die Teiltoene dieser Rechnung — die zwei Saiten haengen an Zehntel-Cent (laute_39 Teilton 11: ±0,15 Cent bewegen ihn
        // im Bezug um 37 dB); der Abstand zum genauen Umlauf nur als Meldung
        const bool mitFilter = !f.teiltoeneFilter.empty();
        const std::vector<std::array<double, 3>>& bt = mitFilter ? f.teiltoeneFilter : f.teiltoene;
        REQUIRE(bt.size() == tt.size());
        double staerkster = -1e300;
        for (const auto& t : bt) staerkster = std::max(staerkster, t[1]);
        double cent = 0.0, frueh = 0.0, spaet = 0.0, abklingen = 0.0, centGenau = 0.0, fruehGenau = 0.0;
        for (std::size_t n = 0; n < tt.size(); ++n)
        {
            if (bt[n][1] < staerkster - 60.0) continue;
            CAPTURE(n + 1);
            const double dc = std::abs(1200.0 * std::log2(tt[n][0] / bt[n][0]));
            const double df = std::abs(tt[n][1] - bt[n][1]);
            CHECK(dc <= 1.0 + verstimmung);
            CHECK(df <= (bt[n][1] >= staerkster - 40.0 ? 1.0 : 2.0));
            cent = std::max(cent, dc);
            frueh = std::max(frueh, df);
            centGenau = std::max(centGenau, std::abs(1200.0 * std::log2(tt[n][0] / f.teiltoene[n][0])));
            fruehGenau = std::max(fruehGenau, std::abs(tt[n][1] - f.teiltoene[n][1]));
            if (bt[n][2] > bt[n][1] - 60.0)
            {
                const double abfallBezug = bt[n][1] - bt[n][2], abfall = tt[n][1] - tt[n][2];
                const double prozent = 100.0 * (abfall / abfallBezug - 1.0);
                CHECK(prozent >= mu::kDecayLowerLimit);
                CHECK(prozent <= mu::kDecayUpperLimit);
                spaet = std::max(spaet, std::abs(tt[n][2] - bt[n][2]));
                abklingen = std::max(abklingen, std::abs(prozent));
            }
        }
        if (mitFilter) MESSAGE(f.name << ": Teiltoene gegen den genauen Umlauf (nur Meldung) " << centGenau << " Cent, frueh " << fruehGenau << " dB");
        // Der Pegel der Kraft (PK1 a, S224): ueber das ganze Band traegt ihn im Bezug die statische Last unter 20 Hz (die
        // Gerade ω − i s₀; an der Gitarre 1–3 s 21–40 dB ueber dem Band 20 Hz – 20 kHz), auch der Kandidat S200 lag dort 2–13 dB
        // daneben bei gleicher Lautheit am Hoerort — nur als Meldung. Geprueft wird der Pegel im Band.
        const double v = kVorlauf;
        const std::array<double, 3> kraft = {rmsDb(k.points.front().vertical, v, v + 0.1), rmsDb(k.points.front().vertical, v, v + 1.0), rmsDb(k.points.front().vertical, 1.0, 3.0)};
        const std::array<double, 3> kraftband = {bandDb(k.points.front().vertical, v, v + 0.1), bandDb(k.points.front().vertical, v, v + 1.0), bandDb(k.points.front().vertical, 1.0, 3.0)};
        for (std::size_t j = 0; j < 3; ++j)
        {
            CAPTURE(j);
            CHECK(std::abs(kraftband[j] - f.kraftband[j]) <= kBandGrenzeDb[j]);
        }
        // ZT1 a: ueber 4 kHz frueh — dort lag die Kraft mit z(ω) in der Quelle und festem z am Steg bis +2 dB daneben
        REQUIRE(f.hatKraftoben);
        std::ostringstream oben;
        for (std::size_t j = 0; j < kObenBaender.size(); ++j)
        {
            CAPTURE(j);
            const double d = bandDb(k.points.front().vertical, v, v + 0.4, kObenBaender[j][0], kObenBaender[j][1]) - f.kraftoben[j];
            const bool zaehlt = f.kraftoben[j] >= f.kraftband[1] - kObenAbstandDb;
            if (zaehlt) CHECK(std::abs(d) <= kObenGrenzeDb);
            oben << " " << d << (zaehlt ? "" : " (leise)");
        }
        MESSAGE(f.name << ": " << saiten.size() << " Saite(n), " << tt.size() << " Teiltoene, gezaehlt groesster Betrag " << cent << " Cent, Pegel frueh "
                       << frueh << " dB, spaet " << spaet << " dB, Abklingen " << abklingen << " % | Kraft im Band gegen den Bezug " << kraftband[0] - f.kraftband[0] << " / "
                       << kraftband[1] - f.kraftband[1] << " / " << kraftband[2] - f.kraftband[2] << " dB (ganzes Band "
                       << kraft[0] - f.kraft[0] << " / " << kraft[1] - f.kraft[1] << " / " << kraft[2] - f.kraft[2] << ") | ueber 4 kHz frueh"
                       << oben.str() << " dB | " << sek << " s");
        if (std::getenv("LUMIVIZ_34K7D4_TEILTOENE") != nullptr)
        {
            std::ostringstream b;
            for (const auto [lo, hi] : {std::pair{20.0, 100.0}, std::pair{100.0, 300.0}, std::pair{300.0, 1000.0}, std::pair{1000.0, 5000.0}, std::pair{5000.0, 20000.0}})
                b << " " << lo << "-" << hi << ": " << rmsDb(imBand(k.points.front().vertical, lo, hi, true), 1.0, 3.0);
            MESSAGE("    1-3 s je Band" << b.str() << " dB | Mittel 1-2 s " << [&] {
                double m = 0.0;
                for (std::size_t i = 48000; i < 96000; ++i) m += k.points.front().vertical[i];
                return m / 48000.0;
            }() << " N, 3-3,75 s " << [&] {
                double m = 0.0;
                for (std::size_t i = 144000; i < kFrames; ++i) m += k.points.front().vertical[i];
                return m / static_cast<double>(kFrames - 144000);
            }() << " N");
            for (std::size_t n = 0; n < tt.size(); ++n)
                MESSAGE("    " << n + 1 << ": " << f.teiltoene[n][0] << " Hz  Bezug " << f.teiltoene[n][1] << " / " << f.teiltoene[n][2]
                               << " dB  Schleife " << tt[n][1] - f.teiltoene[n][1] << " / " << tt[n][2] - f.teiltoene[n][2] << " dB, "
                               << 1200.0 * std::log2(tt[n][0] / f.teiltoene[n][0]) << " Cent");
        }
        ++gerechnet;
    }
    CHECK(gerechnet == 22);
}

// ---------------------------------------------------------------- 34k-7d-4 (d): Hoerort und Lautheit

TEST_CASE("InstrumentModels 34k-7d-4 Hoerort und Lautheit gegen den Bezug")
{
    // Der Weg des Programms bis zum Druck: der Kern rechnet die Note mit dem Koerper im Auftrag (`ZupfKern::rechneAmSteg`,
    // Steg aus der Koerperdatei ueber `stegAus`), die Kraft wird mit der Antwort des Bodens gefaltet (`loop::alleModen`,
    // `loop::bodenAntwort`: alle Moden samt gezogenem statistischem Teil, bis −60 dB, mit Vorlauf VB1 a). Die Note beginnt 18 ms nach dem
    // Anfang, so setzt der Ton mit `kz::kVorlauf` (2 ms) bei 20 ms ein wie im Bezug. Gemessen wie der Bezug
    // (`momentaryMaxWieBezug`) an allen Hoerorten des Koerpers — das Programm hoert davon links und rechts (SB1 a).
    // GH1 a (S225): der Druck dazu genau auf ω − i s₀ wie der Bezug, einmal mit der Abstrahlung des Hoerorts (dagegen der Weg des
    // Programms: dieselbe Kraft, also prueft es nur die Antwort des Bodens und die Faltung) und einmal mit der ueber 1/3 Oktave
    // geglaetteten (dagegen der Bezug: prueft die Kraft). Am genauen Hoerort haengt die Lautheit an Bruchteilen eines Cents — der
    // Bezug selbst aendert sie am Cembalo 84 um bis 0,95 LU, wenn die Saite um 2 Cent verstimmt wird
    // (`proben/2026-11-28_S225_empfindlichkeit.txt`). `LUMIVIZ_34K7D4_HOERORT=1` meldet dazu das Umlauf-Filter je Band.
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    struct Koerperteile
    {
        std::shared_ptr<const lumi::core_models::Bridge> steg;
        lumi::body::Body koerper;
        std::vector<lumi::body::ModeInBody> moden;
        double laengeS = 0.0;
        std::unique_ptr<kz::PluckCore> kern;
        double ausgangBezug = 1.0;
    };
    std::map<std::string, Koerperteile> teile;
    const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
    REQUIRE(versatz + std::llround(kz::kPreRoll * kFs) == std::llround(kVorlauf * kFs));  // 864 + 96 = 960 Werte
    int gerechnet = 0;
    for (const Fall& f : liesBezug())
    {
        CAPTURE(f.name);
        REQUIRE(f.hatHoerort);
        REQUIRE(f.hatHoerortGlatt);
        const std::string name = koerperName(f.instrument);
        if (!teile.count(name))
        {
            Koerperteile t;
            t.koerper = ladeKoerperDatei(name);
            t.steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(t.koerper));
            t.moden = lumi::loop::allModes(t.koerper);
            t.laengeS = lumi::body::responseLengthS(t.moden);
            kz::PluckPerformance spiel = spielMitTafel(name, inst);
            spiel.sympatheticResonance = kz::SympatheticResonance::None;  // der Bezug dieser Faelle rechnet die gespielte(n) Saite(n) allein
            spiel.impulseMomentum = 0.0;                       // ohne Tastenstoss (34k-7d-6 prueft ihn eigens)
            t.ausgangBezug = spiel.outputReference > 0.0 ? spiel.outputReference : 1.0;
            t.kern = std::make_unique<kz::PluckCore>(spiel);
            teile.emplace(name, std::move(t));
        }
        const Koerperteile& t = teile.at(name);

        // die Note, gehalten ueber den ganzen Ton (ohne Daempfer wie der Bezug)
        lumi::core_models::ToneJob auftrag = lumi::core_models::singleNote(f.taste, 440.0 * std::exp2((f.taste - 69) / 12.0), static_cast<int>(f.stufe),
                                                                static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
        auftrag.notes.front().start = versatz;
        auftrag.notes.front().end = versatz + static_cast<lumi::core_models::Frames>(kFrames);
        auftrag.bridge = t.steg;
        REQUIRE(lumi::core_models::checkJob(auftrag).empty());
        std::vector<lumi::core_models::BridgeForce> kraefte;
        t.kern->computeAtBridge(auftrag, kraefte, nullptr);
        REQUIRE(kraefte.size() == 1);
        const int punkt = lumi::loop::bridgePointOf(t.koerper, kraefte.front().key);
        REQUIRE(punkt >= 0);
        CHECK(kraefte.front().key == f.stegpunkt);
        std::vector<double> kraft(kraefte.front().force.size());
        for (std::size_t i = 0; i < kraft.size(); ++i) kraft[i] = static_cast<double>(kraefte.front().force[i]) * t.ausgangBezug;

        // der Druck je Hoerort
        std::vector<std::vector<double>> druck;
        for (std::size_t h = 0; h < t.koerper.listeningPoints.size(); ++h)
        {
            // die Antwort mit ihrem Vorlauf (VB1 a): die Faltung ab dem Beginn der Kraft
            const std::vector<double> antwort = lumi::loop::soundboardResponse(t.moden, static_cast<std::size_t>(punkt), h, static_cast<int>(kFs), t.laengeS);
            std::vector<double> p = lumi::core_models::convolve(lumi::core_models::fft(), kraft, antwort);
            p.erase(p.begin(), p.begin() + static_cast<std::ptrdiff_t>(lumi::loop::soundboardPreRoll(static_cast<int>(kFs))));
            p.resize(kFrames);
            druck.push_back(std::move(p));
        }
        if (const char* ordner = std::getenv("LUMIVIZ_34K7D4_KRAFT"))
        {
            // die Stegkraft des Kerns (N, 48 kHz, ab dem Anfang wie der Bezug) als Rohdatei <fall>.f64 fuer Proben in Python
            std::ofstream aus(std::filesystem::path(ordner) / (f.name + ".f64"), std::ios::binary);
            REQUIRE(aus.good());
            aus.write(reinterpret_cast<const char*>(kraft.data()), static_cast<std::streamsize>(kraft.size() * sizeof(double)));
        }
        // der Druck genau im Spektrum auf der Geraden ω − i s₀ (4 s, s₀ = 2 1/s), ohne Raster und ohne Kuerzen der Antwort
        std::vector<std::vector<double>> genau, glatt;
        {
            const std::size_t N = static_cast<std::size_t>(4.0 * kFs);
            const double s0 = 2.0;
            std::vector<double> x(N, 0.0);
            for (std::size_t i = 0; i < kraft.size() && i < N; ++i) x[i] = kraft[i] * std::exp(-s0 * static_cast<double>(i) / kFs);
            std::vector<std::complex<double>> X(N / 2 + 1);
            lumi::core_models::fft().forward(x, X);
            const auto zurueck = [&](std::vector<std::complex<double>>& P) {
                std::vector<double> p(N);
                lumi::core_models::fft().backward(P, p);
                for (std::size_t i = 0; i < N; ++i) p[i] *= std::exp(s0 * static_cast<double>(i) / kFs);
                p.resize(kFrames);
                return p;
            };
            for (std::size_t h = 0; h < t.koerper.listeningPoints.size(); ++h)
            {
                std::vector<std::complex<double>> H(X.size());
                constexpr std::size_t kBlock = 2048;
                lumi::core_models::parallelJe((X.size() + kBlock - 1) / kBlock, [&](std::size_t block) {
                    for (std::size_t k = block * kBlock; k < std::min(X.size(), (block + 1) * kBlock); ++k)
                    {
                        const std::complex<double> w(2.0 * std::numbers::pi * static_cast<double>(k) * kFs / static_cast<double>(N), -s0);
                        for (const lumi::body::ModeInBody& m : t.moden)
                        {
                            if (static_cast<std::size_t>(punkt) >= m.atBridgePoint.size() || h >= m.radiation.size()) continue;
                            const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
                            H[k] += m.verticalAt(static_cast<std::size_t>(punkt)) * m.radiation[h] * (-w * w) /
                                    (wn * wn - w * w + std::complex<double>(0.0, 1.0) * m.lossFactor * wn * w);
                        }
                    }
                });
                // GH1 a: |H| als Leistungsmittel ueber die Werte von f · 2^(−1/6) bis f · 2^(1/6), nullphasig (wie `glatte_abstrahlung`)
                std::vector<double> summe(X.size() + 1, 0.0);
                for (std::size_t k = 0; k < X.size(); ++k) summe[k + 1] = summe[k] + std::norm(H[k]);
                std::vector<std::complex<double>> P(X.size()), G(X.size());
                for (std::size_t k = 0; k < X.size(); ++k)
                {
                    const auto i0 = static_cast<std::size_t>(std::ceil(static_cast<double>(k) * std::exp2(-1.0 / 6.0)));
                    const auto i1 = std::min(X.size(), static_cast<std::size_t>(std::floor(static_cast<double>(k) * std::exp2(1.0 / 6.0))) + 1);
                    P[k] = X[k] * H[k];
                    G[k] = X[k] * std::sqrt(std::max(0.0, summe[i1] - summe[i0]) / static_cast<double>(i1 - i0));
                }
                genau.push_back(zurueck(P));
                glatt.push_back(zurueck(G));
            }
        }
        if (std::getenv("LUMIVIZ_34K7D4_HOERORT") != nullptr)
        {
            {
                // der Betrag des Umlauf-Filters der ersten Saite gegen den genauen Umlauf, je Band: dB je Umlauf und
                // aufsummiert ueber 0,4 s (f₀ · 0,4 Umlaeufe) — positiv = das Filter verliert weniger
                const kz::PluckNote note = kz::pluckNote(spielMitTafel(name, inst), f.taste, -1, static_cast<int>(f.stufe), static_cast<long long>(kFrames), kFs);
                REQUIRE(note.errorText.empty());
                const kz::LoopString& sa = note.strings.front();
                const double f0 = lumi::core_models::roundtrip::fundamentalOfString(sa.values, sa.length);
                std::ostringstream b;
                for (const double hz : {500.0, 1000.0, 2000.0, 4000.0, 6000.0, 8000.0, 10000.0, 12000.0, 16000.0, 20000.0})
                {
                    const double filter = std::abs(sa.filter.response(2.0 * std::numbers::pi * hz / kTakt));
                    const double soll = lumi::core_models::roundtrip::roundTripOfString(sa.values, sa.length, hz).magnitude;
                    const double db = 20.0 * std::log10(filter / soll);
                    b << " " << hz << ": " << db << " / " << db * f0 * 0.4;
                }
                MESSAGE("    Umlauf-Filter gegen genau (dB je Umlauf / in 0,4 s), f0 " << f0 << " Hz:" << b.str());
                // je Saite der Verlust je Umlauf an den Teiltoenen 1-12: Filter gegen genau in Prozent (positiv = verliert mehr)
                for (std::size_t s = 0; s < note.strings.size(); ++s)
                {
                    const kz::LoopString& saite = note.strings[s];
                    const double grund = lumi::core_models::roundtrip::fundamentalOfString(saite.values, saite.length);
                    std::ostringstream v;
                    for (int n = 1; n <= 12; ++n)
                    {
                        const double hz = grund * n;
                        const double filter = std::log(std::abs(saite.filter.response(2.0 * std::numbers::pi * hz / kTakt)));
                        v << " " << n << ": " << 100.0 * (filter / std::log(lumi::core_models::roundtrip::roundTripOfString(saite.values, saite.length, hz).magnitude) - 1.0);
                    }
                    MESSAGE("    Saite " << s << ", " << grund << " Hz, Verlust je Umlauf gegen genau (%):" << v.str());
                }
            }
        }
        const auto abfallVon = [](const std::vector<std::vector<double>>& p) { return rmsDbKanaele(p, 1.0, 2.0) - rmsDbKanaele(p, kVorlauf, kVorlauf + 0.4); };
        const double lufs = momentaryMaxWieBezug(druck), abfall = abfallVon(druck);
        const double wegLufs = lufs - momentaryMaxWieBezug(genau), wegAbfall = abfall - abfallVon(genau);
        const double dLufs = momentaryMaxWieBezug(glatt) - f.hoerortGlatt[0], dAbfall = abfallVon(glatt) - f.hoerortGlatt[1];
        CHECK(std::abs(wegLufs) <= kWegGrenzeLu);
        CHECK(std::abs(dLufs) <= (f.instrument == "gitarre" ? 0.01 : 0.05));
        CHECK(std::abs(dAbfall) <= 0.3);
        MESSAGE(f.name << ": " << druck.size() << " Hoerort(e), geglaettet gegen den Bezug " << dLufs << " LU, 1-2 s gegen 0-0,4 s " << dAbfall
                       << " dB | Weg des Programms gegen genau " << wegLufs << " LU, " << wegAbfall << " dB | am Hoerort " << lufs
                       << " LUFS, gegen den Bezug " << lufs - f.hoerort[0] << " LU, " << abfall - f.hoerort[1] << " dB (nur Meldung)");
        ++gerechnet;
    }
    CHECK(gerechnet == 22);
}

// ---------------------------------------------------------------- 34k-7d-5: Mitschwingen

namespace
{
/// Ein Fall von `werte/zupf_mitschwingen.txt` (`proben/2026-11-30_S227_bezug_mitschwingen.py`).
struct MitFall
{
    std::string name, instrument;
    int taste = 0, gezupft = 0;
    kz::Pedals pedale{0, 0, 0, 0, 0, 0, 0};  ///< nur `zupf_pedale.txt`
    struct Frei
    {
        int stegpunkt = 0;
        double laenge = 0.0, zug = 0.0, masse = 0.0;
    };
    std::vector<Frei> frei;
    struct Punkt
    {
        int taste = 0;
        std::array<double, 2> band{};   ///< 0–1 / 1–3 s
        std::array<double, 3> oben{};   ///< 4–8 / 8–12 / 12–20 kHz frueh
        std::array<double, 2> filter{}; ///< wie `band`, mit dem Filter der Tafel statt des genauen Umlaufs (`zupf_pedale.txt`)
    };
    bool hatFilter = false;
    std::vector<Punkt> punkte;
    std::vector<std::array<double, 3>> teiltoene;
    std::array<double, 2> hoerort{}, hoerortGlatt{};
};

std::vector<MitFall> liesMitschwingen(const char* name)
{
    std::ifstream f(testpfade::ordner() / "werte" / name);
    REQUIRE(f.good());
    std::vector<MitFall> faelle;
    std::string zeile, w;
    while (std::getline(f, zeile))
    {
        if (zeile.empty() || zeile[0] == '#') continue;
        std::istringstream z(zeile);
        std::string art;
        z >> art;
        if (art == "fall")
        {
            MitFall x;
            z >> x.name >> x.instrument >> w >> x.taste >> w >> x.gezupft;
            faelle.push_back(x);
            continue;
        }
        REQUIRE(!faelle.empty());
        MitFall& m = faelle.back();
        if (art == "pedale")
        {
            for (int& p : m.pedale) z >> p;
        }
        else if (art == "frei")
        {
            MitFall::Frei x;
            z >> w >> x.stegpunkt >> w >> x.laenge >> w >> x.zug >> w >> x.masse;
            m.frei.push_back(x);
        }
        else if (art == "punkt")
        {
            MitFall::Punkt p;
            z >> p.taste >> p.band[0] >> p.band[1] >> p.oben[0] >> p.oben[1] >> p.oben[2];
            m.punkte.push_back(p);
        }
        else if (art == "punktfilter")
        {
            int taste = 0;
            std::array<double, 2> x{};
            z >> taste >> x[0] >> x[1];
            const auto it = std::find_if(m.punkte.begin(), m.punkte.end(), [&](const MitFall::Punkt& p) { return p.taste == taste; });
            REQUIRE(it != m.punkte.end());
            it->filter = x;
            m.hatFilter = true;
        }
        else if (art == "teilton")
        {
            int n = 0;
            std::array<double, 3> x{};
            z >> n >> x[0] >> x[1] >> x[2];
            m.teiltoene.push_back(x);
        }
        else if (art == "hoerort") z >> m.hoerort[0] >> m.hoerort[1];
        else if (art == "hoerortglatt") z >> m.hoerortGlatt[0] >> m.hoerortGlatt[1];
        REQUIRE_FALSE(z.fail());
    }
    return faelle;
}
}  // namespace

TEST_CASE("InstrumentModels 34k-7d-5 Mitschwingen gegen den Bezug")
{
    // Der Weg des Programms bis zur Kraft je Stegpunkt (`ZupfKern::rechneAmSteg` mit dem Koerper im Auftrag), gegen den Bezug mit
    // denselben mitschwingenden Saiten (GZ3 a, GZ8 a): die Auswahl der Saiten, die Kraft an jedem Punkt, die Teiltoene am
    // gespielten Punkt, die Lautheit am Hoerort mit geglaetteter Abstrahlung (GH1 a; je Punkt und Hoerort ein Kanal).
    // Schwellen wie in 7d-4; an den Punkten der mitschwingenden Saiten 0,3 statt 0,1 dB in 0-1 s (gemessen S227 ≤ 0,25 dB, Harfe 72
    // am Punkt 84, 26 dB unter dem gespielten: eine leere Saite antwortet auf Teiltoene, die fast ihre eigenen treffen, dort
    // haengt sie staerker an Lage und Verlust des Umlauf-Filters); Punkte mehr als 40 dB unter dem lautesten sind nur Meldung.
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
    int gerechnet = 0;
    std::vector<MitFall> faelle = liesMitschwingen("zupf_mitschwingen.txt");
    REQUIRE(faelle.size() == 6u);
    // 34k-7d-6 (PD1 a bis PD4 a): dazu die Harfe mit Pedalstellungen (`proben/2026-11-30_S228_bezug_pedale.py`)
    for (MitFall& f : liesMitschwingen("zupf_pedale.txt")) faelle.push_back(std::move(f));
    for (const MitFall& f : faelle)
    {
        CAPTURE(f.name);
        const std::string name = koerperName(f.instrument);
        const lumi::body::Body koerper = ladeKoerperDatei(name);
        const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
        const std::vector<lumi::body::ModeInBody> moden = lumi::loop::allModes(koerper);
        kz::PluckPerformance spiel = spielMitTafel(name, inst);
        spiel.pedals = f.pedale;
        const kz::PluckCore kern(spiel);
        const double bezug = spiel.outputReference > 0.0 ? spiel.outputReference : 1.0;

        // die Auswahl der mitschwingenden Saiten
        const std::vector<kz::FreeString> frei = kz::freeStrings(spiel, f.taste, -1);
        REQUIRE(frei.size() == f.frei.size());
        for (std::size_t i = 0; i < frei.size(); ++i)
        {
            CAPTURE(i);
            CHECK(frei[i].bridgeKey == f.frei[i].stegpunkt);
            CHECK_FALSE(frei[i].stringIndex.plucked);
            CHECK(frei[i].stringIndex.damperStart < 0);  // NF1 a
            gleich(frei[i].stringIndex.length, f.frei[i].laenge, "laenge");
            gleich(frei[i].stringIndex.values.tension, f.frei[i].zug, "T");
            gleich(frei[i].stringIndex.values.mass, f.frei[i].masse, "m");
        }

        lumi::core_models::ToneJob auftrag = lumi::core_models::singleNote(f.taste, 440.0 * std::exp2((f.taste - 69) / 12.0), 0,
                                                                static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
        auftrag.notes.front().start = versatz;
        auftrag.notes.front().end = versatz + static_cast<lumi::core_models::Frames>(kFrames);
        auftrag.bridge = steg;
        std::vector<lumi::core_models::BridgeForce> kraefte;
        const auto t0 = std::chrono::steady_clock::now();
        kern.computeAtBridge(auftrag, kraefte, nullptr);
        const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        REQUIRE(kraefte.size() == f.punkte.size());
        std::vector<std::vector<double>> kraft;
        for (const lumi::core_models::BridgeForce& k : kraefte)
        {
            kraft.emplace_back(k.force.size());
            for (std::size_t i = 0; i < k.force.size(); ++i) kraft.back()[i] = static_cast<double>(k.force[i]) * bezug;
        }

        // die Kraft je Stegpunkt
        double lautester = -1e300;
        for (const MitFall::Punkt& p : f.punkte) lautester = std::max(lautester, p.band[0]);
        std::array<double, 2> groesste{}, groessteFilter{};
        std::array<double, 3> oben{};
        const double v = kVorlauf;
        for (std::size_t p = 0; p < kraft.size(); ++p)
        {
            CAPTURE(p);
            CHECK(kraefte[p].key == f.punkte[p].taste);
            const std::array<double, 2> d = {bandDb(kraft[p], v, v + 1.0) - f.punkte[p].band[0], bandDb(kraft[p], 1.0, 3.0) - f.punkte[p].band[1]};
            const bool zaehlt = f.punkte[p].band[0] >= lautester - 40.0;
            if (zaehlt)
            {
                // S228: mit Pedalen koennen zwei Saiten im Einklang haengen — ihre Punkte bewegen sich mit Zehntel-Cent um dB. Die
                // Abweichung vom genauen Umlauf ist die des Filters (`proben/2026-11-30_S228_pedale_einklang.txt`); geprueft wird dort
                // die Schleife gegen die geschlossene Rechnung mit dem Filter der Tafel
                if (p == 0 || !f.hatFilter)
                {
                    CHECK(std::abs(d[0]) <= (p == 0 ? kBandGrenzeDb[1] : 0.3));
                    CHECK(std::abs(d[1]) <= kBandGrenzeDb[2]);
                }
                if (f.hatFilter)
                {
                    const std::array<double, 2> df = {bandDb(kraft[p], v, v + 1.0) - f.punkte[p].filter[0], bandDb(kraft[p], 1.0, 3.0) - f.punkte[p].filter[1]};
                    CHECK(std::abs(df[0]) <= 0.1);
                    CHECK(std::abs(df[1]) <= 0.1);
                    for (std::size_t j = 0; j < 2; ++j) groessteFilter[j] = std::max(groessteFilter[j], std::abs(df[j]));
                }
                for (std::size_t j = 0; j < 2; ++j) groesste[j] = std::max(groesste[j], std::abs(d[j]));
            }
            if (std::getenv("LUMIVIZ_34K7D5_PUNKTE") != nullptr)
                MESSAGE("    Punkt " << kraefte[p].key << ": " << f.punkte[p].band[0] << " / " << f.punkte[p].band[1] << " dB, Kern " << d[0] << " / " << d[1]
                                     << (zaehlt ? "" : " (leise)"));
            for (std::size_t j = 0; p == 0 && j < kObenBaender.size(); ++j)
            {
                oben[j] = bandDb(kraft[p], v, v + 0.4, kObenBaender[j][0], kObenBaender[j][1]) - f.punkte[p].oben[j];
                if (f.punkte[p].oben[j] >= f.punkte[p].band[0] - kObenAbstandDb) CHECK(std::abs(oben[j]) <= kObenGrenzeDb);
            }
        }

        // die Teiltoene am gespielten Punkt
        const std::vector<std::array<double, 3>> tt = teiltoene(kraft.front(), 440.0 * std::exp2((f.taste - 69) / 12.0));
        REQUIRE(tt.size() == f.teiltoene.size());
        double staerkster = -1e300, cent = 0.0, frueh = 0.0, spaet = 0.0;
        for (const auto& t : f.teiltoene) staerkster = std::max(staerkster, t[1]);
        for (std::size_t n = 0; n < tt.size(); ++n)
        {
            if (f.teiltoene[n][1] < staerkster - 60.0) continue;
            CAPTURE(n + 1);
            const double dc = std::abs(1200.0 * std::log2(tt[n][0] / f.teiltoene[n][0])), df = std::abs(tt[n][1] - f.teiltoene[n][1]);
            CHECK(dc <= 1.0);
            CHECK(df <= (f.teiltoene[n][1] >= staerkster - 40.0 ? 1.0 : 2.0));
            cent = std::max(cent, dc);
            frueh = std::max(frueh, df);
            if (f.teiltoene[n][2] > f.teiltoene[n][1] - 60.0) spaet = std::max(spaet, std::abs(tt[n][2] - f.teiltoene[n][2]));
        }

        // der Druck auf ω − i s₀ wie in 7d-4 (d): genau (alle Punkte zusammen, nur Meldung) und geglaettet je Punkt
        constexpr std::size_t N = 192000;
        const double s0 = 2.0;
        const std::size_t orte = koerper.listeningPoints.size();
        std::vector<std::vector<std::complex<double>>> summe(orte, std::vector<std::complex<double>>(N / 2 + 1));
        std::vector<std::vector<double>> genau, glatt;
        const auto zurueck = [&](std::vector<std::complex<double>>& X) {
            std::vector<double> p(N);
            lumi::core_models::fft().backward(X, p);
            for (std::size_t i = 0; i < N; ++i) p[i] *= std::exp(s0 * static_cast<double>(i) / kFs);
            p.resize(kFrames);
            return p;
        };
        for (std::size_t p = 0; p < kraft.size(); ++p)
        {
            const int punkt = lumi::loop::bridgePointOf(koerper, kraefte[p].key);
            REQUIRE(punkt >= 0);
            std::vector<double> x(N, 0.0);
            for (std::size_t i = 0; i < kraft[p].size() && i < N; ++i) x[i] = kraft[p][i] * std::exp(-s0 * static_cast<double>(i) / kFs);
            std::vector<std::complex<double>> X(N / 2 + 1);
            lumi::core_models::fft().forward(x, X);
            std::vector<std::vector<std::complex<double>>> H(orte, std::vector<std::complex<double>>(X.size()));
            constexpr std::size_t kBlock = 2048;
            lumi::core_models::parallelJe((X.size() + kBlock - 1) / kBlock, [&](std::size_t block) {
                for (std::size_t k = block * kBlock; k < std::min(X.size(), (block + 1) * kBlock); ++k)
                {
                    const std::complex<double> w(2.0 * std::numbers::pi * static_cast<double>(k) * kFs / static_cast<double>(N), -s0);
                    for (const lumi::body::ModeInBody& m : moden)
                    {
                        const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
                        const std::complex<double> c = m.verticalAt(static_cast<std::size_t>(punkt)) * (-w * w) /
                                                       (wn * wn - w * w + std::complex<double>(0.0, 1.0) * m.lossFactor * wn * w);
                        for (std::size_t h = 0; h < orte; ++h) H[h][k] += c * m.radiation[h];
                    }
                }
            });
            for (std::size_t h = 0; h < orte; ++h)
            {
                std::vector<double> kum(X.size() + 1, 0.0);
                for (std::size_t k = 0; k < X.size(); ++k) kum[k + 1] = kum[k] + std::norm(H[h][k]);
                std::vector<std::complex<double>> Gl(X.size());
                for (std::size_t k = 0; k < X.size(); ++k)
                {
                    const auto i0 = static_cast<std::size_t>(std::ceil(static_cast<double>(k) * std::exp2(-1.0 / 6.0)));
                    const auto i1 = std::min(X.size(), static_cast<std::size_t>(std::floor(static_cast<double>(k) * std::exp2(1.0 / 6.0))) + 1);
                    summe[h][k] += X[k] * H[h][k];
                    Gl[k] = X[k] * std::sqrt(std::max(0.0, kum[i1] - kum[i0]) / static_cast<double>(i1 - i0));
                }
                glatt.push_back(zurueck(Gl));
            }
        }
        for (auto& X : summe) genau.push_back(zurueck(X));
        const auto abfallVon = [](const std::vector<std::vector<double>>& p) { return rmsDbKanaele(p, 1.0, 2.0) - rmsDbKanaele(p, kVorlauf, kVorlauf + 0.4); };
        const double dLufs = momentaryMaxWieBezug(glatt) - f.hoerortGlatt[0], dAbfall = abfallVon(glatt) - f.hoerortGlatt[1];
        CHECK(std::abs(dLufs) <= (f.instrument == "gitarre" ? 0.01 : 0.05));
        CHECK(std::abs(dAbfall) <= 0.3);
        MESSAGE(f.name << ": " << kraft.size() << " Punkte, " << frei.size() << " frei | Kraft je Punkt groesste Abweichung " << groesste[0] << " / " << groesste[1]
                       << " dB (0-1 / 1-3 s), gegen das Filter der Tafel " << groessteFilter[0] << " / " << groessteFilter[1] << " dB, ueber 4 kHz " << oben[0] << " " << oben[1] << " " << oben[2] << " | Teiltoene " << cent << " Cent, frueh " << frueh
                       << " dB, spaet " << spaet << " dB | geglaettet " << dLufs << " LU, " << dAbfall << " dB | genau (nur Meldung) "
                       << momentaryMaxWieBezug(genau) - f.hoerort[0] << " LU, " << abfallVon(genau) - f.hoerort[1] << " dB | Nachklang "
                       << static_cast<double>(kern.tail(auftrag, 60 * 48000)) / kFs << " s | " << sek << " s Rechenzeit fuer 3,75 s");
        ++gerechnet;
    }
    CHECK(gerechnet == 11);
}

TEST_CASE("InstrumentModels 34k-7d-5 Mitschwingen: Auswahl je Instrument, ohne Steg, Notenende (NF1 a)")
{
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const kz::PluckPerformance harfe = spielMitTafel("concert_harp", inst), gitarre = spielMitTafel("classical_guitar", inst);
    CHECK(kz::freeStrings(spielMitTafel("harpsichord", inst), 60, -1).empty());
    // die Harfe (PD2 a): an C♯ liegt in C-Dur keine Saite im Einklang, in der Quinte oder der Quarte
    const auto tasten = [](const std::vector<kz::FreeString>& f) {
        std::vector<int> t;
        for (const kz::FreeString& x : f) t.push_back(x.bridgeKey);
        return t;
    };
    CHECK(kz::freeStrings(harfe, 61, -1).empty());
    CHECK(tasten(kz::freeStrings(harfe, 60, -1)).size() == 19u);
    for (const int t : tasten(kz::freeStrings(harfe, 60, -1)))
    {
        CAPTURE(t);
        const int halb = (t % 12 + 12) % 12;
        CHECK((halb == 0 || halb == 5 || halb == 7));  // C, F, G
        CHECK(t != 60);
    }
    // die Gitarre: alle Saiten ausser der gespielten, auch wenn die Note eine andere Saite nennt (ZK2 a)
    CHECK(tasten(kz::freeStrings(gitarre, 57, -1)) == std::vector<int>{40, 45, 50, 59, 64});
    CHECK(tasten(kz::freeStrings(gitarre, 57, 2)) == std::vector<int>{40, 45, 55, 59, 64});

    // ohne Steg: eine Kraft, wie ohne Mitschwingen; mit Steg: je Punkt eine, `rechne` gibt die Summe
    kz::PluckPerformance allein = gitarre;
    allein.sympatheticResonance = kz::SympatheticResonance::None;
    const kz::PluckCore mit(gitarre), ohne(allein);
    lumi::core_models::ToneJob a = lumi::core_models::singleNote(57, 220.0, 0, 9600, 48000, kFs);
    std::vector<lumi::core_models::BridgeForce> kMit, kOhne;
    mit.computeAtBridge(a, kMit);
    ohne.computeAtBridge(a, kOhne);
    REQUIRE(kMit.size() == 1u);
    CHECK(kMit.front().force == kOhne.front().force);
    CHECK(mit.tail(a, 1 << 22) == ohne.tail(a, 1 << 22));
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(ladeKoerperDatei("classical_guitar")));
    a.bridge = steg;
    mit.computeAtBridge(a, kMit);
    ohne.computeAtBridge(a, kOhne);
    REQUIRE(kMit.size() == 6u);
    REQUIRE(kOhne.size() == 1u);
    CHECK(kMit.front().key == 55);
    std::vector<float> ton;
    mit.compute(a, ton);
    std::vector<float> summe(ton.size(), 0.0f);
    for (const lumi::core_models::BridgeForce& k : kMit)
        for (std::size_t i = 0; i < summe.size(); ++i) summe[i] += k.force[i];
    CHECK(ton == summe);
    // NF1 a: nach dem Ende der Note (0,2 s, gedaempft in 80 ms) traegt die Kraft der freien Saiten noch, die der gespielten
    // faellt; der Nachklang reicht entsprechend weiter
    const auto pegel = [&](const std::vector<float>& k, double von) {
        std::vector<double> d(k.begin(), k.end());
        return bandDb(d, von, von + 0.2);
    };
    double freiLaut = -1e300;
    for (std::size_t p = 1; p < kMit.size(); ++p) freiLaut = std::max(freiLaut, pegel(kMit[p].force, 0.5));
    MESSAGE("nach dem Notenende (0,5-0,7 s): gespielt allein " << pegel(kOhne.front().force, 0.5) << " dB, mit " << pegel(kMit.front().force, 0.5)
                                                               << " dB, lauteste freie " << freiLaut << " dB; Nachklang "
                                                               << static_cast<double>(mit.tail(a, 1 << 22)) / kFs << " s gegen "
                                                               << static_cast<double>(ohne.tail(a, 1 << 22)) / kFs << " s");
    CHECK(freiLaut > pegel(kOhne.front().force, 0.5) + 10.0);
    CHECK(mit.tail(a, 1 << 22) > ohne.tail(a, 1 << 22));
    CHECK(mit.tail(a, 24000) == 24000);
}

TEST_CASE("InstrumentModels 34k-7d-6 Pedale: gespielte Saite, Mitschwingen, Tafel (PD1 a bis PD4 a)")
{
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    kz::PluckPerformance harfe = spielMitTafel("concert_harp", inst);
    using HS = kz::HarpString;
    CHECK(harfe.hasPedals);
    for (const kz::Preset& v : kz::templates()) CHECK(v.performance.hasPedals == (v.name == "concert_harp"));

    // C-Dur: jede Taste spielt die Saite der Taste (wie vor den Pedalen, KQ22 a)
    for (int t = harfe.noteMin; t <= harfe.noteMax; ++t)
    {
        CAPTURE(t);
        const HS h = kz::playedHarpString(harfe, t);
        CHECK(h == kz::harpStringOfKey(harfe, t));
        CHECK(h.key() == t);
        CHECK(kz::isStringOfKey(harfe, h));
        const auto a = kz::keyStringFrom(harfe, h), b = kz::keyStringFrom(harfe, t);
        REQUIRE(a);
        REQUIRE(b);
        CHECK(a->length == b->length);
        CHECK(a->bridgeKey == b->bridgeKey);
        const kz::PluckNote n = kz::pluckNote(harfe, t, -1, 0, 1000, kFs);
        CHECK(n.errorText.empty());
        CHECK(n.bridgeKey == t);
    }
    // PD3 a: ♮ vor ♯ vor ♭; unspielbar: die Saite der Taste mit eigenem Pedal
    harfe.pedals = {-1, -1, -1, -1, -1, -1, -1};
    CHECK(kz::playedHarpString(harfe, 59) == HS{60, -1});
    CHECK(kz::playedHarpString(harfe, 60) == HS{60, 0});  // unter Ces-Dur nicht spielbar
    CHECK(kz::playedHarpString(harfe, 61) == HS{62, -1});
    CHECK(kz::pluckNote(harfe, 59, -1, 0, 1000, kFs).bridgeKey == 60);
    harfe.pedals = {0, 1, -1, 1, -1, 0, 1};
    CHECK(kz::playedHarpString(harfe, 63) == HS{62, 1});
    CHECK(kz::playedHarpString(harfe, 60) == HS{60, 0});
    // PD2 a: die Saite im Einklang (E♭ zu D♯) schwingt mit, an ihrem eigenen Stegpunkt
    std::vector<int> punkte;
    for (const kz::FreeString& f : kz::freeStrings(harfe, 63, -1)) punkte.push_back(f.bridgeKey);
    CHECK(std::find(punkte.begin(), punkte.end(), 64) != punkte.end());
    CHECK(std::find(punkte.begin(), punkte.end(), 63) == punkte.end());

    // jede Taste in jedem der 2187 Diagramme: die Saite gibt den Ton, und die Tafel hat ihren Eintrag
    std::map<std::pair<int, int>, bool> da;
    for (const kz::RoundTripEntry& u : harfe.roundTrip) da[{u.key, u.stringKey}] = true;
    int falsch = 0, fehlt = 0;
    for (int code = 0; code < 2187; ++code)
    {
        for (int i = 0, c = code; i < 7; ++i, c /= 3) harfe.pedals[static_cast<std::size_t>(i)] = c % 3 - 1;
        for (int t = harfe.noteMin; t <= harfe.noteMax; ++t)
        {
            const HS h = kz::playedHarpString(harfe, t);
            falsch += h.key() != t ? 1 : 0;
            fehlt += da.count({t, kz::isStringOfKey(harfe, h) ? -1 : h.naturalNote}) ? 0 : 1;
        }
    }
    CHECK(falsch == 0);
    CHECK(fehlt == 0);

    // die Werte hin und zurueck durch die Tafel des Kerns
    harfe.pedals = {-1, 0, 1, 1, 0, -1, 0};
    const kz::PluckPerformance z = kz::performanceFrom(kz::valuesFrom(harfe));
    CHECK(z.hasPedals);
    CHECK(z.pedals == harfe.pedals);
    // ohne Mechanik (die anderen) wirkt ein Diagramm nicht
    kz::PluckPerformance cembalo = spielMitTafel("harpsichord", inst), verstellt = cembalo;
    verstellt.pedals = {1, 1, 1, 1, 1, 1, 1};
    const kz::PluckNote a = kz::pluckNote(cembalo, 60, -1, 0, 1000, kFs), b = kz::pluckNote(verstellt, 60, -1, 0, 1000, kFs);
    REQUIRE(a.strings.size() == 1u);
    REQUIRE(b.strings.size() == 1u);
    CHECK(a.strings.front().length == b.strings.front().length);
    CHECK(a.bridgeKey == b.bridgeKey);
}

TEST_CASE("InstrumentModels GS-5-2 Diagramm aus dem Auftrag wie aus der Tafel (GS12 a)")
{
    // Das Diagramm ueber die Spuren `pedalC` … `pedalB` des Auftrags rechnet Bit fuer Bit wie dasselbe Diagramm in der Tafel —
    // an den Faellen von `zupf_pedale.txt` (Harfe in Es-Dur, Ces-Dur, vermindert, Ganzton, C-Dur), mit Koerper und
    // mitschwingenden Saiten; eine Spur ohne Punkte oder ein fehlendes Pedal laesst die Stellung der Tafel.
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const kz::PluckPerformance tafel = spielMitTafel("concert_harp", inst);
    const lumi::body::Body koerper = ladeKoerperDatei(koerperName("concert_harp"));
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
    static constexpr std::array<const char*, 7> kNamen = {"pedalC", "pedalD", "pedalE", "pedalF", "pedalG", "pedalA", "pedalB"};
    const auto frames = static_cast<lumi::core_models::Frames>(kFs / 2);  // 0,5 s: Auswahl und Schleife, nicht der Nachklang
    const std::vector<MitFall> faelle = liesMitschwingen("zupf_pedale.txt");
    REQUIRE(faelle.size() == 5u);
    for (const MitFall& f : faelle)
    {
        CAPTURE(f.name);
        kz::PluckPerformance mitTafel = tafel;
        mitTafel.pedals = f.pedale;
        const kz::PluckCore ausTafel(mitTafel), ausSpur(tafel);  // die zweite Harfe steht in der Tafel auf C-Dur
        const auto auftragVon = [&](bool spuren) {
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(f.taste, 440.0 * std::exp2((f.taste - 69) / 12.0), 0, frames, frames, kFs);
            a.bridge = steg;
            if (spuren)
                for (std::size_t i = 0; i < kNamen.size(); ++i)
                    a.lanes.push_back({kNamen[i], {{0, static_cast<double>(f.pedale[i])}}});
            return a;
        };
        const lumi::core_models::ToneJob mitSpur = auftragVon(true);
        CHECK(kz::diagramFrom(tafel, mitSpur) == f.pedale);
        CHECK(kz::diagramFrom(mitTafel, auftragVon(false)) == f.pedale);
        std::vector<lumi::core_models::BridgeForce> a, b;
        ausTafel.computeAtBridge(auftragVon(false), a, nullptr);
        ausSpur.computeAtBridge(mitSpur, b, nullptr);
        REQUIRE(a.size() == b.size());
        for (std::size_t p = 0; p < a.size(); ++p)
        {
            CAPTURE(p);
            CHECK(a[p].key == b[p].key);
            CHECK(a[p].force == b[p].force);
        }
        CHECK(ausTafel.tail(auftragVon(false), 1'000'000'000) == ausSpur.tail(mitSpur, 1'000'000'000));
    }
    // ein fehlendes Pedal und eine Spur ohne Punkte: die Stellung der Tafel; Werte ausserhalb auf −1 … 1
    kz::PluckPerformance es = tafel;
    es.pedals = {0, -1, -1, 0, 0, -1, -1};
    lumi::core_models::ToneJob teil = lumi::core_models::singleNote(60, 261.6, 0, 100, 100, kFs);
    teil.lanes.push_back({"pedalA", {{0, 0.0}}});
    teil.lanes.push_back({"pedalF", {{0, 3.0}}});
    teil.lanes.push_back({"pedalG", {}});
    CHECK(kz::diagramFrom(es, teil) == kz::Pedals{0, -1, -1, 1, 0, 0, -1});
    // ohne Pedalmechanik (die anderen Instrumente des Kerns) wirken die Spuren nicht
    const kz::PluckPerformance gitarre = spielMitTafel("classical_guitar", inst);
    CHECK(kz::diagramFrom(gitarre, teil) == gitarre.pedals);
    // die Auskunft nennt die sieben Spuren
    const lumi::core_models::CoreType* typ = lumi::core_models::cores().type("pluckedString");
    REQUIRE(typ != nullptr);
    for (const char* n : kNamen) CHECK(std::find(typ->info.lanes.begin(), typ->info.lanes.end(), n) != typ->info.lanes.end());
}

// ---------------------------------------------------------------- 34k-7d-6: Tastenstoss

TEST_CASE("InstrumentModels 34k-7d-6 Tastenstoss gegen den Bezug")
{
    // GZ10 a, KQ30 a: der Weg des Programms bis zur Kraft am Stegpunkt, das Cembalo mit Tastenstoss gegen
    // `werte/zupf_tastenstoss.txt` (`proben/2026-11-30_S228_bezug_tastenstoss.py`): die ganze Kraft, die Kraft der Saite aus
    // dem Stoss allein (mit minus ohne minus der Stoss selbst — die Schleife ist linear), die Lautheit und das Band 30-300 Hz
    // mit geglaetteter Abstrahlung (GH1 a). Schwellen wie in 7d-4, vor der Messung gesetzt; `rueck` 0,5 dB.
    struct StossFall
    {
        std::string name;
        int taste = 0;
        double stufe = 0.0, impuls = 0.0, breite = 0.0, tief = 0.0;
        std::array<double, 3> kraft{};
        std::array<double, 2> rueck{}, hoerort{}, hoerortGlatt{};
    };
    std::vector<StossFall> faelle;
    {
        std::ifstream f(testpfade::ordner() / "werte" / "zupf_tastenstoss.txt");
        REQUIRE(f.good());
        std::string zeile, w;
        while (std::getline(f, zeile))
        {
            if (zeile.empty() || zeile[0] == '#') continue;
            std::istringstream z(zeile);
            std::string art;
            z >> art;
            if (art == "fall")
            {
                StossFall x;
                z >> x.name >> w >> x.taste >> w >> x.stufe >> w >> x.impuls >> w >> x.breite;
                faelle.push_back(x);
                continue;
            }
            REQUIRE(!faelle.empty());
            StossFall& s = faelle.back();
            if (art == "kraft") z >> s.kraft[0] >> s.kraft[1] >> s.kraft[2];
            else if (art == "rueck") z >> s.rueck[0] >> s.rueck[1];
            else if (art == "hoerort") z >> s.hoerort[0] >> s.hoerort[1];
            else if (art == "hoerortglatt") z >> s.hoerortGlatt[0] >> s.hoerortGlatt[1];
            else if (art == "tief") z >> s.tief;
            REQUIRE_FALSE(z.fail());
        }
    }
    REQUIRE(faelle.size() == 7u);

    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const lumi::body::Body koerper = ladeKoerperDatei("harpsichord");
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
    const std::vector<lumi::body::ModeInBody> moden = lumi::loop::allModes(koerper);
    const kz::PluckPerformance spiel = spielWieBezug("harpsichord", inst);
    kz::PluckPerformance still = spiel;
    still.impulseMomentum = 0.0;
    const kz::PluckCore mit(spiel), ohne(still);
    const double bezug = spiel.outputReference > 0.0 ? spiel.outputReference : 1.0;
    const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
    const std::size_t orte = koerper.listeningPoints.size();

    for (const StossFall& f : faelle)
    {
        CAPTURE(f.name);
        const kz::PluckNote note = kz::pluckNote(spiel, f.taste, -1, static_cast<int>(f.stufe), 48000, kFs);
        REQUIRE(note.errorText.empty());
        gleich(note.impulseMomentum, f.impuls, "impuls");
        gleich(spiel.impulseWidth, f.breite, "breite");
        lumi::core_models::ToneJob auftrag = lumi::core_models::singleNote(f.taste, 440.0 * std::exp2((f.taste - 69) / 12.0), static_cast<int>(f.stufe),
                                                                static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
        auftrag.notes.front().start = versatz;
        auftrag.notes.front().end = versatz + static_cast<lumi::core_models::Frames>(kFrames);

        // ohne Koerper kein Stoss: Bit fuer Bit dieselbe Kraft
        std::vector<lumi::core_models::BridgeForce> a, b;
        if (f.stufe < 0.0)
        {
            lumi::core_models::ToneJob kurz = auftrag;
            kurz.frames = 9600;
            mit.computeAtBridge(kurz, a);
            ohne.computeAtBridge(kurz, b);
            CHECK(a.front().force == b.front().force);
        }
        auftrag.bridge = steg;
        mit.computeAtBridge(auftrag, a);
        ohne.computeAtBridge(auftrag, b);
        REQUIRE(a.size() == 1u);
        REQUIRE(b.size() == 1u);
        std::vector<double> kraft(kFrames), rueck(kFrames);
        double summe = 0.0;
        for (std::size_t i = 0; i < kFrames; ++i)
        {
            const double x = (static_cast<double>(i) / kFs - kVorlauf) / f.breite;
            const double stoss = f.impuls / (f.breite * std::sqrt(2.0 * std::numbers::pi)) * std::exp(-0.5 * x * x);
            summe += stoss / kFs;
            kraft[i] = static_cast<double>(a.front().force[i]) * bezug;
            rueck[i] = kraft[i] - static_cast<double>(b.front().force[i]) * bezug - stoss;
        }
        CHECK(summe == doctest::Approx(f.impuls).epsilon(1e-6));
        const double v = kVorlauf;
        const std::array<double, 3> dK = {bandDb(kraft, v, v + 0.1) - f.kraft[0], bandDb(kraft, v, v + 1.0) - f.kraft[1], bandDb(kraft, 1.0, 3.0) - f.kraft[2]};
        const std::array<double, 2> dR = {bandDb(rueck, v, v + 0.1) - f.rueck[0], bandDb(rueck, v, v + 1.0) - f.rueck[1]};
        for (std::size_t j = 0; j < 3; ++j) CHECK(std::abs(dK[j]) <= kBandGrenzeDb[j]);
        for (const double d : dR) CHECK(std::abs(d) <= 0.5);

        // der Druck auf ω − i s₀, genau (nur Meldung) und geglaettet
        constexpr std::size_t N = 192000;
        const double s0 = 2.0;
        const int punkt = lumi::loop::bridgePointOf(koerper, a.front().key);
        REQUIRE(punkt >= 0);
        std::vector<double> x(N, 0.0);
        for (std::size_t i = 0; i < kFrames; ++i) x[i] = kraft[i] * std::exp(-s0 * static_cast<double>(i) / kFs);
        std::vector<std::complex<double>> X(N / 2 + 1);
        lumi::core_models::fft().forward(x, X);
        std::vector<std::vector<std::complex<double>>> H(orte, std::vector<std::complex<double>>(X.size()));
        constexpr std::size_t kBlock = 2048;
        lumi::core_models::parallelJe((X.size() + kBlock - 1) / kBlock, [&](std::size_t block) {
            for (std::size_t k = block * kBlock; k < std::min(X.size(), (block + 1) * kBlock); ++k)
            {
                const std::complex<double> w(2.0 * std::numbers::pi * static_cast<double>(k) * kFs / static_cast<double>(N), -s0);
                for (const lumi::body::ModeInBody& m : moden)
                {
                    const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
                    const std::complex<double> c = m.verticalAt(static_cast<std::size_t>(punkt)) * (-w * w) /
                                                   (wn * wn - w * w + std::complex<double>(0.0, 1.0) * m.lossFactor * wn * w);
                    for (std::size_t h = 0; h < orte; ++h) H[h][k] += c * m.radiation[h];
                }
            }
        });
        std::vector<std::vector<double>> genau, glatt;
        const auto zurueck = [&](std::vector<std::complex<double>>& S) {
            std::vector<double> p(N);
            lumi::core_models::fft().backward(S, p);
            for (std::size_t i = 0; i < N; ++i) p[i] *= std::exp(s0 * static_cast<double>(i) / kFs);
            p.resize(kFrames);
            return p;
        };
        for (std::size_t h = 0; h < orte; ++h)
        {
            std::vector<double> kum(X.size() + 1, 0.0);
            for (std::size_t k = 0; k < X.size(); ++k) kum[k + 1] = kum[k] + std::norm(H[h][k]);
            std::vector<std::complex<double>> G(X.size()), E(X.size());
            for (std::size_t k = 0; k < X.size(); ++k)
            {
                const auto i0 = static_cast<std::size_t>(std::ceil(static_cast<double>(k) * std::exp2(-1.0 / 6.0)));
                const auto i1 = std::min(X.size(), static_cast<std::size_t>(std::floor(static_cast<double>(k) * std::exp2(1.0 / 6.0))) + 1);
                E[k] = X[k] * H[h][k];
                G[k] = X[k] * std::sqrt(std::max(0.0, kum[i1] - kum[i0]) / static_cast<double>(i1 - i0));
            }
            genau.push_back(zurueck(E));
            glatt.push_back(zurueck(G));
        }
        const auto abfallVon = [](const std::vector<std::vector<double>>& p) { return rmsDbKanaele(p, 1.0, 2.0) - rmsDbKanaele(p, kVorlauf, kVorlauf + 0.4); };
        double leistung = 0.0;
        for (const std::vector<double>& p : glatt) leistung += std::pow(10.0, bandDb(p, v, v + 0.2, 30.0, 300.0) / 10.0);
        const double dLufs = momentaryMaxWieBezug(glatt) - f.hoerortGlatt[0], dAbfall = abfallVon(glatt) - f.hoerortGlatt[1];
        const double dTief = 10.0 * std::log10(leistung / static_cast<double>(glatt.size())) - f.tief;
        CHECK(std::abs(dLufs) <= 0.05);
        CHECK(std::abs(dAbfall) <= 0.3);
        CHECK(std::abs(dTief) <= 0.1);
        MESSAGE(f.name << ": Kraft " << dK[0] << " / " << dK[1] << " / " << dK[2] << " dB | Saite aus dem Stoss (" << f.rueck[1] << " dB) " << dR[0] << " / " << dR[1]
                       << " dB | geglaettet " << dLufs << " LU, Abfall " << dAbfall << " dB, 30-300 Hz " << dTief << " dB | genau (nur Meldung) "
                       << momentaryMaxWieBezug(genau) - f.hoerort[0] << " LU");
    }
    // nur das Cembalo hat einen Tastenstoss
    for (const kz::Preset& vorlage : kz::templates())
    {
        CAPTURE(vorlage.name);
        CHECK((vorlage.performance.impulseMomentum > 0.0) == (vorlage.name == "harpsichord"));
    }
}

// ---------------------------------------------------------------- 34k-7d-6: Lautenzug

namespace
{
/// GH1 a: der Druck an jedem Hoerort mit geglaetteter Abstrahlung (je Drittel-Oktave der Leistung, wie `glatte_abstrahlung` des
/// Bezugs) aus der Kraft am Stegpunkt `punkt`, `kFrames` Werte. Die geglaettete Abstrahlung traegt keine Phase: ihre Antwort
/// liegt symmetrisch um null und reicht vor den Stoss (S239, LI1 a) — fuer Pegel ueber den Ton, nicht fuer Fenster um einen
/// Wechsel. `glatt = false` rechnet mit der genauen Uebertragung der Moden (kausal).
std::vector<std::vector<double>> glatterHoerort(const std::vector<double>& kraft, const std::vector<lumi::body::ModeInBody>& moden, int punkt,
                                                std::size_t orte, bool glatt = true)
{
    constexpr std::size_t N = 192000;
    const double s0 = 2.0;
    std::vector<double> x(N, 0.0);
    for (std::size_t i = 0; i < std::min(kFrames, kraft.size()); ++i) x[i] = kraft[i] * std::exp(-s0 * static_cast<double>(i) / kFs);
    std::vector<std::complex<double>> X(N / 2 + 1);
    lumi::core_models::fft().forward(x, X);
    std::vector<std::vector<std::complex<double>>> H(orte, std::vector<std::complex<double>>(X.size()));
    constexpr std::size_t kBlock = 2048;
    lumi::core_models::parallelJe((X.size() + kBlock - 1) / kBlock, [&](std::size_t block) {
        for (std::size_t q = block * kBlock; q < std::min(X.size(), (block + 1) * kBlock); ++q)
        {
            const std::complex<double> w(2.0 * std::numbers::pi * static_cast<double>(q) * kFs / static_cast<double>(N), -s0);
            for (const lumi::body::ModeInBody& m : moden)
            {
                const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
                const std::complex<double> c = m.verticalAt(static_cast<std::size_t>(punkt)) * (-w * w) /
                                               (wn * wn - w * w + std::complex<double>(0.0, 1.0) * m.lossFactor * wn * w);
                for (std::size_t h = 0; h < orte; ++h) H[h][q] += c * m.radiation[h];
            }
        }
    });
    std::vector<std::vector<double>> druck;
    for (std::size_t h = 0; h < orte; ++h)
    {
        std::vector<double> kum(X.size() + 1, 0.0);
        for (std::size_t q = 0; q < X.size(); ++q) kum[q + 1] = kum[q] + std::norm(H[h][q]);
        std::vector<std::complex<double>> G(X.size());
        for (std::size_t q = 0; q < X.size(); ++q)
        {
            if (!glatt)
            {
                G[q] = X[q] * H[h][q];
                continue;
            }
            const auto i0 = static_cast<std::size_t>(std::ceil(static_cast<double>(q) * std::exp2(-1.0 / 6.0)));
            const auto i1 = std::min(X.size(), static_cast<std::size_t>(std::floor(static_cast<double>(q) * std::exp2(1.0 / 6.0))) + 1);
            G[q] = X[q] * std::sqrt(std::max(0.0, kum[i1] - kum[i0]) / static_cast<double>(i1 - i0));
        }
        std::vector<double> p(N);
        lumi::core_models::fft().backward(G, p);
        for (std::size_t i = 0; i < N; ++i) p[i] *= std::exp(s0 * static_cast<double>(i) / kFs);
        p.resize(kFrames);
        druck.push_back(std::move(p));
    }
    return druck;
}
}  // namespace

TEST_CASE("InstrumentModels 34k-7d-6 Lautenzug gegen den Bezug")
{
    // GZ11 a: der Weg des Programms bis zur Kraft am Stegpunkt, das Cembalo mit Lautenzug (ohne Tastenstoss) gegen
    // `werte/zupf_lautenzug.txt` (`proben/2026-11-30_S228_bezug_lautenzug.py`, der geschlossene Sattel). Schwellen wie in 7d-4,
    // vor der Messung gesetzt.
    struct ZugFall
    {
        std::string name;
        int taste = 0;
        double widerstand = 0.0, abstand = 0.0;
        std::array<double, 3> kraft{}, oben{}, gegen{};
        std::vector<std::array<double, 3>> teiltoene;
        std::array<double, 2> glatt{};
    };
    std::vector<ZugFall> faelle;
    {
        std::ifstream f(testpfade::ordner() / "werte" / "zupf_lautenzug.txt");
        REQUIRE(f.good());
        std::string zeile, w;
        while (std::getline(f, zeile))
        {
            if (zeile.empty() || zeile[0] == '#') continue;
            std::istringstream z(zeile);
            std::string art;
            z >> art;
            if (art == "fall")
            {
                ZugFall x;
                z >> x.name >> w >> x.taste >> w >> x.widerstand >> w >> x.abstand;
                faelle.push_back(x);
                continue;
            }
            REQUIRE(!faelle.empty());
            ZugFall& s = faelle.back();
            if (art == "kraft") z >> s.kraft[0] >> s.kraft[1] >> s.kraft[2];
            else if (art == "oben") z >> s.oben[0] >> s.oben[1] >> s.oben[2];
            else if (art == "gegen") z >> s.gegen[0] >> s.gegen[1] >> s.gegen[2];
            else if (art == "hoerortglatt") z >> s.glatt[0] >> s.glatt[1];
            else if (art == "teilton")
            {
                int n = 0;
                std::array<double, 3> x{};
                z >> n >> x[0] >> x[1] >> x[2];
                s.teiltoene.push_back(x);
            }
            REQUIRE_FALSE(z.fail());
        }
    }
    REQUIRE(faelle.size() == 5u);

    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const lumi::body::Body koerper = ladeKoerperDatei("harpsichord");
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
    const std::vector<lumi::body::ModeInBody> moden = lumi::loop::allModes(koerper);
    kz::PluckPerformance spiel = spielWieBezug("harpsichord", inst);
    CHECK_FALSE(spiel.buffStop);  // aus, bis er gezogen ist
    spiel.impulseMomentum = 0.0;
    spiel.buffStop = true;
    const kz::PluckCore mit(spiel);
    const double bezug = spiel.outputReference > 0.0 ? spiel.outputReference : 1.0;
    const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
    const std::size_t orte = koerper.listeningPoints.size();

    for (const ZugFall& f : faelle)
    {
        CAPTURE(f.name);
        gleich(spiel.feltResistance, f.widerstand, "widerstand");
        gleich(spiel.feltDistance, f.abstand, "abstand");
        lumi::core_models::ToneJob auftrag = lumi::core_models::singleNote(f.taste, 440.0 * std::exp2((f.taste - 69) / 12.0), 0,
                                                                static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
        auftrag.notes.front().start = versatz;
        auftrag.notes.front().end = versatz + static_cast<lumi::core_models::Frames>(kFrames);
        auftrag.bridge = steg;
        std::vector<lumi::core_models::BridgeForce> k;
        mit.computeAtBridge(auftrag, k);
        REQUIRE(k.size() == 1u);
        std::vector<double> kraft(kFrames);
        for (std::size_t i = 0; i < kFrames; ++i) kraft[i] = static_cast<double>(k.front().force[i]) * bezug;
        const double v = kVorlauf;
        const std::array<double, 3> dK = {bandDb(kraft, v, v + 0.1) - f.kraft[0], bandDb(kraft, v, v + 1.0) - f.kraft[1], bandDb(kraft, 1.0, 3.0) - f.kraft[2]};
        for (std::size_t j = 0; j < 3; ++j) CHECK(std::abs(dK[j]) <= kBandGrenzeDb[j]);
        std::array<double, 3> dO{};
        for (std::size_t j = 0; j < 3; ++j)
        {
            dO[j] = bandDb(kraft, v, v + 0.4, kObenBaender[j][0], kObenBaender[j][1]) - f.oben[j];
            if (f.oben[j] >= f.kraft[1] - kObenAbstandDb) CHECK(std::abs(dO[j]) <= kObenGrenzeDb);
        }
        const std::vector<std::array<double, 3>> tt = teiltoene(kraft, 440.0 * std::exp2((f.taste - 69) / 12.0));
        REQUIRE(tt.size() == f.teiltoene.size());
        double staerkster = -1e300, cent = 0.0, frueh = 0.0;
        for (const auto& t : f.teiltoene) staerkster = std::max(staerkster, t[1]);
        for (std::size_t n = 0; n < tt.size(); ++n)
        {
            if (f.teiltoene[n][1] < staerkster - 60.0) continue;
            CAPTURE(n + 1);
            const double dc = std::abs(1200.0 * std::log2(tt[n][0] / f.teiltoene[n][0])), df = std::abs(tt[n][1] - f.teiltoene[n][1]);
            CHECK(dc <= 1.0);
            CHECK(df <= (f.teiltoene[n][1] >= staerkster - 40.0 ? 1.0 : 2.0));
            cent = std::max(cent, dc);
            frueh = std::max(frueh, df);
        }

        // der Druck mit geglaetteter Abstrahlung (GH1 a)
        const int punkt = lumi::loop::bridgePointOf(koerper, k.front().key);
        REQUIRE(punkt >= 0);
        const std::vector<std::vector<double>> glatt = glatterHoerort(kraft, moden, punkt, orte);
        const double dLufs = momentaryMaxWieBezug(glatt) - f.glatt[0];
        const double dAbfall = rmsDbKanaele(glatt, 1.0, 2.0) - rmsDbKanaele(glatt, kVorlauf, kVorlauf + 0.4) - f.glatt[1];
        CHECK(std::abs(dLufs) <= 0.05);
        CHECK(std::abs(dAbfall) <= 0.3);
        MESSAGE(f.name << ": Kraft " << dK[0] << " / " << dK[1] << " / " << dK[2] << " dB, ueber 4 kHz " << dO[0] << " " << dO[1] << " " << dO[2] << " dB | Teiltoene " << cent
                       << " Cent, frueh " << frueh << " dB | geglaettet " << dLufs << " LU, Abfall " << dAbfall << " dB | gegen ohne (Bezug) " << f.gegen[0] << " LU, mal "
                       << f.gegen[1] << ", " << f.gegen[2] << " Cent");
    }
}

TEST_CASE("InstrumentModels 34k-7d-6 Lautenzug: passiv an jeder Taste, stabil, ohne Filz wie vorher")
{
    // der Kipppunkt von GZ11 a und ZN1 a: |ρ| ≤ 1 auf dem Einheitskreis, fuer alle Tasten und weit um die Vorgabe herum
    const auto betrag = [](const kz::NutFilter& f, double omega) {
        const std::complex<double> zi = std::exp(std::complex<double>(0.0, -omega));
        return std::abs((f.b0 + f.b1 * zi) / (1.0 + f.a1 * zi) * (f.g + zi) / (1.0 + f.g * zi));
    };
    double groesster = 0.0;
    for (int taste = 29; taste <= 89; ++taste)
        for (const double R : {0.1, 1.0, 40.0, 1000.0})
            for (const double a : {1e-4, 5e-4, 2e-3})
            {
                const kz::NutFilter f = kz::nutFilterFor(kz::harpsichordString(taste).values, R, a);
                CHECK(std::abs(f.a1) < 1.0);
                CHECK(std::abs(f.g) < 1.0);
                for (int i = 0; i <= 2000; ++i) groesster = std::max(groesster, betrag(f, std::numbers::pi * i / 2000.0));
            }
    CHECK(groesster <= 1.0 + 1e-12);

    // ohne Filz ist die Reflexion genau −1, im Takt nah an der geschlossenen
    CHECK(kz::nutAt({1.0, 0.0}, {0.5, 0.0}, 0.0, 5e-4) == std::complex<double>(-1.0, 0.0));

    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(ladeKoerperDatei("harpsichord")));
    kz::PluckPerformance spiel = spielMitTafel("harpsichord", inst);
    const kz::PluckCore ohne(spiel);
    spiel.buffStop = true;
    const kz::PluckCore mit(spiel);
    for (const int taste : {29, 60, 89})
    {
        CAPTURE(taste);
        // eine Note, die 1 s klingt und dann am Sattel gedaempft wird (ZN1 a): faellt, mit Lautenzug schneller als ohne
        lumi::core_models::ToneJob auftrag = lumi::core_models::singleNote(taste, 440.0 * std::exp2((taste - 69) / 12.0), 0, 48000, 144000, kFs);
        auftrag.bridge = steg;
        std::vector<lumi::core_models::BridgeForce> a, b;
        mit.computeAtBridge(auftrag, a);
        ohne.computeAtBridge(auftrag, b);
        const auto pegel = [](const std::vector<float>& k, double von) {
            std::vector<double> d(k.begin(), k.end());
            return bandDb(d, von, von + 0.2);
        };
        const double frueh = pegel(a.front().force, 0.1), vorEnde = pegel(a.front().force, 0.75), nach = pegel(a.front().force, 1.2), spaet = pegel(a.front().force, 2.7);
        CHECK(vorEnde < frueh);
        CHECK(nach < vorEnde - 20.0);
        CHECK(spaet <= nach);
        CHECK(vorEnde < pegel(b.front().force, 0.75));
        MESSAGE("Taste " << taste << ": 0,1 / 0,75 / 1,2 / 2,7 s " << frueh << " / " << vorEnde << " / " << nach << " / " << spaet << " dB");
    }
    for (const kz::Preset& vorlage : kz::templates()) CHECK_FALSE(vorlage.performance.buffStop);
}

// ---------------------------------------------------------------- S304: die Register des Cembalos am Koerper

TEST_CASE("InstrumentModels S304 Register des Cembalos am Koerper: zweiter Steg, Mitschwingen, Rechenzeit (GZ8 a, RG1 a)")
{
    // Mit dem Koerper im Auftrag: das 4' an seinem eigenen Stegpunkt, die stummen Saiten der gehobenen Springer schwingen mit
    // und werden mit der Note gedaempft. Die Rechenzeit meldet der Fall nur.
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    datei.close();
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(ladeKoerperDatei("harpsichord")));
    kz::PluckPerformance spiel = spielMitTafel("harpsichord", inst);
    REQUIRE(spiel.hasRegisters);
    REQUIRE(spiel.fourRoundTrip.size() == 61u);
    const kz::PluckCore kern(spiel), allein(spielWieBezug("harpsichord", inst));
    using Stand = std::vector<const char*>;
    const auto rechne = [&](const kz::PluckCore& k, int taste, const Stand& an, const Stand& aus, double& sekunden,
                            lumi::core_models::Manual manual = lumi::core_models::Manual::Bottom) {
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(taste, 440.0 * std::exp2((taste - 69) / 12.0), 0, 48000, 96000, kFs);
        a.bridge = steg;
        a.notes.front().manual = manual;
        for (const char* n : an) a.lanes.push_back({n, {{0, 1.0}}});
        for (const char* n : aus) a.lanes.push_back({n, {{0, 0.0}}});
        std::vector<lumi::core_models::BridgeForce> kraefte;
        const auto t0 = std::chrono::steady_clock::now();
        k.computeAtBridge(a, kraefte);
        sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        return kraefte;
    };
    const auto pegel = [](const std::vector<float>& k, double von, double bis) {
        const std::vector<double> d(k.begin(), k.end());
        return bandDb(d, von, bis);
    };
    for (const int taste : {29, 41, 60, 77, 89})
    {
        CAPTURE(taste);
        double s0 = 0.0, s1 = 0.0, s2 = 0.0, s3 = 0.0, s4 = 0.0;
        const auto ohne = rechne(allein, taste, {}, {}, s0), hinten = rechne(kern, taste, {}, {}, s1);
        const auto vier = rechne(kern, taste, {"fourFoot"}, {"eightBack"}, s2);
        const auto alle = rechne(kern, taste, {"eightFront", "fourFoot"}, {}, s3);
        const auto oben = rechne(kern, taste, {"eightFront"}, {}, s4, lumi::core_models::Manual::Top);
        CHECK(ohne.size() == 1u);
        for (const auto* k : {&hinten, &vier, &alle})
        {
            REQUIRE(k->size() == 2u);
            CHECK((*k)[0].key == taste);
            CHECK((*k)[0].bridge == 0);
            CHECK((*k)[1].key == taste);
            CHECK((*k)[1].bridge == 1);
        }
        CHECK(oben.size() == 1u);  // das obere Manual hebt nur das vordere 8'
        const double p8 = pegel(hinten[0].force, 0.0, 0.5), p4 = pegel(hinten[1].force, 0.0, 0.5), v8 = pegel(vier[0].force, 0.0, 0.5),
                     v4 = pegel(vier[1].force, 0.0, 0.5);
        CHECK(p4 < p8 - 15.0);  // die stumme Saite schwingt mit, weit unter der gezupften
        CHECK(v8 < v4 - 5.0);  // Taste 89 (74 mm): 5,5 dB, sonst 15 und mehr
        CHECK(p4 > p8 - 120.0);
        CHECK(std::abs(pegel(ohne[0].force, 0.0, 0.5) - p8) < 2.0);  // Taste 89: 1,5 dB (zwei gleiche Saiten an einem Punkt), sonst unter 1
        // nach dem Loslassen (1 s) sind auch die mitschwingenden gedaempft
        for (const auto* k : {&hinten, &vier, &alle})
            for (const lumi::core_models::BridgeForce& f : *k) CHECK(pegel(f.force, 1.5, 1.9) < pegel((*k)[0].force, 0.0, 0.5) - 40.0);
        MESSAGE("Taste ", taste, ": 8' ", p8, " dB, mitschwingendes 4' ", p4, " | 4' gezupft ", v4, ", mitschwingende 8' ", v8, " | alle ",
                pegel(alle[0].force, 0.0, 0.5), " / ", pegel(alle[1].force, 0.0, 0.5), " dB | Rechenzeit fuer 2 s: eine Saite ", 50.0 * s0,
                " %, hinten ", 50.0 * s1, " %, alle ", 50.0 * s3, " %");
    }
}

TEST_CASE("InstrumentModels S304 Register des Cembalos am Hoerort gegen den Pruefstand (RG3 a)")
{
    // Der Weg des Programms (Kern, Kraft je Stegpunkt, Faltung mit dem Boden) gegen `proben/2026-12-22_S304_cembalo_register.txt`,
    // das in Python ohne diesen Kern gerechnet ist: die Lautheit gegen das hintere 8' allein. Das 4' dort mit −4,9 dB, hier ebenso.
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    datei.close();
    const std::shared_ptr<const lumi::loop::SoundboardInSound> boden = lumi::loop::soundboardOf(QStringLiteral("lib:harpsichord"));
    REQUIRE(boden != nullptr);
    REQUIRE(boden->bridge != nullptr);
    kz::PluckPerformance spiel = spielWieBezug("harpsichord", inst);
    spiel.fourForceDb = -4.9;
    kz::PluckPerformance mitSpiel = spiel;
    mitSpiel.sympatheticResonance = kz::SympatheticResonance::Register;
    const kz::PluckCore allein(spiel), mit(mitSpiel);
    struct Zeile
    {
        int taste;
        double beide8, mit4, alle, schwingen;  // LU gegen das hintere 8' allein
    };
    const Zeile zeilen[] = {{29, 3.8, 4.2, 6.1, -0.4}, {41, 4.9, 3.7, 6.5, -0.2}, {53, 4.3, 5.0, 6.8, -0.3},
                            {65, 4.0, 0.6, 4.4, -1.3}, {77, 3.4, 2.8, 4.5, -0.3}, {89, 3.0, 2.2, 4.1, -0.4}};
    double mittel[4] = {};
    for (const Zeile& z : zeilen)
    {
        const auto lautheit = [&](const kz::PluckCore& k, const std::vector<const char*>& an) {
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(z.taste, 440.0 * std::exp2((z.taste - 69) / 12.0), 0, 144000, 0, kFs);
            a.bridge = boden->bridge;
            for (const char* n : an) a.lanes.push_back({n, {{0, 1.0}}});
            const lumi::loop::BridgeTone t = lumi::loop::computeBridgeTone(k, a, *boden, 144000, true);
            std::vector<std::vector<double>> kanaele(2);
            for (std::size_t i = 0; i + 1 < t.stereo.size(); i += 2)
                for (std::size_t c = 0; c < 2; ++c) kanaele[c].push_back(static_cast<double>(t.stereo[i + c]));
            return momentaryMaxWieBezug(kanaele);
        };
        const double null = lautheit(allein, {});
        const double ist[] = {lautheit(allein, {"eightFront"}) - null, lautheit(allein, {"fourFoot"}) - null,
                              lautheit(allein, {"eightFront", "fourFoot"}) - null, lautheit(mit, {}) - null};
        const double soll[] = {z.beide8, z.mit4, z.alle, z.schwingen};
        MESSAGE("Taste ", z.taste, " (LU gegen 8', Kern / Pruefstand): 8'+8' ", ist[0], " / ", soll[0], ", 8'+4' ", ist[1], " / ", soll[1],
                ", alle ", ist[2], " / ", soll[2], ", mitschwingend ", ist[3], " / ", soll[3]);
        for (int i = 0; i < 4; ++i) mittel[i] += (ist[i] - soll[i]) / std::size(zeilen);
    }
    for (const double m : mittel)
    {
        CAPTURE(m);
        CHECK(std::abs(m) < 0.7);
    }
}

// ---------------------------------------------------------------- 34k-7d-4: Vorlauf der Note (VL1 a)

TEST_CASE("InstrumentModels 34k-7d-4 Vorlauf der Note (VL1 a)")
{
    // Die Quelle aus der Frequenzantwort ist nicht ganz kausal; was vor dem Loslassen liegt, braucht Platz vor dem Einsatz
    // (`kVorlauf` 2 ms im Kern, 20 ms im Bezug). Je Instrument tief, mitte und hoch, bei Stufe 0 und der kleinsten Stufe:
    // (1) was die Quelle mit 20 ms Vorlauf frueher als 2 ms vor dem Einsatz traegt, (2) der groesste Unterschied der Quelle
    // mit 2 ms gegen die mit 20 ms (verschoben) — beide gegen die Spitze, ≤ −80 dB (VL1 a). Seit S224 kausal: die Neigung
    // (VL2 a), die Bandgrenze (VL5 a) und der Verlust der Saite (VL7 a); gemessen S224 hoechstens −101,7 dB vor dem Einsatz
    // (vor VL7 a an Laute und Oud bis −68,3 dB, vor VL2 a bei Stufe −40 bis −8 dB).
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    // die Quelle im Takt der Schleife (SU1 a)
    const auto versatz = static_cast<std::size_t>(std::llround((kVorlauf - kz::kPreRoll) * kTakt));
    const std::size_t takte = kFrames * kz::kOversampling;
    double schlimmstVor = -1e300, schlimmstDiff = -1e300;
    for (const kz::Preset& v : kz::templates())
    {
        CAPTURE(v.name);
        kz::PluckPerformance s = v.performance;
        s.roundTrip = kz::roundTripTableEntries(lumi::loop::valuesFromJson(tafelDerListe(), inst.value(QString::fromStdString(v.name)).toObject()).list(kz::kRoundTripTable));
        for (const int wunsch : {s.noteMin, (s.noteMin + s.noteMax) / 2, s.noteMax})
            for (const int stufe : {0, lumi::core_models::kVelocityLevelMin})
            {
                // die naechste spielbare Taste abwaerts (ein Saitensatz endet am letzten Bund)
                kz::PluckNote note;
                int taste = wunsch;
                for (; taste >= s.noteMin; --taste)
                {
                    note = kz::pluckNote(s, taste, -1, stufe, static_cast<long long>(kFrames), kFs);
                    if (note.errorText.empty()) break;
                }
                REQUIRE(note.errorText.empty());
                if (std::getenv("LUMIVIZ_VL1_MESSUNG") != nullptr)
                {
                    // wie weit die Quelle vor dem Loslassen reicht: gegen 0,3 s Vorlauf je Vorlauf V die Spitze und die Energie
                    // vor −V; dazu eine Note von 6 s (laenger als 2¹⁸ Werte): die Spitze in den letzten 50 ms vor 2¹⁸
                    const kz::LoopString& sa = note.strings.front();
                    const std::size_t lang = static_cast<std::size_t>(6.0 * kTakt);
                    const std::vector<double> ref = kz::sourceInTick(sa.values, sa.length, note.pluck, lang, 0.3);
                    double spitze = 0.0, energie = 0.0;
                    for (double x : ref)
                    {
                        spitze = std::max(spitze, std::abs(x));
                        energie += x * x;
                    }
                    std::ostringstream b;
                    for (const double vor : {0.002, 0.02, 0.05, 0.1, 0.2})
                    {
                        double s = 0.0, e = 0.0;
                        for (std::size_t t = 0; t < static_cast<std::size_t>((0.3 - vor) * kTakt); ++t)
                        {
                            s = std::max(s, std::abs(ref[t]));
                            e += ref[t] * ref[t];
                        }
                        b << " " << vor * 1000.0 << " ms: " << 20.0 * std::log10(s / spitze + 1e-300) << " / " << 10.0 * std::log10(e / energie + 1e-300);
                    }
                    const std::vector<double> g6 = kz::sourceInTick(sa.values, sa.length, note.pluck, lang, kz::kPreRoll);
                    const std::size_t n = kz::kSourceLength / 2;
                    double ende = 0.0, s6 = 0.0;
                    for (std::size_t t = 0; t < n; ++t) s6 = std::max(s6, std::abs(g6[t]));
                    for (std::size_t t = n - static_cast<std::size_t>(0.05 * kTakt); t < n; ++t) ende = std::max(ende, std::abs(g6[t]));
                    MESSAGE("VL1 " << v.name << " Taste " << taste << " Stufe " << stufe << ": verloren vor −V (Spitze / Energie dB)" << b.str()
                                   << " | Note 6 s: letzte 50 ms vor der halben FFT " << 20.0 * std::log10(ende / s6 + 1e-300) << " dB");
                    // die Kraft am Steg einer gehaltenen Note von 6,5 s: Pegel im Band je 100 ms von 4,8 bis 6,4 s
                    const lumi::core_models::Bridge steg = lumi::body::bridgeFrom(ladeKoerperDatei(v.body.empty() ? v.name : v.body));  // GS-4-2 a
                    const kz::PluckNote lange = kz::pluckNote(s, taste, -1, stufe, static_cast<long long>(6.5 * kFs), kFs);
                    kz::LoopJob a;
                    a.strings = lange.strings;
                    a.pluck = lange.pluck;
                    a.bridge = &steg;
                    a.points = {steg.pointFor(lange.bridgeKey)};
                    REQUIRE(a.points.front() != nullptr);
                    a.frames = static_cast<std::size_t>(6.5 * kFs);
                    a.preRoll = kz::kPreRoll;
                    const kz::LoopForce k = kz::computeLoop(a);
                    std::ostringstream z;
                    for (double t = 4.8; t < 6.35; t += 0.1) z << " " << bandDb(k.points.front().vertical, t, t + 0.1);
                    MESSAGE("    Band je 100 ms ab 4,8 s:" << z.str());
                }
                for (const kz::LoopString& sa : note.strings)
                {
                    const std::vector<double> g20 = kz::sourceInTick(sa.values, sa.length, note.pluck, takte, kVorlauf);
                    const std::vector<double> g2 = kz::sourceInTick(sa.values, sa.length, note.pluck, takte, kz::kPreRoll);
                    double spitze = 0.0, vor = 0.0, diff = 0.0;
                    for (double x : g20) spitze = std::max(spitze, std::abs(x));
                    REQUIRE(spitze > 0.0);
                    for (std::size_t t = 0; t < versatz; ++t) vor = std::max(vor, std::abs(g20[t]));
                    for (std::size_t t = 0; t + versatz < takte; ++t) diff = std::max(diff, std::abs(g2[t] - g20[t + versatz]));
                    const double vorDb = 20.0 * std::log10(vor / spitze + 1e-300), diffDb = 20.0 * std::log10(diff / spitze + 1e-300);
                    CAPTURE(taste);
                    CAPTURE(stufe);
                    CHECK(vorDb <= -80.0);
                    CHECK(diffDb <= -80.0);
                    schlimmstVor = std::max(schlimmstVor, vorDb);
                    schlimmstDiff = std::max(schlimmstDiff, diffDb);
                    MESSAGE(v.name << " Taste " << taste << " Stufe " << stufe << ": vor dem Einsatz " << vorDb << " dB, Unterschied 2 gegen 20 ms " << diffDb << " dB");
                }
            }
    }
    MESSAGE("VL1 a: hoechstens " << schlimmstVor << " dB vor dem Einsatz, " << schlimmstDiff << " dB Unterschied");
}

TEST_CASE("InstrumentModels 34k-7d-4 Note laenger als die Quelle (VL3 a)")
{
    // Bis S224 reichte die FFT der Quelle ueber die Note (hoechstens 2¹⁸ Werte, s₀ = 2): an einer Note ueber 5,4 s faltete
    // sie den Teil vor dem Loslassen ans Ende und hob ihn um e^(s₀ n) ≈ 95 dB — die Kraft sprang bei 5,4 s um 20–90 dB.
    // Hier je Instrument eine mittlere Taste bei Stufe 0 und −40, 12 s gehalten: der Pegel der Kraft im Band je 100 ms
    // (`bandDb`) steigt ab 1 s nirgends um mehr als 3 dB gegen das Fenster davor (Schwebungen im Chor und am Koerper).
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const std::size_t frames = static_cast<std::size_t>(12.0 * kFs);
    double groessterAnstieg = -1e300;
    for (const kz::Preset& v : kz::templates())
    {
        CAPTURE(v.name);
        kz::PluckPerformance s = v.performance;
        s.roundTrip = kz::roundTripTableEntries(lumi::loop::valuesFromJson(tafelDerListe(), inst.value(QString::fromStdString(v.name)).toObject()).list(kz::kRoundTripTable));
        const lumi::core_models::Bridge steg = lumi::body::bridgeFrom(ladeKoerperDatei(v.body.empty() ? v.name : v.body));  // GS-4-2 a
        for (const int stufe : {0, lumi::core_models::kVelocityLevelMin})
        {
            CAPTURE(stufe);
            const int taste = (s.noteMin + s.noteMax) / 2;
            const kz::PluckNote note = kz::pluckNote(s, taste, -1, stufe, static_cast<long long>(frames), kFs);
            REQUIRE(note.errorText.empty());
            kz::LoopJob a;
            a.strings = note.strings;
            a.pluck = note.pluck;
            a.bridge = &steg;
            a.points = {steg.pointFor(note.bridgeKey)};
            REQUIRE(a.points.front() != nullptr);
            a.frames = frames;
            a.preRoll = kz::kPreRoll;
            const kz::LoopForce k = kz::computeLoop(a);
            double vorher = bandDb(k.points.front().vertical, 0.9, 1.0), anstieg = -1e300;
            std::ostringstream z;
            for (double t = 1.0; t + 0.1 <= 12.0 + 1e-9; t += 0.1)
            {
                const double jetzt = bandDb(k.points.front().vertical, t, t + 0.1);
                anstieg = std::max(anstieg, jetzt - vorher);
                if (std::fmod(t + 1e-9, 1.0) < 0.05) z << " " << jetzt;
                vorher = jetzt;
            }
            CHECK(anstieg <= 3.0);
            groessterAnstieg = std::max(groessterAnstieg, anstieg);
            MESSAGE(v.name << " Taste " << taste << " Stufe " << stufe << ": groesster Anstieg je 100 ms " << anstieg << " dB; Band je s ab 1 s:" << z.str());
        }
    }
    MESSAGE("VL3 a: groesster Anstieg je 100 ms ab 1 s " << groessterAnstieg << " dB");
}

TEST_CASE("InstrumentModels 34k-7e blockweise Bit fuer Bit wie am Stueck (NK1 a)")
{
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    struct F
    {
        const char* name;
        int note;
        bool mitSteg;
        lumi::core_models::Frames beginn;
    };
    for (const F& f : {F{"concert_harp", 48, true, 0}, F{"classical_guitar", 57, true, 700}, F{"harpsichord", 60, true, 0}, F{"lute", 43, false, 0}})
    {
        CAPTURE(f.name);
        const kz::PluckCore kern(spielWieBezug(f.name, inst));
        constexpr lumi::core_models::Frames kLang = 30000;
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(f.note, 440.0 * std::exp2((f.note - 69) / 12.0), 0, 9600, kLang, kFs);
        a.notes.front().start = f.beginn;
        a.notes.front().end = f.beginn + 9600;
        if (f.mitSteg) a.bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(ladeKoerperDatei(f.name)));
        std::vector<lumi::core_models::BridgeForce> ganz;
        kern.computeAtBridge(a, ganz);
        const std::unique_ptr<lumi::core_models::BridgeCalculation> lauf = kern.beginAtBridge(a);
        REQUIRE(lauf != nullptr);
        std::vector<lumi::core_models::BridgeForce> zusammen(ganz.size());
        lumi::core_models::Frames da = 0;
        for (const lumi::core_models::Frames stueck : {1LL, 479LL, 0LL, 4096LL, 1000LL, 12345LL, 30000LL})
        {
            const lumi::core_models::Frames n = std::min<lumi::core_models::Frames>(stueck, kLang - da);
            std::vector<lumi::core_models::BridgeForce> k;
            lauf->advance(n, k);
            REQUIRE(k.size() == ganz.size());
            for (std::size_t p = 0; p < k.size(); ++p)
            {
                CHECK(k[p].key == ganz[p].key);
                zusammen[p].force.insert(zusammen[p].force.end(), k[p].force.begin(), k[p].force.end());
            }
            da += n;
        }
        REQUIRE(da == kLang);
        double spitze = 0.0;
        for (std::size_t p = 0; p < ganz.size(); ++p)
        {
            CHECK(zusammen[p].force == ganz[p].force);
            for (const float v : ganz[p].force) spitze = std::max(spitze, std::abs(static_cast<double>(v)));
        }
        CHECK(spitze > 0.01);  // zwei stille Laeufe belegen nichts
        CHECK(lumi::core_models::cores().type("pluckedString")->info.fixedRate == kFs);
    }
}

TEST_CASE("InstrumentModels 34k-7e Linearitaet: Clip gegen die Summe der Noten (BZ1 a)")
{
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    constexpr std::size_t kLang = 96000;
    const auto f = [](double s) { return static_cast<long long>(s * 48000.0); };
    struct Fall
    {
        const char* name;
        std::vector<kz::ClipNote> noten;
    };
    const std::vector<Fall> faelle = {
        {"concert_harp", {{48, -1, 0, 0, f(0.5)}, {55, -1, -6, f(0.2), f(0.8)}, {60, -1, 0, f(0.4), f(1.0)}, {48, -1, -9, f(0.9), f(1.4)}}},
        {"classical_guitar", {{48, 1, 0, 0, f(0.6)}, {55, 3, -6, f(0.1), f(0.7)}, {64, 5, 0, f(0.25), f(0.8)}}},
        {"lute", {{43, 1, 0, 0, f(0.5)}, {55, 4, 0, f(0.3), f(0.9)}}},
    };
    for (const Fall& fall : faelle)
    {
        CAPTURE(fall.name);
        kz::PluckPerformance spiel = spielWieBezug(fall.name, inst);
        // S254 (LS3-2-1 a): mit der Grenze koppelt ein Punkt je nach dem, ob dort in diesem Auftrag gezupft wird — die Noten
        // einzeln begrenzen andere Punkte als der Clip; die Linearitaet der Schleife gilt ohne Grenze
        spiel.sympatheticToHz = kz::kSympatheticAllHz;
        const lumi::core_models::Bridge steg = lumi::body::bridgeFrom(ladeKoerperDatei(fall.name));
        // ohne Daempfer, gleicher Saitensatz: die Schleife ist linear
        const kz::PluckClip clip = kz::buildPluckClip(spiel, steg, fall.noten, false);
        REQUIRE_MESSAGE(clip.errorText.empty(), clip.errorText);
        REQUIRE(clip.noteOfPluck.size() == clip.job.plucks.size());
        const kz::LoopForce voll = kz::computePluckClip(clip, kLang);
        std::vector<std::vector<double>> summe(voll.points.size(), std::vector<double>(kLang, 0.0));
        for (std::size_t n = 0; n < fall.noten.size(); ++n)
        {
            kz::PluckClip eine = clip;
            eine.job.plucks.clear();
            for (std::size_t z = 0; z < clip.job.plucks.size(); ++z)
                if (clip.noteOfPluck[z] == n) eine.job.plucks.push_back(clip.job.plucks[z]);
            REQUIRE_FALSE(eine.job.plucks.empty());
            const kz::LoopForce k = kz::computePluckClip(eine, kLang);
            for (std::size_t p = 0; p < summe.size(); ++p)
                for (std::size_t i = 0; i < kLang; ++i) summe[p][i] += k.points[p].vertical[i];
        }
        double diff = 0.0, ganz = 0.0;
        for (std::size_t p = 0; p < summe.size(); ++p)
            for (std::size_t i = 0; i < kLang; ++i)
            {
                diff = std::max(diff, std::abs(voll.points[p].vertical[i] - summe[p][i]));
                ganz = std::max(ganz, std::abs(voll.points[p].vertical[i]));
            }
        REQUIRE(ganz > 0.1);
        const double db = 20.0 * std::log10(diff / ganz + 1e-30);
        CHECK(db <= -120.0);

        // wie weit die Summe der App (je Note ihre eigenen Saiten und ihr Notenende) vom vollen Clip mit Daempfern abliegt —
        // nur Bericht, die Abweichung ist gewollt (GZ3 a, NF1 a)
        const kz::PluckClip mit = kz::buildPluckClip(spiel, steg, fall.noten, true);
        const kz::LoopForce clipMit = kz::computePluckClip(mit, kLang);
        std::map<int, std::vector<double>> app;
        kz::PluckPerformance roh = spiel;
        roh.outputReference = 1.0;
        const kz::PluckCore kern(roh);
        for (const kz::ClipNote& n : fall.noten)
        {
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(n.note, 440.0 * std::exp2((n.note - 69) / 12.0), n.velocityLevel, n.end - n.start,
                                                               static_cast<lumi::core_models::Frames>(kLang), kFs);
            a.notes.front().stringIndex = n.stringIndex;
            a.bridge = std::make_shared<const lumi::core_models::Bridge>(steg);
            std::vector<lumi::core_models::BridgeForce> k;
            kern.computeAtBridge(a, k);
            for (const lumi::core_models::BridgeForce& q : k)
            {
                std::vector<double>& ziel = app[q.key];
                ziel.resize(kLang, 0.0);
                for (std::size_t i = static_cast<std::size_t>(n.start); i < kLang; ++i) ziel[i] += static_cast<double>(q.force[i - static_cast<std::size_t>(n.start)]);
            }
        }
        const auto pegel = [&](auto&& wertAnPunkt, double von, double bis) {
            double s = 0.0;
            for (std::size_t i = static_cast<std::size_t>(von * 48000.0); i < static_cast<std::size_t>(bis * 48000.0); ++i) s += wertAnPunkt(i);
            return 10.0 * std::log10(s + 1e-300);
        };
        const auto clipLeistung = [&](std::size_t i) {
            double s = 0.0;
            for (const auto& p : clipMit.points) s += p.vertical[i] * p.vertical[i];
            return s;
        };
        const auto appLeistung = [&](std::size_t i) {
            double s = 0.0;
            for (const auto& [taste, x] : app) s += x[i] * x[i];
            return s;
        };
        MESSAGE(std::string(fall.name) << ": " << clip.job.strings.size() << " Saiten an " << clip.keys.size() << " Punkten, Clip minus Summe " << db
                          << " dB | Summe der App gegen den Clip mit Daempfern (Leistung der Stegkraft): 0-1 s "
                          << pegel(appLeistung, 0.0, 1.0) - pegel(clipLeistung, 0.0, 1.0) << " dB, 1-2 s "
                          << pegel(appLeistung, 1.0, 2.0) - pegel(clipLeistung, 1.0, 2.0) << " dB");
    }
}

TEST_CASE("InstrumentModels 34k-7e Capo: die leeren Saiten klingen mit ihm")
{
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const kz::PluckPerformance gitarre = spielMitTafel("classical_guitar", inst), harfe = spielMitTafel("concert_harp", inst);
    const auto note = [](int taste, int saite, int bund) {
        lumi::core_models::ChainNote n;
        n.note = taste;
        n.stringIndex = saite;
        n.fret = bund;
        return n;
    };
    CHECK(kz::capoFrom(gitarre, note(52, 2, 2)) == 0);   // D-Saite, zweiter Bund, ohne Capo
    CHECK(kz::capoFrom(gitarre, note(55, 2, 2)) == 3);   // dieselbe Griffstelle mit Capo am dritten Bund
    CHECK(kz::capoFrom(gitarre, note(55, -1, -1)) == 0);
    CHECK(kz::capoFrom(gitarre, note(55, 2, -1)) == 0);
    CHECK(kz::capoFrom(gitarre, note(50, 2, 3)) == 0);   // passt nicht
    CHECK(kz::capoFrom(harfe, note(48, 0, 0)) == 0);
    const std::vector<kz::FreeString> ohne = kz::freeStrings(gitarre, 55, 2), mit = kz::freeStrings(gitarre, 55, 2, true, 3);
    REQUIRE(ohne.size() == 5u);
    REQUIRE(mit.size() == 5u);
    for (std::size_t i = 0; i < mit.size(); ++i)
    {
        CHECK(mit[i].bridgeKey == ohne[i].bridgeKey);
        CHECK(mit[i].stringIndex.length == doctest::Approx(ohne[i].stringIndex.length * std::exp2(-3.0 / 12.0)).epsilon(1e-12));
    }
    // ohne Capo ist alles wie vorher, mit Capo aendert sich die Kraft der freien Saiten
    const kz::PluckCore kern(gitarre);
    lumi::core_models::ToneJob a = lumi::core_models::singleNote(55, 196.0, 0, 9600, 24000, kFs);
    a.bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(ladeKoerperDatei("classical_guitar")));
    a.notes.front().stringIndex = 2;
    std::vector<lumi::core_models::BridgeForce> ohneBund, bund5, bund2;
    kern.computeAtBridge(a, ohneBund);
    a.notes.front().fret = 5;
    kern.computeAtBridge(a, bund5);
    a.notes.front().fret = 2;
    kern.computeAtBridge(a, bund2);
    REQUIRE(bund5.size() == ohneBund.size());
    for (std::size_t p = 0; p < bund5.size(); ++p) CHECK(bund5[p].force == ohneBund[p].force);
    REQUIRE(bund2.size() == ohneBund.size());
    CHECK(bund2[1].force != ohneBund[1].force);
}

using zupftest::zupfInstrument;

TEST_CASE("Loop 34k-7e der Ton am Steg: Faltung je Stegpunkt, Ende am Druck (NK1 a)")
{
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    for (const auto& [name, note] : {std::pair<const char*, int>{"concert_harp", 60}, {"classical_guitar", 57}, {"harpsichord", 60}})
    {
        CAPTURE(name);
        const std::shared_ptr<const lumi::loop::SoundboardInSound> boden = lumi::loop::soundboardOf(QStringLiteral("lib:") + QString::fromLatin1(name));
        REQUIRE(boden != nullptr);
        REQUIRE(boden->bridge != nullptr);
        const kz::PluckCore kern(spielMitTafel(name, inst));
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, 24000, 0, kFs);
        a.bridge = boden->bridge;
        // bis zur Grenze: wie die Kraft am Stueck, je Punkt mit `falteMitBoden` und summiert (dort ab dem Anfang, ohne Blende)
        constexpr std::int64_t kGrenze = 60000;
        const lumi::loop::BridgeTone ganz = lumi::loop::computeBridgeTone(kern, a, *boden, kGrenze, true);
        REQUIRE(ganz.stereo.size() == static_cast<std::size_t>(2 * kGrenze));
        CHECK_FALSE(ganz.still);
        a.frames = kGrenze + 4800;
        std::vector<lumi::core_models::BridgeForce> kraefte;
        kern.computeAtBridge(a, kraefte);
        CHECK(ganz.points == static_cast<int>(kraefte.size()));
        std::vector<double> soll(ganz.stereo.size(), 0.0);
        for (const lumi::core_models::BridgeForce& k : kraefte)
        {
            const std::shared_ptr<const lumi::loop::Sound> antwort = lumi::loop::soundboardResponseFor(*boden, k.key, 48000, k.bridge);
            REQUIRE(antwort != nullptr);
            std::vector<float> stereo;
            lumi::loop::convolveWithSoundboard(k.force, *antwort, 48000, stereo);
            for (std::size_t i = 0; i < soll.size() && i < stereo.size(); ++i) soll[i] += static_cast<double>(stereo[i]);
        }
        double diff = 0.0, spitze = 0.0;
        const std::size_t bis = soll.size() - static_cast<std::size_t>(2 * 2400);  // davor blendet nichts
        for (std::size_t i = 0; i < bis; ++i)
        {
            diff = std::max(diff, std::abs(soll[i] - static_cast<double>(ganz.stereo[i])));
            spitze = std::max(spitze, std::abs(soll[i]));
        }
        REQUIRE(spitze > 1e-5);
        CHECK(20.0 * std::log10(diff / spitze + 1e-30) <= -110.0);

        // das Ende am Druck: gegen denselben Ton bis zur Grenze — bis zur Blende gleich, und was wegfaellt, ist leise
        constexpr std::int64_t kLang = 30 * 48000;
        const lumi::loop::BridgeTone ton = lumi::loop::computeBridgeTone(kern, a, *boden, kLang);
        CHECK(ton.still);
        const auto frames = static_cast<std::int64_t>(ton.stereo.size() / 2);
        REQUIRE(frames < kLang);
        const lumi::loop::BridgeTone voll = lumi::loop::computeBridgeTone(kern, a, *boden, std::min<std::int64_t>(kLang, frames + 6 * 48000), true);
        bool gleich = true;
        for (std::int64_t i = 0; i < 2 * (frames - 2400) - 2; ++i) gleich = gleich && ton.stereo[static_cast<std::size_t>(i)] == voll.stereo[static_cast<std::size_t>(i)];
        CHECK(gleich);
        CHECK(ton.stereo[ton.stereo.size() - 1] == 0.0f);
        const auto fenster = [&](const std::vector<float>& x, std::size_t ab) {
            double s = 0.0;
            for (std::size_t i = 2 * ab; i < std::min(x.size(), 2 * (ab + 19200)); ++i) s += static_cast<double>(x[i]) * static_cast<double>(x[i]);
            return s;
        };
        double oben = 0.0, danach = 0.0;
        const std::size_t ende = voll.stereo.size() / 2 - 2400 - 19200;
        for (std::size_t i = 0; i <= ende; i += 9600)
            (static_cast<std::int64_t>(i) < frames ? oben : danach) = std::max(static_cast<std::int64_t>(i) < frames ? oben : danach, fenster(voll.stereo, i));
        const double rest = 10.0 * std::log10(danach / oben + 1e-30);
        CHECK(rest <= -50.0);
        MESSAGE(std::string(name) << " " << note << ": " << ganz.points << " Punkte, gegen falteMitBoden " << 20.0 * std::log10(diff / spitze + 1e-30)
                     << " dB, Spitze " << spitze << "; Ende nach " << static_cast<double>(frames) / 48000.0 << " s, danach hoechstens " << rest << " dB");
    }
}

TEST_CASE("Loop 34k-7e ein Instrument mit pluckedString klingt bei jeder Rate (RU1 a, GZ7 a, ZK2 a)")
{
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    using lumi::loop::Sound;
    const lumi::loop::Instrument gitarre = zupfInstrument("classical_guitar", inst, QStringLiteral("lib:classical_guitar"));
    const Sound a = lumi::loop::renderTone(gitarre, 57, 500.0, 48000), b = lumi::loop::renderTone(gitarre, 57, 500.0, 44100);
    REQUIRE(a.frames() > 24000);
    CHECK(static_cast<double>(b.frames()) == doctest::Approx(static_cast<double>(a.frames()) * 44100.0 / 48000.0).epsilon(1e-3));
    const auto spitze = [](const Sound& k) {
        double s = 0.0;
        for (const float v : k.data) s = std::max(s, std::abs(static_cast<double>(v)));
        return s;
    };
    const auto leistung = [](const Sound& k, int rate) {
        double s = 0.0;
        for (const float v : k.data) s += static_cast<double>(v) * static_cast<double>(v);
        return 10.0 * std::log10(s / rate + 1e-300);
    };
    REQUIRE(spitze(a) > 1e-4);
    CHECK(leistung(b, 44100) == doctest::Approx(leistung(a, 48000)).epsilon(0.002));
    CHECK(a.data.back() == 0.0f);
    // derselbe Ton bei 44,1 kHz ist der umgesetzte
    const std::vector<float> um = lumi::core_models::resample(a.data, 2, 48000, 44100);
    double diff = 0.0;
    for (std::size_t i = 0; i < std::min(um.size(), b.data.size()) - 2 * 4410; ++i)
        diff = std::max(diff, std::abs(static_cast<double>(um[i]) - static_cast<double>(b.data[i])));
    CHECK(20.0 * std::log10(diff / spitze(a) + 1e-30) <= -100.0);

    // ohne Koerper: der Ton des Kerns, beide Seiten gleich; ein Koerper, den es nicht gibt, klingt so
    const Sound trocken = lumi::loop::renderTone(zupfInstrument("classical_guitar", inst, {}), 57, 500.0, 44100);
    REQUIRE(spitze(trocken) > 0.05);
    bool gleich = true;
    for (std::size_t i = 0; i + 1 < trocken.data.size(); i += 2) gleich = gleich && trocken.data[i] == trocken.data[i + 1];
    CHECK(gleich);
    CHECK(lumi::loop::renderTone(zupfInstrument("classical_guitar", inst, QStringLiteral("lib:gibt_es_nicht")), 57, 500.0, 44100).data == trocken.data);

    // eine Note von 40 s bleibt in der Grenze eines Tons
    CHECK(lumi::loop::renderTone(gitarre, 57, 40000.0, 8000).frames() <= static_cast<std::int64_t>(lumi::loop::kToneMaxSeconds * 8000));

    // der Abdruck traegt den Inhalt des Koerpers: derselbe Verweis, andere Datei, andere Abdruecke — hier an zwei Koerpern
    const QByteArray mitGitarre = lumi::loop::instrumentFingerprint(gitarre);
    CHECK(mitGitarre == lumi::loop::instrumentFingerprint(zupfInstrument("classical_guitar", inst, QStringLiteral("lib:classical_guitar"))));
    CHECK(mitGitarre != lumi::loop::instrumentFingerprint(zupfInstrument("classical_guitar", inst, QStringLiteral("lib:lute"))));

    MESSAGE("Gitarre 57: " << static_cast<double>(a.frames()) / 48000.0 << " s, Spitze " << spitze(a) << " mit Koerper, " << spitze(trocken) << " ohne");
    for (const auto& [name, note] : {std::pair<const char*, int>{"concert_harp", 36}, {"concert_harp", 60}, {"harpsichord", 60}, {"lute", 50}, {"oud", 45}})
    {
        const Sound k = lumi::loop::renderTone(zupfInstrument(name, inst, QStringLiteral("lib:") + QString::fromLatin1(name)), note, 500.0, 44100);
        CHECK(spitze(k) > 1e-5);
        MESSAGE(std::string(name) << " " << note << ": " << static_cast<double>(k.frames()) / 44100.0 << " s, Spitze " << spitze(k));
    }
}

TEST_CASE("InstrumentModels HM2 a Messfall Harfe: Abklingen am Ton, Nachklang, Rechenzeit (LUMIVIZ_HM2_MESSUNG)")
{
    // Schreibt je Taste den Ton am ersten Hoerort (12 s gehalten, alle Stegpunkte durch die Antwort des Bodens) als float32 bei
    // 48 kHz nach <ordner>/harfe_<taste>.f32 — gelesen von `proben/2026-12-01_S229_harfe_metallsaiten/edc.py` wie die Aufnahmen —
    // und meldet je Taste den Nachklang (NF1 a) und die Rechenzeit je Sekunde Ton.
    const char* ordner = std::getenv("LUMIVIZ_HM2_MESSUNG");
    if (ordner == nullptr || *ordner == '\0')
    {
        MESSAGE("LUMIVIZ_HM2_MESSUNG=<ordner> schreibt die Toene der Harfe im Bass und meldet Nachklang und Rechenzeit");
        return;
    }
    if (const char* n = std::getenv("LUMIVIZ_POOL_THREADS"); n != nullptr && *n != '\0')
        lumi::core_models::setPoolMax(static_cast<unsigned>(std::stoul(n)));
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const kz::PluckCore kern(spielMitTafel("concert_harp", inst));
    const lumi::body::Body koerper = ladeKoerperDatei("concert_harp");
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
    const std::vector<lumi::body::ModeInBody> moden = lumi::loop::allModes(koerper);
    const double laenge = lumi::body::responseLengthS(moden);
    constexpr lumi::core_models::Frames kToene = 12 * 48000;
    for (const int taste : {28, 31, 33, 35, 36, 38, 40, 41})
    {
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(taste, 440.0 * std::exp2((taste - 69) / 12.0), 0, kToene + 48000, kToene, kFs);
        a.bridge = steg;
        std::vector<lumi::core_models::BridgeForce> kraefte;
        const auto start = std::chrono::steady_clock::now();
        kern.computeAtBridge(a, kraefte);
        const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::vector<double> druck(static_cast<std::size_t>(kToene), 0.0);
        for (const lumi::core_models::BridgeForce& k : kraefte)
        {
            const int punkt = lumi::loop::bridgePointOf(koerper, k.key);
            REQUIRE(punkt >= 0);
            const std::vector<double> h = lumi::loop::soundboardResponse(moden, static_cast<std::size_t>(punkt), 0, 48000, laenge);
            const std::vector<double> p = lumi::loop::soundPressure(k.force, h, 48000);
            for (std::size_t i = 0; i < druck.size() && i < p.size(); ++i) druck[i] += p[i];
        }
        std::ofstream o(std::filesystem::path(ordner) / ("harfe_" + std::to_string(taste) + ".f32"), std::ios::binary);
        for (const double v : druck)
        {
            const auto f = static_cast<float>(v);
            o.write(reinterpret_cast<const char*>(&f), sizeof f);
        }
        CHECK(o.good());
        MESSAGE("Taste " << taste << ": " << kraefte.size() << " Punkte, Rechenzeit " << sek << " s fuer 12 s Ton, Nachklang "
                         << static_cast<double>(kern.tail(a, 120 * 48000)) / kFs << " s");
    }
    // kurze Noten (0,1 / 0,5 / 2 / 5 s): wie der Pegel am Hoerort danach faellt (dB gegen das lauteste Fenster von 0,4 s, Fenster 0,4 s)
    std::vector<std::pair<int, double>> kurze;
    for (const int taste : {28, 36, 41, 43, 48, 52, 55, 60, 64, 72, 84, 96})
        for (const double halten : {0.1, 0.5, 2.0, 5.0}) kurze.emplace_back(taste, halten);
    std::vector<std::string> zeilen(kurze.size());
    lumi::core_models::parallelJe(kurze.size(), [&](std::size_t fall) {
        const int taste = kurze[fall].first;
        const double halten = kurze[fall].second;
        constexpr lumi::core_models::Frames kLang = 45 * 48000;
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(taste, 440.0 * std::exp2((taste - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(halten * kFs), kLang, kFs);
        a.bridge = steg;
        std::vector<lumi::core_models::BridgeForce> kraefte;
        kern.computeAtBridge(a, kraefte);
        std::vector<double> druck(static_cast<std::size_t>(kLang), 0.0), kraftLeistung(static_cast<std::size_t>(kLang), 0.0);
        for (const lumi::core_models::BridgeForce& k : kraefte)
        {
            const std::vector<double> h = lumi::loop::soundboardResponse(moden, static_cast<std::size_t>(lumi::loop::bridgePointOf(koerper, k.key)), 0, 48000, laenge);
            const std::vector<double> p = lumi::loop::soundPressure(k.force, h, 48000);
            for (std::size_t i = 0; i < druck.size() && i < p.size(); ++i) druck[i] += p[i];
            for (std::size_t i = 0; i < kraftLeistung.size(); ++i) kraftLeistung[i] += static_cast<double>(k.force[i]) * k.force[i];
        }
        const std::size_t f = 19200;
        std::vector<double> db, dbKraft;
        for (std::size_t i = 0; i + f <= druck.size(); i += f / 2)
        {
            double s = 0.0;
            for (std::size_t j = i; j < i + f; ++j) s += druck[j] * druck[j];
            db.push_back(10.0 * std::log10(s / static_cast<double>(f) + 1e-300));
            double q = 0.0;  // dazu die Leistung der Stegkraft ueber alle Punkte
            for (std::size_t j = i; j < i + f; ++j) q += kraftLeistung[j];
            dbKraft.push_back(10.0 * std::log10(q / static_cast<double>(f) + 1e-300));
        }
        const double oben = *std::max_element(db.begin(), db.end());
        std::ostringstream zeile;
        for (const double s : {1.0, 2.0, 5.0, 10.0, 15.0, 20.0, 30.0, 40.0})
            zeile << "  " << s << " s: " << std::lround(db[static_cast<std::size_t>(s * kFs / (f / 2))] - oben);
        const double obenKraft = *std::max_element(dbKraft.begin(), dbKraft.end());
        const auto bisKraft = [&](double tief) {
            std::size_t letzte = 0;
            for (std::size_t i = 0; i < dbKraft.size(); ++i)
                if (dbKraft[i] > obenKraft - tief) letzte = i;
            return static_cast<double>(letzte) * (f / 2) / kFs;
        };
        const auto bis = [&](double tief) {
            std::size_t letzte = 0;
            for (std::size_t i = 0; i < db.size(); ++i)
                if (db[i] > oben - tief) letzte = i;
            return static_cast<double>(letzte) * (f / 2) / kFs;
        };
        std::ostringstream aus;
        aus << "kurze Note " << taste << " (" << halten << " s): dB" << zeile.str() << " | ueber -40 dB bis " << bis(40.0) << " s, -50 dB " << bis(50.0)
                              << " s, -60 dB " << bis(60.0) << " s | Stegkraft -50 dB " << bisKraft(50.0) << " s, -60 dB " << bisKraft(60.0)
                              << " s, -70 dB " << bisKraft(70.0) << " s";
        zeilen[fall] = aus.str();
    });
    for (const std::string& z : zeilen) MESSAGE(z);
    std::ostringstream o;
    for (int taste = 25; taste <= 104; taste += 4)
    {
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(taste, 440.0 * std::exp2((taste - 69) / 12.0), 0, 24000, 24000, kFs);
        a.bridge = steg;
        o << " " << taste << ": " << static_cast<double>(kern.tail(a, 120 * 48000)) / kFs;
    }
    MESSAGE("Nachklang je Taste, s (Grenze 120 s):" << o.str());
}

TEST_CASE("InstrumentModels 34k-7f Messfall: Tonhoehe, Lautheit, Abklingen, Rechenzeit je Taste (LUMIVIZ_34K_MESSUNG)")
{
    // Die Zielgroessen der Herleitung §11 am gebauten Kern, je Instrument ueber den ganzen Umfang (Saite wie ohne Angabe, Stufe 0,
    // 3,75 s gehalten wie der Pruefstand, mit Mitschwingen, Tastenstoss und Tafel — der Weg des Programms):
    // - Tonhoehe: `grundtonAusTeiltoenen` ueber 0,1–0,5 s gegen die gleichstufige Stimmung — am starren Steg, an der Stegkraft
    //   des gespielten Punkts und am Druck des ersten Hoerorts (GZ9 a: aus den Teiltoenen, gehaltener Ton); dazu die Saite allein
    //   (sqrt(T/m)/2L ihrer Werte, beim Chor die erste).
    // - Lautheit (KQ34 a, KQ36 a): Momentary-Maximum wie der Pruefstand und die TU-Tabelle (`momentaryMaxWieBezug`) als
    //   Leistungsmittel ueber die Orte ab dem zweiten (Pruefkoerper, 16 Orte in 2,06 m) bzw. die Summe ueber alle Hoerorte eines
    //   Koerpers mit hoechstens zwei; `AudioCore` (gleitend je Wert) an denselben zwei Kanaelen als Gegenprobe.
    // - Abklingen: Pegel 1–2 s gegen 0–0,4 s ab dem Einsatz, ueber dieselben Orte.
    // - Rechenzeit: an fuenf Tasten allein auf einem Thread: 3,75 s gehalten, und 0,5 s gehalten bis −60 dB am Druck (App, NK1 a).
    // `LUMIVIZ_34K_NUR=<koerper,…>`, `LUMIVIZ_34K_KOERPER=<ordner>` (Pruefkoerper `<name>.lvinstbody`; fehlt einer, der
    // mitgelieferte), `LUMIVIZ_POOL_THREADS`. Neben `<datei.md>` je Instrument `<datei>_<koerper>.tsv` (Taste, Mittel, Orte …) wie
    // `proben/2026-11-19_S207_tu_auswerten.py` sie liest (dort ohne die dritte Spalte, den ersten Ort).
    const char* ziel = std::getenv("LUMIVIZ_34K_MESSUNG");
    if (ziel == nullptr || *ziel == '\0')
    {
        MESSAGE("LUMIVIZ_34K_MESSUNG=<datei.md> misst Tonhoehe, Lautheit, Abklingen und Rechenzeit der fuenf gezupften Instrumente");
        return;
    }
    if (const char* n = std::getenv("LUMIVIZ_POOL_THREADS"); n != nullptr && *n != '\0')
        lumi::core_models::setPoolMax(static_cast<unsigned>(std::stoul(n)));
    const std::string nur = std::getenv("LUMIVIZ_34K_NUR") != nullptr ? std::getenv("LUMIVIZ_34K_NUR") : "";
    const std::string ordner = std::getenv("LUMIVIZ_34K_KOERPER") != nullptr ? std::getenv("LUMIVIZ_34K_KOERPER") : "";
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    std::ofstream md(ziel, std::ios::binary);
    REQUIRE(md.good());
    md << "# Gezupfte Saite — Zielgrößen am gebauten Kern (34k-7f)\n\n"
          "> Geschrieben vom Testfall `InstrumentModels 34k-7f Messfall` (`LUMIVIZ_34K_MESSUNG`), nicht von Hand.\n\n";
    const auto cent = [](double a, double b) { return 1200.0 * std::log2(a / b); };
    for (const kz::Preset& v : kz::templates())
    {
        const std::string name = v.name;
        if (!nur.empty() && ("," + nur + ",").find("," + name + ",") == std::string::npos) continue;
        CAPTURE(name);
        const auto t0 = std::chrono::steady_clock::now();
        lumi::body::Body koerper;
        bool pruefkoerper = false;
        if (const auto p = std::filesystem::path(ordner) / (name + ".lvinstbody"); !ordner.empty() && std::filesystem::exists(p))
            pruefkoerper = lumi::loop::loadBody(QString::fromStdString(p.string()), koerper);
        if (!pruefkoerper) koerper = ladeKoerperDatei(name);
        const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
        const std::vector<lumi::body::ModeInBody> moden = lumi::loop::allModes(koerper);
        const double laengeS = lumi::body::responseLengthS(moden);
        const kz::PluckPerformance spiel = spielMitTafel(name, inst);
        const kz::PluckCore kern(spiel);
        const std::size_t orte = koerper.listeningPoints.size(), ab = orte > 2 ? 1 : 0;
        struct Zeile
        {
            double saite = 0.0, starr = 0.0, kraft = 0.0, druck = 0.0, laut = 0.0, abfall = 0.0, gegenprobe = 0.0;
            double teile = 0.0, grund = 0.0;  // Stegkraft: Median der Teiltoene 2-4 und Grundton gegen ihn
            std::vector<double> jeOrt;
            int punkte = 0;
            std::string fehler;
        };
        std::vector<Zeile> z(static_cast<std::size_t>(spiel.noteMax - spiel.noteMin + 1));
        lumi::core_models::parallelJe(z.size(), [&](std::size_t i) {
            Zeile& y = z[i];
            const int note = spiel.noteMin + static_cast<int>(i);
            const double soll = 440.0 * std::exp2((note - 69) / 12.0);
            const kz::PluckNote zn = kz::pluckNote(spiel, note, -1, 0, 1 << 30, kFs);
            if (!zn.errorText.empty() || zn.strings.empty())
            {
                y.fehler = "still";
                return;
            }
            const auto& s0 = zn.strings.front();
            y.saite = cent(std::sqrt(s0.values.tension / s0.values.mass) / (2.0 * s0.length), soll);
            const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(note, soll, 0, static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
            a.notes.front().start = versatz;
            a.notes.front().end = versatz + static_cast<lumi::core_models::Frames>(kFrames);
            const auto tonhoehe = [&](const std::vector<double>& x) {
                const lumi::measure::Fundamental g = lumi::measure::fundamentalFromPartials(x, static_cast<int>(kFs), soll);
                return g.found ? cent(g.hz, soll) : std::nan("");
            };
            {
                lumi::core_models::ToneJob starr = a;
                starr.frames = 28800;
                std::vector<float> ton;
                kern.compute(starr, ton);
                y.starr = tonhoehe(std::vector<double>(ton.begin(), ton.end()));
            }
            a.bridge = steg;
            std::vector<lumi::core_models::BridgeForce> kraefte;
            kern.computeAtBridge(a, kraefte);
            y.punkte = static_cast<int>(kraefte.size());
            std::vector<std::vector<double>> druck(orte, std::vector<double>(kFrames, 0.0));
            for (const lumi::core_models::BridgeForce& k : kraefte)
            {
                std::vector<double> kraft(k.force.begin(), k.force.end());
                for (double& w : kraft) w *= spiel.outputReference;
                if (k.key == zn.bridgeKey)
                {
                    y.kraft = tonhoehe(kraft);
                    const double b = std::numbers::pi * std::numbers::pi * s0.values.bendingStiffness / (s0.values.tension * s0.length * s0.length);
                    const std::vector<std::array<double, 3>> tt = teiltoene(kraft, soll, 4);
                    std::vector<double> d;  // gegen n f (gleichstufig, der erste Teilton der steifen Saite auf der Note)
                    for (std::size_t n = 0; n < tt.size(); ++n)
                    {
                        const double k2 = static_cast<double>((n + 1) * (n + 1));
                        d.push_back(cent(tt[n][0], static_cast<double>(n + 1) * soll * std::sqrt((1.0 + b * k2) / (1.0 + b))));
                    }
                    std::vector<double> oben(d.size() > 1 ? d.begin() + 1 : d.begin(), d.end());
                    std::sort(oben.begin(), oben.end());
                    y.teile = 0.5 * (oben[(oben.size() - 1) / 2] + oben[oben.size() / 2]);
                    y.grund = d.front() - y.teile;
                }
                const int punkt = lumi::loop::bridgePointOf(koerper, k.key);
                if (punkt < 0)
                {
                    y.fehler = "ohne Stegpunkt";
                    return;
                }
                for (std::size_t h = 0; h < orte; ++h)
                {
                    const std::vector<double> antwort = lumi::loop::soundboardResponse(moden, static_cast<std::size_t>(punkt), h, static_cast<int>(kFs), laengeS);
                    const std::vector<double> p = lumi::core_models::convolve(lumi::core_models::fft(), kraft, antwort);
                    const std::size_t vor = lumi::loop::soundboardPreRoll(static_cast<int>(kFs));
                    for (std::size_t j = 0; j < kFrames && vor + j < p.size(); ++j) druck[h][j] += p[vor + j];
                }
            }
            y.druck = tonhoehe(druck.front());
            std::vector<std::vector<double>> gemessen(druck.begin() + static_cast<std::ptrdiff_t>(ab), druck.end());
            for (const std::vector<double>& p : druck) y.jeOrt.push_back(momentaryMaxWieBezug({p}));
            y.laut = momentaryMaxWieBezug(gemessen) - (ab > 0 ? 10.0 * std::log10(static_cast<double>(gemessen.size())) : 0.0);
            y.abfall = rmsDbKanaele(gemessen, kVorlauf + 1.0, kVorlauf + 2.0) - rmsDbKanaele(gemessen, kVorlauf, kVorlauf + 0.4);
            // Gegenprobe AudioCore an den ersten zwei gemessenen Orten (einer: auf beiden Seiten)
            const std::vector<double>& l = gemessen.front();
            const std::vector<double>& r = gemessen.size() > 1 ? gemessen[1] : l;
            std::vector<float> stereo(2 * kFrames);
            double spitze = 1e-30;
            for (std::size_t j = 0; j < kFrames; ++j) spitze = std::max({spitze, std::abs(l[j]), std::abs(r[j])});
            for (std::size_t j = 0; j < kFrames; ++j)
            {
                stereo[2 * j] = static_cast<float>(0.5 * l[j] / spitze);
                stereo[2 * j + 1] = static_cast<float>(0.5 * r[j] / spitze);
            }
            y.gegenprobe = lumi::audio::measureLoudness(stereo, static_cast<int>(kFs)).momentaryMaxLufs + 20.0 * std::log10(2.0 * spitze) -
                           momentaryMaxWieBezug({l, r});
        });
        // die Rechenzeit, allein auf einem Thread
        std::ostringstream zeiten;
        std::shared_ptr<const lumi::loop::SoundboardInSound> boden = lumi::loop::soundboardOf(QStringLiteral("lib:") + QString::fromStdString(name));
        REQUIRE(boden != nullptr);
        for (int q = 0; q < 5; ++q)
        {
            const int note = spiel.noteMin + (spiel.noteMax - spiel.noteMin) * q / 4;
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                             static_cast<lumi::core_models::Frames>(kFrames), kFs);
            a.bridge = boden->bridge;
            double lang = 1e9, kurz = 1e9, kurzS = 0.0;
            for (int mal = 0; mal < 3; ++mal)
            {
                std::vector<lumi::core_models::BridgeForce> kraefte;
                auto s = std::chrono::steady_clock::now();
                kern.computeAtBridge(a, kraefte);
                lang = std::min(lang, std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count());
                lumi::core_models::ToneJob b = lumi::core_models::singleNote(note, a.notes.front().hz, 0, 24000, 0, kFs);
                b.bridge = boden->bridge;
                s = std::chrono::steady_clock::now();
                const lumi::loop::BridgeTone ton = lumi::loop::computeBridgeTone(kern, b, *boden, 30 * 48000);
                kurz = std::min(kurz, std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count());
                kurzS = static_cast<double>(ton.stereo.size() / 2) / kFs;
            }
            zeiten << "| " << note << " | " << lang << " | " << 100.0 * lang / 3.75 << " | " << kurz << " | " << kurzS << " |\n";
        }
        // Kennzahlen
        const int von = name == "concert_harp" ? 38 : spiel.noteMin;  // KQ34 a: die Harfe ab D2
        double hoch = -1e9, tief = 1e9, groesster = 0.0;
        int groessterA = 0, groessterB = 0;
        std::vector<double> spruenge;
        for (std::size_t i = 0; i < z.size(); ++i)
        {
            const int a = spiel.noteMin + static_cast<int>(i);
            if (a < von || !z[i].fehler.empty()) continue;
            hoch = std::max(hoch, z[i].laut);
            tief = std::min(tief, z[i].laut);
            for (std::size_t j = i + 1; j < z.size() && j <= i + 4; ++j)
            {
                if (!z[j].fehler.empty()) continue;
                const double d = std::abs(z[i].laut - z[j].laut);
                spruenge.push_back(d);
                if (d > groesster)
                {
                    groesster = d;
                    groessterA = a;
                    groessterB = spiel.noteMin + static_cast<int>(j);
                }
            }
        }
        std::sort(spruenge.begin(), spruenge.end());
        const double mittlerer = spruenge.empty() ? 0.0 : 0.5 * (spruenge[(spruenge.size() - 1) / 2] + spruenge[spruenge.size() / 2]);
        const auto schlimmste = [&](auto&& feld) {
            double w = 0.0;
            int wo = 0, ueber = 0, ohne = 0;
            for (std::size_t i = 0; i < z.size(); ++i)
            {
                if (!z[i].fehler.empty()) continue;
                const double c = feld(z[i]);
                if (std::isnan(c))
                {
                    ++ohne;
                    continue;
                }
                if (std::abs(c) > 10.0) ++ueber;
                if (std::abs(c) > std::abs(w))
                {
                    w = c;
                    wo = spiel.noteMin + static_cast<int>(i);
                }
            }
            std::ostringstream o;
            o << std::fixed << std::setprecision(1) << w << " an " << wo << ", über 10 Cent " << ueber << ", ohne Ergebnis " << ohne;
            return o.str();
        };
        double gegenprobe = 0.0;
        for (const Zeile& y : z) gegenprobe = std::max(gegenprobe, std::abs(y.gegenprobe));
        const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::ostringstream kopf;
        kopf << std::fixed << std::setprecision(1) << "## " << name << "\n\n- Körper: " << (pruefkoerper ? "Prüfkörper" : "mitgeliefert") << ", " << moden.size() << " Moden, " << orte
             << " Hörorte, Lautheit ab Ort " << ab + 1 << "; " << z.size() << " Tasten, " << sek << " s\n"
             << "- Lautheit ab Taste " << von << ": Spanne / größter / mittlerer Sprung **" << hoch - tief << " / " << groesster << " / " << mittlerer << " LU** (" << groessterA << " / "
             << groessterB << "); gegen `AudioCore` höchstens " << std::setprecision(2) << gegenprobe << " LU\n"
             << "- Tonhöhe, schlimmste Taste (Cent): Saite " << schlimmste([](const Zeile& y) { return y.saite; }) << "; starrer Steg "
             << schlimmste([](const Zeile& y) { return y.starr; }) << "; Stegkraft " << schlimmste([](const Zeile& y) { return y.kraft; }) << "; Druck "
             << schlimmste([](const Zeile& y) { return y.druck; }) << "\n- Teiltöne 2–4 der Stegkraft (Median, gegen die gleichstufige Lage; GZ9 a): " << schlimmste([](const Zeile& y) { return y.teile; })
             << "; Grundton dagegen " << schlimmste([](const Zeile& y) { return y.grund; }) << "\n";
        MESSAGE(kopf.str());
        md << kopf.str() << "\n| Taste | Rechenzeit 3,75 s gehalten (s) | % der Echtzeit | 0,5 s gehalten, bis still (s) | Länge (s) |\n|---|---|---|---|---|\n" << zeiten.str();
        md << "\n| Taste | Saite | starr | Stegkraft | Druck (Cent) | Teiltöne 2–4 | Grundton dagegen | Lautheit | 1–2 s gegen 0–0,4 s (dB) | Punkte |\n|---|---|---|---|---|---|---|---|---|---|\n";
        std::filesystem::path tsvPfad(ziel);
        tsvPfad.replace_filename(tsvPfad.stem().string() + "_" + name + ".tsv");
        std::ofstream tsv(tsvPfad, std::ios::binary);
        for (std::size_t i = 0; i < z.size(); ++i)
        {
            const Zeile& y = z[i];
            const int note = spiel.noteMin + static_cast<int>(i);
            if (!y.fehler.empty())
            {
                md << "| " << note << " | " << y.fehler << " |\n";
                continue;
            }
            md << std::fixed << std::setprecision(1) << "| " << note << " | " << y.saite << " | " << y.starr << " | " << y.kraft << " | " << y.druck << " | " << y.teile << " | " << y.grund << " | " << y.laut << " | " << y.abfall << " | "
               << y.punkte << " |\n";
            tsv << note << "\t" << std::fixed << std::setprecision(3) << y.laut;
            for (const double l : y.jeOrt) tsv << "\t" << l;
            tsv << "\n";
        }
        md << "\n" << std::flush;
        for (const Zeile& y : z) CHECK(y.fehler.empty());
    }
}

TEST_CASE("InstrumentModels RK2 a: die Moden skalar und mit AVX Bit fuer Bit gleich")
{
    // RK2 a (S232): `ModenSchritt` rechnet die Moden der Schleife skalar oder mit AVX. Beide Wege muessen Bit fuer Bit gleich
    // rechnen, sonst hinge der Klang vom Prozessor ab. Je Instrument die Schleife einer Note mit dem Koerper (ein Punkt,
    // D = 2; die Zahl der Moden ist an keinem Koerper ein Vielfaches von 4 — der Rest laeuft mit) und die Note wie im
    // Programm (Mitschwingen: mehrere Punkte), jeweils die Kraft als double bzw. als Ausgabe des Kerns.
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    if (!kz::modesAvxPossible())
    {
        MESSAGE("dieser Rechner kann kein AVX - nur der skalare Weg wird gerechnet");
        CHECK(std::string(kz::modePath().name) == "scalar");
        return;
    }
    struct Wiederherstellen
    {
        ~Wiederherstellen() { kz::setModePath(kz::ModeSelection::Automatic); }
    } wieder;
    CHECK(std::string(kz::modePath().name) == "avx");
    for (const kz::Preset& v : kz::templates())
    {
        const std::string name = v.name;
        CAPTURE(name);
        const kz::PluckPerformance spiel = spielMitTafel(name, inst);
        const auto steg = std::make_shared<const lumi::core_models::Bridge>(
            lumi::body::bridgeFrom(ladeKoerperDatei(v.body.empty() ? v.name : v.body)));  // GS-4-2 a
        CAPTURE(steg->modes.size());
        const kz::PluckCore kern(spiel);
        for (const int note : {spiel.noteMin, (spiel.noteMin + spiel.noteMax) / 2})
        {
            CAPTURE(note);
            const kz::PluckNote zn = kz::pluckNote(spiel, note, -1, 0, 24000, kFs);
            REQUIRE_MESSAGE(zn.errorText.empty(), zn.errorText);
            kz::LoopJob a;
            a.strings = zn.strings;
            a.pluck = zn.pluck;
            a.bridge = steg.get();
            a.points = {steg->pointFor(zn.bridgeKey)};
            REQUIRE(a.points.front() != nullptr);
            a.frames = 24000;
            a.preRoll = kz::kPreRoll;
            lumi::core_models::ToneJob b = lumi::core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, 24000, 24000, kFs);
            b.bridge = steg;
            std::array<kz::LoopForce, 2> schleife;
            std::array<std::vector<lumi::core_models::BridgeForce>, 2> programm;
            for (int w = 0; w < 2; ++w)
            {
                kz::setModePath(w == 0 ? kz::ModeSelection::Scalar : kz::ModeSelection::Avx);
                CHECK(std::string(kz::modePath().name) == (w == 0 ? "scalar" : "avx"));
                schleife[w] = kz::computeLoop(a);
                kern.computeAtBridge(b, programm[w]);
            }
            REQUIRE(schleife[0].points.size() == schleife[1].points.size());
            for (std::size_t p = 0; p < schleife[0].points.size(); ++p)
            {
                CHECK(schleife[0].points[p].vertical == schleife[1].points[p].vertical);
                CHECK(schleife[0].points[p].parallel == schleife[1].points[p].parallel);
            }
            REQUIRE(programm[0].size() == programm[1].size());
            for (std::size_t p = 0; p < programm[0].size(); ++p) CHECK(programm[0][p].force == programm[1][p].force);
            double spitze = 0.0;
            for (const double x : schleife[0].points.front().vertical) spitze = std::max(spitze, std::abs(x));
            CHECK(spitze > 0.0);
        }
    }
}

TEST_CASE("InstrumentModels RK1 Messfall: Rechenzeit je Teil — Aufbau, Schleife, Koerper, Mitschwingen (LUMIVIZ_RK1_MESSUNG)")
{
    // RK1 (S232): wo die Rechenzeit einer Note liegt. Je Instrument an drei Tasten (tiefste, mittlere, hoechste), 3,75 s
    // gehalten wie der Messfall 34k-7f, ein Thread, je Teil das Kleinste aus `LUMIVIZ_RK1_MAL` Laeufen (Vorgabe 3):
    // - Aufbau: `beginneAmSteg` (Note, Quellen per FFT, Durchgriff), Schleife: `weiter` ueber die ganze Note;
    // - drei Fassungen: wie im Programm (Koerper, Mitschwingen), Koerper ohne Mitschwingen („eine Saite“, GZ8 a), starrer Steg;
    // - eine Quelle allein (`quelleImTakt` der ersten gezupften Saite);
    // - Zaehler: gezupfte und mitschwingende Saiten, Stegpunkte, Moden der Datei im Steg.
    // Ergebnis als Tabelle nach `<datei.md>`; `LUMIVIZ_34K_NUR` waehlt Instrumente wie im Messfall 34k-7f.
    const char* ziel = std::getenv("LUMIVIZ_RK1_MESSUNG");
    if (ziel == nullptr || *ziel == '\0')
    {
        MESSAGE("LUMIVIZ_RK1_MESSUNG=<datei.md> misst die Rechenzeit der gezupften Saite je Teil");
        return;
    }
    const int mal = std::getenv("LUMIVIZ_RK1_MAL") != nullptr ? std::max(1, std::atoi(std::getenv("LUMIVIZ_RK1_MAL"))) : 3;
    const std::string nur = std::getenv("LUMIVIZ_34K_NUR") != nullptr ? std::getenv("LUMIVIZ_34K_NUR") : "";
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
    std::ofstream md(ziel, std::ios::binary);
    REQUIRE(md.good());
    md << "# Gezupfte Saite — Rechenzeit je Teil (RK1)\n\n"
          "> Geschrieben vom Testfall `InstrumentModels RK1 Messfall` (`LUMIVIZ_RK1_MESSUNG`), nicht von Hand. 3,75 s gehalten, ein Thread, "
       << "das Kleinste aus " << mal << " Läufen; Sekunden, in Klammern % der Echtzeit.\n\n";
    const auto sekunden = [](auto&& f) {
        const auto s = std::chrono::steady_clock::now();
        f();
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count();
    };
    {
        // RK2: eine FFT der Laenge der Quelle allein (die Quelle rechnet eine vorwaerts fuer das Filter und eine rueckwaerts)
        std::vector<double> x(kz::kSourceLength, 0.0);
        x[1] = 1.0;
        std::vector<std::complex<double>> X(kz::kSourceLength / 2 + 1);
        double fv = 1e9, fr = 1e9;
        for (int m = 0; m < mal; ++m)
        {
            fv = std::min(fv, sekunden([&] { lumi::core_models::fft().forward(x, X); }));
            fr = std::min(fr, sekunden([&] { lumi::core_models::fft().backward(X, x); }));
        }
        md << "Eine FFT mit " << kz::kSourceLength << " Werten: vorwärts " << fv << " s, rückwärts " << fr << " s.\n\n";
    }
    md << "| Instrument | Taste | gezupft / mitschwingend / Punkte / Moden / Glieder des Filters | Quelle allein | Merkwerte der Quelle | "
          "Programm: Aufbau | Schleife | ohne Mitschwingen: Aufbau | Schleife | starr: Aufbau | Schleife | halbe Moden: Schleife | "
          "ohne Dämpfer: Schleife |\n|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
    const auto zelle = [](double s) {
        std::ostringstream o;
        o << std::fixed << std::setprecision(3) << s << " (" << std::setprecision(1) << 100.0 * s / 3.75 << ")";
        return o.str();
    };
    for (const kz::Preset& v : kz::templates())
    {
        const std::string name = v.name;
        if (!nur.empty() && ("," + nur + ",").find("," + name + ",") == std::string::npos) continue;
        CAPTURE(name);
        const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(ladeKoerperDatei(name)));
        const kz::PluckPerformance spiel = spielMitTafel(name, inst);
        kz::PluckPerformance allein = spiel;
        allein.sympatheticResonance = kz::SympatheticResonance::None;
        const kz::PluckCore kern(spiel), kernAllein(allein);
        for (const int note : {spiel.noteMin, (spiel.noteMin + spiel.noteMax) / 2, spiel.noteMax})
        {
            const kz::PluckNote zn = kz::pluckNote(spiel, note, -1, 0, 1 << 30, kFs);
            if (!zn.errorText.empty() || zn.strings.empty()) continue;
            const std::size_t frei = spiel.sympatheticResonance == kz::SympatheticResonance::None ? 0 : kz::freeStrings(spiel, note, -1).size();
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                             static_cast<lumi::core_models::Frames>(kFrames), kFs);
            double quelle = 1e9;
            for (int m = 0; m < mal; ++m)
                quelle = std::min(quelle, sekunden([&] {
                    const auto& s0 = zn.strings.front();
                    (void)kz::sourceInTick(s0.values, s0.length, zn.pluck, kz::kSourceLength / 2, kz::kPreRoll);
                }));
            // RK2: die Merkwerte, die `welleBei` je Frequenz der Quelle holt (kQuelleLaenge / 2 + 1 mal je Saite)
            double merkwerte = 1e9;
            for (int m = 0; m < mal; ++m)
                merkwerte = std::min(merkwerte, sekunden([&] {
                    const auto& s0 = zn.strings.front();
                    double summe = 0.0;
                    for (std::size_t i = 0; i <= kz::kSourceLength / 2; ++i)
                    {
                        summe += lumi::core_models::roundtrip::causallyFitted(s0.values, s0.length).tensionFactor;
                        summe += lumi::core_models::roundtrip::causalLossOn(s0.values, kz::kSourceS0)->step;
                    }
                    CHECK(summe > 0.0);
                }));
            std::size_t punkte = 0;
            const auto messe = [&](const kz::PluckCore& k, std::shared_ptr<const lumi::core_models::Bridge> s) {
                lumi::core_models::ToneJob b = a;
                b.bridge = std::move(s);
                double aufbau = 1e9, schleife = 1e9;
                for (int m = 0; m < mal; ++m)
                {
                    std::unique_ptr<lumi::core_models::BridgeCalculation> r;
                    aufbau = std::min(aufbau, sekunden([&] { r = k.beginAtBridge(b); }));
                    std::vector<lumi::core_models::BridgeForce> kraefte;
                    schleife = std::min(schleife, sekunden([&] { r->advance(static_cast<lumi::core_models::Frames>(kFrames), kraefte); }));
                    if (b.bridge) punkte = std::max(punkte, kraefte.size());
                }
                return std::pair{aufbau, schleife};
            };
            const auto [pa, ps] = messe(kern, steg);
            const auto [aa, as] = messe(kernAllein, steg);
            const auto [sa, ss] = messe(kernAllein, nullptr);
            // RK2 (S232): der Koerper mit der ersten Haelfte seiner Moden und ohne die Daempfer des statistischen Teils
            auto halb = std::make_shared<lumi::core_models::Bridge>(*steg);
            halb->modes.resize(steg->modes.size() / 2);
            for (lumi::core_models::Bridge::Point& p : halb->points) p.form.resize(halb->modes.size());
            auto ohneDaempfer = std::make_shared<lumi::core_models::Bridge>(*steg);
            ohneDaempfer->density = {};
            for (lumi::core_models::Bridge::Point& p : ohneDaempfer->points) p.spread = 0.0;
            const double hs = messe(kernAllein, halb).second, ds = messe(kernAllein, ohneDaempfer).second;
            md << "| " << name << " | " << note << " | " << zn.strings.size() << " / " << frei << " / " << punkte << " / " << steg->modes.size() << " / "
               << zn.strings.front().filter.chain.size() << " | " << zelle(quelle) << " | " << zelle(merkwerte) << " | " << zelle(pa) << " | " << zelle(ps) << " | " << zelle(aa) << " | " << zelle(as) << " | " << zelle(sa) << " | "
               << zelle(ss) << " | " << zelle(hs) << " | " << zelle(ds) << " |\n"
               << std::flush;
            MESSAGE(name << " " << note << ": Programm " << pa + ps << " s, ohne Mitschwingen " << aa + as << " s, starr " << sa + ss << " s");
        }
    }
}

TEST_CASE("InstrumentModels VL7 a Wellenzahl kausal gegen den Bezug")
{
    // Zug und Biegesteife je Saite und Laenge (`umlauf::kausalAngepasst`) gegen `kausal_angepasst` des Bezugs
    // (`proben/2026-11-26_S222_bezug_zupf.py`, S224 mit Python 3.12 gerechnet, S231 nach EK1 a neu): Cembalo T29 (Draht,
    // monofil), Harfe T46 (Darm).
    // VK1 a (S231): geprueft wird die Wirkung, nicht die Faktoren — an Cembalo T29 hat die Anpassung ein flaches Tal (der Bezug
    // springt bei Zug ·(1 ± 10⁻¹⁵) um 10⁻⁹ / 10⁻⁷ in den Faktoren, der Rest um 10⁻⁶ Cent). Die Lage der Teiltoene 1–30 der steifen
    // Saite mit T′ und EI′ des Kerns gegen die mit den Faktoren des Bezugs und der Rest gegen den des Bezugs je ≤ 10⁻³ Cent; die
    // Faktoren nur gemeldet
    auto pruefeWirkung = [](const kz::StringValues& w, double L, const lumi::core_models::roundtrip::CausallyFitted& a, double zug, double steife, double rest) {
        auto lage = [&](double zf, double sf, int n) {
            const double T = w.tension * zf, EI = w.bendingStiffness * sf;
            return n * std::sqrt(T / w.mass) / (2.0 * L) * std::sqrt(1.0 + std::numbers::pi * std::numbers::pi * EI / (T * L * L) * n * n);
        };
        double groesster = 0.0;
        for (int n = 1; n <= 30; ++n) groesster = std::max(groesster, std::abs(1200.0 * std::log2(lage(a.tensionFactor, a.stiffnessFactor, n) / lage(zug, steife, n))));
        MESSAGE("  Lage der Teiltoene 1-30 gegen den Bezug " << groesster << " Cent, Rest " << a.restCent - rest << " Cent; Faktoren gegen den Bezug "
                                                              << a.tensionFactor / zug - 1.0 << " / " << a.stiffnessFactor / steife - 1.0);
        CHECK(groesster <= 1e-3);
        CHECK(std::abs(a.restCent - rest) <= 1e-3);
    };
    struct Stich
    {
        const char* vorlage;
        int taste;
        double zug, steife, rest;
    };
    for (const Stich& st : {Stich{"harpsichord", 29, 1.0007807199138525, 0.9972206881802084, 0.26822303178496276},
                            Stich{"concert_harp", 46, 1.0252016250026506, 1.068424222291864, 0.5005072822824226}})
    {
        CAPTURE(st.vorlage);
        const kz::Preset* v = nullptr;
        for (const kz::Preset& x : kz::templates())
            if (x.name == st.vorlage) v = &x;
        REQUIRE(v != nullptr);
        const std::optional<kz::KeyString> s = kz::keyStringFrom(v->performance, st.taste);
        REQUIRE(s);
        const auto t0 = std::chrono::steady_clock::now();
        const lumi::core_models::roundtrip::CausallyFitted a = lumi::core_models::roundtrip::causallyFitted(s->values, s->length);
        const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        MESSAGE(std::string(st.vorlage) << " T" << st.taste << ": T'/T " << std::setprecision(17) << a.tensionFactor << ", EI'/EI " << a.stiffnessFactor << ", Rest " << a.restCent << " Cent, " << sek << " s");
        pruefeWirkung(s->values, s->length, a, st.zug, st.steife, st.rest);
        CHECK(std::isfinite(lumi::core_models::roundtrip::wavenumber(s->values, s->length, 2.0 * std::numbers::pi * 1000.0).real()));
    }
    // Laute 38 (Chor 1, Oktavsaite und Grundsaite): die Saiten aus der Note wie der Kern
    const std::array<std::array<double, 3>, 2> laute = {std::array{1.0413077123818064, 1.0939958477835081, 2.29005858611776},
                                                        std::array{1.022193464471286, 1.06266389396794, 0.5017354587070623}};
    const kz::Preset* v = nullptr;
    for (const kz::Preset& x : kz::templates())
        if (x.name == "lute") v = &x;
    REQUIRE(v != nullptr);
    kz::PluckPerformance spiel = v->performance;
    {
        QFile datei(QString::fromStdString(umlaufDatei().string()));
        REQUIRE(datei.open(QIODevice::ReadOnly));
        const QJsonObject inst = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
        spiel.roundTrip = kz::roundTripTableEntries(lumi::loop::valuesFromJson(tafelDerListe(), inst.value(QStringLiteral("lute")).toObject()).list(kz::kRoundTripTable));
    }
    const kz::PluckNote note = kz::pluckNote(spiel, 38, -1, 0, 48000, 48000.0);
    REQUIRE_MESSAGE(note.errorText.empty(), note.errorText);
    REQUIRE(note.strings.size() == 2);
    for (std::size_t i = 0; i < 2; ++i)
    {
        CAPTURE(i);
        const lumi::core_models::roundtrip::CausallyFitted a = lumi::core_models::roundtrip::causallyFitted(note.strings[i].values, note.strings[i].length);
        const std::complex<double> k = lumi::core_models::roundtrip::wavenumber(note.strings[i].values, note.strings[i].length, 2.0 * std::numbers::pi * 73.3915);
        MESSAGE("lute T38 Saite " << i << ": L " << note.strings[i].length << ", T'/T " << a.tensionFactor << ", EI'/EI " << a.stiffnessFactor << ", Rest "
                                  << a.restCent << " Cent, k(73,39 Hz) " << std::setprecision(17) << k.real() << " " << k.imag());
        pruefeWirkung(note.strings[i].values, note.strings[i].length, a, laute[i][0], laute[i][1], laute[i][2]);
    }
}

// ---------------------------------------------------------------- 34k-8d: Artikulationen

namespace
{
/// Ein Fall aus `werte/zupf_artikulationen.txt` (`proben/2026-12-03_S235_bezug_artikulationen.py`).
struct ArtikulationsFall
{
    std::string name;
    int taste = 0;
    std::map<std::string, double> angaben;               ///< aus der Zeile `fall`: Name, Wert
    std::vector<std::pair<std::size_t, double>> punkte;  ///< Palm mute: Takte, rho
    std::array<double, 3> kraft{}, oben{}, gegen{};
    std::array<double, 2> glatt{}, flaeche{}, leer{};
    std::array<double, 4> genau{};
    std::vector<std::array<double, 3>> teiltoene;
};

std::vector<ArtikulationsFall> liesArtikulationen(const std::string& vorsilbe)
{
    std::vector<ArtikulationsFall> faelle;
    std::ifstream f(testpfade::ordner() / "werte" / "zupf_artikulationen.txt");
    REQUIRE(f.good());
    std::string zeile;
    bool dabei = false;
    while (std::getline(f, zeile))
    {
        if (zeile.empty() || zeile[0] == '#') continue;
        std::istringstream z(zeile);
        std::string art;
        z >> art;
        if (art == "fall")
        {
            ArtikulationsFall x;
            z >> x.name;
            dabei = x.name.rfind(vorsilbe, 0) == 0;
            if (!dabei) continue;
            std::string schluessel;
            double wert = 0.0;
            while (z >> schluessel >> wert) x.angaben[schluessel] = wert;
            x.taste = static_cast<int>(x.angaben.at("taste"));
            faelle.push_back(x);
            continue;
        }
        if (!dabei) continue;
        ArtikulationsFall& s = faelle.back();
        if (art == "kraft") z >> s.kraft[0] >> s.kraft[1] >> s.kraft[2];
        else if (art == "oben") z >> s.oben[0] >> s.oben[1] >> s.oben[2];
        else if (art == "gegen") z >> s.gegen[0] >> s.gegen[1] >> s.gegen[2];
        else if (art == "hoerortglatt") z >> s.glatt[0] >> s.glatt[1];
        else if (art == "flaeche") z >> s.flaeche[0] >> s.flaeche[1];
        else if (art == "genau") z >> s.genau[0] >> s.genau[1] >> s.genau[2] >> s.genau[3];
        else if (art == "leer") z >> s.leer[0] >> s.leer[1];
        else if (art == "punkte")
        {
            std::size_t t = 0;
            double r = 0.0;
            while (z >> t >> r) s.punkte.emplace_back(t, r);
            z.clear();
        }
        else if (art == "teilton")
        {
            int n = 0;
            std::array<double, 3> x{};
            z >> n >> x[0] >> x[1] >> x[2];
            s.teiltoene.push_back(x);
        }
        REQUIRE_FALSE(z.fail());
    }
    return faelle;
}

/// Wie weit unter dem fruehen Band (0-0,1 s) das spaete (1-3 s) noch geprueft wird. Darunter liegt der Boden der Bandmessung:
/// die Stegkraft der Gitarre traegt einen langsam abklingenden Gleichanteil (S235 gemessen: Mittel 1,4 in 0-0,1 s, 0,28 in
/// 1-3 s, mit und ohne Hand, mit Koerper und am starren Steg gleich — seit 34k-7d, am Hoerort ohne Wirkung, der Druck folgt
/// der Beschleunigung), der im Band ab 20 Hz rund 97 dB unter dem Anfang als Boden leckt. Bei 80 dB liegt er 17 dB darunter.
constexpr double kSpaetAbstandDb = 80.0;
/// Teiltoene bis so weit unter dem staerksten mit hoechstens 1 Cent, darunter bis 60 dB mit hoechstens 3 Cent: unter Palm mute
/// klingen sie in einigen hundert ms ab, ihr Gipfel ist dann mehrere Cent breit (S235, Taste 69 Teilton 2: −51 dB, 95 dB
/// Abfall frueh → spaet, 2,1 Cent). Gesetzt nach der ersten Messung.
constexpr double kCentAbstandDb = 40.0;

/// Die Kraft des Kerns am Stegpunkt der Note gegen einen Fall des Bezugs: Baender, ueber 4 kHz, Teiltoene, geglaetteter
/// Hoerort — die Schwellen wie beim Lautenzug (34k-7d-6), dazu `kSpaetAbstandDb` und `kCentAbstandDb`. `f0`: der Grundton,
/// an dem der Bezug die Teiltoene misst.
void pruefeGegenBezug(const ArtikulationsFall& f, const std::vector<lumi::core_models::BridgeForce>& k, double bezug, const lumi::body::Body& koerper,
                      const std::vector<lumi::body::ModeInBody>& moden, double f0)
{
    REQUIRE_FALSE(k.empty());
    std::vector<double> kraft(kFrames);
    for (std::size_t i = 0; i < kFrames; ++i) kraft[i] = static_cast<double>(k.front().force[i]) * bezug;
    const double v = kVorlauf;
    const std::array<double, 3> dK = {bandDb(kraft, v, v + 0.1) - f.kraft[0], bandDb(kraft, v, v + 1.0) - f.kraft[1], bandDb(kraft, 1.0, 3.0) - f.kraft[2]};
    for (std::size_t j = 0; j < 3; ++j)
        if (j < 2 || f.kraft[2] >= f.kraft[0] - kSpaetAbstandDb) CHECK(std::abs(dK[j]) <= kBandGrenzeDb[j]);
    std::array<double, 3> dO{};
    for (std::size_t j = 0; j < 3; ++j)
    {
        dO[j] = bandDb(kraft, v, v + 0.4, kObenBaender[j][0], kObenBaender[j][1]) - f.oben[j];
        if (f.oben[j] >= f.kraft[1] - kObenAbstandDb) CHECK(std::abs(dO[j]) <= kObenGrenzeDb);
    }
    const std::vector<std::array<double, 3>> tt = teiltoene(kraft, f0);
    REQUIRE(tt.size() == f.teiltoene.size());
    double staerkster = -1e300, cent = 0.0, frueh = 0.0;
    for (const auto& t : f.teiltoene) staerkster = std::max(staerkster, t[1]);
    for (std::size_t n = 0; n < tt.size(); ++n)
    {
        if (f.teiltoene[n][1] < staerkster - 60.0) continue;
        CAPTURE(n + 1);
        const double dc = std::abs(1200.0 * std::log2(tt[n][0] / f.teiltoene[n][0])), df = std::abs(tt[n][1] - f.teiltoene[n][1]);
        const bool stark = f.teiltoene[n][1] >= staerkster - kCentAbstandDb;
        CHECK(dc <= (stark ? 1.0 : 3.0));
        CHECK(df <= (stark ? 1.0 : 2.0));
        if (stark) cent = std::max(cent, dc);
        frueh = std::max(frueh, df);
    }
    const int punkt = lumi::loop::bridgePointOf(koerper, k.front().key);
    REQUIRE(punkt >= 0);
    const std::vector<std::vector<double>> glatt = glatterHoerort(kraft, moden, punkt, koerper.listeningPoints.size());
    const double dLufs = momentaryMaxWieBezug(glatt) - f.glatt[0];
    const double dAbfall = rmsDbKanaele(glatt, 1.0, 2.0) - rmsDbKanaele(glatt, kVorlauf, kVorlauf + 0.4) - f.glatt[1];
    CHECK(std::abs(dLufs) <= 0.05);
    CHECK(std::abs(dAbfall) <= 0.3);
    MESSAGE(f.name << ": Kraft " << dK[0] << " / " << dK[1] << " / " << dK[2] << " dB, ueber 4 kHz " << dO[0] << " " << dO[1] << " " << dO[2] << " dB | Teiltoene " << cent
                   << " Cent, frueh " << frueh << " dB | geglaettet " << dLufs << " LU, Abfall " << dAbfall << " dB");
}

QJsonObject umlaufInstrumente()
{
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    return QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
}
}  // namespace

TEST_CASE("InstrumentModels 34k-8d-1 Palm mute gegen den Bezug (ZG7 a)")
{
    // Die Gitarre mit Koerper, die Hand 20-60 mm vom Steg, Mute 0,6, gegen `werte/zupf_artikulationen.txt` — dort genau das
    // Modell des Kerns (drei Punkte auf ganzen Takten, Streuung), geschlossen je Frequenz
    const std::vector<ArtikulationsFall> faelle = liesArtikulationen("palmmute_");
    REQUIRE(faelle.size() == 5u);
    const QJsonObject inst = umlaufInstrumente();
    const lumi::body::Body koerper = ladeKoerperDatei("classical_guitar");
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
    const std::vector<lumi::body::ModeInBody> moden = lumi::loop::allModes(koerper);
    const kz::PluckPerformance spiel = spielMitTafel("classical_guitar", inst);
    const double bezug = spiel.outputReference > 0.0 ? spiel.outputReference : 1.0;
    const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
    for (const ArtikulationsFall& f : faelle)
    {
        CAPTURE(f.name);
        gleich(spiel.palmMute, f.angaben.at("mute"), "mute");
        gleich(spiel.palmMuteFrom, f.angaben.at("von"), "von");
        gleich(spiel.palmMuteTo, f.angaben.at("bis"), "bis");
        // die Punkte des Kerns an der Saite der Note wie der Bezug
        const kz::PluckNote note = kz::pluckNote(spiel, f.taste, -1, 0, static_cast<long long>(kFrames), kFs);
        REQUIRE(note.errorText.empty());
        REQUIRE(note.strings.size() == 1u);
        const std::vector<kz::RingPoint> punkte = kz::palmMutePoints(spiel, note.strings.front().values);
        REQUIRE(punkte.size() == f.punkte.size());
        for (std::size_t i = 0; i < punkte.size(); ++i)
        {
            CHECK(punkte[i].ticks == f.punkte[i].first);
            CHECK(punkte[i].rho == doctest::Approx(f.punkte[i].second).epsilon(1e-12));
        }
        lumi::core_models::ToneJob auftrag = lumi::core_models::singleNote(f.taste, 440.0 * std::exp2((f.taste - 69) / 12.0), 0,
                                                                static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
        auftrag.notes.front().start = versatz;
        auftrag.notes.front().end = versatz + static_cast<lumi::core_models::Frames>(kFrames);
        auftrag.notes.front().damped = true;
        auftrag.bridge = steg;
        // ohne die mitschwingenden Saiten: der Bezug rechnet die gespielte allein
        kz::PluckPerformance allein = spiel;
        allein.sympatheticResonance = kz::SympatheticResonance::None;
        std::vector<lumi::core_models::BridgeForce> k;
        kz::PluckCore(allein).computeAtBridge(auftrag, k);
        REQUIRE(k.size() == 1u);
        pruefeGegenBezug(f, k, bezug, koerper, moden, 440.0 * std::exp2((f.taste - 69) / 12.0));
        MESSAGE(f.name << " (Bezug): gegen ohne Hand " << f.gegen[0] << " LU, Abfall mal " << f.gegen[1] << ", " << f.gegen[2]
                       << " Cent | drei Punkte gegen die Flaeche " << f.flaeche[0] << " LU, " << f.flaeche[1] << " Cent");
        CHECK(std::abs(f.flaeche[0]) <= 0.06);  // ZG7 a: drei Punkte gegen die genaue Flaeche (Bezug)
        CHECK(std::abs(f.flaeche[1]) <= 0.12);
    }
}

TEST_CASE("InstrumentModels 34k-8d-1 Palm mute: passiv mit Durchgriff, Punkte, Harfe und Cembalo ohne (ZG7 a)")
{
    const QJsonObject inst = umlaufInstrumente();
    SUBCASE("passiv: Gitarre, Laute, Oud mit Koerper, jeder Chor leer, am 7. und 12. Bund, Mute 0,6 / 1 / 2")
    {
        // der Kipppunkt von ZG7 a: die Punkte im Ring mit dem Durchgriff am Steg ueber alle Stegpunkte (DSP1 a). Je Note 4 s
        // gehalten: ohne mitschwingende Saiten endlich und am Ende mindestens 10 dB unter 0,25-0,5 s; mit ihnen in der Summe nicht
        // ueber dem Ton ohne Hand, und nach 2 s mindestens 30 dB darunter — die Hand daempft auch die mitschwingenden Saiten
        // (ZG10 a; S235 gemessen mit allen Saiten −52 … −89 dB, mit nur der Note −0,4 … −42 dB). Gemessen im Band
        // 20 Hz - 20 kHz (der Gleichanteil der Stegkraft klingt langsam ab und haengt nicht an der Hand, `kSpaetAbstandDb`)
        for (const auto& [name, koerperName] : {std::pair<const char*, const char*>{"classical_guitar", "classical_guitar"}, {"lute", "lute"}, {"oud", "oud"}})
        {
            CAPTURE(name);
            const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(ladeKoerperDatei(koerperName)));
            const kz::PluckPerformance spiel = spielMitTafel(name, inst);
            struct Fall
            {
                int note = 0, saite = 0;
                double mute = 0.0;
            };
            std::vector<Fall> faelle;
            for (std::size_t c = 0; c < spiel.stringSet.courses.size(); ++c)
                for (const int bund : {0, 7, 12})
                    for (const double mute : {0.6, 1.0, 2.0}) faelle.push_back({spiel.stringSet.courses[c].openNote + bund, static_cast<int>(c), mute});
            constexpr lumi::core_models::Frames kLang = 4 * 48000;
            std::vector<std::array<double, 5>> erg(faelle.size());  // endlich, frueh dB, spaet dB, Summe gegen ohne dB, 2-3,5 s gegen ohne dB
            lumi::core_models::parallelJe(faelle.size(), [&](std::size_t i) {
                const Fall& f = faelle[i];
                kz::PluckPerformance s = spiel;
                s.palmMute = f.mute;
                kz::PluckPerformance allein = s;
                allein.sympatheticResonance = kz::SympatheticResonance::None;
                lumi::core_models::ToneJob a = lumi::core_models::singleNote(f.note, 440.0 * std::exp2((f.note - 69) / 12.0), 0, kLang, kLang, kFs);
                a.notes.front().stringIndex = f.saite;
                a.bridge = steg;
                const auto summe = [&](const kz::PluckPerformance& spielHier, bool gedaempft) {
                    a.notes.front().damped = gedaempft;
                    std::vector<lumi::core_models::BridgeForce> k;
                    kz::PluckCore(spielHier).computeAtBridge(a, k);
                    std::vector<double> x(static_cast<std::size_t>(kLang), 0.0);
                    for (const lumi::core_models::BridgeForce& p : k)
                        for (std::size_t j = 0; j < x.size(); ++j) x[j] += p.force[j];
                    return x;
                };
                const std::vector<double> mit = summe(s, true), ohne = summe(s, false), einzeln = summe(allein, true);
                const auto endlich = [](const std::vector<double>& x) { return std::all_of(x.begin(), x.end(), [](double y) { return std::isfinite(y); }); };
                erg[i] = {endlich(mit) && endlich(einzeln) ? 1.0 : 0.0, bandDb(einzeln, 0.25, 0.5), bandDb(einzeln, 3.5, 4.0),
                          bandDb(mit, 0.0, 4.0) - bandDb(ohne, 0.0, 4.0), bandDb(mit, 2.0, 3.5) - bandDb(ohne, 2.0, 3.5)};
            });
            double knappst = -1e9, summe = -1e9, nachhall = -1e9;
            for (std::size_t i = 0; i < faelle.size(); ++i)
            {
                CAPTURE(faelle[i].note);
                CAPTURE(faelle[i].mute);
                CHECK(erg[i][0] == 1.0);
                CHECK(erg[i][2] <= erg[i][1] - 10.0);
                CHECK(erg[i][3] <= 0.1);
                CHECK(erg[i][4] <= -30.0);
                knappst = std::max(knappst, erg[i][2] - erg[i][1]);
                summe = std::max(summe, erg[i][3]);
                nachhall = std::max(nachhall, erg[i][4]);
            }
            MESSAGE(std::string(name) << ": " << faelle.size() << " Noten, am Ende hoechstens " << knappst << " dB gegen 0,25-0,5 s, Energie gegen ohne Hand hoechstens " << summe
                                      << " dB, nach 2 s hoechstens " << nachhall << " dB");
        }
    }
    SUBCASE("die Punkte: drei Mitten auf ganzen Takten, gleiche Takte zusammen, rho im Ganzen Mute²")
    {
        kz::PluckPerformance s = spielMitTafel("classical_guitar", inst);
        const lumi::core_models::roundtrip::StringValues e4 = s.stringSet.courses[5].strings[0].values;
        const double c0 = std::sqrt(e4.tension / e4.mass);
        const std::vector<kz::RingPoint> p = kz::palmMutePoints(s, e4);
        REQUIRE(p.size() == 3u);
        double rho = 0.0;
        for (std::size_t i = 0; i < 3; ++i)
        {
            const double x = 0.020 + (static_cast<double>(i) + 0.5) * 0.040 / 3.0;
            CHECK(p[i].ticks == static_cast<std::size_t>(std::llround(x * kz::kLoopRate / c0)));
            rho += p[i].rho;
        }
        CHECK(rho == doctest::Approx(0.36).epsilon(1e-12));
        s.palmMuteFrom = 0.0;
        s.palmMuteTo = 1e-5;  // alle drei auf einem Takt (wenigstens 1)
        const std::vector<kz::RingPoint> q = kz::palmMutePoints(s, e4);
        REQUIRE(q.size() == 1u);
        CHECK(q.front().ticks == 1u);
        CHECK(q.front().rho == doctest::Approx(0.36).epsilon(1e-12));
        s.palmMuteTo = 0.0;
        CHECK(kz::palmMutePoints(s, e4).empty());
    }
    SUBCASE("Harfe und Cembalo lesen Palm mute nicht (kein Saitensatz)")
    {
        for (const char* name : {"concert_harp", "harpsichord"})
        {
            CAPTURE(name);
            const kz::PluckCore kern(spielMitTafel(name, inst));
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(60, 261.63, 0, 24000, 24000, kFs);
            std::vector<lumi::core_models::BridgeForce> ohne, mit;
            kern.computeAtBridge(a, ohne);
            a.notes.front().damped = true;
            kern.computeAtBridge(a, mit);
            REQUIRE(mit.size() == ohne.size());
            for (std::size_t p = 0; p < mit.size(); ++p) CHECK(mit[p].force == ohne[p].force);
        }
    }
    SUBCASE("die Schleife weist Punkte ab, die nicht passen")
    {
        const kz::PluckPerformance s = spielMitTafel("classical_guitar", inst);
        kz::PluckNote note = kz::pluckNote(s, 64, 5, 0, 4800, kFs);
        REQUIRE(note.errorText.empty());
        lumi::core_models::Bridge starr;
        starr.points.push_back({note.bridgeKey, {}, 0.0});
        kz::LoopJob a;
        a.strings = note.strings;
        a.pluck = note.pluck;
        a.bridge = &starr;
        a.points = {&starr.points.front()};
        a.frames = 480;
        a.preRoll = kz::kPreRoll;
        a.strings.front().points = {{5, 0.1}, {5, 0.1}};
        CHECK_THROWS_AS(kz::Loop{a}, std::invalid_argument);
        a.strings.front().points = {{0, 0.1}};
        CHECK_THROWS_AS(kz::Loop{a}, std::invalid_argument);
        a.strings.front().points = {{3, -0.1}};
        CHECK_THROWS_AS(kz::Loop{a}, std::invalid_argument);
        a.strings.front().points = {{static_cast<std::size_t>(a.strings.front().filter.delayWhole), 0.1}};
        CHECK_THROWS_AS(kz::Loop{a}, std::invalid_argument);
        a.strings.front().points = {{3, 0.1}, {7, 0.1}};
        CHECK_NOTHROW(kz::Loop{a});
    }
}

namespace
{
/// Ein Flageolett an der Gitarre: die klingende Note, Teilton `n`, ohne Saite (der Kern greift wie der Bezug).
lumi::core_models::ToneJob flageolettAuftrag(int klingend, int n, lumi::core_models::Frames versatz, std::shared_ptr<const lumi::core_models::Bridge> steg)
{
    lumi::core_models::ToneJob a = lumi::core_models::singleNote(klingend, 440.0 * std::exp2((klingend - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                      static_cast<lumi::core_models::Frames>(kFrames), kFs);
    a.notes.front().start = versatz;
    a.notes.front().end = versatz + static_cast<lumi::core_models::Frames>(kFrames);
    a.notes.front().partial = n;
    a.bridge = std::move(steg);
    return a;
}
}  // namespace

TEST_CASE("InstrumentModels 34k-8d-2 Flageolett gegen den Bezug (ZG5 a)")
{
    // Die Gitarre mit Koerper, Saiten 6 / 3 / 1 leer, Teilton 2 / 3 / 5, gegen `werte/zupf_artikulationen.txt` — dort das Modell
    // des Kerns geschlossen: die Bilder der Zupfkraft an der Saite ohne Finger, der Rest an der Saite mit Finger
    const std::vector<ArtikulationsFall> faelle = liesArtikulationen("flageolett_");
    REQUIRE(faelle.size() == 9u);
    const QJsonObject inst = umlaufInstrumente();
    const lumi::body::Body koerper = ladeKoerperDatei("classical_guitar");
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
    const std::vector<lumi::body::ModeInBody> moden = lumi::loop::allModes(koerper);
    kz::PluckPerformance spiel = spielMitTafel("classical_guitar", inst);
    spiel.sympatheticResonance = kz::SympatheticResonance::None;  // der Bezug rechnet die gespielte Saite allein
    const kz::PluckCore kern(spiel);
    const double bezug = spiel.outputReference > 0.0 ? spiel.outputReference : 1.0;
    const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
    for (const ArtikulationsFall& f : faelle)
    {
        CAPTURE(f.name);
        gleich(spiel.flageoletPressure, f.angaben.at("touch"), "touch");
        gleich(spiel.flageoletFingertipWidth, f.angaben.at("kuppe"), "kuppe");
        const int n = static_cast<int>(f.angaben.at("teilton"));
        const int gegriffen = static_cast<int>(f.angaben.at("gegriffen"));
        std::vector<lumi::core_models::BridgeForce> k;
        kern.computeAtBridge(flageolettAuftrag(f.taste, n, versatz, steg), k);
        REQUIRE(k.size() == 1u);
        pruefeGegenBezug(f, k, bezug, koerper, moden, n * 440.0 * std::exp2((gegriffen - 69) / 12.0));
        MESSAGE(f.name << " (Bezug): gegen die Saite mit Finger ohne Kuppe " << f.genau[0] << " LU, " << f.genau[1] << " / " << f.genau[2] << " / " << f.genau[3]
                       << " dB | gegen die leere Saite Energie 0,5 s " << f.leer[0] << " dB, " << f.leer[1] << " LU");
        // ZG5 a: das Modell trifft die Saite mit Finger am gehaltenen Ton; der Unterschied ist die Kuppe (Annahme 10 mm)
        CHECK(std::abs(f.genau[0]) <= 0.5);
    }
}

TEST_CASE("InstrumentModels 34k-8d-2 Flageolett: in Stuecken, Teilton 1 wie bisher, Cembalo ohne (ZG5 a)")
{
    const QJsonObject inst = umlaufInstrumente();
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(ladeKoerperDatei("classical_guitar")));
    const kz::PluckCore gitarre(spielMitTafel("classical_guitar", inst));
    SUBCASE("in Stuecken Bit fuer Bit wie am Stueck (NK1 a): der Rest laeuft ueber die Grenzen")
    {
        lumi::core_models::ToneJob a = flageolettAuftrag(52, 2, 0, steg);
        a.frames = 24000;
        std::vector<lumi::core_models::BridgeForce> ganz;
        gitarre.computeAtBridge(a, ganz);
        const std::unique_ptr<lumi::core_models::BridgeCalculation> r = gitarre.beginAtBridge(a);
        REQUIRE(r);
        std::vector<std::vector<float>> stuecke(ganz.size());
        for (lumi::core_models::Frames s = 0; s < a.frames; s += 1777)
        {
            std::vector<lumi::core_models::BridgeForce> teil;
            r->advance(std::min<lumi::core_models::Frames>(1777, a.frames - s), teil);
            for (std::size_t p = 0; p < teil.size(); ++p) stuecke[p].insert(stuecke[p].end(), teil[p].force.begin(), teil[p].force.end());
        }
        for (std::size_t p = 0; p < ganz.size(); ++p) CHECK(stuecke[p] == ganz[p].force);
    }
    SUBCASE("Teilton 1 ist die Note ohne Flageolett, Bit fuer Bit")
    {
        lumi::core_models::ToneJob a = flageolettAuftrag(52, 1, 0, steg);
        a.frames = 9600;
        std::vector<lumi::core_models::BridgeForce> eins, ohne;
        gitarre.computeAtBridge(a, eins);
        lumi::core_models::ToneJob b = lumi::core_models::singleNote(52, 440.0 * std::exp2((52 - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames), 9600, kFs);
        b.bridge = steg;
        gitarre.computeAtBridge(b, ohne);
        REQUIRE(eins.size() == ohne.size());
        for (std::size_t p = 0; p < eins.size(); ++p) CHECK(eins[p].force == ohne[p].force);
    }
    SUBCASE("Das Cembalo liest das Flageolett nicht (kein Saitensatz, keine Pedale; die Harfe seit GS-5-4)")
    {
        const kz::PluckCore kern(spielMitTafel("harpsichord", inst));
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(60, 261.63, 0, 24000, 24000, kFs);
        std::vector<lumi::core_models::BridgeForce> ohne, mit;
        kern.computeAtBridge(a, ohne);
        a.notes.front().partial = 2;
        kern.computeAtBridge(a, mit);
        REQUIRE(mit.size() == ohne.size());
        for (std::size_t p = 0; p < mit.size(); ++p) CHECK(mit[p].force == ohne[p].force);
        CHECK(kern.tail(a, 1'000'000'000) == kern.tail(lumi::core_models::singleNote(60, 261.63, 0, 24000, 24000, kFs), 1'000'000'000));
    }
}

namespace
{
/// Der Betrag der Stegkraft bei `hz` im Fenster `von` … `bis` (s), mit Hann-Fenster (eine Stelle der DFT).
double betragBei(const std::vector<float>& x, double hz, double von, double bis)
{
    const auto a = static_cast<std::size_t>(von * kFs), b = std::min(x.size(), static_cast<std::size_t>(bis * kFs));
    double re = 0.0, im = 0.0;
    for (std::size_t i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i - a) / static_cast<double>(b - a));
        const double phi = 2.0 * std::numbers::pi * hz * static_cast<double>(i) / kFs;
        re += w * x[i] * std::cos(phi);
        im -= w * x[i] * std::sin(phi);
    }
    return std::hypot(re, im);
}
}  // namespace

TEST_CASE("InstrumentModels GS-5-4 Flageolett an der Harfe (GS13 a)")
{
    // Die Harfe spielt das Flageolett wie Gitarre und Laute (ZG5 a): die Note ist die klingende Hoehe, gezupft ist die Saite eine
    // Oktave tiefer unter dem Diagramm, der Handballen liegt an ihrer Mitte. Gegen aussen geprueft: dieselbe Saite (Stegpunkt) wie
    // der normale Zupf eine Oktave tiefer, und an ihr der Grundton gegen den zweiten Teilton um wenigstens 20 dB tiefer als beim
    // normalen Zupf (der Knoten des zweiten Teiltons liegt unter der Hand, der Grundton hat dort einen Bauch).
    const QJsonObject inst = umlaufInstrumente();
    const kz::PluckPerformance harfe = spielMitTafel("concert_harp", inst);
    REQUIRE(harfe.hasPedals);
    const kz::PluckCore kern(harfe);
    const auto frames = static_cast<lumi::core_models::Frames>(kFs / 2);
    for (const int saite : {48, 60, 67})  // C3, C4, G4: die gezupften Saiten
    {
        CAPTURE(saite);
        const double f1 = 440.0 * std::exp2((saite - 69) / 12.0);
        lumi::core_models::ToneJob normal = lumi::core_models::singleNote(saite, f1, 0, frames, frames, kFs);
        lumi::core_models::ToneJob flag = lumi::core_models::singleNote(saite + 12, 2.0 * f1, 0, frames, frames, kFs);
        flag.notes.front().partial = 2;
        std::vector<lumi::core_models::BridgeForce> n, f;
        kern.computeAtBridge(normal, n);
        kern.computeAtBridge(flag, f);
        REQUIRE_FALSE(n.empty());
        REQUIRE_FALSE(f.empty());
        CHECK(f.front().key == n.front().key);  // dieselbe Saite
        const auto abstandDb = [&](const std::vector<float>& x) {
            return 20.0 * std::log10(betragBei(x, f1, 0.1, 0.5) / betragBei(x, 2.0 * f1, 0.1, 0.5));
        };
        const double normalDb = abstandDb(n.front().force), flagDb = abstandDb(f.front().force);
        MESSAGE("Harfe Saite " << saite << ": Grundton gegen Teilton 2, normal " << normalDb << " dB, Flageolett " << flagDb << " dB");
        CHECK(flagDb <= normalDb - 20.0);
    }
    // Teilton 1 rechnet an der Harfe Bit fuer Bit wie die Note ohne Teilton
    lumi::core_models::ToneJob eins = lumi::core_models::singleNote(60, 261.63, 0, 24000, 24000, kFs), ohne = eins;
    eins.notes.front().partial = 1;
    std::vector<lumi::core_models::BridgeForce> a, b;
    kern.computeAtBridge(eins, a);
    kern.computeAtBridge(ohne, b);
    REQUIRE(a.size() == b.size());
    for (std::size_t p = 0; p < a.size(); ++p) CHECK(a[p].force == b[p].force);
}

TEST_CASE("InstrumentModels 34k-8d-2 Aufbau des Flageoletts (nur Zahlen, Kipppunkt ZG5 a)")
{
    // ZG5 a kippt auf b, wenn der Aufbau einer Note mit Flageolett ueber rund 30 ms mehr braucht als ohne. Je das kleinste aus drei
    // Laeufen; Sekunden nur im selben Lauf vergleichen
    const QJsonObject inst = umlaufInstrumente();
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(ladeKoerperDatei("classical_guitar")));
    const kz::PluckCore gitarre(spielMitTafel("classical_guitar", inst));
    const auto aufbau = [&](const lumi::core_models::ToneJob& a) {
        double best = 1e9;
        for (int r = 0; r < 3; ++r)
        {
            const auto t0 = std::chrono::steady_clock::now();
            const std::unique_ptr<lumi::core_models::BridgeCalculation> s = gitarre.beginAtBridge(a);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        return best;
    };
    double schlimmste = 0.0;
    for (const auto& [gegriffen, n] : {std::pair{40, 2}, std::pair{40, 5}, std::pair{55, 3}, std::pair{64, 2}, std::pair{64, 5}})
    {
        const int klingend = gegriffen + static_cast<int>(std::lround(12.0 * std::log2(static_cast<double>(n))));
        const double mit = aufbau(flageolettAuftrag(klingend, n, 0, steg)), ohne = aufbau(flageolettAuftrag(gegriffen, 1, 0, steg));
        schlimmste = std::max(schlimmste, mit - ohne);
        MESSAGE("Gitarre " << gegriffen << " Teilton " << n << ": Aufbau ohne " << 1000.0 * ohne << " ms, mit Flageolett " << 1000.0 * mit << " ms, mehr "
                           << 1000.0 * (mit - ohne) << " ms");
    }
    MESSAGE("hoechstens " << 1000.0 * schlimmste << " ms mehr (Kipppunkt ZG5 a: rund 30 ms)");
    CHECK(schlimmste > 0.0);
}

TEST_CASE("InstrumentModels 34k-8d-3 Tapping und Pull-off gegen den Bezug (ZG8 a, ZG9 a)")
{
    // Die Gitarre mit Koerper ohne mitschwingende Saiten, gegen `werte/zupf_artikulationen.txt`: Tapping auf die leere Saite (das
    // Saitenende um die Hoehe ueber dem Bund), die Quelle des Pull-off allein (ein Zupf am alten Bund auf der neuen Laenge)
    const QJsonObject inst = umlaufInstrumente();
    const lumi::body::Body koerper = ladeKoerperDatei("classical_guitar");
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
    const std::vector<lumi::body::ModeInBody> moden = lumi::loop::allModes(koerper);
    kz::PluckPerformance spiel = spielMitTafel("classical_guitar", inst);
    spiel.sympatheticResonance = kz::SympatheticResonance::None;
    const kz::PluckCore kern(spiel);
    const double bezug = spiel.outputReference > 0.0 ? spiel.outputReference : 1.0;
    const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
    SUBCASE("Tapping")
    {
        const std::vector<ArtikulationsFall> faelle = liesArtikulationen("tapping_");
        REQUIRE(faelle.size() == 6u);
        for (const ArtikulationsFall& f : faelle)
        {
            CAPTURE(f.name);
            const int chor = static_cast<int>(f.angaben.at("saite"));
            const int leer = spiel.stringSet.courses[static_cast<std::size_t>(chor)].openNote;
            gleich(kz::heightAboveFret(spiel, leer, f.taste - leer, 0.0), f.angaben.at("hoehe"), "hoehe");
            gleich(spiel.tappingTempo, f.angaben.at("tempo"), "tempo");
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(f.taste, 440.0 * std::exp2((f.taste - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                              static_cast<lumi::core_models::Frames>(kFrames), kFs);
            a.notes.front().start = versatz;
            a.notes.front().end = versatz + static_cast<lumi::core_models::Frames>(kFrames);
            a.notes.front().stringIndex = chor;
            a.notes.front().tapped = true;
            a.bridge = steg;
            std::vector<lumi::core_models::BridgeForce> k;
            kern.computeAtBridge(a, k);
            REQUIRE(k.size() == 1u);
            pruefeGegenBezug(f, k, bezug, koerper, moden, 440.0 * std::exp2((f.taste - 69) / 12.0));
        }
    }
    SUBCASE("die Quelle des Pull-off")
    {
        const std::vector<ArtikulationsFall> faelle = liesArtikulationen("pulloff_");
        REQUIRE(faelle.size() == 3u);
        for (const ArtikulationsFall& f : faelle)
        {
            CAPTURE(f.name);
            gleich(spiel.pullOffDepth, f.angaben.at("tiefe"), "tiefe");
            gleich(spiel.pullOffAngle, f.angaben.at("winkel"), "winkel");
            const int chor = static_cast<int>(f.angaben.at("saite"));
            const int leer = spiel.stringSet.courses[static_cast<std::size_t>(chor)].openNote;
            const kz::PluckNote note = kz::pluckNote(spiel, f.taste, chor, 0, static_cast<long long>(kFrames), kFs);
            REQUIRE(note.errorText.empty());
            kz::LoopJob a;
            a.strings = note.strings;
            a.pluck = kz::PluckSpec{};
            a.pluck.place = note.strings.front().length * std::exp2(-(f.angaben.at("von") - (f.taste - leer)) / 12.0);
            a.pluck.displacement = spiel.pullOffDepth;
            a.pluck.angleDegrees = spiel.pullOffAngle;
            a.pluck.width = spiel.width;
            a.bridge = steg.get();
            a.points = {steg->pointFor(note.bridgeKey)};
            REQUIRE(a.points.front() != nullptr);
            a.frames = kFrames;
            a.preRoll = kVorlauf;
            const kz::LoopForce s = kz::computeLoop(a);
            lumi::core_models::BridgeForce k;
            k.key = note.bridgeKey;
            k.force.assign(s.points.front().vertical.begin(), s.points.front().vertical.end());
            pruefeGegenBezug(f, {k}, 1.0, koerper, moden, 440.0 * std::exp2((f.taste - 69) / 12.0));
        }
    }
}

TEST_CASE("InstrumentModels 34k-8d-3 Sprung nach Hammer-on und Pull-off gegen die Messung S136 (ZG8 a)")
{
    // Wie S136 an den Aufnahmen (Mitsou 2023, verzerrt, Untergrenze): der Pegel 0-40 ms nach dem Wechsel gegen 10 ms davor, die
    // Kette am Kern mit Koerper, gezupft bei Stufe 0 und −9, der Wechsel nach 250 ms. Gemessen Hammer-on Median +3,3 dB
    // (P10 +0,6, P90 +7,2), Pull-off +2,7 dB (+0,9 … +6,9); der Pruefstand S234 schaetzte mit Leistungen +3,6 / +2,7 dB.
    // LI2 a (S239): gemessen an der Stegkraft im Band ab 20 Hz — S136 mass an E-Gitarren, also an der Saite. Der geglaettete
    // Hoerort (bis S238) traegt keine Phase und legt Energie der neuen Quelle vor den Wechsel; ohne jede Quelle streute der Sprung
    // dort an der Laute um −14,6 … +10,4 dB (`proben/2026-12-04_S239_linke_hand_stegkraft.md`)
    const QJsonObject inst = umlaufInstrumente();
    const lumi::body::Body koerper = ladeKoerperDatei("classical_guitar");
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
    kz::PluckPerformance spiel = spielMitTafel("classical_guitar", inst);
    spiel.sympatheticResonance = kz::SympatheticResonance::None;
    const std::map<int, int> chor = {{40, 0}, {45, 1}, {50, 2}, {55, 3}, {59, 4}, {64, 5}};
    const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
    constexpr lumi::core_models::Frames kWechsel = 12000;  // 250 ms
    const auto sprungMit = [&](const kz::PluckCore& kern, int leer, int von, int bund, int stufe) {
        lumi::core_models::ToneJob a;
        a.rate = kFs;
        a.frames = static_cast<lumi::core_models::Frames>(kFrames);
        a.velocityLevel = stufe;
        a.bridge = steg;
        lumi::core_models::ChainNote n1, n2;
        n1.start = versatz, n1.end = versatz + kWechsel, n1.note = leer + von, n1.hz = 440.0 * std::exp2((n1.note - 69) / 12.0);
        n1.stringIndex = chor.at(leer), n1.fret = von;
        n2 = n1;
        n2.start = versatz + kWechsel, n2.end = versatz + 3 * kWechsel, n2.note = leer + bund, n2.hz = 440.0 * std::exp2((n2.note - 69) / 12.0);
        n2.fret = bund, n2.slur = lumi::core_models::Slur::Legato;
        a.notes = {n1, n2};
        std::vector<lumi::core_models::BridgeForce> k;
        kern.computeAtBridge(a, k);
        std::vector<double> kraft(k.front().force.begin(), k.front().force.end());
        const double t = kVorlauf + static_cast<double>(kWechsel) / kFs;
        return bandDb(kraft, t, t + 0.04) - bandDb(kraft, t - 0.01, t);
    };
    const auto median = [](std::vector<double> v) {
        std::sort(v.begin(), v.end());
        return v.size() % 2 ? v[v.size() / 2] : 0.5 * (v[v.size() / 2 - 1] + v[v.size() / 2]);
    };
    const std::vector<std::array<int, 3>> hammerFaelle = {{55, 5, 6}, {55, 5, 7}, {55, 5, 8}, {64, 5, 7}, {40, 5, 7}, {59, 1, 3}, {50, 7, 9}, {55, 0, 2}};
    const std::vector<std::array<int, 3>> pullFaelle = {{55, 7, 5}, {55, 6, 5}, {55, 8, 5}, {64, 7, 5}, {40, 7, 5}, {55, 2, 0}};
    const auto sprungeVon = [&](const kz::PluckPerformance& s, const std::vector<std::array<int, 3>>& faelle) {
        const kz::PluckCore kern(s);
        std::vector<double> aus;
        for (const auto& [leer, von, bund] : faelle)
            for (const int stufe : {0, -9}) aus.push_back(sprungMit(kern, leer, von, bund, stufe));
        return aus;
    };
    // Messfall (S235): `LUMIVIZ_8D3_ANPASSUNG=1` — der Median am Kern ueber das Tempo des Hammer-on und die Tiefe des Pull-off
    if (std::getenv("LUMIVIZ_8D3_ANPASSUNG") != nullptr)
    {
        for (const double v : {2.0, 2.4, 2.5, 2.6, 2.7, 2.8, 3.0, 4.0, 5.0, 6.0, 8.0})
        {
            kz::PluckPerformance s = spiel;
            s.legatoTempo = v;
            const std::vector<double> x = sprungeVon(s, hammerFaelle);
            MESSAGE("Hammer-on " << v << " m/s: Median " << median(x) << " dB (" << *std::min_element(x.begin(), x.end()) << " … "
                                 << *std::max_element(x.begin(), x.end()) << ")");
        }
        for (const double mm : {0.0, 0.5, 1.0, 1.7, 2.5})
        {
            kz::PluckPerformance s = spiel;
            s.pullOffDepth = mm / 1000.0;
            const std::vector<double> x = sprungeVon(s, pullFaelle);
            MESSAGE("Pull-off " << mm << " mm: Median " << median(x) << " dB (" << *std::min_element(x.begin(), x.end()) << " … "
                                << *std::max_element(x.begin(), x.end()) << ")");
        }
    }
    const std::vector<double> hammer = sprungeVon(spiel, hammerFaelle), pull = sprungeVon(spiel, pullFaelle);
    const double mh = median(hammer), mp = median(pull);
    MESSAGE("Hammer-on: Median " << mh << " dB (" << *std::min_element(hammer.begin(), hammer.end()) << " … " << *std::max_element(hammer.begin(), hammer.end())
                                 << "), gemessen +3,3 (P10 +0,6, P90 +7,2) | Pull-off: Median " << mp << " dB (" << *std::min_element(pull.begin(), pull.end())
                                 << " … " << *std::max_element(pull.begin(), pull.end()) << "), gemessen +2,7 (+0,9 … +6,9)");
    CHECK(mh >= 0.6);
    CHECK(mh <= 7.2);
    CHECK(mp >= 0.9);
    CHECK(mp <= 6.9);
}

TEST_CASE("InstrumentModels 34k-8d-3 Ruhe in der Mitte des Rings, Saitenlage, Harfe ohne (ZG8 a, ZG9 a)")
{
    SUBCASE("ruheInDieMitte: die aelteren Takte nach hinten, dazwischen null")
    {
        // der Ring mit 12 Plaetzen, geschrieben wird an 10, gelesen 6 dahinter (an 4): unterwegs 4 5 6 7 8 9 (aelteste zuerst)
        std::vector<double> ring(12);
        for (std::size_t i = 0; i < ring.size(); ++i) ring[i] = static_cast<double>(i);
        kz::restIntoCenter(ring, 10, 6, 9);
        // gelesen wird jetzt 9 dahinter (an 1): die drei aeltesten, drei Nullen, die drei neuesten
        const std::vector<double> soll = {4, 5, 6, 0, 0, 0, 7, 8, 9};
        for (std::size_t i = 0; i < soll.size(); ++i) CHECK(ring[(1 + i) % 12] == soll[i]);
        CHECK_THROWS_AS(kz::restIntoCenter(ring, 10, 9, 9), std::invalid_argument);
        CHECK_THROWS_AS(kz::restIntoCenter(ring, 10, 6, 12), std::invalid_argument);
    }
    const QJsonObject inst = umlaufInstrumente();
    SUBCASE("die Saitenlage: Gitarre wie der Pruefstand S234, Laute am 9. Bund, Oud am Sattel")
    {
        const kz::PluckPerformance g = spielMitTafel("classical_guitar", inst);
        CHECK(kz::heightAboveFret(g, 55, 12, 0) == doctest::Approx(0.0033).epsilon(1e-12));
        CHECK(kz::heightAboveFret(g, 55, 0, 0) == doctest::Approx(0.00041).epsilon(1e-12));
        // gegriffen bei 5, ueber Bund 7: die Gerade von der Bundebene am 5. Bund zur Hoehe am Steg (2 · 3,3 − 0,41 mm)
        const double steg = 2.0 * 0.0033 - 0.00041;
        CHECK(kz::heightAboveFret(g, 55, 7, 5) == doctest::Approx(steg * (1.0 - std::exp2(-7.0 / 12.0) / std::exp2(-5.0 / 12.0))).epsilon(1e-12));
        const kz::PluckPerformance l = spielMitTafel("lute", inst);
        CHECK(kz::heightAboveFret(l, l.stringSet.courses.front().openNote, 9, 0) == doctest::Approx(0.0045).epsilon(1e-12));
        CHECK(kz::heightAboveFret(l, l.stringSet.courses.back().openNote, 9, 0) == doctest::Approx(0.0028).epsilon(1e-12));
        const kz::PluckPerformance o = spielMitTafel("oud", inst);
        CHECK(kz::heightAboveFret(o, o.stringSet.courses.back().openNote, 0, 0) == doctest::Approx(0.0010).epsilon(1e-12));
        CHECK(kz::heightAboveFret(o, o.stringSet.courses.back().openNote, 7, 0) == doctest::Approx(0.0035).epsilon(1e-12));
        const kz::PluckPerformance h = spielMitTafel("concert_harp", inst);
        CHECK(kz::heightAboveFret(h, 60, 5, 0) == 0.0);
    }
    SUBCASE("Pull-off ohne Zupf: beim Verlaengern ruht das neue Stueck (die Energie springt nicht wie im Ring aus 34k-8c)")
    {
        // starrer Steg, G-Saite 7 → 5; der Pruefstand S234 (`legato_sprung`): die Saite gegen vor dem Sprung +0,13 … +0,15 dB, der
        // Ring aus 34k-8c im Mittel 0,2 … 0,3 dB darunter
        kz::PluckPerformance s = spielMitTafel("classical_guitar", inst);
        s.sympatheticResonance = kz::SympatheticResonance::None;
        s.pullOffDepth = 0.0;
        const kz::PluckCore kern(s);
        lumi::core_models::ToneJob a;
        a.rate = kFs;
        a.frames = 48000;
        lumi::core_models::ChainNote n1;
        n1.start = 0, n1.end = 12000, n1.note = 62, n1.hz = 440.0 * std::exp2((62 - 69) / 12.0), n1.stringIndex = 3, n1.fret = 7;
        lumi::core_models::ChainNote n2 = n1;
        n2.start = 12000, n2.end = 48000, n2.note = 60, n2.hz = 440.0 * std::exp2((60 - 69) / 12.0), n2.fret = 5;
        n2.slur = lumi::core_models::Slur::Legato;
        a.notes = {n1, n2};
        std::vector<lumi::core_models::BridgeForce> k;
        kern.computeAtBridge(a, k);
        std::vector<double> x(k.front().force.begin(), k.front().force.end());
        const double t = kz::kPreRoll + 0.25;
        const double vor = bandDb(x, t - 0.05, t), nach = bandDb(x, t + 0.01, t + 0.06);
        // S235: mit der Ruhe +0,93 dB, ohne sie +0,26 dB — das ruhende Stueck gibt der Welle eine Kante, die im breiten Band
        // traegt (die Probe S234 zaehlt nur die Teiltoene 1-12); die Mechanik prueft `ruheInDieMitte` oben, hier nur, dass nichts
        // waechst
        MESSAGE("Pull-off ohne Zupf, G 7 → 5: 50 ms nach gegen 50 ms vor dem Wechsel " << nach - vor << " dB");
        CHECK(std::isfinite(nach - vor));
        CHECK(nach - vor <= 3.0);
    }
    SUBCASE("Harfe und Cembalo lesen getippt nicht")
    {
        for (const char* name : {"concert_harp", "harpsichord"})
        {
            CAPTURE(name);
            const kz::PluckCore kern(spielMitTafel(name, inst));
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(60, 261.63, 0, 24000, 24000, kFs);
            std::vector<lumi::core_models::BridgeForce> ohne, mit;
            kern.computeAtBridge(a, ohne);
            a.notes.front().tapped = true;
            kern.computeAtBridge(a, mit);
            REQUIRE(mit.size() == ohne.size());
            for (std::size_t p = 0; p < mit.size(); ++p) CHECK(mit[p].force == ohne[p].force);
        }
    }
}

namespace
{
/// 34k-8d-4 (GW3 a): der Pegel des Teiltons n (Grundton etwa `f0`) im Fenster von … bis (s), hochgerechnet auf den Zeitpunkt
/// `auf` — die Frequenz am Gipfel des Hann-Spektrums ueber das ganze Fenster (2¹⁸ Werte, parabolisch im Logarithmus), der Pegel
/// an ihr in vier gleichen Stuecken (Hann), eine Gerade durch die vier (das Abklingen), ausgewertet bei `auf`.
double teiltonAuf(const std::vector<double>& x, double f0, int n, double von, double bis, double auf)
{
    const auto a = static_cast<std::size_t>(von * kFs), e = static_cast<std::size_t>(bis * kFs);
    constexpr std::size_t N = std::size_t{1} << 18;
    const std::vector<double> w = hann(e - a);
    std::vector<double> buf(N, 0.0);
    for (std::size_t i = 0; i < e - a; ++i) buf[i] = x[a + i] * w[i];
    std::vector<std::complex<double>> X(N / 2 + 1);
    lumi::core_models::fft().forward(buf, X);
    const double df = kFs / static_cast<double>(N);
    std::size_t best = 1;
    double sb = -1.0;
    for (std::size_t i = 1; i + 1 < X.size(); ++i)
    {
        const double hz = static_cast<double>(i) * df;
        if (hz > f0 * (n - 0.3) && hz < f0 * (n + 0.3) && std::abs(X[i]) > sb)
        {
            sb = std::abs(X[i]);
            best = i;
        }
    }
    const double y0 = std::log(std::abs(X[best - 1]) + 1e-300), y1 = std::log(std::abs(X[best]) + 1e-300), y2 = std::log(std::abs(X[best + 1]) + 1e-300);
    const double fn = (static_cast<double>(best) + 0.5 * (y0 - y2) / (y0 - 2.0 * y1 + y2)) * df;
    constexpr int kStuecke = 4;
    double st = 0.0, sy = 0.0, stt = 0.0, sty = 0.0;
    const std::size_t laenge = (e - a) / kStuecke;
    const std::vector<double> hw = hann(laenge);
    for (int k = 0; k < kStuecke; ++k)
    {
        const std::size_t s0 = a + static_cast<std::size_t>(k) * laenge;
        std::complex<double> summe = 0.0;
        for (std::size_t i = 0; i < laenge; ++i)
            summe += x[s0 + i] * std::polar(1.0, -2.0 * std::numbers::pi * fn * static_cast<double>(s0 + i) / kFs) * hw[i];
        const double t = (static_cast<double>(s0) + 0.5 * static_cast<double>(laenge)) / kFs;
        const double y = 20.0 * std::log10(std::abs(summe) + 1e-300);
        st += t, sy += y, stt += t * t, sty += t * y;
    }
    const double steigung = (kStuecke * sty - st * sy) / (kStuecke * stt - st * st);
    return (sy - steigung * st) / kStuecke + steigung * auf;
}

/// 34k-8d-4: zwei Noten derselben Saite, die zweite mit `bindung` ab `wechsel` Frames; Stegkraft am ersten Punkt.
std::vector<double> ketteAmSteg(const kz::PluckCore& kern, int chor, int leer, int von, int nach, lumi::core_models::Slur bindung, lumi::core_models::Frames wechsel,
                                lumi::core_models::Frames frames, std::shared_ptr<const lumi::core_models::Bridge> steg = nullptr)
{
    lumi::core_models::ToneJob a;
    a.rate = kFs;
    a.frames = frames;
    a.bridge = std::move(steg);
    lumi::core_models::ChainNote n1;
    n1.start = 0, n1.end = wechsel, n1.note = leer + von, n1.hz = 440.0 * std::exp2((n1.note - 69) / 12.0), n1.stringIndex = chor, n1.fret = von;
    lumi::core_models::ChainNote n2 = n1;
    n2.start = wechsel, n2.end = frames, n2.note = leer + nach, n2.hz = 440.0 * std::exp2((n2.note - 69) / 12.0), n2.fret = nach;
    n2.slur = bindung;
    a.notes = {n1, n2};
    std::vector<lumi::core_models::BridgeForce> k;
    kern.computeAtBridge(a, k);
    REQUIRE(!k.empty());
    return {k.front().force.begin(), k.front().force.end()};
}
}  // namespace

TEST_CASE("InstrumentModels 34k-8d-4 Slide: Verlust je Slide, glattes Gleiten (ZG8 a, GW1 a)")
{
    // Starrer Steg. Der Pegel im Band ab 20 Hz (`bandDb`, die Stegkraft traegt einen Gleichanteil) 20–120 ms nach der Ankunft des
    // Slide gegen denselben Weg mit anderem Wert — alles andere ist gleich, die Differenz ist allein, was 8d-4 dazu tut
    const QJsonObject inst = umlaufInstrumente();
    constexpr lumi::core_models::Frames kWechsel = 12000, kFramesKette = 36000;
    const double ankunft = kz::kPreRoll + static_cast<double>(kWechsel) / kFs;
    const auto nachher = [&](const std::vector<double>& x) { return bandDb(x, ankunft + 0.02, ankunft + 0.12); };
    SUBCASE("Gitarre: −2 dB je Slide gegen ohne Verlust, ueber Saite, Weite und Gleitdauer")
    {
        kz::PluckPerformance mit = spielMitTafel("classical_guitar", inst);
        mit.sympatheticResonance = kz::SympatheticResonance::None;
        REQUIRE(mit.slideLossDb == 2.0);
        double groesste = 0.0;
        for (const double ms : {5.0, 20.0, 60.0})
        {
            mit.glideMsPerSemitone = ms;
            kz::PluckPerformance ohne = mit;
            ohne.slideLossDb = 0.0;
            const kz::PluckCore km(mit), ko(ohne);
            for (const auto& [chor, leer] : {std::pair{5, 64}, std::pair{2, 50}, std::pair{0, 40}})
                for (const int weite : {1, 3, 7})
                {
                    CAPTURE(ms);
                    CAPTURE(leer);
                    CAPTURE(weite);
                    // Ist das Fenster kuerzer als rund ein Umlauf, trifft der Widerstand nur den Teil der Welle, der gerade am Ende
                    // vorbeikommt — der Verlust haengt dann an der Phase des Beginns (S136 streut bei 5–10 ms −1,7 … −2,6 dB); gesucht
                    // ist die Spitze am Mittel ueber die Phase. Darum dort das Mittel ueber acht Lagen des Beginns in einer Periode
                    const double periode = kFs / (440.0 * std::exp2((leer + 2 - 69) / 12.0));
                    const bool kurz = ms * weite / 1000.0 < 1.5 * periode / kFs;
                    const int lagen = kurz ? 8 : 1;
                    double summe = 0.0, lo = 1e9, hi = -1e9;
                    for (int j = 0; j < lagen; ++j)
                    {
                        const auto w = kWechsel + static_cast<lumi::core_models::Frames>(std::llround(periode * j / lagen));
                        const double ab = kz::kPreRoll + static_cast<double>(w) / kFs;
                        const double dj = bandDb(ketteAmSteg(km, chor, leer, 2, 2 + weite, lumi::core_models::Slur::Slide, w, kFramesKette), ab + 0.02, ab + 0.12) -
                                          bandDb(ketteAmSteg(ko, chor, leer, 2, 2 + weite, lumi::core_models::Slur::Slide, w, kFramesKette), ab + 0.02, ab + 0.12);
                        summe += dj;
                        lo = std::min(lo, dj);
                        hi = std::max(hi, dj);
                    }
                    const double d = summe / lagen;
                    groesste = std::max(groesste, std::abs(d + 2.0));
                    if (kurz) MESSAGE("Gitarre " << leer << ", " << weite << " Buende, " << ms << " ms: Mittel ueber die Phase " << d << " dB (" << lo << " … " << hi << ")");
                    else MESSAGE("Gitarre " << leer << ", " << weite << " Buende, " << ms << " ms: " << d << " dB");
                    // S237 nach GW5 a gemessen (GW6 a): ab 20 ms je Halbton −2,00 … −2,04 dB, bei 5 ms −1,70 … −2,20 dB (S136 streut
                    // dort −1,7 … −2,6 dB; je Phase −1,0 … −3,0 dB, mit 32 statt 8 Phasen auf 0,003 dB dasselbe Mittel). Bis S236
                    // stand hier 0,2 dB bei −1,84 … −2,17 dB — der Wert trug das Pumpen des Umlauffilters (GW4 a)
                    CHECK(std::abs(d + 2.0) <= (ms < 10.0 ? 0.35 : 0.05));
                }
        }
        MESSAGE("Gitarre, 27 Slides: groesste Abweichung von −2 dB " << groesste << " dB");
    }
    SUBCASE("glatt: je Teilton gegen L0 / L1 (GW3 a, GW7 a), an der Oud −2 dB je Slide")
    {
        // GW3 a: je Teilton auf demselben Ton — das Abklingen 0,24 s vor dem Beginn und 0,24 s nach der Ankunft je fuer sich
        // angepasst und beide auf die Mitte des Slide hochgerechnet; ihr Abstand ist, was das Gleiten tut, der Verlust der Saite
        // kommt darin nicht vor. Langsam gegen den Umlauf bleibt je Teilton E / ω (Pakarinen u. a. 2005), die Schnelle waechst wie
        // 1 / L: 20 lg(L0 / L1). Die Saite mit bewegtem Ende nach d'Alembert trifft das ohne Verlust auf 0,015 dB
        // (`proben/2026-12-04_S236_slide_glatt.txt`), ein Abbild des Rings mit Faktor und ohne Ruhe auf 0,11 dB. Die Ruhe beim
        // Verlaengern zusammen mit dem Faktor laege abwaerts doppelt, der Faktor mit dem Verzug des Rings statt des Umlaufs wirkte zu
        // 70 %; ein Vergleich mit einer gehaltenen Note liegt um das andere Abklingen der Lagen daneben (S236: bis 3,4 dB)
        // Gemessen an einer einzelnen Saite: an der Oud schweben die zwei Saiten eines Chors, die Teiltoene schwanken in 0,24 s um
        // bis 10 dB und tragen keine Gerade (S236). Die G-Saite der Gitarre, hier ohne Buende gesetzt — `bundlos`, `Lagelauf` und
        // der Faktor sind fuer jeden Saitensatz dieselben; der Verlust je Slide dazu an der Oud selbst
        kz::PluckPerformance glatt = spielMitTafel("classical_guitar", inst);
        glatt.sympatheticResonance = kz::SympatheticResonance::None;
        glatt.stringSet.fretless = true;
        glatt.glideMsPerSemitone = 40.0;
        glatt.slideLossDb = 0.0;
        kz::PluckPerformance verlust = spielMitTafel("oud", inst);
        verlust.sympatheticResonance = kz::SympatheticResonance::None;
        REQUIRE(verlust.stringSet.fretless);
        verlust.glideMsPerSemitone = 40.0;
        kz::PluckPerformance verlustOhne = verlust;
        verlustOhne.slideLossDb = 0.0;
        const kz::PluckCore kg(glatt), kv(verlust), kvo(verlustOhne);
        const std::size_t c = 3;  // G
        const int leer = glatt.stringSet.courses[c].openNote;
        const std::size_t cv = verlust.stringSet.courses.size() - 2;
        const int leerV = verlust.stringSet.courses[cv].openNote;
        constexpr lumi::core_models::Frames kAnkunft = 43200, kAlle = 57600;  // 0,9 s, 1,2 s
        const double ankunft = kz::kPreRoll + static_cast<double>(kAnkunft) / kFs;
        double groesste = 0.0;
        for (const auto& [von, nach] : {std::pair{2, 3}, std::pair{2, 5}, std::pair{2, 9}, std::pair{3, 2}, std::pair{5, 2}, std::pair{9, 2}})
        {
            CAPTURE(von);
            CAPTURE(nach);
            const double start = ankunft - std::abs(nach - von) * glatt.glideMsPerSemitone / 1000.0, mitte = 0.5 * (start + ankunft);
            const std::vector<double> x = ketteAmSteg(kg, static_cast<int>(c), leer, von, nach, lumi::core_models::Slur::Slide, kAnkunft, kAlle);
            const double f0 = 440.0 * std::exp2((leer + von - 69) / 12.0), f1 = 440.0 * std::exp2((leer + nach - 69) / 12.0);
            const double soll = 20.0 * std::log10(std::exp2((nach - von) / 12.0));
            // GW4 a (S236 / S237): bis S236 lag schon der Grundton bis 3,5 dB daneben, die Teiltoene 2–6 bis 25 dB — das
            // Umlauffilter behielt beim Umstimmen seinen Zustand (transponierte Direktform II) und gab je Umstimmen einen Stoss.
            // Seit GW5 a (Direktform I, das Glied liest im Ring) gemessen: Grundton <= 0,05 dB, Teiltoene 2–6 <= 0,95 dB.
            // GW7 a: Grundton 0,1 dB, Teiltoene 2–6 1,2 dB (an Teiltoenen 37–46 dB unter dem Grundton weicht schon die exakte
            // Saite um bis 2,2 dB ab, `proben/2026-12-04_S237_slide_je_teilton.txt`)
            std::ostringstream zeile;
            for (int n = 1; n <= 6; ++n)
            {
                CAPTURE(n);
                const double d = teiltonAuf(x, f1, n, ankunft + 0.01, ankunft + 0.25, mitte) - teiltonAuf(x, f0, n, start - 0.25, start - 0.01, mitte);
                zeile << " " << n << ": " << d;
                if (n == 1) groesste = std::max(groesste, std::abs(d - soll));
                CHECK(std::abs(d - soll) <= (n == 1 ? 0.1 : 1.2));
            }
            MESSAGE("G ohne Buende " << von << " → " << nach << ", soll " << soll << " dB je Teilton:" << zeile.str());
            const double v = nachher(ketteAmSteg(kv, static_cast<int>(cv), leerV, von, nach, lumi::core_models::Slur::Slide, kWechsel, kFramesKette)) -
                             nachher(ketteAmSteg(kvo, static_cast<int>(cv), leerV, von, nach, lumi::core_models::Slur::Slide, kWechsel, kFramesKette));
            CHECK(std::abs(v + 2.0) <= 0.1);
        }
        MESSAGE("glatt: groesste Abweichung des Grundtons von L0 / L1 " << groesste << " dB");
    }
    SUBCASE("ohne Slide Bit fuer Bit: Legato und gehaltene Note lesen den Verlust nicht")
    {
        for (const std::string name : {"classical_guitar", "oud"})
        {
            CAPTURE(name);
            kz::PluckPerformance a = spielMitTafel(name, inst);
            a.sympatheticResonance = kz::SympatheticResonance::None;
            kz::PluckPerformance b = a;
            b.slideLossDb = 7.0;
            const kz::PluckCore ka(a), kb(b);
            const int leer = a.stringSet.courses[1].openNote;
            CHECK(ketteAmSteg(ka, 1, leer, 2, 5, lumi::core_models::Slur::Legato, kWechsel, kFramesKette) ==
                  ketteAmSteg(kb, 1, leer, 2, 5, lumi::core_models::Slur::Legato, kWechsel, kFramesKette));
        }
    }
    SUBCASE("passiv: mit Koerper hin und zurueck ueber eine Oktave, die Note waechst nicht")
    {
        // ein Slide eine Oktave hinauf und wieder hinab (der Faktor hebt sich auf, zweimal der Verlust): der Pegel 1,0–1,2 s liegt
        // unter dem der gehaltenen Note
        for (const std::string name : {"classical_guitar", "oud"})
        {
            CAPTURE(name);
            const lumi::body::Body koerper = ladeKoerperDatei(name);
            const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
            kz::PluckPerformance s = spielMitTafel(name, inst);
            s.sympatheticResonance = kz::SympatheticResonance::None;
            const kz::PluckCore kern(s);
            const std::size_t c = 1;
            const int leer = s.stringSet.courses[c].openNote;
            lumi::core_models::ToneJob a;
            a.rate = kFs;
            a.frames = 72000;
            a.bridge = steg;
            lumi::core_models::ChainNote n1;
            n1.start = 0, n1.end = 12000, n1.note = leer + 1, n1.hz = 440.0 * std::exp2((n1.note - 69) / 12.0), n1.stringIndex = static_cast<int>(c), n1.fret = 1;
            lumi::core_models::ChainNote n2 = n1, n3 = n1;
            n2.start = 12000, n2.end = 36000, n2.note = leer + 13, n2.hz = 440.0 * std::exp2((n2.note - 69) / 12.0), n2.fret = 13;
            n2.slur = lumi::core_models::Slur::Slide;
            n3.start = 36000, n3.end = 72000, n3.slur = lumi::core_models::Slur::Slide;
            a.notes = {n1, n2, n3};
            std::vector<lumi::core_models::BridgeForce> k;
            kern.computeAtBridge(a, k);
            REQUIRE(!k.empty());
            const std::vector<double> x(k.front().force.begin(), k.front().force.end());
            lumi::core_models::ToneJob h = a;
            n1.end = 72000;
            h.notes = {n1};
            std::vector<lumi::core_models::BridgeForce> kh;
            kern.computeAtBridge(h, kh);
            REQUIRE(!kh.empty());
            const std::vector<double> y(kh.front().force.begin(), kh.front().force.end());
            const double d = bandDb(x, 1.0, 1.2) - bandDb(y, 1.0, 1.2);
            MESSAGE(name << ": hin und zurueck gegen gehalten " << d << " dB");
            for (double v : x) REQUIRE(std::isfinite(v));
            CHECK(d <= -2.0);
        }
    }
}

TEST_CASE("InstrumentModels 34k-8d-4 Nachfuehren: Bend hin und zurueck und Vibrato gegen die gehaltene Note (GW4 a, GW5 a)")
{
    // GW4 a (S237): eine Groesse mit bekanntem Wert am Kern. Ein Bend hinauf und wieder zurueck endet an derselben Lage wie die
    // gehaltene Note — gleiche Saite, gleiches Abklingen; langsam gegen den Umlauf bleibt je Teilton E / ω, hin und zurueck also
    // 0 dB je Teilton. Was der Kern dagegen zeigt, kommt aus dem Nachfuehren des Rings (Verzug, Glied, Kette, Verlust), nicht aus
    // der Saite. Ebenso ein Vibrato: im Mittel dieselbe Lage. Starrer Steg, G der Gitarre am 2. Bund
    // Bis S236 (Zustand der transponierten Direktform II bleibt beim Umstimmen): Bend 100 / 200 / 400 Cent im Band +0,35 / +1,40 /
    // +2,18 dB, Teiltoene bis 13 dB, Vibrato +6,10 dB. Seit GW5 a: Band −0,00 / −0,02 / −0,06 dB, Grundton <= 0,03 dB, Teiltoene
    // 2–6 <= 0,73 dB, Vibrato −0,08 dB. Schwellen GW7 a
    const QJsonObject inst = umlaufInstrumente();
    kz::PluckPerformance s = spielMitTafel("classical_guitar", inst);
    s.sympatheticResonance = kz::SympatheticResonance::None;
    const kz::PluckCore kern(s);
    const std::size_t c = 3;
    const int leer = s.stringSet.courses[c].openNote;
    constexpr lumi::core_models::Frames kAlle = 57600;  // 1,2 s
    const auto rechne = [&](std::vector<lumi::core_models::Lane> spuren) {
        lumi::core_models::ToneJob a;
        a.rate = kFs;
        a.frames = kAlle;
        lumi::core_models::ChainNote n;
        n.start = 0, n.end = kAlle, n.note = leer + 2, n.hz = 440.0 * std::exp2((n.note - 69) / 12.0), n.stringIndex = static_cast<int>(c), n.fret = 2;
        a.notes = {n};
        a.lanes = std::move(spuren);
        std::vector<lumi::core_models::BridgeForce> k;
        kern.computeAtBridge(a, k);
        REQUIRE(!k.empty());
        return std::vector<double>(k.front().force.begin(), k.front().force.end());
    };
    const std::vector<double> gehalten = rechne({});
    const double f0 = 440.0 * std::exp2((leer + 2 - 69) / 12.0);
    const double v = kz::kPreRoll;
    const auto melde = [&](const std::string& name, const std::vector<double>& x, double bandGrenze, bool teiltoene) {
        CAPTURE(name);
        std::ostringstream zeile;
        for (int n = 1; n <= 6; ++n)
        {
            CAPTURE(n);
            const double d = teiltonAuf(x, f0, n, v + 0.70, v + 0.94, v + 0.82) - teiltonAuf(gehalten, f0, n, v + 0.70, v + 0.94, v + 0.82);
            zeile << " " << n << ": " << d;
            if (teiltoene) CHECK(std::abs(d) <= (n == 1 ? 0.1 : 1.0));
        }
        const double band = bandDb(x, v + 0.70, v + 0.94) - bandDb(gehalten, v + 0.70, v + 0.94);
        MESSAGE(name << ": Band 0,7–0,94 s " << band << " dB, je Teilton:" << zeile.str());
        CHECK(std::abs(band) <= bandGrenze);
    };
    for (const double cent : {100.0, 200.0, 400.0})
    {
        // 40 ms je Halbton hinauf ab 0,3 s, gleich wieder zurueck
        const auto weg = static_cast<lumi::core_models::Frames>(cent / 100.0 * 0.040 * kFs);
        const lumi::core_models::Frames ab = 14400;
        melde("Bend " + std::to_string(static_cast<int>(cent)) + " Cent hin und zurueck",
              rechne({lumi::core_models::Lane{std::string(lumi::core_models::lane::kBend), {{ab, 0.0}, {ab + weg, cent}, {ab + 2 * weg, 0.0}}}}), 0.1, true);
    }
    // Vibrato bis 0,6 s, dann keines: das Band, die Teiltoene nur gemeldet (das Vibrato endet an beliebiger Stelle seiner Schwingung)
    melde("Vibrato 30 Cent bis 0,6 s", rechne({lumi::core_models::Lane{std::string(lumi::core_models::lane::kVibrato), {{0, 30.0}, {28799, 30.0}, {28800, 0.0}}}}),
          0.15, false);
}

TEST_CASE("InstrumentModels 34k-8d-5 Up gegen den Bezug (ZG6 a, UD1 a)")
{
    // Gitarre, Laute, Oud mit Koerper ohne mitschwingende Saiten, gegen `werte/zupf_artikulationen.txt`: Up spiegelt den Winkel des
    // Zupfs, *Up level* versetzt die Stufe. Dazu je Fall der Teilton mit dem groessten Unterschied Up gegen Down (Stufe 0) im Bezug —
    // der Kern muss ihn ebenso zeigen, sonst bestuende der Vergleich auch ohne Spiegeln
    const std::vector<ArtikulationsFall> faelle = liesArtikulationen("up_");
    REQUIRE(faelle.size() == 8u);
    const QJsonObject inst = umlaufInstrumente();
    struct Teile
    {
        lumi::body::Body koerper;
        std::shared_ptr<const lumi::core_models::Bridge> steg;
        std::vector<lumi::body::ModeInBody> moden;
        kz::PluckPerformance spiel;
    };
    std::map<std::string, Teile> teile;
    const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
    double groessterUnterschied = 0.0;
    for (const ArtikulationsFall& f : faelle)
    {
        CAPTURE(f.name);
        const std::string instrument = f.name.substr(3, f.name.find('_', 3) - 3);
        const std::string name = koerperName(instrument);
        if (!teile.count(name))
        {
            Teile t;
            t.koerper = ladeKoerperDatei(name);
            t.steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(t.koerper));
            t.moden = lumi::loop::allModes(t.koerper);
            t.spiel = spielMitTafel(name, inst);
            t.spiel.sympatheticResonance = kz::SympatheticResonance::None;
            teile.emplace(name, std::move(t));
        }
        const Teile& t = teile.at(name);
        gleich(t.spiel.angleDegrees, f.angaben.at("winkel"), "winkel");
        kz::PluckPerformance spiel = t.spiel;
        spiel.toLevelDb = f.angaben.at("uplevel");
        const double bezug = spiel.outputReference > 0.0 ? spiel.outputReference : 1.0;
        const double f0 = 440.0 * std::exp2((f.taste - 69) / 12.0);
        const auto rechne = [&](lumi::core_models::StrokeDirection r) {
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(f.taste, f0, 0, static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
            a.notes.front().start = versatz;
            a.notes.front().end = versatz + static_cast<lumi::core_models::Frames>(kFrames);
            a.notes.front().direction = r;
            a.bridge = t.steg;
            REQUIRE(lumi::core_models::checkJob(a).empty());
            std::vector<lumi::core_models::BridgeForce> k;
            kz::PluckCore(spiel).computeAtBridge(a, k);
            REQUIRE(k.size() == 1u);
            return k;
        };
        const std::vector<lumi::core_models::BridgeForce> auf = rechne(lumi::core_models::StrokeDirection::Up);
        pruefeGegenBezug(f, auf, bezug, t.koerper, t.moden, f0);
        // der Unterschied zu Down am Teilton des Bezugs
        const auto alsKraft = [&](const std::vector<lumi::core_models::BridgeForce>& k) {
            std::vector<double> x(kFrames);
            for (std::size_t i = 0; i < kFrames; ++i) x[i] = static_cast<double>(k.front().force[i]) * bezug;
            return x;
        };
        spiel.toLevelDb = 0.0;  // Down ohne Versatz (der Wert gilt nur fuer Up)
        const std::vector<std::array<double, 3>> tu = teiltoene(alsKraft(auf), f0), td = teiltoene(alsKraft(rechne(lumi::core_models::StrokeDirection::Ab)), f0);
        const auto n = static_cast<std::size_t>(f.gegen[1]) - 1;
        REQUIRE(n < tu.size());
        const double kern = tu[n][1] - td[n][1];
        MESSAGE(f.name << ": Teilton " << n + 1 << " Up gegen Down Kern " << kern << " dB, Bezug " << f.gegen[2] << " dB; Hoerort (Bezug) "
                       << f.gegen[0] << " LU");
        CHECK(std::abs(kern - f.gegen[2]) <= 0.5);
        if (f.angaben.at("uplevel") == 0.0) groessterUnterschied = std::max(groessterUnterschied, std::abs(f.gegen[2]));
    }
    CHECK(groessterUnterschied >= 2.0);  // S234: Gitarre 57 Grundton −4,7 dB — Up klingt an einzelnen Teiltoenen anders als Down
}

TEST_CASE("InstrumentModels 34k-8d-5 Up am starren Steg, Harfe und Cembalo ohne, ohne Angabe wie bisher (ZG6 a)")
{
    // Am starren Steg sieht die senkrechte Kraft nur cos(±a): Up und Down Bit fuer Bit gleich (ohne *Up level*). Harfe und Cembalo
    // lesen keine Richtung, auch mit *Up level*. Up mit *Up level* −6 dB am starren Steg: der fruehe Pegel −6 dB plus die Neigung
    const QJsonObject inst = umlaufInstrumente();
    const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
    const auto rechne = [&](const kz::PluckPerformance& spiel, int taste, lumi::core_models::StrokeDirection r, std::shared_ptr<const lumi::core_models::Bridge> steg) {
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(taste, 440.0 * std::exp2((taste - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                          static_cast<lumi::core_models::Frames>(kFrames), kFs);
        a.notes.front().start = versatz;
        a.notes.front().end = versatz + static_cast<lumi::core_models::Frames>(kFrames);
        a.notes.front().direction = r;
        a.bridge = std::move(steg);
        std::vector<lumi::core_models::BridgeForce> k;
        kz::PluckCore(spiel).computeAtBridge(a, k);
        REQUIRE(k.size() == 1u);
        return k.front().force;
    };
    SUBCASE("Gitarre am starren Steg")
    {
        kz::PluckPerformance spiel = spielMitTafel("classical_guitar", inst);
        spiel.sympatheticResonance = kz::SympatheticResonance::None;
        const auto ab = rechne(spiel, 57, lumi::core_models::StrokeDirection::Ab, nullptr);
        CHECK(rechne(spiel, 57, lumi::core_models::StrokeDirection::Up, nullptr) == ab);
        spiel.toLevelDb = -6.0;
        CHECK(rechne(spiel, 57, lumi::core_models::StrokeDirection::Ab, nullptr) == ab);  // *Up level* gilt nur fuer Up
        const auto leiser = rechne(spiel, 57, lumi::core_models::StrokeDirection::Up, nullptr);
        std::vector<double> x(kFrames), y(kFrames);
        for (std::size_t i = 0; i < kFrames; ++i)
        {
            x[i] = static_cast<double>(ab[i]);
            y[i] = static_cast<double>(leiser[i]);
        }
        const double v = kVorlauf;
        // um 1 kHz wirkt die Neigung nicht: dort −6 dB; daruber kommt sie dazu (−0,96 dB je Oktave)
        const double mitte = bandDb(y, v, v + 0.4, 800.0, 1250.0) - bandDb(x, v, v + 0.4, 800.0, 1250.0);
        const double oben = bandDb(y, v, v + 0.4, 4000.0, 8000.0) - bandDb(x, v, v + 0.4, 4000.0, 8000.0);
        MESSAGE("Up level −6 dB am starren Steg: 0,8–1,25 kHz " << mitte << " dB, 4–8 kHz " << oben << " dB");
        CHECK(std::abs(mitte + 6.0) <= 0.5);
        CHECK(oben < mitte - 1.0);  // GZ6 a: leiser wird dunkler (0,16 dB je Oktave um 1 kHz je dB)
    }
    SUBCASE("Harfe und Cembalo lesen keine Richtung")
    {
        for (const std::string name : {"concert_harp", "harpsichord"})
        {
            CAPTURE(name);
            const lumi::body::Body koerper = ladeKoerperDatei(name);
            const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
            kz::PluckPerformance spiel = spielMitTafel(name, inst);
            spiel.toLevelDb = -6.0;
            // mit den mitschwingenden Saiten: je Stegpunkt eine Kraft
            const auto alle = [&](lumi::core_models::StrokeDirection r) {
                lumi::core_models::ToneJob a = lumi::core_models::singleNote(60, 440.0 * std::exp2((60 - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                                  static_cast<lumi::core_models::Frames>(kFrames), kFs);
                a.notes.front().start = versatz;
                a.notes.front().end = versatz + static_cast<lumi::core_models::Frames>(kFrames);
                a.notes.front().direction = r;
                a.bridge = steg;
                std::vector<lumi::core_models::BridgeForce> k;
                kz::PluckCore(spiel).computeAtBridge(a, k);
                REQUIRE_FALSE(k.empty());
                return k;
            };
            const std::vector<lumi::core_models::BridgeForce> auf = alle(lumi::core_models::StrokeDirection::Up), ab = alle(lumi::core_models::StrokeDirection::Ab);
            REQUIRE(auf.size() == ab.size());
            for (std::size_t i = 0; i < auf.size(); ++i)
            {
                CHECK(auf[i].key == ab[i].key);
                CHECK(auf[i].force == ab[i].force);
            }
        }
    }
}

TEST_CASE("InstrumentModels 34k-8d-6 Messfall: Artikulationen mit Koerper, Lautheit und Rechenzeit (LUMIVIZ_8D6_MESSUNG)")
{
    // 8d-6 (M8d6 a, S238): alle Artikulationen im Weg des Programms — Gitarre, Laute, Oud mit Koerper, mitschwingenden Saiten und
    // Tafel, Stufe 0, 3,75 s. Je Instrument drei Saiten (die tiefste, eine mittlere, die hoechste), die Note am 2. Bund (Ketten
    // 2 → 4 bzw. 4 → 2, der Wechsel nach 250 ms). Je Artikulation:
    // - Lautheit: Momentary-Maximum wie der Bezug, Leistungsmittel ueber die Hoerorte (ab dem zweiten, wenn es mehr als zwei sind;
    //   wie der Messfall 34k-7f), und gegen Down an derselben Note (das Flageolett gegen die leere Saite);
    // - Energie 0–0,5 s gegen dieselbe Vergleichsnote (die Groesse des Pruefstands S234 fuer Flageolett und Palm mute);
    // - Abklingen: Pegel 1–2 s gegen 0–0,4 s; bei Ketten der Sprung 0–40 ms nach dem Wechsel gegen 10 ms davor (wie S136);
    // - Rechenzeit: `beginneAmSteg` (Aufbau) und `weiter` (Schleife), das Kleinste aus `LUMIVIZ_8D6_MAL` Laeufen (Vorgabe 3).
    // Ergebnis als Tabelle nach `<datei.md>`; `LUMIVIZ_34K_NUR` waehlt Instrumente. Ohne Variable nur diese Meldung.
    const char* ziel = std::getenv("LUMIVIZ_8D6_MESSUNG");
    if (ziel == nullptr || *ziel == '\0')
    {
        MESSAGE("LUMIVIZ_8D6_MESSUNG=<datei.md> misst alle Artikulationen an Gitarre, Laute, Oud mit Koerper (Lautheit, Abklingen, Rechenzeit)");
        return;
    }
    const int mal = std::getenv("LUMIVIZ_8D6_MAL") != nullptr ? std::max(1, std::atoi(std::getenv("LUMIVIZ_8D6_MAL"))) : 3;
    const std::string nur = std::getenv("LUMIVIZ_34K_NUR") != nullptr ? std::getenv("LUMIVIZ_34K_NUR") : "";
    const QJsonObject inst = umlaufInstrumente();
    std::ofstream md(ziel, std::ios::binary);
    REQUIRE(md.good());
    md << "# Gezupfte Saite — Artikulationen am Kern mit Körper (34k-8d-6)\n\n"
          "> Geschrieben vom Testfall `InstrumentModels 34k-8d-6 Messfall` (`LUMIVIZ_8D6_MESSUNG`), nicht von Hand. Gitarre, Laute, Oud "
          "wie im Programm (Körper, mitschwingende Saiten, Tafel), Stufe 0, 3,75 s; die Note am 2. Bund, Ketten 2 → 4 bzw. 4 → 2 mit dem "
          "Wechsel nach 250 ms. Lautheit als Leistungsmittel über die Hörorte; *gegen* = gegen Down an derselben Note (Flageolett: gegen "
          "die leere Saite); *E 0,5 s* = Energie am Hörort 0–0,5 s gegen dieselbe; *Abfall* = Pegel 1–2 s gegen 0–0,4 s; *Sprung* = "
          "0–40 ms nach dem Wechsel gegen 10 ms davor an der Stegkraft der Note (LI2 a). Rechenzeit auf einem Thread, das Kleinste aus "
       << mal << " Läufen.\n\n";
    md << "| Instrument | Saite (leer) | Artikulation | Lautheit LUFS | gegen LU | E 0,5 s dB | Abfall dB | Sprung dB | Aufbau s | Schleife s (% Echtzeit) |\n"
          "|---|---|---|---|---|---|---|---|---|---|\n";
    const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
    constexpr lumi::core_models::Frames kWechsel = 12000;  // 250 ms
    const auto ende = versatz + static_cast<lumi::core_models::Frames>(kFrames);
    const auto sekunden = [](auto&& f) {
        const auto s = std::chrono::steady_clock::now();
        f();
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count();
    };
    const auto zahl = [](double x, int stellen) {
        std::ostringstream o;
        if (!std::isfinite(x)) return std::string("—");
        o << std::fixed << std::setprecision(stellen) << x;
        return o.str();
    };
    for (const std::string name : {"classical_guitar", "lute", "oud"})
    {
        if (!nur.empty() && ("," + nur + ",").find("," + name + ",") == std::string::npos) continue;
        CAPTURE(name);
        const lumi::body::Body koerper = ladeKoerperDatei(name);
        const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
        const std::vector<lumi::body::ModeInBody> moden = lumi::loop::allModes(koerper);
        const double laengeS = lumi::body::responseLengthS(moden);
        const kz::PluckPerformance spiel = spielMitTafel(name, inst);
        kz::PluckPerformance leiser = spiel;
        leiser.toLevelDb = -6.0;
        const kz::PluckCore kern(spiel), kernLeiser(leiser);
        const std::size_t orte = koerper.listeningPoints.size(), ab = orte > 2 ? 1 : 0;
        std::map<std::pair<int, std::size_t>, std::vector<double>> antworten;  // (Stegpunkt, Ort) → Antwort des Bodens
        const auto druckVon = [&](const std::vector<lumi::core_models::BridgeForce>& kraefte) {
            std::vector<std::vector<double>> druck(orte, std::vector<double>(kFrames, 0.0));
            for (const lumi::core_models::BridgeForce& k : kraefte)
            {
                const int punkt = lumi::loop::bridgePointOf(koerper, k.key);
                REQUIRE(punkt >= 0);
                std::vector<double> kraft(k.force.begin(), k.force.end());
                for (double& w : kraft) w *= spiel.outputReference;
                for (std::size_t h = 0; h < orte; ++h)
                {
                    auto& a = antworten[{punkt, h}];
                    if (a.empty()) a = lumi::loop::soundboardResponse(moden, static_cast<std::size_t>(punkt), h, static_cast<int>(kFs), laengeS);
                    const std::vector<double> p = lumi::core_models::convolve(lumi::core_models::fft(), kraft, a);
                    const std::size_t vor = lumi::loop::soundboardPreRoll(static_cast<int>(kFs));
                    for (std::size_t j = 0; j < kFrames && vor + j < p.size(); ++j) druck[h][j] += p[vor + j];
                }
            }
            return std::vector<std::vector<double>>(druck.begin() + static_cast<std::ptrdiff_t>(ab), druck.end());
        };
        struct Ergebnis
        {
            double laut = std::nan(""), energie = std::nan(""), abfall = std::nan(""), sprung = std::nan(""), aufbau = 0.0, schleife = 0.0;
        };
        const auto miss = [&](const kz::PluckCore& k, const lumi::core_models::ToneJob& a, bool kette) {
            Ergebnis e;
            std::vector<lumi::core_models::BridgeForce> kraefte;
            e.aufbau = e.schleife = 1e9;
            for (int m = 0; m < mal; ++m)
            {
                std::unique_ptr<lumi::core_models::BridgeCalculation> r;
                e.aufbau = std::min(e.aufbau, sekunden([&] { r = k.beginAtBridge(a); }));
                kraefte.clear();
                e.schleife = std::min(e.schleife, sekunden([&] { r->advance(a.frames, kraefte); }));
            }
            if (kraefte.empty()) return e;
            const std::vector<std::vector<double>> p = druckVon(kraefte);
            e.laut = momentaryMaxWieBezug(p) - (ab > 0 ? 10.0 * std::log10(static_cast<double>(p.size())) : 0.0);
            e.energie = rmsDbKanaele(p, kVorlauf, kVorlauf + 0.5);
            e.abfall = rmsDbKanaele(p, kVorlauf + 1.0, kVorlauf + 2.0) - rmsDbKanaele(p, kVorlauf, kVorlauf + 0.4);
            if (kette)
            {
                // LI2 a (S239): an der Stegkraft der Note im Band ab 20 Hz, nicht am Hoerort
                const double t = kVorlauf + static_cast<double>(kWechsel) / kFs;
                const std::vector<double> kraft(kraefte.front().force.begin(), kraefte.front().force.end());
                e.sprung = bandDb(kraft, t, t + 0.04) - bandDb(kraft, t - 0.01, t);
            }
            return e;
        };
        const std::size_t C = spiel.stringSet.courses.size();
        for (const std::size_t c : {std::size_t{0}, C / 2, C - 1})
        {
            const int leer = spiel.stringSet.courses[c].openNote;
            CAPTURE(leer);
            const auto note = [&](int bund) {
                lumi::core_models::ChainNote n;
                n.start = versatz, n.end = ende, n.note = leer + bund, n.hz = 440.0 * std::exp2((n.note - 69) / 12.0);
                n.stringIndex = static_cast<int>(c), n.fret = bund;
                return n;
            };
            const auto auftrag = [&](std::vector<lumi::core_models::ChainNote> noten, std::vector<lumi::core_models::Lane> spuren = {}) {
                lumi::core_models::ToneJob a;
                a.rate = kFs;
                a.frames = static_cast<lumi::core_models::Frames>(kFrames);
                a.notes = std::move(noten);
                a.lanes = std::move(spuren);
                a.bridge = steg;
                REQUIRE(lumi::core_models::checkJob(a).empty());
                return a;
            };
            const auto kette = [&](int von, int nach, lumi::core_models::Slur b) {
                lumi::core_models::ChainNote n1 = note(von), n2 = note(nach);
                n1.end = versatz + kWechsel;
                n2.start = versatz + kWechsel;
                n2.slur = b;
                return auftrag({n1, n2});
            };
            const Ergebnis down = miss(kern, auftrag({note(2)}), false);
            const Ergebnis offen = miss(kern, auftrag({note(0)}), false);
            struct Fall
            {
                std::string was;
                Ergebnis e;
                const Ergebnis* gegen;
            };
            std::vector<Fall> faelle;
            faelle.push_back({"Down", down, &down});
            {
                lumi::core_models::ChainNote n = note(2);
                n.direction = lumi::core_models::StrokeDirection::Up;
                faelle.push_back({"Up", miss(kern, auftrag({n}), false), &down});
                faelle.push_back({"Up, Up level −6 dB", miss(kernLeiser, auftrag({n}), false), &down});
            }
            {
                lumi::core_models::ChainNote n = note(2);
                n.damped = true;
                faelle.push_back({"Palm mute", miss(kern, auftrag({n}), false), &down});
            }
            {
                lumi::core_models::ChainNote n = note(0);
                n.partial = 2;
                n.note = leer + 12;
                n.hz = 440.0 * std::exp2((n.note - 69) / 12.0);
                faelle.push_back({"Flageolett 2 (leere Saite)", miss(kern, auftrag({n}), false), &offen});
            }
            {
                lumi::core_models::ChainNote n = note(2);
                n.tapped = true;
                faelle.push_back({"Tapping", miss(kern, auftrag({n}), false), &down});
            }
            faelle.push_back({"Hammer-on 2 → 4", miss(kern, kette(2, 4, lumi::core_models::Slur::Legato), true), &down});
            faelle.push_back({"Pull-off 4 → 2", miss(kern, kette(4, 2, lumi::core_models::Slur::Legato), true), &down});
            faelle.push_back({spiel.stringSet.fretless ? "Slide 2 → 4 (glatt)" : "Slide 2 → 4", miss(kern, kette(2, 4, lumi::core_models::Slur::Slide), true), &down});
            faelle.push_back({"Bend 200 Cent ab 250 ms", miss(kern, auftrag({note(2)}, {lumi::core_models::Lane{std::string(lumi::core_models::lane::kBend), {{versatz + kWechsel, 0.0}, {versatz + kWechsel + 4800, 200.0}}}}), false), &down});
            faelle.push_back({"Vibrato 30 Cent", miss(kern, auftrag({note(2)}, {lumi::core_models::Lane{std::string(lumi::core_models::lane::kVibrato), {{0, 30.0}}}}), false), &down});
            for (const Fall& f : faelle)
            {
                CHECK(std::isfinite(f.e.laut));
                md << "| " << name << " | " << c + 1 << " (" << leer << ") | " << f.was << " | " << zahl(f.e.laut, 2) << " | " << zahl(f.e.laut - f.gegen->laut, 2) << " | "
                   << zahl(f.e.energie - f.gegen->energie, 2) << " | " << zahl(f.e.abfall, 1) << " | " << zahl(f.e.sprung, 2) << " | " << zahl(f.e.aufbau, 4) << " | "
                   << zahl(f.e.schleife, 3) << " (" << zahl(100.0 * f.e.schleife / 3.75, 1) << ") |\n"
                   << std::flush;
                MESSAGE(name << " " << leer << " " << f.was << ": " << f.e.laut - f.gegen->laut << " LU gegen, Aufbau " << f.e.aufbau << " s, Schleife " << f.e.schleife << " s");
            }
            md << "| " << name << " | " << c + 1 << " (" << leer << ") | leere Saite (Bezug des Flageoletts) | " << zahl(offen.laut, 2) << " | | | " << zahl(offen.abfall, 1)
               << " | | " << zahl(offen.aufbau, 4) << " | " << zahl(offen.schleife, 3) << " (" << zahl(100.0 * offen.schleife / 3.75, 1) << ") |\n";
        }
    }
}

TEST_CASE("InstrumentModels 34k-8d-6 linke Hand je Instrument gegen S136 (LUMIVIZ_8D6_HAND, nur Zahlen)")
{
    // S238: im Messfall 8d-6 lag die linke Hand an Laute und Oud weit ueber S136. Wie der Fall 8d-3 (Sprung 0–40 ms nach dem
    // Wechsel gegen 10 ms davor am geglaetteten Hoerort, mit Koerper, ohne Mitschwingen, Stufe 0 und −9, Wechsel nach 250 ms),
    // je Instrument an drei Saiten: Hammer-on 5 → 7, 0 → 2, 7 → 9; Pull-off 7 → 5, 2 → 0; dazu Tapping am 5. Bund gegen den Zupf
    // derselben Note (Lautheit am geglaetteten Hoerort, LU). Verstellt: das Tempo des Fingers (Hammer-on, Tapping) und die
    // Auslenkung des Zupfs (an Laute und Oud uebertragen, 2 mm). S136 (E-Gitarren, Untergrenze): Hammer-on Median +3,3 dB
    // (P10 +0,6, P90 +7,2), Pull-off +2,7 dB (+0,9 … +6,9)
    if (std::getenv("LUMIVIZ_8D6_HAND") == nullptr)
    {
        MESSAGE("LUMIVIZ_8D6_HAND=1 misst die linke Hand je Instrument gegen S136");
        return;
    }
    const QJsonObject inst = umlaufInstrumente();
    const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
    constexpr lumi::core_models::Frames kWechsel = 12000;
    const auto median = [](std::vector<double> v) {
        std::sort(v.begin(), v.end());
        return v.size() % 2 ? v[v.size() / 2] : 0.5 * (v[v.size() / 2 - 1] + v[v.size() / 2]);
    };
    for (const std::string name : {"classical_guitar", "lute", "oud"})
    {
        const lumi::body::Body koerper = ladeKoerperDatei(name);
        const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
        const std::vector<lumi::body::ModeInBody> moden = lumi::loop::allModes(koerper);
        kz::PluckPerformance basis = spielMitTafel(name, inst);
        basis.sympatheticResonance = kz::SympatheticResonance::None;
        const std::size_t C = basis.stringSet.courses.size();
        const std::vector<std::size_t> choere = {0, C / 2, C - 1};
        const auto druck = [&](const kz::PluckCore& kern, const lumi::core_models::ToneJob& a) {
            std::vector<lumi::core_models::BridgeForce> k;
            kern.computeAtBridge(a, k);
            REQUIRE_FALSE(k.empty());
            std::vector<double> kraft(k.front().force.begin(), k.front().force.end());
            return glatterHoerort(kraft, moden, lumi::loop::bridgePointOf(koerper, k.front().key), koerper.listeningPoints.size());
        };
        const auto auftrag = [&](std::size_t c, std::vector<std::pair<int, lumi::core_models::Slur>> buende, int stufe, bool getippt) {
            lumi::core_models::ToneJob a;
            a.rate = kFs;
            a.frames = static_cast<lumi::core_models::Frames>(kFrames);
            a.velocityLevel = stufe;
            a.bridge = steg;
            const int leer = basis.stringSet.courses[c].openNote;
            for (std::size_t j = 0; j < buende.size(); ++j)
            {
                lumi::core_models::ChainNote n;
                n.start = versatz + static_cast<lumi::core_models::Frames>(j) * kWechsel;
                n.end = j + 1 < buende.size() ? n.start + kWechsel : versatz + static_cast<lumi::core_models::Frames>(kFrames);
                n.note = leer + buende[j].first, n.hz = 440.0 * std::exp2((n.note - 69) / 12.0), n.stringIndex = static_cast<int>(c), n.fret = buende[j].first;
                n.slur = buende[j].second;
                n.tapped = getippt && j == 0;
                a.notes.push_back(n);
            }
            return a;
        };
        const auto miss = [&](const kz::PluckPerformance& s) {
            const kz::PluckCore kern(s);
            std::vector<double> hammer, pull, tap;
            const double t = kVorlauf + static_cast<double>(kWechsel) / kFs;
            for (const std::size_t c : choere)
            {
                for (const auto& [von, nach] : {std::pair{5, 7}, std::pair{0, 2}, std::pair{7, 9}, std::pair{7, 5}, std::pair{2, 0}})
                    for (const int stufe : {0, -9})
                    {
                        // LI2 a (S239): der Sprung an der Stegkraft im Band ab 20 Hz, nicht am geglaetteten Hoerort
                        std::vector<lumi::core_models::BridgeForce> k;
                        kern.computeAtBridge(auftrag(c, {{von, lumi::core_models::Slur::New}, {nach, lumi::core_models::Slur::Legato}}, stufe, false), k);
                        REQUIRE_FALSE(k.empty());
                        const std::vector<double> kraft(k.front().force.begin(), k.front().force.end());
                        (nach > von ? hammer : pull).push_back(bandDb(kraft, t, t + 0.04) - bandDb(kraft, t - 0.01, t));
                    }
                tap.push_back(momentaryMaxWieBezug(druck(kern, auftrag(c, {{5, lumi::core_models::Slur::New}}, 0, true))) -
                              momentaryMaxWieBezug(druck(kern, auftrag(c, {{5, lumi::core_models::Slur::New}}, 0, false))));
            }
            std::ostringstream o;
            o << "Hammer-on Median " << median(hammer) << " dB (" << *std::min_element(hammer.begin(), hammer.end()) << " … " << *std::max_element(hammer.begin(), hammer.end())
              << "), Pull-off " << median(pull) << " dB (" << *std::min_element(pull.begin(), pull.end()) << " … " << *std::max_element(pull.begin(), pull.end())
              << "), Tapping gegen Zupf " << median(tap) << " LU (" << *std::min_element(tap.begin(), tap.end()) << " … " << *std::max_element(tap.begin(), tap.end()) << ")";
            return o.str();
        };
        MESSAGE(name << " wie vorgegeben (Tempo " << basis.legatoTempo << " m/s, Zupf " << basis.displacement * 1000.0 << " mm): " << miss(basis));
        // S242 (LI3 neu, Bericht 40): `LUMIVIZ_8D6_HAND_MM=<mm,mm,…>` misst an Laute und Oud nur diese Auslenkungen,
        // `LUMIVIZ_8D6_HAND_KRAFT=<N>` dazu den Zupf mit gegebener Kraft je Saite (Pluck by force, d = F x (L − x) / (T L))
        const char* nurMm = std::getenv("LUMIVIZ_8D6_HAND_MM");
        const char* nurKraft = std::getenv("LUMIVIZ_8D6_HAND_KRAFT");
        if (nurMm != nullptr || nurKraft != nullptr)
        {
            if (name == "classical_guitar") continue;
            if (nurMm != nullptr)
            {
                std::istringstream liste(nurMm);
                for (std::string teil; std::getline(liste, teil, ',');)
                {
                    kz::PluckPerformance s = basis;
                    s.displacement = std::stod(teil) / 1000.0;
                    MESSAGE(name << " Zupf " << s.displacement * 1000.0 << " mm: " << miss(s));
                }
            }
            if (nurKraft != nullptr)
            {
                kz::PluckPerformance s = basis;
                const double F = std::stod(nurKraft);
                s.forceGiven = true;
                s.force = lumi::core_models::Curve{{{s.noteMin, F}, {s.noteMax, F}}, {}, lumi::core_models::EvidenceLevel::Open, "Messfall S242", {}};
                std::ostringstream d;
                for (const std::size_t c : choere)
                {
                    const int leer = s.stringSet.courses[c].openNote;
                    d << " Saite " << c + 1 << " (" << leer << ") " << kz::pluckNote(s, leer + 5, static_cast<int>(c), 0.0, 0, kFs).pluck.displacement * 1000.0 << " mm;";
                }
                MESSAGE(name << " Zupf mit " << F << " N (am 5. Bund:" << d.str() << "): " << miss(s));
            }
            continue;
        }
        for (const double v : {1.0, 2.0, 3.0})
        {
            kz::PluckPerformance s = basis;
            s.legatoTempo = s.tappingTempo = v;
            MESSAGE(name << " Tempo " << v << " m/s: " << miss(s));
        }
        if (name != "classical_guitar")
            for (const double mm : {3.0, 4.0})
            {
                kz::PluckPerformance s = basis;
                s.displacement = mm / 1000.0;
                MESSAGE(name << " Zupf " << mm << " mm: " << miss(s));
            }
    }
}

TEST_CASE("InstrumentModels 34k-8d-6 linke Hand zerlegt je Saite (LUMIVIZ_LI1_MESSUNG, nur Zahlen)")
{
    // S239 (LI1 a): der Sprung des Falls `LUMIVIZ_8D6_HAND` je Saite zerlegt, in eine Datei. Je Wechsel die Hoehe h der Stufe am
    // Saitenende (Hammer-on) bzw. die Tiefe des Pull-off gegen die Auslenkung d des Zupfs, das Abklingen vor dem Wechsel (10 ms
    // davor gegen die ersten 40 ms der Note), der Sprung gegen 10 ms und gegen 50 ms davor, der Pegel nach dem Wechsel gegen die
    // ersten 40 ms derselben Note frisch gezupft. Varianten: ohne Quelle (Saitenlage 0, Pull-off 0 — was das Mass allein
    // zeigt), an Laute und Oud der Zupf 4 mm, die Saitenlage mit der Hoehe am Steg der Gitarre, beides
    const char* ziel = std::getenv("LUMIVIZ_LI1_MESSUNG");
    if (ziel == nullptr)
    {
        MESSAGE("LUMIVIZ_LI1_MESSUNG=<datei.md> zerlegt die linke Hand je Saite");
        return;
    }
    std::ofstream md(ziel);
    REQUIRE(md.good());
    const QJsonObject inst = umlaufInstrumente();
    const auto versatz = static_cast<lumi::core_models::Frames>(std::llround((kVorlauf - kz::kPreRoll) * kFs));
    constexpr lumi::core_models::Frames kWechsel = 12000;
    const auto median = [](std::vector<double> v) {
        std::sort(v.begin(), v.end());
        return v.size() % 2 ? v[v.size() / 2] : 0.5 * (v[v.size() / 2 - 1] + v[v.size() / 2]);
    };
    const auto zahl = [](double x, int stellen) {
        std::ostringstream o;
        o << std::fixed << std::setprecision(stellen) << x;
        return o.str();
    };
    md << "# Linke Hand zerlegt (LI1 a)\n\n> Geschrieben vom Testfall `LUMIVIZ_LI1_MESSUNG`. Mit Koerper, ohne Mitschwingen, Wechsel nach 250 ms, am geglaetteten "
          "Hoerort. *h* = Stufe des Saitenendes (Hammer-on) bzw. Tiefe des Pull-off; *d* = Auslenkung des Zupfs bei Stufe 0; *Abkl.* = 10 ms vor dem Wechsel "
          "gegen die ersten 40 ms der Note; *10/50* = 10 ms gegen 50 ms vor dem Wechsel; *Sprung 10* / *Sprung 50* = 0-40 ms nach dem Wechsel gegen 10 / 50 ms "
          "davor; *gegen frisch* = 0-40 ms nach dem Wechsel gegen die ersten 40 ms derselben Note frisch gezupft.\n\n";
    for (const std::string name : {"classical_guitar", "lute", "oud"})
    {
        const lumi::body::Body koerper = ladeKoerperDatei(name);
        const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
        const std::vector<lumi::body::ModeInBody> moden = lumi::loop::allModes(koerper);
        kz::PluckPerformance basis = spielMitTafel(name, inst);
        basis.sympatheticResonance = kz::SympatheticResonance::None;
        const std::size_t C = basis.stringSet.courses.size();
        const std::vector<std::size_t> choere = {0, C / 2, C - 1};
        const auto druck = [&](const kz::PluckCore& kern, const lumi::core_models::ToneJob& a) {
            std::vector<lumi::core_models::BridgeForce> k;
            kern.computeAtBridge(a, k);
            REQUIRE_FALSE(k.empty());
            std::vector<double> kraft(k.front().force.begin(), k.front().force.end());
            return glatterHoerort(kraft, moden, lumi::loop::bridgePointOf(koerper, k.front().key), koerper.listeningPoints.size());
        };
        const auto auftrag = [&](std::size_t c, std::vector<std::pair<int, lumi::core_models::Slur>> buende, int stufe, bool getippt) {
            lumi::core_models::ToneJob a;
            a.rate = kFs;
            a.frames = static_cast<lumi::core_models::Frames>(kFrames);
            a.velocityLevel = stufe;
            a.bridge = steg;
            const int leer = basis.stringSet.courses[c].openNote;
            for (std::size_t j = 0; j < buende.size(); ++j)
            {
                lumi::core_models::ChainNote n;
                n.start = versatz + static_cast<lumi::core_models::Frames>(j) * kWechsel;
                n.end = j + 1 < buende.size() ? n.start + kWechsel : versatz + static_cast<lumi::core_models::Frames>(kFrames);
                n.note = leer + buende[j].first, n.hz = 440.0 * std::exp2((n.note - 69) / 12.0), n.stringIndex = static_cast<int>(c), n.fret = buende[j].first;
                n.slur = buende[j].second;
                n.tapped = getippt && j == 0;
                a.notes.push_back(n);
            }
            return a;
        };
        // die Saitenlage so, dass die Hoehe am Steg `bass` … `diskant` betraegt (die Gitarre: 6,99 … 5,39 mm)
        const auto mitSteg = [](kz::PluckPerformance s, double bass, double diskant) {
            const double xr = std::exp2(-s.stringActionAt / 12.0);
            const int a = s.stringAction.points.front().note, e = s.stringAction.points.back().note;
            for (lumi::core_models::NoteValue& p : s.stringAction.points)
            {
                const double hoehe = e > a ? bass + (diskant - bass) * (p.note - a) / static_cast<double>(e - a) : bass;
                p.value = s.stringActionNut + (hoehe - s.stringActionNut) * (1.0 - xr);
            }
            return s;
        };
        if (const char* teil = std::getenv("LUMIVIZ_LI1_TEIL"); teil != nullptr && (std::string(teil) == "2" || std::string(teil) == "3"))
        {
            // Teil 2: der Sprung ohne die Phase der geglaetteten Abstrahlung — an der Stegkraft (im Band ab 20 Hz; S136 mass an
            // E-Gitarren, also an der Saite) und am genauen Hoerort (kausal), je Tempo des Fingers; Tapping gegen den Zupf.
            // Teil 3: dasselbe an Laute und Oud mit dem Zupf 4 mm und der Hoehe am Steg der Gitarre
            const bool drei = std::string(teil) == "3";
            if (drei && name == "classical_guitar") continue;
            std::vector<std::pair<std::string, kz::PluckPerformance>> teile;
            if (drei)
            {
                kz::PluckPerformance s = basis;
                s.displacement = 0.004;
                teile.emplace_back("Zupf 4 mm", s);
                teile.emplace_back("Zupf 4 mm, Steg wie Gitarre", mitSteg(s, 0.00699, 0.00539));
                s.pullOffDepth = 0.0017 * 0.5;
                teile.emplace_back("Zupf 4 mm, Steg wie Gitarre, Pull-off 0,85 mm", mitSteg(s, 0.00699, 0.00539));
            }
            else
                teile.emplace_back("Vorgabe", basis);
            for (const double v : {2.0, 1.0})
            {
                if (drei) break;
                kz::PluckPerformance s = basis;
                s.legatoTempo = s.tappingTempo = v;
                teile.emplace_back("Tempo " + zahl(v, 0) + " m/s", s);
            }
            if (!drei)
            {
                kz::PluckPerformance s = basis;
                for (lumi::core_models::NoteValue& p : s.stringAction.points) p.value = 0.0;
                s.stringActionNut = 0.0;
                s.pullOffDepth = 0.0;
                teile.emplace_back("ohne Quelle", s);
            }
            md << "## " << name << " — Teil 2: Stegkraft und genauer Hoerort\n\n| Variante | Art | Stegkraft 10 | Stegkraft 50 | genau 10 | genau 50 | glatt 10 | glatt 50 |\n"
                  "|---|---|---|---|---|---|---|---|\n";
            const double t0 = kVorlauf, t = kVorlauf + static_cast<double>(kWechsel) / kFs;
            const auto spanne = [&](std::vector<double> v) {
                return zahl(median(v), 1) + " (" + zahl(*std::min_element(v.begin(), v.end()), 1) + " … " + zahl(*std::max_element(v.begin(), v.end()), 1) + ")";
            };
            std::ostringstream tappingAlle;
            for (const auto& [was, s] : teile)
            {
                const kz::PluckCore kern(s);
                std::array<std::array<std::vector<double>, 6>, 2> x;  // [auf / ab][Stegkraft 10, 50, genau 10, 50, glatt 10, 50]
                std::ostringstream tapping;
                const auto kraftVon = [&](const lumi::core_models::ToneJob& a, int& taste) {
                    std::vector<lumi::core_models::BridgeForce> k;
                    kern.computeAtBridge(a, k);
                    REQUIRE_FALSE(k.empty());
                    taste = k.front().key;
                    return std::vector<double>(k.front().force.begin(), k.front().force.end());
                };
                for (const std::size_t c : choere)
                {
                    for (const auto& [von, nach] : {std::pair{5, 7}, std::pair{0, 2}, std::pair{7, 9}, std::pair{7, 5}, std::pair{2, 0}})
                        for (const int stufe : {0, -9})
                        {
                            int taste = 0;
                            const std::vector<double> kraft = kraftVon(auftrag(c, {{von, lumi::core_models::Slur::New}, {nach, lumi::core_models::Slur::Legato}}, stufe, false), taste);
                            const int punkt = lumi::loop::bridgePointOf(koerper, taste);
                            const auto genau = glatterHoerort(kraft, moden, punkt, koerper.listeningPoints.size(), false);
                            const auto glatt = glatterHoerort(kraft, moden, punkt, koerper.listeningPoints.size());
                            auto& z = x[nach > von ? 0 : 1];
                            z[0].push_back(bandDb(kraft, t, t + 0.04) - bandDb(kraft, t - 0.01, t));
                            z[1].push_back(bandDb(kraft, t, t + 0.04) - bandDb(kraft, t - 0.05, t));
                            z[2].push_back(rmsDbKanaele(genau, t, t + 0.04) - rmsDbKanaele(genau, t - 0.01, t));
                            z[3].push_back(rmsDbKanaele(genau, t, t + 0.04) - rmsDbKanaele(genau, t - 0.05, t));
                            z[4].push_back(rmsDbKanaele(glatt, t, t + 0.04) - rmsDbKanaele(glatt, t - 0.01, t));
                            z[5].push_back(rmsDbKanaele(glatt, t, t + 0.04) - rmsDbKanaele(glatt, t - 0.05, t));
                        }
                    if (kz::heightAboveFret(s, s.stringSet.courses[c].openNote, 5, 0) > 0.0)
                    {
                        int taste = 0;
                        const std::vector<double> tap = kraftVon(auftrag(c, {{5, lumi::core_models::Slur::New}}, 0, true), taste);
                        const std::vector<double> zupf = kraftVon(auftrag(c, {{5, lumi::core_models::Slur::New}}, 0, false), taste);
                        const int punkt = lumi::loop::bridgePointOf(koerper, taste);
                        const std::size_t orte = koerper.listeningPoints.size();
                        tapping << "Tapping am 5. Bund, Saite " << c + 1 << " (" << s.stringSet.courses[c].openNote << "), " << was << ": Stegkraft 0-0,4 s "
                                << zahl(bandDb(tap, t0, t0 + 0.4) - bandDb(zupf, t0, t0 + 0.4), 1) << " dB, genau "
                                << zahl(momentaryMaxWieBezug(glatterHoerort(tap, moden, punkt, orte, false)) - momentaryMaxWieBezug(glatterHoerort(zupf, moden, punkt, orte, false)), 1)
                                << " LU, glatt "
                                << zahl(momentaryMaxWieBezug(glatterHoerort(tap, moden, punkt, orte)) - momentaryMaxWieBezug(glatterHoerort(zupf, moden, punkt, orte)), 1)
                                << " LU  \n";
                    }
                }
                for (int r = 0; r < 2; ++r)
                {
                    md << "| " << was << " | " << (r == 0 ? "Hammer-on" : "Pull-off");
                    for (const std::vector<double>& v : x[static_cast<std::size_t>(r)]) md << " | " << spanne(v);
                    md << " |\n";
                }
                md << std::flush;
                tappingAlle << tapping.str();
                MESSAGE(name << " " << was << ": Stegkraft 50 Hammer-on " << median(x[0][1]) << " dB, Pull-off " << median(x[1][1]) << " dB");
            }
            md << "\n" << tappingAlle.str() << "\n" << std::flush;
            continue;
        }
        std::vector<std::pair<std::string, kz::PluckPerformance>> varianten;
        varianten.emplace_back("Vorgabe", basis);
        {
            kz::PluckPerformance s = basis;
            for (lumi::core_models::NoteValue& p : s.stringAction.points) p.value = 0.0;
            s.stringActionNut = 0.0;
            s.pullOffDepth = 0.0;
            varianten.emplace_back("ohne Quelle", s);
        }
        if (name != "classical_guitar")
        {
            kz::PluckPerformance s = basis;
            s.displacement = 0.004;
            varianten.emplace_back("Zupf 4 mm", s);
            varianten.emplace_back("Saitenlage: Steg wie Gitarre", mitSteg(basis, 0.00699, 0.00539));
            varianten.emplace_back("Zupf 4 mm und Steg wie Gitarre", mitSteg(s, 0.00699, 0.00539));
        }
        for (const auto& [was, s] : varianten)
        {
            const kz::PluckCore kern(s);
            const double t0 = kVorlauf, t = kVorlauf + static_cast<double>(kWechsel) / kFs;
            md << "## " << name << " — " << was << " (Zupf " << zahl(s.displacement * 1000.0, 1) << " mm, Tempo " << zahl(s.legatoTempo, 1) << " m/s)\n\n"
               << "| Saite (leer) | Wechsel | Stufe | h mm | h / d | Abkl. dB | 10/50 dB | Sprung 10 dB | Sprung 50 dB | gegen frisch dB |\n|---|---|---|---|---|---|---|---|---|---|\n";
            std::vector<double> hammer, pull, hammer50, pull50, hammerFrisch, pullFrisch;
            std::ostringstream tapping;
            for (const std::size_t c : choere)
            {
                const int leer = s.stringSet.courses[c].openNote;
                std::map<std::pair<int, int>, double> frisch;
                for (const auto& [von, nach] : {std::pair{5, 7}, std::pair{0, 2}, std::pair{7, 9}, std::pair{7, 5}, std::pair{2, 0}})
                    for (const int stufe : {0, -9})
                    {
                        const auto p = druck(kern, auftrag(c, {{von, lumi::core_models::Slur::New}, {nach, lumi::core_models::Slur::Legato}}, stufe, false));
                        if (!frisch.contains({nach, stufe}))
                            frisch[{nach, stufe}] = rmsDbKanaele(druck(kern, auftrag(c, {{nach, lumi::core_models::Slur::New}}, stufe, false)), t0, t0 + 0.04);
                        const double anfang = rmsDbKanaele(p, t0, t0 + 0.04), vor10 = rmsDbKanaele(p, t - 0.01, t), vor50 = rmsDbKanaele(p, t - 0.05, t);
                        const double danach = rmsDbKanaele(p, t, t + 0.04);
                        const bool auf = nach > von;
                        const double h = auf ? kz::heightAboveFret(s, leer, nach, von) : s.pullOffDepth;
                        (auf ? hammer : pull).push_back(danach - vor10);
                        (auf ? hammer50 : pull50).push_back(danach - vor50);
                        (auf ? hammerFrisch : pullFrisch).push_back(danach - frisch[{nach, stufe}]);
                        md << "| " << c + 1 << " (" << leer << ") | " << von << " → " << nach << " | " << stufe << " | " << zahl(h * 1000.0, 2) << " | "
                           << zahl(h / s.displacement, 2) << " | " << zahl(vor10 - anfang, 1) << " | " << zahl(vor10 - vor50, 1) << " | " << zahl(danach - vor10, 1) << " | "
                           << zahl(danach - vor50, 1) << " | " << zahl(danach - frisch[{nach, stufe}], 1) << " |\n"
                           << std::flush;
                    }
                const double h5 = kz::heightAboveFret(s, leer, 5, 0);
                if (h5 > 0.0)
                    tapping << "Tapping am 5. Bund, Saite " << c + 1 << " (" << leer << "): h " << zahl(h5 * 1000.0, 2) << " mm, h / d " << zahl(h5 / s.displacement, 2)
                            << ", gegen den Zupf "
                            << zahl(momentaryMaxWieBezug(druck(kern, auftrag(c, {{5, lumi::core_models::Slur::New}}, 0, true))) -
                                        momentaryMaxWieBezug(druck(kern, auftrag(c, {{5, lumi::core_models::Slur::New}}, 0, false))),
                                    1)
                            << " LU  \n";
            }
            md << "\nHammer-on: Sprung 10 Median " << zahl(median(hammer), 1) << " dB, Sprung 50 " << zahl(median(hammer50), 1) << " dB, gegen frisch "
               << zahl(median(hammerFrisch), 1) << " dB  \nPull-off: Sprung 10 Median " << zahl(median(pull), 1) << " dB, Sprung 50 " << zahl(median(pull50), 1)
               << " dB, gegen frisch " << zahl(median(pullFrisch), 1) << " dB  \n"
               << tapping.str() << "\n"
               << std::flush;
            MESSAGE(name << " " << was << ": Hammer-on " << median(hammer) << " dB, Pull-off " << median(pull) << " dB");
        }
    }
}

TEST_CASE("InstrumentModels 34k-8d-6 Grundton der Saite halbiert gesucht wie der Reihe nach")
{
    // `grundtonDerSaite` sucht seit S238 die erste Stelle mit Verzug > 2π halbiert; der Reihe nach (wie bis S237) muss dieselbe
    // Zahl kommen, Bit fuer Bit — an jeder Saite der fuenf Instrumente (Taste bzw. leere Saite und zwoelf Lagen darueber)
    const auto reihe = [](const lumi::core_models::roundtrip::StringValues& s, double laenge) {
        using namespace lumi::core_models::roundtrip;
        const double x = 2.0 * std::numbers::pi;
        double vor = roundTripOfString(s, laenge, gridHz(0)).delay;
        if (x <= vor) return gridHz(0);
        for (std::size_t i = 1; i < kGrid; ++i)
        {
            const double v = roundTripOfString(s, laenge, gridHz(i)).delay;
            if (v > x)
            {
                const double d = v - vor;
                return d == 0.0 ? gridHz(i) : gridHz(i - 1) + (x - vor) * (gridHz(i) - gridHz(i - 1)) / d;
            }
            vor = v;
        }
        return vor >= x ? gridHz(kGrid - 1) : 0.0;
    };
    int geprueft = 0;
    const QJsonObject inst = umlaufInstrumente();
    for (const kz::Preset& v : kz::templates())
    {
        CAPTURE(v.name);
        const kz::PluckPerformance s = spielMitTafel(v.name, inst);
        for (int taste = s.noteMin; taste <= s.noteMax; taste += 3)
        {
            const kz::PluckNote n = kz::pluckNote(s, taste, -1, 0, 48000, kFs);
            if (!n.errorText.empty()) continue;
            for (const kz::LoopString& sa : n.strings)
            {
                CAPTURE(taste);
                CHECK(lumi::core_models::roundtrip::fundamentalOfString(sa.values, sa.length) == reihe(sa.values, sa.length));
                ++geprueft;
            }
        }
    }
    MESSAGE(geprueft << " Saiten geprueft");
    CHECK(geprueft > 50);
}

TEST_CASE("InstrumentModels 34k-8d-6 Rechenzeit des Slide je Teil (LUMIVIZ_8D6_ZEIT, nur Zahlen)")
{
    // S238: im Messfall 8d-6 brauchte der glatte Slide der Oud 2 → 4 bis 156 % der Echtzeit (Oud 60), der Aufbau eines Slide bis
    // 1,8 s. Hier je ein Teil abgeschaltet, starrer Steg, ohne Mitschwingen, das Kleinste aus drei Laeufen: Verlust je Slide
    // (`slideLoss` 0: kein Gleitfenster), Buende (glatt gegen stufig), Gleitdauer, Hoehe der Saite; Gitarre zum Vergleich bundlos
    if (std::getenv("LUMIVIZ_8D6_ZEIT") == nullptr)
    {
        MESSAGE("LUMIVIZ_8D6_ZEIT=1 misst die Rechenzeit des Slide je Teil");
        return;
    }
    const QJsonObject inst = umlaufInstrumente();
    constexpr lumi::core_models::Frames kWechsel = 12000;
    const auto frames = static_cast<lumi::core_models::Frames>(kFrames);
    const auto miss = [&](const kz::PluckPerformance& s, std::size_t chor, int von, int nach, lumi::core_models::Slur b) {
        const kz::PluckCore kern(s);
        const int leer = s.stringSet.courses[chor].openNote;
        lumi::core_models::ToneJob a;
        a.rate = kFs;
        a.frames = frames;
        lumi::core_models::ChainNote n1;
        n1.start = 0, n1.end = kWechsel, n1.note = leer + von, n1.hz = 440.0 * std::exp2((n1.note - 69) / 12.0), n1.stringIndex = static_cast<int>(chor), n1.fret = von;
        lumi::core_models::ChainNote n2 = n1;
        n2.start = kWechsel, n2.end = frames, n2.note = leer + nach, n2.hz = 440.0 * std::exp2((n2.note - 69) / 12.0), n2.fret = nach, n2.slur = b;
        a.notes = b == lumi::core_models::Slur::New ? std::vector<lumi::core_models::ChainNote>{n1} : std::vector<lumi::core_models::ChainNote>{n1, n2};
        if (b == lumi::core_models::Slur::New) a.notes.front().end = frames;
        double aufbau = 1e9, schleife = 1e9;
        for (int m = 0; m < 3; ++m)
        {
            auto t0 = std::chrono::steady_clock::now();
            const std::unique_ptr<lumi::core_models::BridgeCalculation> r = kern.beginAtBridge(a);
            auto t1 = std::chrono::steady_clock::now();
            std::vector<lumi::core_models::BridgeForce> k;
            r->advance(frames, k);
            auto t2 = std::chrono::steady_clock::now();
            aufbau = std::min(aufbau, std::chrono::duration<double>(t1 - t0).count());
            schleife = std::min(schleife, std::chrono::duration<double>(t2 - t1).count());
        }
        return std::pair{aufbau, schleife};
    };
    const auto zeile = [](const std::string& was, std::pair<double, double> z) {
        MESSAGE(was << ": Aufbau " << z.first << " s, Schleife " << z.second << " s (" << 100.0 * z.second / 3.75 << " % der Echtzeit)");
    };
    kz::PluckPerformance oud = spielMitTafel("oud", inst);
    oud.sympatheticResonance = kz::SympatheticResonance::None;
    const std::size_t c6 = 5, c4 = 3;
    zeile("Oud 60 gehalten", miss(oud, c6, 2, 2, lumi::core_models::Slur::New));
    zeile("Oud 60 Slide 2 → 4 glatt", miss(oud, c6, 2, 4, lumi::core_models::Slur::Slide));
    zeile("Oud 50 Slide 2 → 4 glatt", miss(oud, c4, 2, 4, lumi::core_models::Slur::Slide));
    zeile("Oud 60 Legato 2 → 4", miss(oud, c6, 2, 4, lumi::core_models::Slur::Legato));
    {
        kz::PluckPerformance s = oud;
        s.slideLossDb = 0.0;
        zeile("Oud 60 Slide glatt, slideLoss 0", miss(s, c6, 2, 4, lumi::core_models::Slur::Slide));
    }
    {
        kz::PluckPerformance s = oud;
        s.stringSet.fretless = false;
        zeile("Oud 60 Slide mit Buenden", miss(s, c6, 2, 4, lumi::core_models::Slur::Slide));
        s.slideLossDb = 0.0;
        zeile("Oud 60 Slide mit Buenden, slideLoss 0", miss(s, c6, 2, 4, lumi::core_models::Slur::Slide));
    }
    for (const double ms : {5.0, 80.0})
    {
        kz::PluckPerformance s = oud;
        s.glideMsPerSemitone = ms;
        zeile("Oud 60 Slide glatt, " + std::to_string(static_cast<int>(ms)) + " ms je Halbton", miss(s, c6, 2, 4, lumi::core_models::Slur::Slide));
    }
    zeile("Oud 60 Slide glatt 2 → 7", miss(oud, c6, 2, 7, lumi::core_models::Slur::Slide));
    kz::PluckPerformance gitarre = spielMitTafel("classical_guitar", inst);
    gitarre.sympatheticResonance = kz::SympatheticResonance::None;
    zeile("Gitarre 64 Slide 2 → 4", miss(gitarre, 5, 2, 4, lumi::core_models::Slur::Slide));
    gitarre.stringSet.fretless = true;
    zeile("Gitarre 64 Slide 2 → 4 bundlos", miss(gitarre, 5, 2, 4, lumi::core_models::Slur::Slide));
}

// ---------------------------------------------------------------- LS3 (S253): Wege zur Rechenzeit der Harfe

namespace
{
#if defined(__x86_64__) || defined(_M_X64)
#if defined(__clang__) || defined(__GNUC__)
#define LS3_AVX2 __attribute__((target("avx2,fma")))
#else
#define LS3_AVX2
#endif
/// Weg 4 als Probe: der Modenschritt in float mit FMA, acht Moden je Befehl (sonst wie `zupf/ModenSchritt.cpp`).
struct ModenFloat
{
    std::vector<float> zR, zI, ef, polR, polI, b0R, b0I, b1R, b1I, e;
    std::size_t N = 0, D = 0;
};
LS3_AVX2 void vorFloat(ModenFloat& f, float* uf)
{
    const std::size_t N8 = f.N & ~std::size_t{7};
    std::size_t n = 0;
    for (; n < N8; n += 8)
    {
        const __m256 r0 = _mm256_loadu_ps(&f.zR[n]), i0 = _mm256_loadu_ps(&f.zI[n]), e = _mm256_loadu_ps(&f.ef[n]);
        const __m256 pR = _mm256_loadu_ps(&f.polR[n]), pI = _mm256_loadu_ps(&f.polI[n]);
        const __m256 r = _mm256_fmadd_ps(_mm256_loadu_ps(&f.b1R[n]), e, _mm256_fmsub_ps(r0, pR, _mm256_mul_ps(i0, pI)));
        const __m256 i = _mm256_fmadd_ps(_mm256_loadu_ps(&f.b1I[n]), e, _mm256_fmadd_ps(r0, pI, _mm256_mul_ps(i0, pR)));
        _mm256_storeu_ps(&f.zI[n], i);
        _mm256_storeu_ps(&f.zR[n], r);
    }
    for (; n < f.N; ++n)
    {
        const float r = f.zR[n] * f.polR[n] - f.zI[n] * f.polI[n] + f.b1R[n] * f.ef[n];
        f.zI[n] = f.zR[n] * f.polI[n] + f.zI[n] * f.polR[n] + f.b1I[n] * f.ef[n];
        f.zR[n] = r;
    }
    for (std::size_t d = 0; d < f.D; ++d)
    {
        const float* ed = &f.e[d * f.N];
        __m256 s = _mm256_setzero_ps();
        for (std::size_t m = 0; m < N8; m += 8) s = _mm256_fmadd_ps(_mm256_loadu_ps(ed + m), _mm256_loadu_ps(&f.zR[m]), s);
        alignas(32) float b[8];
        _mm256_store_ps(b, s);
        float summe = ((b[0] + b[1]) + (b[2] + b[3])) + ((b[4] + b[5]) + (b[6] + b[7]));
        for (std::size_t m = N8; m < f.N; ++m) summe += ed[m] * f.zR[m];
        uf[d] = summe;
    }
}
LS3_AVX2 void zurueckFloat(ModenFloat& f, const float* kraft)
{
    const std::size_t N8 = f.N & ~std::size_t{7};
    std::size_t n = 0;
    for (; n < N8; n += 8)
    {
        __m256 e = _mm256_setzero_ps();
        for (std::size_t d = 0; d < f.D; ++d) e = _mm256_fmadd_ps(_mm256_loadu_ps(&f.e[d * f.N + n]), _mm256_set1_ps(kraft[d]), e);
        _mm256_storeu_ps(&f.ef[n], e);
        _mm256_storeu_ps(&f.zR[n], _mm256_fmadd_ps(_mm256_loadu_ps(&f.b0R[n]), e, _mm256_loadu_ps(&f.zR[n])));
        _mm256_storeu_ps(&f.zI[n], _mm256_fmadd_ps(_mm256_loadu_ps(&f.b0I[n]), e, _mm256_loadu_ps(&f.zI[n])));
    }
    for (; n < f.N; ++n)
    {
        float e = 0.0f;
        for (std::size_t d = 0; d < f.D; ++d) e += f.e[d * f.N + n] * kraft[d];
        f.ef[n] = e;
        f.zR[n] += f.b0R[n] * e;
        f.zI[n] += f.b0I[n] * e;
    }
}
#endif
}  // namespace

TEST_CASE("InstrumentModels LS3 Messfall: Wege zur Rechenzeit der Harfe (LUMIVIZ_LS3_MESSUNG)")
{
    // LS3 a (S253, Spielweisen_Konzept.md §4.2): die Harfe rechnet an Tasten mit mitschwingenden Saiten rund 44 % der Echtzeit, fast
    // alles in der Kopplung der Stegpunkte an die Moden. Je Weg der Ton gegen heute:
    // - Ton: die Stegkraefte des Kerns ueber die genaue Uebertragung der Moden (kausal) an den ersten zwei Hoerorten summiert
    //   (der Koerper fuer den Klang immer ganz; der Weg aendert nur die Kopplung im Kern); 3,75 s, Taste gezupft bei Stufe 0;
    // - Abstand: Energie des Unterschieds gegen die Energie heute in dB; Lautheit: Momentary-Maximum (wie der Bezug) gegen heute;
    //   Nachklang: Pegel der letzten Sekunde gegen heute;
    // - Rechenzeit: die Schleife wie im Programm, ein Thread; Weg 2 und 3 geschaetzt aus dem Anteil der Kopplungen, die bleiben
    //   (der dichte Modenschritt ueberspringt keine Nullen): starr + (heute − starr) · Anteil.
    // Weg 2: je Stegpunkt nur Moden mit |Form| ≥ t · groesste Form dort. Weg 3: die mitschwingenden Saiten nur an Moden bis f_g.
    // Weg 4: der Modenschritt allein (D und N wie an der Taste) in double wie heute gegen float mit FMA, Zeit je Takt, und der
    // Fehler der Moden in float frei schwingend (ein Stoss auf alle Punkte, 3,75 s) gegen double. Ohne Variable nur eine Meldung.
    const char* ziel = std::getenv("LUMIVIZ_LS3_MESSUNG");
    if (ziel == nullptr || *ziel == '\0')
    {
        MESSAGE("LUMIVIZ_LS3_MESSUNG=<datei.md> rechnet die Wege zur Rechenzeit der Harfe (LS3 a)");
        return;
    }
    // S254 (LS3-2): dazu Gitarre, Laute, Oud (dort schwingen die leeren Saiten mit) — `LUMIVIZ_LS3_NUR=<name,…>` waehlt aus;
    // Weg 2 und Weg 4 nur an der Harfe
    std::vector<std::string> namen = {"concert_harp", "classical_guitar", "lute", "oud"};
    if (const char* nur = std::getenv("LUMIVIZ_LS3_NUR"); nur != nullptr && *nur != '\0')
    {
        namen.clear();
        std::stringstream liste(nur);
        for (std::string n; std::getline(liste, n, ',');)
            if (!n.empty()) namen.push_back(n);
    }
    const std::map<std::string, std::vector<int>> tastenJe = {{"concert_harp", {38, 45, 52, 64, 76}},
                                                               {"classical_guitar", {40, 45, 52, 59, 64, 71}},
                                                               {"lute", {43, 48, 55, 60, 67}},
                                                               {"oud", {41, 45, 50, 55, 60}}};
    const QJsonObject inst = umlaufInstrumente();
    constexpr std::size_t kN = 192000;
    std::ofstream md(ziel, std::ios::binary);
    REQUIRE(md.good());
    md << "# LS3 — Wege zur Rechenzeit der Zupfinstrumente mit Mitschwingen\n\n"
          "> Geschrieben vom Testfall `InstrumentModels LS3 Messfall` (`LUMIVIZ_LS3_MESSUNG`), nicht von Hand. 3,75 s, Stufe 0, ein Thread. "
          "*Abstand* = Energie des Unterschieds gegen heute (dB); *Lautheit* = Momentary-Maximum gegen heute (LU); *Nachklang* = letzte Sekunde gegen heute "
          "(dB); *Schleife* = % der Echtzeit, bei Weg 2 und 3 geschätzt aus dem Anteil der Kopplungen.\n";
    for (const std::string& name : namen)
    {
    CAPTURE(name);
    const lumi::body::Body koerper = ladeKoerperDatei(name);
    const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(koerper));
    const std::vector<lumi::body::ModeInBody> moden = lumi::loop::allModes(koerper);
    // S254 (LS3-2-2 a): „heute“ = alle Moden; „gebaut“ = die Grenze der Vorlage, gemessen (nicht geschaetzt)
    kz::PluckPerformance spiel = spielMitTafel(name, inst);
    const kz::PluckPerformance gebautSpiel = spiel;
    spiel.sympatheticToHz = kz::kSympatheticAllHz;
    kz::PluckPerformance allein = spiel;
    allein.sympatheticResonance = kz::SympatheticResonance::None;
    const kz::PluckCore kern(spiel), kernAllein(allein), kernGebaut(gebautSpiel);
    const std::size_t orte = std::min<std::size_t>(2, koerper.listeningPoints.size());
    const double s0 = 2.0;
    const std::size_t Q = kN / 2 + 1;

    // die Uebertragung je Stegpunkt und Hoerort (kausal, wie `glatterHoerort` mit glatt = false), einmal je Punkt
    std::map<int, std::vector<std::vector<std::complex<double>>>> uebertragung;
    const auto H = [&](int punkt) -> const std::vector<std::vector<std::complex<double>>>& {
        auto da = uebertragung.find(punkt);
        if (da != uebertragung.end()) return da->second;
        std::vector<std::vector<std::complex<double>>> h(orte, std::vector<std::complex<double>>(Q));
        lumi::core_models::parallelJe((Q + 2047) / 2048, [&](std::size_t block) {
            for (std::size_t q = block * 2048; q < std::min(Q, (block + 1) * 2048); ++q)
            {
                const std::complex<double> w(2.0 * std::numbers::pi * static_cast<double>(q) * kFs / static_cast<double>(kN), -s0);
                for (const lumi::body::ModeInBody& m : moden)
                {
                    const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
                    const std::complex<double> c = m.verticalAt(static_cast<std::size_t>(punkt)) * (-w * w) /
                                                   (wn * wn - w * w + std::complex<double>(0.0, 1.0) * m.lossFactor * wn * w);
                    for (std::size_t o = 0; o < orte; ++o) h[o][q] += c * m.radiation[o];
                }
            }
        });
        return uebertragung.emplace(punkt, std::move(h)).first->second;
    };
    // der Druck an den Hoerorten aus allen Stegkraeften
    const auto druck = [&](const std::vector<lumi::core_models::BridgeForce>& kraefte) {
        std::vector<std::vector<std::complex<double>>> P(orte, std::vector<std::complex<double>>(Q));
        std::vector<double> x(kN);
        std::vector<std::complex<double>> X(Q);
        for (const lumi::core_models::BridgeForce& k : kraefte)
        {
            const int punkt = lumi::loop::bridgePointOf(koerper, k.key);
            if (punkt < 0) continue;
            std::fill(x.begin(), x.end(), 0.0);
            for (std::size_t i = 0; i < std::min(kFrames, k.force.size()); ++i)
                x[i] = static_cast<double>(k.force[i]) * spiel.outputReference * std::exp(-s0 * static_cast<double>(i) / kFs);
            lumi::core_models::fft().forward(x, X);
            const auto& h = H(punkt);
            for (std::size_t o = 0; o < orte; ++o)
                for (std::size_t q = 0; q < Q; ++q) P[o][q] += X[q] * h[o][q];
        }
        std::vector<std::vector<double>> p(orte, std::vector<double>(kN));
        for (std::size_t o = 0; o < orte; ++o)
        {
            lumi::core_models::fft().backward(P[o], p[o]);
            for (std::size_t i = 0; i < kN; ++i) p[o][i] *= std::exp(s0 * static_cast<double>(i) / kFs);
            p[o].resize(kFrames);
        }
        return p;
    };
    const auto sekunden = [](auto&& f) {
        const auto s = std::chrono::steady_clock::now();
        f();
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count();
    };
    struct Lauf
    {
        std::vector<std::vector<double>> p;
        double schleife = 0.0;
    };
    const auto rechne = [&](const kz::PluckCore& k, std::shared_ptr<const lumi::core_models::Bridge> s, int note) {
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                         static_cast<lumi::core_models::Frames>(kFrames), kFs);
        a.bridge = std::move(s);
        Lauf l;
        std::vector<lumi::core_models::BridgeForce> kraefte;
        double best = 1e9;
        for (int m = 0; m < 2; ++m)
        {
            std::unique_ptr<lumi::core_models::BridgeCalculation> r = k.beginAtBridge(a);
            kraefte.clear();
            best = std::min(best, sekunden([&] { r->advance(static_cast<lumi::core_models::Frames>(kFrames), kraefte); }));
        }
        l.schleife = best;
        l.p = druck(kraefte);
        return l;
    };
    const auto energie = [](const std::vector<std::vector<double>>& p, std::size_t von, std::size_t bis) {
        double e = 0.0;
        for (const auto& k : p)
            for (std::size_t i = von; i < std::min(bis, k.size()); ++i) e += k[i] * k[i];
        return e;
    };
    const auto abstandDb = [&](const Lauf& l, const Lauf& r) {
        double d = 0.0;
        for (std::size_t o = 0; o < orte; ++o)
            for (std::size_t i = 0; i < kFrames; ++i) d += (l.p[o][i] - r.p[o][i]) * (l.p[o][i] - r.p[o][i]);
        return 10.0 * std::log10(d / energie(r.p, 0, kFrames) + 1e-300);
    };
    const auto nachklangDb = [&](const Lauf& l, const Lauf& r) {
        const auto von = static_cast<std::size_t>(2.75 * kFs);
        return 10.0 * std::log10(energie(l.p, von, kFrames) / energie(r.p, von, kFrames));
    };
    const auto zahl = [](double w, int stellen = 1) {
        std::ostringstream o;
        o << std::fixed << std::setprecision(stellen) << w;
        return o.str();
    };

    md << "\n## " << name << " (" << steg->modes.size() << " Moden)\n\n"
          "| Taste | mitschwingend | Weg | Anteil der Kopplungen | Schleife % | Abstand dB | Lautheit LU | Nachklang dB |\n|---|---|---|---|---|---|---|---|\n";
    const auto prozent = [](double s) { return 100.0 * s / (static_cast<double>(kFrames) / kFs); };
    for (const int note : tastenJe.at(name))
    {
        CAPTURE(note);
        const kz::PluckNote zn = kz::pluckNote(spiel, note, -1, 0, 1 << 30, kFs);
        if (!zn.errorText.empty() || zn.strings.empty()) continue;
        const std::size_t frei = kz::freeStrings(spiel, note, -1).size();
        const Lauf heute = rechne(kern, steg, note);
        const Lauf starr = rechne(kernAllein, nullptr, note);
        const double lHeute = momentaryMaxWieBezug(heute.p);
        const auto zeile = [&](const std::string& weg, double anteil, double schleife, const Lauf& l) {
            md << "| " << note << " | " << frei << " | " << weg << " | " << zahl(anteil, 3) << " | " << zahl(prozent(schleife)) << " | "
               << zahl(abstandDb(l, heute)) << " | " << zahl(momentaryMaxWieBezug(l.p) - lHeute, 2) << " | " << zahl(nachklangDb(l, heute), 2) << " |\n";
            md.flush();
        };
        std::string freieTasten;
        for (const auto& f : kz::freeStrings(spiel, note, -1)) freieTasten += (freieTasten.empty() ? "" : " ") + std::to_string(f.bridgeKey);
        md << "| " << note << " | " << frei << " | heute (Stegpunkt " << zn.bridgeKey << "; frei an " << freieTasten << ") | 1.000 | "
           << zahl(prozent(heute.schleife)) << " | – | – | – |\n";
        {
            const Lauf ohne = rechne(kernAllein, steg, note);
            zeile("ohne Mitschwingen", 0.0, ohne.schleife, ohne);
        }
        if (gebautSpiel.sympatheticToHz < kz::kSympatheticAllHz)
        {
            const Lauf gebaut = rechne(kernGebaut, steg, note);
            zeile("gebaut: bis " + zahl(gebautSpiel.sympatheticToHz / 1000.0, 0) + " kHz, Zeit gemessen", std::nan(""), gebaut.schleife, gebaut);
        }
        // die Kopplungen heute: alle Punkte des Tons mal alle Moden
        const auto punkteDesTons = [&](const lumi::core_models::Bridge& s) {
            std::vector<std::size_t> p;
            std::vector<int> tasten = {zn.bridgeKey};
            for (const auto& f : kz::freeStrings(spiel, note, -1)) tasten.push_back(f.bridgeKey);
            for (std::size_t i = 0; i < s.points.size(); ++i)
                if (std::find(tasten.begin(), tasten.end(), s.points[i].key) != tasten.end()) p.push_back(i);
            return p;
        };
        const std::vector<std::size_t> ihre = punkteDesTons(*steg);
        const double alle = static_cast<double>(ihre.size() * steg->modes.size());
        // Weg 2: duenne Formen (nur an der Harfe, LS3-2 a verwirft ihn)
        for (const double t : {0.01, 0.03, 0.1})
        {
            if (name != "concert_harp") break;
            auto s = std::make_shared<lumi::core_models::Bridge>(*steg);
            double bleiben = 0.0;
            for (const std::size_t i : ihre)
            {
                std::vector<double>& form = s->points[i].form;
                double groesste = 0.0;
                for (const double w : form) groesste = std::max(groesste, std::abs(w));
                for (double& w : form)
                    if (std::abs(w) < t * groesste) w = 0.0;
                    else bleiben += 1.0;
            }
            const double anteil = bleiben / alle;
            const Lauf l = rechne(kern, s, note);
            zeile("2: |Form| ≥ " + zahl(t, 2) + " · größte", anteil, starr.schleife + (heute.schleife - starr.schleife) * anteil, l);
        }
        // Weg 3: die mitschwingenden Saiten nur an Moden bis f_g; S254 dazu: Saiten im Einklang (bzw. Einklang und Oktaven) mit
        // der Note an allen Moden — die Taste des Stegpunkts einer freien Saite ist ihr Ton leer
        enum class Voll
        {
            Keine,
            Einklang,
            Oktaven
        };
        const auto weg3 = [&](double fg, Voll voll, const std::string& wegName) {
            auto s = std::make_shared<lumi::core_models::Bridge>(*steg);
            double bleiben = 0.0;
            for (const std::size_t i : ihre)
            {
                const int t = s->points[i].key;
                const bool ganz = t == zn.bridgeKey || (voll == Voll::Einklang && t == note) ||
                                  (voll == Voll::Oktaven && (t - note) % 12 == 0);
                std::vector<double>& form = s->points[i].form;
                for (std::size_t m = 0; m < form.size(); ++m)
                    if (!ganz && s->modes[m].hz > fg) form[m] = 0.0;
                    else bleiben += 1.0;
            }
            const double anteil = bleiben / alle;
            const Lauf l = rechne(kern, s, note);
            zeile(wegName, anteil, starr.schleife + (heute.schleife - starr.schleife) * anteil, l);
        };
        for (const double fg : {1000.0, 2000.0, 3000.0, 4000.0}) weg3(fg, Voll::Keine, "3: mitschwingend bis " + zahl(fg / 1000.0, 0) + " kHz");
        weg3(2000.0, Voll::Einklang, "3: bis 2 kHz, Einklang voll");
        weg3(2000.0, Voll::Oktaven, "3: bis 2 kHz, Einklang und Oktaven voll");
    }
    }

#if defined(__x86_64__) || defined(_M_X64)
    // Weg 4: der Modenschritt allein, D und N wie an Taste 64 der Harfe
    if (std::find(namen.begin(), namen.end(), "concert_harp") != namen.end())
    {
        const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(ladeKoerperDatei("concert_harp")));
        const auto sekunden = [](auto&& f) {
            const auto s = std::chrono::steady_clock::now();
            f();
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count();
        };
        const auto zahl = [](double w, int stellen = 1) {
            std::ostringstream o;
            o << std::fixed << std::setprecision(stellen) << w;
            return o.str();
        };
        const auto prozent = [](double s) { return 100.0 * s / (static_cast<double>(kFrames) / kFs); };
        // D: zwei Richtungen je Stegpunkt (senkrecht, parallel), an Taste 64 neunzehn Punkte
        const std::size_t N = steg->modes.size(), D = 38;
        const std::size_t takte = static_cast<std::size_t>(3.75 * kTakt);
        std::vector<double> zR(N, 0.0), zI(N, 0.0), ef(N, 0.0), polR(N), polI(N), b0R(N), b0I(N), b1R(N), b1I(N), e(D * N), uf(D), kraft(D, 0.0);
        ModenFloat f;
        f.N = N;
        f.D = D;
        for (auto* v : {&f.zR, &f.zI, &f.ef, &f.polR, &f.polI, &f.b0R, &f.b0I, &f.b1R, &f.b1I}) v->assign(N, 0.0f);
        f.e.assign(D * N, 0.0f);
        const double dt = 1.0 / kTakt;
        for (std::size_t n = 0; n < N; ++n)
        {
            const double w = 2.0 * std::numbers::pi * steg->modes[n].hz, eta = std::max(1e-6, steg->modes[n].loss);
            const std::complex<double> p = std::exp(std::complex<double>(-0.5 * eta * w, w * std::sqrt(std::max(0.0, 1.0 - 0.25 * eta * eta))) * dt);
            polR[n] = p.real(), polI[n] = p.imag();
            b0R[n] = b1R[n] = 0.5 * dt, b0I[n] = b1I[n] = 0.0;
            f.polR[n] = static_cast<float>(polR[n]), f.polI[n] = static_cast<float>(polI[n]);
            f.b0R[n] = f.b1R[n] = static_cast<float>(0.5 * dt);
        }
        const std::vector<std::size_t> ihre = [&] {
            std::vector<std::size_t> p;
            for (std::size_t i = 0; i < steg->points.size() && p.size() < D; ++i) p.push_back(i);
            return p;
        }();
        for (std::size_t d = 0; d < D; ++d)
            for (std::size_t n = 0; n < N; ++n)
            {
                e[d * N + n] = steg->points[ihre[d % ihre.size()]].form[n];
                f.e[d * N + n] = static_cast<float>(e[d * N + n]);
            }
        const kz::ModeFields felder{zR.data(), zI.data(), ef.data(), polR.data(), polI.data(), b0R.data(), b0I.data(), b1R.data(), b1I.data(), e.data(), N, D};
        const kz::ModePath& weg = kz::modePath();
        std::vector<float> ufF(D), kraftF(D, 0.0f);
        double fehler = 0.0, signal = 0.0;
        const double tDouble = sekunden([&] {
            for (std::size_t k = 0; k < takte; ++k)
            {
                for (std::size_t d = 0; d < D; ++d) kraft[d] = k == 0 ? 1.0 / static_cast<double>(d + 1) : 0.0;
                weg.back(felder, kraft.data());
                weg.before(felder, uf.data());
            }
        });
        const double tFloat = sekunden([&] {
            for (std::size_t k = 0; k < takte; ++k)
            {
                for (std::size_t d = 0; d < D; ++d) kraftF[d] = k == 0 ? 1.0f / static_cast<float>(d + 1) : 0.0f;
                zurueckFloat(f, kraftF.data());
                vorFloat(f, ufF.data());
            }
        });
        // der Fehler in float: beide noch einmal nebeneinander, Takt fuer Takt verglichen
        std::fill(zR.begin(), zR.end(), 0.0), std::fill(zI.begin(), zI.end(), 0.0), std::fill(ef.begin(), ef.end(), 0.0);
        std::fill(f.zR.begin(), f.zR.end(), 0.0f), std::fill(f.zI.begin(), f.zI.end(), 0.0f), std::fill(f.ef.begin(), f.ef.end(), 0.0f);
        double fehlerSpaet = 0.0, signalSpaet = 0.0;
        for (std::size_t k = 0; k < takte; ++k)
        {
            for (std::size_t d = 0; d < D; ++d)
            {
                kraft[d] = k == 0 ? 1.0 / static_cast<double>(d + 1) : 0.0;
                kraftF[d] = static_cast<float>(kraft[d]);
            }
            weg.back(felder, kraft.data());
            weg.before(felder, uf.data());
            zurueckFloat(f, kraftF.data());
            vorFloat(f, ufF.data());
            for (std::size_t d = 0; d < D; ++d)
            {
                const double a = uf[d], b = static_cast<double>(ufF[d]);
                fehler += (a - b) * (a - b), signal += a * a;
                if (k > takte * 3 / 4) fehlerSpaet += (a - b) * (a - b), signalSpaet += a * a;
            }
        }
        md << "\n**Weg 4** (der Modenschritt allein, D " << D << ", N " << N << ", " << takte << " Takte bei " << zahl(kTakt / 1000.0, 0)
           << " kHz, Weg heute `" << weg.name << "`): double wie heute " << zahl(prozent(tDouble)) << " %, float mit FMA " << zahl(prozent(tFloat))
           << " % der Echtzeit; Fehler der Bewegung an den Punkten in float gegen double " << zahl(10.0 * std::log10(fehler / signal + 1e-300))
           << " dB über den Ton; im letzten Viertel Fehler gegen das Signal dort " << zahl(10.0 * std::log10(fehlerSpaet / signalSpaet + 1e-300))
           << " dB, das Signal dort " << zahl(10.0 * std::log10(signalSpaet / signal + 1e-300)) << " dB unter dem ganzen (Moden frei schwingend "
           << "nach einem Stoß, Pole aus Frequenz und Verlust, nicht die Felder des Kerns).\n";
    }
#endif
    MESSAGE("LS3: Bericht nach " << ziel);
}

TEST_CASE("InstrumentModels LS3-2 Zeit: alle Moden gegen die Grenze der Vorlage, abwechselnd (LUMIVIZ_LS3_ZEIT)")
{
    // S254 (LS3-2 a, Kipppunkt: spart der Bau unter 20 % der Schleife, gilt c): die Schleife wie im Programm auf einem Thread,
    // je Taste „heute“ (alle Moden) und „gebaut“ (Grenze der Vorlage) abwechselnd `LUMIVIZ_LS3_ZEIT` Mal (Vorgabe 7) — so trifft
    // die Waerme beide gleich; gemeldet das Kleinste und der Median in % der Echtzeit. Ohne Variable nur eine Meldung.
    const char* mal = std::getenv("LUMIVIZ_LS3_ZEIT");
    if (mal == nullptr || *mal == '\0')
    {
        MESSAGE("LUMIVIZ_LS3_ZEIT=<Laeufe je Weg> misst die Ersparnis von LS3-2 a (Harfe, Laute, Oud)");
        return;
    }
    const int laeufe = std::max(1, std::atoi(mal));
    const QJsonObject inst = umlaufInstrumente();
    const std::vector<std::pair<std::string, int>> tasten = {{"concert_harp", 45}, {"concert_harp", 64}, {"lute", 55}, {"lute", 67}, {"oud", 45}, {"oud", 60}};
    const auto prozent = [](double s) { return 100.0 * s / (static_cast<double>(kFrames) / kFs); };
    for (const auto& [name, note] : tasten)
    {
        CAPTURE(name);
        CAPTURE(note);
        const auto steg = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(ladeKoerperDatei(name)));
        const kz::PluckPerformance gebautSpiel = spielMitTafel(name, inst);
        kz::PluckPerformance heuteSpiel = gebautSpiel;
        heuteSpiel.sympatheticToHz = kz::kSympatheticAllHz;
        const kz::PluckCore heute(heuteSpiel), gebaut(gebautSpiel);
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                         static_cast<lumi::core_models::Frames>(kFrames), kFs);
        a.bridge = steg;
        const auto zeit = [&](const kz::PluckCore& k) {
            std::vector<lumi::core_models::BridgeForce> kraefte;
            std::unique_ptr<lumi::core_models::BridgeCalculation> r = k.beginAtBridge(a);
            const auto s = std::chrono::steady_clock::now();
            r->advance(static_cast<lumi::core_models::Frames>(kFrames), kraefte);
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count();
        };
        std::vector<double> th, tg;
        for (int i = 0; i < laeufe; ++i)
        {
            th.push_back(zeit(heute));
            tg.push_back(zeit(gebaut));
        }
        std::sort(th.begin(), th.end());
        std::sort(tg.begin(), tg.end());
        const double mh = th[th.size() / 2], mg = tg[tg.size() / 2];
        MESSAGE("LS3-2 Zeit " << name << " " << note << " bis " << gebautSpiel.sympatheticToHz << " Hz: heute min " << prozent(th.front())
                              << " % median " << prozent(mh) << " %; gebaut min " << prozent(tg.front()) << " % median " << prozent(mg)
                              << " %; Ersparnis min " << 100.0 * (1.0 - tg.front() / th.front()) << " %, median " << 100.0 * (1.0 - mg / mh) << " %");
    }
}
