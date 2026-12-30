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
#include <utility>

namespace lumi::core_models
{

namespace
{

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

/// The wavenumber of the chimney of a hole or of the bore.
Complex gammaOf(double r, double omega, const Air& air, bool losses)
{
    const double k = omega / air.speedOfSound;
    if (!losses || omega <= 0.0) return Complex(0.0, k);
    const double rv = r * std::sqrt(omega * air.density / air.viscosity);
    const double eps = (1.0 + (air.gamma - 1.0) / std::sqrt(air.prandtl)) / (std::sqrt(2.0) * rv);
    return Complex(0.0, k) * (1.0 + Complex(1.0, -1.0) * eps);
}

/// The matrix of a tone hole (file header of Tube.hpp).
Chain toneHole(const ToneHole& hole, double boreRadius, double omega, const Air& air, bool losses)
{
    if (omega <= 0.0 || hole.radiusM <= 0.0 || boreRadius <= 0.0) return {};
    const double r = hole.radiusM;
    const double k = omega / air.speedOfSound;
    const double d = r / boreRadius;
    const double area = std::numbers::pi * boreRadius * boreRadius;
    const double zch = air.density * air.speedOfSound / (std::numbers::pi * r * r);
    const double hm = r * d / 8.0 * (1.0 + 0.207 * d * d * d);
    const double hs = r * (0.82 - 0.193 * d - 1.09 * d * d + 1.27 * d * d * d - 0.71 * d * d * d * d);
    const double h = hole.chimneyM + hm;
    const double th = std::tanh(1.84 * h / r);
    const double la = -r * d * d / (1.78 * (hole.open ? th : 1.0 / th) + 0.940 + 0.540 * d + 0.285 * d * d);
    const Complex gammaH = gammaOf(r, omega, air, losses) * h;
    Complex branch;
    if (hole.open)
    {
        const double x = 0.77 * k * r;
        const double flange = hole.outerRadiusM > 0.0 ? 0.822 - 0.47 * std::pow(std::min(1.0, r / hole.outerRadiusM), 0.8)
                                                      : 0.822 * (1.0 + x) / (1.0 + x + x * x);
        const double hr = r * flange + hole.mouthExtraM;
        branch = zch * std::tanh(gammaH + Complex(0.25 * k * k * r * r, k * hr));
    }
    else
    {
        branch = zch / std::tanh(gammaH);
        if (losses && hole.padAbsorption > 0.0)
        {
            constexpr double kFullFromHz = 250.0;
            const double hz = omega / (2.0 * std::numbers::pi);
            branch = 1.0 / (1.0 / branch + hole.padAbsorption * std::min(hz / kFullFromHz, 1.0) / zch);
        }
    }
    const Complex zs = branch + Complex(0.0, zch * k * hs);
    const Complex za(0.0, omega * air.density * la / area);
    const Complex quarter = za / (4.0 * zs);
    const Complex n = 1.0 - quarter;
    return {(1.0 + quarter) / n, za / n, 1.0 / (zs * n), (1.0 + quarter) / n};
}

/// Calls `visit(matrix, hole)` for every element from the input to the end; hole = −1 for a piece of the bore.
template <typename Visit>
void forEachElement(const Bore& b, double omega, const Air& air, Visit&& visit)
{
    const auto piece = [&](const Section& a, double from, double to) {
        // a whole section keeps the arithmetic of the bore without holes, bit for bit
        const bool whole = from <= 0.0 && to >= a.lengthM;
        const double total = whole ? a.lengthM : to - from;
        if (!whole && total <= 0.0) return;
        const int steps = a.radiusInM == a.radiusOutM ? 1 : std::max(1, static_cast<int>(std::ceil(total / b.stepM)));
        const double l = total / steps;
        for (int s = 0; s < steps; ++s)
        {
            const double t = whole ? (s + 0.5) / steps : (from + (s + 0.5) * l) / a.lengthM;
            const double r = a.radiusInM + t * (a.radiusOutM - a.radiusInM);
            visit(cylinder(r, l, omega, air, b.losses), -1);
        }
    };
    std::size_t next = 0;
    double start = 0.0;
    for (std::size_t i = 0; i < b.sections.size(); ++i)
    {
        const Section& a = b.sections[i];
        const bool last = i + 1 == b.sections.size();
        double from = 0.0;
        while (next < b.holes.size() && (last || b.holes[next].positionM < start + a.lengthM))
        {
            const double at = std::clamp(b.holes[next].positionM - start, from, a.lengthM);
            piece(a, from, at);
            const double r = a.radiusInM + (a.lengthM > 0.0 ? at / a.lengthM : 0.0) * (a.radiusOutM - a.radiusInM);
            visit(toneHole(b.holes[next], r, omega, air, b.losses), static_cast<int>(next));
            from = at;
            ++next;
        }
        piece(a, from, a.lengthM);
        start += a.lengthM;
    }
}

/// `tubeResponse` with openings that load each other outside. Everything is linear in the flow at the end and the pressures e_i in
/// front of the openings: (p, u) are carried as rows over these unknowns from the end to the input, then e_i = Σ Z_ij·U_j is solved
/// together with p = 1 at the input.
TubeResponse coupledResponse(const Bore& b, double hz, const Air& air)
{
    const double omega = 2.0 * std::numbers::pi * hz, k = omega / air.speedOfSound;
    struct Opening
    {
        int hole;
        double place, radius;
    };
    std::vector<Opening> openings;
    for (std::size_t i = 0; i < b.holes.size(); ++i)
        if (b.holes[i].open) openings.push_back({static_cast<int>(i), b.holes[i].placeM >= 0.0 ? b.holes[i].placeM : b.holes[i].positionM, b.holes[i].radiusM});
    openings.push_back({-1, b.endPlaceM >= 0.0 ? b.endPlaceM : length(b), b.sections.back().radiusOutM});
    const std::size_t count = openings.size(), size = count + 1;  // unknowns: the flow at the end, then e_i

    // the bore between the open holes, each open hole as an element of its own
    std::vector<std::pair<Chain, int>> elements(1, {Chain{}, -1});
    forEachElement(b, omega, air, [&](const Chain& e, int hole) {
        if (hole >= 0 && b.holes[static_cast<std::size_t>(hole)].open)
        {
            elements.emplace_back(e, hole);
            elements.emplace_back(Chain{}, -1);
        }
        else elements.back().first = times(elements.back().first, e);
    });

    std::vector<Complex> p(size), u(size), flows(count * size);
    u[0] = 1.0;
    p[0] = terminationImpedance(b, hz, air);
    p[count] += 1.0;
    flows[(count - 1) * size] = 1.0;
    std::size_t open = count - 1;
    for (auto it = elements.rbegin(); it != elements.rend(); ++it)
    {
        const Chain& e = it->first;
        const bool hole = it->second >= 0;
        if (hole) --open;
        for (std::size_t c = 0; c < size; ++c)
        {
            const Complex behind = u[c], before = e.a * p[c] + e.b * u[c];
            u[c] = e.c * p[c] + e.d * u[c];
            p[c] = before;
            if (!hole) continue;
            if (c == open + 1)
            {
                // e stands in series with the branch of the hole, a T of the series terms (a − 1)/c and the branch 1/c
                u[c] -= e.c;
                p[c] -= e.a - 1.0;
            }
            flows[open * size + c] = u[c] - behind;
        }
    }

    const std::size_t width = size + 1;
    std::vector<Complex> a(size * width);
    for (std::size_t c = 0; c < size; ++c) a[c] = p[c];
    a[size] = 1.0;
    for (std::size_t i = 0; i < count; ++i)
    {
        Complex* row = a.data() + (i + 1) * width;
        row[i + 1] = 1.0;
        for (std::size_t j = 0; j < count; ++j)
        {
            if (j == i) continue;
            const double d = std::max(std::abs(openings[i].place - openings[j].place), openings[i].radius + openings[j].radius);
            const Complex z = std::polar(omega * air.density / (4.0 * std::numbers::pi * d), 0.5 * std::numbers::pi - k * d);
            for (std::size_t c = 0; c < size; ++c) row[c] -= z * flows[j * size + c];
        }
    }
    // Gauss with column pivots
    for (std::size_t c = 0; c < size; ++c)
    {
        std::size_t best = c;
        for (std::size_t r = c + 1; r < size; ++r)
            if (std::abs(a[r * width + c]) > std::abs(a[best * width + c])) best = r;
        if (best != c) std::swap_ranges(a.begin() + static_cast<std::ptrdiff_t>(c * width), a.begin() + static_cast<std::ptrdiff_t>((c + 1) * width),
                                        a.begin() + static_cast<std::ptrdiff_t>(best * width));
        for (std::size_t r = c + 1; r < size; ++r)
        {
            const Complex f = a[r * width + c] / a[c * width + c];
            for (std::size_t q = c; q < width; ++q) a[r * width + q] -= f * a[c * width + q];
        }
    }
    std::vector<Complex> x(size);
    for (std::size_t c = size; c-- > 0;)
    {
        Complex v = a[c * width + size];
        for (std::size_t q = c + 1; q < size; ++q) v -= a[c * width + q] * x[q];
        x[c] = v / a[c * width + c];
    }
    TubeResponse response;
    Complex in = 0.0;
    for (std::size_t c = 0; c < size; ++c) in += u[c] * x[c];
    for (std::size_t i = 0; i < count; ++i)
    {
        Complex f = 0.0;
        for (std::size_t c = 0; c < size; ++c) f += flows[i * size + c] * x[c];
        response.flows.push_back({openings[i].hole, openings[i].place, f});
    }
    response.impedance = 1.0 / (in + Complex(0.0, omega * b.inputVolumeM3 / (air.density * air.speedOfSound * air.speedOfSound)));
    return response;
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
    forEachElement(b, omega, air, [&](const Chain& element, int) { chain = times(chain, element); });
    return {chain.a, chain.b, chain.c, chain.d};
}

double radiusAt(const Bore& b, double positionM)
{
    double start = 0.0;
    for (const Section& a : b.sections)
    {
        if (positionM < start + a.lengthM)
            return a.radiusInM + std::max(0.0, positionM - start) / a.lengthM * (a.radiusOutM - a.radiusInM);
        start += a.lengthM;
    }
    return b.sections.empty() ? 0.0 : b.sections.back().radiusOutM;
}

ChainMatrix toneHoleMatrix(const ToneHole& hole, double boreRadiusM, double hz, const Air& air, bool losses)
{
    const Chain m = toneHole(hole, boreRadiusM, 2.0 * std::numbers::pi * hz, air, losses);
    return {m.a, m.b, m.c, m.d};
}

std::vector<OpeningFlow> openingFlows(const Bore& b, double hz, const Air& air) { return tubeResponse(b, hz, air).flows; }

TubeResponse tubeResponse(const Bore& b, double hz, const Air& air)
{
    TubeResponse response;
    std::vector<OpeningFlow>& out = response.flows;
    if (b.sections.empty() || hz <= 0.0) return response;
    if (b.openingsCoupled && b.end != Termination::Closed) return coupledResponse(b, hz, air);
    std::vector<std::pair<Chain, int>> elements;
    forEachElement(b, 2.0 * std::numbers::pi * hz, air, [&](const Chain& e, int hole) { elements.emplace_back(e, hole); });
    // from the end to the input with a flow of 1 at the end (closed: a pressure of 1), scaled at the end
    const bool closed = b.end == Termination::Closed;
    Complex u = closed ? 0.0 : 1.0;
    Complex p = closed ? Complex(1.0, 0.0) : terminationImpedance(b, hz, air);
    if (!closed) out.push_back({-1, b.endPlaceM >= 0.0 ? b.endPlaceM : length(b), u});
    for (auto it = elements.rbegin(); it != elements.rend(); ++it)
    {
        const Chain& e = it->first;
        const Complex before = e.a * p + e.b * u;
        const Complex flow = e.c * p + e.d * u;
        if (it->second >= 0)
        {
            const ToneHole& hole = b.holes[static_cast<std::size_t>(it->second)];
            if (hole.open) out.push_back({it->second, hole.placeM >= 0.0 ? hole.placeM : hole.positionM, flow - u});
        }
        p = before;
        u = flow;
    }
    for (OpeningFlow& f : out) f.flow /= p;
    std::reverse(out.begin(), out.end());
    const double compliance = b.inputVolumeM3 / (air.density * air.speedOfSound * air.speedOfSound);
    response.impedance = p / (u + Complex(0.0, 2.0 * std::numbers::pi * hz * compliance) * p);
    return response;
}

double radiatingFlow(const std::vector<OpeningFlow>& flows, double hz, const Air& air)
{
    const double k = 2.0 * std::numbers::pi * hz / air.speedOfSound;
    double sum = 0.0;
    for (std::size_t i = 0; i < flows.size(); ++i)
    {
        sum += std::norm(flows[i].flow);
        for (std::size_t j = 0; j < i; ++j)
        {
            const double x = k * std::abs(flows[i].placeM - flows[j].placeM);
            sum += 2.0 * (flows[i].flow * std::conj(flows[j].flow)).real() * (x > 1e-9 ? std::sin(x) / x : 1.0);
        }
    }
    return std::sqrt(std::max(0.0, sum));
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
    if (b.openingsCoupled && b.end != Termination::Closed && hz > 0.0) return coupledResponse(b, hz, air).impedance;
    const ChainMatrix k = chainMatrix(b, hz, air);
    const auto withVolume = [&](const Complex& z) {
        if (b.inputVolumeM3 <= 0.0) return z;
        const double compliance = b.inputVolumeM3 / (air.density * air.speedOfSound * air.speedOfSound);
        return z / (1.0 + Complex(0.0, 2.0 * std::numbers::pi * hz * compliance) * z);
    };
    // the termination
    if (b.end == Termination::Closed) return withVolume(k.a / k.c);  // U = 0 at the end
    if (b.end == Termination::Ideal) return withVolume(k.b / k.d);   // p = 0 at the end
    const Complex zl = terminationImpedance(b, hz, air);
    return withVolume((k.a * zl + k.b) / (k.c * zl + k.d));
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
