/**
 ****************************************************************************************
 * @file   test_ScriptVariablesGl.cpp
 * @brief  The variable reference promises only what the runtime really binds
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * @details
 * Until S78 the script variables of a node were listed in three places, and eight
 * nodes promised names that were never bound (Brightness `distance`,
 * Kleinian `p`/`q`, Custom BPM `skipfirst` …). Since S79
 * `ScriptVariables.hpp` is the source of the reference in the panel; this test
 * ties it to the runtime.
 *
 * Method: every alternative of the `EffectParams` variant that has a table
 * gets a script in EVERY code slot (otherwise the opt-in parameter script does
 * not run at all), runs two frames, and the probe of the
 * LuaScriptEngine collects every name that the runtime sets or reads.
 * Every checkable table name must be among them.
 *
 * Limit: the probe sees THAT a name is bound, not that the value read back
 * arrives in the render path — that remains a matter for the sichttests.
 ****************************************************************************************
 */

#include <doctest.h>

#include "scripting/LuaScriptEngine.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"
#include "visualizers/multieffect/ScriptVariables.hpp"

#include <QGuiApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QImage>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>

#include <cstring>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace lumi::multieffect;
using lumi::scripting::LuaScriptEngine;

namespace {

constexpr int kSize = 64;
constexpr const char* kProbeCode = "zz_probe=1;";
/// Init additionally sets `n`: Texer II draws only as many sprites as the
/// script requests (default 0, as in AVS) — without `n` the point slot would never run.
constexpr const char* kProbeInit = "zz_probe=1; n=4;";

template <std::size_t... I>
std::vector<EffectParams> allAlternatives(std::index_sequence<I...> /*unused*/)
{
    return {EffectParams{std::in_place_index<I>}...};
}

/// Fill every code slot of the node so that every script path runs.
void fillCodeSlots(EffectParams& params)
{
    std::visit(
        [](auto& p) {
            if constexpr (requires { p.initCode; }) p.initCode = kProbeInit;
            if constexpr (requires { p.frameCode; }) p.frameCode = kProbeCode;
            if constexpr (requires { p.beatCode; }) p.beatCode = kProbeCode;
            if constexpr (requires { p.pointCode; }) p.pointCode = kProbeCode;
            if constexpr (requires { p.pixelCode; }) p.pixelCode = kProbeCode;
            if constexpr (requires { p.levelCode; }) p.levelCode = kProbeCode;
            if constexpr (requires { p.useCode; }) p.useCode = true;
        },
        params);
}

std::set<std::string> touchedNames(const EffectParams& params)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode leaf;
    leaf.params = params;
    root.children.push_back(std::move(leaf));

    std::set<std::string> names;
    MultiEffectVisualizer vis;
    vis.setChain(std::move(root));
    vis.initialize();
    vis.resize(QSize(kSize, kSize));
    QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
    LuaScriptEngine::setNameProbe(&names);
    vis.render(1.0f / 60.0f);
    vis.render(1.0f / 60.0f);
    LuaScriptEngine::setNameProbe(nullptr);
    return names;
}

/// Table names that the runtime never touches.
std::vector<std::string> missingNames(const ScriptVarTable& table,
                                      const std::set<std::string>& touched)
{
    std::vector<std::string> missing;
    auto check = [&](const std::vector<ScriptVar>& rows) {
        for (const ScriptVar& v : rows)
        {
            if (!v.probe || std::strcmp(v.dir, "own") == 0) continue;
            for (const std::string& n : splitScriptVarNames(v.names))
                if (touched.count(n) == 0) missing.push_back(n);
        }
    };
    check(table.vars);
    check(scriptVarBaseRows(table.base));
    return missing;
}

}  // namespace

TEST_CASE("ScriptVariables: splitScriptVarNames splits at ' / '")
{
    const auto v = splitScriptVarNames("red / green / blue");
    REQUIRE(v.size() == 3);
    CHECK(v[0] == "red");
    CHECK(v[2] == "blue");
    CHECK(splitScriptVarNames("wave_a/r/g/b").size() == 1);  // no space = one name
}

TEST_CASE("ScriptVariables: every table variable is bound by the runtime")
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
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    QOffscreenSurface surface;
    surface.setFormat(ctx.format());
    surface.create();
    REQUIRE(surface.isValid());
    REQUIRE(ctx.makeCurrent(&surface));

    int checked = 0;
    for (EffectParams params :
         allAlternatives(std::make_index_sequence<std::variant_size_v<EffectParams>>{}))
    {
        const ScriptVarTable* table = scriptVariables(params);
        if (table == nullptr) continue;
        // Documentation-only tables (Movement, MilkDrop) have nothing checkable.
        if (missingNames(*table, {}).empty()) continue;
        fillCodeSlots(params);
        const std::vector<std::string> missing = missingNames(*table, touchedNames(params));
        std::ostringstream list;
        for (const std::string& n : missing) list << ' ' << n;
        CHECK_MESSAGE(missing.empty(), std::string(effectTypeName(params))
                                           << ": in the table but never bound:"
                                           << list.str());
        ++checked;
    }
    // Protection against a test that silently checks nothing.
    CHECK(checked > 60);
}

