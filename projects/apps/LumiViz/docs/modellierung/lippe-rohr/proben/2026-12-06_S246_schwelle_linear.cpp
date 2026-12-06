// S246: die Anblasschwelle je Naturton als lineare Stabilitaetsanalyse an der genauen Eingangsimpedanz (kein Zeitschritt,
// kein FIR). Bau: 2026-12-06_S245_bau.bat.
//
// Modell wie die Vorlage und wie Matteoli u. a. 2021 (arXiv 2112.08751) Gl. 1-3:
//   h'' + (w_L/Q) h' + w_L^2 (h - H) = (p_m - p) / mu,   u = w h sqrt(2 (p_m - p) / rho),   P = Z U.
// Gleichgewicht (Z(0) ~ 0): h0 = H + p_m / (mu w_L^2). Linear um das Gleichgewicht, s = i Omega:
//   1/Z + A G + B = 0,  A = w sqrt(2 p_m / rho),  B = w h0 / sqrt(2 rho p_m),  G = (1/mu) / (w_L^2 - Omega^2 + i Omega w_L / Q).
// Je Omega gibt der Imaginaerteil A (also p_m), der Realteil den Rest F(Omega); Nullstellen von F sind Schwellen.
//
// Lippen: V = Vorlage (mu 1,3 kg/m2, Q 5, w 10 mm, H 0,29 mm); M = Matteoli Tab. 1 (1/mu 0,11 m2/kg, Q 7, w 12 mm,
// H = 0,074 m Hz / f_L); M0 = dasselbe mit H = 0,5 mm fest.
// Bohrungen: Posaune 1. Lage, Trompete offen, Alphorn der Vorlage, Alphorn nach den Quellen (Marcinno Tab. 3 Horn 3 mit
// R1 6,5 und R5 51,5 mm, Becher nach der Ablesung der Werkbank von Abb. 3b, Mundstueck nach Schneider 1995 S. 14-17),
// dasselbe verlaengert auf Fis (a: ein Stueck in der Fuge bei 0,9 m; c: alle Laengen gestreckt).
#include "gemeinsam/Rohr.hpp"
#include "klassen/07_lippe_rohr/Blech.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <string>
#include <vector>

using namespace ic;
using namespace ic::blech;

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr double kSchritt = 0.1;  // Hz
constexpr double kVon = 15.0, kBis = 1400.0;

struct Lippe
{
    const char* name;
    double mu, q, breite, spalt, k;  // k > 0: H = k / f_L
};

const Lippe kV{"V Vorlage", 1.3, 5.0, 0.010, 2.9e-4, 0.0};
const Lippe kM{"M Matteoli H = k/f", 1.0 / 0.11, 7.0, 0.012, 5.0e-4, 7.4e-2};
const Lippe kM0{"M0 Matteoli H fest", 1.0 / 0.11, 7.0, 0.012, 5.0e-4, 0.0};

struct Rohr
{
    std::string name;
    Bohrung bohrung;
    double kesselM3 = 0.0;
    std::vector<Komplex> y;  // Admittanz mit Kessel auf dem Raster
    std::vector<double> spitzen, hoehe;
};

void rechne(Rohr& r, double bis = kBis)
{
    const Luft luft;
    const double c = r.kesselM3 / (luft.dichte * luft.schall * luft.schall);
    r.y.clear();
    for (double f = kVon; f <= bis; f += kSchritt)
        r.y.push_back(Komplex(0.0, 2.0 * kPi * f * c) + 1.0 / eingangsImpedanz(r.bohrung, f, luft));
    r.spitzen.clear();
    r.hoehe.clear();
    for (std::size_t i = 1; i + 1 < r.y.size(); ++i)
    {
        const double a = 1.0 / std::abs(r.y[i - 1]), b = 1.0 / std::abs(r.y[i]), d = 1.0 / std::abs(r.y[i + 1]);
        if (b > a && b >= d)
        {
            const double v = 0.5 * (a - d) / (a - 2.0 * b + d);
            r.spitzen.push_back(kVon + (static_cast<double>(i) + v) * kSchritt);
            r.hoehe.push_back(b);
        }
    }
}

struct Schwelle
{
    double pm = 0.0, hz = 0.0, fl = 0.0, h0 = 0.0;
};

/// Die kleinste Schwelle bei Lippenfrequenz fl; pm = 0: keine.
Schwelle schwelle(const Rohr& r, const Lippe& l, double fl)
{
    const Luft luft;
    const double wl = 2.0 * kPi * fl;
    const double hRuhe = l.k > 0.0 ? l.k / fl : l.spalt;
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
            if (beste.pm == 0.0 || p < beste.pm) beste = {p, hzVor + t * (hz - hzVor), fl, hRuhe + p / (l.mu * wl * wl)};
        }
        hatVor = true;
        fVor = f;
        pmVor = pm;
        hzVor = hz;
    }
    return beste;
}

