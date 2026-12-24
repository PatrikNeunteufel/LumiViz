/**
 * @file StartupFile.hpp
 * @brief A file as argument: `LumiViz.exe <file>` (S101)
 *
 * Explorer starts a program with the path of the clicked file as
 * argument. This file defines which argument counts as a file, of which kind it is
 * and which load path it takes — the same as for the double-click in the
 * Effect Browser. A file as argument takes precedence over the most recently active
 * preset (`UI/StartPreset.hpp`).
 *
 * This file recognizes compositions (`.lvcomp`) by the extension only; they are
 * opened by the main window (Composer seam N8).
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

enum class Kind
{
    None,       ///< no file, or one that LumiViz does not open
    Preset,      ///< .avs, .milk, .lvfx, .lvfx2 — into the effect chain
    Karaoke,     ///< .lvkar — into the karaoke layer, the chain stays
    Composition  ///< .lvcomp — into the Composer
};

[[nodiscard]] inline Kind kind(const QString& filePath)
{
    const QString extension = QFileInfo(filePath).suffix().toLower();
    if (extension == QLatin1String("avs") || extension == QLatin1String("milk") ||
        extension == QLatin1String("lvfx") || extension == QLatin1String("lvfx2"))
        return Kind::Preset;
    if (extension == QLatin1String("lvkar")) return Kind::Karaoke;
    if (extension == QLatin1String("lvcomp")) return Kind::Composition;
    return Kind::None;
}

/// The file among the arguments of the program: the first argument after the
/// program name that is not a switch (`-…`), names an existing file
/// and is of a kind that LumiViz opens. As an absolute path — a
/// relative one is resolved from the working directory. Empty = none.
[[nodiscard]] inline QString fromArguments(const QStringList& arguments)
{
    for (qsizetype i = 1; i < arguments.size(); ++i)
    {
        const QString& spec = arguments[i];
        if (spec.startsWith(QLatin1Char('-'))) continue;
        const QFileInfo file(spec);
        if (file.isFile() && kind(spec) != Kind::None) return file.absoluteFilePath();
    }
    return {};
}

/// Open a preset or karaoke preset via the load path of its extension.
/// `atStartup`: without a confirmation about the chain — there is nothing
/// unsaved yet. Otherwise the receiver asks as for the double-click in the Effect
/// Browser. false = nothing published (not a file of these kinds; a
/// composition is opened by the caller).
inline bool openFile(IEventBus& bus, const QString& filePath, bool atStartup)
{
    switch (kind(filePath))
    {
        case Kind::Preset:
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
        case Kind::Karaoke:
            bus.publish(LoadKaraokePresetEvent{filePath.toStdString()});
            return true;
        case Kind::None:
        case Kind::Composition:
            break;
    }
    return false;
}

}  // namespace lumi::ui::startupfile
