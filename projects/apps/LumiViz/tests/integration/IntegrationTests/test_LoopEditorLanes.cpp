/**
 ****************************************************************************************
 * @file   test_LoopEditorLanes.cpp
 * @brief  Loop, stage 28d: the lanes over time in the instrument editor
 *         (docs/audio/Spielweisen_Konzept.md §1a, §3; decisions Patrik S140: SF6 a,
 *         SF7 a, SK1 a, SK2 a, SK3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound and without a shown window; the instruments are files in a
 * throwaway folder. `LUMIVIZ_EDITOR_LANES_IMAGE=<datei.png>` stores an image of the editor
 * (a guitar with a pickup and a layer with Own note: all five lanes).
 *
 * - Which lanes an instrument carries (`carriesLane`, `instrumentPitchRangeHt`).
 * - The strip in the grid: placement below the lane Strum, above the tab lines; values and
 *   positions; abbreviations and names; the value as text.
 * - Through the editor, as in the program: the row *Lanes*, setting a point, dragging (free
 *   with Alt), double click, *Clear lane* — one step for undo each, arrived in the loop;
 *   hiding is only a view matter (SK1 a).
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/StringSets.hpp"
#include "loop/TimeLane.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDir>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QTemporaryDir>

using namespace lumi::loop;
using Bar = NoteGrid::StripLane;

namespace
{

struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

/// A guitar with one string: *Extended KS* without a pickup, or *Waveguide* with one.
Instrument guitar(bool pickup = false)
{
    Instrument i;
    i.title = QStringLiteral("Steel");
    i.strings.openNote = {40, 45, 50, 55, 59, 64};
    i.strings.scaleLengthMm = 645.0;
    Layer& s = i.layers[0];
    s.oscillation = Oscillation::String;
    s.stringModel = pickup ? StringModel::Waveguide : StringModel::ExtendedKs;
    if (pickup) s.pickupBridge = Pickup{PickupKind::Humbucker, 40.0};
    return i;
}

/// A sine layer that follows the string or plays its own note.
Layer sine(bool follows)
{
    Layer s;
    s.followsString = follows;
    s.pitchRangeHt = 5.0;
    return s;
}

/// A loop in 4/4 with a pattern "Mel" for this instrument: two notes.
Loop probe(const QString& instrument)
{
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.kind = PatternKind::Instrument;
    mel.instrument = instrument;
    mel.notes = {Note{0, 4, 52, 1.0, -1}, Note{8, 4, 55, 1.0, -1}};
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

void mouse(QWidget* target, QEvent::Type kind, QPoint place, Qt::MouseButtons pressed,
          Qt::KeyboardModifiers keys = Qt::NoModifier)
{
    const Qt::MouseButton button = kind == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent e(kind, place, target->mapToGlobal(place), button, pressed, keys);
    QCoreApplication::sendEvent(target, &e);
}

void click(QWidget* target, QPoint place)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::NoButton);
}

}  // namespace

TEST_SUITE("LoopEditorLanes")
{
    TEST_CASE("Loop editor lanes 28d-1: which lanes an instrument carries (SF6 a; SF7 a)")
    {
        const auto lanes = [](const Instrument& i) {
            std::vector<bool> carries;
            for (const ControlLane s : kAllControlLanes) carries.push_back(carriesLane(i, s));
            return carries;  // Sustain, Sostenuto, Expression, Vibrato, Pitch
        };
        // a synth: all five, Pitch as wide as its Pitch range
        Instrument synth;
        CHECK(lanes(synth) == std::vector<bool>{true, true, true, true, true});
        CHECK(instrumentPitchRangeHt(synth) == kPitchRangeDefault);
        // the string alone, without a pickup and tremolo arm: only Vibrato (the finger)
        Instrument ks = guitar();
        CHECK(lanes(ks) == std::vector<bool>{false, false, false, true, false});
        CHECK(instrumentPitchRangeHt(ks) == 0.0);
        // with a tremolo arm: Pitch, as wide as its larger limit
        ks.strings.tremoloArmDownHt = 3.0;
        ks.strings.tremoloArmUpHt = 1.0;
        CHECK(lanes(ks) == std::vector<bool>{false, false, false, true, true});
        CHECK(instrumentPitchRangeHt(ks) == 3.0);
        // with a pickup: Expression
        CHECK(lanes(guitar(true)) == std::vector<bool>{false, false, true, true, false});
        // a layer that follows the string: Expression, Vibrato, Pitch — not the pedals (28b)
        Instrument following = guitar();
        following.layers.push_back(sine(true));
        CHECK(lanes(following) == std::vector<bool>{false, false, true, true, true});
        CHECK(instrumentPitchRangeHt(following) == 5.0);
        // one with Own note: all five
        Instrument own = guitar();
        own.layers.push_back(sine(false));
        CHECK(lanes(own) == std::vector<bool>{true, true, true, true, true});
        // no layer on: none
        synth.layers[0].on = false;
        CHECK(lanes(synth) == std::vector<bool>{false, false, false, false, false});
    }

    TEST_CASE("Loop editor lanes 28d-2: the bar in the grid — placement; values; positions; names")
    {
        Application application;
        NoteGrid grid;
        Pattern m = probe(QStringLiteral("probe")).pattern.front();
        m.timeLanes.from(ControlLane::Expression) = {{4.0, 0.5}, {12.0, 1.0}};
        m.timeLanes.from(ControlLane::Pitch) = {{0.0, 0.0}, {8.0, 7.0}};  // beyond the range: drawn clipped
        grid.setPattern(m, 4, 4);
        grid.setCarriedLanes({true, true, true, true, true}, 2.0);
        grid.resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);

        // SK1 a: on opening, the lanes with values
        CHECK(grid.visibleLanes().empty());
        grid.showLanesWithValues();
        const std::vector<Bar> visible = grid.visibleLanes();
        REQUIRE(visible.size() == 2);
        CHECK(visible[0] == Bar{ControlLane::Expression, {}});
        CHECK(visible[1] == Bar{ControlLane::Pitch, {}});
        CHECK(grid.offeredLanes().size() == 5);
        // without strings: below the row of the bars, above the notes
        CHECK(grid.lanesTop() == NoteGrid::kHeaderHeight);
        CHECK(grid.lanesHeight() == 2 * NoteGrid::kLaneHeight);
        CHECK(grid.gridTop() == NoteGrid::kHeaderHeight + 2 * NoteGrid::kLaneHeight);
        CHECK(grid.laneAt(grid.laneTop(1) + 3) == 1);
        CHECK(grid.laneAt(grid.gridTop() + 1) == -1);
        CHECK(grid.pitchAt(grid.laneTop(0) + 2) == -1);  // the lanes are not pitches

        // Values: Expression 0 … 1, Pitch in the range of the instrument, one lane there and back
        CHECK(grid.laneRange(visible[0]) == std::pair<double, double>{0.0, 1.0});
        CHECK(grid.laneRange(visible[1]) == std::pair<double, double>{-2.0, 2.0});
        CHECK(grid.valueAt(0, grid.yOfValue(0, 0.5)) == doctest::Approx(0.5));
        CHECK(grid.valueAt(1, grid.yOfValue(1, -1.0)) == doctest::Approx(-1.0));
        CHECK(grid.valueAt(1, grid.laneTop(1)) == 2.0);  // at the very top: the limit
        // Positions: to the step, free with Alt
        CHECK(grid.positionAt(grid.xOfPosition(5.0) + 3, false) == 5.0);
        CHECK(grid.positionAt(grid.xOfPosition(5.0) + 4, true) == 5.25);
        CHECK(grid.lanePointAt(0, QPoint(grid.xOfPosition(4.0) + 2, grid.yOfValue(0, 0.5) - 1)) == 0);
        CHECK(grid.lanePointAt(0, QPoint(grid.xOfPosition(8.0), grid.yOfValue(0, 0.5))) == -1);

        // SK2 a: abbreviations and names; the value as text
        CHECK(NoteGrid::laneAbbreviation(visible[0]) == QStringLiteral("Expr"));
        CHECK(NoteGrid::laneAbbreviation(Bar{ControlLane::Sostenuto, {}}) == QStringLiteral("Sost"));
        CHECK(NoteGrid::laneAbbreviation(Bar{ControlLane::Sustain, QStringLiteral("unaCorda")}) == QStringLiteral("unaCor"));
        CHECK(NoteGrid::laneName(visible[1]) == QStringLiteral("Pitch"));
        CHECK(NoteGrid::valueText(visible[0], 0.5) == QStringLiteral("0.50 (-12.0 dB)"));
        CHECK(NoteGrid::valueText(Bar{ControlLane::Sustain, {}}, 0.5) == QStringLiteral("50 %"));
        CHECK(NoteGrid::valueText(visible[1], 1.5) == QStringLiteral("+1.50 semitones"));
        CHECK(NoteGrid::valueText(Bar{ControlLane::Vibrato, {}}, 30.0) == QStringLiteral("30 cents"));

        // with strings: Strum, then the lanes, then the tab lines
        StringSet strings = guitar().strings;
        grid.setStrings(strings);
        CHECK(grid.lanesTop() == grid.strumTop() + NoteGrid::kStrumHeight);
        CHECK(grid.tabTop() == grid.lanesTop() + 2 * NoteGrid::kLaneHeight);
        CHECK(grid.gridTop() == grid.tabTop() + grid.tabHeight());
        CHECK(grid.strumAt(QPoint(grid.xFromStep(0) + 4, grid.strumTop() + 8)) == 0);
        CHECK(grid.strumAt(QPoint(grid.xFromStep(0) + 4, grid.laneTop(0) + 8)) == -1);
        CHECK(grid.tabStringAt(grid.laneTop(1) + 8) == -1);

        // hiding is only a view matter (SK1 a)
        grid.setLaneVisible(visible[1], false);
        CHECK(grid.visibleLanes().size() == 1);
        CHECK(grid.hasValues(visible[1]));
        CHECK(grid.pattern().timeLanes.from(ControlLane::Pitch).size() == 2);
    }

    TEST_CASE("Loop editor lanes 28d-3: through the editor — set; drag; delete; Clear lane")
    {
        // as in the program: the grid reports, the editor builds the new version of the loop,
        // the panel returns it with setLoop
        Application application;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        Instrument keys;
        keys.title = QStringLiteral("Keys");
        const QString file = QDir(folder.path()).filePath(QStringLiteral("keys.lvinst"));
        REQUIRE(saveInstrument(keys, file));

        InstrumentEditor editor;
        Loop loop = probe(file);
        QStringList reported;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
            reported << what;
            loop = fresh;
            editor.setLoop(loop);
        });
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        NoteGrid* grid = editor.grid();
        grid->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);
        const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };
        const auto expression = [&]() { return mel().timeLanes.from(ControlLane::Expression); };

        // the row Lanes: a check box per lane of the synth, in the order of the sketch; off without values
        const std::vector<QCheckBox*>& checkBox = editor.laneCheckBoxes();
        REQUIRE(checkBox.size() == 5);
        CHECK(checkBox[0]->text() == QStringLiteral("Sustain"));
        CHECK(checkBox[4]->text() == QStringLiteral("Pitch"));
        for (QCheckBox* h : checkBox) CHECK_FALSE(h->isChecked());
        CHECK(grid->lanesHeight() == 0);
        const int notesBefore = grid->gridTop();
        checkBox[2]->setChecked(true);  // Expression
        REQUIRE(grid->visibleLanes().size() == 1);
        CHECK(grid->gridTop() == notesBefore + NoteGrid::kLaneHeight);
        CHECK(reported.isEmpty());  // showing does not change the loop

        // a click sets a point on the step — one step for undo, arrived in the loop
        const int y = grid->yOfValue(0, 0.5);
        click(grid, QPoint(grid->xOfPosition(4.0) + 3, y));
        REQUIRE(reported.size() == 1);
        CHECK(reported.back() == QStringLiteral("Add lane point"));
        CHECK(expression() == std::vector<LanePoint>{{4.0, 0.5}});
        CHECK(grid->pattern().timeLanes.from(ControlLane::Expression).size() == 1);

        // dragging: to step 6 and higher; free with Alt
        const QPoint point(grid->xOfPosition(4.0), y);
        mouse(grid, QEvent::MouseButtonPress, point, Qt::LeftButton);
        mouse(grid, QEvent::MouseMove, QPoint(grid->xOfPosition(6.0) + 2, grid->yOfValue(0, 0.75)), Qt::LeftButton);
        mouse(grid, QEvent::MouseButtonRelease, QPoint(grid->xOfPosition(6.0) + 2, grid->yOfValue(0, 0.75)), Qt::NoButton);
        REQUIRE(reported.size() == 2);
        CHECK(reported.back() == QStringLiteral("Move lane point"));
        CHECK(expression() == std::vector<LanePoint>{{6.0, 0.75}});
        const QPoint fresh(grid->xOfPosition(6.0), grid->yOfValue(0, 0.75));
        mouse(grid, QEvent::MouseButtonPress, fresh, Qt::LeftButton, Qt::AltModifier);
        mouse(grid, QEvent::MouseMove, QPoint(grid->xOfPosition(6.0) + 4, fresh.y()), Qt::LeftButton, Qt::AltModifier);
        mouse(grid, QEvent::MouseButtonRelease, QPoint(grid->xOfPosition(6.0) + 4, fresh.y()), Qt::NoButton, Qt::AltModifier);
        CHECK(expression() == std::vector<LanePoint>{{6.25, 0.75}});

        // a point stays between its neighbors
        click(grid, QPoint(grid->xOfPosition(10.0), grid->yOfValue(0, 0.25)));
        REQUIRE(expression().size() == 2);
        mouse(grid, QEvent::MouseButtonPress, QPoint(grid->xOfPosition(10.0), grid->yOfValue(0, 0.25)), Qt::LeftButton);
        mouse(grid, QEvent::MouseMove, QPoint(grid->xOfPosition(2.0), grid->yOfValue(0, 0.25)), Qt::LeftButton);
        mouse(grid, QEvent::MouseButtonRelease, QPoint(grid->xOfPosition(2.0), grid->yOfValue(0, 0.25)), Qt::NoButton);
        CHECK(expression().back().position == 10.0);

        // §4q (SPT-2): a double click opens the field for the value, a right click on the point deletes it
        const int beforeDouble = static_cast<int>(reported.size());
        const QPoint second(grid->xOfPosition(10.0), grid->yOfValue(0, 0.25));
        mouse(grid, QEvent::MouseButtonPress, second, Qt::LeftButton);
        mouse(grid, QEvent::MouseButtonRelease, second, Qt::NoButton);
        CHECK(static_cast<int>(reported.size()) == beforeDouble);  // grabbing without dragging changes nothing
        QString title;
        lumi::ui::setDialogObserverForTests([&](QDialog& d) {
            auto* field = qobject_cast<QInputDialog*>(&d);
            REQUIRE(field != nullptr);
            title = d.windowTitle();
            CHECK(field->doubleValue() == doctest::Approx(0.25));
            field->setDoubleValue(0.4);
            return static_cast<int>(QDialog::Accepted);
        });
        mouse(grid, QEvent::MouseButtonDblClick, second, Qt::LeftButton);
        lumi::ui::setDialogObserverForTests({});
        CHECK(title == QStringLiteral("Expression"));
        CHECK(reported.back() == QStringLiteral("Change lane point"));
        CHECK(expression() == std::vector<LanePoint>{{6.25, 0.75}, {10.0, 0.4}});
        const QPoint changed(grid->xOfPosition(10.0), grid->yOfValue(0, 0.4));
        QContextMenuEvent onPoint(QContextMenuEvent::Mouse, changed, grid->mapToGlobal(changed));
        QCoreApplication::sendEvent(grid, &onPoint);
        CHECK(reported.back() == QStringLiteral("Delete lane point"));
        CHECK(expression() == std::vector<LanePoint>{{6.25, 0.75}});

        // the menu: Clear lane
        QStringList entries;
        lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
            QAction* clearAction = nullptr;
            for (QAction* a : menu.actions())
            {
                entries << a->text() + (a->isEnabled() ? QString() : QStringLiteral(" (off)"));
                if (a->text() == QStringLiteral("Clear lane")) clearAction = a;
            }
            return clearAction;
        });
        const QPoint free(grid->xOfPosition(12.0), grid->laneTop(0) + 10);
        QContextMenuEvent right(QContextMenuEvent::Mouse, free, grid->mapToGlobal(free));
        QCoreApplication::sendEvent(grid, &right);
        lumi::ui::setMenuObserverForTests({});
        CHECK(entries == QStringList{QStringLiteral("Clear lane")});  // SPT-2: a point is deleted by the right click on it
        CHECK(reported.back() == QStringLiteral("Clear lane"));
        CHECK(expression().empty());
        CHECK(grid->visibleLanes().size() == 1);  // the lane stays shown, now empty

        // SK1 a: a hidden lane with values carries a dot after its name and keeps sounding
        click(grid, QPoint(grid->xOfPosition(2.0), grid->yOfValue(0, 0.5)));
        checkBox[2]->setChecked(false);
        CHECK(checkBox[2]->text() == QString::fromUtf8("Expression •"));
        CHECK(checkBox[2]->toolTip() == QStringLiteral("hidden, still playing"));
        CHECK(expression().size() == 1);
        CHECK(grid->lanesHeight() == 0);

        // an instrument that does not carry Expression: the lane with values is still offered
        Instrument steel = guitar();
        const QString steelFile = QDir(folder.path()).filePath(QStringLiteral("steel.lvinst"));
        REQUIRE(saveInstrument(steel, steelFile));
        editor.setInstrument(steelFile);
        CHECK(reported.back() == QStringLiteral("Change instrument"));
        REQUIRE(editor.laneCheckBoxes().size() == 2);  // Expression (with values) and Vibrato
        CHECK(editor.laneCheckBoxes()[0]->text() == QString::fromUtf8("Expression •"));
        CHECK(editor.laneCheckBoxes()[0]->toolTip().contains(QStringLiteral("does not use it")));
        CHECK(editor.laneCheckBoxes()[1]->text() == QStringLiteral("Vibrato"));
    }

    TEST_CASE("Loop editor lanes SPT-2: through the editor — default; jump; handle; tick; cursor; pedal as a ramp")
    {
        Application application;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        Instrument keys;
        keys.title = QStringLiteral("Keys");
        keys.layers[0].vibratoCent = 25.0;
        const QString file = QDir(folder.path()).filePath(QStringLiteral("keys.lvinst"));
        REQUIRE(saveInstrument(keys, file));

        InstrumentEditor editor;
        Loop loop = probe(file);
        QStringList reported;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
            reported << what;
            loop = fresh;
            editor.setLoop(loop);
        });
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        NoteGrid* grid = editor.grid();
        grid->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);
        const auto lane = [&](ControlLane s) { return loop.findPattern(QStringLiteral("Mel"))->timeLanes.from(s); };

        // SV1 a: the defaults — Expression 1, Vibrato the depth of the layer, pedals 0
        CHECK(grid->defaultOfLane(Bar{ControlLane::Expression, {}}) == 1.0);
        CHECK(grid->defaultOfLane(Bar{ControlLane::Vibrato, {}}) == 25.0);
        CHECK(grid->defaultOfLane(Bar{ControlLane::Sustain, {}}) == 0.0);

        editor.laneCheckBoxes()[2]->setChecked(true);  // Expression
        REQUIRE(grid->visibleLanes().size() == 1);
        click(grid, QPoint(grid->xOfPosition(4.0), grid->yOfValue(0, 0.1)));
        REQUIRE(lane(ControlLane::Expression).size() == 1);
        CHECK(lane(ControlLane::Expression)[0].position == 4.0);
        CHECK(std::abs(lane(ControlLane::Expression)[0].value - 0.1) < 0.04);  // the value below the mouse: to one pixel row

        // Cursor and hint (§4q): the open hand over the point, the crosshair beside it
        const QLabel* gesture = editor.findChild<QLabel*>(QStringLiteral("instrumentGestureHint"));
        REQUIRE(gesture != nullptr);
        mouse(grid, QEvent::MouseMove, QPoint(grid->xOfPosition(4.0), grid->yOfValue(0, 0.1)), Qt::NoButton);
        CHECK(grid->cursor().shape() == Qt::OpenHandCursor);
        CHECK(gesture->text().contains(QStringLiteral("Shift+click: make it a jump")));
        mouse(grid, QEvent::MouseMove, QPoint(grid->xOfPosition(12.0), grid->yOfValue(0, 0.5)), Qt::NoButton);
        CHECK(grid->cursor().shape() == Qt::CrossCursor);
        CHECK(gesture->text().startsWith(QStringLiteral("Click: add a point")));

        // Shift+click: a jump — the second handle is dragged upward right away
        mouse(grid, QEvent::MouseButtonPress, QPoint(grid->xOfPosition(4.0), grid->yOfValue(0, 0.1)), Qt::LeftButton,
             Qt::ShiftModifier);
        mouse(grid, QEvent::MouseMove, QPoint(grid->xOfPosition(6.0), grid->yOfValue(0, 0.9)), Qt::LeftButton, Qt::ShiftModifier);
        mouse(grid, QEvent::MouseButtonRelease, QPoint(grid->xOfPosition(6.0), grid->yOfValue(0, 0.9)), Qt::NoButton,
             Qt::ShiftModifier);
        CHECK(reported.back() == QStringLiteral("Add jump"));
        REQUIRE(lane(ControlLane::Expression).size() == 2);
        CHECK(lane(ControlLane::Expression)[0].position == 4.0);
        CHECK(std::abs(lane(ControlLane::Expression)[0].value - 0.1) < 0.04);
        CHECK(lane(ControlLane::Expression)[1].position == 4.0);  // the handle stays at the position
        CHECK(lane(ControlLane::Expression)[1].value == doctest::Approx(0.9).epsilon(0.05));

        // a handle of the jump: only vertical
        const double top = lane(ControlLane::Expression)[1].value;
        mouse(grid, QEvent::MouseButtonPress, QPoint(grid->xOfPosition(4.0), grid->yOfValue(0, top)), Qt::LeftButton);
        mouse(grid, QEvent::MouseMove, QPoint(grid->xOfPosition(8.0), grid->yOfValue(0, 0.8)), Qt::LeftButton);
        mouse(grid, QEvent::MouseButtonRelease, QPoint(grid->xOfPosition(8.0), grid->yOfValue(0, 0.8)), Qt::NoButton);
        CHECK(reported.back() == QStringLiteral("Move lane point"));
        CHECK(lane(ControlLane::Expression)[1].position == 4.0);
        CHECK(lane(ControlLane::Expression)[1].value == doctest::Approx(0.8).epsilon(0.05));

        // the line between the handles: both horizontally, the values stay
        const QPoint tick(grid->xOfPosition(4.0), grid->yOfValue(0, 0.45));
        CHECK(grid->jumpLineAt(0, tick) == 0);
        mouse(grid, QEvent::MouseMove, tick, Qt::NoButton);
        CHECK(grid->cursor().shape() == Qt::SizeHorCursor);
        CHECK(gesture->text() == QStringLiteral("Drag sideways: move the jump"));
        const double bottomValue = lane(ControlLane::Expression)[0].value;
        const double topValue = lane(ControlLane::Expression)[1].value;
        mouse(grid, QEvent::MouseButtonPress, tick, Qt::LeftButton);
        mouse(grid, QEvent::MouseMove, QPoint(grid->xOfPosition(8.0), tick.y() + 6), Qt::LeftButton);
        mouse(grid, QEvent::MouseButtonRelease, QPoint(grid->xOfPosition(8.0), tick.y() + 6), Qt::NoButton);
        CHECK(lane(ControlLane::Expression) == std::vector<LanePoint>{{8.0, bottomValue}, {8.0, topValue}});

        // a pedal is a line (SV2 a): two clicks are a ramp, not a stair step
        editor.laneCheckBoxes()[2]->setChecked(false);
        editor.laneCheckBoxes()[0]->setChecked(true);  // Sustain
        REQUIRE(grid->visibleLanes().size() == 1);
        click(grid, QPoint(grid->xOfPosition(2.0), grid->yOfValue(0, 1.0)));
        click(grid, QPoint(grid->xOfPosition(10.0), grid->yOfValue(0, 0.0)));
        CHECK(lane(ControlLane::Sustain) == std::vector<LanePoint>{{2.0, 1.0}, {10.0, 0.0}});
        CHECK(curveAt(lane(ControlLane::Sustain), 6.0, 0.0) == doctest::Approx(0.5));
    }

    TEST_CASE("Loop editor lanes 28d: opening another pattern shows its lanes with values (SK1 a)")
    {
        Application application;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        Instrument keys;
        const QString file = QDir(folder.path()).filePath(QStringLiteral("keys.lvinst"));
        REQUIRE(saveInstrument(keys, file));
        Loop loop = probe(file);
        Pattern second = loop.pattern.front();
        second.name = QStringLiteral("Bass");
        second.timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}, {8.0, 0.0}};
        loop.pattern.push_back(second);
        loop.channels.front().clips.push_back(LoopClip(QStringLiteral("Bass"), 1, 1));
        loop.sanitize();

        InstrumentEditor editor;
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        CHECK(editor.grid()->visibleLanes().empty());
        REQUIRE(editor.showState(loop, QStringLiteral("Bass")));
        REQUIRE(editor.grid()->visibleLanes().size() == 1);
        CHECK(editor.grid()->visibleLanes()[0] == Bar{ControlLane::Sustain, {}});
        CHECK(editor.laneCheckBoxes()[0]->isChecked());
    }

    TEST_CASE("Loop editor lanes 28d: image of the editor with all five lanes")
    {
        const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_LANES_IMAGE");
        if (target.isEmpty()) return;
        Application application;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        Instrument full = guitar(true);
        full.strings.tremoloArmDownHt = 2.0;
        full.strings.tremoloArmUpHt = 1.0;
        full.layers.push_back(sine(false));
        const QString file = QDir(folder.path()).filePath(QStringLiteral("voll.lvinst"));
        REQUIRE(saveInstrument(full, file));
        Loop image = probe(file);
        TimeLanes& z = image.pattern.front().timeLanes;
        // SPT-2: jumps as a line with two handles, a ramp, the default dashed up to the first point
        z.from(ControlLane::Sustain) = {{0.0, 1.0}, {7.0, 1.0}, {7.0, 0.0}, {8.0, 0.0}, {8.0, 0.5}, {12.0, 0.5}, {14.0, 0.0}};
        z.from(ControlLane::Expression) = {{0.0, 0.3}, {8.0, 1.0}, {12.0, 0.6}};
        z.from(ControlLane::Vibrato) = {{4.0, 0.0}, {10.0, 40.0}};
        z.from(ControlLane::Pitch) = {{8.0, 0.0}, {10.0, -2.0}, {12.0, 7.0}};  // 7 beyond ±5: drawn clipped
        image.sanitize();
        InstrumentEditor shown;
        REQUIRE(shown.showState(image, QStringLiteral("Mel")));
        shown.laneCheckBoxes()[1]->setChecked(true);  // Sostenuto empty: the default "0 % (default)" at the bottom
        shown.setAttribute(Qt::WA_DontShowOnScreen);
        shown.resize(1280, 760);
        shown.show();  // the layout is only settled after showing; nothing appears on the screen
        QCoreApplication::processEvents();
        shown.grid()->showPitch(52);
        QCoreApplication::processEvents();
        CHECK(shown.grab().save(target));
    }
}
