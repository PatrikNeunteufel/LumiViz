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

#include "InstrumentBody/Koerper.hpp"
#include "InstrumentCore/Tonkern.hpp"  // kern::Saitenlast

#include <algorithm>
#include <cstddef>
#include <numbers>
#include <vector>

namespace lumi::koerper
{

/// Gibt den gerechneten Moden von `k` den Verlust an die Saiten `last` dazu (siehe Kopf). Eine Taste ohne Stegpunkt auf dem
/// Hauptsteg zaehlt nicht; ohne Last bleibt der Koerper Bit fuer Bit.
inline void bespanne(Koerper& k, const std::vector<kern::Saitenlast>& last)
{
    struct Ort
    {
        std::size_t punkt;
        double z;
    };
    std::vector<Ort> orte;
    for (const kern::Saitenlast& s : last)
        for (std::size_t p = 0; p < k.stegTasten.size(); ++p)
            if (k.stegTasten[p] == s.taste && k.stegVon(p) == 0 && s.impedanz > 0.0) orte.push_back({p, s.impedanz});
    if (orte.empty()) return;
    for (ModeImKoerper& m : k.moden)
    {
        double summe = 0.0;
        for (const Ort& o : orte)
        {
            const double phi = m.senkrechtAm(o.punkt);
            summe += o.z * phi * phi;
        }
        m.verlustfaktor += summe / (2.0 * std::numbers::pi * m.frequenzHz);
    }
}

}  // namespace lumi::koerper
