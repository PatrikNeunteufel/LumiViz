// S250, 34m-6 Punkt (3): der Ruhespalt der Lippe je Naturton, so dass die Schwelle der Analyse an der Bohrung von LumiViz
// die gemessene trifft (das Verfahren von Doc, Vergez & Hannebicq 2023, HP5 a) — Posaune (Conn 88H nach Braden, LR7 a)
// gegen Gilbert u. a. 2018 Tenor (HP6 a), Trompete (Soares u. a. 2025 Abb. 4) gegen Doc Tab. I.
// Bau: 2026-12-06_S245_bau.bat. Analyse wie 2026-12-06_S246_schwelle_linear.cpp, der Ruhespalt hier fest je Lauf.
#include "gemeinsam/Rohr.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <numbers>
#include <string>
#include <vector>

using namespace ic;

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr double kSchritt = 0.1, kVon = 15.0, kBis = 1400.0;

struct Lippe
{
    double mu, q, breite;
};

std::vector<Abschnitt> besselHorn(double laengeM, double r0, double r1, double eps, int stuecke = 40)
{
    const double d1 = laengeM / (std::pow(r1 / r0, 1.0 / eps) - 1.0);
    const auto r = [&](double x) { return r1 * std::pow((d1 + laengeM - x) / d1, -eps); };
    std::vector<Abschnitt> a;
    for (int i = 0; i < stuecke; ++i)
    {
        const double x0 = laengeM * i / stuecke, x1 = laengeM * (i + 1) / stuecke;
        a.push_back({x1 - x0, r(x0), r(x1)});
    }
    return a;
}

const double kBradenProfil[][2] = {
    {0.000, 1.2868},  {0.897, 1.2288},  {1.408, 1.1124},  {1.708, 1.0071},  {1.878, 0.9090},  {2.049, 0.8252},  {2.175, 0.7454},
    {2.261, 0.6763},  {2.390, 0.6108},  {2.516, 0.5527},  {2.602, 0.5019},  {2.731, 0.4546},  {2.857, 0.4108},  {3.157, 0.3710},
    {4.523, 0.4108},  {5.761, 0.4546},  {6.957, 0.5019},  {7.809, 0.5527},  {7.897, 0.5562},  {7.897, 0.6290},  {9.945, 0.6000},
    {11.056, 0.6000}, {11.823, 0.6072}, {13.275, 0.6145}, {14.215, 0.6218}, {15.026, 0.6290}, {17.075, 0.6325}, {18.823, 0.6398},
    {20.105, 0.6470}, {21.985, 0.6543}, {24.204, 0.6580}, {26.126, 0.6653}};

Bohrung posaune()
{
    Bohrung p;
    for (std::size_t i = 0; i + 1 < std::size(kBradenProfil); ++i)
    {
        const double l = (kBradenProfil[i + 1][0] - kBradenProfil[i][0]) * 0.01;
        if (l > 1e-9) p.abschnitte.push_back({l, kBradenProfil[i][1] * 0.01, kBradenProfil[i + 1][1] * 0.01});
    }
    for (const Abschnitt& a : std::vector<Abschnitt>{{1.39439, 0.00695, 0.00695}, {0.26910, 0.00725, 0.00725}, {0.21990, 0.00755, 0.00990},
                                                      {0.06732, 0.00990, 0.00990}, {0.05336, 0.01053, 0.01105}})
        p.abschnitte.push_back(a);
    const double b[4][4] = {{0.15042, 0.01105, 0.01507, 1.260}, {0.15042, 0.01507, 0.02228, 0.894}, {0.09685, 0.02228, 0.04118, 0.494},
                            {0.05593, 0.04118, 0.10860, 1.110}};
    for (const auto& s : b)
        for (const Abschnitt& x : besselHorn(s[0], s[1], s[2], s[3])) p.abschnitte.push_back(x);
    return p;
}

