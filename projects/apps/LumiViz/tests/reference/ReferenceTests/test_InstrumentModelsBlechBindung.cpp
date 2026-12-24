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
 *   jede zweite Note gegen dieselbe Note allein. `LUMIVIZ_34M10H_MESSUNG=<datei.md>` haengt jeden Lauf an die Datei.
 * - **34m-10h-2:** die Bindung je Note (BH1 a, BH3 a) — *Soft tongue* gegen die Mulden der Herleitung, der leichte Stoss der
 *   Posaune im *Legato*, *Slide* ueber den Zug und ueber die Lippe; der Abriss des Lippenglissandos in der Tiefe als bekannte
 *   Abweichung mit Wert.
 * - **34m-10h-5 (S297, BH4 a):** alle 192 Ventilpaare der Trompete bis zur grossen Terz im Leisen — der Einbruch nach dem
 *   Wechsel. Die 24 Paare der Herleitung enthielten die betroffenen nicht.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPfade.hpp"
#include "InstrumentCore/Strike.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/Slur.hpp"
#include "InstrumentModels/brass/BrassCore.hpp"

#include <algorithm>
#include <chrono>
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

using namespace lumi::core_models;
using namespace lumi::core_models::brass;

namespace
{

constexpr int kRate = 48000;

double cent(double a, double b) { return a > 0.0 && b > 0.0 ? 1200.0 * std::log2(a / b) : 1e9; }

/// Die gestimmten Kurven aus `werte/blech_ic.txt` (Zeilen `kurve <instrument> <wert> <note> <hex> …`).
const std::map<std::string, std::map<std::string, Curve>>& gestimmteKurven()
{
    static const auto alle = [] {
        std::map<std::string, std::map<std::string, Curve>> r;
        std::ifstream f(testpfade::ordner() / "werte" / "blech_ic.txt");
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
            Curve& k = r[name][welche];
            k.evidenceLevel = EvidenceLevel::Calculation;
            k.origin = "werte/blech_ic.txt";
            k.points.push_back(NoteValue{note, wert});
        }
        return r;
    }();
    return alle;
}

/// Ein Instrument gestimmt, Bezug 1 (der Ausgang in Pa).
const BrassPerformance& gestimmt(const std::string& name)
{
    static const std::map<std::string, BrassPerformance> alle = [] {
        std::map<std::string, BrassPerformance> r;
        for (const Preset& v : presets())
        {
            Values w = valuesOf(v);
            for (const auto& [welche, kurve] : gestimmteKurven().at(v.name)) w.set(welche, kurve);
            w.set(std::string(kReference), 1.0);
            const std::vector<std::string> f = sanitizeValues(coreType().table, w);
            REQUIRE_MESSAGE(f.empty(), v.name << ": " << (f.empty() ? std::string() : f.front()));
            r.emplace(v.name, performanceFrom(w));
        }
        return r;
    }();
    return alle.at(name);
}

struct Ton
{
    std::vector<double> schall, kessel;
};

Ton rechne(const BrassPerformance& s, const BrassStroke& a, double dauerS)
{
    BrassInner innen;
    innen.rememberCup = true;
    std::vector<float> mono;
    computeBrassTone(s, a, mono, static_cast<std::int64_t>(std::llround(dauerS * kRate)), &innen);
    return {std::vector<double>(mono.begin(), mono.end()), std::move(innen.cup)};
}

Frames frames(double s) { return static_cast<Frames>(std::llround(s * kRate)); }

/// Ein Auftrag aus Noten (Beginn in s, Taste, Stufe der Note oder ohne), jede bis zum Beginn der naechsten, die letzte bis `endeS`.
struct AuftragNote
{
    double abS;
    int note;
    std::optional<int> stufe;
};
ToneJob ketteAus(const BrassPerformance& s, const std::vector<AuftragNote>& noten, double endeS, int stufe, double dauerS)
{
    ToneJob a;
    a.rate = kRate;
    a.velocityLevel = stufe;
    a.frames = frames(dauerS);
    for (std::size_t i = 0; i < noten.size(); ++i)
    {
        ChainNote n;
        n.start = frames(noten[i].abS);
        n.end = frames(i + 1 < noten.size() ? noten[i + 1].abS : endeS);
        n.note = noten[i].note;
        n.hz = targetToneHz(s, noten[i].note);
        n.slur = i == 0 ? Slur::New : Slur::Legato;
        n.velocityLevel = noten[i].stufe;
        a.notes.push_back(n);
    }
    REQUIRE(checkJob(a).empty());
    return a;
}

