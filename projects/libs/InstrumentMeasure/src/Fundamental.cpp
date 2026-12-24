/**
 * @file Fundamental.cpp
 * @brief The fundamental from the partials (derivation in the header of `Fundamental.hpp`)
 */
#include "InstrumentMeasure/Fundamental.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <vector>

namespace lumi::measure
{

namespace
{

constexpr double kPi = std::numbers::pi;

/// |X(f)| of the windowed excerpt.
class Excerpt
{
public:
    Excerpt(std::span<const double> signal, std::size_t from, std::size_t n, int rate) : m_rate(rate), m_x(n)
    {
        for (std::size_t i = 0; i < n; ++i) m_x[i] = (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n))) * signal[from + i];
    }
    [[nodiscard]] double magnitude(double f) const
    {
        const std::complex<double> rotation = std::polar(1.0, -2.0 * kPi * f / m_rate);
        std::complex<double> w(1.0, 0.0), z(0.0, 0.0);
        for (std::size_t i = 0; i < m_x.size(); ++i)
        {
            z += m_x[i] * w;
            w *= rotation;
            if ((i & 1023u) == 1023u) w /= std::abs(w);  // the rotation stays on the unit circle
        }
        return std::abs(z);
    }

private:
    int m_rate;
    std::vector<double> m_x;
};

struct Peak
{
    int k = 0;
    double hz = 0.0, magnitude = 0.0;
    bool inner = false;
};

/// The peak near `centerHz` within ±`widthCent`: grid of 1 cent, then golden-section search.
Peak peakAt(const Excerpt& a, int k, double centerHz, double widthCent)
{
    Peak s;
    s.k = k;
    const int steps = static_cast<int>(std::lround(widthCent));
    int best = -steps;
    for (int c = -steps; c <= steps; ++c)
    {
        const double b = a.magnitude(centerHz * std::exp2(c / 1200.0));
        if (b > s.magnitude)
        {
            s.magnitude = b;
            best = c;
        }
    }
    s.inner = best > -steps && best < steps;
    double lo = best - 1.0, hi = best + 1.0;
    const double g = (std::sqrt(5.0) - 1.0) / 2.0;
    const auto value = [&](double c) { return a.magnitude(centerHz * std::exp2(c / 1200.0)); };
    double x1 = hi - g * (hi - lo), x2 = lo + g * (hi - lo), f1 = value(x1), f2 = value(x2);
    while (hi - lo > 1e-5)
    {
        if (f1 > f2)
        {
            hi = x2;
            x2 = x1;
            f2 = f1;
            x1 = hi - g * (hi - lo);
            f1 = value(x1);
        }
        else
        {
            lo = x1;
            x1 = x2;
            f1 = f2;
            x2 = lo + g * (hi - lo);
            f2 = value(x2);
        }
    }
    const double c = 0.5 * (lo + hi);
    s.hz = centerHz * std::exp2(c / 1200.0);
    s.magnitude = std::max(s.magnitude, value(c));
    return s;
}

/// The weighted straight line (f_k/k)² = a + b·k² → f₀ = √a, B = b/a; with a single partial B = 0.
Fundamental fitLine(const std::vector<Peak>& sp)
{
    Fundamental g;
    g.partials = static_cast<int>(sp.size());
    if (sp.empty()) return g;
    if (sp.size() == 1)
    {
        g.hz = sp[0].hz / sp[0].k;
        g.found = g.hz > 0.0;
        return g;
    }
    double sw = 0.0, sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
    for (const Peak& s : sp)
    {
        const double w = s.magnitude * s.magnitude, x = double(s.k) * s.k, y = std::pow(s.hz / s.k, 2.0);
        sw += w;
        sx += w * x;
        sy += w * y;
        sxx += w * x * x;
        sxy += w * x * y;
    }
    const double denominator = sw * sxx - sx * sx;
    const double b = std::abs(denominator) > 0.0 ? (sw * sxy - sx * sy) / denominator : 0.0;
    const double a = (sy - b * sx) / sw;
    if (!(a > 0.0)) return g;
    g.hz = std::sqrt(a);
    g.stiffness = b / a;
    g.found = true;
    return g;
}

}  // namespace

Fundamental fundamentalFromPartials(std::span<const double> signal, int rate, double estimateHz, double fromS, double durationS, int maximum,
                               double lowerLimitDb)
{
    Fundamental g;
    if (rate <= 0 || !(estimateHz > 0.0) || maximum < 1) return g;
    const auto from = static_cast<std::size_t>(std::max(0.0, fromS) * rate);
    if (signal.size() <= from) return g;
    const std::size_t n = std::min(signal.size() - from, static_cast<std::size_t>(durationS * rate));
    if (n < 1000) return g;
    const Excerpt a(signal, from, n, rate);
    const auto collect = [&](const Fundamental* previous, double widthCent) {
        std::vector<Peak> sp;
        for (int k = 1; k <= maximum; ++k)
        {
            const double target = previous != nullptr ? k * previous->hz * std::sqrt(1.0 + previous->stiffness * k * k) : k * estimateHz;
            if (target * std::exp2(widthCent / 1200.0) >= 0.45 * rate) break;
            const Peak s = peakAt(a, k, target, widthCent);
            if (s.inner && s.magnitude > 0.0) sp.push_back(s);
        }
        double strongest = 0.0;
        for (const Peak& s : sp) strongest = std::max(strongest, s.magnitude);
        const double threshold = strongest * std::pow(10.0, lowerLimitDb / 20.0);
        sp.erase(std::remove_if(sp.begin(), sp.end(), [&](const Peak& s) { return s.magnitude < threshold; }), sp.end());
        return fitLine(sp);
    };
    const Fundamental first = collect(nullptr, 50.0);
    if (!first.found) return first;
    const Fundamental second = collect(&first, 20.0);
    return second.found ? second : first;
}

}  // namespace lumi::measure
