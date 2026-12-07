// S252, 34m-6 Abstrahlung am Alphorn (modal), die zwei in §9.6 nicht gerechneten Wege, nur Frequenzbereich:
//   1  Ausgang als Summe ueber Moden bis `bisHz` (5 / 6 kHz) mit angepassten Gewichten: je Mode der Zaehler a s + b
//      (reell, = komplexes Gewicht am komplexen Zustand: Ausgang 2 Re(w z)), kleinste Quadrate gegen die genaue
//      Uebertragung p(1 m) / U auf dem Raster 30 Hz … 6 kHz, relativ gewichtet (1 / |T|).
//      Zulaessig: T = i w rho / (4 pi) / (C Z_L + D) haengt nur am Fluss U der Lippe und hat dieselben Pole wie die
//      Eingangsimpedanz Z = (A Z_L + B) / (C Z_L + D); die Moden ueber 1,5 kHz laufen neben dem Kern her, vom Fluss
//      getrieben, ohne Rueckwirkung auf die Lippe.
//   2  Moden bis 1,5 kHz (wie der Kern) plus ein FIR vom Fluss fuer den Rest T - Modenausgang:
//      2a mit den Gewichten wie `RohrKern::ausgang` heute (p(1 m) / p_Eingang an der Modenfrequenz)
//      2b mit angepassten Gewichten (a s + b je Mode, angepasst bis 1,4 kHz)
// Bohrung mit der Lippe D gestreckt (1,0964 * 0,9933). Bau: 2026-12-06_S245_bau.bat.
// Die Vorlage definiert ihr eigenes `main` (ihr #undef hebt eine Umbenennung auf), deshalb in einem Namensraum
// eingebunden; alle Kopfdateien vorher, damit sie nicht in den Namensraum geraten.
#include "gemeinsam/Rohr.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <numbers>
#include <string>
#include <thread>
#include <vector>

namespace vorlage
{
#include "2026-12-07_S252_abstrahlung_alphorn.cpp"
}
using namespace vorlage;
using namespace ic;

