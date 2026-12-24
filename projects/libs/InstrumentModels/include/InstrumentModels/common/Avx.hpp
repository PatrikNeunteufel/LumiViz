/**
 * @file Avx.hpp
 * @brief Gemeinsam: kann dieser Rechner AVX rechnen? — einmal geprueft, fuer jeden Kern, der einen AVX-Weg zur Laufzeit
 *        waehlt (RK2 a, S232: `zupf/ModenSchritt`; 34m-7c, S270: `gemeinsam/Skalarprodukt`)
 *
 * AVX, wenn der Prozessor es kann (CPUID) und das Betriebssystem die YMM-Register sichert (XGETBV). Ein AVX-Weg steht
 * als Intrinsics in seiner .cpp-Datei, nicht als Schalter fuer die ganze Datei: unter clang und gcc tragen seine
 * Funktionen `LUMI_AVX` (`target("avx")`), MSVC erlaubt die Intrinsics ohne Schalter. So traegt nur dieser Code
 * AVX-Befehle, und jede Rechnung steht in ihrer Reihenfolge (kein FMA).
 */
#pragma once

#if defined(__x86_64__) || defined(_M_X64)
#define LUMI_X64 1
#endif

#if defined(LUMI_X64) && (defined(__clang__) || defined(__GNUC__))
#define LUMI_AVX __attribute__((target("avx")))
#else
#define LUMI_AVX
#endif

namespace lumi::core_models
{

/// Kann dieser Rechner den AVX-Weg rechnen? (einmal geprueft)
[[nodiscard]] bool avxPossible();

/// Die Wahl eines Wegs mit und ohne AVX (fuer Tests erzwingbar).
enum class SimdSelection
{
    Automatic,  ///< AVX, wenn moeglich
    Scalar,
    Avx,  ///< nur, wenn moeglich — sonst skalar
};

/// Die Bausteine des Takts der Klasse 7 (`gemeinsam/Skalarprodukt`, `gemeinsam/Polbank`): rechnen sie mit AVX? (Der Kern
/// `pluckedString` waehlt seinen Weg eigens, `zupf::setzeModenWeg`.)
[[nodiscard]] bool tickWithAvx();
/// Der Name des Wegs der Bausteine des Takts („scalar“ oder „avx“).
[[nodiscard]] const char* tickPath();
/// Fuer Tests und Messungen: den Weg der Bausteine des Takts erzwingen (gilt ab dem naechsten Aufruf).
void setTickPath(SimdSelection choice);

}  // namespace lumi::kern
