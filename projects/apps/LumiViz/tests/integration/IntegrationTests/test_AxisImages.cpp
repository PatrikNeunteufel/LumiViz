/**
 * @file test_AxisImages.cpp
 * @brief The timeline of the Composer in many states as an image — the evidence
 *        for a refactoring without a change in behavior (S109: the common base
 *        `Axis` is extracted from the `Timeline`).
 *
 * The case draws the axis without a window (`grab`) and itself only checks that
 * every image is produced. With `LUMIVIZ_ACHSE_BILDER=<Ordner>` it stores per state
 * a PNG and the numbers of the geometry in `zustand.txt`. The comparison is done
 * outside: one run before the refactoring, one after, the files must be
 * byte-identical. Fixed comparison images are not in the repo — they depend on the
 * font and the scaling of the machine.
 */

#include <doctest.h>

#include "composer/Editing.hpp"
#include "composer/ComposerPanel.hpp"
#include "composer/Composition.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QMouseEvent>
#include <QPixmap>
#include <QScrollBar>
#include <QTextStream>
#include <QWheelEvent>

#include <cmath>
#include <functional>
#include <memory>
#include <vector>

using namespace lumi::composer;

namespace
{

Clip clipOf(const QString& name, std::int64_t start, std::int64_t end)
{
    Clip c;
    c.file = QStringLiteral("C:/lumiviz-test/") + name;
    c.startMs = start;
    c.endMs = end;
    return c;
}

/// Ten channels (image, audio, one off), fades, segments, all four
/// master curves, an overlap for the loop.
Composition probe()
{
    Composition k;
    Channel ch1;
    ch1.name = QStringLiteral("CH1");
    ch1.clips = {clipOf(QStringLiteral("Rot.lvfx"), 0, 20000), clipOf(QStringLiteral("Blau.lvfx"), 30000, 60000)};
    ch1.clips[0].setFades(3000, 5000);
    ClipSegment piece;
    piece.placement = 0.5;
    piece.extentMs = 6000;
    ch1.clips[1].pieces.push_back(piece);
    ch1.clips[1].baseLevel = 0.8;

    Channel ch2;
    ch2.name = QStringLiteral("CH2");
    ch2.clips = {clipOf(QStringLiteral("Ein langer Name fuer ein Preset.milk"), 15000, 35000)};
    ch2.clips[0].mixMode = MixMode::Additive;

    Channel a1;
    a1.kind = ChannelKind::Audio;
    a1.name = QStringLiteral("A1");
    a1.clips = {clipOf(QStringLiteral("Song.mp3"), 5000, 50000)};
    a1.clips[0].onsetMs = 2000;
    a1.clips[0].sourceMs = 60000;
    a1.clips[0].setFades(2000, 8000);

    Channel ch3;
    ch3.name = QStringLiteral("CH3");
    ch3.on = false;
    ch3.clips = {clipOf(QStringLiteral("Aus.avs"), 10000, 25000)};

    k.channels = {ch1, ch2, a1, ch3};
    for (int i = 4; i < 10; ++i)
    {
        Channel advance;
        advance.name = QStringLiteral("CH%1").arg(i);
        advance.clips = {clipOf(QStringLiteral("Nr%1.lvfx").arg(i), i * 3000, i * 3000 + 12000)};
        k.channels.push_back(advance);
    }
    k.assignColors();

    k.fadeInMs = 4000;
    k.fadeOutMs = 6000;
    TotalSegment total;
    total.centerMs = 20000;
    total.extentMs = 5000;
    k.totalSegments.push_back(total);
    k.visualCurve.baseLevel = 0.7;
    k.audioCurve.fadeInMs = 2000;
    TotalSegment karaoke;
    karaoke.centerMs = 40000;
    karaoke.extentMs = 8000;
    k.karaokeCurve.pieces.push_back(karaoke);
    k.overlapMs = 8000;
    return k;
}

/// A computed envelope for the song (60 s, one value per 50 ms).
std::vector<float> envelope()
{
    std::vector<float> values(1200);
    for (std::size_t i = 0; i < values.size(); ++i)
        values[i] = 0.15f + 0.8f * static_cast<float>(std::abs(std::sin(static_cast<double>(i) * 0.037)));
    return values;
}

void mouse(QWidget& target, QEvent::Type kind, QPoint place, Qt::MouseButton key, Qt::MouseButtons keys)
{
    QMouseEvent event(kind, QPointF(place), QPointF(target.mapToGlobal(place)), key, keys, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &event);
}

void click(QWidget& target, QPoint place)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton);
}

void wheel(QWidget& target, QPoint place, int grid, Qt::KeyboardModifiers keys, bool transverse = false)
{
    QWheelEvent event(QPointF(place), QPointF(target.mapToGlobal(place)), QPoint(),
                         transverse ? QPoint(grid, 0) : QPoint(0, grid), Qt::NoButton, keys, Qt::NoScrollPhase,
                         false);
    QCoreApplication::sendEvent(&target, &event);
}

