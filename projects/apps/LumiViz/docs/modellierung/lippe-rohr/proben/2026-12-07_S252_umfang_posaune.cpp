// S252, 34m-6 Haltepunkt Umfang, Posaune (Conn 88H nach LR7 a, Lippe nach LR8 a, Schmettern nach LR12 a / LR13 a, Weg der
// Expression nach LR14 a): je Taste des Umfangs (Vorgabe: 40 … 77, dazu der Pedalton 34) eine Zeile.
//  1. Lage: je Naturton die Zuglaenge, bei der der Ton im Tal der Analyse auf der gleichstufigen Taste liegt (der Zug
//     stimmt); gewaehlt wird der Naturton mit dem kuerzesten Zug. Traegt kein Naturton die Taste im Tal, bleibt der Zug am
//     Anschlag und die Lippe stellt den Ton (Schwelle dann an der Lippenfrequenz, bei der der Ton an der Schwelle auf der
//     Taste liegt).
//  2. Schwelle S dort, gegen Gilbert u. a. 2018 Tenor (in ln f / ln p zwischen den Naturtoenen).
//  3. Zeitschritt bei 1,25 / 2,06 / 3,4 mal S (LR14 a: pp / mf / ff), der Ton ueber die Lippe gehalten: steht der Ton,
//     Cent, dB(A) und dB(K) in 1 m, Zeit bis zum halben Hub, Kessel min. Steht er nach 2,5 s (unter 100 Hz 4 s) nicht,
//     einmal mit 6 s.
//  4. Ende der Kennlinie: der erste Blasdruck auf dem Raster 4 / 5 / 6 / 8 / 10 mal S (hoechstens 32 kPa), bei dem der
//     Pegel um mehr als 3 dB faellt oder der Ton nicht haelt.
// beta_eff linear nach der Zuglaenge zwischen 1,96 (Zug zu) und 1,63 (Zug ganz, 1,06 m).
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe> [von bis]  (Tasten; ohne Angabe 34 und 40 … 77)
#include "gemeinsam/Rohr.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <mutex>
#include <numbers>
#include <string>
#include <thread>
#include <vector>

using namespace ic;
namespace
{
constexpr double kPi = std::numbers::pi;
constexpr int kRate = 48000;
}  // namespace
#include "2026-12-07_S252_kennlinie.hpp"

