/**
 ****************************************************************************************
 * @file   AudioFiles.hpp
 * @brief  Audio files in the interface: extensions, icons, "play" (S84)
 *
 * @details
 * Shared core for Audio Browser, playlist, player panel and
 * visualization — one truth for three questions:
 *
 * - **What is playable?** The extensions of the engine (`IAudioEngine::
 *   supportedExtensions`, with BASS including loaded plugins); without an engine a
 *   small default.
 * - **What does it look like?** One icon per format family
 *   (`asset/img/logo/icons/audio_*.svg`).
 * - **What does "play" mean?** If the file is already in the playlist, jump to
 *   this entry; otherwise it is appended and played. A drag
 *   from the playlist carries its rows along (`kPlaylistRowsMime`) —
 *   then exactly this row applies, even with duplicates.
 ****************************************************************************************
 */

#pragma once

#include "UI/widgets/FileDrag.hpp"
#include "UI/widgets/PresetTypeIcons.hpp"  // presetIconDir()
#include "audio/IAudioEngine.hpp"
#include "audio/IAudioPlayer.hpp"
#include "audio/IPlaylist.hpp"
#include "services/ServiceContainer.hpp"

#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QHash>
#include <QIcon>
#include <QMimeData>
#include <QString>
#include <QStringList>

namespace lumi::ui
{

/// Playable extensions (lower case, without dot): from the engine, otherwise the default.
[[nodiscard]] inline QStringList audioExtensions(ServiceContainer& services)
{
    if (auto* engine = services.tryResolve<IAudioEngine>())
    {
        const QStringList e = engine->supportedExtensions();
        if (!e.isEmpty()) return e;
    }
    return {QStringLiteral("mp3"), QStringLiteral("wav"), QStringLiteral("ogg"),
            QStringLiteral("aiff"), QStringLiteral("flac"), QStringLiteral("m4a")};
}

/// Local audio files of a drag, in the order dragged.
[[nodiscard]] inline QStringList audioFiles(const QMimeData* data, ServiceContainer& services)
{
    return filesWithExtension(data, audioExtensions(services));
}

/// Format family of an extension = name of the icon without "audio_" (empty = general).
[[nodiscard]] inline QString audioFamily(const QString& suffix)
{
    static const QHash<QString, QString> kFamily = {
        {QStringLiteral("mp3"), QStringLiteral("mp3")},
        {QStringLiteral("mp2"), QStringLiteral("mp3")},
        {QStringLiteral("mp1"), QStringLiteral("mp3")},
        {QStringLiteral("wav"), QStringLiteral("wav")},
        {QStringLiteral("aiff"), QStringLiteral("wav")},
        {QStringLiteral("aif"), QStringLiteral("wav")},
        {QStringLiteral("flac"), QStringLiteral("flac")},
        {QStringLiteral("ape"), QStringLiteral("flac")},
        {QStringLiteral("wv"), QStringLiteral("flac")},
        {QStringLiteral("tta"), QStringLiteral("flac")},
        {QStringLiteral("ogg"), QStringLiteral("ogg")},
        {QStringLiteral("oga"), QStringLiteral("ogg")},
        {QStringLiteral("opus"), QStringLiteral("ogg")},
        {QStringLiteral("m4a"), QStringLiteral("m4a")},
        {QStringLiteral("aac"), QStringLiteral("m4a")},
        {QStringLiteral("mp4"), QStringLiteral("m4a")},
        {QStringLiteral("alac"), QStringLiteral("m4a")},
    };
    return kFamily.value(suffix.toLower());
}

/// Icon per format family (null icon if the icon directory is missing).
[[nodiscard]] inline QIcon audioTypeIcon(const QString& suffix)
{
    static QHash<QString, QIcon> cache;
    const QString family = audioFamily(suffix);
    auto it = cache.find(family);
    if (it == cache.end())
    {
        const QString dir = presetIconDir();
        const QString file = family.isEmpty() ? QStringLiteral("/audio.svg")
                                                : QStringLiteral("/audio_%1.svg").arg(family);
        it = cache.insert(family, dir.isEmpty() ? QIcon() : QIcon(dir + file));
    }
    return *it;
}

/**
 * @brief Play files: jump to existing entries, append missing ones
 * @return true = the first title is playing
 *
 * The FIRST file is played; the others only end up in the playlist.
 */
inline bool playFiles(ServiceContainer& services, const QStringList& files)
{
    auto* playlist = services.tryResolve<IPlaylist>();
    auto* player = services.tryResolve<IAudioPlayer>();
    if (playlist == nullptr || player == nullptr) return false;
    int first = -1;
    for (const QString& file : files)
    {
        int index = playlist->indexOf(file);
        if (index < 0) index = playlist->addTrack(file);
        if (first < 0) first = index;
    }
    return first >= 0 && player->playIndex(first);
}

/// Does the drag carry anything playable (playlist rows or audio files)?
[[nodiscard]] inline bool hasPlayable(const QMimeData* data, ServiceContainer& services)
{
    return !playlistRows(data).isEmpty() || !audioFiles(data, services).isEmpty();
}

/// Drop on player/visualization: jump to the playlist row, otherwise play the
/// files (see playFiles). true = something was started.
inline bool playDrop(const QMimeData* data, ServiceContainer& services)
{
    const QList<int> rows = playlistRows(data);
    if (!rows.isEmpty())
    {
        auto* player = services.tryResolve<IAudioPlayer>();
        return player != nullptr && player->playIndex(rows.first());
    }
    return playFiles(services, audioFiles(data, services));
}

/// dragEnter/dragMove of a playback target (player, visualization): accept
/// if something playable arrives — always as a COPY, so that a dragged
/// playlist entry does not disappear on release.
inline void acceptPlayable(QDragMoveEvent* event, ServiceContainer& services)
{
    if (hasPlayable(event->mimeData(), services) &&
        event->possibleActions().testFlag(Qt::CopyAction))
    {
        event->setDropAction(Qt::CopyAction);
        event->accept();
    }
    else
    {
        event->ignore();
    }
}

/// dropEvent of a playback target: play or jump to the entry.
inline void dropPlayable(QDropEvent* event, ServiceContainer& services)
{
    if (!playDrop(event->mimeData(), services))
    {
        event->ignore();
        return;
    }
    event->setDropAction(Qt::CopyAction);
    event->accept();
}

}  // namespace lumi::ui
