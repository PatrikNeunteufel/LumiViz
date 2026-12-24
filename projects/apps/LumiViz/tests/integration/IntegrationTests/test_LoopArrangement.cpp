/**
 * @file test_LoopArrangement.cpp
 * @brief Loop, stage 6a: editing the arrangement — the functions on the
 *        model (`loop/Bearbeiten`), the axis of the panel (`loop/Taktachse`)
 *        and the panel with file row and undo
 *        (docs/audio/Loop_Konzept.md §4c)
 *
 * Without sound and without a window: axis and panel are not shown, the mouse
 * arrives as an event.
 */

#include <doctest.h>

#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/OpenLoops.hpp"
#include "loop/BarRuler.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "services/CommandBus.hpp"
#include "services/EventBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "services/events/UIEvents.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFile>
#include <QKeyEvent>
#include <QCheckBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>

#include <memory>

using namespace lumi::loop;

namespace
{

/// Two bases (A: 4 bars, B: 8 bars), two channels:
/// Drums: A from bar 0 twice (0 to 8), B from bar 8 (8 to 16)
/// Perc:  A from bar 4 (4 to 8)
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
    loop.sanitize();  // since stage 15l: the ids of the channels
    return loop;
}

const LoopClip& clipIn(const Loop& loop, int channel, int clip)
{
    return loop.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)];
}

/// The rules of the model still hold: `sanitize` finds nothing to correct.
bool isInOrder(const Loop& loop)
{
    Loop sanitized = loop;
    QStringList report;
    sanitized.sanitize(&report);
    return report.isEmpty() && sanitized == loop;
}

void mouse(QWidget& target, QEvent::Type kind, QPoint place, Qt::MouseButton key, Qt::MouseButtons keys,
          Qt::KeyboardModifiers add = Qt::NoModifier)
{
    QMouseEvent event(kind, QPointF(place), QPointF(target.mapToGlobal(place)), key, keys, add);
    QCoreApplication::sendEvent(&target, &event);
}

void drag(QWidget& target, QPoint from, QPoint to, bool releaseMouse = true)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseMove, (from + to) / 2, Qt::NoButton, Qt::LeftButton);
    mouse(target, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton);
    if (releaseMouse) mouse(target, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
}

void key(QWidget& target, int key, Qt::KeyboardModifiers keys = Qt::NoModifier)
{
    QKeyEvent event(QEvent::KeyPress, key, keys);
    QCoreApplication::sendEvent(&target, &event);
}

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopArrangement"));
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

