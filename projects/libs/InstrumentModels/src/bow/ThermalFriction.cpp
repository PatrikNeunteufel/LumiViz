/**
 * @file ThermalFriction.cpp
 * @brief InstrumentModels, family 3: the friction of the rosin (see header)
 */
#include "InstrumentModels/bow/ThermalFriction.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace lumi::core_models::bow
{

namespace
{
/// s(τ) = (τ / τ_g)², Eq. (18) with ξ = 2.
double soft(const FrictionValues& f, double temperature)
{
    const double x = std::max(0.0, temperature) / f.softening;
    return x * x;
}
}  // namespace

SteadyFriction::SteadyFriction(const FrictionValues& f) : m_table(kNodes + 1)
{
    // τ / µ_ss(τ) rises with τ: the temperature of each node by bisection
    const auto ofTemperature = [&](double t) { const double s = soft(f, t); return t * (1.0 + s) / (f.muStatic + f.muDynamic * f.shearFloor * s); };
    double low = 0.0;
    for (int i = 0; i < kNodes; ++i)
    {
        const double u = static_cast<double>(i) / kNodes, w = kHalf * u / (1.0 - u);
        double high = std::max(1.0, 2.0 * low);
        while (ofTemperature(high) < w) high *= 2.0;
        double from = low;
        for (int j = 0; j < 60; ++j)
        {
            const double middle = 0.5 * (from + high);
            (ofTemperature(middle) < w ? from : high) = middle;
        }
        low = from;
        const double s = soft(f, 0.5 * (from + high));
        m_table[static_cast<std::size_t>(i)] = (f.muStatic + f.muDynamic * f.shearFloor * s) / (1.0 + f.shearFloor * s);
    }
    m_table.back() = f.muDynamic;
}

ThermalFriction::ThermalFriction(const FrictionValues& values, std::shared_ptr<const SteadyFriction> steady, double rate)
    : m_values(values), m_steady(std::move(steady)), m_dt(1.0 / rate)
{
}

double ThermalFriction::residual(const Pass& p, double x, double* slope) const
{
    // x − x_old − σ₀ dt v (1 − α |x| / x_ss), Eq. (9) to (14)
    const double v = p.c - p.k * x, a = m_values.stiffness * m_dt;
    const double ax = std::abs(x);
    if (v * x <= 0.0 || ax <= p.elastic)
    {
        if (slope != nullptr) *slope = 1.0 + a * p.k;
        return x - m_x - a * v;
    }
    const double av = std::abs(v), root = std::sqrt(av), conductance = p.perRoot * root + m_values.heatLoss;
    const double w = av / conductance;
    double perW = 0.0;
    const double steady = p.shear * m_steady->at(w, perW);
    double alpha = 1.0, perX = 0.0, perSteady = 0.0;
    if (ax < steady)
    {
        // α rises as a sine from the elastic end to the steady deflection
        const double width = steady - p.elastic;
        if (width > 0.0)
        {
            const double angle = std::numbers::pi * ((ax - 0.5 * (steady + p.elastic)) / width);
            alpha = 0.5 * (std::sin(angle) + 1.0);
            const double turn = 0.5 * std::numbers::pi * std::cos(angle) / width;
            perX = turn;
            perSteady = -turn * (ax - p.elastic) / width;
        }
    }
    const double share = ax / steady;
    if (slope != nullptr)
    {
        // d x_ss / d|v|; d|v| / dx = −k sgn(v), and x has the sign of v here
        const double sign = v > 0.0 ? 1.0 : -1.0;
        const double steadyPerV = p.shear * perW * (conductance - 0.5 * p.perRoot * root) / (conductance * conductance);
        const double steadyPerX = -p.k * sign * steadyPerV;
        const double shrink = alpha * share;
        const double shrinkPerX = (perX * sign + perSteady * steadyPerX) * share + alpha * (sign / steady - share / steady * steadyPerX);
        *slope = 1.0 + a * p.k * (1.0 - shrink) + a * v * shrinkPerX;
    }
    return x - m_x - a * v * (1.0 - alpha * share);
}

double ThermalFriction::solve(const Pass& p, double start)
{
    constexpr double kTolerance = 1e-10;
    double x = start, last = 1e30;
    for (int i = 0; i < 12; ++i)
    {
        double slope = 0.0;
        const double r = residual(p, x, &slope);
        if (!(slope > 0.0)) break;
        const double change = r / slope;
        if (std::abs(change) > 0.5 * last && i > 3) break;
        last = std::abs(change);
        x -= change;
        if (last < kTolerance) return x;
    }
    // the root next to the start: outward until the sign changes, then regula falsi (Illinois)
    ++m_searches;
    double a = start, ra = residual(p, a, nullptr);
    if (ra == 0.0) return a;
    double step = ra > 0.0 ? -1e-3 : 1e-3, b = a, rb = ra;
    for (int i = 0; i < 60; ++i)
    {
        b = a + step;
        rb = residual(p, b, nullptr);
        if (ra * rb <= 0.0) break;
        a = b, ra = rb;
        step *= 1.5;
    }
    int side = 0;
    for (int i = 0; i < 80 && std::abs(b - a) > kTolerance; ++i)
    {
        x = (a * rb - b * ra) / (rb - ra);
        const double r = residual(p, x, nullptr);
        if (r == 0.0) return x;
        if (r * rb > 0.0)
        {
            b = x, rb = r;
            if (side == -1) ra *= 0.5;
            side = -1;
        }
        else
        {
            a = x, ra = r;
            if (side == 1) rb *= 0.5;
            side = 1;
        }
    }
    return x;
}

double ThermalFriction::step(double bow, double free, double admittance, double normal)
{
    const FrictionValues& f = m_values;
    if (!(normal > 0.0))
    {
        // the bow is off the string: the contact is new when it comes back
        m_x = m_temperature = m_hair = m_hairSpeed = 0.0;
        m_relative = bow - free;
        return 0.0;
    }
    // the hair: m q″ = −k q − r q′ − f, backward Euler
    const double mass = f.hairWidth * f.hairMass, spring = f.hairWidth * f.hairStiffness, damping = f.hairWidth * f.hairDamping;
    const double inertia = mass + m_dt * damping + m_dt * m_dt * spring;
    const double hairFree = (mass * m_hairSpeed - m_dt * spring * m_hair) / inertia;
    Pass p;
    p.c = bow + hairFree - free;
    p.k = normal * (admittance + m_dt / inertia);
    p.perRoot = f.heatByMotion / std::sqrt(normal / f.hairWidth);
    double temperature = m_temperature, x = m_x, v = 0.0;
    for (int pass = 0; pass < 2; ++pass)
    {
        const double s = soft(f, temperature);
        p.shear = (1.0 + f.shearFloor * s) / (1.0 + s);
        p.elastic = f.breakaway * p.shear * f.muDynamic;
        x = solve(p, x);
        v = p.c - p.k * x;
        const double slip = v - (x - m_x) / (f.stiffness * m_dt);
        const double conductance = p.perRoot * std::sqrt(std::abs(v)) + f.heatLoss;
        temperature = (m_temperature + m_dt * std::max(0.0, x * slip) / f.heatCapacity) / (1.0 + m_dt * conductance / f.heatCapacity);
    }
    m_x = x;
    m_temperature = temperature;
    const double force = normal * x;
    m_hairSpeed = hairFree - m_dt / inertia * force;
    m_hair += m_dt * m_hairSpeed;
    m_relative = v;
    return force;
}

}  // namespace lumi::core_models::bow
