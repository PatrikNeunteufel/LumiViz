/**
 * @file WaveLoop.cpp
 * @brief Common: the loop of algorithm version 2 (derivation in the header of `WaveLoop.hpp`)
 */
#include "InstrumentModels/common/WaveLoop.hpp"

#include <cmath>
#include <numbers>

namespace lumi::core_models
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr std::size_t kRing = 1 << 15;  // 0.68 s at 48 kHz: longer than any delay
constexpr std::size_t kOutputRing = 1024;      // output ring of the running stretch: longer than look-ahead and half-width
constexpr int kKinkLookahead = 8;       // ticks beyond the half-width up to which edges are processed

/// Algorithm version 3 (SS1 a): r(x) = band-limited step − step and r2(x) = band-limited ramp − ramp, x in ticks,
/// |x| ≤ 16; Kaiser sinc with limit 0.4325 · rate (passband up to 0.365 · rate, 70 dB, β = 6.76), 512 positions per tick —
/// like the probe `proben/2026-12-14_S275_k1_schleife.hpp` (`BlepTable`).
class BlepTable
{
public:
    static constexpr int kPerStep = 512;
    static constexpr int kHalf = 16;

    BlepTable()
    {
        constexpr double fc = 0.4325, beta = 6.76;
        const int n = 2 * kHalf * kPerStep + 1;
        std::vector<double> h(static_cast<std::size_t>(n));
        const auto bessel = [](double x) {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 40; ++k)
            {
                term *= (x / (2.0 * k)) * (x / (2.0 * k));
                sum += term;
            }
            return sum;
        };
        double total = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double x = static_cast<double>(i - kHalf * kPerStep) / kPerStep;
            const double a = 2.0 * kPi * fc * x;
            const double sinc = std::abs(a) < 1e-12 ? 1.0 : std::sin(a) / a;
            const double u = x / kHalf;
            h[static_cast<std::size_t>(i)] = sinc * bessel(beta * std::sqrt(std::max(0.0, 1.0 - u * u))) / bessel(beta);
            total += h[static_cast<std::size_t>(i)];
        }
        m_step.resize(static_cast<std::size_t>(n));
        double runningSum = 0.0;
        for (int i = 0; i < n; ++i)
        {
            runningSum += 0.5 * h[static_cast<std::size_t>(i)] / total;
            m_step[static_cast<std::size_t>(i)] = runningSum;
            runningSum += 0.5 * h[static_cast<std::size_t>(i)] / total;
        }
        m_ramp.resize(static_cast<std::size_t>(n));
        double area = 0.0;
        for (int i = 0; i < n; ++i)
        {
            if (i > 0) area += 0.5 * (m_step[static_cast<std::size_t>(i - 1)] + m_step[static_cast<std::size_t>(i)]) / kPerStep;
            m_ramp[static_cast<std::size_t>(i)] = area;
        }
    }
    /// r(x) = band-limited step − step.
    [[nodiscard]] double velocityLevel(double x) const
    {
        const double pos = (x + kHalf) * kPerStep;
        if (pos <= 0.0 || pos >= static_cast<double>(m_step.size() - 1)) return 0.0;
        const auto i = static_cast<std::size_t>(pos);
        const double f = pos - static_cast<double>(i);
        return m_step[i] + (m_step[i + 1] - m_step[i]) * f - (x >= 0.0 ? 1.0 : 0.0);
    }
    /// r2(x) = band-limited ramp − max(0, x).
    [[nodiscard]] double ramp(double x) const
    {
        const double pos = (x + kHalf) * kPerStep;
        if (pos <= 0.0 || pos >= static_cast<double>(m_ramp.size() - 1)) return 0.0;
        const auto i = static_cast<std::size_t>(pos);
        const double f = pos - static_cast<double>(i);
        return m_ramp[i] + (m_ramp[i + 1] - m_ramp[i]) * f - std::max(0.0, x);
    }

private:
    std::vector<double> m_step, m_ramp;
};

const BlepTable& blepTable()
{
    static const BlepTable t;
    return t;
}

}  // namespace

