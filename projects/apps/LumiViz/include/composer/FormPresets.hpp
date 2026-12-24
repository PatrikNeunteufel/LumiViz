/**
 * @file FormPresets.hpp
 * @brief Composer: curve shapes as presets — fades and segments, each in a
 *        folder of its own (docs/ui/Composer_Konzept.md §9, stage C4 part 2)
 *
 * A preset is **a level shape**, without time: the same shape fits any
 * duration or extent, a fade fits both sides of the clip (specified by Patrik
 * S95 / S96). The two kinds are not interchangeable and are stored separately:
 *
 * | Kind | Extension | bundled | user's own |
 * |---|---|---|---|
 * | Fade | `.lvfade` | `asset/composer/fades/` | `<AppData>/composer/fades/` |
 * | Segment | `.lvshape` | `asset/composer/shapes/` | `<AppData>/composer/shapes/` |
 *
 * Storage as for the node presets and the trail presets (decision Patrik S96:
 * a): upward search from the program folder, anchor `README.md`; with the same
 * name the user folder wins; bundled files cannot be overwritten or deleted in
 * the app.
 *
 * No widget, no GL.
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`; plus the
 * folder `asset/composer`.
 */
#pragma once

#include "composer/LevelShape.hpp"

#include <QString>

#include <vector>

namespace lumi::composer::formpresets
{

struct Entry
{
    QString name;               ///< display name (= file name without extension)
    QString filePath;               ///< absolute; empty = does not exist
    bool bundled = false;  ///< from `asset/` — cannot be overwritten
};

/// Extension of the presets of this kind, with the dot.
[[nodiscard]] const char* extension(ShapeKind kind);

/// All presets of the kind: first the bundled ones, then the user's own, each
/// sorted by name. One of the user's own with the name of a bundled one displaces it.
[[nodiscard]] std::vector<Entry> list(ShapeKind kind);

/// Entry with this name (case-insensitive); empty path = does not exist.
[[nodiscard]] Entry find(ShapeKind kind, const QString& name);

/// Read a preset. false = unreadable, not a curve preset or one of the other
/// kind — `form` then stays as it was.
[[nodiscard]] bool load(const QString& filePath, ShapeKind kind, LevelShape& shape);

/// Save `form` as a user preset of its kind (the name is cleaned up, a user
/// file of the same name is overwritten). false = invalid name or write error.
[[nodiscard]] bool save(const QString& name, const LevelShape& shape, QString* filePath = nullptr);

/// Delete a user preset. Bundled ones are NOT deleted.
[[nodiscard]] bool deleteEntry(ShapeKind kind, const Entry& entry);

[[nodiscard]] QString userFolder(ShapeKind kind);  ///< is not created
[[nodiscard]] QString assetFolder(ShapeKind kind);     ///< empty if not found

/// Test hook: subfolders `user/` and `asset/` under `root`; empty = normal
/// behavior.
void setRootForTests(const QString& root);

}  // namespace lumi::composer::formpresets
