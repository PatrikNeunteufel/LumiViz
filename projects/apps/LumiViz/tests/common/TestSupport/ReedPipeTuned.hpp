/**
 ****************************************************************************************
 * @file   ReedPipeTuned.hpp
 * @brief  The six instruments of the core `reedPipe` with their tuned curves (`werte/reed_pipe.txt`), from which the bundled files are written
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Written by `test_InstrumentMeasureReedPipe.cpp` (`LUMIVIZ_REED_PIPE_WRITE`), which also checks that the curves belong to the presets of today.
 * One line names the curves; per instrument one line with the fingerprint of the inputs and the output reference, then a line per key.
 * Without Qt.
 ****************************************************************************************
 */

#pragma once

#include "InstrumentModels/woodwind/ReedPipeCore.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace reedpipe
{

inline const char* const kNames[] = {"clarinet", "soprano_saxophone", "alto_saxophone", "tenor_saxophone", "oboe", "bassoon"};

inline std::filesystem::path file() { return std::filesystem::path(__FILE__).parent_path() / "werte" / "reed_pipe.txt"; }

/// The names of the tuned curves in the order of the table.
inline std::vector<std::string> tunedNames()
{
    std::vector<std::string> v;
    for (const auto& a : lumi::core_models::woodwind::coreType().table.values)
        if (a.tuned) v.push_back(a.name);
    return v;
}

inline const lumi::core_models::woodwind::Preset& preset(const std::string& name)
{
    const auto& all = lumi::core_models::woodwind::presets();
    const auto p = std::find_if(all.begin(), all.end(), [&](const auto& x) { return x.name == name; });
    if (p == all.end()) throw std::runtime_error("no such instrument: " + name);
    return *p;
}

struct Tuned
{
    std::string inputs;  ///< fingerprint of what the first curve was tuned from
    double reference = 1.0;
    std::vector<int> keys;
    std::vector<std::vector<double>> curves;  ///< per curve the values of the keys
};

/// The file; an instrument that is missing or a curve under another name is missing here too.
inline std::map<std::string, Tuned> read()
{
    std::map<std::string, Tuned> all;
    std::ifstream f(file());
    std::vector<std::string> names;
    for (std::string line; std::getline(f, line);)
    {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream in(line);
        std::string who, second;
        in >> who >> second;
        if (who == "curves")
        {
            names = {second};
            for (std::string n; in >> n;) names.push_back(n);
            if (names != tunedNames()) return {};
            continue;
        }
        Tuned& t = all[who];
        if (second == "inputs")
        {
            in >> t.inputs >> second >> t.reference;
            continue;
        }
        t.keys.push_back(std::stoi(second));
        t.curves.resize(names.size());
        for (std::vector<double>& c : t.curves)
        {
            double x = 0.0;
            in >> x;
            c.push_back(x);
        }
    }
    return all;
}

inline const std::map<std::string, Tuned>& tuned()
{
    static const std::map<std::string, Tuned> all = read();
    return all;
}

/// The values of a preset with its tuned curves and the reference, without fingerprints.
inline lumi::core_models::Values values(const std::string& name)
{
    lumi::core_models::Values w = lumi::core_models::woodwind::valuesOf(preset(name));
    const auto t = tuned().find(name);
    if (t == tuned().end()) throw std::runtime_error("no tuned curves for " + name);
    const std::vector<std::string> names = tunedNames();
    for (std::size_t c = 0; c < names.size(); ++c)
    {
        lumi::core_models::Curve curve = std::get<lumi::core_models::Curve>(*w.find(names[c]));
        curve.points.clear();
        for (std::size_t k = 0; k < t->second.keys.size(); ++k) curve.points.push_back({t->second.keys[k], t->second.curves[c][k]});
        w.set(names[c], curve);
    }
    w.set(std::string(lumi::core_models::woodwind::kReference), t->second.reference);
    return w;
}

inline lumi::core_models::woodwind::ReedPipePerformance performance(const std::string& name)
{
    return lumi::core_models::woodwind::performanceFrom(values(name));
}

/// The lines of an instrument from its tuned values, rounded to six digits.
inline std::vector<std::string> linesOf(const std::string& name, const lumi::core_models::Values& w, const std::string& inputs)
{
    using namespace lumi::core_models;
    char text[64];
    std::snprintf(text, sizeof text, " reference %.6g", std::get<double>(*w.find(woodwind::kReference)));
    std::vector<std::string> lines{name + " inputs " + inputs + text};
    for (const auto& f : preset(name).performance.instrument.fingerings)
    {
        std::string line = name + " " + std::to_string(f.key);
        for (const std::string& n : tunedNames())
        {
            std::snprintf(text, sizeof text, " %.6g", valueAtNote(std::get<Curve>(*w.find(n)), f.key, Scale::Linear));
            line += text;
        }
        lines.push_back(line);
    }
    return lines;
}

}  // namespace reedpipe