Bore wholeBore(const SplitBore& g, double extraM)
{
    Bore b = g.rest;
    b.sections = g.input.sections;
    b.sections.push_back({g.cylinderLengthM + extraM, g.cylinderRadiusM, g.cylinderRadiusM});
    for (const Section& a : g.rest.sections) b.sections.push_back(a);
    b.origin = g.origin;
    return b;
}

InputTerm inputTerm(const Bore& input, double cylinderRadiusM, int rate, std::size_t taps, const Air& air)
{
    const std::size_t n = kFixedFft;
    const double zc = air.density * air.speedOfSound / (kPi * cylinderRadiusM * cylinderRadiusM);
    std::vector<Complex> xzz(n / 2 + 1), xzr(n / 2 + 1), xtu(n / 2 + 1), xrr(n / 2 + 1);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const double hz = std::max(1e-3, static_cast<double>(k) * rate / static_cast<double>(n));
        const ChainMatrix m = chainMatrix(input, hz, air);
        const Complex denominator = zc * m.c + m.d;
        xzz[k] = (zc * m.a + m.b) / denominator;
        xzr[k] = 2.0 / denominator;
        xtu[k] = zc / denominator;
        xrr[k] = (m.d - zc * m.c) / denominator;
    }
    for (auto* x : {&xzz, &xzr, &xtu, &xrr})
    {
        (*x)[0] = (*x)[0].real();
        (*x)[n / 2] = (*x)[n / 2].real();
    }
    InputTerm g;
    g.zz = fixedFir(xzz, n, taps);
    g.zr = fixedFir(xzr, n, taps);
    g.tu = fixedFir(xtu, n, taps);
    g.rr = fixedFir(xrr, n, taps);
    g.cylinderZc = zc;
    return g;
}

Complex firResponse(const std::vector<double>& h, double hz, int rate)
{
    const double w = 2.0 * kPi * hz / rate;
    Complex s(0.0, 0.0);
    for (std::size_t j = 0; j < h.size(); ++j) s += h[j] * Complex(std::cos(w * static_cast<double>(j)), -std::sin(w * static_cast<double>(j)));
    return s;
}

Complex loopImpedance(const InputTerm& term, const LoopFilter& a, const LoopFilter& b, double w, double cylinderLengthM,
                          double hz, int rate, const Air& air)
{
    Complex r = firResponse(a.reflection, hz, rate);
    if (!b.reflection.empty() && w != 0.0) r = (1.0 - w) * r + w * firResponse(b.reflection, hz, rate);
    const Complex g = r * std::exp(Complex(0.0, -2.0 * kPi * hz * 2.0 * cylinderLengthM / air.speedOfSound));
    return firResponse(term.zz, hz, rate) +
           firResponse(term.zr, hz, rate) * g * firResponse(term.tu, hz, rate) / (1.0 - firResponse(term.rr, hz, rate) * g);
}

WaveLoop::WaveLoop(InputTerm term, LoopFilter filterSet, double cylinderLengthM, int rate, const Air& air)
    : m_term(std::move(term)),
      m_a(std::move(filterSet)),
      m_air(air),
      m_rate(rate),
      m_length(cylinderLengthM),
      m_flow(std::max(m_term.zz.size(), m_term.tu.size())),
      m_returnAtInput(std::max(m_term.zr.size(), m_term.rr.size())),
      m_atEnd(std::max(m_a.reflection.size(), m_a.radiation.size())),
      m_out(kOutputRing, 0.0),
      m_returnRing(kRing, 0.0)
{
    setCylinderLength(cylinderLengthM);
    prepare();
}

void WaveLoop::updateEndQuantity()
{
    if (m_time != 0.0) return;
    std::size_t l = std::max(m_a.reflection.size(), m_a.radiation.size());
    for (const LoopFilter* s : {&m_b, &m_c, &m_d}) l = std::max({l, s->reflection.size(), s->radiation.size()});
    m_atEnd = History(l);
    m_returnRing.assign(kRing, 0.0);
    m_returnAtInput = History(std::max(m_term.zr.size(), m_term.rr.size()));
    prepare();
}

