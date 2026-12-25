/**
 ****************************************************************************************
 * @file   test_LoopFollowPlayhead.cpp
 * @brief  Loop, S127: the marker follows — position in the arrangement → position in the
 *         pattern, and the rule of the follow scrolling (decisions by Patrik W1 a, W3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without a Qt application, without audio. What panel and composer make of it is checked by
 * the cases "S127 W…" in `test_LoopLoopPlayer.cpp`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/widgets/Axis.hpp"
#include "loop/Loop.hpp"

using namespace lumi::loop;

namespace
{

/// Two patterns: A (2 bars), B (1 bar); 4 beats of 4 steps, 120 BPM.
/// K1: A from bar 0 twice (bars 0–3), B from bar 6; K2: B from bar 1;
/// K3 (off): A from bar 4.
Loop arrangement()
{
    Loop loop;
    Pattern a;
    a.name = QStringLiteral("A");
    a.bars = 2;
    Pattern b;
    b.name = QStringLiteral("B");
    b.bars = 1;
    loop.pattern = {a, b};
    loop.channels = {{QStringLiteral("K1"), true, {{QStringLiteral("A"), 0, 2}, {QStringLiteral("B"), 6, 1}}},
                    {QStringLiteral("K2"), true, {{QStringLiteral("B"), 1, 1}}},
                    {QStringLiteral("K3"), false, {{QStringLiteral("A"), 4, 1}}}};
    return loop;
}

}  // namespace

TEST_SUITE("LoopFollowPlayhead")
{
    TEST_CASE("S127 W1 Loop: the position of the arrangement as a position in the pattern")
    {
        const Loop loop = arrangement();
        REQUIRE(loop.stepsPerBar() == 16);
        // A plays twice: bars 0 to 3; the position in the pattern runs from the front twice
        CHECK(loop.positionInPattern(0.0, QStringLiteral("A")) == doctest::Approx(0.0));
        CHECK(loop.positionInPattern(20.5, QStringLiteral("A")) == doctest::Approx(20.5));
        CHECK(loop.positionInPattern(32.0 + 5.25, QStringLiteral("A")) == doctest::Approx(5.25));  // second repeat
        // B lies in K2 from bar 1 and in K1 from bar 6
        CHECK(loop.positionInPattern(16.0 + 7.0, QStringLiteral("B")) == doctest::Approx(7.0));
        CHECK(loop.positionInPattern(96.0 + 2.0, QStringLiteral("B")) == doctest::Approx(2.0));
        CHECK(loop.positionInPattern(40.0, QStringLiteral("B")) == -1.0);  // Bar 2: B does not play there
        // A in a channel that is switched off: shown if no other one lies there
        CHECK(loop.positionInPattern(64.0 + 3.0, QStringLiteral("A")) == doctest::Approx(3.0));
        // past the end, before the start, a pattern that does not exist
        CHECK(loop.positionInPattern(200.0, QStringLiteral("A")) == -1.0);
        CHECK(loop.positionInPattern(-1.0, QStringLiteral("A")) == -1.0);
        CHECK(loop.positionInPattern(0.0, QStringLiteral("C")) == -1.0);

        // a channel that is switched on takes priority over one that is switched off
        Loop both = loop;
        both.channels[2].clips[0].startBar = 0;  // A also in the switched-off K3 from bar 0, once
        both.channels[0].clips[0].startBar = 1;  // A in K1 now from bar 1
        both.sanitize();
        CHECK(both.positionInPattern(16.0 + 4.0, QStringLiteral("A")) == doctest::Approx(4.0));  // K1, not K3 (20 there)

        // S130, W8-2 a: the same pattern in two switched-on channels at the same time — both positions,
        // the one started last first (as in the sichttest: Drums Grund from bar 0, Percussion Grund from bar 1)
        Loop doubled = loop;
        doubled.channels.push_back({QStringLiteral("K4"), true, {{QStringLiteral("A"), 1, 1}}});  // A in K4 from bar 1
        doubled.sanitize();
        const std::vector<double> two = doubled.positionsInPattern(16.0 + 5.0, QStringLiteral("A"));
        REQUIRE(two.size() == 2);
        CHECK(two[0] == doctest::Approx(5.0));         // K4, just started: bar 0 in the pattern
        CHECK(two[1] == doctest::Approx(16.0 + 5.0));  // K1, since bar 0: bar 1 in the pattern
        CHECK(doubled.positionInPattern(16.0 + 5.0, QStringLiteral("A")) == doctest::Approx(5.0));
        // before the onset in K4 only K1
        CHECK(doubled.positionsInPattern(5.0, QStringLiteral("A")) == std::vector<double>{5.0});
        // same start: the upper channel in front — K1 plays A twice, K4 once: in bar 2
        // K1 is at the start of the pattern again, K4 is over
        Loop same = loop;
        same.channels.push_back({QStringLiteral("K4"), true, {{QStringLiteral("A"), 0, 1}}});
        same.sanitize();
        CHECK(same.positionsInPattern(3.0, QStringLiteral("A")) == std::vector<double>{3.0, 3.0});
        CHECK(same.positionsInPattern(32.0 + 1.0, QStringLiteral("A")) == std::vector<double>{1.0});
        // a switched-off channel comes only if no switched-on one lies there — and then only one
        CHECK(both.positionsInPattern(16.0 + 4.0, QStringLiteral("A")) == std::vector<double>{4.0});
        CHECK(loop.positionsInPattern(64.0 + 3.0, QStringLiteral("A")) == std::vector<double>{3.0});
        CHECK(loop.positionsInPattern(40.0, QStringLiteral("B")).empty());

        // Milliseconds as steps: one pass is 7 bars, 14 s at 120 BPM
        CHECK(loop.passSteps() == 112);
        CHECK(loop.passMs() == doctest::Approx(14000.0));
        CHECK(loop.stepsFromMs(7000.0) == doctest::Approx(56.0));
        CHECK(loop.stepsFromMs(125.0) == doctest::Approx(1.0));
        Loop silent;
        silent.bpm = 0.0;
        CHECK(silent.stepsFromMs(500.0) == 0.0);
    }

    TEST_CASE("S127 W3 Axis: the rule of scrolling along for every scrolling view")
    {
        using lumi::ui::Axis;
        // continuous: the marker in the center (clamping is done by the caller)
        CHECK(Axis::scrollForMarker(Axis::FollowPlayhead::Continuous, 500, 200, 0) == 400);
        CHECK(Axis::scrollForMarker(Axis::FollowPlayhead::Continuous, 50, 200, 0) == -50);
        // page by page: only when the marker leaves the excerpt, then it is at the left
        CHECK(Axis::scrollForMarker(Axis::FollowPlayhead::PageWise, 150, 200, 0) == 0);
        CHECK(Axis::scrollForMarker(Axis::FollowPlayhead::PageWise, 200, 200, 0) == 200);
        CHECK(Axis::scrollForMarker(Axis::FollowPlayhead::PageWise, 50, 200, 100) == 50);
        // off: stay
        CHECK(Axis::scrollForMarker(Axis::FollowPlayhead::Off, 900, 200, 30) == 30);
    }
}
