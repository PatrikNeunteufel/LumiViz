/**
 ****************************************************************************************
 * @file   test_LoopClipExpression.cpp
 * @brief  Loop, stages 28e and 28g: the expression as a curve on the clip in the loop panel,
 *         edited in an overlay (docs/audio/Spielweisen_Konzept.md §1a;
 *         decisions Patrik S140/S141: SF5 d, SK8 a; S280: Ü1 a, Ü2 a — replace SK13 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026, December 2026
 *
 * @details
 * Without sound and without a shown window, as in the program: the axis reports, the panel
 * executes through the CommandBus. `LUMIVIZ_LOOP_EXPRESSION_IMAGE=<datei.png>` stores two
 * images of the axis: without the overlay (a silent clip with "silent") and with it
 * (`_overlay`: all curves with points, a clip without a curve with the line at 1).
 *
 * - Geometry: value and position there and back, sixteenths of a bar, free with Alt.
 * - Without the overlay no curve can be grabbed: a drag at the line moves the clip
 *   (the finding of S280: the point `[0, 0]` used to be created there).
 * - The overlay is switched on with E, button and menu, off with E, button and Esc.
 * - Inside it a click anywhere in the clip sets a point, dragging moves it (between the
 *   neighbors), a double click deletes it (and opens no editor), in the menu *Delete point* and
 *   *Clear expression* — one undo step each; clips are neither moved nor marked.
 * - "silent" at the name of a clip that is silent over its whole length.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/ClipCurve.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/BarRuler.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QFileInfo>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QSettings>

#include <memory>

using namespace lumi::loop;

namespace
{

/// Two bases (A: 4 bars, B: 8 bars), two channels — as in test_LoopArrangement:
/// Drums: A from bar 0 twice, B from bar 8; Perc: A from bar 4.
Loop probe()
{
    Loop loop;
    Pattern a;
    a.name = QStringLiteral("A");
    a.bars = 4;
    Pattern b;
    b.name = QStringLiteral("B");
    b.bars = 8;
    loop.pattern = {a, b};
    loop.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("A"), 0, 2}, {QStringLiteral("B"), 8, 1}}},
                    {QStringLiteral("Perc"), true, {{QStringLiteral("A"), 4, 1}}}};
    return loop;
}

void mouse(QWidget& target, QEvent::Type kind, QPoint place, Qt::MouseButton key, Qt::MouseButtons keys,
          Qt::KeyboardModifiers add = Qt::NoModifier)
{
    QMouseEvent event(kind, QPointF(place), QPointF(target.mapToGlobal(place)), key, keys, add);
    QCoreApplication::sendEvent(&target, &event);
}

void click(QWidget& target, QPoint place)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton);
}

void drag(QWidget& target, QPoint from, QPoint to, Qt::KeyboardModifiers add = Qt::NoModifier)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseMove, (from + to) / 2, Qt::NoButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton, add);
}

void key(QWidget& target, Qt::Key k, Qt::KeyboardModifiers add = Qt::NoModifier)
{
    QKeyEvent pressure(QEvent::KeyPress, k, add);
    QCoreApplication::sendEvent(&target, &pressure);
}

/// The entries of the menu at the place, with " (off)" for gray ones; `select` = this one is triggered.
QStringList menuAt(QWidget& target, QPoint place, const QString& select = {})
{
    QStringList entries;
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        QAction* matches = nullptr;
        for (QAction* a : menu.actions())
        {
            if (a->isSeparator()) continue;
            entries << a->text() + (a->isEnabled() ? QString() : QStringLiteral(" (off)"));
            if (a->text() == select) matches = a;
        }
        return matches;
    });
    QContextMenuEvent right(QContextMenuEvent::Mouse, place, target.mapToGlobal(place));
    QCoreApplication::sendEvent(&target, &right);
    lumi::ui::setMenuObserverForTests({});
    return entries;
}

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopClipExpression"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Panel and axis as in the program (not shown), with a CommandBus of their own.
struct Setup
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    OwnSettings settings;
    ServiceContainer services;
    ICommandBus* bus = nullptr;
    std::unique_ptr<LoopPanel> panel;
    BarRuler* axis = nullptr;
    QLabel* clipRow = nullptr;

    Setup()
    {
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        bus = services.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);
        panel = std::make_unique<LoopPanel>(services);
        panel->resize(1200, 300);
        clipRow = panel->findChild<QLabel*>(QStringLiteral("loopClip"));
        REQUIRE(clipRow != nullptr);
        panel->fresh();  // as in the program: first New (or Load), then the axis is ready
        panel->setLoop(probe());
        axis = panel->barRuler();
        axis->resize(1200, 220);
    }
    [[nodiscard]] const std::vector<LanePoint>& curve(int k, int c) const
    {
        return panel->loop().channels[static_cast<std::size_t>(k)].clips[static_cast<std::size_t>(c)].expression;
    }
    [[nodiscard]] const LoopClip& clip(int k, int c) const
    {
        return axis->loop().channels[static_cast<std::size_t>(k)].clips[static_cast<std::size_t>(c)];
    }
};

}  // namespace

TEST_SUITE("LoopClipExpression")
{
    TEST_CASE("Loop clip expression 28g: without the overlay a drag on the line moves the clip (finding S280)")
    {
        Setup a;
        BarRuler& axis = *a.axis;
        axis.select(0, 1);  // B alone marked — before S280 this was the condition for the line
        const QRect r = axis.clipRectangle(0, 1);
        CHECK(axis.overlay().isEmpty());
        CHECK_FALSE(axis.curveGrabbable(0, 1));
        // the grab point 4 px below the top edge, where the line "Expression 1" lay until S280: dragged to
        // the lower left — into the channel Perc, to bar 12 (there is room there)
        const QPoint top(r.center().x(), BarRuler::yOfExpression(r, 1.0));
        const QRect perc = axis.clipRectangle(1, 0);
        const QPoint target(top.x() + axis.xOfBar(4) - axis.xOfBar(0), perc.bottom() + 30);
        drag(axis, top, target);
        CHECK(a.bus->undoDescription() == "Move clip");
        REQUIRE(a.panel->loop().channels[1].clips.size() == 2);
        for (const Channel& channel : a.panel->loop().channels)
            for (const LoopClip& clip : channel.clips) CHECK(clip.expression.empty());
        // a click sets no point either, and the double click opens the editor as always
        int editors = 0;
        QObject::connect(&axis, &BarRuler::editorRequested, &axis, [&editors](const QString&) { ++editors; });
        const QPoint center = axis.clipRectangle(0, 0).center();
        click(axis, center);
        mouse(axis, QEvent::MouseButtonDblClick, center, Qt::LeftButton, Qt::LeftButton);
        mouse(axis, QEvent::MouseButtonRelease, center, Qt::LeftButton, Qt::NoButton);
        CHECK(editors == 1);
        CHECK(a.curve(0, 0).empty());
    }

    TEST_CASE("Loop clip expression 28g: the overlay on and off — key E; button; menu; Esc")
    {
        Setup a;
        BarRuler& axis = *a.axis;
        QStringList reported;
        QObject::connect(&axis, &BarRuler::overlayChanged, &axis,
                         [&reported](const QString& id) { reported << id; });
        REQUIRE(clipCurves().size() == 1);
        CHECK(clipCurves().front().id == expressionId());
        // the key E switches on and off again
        key(axis, Qt::Key_E);
        CHECK(axis.overlay() == expressionId());
        CHECK(a.clipRow->text().startsWith(QStringLiteral("Expression overlay")));
        key(axis, Qt::Key_E);
        CHECK(axis.overlay().isEmpty());
        // Ctrl+E is not the key (Ü2 a: without a modifier)
        key(axis, Qt::Key_E, Qt::ControlModifier);
        CHECK(axis.overlay().isEmpty());
        // the button in the header: left of the ruler, entirely in the name column
        const QRect button = axis.overlayButton(0);
        REQUIRE(button.isValid());
        CHECK(button.right() < axis.headerWidth());
        CHECK(button.bottom() < 24);
        click(axis, button.center());
        CHECK(axis.overlay() == expressionId());
        // Esc switches off
        key(axis, Qt::Key_Escape);
        CHECK(axis.overlay().isEmpty());
        // the menu of a clip offers it
        const QStringList entries = menuAt(axis, axis.clipRectangle(0, 0).center(), QStringLiteral("Edit expression (E)"));
        CHECK(entries.contains(QStringLiteral("Edit expression (E)")));
        CHECK(entries.contains(QStringLiteral("Clear expression (off)")));
        CHECK(axis.overlay() == expressionId());
        click(axis, button.center());
        CHECK(axis.overlay().isEmpty());
        CHECK(reported == QStringList{expressionId(), QString(), expressionId(), QString(), expressionId(), QString()});
    }

    TEST_CASE("Loop clip expression 28g: in the overlay set; drag; delete; Clear expression; Undo")
    {
        Setup a;
        BarRuler& axis = *a.axis;
        int editors = 0;
        QObject::connect(&axis, &BarRuler::editorRequested, &axis, [&editors](const QString&) { ++editors; });

        // --- geometry: value and position there and back
        const QRect r = axis.clipRectangle(0, 0);
        REQUIRE(r.height() >= 20);
        CHECK(BarRuler::expressionAt(r, BarRuler::yOfExpression(r, 0.5)) == doctest::Approx(0.5));
        CHECK(BarRuler::yOfExpression(r, 1.0) < BarRuler::yOfExpression(r, 0.0));
        CHECK(BarRuler::expressionAt(r, r.top()) == 1.0);
        CHECK(axis.clipPositionAt(a.clip(0, 0), axis.xOfClipPosition(a.clip(0, 0), 2.5), false) == 2.5);
        CHECK(axis.clipPositionAt(a.clip(0, 0), axis.xOfClipPosition(a.clip(0, 0), 3.0), false) == 3.0);

        // --- in the overlay every clip can be grabbed, even without being marked
        const QPoint onLine(axis.xOfClipPosition(a.clip(0, 0), 2.0), BarRuler::yOfExpression(r, 1.0));
        CHECK_FALSE(axis.onExpression(0, 0, onLine));
        key(axis, Qt::Key_E);
        REQUIRE(axis.overlay() == expressionId());
        CHECK(axis.curveGrabbable(0, 0));
        CHECK(axis.curveGrabbable(0, 1));
        CHECK(axis.curveGrabbable(1, 0));
        CHECK(axis.onExpression(0, 0, onLine));
        CHECK(axis.onExpression(0, 0, onLine + QPoint(0, 10)));  // anywhere in the clip
        // over the clip: cursor and hint
        mouse(axis, QEvent::MouseMove, onLine, Qt::NoButton, Qt::NoButton);
        CHECK(axis.cursor().shape() == Qt::CrossCursor);
        CHECK(a.clipRow->text().startsWith(QStringLiteral("Expression: click to set a point")));

        // --- a click sets a point — one undo step, arrived in the loop
        click(axis, onLine);
        CHECK(a.bus->undoDescription() == "Add expression point");
        CHECK(a.curve(0, 0) == std::vector<LanePoint>{{2.0, 1.0}});
        CHECK(a.clip(0, 0).startBar == 0);  // the clip has not moved

        // --- dragging: to bar 3, half strength
        const QPoint target(axis.xOfClipPosition(a.clip(0, 0), 3.0), BarRuler::yOfExpression(r, 0.5));
        drag(axis, onLine, target);
        CHECK(a.bus->undoDescription() == "Move expression point");
        CHECK(a.curve(0, 0) == std::vector<LanePoint>{{3.0, 0.5}});
        CHECK(a.clip(0, 0).startBar == 0);
        // over the point: the hint names the level (SK9 a)
        mouse(axis, QEvent::MouseMove, target, Qt::NoButton, Qt::NoButton);
        CHECK(axis.cursor().shape() == Qt::SizeAllCursor);
        CHECK(a.clipRow->text().startsWith(QStringLiteral("Expression -12.0 dB")));
        // free with Alt
        const QPoint free(target.x() + 3, target.y());
        drag(axis, target, free, Qt::AltModifier);
        CHECK(a.curve(0, 0).front().position == axis.clipPositionAt(a.clip(0, 0), free.x(), true));
        const double positionFree = a.curve(0, 0).front().position;

        // --- a second point; while dragged it stays behind the first
        const QPoint second(axis.xOfClipPosition(a.clip(0, 0), 6.0), BarRuler::yOfExpression(r, 0.5));
        click(axis, second);
        REQUIRE(a.curve(0, 0).size() == 2);
        // (the drag passes bar 3.5 — there was still room, it stays there; bar 1 would be before it)
        drag(axis, second, QPoint(axis.xOfClipPosition(a.clip(0, 0), 1.0), second.y()));
        REQUIRE(a.curve(0, 0).size() == 2);
        CHECK(a.curve(0, 0).back().position == 3.5);
        CHECK(a.curve(0, 0).back().position > a.curve(0, 0).front().position);
        REQUIRE(a.bus->undo());  // back to bar 6
        REQUIRE(a.curve(0, 0).back().position == 6.0);

        // --- a double click on the point deletes it — and opens no editor
        mouse(axis, QEvent::MouseButtonPress, second, Qt::LeftButton, Qt::LeftButton);
        mouse(axis, QEvent::MouseButtonRelease, second, Qt::LeftButton, Qt::NoButton);
        mouse(axis, QEvent::MouseButtonDblClick, second, Qt::LeftButton, Qt::LeftButton);
        mouse(axis, QEvent::MouseButtonRelease, second, Qt::LeftButton, Qt::NoButton);
        CHECK(a.bus->undoDescription() == "Delete expression point");
        CHECK(a.curve(0, 0) == std::vector<LanePoint>{{positionFree, 0.5}});
        CHECK(editors == 0);
        REQUIRE(a.bus->undo());  // Undo brings it back
        CHECK(a.curve(0, 0).size() == 2);

        // --- the menu in the overlay: Delete point at the point, otherwise gray; Clear expression
        CHECK(menuAt(axis, second, QStringLiteral("Delete point")) ==
              QStringList{QStringLiteral("Delete point"), QStringLiteral("Clear expression"), QStringLiteral("Back to the clips (E)")});
        CHECK(a.bus->undoDescription() == "Delete expression point");
        REQUIRE(a.bus->undo());
        const QPoint center = axis.clipRectangle(0, 0).center() + QPoint(0, -2);
        REQUIRE(axis.expressionPointAt(0, 0, center) < 0);
        CHECK(menuAt(axis, center, QStringLiteral("Clear expression")).front() == QStringLiteral("Delete point (off)"));
        CHECK(a.bus->undoDescription() == "Clear expression");
        CHECK(a.curve(0, 0).empty());
        CHECK(menuAt(axis, center).contains(QStringLiteral("Clear expression (off)")));
        REQUIRE(a.bus->undo());  // the curve is there again
        REQUIRE(a.curve(0, 0).size() == 2);

        // --- clips are not moved or marked: a drag sets a point in Perc
        axis.select(0, 0);
        const QRect perc = axis.clipRectangle(1, 0);
        const QPoint percCenter = perc.center();
        drag(axis, percCenter, percCenter + QPoint(axis.xOfBar(1) - axis.xOfBar(0), 0));
        CHECK(a.bus->undoDescription() == "Add expression point");
        CHECK(a.clip(1, 0).startBar == 4);
        CHECK(a.curve(1, 0).size() == 1);
        // on a free area no frame and no deselecting; Del and Ctrl+D do nothing
        click(axis, QPoint(axis.xOfBar(20), perc.center().y()));
        CHECK(axis.selectedChannel() == 1);
        const std::size_t clipsBefore = a.panel->loop().channels[1].clips.size();
        key(axis, Qt::Key_D, Qt::ControlModifier);
        key(axis, Qt::Key_Delete);
        CHECK(a.panel->loop().channels[1].clips.size() == clipsBefore);
        CHECK(a.bus->undoDescription() == "Add expression point");

        // --- Esc during a drag only cancels the drag, the second Esc leaves the overlay
        mouse(axis, QEvent::MouseButtonPress, percCenter, Qt::LeftButton, Qt::LeftButton);
        key(axis, Qt::Key_Escape);
        mouse(axis, QEvent::MouseButtonRelease, percCenter, Qt::LeftButton, Qt::NoButton);
        CHECK(axis.overlay() == expressionId());
        key(axis, Qt::Key_Escape);
        CHECK(axis.overlay().isEmpty());
        CHECK_FALSE(axis.curveGrabbable(0, 0));

        if (const QString image = qEnvironmentVariable("LUMIVIZ_LOOP_EXPRESSION_IMAGE"); !image.isEmpty())
        {
            // without the overlay: A x 2 with a curve, B without, Perc silent over its whole length ("silent")
            Loop withCurves = a.panel->loop();
            withCurves.channels[1].clips[0].expression = {{0.0, 0.0}};
            a.panel->setLoop(withCurves);
            axis.resize(1200, 160);
            CHECK(axis.grab().save(image));
            key(axis, Qt::Key_E);
            const QFileInfo info(image);
            CHECK(axis.grab().save(info.path() + QStringLiteral("/") + info.completeBaseName() + QStringLiteral("_overlay.") +
                                    info.suffix()));
        }
    }

    TEST_CASE("Loop clip expression 28g: silent over the whole length — \"silent\" beside the name")
    {
        LoopClip clip{QStringLiteral("A"), 0, 2};
        CHECK_FALSE(silentOverWholeLength(clip, 8.0));  // without a curve: 1
        clip.expression = {{0.0, 0.0}};                 // the case from the Kuehreihen (S280)
        CHECK(silentOverWholeLength(clip, 8.0));
        clip.expression = {{-2.0, 0.0}, {9.0, 0.0}};    // points only outside, both 0
        CHECK(silentOverWholeLength(clip, 8.0));
        clip.expression = {{1.0, 0.0}};                 // before it the default 1 applies
        CHECK_FALSE(silentOverWholeLength(clip, 8.0));
        clip.expression = {{0.0, 1.0}, {2.0, 0.0}};     // first loud, then silent
        CHECK_FALSE(silentOverWholeLength(clip, 8.0));
        clip.expression = {{0.0, 0.0}, {4.0, 0.0}, {4.0, 0.3}};  // a jump upward
        CHECK_FALSE(silentOverWholeLength(clip, 8.0));
        clip.expression = {{0.0, 0.0}, {9.0, 0.5}};     // rises within the clip
        CHECK_FALSE(silentOverWholeLength(clip, 8.0));
    }
}
