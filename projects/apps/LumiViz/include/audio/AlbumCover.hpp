/**
 ****************************************************************************************
 * @file   AlbumCover.hpp
 * @brief  Find the album cover of an audio file (S84, requested by Patrik)
 *
 * @details
 * Order (decision S84): **embedded cover** → **cover file in the
 * folder** → nothing (the caller then uses its own icon).
 *
 * Embedded covers are read without a third-party library:
 * - **ID3v2.2/2.3/2.4** (MP3 among others): frames `PIC`/`APIC`, including
 *   unsynchronisation and extended header;
 * - **FLAC**: metadata block 6 (`PICTURE`), also behind an ID3 header;
 * - **MP4/M4A**: `moov/udta/meta/ilst/covr/data`.
 * With several pictures the front cover (picture type 3) wins, otherwise the first one.
 * Not yet: Ogg/Opus (`METADATA_BLOCK_PICTURE` in the comment), WMA.
 *
 * Cover files in the folder: `cover`, `folder`, `front`, `albumart*` with
 * `.jpg/.jpeg/.png` (case-insensitive).
 *
 * `CoverLoader` loads thumbnails for a whole list in a thread of its
 * own — a music folder with hundreds of titles must not block the user
 * interface. No GL, no widgets: fully unit-testable.
 ****************************************************************************************
 */

#pragma once

#include <QByteArray>
#include <QImage>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThread>

#include <atomic>

namespace lumi::audio
{

/// Raw data (JPEG/PNG …) of the embedded cover, empty = none found.
[[nodiscard]] QByteArray embeddedCover(const QString& filePath);

/// Cover file in the folder (absolute path), empty = none.
[[nodiscard]] QString folderCover(const QString& folder);

/**
 * Thumbnail of an audio file: embedded, otherwise the folder cover; scaled down to
 * `edge` × `edge` (aspect ratio is kept). Null = none.
 * Runs in any thread (QImage only, no pixmap).
 */
[[nodiscard]] QImage coverPreview(const QString& filePath, int edge);

/**
 * Loads thumbnails in its own thread. `load()` cancels a running
 * job (folder change); results carry the job number so that the
 * receiver discards stale ones. The destructor waits for the thread.
 */
class CoverLoader : public QObject
{
    Q_OBJECT

public:
    explicit CoverLoader(QObject* parent = nullptr);
    ~CoverLoader() override;

    CoverLoader(const CoverLoader&) = delete;
    CoverLoader& operator=(const CoverLoader&) = delete;

    /// New job; returns its number.
    int load(const QStringList& paths, int edge);

Q_SIGNALS:
    /// A cover was found (only for files WITH a cover; queued into the GUI thread).
    void loaded(int job, const QString& filePath, const QImage& image);
    /// Job finished or cancelled.
    void done(int job);

private:
    QThread m_thread;
    std::atomic<int> m_job{0};
    QObject* m_worker = nullptr;  ///< lives in the thread, executes the jobs
};

}  // namespace lumi::audio
