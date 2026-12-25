/**
 * @file TubeLoop.cpp
 * @brief Common: reflection and radiation of the remainder as an FIR of fixed length (derivation in the header of
 *        `TubeLoop.hpp`)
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

/// Per frequency the remainder once: the reflection at the end of the cylinder, the monopole per p⁺ and the wavenumber
/// of the losses.
struct Raw
{
    Complex reflection;
    Complex monopole;   ///< iωρ/(4π)·U_end per p⁺, without the losses of the cylinder
    Complex loss;   ///< Γ − ik of the cylinder
};

std::vector<Raw> rawOfRemainder(const Bore& rest, double cylinderRadiusM, int rate, const Air& air, std::size_t n)
{
    const double zc = air.density * air.speedOfSound / (kPi * cylinderRadiusM * cylinderRadiusM);
    std::vector<Raw> raw(n / 2 + 1);
    constexpr std::size_t piece = 64;
    parallelPer((n / 2 + 1 + piece - 1) / piece, [&](std::size_t b) {
        for (std::size_t k = b * piece; k < std::min(n / 2 + 1, (b + 1) * piece); ++k)
        {
            const double hz = std::max(1e-3, static_cast<double>(k) * rate / static_cast<double>(n));
            const ChainMatrix km = chainMatrix(rest, hz, air);
            const Complex zl = terminationImpedance(rest, hz, air);
            const Complex z = rest.end == Termination::Closed ? km.a / km.c : (km.a * zl + km.b) / (km.c * zl + km.d);
            const Complex refl = (z - zc) / (z + zc);
            // the radiation: p1 = (1 + R)·p⁺, U1 = (1 − R)·p⁺/Z_c at the start of the remainder; [p2; U2] = K⁻¹·[p1; U1]
            const Complex p1 = 1.0 + refl;
            const Complex u1 = (1.0 - refl) / zc;
            const Complex p2 = km.d * p1 - km.b * u1;
            Complex u2 = -km.c * p1 + km.a * u1;
            // with a mute only the flow through the remaining area radiates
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
    // let the last fifth taper off smoothly
    const std::size_t m = h.size();
    const std::size_t fade = std::max<std::size_t>(1, m / 5);
    for (std::size_t i = 0; i < fade; ++i) h[m - 1 - i] *= 0.5 - 0.5 * std::cos(kPi * static_cast<double>(i) / fade);
    return h;
}

std::vector<Complex> radiationFactor(const Bore& b, int rate, std::size_t n, const Air& air)
{
    std::vector<Complex> m(n / 2 + 1, Complex(1.0, 0.0));
    if (b.sections.empty() || (b.end != Termination::Open && b.end != Termination::Unflanged)) return m;
    // the radiating opening: with a mute the remaining area (radius times √remainder), without the Helmholtz branch
    Bore opening = b;
    opening.muteHz = 0.0;
    if (b.muteHz > 0.0) opening.sections.back().radiusOutM *= std::sqrt(std::max(1e-6, b.muteRemainder));
    // ln of the magnitude √(4πc·Re Z_L/(ρω²)) on the bins; at 0 Hz the limit 1 (small ka: monopole)
    std::vector<Complex> logMagnitude(n / 2 + 1, Complex(0.0, 0.0));
    for (std::size_t k = 1; k <= n / 2; ++k)
    {
        const double hz = static_cast<double>(k) * rate / static_cast<double>(n), w = 2.0 * kPi * hz;
        const double v = 4.0 * kPi * air.speedOfSound * terminationImpedance(opening, hz, air).real() / (air.density * w * w);
        logMagnitude[k] = 0.5 * std::log(std::max(1e-24, v));
    }
    // real cepstrum, folded (causal), back: minimum-phase with the same magnitude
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
    // LR26 a: the pressure at 1 m from the power over all directions (monopole times minimum-phase factor)
    const std::vector<Complex> factor = radiationFactor(rest, rate, n, air);
    std::vector<LoopFilter> filter;
    for (const double length : lengths)
    {
        std::vector<Complex> r(n / 2 + 1), a(n / 2 + 1);
        for (std::size_t k = 0; k <= n / 2; ++k)
        {
            // the losses of the cylinder without its travel time: e^(−(Γ − ik)·L) per way
            const Complex path = std::exp(-raw[k].loss * length);
            r[k] = raw[k].reflection * path * path;
            a[k] = raw[k].monopole * path * factor[k];
        }
        // DC component and Nyquist real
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

}  // namespace lumi::core_models
