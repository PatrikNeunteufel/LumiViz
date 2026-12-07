// S250, 34m-6 Punkt (1): das Mundstueck der Posaune als Abschnitte vor dem Zylinder — Fassungen gegen alle Zielgroessen
// (Resonanz des Mundstuecks allein, Lage und Hoehe der Spitzen, Schwelle gegen Gilbert u. a. 2018 Tenor, gespielter Ton).
// Bau: 2026-12-06_S245_bau.bat. Analyse wie 2026-12-06_S246_schwelle_linear.cpp (dort die Herleitung).
//
// Belegt (Bericht S249 §3, §10): Kessel 25,4 mm weit, 11,6 cm3 (Boutin u. a. 2013), Engnis 6,66 mm (Denis Wick 6BS,
// Haendlertabelle); Denis Wick 6BS 9 ml (Bromage 2007); Mundstueck und Mundrohr zusammen 261,45 mm, Ende r 6,64 mm
// (Braden 2006 Tab. 5.1); Resonanz eines Posaunenmundstuecks 565 Hz (Myers 1998 Abb. 7.3).
// Nicht belegt: Kesseltiefe, Laenge des Engnisses, Verlauf der Rueckbohrung, Gesamtlaenge (80 mm angenommen).
//
// Lippe M: Matteoli u. a. 2021 Tab. 1 (1/mu 0,11 m2/kg, Q 7, w 12 mm, H = 0,074 m Hz / f_L), HP5 a.
#include "gemeinsam/Rohr.hpp"
#include "klassen/07_lippe_rohr/Blech.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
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

// Gilbert, Leblanc, Vergez 2018 Abb. 4, Tenor (Bericht S249 §10): Naturton 1-8
const double kTenorPa[8] = {751, 944, 1372, 1779, 2333, 2888, 3916, 5109};

// Braden 2006 Abb. 8.3 (PDF S. 115), schwarze Kurve: die gemessene Eingangsimpedanz der Conn 88H, Spitzen 2-13 aus den
// Vektordaten (2026-12-07_S250_braden_abb83.py); Spitze 1 traegt Messartefakte (Braden Abb. 7.5) und zaehlt nicht
const double kGemessenHz[13] = {0, 113.0, 175.3, 234.2, 298.9, 355.2, 413.9, 475.3, 535.8, 598.8, 662.8, 718.9, 782.2};
const double kGemessenMOhm[13] = {0, 22.7, 20.9, 17.1, 23.7, 26.4, 17.0, 16.9, 16.0, 8.8, 7.0, 6.6, 5.9};

// Braden 2006 Abb. 5.3 (PDF S. 88), Element 1 der Tab. 5.1 "Mouthpiece & lead-pipe" der Conn 88H, aus den Vektordaten
// (2026-12-07_S250_braden_abb53.py): x cm, r cm. Das Mundstueck endet bei 7,897 cm (Sprung 0,556 -> 0,629 auf das Mundrohr).
const double kBradenProfil[][2] = {
    {0.000, 1.2868},  {0.897, 1.2288},  {1.408, 1.1124},  {1.708, 1.0071},  {1.878, 0.9090},  {2.049, 0.8252},  {2.175, 0.7454},
    {2.261, 0.6763},  {2.390, 0.6108},  {2.516, 0.5527},  {2.602, 0.5019},  {2.731, 0.4546},  {2.857, 0.4108},  {3.157, 0.3710},
    {4.523, 0.4108},  {5.761, 0.4546},  {6.957, 0.5019},  {7.809, 0.5527},  {7.897, 0.5562},  {7.897, 0.6290},  {9.945, 0.6000},
    {11.056, 0.6000}, {11.823, 0.6072}, {13.275, 0.6145}, {14.215, 0.6218}, {15.026, 0.6290}, {17.075, 0.6325}, {18.823, 0.6398},
    {20.105, 0.6470}, {21.985, 0.6543}, {24.204, 0.6580}, {26.126, 0.6653}};
constexpr int kBradenMundstueckPunkte = 19;  // die ersten 19 Punkte sind das Mundstueck

struct Lippe
{
    double mu, q, breite, k;  // H = k / f_L
};
const Lippe kM{1.0 / 0.11, 7.0, 0.012, 7.4e-2};

