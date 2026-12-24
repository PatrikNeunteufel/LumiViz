/**
 * @file Response.hpp
 * @brief The response of the soundboard: sound pressure at the listening point per force at the bridge point, from the
 *        modes (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S149: AW1 a, FT1 a, PG1 a;
 *        stage 31c-7)
 *
 * Per mode n (normalized with respect to M) the modal coordinate q_n is the response of a single-mass
 * oscillator to φ_n(A)·F, and the pressure at the listening point p = Σ q̈_n G_n (`Evaluation.hpp`). In the spectrum:
 *
 *     H(ω) = Σ_n φ_n(A) G_n · (−ω²) / (ω_n² − ω² + j η_n ω_n ω)      in Pa/N
 *
 * Per AW1 a the response is formed directly in the spectrum, at the frequency points of the FFT with
 * which it is convolved afterwards (`responseSpectrum`). The inverse transform into a time series gives the
 * coefficients of the filter per sample: IDFT(H(ω_k)) = T · h(kT).
 *
 * Pure C++ without Qt and without any third-party library.
 */
#pragma once

#include "InstrumentBody/Evaluation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <vector>

namespace lumi::body
{

/// H at `frequencyHz` for a force at the bridge point `bridgePoint` and the pressure at the listening point
/// `listeningPoint`, Pa/N.
[[nodiscard]] inline std::complex<double> response(const std::vector<ModeInBody>& modes, std::size_t bridgePoint,
                                                  std::size_t listeningPoint, double frequencyHz)
{
    const double w = 2.0 * std::numbers::pi * frequencyHz;
    std::complex<double> sum{0.0, 0.0};
    for (const ModeInBody& m : modes)
    {
        if (bridgePoint >= m.atBridgePoint.size() || listeningPoint >= m.radiation.size()) continue;
        const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
        sum += m.verticalAt(bridgePoint) * m.radiation[listeningPoint] * (-w * w) /
                 std::complex<double>(wn * wn - w * w, m.lossFactor * wn * w);
    }
    return sum;
}

/// H at the n/2 + 1 frequency points of an FFT of length n at the sample rate `rate` (f_k = k·rate/n),
/// in Pa/N, every mode at every point — the reference for `responseSpectrum` (AW1 a; since AW3-1 a only
/// in tests and for comparison).
[[nodiscard]] inline std::vector<std::complex<double>> responseSpectrumExact(const std::vector<ModeInBody>& modes,
                                                                            std::size_t bridgePoint, std::size_t listeningPoint,
                                                                            double rate, std::size_t n)
{
    // real and imaginary part separate and the division by hand: a·(−ω²)/(d_r + j d_i)
    // = −ω²/(d_r² + d_i²) · a·(d_r − j d_i) — this way the inner loop can be vectorized
    // (dividing two std::complex checks for infinity and NaN)
    const std::size_t bins = n / 2 + 1;
    std::vector<double> w(bins), w2(bins), re(bins, 0.0), im(bins, 0.0);
    const double dw = 2.0 * std::numbers::pi * rate / static_cast<double>(n);
    for (std::size_t k = 0; k < bins; ++k)
    {
        w[k] = dw * static_cast<double>(k);
        w2[k] = w[k] * w[k];
    }
    for (const ModeInBody& m : modes)
    {
        if (bridgePoint >= m.atBridgePoint.size() || listeningPoint >= m.radiation.size()) continue;
        const std::complex<double> a = m.verticalAt(bridgePoint) * m.radiation[listeningPoint];
        const double ar = a.real(), ai = a.imag();
        const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
        const double wn2 = wn * wn;
        const double damping = m.lossFactor * wn;
        for (std::size_t k = 1; k < bins; ++k)  // at 0 Hz H = 0
        {
            const double dr = wn2 - w2[k];
            const double di = damping * w[k];
            const double t = -w2[k] / (dr * dr + di * di);
            re[k] += t * (ar * dr + ai * di);
            im[k] += t * (ai * dr - ar * di);
        }
    }
    std::vector<std::complex<double>> h(bins);
    for (std::size_t k = 0; k < bins; ++k) h[k] = {re[k], im[k]};
    return h;
}

/// The tuning parameters of `responseSpectrum` (AW3-1 a), in frequency points of the FFT or in grid steps.
struct GridResponse
{
    int step = 64;       ///< distance of the grid points in frequency points
    double narrowFrom = 16.0; ///< narrow = half-power bandwidth η·f below this many grid steps: the core exact
    int core = 32;          ///< half width of the exact core: this many grid steps plus two half-power bandwidths
    int transition = 16;     ///< over this many grid steps the weight goes from 1 to 0 (cosine)
};

/// H like `responseSpectrumExact`, fast (AW3-1 a, S151): the sum of the modes on a grid of one point per
/// `step` frequency points, interpolated cubically in between (Lagrange, four nodes). A resonance
/// that is too narrow for the grid is split with a smooth weight w: w·H exactly at the fine
/// points of its core, (1 − w)·H onto the grid — there it is smooth. Wide resonances (the high modes)
/// go onto the grid entirely. Checked against the exact calculation (`test_LoopKoerperKlang`).
[[nodiscard]] inline std::vector<std::complex<double>> responseSpectrum(const std::vector<ModeInBody>& modes,
                                                                       std::size_t bridgePoint, std::size_t listeningPoint,
                                                                       double rate, std::size_t n,
                                                                       const GridResponse& r = {})
{
    const std::size_t bins = n / 2 + 1;
    const double dw = 2.0 * std::numbers::pi * rate / static_cast<double>(n);
    const auto s = static_cast<std::size_t>(std::max(1, r.step));
    // grid points c = −1 … C at k = c·s; slot c + 1 — one point before 0 and two after the last one for the interpolation
    const std::size_t slotList = (bins - 1) / s + 4;
    std::vector<double> rr(slotList, 0.0), ri(slotList, 0.0), fr(bins, 0.0), fi(bins, 0.0);
    std::vector<double> wc(slotList), wc2(slotList);
    for (std::size_t p = 0; p < slotList; ++p)
    {
        wc[p] = dw * static_cast<double>(static_cast<std::ptrdiff_t>(p * s) - static_cast<std::ptrdiff_t>(s));
        wc2[p] = wc[p] * wc[p];
    }
    const double coreS = static_cast<double>(r.core) * static_cast<double>(s);
    const double transitionS = std::max(1.0, static_cast<double>(r.transition) * static_cast<double>(s));
    // the weight of the core at distance d (frequency points) from the resonance
    const auto weight = [&](double d, double inner) {
        if (d <= inner) return 1.0;
        if (d >= inner + transitionS) return 0.0;
        return 0.5 * (1.0 + std::cos(std::numbers::pi * (d - inner) / transitionS));
    };
    for (const ModeInBody& m : modes)
    {
        if (bridgePoint >= m.atBridgePoint.size() || listeningPoint >= m.radiation.size()) continue;
        const std::complex<double> a = m.verticalAt(bridgePoint) * m.radiation[listeningPoint];
        const double ar = a.real(), ai = a.imag();
        const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
        const double wn2 = wn * wn;
        const double damping = m.lossFactor * wn;
        const double width = damping / dw;  // half-power bandwidth in frequency points
        const double kn = wn / dw;
        // H of one mode at ω (the same calculation as in `responseSpectrumExact`)
        const auto contribution = [&](double w, double w2, double& re, double& im) {
            const double dr = wn2 - w2;
            const double di = damping * w;
            const double t = -w2 / (dr * dr + di * di);
            re = t * (ar * dr + ai * di);
            im = t * (ai * dr - ar * di);
        };
        double re = 0.0, im = 0.0;
        if (width >= r.narrowFrom * static_cast<double>(s))
        {
            for (std::size_t p = 0; p < slotList; ++p)
            {
                contribution(wc[p], wc2[p], re, im);
                rr[p] += re;
                ri[p] += im;
            }
            continue;
        }
        // narrow: the core exact, the rest onto the grid
        const double inner = coreS + 2.0 * width;
        for (std::size_t p = 0; p < slotList; ++p)
        {
            const double g = 1.0 - weight(std::abs(wc[p] / dw - kn), inner);
            if (g == 0.0) continue;
            contribution(wc[p], wc2[p], re, im);
            rr[p] += g * re;
            ri[p] += g * im;
        }
        const double outerEdge = inner + transitionS;
        const auto from = static_cast<std::size_t>(std::max(1.0, std::ceil(kn - outerEdge)));
        const auto to = static_cast<std::size_t>(std::min(static_cast<double>(bins - 1), std::floor(kn + outerEdge)));
        for (std::size_t k = from; k <= to && k < bins; ++k)
        {
            const double w = dw * static_cast<double>(k);
            const double g = weight(std::abs(static_cast<double>(k) - kn), inner);
            if (g == 0.0) continue;
            contribution(w, w * w, re, im);
            fr[k] += g * re;
            fi[k] += g * im;
        }
    }
    // interpolate: k = c·s + j, nodes c − 1 … c + 2 (slots c … c + 3), weights computed once per j
    std::vector<std::array<double, 4>> lagrange(s);
    for (std::size_t j = 0; j < s; ++j)
    {
        const double t = static_cast<double>(j) / static_cast<double>(s);
        lagrange[j] = {-t * (t - 1.0) * (t - 2.0) / 6.0, (t + 1.0) * (t - 1.0) * (t - 2.0) / 2.0,
                       -(t + 1.0) * t * (t - 2.0) / 2.0, (t + 1.0) * t * (t - 1.0) / 6.0};
    }
    std::vector<std::complex<double>> h(bins);
    for (std::size_t k = 1; k < bins; ++k)  // at 0 Hz H = 0
    {
        const std::size_t c = k / s;
        const std::array<double, 4>& l = lagrange[k % s];
        double re = fr[k], im = fi[k];
        for (std::size_t q = 0; q < 4; ++q)
        {
            re += l[q] * rr[c + q];
            im += l[q] * ri[c + q];
        }
        h[k] = {re, im};
    }
    return h;
}

/// How long the response sounds: until the slowest mode has fallen by 60 dB (amplitude
/// e^(−η ω_n t / 2)) — without an upper limit (AW2 a, S151: the 8 s from AW1 a cut off a soundboard made of
/// glass, and whatever reached past the period of the FFT folded back onto the start). An FFT of
/// at least this length lets only remains below −60 dB fold back.
[[nodiscard]] inline double responseLengthS(const std::vector<ModeInBody>& modes)
{
    double longest = 0.0;
    for (const ModeInBody& m : modes)
    {
        const double sigma = 0.5 * m.lossFactor * 2.0 * std::numbers::pi * m.frequencyHz;
        if (sigma > 0.0) longest = std::max(longest, std::log(1000.0) / sigma);
    }
    return longest;
}

}  // namespace lumi::body
