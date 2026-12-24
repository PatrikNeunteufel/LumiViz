/**
 * @file Dynamik.hpp
 * @brief Messen fuer Kerne mit dauernder Anregung: Stufe → Staerke einer Taste und ihre Dynamik (ZV10 a; BD1 a–BD3 a,
 *        S272; die Abbildung liest `InstrumentModels/gemeinsam/Dynamik.hpp`)
 *
 * Aus einer Messung des Pegels einer Taste ueber der Staerke (dB, an der Zunge die Momentary-Lautheit am Ende des
 * Haltens, am Blech der K-bewertete Pegel des Dauertons — BD2 a): auf dem Raster 0, 0,05 … 1 die Kurve, die Dynamik
 * (Staerke 1 gegen 0) und je Stufe −2 … −20 dB von oben die erste Stelle, an der die Kurve den Pegel erreicht, dann
 * eingegabelt auf 0,05 dB (hoechstens 14 Halbierungen); leiser als bei Staerke 0 kann die Taste nicht, dort 0 (den Rest
 * traegt der Pegel, BD3 a). Bis S272 stand das als `messeDynamik` der Zunge in `ZungeStimmen.cpp`.
 *
 * Ohne Qt.
 */
#pragma once

#include <functional>
#include <vector>

namespace lumi::measure
{

/// Stufe → Staerke und Dynamik einer Taste.
struct Dynamics
{
    std::vector<double> strengthPerLevel;  ///< `strengthAtLevel2` … `strengthAtLevel20`
    double dynamicsDb = 0.0;              ///< `dynamicRange`: Staerke 1 gegen 0
};

/// Misst aus `pegelDb(staerke)` (siehe Kopf).
[[nodiscard]] Dynamics measureDynamics(const std::function<double(double strength)>& levelDb);

}  // namespace lumi::messung
