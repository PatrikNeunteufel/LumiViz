/**
 * @file Slur.cpp
 * @brief The transition between two slurred notes (see `Slur.hpp`)
 */
#include "InstrumentMeasure/Slur.hpp"

#include "InstrumentCore/Fft.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>

namespace lumi::measure
{

namespace
{

/// The sustained tones: from 0.3 s to 0.02 s before a position (level); for the pitch up to 0.03 s before it.
constexpr double kSustainedToneS = 0.3, kMarginLevelS = 0.02, kMarginToneS = 0.03;
constexpr double kOnCent = 25.0;

double cent(double a, double b) { return a > 0.0 && b > 0.0 ? 1200.0 * std::log2(a / b) : 1e9; }

double median(std::vector<double> v)
{
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const std::size_t m = v.size() / 2;
    return v.size() % 2 == 1 ? v[m] : 0.5 * (v[m - 1] + v[m]);
}

/// A series over time.
struct Series
{
    std::vector<double> t, value;
};

std::size_t position(double s, int rate, std::size_t end) { return std::min(end, static_cast<std::size_t>(std::max(0.0, s * rate))); }

double levelDb(const std::vector<double>& x, int rate, double fromS, double toS)
{
    const std::size_t a = position(fromS, rate, x.size()), b = position(toS, rate, x.size());
    double e = 0.0;
    for (std::size_t i = a; i < b; ++i) e += x[i] * x[i];
    return 10.0 * std::log10(e / static_cast<double>(std::max<std::size_t>(1, b - a)) + 1e-30);
}

/// Moving RMS (dB) over `windowS`, step 1 ms.
Series envelope(const std::vector<double>& x, int rate, double windowS)
{
    const std::size_t half = std::max<std::size_t>(8, static_cast<std::size_t>(windowS * rate)) / 2;
    std::vector<double> sum(x.size() + 1, 0.0);
    for (std::size_t i = 0; i < x.size(); ++i) sum[i + 1] = sum[i] + x[i] * x[i];
    Series r;
    const std::size_t step = std::max<std::size_t>(1, static_cast<std::size_t>(rate) / 1000);
    for (std::size_t m = half; m + half < x.size(); m += step)
    {
        r.t.push_back(static_cast<double>(m) / rate);
        r.value.push_back(10.0 * std::log10((sum[m + half] - sum[m - half]) / static_cast<double>(2 * half) + 1e-30));
    }
    return r;
}

/// The pitch from `abS` on (see header), 0 = no tone.
Series pitchShort(const std::vector<double>& x, int rate, double fmin, double fmax, double fromS)
{
    const auto w = static_cast<std::size_t>(4.0 * rate / fmin);
    const auto lagMin = std::max<std::size_t>(1, static_cast<std::size_t>(rate / fmax));
    const std::size_t lagMax = static_cast<std::size_t>(rate / fmin) + 2;
    const std::size_t step = std::max<std::size_t>(1, static_cast<std::size_t>(rate) / 500);
    const std::size_t n = core_models::powerOfTwoFrom(2 * w);
    Series r;
    std::vector<double> s(n), c(lagMax + 2);
    std::vector<std::complex<double>> f(n / 2 + 1);
    const double center = 0.5 * static_cast<double>(w);
    for (std::size_t a = 0; a + w < x.size(); a += step)
    {
        const double t = (static_cast<double>(a) + center) / rate;
        if (t < fromS) continue;
        double mean = 0.0;
        for (std::size_t i = 0; i < w; ++i) mean += x[a + i];
        mean /= static_cast<double>(w);
        double energy = 0.0;
        for (std::size_t i = 0; i < w; ++i)
        {
            s[i] = x[a + i] - mean;
            energy += s[i] * s[i];
        }
        r.t.push_back(t);
        r.value.push_back(0.0);
        if (energy <= 1e-20) continue;
        std::fill(s.begin() + static_cast<std::ptrdiff_t>(w), s.end(), 0.0);
        core_models::fft().forward(s, f);
        for (std::complex<double>& z : f) z = std::norm(z);
        core_models::fft().backward(f, s);
        // normalized to the overlap
        const double r0 = s[0];
        for (std::size_t k = 0; k < c.size(); ++k) c[k] = s[k] / std::max(r0 * static_cast<double>(w - k) / static_cast<double>(w), 1e-30);
        const auto isPeak = [&](std::size_t k) { return c[k] > c[k - 1] && c[k] >= c[k + 1]; };
        double highest = 0.0;
        for (std::size_t k = lagMin; k < lagMax; ++k)
            if (isPeak(k)) highest = std::max(highest, c[k]);
        if (highest < 0.5) continue;
        for (std::size_t k = lagMin; k < lagMax; ++k)
            if (isPeak(k) && c[k] >= 0.8 * highest)
            {
                const double denominator = c[k - 1] - 2.0 * c[k] + c[k + 1];
                const double d = denominator != 0.0 ? 0.5 * (c[k - 1] - c[k + 1]) / denominator : 0.0;
                r.value.back() = rate / (static_cast<double>(k) + d);
                break;
            }
    }
    return r;
}

Series pitchTo(const std::vector<double>& cup, int rate, double f1, double f2, double fromS)
{
    return pitchShort(cup, rate, 0.45 * std::min(f1, f2), 2.6 * std::max(f1, f2), fromS);
}

/// The median of the pitch in [fromS, toS]; 0 if less than half of the frames have a tone.
double toneIn(const Series& h, double fromS, double toS)
{
    std::vector<double> v;
    std::size_t frame = 0;
    for (std::size_t i = 0; i < h.t.size(); ++i)
        if (h.t[i] >= fromS && h.t[i] <= toS)
        {
            ++frame;
            if (h.value[i] > 0.0) v.push_back(h.value[i]);
        }
    return 2 * v.size() > frame ? median(std::move(v)) : 0.0;
}

double largestMagnitude(const std::vector<double>& x, int rate, double fromS, double toS)
{
    double g = 1e-30;
    for (std::size_t i = position(fromS, rate, x.size()); i < position(toS, rate, x.size()); ++i) g = std::max(g, std::abs(x[i]));
    return g;
}

double largestStep(const std::vector<double>& x, int rate, double fromS, double toS)
{
    double g = 1e-30;
    for (std::size_t i = position(fromS, rate, x.size()) + 1; i < position(toS, rate, x.size()); ++i) g = std::max(g, std::abs(x[i] - x[i - 1]));
    return g;
}

}  // namespace

SlurMeasure measureSlur(const std::vector<double>& soundPressure, const std::vector<double>& cup, int rate, double changeS, double f1, double f2)
{
    SlurMeasure r;
    if (rate <= 0 || f1 <= 0.0 || f2 <= 0.0 || cup.size() != soundPressure.size()) return r;
    const double duration = static_cast<double>(soundPressure.size()) / rate, from = changeS;
    if (from < 0.35 || duration - from < 0.35) return r;
    r.level1Db = levelDb(soundPressure, rate, from - kSustainedToneS, from - kMarginLevelS);
    r.level2Db = levelDb(soundPressure, rate, duration - kSustainedToneS, duration - kMarginLevelS);
    const double reference = std::min(r.level1Db, r.level2Db);
    const Series h = envelope(soundPressure, rate, std::max(0.010, 2.0 / std::min(f1, f2)));
    r.dipDb = 1e9;
    for (std::size_t i = 0; i < h.t.size(); ++i)
    {
        if (h.t[i] > duration - 0.05) break;
        if (h.t[i] >= from - 0.05 && h.t[i] <= from + 1.2)
        {
            const double rel = h.value[i] - reference;
            r.dipDb = std::min(r.dipDb, rel);
            if (rel < -10.0) r.below10Ms += 1.0;
            if (rel < -20.0) r.below20Ms += 1.0;
        }
        if (h.t[i] >= from && std::abs(h.value[i] - r.level2Db) > 3.0) r.settledMs = (h.t[i] - from) * 1e3;
    }
    const double quiet = kSustainedToneS - 0.06;  // the sustained tones without the 60 ms before the change
    r.peakDb = 20.0 * std::log10(largestMagnitude(soundPressure, rate, from, from + 0.06) /
                                   std::max(largestMagnitude(soundPressure, rate, from - kSustainedToneS, from - kMarginLevelS),
                                            largestMagnitude(soundPressure, rate, duration - kSustainedToneS, duration - kMarginLevelS)));
    r.jumpDb = 20.0 * std::log10(largestStep(soundPressure, rate, from - 0.05, from + 0.1) /
                                   std::max(largestStep(soundPressure, rate, from - kSustainedToneS, from - kSustainedToneS + quiet),
                                            largestStep(soundPressure, rate, duration - kSustainedToneS, duration - kMarginLevelS)));
    const Series tone = pitchTo(cup, rate, f1, f2, from - kSustainedToneS);
    r.hz1 = toneIn(tone, from - kSustainedToneS, from - kMarginToneS);
    r.hz2 = toneIn(tone, duration - kSustainedToneS, duration - kMarginToneS);
    if (r.hz2 <= 0.0) return r;
    r.onMs = 0.0;
    if (std::abs(cent(r.hz2, r.hz1)) <= kOnCent) return r;
    for (std::size_t i = 0; i < tone.t.size() && tone.t[i] <= duration - kMarginToneS; ++i)
        if (tone.t[i] >= from - 0.15 && std::abs(cent(tone.value[i], r.hz2)) > kOnCent)
            r.onMs = std::max(0.0, (tone.t[std::min(i + 1, tone.t.size() - 1)] - from) * 1e3);
    return r;
}

EndTone measureEnd(const std::vector<double>& soundPressure, const std::vector<double>& cup, int rate, double f1, double f2)
{
    EndTone r;
    const double duration = rate > 0 ? static_cast<double>(soundPressure.size()) / rate : 0.0;
    if (duration < 0.35 || f1 <= 0.0 || f2 <= 0.0 || cup.size() != soundPressure.size()) return r;
    r.levelDb = levelDb(soundPressure, rate, duration - kSustainedToneS, duration - kMarginLevelS);
    r.hz = toneIn(pitchTo(cup, rate, f1, f2, duration - kSustainedToneS), duration - kSustainedToneS, duration - kMarginToneS);
    return r;
}

}  // namespace lumi::measure
