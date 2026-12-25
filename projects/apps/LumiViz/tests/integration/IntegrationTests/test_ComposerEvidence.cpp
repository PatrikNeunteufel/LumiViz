/**
 ****************************************************************************************
 * @file   test_ComposerEvidence.cpp
 * @brief  Composer, stage C0: evidence on the render path via host groups
 *         (docs/ui/Composer_Konzept.md §5, decision C3)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * These tests build NOTHING on the Composer. They record what the host groups
 * can and cannot do today — the four gaps from the concept §5 (level
 * from outside, blend mode with level, loading on demand, depth rule). Where a
 * test pins down a GAP, the test says so: it is deliberately rewritten with the
 * seam that closes the gap.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
 ****************************************************************************************
 */

#include <doctest.h>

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
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <QTemporaryDir>

#include <algorithm>
#include <memory>

using namespace lumi::multieffect;

namespace
{

constexpr int kSize = 64;

/// Host group that fills its image with a single color.
ChainNode colorGroup(const std::string& name, uint32_t color, BlendMode blend,
                     double crossfadeSeconds = 0.0, bool on = true)
{
    ChainNode g;
    HostGroupParams hp;
    hp.blendOut = blend;
    hp.crossfadeSeconds = crossfadeSeconds;
    g.params = hp;
    g.displayName = name;
    g.enabled = on;
    ChainNode clear;
    ClearParams cp;
    cp.color = color;
    clear.params = cp;
    g.children.push_back(std::move(clear));
    return g;
}

ChainNode rootNode()
{
    ChainNode root;
    root.params = ListParams{};
    return root;
}

/// GL context for a test case; `good` = false without GL (headless).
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

/// Runs the chain for `frames` frames, returns the color of the image center.
QColor run(MultiEffectVisualizer& vis, int frames, int size = kSize)
{
    vis.initialize();
    vis.resize(QSize(size, size));
    QOpenGLContext::currentContext()->functions()->glViewport(0, 0, size, size);
    for (int i = 0; i < frames; ++i) vis.render(1.0f / 60.0f);
    const QImage img = vis.debugGrabRootSurface();
    REQUIRE(!img.isNull());
    return img.pixelColor(size / 2, size / 2);
}

QString colorText(const QColor& c)
{
    return QStringLiteral("r %1 g %2 b %3")
        .arg(c.redF(), 0, 'f', 3).arg(c.greenF(), 0, 'f', 3).arg(c.blueF(), 0, 'f', 3);
}

/// Bundled presets (asset/presets), relative to the location of this file.
QStringList bundledFiles(int maximum)
{
    const QString folder = QDir::cleanPath(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath() +
                                           QStringLiteral("/../../../../../../asset/presets"));
    QStringList paths;
    QDirIterator it(folder, {QStringLiteral("*.avs"), QStringLiteral("*.milk")}, QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext() && paths.size() < maximum) paths.append(it.next());
    paths.sort();
    return paths;
}

}  // namespace

