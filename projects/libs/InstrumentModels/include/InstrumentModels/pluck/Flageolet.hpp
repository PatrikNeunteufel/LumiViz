/**
 * @file Flageolet.hpp
 * @brief InstrumentModels, core `pluckedString`: the residual of a flageolet at the bridge point (34k-8d-2, ZG5 a;
 *        derivation `docs/modellierung/gezupfte-saite/2026-11-18_S205_herleitung.md` §10a)
 *
 * The core computes a flageolet without a damper in the ring (ZG5 a): the loop plays the string without the finger,
 * excited with the n images of the pluck force (`PluckSpec::partial`, `flageoletImages`) — exactly the partials with a
 * node at the finger. The residual of the force (the pluck force minus its images) runs on the string with the finger
 * and decays within a few round trips; `flageoletResidual` computes it per note in closed form per frequency, and the
 * core adds it as a force at the bridge point:
 *
 * - the string as a chain in (v, F) from the bridge to the end (test bench S234 `chain`): piece of length l
 *   [v; F] ← [[cos kl, −i sin kl / z], [−i z sin kl, cos kl]] [v; F], at the finger (L − L / n from the bridge) a
 *   resistance ρ √(T μ) (ρ = *Touch*), the forces as jumps in F; z = z₀ (1 + x) of the stiff string (ZI1 a); round trip
 *   E = A₀₀ / A₀₁, source g = −b₀ / A₀₁;
 * - the force at the bridge with the admittance Y of the bridge modes at this point (vertical φ cos α, parallel φ sin
 *   α) and the damper above 5 kHz (GZ5-1 a), like `stegkraft` of the reference: M = (I + Y Z)⁻¹ 2 Y Z_r,
 *   v⁺ = (I + E (M − I))⁻¹ g (cos a, sin a), F = 2 Z_r v⁺ − Z M v⁺ with (Z_r, Z) of the stiff string at the bridge;
 * - on the straight line ω − i s₀ with an FFT of `kResidualLength` values at the sample rate of the core (s₀ · duration
 *   = 8, as in VL3 a; the source filter from its response at the rate of the loop on the same grid), the first
 *   `kResidualDuration` seconds, vertical;
 * - with a 2nd-order high-pass at `kResidualHighPassHz`: like the loop, the residual carries a DC component (the step
 *   of the force on the string with fixed ends; hardly any loss, no effect at the listening point, the pressure follows
 *   the acceleration) — without the high-pass it would remain after `kResidualDuration` and the end would be a jump
 *   (S235: above 4 kHz +90 … +180 dB against the reference). At 10 Hz the DC component falls by about 67 dB until the
 *   end, at the lowest fundamental (E2, 82 Hz) it takes 0.13 dB;
 * - the last `kResidualFadeOut` seconds faded out (there the residual on the guitar lies −54 … −91 dB below its peak).
 *
 * Cost (S235, release clang): the residual 7–15 ms per string, the source with the images 5–10 ms more than without;
 * per note with flageolet 11–25 ms more setup (tipping point ZG5 a: about 30 ms).
 *
 * Without a bridge (rigid) Y = 0. The residual does not see the sympathetic strings (it goes only into the output).
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/Bridge.hpp"
#include "InstrumentModels/common/RoundTrip.hpp"
#include "InstrumentModels/pluck/Loop.hpp"

#include <cstddef>
#include <vector>

namespace lumi::core_models::pluck
{

/// How long the residual is computed (s): the finger takes a few dB from it per round trip (ρ 0.3: 5.4 dB at n = 2).
inline constexpr double kResidualDuration = 0.2;
/// The FFT of the residual at the sample rate of the core (0.34 s).
inline constexpr std::size_t kResidualLength = std::size_t{1} << 14;
/// The high-pass of the residual (2nd order, see header), Hz.
inline constexpr double kResidualHighPassHz = 10.0;
/// How long before `kResidualDuration` the residual fades out (half cosine), s: its end is not a jump.
inline constexpr double kResidualFadeOut = 0.02;

/// The residual of the flageolet of a string (see header): the vertical force at the bridge point, per frame at the
/// sample rate of the core from the start of the note (the tone sets in `preRoll` later), `kResidualDuration ·
/// kCoreRate` values. `bridge` and `point` may be null (rigid bridge). Empty if `pluck.partial` < 2.
[[nodiscard]] std::vector<double> flageoletResidual(const roundtrip::StringValues& stringIndex, double length, const PluckSpec& pluck, double touch,
                                                 const Bridge* bridge, const Bridge::Point* point, double preRoll);

}  // namespace lumi::core_models::pluck
