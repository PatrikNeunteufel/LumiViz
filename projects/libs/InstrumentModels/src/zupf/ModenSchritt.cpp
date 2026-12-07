/**
 * @file ModenSchritt.cpp
 * @brief InstrumentModels, Kern `pluckedString`: die Moden einen Takt weiter, skalar oder mit AVX (RK2 a, S232; siehe Kopf
 *        von `ModenSchritt.hpp`)
 *
 * Der AVX-Weg steht als Intrinsics da, nicht als Schalter fuer die ganze Datei: so traegt nur dieser Code AVX-Befehle, keine
 * Inline-Funktion, die der Linker anderswo einsetzen koennte, und jede Rechnung steht in ihrer Reihenfolge (kein FMA). Unter
 * clang und gcc tragen die Funktionen `target("avx")`, MSVC erlaubt die Intrinsics ohne Schalter.
 */
#include "InstrumentModels/zupf/ModenSchritt.hpp"

#include <atomic>

#if defined(__x86_64__) || defined(_M_X64)
#define LUMI_MODEN_X64 1
#include <immintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#endif

#if defined(LUMI_MODEN_X64) && (defined(__clang__) || defined(__GNUC__))
#define LUMI_AVX __attribute__((target("avx")))
#define LUMI_XSAVE __attribute__((target("xsave")))
#else
#define LUMI_AVX
#define LUMI_XSAVE
#endif

