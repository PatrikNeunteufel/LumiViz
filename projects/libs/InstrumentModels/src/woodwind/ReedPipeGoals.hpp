/**
 * @file ReedPipeGoals.hpp
 * @brief The goals of the tuner per preset of the core `reedPipe` (37-7f); internal to the library
 */
#pragma once

#include "InstrumentModels/woodwind/ReedPipe.hpp"

#include <string_view>

namespace lumi::core_models::woodwind
{

/// By the name of the preset; without goals for an unknown one.
[[nodiscard]] ReedPipeGoal goalOf(std::string_view instrument);

}  // namespace lumi::core_models::woodwind
