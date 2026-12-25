/**
 ****************************************************************************************
 * @file   test_ComposerPanel.cpp
 * @brief  Composer, stage C2b: the panel for viewing
 *         (docs/ui/Composer_Konzept.md §7)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * The panel on the real facade (`VisualizerWidget` with render thread): the
 * buttons operate the session, a click into the ruler jumps, a click on
 * a clip shows it in the clip row.
 *
 * `LUMIVIZ_COMPOSER_PANEL_IMAGE=<datei.png>` stores an image of the panel.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
 ****************************************************************************************
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "TestWindow.hpp"
#include "UI/panels/SettingsPanel.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "UI/widgets/VisualizerWidget.hpp"
#include "composer/Editing.hpp"
#include "composer/ComposerPanel.hpp"
#include "composer/FormPresets.hpp"
#include "composer/Composition.hpp"
#include "composer/CurveEditor.hpp"
#include "composer/Session.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneCache.hpp"
#include "services/CommandBus.hpp"
#include "services/EventBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "services/events/UIEvents.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QMenu>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QKeyEvent>
#include <QMimeData>
#include <QUrl>
#include <QWheelEvent>
#include <QElapsedTimer>
#include <QHelpEvent>
#include <QLabel>
#include <QMainWindow>
#include <QMenuBar>
#include <QToolTip>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QShortcut>
#include <QTemporaryDir>
#include <QThread>

#include <atomic>
#include <functional>
#include <thread>

using namespace lumi::multieffect;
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
        QCoreApplication::setApplicationName(QStringLiteral("ComposerPanel"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

QString colorPreset(const QTemporaryDir& dir, const QString& name, uint32_t color)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.color = color;
    clear.params = cp;
    root.children.push_back(std::move(clear));
    const QString filePath = dir.filePath(name);
    REQUIRE(saveChainToFile(root, filePath));
    return filePath;
}

VisualClip clip(const QString& file, std::int64_t start, std::int64_t end)
{
    VisualClip c;
    c.file = file;
    c.startMs = start;
    c.endMs = end;
    return c;
}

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

void click(QWidget& target, QPoint place)
{
    QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(place), QPointF(target.mapToGlobal(place)),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &pressure);
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(place), QPointF(target.mapToGlobal(place)),
                    Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &release);
}

}  // namespace

TEST_SUITE("ComposerPanel")
{
    TEST_CASE("S130 Open in Loop panel: the right-click on a loop clip — also without Edit")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        // A1: a song 0–10 s, a loop 10–30 s
        Composition k = newComposition();
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertSong(k, 1, QStringLiteral("C:/musik/eins.mp3"), 0, 10000) == 0);
        const QString loopFile = QStringLiteral("C:/loops/beat.lvloop");
        REQUIRE(insertSong(k, 1, loopFile, 10000, 20000) == 1);
        REQUIRE(isLoop(loopFile));

        Timeline axis;
        axis.resize(900, 320);
        axis.setComposition(k, true);
        (void)axis.grab();  // without a window the first resizeEvent only comes here
        QStringList requested;
        QObject::connect(&axis, &Timeline::openLoopInPanel,
                         [&requested](const QString& file) { requested << file; });

        // catch the menu: the names of the entries, and choose the loop entry if it is there
        QStringList names;
        bool selecting = true;
        lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
            names.clear();
            QAction* loopEntry = nullptr;
            for (QAction* a : menu.actions())
            {
                names << a->objectName();
                if (a->objectName() == QStringLiteral("composerOpenInLoopPanel")) loopEntry = a;
            }
            return selecting ? loopEntry : nullptr;
        });
        const auto right = [&](std::int64_t ms) {
            // the middle of row A1 (yOfRow returns the middle), below the handles at the top of the clip
            const QPoint place(axis.xOf(ms), axis.yOfRow(1) + 4);
            QContextMenuEvent event(QContextMenuEvent::Mouse, place, axis.mapToGlobal(place));
            QCoreApplication::sendEvent(&axis, &event);
        };

        // without Edit: the entry is there, choosing it reports the file
        REQUIRE_FALSE(axis.edit());
        right(20000);
        CHECK(names.contains(QStringLiteral("composerOpenInLoopPanel")));
        CHECK(requested == QStringList{loopFile});
        // on the song: no such entry
        right(5000);
        CHECK_FALSE(names.contains(QStringLiteral("composerOpenInLoopPanel")));
        CHECK(requested.size() == 1);
        // with Edit: likewise, beside the editing entries
        axis.setEditing(true);
        right(20000);
        CHECK(names.contains(QStringLiteral("composerOpenInLoopPanel")));
        CHECK(names.contains(QStringLiteral("composerClipEnabled")));
        CHECK(requested.size() == 2);
        selecting = false;
        right(5000);
        CHECK_FALSE(names.contains(QStringLiteral("composerOpenInLoopPanel")));
        lumi::ui::setMenuObserverForTests({});

        // the panel puts the request on the bus as a LoadLoopEvent — like the double-click in the Audio Browser
        ServiceContainer services;
        services.registerSingleton<IEventBus>([](ServiceContainer&) { return std::make_unique<EventBus>(); });
        QStringList atBus;
        const auto subscription = services.tryResolve<IEventBus>()->subscribeScoped<LoadLoopEvent>(
            [&atBus](const LoadLoopEvent& e) { atBus << QString::fromStdString(e.path); });
        ComposerPanel panel(services);
        Q_EMIT panel.timeline()->openLoopInPanel(loopFile);
        CHECK(atBus == QStringList{loopFile});
    }

    TEST_CASE("C2b Panel: the time as text")
    {
        CHECK(ComposerPanel::timeText(0) == QStringLiteral("0:00.0"));
        CHECK(ComposerPanel::timeText(83400) == QStringLiteral("1:23.4"));
        CHECK(ComposerPanel::timeText(59999) == QStringLiteral("0:59.9"));
        CHECK(ComposerPanel::timeText(3600000) == QStringLiteral("60:00.0"));
        CHECK(ComposerPanel::timeText(-5) == QStringLiteral("0:00.0"));
    }

    TEST_CASE("C2b Panel: buttons and ruler and clips operate the session of the window")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        Composition k;
        Channel bottom;
        bottom.name = QStringLiteral("CH1");
        bottom.clips = {clip(red, 0, 20000), clip(blue, 30000, 60000)};
        bottom.clips[0].setFades(3000, 5000);
        Channel top;
        top.name = QStringLiteral("CH2");
        top.clips = {clip(blue, 15000, 35000)};
        top.clips[0].mixMode = MixMode::Additive;
        k.channels = {bottom, top};
        const QString file = dir.filePath(QStringLiteral("probe.lvcomp"));
        REQUIRE(saveComposition(k, file));

        ServiceContainer services;
        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        if (!widget.hasVisualizer() || !wait([&] { return widget.isVisible(); }))
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }

        ComposerPanel panel(services);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 260);
        testwindow::placeWindow(panel);
        panel.show();
        REQUIRE(wait([&] { return panel.timeline()->width() > 400; }));

        auto* on = panel.findChild<QCheckBox*>(QStringLiteral("composerAn"));
        auto* play = panel.findChild<QPushButton*>(QStringLiteral("composerPlay"));
        auto* stop = panel.findChild<QPushButton*>(QStringLiteral("composerStop"));
        auto* loop = panel.findChild<QPushButton*>(QStringLiteral("composerLoop"));
        auto* resume = panel.findChild<QPushButton*>(QStringLiteral("composerResume"));
        auto* time = panel.findChild<QLabel*>(QStringLiteral("composerZeit"));
        auto* name = panel.findChild<QLabel*>(QStringLiteral("composerDatei"));
        auto* clipRow = panel.findChild<QLabel*>(QStringLiteral("composerClip"));
        REQUIRE(on != nullptr);
        REQUIRE(play != nullptr);
        REQUIRE(stop != nullptr);
        REQUIRE(loop != nullptr);
        REQUIRE(resume != nullptr);
        REQUIRE(time != nullptr);
        REQUIRE(name != nullptr);
        REQUIRE(clipRow != nullptr);
        Session* session = panel.session();
        REQUIRE(session == Session::find(widget));
        Timeline* axis = panel.timeline();

        // --- nothing loaded: nothing to operate
        CHECK_FALSE(on->isEnabled());
        CHECK_FALSE(play->isEnabled());
        CHECK_FALSE(stop->isEnabled());
        CHECK(time->text().isEmpty());
        CHECK(clipRow->text().isEmpty());

        // --- loaded (via the session, as the menu does it): the panel follows
        REQUIRE(session->load(file));
        CHECK(on->isEnabled());
        CHECK_FALSE(on->isChecked());  // loaded is not on
        CHECK(play->isEnabled());
        CHECK(name->text() == QStringLiteral("probe.lvcomp"));
        CHECK(time->text() == QStringLiteral("0:00.0 / 1:00.0"));
        CHECK(clipRow->text() == QStringLiteral("No clip selected"));
        // the axis shows the whole length and some room after it (C3b: for dragging beyond the end)
        CHECK(axis->xOf(0) == Timeline::kHeaderWidth);
        CHECK(Timeline::displayLength(session->composition()) == 72000);
        CHECK(axis->xOf(72000) == axis->width() - Timeline::kBorder);
        CHECK(axis->xOf(60000) < axis->width() - Timeline::kBorder - 50);
        CHECK(axis->positionOf(axis->xOf(30000)) == doctest::Approx(30000).epsilon(0.01));
        // CH1 is in the topmost row (decision Patrik S95)
        CHECK(axis->channelOfRow(0) == 0);
        CHECK(axis->channelOfRow(1) == 1);

        // --- click clips
        click(*axis, QPoint(axis->xOf(25000), axis->yOfRow(1)));  // CH2, blue
        CHECK(axis->selectedChannel() == 1);
        CHECK(axis->selectedClip() == 0);
        CHECK(clipRow->text() ==
              QStringLiteral("CH2 · Blau.lvfx · 0:15.0 – 0:35.0 · Additive"));
        click(*axis, QPoint(axis->xOf(45000), axis->yOfRow(0)));  // CH1, second clip
        CHECK(axis->selectedChannel() == 0);
        CHECK(axis->selectedClip() == 1);
        CHECK(clipRow->text().startsWith(QStringLiteral("CH1 · Blau.lvfx · 0:30.0 – 1:00.0")));
        click(*axis, QPoint(axis->xOf(25000), axis->yOfRow(0)));  // Gap in CH1
        CHECK(axis->selection() == nullptr);
        CHECK(clipRow->text() == QStringLiteral("No clip selected"));

        // --- click into the ruler with the Composer off: remembers the position
        click(*axis, QPoint(axis->xOf(30000), 6));
        CHECK(session->positionMs() == axis->positionOf(axis->xOf(30000)));
        CHECK_FALSE(session->on());
        // the time shows the position of the click (rounded to the pixel)
        CHECK(time->text().startsWith(ComposerPanel::timeText(session->positionMs())));
        CHECK(session->positionMs() == doctest::Approx(30000).epsilon(0.01));

        // --- Composer on
        on->click();
        REQUIRE(session->on());
        CHECK(on->isChecked());
        CHECK_FALSE(session->running());

        // --- Play / Pause with one button, Stop
        play->click();
        CHECK(session->running());
        CHECK(play->toolTip() == QStringLiteral("Pause"));
        REQUIRE(wait([&] { return session->positionMs() > 30100; }));
        CHECK(time->text().startsWith(QStringLiteral("0:30.")));
        play->click();
        CHECK_FALSE(session->running());
        CHECK(play->toolTip() == QStringLiteral("Play"));
        click(*axis, QPoint(axis->xOf(10000), 6));  // Jump with the Composer running
        CHECK(session->positionMs() == axis->positionOf(axis->xOf(10000)));
        stop->click();
        CHECK(session->positionMs() == 0);
        CHECK(session->on());

        // --- Loop and Resume
        CHECK_FALSE(session->loop());
        loop->click();
        CHECK(session->loop());
        CHECK(loop->isChecked());
        CHECK_FALSE(Session::resumeOn());
        CHECK(resume->styleSheet().isEmpty());
        resume->click();
        CHECK(Session::resumeOn());
        CHECK(resume->isChecked());
        CHECK_FALSE(resume->styleSheet().isEmpty());  // blue: on
        CHECK(resume->toolTip().contains(QStringLiteral("(ON)")));
        resume->click();
        CHECK_FALSE(Session::resumeOn());
        // Sichttest 11 (S130): the click already toggles the button before the panel does —
        // it stayed blue and said "ON" although Resume was off
        CHECK_FALSE(resume->isChecked());
        CHECK(resume->styleSheet().isEmpty());
        CHECK_FALSE(resume->toolTip().contains(QStringLiteral("(ON)")));

        const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_IMAGE");
        if (!image.isEmpty())
        {
            click(*axis, QPoint(axis->xOf(25000), axis->yOfRow(1)));
            session->jumpTo(22000);
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(image));
        }

        // --- Composer off via the switch; the composition stays
        on->click();
        CHECK_FALSE(session->on());
        CHECK_FALSE(on->isChecked());
        CHECK(session->loaded());

        // --- Close Composition: the panel is empty again
        session->unload();
        CHECK_FALSE(on->isEnabled());
        CHECK(name->text().isEmpty());
        CHECK(time->text().isEmpty());
        CHECK(clipRow->text().isEmpty());
    }

    TEST_CASE("C3a Panel: editing only with the Edit switch — drag; delete; blend mode; Undo; Save")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        Composition k;
        Channel bottom;
        bottom.name = QStringLiteral("CH1");
        bottom.clips = {clip(red, 0, 20000), clip(blue, 30000, 60000)};
        Channel top;
        top.name = QStringLiteral("CH2");
        top.clips = {clip(blue, 42000, 52000)};
        k.channels = {bottom, top};
        const QString file = dir.filePath(QStringLiteral("probe.lvcomp"));
        REQUIRE(saveComposition(k, file));

        ServiceContainer services;
        services.registerSingleton<ICommandBus>(
            [](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);
        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        if (!widget.hasVisualizer() || !wait([&] { return widget.isVisible(); }))
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }

        ComposerPanel panel(services);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 260);
        testwindow::placeWindow(panel);
        panel.show();
        REQUIRE(wait([&] { return panel.timeline()->width() > 400; }));
        Session* session = panel.session();
        Timeline* axis = panel.timeline();
        auto* edit = panel.findChild<QCheckBox*>(QStringLiteral("composerEdit"));
        auto* saving = panel.findChild<QPushButton*>(QStringLiteral("composerSave"));
        auto* name = panel.findChild<QLabel*>(QStringLiteral("composerDatei"));
        auto* mixMode = panel.findChild<QComboBox*>(QStringLiteral("composerMischart"));
        auto* clipRow = panel.findChild<QLabel*>(QStringLiteral("composerClip"));
        REQUIRE(edit != nullptr);
        REQUIRE(saving != nullptr);
        REQUIRE(name != nullptr);
        REQUIRE(mixMode != nullptr);
        REQUIRE(clipRow != nullptr);
        CHECK_FALSE(edit->isEnabled());  // nothing loaded

        REQUIRE(session->load(file));
        const auto ch1 = [&]() -> const std::vector<VisualClip>& {
            return session->composition().channels[0].clips;
        };
        const auto tension = [&](std::int64_t fromMs, std::int64_t targetMs, int row,
                             Qt::KeyboardModifiers keys = Qt::NoModifier, int offsetPx = 0,
                             int targetRow = -1) {
            const QPoint a(axis->xOf(fromMs) + offsetPx, axis->yOfRow(row));
            const QPoint b(axis->xOf(targetMs) + offsetPx,
                           axis->yOfRow(targetRow < 0 ? row : targetRow));
            QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(a), QPointF(axis->mapToGlobal(a)),
                              Qt::LeftButton, Qt::LeftButton, keys);
            QCoreApplication::sendEvent(axis, &pressure);
            for (int i = 1; i <= 4; ++i)
            {
                const QPoint m = a + (b - a) * i / 4;
                QMouseEvent dragMove(QEvent::MouseMove, QPointF(m), QPointF(axis->mapToGlobal(m)),
                                 Qt::NoButton, Qt::LeftButton, keys);
                QCoreApplication::sendEvent(axis, &dragMove);
            }
            QMouseEvent release(QEvent::MouseButtonRelease, QPointF(b), QPointF(axis->mapToGlobal(b)),
                            Qt::LeftButton, Qt::NoButton, keys);
            QCoreApplication::sendEvent(axis, &release);
        };

        // --- Edit off (default): a drag changes nothing, the blend mode is locked
        CHECK(edit->isEnabled());
        CHECK_FALSE(edit->isChecked());
        tension(10000, 15000, 0);
        CHECK(ch1()[0].startMs == 0);
        CHECK_FALSE(session->unsaved());
        CHECK(axis->selectedClip() == 0);  // it is still clicked
        CHECK_FALSE(mixMode->isEnabled());
        CHECK_FALSE(saving->isEnabled());
        CHECK_FALSE(bus->canUndo());

        // --- Edit on: move, onto the 1 s grid
        edit->click();
        REQUIRE(axis->edit());
        CHECK(mixMode->isEnabled());
        tension(10000, 15000, 0);
        CHECK(ch1()[0].startMs == 5000);
        CHECK(ch1()[0].endMs == 25000);
        CHECK(session->unsaved());
        CHECK(name->text() == QStringLiteral("probe.lvcomp *"));
        CHECK(saving->isEnabled());
        CHECK(clipRow->text().startsWith(QStringLiteral("CH1 · Rot.lvfx · 0:05.0 – 0:25.0")));

        // --- undo and redo via the CommandBus of the app
        REQUIRE(bus->canUndo());
        CHECK(bus->undoDescription() == "Move clip");
        REQUIRE(bus->undo());
        CHECK(ch1()[0].startMs == 0);
        CHECK_FALSE(session->unsaved());
        CHECK(name->text() == QStringLiteral("probe.lvcomp"));
        REQUIRE(bus->redo());
        CHECK(ch1()[0].startMs == 5000);

        // --- without a modifier key the clip stops at its neighbor: flush in front of blue
        tension(15000, 24000, 0);
        CHECK(ch1()[0].startMs == 10000);
        CHECK(ch1()[0].endMs == 30000);
        REQUIRE(bus->undo());
        CHECK(ch1()[0].startMs == 5000);

        // --- the right edge: snaps to the edge of the clip in the other channel (42 s does not touch it)
        tension(25000, 27300, 0, Qt::NoModifier, -3);
        CHECK(ch1()[0].startMs == 5000);
        CHECK(ch1()[0].endMs == 27000);
        CHECK(bus->undoDescription() == "Resize clip");
        // free with Alt: not on the grid
        tension(27000, 28400, 0, Qt::AltModifier, -3);
        CHECK(ch1()[0].endMs > 27000);
        CHECK(ch1()[0].endMs % 1000 != 0);
        REQUIRE(bus->undo());
        CHECK(ch1()[0].endMs == 27000);

        // --- Ctrl: the neighbor is shortened; Ctrl+Shift: it moves along
        tension(15000, 22000, 0, Qt::ControlModifier);
        CHECK(ch1()[0].startMs == 12000);
        CHECK(ch1()[0].endMs == 34000);
        CHECK(ch1()[1].startMs == 34000);
        CHECK(ch1()[1].endMs == 60000);
        REQUIRE(bus->undo());
        CHECK(ch1()[1].startMs == 30000);
        tension(15000, 22000, 0, Qt::ControlModifier | Qt::ShiftModifier);
        CHECK(ch1()[0].endMs == 34000);
        CHECK(ch1()[1].startMs == 34000);
        CHECK(ch1()[1].endMs == 64000);
        CHECK(session->lengthMs() == 64000);
        REQUIRE(bus->undo());
        CHECK(session->lengthMs() == 60000);

        // --- dragged into the row below: the clip changes the channel
        tension(15000, 15000, 0, Qt::NoModifier, 0, 1);
        REQUIRE(ch1().size() == 1);
        CHECK(ch1()[0].startMs == 30000);
        REQUIRE(session->composition().channels[1].clips.size() == 2);
        CHECK(session->composition().channels[1].clips[0].startMs == 5000);
        CHECK(session->composition().channels[1].clips[0].endMs == 27000);
        CHECK(axis->selectedChannel() == 1);
        CHECK(axis->selectedClip() == 0);
        CHECK(clipRow->text().startsWith(QStringLiteral("CH2 · Rot.lvfx · 0:05.0 – 0:27.0")));
        // and further right onto the clip there: without a modifier key it stops flush in front of it
        tension(15000, 35000, 1);
        CHECK(session->composition().channels[1].clips[0].startMs == 20000);
        CHECK(session->composition().channels[1].clips[0].endMs == 42000);
        REQUIRE(bus->undo());
        REQUIRE(bus->undo());
        REQUIRE(ch1().size() == 2);
        CHECK(ch1()[0].startMs == 5000);
        CHECK(session->composition().channels[1].clips.size() == 1);

        // --- blend mode of the clicked clip
        click(*axis, QPoint(axis->xOf(47000), axis->yOfRow(1)));  // CH2
        REQUIRE(axis->selectedChannel() == 1);
        CHECK(mixMode->currentIndex() == 0);
        Q_EMIT mixMode->activated(static_cast<int>(MixMode::Maximum));
        CHECK(session->composition().channels[1].clips[0].mixMode == MixMode::Maximum);
        CHECK(clipRow->text().endsWith(QStringLiteral("Maximum")));
        CHECK(bus->undoDescription() == "Change blend mode");

        // --- Del deletes the clicked clip
        QKeyEvent deleteKey(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        QCoreApplication::sendEvent(axis, &deleteKey);
        CHECK(session->composition().channels[1].clips.empty());
        CHECK(axis->selection() == nullptr);
        REQUIRE(bus->undo());
        CHECK(session->composition().channels[1].clips.size() == 1);

        // --- Save writes to the loaded file; nothing is unsaved afterwards
        REQUIRE(session->unsaved());
        saving->click();
        CHECK_FALSE(session->unsaved());
        CHECK(name->text() == QStringLiteral("probe.lvcomp"));
        Composition loaded;
        REQUIRE(loadComposition(file, loaded));
        CHECK(loaded.channels[0].clips[0].endMs == 27000);
        CHECK(loaded.channels[1].clips[0].mixMode == MixMode::Maximum);

        // --- the end (finding Patrik S95): it follows the last clip until "Fixed end" is set
        auto* fixedEnd = panel.findChild<QCheckBox*>(QStringLiteral("composerFixedEnd"));
        auto* endTime = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerEndTime"));
        REQUIRE(fixedEnd != nullptr);
        REQUIRE(endTime != nullptr);
        CHECK(fixedEnd->isEnabled());
        CHECK_FALSE(fixedEnd->isChecked());
        CHECK_FALSE(endTime->isEnabled());
        CHECK(endTime->value() == doctest::Approx(60.0));
        tension(60000, 50000, 0, Qt::NoModifier, -3);  // the right edge of the last clip inward
        CHECK(ch1()[1].endMs == 50000);
        CHECK(session->lengthMs() == 52000);  // now the clip in CH2 ends last
        CHECK(endTime->value() == doctest::Approx(52.0));
        fixedEnd->click();  // fixed: at the present position
        CHECK(session->composition().lengthMs == 52000);
        CHECK(endTime->isEnabled());
        endTime->setValue(70.0);
        CHECK(session->lengthMs() == 70000);
        tension(50000, 40000, 0, Qt::NoModifier, -3);  // the clip gets shorter — the fixed end stays
        CHECK(ch1()[1].endMs == 40000);
        CHECK(session->lengthMs() == 70000);
        if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_IMAGE"); !image.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(image + QStringLiteral(".ende.png")));
        }
        fixedEnd->click();  // follow again
        CHECK(session->composition().lengthMs == 0);
        CHECK(session->lengthMs() == 52000);
        CHECK_FALSE(endTime->isEnabled());
        for (int i = 0; i < 5; ++i) REQUIRE(bus->undo());  // follow, shorter, 70 s, fixed, edge
        CHECK(ch1()[1].endMs == 60000);
        CHECK(session->lengthMs() == 60000);
        CHECK_FALSE(fixedEnd->isChecked());
        CHECK_FALSE(session->unsaved());

        // --- the loop of the composition (S99): Loop overlap and Songs overlap themselves
        //     belong to the composition, go through undo, and the timeline shows the windows
        {
            auto* overlap = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerLoopOverlap"));
            auto* songsOverlap = panel.findChild<QCheckBox*>(QStringLiteral("composerSongsTwice"));
            auto* axis = panel.findChild<Timeline*>();
            REQUIRE(overlap != nullptr);
            REQUIRE(songsOverlap != nullptr);
            REQUIRE(axis != nullptr);
            CHECK(overlap->isEnabled());  // Edit is on
            CHECK(overlap->value() == doctest::Approx(0.0));
            CHECK(songsOverlap->isChecked());
            overlap->setValue(12.5);
            CHECK(session->composition().overlapMs == 12500);
            CHECK(session->composition().roundTripMs() == 47500);
            CHECK(session->unsaved());
            songsOverlap->click();
            CHECK_FALSE(session->composition().songsOverlap);
            auto* visualsOverlap = panel.findChild<QCheckBox*>(QStringLiteral("composerVisualsTwice"));
            REQUIRE(visualsOverlap != nullptr);
            CHECK(visualsOverlap->isEnabled());
            CHECK_FALSE(visualsOverlap->isChecked());  // default off
            visualsOverlap->click();
            CHECK(session->composition().visualsOverlap);
            REQUIRE(bus->undo());
            CHECK_FALSE(session->composition().visualsOverlap);
            CHECK_FALSE(visualsOverlap->isChecked());
            // the Limiter check box (G4b a, S127): in the same row, default on, one undo step
            auto* limiter = panel.findChild<QCheckBox*>(QStringLiteral("composerLimiter"));
            REQUIRE(limiter != nullptr);
            CHECK(limiter->isEnabled());
            CHECK(limiter->isChecked());
            CHECK(limiter->isVisible());
            CHECK(limiter->parentWidget() == visualsOverlap->parentWidget());
            limiter->click();
            CHECK_FALSE(session->composition().limiter);
            CHECK(bus->undoDescription() == "Turn off limiter");
            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_IMAGE"); !image.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(panel.grab().save(image + QStringLiteral(".limiter.png")));
            }
            REQUIRE(bus->undo());
            CHECK(session->composition().limiter);
            CHECK(limiter->isChecked());
            // the timeline has the changed composition, and it knows the Loop switch
            const bool loopBefore = session->loop();
            session->setLoop(true);
            QCoreApplication::processEvents();
            QThread::msleep(80);  // a tick of the panel
            QCoreApplication::processEvents();
            CHECK(axis->loop());
            CHECK(axis->secondPositionMs() == -1);  // the clock is at the front: no end that plays into it
            // the fade of the whole composition: two fields, via undo, wedges in the ruler
            auto* fadeIn = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerFadeIn"));
            auto* fadeOut = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerFadeOut"));
            REQUIRE(fadeIn != nullptr);
            REQUIRE(fadeOut != nullptr);
            CHECK(fadeIn->isEnabled());
            CHECK(fadeIn->value() == doctest::Approx(0.0));
            fadeIn->setValue(6.0);
            fadeOut->setValue(9.0);
            CHECK(session->composition().fadeInMs == 6000);
            CHECK(session->composition().fadeOutMs == 9000);
            CHECK(session->composition().fadeAt(3000) == doctest::Approx(0.5));
            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_IMAGE"); !image.isEmpty())
            {
                // for the image the second marker by hand: this is how the window looks while running
                axis->setPosition(4000);
                axis->setLoop(true, 51500);
                CHECK(panel.grab().save(image + QStringLiteral(".schleife.png")));
            }
            session->setLoop(loopBefore);
            // undo takes everything back, the fields follow
            REQUIRE(bus->undo());
            CHECK(session->composition().fadeOutMs == 0);
            CHECK(fadeOut->value() == doctest::Approx(0.0));
            REQUIRE(bus->undo());
            CHECK(session->composition().fadeInMs == 0);
            CHECK(fadeIn->value() == doctest::Approx(0.0));
            REQUIRE(bus->undo());
            CHECK(session->composition().songsOverlap);
            CHECK(songsOverlap->isChecked());
            REQUIRE(bus->undo());
            CHECK(session->composition().overlapMs == 0);
            CHECK(overlap->value() == doctest::Approx(0.0));
            CHECK_FALSE(session->unsaved());
            // without Edit the fields are locked
            edit->click();
            CHECK_FALSE(overlap->isEnabled());
            CHECK_FALSE(songsOverlap->isEnabled());
            edit->click();
            CHECK(overlap->isEnabled());
        }

        // --- the level curve of the whole composition (S100, decision Patrik F7 c): the row
        //     MASTER below the ruler — clickable like a clip, with handles, segments at
        //     a fixed time and the Curve Editor; all via undo
        {
            const int master = Timeline::kMaster;
            const auto dragPoint = [&](QPoint a, QPoint b) {
                QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(a), QPointF(axis->mapToGlobal(a)),
                                  Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
                QCoreApplication::sendEvent(axis, &pressure);
                for (int i = 1; i <= 4; ++i)
                {
                    const QPoint m = a + (b - a) * i / 4;
                    QMouseEvent moved(QEvent::MouseMove, QPointF(m), QPointF(axis->mapToGlobal(m)),
                                       Qt::NoButton, Qt::LeftButton, Qt::AltModifier);  // Alt: without snapping
                    QCoreApplication::sendEvent(axis, &moved);
                }
                QMouseEvent release(QEvent::MouseButtonRelease, QPointF(b), QPointF(axis->mapToGlobal(b)),
                                Qt::LeftButton, Qt::NoButton, Qt::AltModifier);
                QCoreApplication::sendEvent(axis, &release);
            };
            auto* fadeIn = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerFadeIn"));
            REQUIRE(fadeIn != nullptr);
            REQUIRE_FALSE(session->composition().hasCurve());
            const int channelRowBefore = axis->yOfRow(0);
            CHECK(channelRowBefore > Timeline::kChannelsTop);  // the channels start below the MASTER row

            // a click into the row selects the curve — no clip of a channel
            const QPoint center(axis->xOf(30000), axis->yOfRow(Timeline::rowOf(Timeline::kMaster)));  // MASTER, the topmost of the three
            dragPoint(center, center);
            CHECK(axis->isTotalSelected());
            REQUIRE(axis->selection() != nullptr);
            CHECK(axis->selection()->durationMs() == 60000);
            CHECK_FALSE(mixMode->isEnabled());
            CHECK_FALSE(axis->copy());  // it is not a clip
            QKeyEvent deleteKey(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &deleteKey);  // Del deletes nothing
            CHECK(session->lengthMs() == 60000);
            CHECK_FALSE(session->unsaved());
            CHECK(axis->fadeHandle(master, 0, true).x() >= 0);  // the handle sits at the start, even without a fade

            // the field Fade in: the handle of the fade is in the row at 6 s
            fadeIn->setValue(6.0);
            const QPoint grip = axis->fadeHandle(master, 0, true);
            REQUIRE(grip.x() >= 0);
            CHECK(std::abs(grip.x() - axis->xOf(6000)) <= 1);
            CHECK(grip.y() < Timeline::kChannelsTop);
            CHECK(grip.y() > Timeline::kRulerHeight);
            // drag the handle: the duration follows, and so does the field
            dragPoint(grip, QPoint(axis->xOf(12000), grip.y()));
            CHECK(std::llabs(session->composition().fadeInMs - 12000) <= 400);
            CHECK(fadeIn->value() == doctest::Approx(session->composition().fadeInMs / 1000.0).epsilon(0.02));
            CHECK(axis->isTotalSelected());
            // the shape (the path of the right-click)
            axis->setFadeShape(master, 0, true, CurveShape::SCurve);
            CHECK(session->composition().fadeInShape.points.front().shape == CurveShape::SCurve);

            // a segment at 30 s: it lies at a fixed time, the Curve Editor opens
            axis->addSegment(master, 0, 30000);
            REQUIRE(session->composition().totalSegments.size() == 1);
            CHECK(session->composition().totalSegments[0].centerMs == 30000);
            CHECK(session->composition().fadeAt(30000) == doctest::Approx(0.0));
            CurveWindow* curves = panel.curveWindow();
            REQUIRE(curves != nullptr);
            CHECK(curves->hasCurve());
            CHECK(curves->part() == Part{PartKind::Segment, 0});
            // drag the diamond: it moves
            const QPoint diamond = axis->segmentHandle(master, 0, 0, 0);
            REQUIRE(diamond.x() >= 0);
            CHECK(diamond.y() < Timeline::kChannelsTop);
            dragPoint(diamond, QPoint(axis->xOf(40000), diamond.y()));
            REQUIRE(session->composition().totalSegments.size() == 1);
            CHECK(std::llabs(session->composition().totalSegments[0].centerMs - 40000) <= 400);
            // the Curve Editor changes the curve of the composition, not that of a clip
            REQUIRE(axis->selection() != nullptr);
            Clip fromEditor = *axis->selection();
            fromEditor.baseLevel = 0.5;
            Q_EMIT curves->clipChanged(fromEditor, QStringLiteral("Change base level"));
            CHECK(session->composition().baseLevel == doctest::Approx(0.5));
            CHECK(session->composition().totalSegments.size() == 1);
            CHECK(std::llabs(session->composition().totalSegments[0].centerMs - 40000) <= 400);
            CHECK(ch1()[1].baseLevel == doctest::Approx(1.0));
            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_IMAGE"); !image.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(panel.grab().save(image + QStringLiteral(".master.png")));
            }
            // delete the segment
            axis->removeSegment(master, 0, 0);
            CHECK(session->composition().totalSegments.empty());
            // undo takes everything back: seven steps
            for (int i = 0; i < 7; ++i) REQUIRE(bus->undo());
            CHECK_FALSE(session->composition().hasCurve());
            CHECK(fadeIn->value() == doctest::Approx(0.0));
            CHECK_FALSE(session->unsaved());
            curves->close();

            // the right edge of the row (Patrik's request S100): with Fixed end, drag the end —
            // without Fixed end the end follows the last clip, the edge cannot be dragged
            const auto edge = [&] {
                return QPoint(axis->xOf(session->lengthMs()) - 2, axis->yOfRow(Timeline::rowOf(Timeline::kMaster)) + 6);
            };
            dragPoint(edge(), QPoint(axis->xOf(70000), edge().y()));
            CHECK(session->composition().lengthMs == 0);
            CHECK(session->lengthMs() == 60000);
            CHECK_FALSE(session->unsaved());
            auto* fixed = panel.findChild<QCheckBox*>(QStringLiteral("composerFixedEnd"));
            auto* time = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerEndTime"));
            REQUIRE(fixed != nullptr);
            REQUIRE(time != nullptr);
            fixed->click();
            REQUIRE(session->composition().lengthMs == 60000);
            dragPoint(edge(), QPoint(axis->xOf(70000), edge().y()));
            CHECK(std::llabs(session->lengthMs() - 70000) <= 400);
            CHECK(time->value() == doctest::Approx(session->lengthMs() / 1000.0).epsilon(0.02));
            CHECK(axis->isTotalSelected());
            REQUIRE(bus->undo());  // the drag
            CHECK(session->lengthMs() == 60000);
            REQUIRE(bus->undo());  // Fixed end
            CHECK(session->composition().lengthMs == 0);
            CHECK_FALSE(session->unsaved());

            // --- S101 (decision Patrik AM1: a): below MASTER the rows VISUAL and AUDIO —
            //     the same paths, each with a curve of its own
            CHECK(axis->yOfRow(Timeline::rowOf(Timeline::kMaster)) < axis->yOfRow(Timeline::rowOf(Timeline::kMasterVisual)));
            CHECK(axis->yOfRow(Timeline::rowOf(Timeline::kMasterVisual)) < axis->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)));
            CHECK(axis->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)) < Timeline::kChannelsTop);
            const QPoint audioCenter(axis->xOf(30000), axis->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)));
            dragPoint(audioCenter, audioCenter);
            CHECK(axis->isTotalSelected());
            CHECK(axis->selectedMasterKind() == MasterKind::Audio);
            REQUIRE(axis->selection() != nullptr);
            CHECK(axis->selection()->durationMs() == 60000);
            CHECK_FALSE(axis->copy());
            // a segment in the audio master: the audio drops out there, the image does not
            axis->addSegment(Timeline::kMasterAudio, 0, 30000);
            REQUIRE(session->composition().audioCurve.pieces.size() == 1);
            CHECK(session->composition().audioCurve.pieces[0].centerMs == 30000);
            CHECK(session->composition().audioLevelAt(30000) == doctest::Approx(0.0));
            CHECK(session->composition().visualLevelAt(30000) == doctest::Approx(1.0));
            CHECK(session->composition().totalSegments.empty());
            // the handle of the fade-in in the visual master: dragging makes a fade only for the image
            const QPoint imageCenter(axis->xOf(30000), axis->yOfRow(Timeline::rowOf(Timeline::kMasterVisual)));
            dragPoint(imageCenter, imageCenter);
            CHECK(axis->selectedMasterKind() == MasterKind::Image);
            const QPoint imageHandle = axis->fadeHandle(Timeline::kMasterVisual, 0, true);
            REQUIRE(imageHandle.x() >= 0);
            CHECK(imageHandle.y() > axis->yOfRow(Timeline::rowOf(Timeline::kMaster)));
            CHECK(imageHandle.y() < axis->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)));
            dragPoint(imageHandle, QPoint(axis->xOf(10000), imageHandle.y()));
            CHECK(std::llabs(session->composition().visualCurve.fadeInMs - 10000) <= 400);
            CHECK(session->composition().fadeInMs == 0);
            CHECK(session->composition().audioCurve.fadeInMs == 0);
            CHECK(fadeIn->value() == doctest::Approx(0.0));  // the field Fade in belongs to MASTER
            // the fixed end can only be dragged at MASTER
            fixed->click();
            const QPoint audioEdge(axis->xOf(session->lengthMs()) - 2, axis->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)) + 4);
            dragPoint(audioEdge, QPoint(axis->xOf(70000), audioEdge.y()));
            CHECK(session->lengthMs() == 60000);
            REQUIRE(bus->undo());  // Fixed end
            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_IMAGE"); !image.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(panel.grab().save(image + QStringLiteral(".master3.png")));
            }
            REQUIRE(bus->undo());  // the fade in the image
            REQUIRE(bus->undo());  // the segment in the audio
            CHECK_FALSE(session->composition().hasCurve(MasterKind::Image));
            CHECK_FALSE(session->composition().hasCurve(MasterKind::Audio));
            CHECK_FALSE(session->unsaved());

            // --- S101 (decision Patrik KS1: a): the fourth row, KARAOKE — and the check box
            const int karaokeRow = Timeline::rowOf(Timeline::kMasterKaraoke);
            CHECK(karaokeRow == -1);  // the lowest of the master rows
            CHECK(Timeline::rowOf(Timeline::kMaster) == -Timeline::kMasterRows);
            CHECK(axis->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)) < axis->yOfRow(karaokeRow));
            CHECK(axis->yOfRow(karaokeRow) < Timeline::kChannelsTop);
            const QPoint karaokeCenter(axis->xOf(30000), axis->yOfRow(karaokeRow));
            dragPoint(karaokeCenter, karaokeCenter);
            CHECK(axis->selectedMasterKind() == MasterKind::Karaoke);
            axis->addSegment(Timeline::kMasterKaraoke, 0, 30000);
            REQUIRE(session->composition().karaokeCurve.pieces.size() == 1);
            CHECK(session->composition().karaokeLevelAt(30000) == doctest::Approx(0.0));
            CHECK(session->composition().karaokeLevelAt(10000) == doctest::Approx(1.0));
            CHECK(session->composition().visualLevelAt(30000) == doctest::Approx(1.0));
            CHECK(session->composition().audioLevelAt(30000) == doctest::Approx(1.0));
            REQUIRE(bus->undo());
            CHECK_FALSE(session->composition().hasCurve(MasterKind::Karaoke));
            // the Karaoke check box switches the layer (the path of the Karaoke panel). That it
            // follows that panel's check box is checked by the case "Karaoke im Composer" in test_PaletteUi.cpp —
            // there is no event bus here.
            auto* karaoke = panel.findChild<QCheckBox*>(QStringLiteral("composerKaraoke"));
            REQUIRE(karaoke != nullptr);
            const bool wasOn = MultiEffectVisualizer::karaokeLayer();
            CHECK(karaoke->isChecked() == wasOn);
            karaoke->click();
            CHECK(MultiEffectVisualizer::karaokeLayer() == !wasOn);
            karaoke->click();
            CHECK(MultiEffectVisualizer::karaokeLayer() == wasOn);
            QSettings().remove(QStringLiteral("karaoke/enabled"));
            if (CurveWindow* open = panel.curveWindow()) open->close();
        }

        // --- channel colors (S100, decision Patrik K1 b): the loaded file has received its colors
        //     without counting as changed; setting and resetting via undo
        {
            REQUIRE_FALSE(session->unsaved());
            const std::int32_t previous = session->composition().channels[0].color;
            CHECK(previous == seriesColor(session->composition().channels[0].kind, 0));
            axis->colorChannel(0, 0x20C040);
            CHECK(session->composition().channels[0].color == 0x20C040);
            CHECK(session->unsaved());
            axis->colorChannel(0, 0x20C040);  // the same one once more: no step
            axis->colorChannel(0, -1);        // back to the series
            CHECK(session->composition().channels[0].color == previous);
            REQUIRE(bus->undo());
            CHECK(session->composition().channels[0].color == 0x20C040);
            REQUIRE(bus->undo());
            CHECK(session->composition().channels[0].color == previous);
            CHECK_FALSE(session->unsaved());
        }

        // --- move channels (S100, decision Patrik V1 a): by call (the path of the
        //     right-click) and by dragging the channel name; the selection follows its channel
        {
            const auto names = [&] {
                QStringList all;
                for (const Channel& k : session->composition().channels) all << k.name;
                return all;
            };
            axis->addChannel();  // so that there are certainly two
            const QStringList previous = names();
            const int last = static_cast<int>(previous.size()) - 1;
            REQUIRE(last >= 1);
            tension(10000, 10000, 0);  // a click on the first clip of CH1
            REQUIRE(axis->selectedChannel() == 0);
            const int clipBefore = axis->selectedClip();
            REQUIRE(clipBefore >= 0);
            const QString fileBefore = axis->selection()->file;

            axis->shiftChannel(0, last);
            QStringList expected = previous;
            expected.move(0, last);
            CHECK(names() == expected);
            CHECK(axis->selectedChannel() == last);  // the selection moved along
            CHECK(axis->selectedClip() == clipBefore);
            REQUIRE(axis->selection() != nullptr);
            CHECK(axis->selection()->file == fileBefore);
            axis->shiftChannel(0, 0);    // the same slot: no step
            axis->shiftChannel(0, 99);   // there is no such slot
            CHECK(names() == expected);
            REQUIRE(bus->undo());
            CHECK(names() == previous);

            // drag the name: from the first to the last row
            tension(0, 0, 0, Qt::NoModifier, -50, last);
            CHECK(names() == expected);
            // and back to the top
            tension(0, 0, last, Qt::NoModifier, -50, 0);
            CHECK(names() == previous);
            // a click on the name without movement moves nothing
            tension(0, 0, 0, Qt::NoModifier, -50, 0);
            CHECK(names() == previous);
            for (int i = 0; i < 3; ++i) REQUIRE(bus->undo());  // back, there, the new channel
            CHECK_FALSE(session->unsaved());

            // arrange by kind (decision Patrik S1 a): an audio channel placed at the top,
            // then "Visuals first" — the selection follows, the image channels keep their order
            axis->addAudioChannel();
            const int tone = static_cast<int>(session->composition().channels.size()) - 1;
            axis->shiftChannel(tone, 0);
            REQUIRE(session->composition().channels[0].kind == ChannelKind::Audio);
            const QStringList mixed = names();
            tension(10000, 10000, 1);  // the same clip, now one row lower (the click on the name had cleared the selection)
            REQUIRE(axis->selectedChannel() == 1);
            axis->sortChannels(true);
            QStringList sorted = mixed;
            sorted.move(0, tone);
            CHECK(names() == sorted);
            CHECK(axis->selectedChannel() == 0);
            REQUIRE(axis->selection() != nullptr);
            CHECK(axis->selection()->file == fileBefore);
            axis->sortChannels(true);  // is already like that: no step
            REQUIRE(bus->undo());
            CHECK(names() == mixed);
            for (int i = 0; i < 2; ++i) REQUIRE(bus->undo());  // the move, the audio channel
            CHECK_FALSE(session->unsaved());
        }

        // --- another load: the old undo steps no longer do anything
        REQUIRE(session->load(file));
        REQUIRE(bus->canUndo());
        (void)bus->undo();
        CHECK(ch1()[0].endMs == 27000);
        CHECK_FALSE(session->unsaved());

        // --- Edit off: locked again
        edit->click();
        tension(10000, 15000, 0);
        CHECK(ch1()[0].startMs == 5000);
        CHECK_FALSE(session->unsaved());
    }

    TEST_CASE("C3b Panel: a new composition; drag presets in; create and manage channels")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);

        // a chain file with Host Switcher is detected, one without is not
        {
            ChainNode root;
            root.params = ListParams{};
            ChainNode switchControl;
            switchControl.params = HostSwitcherParams{};
            root.children.push_back(std::move(switchControl));
            const QString with = dir.filePath(QStringLiteral("Wechsler.lvfx"));
            REQUIRE(saveChainToFile(root, with));
            CHECK(ComposerPanel::hasHostSwitcher(with));
            CHECK_FALSE(ComposerPanel::hasHostSwitcher(red));
            CHECK_FALSE(ComposerPanel::hasHostSwitcher(dir.filePath(QStringLiteral("fehlt.lvfx"))));
            CHECK_FALSE(ComposerPanel::hasHostSwitcher(dir.filePath(QStringLiteral("etwas.avs"))));
        }

        ServiceContainer services;
        services.registerSingleton<ICommandBus>(
            [](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);
        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        if (!widget.hasVisualizer() || !wait([&] { return widget.isVisible(); }))
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }

        ComposerPanel panel(services);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 300);
        testwindow::placeWindow(panel);
        panel.show();
        REQUIRE(wait([&] { return panel.timeline()->width() > 400; }));
        Session* session = panel.session();
        Timeline* axis = panel.timeline();
        auto* edit = panel.findChild<QCheckBox*>(QStringLiteral("composerEdit"));
        auto* name = panel.findChild<QLabel*>(QStringLiteral("composerDatei"));
        auto* saving = panel.findChild<QPushButton*>(QStringLiteral("composerSave"));
        auto* clipRow = panel.findChild<QLabel*>(QStringLiteral("composerClip"));
        REQUIRE(panel.findChild<QPushButton*>(QStringLiteral("composerNew")) != nullptr);
        REQUIRE(panel.findChild<QPushButton*>(QStringLiteral("composerLoad")) != nullptr);
        REQUIRE(edit != nullptr);
        REQUIRE(name != nullptr);
        REQUIRE(saving != nullptr);
        REQUIRE(clipRow != nullptr);
        const auto channels = [&]() -> const std::vector<Channel>& { return session->composition().channels; };

        // --- new: an empty channel, still without a file; the axis shows 30 s
        session->fresh();
        CHECK(session->loaded());
        CHECK(session->file().isEmpty());
        CHECK_FALSE(session->unsaved());
        CHECK_FALSE(session->save());  // without a file only "Save As" works
        REQUIRE(channels().size() == 1);
        CHECK(channels()[0].name == QStringLiteral("CH1"));
        CHECK(name->text() == QStringLiteral("untitled"));
        CHECK(saving->isEnabled());
        CHECK(Timeline::displayLength(session->composition()) == 30000);
        CHECK(axis->xOf(30000) == axis->width() - Timeline::kBorder);

        // --- without Edit nothing can be dropped in
        CHECK_FALSE(axis->dropFiles(QPoint(axis->xOf(5000), axis->yOfRow(0)), {red}));
        CHECK(channels()[0].clips.empty());

        // --- Edit on: drag a preset in — 20 s long, on the grid
        edit->click();
        REQUIRE(axis->edit());
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(5200), axis->yOfRow(0)), {red}));
        REQUIRE(channels()[0].clips.size() == 1);
        CHECK(channels()[0].clips[0].file == red);
        CHECK(channels()[0].clips[0].startMs == 5000);
        CHECK(channels()[0].clips[0].endMs == 25000);
        CHECK(session->lengthMs() == 25000);
        CHECK(session->unsaved());
        CHECK(name->text() == QStringLiteral("untitled *"));
        CHECK(clipRow->text().startsWith(QStringLiteral("CH1 · Rot.lvfx · 0:05.0 – 0:25.0")));
        CHECK(bus->undoDescription() == "Add clip");
        // nothing can be dropped into the ruler
        CHECK_FALSE(axis->dropFiles(QPoint(axis->xOf(1000), 5), {blue}));

        // --- C4: fade-in and fade-out at the handles at the top of the clip, shape by selection, Bézier handles
        {
            const auto dragMove = [&](QPoint a, QPoint b) {
                QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(a), QPointF(axis->mapToGlobal(a)),
                                  Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(axis, &pressure);
                for (int i = 1; i <= 4; ++i)
                {
                    const QPoint m = a + (b - a) * i / 4;
                    QMouseEvent moved(QEvent::MouseMove, QPointF(m), QPointF(axis->mapToGlobal(m)),
                                       Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                    QCoreApplication::sendEvent(axis, &moved);
                }
                QMouseEvent release(QEvent::MouseButtonRelease, QPointF(b), QPointF(axis->mapToGlobal(b)),
                                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QCoreApplication::sendEvent(axis, &release);
            };
            const auto theClip = [&]() -> const VisualClip& { return channels()[0].clips[0]; };
            Fades b;
            REQUIRE(readFades(theClip(), b));
            CHECK(b.fadeInMs == 0);
            CHECK(b.fadeOutMs == 0);
            CHECK(axis->bezierHandle(0, 0, true, 0) == QPoint(-1, -1));  // not a Bézier fade

            // the handle of the fade-in sits at the top left; dragged to the right: 3 s fade-in
            const QPoint fadeIn = axis->fadeHandle(0, 0, true);
            REQUIRE(fadeIn.x() >= 0);
            dragMove(fadeIn, QPoint(axis->xOf(8000), fadeIn.y()));
            REQUIRE(readFades(theClip(), b));
            CHECK(b.fadeInMs == 3000);
            CHECK(b.fadeOutMs == 0);
            CHECK(theClip().levelAt(1500) == doctest::Approx(0.5));
            CHECK(theClip().startMs == 5000);  // the clip itself stayed where it was
            CHECK(theClip().endMs == 25000);
            CHECK(bus->undoDescription() == "Change fade");
            // the handle of the fade-out at the top right; dragged to the left: 5 s fade-out
            const QPoint out = axis->fadeHandle(0, 0, false);
            dragMove(out, QPoint(axis->xOf(20000), out.y()));
            REQUIRE(readFades(theClip(), b));
            CHECK(b.fadeInMs == 3000);
            CHECK(b.fadeOutMs == 5000);
            CHECK(theClip().levelAt(17500) == doctest::Approx(0.5));

            // the shape: Bézier — the default is a soft S-curve
            axis->setFadeShape(0, 0, true, CurveShape::Bezier);
            REQUIRE(readFades(theClip(), b));
            CHECK(b.fadeInShape == CurveShape::Bezier);
            CHECK(b.fadeOutShape == CurveShape::Linear);
            CHECK(theClip().levelAt(1500) == doctest::Approx(0.5).epsilon(0.02));
            CHECK(theClip().levelAt(600) < 0.15);
            CHECK(bus->undoDescription() == "Change fade shape");
            // the first handle dragged to the top left: the curve rises steeply at once
            const QPoint a1 = axis->bezierHandle(0, 0, true, 0);
            REQUIRE(a1.x() >= 0);
            dragMove(a1, QPoint(axis->xOf(5000) + 1, axis->yOfRow(0) - Timeline::kRowHeight / 2 + 5));
            REQUIRE(readFades(theClip(), b));
            CHECK(b.fadeInBezier[0] < 0.1);
            CHECK(b.fadeInBezier[1] > 0.8);
            CHECK(theClip().levelAt(600) > 0.3);
            // a fade of length zero gets two seconds along with the shape
            axis->setFadeShape(0, 0, false, CurveShape::SCurve);
            REQUIRE(readFades(theClip(), b));
            CHECK(b.fadeOutMs == 5000);  // it already had a length: stays
            CHECK(b.fadeOutShape == CurveShape::SCurve);

            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_IMAGE"); !image.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(panel.grab().save(image + QStringLiteral(".blenden.png")));
            }
            // saved and read: shape and handles stay
            const QString probe = dir.filePath(QStringLiteral("blenden.lvcomp"));
            REQUIRE(saveComposition(session->composition(), probe));
            Composition loaded;
            REQUIRE(loadComposition(probe, loaded));
            Fades g;
            REQUIRE(readFades(loaded.channels[0].clips[0], g));
            CHECK(g.fadeInShape == CurveShape::Bezier);
            CHECK(g.fadeInBezier[1] == doctest::Approx(b.fadeInBezier[1]));
            CHECK(g.fadeOutShape == CurveShape::SCurve);
        }

        // --- C4 part 2: the Curve Editor — points, presets, duration, base level, segments
        {
            QTemporaryDir presetDir;
            REQUIRE(presetDir.isValid());
            formpresets::setRootForTests(presetDir.path());
            const struct Restore
            {
                ~Restore() { formpresets::setRootForTests({}); }
            } back;
            const auto dragMove = [](QWidget* w, QPoint a, QPoint b) {
                QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(a), QPointF(w->mapToGlobal(a)),
                                  Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(w, &pressure);
                for (int i = 1; i <= 4; ++i)
                {
                    const QPoint m = a + (b - a) * i / 4;
                    QMouseEvent moved(QEvent::MouseMove, QPointF(m), QPointF(w->mapToGlobal(m)),
                                       Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                    QCoreApplication::sendEvent(w, &moved);
                }
                QMouseEvent release(QEvent::MouseButtonRelease, QPointF(b), QPointF(w->mapToGlobal(b)),
                                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QCoreApplication::sendEvent(w, &release);
            };
            const auto doubleClick = [](QWidget* w, QPoint place) {
                QMouseEvent doubled(QEvent::MouseButtonDblClick, QPointF(place), QPointF(w->mapToGlobal(place)),
                                   Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(w, &doubled);
            };
            const auto theClip = [&]() -> const VisualClip& { return channels()[0].clips[0]; };
            CHECK(panel.curveWindow() == nullptr);  // the window is only created with the first curve

            // a double-click into the fade-in (1 s after the clip start) opens its curve
            doubleClick(axis, QPoint(axis->xOf(6000), axis->yOfRow(0) + 6));
            CurveWindow* ownerWindow = panel.curveWindow();
            REQUIRE(ownerWindow != nullptr);
            testwindow::placeWindow(*ownerWindow);
            CHECK(ownerWindow->isVisible());
            REQUIRE(ownerWindow->hasCurve());
            CHECK(ownerWindow->part() == Part{PartKind::In, -1});
            ShapeCanvas* area = ownerWindow->area();
            REQUIRE(wait([&] { return area->width() > 150 && area->height() > 100; }));
            REQUIRE(area->shape().points.size() == 2);
            CHECK(area->shape().points[0].shape == CurveShape::Bezier);
            auto* title = ownerWindow->findChild<QLabel*>(QStringLiteral("curveTitle"));
            auto* presets = ownerWindow->findChild<QComboBox*>(QStringLiteral("curvePreset"));
            auto* duration = ownerWindow->findChild<QDoubleSpinBox*>(QStringLiteral("curveDuration"));
            auto* placement = ownerWindow->findChild<QDoubleSpinBox*>(QStringLiteral("curvePosition"));
            auto* flipped = ownerWindow->findChild<QCheckBox*>(QStringLiteral("curveFlipped"));
            auto* reason = ownerWindow->findChild<QDoubleSpinBox*>(QStringLiteral("curveBase"));
            auto* now = ownerWindow->findChild<QLabel*>(QStringLiteral("curveNow"));
            auto* view = ownerWindow->findChild<QLabel*>(QStringLiteral("curveView"));
            REQUIRE(view != nullptr);
            REQUIRE(title != nullptr);
            REQUIRE(presets != nullptr);
            REQUIRE(duration != nullptr);
            REQUIRE(placement != nullptr);
            REQUIRE(flipped != nullptr);
            REQUIRE(reason != nullptr);
            REQUIRE(now != nullptr);
            CHECK(title->text() == QStringLiteral("Fade in — Rot"));
            CHECK(duration->value() == doctest::Approx(3.0));
            CHECK_FALSE(placement->isVisible());  // Placement and Flipped exist only for a segment

            // one more point: the fade has two sections — via undo, the window shows the status
            area->insertPoint(0.5, 0.9);
            REQUIRE(theClip().in.shape.points.size() == 3);
            CHECK(theClip().in.shape.points[1].y == doctest::Approx(0.9));
            CHECK(theClip().levelAt(1500) == doctest::Approx(0.9));
            CHECK(bus->undoDescription() == "Add curve point");
            CHECK(area->shape().points.size() == 3);
            CHECK(area->selectedPoint() == 1);
            // the length can still be dragged on the timeline, there are no handles there any more
            CHECK(axis->fadeHandle(0, 0, true).x() >= 0);
            CHECK(axis->bezierHandle(0, 0, true, 0) == QPoint(-1, -1));
            dragMove(axis, axis->fadeHandle(0, 0, true),
                 QPoint(axis->xOf(9000), axis->fadeHandle(0, 0, true).y()));
            CHECK(theClip().in.durationMs == 4000);
            CHECK(theClip().in.shape.points.size() == 3);  // the shape stayed
            REQUIRE(bus->undo());
            CHECK(theClip().in.durationMs == 3000);

            // drag the point with the mouse: to the bottom left
            dragMove(area, area->pointPlace(1), area->placeOf(0.25, 0.5));
            CHECK(theClip().in.shape.points[1].x == doctest::Approx(0.25).epsilon(0.03));
            CHECK(theClip().in.shape.points[1].y == doctest::Approx(0.5).epsilon(0.03));
            CHECK(bus->undoDescription() == "Move curve point");
            // the ends of a fade stay where they are
            dragMove(area, area->pointPlace(0), area->placeOf(0.2, 0.6));
            CHECK(theClip().in.shape.points[0].y == doctest::Approx(0.0));
            CHECK(bus->undoDescription() == "Move curve point");
            // a double-click on an empty spot sets a point, a double-click on it removes it
            doubleClick(area, area->placeOf(0.8, 0.2));
            REQUIRE(theClip().in.shape.points.size() == 4);
            doubleClick(area, area->pointPlace(2));
            REQUIRE(theClip().in.shape.points.size() == 3);
            CHECK(bus->undoDescription() == "Delete curve point");
            doubleClick(area, area->pointPlace(0));  // an end stays
            CHECK(theClip().in.shape.points.size() == 3);

            // undo: back step by step — the window follows
            REQUIRE(bus->undo());  // the point at 0.8 is back
            REQUIRE(bus->undo());  // ... and gone again
            REQUIRE(bus->undo());  // the dragged point is at 0.5 / 0.9 again
            CHECK(area->shape().points[1].x == doctest::Approx(0.5));
            REQUIRE(bus->undo());
            CHECK(theClip().in.shape.points.size() == 2);
            CHECK(area->shape().points.size() == 2);

            // the shape of a section
            area->setSectionShape(0, CurveShape::EaseIn);
            CHECK(theClip().in.shape.points[0].shape == CurveShape::EaseIn);
            CHECK(bus->undoDescription() == "Change curve shape");

            // Presets: save, the list shows it as the one in effect; change — "custom"; load; delete
            CHECK(presets->count() == 1);
            REQUIRE(ownerWindow->savePreset(QStringLiteral("Mein Anlauf")));
            REQUIRE(presets->count() == 2);
            CHECK(presets->currentText() == QStringLiteral("Mein Anlauf"));
            area->setSectionShape(0, CurveShape::Linear);
            CHECK(presets->currentIndex() == 0);
            REQUIRE(ownerWindow->loadPreset(QStringLiteral("mein anlauf")));
            CHECK(theClip().in.shape.points[0].shape == CurveShape::EaseIn);
            CHECK(theClip().in.durationMs == 3000);  // the duration is not part of the preset
            CHECK(bus->undoDescription() == "Load curve preset");
            CHECK(presets->currentText() == QStringLiteral("Mein Anlauf"));
            CHECK_FALSE(ownerWindow->loadPreset(QStringLiteral("gibt es nicht")));
            // a segment preset is not valid for a fade
            REQUIRE(formpresets::save(QStringLiteral("Tal"), dip()));
            CHECK_FALSE(ownerWindow->loadPreset(QStringLiteral("Tal")));
            REQUIRE(ownerWindow->deletePreset(QStringLiteral("Mein Anlauf")));
            CHECK(presets->count() == 1);

            // the same presets are in the right-click menu of the timeline (here: choosing from it)
            REQUIRE(formpresets::save(QStringLiteral("Steil"), simpleFade(CurveShape::Exponential)));
            axis->setFadePreset(0, 0, true, QStringLiteral("Steil"));
            CHECK(theClip().in.shape.points[0].shape == CurveShape::Exponential);
            CHECK(theClip().in.durationMs == 3000);                            // the duration stays
            CHECK(theClip().out.shape.points[0].shape == CurveShape::SCurve);  // the other side too
            CHECK(bus->undoDescription() == "Change fade shape");
            CHECK(presets->currentText() == QStringLiteral("Steil"));  // the Curve Editor shows it
            {
                const auto steps = bus->undoCount();
                axis->setFadePreset(0, 0, true, QStringLiteral("gibt es nicht"));
                axis->setFadePreset(0, 0, true, QStringLiteral("Tal"));  // a segment preset
                CHECK(bus->undoCount() == steps);
            }
            REQUIRE(bus->undo());
            CHECK(theClip().in.shape.points[0].shape == CurveShape::EaseIn);

            // the duration; together longer than the clip: both numbers, the one that was set stays
            duration->setValue(4.0);
            CHECK(theClip().in.durationMs == 4000);
            CHECK(bus->undoDescription() == "Change fade duration");
            CHECK(now->text().isEmpty());
            duration->setValue(18.0);  // 18 s + 5 s in a clip of 20 s
            CHECK(theClip().in.durationMs == 18000);
            CHECK(theClip().out.durationMs == 5000);
            CHECK(duration->value() == doctest::Approx(18.0));
            CHECK(now->text() == QStringLiteral("(now 15.65 s)"));
            // change by hand: first the visible status applies — the fade-out keeps what it shows
            duration->setValue(2.0);
            CHECK(theClip().in.durationMs == 2000);
            CHECK(theClip().out.durationMs == 4348);
            CHECK(now->text().isEmpty());

            // the base level of the clip
            reason->setValue(50.0);
            CHECK(theClip().baseLevel == doctest::Approx(0.5));
            CHECK(theClip().levelAt(10000) == doctest::Approx(0.5));
            CHECK(theClip().levelAt(1000) == doctest::Approx(0.5 * curveValue(CurveShape::EaseIn, 0.5)));
            CHECK(bus->undoDescription() == "Change base level");

            // a segment in the middle of the clip: created as a dip, the window is attached to it
            axis->addSegment(0, 0, 10000);
            REQUIRE(theClip().pieces.size() == 1);
            CHECK(theClip().pieces[0].placement == doctest::Approx(0.5));
            CHECK(theClip().pieces[0].extentMs == kNewSegmentMs);
            CHECK(ownerWindow->part() == Part{PartKind::Segment, 0});
            CHECK(title->text() == QStringLiteral("Shape 1 — Rot"));
            CHECK(placement->isVisible());
            CHECK(placement->value() == doctest::Approx(10.0));
            CHECK(duration->value() == doctest::Approx(2.0));
            CHECK(theClip().levelAt(10000) == doctest::Approx(0.0));  // the dip: from the base level to zero
            CHECK(presets->count() == 2);  // now the segment presets: "Tal"
            CHECK(presets->currentText() == QStringLiteral("Tal"));
            // the canvas shows the effect: the dip hangs down ...
            CHECK_FALSE(area->flipped());
            CHECK(area->pointPlace(1).y() > area->pointPlace(0).y());
            CHECK_FALSE(view->isVisible());
            flipped->click();  // the bump: from the base level to full
            // ... the bump stands up — the same shape, shown differently
            CHECK(area->flipped());
            CHECK(area->pointPlace(1).y() < area->pointPlace(0).y());
            CHECK(view->isVisible());
            CHECK(presets->currentText() == QStringLiteral("Tal"));
            CHECK(theClip().pieces[0].flipped);
            CHECK(theClip().levelAt(10000) == doctest::Approx(1.0));
            CHECK(theClip().levelAt(9000) == doctest::Approx(0.5));  // no jump at the edge
            CHECK(bus->undoDescription() == "Flip shape");
            placement->setValue(5.0);
            CHECK(theClip().pieces[0].placement == doctest::Approx(0.25));
            CHECK(bus->undoDescription() == "Move shape");
            duration->setValue(4.0);
            CHECK(theClip().pieces[0].extentMs == 4000);
            CHECK(bus->undoDescription() == "Change shape width");
            // the ends of a segment may move in height, not sideways
            dragMove(area, area->pointPlace(0), area->placeOf(0.3, 0.5));
            CHECK(theClip().pieces[0].shape.points[0].x == doctest::Approx(0.0));
            CHECK(theClip().pieces[0].shape.points[0].y == doctest::Approx(0.5).epsilon(0.03));
            REQUIRE(bus->undo());

            // the window follows the part that is opened
            axis->openCurve(0, 0, {PartKind::Off, -1});
            CHECK(ownerWindow->part() == Part{PartKind::Off, -1});
            CHECK(title->text() == QStringLiteral("Fade out — Rot"));
            CHECK(duration->value() == doctest::Approx(4.35));  // 4348 ms, the field shows two digits
            // a fade-out is shown backward: it falls from the top left to the bottom right
            CHECK(area->backward());
            CHECK(view->isVisible());
            CHECK(area->pointPlace(0).x() > area->pointPlace(1).x());  // the foot of the fade is on the right
            CHECK(area->pointPlace(0).y() > area->pointPlace(1).y());
            // drawing takes place in this view: a point at the bottom left — after a quarter
            // of the fade-out the level is already low
            const QRect whole = area->rect();
            doubleClick(area, QPoint(whole.left() + whole.width() / 4, whole.top() + whole.height() * 3 / 4));
            REQUIRE(theClip().out.shape.points.size() == 3);
            CHECK(theClip().out.shape.points[1].x > 0.6);  // in the shape it lies at the back
            CHECK(theClip().out.shape.points[1].y < 0.4);
            {
                const Area out = theClip().distribution().out;
                const double level = theClip().levelAt(out.fromMs + out.extentMs() / 4);
                CHECK(level < 0.5 * 0.45);  // Base level 0.5; linear would be 0.5 * 0.75
            }
            REQUIRE(bus->undo());
            CHECK(theClip().out.shape.points.size() == 2);
            doubleClick(axis, QPoint(axis->xOf(5000 + 5000), axis->yOfRow(0) + 6));
            CHECK(ownerWindow->part() == Part{PartKind::Segment, 0});

            // the handles of the segment at the top of the clip: the diamond moves it, the ticks change the extent
            const QPoint diamond = axis->segmentHandle(0, 0, 0, 0);
            REQUIRE(diamond.x() >= 0);
            CHECK(std::abs(diamond.x() - axis->xOf(5000 + 5000)) <= 1);
            dragMove(axis, diamond, QPoint(axis->xOf(5000 + 10000), diamond.y()));
            CHECK(theClip().pieces[0].placement == doctest::Approx(0.5));
            CHECK(theClip().pieces[0].extentMs == 4000);
            CHECK(bus->undoDescription() == "Move shape");
            CHECK(placement->value() == doctest::Approx(10.0));  // the Curve Editor shows the new placement
            // dragged against the fade-out: the segment stops at it, nothing is compressed
            dragMove(axis, axis->segmentHandle(0, 0, 0, 0), QPoint(axis->xOf(5000 + 19000), diamond.y()));
            CHECK(rangeOf(theClip(), {PartKind::Segment, 0}).toMs == theClip().distribution().out.fromMs);
            CHECK(theClip().pieces[0].extentMs == 4000);
            CHECK_FALSE(theClip().distribution().out.compressed);
            REQUIRE(bus->undo());
            // the right edge inward: 2 s wide, the center stays
            const QPoint right = axis->segmentHandle(0, 0, 0, 1);
            REQUIRE(right.x() >= 0);
            dragMove(axis, right, QPoint(axis->xOf(5000 + 11000), right.y()));
            CHECK(theClip().pieces[0].extentMs == 2000);
            CHECK(theClip().pieces[0].placement == doctest::Approx(0.5));
            CHECK(bus->undoDescription() == "Change shape width");
            CHECK(duration->value() == doctest::Approx(2.0));
            // the left edge outward: 4 s again
            dragMove(axis, axis->segmentHandle(0, 0, 0, -1), QPoint(axis->xOf(5000 + 8000), right.y()));
            CHECK(theClip().pieces[0].extentMs == 4000);
            CHECK(axis->segmentHandle(0, 0, 7, 0) == QPoint(-1, -1));  // the segment does not exist

            // a segment preset from the right-click menu: only the shape changes
            {
                LevelShape pointed = dip();
                pointed.points[0].shape = CurveShape::Linear;
                pointed.points[1].shape = CurveShape::Linear;
                REQUIRE(formpresets::save(QStringLiteral("Spitz"), pointed));
                axis->setSegmentPreset(0, 0, 0, QStringLiteral("Spitz"));
                CHECK(same(theClip().pieces[0].shape, pointed));
                CHECK(theClip().pieces[0].flipped);  // Flipped, placement and extent stay
                CHECK(theClip().pieces[0].extentMs == 4000);
                CHECK(bus->undoDescription() == "Change shape curve");
                CHECK(presets->currentText() == QStringLiteral("Spitz"));
                const auto steps = bus->undoCount();
                axis->setSegmentPreset(0, 0, 0, QStringLiteral("Steil"));  // a fade preset
                axis->setSegmentPreset(0, 0, 4, QStringLiteral("Spitz"));  // no such segment
                CHECK(bus->undoCount() == steps);
                REQUIRE(bus->undo());
                CHECK(same(theClip().pieces[0].shape, dip()));
            }

            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_IMAGE"); !image.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(ownerWindow->grab().save(image + QStringLiteral(".kurve.png")));
                CHECK(panel.grab().save(image + QStringLiteral(".stueck.png")));
            }

            // without Edit: viewing yes, changing no
            edit->click();
            REQUIRE_FALSE(axis->edit());
            CHECK(ownerWindow->hasCurve());
            CHECK_FALSE(area->editable());
            const auto steps = bus->undoCount();
            area->insertPoint(0.3, 0.3);
            CHECK(theClip().pieces[0].shape.points.size() == 3);
            CHECK(bus->undoCount() == steps);
            edit->click();
            REQUIRE(axis->edit());
            CHECK(area->editable());

            // the segment gone: the window has nothing left to show
            axis->removeSegment(0, 0, 0);
            CHECK(theClip().pieces.empty());
            CHECK(bus->undoDescription() == "Delete shape");
            CHECK_FALSE(ownerWindow->hasCurve());
            CHECK(title->text() == QStringLiteral("No curve selected"));
            // a fade that does not exist is created on opening
            Composition without = session->composition();
            without.channels[0].clips[0].out = {};
            session->applyComposition(without);
            axis->openCurve(0, 0, {PartKind::Off, -1});
            CHECK(theClip().out.durationMs == 2000);
            CHECK(bus->undoDescription() == "Add fade");
            CHECK(ownerWindow->hasCurve());
            // likewise when choosing a preset: two seconds, with its shape
            without = session->composition();
            without.channels[0].clips[0].in = {};
            session->applyComposition(without);
            axis->setFadePreset(0, 0, true, QStringLiteral("Steil"));
            CHECK(theClip().in.durationMs == 2000);
            CHECK(theClip().in.shape.points[0].shape == CurveShape::Exponential);
        }

        // --- into a gap: the new clip only reaches to the next one
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(0), axis->yOfRow(0)), {blue}));
        REQUIRE(channels()[0].clips.size() == 2);
        CHECK(channels()[0].clips[0].file == blue);
        CHECK(channels()[0].clips[0].startMs == 0);
        CHECK(channels()[0].clips[0].endMs == 5000);
        // onto a clip: it lands in the next gap — here after it
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(15000), axis->yOfRow(0)), {blue}));
        REQUIRE(channels()[0].clips.size() == 3);
        CHECK(channels()[0].clips[2].startMs == 25000);
        CHECK(channels()[0].clips[2].endMs == 45000);
        REQUIRE(bus->undo());
        REQUIRE(bus->undo());
        REQUIRE(channels()[0].clips.size() == 1);

        // --- below the last row: a new channel is created; two files lie one after the other
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(10000), axis->yOfRow(1)), {blue, red}));
        REQUIRE(channels().size() == 2);
        CHECK(channels()[1].name == QStringLiteral("CH2"));
        REQUIRE(channels()[1].clips.size() == 2);
        CHECK(channels()[1].clips[0].file == blue);
        CHECK(channels()[1].clips[0].startMs == 10000);
        CHECK(channels()[1].clips[1].file == red);
        CHECK(channels()[1].clips[1].startMs == 30000);
        CHECK(channels()[1].clips[1].endMs == 50000);
        CHECK(bus->undoDescription() == "Add clips");
        CHECK(axis->selectedChannel() == 1);
        CHECK(axis->selectedClip() == 1);

        // --- the real path: a drop with file URLs as the Effect Browser delivers it
        {
            QMimeData data;
            data.setUrls({QUrl::fromLocalFile(blue)});
            const QPointF place(axis->xOf(26000), axis->yOfRow(0));
            QDragEnterEvent intoSegment(place.toPoint(), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &intoSegment);
            CHECK(intoSegment.isAccepted());
            QDropEvent testCase(place, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &testCase);
            CHECK(testCase.isAccepted());
            REQUIRE(channels()[0].clips.size() == 2);
            CHECK(channels()[0].clips[1].file == blue);
            CHECK(channels()[0].clips[1].startMs == 26000);
            // what is not a preset is not accepted
            QMimeData foreign;
            foreign.setUrls({QUrl::fromLocalFile(dir.filePath(QStringLiteral("lied.mp3")))});
            QDragEnterEvent rejected(place.toPoint(), Qt::CopyAction, &foreign, Qt::LeftButton, Qt::NoModifier);
            rejected.ignore();
            QCoreApplication::sendEvent(axis, &rejected);
            CHECK_FALSE(rejected.isAccepted());
        }

        // --- channels: create, rename, switch off, delete — all via undo
        axis->addChannel();
        REQUIRE(channels().size() == 3);
        CHECK(channels()[2].name == QStringLiteral("CH3"));
        axis->renameChannel(2, QStringLiteral("  Sterne "));
        CHECK(channels()[2].name == QStringLiteral("Sterne"));
        axis->renameChannel(2, QStringLiteral("   "));  // empty is not valid
        CHECK(channels()[2].name == QStringLiteral("Sterne"));
        axis->setChannelOn(1, false);
        CHECK_FALSE(channels()[1].on);
        CHECK(bus->undoDescription() == "Disable channel");
        axis->removeChannel(1);
        REQUIRE(channels().size() == 2);
        CHECK(channels()[1].name == QStringLiteral("Sterne"));
        CHECK(axis->channelAt(axis->yOfRow(1)) == 1);
        CHECK(axis->channelAt(axis->yOfRow(2)) == -1);
        CHECK(axis->channelAt(5) == -1);
        REQUIRE(bus->undo());  // the channel including its clips is back
        REQUIRE(channels().size() == 3);
        CHECK(channels()[1].clips.size() == 2);
        // a new channel gets the smallest free number
        axis->removeChannel(0);
        axis->addChannel();
        CHECK(channels().back().name == QStringLiteral("CH1"));

        // --- saved under a name: the file can be loaded again
        const QString target = dir.filePath(QStringLiteral("neu.lvcomp"));
        REQUIRE(session->saveTo(target));
        CHECK(name->text() == QStringLiteral("neu.lvcomp"));
        CHECK_FALSE(saving->isEnabled());
        Composition loaded;
        REQUIRE(loadComposition(target, loaded));
        CHECK(loaded.channels.size() == 3);
        CHECK(loaded.channels[0].clips.size() == 2);  // the former CH2

        // --- close: the panel is empty, Edit goes off
        session->unload();
        CHECK_FALSE(edit->isChecked());
        CHECK_FALSE(edit->isEnabled());
        CHECK_FALSE(axis->edit());
    }

    TEST_CASE("S126 G2 Panel: Gain on the audio clip — field instead of Blend; marker in the clip; Reset gain; Undo")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString one = dir.filePath(QStringLiteral("Titanium.mp3"));
        const QString two = dir.filePath(QStringLiteral("Zwei.mp3"));
        for (const QString& filePath : {one, two})
        {
            QFile f(filePath);
            REQUIRE(f.open(QIODevice::WriteOnly));
        }
        Composition k;
        Channel imageChannel;
        imageChannel.name = QStringLiteral("CH1");
        imageChannel.clips = {clip(red, 0, 60000)};
        Channel tone;
        tone.name = QStringLiteral("A1");
        tone.kind = ChannelKind::Audio;
        tone.clips = {clip(one, 0, 30000), clip(two, 32000, 60000)};
        tone.clips[0].sourceMs = 30000;
        tone.clips[1].sourceMs = 28000;
        tone.clips[0].gainDb = 6.0;
        k.channels = {imageChannel, tone};
        const QString file = dir.filePath(QStringLiteral("gain.lvcomp"));
        REQUIRE(saveComposition(k, file));

        ServiceContainer services;
        services.registerSingleton<ICommandBus>(
            [](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        services.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new fake::FakeEngine); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        auto* engine = dynamic_cast<fake::FakeEngine*>(services.tryResolve<IAudioEngine>());
        REQUIRE(bus != nullptr);
        REQUIRE(engine != nullptr);
        engine->lengths = {{one, 30000}, {two, 28000}};

        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        if (!widget.hasVisualizer() || !wait([&] { return widget.isVisible(); }))
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }
        ComposerPanel panel(services);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 420);  // tall enough that the clips below the master rows are in the image
        testwindow::placeWindow(panel);
        panel.show();
        REQUIRE(wait([&] { return panel.timeline()->width() > 400; }));
        Session* session = panel.session();
        Timeline* axis = panel.timeline();
        auto* edit = panel.findChild<QCheckBox*>(QStringLiteral("composerEdit"));
        auto* mixMode = panel.findChild<QComboBox*>(QStringLiteral("composerMischart"));
        auto* gain = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerGain"));
        REQUIRE(edit != nullptr);
        REQUIRE(mixMode != nullptr);
        REQUIRE(gain != nullptr);
        CHECK(panel.gainField() == gain);
        CHECK(gain->minimum() == kGainMinDb);
        CHECK(gain->maximum() == kGainMaxDb);
        CHECK(ComposerPanel::gainText(12.0) == QStringLiteral("+12.0 dB"));
        CHECK(ComposerPanel::gainText(-6.5) == QStringLiteral("-6.5 dB"));
        CHECK(ComposerPanel::gainText(0.0) == QStringLiteral("0.0 dB"));

        REQUIRE(session->load(file));
        const auto click = [&](std::int64_t ms, int row) {
            const QPoint a(axis->xOf(ms), axis->yOfRow(row));
            QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(a), QPointF(axis->mapToGlobal(a)),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &pressure);
            QMouseEvent release(QEvent::MouseButtonRelease, QPointF(a), QPointF(axis->mapToGlobal(a)),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &release);
        };
        const auto gainOf = [&](int c) { return session->composition().channels[1].clips[static_cast<std::size_t>(c)].gainDb; };

        // --- without Edit: the audio clip shows its gain, locked; Blend is gone
        click(10000, 1);
        REQUIRE(axis->selectedChannel() == 1);
        REQUIRE(axis->selectedClip() == 0);
        CHECK(gain->isVisible());
        CHECK_FALSE(mixMode->isVisible());
        CHECK_FALSE(gain->isEnabled());
        CHECK(gain->value() == doctest::Approx(6.0));
        gain->setValue(9.0);  // locked: changes nothing in the composition
        CHECK(gainOf(0) == doctest::Approx(6.0));

        // --- an image clip: Blend as before, no gain
        click(10000, 0);
        CHECK(mixMode->isVisible());
        CHECK_FALSE(gain->isVisible());

        // --- with Edit: the field sets the gain, one undo step
        edit->click();
        REQUIRE(axis->edit());
        click(40000, 1);
        REQUIRE(axis->selectedClip() == 1);
        CHECK(gain->isEnabled());
        CHECK(gain->value() == doctest::Approx(0.0));
        gain->setValue(12.5);
        CHECK(gainOf(1) == doctest::Approx(12.5));
        CHECK(bus->undoDescription() == "Change gain");
        bus->undo();
        CHECK(gainOf(1) == doctest::Approx(0.0));
        CHECK(gain->value() == doctest::Approx(0.0));
        bus->redo();
        CHECK(gainOf(1) == doctest::Approx(12.5));
        CHECK(gain->value() == doctest::Approx(12.5));
        gain->setValue(40.0);  // the field keeps to the limits
        CHECK(gainOf(1) == doctest::Approx(kGainMaxDb));
        gain->setValue(-6.5);
        CHECK(gainOf(1) == doctest::Approx(-6.5));

        if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_GAIN_IMAGE"); !image.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(image));
        }

        // --- Reset gain (right-click): to 0 dB, one undo step; without a gain it does nothing
        axis->resetGain(1, 0);
        CHECK(gainOf(0) == 0.0);
        CHECK(bus->undoDescription() == "Reset gain");
        const int steps = static_cast<int>(bus->undoCount());
        axis->resetGain(1, 0);
        CHECK(static_cast<int>(bus->undoCount()) == steps);
        axis->resetGain(0, 0);  // an image clip has no gain
        CHECK(static_cast<int>(bus->undoCount()) == steps);
        bus->undo();
        CHECK(gainOf(0) == doctest::Approx(6.0));
        // without Edit, Reset does nothing
        edit->click();
        REQUIRE_FALSE(axis->edit());
        axis->resetGain(1, 0);
        CHECK(gainOf(0) == doctest::Approx(6.0));

        // --- S126 D1 c: Ctrl+E switches the clicked clip off and on — only with Edit
        const auto ctrlE = [&] {
            QKeyEvent pressure(QEvent::KeyPress, Qt::Key_E, Qt::ControlModifier);
            QCoreApplication::sendEvent(axis, &pressure);
        };
        const auto clipOn = [&](int channel, int c) {
            return session->composition().channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(c)].on;
        };
        click(10000, 1);
        ctrlE();  // without Edit: nothing
        CHECK(clipOn(1, 0));
        edit->click();
        REQUIRE(axis->edit());
        click(10000, 1);
        ctrlE();
        CHECK_FALSE(clipOn(1, 0));
        CHECK(bus->undoDescription() == "Disable clip");
        click(10000, 0);  // an image clip likewise, via the path of the menu
        axis->toggleClip(0, 0, false);
        CHECK_FALSE(clipOn(0, 0));
        if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_GAIN_IMAGE"); !image.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(image + QStringLiteral(".off.png")));
        }
        bus->undo();
        CHECK(clipOn(0, 0));
        click(10000, 1);
        ctrlE();
        CHECK(clipOn(1, 0));
        CHECK(bus->undoDescription() == "Enable clip");
        // saved and loaded again it stays off
        axis->toggleClip(1, 1, false);
        REQUIRE(session->save());
        REQUIRE(session->load(file));
        CHECK_FALSE(clipOn(1, 1));
        CHECK(clipOn(1, 0));
    }

    TEST_CASE("C5 Panel: an audio channel — create; drag songs in; waveform; edges and fades")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        // two "songs": empty files suffice, length and waveform come from the fake engine
        const QString one = dir.filePath(QStringLiteral("Eins.mp3"));
        const QString two = dir.filePath(QStringLiteral("Zwei.mp3"));
        for (const QString& filePath : {one, two})
        {
            QFile f(filePath);
            REQUIRE(f.open(QIODevice::WriteOnly));
        }

        ServiceContainer services;
        services.registerSingleton<ICommandBus>(
            [](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        services.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new fake::FakeEngine); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        auto* engine = dynamic_cast<fake::FakeEngine*>(services.tryResolve<IAudioEngine>());
        REQUIRE(bus != nullptr);
        REQUIRE(engine != nullptr);
        engine->lengths = {{one, 20000}, {two, 8000}};

        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        if (!widget.hasVisualizer() || !wait([&] { return widget.isVisible(); }))
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }
        ComposerPanel panel(services);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 300);
        testwindow::placeWindow(panel);
        panel.show();
        REQUIRE(wait([&] { return panel.timeline()->width() > 400; }));
        Session* session = panel.session();
        Timeline* axis = panel.timeline();
        auto* edit = panel.findChild<QCheckBox*>(QStringLiteral("composerEdit"));
        auto* clipRow = panel.findChild<QLabel*>(QStringLiteral("composerClip"));
        auto* mixMode = panel.findChild<QComboBox*>(QStringLiteral("composerMischart"));
        REQUIRE(edit != nullptr);
        REQUIRE(clipRow != nullptr);
        REQUIRE(mixMode != nullptr);
        const auto channels = [&]() -> const std::vector<Channel>& { return session->composition().channels; };
        const auto dragMove = [&](QPoint a, QPoint b) {
            QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(a), QPointF(axis->mapToGlobal(a)),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &pressure);
            for (int i = 1; i <= 4; ++i)
            {
                const QPoint m = a + (b - a) * i / 4;
                QMouseEvent moved(QEvent::MouseMove, QPointF(m), QPointF(axis->mapToGlobal(m)),
                                   Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(axis, &moved);
            }
            QMouseEvent release(QEvent::MouseButtonRelease, QPointF(b), QPointF(axis->mapToGlobal(b)),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &release);
        };

        session->fresh();
        edit->click();
        REQUIRE(axis->edit());

        // --- an audio channel: is called A1, via undo
        axis->addAudioChannel();
        REQUIRE(channels().size() == 2);
        CHECK(channels()[1].kind == ChannelKind::Audio);
        CHECK(channels()[1].name == QStringLiteral("A1"));
        CHECK(bus->undoDescription() == "Add audio channel");

        // --- a song into the audio channel: as long as it is
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(2000), axis->yOfRow(1)), {one}));
        REQUIRE(channels()[1].clips.size() == 1);
        CHECK(channels()[1].clips[0].file == one);
        CHECK(channels()[1].clips[0].startMs == 2000);
        CHECK(channels()[1].clips[0].endMs == 22000);
        CHECK(channels()[1].clips[0].sourceMs == 20000);
        CHECK(channels()[1].clips[0].onsetMs == 0);
        CHECK(bus->undoDescription() == "Add song");
        CHECK(session->lengthMs() == 22000);  // the end follows the audio too
        // for audio the clip row names the song start, and Blend cannot be chosen
        CHECK(clipRow->text().startsWith(QStringLiteral("A1 · Eins.mp3 · 0:02.0 – 0:22.0 · from 0:00.0")));
        CHECK_FALSE(mixMode->isEnabled());

        // --- what does not fit cannot be dropped: a preset into the audio channel, a song into the visual channel
        CHECK_FALSE(axis->dropFiles(QPoint(axis->xOf(25000), axis->yOfRow(1)), {red}));
        CHECK_FALSE(axis->dropFiles(QPoint(axis->xOf(1000), axis->yOfRow(0)), {two}));
        CHECK(channels()[0].clips.empty());
        CHECK(channels()[1].clips.size() == 1);
        // from a mixed selection every row takes its own
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(0), axis->yOfRow(0)), {two, red}));
        REQUIRE(channels()[0].clips.size() == 1);
        CHECK(channels()[0].clips[0].file == red);
        CHECK(mixMode->isEnabled());  // the clicked clip is now an image clip

        // --- below the last row: a new channel of the kind of the file
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(3000), axis->yOfRow(2)), {two}));
        REQUIRE(channels().size() == 3);
        CHECK(channels()[2].kind == ChannelKind::Audio);
        CHECK(channels()[2].name == QStringLiteral("A2"));
        CHECK(channels()[2].clips[0].endMs == 3000 + 8000);
        REQUIRE(bus->undo());
        REQUIRE(channels().size() == 2);

        // --- the real path: a drop with file URLs as Audio Browser and playlist deliver it
        {
            QMimeData data;
            data.setUrls({QUrl::fromLocalFile(two)});
            const QPointF place(axis->xOf(24000), axis->yOfRow(1));
            QDragEnterEvent intoSegment(place.toPoint(), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &intoSegment);
            CHECK(intoSegment.isAccepted());
            QDropEvent testCase(place, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &testCase);
            CHECK(testCase.isAccepted());
            REQUIRE(channels()[1].clips.size() == 2);
            CHECK(channels()[1].clips[1].file == two);
            CHECK(channels()[1].clips[1].startMs == 24000);
            CHECK(channels()[1].clips[1].endMs == 32000);
        }

        // --- the waveform: the envelope of every song arrives in the background
        REQUIRE(wait([&] { return axis->hasEnvelope(one) && axis->hasEnvelope(two); }));

        // --- the edges of the audio clip: left changes the song start, right cuts off — never beyond the song
        const auto song = [&]() -> const Clip& { return channels()[1].clips[0]; };
        const int y = axis->yOfRow(1) + 6;
        dragMove(QPoint(axis->xOf(2000) + 2, y), QPoint(axis->xOf(5000), y));
        CHECK(song().startMs == 5000);
        CHECK(song().onsetMs == 3000);
        CHECK(song().endMs == 22000);
        CHECK(bus->undoDescription() == "Resize clip");
        CHECK(clipRow->text().contains(QStringLiteral("from 0:03.0 in the song")));
        dragMove(QPoint(axis->xOf(5000) + 2, y), QPoint(axis->xOf(0), y));  // further than the song reaches
        CHECK(song().startMs == 2000);
        CHECK(song().onsetMs == 0);
        dragMove(QPoint(axis->xOf(22000) - 2, y), QPoint(axis->xOf(15000), y));
        CHECK(song().endMs == 15000);
        dragMove(QPoint(axis->xOf(15000) - 2, y), QPoint(axis->xOf(23500), y));  // the second song only starts at 24 s
        CHECK(song().endMs == 22000);  // longer than the song is not possible

        // --- fade-in and fade-out as for the image — the level is the volume
        const QPoint fadeIn = axis->fadeHandle(1, 0, true);
        REQUIRE(fadeIn.x() >= 0);
        dragMove(fadeIn, QPoint(axis->xOf(6000), fadeIn.y()));
        CHECK(song().in.durationMs == 4000);
        CHECK(song().levelAt(2000) == doctest::Approx(0.5));
        axis->openCurve(1, 0, {PartKind::In, -1});  // the Curve Editor attaches to an audio clip too
        REQUIRE(panel.curveWindow() != nullptr);
        testwindow::placeWindow(*panel.curveWindow());
        CHECK(panel.curveWindow()->hasCurve());

        if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_IMAGE"); !image.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(image + QStringLiteral(".ton.png")));
        }

        // --- saved and read: the audio clip comes back completely
        const QString target = dir.filePath(QStringLiteral("mitTon.lvcomp"));
        REQUIRE(session->saveTo(target));
        Composition loaded;
        REQUIRE(loadComposition(target, loaded));
        CHECK(same(loaded, session->composition()));
        CHECK(loaded.channels[1].clips[0].in.durationMs == 4000);
    }

    TEST_CASE("S98 Panel: shadow while dragging in; default length; insert marker; copy / cut / paste")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;
        Timeline::clearStore();

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString one = dir.filePath(QStringLiteral("Eins.mp3"));
        {
            QFile f(one);
            REQUIRE(f.open(QIODevice::WriteOnly));
        }

        ServiceContainer services;
        services.registerSingleton<ICommandBus>(
            [](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        services.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new fake::FakeEngine); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        auto* engine = dynamic_cast<fake::FakeEngine*>(services.tryResolve<IAudioEngine>());
        REQUIRE(bus != nullptr);
        REQUIRE(engine != nullptr);
        engine->lengths = {{one, 20000}};

        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        if (!widget.hasVisualizer() || !wait([&] { return widget.isVisible(); }))
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }
        ComposerPanel panel(services);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 300);
        testwindow::placeWindow(panel);
        panel.show();
        REQUIRE(wait([&] { return panel.timeline()->width() > 400; }));
        Session* session = panel.session();
        Timeline* axis = panel.timeline();
        auto* edit = panel.findChild<QCheckBox*>(QStringLiteral("composerEdit"));
        auto* clipRow = panel.findChild<QLabel*>(QStringLiteral("composerClip"));
        REQUIRE(edit != nullptr);
        REQUIRE(clipRow != nullptr);
        const auto channels = [&]() -> const std::vector<Channel>& { return session->composition().channels; };
        const auto place = [&](int channel, std::int64_t ms) { return QPoint(axis->xOf(ms), axis->yOfRow(channel)); };
        const auto pianoKey = [&](int key) {
            QKeyEvent pressure(QEvent::KeyPress, key, Qt::ControlModifier);
            QCoreApplication::sendEvent(axis, &pressure);
        };

        session->fresh();  // CH1
        // without Edit nothing can be dropped — so no shadow either
        CHECK(axis->dropShadows(place(0, 5000), {red}).empty());
        edit->click();
        REQUIRE(axis->edit());
        axis->addAudioChannel();  // Channel 1: A1
        axis->addChannel();       // Channel 2: CH2
        REQUIRE(channels().size() == 3);

        // --- the shadow: where a preset being dragged in would land, with its start
        CHECK(Session::newClipMs() == 20000);  // the default length
        auto shadow = axis->dropShadows(place(0, 5000), {red});
        REQUIRE(shadow.size() == 1);
        CHECK(shadow[0].channel == 0);
        CHECK(shadow[0].startMs == 5000);
        CHECK(shadow[0].endMs == 25000);
        // in a row of the other kind nothing can be dropped: no shadow
        CHECK(axis->dropShadows(place(1, 5000), {red}).empty());
        CHECK(axis->dropShadows(place(0, 5000), {one}).empty());
        // a song in A1: as long as it is
        shadow = axis->dropShadows(place(1, 3000), {one});
        REQUIRE(shadow.size() == 1);
        CHECK(shadow[0].channel == 1);
        CHECK(shadow[0].startMs == 3000);
        CHECK(shadow[0].endMs == 23000);
        // below the last row: a new channel
        shadow = axis->dropShadows(place(3, 2000), {red});
        REQUIRE(shadow.size() == 1);
        CHECK(shadow[0].channel == 3);
        // the shadow changes nothing ...
        CHECK(channels().size() == 3);
        CHECK(channels()[0].clips.empty());
        // ... and the drop lands exactly there
        REQUIRE(axis->dropFiles(place(0, 5000), {red}));
        REQUIRE(channels()[0].clips.size() == 1);
        CHECK(channels()[0].clips[0].startMs == 5000);
        CHECK(channels()[0].clips[0].endMs == 25000);
        // on a clip: the shadow shows the next gap
        shadow = axis->dropShadows(place(0, 10000), {red});
        REQUIRE(shadow.size() == 1);
        CHECK(shadow[0].startMs == 25000);

        // --- the default length of new image clips can be set
        Session::setNewClipSeconds(8);
        shadow = axis->dropShadows(place(0, 40000), {red});
        REQUIRE(shadow.size() == 1);
        CHECK(shadow[0].endMs - shadow[0].startMs == 8000);
        REQUIRE(axis->dropFiles(place(0, 40000), {red}));
        CHECK(channels()[0].clips[1].durationMs() == 8000);
        Session::setNewClipSeconds(5000);  // nonsense is clamped
        CHECK(Session::newClipMs() == 600000);
        Session::setNewClipSeconds(20);

        // --- the insertion marker: a click on a free position of a row
        CHECK(axis->markerChannel() == -1);
        click(*axis, place(2, 12000));
        CHECK(axis->markerChannel() == 2);
        CHECK(axis->markerMs() == 12000);
        CHECK(axis->selection() == nullptr);
        CHECK(clipRow->text().contains(QStringLiteral("Insert mark")));
        CHECK(clipRow->text().contains(QStringLiteral("CH2")));
        // the play marker stays where it is
        CHECK(session->positionMs() == 0);
        // a click on a clip selects it — the marker stays
        click(*axis, place(0, 10000));
        REQUIRE(axis->selection() != nullptr);
        CHECK(axis->markerChannel() == 2);

        // --- copy and paste: at the marker, with the start — and with everything the clip carries
        axis->setFadeShape(0, 0, true, CurveShape::Linear);  // a fade-in of two seconds
        click(*axis, place(0, 10000));
        CHECK_FALSE(Timeline::isStoreFull());
        REQUIRE(axis->copy());
        bool tone = true;
        CHECK(Timeline::isStoreFull(&tone));
        CHECK_FALSE(tone);
        REQUIRE(axis->paste());
        REQUIRE(channels()[2].clips.size() == 1);
        CHECK(channels()[2].clips[0].startMs == 12000);
        CHECK(channels()[2].clips[0].endMs == 32000);
        CHECK(channels()[2].clips[0].file == red);
        CHECK(channels()[2].clips[0].in.durationMs == 2000);
        CHECK(channels()[0].clips.size() == 2);  // the original stays
        // the pasted one is clicked, the marker is after it: pasting once more appends
        CHECK(axis->selectedChannel() == 2);
        CHECK(axis->markerMs() == 32000);
        REQUIRE(axis->paste());
        REQUIRE(channels()[2].clips.size() == 2);
        CHECK(channels()[2].clips[1].startMs == 32000);
        // via undo
        REQUIRE(bus->undo());
        CHECK(channels()[2].clips.size() == 1);
        REQUIRE(bus->redo());
        CHECK(channels()[2].clips.size() == 2);

        // --- with the keys: Ctrl+X cuts, Ctrl+V pastes at the marker
        click(*axis, place(2, 15000));
        REQUIRE(axis->selection() != nullptr);
        pianoKey(Qt::Key_X);
        CHECK(channels()[2].clips.size() == 1);
        click(*axis, place(2, 60000));  // the marker to a new position
        CHECK(axis->markerMs() == 60000);
        pianoKey(Qt::Key_V);
        REQUIRE(channels()[2].clips.size() == 2);
        CHECK(channels()[2].clips[1].startMs == 60000);
        CHECK(channels()[2].clips[1].durationMs() == 20000);
        // Ctrl+C copies the clicked one (the one just pasted)
        Timeline::clearStore();
        pianoKey(Qt::Key_C);
        CHECK(Timeline::isStoreFull());

        // --- an image clip does not go into an audio channel
        click(*axis, place(1, 1000));
        CHECK(axis->markerChannel() == 1);
        CHECK_FALSE(axis->paste());
        CHECK(channels()[1].clips.empty());

        // --- a song: without a marker the copy lands after the clicked clip, in its channel
        REQUIRE(axis->dropFiles(place(1, 0), {one}));
        REQUIRE(channels()[1].clips.size() == 1);
        axis->setMarker(-1, 0);
        click(*axis, place(1, 5000));
        REQUIRE(axis->selection() != nullptr);
        REQUIRE(axis->copy());
        CHECK(Timeline::isStoreFull(&tone));
        CHECK(tone);
        CHECK(axis->markerChannel() == -1);
        REQUIRE(axis->paste());
        REQUIRE(channels()[1].clips.size() == 2);
        CHECK(channels()[1].clips[1].startMs == 20000);
        CHECK(channels()[1].clips[1].sourceMs == 20000);
        // and a song does not go into an image channel
        click(*axis, place(0, 100000));
        CHECK(axis->markerChannel() == 0);
        CHECK_FALSE(axis->paste());

        // --- without Edit: no marker, no pasting, no cutting — copying does work
        edit->click();
        REQUIRE_FALSE(axis->edit());
        CHECK(axis->markerChannel() == -1);
        click(*axis, place(1, 5000));
        REQUIRE(axis->selection() != nullptr);
        CHECK(axis->markerChannel() == -1);
        CHECK(axis->copy());
        CHECK_FALSE(axis->cutOut());
        CHECK_FALSE(axis->paste());
        CHECK(channels()[1].clips.size() == 2);
        Timeline::clearStore();
    }

    // S102, decision Patrik ZO4: a — the timeline handles its scrolling itself.
    // Without a facade: the axis in its frame, eight channels in a window
    // they do not fit into.
    TEST_CASE("S102 Timeline: it scrolls itself — the ruler stays in place and the rows scroll below it")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        Composition k;
        for (int i = 0; i < 8; ++i)
        {
            Channel channel;
            channel.name = QStringLiteral("CH%1").arg(i + 1);
            channel.clips.push_back(clip(QStringLiteral("x.lvfx"), 2000, 12000));
            k.channels.push_back(channel);
        }

        auto* axis = new Timeline;
        TimelineFrame frame(axis);
        QScrollBar* beam = frame.verticalBar();
        REQUIRE(beam != nullptr);
        axis->setComposition(k, true);
        frame.resize(700, 200);
        testwindow::placeWindow(frame);
        frame.show();
        REQUIRE(wait([&] { return frame.isVisible() && axis->height() == 200; }));

        // Ruler, four master rows, eight channels, four pixels of room
        const int content = Timeline::kChannelsTop + 8 * Timeline::kRowHeight + 4;
        CHECK(axis->contentHeight() == content);
        CHECK(axis->rollYMax() == content - 200);
        CHECK(axis->rollY() == 0);
        REQUIRE(wait([&] { return beam->isVisible(); }));
        CHECK(beam->maximum() == axis->rollYMax());

        int jumps = 0;
        QObject::connect(axis, &Timeline::jump, axis, [&jumps](qint64) { ++jumps; });
        const int xCenter = axis->xOf(5000);

        SUBCASE("not scrolled everything lies where it lay up to S101")
        {
            CHECK(axis->yOfRow(0) == Timeline::kChannelsTop + Timeline::kRowHeight / 2);
            CHECK(axis->channelAt(axis->yOfRow(0)) == 0);
            CHECK(axis->channelAt(Timeline::kRulerHeight + 2) == -1);  // one master row
            CHECK(axis->rowAt(Timeline::kRulerHeight + 2) == -Timeline::kMasterRows);
            CHECK(axis->rowAt(Timeline::kRulerHeight - 1) == Timeline::kNoRow);
        }

        SUBCASE("when scrolled the rows move up but the ruler does not")
        {
            const int yBefore = axis->yOfRow(0);
            axis->setRollY(100);
            CHECK(axis->rollY() == 100);
            CHECK(beam->value() == 100);
            CHECK(axis->yOfRow(0) == yBefore - 100);

            // a click into the ruler still jumps — even if there are rows below it
            click(*axis, QPoint(xCenter, 10));
            CHECK(jumps == 1);
            CHECK(axis->selectedChannel() == -1);
            CHECK(axis->channelAt(10) == -1);

            // CH1 now lies completely under the ruler: CH3 is visible right below it
            axis->setRollY(150);
            CHECK(axis->yOfRow(0) < Timeline::kRulerHeight);
            CHECK(axis->channelAt(Timeline::kRulerHeight + 6) == 2);

            // a click on the clip of a scrolled row hits it
            REQUIRE(axis->yOfRow(5) < axis->height());
            click(*axis, QPoint(xCenter, axis->yOfRow(5)));
            CHECK(axis->selectedChannel() == 5);
            CHECK(axis->selectedClip() == 0);
            CHECK(jumps == 1);
        }

        SUBCASE("the master rows scroll along too")
        {
            axis->setRollY(30);
            const int audioRow = Timeline::rowOf(Timeline::kMasterAudio);
            REQUIRE(axis->yOfRow(audioRow) > Timeline::kRulerHeight);
            click(*axis, QPoint(xCenter, axis->yOfRow(audioRow)));
            CHECK(axis->selectedChannel() == Timeline::kMasterAudio);
            // MASTER itself lies under the ruler and cannot be hit there
            const int masterRow = Timeline::rowOf(Timeline::kMaster);
            CHECK(axis->yOfRow(masterRow) < Timeline::kRulerHeight);
        }

        SUBCASE("the limits: not past the start and not past the end")
        {
            axis->setRollY(9999);
            CHECK(axis->rollY() == axis->rollYMax());
            axis->setRollY(-5);
            CHECK(axis->rollY() == 0);
        }

        SUBCASE("the mouse wheel without a key scrolls; the bar and the axis stay in step")
        {
            const auto wheel = [&](int grid, Qt::KeyboardModifiers keys) {
                const QPointF place(xCenter, 100);
                QWheelEvent event(place, axis->mapToGlobal(place), QPoint(), QPoint(0, grid), Qt::NoButton,
                                     keys, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(axis, &event);
            };
            wheel(-120, Qt::NoModifier);
            CHECK(axis->rollY() == 60);
            CHECK(beam->value() == 60);
            wheel(120, Qt::NoModifier);
            CHECK(axis->rollY() == 0);
            // with Ctrl it does not scroll (that becomes the time zoom)
            wheel(-120, Qt::ControlModifier);
            CHECK(axis->rollY() == 0);

            beam->setValue(120);
            CHECK(axis->rollY() == 120);
        }

        SUBCASE("if everything fits into the window there is nothing to scroll and no bar")
        {
            axis->setRollY(150);
            frame.resize(700, content + 60);
            REQUIRE(wait([&] { return axis->height() == content + 60; }));
            CHECK(axis->rollYMax() == 0);
            CHECK(axis->rollY() == 0);
            CHECK(wait([&] { return !beam->isVisible(); }));
        }

        SUBCASE("one row more while editing; another composition starts at the top")
        {
            axis->setEditing(true);
            CHECK(axis->contentHeight() == content + Timeline::kRowHeight);
            CHECK(beam->maximum() == axis->rollYMax());
            axis->setRollY(80);
            axis->setComposition(k, true);
            CHECK(axis->rollY() == 0);
            CHECK(beam->value() == 0);
        }
    }

    // S102, decisions Patrik ZO1: a (Ctrl+wheel zooms the time, Shift+wheel scrolls
    // horizontally), ZO5: a (around the mouse pointer), ZO9: a (a loaded composition
    // starts out whole).
    TEST_CASE("S102 Timeline: time zoom — around the cursor; scroll horizontally; the channel names stay in place")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        Composition k;
        for (int i = 0; i < 3; ++i)
        {
            Channel channel;
            channel.name = QStringLiteral("CH%1").arg(i + 1);
            channel.clips.push_back(clip(QStringLiteral("x.lvfx"), 2000, 12000));
            k.channels.push_back(channel);
        }

        auto* axis = new Timeline;
        TimelineFrame frame(axis);
        QScrollBar* beam = frame.horizontalBar();
        REQUIRE(beam != nullptr);
        axis->setComposition(k, true);
        frame.resize(700, 300);
        testwindow::placeWindow(frame);
        frame.show();
        REQUIRE(wait([&] { return frame.isVisible() && axis->width() == 700; }));

        const std::int64_t length = Timeline::displayLength(k);  // 30 s: the length and some room after it
        const int totalWidth = axis->width() - Timeline::kHeaderWidth - Timeline::kBorder;
        const double whole = static_cast<double>(length) / totalWidth;
        const auto wheel = [&](int grid, Qt::KeyboardModifiers keys, int x, bool transverse = false) {
            const QPointF place(x, 150);
            QWheelEvent event(place, axis->mapToGlobal(place), QPoint(),
                                 transverse ? QPoint(grid, 0) : QPoint(0, grid), Qt::NoButton, keys,
                                 Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(axis, &event);
        };
        int jumps = 0;
        qint64 jumpedTo = -1;
        QObject::connect(axis, &Timeline::jump, axis, [&](qint64 ms) {
            ++jumps;
            jumpedTo = ms;
        });

        SUBCASE("without zoom: the whole length across the width as up to S101")
        {
            CHECK(axis->showsWholeTime());
            CHECK(axis->msPerPixel() == doctest::Approx(whole));
            CHECK(axis->rollXMax() == 0);
            CHECK_FALSE(beam->isVisible());
            for (const std::int64_t ms : {std::int64_t{0}, std::int64_t{5000}, std::int64_t{12000}, length})
                CHECK(axis->xOf(ms) ==
                      Timeline::kHeaderWidth +
                          static_cast<int>(static_cast<double>(ms) / static_cast<double>(length) * totalWidth + 0.5));
            // it does not zoom out any further
            wheel(-120, Qt::ControlModifier, axis->xOf(5000));
            CHECK(axis->showsWholeTime());
        }

        SUBCASE("Ctrl+wheel zooms around the cursor: the time below it stays in place")
        {
            const int x = axis->xOf(8000);
            wheel(120, Qt::ControlModifier, x);
            CHECK_FALSE(axis->showsWholeTime());
            CHECK(axis->msPerPixel() == doctest::Approx(whole / Timeline::kZoomStep));
            CHECK(std::abs(axis->xOf(8000) - x) <= 1);
            for (int i = 0; i < 8; ++i) wheel(120, Qt::ControlModifier, x);
            CHECK(axis->msPerPixel() == doctest::Approx(whole / std::pow(Timeline::kZoomStep, 9)));
            CHECK(std::abs(axis->xOf(8000) - x) <= 1);
            CHECK(std::abs(axis->positionOf(x) - 8000) <= static_cast<std::int64_t>(axis->msPerPixel()) + 1);
            // the bar appears and stays in step
            CHECK(axis->rollXMax() > 0);
            REQUIRE(wait([&] { return beam->isVisible(); }));
            CHECK(beam->maximum() == axis->rollXMax());
            CHECK(beam->value() == axis->rollX());
            // out again until everything fits: then it is "whole" again
            for (int i = 0; i < 12; ++i) wheel(-120, Qt::ControlModifier, x);
            CHECK(axis->showsWholeTime());
            CHECK(axis->rollX() == 0);
            CHECK(wait([&] { return !beam->isVisible(); }));
        }

        SUBCASE("the finest scale: one millisecond per pixel")
        {
            axis->zoomTime(1e9, axis->xOf(8000));
            CHECK(axis->msPerPixel() == doctest::Approx(Timeline::kFinestMsPerPixel));
            CHECK(axis->rollXMax() == static_cast<int>(length) - totalWidth);
            // drawing works there too (only the visible part)
            QElapsedTimer clock;
            clock.start();
            const QPixmap image = axis->grab();
            CHECK_FALSE(image.isNull());
            MESSAGE("Drawing at the finest scale: " << clock.elapsed() << " ms");
            CHECK(clock.elapsed() < 500);
        }

        SUBCASE("Shift+wheel scrolls horizontally — even when the system reports the wheel sideways")
        {
            axis->zoomTime(4.0, axis->xOf(0));
            REQUIRE(axis->rollX() == 0);
            wheel(-120, Qt::ShiftModifier, 300);
            CHECK(axis->rollX() == 60);
            wheel(-120, Qt::ShiftModifier, 300, true);
            CHECK(axis->rollX() == 120);
            wheel(120, Qt::ShiftModifier, 300);
            CHECK(axis->rollX() == 60);
            // a wheel that scrolls sideways by itself (touchpad), without a key
            wheel(-120, Qt::NoModifier, 300, true);
            CHECK(axis->rollX() == 120);
            beam->setValue(30);
            CHECK(axis->rollX() == 30);
            axis->setRollX(999999);
            CHECK(axis->rollX() == axis->rollXMax());
        }

        SUBCASE("scrolled: clips are hit where they stand — not below the column of the channel names")
        {
            axis->zoomTime(4.0, axis->xOf(0));
            // the clip (2 to 12 s) starts outside on the left, its end is visible
            axis->setRollX(static_cast<int>(6000.0 / axis->msPerPixel()));
            REQUIRE(axis->xOf(2000) < Timeline::kHeaderWidth);
            const int xInClip = axis->xOf(9000);
            REQUIRE(xInClip > Timeline::kHeaderWidth);
            REQUIRE(xInClip < axis->width());
            click(*axis, QPoint(xInClip, axis->yOfRow(1)));
            CHECK(axis->selectedChannel() == 1);
            CHECK(axis->selectedClip() == 0);
            // the same row, over the channel name: there the clip only lies underneath
            click(*axis, QPoint(Timeline::kHeaderWidth - 20, axis->yOfRow(2)));
            CHECK(axis->selectedChannel() == -1);

            // a click into the ruler jumps to the time shown there
            click(*axis, QPoint(xInClip, 10));
            CHECK(jumps == 1);
            CHECK(std::abs(jumpedTo - 9000) <= static_cast<qint64>(axis->msPerPixel()) + 1);
            // over the column of the channel names: the first visible position
            click(*axis, QPoint(20, 10));
            CHECK(jumps == 2);
            CHECK(jumpedTo == axis->positionOf(Timeline::kHeaderWidth));
            CHECK(jumpedTo > 5000);

            // `LUMIVIZ_COMPOSER_ZOOM_IMAGE=<datei.png>` stores an image of the scrolled axis
            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_ZOOM_IMAGE"); !image.isEmpty())
            {
                axis->setPosition(8000);
                CHECK(frame.grab().save(image));
            }
        }

        SUBCASE("when the window grows until everything fits the axis is whole again")
        {
            axis->zoomTime(1.2, axis->xOf(5000));
            REQUIRE_FALSE(axis->showsWholeTime());
            const double fixed = axis->msPerPixel();
            frame.resize(760, 300);  // still too narrow: the scale stays
            REQUIRE(wait([&] { return axis->width() >= 740; }));
            CHECK_FALSE(axis->showsWholeTime());
            CHECK(axis->msPerPixel() == doctest::Approx(fixed));
            frame.resize(1000, 300);
            REQUIRE(wait([&] { return axis->width() == 1000; }));
            CHECK(axis->showsWholeTime());
            CHECK(axis->rollX() == 0);
        }

        SUBCASE("a loaded composition starts whole; the edited version keeps the zoom")
        {
            axis->zoomTime(4.0, axis->xOf(8000));
            const double fixed = axis->msPerPixel();
            const int scrolled = axis->rollX();
            REQUIRE(scrolled > 0);
            axis->showEdited(k);
            CHECK(axis->msPerPixel() == doctest::Approx(fixed));
            CHECK(axis->rollX() == scrolled);
            axis->setComposition(k, true);
            CHECK(axis->showsWholeTime());
            CHECK(axis->rollX() == 0);
            axis->zoomTime(4.0, axis->xOf(8000));
            axis->showWholeTime();
            CHECK(axis->showsWholeTime());
        }
    }

    // S102, decisions Patrik ZO1: a (Alt+wheel the row height, Ctrl+Alt+wheel
    // both), ZO2: a (master rows always 60 %), ZO3: a (50 % to 300 %, no points
    // of the curve in low rows), ZO5: a (around the mouse pointer).
    TEST_CASE("S102 Timeline: height zoom — Alt+wheel; master rows 60 %; limits; low rows")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        Composition k;
        for (int i = 0; i < 8; ++i)
        {
            Channel channel;
            channel.name = QStringLiteral("CH%1").arg(i + 1);
            VisualClip c = clip(QStringLiteral("x.lvfx"), 2000, 22000);
            c.in.durationMs = 6000;  // a fade-in: its handle sits at the top of the clip
            channel.clips.push_back(c);
            k.channels.push_back(channel);
        }

        auto* axis = new Timeline;
        TimelineFrame frame(axis);
        axis->setComposition(k, true);
        frame.resize(700, 300);
        testwindow::placeWindow(frame);
        frame.show();
        // eight channels do not fit into 300 pixels: the scroll bar appears and
        // takes width from the axis — only after that is its scale settled
        REQUIRE(wait([&] { return frame.isVisible() && axis->height() == 300 && axis->width() < 700; }));

        const auto wheel = [&](QPoint degree, Qt::KeyboardModifiers keys, QPoint where) {
            const QPointF place(where);
            QWheelEvent event(place, axis->mapToGlobal(place), QPoint(), degree, Qt::NoButton, keys,
                                 Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(axis, &event);
        };
        int reported = 0;
        QObject::connect(axis, &Timeline::rowPercentChanged, axis, [&reported](int p) { reported = p; });

        SUBCASE("Normal height: as up to S101")
        {
            CHECK(axis->rowPercent() == 100);
            CHECK(axis->channelHeight() == Timeline::kRowHeight);
            CHECK(axis->masterHeight() == Timeline::kMasterHeight);
            CHECK(axis->rowTop(0) == Timeline::kChannelsTop);
            CHECK(axis->curvePointsDraggable());
        }

        SUBCASE("the limits 50 % and 300 %; the master rows always 60 % of a channel")
        {
            axis->setRowPercent(10);
            CHECK(axis->rowPercent() == 50);
            CHECK(reported == 50);
            CHECK(axis->channelHeight() == 18);
            CHECK(axis->masterHeight() == 18 * 60 / 100);
            CHECK(axis->contentHeight() ==
                  Timeline::kRulerHeight + 4 * axis->masterHeight() + 8 * axis->channelHeight() + 4);
            CHECK(axis->rollYMax() == 0);  // now all eight channels fit into the window
            CHECK(axis->channelAt(axis->yOfRow(7)) == 7);
            CHECK_FALSE(axis->grab().isNull());
            // `LUMIVIZ_COMPOSER_ZOOM_IMAGE=<datei.png>` stores `<file>_50.png` and `<file>_300.png` here
            const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_ZOOM_IMAGE");
            const auto storeLine = [&](const QString& extra) {
                if (image.isEmpty()) return;
                QCoreApplication::processEvents();
                CHECK(frame.grab().save(QString(image).replace(QStringLiteral(".png"), extra + QStringLiteral(".png"))));
            };
            storeLine(QStringLiteral("_50"));

            axis->setRowPercent(999);
            CHECK(axis->rowPercent() == 300);
            CHECK(axis->channelHeight() == 108);
            CHECK(axis->masterHeight() == 108 * 60 / 100);
            CHECK(axis->rollYMax() == axis->contentHeight() - 300);
            CHECK_FALSE(axis->grab().isNull());
            storeLine(QStringLiteral("_300"));
        }

        SUBCASE("Alt+wheel: ten percent per notch around the cursor — even when the system reports the wheel sideways")
        {
            const QPoint where(300, axis->yOfRow(1));
            REQUIRE(where.y() < axis->height());
            wheel(QPoint(0, 120), Qt::AltModifier, where);
            CHECK(axis->rowPercent() == 110);
            CHECK(axis->channelAt(where.y()) == 1);
            CHECK(std::abs(axis->yOfRow(1) - where.y()) <= 1);
            wheel(QPoint(120, 0), Qt::AltModifier, where);  // this is how Windows reports the wheel with Alt
            CHECK(axis->rowPercent() == 120);
            for (int i = 0; i < 6; ++i) wheel(QPoint(0, 120), Qt::AltModifier, where);
            CHECK(axis->rowPercent() == 180);
            CHECK(axis->channelAt(where.y()) == 1);
            CHECK(std::abs(axis->yOfRow(1) - where.y()) <= 2);
            wheel(QPoint(0, -240), Qt::AltModifier, where);
            CHECK(axis->rowPercent() == 160);
            // a fine wheel: two half notches are one step
            wheel(QPoint(0, 60), Qt::AltModifier, where);
            CHECK(axis->rowPercent() == 160);
            wheel(QPoint(0, 60), Qt::AltModifier, where);
            CHECK(axis->rowPercent() == 170);
            // the time stays as it is
            CHECK(axis->showsWholeTime());
        }

        SUBCASE("Ctrl+Alt+wheel: time and height together")
        {
            wheel(QPoint(0, 120), Qt::ControlModifier | Qt::AltModifier, QPoint(300, 150));
            CHECK(axis->rowPercent() == 110);
            CHECK_FALSE(axis->showsWholeTime());
            wheel(QPoint(0, -120), Qt::ControlModifier | Qt::AltModifier, QPoint(300, 150));
            CHECK(axis->rowPercent() == 100);
            CHECK(axis->showsWholeTime());
        }

        SUBCASE("low rows: below 24 pixels no points of the curve can be grabbed but the clip can be moved")
        {
            axis->setEditing(true);
            Composition mostRecent;
            QString what;
            QObject::connect(axis, &Timeline::edited, axis, [&](const Composition& fresh, const QString& w) {
                mostRecent = fresh;
                what = w;
            });
            const auto dragMove = [&](QPoint from, QPoint to) {
                QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(from), QPointF(axis->mapToGlobal(from)),
                                  Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
                QCoreApplication::sendEvent(axis, &pressure);
                QMouseEvent path(QEvent::MouseMove, QPointF(to), QPointF(axis->mapToGlobal(to)),
                                Qt::NoButton, Qt::LeftButton, Qt::AltModifier);  // Alt: free, without snapping
                QCoreApplication::sendEvent(axis, &path);
                QMouseEvent release(QEvent::MouseButtonRelease, QPointF(to), QPointF(axis->mapToGlobal(to)),
                                Qt::LeftButton, Qt::NoButton, Qt::AltModifier);
                QCoreApplication::sendEvent(axis, &release);
            };

            // 70 %: 25 pixels — the handle of the fade-in can be dragged
            axis->setRowPercent(70);
            REQUIRE(axis->curvePointsDraggable());
            QPoint grip = axis->fadeHandle(0, 0, true);
            REQUIRE(grip.x() > 0);
            dragMove(grip, grip + QPoint(40, 0));
            CHECK(what == QStringLiteral("Change fade"));
            REQUIRE(mostRecent.channels.size() == 8);
            CHECK(mostRecent.channels[0].clips[0].in.durationMs > 6000);
            CHECK(mostRecent.channels[0].clips[0].startMs == 2000);

            // 60 %: 21 pixels — at the same position the clip is moved
            axis->setComposition(k, true);
            axis->setRowPercent(60);
            REQUIRE_FALSE(axis->curvePointsDraggable());
            grip = axis->fadeHandle(0, 0, true);
            REQUIRE(grip.x() > 0);
            what.clear();
            dragMove(grip, grip + QPoint(40, 0));
            CHECK(what == QStringLiteral("Move clip"));
            CHECK(mostRecent.channels[0].clips[0].in.durationMs == 6000);
            CHECK(mostRecent.channels[0].clips[0].startMs > 2000);
        }

        SUBCASE("a name that does not fit into its row is in the tooltip")
        {
            axis->setRowPercent(50);
            const QPoint place(20, axis->yOfRow(-Timeline::kMasterRows));  // the MASTER row, 10 pixels high
            QHelpEvent help(QEvent::ToolTip, place, axis->mapToGlobal(place));
            QCoreApplication::sendEvent(axis, &help);
            CHECK(QToolTip::text() == QStringLiteral("MASTER"));
            QToolTip::hideText();
        }
    }

    // On Windows, releasing Alt alone switches the menu bar to the
    // keyboard. That must not happen after Alt+wheel — otherwise the focus would
    // be in the menu after every height zoom.
    TEST_CASE("S102 Timeline: after Alt+wheel the menu bar stays at rest")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        Composition k;
        Channel channel;
        channel.clips.push_back(clip(QStringLiteral("x.lvfx"), 2000, 12000));
        k.channels.push_back(channel);

        QMainWindow ownerWindow;
        ownerWindow.menuBar()->addMenu(QStringLiteral("File"))->addAction(QStringLiteral("Open"));
        auto* axis = new Timeline;
        ownerWindow.setCentralWidget(axis);
        axis->setComposition(k, true);
        ownerWindow.resize(700, 300);
        testwindow::placeWindow(ownerWindow);
        ownerWindow.show();
        REQUIRE(wait([&] { return ownerWindow.isVisible() && axis->height() > 100; }));
        axis->setFocus();

        const auto altPress = [&] {
            QKeyEvent shortcutOverride(QEvent::ShortcutOverride, Qt::Key_Alt, Qt::AltModifier);
            QCoreApplication::sendEvent(&ownerWindow, &shortcutOverride);
            QKeyEvent pressure(QEvent::KeyPress, Qt::Key_Alt, Qt::AltModifier);
            QCoreApplication::sendEvent(&ownerWindow, &pressure);
        };
        const auto altRelease = [&] {
            QKeyEvent release(QEvent::KeyRelease, Qt::Key_Alt, Qt::NoModifier);
            QCoreApplication::sendEvent(&ownerWindow, &release);
        };

        // Cross-check: Alt alone does activate the menu bar — otherwise the case would prove nothing
        altPress();
        altRelease();
        if (ownerWindow.menuBar()->activeAction() == nullptr)
        {
            MESSAGE("Alt alone does not activate the menu bar here — the case proves nothing in this environment");
            return;
        }
        altPress();  // and off again
        altRelease();
        REQUIRE(ownerWindow.menuBar()->activeAction() == nullptr);

        // second cross-check: a wheel with Alt that nobody handles does NOT keep
        // the menu bar from activating — without the timeline stepping in it would come on
        const QPointF place(300, 150);
        {
            altPress();
            QWheelEvent foreign(place, ownerWindow.mapToGlobal(place), QPoint(), QPoint(120, 0), Qt::NoButton,
                              Qt::AltModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(ownerWindow.menuBar(), &foreign);
            altRelease();
            CHECK(ownerWindow.menuBar()->activeAction() != nullptr);
            altPress();
            altRelease();
            REQUIRE(ownerWindow.menuBar()->activeAction() == nullptr);
        }

        altPress();
        QWheelEvent rad(place, axis->mapToGlobal(place), QPoint(), QPoint(120, 0), Qt::NoButton, Qt::AltModifier,
                        Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(axis, &rad);
        altRelease();
        CHECK(axis->rowPercent() == 110);
        CHECK(ownerWindow.menuBar()->activeAction() == nullptr);
    }

    // S102, decision Patrik ZO9: a — the app remembers the height of the rows.
    TEST_CASE("S102 Panel: the height of the rows survives the restart")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;

        ServiceContainer services;
        services.registerSingleton<ICommandBus>(
            [](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        services.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new fake::FakeEngine); });
        {
            ComposerPanel panel(services);
            CHECK(panel.timeline()->rowPercent() == 100);
            panel.timeline()->setRowPercent(150);
        }
        CHECK(QSettings().value(QStringLiteral("composer/rowHeightPercent")).toInt() == 150);
        {
            ComposerPanel panel(services);
            CHECK(panel.timeline()->rowPercent() == 150);

            // S102, decision Patrik ZO8: a — the Fit button and Ctrl+0 reset
            auto* fit = panel.findChild<QPushButton*>(QStringLiteral("composerFit"));
            REQUIRE(fit != nullptr);
            CHECK(fit->toolTip().contains(QStringLiteral("Ctrl+0")));
            for (const QString& gesture : Timeline::zoomGestures()) CHECK(fit->toolTip().contains(gesture));
            fit->click();
            CHECK(panel.timeline()->rowPercent() == 100);
            CHECK(QSettings().value(QStringLiteral("composer/rowHeightPercent")).toInt() == 100);

            // the shortcut: what is proven is the wiring, not the path of the key through the window
            auto* shortcut = panel.findChild<QShortcut*>(QStringLiteral("composerFitShortcut"));
            REQUIRE(shortcut != nullptr);
            CHECK(shortcut->key() == QKeySequence(Qt::CTRL | Qt::Key_0));
            CHECK(shortcut->context() == Qt::WidgetWithChildrenShortcut);
            panel.timeline()->setRowPercent(200);
            Q_EMIT shortcut->activated();
            CHECK(panel.timeline()->rowPercent() == 100);
        }
    }

    // S102, decisions Patrik ZO7: a (panning with the middle mouse button)
    // and ZO8: a (resetting).
    TEST_CASE("S102 Timeline: panning with the middle mouse button; reset")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        Composition k;
        for (int i = 0; i < 8; ++i)
        {
            Channel channel;
            channel.name = QStringLiteral("CH%1").arg(i + 1);
            channel.clips.push_back(clip(QStringLiteral("x.lvfx"), 2000, 22000));
            k.channels.push_back(channel);
        }
        auto* axis = new Timeline;
        TimelineFrame frame(axis);
        axis->setComposition(k, true);
        frame.resize(700, 300);
        testwindow::placeWindow(frame);
        frame.show();
        REQUIRE(wait([&] { return frame.isVisible() && axis->height() == 300 && axis->width() < 700; }));

        const auto mouse = [&](QEvent::Type kind, QPoint place, Qt::MouseButton pianoKey, Qt::MouseButtons pressed) {
            QMouseEvent event(kind, QPointF(place), QPointF(axis->mapToGlobal(place)), pianoKey, pressed,
                                 Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &event);
        };

        SUBCASE("nothing changed: nothing to pan and nothing to reset")
        {
            CHECK_FALSE(axis->zoomChanged());
            const int yBefore = axis->rollY();
            mouse(QEvent::MouseButtonPress, QPoint(400, 150), Qt::MiddleButton, Qt::MiddleButton);
            mouse(QEvent::MouseMove, QPoint(300, 150), Qt::NoButton, Qt::MiddleButton);
            mouse(QEvent::MouseButtonRelease, QPoint(300, 150), Qt::MiddleButton, Qt::NoButton);
            CHECK(axis->rollX() == 0);  // the whole length is already there
            CHECK(axis->rollY() == yBefore);
        }

        SUBCASE("the content follows the mouse in both directions up to the limits")
        {
            axis->zoomTime(4.0, axis->xOf(0));
            REQUIRE(axis->rollXMax() > 200);
            REQUIRE(axis->rollYMax() > 50);
            CHECK(axis->zoomChanged());

            mouse(QEvent::MouseButtonPress, QPoint(400, 200), Qt::MiddleButton, Qt::MiddleButton);
            mouse(QEvent::MouseMove, QPoint(280, 160), Qt::NoButton, Qt::MiddleButton);
            CHECK(axis->rollX() == 120);
            CHECK(axis->rollY() == 40);
            // back past the start: the start is as far as it goes
            mouse(QEvent::MouseMove, QPoint(600, 290), Qt::NoButton, Qt::MiddleButton);
            CHECK(axis->rollX() == 0);
            CHECK(axis->rollY() == 0);
            mouse(QEvent::MouseMove, QPoint(340, 180), Qt::NoButton, Qt::MiddleButton);
            CHECK(axis->rollX() == 60);
            CHECK(axis->rollY() == 20);
            mouse(QEvent::MouseButtonRelease, QPoint(340, 180), Qt::MiddleButton, Qt::NoButton);
            // released: a movement without a button no longer pans
            mouse(QEvent::MouseMove, QPoint(100, 100), Qt::NoButton, Qt::NoButton);
            CHECK(axis->rollX() == 60);
            CHECK(axis->rollY() == 20);
            // and the middle button has clicked nothing
            CHECK(axis->selectedChannel() == -1);

            axis->resetZoom();
            CHECK_FALSE(axis->zoomChanged());
            CHECK(axis->showsWholeTime());
            CHECK(axis->rollX() == 0);
        }

        SUBCASE("in the middle of a drag on the clip the middle button does not pan")
        {
            axis->setEditing(true);
            axis->zoomTime(4.0, axis->xOf(0));
            const QPoint inClip(axis->xOf(6000), axis->yOfRow(0));
            mouse(QEvent::MouseButtonPress, inClip, Qt::LeftButton, Qt::LeftButton);
            mouse(QEvent::MouseButtonPress, inClip, Qt::MiddleButton, Qt::LeftButton | Qt::MiddleButton);
            mouse(QEvent::MouseMove, inClip + QPoint(-80, 0), Qt::NoButton, Qt::LeftButton | Qt::MiddleButton);
            CHECK(axis->rollX() == 0);
            mouse(QEvent::MouseButtonRelease, inClip + QPoint(-80, 0), Qt::LeftButton, Qt::NoButton);
        }

        SUBCASE("reset: the whole length and the normal height")
        {
            axis->zoomTime(3.0, axis->xOf(8000));
            axis->setRowPercent(220);
            REQUIRE(axis->zoomChanged());
            axis->resetZoom();
            CHECK(axis->showsWholeTime());
            CHECK(axis->rowPercent() == 100);
            CHECK_FALSE(axis->zoomChanged());
        }
    }

    // S102, decision Patrik ZO6: the excerpt follows the play marker —
    // continuously (the default) or page-wise; a pressed mouse button holds it.
    TEST_CASE("S102 Timeline: follow the playhead — smooth; by page; held")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        Composition k;
        for (int i = 0; i < 3; ++i)
        {
            Channel channel;
            channel.name = QStringLiteral("CH%1").arg(i + 1);
            channel.clips.push_back(clip(QStringLiteral("x.lvfx"), 0, 100000));
            k.channels.push_back(channel);
        }
        auto* axis = new Timeline;
        TimelineFrame frame(axis);
        axis->setComposition(k, true);
        frame.resize(700, 300);
        testwindow::placeWindow(frame);
        frame.show();
        REQUIRE(wait([&] { return frame.isVisible() && axis->width() == 700; }));
        const int totalWidth = axis->width() - Timeline::kHeaderWidth - Timeline::kBorder;
        const int center = Timeline::kHeaderWidth + totalWidth / 2;
        using FollowPlayhead = Timeline::FollowPlayhead;

        SUBCASE("without zoom or switched off nothing moves")
        {
            axis->setFollowPlayhead(FollowPlayhead::Continuous);
            axis->setPosition(60000);
            CHECK(axis->rollX() == 0);  // the whole length is there
            axis->zoomTime(8.0, axis->xOf(0));
            axis->setFollowPlayhead(FollowPlayhead::Off);
            axis->setPosition(70000);
            CHECK(axis->rollX() == 0);
        }

        SUBCASE("smooth: the marker stays in the middle — at the start and at the end it moves itself")
        {
            axis->zoomTime(8.0, axis->xOf(0));
            axis->setFollowPlayhead(FollowPlayhead::Continuous);
            axis->setPosition(1000);
            CHECK(axis->rollX() == 0);
            CHECK(axis->xOf(1000) < center);
            for (const std::int64_t ms : {std::int64_t{40000}, std::int64_t{40033}, std::int64_t{60000}})
            {
                axis->setPosition(ms);
                CHECK(std::abs(axis->xOf(ms) - center) <= 1);
            }
            axis->setPosition(Timeline::displayLength(k) - 100);
            CHECK(axis->rollX() == axis->rollXMax());
            // back to the start (loop): the excerpt goes along
            axis->setPosition(0);
            CHECK(axis->rollX() == 0);
        }

        SUBCASE("by page: only when the marker leaves the excerpt — then it stands on the left")
        {
            axis->zoomTime(8.0, axis->xOf(0));
            axis->setFollowPlayhead(FollowPlayhead::PageWise);
            const std::int64_t rim = axis->positionOf(axis->width() - Timeline::kBorder - 1);
            axis->setPosition(rim - 500);
            CHECK(axis->rollX() == 0);
            axis->setPosition(rim + 500);
            CHECK(axis->rollX() > 0);
            CHECK(std::abs(axis->xOf(rim + 500) - Timeline::kHeaderWidth) <= 1);
            const int side = axis->rollX();
            axis->setPosition(rim + 2000);  // within the new page: it stands still
            CHECK(axis->rollX() == side);
            axis->setPosition(0);  // the loop jumps back
            CHECK(axis->rollX() == 0);
        }

        SUBCASE("a pressed mouse button holds the excerpt and so does a dragged scroll bar")
        {
            axis->zoomTime(8.0, axis->xOf(0));
            axis->setFollowPlayhead(FollowPlayhead::Continuous);
            const QPoint free(300, 280);  // below the channels
            QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(free), QPointF(axis->mapToGlobal(free)),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &pressure);
            axis->setPosition(50000);
            CHECK(axis->rollX() == 0);
            QMouseEvent release(QEvent::MouseButtonRelease, QPointF(free), QPointF(axis->mapToGlobal(free)),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &release);
            axis->setPosition(50033);
            CHECK(std::abs(axis->xOf(50033) - center) <= 1);

            QScrollBar* beam = frame.horizontalBar();
            Q_EMIT beam->sliderPressed();
            beam->setValue(10);
            axis->setPosition(60000);
            CHECK(axis->rollX() == 10);
            Q_EMIT beam->sliderReleased();
            axis->setPosition(60033);
            CHECK(std::abs(axis->xOf(60033) - center) <= 1);
        }

        SUBCASE("measured: how long the axis takes to draw a frame (twelve channels; eight of them songs with waveform)")
        {
            Composition large;
            std::vector<float> envelope(6000);  // five minutes, one value per 50 ms
            for (std::size_t i = 0; i < envelope.size(); ++i) envelope[i] = static_cast<float>((i * 37) % 100) / 100.0f;
            for (int i = 0; i < 12; ++i)
            {
                Channel channel;
                channel.name = QStringLiteral("K%1").arg(i + 1);
                channel.kind = i < 4 ? ChannelKind::Visual : ChannelKind::Audio;
                for (int c = 0; c < 4; ++c)
                {
                    VisualClip part = clip(i < 4 ? QStringLiteral("x.lvfx") : QStringLiteral("song.mp3"),
                                           c * 300000, c * 300000 + 290000);
                    part.in.durationMs = 8000;
                    part.out.durationMs = 8000;
                    channel.clips.push_back(part);
                }
                large.channels.push_back(channel);
            }
            axis->setComposition(large, true);
            axis->setEnvelope(QStringLiteral("song.mp3"), envelope, 50);
            frame.resize(1600, 600);
            REQUIRE(wait([&] { return axis->height() > 500; }));
            axis->zoomTime(20.0, axis->xOf(0));
            const auto measure = [&](FollowPlayhead kind) {
                axis->setFollowPlayhead(kind);
                axis->setPosition(200000);
                QElapsedTimer clock;
                clock.start();
                const int images = 60;
                for (int i = 1; i <= images; ++i)
                {
                    axis->setPosition(200000 + i * 33);
                    (void)axis->grab();
                }
                return static_cast<double>(clock.elapsed()) / images;
            };
            // Cross-check: without following too, the axis redraws per tick — the marker moves
            const double without = measure(FollowPlayhead::Off);
            const double steadiness = measure(FollowPlayhead::Continuous);
            MESSAGE("Timeline 1600 x 600, twelve channels, ms per frame (with grab): without following "
                    << without << ", smooth " << steadiness);
            CHECK(steadiness < 33.0);  // the tick of the panel: 30 times per second
        }
    }

    // Following the playhead on the real panel: the switch, and that the excerpt follows
    // while the composition is running — not when it is stopped.
    TEST_CASE("S102 Panel: Scroll with playhead — the switch; while running the excerpt follows but not at a standstill")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;

        // the settings: default on and continuous
        CHECK(Session::followPlayheadOn());
        CHECK_FALSE(Session::followPlayheadPageWise());
        Session::setFollowPlayheadPageWise(true);
        CHECK(Session::followPlayheadPageWise());
        Session::setFollowPlayheadPageWise(false);

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        Composition k;
        Channel channel;
        channel.name = QStringLiteral("CH1");
        channel.clips = {clip(red, 0, 120000)};
        k.channels = {channel};
        const QString file = dir.filePath(QStringLiteral("lang.lvcomp"));
        REQUIRE(saveComposition(k, file));

        ServiceContainer services;
        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        if (!widget.hasVisualizer() || !wait([&] { return widget.isVisible(); }))
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }
        ComposerPanel panel(services);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 300);
        testwindow::placeWindow(panel);
        panel.show();
        REQUIRE(wait([&] { return panel.timeline()->width() > 400; }));
        Session* session = panel.session();
        Timeline* axis = panel.timeline();
        auto* switchControl = panel.findChild<QCheckBox*>(QStringLiteral("composerScrollWithPlayhead"));
        auto* on = panel.findChild<QCheckBox*>(QStringLiteral("composerAn"));
        auto* play = panel.findChild<QPushButton*>(QStringLiteral("composerPlay"));
        REQUIRE(switchControl != nullptr);
        REQUIRE(on != nullptr);
        REQUIRE(play != nullptr);
        CHECK(switchControl->isChecked());

        Session::setOpenHolds(true);
        REQUIRE(session->load(file));
        on->click();
        REQUIRE(session->on());
        if (session->running()) play->click();  // start in the stopped state
        REQUIRE(wait([&] { return !session->running(); }));
        // (read the width only when checking: the window finds its width after the first frame)
        const auto center = [&] {
            return Timeline::kHeaderWidth + (axis->width() - Timeline::kHeaderWidth - Timeline::kBorder) / 2;
        };
        MESSAGE("Composer panel: narrowest width " << panel.minimumSizeHint().width() << " Pixel");

        // zoomed in, stopped: a jump leaves the excerpt where it is
        axis->zoomTime(16.0, axis->xOf(0));
        REQUIRE(axis->rollXMax() > 1000);
        session->jumpTo(60000);
        REQUIRE(wait([&] { return axis->xOf(60000) != Timeline::kHeaderWidth && session->positionMs() >= 60000; }));
        QCoreApplication::processEvents();
        CHECK(axis->rollX() == 0);

        // running: the excerpt follows, the marker is in the middle
        play->click();
        REQUIRE(wait([&] { return session->running() && axis->rollX() > 0; }));
        REQUIRE(wait([&] { return axis->positionMs() > 60300; }));
        // measured at the position the axis shows — its tick lags behind the clock of the session
        CHECK(axis->followPlayhead() == Timeline::FollowPlayhead::Continuous);
        CHECK(std::abs(axis->xOf(axis->positionMs()) - center()) <= 1);

        // switch off: the excerpt stands still, the setting is remembered
        switchControl->click();
        CHECK_FALSE(Session::followPlayheadOn());
        QCoreApplication::processEvents();
        const int scrolled = axis->rollX();
        const std::int64_t now = axis->positionMs();
        REQUIRE(wait([&] { return axis->positionMs() > now + 300; }));
        CHECK(axis->rollX() == scrolled);
        play->click();

        // a new panel reads the switch from the settings
        ComposerPanel second(services);
        auto* switch2 = second.findChild<QCheckBox*>(QStringLiteral("composerScrollWithPlayhead"));
        REQUIRE(switch2 != nullptr);
        CHECK_FALSE(switch2->isChecked());
    }

    // Seam N9 grows (S102, decision Patrik ZO6): the kind of following
    // is in Settings, in the Composer block.
    TEST_CASE("S102 Seam N9: Settings — Scroll with playhead; Smooth or By page")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;

        ServiceContainer services;
        {
            SettingsPanel settings(services);
            auto* choice = settings.findChild<QComboBox*>(QStringLiteral("composerScrollWithPlayheadMode"));
            REQUIRE(choice != nullptr);
            REQUIRE(choice->count() == 2);
            CHECK(choice->itemText(0) == QStringLiteral("Smooth"));
            CHECK(choice->itemText(1) == QStringLiteral("By page"));
            // default: continuous
            CHECK(choice->currentIndex() == 0);
            CHECK_FALSE(Session::followPlayheadPageWise());
            choice->setCurrentIndex(1);
            CHECK(Session::followPlayheadPageWise());
            // the neighbors in the same block stay as they were
            CHECK(settings.findChild<QWidget*>(QStringLiteral("composerNewClipSeconds")) != nullptr);
            // S105: the Sichttest check box only appears if the controller lies next to the
            // exe — next to the test exe it does not (as in the release package)
            CHECK(settings.findChild<QWidget*>(QStringLiteral("composerSichttestPlaysAfterLoad")) == nullptr);
            CHECK(settings.findChild<QWidget*>(QStringLiteral("composerAtEnd")) != nullptr);
            CHECK(Session::newClipMs() == 20000);
        }
        {
            // a newly opened Settings panel shows the choice
            SettingsPanel settings(services);
            auto* choice = settings.findChild<QComboBox*>(QStringLiteral("composerScrollWithPlayheadMode"));
            REQUIRE(choice != nullptr);
            CHECK(choice->currentIndex() == 1);
            choice->setCurrentIndex(0);
            CHECK_FALSE(Session::followPlayheadPageWise());
        }
    }

    TEST_CASE("S127 Loop 3b Panel: drag a .lvloop into the real Composer panel — a loop clip with its pass")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        QDir root = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
        for (int i = 0; i < 6; ++i) root.cdUp();
        const QString drums = root.filePath(QStringLiteral("asset/loop/drums_demo.lvloop"));
        const QString effects = root.filePath(QStringLiteral("asset/loop/effects_demo.lvloop"));
        REQUIRE(QFileInfo::exists(drums));
        REQUIRE(QFileInfo::exists(effects));
        lumi::loop::Loop drumsLoop;
        lumi::loop::Loop effectLoop;
        REQUIRE(lumi::loop::loadLoop(drums, drumsLoop));
        REQUIRE(lumi::loop::loadLoop(effects, effectLoop));

        Composition k;
        Channel imageChannel;
        imageChannel.name = QStringLiteral("CH1");
        imageChannel.clips = {clip(red, 0, 60000)};
        Channel tone;
        tone.name = QStringLiteral("A1");
        tone.kind = ChannelKind::Audio;
        k.channels = {imageChannel, tone};
        const QString file = dir.filePath(QStringLiteral("loops.lvcomp"));
        REQUIRE(saveComposition(k, file));

        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        services.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new fake::FakeEngine); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);

        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        if (!widget.hasVisualizer() || !wait([&] { return widget.isVisible(); }))
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }
        ComposerPanel panel(services);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 420);
        testwindow::placeWindow(panel);
        panel.show();
        REQUIRE(wait([&] { return panel.timeline()->width() > 400; }));
        Session* session = panel.session();
        Timeline* axis = panel.timeline();
        REQUIRE(session->load(file));
        auto* edit = panel.findChild<QCheckBox*>(QStringLiteral("composerEdit"));
        REQUIRE(edit != nullptr);
        edit->click();
        REQUIRE(axis->edit());
        const auto audioClips = [&] { return session->composition().channels[1].clips; };

        // --- a loop into the audio channel: as long as one pass, without a source length (it never ends)
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(5200), axis->yOfRow(1)), {drums}));
        REQUIRE(audioClips().size() == 1);
        const Clip c = audioClips()[0];
        CHECK(c.file == drums);
        CHECK(isLoop(c.file));
        CHECK(c.startMs == 5000);  // on the grid
        CHECK(c.durationMs() == static_cast<std::int64_t>(std::llround(drumsLoop.passMs())));
        CHECK(c.sourceMs == 0);
        CHECK(bus->undoDescription() == "Add song");  // an audio clip, like a song

        // --- a second one, with effects, after it
        const std::int64_t behind = c.endMs + 1000;
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(behind), axis->yOfRow(1)), {effects}));
        REQUIRE(audioClips().size() == 2);
        CHECK(audioClips()[1].file == effects);
        CHECK(audioClips()[1].durationMs() == static_cast<std::int64_t>(std::llround(effectLoop.passMs())));
        // the end of the composition follows it
        CHECK(session->lengthMs() == audioClips()[1].endMs);

        // --- a loop into an image channel does not become an image clip
        const std::size_t images = session->composition().channels[0].clips.size();
        (void)axis->dropFiles(QPoint(axis->xOf(30000), axis->yOfRow(0)), {drums});
        for (const Clip& b : session->composition().channels[0].clips) CHECK_FALSE(isLoop(b.file));
        CHECK(session->composition().channels[0].clips.size() == images);

        // --- undo takes the clips back one by one
        while (audioClips().size() > 0 && bus->canUndo()) REQUIRE(bus->undo());
        CHECK(audioClips().empty());
    }

    TEST_CASE("S142 Panel 29e: Play waits for the tones of the loop clips — the time field says so (TV7 a)")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;

        // the fake engine decodes, but holds as long as the case wants it to
        class HoldingEngine : public fake::FakeEngine
        {
        public:
            std::atomic<bool> hold{false};
            std::atomic<int> asked{0};
            [[nodiscard]] std::vector<float> decodeStereo(const QString&, int, double) override
            {
                ++asked;
                while (hold) std::this_thread::yield();
                return std::vector<float>(200, 0.5f);
            }
        };

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        // a loop whose sound is a file that does not exist: it is never in the tone cache
        lumi::loop::Loop loop;
        loop.beatsPerBar = 1;
        lumi::loop::Pattern m;
        m.name = QStringLiteral("M");
        m.lanes = {{QStringLiteral("A"), dir.filePath(QStringLiteral("klopf.wav")), 1.0, 0.0, false}};
        m.rows = {{1, 0, 0, 0}};
        loop.pattern = {m};
        loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("M"), 0, 1}}}};
        const QString loopFile = dir.filePath(QStringLiteral("beat.lvloop"));
        REQUIRE(lumi::loop::saveLoop(loop, loopFile));
        Composition k;
        Channel tone;
        tone.name = QStringLiteral("A1");
        tone.kind = ChannelKind::Audio;
        tone.clips = {clip(loopFile, 0, 8000)};
        k.channels = {tone};
        const QString file = dir.filePath(QStringLiteral("loops.lvcomp"));
        REQUIRE(saveComposition(k, file));

        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        services.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new HoldingEngine); });
        auto* engine = dynamic_cast<HoldingEngine*>(services.tryResolve<IAudioEngine>());
        REQUIRE(engine != nullptr);

        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        if (!widget.hasVisualizer() || !wait([&] { return widget.isVisible(); }))
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }
        ComposerPanel panel(services);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 420);
        testwindow::placeWindow(panel);
        panel.show();
        auto* time = panel.findChild<QLabel*>(QStringLiteral("composerZeit"));
        auto* play = panel.findChild<QPushButton*>(QStringLiteral("composerPlay"));
        REQUIRE(time != nullptr);
        REQUIRE(play != nullptr);
        Session* session = panel.session();

        // --- load: the tones are computed ahead at once (H1 a) — here they hang
        lumi::loop::toneCache().clear();
        engine->hold = true;
        REQUIRE(session->load(file));
        REQUIRE(wait([&] { return engine->asked.load() > 0; }));

        // --- Play: the clock is stopped, the time field says what is being computed; Play shows Pause
        play->click();
        CHECK(session->isWaitingForTones());
        CHECK_FALSE(session->running());
        REQUIRE(wait([&] { return time->text().startsWith(QStringLiteral("Preparing sounds… 0 / 1")); }));
        CHECK(play->toolTip() == QStringLiteral("Pause"));

        // --- Pause cancels the waiting; Play waits again
        play->click();
        CHECK_FALSE(session->isWaitingForTones());
        CHECK_FALSE(session->running());
        play->click();
        CHECK(session->isWaitingForTones());

        // --- the tones are there: the clock runs
        engine->hold = false;
        session->waitForTones();
        CHECK_FALSE(session->isWaitingForTones());
        CHECK(session->running());
        REQUIRE(wait([&] { return !time->text().startsWith(QStringLiteral("Preparing")); }));
        // the audio routing fetches the sound for its clip itself once more: a file that does not
        // exist is never in the cache — then the clip sounds as soon as its own job is done too (D)
        REQUIRE(wait([&] { return session->audioPreparation().total == 0; }));
        session->stop();
        lumi::loop::toneCache().clear();
    }
}