TEST_SUITE("LoopArrangement")
{
    TEST_CASE("Loop editing: a new clip is an empty base of four bars and needs room")
    {
        Loop loop = probe();
        REQUIRE(isInOrder(loop));
        CHECK(isFree(loop, 1, 0, 4));
        CHECK_FALSE(isFree(loop, 1, 2, 4));  // reaches into the clip from bar 4
        CHECK_FALSE(isFree(loop, 0, 4, 4));
        CHECK(isFree(loop, 0, 4, 4, 0));     // the clip itself does not count
        CHECK_FALSE(isFree(loop, 5, 0, 4));  // the channel does not exist
        CHECK_FALSE(isFree(loop, 1, -1, 4));

        CHECK(newClip(loop, 1, 2) == -1);
        CHECK(loop == probe());
        CHECK(newClip(loop, 1, 8) == 1);
        CHECK(newClip(loop, 1, 0) == 0);  // sorted: it is now at the front
        REQUIRE(loop.pattern.size() == 4);
        CHECK(clipIn(loop, 1, 0).pattern == QStringLiteral("Pattern 2"));
        CHECK(clipIn(loop, 1, 2).pattern == QStringLiteral("Pattern 1"));
        const Pattern* fresh = loop.findPattern(QStringLiteral("Pattern 1"));
        REQUIRE(fresh != nullptr);
        CHECK(fresh->bars == kBarsNew);
        CHECK(fresh->kind == PatternKind::Drumkit);
        CHECK(fresh->lanes.empty());
        CHECK(loop.clipBars(clipIn(loop, 1, 0)) == 4);
        CHECK(isInOrder(loop));
    }

    TEST_CASE("Loop editing: move — to the requested place or else to the nearest free edge")
    {
        Loop loop = probe();
        // in the same channel, free: B from 8 to 10
        CHECK(shiftClip(loop, 0, 1, 0, 10) == 1);
        CHECK(clipIn(loop, 0, 1).startBar == 10);
        // into the clip before it: it stops at that clip's end
        CHECK(shiftClip(loop, 0, 1, 0, 6) == 1);
        CHECK(clipIn(loop, 0, 1).startBar == 8);
        // before the start: bar 0 is occupied, so to the end of A again
        CHECK(shiftClip(loop, 0, 1, 0, -5) == 1);
        CHECK(clipIn(loop, 0, 1).startBar == 8);
        CHECK(loop == probe());

        // into the other channel, where there is no room: behind the last clip
        CHECK(shiftClip(loop, 1, 0, 0, 4) == 2);
        CHECK(loop.channels[1].clips.empty());
        REQUIRE(loop.channels[0].clips.size() == 3);
        CHECK(clipIn(loop, 0, 2).startBar == 16);
        CHECK(clipIn(loop, 0, 2).pattern == QStringLiteral("A"));
        // and back, to the start of the empty channel
        CHECK(shiftClip(loop, 0, 2, 1, 0) == 0);
        CHECK(clipIn(loop, 1, 0).startBar == 0);
        CHECK(isInOrder(loop));

        // A (twice, 8 bars) across B: from the center on, the edge behind it is nearer
        CHECK(shiftClip(loop, 0, 0, 0, 7) == 0);
        CHECK(clipIn(loop, 0, 0).startBar == 0);
        CHECK(shiftClip(loop, 0, 0, 0, 9) == 1);
        CHECK(clipIn(loop, 0, 1).startBar == 16);
        CHECK(clipIn(loop, 0, 0).pattern == QStringLiteral("B"));
        CHECK(isInOrder(loop));

        CHECK(shiftClip(loop, 0, 7, 0, 0) == -1);  // the clip does not exist
        CHECK(shiftClip(loop, 0, 0, 9, 0) == -1);  // nor does the channel
    }

    TEST_CASE("Loop editing: at the edges the clip becomes longer and shorter in whole patterns")
    {
        Loop loop = probe();
        // right edge of A (twice, the next clip starts at 8)
        CHECK(setEnd(loop, 0, 0, 13) == 0);
        CHECK(clipIn(loop, 0, 0).repeats == 2);  // it goes no further
        CHECK(setEnd(loop, 0, 0, 5) == 0);
        CHECK(clipIn(loop, 0, 0).repeats == 1);
        CHECK(setEnd(loop, 0, 0, -3) == 0);
        CHECK(clipIn(loop, 0, 0).repeats == 1);  // at least once
        CHECK(setEnd(loop, 0, 0, 6) == 0);
        CHECK(clipIn(loop, 0, 0).repeats == 2);  // 6 is nearer to 8 than to 4
        // without neighbors: as many times as the mouse reaches
        CHECK(setEnd(loop, 1, 0, 17) == 0);
        CHECK(clipIn(loop, 1, 0).repeats == 3);
        CHECK(loop.clipBars(clipIn(loop, 1, 0)) == 12);
        CHECK(setEnd(loop, 1, 0, 8) == 0);
        CHECK(loop == probe());

        // left edge: the end stays
        CHECK(setStart(loop, 1, 0, 0) == 0);
        CHECK(clipIn(loop, 1, 0).startBar == 0);
        CHECK(clipIn(loop, 1, 0).repeats == 2);
        CHECK(setStart(loop, 1, 0, -9) == 0);
        CHECK(clipIn(loop, 1, 0).startBar == 0);  // it cannot go before bar 0
        CHECK(setStart(loop, 1, 0, 7) == 0);
        CHECK(clipIn(loop, 1, 0).startBar == 4);
        CHECK(clipIn(loop, 1, 0).repeats == 1);
        // B (8 bars) touches A on the left: it stays as it is
        CHECK(setStart(loop, 0, 1, 0) == 1);
        CHECK(loop == probe());
        CHECK(isInOrder(loop));
    }

    TEST_CASE("Loop editing: copies stay connected; a base without a clip goes away")
    {
        Loop loop = probe();
        CHECK(baseUsers(loop, QStringLiteral("A")) == 2);
        // B lies behind A: the copy goes behind B
        CHECK(duplicate(loop, 0, 0) == 2);
        CHECK(clipIn(loop, 0, 2).startBar == 16);
        CHECK(clipIn(loop, 0, 2).repeats == 2);
        CHECK(clipIn(loop, 0, 2).pattern == QStringLiteral("A"));
        CHECK(loop.pattern.size() == 2);  // no new base
        CHECK(baseUsers(loop, QStringLiteral("A")) == 3);
        CHECK(loop.passBars() == 24);

        // renaming applies to all copies
        CHECK_FALSE(renameBase(loop, QStringLiteral("A"), QStringLiteral("B")));
        CHECK_FALSE(renameBase(loop, QStringLiteral("A"), QStringLiteral("  ")));
        CHECK_FALSE(renameBase(loop, QStringLiteral("gibt es nicht"), QStringLiteral("X")));
        CHECK(renameBase(loop, QStringLiteral("A"), QStringLiteral(" Grund ")));
        CHECK(baseUsers(loop, QStringLiteral("Grund")) == 3);
        CHECK(baseUsers(loop, QStringLiteral("A")) == 0);
        CHECK(loop.findPattern(QStringLiteral("A")) == nullptr);
        CHECK(isInOrder(loop));

        // the last clip of a base takes it along
        CHECK(deleteClip(loop, 0, 1));
        CHECK(loop.findPattern(QStringLiteral("B")) == nullptr);
        CHECK(loop.pattern.size() == 1);
        CHECK(deleteClip(loop, 0, 0));
        CHECK(loop.findPattern(QStringLiteral("Grund")) != nullptr);  // two copies still play it
        CHECK_FALSE(deleteClip(loop, 0, 5));
        CHECK(isInOrder(loop));
    }

    TEST_CASE("Loop editing: create; rename; toggle and delete channels")
    {
        Loop loop = probe();
        CHECK(addChannel(loop) == 2);
        CHECK(loop.channels[2].name == QStringLiteral("Channel 1"));
        CHECK(loop.channels[2].on);
        CHECK(addChannel(loop) == 3);
        CHECK(loop.channels[3].name == QStringLiteral("Channel 2"));
        CHECK(renameChannel(loop, 3, QStringLiteral(" Bass ")));
        CHECK(loop.channels[3].name == QStringLiteral("Bass"));
        CHECK_FALSE(renameChannel(loop, 3, QString()));
        CHECK_FALSE(renameChannel(loop, 9, QStringLiteral("X")));
        CHECK(setChannelOn(loop, 0, false));
        CHECK_FALSE(loop.channels[0].on);
        CHECK(loop.passBars() == 16);  // a channel that is off counts for the length

        // Drums goes: B only played there, A lives on in Perc
        CHECK(removeChannel(loop, 0));
        REQUIRE(loop.channels.size() == 3);
        CHECK(loop.channels[0].name == QStringLiteral("Perc"));
        CHECK(loop.findPattern(QStringLiteral("B")) == nullptr);
        CHECK(loop.findPattern(QStringLiteral("A")) != nullptr);
        CHECK_FALSE(removeChannel(loop, 3));
        CHECK(isInOrder(loop));
    }

    TEST_CASE("Loop editing: shift; copy and delete several clips at once")
    {
        // Stage 12c (S113). probe(): Drums A 0 to 8, B 8 to 16; Perc A 4 to 8
        Loop loop = probe();
        loop.channels[1].clips[0].effects.fetch<ClipEcho>().on = true;
        const Loop previous = loop;
        CHECK(findClip(loop, {0, 8}) == 1);
        CHECK(findClip(loop, {0, 9}) == -1);
        CHECK(findClip(loop, {7, 0}) == -1);

        SUBCASE("shift: all by the same bars; their placement to each other stays")
        {
            std::vector<ClipPlace> places = {{0, 0}, {1, 4}};
            REQUIRE(shiftClips(loop, places, 0, 16));
            CHECK(places == std::vector<ClipPlace>{{0, 16}, {1, 20}});
            CHECK(clipIn(loop, 0, 1) == LoopClip{QStringLiteral("A"), 16, 2});
            CHECK(clipIn(loop, 1, 0).startBar == 20);
            CHECK(clipIn(loop, 1, 0).effects.value<ClipEcho>().on);  // the effects travel along
            CHECK(isInOrder(loop));
        }
        SUBCASE("if another clip lies at one of the targets nothing happens")
        {
            std::vector<ClipPlace> places = {{0, 0}, {1, 4}};
            CHECK_FALSE(shiftClips(loop, places, 0, 4));  // A would come to 4 to 12, B lies there
            CHECK(loop == previous);
            CHECK(places == std::vector<ClipPlace>{{0, 0}, {1, 4}});
            // the group may slide over itself in the process
            std::vector<ClipPlace> both = {{0, 0}, {0, 8}};
            REQUIRE(shiftClips(loop, both, 0, 4));
            CHECK(clipIn(loop, 0, 0).startBar == 4);
            CHECK(clipIn(loop, 0, 1).startBar == 12);
            CHECK(isInOrder(loop));
        }
        SUBCASE("the offset is shortened: not before bar 0 and not out of the channels")
        {
            std::vector<ClipPlace> perc = {{1, 4}};
            REQUIRE(shiftClips(loop, perc, 0, -100));
            CHECK(perc == std::vector<ClipPlace>{{1, 0}});
            std::vector<ClipPlace> b = {{0, 8}};
            REQUIRE(shiftClips(loop, b, 5, 0));  // there is only one more channel
            CHECK(b == std::vector<ClipPlace>{{1, 8}});
            CHECK(isInOrder(loop));
            // if nothing is left of the offset, nothing has changed
            std::vector<ClipPlace> front = {{0, 0}};
            CHECK_FALSE(shiftClips(loop, front, -3, -3));
            std::vector<ClipPlace> missing = {{0, 3}};
            CHECK_FALSE(shiftClips(loop, missing, 0, 4));
        }
        SUBCASE("copy: the group as a whole to the first position behind it where all have room")
        {
            std::vector<ClipPlace> places = {{0, 0}, {1, 4}};
            REQUIRE(duplicateClips(loop, places));
            // directly behind it (from bar 8) the copy of A would lie on B: it only fits from 16
            CHECK(places == std::vector<ClipPlace>{{0, 16}, {1, 20}});
            CHECK(loop.channels[0].clips.size() == 3u);
            CHECK(loop.channels[1].clips.size() == 2u);
            CHECK(clipIn(loop, 0, 0) == clipIn(previous, 0, 0));  // the originals stay
            CHECK(clipIn(loop, 1, 1).effects.value<ClipEcho>().on);          // the copy takes the effects along
            CHECK(clipIn(loop, 1, 1).pattern == QStringLiteral("A"));  // and stays linked
            CHECK(isInOrder(loop));
        }
        SUBCASE("delete: all named ones; a base without a clip goes along")
        {
            REQUIRE(deleteClips(loop, {{0, 0}, {1, 4}}));
            CHECK(loop.channels[0].clips.size() == 1u);
            CHECK(loop.channels[1].clips.empty());
            CHECK(loop.findPattern(QStringLiteral("A")) == nullptr);
            CHECK(loop.findPattern(QStringLiteral("B")) != nullptr);
            CHECK_FALSE(deleteClips(loop, {{0, 0}}));  // that one no longer exists
            CHECK_FALSE(deleteClips(loop, {}));
        }
    }

    TEST_CASE("Bar ruler: mark several clips — Ctrl+click; frame; and what then applies to all")
    {
        // Stage 12c (S113), sketch §4g
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        BarRuler axis;
        axis.resize(900, 260);
        Loop loop = probe();
        loop.channels[1].clips[0].effects.fetch<ClipHall>().on = true;  // carries the marker fx
        axis.setLoop(loop, true);

        int changes = 0;
        QString mostRecent;
        QObject::connect(&axis, &BarRuler::edited, &axis, [&](const Loop& fresh, const QString& what) {
            ++changes;
            mostRecent = what;
            axis.showEdited(fresh);
        });
        const auto click = [&axis](QPoint place, Qt::KeyboardModifiers add = Qt::NoModifier) {
            mouse(axis, QEvent::MouseButtonPress, place, Qt::LeftButton, Qt::LeftButton, add);
            mouse(axis, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton, add);
        };
        const QPoint drumsA = axis.clipRectangle(0, 0).center();
        const QPoint drumsB = axis.clipRectangle(0, 1).center();
        const QPoint percA = axis.clipRectangle(1, 0).center();
        const int perBar = axis.xOfBar(1) - axis.xOfBar(0);

        SUBCASE("Ctrl+click adds a clip and takes it out again")
        {
            click(drumsA);
            CHECK(axis.marked() == std::vector<ClipPlace>{{0, 0}});
            click(percA, Qt::ControlModifier);
            CHECK(axis.marked() == std::vector<ClipPlace>{{0, 0}, {1, 4}});
            CHECK(axis.isMarked(0, 0));
            CHECK(axis.isMarked(1, 0));
            CHECK_FALSE(axis.isMarked(0, 1));
            // the one clicked last is the clip of the selection
            CHECK(axis.selectedChannel() == 1);
            click(percA, Qt::ControlModifier);
            CHECK(axis.marked() == std::vector<ClipPlace>{{0, 0}});
            CHECK(axis.selectedChannel() == 0);
            click(drumsA, Qt::ControlModifier);
            CHECK(axis.marked().empty());
            CHECK(axis.selection() == nullptr);
            CHECK(changes == 0);
        }
        SUBCASE("a frame on a free area marks what it touches")
        {
            // from the free area behind Perc A up into Drums B
            const QPoint free(axis.xOfBar(10), axis.yOfRow(1));
            drag(axis, free, QPoint(axis.xOfBar(6), axis.yOfRow(0)));
            CHECK(axis.marked().size() == 3u);  // Drums A (to 8), Drums B (from 8), Perc A (to 8)
            // a frame that hits nothing removes the marks
            drag(axis, QPoint(axis.xOfBar(17), axis.yOfRow(1)), QPoint(axis.xOfBar(19), axis.yOfRow(1) + 6));
            CHECK(axis.marked().empty());
            // with Ctrl the frame is added to the marks
            click(drumsA);
            mouse(axis, QEvent::MouseButtonPress, free, Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
            mouse(axis, QEvent::MouseMove, QPoint(axis.xOfBar(7), axis.yOfRow(1)), Qt::NoButton, Qt::LeftButton,
                 Qt::ControlModifier);
            mouse(axis, QEvent::MouseButtonRelease, QPoint(axis.xOfBar(7), axis.yOfRow(1)), Qt::LeftButton,
                 Qt::NoButton, Qt::ControlModifier);
            CHECK(axis.marked() == std::vector<ClipPlace>{{0, 0}, {1, 4}});
            CHECK(changes == 0);
            // Ctrl+A marks all
            key(axis, Qt::Key_A, Qt::ControlModifier);
            CHECK(axis.marked().size() == 3u);
        }
        SUBCASE("a click on one of several marked clips leaves only that one marked")
        {
            axis.mark({{0, 0}, {1, 4}});
            mouse(axis, QEvent::MouseButtonPress, percA, Qt::LeftButton, Qt::LeftButton);
            CHECK(axis.marked().size() == 2u);  // still both on press: it could become a drag
            mouse(axis, QEvent::MouseButtonRelease, percA, Qt::LeftButton, Qt::NoButton);
            CHECK(axis.marked() == std::vector<ClipPlace>{{1, 4}});
        }
        SUBCASE("dragging moves all marked clips together — and stops where there is no room")
        {
            axis.mark({{0, 8}, {1, 4}});  // Drums B and Perc A
            // four bars to the right: B to 12 to 20, Perc A to 8 to 12
            drag(axis, drumsB, drumsB + QPoint(4 * perBar, 0));
            CHECK(changes == 1);
            CHECK(mostRecent == QStringLiteral("Move clips"));
            CHECK(clipIn(axis.loop(), 0, 1).startBar == 12);
            CHECK(clipIn(axis.loop(), 1, 0).startBar == 8);
            CHECK(clipIn(axis.loop(), 1, 0).effects.value<ClipHall>().on);
            CHECK(axis.marked() == std::vector<ClipPlace>{{0, 12}, {1, 8}});
            CHECK(isInOrder(axis.loop()));
            // back to the left across Drums A is not possible: the group stays at the
            // last position where there was room (B directly behind A)
            // (on its way the mouse passes four bars, there is room there; no longer at ten)
            // The loop has become longer, the axis shows more bars: the scale is new.
            const QPoint now = axis.clipRectangle(0, 1).center();
            const QPoint four(axis.xOfBar(12) - axis.xOfBar(8), 0);
            const QPoint ten(axis.xOfBar(12) - axis.xOfBar(2), 0);
            mouse(axis, QEvent::MouseButtonPress, now, Qt::LeftButton, Qt::LeftButton);
            mouse(axis, QEvent::MouseMove, now - four, Qt::NoButton, Qt::LeftButton);
            CHECK(clipIn(axis.loop(), 0, 1).startBar == 8);
            mouse(axis, QEvent::MouseMove, now - ten, Qt::NoButton, Qt::LeftButton);
            mouse(axis, QEvent::MouseButtonRelease, now - ten, Qt::LeftButton, Qt::NoButton);
            CHECK(clipIn(axis.loop(), 0, 1).startBar == 8);
            CHECK(clipIn(axis.loop(), 1, 0).startBar == 4);
            CHECK(isInOrder(axis.loop()));
            // Esc during the drag: everything as before, the marks too
            const Loop before = axis.loop();
            const QPoint again = axis.clipRectangle(0, 1).center();
            drag(axis, again, again + QPoint(axis.xOfBar(4) - axis.xOfBar(0), 0), false);
            CHECK(clipIn(axis.loop(), 0, 1).startBar == 12);  // already visible during the drag
            key(axis, Qt::Key_Escape);
            mouse(axis, QEvent::MouseButtonRelease, again, Qt::LeftButton, Qt::NoButton);
            CHECK(axis.loop() == before);
            CHECK(axis.marked() == std::vector<ClipPlace>{{0, 8}, {1, 4}});
        }
        SUBCASE("Ctrl+D copies all marked clips and Del deletes them")
        {
            axis.mark({{0, 0}, {1, 4}});
            key(axis, Qt::Key_D, Qt::ControlModifier);
            CHECK(mostRecent == QStringLiteral("Duplicate clips"));
            CHECK(axis.loop().channels[0].clips.size() == 3u);
            CHECK(axis.marked() == std::vector<ClipPlace>{{0, 16}, {1, 20}});  // the copies are marked
            key(axis, Qt::Key_Delete);
            CHECK(mostRecent == QStringLiteral("Delete clips"));
            CHECK(axis.loop() == loop);
            CHECK(axis.marked().empty());
            CHECK(changes == 2);
        }
        SUBCASE("an edge belongs to one clip: dragging it leaves only that clip marked")
        {
            axis.mark({{0, 0}, {1, 4}});
            const QRect r = axis.clipRectangle(1, 0);
            drag(axis, QPoint(r.right() - 2, r.center().y()), QPoint(r.right() - 2 + 4 * perBar, r.center().y()));
            CHECK(mostRecent == QStringLiteral("Resize clip"));
            CHECK(clipIn(axis.loop(), 1, 0).repeats == 2);
            CHECK(axis.marked() == std::vector<ClipPlace>{{1, 4}});
            CHECK(clipIn(axis.loop(), 0, 0) == clipIn(loop, 0, 0));
        }
        SUBCASE("the image: marked clips have a border and a clip with an effect has the marker fx")
        {
            axis.mark({{0, 8}, {1, 4}});
            const QImage image = axis.grab().toImage();
            CHECK_FALSE(image.isNull());
            axis.mark({});
            CHECK(axis.grab().toImage() != image);  // without marks it looks different
            if (const QString file = qEnvironmentVariable("LUMIVIZ_LOOP_MARKS_IMAGE"); !file.isEmpty())
                CHECK(image.save(file));
        }
    }

    TEST_CASE("Bar ruler: geometry in bars; selection; dragging and the actions of the right-click")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        BarRuler axis;  // not shown: no window
        axis.resize(900, 260);
        axis.setLoop(probe(), true);
        CHECK_FALSE(axis.grab().isNull());

        int changes = 0;
        QString mostRecent;
        QObject::connect(&axis, &BarRuler::edited, &axis, [&](const Loop& fresh, const QString& what) {
            ++changes;
            mostRecent = what;
            axis.showEdited(fresh);  // like the panel: the version comes back
        });

        SUBCASE("Geometry: 16 bars and some room behind; a clip lies on its bars")
        {
            CHECK(BarRuler::displayBars(probe()) == 20);
            CHECK(BarRuler::displayBars(Loop{}) == 16);
            CHECK(axis.showsWholeTime());
            CHECK(axis.xOfBar(0) == axis.headerWidth());
            CHECK(axis.xOfBar(20) == axis.width() - BarRuler::kBorder);
            CHECK(axis.barAt(axis.xOfBar(5) + 3) == 5);
            const QRect a = axis.clipRectangle(0, 0);
            CHECK(a.left() == axis.xOfBar(0));
            CHECK(a.right() + 1 == axis.xOfBar(8));
            CHECK(a.top() == axis.rowTop(0) + 3);
            CHECK(axis.clipRectangle(0, 9).isNull());
            CHECK(axis.channelAt(axis.yOfRow(1)) == 1);
            CHECK(axis.channelAt(axis.yOfRow(2)) == -1);  // the row for a new channel
            CHECK(axis.channelAt(10) == -1);                  // the ruler
            // SPT-5: below the ruler the tempo row (two channel rows high), below that the first channel
            CHECK(axis.headerRowHeight() == 2 * axis.channelHeight());
            CHECK(axis.rowTop(0) == BarRuler::kRulerHeight + axis.headerRowHeight());
            // linked copies carry one color, another base a different one
            CHECK(axis.baseColor(QStringLiteral("A"), true) != axis.baseColor(QStringLiteral("B"), true));
            CHECK(axis.baseColor(QStringLiteral("A"), true) != axis.baseColor(QStringLiteral("A"), false));
        }

        SUBCASE("a click selects the clip and one beside it clears the selection")
        {
            int selected = 0;
            QObject::connect(&axis, &BarRuler::selectionChanged, &axis, [&] { ++selected; });
            const QPoint inClip = axis.clipRectangle(1, 0).center();
            mouse(axis, QEvent::MouseButtonPress, inClip, Qt::LeftButton, Qt::LeftButton);
            mouse(axis, QEvent::MouseButtonRelease, inClip, Qt::LeftButton, Qt::NoButton);
            CHECK(axis.selectedChannel() == 1);
            CHECK(axis.selectedClip() == 0);
            REQUIRE(axis.selection() != nullptr);
            CHECK(axis.selection()->pattern == QStringLiteral("A"));
            CHECK(selected == 1);
            CHECK(changes == 0);  // a click changes nothing
            const QPoint beside(axis.xOfBar(12) + 4, axis.yOfRow(1));
            mouse(axis, QEvent::MouseButtonPress, beside, Qt::LeftButton, Qt::LeftButton);
            mouse(axis, QEvent::MouseButtonRelease, beside, Qt::LeftButton, Qt::NoButton);
            CHECK(axis.selection() == nullptr);
            CHECK(selected == 2);
        }

        SUBCASE("move: the clip follows the mouse in whole bars — also into the other channel")
        {
            const QPoint from = axis.clipRectangle(1, 0).center();
            drag(axis, from, from + QPoint(axis.xOfBar(8) - axis.xOfBar(4), 0));
            CHECK(changes == 1);
            CHECK(mostRecent == QStringLiteral("Move clip"));
            CHECK(clipIn(axis.loop(), 1, 0).startBar == 8);
            CHECK(axis.selectedChannel() == 1);

            // up into Drums, behind B (from bar 16)
            const QPoint now = axis.clipRectangle(1, 0).center();
            drag(axis, now, QPoint(now.x() + axis.xOfBar(8) - axis.xOfBar(0), axis.yOfRow(0)));
            CHECK(changes == 2);
            CHECK(axis.loop().channels[1].clips.empty());
            REQUIRE(axis.loop().channels[0].clips.size() == 3);
            CHECK(clipIn(axis.loop(), 0, 2).startBar == 16);
            CHECK(axis.selectedChannel() == 0);
            CHECK(axis.selectedClip() == 2);
            CHECK(isInOrder(axis.loop()));
        }

        SUBCASE("Edges: longer on the right in whole patterns; on the left the end stays; Esc cancels")
        {
            const QRect r = axis.clipRectangle(1, 0);
            drag(axis, QPoint(r.right() - 1, r.center().y()), QPoint(axis.xOfBar(16), r.center().y()));
            CHECK(changes == 1);
            CHECK(mostRecent == QStringLiteral("Resize clip"));
            CHECK(clipIn(axis.loop(), 1, 0).repeats == 3);
            CHECK(clipIn(axis.loop(), 1, 0).startBar == 4);

            const QRect longLength = axis.clipRectangle(1, 0);
            drag(axis, QPoint(longLength.left() + 1, longLength.center().y()), QPoint(axis.xOfBar(0), longLength.center().y()));
            CHECK(changes == 2);
            CHECK(clipIn(axis.loop(), 1, 0).startBar == 0);
            CHECK(clipIn(axis.loop(), 1, 0).repeats == 4);

            // Esc in the middle of the drag: it stays as it was, and nothing is reported
            const Loop previous = axis.loop();
            const QRect full = axis.clipRectangle(1, 0);
            drag(axis, QPoint(full.right() - 1, full.center().y()), QPoint(axis.xOfBar(8), full.center().y()),
                  false);
            CHECK(clipIn(axis.loop(), 1, 0).repeats == 2);  // already visible during the drag
            key(axis, Qt::Key_Escape);
            mouse(axis, QEvent::MouseButtonRelease, QPoint(axis.xOfBar(8), full.center().y()), Qt::LeftButton,
                 Qt::NoButton);
            CHECK(axis.loop() == previous);
            CHECK(changes == 2);
        }

        SUBCASE("new clip; copy; rename; delete — and the keys Del and Ctrl+D")
        {
            CHECK_FALSE(axis.newClip(1, 2));  // no room
            CHECK(changes == 0);
            CHECK(axis.newClip(1, 12));
            CHECK(mostRecent == QStringLiteral("New clip"));
            CHECK(axis.selectedChannel() == 1);
            CHECK(axis.selectedClip() == 1);
            REQUIRE(axis.selection() != nullptr);
            CHECK(axis.selection()->pattern == QStringLiteral("Pattern 1"));

            CHECK(axis.renameBase(QStringLiteral("Fill")));
            CHECK(axis.selection()->pattern == QStringLiteral("Fill"));
            CHECK_FALSE(axis.renameBase(QStringLiteral("A")));  // taken

            CHECK(axis.duplicateSelection());
            CHECK(mostRecent == QStringLiteral("Duplicate clip"));
            CHECK(axis.selectedClip() == 2);
            CHECK(clipIn(axis.loop(), 1, 2).startBar == 16);
            CHECK(baseUsers(axis.loop(), QStringLiteral("Fill")) == 2);

            key(axis, Qt::Key_D, Qt::ControlModifier);
            CHECK(baseUsers(axis.loop(), QStringLiteral("Fill")) == 3);
            key(axis, Qt::Key_Delete);
            CHECK(mostRecent == QStringLiteral("Delete clip"));
            CHECK(baseUsers(axis.loop(), QStringLiteral("Fill")) == 2);
            CHECK(axis.selection() == nullptr);
            CHECK_FALSE(axis.deleteSelection());  // nothing clicked
            CHECK(isInOrder(axis.loop()));
            CHECK_FALSE(axis.grab().isNull());
        }

        SUBCASE("Channels: create; rename; toggle; delete — the selection follows its channel")
        {
            axis.select(1, 0);
            axis.addChannel();
            CHECK(mostRecent == QStringLiteral("Add channel"));
            REQUIRE(axis.loop().channels.size() == 3);
            CHECK(axis.channelAt(axis.yOfRow(2)) == 2);
            axis.renameChannel(2, QStringLiteral("Bass"));
            CHECK(axis.loop().channels[2].name == QStringLiteral("Bass"));
            const int previous = changes;
            axis.renameChannel(2, QStringLiteral("Bass"));  // the same name: no step for undo
            axis.setChannelOn(2, true);                       // schon an
            CHECK(changes == previous);
            axis.setChannelOn(0, false);
            CHECK(mostRecent == QStringLiteral("Channel off"));
            CHECK_FALSE(axis.loop().channels[0].on);
            axis.removeChannel(0);
            CHECK(mostRecent == QStringLiteral("Delete channel"));
            REQUIRE(axis.loop().channels.size() == 2);
            CHECK(axis.selectedChannel() == 0);  // Perc is now the first row
            CHECK(axis.selectedClip() == 0);
            axis.removeChannel(0);
            CHECK(axis.selection() == nullptr);
            CHECK(axis.loop().pattern.empty());
            CHECK_FALSE(axis.grab().isNull());
        }

        SUBCASE("the playhead: steps become ticks and the zoom of the base applies here too")
        {
            axis.setPlaying(true);
            axis.setPositionSteps(24.0);  // 16 steps per bar: one and a half bars
            CHECK(axis.position() == BarRuler::kTicksPerBar * 3 / 2);
            axis.zoomTime(4.0, axis.xOfBar(4));
            CHECK_FALSE(axis.showsWholeTime());
            CHECK(axis.rollXMax() > 0);
            axis.zoomTime(1e9, axis.xOfBar(4));
            CHECK(axis.unitsPerPixel() == doctest::Approx(BarRuler::kFinestTicksPerPixel));
            CHECK(axis.xOfBar(5) - axis.xOfBar(4) == 240);
            CHECK_FALSE(axis.grab().isNull());
            axis.resetZoom();
            CHECK(axis.showsWholeTime());
        }

        SUBCASE("without a loop: the hint and nothing can be created")
        {
            axis.setLoop({}, false);
            CHECK_FALSE(axis.grab().isNull());
            CHECK_FALSE(axis.newClip(0, 0));
            axis.addChannel();
            CHECK(changes == 0);
        }
    }

    TEST_CASE("Loop panel: New; edit with Undo; the asterisk; Save and load again")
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
        auto* file = panel.findChild<QLabel*>(QStringLiteral("loopFile"));
        auto* clipRow = panel.findChild<QLabel*>(QStringLiteral("loopClip"));
        auto* saving = panel.findChild<QPushButton*>(QStringLiteral("loopSave"));
        auto* saveAs = panel.findChild<QPushButton*>(QStringLiteral("loopSaveAs"));
        auto* bpm = panel.findChild<QDoubleSpinBox*>(QStringLiteral("loopBpm"));
        BarRuler* axis = panel.barRuler();
        REQUIRE(file != nullptr);
        REQUIRE(clipRow != nullptr);
        REQUIRE(saving != nullptr);
        REQUIRE(saveAs != nullptr);
        REQUIRE(bpm != nullptr);
        REQUIRE(axis != nullptr);

        // without a loop
        CHECK_FALSE(panel.loaded());
        CHECK_FALSE(saving->isEnabled());
        CHECK_FALSE(saveAs->isEnabled());
        CHECK_FALSE(bpm->isEnabled());
        // the file icon of the loops before the name (S120): only once there is a loop
        auto* fileIcon = panel.findChild<QLabel*>(QStringLiteral("loopFileIcon"));
        REQUIRE(fileIcon != nullptr);
        CHECK_FALSE(fileIcon->pixmap().isNull());
        CHECK(fileIcon->isHidden());

        // New: an empty loop with one channel, still without a file
        panel.fresh();
        CHECK(panel.loaded());
        CHECK_FALSE(fileIcon->isHidden());
        CHECK(file->text() == QStringLiteral("untitled"));
        CHECK_FALSE(panel.unsaved());
        CHECK(saving->isEnabled());  // never saved yet
        REQUIRE(panel.loop().channels.size() == 1);
        CHECK(panel.loop().channels[0].name == QStringLiteral("Channel 1"));
        CHECK(bpm->value() == doctest::Approx(120.0));

        // a clip through the axis: the panel executes it through the CommandBus
        REQUIRE(axis->newClip(0, 0));
        CHECK(panel.loop().channels[0].clips.size() == 1);
        CHECK(panel.loopPlayer().loop() == panel.loop());  // what would be played is the new version
        CHECK(file->text() == QStringLiteral("untitled *"));
        CHECK(bus->undoDescription() == "New clip");
        CHECK(clipRow->text().startsWith(QStringLiteral("Clip: Pattern 1 · bars 1 to 4 · 1 × 4 bars")));
        CHECK(clipRow->text().endsWith(QStringLiteral("used by 1 clips")));

        REQUIRE(axis->duplicateSelection());
        CHECK(panel.loop().channels[0].clips.size() == 2);
        CHECK(clipRow->text().contains(QStringLiteral("bars 5 to 8")));
        CHECK(clipRow->text().endsWith(QStringLiteral("used by 2 clips")));

        // Undo and redo
        REQUIRE(bus->undo());
        CHECK(panel.loop().channels[0].clips.size() == 1);
        CHECK(axis->loop() == panel.loop());
        REQUIRE(bus->undo());
        CHECK(panel.loop().channels[0].clips.empty());
        CHECK(panel.loop().pattern.empty());
        CHECK(file->text() == QStringLiteral("untitled"));  // again as after New: no asterisk
        REQUIRE(bus->redo());
        REQUIRE(bus->redo());
        CHECK(panel.loop().channels[0].clips.size() == 2);

        // the tempo
        bpm->setValue(140.0);
        CHECK(panel.loop().bpm == doctest::Approx(140.0));
        CHECK(bus->undoDescription() == "Change tempo");
        REQUIRE(bus->undo());
        CHECK(panel.loop().bpm == doctest::Approx(120.0));
        CHECK(bpm->value() == doctest::Approx(120.0));
        REQUIRE(bus->redo());

        // Save: the file now belongs to the panel, the asterisk goes
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString filePath = folder.filePath(QStringLiteral("probe.lvloop"));
        REQUIRE(panel.save(filePath));
        CHECK(panel.file() == filePath);
        CHECK(file->text() == QStringLiteral("probe.lvloop"));
        CHECK_FALSE(saving->isEnabled());
        CHECK(saveAs->isEnabled());
        const Loop saved = panel.loop();

        axis->addChannel();
        CHECK(file->text() == QStringLiteral("probe.lvloop *"));
        CHECK(saving->isEnabled());
        REQUIRE(bus->undo());
        CHECK(file->text() == QStringLiteral("probe.lvloop"));  // back at the state of the file

        // loading: the same version, and an old step for undo no longer applies
        const std::size_t steps = bus->undoCount();
        REQUIRE(panel.load(filePath));
        CHECK(panel.loop() == saved);
        CHECK(axis->loop() == saved);
        CHECK_FALSE(panel.unsaved());
        if (steps > 0)
        {
            (void)bus->undo();  // a step from the load before that: it does nothing
            CHECK(panel.loop() == saved);
        }

        // --- the tags: the same scheme as for a song (S109), through undo and in the file
        CHECK_FALSE(asJson(panel.loop()).contains(QStringLiteral("tags")));  // without tags no block
        LoopTags tags;
        tags.title = QStringLiteral("Mein Beat");
        tags.artist = QStringLiteral("Ich");
        tags.album = QStringLiteral("Erste Loops");
        tags.year = QStringLiteral("2026");
        tags.genre = QStringLiteral("Drums");
        tags.trackNumber = QStringLiteral("3");
        tags.text = QStringLiteral("[00:01.00]la la");
        panel.setTags(tags);
        CHECK(panel.loop().tags == tags);
        CHECK(bus->undoDescription() == "Edit tags");
        CHECK(panel.unsaved());
        REQUIRE(bus->undo());
        CHECK(panel.loop().tags == LoopTags{});
        REQUIRE(bus->redo());
        REQUIRE(panel.save(filePath));
        Loop withTags;
        REQUIRE(loadLoop(filePath, withTags));
        CHECK(withTags.tags == tags);
        CHECK(withTags == panel.loop());
        const Loop savedWithTags = panel.loop();

        // --- the others see what the panel has open (L7 a): the unsaved version too
        Loop open;
        REQUIRE(getOpenLoop(filePath, open));
        CHECK(open == panel.loop());
        const std::uint64_t version = openVersion();
        axis->addChannel();
        CHECK(openVersion() != version);
        REQUIRE(getOpenLoop(filePath, open));
        CHECK(open == panel.loop());
        CHECK_FALSE(open == savedWithTags);
        CHECK_FALSE(getOpenLoop(folder.filePath(QStringLiteral("anderer.lvloop")), open));
        REQUIRE(bus->undo());

        // a new panel: the most recently saved loop is there again
        LoopPanel again(services);
        CHECK(again.file() == filePath);
        CHECK(again.loop() == savedWithTags);
        // a loop without a file cannot lie anywhere as a clip: it is not "open"
        again.fresh();
        CHECK_FALSE(getOpenLoop(filePath, open));
        REQUIRE(again.load(filePath));
        CHECK(getOpenLoop(filePath, open));

        // `LUMIVIZ_LOOP_PANEL_IMAGE=<datei.png>` stores an image of the panel with the probe loop
        if (const QString image = qEnvironmentVariable("LUMIVIZ_LOOP_PANEL_IMAGE"); !image.isEmpty())
        {
            Loop shown = probe();
            (void)addChannel(shown);
            (void)setChannelOn(shown, 2, false);
            shown.channels[2].clips = {{QStringLiteral("A"), 0, 1}};
            again.setLoop(shown);
            again.barRuler()->select(0, 0);
            again.resize(900, 300);
            CHECK(again.grab().save(image));
        }
    }

    TEST_CASE("Loop panel: the confirmation for unsaved changes before New and Load and before quitting the app")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        ServiceContainer services;
        const QString title = QStringLiteral("Quit LumiViz");

        // --- the store: without a panel nobody asks; whoever leaves takes only their own prompt along
        CHECK(mayQuit(title));
        {
            const int single = 0;
            const int other = 0;
            QString seen;
            registerQuitPrompt(&single, [&seen](const QString& t) {
                seen = t;
                return false;
            });
            CHECK_FALSE(mayQuit(title));
            CHECK(seen == title);
            forgetQuitPrompt(&other);
            CHECK_FALSE(mayQuit(title));
            forgetQuitPrompt(&single);
            CHECK(mayQuit(title));
        }

        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString filePath = folder.filePath(QStringLiteral("beat.lvloop"));
        REQUIRE(saveLoop(probe(), filePath));
        {
            LoopPanel panel(services);  // not shown: no window, the answer comes from the test
            REQUIRE(panel.load(filePath));
            const Loop loaded = panel.loop();
            int asked = 0;
            const auto response = [&asked](Confirmation r) {
                return [&asked, r] {
                    ++asked;
                    return r;
                };
            };

            // nothing changed: no prompt — not through the store either, the way the main window asks
            CHECK(panel.mayReplace(title, response(Confirmation::Stay)));
            CHECK(asked == 0);
            CHECK(mayQuit(title));

            panel.barRuler()->addChannel();
            REQUIRE(panel.unsaved());

            // Cancel: stay, nothing happens
            CHECK_FALSE(panel.mayReplace(title, response(Confirmation::Stay)));
            CHECK(asked == 1);
            CHECK(panel.unsaved());

            // Discard: it may continue, the file stays as it was
            CHECK(panel.mayReplace(title, response(Confirmation::Discard)));
            CHECK(asked == 2);
            Loop inFile;
            REQUIRE(loadLoop(filePath, inFile));
            CHECK(inFile == loaded);

            // Save: into its own file, without a dialog — after that there is nothing unsaved
            CHECK(panel.mayReplace(title, response(Confirmation::Save)));
            CHECK(asked == 3);
            CHECK_FALSE(panel.unsaved());
            REQUIRE(loadLoop(filePath, inFile));
            CHECK(inFile == panel.loop());
            CHECK(inFile.channels.size() == loaded.channels.size() + 1);
            CHECK(mayQuit(title));
        }
        CHECK(mayQuit(title));  // the panel is gone
    }

    TEST_CASE("Loop panel: a loop from the Audio Browser (LoadLoopEvent) is loaded")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        ServiceContainer services;
        services.registerSingleton<IEventBus>([](ServiceContainer&) { return std::make_unique<EventBus>(); });
        IEventBus* bus = services.tryResolve<IEventBus>();
        REQUIRE(bus != nullptr);

        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString filePath = folder.filePath(QStringLiteral("beat.lvloop"));
        REQUIRE(saveLoop(probe(), filePath));
        const QString foreign = folder.filePath(QStringLiteral("fremd.lvloop"));
        {
            QFile f(foreign);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write("{ \"format\": \"etwas anderes\" }");
        }

        LoopPanel panel(services);  // not shown and never visible: the subscription exists all the same
        auto* report = panel.findChild<QLabel*>(QStringLiteral("loopReport"));
        REQUIRE(report != nullptr);
        CHECK_FALSE(panel.loaded());

        bus->publish(LoadLoopEvent{filePath.toStdString()});
        CHECK(panel.loaded());
        // Publish (S125): the button in the file row; ▶ from Import package reaches the panel (without an engine: silent)
        auto* publish = panel.findChild<QPushButton*>(QStringLiteral("loopPublish"));
        REQUIRE(publish != nullptr);
        CHECK(publish->text() == QStringLiteral("Publish..."));
        bus->publish(PreviewSoundFileEvent(false, filePath.toStdString()));
        bus->publish(PreviewSoundFileEvent(true, filePath.toStdString()));
        CHECK(panel.file() == filePath);
        REQUIRE(panel.loop().channels.size() == 2);
        CHECK(panel.loop().channels[0].name == QStringLiteral("Drums"));
        CHECK(panel.barRuler()->loop() == panel.loop());
        CHECK_FALSE(panel.unsaved());

        // a file that is not a loop: what was loaded stays, and the report says so
        bus->publish(LoadLoopEvent{foreign.toStdString()});
        CHECK(panel.file() == filePath);
        CHECK(report->text().contains(QStringLiteral("Not a loop file")));
        CHECK_FALSE(panel.openFile(foreign));
        CHECK(panel.openFile(filePath));
        CHECK(report->text().isEmpty());
    }
    // Stage 27e-2 (S139, decision Patrik LL12 a): the fader in the header of each channel —
    // through the panel and the axis, as in the program (memory "Test-Eingaben wie im Programm")
    TEST_CASE("Loop fader 27e-2: in the header of the channels — field; drag; wheel; Ctrl+click; double-click; Undo; hint")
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
        LoopPanel panel(services);  // not shown
        panel.resize(900, 300);
        auto* clipRow = panel.findChild<QLabel*>(QStringLiteral("loopClip"));
        REQUIRE(clipRow != nullptr);
        Loop loop = probe();
        loop.channels[1].gainDb = 4.0;
        panel.fresh();  // as in the program: first New (or Load), then the axis is ready
        panel.setLoop(loop);
        BarRuler& axis = *panel.barRuler();
        axis.resize(900, 220);
        const auto gain = [&axis](int k) { return axis.loop().channels[static_cast<std::size_t>(k)].gainDb; };

        // --- the header is wider, the field is on the right inside it
        CHECK(axis.headerWidth() == BarRuler::kLoopHeaderWidth);
        CHECK(axis.xOfBar(0) == axis.headerWidth());
        const QRect field0 = axis.faderField(0);
        REQUIRE_FALSE(field0.isEmpty());
        CHECK(field0.right() < axis.headerWidth());
        CHECK(field0.left() > 60);  // the name keeps its room
        CHECK(axis.faderField(9).isEmpty());
        CHECK(BarRuler::faderText(0.0) == QStringLiteral("0.0 dB"));
        CHECK(BarRuler::faderText(4.0) == QStringLiteral("+4.0 dB"));
        CHECK(BarRuler::faderText(-6.5) == QStringLiteral("−6.5 dB"));
        CHECK(BarRuler::faderText(kChannelGainMinDb) == QStringLiteral("−∞ dB"));
        CHECK(BarRuler::faderText(-0.04) == QStringLiteral("0.0 dB"));

        // --- over the field: the hint in the row, gone again beside it
        mouse(axis, QEvent::MouseMove, field0.center(), Qt::NoButton, Qt::NoButton);
        CHECK(clipRow->text() == BarRuler::faderHint());
        CHECK(axis.cursor().shape() == Qt::SizeVerCursor);
        mouse(axis, QEvent::MouseMove, QPoint(20, field0.center().y()), Qt::NoButton, Qt::NoButton);
        CHECK(clipRow->text() != BarRuler::faderHint());

        // --- dragging: 20 pixels up = +2.0 dB, one undo step; the name is not dragged in the process
        const QPoint center = field0.center();
        mouse(axis, QEvent::MouseButtonPress, center, Qt::LeftButton, Qt::LeftButton);
        mouse(axis, QEvent::MouseMove, center - QPoint(0, 10), Qt::NoButton, Qt::LeftButton);
        CHECK(axis.draggedFader() == 0);
        CHECK(axis.draggedChannel() == -1);
        mouse(axis, QEvent::MouseMove, center - QPoint(0, 20), Qt::NoButton, Qt::LeftButton);
        CHECK(clipRow->text() == QStringLiteral("Channel gain: +2.0 dB"));
        CHECK(gain(0) == doctest::Approx(2.0));
        CHECK(panel.loop().channels[0].gainDb == 0.0);  // only on release
        mouse(axis, QEvent::MouseButtonRelease, center - QPoint(0, 20), Qt::LeftButton, Qt::NoButton);
        CHECK(panel.loop().channels[0].gainDb == doctest::Approx(2.0));
        CHECK(bus->undoDescription() == "Channel gain");
        // fine with Shift: 10 pixels = 0.2 dB, in steps of 0.1
        mouse(axis, QEvent::MouseButtonPress, center, Qt::LeftButton, Qt::LeftButton);
        mouse(axis, QEvent::MouseMove, center - QPoint(0, 10), Qt::NoButton, Qt::LeftButton, Qt::ShiftModifier);
        mouse(axis, QEvent::MouseButtonRelease, center - QPoint(0, 10), Qt::LeftButton, Qt::NoButton, Qt::ShiftModifier);
        CHECK(panel.loop().channels[0].gainDb == doctest::Approx(2.2));
        // far down: silent at the lower limit
        mouse(axis, QEvent::MouseButtonPress, center, Qt::LeftButton, Qt::LeftButton);
        mouse(axis, QEvent::MouseMove, center + QPoint(0, 2000), Qt::NoButton, Qt::LeftButton);
        mouse(axis, QEvent::MouseButtonRelease, center + QPoint(0, 2000), Qt::LeftButton, Qt::NoButton);
        CHECK(panel.loop().channels[0].gainDb == kChannelGainMinDb);
        // Undo takes the drags back one by one
        REQUIRE(bus->undo());
        CHECK(panel.loop().channels[0].gainDb == doctest::Approx(2.2));
        REQUIRE(bus->undo());
        REQUIRE(bus->undo());
        CHECK(panel.loop().channels[0].gainDb == 0.0);

        // --- the wheel: 0.5 dB per notch, with Shift 0.1 dB; it does not scroll there
        const auto wheel = [&axis](QPoint place, int degree, Qt::KeyboardModifiers add = Qt::NoModifier) {
            QWheelEvent event(QPointF(place), QPointF(axis.mapToGlobal(place)), QPoint(), QPoint(0, degree), Qt::NoButton,
                                 add, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(&axis, &event);
        };
        const QRect field1 = axis.faderField(1);
        wheel(field1.center(), 240);
        CHECK(panel.loop().channels[1].gainDb == doctest::Approx(5.0));
        wheel(field1.center(), -120, Qt::ShiftModifier);
        CHECK(panel.loop().channels[1].gainDb == doctest::Approx(4.9));
        wheel(field1.center(), 60);  // half a notch: nothing yet
        CHECK(panel.loop().channels[1].gainDb == doctest::Approx(4.9));
        wheel(field1.center(), 60);
        CHECK(panel.loop().channels[1].gainDb == doctest::Approx(5.5));  // 4.9 + 0.5 = 5.4, rounded to the half dB
        // Ctrl+click: 0 dB
        mouse(axis, QEvent::MouseButtonPress, field1.center(), Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
        mouse(axis, QEvent::MouseButtonRelease, field1.center(), Qt::LeftButton, Qt::NoButton, Qt::ControlModifier);
        CHECK(panel.loop().channels[1].gainDb == 0.0);
        // the upper limit
        axis.setChannelGain(1, 99.0);
        CHECK(panel.loop().channels[1].gainDb == kChannelGainMaxDb);

        // --- double click: typing, also with a comma, a minus sign and -inf
        QString prompt;
        QString response = QStringLiteral("−6,5 dB");
        lumi::ui::setDialogObserverForTests([&](QDialog& d) {
            auto* field = d.findChild<QLineEdit*>();
            REQUIRE(field != nullptr);
            prompt = d.windowTitle();
            field->setText(response);
            return static_cast<int>(QDialog::Accepted);
        });
        const auto doubleClick = [&axis](QPoint place) {
            mouse(axis, QEvent::MouseButtonPress, place, Qt::LeftButton, Qt::LeftButton);
            mouse(axis, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton);
            mouse(axis, QEvent::MouseButtonDblClick, place, Qt::LeftButton, Qt::LeftButton);
            mouse(axis, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton);
        };
        doubleClick(field0.center());
        CHECK(prompt == QStringLiteral("Channel gain"));
        CHECK(panel.loop().channels[0].gainDb == doctest::Approx(-6.5));
        response = QStringLiteral("-inf");
        doubleClick(field0.center());
        CHECK(panel.loop().channels[0].gainDb == kChannelGainMinDb);
        response = QStringLiteral("abc");  // not a number: nothing
        doubleClick(field0.center());
        CHECK(panel.loop().channels[0].gainDb == kChannelGainMinDb);
        lumi::ui::setDialogObserverForTests({});

        // --- the switch Limiter (27e-3, LL7 a): belongs to the loop, on by default, one undo step
        auto* limiter = panel.findChild<QCheckBox*>(QStringLiteral("loopLimiter"));
        REQUIRE(limiter != nullptr);
        CHECK(limiter->isChecked());
        limiter->click();
        CHECK_FALSE(panel.loop().limiter);
        CHECK(bus->undoDescription() == "Turn off limiter");
        REQUIRE(bus->undo());
        CHECK(panel.loop().limiter);
        CHECK(limiter->isChecked());
        Loop withoutLimiter = panel.loop();
        withoutLimiter.limiter = false;
        panel.setLoop(withoutLimiter);
        CHECK_FALSE(limiter->isChecked());

        // --- `LUMIVIZ_LOOP_FADER_IMAGE=<datei.png>` stores an image of the panel with faders
        if (const QString image = qEnvironmentVariable("LUMIVIZ_LOOP_FADER_IMAGE"); !image.isEmpty())
        {
            Loop shown = probe();
            (void)addChannel(shown);
            (void)setChannelOn(shown, 2, false);
            shown.channels[2].clips = {{QStringLiteral("A"), 0, 1}};
            shown.channels[0].gainDb = 4.0;
            shown.channels[1].gainDb = -6.5;
            shown.channels[2].gainDb = kChannelGainMinDb;
            panel.setLoop(shown);
            panel.barRuler()->select(0, 0);
            mouse(*panel.barRuler(), QEvent::MouseMove, panel.barRuler()->faderField(1).center(), Qt::NoButton,
                 Qt::NoButton);
            CHECK(panel.grab().save(image));
        }
    }
}
