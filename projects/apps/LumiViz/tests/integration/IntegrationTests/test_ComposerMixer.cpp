/**
 ****************************************************************************************
 * @file   test_ComposerMixer.cpp
 * @brief  Composer, stage C1a: the mixer in its smallest version and the
 *         Composer seams R1 / R2 on the renderer (docs/ui/Composer_Konzept.md §5, §12)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Two things are proven:
 *  - The seams change nothing as long as nobody uses them ("Composer off"),
 *    and do what the mixer needs when it uses them.
 *  - The mixer computes, per blend mode and level, what the formula says.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
 ****************************************************************************************
 */

#include <doctest.h>

#include "composer/Mixer.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/LyricsModel.hpp"

#include <QColor>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>

#include <algorithm>
#include <cmath>
#include <memory>

using namespace lumi::multieffect;
using lumi::composer::Canvas;
using lumi::composer::MixMode;
using lumi::composer::Mixer;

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

#define GL_OR_END(gl)                                                          \
    if (!(gl).good)                                                                \
    {                                                                             \
        MESSAGE("No GL context possible (headless?) — skipped");          \
        return;                                                                   \
    }

ChainNode colorChain(uint32_t color)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.color = color;
    clear.params = cp;
    root.children.push_back(std::move(clear));
    return root;
}

/// Chain with state of its own: moving bars (+ feedback).
ChainNode barChain(uint32_t color, bool withFeedback)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.onlyFirst = withFeedback;
    clear.params = cp;
    ChainNode beam;
    beam.params = DebugBarsParams{color, -2.5f};
    root.children = {clear, beam};
    if (withFeedback)
    {
        ChainNode blit;
        blit.params = BlitterFeedbackParams{};
        root.children.push_back(std::move(blit));
    }
    return root;
}

void prepare(MultiEffectVisualizer& vis, QSize size)
{
    vis.setBeatPeriodOverride(30);
    vis.initialize();
    vis.resize(size);
}

int different(const QImage& a, const QImage& b, int tolerance = 0)
{
    if (a.size() != b.size()) return -1;
    int n = 0;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x)
        {
            const QRgb p = a.pixel(x, y), q = b.pixel(x, y);
            if (std::abs(qRed(p) - qRed(q)) > tolerance || std::abs(qGreen(p) - qGreen(q)) > tolerance ||
                std::abs(qBlue(p) - qBlue(q)) > tolerance)
                ++n;
        }
    return n;
}

// The window itself (framebuffer 0) cannot be read reliably in the
// test: the context is attached to an invisible surface without a fixed
// size. That the present goes to the window unchanged with the default is
// proven by the existing tests (still green) and the comparison run.

/// The formula of the mixer, on the CPU: 0..255 per channel.
int expected(int bottom, int top, MixMode kind, double level)
{
    const double d = bottom / 255.0, s = top / 255.0;
    double r = s;
    switch (kind)
    {
        case MixMode::Normal: r = s; break;
        case MixMode::Additive: r = std::min(d + s, 1.0); break;
        case MixMode::Subtract: r = std::max(d - s, 0.0); break;
        case MixMode::Maximum: r = std::max(d, s); break;
        case MixMode::Minimum: r = std::min(d, s); break;
        case MixMode::Multiply: r = d * s; break;
        case MixMode::Xor: r = (bottom ^ top) / 255.0; break;
    }
    return static_cast<int>(std::lround((d + (r - d) * level) * 255.0));
}

QStringList bundledFiles(const QString& subfolder, const QString& pattern, int maximum)
{
    const QString folder = QDir::cleanPath(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath() +
                                           QStringLiteral("/../../../../../../asset/presets/") +
                                           subfolder);
    QStringList paths;
    QDirIterator it(folder, {pattern}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) paths.append(it.next());
    paths.sort();
    while (paths.size() > maximum) paths.removeLast();
    return paths;
}

}  // namespace