namespace lumi::kern::zupf
{

namespace
{

/// LS3-2 a: die Laenge der Zeile d (N ohne Angabe; sonst ein Vielfaches von 4 bis N & ~3, oder N).
inline std::size_t laengeVon(const ModenFelder& f, std::size_t d)
{
    return f.laenge != nullptr ? f.laenge[d] : f.N;
}

// --- skalar: wie die Schleife seit RK1 a -------------------------------------------------------------------------------

void vorSkalar(const ModenFelder& f, double* uf)
{
    double* __restrict zR = f.zR;
    double* __restrict zI = f.zI;
    const double* __restrict ef = f.ef;
    const double* __restrict pR = f.polR;
    const double* __restrict pI = f.polI;
    const double* __restrict b1R = f.b1R;
    const double* __restrict b1I = f.b1I;
    const std::size_t N = f.N, D = f.D, N4 = N & ~std::size_t{3};
    for (std::size_t n = 0; n < N; ++n)
    {
        const double r = zR[n] * pR[n] - zI[n] * pI[n] + b1R[n] * ef[n];
        zI[n] = zR[n] * pI[n] + zI[n] * pR[n] + b1I[n] * ef[n];
        zR[n] = r;
    }
    for (std::size_t d = 0; d < D; ++d)
    {
        const double* __restrict ed = f.e + d * N;
        const std::size_t L = laengeVon(f, d), L4 = L < N4 ? L : N4;
        double s[4] = {0.0, 0.0, 0.0, 0.0};
        for (std::size_t n = 0; n < L4; n += 4)
            for (std::size_t j = 0; j < 4; ++j) s[j] += ed[n + j] * zR[n + j];
        if (L == N)
            for (std::size_t n = N4; n < N; ++n) s[0] += ed[n] * zR[n];
        uf[d] = (s[0] + s[1]) + (s[2] + s[3]);
    }
}

void zurueckSkalar(const ModenFelder& f, const double* kraft)
{
    double* __restrict zR = f.zR;
    double* __restrict zI = f.zI;
    double* __restrict ef = f.ef;
    const double* __restrict b0R = f.b0R;
    const double* __restrict b0I = f.b0I;
    const std::size_t N = f.N, D = f.D;
    for (std::size_t n = 0; n < N; ++n) ef[n] = 0.0;
    for (std::size_t d = 0; d < D; ++d)
    {
        const double* __restrict ed = f.e + d * N;
        const double fd = kraft[d];
        const std::size_t L = laengeVon(f, d);
        for (std::size_t n = 0; n < L; ++n) ef[n] += ed[n] * fd;
    }
    for (std::size_t n = 0; n < N; ++n)
    {
        zR[n] += b0R[n] * ef[n];
        zI[n] += b0I[n] * ef[n];
    }
}

#if defined(LUMI_MODEN_X64)
// --- AVX: vier Moden je Schritt, dieselben Rechnungen in derselben Reihenfolge -----------------------------------------

LUMI_AVX void vorAvx(const ModenFelder& f, double* uf)
{
    double* zR = f.zR;
    double* zI = f.zI;
    const std::size_t N = f.N, D = f.D, N4 = N & ~std::size_t{3};
    std::size_t n = 0;
    for (; n < N4; n += 4)
    {
        const __m256d r0 = _mm256_loadu_pd(zR + n), i0 = _mm256_loadu_pd(zI + n), e = _mm256_loadu_pd(f.ef + n);
        const __m256d pR = _mm256_loadu_pd(f.polR + n), pI = _mm256_loadu_pd(f.polI + n);
        // r = zR pR − zI pI + b1R ef;  zI = zR pI + zI pR + b1I ef  (von links nach rechts wie skalar)
        const __m256d r = _mm256_add_pd(_mm256_sub_pd(_mm256_mul_pd(r0, pR), _mm256_mul_pd(i0, pI)), _mm256_mul_pd(_mm256_loadu_pd(f.b1R + n), e));
        const __m256d i = _mm256_add_pd(_mm256_add_pd(_mm256_mul_pd(r0, pI), _mm256_mul_pd(i0, pR)), _mm256_mul_pd(_mm256_loadu_pd(f.b1I + n), e));
        _mm256_storeu_pd(zI + n, i);
        _mm256_storeu_pd(zR + n, r);
    }
    for (; n < N; ++n)
    {
        const double r = zR[n] * f.polR[n] - zI[n] * f.polI[n] + f.b1R[n] * f.ef[n];
        zI[n] = zR[n] * f.polI[n] + zI[n] * f.polR[n] + f.b1I[n] * f.ef[n];
        zR[n] = r;
    }
    for (std::size_t d = 0; d < D; ++d)
    {
        const double* ed = f.e + d * N;
        const std::size_t L = laengeVon(f, d), L4 = L < N4 ? L : N4;
        __m256d s = _mm256_setzero_pd();  // Lane j = Bahn j
        for (std::size_t m = 0; m < L4; m += 4) s = _mm256_add_pd(s, _mm256_mul_pd(_mm256_loadu_pd(ed + m), _mm256_loadu_pd(zR + m)));
        alignas(32) double b[4];
        _mm256_store_pd(b, s);
        if (L == N)
            for (std::size_t m = N4; m < N; ++m) b[0] += ed[m] * zR[m];
        uf[d] = (b[0] + b[1]) + (b[2] + b[3]);
    }
}

LUMI_AVX void zurueckAvx(const ModenFelder& f, const double* kraft)
{
    // ef = ((0 + e₀ f₀) + e₁ f₁) + …  je Mode wie skalar; Zeile fuer Zeile (LS3-2 a: eine kurze Zeile endet frueher), je
    // Mode in derselben Reihenfolge der Zeilen wie vorher Mode fuer Mode
    const std::size_t N = f.N, D = f.D, N4 = N & ~std::size_t{3};
    std::size_t n = 0;
    for (; n < N4; n += 4) _mm256_storeu_pd(f.ef + n, _mm256_setzero_pd());
    for (; n < N; ++n) f.ef[n] = 0.0;
    for (std::size_t d = 0; d < D; ++d)
    {
        const double* ed = f.e + d * N;
        const std::size_t L = laengeVon(f, d), L4 = L < N4 ? L : N4;
        const __m256d k = _mm256_set1_pd(kraft[d]);
        for (std::size_t m = 0; m < L4; m += 4)
            _mm256_storeu_pd(f.ef + m, _mm256_add_pd(_mm256_loadu_pd(f.ef + m), _mm256_mul_pd(_mm256_loadu_pd(ed + m), k)));
        if (L == N)
            for (std::size_t m = N4; m < N; ++m) f.ef[m] += ed[m] * kraft[d];
    }
    for (n = 0; n < N4; n += 4)
    {
        const __m256d e = _mm256_loadu_pd(f.ef + n);
        _mm256_storeu_pd(f.zR + n, _mm256_add_pd(_mm256_loadu_pd(f.zR + n), _mm256_mul_pd(_mm256_loadu_pd(f.b0R + n), e)));
        _mm256_storeu_pd(f.zI + n, _mm256_add_pd(_mm256_loadu_pd(f.zI + n), _mm256_mul_pd(_mm256_loadu_pd(f.b0I + n), e)));
    }
    for (; n < N; ++n)
    {
        f.zR[n] += f.b0R[n] * f.ef[n];
        f.zI[n] += f.b0I[n] * f.ef[n];
    }
}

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

const ModenWeg kSkalar{&vorSkalar, &zurueckSkalar, "scalar"};
#if defined(LUMI_MODEN_X64)
const ModenWeg kAvx{&vorAvx, &zurueckAvx, "avx"};
#endif

std::atomic<ModenWahl>& wahl()
{
    static std::atomic<ModenWahl> w{ModenWahl::Automatisch};
    return w;
}

}  // namespace

bool modenAvxMoeglich()
{
#if defined(LUMI_MODEN_X64)
    static const bool da = avxDa();
    return da;
#else
    return false;
#endif
}

const ModenWeg& modenWeg()
{
#if defined(LUMI_MODEN_X64)
    if (wahl().load() != ModenWahl::Skalar && modenAvxMoeglich()) return kAvx;
#endif
    return kSkalar;
}

void setzeModenWeg(ModenWahl w)
{
    wahl().store(w);
}

}  // namespace lumi::kern::zupf
