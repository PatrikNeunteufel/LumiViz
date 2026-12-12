/**
 * @file TempoZeile.hpp
 * @brief Loop: was die Tempo-Zeile des Loop-Panels mit der Tempo-Spur tut, ohne Widget
 *        (docs/audio/Loop_Konzept.md §4q; docs/audio/Spielweisen_Konzept.md, SPT-5;
 *        Entscheide Patrik SK-T1 a, SV2 a, TP1-1 a, TP1-3 a)
 *
 * Der Wertebereich der Zeile folgt dem Loop (TP1-3 a): kleinste bis groesste Zahl aus
 * dem Feld BPM und den Punkten, 15 % der Spanne als Rand, mindestens ±20 BPM um das
 * Feld, innerhalb `kBpmMin` … `kBpmMax`. Beim Ziehen ueber den Rand waechst er mit,
 * weil der gezogene Punkt mitzaehlt.
 *
 * Die Bedienung (§4q) ist die der Spuren im Instrument-Editor (SV2 a): ein Punkt auf der
 * Linie setzt einen neuen mit dem Tempo dort, zwei Punkte an einer Stelle sind ein
 * Sprung. Die Kruemmung q einer Rampe haengt am Punkt, an dem sie beginnt (TP1-1 a);
 * ein Punkt mitten in eine Rampe gesetzt teilt sie, beide Teile behalten ihr q.
 *
 * Kein Qt-Widget, keine Audio-Engine.
 */
#pragma once

#include "loop/Tempo.hpp"

#include <cstddef>
#include <vector>

namespace lumi::loop
{

/// TP1-3 a: der Rand ueber und unter den Werten, in Anteilen der Spanne …
inline constexpr double kTempoRandAnteil = 0.15;
/// … und wenigstens so weit um das Feld BPM.
inline constexpr double kTempoRandMinBpm = 20.0;

/// Der Wertebereich der Tempo-Zeile in BPM.
struct TempoBereich
{
    double unten = 0.0;
    double oben = 0.0;
    [[nodiscard]] bool operator==(const TempoBereich&) const = default;
};

/// Der Wertebereich nach TP1-3 a fuer das Feld `bpm` und die Punkte `punkte`.
[[nodiscard]] TempoBereich tempoBereich(double bpm, const std::vector<TempoPunkt>& punkte);

/// Gehoert der Punkt `i` zu einem Sprung (ein zweiter Punkt an derselben Stelle)?
[[nodiscard]] bool imTempoSprung(const std::vector<TempoPunkt>& punkte, std::size_t i);

/// Beginnt am Punkt `i` eine Rampe (der naechste liegt an einer anderen Stelle, mit
/// anderem Tempo)? Nur dann wirkt sein q.
[[nodiscard]] bool beginntTempoRampe(const std::vector<TempoPunkt>& punkte, std::size_t i);

/// Einen Punkt legen (die Punkte gerichtet): liegt an der Stelle schon einer, nimmt er
/// dessen Tempo — an einem Sprung der zweite (SV2 a); sonst kommt er dazu, mit dem q der
/// Rampe, in der er liegt (sonst der Vorgabe). Sein Platz; -1 = nicht moeglich (Stelle
/// vor 0, Spur voll).
int legeTempoPunkt(std::vector<TempoPunkt>& punkte, TempoPunkt punkt);

/// Aus dem Punkt `index` einen Sprung machen: ein zweiter an derselben Stelle (SV2 a).
/// Der Platz des zweiten; -1 = nicht moeglich (schon ein Sprung, Spur voll).
int legeTempoSprung(std::vector<TempoPunkt>& punkte, int index);

}  // namespace lumi::loop