struct State
{
    const char* name;
    std::function<void(Timeline&)> adjustAxis;
};

}  // namespace

TEST_SUITE("Axis")
{
    TEST_CASE("Timeline of the Composer: every state yields an image (evidence for the move to the base)")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        const Composition k = probe();
        const QString folder = qEnvironmentVariable("LUMIVIZ_ACHSE_BILDER");
        if (!folder.isEmpty()) REQUIRE(QDir().mkpath(folder));
        QString numbers;
        QTextStream text(&numbers);

        const auto fresh = [&](int wide = 900, int high = 320) {
            auto axis = std::make_unique<Timeline>();
            axis->resize(wide, high);
            axis->setEnvelope(k.channels[2].clips[0].file, envelope(), 50);
            axis->setComposition(k, true);
            axis->setOn(true);
            axis->setPosition(12000);
            (void)axis->grab();  // without a window the first resizeEvent only comes here
            return axis;
        };

        const auto capture = [&](const char* name, Timeline& axis, QWidget& image) {
            const QImage drawn = image.grab().toImage();
            CHECK_FALSE(drawn.isNull());
            text << name << ": rollX " << axis.rollX() << " / " << axis.rollXMax() << ", rollY " << axis.rollY()
                 << " / " << axis.rollYMax() << ", msJePixel " << QString::number(axis.msPerPixel(), 'g', 12)
                 << ", ganz " << axis.showsWholeTime() << ", prozent " << axis.rowPercent() << ", verstellt "
                 << axis.zoomChanged() << ", inhalt " << axis.contentHeight() << ", kanalHoch "
                 << axis.channelHeight() << ", masterHoch " << axis.masterHeight() << ", xVon";
            for (const std::int64_t ms : {std::int64_t{0}, std::int64_t{8000}, std::int64_t{30000}, std::int64_t{60000}})
                text << ' ' << axis.xOf(ms);
            text << ", stelleVon";
            for (const int x : {0, Timeline::kHeaderWidth, 300, 600, 899}) text << ' ' << axis.positionOf(x);
            text << ", zeileBei";
            for (const int y : {5, 30, 60, 100, 150, 250, 319}) text << ' ' << axis.rowAt(y);
            text << ", zeileOben";
            for (const int row : {-4, -1, 0, 3, 9}) text << ' ' << axis.rowTop(row);
            text << ", yVonZeile " << axis.yOfRow(0) << ' ' << axis.yOfRow(5) << ", kanalBei "
                 << axis.channelAt(150) << ", auswahl " << axis.selectedChannel() << ' ' << axis.selectedClip()
                 << ", stelle " << axis.positionMs() << '\n';
            if (!folder.isEmpty())
                CHECK(drawn.save(QDir(folder).filePath(QString::fromLatin1(name) + QStringLiteral(".png"))));
        };

        const std::vector<State> states = {
            {"01_ganz", [](Timeline&) {}},
            {"02_composer_aus", [](Timeline& a) { a.setOn(false); }},
            {"03_zoom4", [](Timeline& a) { a.zoomTime(4.0, a.xOf(8000)); }},
            {"04_zoom_gerollt",
             [](Timeline& a) {
                 a.zoomTime(6.0, a.xOf(8000));
                 a.setRollX(400);
             }},
            {"05_feinster", [](Timeline& a) { a.zoomTime(1e9, a.xOf(8000)); }},
            {"06_rollY", [](Timeline& a) { a.setRollY(90); }},
            {"07_rollY_anschlag", [](Timeline& a) { a.setRollY(99999); }},
            {"08_hoehe50", [](Timeline& a) { a.setRowPercent(50); }},
            {"09_hoehe300_fest", [](Timeline& a) { a.setRowPercent(300, 200); }},
            {"10_hoehe60_zoom",
             [](Timeline& a) {
                 a.setRowPercent(60, 120);
                 a.zoomTime(3.0, 500);
             }},
            {"11_bearbeiten", [](Timeline& a) { a.setEditing(true); }},
            {"12_bearbeiten_gewaehlt",
             [](Timeline& a) {
                 a.setEditing(true);
                 click(a, QPoint(a.xOf(45000), a.yOfRow(0)));
                 a.setPart(Part{PartKind::Segment, 0});
             }},
            {"13_master_gewaehlt",
             [](Timeline& a) {
                 a.setEditing(true);
                 a.selectTotal();
             }},
            {"14_marke",
             [](Timeline& a) {
                 a.setEditing(true);
                 a.setMarker(1, 40000);
             }},
            {"15_schleife",
             [](Timeline& a) {
                 a.setPosition(3000);
                 a.setLoop(true, 55000);
             }},
            {"16_mitlaufen_stetig",
             [](Timeline& a) {
                 a.zoomTime(8.0, a.xOf(0));
                 a.setFollowPlayhead(Timeline::FollowPlayhead::Continuous);
                 a.setPosition(30000);
             }},
            {"17_mitlaufen_seitenweise",
             [](Timeline& a) {
                 a.zoomTime(8.0, a.xOf(0));
                 a.setFollowPlayhead(Timeline::FollowPlayhead::PageWise);
                 a.setPosition(30000);
             }},
            {"18_mitlaufen_gehalten",
             [](Timeline& a) {
                 a.zoomTime(8.0, a.xOf(0));
                 a.setFollowPlayhead(Timeline::FollowPlayhead::Continuous);
                 a.holdFollowPlayhead(true);
                 a.setPosition(30000);
             }},
            {"19_rad_ctrl_alt", [](Timeline& a) { wheel(a, QPoint(400, 150), 240, Qt::ControlModifier | Qt::AltModifier); }},
            {"20_rad_ctrl", [](Timeline& a) { wheel(a, QPoint(620, 150), 360, Qt::ControlModifier); }},
            {"21_rad_alt", [](Timeline& a) { wheel(a, QPoint(400, 200), -240, Qt::AltModifier); }},
            {"22_rad_rollen",
             [](Timeline& a) {
                 a.zoomTime(4.0, a.xOf(0));
                 wheel(a, QPoint(400, 150), -240, Qt::ShiftModifier);
                 wheel(a, QPoint(400, 150), -120, Qt::NoModifier, true);
                 wheel(a, QPoint(400, 150), -120, Qt::NoModifier);
             }},
            {"23_schwenken",
             [](Timeline& a) {
                 a.zoomTime(4.0, a.xOf(0));
                 a.setRollX(200);
                 mouse(a, QEvent::MouseButtonPress, QPoint(500, 150), Qt::MiddleButton, Qt::MiddleButton);
                 mouse(a, QEvent::MouseMove, QPoint(430, 120), Qt::NoButton, Qt::MiddleButton);
                 mouse(a, QEvent::MouseButtonRelease, QPoint(430, 120), Qt::MiddleButton, Qt::NoButton);
             }},
            {"24_fit_nach_zoom",
             [](Timeline& a) {
                 a.zoomTime(5.0, 400);
                 a.setRowPercent(180);
                 a.resetZoom();
             }},
            {"25_sprung_im_lineal",
             [](Timeline& a) {
                 QObject::connect(&a, &Timeline::jump, &a, [&a](qint64 ms) { a.setPosition(ms); });
                 a.zoomTime(3.0, 500);
                 click(a, QPoint(640, 10));
             }},
        };
        for (const State& state : states)
        {
            auto axis = fresh();
            state.adjustAxis(*axis);
            capture(state.name, *axis, *axis);
        }

        // --- other compositions and sizes
        {
            auto axis = fresh();
            Composition fixed = k;
            fixed.lengthMs = 80000;
            axis->setComposition(fixed, true);
            axis->setOn(true);
            capture("30_festes_ende", *axis, *axis);
        }
        {
            auto axis = fresh();
            axis->setComposition({}, false);
            capture("31_nichts_geladen", *axis, *axis);
        }
        {
            auto axis = fresh();
            axis->setComposition({}, true);
            axis->setEditing(true);
            capture("32_leer_bearbeiten", *axis, *axis);
        }
        {
            auto axis = fresh(420, 200);
            axis->zoomTime(2.0, 200);
            capture("33_schmal", *axis, *axis);
        }
        {
            // zoomed in, then wider: once everything fits again, it is whole again
            auto axis = fresh(600, 320);
            axis->zoomTime(1.2, axis->xOf(5000));
            axis->resize(1100, 320);
            capture("34_breiter", *axis, *axis);
        }
        {
            // scrolled to the end stop, then taller: the scroll position is brought into its new limits
            auto axis = fresh(900, 320);
            axis->setRollY(99999);
            axis->resize(900, 420);
            capture("35_hoeher", *axis, *axis);
        }

        // --- the frame with the scroll bars
        {
            auto* axis = fresh().release();  // the frame adopts them
            TimelineFrame frame(axis);
            frame.resize(900, 320);
            (void)frame.grab();
            axis->zoomTime(4.0, axis->xOf(8000));
            axis->setRollY(40);
            capture("40_rahmen", *axis, frame);
            text << "40_rahmen: senkrecht " << frame.verticalBar()->maximum() << ' '
                 << frame.verticalBar()->value() << ' ' << frame.verticalBar()->pageStep()
                 << ", waagrecht " << frame.horizontalBar()->maximum() << ' ' << frame.horizontalBar()->value()
                 << ' ' << frame.horizontalBar()->pageStep() << '\n';
            frame.horizontalBar()->setValue(120);
            frame.verticalBar()->setValue(10);
            capture("41_rahmen_balken", *axis, frame);
        }

        text.flush();
        if (!folder.isEmpty())
        {
            QFile file(QDir(folder).filePath(QStringLiteral("zustand.txt")));
            REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(numbers.toUtf8());
            MESSAGE("Images of the axis stored in " << folder.toStdString());
        }
    }
}
