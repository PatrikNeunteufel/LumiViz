/**
 * @file Avx.cpp
 * @brief Gemeinsam: die Pruefung auf AVX (siehe Kopf von `Avx.hpp`; bis S270 in `zupf/ModenSchritt.cpp`)
 */
#include "InstrumentModels/gemeinsam/Avx.hpp"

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
LUMI_XSAVE bool avxDa()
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
    return (_xgetbv(0) & 0x6) == 0x6;  // XMM und YMM sichert das Betriebssystem
}
#endif

std::atomic<SimdWahl>& wahl()
{
    static std::atomic<SimdWahl> w{SimdWahl::Automatisch};
    return w;
}

}  // namespace

bool avxMoeglich()
{
#if defined(LUMI_X64)
    static const bool da = avxDa();
    return da;
#else
    return false;
#endif
}

bool taktMitAvx()
{
    return wahl().load(std::memory_order_relaxed) != SimdWahl::Skalar && avxMoeglich();
}

const char* taktWeg()
{
    return taktMitAvx() ? "avx" : "scalar";
}

void setzeTaktWeg(SimdWahl w)
{
    wahl().store(w);
}

}  // namespace lumi::kern