Ton rechneAuftrag(const BrassPerformance& s, const ToneJob& a) { return rechne(s, strokeFrom(a, s), static_cast<double>(a.frames) / kRate); }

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

std::vector<std::pair<int, int>> paareAus(const std::string& text)
{
    std::vector<std::pair<int, int>> r;
    std::istringstream z(text);
    std::string t;
    while (std::getline(z, t, ',')) r.emplace_back(std::atoi(t.c_str()), std::atoi(t.c_str() + t.find('>') + 1));
    return r;
}

double medianVon(std::vector<double> v)
{
    std::sort(v.begin(), v.end());
    return v.empty() ? 0.0 : v[v.size() / 2];
}

/// Ein Lauf ueber den Wechsel und die zweite Note allein.
struct Lauf
{
    int n1 = 0, n2 = 0;
    double e = 0.0;
    lumi::measure::SlurMeasure m;
    lumi::measure::EndTone allein;
    [[nodiscard]] double ton() const { return cent(m.hz2, allein.hz); }
    [[nodiscard]] double pegel() const { return m.level2Db - allein.levelDb; }
};

constexpr double kStaerken[] = {0.2, 0.5, 0.9};

/// Jedes Paar mal drei Staerken mit dieser Bindung; die zweite Note gegen dieselbe Note allein (gleich lang).
std::vector<Lauf> rechnePaare(const BrassPerformance& s, const std::vector<std::pair<int, int>>& paare, Slur bindung)
{
    const bool modal = s.resonator == Resonator::Modal;
    const double ab = modal ? 2.5 : 1.5, dauer = modal ? 5.0 : 3.0;
    std::vector<Lauf> laeufe;
    std::map<std::pair<int, double>, Ton> allein;
    for (const auto& [n1, n2] : paare)
        for (const double e : kStaerken)
        {
            laeufe.push_back({n1, n2, e, {}, {}});
            allein[{n2, e}];
        }
    std::vector<std::map<std::pair<int, double>, Ton>::iterator> offen;
    for (auto it = allein.begin(); it != allein.end(); ++it) offen.push_back(it);
    const auto anschlag = [&](std::vector<ChainLink> kette, double e) {
        BrassStroke a;
        a.chain = std::move(kette);
        a.expression = e;
        a.holdS = dauer + 1.0;
        a.rate = kRate;
        return a;
    };
    parallelJe(offen.size(), [&](std::size_t i) {
        const auto& [note, e] = offen[i]->first;
        offen[i]->second = rechne(s, anschlag({{0.0, note, targetToneHz(s, note)}}, e), dauer);
    });
    parallelJe(laeufe.size(), [&](std::size_t i) {
        Lauf& l = laeufe[i];
        const double f1 = targetToneHz(s, l.n1), f2 = targetToneHz(s, l.n2);
        const Ton t = rechne(s, anschlag({{0.0, l.n1, f1}, {ab, l.n2, f2, false, bindung}}, l.e), dauer);
        l.m = lumi::measure::measureSlur(t.schall, t.kessel, kRate, ab, f1, f2);
        const Ton& a = allein.at({l.n2, l.e});
        l.allein = lumi::measure::measureEnd(a.schall, a.kessel, kRate, f1, f2);
    });
    return laeufe;
}

