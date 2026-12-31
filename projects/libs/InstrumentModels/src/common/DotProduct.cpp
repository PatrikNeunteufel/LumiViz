/**
 * @file DotProduct.cpp
 * @brief Common: the dot product, scalar or with AVX (see header of `DotProduct.hpp`; until S270 there was a
 *        scalar path with four partial sums in `common/TubeLoop.cpp`)
 */
#include "InstrumentModels/common/DotProduct.hpp"

#if defined(LUMI_X64)
#include <immintrin.h>
#endif

namespace lumi::core_models
{

namespace
{

/// The 16 partial sums together: per lane k (s[k] + s[4+k]) + (s[8+k] + s[12+k]), then (t0 + t1) + (t2 + t3).
double horizontalSum(const double* s)
{
    double t[4];
    for (int k = 0; k < 4; ++k) t[k] = (s[k] + s[4 + k]) + (s[8 + k] + s[12 + k]);
    return (t[0] + t[1]) + (t[2] + t[3]);
}

double scalarProduct(const double* a, const double* b, std::size_t n)
{
    double s[16] = {};
    std::size_t j = 0;
    for (; j + 16 <= n; j += 16)
        for (std::size_t k = 0; k < 16; ++k) s[k] += a[j + k] * b[j + k];
    for (; j < n; ++j) s[0] += a[j] * b[j];
    return horizontalSum(s);
}

#if defined(LUMI_X64)
/// Four registers of four lanes = the 16 partial sums; per term first the product, then the sum (no FMA), as in scalar.
LUMI_AVX double avx(const double* a, const double* b, std::size_t n)
{
    __m256d s0 = _mm256_setzero_pd(), s1 = _mm256_setzero_pd(), s2 = _mm256_setzero_pd(), s3 = _mm256_setzero_pd();
    std::size_t j = 0;
    for (; j + 16 <= n; j += 16)
    {
        s0 = _mm256_add_pd(s0, _mm256_mul_pd(_mm256_loadu_pd(a + j), _mm256_loadu_pd(b + j)));
        s1 = _mm256_add_pd(s1, _mm256_mul_pd(_mm256_loadu_pd(a + j + 4), _mm256_loadu_pd(b + j + 4)));
        s2 = _mm256_add_pd(s2, _mm256_mul_pd(_mm256_loadu_pd(a + j + 8), _mm256_loadu_pd(b + j + 8)));
        s3 = _mm256_add_pd(s3, _mm256_mul_pd(_mm256_loadu_pd(a + j + 12), _mm256_loadu_pd(b + j + 12)));
    }
    if (j == n)
    {
        // `horizontalSum` in registers, the same sums in the same order
        alignas(32) double t[4];
        _mm256_store_pd(t, _mm256_add_pd(_mm256_add_pd(s0, s1), _mm256_add_pd(s2, s3)));
        return (t[0] + t[1]) + (t[2] + t[3]);
    }
    alignas(32) double s[16];
    _mm256_store_pd(s, s0);
    _mm256_store_pd(s + 4, s1);
    _mm256_store_pd(s + 8, s2);
    _mm256_store_pd(s + 12, s3);
    for (; j < n; ++j) s[0] += a[j] * b[j];
    return horizontalSum(s);
}
#endif

void mixScalar(const double* x, const double* y, double a, double* out, std::size_t n)
{
    for (std::size_t j = 0; j < n; ++j) out[j] = x[j] + a * (y[j] - x[j]);
}

#if defined(LUMI_X64)
LUMI_AVX void mixAvx(const double* x, const double* y, double a, double* out, std::size_t n)
{
    const __m256d av = _mm256_set1_pd(a);
    std::size_t j = 0;
    for (; j + 4 <= n; j += 4)
    {
        const __m256d xv = _mm256_loadu_pd(x + j);
        _mm256_storeu_pd(out + j, _mm256_add_pd(xv, _mm256_mul_pd(av, _mm256_sub_pd(_mm256_loadu_pd(y + j), xv))));
    }
    for (; j < n; ++j) out[j] = x[j] + a * (y[j] - x[j]);
}
#endif

void addComplexScalar(const double* a, const double* b, const double* c, const double* d, double* re, double* im, std::size_t n)
{
    for (std::size_t j = 0; j < n; ++j)
    {
        re[j] += a[j] * c[j] - b[j] * d[j];
        im[j] += a[j] * d[j] + b[j] * c[j];
    }
}

#if defined(LUMI_X64)
LUMI_AVX void addComplexAvx(const double* a, const double* b, const double* c, const double* d, double* re, double* im, std::size_t n)
{
    std::size_t j = 0;
    for (; j + 4 <= n; j += 4)
    {
        const __m256d av = _mm256_loadu_pd(a + j), bv = _mm256_loadu_pd(b + j), cv = _mm256_loadu_pd(c + j), dv = _mm256_loadu_pd(d + j);
        _mm256_storeu_pd(re + j, _mm256_add_pd(_mm256_loadu_pd(re + j), _mm256_sub_pd(_mm256_mul_pd(av, cv), _mm256_mul_pd(bv, dv))));
        _mm256_storeu_pd(im + j, _mm256_add_pd(_mm256_loadu_pd(im + j), _mm256_add_pd(_mm256_mul_pd(av, dv), _mm256_mul_pd(bv, cv))));
    }
    for (; j < n; ++j)
    {
        re[j] += a[j] * c[j] - b[j] * d[j];
        im[j] += a[j] * d[j] + b[j] * c[j];
    }
}
#endif

}  // namespace

void addComplexProduct(const double* a, const double* b, const double* c, const double* d, double* re, double* im, std::size_t n)
{
#if defined(LUMI_X64)
    if (tickWithAvx())
    {
        addComplexAvx(a, b, c, d, re, im, n);
        return;
    }
#endif
    addComplexScalar(a, b, c, d, re, im, n);
}

void mixLinear(const double* x, const double* y, double a, double* out, std::size_t n)
{
#if defined(LUMI_X64)
    if (tickWithAvx())
    {
        mixAvx(x, y, a, out, n);
        return;
    }
#endif
    mixScalar(x, y, a, out, n);
}

double dotProduct(const double* a, const double* b, std::size_t n)
{
#if defined(LUMI_X64)
    if (tickWithAvx()) return avx(a, b, n);
#endif
    return scalarProduct(a, b, n);
}

}  // namespace lumi::core_models
