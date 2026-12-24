/**
 * @file Stimmen.hpp
 * @brief Loop: die Stimmen eines Instrument-Musters — Zahl, Namen, Farben (31g;
 *        docs/audio/Spielweisen_Konzept.md HD2 a, HD2-1 a)
 *
 * Eine Stimme sagt, wozu eine Note gehoert (die Hand am Fluegel, eine Stimme der Partitur).
 * Sie wirkt nicht auf den Klang. Die Nummer steht an der Note (`Note::stimme`, 0 = keine),
 * der Name am Muster (`Muster::stimmen`). Hier ohne Fenster, ohne Zustand.
 */
#pragma once

#include "loop/Loop.hpp"

#include <QColor>
#include <QString>

namespace lumi::loop
{

/// So viele eigene Farben gibt es; die Stimmen darueber wiederholen sie mit einem Streifen.
inline constexpr int kStimmenFarben = 8;

/// So viele Stimmen kennt das Muster: die benannten — oder mehr, wenn eine Note eine hoehere traegt.
[[nodiscard]] int stimmenZahl(const Muster& muster);
/// Der Name der Stimme `nr` (1 …); ohne eigenen „Voice <nr>"; 0 = „No voice".
[[nodiscard]] QString stimmenName(const Muster& muster, int nr);
/// Die Farbe der Stimme; 0 = grau. Rot gibt es nicht: es heisst „nicht spielbar".
[[nodiscard]] QColor stimmenFarbe(int nr);
/// Traegt die Stimme den Streifen links an der Note?
[[nodiscard]] inline bool stimmeMitStreifen(int nr)
{
    return nr > kStimmenFarben;
}

/// Eine Stimme anhaengen; ihre Nummer, 0 = es sind schon `kStimmenMax`.
int legeStimmeAn(Muster& muster, const QString& name);
/// Der Stimme einen Namen geben. false = es gibt sie nicht.
bool benenneStimme(Muster& muster, int nr, const QString& name);
/// Die Stimme weg: ihre Noten bleiben und tragen keine mehr, die hoeheren ruecken nach. false = es gibt sie nicht.
bool entferneStimme(Muster& muster, int nr);

}  // namespace lumi::loop
