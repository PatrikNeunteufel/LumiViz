/**
 * @file Pipe.cpp
 * @brief Class 8: the tube of one fingering in the time domain (derivation in the header)
 */
#include "InstrumentModels/woodwind/Pipe.hpp"

#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"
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

/// `fixedFir`, and what the band limit leaves before sample `first` is not thrown away but put on the first two samples so that sum and
/// first moment stay: value and delay at low frequencies. Without it the reflection of the tube below the register hole lost up to 0.02,
/// against a loss of 0.07 to 0.10 per round trip, and the played resonance stood up to 16 % beside the bore (37-7c).
std::vector<double> causalFir(const std::vector<Complex>& spectrum, std::size_t n, std::size_t length, std::size_t first = 0)
{
    std::vector<double> h(n);
    fft().backward(spectrum, h);
    double sum = 0.0, moment = 0.0;
    constexpr std::size_t kRinging = 64;  // further back lies the late end of the response, folded by the transform
    for (std::size_t k = 1; k < kRinging; ++k)
    {
        const double v = h[first >= k ? first - k : n + first - k] * (0.5 + 0.5 * std::cos(kPi * static_cast<double>(k) / kRinging));
        sum += v;
        moment -= static_cast<double>(k) * v;
    }
    std::vector<double> o = fixedFir(spectrum, n, length);
    std::fill_n(o.begin(), first, 0.0);
    o[first] += sum - moment;
    o[first + 1] += moment;
    return o;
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
    f.reflection = causalFir(r, n, reflectionTaps);
    f.radiation = fixedFir(minimumPhase(logMagnitude, n), n, taps.radiation);
    f.stream = StreamFilter({&f.reflection});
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
    f.s11 = causalFir(s[0], n, taps);
    f.s12 = causalFir(s[1], n, taps, 1);  // the wave needs time from the hole to the input
    f.s21 = causalFir(s[2], n, taps);
    f.s22 = causalFir(s[3], n, taps);
    f.stream = StreamFilter({&f.s11, &f.s12, &f.s21, &f.s22}, 2);
    const Complex z = 1.0 / toneHoleMatrix(hole, radiusAt(b, hole.positionM), kHoleHz, air).c;
    f.mass = z.imag() / (2.0 * kPi * kHoleHz);
    f.resistance = z.real();
    f.areaM2 = kPi * hole.radiusM * hole.radiusM;
    return f;
}

}  // namespace

std::size_t registerHole(const Bore& b)
{
    std::size_t best = b.holes.size();
    for (std::size_t i = 0; i < b.holes.size(); ++i)
        if (b.holes[i].open && (best == b.holes.size() || b.holes[i].positionM < b.holes[best].positionM)) best = i;
    return best;
}

namespace
{
/// The FFT length of `soundOutside` for a filter of `taps` samples.
std::size_t outsideLength(std::size_t taps)
{
    std::size_t n = 2;
    while (n < 4 * taps) n *= 2;
    return n;
}

std::vector<Complex> outsideSpectrum(const std::vector<double>& radiation)
{
    std::vector<double> x(outsideLength(radiation.size()), 0.0);
    std::copy(radiation.begin(), radiation.end(), x.begin());
    std::vector<Complex> spectrum(x.size() / 2 + 1);
    fft().forward(x, spectrum);
    return spectrum;
}
}  // namespace

