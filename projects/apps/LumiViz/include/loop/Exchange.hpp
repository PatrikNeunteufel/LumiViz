/**
 * @file Exchange.hpp
 * @brief Loop: patterns, clips and tracks as files — `.lvpattern`, `.lvclip`,
 *        `.lvtrack` (docs/audio/Loop_Konzept.md §4o, stage 33; Patrik's decisions
 *        S167: PE1, PE1-1 a, PE2 a, PE3 b, LC1 a)
 *
 * Reuse your own creations in other loops. Each of the three files carries
 * a **small loop** — written and read like a `.lvloop` (`alsJson`,
 * `fromJson`), in a wrapper with a format of its own:
 *
 * ```
 * {"format": "lumiviz-pattern" | "lumiviz-clip" | "lumiviz-track", "version": 1, "loop": {…}}
 * ```
 *
 * - `.lvpattern`: one pattern, no channel.
 * - `.lvclip`: one channel with one clip from bar 0 and its pattern (LC1 a).
 * - `.lvtrack`: one channel with all clips at their bars (PE3 b) and every pattern
 *   that a clip refers to.
 *
 * Instruments, kits and samples are only referred to, not packed. Grid and
 * time signature are in the small loop (`beatsPerBar`, `stepsPerBeat`) — the import
 * converts accordingly (PE2 a). No Qt widget, no audio engine.
 */
#pragma once

#include "loop/Loop.hpp"

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <optional>

namespace lumi::loop
{

enum class ExchangeKind : int
{
    Pattern,  ///< `.lvpattern`
    Clip,    ///< `.lvclip`
    Lane,    ///< `.lvtrack`
};

inline constexpr int kExchangeFormatVersion = 1;
inline constexpr const char* kPatternFileExtension = ".lvpattern";
inline constexpr const char* kClipFileExtension = ".lvclip";
inline constexpr const char* kTrackFileExtension = ".lvtrack";

/// `.lvpattern`, `.lvclip`, `.lvtrack`.
[[nodiscard]] QString exchangeExtension(ExchangeKind kind);
/// The kind by the extension of a file; nothing = none of these three.
[[nodiscard]] std::optional<ExchangeKind> exchangeKindOfFile(const QString& file);

/// The folder in the user folder that the dialogs suggest (PE1): `patterns` for
/// `.lvpattern`, `tracks` for `.lvclip` and `.lvtrack`. Empty = no user folder.
[[nodiscard]] QString ownExchangeFolder(ExchangeKind kind);
/// In tests: `basis` instead of the user folder (with `patterns`, `tracks` below it); empty = back.
void setExchangeBaseForTests(const QString& basis);

// --- Extract -----------------------------------------------------------------
// The small loop carries tempo, time signature, grid and swing of the loop, no tags;
// volume and limiter stay at their defaults (the import does not adopt them).

/// The pattern `name` alone. nothing = there is no pattern with this name.
[[nodiscard]] std::optional<Loop> patternFile(const Loop& loop, const QString& name);
/// The clip `clip` in the channel `channel` from bar 0, with effects, *FX*, expression and
/// freeze fingerprint, and its pattern; the channel only carries its name.
/// nothing = no such clip or its pattern is missing.
[[nodiscard]] std::optional<Loop> clipFile(const Loop& loop, int channel, int clip);
/// The channel `channel` (name, on, fader, all clips at their bars) and every pattern
/// that one of its clips refers to, in the order of the loop. nothing = no such channel.
[[nodiscard]] std::optional<Loop> trackFile(const Loop& loop, int channel);

// --- File ---------------------------------------------------------------------

/// Writes the small loop into the wrapper of the kind. Paths of the user's own files relative
/// to the file if they lie below it — as with a `.lvloop`.
bool saveExchange(ExchangeKind kind, const Loop& part, const QString& filePath);
/// Reads a file of the kind `art`. false = no such file: a different format, a
/// version from tomorrow (`tooNew`), no loop in it, or not the layout of the kind
/// (`.lvpattern` one pattern without a channel, `.lvclip` one channel with one clip,
/// `.lvtrack` one channel). If a referenced file is missing, `report` says so.
bool loadExchange(const QString& filePath, ExchangeKind kind, Loop& part, QStringList* report = nullptr,
                   bool* tooNew = nullptr);
/// The same without a file — the text as `saveExchange` writes it (Publish packs
/// bytes); paths relative to `baseFolder`.
[[nodiscard]] QByteArray exchangeText(ExchangeKind kind, const Loop& part, const QString& baseFolder = {});
bool exchangeFromText(const QByteArray& text, ExchangeKind kind, Loop& part, const QString& baseFolder = {},
                      QStringList* report = nullptr, bool* tooNew = nullptr);
/// The same as a JSON object — the wrapper inside another file, for example the origin of a
/// wave pattern in the `.lvloop` (stage 15b, WV7 a).
[[nodiscard]] QJsonObject exchangeToJson(ExchangeKind kind, const Loop& part, const QString& baseFolder = {});
bool exchangeFromJson(const QJsonObject& envelope, ExchangeKind kind, Loop& part, const QString& baseFolder = {},
                      QStringList* report = nullptr, bool* tooNew = nullptr);

// --- Conversion (PE2 a) ---------------------------------------------------------

/// What the conversion had to round in a drum pattern.
struct Conversion
{
    int shifted = 0;      ///< hits that did not fall exactly on a step
    int merged = 0;  ///< hits that fell on the same step as another one (the louder one stayed)

