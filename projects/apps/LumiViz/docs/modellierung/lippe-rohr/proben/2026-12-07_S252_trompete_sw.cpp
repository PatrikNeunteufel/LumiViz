// S252, LR18 a (erster Weg): die Trompete an der vermessenen Bohrung der Smith-Watkins-B-Trompete mit Kelly-Screamer-
// Mundstueck aus Harrison-Harsley 2018 Abb. 4.15 (PDF S. 152; 59 Punkte aus den Vektordaten, 2026-12-07_S252_trompete_sw.py).
// Zielgroesse: die gemessene Eingangsimpedanz desselben Instruments, Abb. 4.16 (PDF S. 153, schwarze Kurve, J. Chick).
//  1. Spitzen 1-12 der gerechneten Eingangsimpedanz gegen die gemessenen und gegen n * 116,54 Hz.
//  2. Lippe nach HP5 a (mu 9, Guete 20, 12 mm): Ton im Tal an den Naturtoenen 2-6 gegen B3 F4 B4 D5 F5; der Ruhespalt je
//     Naturton, der die Schwelle der Analyse auf Doc Tab. I bringt; Gesetz H(f_L).
//  3. Je Taste 54-82 wie 2026-12-07_S252_umfang_trompete.cpp (Ventile als gerechnete Zylinderlaenge L (2^(k/12) - 1) mit
//     L = c / (2 * 116,54 Hz) = 1,4725 m - nicht gemessen), dazu Fletcher GC am groessten Druck an C4, F4, C5, F5.
// Aufteilung fuer die Schleife: Eingangsglied = Mundstueck und Mundrohr bis x = 0,3183 m, Zylinder 0,3183-0,8413 m
// (Radius 5,876-5,900 mm, gerechnet mit 5,888 mm), Rest = Schallstueck ab 0,8413 m.
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe> [1 = nur Teil 1 und 2]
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

// x m, Radius mm (Abb. 4.15)
const double kProfil[][2] = {
    {0.00000, 8.669}, {0.00100, 8.150}, {0.00199, 7.640}, {0.00299, 6.899}, {0.00399, 6.149}, {0.00500, 4.794}, {0.00600, 3.691}, {0.00700, 2.766},
    {0.00800, 2.476}, {0.00899, 2.230}, {0.00999, 2.081}, {0.01200, 2.040}, {0.01599, 2.040}, {0.05230, 2.900}, {0.05730, 3.101}, {0.06230, 3.249},
    {0.06729, 3.401}, {0.07230, 3.549}, {0.07730, 3.751}, {0.08230, 3.899}, {0.08729, 4.050}, {0.08739, 4.850}, {0.08829, 4.800}, {0.08840, 4.349},
    {0.09130, 4.349}, {0.09630, 4.400}, {0.09830, 4.349}, {0.16029, 5.049}, {0.21030, 5.399}, {0.26029, 5.701}, {0.28530, 5.850}, {0.31830, 5.876},
    {0.72630, 5.876}, {0.74130, 5.900}, {0.84130, 5.900}, {0.94130, 6.451}, {0.98130, 6.899}, {1.03130, 7.451}, {1.04130, 7.649}, {1.08130, 8.251},
    {1.13130, 9.149}, {1.14131, 9.401}, {1.18131, 10.249}, {1.24231, 12.250}, {1.28831, 15.002}, {1.30380, 16.549}, {1.31730, 18.301},
    {1.32731, 20.202}, {1.33531, 22.351}, {1.34330, 24.699}, {1.34831, 27.299}, {1.35431, 30.152}, {1.35881, 33.350}, {1.36381, 36.902},
    {1.36780, 40.700}, {1.37130, 45.002}, {1.37580, 49.751}, {1.37830, 54.901}, {1.38131, 63.502}};
constexpr std::size_t kZylVon = 31, kZylBis = 34;  // Punkte 0,3183 m und 0,8413 m

// gemessen, Abb. 4.16 (schwarz): Hz, MOhm
const double kGemessen[][2] = {{81.3, 71.5},  {230.3, 62.6},  {347.5, 72.9},  {461.9, 107.0}, {582.2, 122.0}, {694.2, 151.0}, {800.8, 164.0},
                               {906.5, 122.0}, {1020.8, 68.8}, {1141.3, 45.9}, {1262.0, 33.5}, {1376.0, 24.4}};

Instrument sw(double zusatz)
{
    Instrument t;
    t.name = "Trompete Smith-Watkins (Harrison-Harsley 2018 Abb. 4.15)";
    const auto fuege = [](Bohrung& b, std::size_t von, std::size_t bis) {
        for (std::size_t i = von; i < bis; ++i)
        {
            const double l = kProfil[i + 1][0] - kProfil[i][0];
            if (l > 1e-9) b.abschnitte.push_back({l, kProfil[i][1] * 1e-3, kProfil[i + 1][1] * 1e-3});
        }
    };
    fuege(t.eingang, 0, kZylVon);
    t.zylR = 0.005888;
    t.zylL = kProfil[kZylBis][0] - kProfil[kZylVon][0] + zusatz;
    fuege(t.rest, kZylBis, std::size(kProfil) - 1);
    return t;
}

