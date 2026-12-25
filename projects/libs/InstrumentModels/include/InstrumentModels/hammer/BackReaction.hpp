/**
 * @file BackReaction.hpp
 * @brief InstrumentModels, core `hammerString`: the soundboard brakes the string (docs/audio/Spielweisen_Konzept.md
 *        §4.1, 31i-8, LT2 a — changes UF8 a; derivation
 *        docs/modellierung/hammer-saite/2026-12-23_S307_lautheitsspruenge_am_boden.md §4)
 *
 * Per partial k the N strings of a key in phase lose σ = 2·f₁·N·Z₀·Re Y(f_k) through the bridge, with Z₀ = 2·µ·L·f₁ and
 * the mobility Y at the bridge point from the modes of the body. The measured decay times already contain this loss on
 * average (UF1 a). Therefore only the deviation from the usual loss of the neighborhood is computed: from the median of
 * Re Y over the neighboring keys (± `kNeighborKeys`) and the adjacent semitones (± `kNeighborSemitones`). So nothing
 * counts twice, and the typical decay time stays.
 *
 * First order: against the coupled solution of string and soundboard at 17 of 18 keys at most 0.4 LU off, at E2 0.7 LU.
 * The shift of the pitch is not computed. Pure C++ without Qt.
 */
#pragma once

#include "InstrumentModels/hammer/HammerString.hpp"
#include "InstrumentCore/Bridge.hpp"
#include "InstrumentCore/ToneCore.hpp"  // String load

#include <vector>

namespace lumi::core_models::hammer
{

inline constexpr int kNeighborKeys = 3;
inline constexpr int kNeighborSemitones = 6;

/// The wave impedance N·Z₀ of all strings of a key in kg/s (equal-tempered pitch).
[[nodiscard]] double stringImpedance(const HammerString& stringIndex, int key);

/// Per key `from` … `to` the load of its strings on the soundboard.
[[nodiscard]] std::vector<StringLoad> stringLoad(const HammerString& stringIndex, int from, int to);

/// Re Y in s/kg at a bridge point, perpendicular to the top plate, from all modes.
[[nodiscard]] double mobilityRe(const Bridge& bridge, const Bridge::Point& point, double hz);

/// Per partial 1, 2, … the additional in-phase loss in 1/s (negative = less than usual). Empty if the key
/// has no bridge point; only up to below the highest mode of the body.
[[nodiscard]] std::vector<double> backReaction(const HammerString& stringIndex, int key, const Bridge& bridge);

}  // namespace lumi::core_models::hammer
