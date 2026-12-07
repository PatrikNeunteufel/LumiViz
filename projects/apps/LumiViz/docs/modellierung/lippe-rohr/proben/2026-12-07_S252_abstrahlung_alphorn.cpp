// S252, 34m-6 Abstrahlung (Alphorn, modaler Resonator): die genaue Uebertragung p(1 m) / U_Lippe der Bohrung nach §4.1
// der Herleitung gegen drei Wege, den Schall aus dem Kern zu holen:
//   M  Ausgang aus den Moden (`RohrKern::ausgang`): Gewicht je Mode = p(1 m) / p_Eingang an der Modenfrequenz
//   F  ein FIR von der Lippe aus (U -> p(1 m)) fester Laenge
//   Z  zwei FIR aus der Kettenmatrix der ganzen Bohrung: p(1 m) = i w rho / (4 pi) * (A * U - C * p_Eingang) — beide
//      Groessen kennt der Kern je Takt; die Antworten sind so lang wie die Laufzeit der Bohrung
// Nur Frequenzbereich. Bau: 2026-12-06_S245_bau.bat.
#define main s250_main
#include "2026-12-07_S250_alphorn.cpp"
#undef main

#include "2026-12-07_S252_kennlinie.hpp"

namespace
{

const Luft kLuft;

Komplex vorfaktor(double hz) { return Komplex(0.0, 2.0 * kPi * hz) * kLuft.dichte / (4.0 * kPi); }

/// Die ersten m Werte der Impulsantwort eines Spektrums x[0 … n/2] (Periode n Takte), letzte 20 % ausgeblendet.
std::vector<double> firVon(const std::function<Komplex(double)>& spektrum, std::size_t n, std::size_t m)
{
    std::vector<Komplex> x(n / 2 + 1);
    for (std::size_t k = 1; k <= n / 2; ++k) x[k] = spektrum(static_cast<double>(k) * kRate / static_cast<double>(n));
    x[0] = 0.0;
    x[n / 2] = x[n / 2].real();
    std::vector<double> h(m);
    for (std::size_t j = 0; j < m; ++j)
    {
        double s = ((j % 2) ? -1.0 : 1.0) * x[n / 2].real();
        for (std::size_t k = 1; k < n / 2; ++k)
        {
            const double w = 2.0 * kPi * static_cast<double>(k * j % n) / static_cast<double>(n);
            s += 2.0 * (x[k].real() * std::cos(w) - x[k].imag() * std::sin(w));
        }
        h[j] = s / static_cast<double>(n);
    }
    const std::size_t blende = std::max<std::size_t>(1, m / 5);
    for (std::size_t i = 0; i < blende; ++i) h[m - 1 - i] *= 0.5 - 0.5 * std::cos(kPi * static_cast<double>(i) / blende);
    return h;
}

Komplex antwort(const std::vector<double>& h, double hz)
{
    Komplex s = 0.0;
    const double d = -2.0 * kPi * hz / kRate;
    for (std::size_t j = 0; j < h.size(); ++j) s += h[j] * Komplex(std::cos(d * static_cast<double>(j)), std::sin(d * static_cast<double>(j)));
    return s;
}

struct Fehler
{
    double dbUnten = 0.0, dbOben = 0.0, a6 = 0.0, k6 = 0.0, a12 = 0.0, k12 = 0.0;
};

/// Teiltoene der Naturtoene 4, 8, 12, 16 bis 5 kHz: groesste Abweichung unter und ueber 1,4 kHz; bewerteter Pegel fuer ein
/// Spektrum des Flusses, das mit 6 bzw. 12 dB je Oktave faellt (die groesste Abweichung ueber die vier Toene).
Fehler vergleiche(const std::function<Komplex(double)>& soll, const std::function<Komplex(double)>& ist)
{
    Fehler e;
    for (const int n : {4, 8, 12, 16})
    {
        const double f0 = n * kFis;
        double s[4] = {0, 0, 0, 0}, i[4] = {0, 0, 0, 0};
        for (int k = 1; k * f0 < 5000.0; ++k)
        {
            const double f = k * f0;
            const Komplex a = soll(f), b = ist(f);
            const double d = std::abs(20.0 * std::log10(std::max(1e-300, std::abs(b)) / std::abs(a)));
            (f < 1400.0 ? e.dbUnten : e.dbOben) = std::max(f < 1400.0 ? e.dbUnten : e.dbOben, d);
            const double wa = std::pow(10.0, 0.1 * s252::aDb(f)), wk = std::pow(10.0, 0.1 * s252::kDb(f));
            const double g6 = 1.0 / (k * 1.0 * k), g12 = g6 * g6;
            s[0] += std::norm(a) * g6 * wa;
            i[0] += std::norm(b) * g6 * wa;
            s[1] += std::norm(a) * g6 * wk;
            i[1] += std::norm(b) * g6 * wk;
            s[2] += std::norm(a) * g12 * wa;
            i[2] += std::norm(b) * g12 * wa;
            s[3] += std::norm(a) * g12 * wk;
            i[3] += std::norm(b) * g12 * wk;
        }
        const auto d = [&](int q) { return 10.0 * std::log10(i[q] / s[q]); };
        const auto groesser = [](double x, double y) { return std::abs(y) > std::abs(x) ? y : x; };
        e.a6 = groesser(e.a6, d(0));
        e.k6 = groesser(e.k6, d(1));
        e.a12 = groesser(e.a12, d(2));
        e.k12 = groesser(e.k12, d(3));
    }
    return e;
}

void zeile(const char* name, const Fehler& e)
{
    std::printf("   %-44s  %7.2f dB  %7.2f dB | A %+6.2f  K %+6.2f | A %+6.2f  K %+6.2f\n", name, e.dbUnten, e.dbOben, e.a6, e.k6, e.a12, e.k12);
}

}  // namespace

