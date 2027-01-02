/**
 * @file PipeFilterTools.hpp
 * @brief Classes 8 and 9: how the filters of a tube come from its response — shared by `Pipe.cpp` and `FlutePipe.cpp`, not public
 */
#pragma once

#include "InstrumentCore/Fft.hpp"
#include "InstrumentModels/common/WaveLoop.hpp"
#include "InstrumentModels/woodwind/Pipe.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace lumi::core_models::woodwind::filters
{

inline constexpr double kPi = std::numbers::pi;
inline constexpr double kHoleHz = 400.0;  // where mass and resistance of the register hole are read off

inline double binHz(std::size_t k, std::size_t n, int rate) { return std::max(0.5, static_cast<double>(k) * rate / static_cast<double>(n)); }

/// The last tenth of the band fades out (no step at the Nyquist frequency).
inline double fadeAt(std::size_t k, std::size_t n)
{
    const double x = static_cast<double>(k) / static_cast<double>(n / 2);
    return x > 0.9 ? 0.5 + 0.5 * std::cos(kPi * (x - 0.9) / 0.1) : 1.0;
}

/// The admittance of a mass as the time step computes it (trapezoidal rule).
inline Complex massAdmittance(double inertance, double hz, int rate)
{
    if (inertance <= 0.0) return 0.0;
    const Complex z = std::polar(1.0, -2.0 * kPi * hz / rate);
    return 0.5 / (rate * inertance) * (1.0 + z) / (1.0 - z);
}

inline void realAtEnds(std::vector<Complex>& v)
{
    v.front() = v.front().real();
    v.back() = v.back().real();
}

/// `fixedFir`, and what the band limit leaves before sample `first` is not thrown away but put on the first two samples so that sum and
/// first moment stay: value and delay at low frequencies. Without it the reflection of the tube below the register hole lost up to 0.02,
/// against a loss of 0.07 to 0.10 per round trip, and the played resonance stood up to 16 % beside the bore (37-7c).
inline std::vector<double> causalFir(const std::vector<Complex>& spectrum, std::size_t n, std::size_t length, std::size_t first = 0)
{
    std::vector<double> h(n);
    fft().backward(spectrum, h);
    double sum = 0.0, moment = 0.0;
    constexpr std::size_t kRinging = 64;  // further back lies the late end of the response, folded by the transform
    for (std::size_t k = 1; k < kRinging; ++k)
    {
        const double v = h[first >= k ? first - k : n + first - k] * (0.5 + 0.5 * std::cos(kPi * static_cast<double>(k) / kRinging));
        sum += v;
        moment -= static_cast<double>(k) * v;
    }
    std::vector<double> o = fixedFir(spectrum, n, length);
    std::fill_n(o.begin(), first, 0.0);
    o[first] += sum - moment;
    o[first + 1] += moment;
    return o;
}

/// The part of the bore from `from` to `to`, holes included, positions counted from its start.
inline Bore part(const Bore& b, double from, double to)
{
    Bore o = b;
    o.sections.clear();
    o.holes.clear();
    o.inputVolumeM3 = 0.0;
    double x = 0.0;
    for (const Section& s : b.sections)
    {
        const double a = std::max(from, x), e = std::min(to, x + s.lengthM);
        if (e > a + 1e-9)
        {
            const double slope = (s.radiusOutM - s.radiusInM) / s.lengthM;
            o.sections.push_back({e - a, s.radiusInM + slope * (a - x), s.radiusInM + slope * (e - x)});
        }
        x += s.lengthM;
    }
    for (ToneHole h : b.holes)
        if (h.positionM > from && h.positionM < to)
        {
            h.positionM -= from;
            o.holes.push_back(h);
        }
    return o;
}

/// Minimum phase from the magnitude given as its logarithm (real cepstrum, folded).
inline std::vector<Complex> minimumPhase(const std::vector<Complex>& logMagnitude, std::size_t n)
{
    std::vector<double> c(n);
    fft().backward(logMagnitude, c);
    for (std::size_t k = 1; k < n / 2; ++k) c[k] *= 2.0;
    std::fill(c.begin() + static_cast<std::ptrdiff_t>(n / 2) + 1, c.end(), 0.0);
    std::vector<Complex> m(n / 2 + 1);
    fft().forward(c, m);
    for (Complex& x : m) x = std::exp(x);
    return m;
}

inline RegisterFilter registerFilter(const Bore& b, const ToneHole& hole, const Air& air, int rate, std::size_t n, std::size_t taps)
{
    const Bore up = part(b, 0.0, hole.positionM);
    RegisterFilter f;
    f.z1 = waveImpedance(up, air);
    f.z2 = waveImpedance(part(b, hole.positionM, 1e9), air);
    std::vector<Complex> s[4];
    for (auto& v : s) v.resize(n / 2 + 1);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const ChainMatrix m = chainMatrix(up, binHz(k, n, rate), air);
        const Complex den = m.a * f.z2 + m.b + m.c * f.z1 * f.z2 + m.d * f.z1;
        const double fade = fadeAt(k, n);
        s[0][k] = fade * (m.a * f.z2 + m.b - m.c * f.z1 * f.z2 - m.d * f.z1) / den;
        s[1][k] = fade * 2.0 * f.z1 / den;
        s[2][k] = fade * 2.0 * f.z2 / den;
        s[3][k] = fade * (-m.a * f.z2 + m.b - m.c * f.z1 * f.z2 + m.d * f.z1) / den;
    }
    for (auto& v : s) realAtEnds(v);
    f.s11 = causalFir(s[0], n, taps);
    f.s12 = causalFir(s[1], n, taps, 1);  // the wave needs time from the hole to the input
    f.s21 = causalFir(s[2], n, taps);
    f.s22 = causalFir(s[3], n, taps);
    f.stream = StreamFilter({&f.s11, &f.s12, &f.s21, &f.s22}, 2);
    const Complex z = 1.0 / toneHoleMatrix(hole, radiusAt(b, hole.positionM), kHoleHz, air).c;
    f.mass = z.imag() / (2.0 * kPi * kHoleHz);
    f.resistance = z.real();
    f.areaM2 = kPi * hole.radiusM * hole.radiusM;
    return f;
}

/// The FFT length of `soundOutside` for a filter of `taps` samples.
inline std::size_t outsideLength(std::size_t taps)
{
    std::size_t n = 2;
    while (n < 4 * taps) n *= 2;
    return n;
}

inline std::vector<Complex> outsideSpectrum(const std::vector<double>& radiation)
{
    std::vector<double> x(outsideLength(radiation.size()), 0.0);
    std::copy(radiation.begin(), radiation.end(), x.begin());
    std::vector<Complex> spectrum(x.size() / 2 + 1);
    fft().forward(x, spectrum);
    return spectrum;
}

}  // namespace lumi::core_models::woodwind::filters
