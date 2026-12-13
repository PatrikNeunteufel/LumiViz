/**
 * @file Rohrschleife.cpp
 * @brief Gemeinsam: Reflexion und Abstrahlung des Rests als FIR fester Laenge (Herleitung im Kopf von `Rohrschleife.hpp`)
 */
#include "InstrumentModels/gemeinsam/Rohrschleife.hpp"

#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::kern
{

namespace
{

constexpr double kPi = std::numbers::pi;

/// Ein Skalarprodukt in vier Teilsummen fester Reihenfolge (E1 a).
double skalar(const double* a, const double* b, std::size_t n)
{
    double s0 = 0.0, s1 = 0.0, s2 = 0.0, s3 = 0.0;
    std::size_t j = 0;
    for (; j + 4 <= n; j += 4)
    {
        s0 += a[j] * b[j];
        s1 += a[j + 1] * b[j + 1];
        s2 += a[j + 2] * b[j + 2];
        s3 += a[j + 3] * b[j + 3];
    }
    for (; j < n; ++j) s0 += a[j] * b[j];
    return (s0 + s1) + (s2 + s3);
}

/// Je Frequenz der Rest einmal: die Reflexion am Ende des Zylinders, der Monopol je p⁺ und die Wellenzahl der Verluste.
struct Roh
{
    Komplex reflexion;
    Komplex monopol;   ///< iωρ/(4π)·U_Ende je p⁺, ohne die Verluste des Zylinders
    Komplex verlust;   ///< Γ − ik des Zylinders
};

std::vector<Roh> rohDesRests(const Bohrung& rest, double zylinderRadiusM, int rate, const Luft& luft, std::size_t n)
{
    const double zc = luft.dichte * luft.schall / (kPi * zylinderRadiusM * zylinderRadiusM);
    std::vector<Roh> roh(n / 2 + 1);
    constexpr std::size_t stueck = 64;
    parallelJe((n / 2 + 1 + stueck - 1) / stueck, [&](std::size_t b) {
        for (std::size_t k = b * stueck; k < std::min(n / 2 + 1, (b + 1) * stueck); ++k)
        {
            const double hz = std::max(1e-3, static_cast<double>(k) * rate / static_cast<double>(n));
            const Kettenmatrix km = kettenmatrix(rest, hz, luft);
            const Komplex zl = abschlussImpedanz(rest, hz, luft);
            const Komplex z = rest.ende == Abschluss::Geschlossen ? km.a / km.c : (km.a * zl + km.b) / (km.c * zl + km.d);
            const Komplex refl = (z - zc) / (z + zc);
            // die Abstrahlung: p1 = (1 + R)·p⁺, U1 = (1 − R)·p⁺/Z_c am Anfang des Rests; [p2; U2] = K⁻¹·[p1; U1]
            const Komplex p1 = 1.0 + refl;
            const Komplex u1 = (1.0 - refl) / zc;
            const Komplex p2 = km.d * p1 - km.b * u1;
            Komplex u2 = -km.c * p1 + km.a * u1;
            // mit Daempfer strahlt nur der Fluss durch die Restflaeche ab
            if (rest.daempferHz > 0.0 && (rest.ende == Abschluss::Offen || rest.ende == Abschluss::Unbeflanscht))
            {
                Bohrung ohne = rest;
                ohne.daempferHz = 0.0;
                u2 = p2 * std::max(1e-6, rest.daempferRest) / abschlussImpedanz(ohne, hz, luft);
            }
            const double omega = 2.0 * kPi * hz;
            roh[k] = {refl, Komplex(0.0, omega) * luft.dichte / (4.0 * kPi) * u2,
                      wellenzahl(zylinderRadiusM, hz, luft, true) - Komplex(0.0, 2.0 * kPi * hz / luft.schall)};
        }
    });
    return roh;
}

}  // namespace

double skalarprodukt(const double* a, const double* b, std::size_t n) { return skalar(a, b, n); }

std::vector<double> firFest(const std::vector<Komplex>& spektrum, std::size_t n, std::size_t laenge)
{
    std::vector<double> h(n);
    fft().rueckwaerts(spektrum, h);
    h.resize(std::min(laenge, n));
    // das letzte Fuenftel weich auslaufen lassen
    const std::size_t m = h.size();
    const std::size_t blende = std::max<std::size_t>(1, m / 5);
    for (std::size_t i = 0; i < blende; ++i) h[m - 1 - i] *= 0.5 - 0.5 * std::cos(kPi * static_cast<double>(i) / blende);
    return h;
}

std::vector<Komplex> abstrahlFaktor(const Bohrung& b, int rate, std::size_t n, const Luft& luft)
{
    std::vector<Komplex> m(n / 2 + 1, Komplex(1.0, 0.0));
    if (b.abschnitte.empty() || (b.ende != Abschluss::Offen && b.ende != Abschluss::Unbeflanscht)) return m;
    // die abstrahlende Oeffnung: mit Daempfer die Restflaeche (Radius mal √Rest), ohne den Helmholtz-Zweig
    Bohrung oeffnung = b;
    oeffnung.daempferHz = 0.0;
    if (b.daempferHz > 0.0) oeffnung.abschnitte.back().radiusAusM *= std::sqrt(std::max(1e-6, b.daempferRest));
    // ln des Betrags √(4πc·Re Z_L/(ρω²)) auf den Bins; bei 0 Hz der Grenzwert 1 (kleine ka: Monopol)
    std::vector<Komplex> logBetrag(n / 2 + 1, Komplex(0.0, 0.0));
    for (std::size_t k = 1; k <= n / 2; ++k)
    {
        const double hz = static_cast<double>(k) * rate / static_cast<double>(n), w = 2.0 * kPi * hz;
        const double v = 4.0 * kPi * luft.schall * abschlussImpedanz(oeffnung, hz, luft).real() / (luft.dichte * w * w);
        logBetrag[k] = 0.5 * std::log(std::max(1e-24, v));
    }
    // reelles Cepstrum, gefaltet (kausal), zurueck: minimalphasig mit demselben Betrag
    std::vector<double> c(n);
    fft().rueckwaerts(logBetrag, c);
    for (std::size_t k = 1; k < n / 2; ++k) c[k] *= 2.0;
    for (std::size_t k = n / 2 + 1; k < n; ++k) c[k] = 0.0;
    fft().vorwaerts(c, m);
    for (Komplex& x : m) x = std::exp(x);
    return m;
}

std::vector<SchleifenFilter> schleifenFilterFestJe(const Bohrung& rest, double zylinderRadiusM, const std::vector<double>& laengen, int rate,
                                                   std::size_t reflexionTakte, std::size_t abstrahlungTakte, const Luft& luft)
{
    const std::size_t n = kFestFft;
    const std::vector<Roh> roh = rohDesRests(rest, zylinderRadiusM, rate, luft, n);
    // LR26 a: der Druck in 1 m aus der Leistung ueber alle Richtungen (Monopol mal minimalphasigem Faktor)
    const std::vector<Komplex> faktor = abstrahlFaktor(rest, rate, n, luft);
    std::vector<SchleifenFilter> filter;
    for (const double laenge : laengen)
    {
        std::vector<Komplex> r(n / 2 + 1), a(n / 2 + 1);
        for (std::size_t k = 0; k <= n / 2; ++k)
        {
            // die Verluste des Zylinders ohne seine Laufzeit: e^(−(Γ − ik)·L) je Weg
            const Komplex weg = std::exp(-roh[k].verlust * laenge);
            r[k] = roh[k].reflexion * weg * weg;
            a[k] = roh[k].monopol * weg * faktor[k];
        }
        // Gleichanteil und Nyquist reell
        r[0] = r[0].real();
        r[n / 2] = r[n / 2].real();
        a[0] = 0.0;
        a[n / 2] = a[n / 2].real();
        SchleifenFilter f;
        f.zylinderZc = luft.dichte * luft.schall / (kPi * zylinderRadiusM * zylinderRadiusM);
        f.reflexion = firFest(r, n, reflexionTakte);
        f.abstrahlung = firFest(a, n, abstrahlungTakte);
        filter.push_back(std::move(f));
    }
    return filter;
}

SchleifenFilter schleifenFilterFest(const Bohrung& rest, double zylinderRadiusM, double zylinderLaengeM, int rate, std::size_t reflexionTakte,
                                    std::size_t abstrahlungTakte, const Luft& luft)
{
    return schleifenFilterFestJe(rest, zylinderRadiusM, {zylinderLaengeM}, rate, reflexionTakte, abstrahlungTakte, luft).front();
}

}  // namespace lumi::kern
