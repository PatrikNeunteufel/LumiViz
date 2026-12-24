/**
 ****************************************************************************************
 * @file   ModellMessung.hpp
 * @brief  Stufe 31d: den gerechneten Fluegel an den Tasten von Salamander messen — wie im
 *         Programm (`rendereTon`), mit derselben Messung (`Fluegelmessung.hpp`, UF3 a)
 *
 * @details
 * Gemeinsam fuer den Vergleich (31d-3 Teil 2) und das Setzen (31d-4, S1 a). Die Anschlagstufen
 * −30 … 0 dB in Schritten von 2 stehen an der Stelle der Ebenen v1 … v16 (V1 a). Gehalten wird
 * 12 s (bis C5) bzw. 8 s: gemessen wird vor dem Loslassen. Acht Threads ueber die Tasten.
 ****************************************************************************************
 */

#pragma once

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "GrandPianoLayer.hpp"

#include "loop/Soundboard.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"

#include <QString>

#include <algorithm>
#include <array>
#include <atomic>
#include <complex>
#include <thread>
#include <vector>

namespace modeltest
{

inline constexpr int kRate = 48000;

/// Die Stufe an der Stelle der Ebene e (1 … 16).
inline int velocityLevelOfLayer(int e)
{
    return -30 + 2 * (e - 1);
}

/// Der Fluegel des Modells: eine Kern-Schicht `hammerString` (34d), Tastatur wie die Vorgabe, Koerper `koerper`
/// (`lib:<name>`); `saite` ersetzt die Hammer-Saite, wenn gegeben.
inline lumi::loop::Instrument grandPiano(const QString& body, const lumi::core_models::hammer::HammerString* stringIndex = nullptr)
{
    lumi::loop::Instrument instrument;
    instrument.layers[0] =
        grandpianotest::grandPianoLayer(stringIndex != nullptr ? *stringIndex : lumi::core_models::hammer::defaultHammerString(), body);
    instrument.keyboard = lumi::loop::Keyboard{};
    return instrument;
}

/// Ein Ton des Modells, wie im Programm.
inline lumi::loop::Sound tone(const lumi::loop::Instrument& instrument, int midi, int velocityLevel)
{
    lumi::loop::ToneSpec spec;
    spec.height = midi;
    spec.durationMs = midi <= 72 ? 12000 : 8000;
    spec.velocityLevel = velocityLevel;
    return lumi::loop::renderTone(instrument, spec, kRate);
}

/// Ein Ton gemessen (Phantome nur im Bass bei voller Staerke).
inline std::array<lumi::measure::ChannelMeasurement, 2> measure(const lumi::loop::Instrument& instrument, int midi, int velocityLevel)
{
    const bool phantoms = midi <= lumi::measure::kPhantomTo && velocityLevel == 0;
    return lumi::measure::measureTone(tone(instrument, midi, velocityLevel).data, kRate, lumi::measure::keyFrequency(midi), lumi::core_models::fft(),
                                   phantoms);
}

/// Alle Tasten mit allen 16 Stufen gemessen, je Taste wie die Ebenen von Salamander.
inline std::vector<std::vector<std::array<lumi::measure::ChannelMeasurement, 2>>> measureKeys(const lumi::loop::Instrument& instrument,
                                                                                        const std::vector<int>& keys)
{
    std::vector<std::vector<std::array<lumi::measure::ChannelMeasurement, 2>>> measurements(keys.size());
    std::atomic<std::size_t> next{0};
    const unsigned number = std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
    std::vector<std::thread> workers;
    for (unsigned a = 0; a < number; ++a)
        workers.emplace_back([&] {
            for (std::size_t i = next++; i < keys.size(); i = next++)
                for (int e = 1; e <= lumi::measure::kLayers; ++e) measurements[i].push_back(measure(instrument, keys[i], velocityLevelOfLayer(e)));
        });
    for (std::thread& t : workers) t.join();
    return measurements;
}

/// Die Summe der Moden als Ton (SZ3 a): je Teilton bis `teiltoeneMax` die Antwort am Steg auf einen Stoss,
/// Σ Im(g·e^(λt)) / k — ohne Hammerkontakt, Laengskraft und Boden; in float gerundet wie der Ton.
inline std::vector<double> modeTone(const lumi::core_models::hammer::HammerString& stringIndex, int midi, int velocityLevel, double durationS, int partialsMax)
{
    lumi::core_models::hammer::HammerStrike a;
    a.key = midi;
    a.hz = lumi::measure::keyFrequency(midi);
    a.velocityLevel = velocityLevel;
    a.rate = kRate;
    std::vector<double> tone(static_cast<std::size_t>(durationS * kRate), 0.0);
    const double dt = 1.0 / kRate;
    for (const lumi::core_models::hammer::PartialModes& t : lumi::core_models::hammer::hammerPartialModes(stringIndex, a))
    {
        if (t.partial > partialsMax) break;
        for (const lumi::core_models::hammer::PlaneMode& m : t.modes)
        {
            std::complex<double> z = m.share / static_cast<double>(t.partial);
            const std::complex<double> step = std::exp(m.lambda * dt);
            for (double& x : tone)
            {
                x += z.imag();
                z *= step;
            }
        }
    }
    for (double& x : tone) x = static_cast<float>(x);
    return tone;
}

/// Die Summe der Moden gemessen und verdichtet wie eine Taste von Salamander: die eine Messung steht fuer alle 16
/// Ebenen (die Moden haengen an der Stufe nur ueber den Stoss — in Stufe 1 fest, SM1 a).
inline lumi::measure::KeyValues modeValues(const lumi::core_models::hammer::HammerString& stringIndex, int midi, int velocityLevel, int partialsMax = 30)
{
    const double durationS = midi <= 72 ? 12.0 : 8.0;
    const std::vector<double> tone = modeTone(stringIndex, midi, velocityLevel, durationS, partialsMax);
    const lumi::measure::ChannelMeasurement m =
        lumi::measure::measureChannel(tone, kRate, lumi::measure::keyFrequency(midi), lumi::core_models::fft(), false);
    const std::vector<std::array<lumi::measure::ChannelMeasurement, 2>> layers(lumi::measure::kLayers, {m, m});
    return lumi::measure::condense(midi, layers);
}

/// Verdichtet je Taste, mit den Pegeln gegen das Mittel der Tastatur.
inline std::vector<lumi::measure::KeyValues> condenseAll(const std::vector<int>& keys,
                                                             const std::vector<std::vector<std::array<lumi::measure::ChannelMeasurement, 2>>>& m)
{
    std::vector<lumi::measure::KeyValues> values;
    for (std::size_t i = 0; i < keys.size(); ++i) values.push_back(lumi::measure::condense(keys[i], m[i]));
    lumi::measure::setRelativeLevels(values, m);
    return values;
}

}  // namespace modelltest
