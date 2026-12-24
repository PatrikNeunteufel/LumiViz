/**
 * @file Fluctuation.hpp
 * @brief InstrumentModels, shared building block (34m-10d-1): the natural fluctuation of a player in the sustained tone
 *        and the noise of the jet — a random sequence from a seed, two slow random processes and noise through a
 *        band-pass with a moving center
 *
 * Measured on recordings of trumpet and trombone (TU Berlin, Iowa MIS) with the same measurement chain as the core
 * (`docs/modellierung/lippe-rohr/proben/2026-12-16_S279_at1_at2_messung.md`; AT1 a, AT1-1 a, AT1-2 a, AT2-1 a, SA1 a):
 *
 * - **Fluctuation** (`Fluctuation`): two Ornstein-Uhlenbeck processes with variance 1 and a common corner f_c
 *   (Lorentz spectrum, τ = 1 / (2π f_c)), advanced exactly every 16 samples, x ← x·e^(−Δ/τ) + √(1 − e^(−2Δ/τ))·N(0, 1),
 *   linear in between (RZ8 a; until then Euler per sample). The core multiplies its
 *   control quantities by it (such as blowing pressure · (1 + s_P · x_P), lip frequency · (1 + s_L · x_L)); strength
 *   and corner come in per sample, they follow the expression.
 * - **Jet noise** (`JetNoise`): white noise through a second-order band-pass (RBJ, peak 0 dB), normalized to
 *   variance 1 in the band (equivalent noise bandwidth π/2 · f/Q); the center f = K · U follows the jet velocity U
 *   smoothed over 10 ms (turbulence at fixed length: the peak grows with the velocity). With it the
 *   core drives a pressure jump into the cup (AT2-3 a).
 *
 * The random sequence is xorshift64* after a SplitMix64 mix of the seed, the normal distribution uses the polar
 * method of Marsaglia (RZ8 a; until then Box–Muller) — bit
 * for bit equal on every platform (without `std::normal_distribution`, whose sequence is determined by the library). A seed
 * always gives the same sequence; without a seed the core computes none of these building blocks (TX1 b: later a
 * texture can replace the source of the fluctuation without changing the core).
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include <cstdint>

namespace lumi::core_models
{

/// A random sequence from a seed: uniform (0, 1) and normal N(0, 1).
class RandomSequence
{
public:
    explicit RandomSequence(std::uint64_t seed);
    /// uniform in (0, 1), never 0
    [[nodiscard]] double uniform();
    /// normal N(0, 1) (Box–Muller, two values each from one pair)
    [[nodiscard]] double normal();

private:
    std::uint64_t m_state;
    bool m_hasSecond = false;
    double m_second = 0.0;
};

/// Two slow random processes (Ornstein-Uhlenbeck, variance 1) with a common corner.
class Fluctuation
{
public:
    /// Start values from the sequence (in the stationary state, variance 1).
    explicit Fluctuation(RandomSequence& sequence);
    /// One sample of length `dt` (s) at the corner `cornerHz`.
    void step(RandomSequence& sequence, double dt, double cornerHz);
    [[nodiscard]] double first() const { return m_x1; }
    [[nodiscard]] double second() const { return m_x2; }

private:
    double m_x1 = 0.0;
    double m_x2 = 0.0;
    double m_from1 = 0.0, m_from2 = 0.0, m_target1 = 0.0, m_target2 = 0.0;
    int m_counter = 0;
};

/// RZ8 a: this many samples lie between two steps of the fluctuation (linear in between).
inline constexpr int kFluctuationInterval = 16;

/// Noise through a band-pass with moving center K · U, normalized to variance 1 in the band.
class JetNoise
{
public:
    /// `rate` in Hz, `q` the Q factor of the band-pass, `jeU` the center per jet velocity (Hz per m/s).
    JetNoise(double rate, double q, double perU);
    /// The jet velocity of this sample (m/s; only if the gap is open and air flows) — it is smoothed over 10 ms
    /// and sets the center.
    void setVelocity(double u);
    /// The next value ξ (variance 1 in the band).
    [[nodiscard]] double step(RandomSequence& sequence);
    /// The smoothed jet velocity (m/s).
    [[nodiscard]] double smoothed() const { return m_u; }

private:
    void setCenter(double hz);
    double m_rate, m_q, m_perU, m_smooth;
    double m_u = 0.0;
    double m_b0 = 0.0, m_b2 = 0.0, m_a1 = 0.0, m_a2 = 0.0, m_norm = 1.0;
    double m_x1 = 0.0, m_x2 = 0.0, m_y1 = 0.0, m_y2 = 0.0;
    int m_counter = 0;
};

}  // namespace lumi::core_models
