/**
 ****************************************************************************************
 * @file   Modellton.hpp
 * @brief  7.5.9 (SM4 b): der Ton des Modells fuer die Suche — je Taste die drei Ebenen v6, v10, v16 gerechnet wie im
 *         Programm, an der Struktur des Ziels gemessen und gegen Ziel und Toleranz verglichen
 *         (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S155/S156/S161: K4 a, K5 a, D1 a, SG1 a, ZF5 a)
 *
 * @details
 * Eine Auswertung ist ein Satz Kurven (eine `HammerSaite`) an allen Tasten: je Taste drei Toene an den Stufen der Ebenen
 * v6, v10, v16 (−20, −12, 0 dB; SG1 a), gehalten so lang, wie die Struktur von *Salamander* an der Taste reicht, und
 * 1,5 s mehr (K5 a, mindestens 2 s), gemessen mit `messeTon` (Kanalmittel, `huellen`) und an der Struktur
 * (`modellGroessen`), verglichen mit `vergleiche` (`Zielsumme.hpp`). `werteAus` rechnet viele Auswertungen zugleich:
 * alle Toene aller Saiten auf einem Pool, die laengsten zuerst — jeder Ton rechnet fuer sich, das Ergebnis ist dasselbe
 * wie nacheinander (`kern::parallelJe`, InstrumentCore). Hoechstens `kern::kPoolHoechstens` Threads: der Prozessor steht an der Waermegrenze, mehr machen die
 * Rechnung langsamer (S156, `LUMIVIZ_75_ZEIT`).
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

// Der Pool (`parallelJe`, `poolThreads`, hoechstens 11 Threads) steht seit S175 in InstrumentCore/Pool.hpp (KN2 a).
using lumi::core_models::parallelJe;
using lumi::core_models::poolThreads;

/// Der Fluegel der Probe und der Suche mit der Saite `saite` (Boden `steinway_d`, ungedaempft ab 89 nach D1 a).
inline lumi::loop::Instrument grandPianoWith(const lumi::core_models::hammer::HammerString& stringIndex)
{
    lumi::loop::Instrument instrument = grandPiano(QStringLiteral("lib:steinway_d"), &stringIndex);
    grandpianotest::setUndampedFrom(instrument.layers[0], 89);  // D1 a
    return instrument;
}

/// Die Ebenen der Suche (SG1 a): v6, v10, v16.
inline constexpr std::array<int, 3> kSearchLayers{6, 10, 16};

/// So lange wird ein Ton der Suche gehalten (K5 a): das groesste Ende der Teilton-Strukturen und 1,5 s, mindestens 2 s.
inline int durationMsFrom(const lumi::measure::ToneStructure& structure)
{
    std::size_t to = 0;
    for (const lumi::measure::PartialStructure& s : structure)
        if (s.da) to = std::max(to, s.to);
    const int ms = static_cast<int>(static_cast<double>(to) * lumi::measure::Settings{}.stepS * 1000.0) + 1500;
    return std::max(ms, 2000);
}

/// Ein Ton des Modells gemessen wie *Salamander* (Kanalmittel und Huellen, ohne Phantome).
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

/// Die Groessen des Modells an einer Taste aus ihren drei Ebenen.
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

/// Die Groessen des Modells mit der Saite `saite` an einer Taste (drei Ebenen auf dem Pool).
inline std::vector<lumi::measure::QuantityPerLayer> modelAt(const lumi::core_models::hammer::HammerString& stringIndex, int midi, const lumi::measure::ToneStructure& structure)
{
    const lumi::loop::Instrument instrument = grandPianoWith(stringIndex);
    const int durationMs = durationMsFrom(structure);
    std::vector<LayerMeasurement> layers(kSearchLayers.size());
    parallelJe(kSearchLayers.size(),
               [&](std::size_t i) { layers[i] = measureLayer(instrument, midi, kSearchLayers[i], durationMs); }, poolThreads());
    return quantitiesFrom(layers, structure);
}

/// Eine Auswertung: je Taste die Summe, dazu Σ r² ueber alle Tasten.
struct Evaluation
{
    std::vector<lumi::measure::KeySum> keys;
    double sum = 0.0;
};

/// Viele Auswertungen zugleich: je Saite alle `tasten` an den Ebenen der Suche, alle Toene auf einem Pool (die laengsten
/// zuerst). `sekunden` (wenn gegeben) bekommt die Rechenzeit des ganzen Aufrufs. `threads` 0 = `poolThreads()`; 1 rechnet
/// auf dem rufenden Thread — so, wenn der Aufruf selbst schon auf einem Pool laeuft (`setzen`, ME3 a: `parallelJe`
/// verschachtelt sich nicht).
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

    // je Ton (Saite, Taste, Ebene) ein Auftrag; die laengsten zuerst, damit der Pool am Ende nicht auf einen wartet
    const std::size_t je = kSearchLayers.size();
    const std::size_t number = strings.size() * keys.size() * je;
    std::vector<std::size_t> series(number);
    std::iota(series.begin(), series.end(), std::size_t{0});
    std::stable_sort(series.begin(), series.end(), [&](std::size_t a, std::size_t b) { return duration[(a / je) % keys.size()] > duration[(b / je) % keys.size()]; });
    std::vector<LayerMeasurement> measurements(number);
    parallelJe(number, [&](std::size_t i) {
        const std::size_t job = series[i];
        const std::size_t key = (job / je) % keys.size();
        const std::size_t stringIndex = job / (je * keys.size());
        measurements[job] = measureLayer(instruments[stringIndex], keys[key], kSearchLayers[job % je], duration[key]);
    }, threads == 0 ? poolThreads() : threads);

    std::vector<Evaluation> all(strings.size());
    for (std::size_t s = 0; s < strings.size(); ++s)
        for (std::size_t t = 0; t < keys.size(); ++t)
        {
            const auto ab = measurements.begin() + static_cast<std::ptrdiff_t>((s * keys.size() + t) * je);
            const std::vector<LayerMeasurement> layers(ab, ab + static_cast<std::ptrdiff_t>(je));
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

/// Die 30 Tasten von *Salamander* als MIDI-Nummern.
inline std::vector<int> salamanderMidi()
{
    std::vector<int> m;
    for (const lumi::measure::SalamanderKey& t : lumi::measure::salamanderKeys()) m.push_back(t.midi);
    return m;
}

}  // namespace modelltest
