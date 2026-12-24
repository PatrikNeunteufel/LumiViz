/**
 * @file Abbruch.hpp
 * @brief InstrumentMeasure: eine lange Rechnung anhalten — das Signal des Aufrufers in jeder Aufgabe (Stufe 31g)
 *
 * Ein Stimmer rechnet Sekunden (Stab) bis ueber eine Stunde (Umlauf-Filter der gezupften Saite). Wer ihn auf einem eigenen
 * Faden laufen laesst, muss ihn anhalten koennen: ein Fenster wartet beim Schliessen auf seinen Faden
 * (`Bootstrap_Integration.md` §6). Der Aufrufer oeffnet einen `AbbruchBereich` mit seinem Signal; bis er endet, gilt es auf
 * diesem Thread und — ueber `parallelAbbrechbar` — in jeder Aufgabe des Pools, auch in verschachtelten. Die Rechnung ruft an
 * ihren Schritten `pruefeAbbruch()`; steht das Signal, wirft es `Abgebrochen` bis zum Aufrufer.
 *
 * Ohne Bereich (oder ohne Signal) aendert nichts davon etwas: `pruefeAbbruch` liest einen Zeiger, `parallelAbbrechbar` ist
 * `kern::parallelJe`.
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include <atomic>
#include <cstddef>
#include <functional>

namespace lumi::messung
{

/// Geworfen von `pruefeAbbruch`. Mit Absicht **keine** `std::exception`: der Entwurf des Umlauf-Filters faengt diese je
/// Start ab (ein Start, der nicht auswertbar ist, zaehlt nicht) und liefe sonst nach dem Abbruch weiter.
struct Abgebrochen
{
};

/// Solange er lebt, gilt `signal` auf diesem Thread (nullptr = keines); danach das vorige.
class AbbruchBereich
{
public:
    explicit AbbruchBereich(const std::atomic<bool>* signal);
    ~AbbruchBereich();
    AbbruchBereich(const AbbruchBereich&) = delete;
    AbbruchBereich& operator=(const AbbruchBereich&) = delete;

private:
    const std::atomic<bool>* m_vorher;
};

/// Das Signal dieses Threads, nullptr = keines.
[[nodiscard]] const std::atomic<bool>* abbruchSignal();

/// Steht das Signal dieses Threads, `Abgebrochen` werfen.
void pruefeAbbruch();

/// Wie `kern::parallelJe`, das Signal des rufenden Threads gilt in jeder Aufgabe; steht es, beginnt keine weitere, und
/// `Abgebrochen` kommt nach dem Ende aller Threads beim Aufrufer an.
void parallelAbbrechbar(std::size_t anzahl, const std::function<void(std::size_t)>& aufgabe, unsigned threads = 0);

}  // namespace lumi::messung