TEST_CASE("Song slot (S82): runs on EVERY node with a frame slot exactly once per song change")
{
    // The song slot is a field on the node, not per type — and about 25
    // script places in the renderer have to set and execute it individually.
    // This test pins each of them: if one is missing, its type shows up here.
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
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    QOffscreenSurface surface;
    surface.setFormat(ctx.format());
    surface.create();
    REQUIRE(surface.isValid());
    REQUIRE(ctx.makeCurrent(&surface));

    int checked = 0;
    for (EffectParams params :
         allAlternatives(std::make_index_sequence<std::variant_size_v<EffectParams>>{}))
    {
        if (!hasSongSlot(params)) continue;
        fillCodeSlots(params);

        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        leaf.params = params;
        leaf.songCode = "zz_song=1;";
        root.children.push_back(std::move(leaf));

        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.initialize();
        vis.resize(QSize(kSize, kSize));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
        vis.render(1.0f / 60.0f);  // no song change: song slot rests
        const std::uint64_t previous = LuaScriptEngine::songRunCount();
        MultiEffectVisualizer::notifySongChanged();
        vis.render(1.0f / 60.0f);  // exactly once here
        vis.render(1.0f / 60.0f);  // and not again
        const std::uint64_t runs = LuaScriptEngine::songRunCount() - previous;
        CHECK_MESSAGE(runs == 1, std::string(effectTypeName(params))
                                       << ": song slot ran " << runs << "x instead of once");
        ++checked;
    }
    CHECK(checked > 70);  // protection against a test that silently checks nothing
}

TEST_CASE("ScriptVariables: ISF controls can be set by script under their key")
{
    // Block E (S79). The probe above cannot check the controls — their names
    // exist only in the preset. Hence the effect here: the shader outputs its
    // controls as a color, the script sets them, the image must follow.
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
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    QOffscreenSurface surface;
    surface.setFormat(ctx.format());
    surface.create();
    REQUIRE(surface.isValid());
    REQUIRE(ctx.makeCurrent(&surface));

    IsfFilterParams isf;
    isf.fragCode = "void main() { gl_FragColor = vec4(gain, pos.x, pos.y, 1.0); }";
    ParamValue gain;
    gain.key = "gain";
    gain.type = ParamType::Number;
    gain.number = 0.0;
    ParamValue pos;
    pos.key = "pos";
    pos.type = ParamType::Point2D;
    isf.parameter.values = {gain, pos};

    auto renderCenter = [](IsfFilterParams p) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        leaf.params = std::move(p);
        root.children.push_back(std::move(leaf));
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.initialize();
        vis.resize(QSize(kSize, kSize));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
        vis.render(1.0f / 60.0f);
        const QImage img = vis.debugGrabRootSurface();
        REQUIRE_FALSE(img.isNull());
        return img.pixelColor(kSize / 2, kSize / 2);
    };

    // Without a script: all controls 0 -> black.
    const QColor without = renderCenter(isf);
    CHECK(without.redF() < 0.05);
    CHECK(without.greenF() < 0.05);

    // With a script: gain and the x component of the point to 1.
    isf.frameCode = "gain = 1; pos_x = 1; pos_y = 0;";
    const QColor with = renderCenter(isf);
    CHECK(with.redF() > 0.95);
    CHECK(with.greenF() > 0.95);
    CHECK(with.blueF() < 0.05);

    // S85: an ISF control named like a field of the node (`gridx`)
    // moves to `in_gridx` — otherwise the script would bind field and control
    // under one name (until S85 only `blend`/`mixamount` counted).
    IsfFilterParams collision;
    collision.fragCode = "void main() { gl_FragColor = vec4(gridx, 0.0, 0.0, 1.0); }";
    ParamValue gridx;
    gridx.key = "gridx";
    gridx.type = ParamType::Number;
    gridx.number = 0.0;
    collision.parameter.values = {gridx};
    collision.frameCode = "in_gridx = 1;";
    CHECK(renderCenter(collision).redF() > 0.95);

    // Block E, decision 1a: own uniforms in Shadertoy and Pixel Filter —
    // what the code declares with `uniform` the script sets under that name.
    const auto renderNode = [](EffectParams params) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        leaf.params = std::move(params);
        root.children.push_back(std::move(leaf));
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.initialize();
        vis.resize(QSize(kSize, kSize));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
        vis.render(1.0f / 60.0f);
        const QImage img = vis.debugGrabRootSurface();
        REQUIRE_FALSE(img.isNull());
        return img.pixelColor(kSize / 2, kSize / 2);
    };

    ShadertoyParams st;
    st.code =
        "uniform float wobble;\n"
        "uniform vec2 tint;\n"
        "void mainImage(out vec4 c, in vec2 p) { c = vec4(wobble, tint.x, tint.y, 1.0); }\n";
    CHECK(renderNode(st).redF() < 0.05);  // without a script: 0
    st.frameCode = "wobble = 1; tint_x = 1;";
    const QColor stWith = renderNode(st);
    CHECK(stWith.redF() > 0.95);
    CHECK(stWith.greenF() > 0.95);
    CHECK(stWith.blueF() < 0.05);

    PixelFilterParams pf;
    pf.code =
        "uniform float hell;\n"
        "vec4 farbe(vec2 uv, vec4 src) { return vec4(hell, hell, hell, 1.0); }\n";
    CHECK(renderNode(pf).redF() < 0.05);
    pf.frameCode = "hell = 1;";
    CHECK(renderNode(pf).redF() > 0.95);

    // S85: own uniform with a field name (`blend`) -> `in_blend`; the names
    // now come from the field table instead of the old hand-written list.
    ShadertoyParams stCollision;
    stCollision.code =
        "uniform float blend;\n"
        "void mainImage(out vec4 c, in vec2 p) { c = vec4(blend, 0.0, 0.0, 1.0); }\n";
    stCollision.frameCode = "in_blend = 1;";
    CHECK(renderNode(stCollision).redF() > 0.95);
}

