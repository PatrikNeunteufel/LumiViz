/**
 * @file Tube.cpp
 * @brief Common: input impedance of a bore, its modes, the tube core in the time domain
 *
 * Truncated cones are computed as a staircase of short cylinders (steps of at most 1 mm, radius at the middle of the
 * step) — this avoids the cone formula from memory; the step is so fine that the peaks shift by less than 10⁻³
 * when the step is halved (test).
 */
#include "InstrumentModels/common/Tube.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::core_models
{

namespace
{

constexpr double kStepM = 1e-3;

struct Chain
{
    Complex a{1.0, 0.0}, b{0.0, 0.0}, c{0.0, 0.0}, d{1.0, 0.0};
};

/// The matrix of a cylinder (radius r, length l) at ω.
Chain cylinder(double r, double l, double omega, const Air& air, bool losses)
{
    const double area = std::numbers::pi * r * r;
    const double zc = air.density * air.speedOfSound / area;
    const double k = omega / air.speedOfSound;
    Complex gamma(0.0, k);
    if (losses && omega > 0.0)
    {
        const double rv = r * std::sqrt(omega * air.density / air.viscosity);
        const double eps = (1.0 + (air.gamma - 1.0) / std::sqrt(air.prandtl)) / (std::sqrt(2.0) * rv);
        gamma = Complex(0.0, k) * (1.0 + Complex(1.0, -1.0) * eps);
    }
    const Complex ch = std::cosh(gamma * l);
    const Complex sh = std::sinh(gamma * l);
    return {ch, zc * sh, sh / zc, ch};
}

Chain times(const Chain& x, const Chain& y)
{
    return {x.a * y.a + x.b * y.c, x.a * y.b + x.b * y.d, x.c * y.a + x.d * y.c, x.c * y.b + x.d * y.d};
}

}  // namespace

double passThroughFrom(const std::vector<ImpedanceMode>& modes, double rate)
{
    // the impulse response jumps to Σ C_n at t = 0; when sampled, half of the jump counts (as in the trapezoidal rule)
    // — otherwise the core would come out about 10 % too high for Z(ω) between the peaks (test)
    double d = 0.0;
    for (const ImpedanceMode& m : modes) d += m.peak * 2.0 * std::numbers::pi * m.hz / m.q;
    return 0.5 * d / rate;
}

double length(const Bore& b)
{
    double l = 0.0;
    for (const Section& a : b.sections) l += a.lengthM;
    return l;
}

Air airAt(double celsius)
{
    const double dt = celsius - 26.85;
    Air l;
    l.speedOfSound = 347.23 * (1.0 + 0.00166 * dt);
    l.density = 1.1769 * (1.0 - 0.00335 * dt);
    l.viscosity = 1.846e-5 * (1.0 + 0.0025 * dt);
    const double rootPr = 0.8410 * (1.0 - 0.0002 * dt);
    l.prandtl = rootPr * rootPr;
    l.gamma = 1.4017 * (1.0 - 0.00002 * dt);
    return l;
}

double waveImpedance(const Bore& b, const Air& air)
{
    if (b.sections.empty()) return 0.0;
    const double r = b.sections.front().radiusInM;
    return air.density * air.speedOfSound / (std::numbers::pi * r * r);
}

Complex wavenumber(double radiusM, double hz, const Air& air, bool losses)
{
    const double omega = 2.0 * std::numbers::pi * hz;
    const double k = omega / air.speedOfSound;
    if (!losses || omega <= 0.0) return Complex(0.0, k);
    const double rv = radiusM * std::sqrt(omega * air.density / air.viscosity);
    const double eps = (1.0 + (air.gamma - 1.0) / std::sqrt(air.prandtl)) / (std::sqrt(2.0) * rv);
    return Complex(0.0, k) * (1.0 + Complex(1.0, -1.0) * eps);
}

ChainMatrix chainMatrix(const Bore& b, double hz, const Air& air)
{
    const double omega = 2.0 * std::numbers::pi * hz;
    Chain chain;
    for (const Section& a : b.sections)
    {
        const int steps = a.radiusInM == a.radiusOutM ? 1 : std::max(1, static_cast<int>(std::ceil(a.lengthM / kStepM)));
        const double l = a.lengthM / steps;
        for (int s = 0; s < steps; ++s)
        {
            const double t = (s + 0.5) / steps;
            const double r = a.radiusInM + t * (a.radiusOutM - a.radiusInM);
            chain = times(chain, cylinder(r, l, omega, air, b.losses));
        }
    }
    return {chain.a, chain.b, chain.c, chain.d};
}

Complex terminationImpedance(const Bore& b, double hz, const Air& air)
{
    if (b.end == Termination::Closed) return Complex(1e300, 0.0);
    if (b.end == Termination::Ideal || b.sections.empty()) return Complex(0.0, 0.0);
    const double omega = 2.0 * std::numbers::pi * hz;
    const double r = b.sections.back().radiusOutM;
    const double zc = air.density * air.speedOfSound / (std::numbers::pi * r * r);
    const double ka = omega / air.speedOfSound * r;
    Complex rad = zc * Complex(ka * ka / 4.0, 0.6133 * ka);
    if (b.end == Termination::Unflanged)
    {
        // Silva et al. 2009 tab. 1 (header of Tube.hpp)
        const double x = ka * ka;
        const double magnitude = (1.0 + 0.800 * x) / (1.0 + 1.300 * x + 0.266 * x * x + 0.0263 * x * x * x);
        const double la = 0.6133 * (1.0 + 0.0599 * x) / (1.0 + 0.238 * x - 0.0153 * x * x + 0.00150 * x * x * x);
        const Complex refl = -magnitude * std::exp(Complex(0.0, -2.0 * ka * la));
        rad = zc * (1.0 + refl) / (1.0 - refl);
    }
    if (b.latticeLimitHz > 0.0)
    {
        const double x8 = std::pow(hz / b.latticeLimitHz, 8.0);
        const double w = x8 / (1.0 + x8);
        rad = (1.0 - w) * rad + w * zc;
    }
    if (b.muteHz <= 0.0) return rad;
    // the mute: the radiation of the remaining area in parallel with the Helmholtz branch
    const Complex zr = rad / std::max(1e-6, b.muteRemainder);
    const double w0 = 2.0 * std::numbers::pi * b.muteHz;
    const Complex zd = zc * Complex(1.0 / b.muteQ, omega / w0 - w0 / std::max(omega, 1e-9));
    return zr * zd / (zr + zd);
}

Complex inputImpedance(const Bore& b, double hz, const Air& air)
{
    if (b.sections.empty()) return Complex(0.0, 0.0);
    const ChainMatrix k = chainMatrix(b, hz, air);
    // the termination
    if (b.end == Termination::Closed) return k.a / k.c;  // U = 0 am Ende
    if (b.end == Termination::Ideal) return k.b / k.d;        // p = 0 am Ende
    const Complex zl = terminationImpedance(b, hz, air);
    return (k.a * zl + k.b) / (k.c * zl + k.d);
}

std::vector<ImpedanceMode> impedanceModes(const Bore& b, double toHz, bool admittance, double stepHz, const Air& air)
{
    return modesFromMagnitude(
        [&](double f) {
            const Complex z = inputImpedance(b, f, air);
            return admittance ? 1.0 / std::abs(z) : std::abs(z);
        },
        stepHz, toHz, stepHz);
}

std::vector<ImpedanceMode> modesFromMagnitude(const std::function<double(double)>& magnitude, double fromHz, double toHz, double stepHz,
                                         std::size_t maximum)
{
    std::vector<ImpedanceMode> modes;
    double f0 = fromHz, f1 = fromHz + stepHz;
    double y0 = magnitude(f0), y1 = magnitude(f1);
    for (double f2 = fromHz + 2 * stepHz; f2 <= toHz; f2 += stepHz)
    {
        const double y2 = magnitude(f2);
        if (y1 > y0 && y1 >= y2)
        {
            // Golden section on [f0, f2]
            double a = f0, c = f2;
            const double g = 0.5 * (std::sqrt(5.0) - 1.0);
            double x1 = c - g * (c - a), x2 = a + g * (c - a);
            double v1 = magnitude(x1), v2 = magnitude(x2);
            while (c - a > 1e-6)
            {
                if (v1 > v2)
                {
                    c = x2;
                    x2 = x1;
                    v2 = v1;
                    x1 = c - g * (c - a);
                    v1 = magnitude(x1);
                }
                else
                {
                    a = x1;
                    x1 = x2;
                    v1 = v2;
                    x2 = a + g * (c - a);
                    v2 = magnitude(x2);
                }
            }
            const double fm = 0.5 * (a + c);
            const double ym = magnitude(fm);
            // the half-power width: |Z| = peak/√2 left and right (bisected)
            const auto boundary = [&](double direction) {
                double inner = fm, outer = fm;
                double step = fm * 1e-3;
                while (magnitude(outer) > ym / std::sqrt(2.0) && std::abs(outer - fm) < 0.5 * fm)
                {
                    inner = outer;
                    outer += direction * step;
                    step *= 1.5;
                }
                for (int i = 0; i < 80; ++i)
                {
                    const double m = 0.5 * (inner + outer);
                    if (magnitude(m) > ym / std::sqrt(2.0))
                        inner = m;
                    else
                        outer = m;
                }
                return 0.5 * (inner + outer);
            };
            const double width = boundary(1.0) - boundary(-1.0);
            modes.push_back({fm, width > 0.0 ? fm / width : 1e6, ym});
            if (maximum > 0 && modes.size() >= maximum) break;
        }
        f0 = f1;
        y0 = y1;
        f1 = f2;
        y1 = y2;
    }
    return modes;
}

TubeCore::TubeCore(const std::vector<ImpedanceMode>& modes, double rate) : m_rate(rate)
{
    set(modes, m_pol, m_weight);
    m_state.assign(m_pol.size(), Complex(0.0, 0.0));
    m_passThrough = passThroughFrom(modes, rate);
}

void TubeCore::set(const std::vector<ImpedanceMode>& modes, std::vector<Complex>& pol, std::vector<Complex>& weight) const
{
    pol.clear();
    weight.clear();
    const double dt = 1.0 / m_rate;
    for (const ImpedanceMode& m : modes)
    {
        const double wn = 2.0 * std::numbers::pi * m.hz;
        const double beta = wn / m.q;
        const double wd = std::sqrt(std::max(1e-12, wn * wn - 0.25 * beta * beta));
        const Complex lambda(-0.5 * beta, wd);
        const double c = m.peak * beta;  // C_n = Z_max·ω_n/Q_n
        const Complex r = c * lambda / Complex(0.0, 2.0 * wd);
        pol.push_back(std::exp(lambda * dt));
        weight.push_back(r * dt);
    }
}

double TubeCore::output(const std::vector<Complex>& weights) const
{
    double p = 0.0;
    for (std::size_t i = 0; i < m_state.size() && i < weights.size(); ++i) p += 2.0 * (weights[i] * m_state[i]).real();
    return p;
}

double TubeCore::previous() const
{
    double p = 0.0;
    for (const Complex& z : m_state) p += 2.0 * z.real();
    return p;
}

void TubeCore::after(double flow)
{
    if (m_fade > 0)
    {
        const double t = 1.0 - static_cast<double>(m_fade - 1) / m_fadeSteps;
        for (std::size_t i = 0; i < m_pol.size(); ++i)
        {
            m_pol[i] = m_polStart[i] + t * (m_targetPole[i] - m_polStart[i]);
            m_weight[i] = m_startWeight[i] + t * (m_targetWeight[i] - m_startWeight[i]);
        }
        --m_fade;
    }
    for (std::size_t i = 0; i < m_state.size(); ++i) m_state[i] = m_pol[i] * (m_state[i] + m_weight[i] * flow);
}

void TubeCore::fadeTo(const std::vector<ImpedanceMode>& modes, int steps)
{
    std::vector<Complex> pol, weight;
    set(modes, pol, weight);
    m_passThrough = passThroughFrom(modes, m_rate);
    if (pol.size() != m_pol.size() || steps <= 0)
    {
        m_pol = pol;
        m_weight = weight;
        m_state.resize(m_pol.size(), Complex(0.0, 0.0));
        m_fade = 0;
        return;
    }
    m_polStart = m_pol;
    m_startWeight = m_weight;
    m_targetPole = pol;
    m_targetWeight = weight;
    m_fade = steps;
    m_fadeSteps = steps;
}

double cylinderPeakHz(double lengthM, int n, bool openEnd, const Air& air)
{
    return openEnd ? (2.0 * n - 1.0) * air.speedOfSound / (4.0 * lengthM) : n * air.speedOfSound / (2.0 * lengthM);
}

}  // namespace lumi::core_models
