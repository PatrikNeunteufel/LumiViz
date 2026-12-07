// S252, LR18 a: die Smith-Watkins-Trompete (Harrison-Harsley 2018 Abb. 4.15, Bohrung wie 2026-12-07_S252_trompete_sw.cpp)
// je Taste mit Standardgriffen, physikalischen Ventilzuegen, dem Stimmzug im mf am Dauerzustand und einem Kennfeld der
// Lippenfrequenz statt der Sekante.
//  1. Ventile: drei Zuege fester Laenge L (2^(k/12) - 1), L = c / (2 * 116,54 Hz) = 1,4725 m (Ventil 2: 1, Ventil 1: 2,
//     Ventil 3: 3 Halbtoene); Kombinationen als Summe (wie am Instrument, dadurch zu hoch). Nicht gemessen.
//  2. Stimmzug: zusaetzliche Zylinderlaenge, bis der Median des gespielten Tons (Lippe am Tal, Blasdruck 2,06 * S des Tals,
//     Dauerzustand) an den offenen Naturtoenen 2-6 auf den Tasten B3 F4 B4 D5 F5 liegt.
//  3. Je Taste 54-82 (klingend; notiert Gis3 ... C6) der Standardgriff. Ort: die Lippenfrequenz, bei der der Ton des
//     Naturtons an der Schwelle auf der Taste liegt, sonst sein Tal. Kennfeld der Lippenfrequenz vom Ort bis zum Tal, je
//     4 % darueber hinaus (ohne Ort auf der Taste 12 % unter das Tal), in Schritten von 0,5 %; Blasdruck = 1,25 / 2,06 /
//     3,4 mal die Schwelle S der Analyse bei dieser Lippenfrequenz (LR14 a: die Schwelle am gestellten Ton); Lauf 4 s
//     (unter 300 Hz 6 s). Beste Stelle = der Ton steht, liegt innerhalb +-60 Cent der Taste und ihr am naechsten.
//     (Ein erster Lauf mit festem S am Ort und 21 Stellen um den Ort verfehlte 59-62: das Feld reichte nicht bis zum Tal.)
//  4. Ende der Kennlinie an der besten Stelle des ff (4 / 5 / 6 * S, hoechstens 32 kPa); Fletcher GC am groessten Druck.
// Lippe nach HP5 a (mu 9, Guete 20, 12 mm) mit H = 0,448 mm (f_L / 246,4 Hz)^-0,608 (an dieser Bohrung gegen Doc Tab. I).
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe> [Threads, Vorgabe 6] [Stimmzug m; ohne: aus Teil 2]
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

// x m, Radius mm (Harrison-Harsley 2018 Abb. 4.15, aus den Vektordaten; wie 2026-12-07_S252_trompete_sw.cpp)
const double kProfil[][2] = {
    {0.00000, 8.669}, {0.00100, 8.150}, {0.00199, 7.640}, {0.00299, 6.899}, {0.00399, 6.149}, {0.00500, 4.794}, {0.00600, 3.691}, {0.00700, 2.766},
    {0.00800, 2.476}, {0.00899, 2.230}, {0.00999, 2.081}, {0.01200, 2.040}, {0.01599, 2.040}, {0.05230, 2.900}, {0.05730, 3.101}, {0.06230, 3.249},
    {0.06729, 3.401}, {0.07230, 3.549}, {0.07730, 3.751}, {0.08230, 3.899}, {0.08729, 4.050}, {0.08739, 4.850}, {0.08829, 4.800}, {0.08840, 4.349},
    {0.09130, 4.349}, {0.09630, 4.400}, {0.09830, 4.349}, {0.16029, 5.049}, {0.21030, 5.399}, {0.26029, 5.701}, {0.28530, 5.850}, {0.31830, 5.876},
    {0.72630, 5.876}, {0.74130, 5.900}, {0.84130, 5.900}, {0.94130, 6.451}, {0.98130, 6.899}, {1.03130, 7.451}, {1.04130, 7.649}, {1.08130, 8.251},
    {1.13130, 9.149}, {1.14131, 9.401}, {1.18131, 10.249}, {1.24231, 12.250}, {1.28831, 15.002}, {1.30380, 16.549}, {1.31730, 18.301},
    {1.32731, 20.202}, {1.33531, 22.351}, {1.34330, 24.699}, {1.34831, 27.299}, {1.35431, 30.152}, {1.35881, 33.350}, {1.36381, 36.902},
    {1.36780, 40.700}, {1.37130, 45.002}, {1.37580, 49.751}, {1.37830, 54.901}, {1.38131, 63.502}};
