/**
 * @file Pipe.cpp
 * @brief Class 8: the tube of one fingering in the time domain (derivation in the header)
 */
#include "InstrumentModels/woodwind/Pipe.hpp"

#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentModels/common/DotProduct.hpp"
#include "InstrumentModels/common/WaveLoop.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace lumi::core_models::woodwind
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr double kHoleHz = 400.0;  // where mass and resistance of the register hole are read off

double binHz(std::size_t k, std::size_t n, int rate) { return std::max(0.5, static_cast<double>(k) * rate / static_cast<double>(n)); }

/// The last tenth of the band fades out (no step at the Nyquist frequency).
double fadeAt(std::size_t k, std::size_t n)
{
    const double x = static_cast<double>(k) / static_cast<double>(n / 2);
    return x > 0.9 ? 0.5 + 0.5 * std::cos(kPi * (x - 0.9) / 0.1) : 1.0;
}

/// The admittance of a mass as the time step computes it (trapezoidal rule).
Complex massAdmittance(double inertance, double hz, int rate)
{
    if (inertance <= 0.0) return 0.0;
    const Complex z = std::polar(1.0, -2.0 * kPi * hz / rate);
    return 0.5 / (rate * inertance) * (1.0 + z) / (1.0 - z);
}

void realAtEnds(std::vector<Complex>& v)
{
    v.front() = v.front().real();
    v.back() = v.back().real();
}

/// The part of the bore from `from` to `to`, holes included, positions counted from its start.
Bore part(const Bore& b, double from, double to)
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
            const double slope = (s.radiusOutM - s.radiusInM) / s.lengthM;
            o.sections.push_back({e - a, s.radiusInM + slope * (a - x), s.radiusInM + slope * (e - x)});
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

/// Zero or the mass of a cone whose missing tip is `tipM` long.
double inertanceOf(const Bore& b, double tipM, const Air& air) { return tipM > 0.0 ? tipM * waveImpedance(b, air) / air.speedOfSound : 0.0; }

/// Minimum phase from the magnitude given as its logarithm (real cepstrum, folded).
std::vector<Complex> minimumPhase(const std::vector<Complex>& logMagnitude, std::size_t n)
{
    std::vector<double> c(n);
    fft().backward(logMagnitude, c);
    for (std::size_t k = 1; k < n / 2; ++k) c[k] *= 2.0;
    std::fill(c.begin() + static_cast<std::ptrdiff_t>(n / 2) + 1, c.end(), 0.0);
    std::vector<Complex> m(n / 2 + 1);
    fft().forward(c, m);
    for (Complex& x : m) x = std::exp(x);
    return m;
}

ReflectionFilter reflectionFilter(const Bore& b, double factor, double tipM, const Air& air, int rate, std::size_t reflectionTaps, const PipeTaps& taps)
{
    const std::size_t n = taps.fft;
    ReflectionFilter f;
    f.zc = factor * waveImpedance(b, air);
    f.inertance = inertanceOf(b, tipM, air);
    std::vector<Complex> r(n / 2 + 1), logMagnitude(n / 2 + 1);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const double hz = binHz(k, n, rate);
        const TubeResponse t = tubeResponse(b, hz, air);
        const Complex y = f.zc * (1.0 / t.impedance - massAdmittance(f.inertance, hz, rate));
        r[k] = fadeAt(k, n) * (1.0 - y) / (1.0 + y);
        // the pressure at the input is 2/(1 + y) per forward wave
        logMagnitude[k] = std::log(std::max(1e-12, 0.5 * air.density * hz * radiatingFlow(t.flows, hz, air) * std::abs(2.0 / (1.0 + y))));
    }
    realAtEnds(r);
    f.reflection = fixedFir(r, n, reflectionTaps);
    f.radiation = fixedFir(minimumPhase(logMagnitude, n), n, taps.radiation);
    return f;
}

