/**
 * @file PipeTone.cpp
 * @brief Measuring a held tone of a wind instrument with a tube (see the header)
 */
#include "InstrumentMeasure/PipeTone.hpp"

#include "InstrumentMeasure/BuildingBlocks.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace lumi::measure
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr int kRate = kPipeToneRate;
constexpr double kWindowS = 0.15;
constexpr double kInRegisterCent = 120.0;
constexpr double kSilentDb = -200.0;

/// |K-weighting|² (ITU-R BS.1770, the two filters at 48 kHz).
double kWeight(double hz)
{
    const std::complex<double> z = std::polar(1.0, -2.0 * kPi * hz / 48000.0);
    const std::complex<double> a =
        (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z * z) / (1.0 - 1.69065929318241 * z + 0.73248077421585 * z * z);
    const std::complex<double> b = (1.0 - 2.0 * z + z * z) / (1.0 - 1.99004745483398 * z + 0.99007225036621 * z * z);
    return std::norm(a * b);
}

/// The period of the end of `x` as a frequency between `low` and `high`: the shortest one nearly as periodic as the best; 0 = none.
double fundamentalAtEnd(const std::vector<float>& x, double low, double high, double periodic)
{
    const auto longest = static_cast<std::size_t>(kRate / low) + 2, w = static_cast<std::size_t>(0.1 * kRate);
    const auto shortest = std::max<std::size_t>(2, static_cast<std::size_t>(kRate / high));
    if (x.size() < w + longest) return 0.0;
    const float* p = x.data() + (x.size() - w - longest);
    double mean = 0.0;
    for (std::size_t i = 0; i < w + longest; ++i) mean += p[i] / static_cast<double>(w + longest);
    double e0 = 0.0;
    for (std::size_t i = 0; i < w; ++i) e0 += (p[i] - mean) * (p[i] - mean);
    std::vector<double> c(longest, 0.0);
    double e = 0.0;
    for (std::size_t i = 0; i < w; ++i) e += (p[i + shortest] - mean) * (p[i + shortest] - mean);
    for (std::size_t lag = shortest; lag < longest; ++lag)
    {
        double xy = 0.0;
        for (std::size_t i = 0; i < w; ++i) xy += (p[i] - mean) * (p[i + lag] - mean);
        c[lag] = e0 > 0.0 && e > 0.0 ? xy / std::sqrt(e0 * e) : 0.0;
        e += (p[lag + w] - mean) * (p[lag + w] - mean) - (p[lag] - mean) * (p[lag] - mean);
    }
    const double best = *std::max_element(c.begin(), c.end());
    if (best < periodic) return 0.0;
    for (std::size_t lag = shortest + 1; lag + 1 < longest; ++lag)
        if (c[lag] > 0.92 * best && c[lag] >= c[lag - 1] && c[lag] >= c[lag + 1])
        {
            const double bend = c[lag - 1] - 2.0 * c[lag] + c[lag + 1];
            return kRate / (static_cast<double>(lag) + (bend < 0.0 ? 0.5 * (c[lag - 1] - c[lag + 1]) / bend : 0.0));
        }
    return 0.0;
}

/// The end of `x` under a Hann window at `hz`; the phase refers to the start of the window.
template <typename T>
std::complex<double> partialAt(const std::vector<T>& x, std::size_t from, const std::vector<double>& window, double hz)
{
    const std::complex<double> step = std::polar(1.0, -2.0 * kPi * hz / kRate);
    std::complex<double> r = 1.0, sum = 0.0;
    for (std::size_t i = 0; i < window.size(); ++i, r *= step) sum += static_cast<double>(x[from + i]) * window[i] * r;
    return sum;
}

const std::vector<double>& hann()
{
    static const std::vector<double> w = [] {
        std::vector<double> v(static_cast<std::size_t>(kWindowS * kRate));
        for (std::size_t i = 0; i < v.size(); ++i) v[i] = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(v.size()));
        return v;
    }();
    return w;
}

}  // namespace

