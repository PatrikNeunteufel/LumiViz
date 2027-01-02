/**
 * @file FlutePipe.cpp
 * @brief Class 9: the tube of one fingering in the time domain, seen from the mouth (derivation in the header)
 */
#include "InstrumentModels/woodwind/FlutePipe.hpp"

#include "PipeFilterTools.hpp"

#include "InstrumentCore/Pool.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace lumi::core_models::woodwind
{

using namespace filters;

namespace
{

constexpr double kLipRadiusM = 3.9e-3;  // of the flute that `kFixedLipM` is given for

struct Seen
{
    Complex impedance;  // behind the lumped mass
    std::vector<OpeningFlow> flows;  // of all openings per flow in the mouth
};

/// Bore and the fixed part of the mouth, as the lumped mass sees them.
Seen seenFrom(const Mouth& fixed, const Bore& b, double hz, const Air& air)
{
    const TubeResponse t = mouthResponse(fixed, b, hz, air);
    const double w = 2.0 * kPi * hz;
    Seen s;
    s.impedance = t.impedance - w * w * air.density / (4.0 * kPi * air.speedOfSound);  // the radiation of the mouth stays in the time step
    s.flows = t.flows;
    for (OpeningFlow& f : s.flows) f.flow *= t.impedance;  // from per Pa to per flow
    return s;
}

/// `causalFir` that returns no more than it gets. Behind a mouth hole the reflection stays near 1 up to the end of the band, and the ringing that is
/// moved into the first samples lifts it above 1 there (by 3 % at 35 kHz). Where it does, the wanted reflection is taken down until it does not.
std::vector<double> passiveFir(std::vector<Complex> spectrum, std::size_t n, std::size_t length)
{
    constexpr double kMost = 0.9995;
    std::vector<double> h;
    std::vector<Complex> is(n / 2 + 1);
    for (int round = 0; round < 12; ++round)
    {
        h = causalFir(spectrum, n, length);
        std::vector<double> x(n, 0.0);
        std::copy(h.begin(), h.end(), x.begin());
        fft().forward(x, is);
        double most = 0.0;
        for (std::size_t k = 0; k <= n / 2; ++k)
        {
            const double m = std::abs(is[k]);
            most = std::max(most, m);
            if (m > kMost) spectrum[k] *= 0.999 * kMost / m;
        }
        if (most <= 1.0) break;
    }
    return h;
}

/// The impedance of the hole at which the tube is divided, without the loss of its jet.
Complex holeImpedance(const RegisterFilter& d, double hz) { return {d.resistance, 2.0 * kPi * hz * d.mass}; }

}  // namespace

double fixedLipM(const Mouth& mouth) { return mouth.holeInRadiusM > 0.0 ? kFixedLipM * mouth.lipRadiusM / kLipRadiusM : 0.0; }

double lumpedMass(const Mouth& mouth)
{
    return mouth.holeInRadiusM > 0.0 ? (mouth.lipLengthM - fixedLipM(mouth)) / (kPi * mouth.lipRadiusM * mouth.lipRadiusM) : mouth.massPerDensity;
}

double radiationResistance(double massPerDensity, const Air& air) { return massPerDensity * massPerDensity * air.density * 4.0 * kPi * air.speedOfSound; }

PipeFilter flutePipeFilter(const Flute& flute, const Fingering& fingering, const Air& air, int rate, const PipeTaps& tapsAt48)
{
    constexpr std::size_t kReflectionTaps = 2048;
    Bore b = fingeredBore(flute, fingering);
    b.stepM = tapsAt48.stepM;
    const std::size_t times = static_cast<std::size_t>(std::max(1, (rate + kTapsRate / 2) / kTapsRate)), n = tapsAt48.fft * times;
    const std::size_t taps = times * (tapsAt48.reflection > 0 ? tapsAt48.reflection : kReflectionTaps);
    Mouth fixed = flute.mouth;
    fixed.massPerDensity = 0.0;
    fixed.lipLengthM = fixedLipM(flute.mouth);

    PipeFilter f;
    f.rate = rate;
    f.density = air.density;
    const std::size_t hole = flute.divides && fingering.resonance == 2 ? registerHole(b) : b.holes.size();
    Bore above, below = b;
    if (hole < b.holes.size())
    {
        f.divided = registerFilter(b, b.holes[hole], air, rate, n, tapsAt48.section * times);
        above = part(b, 0.0, b.holes[hole].positionM);
        below = part(b, b.holes[hole].positionM, 1e9);
    }
    f.end.zc = waveImpedance(below, air);
    std::vector<Complex> r(n / 2 + 1), logMagnitude(n / 2 + 1);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const double hz = binHz(k, n, rate);
        double perWave = 0.0;  // total radiating flow per forward wave
        if (f.divided)
        {
            const TubeResponse t = tubeResponse(below, hz, air);
            r[k] = (t.impedance - f.end.zc) / (t.impedance + f.end.zc);
            // up through hole and bore: pressure and flow for a forward wave of 1
            const Complex p = 1.0 + r[k], out = p / holeImpedance(*f.divided, hz), u = (1.0 - r[k]) / f.end.zc;
            const ChainMatrix m = chainMatrix(above, hz, air);
            std::vector<OpeningFlow> flows = t.flows;
            for (OpeningFlow& x : flows) x.flow *= p, x.placeM += b.holes[hole].positionM;
            OpeningFlow atHole, atMouth;
            atHole.flow = out, atHole.placeM = b.holes[hole].positionM;
            atMouth.flow = -(m.c * p + m.d * (u + out));
            flows.push_back(atHole), flows.push_back(atMouth);
            perWave = radiatingFlow(flows, hz, air);
        }
        else
        {
            const Seen s = seenFrom(fixed, b, hz, air);
            r[k] = (s.impedance - f.end.zc) / (s.impedance + f.end.zc);
            perWave = radiatingFlow(s.flows, hz, air) * std::abs(1.0 - r[k]) / f.end.zc;
        }
        r[k] *= fadeAt(k, n);
        logMagnitude[k] = std::log(std::max(1e-12, 0.5 * air.density * hz * perWave));
    }
    realAtEnds(r);
    f.end.reflection = passiveFir(r, n, taps);
    f.end.radiation = fixedFir(minimumPhase(logMagnitude, n), n, tapsAt48.radiation * times);
    f.end.stream = StreamFilter({&f.end.reflection});
    f.outside = outsideSpectrum(f.end.radiation);
    return f;
}

