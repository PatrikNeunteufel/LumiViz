/**
 * @file Skalarprodukt.hpp
 * @brief Gemeinsam: das Skalarprodukt der Filter fester Laenge (Klasse 7) — skalar oder mit AVX, zur Laufzeit gewaehlt
 *        (34m-7c, S270, wie RK2 a)
 *
 * Die Schleife der Klasse 7 (`gemeinsam/Wellenschleife`) und der Ausgang des modalen Resonators (`gemeinsam/
 * Modalresonator`, `Rohrausgang`) rechnen je Takt FIR fester Laenge gegen eine Geschichte (`Verlauf`): Reflexion 2048,
 * Abstrahlung 512, das Eingangsglied viermal 512, der Ausgang des Alphorns 1024 Takte. Das traegt den groessten Teil der
 * Rechenzeit eines Tons. Zwei Wege fuer dieselbe Rechnung:
 *
 * - **skalar**: 16 Teilsummen fester Reihenfolge (E1 a), die Glieder 16m + k in Teilsumme k, der Rest (n mod 16) der
 *   Reihe nach in Teilsumme 0, am Ende je k ∈ 0…3 t_k = (s_k + s_{4+k}) + (s_{8+k} + s_{12+k}), dann (t0 + t1) + (t2 + t3);
 * - **AVX**: dieselben 16 Teilsummen als vier 256-Bit-Register zu vier Lanes — jede Multiplikation und Addition in
 *   derselben Reihenfolge, ohne FMA. Bit fuer Bit wie skalar (Test „34m-7c“).
 *
 * Bis S270 vier Teilsummen: mit einem Register haengt der AVX-Weg an der Latenz der Addition (eine Kette je Schritt) und
 * war nur 1,13-mal schneller als skalar; vier unabhaengige Ketten nehmen diese Grenze weg. Die Rundung aendert sich damit
 * gegen S269 auf der Ebene einzelner Bits (eine andere feste Reihenfolge, kein anderes Modell).
 *
 * Gewaehlt wird ueber `taktMitAvx()` (`gemeinsam/Avx`); Tests erzwingen einen Weg mit `setzeTaktWeg`.
 */
#pragma once

#include "InstrumentModels/gemeinsam/Avx.hpp"

#include <cstddef>

namespace lumi::core_models
{

/// Ein Skalarprodukt in 16 Teilsummen fester Reihenfolge (E1 a: dieselbe Reihenfolge bei jedem Aufruf und auf jedem
/// Weg, ohne fast-math parallel rechenbar).
[[nodiscard]] double skalarprodukt(const double* a, const double* b, std::size_t n);

/// Zwei Filter linear gemischt, je Glied aus_j = x_j + a·(y_j − x_j) (Zug und Hand der `Wellenschleife`, 34m-7c); skalar
/// und AVX Bit fuer Bit gleich (jedes Glied fuer sich, ohne FMA). `aus` darf nicht `x` oder `y` sein.
void mischeLinear(const double* x, const double* y, double a, double* aus, std::size_t n);

}  // namespace lumi::kern
