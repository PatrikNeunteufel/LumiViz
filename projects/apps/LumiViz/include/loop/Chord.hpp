/**
 * @file Chord.hpp
 * @brief Loop: chords as a unit of their own — chord diagram or voicing, the `.lvchord` file,
 *        the conversion to notes (docs/audio/Saiten_Konzept.md §1,
 *        Patrik's decisions S137: S-T1 a to S-T6 a; stage 26a)
 *
 * A chord is a root note and a type (C major). How it is played depends on the instrument (S-T6 a):
 *
 * - **Chord diagram** (S-T3 a): for one tuning — one fret per string, open or not played, plus the
 *   fingers. It places notes with their strings; when moved along the fretboard (hand position) every
 *   played fret moves with it, an open string becomes fretted.
 * - **Voicing** (S-T6 a): the tones as distances above the lowest one, without a tuning — can be
 *   placed on any tone.
 *
 * A chord only places notes (S-T1 a): the pattern does not remember which chord they came from.
 *
 * - **Store** (S-T3 a): bundled under `asset/loop/chords` in collections
 *   `<collection>.lvchords` (S167, AK1 a: one file per tuning instead of thousands of single ones),
 *   referred to as `<collection>/<name>`: `guitar/c_major_1`; the user's own ones in the user folder
 *   under `chords`, as `user:<name>`; otherwise the path of a file.
 *
 * No Qt widget, no audio engine.
 */
#pragma once

