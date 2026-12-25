/**
 * @file ToneBarTuning.cpp
 * @brief The tuner of the `bar` core (derivation and origin in the header of `ToneBarTuning.hpp`)
 */
#include "InstrumentMeasure/ToneBarTuning.hpp"

#include "InstrumentMeasure/Cancellation.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentModels/tonebar/ToneBarCore.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <span>
#include <string>
#include <vector>

namespace lumi::measure
{

using namespace core_models::tonebar;
using core_models::EvidenceLevel;
using core_models::Curve;

namespace
{

double hzOf(int note)
{
    return 440.0 * std::exp2((note - 69) / 12.0);
}

double rms(std::span<const float> values)
{
    if (values.empty()) return 0.0;
    double s = 0.0;
    for (const float w : values) s += static_cast<double>(w) * w;
    return std::sqrt(s / static_cast<double>(values.size()));
}

double dB(double x)
{
    return x > 0.0 ? 20.0 * std::log10(x) : -300.0;
}

Curve constant(double value, std::string origin, std::vector<std::string> sources, const ToneBarPerformance& s)
{
    Curve k = core_models::constantCurve(value, EvidenceLevel::Calculation, std::move(origin), s.noteMin, s.noteMax);
    k.sources = std::move(sources);
    return k;
}

bool contains(const std::vector<std::string>& names, std::string_view name)
{
    return std::find(names.begin(), names.end(), name) != names.end();
}

}  // namespace

Curve toneBarPartnerLevel(const ToneBarPerformance& performance)
{
    if (performance.partner == PartnerKind::None || (performance.pickupPoint != PickupPoint::Acoustic && performance.pickupPoint != PickupPoint::Bridge))
        return constant(1.0, "without effect: no acoustic partner", {"lumiviz"}, performance);
    // IC setzePartnerAbstrahl (before normalizing: reference 1)
    ToneBarPerformance s = performance;
    s.outputReference = 1.0;
    char target[96];
    std::snprintf(target, sizeof target, "+%g dB with the partner at key %d", s.partnerTargetDb, s.partnerTargetNote);
    const std::string origin = std::string("tuned through the model: ") + target + " (\"by as much as 15 dB\", Rucz & Ulveczki 2021 p. 7)";
    ToneBarStroke a;
    a.note = s.partnerTargetNote;
    a.hz = hzOf(s.partnerTargetNote);
    a.velocityLevel = -6;
    const auto frames = static_cast<std::int64_t>(0.5 * a.rate);
    ToneBarPerformance without = s;
    without.partner = PartnerKind::None;
    std::vector<float> tone;
    computeToneBarTone(without, a, tone, frames);
    const double reference = rms(tone);
    double bottom = -6.0, top = 6.0;  // log10 of the weight
    for (int i = 0; i < 40; ++i)
    {
        checkCancel();
        const double center = 0.5 * (bottom + top);
        s.partnerRadiation = constant(std::pow(10.0, center), origin, {"rucz2021"}, s);
        computeToneBarTone(s, a, tone, frames);
        if (dB(rms(tone) / reference) < s.partnerTargetDb)
            bottom = center;
        else
            top = center;
    }
    return constant(std::pow(10.0, 0.5 * (bottom + top)), origin, {"rucz2021"}, s);
}

double toneBarPlayingHz(const ToneBarMeasurement& measurement, int rate)
{
    if (measurement.held.empty()) return 0.0;
    const Pitch th = pitch(measurement.held, rate, 30.0, 4000.0);
    std::vector<double> hz;
    for (const double x : th.hz)
        if (x > 0.0) hz.push_back(x);
    if (hz.size() <= th.hz.size() / 2) return 0.0;
    std::nth_element(hz.begin(), hz.begin() + static_cast<std::ptrdiff_t>(hz.size() / 2), hz.end());
    return hz[hz.size() / 2];
}

BowWindow toneBarBowWindow(const ToneBarPerformance& s)
{
    BowWindow out;
    if (!s.bow)
    {
        for (int i = 0; i < 3; ++i)
        {
            out.bottom[static_cast<std::size_t>(i)] = constant(1.0, "without effect: no bow", {"lumiviz"}, s);
            out.top[static_cast<std::size_t>(i)] = constant(1.0, "without effect: no bow", {"lumiviz"}, s);
        }
        return out;
    }
    // IC stimmeBogen (derivation in the header)
    std::vector<double> grid;
    for (double f = 1e-2; f <= 200.0; f *= std::pow(2.0, 0.125)) grid.push_back(f);
    std::vector<int> notes;
    for (int n = s.noteMin; n <= s.noteMax; n += 3) notes.push_back(n);
    if (notes.back() != s.noteMax) notes.push_back(s.noteMax);
    const std::array<double, 3> vbs = {s.bowVbPp, std::sqrt(s.bowVbPp * s.bowVbFf), s.bowVbFf};
    std::vector<std::array<double, 2>> window(3 * notes.size(), {0.0, 0.0});
    parallelCancellable(3 * notes.size(), [&](std::size_t jj) {
        const std::size_t j = jj / 3, velocityLevel = jj % 3;
        const int note = notes[j];
        const double vb = vbs[velocityLevel];
        std::vector<double> level(grid.size(), 0.0), cent(grid.size(), 1e9), adhesion(grid.size(), 0.0);
        for (std::size_t i = 0; i < grid.size(); ++i)
        {
            checkCancel();
            ToneBarStroke a;
            a.note = note;
            a.hz = 440.0 * std::exp2((note - 69) / 12.0);
            a.bowed = true;
            a.holdS = 0.8;
            a.bowForceN = grid[i];
            a.bowVbMS = vb;
            std::vector<float> tone;
            ToneBarMeasurement m;
            const auto frames = static_cast<std::int64_t>(0.8 * a.rate);
            computeToneBarTone(s, a, tone, frames, &m);
            double e = 0.0;
            for (std::int64_t k = frames / 2; k < frames; ++k) e += double(tone[static_cast<std::size_t>(k)]) * tone[static_cast<std::size_t>(k)];
            level[i] = e;
            const double playingHz = toneBarPlayingHz(m, a.rate);
            if (playingHz > 0.0) cent[i] = 1200.0 * std::log2(playingHz / (a.hz * core_models::valueAtNote(s.fundamentalPerNote, note, core_models::Scale::Linear)));
            adhesion[i] = m.stickShare;
        }
        std::vector<bool> isPlaying(grid.size(), false);
        for (std::size_t i = 0; i < grid.size(); ++i)
            isPlaying[i] = level[i] > 100.0 * level[0] && std::abs(cent[i]) < 15.0 && adhesion[i] > 0.05 && adhesion[i] < 0.98;
        std::size_t bestA = 0, bestL = 0;
        for (std::size_t i = 0; i < grid.size();)
        {
            if (!isPlaying[i])
            {
                ++i;
                continue;
            }
            std::size_t k = i;
            while (k < grid.size() && isPlaying[k]) ++k;
            if (k - i > bestL)
            {
                bestL = k - i;
                bestA = i;
            }
            i = k;
        }
        if (bestL == 0) return;
        std::size_t lo = bestA, hi = bestA + bestL - 1;
        if (bestL >= 4)
        {
            ++lo;
            --hi;
        }
        window[jj] = {grid[lo], grid[hi]};
    });
    for (std::size_t velocityLevel = 0; velocityLevel < 3; ++velocityLevel)
        for (int q = 0; q < 2; ++q)
        {
            Curve k;
            k.evidenceLevel = EvidenceLevel::Calculation;
            k.origin = "window of the bow force at the model (tuner): starts (+20 dB), +-15 cent at f_1, sticking 5-98 %";
            k.sources = {"lumiviz"};
            for (std::size_t j = 0; j < notes.size(); ++j)
            {
                const double w = window[3 * j + velocityLevel][static_cast<std::size_t>(q)];
                if (w > 0.0) k.points.push_back({notes[j], w});
            }
            (q == 0 ? out.bottom : out.top)[velocityLevel] = k;
        }
    return out;
}

Tuner toneBarTuner()
{
    return Tuner{std::string(kCoreName), [](const core_models::Factory& factory, const core_models::Values& values, const std::vector<std::string>& names) {
                       ToneBarPerformance s = performanceFrom(values);
                       TunedValues out;
                       // KS2 a: first the level of the partner, the windows use it
                       if (contains(names, kPartnerLevel))
                       {
                           s.partnerRadiation = toneBarPartnerLevel(s);
                           out.emplace_back(std::string(kPartnerLevel), s.partnerRadiation);
                       }
                       bool windowRenewed = false;
                       for (int i = 0; i < 3; ++i) windowRenewed = windowRenewed || contains(names, kBowLow[i]) || contains(names, kBowHigh[i]);
                       if (!windowRenewed) return out;
                       // IC: the windows after `normalize` — with the performance's reference that belongs to this level
                       if (s.bow)
                       {
                           core_models::Values w = values;
                           w.set(std::string(kPartnerLevel), s.partnerRadiation);
                           // the reference's test tone is struck: the windows have no effect there — if they are
                           // missing (on first tuning), a placeholder stands in so that the table accepts the values
                           for (int i = 0; i < 3; ++i)
                               for (const std::string_view n : {kBowLow[i], kBowHigh[i]})
                                   if (const core_models::Value* old = w.find(n); old == nullptr || !std::holds_alternative<Curve>(*old) ||
                                                                           std::get<Curve>(*old).points.empty())
                                       w.set(std::string(n), constant(1.0, "placeholder", {"lumiviz"}, s));
                           const double reference = core_models::normalizeByTable(factory, kCoreName, w);
                           s.outputReference = reference > 0.0 ? reference : 1.0;
                       }
                       const BowWindow f = toneBarBowWindow(s);
                       for (int i = 0; i < 3; ++i)
                       {
                           if (contains(names, kBowLow[i])) out.emplace_back(std::string(kBowLow[i]), f.bottom[static_cast<std::size_t>(i)]);
                           if (contains(names, kBowHigh[i])) out.emplace_back(std::string(kBowHigh[i]), f.top[static_cast<std::size_t>(i)]);
                       }
                       return out;
                   }};
}

}  // namespace lumi::measure
