/**
 ****************************************************************************************
 * @file   test_LoopEditorZoom.cpp
 * @brief  Zoom in the editors of the loop (decision Patrik E-Z1 a, S135): Ctrl+wheel the
 *         time, Alt+wheel the height, Ctrl+Alt+wheel both, Fit — like the timeline (S102)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound and without a shown window; the grids receive the wheel as an event.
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

/// The wheel at `place` with these keys, one notch (120) in or out.
void wheel(QWidget& target, QPoint place, Qt::KeyboardModifiers keys, int notches = 1)
{
    QWheelEvent e(place, target.mapToGlobal(place), QPoint(), QPoint(0, 120 * notches), Qt::NoButton, keys,
                  Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(&target, &e);
}

/// A pattern over four bars, notes from E2 to E4.
Pattern pattern()
{
    Pattern m;
    m.kind = PatternKind::Instrument;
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

    // Ctrl+wheel in: factor 1.25 like the timeline; the step below the mouse stays put
    const QPoint mouse(grid.xFromStep(10) + 3, grid.yOfPitch(52) + 2);
    wheel(grid, mouse, Qt::ControlModifier);
    CHECK(grid.stepWidth() == 20);
    CHECK(grid.stepAt(mouse.x()) == 10);
    CHECK(grid.rowPercent() == 100);
    CHECK(scrolled > 0);
    // further in, up to the limit; it stays there
    for (int i = 0; i < 20; ++i) wheel(grid, mouse, Qt::ControlModifier);
    CHECK(grid.stepWidth() == static_cast<int>(NoteGrid::kStepWidthMax));
    for (int i = 0; i < 40; ++i) wheel(grid, mouse, Qt::ControlModifier, -1);
    CHECK(grid.stepWidth() == static_cast<int>(NoteGrid::kStepWidthMin));
    CHECK(grid.rollXMax() == 0);  // narrow: everything fits in

    // Alt+wheel: the height in steps of 10 %; the pitch below the mouse stays
    grid.zoomTime(static_cast<double>(NoteGrid::kStepWidth) / grid.stepWidth(), mouse.x());
    const QPoint onE3(grid.xFromStep(8) + 3, grid.yOfPitch(52) + 3);
    wheel(grid, onE3, Qt::AltModifier);
    CHECK(grid.rowPercent() == 100 + lumi::ui::Axis::kHeightStep);
    CHECK(grid.rowHeight() == NoteGrid::kRowHeight * 110 / 100);
    CHECK(grid.pitchAt(onE3.y()) == 52);
    CHECK(grid.stepWidth() == NoteGrid::kStepWidth);  // not the time
    // a fine wheel accumulates until it is one notch
    QWheelEvent fine(onE3, grid.mapToGlobal(onE3), QPoint(), QPoint(0, 60), Qt::NoButton, Qt::AltModifier,
                     Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(&grid, &fine);
    CHECK(grid.rowPercent() == 110);
    QCoreApplication::sendEvent(&grid, &fine);
    CHECK(grid.rowPercent() == 120);
    // Limits of the timeline
    for (int i = 0; i < 40; ++i) wheel(grid, onE3, Qt::AltModifier);
    CHECK(grid.rowPercent() == lumi::ui::Axis::kHeightMax);
    for (int i = 0; i < 40; ++i) wheel(grid, onE3, Qt::AltModifier, -1);
    CHECK(grid.rowPercent() == lumi::ui::Axis::kHeightMin);

    // Ctrl+Alt+wheel: both
    grid.setRowPercent(100);
    wheel(grid, onE3, Qt::ControlModifier | Qt::AltModifier);
    CHECK(grid.stepWidth() == 20);
    CHECK(grid.rowPercent() == 110);
    CHECK(grid.zoomChanged());

    // the wheel alone still scrolls the pitches, Shift+wheel the time — without zooming
    const int y = grid.rollY();
    wheel(grid, onE3, Qt::NoModifier, -1);
    CHECK(grid.rollY() > y);
    CHECK(grid.rowPercent() == 110);

    // Fit: the whole pattern in the width, the notes in the height
    grid.fitTo();
    CHECK(grid.rollXMax() == 0);
    CHECK(grid.stepWidth() * 64 <= grid.viewWidth());
    CHECK(grid.yOfPitch(64) >= grid.gridTop());
    CHECK(grid.yOfPitch(40) + grid.rowHeight() <= grid.loudnessTop());
    CHECK(grid.rowPercent() % lumi::ui::Axis::kHeightStep == 0);

    // a click hits the right note even when zoomed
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
    editor.show();  // the layout is only settled after showing; nothing appears on the screen
    QCoreApplication::processEvents();
    StepGrid* grid = editor.grid();
    REQUIRE(grid != nullptr);
    CHECK(grid->stepWidth() == StepGrid::kStepWidth);
    CHECK_FALSE(grid->zoomChanged());

    // Ctrl+wheel: the time, factor 1.25; the position below the mouse stays in the window
    auto* scrollArea = editor.findChild<QScrollArea*>();
    REQUIRE(scrollArea != nullptr);
    const QPoint mouse(grid->xFromStep(20) + 3, grid->yFromTrack(0) + 5);
    const int inWindow = mouse.x() - scrollArea->horizontalScrollBar()->value();
    wheel(*grid, mouse, Qt::ControlModifier);
    CHECK(grid->stepWidth() == 15);
    CHECK(grid->width() == grid->sizeHint().width());
    const int now = grid->stepAt(inWindow + scrollArea->horizontalScrollBar()->value());
    CHECK((now == 20 || now == -1));  // the same step (or the space behind it)
    CHECK(grid->stepAt(grid->xFromStep(36) + 1) == 36);  // a click hits the right one when zoomed

    // Alt+wheel: the tracks higher, the header rows on the left grow along; below 100 % is not possible
    wheel(*grid, mouse, Qt::AltModifier);
    CHECK(grid->rowPercent() == 110);
    CHECK(grid->yFromTrack(1) == StepGrid::kHeaderHeight + StepGrid::kRowHeight * 110 / 100);
    QCoreApplication::processEvents();
    const auto series = editor.findChildren<QWidget*>();
    int fitting = 0;
    for (QWidget* w : series)
        if (w->property("spur").isValid() && w->minimumHeight() == grid->rowHeight()) ++fitting;
    CHECK(fitting == 2);  // the two header rows
    for (int i = 0; i < 5; ++i) wheel(*grid, mouse, Qt::AltModifier, -1);
    CHECK(grid->rowPercent() == StepGrid::kRowPercentMin);

    // the wheel alone does not zoom
    wheel(*grid, mouse, Qt::NoModifier, -1);
    CHECK(grid->stepWidth() == 15);

    // Fit: the whole pattern in the width
    auto* fit = editor.findChild<QPushButton*>(QStringLiteral("drumFit"));
    REQUIRE(fit != nullptr);
    CHECK(fit->toolTip().contains(QStringLiteral("Alt+Wheel")));
    wheel(*grid, mouse, Qt::AltModifier);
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
    editor.show();  // the layout is only settled after showing; nothing appears on the screen
    QCoreApplication::processEvents();
    auto* fit = editor.findChild<QPushButton*>(QStringLiteral("instrumentFit"));
    REQUIRE(fit != nullptr);
    CHECK(fit->toolTip().contains(QStringLiteral("Ctrl+Wheel")));
    NoteGrid* grid = editor.grid();
    CHECK(grid->rollXMax() > 0);  // 64 steps of 16 px do not fit into 900 px
    fit->click();
    CHECK(grid->rollXMax() == 0);
    CHECK(grid->zoomChanged());
}
