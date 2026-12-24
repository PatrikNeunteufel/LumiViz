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
inline constexpr int kVoiceColors = 8;

/// So viele Stimmen kennt das Muster: die benannten — oder mehr, wenn eine Note eine hoehere traegt.
[[nodiscard]] int voiceCount(const Pattern& pattern);
/// Der Name der Stimme `nr` (1 …); ohne eigenen „Voice <nr>"; 0 = „No voice".
[[nodiscard]] QString voiceName(const Pattern& pattern, int nr);
/// Die Farbe der Stimme; 0 = grau. Rot gibt es nicht: es heisst „nicht spielbar".
[[nodiscard]] QColor voiceColor(int nr);
/// Traegt die Stimme den Streifen links an der Note?
[[nodiscard]] inline bool voiceWithStrip(int nr)
{
    return nr > kVoiceColors;
}

/// Eine Stimme anhaengen; ihre Nummer, 0 = es sind schon `kStimmenMax`.
int createVoice(Pattern& pattern, const QString& name);
/// Der Stimme einen Namen geben. false = es gibt sie nicht.
bool renameVoice(Pattern& pattern, int nr, const QString& name);
/// Die Stimme weg: ihre Noten bleiben und tragen keine mehr, die hoeheren ruecken nach. false = es gibt sie nicht.
bool removeVoice(Pattern& pattern, int nr);

}  // namespace lumi::loop
