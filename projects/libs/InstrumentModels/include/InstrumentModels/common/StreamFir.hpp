/**
 * @file StreamFir.hpp
 * @brief Common: a long FIR inside a loop, without delay and cheap (class 8, 37-7b)
 *
 * The value of the next sample from the past, Σ_{k≥1} h[k]·x[n+1−k], for each sample. The first `kBlock` coefficients run as a dot
 * product; the rest in blocks of the same length through the FFT (uniform partitions, overlap-save): a coefficient k ≥ kBlock only
 * needs inputs that are known at the start of a block, so nothing is delayed. 4096 coefficients cost about a fifth of the dot
 * product, 8192 a tenth.
 *
 * Several inputs and outputs (every output the sum over the inputs) share their transforms: one forward per input, one backward per
 * output.
 *
 * `StreamFilter` holds what depends on the coefficients only and is shared; `StreamFir` holds the past of one voice.
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include "InstrumentModels/common/TubeLoop.hpp"

#include <cstddef>
#include <initializer_list>
#include <vector>

namespace lumi::core_models
{

/// The coefficients, split.
struct StreamFilter
{
    static constexpr std::size_t kBlock = 128;

    StreamFilter() = default;
    /// The responses, output by output, `inputs` for each; all of one length.
    explicit StreamFilter(const std::vector<const std::vector<double>*>& h, std::size_t inputs = 1);

    std::size_t inputs = 1, outputs = 1;
    std::vector<double> head;    ///< per response the coefficients 1 … kBlock − 1 and a 0: a whole number of the 16 partial sums of `dotProduct`
    std::size_t partitions = 0;  ///< blocks behind the head
    std::vector<double> re, im;  ///< per response and partition the kBlock + 1 bins of its spectrum
};

/// The past of one voice. The filter must outlive it.
class StreamFir
{
public:
    explicit StreamFir(const StreamFilter& filter);

    /// Σ_{k≥1} h[k]·x[n+1−k] after the last `push` of x[n], summed over the inputs.
    [[nodiscard]] double next(std::size_t output = 0) const { return m_next[output]; }
    /// Enter x[n] of every input.
    void push(std::initializer_list<double> x);

private:
    void block();

    const StreamFilter* m_filter;
    std::vector<History> m_history;
    std::vector<double> m_input, m_time, m_tail;  // per input the last two blocks, work space, per output the partitions for this block
    std::vector<double> m_re, m_im;               // per input a ring of the spectra of the past blocks
    std::vector<Complex> m_spectrum;
    std::size_t m_at = 0, m_newest = 0;
    std::vector<double> m_next;
};

}  // namespace lumi::core_models