struct Rohr
{
    std::string name;
    Bohrung bohrung;
    double kesselM3 = 0.0;
    std::vector<Komplex> y;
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
    double pm = 0.0, hz = 0.0, fl = 0.0;
};

Schwelle schwelle(const Rohr& r, const Lippe& l, double fl)
{
    const Luft luft;
    const double wl = 2.0 * kPi * fl;
    const double hRuhe = l.k / fl;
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

std::vector<Schwelle> schwellenJeSpitze(const Rohr& r, const Lippe& l)
{
    std::vector<Schwelle> je(r.spitzen.size());
    for (double fl = 30.0; fl < 1100.0; fl *= 1.005)
    {
        const Schwelle s = schwelle(r, l, fl);
        if (s.pm <= 0.0) continue;
        std::size_t n = 0;
        while (n + 1 < r.spitzen.size() && r.spitzen[n + 1] < s.hz) ++n;
        if (r.spitzen[n] > s.hz) continue;
        if (je[n].pm == 0.0 || s.pm < je[n].pm) je[n] = s;
    }
    return je;
}

/// Ein Mundstueck: Kessel (Zylinder r_k, dann Trichter auf das Engnis; Volumen und Tiefe gegeben), Engnis, Rueckbohrung
/// als Kegel auf `endeR` bei der Gesamtlaenge `gesamt`.
struct Mundstueck
{
    double kesselR = 0.0127, volumen = 11.6e-6, tiefe = 0.030, engnisR = 0.00333, engnisL = 0.005, gesamt = 0.080, endeR = 0.0069;
};

std::vector<Abschnitt> abschnitte(const Mundstueck& m)
{
    // V = pi rk^2 a + pi b / 3 (rk^2 + rk rt + rt^2), a + b = tiefe
    const double fz = kPi * m.kesselR * m.kesselR;
    const double fk = kPi / 3.0 * (m.kesselR * m.kesselR + m.kesselR * m.engnisR + m.engnisR * m.engnisR);
    double a = (m.volumen - fk * m.tiefe) / (fz - fk);
    a = std::clamp(a, 0.0, m.tiefe);
    const double b = m.tiefe - a;
    std::vector<Abschnitt> s;
    if (a > 1e-6) s.push_back({a, m.kesselR, m.kesselR});
    if (b > 1e-6) s.push_back({b, m.kesselR, m.engnisR});
    if (m.engnisL > 1e-6) s.push_back({m.engnisL, m.engnisR, m.engnisR});
    s.push_back({m.gesamt - m.tiefe - m.engnisL, m.engnisR, m.endeR});
    return s;
}

/// Die erste Spitze der Eingangsimpedanz des Mundstuecks allein (Rand geschlossen, Schaft offen): die Resonanz beim
/// Schlag auf den Rand.
double resonanz(const Mundstueck& m)
{
    Bohrung b;
    b.abschnitte = abschnitte(m);
    b.verluste = true;
    double bestHz = 0.0, vor = 0.0, vorvor = 0.0;
    for (double f = 100.0; f < 2000.0; f += 0.5)
    {
        const double z = std::abs(eingangsImpedanz(b, f));
        if (vor > vorvor && vor >= z && vorvor > 0.0)
        {
            bestHz = f - 0.5;
            break;
        }
        vorvor = vor;
        vor = z;
    }
    return bestHz;
}

void bericht(Rohr& r, double resHz)
{
    rechne(r);
    const double b1 = 440.0 * std::exp2((34 - 69) / 12.0);  // B1 = 58,27 Hz
    const std::vector<Schwelle> s = schwellenJeSpitze(r, kM);
    std::printf("\n== %s\n   Laenge %.3f m", r.name.c_str(), laenge(r.bohrung));
    if (resHz > 0.0) std::printf("; Resonanz des Mundstuecks allein %.0f Hz", resHz);
    std::printf("\n    n  Spitze Hz  gg. n*B1  |Z| MOhm  gg. 88H Cent  /88H   P_min Pa  /Tenor  Ton gg. Spitze  Ton gg. n*B1\n");
    double sumLage = 0.0, sumHoehe = 0.0;
    for (std::size_t n = 0; n < r.spitzen.size() && n < 12; ++n)
    {
        std::printf("   %2zu  %8.1f  %+6.0f    %7.2f", n + 1, r.spitzen[n], 1200.0 * std::log2(r.spitzen[n] / ((n + 1.0) * b1)), r.hoehe[n] / 1e6);
        if (n >= 1)
        {
            // Lage gegen die Messung als Abstand der EFP (die Stimmung des Zugs faellt heraus: auf Spitze 4 bezogen)
            const double efp = 1200.0 * std::log2(r.spitzen[n] / r.spitzen[3] * 4.0 / (n + 1.0));
            const double efpM = 1200.0 * std::log2(kGemessenHz[n] / kGemessenHz[3] * 4.0 / (n + 1.0));
            const double hv = r.hoehe[n] / 1e6 / kGemessenMOhm[n];
            std::printf("     %+5.0f     %5.2f", efp - efpM, hv);
            sumLage += (efp - efpM) * (efp - efpM);
            sumHoehe += std::log(hv) * std::log(hv);
        }
        else
            std::printf("         -        - ");
        if (s[n].pm > 0.0)
        {
            std::printf("  %9.0f", s[n].pm);
            if (n < 8)
                std::printf("  %5.2f ", s[n].pm / kTenorPa[n]);
            else
                std::printf("     -  ");
            std::printf("      %+5.0f         %+5.0f", 1200.0 * std::log2(s[n].hz / r.spitzen[n]), 1200.0 * std::log2(s[n].hz / ((n + 1.0) * b1)));
        }
        else
            std::printf("      keine");
        std::printf("\n");
    }
    std::printf("   Spitzen 2-12 gegen die 88H: Lage rms %.0f Cent (EFP, auf Spitze 4 bezogen), Hoehe rms Faktor %.2f\n", std::sqrt(sumLage / 11.0),
                std::exp(std::sqrt(sumHoehe / 11.0)));
}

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

/// Mundstueck (und Mundrohr, wenn `mitMundrohr`) nach Braden Abb. 5.3; `engnisR` > 0 ersetzt den Radius am Engnis.
std::vector<Abschnitt> bradenEingang(bool mitMundrohr, double engnisR = 0.0)
{
    std::vector<Abschnitt> a;
    const int bis = mitMundrohr ? static_cast<int>(std::size(kBradenProfil)) : kBradenMundstueckPunkte;
    for (int i = 0; i + 1 < bis; ++i)
    {
        const double l = (kBradenProfil[i + 1][0] - kBradenProfil[i][0]) * 0.01;
        if (l < 1e-9) continue;  // der Sprung
        double r0 = kBradenProfil[i][1] * 0.01, r1 = kBradenProfil[i + 1][1] * 0.01;
        if (engnisR > 0.0 && i == 12) r1 = engnisR;
        if (engnisR > 0.0 && i == 13) r0 = engnisR;
        a.push_back({l, r0, r1});
    }
    return a;
}

/// Der Rest der Conn 88H nach Braden 2006 Tab. 5.1 (PDF S. 89), Elemente 3-14, Zug geschlossen.
std::vector<Abschnitt> bradenRest()
{
    std::vector<Abschnitt> a = {{1.39439, 0.00695, 0.00695}, {0.26910, 0.00725, 0.00725}, {0.21990, 0.00755, 0.00990},
                                {0.06732, 0.00990, 0.00990}, {0.05336, 0.01053, 0.01105}};
    const double b[4][4] = {{0.15042, 0.01105, 0.01507, 1.260}, {0.15042, 0.01507, 0.02228, 0.894}, {0.09685, 0.02228, 0.04118, 0.494},
                            {0.05593, 0.04118, 0.10860, 1.110}};
    for (const auto& s : b)
        for (const Abschnitt& x : besselHorn(s[0], s[1], s[2], s[3])) a.push_back(x);
    return a;
}

double volumen(const std::vector<Abschnitt>& a, int bisAbschnitt)
{
    double v = 0.0;
    for (int i = 0; i < bisAbschnitt; ++i)
        v += kPi * a[i].laengeM / 3.0 * (a[i].radiusEinM * a[i].radiusEinM + a[i].radiusEinM * a[i].radiusAusM + a[i].radiusAusM * a[i].radiusAusM);
    return v;
}

double resonanzVon(const std::vector<Abschnitt>& a)
{
    Bohrung b;
    b.abschnitte = a;
    b.verluste = true;
    double vor = 0.0, vorvor = 0.0;
    for (double f = 100.0; f < 2000.0; f += 0.5)
    {
        const double z = std::abs(eingangsImpedanz(b, f));
        if (vor > vorvor && vor >= z && vorvor > 0.0) return f - 0.5;
        vorvor = vor;
        vor = z;
    }
    return 0.0;
}

Rohr posaune(const char* name, const Mundstueck* m, double zylinderR, double ersetztM = 0.0, double mundrohrBis = 0.0)
{
    const BlechSpiel po = baueVorgabePosaune(false);
    Rohr r;
    r.name = name;
    if (m)
        r.bohrung.abschnitte = abschnitte(*m);
    else
        r.kesselM3 = po.kesselM3;
    // Mundrohr: Kegel vom Ende des Mundstuecks auf den Zylinder, ersetzt `ersetztM` des Zylinders
    if (m && mundrohrBis > 0.0) r.bohrung.abschnitte.push_back({mundrohrBis - m->gesamt, m->endeR, zylinderR});
    r.bohrung.abschnitte.push_back({po.zylinderGrundM - ersetztM, zylinderR, zylinderR});
    for (const Abschnitt& a : po.rest.abschnitte) r.bohrung.abschnitte.push_back(a);
    r.bohrung.verluste = true;
    return r;
}

}  // namespace