Bohrung trompete()
{
    Bohrung t;
    t.abschnitte = {{0.010, 0.008, 0.008}, {0.005, 0.008, 0.002}, {0.070, 0.002, 0.005}, {0.840, 0.005, 0.005},
                    {0.350, 0.005, 0.015}, {0.040, 0.015, 0.020}, {0.040, 0.020, 0.060}};
    return t;
}

struct Raster
{
    std::vector<Komplex> y;
    std::vector<double> spitzen, hoehe;
};

Raster rasterVon(const Bohrung& b)
{
    Raster r;
    for (double f = kVon; f <= kBis; f += kSchritt) r.y.push_back(1.0 / eingangsImpedanz(b, f));
    for (std::size_t i = 1; i + 1 < r.y.size(); ++i)
    {
        const double a = 1.0 / std::abs(r.y[i - 1]), c = 1.0 / std::abs(r.y[i]), d = 1.0 / std::abs(r.y[i + 1]);
        if (c > a && c >= d)
        {
            r.spitzen.push_back(kVon + (static_cast<double>(i) + 0.5 * (a - d) / (a - 2.0 * c + d)) * kSchritt);
            r.hoehe.push_back(c);
        }
    }
    return r;
}

struct Schwelle
{
    double pm = 0.0, hz = 0.0, fl = 0.0;
};

Schwelle schwelle(const Raster& r, const Lippe& l, double fl, double hRuhe)
{
    const Luft luft;
    const double wl = 2.0 * kPi * fl;
    Schwelle beste;
    bool hatVor = false;
    double fVor = 0.0, pmVor = 0.0, hzVor = 0.0;
    const auto i0 = static_cast<std::size_t>(std::max(0.0, std::ceil((fl - kVon) / kSchritt)));
    for (std::size_t i = i0; i < r.y.size(); ++i)
    {
        const double hz = kVon + static_cast<double>(i) * kSchritt;
        if (hz > 2.5 * fl) break;
        const Komplex y = r.y[i];
        const double om = 2.0 * kPi * hz;
        const double d = (wl * wl - om * om) * (wl * wl - om * om) + (om * wl / l.q) * (om * wl / l.q);
        const double imG = -(om * wl / l.q) / d / l.mu, reG = (wl * wl - om * om) / d / l.mu;
        if (y.imag() <= 0.0)
        {
            hatVor = false;
            continue;
        }
        const double a = -y.imag() / imG;
        const double pm = 0.5 * luft.dichte * (a / l.breite) * (a / l.breite);
        const double h0 = hRuhe + pm / (l.mu * wl * wl);
        const double b = l.breite * h0 / std::sqrt(2.0 * luft.dichte * pm);
        const double f = y.real() + a * reG + b;
        if (hatVor && (f > 0.0) != (fVor > 0.0))
        {
            const double t = fVor / (fVor - f);
            const double p = pmVor + t * (pm - pmVor);
            if (beste.pm == 0.0 || p < beste.pm) beste = {p, hzVor + t * (hz - hzVor), fl};
        }
        hatVor = true;
        fVor = f;
        pmVor = pm;
        hzVor = hz;
    }
    return beste;
}

/// Das Tal der Schwelle ueber f_L an der Spitze `n` (1-basiert) bei festem Ruhespalt.
Schwelle tal(const Raster& r, const Lippe& l, int n, double hRuhe)
{
    Schwelle beste;
    const double sp = r.spitzen[static_cast<std::size_t>(n - 1)];
    const double naechste = static_cast<std::size_t>(n) < r.spitzen.size() ? r.spitzen[static_cast<std::size_t>(n)] : 1e9;
    for (double fl = 0.5 * sp; fl < 1.05 * sp; fl *= 1.0025)
    {
        const Schwelle s = schwelle(r, l, fl, hRuhe);
        if (s.pm <= 0.0 || s.hz < sp || s.hz >= naechste) continue;
        if (beste.pm == 0.0 || s.pm < beste.pm) beste = s;
    }
    return beste;
}

