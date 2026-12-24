/**
 * @file Umsetzungen.hpp
 * @brief Jede Umsetzung der austauschbaren Teile — Netzgeber und Eigenloeser — an einer
 *        Stelle (BM4 a, BM5-1 a: Tests gegen die Schnittstelle laufen fuer jede, das
 *        Werkzeug waehlt per Schalter). Eine neue Umsetzung wird nur hier eingetragen.
 *
 * Bindet die fremden Bibliotheken der Umsetzungen ein (CDT, Eigen, Spectra) — nur dort
 * einbinden, wo sie gebunden sind (Tests, InstrumentBodyTool).
 */
#pragma once

#include "InstrumentBody/EigenSolverSpectra.hpp"
#include "InstrumentBody/MeshCdt.hpp"

#include <memory>
#include <string>
#include <vector>

namespace lumi::body
{

/// Jeder Netzgeber; der erste ist die Vorgabe.
[[nodiscard]] inline std::vector<std::unique_ptr<MeshProvider>> meshProviders()
{
    std::vector<std::unique_ptr<MeshProvider>> all;
    all.push_back(std::make_unique<MeshProviderCdt>());
    return all;
}

/// Jeder Eigenloeser; der erste ist die Vorgabe.
[[nodiscard]] inline std::vector<std::unique_ptr<EigenSolver>> eigenSolvers()
{
    std::vector<std::unique_ptr<EigenSolver>> all;
    all.push_back(std::make_unique<EigenSolverSpectra>());
    return all;
}

}  // namespace lumi::koerper
