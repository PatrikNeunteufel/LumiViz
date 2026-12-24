/**
 * @file ModenSchritt.hpp
 * @brief InstrumentModels, Kern `pluckedString`: die Moden des Stegs einen Takt weiter — skalar oder mit AVX, zur Laufzeit
 *        gewaehlt (RK2 a, S232)
 *
 * Die Schleife (`zupf/Schleife`) rechnet je Takt alle Moden der Koerperdatei: Rekursion, Projektion auf die Richtungen an
 * den Stegpunkten, nach der Kraft der Rueckweg auf die Moden. Das traegt fast die ganze Rechenzeit einer Saite auf dem
 * Koerper (RK1, Bericht S230 §5). Hier zwei Wege fuer dieselbe Rechnung:
 *
 * - **skalar**: Schleifen ueber Zeiger ohne Ueberlappung, die der Compiler fuer SSE2 vektorisiert (RK1 a);
 * - **AVX**: dieselbe Rechnung mit 256-Bit-Intrinsics, vier Moden je Schritt — jede Rechnung in derselben Reihenfolge, ohne
 *   FMA; die vier festen Bahnen der Projektion sind die vier Lanes. Bit fuer Bit wie skalar (Test „RK2 a“).
 *
 * LS3-2 a (S254): eine Zeile kann kuerzer sein (`ModenFelder::laenge`, die mitschwingenden Saiten koppeln nur an die Moden
 * bis zu einer Grenze); beide Wege rechnen dann nur ihren vorderen Teil — in derselben Reihenfolge je Mode, Bit fuer Bit
 * gleich, und mit voller Laenge Bit fuer Bit wie vorher.
 *
 * Gewaehlt wird einmal: AVX, wenn der Prozessor es kann und das Betriebssystem die Register sichert (CPUID, XGETBV); sonst
 * skalar. Tests erzwingen einen Weg mit `setzeModenWeg`.
 */
#pragma once

#include "InstrumentModels/common/Avx.hpp"

#include <cstddef>

namespace lumi::core_models::pluck
{

/// Die Felder der Moden (je Feld N Werte; `e` D Zeilen zu N, Zeile d die Formwerte der Richtung d).
struct ModeFields
{
    double* zR = nullptr;
    double* zI = nullptr;
    double* ef = nullptr;  ///< die Kraft je Mode aus dem letzten Takt
    const double* polR = nullptr;
    const double* polI = nullptr;
    const double* b0R = nullptr;
    const double* b0I = nullptr;
    const double* b1R = nullptr;
    const double* b1I = nullptr;
    const double* e = nullptr;
    std::size_t N = 0, D = 0;
    /// LS3-2 a (S254): je Zeile so viele Moden vorne (ein Vielfaches von 4 bis N & ~3, oder N); dahinter sind die Formwerte
    /// der Zeile null und werden uebersprungen. `nullptr` = jede Zeile N (Bit fuer Bit wie vorher).
    const std::size_t* length = nullptr;
};

/// Ein Weg: `vor` — die Moden einen Takt weiter, die Bewegung je Richtung nach `uf` (D Werte, in vier festen Bahnen summiert);
/// `zurueck` — die Kraft je Richtung (D Werte) auf die Moden (`ef`) und in die Zustaende.
struct ModePath
{
    void (*before)(const ModeFields&, double* uf) = nullptr;
    void (*back)(const ModeFields&, const double* force) = nullptr;
    const char* name = "";
};

/// Die Wahl des Wegs (seit S270 die gemeinsame Wahl aus `gemeinsam/Avx`).
using ModeSelection = SimdSelection;

/// Der Weg nach der Wahl (Vorgabe: automatisch).
[[nodiscard]] const ModePath& modePath();
/// Kann dieser Rechner den AVX-Weg rechnen?
[[nodiscard]] bool modesAvxPossible();
/// Fuer Tests: einen Weg erzwingen (gilt ab dem naechsten Aufruf von `Schleife::weiter`).
void setModePath(ModeSelection choice);

}  // namespace lumi::kern::zupf
