/**
 * @file Resampler.hpp
 * @brief InstrumentCore: convert a finished tone to another sample rate (Instrumente_IC_Konzept.md RU1 a, 34k-7e)
 *
 * For cores with a fixed rate (`CoreInfo::fixedRate`): the app computes at their rate and resamples the tone once. A
 * windowed sinc (Kaiser, 130 dB): with f = the smaller rate / 2, passband up to min(20 kHz, 0.907 f), stopband from f
 * on — from 48 to 44.1 kHz 20 kHz and 22.05 kHz, 199 values per output value, passband ±0.00001 dB, stopband below −125
 * dB. Without latency: the output value m belongs to the time m / toRate. Before the start and after the end, zero applies.
 *
 * The factors per phase (toRate / gcd phases) are computed once per pair of rates and remembered. Usable from any
 * thread. Pure C++ without Qt.
 */
#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace lumi::core_models
{

/// This many frames the tone has afterwards: ⌈frames · toRate / fromRate⌉.
[[nodiscard]] std::size_t resampledFrames(std::size_t frames, int fromRate, int toRate);

/// Resamples `tone` (interleaved, `channels` per frame). Equal rates: unchanged. Throws `std::invalid_argument` if a rate
/// or the number of channels is not positive or the values do not divide evenly.
[[nodiscard]] std::vector<float> resample(std::span<const float> tone, int channels, int fromRate, int toRate);

}  // namespace lumi::core_models