TEST_SUITE("ComposerEvidence")
{
    TEST_CASE("C0 GL: two host groups run at the same time; today a partial level only works through Adjustable")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }

        SUBCASE("Adjustable at half level mixes red and blue half and half")
        {
            ChainNode root = rootNode();
            root.children.push_back(colorGroup("Rot", 0xFF0000, BlendMode::Replace));
            ChainNode blue = colorGroup("Blau", 0x0000FF, BlendMode::Adjustable);
            std::get<HostGroupParams>(blue.params).outAdjustAlpha = 128;
            root.children.push_back(std::move(blue));
            MultiEffectVisualizer vis;
            vis.setChain(std::move(root));
            const QColor c = run(vis, 3);
            MESSAGE("Adjustable 128: " << colorText(c).toStdString());
            CHECK(c.redF() == doctest::Approx(0.5).epsilon(0.05));
            CHECK(c.blueF() == doctest::Approx(0.5).epsilon(0.05));
        }
        SUBCASE("the level can be set per frame by script")
        {
            ChainNode root = rootNode();
            root.children.push_back(colorGroup("Rot", 0xFF0000, BlendMode::Replace));
            ChainNode blue = colorGroup("Blau", 0x0000FF, BlendMode::Adjustable);
            std::get<HostGroupParams>(blue.params).frameCode = "outadjustalpha = 64;";
            root.children.push_back(std::move(blue));
            MultiEffectVisualizer vis;
            vis.setChain(std::move(root));
            const QColor c = run(vis, 3);
            MESSAGE("Adjustable by script 64: " << colorText(c).toStdString());
            CHECK(c.blueF() == doctest::Approx(0.25).epsilon(0.08));
            CHECK(c.redF() == doctest::Approx(0.75).epsilon(0.05));
        }
        SUBCASE("three groups at once stack in chain order")
        {
            ChainNode root = rootNode();
            root.children.push_back(colorGroup("Rot", 0x800000, BlendMode::Replace));
            root.children.push_back(colorGroup("Gruen", 0x008000, BlendMode::Additive));
            root.children.push_back(colorGroup("Blau", 0x000080, BlendMode::Additive));
            MultiEffectVisualizer vis;
            vis.setChain(std::move(root));
            const QColor c = run(vis, 3);
            MESSAGE("three groups: " << colorText(c).toStdString());
            CHECK(c.redF() == doctest::Approx(0.5).epsilon(0.05));
            CHECK(c.greenF() == doctest::Approx(0.5).epsilon(0.05));
            CHECK(c.blueF() == doctest::Approx(0.5).epsilon(0.05));
        }
    }

    TEST_CASE("C0 GL: the weight acts as a level — GAP: only time-driven and the blend mode knows no level")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }

        SUBCASE("Additive with outAdjustAlpha 64")
        {
            ChainNode root = rootNode();
            root.children.push_back(colorGroup("Rot", 0x800000, BlendMode::Replace));
            ChainNode blue = colorGroup("Blau", 0x0000FF, BlendMode::Additive);
            std::get<HostGroupParams>(blue.params).outAdjustAlpha = 64;
            root.children.push_back(std::move(blue));
            MultiEffectVisualizer vis;
            vis.setChain(std::move(root));
            const QColor c = run(vis, 3);
            MESSAGE("Additive, level 64: " << colorText(c).toStdString());
            // GAP (seam N2): the level only acts with Adjustable — Additive
            // adds the FULL blue although 64 of 255 is requested.
            CHECK(c.blueF() > 0.95);
            CHECK(c.redF() == doctest::Approx(0.5).epsilon(0.05));
        }
        SUBCASE("one group fades in over a standing one (2 s; after 1 s)")
        {
            for (BlendMode blend : {BlendMode::Replace, BlendMode::Additive})
            {
                ChainNode root = rootNode();
                root.children.push_back(colorGroup("Rot", 0x800000, BlendMode::Replace));
                root.children.push_back(colorGroup("Blau", 0x0000FF, blend, 2.0));
                MultiEffectVisualizer vis;
                vis.setChain(std::move(root));
                const QColor c = run(vis, 60);
                MESSAGE("Fade in over a standing group, blend mode "
                        << static_cast<int>(blend) << ", half time: " << colorText(c).toStdString());
                // EVIDENCE: the weight (here 0.5 after half the time) acts as a level
                // ABOVE what lies below — exactly the overlay.
                CHECK(c.blueF() == doctest::Approx(0.5).epsilon(0.05));
                CHECK(c.redF() == doctest::Approx(0.25).epsilon(0.08));
                // GAP (seam N2): the same image for Replace and Additive — below
                // full weight it always crossfades, the blend mode does not apply.
                // GAP (seam N1): the weight moves to its target with TIME;
                // it cannot be set.
            }
        }
        SUBCASE("Change A -> B (A off; B on; 2 s; after 1 s)")
        {
            // Both start with weight 0 and move to their target: A was never on,
            // so first 3 frames with A on, then switch over.
            ChainNode root = rootNode();
            root.children.push_back(colorGroup("Rot", 0xFF0000, BlendMode::Replace, 2.0));
            root.children.push_back(colorGroup("Blau", 0x0000FF, BlendMode::Replace, 2.0, false));
            MultiEffectVisualizer vis;
            vis.setChain(std::move(root));
            vis.initialize();
            vis.resize(QSize(kSize, kSize));
            for (int i = 0; i < 180; ++i) vis.render(1.0f / 60.0f);  // A fully there
            // switch over like the eye in the panel: in place, without a new chain
            vis.chain().children[0].enabled = false;
            vis.chain().children[1].enabled = true;
            for (int i = 0; i < 60; ++i) vis.render(1.0f / 60.0f);
            const QImage img = vis.debugGrabRootSurface();
            REQUIRE(!img.isNull());
            const QColor c = img.pixelColor(kSize / 2, kSize / 2);
            MESSAGE("Change A->B, half time: " << colorText(c).toStdString());
            // EVIDENCE: the transition of two groups is an exact 50/50 mix
            CHECK(c.redF() == doctest::Approx(0.5).epsilon(0.05));
            CHECK(c.blueF() == doctest::Approx(0.5).epsilon(0.05));
        }
    }

    TEST_CASE("C0 GL: depth rule — GAP: a .lvfx2 with Host Switcher stays black as a clip")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }

        // A chain as an .lvfx2 carries it: Switcher + two groups
        ChainNode stack = rootNode();
        {
            ChainNode sw;
            HostSwitcherParams sp;
            sp.groups = {"Hell", "Grau"};
            sp.startIndex = 2;
            sw.params = sp;
            stack.children.push_back(std::move(sw));
            stack.children.push_back(colorGroup("Hell", 0xFFFFFF, BlendMode::Replace, 0.0, false));
            stack.children.push_back(colorGroup("Grau", 0x404040, BlendMode::Replace, 0.0, false));
        }
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString file = tmp.filePath(QStringLiteral("Stapel.lvfx2"));
        REQUIRE(saveChainToFile(stack, file));

        SUBCASE("loaded alone the switcher switches to gray")
        {
            MultiEffectVisualizer vis;
            REQUIRE(vis.loadChainFile(file));
            const QColor c = run(vis, 3);
            MESSAGE(".lvfx2 alone: " << colorText(c).toStdString());
            CHECK(c.redF() == doctest::Approx(0x40 / 255.0).epsilon(0.1));
        }
        SUBCASE("as content of a host group (= clip)")
        {
            ChainNode tree;
            QStringList report;
            REQUIRE(MultiEffectVisualizer::buildPresetTree(file, tree, &report));
            ChainNode clip;
            HostGroupParams hp;
            hp.crossfadeSeconds = 0.0;
            clip.params = hp;
            clip.displayName = "Clip";
            clip.children = MultiEffectVisualizer::presetGroupChildren(std::move(tree));
            ChainNode root = rootNode();
            root.children.push_back(std::move(clip));
            MultiEffectVisualizer vis;
            vis.setChain(std::move(root));
            const QColor c = run(vis, 3);
            const ChainNode& inside = vis.chain().children[0];
            int groups = 0, lists = 0, switcher = 0;
            for (const ChainNode& k : inside.children)
            {
                if (std::holds_alternative<HostGroupParams>(k.params)) ++groups;
                if (std::holds_alternative<ListParams>(k.params)) ++lists;
                if (std::holds_alternative<HostSwitcherParams>(k.params)) ++switcher;
            }
            // GAP (depth rule): the groups of the file become Effect Lists,
            // the Switcher finds nothing left to switch, and because it used to
            // turn the groups on at runtime, the lists rest — black,
            // and the report says nothing about it.
            CHECK(groups == 0);
            CHECK(lists == 2);
            CHECK(switcher == 1);
            CHECK(c.redF() + c.greenF() + c.blueF() < 0.05);
            CHECK(report.isEmpty());
            MESSAGE(".lvfx2 as clip: " << colorText(c).toStdString() << " | Kinder "
                    << inside.children.size() << ", host groups " << groups << ", lists "
                    << lists << ", Switcher " << switcher << " | report: "
                    << report.join(QStringLiteral(" / ")).toStdString());
        }
    }

    TEST_CASE("C0 GL: resting clips cost nothing; measurement of load and start-up times")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        const QStringList presets = bundledFiles(32);
        if (presets.isEmpty())
        {
            MESSAGE("asset/presets not found — measurement skipped");
            return;
        }
        constexpr int kImage = 640;

        // Every preset once as a tree (a preset link does this when loading)
        std::vector<ChainNode> clips;
        QElapsedTimer clock;
        clock.start();
        for (const QString& p : presets)
        {
            ChainNode tree;
            if (!MultiEffectVisualizer::buildPresetTree(p, tree, nullptr)) continue;
            ChainNode clip;
            HostGroupParams hp;
            hp.crossfadeSeconds = 0.0;
            clip.params = hp;
            clip.displayName = QFileInfo(p).completeBaseName().toStdString();
            clip.enabled = false;  // rests
            clip.children = MultiEffectVisualizer::presetGroupChildren(std::move(tree));
            clips.push_back(std::move(clip));
        }
        const qint64 msRead = clock.elapsed();
        REQUIRE(!clips.empty());
        MESSAGE("MEASUREMENT " << clips.size() << " presets read and compiled: " << msRead
                << " ms (" << msRead / static_cast<qint64>(clips.size()) << " ms per Preset)");

        const auto measure = [&](int count, int runningCount) -> std::size_t {
            ChainNode root = rootNode();
            for (int i = 0; i < count; ++i)
            {
                ChainNode c = clips[static_cast<size_t>(i) % clips.size()];
                c.displayName += " #" + std::to_string(i);
                c.enabled = i < runningCount;
                root.children.push_back(std::move(c));
            }
            MultiEffectVisualizer vis;
            QElapsedTimer t;
            t.start();
            vis.setChain(std::move(root));
            const qint64 msSet = t.restart();
            vis.initialize();
            vis.resize(QSize(kImage, kImage));
            QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kImage, kImage);
            vis.render(1.0f / 60.0f);
            QOpenGLContext::currentContext()->functions()->glFinish();
            const qint64 msFirst = t.restart();
            for (int i = 0; i < 30; ++i) vis.render(1.0f / 60.0f);
            QOpenGLContext::currentContext()->functions()->glFinish();
            const qint64 msThirty = t.elapsed();
            MESSAGE("MEASUREMENT " << count << " Clips, " << runningCount << " running: setChain "
                    << msSet << " ms, first frame " << msFirst << " ms, then "
                    << (static_cast<double>(msThirty) / 30.0) << " ms per frame, runtimes "
                    << vis.debugRuntimeCount());
            return vis.debugRuntimeCount();
        };
        const std::size_t single = measure(1, 1);
        CHECK(single > 0);
        // EVIDENCE: a resting clip creates no runtime — nothing is
        // compiled until it runs. Many clips cost only the reading.
        CHECK(measure(8, 0) == 0);
        CHECK(measure(32, 0) == 0);
        CHECK(measure(8, 1) == single);
        measure(8, 2);
        // EVIDENCE: the number of resting clips changes nothing about the running ones
        CHECK(measure(32, 2) == measure(8, 2));

        // GAP (seam N3, unloading): what a clip has created stays around after
        // its end — over a long program the stock grows.
        {
            const int count = std::min<int>(8, static_cast<int>(clips.size()));
            ChainNode root = rootNode();
            for (int i = 0; i < count; ++i) root.children.push_back(clips[static_cast<size_t>(i)]);
            MultiEffectVisualizer vis;
            vis.setChain(std::move(root));
            vis.initialize();
            vis.resize(QSize(kImage, kImage));
            std::size_t afterFirst = 0;
            for (int i = 0; i < count; ++i)
            {
                for (int k = 0; k < count; ++k) vis.chain().children[static_cast<size_t>(k)].enabled = k == i;
                for (int f = 0; f < 3; ++f) vis.render(1.0f / 60.0f);
                if (i == 0) afterFirst = vis.debugRuntimeCount();
            }
            MESSAGE("MEASUREMENT " << count << " clips one after the other: runtimes after the first "
                    << afterFirst << ", after all " << vis.debugRuntimeCount());
            CHECK(vis.debugRuntimeCount() > afterFirst);
        }
    }
}

