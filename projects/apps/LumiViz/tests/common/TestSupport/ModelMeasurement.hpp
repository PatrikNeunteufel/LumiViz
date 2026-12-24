/**
 ****************************************************************************************
 * @file   ModelMeasurement.hpp
 * @brief  Stage 31d: measure the computed grand piano at the keys of Salamander — as in the
 *         program (`renderTone`), with the same measurement (`GrandPianoMeasurement.hpp`, UF3 a)
 *
 * @details
 * Shared by the comparison (31d-3 part 2) and the fitting (31d-4, S1 a). The velocity levels
 * −30 … 0 dB in steps of 2 stand in for the layers v1 … v16 (V1 a). The tone is held for
 * 12 s (up to C5) or 8 s: measuring takes place before the release. Eight threads across the keys.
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

/// The velocity level that stands in for layer e (1 … 16).
inline int velocityLevelOfLayer(int e)
{
    return -30 + 2 * (e - 1);
}

/// The grand piano of the model: a core layer `hammerString` (34d), keyboard as in the default, body `body`
/// (`lib:<name>`); `stringIndex` replaces the hammer string if given.
inline lumi::loop::Instrument grandPiano(const QString& body, const lumi::core_models::hammer::HammerString* stringIndex = nullptr)
{
    lumi::loop::Instrument instrument;
    instrument.layers[0] =
        grandpianotest::grandPianoLayer(stringIndex != nullptr ? *stringIndex : lumi::core_models::hammer::defaultHammerString(), body);
    instrument.keyboard = lumi::loop::Keyboard{};
    return instrument;
}

/// A tone of the model, as in the program.
inline lumi::loop::Sound tone(const lumi::loop::Instrument& instrument, int midi, int velocityLevel)
{
    lumi::loop::ToneSpec spec;
    spec.height = midi;
    spec.durationMs = midi <= 72 ? 12000 : 8000;
    spec.velocityLevel = velocityLevel;
    return lumi::loop::renderTone(instrument, spec, kRate);
}

/// A tone measured (phantom partials only in the bass at full strength).
inline std::array<lumi::measure::ChannelMeasurement, 2> measure(const lumi::loop::Instrument& instrument, int midi, int velocityLevel)
{
    const bool phantoms = midi <= lumi::measure::kPhantomTo && velocityLevel == 0;
    return lumi::measure::measureTone(tone(instrument, midi, velocityLevel).data, kRate, lumi::measure::keyFrequency(midi), lumi::core_models::fft(),
                                   phantoms);
}

/// All keys measured at all 16 velocity levels, per key like the layers of Salamander.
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

/// The sum of the modes as a tone (SZ3 a): per partial up to `partialsMax` the response at the bridge to an impulse,
/// Σ Im(g·e^(λt)) / k — without hammer contact, longitudinal force and soundboard; rounded in float like the tone.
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

/// The sum of the modes measured and condensed like a key of Salamander: the one measurement stands for all 16
/// layers (the modes depend on the velocity level only via the impulse — fixed in stage 1, SM1 a).
inline lumi::measure::KeyValues modeValues(const lumi::core_models::hammer::HammerString& stringIndex, int midi, int velocityLevel, int partialsMax = 30)
{
    const double durationS = midi <= 72 ? 12.0 : 8.0;
    const std::vector<double> tone = modeTone(stringIndex, midi, velocityLevel, durationS, partialsMax);
    const lumi::measure::ChannelMeasurement m =
        lumi::measure::measureChannel(tone, kRate, lumi::measure::keyFrequency(midi), lumi::core_models::fft(), false);
    const std::vector<std::array<lumi::measure::ChannelMeasurement, 2>> layers(lumi::measure::kLayers, {m, m});
    return lumi::measure::condense(midi, layers);
}

/// Condenses per key, with the levels against the mean of the keyboard.
inline std::vector<lumi::measure::KeyValues> condenseAll(const std::vector<int>& keys,
                                                             const std::vector<std::vector<std::array<lumi::measure::ChannelMeasurement, 2>>>& m)
{
    std::vector<lumi::measure::KeyValues> values;
    for (std::size_t i = 0; i < keys.size(); ++i) values.push_back(lumi::measure::condense(keys[i], m[i]));
    lumi::measure::setRelativeLevels(values, m);
    return values;
}

}  // namespace modeltest
