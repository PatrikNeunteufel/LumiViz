/**
 * @file Avx.hpp
 * @brief Common: can this machine compute AVX? — checked once, for every core that selects an AVX path at runtime
 *        (RK2 a, S232: `zupf/ModenSchritt`; 34m-7c, S270: `gemeinsam/Skalarprodukt`)
 *
 * AVX if the processor supports it (CPUID) and the operating system saves the YMM registers (XGETBV). An AVX path is
 * written as intrinsics in its .cpp file, not as a switch for the whole file: under clang and gcc its functions
 * carry `LUMI_AVX` (`target("avx")`), MSVC allows the intrinsics without a switch. So only this code carries
 * AVX instructions, and every calculation keeps its order (no FMA).
 */
#pragma once

#if defined(__x86_64__) || defined(_M_X64)
#define LUMI_X64 1
#endif

#if defined(LUMI_X64) && (defined(__clang__) || defined(__GNUC__))
#define LUMI_AVX __attribute__((target("avx")))
#else
#define LUMI_AVX
#endif

namespace lumi::core_models
{

/// Can this machine compute the AVX path? (checked once)
[[nodiscard]] bool avxPossible();

/// The choice of a path with and without AVX (can be forced for tests).
enum class SimdSelection
{
    Automatic,  ///< AVX if possible
    Scalar,
    Avx,  ///< only if possible — otherwise scalar
};

/// The building blocks of the class 7 sample step (`gemeinsam/Skalarprodukt`, `gemeinsam/Polbank`): do they compute
/// with AVX? (The core `pluckedString` selects its path separately, `pluck::setModePath`.)
[[nodiscard]] bool tickWithAvx();
/// The name of the path of the sample-step building blocks ("scalar" or "avx").
[[nodiscard]] const char* tickPath();
/// For tests and measurements: force the path of the sample-step building blocks (applies from the next call).
void setTickPath(SimdSelection choice);

}  // namespace lumi::core_models
