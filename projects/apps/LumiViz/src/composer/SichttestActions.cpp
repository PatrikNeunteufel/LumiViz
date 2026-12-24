/**
 * @file SichttestAktionen.cpp
 * @brief Composer: die Aktionen der Sichttest-Steuerung (Konzept §12.2 Naht N21)
 */

#include "composer/SichttestActions.hpp"

#include "UI/widgets/VisualizerWidget.hpp"
#include "composer/ComposerPanel.hpp"
#include "composer/Session.hpp"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QStringList>

namespace lumi::composer
{

namespace sichttestaction
{

using lumi::sichttest::Result;
using lumi::sichttest::errorText;
using lumi::sichttest::ok;
using lumi::sichttest::invalid;

ComposerPanel* panelFor(VisualizerWidget& host)
{
    ComposerPanel* panel = nullptr;
    if (QWidget* top = host.window()) panel = top->findChild<ComposerPanel*>();
    if (panel == nullptr)
    {
        // abgedockt ist das Panel sein eigenes Fenster
        const QWidgetList all = QApplication::topLevelWidgets();
        for (QWidget* w : all)
        {
            panel = qobject_cast<ComposerPanel*>(w);
            if (panel == nullptr) panel = w->findChild<ComposerPanel*>();
            if (panel != nullptr) break;
        }
    }
    // ein Panel, das noch nie gezeigt wurde, kennt sein Fenster noch nicht
    if (panel != nullptr) panel->setVisualizerWindow(&host);
    return panel;
}

Result loadCompositionAction(VisualizerWidget& host, const QString& root, const QJsonObject& arguments)
{
    QString spec = arguments.value(QStringLiteral("datei")).toString();
    if (spec.isEmpty()) spec = arguments.value(QStringLiteral("wert")).toString();
    if (spec.trimmed().isEmpty()) return invalid(QStringLiteral("Argument datei=<path> is missing."));
    const QString file = lumi::sichttest::resolve(spec, root);
    if (file.isEmpty())
        return invalid(QStringLiteral("File not found: %1 (relative paths start at %2)")
                             .arg(QDir::toNativeSeparators(spec), QDir::toNativeSeparators(root)));

    (void)panelFor(host);  // das Panel folgt der Sitzung, auch wenn es noch nie gezeigt wurde
    Session& session = Session::forWidget(host);
    QStringList report;
    if (!session.load(file, &report))
        return errorText(QStringLiteral("Could not load the composition: %1")
                          .arg(QDir::toNativeSeparators(file)));
    if (Session::sichttestPlaysAfterLoad()) session.play();  // schaltet den Composer ein
    return ok(report.isEmpty()
                  ? QString()
                  : QStringLiteral("Loaded with remarks: %1").arg(report.join(QStringLiteral(" | "))));
}

Result composer(VisualizerWidget& host, const QJsonObject& arguments)
{
    const std::optional<bool> an = lumi::sichttest::onOrOff(arguments);
    if (!an.has_value()) return invalid(QStringLiteral("Expected: composer an|aus"));
    Session& session = Session::forWidget(host);
    if (*an && !session.loaded()) return errorText(QStringLiteral("No composition is loaded."));
    session.setAn(*an);
    if (session.an() != *an)
        return errorText(QStringLiteral("The Composer could not be switched %1.")
                          .arg(*an ? QStringLiteral("on") : QStringLiteral("off")));
    return ok();
}

Result edit(VisualizerWidget& host, const QJsonObject& arguments)
{
    const std::optional<bool> an = lumi::sichttest::onOrOff(arguments);
    if (!an.has_value()) return invalid(QStringLiteral("Expected: edit an|aus"));
    ComposerPanel* panel = panelFor(host);
    if (panel == nullptr) return errorText(QStringLiteral("There is no Composer panel."));
    panel->setEditing(*an);
    return ok();
}

Result fit(VisualizerWidget& host)
{
    ComposerPanel* panel = panelFor(host);
    if (panel == nullptr) return errorText(QStringLiteral("There is no Composer panel."));
    panel->timeline()->resetZoom();
    return ok();
}

Result closeCompositionAction(VisualizerWidget& host)
{
    (void)panelFor(host);
    if (Session* session = Session::find(host)) session->unload();
    return ok();
}

Result playheadAction(VisualizerWidget& host, const QJsonObject& arguments)
{
    const std::optional<qint64> time =
        lumi::sichttest::timeMs(lumi::sichttest::argument(arguments, QStringLiteral("zeit")));
    if (!time.has_value()) return invalid(QStringLiteral("Expected: abspielmarke zeit=<m:ss>"));
    Session& session = Session::forWidget(host);
    if (!session.loaded()) return errorText(QStringLiteral("No composition is loaded."));
    session.jumpTo(*time);
    return *time > session.lengthMs()
               ? ok(QStringLiteral("The composition ends at %1; the playhead stands there.")
                        .arg(ComposerPanel::timeText(session.lengthMs())))
               : ok();
}

Result playback(VisualizerWidget& host, const QJsonObject& arguments)
{
    const QString was = lumi::sichttest::argument(arguments, QStringLiteral("wert")).toLower();
    Session& session = Session::forWidget(host);
    if (was == QLatin1String("start"))
    {
        if (!session.loaded()) return errorText(QStringLiteral("No composition is loaded."));
        session.play();
        return session.running() ? ok() : errorText(QStringLiteral("The composition does not play."));
    }
    if (was == QLatin1String("pause"))
    {
        session.pause();
        return ok();
    }
    if (was == QLatin1String("stopp") || was == QLatin1String("stop"))
    {
        session.stop();
        return ok();
    }
    return invalid(QStringLiteral("Expected: wiedergabe start|pause|stopp"));
}

Result loop(VisualizerWidget& host, const QJsonObject& arguments)
{
    const std::optional<bool> an = lumi::sichttest::onOrOff(arguments);
    if (!an.has_value()) return invalid(QStringLiteral("Expected: schleife an|aus"));
    (void)panelFor(host);
    Session::forWidget(host).setLoop(*an);
    return ok();
}

Result syncChain(VisualizerWidget& host, const QJsonObject& arguments)
{
    const std::optional<bool> an = lumi::sichttest::onOrOff(arguments);
    if (!an.has_value()) return invalid(QStringLiteral("Expected: sync_kette an|aus"));
    (void)panelFor(host);
    Session::forWidget(host).setSync(*an);
    return ok();
}

}  // namespace sichttestaktion

void registerSichttestActions(lumi::sichttest::Connector& connector, VisualizerWidget& host)
{
    using lumi::sichttest::Result;
    const QPointer<VisualizerWidget> target(&host);
    const QString root = connector.root();
    const auto withoutWindow = [] {
        return lumi::sichttest::errorText(QStringLiteral("The visualizer window is gone."));
    };

    connector.action(
        QStringLiteral("komposition_laden"),
        QStringLiteral("Loads a composition (.lvcomp) into the Composer, without any dialog"),
        QStringLiteral("datei=<path>"),
        [target, root, withoutWindow](const QJsonObject& arguments) -> Result {
            return target != nullptr ? sichttestaction::loadCompositionAction(*target, root, arguments)
                                   : withoutWindow();
        },
        lumi::sichttest::AsksFirst);
    connector.action(QStringLiteral("composer"), QStringLiteral("Switch Composer on"),
                     QStringLiteral("an|aus"),
                     [target, withoutWindow](const QJsonObject& arguments) -> Result {
                         return target != nullptr ? sichttestaction::composer(*target, arguments)
                                                : withoutWindow();
                     });
    connector.action(QStringLiteral("edit"), QStringLiteral("Switch Edit of the Composer panel"),
                     QStringLiteral("an|aus"),
                     [target, withoutWindow](const QJsonObject& arguments) -> Result {
                         return target != nullptr ? sichttestaction::edit(*target, arguments)
                                                : withoutWindow();
                     });
    connector.action(QStringLiteral("fit"),
                     QStringLiteral("Button Fit: whole length, rows at normal height"), QString(),
                     [target, withoutWindow](const QJsonObject&) -> Result {
                         return target != nullptr ? sichttestaction::fit(*target) : withoutWindow();
                     });

    // --- die weiteren Schalter und der Transport (S105)
    using WithSession = Result (*)(VisualizerWidget&, const QJsonObject&);
    const auto notify = [&connector, target, withoutWindow](const char* name, const char* description,
                                                        const char* parameter, WithSession action) {
        connector.action(QString::fromLatin1(name), QString::fromLatin1(description),
                         QString::fromLatin1(parameter),
                         [target, withoutWindow, action](const QJsonObject& arguments) -> Result {
                             return target != nullptr ? action(*target, arguments) : withoutWindow();
                         });
    };
    notify("abspielmarke", "Moves the playhead of the Composer", "zeit=<m:ss>",
          &sichttestaction::playheadAction);
    notify("wiedergabe", "Transport of the Composer", "start|pause|stopp", &sichttestaction::playback);
    notify("schleife", "Switch Loop of the Composer", "an|aus", &sichttestaction::loop);
    notify("sync_kette", "Switch Sync on Effect Chain", "an|aus", &sichttestaction::syncChain);
    connector.action(
        QStringLiteral("komposition_schliessen"),
        QStringLiteral("Switches the Composer off and removes the composition, without any dialog"),
        QString(),
        [target, withoutWindow](const QJsonObject&) -> Result {
            return target != nullptr ? sichttestaction::closeCompositionAction(*target) : withoutWindow();
        },
        lumi::sichttest::AsksFirst | lumi::sichttest::FirstRunOnly);
}

}  // namespace lumi::composer
