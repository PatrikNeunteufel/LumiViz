/**
 * @file DrumKit.hpp
 * @brief Loop: kits as a unit of their own — roles, the `.lvkit` file, the
 *        kit change (docs/audio/Loop_Konzept.md §4l, decisions K1 a to K9 a,
 *        Patrik S123; stage 21a)
 *
 * A kit names a sound with volume and pan per **role** (K3 a). A drum track
 * carries its role (`Lane::role`, K1 a); a kit change gives every track the sound
 * of its role from the new kit and leaves the steps alone.
 *
 * - **Roles** (K5 a): kick, snare, clap, rim, hat, open hat, ride, crash, tom,
 *   perc, fx — each possible several times, numbered. As text: tom and perc always
 *   with a number ("tom 1"), the others only from the second one ("crash 2").
 * - **Kit change** (K2 a, K5 a): same role with the same number; if the number is
 *   missing in the kit, the highest existing one of the same kind; if the kind is
 *   missing, the track keeps its sound. Roles of the kit without a track are not created.
 * - **Store** (K3 a): bundled under `asset/loop/kits`, referred to by file name
 *   (`808`); the user's own ones in the user folder under `kits`, as `user:<name>`;
 *   otherwise the path of a file.
 */
#pragma once

#include "loop/Loop.hpp"

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace lumi::loop
{

// --- Roles -------------------------------------------------------------------

/// The kinds of roles, in the order in which they are offered.
[[nodiscard]] const QStringList& roleKinds();

/// A role: its kind and its number (from 1).
struct Role
{
    QString kind;
    int number = 1;

    [[nodiscard]] bool operator==(const Role&) const = default;
};

/// "tom 2" → {tom, 2}; "Open Hat" → {open hat, 1}; "tom" → {tom, 1}. Empty if
/// the kind is not a known one or the number is not a counter from 1.
[[nodiscard]] std::optional<Role> readRole(const QString& text);
/// The role as text: tom and perc always with a number, the others from the second one.
[[nodiscard]] QString roleText(const Role& role);

/// The kind of the role a track probably plays — from its instrument, its
/// sound, otherwise its name (K1 a). Empty = cannot be guessed.
[[nodiscard]] QString guessRoleKind(const Track& lane);
/// Gives every drum track without a role a guessed one and continues the numbering per
/// kind without using taken numbers twice; toms from low to high if the name says so
/// (low, floor before high). Tracks with a role stay as they are.
void guessRoles(Pattern& pattern);

// --- The kit -----------------------------------------------------------------

/// A sound of the kit for a role — the fields as on a drum track.
struct KitSound
{
    QString role;                ///< as text (`roleText`)
    QString sound;                ///< `kit:`, `lib:`, `user:` or a path; stays stored next to an instrument
    QString instrument;           ///< empty = it plays `sound`
    int height = 36;               ///< note of the instrument (C2, the way the drums are built)
    int durationMs = kTrackDurationMs;   ///< Length of the instrument
    double loudness = 1.0;            ///< 0…1
    double pan = 0.0;             ///< -1…1
    /// Since version 2 (stage 34h-5, TM2 a): the articulation of the instrument (`Lane::coreTracks`) — the role *rim*
    /// is the snare with `stroke` 4. In the file `coreTracks`, always written next to `instrument`.
    std::vector<CoreLaneValue> coreTracks;

    [[nodiscard]] bool operator==(const KitSound&) const = default;
};

struct DrumKit
{
    QString name;         ///< the ref: `808`, `user:mein_trap` or the path; not stored in the file
    QString title;
    QString description;
    std::vector<KitSound> sounds;

    /// The sound for a role by the rules of the kit change: same number,
    /// otherwise the highest of the same kind; nullptr = the kind is missing.
    [[nodiscard]] const KitSound* findFor(const Role& role) const;

    [[nodiscard]] bool operator==(const DrumKit&) const = default;
};

inline constexpr int kKitFormatVersion = 2;  // since stage 34h-5 (TM2 a): `coreTracks` per role with an instrument
inline constexpr const char* kKitFileExtension = ".lvkit";

/// As JSON; a path under `baseFolder` is relative (as in the `.lvloop`).
[[nodiscard]] QJsonObject asJson(const DrumKit& kit, const QString& baseFolder = {});
/// From JSON; unknown roles and duplicates are dropped. `tooNew` = a version
/// from tomorrow (then false).
bool fromJson(const QJsonObject& root, DrumKit& kit, const QString& baseFolder = {}, bool* tooNew = nullptr);
bool loadKit(const QString& filePath, DrumKit& kit, bool* tooNew = nullptr);
bool saveKit(const QString& filePath, const DrumKit& kit);

// --- Store -------------------------------------------------------------------

/// `asset/loop/kits` — next to the exe or in the project folder. Empty = not there.
[[nodiscard]] QString bundledKitFolder();
/// The bundled kits, by title; read once.
[[nodiscard]] const std::vector<DrumKit>& bundledKits();
/// The folder of the user kits in the user folder (`kits`).
[[nodiscard]] QString ownKitFolder();
void setOwnKitFolderForTests(const QString& folder);
/// The file of a user kit by name (`ownName`); empty = not a valid name.
[[nodiscard]] QString ownKitFile(const QString& name);
/// The user kits as `user:<name>`, by title; read again every time.
[[nodiscard]] std::vector<DrumKit> ownKits();
/// Title and description as shown: a bundled kit in the language of the interface.
[[nodiscard]] QString shownTitle(const DrumKit& kit);
[[nodiscard]] QString shownDescription(const DrumKit& kit);
/// Get a kit by its ref: bundled, `user:<name>` or path.
bool fetchKit(const QString& soundRef, DrumKit& kit);

// --- Kit change --------------------------------------------------------------

struct KitChange
{
    int hit = 0;            ///< the number of tracks that got a sound from the kit
    QStringList withoutCounterpart;  ///< roles of the tracks that the kit does not have (they keep their sound)
    QStringList missing;          ///< roles of the kit without a track (for Add track, K2 a)
    QStringList created;         ///< roles for which a track was created (K10 a)
    QStringList removed;         ///< names of the empty tracks that were dropped (K10 a)
};

/// The two check boxes in the menu of the button Kit (decision K10 a, S124).
struct KitOptions
{
    /// "Add all roles of the kit": roles of the kit without a track become tracks.
    bool allRoles = false;
    /// "Remove empty tracks the kit doesn't have": a track whose role the kit does
    /// not have and that carries no set step is dropped.
    bool removeEmpty = false;
};

/// Apply the kit to a drum pattern: first guess the missing roles, then per track
/// sound, instrument, Note, Length, Volume and Pan from the kit; the steps
/// stay. Sets `pattern.kit`.
KitChange applyKit(Pattern& pattern, const DrumKit& kit);
/// Apply the kit to a drum pattern of the loop, with the check boxes from K10 a:
/// first like `applyKit(Pattern&, …)`, then (if requested) empty tracks with a role
/// the kit does not have go — tracks without a role always stay — and for every
/// missing role a track with empty steps is added, at its place in the order of the
/// kit (before the first track whose role comes later in the kit; tracks the kit
/// does not know stay behind it). The fields of the new track come from the kit
/// (`trackFromKitSound`). Without the pattern: empty.
KitChange applyKit(Loop& loop, const QString& pattern, const DrumKit& kit, const KitOptions& options);
/// A new track for a sound of the kit: name from the role ("Open hat"),
/// role, sound, instrument with Note and Length, Volume and Pan.
[[nodiscard]] Track trackFromKitSound(const KitSound& sound);
/// "open hat" → "Open hat"; if taken in the pattern, then "Open hat (2)", …
[[nodiscard]] QString freeTrackName(const Pattern& pattern, const QString& role);

/// Does the pattern differ from the kit it refers to — "(changed)" (K4 a)? A track
/// without a role or with a role the kit does not have does not count.
[[nodiscard]] bool deviates(const Pattern& pattern, const DrumKit& kit);
/// A kit from the tracks of a pattern (Save as kit...): one sound per track with a
/// role; tracks without a role get a guessed one first.
[[nodiscard]] DrumKit kitFromPattern(const Pattern& pattern, const QString& title);

// --- Who refers to a kit (stage 21c, "Used by" in the window Kits) ----------

/// The number of recently opened loops the program remembers.
inline constexpr int kRecentLoopsMax = 10;
/// A loop has been loaded or saved: to the front of the list.
void rememberOpenedLoop(const QString& filePath);
/// The recently opened loops, most recent first, only those that still exist.
[[nodiscard]] QStringList recentlyOpenedLoops();
/// The bundled loops: every `.lvloop` under `asset/loop`, also in subfolders.
[[nodiscard]] QStringList bundledLoopFiles();
/// In tests: these files instead of the folder — the list from `asset/Asset.cmake`, so that
/// working files under `asset/loop` do not count (KF1 a, S167, like W1 a). Without a value
/// (`std::nullopt`) back to the folder.
void setBundledLoopsForTests(std::optional<QStringList> files);
/// Does a pattern of the loop refer to this kit (field `kit`, K4 a)?
[[nodiscard]] bool namesKit(const Loop& loop, const QString& soundRef);
/// The files among `files` whose loop refers to the kit — by file name without
/// extension, each one once, in the order of `files`.
[[nodiscard]] QStringList loopsWithKit(const QString& soundRef, const QStringList& files);

}  // namespace lumi::loop
