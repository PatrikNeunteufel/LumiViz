/**
 ****************************************************************************************
 * @file   test_ComposerEditing.cpp
 * @brief  Composer, stage C3a: move clips, drag them by the edges, delete them
 *         (docs/ui/Composer_Konzept.md §6)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Pure model, no window. Per kind of collision (stop, shorten,
 * push) the moving and both edges; after every step the
 * clips of a channel are sorted and do not overlap.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
 ****************************************************************************************
 */

#include <doctest.h>

#include "composer/Editing.hpp"
#include "composer/Composition.hpp"

#include <QJsonArray>
#include <QJsonObject>

#include <utility>
#include <vector>

using namespace lumi::composer;

namespace
{

VisualClip clip(const char* name, std::int64_t start, std::int64_t end)
{
    VisualClip c;
    c.file = QString::fromLatin1(name);
    c.startMs = start;
    c.endMs = end;
    return c;
}

/// One channel: A 0–10 s, B 20–30 s, C 30–45 s (B and C adjoin).
Composition probe()
{
    Channel k;
    k.name = QStringLiteral("CH1");
    k.clips = {clip("A", 0, 10000), clip("B", 20000, 30000), clip("C", 30000, 45000)};
    Composition composition;
    composition.channels = {k};
    return composition;
}

const std::vector<VisualClip>& clips(const Composition& k)
{
    return k.channels[0].clips;
}

/// Name, start, end per clip — as text, so that a failure is readable.
QString image(const Composition& k)
{
    QStringList parts;
    for (const VisualClip& c : clips(k))
        parts << QStringLiteral("%1[%2,%3)").arg(c.file).arg(c.startMs).arg(c.endMs);
    return parts.join(QLatin1Char(' '));
}

bool ordered(const Composition& k)
{
    std::int64_t free = 0;
    for (const VisualClip& c : clips(k))
    {
        if (c.startMs < free || c.endMs <= c.startMs) return false;
        free = c.endMs;
    }
    return true;
}

}  // namespace

