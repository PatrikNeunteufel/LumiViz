/**
 * @file StartPreset.hpp
 * @brief The running preset of the chain across the restart (S93)
 *
 * It is saved where the running preset is set
 * (`MainWindow::setRunningPreset`) and loaded at startup by the main window.
 * Until S93 the Effect Browser handled both — and only remembered what was opened
 * via itself (finding Patrik S93). The browser now only marks
 * what is running.
 *
 * Stored in the QSettings under `presets/chain/current` as an absolute path.
 * If a timeline is added later, it sets the running preset via the same
 * call; that changes nothing in the store.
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

/// Where the Effect Browser stored it until S93 — to be taken over once.
inline const QString& oldKey()
{
    static const QString k = QStringLiteral("panels/import_browser/lastPreset");
    return k;
}

/// The preset a fresh installation starts with (S73) — one of the
/// bundled ones. Relative to the exe: the folder `presets/` is copied next to
/// the respective exe on every build (root CMakeLists). If the file is missing (own
/// build without asset/presets), the start stays empty — not an error case.
[[nodiscard]] inline QString bundled()
{
    return QCoreApplication::applicationDirPath() +
           QStringLiteral("/presets/avs/EyeCandy2/02_flowers.avs");
}

[[nodiscard]] inline QString savedPath()
{
    return QSettings().value(key()).toString();
}

/// Record the running preset. Empty (new chain without a name) changes
/// nothing: the most recently NAMED preset stays for the next start.
inline void savePath(const QString& filePath)
{
    if (filePath.isEmpty()) return;
    QSettings().setValue(key(), PresetLists::normal(filePath));
}

/// What the start begins with: the saved one — otherwise what the Effect Browser
/// had remembered before S93 — otherwise `defaultValue`. What no longer exists does
/// not count. Empty = nothing to load.
[[nodiscard]] inline QString select(const QString& defaultValue)
{
    QSettings settings;
    for (const QString& filePath : {settings.value(key()).toString(),
                                settings.value(oldKey()).toString(), defaultValue})
        if (!filePath.isEmpty() && QFileInfo::exists(filePath)) return filePath;
    return {};
}

/// Start a preset via the load path of its extension — without confirmation: at
/// startup there is nothing unsaved yet.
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
