/**
 * @file ClipKurve.hpp
 * @brief Loop: die Kurven am Clip, die eine Ueberlagerung der Taktachse bearbeitet
 *        (Stufe 28g; docs/audio/Spielweisen_Konzept.md, Entscheide Patrik S280 Ü1 a, Ü2 a)
 *
 * Eine Kurve am Clip ist eine Linie aus `SpurPunkt` in Takten ab dem Anfang des Clips, mit
 * einer Vorgabe, die gilt, solange sie keine Punkte hat. Die Taktachse bearbeitet jede Kurve
 * gleich — zeichnen, greifen, Undo, *Clear* —, in einer **Ueberlagerung**, die eine Taste
 * (ohne Modifier) ein- und ausschaltet. Heute gibt es nur die Expression (`LoopClip::expression`).
 * Spaetere Kurven (Parameter von Effekten und Plugins im Knoteneditor) kommen als weitere
 * Eintraege: die Kennung muss dann auch „Knoten / Parameter“ tragen koennen, deshalb ist sie
 * ein Text und der Zugriff eine Funktion, kein Feld.
 */
#pragma once

#include "loop/Loop.hpp"
#include "loop/TimeLane.hpp"

#include <QString>

#include <functional>
#include <vector>

namespace lumi::loop
{

/// Eine Kurve am Clip, wie eine Ueberlagerung sie bearbeitet.
struct ClipCurve
{
    QString id;        ///< fest und eindeutig, etwa „expression“
    QString name;           ///< fuer Knopf, Hinweis und Undo, etwa „Expression“
    int key = 0;          ///< `Qt::Key`, ohne Modifier (Ü2 a)
    double minimum = 0.0;   ///< unten im Clip
    double maximum = 1.0;   ///< oben im Clip
    double defaultValue = 1.0;   ///< der Wert ohne Punkte (und vor dem ersten)
    /// Die Punkte dieser Kurve am Clip, zum Lesen und zum Aendern.
    std::function<const std::vector<LanePoint>&(const LoopClip&)> read;
    std::function<std::vector<LanePoint>&(LoopClip&)> change;
    /// Ein Wert, wie der Hinweis ihn nennt: „−12.0 dB“, „silent“.
    std::function<QString(double)> valueText;

    /// Der Wert als Anteil des Bereichs (0 unten, 1 oben) und zurueck.
    [[nodiscard]] double share(double value) const
    {
        return maximum > minimum ? (value - minimum) / (maximum - minimum) : 0.0;
    }
    [[nodiscard]] double valueFromShare(double share) const { return minimum + share * (maximum - minimum); }
};

/// Alle Kurven am Clip, in der Reihenfolge der Knoepfe; heute nur die Expression.
[[nodiscard]] const std::vector<ClipCurve>& clipCurves();
/// Die Kurve mit dieser Kennung; nullptr = keine.
[[nodiscard]] const ClipCurve* clipCurve(const QString& id);
/// Die Kennung der Expression.
[[nodiscard]] QString expressionId();

/// Ist die Expression des Clips ueber seine ganze Laenge 0 — er klingt nicht (Befund S280)?
/// `takte` ist die Laenge des Clips mit allen Wiederholungen. Ohne Punkte nie.
[[nodiscard]] bool silentOverWholeLength(const LoopClip& clip, double bars);

}  // namespace lumi::loop
