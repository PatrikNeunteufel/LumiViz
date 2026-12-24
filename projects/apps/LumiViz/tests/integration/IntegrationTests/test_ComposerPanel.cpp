/**
 ****************************************************************************************
 * @file   test_ComposerPanel.cpp
 * @brief  Composer, Stufe C2b: das Panel zum Ansehen
 *         (docs/ui/Composer_Konzept.md §7)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Das Panel an der echten Fassade (`VisualizerWidget` mit Render-Thread): die
 * Knoepfe bedienen die Sitzung, ein Klick ins Lineal springt, ein Klick auf
 * einen Clip zeigt ihn in der Clip-Zeile.
 *
 * `LUMIVIZ_COMPOSER_PANEL_BILD=<datei.png>` legt ein Bild des Panels ab.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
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
    QMouseEvent los(QEvent::MouseButtonRelease, QPointF(place), QPointF(target.mapToGlobal(place)),
                    Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &los);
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

        // A1: ein Song 0–10 s, ein Loop 10–30 s
        Composition k = newComposition();
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertSong(k, 1, QStringLiteral("C:/musik/eins.mp3"), 0, 10000) == 0);
        const QString loopFile = QStringLiteral("C:/loops/beat.lvloop");
        REQUIRE(insertSong(k, 1, loopFile, 10000, 20000) == 1);
        REQUIRE(isLoop(loopFile));

        Timeline axis;
        axis.resize(900, 320);
        axis.setComposition(k, true);
        (void)axis.grab();  // ohne Fenster kommt das erste resizeEvent erst hier
        QStringList requested;
        QObject::connect(&axis, &Timeline::openLoopInPanel,
                         [&requested](const QString& file) { requested << file; });

        // das Menue fangen: die Namen der Eintraege, und den Loop-Eintrag waehlen, wenn er da ist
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
            // die Mitte der Zeile A1 (yVonZeile gibt die Mitte), unterhalb der Griffe oben im Clip
            const QPoint place(axis.xOf(ms), axis.yOfRow(1) + 4);
            QContextMenuEvent event(QContextMenuEvent::Mouse, place, axis.mapToGlobal(place));
            QCoreApplication::sendEvent(&axis, &event);
        };

        // ohne Edit: der Eintrag steht da, die Wahl meldet die Datei
        REQUIRE_FALSE(axis.edit());
        right(20000);
        CHECK(names.contains(QStringLiteral("composerOpenInLoopPanel")));
        CHECK(requested == QStringList{loopFile});
        // auf dem Song: kein solcher Eintrag
        right(5000);
        CHECK_FALSE(names.contains(QStringLiteral("composerOpenInLoopPanel")));
        CHECK(requested.size() == 1);
        // mit Edit: ebenso, neben den Eintraegen zum Bearbeiten
        axis.setEditing(true);
        right(20000);
        CHECK(names.contains(QStringLiteral("composerOpenInLoopPanel")));
        CHECK(names.contains(QStringLiteral("composerClipEnabled")));
        CHECK(requested.size() == 2);
        selecting = false;
        right(5000);
        CHECK_FALSE(names.contains(QStringLiteral("composerOpenInLoopPanel")));
        lumi::ui::setMenuObserverForTests({});

        // das Panel gibt den Wunsch als LoadLoopEvent an den Bus — wie der Doppelklick im Audio Browser
        ServiceContainer services;
        services.registerSingleton<IEventBus>([](ServiceContainer&) { return std::make_unique<EventBus>(); });
        QStringList amBus;
        const auto subscription = services.tryResolve<IEventBus>()->subscribeScoped<LoadLoopEvent>(
            [&amBus](const LoadLoopEvent& e) { amBus << QString::fromStdString(e.path); });
        ComposerPanel panel(services);
        Q_EMIT panel.timeline()->openLoopInPanel(loopFile);
        CHECK(amBus == QStringList{loopFile});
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

        auto* an = panel.findChild<QCheckBox*>(QStringLiteral("composerAn"));
        auto* play = panel.findChild<QPushButton*>(QStringLiteral("composerPlay"));
        auto* stop = panel.findChild<QPushButton*>(QStringLiteral("composerStop"));
        auto* loop = panel.findChild<QPushButton*>(QStringLiteral("composerLoop"));
        auto* resume = panel.findChild<QPushButton*>(QStringLiteral("composerResume"));
        auto* time = panel.findChild<QLabel*>(QStringLiteral("composerZeit"));
        auto* name = panel.findChild<QLabel*>(QStringLiteral("composerDatei"));
        auto* clipRow = panel.findChild<QLabel*>(QStringLiteral("composerClip"));
        REQUIRE(an != nullptr);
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

        // --- nichts geladen: nichts zu bedienen
        CHECK_FALSE(an->isEnabled());
        CHECK_FALSE(play->isEnabled());
        CHECK_FALSE(stop->isEnabled());
        CHECK(time->text().isEmpty());
        CHECK(clipRow->text().isEmpty());

        // --- geladen (ueber die Sitzung, wie es das Menue tut): das Panel zieht nach
        REQUIRE(session->load(file));
        CHECK(an->isEnabled());
        CHECK_FALSE(an->isChecked());  // geladen ist nicht an
        CHECK(play->isEnabled());
        CHECK(name->text() == QStringLiteral("probe.lvcomp"));
        CHECK(time->text() == QStringLiteral("0:00.0 / 1:00.0"));
        CHECK(clipRow->text() == QStringLiteral("No clip selected"));
        // die Achse zeigt die ganze Laenge und etwas Luft dahinter (C3b: zum Hinausziehen)
        CHECK(axis->xOf(0) == Timeline::kHeaderWidth);
        CHECK(Timeline::displayLength(session->composition()) == 72000);
        CHECK(axis->xOf(72000) == axis->width() - Timeline::kBorder);
        CHECK(axis->xOf(60000) < axis->width() - Timeline::kBorder - 50);
        CHECK(axis->positionOf(axis->xOf(30000)) == doctest::Approx(30000).epsilon(0.01));
        // CH1 steht in der obersten Zeile (Entscheid Patrik S95)
        CHECK(axis->channelOfRow(0) == 0);
        CHECK(axis->channelOfRow(1) == 1);

        // --- Clips anklicken
        click(*axis, QPoint(axis->xOf(25000), axis->yOfRow(1)));  // CH2, Blau
        CHECK(axis->selectedChannel() == 1);
        CHECK(axis->selectedClip() == 0);
        CHECK(clipRow->text() ==
              QStringLiteral("CH2 · Blau.lvfx · 0:15.0 – 0:35.0 · Additive"));
        click(*axis, QPoint(axis->xOf(45000), axis->yOfRow(0)));  // CH1, zweiter Clip
        CHECK(axis->selectedChannel() == 0);
        CHECK(axis->selectedClip() == 1);
        CHECK(clipRow->text().startsWith(QStringLiteral("CH1 · Blau.lvfx · 0:30.0 – 1:00.0")));
        click(*axis, QPoint(axis->xOf(25000), axis->yOfRow(0)));  // Luecke in CH1
        CHECK(axis->selection() == nullptr);
        CHECK(clipRow->text() == QStringLiteral("No clip selected"));

        // --- Klick ins Lineal bei ausgeschaltetem Composer: merkt die Stelle
        click(*axis, QPoint(axis->xOf(30000), 6));
        CHECK(session->positionMs() == axis->positionOf(axis->xOf(30000)));
        CHECK_FALSE(session->an());
        // die Zeit zeigt die Stelle des Klicks (auf den Pixel gerundet)
        CHECK(time->text().startsWith(ComposerPanel::timeText(session->positionMs())));
        CHECK(session->positionMs() == doctest::Approx(30000).epsilon(0.01));

        // --- Composer on
        an->click();
        REQUIRE(session->an());
        CHECK(an->isChecked());
        CHECK_FALSE(session->running());

        // --- Play / Pause mit einem Knopf, Stopp
        play->click();
        CHECK(session->running());
        CHECK(play->toolTip() == QStringLiteral("Pause"));
        REQUIRE(wait([&] { return session->positionMs() > 30100; }));
        CHECK(time->text().startsWith(QStringLiteral("0:30.")));
        play->click();
        CHECK_FALSE(session->running());
        CHECK(play->toolTip() == QStringLiteral("Play"));
        click(*axis, QPoint(axis->xOf(10000), 6));  // Sprung bei laufendem Composer
        CHECK(session->positionMs() == axis->positionOf(axis->xOf(10000)));
        stop->click();
        CHECK(session->positionMs() == 0);
        CHECK(session->an());

        // --- Loop und Resume
        CHECK_FALSE(session->loop());
        loop->click();
        CHECK(session->loop());
        CHECK(loop->isChecked());
        CHECK_FALSE(Session::resumeAn());
        CHECK(resume->styleSheet().isEmpty());
        resume->click();
        CHECK(Session::resumeAn());
        CHECK(resume->isChecked());
        CHECK_FALSE(resume->styleSheet().isEmpty());  // blau: an
        CHECK(resume->toolTip().contains(QStringLiteral("(ON)")));
        resume->click();
        CHECK_FALSE(Session::resumeAn());
        // Sichttest 11 (S130): der Klick schaltet den Knopf schon vor dem Panel um —
        // er blieb blau und sagte „ON“, obwohl Resume aus war
        CHECK_FALSE(resume->isChecked());
        CHECK(resume->styleSheet().isEmpty());
        CHECK_FALSE(resume->toolTip().contains(QStringLiteral("(ON)")));

        const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD");
        if (!image.isEmpty())
        {
            click(*axis, QPoint(axis->xOf(25000), axis->yOfRow(1)));
            session->jumpTo(22000);
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(image));
        }

        // --- Composer aus ueber den Schalter; die Komposition bleibt
        an->click();
        CHECK_FALSE(session->an());
        CHECK_FALSE(an->isChecked());
        CHECK(session->loaded());

        // --- Close Composition: das Panel ist wieder leer
        session->unload();
        CHECK_FALSE(an->isEnabled());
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
        CHECK_FALSE(edit->isEnabled());  // nichts geladen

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
            QMouseEvent los(QEvent::MouseButtonRelease, QPointF(b), QPointF(axis->mapToGlobal(b)),
                            Qt::LeftButton, Qt::NoButton, keys);
            QCoreApplication::sendEvent(axis, &los);
        };

        // --- Edit aus (Vorgabe): ein Zug aendert nichts, die Mischart ist gesperrt
        CHECK(edit->isEnabled());
        CHECK_FALSE(edit->isChecked());
        tension(10000, 15000, 0);
        CHECK(ch1()[0].startMs == 0);
        CHECK_FALSE(session->unsaved());
        CHECK(axis->selectedClip() == 0);  // angeklickt ist er trotzdem
        CHECK_FALSE(mixMode->isEnabled());
        CHECK_FALSE(saving->isEnabled());
        CHECK_FALSE(bus->canUndo());

        // --- Edit an: verschieben, auf das Raster von 1 s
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

        // --- Undo und Redo ueber den CommandBus der App
        REQUIRE(bus->canUndo());
        CHECK(bus->undoDescription() == "Move clip");
        REQUIRE(bus->undo());
        CHECK(ch1()[0].startMs == 0);
        CHECK_FALSE(session->unsaved());
        CHECK(name->text() == QStringLiteral("probe.lvcomp"));
        REQUIRE(bus->redo());
        CHECK(ch1()[0].startMs == 5000);

        // --- ohne Taste haelt der Clip am Nachbarn: buendig vor Blau
        tension(15000, 24000, 0);
        CHECK(ch1()[0].startMs == 10000);
        CHECK(ch1()[0].endMs == 30000);
        REQUIRE(bus->undo());
        CHECK(ch1()[0].startMs == 5000);

        // --- die rechte Kante: rastet an der Kante des Clips im anderen Kanal ein (42 s liegt nicht an)
        tension(25000, 27300, 0, Qt::NoModifier, -3);
        CHECK(ch1()[0].startMs == 5000);
        CHECK(ch1()[0].endMs == 27000);
        CHECK(bus->undoDescription() == "Resize clip");
        // mit Alt frei: nicht auf dem Raster
        tension(27000, 28400, 0, Qt::AltModifier, -3);
        CHECK(ch1()[0].endMs > 27000);
        CHECK(ch1()[0].endMs % 1000 != 0);
        REQUIRE(bus->undo());
        CHECK(ch1()[0].endMs == 27000);

        // --- Ctrl: der Nachbar wird gekuerzt; Ctrl+Shift: er rueckt mit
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

        // --- in die Zeile darunter gezogen: der Clip wechselt den Kanal
        tension(15000, 15000, 0, Qt::NoModifier, 0, 1);
        REQUIRE(ch1().size() == 1);
        CHECK(ch1()[0].startMs == 30000);
        REQUIRE(session->composition().channels[1].clips.size() == 2);
        CHECK(session->composition().channels[1].clips[0].startMs == 5000);
        CHECK(session->composition().channels[1].clips[0].endMs == 27000);
        CHECK(axis->selectedChannel() == 1);
        CHECK(axis->selectedClip() == 0);
        CHECK(clipRow->text().startsWith(QStringLiteral("CH2 · Rot.lvfx · 0:05.0 – 0:27.0")));
        // und weiter nach rechts auf den Clip dort: ohne Taste haelt er buendig davor
        tension(15000, 35000, 1);
        CHECK(session->composition().channels[1].clips[0].startMs == 20000);
        CHECK(session->composition().channels[1].clips[0].endMs == 42000);
        REQUIRE(bus->undo());
        REQUIRE(bus->undo());
        REQUIRE(ch1().size() == 2);
        CHECK(ch1()[0].startMs == 5000);
        CHECK(session->composition().channels[1].clips.size() == 1);

        // --- Mischart des angeklickten Clips
        click(*axis, QPoint(axis->xOf(47000), axis->yOfRow(1)));  // CH2
        REQUIRE(axis->selectedChannel() == 1);
        CHECK(mixMode->currentIndex() == 0);
        Q_EMIT mixMode->activated(static_cast<int>(MixMode::Maximum));
        CHECK(session->composition().channels[1].clips[0].mixMode == MixMode::Maximum);
        CHECK(clipRow->text().endsWith(QStringLiteral("Maximum")));
        CHECK(bus->undoDescription() == "Change blend mode");

        // --- Entf loescht den angeklickten Clip
        QKeyEvent deleteKey(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        QCoreApplication::sendEvent(axis, &deleteKey);
        CHECK(session->composition().channels[1].clips.empty());
        CHECK(axis->selection() == nullptr);
        REQUIRE(bus->undo());
        CHECK(session->composition().channels[1].clips.size() == 1);

        // --- Save schreibt in die geladene Datei; danach ist nichts mehr offen
        REQUIRE(session->unsaved());
        saving->click();
        CHECK_FALSE(session->unsaved());
        CHECK(name->text() == QStringLiteral("probe.lvcomp"));
        Composition loaded;
        REQUIRE(loadComposition(file, loaded));
        CHECK(loaded.channels[0].clips[0].endMs == 27000);
        CHECK(loaded.channels[1].clips[0].mixMode == MixMode::Maximum);

        // --- das Ende (Befund Patrik S95): es folgt dem letzten Clip, bis „Fixed end" gesetzt ist
        auto* fixedEnd = panel.findChild<QCheckBox*>(QStringLiteral("composerFixedEnd"));
        auto* endTime = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerEndTime"));
        REQUIRE(fixedEnd != nullptr);
        REQUIRE(endTime != nullptr);
        CHECK(fixedEnd->isEnabled());
        CHECK_FALSE(fixedEnd->isChecked());
        CHECK_FALSE(endTime->isEnabled());
        CHECK(endTime->value() == doctest::Approx(60.0));
        tension(60000, 50000, 0, Qt::NoModifier, -3);  // die rechte Kante des letzten Clips hinein
        CHECK(ch1()[1].endMs == 50000);
        CHECK(session->lengthMs() == 52000);  // jetzt endet der Clip in CH2 zuletzt
        CHECK(endTime->value() == doctest::Approx(52.0));
        fixedEnd->click();  // fest: an der heutigen Stelle
        CHECK(session->composition().lengthMs == 52000);
        CHECK(endTime->isEnabled());
        endTime->setValue(70.0);
        CHECK(session->lengthMs() == 70000);
        tension(50000, 40000, 0, Qt::NoModifier, -3);  // der Clip wird kuerzer — das feste Ende bleibt
        CHECK(ch1()[1].endMs == 40000);
        CHECK(session->lengthMs() == 70000);
        if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !image.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(image + QStringLiteral(".ende.png")));
        }
        fixedEnd->click();  // wieder folgen
        CHECK(session->composition().lengthMs == 0);
        CHECK(session->lengthMs() == 52000);
        CHECK_FALSE(endTime->isEnabled());
        for (int i = 0; i < 5; ++i) REQUIRE(bus->undo());  // folgen, kuerzer, 70 s, fest, Kante
        CHECK(ch1()[1].endMs == 60000);
        CHECK(session->lengthMs() == 60000);
        CHECK_FALSE(fixedEnd->isChecked());
        CHECK_FALSE(session->unsaved());

        // --- die Schleife der Komposition (S99): Loop overlap und Songs overlap themselves
        //     gehoeren zur Komposition, laufen ueber Undo, und die Zeitachse zeigt die Fenster
        {
            auto* overlap = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerLoopOverlap"));
            auto* songsOverlap = panel.findChild<QCheckBox*>(QStringLiteral("composerSongsTwice"));
            auto* axis = panel.findChild<Timeline*>();
            REQUIRE(overlap != nullptr);
            REQUIRE(songsOverlap != nullptr);
            REQUIRE(axis != nullptr);
            CHECK(overlap->isEnabled());  // Edit ist an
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
            CHECK_FALSE(visualsOverlap->isChecked());  // Vorgabe aus
            visualsOverlap->click();
            CHECK(session->composition().visualsOverlap);
            REQUIRE(bus->undo());
            CHECK_FALSE(session->composition().visualsOverlap);
            CHECK_FALSE(visualsOverlap->isChecked());
            // der Haken Limiter (G4b a, S127): in derselben Zeile, Vorgabe an, ein Undo-Schritt
            auto* limiter = panel.findChild<QCheckBox*>(QStringLiteral("composerLimiter"));
            REQUIRE(limiter != nullptr);
            CHECK(limiter->isEnabled());
            CHECK(limiter->isChecked());
            CHECK(limiter->isVisible());
            CHECK(limiter->parentWidget() == visualsOverlap->parentWidget());
            limiter->click();
            CHECK_FALSE(session->composition().limiter);
            CHECK(bus->undoDescription() == "Turn off limiter");
            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !image.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(panel.grab().save(image + QStringLiteral(".limiter.png")));
            }
            REQUIRE(bus->undo());
            CHECK(session->composition().limiter);
            CHECK(limiter->isChecked());
            // die Zeitachse hat die geaenderte Komposition, und sie kennt den Schalter Loop
            const bool loopBefore = session->loop();
            session->setLoop(true);
            QCoreApplication::processEvents();
            QThread::msleep(80);  // ein Takt des Panels
            QCoreApplication::processEvents();
            CHECK(axis->loop());
            CHECK(axis->secondPositionMs() == -1);  // die Uhr steht vorn: kein Ende, das hineinspielt
            // die Blende der ganzen Komposition: zwei Felder, ueber Undo, Keile im Lineal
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
            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !image.isEmpty())
            {
                // fuer das Bild die zweite Marke von Hand: so sieht das Fenster im Lauf aus
                axis->setPosition(4000);
                axis->setLoop(true, 51500);
                CHECK(panel.grab().save(image + QStringLiteral(".schleife.png")));
            }
            session->setLoop(loopBefore);
            // Undo nimmt alles zurueck, die Felder folgen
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
            // ohne Edit sind die Felder gesperrt
            edit->click();
            CHECK_FALSE(overlap->isEnabled());
            CHECK_FALSE(songsOverlap->isEnabled());
            edit->click();
            CHECK(overlap->isEnabled());
        }

        // --- die Pegelkurve der ganzen Komposition (S100, Entscheid Patrik F7 c): die Zeile
        //     MASTER unter dem Lineal — anklickbar wie ein Clip, mit Griffen, Stuecken an
        //     fester Zeit und dem Curve Editor; alles ueber Undo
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
                                       Qt::NoButton, Qt::LeftButton, Qt::AltModifier);  // Alt: ohne Einrasten
                    QCoreApplication::sendEvent(axis, &moved);
                }
                QMouseEvent los(QEvent::MouseButtonRelease, QPointF(b), QPointF(axis->mapToGlobal(b)),
                                Qt::LeftButton, Qt::NoButton, Qt::AltModifier);
                QCoreApplication::sendEvent(axis, &los);
            };
            auto* fadeIn = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerFadeIn"));
            REQUIRE(fadeIn != nullptr);
            REQUIRE_FALSE(session->composition().hasCurve());
            const int channelRowBefore = axis->yOfRow(0);
            CHECK(channelRowBefore > Timeline::kChannelsTop);  // die Kanaele beginnen unter der Zeile MASTER

            // ein Klick in die Zeile waehlt die Kurve — keinen Clip eines Kanals
            const QPoint center(axis->xOf(30000), axis->yOfRow(Timeline::rowOf(Timeline::kMaster)));  // MASTER, die oberste der drei
            dragPoint(center, center);
            CHECK(axis->isTotalSelected());
            REQUIRE(axis->selection() != nullptr);
            CHECK(axis->selection()->durationMs() == 60000);
            CHECK_FALSE(mixMode->isEnabled());
            CHECK_FALSE(axis->copy());  // sie ist kein Clip
            QKeyEvent deleteKey(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &deleteKey);  // Entf loescht nichts
            CHECK(session->lengthMs() == 60000);
            CHECK_FALSE(session->unsaved());
            CHECK(axis->fadeHandle(master, 0, true).x() >= 0);  // der Griff sitzt am Anfang, auch ohne Blende

            // das Feld Fade in: der Griff der Blende steht in der Zeile bei 6 s
            fadeIn->setValue(6.0);
            const QPoint grip = axis->fadeHandle(master, 0, true);
            REQUIRE(grip.x() >= 0);
            CHECK(std::abs(grip.x() - axis->xOf(6000)) <= 1);
            CHECK(grip.y() < Timeline::kChannelsTop);
            CHECK(grip.y() > Timeline::kRulerHeight);
            // am Griff ziehen: die Dauer folgt, das Feld auch
            dragPoint(grip, QPoint(axis->xOf(12000), grip.y()));
            CHECK(std::llabs(session->composition().fadeInMs - 12000) <= 400);
            CHECK(fadeIn->value() == doctest::Approx(session->composition().fadeInMs / 1000.0).epsilon(0.02));
            CHECK(axis->isTotalSelected());
            // die Form (der Weg des Rechtsklicks)
            axis->setFadeShape(master, 0, true, CurveShape::SCurve);
            CHECK(session->composition().fadeInShape.points.front().form == CurveShape::SCurve);

            // ein Stueck bei 30 s: es liegt an fester Zeit, der Curve Editor geht auf
            axis->addSegment(master, 0, 30000);
            REQUIRE(session->composition().totalSegments.size() == 1);
            CHECK(session->composition().totalSegments[0].centerMs == 30000);
            CHECK(session->composition().fadeAt(30000) == doctest::Approx(0.0));
            CurveWindow* curves = panel.curveWindow();
            REQUIRE(curves != nullptr);
            CHECK(curves->hasCurve());
            CHECK(curves->part() == Part{PartKind::Segment, 0});
            // an der Raute ziehen: es wandert
            const QPoint diamond = axis->segmentHandle(master, 0, 0, 0);
            REQUIRE(diamond.x() >= 0);
            CHECK(diamond.y() < Timeline::kChannelsTop);
            dragPoint(diamond, QPoint(axis->xOf(40000), diamond.y()));
            REQUIRE(session->composition().totalSegments.size() == 1);
            CHECK(std::llabs(session->composition().totalSegments[0].centerMs - 40000) <= 400);
            // der Curve Editor aendert die Kurve der Komposition, nicht die eines Clips
            REQUIRE(axis->selection() != nullptr);
            Clip fromEditor = *axis->selection();
            fromEditor.baseLevel = 0.5;
            Q_EMIT curves->clipChanged(fromEditor, QStringLiteral("Change base level"));
            CHECK(session->composition().baseLevel == doctest::Approx(0.5));
            CHECK(session->composition().totalSegments.size() == 1);
            CHECK(std::llabs(session->composition().totalSegments[0].centerMs - 40000) <= 400);
            CHECK(ch1()[1].baseLevel == doctest::Approx(1.0));
            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !image.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(panel.grab().save(image + QStringLiteral(".master.png")));
            }
            // das Stueck loeschen
            axis->removeSegment(master, 0, 0);
            CHECK(session->composition().totalSegments.empty());
            // Undo nimmt alles zurueck: sieben Schritte
            for (int i = 0; i < 7; ++i) REQUIRE(bus->undo());
            CHECK_FALSE(session->composition().hasCurve());
            CHECK(fadeIn->value() == doctest::Approx(0.0));
            CHECK_FALSE(session->unsaved());
            curves->close();

            // die rechte Kante der Zeile (Wunsch Patrik S100): bei Fixed end das Ende ziehen —
            // ohne Fixed end folgt das Ende dem letzten Clip, die Kante laesst sich nicht ziehen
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
            REQUIRE(bus->undo());  // das Ziehen
            CHECK(session->lengthMs() == 60000);
            REQUIRE(bus->undo());  // Fixed end
            CHECK(session->composition().lengthMs == 0);
            CHECK_FALSE(session->unsaved());

            // --- S101 (Entscheid Patrik AM1: a): unter MASTER die Zeilen VISUAL und AUDIO —
            //     dieselben Wege, je eine eigene Kurve
            CHECK(axis->yOfRow(Timeline::rowOf(Timeline::kMaster)) < axis->yOfRow(Timeline::rowOf(Timeline::kMasterVisual)));
            CHECK(axis->yOfRow(Timeline::rowOf(Timeline::kMasterVisual)) < axis->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)));
            CHECK(axis->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)) < Timeline::kChannelsTop);
            const QPoint audioCenter(axis->xOf(30000), axis->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)));
            dragPoint(audioCenter, audioCenter);
            CHECK(axis->isTotalSelected());
            CHECK(axis->selectedMasterKind() == MasterArt::Audio);
            REQUIRE(axis->selection() != nullptr);
            CHECK(axis->selection()->durationMs() == 60000);
            CHECK_FALSE(axis->copy());
            // ein Stueck im Audio-Master: der Ton faellt dort weg, das Bild nicht
            axis->addSegment(Timeline::kMasterAudio, 0, 30000);
            REQUIRE(session->composition().audioCurve.pieces.size() == 1);
            CHECK(session->composition().audioCurve.pieces[0].centerMs == 30000);
            CHECK(session->composition().audioLevelAt(30000) == doctest::Approx(0.0));
            CHECK(session->composition().visualLevelAt(30000) == doctest::Approx(1.0));
            CHECK(session->composition().totalSegments.empty());
            // der Griff der Einblendung im Visual-Master: ziehen macht eine Blende nur fuers Bild
            const QPoint imageCenter(axis->xOf(30000), axis->yOfRow(Timeline::rowOf(Timeline::kMasterVisual)));
            dragPoint(imageCenter, imageCenter);
            CHECK(axis->selectedMasterKind() == MasterArt::Image);
            const QPoint imageHandle = axis->fadeHandle(Timeline::kMasterVisual, 0, true);
            REQUIRE(imageHandle.x() >= 0);
            CHECK(imageHandle.y() > axis->yOfRow(Timeline::rowOf(Timeline::kMaster)));
            CHECK(imageHandle.y() < axis->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)));
            dragPoint(imageHandle, QPoint(axis->xOf(10000), imageHandle.y()));
            CHECK(std::llabs(session->composition().visualCurve.fadeInMs - 10000) <= 400);
            CHECK(session->composition().fadeInMs == 0);
            CHECK(session->composition().audioCurve.fadeInMs == 0);
            CHECK(fadeIn->value() == doctest::Approx(0.0));  // das Feld Fade in gehoert MASTER
            // das feste Ende laesst sich nur an MASTER ziehen
            fixed->click();
            const QPoint audioEdge(axis->xOf(session->lengthMs()) - 2, axis->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)) + 4);
            dragPoint(audioEdge, QPoint(axis->xOf(70000), audioEdge.y()));
            CHECK(session->lengthMs() == 60000);
            REQUIRE(bus->undo());  // Fixed end
            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !image.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(panel.grab().save(image + QStringLiteral(".master3.png")));
            }
            REQUIRE(bus->undo());  // die Blende im Bild
            REQUIRE(bus->undo());  // das Stueck im Ton
            CHECK_FALSE(session->composition().hasCurve(MasterArt::Image));
            CHECK_FALSE(session->composition().hasCurve(MasterArt::Audio));
            CHECK_FALSE(session->unsaved());

            // --- S101 (Entscheid Patrik KS1: a): die vierte Zeile, KARAOKE — und der Haken
            const int karaokeRow = Timeline::rowOf(Timeline::kMasterKaraoke);
            CHECK(karaokeRow == -1);  // die unterste der Master-Zeilen
            CHECK(Timeline::rowOf(Timeline::kMaster) == -Timeline::kMasterRows);
            CHECK(axis->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)) < axis->yOfRow(karaokeRow));
            CHECK(axis->yOfRow(karaokeRow) < Timeline::kChannelsTop);
            const QPoint karaokeCenter(axis->xOf(30000), axis->yOfRow(karaokeRow));
            dragPoint(karaokeCenter, karaokeCenter);
            CHECK(axis->selectedMasterKind() == MasterArt::Karaoke);
            axis->addSegment(Timeline::kMasterKaraoke, 0, 30000);
            REQUIRE(session->composition().karaokeCurve.pieces.size() == 1);
            CHECK(session->composition().karaokeLevelAt(30000) == doctest::Approx(0.0));
            CHECK(session->composition().karaokeLevelAt(10000) == doctest::Approx(1.0));
            CHECK(session->composition().visualLevelAt(30000) == doctest::Approx(1.0));
            CHECK(session->composition().audioLevelAt(30000) == doctest::Approx(1.0));
            REQUIRE(bus->undo());
            CHECK_FALSE(session->composition().hasCurve(MasterArt::Karaoke));
            // der Haken Karaoke schaltet die Ebene (der Weg des Panels Karaoke). Dass er
            // dessen Haken folgt, prueft der Fall „Karaoke im Composer" in test_PaletteUi.cpp —
            // hier gibt es keinen Ereignis-Bus.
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

        // --- Kanalfarben (S100, Entscheid Patrik K1 b): die geladene Datei hat ihre Farben
        //     bekommen, ohne als geaendert zu gelten; setzen und zuruecksetzen ueber Undo
        {
            REQUIRE_FALSE(session->unsaved());
            const std::int32_t previous = session->composition().channels[0].color;
            CHECK(previous == seriesColor(session->composition().channels[0].art, 0));
            axis->colorChannel(0, 0x20C040);
            CHECK(session->composition().channels[0].color == 0x20C040);
            CHECK(session->unsaved());
            axis->colorChannel(0, 0x20C040);  // dieselbe noch einmal: kein Schritt
            axis->colorChannel(0, -1);        // zurueck auf die Reihe
            CHECK(session->composition().channels[0].color == previous);
            REQUIRE(bus->undo());
            CHECK(session->composition().channels[0].color == 0x20C040);
            REQUIRE(bus->undo());
            CHECK(session->composition().channels[0].color == previous);
            CHECK_FALSE(session->unsaved());
        }

        // --- Kanaele verschieben (S100, Entscheid Patrik V1 a): per Aufruf (der Weg des
        //     Rechtsklicks) und durch Ziehen am Kanalnamen; die Auswahl folgt ihrem Kanal
        {
            const auto names = [&] {
                QStringList all;
                for (const Channel& k : session->composition().channels) all << k.name;
                return all;
            };
            axis->addChannel();  // damit es sicher zwei gibt
            const QStringList previous = names();
            const int last = static_cast<int>(previous.size()) - 1;
            REQUIRE(last >= 1);
            tension(10000, 10000, 0);  // ein Klick auf den ersten Clip von CH1
            REQUIRE(axis->selectedChannel() == 0);
            const int clipBefore = axis->selectedClip();
            REQUIRE(clipBefore >= 0);
            const QString fileBefore = axis->selection()->file;

            axis->shiftChannel(0, last);
            QStringList expected = previous;
            expected.move(0, last);
            CHECK(names() == expected);
            CHECK(axis->selectedChannel() == last);  // die Auswahl ist mitgegangen
            CHECK(axis->selectedClip() == clipBefore);
            REQUIRE(axis->selection() != nullptr);
            CHECK(axis->selection()->file == fileBefore);
            axis->shiftChannel(0, 0);    // derselbe Platz: kein Schritt
            axis->shiftChannel(0, 99);   // einen solchen Platz gibt es nicht
            CHECK(names() == expected);
            REQUIRE(bus->undo());
            CHECK(names() == previous);

            // am Namen ziehen: von der ersten auf die letzte Zeile
            tension(0, 0, 0, Qt::NoModifier, -50, last);
            CHECK(names() == expected);
            // und zurueck nach oben
            tension(0, 0, last, Qt::NoModifier, -50, 0);
            CHECK(names() == previous);
            // ein Klick auf den Namen ohne Bewegung verschiebt nichts
            tension(0, 0, 0, Qt::NoModifier, -50, 0);
            CHECK(names() == previous);
            for (int i = 0; i < 3; ++i) REQUIRE(bus->undo());  // zurueck, hin, der neue Kanal
            CHECK_FALSE(session->unsaved());

            // nach Art ordnen (Entscheid Patrik S1 a): ein Audio-Kanal nach oben gelegt,
            // dann „Visuals first" — die Auswahl folgt, die Bild-Kanaele bleiben untereinander
            axis->addAudioChannel();
            const int tone = static_cast<int>(session->composition().channels.size()) - 1;
            axis->shiftChannel(tone, 0);
            REQUIRE(session->composition().channels[0].art == ChannelKind::Audio);
            const QStringList mixed = names();
            tension(10000, 10000, 1);  // derselbe Clip, jetzt eine Zeile tiefer (der Klick auf den Namen hatte die Auswahl geloest)
            REQUIRE(axis->selectedChannel() == 1);
            axis->sortChannels(true);
            QStringList sorted = mixed;
            sorted.move(0, tone);
            CHECK(names() == sorted);
            CHECK(axis->selectedChannel() == 0);
            REQUIRE(axis->selection() != nullptr);
            CHECK(axis->selection()->file == fileBefore);
            axis->sortChannels(true);  // liegt schon so: kein Schritt
            REQUIRE(bus->undo());
            CHECK(names() == mixed);
            for (int i = 0; i < 2; ++i) REQUIRE(bus->undo());  // das Verschieben, der Audio-Kanal
            CHECK_FALSE(session->unsaved());
        }

        // --- eine andere Ladung: die alten Undo-Schritte tun nichts mehr
        REQUIRE(session->load(file));
        REQUIRE(bus->canUndo());
        (void)bus->undo();
        CHECK(ch1()[0].endMs == 27000);
        CHECK_FALSE(session->unsaved());

        // --- Edit aus: wieder gesperrt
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

        // eine Kettendatei mit Host Switcher wird erkannt, eine ohne nicht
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

        // --- neu: ein leerer Kanal, noch ohne Datei; die Achse zeigt 30 s
        session->fresh();
        CHECK(session->loaded());
        CHECK(session->file().isEmpty());
        CHECK_FALSE(session->unsaved());
        CHECK_FALSE(session->save());  // ohne Datei geht nur „Save As"
        REQUIRE(channels().size() == 1);
        CHECK(channels()[0].name == QStringLiteral("CH1"));
        CHECK(name->text() == QStringLiteral("untitled"));
        CHECK(saving->isEnabled());
        CHECK(Timeline::displayLength(session->composition()) == 30000);
        CHECK(axis->xOf(30000) == axis->width() - Timeline::kBorder);

        // --- ohne Edit faellt nichts hinein
        CHECK_FALSE(axis->dropFiles(QPoint(axis->xOf(5000), axis->yOfRow(0)), {red}));
        CHECK(channels()[0].clips.empty());

        // --- Edit an: ein Preset hineinziehen — 20 s lang, auf dem Raster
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
        // im Lineal faellt nichts
        CHECK_FALSE(axis->dropFiles(QPoint(axis->xOf(1000), 5), {blue}));

        // --- C4: Ein- und Ausblenden an den Griffen oben im Clip, Form per Auswahl, Bézier-Anfasser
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
                QMouseEvent los(QEvent::MouseButtonRelease, QPointF(b), QPointF(axis->mapToGlobal(b)),
                                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QCoreApplication::sendEvent(axis, &los);
            };
            const auto theClip = [&]() -> const VisualClip& { return channels()[0].clips[0]; };
            Fades b;
            REQUIRE(readFades(theClip(), b));
            CHECK(b.fadeInMs == 0);
            CHECK(b.fadeOutMs == 0);
            CHECK(axis->bezierHandle(0, 0, true, 0) == QPoint(-1, -1));  // keine Bézier-Blende

            // der Griff der Einblendung sitzt oben links; nach rechts gezogen: 3 s Einblendung
            const QPoint fadeIn = axis->fadeHandle(0, 0, true);
            REQUIRE(fadeIn.x() >= 0);
            dragMove(fadeIn, QPoint(axis->xOf(8000), fadeIn.y()));
            REQUIRE(readFades(theClip(), b));
            CHECK(b.fadeInMs == 3000);
            CHECK(b.fadeOutMs == 0);
            CHECK(theClip().levelAt(1500) == doctest::Approx(0.5));
            CHECK(theClip().startMs == 5000);  // der Clip selbst blieb, wo er war
            CHECK(theClip().endMs == 25000);
            CHECK(bus->undoDescription() == "Change fade");
            // der Griff der Ausblendung oben rechts; nach links gezogen: 5 s Ausblendung
            const QPoint out = axis->fadeHandle(0, 0, false);
            dragMove(out, QPoint(axis->xOf(20000), out.y()));
            REQUIRE(readFades(theClip(), b));
            CHECK(b.fadeInMs == 3000);
            CHECK(b.fadeOutMs == 5000);
            CHECK(theClip().levelAt(17500) == doctest::Approx(0.5));

            // die Form: Bézier — die Vorgabe ist eine weiche S-Kurve
            axis->setFadeShape(0, 0, true, CurveShape::Bezier);
            REQUIRE(readFades(theClip(), b));
            CHECK(b.fadeInShape == CurveShape::Bezier);
            CHECK(b.fadeOutShape == CurveShape::Linear);
            CHECK(theClip().levelAt(1500) == doctest::Approx(0.5).epsilon(0.02));
            CHECK(theClip().levelAt(600) < 0.15);
            CHECK(bus->undoDescription() == "Change fade shape");
            // der erste Anfasser nach oben links gezogen: die Kurve steigt sofort steil
            const QPoint a1 = axis->bezierHandle(0, 0, true, 0);
            REQUIRE(a1.x() >= 0);
            dragMove(a1, QPoint(axis->xOf(5000) + 1, axis->yOfRow(0) - Timeline::kRowHeight / 2 + 5));
            REQUIRE(readFades(theClip(), b));
            CHECK(b.fadeInBezier[0] < 0.1);
            CHECK(b.fadeInBezier[1] > 0.8);
            CHECK(theClip().levelAt(600) > 0.3);
            // eine Blende der Laenge null bekommt mit der Form zwei Sekunden
            axis->setFadeShape(0, 0, false, CurveShape::SCurve);
            REQUIRE(readFades(theClip(), b));
            CHECK(b.fadeOutMs == 5000);  // sie hatte schon eine Laenge: bleibt
            CHECK(b.fadeOutShape == CurveShape::SCurve);

            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !image.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(panel.grab().save(image + QStringLiteral(".blenden.png")));
            }
            // gespeichert und gelesen: Form und Anfasser bleiben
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

        // --- C4 Teil 2: der Curve Editor — Punkte, Presets, Dauer, Grundpegel, Stuecke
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
                QMouseEvent los(QEvent::MouseButtonRelease, QPointF(b), QPointF(w->mapToGlobal(b)),
                                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QCoreApplication::sendEvent(w, &los);
            };
            const auto doubleClick = [](QWidget* w, QPoint place) {
                QMouseEvent doubled(QEvent::MouseButtonDblClick, QPointF(place), QPointF(w->mapToGlobal(place)),
                                   Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(w, &doubled);
            };
            const auto theClip = [&]() -> const VisualClip& { return channels()[0].clips[0]; };
            CHECK(panel.curveWindow() == nullptr);  // das Fenster entsteht erst mit der ersten Kurve

            // Doppelklick in die Einblendung (1 s nach Clip-Anfang) oeffnet ihre Kurve
            doubleClick(axis, QPoint(axis->xOf(6000), axis->yOfRow(0) + 6));
            CurveWindow* ownerWindow = panel.curveWindow();
            REQUIRE(ownerWindow != nullptr);
            testwindow::placeWindow(*ownerWindow);
            CHECK(ownerWindow->isVisible());
            REQUIRE(ownerWindow->hasCurve());
            CHECK(ownerWindow->part() == Part{PartKind::In, -1});
            ShapeCanvas* area = ownerWindow->area();
            REQUIRE(wait([&] { return area->width() > 150 && area->height() > 100; }));
            REQUIRE(area->form().points.size() == 2);
            CHECK(area->form().points[0].form == CurveShape::Bezier);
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
            CHECK_FALSE(placement->isVisible());  // Lage und Flipped gibt es nur am Stueck

            // ein Punkt dazu: die Blende hat zwei Abschnitte — ueber Undo, das Fenster zeigt den Stand
            area->insertPoint(0.5, 0.9);
            REQUIRE(theClip().in.form.points.size() == 3);
            CHECK(theClip().in.form.points[1].y == doctest::Approx(0.9));
            CHECK(theClip().levelAt(1500) == doctest::Approx(0.9));
            CHECK(bus->undoDescription() == "Add curve point");
            CHECK(area->form().points.size() == 3);
            CHECK(area->selectedPoint() == 1);
            // die Laenge laesst sich auf der Zeitachse weiter ziehen, Anfasser gibt es dort keine mehr
            CHECK(axis->fadeHandle(0, 0, true).x() >= 0);
            CHECK(axis->bezierHandle(0, 0, true, 0) == QPoint(-1, -1));
            dragMove(axis, axis->fadeHandle(0, 0, true),
                 QPoint(axis->xOf(9000), axis->fadeHandle(0, 0, true).y()));
            CHECK(theClip().in.durationMs == 4000);
            CHECK(theClip().in.form.points.size() == 3);  // die Form blieb
            REQUIRE(bus->undo());
            CHECK(theClip().in.durationMs == 3000);

            // den Punkt mit der Maus ziehen: nach links unten
            dragMove(area, area->pointPlace(1), area->placeOf(0.25, 0.5));
            CHECK(theClip().in.form.points[1].x == doctest::Approx(0.25).epsilon(0.03));
            CHECK(theClip().in.form.points[1].y == doctest::Approx(0.5).epsilon(0.03));
            CHECK(bus->undoDescription() == "Move curve point");
            // die Enden einer Blende bleiben, wo sie sind
            dragMove(area, area->pointPlace(0), area->placeOf(0.2, 0.6));
            CHECK(theClip().in.form.points[0].y == doctest::Approx(0.0));
            CHECK(bus->undoDescription() == "Move curve point");
            // Doppelklick ins Leere setzt einen Punkt, Doppelklick auf ihn nimmt ihn weg
            doubleClick(area, area->placeOf(0.8, 0.2));
            REQUIRE(theClip().in.form.points.size() == 4);
            doubleClick(area, area->pointPlace(2));
            REQUIRE(theClip().in.form.points.size() == 3);
            CHECK(bus->undoDescription() == "Delete curve point");
            doubleClick(area, area->pointPlace(0));  // ein Ende bleibt
            CHECK(theClip().in.form.points.size() == 3);

            // Undo: Schritt fuer Schritt zurueck — das Fenster folgt
            REQUIRE(bus->undo());  // der Punkt bei 0.8 ist wieder da
            REQUIRE(bus->undo());  // ... und wieder weg
            REQUIRE(bus->undo());  // der gezogene Punkt liegt wieder bei 0.5 / 0.9
            CHECK(area->form().points[1].x == doctest::Approx(0.5));
            REQUIRE(bus->undo());
            CHECK(theClip().in.form.points.size() == 2);
            CHECK(area->form().points.size() == 2);

            // die Form eines Abschnitts
            area->setSectionShape(0, CurveShape::EaseIn);
            CHECK(theClip().in.form.points[0].form == CurveShape::EaseIn);
            CHECK(bus->undoDescription() == "Change curve shape");

            // Presets: speichern, die Liste zeigt es als das geltende; aendern — „custom"; laden; loeschen
            CHECK(presets->count() == 1);
            REQUIRE(ownerWindow->savePreset(QStringLiteral("Mein Anlauf")));
            REQUIRE(presets->count() == 2);
            CHECK(presets->currentText() == QStringLiteral("Mein Anlauf"));
            area->setSectionShape(0, CurveShape::Linear);
            CHECK(presets->currentIndex() == 0);
            REQUIRE(ownerWindow->loadPreset(QStringLiteral("mein anlauf")));
            CHECK(theClip().in.form.points[0].form == CurveShape::EaseIn);
            CHECK(theClip().in.durationMs == 3000);  // die Dauer gehoert nicht zum Preset
            CHECK(bus->undoDescription() == "Load curve preset");
            CHECK(presets->currentText() == QStringLiteral("Mein Anlauf"));
            CHECK_FALSE(ownerWindow->loadPreset(QStringLiteral("gibt es nicht")));
            // ein Stueck-Preset gilt nicht fuer eine Blende
            REQUIRE(formpresets::save(QStringLiteral("Tal"), dip()));
            CHECK_FALSE(ownerWindow->loadPreset(QStringLiteral("Tal")));
            REQUIRE(ownerWindow->deletePreset(QStringLiteral("Mein Anlauf")));
            CHECK(presets->count() == 1);

            // dieselben Presets stehen im Rechtsklick-Menue der Zeitachse (hier: die Wahl daraus)
            REQUIRE(formpresets::save(QStringLiteral("Steil"), simpleFade(CurveShape::Exponential)));
            axis->setFadePreset(0, 0, true, QStringLiteral("Steil"));
            CHECK(theClip().in.form.points[0].form == CurveShape::Exponential);
            CHECK(theClip().in.durationMs == 3000);                            // die Dauer bleibt
            CHECK(theClip().out.form.points[0].form == CurveShape::SCurve);  // die andere Seite auch
            CHECK(bus->undoDescription() == "Change fade shape");
            CHECK(presets->currentText() == QStringLiteral("Steil"));  // der Curve Editor zeigt es
            {
                const auto steps = bus->undoCount();
                axis->setFadePreset(0, 0, true, QStringLiteral("gibt es nicht"));
                axis->setFadePreset(0, 0, true, QStringLiteral("Tal"));  // ein Stueck-Preset
                CHECK(bus->undoCount() == steps);
            }
            REQUIRE(bus->undo());
            CHECK(theClip().in.form.points[0].form == CurveShape::EaseIn);

            // die Dauer; zusammen laenger als der Clip: beide Zahlen, die eingestellte bleibt
            duration->setValue(4.0);
            CHECK(theClip().in.durationMs == 4000);
            CHECK(bus->undoDescription() == "Change fade duration");
            CHECK(now->text().isEmpty());
            duration->setValue(18.0);  // 18 s + 5 s in einem Clip von 20 s
            CHECK(theClip().in.durationMs == 18000);
            CHECK(theClip().out.durationMs == 5000);
            CHECK(duration->value() == doctest::Approx(18.0));
            CHECK(now->text() == QStringLiteral("(now 15.65 s)"));
            // von Hand aendern: erst gilt der sichtbare Stand — die Ausblendung behaelt, was sie zeigt
            duration->setValue(2.0);
            CHECK(theClip().in.durationMs == 2000);
            CHECK(theClip().out.durationMs == 4348);
            CHECK(now->text().isEmpty());

            // der Grundpegel des Clips
            reason->setValue(50.0);
            CHECK(theClip().baseLevel == doctest::Approx(0.5));
            CHECK(theClip().levelAt(10000) == doctest::Approx(0.5));
            CHECK(theClip().levelAt(1000) == doctest::Approx(0.5 * curveValue(CurveShape::EaseIn, 0.5)));
            CHECK(bus->undoDescription() == "Change base level");

            // ein Stueck mitten im Clip: entsteht als Delle, das Fenster haengt daran
            axis->addSegment(0, 0, 10000);
            REQUIRE(theClip().pieces.size() == 1);
            CHECK(theClip().pieces[0].placement == doctest::Approx(0.5));
            CHECK(theClip().pieces[0].extentMs == kNewSegmentMs);
            CHECK(ownerWindow->part() == Part{PartKind::Segment, 0});
            CHECK(title->text() == QStringLiteral("Shape 1 — Rot"));
            CHECK(placement->isVisible());
            CHECK(placement->value() == doctest::Approx(10.0));
            CHECK(duration->value() == doctest::Approx(2.0));
            CHECK(theClip().levelAt(10000) == doctest::Approx(0.0));  // die Delle: vom Grundpegel auf null
            CHECK(presets->count() == 2);  // jetzt die Stueck-Presets: „Tal"
            CHECK(presets->currentText() == QStringLiteral("Tal"));
            // die Flaeche zeigt die Wirkung: die Delle haengt nach unten ...
            CHECK_FALSE(area->flipped());
            CHECK(area->pointPlace(1).y() > area->pointPlace(0).y());
            CHECK_FALSE(view->isVisible());
            flipped->click();  // der Buckel: vom Grundpegel auf voll
            // ... der Buckel steht nach oben — dieselbe Form, anders gezeigt
            CHECK(area->flipped());
            CHECK(area->pointPlace(1).y() < area->pointPlace(0).y());
            CHECK(view->isVisible());
            CHECK(presets->currentText() == QStringLiteral("Tal"));
            CHECK(theClip().pieces[0].flipped);
            CHECK(theClip().levelAt(10000) == doctest::Approx(1.0));
            CHECK(theClip().levelAt(9000) == doctest::Approx(0.5));  // am Rand ohne Sprung
            CHECK(bus->undoDescription() == "Flip shape");
            placement->setValue(5.0);
            CHECK(theClip().pieces[0].placement == doctest::Approx(0.25));
            CHECK(bus->undoDescription() == "Move shape");
            duration->setValue(4.0);
            CHECK(theClip().pieces[0].extentMs == 4000);
            CHECK(bus->undoDescription() == "Change shape width");
            // die Enden eines Stuecks duerfen in der Hoehe wandern, nicht zur Seite
            dragMove(area, area->pointPlace(0), area->placeOf(0.3, 0.5));
            CHECK(theClip().pieces[0].form.points[0].x == doctest::Approx(0.0));
            CHECK(theClip().pieces[0].form.points[0].y == doctest::Approx(0.5).epsilon(0.03));
            REQUIRE(bus->undo());

            // das Fenster folgt dem Teil, das man oeffnet
            axis->openCurve(0, 0, {PartKind::Off, -1});
            CHECK(ownerWindow->part() == Part{PartKind::Off, -1});
            CHECK(title->text() == QStringLiteral("Fade out — Rot"));
            CHECK(duration->value() == doctest::Approx(4.35));  // 4348 ms, das Feld zeigt zwei Stellen
            // eine Ausblendung ist rueckwaerts gezeigt: sie faellt von links oben nach rechts unten
            CHECK(area->backward());
            CHECK(view->isVisible());
            CHECK(area->pointPlace(0).x() > area->pointPlace(1).x());  // der Fuss der Blende liegt rechts
            CHECK(area->pointPlace(0).y() > area->pointPlace(1).y());
            // gezeichnet wird in dieser Ansicht: ein Punkt links unten — nach einem Viertel
            // der Ausblendung ist der Pegel schon tief
            const QRect whole = area->rect();
            doubleClick(area, QPoint(whole.left() + whole.width() / 4, whole.top() + whole.height() * 3 / 4));
            REQUIRE(theClip().out.form.points.size() == 3);
            CHECK(theClip().out.form.points[1].x > 0.6);  // in der Form liegt er hinten
            CHECK(theClip().out.form.points[1].y < 0.4);
            {
                const Area out = theClip().distribution().out;
                const double level = theClip().levelAt(out.fromMs + out.extentMs() / 4);
                CHECK(level < 0.5 * 0.45);  // Grundpegel 0.5; linear waeren es 0.5 * 0.75
            }
            REQUIRE(bus->undo());
            CHECK(theClip().out.form.points.size() == 2);
            doubleClick(axis, QPoint(axis->xOf(5000 + 5000), axis->yOfRow(0) + 6));
            CHECK(ownerWindow->part() == Part{PartKind::Segment, 0});

            // die Griffe des Stuecks oben im Clip: die Raute verschiebt, die Striche aendern die Weite
            const QPoint diamond = axis->segmentHandle(0, 0, 0, 0);
            REQUIRE(diamond.x() >= 0);
            CHECK(std::abs(diamond.x() - axis->xOf(5000 + 5000)) <= 1);
            dragMove(axis, diamond, QPoint(axis->xOf(5000 + 10000), diamond.y()));
            CHECK(theClip().pieces[0].placement == doctest::Approx(0.5));
            CHECK(theClip().pieces[0].extentMs == 4000);
            CHECK(bus->undoDescription() == "Move shape");
            CHECK(placement->value() == doctest::Approx(10.0));  // der Curve Editor zeigt die neue Lage
            // gegen die Ausblendung gezogen: das Stueck haelt an ihr an, gestaucht wird nichts
            dragMove(axis, axis->segmentHandle(0, 0, 0, 0), QPoint(axis->xOf(5000 + 19000), diamond.y()));
            CHECK(rangeOf(theClip(), {PartKind::Segment, 0}).toMs == theClip().distribution().out.fromMs);
            CHECK(theClip().pieces[0].extentMs == 4000);
            CHECK_FALSE(theClip().distribution().out.compressed);
            REQUIRE(bus->undo());
            // die rechte Kante nach innen: 2 s breit, die Mitte bleibt
            const QPoint right = axis->segmentHandle(0, 0, 0, 1);
            REQUIRE(right.x() >= 0);
            dragMove(axis, right, QPoint(axis->xOf(5000 + 11000), right.y()));
            CHECK(theClip().pieces[0].extentMs == 2000);
            CHECK(theClip().pieces[0].placement == doctest::Approx(0.5));
            CHECK(bus->undoDescription() == "Change shape width");
            CHECK(duration->value() == doctest::Approx(2.0));
            // die linke Kante nach aussen: wieder 4 s
            dragMove(axis, axis->segmentHandle(0, 0, 0, -1), QPoint(axis->xOf(5000 + 8000), right.y()));
            CHECK(theClip().pieces[0].extentMs == 4000);
            CHECK(axis->segmentHandle(0, 0, 7, 0) == QPoint(-1, -1));  // das Stueck gibt es nicht

            // ein Stueck-Preset aus dem Rechtsklick-Menue: nur die Form wechselt
            {
                LevelShape pointed = dip();
                pointed.points[0].form = CurveShape::Linear;
                pointed.points[1].form = CurveShape::Linear;
                REQUIRE(formpresets::save(QStringLiteral("Spitz"), pointed));
                axis->setSegmentPreset(0, 0, 0, QStringLiteral("Spitz"));
                CHECK(same(theClip().pieces[0].form, pointed));
                CHECK(theClip().pieces[0].flipped);  // Flipped, Lage und Weite bleiben
                CHECK(theClip().pieces[0].extentMs == 4000);
                CHECK(bus->undoDescription() == "Change shape curve");
                CHECK(presets->currentText() == QStringLiteral("Spitz"));
                const auto steps = bus->undoCount();
                axis->setSegmentPreset(0, 0, 0, QStringLiteral("Steil"));  // ein Blenden-Preset
                axis->setSegmentPreset(0, 0, 4, QStringLiteral("Spitz"));  // kein solches Stueck
                CHECK(bus->undoCount() == steps);
                REQUIRE(bus->undo());
                CHECK(same(theClip().pieces[0].form, dip()));
            }

            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !image.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(ownerWindow->grab().save(image + QStringLiteral(".kurve.png")));
                CHECK(panel.grab().save(image + QStringLiteral(".stueck.png")));
            }

            // ohne Edit: ansehen ja, aendern nein
            edit->click();
            REQUIRE_FALSE(axis->edit());
            CHECK(ownerWindow->hasCurve());
            CHECK_FALSE(area->editable());
            const auto steps = bus->undoCount();
            area->insertPoint(0.3, 0.3);
            CHECK(theClip().pieces[0].form.points.size() == 3);
            CHECK(bus->undoCount() == steps);
            edit->click();
            REQUIRE(axis->edit());
            CHECK(area->editable());

            // das Stueck weg: das Fenster hat nichts mehr zu zeigen
            axis->removeSegment(0, 0, 0);
            CHECK(theClip().pieces.empty());
            CHECK(bus->undoDescription() == "Delete shape");
            CHECK_FALSE(ownerWindow->hasCurve());
            CHECK(title->text() == QStringLiteral("No curve selected"));
            // eine Blende, die es nicht gibt, entsteht beim Oeffnen
            Composition without = session->composition();
            without.channels[0].clips[0].out = {};
            session->applyComposition(without);
            axis->openCurve(0, 0, {PartKind::Off, -1});
            CHECK(theClip().out.durationMs == 2000);
            CHECK(bus->undoDescription() == "Add fade");
            CHECK(ownerWindow->hasCurve());
            // ebenso bei der Wahl eines Presets: zwei Sekunden, mit seiner Form
            without = session->composition();
            without.channels[0].clips[0].in = {};
            session->applyComposition(without);
            axis->setFadePreset(0, 0, true, QStringLiteral("Steil"));
            CHECK(theClip().in.durationMs == 2000);
            CHECK(theClip().in.form.points[0].form == CurveShape::Exponential);
        }

        // --- in eine Luecke: der neue Clip reicht nur bis zum naechsten
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(0), axis->yOfRow(0)), {blue}));
        REQUIRE(channels()[0].clips.size() == 2);
        CHECK(channels()[0].clips[0].file == blue);
        CHECK(channels()[0].clips[0].startMs == 0);
        CHECK(channels()[0].clips[0].endMs == 5000);
        // auf einen Clip: er landet in der naechsten Luecke — hier dahinter
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(15000), axis->yOfRow(0)), {blue}));
        REQUIRE(channels()[0].clips.size() == 3);
        CHECK(channels()[0].clips[2].startMs == 25000);
        CHECK(channels()[0].clips[2].endMs == 45000);
        REQUIRE(bus->undo());
        REQUIRE(bus->undo());
        REQUIRE(channels()[0].clips.size() == 1);

        // --- unter der letzten Zeile: ein neuer Kanal entsteht; zwei Dateien liegen hintereinander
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

        // --- der echte Weg: ein Drop mit Datei-URLs, wie ihn der Effect Browser liefert
        {
            QMimeData data;
            data.setUrls({QUrl::fromLocalFile(blue)});
            const QPointF place(axis->xOf(26000), axis->yOfRow(0));
            QDragEnterEvent intoSegment(place.toPoint(), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &intoSegment);
            CHECK(intoSegment.isAccepted());
            QDropEvent fall(place, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &fall);
            CHECK(fall.isAccepted());
            REQUIRE(channels()[0].clips.size() == 2);
            CHECK(channels()[0].clips[1].file == blue);
            CHECK(channels()[0].clips[1].startMs == 26000);
            // was kein Preset ist, wird nicht angenommen
            QMimeData foreign;
            foreign.setUrls({QUrl::fromLocalFile(dir.filePath(QStringLiteral("lied.mp3")))});
            QDragEnterEvent rejected(place.toPoint(), Qt::CopyAction, &foreign, Qt::LeftButton, Qt::NoModifier);
            rejected.ignore();
            QCoreApplication::sendEvent(axis, &rejected);
            CHECK_FALSE(rejected.isAccepted());
        }

        // --- Kanaele: anlegen, umbenennen, ausschalten, loeschen — alles ueber Undo
        axis->addChannel();
        REQUIRE(channels().size() == 3);
        CHECK(channels()[2].name == QStringLiteral("CH3"));
        axis->renameChannel(2, QStringLiteral("  Sterne "));
        CHECK(channels()[2].name == QStringLiteral("Sterne"));
        axis->renameChannel(2, QStringLiteral("   "));  // leer gilt nicht
        CHECK(channels()[2].name == QStringLiteral("Sterne"));
        axis->setChannelOn(1, false);
        CHECK_FALSE(channels()[1].an);
        CHECK(bus->undoDescription() == "Disable channel");
        axis->removeChannel(1);
        REQUIRE(channels().size() == 2);
        CHECK(channels()[1].name == QStringLiteral("Sterne"));
        CHECK(axis->channelAt(axis->yOfRow(1)) == 1);
        CHECK(axis->channelAt(axis->yOfRow(2)) == -1);
        CHECK(axis->channelAt(5) == -1);
        REQUIRE(bus->undo());  // der Kanal samt seinen Clips ist wieder da
        REQUIRE(channels().size() == 3);
        CHECK(channels()[1].clips.size() == 2);
        // ein neuer Kanal bekommt die kleinste freie Nummer
        axis->removeChannel(0);
        axis->addChannel();
        CHECK(channels().back().name == QStringLiteral("CH1"));

        // --- gespeichert unter einem Namen: die Datei laesst sich wieder laden
        const QString target = dir.filePath(QStringLiteral("neu.lvcomp"));
        REQUIRE(session->saveTo(target));
        CHECK(name->text() == QStringLiteral("neu.lvcomp"));
        CHECK_FALSE(saving->isEnabled());
        Composition loaded;
        REQUIRE(loadComposition(target, loaded));
        CHECK(loaded.channels.size() == 3);
        CHECK(loaded.channels[0].clips.size() == 2);  // der fruehere CH2

        // --- schliessen: das Panel ist leer, Edit geht aus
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
        tone.art = ChannelKind::Audio;
        tone.clips = {clip(one, 0, 30000), clip(two, 32000, 60000)};
        tone.clips[0].quellMs = 30000;
        tone.clips[1].quellMs = 28000;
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
        panel.resize(900, 420);  // hoch genug, dass die Clips unter den Master-Zeilen im Bild sind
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
            QMouseEvent los(QEvent::MouseButtonRelease, QPointF(a), QPointF(axis->mapToGlobal(a)),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &los);
        };
        const auto gainOf = [&](int c) { return session->composition().channels[1].clips[static_cast<std::size_t>(c)].gainDb; };

        // --- ohne Edit: der Ton-Clip zeigt sein Gain, gesperrt; Blend ist fort
        click(10000, 1);
        REQUIRE(axis->selectedChannel() == 1);
        REQUIRE(axis->selectedClip() == 0);
        CHECK(gain->isVisible());
        CHECK_FALSE(mixMode->isVisible());
        CHECK_FALSE(gain->isEnabled());
        CHECK(gain->value() == doctest::Approx(6.0));
        gain->setValue(9.0);  // gesperrt: aendert nichts an der Komposition
        CHECK(gainOf(0) == doctest::Approx(6.0));

        // --- ein Bild-Clip: Blend wie bisher, kein Gain
        click(10000, 0);
        CHECK(mixMode->isVisible());
        CHECK_FALSE(gain->isVisible());

        // --- mit Edit: das Feld stellt das Gain, ein Undo-Schritt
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
        gain->setValue(40.0);  // das Feld haelt die Grenzen
        CHECK(gainOf(1) == doctest::Approx(kGainMaxDb));
        gain->setValue(-6.5);
        CHECK(gainOf(1) == doctest::Approx(-6.5));

        if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_GAIN_BILD"); !image.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(image));
        }

        // --- Reset gain (Rechtsklick): auf 0 dB, ein Undo-Schritt; ohne Gain tut es nichts
        axis->resetGain(1, 0);
        CHECK(gainOf(0) == 0.0);
        CHECK(bus->undoDescription() == "Reset gain");
        const int steps = static_cast<int>(bus->undoCount());
        axis->resetGain(1, 0);
        CHECK(static_cast<int>(bus->undoCount()) == steps);
        axis->resetGain(0, 0);  // ein Bild-Clip hat kein Gain
        CHECK(static_cast<int>(bus->undoCount()) == steps);
        bus->undo();
        CHECK(gainOf(0) == doctest::Approx(6.0));
        // ohne Edit tut Reset nichts
        edit->click();
        REQUIRE_FALSE(axis->edit());
        axis->resetGain(1, 0);
        CHECK(gainOf(0) == doctest::Approx(6.0));

        // --- S126 D1 c: Ctrl+E schaltet den angeklickten Clip aus und an — nur mit Edit
        const auto ctrlE = [&] {
            QKeyEvent pressure(QEvent::KeyPress, Qt::Key_E, Qt::ControlModifier);
            QCoreApplication::sendEvent(axis, &pressure);
        };
        const auto clipAn = [&](int channel, int c) {
            return session->composition().channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(c)].an;
        };
        click(10000, 1);
        ctrlE();  // ohne Edit: nichts
        CHECK(clipAn(1, 0));
        edit->click();
        REQUIRE(axis->edit());
        click(10000, 1);
        ctrlE();
        CHECK_FALSE(clipAn(1, 0));
        CHECK(bus->undoDescription() == "Disable clip");
        click(10000, 0);  // ein Bild-Clip ebenso, ueber den Weg des Menues
        axis->toggleClip(0, 0, false);
        CHECK_FALSE(clipAn(0, 0));
        if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_GAIN_BILD"); !image.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(image + QStringLiteral(".off.png")));
        }
        bus->undo();
        CHECK(clipAn(0, 0));
        click(10000, 1);
        ctrlE();
        CHECK(clipAn(1, 0));
        CHECK(bus->undoDescription() == "Enable clip");
        // gespeichert und wieder geladen bleibt er aus
        axis->toggleClip(1, 1, false);
        REQUIRE(session->save());
        REQUIRE(session->load(file));
        CHECK_FALSE(clipAn(1, 1));
        CHECK(clipAn(1, 0));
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
        // zwei „Songs": leere Dateien genuegen, Laenge und Wellenform kommen aus der Engine aus Pappe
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
            QMouseEvent los(QEvent::MouseButtonRelease, QPointF(b), QPointF(axis->mapToGlobal(b)),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &los);
        };

        session->fresh();
        edit->click();
        REQUIRE(axis->edit());

        // --- ein Audio-Kanal: heisst A1, ueber Undo
        axis->addAudioChannel();
        REQUIRE(channels().size() == 2);
        CHECK(channels()[1].art == ChannelKind::Audio);
        CHECK(channels()[1].name == QStringLiteral("A1"));
        CHECK(bus->undoDescription() == "Add audio channel");

        // --- ein Song in den Audio-Kanal: so lang, wie er ist
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(2000), axis->yOfRow(1)), {one}));
        REQUIRE(channels()[1].clips.size() == 1);
        CHECK(channels()[1].clips[0].file == one);
        CHECK(channels()[1].clips[0].startMs == 2000);
        CHECK(channels()[1].clips[0].endMs == 22000);
        CHECK(channels()[1].clips[0].quellMs == 20000);
        CHECK(channels()[1].clips[0].onsetMs == 0);
        CHECK(bus->undoDescription() == "Add song");
        CHECK(session->lengthMs() == 22000);  // das Ende folgt auch dem Ton
        // die Clip-Zeile nennt am Ton den Einsatz, und Blend ist nicht zu waehlen
        CHECK(clipRow->text().startsWith(QStringLiteral("A1 · Eins.mp3 · 0:02.0 – 0:22.0 · from 0:00.0")));
        CHECK_FALSE(mixMode->isEnabled());

        // --- was nicht passt, faellt nicht: ein Preset in den Audio-Kanal, ein Song in den Visual-Kanal
        CHECK_FALSE(axis->dropFiles(QPoint(axis->xOf(25000), axis->yOfRow(1)), {red}));
        CHECK_FALSE(axis->dropFiles(QPoint(axis->xOf(1000), axis->yOfRow(0)), {two}));
        CHECK(channels()[0].clips.empty());
        CHECK(channels()[1].clips.size() == 1);
        // aus einer gemischten Auswahl nimmt jede Zeile das Ihre
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(0), axis->yOfRow(0)), {two, red}));
        REQUIRE(channels()[0].clips.size() == 1);
        CHECK(channels()[0].clips[0].file == red);
        CHECK(mixMode->isEnabled());  // der angeklickte Clip ist jetzt ein Bild-Clip

        // --- unter der letzten Zeile: ein neuer Kanal der Art der Datei
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(3000), axis->yOfRow(2)), {two}));
        REQUIRE(channels().size() == 3);
        CHECK(channels()[2].art == ChannelKind::Audio);
        CHECK(channels()[2].name == QStringLiteral("A2"));
        CHECK(channels()[2].clips[0].endMs == 3000 + 8000);
        REQUIRE(bus->undo());
        REQUIRE(channels().size() == 2);

        // --- der echte Weg: ein Drop mit Datei-URLs, wie Audio Browser und Playlist ihn liefern
        {
            QMimeData data;
            data.setUrls({QUrl::fromLocalFile(two)});
            const QPointF place(axis->xOf(24000), axis->yOfRow(1));
            QDragEnterEvent intoSegment(place.toPoint(), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &intoSegment);
            CHECK(intoSegment.isAccepted());
            QDropEvent fall(place, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &fall);
            CHECK(fall.isAccepted());
            REQUIRE(channels()[1].clips.size() == 2);
            CHECK(channels()[1].clips[1].file == two);
            CHECK(channels()[1].clips[1].startMs == 24000);
            CHECK(channels()[1].clips[1].endMs == 32000);
        }

        // --- die Wellenform: die Huellkurve jedes Songs kommt im Hintergrund
        REQUIRE(wait([&] { return axis->hasEnvelope(one) && axis->hasEnvelope(two); }));

        // --- die Kanten des Ton-Clips: links aendert den Einsatz, rechts schneidet ab — nie ueber den Song hinaus
        const auto song = [&]() -> const Clip& { return channels()[1].clips[0]; };
        const int y = axis->yOfRow(1) + 6;
        dragMove(QPoint(axis->xOf(2000) + 2, y), QPoint(axis->xOf(5000), y));
        CHECK(song().startMs == 5000);
        CHECK(song().onsetMs == 3000);
        CHECK(song().endMs == 22000);
        CHECK(bus->undoDescription() == "Resize clip");
        CHECK(clipRow->text().contains(QStringLiteral("from 0:03.0 in the song")));
        dragMove(QPoint(axis->xOf(5000) + 2, y), QPoint(axis->xOf(0), y));  // weiter, als der Song reicht
        CHECK(song().startMs == 2000);
        CHECK(song().onsetMs == 0);
        dragMove(QPoint(axis->xOf(22000) - 2, y), QPoint(axis->xOf(15000), y));
        CHECK(song().endMs == 15000);
        dragMove(QPoint(axis->xOf(15000) - 2, y), QPoint(axis->xOf(23500), y));  // der zweite Song liegt erst bei 24 s
        CHECK(song().endMs == 22000);  // laenger als der Song geht nicht

        // --- Ein- und Ausblenden wie am Bild — der Pegel ist die Lautstaerke
        const QPoint fadeIn = axis->fadeHandle(1, 0, true);
        REQUIRE(fadeIn.x() >= 0);
        dragMove(fadeIn, QPoint(axis->xOf(6000), fadeIn.y()));
        CHECK(song().in.durationMs == 4000);
        CHECK(song().levelAt(2000) == doctest::Approx(0.5));
        axis->openCurve(1, 0, {PartKind::In, -1});  // der Curve Editor haengt auch an einem Ton-Clip
        REQUIRE(panel.curveWindow() != nullptr);
        testwindow::placeWindow(*panel.curveWindow());
        CHECK(panel.curveWindow()->hasCurve());

        if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !image.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(image + QStringLiteral(".ton.png")));
        }

        // --- gespeichert und gelesen: der Ton-Clip kommt ganz zurueck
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
        // ohne Edit faellt nichts — also auch kein Schatten
        CHECK(axis->dropShadows(place(0, 5000), {red}).empty());
        edit->click();
        REQUIRE(axis->edit());
        axis->addAudioChannel();  // Kanal 1: A1
        axis->addChannel();       // Kanal 2: CH2
        REQUIRE(channels().size() == 3);

        // --- der Schatten: wo ein hineingezogenes Preset landen wuerde, mit seinem Anfang
        CHECK(Session::newClipMs() == 20000);  // die Vorgabelaenge
        auto shadow = axis->dropShadows(place(0, 5000), {red});
        REQUIRE(shadow.size() == 1);
        CHECK(shadow[0].channel == 0);
        CHECK(shadow[0].startMs == 5000);
        CHECK(shadow[0].endMs == 25000);
        // in einer Zeile der anderen Art faellt nichts: kein Schatten
        CHECK(axis->dropShadows(place(1, 5000), {red}).empty());
        CHECK(axis->dropShadows(place(0, 5000), {one}).empty());
        // ein Song in A1: so lang, wie er ist
        shadow = axis->dropShadows(place(1, 3000), {one});
        REQUIRE(shadow.size() == 1);
        CHECK(shadow[0].channel == 1);
        CHECK(shadow[0].startMs == 3000);
        CHECK(shadow[0].endMs == 23000);
        // unter der letzten Zeile: ein neuer Kanal
        shadow = axis->dropShadows(place(3, 2000), {red});
        REQUIRE(shadow.size() == 1);
        CHECK(shadow[0].channel == 3);
        // der Schatten aendert nichts ...
        CHECK(channels().size() == 3);
        CHECK(channels()[0].clips.empty());
        // ... und das Fallenlassen landet genau dort
        REQUIRE(axis->dropFiles(place(0, 5000), {red}));
        REQUIRE(channels()[0].clips.size() == 1);
        CHECK(channels()[0].clips[0].startMs == 5000);
        CHECK(channels()[0].clips[0].endMs == 25000);
        // auf einem Clip: der Schatten zeigt die naechste Luecke
        shadow = axis->dropShadows(place(0, 10000), {red});
        REQUIRE(shadow.size() == 1);
        CHECK(shadow[0].startMs == 25000);

        // --- die Vorgabelaenge neuer Bild-Clips ist einstellbar
        Session::setNewClipSeconds(8);
        shadow = axis->dropShadows(place(0, 40000), {red});
        REQUIRE(shadow.size() == 1);
        CHECK(shadow[0].endMs - shadow[0].startMs == 8000);
        REQUIRE(axis->dropFiles(place(0, 40000), {red}));
        CHECK(channels()[0].clips[1].durationMs() == 8000);
        Session::setNewClipSeconds(5000);  // Unsinn wird geklemmt
        CHECK(Session::newClipMs() == 600000);
        Session::setNewClipSeconds(20);

        // --- die Einfuegemarke: ein Klick auf eine freie Stelle einer Zeile
        CHECK(axis->markerChannel() == -1);
        click(*axis, place(2, 12000));
        CHECK(axis->markerChannel() == 2);
        CHECK(axis->markerMs() == 12000);
        CHECK(axis->selection() == nullptr);
        CHECK(clipRow->text().contains(QStringLiteral("Insert mark")));
        CHECK(clipRow->text().contains(QStringLiteral("CH2")));
        // die Abspielmarke bleibt dabei, wo sie ist
        CHECK(session->positionMs() == 0);
        // ein Klick auf einen Clip waehlt ihn — die Marke bleibt
        click(*axis, place(0, 10000));
        REQUIRE(axis->selection() != nullptr);
        CHECK(axis->markerChannel() == 2);

        // --- kopieren und einfuegen: an die Marke, mit dem Anfang — und mit allem, was der Clip traegt
        axis->setFadeShape(0, 0, true, CurveShape::Linear);  // eine Einblendung von zwei Sekunden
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
        CHECK(channels()[0].clips.size() == 2);  // das Original bleibt
        // der eingefuegte ist angeklickt, die Marke steht hinter ihm: noch einmal Einfuegen haengt an
        CHECK(axis->selectedChannel() == 2);
        CHECK(axis->markerMs() == 32000);
        REQUIRE(axis->paste());
        REQUIRE(channels()[2].clips.size() == 2);
        CHECK(channels()[2].clips[1].startMs == 32000);
        // ueber Undo
        REQUIRE(bus->undo());
        CHECK(channels()[2].clips.size() == 1);
        REQUIRE(bus->redo());
        CHECK(channels()[2].clips.size() == 2);

        // --- mit den Tasten: Ctrl+X schneidet aus, Ctrl+V fuegt an der Marke ein
        click(*axis, place(2, 15000));
        REQUIRE(axis->selection() != nullptr);
        pianoKey(Qt::Key_X);
        CHECK(channels()[2].clips.size() == 1);
        click(*axis, place(2, 60000));  // die Marke an eine neue Stelle
        CHECK(axis->markerMs() == 60000);
        pianoKey(Qt::Key_V);
        REQUIRE(channels()[2].clips.size() == 2);
        CHECK(channels()[2].clips[1].startMs == 60000);
        CHECK(channels()[2].clips[1].durationMs() == 20000);
        // Ctrl+C kopiert den angeklickten (den eben eingefuegten)
        Timeline::clearStore();
        pianoKey(Qt::Key_C);
        CHECK(Timeline::isStoreFull());

        // --- ein Bild-Clip geht nicht in einen Audio-Kanal
        click(*axis, place(1, 1000));
        CHECK(axis->markerChannel() == 1);
        CHECK_FALSE(axis->paste());
        CHECK(channels()[1].clips.empty());

        // --- ein Song: ohne Marke landet die Kopie hinter dem angeklickten Clip, in dessen Kanal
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
        CHECK(channels()[1].clips[1].quellMs == 20000);
        // und ein Song geht nicht in einen Bild-Kanal
        click(*axis, place(0, 100000));
        CHECK(axis->markerChannel() == 0);
        CHECK_FALSE(axis->paste());

        // --- ohne Edit: keine Marke, kein Einfuegen, kein Ausschneiden — Kopieren schon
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

    // S102, Entscheid Patrik ZO4: a — die Zeitachse fuehrt ihr Rollen selbst.
    // Ohne Fassade: die Achse in ihrem Rahmen, acht Kanaele in einem Fenster,
    // in das sie nicht passen.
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

        // Lineal, vier Master-Zeilen, acht Kanaele, vier Pixel Luft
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
            CHECK(axis->channelAt(Timeline::kRulerHeight + 2) == -1);  // eine Master-Zeile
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

            // ein Klick ins Lineal springt weiter — auch wenn darunter Zeilen liegen
            click(*axis, QPoint(xCenter, 10));
            CHECK(jumps == 1);
            CHECK(axis->selectedChannel() == -1);
            CHECK(axis->channelAt(10) == -1);

            // CH1 liegt jetzt ganz unter dem Lineal: gleich darunter ist CH3 zu sehen
            axis->setRollY(150);
            CHECK(axis->yOfRow(0) < Timeline::kRulerHeight);
            CHECK(axis->channelAt(Timeline::kRulerHeight + 6) == 2);

            // ein Klick auf den Clip einer gerollten Zeile trifft ihn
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
            // MASTER selbst liegt unter dem Lineal und ist dort nicht zu treffen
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
            const auto rad = [&](int grid, Qt::KeyboardModifiers keys) {
                const QPointF place(xCenter, 100);
                QWheelEvent event(place, axis->mapToGlobal(place), QPoint(), QPoint(0, grid), Qt::NoButton,
                                     keys, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(axis, &event);
            };
            rad(-120, Qt::NoModifier);
            CHECK(axis->rollY() == 60);
            CHECK(beam->value() == 60);
            rad(120, Qt::NoModifier);
            CHECK(axis->rollY() == 0);
            // mit Ctrl rollt es nicht (das wird der Zeit-Zoom)
            rad(-120, Qt::ControlModifier);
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

    // S102, Entscheide Patrik ZO1: a (Ctrl+Rad zoomt die Zeit, Shift+Rad rollt
    // waagrecht), ZO5: a (um den Mauszeiger), ZO9: a (eine geladene Komposition
    // beginnt ganz).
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

        const std::int64_t length = Timeline::displayLength(k);  // 30 s: die Laenge und Luft dahinter
        const int totalWidth = axis->width() - Timeline::kHeaderWidth - Timeline::kBorder;
        const double whole = static_cast<double>(length) / totalWidth;
        const auto rad = [&](int grid, Qt::KeyboardModifiers keys, int x, bool transverse = false) {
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
            CHECK(axis->msJePixel() == doctest::Approx(whole));
            CHECK(axis->rollXMax() == 0);
            CHECK_FALSE(beam->isVisible());
            for (const std::int64_t ms : {std::int64_t{0}, std::int64_t{5000}, std::int64_t{12000}, length})
                CHECK(axis->xOf(ms) ==
                      Timeline::kHeaderWidth +
                          static_cast<int>(static_cast<double>(ms) / static_cast<double>(length) * totalWidth + 0.5));
            // weiter heraus geht es nicht
            rad(-120, Qt::ControlModifier, axis->xOf(5000));
            CHECK(axis->showsWholeTime());
        }

        SUBCASE("Ctrl+wheel zooms around the cursor: the time below it stays in place")
        {
            const int x = axis->xOf(8000);
            rad(120, Qt::ControlModifier, x);
            CHECK_FALSE(axis->showsWholeTime());
            CHECK(axis->msJePixel() == doctest::Approx(whole / Timeline::kZoomStep));
            CHECK(std::abs(axis->xOf(8000) - x) <= 1);
            for (int i = 0; i < 8; ++i) rad(120, Qt::ControlModifier, x);
            CHECK(axis->msJePixel() == doctest::Approx(whole / std::pow(Timeline::kZoomStep, 9)));
            CHECK(std::abs(axis->xOf(8000) - x) <= 1);
            CHECK(std::abs(axis->positionOf(x) - 8000) <= static_cast<std::int64_t>(axis->msJePixel()) + 1);
            // der Balken erscheint und haelt Gleichstand
            CHECK(axis->rollXMax() > 0);
            REQUIRE(wait([&] { return beam->isVisible(); }));
            CHECK(beam->maximum() == axis->rollXMax());
            CHECK(beam->value() == axis->rollX());
            // wieder heraus, bis alles hineinpasst: dann ist sie wieder „ganz"
            for (int i = 0; i < 12; ++i) rad(-120, Qt::ControlModifier, x);
            CHECK(axis->showsWholeTime());
            CHECK(axis->rollX() == 0);
            CHECK(wait([&] { return !beam->isVisible(); }));
        }

        SUBCASE("the finest scale: one millisecond per pixel")
        {
            axis->zoomTime(1e9, axis->xOf(8000));
            CHECK(axis->msJePixel() == doctest::Approx(Timeline::kFinestMsPerPixel));
            CHECK(axis->rollXMax() == static_cast<int>(length) - totalWidth);
            // das Zeichnen laeuft auch dort durch (nur das sichtbare Stueck)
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
            rad(-120, Qt::ShiftModifier, 300);
            CHECK(axis->rollX() == 60);
            rad(-120, Qt::ShiftModifier, 300, true);
            CHECK(axis->rollX() == 120);
            rad(120, Qt::ShiftModifier, 300);
            CHECK(axis->rollX() == 60);
            // ein Rad, das von sich aus quer rollt (Touchpad), ohne Taste
            rad(-120, Qt::NoModifier, 300, true);
            CHECK(axis->rollX() == 120);
            beam->setValue(30);
            CHECK(axis->rollX() == 30);
            axis->setRollX(999999);
            CHECK(axis->rollX() == axis->rollXMax());
        }

        SUBCASE("scrolled: clips are hit where they stand — not below the column of the channel names")
        {
            axis->zoomTime(4.0, axis->xOf(0));
            // der Clip (2 bis 12 s) beginnt links ausserhalb, sein Ende ist zu sehen
            axis->setRollX(static_cast<int>(6000.0 / axis->msJePixel()));
            REQUIRE(axis->xOf(2000) < Timeline::kHeaderWidth);
            const int xImClip = axis->xOf(9000);
            REQUIRE(xImClip > Timeline::kHeaderWidth);
            REQUIRE(xImClip < axis->width());
            click(*axis, QPoint(xImClip, axis->yOfRow(1)));
            CHECK(axis->selectedChannel() == 1);
            CHECK(axis->selectedClip() == 0);
            // dieselbe Zeile, ueber dem Kanalnamen: dort liegt der Clip nur darunter
            click(*axis, QPoint(Timeline::kHeaderWidth - 20, axis->yOfRow(2)));
            CHECK(axis->selectedChannel() == -1);

            // ein Klick ins Lineal springt an die Zeit, die dort steht
            click(*axis, QPoint(xImClip, 10));
            CHECK(jumps == 1);
            CHECK(std::abs(jumpedTo - 9000) <= static_cast<qint64>(axis->msJePixel()) + 1);
            // ueber der Spalte der Kanalnamen: die erste sichtbare Stelle
            click(*axis, QPoint(20, 10));
            CHECK(jumps == 2);
            CHECK(jumpedTo == axis->positionOf(Timeline::kHeaderWidth));
            CHECK(jumpedTo > 5000);

            // `LUMIVIZ_COMPOSER_ZOOM_BILD=<datei.png>` legt ein Bild der gerollten Achse ab
            if (const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_ZOOM_BILD"); !image.isEmpty())
            {
                axis->setPosition(8000);
                CHECK(frame.grab().save(image));
            }
        }

        SUBCASE("when the window grows until everything fits the axis is whole again")
        {
            axis->zoomTime(1.2, axis->xOf(5000));
            REQUIRE_FALSE(axis->showsWholeTime());
            const double fixed = axis->msJePixel();
            frame.resize(760, 300);  // noch zu schmal: der Massstab bleibt
            REQUIRE(wait([&] { return axis->width() >= 740; }));
            CHECK_FALSE(axis->showsWholeTime());
            CHECK(axis->msJePixel() == doctest::Approx(fixed));
            frame.resize(1000, 300);
            REQUIRE(wait([&] { return axis->width() == 1000; }));
            CHECK(axis->showsWholeTime());
            CHECK(axis->rollX() == 0);
        }

        SUBCASE("a loaded composition starts whole; the edited version keeps the zoom")
        {
            axis->zoomTime(4.0, axis->xOf(8000));
            const double fixed = axis->msJePixel();
            const int scrolled = axis->rollX();
            REQUIRE(scrolled > 0);
            axis->showEdited(k);
            CHECK(axis->msJePixel() == doctest::Approx(fixed));
            CHECK(axis->rollX() == scrolled);
            axis->setComposition(k, true);
            CHECK(axis->showsWholeTime());
            CHECK(axis->rollX() == 0);
            axis->zoomTime(4.0, axis->xOf(8000));
            axis->showWholeTime();
            CHECK(axis->showsWholeTime());
        }
    }

    // S102, Entscheide Patrik ZO1: a (Alt+Rad die Zeilenhoehe, Ctrl+Alt+Rad
    // beides), ZO2: a (Master-Zeilen immer 60 %), ZO3: a (50 % bis 300 %, in
    // niedrigen Zeilen keine Punkte der Kurve), ZO5: a (um den Mauszeiger).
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
            c.in.durationMs = 6000;  // eine Einblendung: ihr Griff sitzt oben im Clip
            channel.clips.push_back(c);
            k.channels.push_back(channel);
        }

        auto* axis = new Timeline;
        TimelineFrame frame(axis);
        axis->setComposition(k, true);
        frame.resize(700, 300);
        testwindow::placeWindow(frame);
        frame.show();
        // acht Kanaele passen nicht in 300 Pixel: der Rollbalken erscheint und
        // nimmt der Achse Breite — erst danach steht ihr Massstab fest
        REQUIRE(wait([&] { return frame.isVisible() && axis->height() == 300 && axis->width() < 700; }));

        const auto rad = [&](QPoint degree, Qt::KeyboardModifiers keys, QPoint wo) {
            const QPointF place(wo);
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
            CHECK(axis->rollYMax() == 0);  // jetzt passen alle acht Kanaele ins Fenster
            CHECK(axis->channelAt(axis->yOfRow(7)) == 7);
            CHECK_FALSE(axis->grab().isNull());
            // `LUMIVIZ_COMPOSER_ZOOM_BILD=<datei.png>` legt hier `<datei>_50.png` und `<datei>_300.png` ab
            const QString image = qEnvironmentVariable("LUMIVIZ_COMPOSER_ZOOM_BILD");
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
            const QPoint wo(300, axis->yOfRow(1));
            REQUIRE(wo.y() < axis->height());
            rad(QPoint(0, 120), Qt::AltModifier, wo);
            CHECK(axis->rowPercent() == 110);
            CHECK(axis->channelAt(wo.y()) == 1);
            CHECK(std::abs(axis->yOfRow(1) - wo.y()) <= 1);
            rad(QPoint(120, 0), Qt::AltModifier, wo);  // so meldet Windows das Rad mit Alt
            CHECK(axis->rowPercent() == 120);
            for (int i = 0; i < 6; ++i) rad(QPoint(0, 120), Qt::AltModifier, wo);
            CHECK(axis->rowPercent() == 180);
            CHECK(axis->channelAt(wo.y()) == 1);
            CHECK(std::abs(axis->yOfRow(1) - wo.y()) <= 2);
            rad(QPoint(0, -240), Qt::AltModifier, wo);
            CHECK(axis->rowPercent() == 160);
            // ein feines Rad: zwei halbe Rasten sind ein Schritt
            rad(QPoint(0, 60), Qt::AltModifier, wo);
            CHECK(axis->rowPercent() == 160);
            rad(QPoint(0, 60), Qt::AltModifier, wo);
            CHECK(axis->rowPercent() == 170);
            // die Zeit bleibt dabei, wie sie ist
            CHECK(axis->showsWholeTime());
        }

        SUBCASE("Ctrl+Alt+wheel: time and height together")
        {
            rad(QPoint(0, 120), Qt::ControlModifier | Qt::AltModifier, QPoint(300, 150));
            CHECK(axis->rowPercent() == 110);
            CHECK_FALSE(axis->showsWholeTime());
            rad(QPoint(0, -120), Qt::ControlModifier | Qt::AltModifier, QPoint(300, 150));
            CHECK(axis->rowPercent() == 100);
            CHECK(axis->showsWholeTime());
        }

        SUBCASE("low rows: below 24 pixels no points of the curve can be grabbed but the clip can be moved")
        {
            axis->setEditing(true);
            Composition mostRecent;
            QString was;
            QObject::connect(axis, &Timeline::edited, axis, [&](const Composition& fresh, const QString& w) {
                mostRecent = fresh;
                was = w;
            });
            const auto dragMove = [&](QPoint from, QPoint to) {
                QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(from), QPointF(axis->mapToGlobal(from)),
                                  Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
                QCoreApplication::sendEvent(axis, &pressure);
                QMouseEvent path(QEvent::MouseMove, QPointF(to), QPointF(axis->mapToGlobal(to)),
                                Qt::NoButton, Qt::LeftButton, Qt::AltModifier);  // Alt: frei, ohne Einrasten
                QCoreApplication::sendEvent(axis, &path);
                QMouseEvent los(QEvent::MouseButtonRelease, QPointF(to), QPointF(axis->mapToGlobal(to)),
                                Qt::LeftButton, Qt::NoButton, Qt::AltModifier);
                QCoreApplication::sendEvent(axis, &los);
            };

            // 70 %: 25 Pixel — der Griff der Einblendung laesst sich ziehen
            axis->setRowPercent(70);
            REQUIRE(axis->curvePointsDraggable());
            QPoint grip = axis->fadeHandle(0, 0, true);
            REQUIRE(grip.x() > 0);
            dragMove(grip, grip + QPoint(40, 0));
            CHECK(was == QStringLiteral("Change fade"));
            REQUIRE(mostRecent.channels.size() == 8);
            CHECK(mostRecent.channels[0].clips[0].in.durationMs > 6000);
            CHECK(mostRecent.channels[0].clips[0].startMs == 2000);

            // 60 %: 21 Pixel — an derselben Stelle wird der Clip verschoben
            axis->setComposition(k, true);
            axis->setRowPercent(60);
            REQUIRE_FALSE(axis->curvePointsDraggable());
            grip = axis->fadeHandle(0, 0, true);
            REQUIRE(grip.x() > 0);
            was.clear();
            dragMove(grip, grip + QPoint(40, 0));
            CHECK(was == QStringLiteral("Move clip"));
            CHECK(mostRecent.channels[0].clips[0].in.durationMs == 6000);
            CHECK(mostRecent.channels[0].clips[0].startMs > 2000);
        }

        SUBCASE("a name that does not fit into its row is in the tooltip")
        {
            axis->setRowPercent(50);
            const QPoint place(20, axis->yOfRow(-Timeline::kMasterRows));  // die Zeile MASTER, 10 Pixel hoch
            QHelpEvent help(QEvent::ToolTip, place, axis->mapToGlobal(place));
            QCoreApplication::sendEvent(axis, &help);
            CHECK(QToolTip::text() == QStringLiteral("MASTER"));
            QToolTip::hideText();
        }
    }

    // Alt allein losgelassen schaltet unter Windows die Menueleiste auf die
    // Tastatur. Nach Alt+Rad darf das nicht geschehen — sonst saesse nach jedem
    // Hoehen-Zoom der Fokus im Menue.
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
            QKeyEvent los(QEvent::KeyRelease, Qt::Key_Alt, Qt::NoModifier);
            QCoreApplication::sendEvent(&ownerWindow, &los);
        };

        // Gegenprobe: Alt allein schaltet die Menueleiste ein — sonst belegte der Fall nichts
        altPress();
        altRelease();
        if (ownerWindow.menuBar()->activeAction() == nullptr)
        {
            MESSAGE("Alt alone does not activate the menu bar here — the case proves nothing in this environment");
            return;
        }
        altPress();  // und wieder aus
        altRelease();
        REQUIRE(ownerWindow.menuBar()->activeAction() == nullptr);

        // zweite Gegenprobe: ein Rad mit Alt, das niemand behandelt, haelt die
        // Menueleiste NICHT ab — ohne den Eingriff der Zeitachse ginge sie an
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

    // S102, Entscheid Patrik ZO9: a — die Hoehe der Zeilen merkt die App.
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

            // S102, Entscheid Patrik ZO8: a — der Knopf Fit und Ctrl+0 setzen zurueck
            auto* fit = panel.findChild<QPushButton*>(QStringLiteral("composerFit"));
            REQUIRE(fit != nullptr);
            CHECK(fit->toolTip().contains(QStringLiteral("Ctrl+0")));
            for (const QString& gesture : Timeline::zoomGestures()) CHECK(fit->toolTip().contains(gesture));
            fit->click();
            CHECK(panel.timeline()->rowPercent() == 100);
            CHECK(QSettings().value(QStringLiteral("composer/rowHeightPercent")).toInt() == 100);

            // das Kuerzel: belegt ist die Verdrahtung, nicht der Weg der Taste durch das Fenster
            auto* shortcut = panel.findChild<QShortcut*>(QStringLiteral("composerFitShortcut"));
            REQUIRE(shortcut != nullptr);
            CHECK(shortcut->key() == QKeySequence(Qt::CTRL | Qt::Key_0));
            CHECK(shortcut->context() == Qt::WidgetWithChildrenShortcut);
            panel.timeline()->setRowPercent(200);
            Q_EMIT shortcut->activated();
            CHECK(panel.timeline()->rowPercent() == 100);
        }
    }

    // S102, Entscheide Patrik ZO7: a (Schwenken mit der mittleren Maustaste)
    // und ZO8: a (zuruecksetzen).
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

        const auto mouse = [&](QEvent::Type art, QPoint place, Qt::MouseButton pianoKey, Qt::MouseButtons pressed) {
            QMouseEvent event(art, QPointF(place), QPointF(axis->mapToGlobal(place)), pianoKey, pressed,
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
            CHECK(axis->rollX() == 0);  // die ganze Laenge steht schon da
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
            // zurueck ueber den Anfang hinaus: am Anfang ist Schluss
            mouse(QEvent::MouseMove, QPoint(600, 290), Qt::NoButton, Qt::MiddleButton);
            CHECK(axis->rollX() == 0);
            CHECK(axis->rollY() == 0);
            mouse(QEvent::MouseMove, QPoint(340, 180), Qt::NoButton, Qt::MiddleButton);
            CHECK(axis->rollX() == 60);
            CHECK(axis->rollY() == 20);
            mouse(QEvent::MouseButtonRelease, QPoint(340, 180), Qt::MiddleButton, Qt::NoButton);
            // losgelassen: eine Bewegung ohne Taste schwenkt nicht mehr
            mouse(QEvent::MouseMove, QPoint(100, 100), Qt::NoButton, Qt::NoButton);
            CHECK(axis->rollX() == 60);
            CHECK(axis->rollY() == 20);
            // und die mittlere Taste hat nichts angeklickt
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
            const QPoint imClip(axis->xOf(6000), axis->yOfRow(0));
            mouse(QEvent::MouseButtonPress, imClip, Qt::LeftButton, Qt::LeftButton);
            mouse(QEvent::MouseButtonPress, imClip, Qt::MiddleButton, Qt::LeftButton | Qt::MiddleButton);
            mouse(QEvent::MouseMove, imClip + QPoint(-80, 0), Qt::NoButton, Qt::LeftButton | Qt::MiddleButton);
            CHECK(axis->rollX() == 0);
            mouse(QEvent::MouseButtonRelease, imClip + QPoint(-80, 0), Qt::LeftButton, Qt::NoButton);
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

    // S102, Entscheid Patrik ZO6: der Ausschnitt folgt der Abspielmarke —
    // stetig (die Vorgabe) oder seitenweise; eine gedrueckte Maustaste haelt ihn.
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
            CHECK(axis->rollX() == 0);  // die ganze Laenge steht da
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
            // zurueck an den Anfang (Schleife): der Ausschnitt geht mit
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
            axis->setPosition(rim + 2000);  // innerhalb der neuen Seite: sie bleibt stehen
            CHECK(axis->rollX() == side);
            axis->setPosition(0);  // die Schleife springt zurueck
            CHECK(axis->rollX() == 0);
        }

        SUBCASE("a pressed mouse button holds the excerpt and so does a dragged scroll bar")
        {
            axis->zoomTime(8.0, axis->xOf(0));
            axis->setFollowPlayhead(FollowPlayhead::Continuous);
            const QPoint free(300, 280);  // unter den Kanaelen
            QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(free), QPointF(axis->mapToGlobal(free)),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &pressure);
            axis->setPosition(50000);
            CHECK(axis->rollX() == 0);
            QMouseEvent los(QEvent::MouseButtonRelease, QPointF(free), QPointF(axis->mapToGlobal(free)),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &los);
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
            std::vector<float> envelope(6000);  // fuenf Minuten, ein Wert je 50 ms
            for (std::size_t i = 0; i < envelope.size(); ++i) envelope[i] = static_cast<float>((i * 37) % 100) / 100.0f;
            for (int i = 0; i < 12; ++i)
            {
                Channel channel;
                channel.name = QStringLiteral("K%1").arg(i + 1);
                channel.art = i < 4 ? ChannelKind::Visual : ChannelKind::Audio;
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
            const auto measure = [&](FollowPlayhead art) {
                axis->setFollowPlayhead(art);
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
            // Gegenprobe: auch ohne Mitlaufen zeichnet die Achse je Takt neu — die Marke wandert
            const double without = measure(FollowPlayhead::Off);
            const double steadiness = measure(FollowPlayhead::Continuous);
            MESSAGE("Timeline 1600 x 600, twelve channels, ms per frame (with grab): without following "
                    << without << ", smooth " << steadiness);
            CHECK(steadiness < 33.0);  // der Takt des Panels: 30-mal je Sekunde
        }
    }

    // Das Mitlaufen am echten Panel: der Schalter, und dass der Ausschnitt bei
    // laufender Komposition folgt — im Stand nicht.
    TEST_CASE("S102 Panel: Scroll with playhead — the switch; while running the excerpt follows but not at a standstill")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;

        // die Einstellungen: Vorgabe an und stetig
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
        auto* an = panel.findChild<QCheckBox*>(QStringLiteral("composerAn"));
        auto* play = panel.findChild<QPushButton*>(QStringLiteral("composerPlay"));
        REQUIRE(switchControl != nullptr);
        REQUIRE(an != nullptr);
        REQUIRE(play != nullptr);
        CHECK(switchControl->isChecked());

        Session::setOpenHolds(true);
        REQUIRE(session->load(file));
        an->click();
        REQUIRE(session->an());
        if (session->running()) play->click();  // im Stand beginnen
        REQUIRE(wait([&] { return !session->running(); }));
        // (die Breite erst beim Pruefen lesen: das Fenster findet seine Breite nach dem ersten Bild)
        const auto center = [&] {
            return Timeline::kHeaderWidth + (axis->width() - Timeline::kHeaderWidth - Timeline::kBorder) / 2;
        };
        MESSAGE("Composer panel: narrowest width " << panel.minimumSizeHint().width() << " Pixel");

        // hineingezoomt, im Stand: ein Sprung laesst den Ausschnitt, wo er ist
        axis->zoomTime(16.0, axis->xOf(0));
        REQUIRE(axis->rollXMax() > 1000);
        session->jumpTo(60000);
        REQUIRE(wait([&] { return axis->xOf(60000) != Timeline::kHeaderWidth && session->positionMs() >= 60000; }));
        QCoreApplication::processEvents();
        CHECK(axis->rollX() == 0);

        // laufend: der Ausschnitt folgt, die Marke steht in der Mitte
        play->click();
        REQUIRE(wait([&] { return session->running() && axis->rollX() > 0; }));
        REQUIRE(wait([&] { return axis->positionMs() > 60300; }));
        // gemessen an der Stelle, die die Achse zeigt — ihr Takt hinkt der Uhr der Sitzung nach
        CHECK(axis->followPlayhead() == Timeline::FollowPlayhead::Continuous);
        CHECK(std::abs(axis->xOf(axis->positionMs()) - center()) <= 1);

        // Schalter aus: der Ausschnitt bleibt stehen, die Einstellung ist gemerkt
        switchControl->click();
        CHECK_FALSE(Session::followPlayheadOn());
        QCoreApplication::processEvents();
        const int scrolled = axis->rollX();
        const std::int64_t now = axis->positionMs();
        REQUIRE(wait([&] { return axis->positionMs() > now + 300; }));
        CHECK(axis->rollX() == scrolled);
        play->click();

        // ein neues Panel liest den Schalter aus den Einstellungen
        ComposerPanel second(services);
        auto* switch2 = second.findChild<QCheckBox*>(QStringLiteral("composerScrollWithPlayhead"));
        REQUIRE(switch2 != nullptr);
        CHECK_FALSE(switch2->isChecked());
    }

    // Naht N9 waechst (S102, Entscheid Patrik ZO6): die Art des Mitlaufens
    // steht in Settings, im Block des Composers.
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
            // Vorgabe: stetig
            CHECK(choice->currentIndex() == 0);
            CHECK_FALSE(Session::followPlayheadPageWise());
            choice->setCurrentIndex(1);
            CHECK(Session::followPlayheadPageWise());
            // die Nachbarn im selben Block bleiben, wie sie waren
            CHECK(settings.findChild<QWidget*>(QStringLiteral("composerNewClipSeconds")) != nullptr);
            // S105: der Haken zum Sichttest erscheint nur, wenn die Steuerung neben der
            // Exe liegt — neben der Test-Exe liegt sie nicht (wie im Release-Paket)
            CHECK(settings.findChild<QWidget*>(QStringLiteral("composerSichttestPlaysAfterLoad")) == nullptr);
            CHECK(settings.findChild<QWidget*>(QStringLiteral("composerAtEnd")) != nullptr);
            CHECK(Session::newClipMs() == 20000);
        }
        {
            // ein neu geoeffnetes Settings-Panel zeigt die Wahl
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
        tone.art = ChannelKind::Audio;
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

        // --- ein Loop in den Ton-Kanal: so lang wie ein Durchlauf, ohne Quelllaenge (er endet nie)
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(5200), axis->yOfRow(1)), {drums}));
        REQUIRE(audioClips().size() == 1);
        const Clip c = audioClips()[0];
        CHECK(c.file == drums);
        CHECK(isLoop(c.file));
        CHECK(c.startMs == 5000);  // auf dem Raster
        CHECK(c.durationMs() == static_cast<std::int64_t>(std::llround(drumsLoop.passMs())));
        CHECK(c.quellMs == 0);
        CHECK(bus->undoDescription() == "Add song");  // ein Ton-Clip, wie ein Song

        // --- ein zweiter, mit Effekten, dahinter
        const std::int64_t behind = c.endMs + 1000;
        REQUIRE(axis->dropFiles(QPoint(axis->xOf(behind), axis->yOfRow(1)), {effects}));
        REQUIRE(audioClips().size() == 2);
        CHECK(audioClips()[1].file == effects);
        CHECK(audioClips()[1].durationMs() == static_cast<std::int64_t>(std::llround(effectLoop.passMs())));
        // das Ende der Komposition folgt ihm
        CHECK(session->lengthMs() == audioClips()[1].endMs);

        // --- ein Loop in einen Bild-Kanal wird kein Bild-Clip
        const std::size_t images = session->composition().channels[0].clips.size();
        (void)axis->dropFiles(QPoint(axis->xOf(30000), axis->yOfRow(0)), {drums});
        for (const Clip& b : session->composition().channels[0].clips) CHECK_FALSE(isLoop(b.file));
        CHECK(session->composition().channels[0].clips.size() == images);

        // --- Undo nimmt die Clips einzeln zurueck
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

        // die Engine aus Pappe dekodiert, haelt aber an, solange der Fall es will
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
        // ein Loop, dessen Klang eine Datei ist, die es nicht gibt: er liegt nie im Tonspeicher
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
        tone.art = ChannelKind::Audio;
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

        // --- laden: die Toene werden gleich vorab gerechnet (H1 a) — hier haengen sie
        lumi::loop::toneCache().clear();
        engine->hold = true;
        REQUIRE(session->load(file));
        REQUIRE(wait([&] { return engine->asked.load() > 0; }));

        // --- Play: die Uhr steht, das Feld Zeit sagt, was gerechnet wird; Play zeigt Pause
        play->click();
        CHECK(session->isWaitingForTones());
        CHECK_FALSE(session->running());
        REQUIRE(wait([&] { return time->text().startsWith(QStringLiteral("Preparing sounds… 0 / 1")); }));
        CHECK(play->toolTip() == QStringLiteral("Pause"));

        // --- Pause bricht das Warten ab; Play wartet wieder
        play->click();
        CHECK_FALSE(session->isWaitingForTones());
        CHECK_FALSE(session->running());
        play->click();
        CHECK(session->isWaitingForTones());

        // --- die Toene sind da: die Uhr laeuft
        engine->hold = false;
        session->waitForTones();
        CHECK_FALSE(session->isWaitingForTones());
        CHECK(session->running());
        REQUIRE(wait([&] { return !time->text().startsWith(QStringLiteral("Preparing")); }));
        // die Tonfuehrung holt den Klang fuer ihren Clip selbst noch einmal: eine Datei, die es nicht
        // gibt, liegt nie im Speicher — dann klingt der Clip, sobald auch sein Auftrag fertig ist (D)
        REQUIRE(wait([&] { return session->audioPreparation().total == 0; }));
        session->stop();
        lumi::loop::toneCache().clear();
    }
}
