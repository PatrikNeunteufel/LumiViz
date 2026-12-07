// S252, 34m-6 Haltepunkt Umfang: (1) die gestimmte Trompete (Soares mit Stimmzug +49,8 mm, Griffwahl wie
// 2026-12-07_S252_umfang_trompete.cpp) gegen Fletcher & Tarnopolsky 1999 Abb. 1 (Spieler GC): dB(A) in 1 m bei genau den
// gemessenen Blasdruecken (kleinster, groesster, drei geometrisch dazwischen), Ton ueber die Lippe auf der Taste gehalten.
// Steht der Ton aus der Ruhe nicht, wird von 1,5 * S heruntergestellt (Blasdruck klingt mit 0,5 s auf den Zielwert ab,
// Lauf 6 s). (2) Gegenprobe der Pegelmessung: LZ und LA aus den Teiltoenen (s252::schall) gegen dieselben Groessen aus dem
// Spektrum des Zeitsignals (FFT 2^14, Hann, alle Linien 20 Hz - 12 kHz mal |Uebertragung|^2).
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe> [Stimmzug m, Vorgabe 0.0498]. Ein Faden (die Probe stellt Globale um).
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
    double beta = 1.2;
    Instrument in;
    std::vector<Ort> orte, tal;
};

Griff baue(int bits, double stimmzug)
{
    const double l = 1.355;
    const double v[3] = {l * (std::exp2(2.0 / 12.0) - 1.0), l * (std::exp2(1.0 / 12.0) - 1.0), l * (std::exp2(3.0 / 12.0) - 1.0)};
    Griff g;
    g.bits = bits;
    double zusatz = stimmzug;
    for (int k = 0; k < 3; ++k)
        if (bits & (1 << k))
        {
            zusatz += v[k];
            ++g.ventile;
        }
    g.in = trompete();
    g.in.zylL += zusatz;
    double rest = 0.0;
    for (const Abschnitt& a : g.in.rest.abschnitte)
        rest += std::abs(a.radiusAusM - a.radiusEinM) < 1e-12 ? a.laengeM * g.in.zylR / a.radiusEinM
                                                               : a.laengeM * g.in.zylR * std::log(a.radiusAusM / a.radiusEinM) / (a.radiusAusM - a.radiusEinM);
    g.beta = 1.2 * (g.in.zylL + rest) / g.in.zylL;
    const Raster r = rasterVon(g.in);
    g.tal.assign(r.spitzen.size(), Ort{});
    for (double fl = 80.0; fl < 1350.0; fl *= 1.002)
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

/// LZ und LA aus dem Spektrum des Zeitsignals (letzte 2^14 Takte, Hann): mittleres Quadrat = 2 / (N sum w^2) sum |X_k|^2.
void ausSpektrum(const std::vector<double>& x, const std::function<Komplex(double)>& ueb, double& lz, double& la)
{
    constexpr std::size_t n = 1 << 14;
    std::vector<Komplex> a(n);
    double w2 = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / n);
        a[i] = w * x[x.size() - n + i];
        w2 += w * w;
    }
    s252::fft(a);
    double z = 0.0, aa = 0.0;
    for (std::size_t k = 1; k < n / 2; ++k)
    {
        const double f = static_cast<double>(k) * kRate / n;
        if (f < 20.0 || f > 12000.0) continue;
        const double q = 2.0 * std::norm(a[k]) / (static_cast<double>(n) * w2) * std::norm(ueb(f));
        z += q;
        aa += q * std::pow(10.0, 0.1 * s252::aDb(f));
    }
    lz = 10.0 * std::log10(std::max(1e-30, z) / 4e-10);
    la = 10.0 * std::log10(std::max(1e-30, aa) / 4e-10);
}

}  // namespace