// die Probe der Schleife in einem eigenen Namensraum (ihr main stoert dann nicht; die Koepfe oben sind schon eingebunden)
namespace schleife
{
#include "2026-12-07_S252_kennlinie_schleife.cpp"

constexpr double kZugMax = 1.06;
const Lippe kLippe{1.0 / 0.11, 12.0, 0.012, 0.141};
const double kGilbert[][2] = {{57.0, 751}, {116.5, 944}, {173.8, 1372}, {232.7, 1779}, {293.9, 2333}, {347.8, 2888}, {414.7, 3916}, {465.2, 5109}};

double gilbert(double f)
{
    std::size_t i = 0;
    while (i + 2 < std::size(kGilbert) && f > kGilbert[i + 1][0]) ++i;
    return std::exp(std::log(kGilbert[i][1]) + std::log(f / kGilbert[i][0]) * std::log(kGilbert[i + 1][1] / kGilbert[i][1]) /
                                                   std::log(kGilbert[i + 1][0] / kGilbert[i][0]));
}

struct Ort
{
    double fl = 0.0, pm = 0.0, hz = 0.0;
};

/// Je Spitze alle Orte (f_L, Schwelle, Ton), an denen sie bei ihrer Lippenfrequenz zuerst anspricht.
std::vector<std::vector<Ort>> orte(const Raster& r)
{
    std::vector<std::vector<Ort>> je(r.spitzen.size());
    for (double fl = 30.0; fl < 1100.0; fl *= 1.002)
    {
        const Schwelle s = analyse(r, kLippe, fl);
        if (s.pm <= 0.0) continue;
        std::size_t n = 0;
        while (n + 1 < r.spitzen.size() && r.spitzen[n + 1] < s.hz) ++n;
        if (r.spitzen[n] > s.hz) continue;
        je[n].push_back({fl, s.pm, s.hz});
    }
    return je;
}

Ort talVon(const std::vector<Ort>& o)
{
    Ort t;
    for (const Ort& p : o)
        if (t.pm == 0.0 || p.pm < t.pm) t = p;
    return t;
}

/// Der Ort mit der kleinsten Schwelle, an dem der Ton an der Schwelle auf `hz` liegt (zwischen Nachbarn im Raster).
Ort aufTon(const std::vector<Ort>& o, double hz)
{
    Ort best;
    for (std::size_t i = 0; i + 1 < o.size(); ++i)
    {
        const Ort &a = o[i], &c = o[i + 1];
        if (c.fl > a.fl * 1.003 || (a.hz - hz) * (c.hz - hz) > 0.0 || std::abs(1200.0 * std::log2(c.hz / a.hz)) > 5.0) continue;
        const double t = (hz - a.hz) / (c.hz - a.hz);
        const double pm = a.pm + t * (c.pm - a.pm);
        if (best.pm == 0.0 || pm < best.pm) best = {a.fl + t * (c.fl - a.fl), pm, hz};
    }
    return best;
}

constexpr int kGitter = 22;  // Zuglaengen 0 … 1,06 m

std::string taste(int k, const std::vector<std::vector<double>>& talHz)
{
    const double ziel = 440.0 * std::exp2((k - 69) / 12.0);
    // 1. je Naturton die Zuglaenge aus dem Gitter (Ton im Tal faellt mit dem Zug)
    int nWahl = -1;
    double zWahl = 1e9;
    for (int n = 0; n < 14; ++n)
        for (int i = 0; i + 1 < kGitter; ++i)
        {
            const double a = talHz[static_cast<std::size_t>(i)][static_cast<std::size_t>(n)],
                         b = talHz[static_cast<std::size_t>(i + 1)][static_cast<std::size_t>(n)];
            if (a <= 0.0 || b <= 0.0 || (a - ziel) * (b - ziel) > 0.0) continue;
            const double z = kZugMax * (i + std::log(a / ziel) / std::log(a / b)) / (kGitter - 1);
            if (z < zWahl)
            {
                zWahl = z;
                nWahl = n;
            }
            break;
        }
    bool imTal = nWahl >= 0;
    if (!imTal)
    {
        // kein Naturton traegt die Taste im Tal: Zug am Anschlag, der Naturton, dessen Tal am naechsten liegt
        double nah = 1e9;
        for (int n = 0; n < 14; ++n)
            for (const int i : {0, kGitter - 1})
            {
                const double a = talHz[static_cast<std::size_t>(i)][static_cast<std::size_t>(n)];
                if (a <= 0.0) continue;
                const double c = std::abs(1200.0 * std::log2(a / ziel));
                if (c < nah)
                {
                    nah = c;
                    nWahl = n;
                    zWahl = i == 0 ? 0.0 : kZugMax;
                }
            }
    }
    char b[400];
    std::string aus;
    // 2. genau: einmal nachstellen (Sekante am Gitterabstand), dann der Ort auf dem Ton
    Instrument in = posaune(zWahl);
    Raster r = rasterVon(in);
    std::vector<std::vector<Ort>> je = orte(r);
    if (imTal && static_cast<std::size_t>(nWahl) < je.size())
    {
        const Ort t = talVon(je[static_cast<std::size_t>(nWahl)]);
        if (t.pm > 0.0)
        {
            // Ton ~ 1 / (Grundlaenge + Zug): Zug um das Verhaeltnis nachstellen
            const double ganz = (nWahl + 1) * 343.2 / (2.0 * t.hz);  // wirksame Laenge der Bohrung, ungefaehr
            zWahl = std::clamp(zWahl + ganz * (t.hz / ziel - 1.0), 0.0, kZugMax);
            in = posaune(zWahl);
            r = rasterVon(in);
            je = orte(r);
        }
    }
    const Ort tal = static_cast<std::size_t>(nWahl) < je.size() ? talVon(je[static_cast<std::size_t>(nWahl)]) : Ort{};
    Ort ort = static_cast<std::size_t>(nWahl) < je.size() ? aufTon(je[static_cast<std::size_t>(nWahl)], ziel) : Ort{};
    const char* art = imTal ? "Tal " : "Lippe";
    if (ort.pm <= 0.0)
    {
        ort = tal;  // der Ton an der Schwelle erreicht die Taste nicht: vom Tal aus, die Lippe stellt im Dauerzustand
        art = imTal ? "Tal*" : "Lippe*";
    }
    std::snprintf(b, sizeof b, "%3d  %7.2f |  %2d  %5.3f  %-6s | %6.0f  %+6.1f  %5.2f  %5.2f |", k, ziel, nWahl + 1, zWahl, art, ort.pm,
                  tal.pm > 0.0 ? 1200.0 * std::log2(tal.hz / ziel) : 0.0, tal.pm > 0.0 ? ort.pm / tal.pm : 0.0, ort.pm / gilbert(ziel));
    aus += b;
    if (ort.pm <= 0.0) return aus + " keine Schwelle\n";
    // 3. Zeitschritt
    const Filter f = filterFuer(in, 512, 2048);
    const double beta = 1.96 + (1.63 - 1.96) * zWahl / kZugMax;
    const auto ueb = [&](double hz) { return uebertragung(in, f.zc, hz); };
    double fl = ort.fl, laVor = -1e9;
    const auto rechne = [&](double mal) {
        double dauer = ziel < 100.0 ? 4.0 : 2.5;
        const auto lauf = [&](double x, double druck) { return laufW(in, f, kLippe, x, druck, dauer, beta); };
        double flHier = fl;
        s252::Punkt p = s252::punkt(lauf, ueb, ziel, ort.pm, mal, flHier, kFensterS);
        if (std::string(p.stand) == "kein Ton" || std::abs(p.stetig - 1.0) > 0.1)
        {
            dauer = 6.0;
            flHier = fl;
            p = s252::punkt(lauf, ueb, ziel, ort.pm, mal, flHier, kFensterS);
        }
        if (std::string(p.stand) == "ok") fl = flHier;
        return p;
    };
    for (const double mal : {1.25, 2.06, 3.4})
    {
        const s252::Punkt p = rechne(mal);
        const bool steht = std::string(p.stand) == "ok" && std::abs(p.stetig - 1.0) <= 0.1 && p.hubRel > 0.5;
        if (steht)
            std::snprintf(b, sizeof b, " %5.2f %+5.1f %5.1f %5.1f %5.2f %6.1f |", p.druck / 1e3, p.cent, p.schall.la, p.schall.lk, p.halb, p.kesselMin / 1e3);
        else
            std::snprintf(b, sizeof b, " %5.2f %-28s |", p.druck / 1e3,
                          std::string(p.stand) == "ok" ? (p.hubRel <= 0.5 ? "kein Ton (Hub klein)" : "nicht eingeschwungen") : p.stand);
        aus += b;
        if (steht) laVor = p.schall.la;
    }
    // 4. Ende der Kennlinie
    std::string ende = " kein Ende bis 32 kPa / 10 S";
    for (const double mal : {4.0, 5.0, 6.0, 8.0, 10.0})
    {
        if (mal * ort.pm > 32000.0) break;
        const s252::Punkt p = rechne(mal);
        const bool steht = std::string(p.stand) == "ok" && std::abs(p.stetig - 1.0) <= 0.1 && p.hubRel > 0.5;
        if (!steht || p.schall.la < laVor - 3.0)
        {
            std::snprintf(b, sizeof b, " Ende bei %4.1f S = %5.1f kPa (%s)", mal, p.druck / 1e3, steht ? "Pegel faellt" : p.stand);
            ende = b;
            break;
        }
        laVor = p.schall.la;
    }
    return aus + ende + "\n";
}

int umfang(int von, int bis, bool pedal)
{
    // Gitter: Ton im Tal je Naturton und Zuglaenge
    std::vector<std::vector<double>> talHz(kGitter, std::vector<double>(14, 0.0));
    std::vector<std::function<std::string()>> gitter;
    for (int i = 0; i < kGitter; ++i)
        gitter.emplace_back([i, &talHz] {
            const std::vector<std::vector<Ort>> je = orte(rasterVon(posaune(kZugMax * i / (kGitter - 1))));
            for (std::size_t n = 0; n < 14 && n < je.size(); ++n) talHz[static_cast<std::size_t>(i)][n] = talVon(je[n]).hz;
            return std::string();
        });
    s252::parallel(gitter, stdout, 2);
    std::printf("# Ton im Tal je Naturton 1-12 bei Zug zu / Zug ganz (Hz):\n#  zu  :");
    for (int n = 0; n < 12; ++n) std::printf(" %6.1f", talHz[0][static_cast<std::size_t>(n)]);
    std::printf("\n#  ganz:");
    for (int n = 0; n < 12; ++n) std::printf(" %6.1f", talHz[kGitter - 1][static_cast<std::size_t>(n)]);
    std::printf("\n# Taste Ziel Hz | Naturton Zug m Art | S Pa  Tal Cent  S/Tal  S/Gilbert | pp 1,25 S: kPa Cent dB(A) dB(K) halb s Kessel min kPa |"
                " mf 2,06 S: … | ff 3,4 S: … | Ende der Kennlinie\n");
    std::fflush(stdout);
    std::vector<std::function<std::string()>> auftraege;
    if (pedal) auftraege.emplace_back([&talHz] { return taste(34, talHz); });
    for (int k = von; k <= bis; ++k) auftraege.emplace_back([k, &talHz] { return taste(k, talHz); });
    s252::parallel(auftraege, stdout, 2);
    return 0;
}

}  // namespace schleife

int main(int argc, char** argv)
{
    if (argc > 2) return schleife::umfang(std::atoi(argv[1]), std::atoi(argv[2]), false);
    return schleife::umfang(40, 77, true);
}
