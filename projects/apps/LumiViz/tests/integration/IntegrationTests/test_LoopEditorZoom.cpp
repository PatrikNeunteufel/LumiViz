/**
 ****************************************************************************************
 * @file   test_LoopEditorZoom.cpp
 * @brief  Zoom in den Editoren des Loops (Entscheid Patrik E-Z1 a, S135): Ctrl+Rad die
 *         Zeit, Alt+Rad die Hoehe, Ctrl+Alt+Rad beides, Fit — wie die Zeitachse (S102)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster; die Raster bekommen das Rad als Ereignis.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/DrumEditor.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "UI/widgets/Axis.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QWheelEvent>

using namespace lumi::loop;

namespace
{

struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

/// Das Rad an `ort` mit diesen Tasten, eine Raste (120) hinein oder heraus.
void rad(QWidget& target, QPoint place, Qt::KeyboardModifiers keys, int notches = 1)
{
    QWheelEvent e(place, target.mapToGlobal(place), QPoint(), QPoint(0, 120 * notches), Qt::NoButton, keys,
                  Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(&target, &e);
}

/// Ein Muster ueber vier Takte, Noten von E2 bis E4.
Pattern pattern()
{
    Pattern m;
    m.art = PatternKind::Instrument;
    m.bars = 4;
    m.notes = {Note{0, 4, 40, 1.0, -1}, Note{8, 4, 52, 1.0, -1}, Note{40, 4, 64, 1.0, -1}};
    return m;
}

}  // namespace

TEST_CASE("Loop editor zoom: instrument editor — Ctrl+wheel the time; Alt+wheel the height; around the mouse")
{
    Application application;
    NoteGrid grid;
    grid.setPattern(pattern(), 4, 4);
    grid.resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth,
                  NoteGrid::kHeaderHeight + 20 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight);
    grid.showPitch(52);
    CHECK(grid.stepWidth() == NoteGrid::kStepWidth);
    CHECK(grid.rowHeight() == NoteGrid::kRowHeight);
    CHECK_FALSE(grid.zoomChanged());
    int scrolled = 0;
    QObject::connect(&grid, &NoteGrid::scrolled, &grid, [&] { ++scrolled; });

    // Ctrl+Rad hinein: Faktor 1,25 wie die Zeitachse; der Schritt unter der Maus bleibt stehen
    const QPoint mouse(grid.xFromStep(10) + 3, grid.yOfPitch(52) + 2);
    rad(grid, mouse, Qt::ControlModifier);
    CHECK(grid.stepWidth() == 20);
    CHECK(grid.stepAt(mouse.x()) == 10);
    CHECK(grid.rowPercent() == 100);
    CHECK(scrolled > 0);
    // weiter hinein, bis zur Grenze; dort bleibt es
    for (int i = 0; i < 20; ++i) rad(grid, mouse, Qt::ControlModifier);
    CHECK(grid.stepWidth() == static_cast<int>(NoteGrid::kStepWidthMax));
    for (int i = 0; i < 40; ++i) rad(grid, mouse, Qt::ControlModifier, -1);
    CHECK(grid.stepWidth() == static_cast<int>(NoteGrid::kStepWidthMin));
    CHECK(grid.rollXMax() == 0);  // eng: alles passt hinein

    // Alt+Rad: die Hoehe in Schritten von 10 %; die Tonhoehe unter der Maus bleibt
    grid.zoomTime(static_cast<double>(NoteGrid::kStepWidth) / grid.stepWidth(), mouse.x());
    const QPoint onE3(grid.xFromStep(8) + 3, grid.yOfPitch(52) + 3);
    rad(grid, onE3, Qt::AltModifier);
    CHECK(grid.rowPercent() == 100 + lumi::ui::Axis::kHeightStep);
    CHECK(grid.rowHeight() == NoteGrid::kRowHeight * 110 / 100);
    CHECK(grid.pitchAt(onE3.y()) == 52);
    CHECK(grid.stepWidth() == NoteGrid::kStepWidth);  // die Zeit nicht
    // ein feines Rad sammelt, bis es eine Raste ist
    QWheelEvent fine(onE3, grid.mapToGlobal(onE3), QPoint(), QPoint(0, 60), Qt::NoButton, Qt::AltModifier,
                     Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(&grid, &fine);
    CHECK(grid.rowPercent() == 110);
    QCoreApplication::sendEvent(&grid, &fine);
    CHECK(grid.rowPercent() == 120);
    // Grenzen der Zeitachse
    for (int i = 0; i < 40; ++i) rad(grid, onE3, Qt::AltModifier);
    CHECK(grid.rowPercent() == lumi::ui::Axis::kHeightMax);
    for (int i = 0; i < 40; ++i) rad(grid, onE3, Qt::AltModifier, -1);
    CHECK(grid.rowPercent() == lumi::ui::Axis::kHeightMin);

    // Ctrl+Alt+Rad: beides
    grid.setRowPercent(100);
    rad(grid, onE3, Qt::ControlModifier | Qt::AltModifier);
    CHECK(grid.stepWidth() == 20);
    CHECK(grid.rowPercent() == 110);
    CHECK(grid.zoomChanged());

    // das Rad allein rollt weiter die Tonhoehen, Shift+Rad die Zeit — ohne zu zoomen
    const int y = grid.rollY();
    rad(grid, onE3, Qt::NoModifier, -1);
    CHECK(grid.rollY() > y);
    CHECK(grid.rowPercent() == 110);

    // Fit: das ganze Muster in der Breite, die Noten in der Hoehe
    grid.fitTo();
    CHECK(grid.rollXMax() == 0);
    CHECK(grid.stepWidth() * 64 <= grid.viewWidth());
    CHECK(grid.yOfPitch(64) >= grid.gridTop());
    CHECK(grid.yOfPitch(40) + grid.rowHeight() <= grid.loudnessTop());
    CHECK(grid.rowPercent() % lumi::ui::Axis::kHeightStep == 0);

    // ein Klick trifft auch gezoomt die richtige Note
    const QPoint onE4(grid.xFromStep(40) + 2, grid.yOfPitch(64) + 1);
    CHECK(grid.noteAt(onE4) == 2);
}

TEST_CASE("Loop editor zoom: drum editor — Ctrl+wheel the time; Alt+wheel the tracks; Fit")
{
    Application application;
    Loop loop;
    Pattern reason;
    reason.name = QStringLiteral("Grund");
    reason.bars = 4;
    reason.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
                    {QStringLiteral("Snare"), QStringLiteral("kit:snare"), 0.8, 0.0, false}};
    reason.rows = {std::vector<double>(64, 0.0), std::vector<double>(64, 0.0)};
    reason.rows[0][0] = 1.0;
    reason.rows[1][36] = 1.0;
    loop.pattern = {reason};
    loop.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("Grund"), 0, 1}}}};

    DrumEditor editor;
    REQUIRE(editor.showPattern(loop, QStringLiteral("Grund")));
    editor.resize(1000, 520);
    editor.setAttribute(Qt::WA_DontShowOnScreen);
    editor.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
    QCoreApplication::processEvents();
    StepGrid* grid = editor.grid();
    REQUIRE(grid != nullptr);
    CHECK(grid->stepWidth() == StepGrid::kStepWidth);
    CHECK_FALSE(grid->zoomChanged());

    // Ctrl+Rad: die Zeit, Faktor 1,25; die Stelle unter der Maus bleibt im Fenster
    auto* scrollArea = editor.findChild<QScrollArea*>();
    REQUIRE(scrollArea != nullptr);
    const QPoint mouse(grid->xFromStep(20) + 3, grid->yFromTrack(0) + 5);
    const int inWindow = mouse.x() - scrollArea->horizontalScrollBar()->value();
    rad(*grid, mouse, Qt::ControlModifier);
    CHECK(grid->stepWidth() == 15);
    CHECK(grid->width() == grid->sizeHint().width());
    const int now = grid->stepAt(inWindow + scrollArea->horizontalScrollBar()->value());
    CHECK((now == 20 || now == -1));  // derselbe Schritt (oder die Luft dahinter)
    CHECK(grid->stepAt(grid->xFromStep(36) + 1) == 36);  // ein Klick trifft gezoomt den richtigen

    // Alt+Rad: die Spuren hoeher, die Kopfzeilen links wachsen mit; unter 100 % geht es nicht
    rad(*grid, mouse, Qt::AltModifier);
    CHECK(grid->rowPercent() == 110);
    CHECK(grid->yFromTrack(1) == StepGrid::kHeaderHeight + StepGrid::kRowHeight * 110 / 100);
    QCoreApplication::processEvents();
    const auto series = editor.findChildren<QWidget*>();
    int fitting = 0;
    for (QWidget* w : series)
        if (w->property("spur").isValid() && w->minimumHeight() == grid->rowHeight()) ++fitting;
    CHECK(fitting == 2);  // die zwei Kopfzeilen
    for (int i = 0; i < 5; ++i) rad(*grid, mouse, Qt::AltModifier, -1);
    CHECK(grid->rowPercent() == StepGrid::kRowPercentMin);

    // das Rad allein zoomt nicht
    rad(*grid, mouse, Qt::NoModifier, -1);
    CHECK(grid->stepWidth() == 15);

    // Fit: das ganze Muster in der Breite
    auto* fit = editor.findChild<QPushButton*>(QStringLiteral("drumFit"));
    REQUIRE(fit != nullptr);
    CHECK(fit->toolTip().contains(QStringLiteral("Alt+Wheel")));
    rad(*grid, mouse, Qt::AltModifier);
    fit->click();
    QCoreApplication::processEvents();
    CHECK(grid->width() <= scrollArea->viewport()->width());
    CHECK(grid->rowPercent() == 100);
}

TEST_CASE("Loop editor zoom: instrument editor — the button Fit and the scroll bars")
{
    Application application;
    InstrumentEditor editor;
    Loop loop;
    Pattern m = pattern();
    m.name = QStringLiteral("Mel");
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    editor.resize(900, 420);
    editor.setAttribute(Qt::WA_DontShowOnScreen);
    editor.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
    QCoreApplication::processEvents();
    auto* fit = editor.findChild<QPushButton*>(QStringLiteral("instrumentFit"));
    REQUIRE(fit != nullptr);
    CHECK(fit->toolTip().contains(QStringLiteral("Ctrl+Wheel")));
    NoteGrid* grid = editor.grid();
    CHECK(grid->rollXMax() > 0);  // 64 Schritte zu 16 px passen nicht in 900 px
    fit->click();
    CHECK(grid->rollXMax() == 0);
    CHECK(grid->zoomChanged());
}
