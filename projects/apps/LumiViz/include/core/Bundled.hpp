/**
 * @file Bundled.hpp
 * @brief Where a bundled area is: next to the exe or in the
 *        project folder (docs/core-services/Datenablage_Konzept.md, stage A1;
 *        decisions Patrik S114: D9 a with switch)
 *
 * Bundled data — presets, templates, the kit, the instruments, the
 * format icons — is in the repo under `asset/<Area>` and after the build as a
 * copy under `<Exe>/asset/<Area>` (`asset/Asset.cmake`). Up to S114 every area
 * searched for its folder itself, only upward from the program folder;
 * next to an exe that had been passed on it found nothing.
 *
 * The order:
 *  - **next to the exe first** (default): `<Exe>/asset/<Area>` if the
 *    folder is there — so a start from the build folder reads what an exe
 *    that was passed on reads as well. Otherwise upward.
 *  - **project first** (switch in the Settings, `kKeyProjectFirst`):
 *    upward, otherwise next to the exe. For working on the files under
 *    `asset/` without a build in between.
 *
 * Upward means the same as up to S114: from the program folder on, the folder itself and up to eleven
 * folders above it (`kLevelsUpward`), a folder `asset/<Area>` that contains
 * the anchor file. The anchor (usually the maintenance note `README.md`) is
 * not copied along — it distinguishes the repo from a copy; the copy
 * next to the exe never counts upward, even if its anchor came along (the icons).
 * Without `QCoreApplication` (a test without an app) the search starts in the
 * working folder.
 */
#pragma once

#include <QString>

namespace lumi::core::bundled
{

/// Setting (bool): true = project first. Takes effect after a restart — the
/// areas resolve their folder once and remember it.
inline constexpr const char* kKeyProjectFirst = "data/bundledFromProjectFirst";

/// The search looks at this many folders upward, including the program
/// folder (as up to S114).
inline constexpr int kLevelsUpward = 12;

enum class Origin
{
    None,     ///< found nowhere
    BesideExe,  ///< `<Exe>/asset/<Area>`
    Project,   ///< found upward (development tree)
};

struct FoundItem
{
    QString folder;  ///< empty = not found
    Origin origin = Origin::None;
};

/// The search itself, without settings and without log. `area` is the path
/// under `asset` (`loop`, `karaoke/trails`), `anchor` a file that is in this folder
/// in the repo.
[[nodiscard]] FoundItem search(const QString& exeFolder, const QString& area, const QString& anchor, bool projectFirst);

/// The folder of an area for this program, according to the configured
/// order. Empty = not found. Writes to the log once per area
/// where it is read from.
[[nodiscard]] QString folder(const QString& area, const QString& anchor = QStringLiteral("README.md"));

/// The configured order.
[[nodiscard]] bool projectFirst();
void setProjectFirst(bool an);

/// Is there a project above the program folder (a folder `asset` with the
/// format icons)? Only then does the switch have an effect.
[[nodiscard]] bool projectPresent();

}  // namespace lumi::core::bundled