// =============================================================================
// C0b — the other render path (concept C3 b / C11 c): one renderer of its OWN
// per channel, with a mixer above. The question here: do several renderers run
// side by side without disturbing each other?
// =============================================================================

namespace
{

/// Chain with state of its own: moving bars with feedback over them.
ChainNode stateChain(uint32_t color, bool withFeedback)
{
    ChainNode root = rootNode();
    ChainNode clear;
    ClearParams cp;
    cp.onlyFirst = withFeedback;  // with feedback the image stays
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

/// Preset via the loading path of its extension.
bool loadPreset(MultiEffectVisualizer& vis, const QString& filePath)
{
    const QString extension = QFileInfo(filePath).suffix().toLower();
    if (extension == QLatin1String("avs")) return vis.loadAvsFile(filePath);
    if (extension == QLatin1String("milk")) return vis.loadMilkFile(filePath);
    return vis.loadChainFile(filePath);
}

void prepare(MultiEffectVisualizer& vis, int size)
{
    vis.setBeatPeriodOverride(30);
    vis.initialize();
    vis.resize(QSize(size, size));
    QOpenGLContext::currentContext()->functions()->glViewport(0, 0, size, size);
}

/// Number of pixels in which two images differ (-1 = different size).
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

TEST_SUITE("ComposerEvidenceB")
{
    TEST_CASE("C0b GL: two renderers side by side each show the same image as alone")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        constexpr int kImage = 160;
        constexpr int kFrames = 40;

        SUBCASE("own chains with state (feedback) — bit-identical")
        {
            const auto alone = [&](const ChainNode& chain) {
                MultiEffectVisualizer vis;
                vis.setChain(chain);
                prepare(vis, kImage);
                for (int i = 0; i < kFrames; ++i) vis.render(1.0f / 60.0f);
                return vis.debugGrabRootSurface();
            };
            const ChainNode ka = stateChain(0x40C0FF, true);
            const ChainNode kb = stateChain(0xFF8020, false);
            const QImage a0 = alone(ka);
            const QImage b0 = alone(kb);
            REQUIRE(!a0.isNull());
            REQUIRE(different(a0, b0) > 0);  // the chains show different things

            MultiEffectVisualizer va, vb;
            va.setChain(ka);
            vb.setChain(kb);
            prepare(va, kImage);
            prepare(vb, kImage);
            for (int i = 0; i < kFrames; ++i)
            {
                va.render(1.0f / 60.0f);
                vb.render(1.0f / 60.0f);
            }
            const int present = different(a0, va.debugGrabRootSurface());
            const int db = different(b0, vb.debugGrabRootSurface());
            MESSAGE("two renderers, own chains: deviating pixels A " << present << ", B " << db);
            // EVIDENCE: every renderer keeps its state to itself — bit-identical
            CHECK(present == 0);
            CHECK(db == 0);
        }
        SUBCASE("bundled presets — deviation against the run alone")
        {
            const QStringList presets = bundledFiles(6);
            if (presets.size() < 2)
            {
                MESSAGE("asset/presets not found — skipped");
                return;
            }
            const auto alone = [&](const QString& filePath) {
                MultiEffectVisualizer vis;
                REQUIRE(loadPreset(vis, filePath));
                prepare(vis, kImage);
                for (int i = 0; i < kFrames; ++i) vis.render(1.0f / 60.0f);
                return vis.debugGrabRootSurface();
            };
            for (int p = 0; p + 1 < presets.size(); p += 2)
            {
                const QImage a0 = alone(presets[p]);
                const QImage a0b = alone(presets[p]);  // Repeatability alone
                const QImage b0 = alone(presets[p + 1]);
                MultiEffectVisualizer va, vb;
                REQUIRE(loadPreset(va, presets[p]));
                REQUIRE(loadPreset(vb, presets[p + 1]));
                prepare(va, kImage);
                prepare(vb, kImage);
                for (int i = 0; i < kFrames; ++i)
                {
                    va.render(1.0f / 60.0f);
                    vb.render(1.0f / 60.0f);
                }
                const int present = different(a0, va.debugGrabRootSurface());
                const int db = different(b0, vb.debugGrabRootSurface());
                MESSAGE(QFileInfo(presets[p]).fileName().toStdString() << " + "
                        << QFileInfo(presets[p + 1]).fileName().toStdString()
                        << ": alone twice " << different(a0, a0b) << ", side by side A "
                        << present << ", B " << db << " of " << kImage * kImage << " pixels");
                CAPTURE(presets[p].toStdString());
                // EVIDENCE: real presets as well (scripts, randomness, feedback) — bit-identical
                CHECK(different(a0, a0b) == 0);
                CHECK(present == 0);
                CHECK(db == 0);
            }
        }
    }

    TEST_CASE("C0b GL: a mix file with Host Switcher runs in its own renderer beside another one")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        ChainNode stack = rootNode();
        {
            ChainNode sw;
            HostSwitcherParams sp;
            sp.groups = {"Hell", "Grau"};
            sp.startIndex = 2;
            sp.nextOnSongChange = true;
            sw.params = sp;
            stack.children.push_back(std::move(sw));
            stack.children.push_back(colorGroup("Hell", 0xFFFFFF, BlendMode::Replace, 0.0, false));
            stack.children.push_back(colorGroup("Grau", 0x404040, BlendMode::Replace, 0.0, false));
        }
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString file = tmp.filePath(QStringLiteral("Stapel.lvfx2"));
        REQUIRE(saveChainToFile(stack, file));

        MultiEffectVisualizer mix, other;
        REQUIRE(mix.loadChainFile(file));
        ChainNode red = rootNode();
        ChainNode clear;
        ClearParams cp;
        cp.color = 0xFF0000;
        clear.params = cp;
        red.children.push_back(std::move(clear));
        other.setChain(std::move(red));
        prepare(mix, kSize);
        prepare(other, kSize);
        const auto center = [](MultiEffectVisualizer& v) {
            return v.debugGrabRootSurface().pixelColor(kSize / 2, kSize / 2);
        };
        for (int i = 0; i < 3; ++i)
        {
            mix.render(1.0f / 60.0f);
            other.render(1.0f / 60.0f);
        }
        MESSAGE("Mix file in its own renderer: " << colorText(center(mix)).toStdString()
                << " | beside it: " << colorText(center(other)).toStdString());
        CHECK(center(mix).redF() == doctest::Approx(0x40 / 255.0).epsilon(0.1));  // Switcher: gray
        CHECK(center(other).redF() > 0.95);
        CHECK(center(other).blueF() < 0.05);

        // The song change is shared state: it reaches EVERY renderer
        MultiEffectVisualizer::notifySongChanged();
        for (int i = 0; i < 3; ++i)
        {
            mix.render(1.0f / 60.0f);
            other.render(1.0f / 60.0f);
        }
        MESSAGE("after song change: " << colorText(center(mix)).toStdString());
        CHECK(center(mix).redF() > 0.9);  // switched on to bright
    }

