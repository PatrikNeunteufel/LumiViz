/**
 ****************************************************************************************
 * @file   FileDrag.hpp
 * @brief  Dragging files: preset extensions and file URLs in the drag (S84)
 *
 * @details
 * Dragged files travel as **file URLs** (`text/uri-list`) — the same form that
 * Windows Explorer and other programs supply. That is why the chain tree
 * accepts a preset from the Effect Browser just like one from
 * Explorer, and a future target (timeline) needs no format of its own.
 *
 * SSOT for the extensions that count as a preset (chain tree). Audio extensions
 * come from the engine (`AudioFiles.hpp`).
 ****************************************************************************************
 */

#pragma once

#include <QFileInfo>
#include <QList>
#include <QMimeData>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace lumi::ui
{

/// Drag data for local files (the caller takes ownership). Empty = nullptr.
[[nodiscard]] inline QMimeData* fileMime(const QStringList& paths)
{
    if (paths.isEmpty()) return nullptr;
    QList<QUrl> urls;
    urls.reserve(paths.size());
    for (const QString& p : paths) urls.append(QUrl::fromLocalFile(p));
    auto* data = new QMimeData();
    data->setUrls(urls);
    return data;
}

/// Local files of a drag with one of the `extensions` (lower case, without dot), in
/// the order dragged. Anything else (folders, foreign extensions, remote URLs)
/// is skipped.
[[nodiscard]] inline QStringList filesWithExtension(const QMimeData* data,
                                                  const QStringList& extensions)
{
    QStringList paths;
    if (data == nullptr || !data->hasUrls()) return paths;
    for (const QUrl& url : data->urls())
    {
        if (!url.isLocalFile()) continue;
        const QFileInfo fi(url.toLocalFile());
        if (fi.isFile() && extensions.contains(fi.suffix(), Qt::CaseInsensitive))
            paths.append(fi.absoluteFilePath());
    }
    return paths;
}

/// Local preset files of a drag, in the order dragged (empty = none).
[[nodiscard]] inline QStringList presetFiles(const QMimeData* data)
{
    return filesWithExtension(data, {QStringLiteral("avs"), QStringLiteral("milk"),
                                   QStringLiteral("lvfx"), QStringLiteral("lvfx2")});
}

/// Additional format of a drag from the playlist (S84): the dragged rows as
/// "1,4,7". Alongside the file URLs, so that duplicates in the playlist stay
/// unique — `indexOf(filePath)` would always find only the first one.
inline constexpr const char* kPlaylistRowsMime = "application/x-lumiviz-playlist-rows";

/// Playlist rows of a drag (empty = not a playlist drag).
[[nodiscard]] inline QList<int> playlistRows(const QMimeData* data)
{
    QList<int> rows;
    const QString mime = QString::fromUtf8(kPlaylistRowsMime);
    if (data == nullptr || !data->hasFormat(mime)) return rows;
    for (const QByteArray& part : data->data(mime).split(','))
    {
        bool ok = false;
        const int z = part.toInt(&ok);
        if (ok && z >= 0) rows.append(z);
    }
    return rows;
}

}  // namespace lumi::ui
