/**
 * @file SearchFolders.hpp
 * @brief The list of search folders for images and textures of imported presets
 *        (requested by Patrik S116)
 *
 * AVS presets name their images (Texer, Texer II, Picture) and videos only by
 * file name, and so do MilkDrop presets with their textures and sprites. The search starts
 * at the preset and in the folders above it — as before. What is not
 * there is searched in the folders of this list, in their order. This way
 * a preset from a small selection finds the images of a large collection
 * in another place.
 *
 * Stored in the settings under `import/searchDirs` (a list). The
 * single folder from earlier (`import/imageSearchDir`, S53) counts as the first
 * entry as long as the list has never been written.
 *
 * Header-only, QtCore only — the standalone programs (MilkdropStandalone) also
 * include it via `MilkdropTextureResolve.hpp`.
 */
#pragma once

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QString>
#include <QStringList>

namespace lumi::core::searchfolders
{

inline constexpr const char* kKey = "import/searchDirs";
/// The single folder used up to S116.
inline constexpr const char* kOldKey = "import/imageSearchDir";

/// Without empty ones and without duplicates (case-insensitive, like Windows), uniform separators.
[[nodiscard]] inline QStringList cleaned(const QStringList& folder)
{
    QStringList clean;
    for (const QString& raw : folder)
    {
        const QString single = QDir::cleanPath(QDir::fromNativeSeparators(raw.trimmed()));
        if (raw.trimmed().isEmpty() || clean.contains(single, Qt::CaseInsensitive)) continue;
        clean << single;
    }
    return clean;
}

/// The search folders in their order. Folders that currently do not exist
/// (a drive is not connected) are included.
[[nodiscard]] inline QStringList list()
{
    const QSettings settings;
    if (settings.contains(QLatin1String(kKey)))
        return cleaned(settings.value(QLatin1String(kKey)).toStringList());
    // never written yet: the single folder from earlier
    return cleaned({settings.value(QLatin1String(kOldKey)).toString()});
}

/// Set the list (even an empty one: the old folder then no longer applies).
inline void setList(const QStringList& folder)
{
    QSettings settings;
    settings.setValue(QLatin1String(kKey), cleaned(folder));
    settings.remove(QLatin1String(kOldKey));
}

/// Find a file in the search folders: `name` as given (also with a
/// subfolder) or only its file name, directly in each folder. Empty = in
/// none.
[[nodiscard]] inline QString findFile(const QString& name, const QStringList& folder)
{
    if (name.isEmpty()) return {};
    const QString nameOnly = QFileInfo(name).fileName();
    for (const QString& single : folder)
    {
        const QDir dir(single);
        for (const QString& candidate : {dir.filePath(name), dir.filePath(nameOnly)})
            if (QFileInfo(candidate).isFile()) return candidate;
    }
    return {};
}
[[nodiscard]] inline QString findFile(const QString& name)
{
    return findFile(name, list());
}

}  // namespace lumi::core::searchfolders
