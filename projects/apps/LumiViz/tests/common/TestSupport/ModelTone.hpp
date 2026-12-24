/**
 ****************************************************************************************
 * @file   ModelTone.hpp
 * @brief  7.5.9 (SM4 b): the tone of the model for the search — per key the three layers v6, v10, v16 computed as in the
 *         program, measured against the structure of the target and compared with target and tolerance
 *         (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S155/S156/S161: K4 a, K5 a, D1 a, SG1 a, ZF5 a)
 *
 * @details
 * An evaluation is a set of curves (one `HammerString`) at all keys: per key three tones at the velocity levels of the
 * layers v6, v10, v16 (−20, −12, 0 dB; SG1 a), held for as long as the structure of *Salamander* extends at the key, plus
 * 1.5 s (K5 a, at least 2 s), measured with `measureTone` (channel mean, `envelopes`) and against the structure
 * (`modelQuantities`), compared with `compare` (`TargetSum.hpp`). `valuesFrom` computes many evaluations at once:
 * all tones of all strings on one pool, the longest first — each tone computes on its own, the result is the same
 * as one after the other (`core::parallelJe`, InstrumentCore). At most `core::kPoolMax` threads: the processor is at its
 * thermal limit, more of them make the calculation slower (S156, `LUMIVIZ_75_TIME`).
 ****************************************************************************************
 */

#pragma once

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "ModelMeasurement.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"
#include "InstrumentMeasure/TargetSum.hpp"

#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"
#include "GrandPianoLayer.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"

#include <QString>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <functional>
#include <numeric>
#include <thread>
#include <vector>

