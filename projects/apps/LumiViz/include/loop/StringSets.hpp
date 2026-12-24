/**
 * @file StringSets.hpp
 * @brief Loop: the strings of a string instrument — tuning, capo and the
 *        rule by which a note gets its string
 *        (docs/audio/Saiten_Konzept.md, stage 23a; decisions Patrik S132:
 *        S-M1 a, S-M2 a, S-M2b, S-M2c a)
 *
 * The strings belong to the **instrument** (S-M1 a): a `StringSet` carries per
 * string the tone of the open string and the capo. An instrument without strings is
 * as up to stage 22. A note can carry its string (S-M2 a); if it carries
 * none, the program selects it by the rule of the pattern (S-M2b, S-M2c a).
 *
 * Only the model lives here — which string a note gets is not computed until
 * stage 23b. No Qt widget, no audio engine.
 */
#pragma once

#include "loop/Articulation.hpp"

#include <QLatin1String>
#include <QString>

#include <algorithm>
#include <functional>
#include <vector>

namespace lumi::loop
{

/// The maximum number of strings of an instrument (a twelve-string).
inline constexpr int kStringsMax = 12;
/// How far up the capo can go, in frets.
inline constexpr int kCapoMax = 12;
/// How many frets above the open string (with capo) a tone can still be fretted (stage 23b, set by Claude: a guitar with
/// 24 frets).
inline constexpr int kFretsMax = 24;

/// The rule for a note without a string of its own (S-M2b, both selectable).
enum class StringChoice : int
{
    /// *Per chord*: notes that sound at the same time on different strings with the smallest distance of the frets; if
    /// equal, the lowest hand position. Without memory.
    PerSound = 0,
    /// *Follow hand*: like PerSound, but among several possibilities the one nearest to the hand position of the
    /// previous sound.
    Hand = 1,
};

/// How the rule is written in a file: `perChord`, `followHand`.
[[nodiscard]] inline QLatin1String stringChoiceName(StringChoice choice)
{
    return QLatin1String(choice == StringChoice::Hand ? "followHand" : "perChord");
}
/// If the rule is missing or unknown, *Per chord* applies.
[[nodiscard]] inline StringChoice stringChoiceFromName(const QString& name)
{
    return name == QLatin1String("followHand") ? StringChoice::Hand : StringChoice::PerSound;
}

/// The strings of an instrument.
struct StringSet
{
    /// Per string the tone of the open string (MIDI number, 0 … 127), in the order on the instrument — for the guitar
    /// from the low E string on (`E2 A2 D3 G3 B3 E4`), for the ukulele `G4 C4 E4 A4` (the G string is high). The
    /// position in the list is the string of a note (`Note::stringIndex`). Empty = not a string instrument.
    std::vector<int> openNote;
    int capo = 0;  ///< 0 … `kCapoMax`: how many frets higher every open string sounds
    /// The rule a new pattern of this instrument gets (S-M2c a).
    StringChoice choice = StringChoice::PerSound;
    /// Scale: the scale length, the vibrating length from nut to bridge, in mm (stage 23d, decision S-U3 a); 0 = not
    /// set — then `kScaleLengthDefaultMm` applies. Positions on the instrument (pickups) are given in mm from the
    /// bridge and are turned into a share of the string with it.
    double scaleLengthMm = 0.0;
    /// The strum a new pattern of this instrument gets (stage 24a, S-W2 a) — like `choice`.
    Strum strum;
    /// *Fretless* (stage 25c, S-L9 a): without frets — a slide glides continuously instead of from fret to fret; the
    /// tabs show no fret number.
    bool fretless = false;
    /// *Tremolo arm* (stage 28c-2a, SK11 a): how far the tremolo arm lowers and raises the tone, in semitones
    /// (0 … `kTremoloArmMaxHt`); both 0 = no arm — then the Pitch lane has no effect on the string (SF6 a). In the file
    /// `tremoloDown`, `tremoloUp` (since `.lvinst` version 15, always).
    double tremoloArmDownHt = 0.0;
    double tremoloArmUpHt = 0.0;
    /// Since 34k-8e (ZG2 a): how far the hand reaches on the instrument, in semitones above the open string without
    /// capo — the set of a core (`core::CoreStringSet::frets`; guitar 19, lute and oud 12). 0 = no limit of the
    /// instrument: then `kFretsMax` from the capo. Not in the file: a core provides it when loading
    /// (`adoptCoreStrings`, Instrument.hpp).
    int frets = 0;

    [[nodiscard]] bool isStringInstrument() const { return !openNote.empty(); }
    [[nodiscard]] bool hasTremoloArm() const { return tremoloArmDownHt > 0.0 || tremoloArmUpHt > 0.0; }
    [[nodiscard]] int count() const { return static_cast<int>(openNote.size()); }

