/**
 * @file StringLoad.hpp
 * @brief The strung body: the loss the strings add to the modes of the bare soundboard
 *        (docs/audio/Spielweisen_Konzept.md §4.1, 31i-8, LT2 a; derivation
 *        docs/modellierung/hammer-saite/2026-12-23_S307_lautheitsspruenge_am_boden.md §3)
 *
 * A body file from a build plan carries the soundboard without strings. Every string is attached to the bridge;
 * averaged over frequency, the real part of its input impedance is its wave impedance Z, no matter how strongly it is
 * damped. A mode n (mass 1) additionally loses there
 *
 *     Δη_n = Σ_i Z_i · φ_n(i)² / ω_n,     Z_i = N·√(T·µ) of all strings of key i in kg/s.
 *
 * Frequencies, shapes and radiation stay (measured, the strings raise the low modes by about 20 Hz, Plath 2019 — not
 * computed). The statistical part stays: above 1 kHz the load amounts to less than 1 dB.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentBody/Body.hpp"
#include "InstrumentCore/ToneCore.hpp"  // core::StringLoad

#include <algorithm>
#include <cstddef>
#include <numbers>
#include <vector>

namespace lumi::body
{

/// Adds the loss to the strings `last` to the computed modes of `k` (see header). A key without a bridge point on the
/// main bridge does not count; without a load the body stays bit for bit.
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

}  // namespace lumi::body
