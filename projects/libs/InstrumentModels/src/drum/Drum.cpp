/**
 * @file Drum.cpp
 * @brief InstrumentModels, family 5: the strike on a drum (derivation and origin in the header of `Drum.hpp`)
 */
#include "InstrumentModels/drum/Drum.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::core_models::drum
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr int kBlock = 32;  // the energy for the glide every 32 ticks (Marogna et al.: ×32 subsampled)

struct Random
{
    std::uint64_t s = 0x9E3779B97F4A7C15ull;
    double next()
    {
        s ^= s >> 12;
        s ^= s << 25;
        s ^= s >> 27;
        return static_cast<double>((s * 0x2545F4914F6CDD1Dull) >> 11) / 9007199254740992.0 - 0.5;
    }
};

/// A second-order band-pass (RBJ, Q factor q).
struct Band
{
    double b0 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    void set(double f, double q, double fs)
    {
        const double w = 2.0 * kPi * f / fs, al = std::sin(w) / (2.0 * q), a0 = 1.0 + al;
        b0 = al / a0;
        b2 = -al / a0;
        a1 = -2.0 * std::cos(w) / a0;
        a2 = (1.0 - al) / a0;
    }
    double step(double x)
    {
        const double y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1;
        x1 = x;
        y2 = y1;
        y1 = y;
        return y;
    }
};

}  // namespace

std::function<double(double)> paddingFunction(const Padding& b)
{
    if (!b.on) return {};
    return [b](double x) { return 1.0 + (b.sigma * b.sigma - 1.0) * 0.5 * (1.0 - std::tanh((x - b.edge) / b.width)); };
}

void prepare(DrumPerformance& s)
{
    s.modes = std::make_shared<const std::vector<FellMode>>(membraneModes(s.membranes, s.kettle, s.toHz));
    s.referenceHz = 0.0;
    for (const FellMode& m : *s.modes)
        if (m.m == 1 && m.n == 1)
        {
            s.referenceHz = m.hz;
            break;
        }
}