/// Alle Laeufe als Tabelle in die Datei aus `LUMIVIZ_34M10H_MESSUNG` (angehaengt, eine Ueberschrift je Satz).
void schreibe(const std::string& satz, const std::string& instrument, const std::vector<Lauf>& laeufe)
{
    const char* ziel = std::getenv("LUMIVIZ_34M10H_MESSUNG");
    if (!ziel || !*ziel) return;
    std::ofstream f(ziel, std::ios::binary | std::ios::app);
    f << "\n### " << satz << ", " << instrument << "\n\n"
      << "| Paar | e | Mulde dB | u-10 ms | u-20 ms | an ms | steht ms | Spitze dB | Sprung dB | Ton gegen allein, Cent | Pegel gegen allein, dB |\n"
         "|---|---|---|---|---|---|---|---|---|---|---|\n";
    for (const Lauf& l : laeufe)
    {
        char z[300];
        std::snprintf(z, sizeof z, "| %d→%d | %.1f | %.1f | %.0f | %.0f | %.0f | %.0f | %+.1f | %+.1f | %+.1f | %+.2f |\n", l.n1, l.n2, l.e, l.m.dipDb,
                      l.m.below10Ms, l.m.below20Ms, l.m.anMs, l.m.settledMs, l.m.peakDb, l.m.jumpDb, l.ton(), l.pegel());
        f << z;
    }
    REQUIRE(f.good());
}

/// Mulde (Median, tiefste) und Abrisse einer Auswahl.
struct Uebersicht
{
    std::size_t laeufe = 0, abriss = 0;
    double median = 0.0, tiefste = 0.0;
};
template <typename F>
Uebersicht uebersicht(const std::vector<Lauf>& laeufe, const F& nimm)
{
    Uebersicht u;
    std::vector<double> m;
    for (const Lauf& l : laeufe)
        if (nimm(l))
        {
            m.push_back(l.m.dipDb);
            u.abriss += l.m.breaksOff() ? 1 : 0;
        }
    u.laeufe = m.size();
    u.tiefste = m.empty() ? 0.0 : *std::min_element(m.begin(), m.end());
    u.median = medianVon(std::move(m));
    return u;
}
bool aufwaerts(const Lauf& l) { return l.n2 > l.n1; }
bool abwaerts(const Lauf& l) { return l.n2 < l.n1; }

std::string text(const Uebersicht& u)
{
    char z[160];
    std::snprintf(z, sizeof z, "%zu Laeufe, Mulde Median %.1f / tiefste %.1f dB, Abriss %zu", u.laeufe, u.median, u.tiefste, u.abriss);
    return z;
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
        const BrassPerformance& s = gestimmt(f.name);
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
            const double f1 = targetToneHz(s, f.n1), f2 = targetToneHz(s, f.n2);
            const lumi::measure::SlurMeasure m = lumi::measure::measureSlur(k.schall, k.kessel, kRate, f.ab, f1, f2);
            const lumi::measure::EndTone e = lumi::measure::measureEnd(allein.schall, allein.kessel, kRate, f1, f2);
            MESSAGE(std::string(f.name) << " " << f.n1 << " → " << f.n2 << ", Stufe " << st1 << " → " << st2 << " dB: Pegel gegen die Note allein "
                                        << m.level2Db - e.levelDb << " dB, Ton " << cent(m.hz2, e.hz) << " Cent, Mulde " << m.dipDb << " dB");
            CHECK(std::abs(m.level2Db - e.levelDb) <= 1.0);
            CHECK(std::abs(cent(m.hz2, e.hz)) <= 15.0);
        }
    }
}

