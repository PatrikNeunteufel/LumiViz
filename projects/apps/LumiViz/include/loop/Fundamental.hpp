/**
 * @file Fundamental.hpp
 * @brief Loop: measure the fundamental of a recording — for **Detect** in the
 *        Instrument Creator (docs/audio/Loop_Konzept.md §4h, stage 11a,
 *        step 3; sketch approved, Patrik S115)
 *
 * The period is measured: at several positions of the recording the search looks for
 * the shift, in samples, at which it is most similar to itself
 * (the mean squared deviation, relative to its running mean —
 * the "YIN" method). If enough positions agree, their
 * median value applies; otherwise there is no clear tone — a strike, white noise,
 * a chord.
 *
 * The same call yields the same values. No Qt widget, no audio engine.
 */
#pragma once

#include <QString>

#include <cstdint>
#include <vector>

namespace lumi::loop
{

/// What the measurement yielded.
struct Fundamental
{
    bool found = false;  ///< false = no clear tone
    double hz = 0.0;        ///< the measured frequency
    int height = 0;          ///< the nearest pitch (MIDI number)
    double cent = 0.0;      ///< how far the tone lies above (+) or below it, -50 to +50

    [[nodiscard]] bool operator==(const Fundamental&) const = default;
};

/// The lowest and the highest tone the measurement finds.
inline constexpr double kFundamentalFromHz = 40.0;
inline constexpr double kFundamentalToHz = 2000.0;

/// Measure the fundamental: `stereo` are samples, left and right
/// alternating, at `rate`; measured from `abFrame` on. Too short (under about 50 ms),
/// too soft or without a clear tone: `found` is false.
[[nodiscard]] Fundamental measureFundamental(const std::vector<float>& stereo, int rate, std::int64_t fromFrame = 0);

/// How the result is shown in the program: "A3 +12 ct", "C4" — empty if nothing was found.
[[nodiscard]] QString fundamentalText(const Fundamental& fundamental);

}  // namespace lumi::loop
