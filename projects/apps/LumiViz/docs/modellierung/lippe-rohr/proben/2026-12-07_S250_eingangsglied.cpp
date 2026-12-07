// S250, 34m-6 Punkte (1) und (2): Mundstueck (und Mundrohr) als Glied vor dem Zylinder der Schleife — stellt die Schleife
// mit diesem Glied die genaue Eingangsimpedanz dar? Rechnung im Frequenzbereich an den abgetasteten Filtern (kein
// Zeitschritt). Bau: 2026-12-06_S245_bau.bat.
//
// Das Eingangsglied ist ein Zweitor mit der Kettenmatrix [p1; U1] = [[A, B], [C, D]] [p2; U2] (Tor 1 an der Lippe,
// Tor 2 am Anfang des Zylinders mit Z_c). Mit p2 = p+ + p-, U2 = (p+ - p-) / Z_c und U1 = U (Fluss der Lippe):
//   p+    = H_tu U + H_rr p-,   H_tu = Z_c / (Z_c C + D),   H_rr = (D - Z_c C) / (D + Z_c C)
//   p_Lip = H_zz U + H_zr p-,   H_zz = (Z_c A + B) / (Z_c C + D),   H_zr = 2 / (Z_c C + D) = 2 H_tu / Z_c
// (det = 1). Die vier Antworten sind die des Glieds mit reflexionsfreiem Abschluss Z_c: kurz. H_zz geht fuer hohe
// Frequenzen gegen die Wellenimpedanz am Eingang — h_zz[0] ist der Durchgriff D des laufenden Flusses, die Lippe loest
// ihre Gleichung im selben Takt (wie `RohrKern`: p = p_vorher + D u).
// Die Schleife: p- = G p+ mit G = R(w) e^(-2 i w L / c) (R: Reflexion des Rests mit den Verlusten des Zylinders, FIR wie
// im Kern). Eingangsimpedanz der Schleife: Z = H_zz + H_zr G H_tu / (1 - H_rr G).
#include "gemeinsam/Rohr.hpp"
#include "gemeinsam/Rohrschleife.hpp"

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
constexpr int kRate = 48000;
constexpr std::size_t kN = 1 << 14;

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

// Braden 2006 Abb. 5.3 (siehe 2026-12-07_S250_posaune_mundstueck.cpp)
const double kBradenProfil[][2] = {
    {0.000, 1.2868},  {0.897, 1.2288},  {1.408, 1.1124},  {1.708, 1.0071},  {1.878, 0.9090},  {2.049, 0.8252},  {2.175, 0.7454},
    {2.261, 0.6763},  {2.390, 0.6108},  {2.516, 0.5527},  {2.602, 0.5019},  {2.731, 0.4546},  {2.857, 0.4108},  {3.157, 0.3710},
    {4.523, 0.4108},  {5.761, 0.4546},  {6.957, 0.5019},  {7.809, 0.5527},  {7.897, 0.5562},  {7.897, 0.6290},  {9.945, 0.6000},
    {11.056, 0.6000}, {11.823, 0.6072}, {13.275, 0.6145}, {14.215, 0.6218}, {15.026, 0.6290}, {17.075, 0.6325}, {18.823, 0.6398},
    {20.105, 0.6470}, {21.985, 0.6543}, {24.204, 0.6580}, {26.126, 0.6653}};

struct Instrument
{
    std::string name;
    Bohrung eingang;  // Mundstueck (und Mundrohr)
    double zylR = 0.0, zylL = 0.0;
    Bohrung rest;
};

Instrument posaune(double zug)
{
    Instrument p;
    p.name = "Posaune (Conn 88H nach Braden), Zug +" + std::to_string(zug).substr(0, 4) + " m";
    for (std::size_t i = 0; i + 1 < std::size(kBradenProfil); ++i)
    {
        const double l = (kBradenProfil[i + 1][0] - kBradenProfil[i][0]) * 0.01;
        if (l > 1e-9) p.eingang.abschnitte.push_back({l, kBradenProfil[i][1] * 0.01, kBradenProfil[i + 1][1] * 0.01});
    }
    p.zylR = 0.00695;
    p.zylL = 1.39439 + zug;
    p.rest.abschnitte = {{0.26910, 0.00725, 0.00725}, {0.21990, 0.00755, 0.00990}, {0.06732, 0.00990, 0.00990}, {0.05336, 0.01053, 0.01105}};
    const double b[4][4] = {{0.15042, 0.01105, 0.01507, 1.260}, {0.15042, 0.01507, 0.02228, 0.894}, {0.09685, 0.02228, 0.04118, 0.494},
                            {0.05593, 0.04118, 0.10860, 1.110}};
    for (const auto& s : b)
        for (const Abschnitt& x : besselHorn(s[0], s[1], s[2], s[3])) p.rest.abschnitte.push_back(x);
    return p;
}