namespace
{

struct Pol
{
    double wn, beta;
};

Komplex phi1(const Pol& p, double w) { return Komplex(0.0, w) / Komplex(p.wn * p.wn - w * w, w * p.beta); }
Komplex phi2(const Pol& p, double w) { return p.wn / Komplex(p.wn * p.wn - w * w, w * p.beta); }

/// Reelle Beiwerte (a_n, b_n) je Pol: kleinste Quadrate gegen soll auf [von, bis] Hz, relativ gewichtet, kleine Ridge.
std::vector<double> passe(const std::vector<Pol>& pole, const std::function<Komplex(double)>& soll, double von, double bis, double schritt)
{
    const std::size_t n = 2 * pole.size();
    std::vector<double> a(n * n, 0.0), rhs(n, 0.0);
    std::vector<Komplex> zeile(n);
    for (double f = von; f <= bis; f += schritt)
    {
        const double w = 2.0 * kPi * f;
        const Komplex t = soll(f);
        const double g = 1.0 / std::abs(t);
        for (std::size_t i = 0; i < pole.size(); ++i)
        {
            zeile[2 * i] = g * phi1(pole[i], w);
            zeile[2 * i + 1] = g * phi2(pole[i], w);
        }
        const Komplex tz = g * t;
        for (std::size_t i = 0; i < n; ++i)
        {
            rhs[i] += (std::conj(zeile[i]) * tz).real();
            for (std::size_t j = i; j < n; ++j) a[i * n + j] += (std::conj(zeile[i]) * zeile[j]).real();
        }
    }
    double spur = 0.0;
    for (std::size_t i = 0; i < n; ++i) spur += a[i * n + i];
    for (std::size_t i = 0; i < n; ++i)
    {
        a[i * n + i] += 1e-10 * spur / static_cast<double>(n);
        for (std::size_t j = 0; j < i; ++j) a[i * n + j] = a[j * n + i];
    }
    // Gauss mit Spaltenpivot
    for (std::size_t s = 0; s < n; ++s)
    {
        std::size_t p = s;
        for (std::size_t i = s + 1; i < n; ++i)
            if (std::abs(a[i * n + s]) > std::abs(a[p * n + s])) p = i;
        if (p != s)
        {
            for (std::size_t j = 0; j < n; ++j) std::swap(a[s * n + j], a[p * n + j]);
            std::swap(rhs[s], rhs[p]);
        }
        for (std::size_t i = s + 1; i < n; ++i)
        {
            const double f = a[i * n + s] / a[s * n + s];
            if (f == 0.0) continue;
            for (std::size_t j = s; j < n; ++j) a[i * n + j] -= f * a[s * n + j];
            rhs[i] -= f * rhs[s];
        }
    }
    for (std::size_t s = n; s-- > 0;)
    {
        double x = rhs[s];
        for (std::size_t j = s + 1; j < n; ++j) x -= a[s * n + j] * rhs[j];
        rhs[s] = x / a[s * n + s];
    }
    return rhs;
}

Komplex summe(const std::vector<Pol>& pole, const std::vector<double>& c, double hz)
{
    const double w = 2.0 * kPi * hz;
    Komplex s = 0.0;
    for (std::size_t i = 0; i < pole.size(); ++i) s += c[2 * i] * phi1(pole[i], w) + c[2 * i + 1] * phi2(pole[i], w);
    return s;
}

std::vector<Pol> poleAus(const std::vector<ImpedanzMode>& m)
{
    std::vector<Pol> p;
    for (const ImpedanzMode& x : m) p.push_back({2.0 * kPi * x.hz, 2.0 * kPi * x.hz / x.q});
    return p;
}

void firReihe(const char* name, const std::function<Komplex(double)>& genau, const std::function<Komplex(double)>& moden, std::size_t zahlModen)
{
    const auto rest = [&](double f) { return genau(f) - moden(f); };
    const std::vector<double> voll = firVon(rest, 1 << 15, 8192);
    double gesamt = 0.0;
    for (const double v : voll) gesamt += v * v;
    std::size_t start = 0, e99 = 0, e999 = 0;
    double s = 0.0;
    for (std::size_t i = 0; i < voll.size(); ++i)
    {
        s += voll[i] * voll[i];
        if (start == 0 && s > 1e-4 * gesamt) start = i;
        if (e99 == 0 && s > 0.99 * gesamt) e99 = i;
        if (e999 == 0 && s > 0.999 * gesamt) e999 = i;
    }
    std::printf("   %s: Rest-Antwort beginnt bei Takt %zu (0,01 %% der Energie), 99 %% nach %zu, 99,9 %% nach %zu Takten\n", name, start, e99, e999);
    for (const std::size_t m : {std::size_t{256}, std::size_t{512}, std::size_t{768}, std::size_t{1024}, std::size_t{1536}, std::size_t{2048}, std::size_t{4096}})
    {
        const std::vector<double> h = firVon(rest, 1 << 15, m);
        char z[96];
        std::snprintf(z, sizeof z, "%s + FIR %zu Takte (%zu Mult.)", name, m, 8 * zahlModen + m);
        zeile(z, vergleiche(genau, [&](double f) { return moden(f) + antwort(h, f); }));
    }
}

}  // namespace