#include "loop/Loop.hpp"
#include "loop/StringSets.hpp"

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace lumi::loop
{

/// The names of the twelve root notes as they appear in the file (set by Claude:
/// with # or b, the way players usually write them).
[[nodiscard]] const QStringList& rootNoteNames();
/// "C#", "Db", "c#" → 1; unknown = nothing.
[[nodiscard]] std::optional<int> rootNoteFromName(const QString& name);

/// Origin of a chord (S-T4 a): from a source or computed by a rule — the window shows
/// computed ones with a hint.
inline constexpr const char* kOriginComputed = "computed";

/// A chord diagram or a voicing.
struct Chord
{
    QString name;          ///< the ref: `guitar/c_major_1`, `user:mein_c` or the path; not stored in the file
    QString title;         ///< as shown in the program: "C major"
    int rootNote = 0;      ///< 0 = C … 11 = B
    QString kind;           ///< `major`, `minor`, `7`, … — as the source calls it
    QString origin;      ///< empty = from a source or drawn by the user; `computed` (S-T4 a)
    QString description;  ///< one sentence, may be missing

    // --- Chord diagram (S-T3 a): `empty` not empty
    /// The tuning it applies to: the tones of the open strings as in
    /// `StringSet::empty` (on the guitar starting from the low E string).
    std::vector<int> emptyStrings;
    /// Per string (like `empty`): −1 not played, 0 open, otherwise the fret (counted from the capo).
    std::vector<int> frets;
    /// The finger per string: 0 none, 1 index finger … 4 little finger.
    std::vector<int> finger;
    /// The frets at which one finger covers several strings (barre), ascending.
    std::vector<int> barre;

    // --- Voicing (S-T6 a): `empty` empty
    /// The tones as semitones above the lowest one, ascending, the first is 0:
    /// `[0, 4, 7]` (root position), `[0, 3, 8]` (first inversion of C major on E).
    std::vector<int> intervals;

    [[nodiscard]] bool isChordDiagram() const { return !emptyStrings.empty(); }

    [[nodiscard]] bool operator==(const Chord&) const = default;
};

inline constexpr int kChordVersion = 1;
inline constexpr const char* kChordFileExtension = ".lvchord";
/// The maximum number of tones in a voicing (set by Claude: two hands).
inline constexpr int kVoicingTonesMax = 10;
/// How far a voicing reaches above its lowest tone (set by Claude: four octaves).
inline constexpr int kVoicingExtentMax = 48;

/// Clamps values to their limits: at most `kStringsMax` strings, frets −1 … `kFretsMax`,
/// fingers 0 … 4, `finger` as long as `empty`; a voicing ascending without duplicate
/// tones, starting with 0, in 0 … `kVoicingExtentMax`, at most `kVoicingTonesMax`.
void sanitizeChord(Chord& chord);

/// As JSON (format `lumiviz-chord`, version 1): `title`, `root`, `type`,
/// `origin` (only if set), `description`; a chord diagram under `strings`
/// (`open`, `frets`, `fingers`, `barres`), a voicing as `voicing`.
[[nodiscard]] QJsonObject asJson(const Chord& chord);
/// From JSON; `tooNew` = a version from tomorrow (then false). A chord without a
/// played string or without tones is not valid. `name` stays.
bool fromJson(const QJsonObject& root, Chord& chord, bool* tooNew = nullptr);
bool loadChord(const QString& filePath, Chord& chord, bool* tooNew = nullptr);
bool saveChord(const QString& filePath, const Chord& chord);

// --- Collection (S167, AK1 a) --------------------------------------------------

inline constexpr int kChordCollectionVersion = 1;
inline constexpr const char* kChordCollectionExtension = ".lvchords";

/// Many chords of one tuning in one file (format `lumiviz-chord-collection`,
/// version 1): `description`, the tuning `open` (missing for voicings) and under
/// `chords`, per chord, `name` and the object of a `.lvchord`. Reason: Windows checks
/// every file when it is first opened — 6373 single ones took 25.6 s, six collections 34 ms.
struct ChordCollection
{
    QString name;          ///< the file name without extension: `guitar`
    QString description;
    std::vector<int> emptyStrings;  ///< the tuning of all chord diagrams; empty = voicings only
    std::vector<Chord> chords;  ///< referred to as `<name>/<chord>`, in the order of the file
};

/// Read a whole collection. A chord is dropped if its name cannot be referred to, if it is not valid,
/// is a duplicate or does not match the tuning of the collection; `name` from the file name.
bool loadChordCollection(const QString& filePath, ChordCollection& collection, bool* tooNew = nullptr);

// --- Store -------------------------------------------------------------------

/// `asset/loop/chords` — next to the exe or in the project folder. Empty = not there.
[[nodiscard]] QString bundledChordFolder();
/// All bundled chords, by title. Each collection is read on first use and remembered
/// (safe from several threads).
[[nodiscard]] std::vector<Chord> bundledChords();
/// The bundled chords that fit `strings` (`fitsWith`), by title —
/// reads only the collections of this tuning (for voicings only `voicings`).
[[nodiscard]] std::vector<Chord> bundledChords(const StringSet& strings);
/// The folder of the user's own chords in the user folder (`chords`).
[[nodiscard]] QString ownChordFolder();
void setOwnChordFolderForTests(const QString& folder);
/// The file of one of the user's own chords by name (`ownName`); empty = not a valid name.
[[nodiscard]] QString ownChordFile(const QString& name);
/// The user's own chords as `user:<name>`, by title; read again every time.
[[nodiscard]] std::vector<Chord> ownChords();
/// Get a chord by its ref: bundled, `user:<name>` or path.
bool getChord(const QString& ref, Chord& chord);
/// A free name for one of the user's own chords, from the title (`ownName`; `chord` without
/// a usable title); if it is taken, `_2`, `_3`, … like *Keep both*.
[[nodiscard]] QString freeChordName(const QString& title);
/// Delete one of the user's own chords (`user:<name>`). false = not a user chord or cannot be deleted.
bool deleteOwnChord(const QString& ref);

// --- Editing a chord diagram (stage 26e-3, S-T11 a N; rules set by Claude) ----------

/// Click on a fret: if the dot of the string is there, it goes away (the string then
/// does not play, ×); otherwise it is placed there (one per string, the finger is dropped).
void togglePoint(Chord& chord, int stringIndex, int fret);
/// Click above the nut: ○ open ↔ × not played (a dot on the string goes away).
void toggleOpenString(Chord& chord, int stringIndex);
/// The finger at the dot of a string (0 = none, 1 … 4); only on a fretted fret.
void setFinger(Chord& chord, int stringIndex, int finger);
/// A barre across the strings `from` … `to` at the fret `fret`: every string in between
/// that is fretted lower, open or not played then lies on `fret`; the finger of the
/// barre (that of the first string, otherwise 1) applies to all on `fret`.
void setBarre(Chord& chord, int from, int to, int fret);

// --- What fits an instrument, and the notes -----------------------------------

/// Does the chord diagram fit the strings (the same tones of the open strings)? Since 34k-8f
/// also: every fretted fret lies within the limit of the instrument above the capo
/// (`highestFret`; 24 without a limit of the instrument — then the capo does not count).
/// A voicing fits every instrument without strings (S-T6 a).
[[nodiscard]] bool fitsWith(const Chord& chord, const StringSet& strings);
/// The chords from `all` that fit the strings, in their order.
[[nodiscard]] std::vector<Chord> fittingChords(const std::vector<Chord>& all, const StringSet& strings);

/// One tone of a chord: the pitch and (for a chord diagram) the string.
struct ChordTone
{
    int pitch = 60;
    int stringIndex = -1;

    [[nodiscard]] bool operator==(const ChordTone&) const = default;
};

/// The tones of a chord diagram on these strings, moved by `shift` frets along the
/// fretboard: every played fret moves with it, an open string is fretted at `shift`;
/// with the capo of the strings. Lowest string first.
/// Nothing if it does not fit or a fret would lie outside 0 … `kFretsMax`.
[[nodiscard]] std::optional<std::vector<ChordTone>> tonesOfChordDiagram(const Chord& chord, const StringSet& strings,
                                                                      int shift = 0);
/// The tones of a voicing with the lowest one at `lowest`; nothing if one would lie
/// outside `kPitchMin` … `kPitchMax`.
[[nodiscard]] std::optional<std::vector<ChordTone>> tonesOfVoicing(const Chord& chord, int lowest);

/// The notes for a pattern: all at the step `step`, `length` steps long, volume 1;
/// a chord diagram sets the string of each note (S-M2 a), a voicing sets none.
/// `reference` is the lowest tone for a voicing, the shift in frets for a chord
/// diagram. Empty if the chord cannot be placed this way.
[[nodiscard]] std::vector<Note> chordNotes(const Chord& chord, const StringSet& strings, int step, int length,
                                            int reference);

/// The chord diagram moved by `shift` frets along the fretboard (S-T8 a F):
/// every played fret moves with it, an open string is fretted at `shift`, the
/// barres move with it; fingers stay. Nothing if it is not a chord diagram or a
/// fret would lie outside 0 … `kFretsMax`.
[[nodiscard]] std::optional<Chord> shiftedChordDiagram(const Chord& chord, int shift);

// --- Types and names (stage 26e, S-T11 a L) --------------------------------------

/// A type: the name as in the presets (chords-db) and the degrees in semitones above
/// the root note (textbook knowledge; the ninth as 14, the eleventh as 17, the
/// thirteenth as 21).
struct ChordKind
{
    QString name;
    std::vector<int> degrees;
};
/// The file of the types under `asset/loop/chords` (S-T13 a): the program and
/// `make_chords.py` both read from it.
inline constexpr const char* kChordKindsFile = "types.json";
inline constexpr const char* kChordKindsFormat = "lumiviz-chord-types";
/// The types from a file (format `lumiviz-chord-types`, version 1: `types` with
/// `name` and `steps`). Not valid: a foreign format, a different version, a name that
/// is a duplicate or empty, steps not ascending from 0 or wider than
/// `kVoicingExtentMax`, no type at all.
bool loadChordKinds(const QString& filePath, std::vector<ChordKind>& kinds);
/// The types the program detects, from `types.json` of the bundled chords — all types
/// of the presets except `old` and `7sg` (no common meaning in chords-db). The order is
/// the priority in detection: the simple ones first (set by Claude). Read once; empty if
/// the file is missing — then `detectChord` detects nothing.
[[nodiscard]] const std::vector<ChordKind>& chordKinds();

/// A detected name: root note, type and — for a slash chord — the tone in the bass.
struct ChordName
{
    int rootNote = 0;
    QString kind;    ///< `major`, `minor`, `7`, … (without the bass)
    int bass = -1;  ///< −1 = the root note is at the bottom; otherwise 0 … 11 (slash chord)

    [[nodiscard]] bool operator==(const ChordName&) const = default;
};
/// What do these tones sound like? (S-T11 a L; rule set by Claude, counting the way players do):
/// the pitch classes must form exactly one type on one of their tones — or that type without
/// its fifth if it has four tones or more. If the root note is not at the bottom, only major or
/// minor with the bass as a slash counts (as in the presets: `C/E`, `Am/G`).
/// Priority: complete with the root note in the bass, then the slash (C-E-A is Am/C,
/// not C6 without its fifth), then without the fifth; at each step the order of
/// `chordKinds`. Nothing with fewer than three pitch classes or without a match.
[[nodiscard]] std::optional<ChordName> detectChord(const std::vector<int>& pitches);
/// The pitch classes (0 … 11) of a chord diagram that do not belong to its type
/// (S-T12 b: the window shows them as *unusual*); the bass of a slash chord belongs
/// to it. Nothing if the type is unknown (`old`, `7sg`) or it is not a chord diagram;
/// empty if everything fits.
[[nodiscard]] std::optional<std::vector<int>> foreignPitchClasses(const Chord& chord);
/// The position as the gallery calls it — a chord diagram (S-T8 a D): `open` if an open
/// string sounds, otherwise `fr <n>` with the lowest fretted fret; a voicing
/// (S-T14 a D): `root`, `1st inv.`, `2nd inv.`, `3rd inv.`, `open`, `drop 2` — from the
/// description of the presets, otherwise computed from the lowest tone and the extent.
[[nodiscard]] QString placementText(const Chord& chord);
/// Which tone of the type is at the bottom of a voicing (the file only gives the distances
/// above the lowest one): the pitch class 0 … 11 with which the classes form the type; without
/// a known type the root note. Nothing for a chord diagram.
[[nodiscard]] std::optional<int> lowestPitchClass(const Chord& voicing);
/// Where the lowest tone of a voicing is placed at first (S-T14 a F): its pitch class from
/// `octaveStart` up (48 = C3; a bass 36 = C2).
[[nodiscard]] int defaultLowest(const Chord& voicing, int octaveStart);
/// The symbol below the small image: the title, for a voicing in inversion with the bass
/// (`C/E`, S-T14 a D).
[[nodiscard]] QString gallerySymbol(const Chord& chord);
/// H (S-T14 a): set or remove a tone of a voicing in the dialog — `lowest` is the lowest
/// tone and follows when the lowest one changes. The last tone does not stay: without
/// tones the voicing is empty (`intervals` empty).
void toggleVoicingTone(Chord& voicing, int& lowest, int pitch);

// --- Audition (stage 26e, S-T9 a, S-T10 a) ----------------------------------------

/// How the window *Chords* auditions.
enum class ChordPlayingStyle : int
{
    Down = 0,        ///< ↓ *Down* — the default
    Up = 1,       ///< ↑ *Up*
    DownUp = 2,     ///< ↓↑ *Down-up*: down, half a beat later up
    Together = 3,  ///< = *Together*: Spread 0
};
/// The notes for the audition: the chord diagram on these strings (with capo), every note
/// on its string; Down and Up with the spread of `strum`, Together at once.
/// Sounds for two beats (set by Claude); with *Down-up*, Up comes half a beat
/// after Down (`stepsPerBeat / 2`, at least one step).
/// Empty if the chord diagram cannot be fretted this way. A voicing (S-T14 a G) sounds
/// with its lowest tone at `lowest`, all tones at once, without strings and stroke —
/// `strings`, `strum` and `art` do not apply then.
[[nodiscard]] Pattern chordForListening(const Chord& placement, const StringSet& strings, const Strum& strum,
                                       ChordPlayingStyle kind, int stepsPerBeat, int lowest = 48);

/// The type as it appears in the file: `major`, `7`, for a slash `/E` or `m/E`.
[[nodiscard]] QString chordKindText(const ChordName& name);
/// The chord symbol as a title: `C`, `Cm`, `C7`, `C/E`, `Am/G`.
[[nodiscard]] QString chordSymbol(const ChordName& name);

}  // namespace lumi::loop
