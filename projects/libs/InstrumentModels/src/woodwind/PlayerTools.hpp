/**
 * @file PlayerTools.hpp
 * @brief What the players of the cores `reedPipe` and `jetPipe` share: the grid of their motions, the way from the time of the calculation to the
 *        output, the slow fluctuation; internal to the library (from `ReedPipe.cpp`, 38-7c)
 */
#pragma once

#include "InstrumentModels/common/DotProduct.hpp"
#include "InstrumentModels/common/Fluctuation.hpp"
#include "InstrumentModels/woodwind/Pipe.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <numbers>
#include <utility>
#include <vector>

namespace lumi::core_models::woodwind::player
{

inline constexpr std::size_t kGridStep = kPipeRate / 1000;  ///< the player moves once per millisecond, linear in between
inline constexpr double kDriftSmoothHz = 10.0;              ///< see `Drift`

inline double geometric(double a, double b, double x) { return a * std::pow(b / a, x); }

/// Reads a signal of the calculation at places between its samples, band-limited for the rate of the output: windowed sinc (Kaiser, 100 dB),
/// passband up to 20 kHz as in the `Resampler`. `semitones`: the note runs up to this much faster than the calculation.
class Reader
{
public:
    [[nodiscard]] static std::shared_ptr<const Reader> at(int rate, int semitones)
    {
        static std::mutex guard;
        static std::map<std::pair<int, int>, std::shared_ptr<const Reader>> known;
        const std::lock_guard<std::mutex> lock(guard);
        std::shared_ptr<const Reader>& r = known[{rate, semitones}];
        if (r == nullptr) r = std::shared_ptr<const Reader>(new Reader(rate, semitones));
        return r;
    }
    /// Values on either side of a place.
    [[nodiscard]] std::size_t half() const { return m_half; }
    /// `x` needs `half()` values on either side of `place`.
    [[nodiscard]] double read(const std::vector<double>& x, double place) const
    {
        const double whole = std::floor(place), phase = (place - whole) * kPhases;
        const auto p = static_cast<std::size_t>(phase);
        const double part = phase - static_cast<double>(p);
        const double *h = m_h.data() + p * 2 * m_half, *from = x.data() + (static_cast<std::size_t>(whole) + 1 - m_half);
        const double a = dotProduct(h, from, 2 * m_half), b = dotProduct(h + 2 * m_half, from, 2 * m_half);
        return a + part * (b - a);
    }

private:
    static constexpr std::size_t kPhases = 512;
    static constexpr double kAttenuationDb = 100.0;

    Reader(int rate, int semitones)
    {
        const double slower = std::exp2(-semitones / 12.0), top = 0.5 * std::min(rate, kPipeRate) * slower;
        const double pass = std::min(20000.0 * slower, 0.907 * top), centre = (pass + top) / kPipeRate;
        const double width = 0.5 * (kAttenuationDb - 7.95) / (2.285 * 2.0 * std::numbers::pi * (top - pass) / kPipeRate), beta = 0.1102 * (kAttenuationDb - 8.7);
        m_half = static_cast<std::size_t>(std::ceil(width));
        m_h.resize((kPhases + 1) * 2 * m_half);
        for (std::size_t p = 0; p <= kPhases; ++p)
        {
            double* h = m_h.data() + p * 2 * m_half;
            double sum = 0.0;
            for (std::size_t j = 0; j < 2 * m_half; ++j)
            {
                const double x = static_cast<double>(p) / kPhases + static_cast<double>(m_half) - 1.0 - static_cast<double>(j), u = x / width;
                if (std::abs(u) >= 1.0) continue;
                const double arg = std::numbers::pi * centre * x;
                sum += h[j] = (std::abs(arg) < 1e-12 ? 1.0 : std::sin(arg) / arg) * bessel(beta * std::sqrt(1.0 - u * u));
            }
            for (std::size_t j = 0; j < 2 * m_half; ++j) h[j] /= sum;
        }
    }
    [[nodiscard]] static double bessel(double x)
    {
        double s = 1.0, g = 1.0;
        for (int k = 1; g > 1e-18 * s; ++k) s += g *= (x / (2.0 * k)) * (x / (2.0 * k));
        return s;
    }

