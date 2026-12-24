/**
 ****************************************************************************************
 * @file   PresetTypeIcons.hpp
 * @brief  Shared format icons for presets (AVS / MilkDrop / LumiViz)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * Resolves the icon directory `asset/img/logo/icons` at runtime
 * (upward search from the application directory — the exe runs from out/build/…)
 * and supplies the format icons for the Effect Chain panel AND the Import Browser from
 * one source (SSOT). Empty directory => null icons; callers check
 * `presetIconDir().isEmpty()` and fall back to text or standard icons.
 ****************************************************************************************
 */

#pragma once

#include "core/Bundled.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QString>

namespace lumi::ui
{

/// Preset format for the icon choice (deliberately local to the UI, not a chain type).
enum class PresetIconKind
{
    Avs,
    MilkDrop,
    Native,
    /// S88 (Patrik's decision): `.lvfx2` = preset stack (chain with a host group)
    /// — an icon of its own, "stack" (`lumiviz_lvfx2.ico`), otherwise like Native.
    NativeStack,
    /// S89: `.lvkar` = karaoke preset (state of the karaoke layer) — the logo
    /// with a microphone in the circle (`lumiviz_karaoke.ico`), otherwise like Native.
    Karaoke,
    /// S92: `.lvtrail` = trail preset of the karaoke layer — the logo with a
    /// tail in the circle (`lumiviz_trail.ico`), otherwise like Native. In the chain tree
    /// every Effect List that contains a Lyrics Trail carries it.
    Trail,
    /// Composer seam N8 (docs/ui/Composer_Konzept.md §12.2; S100, Patrik's
    /// decisions): `.lvcomp` = composition of the Composer — the fan with
    /// timeline and playhead (`lumiviz_lvcomp.ico`), otherwise like Native.
    Composition
};

/// Icon directory (asset/img/logo/icons) — empty if not found.
inline QString presetIconDir()
{
    // next to the exe or in the project folder (core/Bundled.hpp, S114)
    static const QString kDir = lumi::core::bundled::folder(
        QStringLiteral("img/logo/icons"), QStringLiteral("lumiviz.ico"));
    return kDir;
}

/// Format icon (null icon if no icon directory was found).
inline const QIcon& presetTypeIcon(PresetIconKind kind)
{
    static const QIcon kAvs(presetIconDir() + QStringLiteral("/avs.ico"));
    static const QIcon kMilkDrop(presetIconDir() + QStringLiteral("/milkdrop.ico"));
    static const QIcon kNative(presetIconDir() + QStringLiteral("/lumiviz.ico"));
    // if the stack file is missing (older asset revision), the icon of the family applies
    static const QIcon kStack(
        QFileInfo::exists(presetIconDir() + QStringLiteral("/lumiviz_lvfx2.ico"))
            ? presetIconDir() + QStringLiteral("/lumiviz_lvfx2.ico")
            : presetIconDir() + QStringLiteral("/lumiviz.ico"));
    static const QIcon kKaraoke(
        QFileInfo::exists(presetIconDir() + QStringLiteral("/lumiviz_karaoke.ico"))
            ? presetIconDir() + QStringLiteral("/lumiviz_karaoke.ico")
            : presetIconDir() + QStringLiteral("/lumiviz.ico"));
    static const QIcon kTrail(
        QFileInfo::exists(presetIconDir() + QStringLiteral("/lumiviz_trail.ico"))
            ? presetIconDir() + QStringLiteral("/lumiviz_trail.ico")
            : presetIconDir() + QStringLiteral("/lumiviz.ico"));
    static const QIcon kComposition(
        QFileInfo::exists(presetIconDir() + QStringLiteral("/lumiviz_lvcomp.ico"))
            ? presetIconDir() + QStringLiteral("/lumiviz_lvcomp.ico")
            : presetIconDir() + QStringLiteral("/lumiviz.ico"));
    switch (kind)
    {
        case PresetIconKind::Composition: return kComposition;
        case PresetIconKind::Karaoke: return kKaraoke;
        case PresetIconKind::Trail: return kTrail;
        case PresetIconKind::Avs: return kAvs;
        case PresetIconKind::MilkDrop: return kMilkDrop;
        case PresetIconKind::NativeStack: return kStack;
        default: return kNative;
    }
}

/// File extension -> format icon (.milk / .lvfx / .lvfx2 / otherwise = AVS —
/// the same mapping as the import dispatch of the Import Browser).
inline const QIcon& presetTypeIconForSuffix(const QString& suffix)
{
    if (suffix.compare(QStringLiteral("milk"), Qt::CaseInsensitive) == 0)
        return presetTypeIcon(PresetIconKind::MilkDrop);
    if (suffix.compare(QStringLiteral("lvfx2"), Qt::CaseInsensitive) == 0)
        return presetTypeIcon(PresetIconKind::NativeStack);
    if (suffix.compare(QStringLiteral("lvkar"), Qt::CaseInsensitive) == 0)
        return presetTypeIcon(PresetIconKind::Karaoke);
    if (suffix.compare(QStringLiteral("lvtrail"), Qt::CaseInsensitive) == 0)
        return presetTypeIcon(PresetIconKind::Trail);
    if (suffix.compare(QStringLiteral("lvcomp"), Qt::CaseInsensitive) == 0)  // Composer seam N8
        return presetTypeIcon(PresetIconKind::Composition);
    if (suffix.compare(QStringLiteral("lvfx"), Qt::CaseInsensitive) == 0)
        return presetTypeIcon(PresetIconKind::Native);
    return presetTypeIcon(PresetIconKind::Avs);
}

/// The file icon of a file kind that is not a preset format (S120, Patrik's
/// decision I1 a): the logo with a symbol in the circle, `lumiviz_<extension>.ico`
/// — for `lvloop`, `lvinst`, `lvcontour`, `lvfade`, `lvshape`, `lvmute`,
/// `lvdata`, `degree`. `extension` without dot, case-insensitive. Null icon
/// if the file does not exist (older asset revision, unknown extension) —
/// the caller then uses what it showed before.
inline QIcon fileKindIcon(const QString& extension)
{
    if (presetIconDir().isEmpty() || extension.isEmpty()) return {};
    const QString filePath = presetIconDir() + QStringLiteral("/lumiviz_") + extension.toLower() + QStringLiteral(".ico");
    return QFileInfo::exists(filePath) ? QIcon(filePath) : QIcon();
}

/// The icon for a file extension, if LumiViz has one: the preset formats
/// and the file kinds from `fileKindIcon`. Null icon for everything else — for
/// lists containing files of different kinds (S120, decision A2 a).
inline QIcon fileIconForExtension(const QString& extension)
{
    const QString e = extension.toLower();
    if (presetIconDir().isEmpty() || e.isEmpty()) return {};
    if (e == QLatin1String("milk2")) return presetTypeIcon(PresetIconKind::MilkDrop);
    for (const char* preset : {"avs", "milk", "lvfx", "lvfx2", "lvkar", "lvtrail", "lvcomp"})
        if (e == QLatin1String(preset)) return presetTypeIconForSuffix(e);
    return fileKindIcon(e);
}

}  // namespace lumi::ui