Instrument trompete(double ventil)
{
    // Soares u. a. 2025 Abb. 4: r = 8 / 8 / 2 / 5 / 5 / 15 / 20 / 60 mm bei z = -1355 / -1345 / -1340 / -1270 / -430 / -80 / -40 / 0 mm
    Instrument t;
    t.name = "Trompete (Soares Abb. 4), Ventile +" + std::to_string(ventil).substr(0, 4) + " m";
    t.eingang.abschnitte = {{0.010, 0.008, 0.008}, {0.005, 0.008, 0.002}, {0.070, 0.002, 0.005}};
    t.zylR = 0.005;
    t.zylL = 0.840 + ventil;
    t.rest.abschnitte = {{0.350, 0.005, 0.015}, {0.040, 0.015, 0.020}, {0.040, 0.020, 0.060}};
    return t;
}

/// Die ersten `m` Werte der Impulsantwort zu einem Spektrum auf kN / 2 + 1 Stuetzstellen (inverse DFT, reell).
std::vector<double> fir(const std::vector<Komplex>& x, std::size_t m)
{
    std::vector<double> h(m);
    for (std::size_t j = 0; j < m; ++j)
    {
        double s = x[0].real() + ((j % 2) ? -1.0 : 1.0) * x[kN / 2].real();
        for (std::size_t k = 1; k < kN / 2; ++k)
        {
            const double w = 2.0 * kPi * static_cast<double>(k * j % kN) / kN;
            s += 2.0 * (x[k].real() * std::cos(w) - x[k].imag() * std::sin(w));
        }
        h[j] = s / kN;
    }
    // das letzte Fuenftel weich auslaufen lassen (wie firAus im Kern)
    const std::size_t blende = std::max<std::size_t>(1, m / 5);
    for (std::size_t i = 0; i < blende; ++i) h[m - 1 - i] *= 0.5 - 0.5 * std::cos(kPi * static_cast<double>(i) / blende);
    return h;
}

Komplex antwort(const std::vector<double>& h, double hz)
{
    const double w = 2.0 * kPi * hz / kRate;
    Komplex s = 0.0;
    for (std::size_t j = 0; j < h.size(); ++j) s += h[j] * Komplex(std::cos(w * j), -std::sin(w * j));
    return s;
}

struct Spitze
{
    double hz, hoehe;
};

template <typename F> std::vector<Spitze> spitzen(F&& betrag, double bis)
{
    std::vector<Spitze> s;
    const double d = 0.1;
    double a = betrag(15.0), b = betrag(15.0 + d);
    for (double f = 15.0 + 2 * d; f <= bis; f += d)
    {
        const double c = betrag(f);
        if (b > a && b >= c)
        {
            const double v = 0.5 * (a - c) / (a - 2.0 * b + c);
            s.push_back({f - d + v * d, b - 0.25 * (a - c) * v});
        }
        a = b;
        b = c;
    }
    return s;
}

/// Die Reflexion des Rests mit den Verlusten des Zylinders der Laenge `zylL` (Formel wie `schleifenFilter` im Kern), als
/// FIR fester Laenge `m` (ohne die Kuerzung auf 99,99 % der Energie).
std::vector<double> reflexionFest(const Instrument& in, double zylL, std::size_t m)
{
    const Luft luft;
    const double zc = luft.dichte * luft.schall / (kPi * in.zylR * in.zylR);
    std::vector<Komplex> r(kN / 2 + 1);
    for (std::size_t k = 0; k <= kN / 2; ++k)
    {
        const double hz = std::max(1e-3, static_cast<double>(k) * kRate / kN);
        const Kettenmatrix km = kettenmatrix(in.rest, hz, luft);
        const Komplex zl = abschlussImpedanz(in.rest, hz, luft);
        const Komplex z = (km.a * zl + km.b) / (km.c * zl + km.d);
        const Komplex g = wellenzahl(in.zylR, hz, luft, true) - Komplex(0.0, 2.0 * kPi * hz / luft.schall);
        r[k] = (z - zc) / (z + zc) * std::exp(-2.0 * g * zylL);
    }
    r[0] = r[0].real();
    r[kN / 2] = r[kN / 2].real();
    return fir(r, m);
}

