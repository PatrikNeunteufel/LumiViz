/**
 * @file test_LoopDrumEditor.cpp
 * @brief Loop, stage 6b: the drum editor — the functions on the pattern
 *        (`loop/Editing`), the step grid and the window of the editor,
 *        plus the way through the panel with undo
 *        (docs/audio/Loop_Konzept.md §4d)
 *
 * Without sound and without a window: grid, editor and panel are not shown,
 * the mouse arrives as an event. "Play pattern" and the peak of the sum are
 * in `test_LoopLoopPlayer.cpp` (the fake engine exists there).
 */

#include <doctest.h>

#include "FakeRecording.hpp"
#include "loop/RecordingWindow.hpp"
#include "loop/Editing.hpp"
#include "loop/DrumEditor.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/Kit.hpp"  // librarySounds
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/Sample.hpp"
#include "loop/SignalPath.hpp"
#include "loop/BarRuler.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QKeyEvent>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QToolButton>

#include <memory>
#include <vector>

using namespace lumi::loop;

namespace
{

/// A base "Grund" (4 bars, 16 steps per bar) with kick and snare, in
/// Drums twice in a row (0 to 8) and once from bar 8; behind it in
/// Drums a second base "Fill" from bar 12.
Loop probe()
{
    Loop loop;
    Pattern reason;
    reason.name = QStringLiteral("Grund");
    reason.bars = 4;
    reason.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
                    {QStringLiteral("Snare"), QStringLiteral("kit:snare"), 0.8, 0.0, false}};
    reason.rows = {std::vector<double>(64, 0.0), std::vector<double>(64, 0.0)};
    for (int bar = 0; bar < 4; ++bar)
    {
        reason.rows[0][static_cast<std::size_t>(bar * 16)] = 1.0;       // beat 1
        reason.rows[0][static_cast<std::size_t>(bar * 16 + 8)] = 0.5;   // beat 3
        reason.rows[1][static_cast<std::size_t>(bar * 16 + 4)] = 1.0;   // beat 2
        reason.rows[1][static_cast<std::size_t>(bar * 16 + 13)] = 0.7;  // in beat 4, second sixteenth
    }
    Pattern fill;
    fill.name = QStringLiteral("Fill");
    fill.bars = 4;
    loop.pattern = {reason, fill};
    loop.channels = {{QStringLiteral("Drums"),
                     true,
                     {{QStringLiteral("Grund"), 0, 1}, {QStringLiteral("Grund"), 4, 1}, {QStringLiteral("Fill"), 12, 1}}},
                    {QStringLiteral("Perc"), true, {{QStringLiteral("Grund"), 8, 1}}}};
    loop.sanitize();  // since stage 15l: the ids of the channels
    return loop;
}

bool isInOrder(const Loop& loop)
{
    Loop sanitized = loop;
    QStringList report;
    sanitized.sanitize(&report);
    return report.isEmpty() && sanitized == loop;
}

void mouse(QWidget& target, QEvent::Type kind, QPoint place, Qt::MouseButton pianoKey, Qt::MouseButtons keys)
{
    QMouseEvent event(kind, QPointF(place), QPointF(target.mapToGlobal(place)), pianoKey, keys, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &event);
}

void click(QWidget& target, QPoint place)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton);
}

/// A click with the Shift key held (in the row of the bars: the insertion marker, B4 b).
void shiftClick(QWidget& target, QPoint place)
{
    for (const auto& [kind, keys] : {std::pair{QEvent::MouseButtonPress, Qt::MouseButtons(Qt::LeftButton)},
                                      std::pair{QEvent::MouseButtonRelease, Qt::MouseButtons(Qt::NoButton)}})
    {
        QMouseEvent event(kind, QPointF(place), QPointF(target.mapToGlobal(place)), Qt::LeftButton, keys, Qt::ShiftModifier);
        QCoreApplication::sendEvent(&target, &event);
    }
}

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopDrumEditor"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

}  // namespace

