/**
 * @file StreamFir.cpp
 * @brief Common: a long FIR inside a loop (derivation in the header)
 */
#include "InstrumentModels/common/StreamFir.hpp"

#include "InstrumentCore/Fft.hpp"
#include "InstrumentModels/common/DotProduct.hpp"

#include <algorithm>
#include <span>

namespace lumi::core_models
{

namespace
{
constexpr std::size_t B = StreamFilter::kBlock;
constexpr std::size_t kBins = B + 1;
}  // namespace

StreamFilter::StreamFilter(const std::vector<const std::vector<double>*>& h, std::size_t inputCount)
    : inputs(inputCount), outputs(h.size() / inputCount), head(h.size() * B, 0.0)
{
    const std::size_t length = h.front()->size();
    partitions = length > B ? (length - 1) / B : 0;
    re.resize(h.size() * partitions * kBins);
    im.resize(re.size());
    std::vector<double> x(2 * B);
    std::vector<Complex> s(kBins);
    for (std::size_t i = 0; i < h.size(); ++i)
    {
        const double* from = h[i]->data();
        std::copy_n(from, std::min(B, length), head.data() + i * B);
        for (std::size_t p = 0; p < partitions; ++p)
        {
            const std::size_t at = (p + 1) * B;
            std::fill(x.begin(), x.end(), 0.0);
            std::copy_n(from + at, std::min(B, length - at), x.data());
            fft().forward(x, s);
            for (std::size_t k = 0; k < kBins; ++k)
            {
                re[(i * partitions + p) * kBins + k] = s[k].real();
                im[(i * partitions + p) * kBins + k] = s[k].imag();
            }
        }
    }
}

StreamFir::StreamFir(const StreamFilter& filter)
    : m_filter(&filter), m_history(filter.inputs, History(B)), m_input(filter.inputs * 2 * B, 0.0), m_time(2 * B), m_tail(filter.outputs * B, 0.0),
      m_re(filter.inputs * filter.partitions * kBins, 0.0), m_im(m_re.size(), 0.0), m_spectrum(kBins), m_next(filter.outputs, 0.0)
{
}

void StreamFir::push(std::initializer_list<double> x)
{
    const std::size_t inputs = m_filter->inputs;
    std::size_t i = 0;
    for (const double v : x)
    {
        m_history[i].push(v);
        m_input[i * 2 * B + B + m_at] = v;
        ++i;
    }
    if (++m_at == B) block();
    for (std::size_t o = 0; o < m_filter->outputs; ++o)
    {
        m_next[o] = m_tail[o * B + m_at];
        for (i = 0; i < inputs; ++i) m_next[o] += dotProduct(m_filter->head.data() + (o * inputs + i) * B + 1, m_history[i].data(), B - 1);
    }
}

void StreamFir::block()
{
    m_at = 0;
    const std::size_t parts = m_filter->partitions, inputs = m_filter->inputs;
    if (parts == 0) return;
    m_newest = m_newest == 0 ? parts - 1 : m_newest - 1;
    for (std::size_t i = 0; i < inputs; ++i)
    {
        double* const input = m_input.data() + i * 2 * B;
        fft().forward(std::span<const double>(input, 2 * B), m_spectrum);
        std::copy_n(input + B, B, input);
        for (std::size_t k = 0; k < kBins; ++k)
        {
            m_re[(i * parts + m_newest) * kBins + k] = m_spectrum[k].real();
            m_im[(i * parts + m_newest) * kBins + k] = m_spectrum[k].imag();
        }
    }
    for (std::size_t o = 0; o < m_filter->outputs; ++o)
    {
        double sumRe[kBins] = {}, sumIm[kBins] = {};
        for (std::size_t i = 0; i < inputs; ++i)
            for (std::size_t p = 0; p < parts; ++p)
            {
                const std::size_t slot = i * parts + (m_newest + p < parts ? m_newest + p : m_newest + p - parts), from = (o * inputs + i) * parts + p;
                const double *a = m_re.data() + slot * kBins, *b = m_im.data() + slot * kBins;
                const double *c = m_filter->re.data() + from * kBins, *d = m_filter->im.data() + from * kBins;
                for (std::size_t k = 0; k < kBins; ++k)
                {
                    sumRe[k] += a[k] * c[k] - b[k] * d[k];
                    sumIm[k] += a[k] * d[k] + b[k] * c[k];
                }
            }
        for (std::size_t k = 0; k < kBins; ++k) m_spectrum[k] = {sumRe[k], sumIm[k]};
        fft().backward(m_spectrum, m_time);
        std::copy_n(m_time.data() + B, B, m_tail.data() + o * B);
    }
}

}  // namespace lumi::core_models