/// `fest`: die Reflexion mit fester Laenge `restTakte` statt wie im Kern. `filterZylL2` > 0: die Reflexion als Mischung zweier Saetze (Verluste fuer `filterZylL` und `filterZylL2`), Gewicht `w`
/// auf dem zweiten — die Verluste des Zylinders folgen so dem Zug.
void pruefe(const Instrument& in, const std::vector<std::size_t>& laengen, double filterZylL, std::size_t restTakte, double filterZylL2 = 0.0,
            double w = 0.0, bool fest = false)
{
    const Luft luft;
    const double zc = luft.dichte * luft.schall / (kPi * in.zylR * in.zylR);
    // genau
    Bohrung ganz;
    ganz.abschnitte = in.eingang.abschnitte;
    ganz.abschnitte.push_back({in.zylL, in.zylR, in.zylR});
    for (const Abschnitt& a : in.rest.abschnitte) ganz.abschnitte.push_back(a);
    const std::vector<Spitze> genau = spitzen([&](double f) { return std::abs(eingangsImpedanz(ganz, f, luft)); }, 900.0);
    // die Spektren des Eingangsglieds
    std::vector<Komplex> xzz(kN / 2 + 1), xtu(kN / 2 + 1), xrr(kN / 2 + 1);
    for (std::size_t k = 0; k <= kN / 2; ++k)
    {
        const double hz = std::max(1e-3, static_cast<double>(k) * kRate / kN);
        const Kettenmatrix m = kettenmatrix(in.eingang, hz, luft);
        const Komplex nenner = zc * m.c + m.d;
        xzz[k] = (zc * m.a + m.b) / nenner;
        xtu[k] = zc / nenner;
        xrr[k] = (m.d - zc * m.c) / nenner;
    }
    for (auto* x : {&xzz, &xtu, &xrr})
    {
        (*x)[0] = (*x)[0].real();
        (*x)[kN / 2] = (*x)[kN / 2].real();
    }
    SchleifenFilter sf = schleifenFilter(in.rest, in.zylR, filterZylL, kRate, luft, restTakte);
    if (fest) sf.reflexion = reflexionFest(in, filterZylL, restTakte);
    if (filterZylL2 > 0.0)
    {
        SchleifenFilter s2 = schleifenFilter(in.rest, in.zylR, filterZylL2, kRate, luft, restTakte);
        if (fest) s2.reflexion = reflexionFest(in, filterZylL2, restTakte);
        sf.reflexion.resize(std::max(sf.reflexion.size(), s2.reflexion.size()), 0.0);
        for (std::size_t j = 0; j < sf.reflexion.size(); ++j)
            sf.reflexion[j] = (1.0 - w) * sf.reflexion[j] + w * (j < s2.reflexion.size() ? s2.reflexion[j] : 0.0);
        std::printf("\n(Reflexion gemischt: %.0f %% Verluste fuer %.3f m, %.0f %% fuer %.3f m)", 100.0 * (1.0 - w), filterZylL, 100.0 * w, filterZylL2);
    }
    const double eingangZc = luft.dichte * luft.schall / (kPi * in.eingang.abschnitte.front().radiusEinM * in.eingang.abschnitte.front().radiusEinM);
    std::printf("\n== %s\n   Eingangsglied %.1f mm (%.1f Takte je Weg), Zylinder %.3f m, Reflexion %zu Takte (Verluste fuer %.3f m), Z_c Eingang %.3f MOhm\n",
                in.name.c_str(), laenge(in.eingang) * 1e3, laenge(in.eingang) / luft.schall * kRate, in.zylL, sf.reflexion.size(), filterZylL,
                eingangZc / 1e6);
    for (const std::size_t m : laengen)
    {
        const std::vector<double> hzz = fir(xzz, m), htu = fir(xtu, m), hrr = fir(xrr, m);
        double rest = 0.0;
        for (std::size_t j = m - m / 5; j < m; ++j) rest = std::max(rest, std::abs(hzz[j]));
        const auto z = [&](double f) {
            const Komplex g = antwort(sf.reflexion, f) * std::exp(Komplex(0.0, -2.0 * kPi * f * 2.0 * in.zylL / luft.schall));
            const Komplex tu = antwort(htu, f);
            return antwort(hzz, f) + 2.0 * tu / zc * g * tu / (1.0 - antwort(hrr, f) * g);
        };
        const std::vector<Spitze> sch = spitzen([&](double f) { return std::abs(z(f)); }, 900.0);
        std::printf("   Glied mit %zu Takten: Durchgriff h_zz[0] %.3f MOhm, groesster Wert im letzten Fuenftel %.1e MOhm\n", m, hzz[0] / 1e6, rest / 1e6);
        std::printf("      n   genau Hz   MOhm   Schleife Cent   Hoehe %%\n");
        double maxCent = 0.0, maxHoehe = 0.0;
        for (std::size_t n = 0; n < genau.size() && n < 12; ++n)
        {
            // die naechste Spitze der Schleife
            const Spitze* b = nullptr;
            for (const Spitze& s : sch)
                if (!b || std::abs(s.hz - genau[n].hz) < std::abs(b->hz - genau[n].hz)) b = &s;
            const double cent = b ? 1200.0 * std::log2(b->hz / genau[n].hz) : 0.0;
            const double hoehe = b ? 100.0 * (b->hoehe / genau[n].hoehe - 1.0) : 0.0;
            std::printf("     %2zu  %8.1f  %6.2f     %+6.1f       %+6.1f\n", n + 1, genau[n].hz, genau[n].hoehe / 1e6, cent, hoehe);
            maxCent = std::max(maxCent, std::abs(cent));
            maxHoehe = std::max(maxHoehe, std::abs(hoehe));
        }
        std::printf("      groesste Abweichung: %.1f Cent, %.1f %%\n", maxCent, maxHoehe);
    }
}

}  // namespace