TEST_SUITE("LoopDrumEditor")
{
    TEST_CASE("Loop editing: detach a clip from its base")
    {
        Loop loop = probe();
        REQUIRE(isInOrder(loop));
        CHECK(baseUsers(loop, QStringLiteral("Grund")) == 3);
        CHECK(newBaseFrom(loop, 0, 1) == QStringLiteral("Grund 2"));
        CHECK(loop.channels[0].clips[1].pattern == QStringLiteral("Grund 2"));
        CHECK(baseUsers(loop, QStringLiteral("Grund")) == 2);
        REQUIRE(loop.findPattern(QStringLiteral("Grund 2")) != nullptr);
        // the copy carries the same content
        Pattern copy = *loop.findPattern(QStringLiteral("Grund 2"));
        copy.name = QStringLiteral("Grund");
        CHECK(copy == *loop.findPattern(QStringLiteral("Grund")));
        // the next free name
        CHECK(newBaseFrom(loop, 1, 0) == QStringLiteral("Grund 3"));
        // the last clip of the base: the original goes along
        CHECK(newBaseFrom(loop, 0, 0) == QStringLiteral("Grund 4"));
        CHECK(loop.findPattern(QStringLiteral("Grund")) == nullptr);
        CHECK(newBaseFrom(loop, 0, 9).isEmpty());
        CHECK(isInOrder(loop));
    }

    TEST_CASE("Loop editing: the length of the pattern — its clips grow along and clips behind move on")
    {
        Loop loop = probe();
        REQUIRE(setPatternBars(loop, QStringLiteral("Grund"), 6));
        const Pattern* reason = loop.findPattern(QStringLiteral("Grund"));
        REQUIRE(reason != nullptr);
        CHECK(reason->bars == 6);
        CHECK(reason->rows[0].size() == 96);
        CHECK(reason->rows[0][48] == 1.0);  // what was there stays
        CHECK(reason->rows[0][64] == 0.0);  // silence is appended
        // Drums: 0 to 6, then 6 to 12 (moves from 4), Fill stays at 12
        CHECK(loop.channels[0].clips[0].startBar == 0);
        CHECK(loop.channels[0].clips[1].startBar == 6);
        CHECK(loop.channels[0].clips[2].startBar == 12);
        CHECK(loop.channels[1].clips[0].startBar == 8);
        CHECK(isInOrder(loop));

        // even longer: now Fill moves too
        REQUIRE(setPatternBars(loop, QStringLiteral("Grund"), 8));
        CHECK(loop.channels[0].clips[1].startBar == 8);
        CHECK(loop.channels[0].clips[2].startBar == 16);
        // shorter cuts off at the back; the clips stay where they are
        REQUIRE(setPatternBars(loop, QStringLiteral("Grund"), 4));
        CHECK(loop.findPattern(QStringLiteral("Grund"))->rows[0].size() == 64);
        CHECK(loop.channels[0].clips[1].startBar == 8);
        // within their limits
        REQUIRE(setPatternBars(loop, QStringLiteral("Grund"), 0));
        CHECK(loop.findPattern(QStringLiteral("Grund"))->bars == kBarsMin);
        REQUIRE(setPatternBars(loop, QStringLiteral("Grund"), 999));
        CHECK(loop.findPattern(QStringLiteral("Grund"))->bars == kBarsMax);
        CHECK_FALSE(setPatternBars(loop, QStringLiteral("gibt es nicht"), 8));
        CHECK(isInOrder(loop));
    }

    TEST_CASE("Loop editing: the grid — every step stays at its position in the bar where it still exists")
    {
        Loop loop = probe();
        CHECK_FALSE(setGrid(loop, 4, 4));  // already so
        // coarser: two steps per beat — the eighths stay, the sixteenths in between go
        REQUIRE(setGrid(loop, 4, 2));
        CHECK(loop.stepsPerBar() == 8);
        const Pattern* reason = loop.findPattern(QStringLiteral("Grund"));
        REQUIRE(reason->rows[0].size() == 32);
        CHECK(reason->rows[0][0] == 1.0);   // beat 1
        CHECK(reason->rows[0][4] == 0.5);   // beat 3
        CHECK(reason->rows[1][2] == 1.0);   // beat 2
        CHECK(reason->rows[1][6] == 0.0);   // the second sixteenth in beat 4 no longer exists
        CHECK(reason->rows[1][7] == 0.0);
        CHECK(isInOrder(loop));

        // finer: each step is where it was
        Loop fine = probe();
        REQUIRE(setGrid(fine, 4, 8));
        const Pattern* f = fine.findPattern(QStringLiteral("Grund"));
        REQUIRE(f->rows[1].size() == 128);
        CHECK(f->rows[1][8] == 1.0);    // beat 2
        CHECK(f->rows[1][26] == 0.7);   // beat 4, second sixteenth = third thirty-second
        CHECK(f->rows[1][25] == 0.0);
        CHECK(isInOrder(fine));

        // fewer beats per bar: the fourth beat is dropped, the first three stay
        Loop three = probe();
        REQUIRE(setGrid(three, 3, 4));
        const Pattern* d = three.findPattern(QStringLiteral("Grund"));
        REQUIRE(d->rows[0].size() == 48);
        CHECK(d->rows[0][0] == 1.0);
        CHECK(d->rows[0][8] == 0.5);
        CHECK(d->rows[0][12] == 1.0);  // the next bar now starts here
        CHECK(d->rows[1][4] == 1.0);
        CHECK(isInOrder(three));
        // within their limits
        REQUIRE(setGrid(three, 99, 0));
        CHECK(three.beatsPerBar == kGridMax);
        CHECK(three.stepsPerBeat == 1);
    }

    TEST_CASE("Loop editing: append and remove tracks")
    {
        Loop loop = probe();
        const QStringList kit = {QStringLiteral("kit:clap"), QStringLiteral("kit:kick"), QStringLiteral("kit:snare")};
        CHECK(addTrack(loop, QStringLiteral("Grund"), kit) == 2);
        const Pattern* reason = loop.findPattern(QStringLiteral("Grund"));
        CHECK(reason->lanes[2].name == QStringLiteral("Track 1"));
        CHECK(reason->lanes[2].sound == QStringLiteral("kit:clap"));  // the first one the pattern does not play yet
        CHECK(reason->rows[2].size() == 64);
        CHECK(addTrack(loop, QStringLiteral("Grund"), kit) == 3);
        reason = loop.findPattern(QStringLiteral("Grund"));
        CHECK(reason->lanes[3].name == QStringLiteral("Track 2"));
        CHECK(reason->lanes[3].sound.isEmpty());  // all taken
        // an empty pattern gets its first track
        CHECK(addTrack(loop, QStringLiteral("Fill"), {}) == 0);
        CHECK(addTrack(loop, QStringLiteral("gibt es nicht"), kit) == -1);
        CHECK(isInOrder(loop));

        CHECK(deleteTrack(loop, QStringLiteral("Grund"), 0));
        reason = loop.findPattern(QStringLiteral("Grund"));
        REQUIRE(reason->lanes.size() == 3);
        CHECK(reason->lanes[0].name == QStringLiteral("Snare"));
        CHECK(reason->rows[0][4] == 1.0);  // its row came along
        CHECK_FALSE(deleteTrack(loop, QStringLiteral("Grund"), 3));
        CHECK(isInOrder(loop));
    }

    TEST_CASE("Step grid: a click toggles; dragging paints; at the bottom the volume is dragged")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        StepGrid grid;  // not shown: no window
        const Loop loop = probe();
        grid.setPattern(loop.pattern[0], 4, 4);
        CHECK_FALSE(grid.grab().isNull());

        int changes = 0;
        QString mostRecent;
        QObject::connect(&grid, &StepGrid::changed, &grid, [&](const Pattern&, const QString& what) {
            ++changes;
            mostRecent = what;
        });
        int selected = -1;
        QObject::connect(&grid, &StepGrid::trackSelected, &grid, [&](int track) { selected = track; });

        // Geometry: 64 steps, more space between the beats
        const int wide = StepGrid::kStepWidth + StepGrid::kStepGap;
        CHECK(grid.xFromStep(1) - grid.xFromStep(0) == wide);
        CHECK(grid.xFromStep(4) - grid.xFromStep(3) == wide + StepGrid::kBeatGap);
        CHECK(grid.stepAt(grid.xFromStep(13) + 3) == 13);
        CHECK(grid.stepAt(grid.xFromStep(3) + StepGrid::kStepWidth + 1) == -1);  // the gap
        CHECK(grid.stepAt(grid.xFromStep(63) + 3) == 63);
        CHECK(grid.stepAt(grid.xFromStep(64) + 3) == -1);
        CHECK(grid.sizeHint().width() > 64 * wide);
        CHECK(grid.loudnessTop() == grid.yFromTrack(2) + StepGrid::kGapHeight);
        CHECK(grid.track() == 0);  // the first track is the clicked one

        const auto cell = [&](int track, int step) {
            return QPoint(grid.xFromStep(step) + 4, grid.yFromTrack(track) + StepGrid::kRowHeight / 2);
        };

        // a free step goes on, at full volume — and the track is selected
        click(grid, cell(1, 2));
        CHECK(changes == 1);
        CHECK(mostRecent == QStringLiteral("Edit steps"));
        CHECK(grid.pattern().rows[1][2] == 1.0);
        CHECK(selected == 1);
        CHECK(grid.track() == 1);
        // a set one goes off
        click(grid, cell(1, 4));
        CHECK(grid.pattern().rows[1][4] == 0.0);
        CHECK(changes == 2);

        // dragging paints: starting from a free step, all those passed over go on, reported once
        mouse(grid, QEvent::MouseButtonPress, cell(0, 1), Qt::LeftButton, Qt::LeftButton);
        mouse(grid, QEvent::MouseMove, cell(0, 2), Qt::NoButton, Qt::LeftButton);
        mouse(grid, QEvent::MouseMove, cell(0, 3), Qt::NoButton, Qt::LeftButton);
        mouse(grid, QEvent::MouseMove, cell(1, 3), Qt::NoButton, Qt::LeftButton);  // into the row beside it: it stays with
                                                                                   // the track
        mouse(grid, QEvent::MouseButtonRelease, cell(0, 3), Qt::LeftButton, Qt::NoButton);
        CHECK(changes == 3);
        CHECK(grid.pattern().rows[0][1] == 1.0);
        CHECK(grid.pattern().rows[0][2] == 1.0);
        CHECK(grid.pattern().rows[0][3] == 1.0);
        CHECK(grid.pattern().rows[1][3] == 0.0);
        // starting from a set one they go off; a step at half volume too
        mouse(grid, QEvent::MouseButtonPress, cell(0, 8), Qt::LeftButton, Qt::LeftButton);
        mouse(grid, QEvent::MouseMove, cell(0, 3), Qt::NoButton, Qt::LeftButton);
        mouse(grid, QEvent::MouseButtonRelease, cell(0, 3), Qt::LeftButton, Qt::NoButton);
        CHECK(grid.pattern().rows[0][8] == 0.0);
        CHECK(grid.pattern().rows[0][3] == 0.0);
        CHECK(grid.pattern().rows[0][2] == 1.0);  // not passed over (the mouse jumped)
        CHECK(changes == 4);

        // the volume per step of the clicked track (kick): full at the top, half in the middle, off at the very bottom
        REQUIRE(grid.track() == 0);
        const int top = grid.loudnessTop();
        const int high = StepGrid::kLoudnessHeight;
        click(grid, QPoint(grid.xFromStep(0) + 4, top + 3 + (high - 6) / 2));
        CHECK(mostRecent == QStringLiteral("Change step volume"));
        CHECK(grid.pattern().rows[0][0] == doctest::Approx(0.5).epsilon(0.05));
        click(grid, QPoint(grid.xFromStep(5) + 4, top + 3));  // a free step: it goes on
        CHECK(grid.pattern().rows[0][5] == doctest::Approx(1.0));
        click(grid, QPoint(grid.xFromStep(5) + 4, top + high - 2));
        CHECK(grid.pattern().rows[0][5] == 0.0);
        const int previous = changes;
        click(grid, QPoint(grid.xFromStep(6) + 4, top + high - 2));  // off stays off: nothing to report
        CHECK(changes == previous);

        grid.setMarker(17.5);
        CHECK_FALSE(grid.grab().isNull());
    }

    TEST_CASE("Drum editor: mark; copy; insert; shift and rotate several steps")
    {
        // Stage 13b (S113), sketch §4i; decisions V1 a, V2 a, V3 a.
        // probe(): per bar kick on step 0 (1.0) and 8 (0.5), snare on 4 (1.0) and 13 (0.7)
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        DrumEditor editor;  // not shown: no window
        int changes = 0;
        QString mostRecent;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
            ++changes;
            mostRecent = what;
            editor.setLoop(fresh);  // like the panel: the version comes back
        });
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        StepGrid& grid = *editor.grid();
        auto* row = editor.findChild<QLabel*>(QStringLiteral("drumSelection"));
        REQUIRE(row != nullptr);
        const auto kick = [&editor](int step) {
            return editor.loop().findPattern(QStringLiteral("Grund"))->rows[0][static_cast<std::size_t>(step)];
        };
        const auto snare = [&editor](int step) {
            return editor.loop().findPattern(QStringLiteral("Grund"))->rows[1][static_cast<std::size_t>(step)];
        };
        const auto place = [&grid](int track, int step) {
            return QPoint(grid.xFromStep(step) + 3, grid.yFromTrack(track) + 10);
        };
        const auto mouseWith = [&grid](QEvent::Type kind, QPoint where, Qt::MouseButtons keys, Qt::KeyboardModifiers add) {
            QMouseEvent event(kind, QPointF(where), QPointF(grid.mapToGlobal(where)),
                                 kind == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, keys, add);
            QCoreApplication::sendEvent(&grid, &event);
        };
        const auto pianoKey = [&grid](int key, Qt::KeyboardModifiers add = Qt::NoModifier) {
            QKeyEvent event(QEvent::KeyPress, key, add);
            QCoreApplication::sendEvent(&grid, &event);
        };
        const auto frame = [&](int trackFrom, int stepFrom, int trackTo, int stepTo) {
            mouseWith(QEvent::MouseButtonPress, place(trackFrom, stepFrom), Qt::LeftButton, Qt::ShiftModifier);
            mouseWith(QEvent::MouseMove, place(trackTo, stepTo), Qt::LeftButton, Qt::ShiftModifier);
            mouseWith(QEvent::MouseButtonRelease, place(trackTo, stepTo), Qt::NoButton, Qt::ShiftModifier);
        };

        // without a selection the line says how to mark
        CHECK(row->text().startsWith(QStringLiteral("Shift+drag selects steps")));
        CHECK(grid.insertMarker() == 0);

        SUBCASE("Shift+drag marks a range and Ctrl+click a step; none of it changes the pattern")
        {
            frame(0, 0, 1, 15);
            CHECK(grid.marked().size() == 32u);  // the whole range, the empty steps too
            CHECK(grid.isMarked(1, 7));
            CHECK(row->text().startsWith(QStringLiteral("32 steps in 2 tracks selected")));
            // dragged from the lower right to the upper left it is the same range
            frame(1, 15, 0, 0);
            CHECK(grid.marked().size() == 32u);
            // Ctrl+click takes one out and adds one
            mouseWith(QEvent::MouseButtonPress, place(0, 3), Qt::LeftButton, Qt::ControlModifier);
            mouseWith(QEvent::MouseButtonRelease, place(0, 3), Qt::NoButton, Qt::ControlModifier);
            CHECK(grid.marked().size() == 31u);
            CHECK_FALSE(grid.isMarked(0, 3));
            mouseWith(QEvent::MouseButtonPress, place(1, 40), Qt::LeftButton, Qt::ControlModifier);
            mouseWith(QEvent::MouseButtonRelease, place(1, 40), Qt::NoButton, Qt::ControlModifier);
            CHECK(grid.isMarked(1, 40));
            CHECK(changes == 0);
            CHECK(kick(3) == 0.0);  // the Ctrl+click has not set the step
            // a click without a key still sets a step — the marks stay
            click(grid, place(0, 3));
            CHECK(kick(3) == 1.0);
            CHECK(grid.marked().size() == 32u);
            pianoKey(Qt::Key_Escape);
            CHECK(grid.marked().empty());
            pianoKey(Qt::Key_A, Qt::ControlModifier);
            CHECK(grid.marked().size() == 128u);
        }
        SUBCASE("Ctrl+C and Ctrl+V: the copy replaces the range at the insert marker and the marker moves on")
        {
            click(grid, place(0, 33));  // in the third bar a step that the first does not have
            REQUIRE(kick(33) == 1.0);
            frame(0, 0, 1, 15);
            pianoKey(Qt::Key_C, Qt::ControlModifier);
            CHECK(grid.hasCopy());
            // Shift+click in the row of the bars sets the marker (B4 b; a click sets the playhead)
            shiftClick(grid, QPoint(grid.xFromStep(32) + 3, 5));
            CHECK(grid.insertMarker() == 32);
            const int previous = changes;
            pianoKey(Qt::Key_V, Qt::ControlModifier);
            CHECK(changes == previous + 1);
            CHECK(mostRecent == QStringLiteral("Paste steps"));
            CHECK(kick(33) == 0.0);  // V1 a: where the copy is empty, it is empty afterwards
            CHECK(kick(32) == 1.0);
            CHECK(snare(45) == 0.7);
            CHECK(grid.insertMarker() == 48);
            CHECK(grid.marked().size() == 32u);  // what was pasted is marked
            CHECK(grid.isMarked(0, 32));
            CHECK(isInOrder(editor.loop()));
            // behind the end nothing fits any more: the editor says so
            shiftClick(grid, QPoint(grid.xFromStep(63) + StepGrid::kStepWidth + 2, 5));
            CHECK(grid.insertMarker() == 64);
            pianoKey(Qt::Key_V, Qt::ControlModifier);
            CHECK(changes == previous + 1);
            CHECK(grid.message() == QStringLiteral("4 step(s) did not fit into the pattern"));
            CHECK(row->text().startsWith(QStringLiteral("4 step(s) did not fit into the pattern")));
            // half beyond the end: the front part is pasted, the rest is counted
            grid.setInsertMarker(56);
            pianoKey(Qt::Key_V, Qt::ControlModifier);
            CHECK(kick(56) == 1.0);
            CHECK(grid.message() == QStringLiteral("2 step(s) did not fit into the pattern"));
        }
        SUBCASE("adding leaves what is set at the target; Ctrl+X clears the source")
        {
            click(grid, place(0, 33));
            frame(0, 0, 0, 15);  // only the kick in the first bar
            pianoKey(Qt::Key_X, Qt::ControlModifier);
            CHECK(mostRecent == QStringLiteral("Clear steps"));
            CHECK(kick(0) == 0.0);
            CHECK(kick(8) == 0.0);
            // the copy (kick on 0 and 8) two steps after the start of the bar: to 34 and 42
            grid.setInsertMarker(34);
            pianoKey(Qt::Key_V, Qt::ControlModifier | Qt::ShiftModifier);
            CHECK(mostRecent == QStringLiteral("Paste steps, keep existing"));
            CHECK(kick(34) == 1.0);
            CHECK(kick(42) == 0.5);
            CHECK(kick(33) == 1.0);  // lay on an empty step in the range of the copy — and stays
            CHECK(kick(40) == 0.5);
            CHECK(snare(36) == 1.0); // the snare was not in the copy
        }
        SUBCASE("scattered steps: only their positions are written (V2 a)")
        {
            grid.mark({{0, 0}, {0, 8}});
            REQUIRE(grid.copy());
            click(grid, place(0, 20));  // one step between the targets
            REQUIRE(grid.insertAt({0, 17}, true));
            CHECK(kick(17) == 1.0);
            CHECK(kick(25) == 0.5);
            CHECK(kick(20) == 1.0);  // untouched
            CHECK(grid.marked() == std::vector<StepPlace>{{0, 17}, {0, 25}});
            // Paste here into a different track
            REQUIRE(grid.insertAt({1, 0}, true));
            CHECK(snare(0) == 1.0);
            CHECK(snare(8) == 0.5);
        }
        SUBCASE("the arrow keys shift — what is passed over on the way stays; at the edge it ends")
        {
            grid.mark({{0, 0}});
            for (int i = 0; i < 8; ++i) pianoKey(Qt::Key_Right);
            CHECK(mostRecent == QStringLiteral("Move steps"));
            CHECK(changes == 8);
            CHECK(kick(0) == 0.0);
            CHECK(kick(8) == 1.0);  // now lies on the soft kick of step 8
            pianoKey(Qt::Key_Right);
            CHECK(kick(9) == 1.0);
            CHECK(kick(8) == 0.5);  // the one passed over is there again
            CHECK(grid.marked() == std::vector<StepPlace>{{0, 9}});
            pianoKey(Qt::Key_Down);
            CHECK(snare(9) == 1.0);
            CHECK(kick(9) == 0.0);
            // at the border: there is no further track below the snare (V3 a)
            const int previous = changes;
            pianoKey(Qt::Key_Down);
            CHECK(changes == previous);
            CHECK(snare(9) == 1.0);
            // likewise on the left at the start, for the whole selection
            grid.mark({{0, 16}, {1, 20}, {1, 0}});
            pianoKey(Qt::Key_Left);
            CHECK(changes == previous);
            CHECK(kick(16) == 1.0);
            CHECK(isInOrder(editor.loop()));
        }
        SUBCASE("Alt+arrow rotates in a circle; Del clears; Ctrl+D appends the selection once more")
        {
            grid.mark({{1, 61}});  // the soft snare in the last bar
            for (int i = 0; i < 3; ++i) pianoKey(Qt::Key_Right, Qt::AltModifier);
            CHECK(mostRecent == QStringLiteral("Rotate steps"));
            CHECK(snare(61) == 0.0);
            CHECK(snare(0) == 0.7);  // out at the back, in at the front
            pianoKey(Qt::Key_Left, Qt::AltModifier);
            CHECK(snare(63) == 0.7);
            CHECK(snare(0) == 0.0);

            grid.mark({{0, 0}, {0, 8}});
            pianoKey(Qt::Key_Delete);
            CHECK(mostRecent == QStringLiteral("Clear steps"));
            CHECK(kick(0) == 0.0);
            CHECK(kick(8) == 0.0);

            frame(1, 0, 1, 7);  // the snare, first half of the bar (one hit on 4)
            click(grid, place(1, 9));  // behind it a step that the copy replaces
            pianoKey(Qt::Key_D, Qt::ControlModifier);
            CHECK(mostRecent == QStringLiteral("Duplicate steps"));
            CHECK(snare(12) == 1.0);
            CHECK(snare(9) == 0.0);
            CHECK(snare(13) == 0.0);  // the soft snare on 13 lay in the target and is replaced
            CHECK(grid.marked().size() == 8u);
            CHECK(grid.isMarked(1, 8));
        }
        SUBCASE("the check mark Right-click deletes: off the right-click opens the menu; on it clears the step")
        {
            // Patrik's request S113; the app remembers the setting
            auto* checkBox = editor.findChild<QCheckBox*>(QStringLiteral("drumRightClickDeletes"));
            REQUIRE(checkBox != nullptr);
            CHECK_FALSE(checkBox->isChecked());  // fresh settings: off
            CHECK_FALSE(grid.rightClickDeletes());
            const auto right = [&](QPoint where) {
                QMouseEvent event(QEvent::MouseButtonPress, QPointF(where), QPointF(grid.mapToGlobal(where)),
                                     Qt::RightButton, Qt::RightButton, Qt::NoModifier);
                QCoreApplication::sendEvent(&grid, &event);
            };
            right(place(0, 0));
            CHECK(changes == 0);  // off: the right click clears nothing
            CHECK(kick(0) == 1.0);
            // what the menu does for the step below the mouse
            REQUIRE(grid.clearStep({0, 0}));
            CHECK(mostRecent == QStringLiteral("Clear step"));
            CHECK(kick(0) == 0.0);
            CHECK_FALSE(grid.clearStep({0, 0}));  // already off

            checkBox->setChecked(true);
            CHECK(grid.rightClickDeletes());
            CHECK(QSettings().value(QStringLiteral("loop/drumRightClickDeletes")).toBool());
            right(place(0, 8));
            CHECK(kick(8) == 0.0);
            CHECK(mostRecent == QStringLiteral("Clear step"));
            const int previous = changes;
            right(place(0, 9));  // an empty step: nothing to clear
            CHECK(changes == previous);
            // on one of several marked ones it does not clear (the menu opens there)
            grid.mark({{1, 4}, {1, 13}});
            right(place(1, 4));
            CHECK(changes == previous);
            CHECK(snare(4) == 1.0);
            // a new window knows the setting
            DrumEditor second;
            auto* secondCheckBox = second.findChild<QCheckBox*>(QStringLiteral("drumRightClickDeletes"));
            REQUIRE(secondCheckBox != nullptr);
            CHECK(secondCheckBox->isChecked());
            CHECK(second.grid()->rightClickDeletes());
        }
        SUBCASE("the image: marked steps have a border and the insert marker is in the header")
        {
            frame(0, 0, 1, 15);
            grid.setInsertMarker(24);  // in the visible part: bar 2, third beat
            const QImage image = editor.grab().toImage();
            CHECK_FALSE(image.isNull());
            if (const QString file = qEnvironmentVariable("LUMIVIZ_DRUM_MARKS_IMAGE"); !file.isEmpty())
                CHECK(image.save(file));
        }
    }

    TEST_CASE("Drum editor: shows a base; every change is a new version of the loop")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        DrumEditor editor;  // not shown: no window
        editor.setKitSounds({QStringLiteral("kit:clap"), QStringLiteral("kit:kick"), QStringLiteral("kit:snare")});
        int changes = 0;
        QString mostRecent;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
            ++changes;
            mostRecent = what;
            editor.setLoop(fresh);  // like the panel: the version comes back
        });

        CHECK_FALSE(editor.showPattern(probe(), QStringLiteral("gibt es nicht")));
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        CHECK(editor.windowTitle() == QStringLiteral("Drum pattern: Grund"));
        auto* basis = editor.findChild<QLabel*>(QStringLiteral("drumBase"));
        auto* users = editor.findChild<QLabel*>(QStringLiteral("drumUsers"));
        auto* bars = editor.findChild<QSpinBox*>(QStringLiteral("drumBars"));
        // Stage 15a (RS1 a): the grid is only shown as text here — it is set in the loop panel
        auto* gridText = editor.findChild<QLabel*>(QStringLiteral("drumGrid"));
        auto* offset = editor.findChild<QDoubleSpinBox*>(QStringLiteral("drumSwingOffset"));
        auto* isPlaying = editor.findChild<QLabel*>(QStringLiteral("drumSwingPlays"));
        CHECK(editor.findChild<QSpinBox*>(QStringLiteral("drumBeats")) == nullptr);
        CHECK(editor.findChild<QDoubleSpinBox*>(QStringLiteral("drumSwing")) == nullptr);
        auto* loudness = editor.findChild<QLabel*>(QStringLiteral("drumStepVolume"));
        auto* peak = editor.findChild<QLabel*>(QStringLiteral("drumPeak"));
        auto* play = editor.findChild<QPushButton*>(QStringLiteral("drumPlay"));
        REQUIRE(basis != nullptr);
        REQUIRE(users != nullptr);
        REQUIRE(bars != nullptr);
        REQUIRE(gridText != nullptr);
        REQUIRE(offset != nullptr);
        REQUIRE(isPlaying != nullptr);
        REQUIRE(loudness != nullptr);
        REQUIRE(peak != nullptr);
        REQUIRE(play != nullptr);
        CHECK(basis->text() == QStringLiteral("Grund"));
        CHECK(users->text().contains(QStringLiteral("used by 3 clips")));
        CHECK(bars->value() == 4);
        CHECK(gridText->text() == QStringLiteral("Grid of the loop: 4 beats per bar · 4 steps per beat · swing 0 %"));
        CHECK_FALSE(gridText->isEnabled());  // gray: information only
        CHECK(offset->value() == 0.0);
        CHECK(isPlaying->text() == QStringLiteral("plays 0 %"));
        CHECK(loudness->text() == QStringLiteral("Step volume: Kick"));
        CHECK(editor.grid()->pattern() == probe().pattern[0]);
        CHECK_FALSE(editor.grab().isNull());
        CHECK(changes == 0);  // showing changes nothing

        // the bars: the field reports, the clips grow along
        bars->setValue(6);
        CHECK(mostRecent == QStringLiteral("Change pattern length"));
        CHECK(editor.loop().findPattern(QStringLiteral("Grund"))->bars == 6);
        CHECK(editor.loop().channels[0].clips[1].startBar == 6);
        CHECK(editor.grid()->pattern().rows[0].size() == 96);
        // the grid of the whole loop comes from the panel (setLoop) and is then shown
        {
            Loop different = editor.loop();
            REQUIRE(setGrid(different, 3, 4));
            different.swing = 0.25;
            editor.setLoop(different);
        }
        CHECK(gridText->text() == QStringLiteral("Grid of the loop: 3 beats per bar · 4 steps per beat · swing 25 %"));
        CHECK(isPlaying->text() == QStringLiteral("plays 25 %"));
        // the swing offset of this pattern (RS1-1 a): the field reports, loop + offset is played
        offset->setValue(-10.0);
        CHECK(mostRecent == QStringLiteral("Change swing offset"));
        CHECK(editor.loop().findPattern(QStringLiteral("Grund"))->swingOffset == doctest::Approx(-0.1));
        CHECK(isPlaying->text() == QStringLiteral("plays 15 %"));
        const int previous = changes;
        editor.setSwingOffset(-0.1);  // the same value: no step for undo
        CHECK(changes == previous);
        editor.setSwingOffset(-0.5);  // more than the loop swings: 0 is played
        CHECK(isPlaying->text() == QStringLiteral("plays 0 %"));
        editor.setSwingOffset(0.0);

        // Tracks
        editor.addTrack();
        CHECK(mostRecent == QStringLiteral("Add track"));
        const Pattern* reason = editor.loop().findPattern(QStringLiteral("Grund"));
        REQUIRE(reason->lanes.size() == 3);
        CHECK(reason->lanes[2].sound == QStringLiteral("kit:clap"));
        CHECK(loudness->text() == QStringLiteral("Step volume: Track 1"));  // the new track is the clicked one
        editor.renameTrack(2, QStringLiteral(" Clap "));
        editor.setSound(2, QStringLiteral("C:/samples/hand.wav"));
        editor.setLoudness(2, 0.6);
        editor.setPan(2, -0.3);
        editor.setMuted(2, true);
        reason = editor.loop().findPattern(QStringLiteral("Grund"));
        CHECK(reason->lanes[2].name == QStringLiteral("Clap"));
        CHECK(reason->lanes[2].sound == QStringLiteral("C:/samples/hand.wav"));
        CHECK(reason->lanes[2].loudness == doctest::Approx(0.6));
        CHECK(reason->lanes[2].pan == doctest::Approx(-0.3));
        CHECK(reason->lanes[2].muted);
        CHECK(mostRecent == QStringLiteral("Mute track"));
        CHECK_FALSE(editor.grab().isNull());
        // `LUMIVIZ_DRUM_EDITOR_IMAGE=<datei.png>` stores an image of the editor
        if (const QString image = qEnvironmentVariable("LUMIVIZ_DRUM_EDITOR_IMAGE"); !image.isEmpty())
        {
            editor.grid()->setMarker(9.5);
            editor.setPeak(0.84);
            CHECK(editor.grab().save(image));
            editor.grid()->setMarker(-1.0);
            editor.setPeak(-1.0);
        }

        // a step in the grid becomes a version of the loop
        StepGrid* grid = editor.grid();
        click(*grid, QPoint(grid->xFromStep(2) + 4, grid->yFromTrack(2) + StepGrid::kRowHeight / 2));
        CHECK(mostRecent == QStringLiteral("Edit steps"));
        CHECK(editor.loop().findPattern(QStringLiteral("Grund"))->rows[2][2] == 1.0);

        editor.deleteTrack(2);
        CHECK(mostRecent == QStringLiteral("Remove track"));
        CHECK(editor.loop().findPattern(QStringLiteral("Grund"))->lanes.size() == 2);

        // a pattern without tracks (finding Patrik S111: the empty editor looked torn apart):
        // a hint is there, and a tall window leaves the space at the bottom, not between the rows
        {
            auto* hint = editor.findChild<QLabel*>(QStringLiteral("drumEmptyHint"));
            REQUIRE(hint != nullptr);
            CHECK(hint->isHidden());
            Loop emptyLoop;
            Pattern empty;
            empty.name = QStringLiteral("Leer");
            emptyLoop.pattern = {empty};
            emptyLoop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("Leer"), 0, 1}}}};
            emptyLoop.sanitize();
            DrumEditor emptyEditor;
            REQUIRE(emptyEditor.showPattern(emptyLoop, QStringLiteral("Leer")));
            auto* emptyHint = emptyEditor.findChild<QLabel*>(QStringLiteral("drumEmptyHint"));
            REQUIRE(emptyHint != nullptr);
            CHECK_FALSE(emptyHint->isHidden());
            emptyEditor.resize(1230, 900);
            emptyEditor.setAttribute(Qt::WA_DontShowOnScreen);
            emptyEditor.show();
            QCoreApplication::processEvents();
            auto* barsField = emptyEditor.findChild<QSpinBox*>(QStringLiteral("drumBars"));
            auto* fresh = emptyEditor.findChild<QPushButton*>(QStringLiteral("drumAddTrack"));
            if (barsField != nullptr && fresh != nullptr)
            {
                // header, grid row and tracks are close together, at the top of the window
                const int headerY = barsField->mapTo(&emptyEditor, QPoint(0, 0)).y();
                const int newY = fresh->mapTo(&emptyEditor, QPoint(0, 0)).y();
                CHECK(headerY < 40);
                CHECK(newY < 200);
                CHECK(emptyHint->mapTo(&emptyEditor, QPoint(0, 0)).y() < 320);
            }
            else
                MESSAGE("drumBars or drumAddTrack not found — placement not checked");
            if (const QString image = qEnvironmentVariable("LUMIVIZ_DRUM_EDITOR_IMAGE"); !image.isEmpty())
                CHECK(emptyEditor.grab().save(image + QStringLiteral(".leer.png")));
            emptyEditor.addTrack();
        }

        // Play pattern and the peak
        int requested = 0;
        bool isPlayingNow = false;
        QObject::connect(&editor, &DrumEditor::playRequested, &editor, [&](bool on) {
            ++requested;
            isPlayingNow = on;
        });
        play->click();
        CHECK(requested == 1);
        CHECK(isPlayingNow);
        editor.setPlaying(true, 5.5);
        CHECK(play->text() == QStringLiteral("Stop"));
        play->click();
        CHECK_FALSE(isPlayingNow);
        editor.setPlaying(false, 0.0);
        CHECK(play->text() == QStringLiteral("Play pattern"));
        editor.setPeak(0.84);
        CHECK(peak->text() == QStringLiteral("0.84"));
        CHECK(peak->styleSheet().isEmpty());
        editor.setPeak(1.21);
        CHECK(peak->text() == QStringLiteral("1.21"));
        CHECK_FALSE(peak->styleSheet().isEmpty());  // above 1: red
        editor.setPeak(-1.0);
        CHECK(peak->text() == QStringLiteral("–"));

        // the base now has a different name: the editor follows it
        Loop renamed = editor.loop();
        REQUIRE(renameBase(renamed, QStringLiteral("Grund"), QStringLiteral("Beat")));
        editor.setLoop(renamed);
        CHECK(editor.pattern() == QStringLiteral("Beat"));
        CHECK(basis->text() == QStringLiteral("Beat"));
        // the base no longer exists: the editor no longer has one
        Loop without = editor.loop();
        without.channels.clear();
        without.pattern.clear();
        editor.setLoop(without);
        CHECK(editor.pattern().isEmpty());
    }

    TEST_CASE("Loop panel: Edit base opens the editor and its changes go through Undo")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);

        LoopPanel panel(services);  // not shown: no window
        panel.fresh();
        panel.setLoop(probe());
        BarRuler* axis = panel.barRuler();
        CHECK(panel.editor() == nullptr);
        CHECK_FALSE(panel.openEditor(QStringLiteral("gibt es nicht"), false));

        // the axis requests the editor of the base of the clicked clip
        QString requested;
        QObject::connect(axis, &BarRuler::editorRequested, axis, [&](const QString& pattern) { requested = pattern; });
        axis->blockSignals(false);
        CHECK_FALSE(axis->editBase());  // nothing clicked

        REQUIRE(panel.openEditor(QStringLiteral("Grund"), false));
        DrumEditor* editor = panel.editor();
        REQUIRE(editor != nullptr);
        CHECK(editor->pattern() == QStringLiteral("Grund"));
        CHECK(editor->loop() == panel.loop());

        // a change in the editor: the panel executes it, the axis shows it, undo takes it back
        const Loop previous = panel.loop();
        editor->setBars(6);
        CHECK(panel.loop().findPattern(QStringLiteral("Grund"))->bars == 6);
        CHECK(axis->loop() == panel.loop());
        CHECK(editor->loop() == panel.loop());
        CHECK(bus->undoDescription() == "Change pattern length");
        REQUIRE(bus->undo());
        CHECK(panel.loop() == previous);
        CHECK(editor->loop() == previous);
        CHECK(editor->grid()->pattern().rows[0].size() == 64);
        REQUIRE(bus->redo());
        CHECK(editor->grid()->pattern().rows[0].size() == 96);
        REQUIRE(bus->undo());

        // renaming in the arrangement: the editor follows
        axis->select(0, 0);
        REQUIRE(axis->renameBase(QStringLiteral("Beat")));
        CHECK(editor->pattern() == QStringLiteral("Beat"));

        // the clip gets a base of its own — the other two stay with "Beat"
        axis->select(0, 1);
        const int bases = static_cast<int>(panel.loop().pattern.size());
        REQUIRE(panel.barRuler()->selection() != nullptr);
        Loop detached = panel.loop();
        const QString fresh = newBaseFrom(detached, 0, 1);
        CHECK(fresh == QStringLiteral("Beat 2"));
        panel.edit(detached, QStringLiteral("Make new base"));
        CHECK(static_cast<int>(panel.loop().pattern.size()) == bases + 1);
        CHECK(baseUsers(panel.loop(), QStringLiteral("Beat")) == 2);
        REQUIRE(panel.openEditor(fresh, false));
        CHECK(editor->pattern() == QStringLiteral("Beat 2"));  // the same window, the other base
        editor->addTrack();
        CHECK(panel.loop().findPattern(QStringLiteral("Beat 2"))->lanes.size() == 3);
        CHECK(panel.loop().findPattern(QStringLiteral("Beat"))->lanes.size() == 2);  // the original stays

        // a different loop: the base of the editor no longer exists
        panel.fresh();
        CHECK(editor->pattern().isEmpty());
        (void)requested;
    }

    // Stage 11c, step 2 (decision K1 a, sketch approved S115): the selection "Sound" of a
    // track lists Kit, My samples and below them Instrument..., Sample file..., Record sample...;
    // on an instrument track the button "…" with Note, Length, Play, Browse..., Edit instrument...
    TEST_CASE("Drum editor: the sound of a track — kit; own samples; instrument with Note and Length; file; recording")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnSampleFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("samples")));
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        forgetSampleData();
        struct Restore
        {
            ~Restore()
            {
                setOwnSampleFolderForTests(QString());
                setOwnInstrumentFolderForTests(QString());
                forgetSampleData();
            }
        } back;
        const auto file = [&tmp](const QString& rel, const QByteArray& content) {
            const QString filePath = QDir(tmp.path()).filePath(rel);
            REQUIRE(QDir().mkpath(QFileInfo(filePath).absolutePath()));
            QFile f(filePath);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(content);
            return filePath;
        };
        (void)file(QStringLiteral("samples/knock.wav"), QByteArray("eins"));

        DrumEditor editor;  // not shown: no window
        editor.setKitSounds({QStringLiteral("kit:clap"), QStringLiteral("kit:kick"), QStringLiteral("kit:snare")});
        int changes = 0;
        QString mostRecent;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
            ++changes;
            mostRecent = what;
            editor.setLoop(fresh);
        });
        int reloaded = 0;
        QObject::connect(&editor, &DrumEditor::soundsChanged, &editor, [&] { ++reloaded; });
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        const auto track = [&editor](int nr) -> const Track& {
            return editor.loop().findPattern(editor.pattern())->lanes[static_cast<std::size_t>(nr)];
        };
        auto* sound0 = editor.findChild<QComboBox*>(QStringLiteral("drumTrackSound0"));
        auto* sound1 = editor.findChild<QComboBox*>(QStringLiteral("drumTrackSound1"));
        auto* more0 = editor.findChild<QToolButton*>(QStringLiteral("drumTrackMore0"));
        auto* more1 = editor.findChild<QToolButton*>(QStringLiteral("drumTrackMore1"));
        REQUIRE(sound0 != nullptr);
        REQUIRE(sound1 != nullptr);
        REQUIRE(more0 != nullptr);
        REQUIRE(more1 != nullptr);

        // --- the selection: Kit, the bundled samples (S123), My samples, below them the three ways
        const QStringList paths{QStringLiteral("Instrument..."), QStringLiteral("Sample file..."),
                               QStringLiteral("Record sample...")};
        const QStringList library = lumi::loop::librarySounds();
        REQUIRE_FALSE(library.isEmpty());
        CHECK(editor.soundLines(0) == QStringList{QStringLiteral("[Kit]"), QStringLiteral("kit:clap"), QStringLiteral("kit:kick"),
                                                    QStringLiteral("kit:snare"), QStringLiteral("[Samples]")} +
                                           library + QStringList{QStringLiteral("[My samples]"), QStringLiteral("user:knock")} +
                                           paths);
        CHECK(sound0->currentText() == QStringLiteral("kick"));
        CHECK(more0->isHidden());  // "…" exists only on an instrument track
        CHECK(more1->isHidden());
        CHECK(editor.soundLines(7).isEmpty());
        // a heading cannot be selected
        CHECK_FALSE(sound0->model()->index(0, 0).flags().testFlag(Qt::ItemIsEnabled));
        CHECK(sound0->model()->index(1, 0).flags().testFlag(Qt::ItemIsEnabled));

        // --- an own sample as the sound
        editor.setSound(0, QStringLiteral("user:knock"));
        CHECK(mostRecent == QStringLiteral("Change sound"));
        CHECK(track(0).sound == QStringLiteral("user:knock"));
        CHECK(track(0).isPlaying() == QStringLiteral("user:knock"));
        CHECK(sound0->currentText() == QStringLiteral("knock"));
        const int previous = changes;
        editor.setSound(0, QStringLiteral("user:knock"));  // the same once more: no step for undo
        CHECK(changes == previous);
        // an own one that no longer exists stays and says so
        editor.setSound(0, QStringLiteral("user:weg"));
        CHECK(sound0->currentText() == QStringLiteral("weg (not found)"));
        CHECK(editor.soundLines(0).contains(QStringLiteral("user:weg")));
        // a file at an arbitrary place is listed under "File"
        editor.setSound(0, QStringLiteral("C:/samples/hand.wav"));
        CHECK(sound0->currentText() == QStringLiteral("hand.wav"));
        CHECK(editor.soundLines(0).contains(QStringLiteral("[File]")));
        CHECK_FALSE(editor.soundLines(1).contains(QStringLiteral("[File]")));

        // --- Sample file...: copied to the own ones (S2 a) or left in place
        const QString foreign = file(QStringLiteral("fremd/Hand Clap.wav"), QByteArray("zwei"));
        REQUIRE(editor.takeSampleFile(0, foreign, true));
        CHECK(track(0).sound == QStringLiteral("user:hand_clap"));
        CHECK(QFileInfo::exists(QDir(ownSampleFolder()).filePath(QStringLiteral("hand_clap.wav"))));
        CHECK(editor.soundLines(0).contains(QStringLiteral("user:hand_clap")));  // is listed under My samples right away
        REQUIRE(editor.takeSampleFile(0, foreign, false));
        CHECK(track(0).sound == foreign);
        CHECK_FALSE(editor.takeSampleFile(0, QDir(tmp.path()).filePath(QStringLiteral("gibt/es/nicht.wav")), true));
        CHECK(track(0).sound == foreign);

        // --- an instrument: the note according to its kind, Length 250 ms; the sound stays beside it
        editor.setTrackInstrument(1, QStringLiteral("slap_bass"));
        CHECK(mostRecent == QStringLiteral("Change sound"));
        CHECK(track(1).instrument == QStringLiteral("slap_bass"));
        CHECK(track(1).sound == QStringLiteral("kit:snare"));
        CHECK(track(1).height == 36);  // a bass: C2
        CHECK(track(1).durationMs == kTrackDurationMs);
        CHECK(track(1).isPlaying() == toneSound(QStringLiteral("slap_bass"), 36, 250));
        CHECK(sound1->currentText() == QStringLiteral("Slap Bass"));
        CHECK(editor.soundLines(1).first() == QStringLiteral("instrument:slap_bass"));
        CHECK_FALSE(more1->isHidden());
        CHECK(more0->isHidden());
        CHECK(isInOrder(editor.loop()));

        // --- „…": Note, Length, Play
        CHECK(editor.detail() == nullptr);
        CHECK_FALSE(editor.openDetail(0, false));  // the track does not play an instrument
        REQUIRE(editor.openDetail(1, false));
        REQUIRE(editor.detail() != nullptr);
        CHECK(editor.detailTrack() == 1);
        auto* note = editor.detail()->findChild<QComboBox*>(QStringLiteral("drumTrackNote"));
        auto* duration = editor.detail()->findChild<QSpinBox*>(QStringLiteral("drumTrackLength"));
        auto* play = editor.detail()->findChild<QPushButton*>(QStringLiteral("drumTrackPlay"));
        auto* title = editor.detail()->findChild<QLabel*>(QStringLiteral("drumTrackDetailTitle"));
        REQUIRE(note != nullptr);
        REQUIRE(duration != nullptr);
        REQUIRE(play != nullptr);
        REQUIRE(title != nullptr);
        CHECK(editor.detail()->findChild<QPushButton*>(QStringLiteral("drumTrackBrowse")) != nullptr);
        CHECK(editor.detail()->findChild<QPushButton*>(QStringLiteral("drumTrackEditInstrument")) != nullptr);
        CHECK(title->text() == QStringLiteral("Snare plays Slap Bass"));
        CHECK(note->currentText() == QStringLiteral("C2"));
        CHECK(note->count() == kPitchMax - kPitchMin + 1);
        CHECK(duration->value() == 250);
        duration->setValue(120);
        CHECK(mostRecent == QStringLiteral("Change length"));
        CHECK(track(1).durationMs == 120);
        editor.setNote(1, 40);
        CHECK(mostRecent == QStringLiteral("Change note"));
        CHECK(track(1).height == 40);
        CHECK(note->currentData().toInt() == 40);  // the field follows
        editor.setDuration(1, 0);
        CHECK(track(1).durationMs == kTrackDurationMinMs);
        editor.setDuration(1, 99999);
        CHECK(track(1).durationMs == kTrackDurationMaxMs);
        editor.setNote(1, 200);
        CHECK(track(1).height == kPitchMax);
        editor.setNote(1, 40);
        editor.setDuration(1, 120);
        {
            const int before = changes;
            editor.setNote(0, 50);  // not an instrument track: nothing
            editor.setDuration(0, 50);
            CHECK(changes == before);
        }
        QStringList played;
        QObject::connect(&editor, &DrumEditor::trackToneRequested, &editor,
                         [&](const QString& basis, int nr) { played << QStringLiteral("%1 %2").arg(basis).arg(nr); });
        play->click();
        CHECK(played == QStringList{QStringLiteral("Grund 1")});
        CHECK_FALSE(editor.playTrack(0));
        CHECK(played.size() == 1);
        // `LUMIVIZ_DRUM_SOUND_IMAGE=<datei.png>` stores an image of the editor and one of the field
        if (const QString image = qEnvironmentVariable("LUMIVIZ_DRUM_SOUND_IMAGE"); !image.isEmpty())
        {
            CHECK(editor.grab().save(image));
            editor.detail()->adjustSize();
            CHECK(editor.detail()->grab().save(image + QStringLiteral(".feld.png")));
        }

        // --- Browse... / Instrument...: the window Instruments selects for the track
        CHECK(editor.palette() == nullptr);
        CHECK_FALSE(editor.openPalette(9, false));
        REQUIRE(editor.openPalette(1, false));
        InstrumentPalette* palette = editor.palette();
        REQUIRE(palette != nullptr);
        auto* target = palette->findChild<QLabel*>(QStringLiteral("instrumentPaletteTarget"));
        REQUIRE(target != nullptr);
        CHECK(target->text() == QStringLiteral("For track: Snare (Grund)"));
        CHECK(palette->selected() == QStringLiteral("slap_bass"));  // the instrument of the track is selected
        REQUIRE(palette->select(QStringLiteral("piano")));
        REQUIRE(palette->useSelected());
        CHECK(track(1).instrument == QStringLiteral("piano"));
        CHECK(track(1).height == 40);    // a different instrument: Note and Length stay
        CHECK(track(1).durationMs == 120);
        CHECK(title->text() == QStringLiteral("Snare plays Piano"));
        // a click in the window auditions the instrument — the editor passes it on
        QStringList tones;
        QObject::connect(&editor, &DrumEditor::instrumentToneRequested, &editor,
                         [&](const QString& soundRef, int height) { tones << QStringLiteral("%1 %2").arg(soundRef).arg(height); });
        REQUIRE(palette->audition());
        CHECK(tones == QStringList{QStringLiteral("piano 60")});
        // for a track without an instrument: Use turns it into an instrument track
        REQUIRE(editor.openPalette(0, false));
        CHECK(target->text() == QStringLiteral("For track: Kick (Grund)"));
        REQUIRE(palette->select(QStringLiteral("synth_strings")));
        REQUIRE(palette->useSelected());
        CHECK(track(0).instrument == QStringLiteral("synth_strings"));
        CHECK(track(0).height == 60);
        CHECK(track(0).sound == foreign);
        CHECK_FALSE(more0->isHidden());
        // the track has a different name: the line in the window follows
        editor.renameTrack(0, QStringLiteral("Pad"));
        CHECK(target->text() == QStringLiteral("For track: Pad (Grund)"));

        // --- Edit instrument...: the Creator; the track then refers to what it saves
        CHECK(editor.creator() == nullptr);
        REQUIRE(editor.openCreator(1, false));
        InstrumentCreator* creator = editor.creator();
        REQUIRE(creator != nullptr);
        CHECK(creator->instrument().title == QStringLiteral("Piano"));
        REQUIRE(creator->saveAsOwn(QStringLiteral("Mein Schlag")));
        CHECK(track(1).instrument == QStringLiteral("user:mein_schlag"));
        CHECK(mostRecent == QStringLiteral("Change sound"));
        CHECK(reloaded == 1);
        CHECK(sound1->currentText() == QStringLiteral("Mein Schlag (My files)"));
        CHECK(track(1).height == 40);
        // a track that plays a sound again in the meantime keeps it
        editor.setSound(1, QStringLiteral("kit:snare"));
        REQUIRE(creator->save());
        CHECK(track(1).instrument.isEmpty());
        CHECK(reloaded == 2);
        editor.setTrackInstrument(1, QStringLiteral("user:mein_schlag"));

        // --- a sound from the selection: the track no longer plays an instrument, the field closes
        REQUIRE(editor.openDetail(1, false));
        editor.setSound(1, QStringLiteral("kit:kick"));
        CHECK(track(1).instrument.isEmpty());
        CHECK(track(1).sound == QStringLiteral("kit:kick"));
        CHECK(track(1).height == Track().height);
        CHECK(track(1).durationMs == kTrackDurationMs);
        CHECK(track(1).isPlaying() == QStringLiteral("kit:kick"));
        CHECK(more1->isHidden());
        CHECK(editor.detailTrack() == -1);
        CHECK_FALSE(editor.openCreator(1, false));  // not an instrument: nothing to edit

        // --- Record sample...: Save and use sets the recording as the sound of the track
        CHECK(editor.recordingWindow() == nullptr);
        CHECK_FALSE(editor.openRecording(9, false));
        fake::RecordingEngine recordingEngine;
        recordingEngine.inputs = {fake::input(0, QStringLiteral("Default"), true)};
        editor.setEngineProvider([&recordingEngine]() -> IAudioEngine* { return &recordingEngine; });
        REQUIRE(editor.openRecording(0, false));
        RecordingWindow* recording = editor.recordingWindow();
        REQUIRE(recording != nullptr);
        CHECK(recording->findChild<QPushButton*>(QStringLiteral("recordStart"))->isEnabled());
        recording->setRecording(std::vector<float>(2 * 24000, 0.25f), 48000);
        const int reloadedBefore = reloaded;
        CHECK(recording->saveAs(QStringLiteral("Tisch")) == QStringLiteral("user:tisch"));
        CHECK(track(0).sound == QStringLiteral("user:tisch"));
        CHECK(track(0).instrument.isEmpty());  // the track played "synth_strings": now the recording
        CHECK(more0->isHidden());
        CHECK(sound0->currentText() == QStringLiteral("tisch"));
        CHECK(reloaded == reloadedBefore + 1);
        // the same sample replaced (since stage 17 only through Save on an opened one):
        // nothing changes in the loop, but whoever plays loads anew
        REQUIRE(editor.openRecording(0, false));
        recording->setRecording(std::vector<float>(2 * 12000, 0.5f), 48000);
        CHECK(recording->saveAs(QStringLiteral("tisch")).isEmpty());  // taken: Save as... does not accept the name
        recording->edit(QStringLiteral("user:tisch"), std::vector<float>(2 * 12000, 0.5f), 48000);
        const int steps = changes;
        CHECK(recording->save() == QStringLiteral("user:tisch"));
        CHECK(changes == steps);
        CHECK(reloaded == reloadedBefore + 2);
        editor.setEngineProvider({});
        recording->setEngine(nullptr);  // the fake engine goes before the window

        // --- Edit sound... (step 3, K1 a): the sound becomes an instrument with one sample layer;
        //     nothing changes in the loop until the Creator saves
        {
            // whoever has the audio engine decodes — here the test hands out the data: 100 ms
            QObject::connect(&editor, &DrumEditor::sampleRequested, &editor, [](const QString& soundRef) {
                rememberSampleData(soundRef, 48000, std::vector<float>(2 * 4800, 0.1f));
            });
            const Instrument out = DrumEditor::instrumentFromSound(QStringLiteral("user:knock"));
            CHECK(out.name.isEmpty());  // no file yet
            CHECK(out.title == QStringLiteral("Knock"));
            CHECK(out.kind == QStringLiteral("drums"));  // K3 a
            REQUIRE(out.layers.size() == 1);
            CHECK(out.layers[0].oscillation == Oscillation::Sample);
            CHECK(out.layers[0].sample == QStringLiteral("user:knock"));
            CHECK(out.layers[0].rootNote == 60);
            CHECK(out.layers[0].attackMs == 0.0);
            CHECK(out.layers[0].hold == 1.0);
            CHECK(DrumEditor::instrumentFromSound(QStringLiteral("kit:hat_closed")).title == QStringLiteral("Hat closed"));
            CHECK(DrumEditor::instrumentFromSound(QStringLiteral("C:/x/Big Tom.wav")).title == QStringLiteral("Big Tom"));

            editor.setSound(1, QStringLiteral("user:knock"));
            const int before = changes;
            REQUIRE(editor.editSound(1, false));
            CHECK(changes == before);  // nothing changes before Save
            CHECK(track(1).instrument.isEmpty());
            CHECK(creator->instrument().title == QStringLiteral("Knock"));
            CHECK(creator->file().isEmpty());
            CHECK(creator->suggestedTitle() == QStringLiteral("Knock"));  // a new one: its title, no number behind it
            creator->changeLayer([](Layer& s) { s.rootNote = 48; });
            REQUIRE(creator->saveAsOwn(QStringLiteral("Mein Knock")));
            CHECK(mostRecent == QStringLiteral("Edit sound"));
            CHECK(track(1).instrument == QStringLiteral("user:mein_knock"));
            CHECK(track(1).sound == QStringLiteral("user:knock"));  // stays beside it
            CHECK(track(1).height == 48);     // K2 a: the root note of the layer
            CHECK(track(1).durationMs == 100);  // and the length of the recording
            CHECK(track(1).isPlaying() == toneSound(QStringLiteral("user:mein_knock"), 48, 100));
            CHECK(sound1->currentText() == QStringLiteral("Mein Knock (My files)"));
            CHECK_FALSE(more1->isHidden());
            // saved once more: Note and Length stay as they are now
            editor.setNote(1, 50);
            REQUIRE(creator->save());
            CHECK(track(1).height == 50);
            // on an instrument track Edit sound... is the same as Edit instrument...
            REQUIRE(editor.editSound(1, false));
            CHECK(creator->instrument().name == QStringLiteral("user:mein_knock"));
            // at Save the track plays something other than at Edit sound...: it keeps it
            editor.setSound(1, QStringLiteral("kit:kick"));
            REQUIRE(editor.editSound(1, false));
            CHECK(creator->instrument().title == QStringLiteral("Kick"));
            editor.setSound(1, QStringLiteral("kit:snare"));
            REQUIRE(creator->saveAsOwn(QStringLiteral("Kick eigen")));
            CHECK(track(1).instrument.isEmpty());
            CHECK(track(1).sound == QStringLiteral("kit:snare"));
            // a track without a sound: nothing to edit
            editor.setSound(1, QString());
            CHECK_FALSE(editor.editSound(1, false));
            CHECK_FALSE(editor.editSound(9, false));
            editor.setSound(1, QStringLiteral("kit:kick"));
        }

        // --- one track fewer: the numbers shift — the window Instruments no longer selects for any
        REQUIRE(editor.openPalette(1, false));
        CHECK(target->text() == QStringLiteral("For track: Snare (Grund)"));
        editor.deleteTrack(0);
        CHECK(palette->target().isEmpty());
        REQUIRE(palette->select(QStringLiteral("piano")));
        CHECK_FALSE(palette->useSelected());
        CHECK(track(0).instrument.isEmpty());
        CHECK(isInOrder(editor.loop()));
    }

    TEST_CASE("Loop panel: the sound of a drum track goes through Undo")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);

        LoopPanel panel(services);  // not shown: no window
        panel.fresh();
        panel.setLoop(probe());
        REQUIRE(panel.openEditor(QStringLiteral("Grund"), false));
        DrumEditor* editor = panel.editor();
        REQUIRE(editor != nullptr);
        const Loop previous = panel.loop();

        editor->setTrackInstrument(1, QStringLiteral("slap_bass"));
        CHECK(panel.loop().findPattern(QStringLiteral("Grund"))->lanes[1].instrument == QStringLiteral("slap_bass"));
        CHECK(bus->undoDescription() == "Change sound");
        editor->setNote(1, 43);
        CHECK(bus->undoDescription() == "Change note");
        REQUIRE(bus->undo());
        CHECK(panel.loop().findPattern(QStringLiteral("Grund"))->lanes[1].height == 36);
        REQUIRE(bus->undo());
        CHECK(panel.loop() == previous);
        CHECK(editor->loop() == previous);
        CHECK(editor->soundLines(1).first() == QStringLiteral("[Kit]"));  // the selection shows the sound again
        REQUIRE(bus->redo());
        CHECK(editor->soundLines(1).first() == QStringLiteral("instrument:slap_bass"));

        // Ctrl+Z in the window Instruments, opened from the drum editor: the same undo
        REQUIRE(editor->openPalette(1, false));
        editor->palette()->undo();
        CHECK(panel.loop() == previous);
        editor->palette()->redo();
        CHECK(panel.loop().findPattern(QStringLiteral("Grund"))->lanes[1].instrument == QStringLiteral("slap_bass"));

        // without an audio engine nothing is auditioned
        CHECK_FALSE(panel.playTrack(QStringLiteral("Grund"), 1));
    }

    // Stage 21b (S123; decisions K1 a to K5 a): the button Kit, the label Role, Add track with the roles of the
    // kit, Save as kit.... Own kits in a throwaway folder; the bundled ones from the repo.
    TEST_CASE("Drum editor 21b: change kit; roles; Add track from the kit; Save as kit")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnKitFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("kits")));
        DrumEditor::setKitOptions(KitOptions{});  // this case checks K2 a: both check boxes off (K10 a)

        DrumEditor editor;
        int changes = 0;
        QString mostRecent;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
            ++changes;
            mostRecent = what;
            editor.setLoop(fresh);
        });
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        const auto reason = [&editor] { return *editor.loop().findPattern(QStringLiteral("Grund")); };
        auto* button = editor.findChild<QPushButton*>(QStringLiteral("drumKit"));
        auto* row = editor.findChild<QLabel*>(QStringLiteral("drumKitMessage"));
        REQUIRE(button != nullptr);
        REQUIRE(row != nullptr);

        // --- before the first kit: no name, the roles guessed in parentheses
        CHECK(editor.kitText() == QStringLiteral("Kit"));
        CHECK(button->text() == QStringLiteral("Kit"));  // the button draws the arrow of the menu itself
        CHECK(editor.roleLabel(0) == QStringLiteral("(kick)"));
        CHECK(editor.roleLabel(1) == QStringLiteral("(snare)"));
        CHECK(editor.missingRoles().isEmpty());
        const QStringList menu = editor.kitLines();
        CHECK(menu.first() == QStringLiteral("[Built-in kits]"));
        CHECK(menu.contains(QStringLiteral("808")));
        CHECK_FALSE(menu.contains(QStringLiteral("[My kits]")));  // no own ones yet
        CHECK(menu.mid(menu.size() - 2) == QStringList{QStringLiteral("Save as kit..."), QStringLiteral("Edit kits...")});
        CHECK(menu.contains(QStringLiteral("[ ] Add all roles of the kit")));
        Q_EMIT button->menu()->aboutToShow();
        const QList<QAction*> entries = button->menu()->actions();
        const auto edit = std::find_if(entries.begin(), entries.end(),
                                             [](QAction* a) { return a->text() == QStringLiteral("Edit kits..."); });
        REQUIRE(edit != entries.end());
        CHECK((*edit)->isEnabled());  // the window Kits (21c, test_LoopKitWindow.cpp)

        // --- applying 808: a sound per role, the steps stay, undo step "Kit: 808"
        const Pattern previous = reason();
        CHECK_FALSE(editor.applyKit(QStringLiteral("gibt_es_nicht")));
        REQUIRE(editor.applyKit(QStringLiteral("808")));
        CHECK(changes == 1);
        CHECK(mostRecent == QStringLiteral("Kit: 808"));
        CHECK(reason().rows == previous.rows);
        CHECK(reason().kit == QStringLiteral("808"));
        CHECK(reason().lanes[0].instrument == QStringLiteral("drum_kick_808"));
        CHECK(reason().lanes[1].sound == QStringLiteral("lib:snare_808"));
        CHECK(reason().lanes[0].role == QStringLiteral("kick"));
        CHECK(editor.roleLabel(0) == QStringLiteral("kick"));
        CHECK(editor.kitText() == QStringLiteral("Kit: 808"));
        CHECK(button->text() == QStringLiteral("Kit: 808"));
        CHECK(editor.kitLines().contains(QStringLiteral("*808")));
        CHECK(editor.kitMessage().startsWith(QStringLiteral("808: 2 of 2 tracks took a sound from the kit")));
        CHECK(row->text() == editor.kitMessage());
        CHECK(editor.missingRoles() == QStringList{QStringLiteral("clap"), QStringLiteral("hat"), QStringLiteral("open hat"),
                                                     QStringLiteral("tom 1"), QStringLiteral("tom 2"), QStringLiteral("crash")});

        // --- changed by hand: "(changed)"; a role the kit does not have: struck through
        editor.setLoudness(0, 0.3);
        CHECK(editor.kitText() == QStringLiteral("Kit: 808 (changed)"));
        editor.setRole(1, QStringLiteral("Rim"));
        CHECK(reason().lanes[1].role == QStringLiteral("rim"));
        CHECK(mostRecent == QStringLiteral("Change role"));
        CHECK(editor.roleMissingInKit(1));
        CHECK_FALSE(editor.roleMissingInKit(0));
        const int beforeInvalid = changes;
        editor.setRole(1, QStringLiteral("cowbell"));  // no role: nothing
        CHECK(changes == beforeInvalid);
        editor.setRole(1, QStringLiteral("snare"));
        CHECK_FALSE(editor.roleMissingInKit(1));

        // --- Add track: a role of the kit as a new track with empty steps
        CHECK(editor.trackFromKit(QStringLiteral("cowbell")) == -1);
        const int clap = editor.trackFromKit(QStringLiteral("clap"));
        REQUIRE(clap == 2);
        CHECK(reason().lanes[2].name == QStringLiteral("Clap"));
        CHECK(reason().lanes[2].role == QStringLiteral("clap"));
        CHECK(reason().lanes[2].instrument == QStringLiteral("drum_clap"));
        const std::vector<double> empty = reason().rows[2];
        CHECK(std::all_of(empty.begin(), empty.end(), [](double w) { return w == 0.0; }));
        CHECK_FALSE(editor.missingRoles().contains(QStringLiteral("clap")));

        // --- a different kit: whatever has a role changes; the track without a counterpart stays
        REQUIRE(editor.applyKit(QStringLiteral("hand_drums")));
        CHECK(reason().lanes[0].sound == QStringLiteral("lib:djembe_low"));
        CHECK(reason().lanes[0].instrument.isEmpty());
        CHECK(reason().lanes[2].instrument == QStringLiteral("drum_clap"));  // Hand drums has no clap
        CHECK(editor.roleMissingInKit(2));
        CHECK(editor.kitMessage().contains(QStringLiteral("not in the kit, kept: clap")));
        CHECK(editor.kitText() == QStringLiteral("Kit: Hand drums"));

        // --- Save as kit...: an own kit, afterwards the pattern refers to it
        CHECK(editor.saveAsKit(QStringLiteral("  ")).isEmpty());
        CHECK(editor.saveAsKit(QStringLiteral("Mein Beat")) == QStringLiteral("user:mein_beat"));
        CHECK(mostRecent == QStringLiteral("Save as kit"));
        CHECK(reason().kit == QStringLiteral("user:mein_beat"));
        CHECK(editor.kitText() == QStringLiteral("Kit: Mein Beat"));
        REQUIRE(ownKits().size() == 1);
        CHECK(ownKits()[0].sounds.size() == 3);
        CHECK(editor.kitLines().contains(QStringLiteral("[My kits]")));
        CHECK(editor.kitLines().contains(QStringLiteral("*user:mein_beat")));
        CHECK(editor.saveAsKit(QStringLiteral("Mein Beat")).isEmpty());  // taken
        CHECK(editor.saveAsKit(QStringLiteral("Mein Beat"), true) == QStringLiteral("user:mein_beat"));

        // `LUMIVIZ_DRUM_KIT_IMAGE=<datei.png>` stores an image of the editor with kit and roles
        if (const QString image = qEnvironmentVariable("LUMIVIZ_DRUM_KIT_IMAGE"); !image.isEmpty())
        {
            REQUIRE(editor.applyKit(QStringLiteral("808")));
            editor.resize(editor.sizeHint().expandedTo(QSize(944, 330)));
            CHECK(editor.grab().save(image));
        }
        setOwnKitFolderForTests(QString());
    }

    // Decisions K10 a and K11 a (S124): the two check boxes in the menu, the * in the label Role, the line below
    TEST_CASE("Drum editor K10/K11: kit creates tracks; empty foreign ones are dropped; * for foreign ones with steps")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;  // empty: both check boxes on (the default)

        DrumEditor editor;
        int changes = 0;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString&) {
            ++changes;
            editor.setLoop(fresh);
        });
        CHECK(DrumEditor::kitOptions().allRoles);
        CHECK(DrumEditor::kitOptions().removeEmpty);
        CHECK(editor.kitLines().contains(QStringLiteral("[x] Add all roles of the kit")));
        CHECK(editor.kitLines().contains(QStringLiteral("[x] Remove empty tracks the kit doesn't have")));

        // --- an empty pattern ("Fill"): 808 creates all eight roles, one step for undo
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Fill")));
        REQUIRE(editor.applyKit(QStringLiteral("808")));
        CHECK(changes == 1);
        const auto fill = [&editor] { return *editor.loop().findPattern(QStringLiteral("Fill")); };
        CHECK(fill().lanes.size() == 8);
        CHECK(editor.kitMessage().contains(QStringLiteral("8 tracks created")));
        CHECK(editor.kitMessage().startsWith(QStringLiteral("808: 0 of 0 tracks took a sound from the kit")));
        CHECK(editor.kitText() == QStringLiteral("Kit: 808"));
        CHECK(editor.missingRoles().isEmpty());
        CHECK(editor.foreignLine().isEmpty());
        CHECK(editor.findChild<QLabel*>(QStringLiteral("drumNotInKit"))->isHidden());

        // --- "Grund" with a rim track with a step and an empty clap track: Lo-fi has rim and clap,
        // Hand drums has neither — the empty one is dropped, the one with steps stays with *
        REQUIRE(editor.showPattern(editor.loop(), QStringLiteral("Grund")));
        editor.addTrack();
        editor.setRole(2, QStringLiteral("rim"));
        editor.setSound(2, QStringLiteral("lib:rim"));
        editor.addTrack();
        editor.setRole(3, QStringLiteral("clap"));
        REQUIRE(editor.grid() != nullptr);
        {
            Loop fresh = editor.loop();
            Pattern* g = nullptr;
            for (Pattern& m : fresh.pattern)
                if (m.name == QStringLiteral("Grund")) g = &m;
            REQUIRE(g != nullptr);
            g->rows[2][6] = 1.0;  // the rim track carries a step
            editor.setLoop(fresh);
        }
        changes = 0;
        REQUIRE(editor.applyKit(QStringLiteral("hand_drums")));
        CHECK(changes == 1);
        const auto reason = [&editor] { return *editor.loop().findPattern(QStringLiteral("Grund")); };
        QStringList roles;
        for (const Track& s : reason().lanes) roles << s.role;
        CHECK_FALSE(roles.contains(QStringLiteral("clap")));  // empty, not in Electro: gone
        CHECK(roles.contains(QStringLiteral("rim")));          // carries a step: stays
        CHECK(editor.kitMessage().contains(QStringLiteral("empty, not in the kit, removed: ")));
        const int rim = static_cast<int>(roles.indexOf(QStringLiteral("rim")));
        REQUIRE(rim >= 0);
        CHECK(editor.roleLabel(rim) == QStringLiteral("rim *"));
        CHECK(editor.roleMissingInKit(rim));
        auto* label = editor.findChild<QToolButton*>(QStringLiteral("drumTrackRole%1").arg(rim));
        REQUIRE(label != nullptr);
        CHECK_FALSE(label->font().strikeOut());  // K11 a: no strikethrough any more
        CHECK(label->palette().color(QPalette::ButtonText) == SignalPath::deviationColor(label->palette()));
        CHECK(editor.foreignLine() == QStringLiteral("* not in the kit Hand drums — the track keeps its own sound"));
        CHECK_FALSE(editor.findChild<QLabel*>(QStringLiteral("drumNotInKit"))->isHidden());
        CHECK(roles.contains(QStringLiteral("perc 3")));  // Hand drums has three percussions: created
        CHECK(editor.missingRoles().isEmpty());

        // --- a kit with rim: the * disappears, the line too
        REQUIRE(editor.applyKit(QStringLiteral("lo_fi")));
        for (int s = 0; s < static_cast<int>(reason().lanes.size()); ++s) CHECK_FALSE(editor.roleMissingInKit(s));
        CHECK(editor.foreignLine().isEmpty());

        // --- the check boxes off: K2 a again
        DrumEditor::setKitOptions(KitOptions{});
        CHECK(editor.kitLines().contains(QStringLiteral("[ ] Add all roles of the kit")));
        const std::size_t previous = reason().lanes.size();
        REQUIRE(editor.applyKit(QStringLiteral("electro")));
        CHECK(reason().lanes.size() == previous);

        // `LUMIVIZ_DRUM_K11_IMAGE=<datei.png>` stores an image with the * and the line
        if (const QString image = qEnvironmentVariable("LUMIVIZ_DRUM_K11_IMAGE"); !image.isEmpty())
        {
            DrumEditor::setKitOptions(KitOptions{true, true});
            REQUIRE(editor.applyKit(QStringLiteral("hand_drums")));
            editor.resize(editor.sizeHint().expandedTo(QSize(944, 420)));
            CHECK(editor.grab().save(image));
        }
    }
}
