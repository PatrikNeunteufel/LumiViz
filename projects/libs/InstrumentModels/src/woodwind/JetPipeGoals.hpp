/**
 * @file JetPipeGoals.hpp
 * @brief The goals of the tuner per preset of the core `jetPipe` (38-7e); internal to the library
 */
#pragma once

#include "InstrumentModels/woodwind/JetPipe.hpp"

#include <string_view>

namespace lumi::core_models::woodwind::jet
{

/// By the name of the preset; the defaults for an unknown one.
[[nodiscard]] JetPipeGoal goalOf(std::string_view instrument);

}  // namespace lumi::core_models::woodwind::jet