TEST_CASE("InstrumentModels 34m-10h-1 Kern lipReed: Expression und Atem laufen ueber die Kette, ein Schub an der Kurve jeder Taste")
{
    const BrassPerformance& s = gestimmt("trumpet");
    const double ab = 1.0, dauer = 2.4;
    const auto mitSpuren = [&](ToneJob a, const std::vector<std::pair<double, double>>& expression, const std::vector<std::pair<double, double>>& atem) {
        for (const auto& [name, punkte] : {std::pair{std::string(lane::kExpression), expression}, std::pair{std::string(kLaneBreath), atem}})
        {
            if (punkte.empty()) continue;
            Lane sp{name, {}};
            for (const auto& [t, w] : punkte) sp.points.push_back({frames(t), w});
            a.lanes.push_back(std::move(sp));
        }
        return a;
    };
    // die Stufen ueber der Dynamik der Tasten (4,7 und 5,2 dB) — darunter waere die Staerke 0 und die Spuren ohne Wirkung
    const ToneJob kette = ketteAus(s, {{0.0, 65, 0}, {ab, 70, -2}}, dauer, 0, dauer);
    const ToneJob allein = ketteAus(s, {{0.0, 70, -2}}, dauer, 0, dauer);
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
        const double f1 = targetToneHz(s, 65), f2 = targetToneHz(s, 70);
        const lumi::measure::SlurMeasure m = lumi::measure::measureSlur(k.schall, k.kessel, kRate, ab, f1, f2);
        const lumi::measure::EndTone e = lumi::measure::measureEnd(a.schall, a.kessel, kRate, f1, f2);
        MESSAGE(std::string(f.name) << ": Pegel " << m.level2Db << " dB, gegen die Note allein " << m.level2Db - e.levelDb << " dB, Ton " << cent(m.hz2, e.hz) << " Cent");
        pegel.push_back(m.level2Db);
        CHECK(std::abs(m.level2Db - e.levelDb) <= 1.0);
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
    const BrassPerformance& p = gestimmt("trombone");
    CHECK(handTimeS(p, 0.86) == doctest::Approx(0.364).epsilon(0.01));
    CHECK(handTimeS(p, -0.60) == doctest::Approx(0.304).epsilon(0.01));
    CHECK(handTimeS(p, 0.0) == 0.0);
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
        const BrassPerformance& s = gestimmt(f.name);
        std::vector<AuftragNote> noten;
        const int anzahl = 12;
        const double vorlauf = 0.8;
        for (int k = 0; k <= anzahl; ++k) noten.push_back({k == 0 ? 0.0 : vorlauf + f.notenS * (k - 1), k % 2 == 0 ? f.n1 : f.n2, {}});
        const double letzte = noten.back().abS, dauer = letzte + 1.2;
        const Ton t = rechneAuftrag(s, ketteAus(s, noten, dauer, -8, dauer));
        const Ton allein = rechneAuftrag(s, ketteAus(s, {{0.0, f.n1, {}}}, dauer, -8, dauer));
        const double f1 = targetToneHz(s, f.n1), f2 = targetToneHz(s, f.n2);
        const lumi::measure::EndTone a = lumi::measure::measureEnd(t.schall, t.kessel, kRate, f1, f2);
        const lumi::measure::EndTone b = lumi::measure::measureEnd(allein.schall, allein.kessel, kRate, f1, f2);
        // der leiseste Abschnitt von 30 ms im Triller gegen den Dauerton
        double leisester = 1e9;
        for (double ab = vorlauf; ab + 0.03 < letzte; ab += 0.01)
        {
            double e = 0.0;
            for (Frames i = frames(ab); i < frames(ab + 0.03); ++i) e += t.schall[static_cast<std::size_t>(i)] * t.schall[static_cast<std::size_t>(i)];
            leisester = std::min(leisester, 10.0 * std::log10(e / static_cast<double>(frames(0.03)) + 1e-30) - b.levelDb);
        }
        MESSAGE(std::string(f.name) << " Triller " << f.n1 << " / " << f.n2 << " je " << f.notenS * 1e3 << " ms: leisester Abschnitt " << leisester
                                    << " dB, Ende " << a.levelDb - b.levelDb << " dB, " << cent(a.hz, b.hz) << " Cent");
        CHECK(leisester > -23.0);
        CHECK(std::abs(a.levelDb - b.levelDb) <= 1.0);
        CHECK(std::abs(cent(a.hz, b.hz)) <= 15.0);
    }
}

