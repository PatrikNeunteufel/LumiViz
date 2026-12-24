/**
 * @file Cores.hpp
 * @brief InstrumentModels: the built-in cores (Instrumente_IC_Konzept.md BK1 a, IK2-3 a)
 *
 * `InstrumentModels` holds the cores of the instrument families on top of the interface of `InstrumentCore`
 * (`ToneCore`, `Factory`, table) — one subfolder and namespace per family (`hammer/`, `lumi::core::hammer`). This file has
 * the factory that knows them all; the app and IC ask it by name (`"core"` of a layer).
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"

namespace lumi::core_models
{

/// The built-in cores in the order of their stage: `hammerString` (34d); the families from IC follow from 34g on.
[[nodiscard]] const Factory& cores();

}  // namespace lumi::core_models
