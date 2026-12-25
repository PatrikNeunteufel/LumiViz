/**
 * @file Dynamics.hpp
 * @brief Measuring for cores with continuous excitation: velocity level → strength of a key and its dynamics (ZV10 a;
 *        BD1 a–BD3 a, S272; the mapping is read by `InstrumentModels/common/Dynamics.hpp`)
 *
 * From a measurement of a key's level over the strength (dB; for the reed the momentary loudness at the end of the
 * hold, for brass the K-weighted level of the sustained tone — BD2 a): on the grid 0, 0.05 … 1 the curve, the dynamics
 * (strength 1 against 0) and, per velocity level −2 … −20 dB, from the top the first position where the curve reaches the
 * level, then bracketed to 0.05 dB (at most 14 bisections); the key cannot play softer than at strength 0, so 0 there (the
 * rest is carried by the level, BD3 a). Until S272 this was the reed's `measureDynamics` in `ReedTuning.cpp`.
 *
 * Without Qt.
 */
#pragma once

#include <functional>
#include <vector>

namespace lumi::measure
{

/// Velocity level → strength and dynamics of a key.
struct Dynamics
{
    std::vector<double> strengthPerLevel;  ///< `strengthAtLevel2` … `strengthAtLevel20`
    double dynamicsDb = 0.0;              ///< `dynamicRange`: strength 1 against 0
};

/// Measures from `levelDb(strength)` (see header).
[[nodiscard]] Dynamics measureDynamics(const std::function<double(double strength)>& levelDb);

}  // namespace lumi::measure
