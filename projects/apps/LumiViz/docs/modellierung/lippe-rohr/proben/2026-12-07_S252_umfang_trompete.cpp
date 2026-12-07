// S252, 34m-6 Haltepunkt Umfang, Trompete: je Taste des Umfangs (54 … 82, klingend Fis3 … B5) Griff und Naturton, die
// Schwelle S am auf die Taste gestellten Ton (Analyse an der genauen Impedanz) und am Zeitschritt bei 1,25 / 2,06 / 3,4 * S
// (LR14 a) der Ton, der Pegel in 1 m, das Einschwingen, der Kessel; dazu das Ende der Kennlinie.
// Bohrung nach Soares (wie trompete() in S250), Ventile 2 / 1 / 3 Halbtoene als zusaetzliche Zylinderlaenge
// L * (2^(k/12) - 1), L = 1,355 m (wie die Vorgabe); Lippe nach HP5 a (mu 9, Guete 20, 12 mm,
// H = 0,592 mm (f_L / 246,4)^-0,66); Schmettern nach LR12 a mit beta_eff nach LR13 a je Griff.
// Teil 1: wie weit liegen die Toene im Tal der offenen Bohrung von den Tasten B3 F4 B4 D5 F5 (58 65 70 74 77); der Stimmzug
//         (zusaetzliche Zylinderlaenge), der den Median auf null bringt.
// Teil 2: je Taste. Griffwahl wie die Vorlage: der Griff, dessen Ton im Tal der Taste am naechsten liegt (3 Cent je Ventil).
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe> [Stimmzug m; ohne: aus Teil 1]
//
// Die Probe der Kennlinie wird in einem Namensraum eingebunden (ihr `main` laesst sich nicht umbenennen, sie hebt das Makro
// selbst auf); alle Koepfe, die sie braucht, stehen deshalb vorher.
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

namespace kl
{
#include "2026-12-07_S252_kennlinie_schleife.cpp"
}  // namespace kl
using namespace ic;
using namespace kl;

namespace
{

const char* kNamen[12] = {"C", "Cis", "D", "Dis", "E", "F", "Fis", "G", "Gis", "A", "B", "H"};
double tasteHz(int t) { return 440.0 * std::exp2((t - 69) / 12.0); }
Lippe lippeT(double fl) { return Lippe{9.0, 20.0, 0.012, 0.592e-3 * std::pow(fl / 246.4, -0.66) * fl}; }

struct Ort
{
    double fl = 0.0, pm = 0.0, hz = 0.0;
    int n = 0;
};

struct Griff
{
    int bits = 0, ventile = 0;
    double zusatz = 0.0, beta = 1.2;
    Instrument in;
    std::vector<Ort> orte;  // je Lippenfrequenz der Ton, der zuerst anspricht
    std::vector<Ort> tal;   // je Spitze das Tal
};

Griff baue(int bits, double stimmzug)
{
    const double l = 1.355;
    const double v[3] = {l * (std::exp2(2.0 / 12.0) - 1.0), l * (std::exp2(1.0 / 12.0) - 1.0), l * (std::exp2(3.0 / 12.0) - 1.0)};
    Griff g;
    g.bits = bits;
    g.zusatz = stimmzug;
    for (int k = 0; k < 3; ++k)
        if (bits & (1 << k))
        {
            g.zusatz += v[k];
            ++g.ventile;
        }
    g.in = trompete();
    g.in.zylL += g.zusatz;
    // LR13 a: beta_eff = 1,2 * Integral D0 / D ueber Zylinder und Rest, geteilt durch das Integral ueber den Zylinder
    double rest = 0.0;
    for (const Abschnitt& a : g.in.rest.abschnitte)
        rest += std::abs(a.radiusAusM - a.radiusEinM) < 1e-12 ? a.laengeM * g.in.zylR / a.radiusEinM
                                                               : a.laengeM * g.in.zylR * std::log(a.radiusAusM / a.radiusEinM) / (a.radiusAusM - a.radiusEinM);
    g.beta = 1.2 * (g.in.zylL + rest) / g.in.zylL;
    const Raster r = rasterVon(g.in);
    g.tal.assign(r.spitzen.size(), Ort{});
    for (double fl = 100.0; fl < 1150.0; fl *= 1.002)
    {
        const Schwelle s = analyse(r, lippeT(fl), fl);
        if (s.pm <= 0.0) continue;
        std::size_t n = 0;
        while (n + 1 < r.spitzen.size() && r.spitzen[n + 1] < s.hz) ++n;
        if (r.spitzen[n] > s.hz) continue;
        const Ort o{fl, s.pm, s.hz, static_cast<int>(n + 1)};
        g.orte.push_back(o);
        if (g.tal[n].pm == 0.0 || s.pm < g.tal[n].pm) g.tal[n] = o;
    }
    return g;
}

/// Die Stelle, an der der Ton an der Schwelle auf `hz` liegt (kleinste Schwelle, kein Sprung zwischen Nachbarn).
Ort aufTon(const Griff& g, double hz)
{
    Ort best;
    for (std::size_t i = 0; i + 1 < g.orte.size(); ++i)
    {
        const Ort &a = g.orte[i], &c = g.orte[i + 1];
        if (a.n != c.n || std::abs(1200.0 * std::log2(c.hz / a.hz)) > 3.0 || (a.hz - hz) * (c.hz - hz) > 0.0) continue;
        const double t = (hz - a.hz) / (c.hz - a.hz);
        const double pm = a.pm + t * (c.pm - a.pm);
        if (best.pm == 0.0 || pm < best.pm) best = {a.fl + t * (c.fl - a.fl), pm, hz, a.n};
    }
    return best;
}

std::string griffName(int bits)
{
    if (bits == 0) return "0";
    std::string s;
    // Ventil 1 = 2 Halbtoene (Bit 0), Ventil 2 = 1 Halbton (Bit 1), Ventil 3 = 3 Halbtoene (Bit 2)
    for (int k = 0; k < 3; ++k)
        if (bits & (1 << k)) s += static_cast<char>('1' + k);
    return s;
}

double loglogDoc(double f)
{
    const double tab[5][2] = {{233.08, 1047}, {349.23, 1788}, {466.16, 2477}, {587.33, 3158}, {698.46, 4109}};
    int i = 0;
    while (i + 2 < 5 && f > tab[i + 1][0]) ++i;
    return std::exp(std::log(tab[i][1]) + std::log(f / tab[i][0]) * std::log(tab[i + 1][1] / tab[i][1]) / std::log(tab[i + 1][0] / tab[i][0]));
}

}  // namespace