TEST_SUITE("ComposerEditing")
{
    TEST_CASE("C3a hold: the clip lands in the next gap and edges go only up to the neighbor")
    {
        Composition k = probe();
        CHECK(moveClip(k, 0, 0, 5000) == 0);  // free position
        CHECK(image(k) == QStringLiteral("A[5000,15000) B[20000,30000) C[30000,45000)"));

        CHECK(moveClip(k, 0, 0, 15000) == 0);  // would hit B: flush in front of it
        CHECK(image(k) == QStringLiteral("A[10000,20000) B[20000,30000) C[30000,45000)"));

        CHECK(moveClip(k, 0, 0, 40000) == 2);  // past the neighbors: behind C
        CHECK(image(k) == QStringLiteral("B[20000,30000) C[30000,45000) A[45000,55000)"));

        CHECK(moveClip(k, 0, 2, -700) == 0);  // not before the beginning
        CHECK(image(k) == QStringLiteral("A[0,10000) B[20000,30000) C[30000,45000)"));

        // there is no gap between B and C: C moved to 22 s goes into the gap in front
        CHECK(moveClip(k, 0, 2, 22000) == 2);
        CHECK(image(k) == QStringLiteral("A[0,10000) B[20000,30000) C[30000,45000)"));
        k = probe();
        k.channels[0].clips[1] = clip("B", 26000, 30000);  // gap 10–26 s, C is 15 s long
        CHECK(moveClip(k, 0, 2, 12000) == 1);
        CHECK(image(k) == QStringLiteral("A[0,10000) C[11000,26000) B[26000,30000)"));
        CHECK(ordered(k));

        // edges
        k = probe();
        CHECK(dragEdge(k, 0, 0, false, 25000) == 0);  // right edge of A: up to B
        CHECK(image(k) == QStringLiteral("A[0,20000) B[20000,30000) C[30000,45000)"));
        CHECK(dragEdge(k, 0, 0, false, 50) == 0);  // not shorter than the minimum size
        CHECK(clips(k)[0].endMs == kMinClipMs);
        k = probe();
        CHECK(dragEdge(k, 0, 1, true, 5000) == 1);  // left edge of B: up to A
        CHECK(image(k) == QStringLiteral("A[0,10000) B[10000,30000) C[30000,45000)"));
        CHECK(dragEdge(k, 0, 1, true, 99999) == 1);
        CHECK(clips(k)[1].startMs == 30000 - kMinClipMs);
        CHECK(dragEdge(k, 0, 2, false, 90000) == 2);  // the last clip grows freely
        CHECK(clips(k)[2].endMs == 90000);
        CHECK(dragEdge(k, 0, 0, true, -5) == 0);
        CHECK(clips(k)[0].startMs == 0);
        CHECK(ordered(k));
    }

    TEST_CASE("C3a shorten: the dragged clip wins and the neighbor gives way")
    {
        Composition k = probe();
        CHECK(moveClip(k, 0, 0, 15000, Collision::Shorten) == 0);  // B shortened at the front
        CHECK(image(k) == QStringLiteral("A[15000,25000) B[25000,30000) C[30000,45000)"));

        k = probe();
        CHECK(moveClip(k, 0, 0, 20000, Collision::Shorten) == 0);  // B completely covered
        CHECK(image(k) == QStringLiteral("A[20000,30000) C[30000,45000)"));

        k = probe();
        CHECK(moveClip(k, 0, 0, 32000, Collision::Shorten) == 2);  // in the middle of C: the front part stays
        CHECK(image(k) == QStringLiteral("B[20000,30000) C[30000,32000) A[32000,42000)"));

        k = probe();
        CHECK(moveClip(k, 0, 1, 5000, Collision::Shorten) == 1);  // A shortened at the back
        CHECK(image(k) == QStringLiteral("A[0,5000) B[5000,15000) C[30000,45000)"));

        // a remainder below the minimum size disappears
        k = probe();
        CHECK(moveClip(k, 0, 1, 50, Collision::Shorten) == 0);
        CHECK(image(k) == QStringLiteral("B[50,10050) C[30000,45000)"));

        // edges
        k = probe();
        CHECK(dragEdge(k, 0, 0, false, 25000, Collision::Shorten) == 0);
        CHECK(image(k) == QStringLiteral("A[0,25000) B[25000,30000) C[30000,45000)"));
        k = probe();
        CHECK(dragEdge(k, 0, 2, true, 4000, Collision::Shorten) == 1);  // C swallows B, shortens A
        CHECK(image(k) == QStringLiteral("A[0,4000) C[4000,45000)"));
        CHECK(ordered(k));
    }

    TEST_CASE("C3a push: the neighbors move along and keep their length")
    {
        Composition k = probe();
        CHECK(moveClip(k, 0, 0, 15000, Collision::Move) == 0);  // B and C move up
        CHECK(image(k) == QStringLiteral("A[15000,25000) B[25000,35000) C[35000,50000)"));

        k = probe();
        CHECK(moveClip(k, 0, 0, 5000, Collision::Move) == 0);  // nobody in the way
        CHECK(image(k) == QStringLiteral("A[5000,15000) B[20000,30000) C[30000,45000)"));

        // to the left: B and A give way, the beginning is the end stop — C only gets to 20 s
        k = probe();
        CHECK(moveClip(k, 0, 2, 5000, Collision::Move) == 2);
        CHECK(image(k) == QStringLiteral("A[0,10000) B[10000,20000) C[20000,35000)"));

        k = probe();
        CHECK(moveClip(k, 0, 2, 25000, Collision::Move) == 2);  // only B gives way
        CHECK(image(k) == QStringLiteral("A[0,10000) B[15000,25000) C[25000,40000)"));

        // edges
        k = probe();
        CHECK(dragEdge(k, 0, 0, false, 25000, Collision::Move) == 0);
        CHECK(image(k) == QStringLiteral("A[0,25000) B[25000,35000) C[35000,50000)"));
        k = probe();
        CHECK(dragEdge(k, 0, 2, true, 25000, Collision::Move) == 2);
        CHECK(image(k) == QStringLiteral("A[0,10000) B[15000,25000) C[25000,45000)"));
        k = probe();
        CHECK(dragEdge(k, 0, 2, true, 5000, Collision::Move) == 2);  // the beginning is the end stop
        CHECK(image(k) == QStringLiteral("A[0,10000) B[10000,20000) C[20000,45000)"));
        CHECK(ordered(k));
    }

    TEST_CASE("C3a level curve: when an edge is dragged fade-in and fade-out stay at their edge")
    {
        Composition k;
        Channel channel;
        channel.clips = {clip("A", 10000, 30000)};
        channel.clips[0].setFades(3000, 5000);
        k.channels = {channel};
        const auto level = [&k](std::int64_t inClip) { return clips(k)[0].levelAt(inClip); };
        REQUIRE(level(0) == doctest::Approx(0.0));
        REQUIRE(level(3000) == doctest::Approx(1.0));
        REQUIRE(level(15000) == doctest::Approx(1.0));
        REQUIRE(level(20000) == doctest::Approx(0.0));

        // right edge outward: 30 s long — the fade-out still sits at the end
        REQUIRE(dragEdge(k, 0, 0, false, 40000) == 0);
        CHECK(level(0) == doctest::Approx(0.0));
        CHECK(level(3000) == doctest::Approx(1.0));
        CHECK(level(20000) == doctest::Approx(1.0));  // where the end was before
        CHECK(level(25000) == doctest::Approx(1.0));
        CHECK(level(27500) == doctest::Approx(0.5));
        CHECK(level(30000) == doctest::Approx(0.0));

        // left edge inward: 26 s long — the fade-in starts at the new beginning
        REQUIRE(dragEdge(k, 0, 0, true, 14000) == 0);
        CHECK(clips(k)[0].startMs == 14000);
        CHECK(level(0) == doctest::Approx(0.0));
        CHECK(level(1500) == doctest::Approx(0.5));
        CHECK(level(3000) == doctest::Approx(1.0));
        CHECK(level(21000) == doctest::Approx(1.0));
        CHECK(level(26000) == doctest::Approx(0.0));

        // move: the curve moves along unchanged
        REQUIRE(moveClip(k, 0, 0, 2000) == 0);
        CHECK(clips(k)[0].in.durationMs == 3000);
        CHECK(clips(k)[0].out.durationMs == 5000);
        CHECK(level(1500) == doctest::Approx(0.5));
        CHECK(level(26000) == doctest::Approx(0.0));

        // shorter than both fades together (4 s for 3 s + 5 s): they share the
        // clip in the ratio 3 : 5 — the set durations stay (decision S96)
        REQUIRE(dragEdge(k, 0, 0, false, 6000) == 0);
        CHECK(clips(k)[0].durationMs() == 4000);
        CHECK(clips(k)[0].in.durationMs == 3000);
        CHECK(clips(k)[0].out.durationMs == 5000);
        const Distribution v = clips(k)[0].distribution();
        CHECK(v.in.toMs == 1500);
        CHECK(v.out.fromMs == 1500);
        CHECK(v.in.compressed);
        CHECK(v.out.compressed);
        CHECK(level(750) == doctest::Approx(0.5));
        CHECK(level(1500) == doctest::Approx(1.0));
        CHECK(level(2750) == doctest::Approx(0.5));

        // longer again: the fades come back at their set size
        REQUIRE(dragEdge(k, 0, 0, false, 30000) == 0);
        CHECK(level(3000) == doctest::Approx(1.0));
        CHECK(level(1500) == doctest::Approx(0.5));
        CHECK(level(28000 - 2500) == doctest::Approx(0.5));

        // fix the visible state: only what is compressed
        REQUIRE(dragEdge(k, 0, 0, false, 6000) == 0);
        VisualClip fixed = clips(k)[0];
        bakeLength(fixed);
        CHECK(fixed.in.durationMs == 1500);
        CHECK(fixed.out.durationMs == 2500);
        CHECK(fixed.levelAt(750) == doctest::Approx(0.5));
        VisualClip free = clip("A", 0, 20000);
        free.setFades(3000, 5000);
        bakeLength(free);
        CHECK(free.in.durationMs == 3000);
        CHECK(free.out.durationMs == 5000);
    }

    TEST_CASE("C3a change channel: the clip moves to another channel with the same rule at the neighbor")
    {
        const auto withSecond = [] {
            Composition k = probe();
            Channel second;
            second.name = QStringLiteral("CH2");
            second.clips = {clip("X", 5000, 25000)};
            k.channels.push_back(second);
            return k;
        };
        const auto ch2 = [](const Composition& k) {
            QStringList parts;
            for (const VisualClip& c : k.channels[1].clips)
                parts << QStringLiteral("%1[%2,%3)").arg(c.file).arg(c.startMs).arg(c.endMs);
            return parts.join(QLatin1Char(' '));
        };

        // stop: there is no room for 10 s before X — so behind it
        Composition k = withSecond();
        CHECK(shiftClip(k, 0, 0, 1, 0) == 1);
        CHECK(image(k) == QStringLiteral("B[20000,30000) C[30000,45000)"));
        CHECK(ch2(k) == QStringLiteral("X[5000,25000) A[25000,35000)"));

        // free position in the target channel
        k = withSecond();
        CHECK(shiftClip(k, 0, 2, 1, 30000) == 1);  // C 30–45 s
        CHECK(image(k) == QStringLiteral("A[0,10000) B[20000,30000)"));
        CHECK(ch2(k) == QStringLiteral("X[5000,25000) C[30000,45000)"));

        // shorten: X gives way
        k = withSecond();
        CHECK(shiftClip(k, 0, 0, 1, 0, Collision::Shorten) == 0);
        CHECK(ch2(k) == QStringLiteral("A[0,10000) X[10000,25000)"));

        // push: X moves to the right or to the left
        k = withSecond();
        CHECK(shiftClip(k, 0, 0, 1, 0, Collision::Move) == 0);
        CHECK(ch2(k) == QStringLiteral("A[0,10000) X[10000,30000)"));
        k = withSecond();
        CHECK(shiftClip(k, 0, 1, 1, 20000, Collision::Move) == 1);  // B 20–30 s
        CHECK(ch2(k) == QStringLiteral("X[0,20000) B[20000,30000)"));
        CHECK(image(k) == QStringLiteral("A[0,10000) C[30000,45000)"));

        // the curve moves along
        k = withSecond();
        k.channels[0].clips[0].setFades(2000, 2000);
        REQUIRE(shiftClip(k, 0, 0, 1, 40000) == 1);
        CHECK(k.channels[1].clips[1].in.durationMs == 2000);
        CHECK(k.channels[1].clips[1].levelAt(1000) == doctest::Approx(0.5));

        // a target channel that does not exist, or an audio channel: nothing changes
        k = withSecond();
        const Composition previous = k;
        CHECK(shiftClip(k, 0, 0, 2, 0) == -1);
        CHECK(shiftClip(k, 0, 0, -1, 0) == -1);
        CHECK(same(k, previous));
        Channel tone;
        tone.kind = ChannelKind::Audio;
        k.channels.push_back(tone);
        CHECK(shiftClip(k, 0, 0, 2, 0) == -1);
        CHECK(k.channels[0].clips.size() == 3);
    }

    TEST_CASE("C3a end (finding Patrik S95): the end follows the last clip — unless it is fixed")
    {
        // A file whose length is exactly the end of the last clip (like
        // composer_demo.lvcomp) says nothing of its own by that: the end follows.
        Composition k = probe();
        k.lengthMs = 45000;
        Composition loaded;
        REQUIRE(fromJson(asJson(k), loaded));
        CHECK(loaded.lengthMs == 0);
        CHECK(loaded.length() == 45000);
        REQUIRE(dragEdge(loaded, 0, 2, false, 38000) == 2);  // the last clip gets shorter
        CHECK(loaded.length() == 38000);                        // — the end comes along
        REQUIRE(deleteClip(loaded, 0, 2));
        CHECK(loaded.length() == 30000);

        // A length BEYOND the end of the last clip is intended: it stays fixed.
        k.lengthMs = 60000;
        REQUIRE(fromJson(asJson(k), loaded));
        CHECK(loaded.lengthMs == 60000);
        REQUIRE(dragEdge(loaded, 0, 2, false, 38000) == 2);
        CHECK(loaded.length() == 60000);
        // ... and grows only when a clip extends past it
        REQUIRE(dragEdge(loaded, 0, 2, false, 70000) == 2);
        CHECK(loaded.length() == 70000);

        // A length BEFORE the end of the last clip cuts off — also intended.
        k.lengthMs = 40000;
        REQUIRE(fromJson(asJson(k), loaded));
        CHECK(loaded.lengthMs == 40000);
    }

    TEST_CASE("C3b something new: a clip drops into the channel; channels come and go")
    {
        // stop: in free space the new clip reaches at most to the next one
        Composition k = probe();  // A 0–10, B 20–30, C 30–45
        CHECK(insertClip(k, 0, QStringLiteral("N"), 12000) == 1);
        CHECK(image(k) == QStringLiteral("A[0,10000) N[12000,20000) B[20000,30000) C[30000,45000)"));
        k = probe();
        CHECK(insertClip(k, 0, QStringLiteral("N"), 50000) == 3);  // behind everything: the full 20 s
        CHECK(clips(k)[3].startMs == 50000);
        CHECK(clips(k)[3].endMs == 50000 + kNewClipMs);
        CHECK(clips(k)[3].isFullLevel());
        k = probe();
        CHECK(insertClip(k, 0, QStringLiteral("N"), 25000) == 3);  // onto B: the next gap that holds 20 s
        CHECK(clips(k)[3].startMs == 45000);
        k = probe();
        CHECK(insertClip(k, 0, QStringLiteral("N"), 12000, 5000) == 1);  // its own length
        CHECK(clips(k)[1].endMs == 17000);

        // shorten and push as when moving
        k = probe();
        CHECK(insertClip(k, 0, QStringLiteral("N"), 5000, 20000, Collision::Shorten) == 1);
        CHECK(image(k) == QStringLiteral("A[0,5000) N[5000,25000) B[25000,30000) C[30000,45000)"));
        k = probe();
        CHECK(insertClip(k, 0, QStringLiteral("N"), 12000, 20000, Collision::Move) == 1);
        CHECK(image(k) == QStringLiteral("A[0,10000) N[12000,32000) B[32000,42000) C[42000,57000)"));
        CHECK(ordered(k));

        // the channel does not exist, or it is an audio channel
        const Composition previous = k;
        CHECK(insertClip(k, 4, QStringLiteral("N"), 0) == -1);
        CHECK(insertClip(k, -1, QStringLiteral("N"), 0) == -1);
        CHECK(same(k, previous));

        // a new composition: one empty channel, the end follows the clips
        Composition fresh = newComposition();
        REQUIRE(fresh.channels.size() == 1);
        CHECK(fresh.channels[0].name == QStringLiteral("CH1"));
        CHECK(fresh.channels[0].kind == ChannelKind::Visual);
        CHECK(fresh.channels[0].on);
        CHECK(fresh.lengthMs == 0);
        CHECK(fresh.length() == 0);
        CHECK(insertClip(fresh, 0, QStringLiteral("N"), 3000) == 0);
        CHECK(fresh.length() == 3000 + kNewClipMs);

        // channels: the name is the smallest free number — or the requested one
        CHECK(insertChannel(fresh) == 1);
        CHECK(fresh.channels[1].name == QStringLiteral("CH2"));
        CHECK(insertChannel(fresh, QStringLiteral("Sterne")) == 2);
        CHECK(deleteChannel(fresh, 0));  // including its clip
        CHECK(fresh.length() == 0);
        CHECK(insertChannel(fresh) == 2);
        CHECK(fresh.channels[2].name == QStringLiteral("CH1"));
        CHECK_FALSE(deleteChannel(fresh, 3));
        CHECK_FALSE(deleteChannel(fresh, -1));
        Channel tone;
        tone.kind = ChannelKind::Audio;
        fresh.channels.push_back(tone);
        CHECK(insertClip(fresh, 3, QStringLiteral("N"), 0) == -1);
    }

    TEST_CASE("C4 fades: length and shape per side; Bézier with two handles; read and write")
    {
        // --- the Bézier curve itself
        CHECK(bezierValue(kDefaultBezier, 0.0) == doctest::Approx(0.0).epsilon(0.001));
        CHECK(bezierValue(kDefaultBezier, 1.0) == doctest::Approx(1.0).epsilon(0.001));
        CHECK(bezierValue(kDefaultBezier, 0.5) == doctest::Approx(0.5).epsilon(0.001));  // S-curve: symmetric
        CHECK(bezierValue(kDefaultBezier, 0.2) < 0.2);
        CHECK(bezierValue(kDefaultBezier, 0.8) > 0.8);
        const BezierHandles straight = {1.0 / 3.0, 1.0 / 3.0, 2.0 / 3.0, 2.0 / 3.0};
        for (const double t : {0.1, 0.37, 0.5, 0.9})
            CHECK(bezierValue(straight, t) == doctest::Approx(t).epsilon(0.001));  // handles on the straight line: linear
        double mostRecent = 0.0;
        for (int i = 0; i <= 50; ++i)  // rises steadily
        {
            const double w = bezierValue({0.9, 0.1, 0.2, 0.7}, i / 50.0);
            CHECK(w >= mostRecent - 1e-9);
            mostRecent = w;
        }
        CHECK(bezierValue({5.0, -3.0, -2.0, 9.0}, 0.5) >= 0.0);  // nonsense is clamped
        // without handles the shape runs linearly; with the point the curve applies
        CHECK(curveValue(CurveShape::Bezier, 0.3) == doctest::Approx(0.3));
        ShapePoint point{0.0, 0.0, CurveShape::Bezier, kDefaultBezier};
        CHECK(curveValue(point, 0.2) == doctest::Approx(bezierValue(kDefaultBezier, 0.2)));
        point.shape = CurveShape::SCurve;
        CHECK(curveValue(point, 0.2) == doctest::Approx(curveValue(CurveShape::SCurve, 0.2)));

        // --- reading and setting fades
        VisualClip c = clip("A", 10000, 30000);
        Fades b;
        REQUIRE(readFades(c, b));  // no curve: no fades
        CHECK(b.fadeInMs == 0);
        CHECK(b.fadeOutMs == 0);

        Fades target;
        target.fadeInMs = 3000;
        target.fadeOutMs = 5000;
        target.fadeInShape = CurveShape::Bezier;
        target.fadeInBezier = {0.1, 0.8, 0.5, 1.0};
        target.fadeOutShape = CurveShape::EaseOut;
        setFades(c, target);
        REQUIRE(readFades(c, b));
        CHECK(b.fadeInMs == 3000);
        CHECK(b.fadeOutMs == 5000);
        CHECK(b.fadeInShape == CurveShape::Bezier);
        CHECK(b.fadeInBezier == target.fadeInBezier);
        CHECK(b.fadeOutShape == CurveShape::EaseOut);
        CHECK(c.levelAt(0) == doctest::Approx(0.0));
        CHECK(c.levelAt(1500) == doctest::Approx(bezierValue(target.fadeInBezier, 0.5)));
        CHECK(c.levelAt(1500) > 0.7);  // this curve rises early
        CHECK(c.levelAt(10000) == doctest::Approx(1.0));
        // the fade-out is the same shape, read backward (decision S96)
        CHECK(c.levelAt(17500) == doctest::Approx(curveValue(CurveShape::EaseOut, 0.5)));
        CHECK(c.levelAt(20000) == doctest::Approx(0.0));

        // only one side; together longer than the clip; none
        target = Fades{};
        target.fadeOutMs = 4000;
        setFades(c, target);
        REQUIRE(readFades(c, b));
        CHECK(b.fadeInMs == 0);
        CHECK(b.fadeOutMs == 4000);
        target.fadeInMs = 15000;
        target.fadeOutMs = 15000;  // together longer than the clip
        setFades(c, target);
        REQUIRE(readFades(c, b));
        CHECK(b.fadeInMs == 15000);  // what is set stays set ...
        CHECK(b.fadeOutMs == 15000);
        CHECK(c.distribution().in.toMs == 10000);  // ... compression happens when computing
        CHECK(c.levelAt(5000) == doctest::Approx(0.5));
        setFades(c, Fades{});
        CHECK(c.isFullLevel());

        // the version on the clip writes the same
        c.setFades(2000, 2000, CurveShape::SCurve);
        REQUIRE(readFades(c, b));
        CHECK(b.fadeInMs == 2000);
        CHECK(b.fadeInShape == CurveShape::SCurve);
        CHECK(b.fadeOutShape == CurveShape::SCurve);
        // when dragging an edge the fades stay: the handles still exist
        Composition k;
        Channel channel;
        channel.clips = {c};
        k.channels = {channel};
        REQUIRE(dragEdge(k, 0, 0, false, 50000) == 0);
        REQUIRE(readFades(clips(k)[0], b));
        CHECK(b.fadeInMs == 2000);
        CHECK(b.fadeOutMs == 2000);

        // a shape with its own points does not show as a simple fade
        c.in.shape.points.insert(c.in.shape.points.begin() + 1, ShapePoint{0.5, 0.8});
        CHECK_FALSE(readFades(c, b));

        // --- base level and segments (decisions S96): all parts are optional
        VisualClip d = clip("D", 0, 10000);
        d.baseLevel = 0.0;  // dark — and only visible in the hump
        d.pieces = {ClipSegment{0.5, 2000, true, dip()}};
        CHECK(d.levelAt(0) == doctest::Approx(0.0));
        CHECK(d.levelAt(4000) == doctest::Approx(0.0));
        CHECK(d.levelAt(5000) == doctest::Approx(1.0));
        CHECK(d.levelAt(4500) == doctest::Approx(0.5));  // S-curve: half at the halfway point
        CHECK(d.levelAt(9999) == doctest::Approx(0.0));
        d.baseLevel = 1.0;
        d.pieces[0].flipped = false;  // the dip in the full level
        CHECK(d.levelAt(3999) == doctest::Approx(1.0));
        CHECK(d.levelAt(5000) == doctest::Approx(0.0));
        d.baseLevel = 0.5;  // from the middle: dip downward, hump upward
        CHECK(d.levelAt(5000) == doctest::Approx(0.0));
        CHECK(d.levelAt(1000) == doctest::Approx(0.5));
        d.pieces[0].flipped = true;
        CHECK(d.levelAt(5000) == doctest::Approx(1.0));
        CHECK(d.levelAt(4000) == doctest::Approx(0.5));  // no jump at the edge
        d.setFades(1000, 0);  // the fade runs to the base level
        CHECK(d.levelAt(500) == doctest::Approx(0.25));
        CHECK(d.levelAt(1000) == doctest::Approx(0.5));

        // --- old files: the point list is translated, the contour stays
        VisualClip old = clip("A", 0, 20000);
        fromOldPoints(old, {{0, 0.0, CurveShape::EaseIn}, {4000, 1.0}, {15000, 1.0, CurveShape::EaseIn},
                              {20000, 0.0}});
        CHECK(old.in.durationMs == 4000);
        CHECK(old.out.durationMs == 5000);
        CHECK(old.pieces.empty());
        CHECK(old.levelAt(2000) == doctest::Approx(0.25));
        CHECK(old.levelAt(17500) == doctest::Approx(0.75));  // fell with Ease in: 1 − 0.25
        const BezierHandles grips = {0.1, 0.8, 0.5, 1.0};
        fromOldPoints(old, {{16000, 1.0, CurveShape::Bezier, grips}, {20000, 0.0}});
        CHECK(old.levelAt(17000) == doctest::Approx(1.0 - bezierValue(grips, 0.25)).epsilon(0.001));
        fromOldPoints(old, {{16000, 1.0, CurveShape::Exponential}, {20000, 0.0}});
        CHECK(old.levelAt(18000) == doctest::Approx(1.0 - 0.125).epsilon(0.001));
        fromOldPoints(old, {{16000, 1.0, CurveShape::Hold}, {20000, 0.0}});
        CHECK(old.levelAt(19999) == doctest::Approx(1.0));
        // every other curve: one segment over the whole clip
        fromOldPoints(old, {{0, 0.0}, {4000, 1.0}, {9000, 0.2}, {12000, 1.0}, {20000, 0.0}});
        CHECK(old.in.durationMs == 0);
        REQUIRE(old.pieces.size() == 1);
        CHECK(old.pieces[0].extentMs == 20000);
        CHECK(old.levelAt(2000) == doctest::Approx(0.5));
        CHECK(old.levelAt(9000) == doctest::Approx(0.2));
        CHECK(old.levelAt(16000) == doctest::Approx(0.5));
        fromOldPoints(old, {{5000, 0.3}, {10000, 0.9}});
        CHECK(old.levelAt(0) == doctest::Approx(0.3));  // before the first point: its level
        CHECK(old.levelAt(7500) == doctest::Approx(0.6));
        CHECK(old.levelAt(19000) == doctest::Approx(0.9));
        fromOldPoints(old, {});
        CHECK(old.isFullLevel());

        // --- file: the handles are written only for Bézier points; without the field the default applies
        target = Fades{};
        target.fadeInMs = 3000;
        target.fadeInShape = CurveShape::Bezier;
        target.fadeInBezier = {0.25, 0.5, 0.75, 0.125};
        c = clip("A", 0, 20000);
        setFades(c, target);
        c.baseLevel = 0.75;
        c.pieces = {ClipSegment{0.6, 2500, true, dip()}};
        channel.clips = {c};
        k.channels = {channel};
        const QJsonObject json = asJson(k);
        const QJsonObject clipJson = json.value(QStringLiteral("channels")).toArray().at(0).toObject()
                                         .value(QStringLiteral("clips")).toArray().at(0).toObject();
        CHECK_FALSE(clipJson.contains(QStringLiteral("levels")));   // the old point list no longer exists
        CHECK_FALSE(clipJson.contains(QStringLiteral("fadeOut")));  // only what the clip has
        CHECK(clipJson.value(QStringLiteral("base")).toDouble() == doctest::Approx(0.75));
        CHECK(clipJson.value(QStringLiteral("fadeIn")).toObject().value(QStringLiteral("ms")).toDouble() ==
              doctest::Approx(3000.0));
        CHECK(clipJson.value(QStringLiteral("shapes")).toArray().size() == 1);
        const QJsonArray points = clipJson.value(QStringLiteral("fadeIn")).toObject()
                                      .value(QStringLiteral("shape")).toObject()
                                      .value(QStringLiteral("points")).toArray();
        REQUIRE(points.size() == 2);
        CHECK(points.at(0).toObject().value(QStringLiteral("curve")).toInt() == 6);
        CHECK(points.at(0).toObject().value(QStringLiteral("bezier")).toArray().size() == 4);
        CHECK_FALSE(points.at(1).toObject().contains(QStringLiteral("bezier")));
        Composition loaded;
        REQUIRE(fromJson(json, loaded));
        REQUIRE(readFades(loaded.channels[0].clips[0], b));
        CHECK(b.fadeInShape == CurveShape::Bezier);
        CHECK(b.fadeInBezier == target.fadeInBezier);
        CHECK(same(loaded, k));
        CHECK(QString::fromLatin1(curveShapeName(CurveShape::Bezier)) == QStringLiteral("Bezier"));
    }

    TEST_CASE("C4 segments: create; find; move and drag in extent — they stop at the neighbors")
    {
        VisualClip c = clip("A", 10000, 30000);  // 20 s
        c.setFades(3000, 5000);
        CHECK(partAt(c, 1000) == Part{PartKind::In, -1});
        CHECK(partAt(c, 10000) == Part{});
        CHECK(partAt(c, 16000) == Part{PartKind::Off, -1});
        CHECK_FALSE(hasPart(c, {PartKind::Segment, 0}));

        // a new segment: a dip, 2 s wide, its center at the position
        REQUIRE(insertSegment(c, 10000) == 0);
        CHECK(c.pieces[0].placement == doctest::Approx(0.5));
        CHECK(c.pieces[0].extentMs == kNewSegmentMs);
        CHECK(hasPart(c, {PartKind::Segment, 0}));
        CHECK(partAt(c, 9500) == Part{PartKind::Segment, 0});
        CHECK(rangeOf(c, {PartKind::Segment, 0}).fromMs == 9000);
        CHECK(rangeOf(c, {PartKind::Segment, 0}).toMs == 11000);
        // in a short clip at most a quarter
        VisualClip brief = clip("K", 0, 4000);
        REQUIRE(insertSegment(brief, 2000) == 0);
        CHECK(brief.pieces[0].extentMs == 1000);

        // the leeway: from the fade-in to the fade-out
        CHECK(clearanceOf(c, 0).fromMs == 3000);
        CHECK(clearanceOf(c, 0).toMs == 15000);

        // push: free within the leeway, the fades are the end stops
        REQUIRE(moveSegment(c, 0, 6000));
        CHECK(rangeOf(c, {PartKind::Segment, 0}).fromMs == 5000);
        REQUIRE(moveSegment(c, 0, 500));
        CHECK(rangeOf(c, {PartKind::Segment, 0}).fromMs == 3000);  // flush with the fade-in
        CHECK_FALSE(c.distribution().in.compressed);
        REQUIRE(moveSegment(c, 0, 19000));
        CHECK(rangeOf(c, {PartKind::Segment, 0}).toMs == 15000);  // flush with the fade-out
        CHECK_FALSE(c.distribution().out.compressed);

        // the width: the center stays, it does not get wider than up to the closer neighbor
        REQUIRE(moveSegment(c, 0, 10000));
        REQUIRE(setSegmentExtent(c, 0, 6000));
        CHECK(rangeOf(c, {PartKind::Segment, 0}).fromMs == 7000);
        CHECK(rangeOf(c, {PartKind::Segment, 0}).toMs == 13000);
        REQUIRE(setSegmentExtent(c, 0, 30000));
        CHECK(c.pieces[0].extentMs == 10000);  // on the right it is 5 s to the fade-out
        CHECK(rangeOf(c, {PartKind::Segment, 0}).toMs == 15000);
        REQUIRE(setSegmentExtent(c, 0, 10));
        CHECK(c.pieces[0].extentMs == kMinSegmentMs);

        // two segments: neither pushes through the other
        REQUIRE(setSegmentExtent(c, 0, 2000));  // 9–11 s
        REQUIRE(insertSegment(c, 13000) == 1);  // 12–14 s
        CHECK(clearanceOf(c, 0).toMs == 12000);
        CHECK(clearanceOf(c, 1).fromMs == 11000);
        REQUIRE(moveSegment(c, 0, 14000));
        CHECK(rangeOf(c, {PartKind::Segment, 0}).toMs == 12000);
        REQUIRE(moveSegment(c, 1, 4000));
        CHECK(rangeOf(c, {PartKind::Segment, 1}).fromMs == 12000);
        CHECK_FALSE(c.distribution().pieces[0].compressed);

        // grabbing a compressed segment: first, what is visible becomes valid
        VisualClip narrow = clip("E", 0, 6000);
        narrow.setFades(4000, 0);
        narrow.pieces = {ClipSegment{0.5, 4000, false, dip()}};  // 1–5 s against 0–4 s: both compressed
        REQUIRE(narrow.distribution().in.compressed);
        const std::int64_t fadeInNow = narrow.distribution().in.extentMs();
        REQUIRE(moveSegment(narrow, 0, 5500));
        CHECK(narrow.in.durationMs == fadeInNow);  // the fade-in keeps what it showed
        CHECK_FALSE(narrow.distribution().in.compressed);
        CHECK(rangeOf(narrow, {PartKind::Segment, 0}).toMs == 6000);

        // delete; what does not exist
        CHECK(deleteSegment(c, 0));
        CHECK(c.pieces.size() == 1);
        CHECK_FALSE(deleteSegment(c, 5));
        CHECK_FALSE(moveSegment(c, 3, 0));
        CHECK_FALSE(setSegmentExtent(c, -1, 1000));
    }

    TEST_CASE("C5 audio clips: one clip type for image and audio — entry; song length; edges; old files")
    {
        // an audio channel is called A1; songs go only into audio channels, presets only into visual channels
        Composition k = newComposition();  // CH1
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        CHECK(k.channels[1].name == QStringLiteral("A1"));
        CHECK(k.channels[1].kind == ChannelKind::Audio);
        CHECK(insertChannel(k, {}, ChannelKind::Audio) == 2);
        CHECK(k.channels[2].name == QStringLiteral("A2"));
        CHECK(insertSong(k, 0, QStringLiteral("s.mp3"), 0, 180000) == -1);
        CHECK(insertClip(k, 1, QStringLiteral("p.lvfx"), 0) == -1);
        const auto tone = [&k]() -> const std::vector<Clip>& { return k.channels[1].clips; };

        // a song: as long as it is, onset at the beginning, full level
        REQUIRE(insertSong(k, 1, QStringLiteral("eins.mp3"), 10000, 180000) == 0);
        CHECK(tone()[0].startMs == 10000);
        CHECK(tone()[0].endMs == 190000);
        CHECK(tone()[0].onsetMs == 0);
        CHECK(tone()[0].sourceMs == 180000);
        CHECK(tone()[0].isFullLevel());
        CHECK(k.length() == 190000);  // the end of the composition follows the audio too
        // without a known length: 20 s
        Composition without = k;
        REQUIRE(insertSong(without, 2, QStringLiteral("x.mp3"), 0, 0) == 0);
        CHECK(without.channels[2].clips[0].durationMs() == kNewClipMs);
        CHECK(without.channels[2].clips[0].sourceMs == 0);

        // which channel plays, and what can be heard where
        CHECK(k.audioChannel() == 1);
        CHECK(k.audioClipsAt(5000).empty());  // silence before the song
        REQUIRE(k.audioClipsAt(10000).size() == 1);
        CHECK(k.audioClipsAt(5000, 6000).size() == 1);  // with pre-roll: it is about to start
        CHECK(k.audioClipsAt(70000)[0]->songPosition(70000 - 10000) == 60000);
        CHECK(k.audioClipsAt(190000).empty());  // the end is no longer part of it
        k.channels[1].on = false;
        CHECK(k.audioChannel() == 2);  // the next enabled one
        CHECK(k.audioClipsAt(70000).empty());
        k.channels[2].on = false;
        CHECK(k.audioChannel() == -1);
        k.channels[1].on = true;

        // the right edge: cutting off works, longer than the song does not
        REQUIRE(dragEdge(k, 1, 0, false, 100000) == 0);
        CHECK(tone()[0].endMs == 100000);
        CHECK(tone()[0].onsetMs == 0);
        REQUIRE(dragEdge(k, 1, 0, false, 500000) == 0);
        CHECK(tone()[0].endMs == 190000);

        // the left edge: the song starts later — what remains is heard at the same position
        REQUIRE(dragEdge(k, 1, 0, true, 40000) == 0);
        CHECK(tone()[0].startMs == 40000);
        CHECK(tone()[0].onsetMs == 30000);
        CHECK(tone()[0].endMs == 190000);
        REQUIRE(k.audioClipsAt(70000).size() == 1);
        CHECK(k.audioClipsAt(70000)[0]->songPosition(70000 - 40000) == 60000);  // as before
        // ... and back to the left, but not before the beginning of the song
        REQUIRE(dragEdge(k, 1, 0, true, 0) == 0);
        CHECK(tone()[0].startMs == 10000);
        CHECK(tone()[0].onsetMs == 0);
        // with an onset the right edge reaches correspondingly less far
        REQUIRE(dragEdge(k, 1, 0, true, 40000) == 0);
        REQUIRE(dragEdge(k, 1, 0, false, 100000) == 0);
        REQUIRE(dragEdge(k, 1, 0, false, 999000) == 0);
        CHECK(tone()[0].endMs == 40000 + (180000 - 30000));

        // move: the onset stays; the level curve applies as with images
        REQUIRE(moveClip(k, 1, 0, 0) == 0);
        CHECK(tone()[0].startMs == 0);
        CHECK(tone()[0].onsetMs == 30000);
        k.channels[1].clips[0].setFades(2000, 4000);
        CHECK(tone()[0].levelAt(1000) == doctest::Approx(0.5));
        CHECK(tone()[0].levelAt(150000 - 2000) == doctest::Approx(0.5));

        // a second song behind it; dragged onto it with Ctrl, the first is shortened — and,
        // if its beginning is hit, its onset is moved forward
        REQUIRE(insertSong(k, 1, QStringLiteral("zwei.mp3"), 200000, 60000) == 1);
        REQUIRE(moveClip(k, 1, 0, 180000, Collision::Shorten) == 0);  // eins now lies at 180–330 s
        REQUIRE(tone().size() == 1);                                     // zwei is completely covered: gone
        REQUIRE(insertSong(k, 1, QStringLiteral("drei.mp3"), 100000, 100000, Collision::Shorten) == 0);
        REQUIRE(tone().size() == 2);
        CHECK(tone()[1].startMs == 200000);       // eins starts where drei ends
        CHECK(tone()[1].onsetMs == 30000 + 20000);
        CHECK(ordered(k));

        // image and audio do not swap channels
        REQUIRE(insertClip(k, 0, QStringLiteral("p.lvfx"), 0) == 0);
        const Composition previous = k;
        CHECK(shiftClip(k, 0, 0, 1, 500000) == -1);
        CHECK(shiftClip(k, 1, 0, 0, 500000) == -1);
        CHECK(same(k, previous));
        CHECK(shiftClip(k, 1, 0, 2, 0) == 0);  // audio to audio works
        CHECK(k.channels[2].clips.size() == 1);

        // file: read as written
        Composition loaded;
        REQUIRE(fromJson(asJson(k), loaded));
        CHECK(same(loaded, k));

        // an old file (up to S95): an audio clip without an end reaches to the end of its song
        QJsonObject old = asJson(newComposition());
        QJsonObject channel;
        channel.insert(QStringLiteral("kind"), QStringLiteral("audio"));
        channel.insert(QStringLiteral("name"), QStringLiteral("Audio"));
        QJsonObject oldClip;
        oldClip.insert(QStringLiteral("file"), QStringLiteral("C:/musik/alt.mp3"));
        oldClip.insert(QStringLiteral("start"), 5000);
        oldClip.insert(QStringLiteral("offset"), 20000);
        channel.insert(QStringLiteral("clips"), QJsonArray{oldClip});
        QJsonArray channels = old.value(QStringLiteral("channels")).toArray();
        channels.append(channel);
        old.insert(QStringLiteral("channels"), channels);
        const SongLength length = [](const QString& file) -> std::int64_t {
            return file.endsWith(QStringLiteral("alt.mp3")) ? 120000 : 0;
        };
        REQUIRE(fromJson(old, loaded, {}, nullptr, length));
        REQUIRE(loaded.channels[1].clips.size() == 1);
        CHECK(loaded.channels[1].clips[0].startMs == 5000);
        CHECK(loaded.channels[1].clips[0].sourceMs == 120000);
        CHECK(loaded.channels[1].clips[0].endMs == 5000 + (120000 - 20000));
        // without info about the length: one second, reported
        QStringList report;
        REQUIRE(fromJson(old, loaded, {}, &report));
        CHECK(loaded.channels[1].clips[0].durationMs() == 1000);
        CHECK(report.join(QLatin1Char('\n')).contains(QStringLiteral("had no length")));
        // a clip that is longer than its song is shortened when completing
        Composition longLength = newComposition();
        (void)insertChannel(longLength, {}, ChannelKind::Audio);
        REQUIRE(insertSong(longLength, 1, QStringLiteral("C:/musik/alt.mp3"), 0, 0) == 0);  // length unknown: 20 s
        longLength.channels[1].clips[0].endMs = 500000;
        longLength.completeAudio(length);
        CHECK(longLength.channels[1].clips[0].sourceMs == 120000);
        CHECK(longLength.channels[1].clips[0].endMs == 120000);
    }

    TEST_CASE("C3a length; delete; nonsense")
    {
        // a set length grows along; without a set length it stays open
        Composition k = probe();
        k.lengthMs = 45000;
        REQUIRE(moveClip(k, 0, 0, 15000, Collision::Move) == 0);
        CHECK(k.lengthMs == 50000);
        CHECK(k.length() == 50000);
        k = probe();
        REQUIRE(dragEdge(k, 0, 2, false, 60000) == 2);
        CHECK(k.lengthMs == 0);
        CHECK(k.length() == 60000);

        // delete
        k = probe();
        CHECK(deleteClip(k, 0, 1));
        CHECK(image(k) == QStringLiteral("A[0,10000) C[30000,45000)"));
        CHECK_FALSE(deleteClip(k, 0, 2));
        CHECK_FALSE(deleteClip(k, 3, 0));
        CHECK_FALSE(deleteClip(k, -1, 0));

        // what does not exist changes nothing
        const Composition previous = k;
        CHECK(moveClip(k, 0, 9, 1000) == -1);
        CHECK(moveClip(k, 5, 0, 1000) == -1);
        CHECK(dragEdge(k, 0, -1, true, 1000) == -1);
        CHECK(same(k, previous));
        CHECK_FALSE(same(k, probe()));

        // a second channel stays untouched by all of this
        k = probe();
        Channel second;
        second.name = QStringLiteral("CH2");
        second.clips = {clip("X", 5000, 25000)};
        k.channels.push_back(second);
        REQUIRE(moveClip(k, 0, 0, 15000, Collision::Shorten) == 0);
        CHECK(k.channels[1].clips[0].startMs == 5000);
        CHECK(k.channels[1].clips[0].endMs == 25000);
        REQUIRE(moveClip(k, 1, 0, 0) == 0);
        CHECK(image(k) == QStringLiteral("A[15000,25000) B[25000,30000) C[30000,45000)"));
    }

    TEST_CASE("S98 insert a copy: the clip comes with everything and its start at the position — only into a channel of its kind")
    {
        Composition k = newComposition();  // CH1
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertClip(k, 0, QStringLiteral("a.lvfx"), 0, 10000) == 0);
        REQUIRE(insertClip(k, 0, QStringLiteral("b.lvfx"), 20000, 10000) == 1);
        Clip templateValue = k.channels[0].clips[0];
        templateValue.setFades(2000, 3000);
        templateValue.baseLevel = 0.7;
        templateValue.mixMode = MixMode::Additive;

        // into free space: the beginning lies where it should; length, curve and blend mode come along
        REQUIRE(insertCopy(k, 0, ChannelKind::Visual, templateValue, 40000) == 2);
        const Clip& copy = k.channels[0].clips[2];
        CHECK(copy.startMs == 40000);
        CHECK(copy.endMs == 50000);
        CHECK(copy.file == QStringLiteral("a.lvfx"));
        CHECK(copy.baseLevel == doctest::Approx(0.7));
        CHECK(copy.mixMode == MixMode::Additive);
        CHECK(copy.levelAt(1000) == doctest::Approx(0.35));  // the fade-in is attached to its edge
        CHECK(k.channels[0].clips[0].isFullLevel());            // the original stays as it was

        // the gap 10–20 s is exactly as long as the clip: it fits there
        REQUIRE(insertCopy(k, 0, ChannelKind::Visual, templateValue, 10000) == 1);
        CHECK(k.channels[0].clips[1].startMs == 10000);
        // onto a clip: it is not shortened but lands in the next gap it fits into
        const int slot = insertCopy(k, 0, ChannelKind::Visual, templateValue, 5000);
        REQUIRE(slot >= 0);
        CHECK(k.channels[0].clips[static_cast<std::size_t>(slot)].durationMs() == 10000);
        CHECK(k.channels[0].clips[static_cast<std::size_t>(slot)].startMs == 30000);

        // an image clip does not go into an audio channel, nor the other way round; nor into a channel that does not exist
        CHECK(insertCopy(k, 1, ChannelKind::Visual, templateValue, 0) == -1);
        CHECK(insertCopy(k, 0, ChannelKind::Audio, templateValue, 0) == -1);
        CHECK(insertCopy(k, 7, ChannelKind::Visual, templateValue, 0) == -1);
        CHECK(k.channels[1].clips.empty());

        // a song keeps onset and song length
        REQUIRE(insertSong(k, 1, QStringLiteral("s.mp3"), 0, 60000) == 0);
        Clip song = k.channels[1].clips[0];
        song.onsetMs = 15000;
        song.endMs = 30000;
        REQUIRE(insertCopy(k, 1, ChannelKind::Audio, song, 100000) == 1);
        CHECK(k.channels[1].clips[1].onsetMs == 15000);
        CHECK(k.channels[1].clips[1].sourceMs == 60000);
        CHECK(k.channels[1].clips[1].songPosition(0) == 15000);
        CHECK(k.channels[1].clips[1].durationMs() == 30000);
    }
}
