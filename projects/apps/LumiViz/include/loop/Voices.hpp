/**
 * @file Voices.hpp
 * @brief Loop: the voices of an instrument pattern — number, names, colors (31g;
 *        docs/audio/Spielweisen_Konzept.md HD2 a, HD2-1 a)
 *
 * A voice says what a note belongs to (the hand at the grand piano, a voice of the score).
 * It has no effect on the sound. The number is on the note (`Note::tune`, 0 = none),
 * the name on the pattern (`Pattern::voices`). No window and no state here.
 */
#pragma once

#include "loop/Loop.hpp"

#include <QColor>
#include <QString>

namespace lumi::loop
{

/// There are this many distinct colors; the voices beyond them repeat the colors with a stripe.
inline constexpr int kVoiceColors = 8;

/// The number of voices the pattern knows: the named ones — or more if a note carries a higher one.
[[nodiscard]] int voiceCount(const Pattern& pattern);
/// The name of voice `nr` (1 …); without a name of its own "Voice <nr>"; 0 = "No voice".
[[nodiscard]] QString voiceName(const Pattern& pattern, int nr);
/// The color of the voice; 0 = gray. There is no red: it means "not playable".
[[nodiscard]] QColor voiceColor(int nr);
/// Does the voice carry the stripe at the left of the note?
[[nodiscard]] inline bool voiceWithStrip(int nr)
{
    return nr > kVoiceColors;
}

/// Append a voice; its number, 0 = there are already `kVoicesMax`.
int createVoice(Pattern& pattern, const QString& name);
/// Give the voice a name. false = it does not exist.
bool renameVoice(Pattern& pattern, int nr, const QString& name);
/// Remove the voice: its notes stay and no longer carry any, the higher ones move up. false = it does not exist.
bool removeVoice(Pattern& pattern, int nr);

}  // namespace lumi::loop