void tabelle(const char* name, const Raster& r, const Lippe& l, const std::vector<int>& toene, const std::vector<double>& ziel,
             const std::vector<double>& quelleSpaltMm, const std::vector<double>& quelleFl, double gesetzK)
{
    std::printf("\n== %s; Lippe mu %.2f kg/m2, Q %.0f, w %.0f mm\n", name, l.mu, l.q, l.breite * 1e3);
    std::printf("    n  Spitze Hz  |Z| MOhm  Ziel Pa   H mm    f_L Hz  f_L/Spitze  Ton gg. Spitze  H*f_L mm Hz  h0 mm   | Quelle: H mm  f_L Hz  -> P Pa\n");
    for (std::size_t i = 0; i < toene.size(); ++i)
    {
        const int n = toene[i];
        // H so, dass das Tal das Ziel trifft (die Schwelle waechst mit H)
        double lo = 1e-6, hi = 3e-3;
        for (int it = 0; it < 40; ++it)
        {
            const double m = 0.5 * (lo + hi);
            const Schwelle s = tal(r, l, n, m);
            if (s.pm > 0.0 && s.pm < ziel[i])
                lo = m;
            else
                hi = m;
        }
        const double hs = 0.5 * (lo + hi);
        const Schwelle s = tal(r, l, n, hs);
        const double sp = r.spitzen[static_cast<std::size_t>(n - 1)];
        const double h0 = hs + s.pm / (l.mu * (2.0 * kPi * s.fl) * (2.0 * kPi * s.fl));
        std::printf("   %2d  %8.1f   %6.1f   %6.0f   %.3f   %6.1f    %.3f        %+5.0f Cent     %6.1f     %.3f", n, sp,
                    r.hoehe[static_cast<std::size_t>(n - 1)] / 1e6, ziel[i], hs * 1e3, s.fl, s.fl / sp, 1200.0 * std::log2(s.hz / sp), hs * 1e3 * s.fl, h0 * 1e3);
        if (!quelleSpaltMm.empty())
        {
            const Schwelle q = schwelle(r, l, quelleFl[i], quelleSpaltMm[i] * 1e-3);
            const Schwelle qt = tal(r, l, n, quelleSpaltMm[i] * 1e-3);
            std::printf("   |  %.3f  %6.1f  -> %6.0f (Tal %6.0f)", quelleSpaltMm[i], quelleFl[i], q.pm, qt.pm);
        }
        else if (gesetzK > 0.0)
        {
            // das Gesetz H = k / f_L: selbstkonsistent am Tal
            Schwelle g;
            for (double fl = 0.5 * sp; fl < 1.05 * sp; fl *= 1.0025)
            {
                const Schwelle x = schwelle(r, l, fl, gesetzK / fl);
                if (x.pm <= 0.0 || x.hz < sp) continue;
                if (g.pm == 0.0 || x.pm < g.pm) g = x;
            }
            std::printf("   |  %.3f  %6.1f  -> %6.0f", gesetzK / g.fl * 1e3, g.fl, g.pm);
        }
        std::printf("\n");
    }
}

}  // namespace

