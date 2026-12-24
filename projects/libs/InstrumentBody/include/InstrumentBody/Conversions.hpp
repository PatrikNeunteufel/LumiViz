/**
 * @file Conversions.hpp
 * @brief Every implementation of the exchangeable parts — mesh provider and eigensolver — in one
 *        place (BM4 a, BM5-1 a: tests against the interface run for each one, the
 *        tool selects by switch). A new implementation is registered only here.
 *
 * Includes the third-party libraries of the implementations (CDT, Eigen, Spectra) — include it only
 * where they are linked (tests, InstrumentBodyTool).
 */
#pragma once

#include "InstrumentBody/EigenSolverSpectra.hpp"
#include "InstrumentBody/MeshCdt.hpp"

#include <memory>
#include <string>
#include <vector>

namespace lumi::body
{

/// Every mesh provider; the first one is the default.
[[nodiscard]] inline std::vector<std::unique_ptr<MeshProvider>> meshProviders()
{
    std::vector<std::unique_ptr<MeshProvider>> all;
    all.push_back(std::make_unique<MeshProviderCdt>());
    return all;
}

/// Every eigensolver; the first one is the default.
[[nodiscard]] inline std::vector<std::unique_ptr<EigenSolver>> eigenSolvers()
{
    std::vector<std::unique_ptr<EigenSolver>> all;
    all.push_back(std::make_unique<EigenSolverSpectra>());
    return all;
}

}  // namespace lumi::body
