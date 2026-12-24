/**
 * @file BackReaction.cpp
 * @brief InstrumentModels, core `hammerString`: the soundboard brakes the string (31i-8, LT2 a)
 */
#include "InstrumentModels/hammer/BackReaction.hpp"

#include "InstrumentCore/Curve.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::core_models::hammer
{

namespace
{

/// Only up to this share of the highest mode: above it the real part lacks the modes further up.
constexpr double kUpToShare = 0.9;

double keyHz(int key) { return 440.0 * std::exp2((key - 69) / 12.0); }

/// Per mode the contribution to Re Y without the shape value: ω·ηω_nω / ((ω_n² − ω²)² + (ηω_nω)²).
void contributions(const Bridge& bridge, double hz, std::vector<double>& out)
{
    const double w = 2.0 * std::numbers::pi * hz;
    out.resize(bridge.modes.size());
    for (std::size_t n = 0; n < out.size(); ++n)
    {
        const double wn = 2.0 * std::numbers::pi * bridge.modes[n].hz;
        const double d = bridge.modes[n].loss * wn * w;
        const double u = wn * wn - w * w;
        out[n] = w * d / (u * u + d * d);
    }
}

std::vector<double> shapeSquare(const Bridge& bridge, const Bridge::Point& point)
{
    std::vector<double> q(bridge.modes.size(), 0.0);
    for (std::size_t n = 0; n < q.size() && n < point.shape.size(); ++n)
    {
        const double phi = point.shape[n] * std::cos(bridge.modes[n].angleDegrees * std::numbers::pi / 180.0);
        q[n] = phi * phi;
    }
    return q;
}

double sum(const std::vector<double>& a, const std::vector<double>& b)
{
    double s = 0.0;
    for (std::size_t n = 0; n < a.size(); ++n) s += a[n] * b[n];
    return s;
}

double median(std::vector<double>& v)
{
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const std::size_t m = v.size() / 2;
    return v.size() % 2 == 1 ? v[m] : 0.5 * (v[m - 1] + v[m]);
}

}  // namespace

double stringImpedance(const HammerString& stringIndex, int key)
{
    const int t = std::clamp(key, kKeyMin, kKeyMax);
    return courseAt(stringIndex, t) * 2.0 * valueAtNote(stringIndex.stringMassGm, t, Scale::Logarithmic) * 1e-3 *
           valueAtNote(stringIndex.stringLengthM, t, Scale::Logarithmic) * keyHz(t);
}

std::vector<StringLoad> stringLoad(const HammerString& stringIndex, int from, int to)
{
    std::vector<StringLoad> last;
    for (int t = std::max(from, kKeyMin); t <= std::min(to, kKeyMax); ++t) last.push_back({t, stringImpedance(stringIndex, t)});
    return last;
}

double mobilityRe(const Bridge& bridge, const Bridge::Point& point, double hz)
{
    std::vector<double> b;
    contributions(bridge, hz, b);
    return sum(b, shapeSquare(bridge, point));
}

std::vector<double> backReaction(const HammerString& stringIndex, int key, const Bridge& bridge)
{
    const Bridge::Point* here = bridge.pointFor(key);
    if (here == nullptr || bridge.modes.empty()) return {};
    const std::vector<double> ownSquare = shapeSquare(bridge, *here);
    std::vector<std::vector<double>> neighborhood;
    for (int t = key - kNeighborKeys; t <= key + kNeighborKeys; ++t)
        if (const Bridge::Point* p = bridge.pointFor(t)) neighborhood.push_back(shapeSquare(bridge, *p));

    const double f1 = keyHz(key);
    const double b = valueAtNote(stringIndex.inharmonicity, std::clamp(key, kKeyMin, kKeyMax), Scale::Logarithmic);
    const double per = 2.0 * f1 * stringImpedance(stringIndex, key);
    const double to = kUpToShare * bridge.modes.back().hz;
    std::vector<double> out, g, values;
    for (int k = 1;; ++k)
    {
        const double f = k * f1 * std::sqrt((1.0 + b * k * k) / (1.0 + b));
        if (f > to) break;
        values.clear();
        for (int h = -kNeighborSemitones; h <= kNeighborSemitones; ++h)
        {
            contributions(bridge, f * std::exp2(h / 12.0), g);
            for (const std::vector<double>& q : neighborhood) values.push_back(sum(g, q));
        }
        contributions(bridge, f, g);
        out.push_back(per * (sum(g, ownSquare) - median(values)));
    }
    return out;
}

}  // namespace lumi::core_models::hammer
