/**
 * @file Tuning.cpp
 * @brief Loop: the voices of an instrument pattern (31g)
 */

#include "loop/Voices.hpp"

#include <QCoreApplication>

#include <algorithm>

namespace lumi::loop
{

int voiceCount(const Pattern& pattern)
{
    int number = static_cast<int>(pattern.voices.size());
    for (const Note& note : pattern.notes) number = std::max(number, note.voice);
    return std::min(number, kVoicesMax);
}

QString voiceName(const Pattern& pattern, int nr)
{
    if (nr <= 0) return QCoreApplication::translate("lumi::loop::Voices", "No voice");
    if (nr <= pattern.voices.size() && !pattern.voices[nr - 1].isEmpty()) return pattern.voices[nr - 1];
    return QCoreApplication::translate("lumi::loop::Voices", "Voice %1").arg(nr);
}

QColor voiceColor(int nr)
{
    // the first is the blue in which notes without voices are shown
    static constexpr QRgb colors[kVoiceColors] = {0xff0078d7, 0xffe08a1e, 0xff2fa36b, 0xffb565d8,
                                                    0xff17a7b8, 0xffd65a94, 0xffa5a52a, 0xff8a7bf0};
    if (nr <= 0) return QColor(140, 140, 140);
    return QColor::fromRgb(colors[(nr - 1) % kVoiceColors]);
}

int createVoice(Pattern& pattern, const QString& name)
{
    const int nr = voiceCount(pattern) + 1;
    if (nr > kVoicesMax) return 0;
    // if a note carries a higher voice than has been named, those in between stay without a name
    while (pattern.voices.size() < nr - 1) pattern.voices.append(QString());
    pattern.voices.append(name);
    return nr;
}

bool renameVoice(Pattern& pattern, int nr, const QString& name)
{
    if (nr < 1 || nr > voiceCount(pattern)) return false;
    while (pattern.voices.size() < nr) pattern.voices.append(QString());
    pattern.voices[nr - 1] = name;
    return true;
}

bool removeVoice(Pattern& pattern, int nr)
{
    if (nr < 1 || nr > voiceCount(pattern)) return false;
    if (nr <= pattern.voices.size()) pattern.voices.removeAt(nr - 1);
    for (Note& note : pattern.notes)
    {
        if (note.voice == nr)
            note.voice = 0;
        else if (note.voice > nr)
            --note.voice;
    }
    return true;
}

}  // namespace lumi::loop