PipeTone pipeToneAtEnd(const std::vector<float>& tone, const std::vector<double>& within, double keyHertz, double& hz, double periodic)
{
    PipeTone o;
    hz = 0.0;
    const std::vector<double>& w = hann();
    if (tone.size() < 2 * w.size()) return o;
    hz = fundamentalAtEnd(tone, 0.45 * keyHertz, std::min(6.0 * keyHertz, 9000.0), periodic);
    if (hz <= 0.0) return o;
    const std::size_t from = tone.size() - w.size();
    // finer: the phase of the strongest partials half a window earlier
    {
        double weight = 0.0, sum = 0.0;
        const std::size_t half = w.size() / 2;
        for (int h = 1; h <= 6 && h * hz < 15000.0; ++h)
        {
            const std::complex<double> late = partialAt(tone, from, w, h * hz), early = partialAt(tone, from - half, w, h * hz);
            const double turn = std::remainder(std::arg(late) - std::arg(early) - 2.0 * kPi * std::remainder(h * hz * static_cast<double>(half) / kRate, 1.0), 2.0 * kPi);
            const double part = std::norm(late);
            weight += part, sum += part * turn * kRate / (2.0 * kPi * static_cast<double>(half) * h);
        }
        if (weight > 0.0) hz += std::clamp(sum / weight, -0.01 * hz, 0.01 * hz);
    }
    double window2 = 0.0, whole = 0.0, mean = 0.0;
    for (std::size_t i = 0; i < w.size(); ++i) mean += tone[from + i] / static_cast<double>(w.size());
    for (std::size_t i = 0; i < w.size(); ++i)
    {
        const double x = (tone[from + i] - mean) * w[i];
        whole += x * x, window2 += w[i] * w[i];
    }
    whole /= window2;  // mean power
    double sum = 0.0, weighted = 0.0, moment = 0.0, first = 0.0, strongest = 0.0;
    std::array<double, 10> power{};
    for (int h = 1; h <= 60 && h * hz < 18000.0; ++h)
    {
        const double amplitude = 4.0 * std::abs(partialAt(tone, from, w, h * hz)) / static_cast<double>(w.size()), e = 0.5 * amplitude * amplitude;
        sum += e, weighted += e * kWeight(h * hz), moment += e * h;
        if (h <= 10)
        {
            power[static_cast<std::size_t>(h - 1)] = e;
            const double inside = std::abs(partialAt(within, from, w, h * hz));
            if (h == 1) first = inside;
            strongest = std::max(strongest, inside);
        }
    }
    if (sum <= 0.0) return o;
    o.cent = 1200.0 * std::log2(hz / keyHertz);
    o.inRegister = std::abs(o.cent) < kInRegisterCent && first > 0.2 * strongest;
    o.loudnessDb = std::max(kSilentDb, 10.0 * std::log10(weighted + 1e-30));
    o.centroid = moment / sum;
    for (std::size_t h = 0; h < 10; ++h) o.partialDb[h] = 10.0 * std::log10(power[h] / sum + 1e-12);
    o.betweenDb = 10.0 * std::log10(std::max(0.0, whole - sum) / whole + 1e-9);
    return o;
}

double pipeOnsetMs(const std::vector<float>& x, double hz, double* leadMs)
{
    const auto period = static_cast<std::size_t>(std::ceil(kRate / hz));
    const auto peak = [&](std::size_t from) {
        float most = 0.0f;
        for (std::size_t i = from; i < from + period; ++i) most = std::max(most, std::abs(x[i]));
        return static_cast<double>(most);
    };
    const double held = peak(x.size() - period);
    double first = -1.0;
    for (std::size_t a = 0; a + period <= x.size(); a += std::max<std::size_t>(1, period / 4))
    {
        const double level = peak(a) / held;
        if (first < 0.0 && level > 0.0316)
        {
            first = static_cast<double>(a);
            if (leadMs != nullptr) *leadMs = 1000.0 * first / kRate;
        }
        if (first >= 0.0 && level > 0.708) return 1000.0 * (static_cast<double>(a) - first) / kRate;
    }
    return -1.0;
}

double pipeReleaseS(const std::vector<float>& tone, std::size_t held)
{
    constexpr std::size_t kBlock = kRate / 200;  // 5 ms
    std::vector<double> power;
    for (std::size_t from = 0; from + kBlock <= tone.size(); from += kBlock)
    {
        double e = 0.0;
        for (std::size_t n = from; n < from + kBlock; ++n) e += static_cast<double>(tone[n]) * tone[n];
        power.push_back(e);
    }
    const double loudest = *std::max_element(power.begin(), power.end());
    std::size_t last = held / kBlock;
    for (std::size_t b = last; b < power.size(); ++b)
        if (power[b] > 1e-6 * loudest) last = b + 1;
    return static_cast<double>(last * kBlock) / kRate - static_cast<double>(held) / kRate;
}

PipeSlur pipeSlurOf(const std::vector<float>& tone, const std::vector<double>& within, double firstHz, double secondHz, double seconds, double periodic)
{
    PipeSlur o;
    double hz = 0.0;
    o.second = pipeToneAtEnd(tone, within, secondHz, hz, periodic);
    if (hz <= 0.0) return o;

    constexpr double kNearCent = 35.0, kStepS = 0.005;
    const std::vector<double> x(tone.begin(), tone.end());
    const double low = std::min(firstHz, secondHz), high = std::max(firstHz, secondHz), window = std::max(0.02, 2.5 / low);
    const Pitch q = pitch(x, kPipeToneRate, 0.45 * low, std::min(3.2 * high, 9000.0), window);
    std::size_t last = 0;
    for (std::size_t k = 0; k < q.hz.size(); ++k)
        if (q.hz[k] <= 0.0 || std::abs(1200.0 * std::log2(q.hz[k] / hz)) > kNearCent) last = k + 1;
    if (last < q.hz.size()) o.settledMs = std::max(0.0, 1000.0 * (static_cast<double>(last) * kStepS + 0.5 * window - seconds));

    const auto level = [&](double fromS, double lengthS) {
        const auto from = static_cast<std::size_t>(fromS * kPipeToneRate), n = static_cast<std::size_t>(lengthS * kPipeToneRate);
        double e = 0.0;
        for (std::size_t i = from; i < std::min(from + n, x.size()); ++i) e += x[i] * x[i];
        return 10.0 * std::log10(e / static_cast<double>(n) + 1e-30);
    };
    const double held = std::min(level(seconds - 0.2, 0.1), level(2.0 * seconds - 0.15, 0.1)), part = std::max(0.01, 2.0 / low);
    o.dipDb = 0.0;
    for (double t = seconds - 0.05; t < seconds + 0.15; t += 0.002) o.dipDb = std::min(o.dipDb, level(t, part) - held);
    return o;
}

}  // namespace lumi::measure
