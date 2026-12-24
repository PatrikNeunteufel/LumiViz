/**
 ****************************************************************************************
 * @file   test_LoopFft.cpp
 * @brief  Loop, stage 31c-7: the real FFT behind `lumi::core::Fft` and the convolution
 *         (docs/audio/Spielweisen_Konzept.md §4.1, decisions Patrik S149/S150: FT1 a, FF1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without engine, without a Qt application. Every case runs against every implementation from
 * `fftImplementations()` (memory "Externals austauschbar einbinden").
 *
 * - There and back returns the signal, for powers of two and other lengths.
 * - The spectrum against the direct DFT (sum by hand).
 * - The convolution against the direct convolution on short signals; a reference value by hand; the
 *   impulse leaves a signal as it is.
 * - `powerOfTwoFrom`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Fft.hpp"

#include <cmath>
#include <complex>
#include <cstdint>
#include <numbers>
#include <vector>

using namespace lumi::core_models;

namespace
{

/// Numbers in [−1, 1), the same on every computer (SplitMix64).
std::vector<double> random(std::size_t n, std::uint64_t seed)
{
    std::vector<double> x(n);
    for (double& v : x)
    {
        seed += 0x9E3779B97F4A7C15ull;
        std::uint64_t z = seed;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        z ^= z >> 31;
        v = static_cast<double>(z >> 11) / 9007199254740992.0 * 2.0 - 1.0;
    }
    return x;
}

std::vector<double> directConvolution(const std::vector<double>& a, const std::vector<double>& b)
{
    std::vector<double> y(a.size() + b.size() - 1, 0.0);
    for (std::size_t i = 0; i < a.size(); ++i)
        for (std::size_t j = 0; j < b.size(); ++j) y[i + j] += a[i] * b[j];
    return y;
}

}  // namespace

TEST_CASE("Loop Fft 31c-7 there and back")
{
    for (const auto& u : fftImplementations())
    {
        CAPTURE(u->name());
        for (const std::size_t n : {1u, 2u, 7u, 8u, 1000u, 1024u, 65536u})
        {
            CAPTURE(n);
            const std::vector<double> x = random(n, n);
            std::vector<std::complex<double>> spectrum(n / 2 + 1);
            u->forward(x, spectrum);
            std::vector<double> back(n);
            u->backward(spectrum, back);
            double largest = 0.0;
            for (std::size_t t = 0; t < n; ++t) largest = std::max(largest, std::abs(back[t] - x[t]));
            CHECK(largest < 1e-12);
        }
    }
}

TEST_CASE("Loop Fft 31c-7 against the direct DFT")
{
    for (const auto& u : fftImplementations())
    {
        CAPTURE(u->name());
        for (const std::size_t n : {16u, 15u, 64u})
        {
            CAPTURE(n);
            const std::vector<double> x = random(n, 100 + n);
            std::vector<std::complex<double>> spectrum(n / 2 + 1);
            u->forward(x, spectrum);
            for (std::size_t k = 0; k <= n / 2; ++k)
            {
                std::complex<double> target{0.0, 0.0};
                for (std::size_t t = 0; t < n; ++t)
                    target += x[t] * std::polar(1.0, -2.0 * std::numbers::pi * static_cast<double>(k * t) / static_cast<double>(n));
                CHECK_MESSAGE(std::abs(spectrum[k] - target) < 1e-12 * static_cast<double>(n), "k = ", k);
            }
        }
    }
}

TEST_CASE("Loop Fft 31c-7 Convolution")
{
    for (const auto& u : fftImplementations())
    {
        CAPTURE(u->name());
        // a reference value by hand: (1, 2, 3) * (0, 1, 0.5) = (0, 1, 2.5, 4, 1.5)
        const std::vector<double> hand = convolve(*u, std::vector<double>{1.0, 2.0, 3.0}, std::vector<double>{0.0, 1.0, 0.5});
        const std::vector<double> expectedByHand{0.0, 1.0, 2.5, 4.0, 1.5};
        REQUIRE(hand.size() == expectedByHand.size());
        for (std::size_t i = 0; i < hand.size(); ++i) CHECK(hand[i] == doctest::Approx(expectedByHand[i]).epsilon(1e-12));
        // against the direct convolution on short signals of different length
        for (std::size_t la = 1; la <= 33; la += 4)
            for (std::size_t lb = 1; lb <= 70; lb += 23)
            {
                CAPTURE(la);
                CAPTURE(lb);
                const std::vector<double> a = random(la, la), b = random(lb, 1000 + lb);
                const std::vector<double> actual = convolve(*u, a, b), target = directConvolution(a, b);
                REQUIRE(actual.size() == target.size());
                double largest = 0.0;
                for (std::size_t i = 0; i < actual.size(); ++i) largest = std::max(largest, std::abs(actual[i] - target[i]));
                CHECK(largest < 1e-12);
            }
        // the impulse leaves a signal as it is; empty stays empty
        const std::vector<double> x = random(500, 7);
        const std::vector<double> same = convolve(*u, x, std::vector<double>{1.0});
        REQUIRE(same.size() == x.size());
        for (std::size_t i = 0; i < x.size(); ++i) CHECK(same[i] == doctest::Approx(x[i]).epsilon(1e-12));
        CHECK(convolve(*u, x, std::vector<double>{}).empty());
    }
    CHECK(fft().name() == fftImplementations().front()->name());
}

TEST_CASE("Loop Fft 31c-7 powerOfTwoFrom")
{
    CHECK(powerOfTwoFrom(0) == 1);
    CHECK(powerOfTwoFrom(1) == 1);
    CHECK(powerOfTwoFrom(2) == 2);
    CHECK(powerOfTwoFrom(3) == 4);
    CHECK(powerOfTwoFrom(1024) == 1024);
    CHECK(powerOfTwoFrom(1025) == 2048);
    CHECK(powerOfTwoFrom(48000 * 9) == 524288);
}
