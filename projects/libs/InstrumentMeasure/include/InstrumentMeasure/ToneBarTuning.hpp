/**
 * @file ToneBarTuning.hpp
 * @brief The tuner of the `bar` core (family 4): the level of the partner and the windows of the bow force on the model
 *        (Instrumente_IC_Konzept.md 34g-4, IK2-11 a, KS2 a, KS3 a)
 *
 * Taken over from IC (`bb7e6d6`), the calculation verbatim:
 * - **Level of the partner** from `rechnung/klassen/04_platte_stab/Defaults.cpp` `setzePartnerAbstrahl`: at the note of the
 *   target at velocity level −6, the RMS of the first 0.5 s with the partner against without, the weight in 40
 *   bisections from 10⁻⁶ to 10⁶ (log), computed with the reference 1 as in IC (there before `normalize`). An instrument
 *   without an acoustic partner gets 1 (no effect).
 * - **Windows of the bow** from `ToneBar.cpp` `stimmeBogen`: for every third note and per velocity level (v_B at pp,
 *   mf, ff) the forces on the grid 2^(1/8) from 10 mN to 200 N at which the tone bar starts to oscillate (+20 dB),
 *   plays within ±15 cents of f_1 (YIN, B2, in the held part — in IC measured in the core, here from
 *   `ToneBarMeasurement::held`) and the bow sticks in 5–98 % of the samples; the longest run, shortened by one step at
 *   each end. Computed with the reference after `normalize` as in IC (there after `normalize`). Without a bow 1 (no
 *   effect).
 *
 * Without Qt.
 */
#pragma once

#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/tonebar/ToneBar.hpp"

#include <array>

namespace lumi::measure
{

/// The tuner of the `bar` core.
[[nodiscard]] Tuner toneBarTuner();

/// The level of a performance's partner according to its target (see header), with evidence level *calculation*.
[[nodiscard]] core_models::Curve toneBarPartnerLevel(const core_models::tonebar::ToneBarPerformance& performance);

/// The windows of the bow force (bottom and top for each of pp, mf, ff), with evidence level *calculation*; the performance
/// carries its reference.
struct BowWindow
{
    std::array<core_models::Curve, 3> bottom, top;
};
[[nodiscard]] BowWindow toneBarBowWindow(const core_models::tonebar::ToneBarPerformance& performance);

/// The pitch of a bowed tone in the held part (median of the voiced frames, YIN 30 … 4000 Hz; like IC
/// `ToneBarMeasurement::playingHz`); 0 if it does not oscillate (less than half voiced, or no held part).
[[nodiscard]] double toneBarPlayingHz(const core_models::tonebar::ToneBarMeasurement& measurement, int rate);

}  // namespace lumi::measure
