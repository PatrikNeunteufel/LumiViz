/**
 * @file Fft.hpp
 * @brief InstrumentCore: the real FFT behind an own interface and the convolution
 *        (Spielweisen_Konzept.md §4.1, FT1 a, FF1 a; Instrumente_IC_Konzept.md IK2-2 a, IK2-2-1 a, KN2 a)
 *
 * No type of a third-party library passes through this interface; the implementation with pocketfft
 * (`externals/pocketfft`, BSD-3) is in `Fft.cpp`. Another implementation is added in `fftImplementations()`, the
 * tests run against each. Next to it the DFT by definition as the **check implementation** (`directDft()`, from IC
 * `gemeinsam/Fft.cpp`): O(n²), only for small n in tests — it is not in `fftImplementations()` because the cases there
 * compute up to 65536 values (adoption journal).
 *
 * Stateless, usable by several threads at once. Pure C++ without Qt (here since S175, before that `loop/Fft.hpp` of the
 * app).
 */
#pragma once

#include <complex>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace lumi::core_models
{

/// The real FFT. An implementation is stateless and may be used by several threads at once.
class Fft
{
public:
    virtual ~Fft() = default;
    [[nodiscard]] virtual std::string name() const = 0;
    /// n real values → n/2 + 1 complex ones, without normalization: X_k = Σ_t x_t e^(−2πi k t / n).
    /// `spectrum` must hold n/2 + 1 values (otherwise `std::invalid_argument`).
    virtual void forward(std::span<const double> time, std::span<std::complex<double>> spectrum) const = 0;
    /// n/2 + 1 complex → n real ones, with 1/n: backward(forward(x)) = x. n is `time.size()`.
    virtual void backward(std::span<const std::complex<double>> spectrum, std::span<double> time) const = 0;
};

/// Every implementation for use; the first one is the default.
[[nodiscard]] std::vector<std::unique_ptr<Fft>> fftImplementations();

/// The default, once for the whole program.
[[nodiscard]] const Fft& fft();

/// The DFT by definition (O(n²)) — only as a reference in tests, for small n.
[[nodiscard]] std::unique_ptr<Fft> directDft();

/// The smallest power of two that is at least n (n = 0 → 1).
[[nodiscard]] std::size_t powerOfTwoFrom(std::size_t n);

/// The linear convolution a * b, length a + b − 1 (empty if one is empty), via the FFT on
/// `powerOfTwoFrom(a + b − 1)` values.
[[nodiscard]] std::vector<double> convolve(const Fft& implementation, std::span<const double> a, std::span<const double> b);

}  // namespace lumi::core_models