TEST_CASE("InstrumentModels 34m-10h-1 Waechter: die 87 Paare der Herleitung S294 binden ohne falschen Ton und ohne Abriss (LUMIVIZ_34M10H_MESSUNG=<datei.md>)")
{
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        CAPTURE(name);
        BrassPerformance s = gestimmt(name);
        s.legatoTonguingDepth = 0.0;  // die Schwellen der Herleitung §9 gelten dem Wechsel ohne Zunge; den Stoss der Posaune prueft 34m-10h-2
        const bool modal = s.resonator == Resonator::Modal;
        const std::vector<Lauf> laeufe = rechnePaare(s, paareAus(paareText().at(name)), Slur::Legato);
        schreibe("Legato ohne Stoss", name, laeufe);
        std::vector<double> anAuf, anAb;
        double anMax = 0.0, sprungMax = -1e9, tonMax = 0.0, pegelMax = 0.0;
        for (const Lauf& l : laeufe)
        {
            CAPTURE(l.n1);
            CAPTURE(l.n2);
            CAPTURE(l.e);
            CHECK(std::abs(l.ton()) <= 15.0);
            CHECK_FALSE(l.m.breaksOff());
            CHECK(l.m.dipDb >= -23.0);
            CHECK(std::abs(l.pegel()) <= 1.0);
            sprungMax = std::max(sprungMax, l.m.jumpDb);
            tonMax = std::max(tonMax, std::abs(l.ton()));
            pegelMax = std::max(pegelMax, std::abs(l.pegel()));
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
                (aufwaerts(l) ? anAuf : anAb).push_back(l.m.anMs);
            }
            CHECK(l.m.jumpDb <= 20.0);
        }
        const Uebersicht u = uebersicht(laeufe, [](const Lauf&) { return true; });
        CHECK(u.median >= -10.0);
        MESSAGE(name << ": " << text(u) << ", an Median auf " << medianVon(anAuf) << " / ab " << medianVon(anAb) << " / groesste " << anMax
                     << " ms, Sprung groesster " << sprungMax << " dB, Ton hoechstens " << tonMax << " Cent, Pegel hoechstens " << pegelMax
                     << " dB neben der Note allein");
    }
}

TEST_CASE("InstrumentModels 34m-10h-5 Waechter: leise Ventilbindungen der Trompete brechen nicht ein (BH4 a)")
{
    // S297: im Arban verloren 29 von 336 gebundenen Noten mehr als 6 dB; Ursache war die Ventilzeit von 20 ms (Protokoll
    // `proben/2026-12-20_S297_boegen_messung.md` §3). Ein Einbruch: mehr als 60 ms nach dem Wechsel noch mehr als 6 dB unter dem
    // stehenden Ton der zweiten Note. Bekannte Abweichung mit 10 ms: hoechstens 6 von 192 Paaren, hoechstens 110 ms.
    const BrassPerformance& s = gestimmt("trumpet");
    std::vector<std::pair<int, int>> paare;
    for (int a = 55; a <= 80; ++a)
        for (const int i : {-4, -3, -2, -1, 1, 2, 3, 4})
            if (a + i >= 54 && a + i <= 80) paare.emplace_back(a, a + i);
    REQUIRE(paare.size() == 192);
    const double ab = 0.6, dauer = 1.1;
    std::vector<double> mulde(paare.size()), unterMs(paare.size());
    std::vector<ToneJob> auftraege;
    for (const auto& [a, b] : paare) auftraege.push_back(ketteAus(s, {{0.0, a, {}}, {ab, b, {}}}, dauer, velocityLevelOf(0.3), dauer));
    parallelJe(paare.size(), [&](std::size_t i) {
        const Ton t = rechneAuftrag(s, auftraege[i]);
        const auto pegel = [&](double von, double bis) {
            double e = 0.0;
            for (Frames n = frames(von); n < frames(bis); ++n) e += t.schall[static_cast<std::size_t>(n)] * t.schall[static_cast<std::size_t>(n)];
            return 10.0 * std::log10(e / static_cast<double>(frames(bis) - frames(von)) + 1e-30);
        };
        const double steht = pegel(ab + 0.3, ab + 0.47);
        for (int k = 0; k < 60; ++k)
        {
            const double h = pegel(ab + 0.005 * k, ab + 0.005 * k + 0.01) - steht;
            mulde[i] = std::min(mulde[i], h);
            if (h < -6.0) unterMs[i] = 5.0 * (k + 1);
        }
    });
    std::size_t bricht = 0;
    std::ostringstream wer;
    for (std::size_t i = 0; i < paare.size(); ++i)
    {
        CAPTURE(paare[i].first);
        CAPTURE(paare[i].second);
        CHECK(mulde[i] >= -23.0);
        CHECK(unterMs[i] <= 110.0);
        if (unterMs[i] <= 60.0) continue;
        ++bricht;
        wer << " " << paare[i].first << ">" << paare[i].second << " (" << unterMs[i] << " ms, " << mulde[i] << " dB)";
    }
    MESSAGE("trumpet, " << s.valveTimeS * 1e3 << " ms: " << bricht << " von " << paare.size() << " Paaren brechen ein:" << wer.str() << "; Mulde Median "
                        << medianVon(mulde) << ", tiefste " << *std::min_element(mulde.begin(), mulde.end()) << " dB");
    CHECK(bricht <= 6);
}

