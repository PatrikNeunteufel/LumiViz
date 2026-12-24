/**
 * @file Flageolett.hpp
 * @brief InstrumentModels, Kern `pluckedString`: der Rest eines Flageoletts am Stegpunkt (34k-8d-2, ZG5 a; Herleitung
 *        `docs/modellierung/gezupfte-saite/2026-11-18_S205_herleitung.md` §10a)
 *
 * Der Kern rechnet ein Flageolett ohne Daempfer im Ring (ZG5 a): die Schleife spielt die Saite ohne Finger, angeregt mit
 * den n Bildern der Zupfkraft (`Zupfangabe::teilton`, `flageolettBilder`) — genau die Teiltoene mit Knoten am Finger. Der
 * Rest der Kraft (die Zupfkraft weniger ihrer Bilder) laeuft an der Saite mit Finger und klingt in wenigen Umlaeufen ab; ihn
 * rechnet `flageolettRest` je Note geschlossen je Frequenz und der Kern gibt ihn als Kraft am Stegpunkt dazu:
 *
 * - die Saite als Kette in (v, F) vom Steg bis zum Ende (Pruefstand S234 `kette`): Stueck der Laenge l
 *   [v; F] ← [[cos kl, −i sin kl / z], [−i z sin kl, cos kl]] [v; F], am Finger (L − L / n vom Steg) ein Widerstand
 *   ρ √(T μ) (ρ = *Touch*), die Kraefte als Spruenge in F; z = z₀ (1 + x) der steifen Saite (ZI1 a); Umlauf
 *   E = A₀₀ / A₀₁, Quelle g = −b₀ / A₀₁;
 * - die Kraft am Steg mit der Admittanz Y der Moden des Stegs an diesem Punkt (senkrecht φ cos α, parallel φ sin α) und
 *   dem Daempfer ueber 5 kHz (GZ5-1 a), wie `stegkraft` des Bezugs: M = (I + Y Z)⁻¹ 2 Y Z_r,
 *   v⁺ = (I + E (M − I))⁻¹ g (cos a, sin a), F = 2 Z_r v⁺ − Z M v⁺ mit (Z_r, Z) der steifen Saite am Steg;
 * - auf der Geraden ω − i s₀ mit einer FFT von `kRestLaenge` Werten im Takt des Kerns (s₀ · Dauer = 8, wie VL3 a; das
 *   Quellfilter aus seiner Antwort bei der Rate der Schleife auf demselben Raster), die ersten `kRestDauer` Sekunden, senkrecht;
 * - mit einem Hochpass 2. Ordnung bei `kRestHochpassHz`: der Rest traegt wie die Schleife einen Gleichanteil (die Stufe der
 *   Kraft auf der Saite mit festen Enden; kaum Verlust, am Hoerort ohne Wirkung, der Druck folgt der Beschleunigung) — ohne
 *   den Hochpass bliebe er nach `kRestDauer` stehen und das Ende waere ein Sprung (S235: ueber 4 kHz +90 … +180 dB gegen den
 *   Bezug). Bei 10 Hz faellt der Gleichanteil bis zum Ende um rund 67 dB, am tiefsten Grundton (E2, 82 Hz) nimmt er 0,13 dB;
 * - die letzten `kRestAusblenden` Sekunden ausgeblendet (dort liegt der Rest an der Gitarre −54 … −91 dB unter seiner Spitze).
 *
 * Aufwand (S235, Release-clang): der Rest 7–15 ms je Saite, die Quelle mit den Bildern 5–10 ms mehr als ohne; je Note mit
 * Flageolett 11–25 ms mehr Aufbau (Kipppunkt ZG5 a: rund 30 ms).
 *
 * Ohne Steg (starr) ist Y = 0. Die mitschwingenden Saiten sieht der Rest nicht (er geht nur in den Ausgang).
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/Bridge.hpp"
#include "InstrumentModels/common/RoundTrip.hpp"
#include "InstrumentModels/pluck/Loop.hpp"

#include <cstddef>
#include <vector>

namespace lumi::core_models::pluck
{

/// So lange rechnet der Rest (s): der Finger nimmt ihm je Umlauf einige dB (ρ 0,3: 5,4 dB bei n = 2).
inline constexpr double kResidualDuration = 0.2;
/// Die FFT des Rests im Takt des Kerns (0,34 s).
inline constexpr std::size_t kResidualLength = std::size_t{1} << 14;
/// Der Hochpass des Rests (2. Ordnung, siehe Kopf), Hz.
inline constexpr double kResidualHighPassHz = 10.0;
/// So lange vor `kRestDauer` blendet der Rest aus (halber Kosinus), s: sein Ende ist kein Sprung.
inline constexpr double kResidualFadeOut = 0.02;

/// Der Rest des Flageoletts einer Saite (siehe Kopf): die Kraft senkrecht am Stegpunkt, je Frame im Takt des Kerns ab dem
/// Beginn der Note (der Ton setzt `vorlauf` danach ein), `kRestDauer · kKernRate` Werte. `steg` und `punkt` duerfen null
/// sein (starrer Steg). Leer, wenn `zupf.teilton` < 2.
[[nodiscard]] std::vector<double> flageoletResidual(const roundtrip::StringValues& stringIndex, double length, const PluckSpec& pluck, double touch,
                                                 const Bridge* bridge, const Bridge::Point* point, double preRoll);

}  // namespace lumi::kern::zupf
