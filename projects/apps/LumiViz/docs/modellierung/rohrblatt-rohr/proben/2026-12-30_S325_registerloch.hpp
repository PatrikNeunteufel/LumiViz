/**
 * 37-5 (S325): the bore split at the register hole, the hole a node with mass, resistance and the loss of the jet.
 *
 * Above the hole a two-port (scattering against the wave impedance at the input, Z1, and at the hole, Z2), below it the
 * reflection of the rest (a cone: with its mass). Flow U out of the hole:
 *   M dU/dt + R U + k rho/S^2 |U| U = p,   k = K_h / 1.2004
 * K_h = 0.5 for sharp edges, after Dalmont et al. 2002 as given by Szwarcberg et al. 2024 (arXiv 2404.07540) Eq. 11: a resistance
 * K_h rho v_rms per area; 1.2004 = sqrt(2) 8/(3 pi) makes the quadratic law lose the same at the fundamental of a sine.
 * M and R from the linear matrix of the hole at 400 Hz. The small series term of the hole is left out.
 */
#pragma once

#include "2026-12-30_S325_zeitschritt.hpp"

namespace bench
{

struct HoleFilters
{
    double z1 = 0.0, z2 = 0.0;
    std::vector<double> s11, s12, s21, s22;
    TubeFilters below;
    double mass = 0.0, resistance = 0.0, area = 0.0;
};

/// The part of the bore from `from` to `to`, holes included, positions counted from its start.
inline Bore part(const Bore& b, double from, double to)
{
    Bore o = b;
    o.sections.clear();
    o.holes.clear();
    o.inputVolumeM3 = 0.0;
    double x = 0.0;
    for (const Section& s : b.sections)
    {
        const double a = std::max(from, x), e = std::min(to, x + s.lengthM);
        if (e > a + 1e-9)
        {
            Section n = s;
            n.lengthM = e - a;
            n.radiusInM = s.radiusInM + (s.radiusOutM - s.radiusInM) * (a - x) / s.lengthM;
            n.radiusOutM = s.radiusInM + (s.radiusOutM - s.radiusInM) * (e - x) / s.lengthM;
            o.sections.push_back(n);
        }
        x += s.lengthM;
    }
    for (ToneHole h : b.holes)
        if (h.positionM > from && h.positionM < to)
        {
            h.positionM -= from;
            o.holes.push_back(h);
        }
    return o;
}

inline std::size_t registerHole(const Bore& b)
{
    std::size_t best = b.holes.size();
    for (std::size_t i = 0; i < b.holes.size(); ++i)
        if (b.holes[i].open && (best == b.holes.size() || b.holes[i].positionM < b.holes[best].positionM)) best = i;
    return best;
}

inline HoleFilters holeFilters(const Bore& bore, std::size_t hole, int rate, const Air& air, std::size_t taps, std::size_t shortTaps, const Reference& below = {},
                               std::size_t n = kN / 2)
{
    const ToneHole h = bore.holes[hole];
    const Bore up = part(bore, 0.0, h.positionM), down = part(bore, h.positionM, 1e9);
    HoleFilters f;
    f.z1 = waveImpedance(up, air);
    f.z2 = waveImpedance(down, air);
    std::vector<Complex> s[4];
    for (auto& v : s) v.resize(n / 2 + 1);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const double hz = std::max(0.5, static_cast<double>(k) * rate / static_cast<double>(n));
        const ChainMatrix m = chainMatrix(up, hz, air);
        const Complex den = m.a * f.z2 + m.b + m.c * f.z1 * f.z2 + m.d * f.z1;
        const double x = static_cast<double>(k) / static_cast<double>(n / 2), fade = x > 0.9 ? 0.5 + 0.5 * std::cos(kPi * (x - 0.9) / 0.1) : 1.0;
        s[0][k] = fade * (m.a * f.z2 + m.b - m.c * f.z1 * f.z2 - m.d * f.z1) / den;
        s[1][k] = fade * 2.0 * f.z1 / den;
        s[2][k] = fade * 2.0 * f.z2 / den;
        s[3][k] = fade * (-m.a * f.z2 + m.b - m.c * f.z1 * f.z2 + m.d * f.z1) / den;
    }
    for (auto& v : s) v[0] = v[0].real(), v[n / 2] = v[n / 2].real();
    f.s11 = fixedFir(s[0], n, shortTaps);
    f.s12 = fixedFir(s[1], n, shortTaps);
    f.s21 = fixedFir(s[2], n, shortTaps);
    f.s22 = fixedFir(s[3], n, shortTaps);
    f.s12[0] = 0.0;
    f.below = tubeFilters(down, rate, air, taps, 0, n, below);
    ToneHole open = h;
    open.open = true;
    const ChainMatrix m = toneHoleMatrix(open, radiusAt(bore, h.positionM), 400.0, air);
    const Complex z = 1.0 / m.c;
    f.mass = z.imag() / (2.0 * kPi * 400.0);
    f.resistance = z.real();
    f.area = kPi * h.radiusM * h.radiusM;
    return f;
}

