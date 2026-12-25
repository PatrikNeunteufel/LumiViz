/**
 * @file Avx.cpp
 * @brief Common: the check for AVX (see header of `Avx.hpp`; until S270 in `pluck/ModeStep.cpp`)
 */
#include "InstrumentModels/common/Avx.hpp"

#include <atomic>

#if defined(LUMI_X64)
#include <immintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#endif

#if defined(LUMI_X64) && (defined(__clang__) || defined(__GNUC__))
#define LUMI_XSAVE __attribute__((target("xsave")))
#else
#define LUMI_XSAVE
#endif

namespace lumi::core_models
{

namespace
{

#if defined(LUMI_X64)
LUMI_XSAVE bool avxPresent()
{
    int r[4] = {0, 0, 0, 0};
#if defined(_MSC_VER)
    __cpuid(r, 1);
#else
    unsigned a = 0, b = 0, c = 0, d = 0;
    if (__get_cpuid(1, &a, &b, &c, &d) == 0) return false;
    r[2] = static_cast<int>(c);
#endif
    const bool osxsave = (r[2] & (1 << 27)) != 0, avx = (r[2] & (1 << 28)) != 0;
    if (!osxsave || !avx) return false;
    return (_xgetbv(0) & 0x6) == 0x6;  // the operating system saves XMM and YMM
}
#endif

std::atomic<SimdSelection>& choice()
{
    static std::atomic<SimdSelection> w{SimdSelection::Automatic};
    return w;
}

}  // namespace

bool avxPossible()
{
#if defined(LUMI_X64)
    static const bool present = avxPresent();
    return present;
#else
    return false;
#endif
}

bool tickWithAvx()
{
    return choice().load(std::memory_order_relaxed) != SimdSelection::Scalar && avxPossible();
}

const char* tickPath()
{
    return tickWithAvx() ? "avx" : "scalar";
}

void setTickPath(SimdSelection w)
{
    choice().store(w);
}

}  // namespace lumi::core_models