TEST_SUITE("ComposerMixer")
{
    // -------------------------------------------------------------------------
    // Seam R1 — present target
    // -------------------------------------------------------------------------
    TEST_CASE("C1a GL Seam R1: the default is the window; with a present target the finished image lands in the canvas and only there")
    {
        Gl gl;
        GL_OR_END(gl);
        const QSize size(96, 64);
        auto* f = QOpenGLContext::currentContext()->functions();

        // --- Composer off: default 0, the present ends up in the window
        MultiEffectVisualizer vis;
        CHECK(vis.presentTarget() == 0);
        CHECK_FALSE(vis.skipKaraoke());
        vis.setChain(barChain(0x40C0FF, true));
        prepare(vis, size);
        f->glViewport(0, 0, size.width(), size.height());
        for (int i = 0; i < 5; ++i) vis.render(1.0f / 60.0f);
        const QImage root = vis.debugGrabRootSurface().convertToFormat(QImage::Format_ARGB32);
        REQUIRE(!root.isNull());
        CHECK(vis.presentTarget() == 0);  // unchanged after rendering

        // --- the same renderer into a canvas: same image as the
        //     present
        MultiEffectVisualizer second;
        second.setChain(barChain(0x40C0FF, true));
        prepare(second, size);
        Canvas canvas;
        for (int i = 0; i < 5; ++i) canvas.render(second, 1.0f / 60.0f, size);
        CHECK(second.presentTarget() == 0);  // then the window again
        CHECK(canvas.size() == size);
        CHECK(different(canvas.image().convertToFormat(QImage::Format_ARGB32), root) == 0);

        // --- a second target image stays untouched: the present only goes
        //     where it is sent
        QOpenGLFramebufferObject marker(size);
        marker.bind();
        f->glClearColor(1.0f, 0.0f, 1.0f, 1.0f);
        f->glClear(GL_COLOR_BUFFER_BIT);
        marker.release();
        for (int i = 0; i < 3; ++i) canvas.render(second, 1.0f / 60.0f, size);
        const QColor m = marker.toImage().pixelColor(10, 10);
        CHECK(m.red() == 255);
        CHECK(m.green() == 0);
        CHECK(m.blue() == 255);
    }

    TEST_CASE("C1a GL Seam R1: the canvas carries the image at window size — with Render Scale as well")
    {
        Gl gl;
        GL_OR_END(gl);
        const QSize size(128, 128);
        ChainNode chain = barChain(0xFF8020, false);
        ChainNode scale;
        RenderScaleParams rs;
        rs.divisor = 2;
        scale.params = rs;
        chain.children.insert(chain.children.begin(), scale);
        MultiEffectVisualizer vis;
        vis.setChain(std::move(chain));
        prepare(vis, size);
        Canvas canvas;
        for (int i = 0; i < 3; ++i) canvas.render(vis, 1.0f / 60.0f, size);
        // the chain computes at half size, the canvas has the window size
        CHECK(vis.debugGrabRootSurface().size() == QSize(64, 64));
        CHECK(canvas.image().size() == size);
    }

    // -------------------------------------------------------------------------
    // The mixer
    // -------------------------------------------------------------------------
    TEST_CASE("C1a GL: the mixer computes every blend mode with every level by the formula")
    {
        Gl gl;
        GL_OR_END(gl);
        const QSize size(32, 32);
        // bottom: 0xC06020 (192, 96, 32) · top: 0x5080E0 (80, 128, 224)
        const int bottom[3] = {192, 96, 32};
        const int top[3] = {80, 128, 224};
        MultiEffectVisualizer va, vb;
        va.setChain(colorChain(0xC06020));
        vb.setChain(colorChain(0x5080E0));
        prepare(va, size);
        prepare(vb, size);
        Canvas la, lb;
        la.render(va, 1.0f / 60.0f, size);
        lb.render(vb, 1.0f / 60.0f, size);

        Mixer mixer;
        for (int kind = 0; kind < lumi::composer::kBlendModes; ++kind)
            for (double level : {0.25, 0.5, 1.0})
            {
                REQUIRE(mixer.begin(size));
                mixer.blend(la, 1.0, MixMode::Normal);
                mixer.blend(lb, level, static_cast<MixMode>(kind));
                const QColor c = mixer.image().pixelColor(16, 16);
                CAPTURE(lumi::composer::mixModeName(static_cast<MixMode>(kind)));
                CAPTURE(level);
                CHECK(std::abs(c.red() - expected(bottom[0], top[0], static_cast<MixMode>(kind), level)) <= 1);
                CHECK(std::abs(c.green() - expected(bottom[1], top[1], static_cast<MixMode>(kind), level)) <= 1);
                CHECK(std::abs(c.blue() - expected(bottom[2], top[2], static_cast<MixMode>(kind), level)) <= 1);
            }

        // --- the ground is black; level 0 adds nothing; the order matters
        REQUIRE(mixer.begin(size));
        CHECK(mixer.image().pixelColor(16, 16) == QColor(0, 0, 0));
        mixer.blend(la, 0.0, MixMode::Normal);
        CHECK(mixer.image().pixelColor(16, 16) == QColor(0, 0, 0));
        mixer.blend(la, 0.5, MixMode::Normal);  // half level over black
        CHECK(std::abs(mixer.image().pixelColor(16, 16).red() - 96) <= 1);
        REQUIRE(mixer.begin(size));
        mixer.blend(lb, 1.0, MixMode::Normal);
        mixer.blend(la, 1.0, MixMode::Normal);  // the upper one wins
        CHECK(std::abs(mixer.image().pixelColor(16, 16).red() - 192) <= 1);

        // --- the mix 1:1 into a target image (in operation: the window)
        QOpenGLFramebufferObject target(size);
        mixer.drawInto(target.handle(), size);
        CHECK(different(target.toImage().convertToFormat(QImage::Format_ARGB32),
                          mixer.image().convertToFormat(QImage::Format_ARGB32)) == 0);
    }

    TEST_CASE("C1a GL: two renderers with state mixed half and half — frame by frame the mean of both images alone")
    {
        Gl gl;
        GL_OR_END(gl);
        const QSize size(160, 120);
        const ChainNode ka = barChain(0x40C0FF, true);
        const ChainNode kb = barChain(0xFF8020, false);
        const auto alone = [&](const ChainNode& chain) {
            MultiEffectVisualizer vis;
            vis.setChain(chain);
            prepare(vis, size);
            QOpenGLContext::currentContext()->functions()->glViewport(0, 0, size.width(), size.height());
            for (int i = 0; i < 30; ++i) vis.render(1.0f / 60.0f);
            return vis.debugGrabRootSurface().convertToFormat(QImage::Format_ARGB32);
        };
        const QImage a = alone(ka);
        const QImage b = alone(kb);

        MultiEffectVisualizer va, vb;
        va.setChain(ka);
        vb.setChain(kb);
        prepare(va, size);
        prepare(vb, size);
        Canvas la, lb;
        Mixer mixer;
        for (int i = 0; i < 30; ++i)
        {
            la.render(va, 1.0f / 60.0f, size);
            lb.render(vb, 1.0f / 60.0f, size);
            REQUIRE(mixer.begin(size));
            mixer.blend(la, 1.0, MixMode::Normal);
            mixer.blend(lb, 0.5, MixMode::Normal);
        }
        // each renderer on its own: bit-identical to the run alone
        CHECK(different(la.image().convertToFormat(QImage::Format_ARGB32), a) == 0);
        CHECK(different(lb.image().convertToFormat(QImage::Format_ARGB32), b) == 0);
        // the mix: the mean of both
        QImage mean(size, QImage::Format_ARGB32);
        for (int y = 0; y < size.height(); ++y)
            for (int x = 0; x < size.width(); ++x)
            {
                const QRgb p = a.pixel(x, y), q = b.pixel(x, y);
                mean.setPixel(x, y, qRgb(expected(qRed(p), qRed(q), MixMode::Normal, 0.5),
                                           expected(qGreen(p), qGreen(q), MixMode::Normal, 0.5),
                                           expected(qBlue(p), qBlue(q), MixMode::Normal, 0.5)));
            }
        CHECK(different(mixer.image().convertToFormat(QImage::Format_ARGB32), mean, 1) == 0);
    }

    // -------------------------------------------------------------------------
    // Seam R2 — karaoke layer
    // -------------------------------------------------------------------------
    TEST_CASE("C1a GL Seam R2: the clips leave out the karaoke layer and the mixer puts it on top once")
    {
        Gl gl;
        GL_OR_END(gl);
        namespace ly = lumi::multieffect::lyrics;
        const QSize size(320, 240);
        MultiEffectVisualizer::notifyPlayState(false);
        MultiEffectVisualizer::setLyricsTitleOffset(0);
        MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
        MultiEffectVisualizer::setKaraokeLayer(true);
        MultiEffectVisualizer::notifyPlayPosition(11000);

        // --- default: a renderer alone draws the layer into its present
        MultiEffectVisualizer alone;
        alone.setChain(colorChain(0x203040));
        prepare(alone, size);
        Canvas lAlone;
        for (int i = 0; i < 5; ++i) lAlone.render(alone, 1.0f / 60.0f, size);
        REQUIRE(alone.debugKaraokeDrawn());
        const int textAlone = different(lAlone.image().convertToFormat(QImage::Format_ARGB32),
                                           alone.debugGrabRootSurface().convertToFormat(QImage::Format_ARGB32));
        REQUIRE(textAlone > 0);

        // --- two clips leave it out: no text in their images
        MultiEffectVisualizer va, vb, carrier;
        va.setChain(colorChain(0x203040));
        vb.setChain(colorChain(0x000000));
        carrier.setChain(colorChain(0x000000));  // computes only the layer
        va.setSkipKaraoke(true);
        vb.setSkipKaraoke(true);
        prepare(va, size);
        prepare(vb, size);
        prepare(carrier, size);
        Canvas la, lb, lCarrier;
        Mixer mixer;
        for (int i = 0; i < 5; ++i)
        {
            la.render(va, 1.0f / 60.0f, size);
            lb.render(vb, 1.0f / 60.0f, size);
            lCarrier.render(carrier, 1.0f / 60.0f, size);
            REQUIRE(mixer.begin(size));
            mixer.blend(la, 1.0, MixMode::Normal);
            mixer.blend(lb, 0.0, MixMode::Normal);
        }
        CHECK_FALSE(va.debugKaraokeDrawn());
        CHECK_FALSE(vb.debugKaraokeDrawn());
        CHECK(different(la.image().convertToFormat(QImage::Format_ARGB32),
                          va.debugGrabRootSurface().convertToFormat(QImage::Format_ARGB32)) == 0);

        // --- the mixer puts the layer of the carrier ONCE over the mix:
        //     the same image as the renderer alone
        const QImage withoutText = mixer.image().convertToFormat(QImage::Format_ARGB32);
        mixer.bind();
        carrier.overlayKaraokeLayer();
        const QImage withText = mixer.image().convertToFormat(QImage::Format_ARGB32);
        const int textMixed = different(withText, withoutText);
        MESSAGE("Karaoke: alone " << textAlone << " pixels, above the mix " << textMixed);
        CHECK(textMixed == textAlone);
        CHECK(different(withText, lAlone.image().convertToFormat(QImage::Format_ARGB32)) == 0);

        MultiEffectVisualizer::setKaraokeLayer(false);
        MultiEffectVisualizer::setLyrics(ly::Lyrics{});
        MultiEffectVisualizer::notifyPlayPosition(0);
    }

    // -------------------------------------------------------------------------
    // Open points from the concept §5
    // -------------------------------------------------------------------------
    TEST_CASE("C1a GL: MilkDrop presets side by side each show the same image as alone")
    {
        Gl gl;
        GL_OR_END(gl);
        const QStringList presets = bundledFiles(QStringLiteral("milkdrop"), QStringLiteral("*.milk"), 4);
        if (presets.size() < 2)
        {
            MESSAGE("asset/presets/milkdrop not found — skipped");
            return;
        }
        const QSize size(160, 120);
        constexpr int kFrames = 30;
        const auto alone = [&](const QString& filePath) {
            MultiEffectVisualizer vis;
            REQUIRE(vis.loadMilkFile(filePath));
            prepare(vis, size);
            Canvas l;
            for (int i = 0; i < kFrames; ++i) l.render(vis, 1.0f / 60.0f, size);
            return l.image();
        };
        for (int p = 0; p + 1 < presets.size(); p += 2)
        {
            const QImage a0 = alone(presets[p]);
            const QImage a1 = alone(presets[p]);
            const QImage b0 = alone(presets[p + 1]);
            MultiEffectVisualizer va, vb;
            REQUIRE(va.loadMilkFile(presets[p]));
            REQUIRE(vb.loadMilkFile(presets[p + 1]));
            prepare(va, size);
            prepare(vb, size);
            Canvas la, lb;
            for (int i = 0; i < kFrames; ++i)
            {
                la.render(va, 1.0f / 60.0f, size);
                lb.render(vb, 1.0f / 60.0f, size);
            }
            const int present = different(a0, la.image());
            const int db = different(b0, lb.image());
            MESSAGE(QFileInfo(presets[p]).fileName().toStdString() << " + "
                    << QFileInfo(presets[p + 1]).fileName().toStdString() << ": alone twice "
                    << different(a0, a1) << ", side by side A " << present << ", B " << db << " of "
                    << size.width() * size.height() << " pixels");
            CAPTURE(presets[p].toStdString());
            // EVIDENCE: MilkDrop too (own render path, shaders, sprites) — bit-identical
            CHECK(different(a0, a1) == 0);
            CHECK(present == 0);
            CHECK(db == 0);
        }
    }

    TEST_CASE("C1a GL measurement: two presets mixed — time per frame against one alone")
    {
        Gl gl;
        GL_OR_END(gl);
        QStringList presets = bundledFiles(QStringLiteral("avs"), QStringLiteral("*.avs"), 2);
        if (presets.size() < 2)
        {
            MESSAGE("asset/presets/avs not found — skipped");
            return;
        }
        const QSize size(1280, 720);
        MultiEffectVisualizer va, vb;
        REQUIRE(va.loadAvsFile(presets[0]));
        REQUIRE(vb.loadAvsFile(presets[1]));
        prepare(va, size);
        prepare(vb, size);
        Canvas la, lb;
        Mixer mixer;
        auto* f = QOpenGLContext::currentContext()->functions();
        for (int i = 0; i < 5; ++i)  // let it start up
        {
            la.render(va, 1.0f / 60.0f, size);
            lb.render(vb, 1.0f / 60.0f, size);
        }
        f->glFinish();
        QElapsedTimer t;
        t.start();
        for (int i = 0; i < 20; ++i) la.render(va, 1.0f / 60.0f, size);
        f->glFinish();
        const double msA = static_cast<double>(t.restart()) / 20.0;
        for (int i = 0; i < 20; ++i) lb.render(vb, 1.0f / 60.0f, size);
        f->glFinish();
        const double msB = static_cast<double>(t.restart()) / 20.0;
        for (int i = 0; i < 20; ++i)
        {
            la.render(va, 1.0f / 60.0f, size);
            lb.render(vb, 1.0f / 60.0f, size);
            REQUIRE(mixer.begin(size));
            mixer.blend(la, 1.0, MixMode::Normal);
            mixer.blend(lb, 0.5, MixMode::Additive);
            mixer.drawInto(0, size);
        }
        f->glFinish();
        const double msBoth = static_cast<double>(t.restart()) / 20.0;
        for (int i = 0; i < 200; ++i)
        {
            REQUIRE(mixer.begin(size));
            mixer.blend(la, 1.0, MixMode::Normal);
            mixer.blend(lb, 0.5, MixMode::Additive);
            mixer.drawInto(0, size);
        }
        f->glFinish();
        const double msMix = static_cast<double>(t.elapsed()) / 200.0;
        // per renderer: root image pair + canvas, RGBA8; the mixer: two images
        const double mbImage = size.width() * size.height() * 4.0 / (1024.0 * 1024.0);
        MESSAGE("MEASUREMENT 1280x720 (testing build): A " << msA << " ms, B " << msB
                << " ms, both + mixing " << msBoth << " ms, mixing alone " << msMix
                << " ms per frame; image memory computed: per renderer at least "
                << 3.0 * mbImage << " MB (frame pair + canvas), mixer " << 2.0 * mbImage << " MB");
        CHECK(msMix < 50.0);
    }
}
