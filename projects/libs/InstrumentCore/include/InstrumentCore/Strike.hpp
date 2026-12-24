/**
 * @file Strike.hpp
 * @brief InstrumentCore: the velocity level — the volume of a note as a level in dB (HA3 a, HK2 a;
 *        Instrumente_IC_Konzept.md IK2-3 a: the strength in the tone job is a level ≤ 0)
 *
 * A core computes its own tone per level (the name carries `:a<velocityLevel>`); what remains between note and level
 * is made up by the gain (`velocityRemainder`). Until S174 this was in `loop/HammerString.hpp` of the app and verbatim
 * in IC (`klassen/01_hammer_saite/HammerString.cpp` `velocityLevelOf`, `klassen/04_platte_stab/ToneBar.cpp` `stufeAus`)
 * — now once here (IK2-2 a, KN2 a). The speed of the hammer per level (`hammerTempo`) belongs to the hammer.
 *
 * Pure C++ without Qt.
 */
#pragma once

namespace lumi::core_models
{

/// The distance between the levels in dB — until 31d settles it.
inline constexpr double kVelocityStepDb = 1.0;
/// The softest level (−40 dB); below it only the gain gets lower.
inline constexpr int kVelocityLevelMin = -40;

/// The level of a note with this volume: round(20·lg volume / step), limited to `kVelocityLevelMin` … 0.
/// Volume 0 or less: the softest one.
[[nodiscard]] int velocityLevelOf(double loudness);
/// The factor of a level: 10^(level·step/20), the level limited to `kVelocityLevelMin` … 0.
[[nodiscard]] double velocityFactor(int velocityLevel);
/// The gain that exactly makes up the difference between note and level: volume / `velocityFactor(velocityLevel)`.
[[nodiscard]] double velocityRemainder(double loudness, int velocityLevel);

}  // namespace lumi::core_models