    TEST_CASE("C0b GL: shared state — every renderer draws the karaoke layer itself")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        namespace ly = lumi::multieffect::lyrics;
        MultiEffectVisualizer::notifyPlayState(false);
        MultiEffectVisualizer::setLyricsTitleOffset(0);
        MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
        MultiEffectVisualizer::setKaraokeLayer(true);
        MultiEffectVisualizer::notifyPlayPosition(11000);

        MultiEffectVisualizer va, vb;
        va.setChain(stateChain(0x40C0FF, false));
        vb.setChain(stateChain(0xFF8020, false));
        prepare(va, 320);
        prepare(vb, 320);
        for (int i = 0; i < 5; ++i)
        {
            va.render(1.0f / 60.0f);
            vb.render(1.0f / 60.0f);
        }
        const int pa = different(va.debugGrabRootSurface(), va.debugGrabWithKaraoke());
        const int pb = different(vb.debugGrabRootSurface(), vb.debugGrabWithKaraoke());
        MESSAGE("Karaoke layer: renderer A draws " << va.debugKaraokeDrawn() << " ("
                << pa << " Pixel), Renderer B " << vb.debugKaraokeDrawn() << " (" << pb
                << " Pixel)");
        // FINDING: the switch is shared, so EVERY renderer puts the
        // lyrics over its image. A mixer above several renderers
        // would get them several times — there the mixer must draw the layer,
        // and the renderers of the channels must be able to leave it out.
        CHECK(va.debugKaraokeDrawn());
        CHECK(vb.debugKaraokeDrawn());
        CHECK(pa > 0);
        CHECK(pb > 0);

