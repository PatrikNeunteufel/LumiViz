/**
 * @file Bridge.hpp
 * @brief InstrumentCore: the body at the bridge as a core computes it in its string loop (Instrumente_IC_Konzept.md
 *        GZ5 a, GZ5-1 a, GZ7 a; partial plan 34k-7b)
 *
 * The app loads the body of an instrument once (`InstrumentBody`, `.lvinstbody`) and passes it as a `Bridge` with the
 * tone job (`ToneJob::bridge`); the core does not include `InstrumentBody`. A `Bridge` carries:
 *
 * - the modes of the body file (frequency, loss factor η, direction at the bridge) — shared by all bridge points so
 *   that the core can couple the points through the body (sympathetic resonance, GZ3 a: Y[(i,a),(j,b)] = Σ φ_ni φ_nj
 *   d_na d_nb c_n);
 * - per bridge point the shape value of every mode along its direction and the spread φ_rms of the statistical part;
 * - the density of the statistical part n(f) — from it the core computes the damper above the modes,
 *   Re Y = n(f) · φ_rms² / 4 (GZ5-1 a).
 *
 * It carries **all** bridge points of the body; which ones a tone needs (the played string, the free strings, a course at
 * several points) the core knows from its table and selects them via `pointFor`. For every bridge point at which the
 * core outputs a force (`BridgeForce`, `ToneCore::computeAtBridge`), the app adds the convolution with the response of
 * the whole body (GZ5 a).
 *
 * The direction per mode: angle against the normal of the top plate in degrees, in the plane transverse to the strings;
 * 0 = perpendicular (every body from a build plan), ±90 = only parallel to the top plate (KQ35-2 a). The shape value is
 * given along this direction: perpendicular φ · cos, parallel φ · sin — like `bridge` / `bridgeAngle` of the body file.
 *
 * The parts are in `Bridge` (`Bridge::Mode`, `Bridge::Point`, `Bridge::Density`): `pluck::StegMode` (the bridge modes
 * of the template from IC) and `body::BridgePoint` (the place in the build plan) carry the same names.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include <string>
#include <vector>

namespace lumi::core_models
{

/// The body at the bridge.
struct Bridge
{
    /// A mode of the body.
    struct Mode
    {
        double hz = 0.0;
        double loss = 0.0;     ///< loss factor η
        double angleDegrees = 0.0;  ///< the direction in which it moves the bridge, against the normal of the top plate

        [[nodiscard]] bool operator==(const Mode&) const = default;
    };

    /// A bridge point: where a string (or a course) lies on the bridge.
    struct Point
    {
        int key = -1;            ///< the key of the bridge point in the body (MIDI, `bridgeKeys` of the body file)
        std::vector<double> shape;  ///< per mode the shape value along its direction, 1/√kg
        double spread = 0.0;     ///< φ_rms of the shape values in the statistical part, 1/√kg; 0 = none
        int bridge = 0;              ///< on which bridge (S304, GZ12 a): 0 the main bridge, 1 the 4' bridge of the
                                     ///< harpsichord

        [[nodiscard]] bool operator==(const Point&) const = default;
    };

    /// The density of the statistical part above the modes of the file: n(f) = density + rise · (f − fromHz) for
    /// fromHz ≤ f < toHz. `density` 0 = none.
    struct Density
    {
        double fromHz = 0.0;
        double toHz = 0.0;
        double density = 0.0;   ///< modes per Hz at `fromHz`
        double rise = 0.0;  ///< modes per Hz², ≥ 0

        [[nodiscard]] double at(double f) const
        {
            return f < fromHz || f >= toHz ? 0.0 : density + rise * (f - fromHz);
        }

        [[nodiscard]] bool operator==(const Density&) const = default;
    };

    std::vector<Mode> modes;     ///< ascending by frequency
    std::vector<Point> points;   ///< at most one per bridge and key
    Density density;

    /// The bridge point of this key on the bridge `bridge`, or `nullptr` (exact search like `bridgePointOf` of the app,
    /// KQ22 a).
    [[nodiscard]] const Point* pointFor(int key, int bridge = 0) const;

    [[nodiscard]] bool operator==(const Bridge&) const = default;
};

/// What is wrong with a bridge (empty = good): a mode with frequency ≤ 0, loss ≤ 0 or an angle outside ±90, the
/// modes not ascending, a bridge point with a key outside 0 … 127 or duplicate, with a number of shape values other
/// than that of the modes, with a value that is not a number, or with negative spread; a density < 0 or with `toHz` ≤
/// `fromHz`.
[[nodiscard]] std::vector<std::string> checkBridge(const Bridge& bridge);

}  // namespace lumi::core_models