const char* kNamen[12] = {"C", "Cis", "D", "Dis", "E", "F", "Fis", "G", "Gis", "A", "B", "H"};
double tasteHz(int t) { return 440.0 * std::exp2((t - 69) / 12.0); }

// Ruhespalt H(f_L) = gH0 * (f_L / 246,4)^gP; Vorgabe: das Gesetz aus §3.2 (an der Soares-Bohrung bestimmt)
double gH0 = 0.592e-3, gP = -0.66;
Lippe lippeT(double fl) { return Lippe{9.0, 20.0, 0.012, gH0 * std::pow(fl / 246.4, gP) * fl}; }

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
    std::vector<Ort> orte, tal;
};

Griff baue(int bits, double stimmzug)
{
    const double l = 343.2 / (2.0 * 116.54);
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
    g.in = sw(g.zusatz);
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

/// Das Tal des Naturtons n (Index n - 1) bei festem Ruhespalt h.
Ort talMit(const Raster& r, std::size_t n, double h)
{
    Ort best;
    for (double fl = 0.70 * r.spitzen[n]; fl < 1.25 * r.spitzen[n]; fl *= 1.003)
    {
        const Schwelle s = analyse(r, Lippe{9.0, 20.0, 0.012, h * fl}, fl);
        if (s.pm <= 0.0 || s.hz < r.spitzen[n] || (n + 1 < r.spitzen.size() && s.hz > r.spitzen[n + 1])) continue;
        if (best.pm == 0.0 || s.pm < best.pm) best = {fl, s.pm, s.hz, static_cast<int>(n + 1)};
    }
    return best;
}

}  // namespace

