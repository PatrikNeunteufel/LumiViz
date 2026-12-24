/**
 * @file Dynamics.cpp
 * @brief InstrumentModels, common: velocity level → strength and remainder as a level (derivation in the header of
 *        `Dynamics.hpp`)
 */
#include "InstrumentModels/common/Dynamics.hpp"

#include <algorithm>
#include <cmath>

namespace lumi::core_models::dynamics
{

std::string levelName(int k)
{
    return "strengthAtLevel" + std::to_string(-velocityLevelDb(k));
}

AtLevel atLevel(const std::vector<Curve>& strengthPerLevel, const Curve& dynamicsDb, int note, double velocityLevel)
{
    AtLevel r;
    if (velocityLevel >= 0.0 || static_cast<int>(strengthPerLevel.size()) != kLevels ||
        std::any_of(strengthPerLevel.begin(), strengthPerLevel.end(), [](const Curve& k) { return k.points.empty(); }))
        return r;
    const bool withDynamics = !dynamicsDb.points.empty();
    const double dyn = withDynamics ? std::max(0.0, valueAtNote(dynamicsDb, note, Scale::Linear)) : 0.0;
    // BD3 a: below the dynamics of the key strength 0, the remainder as a level
    if (withDynamics && velocityLevel <= -dyn)
    {
        r.strength = 0.0;
        r.level = std::pow(10.0, (velocityLevel + dyn) / 20.0);
        return r;
    }
    // from 0 dB (strength 1) over the velocity levels above the dynamics, finally (−dynamics, 0); linear in between
    double previousDb = 0.0, previousS = 1.0;
    for (int k = 0; k < kLevels; ++k)
    {
        const double db = velocityLevelDb(k);
        if (withDynamics && db <= -dyn) break;
        const double st = std::clamp(valueAtNote(strengthPerLevel[static_cast<std::size_t>(k)], note, Scale::Linear), 0.0, 1.0);
        if (velocityLevel >= db)
        {
            r.strength = previousS + (velocityLevel - previousDb) / (db - previousDb) * (st - previousS);
            return r;
        }
        previousDb = db;
        previousS = st;
    }
    if (withDynamics && -dyn < previousDb) r.strength = previousS + (velocityLevel - previousDb) / (-dyn - previousDb) * (0.0 - previousS);
    else r.strength = previousS;
    r.strength = std::clamp(r.strength, 0.0, 1.0);
    return r;
}

AtLevel atLevelWithFactor(const std::vector<Curve>& strengthPerLevel, const Curve& dynamicsDb, int note, double velocityLevel, double factor)
{
    if (factor == 1.0) return atLevel(strengthPerLevel, dynamicsDb, note, velocityLevel);
    if (static_cast<int>(strengthPerLevel.size()) != kLevels ||
        std::any_of(strengthPerLevel.begin(), strengthPerLevel.end(), [](const Curve& k) { return k.points.empty(); }))
    {
        AtLevel r;
        r.strength = std::clamp(factor, 0.0, 1.0);
        return r;
    }
    return atLevel(strengthPerLevel, dynamicsDb, note, std::min(0.0, velocityLevel + 40.0 * std::log10(std::max(factor, 1e-4))));
}

LevelContour levelContour(const Lane& a, const Lane& b, double rate, const std::function<AtLevel(double factor)>& atFactor)
{
    const auto at = [&](Frames f) { return atFactor(laneValue(a, f, 1.0) * laneValue(b, f, 1.0)); };
    LevelContour v;
    v.start = at(0);
    if (a.points.size() < 2 && b.points.size() < 2) return v;
    std::vector<Frames> positions;
    for (const LanePoint& p : a.points) positions.push_back(p.frame);
    for (const LanePoint& p : b.points) positions.push_back(p.frame);
    std::sort(positions.begin(), positions.end());
    positions.erase(std::unique(positions.begin(), positions.end()), positions.end());
    const Frames ms = std::max<Frames>(1, static_cast<Frames>(rate / 1000.0));
    v.strength.name = std::string(lane::kExpression);
    v.rest.name = "level";  // only in the core, not a lane of the app
    const auto add = [&](Frames f, const AtLevel& on) {
        v.strength.points.push_back({f, on.strength});
        v.rest.points.push_back({f, on.level});
    };
    for (std::size_t i = 0; i < positions.size(); ++i)
    {
        const Frames f = positions[i];
        const AtLevel here = at(f);
        // in between per millisecond — before the start of the tone the value at the points is enough
        if (i > 0 && f > 0)
            for (Frames m = std::max<Frames>(positions[i - 1], 0) + ms; m < f; m += ms) add(m, at(m));
        // at a jump (two points at the same position) the value before and after it
        if (i > 0)
            if (const AtLevel before = at(f - 1);
                (before.strength != here.strength || before.level != here.level) && (v.strength.points.empty() || f - 1 > v.strength.points.back().frame))
                add(f - 1, before);
        add(f, here);
    }
    if (std::none_of(v.rest.points.begin(), v.rest.points.end(), [&](const LanePoint& p) { return p.value != v.start.level; })) v.rest.points.clear();
    return v;
}

}  // namespace lumi::core_models::dynamics
