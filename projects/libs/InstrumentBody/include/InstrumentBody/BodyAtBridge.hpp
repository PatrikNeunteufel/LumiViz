/**
 * @file BodyAtBridge.hpp
 * @brief The body at the bridge for a core: `core::Bridge` from a computed body (`.lvinstbody`)
 *        (Instrumente_IC_Konzept.md GZ5 a, GZ5-1 a, GZ7 a, SR1 a; step sequence 34k-7d-4 (b))
 *
 * A core with `bridgeInJob` (the plucked string from algorithm version 2 on) computes the modes of the body in its
 * string loop. The app, the tuner and the tests build the `Bridge` for it with the same function, `bridgeFrom`:
 *
 * - **Modes**: the computed or fitted modes of the file (frequency, η, direction) — not the statistical part;
 *   above 5 kHz the core computes the damper from the density (GZ5-1 a). Like the reference
 *   `proben/2026-11-26_S222_bezug_zupf.py`, which takes only the modes of the file into the loop.
 * - **Bridge points**: all bridge points of the file with the shape value per mode along its direction and φ_rms of the
 *   statistical part perpendicular (`bridgeSpread` · cos of the angle in the statistical part).
 * - **Density**: n(f) of the statistical part (`fromHz`, `toHz`, `density`, `rise`); none without a statistical part.
 * - **Direction** (SR1 a): if the file carries a direction per mode (one mode with `bridgeAngle` ≠ 0, version 5 — the
 *   guitar after Elie), it applies. Otherwise (every body from a build plan) the assumption after Scherrer 2013 fig.
 *   A.11 like `richtung_tan` of the test bench S199: tan θ_n = 0.03 · (f_n / 200 Hz)^1.27 limited to 0.03 … 0.4, the
 *   sign per mode in the order of the file from SplitMix64 with seed 7 (+ if `same() < 0,5`). The shape value of the
 *   file is then the perpendicular one: the bridge carries θ = atan(tan θ) and the shape value φ · √(1 + tan² θ), so
 *   that perpendicular φ and parallel φ · tan θ come out — like the reference. The body file stays as it was computed.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentBody/Body.hpp"
#include "InstrumentBody/Statistics.hpp"
#include "InstrumentCore/Bridge.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

namespace lumi::body
{

/// The seed of the assumption after Scherrer (SR1 a, like the test bench S199).
inline constexpr std::uint64_t kDirectionSeed = 7;

/// SR1 a: tan θ per mode after Scherrer (see header), in the order of `hz`.
[[nodiscard]] inline std::vector<double> directionByScherrer(const std::vector<double>& hz, std::uint64_t seed = kDirectionSeed)
{
    Random z(seed);
    std::vector<double> tan(hz.size());
    for (std::size_t n = 0; n < hz.size(); ++n)
    {
        const double magnitude = std::clamp(0.03 * std::pow(hz[n] / 200.0, 1.27), 0.03, 0.4);
        tan[n] = magnitude * (z.uniform() < 0.5 ? 1.0 : -1.0);
    }
    return tan;
}

/// Whether the body carries its own direction at the bridge per mode (one mode with angle ≠ 0).
[[nodiscard]] inline bool carriesDirection(const Body& k)
{
    return std::any_of(k.modes.begin(), k.modes.end(), [](const ModeInBody& m) { return m.bridgeAngleDegrees != 0.0; });
}

/// The body at the bridge (see header).
[[nodiscard]] inline core_models::Bridge bridgeFrom(const Body& k)
{
    constexpr double kDegrees = 180.0 / std::numbers::pi;
    core_models::Bridge s;
    const bool own = carriesDirection(k);
    std::vector<double> tan;
    if (!own)
    {
        std::vector<double> hz;
        hz.reserve(k.modes.size());
        for (const ModeInBody& m : k.modes) hz.push_back(m.frequencyHz);
        tan = directionByScherrer(hz);
    }
    s.modes.reserve(k.modes.size());
    for (std::size_t n = 0; n < k.modes.size(); ++n)
        s.modes.push_back({k.modes[n].frequencyHz, k.modes[n].lossFactor, own ? k.modes[n].bridgeAngleDegrees : std::atan(tan[n]) * kDegrees});
    const double cosStatistics = std::cos(k.statistics.bridgeAngleDegrees / kDegrees);
    for (std::size_t p = 0; p < k.bridgeKeys.size(); ++p)
    {
        core_models::Bridge::Point pk;
        pk.key = k.bridgeKeys[p];
        pk.bridge = k.bridgeOf(p);
        pk.shape.reserve(k.modes.size());
        for (std::size_t n = 0; n < k.modes.size(); ++n)
            pk.shape.push_back(own ? k.modes[n].atBridgePoint[p] : k.modes[n].atBridgePoint[p] * std::sqrt(1.0 + tan[n] * tan[n]));
        pk.spread = p < k.statistics.bridgeSpread.size() ? k.statistics.bridgeSpread[p] * cosStatistics : 0.0;
        s.points.push_back(std::move(pk));
    }
    if (k.statistics.density > 0.0)
        s.density = {k.statistics.fromHz, k.statistics.toHz, k.statistics.density, k.statistics.rise};
    return s;
}

}  // namespace lumi::body
