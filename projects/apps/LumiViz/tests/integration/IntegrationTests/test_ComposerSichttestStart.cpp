/**
 ****************************************************************************************
 * @file   test_ComposerSichttestStart.cpp
 * @brief  Composer: die Aktionen unter „Vorbereiten" der Sichttests erreichen aus jedem
 *         wiederhergestellten Startzustand denselben Stand (S105, Beleg vor dem Bau der
 *         Sichttest-Steuerung)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Entscheid Patrik W1 (S104): `--testing` aendert den Start nicht — LumiViz stellt die
 * zuletzt geladene Komposition wieder her wie immer, erst danach laufen die Aktionen des
 * Testers. Dieser Test belegt, was daraus folgt: je Fall ein erster Lauf, der einen Stand
 * hinterlaesst (`Sitzung::sichereStand`, wie bei `aboutToQuit`), dann ein zweiter Lauf mit
 * neuem Fenster und neuem Panel, der ihn wiederherstellt (Naht N4) und danach die vier
 * Aktionen `komposition_laden`, `composer`, `edit`, `fit` ausfuehrt.
 *
 * Zwei Wege stehen nebeneinander: die Aktionen der Sichttest-Steuerung selbst
 * (`composer/SichttestAktionen`; `komposition_laden` haelt am Anfang — Entscheid Patrik
 * L1: a) und zum Vergleich `starteKomposition` (der Weg von File → Open Composition, er
 * spielt sofort ab). Dazu: Argumente und Fehler der Aktionen, die Einstellung zum
 * Abspielen, Schalter `--testing`, Root und Dateien. Die Probe der DLL (laden, anmelden,
 * mit dem Tester verbinden) startet `Sichttest.exe` und laeuft deshalb nur mit
 * `LUMIVIZ_SICHTTEST_PROBE=<Ordner mit LumiViz.exe>`.
 *
 * Nicht erfasst: das Preset der Effektkette, die Playlist und die Wiederaufnahme des
 * Players — sie gehoeren dem Hauptfenster, das dieser Test nicht baut.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestWindow.hpp"
#include "UI/panels/KaraokePanel.hpp"
#include "UI/widgets/VisualizerWidget.hpp"
#include "composer/AppConnection.hpp"
#include "composer/Editing.hpp"
#include "composer/ComposerPanel.hpp"
#include "composer/Composition.hpp"
#include "composer/SichttestActions.hpp"
#include "composer/Session.hpp"
#include "loop/SichttestActions.hpp"
#include "FakeTone.hpp"
#include "audio/IAudioPlayer.hpp"
#include "audio/IPlaylist.hpp"
#include "audio/Playlist.hpp"
#include "services/EventBus.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "services/events/UIEvents.hpp"
#include "sichttest/Connection.hpp"
#include "sichttest/AppActions.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"

#include <DockManager.h>
#include <DockWidget.h>

#include <QApplication>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QMainWindow>
#include <QMutexLocker>
#include <QPushButton>
#include <QSet>
#include <QSettings>
#include <QStringList>
#include <QTemporaryDir>
#include <QThread>

#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace lumi::composer;

namespace
{

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("ComposerSichttestStart"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

bool wait(const std::function<bool()>& condition, int maxMs = 8000)
{
    QElapsedTimer clock;
    clock.start();
    while (!condition())
    {
        if (clock.elapsed() > maxMs) return false;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(2);
    }
    return true;
}

QString templateValue(const char* name)
{
    return QDir::cleanPath(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath() +
                           QStringLiteral("/../../../../../../asset/sichttest/") +
                           QString::fromLatin1(name));
}

/// Ein Programmlauf, soweit der Composer ihn sieht: Fenster mit Render-Thread und Panel.
struct Run
{
    ServiceContainer services;
    VisualizerWidget widget;
    ComposerPanel panel;

    Run() : widget(services), panel(services)
    {
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 260);
        testwindow::placeWindow(panel);
        panel.show();
    }

    [[nodiscard]] bool isSteady()
    {
        return widget.hasVisualizer() && wait([&] { return widget.isVisible(); }) &&
               wait([&] { return panel.timeline()->width() > 400; });
    }
    [[nodiscard]] Session& session() { return Session::forWidget(widget); }
    [[nodiscard]] QCheckBox* checkBox(const char* name)
    {
        return panel.findChild<QCheckBox*>(QString::fromLatin1(name));
    }
};

enum class Path
{
    Open,  ///< `starteKomposition` — wie File → Open Composition (zum Vergleich)
    Load,    ///< die Aktionen der Sichttest-Steuerung — `komposition_laden` haelt am Anfang
};

/// Der Root des Projekts, wie ihn die Steuerung findet: ueber `.sichttest/sichttest.projekt.json`.
QString root()
{
    return lumi::sichttest::projectRoot(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath());
}

QJsonObject value(const char* text)
{
    return QJsonObject{{QStringLiteral("wert"), QString::fromLatin1(text)}};
}

/// So nennen die Listen die Vorlage: ab dem Root, mit den Trennzeichen von Windows.
const char* const kTemplateB = "asset\\sichttest\\composer_B_viele.lvcomp";

/// Die vier Aktionen in der Reihenfolge der Listen: Load..., Composer on, Edit, Fit.
bool prepare(Run& run, const QString& file, Path path, bool edit)
{
    using lumi::sichttest::Result;
    namespace action = lumi::composer::sichttestaction;
    if (path == Path::Open)
    {
        QStringList report;
        if (!startComposition(run.widget, file, &report) || !report.isEmpty()) return false;
        run.session().setAn(true);
        run.checkBox("composerEdit")->setChecked(edit);
        run.panel.timeline()->resetZoom();
        QCoreApplication::processEvents();
        return true;
    }
    const Result loaded = action::loadCompositionAction(
        run.widget, root(), QJsonObject{{QStringLiteral("datei"), QString::fromLatin1(kTemplateB)}});
    if (loaded.status != Result::Status::Ok || !loaded.text.isEmpty()) return false;
    if (action::composer(run.widget, value("an")).status != Result::Status::Ok) return false;
    if (action::edit(run.widget, value(edit ? "an" : "aus")).status != Result::Status::Ok) return false;
    if (action::fit(run.widget).status != Result::Status::Ok) return false;
    QCoreApplication::processEvents();
    return true;
}

/// Was die vier Aktionen bestimmen sollen. `mitLauf`: auch „laeuft" und die Stelle.
QStringList core(Run& run, const Composition& target, bool withPlayback)
{
    Session& s = run.session();
    const Timeline& axis = *run.panel.timeline();
    QStringList text{
        QStringLiteral("geladen=%1").arg(s.loaded()),
        QStringLiteral("datei=%1").arg(QFileInfo(s.file()).fileName()),
        QStringLiteral("wie die Datei=%1").arg(s.loaded() && same(s.composition(), target)),
        QStringLiteral("ungespeichert=%1").arg(s.unsaved()),
        QStringLiteral("Composer on=%1").arg(s.an()),
        QStringLiteral("Haken Composer on=%1").arg(run.checkBox("composerAn")->isChecked()),
        QStringLiteral("Haken Edit=%1").arg(run.checkBox("composerEdit")->isChecked()),
        QStringLiteral("Achse bearbeiten=%1").arg(axis.edit()),
        QStringLiteral("Zeit ganz=%1").arg(axis.showsWholeTime()),
        QStringLiteral("Zeilenhoehe=%1").arg(axis.rowPercent()),
        QStringLiteral("rollX=%1").arg(axis.rollX()),
        QStringLiteral("rollY=%1").arg(axis.rollY()),
        QStringLiteral("Auswahl=%1/%2").arg(axis.selectedChannel()).arg(axis.selectedClip()),
        QStringLiteral("Bindung=%1").arg(static_cast<int>(s.slur())),
    };
    if (withPlayback)
        text << QStringLiteral("laeuft=%1").arg(s.running())
             << QStringLiteral("stelle=%1").arg(s.positionMs());
    return text;
}

/// Ein erster Lauf und was er hinterlaesst.
struct Fall
{
    const char* name;
    std::function<void(Run&)> firstRun;  ///< leer = es gab keinen
    bool loop = false;
    bool sync = false;
    bool followPlayhead = true;
    bool openHolds = false;
    bool fileMissing = false;
};

}  // namespace

TEST_SUITE("ComposerSichttestStart")
{
    TEST_CASE("S105 Prepare: Load; Composer on; Edit; Fit lead from every start state to the same status")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        const QString templateB = templateValue("composer_B_viele.lvcomp");
        const QString templateA = templateValue("composer_A_kurz.lvcomp");
        REQUIRE_MESSAGE(QFileInfo::exists(templateB), templateB.toStdString());
        REQUIRE(QFileInfo::exists(templateA));
        Composition target;
        REQUIRE(loadComposition(templateB, target));
        target.sanitize();
        target.assignColors();  // wie `Sitzung::lade`

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString transientFile = dir.filePath(QStringLiteral("weg.lvcomp"));

        const std::vector<Fall> cases = {
            {"erster Start, nichts gemerkt", {}},
            {"dieselbe Vorlage lief, Resume aus", [&](Run& l) { REQUIRE(l.session().openFile(templateB)); }},
            {"andere Vorlage lief bei 0:25, Resume an",
             [&](Run& l) {
                 Session::setResume(true);
                 REQUIRE(l.session().openFile(templateA));
                 l.session().jumpTo(25000);
             }},
            {"dieselbe Vorlage angehalten bei 0:12, Resume an, Edit an, hineingezoomt",
             [&](Run& l) {
                 Session::setResume(true);
                 REQUIRE(l.session().openFile(templateB));
                 l.session().pause();
                 l.session().jumpTo(12000);
                 l.checkBox("composerEdit")->setChecked(true);
                 l.panel.timeline()->zoomTime(3.0, 300);
             }},
            {"Composer aus, Stelle 0:40, Resume an",
             [&](Run& l) {
                 Session::setResume(true);
                 REQUIRE(l.session().load(templateB));
                 l.session().jumpTo(40000);
             }},
            {"die gemerkte Datei gibt es nicht mehr",
             [&](Run& l) {
                 REQUIRE(QFile::copy(templateA, transientFile));
                 Session::setResume(true);
                 REQUIRE(l.session().openFile(transientFile));
             },
             false, false, true, false, true},
            {"Zeilenhoehe 250 %, Loop an, Sync an, Scroll with playhead aus",
             [&](Run& l) {
                 REQUIRE(l.session().openFile(templateB));
                 l.panel.timeline()->setRowPercent(250);
                 l.session().setLoop(true);
                 l.session().setSync(true);
                 Session::setFollowPlayheadOn(false);
             },
             true, true, false},
            {"Einstellung: Open Composition haelt am Anfang",
             [&](Run& l) {
                 Session::setOpenHolds(true);
                 REQUIRE(l.session().openFile(templateB));
             },
             false, false, true, true},
            {"am Ende schaltet der Composer sich aus, Resume an, lief",
             [&](Run& l) {
                 Session::setAtEnd(AtEnd::ComposerOff);
                 Session::setResume(true);
                 REQUIRE(l.session().openFile(templateA));
                 l.session().jumpTo(50000);
             }},
        };

        for (const Path path : {Path::Load, Path::Open})
        {
            const bool withPlayback = path == Path::Load;
            CAPTURE(withPlayback);
            QStringList first;       // der Stand nach Vorbereiten im ersten Fall
            QSet<QString> starts;   // die wiederhergestellten Staende, vor Vorbereiten

            for (const Fall& fall : cases)
            {
                const std::string fallName = fall.name;
                CAPTURE(fallName);
                QSettings().clear();
                QFile::remove(transientFile);

                if (fall.firstRun)
                {
                    Run before;
                    if (!before.isSteady())
                    {
                        MESSAGE("No visualizer or no visible window (headless?) — skipped");
                        return;
                    }
                    fall.firstRun(before);
                    QCoreApplication::processEvents();
                    before.session().saveState();  // wie bei aboutToQuit
                }
                if (fall.fileMissing) REQUIRE(QFile::remove(transientFile));

                // --- der Neustart: neues Fenster, neues Panel, Naht N4
                Run run;
                if (!run.isSteady())
                {
                    MESSAGE("No visualizer or no visible window (headless?) — skipped");
                    return;
                }
                const bool restored = restoreComposition(run.widget);
                QCoreApplication::processEvents();
                CHECK(restored == (static_cast<bool>(fall.firstRun) && !fall.fileMissing));
                starts.insert(
                    (core(run, target, false)
                     << QStringLiteral("laeuft=%1").arg(run.session().running())
                     << QStringLiteral("sekunde=%1").arg(run.session().positionMs() / 1000)
                     << QStringLiteral("loop=%1").arg(run.session().loop()))
                        .join(QLatin1Char('|')));

                // --- Vorbereiten
                REQUIRE(prepare(run, templateB, path, /*edit=*/false));
                const QStringList status = core(run, target, withPlayback);
                if (first.isEmpty()) first = status;
                CHECK_MESSAGE(status == first, status.join(QStringLiteral(" | ")).toStdString());

                // was die vier Aktionen NICHT anfassen: es kommt aus den Einstellungen durch
                CHECK(run.session().loop() == fall.loop);
                CHECK(run.session().sync() == fall.sync);
                CHECK(run.checkBox("composerScrollWithPlayhead")->isChecked() == fall.followPlayhead);

                if (path == Path::Load)
                {
                    // der Stand steht: angehalten am Anfang, auch eine halbe Sekunde spaeter
                    QElapsedTimer clock;
                    clock.start();
                    (void)wait([&] { return clock.elapsed() > 500; });
                    CHECK(core(run, target, true) == first);
                }
                else
                {
                    // der Weg von Open Composition spielt ab — ausser die Einstellung haelt
                    CHECK(run.session().running() == !fall.openHolds);
                    if (!fall.openHolds)
                        CHECK(wait([&] { return run.session().positionMs() > 300; }));
                }

                // --- in derselben Sitzung: ein Abschnitt davor hat alles verstellt
                {
                    Session& s = run.session();
                    run.checkBox("composerEdit")->setChecked(true);
                    Composition different = s.composition();
                    different.channels[0].clips[0].endMs -= 5000;
                    s.applyComposition(different);
                    CHECK(s.unsaved());
                    run.panel.timeline()->zoomTime(3.0, 300);
                    run.panel.timeline()->setRowPercent(200);
                    run.panel.timeline()->selectTotal();
                    s.play();
                    s.jumpTo(30000);
                    QCoreApplication::processEvents();
                    CHECK(core(run, target, withPlayback) != first);  // wirklich verstellt

                    REQUIRE(prepare(run, templateB, path, /*edit=*/false));
                    const QStringList again = core(run, target, withPlayback);
                    CHECK_MESSAGE(again == first, again.join(QStringLiteral(" | ")).toStdString());
                }
            }

            // die Faelle haben wirklich verschiedene Anfaenge geliefert (zweimal
            // „nichts geladen", zweimal „dieselbe Vorlage, Composer aus, am Anfang")
            CHECK(starts.size() == 7);
            MESSAGE("Path " << std::string(path == Path::Load ? "actions of the controller" : "startComposition") << ": "
                           << cases.size() << " cases, " << starts.size()
                           << " different starts, status after preparing: "
                           << first.join(QStringLiteral(" | ")).toStdString());
        }
    }

    TEST_CASE("S105 Controller: switch --testing; root of the project; files and an|aus")
    {
        using namespace lumi::sichttest;
        CHECK(requested({QStringLiteral("LumiViz.exe"), QStringLiteral("--testing")}));
        CHECK(requested({QStringLiteral("LumiViz.exe"), QStringLiteral("x.lvcomp"), QStringLiteral("--testing")}));
        CHECK_FALSE(requested({QStringLiteral("LumiViz.exe")}));
        CHECK_FALSE(requested({QStringLiteral("--testing")}));  // nur der Programmname
        CHECK_FALSE(requested({QStringLiteral("LumiViz.exe"), QStringLiteral("--testing2")}));

        // der Root: der Ordner ueber `.sichttest` — von dieser Datei aus und
        // von dort, wo die Exe der Sichttests liegt (tief unter out/build)
        const QString here = root();
        REQUIRE_FALSE(here.isEmpty());
        CHECK(QFileInfo(QDir(here).filePath(QStringLiteral(".sichttest/sichttest.projekt.json"))).isFile());
        CHECK(QFileInfo(QDir(here).filePath(QStringLiteral("Solution.json"))).isFile());
        CHECK(projectRoot(QDir(here).filePath(QStringLiteral("asset/sichttest/presets"))) == here);
        CHECK(projectRoot(QString()).isEmpty());
        CHECK(projectRoot(QDir::rootPath()).isEmpty());

        // Dateien: relativ ab dem Root, mit beiden Trennzeichen; absolut wie angegeben
        const QString target = QDir(here).filePath(QStringLiteral("asset/sichttest/composer_B_viele.lvcomp"));
        CHECK(resolve(QString::fromLatin1(kTemplateB), here) == target);
        CHECK(resolve(QStringLiteral("asset/sichttest/composer_B_viele.lvcomp"), here) == target);
        CHECK(resolve(target, QString()) == target);
        CHECK(resolve(QStringLiteral("asset/sichttest"), here).isEmpty());        // ein Ordner
        CHECK(resolve(QStringLiteral("asset/sichttest/gibt_es_nicht.lvcomp"), here).isEmpty());
        CHECK(resolve(QString::fromLatin1(kTemplateB), QString()).isEmpty());      // relativ ohne Root
        CHECK(resolve(QStringLiteral("  "), here).isEmpty());

        CHECK(onOrOff(value("an")) == std::optional<bool>(true));
        CHECK(onOrOff(value("aus")) == std::optional<bool>(false));
        CHECK(onOrOff(value(" AN ")) == std::optional<bool>(true));
        CHECK_FALSE(onOrOff(value("vielleicht")).has_value());
        CHECK_FALSE(onOrOff(QJsonObject{}).has_value());

        // Zeiten, wie die Listen sie schreiben
        CHECK(timeMs(QStringLiteral("0:20")) == std::optional<qint64>(20000));
        CHECK(timeMs(QStringLiteral("1:23.4")) == std::optional<qint64>(83400));
        CHECK(timeMs(QStringLiteral(" 14:40 ")) == std::optional<qint64>(880000));
        CHECK(timeMs(QStringLiteral("20")) == std::optional<qint64>(20000));
        CHECK(timeMs(QStringLiteral("0.5")) == std::optional<qint64>(500));
        CHECK_FALSE(timeMs(QStringLiteral("0:60")).has_value());
        CHECK_FALSE(timeMs(QStringLiteral("-1")).has_value());
        CHECK_FALSE(timeMs(QStringLiteral("bald")).has_value());
        CHECK_FALSE(timeMs(QString()).has_value());

        // ein Argument unter seinem Schluessel — oder als einzelner Wert
        CHECK(argument(QJsonObject{{QStringLiteral("zeit"), QStringLiteral("0:20")}}, QStringLiteral("zeit")) ==
              QStringLiteral("0:20"));
        CHECK(argument(value("0:20"), QStringLiteral("zeit")) == QStringLiteral("0:20"));
        CHECK(argument(QJsonObject{}, QStringLiteral("zeit")).isEmpty());

        // ohne die DLL im Ordner gibt es keine Steuerung — und einen Satz dazu
        QTemporaryDir empty;
        REQUIRE(empty.isValid());
        QString reason;
        CHECK(Connector::load(QStringLiteral("0.0.0"), &reason, empty.path()) == nullptr);
        CHECK_FALSE(reason.isEmpty());

        // „vorhanden": die DLL liegt im Ordner — im Release-Paket fehlt sie, und
        // der Haken zum Sichttest in den Settings bleibt dann weg
        CHECK_FALSE(present(empty.path()));
        {
            QFile dummy(QDir(empty.path()).filePath(QStringLiteral("SichttestSteuerung1.dll")));
            REQUIRE(dummy.open(QIODevice::WriteOnly));
            dummy.write("x");
        }
        CHECK(present(empty.path()));
        CHECK_FALSE(present(QDir(empty.path()).filePath(QStringLiteral("gibt_es_nicht"))));
    }

    TEST_CASE("S105 Actions of the Composer: arguments; errors and the setting for playback")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        using lumi::sichttest::Result;
        namespace action = lumi::composer::sichttestaction;

        Run run;
        if (!run.isSteady())
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }
        Session& s = run.session();
        CHECK(action::panelFor(run.widget) == &run.panel);

        // --- nichts geladen
        CHECK(action::composer(run.widget, value("an")).status == Result::Status::Error);
        CHECK_FALSE(s.an());
        CHECK(action::composer(run.widget, value("aus")).status == Result::Status::Ok);
        CHECK(action::composer(run.widget, value("ein")).status == Result::Status::Invalid);
        CHECK(action::edit(run.widget, QJsonObject{}).status == Result::Status::Invalid);

        // --- komposition_laden: die Datei fehlt in den Argumenten, gibt es nicht, ist keine Komposition
        CHECK(action::loadCompositionAction(run.widget, root(), QJsonObject{}).status == Result::Status::Invalid);
        const Result missing = action::loadCompositionAction(
            run.widget, root(), QJsonObject{{QStringLiteral("datei"), QStringLiteral("asset/nirgends.lvcomp")}});
        CHECK(missing.status == Result::Status::Invalid);
        CHECK(missing.text.contains(QStringLiteral("nirgends.lvcomp")));
        CHECK(action::loadCompositionAction(run.widget, root(),
                                       QJsonObject{{QStringLiteral("datei"), QStringLiteral("Solution.json")}})
                  .status == Result::Status::Error);
        CHECK_FALSE(s.loaded());

        // --- die Vorgabe (Entscheid Patrik L1: a): geladen, Composer aus, am Anfang, nichts laeuft
        CHECK_FALSE(Session::sichttestPlaysAfterLoad());
        const QJsonObject templateValue{{QStringLiteral("datei"), QString::fromLatin1(kTemplateB)}};
        const Result loaded = action::loadCompositionAction(run.widget, root(), templateValue);
        CHECK(loaded.status == Result::Status::Ok);
        CHECK(loaded.text.isEmpty());
        CHECK(s.loaded());
        CHECK_FALSE(s.an());
        CHECK_FALSE(s.running());
        CHECK(s.positionMs() == 0);

        // --- die Schalter
        CHECK(action::composer(run.widget, value("an")).status == Result::Status::Ok);
        CHECK(s.an());
        CHECK_FALSE(s.running());
        CHECK(action::edit(run.widget, value("an")).status == Result::Status::Ok);
        CHECK(run.panel.edit());
        CHECK(run.panel.timeline()->edit());
        CHECK(action::edit(run.widget, value("aus")).status == Result::Status::Ok);
        CHECK_FALSE(run.panel.timeline()->edit());
        run.panel.timeline()->zoomTime(3.0, 300);
        run.panel.timeline()->setRowPercent(200);
        CHECK(run.panel.timeline()->zoomChanged());
        CHECK(action::fit(run.widget).status == Result::Status::Ok);
        CHECK_FALSE(run.panel.timeline()->zoomChanged());
        CHECK(action::composer(run.widget, value("aus")).status == Result::Status::Ok);
        CHECK_FALSE(s.an());

        // --- Abspielmarke: auch bei Composer aus, auf die Laenge begrenzt (Vorlage B: 6:00)
        const auto time = [](const char* text) {
            return QJsonObject{{QStringLiteral("zeit"), QString::fromLatin1(text)}};
        };
        CHECK(action::playheadAction(run.widget, time("0:20")).status == Result::Status::Ok);
        CHECK(s.positionMs() == 20000);
        CHECK(action::playheadAction(run.widget, value("2:00.5")).status == Result::Status::Ok);
        CHECK(s.positionMs() == 120500);
        const Result tooFar = action::playheadAction(run.widget, time("9:00"));
        CHECK(tooFar.status == Result::Status::Ok);
        CHECK_FALSE(tooFar.text.isEmpty());
        CHECK(s.positionMs() == 360000);
        CHECK(action::playheadAction(run.widget, time("bald")).status == Result::Status::Invalid);
        CHECK(action::playheadAction(run.widget, QJsonObject{}).status == Result::Status::Invalid);

        // --- Transport: start schaltet den Composer ein, pause haelt, stopp geht an den Anfang
        CHECK(action::playheadAction(run.widget, time("0:30")).status == Result::Status::Ok);
        CHECK(action::playback(run.widget, value("start")).status == Result::Status::Ok);
        CHECK(s.an());
        CHECK(s.running());
        CHECK(wait([&] { return s.positionMs() > 30300; }));
        CHECK(action::playback(run.widget, value("pause")).status == Result::Status::Ok);
        CHECK_FALSE(s.running());
        CHECK(s.positionMs() > 30000);
        CHECK(action::playback(run.widget, value("stopp")).status == Result::Status::Ok);
        CHECK_FALSE(s.running());
        CHECK(s.positionMs() == 0);
        CHECK(action::playback(run.widget, value("weiter")).status == Result::Status::Invalid);

        // --- Loop und Sync on Effect Chain: die Sitzung und die Schalter des Panels
        CHECK(action::loop(run.widget, value("an")).status == Result::Status::Ok);
        CHECK(s.loop());
        CHECK(run.panel.findChild<QPushButton*>(QStringLiteral("composerLoop"))->isChecked());
        CHECK(action::loop(run.widget, value("aus")).status == Result::Status::Ok);
        CHECK_FALSE(s.loop());
        CHECK(action::loop(run.widget, QJsonObject{}).status == Result::Status::Invalid);
        CHECK(action::syncChain(run.widget, value("an")).status == Result::Status::Ok);
        CHECK(s.sync());
        CHECK(run.checkBox("composerSync")->isChecked());
        CHECK(action::syncChain(run.widget, value("aus")).status == Result::Status::Ok);
        CHECK_FALSE(s.sync());
        CHECK_FALSE(run.checkBox("composerSync")->isChecked());
        CHECK(action::composer(run.widget, value("aus")).status == Result::Status::Ok);

        // --- schliessen: ohne Rueckfrage, auch mit Ungespeichertem; ein zweites Mal ist auch erledigt
        {
            Composition different = s.composition();
            different.channels[0].clips[0].endMs -= 5000;
            s.applyComposition(different);
            CHECK(s.unsaved());
        }
        CHECK(action::closeCompositionAction(run.widget).status == Result::Status::Ok);
        CHECK_FALSE(s.loaded());
        CHECK(action::closeCompositionAction(run.widget).status == Result::Status::Ok);
        CHECK(action::playheadAction(run.widget, time("0:20")).status == Result::Status::Error);
        CHECK(action::playback(run.widget, value("start")).status == Result::Status::Error);

        // --- ein fehlendes Preset: geladen, die Bemerkung kommt als Text der Antwort
        const Result noticed = action::loadCompositionAction(
            run.widget, root(),
            QJsonObject{{QStringLiteral("wert"), QStringLiteral("asset/sichttest/fehlt_ein_preset.lvcomp")}});
        CHECK(noticed.status == Result::Status::Ok);
        CHECK_FALSE(noticed.text.isEmpty());

        // --- die Einstellung an: nach dem Laden Composer on, und es laeuft
        Session::setSichttestPlaysAfterLoad(true);
        CHECK(action::loadCompositionAction(run.widget, root(), templateValue).status == Result::Status::Ok);
        CHECK(s.an());
        CHECK(s.running());
        CHECK(wait([&] { return s.positionMs() > 300; }));
        // und wieder aus: dieselbe Aktion haelt am Anfang, auch aus dem Lauf heraus
        Session::setSichttestPlaysAfterLoad(false);
        CHECK(action::loadCompositionAction(run.widget, root(), templateValue).status == Result::Status::Ok);
        CHECK_FALSE(s.an());
        CHECK(s.positionMs() == 0);
    }

    TEST_CASE("S105 Actions of the app: panel; karaoke; playlist and player")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        using lumi::sichttest::Result;
        namespace action = lumi::sichttest::appaction;
        const auto with = [](const char* key, const QString& text) {
            return QJsonObject{{QString::fromLatin1(key), text}};
        };

        Run run;
        if (!run.isSteady())
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }

        // --- Panel: der Name fehlt, gibt es nicht — und das Panel dieses Tests
        //     ist ein eigenes Fenster, kein Dock (im Programm sitzt jedes in einem)
        CHECK(action::showPanel(QJsonObject{}).status == Result::Status::Invalid);
        const Result none = action::showPanel(with("name", QStringLiteral("gibt es nicht")));
        CHECK(none.status == Result::Status::Error);
        CHECK(none.text.contains(run.panel.panelId()));  // die Antwort nennt, was es gibt
        CHECK(action::showPanel(with("name", run.panel.panelId().toUpper())).status == Result::Status::Error);
        CHECK(action::showPanel(with("name", run.panel.panelTitle())).text.contains(QStringLiteral("not docked")));

        // --- Karaoke on: der Schalter der App
        const bool previous = MultiEffectVisualizer::karaokeLayer();
        CHECK(action::karaoke(run.widget, value("an")).status == Result::Status::Ok);
        CHECK(MultiEffectVisualizer::karaokeLayer());
        CHECK(action::karaoke(run.widget, value("aus")).status == Result::Status::Ok);
        CHECK_FALSE(MultiEffectVisualizer::karaokeLayer());
        CHECK(action::karaoke(run.widget, QJsonObject{}).status == Result::Status::Invalid);
        MultiEffectVisualizer::setKaraokeLayer(previous);

        // --- karaoke_laden: die Datei fehlt; und das Fenster dieses Tests zeigt nicht „Multi Effect"
        CHECK(action::loadKaraoke(run.widget, root(), QJsonObject{}).status == Result::Status::Invalid);
        CHECK(action::loadKaraoke(run.widget, root(), with("datei", QStringLiteral("asset/nirgends.lvkar"))).status ==
              Result::Status::Invalid);
        if (dynamic_cast<MultiEffectVisualizer*>(run.widget.visualizer()) == nullptr)
            CHECK(action::loadKaraoke(run.widget, root(), with("datei", QStringLiteral("Solution.json"))).status ==
                  Result::Status::Error);

        // --- Playlist und Player: ohne die Dienste sagt die Aktion es
        const QString song = QStringLiteral("asset\\sichttest\\audio\\07_kick_60bpm_30s.mp3");
        CHECK(action::loadTitle(run.widget, root(), with("datei", song)).status == Result::Status::Error);
        CHECK(action::player(run.widget, value("start")).status == Result::Status::Error);
        const QString chain = QStringLiteral("asset\\sichttest\\presets\\Stern.lvfx");
        CHECK(action::loadPreset(run.widget, root(), with("datei", chain)).status == Result::Status::Error);

        run.services.registerInstance<IEventBus>(std::make_unique<EventBus>());

        // --- preset_laden: jede Endung ueber ihren Ladeweg, und immer „schon gefragt" (Naht N24)
        {
            IEventBus* bus = run.services.tryResolve<IEventBus>();
            QStringList reported;
            const auto a1 = bus->subscribeScoped<LoadEffectChainEvent>([&](const LoadEffectChainEvent& e) {
                reported << QStringLiteral("kette %1 %2").arg(e.confirmed).arg(QString::fromStdString(e.path));
            });
            const auto a2 = bus->subscribeScoped<ImportAvsPresetEvent>([&](const ImportAvsPresetEvent& e) {
                reported << QStringLiteral("avs %1 %2").arg(e.confirmed).arg(QString::fromStdString(e.path));
            });
            const auto a3 = bus->subscribeScoped<ImportMilkPresetEvent>([&](const ImportMilkPresetEvent& e) {
                reported << QStringLiteral("milk %1 %2").arg(e.confirmed).arg(QString::fromStdString(e.path));
            });
            // die Vorgabe des Ereignisses bleibt „fragen": alle bestehenden Absender fragen wie bisher
            CHECK_FALSE(LoadEffectChainEvent{}.confirmed);
            CHECK_FALSE(LoadEffectChainEvent{std::string("x.lvfx")}.confirmed);
            CHECK(LoadEffectChainEvent{std::string("x.lvfx"), true}.confirmed);

            CHECK(action::loadPreset(run.widget, root(), QJsonObject{}).status == Result::Status::Invalid);
            CHECK(action::loadPreset(run.widget, root(), with("datei", QStringLiteral("asset/nirgends.lvfx"))).status ==
                  Result::Status::Invalid);
            CHECK(action::loadPreset(run.widget, root(), with("datei", QStringLiteral("Solution.json"))).status ==
                  Result::Status::Invalid);
            CHECK(reported.isEmpty());

            CHECK(action::loadPreset(run.widget, root(), with("datei", chain)).status == Result::Status::Ok);
            REQUIRE(reported.size() == 1);
            CHECK(reported.last() ==
                  QStringLiteral("kette 1 ") + QDir(root()).filePath(QStringLiteral("asset/sichttest/presets/Stern.lvfx")));
            const QString milk = QStringLiteral("asset/Milkdrop3/presets/Blank.milk");
            CHECK(action::loadPreset(run.widget, root(), with("datei", milk)).status == Result::Status::Ok);
            REQUIRE(reported.size() == 2);
            CHECK(reported.last() == QStringLiteral("milk 1 ") + QDir(root()).filePath(milk));
            const QString avs = QStringLiteral("asset/calibration/avs/matrix/00_simple/01_default.avs");
            CHECK(action::loadPreset(run.widget, root(), with("datei", avs)).status == Result::Status::Ok);
            REQUIRE(reported.size() == 3);
            CHECK(reported.last() == QStringLiteral("avs 1 ") + QDir(root()).filePath(avs));
        }
        {
            auto list = std::make_unique<Playlist>(*run.services.tryResolve<IEventBus>());
            run.services.registerInstance<IPlaylist>(std::move(list));
        }
        run.services.registerInstance<IAudioPlayer>(std::make_unique<fake::FakePlayer>());
        auto* playlist = run.services.tryResolve<IPlaylist>();
        auto* loopPlayer = dynamic_cast<fake::FakePlayer*>(run.services.tryResolve<IAudioPlayer>());
        REQUIRE(playlist != nullptr);
        REQUIRE(loopPlayer != nullptr);

        CHECK(action::loadTitle(run.widget, root(), QJsonObject{}).status == Result::Status::Invalid);
        CHECK(action::loadTitle(run.widget, root(), with("datei", QStringLiteral("asset/nirgends.mp3"))).status ==
              Result::Status::Invalid);
        CHECK(playlist->count() == 0);
        CHECK(action::loadTitle(run.widget, root(), with("datei", song)).status == Result::Status::Ok);
        CHECK(playlist->count() == 1);
        // wiederholbar: derselbe Titel steht danach nicht zweimal in der Playlist
        CHECK(action::loadTitle(run.widget, root(), with("datei", song)).status == Result::Status::Ok);
        CHECK(playlist->count() == 1);
        QJsonObject play = with("datei", song);
        play.insert(QStringLiteral("spielen"), QStringLiteral("vielleicht"));
        CHECK(action::loadTitle(run.widget, root(), play).status == Result::Status::Invalid);
        // der Player aus Pappe spielt keinen Platz der Playlist: die Aktion meldet es
        play.insert(QStringLiteral("spielen"), QStringLiteral("ja"));
        CHECK(action::loadTitle(run.widget, root(), play).status == Result::Status::Error);

        // --- Transport des Players
        CHECK(action::player(run.widget, value("start")).status == Result::Status::Error);  // kein Titel
        loopPlayer->lengths.insert(QStringLiteral("x.mp3"), 30000);
        REQUIRE(loopPlayer->load(QStringLiteral("x.mp3")));
        CHECK(action::player(run.widget, value("start")).status == Result::Status::Ok);
        CHECK(loopPlayer->isPlaying());
        CHECK(action::player(run.widget, value("pause")).status == Result::Status::Ok);
        CHECK(loopPlayer->isPaused());
        CHECK(action::player(run.widget, value("stopp")).status == Result::Status::Ok);
        CHECK(loopPlayer->isStopped());
        CHECK(action::player(run.widget, value("lauter")).status == Result::Status::Invalid);
    }

    TEST_CASE("S105 panel_zeigen: a closed panel in its dock comes back — by id and title")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        using lumi::sichttest::Result;
        namespace action = lumi::sichttest::appaction;

        // Wie im Programm (PanelManager::createDockWidget): das Panel sitzt in
        // einem Dock des Hauptfensters; ein Panel mit eigenen Rollflaechen ohne
        // die von Qt-ADS, ein anderes mit ihr (dann liegt das Dock zwei Eltern hoeher).
        ServiceContainer services;
        QMainWindow mainWindow;
        testwindow::placeWindow(mainWindow);
        mainWindow.resize(900, 500);
        auto* docks = new ads::CDockManager(&mainWindow);
        auto* composer = new ComposerPanel(services);
        ads::CDockWidget* dockComposer = docks->createDockWidget(composer->panelTitle());
        dockComposer->setWidget(composer, ads::CDockWidget::ForceNoScrollArea);
        docks->addDockWidget(ads::BottomDockWidgetArea, dockComposer);
        auto* karaoke = new KaraokePanel(services);
        ads::CDockWidget* dockKaraoke = docks->createDockWidget(karaoke->panelTitle());
        dockKaraoke->setWidget(karaoke, ads::CDockWidget::ForceScrollArea);
        docks->addDockWidget(ads::RightDockWidgetArea, dockKaraoke);
        mainWindow.show();
        if (!wait([&] { return mainWindow.isVisible(); }))
        {
            MESSAGE("No visible window (headless?) — skipped");
            return;
        }
        const auto with = [](const QString& name) { return QJsonObject{{QStringLiteral("name"), name}}; };

        // --- geschlossen (wie View → Panels abgehakt): die Aktion oeffnet es wieder
        dockComposer->toggleView(false);
        dockKaraoke->toggleView(false);
        REQUIRE(dockComposer->isClosed());
        REQUIRE(dockKaraoke->isClosed());
        CHECK(action::showPanel(with(composer->panelId())).status == Result::Status::Ok);
        CHECK_FALSE(dockComposer->isClosed());
        CHECK(dockKaraoke->isClosed());  // nur das genannte
        // ueber den Titel, wie er im Programm steht, Gross und klein egal — und unter der Rollflaeche
        CHECK(action::showPanel(with(karaoke->panelTitle().toUpper())).status == Result::Status::Ok);
        CHECK_FALSE(dockKaraoke->isClosed());
        CHECK(wait([&] { return karaoke->isVisible() && composer->isVisible(); }));
        // ein offenes Panel bleibt offen (die Vorbereitung ist wiederholbar)
        CHECK(action::showPanel(with(composer->panelTitle())).status == Result::Status::Ok);
        CHECK_FALSE(dockComposer->isClosed());
        // ein einzelner Wert ohne Schluessel
        dockComposer->toggleView(false);
        CHECK(action::showPanel(value("composer")).status == Result::Status::Ok);
        CHECK_FALSE(dockComposer->isClosed());
        // was es nicht gibt, nennt die bekannten Kennungen
        const Result none = action::showPanel(with(QStringLiteral("Effect Chain")));
        CHECK(none.status == Result::Status::Error);
        CHECK(none.text.contains(QStringLiteral("composer")));
        CHECK(none.text.contains(QStringLiteral("karaoke")));
    }

    TEST_CASE("S105 karaoke_laden: a karaoke preset enters the layer without a dialog and switches it on")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        using lumi::sichttest::Result;
        namespace action = lumi::sichttest::appaction;

        // Die Ablage der laufenden Ebene in einen eigenen Ordner — nie die der App
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString storeBefore = MultiEffectVisualizer::karaokeStore();
        const bool layerBefore = MultiEffectVisualizer::karaokeLayer();
        const QString store = dir.filePath(QStringLiteral("laufend.lvkar"));
        MultiEffectVisualizer::setKaraokeStore(store);
        MultiEffectVisualizer::setKaraokeLayer(false);
        struct Restore
        {
            QString store;
            bool layer;
            ~Restore()
            {
                MultiEffectVisualizer::setKaraokeStore(store);
                MultiEffectVisualizer::setKaraokeLayer(layer);
            }
        } back{storeBefore, layerBefore};

        Run run;
        if (!run.isSteady())
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }
        REQUIRE(run.widget.setVisualizer(QStringLiteral("multieffect")));
        auto* host = dynamic_cast<MultiEffectVisualizer*>(run.widget.visualizer());
        REQUIRE(host != nullptr);
        const auto nodes = [&] {
            QMutexLocker support(&run.widget.renderMutex());
            return host->karaokeChain().children.size();
        };
        const std::size_t empty = nodes();

        const QJsonObject preset{{QStringLiteral("datei"), QStringLiteral("asset\\karaoke\\Karaoke.lvkar")}};
        REQUIRE(QFileInfo(QDir(root()).filePath(QStringLiteral("asset/karaoke/Karaoke.lvkar"))).isFile());
        const Result loaded = action::loadKaraoke(run.widget, root(), preset);
        CHECK_MESSAGE(loaded.status == Result::Status::Ok, loaded.text.toStdString());
        CAPTURE(empty);
        CHECK(nodes() > 0);                              // die Ebene traegt jetzt das Preset
        CHECK(MultiEffectVisualizer::karaokeLayer());     // und ist eingeschaltet
        CHECK(QFileInfo::exists(store));                 // die Ablage ist die des Tests
        // wiederholbar: ein zweites Mal ist auch erledigt, die Ebene bleibt an
        CHECK(action::loadKaraoke(run.widget, root(), preset).status == Result::Status::Ok);
        CHECK(MultiEffectVisualizer::karaokeLayer());
        // eine Datei, die kein Karaoke-Preset ist: gescheitert, mit dem Namen in der Antwort
        const Result wrongButton = action::loadKaraoke(
            run.widget, root(), QJsonObject{{QStringLiteral("datei"), QStringLiteral("Solution.json")}});
        CHECK(wrongButton.status == Result::Status::Error);
        CHECK(wrongButton.text.contains(QStringLiteral("Solution.json")));
    }

    TEST_CASE("S105 Controller: load the DLL; register actions; connect to the tester (only on request)")
    {
        // Startet den Tester `Sichttest.exe` (ein Fenster) — deshalb nur mit
        // LUMIVIZ_SICHTTEST_PROBE=<Ordner mit LumiViz.exe und SichttestSteuerung1.dll>.
        const QString folder = qEnvironmentVariable("LUMIVIZ_SICHTTEST_PROBE");
        if (folder.isEmpty())
        {
            MESSAGE("LUMIVIZ_SICHTTEST_PROBE not set — the probe of the DLL does not run");
            return;
        }
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        Run run;
        REQUIRE(run.isSteady());
        QString reason;
        std::unique_ptr<lumi::sichttest::Connector> controller =
            lumi::sichttest::Connector::load(QStringLiteral("0.0.0-probe"), &reason, folder);
        REQUIRE_MESSAGE(controller != nullptr, reason.toStdString());
        CHECK(controller->root() == root());
        // die DLL nennt ihre Fassung (Koepfe ab Paket v0.3.1); die Schnittstelle ist S 1
        MESSAGE("DLL: " << controller->dllVersion().toStdString());
        CHECK(controller->dllVersion().contains(QStringLiteral("interface S 1.")));
        CHECK_FALSE(controller->dllVersion().startsWith(QLatin1Char(' ')));  // das Produkt ist nicht leer
        CHECK(controller->state() == lumi::sichttest::Connector::State::Disconnected);

        lumi::composer::registerSichttestActions(*controller, run.widget);
        lumi::sichttest::registerAppActions(*controller, run.widget);
        lumi::loop::registerSichttestActions(*controller);
        CHECK(controller->actions() ==
              QStringList{QStringLiteral("komposition_laden"), QStringLiteral("composer"),
                          QStringLiteral("edit"), QStringLiteral("fit"), QStringLiteral("abspielmarke"),
                          QStringLiteral("wiedergabe"), QStringLiteral("schleife"),
                          QStringLiteral("sync_kette"), QStringLiteral("komposition_schliessen"),
                          QStringLiteral("panel_zeigen"), QStringLiteral("preset_laden"),
                          QStringLiteral("karaoke"),
                          QStringLiteral("karaoke_laden"), QStringLiteral("titel_laden"),
                          QStringLiteral("player"), QStringLiteral("loop_laden"),
                          QStringLiteral("loop_wiedergabe"), QStringLiteral("loop_editor")});
        // derselbe Name ein zweites Mal wird abgelehnt
        CHECK_FALSE(controller->action(QStringLiteral("fit"), QStringLiteral("x"), QString(),
                                      [](const QJsonObject&) { return lumi::sichttest::ok(); }));
        // ein Name ausserhalb von [a-z0-9_.] auch
        CHECK_FALSE(controller->action(QStringLiteral("Fit Now"), QStringLiteral("x"), QString(),
                                      [](const QJsonObject&) { return lumi::sichttest::ok(); }));

        QElapsedTimer clock;
        clock.start();
        CHECK(controller->connect());
        const bool connected = wait(
            [&] { return controller->state() == lumi::sichttest::Connector::State::Connected; }, 30000);
        MESSAGE("State after " << clock.elapsed() << " ms: " << static_cast<int>(controller->state())
                                << " (2 = connected), last error: "
                                << controller->lastError().toStdString());
        CHECK(connected);
        // eine Weile verbunden bleiben, dann sauber schliessen
        clock.restart();
        (void)wait([&] { return clock.elapsed() > 1500; });
        CHECK(controller->state() == lumi::sichttest::Connector::State::Connected);
        clock.restart();
        controller.reset();
        MESSAGE("Closing took " << clock.elapsed() << " ms");
        CHECK(clock.elapsed() < 3000);
    }
}
