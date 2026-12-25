/**
 * @file BrassMeasurement.hpp
 * @brief The measurement chain at the `lipReed` core (family 7, algorithm version 2; Instrumente_IC_Konzept.md 34m-7e):
 *        fundamental at the end of a run, level of the radiated sound at 1 m, threshold at the tone
 *
 * Moved into the library from the probes S252 (`2026-12-07_S252_kennlinie.hpp`) and test 34m-7b, so that tuner,
 * guard and measurement case measure the same chain:
 *
 * - **Fundamental** (`fundamentalAtEnd`): strongest line 25–2000 Hz in an FFT over the last 2^14 samples (Hann, without
 *   the mean), parabolic, then refined through the phase between two windows of 0.15 s; if half or a third of the
 *   frequency carries more than 15 % of the line, that is the fundamental.
 * - **Level at 1 m** (`brassSoundPressure`): since LR26 a the core outputs the radiated pressure at 1 m (from the power
 *   over all directions, Pa; `BrassInner::sum`) — it is measured on that, per partial up to 12 kHz (Hann), unweighted,
 *   A- and K-weighted (ITU-R BS.1770, 48 kHz), plus the centroid. The subplan still said "from the flow at the open end"
 *   (monopole, before LR26 a).
 * - **Threshold at the tone** (`thresholdAtTone`; derivation §4.3, §10.2: the test bench's criterion does not work for the
 *   alphorn): the core with a fixed lip and fixed blowing pressure; above the threshold the amplitude at the expected tone
 *   (cup without the mean, Hann) grows between the windows 20–40 % and 80–100 % of the running time or is already large
 *   (peak-to-peak above 5 % of the blowing pressure), and the fundamental from the zero crossings lies within ±50 cents
 *   of the tone. Grid of 13 points in ln P, then bisected ten times. Running time on the alphorn 12 s (§10.2: false
 *   positive in 3 s at the 8th natural tone).
 *
 * Without Qt, deterministic.
 */
#pragma once

#include "InstrumentMeasure/BlowingThreshold.hpp"
#include "InstrumentModels/brass/Brass.hpp"

#include <vector>

namespace lumi::measure
{

/// The fundamental at the end of `x` (48 kHz, see header); 0 = none.
[[nodiscard]] double fundamentalAtEnd(const std::vector<double>& x);
/// ST1-2 a (S282): the pitch close to a known target — the strongest line within ±150 cents around `target` (Hann over the
/// last `durationS` of `x`, 48 kHz), first in steps of 2 cents, then of 0.05 cent around the maximum, parabolic. A jump
/// of the measurement to an octave or an overtone (as with `fundamentalAtEnd` on low tones, probe S282) thus has no
/// effect; for small shifts of a tone whose place is known. 0 = no line.
[[nodiscard]] double pitchNear(const std::vector<double>& x, double target, double durationS);

/// The level of the radiated sound at 1 m, dB re 20 µPa.
struct BrassSoundPressure
{
    double lz = -200.0;  ///< unweighted
    double la = -200.0;  ///< A-weighted
    double lk = -200.0;  ///< K-weighted
    double centroidHz = 0.0;
};

/// From the radiated pressure `p` (Pa at 1 m, 48 kHz) at the partials of `hz` in the window [fromS, toS].
[[nodiscard]] BrassSoundPressure brassSoundPressure(const std::vector<double>& p, double hz, double fromS, double toS);

/// What a run of the core shows (from its inner quantities with `rememberCup`), measured in the last 0.6 s.
struct BrassRun
{
    bool isFinite = false;      ///< no NaN, no infinity in the cup
    bool isSteady = false;        ///< swing in the cup above half the blowing pressure, the last window against the one
                                  ///< 1.2 s earlier within 3 %
    double hz = 0.0;           ///< fundamental of the flow (`fundamentalAtEnd`); 0 = none
    double strokeRel = 0.0;       ///< peak-to-peak of the cup in the last window over the blowing pressure
    double cupMinPa = 0.0;  ///< smallest pressure in the cup in the last window
    double attackTransientS = -1.0; ///< from here on the swing stays permanently above half the final value (−1: never)
    BrassSoundPressure sound;        ///< level at 1 m in the last window
};

/// Measures a run of `durationS` (48 kHz) at blowing pressure `pressurePa`.
[[nodiscard]] BrassRun measureRun(const core_models::brass::BrassInner& inner, double durationS, double pressurePa);

/// The threshold at the tone (see header) at lip frequency `lipHz` and extra length `extraM`, searched between `fromPa` and
/// `toPa` with runs of `durationS`.
[[nodiscard]] CoreThreshold thresholdAtTone(const core_models::brass::BrassPerformance& s, double lipHz, double extraM, double targetHz, double fromPa,
                                         double toPa, double durationS = 12.0);

}  // namespace lumi::measure
