/**
 * @file Mobilitaet.hpp
 * @brief Die Mobilitaet am Steg aus den Moden des Koerpers — fuer den Pruefstein
 *        (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S149: PS1 a, KV1 a; Stufe 31c-6)
 *
 * **Treiberpunkt-Mobilitaet** (Geschwindigkeit je Kraft, s/kg) am Stegpunkt A nach MAESSTRO
 * (Elie, Cotté & Boutillon 2022) Gl. 10, die Formen bezueglich M normiert (m_n = 1):
 *
 *     Y_A(ω) = jω Σ_n φ_n(A)² / (ω_n² + j η_n ω_n ω − ω²)
 *
 * **Mittlere Mobilitaet** je Stegpunkt nach MAESSTRO Gl. 12: das geometrische Mittel von |Y_A| ueber
 * die Frequenzpunkte von 25 bis 5000 Hz (hier in Schritten von 1 Hz), in dB re 1 s/kg.
 *
 * **Terzbaender** nach IEC 61260 (Basis 10): Mitten 10^(n/10) Hz, Grenzen Mitte · 10^(±1/20). Je Band
 * das geometrische Mittel von |Y| ueber die Frequenzpunkte im Band und ueber die gewaehlten
 * Stegpunkte (in dB gemittelt); die Modendichte je Band als Zahl der Moden durch die Breite.
 *
 * Reines C++ ohne Qt und ohne fremde Bibliothek.
 */
#pragma once

#include "InstrumentBody/Evaluation.hpp"

#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <vector>

namespace lumi::body
{

/// Ab dieser Taste zaehlt ein Stegpunkt zum Diskant (PF2 a, S150): MAESSTRO Abb. 6 zaehlt die Noten
/// ab C1 (Index 1–84 = MIDI 24–107), der Bassteg traegt die Indizes 1–17 = MIDI 24–40 — wie in
/// RT-0425 Anhang A, wo der Bass-Arm bei Taste 40 endet. PS1 a mittelt die Baender ueber den Diskant.
inline constexpr int kTrebleFrom = 41;

/// Y_A bei `frequenzHz` am Stegpunkt `stegpunkt` aus den Moden (MAESSTRO Gl. 10), s/kg.
[[nodiscard]] inline std::complex<double> mobility(const std::vector<ModeInBody>& modes, std::size_t bridgePoint, double frequencyHz)
{
    const double w = 2.0 * std::numbers::pi * frequencyHz;
    std::complex<double> sum{0.0, 0.0};
    for (const ModeInBody& m : modes)
    {
        if (bridgePoint >= m.atBridgePoint.size()) continue;
        const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
        const double phi = m.verticalAt(bridgePoint);  // die Mobilitaet senkrecht zur Decke (KQ35-2 a)
        sum += phi * phi / std::complex<double>(wn * wn - w * w, m.lossFactor * wn * w);
    }
    return std::complex<double>(0.0, w) * sum;
}

/// 20 log10 |Y| in dB re 1 s/kg.
[[nodiscard]] inline double mobilityDb(std::complex<double> y)
{
    return 20.0 * std::log10(std::abs(y));
}

/// Das geometrische Mittel von |Y_A| ueber [vonHz, bisHz] in Schritten von `schrittHz`
/// (MAESSTRO Gl. 12), in dB re 1 s/kg.
[[nodiscard]] inline double meanMobilityDb(const std::vector<ModeInBody>& modes, std::size_t bridgePoint, double fromHz = 25.0,
                                                 double toHz = 5000.0, double stepHz = 1.0)
{
    double sumDb = 0.0;
    int number = 0;
    for (double f = fromHz; f <= toHz + 1e-9; f += stepHz)
    {
        sumDb += mobilityDb(mobility(modes, bridgePoint, f));
        ++number;
    }
    return number > 0 ? sumDb / number : 0.0;
}

/// Ein Terzband (IEC 61260, Basis 10).
struct ThirdOctaveBand
{
    double centerHz = 0.0;
    double fromHz = 0.0;
    double toHz = 0.0;
};

/// Die Terzbaender von dem mit der Nennmitte `vonHz` bis zu dem mit der Nennmitte `bisHz`
/// (Mitten 10^(n/10) Hz; die Nennmitte „5000 Hz" ist gerechnet 5012 Hz — gewaehlt wird ueber n).
[[nodiscard]] inline std::vector<ThirdOctaveBand> thirdOctaveBands(double fromHz, double toHz)
{
    std::vector<ThirdOctaveBand> bands;
    const int from = static_cast<int>(std::lround(10.0 * std::log10(fromHz)));
    const int to = static_cast<int>(std::lround(10.0 * std::log10(toHz)));
    const double factor = std::pow(10.0, 1.0 / 20.0);
    for (int n = from; n <= to; ++n)
    {
        const double center = std::pow(10.0, n / 10.0);
        bands.push_back({center, center / factor, center * factor});
    }
    return bands;
}

/// Die mittlere Mobilitaet im Band: das geometrische Mittel von |Y| ueber die Frequenzpunkte im
/// Band (Schritte von `schrittHz`, ab der unteren Grenze) und ueber die Stegpunkte `stegpunkte`,
/// in dB re 1 s/kg.
[[nodiscard]] inline double bandMobilityDb(const std::vector<ModeInBody>& modes, const std::vector<std::size_t>& bridgePoints,
                                             const ThirdOctaveBand& band, double stepHz = 1.0)
{
    double sumDb = 0.0;
    int number = 0;
    for (const std::size_t j : bridgePoints)
        for (double f = band.fromHz; f < band.toHz; f += stepHz)
        {
            sumDb += mobilityDb(mobility(modes, j, f));
            ++number;
        }
    return number > 0 ? sumDb / number : 0.0;
}

/// Die Modendichte im Band: Zahl der Moden in [vonHz, bisHz) durch die Breite, je Hz.
[[nodiscard]] inline double bandDensity(const std::vector<ModeInBody>& modes, const ThirdOctaveBand& band)
{
    int number = 0;
    for (const ModeInBody& m : modes) number += (m.frequencyHz >= band.fromHz && m.frequencyHz < band.toHz) ? 1 : 0;
    return number / (band.toHz - band.fromHz);
}

}  // namespace lumi::koerper
