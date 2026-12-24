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

struct EigeneEinstellungen
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    EigeneEinstellungen()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("ComposerPanel"));
        QSettings().clear();
    }
    ~EigeneEinstellungen()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

QString farbPreset(const QTemporaryDir& dir, const QString& name, uint32_t farbe)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.color = farbe;
    clear.params = cp;
    root.children.push_back(std::move(clear));
    const QString pfad = dir.filePath(name);
    REQUIRE(saveChainToFile(root, pfad));
    return pfad;
}

VisualClip clip(const QString& datei, std::int64_t start, std::int64_t ende)
{
    VisualClip c;
    c.file = datei;
    c.startMs = start;
    c.endMs = ende;
    return c;
}

bool warte(const std::function<bool()>& bedingung, int hoechstensMs = 8000)
{
    QElapsedTimer uhr;
    uhr.start();
    while (!bedingung())
    {
        if (uhr.elapsed() > hoechstensMs) return false;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(2);
    }
    return true;
}

void klick(QWidget& ziel, QPoint ort)
{
    QMouseEvent druck(QEvent::MouseButtonPress, QPointF(ort), QPointF(ziel.mapToGlobal(ort)),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&ziel, &druck);
    QMouseEvent los(QEvent::MouseButtonRelease, QPointF(ort), QPointF(ziel.mapToGlobal(ort)),
                    Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&ziel, &los);
}

}  // namespace