    [[nodiscard]] bool operator==(const StringSet&) const = default;
};

/// The tremolo arm (SK11 a): the limit per direction, and what applies when it is switched on in the creator (set by
/// Claude, to be checked in the listening samples).
inline constexpr double kTremoloArmMaxHt = 24.0;
inline constexpr double kTremoloArmDownDefault = 2.0;
inline constexpr double kTremoloArmUpDefault = 1.0;

/// The limits of the scale length, in mm; and what applies as long as none is set (set by Claude: a guitar with 648 mm,
/// until the presets carry their own with a source — S-U3 a).
inline constexpr double kScaleLengthMinMm = 100.0;
inline constexpr double kScaleLengthMaxMm = 1200.0;
inline constexpr double kScaleLengthDefaultMm = 648.0;
/// The scale length used for computing: the one set or the default.
[[nodiscard]] inline double scaleLengthOf(const StringSet& strings)
{
    return strings.scaleLengthMm > 0.0 ? strings.scaleLengthMm : kScaleLengthDefaultMm;
}

/// The fret at which `height` lies on `stringIndex` — counted from the capo (0 = the open string with capo). It can be
/// fretted in 0 … `highestFret`.
[[nodiscard]] inline int fretOn(const StringSet& strings, int stringIndex, int height)
{
    return height - strings.openNote[static_cast<std::size_t>(stringIndex)] - strings.capo;
}
/// The highest playable fret from the capo: `kFretsMax`, or since 34k-8e on an instrument with a limit of its own
/// (`StringSet::frets`) what remains of it above the capo.
[[nodiscard]] inline int highestFret(const StringSet& strings)
{
    return strings.frets > 0 ? std::max(0, strings.frets - strings.capo) : kFretsMax;
}
[[nodiscard]] inline bool grabbableOn(const StringSet& strings, int stringIndex, int height)
{
    if (stringIndex < 0 || stringIndex >= strings.count()) return false;
    const int fret = fretOn(strings, stringIndex, height);
    return fret >= 0 && fret <= highestFret(strings);
}

/// The highest partial of a flageolet (S-W7 a, set by Claude: n up to 6).
inline constexpr int kFlageoletPartialMax = 6;

/// How a tone is produced as a flageolet on a string (S-W7 a).
struct Flageolet
{
    int partial = 0;          ///< 2 … `kFlageoletPartialMax`; 0 = none on this string
    int fret = 0;             ///< fretted (from the capo): 0 for a natural one
    bool artificial = false;  ///< fretted, the node 12 frets above it (n = 2)

    [[nodiscard]] bool operator==(const Flageolet&) const = default;
};
/// How many semitones the partial `n` lies above the fundamental, rounded: 12, 19, 24, 28, 31 for n = 2 … 6 (n = 5 sounds
/// 14 cents lower, n = 6 2 cents higher).
[[nodiscard]] int partialSemitones(int partial);
/// The flageolet with which `height` (the sounding tone) is produced on `stringIndex`: first a natural one (open
/// string, the smallest n), otherwise an artificial one (fretted at fret f, up to f + 12 ≤ `highestFret`).
[[nodiscard]] Flageolet flageoletOn(const StringSet& strings, int stringIndex, int height);

/// Clamps the values to their limits: at most `kStringsMax` strings (anything beyond
/// is dropped), each tone to 0 … 127, the capo to 0 … `kCapoMax`.
void sanitizeStrings(StringSet& strings);

/// A tuning as offered in the Creator under *Tuning* (S-U1 a).
struct TuningTemplate
{
    const char* key;  ///< `guitar`, `dropD` …
    const char* title;       ///< as shown in the program: "Guitar standard"
    std::vector<int> openNote;   ///< the tones of the open strings, like `StringSet::openNote`
    /// The usual scale length in mm (S-U3 a, S-K7 a; evidence in
    /// docs/audio/Saiten_Konzept.md §6b) — whoever selects the template gets it.
    double scaleLengthMm = 0.0;
    /// Without frets (stage 25c, S-L9 a) — whoever selects the template gets it (the violin).
    bool fretless = false;
};

/// The templates in the order of the selection — without *None* and *Custom*.
[[nodiscard]] const std::vector<TuningTemplate>& tuningTemplates();
/// The template whose tones `strings` carries (the capo does not count) — or
/// nullptr: no string instrument or a tuning of its own (*Custom*). The
/// template is not stored in the file; it follows from the tones.
[[nodiscard]] const TuningTemplate* templateOf(const StringSet& strings);

}  // namespace lumi::loop