int main(int argc, char** argv)
{
    // Teil 1
    const int offen[5] = {58, 65, 70, 74, 77};
    const auto median = [&](double stimmzug, bool drucke) {
        const Griff g = baue(0, stimmzug);
        std::vector<double> c;
        for (int n = 2; n <= 6; ++n)
        {
            const Ort t = g.tal[static_cast<std::size_t>(n - 1)];
            const double cent = 1200.0 * std::log2(t.hz / tasteHz(offen[n - 2]));
            if (drucke) std::printf("   Naturton %d: Tal %7.1f Hz (f_L %6.1f, S %5.0f Pa), Taste %d %7.1f Hz, %+6.1f Cent\n", n, t.hz, t.fl, t.pm, offen[n - 2], tasteHz(offen[n - 2]), cent);
            c.push_back(cent);
        }
        std::sort(c.begin(), c.end());
        return c[2];
    };
    std::printf("== 1. Offene Bohrung nach Soares (Zylinder 0,840 m): Ton im Tal gegen die Tasten der B-Trompete\n");
    const double m0 = median(0.0, true);
    std::printf("   Median %+.1f Cent\n", m0);
    double stimmzug = 0.0;
    if (argc > 1)
        stimmzug = std::atof(argv[1]);
    else
    {
        double lo = -0.05, hi = 0.20;
        for (int i = 0; i < 12; ++i)
        {
            const double m = 0.5 * (lo + hi);
            if (median(m, false) > 0.0)
                lo = m;
            else
                hi = m;
        }
        stimmzug = 0.5 * (lo + hi);
    }
    std::printf("   Stimmzug %+.4f m (Zylinder %.4f m, Bohrung %.4f m statt 1,355 m): danach\n", stimmzug, 0.840 + stimmzug, 1.355 + stimmzug);
    std::printf("   Median %+.1f Cent\n", median(stimmzug, true));

    // Teil 2
    std::vector<Griff> griffe;
    for (int b = 0; b < 8; ++b) griffe.push_back(baue(b, stimmzug));
    std::printf("\n== 2. Je Taste (Stimmzug %+.4f m). Griff: Ventil 1 = 2, Ventil 2 = 1, Ventil 3 = 3 Halbtoene. 'Tal' = Abstand der Taste vom Ton im Tal\n", stimmzug);
    std::printf("      des Griffs. S am auf die Taste gestellten Ton; Doc = Doc u. a. 2023 Tab. I, in ln f fortgesetzt. Je Staerke: Stand, Cent,\n");
    std::printf("      dB(A), dB(K) in 1 m, Zeit bis zum halben Hub s, Kessel min kPa. Ende = erstes Vielfaches von S, an dem der Pegel > 3 dB faellt oder der Ton nicht haelt.\n");
    std::printf(" Taste Name   Hz    Griff n  beta  Tal Cent  f_L Hz  H mm    S Pa  Pa/Hz S/Doc S/Tal | pp 1,25 S                                  | mf 2,06 S"
                "                                  | ff 3,4 S                                   | Ende\n");
    std::vector<std::function<std::string()>> auftraege;
    for (int taste = 54; taste <= 82; ++taste)
    {
        const double hz = tasteHz(taste);
        // Griffwahl
        const Griff* wahl = nullptr;
        Ort ort;
        double bestCent = 1e9, talCent = 0.0, talPm = 0.0;
        for (const Griff& g : griffe)
        {
            const Ort o = aufTon(g, hz);
            if (o.pm <= 0.0) continue;
            const Ort t = g.tal[static_cast<std::size_t>(o.n - 1)];
            const double c = 1200.0 * std::log2(hz / t.hz);
            if (std::abs(c) + 3.0 * g.ventile < bestCent)
            {
                bestCent = std::abs(c) + 3.0 * g.ventile;
                wahl = &g;
                ort = o;
                talCent = c;
                talPm = t.pm;
            }
        }
        char kopf[256];
        if (!wahl)
        {
            std::snprintf(kopf, sizeof kopf, "  %2d   %-3s%d %6.1f   kein Griff bringt den Ton an der Schwelle auf die Taste\n", taste, kNamen[taste % 12], taste / 12 - 1, hz);
            const std::string k = kopf;
            auftraege.emplace_back([k] { return k; });
            continue;
        }
        std::snprintf(kopf, sizeof kopf, "  %2d   %-3s%d %6.1f   %-3s  %d  %4.2f  %+6.1f   %6.1f  %5.3f  %5.0f  %4.1f  %4.2f  %4.2f |", taste, kNamen[taste % 12], taste / 12 - 1,
                      hz, griffName(wahl->bits).c_str(), ort.n, wahl->beta, talCent, ort.fl, 1e3 * lippeT(ort.fl).k / ort.fl, ort.pm, ort.pm / hz,
                      ort.pm / loglogDoc(hz), ort.pm / talPm);
        const std::string k = kopf;
        auftraege.emplace_back([k, wahl, ort, hz] {
            const Filter f = filterFuer(wahl->in, 512, 2048);
            std::string aus = k;
            double fl = ort.fl;
            const auto ueb = [&](double x) { return uebertragung(wahl->in, f.zc, x); };
            const auto rechne = [&](double mal) {
                double dauer = 2.5;
                const auto lauf = [&](double x, double druck) { return laufW(wahl->in, f, lippeT(x), x, druck, dauer, wahl->beta); };
                double flHier = fl;
                s252::Punkt p = s252::punkt(lauf, ueb, hz, ort.pm, mal, flHier, kFensterS);
                if (std::string(p.stand) == "kein Ton" || std::abs(p.stetig - 1.0) > 0.05)
                {
                    dauer = 6.0;
                    flHier = fl;
                    p = s252::punkt(lauf, ueb, hz, ort.pm, mal, flHier, kFensterS);
                }
                if (std::string(p.stand) == "ok") fl = flHier;
                return p;
            };
            double laVor = -200.0;
            for (const double mal : {1.25, 2.06, 3.4})
            {
                const s252::Punkt p = rechne(mal);
                const bool steht = std::string(p.stand) == "ok" && std::abs(p.stetig - 1.0) <= 0.05 && p.hubRel > 0.5;
                char b[160];
                std::snprintf(b, sizeof b, " %-14s %+5.1f %5.1f %5.1f %5.2f %6.1f |", steht ? "steht" : (std::string(p.stand) == "ok" ? "schwingt ein" : p.stand), p.cent,
                              p.schall.la, p.schall.lk, p.halb, p.kesselMin / 1e3);
                aus += b;
                if (steht) laVor = p.schall.la;
            }
            // Ende der Kennlinie
            std::string ende = " > 10 (oder 32 kPa)";
            for (const double mal : {4.0, 5.0, 6.0, 8.0, 10.0})
            {
                if (mal * ort.pm > 32000.0) break;
                const s252::Punkt p = rechne(mal);
                const bool haelt = std::string(p.stand) == "ok" && p.hubRel > 0.5;
                if (!haelt || p.schall.la < laVor - 3.0)
                {
                    char b[96];
                    std::snprintf(b, sizeof b, " %.0f S = %.1f kPa (%s, %.1f dB(A))", mal, mal * ort.pm / 1e3, haelt ? "Pegel faellt" : p.stand, p.schall.la);
                    ende = b;
                    break;
                }
                laVor = p.schall.la;
            }
            return aus + ende + "\n";
        });
    }
    s252::parallel(auftraege, stdout, 2);
    return 0;
}
