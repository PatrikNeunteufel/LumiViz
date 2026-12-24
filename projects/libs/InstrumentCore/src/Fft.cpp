/**
 * @file Fft.cpp
 * @brief InstrumentCore: the FFT with pocketfft and the direct DFT as the check implementation
 */
#include "InstrumentCore/Fft.hpp"

#include <pocketfft_hdronly.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace lumi::core_models
{

namespace
{

/// pocketfft (externals/pocketfft, FF1 a): r2c and c2r in double, one thread (`POCKETFFT_NO_MULTITHREADING`, plus
/// `nthreads` = 1 explicitly as in IC: the same order of calculation on every call, E1 a).
class FftPocket final : public Fft
{
public:
    [[nodiscard]] std::string name() const override { return "pocketfft 4d865cb"; }

    void forward(std::span<const double> time, std::span<std::complex<double>> spectrum) const override
    {
        const std::size_t n = time.size();
        if (spectrum.size() < n / 2 + 1) throw std::invalid_argument("Fft::vorwaerts: spectrum too short");
        if (n == 0) return;
        pocketfft::r2c<double>({n}, {static_cast<std::ptrdiff_t>(sizeof(double))},
                               {static_cast<std::ptrdiff_t>(sizeof(std::complex<double>))}, 0, pocketfft::FORWARD,
                               time.data(), spectrum.data(), 1.0, 1);
    }

    void backward(std::span<const std::complex<double>> spectrum, std::span<double> time) const override
    {
        const std::size_t n = time.size();
        if (spectrum.size() < n / 2 + 1) throw std::invalid_argument("Fft::rueckwaerts: spectrum too short");
        if (n == 0) return;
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
        if (spectrum.size() < n / 2 + 1) throw std::invalid_argument("Fft::vorwaerts: spectrum too short");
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
        if (spectrum.size() < n / 2 + 1) throw std::invalid_argument("Fft::rueckwaerts: spectrum too short");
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
