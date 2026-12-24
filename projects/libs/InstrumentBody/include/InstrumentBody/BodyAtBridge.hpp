/**
 * @file KoerperAmSteg.hpp
 * @brief Der Koerper am Steg fuer einen Kern: `kern::Steg` aus einem gerechneten Koerper (`.lvinstbody`)
 *        (Instrumente_IC_Konzept.md GZ5 a, GZ5-1 a, GZ7 a, SR1 a; Schnittfolge 34k-7d-4 (b))
 *
 * Ein Kern mit `stegImAuftrag` (die gezupfte Saite ab Rechenfassung 2) rechnet die Moden des Koerpers in seiner
 * Saitenschleife. Die App, der Stimmer und die Tests bauen den `Steg` dafuer aus derselben Funktion, `stegAus`:
 *
 * - **Moden**: die gerechneten bzw. gefitteten Moden der Datei (Frequenz, η, Richtung) — der statistische Teil nicht;
 *   ueber 5 kHz rechnet der Kern den Daempfer aus der Dichte (GZ5-1 a). Wie der Bezug `proben/2026-11-26_S222_bezug_zupf.py`,
 *   der nur die Moden der Datei in die Schleife nimmt.
 * - **Stegpunkte**: alle Stegpunkte der Datei mit dem Formwert je Mode laengs ihrer Richtung und φ_rms des statistischen
 *   Teils senkrecht (`stegStreuung` · cos des Winkels im statistischen Teil).
 * - **Dichte**: n(f) des statistischen Teils (`vonHz`, `bisHz`, `dichte`, `anstieg`); ohne statistischen Teil keine.
 * - **Richtung** (SR1 a): traegt die Datei je Mode eine Richtung (eine Mode mit `bridgeAngle` ≠ 0, Fassung 5 — die Gitarre
 *   nach Elie), gilt sie. Sonst (jeder Koerper aus einem Bauplan) die Annahme nach Scherrer 2013 Abb. A.11 wie
 *   `richtung_tan` des Pruefstands S199: tan θ_n = 0,03 · (f_n / 200 Hz)^1,27 auf 0,03 … 0,4, das Vorzeichen je Mode in der
 *   Reihenfolge der Datei aus SplitMix64 mit Samen 7 (+ bei `gleich() < 0,5`). Der Formwert der Datei ist dann der
 *   senkrechte: der Steg traegt θ = atan(tan θ) und den Formwert φ · √(1 + tan² θ), damit senkrecht φ und parallel
 *   φ · tan θ herauskommen — wie der Bezug. Die Koerperdatei bleibt, wie sie gerechnet ist.
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentBody/Body.hpp"
#include "InstrumentBody/Statistics.hpp"
#include "InstrumentCore/Bridge.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

namespace lumi::body
{

/// Der Samen der Annahme nach Scherrer (SR1 a, wie der Pruefstand S199).
inline constexpr std::uint64_t kDirectionSeed = 7;

/// SR1 a: tan θ je Mode nach Scherrer (siehe Kopf), in der Reihenfolge von `hz`.
[[nodiscard]] inline std::vector<double> directionByScherrer(const std::vector<double>& hz, std::uint64_t seed = kDirectionSeed)
{
    Random z(seed);
    std::vector<double> tan(hz.size());
    for (std::size_t n = 0; n < hz.size(); ++n)
    {
        const double magnitude = std::clamp(0.03 * std::pow(hz[n] / 200.0, 1.27), 0.03, 0.4);
        tan[n] = magnitude * (z.uniform() < 0.5 ? 1.0 : -1.0);
    }
    return tan;
}

/// Ob der Koerper je Mode eine eigene Richtung am Steg traegt (eine Mode mit Winkel ≠ 0).
[[nodiscard]] inline bool carriesDirection(const Body& k)
{
    return std::any_of(k.modes.begin(), k.modes.end(), [](const ModeInBody& m) { return m.bridgeAngleDegrees != 0.0; });
}

/// Der Koerper am Steg (siehe Kopf).
[[nodiscard]] inline core_models::Bridge bridgeFrom(const Body& k)
{
    constexpr double kDegrees = 180.0 / std::numbers::pi;
    core_models::Bridge s;
    const bool own = carriesDirection(k);
    std::vector<double> tan;
    if (!own)
    {
        std::vector<double> hz;
        hz.reserve(k.modes.size());
        for (const ModeInBody& m : k.modes) hz.push_back(m.frequencyHz);
        tan = directionByScherrer(hz);
    }
    s.modes.reserve(k.modes.size());
    for (std::size_t n = 0; n < k.modes.size(); ++n)
        s.modes.push_back({k.modes[n].frequencyHz, k.modes[n].lossFactor, own ? k.modes[n].bridgeAngleDegrees : std::atan(tan[n]) * kDegrees});
    const double cosStatistics = std::cos(k.statistics.bridgeAngleDegrees / kDegrees);
    for (std::size_t p = 0; p < k.bridgeKeys.size(); ++p)
    {
        core_models::Bridge::Point pk;
        pk.key = k.bridgeKeys[p];
        pk.bridge = k.bridgeOf(p);
        pk.form.reserve(k.modes.size());
        for (std::size_t n = 0; n < k.modes.size(); ++n)
            pk.form.push_back(own ? k.modes[n].atBridgePoint[p] : k.modes[n].atBridgePoint[p] * std::sqrt(1.0 + tan[n] * tan[n]));
        pk.spread = p < k.statistics.bridgeSpread.size() ? k.statistics.bridgeSpread[p] * cosStatistics : 0.0;
        s.points.push_back(std::move(pk));
    }
    if (k.statistics.density > 0.0)
        s.density = {k.statistics.fromHz, k.statistics.toHz, k.statistics.density, k.statistics.rise};
    return s;
}

}  // namespace lumi::koerper