        MultiEffectVisualizer::setKaraokeLayer(false);
        MultiEffectVisualizer::setLyrics(ly::Lyrics{});
        MultiEffectVisualizer::notifyPlayPosition(0);
    }

    TEST_CASE("C0b GL measurement: what one more renderer costs")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        const QStringList presets = bundledFiles(4);
        if (presets.isEmpty())
        {
            MESSAGE("asset/presets not found — skipped");
            return;
        }
        constexpr int kImage = 640;
        std::vector<std::unique_ptr<MultiEffectVisualizer>> renderer;
        QElapsedTimer t;
        for (int n = 0; n < 4; ++n)
        {
            t.start();
            auto vis = std::make_unique<MultiEffectVisualizer>();
            REQUIRE(loadPreset(*vis, presets[n % presets.size()]));
            const qint64 msLoad = t.restart();
            prepare(*vis, kImage);
            const qint64 msInit = t.restart();
            vis->render(1.0f / 60.0f);
            QOpenGLContext::currentContext()->functions()->glFinish();
            const qint64 msFirst = t.restart();
            renderer.push_back(std::move(vis));
            for (int i = 0; i < 20; ++i)
                for (auto& r : renderer) r->render(1.0f / 60.0f);
            QOpenGLContext::currentContext()->functions()->glFinish();
            MESSAGE("MEASUREMENT renderer " << (n + 1) << " ("
                    << QFileInfo(presets[n % presets.size()]).fileName().toStdString()
                    << "): load " << msLoad << " ms, initialize " << msInit
                    << " ms, first frame " << msFirst << " ms; then all " << renderer.size()
                    << " together " << (static_cast<double>(t.elapsed()) / 20.0) << " ms per frame");
        }
    }
}
