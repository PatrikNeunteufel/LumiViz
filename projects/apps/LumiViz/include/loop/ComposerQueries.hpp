/**
 * @file ComposerAbfragen.hpp
 * @brief Loop: was der Loop vom Composer wissen muss — als Schnittstelle, bei der
 *        sich der Composer anmeldet (S128, Entscheid Patrik N1 b)
 *
 * Der Composer steht über dem Loop (Entscheid Patrik S108, L4): führt er den
 * Ton, spielt das Panel Loop nicht. Seit S127 zeigt das Panel außerdem die
 * Stelle, an der der Composer den Loop spielt (W1 a, W2 a), und rollt mit der
 * Marke so, wie es für den Composer eingestellt ist (W3 a).
 *
 * Die Abhängigkeit läuft in einer Richtung: der Composer kennt den Loop, der
 * Loop kennt den Composer nicht. Er fragt über die drei Funktionen hier; der
 * Composer meldet beim Aufbau der App ein, was sie antworten
 * (`composer::meldeLoopAbfragenAn`). Ohne Anmeldung — etwa in einem Test ohne
 * Composer — gilt: der Composer führt nicht, spielt den Loop nicht, die Marke
 * rollt stetig.
 *
 * Nur im UI-Thread benutzt; angemeldet wird einmal, bevor ein Panel fragt.
 */
#pragma once

#include <QString>

#include <functional>
#include <vector>

namespace lumi::loop
{

struct ComposerQueries
{
    /// Führt der Composer gerade den Ton?
    std::function<bool()> leadsAudio;
    /// Die Stellen im Durchlauf des Loops `datei`, wie der Composer ihn spielt (ms): der
    /// lauteste Clip zuerst, dann die leiseren (S130, W8 a); leer = er spielt ihn nicht.
    std::function<std::vector<double>(const QString& file)> loopPositionsMs;
    /// Rollt eine Achse mit der Marke seitenweise statt stetig (die Einstellung des Composers)?
    std::function<bool()> followPlayheadPageWise;
};

/// Die Antworten des Composers anmelden; eine leere Funktion gilt als nicht angemeldet.
void setComposerQueries(ComposerQueries queries);

[[nodiscard]] bool composerLeadsAudio();
[[nodiscard]] std::vector<double> composerLoopPositionsMs(const QString& file);
/// Die erste davon (der lauteste Clip); -1 = keine.
[[nodiscard]] double composerLoopPositionMs(const QString& file);
[[nodiscard]] bool followPlayheadPageWise();

}  // namespace lumi::loop
