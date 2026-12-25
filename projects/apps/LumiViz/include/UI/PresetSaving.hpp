/**
 * @file PresetSaving.hpp
 * @brief Rules for "Save" versus "Save As" of an effect chain (S89)
 *
 * Decision Patrik S89 (3a): **Save** overwrites without a dialog only one of the
 * user's OWN `.lvfx`/`.lvfx2`. In all other cases it behaves like
 * **Save As**: new chain, imported `.avs`/`.milk`, a bundled
 * preset from the program or asset folder, and when the extension
 * would have to change (the chain gained or lost a host group —
 * chains with a host group are `.lvfx2`, flat ones `.lvfx`).
 *
 * Header-only and without a window, so that the rule runs in the unit test.
 */

#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QStringList>

namespace lumi::ui
{

/// Extension a chain gets when saved (with the dot).
[[nodiscard]] inline QString chainExtension(bool hasHostGroup)
{
    return hasHostGroup ? QStringLiteral(".lvfx2") : QStringLiteral(".lvfx");
}

/// Is `filePath` in (or below) one of the folders? Case-insensitive (Windows).
[[nodiscard]] inline bool liesIn(const QString& filePath, const QStringList& folder)
{
    const QString p = QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());
    for (const QString& o : folder)
    {
        if (o.isEmpty()) continue;
        const QString basis = QDir::cleanPath(QFileInfo(o).absoluteFilePath());
        if (p.startsWith(basis + QLatin1Char('/'), Qt::CaseInsensitive)) return true;
    }
    return false;
}

/**
 * Folders with bundled presets: the program folder and — in the working tree —
 * the `asset` folder (upward search as for the format icons). "Save" never
 * silently overwrites what is there.
 */
[[nodiscard]] inline QStringList bundledFolders()
{
    QStringList folder{QCoreApplication::applicationDirPath()};
    QDir dir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 12; ++i)
    {
        if (QFileInfo::exists(dir.filePath(QStringLiteral("asset/img/logo/icons/lumiviz.ico"))))
        {
            folder.append(dir.filePath(QStringLiteral("asset")));
            break;
        }
        if (!dir.cdUp()) break;
    }
    return folder;
}

/**
 * May "Save" write the chain to `runningPreset` without a dialog?
 *
 * @param runningPreset most recently loaded/saved file (empty = new chain)
 * @param hasHostGroup   the chain NOW contains a host group
 * @param protectedFolders      folders in which nothing is ever silently overwritten
 */
[[nodiscard]] inline bool silentlySavable(const QString& runningPreset, bool hasHostGroup,
                                           const QStringList& protectedFolders)
{
    if (runningPreset.isEmpty()) return false;
    const QFileInfo fi(runningPreset);
    // only the user's own chains — and only if the extension matches the chain
    if (QLatin1Char('.') + fi.suffix().toLower() != chainExtension(hasHostGroup)) return false;
    if (!fi.exists()) return false;  // gone or moved: better ask
    return !liesIn(runningPreset, protectedFolders);
}

}  // namespace lumi::ui
