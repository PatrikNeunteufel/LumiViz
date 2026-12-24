/**
 * @file Suchordner.hpp
 * @brief Die Liste der Suchordner fuer Bilder und Texturen importierter Presets
 *        (Wunsch Patrik S116)
 *
 * AVS-Presets nennen ihre Bilder (Texer, Texer II, Picture) und Videos nur beim
 * Dateinamen, MilkDrop-Presets ihre Texturen und Sprites ebenso. Gesucht wird
 * zuerst beim Preset und in den Ordnern darueber — wie bisher. Was dort nicht
 * liegt, wird in den Ordnern dieser Liste gesucht, in ihrer Reihenfolge. So
 * findet ein Preset aus einer kleinen Auswahl die Bilder einer grossen Sammlung
 * an anderem Ort.
 *
 * Abgelegt in den Einstellungen unter `import/searchDirs` (eine Liste). Der
 * einzelne Ordner von frueher (`import/imageSearchDir`, S53) gilt als erster
 * Eintrag, solange die Liste noch nie geschrieben wurde.
 *
 * Header-only, nur QtCore — auch die Einzelprogramme (MilkdropStandalone)
 * binden es ueber `MilkdropTextureResolve.hpp` ein.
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
/// Der einzelne Ordner bis S116.
inline constexpr const char* kOldKey = "import/imageSearchDir";

/// Ohne Leeres und ohne Doppelte (ohne Gross/Klein, wie Windows), Trennzeichen einheitlich.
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

/// Die Suchordner in ihrer Reihenfolge. Ordner, die es gerade nicht gibt
/// (ein Laufwerk ist nicht angeschlossen), stehen mit darin.
[[nodiscard]] inline QStringList list()
{
    const QSettings settings;
    if (settings.contains(QLatin1String(kKey)))
        return cleaned(settings.value(QLatin1String(kKey)).toStringList());
    // noch nie geschrieben: der einzelne Ordner von frueher
    return cleaned({settings.value(QLatin1String(kOldKey)).toString()});
}

/// Die Liste setzen (auch eine leere: dann gilt der alte Ordner nicht mehr).
inline void setList(const QStringList& folder)
{
    QSettings settings;
    settings.setValue(QLatin1String(kKey), cleaned(folder));
    settings.remove(QLatin1String(kOldKey));
}

/// Eine Datei in den Suchordnern finden: `name` wie genannt (auch mit
/// Unterordner) oder nur ihr Dateiname, je Ordner direkt darin. Leer = in
/// keinem.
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

}  // namespace lumi::core::suchordner