TEST_CASE("InstrumentModels 34m-10h-2 Waechter: Soft tongue senkt den Pegel am Wechsel wie hergeleitet, die Posaune stoesst im Legato, wo der Zug laeuft (BH1 a)")
{
    // Herleitung S294 §7: Mulde Median auf / ab bei 50 % ueber 60 ms
    const struct
    {
        const char* name;
        double auf, ab;
    } faelle[] = {{"trombone", -12.4, -15.2}, {"trumpet", -12.4, -10.6}, {"alphorn", -10.3, -9.3}};
    for (const auto& f : faelle)
    {
        CAPTURE(f.name);
        const std::vector<Lauf> laeufe = rechnePaare(gestimmt(f.name), paareAus(paareText().at(f.name)), Slur::Soft);
        schreibe("Soft tongue", f.name, laeufe);
        for (const Lauf& l : laeufe)
        {
            CAPTURE(l.n1);
            CAPTURE(l.n2);
            CAPTURE(l.e);
            CHECK(std::abs(l.ton()) <= 15.0);
            CHECK(std::abs(l.pegel()) <= 1.0);
        }
        const Uebersicht auf = uebersicht(laeufe, aufwaerts), ab = uebersicht(laeufe, abwaerts);
        MESSAGE(std::string(f.name) << " Soft tongue auf: " << text(auf) << "; ab: " << text(ab));
        CHECK(std::abs(auf.median - f.auf) <= 1.5);
        CHECK(std::abs(ab.median - f.ab) <= 1.5);
    }
    // die Posaune im Legato: der Stoss nur, wo der Zug laeuft
    const BrassPerformance& s = gestimmt("trombone");
    const auto stossVon = [&](int n1, int n2, Slur b) {
        BrassStroke a;
        a.chain = {{0.0, n1, targetToneHz(s, n1)}, {1.0, n2, targetToneHz(s, n2), false, b}};
        return controllerFrom(s, a).changes.at(1).tonguing;
    };
    CHECK(stossVon(58, 54, Slur::Legato) == 0.3);
    CHECK(stossVon(58, 54, Slur::Soft) == 0.5);
    CHECK(stossVon(58, 62, Slur::Legato) == 0.0);  // 1 cm Zug
    CHECK(stossVon(58, 62, Slur::Soft) == 0.5);
    const std::vector<Lauf> legato = rechnePaare(s, paareAus(paareText().at("trombone")), Slur::Legato);
    schreibe("Legato der Posaune mit Stoss", "trombone", legato);
    for (const Lauf& l : legato)
    {
        CAPTURE(l.n1);
        CAPTURE(l.n2);
        CAPTURE(l.e);
        CHECK(std::abs(l.ton()) <= 15.0);
        CHECK(std::abs(l.pegel()) <= 1.0);
        CHECK_FALSE(l.m.breaksOff());
        CHECK(l.m.dipDb >= -26.0);  // Herleitung §7: −25,5 dB
    }
    MESSAGE("trombone Legato auf: " << text(uebersicht(legato, aufwaerts)) << "; ab: " << text(uebersicht(legato, abwaerts)));
}