int main(int argc, char** argv)
{
    const double stimmzug = argc > 1 ? std::atof(argv[1]) : 0.0498;
    std::vector<Griff> griffe;
    for (int b = 0; b < 8; ++b) griffe.push_back(baue(b, stimmzug));
    // Fletcher & Tarnopolsky 1999 Abb. 1, Spieler GC (abgelesen, Bericht 41 der Werkbank): Taste, kleinster / groesster
    // Blasdruck kPa, dB(A) in 1 m dort
    const struct
    {
        int taste;
        double p0, p1;
        int l0, l1;
    } gc[] = {{53, 1.6, 5.5, 63, 100}, {60, 2.0, 6.6, 74, 102}, {65, 2.8, 6.8, 82, 103}, {72, 3.3, 12.6, 81, 108}, {77, 4.7, 19.8, 88, 112}, {84, 6.8, 23.4, 93, 112}};
    std::printf("== 1. Gestimmte Trompete (Stimmzug %+.4f m) gegen Fletcher & Tarnopolsky 1999 Abb. 1, Spieler GC\n", stimmzug);
    std::printf("   je Blasdruck: kPa (mal S) Stand Cent dB(A); 'h' = von 1,5 S heruntergestellt. Steigung = dB(A) je Verdopplung des Blasdrucks.\n");
    struct Probe
    {
        const Griff* g;
        double fl, hz, druck, s;
        bool herunter;
    };
    std::vector<Probe> proben;
    for (const auto& t : gc)
    {
        const double hz = tasteHz(t.taste);
        const Griff* wahl = nullptr;
        Ort ort;
        double best = 1e9;
        for (const Griff& g : griffe)
        {
            const Ort o = aufTon(g, hz);
            if (o.pm <= 0.0) continue;
            const double c = std::abs(1200.0 * std::log2(hz / g.tal[static_cast<std::size_t>(o.n - 1)].hz)) + 3.0 * g.ventile;
            if (c < best)
            {
                best = c;
                wahl = &g;
                ort = o;
            }
        }
        std::printf("\n Taste %d %s%d %.1f Hz:", t.taste, kNamen[t.taste % 12], t.taste / 12 - 1, hz);
        if (!wahl)
        {
            std::printf(" kein Griff bringt den Ton an der Schwelle auf die Taste — ausgelassen\n");
            continue;
        }
        std::printf(" Griff %s, Naturton %d, S %.0f Pa (kleinster gemessener Druck = %.2f S, groesster = %.2f S)\n", griffName(wahl->bits).c_str(), ort.n, ort.pm,
                    t.p0 * 1e3 / ort.pm, t.p1 * 1e3 / ort.pm);
        const Filter f = filterFuer(wahl->in, 512, 2048);
        const auto ueb = [&](double x) { return uebertragung(wahl->in, f.zc, x); };
        double fl = ort.fl;
        std::vector<std::pair<double, double>> kurve;  // Druck, dB(A)
        for (int i = 0; i < 5; ++i)
        {
            const double druck = 1e3 * t.p0 * std::pow(t.p1 / t.p0, i / 4.0);
            double dauer = 2.5;
            const auto lauf = [&](double x, double d) { return laufW(wahl->in, f, lippeT(x), x, d, dauer, wahl->beta); };
            gUeber = 0.0;
            gTauS = 0.02;
            double flHier = fl;
            s252::Punkt p = s252::punkt(lauf, ueb, hz, druck, 1.0, flHier, kFensterS);
            bool steht = std::string(p.stand) == "ok" && std::abs(p.stetig - 1.0) <= 0.05 && p.hubRel > 0.3;
            bool herunter = false;
            if (!steht)
            {
                // von 1,5 S (wenigstens dem 1,3-Fachen des Ziels) herunter, 0,5 s Zeitkonstante, 6 s
                herunter = true;
                dauer = 6.0;
                gUeber = std::max(1.5 * ort.pm, 1.3 * druck) / druck - 1.0;
                gTauS = 0.5;
                flHier = fl;
                p = s252::punkt(lauf, ueb, hz, druck, 1.0, flHier, kFensterS);
                steht = std::string(p.stand) == "ok" && std::abs(p.stetig - 1.0) <= 0.05 && p.hubRel > 0.3;
            }
            std::printf("   %5.2f kPa (%4.2f S) %s %-14s %+5.1f Cent  %5.1f dB(A)  Hub %4.2f P  stetig %.3f", druck / 1e3, druck / ort.pm, herunter ? "h" : " ",
                        steht ? "steht" : (std::string(p.stand) == "ok" ? "steht nicht" : p.stand), p.cent, p.schall.la, p.hubRel, p.stetig);
            if (i == 0) std::printf("   gemessen %d dB(A), Modell %+.1f", t.l0, p.schall.la - t.l0);
            if (i == 4) std::printf("   gemessen %d dB(A), Modell %+.1f", t.l1, p.schall.la - t.l1);
            std::printf("\n");
            if (steht)
            {
                fl = flHier;
                kurve.emplace_back(druck, p.schall.la);
                if (i == 0 || i == 4 || (t.taste == 72 && i == 2)) proben.push_back({wahl, flHier, hz, druck, ort.pm, herunter});
            }
        }
        std::printf("   Steigung dB je Verdopplung:");
        for (std::size_t i = 1; i < kurve.size(); ++i)
            std::printf(" %.1f", (kurve[i].second - kurve[i - 1].second) / std::log2(kurve[i].first / kurve[i - 1].first));
        if (kurve.size() >= 2)
            std::printf("   | ganz: Modell %.1f, gemessen %.1f", (kurve.back().second - kurve.front().second) / std::log2(kurve.back().first / kurve.front().first),
                        (t.l1 - t.l0) / std::log2(t.p1 / t.p0));
        std::printf("\n");
    }

    std::printf("\n== 2. Gegenprobe der Pegelmessung: aus den Teiltoenen (s252::schall) gegen das Spektrum des Zeitsignals (FFT 2^14, Hann, 20 Hz - 12 kHz)\n");
    std::printf("   Ton Hz   Druck kPa (mal S) | Teiltoene: LZ  LA | Spektrum: LZ  LA | Teiltoene - Spektrum: LZ  LA | Grundton Hz\n");
    for (const Probe& pr : proben)
    {
        const Filter f = filterFuer(pr.g->in, 512, 2048);
        const auto ueb = [&](double x) { return uebertragung(pr.g->in, f.zc, x); };
        const double dauer = pr.herunter ? 6.0 : 2.5;
        gUeber = pr.herunter ? std::max(1.5 * pr.s, 1.3 * pr.druck) / pr.druck - 1.0 : 0.0;
        gTauS = pr.herunter ? 0.5 : 0.02;
        const s252::Lauf l = laufW(pr.g->in, f, lippeT(pr.fl), pr.fl, pr.druck, dauer, pr.g->beta);
        const double hz = s252::grundton(l.fluss);
        const s252::Schall s = s252::schall(l.aussen, hz, dauer - kFensterS, dauer, ueb);
        double lz = 0.0, la = 0.0;
        ausSpektrum(l.aussen, ueb, lz, la);
        std::printf("   %6.1f   %5.2f (%4.2f)        |  %5.1f %5.1f   |  %5.1f %5.1f   |      %+5.2f %+5.2f           | %8.3f\n", pr.hz, pr.druck / 1e3, pr.druck / pr.s, s.lz,
                    s.la, lz, la, s.lz - lz, s.la - la, hz);
    }
    return 0;
}