int main()
{
    const Bohrung b = alphorn(1.0964 * 0.9933);
    std::printf("######## Alphorn (Lippe D), %.3f m ohne Mundstueck\n", laenge(b) - 0.100);
    const auto genau = [&](double hz) {
        const Kettenmatrix km = kettenmatrix(b, hz, kLuft);
        return vorfaktor(hz) / (km.c * abschlussImpedanz(b, hz, kLuft) + km.d);
    };
    std::printf("   Fehler: Teiltoene der Naturtoene 4, 8, 12, 16 bis 5 kHz — groesste Abweichung unter 1,4 kHz | darueber | Pegel -6 dB/Okt | -12 dB/Okt\n");

    // --- Weg 1: Moden bis bisHz, Gewichte angepasst ---
    // (1500 / 3000 / 5000 / 8000 Hz im ersten Lauf gerechnet, Ausgabe in der .txt; hier nur 6000 Hz — der Lauf dauert sonst 2,5 min)
    for (const double bisHz : {6000.0})
    {
        const std::vector<ImpedanzMode> m = impedanzModen(b, bisHz, false, 0.25);
        const std::vector<Pol> pole = poleAus(m);
        const std::vector<double> c = passe(pole, genau, 30.0, std::min(6000.0, bisHz + 200.0), 1.0);
        double qMin = 1e9, qMax = 0.0;
        for (const ImpedanzMode& x : m)
        {
            qMin = std::min(qMin, x.q);
            qMax = std::max(qMax, x.q);
        }
        char z[112];
        std::snprintf(z, sizeof z, "1 Moden bis %.0f Hz: %zu (Q %.0f-%.0f), %zu Mult.", m.back().hz, m.size(), qMin, qMax, 8 * m.size());
        zeile(z, vergleiche(genau, [&](double f) { return summe(pole, c, f); }));
        if (bisHz == 6000.0)
        {
            std::printf("      Abstand der Moden Hz bei 1 / 2 / 3 / 4 / 5 kHz:");
            for (const double f : {1000.0, 2000.0, 3000.0, 4000.0, 5000.0})
            {
                std::size_t i = 0;
                while (i + 2 < m.size() && m[i + 1].hz < f) ++i;
                std::printf("  %.1f (Q %.0f)", m[i + 1].hz - m[i].hz, m[i].q);
            }
            std::printf("\n      gegen genau, dB:");
            for (const double f : {185.0, 370.0, 740.0, 1110.0, 1480.0, 2035.0, 2960.0, 4440.0, 4995.0})
                std::printf("  %.0f Hz %+.2f", f, 20.0 * std::log10(std::abs(summe(pole, c, f)) / std::abs(genau(f))));
            std::printf("\n");
        }
    }

    // --- Weg 2: Moden bis 1,5 kHz plus FIR fuer den Rest ---
    const Raster raster = rasterAus([&](double f) { return eingangsImpedanz(b, f); });
    const std::vector<ImpedanzMode> roh = impedanzModen(b, 1500.0, false, 0.25);
    std::vector<ImpedanzMode> basis = roh, fit = passeAn(roh, b, roh.back().hz + 30.0);
    for (int it = 0; it < 3; ++it)
    {
        const Raster rr = rasterAus([&](double f) { return modal(fit, f); });
        for (std::size_t n = 0; n < basis.size() && n < raster.spitzen.size(); ++n)
        {
            std::size_t naechste = 0;
            for (std::size_t i = 0; i < rr.spitzen.size(); ++i)
                if (std::abs(rr.spitzen[i] - raster.spitzen[n]) < std::abs(rr.spitzen[naechste] - raster.spitzen[n])) naechste = i;
            basis[n].hz *= raster.spitzen[n] / rr.spitzen[naechste];
        }
        fit = passeAn(basis, b, roh.back().hz + 30.0);
    }
    std::vector<Komplex> gewicht;
    for (const ImpedanzMode& m : fit) gewicht.push_back(genau(m.hz) / eingangsImpedanz(b, m.hz));
    const auto heute = [&](double hz) {
        const double w = 2.0 * kPi * hz;
        Komplex p = 0.0;
        for (std::size_t i = 0; i < fit.size(); ++i)
        {
            const double wn = 2.0 * kPi * fit[i].hz;
            p += gewicht[i] * fit[i].spitze * wn / fit[i].q * Komplex(0.0, w) / Komplex(wn * wn - w * w, w * wn / fit[i].q);
        }
        return p;
    };
    const std::vector<Pol> poleKern = poleAus(fit);
    const std::vector<double> cKern = passe(poleKern, genau, 30.0, 1400.0, 0.5);
    const auto angepasst = [&](double hz) { return summe(poleKern, cKern, hz); };
    std::printf("\n   %zu Moden des Kerns bis %.0f Hz\n", fit.size(), fit.back().hz);
    zeile("2b nur Moden des Kerns, Gewichte angepasst", vergleiche(genau, angepasst));
    // Diagnose: wo liegt der Fehler? Verlauf um 1110 Hz (24. Naturton), genau gegen angepasst, und die Moden dort
    std::printf("      um 1110 Hz, |T| genau / angepasst dB:");
    for (double f = 1080.0; f <= 1140.0; f += 5.0)
        std::printf("  %.0f: %.1f / %.1f", f, 20.0 * std::log10(std::abs(genau(f))), 20.0 * std::log10(std::abs(angepasst(f))));
    std::printf("\n      Moden des Kerns dort (Hz, Q):");
    for (const ImpedanzMode& m : fit)
        if (m.hz > 1040.0 && m.hz < 1180.0) std::printf("  %.1f, %.1f", m.hz, m.q);
    std::printf("\n      groesster Fehler je Naturton 4 / 8 / 12 / 16 unter 1,4 kHz (Hz: dB):");
    for (const int n : {4, 8, 12, 16})
    {
        double wo = 0.0, wie = 0.0;
        for (int k = 1; k * n * kFis < 1400.0; ++k)
        {
            const double f = k * n * kFis, d = 20.0 * std::log10(std::abs(angepasst(f)) / std::abs(genau(f)));
            if (std::abs(d) > std::abs(wie))
            {
                wie = d;
                wo = f;
            }
        }
        std::printf("  %.0f: %+.1f", wo, wie);
    }
    std::printf("\n");
    firReihe("2a Moden heute", genau, heute, fit.size());
    firReihe("2b Moden angepasst", genau, angepasst, fit.size());
    return 0;
}
