/**
 * @file AppActions.cpp
 * @brief Sichttest control: panels, karaoke layer, playlist and player
 *        (concept §12.2 seam N20)
 */

#include "sichttest/AppActions.hpp"

#include "UI/panels/KaraokePanel.hpp"
#include "UI/panels/PanelBase.hpp"
#include "UI/widgets/VisualizerWidget.hpp"
#include "audio/IAudioPlayer.hpp"
#include "audio/IPlaylist.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "services/events/UIEvents.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"

#include <DockWidget.h>

#include <QApplication>
#include <QDir>
#include <QFileInfo>

#include <string>
#include <QPointer>
#include <QStringList>

namespace lumi::sichttest
{

namespace appaction
{

Result showPanel(const QJsonObject& arguments)
{
    const QString name = argument(arguments, QStringLiteral("name"));
    if (name.isEmpty()) return invalid(QStringLiteral("Expected: panel_zeigen name=<id or title>"));

    PanelBase* found = nullptr;
    QStringList ids;
    const QWidgetList all = QApplication::topLevelWidgets();
    for (QWidget* top : all)
    {
        QList<PanelBase*> panels = top->findChildren<PanelBase*>();
        if (auto* self = qobject_cast<PanelBase*>(top)) panels.prepend(self);
        for (PanelBase* panel : panels)
        {
            ids << panel->panelId();
            if (found == nullptr && (panel->panelId().compare(name, Qt::CaseInsensitive) == 0 ||
                                        panel->panelTitle().compare(name, Qt::CaseInsensitive) == 0))
                found = panel;
        }
    }
    if (found == nullptr)
    {
        ids.removeDuplicates();
        ids.sort();
        return errorText(QStringLiteral("No panel named '%1'. Known: %2")
                          .arg(name, ids.join(QStringLiteral(", "))));
    }
    // the dock that contains the panel (also under a scroll area)
    ads::CDockWidget* dock = nullptr;
    for (QWidget* w = found; w != nullptr && dock == nullptr; w = w->parentWidget())
        dock = qobject_cast<ads::CDockWidget*>(w);
    if (dock == nullptr)
        return errorText(QStringLiteral("The panel '%1' is not docked.").arg(found->panelId()));
    dock->toggleView(true);
    dock->raise();
    return ok();
}

Result loadPreset(VisualizerWidget& mainWindow, const QString& root, const QJsonObject& arguments)
{
    const QString spec = argument(arguments, QStringLiteral("datei"));
    if (spec.isEmpty()) return invalid(QStringLiteral("Argument datei=<path> is missing."));
    const QString file = resolve(spec, root);
    if (file.isEmpty())
        return invalid(QStringLiteral("File not found: %1 (relative paths start at %2)")
                             .arg(QDir::toNativeSeparators(spec), QDir::toNativeSeparators(root)));
    auto* bus = mainWindow.serviceContainer().tryResolve<IEventBus>();
    if (bus == nullptr) return errorText(QStringLiteral("There is no event bus."));

    // Every extension via its loading path; the tester has already asked the question about
    // the unsaved chain (`confirmed`).
    const QString extension = QFileInfo(file).suffix().toLower();
    const std::string filePath = file.toStdString();
    if (extension == QLatin1String("avs"))
        bus->publish(ImportAvsPresetEvent{filePath, true});
    else if (extension == QLatin1String("milk"))
        bus->publish(ImportMilkPresetEvent{filePath, true});
    else if (extension == QLatin1String("lvfx") || extension == QLatin1String("lvfx2"))
        bus->publish(LoadEffectChainEvent{filePath, true});
    else
        return invalid(QStringLiteral("Not a preset (.avs, .milk, .lvfx, .lvfx2): %1")
                             .arg(QDir::toNativeSeparators(file)));
    return ok();
}

Result karaoke(VisualizerWidget& mainWindow, const QJsonObject& arguments)
{
    const std::optional<bool> on = onOrOff(arguments);
    if (!on.has_value()) return invalid(QStringLiteral("Expected: karaoke an|aus"));
    KaraokePanel::setKaraokeOn(mainWindow.serviceContainer().tryResolve<IEventBus>(), *on);
    return ok();
}

Result loadKaraoke(VisualizerWidget& mainWindow, const QString& root, const QJsonObject& arguments)
{
    const QString spec = argument(arguments, QStringLiteral("datei"));
    if (spec.isEmpty()) return invalid(QStringLiteral("Argument datei=<path> is missing."));
    const QString file = resolve(spec, root);
    if (file.isEmpty())
        return invalid(QStringLiteral("File not found: %1 (relative paths start at %2)")
                             .arg(QDir::toNativeSeparators(spec), QDir::toNativeSeparators(root)));
    auto* host = dynamic_cast<MultiEffectVisualizer*>(mainWindow.visualizer());
    if (host == nullptr)
        return errorText(QStringLiteral("The karaoke layer works with the \"Multi Effect\" visualizer."));
    const KaraokePanel::Target target{host, &mainWindow.renderMutex(), mainWindow.serviceContainer().tryResolve<IEventBus>(),
                                  mainWindow.window()};
    QStringList report;
    if (!KaraokePanel::loadAndShowKaraokeFile(target, file, &report))
        return errorText(QStringLiteral("Could not load %1: %2")
                          .arg(QDir::toNativeSeparators(file), report.join(QStringLiteral(" | "))));
    return ok(report.isEmpty()
                  ? QString()
                  : QStringLiteral("Loaded with remarks: %1").arg(report.join(QStringLiteral(" | "))));
}

Result loadTitle(VisualizerWidget& mainWindow, const QString& root, const QJsonObject& arguments)
{
    const QString spec = argument(arguments, QStringLiteral("datei"));
    if (spec.isEmpty()) return invalid(QStringLiteral("Argument datei=<path> is missing."));
    const QString file = resolve(spec, root);
    if (file.isEmpty())
        return invalid(QStringLiteral("File not found: %1 (relative paths start at %2)")
                             .arg(QDir::toNativeSeparators(spec), QDir::toNativeSeparators(root)));
    auto* playlist = mainWindow.serviceContainer().tryResolve<IPlaylist>();
    if (playlist == nullptr) return errorText(QStringLiteral("There is no playlist."));
    int slot = playlist->indexOf(file);
    if (slot < 0) slot = playlist->addTrack(file);
    if (slot < 0)
        return errorText(QStringLiteral("The playlist did not take %1.").arg(QDir::toNativeSeparators(file)));

    const QString play = arguments.value(QStringLiteral("spielen")).toString().trimmed().toLower();
    if (play == QLatin1String("ja"))
    {
        auto* audioPlayer = mainWindow.serviceContainer().tryResolve<IAudioPlayer>();
        if (audioPlayer == nullptr) return errorText(QStringLiteral("There is no player."));
        if (!audioPlayer->playIndex(slot))
            return errorText(QStringLiteral("The player could not start %1.")
                              .arg(QDir::toNativeSeparators(file)));
    }
    else if (!play.isEmpty() && play != QLatin1String("nein"))
    {
        return invalid(QStringLiteral("Expected: spielen=ja|nein"));
    }
    return ok();
}

Result player(VisualizerWidget& mainWindow, const QJsonObject& arguments)
{
    const QString what = argument(arguments, QStringLiteral("value")).toLower();
    auto* audioPlayer = mainWindow.serviceContainer().tryResolve<IAudioPlayer>();
    if (audioPlayer == nullptr) return errorText(QStringLiteral("There is no player."));
    if (what == QLatin1String("start"))
    {
        if (!audioPlayer->hasTrack()) return errorText(QStringLiteral("The player has no track."));
        audioPlayer->play();
        return ok();
    }
    if (what == QLatin1String("pause"))
    {
        audioPlayer->pause();
        return ok();
    }
    if (what == QLatin1String("stopp") || what == QLatin1String("stop"))
    {
        audioPlayer->stop();
        return ok();
    }
    return invalid(QStringLiteral("Expected: player start|pause|stopp"));
}

}  // namespace appaction

void registerAppActions(Connector& connector, VisualizerWidget& mainWindow)
{
    const QPointer<VisualizerWidget> target(&mainWindow);
    const QString root = connector.root();
    const auto withoutWindow = [] { return errorText(QStringLiteral("The visualizer window is gone.")); };

    connector.action(QStringLiteral("panel_zeigen"), QStringLiteral("Opens a panel and brings it to the front"),
                     QStringLiteral("name=<id or title>"),
                     [](const QJsonObject& arguments) { return appaction::showPanel(arguments); });
    connector.action(
        QStringLiteral("preset_laden"),
        QStringLiteral("Loads a preset (.avs, .milk, .lvfx, .lvfx2) into the effect chain, without asking about unsaved changes"),
        QStringLiteral("datei=<path>"),
        [target, root, withoutWindow](const QJsonObject& arguments) -> Result {
            return target != nullptr ? appaction::loadPreset(*target, root, arguments) : withoutWindow();
        },
        AsksFirst);
    connector.action(QStringLiteral("karaoke"), QStringLiteral("Switch Karaoke on"), QStringLiteral("an|aus"),
                     [target, withoutWindow](const QJsonObject& arguments) -> Result {
                         return target != nullptr ? appaction::karaoke(*target, arguments) : withoutWindow();
                     });
    connector.action(
        QStringLiteral("karaoke_laden"),
        QStringLiteral("Loads a karaoke preset (.lvkar) into the karaoke layer and switches it on, without any dialog"),
        QStringLiteral("datei=<path>"),
        [target, root, withoutWindow](const QJsonObject& arguments) -> Result {
            return target != nullptr ? appaction::loadKaraoke(*target, root, arguments) : withoutWindow();
        },
        AsksFirst);
    connector.action(QStringLiteral("titel_laden"), QStringLiteral("Puts a track into the playlist, optionally plays it"),
                     QStringLiteral("datei=<path> [spielen=ja]"),
                     [target, root, withoutWindow](const QJsonObject& arguments) -> Result {
                         return target != nullptr ? appaction::loadTitle(*target, root, arguments)
                                                : withoutWindow();
                     });
    connector.action(QStringLiteral("player"), QStringLiteral("Transport of the player"),
                     QStringLiteral("start|pause|stopp"),
                     [target, withoutWindow](const QJsonObject& arguments) -> Result {
                         return target != nullptr ? appaction::player(*target, arguments) : withoutWindow();
                     });
}

}  // namespace lumi::sichttest