constexpr std::size_t kZylVon = 31, kZylBis = 34;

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
Lippe lippeT(double fl) { return Lippe{9.0, 20.0, 0.012, 0.448e-3 * std::pow(fl / 246.4, -0.608) * fl}; }

constexpr double kL = 343.2 / (2.0 * 116.54);  // wirksame Laenge der offenen B-Trompete
// Bit 0 = Ventil 1 (2 Halbtoene), Bit 1 = Ventil 2 (1), Bit 2 = Ventil 3 (3)
const double kVentil[3] = {kL * (1.122462048309373 - 1.0), kL * (1.0594630943592953 - 1.0), kL * (1.189207115002721 - 1.0)};

struct Ort
{
    double fl = 0.0, pm = 0.0, hz = 0.0;
    int n = 0;
};

struct Griff
{
    int bits = 0, halbtoene = 0;
    double zusatz = 0.0, beta = 1.2, zuHoch = 0.0;
    Instrument in;
    Filter f;
    Raster r;
    std::vector<Ort> orte, tal;
};

Griff baue(int bits, double stimmzug, bool mitFilter)
{
    Griff g;
    g.bits = bits;
    double ventile = 0.0;
    const int halb[3] = {2, 1, 3};
    for (int k = 0; k < 3; ++k)
        if (bits & (1 << k))
        {
            ventile += kVentil[k];
            g.halbtoene += halb[k];
        }
    g.zusatz = stimmzug + ventile;
    // wie viel die Summe der Zuege gegen die ideale Laenge fuer diese Zahl Halbtoene zu kurz ist, in Cent
    g.zuHoch = 1200.0 * std::log2(kL * std::exp2(g.halbtoene / 12.0) / (kL + ventile));
    g.in = sw(g.zusatz);
    double rest = 0.0;
    for (const Abschnitt& a : g.in.rest.abschnitte)
        rest += std::abs(a.radiusAusM - a.radiusEinM) < 1e-12 ? a.laengeM * g.in.zylR / a.radiusEinM
                                                               : a.laengeM * g.in.zylR * std::log(a.radiusAusM / a.radiusEinM) / (a.radiusAusM - a.radiusEinM);
    g.beta = 1.2 * (g.in.zylL + rest) / g.in.zylL;
    g.r = rasterVon(g.in);
    const Raster& r = g.r;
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
    if (mitFilter) g.f = filterFuer(g.in, 512, 2048);
    return g;
}