TEST_SUITE("ComposerPanel")
{
    TEST_CASE("S130 Open in Loop panel: der Rechtsklick auf einen Loop-Clip, auch ohne Edit")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        // A1: ein Song 0–10 s, ein Loop 10–30 s
        Composition k = newComposition();
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertSong(k, 1, QStringLiteral("C:/musik/eins.mp3"), 0, 10000) == 0);
        const QString loopDatei = QStringLiteral("C:/loops/beat.lvloop");
        REQUIRE(insertSong(k, 1, loopDatei, 10000, 20000) == 1);
        REQUIRE(isLoop(loopDatei));

        Timeline achse;
        achse.resize(900, 320);
        achse.setComposition(k, true);
        (void)achse.grab();  // ohne Fenster kommt das erste resizeEvent erst hier
        QStringList verlangt;
        QObject::connect(&achse, &Timeline::openLoopInPanel,
                         [&verlangt](const QString& datei) { verlangt << datei; });

        // das Menue fangen: die Namen der Eintraege, und den Loop-Eintrag waehlen, wenn er da ist
        QStringList namen;
        bool waehlen = true;
        lumi::ui::setMenuObserverForTests([&](QMenu& menue) -> QAction* {
            namen.clear();
            QAction* loopEintrag = nullptr;
            for (QAction* a : menue.actions())
            {
                namen << a->objectName();
                if (a->objectName() == QStringLiteral("composerOpenInLoopPanel")) loopEintrag = a;
            }
            return waehlen ? loopEintrag : nullptr;
        });
        const auto rechts = [&](std::int64_t ms) {
            // die Mitte der Zeile A1 (yVonZeile gibt die Mitte), unterhalb der Griffe oben im Clip
            const QPoint ort(achse.xOf(ms), achse.yOfRow(1) + 4);
            QContextMenuEvent ereignis(QContextMenuEvent::Mouse, ort, achse.mapToGlobal(ort));
            QCoreApplication::sendEvent(&achse, &ereignis);
        };

        // ohne Edit: der Eintrag steht da, die Wahl meldet die Datei
        REQUIRE_FALSE(achse.edit());
        rechts(20000);
        CHECK(namen.contains(QStringLiteral("composerOpenInLoopPanel")));
        CHECK(verlangt == QStringList{loopDatei});
        // auf dem Song: kein solcher Eintrag
        rechts(5000);
        CHECK_FALSE(namen.contains(QStringLiteral("composerOpenInLoopPanel")));
        CHECK(verlangt.size() == 1);
        // mit Edit: ebenso, neben den Eintraegen zum Bearbeiten
        achse.setEditing(true);
        rechts(20000);
        CHECK(namen.contains(QStringLiteral("composerOpenInLoopPanel")));
        CHECK(namen.contains(QStringLiteral("composerClipEnabled")));
        CHECK(verlangt.size() == 2);
        waehlen = false;
        rechts(5000);
        CHECK_FALSE(namen.contains(QStringLiteral("composerOpenInLoopPanel")));
        lumi::ui::setMenuObserverForTests({});

        // das Panel gibt den Wunsch als LoadLoopEvent an den Bus — wie der Doppelklick im Audio Browser
        ServiceContainer dienste;
        dienste.registerSingleton<IEventBus>([](ServiceContainer&) { return std::make_unique<EventBus>(); });
        QStringList amBus;
        const auto abo = dienste.tryResolve<IEventBus>()->subscribeScoped<LoadLoopEvent>(
            [&amBus](const LoadLoopEvent& e) { amBus << QString::fromStdString(e.path); });
        ComposerPanel panel(dienste);
        Q_EMIT panel.timeline()->openLoopInPanel(loopDatei);
        CHECK(amBus == QStringList{loopDatei});
    }

    TEST_CASE("C2b Panel: die Zeit als Text")
    {
        CHECK(ComposerPanel::timeText(0) == QStringLiteral("0:00.0"));
        CHECK(ComposerPanel::timeText(83400) == QStringLiteral("1:23.4"));
        CHECK(ComposerPanel::timeText(59999) == QStringLiteral("0:59.9"));
        CHECK(ComposerPanel::timeText(3600000) == QStringLiteral("60:00.0"));
        CHECK(ComposerPanel::timeText(-5) == QStringLiteral("0:00.0"));
    }

    TEST_CASE("C2b Panel: Knoepfe, Lineal und Clips bedienen die Sitzung des Fensters")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blau = farbPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        Composition k;
        Channel unten;
        unten.name = QStringLiteral("CH1");
        unten.clips = {clip(rot, 0, 20000), clip(blau, 30000, 60000)};
        unten.clips[0].setFades(3000, 5000);
        Channel oben;
        oben.name = QStringLiteral("CH2");
        oben.clips = {clip(blau, 15000, 35000)};
        oben.clips[0].mixMode = MixMode::Additive;
        k.channels = {unten, oben};
        const QString datei = dir.filePath(QStringLiteral("probe.lvcomp"));
        REQUIRE(saveComposition(k, datei));

        ServiceContainer dienste;
        VisualizerWidget widget(dienste);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testfenster::platziere(widget);
        widget.show();
        if (!widget.hasVisualizer() || !warte([&] { return widget.isVisible(); }))
        {
            MESSAGE("Kein Visualizer oder kein sichtbares Fenster (Headless?) — uebersprungen");
            return;
        }

        ComposerPanel panel(dienste);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 260);
        testfenster::platziere(panel);
        panel.show();
        REQUIRE(warte([&] { return panel.timeline()->width() > 400; }));

        auto* an = panel.findChild<QCheckBox*>(QStringLiteral("composerAn"));
        auto* spielen = panel.findChild<QPushButton*>(QStringLiteral("composerPlay"));
        auto* stopp = panel.findChild<QPushButton*>(QStringLiteral("composerStop"));
        auto* schleife = panel.findChild<QPushButton*>(QStringLiteral("composerLoop"));
        auto* resume = panel.findChild<QPushButton*>(QStringLiteral("composerResume"));
        auto* zeit = panel.findChild<QLabel*>(QStringLiteral("composerZeit"));
        auto* name = panel.findChild<QLabel*>(QStringLiteral("composerDatei"));
        auto* clipZeile = panel.findChild<QLabel*>(QStringLiteral("composerClip"));
        REQUIRE(an != nullptr);
        REQUIRE(spielen != nullptr);
        REQUIRE(stopp != nullptr);
        REQUIRE(schleife != nullptr);
        REQUIRE(resume != nullptr);
        REQUIRE(zeit != nullptr);
        REQUIRE(name != nullptr);
        REQUIRE(clipZeile != nullptr);
        Session* sitzung = panel.session();
        REQUIRE(sitzung == Session::find(widget));
        Timeline* achse = panel.timeline();

        // --- nichts geladen: nichts zu bedienen
        CHECK_FALSE(an->isEnabled());
        CHECK_FALSE(spielen->isEnabled());
        CHECK_FALSE(stopp->isEnabled());
        CHECK(zeit->text().isEmpty());
        CHECK(clipZeile->text().isEmpty());

        // --- geladen (ueber die Sitzung, wie es das Menue tut): das Panel zieht nach
        REQUIRE(sitzung->load(datei));
        CHECK(an->isEnabled());
        CHECK_FALSE(an->isChecked());  // geladen ist nicht an
        CHECK(spielen->isEnabled());
        CHECK(name->text() == QStringLiteral("probe.lvcomp"));
        CHECK(zeit->text() == QStringLiteral("0:00.0 / 1:00.0"));
        CHECK(clipZeile->text() == QStringLiteral("No clip selected"));
        // die Achse zeigt die ganze Laenge und etwas Luft dahinter (C3b: zum Hinausziehen)
        CHECK(achse->xOf(0) == Timeline::kHeaderWidth);
        CHECK(Timeline::displayLength(sitzung->composition()) == 72000);
        CHECK(achse->xOf(72000) == achse->width() - Timeline::kBorder);
        CHECK(achse->xOf(60000) < achse->width() - Timeline::kBorder - 50);
        CHECK(achse->positionOf(achse->xOf(30000)) == doctest::Approx(30000).epsilon(0.01));
        // CH1 steht in der obersten Zeile (Entscheid Patrik S95)
        CHECK(achse->channelOfRow(0) == 0);
        CHECK(achse->channelOfRow(1) == 1);

        // --- Clips anklicken
        klick(*achse, QPoint(achse->xOf(25000), achse->yOfRow(1)));  // CH2, Blau
        CHECK(achse->selectedChannel() == 1);
        CHECK(achse->selectedClip() == 0);
        CHECK(clipZeile->text() ==
              QStringLiteral("CH2 · Blau.lvfx · 0:15.0 – 0:35.0 · Additive"));
        klick(*achse, QPoint(achse->xOf(45000), achse->yOfRow(0)));  // CH1, zweiter Clip
        CHECK(achse->selectedChannel() == 0);
        CHECK(achse->selectedClip() == 1);
        CHECK(clipZeile->text().startsWith(QStringLiteral("CH1 · Blau.lvfx · 0:30.0 – 1:00.0")));
        klick(*achse, QPoint(achse->xOf(25000), achse->yOfRow(0)));  // Luecke in CH1
        CHECK(achse->selection() == nullptr);
        CHECK(clipZeile->text() == QStringLiteral("No clip selected"));

        // --- Klick ins Lineal bei ausgeschaltetem Composer: merkt die Stelle
        klick(*achse, QPoint(achse->xOf(30000), 6));
        CHECK(sitzung->positionMs() == achse->positionOf(achse->xOf(30000)));
        CHECK_FALSE(sitzung->an());
        // die Zeit zeigt die Stelle des Klicks (auf den Pixel gerundet)
        CHECK(zeit->text().startsWith(ComposerPanel::timeText(sitzung->positionMs())));
        CHECK(sitzung->positionMs() == doctest::Approx(30000).epsilon(0.01));

        // --- Composer on
        an->click();
        REQUIRE(sitzung->an());
        CHECK(an->isChecked());
        CHECK_FALSE(sitzung->running());

        // --- Play / Pause mit einem Knopf, Stopp
        spielen->click();
        CHECK(sitzung->running());
        CHECK(spielen->toolTip() == QStringLiteral("Pause"));
        REQUIRE(warte([&] { return sitzung->positionMs() > 30100; }));
        CHECK(zeit->text().startsWith(QStringLiteral("0:30.")));
        spielen->click();
        CHECK_FALSE(sitzung->running());
        CHECK(spielen->toolTip() == QStringLiteral("Play"));
        klick(*achse, QPoint(achse->xOf(10000), 6));  // Sprung bei laufendem Composer
        CHECK(sitzung->positionMs() == achse->positionOf(achse->xOf(10000)));
        stopp->click();
        CHECK(sitzung->positionMs() == 0);
        CHECK(sitzung->an());

        // --- Loop und Resume
        CHECK_FALSE(sitzung->loop());
        schleife->click();
        CHECK(sitzung->loop());
        CHECK(schleife->isChecked());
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

        const QString bild = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD");
        if (!bild.isEmpty())
        {
            klick(*achse, QPoint(achse->xOf(25000), achse->yOfRow(1)));
            sitzung->jumpTo(22000);
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(bild));
        }

        // --- Composer aus ueber den Schalter; die Komposition bleibt
        an->click();
        CHECK_FALSE(sitzung->an());
        CHECK_FALSE(an->isChecked());
        CHECK(sitzung->loaded());

        // --- Close Composition: das Panel ist wieder leer
        sitzung->unload();
        CHECK_FALSE(an->isEnabled());
        CHECK(name->text().isEmpty());
        CHECK(zeit->text().isEmpty());
        CHECK(clipZeile->text().isEmpty());
    }

    TEST_CASE("C3a Panel: bearbeitet wird nur mit dem Schalter Edit — ziehen, loeschen, Mischart, Undo, Save")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blau = farbPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        Composition k;
        Channel unten;
        unten.name = QStringLiteral("CH1");
        unten.clips = {clip(rot, 0, 20000), clip(blau, 30000, 60000)};
        Channel oben;
        oben.name = QStringLiteral("CH2");
        oben.clips = {clip(blau, 42000, 52000)};
        k.channels = {unten, oben};
        const QString datei = dir.filePath(QStringLiteral("probe.lvcomp"));
        REQUIRE(saveComposition(k, datei));

        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>(
            [](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = dienste.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);
        VisualizerWidget widget(dienste);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testfenster::platziere(widget);
        widget.show();
        if (!widget.hasVisualizer() || !warte([&] { return widget.isVisible(); }))
        {
            MESSAGE("Kein Visualizer oder kein sichtbares Fenster (Headless?) — uebersprungen");
            return;
        }

        ComposerPanel panel(dienste);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 260);
        testfenster::platziere(panel);
        panel.show();
        REQUIRE(warte([&] { return panel.timeline()->width() > 400; }));
        Session* sitzung = panel.session();
        Timeline* achse = panel.timeline();
        auto* edit = panel.findChild<QCheckBox*>(QStringLiteral("composerEdit"));
        auto* speichern = panel.findChild<QPushButton*>(QStringLiteral("composerSave"));
        auto* name = panel.findChild<QLabel*>(QStringLiteral("composerDatei"));
        auto* mischart = panel.findChild<QComboBox*>(QStringLiteral("composerMischart"));
        auto* clipZeile = panel.findChild<QLabel*>(QStringLiteral("composerClip"));
        REQUIRE(edit != nullptr);
        REQUIRE(speichern != nullptr);
        REQUIRE(name != nullptr);
        REQUIRE(mischart != nullptr);
        REQUIRE(clipZeile != nullptr);
        CHECK_FALSE(edit->isEnabled());  // nichts geladen

        REQUIRE(sitzung->load(datei));
        const auto ch1 = [&]() -> const std::vector<VisualClip>& {
            return sitzung->composition().channels[0].clips;
        };
        const auto zug = [&](std::int64_t vonMs, std::int64_t nachMs, int zeile,
                             Qt::KeyboardModifiers tasten = Qt::NoModifier, int versatzPx = 0,
                             int nachZeile = -1) {
            const QPoint a(achse->xOf(vonMs) + versatzPx, achse->yOfRow(zeile));
            const QPoint b(achse->xOf(nachMs) + versatzPx,
                           achse->yOfRow(nachZeile < 0 ? zeile : nachZeile));
            QMouseEvent druck(QEvent::MouseButtonPress, QPointF(a), QPointF(achse->mapToGlobal(a)),
                              Qt::LeftButton, Qt::LeftButton, tasten);
            QCoreApplication::sendEvent(achse, &druck);
            for (int i = 1; i <= 4; ++i)
            {
                const QPoint m = a + (b - a) * i / 4;
                QMouseEvent zieh(QEvent::MouseMove, QPointF(m), QPointF(achse->mapToGlobal(m)),
                                 Qt::NoButton, Qt::LeftButton, tasten);
                QCoreApplication::sendEvent(achse, &zieh);
            }
            QMouseEvent los(QEvent::MouseButtonRelease, QPointF(b), QPointF(achse->mapToGlobal(b)),
                            Qt::LeftButton, Qt::NoButton, tasten);
            QCoreApplication::sendEvent(achse, &los);
        };

        // --- Edit aus (Vorgabe): ein Zug aendert nichts, die Mischart ist gesperrt
        CHECK(edit->isEnabled());
        CHECK_FALSE(edit->isChecked());
        zug(10000, 15000, 0);
        CHECK(ch1()[0].startMs == 0);
        CHECK_FALSE(sitzung->unsaved());
        CHECK(achse->selectedClip() == 0);  // angeklickt ist er trotzdem
        CHECK_FALSE(mischart->isEnabled());
        CHECK_FALSE(speichern->isEnabled());
        CHECK_FALSE(bus->canUndo());

        // --- Edit an: verschieben, auf das Raster von 1 s
        edit->click();
        REQUIRE(achse->edit());
        CHECK(mischart->isEnabled());
        zug(10000, 15000, 0);
        CHECK(ch1()[0].startMs == 5000);
        CHECK(ch1()[0].endMs == 25000);
        CHECK(sitzung->unsaved());
        CHECK(name->text() == QStringLiteral("probe.lvcomp *"));
        CHECK(speichern->isEnabled());
        CHECK(clipZeile->text().startsWith(QStringLiteral("CH1 · Rot.lvfx · 0:05.0 – 0:25.0")));

        // --- Undo und Redo ueber den CommandBus der App
        REQUIRE(bus->canUndo());
        CHECK(bus->undoDescription() == "Move clip");
        REQUIRE(bus->undo());
        CHECK(ch1()[0].startMs == 0);
        CHECK_FALSE(sitzung->unsaved());
        CHECK(name->text() == QStringLiteral("probe.lvcomp"));
        REQUIRE(bus->redo());
        CHECK(ch1()[0].startMs == 5000);

        // --- ohne Taste haelt der Clip am Nachbarn: buendig vor Blau
        zug(15000, 24000, 0);
        CHECK(ch1()[0].startMs == 10000);
        CHECK(ch1()[0].endMs == 30000);
        REQUIRE(bus->undo());
        CHECK(ch1()[0].startMs == 5000);

        // --- die rechte Kante: rastet an der Kante des Clips im anderen Kanal ein (42 s liegt nicht an)
        zug(25000, 27300, 0, Qt::NoModifier, -3);
        CHECK(ch1()[0].startMs == 5000);
        CHECK(ch1()[0].endMs == 27000);
        CHECK(bus->undoDescription() == "Resize clip");
        // mit Alt frei: nicht auf dem Raster
        zug(27000, 28400, 0, Qt::AltModifier, -3);
        CHECK(ch1()[0].endMs > 27000);
        CHECK(ch1()[0].endMs % 1000 != 0);
        REQUIRE(bus->undo());
        CHECK(ch1()[0].endMs == 27000);

        // --- Ctrl: der Nachbar wird gekuerzt; Ctrl+Shift: er rueckt mit
        zug(15000, 22000, 0, Qt::ControlModifier);
        CHECK(ch1()[0].startMs == 12000);
        CHECK(ch1()[0].endMs == 34000);
        CHECK(ch1()[1].startMs == 34000);
        CHECK(ch1()[1].endMs == 60000);
        REQUIRE(bus->undo());
        CHECK(ch1()[1].startMs == 30000);
        zug(15000, 22000, 0, Qt::ControlModifier | Qt::ShiftModifier);
        CHECK(ch1()[0].endMs == 34000);
        CHECK(ch1()[1].startMs == 34000);
        CHECK(ch1()[1].endMs == 64000);
        CHECK(sitzung->lengthMs() == 64000);
        REQUIRE(bus->undo());
        CHECK(sitzung->lengthMs() == 60000);

        // --- in die Zeile darunter gezogen: der Clip wechselt den Kanal
        zug(15000, 15000, 0, Qt::NoModifier, 0, 1);
        REQUIRE(ch1().size() == 1);
        CHECK(ch1()[0].startMs == 30000);
        REQUIRE(sitzung->composition().channels[1].clips.size() == 2);
        CHECK(sitzung->composition().channels[1].clips[0].startMs == 5000);
        CHECK(sitzung->composition().channels[1].clips[0].endMs == 27000);
        CHECK(achse->selectedChannel() == 1);
        CHECK(achse->selectedClip() == 0);
        CHECK(clipZeile->text().startsWith(QStringLiteral("CH2 · Rot.lvfx · 0:05.0 – 0:27.0")));
        // und weiter nach rechts auf den Clip dort: ohne Taste haelt er buendig davor
        zug(15000, 35000, 1);
        CHECK(sitzung->composition().channels[1].clips[0].startMs == 20000);
        CHECK(sitzung->composition().channels[1].clips[0].endMs == 42000);
        REQUIRE(bus->undo());
        REQUIRE(bus->undo());
        REQUIRE(ch1().size() == 2);
        CHECK(ch1()[0].startMs == 5000);
        CHECK(sitzung->composition().channels[1].clips.size() == 1);

        // --- Mischart des angeklickten Clips
        klick(*achse, QPoint(achse->xOf(47000), achse->yOfRow(1)));  // CH2
        REQUIRE(achse->selectedChannel() == 1);
        CHECK(mischart->currentIndex() == 0);
        Q_EMIT mischart->activated(static_cast<int>(MixMode::Maximum));
        CHECK(sitzung->composition().channels[1].clips[0].mixMode == MixMode::Maximum);
        CHECK(clipZeile->text().endsWith(QStringLiteral("Maximum")));
        CHECK(bus->undoDescription() == "Change blend mode");

        // --- Entf loescht den angeklickten Clip
        QKeyEvent entf(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        QCoreApplication::sendEvent(achse, &entf);
        CHECK(sitzung->composition().channels[1].clips.empty());
        CHECK(achse->selection() == nullptr);
        REQUIRE(bus->undo());
        CHECK(sitzung->composition().channels[1].clips.size() == 1);

        // --- Save schreibt in die geladene Datei; danach ist nichts mehr offen
        REQUIRE(sitzung->unsaved());
        speichern->click();
        CHECK_FALSE(sitzung->unsaved());
        CHECK(name->text() == QStringLiteral("probe.lvcomp"));
        Composition gelesen;
        REQUIRE(loadComposition(datei, gelesen));
        CHECK(gelesen.channels[0].clips[0].endMs == 27000);
        CHECK(gelesen.channels[1].clips[0].mixMode == MixMode::Maximum);

        // --- das Ende (Befund Patrik S95): es folgt dem letzten Clip, bis „Fixed end" gesetzt ist
        auto* endeFest = panel.findChild<QCheckBox*>(QStringLiteral("composerFixedEnd"));
        auto* endeZeit = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerEndTime"));
        REQUIRE(endeFest != nullptr);
        REQUIRE(endeZeit != nullptr);
        CHECK(endeFest->isEnabled());
        CHECK_FALSE(endeFest->isChecked());
        CHECK_FALSE(endeZeit->isEnabled());
        CHECK(endeZeit->value() == doctest::Approx(60.0));
        zug(60000, 50000, 0, Qt::NoModifier, -3);  // die rechte Kante des letzten Clips hinein
        CHECK(ch1()[1].endMs == 50000);
        CHECK(sitzung->lengthMs() == 52000);  // jetzt endet der Clip in CH2 zuletzt
        CHECK(endeZeit->value() == doctest::Approx(52.0));
        endeFest->click();  // fest: an der heutigen Stelle
        CHECK(sitzung->composition().lengthMs == 52000);
        CHECK(endeZeit->isEnabled());
        endeZeit->setValue(70.0);
        CHECK(sitzung->lengthMs() == 70000);
        zug(50000, 40000, 0, Qt::NoModifier, -3);  // der Clip wird kuerzer — das feste Ende bleibt
        CHECK(ch1()[1].endMs == 40000);
        CHECK(sitzung->lengthMs() == 70000);
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !bild.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(bild + QStringLiteral(".ende.png")));
        }
        endeFest->click();  // wieder folgen
        CHECK(sitzung->composition().lengthMs == 0);
        CHECK(sitzung->lengthMs() == 52000);
        CHECK_FALSE(endeZeit->isEnabled());
        for (int i = 0; i < 5; ++i) REQUIRE(bus->undo());  // folgen, kuerzer, 70 s, fest, Kante
        CHECK(ch1()[1].endMs == 60000);
        CHECK(sitzung->lengthMs() == 60000);
        CHECK_FALSE(endeFest->isChecked());
        CHECK_FALSE(sitzung->unsaved());

        // --- die Schleife der Komposition (S99): Loop overlap und Songs overlap themselves
        //     gehoeren zur Komposition, laufen ueber Undo, und die Zeitachse zeigt die Fenster
        {
            auto* ueberlappung = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerLoopOverlap"));
            auto* songsDoppelt = panel.findChild<QCheckBox*>(QStringLiteral("composerSongsTwice"));
            auto* achse = panel.findChild<Timeline*>();
            REQUIRE(ueberlappung != nullptr);
            REQUIRE(songsDoppelt != nullptr);
            REQUIRE(achse != nullptr);
            CHECK(ueberlappung->isEnabled());  // Edit ist an
            CHECK(ueberlappung->value() == doctest::Approx(0.0));
            CHECK(songsDoppelt->isChecked());
            ueberlappung->setValue(12.5);
            CHECK(sitzung->composition().overlapMs == 12500);
            CHECK(sitzung->composition().roundTripMs() == 47500);
            CHECK(sitzung->unsaved());
            songsDoppelt->click();
            CHECK_FALSE(sitzung->composition().songsOverlap);
            auto* bilderDoppelt = panel.findChild<QCheckBox*>(QStringLiteral("composerVisualsTwice"));
            REQUIRE(bilderDoppelt != nullptr);
            CHECK(bilderDoppelt->isEnabled());
            CHECK_FALSE(bilderDoppelt->isChecked());  // Vorgabe aus
            bilderDoppelt->click();
            CHECK(sitzung->composition().visualsOverlap);
            REQUIRE(bus->undo());
            CHECK_FALSE(sitzung->composition().visualsOverlap);
            CHECK_FALSE(bilderDoppelt->isChecked());
            // der Haken Limiter (G4b a, S127): in derselben Zeile, Vorgabe an, ein Undo-Schritt
            auto* limiter = panel.findChild<QCheckBox*>(QStringLiteral("composerLimiter"));
            REQUIRE(limiter != nullptr);
            CHECK(limiter->isEnabled());
            CHECK(limiter->isChecked());
            CHECK(limiter->isVisible());
            CHECK(limiter->parentWidget() == bilderDoppelt->parentWidget());
            limiter->click();
            CHECK_FALSE(sitzung->composition().limiter);
            CHECK(bus->undoDescription() == "Turn off limiter");
            if (const QString bild = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !bild.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(panel.grab().save(bild + QStringLiteral(".limiter.png")));
            }
            REQUIRE(bus->undo());
            CHECK(sitzung->composition().limiter);
            CHECK(limiter->isChecked());
            // die Zeitachse hat die geaenderte Komposition, und sie kennt den Schalter Loop
            const bool schleifeVorher = sitzung->loop();
            sitzung->setLoop(true);
            QCoreApplication::processEvents();
            QThread::msleep(80);  // ein Takt des Panels
            QCoreApplication::processEvents();
            CHECK(achse->loop());
            CHECK(achse->secondPositionMs() == -1);  // die Uhr steht vorn: kein Ende, das hineinspielt
            // die Blende der ganzen Komposition: zwei Felder, ueber Undo, Keile im Lineal
            auto* einblende = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerFadeIn"));
            auto* ausblende = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerFadeOut"));
            REQUIRE(einblende != nullptr);
            REQUIRE(ausblende != nullptr);
            CHECK(einblende->isEnabled());
            CHECK(einblende->value() == doctest::Approx(0.0));
            einblende->setValue(6.0);
            ausblende->setValue(9.0);
            CHECK(sitzung->composition().fadeInMs == 6000);
            CHECK(sitzung->composition().fadeOutMs == 9000);
            CHECK(sitzung->composition().fadeAt(3000) == doctest::Approx(0.5));
            if (const QString bild = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !bild.isEmpty())
            {
                // fuer das Bild die zweite Marke von Hand: so sieht das Fenster im Lauf aus
                achse->setPosition(4000);
                achse->setLoop(true, 51500);
                CHECK(panel.grab().save(bild + QStringLiteral(".schleife.png")));
            }
            sitzung->setLoop(schleifeVorher);
            // Undo nimmt alles zurueck, die Felder folgen
            REQUIRE(bus->undo());
            CHECK(sitzung->composition().fadeOutMs == 0);
            CHECK(ausblende->value() == doctest::Approx(0.0));
            REQUIRE(bus->undo());
            CHECK(sitzung->composition().fadeInMs == 0);
            CHECK(einblende->value() == doctest::Approx(0.0));
            REQUIRE(bus->undo());
            CHECK(sitzung->composition().songsOverlap);
            CHECK(songsDoppelt->isChecked());
            REQUIRE(bus->undo());
            CHECK(sitzung->composition().overlapMs == 0);
            CHECK(ueberlappung->value() == doctest::Approx(0.0));
            CHECK_FALSE(sitzung->unsaved());
            // ohne Edit sind die Felder gesperrt
            edit->click();
            CHECK_FALSE(ueberlappung->isEnabled());
            CHECK_FALSE(songsDoppelt->isEnabled());
            edit->click();
            CHECK(ueberlappung->isEnabled());
        }

        // --- die Pegelkurve der ganzen Komposition (S100, Entscheid Patrik F7 c): die Zeile
        //     MASTER unter dem Lineal — anklickbar wie ein Clip, mit Griffen, Stuecken an
        //     fester Zeit und dem Curve Editor; alles ueber Undo
        {
            const int master = Timeline::kMaster;
            const auto ziehPunkt = [&](QPoint a, QPoint b) {
                QMouseEvent druck(QEvent::MouseButtonPress, QPointF(a), QPointF(achse->mapToGlobal(a)),
                                  Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
                QCoreApplication::sendEvent(achse, &druck);
                for (int i = 1; i <= 4; ++i)
                {
                    const QPoint m = a + (b - a) * i / 4;
                    QMouseEvent bewegt(QEvent::MouseMove, QPointF(m), QPointF(achse->mapToGlobal(m)),
                                       Qt::NoButton, Qt::LeftButton, Qt::AltModifier);  // Alt: ohne Einrasten
                    QCoreApplication::sendEvent(achse, &bewegt);
                }
                QMouseEvent los(QEvent::MouseButtonRelease, QPointF(b), QPointF(achse->mapToGlobal(b)),
                                Qt::LeftButton, Qt::NoButton, Qt::AltModifier);
                QCoreApplication::sendEvent(achse, &los);
            };
            auto* einblende = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerFadeIn"));
            REQUIRE(einblende != nullptr);
            REQUIRE_FALSE(sitzung->composition().hasCurve());
            const int kanalZeileVorher = achse->yOfRow(0);
            CHECK(kanalZeileVorher > Timeline::kChannelsTop);  // die Kanaele beginnen unter der Zeile MASTER

            // ein Klick in die Zeile waehlt die Kurve — keinen Clip eines Kanals
            const QPoint mitte(achse->xOf(30000), achse->yOfRow(Timeline::rowOf(Timeline::kMaster)));  // MASTER, die oberste der drei
            ziehPunkt(mitte, mitte);
            CHECK(achse->isTotalSelected());
            REQUIRE(achse->selection() != nullptr);
            CHECK(achse->selection()->durationMs() == 60000);
            CHECK_FALSE(mischart->isEnabled());
            CHECK_FALSE(achse->copy());  // sie ist kein Clip
            QKeyEvent entf(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
            QCoreApplication::sendEvent(achse, &entf);  // Entf loescht nichts
            CHECK(sitzung->lengthMs() == 60000);
            CHECK_FALSE(sitzung->unsaved());
            CHECK(achse->fadeHandle(master, 0, true).x() >= 0);  // der Griff sitzt am Anfang, auch ohne Blende

            // das Feld Fade in: der Griff der Blende steht in der Zeile bei 6 s
            einblende->setValue(6.0);
            const QPoint griff = achse->fadeHandle(master, 0, true);
            REQUIRE(griff.x() >= 0);
            CHECK(std::abs(griff.x() - achse->xOf(6000)) <= 1);
            CHECK(griff.y() < Timeline::kChannelsTop);
            CHECK(griff.y() > Timeline::kRulerHeight);
            // am Griff ziehen: die Dauer folgt, das Feld auch
            ziehPunkt(griff, QPoint(achse->xOf(12000), griff.y()));
            CHECK(std::llabs(sitzung->composition().fadeInMs - 12000) <= 400);
            CHECK(einblende->value() == doctest::Approx(sitzung->composition().fadeInMs / 1000.0).epsilon(0.02));
            CHECK(achse->isTotalSelected());
            // die Form (der Weg des Rechtsklicks)
            achse->setFadeShape(master, 0, true, CurveShape::SCurve);
            CHECK(sitzung->composition().fadeInShape.points.front().form == CurveShape::SCurve);

            // ein Stueck bei 30 s: es liegt an fester Zeit, der Curve Editor geht auf
            achse->addSegment(master, 0, 30000);
            REQUIRE(sitzung->composition().totalSegments.size() == 1);
            CHECK(sitzung->composition().totalSegments[0].centerMs == 30000);
            CHECK(sitzung->composition().fadeAt(30000) == doctest::Approx(0.0));
            CurveWindow* kurven = panel.curveWindow();
            REQUIRE(kurven != nullptr);
            CHECK(kurven->hasCurve());
            CHECK(kurven->part() == Part{PartKind::Segment, 0});
            // an der Raute ziehen: es wandert
            const QPoint raute = achse->segmentHandle(master, 0, 0, 0);
            REQUIRE(raute.x() >= 0);
            CHECK(raute.y() < Timeline::kChannelsTop);
            ziehPunkt(raute, QPoint(achse->xOf(40000), raute.y()));
            REQUIRE(sitzung->composition().totalSegments.size() == 1);
            CHECK(std::llabs(sitzung->composition().totalSegments[0].centerMs - 40000) <= 400);
            // der Curve Editor aendert die Kurve der Komposition, nicht die eines Clips
            REQUIRE(achse->selection() != nullptr);
            Clip ausEditor = *achse->selection();
            ausEditor.baseLevel = 0.5;
            Q_EMIT kurven->clipChanged(ausEditor, QStringLiteral("Change base level"));
            CHECK(sitzung->composition().baseLevel == doctest::Approx(0.5));
            CHECK(sitzung->composition().totalSegments.size() == 1);
            CHECK(std::llabs(sitzung->composition().totalSegments[0].centerMs - 40000) <= 400);
            CHECK(ch1()[1].baseLevel == doctest::Approx(1.0));
            if (const QString bild = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !bild.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(panel.grab().save(bild + QStringLiteral(".master.png")));
            }
            // das Stueck loeschen
            achse->removeSegment(master, 0, 0);
            CHECK(sitzung->composition().totalSegments.empty());
            // Undo nimmt alles zurueck: sieben Schritte
            for (int i = 0; i < 7; ++i) REQUIRE(bus->undo());
            CHECK_FALSE(sitzung->composition().hasCurve());
            CHECK(einblende->value() == doctest::Approx(0.0));
            CHECK_FALSE(sitzung->unsaved());
            kurven->close();

            // die rechte Kante der Zeile (Wunsch Patrik S100): bei Fixed end das Ende ziehen —
            // ohne Fixed end folgt das Ende dem letzten Clip, die Kante laesst sich nicht ziehen
            const auto kante = [&] {
                return QPoint(achse->xOf(sitzung->lengthMs()) - 2, achse->yOfRow(Timeline::rowOf(Timeline::kMaster)) + 6);
            };
            ziehPunkt(kante(), QPoint(achse->xOf(70000), kante().y()));
            CHECK(sitzung->composition().lengthMs == 0);
            CHECK(sitzung->lengthMs() == 60000);
            CHECK_FALSE(sitzung->unsaved());
            auto* fest = panel.findChild<QCheckBox*>(QStringLiteral("composerFixedEnd"));
            auto* zeit = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerEndTime"));
            REQUIRE(fest != nullptr);
            REQUIRE(zeit != nullptr);
            fest->click();
            REQUIRE(sitzung->composition().lengthMs == 60000);
            ziehPunkt(kante(), QPoint(achse->xOf(70000), kante().y()));
            CHECK(std::llabs(sitzung->lengthMs() - 70000) <= 400);
            CHECK(zeit->value() == doctest::Approx(sitzung->lengthMs() / 1000.0).epsilon(0.02));
            CHECK(achse->isTotalSelected());
            REQUIRE(bus->undo());  // das Ziehen
            CHECK(sitzung->lengthMs() == 60000);
            REQUIRE(bus->undo());  // Fixed end
            CHECK(sitzung->composition().lengthMs == 0);
            CHECK_FALSE(sitzung->unsaved());

            // --- S101 (Entscheid Patrik AM1: a): unter MASTER die Zeilen VISUAL und AUDIO —
            //     dieselben Wege, je eine eigene Kurve
            CHECK(achse->yOfRow(Timeline::rowOf(Timeline::kMaster)) < achse->yOfRow(Timeline::rowOf(Timeline::kMasterVisual)));
            CHECK(achse->yOfRow(Timeline::rowOf(Timeline::kMasterVisual)) < achse->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)));
            CHECK(achse->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)) < Timeline::kChannelsTop);
            const QPoint tonMitte(achse->xOf(30000), achse->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)));
            ziehPunkt(tonMitte, tonMitte);
            CHECK(achse->isTotalSelected());
            CHECK(achse->selectedMasterKind() == MasterArt::Audio);
            REQUIRE(achse->selection() != nullptr);
            CHECK(achse->selection()->durationMs() == 60000);
            CHECK_FALSE(achse->copy());
            // ein Stueck im Audio-Master: der Ton faellt dort weg, das Bild nicht
            achse->addSegment(Timeline::kMasterAudio, 0, 30000);
            REQUIRE(sitzung->composition().audioCurve.pieces.size() == 1);
            CHECK(sitzung->composition().audioCurve.pieces[0].centerMs == 30000);
            CHECK(sitzung->composition().audioLevelAt(30000) == doctest::Approx(0.0));
            CHECK(sitzung->composition().visualLevelAt(30000) == doctest::Approx(1.0));
            CHECK(sitzung->composition().totalSegments.empty());
            // der Griff der Einblendung im Visual-Master: ziehen macht eine Blende nur fuers Bild
            const QPoint bildMitte(achse->xOf(30000), achse->yOfRow(Timeline::rowOf(Timeline::kMasterVisual)));
            ziehPunkt(bildMitte, bildMitte);
            CHECK(achse->selectedMasterKind() == MasterArt::Image);
            const QPoint bildGriff = achse->fadeHandle(Timeline::kMasterVisual, 0, true);
            REQUIRE(bildGriff.x() >= 0);
            CHECK(bildGriff.y() > achse->yOfRow(Timeline::rowOf(Timeline::kMaster)));
            CHECK(bildGriff.y() < achse->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)));
            ziehPunkt(bildGriff, QPoint(achse->xOf(10000), bildGriff.y()));
            CHECK(std::llabs(sitzung->composition().visualCurve.fadeInMs - 10000) <= 400);
            CHECK(sitzung->composition().fadeInMs == 0);
            CHECK(sitzung->composition().audioCurve.fadeInMs == 0);
            CHECK(einblende->value() == doctest::Approx(0.0));  // das Feld Fade in gehoert MASTER
            // das feste Ende laesst sich nur an MASTER ziehen
            fest->click();
            const QPoint tonKante(achse->xOf(sitzung->lengthMs()) - 2, achse->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)) + 4);
            ziehPunkt(tonKante, QPoint(achse->xOf(70000), tonKante.y()));
            CHECK(sitzung->lengthMs() == 60000);
            REQUIRE(bus->undo());  // Fixed end
            if (const QString bild = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !bild.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(panel.grab().save(bild + QStringLiteral(".master3.png")));
            }
            REQUIRE(bus->undo());  // die Blende im Bild
            REQUIRE(bus->undo());  // das Stueck im Ton
            CHECK_FALSE(sitzung->composition().hasCurve(MasterArt::Image));
            CHECK_FALSE(sitzung->composition().hasCurve(MasterArt::Audio));
            CHECK_FALSE(sitzung->unsaved());

            // --- S101 (Entscheid Patrik KS1: a): die vierte Zeile, KARAOKE — und der Haken
            const int zeileKaraoke = Timeline::rowOf(Timeline::kMasterKaraoke);
            CHECK(zeileKaraoke == -1);  // die unterste der Master-Zeilen
            CHECK(Timeline::rowOf(Timeline::kMaster) == -Timeline::kMasterRows);
            CHECK(achse->yOfRow(Timeline::rowOf(Timeline::kMasterAudio)) < achse->yOfRow(zeileKaraoke));
            CHECK(achse->yOfRow(zeileKaraoke) < Timeline::kChannelsTop);
            const QPoint karaokeMitte(achse->xOf(30000), achse->yOfRow(zeileKaraoke));
            ziehPunkt(karaokeMitte, karaokeMitte);
            CHECK(achse->selectedMasterKind() == MasterArt::Karaoke);
            achse->addSegment(Timeline::kMasterKaraoke, 0, 30000);
            REQUIRE(sitzung->composition().karaokeCurve.pieces.size() == 1);
            CHECK(sitzung->composition().karaokeLevelAt(30000) == doctest::Approx(0.0));
            CHECK(sitzung->composition().karaokeLevelAt(10000) == doctest::Approx(1.0));
            CHECK(sitzung->composition().visualLevelAt(30000) == doctest::Approx(1.0));
            CHECK(sitzung->composition().audioLevelAt(30000) == doctest::Approx(1.0));
            REQUIRE(bus->undo());
            CHECK_FALSE(sitzung->composition().hasCurve(MasterArt::Karaoke));
            // der Haken Karaoke schaltet die Ebene (der Weg des Panels Karaoke). Dass er
            // dessen Haken folgt, prueft der Fall „Karaoke im Composer" in test_PaletteUi.cpp —
            // hier gibt es keinen Ereignis-Bus.
            auto* karaoke = panel.findChild<QCheckBox*>(QStringLiteral("composerKaraoke"));
            REQUIRE(karaoke != nullptr);
            const bool warAn = MultiEffectVisualizer::karaokeLayer();
            CHECK(karaoke->isChecked() == warAn);
            karaoke->click();
            CHECK(MultiEffectVisualizer::karaokeLayer() == !warAn);
            karaoke->click();
            CHECK(MultiEffectVisualizer::karaokeLayer() == warAn);
            QSettings().remove(QStringLiteral("karaoke/enabled"));
            if (CurveWindow* offen = panel.curveWindow()) offen->close();
        }

        // --- Kanalfarben (S100, Entscheid Patrik K1 b): die geladene Datei hat ihre Farben
        //     bekommen, ohne als geaendert zu gelten; setzen und zuruecksetzen ueber Undo
        {
            REQUIRE_FALSE(sitzung->unsaved());
            const std::int32_t vorher = sitzung->composition().channels[0].color;
            CHECK(vorher == seriesColor(sitzung->composition().channels[0].art, 0));
            achse->colorChannel(0, 0x20C040);
            CHECK(sitzung->composition().channels[0].color == 0x20C040);
            CHECK(sitzung->unsaved());
            achse->colorChannel(0, 0x20C040);  // dieselbe noch einmal: kein Schritt
            achse->colorChannel(0, -1);        // zurueck auf die Reihe
            CHECK(sitzung->composition().channels[0].color == vorher);
            REQUIRE(bus->undo());
            CHECK(sitzung->composition().channels[0].color == 0x20C040);
            REQUIRE(bus->undo());
            CHECK(sitzung->composition().channels[0].color == vorher);
            CHECK_FALSE(sitzung->unsaved());
        }

        // --- Kanaele verschieben (S100, Entscheid Patrik V1 a): per Aufruf (der Weg des
        //     Rechtsklicks) und durch Ziehen am Kanalnamen; die Auswahl folgt ihrem Kanal
        {
            const auto namen = [&] {
                QStringList alle;
                for (const Channel& k : sitzung->composition().channels) alle << k.name;
                return alle;
            };
            achse->addChannel();  // damit es sicher zwei gibt
            const QStringList vorher = namen();
            const int letzter = static_cast<int>(vorher.size()) - 1;
            REQUIRE(letzter >= 1);
            zug(10000, 10000, 0);  // ein Klick auf den ersten Clip von CH1
            REQUIRE(achse->selectedChannel() == 0);
            const int clipVorher = achse->selectedClip();
            REQUIRE(clipVorher >= 0);
            const QString dateiVorher = achse->selection()->file;

            achse->shiftChannel(0, letzter);
            QStringList erwartet = vorher;
            erwartet.move(0, letzter);
            CHECK(namen() == erwartet);
            CHECK(achse->selectedChannel() == letzter);  // die Auswahl ist mitgegangen
            CHECK(achse->selectedClip() == clipVorher);
            REQUIRE(achse->selection() != nullptr);
            CHECK(achse->selection()->file == dateiVorher);
            achse->shiftChannel(0, 0);    // derselbe Platz: kein Schritt
            achse->shiftChannel(0, 99);   // einen solchen Platz gibt es nicht
            CHECK(namen() == erwartet);
            REQUIRE(bus->undo());
            CHECK(namen() == vorher);

            // am Namen ziehen: von der ersten auf die letzte Zeile
            zug(0, 0, 0, Qt::NoModifier, -50, letzter);
            CHECK(namen() == erwartet);
            // und zurueck nach oben
            zug(0, 0, letzter, Qt::NoModifier, -50, 0);
            CHECK(namen() == vorher);
            // ein Klick auf den Namen ohne Bewegung verschiebt nichts
            zug(0, 0, 0, Qt::NoModifier, -50, 0);
            CHECK(namen() == vorher);
            for (int i = 0; i < 3; ++i) REQUIRE(bus->undo());  // zurueck, hin, der neue Kanal
            CHECK_FALSE(sitzung->unsaved());

            // nach Art ordnen (Entscheid Patrik S1 a): ein Audio-Kanal nach oben gelegt,
            // dann „Visuals first" — die Auswahl folgt, die Bild-Kanaele bleiben untereinander
            achse->addAudioChannel();
            const int ton = static_cast<int>(sitzung->composition().channels.size()) - 1;
            achse->shiftChannel(ton, 0);
            REQUIRE(sitzung->composition().channels[0].art == ChannelKind::Audio);
            const QStringList gemischt = namen();
            zug(10000, 10000, 1);  // derselbe Clip, jetzt eine Zeile tiefer (der Klick auf den Namen hatte die Auswahl geloest)
            REQUIRE(achse->selectedChannel() == 1);
            achse->sortChannels(true);
            QStringList sortiert = gemischt;
            sortiert.move(0, ton);
            CHECK(namen() == sortiert);
            CHECK(achse->selectedChannel() == 0);
            REQUIRE(achse->selection() != nullptr);
            CHECK(achse->selection()->file == dateiVorher);
            achse->sortChannels(true);  // liegt schon so: kein Schritt
            REQUIRE(bus->undo());
            CHECK(namen() == gemischt);
            for (int i = 0; i < 2; ++i) REQUIRE(bus->undo());  // das Verschieben, der Audio-Kanal
            CHECK_FALSE(sitzung->unsaved());
        }

        // --- eine andere Ladung: die alten Undo-Schritte tun nichts mehr
        REQUIRE(sitzung->load(datei));
        REQUIRE(bus->canUndo());
        (void)bus->undo();
        CHECK(ch1()[0].endMs == 27000);
        CHECK_FALSE(sitzung->unsaved());

        // --- Edit aus: wieder gesperrt
        edit->click();
        zug(10000, 15000, 0);
        CHECK(ch1()[0].startMs == 5000);
        CHECK_FALSE(sitzung->unsaved());
    }

    TEST_CASE("C3b Panel: eine neue Komposition, Presets hineinziehen, Kanaele anlegen und verwalten")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blau = farbPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);

        // eine Kettendatei mit Host Switcher wird erkannt, eine ohne nicht
        {
            ChainNode root;
            root.params = ListParams{};
            ChainNode schalter;
            schalter.params = HostSwitcherParams{};
            root.children.push_back(std::move(schalter));
            const QString mit = dir.filePath(QStringLiteral("Wechsler.lvfx"));
            REQUIRE(saveChainToFile(root, mit));
            CHECK(ComposerPanel::hasHostSwitcher(mit));
            CHECK_FALSE(ComposerPanel::hasHostSwitcher(rot));
            CHECK_FALSE(ComposerPanel::hasHostSwitcher(dir.filePath(QStringLiteral("fehlt.lvfx"))));
            CHECK_FALSE(ComposerPanel::hasHostSwitcher(dir.filePath(QStringLiteral("etwas.avs"))));
        }

        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>(
            [](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = dienste.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);
        VisualizerWidget widget(dienste);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testfenster::platziere(widget);
        widget.show();
        if (!widget.hasVisualizer() || !warte([&] { return widget.isVisible(); }))
        {
            MESSAGE("Kein Visualizer oder kein sichtbares Fenster (Headless?) — uebersprungen");
            return;
        }

        ComposerPanel panel(dienste);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 300);
        testfenster::platziere(panel);
        panel.show();
        REQUIRE(warte([&] { return panel.timeline()->width() > 400; }));
        Session* sitzung = panel.session();
        Timeline* achse = panel.timeline();
        auto* edit = panel.findChild<QCheckBox*>(QStringLiteral("composerEdit"));
        auto* name = panel.findChild<QLabel*>(QStringLiteral("composerDatei"));
        auto* speichern = panel.findChild<QPushButton*>(QStringLiteral("composerSave"));
        auto* clipZeile = panel.findChild<QLabel*>(QStringLiteral("composerClip"));
        REQUIRE(panel.findChild<QPushButton*>(QStringLiteral("composerNew")) != nullptr);
        REQUIRE(panel.findChild<QPushButton*>(QStringLiteral("composerLoad")) != nullptr);
        REQUIRE(edit != nullptr);
        REQUIRE(name != nullptr);
        REQUIRE(speichern != nullptr);
        REQUIRE(clipZeile != nullptr);
        const auto kanaele = [&]() -> const std::vector<Channel>& { return sitzung->composition().channels; };

        // --- neu: ein leerer Kanal, noch ohne Datei; die Achse zeigt 30 s
        sitzung->fresh();
        CHECK(sitzung->loaded());
        CHECK(sitzung->file().isEmpty());
        CHECK_FALSE(sitzung->unsaved());
        CHECK_FALSE(sitzung->save());  // ohne Datei geht nur „Save As"
        REQUIRE(kanaele().size() == 1);
        CHECK(kanaele()[0].name == QStringLiteral("CH1"));
        CHECK(name->text() == QStringLiteral("untitled"));
        CHECK(speichern->isEnabled());
        CHECK(Timeline::displayLength(sitzung->composition()) == 30000);
        CHECK(achse->xOf(30000) == achse->width() - Timeline::kBorder);

        // --- ohne Edit faellt nichts hinein
        CHECK_FALSE(achse->dropFiles(QPoint(achse->xOf(5000), achse->yOfRow(0)), {rot}));
        CHECK(kanaele()[0].clips.empty());

        // --- Edit an: ein Preset hineinziehen — 20 s lang, auf dem Raster
        edit->click();
        REQUIRE(achse->edit());
        REQUIRE(achse->dropFiles(QPoint(achse->xOf(5200), achse->yOfRow(0)), {rot}));
        REQUIRE(kanaele()[0].clips.size() == 1);
        CHECK(kanaele()[0].clips[0].file == rot);
        CHECK(kanaele()[0].clips[0].startMs == 5000);
        CHECK(kanaele()[0].clips[0].endMs == 25000);
        CHECK(sitzung->lengthMs() == 25000);
        CHECK(sitzung->unsaved());
        CHECK(name->text() == QStringLiteral("untitled *"));
        CHECK(clipZeile->text().startsWith(QStringLiteral("CH1 · Rot.lvfx · 0:05.0 – 0:25.0")));
        CHECK(bus->undoDescription() == "Add clip");
        // im Lineal faellt nichts
        CHECK_FALSE(achse->dropFiles(QPoint(achse->xOf(1000), 5), {blau}));

        // --- C4: Ein- und Ausblenden an den Griffen oben im Clip, Form per Auswahl, Bézier-Anfasser
        {
            const auto zieh = [&](QPoint a, QPoint b) {
                QMouseEvent druck(QEvent::MouseButtonPress, QPointF(a), QPointF(achse->mapToGlobal(a)),
                                  Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(achse, &druck);
                for (int i = 1; i <= 4; ++i)
                {
                    const QPoint m = a + (b - a) * i / 4;
                    QMouseEvent bewegt(QEvent::MouseMove, QPointF(m), QPointF(achse->mapToGlobal(m)),
                                       Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                    QCoreApplication::sendEvent(achse, &bewegt);
                }
                QMouseEvent los(QEvent::MouseButtonRelease, QPointF(b), QPointF(achse->mapToGlobal(b)),
                                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QCoreApplication::sendEvent(achse, &los);
            };
            const auto derClip = [&]() -> const VisualClip& { return kanaele()[0].clips[0]; };
            Fades b;
            REQUIRE(readFades(derClip(), b));
            CHECK(b.fadeInMs == 0);
            CHECK(b.fadeOutMs == 0);
            CHECK(achse->bezierHandle(0, 0, true, 0) == QPoint(-1, -1));  // keine Bézier-Blende

            // der Griff der Einblendung sitzt oben links; nach rechts gezogen: 3 s Einblendung
            const QPoint ein = achse->fadeHandle(0, 0, true);
            REQUIRE(ein.x() >= 0);
            zieh(ein, QPoint(achse->xOf(8000), ein.y()));
            REQUIRE(readFades(derClip(), b));
            CHECK(b.fadeInMs == 3000);
            CHECK(b.fadeOutMs == 0);
            CHECK(derClip().levelAt(1500) == doctest::Approx(0.5));
            CHECK(derClip().startMs == 5000);  // der Clip selbst blieb, wo er war
            CHECK(derClip().endMs == 25000);
            CHECK(bus->undoDescription() == "Change fade");
            // der Griff der Ausblendung oben rechts; nach links gezogen: 5 s Ausblendung
            const QPoint aus = achse->fadeHandle(0, 0, false);
            zieh(aus, QPoint(achse->xOf(20000), aus.y()));
            REQUIRE(readFades(derClip(), b));
            CHECK(b.fadeInMs == 3000);
            CHECK(b.fadeOutMs == 5000);
            CHECK(derClip().levelAt(17500) == doctest::Approx(0.5));

            // die Form: Bézier — die Vorgabe ist eine weiche S-Kurve
            achse->setFadeShape(0, 0, true, CurveShape::Bezier);
            REQUIRE(readFades(derClip(), b));
            CHECK(b.fadeInShape == CurveShape::Bezier);
            CHECK(b.fadeOutShape == CurveShape::Linear);
            CHECK(derClip().levelAt(1500) == doctest::Approx(0.5).epsilon(0.02));
            CHECK(derClip().levelAt(600) < 0.15);
            CHECK(bus->undoDescription() == "Change fade shape");
            // der erste Anfasser nach oben links gezogen: die Kurve steigt sofort steil
            const QPoint a1 = achse->bezierHandle(0, 0, true, 0);
            REQUIRE(a1.x() >= 0);
            zieh(a1, QPoint(achse->xOf(5000) + 1, achse->yOfRow(0) - Timeline::kRowHeight / 2 + 5));
            REQUIRE(readFades(derClip(), b));
            CHECK(b.fadeInBezier[0] < 0.1);
            CHECK(b.fadeInBezier[1] > 0.8);
            CHECK(derClip().levelAt(600) > 0.3);
            // eine Blende der Laenge null bekommt mit der Form zwei Sekunden
            achse->setFadeShape(0, 0, false, CurveShape::SCurve);
            REQUIRE(readFades(derClip(), b));
            CHECK(b.fadeOutMs == 5000);  // sie hatte schon eine Laenge: bleibt
            CHECK(b.fadeOutShape == CurveShape::SCurve);

            if (const QString bild = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !bild.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(panel.grab().save(bild + QStringLiteral(".blenden.png")));
            }
            // gespeichert und gelesen: Form und Anfasser bleiben
            const QString probe = dir.filePath(QStringLiteral("blenden.lvcomp"));
            REQUIRE(saveComposition(sitzung->composition(), probe));
            Composition gelesen;
            REQUIRE(loadComposition(probe, gelesen));
            Fades g;
            REQUIRE(readFades(gelesen.channels[0].clips[0], g));
            CHECK(g.fadeInShape == CurveShape::Bezier);
            CHECK(g.fadeInBezier[1] == doctest::Approx(b.fadeInBezier[1]));
            CHECK(g.fadeOutShape == CurveShape::SCurve);
        }

        // --- C4 Teil 2: der Curve Editor — Punkte, Presets, Dauer, Grundpegel, Stuecke
        {
            QTemporaryDir presetDir;
            REQUIRE(presetDir.isValid());
            formpresets::setRootForTests(presetDir.path());
            const struct Zurueck
            {
                ~Zurueck() { formpresets::setRootForTests({}); }
            } zurueck;
            const auto zieh = [](QWidget* w, QPoint a, QPoint b) {
                QMouseEvent druck(QEvent::MouseButtonPress, QPointF(a), QPointF(w->mapToGlobal(a)),
                                  Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(w, &druck);
                for (int i = 1; i <= 4; ++i)
                {
                    const QPoint m = a + (b - a) * i / 4;
                    QMouseEvent bewegt(QEvent::MouseMove, QPointF(m), QPointF(w->mapToGlobal(m)),
                                       Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                    QCoreApplication::sendEvent(w, &bewegt);
                }
                QMouseEvent los(QEvent::MouseButtonRelease, QPointF(b), QPointF(w->mapToGlobal(b)),
                                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QCoreApplication::sendEvent(w, &los);
            };
            const auto doppelklick = [](QWidget* w, QPoint ort) {
                QMouseEvent doppel(QEvent::MouseButtonDblClick, QPointF(ort), QPointF(w->mapToGlobal(ort)),
                                   Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(w, &doppel);
            };
            const auto derClip = [&]() -> const VisualClip& { return kanaele()[0].clips[0]; };
            CHECK(panel.curveWindow() == nullptr);  // das Fenster entsteht erst mit der ersten Kurve

            // Doppelklick in die Einblendung (1 s nach Clip-Anfang) oeffnet ihre Kurve
            doppelklick(achse, QPoint(achse->xOf(6000), achse->yOfRow(0) + 6));
            CurveWindow* fenster = panel.curveWindow();
            REQUIRE(fenster != nullptr);
            testfenster::platziere(*fenster);
            CHECK(fenster->isVisible());
            REQUIRE(fenster->hasCurve());
            CHECK(fenster->part() == Part{PartKind::In, -1});
            ShapeCanvas* flaeche = fenster->area();
            REQUIRE(warte([&] { return flaeche->width() > 150 && flaeche->height() > 100; }));
            REQUIRE(flaeche->form().points.size() == 2);
            CHECK(flaeche->form().points[0].form == CurveShape::Bezier);
            auto* titel = fenster->findChild<QLabel*>(QStringLiteral("curveTitle"));
            auto* presets = fenster->findChild<QComboBox*>(QStringLiteral("curvePreset"));
            auto* dauer = fenster->findChild<QDoubleSpinBox*>(QStringLiteral("curveDuration"));
            auto* lage = fenster->findChild<QDoubleSpinBox*>(QStringLiteral("curvePosition"));
            auto* gekippt = fenster->findChild<QCheckBox*>(QStringLiteral("curveFlipped"));
            auto* grund = fenster->findChild<QDoubleSpinBox*>(QStringLiteral("curveBase"));
            auto* jetzt = fenster->findChild<QLabel*>(QStringLiteral("curveNow"));
            auto* ansicht = fenster->findChild<QLabel*>(QStringLiteral("curveView"));
            REQUIRE(ansicht != nullptr);
            REQUIRE(titel != nullptr);
            REQUIRE(presets != nullptr);
            REQUIRE(dauer != nullptr);
            REQUIRE(lage != nullptr);
            REQUIRE(gekippt != nullptr);
            REQUIRE(grund != nullptr);
            REQUIRE(jetzt != nullptr);
            CHECK(titel->text() == QStringLiteral("Fade in — Rot"));
            CHECK(dauer->value() == doctest::Approx(3.0));
            CHECK_FALSE(lage->isVisible());  // Lage und Flipped gibt es nur am Stueck

            // ein Punkt dazu: die Blende hat zwei Abschnitte — ueber Undo, das Fenster zeigt den Stand
            flaeche->insertPoint(0.5, 0.9);
            REQUIRE(derClip().in.form.points.size() == 3);
            CHECK(derClip().in.form.points[1].y == doctest::Approx(0.9));
            CHECK(derClip().levelAt(1500) == doctest::Approx(0.9));
            CHECK(bus->undoDescription() == "Add curve point");
            CHECK(flaeche->form().points.size() == 3);
            CHECK(flaeche->selectedPoint() == 1);
            // die Laenge laesst sich auf der Zeitachse weiter ziehen, Anfasser gibt es dort keine mehr
            CHECK(achse->fadeHandle(0, 0, true).x() >= 0);
            CHECK(achse->bezierHandle(0, 0, true, 0) == QPoint(-1, -1));
            zieh(achse, achse->fadeHandle(0, 0, true),
                 QPoint(achse->xOf(9000), achse->fadeHandle(0, 0, true).y()));
            CHECK(derClip().in.durationMs == 4000);
            CHECK(derClip().in.form.points.size() == 3);  // die Form blieb
            REQUIRE(bus->undo());
            CHECK(derClip().in.durationMs == 3000);

            // den Punkt mit der Maus ziehen: nach links unten
            zieh(flaeche, flaeche->pointPlace(1), flaeche->placeOf(0.25, 0.5));
            CHECK(derClip().in.form.points[1].x == doctest::Approx(0.25).epsilon(0.03));
            CHECK(derClip().in.form.points[1].y == doctest::Approx(0.5).epsilon(0.03));
            CHECK(bus->undoDescription() == "Move curve point");
            // die Enden einer Blende bleiben, wo sie sind
            zieh(flaeche, flaeche->pointPlace(0), flaeche->placeOf(0.2, 0.6));
            CHECK(derClip().in.form.points[0].y == doctest::Approx(0.0));
            CHECK(bus->undoDescription() == "Move curve point");
            // Doppelklick ins Leere setzt einen Punkt, Doppelklick auf ihn nimmt ihn weg
            doppelklick(flaeche, flaeche->placeOf(0.8, 0.2));
            REQUIRE(derClip().in.form.points.size() == 4);
            doppelklick(flaeche, flaeche->pointPlace(2));
            REQUIRE(derClip().in.form.points.size() == 3);
            CHECK(bus->undoDescription() == "Delete curve point");
            doppelklick(flaeche, flaeche->pointPlace(0));  // ein Ende bleibt
            CHECK(derClip().in.form.points.size() == 3);

            // Undo: Schritt fuer Schritt zurueck — das Fenster folgt
            REQUIRE(bus->undo());  // der Punkt bei 0.8 ist wieder da
            REQUIRE(bus->undo());  // ... und wieder weg
            REQUIRE(bus->undo());  // der gezogene Punkt liegt wieder bei 0.5 / 0.9
            CHECK(flaeche->form().points[1].x == doctest::Approx(0.5));
            REQUIRE(bus->undo());
            CHECK(derClip().in.form.points.size() == 2);
            CHECK(flaeche->form().points.size() == 2);

            // die Form eines Abschnitts
            flaeche->setSectionShape(0, CurveShape::EaseIn);
            CHECK(derClip().in.form.points[0].form == CurveShape::EaseIn);
            CHECK(bus->undoDescription() == "Change curve shape");

            // Presets: speichern, die Liste zeigt es als das geltende; aendern — „custom"; laden; loeschen
            CHECK(presets->count() == 1);
            REQUIRE(fenster->savePreset(QStringLiteral("Mein Anlauf")));
            REQUIRE(presets->count() == 2);
            CHECK(presets->currentText() == QStringLiteral("Mein Anlauf"));
            flaeche->setSectionShape(0, CurveShape::Linear);
            CHECK(presets->currentIndex() == 0);
            REQUIRE(fenster->loadPreset(QStringLiteral("mein anlauf")));
            CHECK(derClip().in.form.points[0].form == CurveShape::EaseIn);
            CHECK(derClip().in.durationMs == 3000);  // die Dauer gehoert nicht zum Preset
            CHECK(bus->undoDescription() == "Load curve preset");
            CHECK(presets->currentText() == QStringLiteral("Mein Anlauf"));
            CHECK_FALSE(fenster->loadPreset(QStringLiteral("gibt es nicht")));
            // ein Stueck-Preset gilt nicht fuer eine Blende
            REQUIRE(formpresets::save(QStringLiteral("Tal"), dip()));
            CHECK_FALSE(fenster->loadPreset(QStringLiteral("Tal")));
            REQUIRE(fenster->deletePreset(QStringLiteral("Mein Anlauf")));
            CHECK(presets->count() == 1);

            // dieselben Presets stehen im Rechtsklick-Menue der Zeitachse (hier: die Wahl daraus)
            REQUIRE(formpresets::save(QStringLiteral("Steil"), simpleFade(CurveShape::Exponential)));
            achse->setFadePreset(0, 0, true, QStringLiteral("Steil"));
            CHECK(derClip().in.form.points[0].form == CurveShape::Exponential);
            CHECK(derClip().in.durationMs == 3000);                            // die Dauer bleibt
            CHECK(derClip().out.form.points[0].form == CurveShape::SCurve);  // die andere Seite auch
            CHECK(bus->undoDescription() == "Change fade shape");
            CHECK(presets->currentText() == QStringLiteral("Steil"));  // der Curve Editor zeigt es
            {
                const auto schritte = bus->undoCount();
                achse->setFadePreset(0, 0, true, QStringLiteral("gibt es nicht"));
                achse->setFadePreset(0, 0, true, QStringLiteral("Tal"));  // ein Stueck-Preset
                CHECK(bus->undoCount() == schritte);
            }
            REQUIRE(bus->undo());
            CHECK(derClip().in.form.points[0].form == CurveShape::EaseIn);

            // die Dauer; zusammen laenger als der Clip: beide Zahlen, die eingestellte bleibt
            dauer->setValue(4.0);
            CHECK(derClip().in.durationMs == 4000);
            CHECK(bus->undoDescription() == "Change fade duration");
            CHECK(jetzt->text().isEmpty());
            dauer->setValue(18.0);  // 18 s + 5 s in einem Clip von 20 s
            CHECK(derClip().in.durationMs == 18000);
            CHECK(derClip().out.durationMs == 5000);
            CHECK(dauer->value() == doctest::Approx(18.0));
            CHECK(jetzt->text() == QStringLiteral("(now 15.65 s)"));
            // von Hand aendern: erst gilt der sichtbare Stand — die Ausblendung behaelt, was sie zeigt
            dauer->setValue(2.0);
            CHECK(derClip().in.durationMs == 2000);
            CHECK(derClip().out.durationMs == 4348);
            CHECK(jetzt->text().isEmpty());

            // der Grundpegel des Clips
            grund->setValue(50.0);
            CHECK(derClip().baseLevel == doctest::Approx(0.5));
            CHECK(derClip().levelAt(10000) == doctest::Approx(0.5));
            CHECK(derClip().levelAt(1000) == doctest::Approx(0.5 * curveValue(CurveShape::EaseIn, 0.5)));
            CHECK(bus->undoDescription() == "Change base level");

            // ein Stueck mitten im Clip: entsteht als Delle, das Fenster haengt daran
            achse->addSegment(0, 0, 10000);
            REQUIRE(derClip().pieces.size() == 1);
            CHECK(derClip().pieces[0].placement == doctest::Approx(0.5));
            CHECK(derClip().pieces[0].extentMs == kNewSegmentMs);
            CHECK(fenster->part() == Part{PartKind::Segment, 0});
            CHECK(titel->text() == QStringLiteral("Shape 1 — Rot"));
            CHECK(lage->isVisible());
            CHECK(lage->value() == doctest::Approx(10.0));
            CHECK(dauer->value() == doctest::Approx(2.0));
            CHECK(derClip().levelAt(10000) == doctest::Approx(0.0));  // die Delle: vom Grundpegel auf null
            CHECK(presets->count() == 2);  // jetzt die Stueck-Presets: „Tal"
            CHECK(presets->currentText() == QStringLiteral("Tal"));
            // die Flaeche zeigt die Wirkung: die Delle haengt nach unten ...
            CHECK_FALSE(flaeche->flipped());
            CHECK(flaeche->pointPlace(1).y() > flaeche->pointPlace(0).y());
            CHECK_FALSE(ansicht->isVisible());
            gekippt->click();  // der Buckel: vom Grundpegel auf voll
            // ... der Buckel steht nach oben — dieselbe Form, anders gezeigt
            CHECK(flaeche->flipped());
            CHECK(flaeche->pointPlace(1).y() < flaeche->pointPlace(0).y());
            CHECK(ansicht->isVisible());
            CHECK(presets->currentText() == QStringLiteral("Tal"));
            CHECK(derClip().pieces[0].flipped);
            CHECK(derClip().levelAt(10000) == doctest::Approx(1.0));
            CHECK(derClip().levelAt(9000) == doctest::Approx(0.5));  // am Rand ohne Sprung
            CHECK(bus->undoDescription() == "Flip shape");
            lage->setValue(5.0);
            CHECK(derClip().pieces[0].placement == doctest::Approx(0.25));
            CHECK(bus->undoDescription() == "Move shape");
            dauer->setValue(4.0);
            CHECK(derClip().pieces[0].extentMs == 4000);
            CHECK(bus->undoDescription() == "Change shape width");
            // die Enden eines Stuecks duerfen in der Hoehe wandern, nicht zur Seite
            zieh(flaeche, flaeche->pointPlace(0), flaeche->placeOf(0.3, 0.5));
            CHECK(derClip().pieces[0].form.points[0].x == doctest::Approx(0.0));
            CHECK(derClip().pieces[0].form.points[0].y == doctest::Approx(0.5).epsilon(0.03));
            REQUIRE(bus->undo());

            // das Fenster folgt dem Teil, das man oeffnet
            achse->openCurve(0, 0, {PartKind::Off, -1});
            CHECK(fenster->part() == Part{PartKind::Off, -1});
            CHECK(titel->text() == QStringLiteral("Fade out — Rot"));
            CHECK(dauer->value() == doctest::Approx(4.35));  // 4348 ms, das Feld zeigt zwei Stellen
            // eine Ausblendung ist rueckwaerts gezeigt: sie faellt von links oben nach rechts unten
            CHECK(flaeche->backward());
            CHECK(ansicht->isVisible());
            CHECK(flaeche->pointPlace(0).x() > flaeche->pointPlace(1).x());  // der Fuss der Blende liegt rechts
            CHECK(flaeche->pointPlace(0).y() > flaeche->pointPlace(1).y());
            // gezeichnet wird in dieser Ansicht: ein Punkt links unten — nach einem Viertel
            // der Ausblendung ist der Pegel schon tief
            const QRect ganz = flaeche->rect();
            doppelklick(flaeche, QPoint(ganz.left() + ganz.width() / 4, ganz.top() + ganz.height() * 3 / 4));
            REQUIRE(derClip().out.form.points.size() == 3);
            CHECK(derClip().out.form.points[1].x > 0.6);  // in der Form liegt er hinten
            CHECK(derClip().out.form.points[1].y < 0.4);
            {
                const Area aus = derClip().distribution().out;
                const double pegel = derClip().levelAt(aus.fromMs + aus.extentMs() / 4);
                CHECK(pegel < 0.5 * 0.45);  // Grundpegel 0.5; linear waeren es 0.5 * 0.75
            }
            REQUIRE(bus->undo());
            CHECK(derClip().out.form.points.size() == 2);
            doppelklick(achse, QPoint(achse->xOf(5000 + 5000), achse->yOfRow(0) + 6));
            CHECK(fenster->part() == Part{PartKind::Segment, 0});

            // die Griffe des Stuecks oben im Clip: die Raute verschiebt, die Striche aendern die Weite
            const QPoint raute = achse->segmentHandle(0, 0, 0, 0);
            REQUIRE(raute.x() >= 0);
            CHECK(std::abs(raute.x() - achse->xOf(5000 + 5000)) <= 1);
            zieh(achse, raute, QPoint(achse->xOf(5000 + 10000), raute.y()));
            CHECK(derClip().pieces[0].placement == doctest::Approx(0.5));
            CHECK(derClip().pieces[0].extentMs == 4000);
            CHECK(bus->undoDescription() == "Move shape");
            CHECK(lage->value() == doctest::Approx(10.0));  // der Curve Editor zeigt die neue Lage
            // gegen die Ausblendung gezogen: das Stueck haelt an ihr an, gestaucht wird nichts
            zieh(achse, achse->segmentHandle(0, 0, 0, 0), QPoint(achse->xOf(5000 + 19000), raute.y()));
            CHECK(rangeOf(derClip(), {PartKind::Segment, 0}).toMs == derClip().distribution().out.fromMs);
            CHECK(derClip().pieces[0].extentMs == 4000);
            CHECK_FALSE(derClip().distribution().out.compressed);
            REQUIRE(bus->undo());
            // die rechte Kante nach innen: 2 s breit, die Mitte bleibt
            const QPoint rechts = achse->segmentHandle(0, 0, 0, 1);
            REQUIRE(rechts.x() >= 0);
            zieh(achse, rechts, QPoint(achse->xOf(5000 + 11000), rechts.y()));
            CHECK(derClip().pieces[0].extentMs == 2000);
            CHECK(derClip().pieces[0].placement == doctest::Approx(0.5));
            CHECK(bus->undoDescription() == "Change shape width");
            CHECK(dauer->value() == doctest::Approx(2.0));
            // die linke Kante nach aussen: wieder 4 s
            zieh(achse, achse->segmentHandle(0, 0, 0, -1), QPoint(achse->xOf(5000 + 8000), rechts.y()));
            CHECK(derClip().pieces[0].extentMs == 4000);
            CHECK(achse->segmentHandle(0, 0, 7, 0) == QPoint(-1, -1));  // das Stueck gibt es nicht

            // ein Stueck-Preset aus dem Rechtsklick-Menue: nur die Form wechselt
            {
                LevelShape spitz = dip();
                spitz.points[0].form = CurveShape::Linear;
                spitz.points[1].form = CurveShape::Linear;
                REQUIRE(formpresets::save(QStringLiteral("Spitz"), spitz));
                achse->setSegmentPreset(0, 0, 0, QStringLiteral("Spitz"));
                CHECK(same(derClip().pieces[0].form, spitz));
                CHECK(derClip().pieces[0].flipped);  // Flipped, Lage und Weite bleiben
                CHECK(derClip().pieces[0].extentMs == 4000);
                CHECK(bus->undoDescription() == "Change shape curve");
                CHECK(presets->currentText() == QStringLiteral("Spitz"));
                const auto schritte = bus->undoCount();
                achse->setSegmentPreset(0, 0, 0, QStringLiteral("Steil"));  // ein Blenden-Preset
                achse->setSegmentPreset(0, 0, 4, QStringLiteral("Spitz"));  // kein solches Stueck
                CHECK(bus->undoCount() == schritte);
                REQUIRE(bus->undo());
                CHECK(same(derClip().pieces[0].form, dip()));
            }

            if (const QString bild = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !bild.isEmpty())
            {
                QCoreApplication::processEvents();
                CHECK(fenster->grab().save(bild + QStringLiteral(".kurve.png")));
                CHECK(panel.grab().save(bild + QStringLiteral(".stueck.png")));
            }

            // ohne Edit: ansehen ja, aendern nein
            edit->click();
            REQUIRE_FALSE(achse->edit());
            CHECK(fenster->hasCurve());
            CHECK_FALSE(flaeche->editable());
            const auto schritte = bus->undoCount();
            flaeche->insertPoint(0.3, 0.3);
            CHECK(derClip().pieces[0].form.points.size() == 3);
            CHECK(bus->undoCount() == schritte);
            edit->click();
            REQUIRE(achse->edit());
            CHECK(flaeche->editable());

            // das Stueck weg: das Fenster hat nichts mehr zu zeigen
            achse->removeSegment(0, 0, 0);
            CHECK(derClip().pieces.empty());
            CHECK(bus->undoDescription() == "Delete shape");
            CHECK_FALSE(fenster->hasCurve());
            CHECK(titel->text() == QStringLiteral("No curve selected"));
            // eine Blende, die es nicht gibt, entsteht beim Oeffnen
            Composition ohne = sitzung->composition();
            ohne.channels[0].clips[0].out = {};
            sitzung->applyComposition(ohne);
            achse->openCurve(0, 0, {PartKind::Off, -1});
            CHECK(derClip().out.durationMs == 2000);
            CHECK(bus->undoDescription() == "Add fade");
            CHECK(fenster->hasCurve());
            // ebenso bei der Wahl eines Presets: zwei Sekunden, mit seiner Form
            ohne = sitzung->composition();
            ohne.channels[0].clips[0].in = {};
            sitzung->applyComposition(ohne);
            achse->setFadePreset(0, 0, true, QStringLiteral("Steil"));
            CHECK(derClip().in.durationMs == 2000);
            CHECK(derClip().in.form.points[0].form == CurveShape::Exponential);
        }

        // --- in eine Luecke: der neue Clip reicht nur bis zum naechsten
        REQUIRE(achse->dropFiles(QPoint(achse->xOf(0), achse->yOfRow(0)), {blau}));
        REQUIRE(kanaele()[0].clips.size() == 2);
        CHECK(kanaele()[0].clips[0].file == blau);
        CHECK(kanaele()[0].clips[0].startMs == 0);
        CHECK(kanaele()[0].clips[0].endMs == 5000);
        // auf einen Clip: er landet in der naechsten Luecke — hier dahinter
        REQUIRE(achse->dropFiles(QPoint(achse->xOf(15000), achse->yOfRow(0)), {blau}));
        REQUIRE(kanaele()[0].clips.size() == 3);
        CHECK(kanaele()[0].clips[2].startMs == 25000);
        CHECK(kanaele()[0].clips[2].endMs == 45000);
        REQUIRE(bus->undo());
        REQUIRE(bus->undo());
        REQUIRE(kanaele()[0].clips.size() == 1);

        // --- unter der letzten Zeile: ein neuer Kanal entsteht; zwei Dateien liegen hintereinander
        REQUIRE(achse->dropFiles(QPoint(achse->xOf(10000), achse->yOfRow(1)), {blau, rot}));
        REQUIRE(kanaele().size() == 2);
        CHECK(kanaele()[1].name == QStringLiteral("CH2"));
        REQUIRE(kanaele()[1].clips.size() == 2);
        CHECK(kanaele()[1].clips[0].file == blau);
        CHECK(kanaele()[1].clips[0].startMs == 10000);
        CHECK(kanaele()[1].clips[1].file == rot);
        CHECK(kanaele()[1].clips[1].startMs == 30000);
        CHECK(kanaele()[1].clips[1].endMs == 50000);
        CHECK(bus->undoDescription() == "Add clips");
        CHECK(achse->selectedChannel() == 1);
        CHECK(achse->selectedClip() == 1);

        // --- der echte Weg: ein Drop mit Datei-URLs, wie ihn der Effect Browser liefert
        {
            QMimeData daten;
            daten.setUrls({QUrl::fromLocalFile(blau)});
            const QPointF ort(achse->xOf(26000), achse->yOfRow(0));
            QDragEnterEvent hinein(ort.toPoint(), Qt::CopyAction, &daten, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(achse, &hinein);
            CHECK(hinein.isAccepted());
            QDropEvent fall(ort, Qt::CopyAction, &daten, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(achse, &fall);
            CHECK(fall.isAccepted());
            REQUIRE(kanaele()[0].clips.size() == 2);
            CHECK(kanaele()[0].clips[1].file == blau);
            CHECK(kanaele()[0].clips[1].startMs == 26000);
            // was kein Preset ist, wird nicht angenommen
            QMimeData fremd;
            fremd.setUrls({QUrl::fromLocalFile(dir.filePath(QStringLiteral("lied.mp3")))});
            QDragEnterEvent nein(ort.toPoint(), Qt::CopyAction, &fremd, Qt::LeftButton, Qt::NoModifier);
            nein.ignore();
            QCoreApplication::sendEvent(achse, &nein);
            CHECK_FALSE(nein.isAccepted());
        }

        // --- Kanaele: anlegen, umbenennen, ausschalten, loeschen — alles ueber Undo
        achse->addChannel();
        REQUIRE(kanaele().size() == 3);
        CHECK(kanaele()[2].name == QStringLiteral("CH3"));
        achse->renameChannel(2, QStringLiteral("  Sterne "));
        CHECK(kanaele()[2].name == QStringLiteral("Sterne"));
        achse->renameChannel(2, QStringLiteral("   "));  // leer gilt nicht
        CHECK(kanaele()[2].name == QStringLiteral("Sterne"));
        achse->setChannelOn(1, false);
        CHECK_FALSE(kanaele()[1].an);
        CHECK(bus->undoDescription() == "Disable channel");
        achse->removeChannel(1);
        REQUIRE(kanaele().size() == 2);
        CHECK(kanaele()[1].name == QStringLiteral("Sterne"));
        CHECK(achse->channelAt(achse->yOfRow(1)) == 1);
        CHECK(achse->channelAt(achse->yOfRow(2)) == -1);
        CHECK(achse->channelAt(5) == -1);
        REQUIRE(bus->undo());  // der Kanal samt seinen Clips ist wieder da
        REQUIRE(kanaele().size() == 3);
        CHECK(kanaele()[1].clips.size() == 2);
        // ein neuer Kanal bekommt die kleinste freie Nummer
        achse->removeChannel(0);
        achse->addChannel();
        CHECK(kanaele().back().name == QStringLiteral("CH1"));

        // --- gespeichert unter einem Namen: die Datei laesst sich wieder laden
        const QString ziel = dir.filePath(QStringLiteral("neu.lvcomp"));
        REQUIRE(sitzung->saveTo(ziel));
        CHECK(name->text() == QStringLiteral("neu.lvcomp"));
        CHECK_FALSE(speichern->isEnabled());
        Composition gelesen;
        REQUIRE(loadComposition(ziel, gelesen));
        CHECK(gelesen.channels.size() == 3);
        CHECK(gelesen.channels[0].clips.size() == 2);  // der fruehere CH2

        // --- schliessen: das Panel ist leer, Edit geht aus
        sitzung->unload();
        CHECK_FALSE(edit->isChecked());
        CHECK_FALSE(edit->isEnabled());
        CHECK_FALSE(achse->edit());
    }

    TEST_CASE("S126 G2 Panel: Gain am Ton-Clip — Feld statt Blend, Marke im Clip, Reset gain, Undo")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString eins = dir.filePath(QStringLiteral("Titanium.mp3"));
        const QString zwei = dir.filePath(QStringLiteral("Zwei.mp3"));
        for (const QString& pfad : {eins, zwei})
        {
            QFile f(pfad);
            REQUIRE(f.open(QIODevice::WriteOnly));
        }
        Composition k;
        Channel bildKanal;
        bildKanal.name = QStringLiteral("CH1");
        bildKanal.clips = {clip(rot, 0, 60000)};
        Channel ton;
        ton.name = QStringLiteral("A1");
        ton.art = ChannelKind::Audio;
        ton.clips = {clip(eins, 0, 30000), clip(zwei, 32000, 60000)};
        ton.clips[0].quellMs = 30000;
        ton.clips[1].quellMs = 28000;
        ton.clips[0].gainDb = 6.0;
        k.channels = {bildKanal, ton};
        const QString datei = dir.filePath(QStringLiteral("gain.lvcomp"));
        REQUIRE(saveComposition(k, datei));

        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>(
            [](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        dienste.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new papp::PappEngine); });
        ICommandBus* bus = dienste.tryResolve<ICommandBus>();
        auto* engine = dynamic_cast<papp::PappEngine*>(dienste.tryResolve<IAudioEngine>());
        REQUIRE(bus != nullptr);
        REQUIRE(engine != nullptr);
        engine->laengen = {{eins, 30000}, {zwei, 28000}};

        VisualizerWidget widget(dienste);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testfenster::platziere(widget);
        widget.show();
        if (!widget.hasVisualizer() || !warte([&] { return widget.isVisible(); }))
        {
            MESSAGE("Kein Visualizer oder kein sichtbares Fenster (Headless?) — uebersprungen");
            return;
        }
        ComposerPanel panel(dienste);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 420);  // hoch genug, dass die Clips unter den Master-Zeilen im Bild sind
        testfenster::platziere(panel);
        panel.show();
        REQUIRE(warte([&] { return panel.timeline()->width() > 400; }));
        Session* sitzung = panel.session();
        Timeline* achse = panel.timeline();
        auto* edit = panel.findChild<QCheckBox*>(QStringLiteral("composerEdit"));
        auto* mischart = panel.findChild<QComboBox*>(QStringLiteral("composerMischart"));
        auto* gain = panel.findChild<QDoubleSpinBox*>(QStringLiteral("composerGain"));
        REQUIRE(edit != nullptr);
        REQUIRE(mischart != nullptr);
        REQUIRE(gain != nullptr);
        CHECK(panel.gainField() == gain);
        CHECK(gain->minimum() == kGainMinDb);
        CHECK(gain->maximum() == kGainMaxDb);
        CHECK(ComposerPanel::gainText(12.0) == QStringLiteral("+12.0 dB"));
        CHECK(ComposerPanel::gainText(-6.5) == QStringLiteral("-6.5 dB"));
        CHECK(ComposerPanel::gainText(0.0) == QStringLiteral("0.0 dB"));

        REQUIRE(sitzung->load(datei));
        const auto klick = [&](std::int64_t ms, int zeile) {
            const QPoint a(achse->xOf(ms), achse->yOfRow(zeile));
            QMouseEvent druck(QEvent::MouseButtonPress, QPointF(a), QPointF(achse->mapToGlobal(a)),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(achse, &druck);
            QMouseEvent los(QEvent::MouseButtonRelease, QPointF(a), QPointF(achse->mapToGlobal(a)),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(achse, &los);
        };
        const auto gainVon = [&](int c) { return sitzung->composition().channels[1].clips[static_cast<std::size_t>(c)].gainDb; };

        // --- ohne Edit: der Ton-Clip zeigt sein Gain, gesperrt; Blend ist fort
        klick(10000, 1);
        REQUIRE(achse->selectedChannel() == 1);
        REQUIRE(achse->selectedClip() == 0);
        CHECK(gain->isVisible());
        CHECK_FALSE(mischart->isVisible());
        CHECK_FALSE(gain->isEnabled());
        CHECK(gain->value() == doctest::Approx(6.0));
        gain->setValue(9.0);  // gesperrt: aendert nichts an der Komposition
        CHECK(gainVon(0) == doctest::Approx(6.0));

        // --- ein Bild-Clip: Blend wie bisher, kein Gain
        klick(10000, 0);
        CHECK(mischart->isVisible());
        CHECK_FALSE(gain->isVisible());

        // --- mit Edit: das Feld stellt das Gain, ein Undo-Schritt
        edit->click();
        REQUIRE(achse->edit());
        klick(40000, 1);
        REQUIRE(achse->selectedClip() == 1);
        CHECK(gain->isEnabled());
        CHECK(gain->value() == doctest::Approx(0.0));
        gain->setValue(12.5);
        CHECK(gainVon(1) == doctest::Approx(12.5));
        CHECK(bus->undoDescription() == "Change gain");
        bus->undo();
        CHECK(gainVon(1) == doctest::Approx(0.0));
        CHECK(gain->value() == doctest::Approx(0.0));
        bus->redo();
        CHECK(gainVon(1) == doctest::Approx(12.5));
        CHECK(gain->value() == doctest::Approx(12.5));
        gain->setValue(40.0);  // das Feld haelt die Grenzen
        CHECK(gainVon(1) == doctest::Approx(kGainMaxDb));
        gain->setValue(-6.5);
        CHECK(gainVon(1) == doctest::Approx(-6.5));

        if (const QString bild = qEnvironmentVariable("LUMIVIZ_COMPOSER_GAIN_BILD"); !bild.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(bild));
        }

        // --- Reset gain (Rechtsklick): auf 0 dB, ein Undo-Schritt; ohne Gain tut es nichts
        achse->resetGain(1, 0);
        CHECK(gainVon(0) == 0.0);
        CHECK(bus->undoDescription() == "Reset gain");
        const int schritte = static_cast<int>(bus->undoCount());
        achse->resetGain(1, 0);
        CHECK(static_cast<int>(bus->undoCount()) == schritte);
        achse->resetGain(0, 0);  // ein Bild-Clip hat kein Gain
        CHECK(static_cast<int>(bus->undoCount()) == schritte);
        bus->undo();
        CHECK(gainVon(0) == doctest::Approx(6.0));
        // ohne Edit tut Reset nichts
        edit->click();
        REQUIRE_FALSE(achse->edit());
        achse->resetGain(1, 0);
        CHECK(gainVon(0) == doctest::Approx(6.0));

        // --- S126 D1 c: Ctrl+E schaltet den angeklickten Clip aus und an — nur mit Edit
        const auto ctrlE = [&] {
            QKeyEvent druck(QEvent::KeyPress, Qt::Key_E, Qt::ControlModifier);
            QCoreApplication::sendEvent(achse, &druck);
        };
        const auto clipAn = [&](int kanal, int c) {
            return sitzung->composition().channels[static_cast<std::size_t>(kanal)].clips[static_cast<std::size_t>(c)].an;
        };
        klick(10000, 1);
        ctrlE();  // ohne Edit: nichts
        CHECK(clipAn(1, 0));
        edit->click();
        REQUIRE(achse->edit());
        klick(10000, 1);
        ctrlE();
        CHECK_FALSE(clipAn(1, 0));
        CHECK(bus->undoDescription() == "Disable clip");
        klick(10000, 0);  // ein Bild-Clip ebenso, ueber den Weg des Menues
        achse->toggleClip(0, 0, false);
        CHECK_FALSE(clipAn(0, 0));
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_COMPOSER_GAIN_BILD"); !bild.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(bild + QStringLiteral(".off.png")));
        }
        bus->undo();
        CHECK(clipAn(0, 0));
        klick(10000, 1);
        ctrlE();
        CHECK(clipAn(1, 0));
        CHECK(bus->undoDescription() == "Enable clip");
        // gespeichert und wieder geladen bleibt er aus
        achse->toggleClip(1, 1, false);
        REQUIRE(sitzung->save());
        REQUIRE(sitzung->load(datei));
        CHECK_FALSE(clipAn(1, 1));
        CHECK(clipAn(1, 0));
    }

    TEST_CASE("C5 Panel: ein Audio-Kanal — anlegen, Songs hineinziehen, Wellenform, Kanten und Blenden")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        // zwei „Songs": leere Dateien genuegen, Laenge und Wellenform kommen aus der Engine aus Pappe
        const QString eins = dir.filePath(QStringLiteral("Eins.mp3"));
        const QString zwei = dir.filePath(QStringLiteral("Zwei.mp3"));
        for (const QString& pfad : {eins, zwei})
        {
            QFile f(pfad);
            REQUIRE(f.open(QIODevice::WriteOnly));
        }

        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>(
            [](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        dienste.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new papp::PappEngine); });
        ICommandBus* bus = dienste.tryResolve<ICommandBus>();
        auto* engine = dynamic_cast<papp::PappEngine*>(dienste.tryResolve<IAudioEngine>());
        REQUIRE(bus != nullptr);
        REQUIRE(engine != nullptr);
        engine->laengen = {{eins, 20000}, {zwei, 8000}};

        VisualizerWidget widget(dienste);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testfenster::platziere(widget);
        widget.show();
        if (!widget.hasVisualizer() || !warte([&] { return widget.isVisible(); }))
        {
            MESSAGE("Kein Visualizer oder kein sichtbares Fenster (Headless?) — uebersprungen");
            return;
        }
        ComposerPanel panel(dienste);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 300);
        testfenster::platziere(panel);
        panel.show();
        REQUIRE(warte([&] { return panel.timeline()->width() > 400; }));
        Session* sitzung = panel.session();
        Timeline* achse = panel.timeline();
        auto* edit = panel.findChild<QCheckBox*>(QStringLiteral("composerEdit"));
        auto* clipZeile = panel.findChild<QLabel*>(QStringLiteral("composerClip"));
        auto* mischart = panel.findChild<QComboBox*>(QStringLiteral("composerMischart"));
        REQUIRE(edit != nullptr);
        REQUIRE(clipZeile != nullptr);
        REQUIRE(mischart != nullptr);
        const auto kanaele = [&]() -> const std::vector<Channel>& { return sitzung->composition().channels; };
        const auto zieh = [&](QPoint a, QPoint b) {
            QMouseEvent druck(QEvent::MouseButtonPress, QPointF(a), QPointF(achse->mapToGlobal(a)),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(achse, &druck);
            for (int i = 1; i <= 4; ++i)
            {
                const QPoint m = a + (b - a) * i / 4;
                QMouseEvent bewegt(QEvent::MouseMove, QPointF(m), QPointF(achse->mapToGlobal(m)),
                                   Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(achse, &bewegt);
            }
            QMouseEvent los(QEvent::MouseButtonRelease, QPointF(b), QPointF(achse->mapToGlobal(b)),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(achse, &los);
        };

        sitzung->fresh();
        edit->click();
        REQUIRE(achse->edit());

        // --- ein Audio-Kanal: heisst A1, ueber Undo
        achse->addAudioChannel();
        REQUIRE(kanaele().size() == 2);
        CHECK(kanaele()[1].art == ChannelKind::Audio);
        CHECK(kanaele()[1].name == QStringLiteral("A1"));
        CHECK(bus->undoDescription() == "Add audio channel");

        // --- ein Song in den Audio-Kanal: so lang, wie er ist
        REQUIRE(achse->dropFiles(QPoint(achse->xOf(2000), achse->yOfRow(1)), {eins}));
        REQUIRE(kanaele()[1].clips.size() == 1);
        CHECK(kanaele()[1].clips[0].file == eins);
        CHECK(kanaele()[1].clips[0].startMs == 2000);
        CHECK(kanaele()[1].clips[0].endMs == 22000);
        CHECK(kanaele()[1].clips[0].quellMs == 20000);
        CHECK(kanaele()[1].clips[0].onsetMs == 0);
        CHECK(bus->undoDescription() == "Add song");
        CHECK(sitzung->lengthMs() == 22000);  // das Ende folgt auch dem Ton
        // die Clip-Zeile nennt am Ton den Einsatz, und Blend ist nicht zu waehlen
        CHECK(clipZeile->text().startsWith(QStringLiteral("A1 · Eins.mp3 · 0:02.0 – 0:22.0 · from 0:00.0")));
        CHECK_FALSE(mischart->isEnabled());

        // --- was nicht passt, faellt nicht: ein Preset in den Audio-Kanal, ein Song in den Visual-Kanal
        CHECK_FALSE(achse->dropFiles(QPoint(achse->xOf(25000), achse->yOfRow(1)), {rot}));
        CHECK_FALSE(achse->dropFiles(QPoint(achse->xOf(1000), achse->yOfRow(0)), {zwei}));
        CHECK(kanaele()[0].clips.empty());
        CHECK(kanaele()[1].clips.size() == 1);
        // aus einer gemischten Auswahl nimmt jede Zeile das Ihre
        REQUIRE(achse->dropFiles(QPoint(achse->xOf(0), achse->yOfRow(0)), {zwei, rot}));
        REQUIRE(kanaele()[0].clips.size() == 1);
        CHECK(kanaele()[0].clips[0].file == rot);
        CHECK(mischart->isEnabled());  // der angeklickte Clip ist jetzt ein Bild-Clip

        // --- unter der letzten Zeile: ein neuer Kanal der Art der Datei
        REQUIRE(achse->dropFiles(QPoint(achse->xOf(3000), achse->yOfRow(2)), {zwei}));
        REQUIRE(kanaele().size() == 3);
        CHECK(kanaele()[2].art == ChannelKind::Audio);
        CHECK(kanaele()[2].name == QStringLiteral("A2"));
        CHECK(kanaele()[2].clips[0].endMs == 3000 + 8000);
        REQUIRE(bus->undo());
        REQUIRE(kanaele().size() == 2);

        // --- der echte Weg: ein Drop mit Datei-URLs, wie Audio Browser und Playlist ihn liefern
        {
            QMimeData daten;
            daten.setUrls({QUrl::fromLocalFile(zwei)});
            const QPointF ort(achse->xOf(24000), achse->yOfRow(1));
            QDragEnterEvent hinein(ort.toPoint(), Qt::CopyAction, &daten, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(achse, &hinein);
            CHECK(hinein.isAccepted());
            QDropEvent fall(ort, Qt::CopyAction, &daten, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(achse, &fall);
            CHECK(fall.isAccepted());
            REQUIRE(kanaele()[1].clips.size() == 2);
            CHECK(kanaele()[1].clips[1].file == zwei);
            CHECK(kanaele()[1].clips[1].startMs == 24000);
            CHECK(kanaele()[1].clips[1].endMs == 32000);
        }

        // --- die Wellenform: die Huellkurve jedes Songs kommt im Hintergrund
        REQUIRE(warte([&] { return achse->hasEnvelope(eins) && achse->hasEnvelope(zwei); }));

        // --- die Kanten des Ton-Clips: links aendert den Einsatz, rechts schneidet ab — nie ueber den Song hinaus
        const auto song = [&]() -> const Clip& { return kanaele()[1].clips[0]; };
        const int y = achse->yOfRow(1) + 6;
        zieh(QPoint(achse->xOf(2000) + 2, y), QPoint(achse->xOf(5000), y));
        CHECK(song().startMs == 5000);
        CHECK(song().onsetMs == 3000);
        CHECK(song().endMs == 22000);
        CHECK(bus->undoDescription() == "Resize clip");
        CHECK(clipZeile->text().contains(QStringLiteral("from 0:03.0 in the song")));
        zieh(QPoint(achse->xOf(5000) + 2, y), QPoint(achse->xOf(0), y));  // weiter, als der Song reicht
        CHECK(song().startMs == 2000);
        CHECK(song().onsetMs == 0);
        zieh(QPoint(achse->xOf(22000) - 2, y), QPoint(achse->xOf(15000), y));
        CHECK(song().endMs == 15000);
        zieh(QPoint(achse->xOf(15000) - 2, y), QPoint(achse->xOf(23500), y));  // der zweite Song liegt erst bei 24 s
        CHECK(song().endMs == 22000);  // laenger als der Song geht nicht

        // --- Ein- und Ausblenden wie am Bild — der Pegel ist die Lautstaerke
        const QPoint ein = achse->fadeHandle(1, 0, true);
        REQUIRE(ein.x() >= 0);
        zieh(ein, QPoint(achse->xOf(6000), ein.y()));
        CHECK(song().in.durationMs == 4000);
        CHECK(song().levelAt(2000) == doctest::Approx(0.5));
        achse->openCurve(1, 0, {PartKind::In, -1});  // der Curve Editor haengt auch an einem Ton-Clip
        REQUIRE(panel.curveWindow() != nullptr);
        testfenster::platziere(*panel.curveWindow());
        CHECK(panel.curveWindow()->hasCurve());

        if (const QString bild = qEnvironmentVariable("LUMIVIZ_COMPOSER_PANEL_BILD"); !bild.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(panel.grab().save(bild + QStringLiteral(".ton.png")));
        }

        // --- gespeichert und gelesen: der Ton-Clip kommt ganz zurueck
        const QString ziel = dir.filePath(QStringLiteral("mitTon.lvcomp"));
        REQUIRE(sitzung->saveTo(ziel));
        Composition gelesen;
        REQUIRE(loadComposition(ziel, gelesen));
        CHECK(same(gelesen, sitzung->composition()));
        CHECK(gelesen.channels[1].clips[0].in.durationMs == 4000);
    }

    TEST_CASE("S98 Panel: Schatten beim Hineinziehen, Vorgabelaenge, Einfuegemarke, Kopieren / Ausschneiden / Einfuegen")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        Timeline::clearStore();

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString eins = dir.filePath(QStringLiteral("Eins.mp3"));
        {
            QFile f(eins);
            REQUIRE(f.open(QIODevice::WriteOnly));
        }

        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>(
            [](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        dienste.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new papp::PappEngine); });
        ICommandBus* bus = dienste.tryResolve<ICommandBus>();
        auto* engine = dynamic_cast<papp::PappEngine*>(dienste.tryResolve<IAudioEngine>());
        REQUIRE(bus != nullptr);
        REQUIRE(engine != nullptr);
        engine->laengen = {{eins, 20000}};

        VisualizerWidget widget(dienste);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testfenster::platziere(widget);
        widget.show();
        if (!widget.hasVisualizer() || !warte([&] { return widget.isVisible(); }))
        {
            MESSAGE("Kein Visualizer oder kein sichtbares Fenster (Headless?) — uebersprungen");
            return;
        }
        ComposerPanel panel(dienste);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 300);
        testfenster::platziere(panel);
        panel.show();
        REQUIRE(warte([&] { return panel.timeline()->width() > 400; }));
        Session* sitzung = panel.session();
        Timeline* achse = panel.timeline();
        auto* edit = panel.findChild<QCheckBox*>(QStringLiteral("composerEdit"));
        auto* clipZeile = panel.findChild<QLabel*>(QStringLiteral("composerClip"));
        REQUIRE(edit != nullptr);
        REQUIRE(clipZeile != nullptr);
        const auto kanaele = [&]() -> const std::vector<Channel>& { return sitzung->composition().channels; };
        const auto ort = [&](int kanal, std::int64_t ms) { return QPoint(achse->xOf(ms), achse->yOfRow(kanal)); };
        const auto taste = [&](int key) {
            QKeyEvent druck(QEvent::KeyPress, key, Qt::ControlModifier);
            QCoreApplication::sendEvent(achse, &druck);
        };

        sitzung->fresh();  // CH1
        // ohne Edit faellt nichts — also auch kein Schatten
        CHECK(achse->dropShadows(ort(0, 5000), {rot}).empty());
        edit->click();
        REQUIRE(achse->edit());
        achse->addAudioChannel();  // Kanal 1: A1
        achse->addChannel();       // Kanal 2: CH2
        REQUIRE(kanaele().size() == 3);

        // --- der Schatten: wo ein hineingezogenes Preset landen wuerde, mit seinem Anfang
        CHECK(Session::newClipMs() == 20000);  // die Vorgabelaenge
        auto schatten = achse->dropShadows(ort(0, 5000), {rot});
        REQUIRE(schatten.size() == 1);
        CHECK(schatten[0].channel == 0);
        CHECK(schatten[0].startMs == 5000);
        CHECK(schatten[0].endMs == 25000);
        // in einer Zeile der anderen Art faellt nichts: kein Schatten
        CHECK(achse->dropShadows(ort(1, 5000), {rot}).empty());
        CHECK(achse->dropShadows(ort(0, 5000), {eins}).empty());
        // ein Song in A1: so lang, wie er ist
        schatten = achse->dropShadows(ort(1, 3000), {eins});
        REQUIRE(schatten.size() == 1);
        CHECK(schatten[0].channel == 1);
        CHECK(schatten[0].startMs == 3000);
        CHECK(schatten[0].endMs == 23000);
        // unter der letzten Zeile: ein neuer Kanal
        schatten = achse->dropShadows(ort(3, 2000), {rot});
        REQUIRE(schatten.size() == 1);
        CHECK(schatten[0].channel == 3);
        // der Schatten aendert nichts ...
        CHECK(kanaele().size() == 3);
        CHECK(kanaele()[0].clips.empty());
        // ... und das Fallenlassen landet genau dort
        REQUIRE(achse->dropFiles(ort(0, 5000), {rot}));
        REQUIRE(kanaele()[0].clips.size() == 1);
        CHECK(kanaele()[0].clips[0].startMs == 5000);
        CHECK(kanaele()[0].clips[0].endMs == 25000);
        // auf einem Clip: der Schatten zeigt die naechste Luecke
        schatten = achse->dropShadows(ort(0, 10000), {rot});
        REQUIRE(schatten.size() == 1);
        CHECK(schatten[0].startMs == 25000);

        // --- die Vorgabelaenge neuer Bild-Clips ist einstellbar
        Session::setNewClipSeconds(8);
        schatten = achse->dropShadows(ort(0, 40000), {rot});
        REQUIRE(schatten.size() == 1);
        CHECK(schatten[0].endMs - schatten[0].startMs == 8000);
        REQUIRE(achse->dropFiles(ort(0, 40000), {rot}));
        CHECK(kanaele()[0].clips[1].durationMs() == 8000);
        Session::setNewClipSeconds(5000);  // Unsinn wird geklemmt
        CHECK(Session::newClipMs() == 600000);
        Session::setNewClipSeconds(20);

        // --- die Einfuegemarke: ein Klick auf eine freie Stelle einer Zeile
        CHECK(achse->markerChannel() == -1);
        klick(*achse, ort(2, 12000));
        CHECK(achse->markerChannel() == 2);
        CHECK(achse->markerMs() == 12000);
        CHECK(achse->selection() == nullptr);
        CHECK(clipZeile->text().contains(QStringLiteral("Insert mark")));
        CHECK(clipZeile->text().contains(QStringLiteral("CH2")));
        // die Abspielmarke bleibt dabei, wo sie ist
        CHECK(sitzung->positionMs() == 0);
        // ein Klick auf einen Clip waehlt ihn — die Marke bleibt
        klick(*achse, ort(0, 10000));
        REQUIRE(achse->selection() != nullptr);
        CHECK(achse->markerChannel() == 2);

        // --- kopieren und einfuegen: an die Marke, mit dem Anfang — und mit allem, was der Clip traegt
        achse->setFadeShape(0, 0, true, CurveShape::Linear);  // eine Einblendung von zwei Sekunden
        klick(*achse, ort(0, 10000));
        CHECK_FALSE(Timeline::isStoreFull());
        REQUIRE(achse->copy());
        bool ton = true;
        CHECK(Timeline::isStoreFull(&ton));
        CHECK_FALSE(ton);
        REQUIRE(achse->paste());
        REQUIRE(kanaele()[2].clips.size() == 1);
        CHECK(kanaele()[2].clips[0].startMs == 12000);
        CHECK(kanaele()[2].clips[0].endMs == 32000);
        CHECK(kanaele()[2].clips[0].file == rot);
        CHECK(kanaele()[2].clips[0].in.durationMs == 2000);
        CHECK(kanaele()[0].clips.size() == 2);  // das Original bleibt
        // der eingefuegte ist angeklickt, die Marke steht hinter ihm: noch einmal Einfuegen haengt an
        CHECK(achse->selectedChannel() == 2);
        CHECK(achse->markerMs() == 32000);
        REQUIRE(achse->paste());
        REQUIRE(kanaele()[2].clips.size() == 2);
        CHECK(kanaele()[2].clips[1].startMs == 32000);
        // ueber Undo
        REQUIRE(bus->undo());
        CHECK(kanaele()[2].clips.size() == 1);
        REQUIRE(bus->redo());
        CHECK(kanaele()[2].clips.size() == 2);

        // --- mit den Tasten: Ctrl+X schneidet aus, Ctrl+V fuegt an der Marke ein
        klick(*achse, ort(2, 15000));
        REQUIRE(achse->selection() != nullptr);
        taste(Qt::Key_X);
        CHECK(kanaele()[2].clips.size() == 1);
        klick(*achse, ort(2, 60000));  // die Marke an eine neue Stelle
        CHECK(achse->markerMs() == 60000);
        taste(Qt::Key_V);
        REQUIRE(kanaele()[2].clips.size() == 2);
        CHECK(kanaele()[2].clips[1].startMs == 60000);
        CHECK(kanaele()[2].clips[1].durationMs() == 20000);
        // Ctrl+C kopiert den angeklickten (den eben eingefuegten)
        Timeline::clearStore();
        taste(Qt::Key_C);
        CHECK(Timeline::isStoreFull());

        // --- ein Bild-Clip geht nicht in einen Audio-Kanal
        klick(*achse, ort(1, 1000));
        CHECK(achse->markerChannel() == 1);
        CHECK_FALSE(achse->paste());
        CHECK(kanaele()[1].clips.empty());

        // --- ein Song: ohne Marke landet die Kopie hinter dem angeklickten Clip, in dessen Kanal
        REQUIRE(achse->dropFiles(ort(1, 0), {eins}));
        REQUIRE(kanaele()[1].clips.size() == 1);
        achse->setMarker(-1, 0);
        klick(*achse, ort(1, 5000));
        REQUIRE(achse->selection() != nullptr);
        REQUIRE(achse->copy());
        CHECK(Timeline::isStoreFull(&ton));
        CHECK(ton);
        CHECK(achse->markerChannel() == -1);
        REQUIRE(achse->paste());
        REQUIRE(kanaele()[1].clips.size() == 2);
        CHECK(kanaele()[1].clips[1].startMs == 20000);
        CHECK(kanaele()[1].clips[1].quellMs == 20000);
        // und ein Song geht nicht in einen Bild-Kanal
        klick(*achse, ort(0, 100000));
        CHECK(achse->markerChannel() == 0);
        CHECK_FALSE(achse->paste());

        // --- ohne Edit: keine Marke, kein Einfuegen, kein Ausschneiden — Kopieren schon
        edit->click();
        REQUIRE_FALSE(achse->edit());
        CHECK(achse->markerChannel() == -1);
        klick(*achse, ort(1, 5000));
        REQUIRE(achse->selection() != nullptr);
        CHECK(achse->markerChannel() == -1);
        CHECK(achse->copy());
        CHECK_FALSE(achse->cutOut());
        CHECK_FALSE(achse->paste());
        CHECK(kanaele()[1].clips.size() == 2);
        Timeline::clearStore();
    }

    // S102, Entscheid Patrik ZO4: a — die Zeitachse fuehrt ihr Rollen selbst.
    // Ohne Fassade: die Achse in ihrem Rahmen, acht Kanaele in einem Fenster,
    // in das sie nicht passen.
    TEST_CASE("S102 Zeitachse: sie rollt selbst — das Lineal bleibt stehen, die Zeilen rollen darunter")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        Composition k;
        for (int i = 0; i < 8; ++i)
        {
            Channel kanal;
            kanal.name = QStringLiteral("CH%1").arg(i + 1);
            kanal.clips.push_back(clip(QStringLiteral("x.lvfx"), 2000, 12000));
            k.channels.push_back(kanal);
        }

        auto* achse = new Timeline;
        TimelineFrame rahmen(achse);
        QScrollBar* balken = rahmen.verticalBar();
        REQUIRE(balken != nullptr);
        achse->setComposition(k, true);
        rahmen.resize(700, 200);
        testfenster::platziere(rahmen);
        rahmen.show();
        REQUIRE(warte([&] { return rahmen.isVisible() && achse->height() == 200; }));

        // Lineal, vier Master-Zeilen, acht Kanaele, vier Pixel Luft
        const int inhalt = Timeline::kChannelsTop + 8 * Timeline::kRowHeight + 4;
        CHECK(achse->contentHeight() == inhalt);
        CHECK(achse->rollYMax() == inhalt - 200);
        CHECK(achse->rollY() == 0);
        REQUIRE(warte([&] { return balken->isVisible(); }));
        CHECK(balken->maximum() == achse->rollYMax());

        int spruenge = 0;
        QObject::connect(achse, &Timeline::jump, achse, [&spruenge](qint64) { ++spruenge; });
        const int xMitte = achse->xOf(5000);

        SUBCASE("nicht gerollt liegt alles, wo es bis S101 lag")
        {
            CHECK(achse->yOfRow(0) == Timeline::kChannelsTop + Timeline::kRowHeight / 2);
            CHECK(achse->channelAt(achse->yOfRow(0)) == 0);
            CHECK(achse->channelAt(Timeline::kRulerHeight + 2) == -1);  // eine Master-Zeile
            CHECK(achse->rowAt(Timeline::kRulerHeight + 2) == -Timeline::kMasterRows);
            CHECK(achse->rowAt(Timeline::kRulerHeight - 1) == Timeline::kNoRow);
        }

        SUBCASE("gerollt wandern die Zeilen nach oben, das Lineal nicht")
        {
            const int yVorher = achse->yOfRow(0);
            achse->setRollY(100);
            CHECK(achse->rollY() == 100);
            CHECK(balken->value() == 100);
            CHECK(achse->yOfRow(0) == yVorher - 100);

            // ein Klick ins Lineal springt weiter — auch wenn darunter Zeilen liegen
            klick(*achse, QPoint(xMitte, 10));
            CHECK(spruenge == 1);
            CHECK(achse->selectedChannel() == -1);
            CHECK(achse->channelAt(10) == -1);

            // CH1 liegt jetzt ganz unter dem Lineal: gleich darunter ist CH3 zu sehen
            achse->setRollY(150);
            CHECK(achse->yOfRow(0) < Timeline::kRulerHeight);
            CHECK(achse->channelAt(Timeline::kRulerHeight + 6) == 2);

            // ein Klick auf den Clip einer gerollten Zeile trifft ihn
            REQUIRE(achse->yOfRow(5) < achse->height());
            klick(*achse, QPoint(xMitte, achse->yOfRow(5)));
            CHECK(achse->selectedChannel() == 5);
            CHECK(achse->selectedClip() == 0);
            CHECK(spruenge == 1);
        }

        SUBCASE("auch die Master-Zeilen rollen mit")
        {
            achse->setRollY(30);
            const int zeileTon = Timeline::rowOf(Timeline::kMasterAudio);
            REQUIRE(achse->yOfRow(zeileTon) > Timeline::kRulerHeight);
            klick(*achse, QPoint(xMitte, achse->yOfRow(zeileTon)));
            CHECK(achse->selectedChannel() == Timeline::kMasterAudio);
            // MASTER selbst liegt unter dem Lineal und ist dort nicht zu treffen
            const int zeileMaster = Timeline::rowOf(Timeline::kMaster);
            CHECK(achse->yOfRow(zeileMaster) < Timeline::kRulerHeight);
        }

        SUBCASE("die Grenzen: nicht ueber den Anfang, nicht ueber das Ende")
        {
            achse->setRollY(9999);
            CHECK(achse->rollY() == achse->rollYMax());
            achse->setRollY(-5);
            CHECK(achse->rollY() == 0);
        }

        SUBCASE("das Mausrad ohne Taste rollt, der Balken und die Achse halten Gleichstand")
        {
            const auto rad = [&](int raster, Qt::KeyboardModifiers tasten) {
                const QPointF ort(xMitte, 100);
                QWheelEvent ereignis(ort, achse->mapToGlobal(ort), QPoint(), QPoint(0, raster), Qt::NoButton,
                                     tasten, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(achse, &ereignis);
            };
            rad(-120, Qt::NoModifier);
            CHECK(achse->rollY() == 60);
            CHECK(balken->value() == 60);
            rad(120, Qt::NoModifier);
            CHECK(achse->rollY() == 0);
            // mit Ctrl rollt es nicht (das wird der Zeit-Zoom)
            rad(-120, Qt::ControlModifier);
            CHECK(achse->rollY() == 0);

            balken->setValue(120);
            CHECK(achse->rollY() == 120);
        }

        SUBCASE("passt alles ins Fenster, gibt es nichts zu rollen und keinen Balken")
        {
            achse->setRollY(150);
            rahmen.resize(700, inhalt + 60);
            REQUIRE(warte([&] { return achse->height() == inhalt + 60; }));
            CHECK(achse->rollYMax() == 0);
            CHECK(achse->rollY() == 0);
            CHECK(warte([&] { return !balken->isVisible(); }));
        }

        SUBCASE("im Bearbeiten eine Zeile mehr; eine andere Komposition beginnt oben")
        {
            achse->setEditing(true);
            CHECK(achse->contentHeight() == inhalt + Timeline::kRowHeight);
            CHECK(balken->maximum() == achse->rollYMax());
            achse->setRollY(80);
            achse->setComposition(k, true);
            CHECK(achse->rollY() == 0);
            CHECK(balken->value() == 0);
        }
    }

    // S102, Entscheide Patrik ZO1: a (Ctrl+Rad zoomt die Zeit, Shift+Rad rollt
    // waagrecht), ZO5: a (um den Mauszeiger), ZO9: a (eine geladene Komposition
    // beginnt ganz).
    TEST_CASE("S102 Zeitachse: Zeit-Zoom — um den Zeiger, waagrecht rollen, die Kanalnamen bleiben stehen")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        Composition k;
        for (int i = 0; i < 3; ++i)
        {
            Channel kanal;
            kanal.name = QStringLiteral("CH%1").arg(i + 1);
            kanal.clips.push_back(clip(QStringLiteral("x.lvfx"), 2000, 12000));
            k.channels.push_back(kanal);
        }

        auto* achse = new Timeline;
        TimelineFrame rahmen(achse);
        QScrollBar* balken = rahmen.horizontalBar();
        REQUIRE(balken != nullptr);
        achse->setComposition(k, true);
        rahmen.resize(700, 300);
        testfenster::platziere(rahmen);
        rahmen.show();
        REQUIRE(warte([&] { return rahmen.isVisible() && achse->width() == 700; }));

        const std::int64_t laenge = Timeline::displayLength(k);  // 30 s: die Laenge und Luft dahinter
        const int breite = achse->width() - Timeline::kHeaderWidth - Timeline::kBorder;
        const double ganz = static_cast<double>(laenge) / breite;
        const auto rad = [&](int raster, Qt::KeyboardModifiers tasten, int x, bool quer = false) {
            const QPointF ort(x, 150);
            QWheelEvent ereignis(ort, achse->mapToGlobal(ort), QPoint(),
                                 quer ? QPoint(raster, 0) : QPoint(0, raster), Qt::NoButton, tasten,
                                 Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(achse, &ereignis);
        };
        int spruenge = 0;
        qint64 gesprungen = -1;
        QObject::connect(achse, &Timeline::jump, achse, [&](qint64 ms) {
            ++spruenge;
            gesprungen = ms;
        });

        SUBCASE("ohne Zoom: die ganze Laenge auf der Breite, wie bis S101")
        {
            CHECK(achse->showsWholeTime());
            CHECK(achse->msJePixel() == doctest::Approx(ganz));
            CHECK(achse->rollXMax() == 0);
            CHECK_FALSE(balken->isVisible());
            for (const std::int64_t ms : {std::int64_t{0}, std::int64_t{5000}, std::int64_t{12000}, laenge})
                CHECK(achse->xOf(ms) ==
                      Timeline::kHeaderWidth +
                          static_cast<int>(static_cast<double>(ms) / static_cast<double>(laenge) * breite + 0.5));
            // weiter heraus geht es nicht
            rad(-120, Qt::ControlModifier, achse->xOf(5000));
            CHECK(achse->showsWholeTime());
        }

        SUBCASE("Ctrl+Rad zoomt um den Zeiger: die Zeit unter ihm bleibt stehen")
        {
            const int x = achse->xOf(8000);
            rad(120, Qt::ControlModifier, x);
            CHECK_FALSE(achse->showsWholeTime());
            CHECK(achse->msJePixel() == doctest::Approx(ganz / Timeline::kZoomStep));
            CHECK(std::abs(achse->xOf(8000) - x) <= 1);
            for (int i = 0; i < 8; ++i) rad(120, Qt::ControlModifier, x);
            CHECK(achse->msJePixel() == doctest::Approx(ganz / std::pow(Timeline::kZoomStep, 9)));
            CHECK(std::abs(achse->xOf(8000) - x) <= 1);
            CHECK(std::abs(achse->positionOf(x) - 8000) <= static_cast<std::int64_t>(achse->msJePixel()) + 1);
            // der Balken erscheint und haelt Gleichstand
            CHECK(achse->rollXMax() > 0);
            REQUIRE(warte([&] { return balken->isVisible(); }));
            CHECK(balken->maximum() == achse->rollXMax());
            CHECK(balken->value() == achse->rollX());
            // wieder heraus, bis alles hineinpasst: dann ist sie wieder „ganz"
            for (int i = 0; i < 12; ++i) rad(-120, Qt::ControlModifier, x);
            CHECK(achse->showsWholeTime());
            CHECK(achse->rollX() == 0);
            CHECK(warte([&] { return !balken->isVisible(); }));
        }

        SUBCASE("der feinste Massstab: eine Millisekunde je Pixel")
        {
            achse->zoomTime(1e9, achse->xOf(8000));
            CHECK(achse->msJePixel() == doctest::Approx(Timeline::kFinestMsPerPixel));
            CHECK(achse->rollXMax() == static_cast<int>(laenge) - breite);
            // das Zeichnen laeuft auch dort durch (nur das sichtbare Stueck)
            QElapsedTimer uhr;
            uhr.start();
            const QPixmap bild = achse->grab();
            CHECK_FALSE(bild.isNull());
            MESSAGE("Zeichnen beim feinsten Massstab: " << uhr.elapsed() << " ms");
            CHECK(uhr.elapsed() < 500);
        }

        SUBCASE("Shift+Rad rollt waagrecht — auch wenn das System das Rad quer meldet")
        {
            achse->zoomTime(4.0, achse->xOf(0));
            REQUIRE(achse->rollX() == 0);
            rad(-120, Qt::ShiftModifier, 300);
            CHECK(achse->rollX() == 60);
            rad(-120, Qt::ShiftModifier, 300, true);
            CHECK(achse->rollX() == 120);
            rad(120, Qt::ShiftModifier, 300);
            CHECK(achse->rollX() == 60);
            // ein Rad, das von sich aus quer rollt (Touchpad), ohne Taste
            rad(-120, Qt::NoModifier, 300, true);
            CHECK(achse->rollX() == 120);
            balken->setValue(30);
            CHECK(achse->rollX() == 30);
            achse->setRollX(999999);
            CHECK(achse->rollX() == achse->rollXMax());
        }

        SUBCASE("gerollt: Clips werden getroffen, wo sie stehen — nicht unter der Spalte der Kanalnamen")
        {
            achse->zoomTime(4.0, achse->xOf(0));
            // der Clip (2 bis 12 s) beginnt links ausserhalb, sein Ende ist zu sehen
            achse->setRollX(static_cast<int>(6000.0 / achse->msJePixel()));
            REQUIRE(achse->xOf(2000) < Timeline::kHeaderWidth);
            const int xImClip = achse->xOf(9000);
            REQUIRE(xImClip > Timeline::kHeaderWidth);
            REQUIRE(xImClip < achse->width());
            klick(*achse, QPoint(xImClip, achse->yOfRow(1)));
            CHECK(achse->selectedChannel() == 1);
            CHECK(achse->selectedClip() == 0);
            // dieselbe Zeile, ueber dem Kanalnamen: dort liegt der Clip nur darunter
            klick(*achse, QPoint(Timeline::kHeaderWidth - 20, achse->yOfRow(2)));
            CHECK(achse->selectedChannel() == -1);

            // ein Klick ins Lineal springt an die Zeit, die dort steht
            klick(*achse, QPoint(xImClip, 10));
            CHECK(spruenge == 1);
            CHECK(std::abs(gesprungen - 9000) <= static_cast<qint64>(achse->msJePixel()) + 1);
            // ueber der Spalte der Kanalnamen: die erste sichtbare Stelle
            klick(*achse, QPoint(20, 10));
            CHECK(spruenge == 2);
            CHECK(gesprungen == achse->positionOf(Timeline::kHeaderWidth));
            CHECK(gesprungen > 5000);

            // `LUMIVIZ_COMPOSER_ZOOM_BILD=<datei.png>` legt ein Bild der gerollten Achse ab
            if (const QString bild = qEnvironmentVariable("LUMIVIZ_COMPOSER_ZOOM_BILD"); !bild.isEmpty())
            {
                achse->setPosition(8000);
                CHECK(rahmen.grab().save(bild));
            }
        }

        SUBCASE("wird das Fenster breiter, bis alles hineinpasst, ist die Achse wieder ganz")
        {
            achse->zoomTime(1.2, achse->xOf(5000));
            REQUIRE_FALSE(achse->showsWholeTime());
            const double fest = achse->msJePixel();
            rahmen.resize(760, 300);  // noch zu schmal: der Massstab bleibt
            REQUIRE(warte([&] { return achse->width() >= 740; }));
            CHECK_FALSE(achse->showsWholeTime());
            CHECK(achse->msJePixel() == doctest::Approx(fest));
            rahmen.resize(1000, 300);
            REQUIRE(warte([&] { return achse->width() == 1000; }));
            CHECK(achse->showsWholeTime());
            CHECK(achse->rollX() == 0);
        }

        SUBCASE("eine geladene Komposition beginnt ganz; die bearbeitete Fassung behaelt den Zoom")
        {
            achse->zoomTime(4.0, achse->xOf(8000));
            const double fest = achse->msJePixel();
            const int gerollt = achse->rollX();
            REQUIRE(gerollt > 0);
            achse->showEdited(k);
            CHECK(achse->msJePixel() == doctest::Approx(fest));
            CHECK(achse->rollX() == gerollt);
            achse->setComposition(k, true);
            CHECK(achse->showsWholeTime());
            CHECK(achse->rollX() == 0);
            achse->zoomTime(4.0, achse->xOf(8000));
            achse->showWholeTime();
            CHECK(achse->showsWholeTime());
        }
    }

    // S102, Entscheide Patrik ZO1: a (Alt+Rad die Zeilenhoehe, Ctrl+Alt+Rad
    // beides), ZO2: a (Master-Zeilen immer 60 %), ZO3: a (50 % bis 300 %, in
    // niedrigen Zeilen keine Punkte der Kurve), ZO5: a (um den Mauszeiger).
    TEST_CASE("S102 Zeitachse: Hoehen-Zoom — Alt+Rad, Master-Zeilen 60 %, Grenzen, niedrige Zeilen")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        Composition k;
        for (int i = 0; i < 8; ++i)
        {
            Channel kanal;
            kanal.name = QStringLiteral("CH%1").arg(i + 1);
            VisualClip c = clip(QStringLiteral("x.lvfx"), 2000, 22000);
            c.in.durationMs = 6000;  // eine Einblendung: ihr Griff sitzt oben im Clip
            kanal.clips.push_back(c);
            k.channels.push_back(kanal);
        }

        auto* achse = new Timeline;
        TimelineFrame rahmen(achse);
        achse->setComposition(k, true);
        rahmen.resize(700, 300);
        testfenster::platziere(rahmen);
        rahmen.show();
        // acht Kanaele passen nicht in 300 Pixel: der Rollbalken erscheint und
        // nimmt der Achse Breite — erst danach steht ihr Massstab fest
        REQUIRE(warte([&] { return rahmen.isVisible() && achse->height() == 300 && achse->width() < 700; }));

        const auto rad = [&](QPoint grad, Qt::KeyboardModifiers tasten, QPoint wo) {
            const QPointF ort(wo);
            QWheelEvent ereignis(ort, achse->mapToGlobal(ort), QPoint(), grad, Qt::NoButton, tasten,
                                 Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(achse, &ereignis);
        };
        int gemeldet = 0;
        QObject::connect(achse, &Timeline::rowPercentChanged, achse, [&gemeldet](int p) { gemeldet = p; });

        SUBCASE("Normalhoehe: wie bis S101")
        {
            CHECK(achse->rowPercent() == 100);
            CHECK(achse->channelHeight() == Timeline::kRowHeight);
            CHECK(achse->masterHeight() == Timeline::kMasterHeight);
            CHECK(achse->rowTop(0) == Timeline::kChannelsTop);
            CHECK(achse->curvePointsDraggable());
        }

        SUBCASE("die Grenzen 50 % und 300 %, die Master-Zeilen immer 60 % eines Kanals")
        {
            achse->setRowPercent(10);
            CHECK(achse->rowPercent() == 50);
            CHECK(gemeldet == 50);
            CHECK(achse->channelHeight() == 18);
            CHECK(achse->masterHeight() == 18 * 60 / 100);
            CHECK(achse->contentHeight() ==
                  Timeline::kRulerHeight + 4 * achse->masterHeight() + 8 * achse->channelHeight() + 4);
            CHECK(achse->rollYMax() == 0);  // jetzt passen alle acht Kanaele ins Fenster
            CHECK(achse->channelAt(achse->yOfRow(7)) == 7);
            CHECK_FALSE(achse->grab().isNull());
            // `LUMIVIZ_COMPOSER_ZOOM_BILD=<datei.png>` legt hier `<datei>_50.png` und `<datei>_300.png` ab
            const QString bild = qEnvironmentVariable("LUMIVIZ_COMPOSER_ZOOM_BILD");
            const auto ablegen = [&](const QString& zusatz) {
                if (bild.isEmpty()) return;
                QCoreApplication::processEvents();
                CHECK(rahmen.grab().save(QString(bild).replace(QStringLiteral(".png"), zusatz + QStringLiteral(".png"))));
            };
            ablegen(QStringLiteral("_50"));

            achse->setRowPercent(999);
            CHECK(achse->rowPercent() == 300);
            CHECK(achse->channelHeight() == 108);
            CHECK(achse->masterHeight() == 108 * 60 / 100);
            CHECK(achse->rollYMax() == achse->contentHeight() - 300);
            CHECK_FALSE(achse->grab().isNull());
            ablegen(QStringLiteral("_300"));
        }

        SUBCASE("Alt+Rad: zehn Prozent je Raste, um den Zeiger — auch wenn das System das Rad quer meldet")
        {
            const QPoint wo(300, achse->yOfRow(1));
            REQUIRE(wo.y() < achse->height());
            rad(QPoint(0, 120), Qt::AltModifier, wo);
            CHECK(achse->rowPercent() == 110);
            CHECK(achse->channelAt(wo.y()) == 1);
            CHECK(std::abs(achse->yOfRow(1) - wo.y()) <= 1);
            rad(QPoint(120, 0), Qt::AltModifier, wo);  // so meldet Windows das Rad mit Alt
            CHECK(achse->rowPercent() == 120);
            for (int i = 0; i < 6; ++i) rad(QPoint(0, 120), Qt::AltModifier, wo);
            CHECK(achse->rowPercent() == 180);
            CHECK(achse->channelAt(wo.y()) == 1);
            CHECK(std::abs(achse->yOfRow(1) - wo.y()) <= 2);
            rad(QPoint(0, -240), Qt::AltModifier, wo);
            CHECK(achse->rowPercent() == 160);
            // ein feines Rad: zwei halbe Rasten sind ein Schritt
            rad(QPoint(0, 60), Qt::AltModifier, wo);
            CHECK(achse->rowPercent() == 160);
            rad(QPoint(0, 60), Qt::AltModifier, wo);
            CHECK(achse->rowPercent() == 170);
            // die Zeit bleibt dabei, wie sie ist
            CHECK(achse->showsWholeTime());
        }

        SUBCASE("Ctrl+Alt+Rad: Zeit und Hoehe zusammen")
        {
            rad(QPoint(0, 120), Qt::ControlModifier | Qt::AltModifier, QPoint(300, 150));
            CHECK(achse->rowPercent() == 110);
            CHECK_FALSE(achse->showsWholeTime());
            rad(QPoint(0, -120), Qt::ControlModifier | Qt::AltModifier, QPoint(300, 150));
            CHECK(achse->rowPercent() == 100);
            CHECK(achse->showsWholeTime());
        }

        SUBCASE("niedrige Zeilen: unter 24 Pixeln greift man keine Punkte der Kurve, der Clip laesst sich verschieben")
        {
            achse->setEditing(true);
            Composition zuletzt;
            QString was;
            QObject::connect(achse, &Timeline::edited, achse, [&](const Composition& neu, const QString& w) {
                zuletzt = neu;
                was = w;
            });
            const auto zieh = [&](QPoint von, QPoint nach) {
                QMouseEvent druck(QEvent::MouseButtonPress, QPointF(von), QPointF(achse->mapToGlobal(von)),
                                  Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
                QCoreApplication::sendEvent(achse, &druck);
                QMouseEvent weg(QEvent::MouseMove, QPointF(nach), QPointF(achse->mapToGlobal(nach)),
                                Qt::NoButton, Qt::LeftButton, Qt::AltModifier);  // Alt: frei, ohne Einrasten
                QCoreApplication::sendEvent(achse, &weg);
                QMouseEvent los(QEvent::MouseButtonRelease, QPointF(nach), QPointF(achse->mapToGlobal(nach)),
                                Qt::LeftButton, Qt::NoButton, Qt::AltModifier);
                QCoreApplication::sendEvent(achse, &los);
            };

            // 70 %: 25 Pixel — der Griff der Einblendung laesst sich ziehen
            achse->setRowPercent(70);
            REQUIRE(achse->curvePointsDraggable());
            QPoint griff = achse->fadeHandle(0, 0, true);
            REQUIRE(griff.x() > 0);
            zieh(griff, griff + QPoint(40, 0));
            CHECK(was == QStringLiteral("Change fade"));
            REQUIRE(zuletzt.channels.size() == 8);
            CHECK(zuletzt.channels[0].clips[0].in.durationMs > 6000);
            CHECK(zuletzt.channels[0].clips[0].startMs == 2000);

            // 60 %: 21 Pixel — an derselben Stelle wird der Clip verschoben
            achse->setComposition(k, true);
            achse->setRowPercent(60);
            REQUIRE_FALSE(achse->curvePointsDraggable());
            griff = achse->fadeHandle(0, 0, true);
            REQUIRE(griff.x() > 0);
            was.clear();
            zieh(griff, griff + QPoint(40, 0));
            CHECK(was == QStringLiteral("Move clip"));
            CHECK(zuletzt.channels[0].clips[0].in.durationMs == 6000);
            CHECK(zuletzt.channels[0].clips[0].startMs > 2000);
        }

        SUBCASE("ein Name, der nicht in seine Zeile passt, steht im Tooltip")
        {
            achse->setRowPercent(50);
            const QPoint ort(20, achse->yOfRow(-Timeline::kMasterRows));  // die Zeile MASTER, 10 Pixel hoch
            QHelpEvent hilfe(QEvent::ToolTip, ort, achse->mapToGlobal(ort));
            QCoreApplication::sendEvent(achse, &hilfe);
            CHECK(QToolTip::text() == QStringLiteral("MASTER"));
            QToolTip::hideText();
        }
    }

    // Alt allein losgelassen schaltet unter Windows die Menueleiste auf die
    // Tastatur. Nach Alt+Rad darf das nicht geschehen — sonst saesse nach jedem
    // Hoehen-Zoom der Fokus im Menue.
    TEST_CASE("S102 Zeitachse: nach Alt+Rad bleibt die Menueleiste in Ruhe")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        Composition k;
        Channel kanal;
        kanal.clips.push_back(clip(QStringLiteral("x.lvfx"), 2000, 12000));
        k.channels.push_back(kanal);

        QMainWindow fenster;
        fenster.menuBar()->addMenu(QStringLiteral("File"))->addAction(QStringLiteral("Open"));
        auto* achse = new Timeline;
        fenster.setCentralWidget(achse);
        achse->setComposition(k, true);
        fenster.resize(700, 300);
        testfenster::platziere(fenster);
        fenster.show();
        REQUIRE(warte([&] { return fenster.isVisible() && achse->height() > 100; }));
        achse->setFocus();

        const auto altDruck = [&] {
            QKeyEvent vorab(QEvent::ShortcutOverride, Qt::Key_Alt, Qt::AltModifier);
            QCoreApplication::sendEvent(&fenster, &vorab);
            QKeyEvent druck(QEvent::KeyPress, Qt::Key_Alt, Qt::AltModifier);
            QCoreApplication::sendEvent(&fenster, &druck);
        };
        const auto altLos = [&] {
            QKeyEvent los(QEvent::KeyRelease, Qt::Key_Alt, Qt::NoModifier);
            QCoreApplication::sendEvent(&fenster, &los);
        };

        // Gegenprobe: Alt allein schaltet die Menueleiste ein — sonst belegte der Fall nichts
        altDruck();
        altLos();
        if (fenster.menuBar()->activeAction() == nullptr)
        {
            MESSAGE("Alt allein schaltet die Menueleiste hier nicht ein — der Fall belegt in dieser Umgebung nichts");
            return;
        }
        altDruck();  // und wieder aus
        altLos();
        REQUIRE(fenster.menuBar()->activeAction() == nullptr);

        // zweite Gegenprobe: ein Rad mit Alt, das niemand behandelt, haelt die
        // Menueleiste NICHT ab — ohne den Eingriff der Zeitachse ginge sie an
        const QPointF ort(300, 150);
        {
            altDruck();
            QWheelEvent fremd(ort, fenster.mapToGlobal(ort), QPoint(), QPoint(120, 0), Qt::NoButton,
                              Qt::AltModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(fenster.menuBar(), &fremd);
            altLos();
            CHECK(fenster.menuBar()->activeAction() != nullptr);
            altDruck();
            altLos();
            REQUIRE(fenster.menuBar()->activeAction() == nullptr);
        }

        altDruck();
        QWheelEvent rad(ort, achse->mapToGlobal(ort), QPoint(), QPoint(120, 0), Qt::NoButton, Qt::AltModifier,
                        Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(achse, &rad);
        altLos();
        CHECK(achse->rowPercent() == 110);
        CHECK(fenster.menuBar()->activeAction() == nullptr);
    }

    // S102, Entscheid Patrik ZO9: a — die Hoehe der Zeilen merkt die App.
    TEST_CASE("S102 Panel: die Hoehe der Zeilen bleibt ueber den Neustart")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>(
            [](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        dienste.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new papp::PappEngine); });
        {
            ComposerPanel panel(dienste);
            CHECK(panel.timeline()->rowPercent() == 100);
            panel.timeline()->setRowPercent(150);
        }
        CHECK(QSettings().value(QStringLiteral("composer/rowHeightPercent")).toInt() == 150);
        {
            ComposerPanel panel(dienste);
            CHECK(panel.timeline()->rowPercent() == 150);

            // S102, Entscheid Patrik ZO8: a — der Knopf Fit und Ctrl+0 setzen zurueck
            auto* fit = panel.findChild<QPushButton*>(QStringLiteral("composerFit"));
            REQUIRE(fit != nullptr);
            CHECK(fit->toolTip().contains(QStringLiteral("Ctrl+0")));
            for (const QString& geste : Timeline::zoomGestures()) CHECK(fit->toolTip().contains(geste));
            fit->click();
            CHECK(panel.timeline()->rowPercent() == 100);
            CHECK(QSettings().value(QStringLiteral("composer/rowHeightPercent")).toInt() == 100);

            // das Kuerzel: belegt ist die Verdrahtung, nicht der Weg der Taste durch das Fenster
            auto* kuerzel = panel.findChild<QShortcut*>(QStringLiteral("composerFitShortcut"));
            REQUIRE(kuerzel != nullptr);
            CHECK(kuerzel->key() == QKeySequence(Qt::CTRL | Qt::Key_0));
            CHECK(kuerzel->context() == Qt::WidgetWithChildrenShortcut);
            panel.timeline()->setRowPercent(200);
            Q_EMIT kuerzel->activated();
            CHECK(panel.timeline()->rowPercent() == 100);
        }
    }

    // S102, Entscheide Patrik ZO7: a (Schwenken mit der mittleren Maustaste)
    // und ZO8: a (zuruecksetzen).
    TEST_CASE("S102 Zeitachse: Schwenken mit der mittleren Maustaste, Zuruecksetzen")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        Composition k;
        for (int i = 0; i < 8; ++i)
        {
            Channel kanal;
            kanal.name = QStringLiteral("CH%1").arg(i + 1);
            kanal.clips.push_back(clip(QStringLiteral("x.lvfx"), 2000, 22000));
            k.channels.push_back(kanal);
        }
        auto* achse = new Timeline;
        TimelineFrame rahmen(achse);
        achse->setComposition(k, true);
        rahmen.resize(700, 300);
        testfenster::platziere(rahmen);
        rahmen.show();
        REQUIRE(warte([&] { return rahmen.isVisible() && achse->height() == 300 && achse->width() < 700; }));

        const auto maus = [&](QEvent::Type art, QPoint ort, Qt::MouseButton taste, Qt::MouseButtons gedrueckt) {
            QMouseEvent ereignis(art, QPointF(ort), QPointF(achse->mapToGlobal(ort)), taste, gedrueckt,
                                 Qt::NoModifier);
            QCoreApplication::sendEvent(achse, &ereignis);
        };

        SUBCASE("nichts verstellt: nichts zu schwenken, nichts zurueckzusetzen")
        {
            CHECK_FALSE(achse->zoomChanged());
            const int yVorher = achse->rollY();
            maus(QEvent::MouseButtonPress, QPoint(400, 150), Qt::MiddleButton, Qt::MiddleButton);
            maus(QEvent::MouseMove, QPoint(300, 150), Qt::NoButton, Qt::MiddleButton);
            maus(QEvent::MouseButtonRelease, QPoint(300, 150), Qt::MiddleButton, Qt::NoButton);
            CHECK(achse->rollX() == 0);  // die ganze Laenge steht schon da
            CHECK(achse->rollY() == yVorher);
        }

        SUBCASE("der Inhalt folgt der Maus, in beide Richtungen, bis an die Grenzen")
        {
            achse->zoomTime(4.0, achse->xOf(0));
            REQUIRE(achse->rollXMax() > 200);
            REQUIRE(achse->rollYMax() > 50);
            CHECK(achse->zoomChanged());

            maus(QEvent::MouseButtonPress, QPoint(400, 200), Qt::MiddleButton, Qt::MiddleButton);
            maus(QEvent::MouseMove, QPoint(280, 160), Qt::NoButton, Qt::MiddleButton);
            CHECK(achse->rollX() == 120);
            CHECK(achse->rollY() == 40);
            // zurueck ueber den Anfang hinaus: am Anfang ist Schluss
            maus(QEvent::MouseMove, QPoint(600, 290), Qt::NoButton, Qt::MiddleButton);
            CHECK(achse->rollX() == 0);
            CHECK(achse->rollY() == 0);
            maus(QEvent::MouseMove, QPoint(340, 180), Qt::NoButton, Qt::MiddleButton);
            CHECK(achse->rollX() == 60);
            CHECK(achse->rollY() == 20);
            maus(QEvent::MouseButtonRelease, QPoint(340, 180), Qt::MiddleButton, Qt::NoButton);
            // losgelassen: eine Bewegung ohne Taste schwenkt nicht mehr
            maus(QEvent::MouseMove, QPoint(100, 100), Qt::NoButton, Qt::NoButton);
            CHECK(achse->rollX() == 60);
            CHECK(achse->rollY() == 20);
            // und die mittlere Taste hat nichts angeklickt
            CHECK(achse->selectedChannel() == -1);

            achse->resetZoom();
            CHECK_FALSE(achse->zoomChanged());
            CHECK(achse->showsWholeTime());
            CHECK(achse->rollX() == 0);
        }

        SUBCASE("mitten in einem Zug am Clip schwenkt die mittlere Taste nicht")
        {
            achse->setEditing(true);
            achse->zoomTime(4.0, achse->xOf(0));
            const QPoint imClip(achse->xOf(6000), achse->yOfRow(0));
            maus(QEvent::MouseButtonPress, imClip, Qt::LeftButton, Qt::LeftButton);
            maus(QEvent::MouseButtonPress, imClip, Qt::MiddleButton, Qt::LeftButton | Qt::MiddleButton);
            maus(QEvent::MouseMove, imClip + QPoint(-80, 0), Qt::NoButton, Qt::LeftButton | Qt::MiddleButton);
            CHECK(achse->rollX() == 0);
            maus(QEvent::MouseButtonRelease, imClip + QPoint(-80, 0), Qt::LeftButton, Qt::NoButton);
        }

        SUBCASE("zuruecksetzen: die ganze Laenge und die Normalhoehe")
        {
            achse->zoomTime(3.0, achse->xOf(8000));
            achse->setRowPercent(220);
            REQUIRE(achse->zoomChanged());
            achse->resetZoom();
            CHECK(achse->showsWholeTime());
            CHECK(achse->rowPercent() == 100);
            CHECK_FALSE(achse->zoomChanged());
        }
    }

    // S102, Entscheid Patrik ZO6: der Ausschnitt folgt der Abspielmarke —
    // stetig (die Vorgabe) oder seitenweise; eine gedrueckte Maustaste haelt ihn.
    TEST_CASE("S102 Zeitachse: Mitlaufen mit der Abspielmarke — stetig, seitenweise, gehalten")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        Composition k;
        for (int i = 0; i < 3; ++i)
        {
            Channel kanal;
            kanal.name = QStringLiteral("CH%1").arg(i + 1);
            kanal.clips.push_back(clip(QStringLiteral("x.lvfx"), 0, 100000));
            k.channels.push_back(kanal);
        }
        auto* achse = new Timeline;
        TimelineFrame rahmen(achse);
        achse->setComposition(k, true);
        rahmen.resize(700, 300);
        testfenster::platziere(rahmen);
        rahmen.show();
        REQUIRE(warte([&] { return rahmen.isVisible() && achse->width() == 700; }));
        const int breite = achse->width() - Timeline::kHeaderWidth - Timeline::kBorder;
        const int mitte = Timeline::kHeaderWidth + breite / 2;
        using Mitlaufen = Timeline::FollowPlayhead;

        SUBCASE("ohne Zoom oder ausgeschaltet bewegt sich nichts")
        {
            achse->setFollowPlayhead(Mitlaufen::Continuous);
            achse->setPosition(60000);
            CHECK(achse->rollX() == 0);  // die ganze Laenge steht da
            achse->zoomTime(8.0, achse->xOf(0));
            achse->setFollowPlayhead(Mitlaufen::Off);
            achse->setPosition(70000);
            CHECK(achse->rollX() == 0);
        }

        SUBCASE("stetig: die Marke bleibt in der Mitte — am Anfang und am Ende laeuft sie selbst")
        {
            achse->zoomTime(8.0, achse->xOf(0));
            achse->setFollowPlayhead(Mitlaufen::Continuous);
            achse->setPosition(1000);
            CHECK(achse->rollX() == 0);
            CHECK(achse->xOf(1000) < mitte);
            for (const std::int64_t ms : {std::int64_t{40000}, std::int64_t{40033}, std::int64_t{60000}})
            {
                achse->setPosition(ms);
                CHECK(std::abs(achse->xOf(ms) - mitte) <= 1);
            }
            achse->setPosition(Timeline::displayLength(k) - 100);
            CHECK(achse->rollX() == achse->rollXMax());
            // zurueck an den Anfang (Schleife): der Ausschnitt geht mit
            achse->setPosition(0);
            CHECK(achse->rollX() == 0);
        }

        SUBCASE("seitenweise: erst wenn die Marke den Ausschnitt verlaesst — dann steht sie links")
        {
            achse->zoomTime(8.0, achse->xOf(0));
            achse->setFollowPlayhead(Mitlaufen::PageWise);
            const std::int64_t rand = achse->positionOf(achse->width() - Timeline::kBorder - 1);
            achse->setPosition(rand - 500);
            CHECK(achse->rollX() == 0);
            achse->setPosition(rand + 500);
            CHECK(achse->rollX() > 0);
            CHECK(std::abs(achse->xOf(rand + 500) - Timeline::kHeaderWidth) <= 1);
            const int seite = achse->rollX();
            achse->setPosition(rand + 2000);  // innerhalb der neuen Seite: sie bleibt stehen
            CHECK(achse->rollX() == seite);
            achse->setPosition(0);  // die Schleife springt zurueck
            CHECK(achse->rollX() == 0);
        }

        SUBCASE("eine gedrueckte Maustaste haelt den Ausschnitt, ein gezogener Rollbalken auch")
        {
            achse->zoomTime(8.0, achse->xOf(0));
            achse->setFollowPlayhead(Mitlaufen::Continuous);
            const QPoint frei(300, 280);  // unter den Kanaelen
            QMouseEvent druck(QEvent::MouseButtonPress, QPointF(frei), QPointF(achse->mapToGlobal(frei)),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(achse, &druck);
            achse->setPosition(50000);
            CHECK(achse->rollX() == 0);
            QMouseEvent los(QEvent::MouseButtonRelease, QPointF(frei), QPointF(achse->mapToGlobal(frei)),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(achse, &los);
            achse->setPosition(50033);
            CHECK(std::abs(achse->xOf(50033) - mitte) <= 1);

            QScrollBar* balken = rahmen.horizontalBar();
            Q_EMIT balken->sliderPressed();
            balken->setValue(10);
            achse->setPosition(60000);
            CHECK(achse->rollX() == 10);
            Q_EMIT balken->sliderReleased();
            achse->setPosition(60033);
            CHECK(std::abs(achse->xOf(60033) - mitte) <= 1);
        }

        SUBCASE("gemessen: so lange zeichnet die Achse ein Bild (zwoelf Kanaele, acht davon Songs mit Wellenform)")
        {
            Composition gross;
            std::vector<float> huelle(6000);  // fuenf Minuten, ein Wert je 50 ms
            for (std::size_t i = 0; i < huelle.size(); ++i) huelle[i] = static_cast<float>((i * 37) % 100) / 100.0f;
            for (int i = 0; i < 12; ++i)
            {
                Channel kanal;
                kanal.name = QStringLiteral("K%1").arg(i + 1);
                kanal.art = i < 4 ? ChannelKind::Visual : ChannelKind::Audio;
                for (int c = 0; c < 4; ++c)
                {
                    VisualClip teil = clip(i < 4 ? QStringLiteral("x.lvfx") : QStringLiteral("song.mp3"),
                                           c * 300000, c * 300000 + 290000);
                    teil.in.durationMs = 8000;
                    teil.out.durationMs = 8000;
                    kanal.clips.push_back(teil);
                }
                gross.channels.push_back(kanal);
            }
            achse->setComposition(gross, true);
            achse->setEnvelope(QStringLiteral("song.mp3"), huelle, 50);
            rahmen.resize(1600, 600);
            REQUIRE(warte([&] { return achse->height() > 500; }));
            achse->zoomTime(20.0, achse->xOf(0));
            const auto messe = [&](Mitlaufen art) {
                achse->setFollowPlayhead(art);
                achse->setPosition(200000);
                QElapsedTimer uhr;
                uhr.start();
                const int bilder = 60;
                for (int i = 1; i <= bilder; ++i)
                {
                    achse->setPosition(200000 + i * 33);
                    (void)achse->grab();
                }
                return static_cast<double>(uhr.elapsed()) / bilder;
            };
            // Gegenprobe: auch ohne Mitlaufen zeichnet die Achse je Takt neu — die Marke wandert
            const double ohne = messe(Mitlaufen::Off);
            const double stetig = messe(Mitlaufen::Continuous);
            MESSAGE("Zeitachse 1600 x 600, zwoelf Kanaele, ms je Bild (mit grab): ohne Mitlaufen "
                    << ohne << ", stetig " << stetig);
            CHECK(stetig < 33.0);  // der Takt des Panels: 30-mal je Sekunde
        }
    }

    // Das Mitlaufen am echten Panel: der Schalter, und dass der Ausschnitt bei
    // laufender Komposition folgt — im Stand nicht.
    TEST_CASE("S102 Panel: Scroll with playhead — der Schalter, laufend folgt der Ausschnitt, im Stand nicht")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        // die Einstellungen: Vorgabe an und stetig
        CHECK(Session::followPlayheadOn());
        CHECK_FALSE(Session::followPlayheadPageWise());
        Session::setFollowPlayheadPageWise(true);
        CHECK(Session::followPlayheadPageWise());
        Session::setFollowPlayheadPageWise(false);

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        Composition k;
        Channel kanal;
        kanal.name = QStringLiteral("CH1");
        kanal.clips = {clip(rot, 0, 120000)};
        k.channels = {kanal};
        const QString datei = dir.filePath(QStringLiteral("lang.lvcomp"));
        REQUIRE(saveComposition(k, datei));

        ServiceContainer dienste;
        VisualizerWidget widget(dienste);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testfenster::platziere(widget);
        widget.show();
        if (!widget.hasVisualizer() || !warte([&] { return widget.isVisible(); }))
        {
            MESSAGE("Kein Visualizer oder kein sichtbares Fenster (Headless?) — uebersprungen");
            return;
        }
        ComposerPanel panel(dienste);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 300);
        testfenster::platziere(panel);
        panel.show();
        REQUIRE(warte([&] { return panel.timeline()->width() > 400; }));
        Session* sitzung = panel.session();
        Timeline* achse = panel.timeline();
        auto* schalter = panel.findChild<QCheckBox*>(QStringLiteral("composerScrollWithPlayhead"));
        auto* an = panel.findChild<QCheckBox*>(QStringLiteral("composerAn"));
        auto* spielen = panel.findChild<QPushButton*>(QStringLiteral("composerPlay"));
        REQUIRE(schalter != nullptr);
        REQUIRE(an != nullptr);
        REQUIRE(spielen != nullptr);
        CHECK(schalter->isChecked());

        Session::setOpenHolds(true);
        REQUIRE(sitzung->load(datei));
        an->click();
        REQUIRE(sitzung->an());
        if (sitzung->running()) spielen->click();  // im Stand beginnen
        REQUIRE(warte([&] { return !sitzung->running(); }));
        // (die Breite erst beim Pruefen lesen: das Fenster findet seine Breite nach dem ersten Bild)
        const auto mitte = [&] {
            return Timeline::kHeaderWidth + (achse->width() - Timeline::kHeaderWidth - Timeline::kBorder) / 2;
        };
        MESSAGE("Panel Composer: schmalste Breite " << panel.minimumSizeHint().width() << " Pixel");

        // hineingezoomt, im Stand: ein Sprung laesst den Ausschnitt, wo er ist
        achse->zoomTime(16.0, achse->xOf(0));
        REQUIRE(achse->rollXMax() > 1000);
        sitzung->jumpTo(60000);
        REQUIRE(warte([&] { return achse->xOf(60000) != Timeline::kHeaderWidth && sitzung->positionMs() >= 60000; }));
        QCoreApplication::processEvents();
        CHECK(achse->rollX() == 0);

        // laufend: der Ausschnitt folgt, die Marke steht in der Mitte
        spielen->click();
        REQUIRE(warte([&] { return sitzung->running() && achse->rollX() > 0; }));
        REQUIRE(warte([&] { return achse->positionMs() > 60300; }));
        // gemessen an der Stelle, die die Achse zeigt — ihr Takt hinkt der Uhr der Sitzung nach
        CHECK(achse->followPlayhead() == Timeline::FollowPlayhead::Continuous);
        CHECK(std::abs(achse->xOf(achse->positionMs()) - mitte()) <= 1);

        // Schalter aus: der Ausschnitt bleibt stehen, die Einstellung ist gemerkt
        schalter->click();
        CHECK_FALSE(Session::followPlayheadOn());
        QCoreApplication::processEvents();
        const int gerollt = achse->rollX();
        const std::int64_t jetzt = achse->positionMs();
        REQUIRE(warte([&] { return achse->positionMs() > jetzt + 300; }));
        CHECK(achse->rollX() == gerollt);
        spielen->click();

        // ein neues Panel liest den Schalter aus den Einstellungen
        ComposerPanel zweites(dienste);
        auto* schalter2 = zweites.findChild<QCheckBox*>(QStringLiteral("composerScrollWithPlayhead"));
        REQUIRE(schalter2 != nullptr);
        CHECK_FALSE(schalter2->isChecked());
    }

    // Naht N9 waechst (S102, Entscheid Patrik ZO6): die Art des Mitlaufens
    // steht in Settings, im Block des Composers.
    TEST_CASE("S102 Naht N9: Settings — Scroll with playhead, Smooth oder By page")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        ServiceContainer dienste;
        {
            SettingsPanel settings(dienste);
            auto* wahl = settings.findChild<QComboBox*>(QStringLiteral("composerScrollWithPlayheadMode"));
            REQUIRE(wahl != nullptr);
            REQUIRE(wahl->count() == 2);
            CHECK(wahl->itemText(0) == QStringLiteral("Smooth"));
            CHECK(wahl->itemText(1) == QStringLiteral("By page"));
            // Vorgabe: stetig
            CHECK(wahl->currentIndex() == 0);
            CHECK_FALSE(Session::followPlayheadPageWise());
            wahl->setCurrentIndex(1);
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
            SettingsPanel settings(dienste);
            auto* wahl = settings.findChild<QComboBox*>(QStringLiteral("composerScrollWithPlayheadMode"));
            REQUIRE(wahl != nullptr);
            CHECK(wahl->currentIndex() == 1);
            wahl->setCurrentIndex(0);
            CHECK_FALSE(Session::followPlayheadPageWise());
        }
    }

    TEST_CASE("S127 Loop 3b Panel: eine .lvloop ins echte Composer-Panel ziehen — ein Loop-Clip mit seinem Durchlauf")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        QDir wurzel = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
        for (int i = 0; i < 6; ++i) wurzel.cdUp();
        const QString drums = wurzel.filePath(QStringLiteral("asset/loop/drums_demo.lvloop"));
        const QString effekte = wurzel.filePath(QStringLiteral("asset/loop/effects_demo.lvloop"));
        REQUIRE(QFileInfo::exists(drums));
        REQUIRE(QFileInfo::exists(effekte));
        lumi::loop::Loop drumsLoop;
        lumi::loop::Loop effektLoop;
        REQUIRE(lumi::loop::loadLoop(drums, drumsLoop));
        REQUIRE(lumi::loop::loadLoop(effekte, effektLoop));

        Composition k;
        Channel bildKanal;
        bildKanal.name = QStringLiteral("CH1");
        bildKanal.clips = {clip(rot, 0, 60000)};
        Channel ton;
        ton.name = QStringLiteral("A1");
        ton.art = ChannelKind::Audio;
        k.channels = {bildKanal, ton};
        const QString datei = dir.filePath(QStringLiteral("loops.lvcomp"));
        REQUIRE(saveComposition(k, datei));

        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        dienste.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new papp::PappEngine); });
        ICommandBus* bus = dienste.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);

        VisualizerWidget widget(dienste);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testfenster::platziere(widget);
        widget.show();
        if (!widget.hasVisualizer() || !warte([&] { return widget.isVisible(); }))
        {
            MESSAGE("Kein Visualizer oder kein sichtbares Fenster (Headless?) — uebersprungen");
            return;
        }
        ComposerPanel panel(dienste);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 420);
        testfenster::platziere(panel);
        panel.show();
        REQUIRE(warte([&] { return panel.timeline()->width() > 400; }));
        Session* sitzung = panel.session();
        Timeline* achse = panel.timeline();
        REQUIRE(sitzung->load(datei));
        auto* edit = panel.findChild<QCheckBox*>(QStringLiteral("composerEdit"));
        REQUIRE(edit != nullptr);
        edit->click();
        REQUIRE(achse->edit());
        const auto tonClips = [&] { return sitzung->composition().channels[1].clips; };

        // --- ein Loop in den Ton-Kanal: so lang wie ein Durchlauf, ohne Quelllaenge (er endet nie)
        REQUIRE(achse->dropFiles(QPoint(achse->xOf(5200), achse->yOfRow(1)), {drums}));
        REQUIRE(tonClips().size() == 1);
        const Clip c = tonClips()[0];
        CHECK(c.file == drums);
        CHECK(isLoop(c.file));
        CHECK(c.startMs == 5000);  // auf dem Raster
        CHECK(c.durationMs() == static_cast<std::int64_t>(std::llround(drumsLoop.passMs())));
        CHECK(c.quellMs == 0);
        CHECK(bus->undoDescription() == "Add song");  // ein Ton-Clip, wie ein Song

        // --- ein zweiter, mit Effekten, dahinter
        const std::int64_t hinter = c.endMs + 1000;
        REQUIRE(achse->dropFiles(QPoint(achse->xOf(hinter), achse->yOfRow(1)), {effekte}));
        REQUIRE(tonClips().size() == 2);
        CHECK(tonClips()[1].file == effekte);
        CHECK(tonClips()[1].durationMs() == static_cast<std::int64_t>(std::llround(effektLoop.passMs())));
        // das Ende der Komposition folgt ihm
        CHECK(sitzung->lengthMs() == tonClips()[1].endMs);

        // --- ein Loop in einen Bild-Kanal wird kein Bild-Clip
        const std::size_t bilder = sitzung->composition().channels[0].clips.size();
        (void)achse->dropFiles(QPoint(achse->xOf(30000), achse->yOfRow(0)), {drums});
        for (const Clip& b : sitzung->composition().channels[0].clips) CHECK_FALSE(isLoop(b.file));
        CHECK(sitzung->composition().channels[0].clips.size() == bilder);

        // --- Undo nimmt die Clips einzeln zurueck
        while (tonClips().size() > 0 && bus->canUndo()) REQUIRE(bus->undo());
        CHECK(tonClips().empty());
    }

    TEST_CASE("S142 Panel 29e: Play wartet auf die Toene der Loop-Clips — im Feld Zeit steht es (TV7 a)")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        // die Engine aus Pappe dekodiert, haelt aber an, solange der Fall es will
        class HaltendeEngine : public papp::PappEngine
        {
        public:
            std::atomic<bool> halten{false};
            std::atomic<int> gefragt{0};
            [[nodiscard]] std::vector<float> decodeStereo(const QString&, int, double) override
            {
                ++gefragt;
                while (halten) std::this_thread::yield();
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
        const QString loopDatei = dir.filePath(QStringLiteral("beat.lvloop"));
        REQUIRE(lumi::loop::saveLoop(loop, loopDatei));
        Composition k;
        Channel ton;
        ton.name = QStringLiteral("A1");
        ton.art = ChannelKind::Audio;
        ton.clips = {clip(loopDatei, 0, 8000)};
        k.channels = {ton};
        const QString datei = dir.filePath(QStringLiteral("loops.lvcomp"));
        REQUIRE(saveComposition(k, datei));

        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        dienste.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new HaltendeEngine); });
        auto* engine = dynamic_cast<HaltendeEngine*>(dienste.tryResolve<IAudioEngine>());
        REQUIRE(engine != nullptr);

        VisualizerWidget widget(dienste);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testfenster::platziere(widget);
        widget.show();
        if (!widget.hasVisualizer() || !warte([&] { return widget.isVisible(); }))
        {
            MESSAGE("Kein Visualizer oder kein sichtbares Fenster (Headless?) — uebersprungen");
            return;
        }
        ComposerPanel panel(dienste);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 420);
        testfenster::platziere(panel);
        panel.show();
        auto* zeit = panel.findChild<QLabel*>(QStringLiteral("composerZeit"));
        auto* play = panel.findChild<QPushButton*>(QStringLiteral("composerPlay"));
        REQUIRE(zeit != nullptr);
        REQUIRE(play != nullptr);
        Session* sitzung = panel.session();

        // --- laden: die Toene werden gleich vorab gerechnet (H1 a) — hier haengen sie
        lumi::loop::toneCache().clear();
        engine->halten = true;
        REQUIRE(sitzung->load(datei));
        REQUIRE(warte([&] { return engine->gefragt.load() > 0; }));

        // --- Play: die Uhr steht, das Feld Zeit sagt, was gerechnet wird; Play zeigt Pause
        play->click();
        CHECK(sitzung->isWaitingForTones());
        CHECK_FALSE(sitzung->running());
        REQUIRE(warte([&] { return zeit->text().startsWith(QStringLiteral("Preparing sounds… 0 / 1")); }));
        CHECK(play->toolTip() == QStringLiteral("Pause"));

        // --- Pause bricht das Warten ab; Play wartet wieder
        play->click();
        CHECK_FALSE(sitzung->isWaitingForTones());
        CHECK_FALSE(sitzung->running());
        play->click();
        CHECK(sitzung->isWaitingForTones());

        // --- die Toene sind da: die Uhr laeuft
        engine->halten = false;
        sitzung->waitForTones();
        CHECK_FALSE(sitzung->isWaitingForTones());
        CHECK(sitzung->running());
        REQUIRE(warte([&] { return !zeit->text().startsWith(QStringLiteral("Preparing")); }));
        // die Tonfuehrung holt den Klang fuer ihren Clip selbst noch einmal: eine Datei, die es nicht
        // gibt, liegt nie im Speicher — dann klingt der Clip, sobald auch sein Auftrag fertig ist (D)
        REQUIRE(warte([&] { return sitzung->audioPreparation().total == 0; }));
        sitzung->stop();
        lumi::loop::toneCache().clear();
    }
}
