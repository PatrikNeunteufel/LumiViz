/**
 * @file BlowingThreshold.cpp
 * @brief Test bench for the blowing threshold at the `lipReed` core (derivation in the header of `BlowingThreshold.hpp`)
 */
#include "InstrumentMeasure/BlowingThreshold.hpp"

#include "InstrumentCore/Fft.hpp"
#include "InstrumentModels/common/Tube.hpp"
#include "InstrumentModels/common/TubeLoop.hpp"
#include "InstrumentModels/common/WaveLoop.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>

namespace lumi::measure
{

using core_models::Complex;
using core_models::brass::BrassStroke;
using core_models::brass::BrassInner;
using core_models::brass::BrassPerformance;
using core_models::brass::BrassController;

namespace
{

constexpr double kPi = std::numbers::pi;

// Core in the time domain: rise, two windows, duration (s). On the alphorn the oscillation just above the threshold grows
// only with σ ≈ 1–3 1/s (trombone 10–14): the windows are 0.9 s apart
constexpr double kRiseS = 0.1;
constexpr double kWindow1From = 0.30, kWindow1To = 0.60;
constexpr double kWindow2From = 1.20, kWindow2To = 1.50;
constexpr int kRate = 48000;

/// RMS and peak-to-peak around the least-squares line (the static pressure settles slowly), mean, and the tone from the
/// rising zero crossings around that line.
struct Window
{
    double rms = 0.0, peakToPeak = 0.0, mean = 0.0, hz = 0.0;
};

Window measureTone(const std::vector<double>& x, double fromS, double toS)
{
    Window f;
    const auto from = static_cast<std::size_t>(fromS * kRate), to = std::min(x.size(), static_cast<std::size_t>(toS * kRate));
    if (to <= from + 2) return f;
    // the least-squares line over the index relative to the center
    const double count = static_cast<double>(to - from), center = 0.5 * (count - 1.0);
    double sum = 0.0, sumTx = 0.0, sumTt = 0.0;
    for (std::size_t i = from; i < to; ++i)
    {
        const double t = static_cast<double>(i - from) - center;
        sum += x[i];
        sumTx += t * x[i];
        sumTt += t * t;
    }
    f.mean = sum / count;
    const double slope = sumTt > 0.0 ? sumTx / sumTt : 0.0;
    const auto rest = [&](std::size_t i) { return x[i] - f.mean - slope * (static_cast<double>(i - from) - center); };
    double q = 0.0, lo = 1e300, hi = -1e300;
    double first = -1.0, last = -1.0;
    int passes = 0;
    for (std::size_t i = from; i < to; ++i)
    {
        const double w = rest(i);
        q += w * w;
        lo = std::min(lo, w);
        hi = std::max(hi, w);
        if (i > from)
        {
            const double v = rest(i - 1);
            if (v < 0.0 && w >= 0.0)
            {
                const double t = (static_cast<double>(i - 1) + v / (v - w)) / kRate;
                if (first < 0.0) first = t;
                last = t;
                ++passes;
            }
        }
    }
    f.rms = std::sqrt(q / static_cast<double>(to - from));
    f.peakToPeak = hi - lo;
    if (passes >= 3 && last > first) f.hz = (passes - 1) / (last - first);
    return f;
}

/// One run of the core with a fixed lip and fixed pressure; the pressure in the cup per frame.
bool computeCup(const BrassPerformance& s, double lipHz, double extraM, double pressurePa, double blowS, double durationS,
                  std::vector<double>& cup, BrassInner* outer = nullptr)
{
    BrassPerformance t = s;
    if (blowS > 0.0) t.blowS = blowS;
    BrassStroke a;
    // one playable key; the lip sits at `lipHz` with ratio 1
    a.chain = {{0.0, s.keys.empty() ? s.noteMin : s.keys.front().note, lipHz}};
    a.expression = 0.0;
    a.holdS = outer != nullptr ? durationS : durationS + 1.0;
    a.rate = kRate;
    const BrassController st{{1.0}, {extraM}, pressurePa};
    BrassInner inner;
    inner.rememberCup = outer == nullptr;
    std::vector<float> mono;
    core_models::brass::computeBrassToneControlled(t, a, st, mono, static_cast<std::int64_t>(std::llround(durationS * kRate)), &inner);
    cup = std::move(inner.cup);
    if (outer != nullptr) *outer = std::move(inner);
    for (const double w : cup)
        if (!std::isfinite(w)) return false;
    return true;
}

}  // namespace

LipLinear lipFrom(const BrassPerformance& s)
{
    LipLinear l;
    l.massPerArea = s.lipMassPerArea;
    l.massAtHz = s.lipMassAtHz;
    l.massExponent = s.lipMassExponent;
    l.qFactor = s.lipQFactor;
    l.widthM = s.lipWidthM;
    l.gapM = s.lipGapM;
    // LR25 a: H0 = H_ref·(f_L/f_ref)^k = (H_ref·f_ref^(−k))·f_L^k
    if (s.lipGapAtHz > 0.0)
    {
        l.gapTimesHz = s.lipGapExponent == -1.0 ? s.lipGapM * s.lipGapAtHz : s.lipGapM * std::pow(s.lipGapAtHz, -s.lipGapExponent);
        l.gapExponent = -s.lipGapExponent;
    }
    l.transverseStrength = s.lipTransverseStrength;
    l.transverseRatio = s.lipTransverseRatio;
    l.transverseQFactor = s.lipTransverseQFactor;
    l.transverseAtHz = s.lipTransverseAtHz;
    l.transverseExponent = s.lipTransverseExponent;
    l.transverseMax = s.lipTransverseMax;
    l.transverseRounding = s.lipTransverseRounding;
    l.air = s.air();
    return l;
}

AdmittanceGrid gridFrom(const std::function<Complex(double)>& z, double fromHz, double toHz, double stepHz, double dcZ)
{
    AdmittanceGrid r;
    r.fromHz = fromHz;
    r.stepHz = stepHz;
    r.dcZ = dcZ;
    const auto n = static_cast<std::size_t>(std::floor((toHz - fromHz) / stepHz + 1e-9)) + 1;
    r.y.resize(n);
    for (std::size_t i = 0; i < n; ++i) r.y[i] = 1.0 / z(fromHz + static_cast<double>(i) * stepHz);
    return r;
}

AdmittanceGrid gridOfBore(const BrassPerformance& s, double extraM, double toHz, double stepHz)
{
    const core_models::Air air = s.air();
    const core_models::Bore b = core_models::brass::wholeBore(s, extraM);
    return gridFrom([&](double hz) { return core_models::inputImpedance(b, hz, air); }, 15.0, toHz, stepHz, 0.0);
}

std::vector<ImpedancePeak> peaksFrom(const AdmittanceGrid& r)
{
    std::vector<ImpedancePeak> sp;
    for (std::size_t i = 1; i + 1 < r.y.size(); ++i)
    {
        const double a = 1.0 / std::abs(r.y[i - 1]), b = 1.0 / std::abs(r.y[i]), d = 1.0 / std::abs(r.y[i + 1]);
        if (b > a && b >= d)
        {
            const double v = 0.5 * (a - d) / (a - 2.0 * b + d);
            sp.push_back({r.fromHz + (static_cast<double>(i) + v) * r.stepHz, b});
        }
    }
    return sp;
}

Threshold thresholdAt(const AdmittanceGrid& r, const LipLinear& l, double lipHz)
{
    const core_models::Air& air = l.air;
    const double wl = 2.0 * kPi * lipHz;
    // 34m-10g-2b: the mass as a law over the lip frequency (without a law the fixed value, bit for bit)
    const double mu = l.massAtHz > 0.0 && l.massExponent != 0.0 ? l.massPerArea * std::pow(lipHz / l.massAtHz, l.massExponent)
                                                                  : l.massPerArea;
    const double hRest = l.gapTimesHz <= 0.0         ? l.gapM
                         : l.gapExponent == 1.0 ? l.gapTimesHz / lipHz
                                                  : l.gapTimesHz * std::pow(lipHz, -l.gapExponent);
    // 34m-10g: the second oscillation closes with the pressure across the lip (statically −a2 · Δp / (µ w2²))
    const bool transverse = l.transverseStrength > 0.0;
    // 34m-10g-2e (LQ1 a): a2 as a law over the lip frequency (without a law the fixed value)
    const double a2 = l.transverseAtHz > 0.0
                          ? core_models::brass::transverseLaw(l.transverseStrength, l.transverseAtHz, l.transverseExponent, l.transverseMax, l.transverseRounding, lipHz)
                          : l.transverseStrength;
    const double w2 = wl * l.transverseRatio;
    const auto rest = [&](double pm) {
        const double h = hRest + pm / (mu * wl * wl);
        return transverse ? h - a2 * pm / (mu * w2 * w2) : h;
    };
    const auto equilibrium = [&](double pm, double& h0, double& pressure) {
        h0 = rest(pm);
        pressure = pm + r.dcZ * l.widthM * h0 * std::sqrt(2.0 * pm / air.density);
    };
    Threshold best;
    bool hasPrevious = false;
    double fPrevious = 0.0, pmPrevious = 0.0, hzPrevious = 0.0;
    const auto i0 = static_cast<std::size_t>(std::max(0.0, std::ceil((lipHz - r.fromHz) / r.stepHz)));
    for (std::size_t i = i0; i < r.y.size(); ++i)
    {
        const double hz = r.fromHz + static_cast<double>(i) * r.stepHz;
        if (hz > 2.5 * lipHz) break;
        const Complex y = r.y[i];
        const double om = 2.0 * kPi * hz;
        const double d = (wl * wl - om * om) * (wl * wl - om * om) + (om * wl / l.qFactor) * (om * wl / l.qFactor);
        double imG = -(om * wl / l.qFactor) / d / mu, reG = (wl * wl - om * om) / d / mu;
        if (transverse)
        {
            const double d2 = (w2 * w2 - om * om) * (w2 * w2 - om * om) + (om * w2 / l.transverseQFactor) * (om * w2 / l.transverseQFactor);
            imG -= a2 * (-(om * w2 / l.transverseQFactor) / d2 / mu);
            reG -= a2 * ((w2 * w2 - om * om) / d2 / mu);
        }
        // A = −Im(Y) / Im(K) must be positive: with one oscillation only with a compliant load (Im Y > 0)
        if (transverse ? (imG == 0.0 || -y.imag() / imG <= 0.0) : y.imag() <= 0.0)
        {
            hasPrevious = false;
            continue;
        }
        const double a = -y.imag() / imG;
        const double pm = 0.5 * air.density * (a / l.widthM) * (a / l.widthM);
        const double h0 = rest(pm);
        if (h0 <= 0.0)
        {
            hasPrevious = false;
            continue;
        }
        const double b = l.widthM * h0 / std::sqrt(2.0 * air.density * pm);
        const double f = y.real() + a * reG + b;
        if (hasPrevious && (f > 0.0) != (fPrevious > 0.0))
        {
            const double t = fPrevious / (fPrevious - f);
            const double p = pmPrevious + t * (pm - pmPrevious);
            double hSteady = 0.0, pressure = 0.0;
            equilibrium(p, hSteady, pressure);
            if (best.pressurePa == 0.0 || pressure < best.pressurePa) best = {pressure, hzPrevious + t * (hz - hzPrevious), lipHz, hSteady};
        }
        hasPrevious = true;
        fPrevious = f;
        pmPrevious = pm;
        hzPrevious = hz;
    }
    return best;
}

std::vector<PeakThreshold> thresholdPerPeak(const AdmittanceGrid& r, const LipLinear& l, double lipFromHz, double lipToHz)
{
    const std::vector<ImpedancePeak> sp = peaksFrom(r);
    std::vector<PeakThreshold> per(sp.size());
    for (std::size_t n = 0; n < sp.size(); ++n) per[n].peak = sp[n];
    if (sp.empty()) return per;
    for (double fl = lipFromHz; fl < lipToHz; fl *= 1.005)
    {
        const Threshold s = thresholdAt(r, l, fl);
        if (s.pressurePa <= 0.0) continue;
        std::size_t n = 0;
        while (n + 1 < sp.size() && sp[n + 1].hz < s.hz) ++n;
        if (sp[n].hz > s.hz) continue;
        if (per[n].threshold.pressurePa == 0.0 || s.pressurePa < per[n].threshold.pressurePa) per[n].threshold = s;
    }
    return per;
}

Complex LoopImpedance::at(double hz) const
{
    if (z.size() < 2 || binHz <= 0.0) return {};
    const double k = std::clamp(hz / binHz, 0.0, static_cast<double>(z.size() - 1));
    const auto i = std::min(static_cast<std::size_t>(k), z.size() - 2);
    const double t = k - static_cast<double>(i);
    return z[i] + t * (z[i + 1] - z[i]);
}

LoopImpedance loopImpedance(const BrassPerformance& s, double extraM, int rate)
{
    // the filters and poles are prepared for 48 kHz (`prepare`)
    (void)rate;
    BrassPerformance t = s;
    const core_models::Air air = t.air();
    if (!t.prepared) core_models::brass::prepare(t);
    const core_models::brass::BrassPrepared& vb = *t.prepared;
    const bool modal = t.resonator == core_models::brass::Resonator::Modal;
    std::unique_ptr<core_models::WaveLoop> loop;
    std::unique_ptr<core_models::ModalCore> coreModal;
    if (modal)
        coreModal = std::make_unique<core_models::ModalCore>(vb.impedance);
    else
    {
        loop = std::make_unique<core_models::WaveLoop>(vb.term, vb.closed.front(), t.bore.cylinderLengthM + extraM, kRate, air);
        if (vb.extraWholeM > 0.0)
        {
            loop->setSecondSet(vb.whole.front());
            loop->setMix(std::clamp(extraM / vb.extraWholeM, 0.0, 1.0));
        }
    }
    constexpr std::size_t kMeasureLength = std::size_t{1} << 17;
    constexpr std::size_t kFft = std::size_t{1} << 19;
    std::vector<double> h(kFft, 0.0);
    double total = 0.0, late = 0.0;
    for (std::size_t n = 0; n < kMeasureLength; ++n)
    {
        // the pressure at the lip in response to a flow impulse of 1 m³/s in one sample (linear)
        const double u = n == 0 ? 1.0 : 0.0;
        if (modal)
        {
            h[n] = coreModal->previous() + coreModal->passThrough() * u;
            coreModal->after(u);
        }
        else
        {
            h[n] = loop->previous() + loop->passThrough() * u;
            (void)loop->after(u);
        }
        total += h[n] * h[n];
        if (n >= kMeasureLength - kMeasureLength / 8) late += h[n] * h[n];
    }
    const int coreRate = kRate;
    LoopImpedance z;
    z.rate = coreRate;
    z.binHz = static_cast<double>(coreRate) / static_cast<double>(kFft);
    z.hasDecayed = std::isfinite(total) && late <= 1e-8 * total;
    z.z.resize(kFft / 2 + 1);
    core_models::fft().forward(h, z.z);
    z.dcZ = z.z.front().real();
    return z;
}

std::vector<double> cupContour(const BrassPerformance& s, double lipHz, double extraM, double pressurePa, double durationS)
{
    std::vector<double> cup;
    (void)computeCup(s, lipHz, extraM, pressurePa, kRiseS, durationS, cup);
    return cup;
}

CoreRun coreRun(const BrassPerformance& s, double lipHz, double extraM, double pressurePa)
{
    CoreRun l;
    std::vector<double> cup;
    l.isFinite = computeCup(s, lipHz, extraM, pressurePa, kRiseS, kWindow2To, cup);
    if (!l.isFinite) return l;
    const Window a = measureTone(cup, kWindow1From, kWindow1To), b = measureTone(cup, kWindow2From, kWindow2To);
    // below 1e-9 of the blowing pressure only rounding noise is left: the window counts as decayed
    const double noiseFloor = 1e-9 * std::max(1.0, pressurePa);
    if (b.rms <= noiseFloor)
        l.growth = -1e3;
    else
        l.growth = std::log(b.rms / std::max(a.rms, noiseFloor)) / (kWindow2From - kWindow1From);
    l.fluctuation = b.peakToPeak / std::max(1.0, pressurePa);
    l.hz = b.hz;
    l.cupMean = b.mean;
    return l;
}

namespace
{

/// The smallest pressure between `fromPa` and `toPa` at which `onProgress` holds: first a grid in ln P (above the threshold
/// the oscillation can die out again at high pressure, because the lip is then wide open), then bisection between the last
/// point below and the first above. `onProgress` returns the tone (0 where it is not measured).
template <typename OnProgress>
CoreThreshold searchThreshold(double fromPa, double toPa, int grid, int steps, OnProgress onProgress)
{
    CoreThreshold k;
    const double lv = std::log(fromPa), lb = std::log(toPa);
    double hz = 0.0;
    int first = -1;
    for (int i = 0; i < grid && first < 0; ++i)
        if (onProgress(std::exp(lv + (lb - lv) * i / (grid - 1)), hz)) first = i;
    if (first < 0) return k;
    if (first == 0)
    {
        k.pressurePa = fromPa;
        k.hz = hz;
        k.belowFrom = true;
        return k;
    }
    double lo = lv + (lb - lv) * (first - 1) / (grid - 1), hi = lv + (lb - lv) * first / (grid - 1);
    for (int i = 0; i < steps; ++i)
    {
        const double m = 0.5 * (lo + hi);
        double h = 0.0;
        if (onProgress(std::exp(m), h))
        {
            hi = m;
            hz = h;
        }
        else
            lo = m;
    }
    k.pressurePa = std::exp(0.5 * (lo + hi));
    k.hz = hz;
    return k;
}

constexpr int kGrid = 13;

}  // namespace

CoreThreshold coreThreshold(const BrassPerformance& s, double lipHz, double extraM, double fromPa, double toPa, int steps)
{
    return searchThreshold(fromPa, toPa, kGrid, steps, [&](double p, double& hz) {
        const CoreRun l = coreRun(s, lipHz, extraM, p);
        hz = l.hz;
        return l.isAboveThreshold();
    });
}

CoreThreshold tunerThreshold(const BrassPerformance& s, double lipHz, double extraM, double fromPa, double toPa, int steps)
{
    return searchThreshold(fromPa, toPa, kGrid, steps, [&](double p, double& hz) {
        hz = 0.0;
        std::vector<double> cup;
        BrassInner inner;
        if (!computeCup(s, lipHz, extraM, p, 0.0, 0.4, cup, &inner)) return false;
        const double fluctuation = inner.cupMax > inner.cupMin ? (inner.cupMax - inner.cupMin) / std::max(1.0, inner.pressureMax) : 0.0;
        return std::isfinite(fluctuation) && fluctuation >= 0.3;
    });
}

}  // namespace lumi::measure
