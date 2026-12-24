/**
 * @file Bridge.cpp
 * @brief InstrumentCore: the body at the bridge (GZ5 a, GZ7 a; 34k-7b)
 */
#include "InstrumentCore/Bridge.hpp"

#include <cmath>

namespace lumi::core_models
{

const Bridge::Point* Bridge::pointFor(int key, int bridge) const
{
    for (const Bridge::Point& p : points)
        if (p.key == key && p.bridge == bridge) return &p;
    return nullptr;
}

std::vector<std::string> checkBridge(const Bridge& bridge)
{
    std::vector<std::string> errorText;
    for (std::size_t i = 0; i < bridge.modes.size(); ++i)
    {
        const Bridge::Mode& m = bridge.modes[i];
        const std::string where = "mode " + std::to_string(i);
        if (!(m.hz > 0.0) || !std::isfinite(m.hz)) errorText.push_back(where + ": hz must be positive");
        if (!(m.loss > 0.0) || !std::isfinite(m.loss)) errorText.push_back(where + ": loss factor must be positive");
        if (!(std::abs(m.angleDegrees) <= 90.0)) errorText.push_back(where + ": angle outside -90 ... 90");
        if (i > 0 && m.hz < bridge.modes[i - 1].hz) errorText.push_back(where + ": not ordered by hz");
    }
    for (std::size_t i = 0; i < bridge.points.size(); ++i)
    {
        const Bridge::Point& p = bridge.points[i];
        const std::string where = "point " + std::to_string(i);
        if (p.key < 0 || p.key > 127) errorText.push_back(where + ": key outside 0 ... 127");
        for (std::size_t j = 0; j < i; ++j)
            if (bridge.points[j].key == p.key && bridge.points[j].bridge == p.bridge)
            {
                errorText.push_back(where + ": key " + std::to_string(p.key) + " twice");
                break;
            }
        if (p.shape.size() != bridge.modes.size())
            errorText.push_back(where + ": " + std::to_string(p.shape.size()) + " shape values for " +
                             std::to_string(bridge.modes.size()) + " modes");
        for (const double v : p.shape)
            if (!std::isfinite(v))
            {
                errorText.push_back(where + ": shape value not a number");
                break;
            }
        if (!(p.spread >= 0.0) || !std::isfinite(p.spread)) errorText.push_back(where + ": spread negative");
    }
    const Bridge::Density& d = bridge.density;
    if (!(d.density >= 0.0) || !(d.rise >= 0.0) || !std::isfinite(d.density) || !std::isfinite(d.rise))
        errorText.push_back("density negative");
    if (d.density > 0.0 && !(d.toHz > d.fromHz)) errorText.push_back("density: toHz not above fromHz");
    return errorText;
}

}  // namespace lumi::core_models
