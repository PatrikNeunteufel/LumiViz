/**
 * @file Fft.cpp
 * @brief InstrumentCore: the FFT with pocketfft and the direct DFT as the check implementation
 */
#include "InstrumentCore/Fft.hpp"

#include <pocketfft_hdronly.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace lumi::core_models
{

namespace
{

/// Up to this length the management of pocketfft (plan from a list behind a lock, views, memory) costs more than the
/// calculation (256 points: 1.9 µs instead of 0.4 µs); a filter in blocks (`common/StreamFir`) calls it for every block.
constexpr std::size_t kShort = 4096;

/// The plan of the last short length of this thread, and its working memory.
struct ShortPlan
{
    std::size_t n = 0;
    std::shared_ptr<pocketfft::detail::pocketfft_r<double>> plan;
    std::vector<double> x;
};

ShortPlan& shortPlan(std::size_t n)
{
    thread_local ShortPlan p;
    if (p.n != n)
    {
        p.plan = pocketfft::detail::get_plan<pocketfft::detail::pocketfft_r<double>>(n);
        p.x.assign(n, 0.0);
        p.n = n;
    }
    return p;
}

/// pocketfft (externals/pocketfft, FF1 a): r2c and c2r in double, one thread (`POCKETFFT_NO_MULTITHREADING`, plus
/// `nthreads` = 1 explicitly as in IC: the same order of calculation on every call, E1 a).
class FftPocket final : public Fft
{
public:
    [[nodiscard]] std::string name() const override { return "pocketfft 4d865cb"; }

    void forward(std::span<const double> time, std::span<std::complex<double>> spectrum) const override
    {
        const std::size_t n = time.size();
        if (spectrum.size() < n / 2 + 1) throw std::invalid_argument("Fft::forward: spectrum too short");
        if (n == 0) return;
        if (n <= kShort)
        {
            // the way of `general_r2c` for one line: the same bits
            ShortPlan& p = shortPlan(n);
            std::copy(time.begin(), time.end(), p.x.begin());
            p.plan->exec(p.x.data(), 1.0, true);
            spectrum[0] = p.x[0];
            std::size_t i = 1, k = 1;
            for (; i + 1 < n; i += 2, ++k) spectrum[k] = {p.x[i], p.x[i + 1]};
            if (i < n) spectrum[k] = p.x[i];
            return;
        }
        pocketfft::r2c<double>({n}, {static_cast<std::ptrdiff_t>(sizeof(double))},
                               {static_cast<std::ptrdiff_t>(sizeof(std::complex<double>))}, 0, pocketfft::FORWARD,
                               time.data(), spectrum.data(), 1.0, 1);
    }

    void backward(std::span<const std::complex<double>> spectrum, std::span<double> time) const override
    {
        const std::size_t n = time.size();
        if (spectrum.size() < n / 2 + 1) throw std::invalid_argument("Fft::backward: spectrum too short");
        if (n == 0) return;
        if (n <= kShort)
        {
            ShortPlan& p = shortPlan(n);
            p.x[0] = spectrum[0].real();
            std::size_t i = 1, k = 1;
            for (; i + 1 < n; i += 2, ++k) p.x[i] = spectrum[k].real(), p.x[i + 1] = spectrum[k].imag();
            if (i < n) p.x[i] = spectrum[k].real();
            p.plan->exec(p.x.data(), 1.0 / static_cast<double>(n), false);
            std::copy(p.x.begin(), p.x.end(), time.begin());
            return;
        }
        pocketfft::c2r<double>({n}, {static_cast<std::ptrdiff_t>(sizeof(std::complex<double>))},
                               {static_cast<std::ptrdiff_t>(sizeof(double))}, 0, pocketfft::BACKWARD, spectrum.data(),
                               time.data(), 1.0 / static_cast<double>(n), 1);
    }
};

/// The DFT by definition — O(n²), only as the reference for the tests (from IC `gemeinsam/Fft.cpp`).
class DirectDft final : public Fft
{
public:
    [[nodiscard]] std::string name() const override { return "direct"; }

    void forward(std::span<const double> time, std::span<std::complex<double>> spectrum) const override
    {
        const std::size_t n = time.size();
        if (spectrum.size() < n / 2 + 1) throw std::invalid_argument("Fft::forward: spectrum too short");
        for (std::size_t k = 0; k <= n / 2 && n > 0; ++k)
        {
            std::complex<double> sum(0.0, 0.0);
            for (std::size_t t = 0; t < n; ++t)
            {
                const double w = -2.0 * std::numbers::pi * static_cast<double>((k * t) % n) / static_cast<double>(n);
                sum += time[t] * std::complex<double>(std::cos(w), std::sin(w));
            }
            spectrum[k] = sum;
        }
    }

    void backward(std::span<const std::complex<double>> spectrum, std::span<double> time) const override
    {
        const std::size_t n = time.size();
        if (spectrum.size() < n / 2 + 1) throw std::invalid_argument("Fft::backward: spectrum too short");
        for (std::size_t t = 0; t < n; ++t)
        {
            double sum = 0.0;
            for (std::size_t k = 0; k < n; ++k)
            {
                // the full spectrum from the half (Hermitian)
                const std::complex<double> x = k <= n / 2 ? spectrum[k] : std::conj(spectrum[n - k]);
                const double w = 2.0 * std::numbers::pi * static_cast<double>((k * t) % n) / static_cast<double>(n);
                sum += (x * std::complex<double>(std::cos(w), std::sin(w))).real();
            }
            time[t] = sum / static_cast<double>(n);
        }
    }
};

}  // namespace

std::vector<std::unique_ptr<Fft>> fftImplementations()
{
    std::vector<std::unique_ptr<Fft>> all;
    all.push_back(std::make_unique<FftPocket>());
    return all;
}

const Fft& fft()
{
    static const FftPocket defaultValue;
    return defaultValue;
}

std::unique_ptr<Fft> directDft()
{
    return std::make_unique<DirectDft>();
}

std::size_t powerOfTwoFrom(std::size_t n)
{
    std::size_t p = 1;
    while (p < n) p <<= 1;
    return p;
}

std::vector<double> convolve(const Fft& implementation, std::span<const double> a, std::span<const double> b)
{
    if (a.empty() || b.empty()) return {};
    const std::size_t length = a.size() + b.size() - 1;
    const std::size_t n = powerOfTwoFrom(length);
    std::vector<double> x(n, 0.0), y(n, 0.0);
    std::copy(a.begin(), a.end(), x.begin());
    std::copy(b.begin(), b.end(), y.begin());
    std::vector<std::complex<double>> fx(n / 2 + 1), fy(n / 2 + 1);
    implementation.forward(x, fx);
    implementation.forward(y, fy);
    for (std::size_t k = 0; k < fx.size(); ++k) fx[k] *= fy[k];
    implementation.backward(fx, x);
    x.resize(length);
    return x;
}

}  // namespace lumi::core_models