RegisterFilter registerFilter(const Bore& b, const ToneHole& hole, const Air& air, int rate, std::size_t n, std::size_t taps)
{
    const Bore up = part(b, 0.0, hole.positionM);
    RegisterFilter f;
    f.z1 = waveImpedance(up, air);
    f.z2 = waveImpedance(part(b, hole.positionM, 1e9), air);
    std::vector<Complex> s[4];
    for (auto& v : s) v.resize(n / 2 + 1);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const ChainMatrix m = chainMatrix(up, binHz(k, n, rate), air);
        const Complex den = m.a * f.z2 + m.b + m.c * f.z1 * f.z2 + m.d * f.z1;
        const double fade = fadeAt(k, n);
        s[0][k] = fade * (m.a * f.z2 + m.b - m.c * f.z1 * f.z2 - m.d * f.z1) / den;
        s[1][k] = fade * 2.0 * f.z1 / den;
        s[2][k] = fade * 2.0 * f.z2 / den;
        s[3][k] = fade * (-m.a * f.z2 + m.b - m.c * f.z1 * f.z2 + m.d * f.z1) / den;
    }
    for (auto& v : s) realAtEnds(v);
    f.s11 = fixedFir(s[0], n, taps);
    f.s12 = fixedFir(s[1], n, taps);
    f.s21 = fixedFir(s[2], n, taps);
    f.s22 = fixedFir(s[3], n, taps);
    f.s12.front() = 0.0;  // the wave needs time from the hole to the input
    const Complex z = 1.0 / toneHoleMatrix(hole, radiusAt(b, hole.positionM), kHoleHz, air).c;
    f.mass = z.imag() / (2.0 * kPi * kHoleHz);
    f.resistance = z.real();
    f.areaM2 = kPi * hole.radiusM * hole.radiusM;
    return f;
}

double value(const std::vector<double>& filter, const History& history) { return dotProduct(filter.data(), history.data(), filter.size()); }

/// The same without the first value of the filter, against the history before the current sample.
double tail(const std::vector<double>& filter, const History& history) { return dotProduct(filter.data() + 1, history.data(), filter.size() - 1); }

}  // namespace

std::size_t registerHole(const Bore& b)
{
    std::size_t best = b.holes.size();
    for (std::size_t i = 0; i < b.holes.size(); ++i)
        if (b.holes[i].open && (best == b.holes.size() || b.holes[i].positionM < b.holes[best].positionM)) best = i;
    return best;
}

PipeFilter pipeFilter(const Woodwind& w, const Fingering& fingering, const Air& air, int rate, const PipeTaps& taps)
{
    Bore b = playedBore(w, fingering);
    b.stepM = taps.stepM;
    const std::size_t reflectionTaps = taps.reflection > 0 ? taps.reflection : w.reflectionTaps;
    PipeFilter f;
    f.rate = rate;
    f.density = air.density;
    const std::size_t hole = fingering.resonance == 2 ? registerHole(b) : b.holes.size();
    if (hole < b.holes.size())
    {
        const double x = b.holes[hole].positionM;
        f.divided = registerFilter(b, b.holes[hole], air, rate, taps.fft, taps.section);
        f.end = reflectionFilter(part(b, x, 1e9), w.coneFactor, w.coneTipM > 0.0 ? w.coneTipM + x : 0.0, air, rate, reflectionTaps, taps);
    }
    else f.end = reflectionFilter(b, w.coneFactor, w.coneTipM, air, rate, reflectionTaps, taps);
    return f;
}

Complex pipeImpedance(const PipeFilter& f, double hz)
{
    const Complex r = firResponse(f.end.reflection, hz, f.rate);
    Complex y = (1.0 - r) / (1.0 + r) / f.end.zc + massAdmittance(f.end.inertance, hz, f.rate);
    if (!f.divided) return 1.0 / y;
    const RegisterFilter& d = *f.divided;
    const Complex z = std::polar(1.0, -2.0 * kPi * hz / f.rate);
    y += 1.0 / (d.resistance + 2.0 * d.mass * f.rate * (1.0 - z) / (1.0 + z));
    const Complex below = (1.0 - d.z2 * y) / (1.0 + d.z2 * y);
    const Complex s11 = firResponse(d.s11, hz, f.rate), s12 = firResponse(d.s12, hz, f.rate), s21 = firResponse(d.s21, hz, f.rate),
                  s22 = firResponse(d.s22, hz, f.rate);
    const Complex whole = s11 + s12 * below * s21 / (1.0 - s22 * below);
    return d.z1 * (1.0 + whole) / (1.0 - whole);
}

Pipe::End::End(const ReflectionFilter& f, double step)
    : m_f(&f), m_forward(std::max(f.reflection.size(), f.radiation.size())), m_direct(f.zc * (1.0 + f.reflection.front()) / (1.0 - f.reflection.front())),
      m_yMass(f.inertance > 0.0 ? 0.5 * step / f.inertance : 0.0), m_pass(1.0 / (1.0 / m_direct + m_yMass))
{
}

