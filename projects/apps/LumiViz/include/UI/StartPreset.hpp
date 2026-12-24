/**
 * @file StartPreset.hpp
 * @brief Das laufende Preset der Kette ueber den Neustart (S93)
 *
 * Gesichert wird dort, wo das laufende Preset gesetzt wird
 * (`MainWindow::setzeLaufendesPreset`), geladen beim Start vom Hauptfenster.
 * Bis S93 fuehrte der Effect Browser beides — und merkte nur, was ueber ihn
 * selbst geoeffnet wurde (Befund Patrik S93). Der Browser markiert jetzt nur
 * noch, was laeuft.
 *
 * Abgelegt in den QSettings unter `presets/chain/current` als absoluter Pfad.
 * Kommt spaeter eine Timeline, setzt sie das laufende Preset ueber denselben
 * Aufruf; an der Ablage aendert das nichts.
 */
#pragma once

#include "UI/PresetLists.hpp"
#include "services/IEventBus.hpp"
#include "services/events/UIEvents.hpp"

#include <QCoreApplication>
#include <QFileInfo>
#include <QSettings>
#include <QString>

namespace lumi::ui::startpreset
{

inline const QString& key()
{
    static const QString k = QStringLiteral("presets/chain/current");
    return k;
}

/// Wo der Effect Browser es bis S93 ablegte — einmal zu uebernehmen.
inline const QString& oldKey()
{
    static const QString k = QStringLiteral("panels/import_browser/lastPreset");
    return k;
}

/// Das Preset, mit dem eine frische Installation beginnt (S73) — eines der
/// mitgelieferten. Relativ zur Exe: der Ordner `presets/` wird bei jedem Build
/// neben die jeweilige Exe kopiert (Root-CMakeLists). Fehlt die Datei (eigener
/// Build ohne asset/presets), bleibt der Start leer — kein Fehlerfall.
[[nodiscard]] inline QString bundled()
{
    return QCoreApplication::applicationDirPath() +
           QStringLiteral("/presets/avs/EyeCandy2/02_flowers.avs");
}

[[nodiscard]] inline QString savedPath()
{
    return QSettings().value(key()).toString();
}

/// Das laufende Preset festhalten. Leer (neue Kette ohne Namen) aendert
/// nichts: das zuletzt BENANNTE Preset bleibt fuer den naechsten Start.
inline void savePath(const QString& filePath)
{
    if (filePath.isEmpty()) return;
    QSettings().setValue(key(), PresetLists::normal(filePath));
}

/// Womit der Start beginnt: das Gesicherte — sonst, was der Effect Browser
/// vor S93 gemerkt hatte — sonst `vorgabe`. Was es nicht mehr gibt, zaehlt
/// nicht. Leer = nichts zu laden.
[[nodiscard]] inline QString select(const QString& defaultValue)
{
    QSettings settings;
    for (const QString& filePath : {settings.value(key()).toString(),
                                settings.value(oldKey()).toString(), defaultValue})
        if (!filePath.isEmpty() && QFileInfo::exists(filePath)) return filePath;
    return {};
}

/// Preset ueber den Ladeweg seiner Endung anwerfen — ohne Rueckfrage: beim
/// Start gibt es noch nichts Ungespeichertes.
inline void load(IEventBus& bus, const QString& filePath)
{
    switch (presetFileKind(filePath))
    {
        case PresetFileKind::Avs:
            bus.publish(ImportAvsPresetEvent{filePath.toStdString(), true});
            return;
        case PresetFileKind::Milk:
            bus.publish(ImportMilkPresetEvent{filePath.toStdString(), true});
            return;
        case PresetFileKind::Chain:
            bus.publish(LoadEffectChainEvent{filePath.toStdString()});
            return;
    }
}

}  // namespace lumi::ui::startpreset