int main(int argc, char** argv)
{
    const bool nurAnalyse = argc > 1 && std::atoi(argv[1]) == 1;
    const Instrument offen = sw(0.0);
    const Raster r = rasterVon(offen);
    double laenge = 0.0;
    for (const Abschnitt& a : offen.eingang.abschnitte) laenge += a.laengeM;
    std::printf("== 1. %s: Eingangsglied %.4f m, Zylinder %.4f m, Bohrung %.4f m; Luft 20 Grad C\n", offen.name.c_str(), laenge, offen.zylL, kProfil[58][0]);
    std::printf("    n  gerechnet Hz  MOhm | gemessen Hz  MOhm | Lage Cent  Hoehe %%  | gerechnet / gemessen gegen n * 116,54 Hz, Cent\n");
    {
        Bohrung ganz;
        ganz.abschnitte = offen.eingang.abschnitte;
        ganz.abschnitte.push_back({offen.zylL, offen.zylR, offen.zylR});
        for (const Abschnitt& a : offen.rest.abschnitte) ganz.abschnitte.push_back(a);
        for (std::size_t n = 0; n < 12 && n < r.spitzen.size(); ++n)
        {
            const double z = std::abs(eingangsImpedanz(ganz, r.spitzen[n])) / 1e6;
            std::printf("   %2zu   %8.1f  %6.1f |   %7.1f  %6.1f |  %+6.1f   %+6.1f   |  %+6.0f / %+6.0f\n", n + 1, r.spitzen[n], z, kGemessen[n][0], kGemessen[n][1],
                        1200.0 * std::log2(r.spitzen[n] / kGemessen[n][0]), 100.0 * (z / kGemessen[n][1] - 1.0),
                        1200.0 * std::log2(r.spitzen[n] / ((n + 1) * 116.54)), 1200.0 * std::log2(kGemessen[n][0] / ((n + 1) * 116.54)));
        }
    }

    // Teil 2
    const int tasten[5] = {58, 65, 70, 74, 77};
    const double doc[5] = {1047, 1788, 2477, 3158, 4109};
    std::printf("\n== 2. Lippe nach HP5 a. (a) mit dem Ruhespalt aus §3.2 (0,592 mm (f_L / 246,4)^-0,66): Ton im Tal gegen die Tasten; (b) der Ruhespalt,\n");
    std::printf("      der die Schwelle am Tal auf Doc Tab. I bringt\n");
    std::printf("    n  Taste Hz | (a) Tal Hz  Cent  f_L Hz  S Pa  S/Doc | (b) H mm  f_L Hz  Tal Hz  Cent gg. Taste  ueber der Spitze Cent  Pa/Hz\n");
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (int n = 2; n <= 6; ++n)
    {
        const double hz = tasteHz(tasten[n - 2]);
        const auto idx = static_cast<std::size_t>(n - 1);
        // (a)
        Ort a;
        for (double fl = 0.7 * r.spitzen[idx]; fl < 1.25 * r.spitzen[idx]; fl *= 1.003)
        {
            const Schwelle s = analyse(r, lippeT(fl), fl);
            if (s.pm <= 0.0 || s.hz < r.spitzen[idx] || s.hz > r.spitzen[idx + 1]) continue;
            if (a.pm == 0.0 || s.pm < a.pm) a = {fl, s.pm, s.hz, n};
        }
        // (b)
        double lo = std::log(0.02e-3), hi = std::log(3e-3);
        for (int i = 0; i < 24; ++i)
        {
            const double m = 0.5 * (lo + hi);
            const Ort t = talMit(r, idx, std::exp(m));
            if (t.pm > 0.0 && t.pm < doc[n - 2])
                lo = m;
            else
                hi = m;
        }
        const double h = std::exp(0.5 * (lo + hi));
        const Ort b = talMit(r, idx, h);
        std::printf("   %2d   %6.1f  |  %6.1f  %+5.0f  %6.1f  %5.0f  %4.2f  |  %5.3f   %6.1f  %6.1f      %+5.0f              %+5.0f           %4.1f\n", n, hz, a.hz,
                    1200.0 * std::log2(a.hz / hz), a.fl, a.pm, a.pm / doc[n - 2], 1e3 * h, b.fl, b.hz, 1200.0 * std::log2(b.hz / hz),
                    1200.0 * std::log2(b.hz / r.spitzen[idx]), b.pm / b.hz);
        const double x = std::log(b.fl / 246.4), y = std::log(h);
        sx += x;
        sy += y;
        sxx += x * x;
        sxy += x * y;
    }
    const double p = (5.0 * sxy - sx * sy) / (5.0 * sxx - sx * sx), h0 = std::exp((sy - p * sx) / 5.0);
    std::printf("   Gesetz (kleinste Quadrate in ln): H = %.3f mm * (f_L / 246,4 Hz)^%.3f\n", 1e3 * h0, p);
    gH0 = h0;
    gP = p;
    if (nurAnalyse) return 0;

    // Teil 3
    // Stimmzug: zusaetzliche Zylinderlaenge, bis der Median der Toene im Tal an den Naturtoenen 2-6 auf den Tasten liegt
    const auto median = [&](double stimmzug, bool drucke) {
        const Griff g = baue(0, stimmzug);
        std::vector<double> c;
        for (int n = 2; n <= 6; ++n)
        {
            const Ort t = g.tal[static_cast<std::size_t>(n - 1)];
            c.push_back(1200.0 * std::log2(t.hz / tasteHz(tasten[n - 2])));
            if (drucke) std::printf(" %+.0f (S/Doc %.2f)", c.back(), t.pm / doc[n - 2]);
        }
        std::sort(c.begin(), c.end());
        return c[2];
    };
    double lo = 0.0, hi = 0.20;
    for (int i = 0; i < 11; ++i)
    {
        const double m = 0.5 * (lo + hi);
        if (median(m, false) > 0.0)
            lo = m;
        else
            hi = m;
    }
    const double stimmzug = 0.5 * (lo + hi);
    std::printf("\n== 2c. Stimmzug %+.4f m (Zylinder %.4f m): Ton im Tal an den Naturtoenen 2-6 gegen die Tasten, Cent:", stimmzug, offen.zylL + stimmzug);
    std::printf("; Median %+.1f\n", median(stimmzug, true));
    std::vector<Griff> griffe;
    for (int b = 0; b < 8; ++b) griffe.push_back(baue(b, stimmzug));
    std::printf("\n== 3. Je Taste mit dem Gesetz aus Teil 2 und dem Stimmzug aus 2c. Griff: Ventil 1 = 2, Ventil 2 = 1, Ventil 3 = 3 Halbtoene (gerechnete Laengen).\n");
    std::printf("      Je Staerke: Stand, Cent, dB(A), dB(K) in 1 m, Zeit bis zum halben Hub s, Kessel min kPa. Ende = erstes Vielfaches von S, an dem der Pegel > 3 dB faellt.\n");
    std::printf(" Taste Name   Hz    Griff n  beta  Tal Cent  f_L Hz  H mm    S Pa  Pa/Hz S/Doc S/Tal | pp 1,25 S                                  | mf 2,06 S"
                "                                  | ff 3,4 S                                   | Ende\n");
    // Fletcher GC: Taste, groesster Druck kPa, dB(A)
    const double fletcher[4][3] = {{60, 6.6, 102}, {65, 6.8, 103}, {72, 12.6, 108}, {77, 19.8, 112}};
    std::vector<std::function<std::string()>> auftraege;
    for (int taste = 54; taste <= 82; ++taste)
    {
        const double hz = tasteHz(taste);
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
        double fDruck = 0.0, fDb = 0.0;
        for (const auto& f : fletcher)
            if (static_cast<int>(f[0]) == taste)
            {
                fDruck = f[1] * 1e3;
                fDb = f[2];
            }
        auftraege.emplace_back([k, wahl, ort, hz, fDruck, fDb] {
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
            if (fDruck > 0.0)
            {
                fl = ort.fl;
                const s252::Punkt p = rechne(fDruck / ort.pm);
                char b[160];
                std::snprintf(b, sizeof b, " || Fletcher GC %.1f kPa (%.2f S): %s, %.1f dB(A) gegen %.0f gemessen (%+.1f)", fDruck / 1e3, fDruck / ort.pm, p.stand, p.schall.la, fDb,
                              p.schall.la - fDb);
                ende += b;
            }
            return aus + ende + "\n";
        });
    }
    s252::parallel(auftraege, stdout, 2);
    return 0;
}
