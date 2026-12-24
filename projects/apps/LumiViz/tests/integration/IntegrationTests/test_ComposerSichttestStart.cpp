/**
 ****************************************************************************************
 * @file   test_ComposerSichttestStart.cpp
 * @brief  Composer: the actions under "Vorbereiten" of the Sichttests reach the same status from every
 *         restored start state (S105, evidence before building the
 *         Sichttest controller)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Decision Patrik W1 (S104): `--testing` does not change the start — LumiViz restores the
 * most recently loaded composition as always, only then do the actions of the
 * tester run. This test proves what follows from that: per case a first run that leaves a
 * status behind (`Session::saveState`, as with `aboutToQuit`), then a second run with
 * a new window and a new panel that restores it (seam N4) and then executes the four
 * actions `komposition_laden`, `composer`, `edit`, `fit`.
 *
 * Two paths stand side by side: the actions of the Sichttest controller itself
 * (`composer/SichttestAktionen`; `komposition_laden` stops at the start — decision Patrik
 * L1: a) and, for comparison, `startComposition` (the path of File → Open Composition, which
 * plays at once). In addition: arguments and errors of the actions, the setting for
 * playing, the switch `--testing`, root and files. The probe of the DLL (load, register,
 * connect to the tester) starts `Sichttest.exe` and therefore only runs with
 * `LUMIVIZ_SICHTTEST_PROBE=<folder with LumiViz.exe>`.
 *
 * Not covered: the preset of the effect chain, the playlist and the resuming of the
 * player — they belong to the main window, which this test does not build.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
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

/// A program run as far as the Composer sees it: window with render thread and panel.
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
    Open,  ///< `startComposition` — like File → Open Composition (for comparison)
    Load,    ///< the actions of the Sichttest controller — `komposition_laden` stops at the start
};

/// The root of the project as the controller finds it: via `.sichttest/sichttest.projekt.json`.
QString root()
{
    return lumi::sichttest::projectRoot(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath());
}

QJsonObject value(const char* text)
{
    return QJsonObject{{QStringLiteral("wert"), QString::fromLatin1(text)}};
}

/// How the lists name the template: from the root, with the separators of Windows.
const char* const kTemplateB = "asset\\sichttest\\composer_B_viele.lvcomp";

/// The four actions in the order of the lists: Load..., Composer on, Edit, Fit.
bool prepare(Run& run, const QString& file, Path path, bool edit)
{
    using lumi::sichttest::Result;
    namespace action = lumi::composer::sichttestaction;
    if (path == Path::Open)
    {
        QStringList report;
        if (!startComposition(run.widget, file, &report) || !report.isEmpty()) return false;
        run.session().setOn(true);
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

/// What the four actions are meant to determine. `withPlayback`: also "running" and the position.
QStringList core(Run& run, const Composition& target, bool withPlayback)
{
    Session& s = run.session();
    const Timeline& axis = *run.panel.timeline();
    QStringList text{
        QStringLiteral("geladen=%1").arg(s.loaded()),
        QStringLiteral("datei=%1").arg(QFileInfo(s.file()).fileName()),
        QStringLiteral("wie die Datei=%1").arg(s.loaded() && same(s.composition(), target)),
        QStringLiteral("ungespeichert=%1").arg(s.unsaved()),
        QStringLiteral("Composer on=%1").arg(s.on()),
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

/// A first run and what it leaves behind.
struct Case
{
    const char* name;
    std::function<void(Run&)> firstRun;  ///< empty = there was none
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
        target.assignColors();  // like `Session::load`

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString transientFile = dir.filePath(QStringLiteral("weg.lvcomp"));

        const std::vector<Case> cases = {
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
            QStringList first;       // the status after Vorbereiten in the first case
            QSet<QString> starts;   // the restored statuses, before Vorbereiten

            for (const Case& testCase : cases)
            {
                const std::string caseName = testCase.name;
                CAPTURE(caseName);
                QSettings().clear();
                QFile::remove(transientFile);

                if (testCase.firstRun)
                {
                    Run before;
                    if (!before.isSteady())
                    {
                        MESSAGE("No visualizer or no visible window (headless?) — skipped");
                        return;
                    }
                    testCase.firstRun(before);
                    QCoreApplication::processEvents();
                    before.session().saveState();  // as with aboutToQuit
                }
                if (testCase.fileMissing) REQUIRE(QFile::remove(transientFile));

                // --- the restart: new window, new panel, seam N4
                Run run;
                if (!run.isSteady())
                {
                    MESSAGE("No visualizer or no visible window (headless?) — skipped");
                    return;
                }
                const bool restored = restoreComposition(run.widget);
                QCoreApplication::processEvents();
                CHECK(restored == (static_cast<bool>(testCase.firstRun) && !testCase.fileMissing));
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

                // what the four actions do NOT touch: it comes through from the settings
                CHECK(run.session().loop() == testCase.loop);
                CHECK(run.session().sync() == testCase.sync);
                CHECK(run.checkBox("composerScrollWithPlayhead")->isChecked() == testCase.followPlayhead);

                if (path == Path::Load)
                {
                    // the status stands: paused at the start, half a second later too
                    QElapsedTimer clock;
                    clock.start();
                    (void)wait([&] { return clock.elapsed() > 500; });
                    CHECK(core(run, target, true) == first);
                }
                else
                {
                    // the path of Open Composition plays — unless the setting holds it
                    CHECK(run.session().running() == !testCase.openHolds);
                    if (!testCase.openHolds)
                        CHECK(wait([&] { return run.session().positionMs() > 300; }));
                }

                // --- in the same session: a section before it has changed everything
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
                    CHECK(core(run, target, withPlayback) != first);  // really changed

                    REQUIRE(prepare(run, templateB, path, /*edit=*/false));
                    const QStringList again = core(run, target, withPlayback);
                    CHECK_MESSAGE(again == first, again.join(QStringLiteral(" | ")).toStdString());
                }
            }

            // the cases really delivered different starts (twice
            // "nothing loaded", twice "the same template, Composer off, at the start")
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
        CHECK_FALSE(requested({QStringLiteral("--testing")}));  // only the program name
        CHECK_FALSE(requested({QStringLiteral("LumiViz.exe"), QStringLiteral("--testing2")}));

        // the root: the folder above `.sichttest` — from this file and
        // from where the exe of the Sichttests lies (deep below out/build)
        const QString here = root();
        REQUIRE_FALSE(here.isEmpty());
        CHECK(QFileInfo(QDir(here).filePath(QStringLiteral(".sichttest/sichttest.projekt.json"))).isFile());
        CHECK(QFileInfo(QDir(here).filePath(QStringLiteral("Solution.json"))).isFile());
        CHECK(projectRoot(QDir(here).filePath(QStringLiteral("asset/sichttest/presets"))) == here);
        CHECK(projectRoot(QString()).isEmpty());
        CHECK(projectRoot(QDir::rootPath()).isEmpty());

        // Files: relative from the root, with both separators; absolute as given
        const QString target = QDir(here).filePath(QStringLiteral("asset/sichttest/composer_B_viele.lvcomp"));
        CHECK(resolve(QString::fromLatin1(kTemplateB), here) == target);
        CHECK(resolve(QStringLiteral("asset/sichttest/composer_B_viele.lvcomp"), here) == target);
        CHECK(resolve(target, QString()) == target);
        CHECK(resolve(QStringLiteral("asset/sichttest"), here).isEmpty());        // a folder
        CHECK(resolve(QStringLiteral("asset/sichttest/gibt_es_nicht.lvcomp"), here).isEmpty());
        CHECK(resolve(QString::fromLatin1(kTemplateB), QString()).isEmpty());      // relative without a root
        CHECK(resolve(QStringLiteral("  "), here).isEmpty());

        CHECK(onOrOff(value("an")) == std::optional<bool>(true));
        CHECK(onOrOff(value("aus")) == std::optional<bool>(false));
        CHECK(onOrOff(value(" AN ")) == std::optional<bool>(true));
        CHECK_FALSE(onOrOff(value("vielleicht")).has_value());
        CHECK_FALSE(onOrOff(QJsonObject{}).has_value());

        // Times as the lists write them
        CHECK(timeMs(QStringLiteral("0:20")) == std::optional<qint64>(20000));
        CHECK(timeMs(QStringLiteral("1:23.4")) == std::optional<qint64>(83400));
        CHECK(timeMs(QStringLiteral(" 14:40 ")) == std::optional<qint64>(880000));
        CHECK(timeMs(QStringLiteral("20")) == std::optional<qint64>(20000));
        CHECK(timeMs(QStringLiteral("0.5")) == std::optional<qint64>(500));
        CHECK_FALSE(timeMs(QStringLiteral("0:60")).has_value());
        CHECK_FALSE(timeMs(QStringLiteral("-1")).has_value());
        CHECK_FALSE(timeMs(QStringLiteral("bald")).has_value());
        CHECK_FALSE(timeMs(QString()).has_value());

        // an argument under its key — or as a single value
        CHECK(argument(QJsonObject{{QStringLiteral("zeit"), QStringLiteral("0:20")}}, QStringLiteral("zeit")) ==
              QStringLiteral("0:20"));
        CHECK(argument(value("0:20"), QStringLiteral("zeit")) == QStringLiteral("0:20"));
        CHECK(argument(QJsonObject{}, QStringLiteral("zeit")).isEmpty());

        // without the DLL in the folder there is no controller — and a sentence about it
        QTemporaryDir empty;
        REQUIRE(empty.isValid());
        QString reason;
        CHECK(Connector::load(QStringLiteral("0.0.0"), &reason, empty.path()) == nullptr);
        CHECK_FALSE(reason.isEmpty());

        // "present": the DLL lies in the folder — it is missing in the release package, and
        // the Sichttest check box in the Settings is then left out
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

        // --- nothing loaded
        CHECK(action::composer(run.widget, value("an")).status == Result::Status::Error);
        CHECK_FALSE(s.on());
        CHECK(action::composer(run.widget, value("aus")).status == Result::Status::Ok);
        CHECK(action::composer(run.widget, value("ein")).status == Result::Status::Invalid);
        CHECK(action::edit(run.widget, QJsonObject{}).status == Result::Status::Invalid);

        // --- komposition_laden: the file is missing in the arguments, does not exist, is not a composition
        CHECK(action::loadCompositionAction(run.widget, root(), QJsonObject{}).status == Result::Status::Invalid);
        const Result missing = action::loadCompositionAction(
            run.widget, root(), QJsonObject{{QStringLiteral("datei"), QStringLiteral("asset/nirgends.lvcomp")}});
        CHECK(missing.status == Result::Status::Invalid);
        CHECK(missing.text.contains(QStringLiteral("nirgends.lvcomp")));
        CHECK(action::loadCompositionAction(run.widget, root(),
                                       QJsonObject{{QStringLiteral("datei"), QStringLiteral("Solution.json")}})
                  .status == Result::Status::Error);
        CHECK_FALSE(s.loaded());

        // --- the default (decision Patrik L1: a): loaded, Composer off, at the start, nothing running
        CHECK_FALSE(Session::sichttestPlaysAfterLoad());
        const QJsonObject templateValue{{QStringLiteral("datei"), QString::fromLatin1(kTemplateB)}};
        const Result loaded = action::loadCompositionAction(run.widget, root(), templateValue);
        CHECK(loaded.status == Result::Status::Ok);
        CHECK(loaded.text.isEmpty());
        CHECK(s.loaded());
        CHECK_FALSE(s.on());
        CHECK_FALSE(s.running());
        CHECK(s.positionMs() == 0);

        // --- the switches
        CHECK(action::composer(run.widget, value("an")).status == Result::Status::Ok);
        CHECK(s.on());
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
        CHECK_FALSE(s.on());

        // --- play marker: also with the Composer off, limited to the length (template B: 6:00)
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

        // --- transport: start switches the Composer on, pause pauses, stopp goes to the start
        CHECK(action::playheadAction(run.widget, time("0:30")).status == Result::Status::Ok);
        CHECK(action::playback(run.widget, value("start")).status == Result::Status::Ok);
        CHECK(s.on());
        CHECK(s.running());
        CHECK(wait([&] { return s.positionMs() > 30300; }));
        CHECK(action::playback(run.widget, value("pause")).status == Result::Status::Ok);
        CHECK_FALSE(s.running());
        CHECK(s.positionMs() > 30000);
        CHECK(action::playback(run.widget, value("stopp")).status == Result::Status::Ok);
        CHECK_FALSE(s.running());
        CHECK(s.positionMs() == 0);
        CHECK(action::playback(run.widget, value("weiter")).status == Result::Status::Invalid);

        // --- Loop and Sync on Effect Chain: the session and the switches of the panel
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

        // --- close: without a confirmation, even with unsaved changes; a second time counts as done too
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

        // --- a missing preset: loaded, the remark comes as the text of the response
        const Result noticed = action::loadCompositionAction(
            run.widget, root(),
            QJsonObject{{QStringLiteral("wert"), QStringLiteral("asset/sichttest/fehlt_ein_preset.lvcomp")}});
        CHECK(noticed.status == Result::Status::Ok);
        CHECK_FALSE(noticed.text.isEmpty());

        // --- the setting on: Composer on after loading, and it is running
        Session::setSichttestPlaysAfterLoad(true);
        CHECK(action::loadCompositionAction(run.widget, root(), templateValue).status == Result::Status::Ok);
        CHECK(s.on());
        CHECK(s.running());
        CHECK(wait([&] { return s.positionMs() > 300; }));
        // and off again: the same action stops at the start, even while running
        Session::setSichttestPlaysAfterLoad(false);
        CHECK(action::loadCompositionAction(run.widget, root(), templateValue).status == Result::Status::Ok);
        CHECK_FALSE(s.on());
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

        // --- panel: the name is missing, does not exist — and the panel of this test
        //     is a window of its own, not a dock (in the program each one sits in a dock)
        CHECK(action::showPanel(QJsonObject{}).status == Result::Status::Invalid);
        const Result none = action::showPanel(with("name", QStringLiteral("gibt es nicht")));
        CHECK(none.status == Result::Status::Error);
        CHECK(none.text.contains(run.panel.panelId()));  // the response names what exists
        CHECK(action::showPanel(with("name", run.panel.panelId().toUpper())).status == Result::Status::Error);
        CHECK(action::showPanel(with("name", run.panel.panelTitle())).text.contains(QStringLiteral("not docked")));

        // --- Karaoke on: the switch of the app
        const bool previous = MultiEffectVisualizer::karaokeLayer();
        CHECK(action::karaoke(run.widget, value("an")).status == Result::Status::Ok);
        CHECK(MultiEffectVisualizer::karaokeLayer());
        CHECK(action::karaoke(run.widget, value("aus")).status == Result::Status::Ok);
        CHECK_FALSE(MultiEffectVisualizer::karaokeLayer());
        CHECK(action::karaoke(run.widget, QJsonObject{}).status == Result::Status::Invalid);
        MultiEffectVisualizer::setKaraokeLayer(previous);

        // --- karaoke_laden: the file is missing; and the window of this test does not show "Multi Effect"
        CHECK(action::loadKaraoke(run.widget, root(), QJsonObject{}).status == Result::Status::Invalid);
        CHECK(action::loadKaraoke(run.widget, root(), with("datei", QStringLiteral("asset/nirgends.lvkar"))).status ==
              Result::Status::Invalid);
        if (dynamic_cast<MultiEffectVisualizer*>(run.widget.visualizer()) == nullptr)
            CHECK(action::loadKaraoke(run.widget, root(), with("datei", QStringLiteral("Solution.json"))).status ==
                  Result::Status::Error);

        // --- playlist and player: without the services the action says so
        const QString song = QStringLiteral("asset\\sichttest\\audio\\07_kick_60bpm_30s.mp3");
        CHECK(action::loadTitle(run.widget, root(), with("datei", song)).status == Result::Status::Error);
        CHECK(action::player(run.widget, value("start")).status == Result::Status::Error);
        const QString chain = QStringLiteral("asset\\sichttest\\presets\\Stern.lvfx");
        CHECK(action::loadPreset(run.widget, root(), with("datei", chain)).status == Result::Status::Error);

        run.services.registerInstance<IEventBus>(std::make_unique<EventBus>());

        // --- preset_laden: every extension via its loading path, and always "already asked" (seam N24)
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
            // the default of the event stays "ask": all existing senders ask as before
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
        // repeatable: the same title is not in the playlist twice afterwards
        CHECK(action::loadTitle(run.widget, root(), with("datei", song)).status == Result::Status::Ok);
        CHECK(playlist->count() == 1);
        QJsonObject play = with("datei", song);
        play.insert(QStringLiteral("spielen"), QStringLiteral("vielleicht"));
        CHECK(action::loadTitle(run.widget, root(), play).status == Result::Status::Invalid);
        // the fake player does not play a slot of the playlist: the action reports it
        play.insert(QStringLiteral("spielen"), QStringLiteral("ja"));
        CHECK(action::loadTitle(run.widget, root(), play).status == Result::Status::Error);

        // --- transport of the player
        CHECK(action::player(run.widget, value("start")).status == Result::Status::Error);  // no title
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

        // As in the program (PanelManager::createDockWidget): the panel sits in
        // a dock of the main window; one panel with scroll areas of its own without
        // that of Qt-ADS, another with it (then the dock lies two parents higher).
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

        // --- closed (as if unchecked under View → Panels): the action opens it again
        dockComposer->toggleView(false);
        dockKaraoke->toggleView(false);
        REQUIRE(dockComposer->isClosed());
        REQUIRE(dockKaraoke->isClosed());
        CHECK(action::showPanel(with(composer->panelId())).status == Result::Status::Ok);
        CHECK_FALSE(dockComposer->isClosed());
        CHECK(dockKaraoke->isClosed());  // only the named one
        // via the title as it appears in the program, case-insensitive — and below the scroll area
        CHECK(action::showPanel(with(karaoke->panelTitle().toUpper())).status == Result::Status::Ok);
        CHECK_FALSE(dockKaraoke->isClosed());
        CHECK(wait([&] { return karaoke->isVisible() && composer->isVisible(); }));
        // an open panel stays open (the preparation is repeatable)
        CHECK(action::showPanel(with(composer->panelTitle())).status == Result::Status::Ok);
        CHECK_FALSE(dockComposer->isClosed());
        // a single value without a key
        dockComposer->toggleView(false);
        CHECK(action::showPanel(value("composer")).status == Result::Status::Ok);
        CHECK_FALSE(dockComposer->isClosed());
        // something that does not exist names the known ids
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

        // The store of the current layer into a folder of its own — never that of the app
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
        CHECK(nodes() > 0);                              // the layer now carries the preset
        CHECK(MultiEffectVisualizer::karaokeLayer());     // and is switched on
        CHECK(QFileInfo::exists(store));                 // the store is that of the test
        // repeatable: a second time counts as done too, the layer stays on
        CHECK(action::loadKaraoke(run.widget, root(), preset).status == Result::Status::Ok);
        CHECK(MultiEffectVisualizer::karaokeLayer());
        // a file that is not a karaoke preset: failed, with the name in the response
        const Result wrongButton = action::loadKaraoke(
            run.widget, root(), QJsonObject{{QStringLiteral("datei"), QStringLiteral("Solution.json")}});
        CHECK(wrongButton.status == Result::Status::Error);
        CHECK(wrongButton.text.contains(QStringLiteral("Solution.json")));
    }

    TEST_CASE("S105 Controller: load the DLL; register actions; connect to the tester (only on request)")
    {
        // Starts the tester `Sichttest.exe` (a window) — therefore only with
        // LUMIVIZ_SICHTTEST_PROBE=<folder with LumiViz.exe and SichttestSteuerung1.dll>.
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
        // the DLL names its version (headers from package v0.3.1 on); the interface is S 1
        MESSAGE("DLL: " << controller->dllVersion().toStdString());
        CHECK(controller->dllVersion().contains(QStringLiteral("interface S 1.")));
        CHECK_FALSE(controller->dllVersion().startsWith(QLatin1Char(' ')));  // the product is not empty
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
        // the same name a second time is rejected
        CHECK_FALSE(controller->action(QStringLiteral("fit"), QStringLiteral("x"), QString(),
                                      [](const QJsonObject&) { return lumi::sichttest::ok(); }));
        // so is a name outside [a-z0-9_.]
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
        // stay connected for a while, then close cleanly
        clock.restart();
        (void)wait([&] { return clock.elapsed() > 1500; });
        CHECK(controller->state() == lumi::sichttest::Connector::State::Connected);
        clock.restart();
        controller.reset();
        MESSAGE("Closing took " << clock.elapsed() << " ms");
        CHECK(clock.elapsed() < 3000);
    }
}