int main()
{
    const Raster rp = rasterVon(posaune()), rt = rasterVon(trompete());
    // Posaune: Gilbert u. a. 2018 Tenor, Naturton 2-8; Lippe Matteoli Tab. 1; daneben das Gesetz H = 0,074 m Hz / f_L
    const std::vector<double> tenor = {944, 1372, 1779, 2333, 2888, 3916, 5109};
    tabelle("Posaune (Conn 88H nach Braden), Ziel Gilbert u. a. 2018 Tenor", rp, {1.0 / 0.11, 7.0, 0.012}, {2, 3, 4, 5, 6, 7, 8}, tenor, {}, {}, 0.074);
    // dasselbe mit der gemessenen Guete der Lippe (Newton 2009: 1,5-2,4) — traegt das Modell sie?
    tabelle("Posaune, Guete 2 (gemessen, Newton 2009)", rp, {1.0 / 0.11, 2.0, 0.012}, {2, 3, 4, 5, 6, 7, 8}, tenor, {}, {}, 0.074);
    tabelle("Posaune, Guete 4", rp, {1.0 / 0.11, 4.0, 0.012}, {2, 3, 4, 5, 6, 7, 8}, tenor, {}, {}, 0.074);
    tabelle("Posaune, Guete 10", rp, {1.0 / 0.11, 10.0, 0.012}, {2, 3, 4, 5, 6, 7, 8}, tenor, {}, {}, 0.074);
    // ein Gesetz H = k / f_L je Guete: k so, dass keine Schwelle an den Naturtoenen 2-8 ueber der Messung liegt (HP6 a)
    std::printf("\n== Posaune: Gesetz H = k / f_L je Guete, k so gross wie moeglich mit Schwelle <= Messung an den Naturtoenen 2-8\n");
    std::printf("    Q    k m Hz   Schwelle / Tenor an 2 … 8                          kleinstes   Ton gg. Spitze 2 … 8 Cent\n");
    for (const double q : {6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 15.0, 20.0})
    {
        const Lippe l{1.0 / 0.11, q, 0.012};
        const auto reihe = [&](double k, std::vector<double>& v, std::vector<double>& cent) {
            v.clear();
            cent.clear();
            for (int n = 2; n <= 8; ++n)
            {
                const double sp = rp.spitzen[static_cast<std::size_t>(n - 1)];
                Schwelle g;
                for (double fl = 0.5 * sp; fl < 1.08 * sp; fl *= 1.0025)
                {
                    const Schwelle x = schwelle(rp, l, fl, k / fl);
                    if (x.pm <= 0.0 || x.hz < sp) continue;
                    if (g.pm == 0.0 || x.pm < g.pm) g = x;
                }
                v.push_back(g.pm > 0.0 ? g.pm / tenor[static_cast<std::size_t>(n - 2)] : 1e9);
                cent.push_back(g.pm > 0.0 ? 1200.0 * std::log2(g.hz / sp) : 0.0);
            }
            return *std::max_element(v.begin(), v.end());
        };
        std::vector<double> v, cent;
        double lo = 1e-4, hi = 0.5;
        for (int it = 0; it < 30; ++it)
        {
            const double m = 0.5 * (lo + hi);
            if (reihe(m, v, cent) <= 1.0)
                lo = m;
            else
                hi = m;
        }
        (void)reihe(lo, v, cent);
        std::printf("   %4.0f  %.4f  ", q, lo);
        for (const double x : v) std::printf(" %.2f", x);
        std::printf("      %.2f     ", *std::min_element(v.begin(), v.end()));
        for (const double x : cent) std::printf(" %+.0f", x);
        std::printf("\n");
    }
    // Trompete: Doc, Vergez & Hannebicq 2023 Tab. I (Ziel) und Tab. II (Lippe; daneben ihr Ruhespalt und f_L an unserer Bohrung)
    const std::vector<double> doc = {1047, 1788, 2477, 3158, 4109};
    tabelle("Trompete (Soares Abb. 4), Ziel Doc u. a. 2023 Tab. I", rt, {9.0, 20.0, 0.012}, {2, 3, 4, 5, 6}, doc,
            {0.242, 0.218, 0.190, 0.172, 0.168}, {235, 340, 467, 586, 703}, 0.0);
    // Gegenprobe Fletcher & Tarnopolsky 1999: Schwelle 4-8 Pa/Hz
    std::printf("\nGegenprobe Fletcher & Tarnopolsky 1999 (4-8 Pa/Hz): Doc Tab. I gegen den gespielten Ton (klingend B3, F4, B4, D5, F5):");
    const double ton[5] = {233.1, 349.2, 466.2, 587.3, 698.5};
    for (int i = 0; i < 5; ++i) std::printf(" %.1f", doc[static_cast<std::size_t>(i)] / ton[i]);
    std::printf(" Pa/Hz\n");
    return 0;
}
