/**
 * @file Psola.hpp
 * @brief Loop: duration and pitch of monophonic singing with TD-PSOLA (docs/audio/Loop_Konzept.md
 *        §4p; decision Patrik WV6 a, stage 15h)
 *
 * TD-PSOLA after Moulines & Charpentier, "Pitch-synchronous waveform processing techniques for
 * text-to-speech synthesis using diphones", Speech Communication 9 (1990): the sound is split into
 * grains at one **marker** per period (each grain two periods, Hann window), and the grains are
 * overlapped again at the distance of the new period. The shape per period stays —
 * and with it the formants; only the distance of the pulses changes.
 *
 * **Markers:** the pitch contour with pYIN (`loop/PYin`, WV6 a) on the sound itself; in
 * voiced places one marker per period at the peak of the low-pass filtered mono signal,
 * searched ±20 % of the period around the expected position (in the first period after a rest
 * over the whole period), **refined parabolically to a fraction**; in unvoiced places
 * one marker every 5 ms, the pitch stays there.
 *
 * **Fractions:** grains are placed at the position with fraction and for that read from the sound
 * with a windowed sinc (16 nodes, Kaiser β = 8, 1024 phases). Whole
 * samples would let the pulses fluctuate by ±0.5 samples — at 48 kHz at the formant around
 * 1 kHz a side noise of about −28 dB (test bench 15h, first run).
 *
 * **Grains:** a grain extends from the previous to the next marker (Hann per half, left
 * and right as long as the distance to the neighbouring marker) — with unchanged duration and pitch
 * the grains reproduce the sound exactly. The synthesis places grains at the distance period / β
 * (β = 2^(semitones / 12)); for each position of the output the marker applies that is nearest to the position of the input
 * (output times ratio of the lengths). Where grains overlap more than once
 * (β > 1), the result is divided by the sum of the windows; for β < 1 gaps appear
 * between the pulses, each grain then carries the factor √(1/β), so that the power stays
 * roughly the same (set by Claude, measured on the test bench).
 *
 * Pure C++ without Qt; the same call gives the same values.
 */
#pragma once

#include "loop/TimeStretcher.hpp"
#include "loop/PYin.hpp"

#include <cstdint>
#include <vector>

namespace lumi::loop
{

/// In unvoiced places one marker every so many seconds (set by Claude).
inline constexpr double kPsolaUnvoicedDistanceS = 0.005;

/// A marker: the position in the sound (in samples, with fraction) and whether it is voiced there.
struct PsolaMarker
{
    double position = 0.0;
    bool sung = false;
    [[nodiscard]] bool operator==(const PsolaMarker&) const = default;
};

/// The markers of `mono` at `rate` following the contour `contour` (from `measurePitchContour` with the same rate);
/// ascending, the first at 0 or at the first peak.
[[nodiscard]] std::vector<PsolaMarker> psolaMarkers(const std::vector<double>& mono, int rate, const PitchContour& contour);

/// The time stretcher with TD-PSOLA (*Voice*, WV6 a); pYIN measures the markers with `pyin`.
[[nodiscard]] std::unique_ptr<TimeStretcher> timeStretcherPsola(const PYinSettings& pyin = {});

}  // namespace lumi::loop
