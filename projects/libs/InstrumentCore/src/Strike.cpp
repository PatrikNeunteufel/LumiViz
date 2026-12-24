/**
 * @file Strike.cpp
 * @brief InstrumentCore: the velocity level (until S174 `src/loop/HammerString.cpp` of the app, verbatim)
 */
#include "InstrumentCore/Strike.hpp"

#include <algorithm>
#include <cmath>

namespace lumi::core_models
{

int velocityLevelOf(double loudness)
{
    if (!(loudness > 0.0)) return kVelocityLevelMin;
    const double db = 20.0 * std::log10(loudness);
    const auto velocityLevel = static_cast<int>(std::lround(db / kVelocityStepDb));
    return std::clamp(velocityLevel, kVelocityLevelMin, 0);
}

double velocityFactor(int velocityLevel)
{
    return std::pow(10.0, std::clamp(velocityLevel, kVelocityLevelMin, 0) * kVelocityStepDb / 20.0);
}

double velocityRemainder(double loudness, int velocityLevel)
{
    return loudness / velocityFactor(velocityLevel);
}

}  // namespace lumi::core_models
