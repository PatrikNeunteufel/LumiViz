/**
 * @file SichttestActions.cpp
 * @brief Loop: the actions of the Sichttest control in the Loop panel
 */

#include "loop/SichttestActions.hpp"

#include "loop/ComposerQueries.hpp"
#include "loop/LoopPanel.hpp"

#include <QApplication>
#include <QDir>
#include <QStringList>

namespace lumi::loop
{

namespace sichttestaction
{

using lumi::sichttest::Result;
using lumi::sichttest::errorText;
using lumi::sichttest::ok;
using lumi::sichttest::invalid;

Result loadLoop(LoopPanel& panel, const QString& root, const QJsonObject& arguments)
{
    const QString spec = lumi::sichttest::argument(arguments, QStringLiteral("datei"));
    if (spec.isEmpty()) return invalid(QStringLiteral("Argument datei=<path> is missing."));
    const QString file = lumi::sichttest::resolve(spec, root);
    if (file.isEmpty())
        return invalid(QStringLiteral("File not found: %1 (relative paths start at %2)")
                             .arg(QDir::toNativeSeparators(spec), QDir::toNativeSeparators(root)));
    panel.stop();  // every section starts in the same state: nothing is playing
    if (!panel.load(file))
        return errorText(QStringLiteral("Not a loop file: %1").arg(QDir::toNativeSeparators(file)));
    return ok();
}

Result playback(LoopPanel& panel, const QJsonObject& arguments)
{
    const QString what = lumi::sichttest::argument(arguments, QStringLiteral("value")).toLower();
    if (what == QLatin1String("start"))
    {
        if (!panel.loaded()) return errorText(QStringLiteral("No loop is loaded."));
        if (composerLeadsAudio())
            return errorText(QStringLiteral("The Composer has the sound; the Loop panel cannot play."));
        if (!panel.play()) return errorText(QStringLiteral("The loop could not start (no audio engine or no mixer)."));
        return ok();
    }
    if (what == QLatin1String("stopp") || what == QLatin1String("stop"))
    {
        panel.stop();
        return ok();
    }
    return invalid(QStringLiteral("Expected: loop_wiedergabe start|stopp"));
}

Result editor(LoopPanel& panel, const QJsonObject& arguments, bool showWindow)
{
    const QString basis = lumi::sichttest::argument(arguments, QStringLiteral("basis"));
    if (basis.isEmpty()) return invalid(QStringLiteral("Expected: loop_editor basis=<name>"));
    if (!panel.loaded()) return errorText(QStringLiteral("No loop is loaded."));
    if (panel.openEditor(basis, showWindow)) return ok();
    QStringList names;
    for (const Pattern& pattern : panel.loop().pattern) names << pattern.name;
    return errorText(QStringLiteral("No base named '%1'. Known: %2").arg(basis, names.join(QStringLiteral(", "))));
}

LoopPanel* panel()
{
    const QWidgetList all = QApplication::topLevelWidgets();
    for (QWidget* top : all)
    {
        if (auto* self = qobject_cast<LoopPanel*>(top)) return self;
        if (auto* inner = top->findChild<LoopPanel*>()) return inner;
    }
    return nullptr;
}

}  // namespace sichttestaction

void registerSichttestActions(lumi::sichttest::Connector& connector)
{
    using lumi::sichttest::Result;
    const QString root = connector.root();
    // the panel is looked up on every call: it may be created later than the registration
    const auto withPanel = [](const auto& tu) -> Result {
        LoopPanel* panel = sichttestaction::panel();
        return panel != nullptr ? tu(*panel) : lumi::sichttest::errorText(QStringLiteral("There is no Loop panel."));
    };

    connector.action(
        QStringLiteral("loop_laden"),
        QStringLiteral("Loads a loop (.lvloop) into the Loop panel and stops it, without asking about unsaved changes"),
        QStringLiteral("datei=<path>"),
        [root, withPanel](const QJsonObject& arguments) -> Result {
            return withPanel([&](LoopPanel& panel) { return sichttestaction::loadLoop(panel, root, arguments); });
        },
        lumi::sichttest::AsksFirst);
    connector.action(QStringLiteral("loop_wiedergabe"), QStringLiteral("Play and Stop of the Loop panel"),
                     QStringLiteral("start|stopp"), [withPanel](const QJsonObject& arguments) -> Result {
                         return withPanel([&](LoopPanel& panel) { return sichttestaction::playback(panel, arguments); });
                     });
    connector.action(QStringLiteral("loop_editor"), QStringLiteral("Opens the editor of a base of the loaded loop (drum editor or instrument editor)"),
                     QStringLiteral("basis=<name>"), [withPanel](const QJsonObject& arguments) -> Result {
                         return withPanel([&](LoopPanel& panel) { return sichttestaction::editor(panel, arguments); });
                     });
}

}  // namespace lumi::loop
