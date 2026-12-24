/**
 * @file ModeStep.cpp
 * @brief InstrumentModels, core `pluckedString`: the modes one tick further, scalar or with AVX (RK2 a, S232; see header
 *        of `ModeStep.hpp`)
 *
 * The AVX path is written as intrinsics, not as a switch for the whole file: this way only this code carries AVX
 * instructions, no inline function that the linker could use elsewhere, and every calculation stands in its order (no
 * FMA). Under clang and gcc the functions carry `target("avx")`, MSVC allows the intrinsics without a switch. The check
 * for AVX and `LUMI_AVX` have been in `gemeinsam/Avx` since S270 (shared with `gemeinsam/Skalarprodukt`).
 */
#include "InstrumentModels/pluck/ModeStep.hpp"

#include "InstrumentModels/common/Avx.hpp"

#include <atomic>

#if defined(LUMI_X64)
#include <immintrin.h>
#endif

namespace lumi::core_models::pluck
{

namespace
{

/// LS3-2 a: the length of row d (N if not given; otherwise a multiple of 4 up to N & ~3, or N).
inline std::size_t lengthOf(const ModeFields& f, std::size_t d)
{
    return f.length != nullptr ? f.length[d] : f.N;
}

// --- scalar: like the loop since RK1 a -------------------------------------------------------------------------------

void forwardScalar(const ModeFields& f, double* uf)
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
        const std::size_t L = lengthOf(f, d), L4 = L < N4 ? L : N4;
        double s[4] = {0.0, 0.0, 0.0, 0.0};
        for (std::size_t n = 0; n < L4; n += 4)
            for (std::size_t j = 0; j < 4; ++j) s[j] += ed[n + j] * zR[n + j];
        if (L == N)
            for (std::size_t n = N4; n < N; ++n) s[0] += ed[n] * zR[n];
        uf[d] = (s[0] + s[1]) + (s[2] + s[3]);
    }
}

void backScalar(const ModeFields& f, const double* force)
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
        const double fd = force[d];
        const std::size_t L = lengthOf(f, d);
        for (std::size_t n = 0; n < L; ++n) ef[n] += ed[n] * fd;
    }
    for (std::size_t n = 0; n < N; ++n)
    {
        zR[n] += b0R[n] * ef[n];
        zI[n] += b0I[n] * ef[n];
    }
}

#if defined(LUMI_X64)
// --- AVX: four modes per step, the same calculations in the same order -----------------------------------------

LUMI_AVX void forwardAvx(const ModeFields& f, double* uf)
{
    double* zR = f.zR;
    double* zI = f.zI;
    const std::size_t N = f.N, D = f.D, N4 = N & ~std::size_t{3};
    std::size_t n = 0;
    for (; n < N4; n += 4)
    {
        const __m256d r0 = _mm256_loadu_pd(zR + n), i0 = _mm256_loadu_pd(zI + n), e = _mm256_loadu_pd(f.ef + n);
        const __m256d pR = _mm256_loadu_pd(f.polR + n), pI = _mm256_loadu_pd(f.polI + n);
        // r = zR pR − zI pI + b1R ef;  zI = zR pI + zI pR + b1I ef  (from left to right as in scalar)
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
        const std::size_t L = lengthOf(f, d), L4 = L < N4 ? L : N4;
        __m256d s = _mm256_setzero_pd();  // Lane j = Bahn j
        for (std::size_t m = 0; m < L4; m += 4) s = _mm256_add_pd(s, _mm256_mul_pd(_mm256_loadu_pd(ed + m), _mm256_loadu_pd(zR + m)));
        alignas(32) double b[4];
        _mm256_store_pd(b, s);
        if (L == N)
            for (std::size_t m = N4; m < N; ++m) b[0] += ed[m] * zR[m];
        uf[d] = (b[0] + b[1]) + (b[2] + b[3]);
    }
}

LUMI_AVX void backAvx(const ModeFields& f, const double* force)
{
    // ef = ((0 + e₀ f₀) + e₁ f₁) + …  per mode as in scalar; row by row (LS3-2 a: a short row ends earlier), per
    // mode in the same order of rows as before mode by mode
    const std::size_t N = f.N, D = f.D, N4 = N & ~std::size_t{3};
    std::size_t n = 0;
    for (; n < N4; n += 4) _mm256_storeu_pd(f.ef + n, _mm256_setzero_pd());
    for (; n < N; ++n) f.ef[n] = 0.0;
    for (std::size_t d = 0; d < D; ++d)
    {
        const double* ed = f.e + d * N;
        const std::size_t L = lengthOf(f, d), L4 = L < N4 ? L : N4;
        const __m256d k = _mm256_set1_pd(force[d]);
        for (std::size_t m = 0; m < L4; m += 4)
            _mm256_storeu_pd(f.ef + m, _mm256_add_pd(_mm256_loadu_pd(f.ef + m), _mm256_mul_pd(_mm256_loadu_pd(ed + m), k)));
        if (L == N)
            for (std::size_t m = N4; m < N; ++m) f.ef[m] += ed[m] * force[d];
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
#endif

const ModePath kScalar{&forwardScalar, &backScalar, "scalar"};
#if defined(LUMI_X64)
const ModePath kAvx{&forwardAvx, &backAvx, "avx"};
#endif

std::atomic<ModeSelection>& choice()
{
    static std::atomic<ModeSelection> w{ModeSelection::Automatic};
    return w;
}

}  // namespace

bool modesAvxPossible()
{
    return avxPossible();
}

const ModePath& modePath()
{
#if defined(LUMI_X64)
    if (choice().load() != ModeSelection::Scalar && modesAvxPossible()) return kAvx;
#endif
    return kScalar;
}

void setModePath(ModeSelection w)
{
    choice().store(w);
}

}  // namespace lumi::core_models::pluck