FlutePipes::FlutePipes(Flute instrument)
    : m_instrument(std::make_shared<const Flute>(std::move(instrument))), m_air(airAt(m_instrument->celsius)), m_slots(std::make_unique<Slot[]>(kKeys))
{
}

FlutePipes::FlutePipes(const PipeScale& scale, int from, int to)
    : m_scale(scale), m_from(std::max(0, from)), m_to(std::min(kKeys - 1, to)), m_air(airAt(scale.celsius)), m_slots(std::make_unique<Slot[]>(kKeys))
{
}

const FlutePipes::Note* FlutePipes::at(int key) const
{
    if (key < m_from || key > m_to) return nullptr;
    Slot& s = m_slots[static_cast<std::size_t>(key)];
    std::call_once(s.once, [&] {
        Note n;
        n.flute = m_instrument ? m_instrument : std::make_shared<const Flute>(organPipe(key, m_scale));
        n.fingering = fingeringFor(*n.flute, key);
        if (n.fingering == nullptr) return;
        n.filter = std::make_shared<const PipeFilter>(flutePipeFilter(*n.flute, *n.fingering, m_air));
        s.note = std::move(n);
    });
    return s.note.filter != nullptr ? &s.note : nullptr;
}

void FlutePipes::prepare(std::span<const int> keys) const
{
    parallelPer(keys.size(), [&](std::size_t i) { (void)at(keys[i]); });
}

}  // namespace lumi::core_models::woodwind