int main()
{
    const Bohrung b = alphorn(1.0982);
    const double rEnde = b.abschnitte.back().radiusAusM;
    std::printf("######## Alphorn, %.3f m ohne Mundstueck; Radius am Ende %.1f mm: ka = 1 bei %.0f Hz, ka = 2 bei %.0f Hz\n", laenge(b) - 0.100, rEnde * 1e3,
                kLuft.schall / (2.0 * kPi * rEnde), 2.0 * kLuft.schall / (2.0 * kPi * rEnde));
    const auto genau = [&](double hz) {
        const Kettenmatrix km = kettenmatrix(b, hz, kLuft);
        return vorfaktor(hz) / (km.c * abschlussImpedanz(b, hz, kLuft) + km.d);
    };
    std::printf("   |p(1 m) / U| genau, dB re 1 Pa s/m3:");
    for (const double f : {100.0, 300.0, 1000.0, 1500.0, 2000.0, 3000.0, 5000.0}) std::printf("  %.0f Hz %.1f", f, 20.0 * std::log10(std::abs(genau(f))));
    std::printf("\n");

    // die Moden wie in §4.2: Gewichte nicht negativ, Frequenzen nachgefuehrt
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
    std::printf("   %zu Moden bis %.0f Hz\n", fit.size(), fit.back().hz);
    // M: Gewicht je Mode
    std::vector<Komplex> gewicht;
    for (const ImpedanzMode& m : fit) gewicht.push_back(genau(m.hz) / eingangsImpedanz(b, m.hz));
    const auto ausModen = [&](double hz) {
        const double w = 2.0 * kPi * hz;
        Komplex p = 0.0;
        for (std::size_t i = 0; i < fit.size(); ++i)
        {
            const double wn = 2.0 * kPi * fit[i].hz;
            p += gewicht[i] * fit[i].spitze * wn / fit[i].q * Komplex(0.0, w) / Komplex(wn * wn - w * w, w * wn / fit[i].q);
        }
        return p;
    };
    std::printf("\n   Teiltoene der Naturtoene 4, 8, 12, 16 bis 5 kHz: groesste Abweichung unter 1,4 kHz | darueber | Pegel -6 dB/Okt | -12 dB/Okt\n");
    zeile("M Ausgang aus den Moden", vergleiche(genau, ausModen));
    std::printf("      M gegen genau, dB:");
    for (const double f : {185.0, 370.0, 740.0, 1110.0, 1480.0, 1665.0, 2035.0, 2960.0, 4440.0})
        std::printf("  %.0f Hz %+.1f", f, 20.0 * std::log10(std::abs(ausModen(f)) / std::abs(genau(f))));
    std::printf("\n");

    // F: ein FIR von der Lippe aus
    constexpr std::size_t gross = 1 << 16;
    {
        const std::vector<double> voll = firVon(genau, gross, 16384);
        double gesamt = 0.0;
        for (const double v : voll) gesamt += v * v;
        std::printf("   F: Energie der Impulsantwort U -> p(1 m) erreicht nach Takten (von 16384):");
        for (const double anteil : {0.9, 0.99, 0.999, 0.9999})
        {
            double s = 0.0;
            std::size_t i = 0;
            for (; i < voll.size() && s < anteil * gesamt; ++i) s += voll[i] * voll[i];
            std::printf("  %g %%: %zu", 100.0 * anteil, i);
        }
        std::printf("\n");
    }
    for (const std::size_t m : {std::size_t{1024}, std::size_t{2048}, std::size_t{4096}, std::size_t{8192}})
    {
        const std::vector<double> h = firVon(genau, gross, m);
        char name[64];
        std::snprintf(name, sizeof name, "F ein FIR U -> p(1 m), %zu Takte", m);
        zeile(name, vergleiche(genau, [&](double f) { return antwort(h, f); }));
    }

    // Z: zwei FIR aus der Kettenmatrix
    const auto ta = [&](double hz) { return vorfaktor(hz) * kettenmatrix(b, hz, kLuft).a; };
    const auto tc = [&](double hz) { return vorfaktor(hz) * kettenmatrix(b, hz, kLuft).c; };
    std::printf("   Z: |i w rho/(4 pi) A| und |… C| dB:");
    for (const double f : {100.0, 1000.0, 5000.0, 10000.0, 20000.0})
        std::printf("  %.0f Hz %.1f / %.1f", f, 20.0 * std::log10(std::abs(ta(f))), 20.0 * std::log10(std::abs(tc(f))));
    std::printf("\n");
    for (const std::size_t m : {std::size_t{512}, std::size_t{640}, std::size_t{768}, std::size_t{1024}, std::size_t{2048}})
    {
        const std::vector<double> ha = firVon(ta, 1 << 14, m), hc = firVon(tc, 1 << 14, m);
        char name[80];
        std::snprintf(name, sizeof name, "Z zwei FIR, je %zu Takte, p_Eingang genau", m);
        zeile(name, vergleiche(genau, [&](double f) { return antwort(ha, f) - antwort(hc, f) * eingangsImpedanz(b, f); }));
        std::snprintf(name, sizeof name, "Z zwei FIR, je %zu Takte, p_Eingang modal", m);
        zeile(name, vergleiche(genau, [&](double f) { return antwort(ha, f) - antwort(hc, f) * modal(fit, f); }));
    }
    // A und C tragen je eine vor- und eine nachlaufende Welle (cosh, sinh): fuer sich nicht kausal, im periodischen FIR
    // faellt der vorlaufende Teil ans Ende und wird abgeschnitten. Mit einer Verzoegerung des Ausgangs um die Laufzeit der
    // Bohrung (hier 640 Takte = 13,3 ms) sind beide kausal und doppelt so lang.
    constexpr double verz = 640.0;
    const auto dreh = [&](double hz) { return std::exp(Komplex(0.0, -2.0 * kPi * hz * verz / kRate)); };
    const auto tav = [&](double hz) { return ta(hz) * dreh(hz); };
    const auto tcv = [&](double hz) { return tc(hz) * dreh(hz); };
    const auto genauV = [&](double hz) { return genau(hz) * dreh(hz); };
    for (const std::size_t m : {std::size_t{1280}, std::size_t{1536}, std::size_t{2048}})
    {
        const std::vector<double> ha = firVon(tav, 1 << 14, m), hc = firVon(tcv, 1 << 14, m);
        char name[80];
        std::snprintf(name, sizeof name, "Z verzoegert 640, je %zu, p_Eingang genau", m);
        zeile(name, vergleiche(genauV, [&](double f) { return antwort(ha, f) - antwort(hc, f) * eingangsImpedanz(b, f); }));
        std::snprintf(name, sizeof name, "Z verzoegert 640, je %zu, p_Eingang modal", m);
        zeile(name, vergleiche(genauV, [&](double f) { return antwort(ha, f) - antwort(hc, f) * modal(fit, f); }));
    }
    return 0;
}
