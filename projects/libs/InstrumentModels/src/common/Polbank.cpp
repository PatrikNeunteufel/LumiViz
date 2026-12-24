/**
 * @file Polbank.cpp
 * @brief Gemeinsam: eine Bank komplexer Pole im Zeitschritt, skalar oder mit AVX (siehe Kopf von `Polbank.hpp`)
 */
#include "InstrumentModels/common/Polbank.hpp"

#if defined(LUMI_X64)
#include <immintrin.h>
#endif

namespace lumi::core_models
{

namespace
{

struct Fields
{
    const double* pr;
    const double* pi;
    const double* gr;
    const double* gi;
    double* zr;
    double* zi;
    std::size_t n;  ///< ein Vielfaches von 4
};

double scalarProduct(const Fields& f, double e)
{
    double s[4] = {0.0, 0.0, 0.0, 0.0};
    for (std::size_t m = 0; m < f.n; m += 4)
        for (std::size_t k = 0; k < 4; ++k)
        {
            const std::size_t n = m + k;
            const double r = f.pr[n] * f.zr[n] - f.pi[n] * f.zi[n] + e;
            const double i = f.pr[n] * f.zi[n] + f.pi[n] * f.zr[n];
            f.zr[n] = r;
            f.zi[n] = i;
            s[k] += 2.0 * (f.gr[n] * r - f.gi[n] * i);
        }
    return (s[0] + s[1]) + (s[2] + s[3]);
}

#if defined(LUMI_X64)
LUMI_AVX double avx(const Fields& f, double e)
{
    const __m256d ev = _mm256_set1_pd(e), two = _mm256_set1_pd(2.0);
    __m256d s = _mm256_setzero_pd();
    for (std::size_t n = 0; n < f.n; n += 4)
    {
        const __m256d pr = _mm256_loadu_pd(f.pr + n), pi = _mm256_loadu_pd(f.pi + n);
        const __m256d zr = _mm256_loadu_pd(f.zr + n), zi = _mm256_loadu_pd(f.zi + n);
        const __m256d r = _mm256_add_pd(_mm256_sub_pd(_mm256_mul_pd(pr, zr), _mm256_mul_pd(pi, zi)), ev);
        const __m256d i = _mm256_add_pd(_mm256_mul_pd(pr, zi), _mm256_mul_pd(pi, zr));
        _mm256_storeu_pd(f.zr + n, r);
        _mm256_storeu_pd(f.zi + n, i);
        const __m256d g = _mm256_sub_pd(_mm256_mul_pd(_mm256_loadu_pd(f.gr + n), r), _mm256_mul_pd(_mm256_loadu_pd(f.gi + n), i));
        s = _mm256_add_pd(s, _mm256_mul_pd(two, g));
    }
    alignas(32) double t[4];
    _mm256_store_pd(t, s);
    return (t[0] + t[1]) + (t[2] + t[3]);
}
#endif

}  // namespace

PoleBank::PoleBank(const std::vector<Complex>& pol, const std::vector<Complex>& weight) : m_real(pol.size())
{
    const std::size_t n = (m_real + 3) / 4 * 4;
    m_pr.assign(n, 0.0);
    m_pi.assign(n, 0.0);
    m_gr.assign(n, 0.0);
    m_gi.assign(n, 0.0);
    m_zr.assign(n, 0.0);
    m_zi.assign(n, 0.0);
    for (std::size_t k = 0; k < m_real; ++k)
    {
        m_pr[k] = pol[k].real();
        m_pi[k] = pol[k].imag();
        m_gr[k] = weight[k].real();
        m_gi[k] = weight[k].imag();
    }
}

double PoleBank::step(double input)
{
    const Fields f{m_pr.data(), m_pi.data(), m_gr.data(), m_gi.data(), m_zr.data(), m_zi.data(), m_pr.size()};
#if defined(LUMI_X64)
    if (tickWithAvx()) return avx(f, input);
#endif
    return scalarProduct(f, input);
}

}  // namespace lumi::kern
