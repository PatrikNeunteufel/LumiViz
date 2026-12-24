/**
 * @file Rohrschleife.cpp
 * @brief Gemeinsam: Reflexion und Abstrahlung des Rests als FIR fester Laenge (Herleitung im Kopf von `Rohrschleife.hpp`)
 */
#include "InstrumentModels/common/TubeLoop.hpp"

#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::core_models
{

namespace
{

constexpr double kPi = std::numbers::pi;

/// Je Frequenz der Rest einmal: die Reflexion am Ende des Zylinders, der Monopol je p⁺ und die Wellenzahl der Verluste.
struct Raw
{
    Complex reflection;
    Complex monopole;   ///< iωρ/(4π)·U_Ende je p⁺, ohne die Verluste des Zylinders
    Complex loss;   ///< Γ − ik des Zylinders
};

std::vector<Raw> rawOfRemainder(const Bore& rest, double cylinderRadiusM, int rate, const Air& air, std::size_t n)
{
    const double zc = air.density * air.speedOfSound / (kPi * cylinderRadiusM * cylinderRadiusM);
    std::vector<Raw> raw(n / 2 + 1);
    constexpr std::size_t piece = 64;
    parallelJe((n / 2 + 1 + piece - 1) / piece, [&](std::size_t b) {
        for (std::size_t k = b * piece; k < std::min(n / 2 + 1, (b + 1) * piece); ++k)
        {
            const double hz = std::max(1e-3, static_cast<double>(k) * rate / static_cast<double>(n));
            const ChainMatrix km = chainMatrix(rest, hz, air);
            const Complex zl = terminationImpedance(rest, hz, air);
            const Complex z = rest.end == Termination::Closed ? km.a / km.c : (km.a * zl + km.b) / (km.c * zl + km.d);
            const Complex refl = (z - zc) / (z + zc);
            // die Abstrahlung: p1 = (1 + R)·p⁺, U1 = (1 − R)·p⁺/Z_c am Anfang des Rests; [p2; U2] = K⁻¹·[p1; U1]
            const Complex p1 = 1.0 + refl;
            const Complex u1 = (1.0 - refl) / zc;
            const Complex p2 = km.d * p1 - km.b * u1;
            Complex u2 = -km.c * p1 + km.a * u1;
            // mit Daempfer strahlt nur der Fluss durch die Restflaeche ab
            if (rest.muteHz > 0.0 && (rest.end == Termination::Open || rest.end == Termination::Unflanged))
            {
                Bore without = rest;
                without.muteHz = 0.0;
                u2 = p2 * std::max(1e-6, rest.muteRemainder) / terminationImpedance(without, hz, air);
            }
            const double omega = 2.0 * kPi * hz;
            raw[k] = {refl, Complex(0.0, omega) * air.density / (4.0 * kPi) * u2,
                      wavenumber(cylinderRadiusM, hz, air, true) - Complex(0.0, 2.0 * kPi * hz / air.speedOfSound)};
        }
    });
    return raw;
}

}  // namespace


std::vector<double> fixedFir(const std::vector<Complex>& spectrum, std::size_t n, std::size_t length)
{
    std::vector<double> h(n);
    fft().backward(spectrum, h);
    h.resize(std::min(length, n));
    // das letzte Fuenftel weich auslaufen lassen
    const std::size_t m = h.size();
    const std::size_t fade = std::max<std::size_t>(1, m / 5);
    for (std::size_t i = 0; i < fade; ++i) h[m - 1 - i] *= 0.5 - 0.5 * std::cos(kPi * static_cast<double>(i) / fade);
    return h;
}

std::vector<Complex> radiationFactor(const Bore& b, int rate, std::size_t n, const Air& air)
{
    std::vector<Complex> m(n / 2 + 1, Complex(1.0, 0.0));
    if (b.sections.empty() || (b.end != Termination::Open && b.end != Termination::Unflanged)) return m;
    // die abstrahlende Oeffnung: mit Daempfer die Restflaeche (Radius mal √Rest), ohne den Helmholtz-Zweig
    Bore opening = b;
    opening.muteHz = 0.0;
    if (b.muteHz > 0.0) opening.sections.back().radiusOutM *= std::sqrt(std::max(1e-6, b.muteRemainder));
    // ln des Betrags √(4πc·Re Z_L/(ρω²)) auf den Bins; bei 0 Hz der Grenzwert 1 (kleine ka: Monopol)
    std::vector<Complex> logMagnitude(n / 2 + 1, Complex(0.0, 0.0));
    for (std::size_t k = 1; k <= n / 2; ++k)
    {
        const double hz = static_cast<double>(k) * rate / static_cast<double>(n), w = 2.0 * kPi * hz;
        const double v = 4.0 * kPi * air.speedOfSound * terminationImpedance(opening, hz, air).real() / (air.density * w * w);
        logMagnitude[k] = 0.5 * std::log(std::max(1e-24, v));
    }
    // reelles Cepstrum, gefaltet (kausal), zurueck: minimalphasig mit demselben Betrag
    std::vector<double> c(n);
    fft().backward(logMagnitude, c);
    for (std::size_t k = 1; k < n / 2; ++k) c[k] *= 2.0;
    for (std::size_t k = n / 2 + 1; k < n; ++k) c[k] = 0.0;
    fft().forward(c, m);
    for (Complex& x : m) x = std::exp(x);
    return m;
}

std::vector<LoopFilter> fixedLoopFiltersPerLength(const Bore& rest, double cylinderRadiusM, const std::vector<double>& lengths, int rate,
                                                   std::size_t reflectionTaps, std::size_t radiationTaps, const Air& air)
{
    const std::size_t n = kFixedFft;
    const std::vector<Raw> raw = rawOfRemainder(rest, cylinderRadiusM, rate, air, n);
    // LR26 a: der Druck in 1 m aus der Leistung ueber alle Richtungen (Monopol mal minimalphasigem Faktor)
    const std::vector<Complex> factor = radiationFactor(rest, rate, n, air);
    std::vector<LoopFilter> filter;
    for (const double length : lengths)
    {
        std::vector<Complex> r(n / 2 + 1), a(n / 2 + 1);
        for (std::size_t k = 0; k <= n / 2; ++k)
        {
            // die Verluste des Zylinders ohne seine Laufzeit: e^(−(Γ − ik)·L) je Weg
            const Complex path = std::exp(-raw[k].loss * length);
            r[k] = raw[k].reflection * path * path;
            a[k] = raw[k].monopole * path * factor[k];
        }
        // Gleichanteil und Nyquist reell
        r[0] = r[0].real();
        r[n / 2] = r[n / 2].real();
        a[0] = 0.0;
        a[n / 2] = a[n / 2].real();
        LoopFilter f;
        f.cylinderZc = air.density * air.speedOfSound / (kPi * cylinderRadiusM * cylinderRadiusM);
        f.reflection = fixedFir(r, n, reflectionTaps);
        f.radiation = fixedFir(a, n, radiationTaps);
        filter.push_back(std::move(f));
    }
    return filter;
}

LoopFilter fixedLoopFilter(const Bore& rest, double cylinderRadiusM, double cylinderLengthM, int rate, std::size_t reflectionTaps,
                                    std::size_t radiationTaps, const Air& air)
{
    return fixedLoopFiltersPerLength(rest, cylinderRadiusM, {cylinderLengthM}, rate, reflectionTaps, radiationTaps, air).front();
}

}  // namespace lumi::kern
