/**
 ****************************************************************************************
 * @file   test_InstrumentModelsBlech.cpp
 * @brief  InstrumentModels, Stufe 34m: Klasse 7 (Lippe und Rohr) — der Kern `lipReed`
 *         (docs/audio/Instrumente_IC_Konzept.md 34m-2)
 *
 * @author Patrik Neunteufel
 * @date   Dezember 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine.
 *
 * - Tafel, Fabrik, Vorlagen, Werte hin und zurueck.
 * - Die Abdruecke aus `werte/blech_ic.txt` (IC-Vorlage, `docs/modellierung/anbindung-ic/abdruck_blech.cpp`) Bit fuer Bit —
 *   mit der Stimmung und dem Bezug aus derselben Datei (der Stimmer kommt mit 34m-3), ueber den direkten Aufruf und, wo der
 *   Adapter hinreicht, ueber den Kern; nicht endliche Toene als Marke (erster Frame und Abdruck davor); die Messung des
 *   Kessels (Tonhoehe, schwingt, Schwankung) Bit fuer Bit ueber `InstrumentMeasure/BlechStimmen`.
 * - Der Bezug: `kern::normiereNachTafel` gleich den Zeilen `bezugLv` (die IC-Rechnung mit der Probe von LumiViz), und die
 *   IC-Rechnung `normiere` am uebernommenen Kern gleich den Zeilen `bezug`.
 * - Die IC-Faelle aus `rechnung/klassen/07_lippe_rohr/test_blech.cpp` und der Rohr-Fall aus `gemeinsam/test_gemeinsam.cpp`
 *   mit den IC-Grenzen; gemessen wird mit `InstrumentMeasure/BlechStimmen` (IK2-2 a). Die Gerueste Tuba, Horn,
 *   Didgeridoo sind nicht uebernommen (J92); die Rechenzeit kommt mit 34m-10 (`*34m Rechenzeit*`).
 * - Der Stimmer (34m-3, BS1 a): Bit fuer Bit gleich IC `stimme` unter MSVC (`werte/blech_stimmung_ic.txt`, zweiter Beleg
 *   `abdruck_blech_stimme.cpp`) — `Stimmung.inc` der Vorlage stammt von einer anderen Plattform und wird nur gemeldet
 *   (Warnung ueber 1e-7 relativ); die Posaune immer ueber `stimmeUndNormiere` mit dem Waechter fuer veraltete Werte,
 *   alle drei mit `LUMIVIZ_34M_STIMMEN=1` (rund 1 min; `LUMIVIZ_34M_STIMMEN_DATEI=<praefix>` schreibt die Kurven).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/Pruefsumme.hpp"
#include "InstrumentMeasure/Bausteine.hpp"
#include "InstrumentMeasure/BlechStimmen.hpp"
#include "InstrumentModels/Kerne.hpp"
#include "InstrumentModels/blech/BlechKern.hpp"
#include "InstrumentModels/gemeinsam/Rohr.hpp"
#include "InstrumentModels/gemeinsam/Rohrschleife.hpp"

#include <algorithm>
#include <array>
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
#include <span>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::kern;
using namespace lumi::kern::blech;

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

/// Der Beleg aus IC (`werte/blech_ic.txt`).
struct IcBeleg
{
    /// je Ton der Abdruck oder die Marke „nichtendlich <Frame> <Abdruck davor>“
    std::map<std::string, std::string> abdruck;
    std::map<std::string, std::string> messung;
    std::map<std::string, std::string> bezug, bezugLv;
    /// je IC-Name des Instruments und Kurve die Punkte
    std::map<std::string, std::map<std::string, std::vector<NotenWert>>> kurven;
};

const IcBeleg& icBeleg()
{
    static const IcBeleg b = [] {
        IcBeleg r;
        std::ifstream f(std::filesystem::path(__FILE__).parent_path() / "werte" / "blech_ic.txt");
        std::string zeile;
        while (std::getline(f, zeile))
        {
            std::istringstream z(zeile);
            std::string art, name;
            z >> art >> name;
            if (art == "abdruck" || art == "bezug" || art == "bezugLv")
            {
                std::string wert;
                z >> wert;
                (art == "abdruck" ? r.abdruck : art == "bezug" ? r.bezug : r.bezugLv)[name] = wert;
            }
            else if (art == "nichtendlich")
            {
                std::string frame, davor;
                z >> frame >> davor;
                r.abdruck[name] = "nichtendlich " + frame + " " + davor;
            }
            else if (art == "messung")
            {
                std::string hz, schwingt, schwankung;
                z >> hz >> schwingt >> schwankung;
                r.messung[name] = hz + " " + schwingt + " " + schwankung;
            }
            else if (art == "kurve")
            {
                std::string welche, hex;
                int note = 0;
                z >> welche >> note >> hex;
                r.kurven[name][welche].push_back(NotenWert{note, ausHex(hex)});
            }
        }
        return r;
    }();
    return b;
}

const Vorlage& vorlage(std::string_view name)
{
    for (const Vorlage& v : vorlagen())
        if (v.name == name) return v;
    FAIL("keine Vorlage " << name);
    return vorlagen().front();
}

/// Die Werte einer Vorlage mit der Stimmung aus dem Beleg (IC `Stimmung.inc`); mit `icBezug` der IC-Bezug, sonst 1.
Werte gestimmteWerte(const Vorlage& v, bool icBezug)
{
    Werte w = werteAus(v.spiel);
    const auto& k = icBeleg().kurven.at(v.spiel.name);
    const auto kurve = [&](std::string_view welche) {
        Kurve c;
        c.punkte = k.at(std::string(welche));
        c.belegkraft = Belegkraft::Rechnung;
        c.herkunft = "IC Stimmung.inc (werte/blech_ic.txt)";
        return c;
    };
    w.setze(std::string(kLippe), kurve("lippeJeNote"));
    w.setze(std::string(kLippeLeise), kurve("lippeJeNoteLeise"));
    w.setze(std::string(kLippeLaut), kurve("lippeJeNoteLaut"));
    w.setze(std::string(kZug), kurve("zugJeNote"));
    w.setze(std::string(kSchwelle), kurve("schwelleJeNote"));
    w.setze(std::string(kBezug), icBezug ? ausHex(icBeleg().bezug.at(v.spiel.name)) : 1.0);
    const std::vector<std::string> f = richteWerte(kernTyp().tafel, w);
    REQUIRE_MESSAGE(f.empty(), v.name << ": " << (f.empty() ? std::string() : f.front()));
    return w;
}

/// Das Spiel wie IC (gestimmt, mit IC-Bezug) — ueber die Tafel, wie die App es baut.
BlechSpiel spielWieIc(std::string_view name)
{
    BlechSpiel s = spielAus(gestimmteWerte(vorlage(name), true));
    s.name = vorlage(name).spiel.name;
    return s;
}

const BlechSpiel& posaune()
{
    static const BlechSpiel p = spielWieIc("trombone");
    return p;
}

const BlechSpiel& alphorn()
{
    static const BlechSpiel a = spielWieIc("alphorn");
    return a;
}

const BlechSpiel& trompete()
{
    static const BlechSpiel t = spielWieIc("trumpet");
    return t;
}

BlechAnschlag ton(int note, double e, double haltenS = 0.6)
{
    BlechAnschlag a;
    a.kette = {{0.0, note, hzVon(note)}};
    a.expression = e;
    a.haltenS = haltenS;
    return a;
}

/// Der Abdruck wie der Beleg: bei einem nicht endlichen Wert die Marke mit dem ersten Frame und dem Abdruck davor.
std::string abdruckWieBeleg(const std::vector<float>& t)
{
    for (std::size_t i = 0; i < t.size(); ++i)
        if (!std::isfinite(t[i])) return "nichtendlich " + std::to_string(i) + " " + abdruck(std::span<const float>(t.data(), i));
    return abdruck(t);
}

std::string abdruckVon(const BlechSpiel& s, const BlechAnschlag& a, std::int64_t frames = kFrames)
{
    std::vector<float> t;
    rechneBlechTon(s, a, t, frames);
    return abdruckWieBeleg(t);
}

/// Ein Ton ueber den Kern (Rechenweg Kette) mit den Werten wie IC: je Note (MIDI, Beginn, Ende in Frames).
std::string kernAbdruck(std::string_view name, const std::vector<std::array<Frames, 3>>& noten, std::vector<Spur> spuren)
{
    std::vector<std::string> fehler;
    const std::shared_ptr<const Tonkern> k = kerne().erzeuge(kKernName, gestimmteWerte(vorlage(name), true), &fehler);
    REQUIRE_MESSAGE(k != nullptr, (fehler.empty() ? std::string() : fehler.front()));
    Tonauftrag a;
    a.rate = 48000.0;
    a.frames = kFrames;
    for (const auto& [note, beginn, ende] : noten)
    {
        KettenNote n;
        n.note = static_cast<int>(note);
        n.hz = hzVon(n.note);
        n.beginn = beginn;
        n.ende = ende;
        n.bindung = a.noten.empty() ? Bindung::Neu : Bindung::Legato;
        a.noten.push_back(n);
    }
    a.spuren = std::move(spuren);
    std::vector<float> t;
    k->rechne(a, t);
    return abdruckWieBeleg(t);
}

Spur spurAm(std::string_view name, double wert) { return Spur{std::string(name), {SpurPunkt{0, wert}}}; }

double rms(const std::vector<float>& t)
{
    double s = 0.0;
    for (const float x : t) s += double(x) * double(x);
    return t.empty() ? 0.0 : std::sqrt(s / static_cast<double>(t.size()));
}

double spitzeVon(const std::vector<float>& t)
{
    double s = 0.0;
    for (const float x : t) s = std::max(s, std::abs(double(x)));
    return s;
}

double schwerpunkt(const std::vector<float>& t, std::size_t ab, std::size_t n)
{
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = t[ab + i] * (0.5 - 0.5 * std::cos(2.0 * kPi * i / n));
    std::vector<std::complex<double>> s(n / 2 + 1);
    fft().vorwaerts(x, s);
    double a = 0.0, b = 0.0;
    for (std::size_t k = 1; k < s.size(); ++k)
    {
        a += k * std::norm(s[k]);
        b += std::norm(s[k]);
    }
    return a / b * 48000.0 / n;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-2 Kern lipReed: Tafel, Fabrik, Vorlagen, Werte hin und zurueck")
{
    const std::vector<std::string> namen = kerne().namen();
    CHECK(std::find(namen.begin(), namen.end(), std::string(kKernName)) != namen.end());
    const KernTyp& t = kernTyp();
    CHECK(pruefeTafel(t.tafel).empty());
    CHECK(t.tafel.umfangVon == "noteMin");
    CHECK(t.tafel.bezugWert == std::string(kBezug));
    CHECK(t.auskunft.rechenweg == Rechenweg::Kette);
    REQUIRE(vorlagen().size() == 3);
    CHECK(vorlagen()[0].name == "trombone");
    CHECK(vorlagen()[1].name == "alphorn");
    CHECK(vorlagen()[2].name == "trumpet");
    for (const Vorlage& v : vorlagen())
    {
        CAPTURE(v.name);
        Werte w = werteVon(v);
        // ungestimmt (die Stimmung setzt `InstrumentTuneTool`): richteWerte meldet genau die fuenf leeren gestimmten Kurven
        const std::vector<std::string> f = richteWerte(t.tafel, w);
        CHECK(f.size() == 5);
        for (const std::string& e : f) CHECK_MESSAGE(e.find("tuned value empty") != std::string::npos, e);
        const BlechSpiel s = spielAus(w);
        CHECK(werteAus(s) == werteAus(v.spiel));
        CHECK(s.ventilM == v.spiel.ventilM);
        CHECK(s.rest.abschnitte.size() == v.spiel.rest.abschnitte.size());
        CHECK(s.daempfer.size() == v.spiel.daempfer.size());
        REQUIRE(s.filter != nullptr);
        CHECK(s.filter->size() == s.daempfer.size() + 1);
        // gestimmt: alle fuenf Kurven aus dem Beleg, ueber die Tafel gerichtet Punkt fuer Punkt gleich
        Werte g = gestimmteWerte(v, true);
        const BlechSpiel sg = spielAus(g);
        const auto& k = icBeleg().kurven.at(v.spiel.name);
        CHECK(sg.lippeJeNote.punkte == k.at("lippeJeNote"));
        CHECK(sg.lippeJeNoteLeise.punkte == k.at("lippeJeNoteLeise"));
        CHECK(sg.lippeJeNoteLaut.punkte == k.at("lippeJeNoteLaut"));
        CHECK(sg.zugJeNote.punkte == k.at("zugJeNote"));
        CHECK(sg.schwelleJeNote.punkte == k.at("schwelleJeNote"));
    }
}

TEST_CASE("InstrumentModels 34m-2 Kern lipReed: die Abdruecke aus werte/blech_ic.txt Bit fuer Bit")
{
    const IcBeleg& b = icBeleg();
    REQUIRE(b.abdruck.size() == 55);
    REQUIRE(b.messung.size() == 3);
    std::size_t geprueft = 0, ueberKern = 0;
    const auto pruefe = [&](const std::string& name, const std::string& ist) {
        CAPTURE(name);
        REQUIRE(b.abdruck.count(name) == 1);
        CHECK(ist == b.abdruck.at(name));
        ++geprueft;
    };
    // die drei IC-Abdruecke, direkt und ueber den Kern
    const struct
    {
        const char* vorlage;
        const BlechSpiel* spiel;
        int note;
        const char* name;
    } ic[] = {{"trombone", &posaune(), 58, "blech_Posaune_m58_mf"},
              {"alphorn", &alphorn(), 57, "blech_Alphorn_m57_mf"},
              {"trumpet", &trompete(), 70, "blech_Trompete_m70_mf"}};
    for (const auto& f : ic)
    {
        pruefe(f.name, abdruckVon(*f.spiel, ton(f.note, 0.5, 0.6)));
        CHECK(kernAbdruck(f.vorlage, {{f.note, 0, 28800}}, {spurAm(spur::kExpression, 0.5)}) == b.abdruck.at(f.name));
        ++ueberKern;
    }
    const struct
    {
        const char* name;
        double e;
    } stufen[] = {{"e0", 0.0}, {"e05", 0.5}, {"e1", 1.0}};
    for (const Vorlage& v : vorlagen())
    {
        const BlechSpiel& s = v.name == "trombone" ? posaune() : v.name == "alphorn" ? alphorn() : trompete();
        const std::string basis = "blech_" + s.name + "_m";
        const int mitte = (s.noteMin + s.noteMax) / 2;
        // tief / mitte / hoch bei Expression 0 / 0,5 / 1, direkt und ueber den Kern (Expression als Spur am Beginn)
        for (const int n : {s.noteMin, mitte, s.noteMax})
            for (const auto& st : stufen)
            {
                const std::string name = basis + std::to_string(n) + "_" + st.name;
                pruefe(name, abdruckVon(s, ton(n, st.e, 0.4)));
                CHECK(kernAbdruck(v.name, {{n, 0, 19200}}, {spurAm(spur::kExpression, st.e)}) == b.abdruck.at(name));
                ++ueberKern;
            }
        // die Spielweisen an der Mitte
        const std::string m = basis + std::to_string(mitte);
        BlechAnschlag vib = ton(mitte, 0.5, 0.4);
        vib.vibratoCent = 20.0;
        vib.vibratoHz = 5.5;
        pruefe(m + "_vibrato", abdruckVon(s, vib));
        BlechAnschlag bend = ton(mitte, 0.5, 0.4);
        bend.pitchCent = -50.0;
        pruefe(m + "_bend", abdruckVon(s, bend));
        CHECK(kernAbdruck(v.name, {{mitte, 0, 19200}}, {spurAm(spur::kExpression, 0.5), spurAm(spur::kPitch, -50.0)}) ==
              b.abdruck.at(m + "_bend"));
        ++ueberKern;
        BlechAnschlag kette = ton(mitte - 5, 0.5, 0.4);
        kette.kette.push_back({0.2, mitte, hzVon(mitte)});
        pruefe(m + "_kette", abdruckVon(s, kette));
        CHECK(kernAbdruck(v.name, {{mitte - 5, 0, 9600}, {mitte, 9600, 19200}}, {spurAm(spur::kExpression, 0.5)}) == b.abdruck.at(m + "_kette"));
        ++ueberKern;
        BlechAnschlag fall = ton(mitte, 0.5, 0.4);
        fall.ende = Endart::Fall;
        pruefe(m + "_fall", abdruckVon(s, fall));
        BlechAnschlag doit = ton(mitte, 0.5, 0.4);
        doit.ende = Endart::Doit;
        pruefe(m + "_doit", abdruckVon(s, doit));
        BlechAnschlag growl = ton(mitte, 0.5, 0.4);
        growl.growl = true;
        pruefe(m + "_growl", abdruckVon(s, growl));
        // der Kessel mit der Messung (IC BlechMessung, hier ueber InstrumentMeasure)
        BlechAnschlag kessel = ton(mitte, 0.5, 0.4);
        kessel.kesselAusgeben = true;
        std::vector<float> t;
        const lumi::messung::BlechTon mt = lumi::messung::messeBlech(s, kessel, kFrames, &t);
        pruefe(m + "_kessel", abdruckWieBeleg(t));
        CHECK(hexVon(mt.spielHz) + " " + (mt.schwingt ? "1" : "0") + " " + hexVon(mt.kesselSchwankung) == b.messung.at(m + "_kessel"));
    }
    // die Daempfer der Posaune und Wah-Wah am Harmon
    {
        const BlechSpiel& s = posaune();
        const char* namen[] = {"Straight", "Cup", "Harmon"};
        REQUIRE(s.daempfer.size() == 3);
        for (int d = 0; d < 3; ++d)
        {
            BlechAnschlag a = ton(58, 0.5, 0.4);
            a.daempfer = d;
            pruefe(std::string("blech_Posaune_m58_") + namen[d], abdruckVon(s, a));
            if (s.daempfer[static_cast<std::size_t>(d)].restZu > 0.0)
            {
                a.wah = {{0.0, 0.0}, {0.15, 0.0}, {0.25, 1.0}};
                pruefe(std::string("blech_Posaune_m58_") + namen[d] + "_wah", abdruckVon(s, a));
            }
        }
    }
    CHECK(geprueft == b.abdruck.size());
    MESSAGE("34m-2: " << geprueft << " Toene Bit fuer Bit, davon " << ueberKern << " auch ueber den Kern");
}

TEST_CASE("InstrumentModels 34m-2 Kern lipReed: der Bezug nach der Tafel und nach IC")
{
    for (const Vorlage& v : vorlagen())
    {
        CAPTURE(v.name);
        std::vector<std::string> fehler;
        const double lv = normiereNachTafel(kerne(), kKernName, gestimmteWerte(v, false), &fehler);
        CHECK(fehler.empty());
        CHECK(hexVon(lv) == hexVon(ausHex(icBeleg().bezugLv.at(v.spiel.name))));
        // IC normiere am uebernommenen Kern: 0,5 s, Expression 1, an der Mitte
        BlechSpiel s = spielAus(gestimmteWerte(v, false));
        const int n = (s.noteMin + s.noteMax) / 2;
        std::vector<float> t;
        rechneBlechTon(s, ton(n, 1.0, 0.5), t, 24000);
        const double sp = spitzeVon(t);
        CHECK(hexVon(sp > 0.0 ? sp / 0.5 : 1.0) == hexVon(ausHex(icBeleg().bezug.at(v.spiel.name))));
    }
}

TEST_CASE("InstrumentModels 34m-2 IC test_gemeinsam: Rohr — Zylinder offen und geschlossen, Kegel als Treppe, Kern trifft Z(w)")
{
    const Luft luft;
    Bohrung b;
    b.abschnitte = {{0.5, 0.01, 0.01}};
    b.verluste = false;
    b.ende = Abschluss::Ideal;
    const std::vector<ImpedanzMode> offen = impedanzModen(b, 1200.0, false, 1.0);
    REQUIRE(offen.size() >= 3);
    for (int n = 1; n <= 3; ++n) CHECK(offen[static_cast<std::size_t>(n - 1)].hz == doctest::Approx(zylinderSpitzeHz(0.5, n, true)).epsilon(1e-5));
    b.ende = Abschluss::Geschlossen;
    const std::vector<ImpedanzMode> zu = impedanzModen(b, 1100.0, false, 1.0);
    REQUIRE(zu.size() >= 3);
    for (int n = 1; n <= 3; ++n) CHECK(zu[static_cast<std::size_t>(n - 1)].hz == doctest::Approx(zylinderSpitzeHz(0.5, n, false)).epsilon(1e-5));
    // mit Verlusten und Abstrahlung: tiefer — Endkorrektur 0,6133·a und die langsamere Welle der Wandverluste
    b.verluste = true;
    b.ende = Abschluss::Offen;
    const std::vector<ImpedanzMode> echt = impedanzModen(b, 1200.0, false, 1.0);
    const double f0 = luft.schall / (4.0 * (0.5 + 0.6133 * 0.01));
    const double rv = 0.01 * std::sqrt(2.0 * kPi * f0 * luft.dichte / luft.zaehigkeit);
    const double eps = (1.0 + (luft.gamma - 1.0) / std::sqrt(luft.prandtl)) / (std::sqrt(2.0) * rv);
    CHECK(echt[0].hz == doctest::Approx(f0 / (1.0 + eps)).epsilon(1e-3));
    CHECK(echt[0].q > 10.0);
    CHECK(echt[0].q < 200.0);
    // ein Kegel: halbe Stufe aendert die Spitzen kaum
    Bohrung kegel;
    kegel.abschnitte = {{0.6, 0.005, 0.03}};
    const std::vector<ImpedanzMode> k1 = impedanzModen(kegel, 1500.0, false, 1.0);
    Bohrung kegel2;
    kegel2.abschnitte = {{0.3, 0.005, 0.0175}, {0.3, 0.0175, 0.03}};
    const std::vector<ImpedanzMode> k2 = impedanzModen(kegel2, 1500.0, false, 1.0);
    REQUIRE(k1.size() == k2.size());
    for (std::size_t i = 0; i < k1.size(); ++i) CHECK(k1[i].hz == doctest::Approx(k2[i].hz).epsilon(1e-3));
    // der Kern: Antwort auf einen Flussstoss gleich der Summe der Moden Σ C s/(s² + βs + ω²)
    RohrKern kern(echt, 48000.0);
    std::vector<double> p(48000);
    for (std::size_t i = 0; i < p.size(); ++i)
    {
        const double u = i == 0 ? 48000.0 : 0.0;
        p[i] = kern.vorher() + kern.durchgriff() * u;
        kern.nachher(u);
    }
    for (const double f : {echt[0].hz, 0.5 * (echt[0].hz + echt[1].hz)})
    {
        Komplex s(0.0, 0.0);
        for (std::size_t i = 0; i < p.size(); ++i) s += p[i] * std::exp(Komplex(0.0, -2.0 * kPi * f * i / 48000.0));
        s /= 48000.0;
        Komplex z(0.0, 0.0);
        const Komplex sw(0.0, 2.0 * kPi * f);
        for (const ImpedanzMode& m : echt)
        {
            const double wn = 2.0 * kPi * m.hz;
            z += m.spitze * wn / m.q * sw / (sw * sw + wn / m.q * sw + wn * wn);
        }
        CHECK(std::abs(s) == doctest::Approx(std::abs(z)).epsilon(0.02));
    }
}

TEST_CASE("InstrumentModels 34m-2 IC test_blech: Rohrschleife linear — der Kessel vor der Bohrung trifft die Uebertragungsmatrix")
{
    const BlechSpiel& p = posaune();
    const Luft luft;
    Rohrschleife s(schleifenFilter(p.rest, p.zylinderRadiusM, p.zylinderGrundM, 48000, luft, 4096), p.kesselM3, p.zylinderGrundM, 48000, luft);
    s.setzeNichtlinear(0.0);
    std::vector<double> pk(1 << 15);
    for (std::size_t i = 0; i < pk.size(); ++i)
    {
        pk[i] = s.kesselDruck();
        s.schritt(i == 0 ? 48000.0 : 0.0);  // ein Flussstoss 1 m³/s·Takt
    }
    const std::vector<double> soll = registerSpitzen(p, 0.0, 600.0);
    REQUIRE(soll.size() >= 6);
    for (std::size_t n = 1; n < 6; ++n)
    {
        double beste = 0.0, wert = 0.0;
        for (double f = soll[n] * 0.95; f <= soll[n] * 1.05; f += 0.05)
        {
            std::complex<double> z(0.0, 0.0);
            for (std::size_t i = 0; i < pk.size(); ++i) z += pk[i] * std::exp(std::complex<double>(0.0, -2.0 * kPi * f * i / 48000.0));
            if (std::abs(z) > wert)
            {
                wert = std::abs(z);
                beste = f;
            }
        }
        CAPTURE(n);
        CHECK(std::abs(1200.0 * std::log2(beste / soll[n])) < 5.0);
    }
}

TEST_CASE("InstrumentModels 34m-2 IC test_blech: Posaune trifft jede vierte Note bei pp, mf, ff auf ±10 Cent und schwingt")
{
    const BlechSpiel& p = posaune();
    for (int note = p.noteMin + 1; note <= p.noteMax - 4; note += 4)
        for (const double e : {0.0, 0.5, 1.0})
        {
            const lumi::messung::BlechTon m = lumi::messung::messeBlech(p, ton(note, e), static_cast<std::int64_t>(0.7 * 48000));
            CAPTURE(note);
            CAPTURE(e);
            REQUIRE(m.schwingt);
            CHECK(std::abs(1200.0 * std::log2(m.spielHz / hzVon(note))) < 10.0);
        }
}

TEST_CASE("InstrumentModels 34m-2 IC test_blech: Trompete jede dritte Note mindestens 90 % auf ±10 Cent; Ventilwechsel in der Kette")
{
    const BlechSpiel& tr = trompete();
    int getroffen = 0, gesamt = 0;
    for (int note = tr.noteMin; note <= tr.noteMax; note += 3)
        for (const double e : {0.0, 0.5, 1.0})
        {
            const lumi::messung::BlechTon m = lumi::messung::messeBlech(tr, ton(note, e), static_cast<std::int64_t>(0.7 * 48000));
            ++gesamt;
            const double c = m.schwingt ? 1200.0 * std::log2(m.spielHz / hzVon(note)) : 1e9;
            if (std::abs(c) < 10.0)
                ++getroffen;
            else
                MESSAGE("Trompete n" << note << " e" << e << ": " << c << " Cent");
        }
    MESSAGE("Trompete: " << getroffen << " von " << gesamt << " Pruefpunkten auf ±10 Cent");
    CHECK(getroffen * 10 >= gesamt * 9);
    // B♭4 (offen) → A4 (Ventil 2): der Griff wechselt sofort, die zweite Note sitzt
    BlechAnschlag a = ton(70, 0.5, 1.2);
    a.kette.push_back({0.6, 69, hzVon(69)});
    const lumi::messung::BlechTon m = lumi::messung::messeBlech(tr, a, static_cast<std::int64_t>(1.3 * 48000));
    REQUIRE(m.schwingt);
    CHECK(std::abs(1200.0 * std::log2(m.spielHz / hzVon(69))) < 15.0);
}

TEST_CASE("InstrumentModels 34m-2 IC test_blech: Posaune Kette — der Zug bewegt sich, die zweite Note sitzt; lauter mit der Staerke")
{
    const BlechSpiel& p = posaune();
    BlechAnschlag a = ton(58, 0.5, 1.2);
    a.kette.push_back({0.6, 56, hzVon(56)});  // B♭3 → A♭3: eine Lage weiter
    const lumi::messung::BlechTon m = lumi::messung::messeBlech(p, a, static_cast<std::int64_t>(1.3 * 48000));
    REQUIRE(m.schwingt);
    CHECK(std::abs(1200.0 * std::log2(m.spielHz / hzVon(56))) < 15.0);
    std::vector<float> leise, laut;
    rechneBlechTon(p, ton(58, 0.0), leise, 28800);
    rechneBlechTon(p, ton(58, 1.0), laut, 28800);
    CHECK(rms(laut) > 2.0 * rms(leise));
}

TEST_CASE("InstrumentModels 34m-2 IC test_blech: Posaune gegen Myers et al. 2012 — das Schmettern hebt den Schwerpunkt am Schallstueck")
{
    // Myers S. 681 (in IC nachgelesen): im Crescendo steigt der Schwerpunkt vor der Stuerze „from 1.5 to 4.0“, im Mundstueck
    // nur „from 1.2 to 1.6“. Geprueft: am Schallstueck steigt er staerker als im Kessel, und ohne β weniger als mit
    const BlechSpiel& p = posaune();
    const auto anstieg = [&](const BlechSpiel& s, bool kessel) {
        std::vector<float> pp, ff;
        BlechAnschlag a = ton(58, 0.0);
        a.kesselAusgeben = kessel;
        rechneBlechTon(s, a, pp, 28800);
        a.expression = 1.0;
        rechneBlechTon(s, a, ff, 28800);
        return schwerpunkt(ff, 14400, 8192) / schwerpunkt(pp, 14400, 8192);
    };
    const double schall = anstieg(p, false);
    const double kessel = anstieg(p, true);
    BlechSpiel linear = p;
    linear.beta = 0.0;
    const double ohne = anstieg(linear, false);
    MESSAGE("Schmettern: Schwerpunkt ff/pp am Schallstueck " << schall << " (linear " << ohne << "), im Kessel " << kessel
                                                             << " (Myers 2,7 bzw. 1,3)");
    CHECK(schall > kessel);
    CHECK(schall > ohne);
}

TEST_CASE("InstrumentModels 34m-2 IC test_blech: Alphorn gegen Marcinnò et al. 2026 — Spitzen der Eingangsimpedanz")
{
    const BlechSpiel& a = vorlage("alphorn").spiel;  // ungestimmt wie IC baueVorgabeAlphorn(false)
    const std::vector<double> z = registerSpitzen(a, 0.0, 600.0);
    REQUIRE(z.size() >= 6);
    // IC: die Reihe liegt ohne R1, Mundstueck und Becher rund 3 Halbtoene hoch (Befund, keine Pruefung — WARN); geprueft nur
    // die Groessenordnung (Spitze 2 innerhalb von ±300 Cent um das Ziel). Die Bohrung nach den Quellen kommt mit 34m-6
    const double ziel[] = {92.0, 139.0, 185.0, 231.0, 278.0};
    for (int i = 0; i < 5; ++i)
    {
        const double c = 1200.0 * std::log2(z[static_cast<std::size_t>(i + 1)] / ziel[i]);
        const double reihe = 1200.0 * std::log2(z[static_cast<std::size_t>(i + 1)] / z[1] / ((i + 2) / 2.0));
        MESSAGE("Alphorn Spitze " << i + 2 << ": " << z[static_cast<std::size_t>(i + 1)] << " Hz gegen " << ziel[i] << " Hz: " << c
                                  << " Cent; gegen die Reihe " << reihe << " Cent");
        WARN(std::abs(reihe) < 60.0);
        if (i == 0) CHECK(std::abs(c) < 300.0);
    }
}

TEST_CASE("InstrumentModels 34m-2 IC test_blech: Posaune Vibrato der Lippe, Growl, Daempfer dunkler")
{
    const BlechSpiel& p = posaune();
    BlechAnschlag v = ton(65, 0.5, 1.5);
    v.vibratoCent = 30.0;
    v.vibratoHz = 5.0;
    std::vector<float> mitV, ohneV;
    rechneBlechTon(p, v, mitV, 72000);
    rechneBlechTon(p, ton(65, 0.5, 1.5), ohneV, 72000);
    CHECK(mitV != ohneV);
    std::vector<double> x(mitV.begin() + 24000, mitV.begin() + 72000);
    const lumi::messung::Tonhoehe th = lumi::messung::tonhoehe(x, 48000, 200.0, 600.0);
    double lo = 1e9, hi = 0.0;
    for (const double f : th.hz)
        if (f > 0.0)
        {
            lo = std::min(lo, f);
            hi = std::max(hi, f);
        }
    CHECK(1200.0 * std::log2(hi / lo) > 5.0);
    BlechAnschlag g = ton(53, 0.7, 0.8);
    g.growl = true;
    std::vector<float> mitG, ohneG;
    rechneBlechTon(p, g, mitG, 38400);
    rechneBlechTon(p, ton(53, 0.7, 0.8), ohneG, 38400);
    CHECK(mitG != ohneG);
    BlechAnschlag d = ton(58, 0.7);
    d.daempfer = 1;  // Cup
    std::vector<float> mitD, ohneD;
    rechneBlechTon(p, d, mitD, 28800);
    rechneBlechTon(p, ton(58, 0.7), ohneD, 28800);
    CHECK(rms(mitD) < rms(ohneD));
}

TEST_CASE("InstrumentModels 34m-2 IC test_blech: Posaune Wah-Wah am Harmon — die Hand schliesst und oeffnet, der Pegel folgt")
{
    const BlechSpiel& p = posaune();
    REQUIRE(p.daempfer.size() >= 3);
    REQUIRE(p.daempfer[2].restZu > 0.0);
    BlechAnschlag a = ton(58, 0.7, 1.2);
    a.daempfer = 2;  // Harmon
    a.wah = {{0.0, 0.0}, {0.55, 0.0}, {0.6, 1.0}};
    std::vector<float> mit, ohne;
    rechneBlechTon(p, a, mit, static_cast<std::int64_t>(1.2 * 48000));
    BlechAnschlag b = a;
    b.wah.clear();
    rechneBlechTon(p, b, ohne, static_cast<std::int64_t>(1.2 * 48000));
    const auto pegel = [](const std::vector<float>& t, double von, double bis) {
        double e = 0.0;
        const auto i0 = static_cast<std::size_t>(von * 48000), i1 = static_cast<std::size_t>(bis * 48000);
        for (std::size_t i = i0; i < i1; ++i) e += double(t[i]) * t[i];
        return 10.0 * std::log10(e / static_cast<double>(i1 - i0) + 1e-30);
    };
    const double zu = pegel(mit, 0.35, 0.55), offenP = pegel(mit, 0.85, 1.05), stets = pegel(ohne, 0.85, 1.05);
    MESSAGE("Posaune Harmon Wah-Wah: zu " << zu << " dB, offen " << offenP << " dB (ohne Wah " << stets << " dB)");
    CHECK(offenP - zu > 3.0);
    CHECK(std::abs(offenP - stets) < 1.5);
}

TEST_CASE("InstrumentModels 34m-2 IC test_blech: Determinismus ueber Threads, innere Groesse mouthpiecePressure")
{
    const BlechSpiel& p = posaune();
    const BlechSpiel& al = alphorn();
    std::vector<std::vector<float>> a(2), b(2);
    const auto rechne = [&](std::size_t i, std::vector<float>& t) { rechneBlechTon(i == 0 ? p : al, ton(i == 0 ? 58 : 57, 0.5), t, 28800); };
    for (std::size_t i = 0; i < 2; ++i) rechne(i, a[i]);
    parallelJe(2, [&](std::size_t i) { rechne(i, b[i]); }, 2);
    for (std::size_t i = 0; i < 2; ++i) CHECK(a[i] == b[i]);
    // die innere Groesse ueber den Kern: der Druck im Kessel je Frame, gleich dem Ausgang mit `kesselAusgeben` vor der Ausblende
    std::vector<std::string> fehler;
    const std::shared_ptr<const Tonkern> k = kerne().erzeuge(kKernName, gestimmteWerte(vorlage("trombone"), true), &fehler);
    REQUIRE(k != nullptr);
    Tonauftrag auftrag = einzelnote(58, hzVon(58), 0, 19200, kFrames, 48000.0);
    Innere innere;
    innere.gewuenscht = {std::string(kInnererKessel)};
    std::vector<float> t;
    k->rechne(auftrag, t, &innere);
    REQUIRE(innere.ergebnis.size() == 1);
    const std::vector<double>& kessel = innere.ergebnis.front().werte;
    REQUIRE(kessel.size() == static_cast<std::size_t>(kFrames));
    BlechAnschlag ka = anschlagAus(auftrag);
    ka.kesselAusgeben = true;
    std::vector<float> kt;
    rechneBlechTon(p, ka, kt, kFrames);
    for (std::size_t i = 0; i + 240 < kessel.size(); i += 997) CHECK(kt[i] == static_cast<float>(kessel[i] / p.ausgangBezug));
}

namespace
{

/// Der zweite Beleg (BS1 a): IC `stimme` unter MSVC (`werte/blech_stimmung_ic.txt`), je IC-Name und Kurve die Punkte.
const std::map<std::string, std::map<std::string, std::vector<NotenWert>>>& icStimmung()
{
    static const auto s = [] {
        std::map<std::string, std::map<std::string, std::vector<NotenWert>>> r;
        std::ifstream f(std::filesystem::path(__FILE__).parent_path() / "werte" / "blech_stimmung_ic.txt");
        std::string zeile;
        while (std::getline(f, zeile))
        {
            std::istringstream z(zeile);
            std::string art, name, welche, hex;
            int note = 0;
            z >> art >> name >> welche >> note >> hex;
            if (art == "kurve") r[name][welche].push_back(NotenWert{note, ausHex(hex)});
        }
        return r;
    }();
    return s;
}

/// Eine Stimmung gegen den zweiten Beleg Punkt fuer Punkt Bit fuer Bit (BS1 a); gegen `Stimmung.inc` (`blech_ic.txt`) nur
/// gemeldet: groesste Abweichung relativ, Warnung ueber 1e-7 oder bei anderer Schwelle.
void pruefeStimmung(const std::string& icName, const lumi::messung::BlechStimmung& st)
{
    CAPTURE(icName);
    REQUIRE(icStimmung().count(icName) == 1);
    const auto& k = icStimmung().at(icName);
    const auto& inc = icBeleg().kurven.at(icName);
    const struct
    {
        const char* name;
        const Kurve* kurve;
    } kurven[] = {{"lippeJeNote", &st.lippe}, {"lippeJeNoteLeise", &st.lippeLeise}, {"lippeJeNoteLaut", &st.lippeLaut},
                  {"zugJeNote", &st.zug}, {"schwelleJeNote", &st.schwelle}};
    for (const auto& kv : kurven)
    {
        CAPTURE(kv.name);
        CHECK(kv.kurve->punkte == k.at(kv.name));
        const std::vector<NotenWert>& a = inc.at(kv.name);
        double groesst = 0.0;
        if (a.size() == kv.kurve->punkte.size())
            for (std::size_t i = 0; i < a.size(); ++i)
                groesst = std::max(groesst, std::abs(kv.kurve->punkte[i].wert - a[i].wert) / std::max(std::abs(a[i].wert), 1e-300));
        MESSAGE(icName << " " << kv.name << " gegen Stimmung.inc: groesste Abweichung relativ " << groesst);
        WARN(groesst <= (std::string(kv.name) == "schwelleJeNote" ? 0.0 : 1e-7));
    }
}

}  // namespace

TEST_CASE("InstrumentModels 34m-3 Stimmer lipReed: Posaune Bit fuer Bit wie IC, Bezug, Waechter fuer veraltete Werte")
{
    const std::vector<std::string> fuenf = {std::string(kLippe), std::string(kLippeLeise), std::string(kLippeLaut), std::string(kZug),
                                            std::string(kSchwelle)};
    REQUIRE(lumi::messung::stimmerFuer(lumi::messung::stimmer(), kKernName) != nullptr);
    Werte w = werteAus(vorlage("trombone").spiel);
    const auto beginn = std::chrono::steady_clock::now();
    const lumi::messung::StimmBericht b = lumi::messung::stimmeUndNormiere(kerne(), lumi::messung::stimmer(), kKernName, w, true, true);
    const double dauer = std::chrono::duration<double>(std::chrono::steady_clock::now() - beginn).count();
    MESSAGE("Posaune gestimmt und normiert in " << dauer << " s auf " << poolThreads() << " Threads (38 Tasten)");
    CHECK_MESSAGE(b.fehler.empty(), (b.fehler.empty() ? std::string() : b.fehler.front()));
    CHECK(b.gestimmt == fuenf);
    REQUIRE(b.mitBezug);
    // der Bezug folgt aus der Stimmung: mit den Kurven von Windows nicht Bit fuer Bit der Bezug aus Stimmung.inc
    const double lv = ausHex(icBeleg().bezugLv.at("Posaune"));
    MESSAGE("Bezug " << b.bezug << " gegen bezugLv (Stimmung.inc) " << lv);
    CHECK(std::abs(b.bezug / lv - 1.0) < 1e-6);
    pruefeStimmung("Posaune", lumi::messung::BlechStimmung{w.kurve(kLippe), w.kurve(kLippeLeise), w.kurve(kLippeLaut), w.kurve(kZug),
                                                           w.kurve(kSchwelle)});
    CHECK(richteWerte(kernTyp().tafel, w).empty());
    // der Waechter (IK2-11 a): frisch gestimmt nichts veraltet, der Bezug passt
    CHECK(lumi::messung::veralteteWerte(kerne(), kKernName, w).empty());
    CHECK_FALSE(lumi::messung::bezugVeraltet(kerne(), kKernName, w));
    // absichtlich veraltet: eine Eingabe der Lippe geaendert — alle fuenf gestimmten Werte melden sich
    Werte alt = w;
    alt.setze("lipMass", alt.zahl("lipMass") * 1.5);
    CHECK(lumi::messung::veralteteWerte(kerne(), kKernName, alt) == fuenf);
    // ein fremder Abdruck an einem gestimmten Wert genuegt
    Werte fremd = w;
    fremd.merkeAbdruck(std::string(kSchwelle), "0000");
    CHECK(lumi::messung::veralteteWerte(kerne(), kKernName, fremd) == std::vector<std::string>{std::string(kSchwelle)});
    // ein falscher Bezug faellt auf
    Werte bezug = w;
    bezug.setze(std::string(kBezug), b.bezug * 1.01);
    CHECK(lumi::messung::bezugVeraltet(kerne(), kKernName, bezug));
}

TEST_CASE("InstrumentModels 34m-3 Stimmer lipReed: alle drei Bit fuer Bit wie IC stimme unter MSVC (LUMIVIZ_34M_STIMMEN=1)")
{
    const char* e = std::getenv("LUMIVIZ_34M_STIMMEN");
    if (e == nullptr || std::string(e) != "1")
    {
        MESSAGE("LUMIVIZ_34M_STIMMEN=1 stimmt alle drei Instrumente am Modell (rund 1 min; die Posaune laeuft immer, im Fall davor)");
        return;
    }
    double gesamt = 0.0;
    for (const Vorlage& v : vorlagen())
    {
        const auto beginn = std::chrono::steady_clock::now();
        const lumi::messung::BlechStimmung st = lumi::messung::blechStimmung(v.spiel);
        const double dauer = std::chrono::duration<double>(std::chrono::steady_clock::now() - beginn).count();
        gesamt += dauer;
        MESSAGE(v.name << ": " << (v.spiel.noteMax - v.spiel.noteMin + 1) << " Tasten in " << dauer << " s");
        pruefeStimmung(v.spiel.name, st);
        if (const char* datei = std::getenv("LUMIVIZ_34M_STIMMEN_DATEI"))
        {
            // die Kurven im Format von werte/blech_ic.txt, zum Vergleich mit IC
            std::ofstream aus(std::string(datei) + "_" + v.name + ".txt");
            const auto kurve = [&](const char* name, const Kurve& k) {
                for (const NotenWert& p : k.punkte)
                {
                    char z[160];
                    std::snprintf(z, sizeof z, "kurve %s %s %d %s %.17g\n", v.spiel.name.c_str(), name, p.note, hexVon(p.wert).c_str(), p.wert);
                    aus << z;
                }
            };
            kurve("lippeJeNote", st.lippe);
            kurve("lippeJeNoteLeise", st.lippeLeise);
            kurve("lippeJeNoteLaut", st.lippeLaut);
            kurve("zugJeNote", st.zug);
            kurve("schwelleJeNote", st.schwelle);
        }
    }
    MESSAGE("alle drei in " << gesamt << " s auf " << poolThreads() << " Threads");
}
