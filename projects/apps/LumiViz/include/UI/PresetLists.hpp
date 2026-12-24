/**
 * @file PresetListen.hpp
 * @brief Favoriten und „zuletzt benutzt" fuer Preset-Dateien (S89)
 *
 * Auftrag Patrik S89: die Preset-Zeile im Effect-Chain-Panel und im
 * Karaoke-Panel zeigt nicht alle Dateien eines Ordners, sondern **Favoriten**
 * und die **zehn zuletzt benutzten** — je eine Liste fuer die Effektkette
 * (`.avs`, `.milk`, `.lvfx`, `.lvfx2`) und fuer Karaoke-Presets (`.lvkar`).
 *
 * Abgelegt in den QSettings (`presets/<art>/favorites|recent`) als absolute
 * Pfade. Verglichen wird ohne Gross/Klein (Windows). Header-only, ohne
 * Oberflaeche — wer eine Liste aendert, meldet `PresetListsChangedEvent`.
 */

#pragma once

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QString>
#include <QStringList>

namespace lumi::ui
{

enum class PresetArt
{
    Chain,   ///< alles, was als Visual geladen wird
    Karaoke  ///< Karaoke-Presets (.lvkar)
};

/// Welcher Ladeweg zu einer Preset-Datei gehoert (S91) — die Endung
/// entscheidet, Gross-/Kleinschreibung egal; alles Unbekannte ist eine Kette.
enum class PresetFileKind
{
    Chain,  ///< .lvfx / .lvfx2 (und alles Unbekannte) -> LoadEffectChainEvent
    Avs,    ///< .avs  -> ImportAvsPresetEvent
    Milk    ///< .milk -> ImportMilkPresetEvent
};

[[nodiscard]] inline PresetFileKind presetFileKind(const QString& filePath)
{
    const QString extension = QFileInfo(filePath).suffix().toLower();
    if (extension == QLatin1String("avs")) return PresetFileKind::Avs;
    if (extension == QLatin1String("milk")) return PresetFileKind::Milk;
    return PresetFileKind::Chain;
}

class PresetLists
{
public:
    static constexpr int kMostRecentMax = 10;

    /// Favoriten in der Reihenfolge, in der sie gesetzt wurden.
    [[nodiscard]] static QStringList favorites(PresetArt art)
    {
        return QSettings().value(key(art, "favorites")).toStringList();
    }

    /// Zuletzt benutzt, juengstes zuerst (hoechstens kZuletztMax).
    [[nodiscard]] static QStringList mostRecent(PresetArt art)
    {
        return QSettings().value(key(art, "recent")).toStringList();
    }

    [[nodiscard]] static bool isFavorite(PresetArt art, const QString& filePath)
    {
        return position(favorites(art), filePath) >= 0;
    }

    /// Favorit setzen oder nehmen. Leerer Pfad = nichts.
    static void setFavorite(PresetArt art, const QString& filePath, bool an)
    {
        if (filePath.isEmpty()) return;
        QStringList list = favorites(art);
        const int i = position(list, filePath);
        if (an && i < 0) list.append(normal(filePath));
        if (!an && i >= 0) list.removeAt(i);
        QSettings().setValue(key(art, "favorites"), list);
    }

    /// Geladen oder gespeichert: an die Spitze von „zuletzt".
    static void rememberUsed(PresetArt art, const QString& filePath)
    {
        if (filePath.isEmpty()) return;
        QStringList list = mostRecent(art);
        if (const int i = position(list, filePath); i >= 0) list.removeAt(i);
        list.prepend(normal(filePath));
        while (list.size() > kMostRecentMax) list.removeLast();
        QSettings().setValue(key(art, "recent"), list);
    }

    /// Aus beiden Listen nehmen (die Datei gibt es nicht mehr).
    static void forget(PresetArt art, const QString& filePath)
    {
        setFavorite(art, filePath, false);
        QStringList list = mostRecent(art);
        if (const int i = position(list, filePath); i >= 0)
        {
            list.removeAt(i);
            QSettings().setValue(key(art, "recent"), list);
        }
    }

    /// Das laufende Preset der Kette, wie das Fenster es zuletzt gemeldet hat
    /// (leer = neue Kette). Nur im Speicher und nur vom Oberflaechen-Thread:
    /// ein Panel, das spaeter geoeffnet wird, kennt so den Stand, ohne das
    /// CurrentPresetChangedEvent gesehen zu haben.
    [[nodiscard]] static QString runningChainPreset() { return runningStorage(); }
    static void setRunningChainPreset(const QString& filePath) { runningStorage() = filePath; }

    /// Das zuletzt unter einem Namen geladene/gespeicherte Karaoke-Preset
    /// (leer = keins, z. B. nach „Default"). Ueberlebt den Neustart — die
    /// Ebene selbst tut es auch (`current.lvkar`).
    [[nodiscard]] static QString runningKaraokePreset()
    {
        return QSettings().value(QStringLiteral("karaoke/currentPreset")).toString();
    }
    static void setRunningKaraokePreset(const QString& filePath)
    {
        QSettings().setValue(QStringLiteral("karaoke/currentPreset"),
                             filePath.isEmpty() ? QString() : normal(filePath));
    }

    /// Einheitliche Schreibweise eines Pfads in den Listen.
    [[nodiscard]] static QString normal(const QString& filePath)
    {
        return QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());
    }

    /// Stelle von `pfad` in `liste` (ohne Gross/Klein), -1 = fehlt.
    [[nodiscard]] static int position(const QStringList& list, const QString& filePath)
    {
        const QString p = normal(filePath);
        for (int i = 0; i < list.size(); ++i)
            if (list.at(i).compare(p, Qt::CaseInsensitive) == 0) return i;
        return -1;
    }

private:
    [[nodiscard]] static QString& runningStorage()
    {
        static QString filePath;
        return filePath;
    }

    [[nodiscard]] static QString key(PresetArt art, const char* list)
    {
        return QStringLiteral("presets/") +
               (art == PresetArt::Chain ? QStringLiteral("chain/") : QStringLiteral("karaoke/")) +
               QLatin1String(list);
    }
};

}  // namespace lumi::ui