void WaveLoop::setSecondSet(LoopFilter second)
{
    m_b = std::move(second);
    m_withB = true;
    m_slideFor = -1.0;  // the mixed sets anew
    updateEndQuantity();
}

void WaveLoop::setHandSets(LoopFilter toA, LoopFilter toB)
{
    m_c = std::move(toA);
    m_d = std::move(toB);
    m_withHand = true;
    m_slideFor = -1.0;  // the mixed sets anew
    updateEndQuantity();
}

void WaveLoop::setNonlinear(double beta, double cornerHz)
{
    m_beta = beta;
    m_dcPole = std::exp(-2.0 * kPi * std::max(0.0, cornerHz) / m_rate);
}

void WaveLoop::reflectionAndRadiation(const double* h, double& refl, double& radiated)
{
    const auto out = [&](const LoopFilter& s, bool reflection) {
        const std::vector<double>& f = reflection ? s.reflection : s.radiation;
        return dotProduct(f.data(), h, f.size());
    };
    if (!m_withB && !m_withHand)
    {
        refl = out(m_a, true);
        radiated = out(m_a, false);
        return;
    }
    const double w = m_withB ? std::clamp(m_mix, 0.0, 1.0) : 0.0;
    const double hand = m_withHand ? std::clamp(m_hand, 0.0, 1.0) : 0.0;
    const bool slideSteady = w == m_lastW, handSteady = hand == m_lastHand;
    m_lastW = w;
    m_lastHand = hand;
    if (!slideSteady)
    {
        // the slide in motion (anew per tick): the outputs of the sets mixed, (1 − h)·[(1 − w)·A + w·B] + h·[…]
        const auto mixed = [&](bool reflection) {
            const auto interpolated = [&](const LoopFilter& a, const LoopFilter& b) {
                if (w == 0.0) return out(a, reflection);
                if (w == 1.0) return out(b, reflection);
                const double x = out(a, reflection);
                return x + w * (out(b, reflection) - x);
            };
            if (hand == 0.0) return interpolated(m_a, m_b);
            if (hand == 1.0) return interpolated(m_c, m_d);
            const double open = interpolated(m_a, m_b);
            return open + hand * (interpolated(m_c, m_d) - open);
        };
        refl = mixed(true);
        radiated = mixed(false);
        return;
    }
    // the slide at rest: the sets mixed once by slide (hand open, hand closed)
    afterSlide(w);
    if (hand == 0.0 || hand == 1.0)
    {
        const LoopFilter& s = hand == 0.0 ? m_open : m_closed;
        refl = out(s, true);
        radiated = out(s, false);
        return;
    }
    if (!handSteady)
    {
        // only the hand in motion: two dot products per kind, the outputs mixed
        const auto mixed = [&](bool reflection) {
            const double open = out(m_open, reflection);
            return open + hand * (out(m_closed, reflection) - open);
        };
        refl = mixed(true);
        radiated = mixed(false);
        return;
    }
    // everything at rest: the filters mixed once by hand as well, one dot product per kind
    if (hand != m_handFor)
    {
        mixSet(m_open, m_closed, hand, m_mixed);
        m_handFor = hand;
    }
    refl = out(m_mixed, true);
    radiated = out(m_mixed, false);
}

namespace
{

/// Linear per term of the impulse response: x + a·(y − x); filters of equal length (one length per kind, §2.2).
void mix(const std::vector<double>& x, const std::vector<double>& y, double a, std::vector<double>& out)
{
    if (a == 0.0)
        out = x;
    else if (a == 1.0)
        out = y;
    else if (x.size() != y.size())  // not intended: sets of unequal length, padded with zeros
    {
        out.assign(std::max(x.size(), y.size()), 0.0);
        for (std::size_t j = 0; j < out.size(); ++j)
        {
            const double u = j < x.size() ? x[j] : 0.0, v = j < y.size() ? y[j] : 0.0;
            out[j] = u + a * (v - u);
        }
    }
    else
    {
        out.resize(x.size());
        mixLinear(x.data(), y.data(), a, out.data(), x.size());
    }
}

}  // namespace

