/**
 ****************************************************************************************
 * @file   test_ChainSerializer.cpp
 * @brief  Round-trip tests for the JSON persistence of multi-effect chains (roadmap 5.6)
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "UI/PresetSaving.hpp"

#include <QFile>

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include <filesystem>
#include <functional>
#include <set>

using namespace lumi::multieffect;

namespace
{

std::filesystem::path repoRoot()
{
    std::filesystem::path p(__FILE__);
    for (int i = 0; i < 7; ++i) p = p.parent_path();
    return p;
}

ChainNode buildRichChain()
{
    ChainNode root;
    ListParams rootList;
    rootList.clearEveryFrame = true;
    root.params = rootList;

    ChainNode fade;
    fade.params = FadeoutParams{20, 0x123456};
    root.children.push_back(std::move(fade));

    ChainNode scope;
    SuperScopeParams sp;
    sp.pointCode = "x=i;y=v";
    sp.frameCode = "t=t+0.1";
    sp.pointCount = 512;
    sp.renderMode = 2;
    sp.lineWidth = 3.5f;
    sp.audioChannel = 1;
    scope.params = std::move(sp);
    root.children.push_back(std::move(scope));

    ChainNode nested;
    ListParams nestedList;
    nestedList.blendIn = BlendMode::Buffer;
    nestedList.blendOut = BlendMode::FiftyFifty;
    nestedList.inAdjustAlpha = 200;
    nestedList.bufferIn = 4;
    nestedList.bufferOut = 2;
    nestedList.bufferInInvert = true;
    nestedList.bufferOutInvert = false;
    nestedList.onBeatRender = true;
    nestedList.onBeatFrames = 5;
    nestedList.useCode = true;
    nestedList.frameCode = "enabled=1";
    nested.params = nestedList;

    ChainNode mod;
    ColorModifierParams cm;
    cm.levelCode = "red=red*0.5";
    cm.recompute = false;
    mod.params = std::move(cm);
    nested.children.push_back(std::move(mod));

    root.children.push_back(std::move(nested));

    compileChain(root);
    return root;
}

} // namespace

TEST_SUITE("ChainSerializer")
{
    TEST_CASE("typeKey is stable and unique for the core types")
    {
        CHECK(effectTypeKey(EffectParams{ListParams{}}) == "list");
        CHECK(effectTypeKey(EffectParams{SuperScopeParams{}}) == "superScope");
        CHECK(effectTypeKey(EffectParams{ColorModifierParams{}}) == "colorModifier");
        CHECK(effectTypeKey(EffectParams{MosaicParams{}}) == "mosaic");
        CHECK(effectTypeKey(EffectParams{PassthroughParams{}}) == "passthrough");
    }

    TEST_CASE("Host group survives the round trip (HG1; .lvfx2 marker)")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode group;
        HostGroupParams hg;
        hg.blendOut = BlendMode::Additive;
        hg.outAdjustAlpha = 99;
        hg.crossfadeSeconds = 3.5;
        hg.curveIn = 0;
        hg.curveOut = 0;
        hg.sourceFile = "presets/alt.lvfx";
        group.params = hg;
        ChainNode leaf;
        leaf.params = SuperScopeParams{};
        group.children.push_back(std::move(leaf));
        root.children.push_back(std::move(group));

        CHECK(effectTypeKey(EffectParams{HostGroupParams{}}) == "hostgroup");
        CHECK(chainHasHostGroup(root));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const ChainNode& g = restored.children[0];
        REQUIRE(g.isHostGroup());
        const auto& p = std::get<HostGroupParams>(g.params);
        CHECK(p.blendOut == BlendMode::Additive);
        CHECK(p.outAdjustAlpha == 99);
        CHECK(p.crossfadeSeconds == doctest::Approx(3.5));
        CHECK(p.sourceFile == "presets/alt.lvfx");
        // children of the group survive (container like a list)
        REQUIRE(g.children.size() == 1);
        CHECK(std::holds_alternative<SuperScopeParams>(g.children[0].params));
    }

    TEST_CASE("Depth rule: a nested host group is degraded to a list")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode outer;
        outer.params = HostGroupParams{};
        ChainNode inner;
        HostGroupParams innerHg;
        innerHg.blendOut = BlendMode::Maximum;
        inner.params = innerHg;
        ChainNode leaf;
        leaf.params = GrainParams{};
        inner.children.push_back(std::move(leaf));
        outer.children.push_back(std::move(inner));
        root.children.push_back(std::move(outer));

        const CompileResult r = compileChain(root);
        bool warned = false;
        for (const auto& w : r.warnings)
        {
            if (w.text.find("nested host group") != std::string::npos) warned = true;
        }
        CHECK(warned);
        const ChainNode& restoredInner = root.children[0].children[0];
        REQUIRE(restoredInner.isList());  // degraded, not deleted
        const auto& asList = std::get<ListParams>(restoredInner.params);
        CHECK(asList.blendOut == BlendMode::Maximum);  // blendOut zog um
        REQUIRE(restoredInner.children.size() == 1);   // children stay
    }

    TEST_CASE("SuperScope color fields survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        SuperScopeParams sp;
        sp.colorBlend = 3;  // multiply
        sp.colorCycleFrames = 42;
        sp.gradientPreset = "Fire";
        sp.colors = {0x112233u, 0x445566u, 0x778899u};
        leaf.params = sp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<SuperScopeParams>(restored.children[0].params);
        CHECK(p.colorBlend == 3);
        CHECK(p.colorCycleFrames == 42);
        CHECK(p.gradientPreset == "Fire");
        REQUIRE(p.colors.size() == 3);
        CHECK(p.colors[0] == 0x112233u);
        CHECK(p.colors[2] == 0x778899u);
    }

    TEST_CASE("Grain/Scatter survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode g;  g.params = GrainParams{40, true, 1};
        ChainNode s;  s.params = ScatterParams{};
        root.children.push_back(std::move(g));
        root.children.push_back(std::move(s));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 2);
        const auto& gp = std::get<GrainParams>(restored.children[0].params);
        CHECK(gp.amount == 40);
        CHECK(gp.staticGrain == true);
        CHECK(gp.blend == 1);
        CHECK(std::holds_alternative<ScatterParams>(restored.children[1].params));
        CHECK(effectTypeKey(EffectParams{ScatterParams{}}) == "scatter");
        CHECK(effectTypeKey(EffectParams{GrainParams{}}) == "grain");
        CHECK(effectTypeKey(EffectParams{WaterParams{}}) == "water");
        // Water round-trips as a bare type key
        ChainNode wroot; wroot.params = ListParams{};
        ChainNode w; w.params = WaterParams{}; wroot.children.push_back(std::move(w));
        const ChainNode wrestored = chainFromJson(chainToJson(wroot), nullptr);
        REQUIRE(wrestored.children.size() == 1);
        CHECK(std::holds_alternative<WaterParams>(wrestored.children[0].params));
    }

    TEST_CASE("APE effects survive the round trip")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode cs; cs.params = ChannelShiftParams{4, true};
        ChainNode cr; cr.params = ColorReductionParams{3};
        ChainNode ml; ml.params = MultiplierParams{5};
        root.children.push_back(std::move(cs));
        root.children.push_back(std::move(cr));
        root.children.push_back(std::move(ml));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 3);
        const auto& c = std::get<ChannelShiftParams>(r.children[0].params);
        CHECK(c.mode == 4);
        CHECK(c.onBeat == true);
        CHECK(std::get<ColorReductionParams>(r.children[1].params).levels == 3);
        CHECK(std::get<MultiplierParams>(r.children[2].params).mode == 5);
        CHECK(effectTypeKey(EffectParams{ColorReductionParams{}}) == "colorReduction");

        // Video Delay round-trip
        ChainNode vroot; vroot.params = ListParams{};
        ChainNode vd; vd.params = VideoDelayParams{true, 42}; vroot.children.push_back(std::move(vd));
        const ChainNode vr = chainFromJson(chainToJson(vroot), nullptr);
        const auto& vp = std::get<VideoDelayParams>(vr.children[0].params);
        CHECK(vp.useBeats == true);
        CHECK(vp.delay == 42);
        CHECK(effectTypeKey(EffectParams{VideoDelayParams{}}) == "videoDelay");

        // Multi Delay round-trip
        ChainNode mroot; mroot.params = ListParams{};
        ChainNode md; md.params = MultiDelayParams{2, 4, 33, true}; mroot.children.push_back(std::move(md));
        const ChainNode mr = chainFromJson(chainToJson(mroot), nullptr);
        const auto& mp = std::get<MultiDelayParams>(mr.children[0].params);
        CHECK(mp.mode == 2);
        CHECK(mp.buffer == 4);
        CHECK(mp.delay == 33);
        CHECK(mp.useBeats == true);
        CHECK(effectTypeKey(EffectParams{MultiDelayParams{}}) == "multiDelay");
    }

    TEST_CASE("Dot renderers survive the round trip")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode g; DotGridParams gp; gp.colors = {0x112233u, 0x445566u};
        gp.spacing = 16; gp.xMove = 32; gp.yMove = -32; gp.blend = 2; g.params = gp;
        ChainNode pl; DotPlaneParams pp; pp.colors[0] = 0xABCDEFu; pp.rotVel = 20; pp.angle = -25; pl.params = pp;
        ChainNode fn; DotFountainParams fpp; fpp.colors[4] = 0x010203u; fpp.rotVel = 9; fn.params = fpp;
        root.children.push_back(std::move(g));
        root.children.push_back(std::move(pl));
        root.children.push_back(std::move(fn));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 3);
        const auto& g2 = std::get<DotGridParams>(r.children[0].params);
        CHECK(g2.colors.size() == 2);
        CHECK(g2.colors[0] == 0x112233u);
        CHECK(g2.spacing == 16);
        CHECK(g2.blend == 2);
        const auto& p2 = std::get<DotPlaneParams>(r.children[1].params);
        CHECK(p2.colors[0] == 0xABCDEFu);
        CHECK(p2.rotVel == 20);
        CHECK(p2.angle == -25);
        const auto& f2 = std::get<DotFountainParams>(r.children[2].params);
        CHECK(f2.colors[4] == 0x010203u);
        CHECK(f2.rotVel == 9);
        CHECK(effectTypeKey(EffectParams{DotFountainParams{}}) == "dotFountain");
    }

    TEST_CASE("S53 controls of the scope renderers survive the round trip")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode rs; RotatingStarsParams rp;
        rp.points = 7; rp.skip = 3; rp.stars = 4; rp.rotSpeed = -0.02f;
        rp.orbit = 0.75f; rp.baseRadius = 0.3f; rp.audioGain = 1.5f;
        rp.bandLo = 10; rp.bandHi = 40; rs.params = rp;
        ChainNode os; OscStarParams op;
        op.spokes = 9; op.rotScale = 0.05f; op.amplitude = 1.25f; os.params = op;
        ChainNode orr; OscRingParams rr;
        rr.segments = 240; rr.baseScale = 0.4f; rr.audioScale = 2.0f; orr.params = rr;
        root.children.push_back(std::move(rs));
        root.children.push_back(std::move(os));
        root.children.push_back(std::move(orr));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 3);
        const auto& a = std::get<RotatingStarsParams>(r.children[0].params);
        CHECK(a.points == 7);
        CHECK(a.skip == 3);
        CHECK(a.stars == 4);
        CHECK(a.rotSpeed == doctest::Approx(-0.02f));
        CHECK(a.orbit == doctest::Approx(0.75f));
        CHECK(a.baseRadius == doctest::Approx(0.3f));
        CHECK(a.audioGain == doctest::Approx(1.5f));
        CHECK(a.bandLo == 10);
        CHECK(a.bandHi == 40);
        const auto& b = std::get<OscStarParams>(r.children[1].params);
        CHECK(b.spokes == 9);
        CHECK(b.rotScale == doctest::Approx(0.05f));
        CHECK(b.amplitude == doctest::Approx(1.25f));
        const auto& c = std::get<OscRingParams>(r.children[2].params);
        CHECK(c.segments == 240);
        CHECK(c.baseScale == doctest::Approx(0.4f));
        CHECK(c.audioScale == doctest::Approx(2.0f));
    }

    TEST_CASE("Default contract: a preset WITHOUT the S53 keys stays as it was")
    {
        // Knoten_Parameter_Konzept §2: a new parameter at its default must not
        // move the image. S60: the defaults of the three drawers were DELIBERATELY
        // re-anchored to the AVS reference (exact r_rotstar/r_oscstar
        // ports, area findings) — since then the contract pins the
        // REFERENCE values, no longer the old approximation literals.
        QJsonObject doc;
        QJsonObject rootObj;
        rootObj["type"] = "list";
        QJsonArray kids;
        for (const char* key : {"rotatingStars", "oscStar", "oscRing"})
        {
            QJsonObject k;
            k["type"] = key;  // ONLY the type — like a file from before S53
            kids.append(k);
        }
        rootObj["children"] = kids;
        doc["root"] = rootObj;

        const ChainNode r = chainFromJson(doc, nullptr);
        REQUIRE(r.children.size() == 3);
        const auto& a = std::get<RotatingStarsParams>(r.children[0].params);
        CHECK(a.points == 5);                              // pentagram
        CHECK(a.skip == 2);
        CHECK(a.stars == 2);
        CHECK(a.rotSpeed == doctest::Approx(0.1f));     // r_rotstar: r1 += 0.1
        CHECK(a.orbit == doctest::Approx(0.5f));
        CHECK(a.baseRadius == doctest::Approx(9.0f / 352.0f));
        CHECK(a.audioGain == doctest::Approx(255.0f / 352.0f));
        CHECK(a.bandLo == 3);
        CHECK(a.bandHi == 14);
        const auto& b = std::get<OscStarParams>(r.children[1].params);
        CHECK(b.spokes == 5);
        CHECK(b.rotScale == doctest::Approx(0.01f));    // r_oscstar: 0.01*rot
        CHECK(b.amplitude == doctest::Approx(1.0f));
        const auto& c = std::get<OscRingParams>(r.children[2].params);
        CHECK(c.segments == 80);
        CHECK(c.baseScale == doctest::Approx(0.1f));
        CHECK(c.audioScale == doctest::Approx(0.9f));
    }

    TEST_CASE("Default contract: the rebuilt nodes stay as they were too")
    {
        QJsonObject doc;
        QJsonObject rootObj;
        rootObj["type"] = "list";
        QJsonArray kids;
        for (const char* key : {"metaballs3d", "tentacles3d", "fyrewurx", "triangle"})
        {
            QJsonObject k;
            k["type"] = key;  // ONLY the type — like a file from before S53
            kids.append(k);
        }
        rootObj["children"] = kids;
        doc["root"] = rootObj;

        const ChainNode r = chainFromJson(doc, nullptr);
        REQUIRE(r.children.size() == 4);
        const auto& m = std::get<Metaballs3DParams>(r.children[0].params);
        CHECK(m.spread == doctest::Approx(1.0f));
        CHECK(m.depth == doctest::Approx(1.2f));
        CHECK(m.phase == doctest::Approx(1.7f));
        const auto& t = std::get<Tentacles3DParams>(r.children[1].params);
        CHECK(t.sway == doctest::Approx(0.9f));
        CHECK(t.waves == doctest::Approx(3.1f));
        CHECK(t.taper == doctest::Approx(1.0f));
        const auto& f = std::get<FyrewurXParams>(r.children[2].params);
        CHECK(f.dotSize == doctest::Approx(2.0f));
        CHECK(f.hueDrift == doctest::Approx(0.6f));
        CHECK(f.burstSpread == doctest::Approx(1.0f));
        const auto& tri = std::get<TriangleParams>(r.children[3].params);
        CHECK(tri.filled);  // FILLED is the reference state (S51)
        CHECK(tri.lineWidth == doctest::Approx(1.0f));
    }

    TEST_CASE("Strand D: the parameter scripts survive the round trip")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode rs; RotatingStarsParams rp;
        rp.initCode = "t=0";
        rp.frameCode = "points=5+bass*8; t=t+0.01";
        rp.beatCode = "stars=stars+1";
        rs.params = rp;
        ChainNode os; OscStarParams op;
        op.frameCode = "spokes=3+treb*5";
        os.params = op;
        ChainNode orr; OscRingParams rr;
        rr.frameCode = "segments=40+vol*100";
        orr.params = rr;
        root.children.push_back(std::move(rs));
        root.children.push_back(std::move(os));
        root.children.push_back(std::move(orr));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 3);
        const auto& a = std::get<RotatingStarsParams>(r.children[0].params);
        CHECK(a.initCode == "t=0");
        CHECK(a.frameCode == "points=5+bass*8; t=t+0.01");
        CHECK(a.beatCode == "stars=stars+1");
        CHECK(std::get<OscStarParams>(r.children[1].params).frameCode ==
              "spokes=3+treb*5");
        CHECK(std::get<OscRingParams>(r.children[2].params).frameCode ==
              "segments=40+vol*100");

        // Opt-in: without the key the fields stay empty, no script runs.
        QJsonObject doc;
        QJsonObject rootObj;
        rootObj["type"] = "list";
        QJsonArray kids;
        QJsonObject k;
        k["type"] = "rotatingStars";
        kids.append(k);
        rootObj["children"] = kids;
        doc["root"] = rootObj;
        const ChainNode bare = chainFromJson(doc, nullptr);
        REQUIRE(bare.children.size() == 1);
        const auto& b = std::get<RotatingStarsParams>(bare.children[0].params);
        CHECK(b.initCode.empty());
        CHECK(b.frameCode.empty());
        CHECK(b.beatCode.empty());
    }

    TEST_CASE("Strand D: the rebuilt nodes carry their script too")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode mb; Metaballs3DParams mp;
        mp.frameCode = "count=3+bass*10; radius=0.2+treb*0.3";
        mb.params = mp;
        ChainNode tc; Tentacles3DParams tp;
        tp.beatCode = "sway=sway*1.5";
        tc.params = tp;
        ChainNode fw; FyrewurXParams fp;
        fp.initCode = "seed=1";
        fp.frameCode = "dotsize=2+vol*6";
        fw.params = fp;
        root.children.push_back(std::move(mb));
        root.children.push_back(std::move(tc));
        root.children.push_back(std::move(fw));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 3);
        CHECK(std::get<Metaballs3DParams>(r.children[0].params).frameCode ==
              "count=3+bass*10; radius=0.2+treb*0.3");
        CHECK(std::get<Tentacles3DParams>(r.children[1].params).beatCode ==
              "sway=sway*1.5");
        const auto& f = std::get<FyrewurXParams>(r.children[2].params);
        CHECK(f.initCode == "seed=1");
        CHECK(f.frameCode == "dotsize=2+vol*6");
    }

    TEST_CASE("Strand D: the remaining render nodes carry their script")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode sf; StarfieldParams sp;
        sp.frameCode = "warpspeed=6+bass*20";
        sf.params = sp;
        ChainNode ts; TimescopeParams tp;
        tp.frameCode = "bands=100+vol*400";
        ts.params = tp;
        ChainNode dg; DotGridParams gp;
        gp.beatCode = "spacing=4";
        dg.params = gp;
        ChainNode df; DotFountainParams fp;
        fp.frameCode = "rotvel=16+treb*30";
        df.params = fp;
        root.children.push_back(std::move(sf));
        root.children.push_back(std::move(ts));
        root.children.push_back(std::move(dg));
        root.children.push_back(std::move(df));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 4);
        CHECK(std::get<StarfieldParams>(r.children[0].params).frameCode ==
              "warpspeed=6+bass*20");
        CHECK(std::get<TimescopeParams>(r.children[1].params).frameCode ==
              "bands=100+vol*400");
        CHECK(std::get<DotGridParams>(r.children[2].params).beatCode == "spacing=4");
        CHECK(std::get<DotFountainParams>(r.children[3].params).frameCode ==
              "rotvel=16+treb*30");
    }

    TEST_CASE("Strand D: the trans effects carry their script")
    {
        ChainNode root; root.params = ListParams{};
        auto push = [&root](EffectParams p) {
            ChainNode n; n.params = std::move(p); root.children.push_back(std::move(n));
        };
        BlitterFeedbackParams bf; bf.frameCode = "scale=32+bass*20"; push(bf);
        RotoBlitterParams rb; rb.frameCode = "rotdir=32+treb*10"; push(rb);
        InterferencesParams itf; itf.beatCode = "points=6"; push(itf);
        WaterBumpParams wb; wb.frameCode = "depth=600+vol*400"; push(wb);
        MosaicParams ms; ms.frameCode = "quality=50+bass*40"; push(ms);
        GrainParams gr; gr.frameCode = "amount=20+vol*60"; push(gr);
        FadeoutParams fo; fo.frameCode = "fadelen=8+bass*20"; push(fo);
        AddBordersParams from; from.frameCode = "size=2+vol*10"; push(from);
        ColorClipParams cc; cc.frameCode = "distance=10+treb*40"; push(cc);
        BloomParams bl; bl.frameCode = "intensity=0.5+bass"; push(bl);
        VideoDelayParams vd; vd.frameCode = "delay=4+vol*20"; push(vd);
        MultiDelayParams md; md.frameCode = "delay=4+vol*20"; push(md);

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 12);
        CHECK(std::get<BlitterFeedbackParams>(r.children[0].params).frameCode ==
              "scale=32+bass*20");
        CHECK(std::get<RotoBlitterParams>(r.children[1].params).frameCode ==
              "rotdir=32+treb*10");
        CHECK(std::get<InterferencesParams>(r.children[2].params).beatCode == "points=6");
        CHECK(std::get<WaterBumpParams>(r.children[3].params).frameCode ==
              "depth=600+vol*400");
        CHECK(std::get<MosaicParams>(r.children[4].params).frameCode ==
              "quality=50+bass*40");
        CHECK(std::get<GrainParams>(r.children[5].params).frameCode == "amount=20+vol*60");
        CHECK(std::get<FadeoutParams>(r.children[6].params).frameCode ==
              "fadelen=8+bass*20");
        CHECK(std::get<AddBordersParams>(r.children[7].params).frameCode == "size=2+vol*10");
        CHECK(std::get<ColorClipParams>(r.children[8].params).frameCode ==
              "distance=10+treb*40");
        CHECK(std::get<BloomParams>(r.children[9].params).frameCode == "intensity=0.5+bass");
        CHECK(std::get<VideoDelayParams>(r.children[10].params).frameCode ==
              "delay=4+vol*20");
        CHECK(std::get<MultiDelayParams>(r.children[11].params).frameCode ==
              "delay=4+vol*20");

        // Fadeout and VideoDelay were converted from aggregate init to block
        // form — their other fields must still come through.
        CHECK(std::get<FadeoutParams>(r.children[6].params).fadeLen == 16);
        CHECK(std::get<VideoDelayParams>(r.children[10].params).delay == 10);
    }

    TEST_CASE("Strand D: EVERY node with script fields keeps them in the round trip")
    {
        // Block 2 (S53) — the remaining trans/image effects. `Movement`
        // is missing deliberately: it builds a static table, a script could
        // not move anything there (finding movement3b.lvfx, S53). A field that the
        // serializer loses would be a silent dud: the editor shows
        // it, the preset does not remember it.
        ChainNode root; root.params = ListParams{};
        auto push = [&root](EffectParams p) {
            ChainNode n; n.params = std::move(p); root.children.push_back(std::move(n));
        };
        const std::string kCode = "x=1";
        ClearParams a; a.frameCode = kCode; push(a);
        BrightnessParams b; b.frameCode = kCode; push(b);
        SimpleScopeParams c; c.frameCode = kCode; push(c);
        UniqueToneParams d; d.frameCode = kCode; push(d);
        InterleaveParams e; e.frameCode = kCode; push(e);
        PictureParams f; f.frameCode = kCode; push(f);
        PictureIIParams g; g.frameCode = kCode; push(g);
        FastBrightnessParams h; h.frameCode = kCode; push(h);
        BlurParams i; i.frameCode = kCode; push(i);
        MirrorParams j; j.frameCode = kCode; push(j);
        OnBeatClearParams k; k.frameCode = kCode; push(k);
        ColorfadeParams l; l.frameCode = kCode; push(l);
        BufferSaveParams n2; n2.frameCode = kCode; push(n2);
        CustomBpmParams o; o.frameCode = kCode; push(o);
        BufferBlendParams q; q.frameCode = kCode; push(q);
        ConvolutionParams r2; r2.frameCode = kCode; push(r2);
        MultiFilterParams t; t.frameCode = kCode; push(t);
        TexerParams u; u.frameCode = kCode; push(u);
        ColorMapParams v; v.frameCode = kCode; push(v);
        ChannelShiftParams w; w.frameCode = kCode; push(w);
        ColorReductionParams x; x.frameCode = kCode; push(x);
        MultiplierParams y; y.frameCode = kCode; push(y);

        const ChainNode rr = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(rr.children.size() == 22);
        int seen = 0;
        for (const ChainNode& child : rr.children)
        {
            CAPTURE(effectTypeKey(child.params).toStdString());
            const std::string* code = std::visit(
                [](const auto& pp) -> const std::string* {
                    using T = std::decay_t<decltype(pp)>;
                    if constexpr (requires { pp.frameCode; })
                        return &pp.frameCode;
                    else
                        return nullptr;
                },
                child.params);
            REQUIRE(code != nullptr);   // type does not have the field at all → error
            CHECK(*code == kCode);      // …or the serializer loses it
            ++seen;
        }
        CHECK(seen == 22);
    }

    TEST_CASE("Default contract CLASS A: the defaults are the reference values")
    {
        // These three nodes replicate reference source code line by line; their
        // defaults MUST be the original values (r_dotpln/r_bspin/r_parts),
        // otherwise every imported preset deviates silently.
        QJsonObject doc;
        QJsonObject rootObj;
        rootObj["type"] = "list";
        QJsonArray kids;
        for (const char* key : {"dotPlane", "bassSpin", "movingParticle"})
        {
            QJsonObject k;
            k["type"] = key;
            kids.append(k);
        }
        rootObj["children"] = kids;
        doc["root"] = rootObj;

        const ChainNode r = chainFromJson(doc, nullptr);
        REQUIRE(r.children.size() == 3);
        const auto& dp = std::get<DotPlaneParams>(r.children[0].params);
        CHECK(dp.camDistance == doctest::Approx(400.0f));  // matrixTranslate z
        CHECK(dp.settle == doctest::Approx(0.15f));
        const auto& bs = std::get<BassSpinParams>(r.children[1].params);
        CHECK(bs.smoothing == doctest::Approx(0.7f));
        // EXACTLY the original expression, not the mathematical pi/6 — the
        // two are 4.7e-7 apart, which adds up over the frames.
        CHECK(bs.spinStep == 3.14159f / 6.0f);
        const auto& mp = std::get<MovingParticleParams>(r.children[2].params);
        CHECK(mp.spring == doctest::Approx(0.004f));
        CHECK(mp.damping == doctest::Approx(0.991f));

        // And without a script: no script. On these three nodes the editor
        // points out that a script leaves the reference.
        CHECK(dp.frameCode.empty());
        CHECK(bs.frameCode.empty());
        CHECK(mp.frameCode.empty());
    }

    TEST_CASE("Strand D: the class A nodes carry their script too")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode dp; DotPlaneParams dpp;
        dpp.frameCode = "camdistance=400+bass*200";
        dp.params = dpp;
        ChainNode bs; BassSpinParams bsp;
        bsp.beatCode = "smoothing=0.9";
        bs.params = bsp;
        ChainNode mp; MovingParticleParams mpp;
        mpp.frameCode = "damping=0.99-treb*0.05";
        mp.params = mpp;
        root.children.push_back(std::move(dp));
        root.children.push_back(std::move(bs));
        root.children.push_back(std::move(mp));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 3);
        CHECK(std::get<DotPlaneParams>(r.children[0].params).frameCode ==
              "camdistance=400+bass*200");
        CHECK(std::get<BassSpinParams>(r.children[1].params).beatCode ==
              "smoothing=0.9");
        CHECK(std::get<MovingParticleParams>(r.children[2].params).frameCode ==
              "damping=0.99-treb*0.05");
    }

    TEST_CASE("Timescope parameters survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        leaf.params = TimescopeParams{0x00FF80u, 1, 0, 200};
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<TimescopeParams>(restored.children[0].params);
        CHECK(p.color == 0x00FF80u);
        CHECK(p.blend == 1);
        CHECK(p.channel == 0);
        CHECK(p.bands == 200);
        CHECK(effectTypeKey(EffectParams{TimescopeParams{}}) == "timescope");
    }

    TEST_CASE("Movement builtinRemap survives the round trip (S44: fuzzify/blocky)")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        MovementParams mp;
        mp.builtinRemap = 7;   // blocky partial out
        mp.blend = true;
        mp.subpixel = false;   // r_trans excludes 1/2/7 from subpixel
        mp.sourceMapped = 2;
        leaf.params = mp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<MovementParams>(restored.children[0].params);
        CHECK(p.builtinRemap == 7);
        CHECK(p.blend == true);
        CHECK(p.subpixel == false);
        CHECK(p.sourceMapped == 2);
        CHECK(p.code.empty());
    }

    TEST_CASE("Text and AVI parameters survive the round trip (S44)")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode textNode;
        TextParams tp;
        tp.text = "HALLO;WELT;;dritte";
        tp.fontFace = "Impact";
        tp.fontHeight = -32;
        tp.fontWeight = 700;
        tp.italic = true;
        tp.color = 0x11FF77u;
        tp.blend = 2;
        tp.onBeat = true;
        tp.onBeatSpeed = 9;
        tp.insertBlank = true;
        tp.randomWord = true;
        tp.hAlign = 2;
        tp.vAlign = 0;
        tp.xShift = -10;
        tp.yShift = 5;
        tp.outline = true;
        tp.outlineColor = 0x102030u;
        tp.outlineSize = 3;
        textNode.params = tp;
        root.children.push_back(std::move(textNode));
        ChainNode aviNode;
        AviParams ap;
        ap.filename = "elvis_war.avi";
        ap.resolvedPath = "C:/x/elvis_war.avi";
        ap.blend = 1;
        ap.adapt = true;
        ap.persist = 12;
        ap.speedMs = 40;
        aviNode.params = ap;
        root.children.push_back(std::move(aviNode));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 2);
        const auto& t = std::get<TextParams>(restored.children[0].params);
        CHECK(t.text == "HALLO;WELT;;dritte");
        CHECK(t.fontFace == "Impact");
        CHECK(t.fontHeight == -32);
        CHECK(t.fontWeight == 700);
        CHECK(t.italic == true);
        CHECK(t.color == 0x11FF77u);
        CHECK(t.blend == 2);
        CHECK(t.onBeat == true);
        CHECK(t.onBeatSpeed == 9);
        CHECK(t.insertBlank == true);
        CHECK(t.randomWord == true);
        CHECK(t.hAlign == 2);
        CHECK(t.vAlign == 0);
        CHECK(t.xShift == -10);
        CHECK(t.yShift == 5);
        CHECK(t.outline == true);
        CHECK(t.outlineColor == 0x102030u);
        CHECK(t.outlineSize == 3);
        const auto& a = std::get<AviParams>(restored.children[1].params);
        CHECK(a.filename == "elvis_war.avi");
        CHECK(a.resolvedPath == "C:/x/elvis_war.avi");
        CHECK(a.blend == 1);
        CHECK(a.adapt == true);
        CHECK(a.persist == 12);
        CHECK(a.speedMs == 40);
        CHECK(effectTypeKey(EffectParams{TextParams{}}) == "text");
        CHECK(effectTypeKey(EffectParams{AviParams{}}) == "avi");
    }

    TEST_CASE("videoSource parameters survive the round trip (S70)")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        VideoSourceParams vp;
        vp.source = 2;
        vp.filePath = "C:/videos/take_on_me.mp4";
        vp.cameraId = "usb-cam-42";
        vp.recordingName = "testaufnahme_20260806_120000.mp4";
        vp.streaming = true;
        vp.speed = 1.5;
        vp.loop = false;
        vp.fit = 1;
        vp.blend = 2;
        vp.opacity = 0.65;
        vp.initCode = "speed=1;";
        vp.frameCode = "opacity=0.5+0.5*bass;";
        vp.beatCode = "speed=2;";
        leaf.params = vp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& v = std::get<VideoSourceParams>(restored.children[0].params);
        CHECK(v.source == 2);
        CHECK(v.filePath == "C:/videos/take_on_me.mp4");
        CHECK(v.cameraId == "usb-cam-42");
        CHECK(v.recordingName == "testaufnahme_20260806_120000.mp4");
        CHECK(v.streaming == true);
        CHECK(v.speed == doctest::Approx(1.5));
        CHECK(v.loop == false);
        CHECK(v.fit == 1);
        CHECK(v.blend == 2);
        CHECK(v.opacity == doctest::Approx(0.65));
        CHECK(v.initCode == "speed=1;");
        CHECK(v.frameCode == "opacity=0.5+0.5*bass;");
        CHECK(v.beatCode == "speed=2;");
        CHECK(effectTypeKey(EffectParams{VideoSourceParams{}}) == "videoSource");
    }

    TEST_CASE("videoSource: reader clamps source; tempo; fit; blend and "
              "opacity (S70)")
    {
        namespace vs = lumi::multieffect::videosource;
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        VideoSourceParams vp;
        vp.source = 99;    // Serializing writes raw …
        vp.speed = 1000.0;
        vp.fit = -3;
        vp.blend = 7;
        vp.opacity = 4.0;
        leaf.params = vp;
        root.children.push_back(std::move(leaf));
        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        const auto& v = std::get<VideoSourceParams>(restored.children[0].params);
        // … the reader clamps to the videosource limits (SSOT EffectChain.hpp)
        CHECK(v.source == vs::kSourceMax);
        CHECK(v.speed == doctest::Approx(vs::kMaxSpeed));
        CHECK(v.fit == 0);
        CHECK(v.blend == vs::kBlendMax);
        CHECK(v.opacity == doctest::Approx(1.0));
    }

    TEST_CASE("Starfield parameters survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        StarfieldParams sp;
        sp.color = 0x8040FF; sp.warpSpeed = 9.5f; sp.maxStars = 700;
        sp.onBeat = true; sp.beatSpeed = 2.5f; sp.durationFrames = 20;
        leaf.params = sp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<StarfieldParams>(restored.children[0].params);
        CHECK(p.color == 0x8040FFu);
        CHECK(p.warpSpeed == doctest::Approx(9.5f));
        CHECK(p.maxStars == 700);
        CHECK(p.onBeat == true);
        CHECK(p.beatSpeed == doctest::Approx(2.5f));
        CHECK(effectTypeKey(EffectParams{StarfieldParams{}}) == "starfield");
    }

    TEST_CASE("Starfield blend + FyrewurX survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode star;
        StarfieldParams sp;
        sp.blend = 2;
        star.params = sp;
        root.children.push_back(std::move(star));
        ChainNode fw;
        FyrewurXParams fp;
        fp.sparks = 200; fp.speed = 1.2f; fp.gravity = 0.5f; fp.lifeSeconds = 2.5f;
        fw.params = fp;
        root.children.push_back(std::move(fw));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 2);
        CHECK(std::get<StarfieldParams>(restored.children[0].params).blend == 2);
        const auto& p = std::get<FyrewurXParams>(restored.children[1].params);
        CHECK(p.sparks == 200);
        CHECK(p.speed == doctest::Approx(1.2f));
        CHECK(p.gravity == doctest::Approx(0.5f));
        CHECK(p.lifeSeconds == doctest::Approx(2.5f));
        CHECK(effectTypeKey(EffectParams{FyrewurXParams{}}) == "fyrewurx");
    }

    TEST_CASE("Water Bump parameters survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        WaterBumpParams wp;
        wp.density = 7; wp.depth = 900; wp.randomDrop = false;
        wp.dropX = 2; wp.dropY = 0; wp.dropRadius = 55; wp.displaceScale = 9.5f;
        leaf.params = wp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<WaterBumpParams>(restored.children[0].params);
        CHECK(p.density == 7);
        CHECK(p.depth == 900);
        CHECK_FALSE(p.randomDrop);
        CHECK(p.dropX == 2);
        CHECK(p.dropRadius == 55);
        CHECK(p.displaceScale == doctest::Approx(9.5f));
        CHECK(effectTypeKey(EffectParams{WaterBumpParams{}}) == "waterBump");
    }

    TEST_CASE("Bump parameters + light code survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        BumpParams bp;
        bp.depth = 55; bp.depth2 = 80; bp.onBeat = true; bp.durationFrames = 8;
        bp.invert = true; bp.oldStyle = true; bp.blend = 2;
        bp.initCode = "t=0"; bp.frameCode = "x=0.7;y=0.3"; bp.beatCode = "t=0";
        leaf.params = bp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<BumpParams>(restored.children[0].params);
        CHECK(p.depth == 55);
        CHECK(p.onBeat == true);
        CHECK(p.invert == true);
        CHECK(p.oldStyle == true);
        CHECK(p.blend == 2);
        CHECK(p.frameCode == "x=0.7;y=0.3");
        CHECK(effectTypeKey(EffectParams{BumpParams{}}) == "bump");
    }

    TEST_CASE("Dynamic Shift parameters + code survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        DynamicShiftParams sp;
        sp.initCode = "d=0";
        sp.frameCode = "x=10;y=-5;d=d+0.1";
        sp.beatCode = "d=d+2";
        sp.blend = true;
        sp.subpixel = false;
        leaf.params = sp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<DynamicShiftParams>(restored.children[0].params);
        CHECK(p.initCode == "d=0");
        CHECK(p.frameCode == "x=10;y=-5;d=d+0.1");
        CHECK(p.beatCode == "d=d+2");
        CHECK(p.blend == true);
        CHECK(p.subpixel == false);
        CHECK(effectTypeKey(EffectParams{DynamicShiftParams{}}) == "dynamicShift");
    }

    TEST_CASE("Dynamic Distance Modifier parameters survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        DynamicDistanceModifierParams dp;
        dp.initCode = "t=0";
        dp.frameCode = "t=t+1";
        dp.beatCode = "t=0";
        dp.pixelCode = "d=d*0.8";
        dp.blend = true;
        dp.subpixel = false;
        leaf.params = dp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<DynamicDistanceModifierParams>(restored.children[0].params);
        CHECK(p.pixelCode == "d=d*0.8");
        CHECK(p.initCode == "t=0");
        CHECK(p.blend == true);
        CHECK(p.subpixel == false);
        CHECK(effectTypeKey(EffectParams{DynamicDistanceModifierParams{}}) == "dynamicDistanceModifier");
    }

    TEST_CASE("Moving Particle parameters survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        MovingParticleParams mp;
        mp.color = 0x123456;
        mp.maxDistance = 24;
        mp.size = 10;
        mp.size2 = 30;
        mp.onBeatSize = true;
        mp.blend = 2;
        leaf.params = mp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<MovingParticleParams>(restored.children[0].params);
        CHECK(p.color == 0x123456u);
        CHECK(p.maxDistance == 24);
        CHECK(p.size2 == 30);
        CHECK(p.onBeatSize == true);
        CHECK(p.blend == 2);
        CHECK(effectTypeKey(EffectParams{MovingParticleParams{}}) == "movingParticle");
    }

    TEST_CASE("Color Map parameters + gradient survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        ColorMapParams cp;
        cp.key = 4;
        cp.blendMode = 7;
        cp.adjustBlend = 200;
        cp.stopPos = {0, 128, 255};
        cp.stopColor = {0x000000, 0x00FF00, 0xFFFFFF};
        leaf.params = cp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<ColorMapParams>(restored.children[0].params);
        CHECK(p.key == 4);
        CHECK(p.blendMode == 7);
        CHECK(p.adjustBlend == 200);
        REQUIRE(p.stopPos.size() == 3);
        CHECK(p.stopPos[1] == 128);
        CHECK(p.stopColor[1] == 0x00FF00u);
        CHECK(effectTypeKey(EffectParams{ColorMapParams{}}) == "colorMap");
    }

    TEST_CASE("Buffer Blend parameters survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        leaf.params = BufferBlendParams{3, 8, 6};
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<BufferBlendParams>(restored.children[0].params);
        CHECK(p.bufferA == 3);
        CHECK(p.bufferB == 8);
        CHECK(p.mode == 6);
        CHECK(effectTypeKey(EffectParams{BufferBlendParams{}}) == "bufferBlend");
    }

    TEST_CASE("Jheriko Global parameters + code survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        JherikoGlobalParams jp;
        jp.loadMode = 3;
        jp.initCode = "reg00=0";
        jp.frameCode = "reg00=reg00+1";
        jp.beatCode = "reg01=1";
        leaf.params = jp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<JherikoGlobalParams>(restored.children[0].params);
        CHECK(p.loadMode == 3);
        CHECK(p.initCode == "reg00=0");
        CHECK(p.frameCode == "reg00=reg00+1");
        CHECK(p.beatCode == "reg01=1");
        CHECK(effectTypeKey(EffectParams{JherikoGlobalParams{}}) == "jherikoGlobal");
    }

    TEST_CASE("Color Clip / Unique Tone / Interleave survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode a;
        a.params = ColorClipParams{2, 0x112233, 0x445566, 25};
        root.children.push_back(std::move(a));
        ChainNode b;
        UniqueToneParams ut; ut.color = 0x00FF00; ut.invert = true; ut.blend = 1;
        b.params = ut;
        root.children.push_back(std::move(b));
        ChainNode c;
        InterleaveParams il; il.x = 4; il.y = 0; il.color = 0x123456; il.blend = 2;
        il.onBeat = true; il.x2 = 8; il.y2 = 2; il.beatDuration = 6;
        c.params = il;
        root.children.push_back(std::move(c));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 3);
        const auto& pa = std::get<ColorClipParams>(restored.children[0].params);
        CHECK(pa.mode == 2);
        CHECK(pa.clipColor == 0x112233u);
        CHECK(pa.distance == 25);
        const auto& pb = std::get<UniqueToneParams>(restored.children[1].params);
        CHECK(pb.color == 0x00FF00u);
        CHECK(pb.invert == true);
        CHECK(pb.blend == 1);
        const auto& pc = std::get<InterleaveParams>(restored.children[2].params);
        CHECK(pc.x == 4);
        CHECK(pc.y == 0);
        CHECK(pc.onBeat == true);
        CHECK(pc.beatDuration == 6);
        CHECK(effectTypeKey(EffectParams{ColorClipParams{}}) == "colorClip");
        CHECK(effectTypeKey(EffectParams{UniqueToneParams{}}) == "uniqueTone");
        CHECK(effectTypeKey(EffectParams{InterleaveParams{}}) == "interleave");
    }

    TEST_CASE("Convolution / MultiFilter / Add Borders survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode a;
        ConvolutionParams cv;
        cv.edgeMode = 1; cv.absolute = true; cv.twoPass = true; cv.bias = 5; cv.scale = 9;
        cv.kernel[24] = 4; cv.kernel[0] = -1;
        a.params = cv;
        root.children.push_back(std::move(a));
        ChainNode b;
        b.params = MultiFilterParams{2, true};
        root.children.push_back(std::move(b));
        ChainNode c;
        c.params = AddBordersParams{0x123456, 7};
        root.children.push_back(std::move(c));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 3);
        const auto& pa = std::get<ConvolutionParams>(restored.children[0].params);
        CHECK(pa.edgeMode == 1);
        CHECK(pa.twoPass == true);
        CHECK(pa.scale == 9);
        CHECK(pa.kernel[24] == 4);
        CHECK(pa.kernel[0] == -1);
        const auto& pb = std::get<MultiFilterParams>(restored.children[1].params);
        CHECK(pb.effect == 2);
        CHECK(pb.onBeat == true);
        const auto& pc = std::get<AddBordersParams>(restored.children[2].params);
        CHECK(pc.color == 0x123456u);
        CHECK(pc.size == 7);
        CHECK(effectTypeKey(EffectParams{ConvolutionParams{}}) == "convolution");
        CHECK(effectTypeKey(EffectParams{NormaliseParams{}}) == "normalise");
        CHECK(effectTypeKey(EffectParams{MultiFilterParams{}}) == "multiFilter");
        CHECK(effectTypeKey(EffectParams{AddBordersParams{}}) == "addBorders");
    }

    TEST_CASE("Simple Scope / Bass Spin survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode a;
        SimpleScopeParams s;
        s.mode = 0; s.channel = 1; s.position = 0;  // solid analyzer (S48)
        s.colors = {0xFF0000, 0x00FF00};
        a.params = s;
        root.children.push_back(std::move(a));
        ChainNode b;
        b.params = BassSpinParams{false, true, 0x111111, 0x222222, 0};
        root.children.push_back(std::move(b));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 2);
        const auto& ps = std::get<SimpleScopeParams>(restored.children[0].params);
        CHECK(ps.mode == 0);
        CHECK(ps.channel == 1);
        REQUIRE(ps.colors.size() == 2);
        CHECK(ps.colors[1] == 0x00FF00u);

        // Old document (before S48): source/drawMode are mapped to mode.
        QJsonObject legacy;
        legacy["type"] = "simpleScope";
        legacy["source"] = 1;    // waveform
        legacy["drawMode"] = 0;  // lines
        ChainNode legacyRoot;
        legacyRoot.params = ListParams{};
        QJsonObject doc;
        QJsonObject rootObj;
        rootObj["type"] = "list";
        QJsonArray kids;
        kids.append(legacy);
        rootObj["children"] = kids;
        doc["root"] = rootObj;
        const ChainNode fromLegacy = chainFromJson(doc, nullptr);
        REQUIRE(fromLegacy.children.size() == 1);
        CHECK(std::get<SimpleScopeParams>(fromLegacy.children[0].params).mode ==
              2);  // line scope
        const auto& pb = std::get<BassSpinParams>(restored.children[1].params);
        CHECK_FALSE(pb.left);
        CHECK(pb.right);
        CHECK(pb.colorRight == 0x222222u);
        CHECK(effectTypeKey(EffectParams{SimpleScopeParams{}}) == "simpleScope");
        CHECK(effectTypeKey(EffectParams{BassSpinParams{}}) == "bassSpin");
    }

    TEST_CASE("OscStar / Ring / Rotating Stars survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode a;
        OscStarParams os; os.channel = 1; os.position = 0; os.size = 10; os.rot = 5;
        os.colors = {0xFF0000, 0x00FF00};
        a.params = os;
        root.children.push_back(std::move(a));
        ChainNode b;
        OscRingParams rg; rg.source = 1; rg.size = 12; rg.colors = {0x0000FF};
        b.params = rg;
        root.children.push_back(std::move(b));
        ChainNode c;
        RotatingStarsParams rs; rs.colors = {0x111111, 0x222222, 0x333333};
        c.params = rs;
        root.children.push_back(std::move(c));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 3);
        const auto& pa = std::get<OscStarParams>(restored.children[0].params);
        CHECK(pa.channel == 1);
        CHECK(pa.rot == 5);
        REQUIRE(pa.colors.size() == 2);
        const auto& pb = std::get<OscRingParams>(restored.children[1].params);
        CHECK(pb.source == 1);
        CHECK(pb.size == 12);
        const auto& pc = std::get<RotatingStarsParams>(restored.children[2].params);
        REQUIRE(pc.colors.size() == 3);
        CHECK(pc.colors[2] == 0x333333u);
        CHECK(effectTypeKey(EffectParams{OscStarParams{}}) == "oscStar");
        CHECK(effectTypeKey(EffectParams{OscRingParams{}}) == "oscRing");
        CHECK(effectTypeKey(EffectParams{RotatingStarsParams{}}) == "rotatingStars");
    }

    TEST_CASE("Texer II / Triangle survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode a;
        TexerIIParams t2;
        t2.filename = "s.png"; t2.imageData = "QQ=="; t2.colorFiltering = true;
        t2.initCode = "n=10"; t2.pointCode = "x=i;y=0";
        a.params = t2;
        root.children.push_back(std::move(a));
        ChainNode b;
        TriangleParams tr;
        tr.frameCode = "n=2"; tr.pointCode = "x1=-1;y1=-1";
        b.params = tr;
        root.children.push_back(std::move(b));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 2);
        const auto& pa = std::get<TexerIIParams>(restored.children[0].params);
        CHECK(pa.filename == "s.png");
        CHECK(pa.pointCode == "x=i;y=0");
        CHECK(pa.colorFiltering);
        const auto& pb = std::get<TriangleParams>(restored.children[1].params);
        CHECK(pb.frameCode == "n=2");
        CHECK(effectTypeKey(EffectParams{TexerParams{}}) == "texer");
        CHECK(effectTypeKey(EffectParams{TexerIIParams{}}) == "texerII");
        CHECK(effectTypeKey(EffectParams{TriangleParams{}}) == "triangle");
    }

    TEST_CASE("Picture II parameters survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        PictureIIParams pp;
        pp.filename = "a.png";
        pp.imageData = "QUJD";
        pp.blend = 1;
        leaf.params = pp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<PictureIIParams>(restored.children[0].params);
        CHECK(p.filename == "a.png");
        CHECK(p.imageData == "QUJD");
        CHECK(p.blend == 1);
        CHECK(effectTypeKey(EffectParams{PictureIIParams{}}) == "pictureII");
    }

    TEST_CASE("Picture parameters + embedded image survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        PictureParams pp;
        pp.filename = "bg.png";
        pp.imageData = "QUJDREVG";  // base64 stand-in
        pp.blend = 1;
        pp.keepAspect = false;
        leaf.params = pp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<PictureParams>(restored.children[0].params);
        CHECK(p.filename == "bg.png");
        CHECK(p.imageData == "QUJDREVG");
        CHECK(p.blend == 1);
        CHECK_FALSE(p.keepAspect);
        CHECK(effectTypeKey(EffectParams{PictureParams{}}) == "picture");
    }

    TEST_CASE("Interferences parameters survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        InterferencesParams ip;
        ip.points = 6; ip.distance = 24; ip.alpha = 100; ip.rotation = 30;
        ip.rotationInc = 4; ip.distance2 = 50; ip.alpha2 = 210;
        ip.rotationInc2 = 12; ip.rgb = true; ip.onBeat = true;
        ip.speed = 0.35f; ip.blend = 2;
        leaf.params = ip;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<InterferencesParams>(restored.children[0].params);
        CHECK(p.points == 6);
        CHECK(p.distance == 24);
        CHECK(p.alpha2 == 210);
        CHECK(p.rgb == true);
        CHECK(p.onBeat == true);
        CHECK(p.speed == doctest::Approx(0.35f));
        CHECK(p.blend == 2);
        CHECK(effectTypeKey(EffectParams{InterferencesParams{}}) == "interferences");
    }

    TEST_CASE("Mosaic parameters survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        leaf.params = MosaicParams{30, 90, true, 24, 2};
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<MosaicParams>(restored.children[0].params);
        CHECK(p.quality == 30);
        CHECK(p.quality2 == 90);
        CHECK(p.onBeat == true);
        CHECK(p.durationFrames == 24);
        CHECK(p.blend == 2);
    }

    TEST_CASE("Fractal 2D parameters + code survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        Fractal2DParams fp;
        fp.type = 4;  // Multibrot
        fp.centerX = 0.25f;
        fp.centerY = -0.5f;
        fp.zoom = 3.5f;
        fp.rotation = 0.75f;
        fp.maxIter = 512;
        fp.juliaX = -0.70176f;
        fp.juliaY = -0.3842f;
        fp.power = 3.0f;
        fp.escapeR = 16.0f;
        fp.smooth = false;
        fp.colorScale = 0.02f;
        fp.colorCycle = 0.5f;
        fp.insideColor = 0x102030;
        fp.gradientPreset = "Fire";
        fp.blend = 1;
        fp.frameCode = "zoom=zoom*1.01; cx=cx+bass*0.01";
        fp.beatCode = "power=power+1";
        leaf.params = fp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<Fractal2DParams>(restored.children[0].params);
        CHECK(p.type == 4);
        CHECK(p.centerX == doctest::Approx(0.25f));
        CHECK(p.centerY == doctest::Approx(-0.5f));
        CHECK(p.zoom == doctest::Approx(3.5f));
        CHECK(p.rotation == doctest::Approx(0.75f));
        CHECK(p.maxIter == 512);
        CHECK(p.juliaX == doctest::Approx(-0.70176f));
        CHECK(p.juliaY == doctest::Approx(-0.3842f));
        CHECK(p.power == doctest::Approx(3.0f));
        CHECK(p.escapeR == doctest::Approx(16.0f));
        CHECK(p.smooth == false);
        CHECK(p.colorScale == doctest::Approx(0.02f));
        CHECK(p.colorCycle == doctest::Approx(0.5f));
        CHECK(p.insideColor == 0x102030u);
        CHECK(p.gradientPreset == "Fire");
        CHECK(p.blend == 1);
        CHECK(p.frameCode == "zoom=zoom*1.01; cx=cx+bass*0.01");
        CHECK(p.beatCode == "power=power+1");
        CHECK(effectTypeKey(EffectParams{Fractal2DParams{}}) == "fractal2D");
    }

    TEST_CASE("Domain Warp parameters + code survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        DomainWarpParams dp;
        dp.octaves = 7;
        dp.lacunarity = 2.5f;
        dp.gain = 0.45f;
        dp.scale = 4.2f;
        dp.warp = 1.5f;
        dp.warpScale = 0.75f;
        dp.speed = -0.3f;
        dp.offsetX = 2.0f;
        dp.offsetY = -1.0f;
        dp.colorScale = 1.5f;
        dp.colorCycle = 0.25f;
        dp.gradientPreset = "Ocean";
        dp.blend = 2;
        dp.frameCode = "warp=0.5+bass*2; speed=0.2+treble";
        leaf.params = dp;
        root.children.push_back(std::move(leaf));

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        const auto& p = std::get<DomainWarpParams>(restored.children[0].params);
        CHECK(p.octaves == 7);
        CHECK(p.lacunarity == doctest::Approx(2.5f));
        CHECK(p.gain == doctest::Approx(0.45f));
        CHECK(p.scale == doctest::Approx(4.2f));
        CHECK(p.warp == doctest::Approx(1.5f));
        CHECK(p.warpScale == doctest::Approx(0.75f));
        CHECK(p.speed == doctest::Approx(-0.3f));
        CHECK(p.offsetX == doctest::Approx(2.0f));
        CHECK(p.offsetY == doctest::Approx(-1.0f));
        CHECK(p.colorScale == doctest::Approx(1.5f));
        CHECK(p.colorCycle == doctest::Approx(0.25f));
        CHECK(p.gradientPreset == "Ocean");
        CHECK(p.blend == 2);
        CHECK(p.frameCode == "warp=0.5+bass*2; speed=0.2+treble");
        CHECK(effectTypeKey(EffectParams{DomainWarpParams{}}) == "domainWarp");
    }

    TEST_CASE("Set Render Mode parameters survive the round trip")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode leaf;
        SetRenderModeParams sp;
        sp.enabled = false;
        sp.lineWidth = 7;
        sp.lineBlend = 2;
        sp.adjustAlpha = 200;
        leaf.params = sp;
        root.children.push_back(std::move(leaf));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 1);
        const auto& p = std::get<SetRenderModeParams>(r.children[0].params);
        CHECK(p.enabled == false);
        CHECK(p.lineWidth == 7);
        CHECK(p.lineBlend == 2);
        CHECK(p.adjustAlpha == 200);
        CHECK(effectTypeKey(EffectParams{SetRenderModeParams{}}) == "setRenderMode");
    }

    TEST_CASE("Import Notes node survives the round trip (S51)")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode notes;
        notes.params = ImportNotesParams{
            "Import: test.avs\n3 Effekte, 0 Passthrough\n\n--- Hinweise ---\n"
            "root/2: Skript-Variable 'vol' -> 'vol_p'"};
        root.children.push_back(std::move(notes));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 1);
        REQUIRE(std::holds_alternative<ImportNotesParams>(r.children[0].params));
        const auto& p = std::get<ImportNotesParams>(r.children[0].params);
        CHECK(p.text.find("'vol' -> 'vol_p'") != std::string::npos);
        CHECK(p.text.find("Import: test.avs") == 0);
        CHECK(effectTypeKey(EffectParams{ImportNotesParams{}}) == "importNotes");
        // A type of its own, not stored as Comment — otherwise the log would be
        // an editable comment after loading.
        CHECK(effectTypeKey(EffectParams{CommentParams{}}) != "importNotes");
    }

    TEST_CASE("Set Render Mode: node switch and override are independent")
    {
        // Up to S51 the params visitor wrote its override flag under the same
        // key "enabled" as the node and overwrote it — the
        // eye state was lost when saving. The old test did not see that
        // because it checks only the params flag (the same gap as with the
        // Texer II decoder). All four combinations individually.
        for (const bool nodeOn : {false, true})
        {
            for (const bool overrideOn : {false, true})
            {
                ChainNode root;
                root.params = ListParams{};
                ChainNode leaf;
                SetRenderModeParams sp;
                sp.enabled = overrideOn;
                sp.lineBlend = 2;
                leaf.params = sp;
                leaf.enabled = nodeOn;
                root.children.push_back(std::move(leaf));

                const ChainNode r = chainFromJson(chainToJson(root), nullptr);
                REQUIRE(r.children.size() == 1);
                CHECK(r.children[0].enabled == nodeOn);
                CHECK(std::get<SetRenderModeParams>(r.children[0].params).enabled ==
                      overrideOn);
            }
        }

        // Old files: there "enabled" carried the override flag (and overwrote the
        // node switch). It must still be read, otherwise
        // existing .lvfx flip to the default. The old layout is reconstructed from real
        // JSON, so that the case does not miss the point through an incomplete
        // hand-built document.
        ChainNode legacyRoot;
        legacyRoot.params = ListParams{};
        ChainNode legacyLeaf;
        SetRenderModeParams lp;
        lp.enabled = false;
        lp.lineBlend = 2;
        legacyLeaf.params = lp;
        legacyRoot.children.push_back(std::move(legacyLeaf));
        QJsonObject legacy = chainToJson(legacyRoot);  // {header, root}
        QJsonObject legacyRootObj = legacy["root"].toObject();
        QJsonArray kids = legacyRootObj["children"].toArray();
        REQUIRE(kids.size() == 1);
        QJsonObject kid = kids[0].toObject();
        kid.remove("overrideBlend");
        kid["enabled"] = false;  // this is how the old serializer wrote it
        kids[0] = kid;
        legacyRootObj["children"] = kids;
        legacy["root"] = legacyRootObj;

        const ChainNode old = chainFromJson(legacy, nullptr);
        REQUIRE(old.children.size() == 1);
        CHECK(std::get<SetRenderModeParams>(old.children[0].params).enabled == false);
    }

    TEST_CASE("Render Scale parameters survive the round trip (S47)")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode leaf;
        RenderScaleParams sp;
        sp.divisor = 4;
        sp.filter = 1;
        leaf.params = sp;
        root.children.push_back(std::move(leaf));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 1);
        const auto& p = std::get<RenderScaleParams>(r.children[0].params);
        CHECK(p.divisor == 4);
        CHECK(p.filter == 1);
        CHECK(effectTypeKey(EffectParams{RenderScaleParams{}}) == "renderScale");
    }

    TEST_CASE("Bloom parameters survive the round trip (S48; Lights stage 1)")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode leaf;
        BloomParams bp;
        bp.downsample = 3;
        bp.radius = 12;
        bp.intensity = 1.5f;
        bp.threshold = 0.25f;
        bp.vignette = true;
        bp.vignetteStrength = 0.4f;
        bp.post = false;  // non-default — must survive the round trip
        leaf.params = bp;
        root.children.push_back(std::move(leaf));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 1);
        const auto& p = std::get<BloomParams>(r.children[0].params);
        CHECK(p.downsample == 3);
        CHECK(p.radius == 12);
        CHECK(p.intensity == doctest::Approx(1.5f));
        CHECK(p.threshold == doctest::Approx(0.25f));
        CHECK(p.vignette == true);
        CHECK(p.vignetteStrength == doctest::Approx(0.4f));
        CHECK(p.post == false);
        CHECK(BloomParams{}.post == true);  // default: display-only (S48)
        CHECK(effectTypeKey(EffectParams{BloomParams{}}) == "bloom");
    }

    TEST_CASE("Camera3D parameters survive the round trip (S48; Lights stage 1)")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode leaf;
        Camera3DParams cp;
        cp.px = 1.0f; cp.py = 2.0f; cp.pz = -8.0f;
        cp.tx = 0.5f; cp.ty = -0.5f; cp.tz = 3.0f;
        cp.fov = 45.0f;
        cp.roll = 90.0f;
        cp.fogStart = 2.0f;
        cp.fogEnd = 12.0f;
        cp.fogColor = 0x102030;
        cp.initCode = "px=1";
        cp.frameCode = "roll=roll+1";
        cp.beatCode = "fov=60";
        leaf.params = cp;
        root.children.push_back(std::move(leaf));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 1);
        const auto& p = std::get<Camera3DParams>(r.children[0].params);
        CHECK(p.px == doctest::Approx(1.0f));
        CHECK(p.py == doctest::Approx(2.0f));
        CHECK(p.pz == doctest::Approx(-8.0f));
        CHECK(p.tx == doctest::Approx(0.5f));
        CHECK(p.ty == doctest::Approx(-0.5f));
        CHECK(p.tz == doctest::Approx(3.0f));
        CHECK(p.fov == doctest::Approx(45.0f));
        CHECK(p.roll == doctest::Approx(90.0f));
        CHECK(p.fogStart == doctest::Approx(2.0f));
        CHECK(p.fogEnd == doctest::Approx(12.0f));
        CHECK(p.fogColor == 0x102030u);
        CHECK(p.initCode == "px=1");
        CHECK(p.frameCode == "roll=roll+1");
        CHECK(p.beatCode == "fov=60");
        CHECK(effectTypeKey(EffectParams{Camera3DParams{}}) == "camera3d");
    }

    TEST_CASE("SuperScope3D parameters survive the round trip (S48; Lights stage 1)")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode leaf;
        SuperScope3DParams sp;
        sp.initCode = "n=800";
        sp.frameCode = "t=t+0.02";
        sp.beatCode = "t=0";
        sp.pointCode = "x=i;y=v;z=t;size=0.2";
        sp.pointCount = 512;
        sp.renderMode = 1;
        sp.size = 0.25f;
        sp.falloff = 6.0f;
        sp.audioChannel = 1;
        sp.spectrumSource = true;
        leaf.params = sp;
        root.children.push_back(std::move(leaf));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 1);
        const auto& p = std::get<SuperScope3DParams>(r.children[0].params);
        CHECK(p.initCode == "n=800");
        CHECK(p.frameCode == "t=t+0.02");
        CHECK(p.beatCode == "t=0");
        CHECK(p.pointCode == "x=i;y=v;z=t;size=0.2");
        CHECK(p.pointCount == 512);
        CHECK(p.renderMode == 1);
        CHECK(p.size == doctest::Approx(0.25f));
        CHECK(p.falloff == doctest::Approx(6.0f));
        CHECK(p.audioChannel == 1);
        CHECK(p.spectrumSource == true);
        CHECK(effectTypeKey(EffectParams{SuperScope3DParams{}}) == "superScope3d");
    }

    TEST_CASE("Terrain3D parameters survive the round trip (S48; Lights stage 2)")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode leaf;
        Terrain3DParams tp;
        tp.resolution = 48;
        tp.extent = 6.0f;
        tp.baseAmp = 0.3f;
        tp.yOffset = -1.2f;
        tp.ringAmp = 2.0f;
        tp.relax = 0.25f;
        tp.flatten = 0.1f;
        tp.drawMesh = false;
        tp.meshColor = 0x202428;
        tp.drawDots = true;
        tp.dotSize = 0.08f;
        tp.falloff = 6.0f;
        tp.colorLow = 0x001020;
        tp.colorHigh = 0x80FFEE;
        tp.initCode = "x=1";
        tp.frameCode = "megabuf(0)=1";
        tp.beatCode = "b=1";
        tp.pointCode = "red=h";
        leaf.params = tp;
        root.children.push_back(std::move(leaf));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 1);
        const auto& p = std::get<Terrain3DParams>(r.children[0].params);
        CHECK(p.resolution == 48);
        CHECK(p.extent == doctest::Approx(6.0f));
        CHECK(p.baseAmp == doctest::Approx(0.3f));
        CHECK(p.yOffset == doctest::Approx(-1.2f));
        CHECK(p.ringAmp == doctest::Approx(2.0f));
        CHECK(p.relax == doctest::Approx(0.25f));
        CHECK(p.flatten == doctest::Approx(0.1f));
        CHECK(p.drawMesh == false);
        CHECK(p.meshColor == 0x202428u);
        CHECK(p.drawDots == true);
        CHECK(p.dotSize == doctest::Approx(0.08f));
        CHECK(p.falloff == doctest::Approx(6.0f));
        CHECK(p.colorLow == 0x001020u);
        CHECK(p.colorHigh == 0x80FFEEu);
        CHECK(p.initCode == "x=1");
        CHECK(p.frameCode == "megabuf(0)=1");
        CHECK(p.beatCode == "b=1");
        CHECK(p.pointCode == "red=h");
        CHECK(effectTypeKey(EffectParams{Terrain3DParams{}}) == "terrain3d");
    }

    TEST_CASE("GlowOrbs parameters survive the round trip (S48; Lights stage 2)")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode leaf;
        GlowOrbsParams gp;
        gp.orbCount = 7;
        gp.haloScale = 3.0f;
        gp.haloIntensity = 1.2f;
        gp.falloff = 5.0f;
        gp.initCode = "n=3";
        gp.frameCode = "t=t+0.01";
        gp.beatCode = "flashall=1";
        gp.pointCode = "x=i;radius=0.5;flash=flashall";
        leaf.params = gp;
        root.children.push_back(std::move(leaf));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 1);
        const auto& p = std::get<GlowOrbsParams>(r.children[0].params);
        CHECK(p.orbCount == 7);
        CHECK(p.haloScale == doctest::Approx(3.0f));
        CHECK(p.haloIntensity == doctest::Approx(1.2f));
        CHECK(p.falloff == doctest::Approx(5.0f));
        CHECK(p.initCode == "n=3");
        CHECK(p.frameCode == "t=t+0.01");
        CHECK(p.beatCode == "flashall=1");
        CHECK(p.pointCode == "x=i;radius=0.5;flash=flashall");
        CHECK(effectTypeKey(EffectParams{GlowOrbsParams{}}) == "glowOrbs");
    }

    TEST_CASE("Batch H module type keys are stable and unique")
    {
        CHECK(effectTypeKey(EffectParams{Fractal3DParams{}}) == "fractal3D");
        CHECK(effectTypeKey(EffectParams{LyapunovParams{}}) == "lyapunov");
        CHECK(effectTypeKey(EffectParams{KleinianParams{}}) == "kleinian");
        CHECK(effectTypeKey(EffectParams{FractalZoomerParams{}}) == "fractalZoomer");
        CHECK(effectTypeKey(EffectParams{StrangeAttractorParams{}}) == "strangeAttractor");
        CHECK(effectTypeKey(EffectParams{FlameParams{}}) == "flame");
        CHECK(effectTypeKey(EffectParams{ReactionDiffusionParams{}}) == "reactionDiffusion");
    }

    TEST_CASE("Fractal 3D parameters survive the round trip")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode leaf; Fractal3DParams fp;
        fp.type = 3; fp.yaw = 1.2f; fp.pitch = -0.4f; fp.dist = 5.0f;
        fp.power = 6.0f; fp.scale = 2.4f; fp.fold = 1.3f; fp.maxSteps = 128;
        fp.maxIter = 12; fp.juliaX = 0.4f; fp.ao = false; fp.background = 0x101820;
        fp.gradientPreset = "Ocean"; fp.blend = 2; fp.frameCode = "yaw=yaw+treble";
        leaf.params = fp; root.children.push_back(std::move(leaf));
        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        const auto& p = std::get<Fractal3DParams>(r.children[0].params);
        CHECK(p.type == 3);
        CHECK(p.dist == doctest::Approx(5.0f));
        CHECK(p.maxSteps == 128);
        CHECK(p.ao == false);
        CHECK(p.background == 0x101820u);
        CHECK(p.gradientPreset == "Ocean");
        CHECK(p.frameCode == "yaw=yaw+treble");
    }

    TEST_CASE("Lyapunov/Kleinian parameters survive the round trip")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode a; LyapunovParams lp;
        lp.sequence = "AABAB"; lp.aMin = 3.0f; lp.bMax = 3.9f; lp.iterations = 500;
        lp.negColor = 0x080810; lp.gradientPreset = "Fire"; lp.blend = 1;
        a.params = lp; root.children.push_back(std::move(a));
        ChainNode b; KleinianParams kp;
        kp.p = 7; kp.q = 3; kp.iterations = 40; kp.morph = 1.1f; kp.zoom = 1.5f;
        kp.frameCode = "morph=morph+0.01"; b.params = kp;
        root.children.push_back(std::move(b));
        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        const auto& lo = std::get<LyapunovParams>(r.children[0].params);
        CHECK(lo.sequence == "AABAB");
        CHECK(lo.iterations == 500);
        CHECK(lo.negColor == 0x080810u);
        const auto& ko = std::get<KleinianParams>(r.children[1].params);
        CHECK(ko.p == 7);
        CHECK(ko.q == 3);
        CHECK(ko.morph == doctest::Approx(1.1f));
        CHECK(ko.frameCode == "morph=morph+0.01");
    }

    TEST_CASE("Zoomer/Attractor/Flame/ReactionDiffusion survive the round trip")
    {
        ChainNode root; root.params = ListParams{};
        ChainNode z; FractalZoomerParams zp;
        zp.type = 2; zp.zoomSpeed = 1.05f; zp.feedback = 0.7f; zp.maxIter = 300;
        z.params = zp; root.children.push_back(std::move(z));
        ChainNode s; StrangeAttractorParams sp;
        sp.type = 3; sp.a = 0.95f; sp.points = 8000; sp.useGradient = false;
        sp.color = 0x223344; sp.blend = 2; s.params = sp;
        root.children.push_back(std::move(s));
        ChainNode fl; FlameParams flp;
        flp.variation = 3; flp.functions = 4; flp.points = 50000; flp.blend = 1;
        fl.params = flp; root.children.push_back(std::move(fl));
        ChainNode rd; ReactionDiffusionParams rp;
        rp.feed = 0.037f; rp.kill = 0.06f; rp.stepsPerFrame = 12; rp.seedOnBeat = false;
        rp.frameCode = "feed=0.03+bass*0.02"; rd.params = rp;
        root.children.push_back(std::move(rd));

        const ChainNode r = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(r.children.size() == 4);
        CHECK(std::get<FractalZoomerParams>(r.children[0].params).type == 2);
        CHECK(std::get<FractalZoomerParams>(r.children[0].params).feedback == doctest::Approx(0.7f));
        CHECK(std::get<StrangeAttractorParams>(r.children[1].params).type == 3);
        CHECK(std::get<StrangeAttractorParams>(r.children[1].params).useGradient == false);
        CHECK(std::get<StrangeAttractorParams>(r.children[1].params).color == 0x223344u);
        CHECK(std::get<FlameParams>(r.children[2].params).variation == 3);
        CHECK(std::get<FlameParams>(r.children[2].params).functions == 4);
        CHECK(std::get<ReactionDiffusionParams>(r.children[3].params).stepsPerFrame == 12);
        CHECK(std::get<ReactionDiffusionParams>(r.children[3].params).seedOnBeat == false);
        CHECK(std::get<ReactionDiffusionParams>(r.children[3].params).frameCode == "feed=0.03+bass*0.02");
    }

    TEST_CASE("Round trip keeps structure and parameters")
    {
        const ChainNode original = buildRichChain();
        const QJsonObject json = chainToJson(original);

        QStringList report;
        const ChainNode restored = chainFromJson(json, &report);
        CHECK(report.isEmpty());

        // structure
        REQUIRE(restored.isList());
        REQUIRE(restored.children.size() == 3);
        CHECK(std::get<ListParams>(restored.params).clearEveryFrame == true);

        // Fadeout
        REQUIRE(std::holds_alternative<FadeoutParams>(restored.children[0].params));
        const auto& f = std::get<FadeoutParams>(restored.children[0].params);
        CHECK(f.fadeLen == 20);
        CHECK(f.color == 0x123456);

        // SuperScope
        REQUIRE(std::holds_alternative<SuperScopeParams>(restored.children[1].params));
        const auto& s = std::get<SuperScopeParams>(restored.children[1].params);
        CHECK(s.pointCode == "x=i;y=v");
        CHECK(s.frameCode == "t=t+0.1");
        CHECK(s.pointCount == 512);
        CHECK(s.renderMode == 2);
        CHECK(s.lineWidth == doctest::Approx(3.5f));
        CHECK(s.audioChannel == 1);

        // nested list + blend + code
        REQUIRE(restored.children[2].isList());
        const auto& nl = std::get<ListParams>(restored.children[2].params);
        CHECK(nl.blendIn == BlendMode::Buffer);
        CHECK(nl.blendOut == BlendMode::FiftyFifty);
        CHECK(nl.inAdjustAlpha == 200);
        CHECK(nl.bufferIn == 4);
        CHECK(nl.bufferOut == 2);
        CHECK(nl.bufferInInvert == true);
        CHECK(nl.bufferOutInvert == false);
        CHECK(nl.onBeatRender == true);
        CHECK(nl.onBeatFrames == 5);
        CHECK(nl.useCode == true);
        CHECK(nl.frameCode == "enabled=1");
        REQUIRE(restored.children[2].children.size() == 1);
        const auto& cm = std::get<ColorModifierParams>(restored.children[2].children[0].params);
        CHECK(cm.levelCode == "red=red*0.5");
        CHECK(cm.recompute == false);
    }

    TEST_CASE("enabled flag and displayName survive the round trip")
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode inv;
        inv.params = InvertParams{};
        inv.enabled = false;
        inv.displayName = "Mein Invert";
        root.children.push_back(std::move(inv));
        compileChain(root);

        const ChainNode restored = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(restored.children.size() == 1);
        CHECK(restored.children[0].enabled == false);
        CHECK(restored.children[0].displayName == "Mein Invert");
    }

    TEST_CASE("unknown type key loads as passthrough (forward compatibility)")
    {
        QJsonObject node;
        node["type"] = "someFutureEffect";
        node["enabled"] = true;
        QJsonObject root;
        root["type"] = "list";
        QJsonArray children;
        children.append(node);
        root["children"] = children;
        QJsonObject doc;
        doc["root"] = root;

        QStringList report;
        const ChainNode restored = chainFromJson(doc, &report);
        REQUIRE(restored.children.size() == 1);
        CHECK(std::holds_alternative<PassthroughParams>(restored.children[0].params));
    }

    TEST_CASE("non-list root is wrapped into a list")
    {
        QJsonObject root;
        root["type"] = "invert";
        QJsonObject doc;
        doc["root"] = root;

        const ChainNode restored = chainFromJson(doc, nullptr);
        CHECK(restored.isList());
        REQUIRE(restored.children.size() == 1);
        CHECK(std::holds_alternative<InvertParams>(restored.children[0].params));
    }
}

// =============================================================================
// Milkdrop-Meganode (N1/N2, Session 41)
// =============================================================================

TEST_SUITE("MilkdropNode")
{
    TEST_CASE("Round trip: embedded preset + node parameters")
    {
        ChainNode root;
        root.params = ListParams{};

        MilkdropNodeParams mp;
        mp.preset.name = "roundtrip";
        mp.preset.decay = 0.955;
        mp.preset.perFrameInit = "q1=1;";
        mp.preset.perFrame = "zoom=zoom+0.01*sin(time);";
        mp.preset.perPixel = "rot=rot+q1*0.02;";
        mp.preset.warpShaderText =
            "shader_body { ret = 1 - tex2D(sampler_main, uv).xyz; }";
        mp.preset.warpInfo = lumi::milk::analyzeWarpShader(mp.preset.warpShaderText);
        lumi::milkdrop::WaveState w;
        w.index = 2;
        w.enabled = true;
        w.pointCode = "x=i;y=v;";
        mp.preset.waves.push_back(w);
        mp.presetDir = "C:/tmp/presets";
        mp.meshX = 48;
        mp.meshY = 36;
        mp.debugGrid = true;
        mp.debugMotionVectors = true;
        ChainNode milk;
        milk.params = std::move(mp);
        root.children.push_back(std::move(milk));
        compileChain(root);

        CHECK(effectTypeKey(root.children[0].params) == "milkdrop");

        QStringList report;
        const ChainNode back = chainFromJson(chainToJson(root), &report);
        REQUIRE(back.children.size() == 1);
        const auto* rp = std::get_if<MilkdropNodeParams>(&back.children[0].params);
        REQUIRE(rp != nullptr);
        CHECK(rp->preset.name == "roundtrip");
        CHECK(rp->preset.decay == doctest::Approx(0.955));
        CHECK(rp->preset.perFrameInit == "q1=1;");
        CHECK(rp->preset.perFrame == "zoom=zoom+0.01*sin(time);");
        CHECK(rp->preset.perPixel == "rot=rot+q1*0.02;");
        CHECK(rp->preset.warpShaderText ==
              "shader_body { ret = 1 - tex2D(sampler_main, uv).xyz; }");
        // The classification is derived ANEW when loading (SSOT = shader text)
        CHECK(rp->preset.warpInfo.shaderClass == lumi::milk::ShaderClass::Custom);
        REQUIRE(rp->preset.waves.size() == 1);
        CHECK(rp->preset.waves[0].enabled);
        CHECK(rp->preset.waves[0].pointCode == "x=i;y=v;");
        CHECK(rp->presetDir == "C:/tmp/presets");
        CHECK(rp->meshX == 48);
        CHECK(rp->meshY == 36);
        CHECK(rp->debugGrid);
        CHECK(rp->debugMotionVectors);
        CHECK(rp->revision >= 1);
    }

    TEST_CASE("Image embedding (S43): referenced ones stay and orphaned ones are dropped")
    {
        // Decision Patrik S43: when saving, exactly the currently
        // referenced images are embedded (file preferred, otherwise the
        // existing embedding); old entries that are no longer referenced
        // disappear automatically.
        ChainNode root;
        root.params = ListParams{};
        MilkdropNodeParams mp;
        mp.preset.name = "embed";
        lumi::milkdrop::SpriteState sp;
        sp.index = 1;
        sp.imageName = "triangle.png";
        mp.preset.sprites.push_back(sp);
        mp.preset.compShaderText =
            "sampler sampler_lines2;\n"
            "shader_body { ret = tex2D(sampler_lines2, uv).xyz; }";
        // presetDir points nowhere -> file cannot be found, the EXISTING
        // embedding must be kept; 'verwaist' is not referenced
        mp.presetDir = "C:/gibt/es/nicht";
        mp.embeddedImages["triangle.png"] = "U3ByaXRl";  // "Sprite" (Base64)
        mp.embeddedImages["lines2"] = "VGV4dHVy";        // "Textur"
        mp.embeddedImages["verwaist"] = "QWx0";          // not referenced
        ChainNode milk;
        milk.params = std::move(mp);
        root.children.push_back(std::move(milk));
        compileChain(root);

        const ChainNode back = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(back.children.size() == 1);
        const auto* rp = std::get_if<MilkdropNodeParams>(&back.children[0].params);
        REQUIRE(rp != nullptr);
        CHECK(rp->embeddedImages.size() == 2);
        CHECK(rp->embeddedImages.count("triangle.png") == 1);
        CHECK(rp->embeddedImages.count("lines2") == 1);
        CHECK(rp->embeddedImages.count("verwaist") == 0);
        CHECK(rp->embeddedImages.at("lines2") == "VGV4dHVy");
    }

    TEST_CASE("compileChain clamps the mesh and ensures a revision")
    {
        ChainNode root;
        root.params = ListParams{};
        MilkdropNodeParams mp;
        mp.meshX = 500;
        mp.meshY = 1;
        mp.revision = 0;
        ChainNode n;
        n.params = std::move(mp);
        root.children.push_back(std::move(n));
        compileChain(root);

        const auto* p = std::get_if<MilkdropNodeParams>(&root.children[0].params);
        REQUIRE(p != nullptr);
        CHECK(p->meshX == 96);
        CHECK(p->meshY == 6);
        CHECK(p->revision == 1);
        CHECK(root.children[0].displayName == "Milkdrop");
    }

    TEST_CASE("MultiEffectVisualizer::loadMilkFile installs a Milkdrop node")
    {
        const std::filesystem::path preset = repoRoot() / "asset" / "calibration" /
                                             "milkdrop" / "c1" / "01_warp_drift.milk";
        REQUIRE(std::filesystem::exists(preset));

        MultiEffectVisualizer host;
        QStringList report;
        REQUIRE(host.loadMilkFile(QString::fromStdWString(preset.wstring()), &report));

        const ChainNode& root = host.chain();
        REQUIRE(root.isList());
        REQUIRE(root.children.size() == 1);
        const auto* mp = std::get_if<MilkdropNodeParams>(&root.children[0].params);
        REQUIRE(mp != nullptr);
        CHECK(mp->preset.warpInfo.shaderClass == lumi::milk::ShaderClass::Custom);
        CHECK(!mp->preset.warpShaderText.empty());
        CHECK(mp->revision == 1);
        CHECK(!mp->presetDir.empty());
        CHECK(root.children[0].nodeId != 0);  // setChain has compiled

        // The import report is on par with the old standalone path (transpile note)
        bool hasTranspileNote = false;
        for (const QString& line : report)
        {
            if (line.contains(QStringLiteral("GLSL"))) hasTranspileNote = true;
        }
        CHECK(hasTranspileNote);
    }

    TEST_CASE("Buffer swap (S66): round trip + migration + transient fields")
    {
        ChainNode root;
        root.params = ListParams{};
        MilkdropNodeParams mp;
        mp.preset.name = "wechsel";
        mp.pufferWechsel = BufferSwap::Fading;
        mp.pufferFading = 0.25;
        mp.changeCounter = 7;   // transient — must NOT travel along
        mp.changeInherited = 0.25;
        ChainNode n;
        n.params = std::move(mp);
        root.children.push_back(std::move(n));
        compileChain(root);

        const ChainNode back = chainFromJson(chainToJson(root), nullptr);
        REQUIRE(back.children.size() == 1);
        const auto* rp = std::get_if<MilkdropNodeParams>(&back.children[0].params);
        REQUIRE(rp != nullptr);
        CHECK(rp->pufferWechsel == BufferSwap::Fading);
        CHECK(rp->pufferFading == doctest::Approx(0.25));
        CHECK(rp->pufferAusblendSek == doctest::Approx(2.0));
        CHECK(rp->changeCounter == 0);
        CHECK(rp->changeInherited == doctest::Approx(1.0));
        CHECK(rp->changeFadeOutSec == doctest::Approx(0.0));

        // Fade-out round trip (S66): mode + duration travel along
        {
            ChainNode root2;
            root2.params = ListParams{};
            MilkdropNodeParams mp2;
            mp2.pufferWechsel = BufferSwap::FadeOut;
            mp2.pufferAusblendSek = 5.5;
            ChainNode n2;
            n2.params = std::move(mp2);
            root2.children.push_back(std::move(n2));
            compileChain(root2);
            const ChainNode back2 = chainFromJson(chainToJson(root2), nullptr);
            const auto* rp2 =
                std::get_if<MilkdropNodeParams>(&back2.children[0].params);
            REQUIRE(rp2 != nullptr);
            CHECK(rp2->pufferWechsel == BufferSwap::FadeOut);
            CHECK(rp2->pufferAusblendSek == doctest::Approx(5.5));
        }

        // Migration: document WITHOUT the fields ⇒ AppSetting + 0.5
        QJsonObject o = chainToJson(root);
        QJsonObject rootObj = o.value("root").toObject();
        QJsonArray children = rootObj.value("children").toArray();
        QJsonObject node = children.at(0).toObject();
        node.remove("pufferWechsel");
        node.remove("pufferFading");
        children[0] = node;
        rootObj["children"] = children;
        o["root"] = rootObj;
        const ChainNode legacy = chainFromJson(o, nullptr);
        const auto* lp = std::get_if<MilkdropNodeParams>(&legacy.children[0].params);
        REQUIRE(lp != nullptr);
        CHECK(lp->pufferWechsel == BufferSwap::AppSetting);
        CHECK(lp->pufferFading == doctest::Approx(0.5));
    }

    TEST_CASE("Buffer swap (S66): in-place swap dissolves the inherited share")
    {
        const std::filesystem::path preset = repoRoot() / "asset" / "calibration" /
                                             "milkdrop" / "c1" / "01_warp_drift.milk";
        REQUIRE(std::filesystem::exists(preset));
        const QString path = QString::fromStdString(preset.string());

        MultiEffectVisualizer host;
        REQUIRE(host.loadMilkFile(path, nullptr));
        {
            const auto* mp =
                std::get_if<MilkdropNodeParams>(&host.chain().children[0].params);
            REQUIRE(mp != nullptr);
            CHECK(mp->changeCounter == 0);
        }

        // Second load = in-place swap. App default Keep ⇒ inherited 1.0
        REQUIRE(host.loadMilkFile(path, nullptr));
        {
            const auto* mp =
                std::get_if<MilkdropNodeParams>(&host.chain().children[0].params);
            REQUIRE(mp != nullptr);
            CHECK(mp->changeCounter == 1);
            CHECK(mp->changeInherited == doctest::Approx(1.0));
            CHECK(mp->revision == 2);
        }

        // App default Delete takes effect with the node setting AppSetting
        host.setMilkdropBufferChangeDefault(BufferSwap::Delete, 0.5);
        REQUIRE(host.loadMilkFile(path, nullptr));
        {
            const auto* mp =
                std::get_if<MilkdropNodeParams>(&host.chain().children[0].params);
            REQUIRE(mp != nullptr);
            CHECK(mp->changeCounter == 2);
            CHECK(mp->changeInherited == doctest::Approx(0.0));
        }

        // node setting Fading overrides the app default
        {
            auto* mp =
                std::get_if<MilkdropNodeParams>(&host.chain().children[0].params);
            REQUIRE(mp != nullptr);
            mp->pufferWechsel = BufferSwap::Fading;
            mp->pufferFading = 0.3;
        }
        REQUIRE(host.loadMilkFile(path, nullptr));
        {
            const auto* mp =
                std::get_if<MilkdropNodeParams>(&host.chain().children[0].params);
            REQUIRE(mp != nullptr);
            CHECK(mp->changeCounter == 3);
            CHECK(mp->changeInherited == doctest::Approx(0.3));
            // the node setting itself survives the preset swap
            CHECK(mp->pufferWechsel == BufferSwap::Fading);
            CHECK(mp->pufferFading == doctest::Approx(0.3));
        }

        // Fade-out (S66): inherited value stays (1.0), duration is passed on
        {
            auto* mp =
                std::get_if<MilkdropNodeParams>(&host.chain().children[0].params);
            REQUIRE(mp != nullptr);
            mp->pufferWechsel = BufferSwap::FadeOut;
            mp->pufferAusblendSek = 3.5;
        }
        REQUIRE(host.loadMilkFile(path, nullptr));
        {
            const auto* mp =
                std::get_if<MilkdropNodeParams>(&host.chain().children[0].params);
            REQUIRE(mp != nullptr);
            CHECK(mp->changeCounter == 4);
            CHECK(mp->changeInherited == doctest::Approx(1.0));
            CHECK(mp->changeFadeOutSec == doctest::Approx(3.5));
        }

        // ... and a subsequent change with Fading clears the fade-out duration again
        {
            auto* mp =
                std::get_if<MilkdropNodeParams>(&host.chain().children[0].params);
            REQUIRE(mp != nullptr);
            mp->pufferWechsel = BufferSwap::Fading;
        }
        REQUIRE(host.loadMilkFile(path, nullptr));
        {
            const auto* mp =
                std::get_if<MilkdropNodeParams>(&host.chain().children[0].params);
            REQUIRE(mp != nullptr);
            CHECK(mp->changeCounter == 5);
            CHECK(mp->changeFadeOutSec == doctest::Approx(0.0));
        }
    }
}

// "Preset as Group" (S82): preset file → tree without the running chain, and
// from it the content of a host group (decision Patrik S82: copy, 1a/2a)
TEST_SUITE("PresetAsGroup")
{
    namespace
    {
    bool allIdsZero(const ChainNode& n)
    {
        if (n.nodeId != 0) return false;
        for (const ChainNode& c : n.children)
            if (!allIdsZero(c)) return false;
        return true;
    }

    bool hasRenderScale(const ChainNode& n)
    {
        if (std::holds_alternative<RenderScaleParams>(n.params)) return true;
        for (const ChainNode& c : n.children)
            if (hasRenderScale(c)) return true;
        return false;
    }
    }  // namespace

    TEST_CASE(".milk: one Milkdrop node and the neutral root is dropped")
    {
        const std::filesystem::path preset = repoRoot() / "asset" / "calibration" /
                                             "milkdrop" / "c1" / "01_warp_drift.milk";
        REQUIRE(std::filesystem::exists(preset));

        ChainNode tree;
        QStringList report;
        REQUIRE(MultiEffectVisualizer::buildPresetTree(
            QString::fromStdWString(preset.wstring()), tree, &report));
        REQUIRE(tree.isList());
        REQUIRE(tree.children.size() == 1);
        CHECK(std::holds_alternative<MilkdropNodeParams>(tree.children[0].params));

        const auto content = MultiEffectVisualizer::presetGroupChildren(std::move(tree));
        REQUIRE(content.size() == 1);
        CHECK(std::holds_alternative<MilkdropNodeParams>(content[0].params));
    }

    TEST_CASE(".avs: like loadAvsFile but without a Render Scale node")
    {
        const std::filesystem::path preset = repoRoot() / "asset" / "avs" /
                                             "Community Picks" /
                                             "amphirion - Ex Deux Mechanica.avs";
        REQUIRE(std::filesystem::exists(preset));
        const QString filePath = QString::fromStdWString(preset.wstring());

        ChainNode tree;
        REQUIRE(MultiEffectVisualizer::buildPresetTree(filePath, tree));
        CHECK_FALSE(hasRenderScale(tree));  // acts globally — not into a group

        // Parity: loadAvsFile = the same tree + exactly one Render Scale in front
        MultiEffectVisualizer host;
        (void)host.loadAvsFile(filePath);
        REQUIRE(host.chain().children.size() == tree.children.size() + 1);
        CHECK(std::holds_alternative<RenderScaleParams>(host.chain().children[0].params));
        for (std::size_t i = 0; i < tree.children.size(); ++i)
        {
            CHECK(effectTypeKey(tree.children[i].params) ==
                  effectTypeKey(host.chain().children[i + 1].params));
        }
    }

    TEST_CASE(".lvfx: a root with its own settings stays as an inner list")
    {
        const ChainNode source = buildRichChain();  // clearEveryFrame, compiled
        const std::filesystem::path file =
            std::filesystem::temp_directory_path() / "lumiviz_preset_als_gruppe.lvfx";
        const QString filePath = QString::fromStdWString(file.wstring());
        REQUIRE(saveChainToFile(source, filePath));

        ChainNode tree;
        REQUIRE(MultiEffectVisualizer::buildPresetTree(filePath, tree));
        std::filesystem::remove(file);

        const auto content = MultiEffectVisualizer::presetGroupChildren(std::move(tree));
        REQUIRE(content.size() == 1);  // the root as ONE list
        const auto* lp = std::get_if<ListParams>(&content[0].params);
        REQUIRE(lp != nullptr);
        CHECK(lp->clearEveryFrame);
        CHECK(content[0].children.size() == source.children.size());
        CHECK(allIdsZero(content[0]));  // compileChain assigns new ones
    }

    TEST_CASE("Unknown extension or missing file: false and the target unchanged")
    {
        ChainNode tree;
        tree.displayName = "unberuehrt";
        CHECK_FALSE(MultiEffectVisualizer::buildPresetTree(QStringLiteral("x.txt"), tree));
        CHECK_FALSE(MultiEffectVisualizer::buildPresetTree(
            QStringLiteral("gibt/es/nicht.lvfx"), tree));
        CHECK(tree.displayName == "unberuehrt");
    }
}

// Block F, F4 (S85): modulations at the node — in the file only when assigned
TEST_SUITE("Modulation F4")
{
    TEST_CASE("Round trip: source; depth; rate; smoothing; check mark; node switch")
    {
        ChainNode n;
        n.params = BloomParams{};
        FieldModulation lfo;
        lfo.field = "intensity";
        lfo.source = ModSource::LfoTriangle;
        lfo.depth = -0.3;
        lfo.rateHz = 2.5;
        FieldModulation beat;
        beat.field = "threshold";
        beat.source = ModSource::BeatEnvelope;
        beat.depth = 0.5;
        beat.smoothing = 0.4;
        beat.active = false;
        n.mods = {lfo, beat};
        n.modsActive = false;

        const QJsonObject j = nodeToJson(n);
        REQUIRE(j.value("mods").isArray());
        CHECK_FALSE(j.value("modulationActive").toBool(true));
        const QJsonObject jb = j.value("mods").toArray().at(1).toObject();
        CHECK(jb.value("source").toString() == QStringLiteral("beatEnvelope"));
        CHECK_FALSE(jb.contains("rateHz"));  // rate only for LFOs

        const ChainNode r = nodeFromJson(j, nullptr);
        REQUIRE(r.mods.size() == 2);
        CHECK_FALSE(r.modsActive);
        CHECK(r.mods[0].field == "intensity");
        CHECK(r.mods[0].source == ModSource::LfoTriangle);
        CHECK(r.mods[0].depth == doctest::Approx(-0.3));
        CHECK(r.mods[0].rateHz == doctest::Approx(2.5));
        CHECK(r.mods[0].active);
        CHECK(r.mods[1].source == ModSource::BeatEnvelope);
        CHECK(r.mods[1].smoothing == doctest::Approx(0.4));
        CHECK_FALSE(r.mods[1].active);
    }

    TEST_CASE("Without modulation the file stays as before; an unknown source is reported")
    {
        ChainNode n;
        n.params = BloomParams{};
        const QJsonObject j = nodeToJson(n);
        CHECK_FALSE(j.contains("mods"));
        CHECK_FALSE(j.contains("modulationActive"));

        QJsonObject broken = j;
        QJsonObject m;
        m["field"] = QStringLiteral("intensity");
        m["source"] = QStringLiteral("gibtEsNicht");
        broken["mods"] = QJsonArray{m};
        QStringList report;
        const ChainNode r = nodeFromJson(broken, &report);
        REQUIRE(r.mods.size() == 1);
        CHECK(r.mods[0].source == ModSource::LfoSinus);  // default stays
        CHECK(report.join(QStringLiteral(" | ")).contains(QStringLiteral("unknown source")));
    }

    TEST_CASE("Every source has a unique key and comes back")
    {
        std::set<std::string> keys;
        for (std::size_t i = 0; i < kModSourceKeys.size(); ++i)
        {
            ModSource q{};
            REQUIRE(modSourceFromKey(modSourceKey(static_cast<ModSource>(i)), q));
            CHECK(static_cast<std::size_t>(q) == i);
            keys.insert(kModSourceKeys[i]);
        }
        CHECK(keys.size() == kModSourceKeys.size());
    }
}

// Preset link (S82): host group with `link` — the chain stores only
// the path, the content comes fresh from the file when loading
TEST_SUITE("PresetReference")
{
    namespace
    {
    std::filesystem::path tempFile(const char* name)
    {
        return std::filesystem::temp_directory_path() / "lumiviz_verweis_test" / name;
    }

    ChainNode linkTo(const std::string& filePath)
    {
        ChainNode g;
        HostGroupParams hp;
        hp.verweis = true;
        hp.sourceFile = filePath;
        g.params = hp;
        return g;
    }

    ChainNode chain(std::vector<ChainNode> children)
    {
        ChainNode root;
        root.params = ListParams{};
        root.children = std::move(children);
        compileChain(root);
        return root;
    }

    QString q(const std::filesystem::path& p) { return QString::fromStdWString(p.wstring()); }
    }  // namespace

    TEST_CASE("Save: a reference carries path and switch but no content")
    {
        ChainNode g = linkTo("irgendwo/intro.lvfx");
        ChainNode clear;
        clear.params = ClearParams{};
        g.children.push_back(std::move(clear));  // loaded content
        const ChainNode root = chain({std::move(g)});

        const QJsonObject json = nodeToJson(root.children[0]);
        CHECK(json.value("verweis").toBool());
        CHECK(json.value("sourceFile").toString() == QStringLiteral("irgendwo/intro.lvfx"));
        CHECK_FALSE(json.contains("children"));
    }

    TEST_CASE("Load: a relative reference gets its content from the neighboring file")
    {
        std::filesystem::create_directories(tempFile(""));
        // source: two nodes, neutral root
        ChainNode fade;
        fade.params = FadeoutParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        const ChainNode source = chain({std::move(fade), std::move(clear)});
        REQUIRE(saveChainToFile(source, q(tempFile("intro.lvfx"))));
        // chain with a link via a RELATIVE path
        const ChainNode withLink = chain({linkTo("intro.lvfx")});
        REQUIRE(saveChainToFile(withLink, q(tempFile("show.lvfx"))));

        ChainNode loaded;
        QStringList report;
        REQUIRE(MultiEffectVisualizer::buildPresetTree(q(tempFile("show.lvfx")), loaded,
                                                       &report));
        REQUIRE(loaded.children.size() == 1);
        CHECK(loaded.children[0].isReference());
        CHECK(loaded.children[0].children.size() == 2);  // fresh from intro.lvfx
        CHECK(report.isEmpty());
        std::filesystem::remove_all(tempFile(""));
    }

    // S85: loadChainFromFile assigned the ids BEFORE resolving — the content of the
    // links arrived with nodeId 0, all its nodes shared one
    // runtime (presets ran too fast/too slow until a panel click
    // triggered recompileChain). Two links to the same file as in
    // asset/effectchain/list.lvfx2.
    TEST_CASE("Load: resolved references carry unique ids other than 0")
    {
        std::filesystem::create_directories(tempFile(""));
        ChainNode fade;
        fade.params = FadeoutParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        REQUIRE(saveChainToFile(chain({std::move(fade), std::move(clear)}),
                                q(tempFile("szene.lvfx"))));
        ChainNode a = linkTo("szene.lvfx");
        a.displayName = "A";
        ChainNode b = linkTo("szene.lvfx");
        b.displayName = "B";
        REQUIRE(saveChainToFile(chain({std::move(a), std::move(b)}), q(tempFile("show.lvfx2"))));

        ChainNode loaded;
        REQUIRE(MultiEffectVisualizer::buildPresetTree(q(tempFile("show.lvfx2")), loaded));
        std::set<std::uint64_t> ids;
        int nodes = 0;
        std::function<void(const ChainNode&)> collect = [&](const ChainNode& n) {
            ++nodes;
            CHECK(n.nodeId != 0);
            ids.insert(n.nodeId);
            for (const ChainNode& c : n.children) collect(c);
        };
        collect(loaded);
        CHECK(nodes == 7);  // root + 2 groups + 2 nodes each
        CHECK(ids.size() == static_cast<std::size_t>(nodes));
        std::filesystem::remove_all(tempFile(""));
    }

    // S87, finding Patrik: a link removed, a new one dragged to its
    // place — the old preset was still shown. The ids were assigned as
    // `max + 1`, so the new node inherited the id of the removed one
    // and with it its runtime.
    TEST_CASE("Remove + insert: a new node never gets the id of a removed one")
    {
        ChainNode a;
        a.params = ClearParams{};
        ChainNode b;
        b.params = FadeoutParams{};
        MultiEffectVisualizer vis;
        vis.setChain(chain({std::move(a), std::move(b)}));
        const std::uint64_t old = vis.chain().children[1].nodeId;
        REQUIRE(old != 0);

        // remove, compile, insert (like two panel steps)
        vis.chain().children.pop_back();
        vis.recompileChain();
        ChainNode fresh;
        fresh.params = FadeoutParams{};
        vis.chain().children.push_back(std::move(fresh));
        vis.recompileChain();
        const std::uint64_t second = vis.chain().children[1].nodeId;
        CHECK(second != 0);
        CHECK(second != old);

        // and once more: the second id does not come back either
        vis.chain().children.pop_back();
        ChainNode third;
        third.params = FadeoutParams{};
        vis.chain().children.push_back(std::move(third));
        vis.recompileChain();
        CHECK(vis.chain().children[1].nodeId != old);
        CHECK(vis.chain().children[1].nodeId != second);
        CHECK(vis.chain().children[0].nodeId != vis.chain().children[1].nodeId);
    }

    TEST_CASE("Cycle and missing file: a message instead of an endless loop and the group is empty")
    {
        std::filesystem::create_directories(tempFile(""));
        const ChainNode self = chain({linkTo("selbst.lvfx")});
        REQUIRE(saveChainToFile(self, q(tempFile("selbst.lvfx"))));
        ChainNode loaded;
        QStringList report;
        REQUIRE(MultiEffectVisualizer::buildPresetTree(q(tempFile("selbst.lvfx")), loaded,
                                                       &report));
        CHECK(report.join(QStringLiteral(" | ")).contains(QStringLiteral("Zyklus")));

        ChainNode missing = linkTo("gibt/es/nicht.milk");
        QStringList r2;
        MultiEffectVisualizer::resolvePresetReferences(missing, QString(), &r2);
        CHECK(missing.children.empty());
        CHECK(r2.join(QStringLiteral(" | ")).contains(QStringLiteral("nicht ladbar")));
        std::filesystem::remove_all(tempFile(""));
    }

    TEST_CASE("A reference accepts no children in the editor but a group does")
    {
        ChainNode g;
        g.params = HostGroupParams{};
        CHECK(g.acceptsChildren());
        std::get<HostGroupParams>(g.params).verweis = true;
        CHECK(g.isReference());
        CHECK_FALSE(g.acceptsChildren());
        CHECK(g.isContainer());  // runtime and compiling still see it as a container
    }
}

// S89 (job from Patrik): before every load and when closing, the user is asked whether
// unsaved changes may be lost. The basis is the
// comparison "how would it be saved" against the remembered state.
TEST_SUITE("Unsaved changes")
{
    TEST_CASE("Chain: freshly set is unchanged; an edit is changed; there and back is unchanged")
    {
        MultiEffectVisualizer vis;
        CHECK_FALSE(vis.chainChanged());  // the built-in start chain

        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        ClearParams cp;
        cp.color = 0x112233;
        clear.params = cp;
        root.children = {clear};
        vis.setChain(root);
        CHECK_FALSE(vis.chainChanged());
        CHECK_FALSE(vis.chainProbablyChanged());

        // Edit as from the panel: change a field, recompile
        std::get<ClearParams>(vis.chain().children[0].params).color = 0x445566;
        (void)vis.recompileChain();
        CHECK(vis.chainProbablyChanged());
        CHECK(vis.chainChanged());

        // back and forth is not a change
        std::get<ClearParams>(vis.chain().children[0].params).color = 0x112233;
        (void)vis.recompileChain();
        CHECK_FALSE(vis.chainChanged());

        // Structure: one node more, the eye, the name
        vis.chain().children.push_back(clear);
        (void)vis.recompileChain();
        CHECK(vis.chainChanged());
        vis.chain().children.pop_back();
        vis.chain().children[0].enabled = false;
        (void)vis.recompileChain();
        CHECK(vis.chainChanged());
        vis.chain().children[0].enabled = true;
        vis.chain().children[0].displayName = "Grund";
        (void)vis.recompileChain();
        CHECK(vis.chainChanged());

        // "saved": the caller remembers the state
        vis.rememberChainRevision();
        CHECK_FALSE(vis.chainChanged());
        CHECK_FALSE(vis.chainProbablyChanged());

        // merely recompiling (without a change) marks nothing as changed —
        // not in the cheap version either
        (void)vis.recompileChain();
        CHECK_FALSE(vis.chainProbablyChanged());

        // the exact version also sees a change WITHOUT recompileChain
        vis.chain().children[0].displayName = "Anders";
        CHECK(vis.chainChanged());
    }

    TEST_CASE("Chain: save and load — the loaded chain counts as unchanged")
    {
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString file = tmp.filePath(QStringLiteral("k.lvfx"));
        MultiEffectVisualizer a;
        a.chain().children.clear();
        (void)a.recompileChain();
        CHECK(a.chainChanged());
        REQUIRE(a.saveChainFile(file));
        CHECK(a.chainChanged());  // saveChainFile is const — the caller remembers
        a.rememberChainRevision();
        CHECK_FALSE(a.chainChanged());

        MultiEffectVisualizer b;
        REQUIRE(b.loadChainFile(file));
        (void)b.recompileChain();
        CHECK_FALSE(b.chainChanged());
    }

    // Decision Patrik S89 (3a): Save silently overwrites only the user's OWN
    // .lvfx/.lvfx2 — otherwise it behaves like Save As.
    TEST_CASE("Save against Save As: silent only into the own file with a matching extension")
    {
        using lumi::ui::silentlySavable;
        QTemporaryDir own;
        QTemporaryDir bundled;
        REQUIRE(own.isValid());
        REQUIRE(bundled.isValid());
        const auto place = [](const QString& filePath) {
            QFile f(filePath);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write("{}");
            return filePath;
        };
        const QStringList protectedFolders{bundled.path()};
        const QString flat = place(own.filePath(QStringLiteral("a.lvfx")));
        const QString stack = place(own.filePath(QStringLiteral("b.lvfx2")));
        const QString avs = place(own.filePath(QStringLiteral("c.avs")));
        const QString milk = place(own.filePath(QStringLiteral("d.milk")));
        const QString example = place(bundled.filePath(QStringLiteral("demo.lvfx")));
        QDir(bundled.path()).mkpath(QStringLiteral("unter/ordner"));
        const QString low = place(bundled.filePath(QStringLiteral("unter/ordner/x.lvfx")));

        CHECK(silentlySavable(flat, false, protectedFolders));
        CHECK(silentlySavable(stack, true, protectedFolders));
        // new chain: no current preset
        CHECK_FALSE(silentlySavable(QString(), false, protectedFolders));
        // imported: not a chain of the user's own
        CHECK_FALSE(silentlySavable(avs, false, protectedFolders));
        CHECK_FALSE(silentlySavable(milk, false, protectedFolders));
        // the extension would have to change (host group added / removed)
        CHECK_FALSE(silentlySavable(flat, true, protectedFolders));
        CHECK_FALSE(silentlySavable(stack, false, protectedFolders));
        // bundled: never silently, not in subfolders or with different spelling either
        CHECK_FALSE(silentlySavable(example, false, protectedFolders));
        CHECK_FALSE(silentlySavable(low, false, protectedFolders));
        CHECK_FALSE(silentlySavable(example.toUpper(), false, protectedFolders));
        // a folder with the same beginning of the name is NOT protected
        CHECK(silentlySavable(flat, false, {own.path().chopped(1)}));
        // the file no longer exists: better ask
        CHECK_FALSE(silentlySavable(own.filePath(QStringLiteral("weg.lvfx")), false, protectedFolders));

        CHECK(lumi::ui::chainExtension(true) == QStringLiteral(".lvfx2"));
        CHECK(lumi::ui::chainExtension(false) == QStringLiteral(".lvfx"));
        // the program folder always counts as bundled
        CHECK(lumi::ui::bundledFolders().contains(QCoreApplication::applicationDirPath()));
    }

    TEST_CASE("Karaoke layer: default and loaded preset are unchanged and an edit is changed")
    {
        MultiEffectVisualizer::setKaraokeStore(QString());
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString file = tmp.filePath(QStringLiteral("abend.lvkar"));
        MultiEffectVisualizer vis;
        CHECK_FALSE(vis.karaokeChanged());
        std::get<LyricsParams>(vis.karaokeChain().children[0].params).yShift = -40;
        (void)vis.recompileKaraoke();
        CHECK(vis.karaokeChanged());
        // the automatic writing of the store is NOT saving
        REQUIRE(vis.saveKaraokeFile(file));
        CHECK(vis.karaokeChanged());
        vis.rememberKaraokeRevision();  // saved under a name
        CHECK_FALSE(vis.karaokeChanged());

        vis.setKaraokeDefaults();
        CHECK_FALSE(vis.karaokeChanged());
        REQUIRE(vis.loadKaraokeFile(file));
        CHECK_FALSE(vis.karaokeChanged());
        CHECK(std::get<LyricsParams>(vis.karaokeChain().children[0].params).yShift == -40);
        // the chain stays untouched by all of this
        CHECK_FALSE(vis.chainChanged());
    }
}
