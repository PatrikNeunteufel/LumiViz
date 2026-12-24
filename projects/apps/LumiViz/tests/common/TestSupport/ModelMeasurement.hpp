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

namespace modelltest
{

inline constexpr int kRate = 48000;

/// Die Stufe an der Stelle der Ebene e (1 … 16).
inline int stufeVonEbene(int e)
{
    return -30 + 2 * (e - 1);
}

/// Der Fluegel des Modells: eine Kern-Schicht `hammerString` (34d), Tastatur wie die Vorgabe, Koerper `koerper`
/// (`lib:<name>`); `saite` ersetzt die Hammer-Saite, wenn gegeben.
inline lumi::loop::Instrument fluegel(const QString& koerper, const lumi::core_models::hammer::HammerString* saite = nullptr)
{
    lumi::loop::Instrument instrument;
    instrument.layers[0] =
        fluegeltest::fluegelSchicht(saite != nullptr ? *saite : lumi::core_models::hammer::defaultHammerString(), koerper);
    instrument.keyboard = lumi::loop::Keyboard{};
    return instrument;
}

/// Ein Ton des Modells, wie im Programm.
inline lumi::loop::Sound ton(const lumi::loop::Instrument& instrument, int midi, int stufe)
{
    lumi::loop::ToneSpec angabe;
    angabe.height = midi;
    angabe.durationMs = midi <= 72 ? 12000 : 8000;
    angabe.velocityLevel = stufe;
    return lumi::loop::renderTone(instrument, angabe, kRate);
}

/// Ein Ton gemessen (Phantome nur im Bass bei voller Staerke).
inline std::array<lumi::measure::ChannelMeasurement, 2> messe(const lumi::loop::Instrument& instrument, int midi, int stufe)
{
    const bool phantome = midi <= lumi::measure::kPhantomTo && stufe == 0;
    return lumi::measure::measureTone(ton(instrument, midi, stufe).data, kRate, lumi::measure::keyFrequency(midi), lumi::core_models::fft(),
                                   phantome);
}

/// Alle Tasten mit allen 16 Stufen gemessen, je Taste wie die Ebenen von Salamander.
inline std::vector<std::vector<std::array<lumi::measure::ChannelMeasurement, 2>>> messeTasten(const lumi::loop::Instrument& instrument,
                                                                                        const std::vector<int>& tasten)
{
    std::vector<std::vector<std::array<lumi::measure::ChannelMeasurement, 2>>> messungen(tasten.size());
    std::atomic<std::size_t> naechste{0};
    const unsigned zahl = std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
    std::vector<std::thread> arbeiter;
    for (unsigned a = 0; a < zahl; ++a)
        arbeiter.emplace_back([&] {
            for (std::size_t i = naechste++; i < tasten.size(); i = naechste++)
                for (int e = 1; e <= lumi::measure::kLayers; ++e) messungen[i].push_back(messe(instrument, tasten[i], stufeVonEbene(e)));
        });
    for (std::thread& t : arbeiter) t.join();
    return messungen;
}

/// Die Summe der Moden als Ton (SZ3 a): je Teilton bis `teiltoeneMax` die Antwort am Steg auf einen Stoss,
/// Σ Im(g·e^(λt)) / k — ohne Hammerkontakt, Laengskraft und Boden; in float gerundet wie der Ton.
inline std::vector<double> modenTon(const lumi::core_models::hammer::HammerString& saite, int midi, int stufe, double dauerS, int teiltoeneMax)
{
    lumi::core_models::hammer::HammerStrike a;
    a.key = midi;
    a.hz = lumi::measure::keyFrequency(midi);
    a.velocityLevel = stufe;
    a.rate = kRate;
    std::vector<double> ton(static_cast<std::size_t>(dauerS * kRate), 0.0);
    const double dt = 1.0 / kRate;
    for (const lumi::core_models::hammer::PartialModes& t : lumi::core_models::hammer::hammerPartialModes(saite, a))
    {
        if (t.partial > teiltoeneMax) break;
        for (const lumi::core_models::hammer::PlaneMode& m : t.modes)
        {
            std::complex<double> z = m.share / static_cast<double>(t.partial);
            const std::complex<double> schritt = std::exp(m.lambda * dt);
            for (double& x : ton)
            {
                x += z.imag();
                z *= schritt;
            }
        }
    }
    for (double& x : ton) x = static_cast<float>(x);
    return ton;
}

/// Die Summe der Moden gemessen und verdichtet wie eine Taste von Salamander: die eine Messung steht fuer alle 16
/// Ebenen (die Moden haengen an der Stufe nur ueber den Stoss — in Stufe 1 fest, SM1 a).
inline lumi::measure::KeyValues modenWerte(const lumi::core_models::hammer::HammerString& saite, int midi, int stufe, int teiltoeneMax = 30)
{
    const double dauerS = midi <= 72 ? 12.0 : 8.0;
    const std::vector<double> ton = modenTon(saite, midi, stufe, dauerS, teiltoeneMax);
    const lumi::measure::ChannelMeasurement m =
        lumi::measure::measureChannel(ton, kRate, lumi::measure::keyFrequency(midi), lumi::core_models::fft(), false);
    const std::vector<std::array<lumi::measure::ChannelMeasurement, 2>> ebenen(lumi::measure::kLayers, {m, m});
    return lumi::measure::condense(midi, ebenen);
}

/// Verdichtet je Taste, mit den Pegeln gegen das Mittel der Tastatur.
inline std::vector<lumi::measure::KeyValues> verdichteAlle(const std::vector<int>& tasten,
                                                             const std::vector<std::vector<std::array<lumi::measure::ChannelMeasurement, 2>>>& m)
{
    std::vector<lumi::measure::KeyValues> werte;
    for (std::size_t i = 0; i < tasten.size(); ++i) werte.push_back(lumi::measure::condense(tasten[i], m[i]));
    lumi::measure::setRelativeLevels(werte, m);
    return werte;
}

}  // namespace modelltest
