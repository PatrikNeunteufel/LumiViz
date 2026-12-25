/**
 ****************************************************************************************
 * @file   MilkdropTextureResolve.hpp
 * @brief  Shared file resolution for Milkdrop textures and sprite images
 *         (S43 — SSOT for the render loader AND the .lvfx embedding on saving)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * Search rule (S43): from the preset folder UPWARD (up to 4 levels), at each level
 * `textures/`, `sprites/` and the folder itself — the asset pack keeps images
 * in both folders, and presets also lie in subfolders. Users:
 * MilkdropVisualizer (runtime loader) and ChainSerializer (embedding on
 * saving, decision Patrik S43).
 ****************************************************************************************
 */

#pragma once

#include "core/SearchFolders.hpp"

#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QStringList>

namespace lumi::milkdrop {

/// Search folders: from the preset folder upward — and after that the search folders from the
/// settings (S116, core/SearchFolders.hpp), each with `textures/`, `sprites/`
/// and the folder itself. What lies next to the preset counts first. Without presetDir
/// those from the settings remain.
[[nodiscard]] inline QStringList textureSearchDirs(const QString& presetDir)
{
    QStringList dirs;
    if (!presetDir.isEmpty())
    {
        QDir walk(presetDir);
        for (int up = 0; up <= 4; ++up)
        {
            const QString base = walk.absolutePath();
            dirs << base + QStringLiteral("/textures") << base + QStringLiteral("/sprites")
                 << base;
            if (!walk.cdUp()) break;
        }
    }
    for (const QString& base : lumi::core::searchfolders::list())
        dirs << base + QStringLiteral("/textures") << base + QStringLiteral("/sprites") << base;
    return dirs;
}

/// Image extensions like the reference loader
[[nodiscard]] inline const QStringList& textureExtensions()
{
    static const QStringList kExt = {QStringLiteral("jpg"), QStringLiteral("jpeg"),
                                     QStringLiteral("jfif"), QStringLiteral("png"),
                                     QStringLiteral("bmp")};
    return kExt;
}

/// Texture base name (`lines2`) → file path (empty = not found)
[[nodiscard]] inline QString resolveTextureFile(const QString& presetDir,
                                                const QString& baseName)
{
    for (const QString& dir : textureSearchDirs(presetDir))
    {
        for (const QString& ext : textureExtensions())
        {
            const QString candidate = dir + QLatin1Char('/') + baseName +
                                      QLatin1Char('.') + ext;
            if (QFileInfo::exists(candidate)) return candidate;
        }
    }
    return {};
}

/// Sprite imageName (possibly a relative path) → file path (empty = not found)
[[nodiscard]] inline QString resolveSpriteFile(const QString& presetDir,
                                               const QString& rawName)
{
    QString rel = rawName;
    rel.replace(QLatin1Char('\\'), QLatin1Char('/'));
    // S93: an image selected in the file dialog is given as an absolute path —
    // it is used without a search, also on a node without a preset folder.
    if (!rel.isEmpty() && QFileInfo(rel).isAbsolute())
        return QFileInfo::exists(rel) ? rel : QString();
    if (rel.isEmpty()) return {};
    const QString fileName = QFileInfo(rel).fileName();
    const auto in = [&rel, &fileName](const QString& base) -> QString {
        const QString candidates[3] = {
            base + QLatin1Char('/') + rel,
            base + QStringLiteral("/sprites/") + fileName,
            base + QStringLiteral("/textures/") + fileName};
        for (const QString& c : candidates)
        {
            if (QFileInfo::exists(c)) return c;
        }
        return {};
    };
    if (!presetDir.isEmpty())
    {
        QDir walk(presetDir);
        for (int up = 0; up <= 4; ++up)
        {
            if (const QString matches = in(walk.absolutePath()); !matches.isEmpty()) return matches;
            if (!walk.cdUp()) break;
        }
    }
    // after that the search folders from the settings (S116)
    for (const QString& base : lumi::core::searchfolders::list())
        if (const QString matches = in(base); !matches.isEmpty()) return matches;
    return {};
}

} // namespace lumi::milkdrop