/// Je Spitze die kleinste Schwelle ueber f_L (das Tal der U-Kurve), f_L von 30 Hz in Schritten von 0,5 %.
void tabelle(const Rohr& r, const Lippe& l, double grundHz, int bisSpitze)
{
    std::printf("%s | Lippe %s\n", r.name.c_str(), l.name);
    std::printf("   n  Spitze Hz  |Z| MOhm  P_min Pa  f_L/Spitze  Ton gg. Spitze  h0 mm%s\n", grundHz > 0.0 ? "  Ton gg. n*Grund" : "");
    std::vector<Schwelle> je(r.spitzen.size());
    for (double fl = 30.0; fl < 1100.0; fl *= 1.005)
    {
        const Schwelle s = schwelle(r, l, fl);
        if (s.pm <= 0.0) continue;
        // die Spitze unter dem Ton
        std::size_t n = 0;
        while (n + 1 < r.spitzen.size() && r.spitzen[n + 1] < s.hz) ++n;
        if (r.spitzen[n] > s.hz) continue;
        if (je[n].pm == 0.0 || s.pm < je[n].pm) je[n] = s;
    }
    for (std::size_t n = 0; n < je.size() && static_cast<int>(n) < bisSpitze; ++n)
    {
        if (je[n].pm == 0.0)
        {
            std::printf("  %2zu  %8.1f  %7.2f   keine\n", n + 1, r.spitzen[n], r.hoehe[n] / 1e6);
            continue;
        }
        std::printf("  %2zu  %8.1f  %7.2f  %8.0f      %.3f       %+5.0f Cent  %5.2f", n + 1, r.spitzen[n], r.hoehe[n] / 1e6, je[n].pm,
                    je[n].fl / r.spitzen[n], 1200.0 * std::log2(je[n].hz / r.spitzen[n]), je[n].h0 * 1e3);
        if (grundHz > 0.0) std::printf("      %+5.0f Cent", 1200.0 * std::log2(je[n].hz / (static_cast<double>(n + 1) * grundHz)));
        std::printf("\n");
    }
}

std::vector<Abschnitt> besselHorn(double laengeM, double r0, double r1, double eps, int stuecke = 60)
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

/// Das Alphorn nach den Quellen. `fuge`: ein Stueck dieser Laenge mit dem Radius an der Stelle, 0,9 m hinter dem Anfang
/// von Kegel 1 (a); `streckung`: alle Laengen der Kegel und des Bechers mal diesem Faktor (c).
Rohr alphornQuelle(double fuge, double streckung, const char* name)
{
    Rohr r;
    r.name = name;
    Bohrung& b = r.bohrung;
    // Mundstueck nach Schneider 1995 S. 15-16: Kessel 18,0 mm weit, 23 mm tief (als Trichter auf die Seele), Engnis 4,8 mm
    // auf 15 mm, danach konisch auf 10 mm am Ende bei 100 mm
    b.abschnitte.push_back({0.023, 0.009, 0.0024});
    b.abschnitte.push_back({0.015, 0.0024, 0.0024});
    b.abschnitte.push_back({0.062, 0.0024, 0.005});
    // Marcinno Tab. 3 Horn 3, R1 = 6,5 und R5 = 51,5 mm (S. 7)
    const double s = streckung;
    const double l1 = 0.53992 * s, l2 = 0.84491 * s, l3 = 0.75484 * s, l4 = 0.44494 * s;
    b.abschnitte.push_back({l1, 0.0065, 0.016});
    const double ort = 0.9 - l1;  // in Kegel 2
    if (fuge > 0.0 && ort > 0.0 && ort < l2)
    {
        const double rf = 0.016 + (0.0285 - 0.016) * ort / l2;
        b.abschnitte.push_back({ort, 0.016, rf});
        b.abschnitte.push_back({fuge, rf, rf});
        b.abschnitte.push_back({l2 - ort, rf, 0.0285});
    }
    else
        b.abschnitte.push_back({l2, 0.016, 0.0285});
    b.abschnitte.push_back({l3, 0.0285, 0.044});
    b.abschnitte.push_back({l4, 0.044, 0.0515});
    // Becher (Ablesung der Werkbank von Abb. 3b, nicht gegengelesen): r 51,5-52 mm bis 300 von 492 mm, dann auf 89,5 mm;
    // Mittellinie 590 mm -> 360 mm fast zylindrisch, 230 mm Aufweitung (Form der Aufweitung angenommen: Bessel 0,7)
    b.abschnitte.push_back({0.360 * s, 0.0515, 0.052});
    for (const Abschnitt& a : besselHorn(0.230 * s, 0.052, 0.0895, 0.7)) b.abschnitte.push_back(a);
    b.verluste = true;
    return r;
}

/// Mittlere Abweichung der Spitzen 3-12 von n * grund in Cent (Median).
double medianCent(const Rohr& r, double grund)
{
    std::vector<double> c;
    for (std::size_t n = 2; n < 12 && n < r.spitzen.size(); ++n) c.push_back(1200.0 * std::log2(r.spitzen[n] / ((n + 1.0) * grund)));
    std::sort(c.begin(), c.end());
    return c[c.size() / 2];
}