PipeFilter pipeFilter(const Woodwind& w, const Fingering& fingering, const Air& air, int rate, const PipeTaps& tapsAt48)
{
    Bore b = playedBore(w, fingering);
    b.stepM = tapsAt48.stepM;
    const std::size_t times = static_cast<std::size_t>(std::max(1, (rate + kTapsRate / 2) / kTapsRate));
    PipeTaps taps = tapsAt48;
    taps.section *= times;
    taps.radiation *= times;
    taps.fft *= times;
    const std::size_t reflectionTaps = times * (taps.reflection > 0 ? taps.reflection : w.reflectionTaps);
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
    f.outside = outsideSpectrum(f.end.radiation);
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
    : m_f(&f), m_reflection(f.stream), m_direct(f.zc * (1.0 + f.reflection.front()) / (1.0 - f.reflection.front())),
      m_yMass(f.inertance > 0.0 ? 0.5 * step / f.inertance : 0.0), m_pass(1.0 / (1.0 / m_direct + m_yMass))
{
}

double Pipe::End::before() const
{
    const double wave = 2.0 * m_reflection.next() / (1.0 - m_f->reflection.front());
    return m_pass * (wave / m_direct - m_massFlow - m_yMass * m_p);
}

double Pipe::End::after(double pressure)
{
    const double r0 = m_f->reflection.front(), past = m_reflection.next(), wave = 2.0 * past / (1.0 - r0);
    m_massFlow += m_yMass * (pressure + m_p);
    m_p = pressure;
    const double forward = (past + m_f->zc * (pressure - wave) / m_direct) / (1.0 - r0);
    m_reflection.push({forward});
    return forward;
}

Pipe::Pipe(std::shared_ptr<const PipeFilter> filter, double jetLoss)
    : m_f(std::move(filter)), m_end(m_f->end, 1.0 / m_f->rate), m_step(1.0 / m_f->rate)
{
    if (m_f->divided)
    {
        m_above.emplace(m_f->divided->stream);
        // 1.2004 = √2·8/(3π): the quadratic law loses as much at the fundamental of a sine as the resistance K_h·ρ·v_rms per area
        m_jet = jetLoss / 1.2004 * m_f->density / (m_f->divided->areaM2 * m_f->divided->areaM2);
        const double s0 = m_f->divided->s11.front();
        m_passThrough = m_f->divided->z1 * (1.0 + s0) / (1.0 - s0);
    }
    else m_passThrough = m_end.pass();
    renew();
}

void Pipe::renew() { m_previous = m_above ? 2.0 * m_above->next(0) / (1.0 - m_f->divided->s11.front()) : m_end.before(); }

double Pipe::after(double flow)
{
    double out = 0.0;
    if (!m_f->divided) out = m_end.after(m_previous + m_passThrough * flow);
    else
    {
        const RegisterFilter& d = *m_f->divided;
        const double a1 = (m_above->next(0) + d.z1 * flow) / (1.0 - d.s11.front());
        const double b = d.s21.front() * a1 + m_above->next(1), s0 = d.s22.front();
        // what the hole sees: p = p0 − y·U
        const double yUp = (1.0 - s0) / ((1.0 + s0) * d.z2), y = 1.0 / (yUp + 1.0 / m_end.pass());
        const double p0 = y * (2.0 * b / (d.z2 * (1.0 + s0)) + m_end.before() / m_end.pass());
        const double lead = d.mass / m_step;
        const double x = (lead - 0.5 * d.resistance) * m_holeFlow + 0.5 * (p0 + m_holePressure), e = lead + 0.5 * d.resistance + 0.5 * y;
        const double v = m_jet > 0.0 ? (-e + std::sqrt(e * e + 4.0 * m_jet * std::abs(x))) / (2.0 * m_jet) : std::abs(x) / e;
        m_holeFlow = std::copysign(v, x);
        m_holePressure = p0 - y * m_holeFlow;
        out = m_end.after(m_holePressure);
        m_above->push({a1, (m_holePressure - b) / (1.0 + s0)});
    }
    renew();
    return out;
}

std::vector<double> soundOutside(const PipeFilter& f, std::span<const double> forward)
{
    const std::vector<double>& h = f.end.radiation;
    const std::size_t n = outsideLength(h.size()), block = n - h.size();
    std::vector<double> x(n, 0.0), out(forward.size());
    const std::vector<Complex> own = f.outside.empty() ? outsideSpectrum(h) : std::vector<Complex>{};
    const std::vector<Complex>& filter = f.outside.empty() ? own : f.outside;
    std::vector<Complex> spectrum(n / 2 + 1);
    for (std::size_t at = 0; at < forward.size(); at += block)
    {
        // overlap-save: the last values before the block in front, silence before the note and behind it
        for (std::size_t i = 0; i < n; ++i) x[i] = at + i >= h.size() && at + i - h.size() < forward.size() ? forward[at + i - h.size()] : 0.0;
        fft().forward(x, spectrum);
        for (std::size_t k = 0; k < spectrum.size(); ++k) spectrum[k] *= filter[k];
        fft().backward(spectrum, x);
        const std::size_t count = std::min(block, forward.size() - at);
        std::copy_n(x.begin() + static_cast<std::ptrdiff_t>(h.size()), count, out.begin() + static_cast<std::ptrdiff_t>(at));
    }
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