TEST_CASE("InstrumentModels 34m-10h-2 Waechter: Slide der Posaune gleitet ueber den Zug ohne Mulde, gestimmte Lage, Ausweichlage, sonst Legato (BH3 a)")
{
    const BrassPerformance& s = gestimmt("trombone");
    const auto steuerung = [&](int n1, int n2) {
        BrassStroke a;
        a.chain = {{0.0, n1, targetToneHz(s, n1)}, {1.5, n2, targetToneHz(s, n2), false, Slur::Slide}};
        return controllerFrom(s, a);
    };
    const auto paare = paareAus("58>54,54>58,53>48,48>53,58>56,56>58,62>59,59>62,65>62,62>65,46>41,41>46");
    const std::vector<Lauf> laeufe = rechnePaare(s, paare, Slur::Slide);
    schreibe("Slide ueber den Zug", "trombone", laeufe);
    double tief = 0.0, tonGestimmt = 0.0, tonAus = 0.0;
    int ausweichlagen = 0, legato = 0;
    for (const Lauf& l : laeufe)
    {
        CAPTURE(l.n1);
        CAPTURE(l.n2);
        CAPTURE(l.e);
        const BrassController st = steuerung(l.n1, l.n2);
        const LinkChange& w = st.changes.at(1);
        CHECK(std::abs(l.pegel()) <= 2.0);
        CHECK_FALSE(l.m.breaksOff());
        if (w.glideS <= 0.0)
        {
            ++legato;  // der Zug reicht nicht
            CHECK(std::abs(l.ton()) <= 15.0);
            continue;
        }
        CHECK(l.m.dipDb >= -3.0);
        tief = std::min(tief, l.m.dipDb);
        CHECK(w.glideS >= handTimeS(s, st.extra[1] - st.extra[0]) - 1e-12);  // nie schneller als die Hand
        const bool aus = w.lipNote != l.n2;
        ausweichlagen += aus ? 1 : 0;
        CHECK(std::abs(l.ton()) <= (aus ? 20.0 : 5.0));
        (aus ? tonAus : tonGestimmt) = std::max(aus ? tonAus : tonGestimmt, std::abs(l.ton()));
    }
    MESSAGE("Slide der Posaune: " << laeufe.size() << " Laeufe, davon Ausweichlage " << ausweichlagen << ", Zug reicht nicht " << legato
                                  << "; Mulde tiefste " << tief << " dB, Ton gestimmt " << tonGestimmt << " / Ausweichlage " << tonAus << " Cent");
    CHECK(steuerung(65, 62).changes[1].lipNote == 65);  // 5. Teilton gestimmt, gespielt auf dem 6.
    CHECK(steuerung(62, 65).changes[1].glideS == 0.0);   // kuerzer als geschlossen
    // die Dauer: 50 ms je Halbton, am Zug wenigstens die Zeit der Hand, hoechstens die Note davor
    CHECK(steuerung(58, 54).changes[1].glideS > 0.2);
    BrassStroke kurz;
    kurz.chain = {{0.0, 58, targetToneHz(s, 58)}, {0.1, 54, targetToneHz(s, 54), false, Slur::Slide}};
    CHECK(controllerFrom(s, kurz).changes[1].glideS == doctest::Approx(0.1));
}