int main()
{
    std::printf("Posaune 1. Lage, Lippe M (Matteoli Tab. 1); Tenor nach Gilbert u. a. 2018: 751 944 1372 1779 2333 2888 3916 5109 Pa\n");
    {
        Rohr r = posaune("A  Vorlage: Kessel als Volumen 11,6 cm3, Zylinder r 7,0 mm", nullptr, 0.007);
        bericht(r, 0.0);
    }
    struct Fall
    {
        const char* name;
        Mundstueck m;
        double zylR = 0.007, ersetzt = 0.0, mundrohrBis = 0.0;
    };
    const std::vector<Fall> faelle = {
        {"B1 11,6 cm3, Tiefe 30, Engnis 5 mm lang, Rueckbohrung auf r 6,9 bei 80 mm", {}},
        {"B2 wie B1, Engnis 2 mm lang", {0.0127, 11.6e-6, 0.030, 0.00333, 0.002}},
        {"B3 wie B1, Engnis 10 mm lang", {0.0127, 11.6e-6, 0.030, 0.00333, 0.010}},
        {"B4 wie B1, Engnis 20 mm lang", {0.0127, 11.6e-6, 0.030, 0.00333, 0.020}},
        {"B5 wie B1, Tiefe 26", {0.0127, 11.6e-6, 0.026, 0.00333, 0.005}},
        {"B6 wie B1, Tiefe 36", {0.0127, 11.6e-6, 0.036, 0.00333, 0.005}},
        {"B7 wie B1, Kessel 9,0 cm3 (Denis Wick 6BS nach Bromage), Tiefe 26", {0.0127, 9.0e-6, 0.026, 0.00333, 0.005}},
        {"B8 wie B1, Gesamtlaenge 70 mm", {0.0127, 11.6e-6, 0.030, 0.00333, 0.005, 0.070}},
        {"B9 wie B1, Gesamtlaenge 90 mm", {0.0127, 11.6e-6, 0.030, 0.00333, 0.005, 0.090}},
        {"C1 wie B1, Rueckbohrung auf r 5,2 bei 80 mm, Mundrohr als Kegel auf r 6,64 bei 261,45 mm (Braden), Zylinder r 6,64 … ersetzt 181 mm",
         {0.0127, 11.6e-6, 0.030, 0.00333, 0.005, 0.080, 0.0052}, 0.0069, 0.18145, 0.26145},
        {"C2 wie C1, Rueckbohrung auf r 4,5 bei 80 mm", {0.0127, 11.6e-6, 0.030, 0.00333, 0.005, 0.080, 0.0045}, 0.0069, 0.18145, 0.26145},
        {"D1 wie B1, Zylinder r 6,0 mm (Bohrung 12 mm wie Courtois 601), Rueckbohrung auf r 6,0", {0.0127, 11.6e-6, 0.030, 0.00333, 0.005, 0.080, 0.006}, 0.006},
        {"D2 wie B1, Zylinder r 6,75 mm (Bassposaune 13,5 mm), Rueckbohrung auf r 6,75", {0.0127, 11.6e-6, 0.030, 0.00333, 0.005, 0.080, 0.00675}, 0.00675},
    };
    for (const Fall& f : faelle)
    {
        Rohr r = posaune(f.name, &f.m, f.zylR, f.ersetzt, f.mundrohrBis);
        bericht(r, resonanz(f.m));
    }
    // die Conn 88H nach Braden 2006: Mundstueck und Mundrohr aus Abb. 5.3, der Rest aus Tab. 5.1
    const std::vector<Abschnitt> mund = bradenEingang(false);
    std::printf("\nMundstueck nach Braden Abb. 5.3: 79,0 mm lang, Kessel bis zum Engnis 31,6 mm tief und %.2f cm3 (bis r 5 mm: %.2f cm3), "
                "Engnis r 3,71 mm, Ende r 5,56 mm\n",
                volumen(mund, 13) * 1e6, volumen(mund, 10) * 1e6);
    const double res = resonanzVon(mund);
    const BlechSpiel po = baueVorgabePosaune(false);
    {
        Rohr r;
        r.name = "E1 Conn 88H ganz nach Braden 2006 (Mundstueck und Mundrohr Abb. 5.3, Rest Tab. 5.1)";
        r.bohrung.abschnitte = bradenEingang(true);
        for (const Abschnitt& a : bradenRest()) r.bohrung.abschnitte.push_back(a);
        bericht(r, res);
        // Ausblick auf Punkt (3): die Schwelle an E1 ueber dem Ruhespalt H = k / f_L (Matteoli: k = 0,074 m Hz) und der Guete
        std::printf("   E1, Schwelle / Tenor an den Spitzen 2-8 je Lippe:\n");
        for (const double q : {7.0, 5.0})
            for (const double k : {0.074, 0.060, 0.050, 0.040, 0.030})
            {
                const Lippe l{kM.mu, q, kM.breite, k};
                const std::vector<Schwelle> s = schwellenJeSpitze(r, l);
                std::printf("     Q %.0f, k %.3f:", q, k);
                for (std::size_t n = 1; n < 8; ++n) std::printf("  %.2f", s[n].pm / kTenorPa[n]);
                std::printf("\n");
            }
    }
    {
        Rohr r;
        r.name = "E2Mundstueck und Mundrohr nach Braden an der Bohrung der Vorlage (Zylinder um 181,5 mm gekuerzt)";
        r.bohrung.abschnitte = bradenEingang(true);
        r.bohrung.abschnitte.push_back({po.zylinderGrundM - 0.18148, po.zylinderRadiusM, po.zylinderRadiusM});
        for (const Abschnitt& a : po.rest.abschnitte) r.bohrung.abschnitte.push_back(a);
        bericht(r, res);
    }
    {
        Rohr r;
        r.name = "E3 Vorlage (Kessel als Volumen 11,6 cm3, Zylinder r 7,0) mit dem Rest nach Braden Tab. 5.1 ab dem Neck-pipe";
        r.kesselM3 = po.kesselM3;
        r.bohrung.abschnitte.push_back({po.zylinderGrundM, po.zylinderRadiusM, po.zylinderRadiusM});
        const std::vector<Abschnitt> rest = bradenRest();
        for (std::size_t i = 1; i < rest.size(); ++i) r.bohrung.abschnitte.push_back(rest[i]);
        bericht(r, 0.0);
    }
    {
        Rohr r;
        r.name = "E4 wie E1, Engnis r 3,33 mm (Denis Wick 6BS)";
        r.bohrung.abschnitte = bradenEingang(true, 0.00333);
        for (const Abschnitt& a : bradenRest()) r.bohrung.abschnitte.push_back(a);
        bericht(r, resonanzVon(bradenEingang(false, 0.00333)));
    }
    {
        Rohr r;
        r.name = "E5 wie E1 ohne Mundrohr: Mundstueck nach Braden, danach Zylinder r 6,95 (181,5 mm laenger)";
        r.bohrung.abschnitte = mund;
        r.bohrung.abschnitte.push_back({0.18148, 0.00695, 0.00695});
        for (const Abschnitt& a : bradenRest()) r.bohrung.abschnitte.push_back(a);
        bericht(r, res);
    }
    return 0;
}
