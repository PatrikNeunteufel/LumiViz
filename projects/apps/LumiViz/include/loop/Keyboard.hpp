/**
 * @file Keyboard.hpp
 * @brief Loop: the *Keyboard* block of an instrument — pedals in their slots, limit of *Bass sustain*
 *        (docs/audio/Spielweisen_Konzept.md §4.1, HA2 a, HA4 a; Instrumente_IC_Konzept.md FU2 a, KL4 a)
 *
 * Until S175 this was in `loop/HammerString.hpp` together with the hammer string. Since 34d (FU2 a) the block carries only
 * what planning and the editor need; what determines the calculation of a core (`undampedFrom`, Soft, moderator) is in
 * its table (`InstrumentModels/hammer/HammerCore.hpp`). *Bass sustain* and its limit come from IC (class 1 F-2 a).
 * The key range (`range` until version 23) has been carried by the table of the core since version 24
 * (`noteMin`/`noteMax`, KL4 a); a `range` in an older file is ignored.
 *
 * No Qt widget, no audio engine.
 */
#pragma once

#include <QJsonObject>
#include <QLatin1String>
#include <QString>

namespace lumi::loop
{

/// The range of a keyboard: A0 to C8 (like `kPitchMin`, `kPitchMax` in Loop.hpp).
inline constexpr int kKeyboardMin = 21;
inline constexpr int kKeyboardMax = 108;

/// The kind of a pedal; only certain ones are allowed per slot (`pedalAllowed`).
enum class PedalKind : int
{
    None = 0,
    UnaCorda = 1,     ///< left: the action shifts, the hammer hits fewer strings
    Soft = 2,        ///< left, *Soft*: the hammers move closer to the strings
    Sostenuto = 3,    ///< middle: holds the dampers that are up when the pedal is pressed
    Moderator = 4,    ///< middle, *Practice*: a felt between hammer and string
    Sustain = 5,      ///< right: lifts all dampers
    BassSustain = 6,  ///< middle, *Bass sustain* (from IC, class 1 F-2 a): lifts the dampers below `bassSustainTo`
};

/// The slot of a pedal.
enum class PedalSlot : int
{
    Left = 0,
    Center = 1,
    Right = 2,
};

/// May this kind be in this slot (HA4 a)? None may be anywhere.
[[nodiscard]] bool pedalAllowed(PedalSlot slot, PedalKind kind);
/// How the kind is written in a file: `none`, `unaCorda`, `soft`, `sostenuto`, `practice`, `sustain`, `bassSustain`.
[[nodiscard]] QLatin1String pedalName(PedalKind kind);
/// If the kind is missing or unknown: none.
[[nodiscard]] PedalKind pedalFromName(const QString& name);

/// The noises of the mechanics (since version 25, GR2 a, `loop/Noises.hpp`): release of the keys and the sustain pedal.
enum class KeyNoises : int
{
    None = 0,
    GrandPiano = 1,  ///< `grand`: the set `asset/loop/samples/noises/grand_*.wav`
};
/// The name in the file: none, grand — also the start of the file names of the set.
[[nodiscard]] QLatin1String noisesName(KeyNoises kind);
/// If the name is missing or unknown: none.
[[nodiscard]] KeyNoises noisesFromName(const QString& name);

/// The equipment of a keyboard (HA4 a). The pedal defaults are those of the grand piano; the noises are off at first, an
/// instrument switches them on.
struct Keyboard
{
    PedalKind left = PedalKind::UnaCorda;
    PedalKind center = PedalKind::Sostenuto;
    PedalKind right = PedalKind::Sustain;
    /// *Bass sustain*: the first key whose damper is not lifted (IC F-2 a; open, default C4).
    int bassSustainTo = 60;
    KeyNoises noises = KeyNoises::None;

    [[nodiscard]] bool operator==(const Keyboard&) const = default;
};

/// Clamp to the limits: `bassSustainTo` to `kKeyboardMin` … `kKeyboardMax` + 1; a pedal that is not
/// allowed in its slot becomes none.
void sanitizeKeyboard(Keyboard& keyboard);
/// The `keyboard` block: `{"pedals": {"left": …, "middle": …, "right": …}, "bassSustainBelow": …, "noises": …}` — and back
/// (sanitized). An `undampedFrom` from version 20 and a `range` up to version 23 are ignored (they are in the
/// table of the core).
[[nodiscard]] QJsonObject keyboardToJson(const Keyboard& keyboard);
[[nodiscard]] Keyboard keyboardFromJson(const QJsonObject& o);

}  // namespace lumi::loop