/// The tube with the hole as a node; `opensAt`: the hole is closed until this sample.
class HoleTube
{
public:
    HoleTube(const HoleFilters& f, int rate, const Air& air, double kh = 0.5, std::size_t opensAt = 0)
        : m_f(f), m_below(f.below), m_a1(f.s11.size() + 1), m_a2(f.s11.size() + 1), m_step(1.0 / rate), m_k(kh / 1.2004 * air.density / (f.area * f.area)),
          m_opensAt(opensAt)
    {
    }
    [[nodiscard]] double previous() const { return 2.0 * m_past1 / (1.0 - m_f.s11[0]); }
    [[nodiscard]] double passThrough() const { return m_f.z1 * (1.0 + m_f.s11[0]) / (1.0 - m_f.s11[0]); }
    [[nodiscard]] double inertance() const { return 0.0; }
    [[nodiscard]] double largestVelocity() const { return m_fastest; }
    double after(double u)
    {
        const std::size_t n = m_f.s11.size();
        m_a1.push((m_past1 + m_f.z1 * u) / (1.0 - m_f.s11[0]));
        const double b = dotProduct(m_f.s21.data(), m_a1.data(), n) + m_past2, s0 = m_f.s22[0];
        // what the node sees: p = p0 - d U
        const double yUp = (1.0 - s0) / ((1.0 + s0) * m_f.z2), yDown = 1.0 / m_below.passThrough();
        const double yMass = m_below.inertance() > 0.0 ? 0.5 * m_step / m_below.inertance() : 0.0;
        const double d = 1.0 / (yUp + yDown + yMass);
        const double p0 = d * (2.0 * b / (m_f.z2 * (1.0 + s0)) + m_below.previous() * yDown - m_massFlow - yMass * m_p);
        if (m_count >= m_opensAt)
        {
            const double lead = m_f.mass / m_step;
            const double x = (lead - 0.5 * m_f.resistance) * m_u + 0.5 * (p0 + m_p), e = lead + 0.5 * m_f.resistance + 0.5 * d;
            const double v = m_k > 0.0 ? (-e + std::sqrt(e * e + 4.0 * m_k * std::abs(x))) / (2.0 * m_k) : std::abs(x) / e;
            m_u = x >= 0.0 ? v : -v;
            m_fastest = std::max(m_fastest, v / m_f.area);
        }
        const double p = p0 - d * m_u;
        m_massFlow += yMass * (p + m_p);
        m_p = p;
        m_below.after((p - m_below.previous()) * yDown);
        m_a2.push((p - b) / (1.0 + s0));
        m_past1 = dotProduct(m_f.s11.data() + 1, m_a1.data(), n - 1) + dotProduct(m_f.s12.data() + 1, m_a2.data(), n - 1);
        m_past2 = dotProduct(m_f.s22.data() + 1, m_a2.data(), n - 1);
        ++m_count;
        return 0.0;
    }

private:
    HoleFilters m_f;
    ReflectionTube m_below;
    History m_a1, m_a2;
    double m_step, m_k;
    std::size_t m_opensAt, m_count = 0;
    double m_past1 = 0.0, m_past2 = 0.0, m_p = 0.0, m_u = 0.0, m_massFlow = 0.0, m_fastest = 0.0;
};

}  // namespace bench
