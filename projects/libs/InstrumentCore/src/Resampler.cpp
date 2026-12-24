/**
 * @file Resampler.cpp
 * @brief InstrumentCore: the sample rate conversion (see header)
 */
#include "InstrumentCore/Resampler.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <numbers>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace lumi::core_models
{

namespace
{
constexpr double kPi = std::numbers::pi;
constexpr double kAttenuationDb = 130.0;

/// The factors per phase: `phases` rows of `width` values; the row for phase p belongs to the position p / phases after an
/// input value i and spans the input values i − half + 1 … i + half.
struct Factors
{
    std::size_t phases = 1, width = 0, half = 0;
    std::vector<double> h;
};

/// The modified Bessel function I₀ (series).
double i0(double x)
{
    double s = 1.0, g = 1.0;
    for (int k = 1; k < 200; ++k)
    {
        g *= (x / (2.0 * k)) * (x / (2.0 * k));
        s += g;
        if (g < 1e-18 * s) break;
    }
    return s;
}

std::shared_ptr<const Factors> factorsFor(int fromRate, int toRate)
{
    static std::mutex guard;
    static std::map<std::pair<int, int>, std::shared_ptr<const Factors>> remembered;
    const std::pair<int, int> key{fromRate, toRate};
    {
        const std::lock_guard<std::mutex> l(guard);
        if (const auto it = remembered.find(key); it != remembered.end()) return it->second;
    }
    const double f = 0.5 * std::min(fromRate, toRate);
    const double passband = std::min(20000.0, 0.907 * f);
    const double limit = (passband + f) / fromRate;  // the center in halves of the input rate: 2 f_c / fromRate
    const double widthRad = 2.0 * kPi * (f - passband) / fromRate;
    const double halfValues = 0.5 * (kAttenuationDb - 7.95) / (2.285 * widthRad);
    const double beta = 0.1102 * (kAttenuationDb - 8.7);
    auto k = std::make_shared<Factors>();
    k->phases = static_cast<std::size_t>(toRate / std::gcd(fromRate, toRate));
    k->half = static_cast<std::size_t>(std::ceil(halfValues));
    k->width = 2 * k->half;
    k->h.resize(k->phases * k->width);
    const double norm = i0(beta);
    for (std::size_t p = 0; p < k->phases; ++p)
        for (std::size_t j = 0; j < k->width; ++j)
        {
            // distance of the position from the input value i − half + 1 + j
            const double x = static_cast<double>(p) / static_cast<double>(k->phases) + static_cast<double>(k->half) - 1.0 - static_cast<double>(j);
            const double u = x / halfValues;
            if (std::abs(u) >= 1.0) continue;
            const double arg = kPi * limit * x;
            const double sinc = std::abs(arg) < 1e-12 ? 1.0 : std::sin(arg) / arg;
            k->h[p * k->width + j] = limit * sinc * i0(beta * std::sqrt(1.0 - u * u)) / norm;
        }
    std::shared_ptr<const Factors> done = std::move(k);
    const std::lock_guard<std::mutex> l(guard);
    return remembered.emplace(key, std::move(done)).first->second;
}
}  // namespace

std::size_t resampledFrames(std::size_t frames, int fromRate, int toRate)
{
    if (fromRate <= 0 || toRate <= 0) throw std::invalid_argument("resampler: the rates must be positive");
    return (frames * static_cast<std::size_t>(toRate) + static_cast<std::size_t>(fromRate) - 1) / static_cast<std::size_t>(fromRate);
}

std::vector<float> resample(std::span<const float> tone, int channels, int fromRate, int toRate)
{
    if (channels <= 0 || fromRate <= 0 || toRate <= 0 || tone.size() % static_cast<std::size_t>(channels) != 0)
        throw std::invalid_argument("resampler: rates and channels must be positive and the samples complete");
    if (fromRate == toRate) return {tone.begin(), tone.end()};
    const auto k = static_cast<std::size_t>(channels);
    const std::size_t in = tone.size() / k, out = resampledFrames(in, fromRate, toRate);
    const std::shared_ptr<const Factors> f = factorsFor(fromRate, toRate);
    const auto step = static_cast<std::size_t>(fromRate / std::gcd(fromRate, toRate));
    std::vector<float> o(out * k, 0.0f);
    std::vector<double> sum(k);
    for (std::size_t m = 0; m < out; ++m)
    {
        const std::size_t position = m * step, i = position / f->phases, p = position % f->phases;
        const double* h = f->h.data() + p * f->width;
        // the first input value of the row is i − half + 1
        const std::size_t from = i + 1 >= f->half ? 0 : f->half - 1 - i;
        std::fill(sum.begin(), sum.end(), 0.0);
        for (std::size_t j = from; j < f->width; ++j)
        {
            const std::size_t q = i + 1 + j - f->half;
            if (q >= in) break;
            for (std::size_t c = 0; c < k; ++c) sum[c] += h[j] * static_cast<double>(tone[q * k + c]);
        }
        for (std::size_t c = 0; c < k; ++c) o[m * k + c] = static_cast<float>(sum[c]);
    }
    return o;
}

}  // namespace lumi::core_models