    std::size_t m_half = 0;
    std::vector<double> m_h;  // per phase 2·half values
};

/// The slow fluctuation of the player, one step per point of the grid: the processes of `Fluctuation` behind a low-pass of first order, variance 1.
class Drift
{
public:
    Drift(std::uint32_t seed, double cornerHz) : m_random(seed), m_raw(m_random)
    {
        const double c = share(cornerHz), rest = std::sqrt(c - c * c);
        m_y1 = c * m_raw.first() + rest * m_random.normal();
        m_y2 = c * m_raw.second() + rest * m_random.normal();
        m_scale = 1.0 / std::sqrt(c);
    }
    void step(double cornerHz)
    {
        static const double part = 1.0 - std::exp(-2.0 * std::numbers::pi * kDriftSmoothHz * 1e-3);
        for (int i = 0; i < kFluctuationInterval; ++i) m_raw.step(m_random, 1e-3 / kFluctuationInterval, cornerHz);  // one exact step of the processes
        m_y1 += part * (m_raw.first() - m_y1);
        m_y2 += part * (m_raw.second() - m_y2);
        m_scale = 1.0 / std::sqrt(share(cornerHz));
    }
    [[nodiscard]] double pitch() const { return m_scale * m_y1; }
    [[nodiscard]] double strength() const { return m_scale * m_y2; }

private:
    /// The variance that is left behind the low-pass, and the covariance with its input.
    static double share(double cornerHz) { return kDriftSmoothHz / (kDriftSmoothHz + cornerHz); }
    RandomSequence m_random;
    Fluctuation m_raw;
    double m_y1 = 0.0, m_y2 = 0.0, m_scale = 1.0;
};

/// The time of the calculation in samples at every point of the grid of the note; in between the speed runs linearly.
class Clock
{
public:
    /// `start`: samples of the calculation before the note.
    Clock(std::vector<double> speeds, double start) : m_speed(std::move(speeds)), m_at(m_speed.size(), start)
    {
        for (std::size_t g = 1; g < m_at.size(); ++g) m_at[g] = m_at[g - 1] + 0.5 * kGridStep * (m_speed[g - 1] + m_speed[g]);
    }
    /// What the `Reader` needs: up to a quarter tone faster folds nothing back below 23 kHz.
    [[nodiscard]] int semitones() const { return std::max(0, static_cast<int>(std::ceil(12.0 * std::log2(*std::max_element(m_speed.begin(), m_speed.end())) - 0.5))); }
    [[nodiscard]] double at(std::size_t g) const { return m_at[g]; }
    [[nodiscard]] double end() const { return m_at.back(); }
    /// The time of the note in milliseconds at a sample, asked for in ascending order; before the note and after the grid at the speed of the calculation.
    [[nodiscard]] double timeAt(std::size_t sample)
    {
        const double x = static_cast<double>(sample);
        if (x <= m_at.front()) return (x - m_at.front()) / kGridStep;
        while (m_now + 1 < m_at.size() && m_at[m_now + 1] <= x) ++m_now;
        const double left = (x - m_at[m_now]) / kGridStep;
        if (m_now + 1 == m_at.size()) return static_cast<double>(m_now) + left;
        const double v = m_speed[m_now], rise = m_speed[m_now + 1] - v;
        return static_cast<double>(m_now) + 2.0 * left / (v + std::sqrt(v * v + 2.0 * rise * left));
    }

private:
    std::vector<double> m_speed, m_at;
    std::size_t m_now = 0;
};

/// 0 before a motion of `lengthS` that begins at `fromS`, 1 behind it, smooth in between.
inline double moved(double t, double fromS, double lengthS)
{
    if (t <= fromS) return 0.0;
    return t >= fromS + lengthS ? 1.0 : 0.5 - 0.5 * std::cos(std::numbers::pi * (t - fromS) / lengthS);
}

}  // namespace lumi::core_models::woodwind::player