    [[nodiscard]] bool operator==(const Conversion&) const = default;
};

/// Converts the small loop to a different time signature and a different grid — by
/// **beats** (PE2 a): the time in beats stays.
/// - Notes: to the step at or before their start, `startOffset` carries the remainder;
///   the duration likewise with `endOffset` — exact in time.
/// - Drum rows: every hit to the nearest step (at exactly half the distance the
///   earlier one); two on one step become one, the louder one stays.
/// - Chord entries to the step of their notes, the lanes over time converted exactly,
///   the expression on the clip (in bars) by way of the beats.
/// - Bars of a pattern from its beats, rounded up; start and repeats of the clips
///   stay (PE3 b).
/// - A wave pattern (stage 15b): the placement in steps likewise; section and autotune
///   are given in seconds of the file and stay.
/// Same time signature and same grid: nothing changes, bit for bit.
Conversion convertGrid(Loop& part, int beatsPerBar, int stepsPerBeat);

// --- Insert ---------------------------------------------------------------------

/// What happened during the insertion — for the message in the interface.
struct Insertion
{
    Conversion conversion;
    bool converted = false;  ///< time signature or grid differed
    /// For each pattern stored under a different name, "old → new" (same name, different content).
    QStringList renamed;
    int channel = -1;            ///< the channel in which it is now
    bool newChannel = false;   ///< a clip did not fit in its place (or a track)
    /// Effect blocks that referred to a channel outside the file as control signal and now
    /// refer to none (stage 15l, ST2 a).
    int withoutControlSignal = 0;
};

/// Inserts the small loop of a file of the kind `art` into `target`:
/// 1. converted to time signature and grid of `target` (PE2 a);
/// 2. every pattern under its name — if there is one with the same content, it is shared;
///    with different content the next free name `<name>_2`, `_3`, … (or one of those with the
///    same content), like *Keep both*;
/// 3. `.lvpattern`: a clip with one repeat, `.lvclip`: the clip — both from `bar` in the
///    channel `channel`; if there is not enough room there up to the next clip (or the channel
///    does not exist), in a new channel at the end, named after the pattern or the channel of the
///    file respectively. `.lvtrack`: the channel at the end, the clips at their bars (PE3 b);
///    `channel` and `bar` do not count.
/// 4. Control signals (stage 15l): the channel of the file gets a new id (or that of the
///    channel the clip goes into), an effect block that refers to it follows; if one refers to
///    another channel, it refers to none afterwards (`withoutControlSignal`).
/// After that `target` is sanitized. A `part` without the layout of its kind changes nothing (channel −1).
Insertion insertInto(Loop& target, Loop part, ExchangeKind kind, int channel = -1, int bar = 0);

}  // namespace lumi::loop