void WaveLoop::mixSet(const LoopFilter& a, const LoopFilter& b, double x, LoopFilter& out)
{
    mix(a.reflection, b.reflection, x, out.reflection);
    mix(a.radiation, b.radiation, x, out.radiation);
}

void WaveLoop::afterSlide(double w)
{
    if (w == m_slideFor) return;
    mixSet(m_a, m_b, w, m_open);
    if (m_withHand) mixSet(m_c, m_d, w, m_closed);
    m_slideFor = w;
    m_handFor = -1.0;
}

void WaveLoop::setCylinderLength(double lengthM)
{
    m_length = std::clamp(lengthM, 0.01, 0.4 * kRing * m_air.speedOfSound / m_rate);
}

double WaveLoop::slope(const Node& a, const Node& b)
{
    return (b.phi - a.phi) / static_cast<double>(b.j - a.j) - 0.5 * static_cast<double>(a.j + b.j);
}

void WaveLoop::blep(double t, double jump, std::int64_t n)
{
    const BlepTable& table = blepTable();
    const auto from = static_cast<std::int64_t>(std::ceil(t - BlepTable::kHalf));
    const auto to = static_cast<std::int64_t>(std::floor(t + BlepTable::kHalf));
    if (from < n) ++m_discarded;
    for (std::int64_t k = std::max(from, n); k <= to; ++k)
        m_out[static_cast<std::size_t>(k) % kOutputRing] += jump * table.velocityLevel(static_cast<double>(k) - t);
}

void WaveLoop::blamp(double t, double kink, std::int64_t n)
{
    const BlepTable& table = blepTable();
    const auto from = static_cast<std::int64_t>(std::ceil(t - BlepTable::kHalf));
    const auto to = static_cast<std::int64_t>(std::floor(t + BlepTable::kHalf));
    if (from < n) ++m_discarded;
    for (std::int64_t k = std::max(from, n); k <= to; ++k)
        m_out[static_cast<std::size_t>(k) % kOutputRing] += kink * table.ramp(static_cast<double>(k) - t);
}

void WaveLoop::addNode(double t, double v, std::int64_t n)
{
    if (m_hasNode)
    {
        const double duration = t - m_tS;
        if (duration < 1e-9)
        {
            // vertical: a jump
            blep(t, v - m_vS, n);
            m_vS = v;
            return;
        }
        const double slope = (v - m_vS) / duration;
        // Way C: a kink is band-limited only where a piece is shorter than half a tick (a steep front)
        if (std::min(duration, m_previousDuration) < 0.5) blamp(m_tS, slope - m_previousSlope, n);
        m_previousSlope = slope;
        m_previousDuration = duration;
        for (; static_cast<double>(m_fillIndex) <= t; ++m_fillIndex)
        {
            const double k = static_cast<double>(m_fillIndex);
            m_out[static_cast<std::size_t>(m_fillIndex) % kOutputRing] += m_vS + (v - m_vS) * (k - m_tS) / duration;
        }
    }
    else
        m_fillIndex = static_cast<std::int64_t>(std::floor(t)) + 1;
    m_tS = t;
    m_vS = v;
    m_hasNode = true;
}