double Pipe::End::before() const
{
    const double wave = 2.0 * m_past / (1.0 - m_f->reflection.front());
    return m_pass * (wave / m_direct - m_massFlow - m_yMass * m_p);
}

double Pipe::End::after(double pressure)
{
    const double r0 = m_f->reflection.front(), wave = 2.0 * m_past / (1.0 - r0);
    m_massFlow += m_yMass * (pressure + m_p);
    m_p = pressure;
    m_forward.push((m_past + m_f->zc * (pressure - wave) / m_direct) / (1.0 - r0));
    m_past = tail(m_f->reflection, m_forward);
    return value(m_f->radiation, m_forward);
}

Pipe::Pipe(std::shared_ptr<const PipeFilter> filter, double jetLoss)
    : m_f(std::move(filter)), m_end(m_f->end, 1.0 / m_f->rate), m_a1(m_f->divided ? m_f->divided->s11.size() : 1), m_a2(m_f->divided ? m_f->divided->s11.size() : 1),
      m_step(1.0 / m_f->rate)
{
    if (m_f->divided)
    {
        // 1.2004 = √2·8/(3π): the quadratic law loses as much at the fundamental of a sine as the resistance K_h·ρ·v_rms per area
        m_jet = jetLoss / 1.2004 * m_f->density / (m_f->divided->areaM2 * m_f->divided->areaM2);
        const double s0 = m_f->divided->s11.front();
        m_passThrough = m_f->divided->z1 * (1.0 + s0) / (1.0 - s0);
    }
    else m_passThrough = m_end.pass();
    renew();
}

void Pipe::renew() { m_previous = m_f->divided ? 2.0 * m_past1 / (1.0 - m_f->divided->s11.front()) : m_end.before(); }

double Pipe::after(double flow)
{
    double out = 0.0;
    if (!m_f->divided) out = m_end.after(m_previous + m_passThrough * flow);
    else
    {
        const RegisterFilter& d = *m_f->divided;
        m_a1.push((m_past1 + d.z1 * flow) / (1.0 - d.s11.front()));
        const double b = value(d.s21, m_a1) + m_past2, s0 = d.s22.front();
        // what the hole sees: p = p0 − y·U
        const double yUp = (1.0 - s0) / ((1.0 + s0) * d.z2), y = 1.0 / (yUp + 1.0 / m_end.pass());
        const double p0 = y * (2.0 * b / (d.z2 * (1.0 + s0)) + m_end.before() / m_end.pass());
        const double lead = d.mass / m_step;
        const double x = (lead - 0.5 * d.resistance) * m_holeFlow + 0.5 * (p0 + m_holePressure), e = lead + 0.5 * d.resistance + 0.5 * y;
        const double v = m_jet > 0.0 ? (-e + std::sqrt(e * e + 4.0 * m_jet * std::abs(x))) / (2.0 * m_jet) : std::abs(x) / e;
        m_holeFlow = std::copysign(v, x);
        m_holePressure = p0 - y * m_holeFlow;
        out = m_end.after(m_holePressure);
        m_a2.push((m_holePressure - b) / (1.0 + s0));
        m_past1 = tail(d.s11, m_a1) + tail(d.s12, m_a2);
        m_past2 = tail(d.s22, m_a2);
    }
    renew();
    return out;
}

PipeSet::PipeSet(Woodwind instrument, const Air& air)
    : m_instrument(std::move(instrument)), m_air(air), m_slots(std::make_unique<Slot[]>(m_instrument.fingerings.size()))
{
}

std::shared_ptr<const PipeFilter> PipeSet::at(int key) const
{
    const Fingering* f = fingeringFor(m_instrument, key);
    if (f == nullptr) return nullptr;
    Slot& s = m_slots[static_cast<std::size_t>(f - m_instrument.fingerings.data())];
    std::call_once(s.once, [&] { s.filter = std::make_shared<const PipeFilter>(pipeFilter(m_instrument, *f, m_air)); });
    return s.filter;
}

void PipeSet::prepare(std::span<const int> keys) const
{
    parallelPer(keys.size(), [&](std::size_t i) { (void)at(keys[i]); });
}

}  // namespace lumi::core_models::woodwind
