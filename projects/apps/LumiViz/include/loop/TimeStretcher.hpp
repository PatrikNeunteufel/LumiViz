/**
 * @file TimeStretcher.hpp
 * @brief Loop: change duration and pitch of a sound (docs/audio/Loop_Konzept.md §4p;
 *        decision Patrik WV6 a, stage 15f)
 *
 * A wave pattern is computed ahead (WV8 a). Its *Pitch* lane (semitones over time)
 * and later *Follow tempo* go through a `TimeStretcher`: stereo in, stereo in a new
 * length out, the pitch per block by a curve. The ratio of the lengths is fixed
 * over the whole sound.
 *
 * No type of a foreign library crosses this interface; the implementation with
 * Signalsmith Stretch is in `TimeStretcher.cpp` (`externals/signalsmith-stretch`), our own
 * TD-PSOLA for monophonic singing (WV6 a, stage 15h) in `Psola.cpp`. The tests run against
 * each one from `timeStretcherImplementations()`. Plain C++ without Qt.
 */
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace lumi::loop
{

/// The number of samples a time stretcher computes with the same pitch (set by Claude): at
/// 48 kHz around 5 ms — finer than a curve of the Pitch lane changes audibly.
inline constexpr int kTimeStretcherBlock = 256;

/// Duration and pitch. An implementation is stateless (every call computes on its own) and may
/// be used by several threads at once; two calls with the same values give the same
/// result, bit for bit.
class TimeStretcher
{
public:
    virtual ~TimeStretcher() = default;
    [[nodiscard]] virtual std::string name() const = 0;
    /// Do the formants stay when the pitch changes? Then the level follows the envelope of the
    /// spectrum — a sine does not simply become a higher sine.
    [[nodiscard]] virtual bool keepsFormants() const { return false; }
    /// Bring `stereo` (left and right interleaved, `rate` samples per second) to `outFrames`
    /// samples per side; if it is as long as before, the duration stays. The pitch in semitones
    /// is given by `semitones(k)` for sample k of the result, read per `kTimeStretcherBlock` in
    /// the middle of the block; empty = 0. An empty sound gives silence of the requested
    /// length.
    [[nodiscard]] std::vector<float> compute(const std::vector<float>& stereo, int rate, std::int64_t outFrames,
                                            const std::function<double(std::int64_t)>& semitones) const
    {
        return compute(stereo, rate, outFrames, semitones, {});
    }
    /// As above, with a **time map** (SPT3-1 a): `map(o)` is the position of the input (samples from its
    /// start, with fraction) under sample `o` of the result, increasing, `map(0)` = 0, `map(outFrames)` =
    /// length of the input. The ratio changes per block. Empty = uniform, exactly as without a map.
    [[nodiscard]] virtual std::vector<float> compute(const std::vector<float>& stereo, int rate, std::int64_t outFrames,
                                                    const std::function<double(std::int64_t)>& semitones,
                                                    const std::function<double(double)>& map) const = 0;
};

/// Every implementation; the first one is the default (*General*, WV6 a).
[[nodiscard]] std::vector<std::unique_ptr<TimeStretcher>> timeStretcherImplementations();

/// The default, once for the whole program.
[[nodiscard]] const TimeStretcher& timeStretcher();

/// *Voice* (WV6 a): TD-PSOLA for monophonic singing, once for the whole program.
[[nodiscard]] const TimeStretcher& timeStretcherForVoice();

/// Only for benchmark 15h (report `docs/modellierung/wave-clips/proben/S170_pruefstein_15h.md`):
/// Signalsmith Stretch with formant preservation (`setFormantFactor(1, true)`, fundamental per block from
/// pYIN) — the rival candidate to PSOLA, not chosen in the program (verdict by WV6 a).
[[nodiscard]] std::unique_ptr<TimeStretcher> timeStretcherSignalsmithFormants();

}  // namespace lumi::loop
