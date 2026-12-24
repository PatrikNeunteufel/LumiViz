/**
 * @file StartDatei.hpp
 * @brief Eine Datei als Argument: `LumiViz.exe <datei>` (S101)
 *
 * Der Explorer startet ein Programm mit dem Pfad der angeklickten Datei als
 * Argument. Hier steht, welche Angabe als Datei gilt, von welcher Art sie ist
 * und ueber welchen Ladeweg sie geht — derselbe wie beim Doppelklick im
 * Effect Browser. Eine Datei als Argument geht dem zuletzt aktiven Preset
 * (`UI/StartPreset.hpp`) vor.
 *
 * Kompositionen (`.lvcomp`) erkennt diese Datei nur an der Endung; geoeffnet
 * werden sie vom Hauptfenster (Composer-Naht N8).
 */
#pragma once

#include "UI/StartPreset.hpp"
#include "services/IEventBus.hpp"
#include "services/events/UIEvents.hpp"

#include <QFileInfo>
#include <QString>
#include <QStringList>

namespace lumi::ui::startupfile
{

enum class Art
{
    None,       ///< keine Datei, oder eine, die LumiViz nicht oeffnet
    Preset,      ///< .avs, .milk, .lvfx, .lvfx2 — in die Effektkette
    Karaoke,     ///< .lvkar — in die Karaoke-Ebene, die Kette bleibt
    Composition  ///< .lvcomp — in den Composer
};

[[nodiscard]] inline Art art(const QString& filePath)
{
    const QString extension = QFileInfo(filePath).suffix().toLower();
    if (extension == QLatin1String("avs") || extension == QLatin1String("milk") ||
        extension == QLatin1String("lvfx") || extension == QLatin1String("lvfx2"))
        return Art::Preset;
    if (extension == QLatin1String("lvkar")) return Art::Karaoke;
    if (extension == QLatin1String("lvcomp")) return Art::Composition;
    return Art::None;
}

/// Die Datei unter den Argumenten des Programms: die erste Angabe hinter dem
/// Programmnamen, die kein Schalter ist (`-…`), eine vorhandene Datei benennt
/// und von einer Art ist, die LumiViz oeffnet. Als absoluter Pfad — eine
/// relative Angabe gilt ab dem Arbeitsverzeichnis. Leer = keine.
[[nodiscard]] inline QString fromArguments(const QStringList& arguments)
{
    for (qsizetype i = 1; i < arguments.size(); ++i)
    {
        const QString& spec = arguments[i];
        if (spec.startsWith(QLatin1Char('-'))) continue;
        const QFileInfo file(spec);
        if (file.isFile() && art(spec) != Art::None) return file.absoluteFilePath();
    }
    return {};
}

/// Ein Preset oder Karaoke-Preset ueber den Ladeweg seiner Endung oeffnen.
/// `beimStart`: ohne Rueckfrage zur Kette — es gibt noch nichts
/// Ungespeichertes. Sonst fragt der Empfaenger wie beim Doppelklick im Effect
/// Browser. false = nichts gemeldet (keine Datei dieser Arten; eine
/// Komposition oeffnet der Aufrufer).
inline bool openFile(IEventBus& bus, const QString& filePath, bool atStartup)
{
    switch (art(filePath))
    {
        case Art::Preset:
            if (atStartup)
            {
                startpreset::load(bus, filePath);
                return true;
            }
            switch (presetFileKind(filePath))
            {
                case PresetFileKind::Avs:
                    bus.publish(ImportAvsPresetEvent{filePath.toStdString()});
                    break;
                case PresetFileKind::Milk:
                    bus.publish(ImportMilkPresetEvent{filePath.toStdString()});
                    break;
                case PresetFileKind::Chain:
                    bus.publish(LoadEffectChainEvent{filePath.toStdString()});
                    break;
            }
            return true;
        case Art::Karaoke:
            bus.publish(LoadKaraokePresetEvent{filePath.toStdString()});
            return true;
        case Art::None:
        case Art::Composition:
            break;
    }
    return false;
}

}  // namespace lumi::ui::startdatei