namespace modeltest
{

// The pool (`parallelJe`, `poolThreads`, at most 11 threads) has been in InstrumentCore/Pool.hpp since S175 (KN2 a).
using lumi::core_models::parallelPer;
using lumi::core_models::poolThreads;

/// The grand piano of the probe and the search with the string `stringIndex` (soundboard `steinway_d`, undamped from 89
/// per D1 a).
inline lumi::loop::Instrument grandPianoWith(const lumi::core_models::hammer::HammerString& stringIndex)
{
    lumi::loop::Instrument instrument = grandPiano(QStringLiteral("lib:steinway_d"), &stringIndex);
    grandpianotest::setUndampedFrom(instrument.layers[0], 89);  // D1 a
    return instrument;
}

/// The layers of the search (SG1 a): v6, v10, v16.
inline constexpr std::array<int, 3> kSearchLayers{6, 10, 16};

/// How long a tone of the search is held (K5 a): the latest end of the partial structures plus 1.5 s, at least 2 s.
inline int durationMsFrom(const lumi::measure::ToneStructure& structure)
{
    std::size_t to = 0;
    for (const lumi::measure::PartialStructure& s : structure)
        if (s.present) to = std::max(to, s.to);
    const int ms = static_cast<int>(static_cast<double>(to) * lumi::measure::Settings{}.stepS * 1000.0) + 1500;
    return std::max(ms, 2000);
}

/// A tone of the model measured like *Salamander* (channel mean and envelopes, without phantom partials).
struct LayerMeasurement
{
    lumi::measure::ToneEnvelopes envelopes;
    std::array<lumi::measure::ChannelMeasurement, 2> measurement;
};

inline LayerMeasurement measureLayer(const lumi::loop::Instrument& instrument, int midi, int layer, int durationMs)
{
    lumi::loop::ToneSpec a;
    a.height = midi;
    a.durationMs = durationMs;
    a.velocityLevel = velocityLevelOfLayer(layer);
    const lumi::loop::Sound sound = lumi::loop::renderTone(instrument, a, kRate);
    LayerMeasurement m;
    m.measurement = lumi::measure::measureTone(sound.data, kRate, lumi::measure::keyFrequency(midi), lumi::core_models::fft(), false, nullptr, nullptr,
                                        &m.envelopes);
    return m;
}

/// The quantities of the model at a key from its three layers.
inline std::vector<lumi::measure::QuantityPerLayer> quantitiesFrom(const std::vector<LayerMeasurement>& layers, const lumi::measure::ToneStructure& structure)
{
    std::vector<lumi::measure::ToneEnvelopes> h;
    std::vector<std::array<lumi::measure::ChannelMeasurement, 2>> m;
    for (const LayerMeasurement& e : layers)
    {
        h.push_back(e.envelopes);
        m.push_back(e.measurement);
    }
    return lumi::measure::modelQuantities(h, m, structure);
}

/// The quantities of the model with the string `stringIndex` at a key (three layers on the pool).
inline std::vector<lumi::measure::QuantityPerLayer> modelAt(const lumi::core_models::hammer::HammerString& stringIndex, int midi, const lumi::measure::ToneStructure& structure)
{
    const lumi::loop::Instrument instrument = grandPianoWith(stringIndex);
    const int durationMs = durationMsFrom(structure);
    std::vector<LayerMeasurement> layers(kSearchLayers.size());
    parallelPer(kSearchLayers.size(),
               [&](std::size_t i) { layers[i] = measureLayer(instrument, midi, kSearchLayers[i], durationMs); }, poolThreads());
    return quantitiesFrom(layers, structure);
}

/// An evaluation: the sum per key, plus Σ r² over all keys.
struct Evaluation
{
    std::vector<lumi::measure::KeySum> keys;
    double sum = 0.0;
};

/// Many evaluations at once: per string all `keys` at the layers of the search, all tones on one pool (the longest
/// first). `seconds` (if given) receives the compute time of the whole call. `threads` 0 = `poolThreads()`; 1 computes
/// on the calling thread — for when the call itself already runs on a pool (`fitting`, ME3 a: `parallelJe`
/// does not nest).
inline std::vector<Evaluation> valuesFrom(const std::vector<lumi::core_models::hammer::HammerString>& strings, const std::vector<int>& keys,
                                        const lumi::measure::Structures& structures, const lumi::measure::Targets& targets, double* seconds = nullptr,
                                        unsigned threads = 0)
{
    const auto start = std::chrono::steady_clock::now();
    std::vector<lumi::loop::Instrument> instruments;
    for (const lumi::core_models::hammer::HammerString& s : strings) instruments.push_back(grandPianoWith(s));
    const auto structureAt = [&structures](int midi) {
        const auto it = structures.find(midi);
        return it != structures.end() ? it->second : lumi::measure::ToneStructure{};
    };
    std::vector<int> duration;
    for (const int m : keys) duration.push_back(durationMsFrom(structureAt(m)));

    // one job per tone (string, key, layer); the longest first, so that the pool does not wait for a single one at the end
    const std::size_t per = kSearchLayers.size();
    const std::size_t number = strings.size() * keys.size() * per;
    std::vector<std::size_t> series(number);
    std::iota(series.begin(), series.end(), std::size_t{0});
    std::stable_sort(series.begin(), series.end(), [&](std::size_t a, std::size_t b) { return duration[(a / per) % keys.size()] > duration[(b / per) % keys.size()]; });
    std::vector<LayerMeasurement> measurements(number);
    parallelPer(number, [&](std::size_t i) {
        const std::size_t job = series[i];
        const std::size_t key = (job / per) % keys.size();
        const std::size_t stringIndex = job / (per * keys.size());
        measurements[job] = measureLayer(instruments[stringIndex], keys[key], kSearchLayers[job % per], duration[key]);
    }, threads == 0 ? poolThreads() : threads);

    std::vector<Evaluation> all(strings.size());
    for (std::size_t s = 0; s < strings.size(); ++s)
        for (std::size_t t = 0; t < keys.size(); ++t)
        {
            const auto from = measurements.begin() + static_cast<std::ptrdiff_t>((s * keys.size() + t) * per);
            const std::vector<LayerMeasurement> layers(from, from + static_cast<std::ptrdiff_t>(per));
            const auto z = targets.find(keys[t]);
            const lumi::measure::KeyTargets empty;
            lumi::measure::KeySum sum =
                lumi::measure::compare(keys[t], z != targets.end() ? z->second : empty, quantitiesFrom(layers, structureAt(keys[t])));
            all[s].sum += sum.sum;
            all[s].keys.push_back(std::move(sum));
        }
    if (seconds != nullptr) *seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return all;
}

/// The 30 keys of *Salamander* as MIDI numbers.
inline std::vector<int> salamanderMidi()
{
    std::vector<int> m;
    for (const lumi::measure::SalamanderKey& t : lumi::measure::salamanderKeys()) m.push_back(t.midi);
    return m;
}

}  // namespace modeltest
