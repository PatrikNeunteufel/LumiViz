/**
 ****************************************************************************************
 * @file   test_ComposerBelege.cpp
 * @brief  Composer, Stufe C0: Belege zum Renderweg ueber Host-Gruppen
 *         (docs/ui/Composer_Konzept.md §5, Entscheid C3)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Diese Tests bauen NICHTS am Composer. Sie halten fest, was die Host-Gruppen
 * heute koennen und was nicht — die vier Luecken aus dem Konzept §5 (Pegel
 * von aussen, Mischart mit Pegel, Laden nach Bedarf, Tiefenregel). Wo ein
 * Test eine LUECKE festnagelt, steht das am Test: er wird mit der Naht, die
 * die Luecke schliesst, bewusst umgeschrieben.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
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

/// Host-Gruppe, die ihr Bild einfarbig fuellt.
ChainNode colorGroup(const std::string& name, uint32_t color, BlendMode blend,
                     double crossfadeSeconds = 0.0, bool an = true)
{
    ChainNode g;
    HostGroupParams hp;
    hp.blendOut = blend;
    hp.crossfadeSeconds = crossfadeSeconds;
    g.params = hp;
    g.displayName = name;
    g.enabled = an;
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

/// GL-Kontext fuer einen Testfall; `gut` = false ohne GL (Headless).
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

/// Kette `frames` Bilder laufen lassen, Farbe der Bildmitte.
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

/// Mitgelieferte Presets (asset/presets), vom Ort dieser Datei aus.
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
            // LUECKE (Naht N2): der Pegel wirkt nur bei Adjustable — Additive
            // legt Blau VOLL dazu, obwohl 64 von 255 verlangt sind.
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
                // BELEG: das Gewicht (hier 0,5 nach halber Zeit) wirkt als Pegel
                // UEBER dem, was darunter steht — genau die Ueberlagerung.
                CHECK(c.blueF() == doctest::Approx(0.5).epsilon(0.05));
                CHECK(c.redF() == doctest::Approx(0.25).epsilon(0.08));
                // LUECKE (Naht N2): fuer Replace und Additive dasselbe Bild — unter
                // vollem Gewicht wird immer ueberblendet, die Mischart gilt nicht.
                // LUECKE (Naht N1): das Gewicht laeuft mit der ZEIT auf sein Ziel;
                // setzen laesst es sich nicht.
            }
        }
        SUBCASE("Change A -> B (A off; B on; 2 s; after 1 s)")
        {
            // Beide starten mit Gewicht 0 bzw. laufen auf ihr Ziel: A war nie an,
            // deshalb zuerst 3 Bilder mit A an, dann umschalten.
            ChainNode root = rootNode();
            root.children.push_back(colorGroup("Rot", 0xFF0000, BlendMode::Replace, 2.0));
            root.children.push_back(colorGroup("Blau", 0x0000FF, BlendMode::Replace, 2.0, false));
            MultiEffectVisualizer vis;
            vis.setChain(std::move(root));
            vis.initialize();
            vis.resize(QSize(kSize, kSize));
            for (int i = 0; i < 180; ++i) vis.render(1.0f / 60.0f);  // A voll da
            // umschalten wie das Auge im Panel: an Ort und Stelle, ohne neue Kette
            vis.chain().children[0].enabled = false;
            vis.chain().children[1].enabled = true;
            for (int i = 0; i < 60; ++i) vis.render(1.0f / 60.0f);
            const QImage img = vis.debugGrabRootSurface();
            REQUIRE(!img.isNull());
            const QColor c = img.pixelColor(kSize / 2, kSize / 2);
            MESSAGE("Change A->B, half time: " << colorText(c).toStdString());
            // BELEG: der Uebergang zweier Gruppen ist ein exakter 50/50-Mix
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

        // Eine Kette, wie ein .lvfx2 sie traegt: Switcher + zwei Gruppen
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
            // LUECKE (Tiefenregel): die Gruppen der Datei werden zu Effect Lists,
            // der Switcher findet nichts mehr zu schalten, und weil er die
            // Gruppen zur Laufzeit einschaltete, ruhen die Listen — schwarz,
            // und der Bericht sagt nichts dazu.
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

        // Jedes Preset einmal als Baum (das tut ein Presetverweis beim Laden)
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
            clip.enabled = false;  // ruht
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
        // BELEG: ein ruhender Clip legt keine Laufzeit an — nichts wird
        // kompiliert, bis er laeuft. Viele Clips kosten nur das Lesen.
        CHECK(measure(8, 0) == 0);
        CHECK(measure(32, 0) == 0);
        CHECK(measure(8, 1) == single);
        measure(8, 2);
        // BELEG: die Zahl der ruhenden Clips aendert nichts an den laufenden
        CHECK(measure(32, 2) == measure(8, 2));

        // LUECKE (Naht N3, Entladen): was ein Clip angelegt hat, bleibt nach
        // seinem Ende liegen — ueber ein langes Programm waechst der Bestand.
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
// C0b — der andere Renderweg (Konzept C3 b / C11 c): je Kanal ein EIGENER
// Renderer, darueber ein Mischer. Die Frage hier: laufen mehrere Renderer
// nebeneinander, ohne einander zu stoeren?
// =============================================================================

namespace
{

/// Kette mit eigenem Zustand: Balken, die wandern, und ein Feedback darueber.
ChainNode stateChain(uint32_t color, bool withFeedback)
{
    ChainNode root = rootNode();
    ChainNode clear;
    ClearParams cp;
    cp.onlyFirst = withFeedback;  // mit Feedback bleibt das Bild stehen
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

/// Preset ueber den Ladeweg seiner Endung.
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

/// Zahl der Pixel, in denen sich zwei Bilder unterscheiden (-1 = Groesse verschieden).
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
            REQUIRE(different(a0, b0) > 0);  // die Ketten zeigen Verschiedenes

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
            const int da = different(a0, va.debugGrabRootSurface());
            const int db = different(b0, vb.debugGrabRootSurface());
            MESSAGE("two renderers, own chains: deviating pixels A " << da << ", B " << db);
            // BELEG: jeder Renderer haelt seinen Zustand fuer sich — bitgleich
            CHECK(da == 0);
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
                const QImage a0b = alone(presets[p]);  // Wiederholbarkeit allein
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
                const int da = different(a0, va.debugGrabRootSurface());
                const int db = different(b0, vb.debugGrabRootSurface());
                MESSAGE(QFileInfo(presets[p]).fileName().toStdString() << " + "
                        << QFileInfo(presets[p + 1]).fileName().toStdString()
                        << ": alone twice " << different(a0, a0b) << ", side by side A "
                        << da << ", B " << db << " of " << kImage * kImage << " pixels");
                CAPTURE(presets[p].toStdString());
                // BELEG: auch echte Presets (Skripte, Zufall, Feedback) — bitgleich
                CHECK(different(a0, a0b) == 0);
                CHECK(da == 0);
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
        CHECK(center(mix).redF() == doctest::Approx(0x40 / 255.0).epsilon(0.1));  // Switcher: Grau
        CHECK(center(other).redF() > 0.95);
        CHECK(center(other).blueF() < 0.05);

        // Der Songwechsel ist geteilter Zustand: er erreicht JEDEN Renderer
        MultiEffectVisualizer::notifySongChanged();
        for (int i = 0; i < 3; ++i)
        {
            mix.render(1.0f / 60.0f);
            other.render(1.0f / 60.0f);
        }
        MESSAGE("after song change: " << colorText(center(mix)).toStdString());
        CHECK(center(mix).redF() > 0.9);  // weitergeschaltet auf Hell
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
        // BEFUND: der Schalter ist geteilt, also legt JEDER Renderer den
        // Songtext ueber sein Bild. Ein Mischer ueber mehreren Renderern
        // bekaeme ihn mehrfach — die Ebene muss dort der Mischer zeichnen,
        // und die Renderer der Kanaele muessen sie auslassen koennen.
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
