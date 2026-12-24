/**
 * @file ZipArchive.hpp
 * @brief Write and read a zip — the only place that knows miniz
 *        (docs/core-services/Datenablage_Konzept.md, stage A4; decisions
 *        Patrik S114: D5 a, E2 b)
 *
 * For the export and import of the user's own data (`.lvdata`). Deliberately small:
 * a list of entries in, a list out, everything in memory —
 * the file itself is read and written by Qt. So umlauts in the path do not
 * matter (miniz would open with `fopen`), and there is no half-written
 * file (`QSaveFile`).
 *
 * Limits, on purpose: the whole archive is in memory (`kZipMaxBytes`);
 * no folder entries, no password.
 */
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>

#include <vector>

namespace lumi::core
{

/// An archive larger than this is neither written nor read.
inline constexpr qint64 kZipMaxBytes = 512LL * 1024 * 1024;

struct ZipEntry
{
    /// Path in the archive, separated with `/` (`data/presets/visuals/eq/Neon.json`).
    QString name;
    QByteArray data;
    /// When the file was last changed; invalid = now. A zip
    /// keeps the time with a precision of two seconds.
    QDateTime changed;

    [[nodiscard]] bool operator==(const ZipEntry&) const = default;
};

/// The entries as a zip, compressed. Empty = error, `errorText` says which.
[[nodiscard]] QByteArray alsZip(const std::vector<ZipEntry>& entries, QString* errorText = nullptr);

/// Read a zip (also one written by another program).
/// Folder entries are dropped. false = not a readable zip; `entries`
/// then stays as it was.
bool fromZip(const QByteArray& zip, std::vector<ZipEntry>& entries, QString* errorText = nullptr);

/// `alsZip` to a file — completely or not at all.
bool writeZip(const QString& filePath, const std::vector<ZipEntry>& entries, QString* errorText = nullptr);
/// Read a file with `fromZip`.
bool readZip(const QString& filePath, std::vector<ZipEntry>& entries, QString* errorText = nullptr);

}  // namespace lumi::core