TEST_CASE("Script active (S83): off = no slot runs and neither does the song slot")
{
    // The switch acts centrally in renderNode (copy of the params with empty
    // EEL slots). This test pins that this works for EVERY type with a
    // switch — a script place that reads past the params argument would show up here.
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
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    QOffscreenSurface surface;
    surface.setFormat(ctx.format());
    surface.create();
    REQUIRE(surface.isValid());
    REQUIRE(ctx.makeCurrent(&surface));

    // Run the node for two frames including a song change: how often did slots run,
    // how often the song slot? (The name probe is no use here — it sees only
    // names that the RUNTIME binds, never script-internal ones like zz_probe.)
    const auto run = [](const EffectParams& params, bool active) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode leaf;
        leaf.params = params;
        leaf.songCode = "zz_song=1;";
        leaf.scriptsActive = active;
        root.children.push_back(std::move(leaf));

        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.initialize();
        vis.resize(QSize(kSize, kSize));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
        const std::uint64_t slotsBefore = LuaScriptEngine::slotRunCount();
        const std::uint64_t songsBefore = LuaScriptEngine::songRunCount();
        vis.render(1.0f / 60.0f);
        MultiEffectVisualizer::notifySongChanged();
        vis.render(1.0f / 60.0f);
        return std::pair{LuaScriptEngine::slotRunCount() - slotsBefore,
                         LuaScriptEngine::songRunCount() - songsBefore};
    };

    int checked = 0;
    int crossCheck = 0;  // switch on: the script really runs
    for (EffectParams params :
         allAlternatives(std::make_index_sequence<std::variant_size_v<EffectParams>>{}))
    {
        if (!hasScriptSwitch(params)) continue;
        fillCodeSlots(params);
        if (auto* m = std::get_if<MovementParams>(&params)) m->code = kProbeCode;

        // Not `slots`: that is a macro in Qt.
        const auto [slotRuns, songRuns] = run(params, false);
        CHECK_MESSAGE(slotRuns == 0,
                      std::string(effectTypeName(params)) << ": " << slotRuns
                                                          << " slot runs despite the switch being off");
        CHECK_MESSAGE(songRuns == 0,
                      std::string(effectTypeName(params)) << ": song slot ran despite the switch being off");
        const auto [slotsOn, songsOn] = run(params, true);
        if (slotsOn > 0 && songsOn == 1) ++crossCheck;
        ++checked;
    }
    CHECK(checked > 70);  // protection against a test that silently checks nothing
    MESSAGE("Script active: " << checked << " types, cross-check (on) ran for " << crossCheck);
    CHECK(crossCheck > 60);
}

TEST_CASE("Script active (S83): only 'off' is in the file and never in a preset")
{
    ChainNode n;
    n.params = SuperScopeParams{};
    CHECK_FALSE(nodeToJson(n).contains(QStringLiteral("scriptsActive")));
    n.scriptsActive = false;
    const QJsonObject o = nodeToJson(n);
    REQUIRE(o.contains(QStringLiteral("scriptsActive")));
    CHECK_FALSE(nodeFromJson(o, nullptr).scriptsActive);
    CHECK(nodeFromJson(nodeToJson(ChainNode{}), nullptr).scriptsActive);  // on by default
    CHECK(lumi::multieffect::nodepresets::nodeFrameKeys().contains(QStringLiteral("scriptsActive")));
    CHECK_FALSE(lumi::multieffect::nodepresets::fieldNames(n.params).contains(
        QStringLiteral("scriptsActive")));
    // Effect List and Milkdrop do not carry the switch (mechanism of their own).
    CHECK_FALSE(hasScriptSwitch(ListParams{}));
    CHECK_FALSE(hasScriptSwitch(MilkdropNodeParams{}));
    CHECK(hasScriptSwitch(MovementParams{}));
}