double WaveLoop::atEndTo(std::int64_t n)
{
    // Edges up to the look-ahead: their arrival lies safely behind every one still to come (smallest travel time >
    // look-ahead). An edge between neighbors is a wave (time = −slope, value = mean of the two), an edge across a
    // gap is a shock (time = −slope, jump = difference of the ends) — the representation that matches the discrete envelope
    // (S277: the polyline through the characteristics of the corner points set the shock back to the foot of the front,
    // where a characteristic lies outside its interval — 39 cases above −40 dB at the guard 34m-K1).
    const double limit = static_cast<double>(n + BlepTable::kHalf + kKinkLookahead);
    while (m_envelope.size() >= 2)
    {
        const Node& a = m_envelope[0];
        const Node& b = m_envelope[1];
        const double t = -slope(a, b);
        if (t > limit) break;
        if (b.j == a.j + 1)
            addNode(t, 0.5 * (a.p + b.p), n);  // a wave
        else
        {
            // a shock: up to it the value before it, there the jump (band-limited)
            addNode(t, a.p, n);
            ++m_shocks;
            blep(t, b.p - a.p, n);
            m_tS = t;
            m_vS = b.p;
        }
        m_envelope.pop_front();
    }
    const std::size_t i = static_cast<std::size_t>(n) % kOutputRing;
    double value = m_out[i];
    m_out[i] = 0.0;
    if (m_hasNode && m_fillIndex <= n)
    {
        // not filled yet (the next edge lies behind the look-ahead): linear towards the next edge
        double v = m_vS;
        if (m_envelope.size() >= 2)
        {
            const Node& a = m_envelope[0];
            const Node& b = m_envelope[1];
            const double t = -slope(a, b);
            const double target = b.j == a.j + 1 ? 0.5 * (a.p + b.p) : a.p;
            if (t > m_tS) v = m_vS + (target - m_vS) * (static_cast<double>(n) - m_tS) / (t - m_tS);
        }
        value += v;
        m_fillIndex = n + 1;
    }
    return value;
}

void WaveLoop::prepare()
{
    // 1. p⁺ at the end now: the running stretch (algorithm version 3)
    const double atEnd = atEndTo(static_cast<std::int64_t>(m_time));
    // 2. reflection and radiation at the end
    m_atEnd.push(atEnd);
    const double* h = m_atEnd.data();
    double refl = 0.0;
    reflectionAndRadiation(h, refl, m_radiated);
    // 3. back: p⁻ arrives at the input after L/c (read at a fractional position)
    m_returnRing[m_pos] = refl;
    const double readPosition = static_cast<double>(m_pos) - m_length / m_air.speedOfSound * m_rate + kRing;
    const auto i0 = static_cast<std::size_t>(std::floor(readPosition));
    const double frac = readPosition - std::floor(readPosition);
    const double pMinus = (1.0 - frac) * m_returnRing[i0 % kRing] + frac * m_returnRing[(i0 + 1) % kRing];
    m_returnAtInput.push(pMinus);
    // 4. the pressure at the lip from the past
    const std::size_t lzz = m_term.zz.size();
    m_before = (lzz > 1 ? dotProduct(m_term.zz.data() + 1, m_flow.data(), lzz - 1) : 0.0) +
               dotProduct(m_term.zr.data(), m_returnAtInput.data(), m_term.zr.size());
}

double WaveLoop::after(double flow)
{
    m_flow.push(flow);
    const double pPlus = dotProduct(m_term.tu.data(), m_flow.data(), m_term.tu.size()) +
                         dotProduct(m_term.rr.data(), m_returnAtInput.data(), m_term.rr.size());
    // into the cylinder; the travel time with the velocity c + β·(p⁺ − p⁺₀)/(ρc) (LR12 a)
    const double c = m_air.speedOfSound + m_beta * (pPlus - m_dc) / (m_air.density * m_air.speedOfSound);
    m_dc = m_dcPole * m_dc + (1.0 - m_dcPole) * pPlus;
    // Algorithm version 3: the point (j, Φ_j − j²/2) at the back of the concave envelope, s_j = −travel time in ticks
    // (arrival j − s_j); Φ as a trapezoid over s, points below the envelope are dropped
    const double s = -m_length / std::max(0.5 * m_air.speedOfSound, c) * m_rate;
    if (m_hasLast) m_endPhi += 0.5 * (m_lastS + s);
    m_lastS = s;
    m_hasLast = true;
    const Node fresh{m_n, pPlus, m_endPhi};
    while (m_envelope.size() >= 2 && slope(m_envelope[m_envelope.size() - 2], m_envelope.back()) <= slope(m_envelope.back(), fresh))
        m_envelope.pop_back();
    m_envelope.push_back(fresh);
    ++m_n;
    const double rad = m_radiated;
    m_pos = (m_pos + 1) % kRing;
    m_time += 1.0;
    prepare();
    return rad;
}

}  // namespace lumi::core_models