int main()
{
    const Instrument p1 = posaune(0.0), p7 = posaune(1.06);
    pruefe(p1, {64, 128, 256, 512}, p1.zylL, 2048);
    pruefe(p1, {256}, p1.zylL, 8192);
    pruefe(p1, {256}, p1.zylL + 0.53, 2048);  // die Verluste des Zylinders wie im Kern fuer die mittlere Zuglaenge
    pruefe(p7, {256}, p7.zylL, 2048);
    pruefe(p7, {256}, p7.zylL - 0.53, 2048);
    const Instrument t0 = trompete(0.0), t7 = trompete(1.355 * (std::exp2(6.0 / 12.0) - 1.0));
    pruefe(t0, {64, 128, 256, 512, 768, 1024}, t0.zylL, 2048);
    pruefe(t7, {512, 1024}, t7.zylL, 2048);
    // die Verluste folgen dem Zug: zwei Saetze (Zug 0 und Zug ganz) gemischt, geprueft in der Mitte und an einem Viertel
    const Instrument p4 = posaune(0.53), p2 = posaune(0.265);
    pruefe(p4, {512}, p4.zylL, 2048);
    pruefe(p4, {512}, p1.zylL, 2048, p7.zylL, 0.5);
    pruefe(p2, {512}, p1.zylL, 2048, p7.zylL, 0.25);
    pruefe(p7, {512}, p1.zylL, 2048, p7.zylL, 1.0);
    // dasselbe an der Trompete zwischen offen und allen Ventilen
    const Instrument t3 = trompete(0.5 * (t7.zylL - t0.zylL));
    pruefe(t3, {1024}, t0.zylL, 2048, t7.zylL, 0.5);
    // die Reflexion mit fester Laenge: wie lang muss sie sein?
    for (const std::size_t m : {512u, 1024u, 2048u, 4096u})
    {
        pruefe(t0, {512}, t0.zylL, m, 0.0, 0.0, true);
        pruefe(p1, {512}, p1.zylL, m, 0.0, 0.0, true);
        pruefe(p7, {512}, p7.zylL, m, 0.0, 0.0, true);
    }
    pruefe(t0, {256}, t0.zylL, 2048, 0.0, 0.0, true);
    pruefe(t0, {1024}, t0.zylL, 2048, 0.0, 0.0, true);
    pruefe(p4, {512}, p1.zylL, 2048, p7.zylL, 0.5, true);
    pruefe(t3, {512}, t0.zylL, 2048, t7.zylL, 0.5, true);
    return 0;
}