void spitzenGegenReihe(const Rohr& r, double grund)
{
    std::printf("%s: Laenge %.3f m; Spitzen gegen n * %.2f Hz in Cent:", r.name.c_str(), laenge(r.bohrung), grund);
    for (std::size_t n = 0; n < 12 && n < r.spitzen.size(); ++n) std::printf(" %+.0f", 1200.0 * std::log2(r.spitzen[n] / ((n + 1.0) * grund)));
    std::printf("\n");
}

}  // namespace

int main(int argc, char** argv)
{
    const int teil = argc > 1 ? std::atoi(argv[1]) : 0;
    const double fis = 440.0 * std::exp2((30 - 69) / 12.0);  // Fis1 = 46,249 Hz
    if (teil == 0 || teil == 1)
    {
        const BlechSpiel po = baueVorgabePosaune(false), tr = baueVorgabeTrompete(false);
        Rohr rp{"Posaune 1. Lage", ganzeBohrung(po, 0.0), po.kesselM3}, rt{"Trompete offen", ganzeBohrung(tr, 0.0), tr.kesselM3};
        rechne(rp);
        rechne(rt);
        for (const Lippe* l : {&kV, &kM, &kM0})
        {
            tabelle(rp, *l, 0.0, 12);
            tabelle(rt, *l, 0.0, 10);
        }
    }
    if (teil == 0 || teil == 2)
    {
        const BlechSpiel al = baueVorgabeAlphorn(false);
        Rohr ra{"Alphorn der Vorlage", ganzeBohrung(al, 0.0), al.kesselM3};
        rechne(ra);
        spitzenGegenReihe(ra, fis);
        for (const Lippe* l : {&kV, &kM}) tabelle(ra, *l, fis, 16);
        Rohr rq = alphornQuelle(0.0, 1.0, "Alphorn nach den Quellen");
        rechne(rq);
        spitzenGegenReihe(rq, fis);
        for (const Lippe* l : {&kV, &kM}) tabelle(rq, *l, fis, 16);
    }
    if (teil == 0 || teil == 4)
    {
        // die Trompete mit dem Mundstueck als Abschnitte (Soares u. a. 2025 Abb. 4: r = 8 / 8 / 2 / 5 / 5 / 15 / 20 / 60 mm bei
        // z = -1355 / -1345 / -1340 / -1270 / -430 / -80 / -40 / 0 mm) statt Kessel, Kehle und Seele als ein Volumen
        Rohr rt;
        rt.name = "Trompete offen, Mundstueck als Abschnitte (Soares Abb. 4)";
        rt.bohrung.abschnitte = {{0.010, 0.008, 0.008}, {0.005, 0.008, 0.002}, {0.070, 0.002, 0.005}, {0.840, 0.005, 0.005},
                                 {0.350, 0.005, 0.015}, {0.040, 0.015, 0.020}, {0.040, 0.020, 0.060}};
        rt.bohrung.verluste = true;
        rechne(rt);
        const double b = 440.0 * std::exp2((46 - 69) / 12.0);  // B1 = 116,54 Hz: die Reihe der B-Trompete
        spitzenGegenReihe(rt, b);
        for (const Lippe* l : {&kV, &kM}) tabelle(rt, *l, b, 10);
    }
    if (teil == 0 || teil == 3)
    {
        // auf Fis verlaengern: Median der Spitzen 3-12 gegen n * Fis1 auf 0 (Halbierung)
        for (const int art : {0, 1})
        {
            double lo = art == 0 ? 0.0 : 1.0, hi = art == 0 ? 0.6 : 1.25;
            Rohr r;
            for (int i = 0; i < 14; ++i)
            {
                const double m = 0.5 * (lo + hi);
                r = art == 0 ? alphornQuelle(m, 1.0, "") : alphornQuelle(0.0, m, "");
                rechne(r, 700.0);
                if (medianCent(r, fis) > 0.0)
                    lo = m;
                else
                    hi = m;
            }
            const double m = 0.5 * (lo + hi);
            r = art == 0 ? alphornQuelle(m, 1.0, "Alphorn Quellen + Fuge (a)") : alphornQuelle(0.0, m, "Alphorn Quellen gestreckt (c)");
            rechne(r);
            std::printf("%s: %s = %.4f; ohne Mundstueck %.3f m\n", r.name.c_str(), art == 0 ? "Fuge m" : "Faktor", m, laenge(r.bohrung) - 0.100);
            spitzenGegenReihe(r, fis);
            tabelle(r, kM, fis, 16);
            if (art == 0)
            {
                // Pruefstein Schneider S. 17: +19 cm in der Fuge senken um einen Halbton
                Rohr r2 = alphornQuelle(m + 0.19, 1.0, "… + 19 cm (Schneider: F-Horn)");
                rechne(r2, 700.0);
                std::printf("%s: Median gegen Fis %+.0f Cent\n", r2.name.c_str(), medianCent(r2, fis));
            }
        }
    }
    return 0;
}
