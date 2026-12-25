/**
 ****************************************************************************************
 * @file   test_ComposerPlayback.cpp
 * @brief  Composer, stage C1b: data model, file `.lvcomp`, clock and playback
 *         without a panel (docs/ui/Composer_Konzept.md §4–§6)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * The core of the stage: at a position of the timeline the image shows the
 * expected clips at the expected levels — in a pass as well as after a
 * jump. Plus prewarming, unloading and the karaoke layer once on top.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
 ****************************************************************************************
 */

#include <doctest.h>

#include "composer/Editing.hpp"  // insertChannel, deleteChannel (channel colors S100)
#include "composer/Composition.hpp"
#include "composer/Clock.hpp"
#include "composer/Playback.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/LyricsModel.hpp"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <QTemporaryDir>

#include <cmath>

using namespace lumi::multieffect;
using namespace lumi::composer;

namespace
{

struct Gl
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QGuiApplication app{argc, argv};
    QOpenGLContext ctx;
    QOffscreenSurface surface;
    bool good = false;

    Gl()
    {
        QSurfaceFormat fmt;
        fmt.setVersion(3, 3);
        fmt.setProfile(QSurfaceFormat::CoreProfile);
        ctx.setFormat(fmt);
        if (!ctx.create()) return;
        surface.setFormat(ctx.format());
        surface.create();
        good = surface.isValid() && ctx.makeCurrent(&surface);
    }
};

/// Preset file that fills the image with a single color.
QString colorPreset(const QTemporaryDir& dir, const QString& name, uint32_t color)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.color = color;
    clear.params = cp;
    root.children.push_back(std::move(clear));
    const QString filePath = dir.filePath(name);
    REQUIRE(saveChainToFile(root, filePath));
    return filePath;
}

/// Preset file with state of its own: moving bars and feedback.
QString barPreset(const QTemporaryDir& dir, const QString& name, uint32_t color)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.onlyFirst = true;
    clear.params = cp;
    ChainNode beam;
    beam.params = DebugBarsParams{color, -2.5f};
    ChainNode blit;
    blit.params = BlitterFeedbackParams{};
    root.children = {clear, beam, blit};
    const QString filePath = dir.filePath(name);
    REQUIRE(saveChainToFile(root, filePath));
    return filePath;
}

VisualClip clip(const QString& file, std::int64_t start, std::int64_t end,
                MixMode kind = MixMode::Normal)
{
    VisualClip c;
    c.file = file;
    c.startMs = start;
    c.endMs = end;
    c.mixMode = kind;
    return c;
}

Channel visualChannel(const QString& name, std::vector<VisualClip> clips)
{
    Channel k;
    k.kind = ChannelKind::Visual;
    k.name = name;
    k.clips = std::move(clips);
    return k;
}

int different(const QImage& a, const QImage& b)
{
    if (a.size() != b.size()) return -1;
    int n = 0;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x)
            if (a.pixel(x, y) != b.pixel(x, y)) ++n;
    return n;
}

}  // namespace

