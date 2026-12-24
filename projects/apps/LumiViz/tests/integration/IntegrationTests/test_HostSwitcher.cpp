/**
 ****************************************************************************************
 * @file   test_HostSwitcher.cpp
 * @brief  Host Switcher (S82): unique group names, renaming that works like a
 *         refactoring, serialization and switching at runtime (GL)
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * @details
 * The switcher addresses host groups by their name — so the compile run keeps the
 * names unique ("Host Group", "Host Group 2", …), and renaming updates every
 * switcher list. Switching happens only at runtime
 * (decision Patrik S82, 2a): the saved `enabled` stays untouched.
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"

#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>

using namespace lumi::multieffect;

namespace {

ChainNode group(const std::string& name, uint32_t color = 0xFFFFFF, bool an = false)
{
    ChainNode g;
    HostGroupParams hp;
    hp.crossfadeSeconds = 0.0;  // immediately — the test checks the switching, not the blend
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

}  // namespace

TEST_SUITE("HostSwitcher")
{
    TEST_CASE("Compiling makes group names unique: the first keeps its name; further ones count up")
    {
        ChainNode root = rootNode();
        root.children.push_back(group("Host Group"));
        root.children.push_back(group("Host Group"));
        root.children.push_back(group("Host Group 2"));  // already occupies "2"
        root.children.push_back(group("Host Group"));
        root.children.push_back(group(""));  // empty → type name → counter
        const CompileResult r = compileChain(root);
        CHECK(root.children[0].displayName == "Host Group");
        CHECK(root.children[1].displayName == "Host Group 3");
        CHECK(root.children[2].displayName == "Host Group 2");
        CHECK(root.children[3].displayName == "Host Group 4");
        CHECK(root.children[4].displayName == "Host Group 5");
        CHECK(r.warnings.size() >= 3);  // every rename is reported

        // stable: a second run changes nothing more
        compileChain(root);
        CHECK(root.children[1].displayName == "Host Group 3");
    }

    TEST_CASE("freeHostGroupName: own name is free; a foreign one is not")
    {
        ChainNode root = rootNode();
        root.children.push_back(group("Intro"));
        root.children.push_back(group("Refrain"));
        compileChain(root);
        CHECK(freeHostGroupName(root, "Intro", &root.children[0]) == "Intro");
        CHECK(freeHostGroupName(root, "Intro", &root.children[1]) == "Intro 2");
        CHECK(freeHostGroupName(root, "Bridge") == "Bridge");
    }

    TEST_CASE("Renaming updates every switcher list (refactoring)")
    {
        ChainNode root = rootNode();
        root.children.push_back(group("A"));
        root.children.push_back(group("B"));
        for (int i = 0; i < 2; ++i)
        {
            ChainNode sw;
            HostSwitcherParams sp;
            sp.groups = {"A", "B", "A"};
            sw.params = sp;
            root.children.push_back(std::move(sw));
        }
        CHECK(renameHostGroupInSwitchers(root, "A", "Intro") == 4);
        const auto& g = std::get<HostSwitcherParams>(root.children[2].params).groups;
        CHECK(g == std::vector<std::string>{"Intro", "B", "Intro"});
    }

    TEST_CASE("Serialization: round trip of all fields; start index clamped")
    {
        ChainNode root = rootNode();
        ChainNode sw;
        HostSwitcherParams sp;
        sp.groups = {"Intro", "Refrain"};
        sp.startIndex = 2;
        sp.intervalSeconds = 12.5;
        sp.nextOnSongChange = true;
        sp.order = 1;
        sp.initCode = "n=0;";
        sp.frameCode = "nextgroup=above(beatcount,31);";
        sp.beatCode = "n=n+1;";
        sw.params = sp;
        sw.songCode = "switch=1;";  // Song slot at the node (general, S82)
        root.children.push_back(std::move(sw));
        compileChain(root);

        const QJsonObject json = nodeToJson(root);
        QStringList report;
        ChainNode back = nodeFromJson(json, &report);
        REQUIRE(back.children.size() == 1);
        const auto* p = std::get_if<HostSwitcherParams>(&back.children.at(0).params);
        REQUIRE(p != nullptr);
        CHECK(p->groups == sp.groups);
        CHECK(p->startIndex == 2);
        CHECK(p->intervalSeconds == doctest::Approx(12.5));
        CHECK(p->nextOnSongChange);
        CHECK(p->order == 1);
        CHECK(back.children[0].songCode == "switch=1;");
        CHECK(p->frameCode == sp.frameCode);

        // A start index beyond the list is clamped when compiling
        std::get<HostSwitcherParams>(back.children[0].params).startIndex = 9;
        compileChain(back);
        CHECK(std::get<HostSwitcherParams>(back.children[0].params).startIndex == 2);
    }

    TEST_CASE("GL: switcher switches by start group; script; time and song change")
    {
        static int argc = 1;
        static char arg0[] = "UnitTests";
        static char* argv[] = {arg0, nullptr};
        QGuiApplication app(argc, argv);
        QSurfaceFormat fmt;
        fmt.setVersion(3, 3);
        fmt.setProfile(QSurfaceFormat::CoreProfile);
        QOpenGLContext ctx;
        ctx.setFormat(fmt);
        if (!ctx.create())
        {
            MESSAGE("No GL context possible (headless?) — GL part skipped");
            return;
        }
        QOffscreenSurface surface;
        surface.setFormat(ctx.format());
        surface.create();
        REQUIRE(surface.isValid());
        REQUIRE(ctx.makeCurrent(&surface));

        constexpr int kSize = 64;
        // Runs a setup for `frames` frames: index of the switcher + mean luma
        struct Run
        {
            int index = 0;
            double luma = 0.0;
        };
        const auto runFrames = [&](HostSwitcherParams sp, int frames,
                                bool songBetween = false,
                                const std::string& songCode = {}) -> Run {
            ChainNode root = rootNode();
            ChainNode sw;
            sw.params = std::move(sp);
            sw.songCode = songCode;
            root.children.push_back(std::move(sw));
            // both groups SAVED as off — only the switcher switches them
            root.children.push_back(group("Hell", 0xFFFFFF));
            root.children.push_back(group("Grau", 0x404040));
            MultiEffectVisualizer vis;
            vis.setChain(std::move(root));
            vis.initialize();
            vis.resize(QSize(kSize, kSize));
            QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
            for (int i = 0; i < frames; ++i)
            {
                if (songBetween && i == frames / 2) MultiEffectVisualizer::notifySongChanged();
                vis.render(1.0f / 60.0f);
            }
            const QImage img = vis.debugGrabRootSurface();
            REQUIRE(!img.isNull());
            const QColor c = img.pixelColor(kSize / 2, kSize / 2);
            // the saved `enabled` stays untouched (decision 2a)
            CHECK_FALSE(vis.chain().children[1].enabled);
            CHECK_FALSE(vis.chain().children[2].enabled);
            return {vis.debugSwitcherIndex(vis.chain().children[0].nodeId),
                    (c.redF() + c.greenF() + c.blueF()) / 3.0};
        };

        HostSwitcherParams basis;
        basis.groups = {"Hell", "Grau"};

        SUBCASE("Start group runs and the other one rests")
        {
            const Run l = runFrames(basis, 3);
            CHECK(l.index == 1);
            CHECK(l.luma > 0.9);
            HostSwitcherParams two = basis;
            two.startIndex = 2;
            const Run l2 = runFrames(two, 3);
            CHECK(l2.index == 2);
            CHECK(l2.luma == doctest::Approx(0x40 / 255.0).epsilon(0.1));
        }
        SUBCASE("Script: switch = 2 selects the second group")
        {
            HostSwitcherParams s = basis;
            s.frameCode = "switch=2;";
            const Run l = runFrames(s, 3);
            CHECK(l.index == 2);
            CHECK(l.luma < 0.5);
        }
        SUBCASE("Script: nextgroup only applies to the frame in which it is set")
        {
            HostSwitcherParams s = basis;
            s.frameCode = "f=f+1; nextgroup=equal(f,2);";  // exactly once
            CHECK(runFrames(s, 6).index == 2);
        }
        SUBCASE("Time: moves on after the interval and then counts anew")
        {
            HostSwitcherParams s = basis;
            s.intervalSeconds = 0.05;  // 3 frames at 60 fps
            CHECK(runFrames(s, 2).index == 1);
            CHECK(runFrames(s, 4).index == 2);
            CHECK(runFrames(s, 7).index == 1);  // switched twice: back again
        }
        SUBCASE("Song change: moves on only with the check mark; the song slot sees it")
        {
            CHECK(runFrames(basis, 4, true).index == 1);
            HostSwitcherParams s = basis;
            s.nextOnSongChange = true;
            CHECK(runFrames(s, 4, true).index == 2);
            HostSwitcherParams script = basis;
            script.startIndex = 2;
            CHECK(runFrames(script, 4, true, "switch=1;").index == 1);
        }
        SUBCASE("Bundled presets (S87): scripts run without errors")
        {
            namespace np = lumi::multieffect::nodepresets;
            const auto entries = np::list(QStringLiteral("hostSwitcher"));
            REQUIRE(entries.size() >= 6);
            for (const np::Entry& e : entries)
            {
                CAPTURE(e.name.toStdString());
                EffectParams params = basis;
                REQUIRE(np::load(e.path, QStringLiteral("hostSwitcher"), params, nullptr));
                // the song slot belongs to the node — read it in from the file as well
                QFile f(e.path);
                REQUIRE(f.open(QIODevice::ReadOnly));
                const std::string song = QJsonDocument::fromJson(f.readAll())
                                             .object()
                                             .value(QStringLiteral("node"))
                                             .toObject()
                                             .value(QStringLiteral("songCode"))
                                             .toString()
                                             .toStdString();
                // the group list is not part of the preset: it stays
                CHECK(std::get<HostSwitcherParams>(params).groups == basis.groups);

                ChainNode root = rootNode();
                ChainNode sw;
                sw.params = params;
                sw.songCode = song;
                root.children.push_back(std::move(sw));
                root.children.push_back(group("Hell", 0xFFFFFF));
                root.children.push_back(group("Grau", 0x404040));
                MultiEffectVisualizer vis;
                vis.setChain(std::move(root));
                vis.initialize();
                vis.resize(QSize(kSize, kSize));
                QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize,
                                                                          kSize);
                const uint64_t id = vis.chain().children[0].nodeId;
                vis.render(1.0f / 60.0f);
                MultiEffectVisualizer::notifySongChanged();
                vis.render(1.0f / 60.0f);
                CHECK(vis.debugSwitcherError(id).empty());
                const int previous = vis.debugSwitcherIndex(id);
                if (e.name == QLatin1String("One per Song"))
                {
                    CHECK(previous == 2);  // the song change has switched
                }
                else if (e.name == QLatin1String("Random Seconds"))
                {
                    // at most max_seconds = 40: a frame of 50 s switches for certain,
                    // the next one (again 50 s since the change) switches back
                    CHECK(previous == 1);
                    vis.render(50.0f);
                    CHECK(vis.debugSwitcherIndex(id) == 2);
                    vis.render(50.0f);
                    CHECK(vis.debugSwitcherIndex(id) == 1);
                }
                else
                {
                    CHECK(previous == 1);  // without a beat and without time the start group stays
                }
            }
        }
        SUBCASE("A switcher that is switched off switches nothing: the saved state applies")
        {
            ChainNode root = rootNode();
            ChainNode sw;
            sw.params = basis;
            sw.enabled = false;
            root.children.push_back(std::move(sw));
            root.children.push_back(group("Hell", 0xFFFFFF, false));
            root.children.push_back(group("Grau", 0x404040, true));
            MultiEffectVisualizer vis;
            vis.setChain(std::move(root));
            vis.initialize();
            vis.resize(QSize(kSize, kSize));
            QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
            vis.render(1.0f / 60.0f);
            vis.render(1.0f / 60.0f);
            const QColor c = vis.debugGrabRootSurface().pixelColor(kSize / 2, kSize / 2);
            CHECK(c.redF() < 0.5);  // gray (saved as on), not bright
        }
    }

    // S89 (Patrik's idea): "Keep group state" — when a group is left, its state is
    // kept, and when it is entered again it continues from there.
    // `clearbuffers` and the button in the panel make the resting groups fresh
    // (decision a: scripts, particles and buffers too — not only the image).
    TEST_CASE("GL S89: Keep group state — image and lists and runtimes stay; clearbuffers clears")
    {
        static int argc = 1;
        static char arg0[] = "UnitTests";
        static char* argv[] = {arg0, nullptr};
        QGuiApplication app(argc, argv);
        QSurfaceFormat fmt;
        fmt.setVersion(3, 3);
        fmt.setProfile(QSurfaceFormat::CoreProfile);
        QOpenGLContext ctx;
        ctx.setFormat(fmt);
        if (!ctx.create())
        {
            MESSAGE("No GL context possible (headless?) — GL part skipped");
            return;
        }
        QOffscreenSurface surface;
        surface.setFormat(ctx.format());
        surface.create();
        REQUIRE(surface.isValid());
        REQUIRE(ctx.makeCurrent(&surface));
        constexpr int kSize = 64;

        // "Spur" never clears and brightens per DRAWN frame (fadeout to white) —
        // so the brightness counts the frames since the last empty image.
        // Optionally the fadeout sits inside an Effect List: then THAT list's
        // surface carries the image.
        const auto lane = [](bool inList) {
            ChainNode g;
            HostGroupParams hp;
            hp.crossfadeSeconds = 0.0;
            g.params = hp;
            g.displayName = "Spur";
            ChainNode fade;
            fade.params = FadeoutParams{4, 0xFFFFFF};
            if (inList)
            {
                ChainNode list;
                list.params = ListParams{};  // no Clear, In: Ignore, Out: Replace
                list.children.push_back(fade);
                g.children.push_back(std::move(list));
            }
            else
            {
                g.children.push_back(fade);
            }
            return g;
        };
        struct Run
        {
            double luma = 0.0;      ///< Image center at the end
            bool fadeRuntime = false;  ///< the fadeout node (still) carries a runtime
        };
        // Schedule of the script: frames 1–20 Spur · 21–30 gray · from 31 Spur again
        const auto run = [&](bool keep, bool inList, const std::string& extra, int frames,
                              int buttonAfterFrame = -1) {
            ChainNode root = rootNode();
            ChainNode sw;
            HostSwitcherParams sp;
            sp.groups = {"Spur", "Grau"};
            sp.keepState = keep;
            sp.initCode = "f=0;";
            sp.frameCode = "f=f+1; switch=if(below(f,21),1,if(below(f,31),2,1));" + extra;
            sw.params = sp;
            root.children.push_back(std::move(sw));
            root.children.push_back(lane(inList));
            root.children.push_back(group("Grau", 0x404040));
            MultiEffectVisualizer vis;
            vis.setChain(std::move(root));
            vis.setBeatPeriodOverride(100000);
            vis.initialize();
            vis.resize(QSize(kSize, kSize));
            QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
            for (int i = 0; i < frames; ++i)
            {
                if (i == buttonAfterFrame)
                    vis.clearSwitcherBuffer(vis.chain().children[0].nodeId);  // Button in the panel
                vis.render(1.0f / 60.0f);
            }
            const QImage img = vis.debugGrabRootSurface();
            REQUIRE(!img.isNull());
            const QColor c = img.pixelColor(kSize / 2, kSize / 2);
            const ChainNode& g = vis.chain().children[1];
            const uint64_t fadeId = inList ? g.children[0].children[0].nodeId : g.children[0].nodeId;
            return Run{(c.redF() + c.greenF() + c.blueF()) / 3.0, vis.debugHasRuntime(fadeId)};
        };

        // --- without buffers (as before): after the return the image starts empty
        const Run without = run(false, false, "", 35);   // 5 frames since the empty image
        const Run brief = run(false, false, "", 5);    // Comparison: 5 frames from the start
        CHECK(without.luma == doctest::Approx(brief.luma).epsilon(0.05));
        CHECK(without.luma > 0.02);
        CHECK(without.luma < 0.2);

        // --- with buffers: the group continues where it was (20 + 5 frames)
        const Run with = run(true, false, "", 35);
        // the fadeout brightens by the same amount per frame: 25 frames = five times 5 frames
        CHECK(with.luma == doctest::Approx(brief.luma * 5.0).epsilon(0.05));
        CHECK(with.luma > without.luma * 3.0);

        // --- the same when a nested Effect List carries the image:
        //     without buffers its runtime would be dropped at the end of the frame
        const Run withList = run(true, true, "", 35);
        const Run withoutList = run(false, true, "", 35);
        CHECK(withList.luma == doctest::Approx(with.luma).epsilon(0.05));
        CHECK(withoutList.luma == doctest::Approx(without.luma).epsilon(0.05));

        // --- while the group rests, the runtime of its nodes is kept …
        CHECK(run(true, false, "", 26).fadeRuntime);
        // … clearbuffers makes it fresh: runtime gone, the image starts empty
        const std::string clearCode = "clearbuffers=equal(f,25);";
        CHECK_FALSE(run(true, false, clearCode, 26).fadeRuntime);
        CHECK(run(true, false, clearCode, 35).luma == doctest::Approx(without.luma).epsilon(0.05));
        CHECK(run(true, true, clearCode, 35).luma == doctest::Approx(without.luma).epsilon(0.05));
        // the button in the panel does the same
        CHECK(run(true, false, "", 35, 24).luma == doctest::Approx(without.luma).epsilon(0.05));
        // the RUNNING group is not touched: clearing while Spur is running
        CHECK(run(true, false, "clearbuffers=equal(f,10);", 20).luma ==
              doctest::Approx(run(false, false, "", 20).luma).epsilon(0.05));
    }

    TEST_CASE("Serialization S89: keepState survives the round trip; default off")
    {
        ChainNode root = rootNode();
        ChainNode sw;
        HostSwitcherParams sp;
        CHECK_FALSE(sp.keepState);
        sp.keepState = true;
        sw.params = sp;
        root.children.push_back(std::move(sw));
        compileChain(root);
        ChainNode back = nodeFromJson(nodeToJson(root), nullptr);
        REQUIRE(back.children.size() == 1);
        CHECK(std::get<HostSwitcherParams>(back.children[0].params).keepState);
        // old files without the field: off
        QJsonObject old = nodeToJson(root);
        QJsonArray children = old.value("children").toArray();
        QJsonObject k = children[0].toObject();
        // depending on the format the field is directly at the node or in a
        // sub-object — remove it everywhere
        bool removed = k.contains("keepState");
        k.remove("keepState");
        for (const QString& key : k.keys())
        {
            if (!k.value(key).isObject()) continue;
            QJsonObject below = k.value(key).toObject();
            removed = removed || below.contains("keepState");
            below.remove("keepState");
            k[key] = below;
        }
        REQUIRE(removed);
        children[0] = k;
        old["children"] = children;
        ChainNode withoutField = nodeFromJson(old, nullptr);
        REQUIRE(withoutField.children.size() == 1);
        CHECK_FALSE(std::get<HostSwitcherParams>(withoutField.children[0].params).keepState);
    }
}