void computeDrumTone(const DrumPerformance& s, const DrumStrike& a, std::vector<float>& mono, std::int64_t frames, DrumMeasurement* measurement)
{
    mono.assign(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 0.0f);
    if (frames <= 0 || a.rate <= 0 || !s.modes || s.modes->empty()) return;
    const double fs = a.rate;
    const double e = std::clamp(a.strength, 0.0, 1.0);
    const double tempo = a.tempo > 0.0 ? a.tempo : s.tempoPp * std::pow(s.tempoFf / s.tempoPp, e);
    // the timpani: all modes with the ratio of the note to the (1,1) of the default (the air load not solved anew — open)
    double factor = 1.0;
    if (s.tunable && s.referenceHz > 0.0 && a.note > 0)
        factor = 440.0 * std::exp2((std::clamp(a.note, s.note, s.noteMax) - 69) / 12.0) / s.referenceHz;
    double rel = s.strikePositionRel;
    if (a.strike == Strike::Center) rel = 0.0;
    if (a.strike == Strike::Rim || a.strike == Strike::Rimshot) rel = 0.85;
    const double damping = a.strike == Strike::Damped ? 6.0 : 1.0;
    std::vector<Mode> modes;
    std::vector<double> mass, omega0, resoCenter;
    for (const FellMode& fm : *s.modes)
    {
        const double phi = shapeAt(fm, rel, 0);
        Mode m = modeFrom(fm.hz * factor, fm.t60S / damping, fm.massKg, phi, phi, fm.radiation, Output::Acceleration);
        // (−i)^m: the phase of the far field per nodal diameter
        const Complex rotation = std::pow(Complex(0.0, -1.0), fm.m);
        m.out *= rotation;
        modes.push_back(m);
        mass.push_back(fm.massKg);
        omega0.push_back(2.0 * kPi * fm.hz * factor);
        resoCenter.push_back(fm.membranes > 1 ? shapeAt(fm, 0.0, 1) : 0.0);
    }
    ModalBank bank(modes, fs);
    std::vector<double> sum(static_cast<std::size_t>(frames), 0.0);
    // the strikes: one, or a roll (alternating hands ±10 %, open), `bounces` impacts per strike
    struct Hit
    {
        std::int64_t from;
        double tempo;
    };
    std::vector<Hit> hits;
    const bool hoopAlone = a.strike == Strike::Hoop;
    if (a.rollS > 0.0)
    {
        const double distance = 1.0 / s.rollHz;
        int k = 0;
        for (double t = 0.0; t < a.rollS; t += distance, ++k)
            for (int p = 0; p < std::max(1, s.bounces); ++p)
                hits.push_back({static_cast<std::int64_t>(std::llround((t + p * distance / (s.bounces + 1)) * fs)), tempo * (k % 2 ? 0.9 : 1.0) * std::pow(0.7, p)});
    }
    else
        for (int p = 0; p < std::max(1, s.bounces); ++p)
            hits.push_back({static_cast<std::int64_t>(std::llround(p * 0.012 * fs)), tempo * std::pow(0.7, p)});
    // the energy of the membrane for the glide: Σ ½·M·ω²·|z|²
    const double r = s.membranes.front().radiusM, t0 = s.membranes.front().tensionNm * factor * factor;
    const double kGlide = s.youngH / (2.0 * kPi * r * r * (1.0 - s.nu * s.nu) * t0);
    Random z;
    Band snareBand, highBand, clickBand;
    snareBand.set(4500.0, 0.6, fs);
    highBand.set(std::min(0.45 * fs, s.toHz * 1.4), 0.8, fs);
    clickBand.set(2500.0, 1.5, fs);
    double highEnvelope = 0.0, clickEnvelope = 0.0, resoPrevious = 0.0, snareEnvelope = 0.0;
    std::vector<Complex> pol(modes.size());
    double firstGlide = 0.0, lateGlide = 0.0;
    std::size_t next = 0;
    for (std::int64_t n = 0; n < frames;)
    {
        if (next < hits.size() && n >= hits[next].from)
        {
            std::vector<double> impulse;
            ImpulseMeasurement sm;
            if (!hoopAlone)
                sm = applyImpulse(bank, s.mallet, hits[next].tempo, impulse, 8, 0.03, 0.001);
            else
            {
                // cross-stick: the membrane only weakly (the stick rests on it, open)
                sm = applyImpulse(bank, s.mallet, 0.15 * hits[next].tempo, impulse, 8, 0.03, 0.001);
            }
            for (std::size_t i = 0; i < impulse.size() && n + static_cast<std::int64_t>(i) < frames; ++i) sum[static_cast<std::size_t>(n) + i] += impulse[i];
            if (next == 0 && measurement != nullptr)
            {
                measurement->contactS = sm.contactS;
                measurement->forcePeakN = sm.forcePeakN;
            }
            // the levels of the noise shares relative to the normalized output (`outputReference`): ff strike = 1
            highEnvelope += s.highLevel * s.outputReference * sm.forcePeakN / 100.0;
            if (a.strike == Strike::Rimshot || a.strike == Strike::Hoop)
                clickEnvelope += s.clickLevel * s.outputReference * hits[next].tempo / s.tempoFf;
            n += std::max<std::int64_t>(1, sm.frames);
            ++next;
            continue;
        }
        const std::int64_t end = std::min<std::int64_t>(frames, std::min<std::int64_t>(n + kBlock, next < hits.size() ? hits[next].from : frames));
        // the glide: the energy now, the poles for the block
        double energy = 0.0;
        auto& bm = bank.modes();
        for (std::size_t i = 0; i < bm.size(); ++i) energy += 0.5 * mass[i] * omega0[i] * omega0[i] * std::norm(bm[i].state);
        const double glide = std::sqrt(1.0 + kGlide * energy / t0);  // √(1 + T_qs/T₀)
        const double t = static_cast<double>(n) / fs;
        const double gliss = a.pitch.points.empty()
                                 ? std::exp2(a.glissandoCent / 1200.0 * std::min(1.0, t / std::max(1e-3, static_cast<double>(frames) / fs)))
                                 : std::exp2(laneValue(a.pitch, n, 0.0) / 1200.0);
        for (std::size_t i = 0; i < bm.size(); ++i)
            pol[i] = std::exp(Complex(bm[i].lambda.real(), bm[i].lambda.imag() * glide * gliss) / fs);
        if (measurement != nullptr && !bm.empty())
        {
            if (t >= 0.01 && firstGlide == 0.0) firstGlide = glide;
            if (t >= 1.0 && lateGlide == 0.0) lateGlide = glide;
        }
        for (; n < end; ++n)
        {
            double y = 0.0, resonance = 0.0;
            // written out in real numbers (for complex·complex without fast-math, clang calls the NaN-safe
            // library — four times slower; for finite values the same formula)
            for (std::size_t i = 0; i < bm.size(); ++i)
            {
                const double zr = bm[i].state.real(), zi = bm[i].state.imag();
                const double pr = pol[i].real(), pi = pol[i].imag();
                const double nr = zr * pr - zi * pi, ni = zr * pi + zi * pr;
                bm[i].state = Complex(nr, ni);
                y += bm[i].out.real() * ni + bm[i].out.imag() * nr;
                resonance += resoCenter[i] * ni;
            }
            // the snares: the resonant membrane moves away from the wires → they strike it (white noise, open)
            if (s.snares && !a.withoutSnares)
            {
                const double v = (resonance - resoPrevious) * fs;
                snareEnvelope = std::max(snareEnvelope * 0.999, std::max(0.0, -v));
                y += s.snaresLevel * s.outputReference * snareEnvelope / tempo * snareBand.step(z.next());
            }
            resoPrevious = resonance;
            if (highEnvelope > 0.0)
            {
                y += highEnvelope * highBand.step(z.next());
                highEnvelope *= std::exp(-1.0 / (0.03 * fs));  // 30 ms (open)
            }
            if (clickEnvelope > 0.0)
            {
                y += clickEnvelope * clickBand.step(z.next());
                clickEnvelope *= std::exp(-1.0 / (0.004 * fs));  // 4 ms (open)
            }
            sum[static_cast<std::size_t>(n)] += y;
        }
    }
    if (measurement != nullptr && firstGlide > 0.0) measurement->glideCent = 1200.0 * std::log2(firstGlide / std::max(1.0, lateGlide));
    const auto fade = std::min<std::int64_t>(frames, std::max<std::int64_t>(1, std::llround(0.005 * fs)));
    for (std::int64_t i = 0; i < frames; ++i)
    {
        double w = sum[static_cast<std::size_t>(i)] / s.outputReference;
        const std::int64_t rest = frames - 1 - i;
        if (rest < fade) w *= static_cast<double>(rest) / static_cast<double>(fade);
        mono[static_cast<std::size_t>(i)] = static_cast<float>(w);
    }
}

std::int64_t drumTail(const DrumPerformance& s, const DrumStrike& a, std::int64_t maximum)
{
    if (maximum <= 0 || a.rate <= 0 || !s.modes || s.modes->empty()) return std::max<std::int64_t>(0, maximum);
    const double damping = a.strike == Strike::Damped ? 6.0 : 1.0;
    double t60 = 0.0;
    for (const FellMode& m : *s.modes) t60 = std::max(t60, m.t60S / damping);
    // the strikes: the last one of a roll, `bounces` impacts per strike at a distance of 12 ms or that of the roll
    const double strikeSpan = (a.rollS > 0.0 ? a.rollS : 0.0) + std::max(1, s.bounces) * 0.012;
    // plus the contact (at most 30 ms per strike) and the envelopes of the noise (30 ms)
    const double seconds = strikeSpan + 0.03 + std::max(t60, 0.03);
    return std::min<std::int64_t>(maximum, static_cast<std::int64_t>(std::ceil(seconds * a.rate)));
}

}  // namespace lumi::core_models::drum