TEST_SUITE("ComposerPlayback")
{
    // -------------------------------------------------------------------------
    // Model (without GL)
    // -------------------------------------------------------------------------
    TEST_CASE("C1b Model: level curve — full without points; between points by the curve shape; fades")
    {
        VisualClip c = clip(QStringLiteral("x.lvfx"), 1000, 5000);
        CHECK(c.durationMs() == 4000);
        CHECK(c.levelAt(0) == doctest::Approx(1.0));     // no curve = full level
        CHECK(c.levelAt(2500) == doctest::Approx(1.0));

        // a point list as old files carry it
        fromOldPoints(c, {{1000, 0.2, CurveShape::Linear}, {3000, 0.8, CurveShape::Linear}});
        CHECK(c.levelAt(0) == doctest::Approx(0.2));      // before the first point: its level
        CHECK(c.levelAt(1000) == doctest::Approx(0.2));
        CHECK(c.levelAt(2000) == doctest::Approx(0.5));   // linear in the middle
        CHECK(c.levelAt(3000) == doctest::Approx(0.8));
        CHECK(c.levelAt(4000) == doctest::Approx(0.8));   // after the last one: the last one

        // the shapes: same end points, different path
        CHECK(curveValue(CurveShape::Linear, 0.5) == doctest::Approx(0.5));
        CHECK(curveValue(CurveShape::SCurve, 0.5) == doctest::Approx(0.5));
        CHECK(curveValue(CurveShape::SCurve, 0.25) < 0.25);
        CHECK(curveValue(CurveShape::EaseIn, 0.5) == doctest::Approx(0.25));
        CHECK(curveValue(CurveShape::EaseOut, 0.5) == doctest::Approx(0.75));
        CHECK(curveValue(CurveShape::Exponential, 0.5) == doctest::Approx(0.125));
        CHECK(curveValue(CurveShape::Hold, 0.99) == doctest::Approx(0.0));
        CHECK(curveValue(CurveShape::Hold, 1.0) == doctest::Approx(1.0));
        for (int f = 0; f < kCurveShapes; ++f)
        {
            CHECK(curveValue(static_cast<CurveShape>(f), 0.0) == doctest::Approx(0.0));
            CHECK(curveValue(static_cast<CurveShape>(f), 1.0) == doctest::Approx(1.0));
        }
        fromOldPoints(c, {{0, 0.0, CurveShape::EaseIn}, {2000, 1.0, CurveShape::Linear}});
        CHECK(c.in.durationMs == 2000);  // the pattern of a fade-in
        CHECK(c.levelAt(1000) == doctest::Approx(0.25));

        // Fade in and out
        c.setFades(1000, 2000);
        CHECK(c.levelAt(0) == doctest::Approx(0.0));
        CHECK(c.levelAt(500) == doctest::Approx(0.5));
        CHECK(c.levelAt(1000) == doctest::Approx(1.0));
        CHECK(c.levelAt(1500) == doctest::Approx(1.0));
        CHECK(c.levelAt(3000) == doctest::Approx(0.5));
        CHECK(c.levelAt(4000) == doctest::Approx(0.0));
        c.setFades(0, 1000);  // only fade out
        CHECK(c.levelAt(0) == doctest::Approx(1.0));
        CHECK(c.levelAt(3500) == doctest::Approx(0.5));
        c.setFades(3000, 3000);  // longer than the clip: they meet in the middle
        CHECK(c.levelAt(2000) == doctest::Approx(1.0));
        CHECK(c.levelAt(1000) == doctest::Approx(0.5));
        CHECK(c.levelAt(3000) == doctest::Approx(0.5));
        c.setFades(0, 0);
        CHECK(c.isFullLevel());

        // Finding Patrik S99 ("move in invisibly, fade in later, stay up"),
        // evidence S100: this works with ONE segment at the clip start whose shape begins
        // at the bottom — it holds the level at zero and then raises it to the base level;
        // after it the base level applies, the fade-out acts as usual. Without Flipped.
        Clip late = clip(QStringLiteral("a.lvfx"), 5000, 25000);  // 20 s
        ClipSegment moveIn;
        moveIn.extentMs = 10000;
        moveIn.placement = 0.25;  // Center at 5 s: the segment lies on [0, 10 s)
        moveIn.shape.kind = ShapeKind::Piece;
        moveIn.shape.points = {ShapePoint{0.0, 0.0}, ShapePoint{0.6, 0.0}, ShapePoint{1.0, 1.0}};
        moveIn.shape.sanitize();
        REQUIRE(moveIn.shape.points.size() == 3);
        CHECK(moveIn.shape.points.front().y == doctest::Approx(0.0));  // `sanitize` leaves the end at the bottom
        late.pieces.push_back(moveIn);
        late.out.durationMs = 2000;
        CHECK(late.levelAt(0) == doctest::Approx(0.0));      // the clip is running, invisible
        CHECK(late.levelAt(3000) == doctest::Approx(0.0));
        CHECK(late.levelAt(6000) == doctest::Approx(0.0));
        CHECK(late.levelAt(8000) == doctest::Approx(0.5));   // fade in later
        CHECK(late.levelAt(10000) == doctest::Approx(1.0));
        CHECK(late.levelAt(15000) == doctest::Approx(1.0));  // stay up
        CHECK(late.levelAt(19000) == doctest::Approx(0.5));  // the fade-out as usual
        // the file carries the shape unchanged
        Composition withLate;
        withLate.channels.push_back(visualChannel(QStringLiteral("CH1"), {late}));
        Composition loaded;
        REQUIRE(fromJson(asJson(withLate), loaded));
        REQUIRE(loaded.channels[0].clips.size() == 1);
        CHECK(loaded.channels[0].clips[0].levelAt(3000) == doctest::Approx(0.0));
        CHECK(loaded.channels[0].clips[0].levelAt(8000) == doctest::Approx(0.5));
    }

    TEST_CASE("C1b Model: sanitize — sorts; resolves overlap in the channel; reports it; length")
    {
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"),
                                        {clip(QStringLiteral("b.lvfx"), 3000, 6000),
                                         clip(QStringLiteral("a.lvfx"), 0, 4000),
                                         clip(QStringLiteral("c.lvfx"), 9000, 9000)}));
        k.channels[0].clips[0].baseLevel = 2.0;
        k.channels[0].clips[0].in.durationMs = -5;
        k.channels[0].clips[0].out.durationMs = 9999;  // longer than the clip: stays as set
        k.channels[0].clips[0].pieces = {ClipSegment{3.0, -100, false, LevelShape{}}};
        QStringList report;
        k.sanitize(&report);
        const auto& v = k.channels[0].clips;
        REQUIRE(v.size() == 3);
        CHECK(v[0].file == QStringLiteral("a.lvfx"));  // sorted by start
        CHECK(v[1].file == QStringLiteral("b.lvfx"));
        CHECK(v[1].startMs == 4000);                    // starts where a ends
        CHECK(v[1].endMs == 6000);
        CHECK(v[2].endMs == 10000);                    // without a length: one second
        CHECK(v[1].baseLevel == doctest::Approx(1.0));  // clamped
        CHECK(v[1].in.durationMs == 0);
        CHECK(v[1].out.durationMs == 9999);
        REQUIRE(v[1].pieces.size() == 1);
        CHECK(v[1].pieces[0].placement == doctest::Approx(1.0));
        CHECK(v[1].pieces[0].extentMs == 0);
        CHECK(v[1].pieces[0].shape.kind == ShapeKind::Piece);
        CHECK(v[1].pieces[0].shape.points.size() == 2);  // an empty shape gets its ends
        CHECK(report.size() == 2);
        CHECK(k.length() == 10000);                     // End of the last clip
        k.lengthMs = 60000;
        CHECK(k.length() == 60000);
    }

    TEST_CASE("Loop S99 Model: overlap; round trip; the second position; fade of the whole composition — and the file")
    {
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(QStringLiteral("a.lvfx"), 0, 60000)}));
        // Default: nothing overlaps, nothing fades
        CHECK(k.overlap() == 0);
        CHECK(k.roundTripMs() == 60000);
        CHECK(k.endPositionFor(0) == -1);
        CHECK(k.fadeAt(0) == doctest::Approx(1.0));
        CHECK(k.fadeAt(60000) == doctest::Approx(1.0));
        CHECK(k.songsOverlap);
        CHECK_FALSE(k.visualsOverlap);
        // without the values the file looks as before
        CHECK_FALSE(asJson(k).contains(QStringLiteral("loop")));
        CHECK_FALSE(asJson(k).contains(QStringLiteral("fade")));

        // 10 s overlap: the cycle is 50 s; the first 10 s run together with the last 10 s
        k.overlapMs = 10000;
        CHECK(k.overlap() == 10000);
        CHECK(k.roundTripMs() == 50000);
        CHECK(k.endPositionFor(0) == 50000);
        CHECK(k.endPositionFor(9999) == 59999);
        CHECK(k.endPositionFor(10000) == -1);  // after the front window
        CHECK(k.endPositionFor(-1) == -1);
        // more than half the length has no effect: the windows touch, they never cross —
        // the value that was set stays
        k.overlapMs = 45000;
        CHECK(k.overlap() == 30000);
        CHECK(k.roundTripMs() == 30000);
        CHECK(k.endPositionFor(29999) == 59999);
        CHECK(k.overlapMs == 45000);
        // a fixed end counts as the length
        k.lengthMs = 100000;
        CHECK(k.overlap() == 45000);
        CHECK(k.roundTripMs() == 55000);
        k.lengthMs = 0;

        // Fade of the whole composition: linear, up at the start, down at the end
        k.fadeInMs = 4000;
        k.fadeOutMs = 8000;
        CHECK(k.fadeAt(0) == doctest::Approx(0.0));
        CHECK(k.fadeAt(1000) == doctest::Approx(0.25));
        CHECK(k.fadeAt(4000) == doctest::Approx(1.0));
        CHECK(k.fadeAt(30000) == doctest::Approx(1.0));
        CHECK(k.fadeAt(52000) == doctest::Approx(1.0));
        CHECK(k.fadeAt(56000) == doctest::Approx(0.5));
        CHECK(k.fadeAt(60000) == doctest::Approx(0.0));
        // if they overlap, they share the room as on a clip (S100; until S99 the
        // smaller value applied): each gets half the length
        k.fadeInMs = 60000;
        k.fadeOutMs = 60000;
        CHECK(k.fadeAt(15000) == doctest::Approx(0.5));
        CHECK(k.fadeAt(45000) == doctest::Approx(0.5));
        CHECK(k.fadeAt(30000) == doctest::Approx(1.0));

        // the file carries all five values, and nonsense is sanitized
        k.overlapMs = 7000;
        k.fadeInMs = 1500;
        k.fadeOutMs = 2500;
        k.songsOverlap = false;
        k.visualsOverlap = true;
        const QJsonObject json = asJson(k);
        CHECK(json.value(QStringLiteral("loop")).toObject().value(QStringLiteral("overlap")).toDouble() == 7000);
        Composition g;
        REQUIRE(fromJson(json, g));
        CHECK(g.overlapMs == 7000);
        CHECK(g.fadeInMs == 1500);
        CHECK(g.fadeOutMs == 2500);
        CHECK_FALSE(g.songsOverlap);
        CHECK(g.visualsOverlap);
        CHECK(asJson(k) == asJson(g));
        Composition h = k;
        h.overlapMs = 7001;
        CHECK_FALSE(asJson(k) == asJson(h));  // a change counts for undo (`same` compares the JSON)
        h.overlapMs = -5;
        h.fadeInMs = -1;
        h.fadeOutMs = -1;
        h.sanitize();
        CHECK(h.overlapMs == 0);
        CHECK(h.fadeInMs == 0);
        CHECK(h.fadeOutMs == 0);
    }

    TEST_CASE("Channel colors S100 Model: two series and the color belongs to the channel — and the file")
    {
        // a new channel gets the next free color of the series of its kind:
        // image cool, audio warm (decision Patrik K1 b)
        Composition k;
        REQUIRE(insertChannel(k) == 0);
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertChannel(k) == 2);
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 3);
        CHECK(k.channels[0].color == seriesColor(ChannelKind::Visual, 0));
        CHECK(k.channels[1].color == seriesColor(ChannelKind::Audio, 0));
        CHECK(k.channels[2].color == seriesColor(ChannelKind::Visual, 1));
        CHECK(k.channels[3].color == seriesColor(ChannelKind::Audio, 1));
        CHECK(k.channels[0].color == 0x5785A5);  // CH1 as before
        CHECK(k.channels[1].color == 0x967855);  // the shade of all audio clips until S99
        // every color of a series is different, and the series share none
        for (int a = 0; a < kSeriesColors; ++a)
        {
            for (int b = 0; b < kSeriesColors; ++b)
            {
                if (a != b) CHECK(seriesColor(ChannelKind::Visual, a) != seriesColor(ChannelKind::Visual, b));
                if (a != b) CHECK(seriesColor(ChannelKind::Audio, a) != seriesColor(ChannelKind::Audio, b));
                CHECK(seriesColor(ChannelKind::Visual, a) != seriesColor(ChannelKind::Audio, b));
            }
        }
        CHECK(seriesColor(ChannelKind::Visual, kSeriesColors) == seriesColor(ChannelKind::Visual, 0));  // wraps around

        // the color belongs to the channel: if the first one is deleted, the others keep theirs
        const std::int32_t secondImage = k.channels[2].color;
        REQUIRE(deleteChannel(k, 0));
        CHECK(k.channels[1].color == secondImage);
        CHECK(k.colorOf(1) == secondImage);
        // and a new one gets the one that became free
        const int fresh = insertChannel(k);
        CHECK(k.channels[static_cast<std::size_t>(fresh)].color == seriesColor(ChannelKind::Visual, 0));

        // the file carries the color as "#rrggbb"
        k.channels[0].color = 0x0A1B2C;
        const QJsonObject json = asJson(k);
        CHECK(json.value(QStringLiteral("channels")).toArray().at(0).toObject().value(QStringLiteral("color")).toString() ==
              QStringLiteral("#0a1b2c"));
        Composition g;
        REQUIRE(fromJson(json, g));
        CHECK(g.channels[0].color == 0x0A1B2C);
        CHECK(asJson(g) == json);

        // a file without colors (until S99): none assigned — drawing goes by the slot
        // among the channels of the kind, and `assignColors` writes down exactly that
        Composition old;
        old.channels.push_back(visualChannel(QStringLiteral("CH1"), {}));
        old.channels.push_back(visualChannel(QStringLiteral("CH2"), {}));
        Channel tone;
        tone.kind = ChannelKind::Audio;
        tone.name = QStringLiteral("A1");
        old.channels.push_back(tone);
        CHECK_FALSE(asJson(old).value(QStringLiteral("channels")).toArray().at(0).toObject().contains(
            QStringLiteral("color")));
        Composition loaded;
        REQUIRE(fromJson(asJson(old), loaded));
        CHECK(loaded.channels[0].color == -1);
        CHECK(loaded.colorOf(0) == seriesColor(ChannelKind::Visual, 0));
        CHECK(loaded.colorOf(1) == seriesColor(ChannelKind::Visual, 1));
        CHECK(loaded.colorOf(2) == seriesColor(ChannelKind::Audio, 0));
        loaded.assignColors();
        CHECK(loaded.channels[0].color == seriesColor(ChannelKind::Visual, 0));
        CHECK(loaded.channels[1].color == seriesColor(ChannelKind::Visual, 1));
        CHECK(loaded.channels[2].color == seriesColor(ChannelKind::Audio, 0));
        // a color that is set stays
        loaded.channels[1].color = 0x123456;
        loaded.assignColors();
        CHECK(loaded.channels[1].color == 0x123456);
    }

    TEST_CASE("Moving channels S100 Model: the order is the mixing order — slots; colors; file")
    {
        Composition k;
        for (const char* name : {"CH1", "A1", "CH2", "CH3"})
            (void)insertChannel(k, QString::fromLatin1(name),
                                name[0] == 'A' ? ChannelKind::Audio : ChannelKind::Visual);
        const auto names = [&k] {
            QStringList all;
            for (const Channel& channel : k.channels) all << channel.name;
            return all.join(QLatin1Char(' '));
        };
        const std::int32_t colorCh1 = k.channels[0].color;
        // downward: those in between move up
        REQUIRE(moveChannel(k, 0, 2));
        CHECK(names() == QStringLiteral("A1 CH2 CH1 CH3"));
        CHECK(k.channels[2].color == colorCh1);  // the color goes with the channel
        CHECK(slotAfterMove(0, 0, 2) == 2);
        CHECK(slotAfterMove(1, 0, 2) == 0);
        CHECK(slotAfterMove(2, 0, 2) == 1);
        CHECK(slotAfterMove(3, 0, 2) == 3);
        // upward
        REQUIRE(moveChannel(k, 3, 0));
        CHECK(names() == QStringLiteral("CH3 A1 CH2 CH1"));
        CHECK(slotAfterMove(3, 3, 0) == 0);
        CHECK(slotAfterMove(0, 3, 0) == 1);
        CHECK(slotAfterMove(2, 3, 0) == 3);
        CHECK(slotAfterMove(-1, 3, 0) == -1);  // no selection stays none
        // what does not exist changes nothing
        CHECK_FALSE(moveChannel(k, 1, 1));
        CHECK_FALSE(moveChannel(k, -1, 2));
        CHECK_FALSE(moveChannel(k, 0, 4));
        CHECK(names() == QStringLiteral("CH3 A1 CH2 CH1"));
        // the file carries the new order — it is the stack of the image channels, bottom first
        Composition g;
        REQUIRE(fromJson(asJson(k), g));
        REQUIRE(g.channels.size() == 4);
        CHECK(g.channels[0].name == QStringLiteral("CH3"));
        CHECK(g.channels[3].name == QStringLiteral("CH1"));
        CHECK(g.channels[3].color == colorCh1);

        // arrange by kind (decision Patrik S1 a): the order within a kind stays —
        // the stack of the image channels (CH3, CH2, CH1) does not change
        (void)insertChannel(k, QStringLiteral("A2"), ChannelKind::Audio);  // CH3 A1 CH2 CH1 A2
        CHECK_FALSE(isSortedByKind(k, true));
        CHECK_FALSE(isSortedByKind(k, false));
        const std::vector<int> imageFirst = sortByKind(k, true);
        CHECK(names() == QStringLiteral("CH3 CH2 CH1 A1 A2"));
        CHECK(imageFirst == std::vector<int>{0, 3, 1, 2, 4});  // per old slot the new one
        CHECK(isSortedByKind(k, true));
        CHECK(sortByKind(k, true).empty());  // was so already
        const std::vector<int> audioFirst = sortByKind(k, false);
        CHECK(names() == QStringLiteral("A1 A2 CH3 CH2 CH1"));
        CHECK(audioFirst == std::vector<int>{2, 3, 4, 0, 1});
        CHECK(isSortedByKind(k, false));
        // only one kind: is already right in both directions
        Composition imageOnly = newComposition();
        (void)insertChannel(imageOnly);
        CHECK(isSortedByKind(imageOnly, true));
        CHECK(isSortedByKind(imageOnly, false));
    }

    TEST_CASE("Curve of the composition S100 Model: fades with shape; base level; segments at a fixed time — and the file")
    {
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(QStringLiteral("a.lvfx"), 0, 60000)}));
        CHECK_FALSE(k.hasCurve());
        CHECK_FALSE(asJson(k).contains(QStringLiteral("level")));

        // a fade with a shape: the same value as the fade of a clip
        k.fadeInMs = 4000;
        k.fadeInShape = simpleFade(CurveShape::SCurve);
        Clip comparison = clip(QStringLiteral("a.lvfx"), 0, 60000);
        comparison.setFades(4000, 0, CurveShape::SCurve);
        CHECK(k.hasCurve());
        CHECK(k.fadeAt(0) == doctest::Approx(0.0));
        CHECK(k.fadeAt(1000) == doctest::Approx(comparison.levelAt(1000)));
        CHECK(k.fadeAt(1000) < 0.25);  // no longer linear
        CHECK(k.fadeAt(2000) == doctest::Approx(0.5));
        CHECK(k.fadeAt(4000) == doctest::Approx(1.0));

        // the base level applies between the parts, the fade runs up to it
        k.baseLevel = 0.8;
        CHECK(k.fadeAt(30000) == doctest::Approx(0.8));
        CHECK(k.fadeAt(2000) == doctest::Approx(0.4));

        // a segment at a fixed time: dip around 30 s, 10 s wide — down to zero in the middle
        TotalSegment dipAt30;
        dipAt30.centerMs = 30000;
        dipAt30.extentMs = 10000;
        k.totalSegments.push_back(dipAt30);
        CHECK(k.fadeAt(24999) == doctest::Approx(0.8));
        CHECK(k.fadeAt(30000) == doctest::Approx(0.0));
        CHECK(k.fadeAt(35001) == doctest::Approx(0.8));
        // flipped, it raises from the base level to full
        k.totalSegments[0].flipped = true;
        CHECK(k.fadeAt(30000) == doctest::Approx(1.0));
        k.totalSegments[0].flipped = false;

        // the length changes: the segment stays at its position (F7-1 a)
        k.channels[0].clips.push_back(clip(QStringLiteral("b.lvfx"), 60000, 180000));
        CHECK(k.length() == 180000);
        CHECK(k.fadeAt(30000) == doctest::Approx(0.0));
        CHECK(k.fadeAt(90000) == doctest::Approx(0.8));  // that is where it would lie as a share
        // shorter than its position: it has no effect — and stays saved
        k.channels[0].clips.pop_back();
        k.channels[0].clips[0].endMs = 20000;
        CHECK(k.length() == 20000);
        CHECK(k.fadeAt(10000) == doctest::Approx(0.8));
        CHECK(k.fadeAt(19999) == doctest::Approx(0.8));
        REQUIRE(k.totalSegments.size() == 1);
        std::vector<int> origin;
        CHECK(k.curveAsClip(&origin).pieces.empty());
        CHECK(origin.empty());
        // if it gets longer again, it is back
        k.channels[0].clips[0].endMs = 60000;
        CHECK(k.fadeAt(30000) == doctest::Approx(0.0));

        // as a clip and back: nothing changes — a segment after the end stays too
        TotalSegment back;
        back.centerMs = 90000;
        back.extentMs = 4000;
        k.totalSegments.push_back(back);
        const Clip asClip = k.curveAsClip(&origin);
        CHECK(asClip.durationMs() == 60000);
        REQUIRE(asClip.pieces.size() == 1);
        REQUIRE(origin.size() == 1);
        CHECK(origin[0] == 0);
        CHECK(asClip.pieces[0].placement == doctest::Approx(0.5));
        Composition restored = k;
        restored.setCurveFromClip(asClip);
        CHECK(restored.totalSegments.size() == 2);
        for (const std::int64_t position : {0, 1000, 2000, 27000, 30000, 33000, 59000})
            CHECK(restored.fadeAt(position) == doctest::Approx(k.fadeAt(position)));
        // edited: the segment moved to three quarters in the clip = 45 s
        Clip edited = asClip;
        edited.pieces[0].placement = 0.75;
        edited.baseLevel = 1.0;
        restored.setCurveFromClip(edited);
        CHECK(restored.baseLevel == doctest::Approx(1.0));
        CHECK(restored.fadeAt(45000) == doctest::Approx(0.0));
        CHECK(restored.fadeAt(30000) == doctest::Approx(1.0));
        // moved all the way to the end: the center stays before the end, the segment does not disappear
        edited.pieces[0].placement = 1.0;
        restored.setCurveFromClip(edited);
        CHECK(restored.curveAsClip().pieces.size() == 1);

        // the file: shapes, base level and segments (as a fixed time), round trip
        k.fadeOutMs = 8000;
        const QJsonObject json = asJson(k);
        const QJsonObject fade = json.value(QStringLiteral("fade")).toObject();
        CHECK(fade.contains(QStringLiteral("inShape")));
        CHECK_FALSE(fade.contains(QStringLiteral("outShape")));  // linear: as before
        const QJsonObject level = json.value(QStringLiteral("level")).toObject();
        CHECK(level.value(QStringLiteral("base")).toDouble() == doctest::Approx(0.8));
        REQUIRE(level.value(QStringLiteral("shapes")).toArray().size() == 2);
        CHECK(level.value(QStringLiteral("shapes")).toArray().at(0).toObject().value(QStringLiteral("at")).toDouble() ==
              30000);
        Composition g;
        REQUIRE(fromJson(json, g));
        CHECK(asJson(g) == json);
        for (const std::int64_t position : {0, 1000, 30000, 56000, 60000})
            CHECK(g.fadeAt(position) == doctest::Approx(k.fadeAt(position)));

        // a file from S99 (durations only): linear fades, no base level, no segments
        QJsonObject old = asJson(Composition{});
        QJsonObject durationsOnly;
        durationsOnly.insert(QStringLiteral("in"), 4000.0);
        durationsOnly.insert(QStringLiteral("out"), 8000.0);
        old.insert(QStringLiteral("fade"), durationsOnly);
        Composition a;
        REQUIRE(fromJson(old, a));
        CHECK(a.fadeInMs == 4000);
        CHECK(same(a.fadeInShape, simpleFade()));
        CHECK(a.baseLevel == doctest::Approx(1.0));
        CHECK(a.totalSegments.empty());

        // Nonsense is sanitized
        Composition u = k;
        u.baseLevel = 3.0;
        u.totalSegments[0].centerMs = -5;
        u.totalSegments[0].extentMs = -5;
        u.sanitize();
        CHECK(u.baseLevel == doctest::Approx(1.0));
        CHECK(u.totalSegments[0].centerMs == 0);
        CHECK(u.totalSegments[0].extentMs == 0);
    }

    TEST_CASE("Visual and Audio master S101 Model: one curve each only for the image and only for the audio times MASTER — and the file")
    {
        Composition k;
        k.lengthMs = 60000;
        // without curves: exactly 1 — image and audio as before
        CHECK(k.visualLevelAt(30000) == 1.0);
        CHECK(k.audioLevelAt(30000) == 1.0);
        CHECK_FALSE(k.hasCurve(MasterKind::Image));
        CHECK_FALSE(k.hasCurve(MasterKind::Audio));

        // the audio master at half base level: only the audio
        k.audioCurve.baseLevel = 0.5;
        CHECK(k.audioLevelAt(30000) == doctest::Approx(0.5));
        CHECK(k.visualLevelAt(30000) == 1.0);
        CHECK(k.fadeAt(30000) == 1.0);
        CHECK(k.hasCurve(MasterKind::Audio));
        CHECK_FALSE(k.hasCurve());  // the curve of the composition (MASTER) is a different one

        // the visual master fades in over 4 s: only the image
        k.visualCurve.fadeInMs = 4000;
        CHECK(k.visualLevelAt(1000) == doctest::Approx(0.25));
        CHECK(k.audioLevelAt(1000) == doctest::Approx(0.5));

        // MASTER added: multiplied, like clip times MASTER
        k.baseLevel = 0.8;
        CHECK(k.visualLevelAt(1000) == doctest::Approx(0.2));
        CHECK(k.visualLevelAt(30000) == doctest::Approx(0.8));
        CHECK(k.audioLevelAt(30000) == doctest::Approx(0.4));

        // a segment in the audio master at a fixed time (a planned announcement): the audio is gone there
        TotalSegment announcement;
        announcement.centerMs = 30000;
        announcement.extentMs = 10000;
        k.audioCurve.pieces.push_back(announcement);
        CHECK(k.audioLevelAt(30000) == doctest::Approx(0.0));
        CHECK(k.audioLevelAt(20000) == doctest::Approx(0.4));
        CHECK(k.visualLevelAt(30000) == doctest::Approx(0.8));

        // as a clip and back — like the curve of the composition, but into its own curve
        std::vector<int> origin;
        Clip asClip = k.curveAsClip(&origin, MasterKind::Audio);
        CHECK(asClip.durationMs() == 60000);
        CHECK(asClip.baseLevel == doctest::Approx(0.5));
        REQUIRE(asClip.pieces.size() == 1);
        CHECK(asClip.pieces[0].placement == doctest::Approx(0.5));
        asClip.pieces[0].placement = 0.75;
        Composition restored = k;
        restored.setCurveFromClip(asClip, MasterKind::Audio);
        REQUIRE(restored.audioCurve.pieces.size() == 1);
        CHECK(restored.audioCurve.pieces[0].centerMs == 45000);
        CHECK(restored.totalSegments.empty());  // MASTER and VISUAL stay
        CHECK(restored.baseLevel == doctest::Approx(0.8));
        CHECK(restored.visualCurve.fadeInMs == 4000);
        CHECK(k.curveAsClip(nullptr, MasterKind::Image).in.durationMs == 4000);

        // the karaoke curve (decision Patrik KS1: a) stands on its own: neither MASTER nor
        // VISUAL take the lyrics along, and it leaves image and audio alone
        CHECK(k.karaokeLevelAt(1000) == 1.0);
        CHECK_FALSE(k.hasCurve(MasterKind::Karaoke));
        k.karaokeCurve.fadeOutMs = 10000;
        CHECK(k.karaokeLevelAt(55000) == doctest::Approx(0.5));
        CHECK(k.karaokeLevelAt(30000) == doctest::Approx(1.0));  // not times MASTER (0.8)
        CHECK(k.visualLevelAt(55000) == doctest::Approx(0.8));
        CHECK(k.curveAsClip(nullptr, MasterKind::Karaoke).out.durationMs == 10000);
        CHECK(asJson(k).value(QStringLiteral("karaokeMaster")).toObject().value(QStringLiteral("out")).toDouble() ==
              10000);
        CHECK_FALSE(asJson(Composition{}).contains(QStringLiteral("karaokeMaster")));

        // the file: one object each, round trip
        const QJsonObject json = asJson(k);
        const QJsonObject image = json.value(QStringLiteral("visualMaster")).toObject();
        const QJsonObject tone = json.value(QStringLiteral("audioMaster")).toObject();
        CHECK(image.value(QStringLiteral("in")).toDouble() == 4000);
        CHECK_FALSE(image.contains(QStringLiteral("inShape")));  // linear: not written
        CHECK_FALSE(image.contains(QStringLiteral("base")));
        CHECK(tone.value(QStringLiteral("base")).toDouble() == doctest::Approx(0.5));
        REQUIRE(tone.value(QStringLiteral("shapes")).toArray().size() == 1);
        CHECK(tone.value(QStringLiteral("shapes")).toArray().at(0).toObject().value(QStringLiteral("at")).toDouble() ==
              30000);
        Composition loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(asJson(loaded) == json);
        for (const std::int64_t position : {0, 1000, 20000, 30000, 59000})
        {
            CHECK(loaded.visualLevelAt(position) == doctest::Approx(k.visualLevelAt(position)));
            CHECK(loaded.audioLevelAt(position) == doctest::Approx(k.audioLevelAt(position)));
        }

        // without the two curves the file looks as before — and such a file is read without them
        const QJsonObject without = asJson(Composition{});
        CHECK_FALSE(without.contains(QStringLiteral("visualMaster")));
        CHECK_FALSE(without.contains(QStringLiteral("audioMaster")));
        Composition old;
        REQUIRE(fromJson(without, old));
        CHECK_FALSE(old.hasCurve(MasterKind::Image));
        CHECK_FALSE(old.hasCurve(MasterKind::Audio));

        // Nonsense is sanitized
        Composition u = k;
        u.audioCurve.baseLevel = 3.0;
        u.audioCurve.pieces[0].centerMs = -5;
        u.visualCurve.fadeInMs = -1;
        u.sanitize();
        CHECK(u.audioCurve.baseLevel == doctest::Approx(1.0));
        CHECK(u.audioCurve.pieces[0].centerMs == 0);
        CHECK(u.visualCurve.fadeInMs == 0);
    }

    TEST_CASE("C1b File: .lvcomp — round trip of all fields; relative paths; missing file reported")
    {
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        REQUIRE(QDir(dir.path()).mkdir(QStringLiteral("presets")));
        const QString inner = dir.filePath(QStringLiteral("presets/Innen.lvfx"));
        {
            QFile f(inner);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write("{}");
        }
        const QString outer = QDir::cleanPath(QDir::tempPath() + QStringLiteral("/gibt-es-nicht/Aussen.avs"));

        Composition k;
        k.lengthMs = 120000;
        k.gridSeconds = 0.5;
        VisualClip a = clip(inner, 1000, 9000, MixMode::Additive);
        a.baseLevel = 0.75;
        a.in = {2000, simpleFade(CurveShape::SCurve)};
        a.out = {12000, simpleFade(CurveShape::Hold)};  // longer than the clip: stays that way in the file
        a.pieces = {ClipSegment{0.25, 1500, true, dip()}};
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {a}));
        Channel two = visualChannel(QStringLiteral("CH2"), {clip(outer, 5000, 7000, MixMode::Xor)});
        two.on = false;
        k.channels.push_back(two);
        Channel audio;
        audio.kind = ChannelKind::Audio;
        audio.name = QStringLiteral("Audio");
        // an audio clip (C5): start and end like an image clip, plus song start, song length and level curve
        Clip song = clip(inner, 2000, 62000);
        song.onsetMs = 15000;
        song.sourceMs = 200000;
        song.out = {4000, simpleFade(CurveShape::EaseOut)};
        audio.clips.push_back(song);
        k.channels.push_back(audio);

        const QString filePath = dir.filePath(QStringLiteral("Programm.lvcomp"));
        REQUIRE(saveComposition(k, filePath));

        // in the file: relative below it, absolute outside
        QFile f(filePath);
        REQUIRE(f.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        CHECK(root.value(QStringLiteral("format")).toString() == QStringLiteral("lumiviz-composition"));
        const QJsonArray channels = root.value(QStringLiteral("channels")).toArray();
        REQUIRE(channels.size() == 3);
        CHECK(channels[0].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                  .value(QStringLiteral("file")).toString() == QStringLiteral("presets/Innen.lvfx"));
        CHECK(QFileInfo(channels[1].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                            .value(QStringLiteral("file")).toString()).isAbsolute());

        Composition g;
        QStringList report;
        REQUIRE(loadComposition(filePath, g, &report));
        CHECK(g.lengthMs == 120000);
        CHECK(g.gridSeconds == doctest::Approx(0.5));
        REQUIRE(g.channels.size() == 3);
        REQUIRE(g.channels[0].clips.size() == 1);
        const VisualClip& ga = g.channels[0].clips[0];
        CHECK(QFileInfo(ga.file) == QFileInfo(inner));
        CHECK(ga.startMs == 1000);
        CHECK(ga.endMs == 9000);
        CHECK(ga.mixMode == MixMode::Additive);
        CHECK(ga.baseLevel == doctest::Approx(0.75));
        CHECK(ga.in.durationMs == 2000);
        CHECK(ga.in.shape.points.front().shape == CurveShape::SCurve);
        CHECK(ga.out.durationMs == 12000);  // the duration that was set, not the compressed one
        CHECK(ga.out.shape.points.front().shape == CurveShape::Hold);
        REQUIRE(ga.pieces.size() == 1);
        CHECK(ga.pieces[0].placement == doctest::Approx(0.25));
        CHECK(ga.pieces[0].extentMs == 1500);
        CHECK(ga.pieces[0].flipped);
        CHECK(same(ga.pieces[0].shape, dip()));
        CHECK_FALSE(g.channels[1].on);
        CHECK(g.channels[1].clips[0].mixMode == MixMode::Xor);
        CHECK(QFileInfo(g.channels[1].clips[0].file) == QFileInfo(outer));
        CHECK(g.channels[2].kind == ChannelKind::Audio);
        REQUIRE(g.channels[2].clips.size() == 1);
        CHECK(g.channels[2].clips[0].startMs == 2000);
        CHECK(g.channels[2].clips[0].endMs == 62000);
        CHECK(g.channels[2].clips[0].onsetMs == 15000);
        CHECK(g.channels[2].clips[0].sourceMs == 200000);
        CHECK(g.channels[2].clips[0].out.durationMs == 4000);
        CHECK(g.channels[2].clips[0].out.shape.points.front().shape == CurveShape::EaseOut);
        CHECK(g.channels[2].clips[0].songPosition(1000) == 16000);
        // song start and song length exist only for audio — for an image they are not in the file
        CHECK(channels[2].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                  .contains(QStringLiteral("offset")));
        CHECK_FALSE(channels[0].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                        .contains(QStringLiteral("offset")));
        CHECK_FALSE(channels[2].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                        .contains(QStringLiteral("blend")));
        // the missing file is reported, the clip stays
        REQUIRE(report.size() == 1);
        CHECK(report[0].contains(QStringLiteral("Aussen.avs")));

        // anything else is not a composition
        Composition h;
        CHECK_FALSE(fromJson(QJsonObject{{QStringLiteral("format"), QStringLiteral("anders")}}, h));
        CHECK_FALSE(loadComposition(dir.filePath(QStringLiteral("fehlt.lvcomp")), h));
    }

    TEST_CASE("C1b Clock: start; stop; jump; end — time runs only while it is running")
    {
        std::int64_t now = 500000;  // the time source of the test
        Clock clock([&now] { return now; });
        CHECK_FALSE(clock.running());
        CHECK(clock.positionMs() == 0);
        now += 3000;
        CHECK(clock.positionMs() == 0);  // stopped

        clock.start();
        CHECK(clock.running());
        now += 1500;
        CHECK(clock.positionMs() == 1500);
        clock.stop();
        now += 9000;
        CHECK(clock.positionMs() == 1500);  // the position stays while paused

        clock.jumpTo(10000);  // Jump while stopped
        CHECK(clock.positionMs() == 10000);
        CHECK_FALSE(clock.running());
        clock.start();
        now += 250;
        CHECK(clock.positionMs() == 10250);
        clock.jumpTo(2000);  // Jump while running: continues from there
        CHECK(clock.running());
        now += 100;
        CHECK(clock.positionMs() == 2100);
        clock.jumpTo(-50);
        CHECK(clock.positionMs() == 0);

        // End: the clock stops there; a new start begins from the front
        clock.setLengthMs(5000);
        now += 4000;
        CHECK(clock.positionMs() == 4000);
        CHECK(clock.running());
        now += 4000;
        CHECK(clock.positionMs() == 5000);
        CHECK_FALSE(clock.running());
        clock.start();
        CHECK(clock.running());
        now += 300;
        CHECK(clock.positionMs() == 300);
        clock.jumpTo(99999);
        CHECK(clock.positionMs() == 5000);
        clock.toStart();
        CHECK(clock.positionMs() == 0);

        Clock wallClock;  // the default time source: stopped until it is started
        CHECK(wallClock.positionMs() == 0);
    }

    TEST_CASE("Loop S99 Clock: with overlap a round trip is shorter and inside the window two positions run")
    {
        std::int64_t now = 1000;
        Clock clock([&now] { return now; });
        clock.setLengthMs(60000);
        clock.setOverlapMs(10000);
        CHECK(clock.overlapMs() == 10000);
        CHECK(clock.roundTripMs() == 50000);

        // without the loop the overlap has no effect: the clock runs to the end and stops
        clock.start();
        now += 55000;
        CHECK(clock.positionMs() == 55000);
        CHECK(clock.secondPositionMs() == -1);
        now += 10000;
        CHECK(clock.positionMs() == 60000);
        CHECK_FALSE(clock.running());
        clock.stop();
        clock.toStart();

        // Loop: the first round has no end yet that plays into it
        clock.setLoop(true);
        clock.start();
        now += 4000;
        CHECK(clock.positionMs() == 4000);
        CHECK(clock.secondPositionMs() == -1);
        CHECK_FALSE(clock.wrapped());
        // after 50 s the start begins — the end keeps running beside it
        now += 46000;
        CHECK(clock.positionMs() == 0);
        CHECK(clock.secondPositionMs() == 50000);
        CHECK(clock.wrapped());
        now += 9999;
        CHECK(clock.positionMs() == 9999);
        CHECK(clock.secondPositionMs() == 59999);
        // after the window only one position again
        now += 1;
        CHECK(clock.positionMs() == 10000);
        CHECK(clock.secondPositionMs() == -1);
        // the next round wraps after 50 s again
        now += 43000;  // 53000 → 3000 in the window
        CHECK(clock.positionMs() == 3000);
        CHECK(clock.secondPositionMs() == 53000);
        CHECK(clock.running());

        // Pausing in the window: both positions stay — and continue together after Play
        clock.stop();
        now += 7000;
        CHECK(clock.positionMs() == 3000);
        CHECK(clock.secondPositionMs() == 53000);
        CHECK(clock.returnMs() == 53000);
        clock.start();
        now += 2000;
        CHECK(clock.positionMs() == 5000);
        CHECK(clock.secondPositionMs() == 55000);

        // a jump into the front window: no end that plays into it
        clock.jumpTo(2000);
        CHECK(clock.positionMs() == 2000);
        CHECK(clock.secondPositionMs() == -1);
        // a jump into the rear window: both
        clock.jumpTo(56000);
        CHECK(clock.positionMs() == 6000);
        CHECK(clock.secondPositionMs() == 56000);
        // a jump in between: one
        clock.jumpTo(30000);
        CHECK(clock.positionMs() == 30000);
        CHECK(clock.secondPositionMs() == -1);

        // Loop off in the window: the composition plays out its end and stops
        clock.jumpTo(57000);
        CHECK(clock.positionMs() == 7000);
        clock.setLoop(false);
        CHECK(clock.running());
        CHECK(clock.positionMs() == 57000);
        CHECK(clock.secondPositionMs() == -1);
        now += 5000;
        CHECK(clock.positionMs() == 60000);
        CHECK_FALSE(clock.running());

        // Loop on in the rear range: the start is added
        clock.stop();
        clock.jumpTo(52000);
        clock.setLoop(true);
        CHECK_FALSE(clock.running());
        CHECK(clock.positionMs() == 2000);
        CHECK(clock.secondPositionMs() == 52000);

        // change the overlap in the window: the rear position stays
        clock.setOverlapMs(20000);  // Cycle 40 s
        CHECK(clock.roundTripMs() == 40000);
        CHECK(clock.secondPositionMs() == 52000);
        CHECK(clock.positionMs() == 12000);
        // more than half the length has no effect
        clock.setOverlapMs(45000);
        CHECK(clock.overlapMs() == 30000);
        CHECK(clock.roundTripMs() == 30000);
        // without overlap everything is as before
        clock.setOverlapMs(0);
        CHECK(clock.roundTripMs() == 60000);
        CHECK(clock.positionMs() == 52000);
        CHECK(clock.secondPositionMs() == -1);
    }

    TEST_CASE("C2b Clock: in the loop it starts over at the end — and holds again when the loop is off")
    {
        std::int64_t now = 70000;
        Clock clock([&now] { return now; });
        clock.setLengthMs(5000);
        clock.setLoop(true);
        CHECK(clock.loop());
        CHECK_FALSE(clock.running());  // the loop starts nothing

        clock.start();
        now += 4000;
        CHECK(clock.positionMs() == 4000);
        now += 2500;  // past the end: from the front
        CHECK(clock.running());
        CHECK(clock.positionMs() == 1500);
        now += 12000;  // more than two rounds further
        CHECK(clock.running());
        CHECK(clock.positionMs() == 3500);

        // while paused the position of the round stays, not the raw time
        clock.stop();
        now += 9000;
        CHECK(clock.positionMs() == 3500);
        clock.start();
        now += 500;
        CHECK(clock.positionMs() == 4000);

        // Jump while running, then past the end
        clock.jumpTo(4800);
        now += 300;
        CHECK(clock.positionMs() == 100);

        // Loop off in the middle of a later round: the position stays,
        // and at the end the clock stops again
        now += 11000;  // 100 + 11000 = two rounds and 1100
        CHECK(clock.positionMs() == 1100);
        clock.setLoop(false);
        CHECK(clock.running());
        CHECK(clock.positionMs() == 1100);
        now += 2000;
        CHECK(clock.positionMs() == 3100);
        now += 5000;
        CHECK(clock.positionMs() == 5000);
        CHECK_FALSE(clock.running());

        // switch the loop on while stopped at the end: stays stopped; start from the front
        clock.setLoop(true);
        CHECK_FALSE(clock.running());
        CHECK(clock.positionMs() == 5000);
        clock.start();
        now += 200;
        CHECK(clock.positionMs() == 200);

        // without a length there is no end and no loop
        Clock endless([&now] { return now; });
        endless.setLoop(true);
        endless.start();
        now += 123456;
        CHECK(endless.positionMs() == 123456);
        CHECK(endless.running());
    }

    // -------------------------------------------------------------------------
    // Playback (GL)
    // -------------------------------------------------------------------------
    TEST_CASE("C1b GL: at every position the image shows the expected clips with the expected levels — also after a jump")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xC00000);    // 192
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x000080);  // 128
        const QString green = colorPreset(dir, QStringLiteral("Gruen.lvfx"), 0x00FF00);
        const QSize size(64, 64);

        // CH1: red 0–4 s, 1 s in, 1 s out · gap · green 6–8 s
        // CH2: blue 2–5 s additive, holds half level, rises to full in the last second
        Composition k;
        VisualClip cRed = clip(red, 0, 4000);
        cRed.setFades(1000, 1000);
        VisualClip cBlue = clip(blue, 2000, 5000, MixMode::Additive);
        fromOldPoints(cBlue, {{0, 0.5, CurveShape::Linear}, {2000, 0.5, CurveShape::Linear},
                                {3000, 1.0, CurveShape::Linear}});
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {cRed, clip(green, 6000, 8000)}));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"), {cBlue}));

        Playback w;
        w.setComposition(k);
        w.setPreRollMs(0);  // only the image counts here
        const auto at = [&](std::int64_t position) {
            REQUIRE(w.render(position, 1.0f / 60.0f, size));
            return w.mixer().image().pixelColor(32, 32);
        };
        const auto nearest = [](int actual, double target) { return std::abs(actual - target) <= 2.0; };

        struct Expectation
        {
            std::int64_t position;
            double r, g, b;
            int clips;
        };
        const std::vector<Expectation> target = {
            {0, 0, 0, 0, 1},             // Red starts at level 0
            {500, 96, 0, 0, 1},          // half faded in
            {1500, 192, 0, 0, 1},        // full
            {2500, 192, 0, 64, 2},       // + blue additive at half level
            {3500, 96, 0, 64, 2},        // Red fades out, blue holds
            {4500, 0, 0, 96, 1},         // only blue, rising (0.75 of 128)
            {5500, 0, 0, 0, 0},          // Gap: black
            {7000, 0, 255, 0, 1},        // Green
            {8000, 0, 0, 0, 0},          // The end is exclusive
        };
        for (const Expectation& e : target)
        {
            const QColor c = at(e.position);
            CAPTURE(e.position);
            CHECK(nearest(c.red(), e.r));
            CHECK(nearest(c.green(), e.g));
            CHECK(nearest(c.blue(), e.b));
            CHECK(w.mixedClips() == e.clips);
        }
        // --- the same positions in a different order (jumps): the same image
        for (const std::int64_t position : {7000, 500, 4500, 2500, 5500, 1500})
        {
            const auto it = std::find_if(target.begin(), target.end(),
                                         [&](const Expectation& e) { return e.position == position; });
            const QColor c = at(position);
            CAPTURE(position);
            CHECK(nearest(c.red(), it->r));
            CHECK(nearest(c.green(), it->g));
            CHECK(nearest(c.blue(), it->b));
        }

        // --- a channel that is switched off is left out
        Composition without = k;
        without.channels[1].on = false;
        w.setComposition(without);
        const QColor c = at(2500);
        CHECK(nearest(c.red(), 192));
        CHECK(nearest(c.blue(), 0));
        CHECK(w.mixedClips() == 1);

        // --- S101, visual master: acts on the image — the audio master does not
        Composition master = without;
        master.audioCurve.baseLevel = 0.1;  // only the audio
        w.setComposition(master);
        CHECK(nearest(at(2500).red(), 192));
        master.visualCurve.baseLevel = 0.5;
        w.setComposition(master);
        CHECK(nearest(at(2500).red(), 96));
        master.baseLevel = 0.5;  // MASTER added: multiplied
        w.setComposition(master);
        CHECK(nearest(at(2500).red(), 48));
    }

    TEST_CASE("C1b GL: warm-up and unloading — renderers exist only for clips that run or are about to")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString a = colorPreset(dir, QStringLiteral("A.lvfx"), 0xFF0000);
        const QString b = colorPreset(dir, QStringLiteral("B.lvfx"), 0x0000FF);
        const QSize size(64, 64);
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(a, 5000, 8000), clip(b, 20000, 22000)}));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"),
                                        {clip(dir.filePath(QStringLiteral("fehlt.lvfx")), 30000, 31000)}));
        Playback w;
        w.setComposition(k);
        CHECK(w.preRollMs() == 2000);
        const auto at = [&](std::int64_t position) { REQUIRE(w.render(position, 1.0f / 60.0f, size)); };

        at(0);  // far before everything
        CHECK(w.rendererCount() == 0);
        CHECK(w.mixedClips() == 0);
        at(3500);  // in the pre-roll of A: created, but not mixed
        CHECK(w.hasRenderer(0, 0));
        CHECK(w.mixedClips() == 0);
        CHECK(w.mixer().image().pixelColor(32, 32) == QColor(0, 0, 0));
        at(6000);  // A is running
        CHECK(w.hasRenderer(0, 0));
        CHECK(w.mixedClips() == 1);
        CHECK(w.mixer().image().pixelColor(32, 32).red() > 250);
        at(9000);  // A over, B still far: unloaded
        CHECK(w.rendererCount() == 0);
        at(19000);  // in the pre-roll of B
        CHECK(w.hasRenderer(0, 1));
        CHECK_FALSE(w.hasRenderer(0, 0));
        at(6000);  // Jump back: B goes, A comes fresh
        CHECK(w.hasRenderer(0, 0));
        CHECK_FALSE(w.hasRenderer(0, 1));
        CHECK(w.rendererCount() == 1);

        // a file that does not exist: reported, black, no crash —
        // and not tried again in every frame
        CHECK(w.report().isEmpty());
        at(30500);
        at(30600);
        CHECK(w.mixedClips() == 0);
        CHECK(w.report().size() == 1);
        CHECK(w.report()[0].contains(QStringLiteral("fehlt.lvfx")));

        w.unloadAll();
        CHECK(w.rendererCount() == 0);
    }

    TEST_CASE("S126 D1 GL: a clip that is switched off shows nothing and gets no renderer — below it lies what is below it")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        const QSize size(64, 64);
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(red, 0, 10000)}));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"), {clip(blue, 0, 10000)}));
        Playback w;
        w.setComposition(k);
        REQUIRE(w.render(5000, 1.0f / 60.0f, size));
        CHECK(w.mixer().image().pixelColor(32, 32).blue() > 250);  // CH2 lies on top

        // CH2 off: the red below it, and the blue clip no longer has a renderer
        k.channels[1].clips[0].on = false;
        w.setComposition(k);
        REQUIRE(w.render(5033, 1.0f / 60.0f, size));
        CHECK(w.mixer().image().pixelColor(32, 32).red() > 250);
        CHECK(w.mixer().image().pixelColor(32, 32).blue() < 5);
        CHECK(w.mixedClips() == 1);
        CHECK_FALSE(w.hasRenderer(1, 0));
        // not in the pre-roll either
        REQUIRE(w.render(0, 1.0f / 60.0f, size));
        CHECK_FALSE(w.hasRenderer(1, 0));

        // both off: black, like a gap
        k.channels[0].clips[0].on = false;
        w.setComposition(k);
        REQUIRE(w.render(5066, 1.0f / 60.0f, size));
        CHECK(w.mixedClips() == 0);
        CHECK(w.mixer().image().pixelColor(32, 32) == QColor(0, 0, 0));
        w.unloadAll();
    }

    TEST_CASE("Loop S99 GL: inside the window the clips of both positions run and a clip in both runs once — warm-up across the wrap")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        const QString green = colorPreset(dir, QStringLiteral("Gruen.lvfx"), 0x00FF00);
        const QSize size(64, 64);
        const auto nearest = [](int actual, int target) { return std::abs(actual - target) <= 3; };

        // Length 10 s, overlap 2 s: red fades in at the start, blue out at the end — in the same channel
        VisualClip start = clip(red, 0, 4000);
        start.setFades(2000, 0);
        VisualClip end = clip(blue, 6000, 10000);
        end.setFades(0, 2000);
        Composition k;
        k.overlapMs = 2000;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {start, end}));
        Playback w;
        w.setComposition(k);
        const auto center = [&] { return w.mixer().image().pixelColor(32, 32); };

        // first round, position 1 s: only the start (half faded in)
        REQUIRE(w.render(1000, 1.0f / 60.0f, size));
        CHECK(w.mixedClips() == 1);
        CHECK(nearest(center().red(), 128));
        CHECK(center().blue() == 0);
        CHECK_FALSE(w.hasRenderer(0, 1));

        // in the window: front 1 s, rear 9 s — both clips are running; the end lies below, the
        // start above it: red 0.5 over (blue 0.5 over black) = red 128, blue 64
        Playback::LoopPlacement window;
        window.secondMs = k.endPositionFor(1000);
        REQUIRE(window.secondMs == 9000);
        REQUIRE(w.render(1000, 1.0f / 60.0f, size, false, window));
        CHECK(w.mixedClips() == 2);
        CHECK(w.hasRenderer(0, 0));
        CHECK(w.hasRenderer(0, 1));
        CHECK(nearest(center().red(), 128));
        CHECK(nearest(center().blue(), 64));
        // one again after the window
        REQUIRE(w.render(2500, 1.0f / 60.0f, size));
        CHECK(w.mixedClips() == 1);
        CHECK_FALSE(w.hasRenderer(0, 1));

        // --- prewarming across the wrap: 1 s before the wrap (position 7 s, cycle 8 s)
        //     the first clip of the next round gets its renderer
        REQUIRE(w.render(7000, 1.0f / 60.0f, size));
        CHECK_FALSE(w.hasRenderer(0, 0));  // without the loop: the start is far
        Playback::LoopPlacement beforeWrap;
        beforeWrap.wrapInMs = k.roundTripMs() - 7000;
        REQUIRE(w.render(7000, 1.0f / 60.0f, size, false, beforeWrap));
        CHECK(w.hasRenderer(0, 0));        // created ...
        CHECK(w.mixedClips() == 1);    // ... but not mixed: only blue is running
        CHECK(center().red() == 0);
        // not far before the wrap
        Playback::LoopPlacement farthest;
        farthest.wrapInMs = 5000;
        REQUIRE(w.render(3000, 1.0f / 60.0f, size, false, farthest));
        CHECK(w.hasRenderer(0, 0));  // Red is running here itself (0–4 s)
        REQUIRE(w.render(5000, 1.0f / 60.0f, size, false, Playback::LoopPlacement{-1, 3000}));
        CHECK(w.rendererCount() == 1);  // only blue in the pre-roll (from 6 s), red is unloaded
        CHECK(w.hasRenderer(0, 1));

        // --- a clip in BOTH windows (over the whole length): it runs once, with
        //     one renderer, and in the window the higher of the two levels applies
        VisualClip whole = clip(green, 0, 10000);
        whole.setFades(2000, 2000);
        Composition g;
        g.overlapMs = 2000;
        g.channels.push_back(visualChannel(QStringLiteral("CH1"), {whole}));
        Playback v;
        v.setComposition(g);
        Playback::LoopPlacement both;
        both.secondMs = g.endPositionFor(500);  // front 0.5 s (level 0.25), rear 8.5 s (level 0.75)
        REQUIRE(both.secondMs == 8500);
        REQUIRE(v.render(500, 1.0f / 60.0f, size, false, both));
        CHECK(v.mixedClips() == 1);
        CHECK(v.rendererCount() == 1);
        CHECK(nearest(v.mixer().image().pixelColor(32, 32).green(), 191));
        both.secondMs = g.endPositionFor(1500);  // front 0.75, rear 0.25
        REQUIRE(v.render(1500, 1.0f / 60.0f, size, false, both));
        CHECK(nearest(v.mixer().image().pixelColor(32, 32).green(), 191));
        // without a window at the same position: the level of the fade-in alone
        REQUIRE(v.render(500, 1.0f / 60.0f, size));
        CHECK(nearest(v.mixer().image().pixelColor(32, 32).green(), 64));

        // --- Visuals overlap themselves: the same clip, with TWO instances in the window
        Composition d = g;
        d.visualsOverlap = true;
        Playback z;
        z.setComposition(d);
        const auto greenOf = [&] { return z.mixer().image().pixelColor(32, 32).green(); };
        // in the middle of the round: one instance
        REQUIRE(z.render(5000, 1.0f / 60.0f, size, false, Playback::LoopPlacement{-1, 3000}));
        CHECK(z.rendererCount() == 1);
        MultiEffectVisualizer* const oldRenderer = z.rendererOf(0, 0);
        REQUIRE(oldRenderer != nullptr);
        CHECK(z.secondRendererOf(0, 0) == nullptr);
        // half a second before the wrap: the fresh one is prewarmed, one is mixed
        REQUIRE(z.render(7500, 1.0f / 60.0f, size, false, Playback::LoopPlacement{-1, 500}));
        CHECK(z.rendererCount() == 2);
        MultiEffectVisualizer* const freshRenderer = z.secondRendererOf(0, 0);
        REQUIRE(freshRenderer != nullptr);
        CHECK(freshRenderer != oldRenderer);
        CHECK(z.rendererOf(0, 0) == oldRenderer);
        CHECK(z.mixedClips() == 1);
        CHECK(greenOf() == 255);
        // in the window: both mixed — the old one plays the end (rear 8.5 s, level 0.75), the
        // fresh one above it the start (front 0.5 s, level 0.25): 0.25 + 0.75 · 0.75 = 0.8125 → 207
        Playback::LoopPlacement inWindow;
        inWindow.secondMs = d.endPositionFor(500);
        inWindow.wrapInMs = d.roundTripMs() - 500;
        REQUIRE(z.render(500, 1.0f / 60.0f, size, false, inWindow));
        CHECK(z.mixedClips() == 2);
        CHECK(z.rendererCount() == 2);
        CHECK(z.rendererOf(0, 0) == oldRenderer);
        CHECK(z.secondRendererOf(0, 0) == freshRenderer);
        CHECK(nearest(greenOf(), 207));
        // after the window the FRESH one keeps running, the old one is gone
        REQUIRE(z.render(2500, 1.0f / 60.0f, size, false, Playback::LoopPlacement{-1, 5500}));
        CHECK(z.rendererCount() == 1);
        CHECK(z.rendererOf(0, 0) == freshRenderer);
        CHECK(z.secondRendererOf(0, 0) == nullptr);
        CHECK(z.mixedClips() == 1);
        CHECK(greenOf() == 255);
        // "Loop off" in the window: the clock is then at the rear position — the OLD one keeps running
        REQUIRE(z.render(7500, 1.0f / 60.0f, size, false, Playback::LoopPlacement{-1, 500}));
        inWindow.secondMs = d.endPositionFor(600);
        REQUIRE(z.render(600, 1.0f / 60.0f, size, false, inWindow));
        REQUIRE(z.rendererCount() == 2);
        MultiEffectVisualizer* const theOldOne = z.rendererOf(0, 0);
        CHECK(theOldOne == freshRenderer);  // the one that just moved up is now the old one
        REQUIRE(z.render(8700, 1.0f / 60.0f, size));  // no loop any more, position in the end
        CHECK(z.rendererCount() == 1);
        CHECK(z.rendererOf(0, 0) == theOldOne);
        // without prewarming (jump into the middle of the rear window): the fresh one is created in the window
        Playback y;
        y.setComposition(d);
        inWindow.secondMs = d.endPositionFor(500);
        REQUIRE(y.render(500, 1.0f / 60.0f, size, false, inWindow));
        CHECK(y.rendererCount() == 2);
        CHECK(y.mixedClips() == 2);
        // the pinned clip (Effect Chain is attached to it) always runs only once
        Playback x;
        x.setComposition(d);
        x.setPinned(0, 0);
        REQUIRE(x.render(500, 1.0f / 60.0f, size, false, inWindow));
        CHECK(x.rendererCount() == 1);
        CHECK(x.mixedClips() == 1);

        // --- the fade of the WHOLE composition: clips at full level, the composition
        //     fades in over 2 s and out over 2 s — without the loop too
        Composition b;
        b.fadeInMs = 2000;
        b.fadeOutMs = 2000;
        b.overlapMs = 2000;
        b.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(red, 0, 4000), clip(blue, 6000, 10000)}));
        Playback u;
        u.setComposition(b);
        const auto color = [&] { return u.mixer().image().pixelColor(32, 32); };
        REQUIRE(u.render(1000, 1.0f / 60.0f, size));
        CHECK(nearest(color().red(), 128));  // half faded in
        REQUIRE(u.render(3000, 1.0f / 60.0f, size));
        CHECK(color().red() == 255);     // full after it
        REQUIRE(u.render(9500, 1.0f / 60.0f, size));
        CHECK(nearest(color().blue(), 64));  // half a second before the end: a quarter
        // in the window of the loop the two make a crossfade: front 0.5 s (red 0.25),
        // rear 8.5 s (blue 0.75) — red 0.25 over blue 0.75 = red 64, blue 143
        Playback::LoopPlacement cross;
        cross.secondMs = b.endPositionFor(500);
        REQUIRE(cross.secondMs == 8500);
        REQUIRE(u.render(500, 1.0f / 60.0f, size, false, cross));
        CHECK(u.mixedClips() == 2);
        CHECK(nearest(color().red(), 64));
        CHECK(nearest(color().blue(), 143));
    }

    TEST_CASE("C1b GL: a clip at full level is bit-identical to the renderer alone — with and without warm-up")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString preset = barPreset(dir, QStringLiteral("Balken.lvfx"), 0x40C0FF);
        const QSize size(160, 120);
        constexpr int kFrames = 30;

        MultiEffectVisualizer alone;
        REQUIRE(alone.loadChainFile(preset));
        alone.initialize();
        alone.resize(size);
        Canvas lAlone;
        for (int i = 0; i < kFrames; ++i) lAlone.render(alone, 1.0f / 60.0f, size);
        const QImage target = lAlone.image();

        // --- clip from position 0: no prewarming possible, the same 30 frames
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(preset, 0, 60000)}));
        Playback w;
        w.setComposition(k);
        for (int i = 0; i < kFrames; ++i) REQUIRE(w.render(i * 1000 / 60, 1.0f / 60.0f, size));
        CHECK(different(w.mixer().image(), target) == 0);

        // --- clip from 1 s with prewarming: has one frame behind it at the start
        Composition late;
        late.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(preset, 1000, 60000)}));
        Playback v;
        v.setComposition(late);
        REQUIRE(v.render(500, 1.0f / 60.0f, size));  // prewarm
        CHECK(v.hasRenderer(0, 0));
        for (int i = 0; i < kFrames; ++i) REQUIRE(v.render(1000 + i * 1000 / 60, 1.0f / 60.0f, size));
        const int deviation = different(v.mixer().image(), target);
        MESSAGE("warmed-up clip after " << kFrames << " frames against the run alone: "
                << deviation << " of " << size.width() * size.height() << " pixels different");
        // EVIDENCE: the prewarm frame (delta 0) does not alter the state of this
        // preset — the clip starts as without prewarming.
        CHECK(deviation == 0);

        // --- without prewarming (pre-roll 0): bit-identical again
        Playback o;
        o.setComposition(late);
        o.setPreRollMs(0);
        REQUIRE(o.render(500, 1.0f / 60.0f, size));
        CHECK_FALSE(o.hasRenderer(0, 0));
        for (int i = 0; i < kFrames; ++i) REQUIRE(o.render(1000 + i * 1000 / 60, 1.0f / 60.0f, size));
        CHECK(different(o.mixer().image(), target) == 0);
    }

    TEST_CASE("C1b GL: the karaoke layer lies once above the mix — also in the gap")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        namespace ly = lumi::multieffect::lyrics;
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString a = colorPreset(dir, QStringLiteral("A.lvfx"), 0x203040);
        const QString b = colorPreset(dir, QStringLiteral("B.lvfx"), 0x102010);
        const QSize size(320, 240);
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(a, 0, 4000)}));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"), {clip(b, 0, 4000, MixMode::Additive)}));

        // without the layer: the image of the two clips
        MultiEffectVisualizer::setKaraokeLayer(false);
        Playback without;
        without.setComposition(k);
        for (int i = 0; i < 5; ++i) REQUIRE(without.render(1000, 1.0f / 60.0f, size));
        CHECK_FALSE(without.karaokeOverlaid());
        const QImage imageWithout = without.mixer().image();

        MultiEffectVisualizer::notifyPlayState(false);
        MultiEffectVisualizer::setLyricsTitleOffset(0);
        MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
        MultiEffectVisualizer::setKaraokeLayer(true);
        MultiEffectVisualizer::notifyPlayPosition(11000);

        // a renderer alone with the same lyrics over one of the two
        // presets: this many pixels of text (over the default chain of an empty
        // renderer they would differ — the background there is not a single color)
        MultiEffectVisualizer alone;
        REQUIRE(alone.loadChainFile(a));
        alone.initialize();
        alone.resize(size);
        Canvas lAlone;
        for (int i = 0; i < 5; ++i) lAlone.render(alone, 1.0f / 60.0f, size);
        REQUIRE(alone.debugKaraokeDrawn());
        const int textAlone = different(lAlone.image().convertToFormat(QImage::Format_ARGB32),
                                           alone.debugGrabRootSurface().convertToFormat(QImage::Format_ARGB32));
        REQUIRE(textAlone > 0);

        Playback with;
        with.setComposition(k);
        for (int i = 0; i < 5; ++i) REQUIRE(with.render(1000, 1.0f / 60.0f, size));
        CHECK(with.karaokeOverlaid());
        const int text = different(with.mixer().image(), imageWithout);
        MESSAGE("Karaoke over two clips: " << text << " pixels, one renderer alone: " << textAlone);
        // once, not per clip: exactly as many pixels as with one renderer alone
        CHECK(text == textAlone);

        // --- S101, the row KARAOKE (decision Patrik KS1: a): its level determines how
        //     strongly the layer lies on top — VISUAL and MASTER do not fade the lyrics along
        const auto distance = [&imageWithout](const QImage& image) {
            const QImage a = image.convertToFormat(QImage::Format_ARGB32);
            const QImage b = imageWithout.convertToFormat(QImage::Format_ARGB32);
            std::int64_t sum = 0;
            for (int y = 0; y < a.height(); ++y)
                for (int x = 0; x < a.width(); ++x)
                {
                    const QColor p = a.pixelColor(x, y);
                    const QColor q = b.pixelColor(x, y);
                    sum += std::abs(p.red() - q.red()) + std::abs(p.green() - q.green()) +
                             std::abs(p.blue() - q.blue());
                }
            return sum;
        };
        const std::int64_t full = distance(with.mixer().image());
        REQUIRE(full > 0);
        Composition half = k;
        half.karaokeCurve.baseLevel = 0.5;
        half.visualCurve.baseLevel = 1.0;
        with.replaceComposition(half);
        for (int i = 0; i < 3; ++i) REQUIRE(with.render(1000, 1.0f / 60.0f, size));
        CHECK(with.karaokeOverlaid());
        const std::int64_t halfDistance = distance(with.mixer().image());
        MESSAGE("Karaoke at level 1: " << full << ", at level 0.5: " << halfDistance);
        CHECK(halfDistance > 0);
        CHECK(halfDistance < full * 0.8);
        CHECK(halfDistance > full * 0.2);
        Composition path = k;
        path.karaokeCurve.baseLevel = 0.0;
        with.replaceComposition(path);
        for (int i = 0; i < 3; ++i) REQUIRE(with.render(1000, 1.0f / 60.0f, size));
        CHECK_FALSE(with.karaokeOverlaid());
        CHECK(distance(with.mixer().image()) == 0);
        with.replaceComposition(k);
        for (int i = 0; i < 3; ++i) REQUIRE(with.render(1000, 1.0f / 60.0f, size));
        CHECK(with.karaokeOverlaid());

        // in the gap: black with lyrics
        for (int i = 0; i < 3; ++i) REQUIRE(with.render(9000, 1.0f / 60.0f, size));
        CHECK(with.mixedClips() == 0);
        CHECK(with.karaokeOverlaid());

        // Layer off: gone at once
        MultiEffectVisualizer::setKaraokeLayer(false);
        REQUIRE(with.render(1000, 1.0f / 60.0f, size));
        CHECK_FALSE(with.karaokeOverlaid());

        MultiEffectVisualizer::setLyrics(ly::Lyrics{});
        MultiEffectVisualizer::notifyPlayPosition(0);
    }

    TEST_CASE("C3c GL: while editing a clip keeps its renderer — even in another slot")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString beam = barPreset(dir, QStringLiteral("Balken.lvfx"), 0xFF0000);
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        const QSize size(64, 64);

        // CH1: bars 0–10 s, blue 20–30 s · CH2: bars again 0–10 s
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"),
                                        {clip(beam, 0, 10000), clip(blue, 20000, 30000)}));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"), {clip(beam, 0, 10000)}));
        Playback w;
        w.setComposition(k);
        for (int i = 0; i < 3; ++i) REQUIRE(w.render(1000, 1.0f / 60.0f, size));
        MultiEffectVisualizer* const bottom = w.rendererOf(0, 0);
        MultiEffectVisualizer* const top = w.rendererOf(1, 0);
        REQUIRE(bottom != nullptr);
        REQUIRE(top != nullptr);
        CHECK(bottom != top);
        CHECK(w.rendererOf(0, 1) == nullptr);  // Blue is not running yet
        CHECK(w.rendererOf(5, 0) == nullptr);
        CHECK(w.rendererCount() == 2);
        const auto startUps = w.startUps().size();

        // --- another clip is moved: both renderers stay, nothing is created anew
        k.channels[0].clips[1].startMs = 40000;
        k.channels[0].clips[1].endMs = 50000;
        w.replaceComposition(k);
        CHECK(w.rendererOf(0, 0) == bottom);
        CHECK(w.rendererOf(1, 0) == top);
        REQUIRE(w.render(1016, 1.0f / 60.0f, size));
        CHECK(w.rendererOf(0, 0) == bottom);
        CHECK(w.startUps().size() == startUps);
        CHECK(w.composition().channels[0].clips[1].startMs == 40000);

        // --- the running clip itself gets longer: it keeps its renderer
        k.channels[0].clips[0].endMs = 15000;
        w.replaceComposition(k);
        CHECK(w.rendererOf(0, 0) == bottom);

        // --- the clip from CH1 moves to CH2: its renderer follows it,
        //     the clip that was already there keeps its own
        Composition relocated = k;
        relocated.channels[1].clips.push_back(clip(beam, 12000, 27000));
        relocated.channels[0].clips.erase(relocated.channels[0].clips.begin());
        w.replaceComposition(relocated);
        CHECK(w.rendererOf(1, 0) == top);
        CHECK(w.rendererOf(1, 1) == bottom);
        CHECK(w.rendererOf(0, 0) == nullptr);  // blue is there now, which is not running
        CHECK(w.rendererCount() == 2);
        CHECK(w.startUps().size() == startUps);

        // --- a clip disappears: its renderer goes
        Composition without = relocated;
        without.channels[1].clips.erase(without.channels[1].clips.begin());  // the one with `top`
        w.replaceComposition(without);
        CHECK(w.rendererCount() == 1);
        CHECK(w.rendererOf(1, 0) == bottom);  // the remaining one has moved up

        // --- a clip gets a different file: the old renderer goes, a new one is created
        Composition other = without;
        other.channels[1].clips[0] = clip(blue, 0, 27000);
        w.replaceComposition(other);
        CHECK(w.rendererCount() == 0);
        REQUIRE(w.render(1050, 1.0f / 60.0f, size));
        CHECK(w.rendererOf(1, 0) != nullptr);
        CHECK(w.startUps().size() == startUps + 1);

        // --- a NEW composition (setComposition), by contrast, unloads everything
        w.setComposition(k);
        CHECK(w.rendererCount() == 0);
    }
}
