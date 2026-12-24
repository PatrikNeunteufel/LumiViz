/**
 ****************************************************************************************
 * @file   NseelRandom.hpp
 * @brief  `rand()` of the MilkDrop EEL (ns-eel2) — Mersenne Twister with a fixed seed
 *         and a DECIMAL result (session 80)
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * @details
 * Finding S80 on `martin - stratospheric turbulences`: MilkDrop draws random numbers in the
 * script differently from AVS.
 *
 * - **AVS** (ns-eel 1): `rand(x) = rand() % max(x,1)` from the MSVC runtime —
 *   integers (ScriptContext::nextRand, S49).
 * - **MilkDrop 2** (ns-eel2, `nseel-cfunc.c:101`, built WITHOUT
 *   `NSEEL_EEL1_COMPAT_MODE` — `vis_milk2/plugin.vcxproj`): Mersenne Twister
 *   MT19937 with the FIXED seed `0x4141f00d`, one stream per process, and
 *   `rand(x) = genrand * (1/0xFFFFFFFF) * floor(max(x,1))` — a
 *   **decimal** in [0, ⌊x⌋]. So `rand(1)` is uniformly distributed in [0,1],
 *   not always 0.
 *
 * Presets rely on it (`if(rand(1)>0.5, …)`, `x0=rand(1)`,
 * `movarg=rand(100)`). The generator here is `genrand_int32` from
 * `nseel-cfunc.c:42` line by line.
 ****************************************************************************************
 */

#pragma once

#include <array>
#include <cmath>
#include <cstdint>

namespace lumi::scripting {

class NseelRandom
{
public:
    static constexpr std::uint32_t kStart = 0x4141f00du;

    /// Next 32-bit number (genrand_int32, nseel-cfunc.c:42)
    std::uint32_t next()
    {
        constexpr int N = 624;
        constexpr int M = 397;
        constexpr std::uint32_t kMatrixA = 0x9908b0dfu;
        constexpr std::uint32_t kUpper = 0x80000000u;
        constexpr std::uint32_t kLower = 0x7fffffffu;
        const std::uint32_t mag01[2] = {0x0u, kMatrixA};

        if (m_mti == 0 && !m_init)
        {
            m_mt[0] = kStart;
            for (m_mti = 1; m_mti < N; ++m_mti)
            {
                m_mt[m_mti] = 1812433253u * (m_mt[m_mti - 1] ^ (m_mt[m_mti - 1] >> 30)) +
                              static_cast<std::uint32_t>(m_mti);
            }
            m_init = true;
        }
        if (m_mti >= N)
        {
            int kk = 0;
            std::uint32_t y = 0;
            for (; kk < N - M; ++kk)
            {
                y = (m_mt[kk] & kUpper) | (m_mt[kk + 1] & kLower);
                m_mt[kk] = m_mt[kk + M] ^ (y >> 1) ^ mag01[y & 0x1u];
            }
            for (; kk < N - 1; ++kk)
            {
                y = (m_mt[kk] & kUpper) | (m_mt[kk + 1] & kLower);
                m_mt[kk] = m_mt[kk + (M - N)] ^ (y >> 1) ^ mag01[y & 0x1u];
            }
            y = (m_mt[N - 1] & kUpper) | (m_mt[0] & kLower);
            m_mt[N - 1] = m_mt[M - 1] ^ (y >> 1) ^ mag01[y & 0x1u];
            m_mti = 0;
        }
        ++m_draws;
        std::uint32_t y = m_mt[m_mti++];
        y ^= (y >> 11);
        y ^= (y << 7) & 0x9d2c5680u;
        y ^= (y << 15) & 0xefc60000u;
        y ^= (y >> 18);
        return y;
    }

    /// EEL `rand(x)` in the MilkDrop dialect (nseel_int_rand, without COMPAT_MODE)
    double rand(double x)
    {
        double limit = std::floor(x);
        if (limit < 1.0) limit = 1.0;
        return static_cast<double>(next()) * (1.0 / static_cast<double>(0xFFFFFFFFu)) *
               limit;
    }

    /// Back to the state at process start
    void reset()
    {
        m_mti = 0;
        m_init = false;
        m_draws = 0;
    }

    /// Number of draws since the start — counterpart to the counter of the
    /// MilkdropRef measurement copy (`lumi_rand_counter`), for matching the stream
    [[nodiscard]] std::uint64_t draws() const { return m_draws; }

private:
    // In the original `mti` is 0 at process start and is set to N at the first call,
    // AFTER the field has been filled from the seed (the loop ends
    // with mti == N) — `m_init` reproduces this "already filled".
    std::array<std::uint32_t, 624> m_mt{};
    int m_mti = 0;
    bool m_init = false;
    std::uint64_t m_draws = 0;
};

} // namespace lumi::scripting
