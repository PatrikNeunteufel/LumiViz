/**
 * @file SichttestAktionen.cpp
 * @brief Composer: die Aktionen der Sichttest-Steuerung (Konzept §12.2 Naht N21)
 */

#include "composer/SichttestAktionen.hpp"

#include "UI/widgets/VisualizerWidget.hpp"
#include "composer/ComposerPanel.hpp"
#include "composer/Sitzung.hpp"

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

ComposerPanel* panelFuer(VisualizerWidget& fenster)
{
    ComposerPanel* panel = nullptr;
    if (QWidget* oben = fenster.window()) panel = oben->findChild<ComposerPanel*>();
    if (panel == nullptr)
    {
        // abgedockt ist das Panel sein eigenes Fenster
        const QWidgetList alle = QApplication::topLevelWidgets();
        for (QWidget* w : alle)
        {
            panel = qobject_cast<ComposerPanel*>(w);
            if (panel == nullptr) panel = w->findChild<ComposerPanel*>();
            if (panel != nullptr) break;
        }
    }
    // ein Panel, das noch nie gezeigt wurde, kennt sein Fenster noch nicht
    if (panel != nullptr) panel->setFenster(&fenster);
    return panel;
}

Result kompositionLaden(VisualizerWidget& fenster, const QString& root, const QJsonObject& argumente)
{
    QString angabe = argumente.value(QStringLiteral("datei")).toString();
    if (angabe.isEmpty()) angabe = argumente.value(QStringLiteral("wert")).toString();
    if (angabe.trimmed().isEmpty()) return invalid(QStringLiteral("Argument datei=<path> is missing."));
    const QString datei = lumi::sichttest::resolve(angabe, root);
    if (datei.isEmpty())
        return invalid(QStringLiteral("File not found: %1 (relative paths start at %2)")
                             .arg(QDir::toNativeSeparators(angabe), QDir::toNativeSeparators(root)));

    (void)panelFuer(fenster);  // das Panel folgt der Sitzung, auch wenn es noch nie gezeigt wurde
    Sitzung& sitzung = Sitzung::fuer(fenster);
    QStringList bericht;
    if (!sitzung.lade(datei, &bericht))
        return errorText(QStringLiteral("Could not load the composition: %1")
                          .arg(QDir::toNativeSeparators(datei)));
    if (Sitzung::sichttestSpieltNachLaden()) sitzung.spiele();  // schaltet den Composer ein
    return ok(bericht.isEmpty()
                  ? QString()
                  : QStringLiteral("Loaded with remarks: %1").arg(bericht.join(QStringLiteral(" | "))));
}

Result composer(VisualizerWidget& fenster, const QJsonObject& argumente)
{
    const std::optional<bool> an = lumi::sichttest::onOrOff(argumente);
    if (!an.has_value()) return invalid(QStringLiteral("Expected: composer an|aus"));
    Sitzung& sitzung = Sitzung::fuer(fenster);
    if (*an && !sitzung.geladen()) return errorText(QStringLiteral("No composition is loaded."));
    sitzung.setAn(*an);
    if (sitzung.an() != *an)
        return errorText(QStringLiteral("The Composer could not be switched %1.")
                          .arg(*an ? QStringLiteral("on") : QStringLiteral("off")));
    return ok();
}

Result edit(VisualizerWidget& fenster, const QJsonObject& argumente)
{
    const std::optional<bool> an = lumi::sichttest::onOrOff(argumente);
    if (!an.has_value()) return invalid(QStringLiteral("Expected: edit an|aus"));
    ComposerPanel* panel = panelFuer(fenster);
    if (panel == nullptr) return errorText(QStringLiteral("There is no Composer panel."));
    panel->setBearbeiten(*an);
    return ok();
}

Result fit(VisualizerWidget& fenster)
{
    ComposerPanel* panel = panelFuer(fenster);
    if (panel == nullptr) return errorText(QStringLiteral("There is no Composer panel."));
    panel->zeitachse()->setzeZoomZurueck();
    return ok();
}

Result kompositionSchliessen(VisualizerWidget& fenster)
{
    (void)panelFuer(fenster);
    if (Sitzung* sitzung = Sitzung::finde(fenster)) sitzung->entlade();
    return ok();
}

Result abspielmarke(VisualizerWidget& fenster, const QJsonObject& argumente)
{
    const std::optional<qint64> zeit =
        lumi::sichttest::timeMs(lumi::sichttest::argument(argumente, QStringLiteral("zeit")));
    if (!zeit.has_value()) return invalid(QStringLiteral("Expected: abspielmarke zeit=<m:ss>"));
    Sitzung& sitzung = Sitzung::fuer(fenster);
    if (!sitzung.geladen()) return errorText(QStringLiteral("No composition is loaded."));
    sitzung.springe(*zeit);
    return *zeit > sitzung.laengeMs()
               ? ok(QStringLiteral("The composition ends at %1; the playhead stands there.")
                        .arg(ComposerPanel::zeitText(sitzung.laengeMs())))
               : ok();
}

