/**
 * @file Skalarprodukt.cpp
 * @brief Gemeinsam: das Skalarprodukt, skalar oder mit AVX (siehe Kopf von `Skalarprodukt.hpp`; bis S270 stand ein
 *        skalarer Weg mit vier Teilsummen in `gemeinsam/Rohrschleife.cpp`)
 */
#include "InstrumentModels/gemeinsam/Skalarprodukt.hpp"

#if defined(LUMI_X64)
#include <immintrin.h>
#endif

namespace lumi::core_models
{

namespace
{

/// Die 16 Teilsummen zusammen: je Lane k (s[k] + s[4+k]) + (s[8+k] + s[12+k]), dann (t0 + t1) + (t2 + t3).
double zusammen(const double* s)
{
    double t[4];
    for (int k = 0; k < 4; ++k) t[k] = (s[k] + s[4 + k]) + (s[8 + k] + s[12 + k]);
    return (t[0] + t[1]) + (t[2] + t[3]);
}

double skalar(const double* a, const double* b, std::size_t n)
{
    double s[16] = {};
    std::size_t j = 0;
    for (; j + 16 <= n; j += 16)
        for (std::size_t k = 0; k < 16; ++k) s[k] += a[j + k] * b[j + k];
    for (; j < n; ++j) s[0] += a[j] * b[j];
    return zusammen(s);
}

#if defined(LUMI_X64)
/// Vier Register zu vier Lanes = die 16 Teilsummen; je Glied erst das Produkt, dann die Summe (kein FMA), wie skalar.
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
    alignas(32) double s[16];
    _mm256_store_pd(s, s0);
    _mm256_store_pd(s + 4, s1);
    _mm256_store_pd(s + 8, s2);
    _mm256_store_pd(s + 12, s3);
    for (; j < n; ++j) s[0] += a[j] * b[j];
    return zusammen(s);
}
#endif

void mischeSkalar(const double* x, const double* y, double a, double* aus, std::size_t n)
{
    for (std::size_t j = 0; j < n; ++j) aus[j] = x[j] + a * (y[j] - x[j]);
}

#if defined(LUMI_X64)
LUMI_AVX void mischeAvx(const double* x, const double* y, double a, double* aus, std::size_t n)
{
    const __m256d av = _mm256_set1_pd(a);
    std::size_t j = 0;
    for (; j + 4 <= n; j += 4)
    {
        const __m256d xv = _mm256_loadu_pd(x + j);
        _mm256_storeu_pd(aus + j, _mm256_add_pd(xv, _mm256_mul_pd(av, _mm256_sub_pd(_mm256_loadu_pd(y + j), xv))));
    }
    for (; j < n; ++j) aus[j] = x[j] + a * (y[j] - x[j]);
}
#endif

}  // namespace

void mischeLinear(const double* x, const double* y, double a, double* aus, std::size_t n)
{
#if defined(LUMI_X64)
    if (taktMitAvx())
    {
        mischeAvx(x, y, a, aus, n);
        return;
    }
#endif
    mischeSkalar(x, y, a, aus, n);
}

double skalarprodukt(const double* a, const double* b, std::size_t n)
{
#if defined(LUMI_X64)
    if (taktMitAvx()) return avx(a, b, n);
#endif
    return skalar(a, b, n);
}

}  // namespace lumi::kern
