/**
 * @file Saitenlast.hpp
 * @brief Der bespannte Koerper: was die Saiten den Moden des blanken Bodens an Verlust dazugeben
 *        (docs/audio/Spielweisen_Konzept.md §4.1, 31i-8, LT2 a; Herleitung
 *        docs/modellierung/hammer-saite/2026-12-23_S307_lautheitsspruenge_am_boden.md §3)
 *
 * Eine Koerperdatei aus einem Bauplan traegt den Boden ohne Saiten. Jede Saite haengt am Steg; ueber die Frequenz gemittelt
 * ist der Realteil ihrer Eingangsimpedanz ihre Wellenimpedanz Z, gleich wie stark sie gedaempft ist. Eine Mode n (Masse 1)
 * verliert daran zusaetzlich
 *
 *     Δη_n = Σ_i Z_i · φ_n(i)² / ω_n,     Z_i = N·√(T·µ) aller Saiten der Taste i in kg/s.
 *
 * Frequenzen, Formen und Abstrahlung bleiben (die Saiten heben die tiefen Moden gemessen um rund 20 Hz, Plath 2019 — nicht
 * gerechnet). Der statistische Teil bleibt: ueber 1 kHz macht die Last unter 1 dB aus.
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentBody/Body.hpp"
#include "InstrumentCore/ToneCore.hpp"  // kern::Saitenlast

#include <algorithm>
#include <cstddef>
#include <numbers>
#include <vector>

namespace lumi::body
{

/// Gibt den gerechneten Moden von `k` den Verlust an die Saiten `last` dazu (siehe Kopf). Eine Taste ohne Stegpunkt auf dem
/// Hauptsteg zaehlt nicht; ohne Last bleibt der Koerper Bit fuer Bit.
inline void stringUp(Body& k, const std::vector<core_models::StringLoad>& last)
{
    struct Place
    {
        std::size_t point;
        double z;
    };
    std::vector<Place> places;
    for (const core_models::StringLoad& s : last)
        for (std::size_t p = 0; p < k.bridgeKeys.size(); ++p)
            if (k.bridgeKeys[p] == s.key && k.bridgeOf(p) == 0 && s.impedance > 0.0) places.push_back({p, s.impedance});
    if (places.empty()) return;
    for (ModeInBody& m : k.modes)
    {
        double sum = 0.0;
        for (const Place& o : places)
        {
            const double phi = m.verticalAt(o.point);
            sum += o.z * phi * phi;
        }
        m.lossFactor += sum / (2.0 * std::numbers::pi * m.frequencyHz);
    }
}

}  // namespace lumi::koerper