TEST_CASE("InstrumentModels 34m-10h-2 Waechter: Slide an fester Bohrung ist das Lippenglissando, der Abriss in der Tiefe mit Wert (BH3 a)")
{
    const BrassPerformance& tr = gestimmt("trumpet");
    const std::vector<Lauf> t = rechnePaare(tr, paareAus("58>70,70>58,65>74,74>65,58>62,62>58,60>62,62>60,62>67,67>62,65>69,69>65,72>74,74>72"), Slur::Slide);
    schreibe("Slide ueber die Lippe", "trumpet", t);
    for (const Lauf& l : t)
    {
        CAPTURE(l.n1);
        CAPTURE(l.n2);
        CAPTURE(l.e);
        CHECK(std::abs(l.ton()) <= 15.0);
        CHECK(std::abs(l.pegel()) <= 1.0);
        CHECK_FALSE(l.m.breaksOff());
        CHECK(l.m.dipDb >= -27.0);  // gemessen −26,0 dB (74 → 65 im pp), im mf und ff −16 dB
        if (l.e > 0.3) CHECK(l.m.dipDb >= -16.0);
        CHECK(l.m.jumpDb <= 20.0);
    }
    MESSAGE("trumpet Slide auf: " << text(uebersicht(t, aufwaerts)) << "; ab: " << text(uebersicht(t, abwaerts)));
    const BrassPerformance& al = gestimmt("alphorn");
    const std::vector<Lauf> a = rechnePaare(al, paareAus("54>66,66>54,61>70,70>61,49>58,58>49,42>54,54>42,66>68,68>66,70>72,72>70"), Slur::Slide);
    schreibe("Slide ueber die Lippe", "alphorn", a);
    for (const Lauf& l : a)
    {
        CAPTURE(l.n1);
        CAPTURE(l.n2);
        CAPTURE(l.e);
        // bekannte Abweichung: hinab auf den 2. Naturton (54 → 42) steht die Note nach 2,5 s noch nicht (im pp 45 dB zu leise)
        if (l.n2 != 42)
        {
            CHECK(std::abs(l.ton()) <= 15.0);  // sonst kommt sie ueberall an, auch nach einem Abriss
            CHECK(std::abs(l.pegel()) <= 1.0);
        }
        // aufwaerts und abwaerts bis zum 6. Naturton (Taste 61) ohne Abriss
        if (aufwaerts(l) || l.n2 >= 61) CHECK_FALSE(l.m.breaksOff());
    }
    // bekannte Abweichung: hinab unter den 6. Naturton (Herleitung §8: bei 600 ms 5 von 12, tiefste −42 dB)
    const Uebersicht tiefe = uebersicht(a, [](const Lauf& l) { return abwaerts(l) && l.n2 < 61; });
    MESSAGE("alphorn Slide auf: " << text(uebersicht(a, aufwaerts)) << "; ab: " << text(uebersicht(a, abwaerts)) << "; davon unter den 6. Naturton: " << text(tiefe));
    CHECK(tiefe.abriss <= 5);
    CHECK(tiefe.tiefste >= -50.0);
}

TEST_CASE("InstrumentModels 34m-10h-2 Rechenzeit: eine Kette gegen den gehaltenen Ton, Anteil an der Echtzeit (nur Zahlen)")
{
    const double dauer = 4.0;
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        const BrassPerformance& s = gestimmt(name);
        const int n1 = name == "alphorn" ? 66 : 58, n2 = name == "alphorn" ? 68 : name == "trombone" ? 54 : 60;
        // die Expression laeuft wie ueber die App; vier Noten je Sekunde
        const auto auftrag = [&](bool kette, Slur b) {
            std::vector<AuftragNote> noten;
            for (int k = 0; k < (kette ? 16 : 1); ++k) noten.push_back({0.25 * k, k % 2 == 0 ? n1 : n2, {}});
            ToneJob a = ketteAus(s, noten, dauer, -3, dauer);
            for (std::size_t i = 1; i < a.notes.size(); ++i) a.notes[i].slur = b;
            a.lanes.push_back(Lane{std::string(lane::kExpression), {{0, 0.6}, {frames(dauer), 1.0}}});
            return a;
        };
        // zum Vergleich ein einzelner Ton mit laufendem Pitch: am bewegten Zug rechnet die Schleife zwei Filtersaetze je Takt
        ToneJob pitch = auftrag(false, Slur::New);
        pitch.lanes.push_back(Lane{std::string(lane::kPitch), {}});
        for (int k = 0; k <= 16; ++k) pitch.lanes.back().points.push_back({frames(0.25 * k), k % 2 == 0 ? 0.0 : -200.0});
        const ToneJob faelle[] = {auftrag(false, Slur::New), auftrag(true, Slur::Legato), auftrag(true, Slur::Slide), pitch};
        double beste[4] = {1e9, 1e9, 1e9, 1e9};
        for (int runde = 0; runde < 3; ++runde)
            for (std::size_t i = 0; i < 4; ++i)
            {
                std::vector<float> t;
                const auto beginn = std::chrono::steady_clock::now();
                computeBrassTone(s, strokeFrom(faelle[i], s), t, faelle[i].frames);
                beste[i] = std::min(beste[i], std::chrono::duration<double>(std::chrono::steady_clock::now() - beginn).count());
            }
        MESSAGE(name << ": gehalten " << 100.0 * beste[0] / dauer << " %, Legato " << 100.0 * beste[1] / dauer << " %, Slide " << 100.0 * beste[2] / dauer
                     << " %, ein Ton mit laufendem Pitch " << 100.0 * beste[3] / dauer << " % der Echtzeit");
        CHECK(beste[1] > 0.0);
    }
}
