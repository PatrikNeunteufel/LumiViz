/**
 ****************************************************************************************
 * @file   test_InstrumentModelsBlechBindung.cpp
 * @brief  InstrumentModels, Stufe 34m-10h: gebundene Noten am Kern `lipReed` (Klasse 7) — die Kette als ein Ton
 *         (docs/modellierung/lippe-rohr/2026-12-20_S294_herleitung_bindung.md, Teilplan §9)
 *
 * @author Patrik Neunteufel
 * @date   Dezember 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton. Gestimmt wie ausgeliefert: die Kurven aus `werte/blech_ic.txt`.
 *
 * - **34m-10h-1:** Staerke und Rest je Glied (`KettenNote::stufe`), ein Schub und eine laufende Expression ueber die Kette, ein
 *   Triller; und die Schwellen der Herleitung an ihren 87 Paaren bei drei Staerken (Messkette `InstrumentMeasure/Bindung`),
 *   jede zweite Note gegen dieselbe Note allein. `LUMIVIZ_34M10H_MESSUNG=<datei.md>` schreibt jeden Lauf.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/Bindung.hpp"
#include "InstrumentModels/blech/BlechKern.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace lumi::kern;
using namespace lumi::kern::blech;

namespace
{

constexpr int kRate = 48000;

double cent(double a, double b) { return a > 0.0 && b > 0.0 ? 1200.0 * std::log2(a / b) : 1e9; }

/// Die gestimmten Kurven aus `werte/blech_ic.txt` (Zeilen `kurve <instrument> <wert> <note> <hex> …`).
const std::map<std::string, std::map<std::string, Kurve>>& gestimmteKurven()
{
    static const auto alle = [] {
        std::map<std::string, std::map<std::string, Kurve>> r;
        std::ifstream f(std::filesystem::path(__FILE__).parent_path() / "werte" / "blech_ic.txt");
        std::string zeile;
        while (std::getline(f, zeile))
        {
            std::istringstream z(zeile);
            std::string art, name, welche, hex;
            int note = 0;
            if (!(z >> art >> name >> welche >> note >> hex) || art != "kurve") continue;
            const std::uint64_t bits = std::stoull(hex, nullptr, 16);
            double wert = 0.0;
            std::memcpy(&wert, &bits, sizeof wert);
            Kurve& k = r[name][welche];
            k.belegkraft = Belegkraft::Rechnung;
            k.herkunft = "werte/blech_ic.txt";
            k.punkte.push_back(NotenWert{note, wert});
        }
        return r;
    }();
    return alle;
}

/// Ein Instrument gestimmt, Bezug 1 (der Ausgang in Pa).
const BlechSpiel& gestimmt(const std::string& name)
{
    static const std::map<std::string, BlechSpiel> alle = [] {
        std::map<std::string, BlechSpiel> r;
        for (const Vorlage& v : vorlagen())
        {
            Werte w = werteVon(v);
            for (const auto& [welche, kurve] : gestimmteKurven().at(v.name)) w.setze(welche, kurve);
            w.setze(std::string(kBezug), 1.0);
            const std::vector<std::string> f = richteWerte(kernTyp().tafel, w);
            REQUIRE_MESSAGE(f.empty(), v.name << ": " << (f.empty() ? std::string() : f.front()));
            r.emplace(v.name, spielAus(w));
        }
        return r;
    }();
    return alle.at(name);
}

struct Ton
{
    std::vector<double> schall, kessel;
};

Ton rechne(const BlechSpiel& s, const BlechAnschlag& a, double dauerS)
{
    BlechInnen innen;
    innen.kesselMerken = true;
    std::vector<float> mono;
    rechneBlechTon(s, a, mono, static_cast<std::int64_t>(std::llround(dauerS * kRate)), &innen);
    return {std::vector<double>(mono.begin(), mono.end()), std::move(innen.kessel)};
}

Frames frames(double s) { return static_cast<Frames>(std::llround(s * kRate)); }

/// Ein Auftrag aus Noten (Beginn in s, Taste, Stufe der Note oder ohne), jede bis zum Beginn der naechsten, die letzte bis `endeS`.
struct AuftragNote
{
    double abS;
    int note;
    std::optional<int> stufe;
};
Tonauftrag ketteAus(const BlechSpiel& s, const std::vector<AuftragNote>& noten, double endeS, int stufe, double dauerS)
{
    Tonauftrag a;
    a.rate = kRate;
    a.stufe = stufe;
    a.frames = frames(dauerS);
    for (std::size_t i = 0; i < noten.size(); ++i)
    {
        KettenNote n;
        n.beginn = frames(noten[i].abS);
        n.ende = frames(i + 1 < noten.size() ? noten[i + 1].abS : endeS);
        n.note = noten[i].note;
        n.hz = zieltonHz(s, noten[i].note);
        n.bindung = i == 0 ? Bindung::Neu : Bindung::Legato;
        n.stufe = noten[i].stufe;
        a.noten.push_back(n);
    }
    REQUIRE(pruefeAuftrag(a).empty());
    return a;
}

Ton rechneAuftrag(const BlechSpiel& s, const Tonauftrag& a) { return rechne(s, anschlagAus(a, s), static_cast<double>(a.frames) / kRate); }

/// Die Paare der Herleitung S294 (§4): je Instrument, beide Richtungen je Zeile `a>b`.
const std::map<std::string, std::string>& paareText()
{
    static const std::map<std::string, std::string> p = {
        {"trombone", "46>53,53>46,53>58,58>53,58>62,62>58,62>65,65>62,65>68,68>65,58>65,65>58,46>58,58>46,58>57,57>58,58>56,56>58,58>54,54>58,"
                     "53>52,52>53,53>48,48>53,62>59,59>62,58>60,60>58,57>62,62>57,46>34,34>46"},
        {"trumpet", "58>65,65>58,65>70,70>65,70>74,74>70,74>77,77>74,77>82,82>77,58>70,70>58,70>68,68>70,70>69,69>70,65>67,67>65,72>74,74>72,"
                    "60>62,62>60,63>65,65>63"},
        {"alphorn", "42>49,49>42,49>54,54>49,54>58,58>54,58>61,61>58,61>64,64>61,64>66,66>64,66>68,68>66,68>70,70>68,70>72,72>70,72>73,73>72,"
                    "73>74,74>73,76>77,77>76,54>66,66>54,61>66,66>61,61>70,70>66,61>68"},
    };
    return p;
}

std::vector<std::pair<int, int>> paareVon(const std::string& name)
{
    std::vector<std::pair<int, int>> r;
    std::istringstream z(paareText().at(name));
    std::string t;
    while (std::getline(z, t, ',')) r.emplace_back(std::atoi(t.c_str()), std::atoi(t.c_str() + t.find('>') + 1));
    return r;
}

double medianVon(std::vector<double> v)
{
    std::sort(v.begin(), v.end());
    return v.empty() ? 0.0 : v[v.size() / 2];
}

}  // namespace

TEST_CASE("InstrumentModels 34m-10h-1 Kern lipReed: Staerke und Rest je Note einer Kette, jede wie die Note allein (KettenNote::stufe)")
{
    const struct
    {
        const char* name;
        int n1, n2;
        double ab, dauer;
    } faelle[] = {{"trombone", 58, 62, 1.2, 2.8}, {"trumpet", 65, 70, 1.0, 2.4}, {"alphorn", 61, 66, 2.0, 4.6}};
    for (const auto& f : faelle)
    {
        CAPTURE(f.name);
        const BlechSpiel& s = gestimmt(f.name);
        // ohne Angabe gilt die Stufe des Auftrags: Abtastwert fuer Abtastwert wie ausdruecklich angegeben
        const Ton ohne = rechneAuftrag(s, ketteAus(s, {{0.0, f.n1, {}}, {f.ab, f.n2, {}}}, f.dauer, -6, 0.6));
        const Ton mit = rechneAuftrag(s, ketteAus(s, {{0.0, f.n1, -6}, {f.ab, f.n2, -6}}, f.dauer, 0, 0.6));
        CHECK(ohne.schall == mit.schall);
        // leise → laut, laut → leise, und unter die Dynamik der Taste (der Rest als Pegel, BD3 a)
        for (const auto& [st1, st2] : std::vector<std::pair<int, int>>{{-14, -2}, {-2, -14}, {-4, -34}})
        {
            CAPTURE(st1);
            CAPTURE(st2);
            const Ton k = rechneAuftrag(s, ketteAus(s, {{0.0, f.n1, st1}, {f.ab, f.n2, st2}}, f.dauer, 0, f.dauer));
            const Ton allein = rechneAuftrag(s, ketteAus(s, {{0.0, f.n2, st2}}, f.dauer, 0, f.dauer));
            const double f1 = zieltonHz(s, f.n1), f2 = zieltonHz(s, f.n2);
            const lumi::messung::BindungMass m = lumi::messung::messeBindung(k.schall, k.kessel, kRate, f.ab, f1, f2);
            const lumi::messung::Endton e = lumi::messung::messeEnde(allein.schall, allein.kessel, kRate, f1, f2);
            MESSAGE(std::string(f.name) << " " << f.n1 << " → " << f.n2 << ", Stufe " << st1 << " → " << st2 << " dB: Pegel gegen die Note allein "
                                        << m.pegel2Db - e.pegelDb << " dB, Ton " << cent(m.hz2, e.hz) << " Cent, Mulde " << m.muldeDb << " dB");
            CHECK(std::abs(m.pegel2Db - e.pegelDb) <= 1.0);
            CHECK(std::abs(cent(m.hz2, e.hz)) <= 15.0);
        }
    }
}

TEST_CASE("InstrumentModels 34m-10h-1 Kern lipReed: Expression und Atem laufen ueber die Kette, ein Schub an der Kurve jeder Taste")
{
    const BlechSpiel& s = gestimmt("trumpet");
    const double ab = 1.0, dauer = 2.4;
    const auto mitSpuren = [&](Tonauftrag a, const std::vector<std::pair<double, double>>& expression, const std::vector<std::pair<double, double>>& atem) {
        for (const auto& [name, punkte] : {std::pair{std::string(spur::kExpression), expression}, std::pair{std::string(kSpurAtem), atem}})
        {
            if (punkte.empty()) continue;
            Spur sp{name, {}};
            for (const auto& [t, w] : punkte) sp.punkte.push_back({frames(t), w});
            a.spuren.push_back(std::move(sp));
        }
        return a;
    };
    // die Stufen ueber der Dynamik der Tasten (4,7 und 5,2 dB) — darunter waere die Staerke 0 und die Spuren ohne Wirkung
    const Tonauftrag kette = ketteAus(s, {{0.0, 65, 0}, {ab, 70, -2}}, dauer, 0, dauer);
    const Tonauftrag allein = ketteAus(s, {{0.0, 70, -2}}, dauer, 0, dauer);
    const struct
    {
        const char* name;
        std::vector<std::pair<double, double>> expression, atem;
    } faelle[] = {{"Expression laeuft 1 → 0,5", {{0.2, 1.0}, {1.8, 0.5}}, {}},
                  {"Atem laeuft 0,6 → 1", {}, {{0.2, 0.6}, {1.8, 1.0}}},
                  {"Schub 1 → 1,8", {}, {{0.2, 1.0}, {1.8, 1.8}}},
                  {"Schub fest 1,5", {}, {{0.0, 1.5}}}};
    std::vector<double> pegel;
    for (const auto& f : faelle)
    {
        CAPTURE(f.name);
        const Ton k = rechneAuftrag(s, mitSpuren(kette, f.expression, f.atem));
        const Ton a = rechneAuftrag(s, mitSpuren(allein, f.expression, f.atem));
        const double f1 = zieltonHz(s, 65), f2 = zieltonHz(s, 70);
        const lumi::messung::BindungMass m = lumi::messung::messeBindung(k.schall, k.kessel, kRate, ab, f1, f2);
        const lumi::messung::Endton e = lumi::messung::messeEnde(a.schall, a.kessel, kRate, f1, f2);
        MESSAGE(std::string(f.name) << ": Pegel " << m.pegel2Db << " dB, gegen die Note allein " << m.pegel2Db - e.pegelDb << " dB, Ton " << cent(m.hz2, e.hz) << " Cent");
        pegel.push_back(m.pegel2Db);
        CHECK(std::abs(m.pegel2Db - e.pegelDb) <= 1.0);
        CHECK(std::abs(cent(m.hz2, e.hz)) <= 15.0);
    }
    CHECK(pegel[1] > pegel[0] + 1.0);  // der volle Atem lauter als die halbe Expression, der Schub darueber
    CHECK(pegel[2] > pegel[1] + 0.5);
    // ein Verlauf, der ueber die ganze Kette gleich bleibt, klingt wie der feste Wert
    const Ton fest = rechneAuftrag(s, mitSpuren(kette, {{0.0, 0.7}}, {}));
    const Ton gleich = rechneAuftrag(s, mitSpuren(kette, {{0.0, 0.7}, {2.0, 0.7}}, {}));
    double groesste = 0.0, betrag = 0.0;
    for (std::size_t i = 0; i < fest.schall.size(); ++i)
    {
        groesste = std::max(groesste, std::abs(fest.schall[i] - gleich.schall[i]));
        betrag = std::max(betrag, std::abs(fest.schall[i]));
    }
    CHECK(groesste <= 1e-6 * betrag);
}

TEST_CASE("InstrumentModels 34m-10h-1 Kern lipReed: ein Triller aus kurzen gebundenen Noten bleibt stehen, Zug und Ventile folgen")
{
    // die Zeit der Hand an den abgelesenen Wegen (Ekdahl 2001 Abb. 5.4: 0,43 m; Kemp u. a. 2015 Abb. 2: 0,30 m)
    const BlechSpiel& p = gestimmt("trombone");
    CHECK(handZeitS(p, 0.86) == doctest::Approx(0.364).epsilon(0.01));
    CHECK(handZeitS(p, -0.60) == doctest::Approx(0.304).epsilon(0.01));
    CHECK(handZeitS(p, 0.0) == 0.0);
    // Wechsel dichter als die Uebergaenge (200 ms Druck, bis 160 ms Zug): der Ton steht zwischen den Noten und kommt am Ende an
    const struct
    {
        const char* name;
        int n1, n2;
        double notenS;
    } faelle[] = {{"trumpet", 70, 72, 0.08}, {"trombone", 70, 72, 0.10}, {"alphorn", 70, 72, 0.10}};
    for (const auto& f : faelle)
    {
        CAPTURE(f.name);
        const BlechSpiel& s = gestimmt(f.name);
        std::vector<AuftragNote> noten;
        const int anzahl = 12;
        const double vorlauf = 0.8;
        for (int k = 0; k <= anzahl; ++k) noten.push_back({k == 0 ? 0.0 : vorlauf + f.notenS * (k - 1), k % 2 == 0 ? f.n1 : f.n2, {}});
        const double letzte = noten.back().abS, dauer = letzte + 1.2;
        const Ton t = rechneAuftrag(s, ketteAus(s, noten, dauer, -8, dauer));
        const Ton allein = rechneAuftrag(s, ketteAus(s, {{0.0, f.n1, {}}}, dauer, -8, dauer));
        const double f1 = zieltonHz(s, f.n1), f2 = zieltonHz(s, f.n2);
        const lumi::messung::Endton a = lumi::messung::messeEnde(t.schall, t.kessel, kRate, f1, f2);
        const lumi::messung::Endton b = lumi::messung::messeEnde(allein.schall, allein.kessel, kRate, f1, f2);
        // der leiseste Abschnitt von 30 ms im Triller gegen den Dauerton
        double leisester = 1e9;
        for (double ab = vorlauf; ab + 0.03 < letzte; ab += 0.01)
        {
            double e = 0.0;
            for (Frames i = frames(ab); i < frames(ab + 0.03); ++i) e += t.schall[static_cast<std::size_t>(i)] * t.schall[static_cast<std::size_t>(i)];
            leisester = std::min(leisester, 10.0 * std::log10(e / static_cast<double>(frames(0.03)) + 1e-30) - b.pegelDb);
        }
        MESSAGE(std::string(f.name) << " Triller " << f.n1 << " / " << f.n2 << " je " << f.notenS * 1e3 << " ms: leisester Abschnitt " << leisester
                                    << " dB, Ende " << a.pegelDb - b.pegelDb << " dB, " << cent(a.hz, b.hz) << " Cent");
        CHECK(leisester > -23.0);
        CHECK(std::abs(a.pegelDb - b.pegelDb) <= 1.0);
        CHECK(std::abs(cent(a.hz, b.hz)) <= 15.0);
    }
}

TEST_CASE("InstrumentModels 34m-10h-1 Waechter: die 87 Paare der Herleitung S294 binden ohne falschen Ton und ohne Abriss (LUMIVIZ_34M10H_MESSUNG=<datei.md>)")
{
    const char* ziel = std::getenv("LUMIVIZ_34M10H_MESSUNG");
    std::ostringstream md;
    md << "| Instrument | Paar | e | Mulde dB | u-10 ms | u-20 ms | an ms | steht ms | Spitze dB | Sprung dB | Ton gegen allein, Cent | Pegel gegen allein, dB |\n"
          "|---|---|---|---|---|---|---|---|---|---|---|---|\n";
    const double staerken[] = {0.2, 0.5, 0.9};
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        CAPTURE(name);
        const BlechSpiel& s = gestimmt(name);
        const bool modal = s.resonator == Resonator::Modal;
        const double ab = modal ? 2.5 : 1.5, dauer = modal ? 5.0 : 3.0;
        struct Lauf
        {
            int n1 = 0, n2 = 0;
            double e = 0.0;
            lumi::messung::BindungMass m;
            lumi::messung::Endton allein;
        };
        std::vector<Lauf> laeufe;
        for (const auto& [n1, n2] : paareVon(name))
            for (const double e : staerken) laeufe.push_back({n1, n2, e, {}, {}});
        // die Noten allein je Taste und Staerke einmal (gleich lang wie in der Kette bis zum Ende)
        std::map<std::pair<int, double>, Ton> allein;
        for (const Lauf& l : laeufe) allein[{l.n2, l.e}];
        std::vector<std::map<std::pair<int, double>, Ton>::iterator> offen;
        for (auto it = allein.begin(); it != allein.end(); ++it) offen.push_back(it);
        const auto anschlag = [&](std::vector<Glied> kette, double e) {
            BlechAnschlag a;
            a.kette = std::move(kette);
            a.expression = e;
            a.haltenS = dauer + 1.0;
            a.rate = kRate;
            return a;
        };
        parallelJe(offen.size(), [&](std::size_t i) {
            const auto& [note, e] = offen[i]->first;
            offen[i]->second = rechne(s, anschlag({{0.0, note, zieltonHz(s, note)}}, e), dauer);
        });
        parallelJe(laeufe.size(), [&](std::size_t i) {
            Lauf& l = laeufe[i];
            const double f1 = zieltonHz(s, l.n1), f2 = zieltonHz(s, l.n2);
            const Ton t = rechne(s, anschlag({{0.0, l.n1, f1}, {ab, l.n2, f2}}, l.e), dauer);
            l.m = lumi::messung::messeBindung(t.schall, t.kessel, kRate, ab, f1, f2);
            const Ton& a = allein.at({l.n2, l.e});
            l.allein = lumi::messung::messeEnde(a.schall, a.kessel, kRate, f1, f2);
        });
        std::vector<double> mulden, anAuf, anAb;
        double tiefste = 0.0, anMax = 0.0, sprungMax = -1e9, tonMax = 0.0, pegelMax = 0.0;
        for (const Lauf& l : laeufe)
        {
            CAPTURE(l.n1);
            CAPTURE(l.n2);
            CAPTURE(l.e);
            const double ton = cent(l.m.hz2, l.allein.hz), pegel = l.m.pegel2Db - l.allein.pegelDb;
            char z[300];
            std::snprintf(z, sizeof z, "| %s | %d→%d | %.1f | %.1f | %.0f | %.0f | %.0f | %.0f | %+.1f | %+.1f | %+.1f | %+.2f |\n", name.c_str(), l.n1, l.n2,
                          l.e, l.m.muldeDb, l.m.unter10Ms, l.m.unter20Ms, l.m.anMs, l.m.stehtMs, l.m.spitzeDb, l.m.sprungDb, ton, pegel);
            md << z;
            CHECK(std::abs(ton) <= 15.0);
            CHECK_FALSE(l.m.abriss());
            CHECK(l.m.muldeDb >= -23.0);
            CHECK(std::abs(pegel) <= 1.0);
            mulden.push_back(l.m.muldeDb);
            tiefste = std::min(tiefste, l.m.muldeDb);
            sprungMax = std::max(sprungMax, l.m.sprungDb);
            tonMax = std::max(tonMax, std::abs(ton));
            pegelMax = std::max(pegelMax, std::abs(pegel));
            // bekannte Abweichung: der 2. Naturton des Alphorns (Taste 42) schwingt langsam ein — gemessen S294 bis 1,2 s auf ihn,
            // 0,19 s von ihm
            const bool zweiter = modal && (l.n1 == 42 || l.n2 == 42);
            CHECK(l.m.anMs >= 0.0);
            if (zweiter)
                CHECK(l.m.anMs <= (l.n2 == 42 ? 1300.0 : 200.0));
            else
            {
                CHECK(l.m.anMs <= (name == "trumpet" ? 40.0 : 150.0));
                anMax = std::max(anMax, l.m.anMs);
                (l.n2 > l.n1 ? anAuf : anAb).push_back(l.m.anMs);
            }
            CHECK(l.m.sprungDb <= 20.0);
        }
        const double median = medianVon(mulden);
        CHECK(median >= -10.0);
        MESSAGE(name << ": " << laeufe.size() << " Laeufe, Mulde Median " << median << " / tiefste " << tiefste << " dB, an Median auf " << medianVon(anAuf)
                     << " / ab " << medianVon(anAb) << " / groesste " << anMax << " ms, Sprung groesster " << sprungMax << " dB, Ton hoechstens " << tonMax
                     << " Cent, Pegel hoechstens " << pegelMax << " dB neben der Note allein");
    }
    if (ziel && *ziel)
    {
        std::ofstream f(ziel, std::ios::binary);
        f << md.str();
        REQUIRE(f.good());
        MESSAGE("geschrieben: " << std::string(ziel));
    }
}
