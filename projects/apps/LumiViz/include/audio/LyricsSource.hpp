/**
 ****************************************************************************************
 * @file   LyricsSource.hpp
 * @brief  Find the lyrics for a title — local sources in a fixed order
 *
 * @details
 * Session 86, decision Patrik 2a: **synced before unsynced, close to the song before
 * far away.**
 *
 * | # | Source | counts as |
 * |---|--------|----------|
 * | 1 | embedded synced (ID3 SYLT; or embedded text WITH time marks) | synced |
 * | 2 | `<Song>.lrc` next to the song (with time marks) | synced |
 * | 3 | `<artist> - <title>.lrc` in the user folder (with time marks) | synced |
 * | 4 | embedded unsynced (ID3 USLT, Vorbis LYRICS …) | unsynced |
 * | 5 | `<Song>.txt` next to the song — or a `.lrc` there without time marks | unsynced |
 * | 6 | `<artist> - <title>.txt` in the user folder — or `.lrc` without time marks | unsynced |
 *
 * Synced is what CARRIES time marks — the extension does not decide
 * (`LyricsModel.hpp`). The online fetch (decision 3a, opt-in) comes behind it as the
 * seventh stage and stores its find via `saveLyrics()`
 * (decision 4a); a later tool for re-syncing uses the same
 * function.
 ****************************************************************************************
 */

#pragma once

#include "audio/AudioEvents.hpp"
#include "visualizers/multieffect/LyricsModel.hpp"

#include <QString>

namespace lumi::audio
{

/// User folder for lyrics: `<AppDataLocation>/lyrics`, on Windows
/// `%APPDATA%\LumiViz Project\LumiViz\lyrics` (not created here).
[[nodiscard]] QString lyricsFolder();

/// `Lyrics::source` for the interface: what LumiViz wrote ("LRCLIB, saved: …") in its language, file names as they are.
[[nodiscard]] QString shownLyricsSource(const std::string& source);

/// File name WITHOUT extension in the user folder: `<artist> - <title>`, only the title
/// if the artist is missing; characters not allowed in file names become `_`.
/// Empty if the title is missing.
[[nodiscard]] QString lyricsName(const TrackInfo& track);

/// Does `text` apply to this title? If the file carries a duration (`[length:]`),
/// it must match within ±2.5 s; without it (self-created, older file)
/// the text always applies.
[[nodiscard]] bool lyricsFit(const lumi::multieffect::lyrics::Lyrics& text,
                                 const TrackInfo& track);

/// Path WITHOUT extension under which a text for `track` is or will be stored in the
/// user folder: `<artist> - <title>` — or, if this name is occupied by
/// another version of the song, `<artist> - <title> [m-ss]`
/// with the duration of this title. Empty if no name can be formed.
[[nodiscard]] QString lyricsUserBase(const TrackInfo& track,
                                            const QString& userFolder = lyricsFolder());

/// Lyrics according to the order above; empty (`empty()`) if nothing was found.
/// `Lyrics::source` names the origin (English, for display).
[[nodiscard]] lumi::multieffect::lyrics::Lyrics findLyrics(
    const TrackInfo& track, const QString& userFolder = lyricsFolder());

/// Result of `assignLyrics`.
struct LyricsAssignment
{
    bool ok = false;  ///< false = nothing readable in the file, no name, write error
    QString target;     ///< the copy in the user folder (absolute path)
    /// What the search for the title delivers afterwards — that is what the node shows.
    lumi::multieffect::lyrics::Lyrics valid;
    /// The copy is there, but a source with priority wins (embedded
    /// text, file next to the song, an own `.lrc` in the user folder).
    bool covered = false;
};

/**
 * S88 ("Lyrics file…", decision Patrik: copy): assign an existing `.lrc`/
 * `.txt` to the title — it is copied UNCHANGED into the user folder,
 * under `<artist> - <title>` (`lyricsUserBase`), with `.lrc`
 * if it carries time marks, otherwise `.txt`. A file of the same name already
 * there is replaced; the one with the other extension is removed only if
 * LumiViz fetched it. The search order stays as it is — if another source
 * wins afterwards, `covered` reports that.
 */
[[nodiscard]] LyricsAssignment assignLyrics(const TrackInfo& track, const QString& sourcePath,
                                                const QString& userFolder = lyricsFolder());

/// Key of a title for stores in the user folder (memos, offset):
/// artist, title, album and duration in seconds, ignoring
/// case and whitespace. Two versions of a song have
/// different keys.
[[nodiscard]] QString lyricsKey(const TrackInfo& track);

/// S88 (decision Patrik a): offset in ms that applies only to `track`
/// (`offsets.json` in the user folder of the lyrics) — positive = text earlier,
/// like `[offset:]`. 0 = none. It acts in addition to the field of the node and
/// to the file, the same for every source (also embedded text); a
/// lyrics file is never rewritten for it.
[[nodiscard]] int lyricsTitleOffsetMs(const TrackInfo& track,
                                         const QString& userFolder = lyricsFolder());

/// Record the offset for `track`; 0 removes the entry. false = title without a
/// name or write error.
bool setLyricsTitleOffset(const TrackInfo& track, int ms,
                               const QString& userFolder = lyricsFolder());

/// Write lyrics as UTF-8 LRC to `filePath` (the folder is created).
bool saveLyrics(const lumi::multieffect::lyrics::Lyrics& text, const QString& filePath);

}  // namespace lumi::audio
