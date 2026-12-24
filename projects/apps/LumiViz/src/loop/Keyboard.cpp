/**
 * @file Keyboard.cpp
 * @brief Loop: the *Keyboard* block (until S175 in `src/loop/HammerString.cpp`)
 */
#include "loop/Keyboard.hpp"

#include <QJsonArray>

#include <algorithm>
#include <initializer_list>

namespace lumi::loop
{

bool pedalAllowed(PedalSlot slot, PedalArt art)
{
    if (art == PedalArt::None) return true;
    switch (slot)
    {
        case PedalSlot::Left: return art == PedalArt::UnaCorda || art == PedalArt::Soft;
        case PedalSlot::Center: return art == PedalArt::Sostenuto || art == PedalArt::Moderator || art == PedalArt::BassSustain;
        case PedalSlot::Right: return art == PedalArt::Sustain;
    }
    return false;
}

QLatin1String pedalName(PedalArt art)
{
    switch (art)
    {
        case PedalArt::UnaCorda: return QLatin1String("unaCorda");
        case PedalArt::Soft: return QLatin1String("soft");
        case PedalArt::Sostenuto: return QLatin1String("sostenuto");
        case PedalArt::Moderator: return QLatin1String("practice");
        case PedalArt::Sustain: return QLatin1String("sustain");
        case PedalArt::BassSustain: return QLatin1String("bassSustain");
        case PedalArt::None: break;
    }
    return QLatin1String("none");
}

PedalArt pedalFromName(const QString& name)
{
    for (const PedalArt art : {PedalArt::UnaCorda, PedalArt::Soft, PedalArt::Sostenuto, PedalArt::Moderator, PedalArt::Sustain,
                               PedalArt::BassSustain})
        if (name == pedalName(art)) return art;
    return PedalArt::None;
}

QLatin1String noisesName(KeyNoises art)
{
    return art == KeyNoises::GrandPiano ? QLatin1String("grand") : QLatin1String("none");
}

KeyNoises noisesFromName(const QString& name)
{
    return name == noisesName(KeyNoises::GrandPiano) ? KeyNoises::GrandPiano : KeyNoises::None;
}

void sanitizeKeyboard(Keyboard& t)
{
    t.bassSustainTo = std::clamp(t.bassSustainTo, kKeyboardMin, kKeyboardMax + 1);
    if (!pedalAllowed(PedalSlot::Left, t.left)) t.left = PedalArt::None;
    if (!pedalAllowed(PedalSlot::Center, t.center)) t.center = PedalArt::None;
    if (!pedalAllowed(PedalSlot::Right, t.right)) t.right = PedalArt::None;
}

QJsonObject keyboardToJson(const Keyboard& t)
{
    // KL4 a (version 24): without `range` — the table of the core carries the key range
    return QJsonObject{{QStringLiteral("pedals"), QJsonObject{{QStringLiteral("left"), pedalName(t.left)},
                                                              {QStringLiteral("middle"), pedalName(t.center)},
                                                              {QStringLiteral("right"), pedalName(t.right)}}},
                       // since version 21 (FU2 a, from IC F-2 a), always written
                       {QStringLiteral("bassSustainBelow"), t.bassSustainTo},
                       // since version 25 (GR2 a), always written
                       {QStringLiteral("noises"), noisesName(t.noises)}};
}

Keyboard keyboardFromJson(const QJsonObject& o)
{
    Keyboard t;
    t.bassSustainTo = o.value(QStringLiteral("bassSustainBelow")).toInt(t.bassSustainTo);
    const QJsonObject pedals = o.value(QStringLiteral("pedals")).toObject();
    // if the entry of a slot is missing, the default applies; an unknown one means none
    const auto pedal = [&pedals](const char* slot, PedalArt defaultValue) {
        const QJsonValue value = pedals.value(QLatin1String(slot));
        return value.isString() ? pedalFromName(value.toString()) : defaultValue;
    };
    t.left = pedal("left", t.left);
    t.center = pedal("middle", t.center);
    t.right = pedal("right", t.right);
    t.noises = noisesFromName(o.value(QStringLiteral("noises")).toString());
    sanitizeKeyboard(t);
    return t;
}

}  // namespace lumi::loop
