/**
 * @file BlechStimmen.cpp
 * @brief Messen und Stimmen am Kern `lipReed` (Herleitung im Kopf von `BlechStimmen.hpp`)
 */
#include "InstrumentMeasure/BlechStimmen.hpp"

#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/Bausteine.hpp"
#include "InstrumentModels/blech/BlechKern.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <string>
#include <utility>

namespace lumi::messung
{

using kern::blech::BlechAnschlag;
using kern::blech::BlechInnen;
using kern::blech::BlechSpiel;
using kern::blech::BlechSteuerung;

BlechTon messeBlechTon(const BlechInnen& innen, const BlechAnschlag& a, std::int64_t frames)
{
    // IC Blech.cpp:204–225 (die Zeitpunkte wie dort: `halten` in Frames, gerundet)
    BlechTon m;
    if (frames <= 0 || a.rate <= 0 || a.kette.empty() || innen.summe.size() < static_cast<std::size_t>(frames)) return m;
    const double fs = a.rate;
    const auto halten = static_cast<std::int64_t>(std::llround(a.haltenS * fs));
    m.kesselSchwankung = innen.kesselMax > innen.kesselMin ? (innen.kesselMax - innen.kesselMin) / std::max(1.0, innen.druckMax) : 0.0;
    // die Tonhoehe im gehaltenen Teil der letzten Note
    const double ab = std::max(a.kette.back().abS + 0.1, 0.5 * a.haltenS);
    const auto von = static_cast<std::size_t>(std::clamp(ab, 0.0, a.haltenS) * fs);
    const auto bis = static_cast<std::size_t>(std::min<std::int64_t>(frames, halten));
    if (bis > von + 4800)
    {
        const std::vector<double> stueck(innen.summe.begin() + static_cast<std::ptrdiff_t>(von), innen.summe.begin() + static_cast<std::ptrdiff_t>(bis));
        const Tonhoehe th = tonhoehe(stueck, a.rate, 25.0, 2000.0);
        std::vector<double> hz;
        for (const double f : th.hz)
            if (f > 0.0) hz.push_back(f);
        if (hz.size() > th.hz.size() / 2)
        {
            std::nth_element(hz.begin(), hz.begin() + static_cast<std::ptrdiff_t>(hz.size() / 2), hz.end());
            m.spielHz = hz[hz.size() / 2];
            m.schwingt = true;
        }
    }
    return m;
}

BlechTon messeBlech(const BlechSpiel& spiel, const BlechAnschlag& a, std::int64_t frames, std::vector<float>* ton)
{
    std::vector<float> t;
    BlechInnen innen;
    kern::blech::rechneBlechTon(spiel, a, t, frames, &innen);
    const BlechTon m = messeBlechTon(innen, a, frames);
    if (ton != nullptr) *ton = std::move(t);
    return m;
}

BlechTon messeBlechGesteuert(const BlechSpiel& spiel, const BlechAnschlag& a, const BlechSteuerung& st, std::int64_t frames,
                             std::vector<float>* ton)
{
    std::vector<float> t;
    BlechInnen innen;
    kern::blech::rechneBlechTonGesteuert(spiel, a, st, t, frames, &innen);
    const BlechTon m = messeBlechTon(innen, a, frames);
    if (ton != nullptr) *ton = std::move(t);
    return m;
}

namespace
{

bool enthaelt(const std::vector<std::string>& namen, std::string_view name)
{
    return std::find(namen.begin(), namen.end(), name) != namen.end();
}

/// Bis 34m-7d: die hoechste Schwelle, die gesucht wird (LR14 a hob den Deckel von 14 kPa auf).
constexpr double kSchwelleBisPa = 32000.0;

/// Was der Stimmer je Note findet.
struct NotenStimmung
{
    double lippeMitte = 0.9, lippeLeise = 0.9, lippeLaut = 0.9;
    double zusatz = 0.0;
    double schwelle = 0.0;
};

}  // namespace

BlechStimmung blechStimmung(const BlechSpiel& spiel)
{
    // IC Blech.cpp stimme (Zeilen 292–508), je Note auf dem Pool; aus dem ungestimmten Spiel
    BlechSpiel s = spiel;
    s.lippeJeNote = s.lippeJeNoteLeise = s.lippeJeNoteLaut = s.zugJeNote = s.schwelleJeNote = s.endeJeNote = kern::Kurve{};
    // die Spitzen auf einem Raster der Zuglage (ohne Zug nur eine)
    const int raster = s.zugMaxM > 0.0 ? 22 : 1;
    const double bis = 440.0 * std::exp2((s.noteMax + 3 - 69) / 12.0);
    std::vector<std::vector<double>> spitzen(static_cast<std::size_t>(raster));
    kern::parallelJe(spitzen.size(), [&](std::size_t i) {
        spitzen[i] = kern::blech::registerSpitzen(s, raster > 1 ? s.zugMaxM * static_cast<int>(i) / (raster - 1) : 0.0, bis);
    });
    // die Ventile: je Teilmenge (Bit k = Ventil k gedrueckt) die Summe der Zusatzlaengen
    std::vector<double> griffe;
    if (!s.ventilM.empty() && s.zugMaxM <= 0.0)
        for (std::size_t g = 0; g < (std::size_t{1} << s.ventilM.size()); ++g)
        {
            double summe = 0.0;
            for (std::size_t k = 0; k < s.ventilM.size(); ++k)
                if (g & (std::size_t{1} << k)) summe += s.ventilM[k];
            griffe.push_back(summe);
        }
    // der Griff je Note am Modell: jeder Griff bei mf mit f_L/f = 0,82, der naechste gewinnt (je Ventil 3 Cent Aufschlag)
    const auto griffWahl = [&](int note, double stimmzug, double* cent) {
        const double f = kern::blech::zieltonHz(s, note);
        double beste = 1e300, wahl = stimmzug;
        for (std::size_t g = 0; g < griffe.size(); ++g)
        {
            BlechAnschlag a;
            a.kette = {{0.0, note, f}};
            a.expression = 0.5;
            a.haltenS = 0.5;
            const BlechSteuerung st{{0.82}, {griffe[g] + stimmzug}};
            const BlechTon m = messeBlechGesteuert(s, a, st, static_cast<std::int64_t>(0.5 * a.rate));
            if (!m.schwingt) continue;
            const double c = 1200.0 * std::log2(m.spielHz / f);
            if (std::abs(c) + 3.0 * std::popcount(g) < beste)
            {
                beste = std::abs(c) + 3.0 * std::popcount(g);
                wahl = griffe[g] + stimmzug;
                if (cent) *cent = c;
            }
        }
        return wahl;
    };
    // der Stimmzug (fuer das ganze Instrument): das obere Quartil der Abweichung beim besten Griff, als Laenge
    const double laengeGanz = kern::laenge(s.bohrung.eingang) + s.bohrung.zylinderLaengeM + kern::laenge(s.bohrung.rest);
    double stimmzug = 0.0;
    if (!griffe.empty())
    {
        std::vector<int> noten;
        for (int note = s.noteMin; note <= s.noteMax; note += 2)
            if (kern::blech::spielbar(s, note)) noten.push_back(note);
        std::vector<double> abw(noten.size(), 0.0);
        kern::parallelJe(noten.size(), [&](std::size_t i) {
            double c = 0.0;
            griffWahl(noten[i], 0.0, &c);
            abw[i] = c;
        });
        std::sort(abw.begin(), abw.end());
        const double quartil = abw[(3 * abw.size()) / 4];
        stimmzug = std::clamp(laengeGanz * (std::exp2(quartil / 1200.0) - 1.0), 0.0, 0.2);
    }
    std::vector<int> noten;
    for (int note = s.noteMin; note <= s.noteMax; ++note)
        if (kern::blech::spielbar(s, note)) noten.push_back(note);
    std::vector<NotenStimmung> je(noten.size());
    kern::parallelJe(noten.size(), [&](std::size_t ni) {
        const int note = noten[ni];
        const double f = kern::blech::zieltonHz(s, note);
        // 1. Register (Spitze n ≥ 2) und Zuglage; mit Ventilen der Griff am Modell plus Stimmzug
        double zusatz = 0.0;
        if (!griffe.empty())
            zusatz = griffWahl(note, stimmzug, nullptr);
        else if (raster > 1)
        {
            bool gefunden = false;
            for (std::size_t n = 1; n < spitzen[0].size() && !gefunden; ++n)
                for (int i = 0; i + 1 < raster; ++i)
                {
                    if (n >= spitzen[static_cast<std::size_t>(i)].size() || n >= spitzen[static_cast<std::size_t>(i + 1)].size()) break;
                    const double fa = spitzen[static_cast<std::size_t>(i)][n], fb = spitzen[static_cast<std::size_t>(i + 1)][n];
                    if (f <= fa && f >= fb)
                    {
                        const double t = (fa - f) / (fa - fb);
                        zusatz = s.zugMaxM * (i + t) / (raster - 1);
                        gefunden = true;
                        break;
                    }
                }
        }
        // 2. die Anblasschwelle bei mf-Lippe (Halbierung in ln P zwischen 50 Pa und 32 kPa, bis 34m-7d)
        double schwelle = kSchwelleBisPa;
        {
            double lo = std::log(50.0), hi = std::log(kSchwelleBisPa);
            for (int i = 0; i < 9; ++i)
            {
                const double mitteP = 0.5 * (lo + hi);
                BlechAnschlag a;
                a.kette = {{0.0, note, f}};
                a.expression = 0.0;
                a.haltenS = 0.4;
                const BlechSteuerung st{{0.9}, {zusatz}, std::exp(mitteP)};  // die Lippe der Vorgabe (vor der Feinstimmung)
                const BlechTon m = messeBlechGesteuert(s, a, st, static_cast<std::int64_t>(0.4 * a.rate));
                if (m.kesselSchwankung >= 0.3)
                    hi = mitteP;
                else
                    lo = mitteP;
            }
            schwelle = std::exp(hi);
        }
        BlechSpiel mitSchwelle = s;
        mitSchwelle.schwelleJeNote = kern::kurveAusPunkten({{note, schwelle}});
        // 3. Feinstimmung durch das Modell: mit Zug an der Zuglage (f ∝ 1/L), sonst an der Lippe
        std::array<double, 3> lippe = {0.9, 0.9, 0.9};
        const std::array<double, 3> staerke = {0.5, 0.0, 1.0};  // mf zuerst: sie legt den Zug fest
        if (!griffe.empty())
        {
            // Ventile: die Laenge steht mit dem Griff fest — die Lippe allein stimmt, im Sekantenverfahren; bei mf je
            // Griff, der kleinste Rest (plus 3 Cent je Ventil) legt den Griff fest
            const auto lippeStimmen = [&](double z, double e, double rStart, double& bestF) {
                double r = rStart;
                double rAlt = 0.0, fAlt = 0.0, bestR = r;
                bestF = 1e300;
                for (int runde = 0; runde < 10; ++runde)
                {
                    BlechAnschlag a;
                    a.kette = {{0.0, note, f}};
                    a.expression = e;
                    a.haltenS = 0.6;
                    const BlechSteuerung st{{r}, {z}};
                    const BlechTon m = messeBlechGesteuert(mitSchwelle, a, st, static_cast<std::int64_t>(0.6 * a.rate));
                    if (!m.schwingt)
                    {
                        r *= 1.03;
                        rAlt = 0.0;
                        continue;
                    }
                    const double fehler = 1200.0 * std::log2(m.spielHz / f);
                    if (std::abs(fehler) < std::abs(bestF))
                    {
                        bestF = fehler;
                        bestR = r;
                    }
                    if (std::abs(fehler) < 3.0) break;
                    double neu = r * std::exp2(-std::clamp(fehler, -300.0, 300.0) / 300.0);
                    if (rAlt > 0.0 && fehler != fAlt) neu = r - fehler * (r - rAlt) / (fehler - fAlt);
                    rAlt = r;
                    fAlt = fehler;
                    r = std::clamp(neu, 0.85 * r, 1.15 * r);
                }
                return bestR;
            };
            double besteKosten = 1e300;
            for (std::size_t g = 0; g < griffe.size(); ++g)
            {
                double rest = 0.0;
                const double r = lippeStimmen(griffe[g] + stimmzug, staerke[0], 0.85, rest);
                if (std::abs(rest) + 3.0 * std::popcount(g) < besteKosten)
                {
                    besteKosten = std::abs(rest) + 3.0 * std::popcount(g);
                    zusatz = griffe[g] + stimmzug;
                    lippe[0] = r;
                }
            }
            for (int k = 1; k < 3; ++k)
            {
                double rest = 0.0;
                lippe[static_cast<std::size_t>(k)] = lippeStimmen(zusatz, staerke[static_cast<std::size_t>(k)], lippe[0], rest);
            }
        }
        for (int k = 0; k < 3 && griffe.empty(); ++k)
        {
            double r = k == 0 ? 0.9 : lippe[0];
            for (int runde = 0; runde < 5; ++runde)
            {
                BlechAnschlag a;
                a.kette = {{0.0, note, f}};
                a.expression = staerke[static_cast<std::size_t>(k)];
                a.haltenS = 0.6;
                const BlechSteuerung st{{r}, {zusatz}};
                const BlechTon m = messeBlechGesteuert(mitSchwelle, a, st, static_cast<std::int64_t>(0.6 * a.rate));
                if (!m.schwingt)
                {
                    r *= 1.03;  // spricht nicht an: die Lippe naeher an die Note
                    continue;
                }
                const double fehler = 1200.0 * std::log2(m.spielHz / f);
                if (std::abs(fehler) < 3.0) break;
                if (raster > 1 && k == 0 && std::abs(fehler) < 300.0)
                    zusatz = std::clamp(zusatz + (laengeGanz + zusatz) * (m.spielHz / f - 1.0), 0.0, s.zugMaxM);
                else
                    r *= std::exp2(-std::clamp(fehler, -300.0, 300.0) / 1200.0);
            }
            lippe[static_cast<std::size_t>(k)] = r;
        }
        je[ni] = NotenStimmung{lippe[0], lippe[1], lippe[2], zusatz, schwelle};
    });
    BlechStimmung st;
    for (kern::Kurve* k : {&st.lippe, &st.lippeLeise, &st.lippeLaut, &st.zug, &st.schwelle})
    {
        k->belegkraft = kern::Belegkraft::Rechnung;
        k->herkunft = "gestimmt durch das Modell hindurch: Register und Zuglage aus den Spitzen der Eingangsimpedanz mit "
                      "Kessel, dann die Spielfrequenz auf die Note (stimme); je Note ein Stuetzpunkt";
    }
    for (std::size_t i = 0; i < noten.size(); ++i)
    {
        st.lippe.punkte.push_back({noten[i], je[i].lippeMitte});
        st.lippeLeise.punkte.push_back({noten[i], je[i].lippeLeise});
        st.lippeLaut.punkte.push_back({noten[i], je[i].lippeLaut});
        st.zug.punkte.push_back({noten[i], je[i].zusatz});
        st.schwelle.punkte.push_back({noten[i], je[i].schwelle});
    }
    return st;
}

Stimmer blechStimmer()
{
    using namespace kern::blech;
    return Stimmer{std::string(kKernName), [](const kern::Fabrik&, const kern::Werte& werte, const std::vector<std::string>& namen) {
                       GestimmteWerte aus;
                       const std::string_view alle[] = {kLippe, kLippeLeise, kLippeLaut, kZug, kSchwelle};
                       if (std::none_of(std::begin(alle), std::end(alle), [&](std::string_view n) { return enthaelt(namen, n); })) return aus;
                       // alle fuenf entstehen zusammen (die Lippe an Zuglage bzw. Griff und Schwelle der Note)
                       const BlechStimmung st = blechStimmung(spielAus(werte));
                       const auto gib = [&](std::string_view name, const kern::Kurve& k) {
                           if (enthaelt(namen, name)) aus.emplace_back(std::string(name), k);
                       };
                       gib(kLippe, st.lippe);
                       gib(kLippeLeise, st.lippeLeise);
                       gib(kLippeLaut, st.lippeLaut);
                       gib(kZug, st.zug);
                       gib(kSchwelle, st.schwelle);
                       return aus;
                   }};
}

}  // namespace lumi::messung
