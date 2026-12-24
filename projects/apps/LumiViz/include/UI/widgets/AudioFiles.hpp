/**
 ****************************************************************************************
 * @file   AudioDateien.hpp
 * @brief  Audiodateien in der Oberflaeche: Endungen, Icons, „abspielen" (S84)
 *
 * @details
 * Gemeinsamer Kern fuer Audio Browser, Playlist, Player-Panel und
 * Visualisierung — eine Wahrheit fuer drei Fragen:
 *
 * - **Was ist abspielbar?** Die Endungen der Engine (`IAudioEngine::
 *   supportedExtensions`, bei BASS inkl. geladener Plugins); ohne Engine eine
 *   kleine Vorgabe.
 * - **Wie sieht es aus?** Ein Icon je Formatfamilie
 *   (`asset/img/logo/icons/audio_*.svg`).
 * - **Was heisst „abspielen"?** Steht die Datei schon in der Playlist, wird zu
 *   diesem Eintrag gesprungen; sonst wird sie angehaengt und gespielt. Ein
 *   Drag aus der Playlist traegt seine Zeilen mit (`kPlaylistZeilenMime`) —
 *   dann gilt genau diese Zeile, auch bei Doppeln.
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

/// Abspielbare Endungen (klein, ohne Punkt): von der Engine, sonst die Vorgabe.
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

/// Lokale Audiodateien eines Drags, in gezogener Reihenfolge.
[[nodiscard]] inline QStringList audioFiles(const QMimeData* data, ServiceContainer& services)
{
    return filesWithExtension(data, audioExtensions(services));
}

/// Formatfamilie einer Endung = Name des Icons ohne „audio_" (leer = allgemein).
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

/// Icon je Formatfamilie (Null-Icon, wenn das Icon-Verzeichnis fehlt).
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
 * @brief Dateien abspielen: vorhandene Eintraege anspringen, fehlende anhaengen
 * @return true = der erste Titel laeuft
 *
 * Gespielt wird die ERSTE Datei; die uebrigen landen nur in der Playlist.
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

/// Traegt der Drag etwas Abspielbares (Playlist-Zeilen oder Audiodateien)?
[[nodiscard]] inline bool hasPlayable(const QMimeData* data, ServiceContainer& services)
{
    return !playlistRows(data).isEmpty() || !audioFiles(data, services).isEmpty();
}

/// Drop auf Player/Visualisierung: Playlist-Zeile anspringen, sonst Dateien
/// abspielen (s. spieleDateien). true = etwas wurde gestartet.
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

/// dragEnter/dragMove eines Abspiel-Ziels (Player, Visualisierung): annehmen,
/// wenn etwas Abspielbares kommt — immer als KOPIE, damit ein gezogener
/// Playlist-Eintrag beim Loslassen nicht verschwindet.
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

/// dropEvent eines Abspiel-Ziels: abspielen bzw. zum Eintrag springen.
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