/// Die Stelle des Naturtons n, an der der Ton an der Schwelle auf `hz` liegt (kleinste Schwelle, kein Sprung).
Ort aufTon(const Griff& g, int n, double hz)
{
    Ort best;
    for (std::size_t i = 0; i + 1 < g.orte.size(); ++i)
    {
        const Ort &a = g.orte[i], &c = g.orte[i + 1];
        if (a.n != n || c.n != n || std::abs(1200.0 * std::log2(c.hz / a.hz)) > 3.0 || (a.hz - hz) * (c.hz - hz) > 0.0) continue;
        const double t = (hz - a.hz) / (c.hz - a.hz);
        const double pm = a.pm + t * (c.pm - a.pm);
        if (best.pm == 0.0 || pm < best.pm) best = {a.fl + t * (c.fl - a.fl), pm, hz, n};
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

/// Ein Punkt des Kennfelds.
struct Mess
{
    bool endlich = false, steht = false, richtig = false;
    double fl = 0.0, hz = 0.0, cent = 0.0, la = -200.0, lk = -200.0, halb = -1.0, kmin = 0.0, hub = 0.0, s = 0.0;
};

Mess miss(const Griff& g, double fl, double druck, double zielHz)
{
    Mess m;
    m.fl = fl;
    const double dauer = zielHz < 300.0 ? 6.0 : 4.0;
    const s252::Lauf l = laufW(g.in, g.f, lippeT(fl), fl, druck, dauer, g.beta);
    m.endlich = l.endlich;
    if (!l.endlich) return m;
    double hi = 0.0;
    const double endHub = s252::hub(l.kessel, dauer - kFensterS, dauer, &m.kmin, &hi);
    m.hub = endHub / druck;
    if (m.hub < 0.02) return m;
    m.hz = s252::grundton(l.fluss);
    if (m.hz <= 0.0) return m;
    m.cent = 1200.0 * std::log2(m.hz / zielHz);
    m.richtig = std::abs(m.cent) <= 60.0;
    const double stetig = endHub / std::max(1e-9, s252::hub(l.kessel, dauer - 3.0 * kFensterS, dauer - 2.0 * kFensterS));
    m.steht = std::abs(stetig - 1.0) <= 0.03 && m.hub > 0.5;
    const auto ueb = [&](double x) { return uebertragung(g.in, g.f.zc, x); };
    const s252::Schall s = s252::schall(l.aussen, m.hz, dauer - kFensterS, dauer, ueb);
    m.la = s.la;
    m.lk = s.lk;
    m.halb = s252::halbZeit(l.kessel, m.hz, endHub);
    return m;
}

struct Feld
{
    Mess best;
    bool hat = false;
    int breite = 0;      // Zahl der Stellen, an denen der richtige Ton steht
    int innerhalb = 0;   // davon auf +-10 Cent
    std::string sonst;   // was an den uebrigen Stellen geschieht
};

/// Die Schwelle der Analyse bei der Lippenfrequenz fl (der Ton, der dort zuerst anspricht); 0 = keine.
double schwelleBei(const Griff& g, double fl)
{
    const Schwelle s = analyse(g.r, lippeT(fl), fl);
    return s.pm;
}

/// Kennfeld von flVon bis flBis in Schritten von 0,5 %. `mal` > 0: Blasdruck = mal * Schwelle bei dieser Lippenfrequenz
/// (LR14 a: die Schwelle am gestellten Ton); sonst der feste Blasdruck `druck`.
Feld feld(const Griff& g, double flVon, double flBis, double mal, double druck, double zielHz)
{
    Feld f;
    int stumm = 0, anders = 0, waechst = 0;
    for (double fl = flVon; fl <= flBis * 1.0001; fl *= std::exp(0.005))
    {
        const double s = schwelleBei(g, fl);
        if (mal > 0.0 && s <= 0.0)
        {
            ++stumm;
            continue;
        }
        Mess m = miss(g, fl, mal > 0.0 ? mal * s : druck, zielHz);
        m.s = s;
        if (!m.endlich || m.hz <= 0.0)
        {
            ++stumm;
            continue;
        }
        if (!m.richtig)
        {
            ++anders;
            continue;
        }
        if (!m.steht)
        {
            ++waechst;
            continue;
        }
        ++f.breite;
        if (std::abs(m.cent) <= 10.0) ++f.innerhalb;
        if (!f.hat || std::abs(m.cent) < std::abs(f.best.cent))
        {
            f.best = m;
            f.hat = true;
        }
    }
    char b[64];
    std::snprintf(b, sizeof b, "%d/%d/%d", stumm, anders, waechst);
    f.sonst = b;
    return f;
}

// klingende Taste 54 ... 82 -> Griff (Bits) und Naturton; notiert = klingend + 2
struct Standard
{
    int bits, n;
};
Standard standard(int klingend)
{
    const int notiert = klingend + 2;
    // notiert 54 (Fis3) ... 84 (C6)
    static const Standard tab[] = {{7, 2}, {5, 2}, {6, 2}, {3, 2}, {1, 2}, {2, 2}, {0, 2},          // Fis3 ... C4
                                   {7, 3}, {5, 3}, {6, 3}, {3, 3}, {1, 3}, {2, 3}, {0, 3},          // Cis4 ... G4
                                   {6, 4}, {3, 4}, {1, 4}, {2, 4}, {0, 4},                          // Gis4 ... C5
                                   {3, 5}, {1, 5}, {2, 5}, {0, 5},                                  // Cis5 ... E5
                                   {1, 6}, {2, 6}, {0, 6},                                          // F5 ... G5
                                   {6, 8}, {3, 8}, {1, 8}, {2, 8}, {0, 8}};                         // Gis5 ... C6
    return tab[notiert - 54];
}

struct Zeile
{
    bool hat[3] = {false, false, false};
    double cent[3] = {0, 0, 0}, la[3] = {0, 0, 0}, lk[3] = {0, 0, 0};
    double sDoc = 0.0;
};

}  // namespace

int main(int argc, char** argv)
{
    const unsigned threads = argc > 1 ? static_cast<unsigned>(std::max(1, std::atoi(argv[1]))) : 6u;
    std::printf("== 1. Ventilzuege (L = %.4f m): Ventil 2 %.4f m, Ventil 1 %.4f m, Ventil 3 %.4f m; Kombinationen als Summe, zu hoch um\n", kL, kVentil[1], kVentil[0],
                kVentil[2]);
    for (const int b : {3, 6, 5, 7})
    {
        double v = 0.0;
        int h = 0;
        const int halb[3] = {2, 1, 3};
        for (int k = 0; k < 3; ++k)
            if (b & (1 << k))
            {
                v += kVentil[k];
                h += halb[k];
            }
        std::printf("   Griff %-3s (%d Halbtoene): %.4f m statt %.4f m, %+.1f Cent\n", griffName(b).c_str(), h, v, kL * (std::exp2(h / 12.0) - 1.0),
                    1200.0 * std::log2(kL * std::exp2(h / 12.0) / (kL + v)));
    }

    // 2. Stimmzug im mf am Dauerzustand
    const int offen[5] = {58, 65, 70, 74, 77};
    const auto median = [&](double z, bool drucke) {
        const Griff g = baue(0, z, true);
        std::vector<double> c(5, 0.0);
        std::vector<std::thread> pool;
        std::vector<Mess> m(5);
        for (int n = 2; n <= 6; ++n)
            pool.emplace_back([&, n] {
                const Ort t = g.tal[static_cast<std::size_t>(n - 1)];
                m[static_cast<std::size_t>(n - 2)] = miss(g, t.fl, 2.06 * t.pm, tasteHz(offen[n - 2]));
            });
        for (std::thread& t : pool) t.join();
        for (int n = 2; n <= 6; ++n)
        {
            const Ort t = g.tal[static_cast<std::size_t>(n - 1)];
            const Mess& x = m[static_cast<std::size_t>(n - 2)];
            c[static_cast<std::size_t>(n - 2)] = x.hz > 0.0 ? x.cent : 1200.0 * std::log2(t.hz / tasteHz(offen[n - 2]));
            if (drucke)
                std::printf("   Naturton %d: an der Schwelle %+6.1f Cent (S %5.0f Pa, S/Doc %.2f), im mf %+6.1f Cent%s\n", n, 1200.0 * std::log2(t.hz / tasteHz(offen[n - 2])), t.pm,
                            t.pm / loglogDoc(tasteHz(offen[n - 2])), x.cent, x.steht ? "" : " (steht nicht)");
        }
        std::vector<double> s = c;
        std::sort(s.begin(), s.end());
        return s[2];
    };
    double stimmzug = 0.0;
    if (argc > 2)
        stimmzug = std::atof(argv[2]);
    else
    {
        double lo = 0.0, hi = 0.20;
        for (int i = 0; i < 10; ++i)
        {
            const double m = 0.5 * (lo + hi);
            if (median(m, false) > 0.0)
                lo = m;
            else
                hi = m;
        }
        stimmzug = 0.5 * (lo + hi);
    }
    std::printf("\n== 2. Stimmzug im mf (Lippe am Tal, 2,06 * S, Dauerzustand): %+.4f m (an der Schwelle 0,0691 m); Zylinder %.4f m, Bohrung %.4f m\n", stimmzug,
                0.5230 + stimmzug, kProfil[58][0] + stimmzug);
    const double med = median(stimmzug, true);
    std::printf("   Median im mf %+.1f Cent\n", med);
    std::fflush(stdout);

    // 3. Griffe
    std::vector<Griff> griffe(8);
    {
        std::vector<std::thread> pool;
        for (const int b : {0, 1, 2, 3, 5, 6, 7}) pool.emplace_back([&, b] { griffe[static_cast<std::size_t>(b)] = baue(b, stimmzug, true); });
        for (std::thread& t : pool) t.join();
    }
    std::printf("\n== 3. Je Taste (klingend), Standardgriff. Tal: Ton im Tal des Naturtons gegen die Taste (Cent), Schwelle dort (Pa), Schwelle am Ort\n");
    std::printf("      'Ton an der Schwelle auf der Taste' gegen das Tal. Kennfeld der Lippenfrequenz vom Ort bis zum Tal (je 4 %% darueber hinaus, 0,5 %%-Schritte);\n");
    std::printf("      Blasdruck = 1,25 / 2,06 / 3,4 mal die Schwelle S der Analyse bei dieser Lippenfrequenz. Je Staerke die beste Stelle: Blasdruck kPa, S / Doc,\n");
    std::printf("      Cent, dB(A), dB(K) in 1 m, Zeit bis zum halben Hub s, Kessel min kPa, Stellen mit stehendem richtigem Ton / davon auf +-10 Cent,\n");
    std::printf("      uebrige Stellen stumm/anderer Ton/nicht eingeschwungen.\n");
    std::printf(" Taste Name   Hz   Griff n  Tal Cent  Pa  Ort/Tal | pp 1,25 S                                               | mf 2,06 S                      "
                "                         | ff 3,4 S                                                | Ende der Kennlinie\n");
    const double fletcher[4][3] = {{60, 6.6, 102}, {65, 6.8, 103}, {72, 12.6, 108}, {77, 19.8, 112}};
    std::vector<Zeile> zeilen(29);
    std::vector<std::function<std::string()>> auftraege;
    for (int taste = 54; taste <= 82; ++taste)
    {
        const double hz = tasteHz(taste);
        const Standard st = standard(taste);
        const Griff* g = &griffe[static_cast<std::size_t>(st.bits)];
        Ort ort = aufTon(*g, st.n, hz);
        const bool aufDerTaste = ort.pm > 0.0;
        if (!aufDerTaste && static_cast<std::size_t>(st.n) <= g->tal.size()) ort = g->tal[static_cast<std::size_t>(st.n - 1)];
        char kopf[256];
        if (ort.pm <= 0.0)
        {
            std::snprintf(kopf, sizeof kopf, "  %2d   %-3s%d %6.1f  %-3s  %d  der Naturton spricht bei keiner Lippenfrequenz zuerst an\n", taste, kNamen[taste % 12], taste / 12 - 1, hz,
                          griffName(st.bits).c_str(), st.n);
            const std::string k = kopf;
            auftraege.emplace_back([k] { return k; });
            continue;
        }
        const Ort talN = g->tal[static_cast<std::size_t>(st.n - 1)];
        std::snprintf(kopf, sizeof kopf, "  %2d   %-3s%d %6.1f  %-3s  %d  %+5.0f  %5.0f  %4.2f |", taste, kNamen[taste % 12], taste / 12 - 1, hz, griffName(st.bits).c_str(), st.n,
                      talN.pm > 0.0 ? 1200.0 * std::log2(talN.hz / hz) : 0.0, talN.pm, ort.pm / (talN.pm > 0.0 ? talN.pm : ort.pm));
        const std::string k = kopf;
        Zeile* z = &zeilen[static_cast<std::size_t>(taste - 54)];
        // das Feld reicht vom Ort bis zum Tal, je 4 % (ohne Ort auf der Taste: 12 % unter das Tal) darueber hinaus
        const double talFl = talN.pm > 0.0 ? talN.fl : ort.fl;
        const double flVon = std::min(ort.fl, talFl) * std::exp(aufDerTaste ? -0.04 : -0.12), flBis = std::max(ort.fl, talFl) * std::exp(0.04);
        double fDruck = 0.0, fDb = 0.0;
        for (const auto& f : fletcher)
            if (static_cast<int>(f[0]) == taste)
            {
                fDruck = f[1] * 1e3;
                fDb = f[2];
            }
        auftraege.emplace_back([k, g, hz, z, fDruck, fDb, flVon, flBis] {
            std::string aus = k;
            const double mal[3] = {1.25, 2.06, 3.4};
            Mess letzte;
            bool hatLetzte = false;
            for (int i = 0; i < 3; ++i)
            {
                const Feld f = feld(*g, flVon, flBis, mal[i], 0.0, hz);
                char b[200];
                if (f.hat)
                {
                    std::snprintf(b, sizeof b, " %5.2f %4.2f %+5.1f %5.1f %5.1f %5.2f %6.1f %2d/%2d %-8s |", mal[i] * f.best.s / 1e3, f.best.s / loglogDoc(hz), f.best.cent,
                                  f.best.la, f.best.lk, f.best.halb, f.best.kmin / 1e3, f.breite, f.innerhalb, f.sonst.c_str());
                    if (i == 1 || z->sDoc == 0.0) z->sDoc = f.best.s / loglogDoc(hz);
                    z->hat[i] = std::abs(f.best.cent) <= 10.0;
                    z->cent[i] = f.best.cent;
                    z->la[i] = f.best.la;
                    z->lk[i] = f.best.lk;
                    letzte = f.best;
                    hatLetzte = true;
                }
                else
                    std::snprintf(b, sizeof b, " kein stehender richtiger Ton                 %-8s  |", f.sonst.c_str());
                aus += b;
            }
            std::string ende = " kein Ende bis 6 S / 32 kPa";
            if (!hatLetzte)
                ende = " -";
            else
            {
                double laVor = letzte.la;
                for (const double m : {4.0, 5.0, 6.0})
                {
                    if (m * letzte.s > 32000.0) break;
                    const Mess x = miss(*g, letzte.fl, m * letzte.s, hz);
                    const bool haelt = x.endlich && x.hz > 0.0 && x.richtig && x.hub > 0.5;
                    if (!haelt || x.la < laVor - 3.0)
                    {
                        char b[96];
                        std::snprintf(b, sizeof b, " %.0f S = %.1f kPa (%s, %.1f dB(A))", m, m * letzte.s / 1e3, haelt ? "Pegel faellt" : "Ton haelt nicht", x.la);
                        ende = b;
                        break;
                    }
                    laVor = x.la;
                }
            }
            if (fDruck > 0.0)
            {
                const Feld f = feld(*g, flVon, flBis, 0.0, fDruck, hz);
                char b[200];
                if (f.hat)
                    std::snprintf(b, sizeof b, " || Fletcher GC %.1f kPa (%.2f S): %+.1f Cent, %.1f dB(A) gegen %.0f gemessen (%+.1f), %d Stellen", fDruck / 1e3,
                                  fDruck / std::max(1.0, f.best.s), f.best.cent, f.best.la, fDb, f.best.la - fDb, f.breite);
                else
                    std::snprintf(b, sizeof b, " || Fletcher GC %.1f kPa: kein stehender richtiger Ton (%s)", fDruck / 1e3, f.sonst.c_str());
                ende += b;
            }
            return aus + ende + "\n";
        });
    }
    s252::parallel(auftraege, stdout, threads);

    // 4. Zusammenfassung
    std::printf("\n== 4. Zusammenfassung\n");
    const char* st[3] = {"pp", "mf", "ff"};
    for (int i = 0; i < 3; ++i)
    {
        int traegt = 0;
        double loK = 1e9, hiK = -1e9, loA = 1e9, hiA = -1e9;
        std::string nicht;
        for (int t = 54; t <= 82; ++t)
        {
            const Zeile& z = zeilen[static_cast<std::size_t>(t - 54)];
            if (z.hat[i])
            {
                ++traegt;
                loK = std::min(loK, z.lk[i]);
                hiK = std::max(hiK, z.lk[i]);
                loA = std::min(loA, z.la[i]);
                hiA = std::max(hiA, z.la[i]);
            }
            else
                nicht += " " + std::to_string(t);
        }
        std::printf("   %s: %d von 29 Tasten tragen auf +-10 Cent; nicht:%s; Pegel ueber die tragenden Tasten %.1f dB(A), %.1f dB(K) (Grenze 22 LU)\n", st[i], traegt,
                    nicht.empty() ? " -" : nicht.c_str(), hiA - loA, hiK - loK);
    }
    const int wechsel[3][2] = {{58, 59}, {65, 66}, {70, 71}};
    const char* wname[3] = {"C4 -> Cis4 (notiert; klingend B3 -> H3)", "G4 -> Gis4 (klingend F4 -> Fis4)", "C5 -> Cis5 (klingend B4 -> H4)"};
    for (int w = 0; w < 3; ++w)
    {
        const Zeile &a = zeilen[static_cast<std::size_t>(wechsel[w][0] - 54)], &b = zeilen[static_cast<std::size_t>(wechsel[w][1] - 54)];
        std::printf("   Registerwechsel %s: Sprung dB(A) pp / mf / ff:", wname[w]);
        for (int i = 0; i < 3; ++i)
            if (a.la[i] != 0.0 && b.la[i] != 0.0)
                std::printf(" %+.1f", b.la[i] - a.la[i]);
            else
                std::printf(" -");
        std::printf("\n");
    }
    double loS = 1e9, hiS = -1e9;
    for (const Zeile& z : zeilen)
        if (z.sDoc > 0.0)
        {
            loS = std::min(loS, z.sDoc);
            hiS = std::max(hiS, z.sDoc);
        }
    std::printf("   Schwelle am Ort gegen Doc Tab. I (in ln f fortgesetzt): %.2f ... %.2f\n", loS, hiS);
    return 0;
}
