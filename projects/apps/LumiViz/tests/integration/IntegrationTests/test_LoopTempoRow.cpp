/**
 ****************************************************************************************
 * @file   test_LoopTempoRow.cpp
 * @brief  Loop, SPT-5: the tempo row in the Loop panel
 *         (docs/audio/Loop_Konzept.md §4q; decisions Patrik SK-T1 a, SV2 a, TP1-1 a, TP1-3 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without sound and without a shown window. First the logic without a widget (`loop/TempoZeile`):
 * the value range according to TP1-3 a, points, jumps and q. Then the row in the bar ruler,
 * operated as in the program by mouse, menu and double click (the test answers menu and
 * dialog through `setMenuObserverForTests` / `setDialogObserverForTests`).
 * `LUMIVIZ_TEMPO_ZEILE_BILD=<datei.png>` stores an image of the ruler with a lane
 * (*rit.* with q = 3, a jump as a fermata, *a tempo*).
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/widgets/OperationHelp.hpp"
#include "loop/Loop.hpp"
#include "loop/BarRuler.hpp"
#include "loop/Tempo.hpp"
#include "loop/TempoRow.hpp"

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>

#include <cmath>
#include <functional>
#include <vector>

using namespace lumi::loop;

namespace
{

void mouse(QWidget& target, QEvent::Type kind, QPoint place, Qt::MouseButton key, Qt::MouseButtons keys,
          Qt::KeyboardModifiers add = Qt::NoModifier)
{
    QMouseEvent event(kind, QPointF(place), QPointF(target.mapToGlobal(place)), key, keys, add);
    QCoreApplication::sendEvent(&target, &event);
}

void drag(QWidget& target, QPoint from, QPoint to, Qt::KeyboardModifiers add = Qt::NoModifier)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseMove, (from + to) / 2, Qt::NoButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton, add);
}

void click(QWidget& target, QPoint place, Qt::KeyboardModifiers add = Qt::NoModifier)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton, add);
}

/// A right click; `select` answers the menu (nullptr = nothing).
void rightClick(QWidget& target, QPoint place, const std::function<QAction*(QMenu&)>& select)
{
    lumi::ui::setMenuObserverForTests(select);
    QContextMenuEvent event(QContextMenuEvent::Mouse, place, target.mapToGlobal(place));
    QCoreApplication::sendEvent(&target, &event);
    lumi::ui::setMenuObserverForTests({});
}

QAction* actionWithText(QMenu& menu, const QString& start)
{
    for (QAction* a : menu.actions())
    {
        if (a->text().startsWith(start)) return a;
        if (a->menu() != nullptr)
            if (QAction* inner = actionWithText(*a->menu(), start)) return inner;
    }
    return nullptr;
}

/// Eight bars of pattern A in one channel, 120 BPM, four steps per beat (16 per bar).
Loop probe()
{
    Loop loop;
    loop.bpm = 120.0;
    loop.stepsPerBeat = 4;
    Pattern a;
    a.name = QStringLiteral("A");
    a.bars = 4;
    loop.pattern = {a};
    loop.channels = {{QStringLiteral("Piano"), true, {{QStringLiteral("A"), 0, 2}}}};
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_CASE("SPT-5 Tempo row: the value range follows the loop (TP1-3 a)")
{
    // without points ±20 around the field
    CHECK(tempoRange(72.0, {}) == TempoRange{52.0, 92.0});
    CHECK(tempoRange(176.0, {}) == TempoRange{156.0, 196.0});
    // the nocturne: 132 and a rit. to 66: 15 % of the span as margin
    const TempoRange nocturne = tempoRange(132.0, {TempoPoint{64.0, 132.0, 3}, TempoPoint{128.0, 66.0, 3}});
    CHECK(nocturne.bottom == doctest::Approx(66.0 - 9.9));
    CHECK(nocturne.top == doctest::Approx(132.0 + 20.0));  // ±20 around the field is more than 9.9
    // a point far above it: the margin follows the span
    const TempoRange farEnd = tempoRange(100.0, {TempoPoint{0.0, 300.0, 3}});
    CHECK(farEnd.bottom == doctest::Approx(70.0));
    CHECK(farEnd.top == doctest::Approx(330.0));
    // at the limits of the BPM field
    CHECK(tempoRange(30.0, {}).bottom == kBpmMin);
    CHECK(tempoRange(390.0, {}).top == kBpmMax);
}

TEST_CASE("SPT-5 Tempo row: points; jumps and q (SV2 a; TP1-1 a)")
{
    std::vector<TempoPoint> lane{TempoPoint{0.0, 120.0, 2}, TempoPoint{32.0, 60.0, 2}};
    const TempoMap previous(120.0, 4, lane);
    CHECK(beginsTempoRamp(lane, 0));
    CHECK_FALSE(beginsTempoRamp(lane, 1));

    // a point in the middle of the ramp with the tempo there: q stays, so does the curve
    CHECK(placeTempoPoint(lane, TempoPoint{12.0, previous.bpmAt(12.0), kDefaultTempoQ}) == 1);
    REQUIRE(lane.size() == 3);
    CHECK(lane[1].q == 2);
    const TempoMap after(120.0, 4, lane);
    for (const double s : {4.0, 12.0, 20.0, 31.0, 40.0})
        CHECK(after.msAt(s) == doctest::Approx(previous.msAt(s)).epsilon(1e-10));

    // at a position with a point it takes the tempo
    CHECK(placeTempoPoint(lane, TempoPoint{32.0, 66.0, 1}) == 2);
    CHECK(lane.size() == 3);
    CHECK(lane[2].bpm == 66.0);
    CHECK(lane[2].q == 2);
    // behind the last point the default
    CHECK(placeTempoPoint(lane, TempoPoint{48.0, 66.0, kDefaultTempoQ}) == 3);
    CHECK(lane[3].q == kDefaultTempoQ);
    CHECK(placeTempoPoint(lane, TempoPoint{-1.0, 66.0, 3}) == -1);

    // a jump: two points at one position; not a second time
    CHECK(placeTempoJump(lane, 2) == 3);
    CHECK(lane[3].position == 32.0);
    CHECK(inTempoJump(lane, 2));
    CHECK(inTempoJump(lane, 3));
    CHECK_FALSE(inTempoJump(lane, 1));
    CHECK(placeTempoJump(lane, 3) == -1);
    // at a jump the second one takes the tempo
    CHECK(placeTempoPoint(lane, TempoPoint{32.0, 100.0, 3}) == 3);
    CHECK(lane[2].bpm == 66.0);
    CHECK(lane[3].bpm == 100.0);
}

TEST_CASE("SPT-5 Tempo row in the bar ruler: placement; click; drag; jump; menu; double-click")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    BarRuler tempoMap;  // not shown: no window
    tempoMap.resize(900, 300);
    tempoMap.setLoop(probe(), true);
    int changes = 0;
    QString mostRecent;
    QObject::connect(&tempoMap, &BarRuler::edited, &tempoMap, [&](const Loop& fresh, const QString& what) {
        ++changes;
        mostRecent = what;
        tempoMap.showEdited(fresh);  // like the panel
    });
    QString hint;
    QObject::connect(&tempoMap, &BarRuler::hint, &tempoMap, [&](const QString& text) { hint = text; });
    const auto tempo = [&] { return tempoMap.loop().tempo; };

    // the row directly below the ruler, above all channels, two channel rows high
    const QRect row = tempoMap.tempoRectangle();
    CHECK(row.top() == BarRuler::kRulerHeight);
    CHECK(row.left() == tempoMap.headerWidth());
    CHECK(row.height() == 2 * BarRuler::kRowHeight);
    CHECK(tempoMap.channelAt(row.center().y()) == -1);
    CHECK(tempoMap.currentTempoRange() == TempoRange{100.0, 140.0});
    CHECK(tempoMap.tempoAtY(tempoMap.yOfTempo(110.0)) == 110.0);
    CHECK(tempoMap.tempoAtY(row.top()) == 140.0);
    CHECK(tempoMap.tempoAtY(row.bottom()) == 100.0);
    CHECK(tempoMap.tempoPositionAt(tempoMap.xOfTempoPosition(32.0), false) == 32.0);

    // a hint above the row; a click sets a point with the tempo of the line
    const QPoint at32(tempoMap.xOfTempoPosition(32.0), row.bottom() - 6);
    mouse(tempoMap, QEvent::MouseMove, at32, Qt::NoButton, Qt::NoButton);
    CHECK(hint.startsWith(QStringLiteral("Click: add a tempo point")));
    click(tempoMap, at32);
    CHECK(changes == 1);
    CHECK(mostRecent == QStringLiteral("Add tempo point"));
    REQUIRE(tempo().size() == 1);
    CHECK(tempo()[0] == TempoPoint{32.0, 120.0, kDefaultTempoQ});

    // dragging the point: position and tempo, one undo step
    drag(tempoMap, QPoint(tempoMap.xOfTempoPosition(32.0), tempoMap.yOfTempo(120.0)),
          QPoint(tempoMap.xOfTempoPosition(48.0), tempoMap.yOfTempo(110.0)));
    CHECK(changes == 2);
    CHECK(mostRecent == QStringLiteral("Move tempo point"));
    REQUIRE(tempo().size() == 1);
    CHECK(tempo()[0].position == 48.0);
    CHECK(tempo()[0].bpm == 110.0);

    // with Alt freely between the steps (about 2.9 pixels per step)
    drag(tempoMap, QPoint(tempoMap.xOfTempoPosition(48.0), tempoMap.yOfTempo(110.0)),
          QPoint(tempoMap.xOfTempoPosition(48.0) + 2, tempoMap.yOfTempo(110.0) - 2), Qt::AltModifier);
    CHECK(tempo()[0].position > 48.0);
    CHECK(tempo()[0].position < 49.0);
    CHECK(tempo()[0].position != std::round(tempo()[0].position));

    // Esc aborts a drag: no new point, no message
    mouse(tempoMap, QEvent::MouseButtonPress, QPoint(tempoMap.xOfTempoPosition(96.0), row.center().y()), Qt::LeftButton,
         Qt::LeftButton);
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(&tempoMap, &esc);
    mouse(tempoMap, QEvent::MouseButtonRelease, QPoint(tempoMap.xOfTempoPosition(96.0), row.center().y()), Qt::LeftButton,
         Qt::NoButton);
    CHECK(changes == 3);
    CHECK(tempo().size() == 1);

    // a point at the front and at the back: a ramp 120 -> 110 and back to the field
    tempoMap.setLoop(probe(), true);
    changes = 0;
    CHECK(tempoMap.setTempoPoint(TempoPoint{32.0, 120.0, 3}));
    CHECK(tempoMap.setTempoPoint(TempoPoint{64.0, 90.0, 3}));
    REQUIRE(tempo().size() == 2);
    CHECK(changes == 2);
    CHECK(tempoMap.currentTempoRange().bottom < 90.0);

    // Shift+click on the rear point and drag upward: a jump (back from the fermata, TP1-2 a)
    const QPoint back(tempoMap.xOfTempoPosition(64.0), tempoMap.yOfTempo(90.0));
    mouse(tempoMap, QEvent::MouseMove, back, Qt::NoButton, Qt::NoButton);
    CHECK(hint.contains(QStringLiteral("Shift+click")));
    drag(tempoMap, back, QPoint(back.x() + 40, tempoMap.yOfTempo(120.0)), Qt::ShiftModifier);
    CHECK(mostRecent == QStringLiteral("Add tempo jump"));
    REQUIRE(tempo().size() == 3);
    CHECK(tempo()[1].position == 64.0);
    CHECK(tempo()[2].position == 64.0);  // a handle of the jump only vertically
    CHECK(tempo()[1].bpm == 90.0);
    CHECK(tempo()[2].bpm == 120.0);

    // dragging the line of the jump horizontally: both points
    const int center = (tempoMap.yOfTempo(90.0) + tempoMap.yOfTempo(120.0)) / 2;
    REQUIRE(tempoMap.tempoLineAt(QPoint(back.x(), center)) == 1);
    drag(tempoMap, QPoint(back.x(), center), QPoint(tempoMap.xOfTempoPosition(80.0), center));
    CHECK(mostRecent == QStringLiteral("Move tempo jump"));
    CHECK(tempo()[1].position == 80.0);
    CHECK(tempo()[2].position == 80.0);
    CHECK(tempo()[1].bpm == 90.0);

    // double click: the field for the tempo
    lumi::ui::setDialogObserverForTests([](QDialog& dialog) {
        auto* field = qobject_cast<QInputDialog*>(&dialog);
        REQUIRE(field != nullptr);
        CHECK(field->objectName() == QStringLiteral("loopTempoValueDialog"));
        CHECK(field->doubleValue() == 120.0);
        field->setDoubleValue(84.5);
        return static_cast<int>(QDialog::Accepted);
    });
    const QPoint front(tempoMap.xOfTempoPosition(32.0), tempoMap.yOfTempo(120.0));
    QMouseEvent doubled(QEvent::MouseButtonDblClick, QPointF(front), QPointF(tempoMap.mapToGlobal(front)), Qt::LeftButton,
                       Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&tempoMap, &doubled);
    lumi::ui::setDialogObserverForTests({});
    CHECK(mostRecent == QStringLiteral("Change tempo point"));
    CHECK(tempo()[0].bpm == 84.5);

    // in the menu at the point where a ramp starts: its shape (TP1-1 a)
    const QPoint newFront(tempoMap.xOfTempoPosition(32.0), tempoMap.yOfTempo(84.5));
    bool shapeAt = false;
    rightClick(tempoMap, newFront, [&](QMenu& menu) -> QAction* {
        auto* shape = menu.findChild<QMenu*>(QStringLiteral("loopTempoShapeMenu"));
        shapeAt = shape != nullptr && shape->isEnabled();
        return actionWithText(menu, QStringLiteral("2 —"));
    });
    CHECK(shapeAt);
    CHECK(mostRecent == QStringLiteral("Change ramp shape"));
    CHECK(tempo()[0].q == 2);
    // no ramp starts at the second point of the jump: the shape is locked
    bool shapeAtEnd = true;
    rightClick(tempoMap, QPoint(tempoMap.xOfTempoPosition(80.0), tempoMap.yOfTempo(120.0)), [&](QMenu& menu) -> QAction* {
        auto* shape = menu.findChild<QMenu*>(QStringLiteral("loopTempoShapeMenu"));
        shapeAtEnd = shape != nullptr && shape->isEnabled();
        return nullptr;
    });
    CHECK_FALSE(shapeAtEnd);

    // the row draws the lane: different from without one
    const QImage with = tempoMap.grab().toImage();
    if (const QString file = qEnvironmentVariable("LUMIVIZ_TEMPO_ZEILE_BILD"); !file.isEmpty())
    {
        // rit. 120 -> 66 over four bars (q = 3), fermata as a jump to 40 and back, a tempo
        Loop image = probe();
        image.tempo = {TempoPoint{32.0, 120.0, 3}, TempoPoint{96.0, 66.0, 3},  TempoPoint{104.0, 66.0, 3},
                      TempoPoint{104.0, 40.0, 3}, TempoPoint{112.0, 40.0, 3}, TempoPoint{112.0, 120.0, 3}};
        image.sanitize();
        BarRuler showState;
        showState.resize(1100, 260);
        showState.setLoop(image, true);
        CHECK(showState.grab().save(file));
    }

    // Delete point in the menu, then Clear tempo
    const int beforeDelete = changes;
    rightClick(tempoMap, QPoint(tempoMap.xOfTempoPosition(32.0), tempoMap.yOfTempo(84.5)),
                [&](QMenu& menu) { return actionWithText(menu, QStringLiteral("Delete point")); });
    CHECK(changes == beforeDelete + 1);
    CHECK(tempo().size() == 2);
    rightClick(tempoMap, QPoint(tempoMap.xOfTempoPosition(8.0), row.top() + 6),
                [&](QMenu& menu) { return actionWithText(menu, QStringLiteral("Clear tempo")); });
    CHECK(mostRecent == QStringLiteral("Clear tempo"));
    CHECK(tempo().empty());
    CHECK(tempoMap.grab().toImage() != with);
}
