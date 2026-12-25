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

bool pedalAllowed(PedalSlot slot, PedalKind kind)
{
    if (kind == PedalKind::None) return true;
    switch (slot)
    {
        case PedalSlot::Left: return kind == PedalKind::UnaCorda || kind == PedalKind::Soft;
        case PedalSlot::Center: return kind == PedalKind::Sostenuto || kind == PedalKind::Moderator || kind == PedalKind::BassSustain;
        case PedalSlot::Right: return kind == PedalKind::Sustain;
    }
    return false;
}

QLatin1String pedalName(PedalKind kind)
{
    switch (kind)
    {
        case PedalKind::UnaCorda: return QLatin1String("unaCorda");
        case PedalKind::Soft: return QLatin1String("soft");
        case PedalKind::Sostenuto: return QLatin1String("sostenuto");
        case PedalKind::Moderator: return QLatin1String("practice");
        case PedalKind::Sustain: return QLatin1String("sustain");
        case PedalKind::BassSustain: return QLatin1String("bassSustain");
        case PedalKind::None: break;
    }
    return QLatin1String("none");
}

PedalKind pedalFromName(const QString& name)
{
    for (const PedalKind kind : {PedalKind::UnaCorda, PedalKind::Soft, PedalKind::Sostenuto, PedalKind::Moderator, PedalKind::Sustain,
                               PedalKind::BassSustain})
        if (name == pedalName(kind)) return kind;
    return PedalKind::None;
}

QLatin1String noisesName(KeyNoises kind)
{
    return kind == KeyNoises::GrandPiano ? QLatin1String("grand") : QLatin1String("none");
}

KeyNoises noisesFromName(const QString& name)
{
    return name == noisesName(KeyNoises::GrandPiano) ? KeyNoises::GrandPiano : KeyNoises::None;
}

void sanitizeKeyboard(Keyboard& t)
{
    t.bassSustainTo = std::clamp(t.bassSustainTo, kKeyboardMin, kKeyboardMax + 1);
    if (!pedalAllowed(PedalSlot::Left, t.left)) t.left = PedalKind::None;
    if (!pedalAllowed(PedalSlot::Center, t.center)) t.center = PedalKind::None;
    if (!pedalAllowed(PedalSlot::Right, t.right)) t.right = PedalKind::None;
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
    const auto pedal = [&pedals](const char* slot, PedalKind defaultValue) {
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
