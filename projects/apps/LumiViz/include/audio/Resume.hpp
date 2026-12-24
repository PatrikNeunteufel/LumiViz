/**
 ****************************************************************************************
 * @file   Resume.hpp
 * @brief  "Resume playback": after a restart go on playing where the app was quit
 *
 * @details
 * Session 88 (requested by Patrik): if LumiViz is quit DURING playback, it goes on playing
 * at exactly that place at the next start — if the setting is on
 * (`player/resumePlayback`, default off; switch in Settings → Audio and in the
 * player panel).
 *
 * - Recorded on an orderly quit (`aboutToQuit`): file, index in
 *   the playlist, playback position and whether it was playing. Quit while paused or
 *   stopped = it stays silent at the next start.
 * - Resumed after the session playlist has been restored: the
 *   entry is played via the playlist (index, otherwise search for the
 *   file), otherwise the file is loaded directly; then the jump to the position.
 * - After a crash there is no status — then that of the last
 *   orderly quit applies.
 *
 * Deliberately free functions on `IAudioPlayer` (no new contract in the
 * interface): this way the procedure can be tested with a dummy player.
 ****************************************************************************************
 */

#pragma once

#include "audio/IAudioPlayer.hpp"
#include "audio/IPlaylist.hpp"

#include <QFileInfo>
#include <QSettings>
#include <QString>

namespace lumi::audio
{

/// What is recorded on quit.
struct ResumeStatus
{
    QString file;       ///< absolute path of the title, empty = none
    int index = -1;      ///< Index in the playlist on quit (-1 = without playlist)
    int positionMs = 0;  ///< Playback position
    bool wasRunning = false;   ///< it was playing (not paused, not stopped)
};

/// The setting "Resume playback" (QSettings, default off).
[[nodiscard]] inline bool resumeOn()
{
    return QSettings().value(QStringLiteral("player/resumePlayback"), false).toBool();
}

inline void setResume(bool an)
{
    QSettings().setValue(QStringLiteral("player/resumePlayback"), an);
}

/// Status of the player as it is to be recorded on quit.
[[nodiscard]] inline ResumeStatus statusAtQuit(const IAudioPlayer& player)
{
    ResumeStatus s;
    if (!player.hasTrack()) return s;
    s.file = player.currentTrack().filePath;
    s.index = player.playlistIndex();
    s.positionMs = player.positionMs();
    s.wasRunning = player.isPlaying();
    return s;
}

/// Write the status to the QSettings (always — also "was not running", so that an
/// earlier status does not remain).
inline void saveResume(const ResumeStatus& s)
{
    QSettings settings;
    settings.setValue(QStringLiteral("player/resumeFile"), s.file);
    settings.setValue(QStringLiteral("player/resumeIndex"), s.index);
    settings.setValue(QStringLiteral("player/resumePositionMs"), s.positionMs);
    settings.setValue(QStringLiteral("player/resumeWasPlaying"), s.wasRunning);
}

[[nodiscard]] inline ResumeStatus loadResume()
{
    const QSettings settings;
    ResumeStatus s;
    s.file = settings.value(QStringLiteral("player/resumeFile")).toString();
    s.index = settings.value(QStringLiteral("player/resumeIndex"), -1).toInt();
    s.positionMs = settings.value(QStringLiteral("player/resumePositionMs"), 0).toInt();
    s.wasRunning = settings.value(QStringLiteral("player/resumeWasPlaying"), false).toBool();
    return s;
}

/**
 * Resume playback according to `status`. Does NOT check the setting (the
 * caller does). false = nothing to resume (was not running, file is missing) or the
 * title could not be loaded.
 */
inline bool resumePlayback(IAudioPlayer& player, const ResumeStatus& status)
{
    if (!status.wasRunning || status.file.isEmpty() || !QFileInfo::exists(status.file)) return false;

    // Play via the playlist if the title is in it: at the remembered
    // index, otherwise wherever the file is now (the list may have
    // changed) — "Next" then goes on as usual.
    int index = -1;
    if (IPlaylist* list = player.playlist())
    {
        if (status.index >= 0 && status.index < list->count() &&
            list->filePathAt(status.index) == status.file)
        {
            index = status.index;
        }
        else
        {
            for (int i = 0; i < list->count(); ++i)
            {
                if (list->filePathAt(i) == status.file)
                {
                    index = i;
                    break;
                }
            }
        }
    }
    if (index >= 0)
    {
        if (!player.playIndex(index)) return false;
    }
    else
    {
        if (!player.load(status.file)) return false;
        player.play();
    }
    if (status.positionMs > 0) player.seek(status.positionMs);
    return true;
}

}  // namespace lumi::audio
