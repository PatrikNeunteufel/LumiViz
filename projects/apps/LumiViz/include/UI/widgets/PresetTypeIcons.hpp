/**
 ****************************************************************************************
 * @file   PresetTypeIcons.hpp
 * @brief  Gemeinsame Format-Icons fuer Presets (AVS / MilkDrop / LumiViz)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * Loest das Icon-Verzeichnis `asset/img/logo/icons` zur Laufzeit auf
 * (Aufwaertssuche vom Anwendungsverzeichnis — die Exe laeuft aus out/build/…)
 * und liefert die Format-Icons fuer Effect-Chain-Panel UND Import-Browser aus
 * einer Quelle (SSOT). Leeres Verzeichnis => Null-Icons; Aufrufer pruefen
 * `presetIconDir().isEmpty()` und fallen auf Text bzw. Standard-Icons zurueck.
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

/// Preset-Format fuer die Icon-Wahl (bewusst UI-lokal, kein Chain-Typ).
enum class PresetIconKind
{
    Avs,
    MilkDrop,
    Native,
    /// S88 (Entscheid Patrik): `.lvfx2` = Preset-Stapel (Kette mit Host-Gruppe)
    /// — eigenes Icon „Stapel" (`lumiviz_lvfx2.ico`), sonst wie Native.
    NativeStack,
    /// S89: `.lvkar` = Karaoke-Preset (Stand der Karaoke-Ebene) — die Marke
    /// mit Mikrofon im Kreis (`lumiviz_karaoke.ico`), sonst wie Native.
    Karaoke,
    /// S92: `.lvtrail` = Trail-Preset der Karaoke-Ebene — die Marke mit
    /// Schweif im Kreis (`lumiviz_trail.ico`), sonst wie Native. Im Kettenbaum
    /// traegt es jede Effect List, die einen Lyrics Trail enthaelt.
    Trail,
    /// Composer-Naht N8 (docs/ui/Composer_Konzept.md §12.2; S100, Entscheide
    /// Patrik): `.lvcomp` = Komposition des Composers — der Faecher mit
    /// Zeitstrahl und Abspielmarke (`lumiviz_lvcomp.ico`), sonst wie Native.
    Composition
};

/// Icon-Verzeichnis (asset/img/logo/icons) — leer, wenn nicht gefunden.
inline QString presetIconDir()
{
    // neben der Exe oder im Projektordner (core/Mitgeliefert.hpp, S114)
    static const QString kDir = lumi::core::bundled::folder(
        QStringLiteral("img/logo/icons"), QStringLiteral("lumiviz.ico"));
    return kDir;
}

/// Format-Icon (Null-Icon, wenn kein Icon-Verzeichnis gefunden wurde).
inline const QIcon& presetTypeIcon(PresetIconKind kind)
{
    static const QIcon kAvs(presetIconDir() + QStringLiteral("/avs.ico"));
    static const QIcon kMilkDrop(presetIconDir() + QStringLiteral("/milkdrop.ico"));
    static const QIcon kNative(presetIconDir() + QStringLiteral("/lumiviz.ico"));
    // fehlt die Stapel-Datei (aelterer Asset-Stand), gilt das Icon der Familie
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

/// Dateiendung -> Format-Icon (.milk / .lvfx / .lvfx2 / sonst = AVS —
/// gleiche Zuordnung wie der Import-Dispatch des Import-Browsers).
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
    if (suffix.compare(QStringLiteral("lvcomp"), Qt::CaseInsensitive) == 0)  // Composer-Naht N8
        return presetTypeIcon(PresetIconKind::Composition);
    if (suffix.compare(QStringLiteral("lvfx"), Qt::CaseInsensitive) == 0)
        return presetTypeIcon(PresetIconKind::Native);
    return presetTypeIcon(PresetIconKind::Avs);
}

/// Das Datei-Icon einer Dateiart, die kein Preset-Format ist (S120, Entscheid
/// Patrik I1 a): die Marke mit einem Zeichen im Kreis, `lumiviz_<endung>.ico`
/// — fuer `lvloop`, `lvinst`, `lvcontour`, `lvfade`, `lvshape`, `lvmute`,
/// `lvdata`, `grad`. `endung` ohne Punkt, Gross und Klein gleich. Null-Icon,
/// wenn es die Datei nicht gibt (aelterer Asset-Stand, unbekannte Endung) —
/// der Aufrufer nimmt dann, was er bisher zeigte.
inline QIcon fileKindIcon(const QString& extension)
{
    if (presetIconDir().isEmpty() || extension.isEmpty()) return {};
    const QString filePath = presetIconDir() + QStringLiteral("/lumiviz_") + extension.toLower() + QStringLiteral(".ico");
    return QFileInfo::exists(filePath) ? QIcon(filePath) : QIcon();
}

/// Das Icon zu einer Dateiendung, wenn LumiViz eines hat: die Preset-Formate
/// und die Dateiarten aus `dateiArtIcon`. Null-Icon fuer alles andere — fuer
/// Listen, in denen Dateien verschiedener Art stehen (S120, Entscheid A2 a).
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
