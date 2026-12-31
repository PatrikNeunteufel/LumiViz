/**
 * @file Reed.cpp
 * @brief Class 8: the reed under the lip and its time step against the tube (derivation in the header)
 */
#include "InstrumentModels/woodwind/Reed.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace lumi::core_models::woodwind
{

namespace
{

constexpr double kTongueStiffness = 2.0e8;  // [Pa/m], stiff against every reed
constexpr int kMostSteps = 40;

struct Force
{
    double value = 0.0, slope = 0.0;
};

/// The contact between depth `a` one sample ago and depth `b` one sample ahead, s = b − a without the clipping at 0.
Force contactForce(double k, double a, double b, double s)
{
    if (a <= 0.0 && b <= 0.0) return {};
    if (a > 0.0 && b > 0.0) return {k * (a * a + a * b + b * b) / 3.0, k * (a + 2.0 * b) / 3.0};
    const double p = std::max(a, 0.0), q = std::max(b, 0.0);
    const double f = k * (q * q * q - p * p * p) / (3.0 * s);
    return {f, (k * q * q - f) / s};
}

/// The mean of max(h, 0) between h − v and h + v.
double meanOpening(double h, double v)
{
    if (std::abs(v) < 1e-12) return std::max(0.0, h);
    const double p = std::max(0.0, h + v), q = std::max(0.0, h - v);
    return (p * p - q * q) / (4.0 * v);
}

}  // namespace

Reed reedUnder(const ReedShape& shape, const Lip& lip)
{
    Reed r;
    r.areaM2 = shape.areaM2;
    r.widthM = shape.widthM;
    r.openingM = lip.openingM;
    r.stiffness = lip.closingPressurePa / lip.openingM;
    r.contact = shape.contact;
    r.contactGapM = std::min(shape.contactGapM, 0.6 * lip.openingM);
    r.contactDamping = shape.contactDamping;
    if (shape.twoBlades)
    {
        r.stiffness /= 1.5;
        r.contactGapM = 0.6 * lip.openingM;
        r.contact = lip.closingPressurePa / 3.0 / (r.contactGapM * r.contactGapM);
    }
    const double w = 2.0 * std::numbers::pi * lip.resonanceHz;
    r.mass = r.stiffness / (w * w);
    r.resistance = lip.damping * std::sqrt(r.stiffness * r.mass);
    return r;
}

double equivalentVolume(const Reed& reed, const Air& air) { return reed.areaM2 / reed.stiffness * air.density * air.speedOfSound * air.speedOfSound; }

ReedRun::ReedRun(const Reed& reed, double volumeM3, const Air& air, Pipe pipe)
    : m_pipe(std::move(pipe)), m_air(air), m_step(1.0 / m_pipe.rate()), m_volumeM3(volumeM3)
{
    setReed(reed);
}

void ReedRun::setReed(const Reed& reed)
{
    m_reed = reed;
    m_flowPerRoot = reed.widthM * std::sqrt(2.0 / m_air.density);
    const double left = std::max(0.0, m_volumeM3 - equivalentVolume(reed, m_air));
    m_yVolume = 2.0 * left / (m_air.density * m_air.speedOfSound * m_air.speedOfSound * m_step);
}

void ReedRun::close() { m_y = m_y1 = m_reed.openingM; }

void ReedRun::pull(double depthM) { m_y = m_y1 = -depthM; }

void ReedRun::beginChange(Pipe next)
{
    m_next.emplace(std::move(next));
    turn(0.0);
}

void ReedRun::turn(double part)
{
    m_gain = std::cos(0.5 * std::numbers::pi * part);
    m_nextGain = std::sin(0.5 * std::numbers::pi * part);
}

void ReedRun::endChange()
{
    if (!m_next) return;
    m_pipe = std::move(*m_next);
    m_next.reset();
    m_gain = 1.0, m_nextGain = 0.0, m_nextForward = 0.0;
}

double ReedRun::jetVelocity() const { return m_drop > 0.0 && opening() > 0.0 ? std::sqrt(2.0 * m_drop / m_air.density) : 0.0; }

double ReedRun::slitFlow() const { return std::copysign(m_flowPerRoot * m_meanOpening * std::sqrt(std::abs(m_drop)), m_drop); }

double ReedRun::step(double mouthPa, double tongueM, double jumpPa)
{
    const Reed& r = m_reed;
    const double h2 = 2.0 * m_step, inertia = r.mass / (m_step * m_step), begin = r.openingM - r.contactGapM;
    // the tube with the volume in parallel (trapezoidal rule): p = b + d·u
    const double pass = m_next ? m_gain * m_gain * m_pipe.passThrough() + m_nextGain * m_nextGain * m_next->passThrough() : m_pipe.passThrough();
    const double yPipe = 1.0 / pass;
    const double d = 1.0 / (yPipe + m_yVolume);
    const double past = (m_next ? m_gain * m_pipe.previous() + m_nextGain * m_next->previous() : m_pipe.previous()) - jumpPa;
    const double b = d * (past * yPipe + m_yVolume * m_p + m_volumeFlow);
    // s = y⁺ − y⁻:  a·s + c + contact − tongue = Δp,  Δp + e·√|Δp|·sign = x − g·s
    const double depth = std::max(0.0, m_y - begin);
    const double a = inertia + (r.resistance + r.contact * depth * depth * r.contactDamping) / h2;
    const double c = 2.0 * inertia * (m_y1 - m_y) + r.stiffness * m_y;
    m_meanOpening = meanOpening(r.openingM - m_y, m_y1 - m_y);
    const double e = d * m_flowPerRoot * m_meanOpening, g = d * r.areaM2 / h2, x = mouthPa - b;
    const double full = 1.0 + g / a, x0 = x + g * c / a;
    const double root0 = (-e + std::sqrt(e * e + 4.0 * full * std::abs(x0))) / (2.0 * full);
    double dp = std::copysign(root0 * root0, x0), s = (dp - c) / a;
    if (std::max(m_y1, m_y1 + s) > begin || (tongueM > 0.0 && m_y1 + s < tongueM))
    {
        double low = -std::numeric_limits<double>::infinity(), high = -low;
        int n = 0;
        while (++n < kMostSteps)
        {
            const double z = x - g * s, root = 0.5 * (-e + std::sqrt(e * e + 4.0 * std::abs(z)));
            dp = std::copysign(root * root, z);
            const double slope = root > 0.0 ? 2.0 * root / (2.0 * root + e) : (e > 0.0 ? 0.0 : 1.0);
            const Force f = contactForce(r.contact, m_y1 - begin, m_y1 + s - begin, s);
            const double held = tongueM > 0.0 ? std::max(0.0, tongueM - m_y1 - s) : 0.0;
            const double miss = a * s + c + f.value - kTongueStiffness * held - dp;
            (miss > 0.0 ? high : low) = s;
            double change = -miss / (a + f.slope + (held > 0.0 ? kTongueStiffness : 0.0) + g * slope);
            const bool done = std::abs(change) < 1e-9 * r.openingM;
            if (!done && !(s + change > low && s + change < high)) change = 0.5 * (low + high) - s;  // the side left before is known: both finite
            s += change;
            if (done) break;
        }
        m_mostSteps = std::max(m_mostSteps, n);
        const double z = x - g * s, root = 0.5 * (-e + std::sqrt(e * e + 4.0 * std::abs(z)));
        dp = std::copysign(root * root, z);
    }
    const double p = mouthPa - dp;
    m_volumeFlow = m_yVolume * (p - m_p) - m_volumeFlow;
    m_p = p;
    m_drop = dp;
    const double flow = (p - past) * yPipe;
    const double forward = m_pipe.after(m_next ? m_gain * flow : flow);
    if (m_next) m_nextForward = m_next->after(m_nextGain * flow);
    m_y1 += s;
    std::swap(m_y, m_y1);
    return forward;
}

}  // namespace lumi::core_models::woodwind
