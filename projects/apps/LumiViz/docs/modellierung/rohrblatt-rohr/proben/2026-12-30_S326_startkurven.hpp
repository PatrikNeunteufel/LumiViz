/**
 ****************************************************************************************
 * @file   2026-12-30_S326_startkurven.hpp
 * @brief  The instruments of the core `reedPipe` with the lips of the test bench as start curves (`2026-12-30_S326_startkurven.txt`), until the
 *         tuner of 37-7f sets them
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Level and release are placeholders that make the way of a tone testable: every key 14 dB from pp to ff, linear in dB over the strength,
 * and 0.4 s of release. Without Qt.
 ****************************************************************************************
 */

#pragma once

#include "InstrumentModels/woodwind/ReedPipeCore.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace reedstart
{

inline constexpr double kDynamicsDb = 14.0;

/// The performance of a preset (`clarinet`, `soprano_saxophone` …) with the start curves.
inline lumi::core_models::woodwind::ReedPipePerformance performance(const std::string& name)
{
    using namespace lumi::core_models;
    const auto& all = woodwind::presets();
    const auto preset = std::find_if(all.begin(), all.end(), [&](const woodwind::Preset& p) { return p.name == name; });
    if (preset == all.end()) throw std::runtime_error("no such instrument: " + name);
    woodwind::ReedPipePerformance p = preset->performance;
    Curve* const curves[] = {&p.pressurePp, &p.pressureFf, &p.closingPp, &p.closingFf, &p.openingPp, &p.openingFf, &p.resonance, &p.dampingPp, &p.dampingFf};
    constexpr double kUnit[] = {1.0, 1.0, 1e3, 1e3, 1e-3, 1e-3, 1.0, 1.0, 1.0};

    std::ifstream file(std::filesystem::path(__FILE__).parent_path() / "2026-12-30_S326_startkurven.txt");
    const std::string shortName = name.substr(0, name.find('_'));
    for (std::string line; std::getline(file, line);)
    {
        std::istringstream in(line);
        std::string who;
        int key = 0;
        if (!(in >> who >> key) || who != shortName) continue;
        for (std::size_t i = 0; i < std::size(curves); ++i)
        {
            double value = 0.0;
            in >> value;
            curves[i]->points.push_back({key, value * kUnit[i]});
        }
    }
    if (p.resonance.points.empty()) throw std::runtime_error("no start curves for " + name);

    const auto constant = [&](double value) {
        Curve c;
        c.points = {{p.noteMin, value}, {p.noteMax, value}};
        return c;
    };
    p.correctionPp = p.correctionMf = p.correctionFf = constant(0.0);
    for (int k = 0; k < dynamics::kLevels; ++k)
        p.strengthPerLevel[static_cast<std::size_t>(k)] = constant(std::max(0.0, 1.0 + dynamics::velocityLevelDb(k) / kDynamicsDb));
    p.dynamicsDb = constant(kDynamicsDb);
    p.tail = constant(0.4);
    return p;
}

}  // namespace reedstart
