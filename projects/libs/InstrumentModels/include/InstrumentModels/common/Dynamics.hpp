/**
 * @file Dynamics.hpp
 * @brief InstrumentModels, common: the velocity level on cores with sustained excitation — velocity level → strength
 *        per key and the rest as a level (Instrumente_IC_Konzept.md ZV10 a; BD1 a, BD3 a, S272)
 *
 * A core whose strength is a blowing pressure or wind (reed, brass) carries ten tuned curves per key,
 * `strengthAtLevel2` … `strengthAtLevel20`: the strength (expression 0 … 1) at which the key sounds 2, 4 … 20 dB softer
 * than at strength 1, and the curve `dynamicRange`: how much softer it sounds at strength 0 (dB, ≥ 0). A velocity level
 * between two support points is read linearly, the last support point is (−dynamics, 0). **Below the dynamics of the
 * key** the core blows with strength 0 and lowers its output by the rest (BD3 a): level = 10^((velocity level +
 * dynamics)/20) — a note at −x dB thus sounds x dB softer at every key, below pp with the sound of pp.
 *
 * The curves are measured on the sustained tone (BD2 a: the level at the end of the hold, like the reed ZV10 a), by the
 * tuner of the class (`InstrumentMeasure/Dynamics.hpp`).
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/ToneCore.hpp"  // Lane, laneValue (XB1 a)

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::dynamics
{

/// The levels of the curves velocity level → strength: −2, −4 … −20 dB.
inline constexpr int kLevels = 10;
[[nodiscard]] constexpr int velocityLevelDb(int k) { return -2 * (k + 1); }  ///< k = 0 … kLevels − 1
/// The name of the tuned curve of level k: `strengthAtLevel2` … `strengthAtLevel20`.
[[nodiscard]] std::string levelName(int k);
/// The name of the tuned curve of the dynamics per key (dB, strength 1 against 0).
inline constexpr std::string_view kDynamics = "dynamicRange";

/// What a velocity level yields at a key.
struct AtLevel
{
    double strength = 1.0;  ///< the expression with which the core blows (times the lane `expression`, SK4 a)
    double level = 1.0;    ///< the factor at the output (< 1 below the dynamics of the key, otherwise 1)
};

/// The level `velocityLevelDb` (≤ 0) at the key `note` (already clamped to the key range) from the curves (see header).
/// Without tuned curves strength and level are 1 (the velocity level has no effect); without dynamics there is no rest
/// (below −20 dB the value there).
[[nodiscard]] AtLevel atLevel(const std::vector<Curve>& strengthPerLevel, const Curve& dynamicsDb, int note, double velocityLevelDb);

/// Since 0.60.0 (S296, XB1 a): the same velocity level with a factor of the lanes (expression, on brass times the
/// breath): it acts on the velocity level in dB — level + 40 · lg factor (the level e² of the expression, SK9 a), at
/// most 0 dB —, below the dynamics of the key the rest stays a level (BD3 a). So the loudness follows the drawn curve
/// and the timbre follows the excitation. Factor 1: exactly `atLevel`. Without tuned curves (the velocity level has no
/// effect there) the strength times the factor, at most 1.
[[nodiscard]] AtLevel atLevelWithFactor(const std::vector<Curve>& strengthPerLevel, const Curve& dynamicsDb, int note, double velocityLevelDb, double factor);

/// Since 0.60.0 (XB1 a): strength and rest over time from one or two lanes whose product is the factor.
struct LevelContour
{
    AtLevel start;      ///< am Frame 0
    Lane strength, rest;  ///< empty where nothing runs (`start` applies); otherwise per millisecond and at every point
};
/// `a` and `b` in frames from the start of the tone (empty = 1); `atFactor` the level for the factor
/// (`atLevelWithFactor`). If both carry at most one point, nothing runs.
[[nodiscard]] LevelContour levelContour(const Lane& a, const Lane& b, double rate, const std::function<AtLevel(double factor)>& atFactor);

}  // namespace lumi::core_models::dynamics