Result wiedergabe(VisualizerWidget& fenster, const QJsonObject& argumente)
{
    const QString was = lumi::sichttest::argument(argumente, QStringLiteral("wert")).toLower();
    Sitzung& sitzung = Sitzung::fuer(fenster);
    if (was == QLatin1String("start"))
    {
        if (!sitzung.geladen()) return errorText(QStringLiteral("No composition is loaded."));
        sitzung.spiele();
        return sitzung.laeuft() ? ok() : errorText(QStringLiteral("The composition does not play."));
    }
    if (was == QLatin1String("pause"))
    {
        sitzung.pausiere();
        return ok();
    }
    if (was == QLatin1String("stopp") || was == QLatin1String("stop"))
    {
        sitzung.stoppe();
        return ok();
    }
    return invalid(QStringLiteral("Expected: wiedergabe start|pause|stopp"));
}

Result schleife(VisualizerWidget& fenster, const QJsonObject& argumente)
{
    const std::optional<bool> an = lumi::sichttest::onOrOff(argumente);
    if (!an.has_value()) return invalid(QStringLiteral("Expected: schleife an|aus"));
    (void)panelFuer(fenster);
    Sitzung::fuer(fenster).setSchleife(*an);
    return ok();
}

Result syncKette(VisualizerWidget& fenster, const QJsonObject& argumente)
{
    const std::optional<bool> an = lumi::sichttest::onOrOff(argumente);
    if (!an.has_value()) return invalid(QStringLiteral("Expected: sync_kette an|aus"));
    (void)panelFuer(fenster);
    Sitzung::fuer(fenster).setSync(*an);
    return ok();
}

}  // namespace sichttestaktion

void meldeSichttestAktionen(lumi::sichttest::Connector& anbindung, VisualizerWidget& fenster)
{
    using lumi::sichttest::Result;
    const QPointer<VisualizerWidget> ziel(&fenster);
    const QString root = anbindung.root();
    const auto ohneFenster = [] {
        return lumi::sichttest::errorText(QStringLiteral("The visualizer window is gone."));
    };

    anbindung.action(
        QStringLiteral("komposition_laden"),
        QStringLiteral("Loads a composition (.lvcomp) into the Composer, without any dialog"),
        QStringLiteral("datei=<path>"),
        [ziel, root, ohneFenster](const QJsonObject& argumente) -> Result {
            return ziel != nullptr ? sichttestaction::kompositionLaden(*ziel, root, argumente)
                                   : ohneFenster();
        },
        lumi::sichttest::AsksFirst);
    anbindung.action(QStringLiteral("composer"), QStringLiteral("Switch Composer on"),
                     QStringLiteral("an|aus"),
                     [ziel, ohneFenster](const QJsonObject& argumente) -> Result {
                         return ziel != nullptr ? sichttestaction::composer(*ziel, argumente)
                                                : ohneFenster();
                     });
    anbindung.action(QStringLiteral("edit"), QStringLiteral("Switch Edit of the Composer panel"),
                     QStringLiteral("an|aus"),
                     [ziel, ohneFenster](const QJsonObject& argumente) -> Result {
                         return ziel != nullptr ? sichttestaction::edit(*ziel, argumente)
                                                : ohneFenster();
                     });
    anbindung.action(QStringLiteral("fit"),
                     QStringLiteral("Button Fit: whole length, rows at normal height"), QString(),
                     [ziel, ohneFenster](const QJsonObject&) -> Result {
                         return ziel != nullptr ? sichttestaction::fit(*ziel) : ohneFenster();
                     });

    // --- die weiteren Schalter und der Transport (S105)
    using Mit = Result (*)(VisualizerWidget&, const QJsonObject&);
    const auto melde = [&anbindung, ziel, ohneFenster](const char* name, const char* beschreibung,
                                                        const char* parameter, Mit aktion) {
        anbindung.action(QString::fromLatin1(name), QString::fromLatin1(beschreibung),
                         QString::fromLatin1(parameter),
                         [ziel, ohneFenster, aktion](const QJsonObject& argumente) -> Result {
                             return ziel != nullptr ? aktion(*ziel, argumente) : ohneFenster();
                         });
    };
    melde("abspielmarke", "Moves the playhead of the Composer", "zeit=<m:ss>",
          &sichttestaction::abspielmarke);
    melde("wiedergabe", "Transport of the Composer", "start|pause|stopp", &sichttestaction::wiedergabe);
    melde("schleife", "Switch Loop of the Composer", "an|aus", &sichttestaction::schleife);
    melde("sync_kette", "Switch Sync on Effect Chain", "an|aus", &sichttestaction::syncKette);
    anbindung.action(
        QStringLiteral("komposition_schliessen"),
        QStringLiteral("Switches the Composer off and removes the composition, without any dialog"),
        QString(),
        [ziel, ohneFenster](const QJsonObject&) -> Result {
            return ziel != nullptr ? sichttestaction::kompositionSchliessen(*ziel) : ohneFenster();
        },
        lumi::sichttest::AsksFirst | lumi::sichttest::FirstRunOnly);
}

}  // namespace lumi::composer
