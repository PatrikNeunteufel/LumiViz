/**
 * @file Rueckwirkung.hpp
 * @brief InstrumentModels, Kern `hammerString`: der Boden bremst die Saite (docs/audio/Spielweisen_Konzept.md §4.1, 31i-8,
 *        LT2 a — aendert UF8 a; Herleitung docs/modellierung/hammer-saite/2026-12-23_S307_lautheitsspruenge_am_boden.md §4)
 *
 * Je Teilton k verlieren die N Saiten einer Taste in Gleichlage ueber den Steg σ = 2·f₁·N·Z₀·Re Y(f_k), mit Z₀ = 2·µ·L·f₁ und
 * der Mobilitaet Y am Stegpunkt aus den Moden des Koerpers. Die gemessenen Abklingzeiten enthalten diesen Verlust im Mittel
 * schon (UF1 a). Gerechnet wird deshalb nur die Abweichung vom ueblichen Verlust der Gegend: dem Median von Re Y ueber die
 * Nachbartasten (± `kNachbarTasten`) und die benachbarten Halbtoene (± `kNachbarHalbtoene`). So zaehlt nichts doppelt, und
 * die typische Abklingzeit bleibt.
 *
 * Erste Ordnung: gegen die gekoppelte Loesung von Saite und Boden an 17 von 18 Tasten hoechstens 0,4 LU, an E2 0,7 LU
 * daneben. Die Verschiebung der Tonhoehe ist nicht gerechnet. Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentModels/hammer/HammerString.hpp"
#include "InstrumentCore/Bridge.hpp"
#include "InstrumentCore/ToneCore.hpp"  // Saitenlast

#include <vector>

namespace lumi::core_models::hammer
{

inline constexpr int kNeighborKeys = 3;
inline constexpr int kNeighborSemitones = 6;

/// Die Wellenimpedanz N·Z₀ aller Saiten einer Taste in kg/s (gleichstufige Tonhoehe).
[[nodiscard]] double stringImpedance(const HammerString& stringIndex, int key);

/// Je Taste `von` … `bis` die Last ihrer Saiten am Boden.
[[nodiscard]] std::vector<StringLoad> stringLoad(const HammerString& stringIndex, int from, int to);

/// Re Y in s/kg an einem Stegpunkt, senkrecht zur Decke, aus allen Moden.
[[nodiscard]] double mobilityRe(const Bridge& bridge, const Bridge::Point& point, double hz);

/// Je Teilton 1, 2, … der zusaetzliche Verlust in Gleichlage in 1/s (negativ = weniger als ueblich). Leer, wenn die Taste
/// keinen Stegpunkt hat; nur bis unter die hoechste Mode des Koerpers.
[[nodiscard]] std::vector<double> backReaction(const HammerString& stringIndex, int key, const Bridge& bridge);

}  // namespace lumi::kern::hammer
