/**
 ****************************************************************************************
 * @file   test_FieldControlGl.cpp
 * @brief  Block F, stage F2: every table field takes effect via the parameter script
 *
 * @details
 * `test_ScriptVariablesGl` proves THAT a name is bound. This test
 * proves the EFFECT: a frame script sets every live field of a node
 * to a counter value — and the frame copy that the renderer gets as `params`
 * carries exactly this value (type handling included). Plus the
 * structure rule E3: a structure field does not follow the frame slot (cross-check:
 * a live field with the same script does).
 *
 * The copy is observed via `MultiEffectVisualizer::setParamObserver`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/FieldBindings.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"
#include "visualizers/multieffect/TrailPresetStore.hpp"

#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <QTemporaryDir>

#include <cmath>
#include <filesystem>
#include <functional>
#include <iomanip>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

using namespace lumi::multieffect;
namespace ft = lumi::multieffect::fieldtable;

namespace
{

constexpr int kSize = 64;

EffectParams alternative(std::size_t i)
{
    EffectParams out;
    [&]<std::size_t... I>(std::index_sequence<I...>) {
        ((I == i ? (out.emplace<I>(), true) : false) || ...);
    }(std::make_index_sequence<std::variant_size_v<EffectParams>>{});
    return out;
}

/// Valid value different from the default (as in test_FieldBindings); NaN = none.
double counterValue(const ft::Field& f, double defaultValue)
{
    switch (f.kind)
    {
    case ft::Kind::Switch:
        return defaultValue >= 0.5 ? 0.0 : 1.0;
    case ft::Kind::Enumeration:
        if (f.hi <= f.lo) return std::nan("");
        return defaultValue == f.lo ? f.hi : f.lo;
    case ft::Kind::Integer:
    case ft::Kind::Decimal:
    {
        double v = std::isnan(f.lo) ? defaultValue + 1.0 : f.lo + (f.hi - f.lo) * 0.37;
        if (f.kind == ft::Kind::Integer) v = std::round(v);
        if (v == defaultValue) v = std::isnan(f.hi) ? defaultValue + 2.0 : (v == f.hi ? f.lo : f.hi);
        return v;
    }
    case ft::Kind::Color:
        return static_cast<double>(0x336699);  // r=0.2, g=0.4, b=0.6
    }
    return std::nan("");
}

/// Script into the frame slot (init as a fallback), depending on what the type has.
bool setScript(EffectParams& p, const std::string& code)
{
    return std::visit(
        [&](auto& x) {
            if constexpr (requires { x.frameCode; })
            {
                x.frameCode = code;
                return true;
            }
            else if constexpr (requires { x.initCode; })
            {
                x.initCode = code;
                return true;
            }
            return false;
        },
        p);
}

/// Render two frames; returns the last controlled frame copy of the leaf.
std::optional<EffectParams> run(const EffectParams& leafParams, std::size_t index)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode leaf;
    leaf.params = leafParams;
    root.children.push_back(std::move(leaf));

    std::optional<EffectParams> seen;
    MultiEffectVisualizer::setParamObserver(
        [&](const ChainNode&, const EffectParams& copy) {
            if (copy.index() == index) seen = copy;
        });
    MultiEffectVisualizer vis;
    vis.setChain(std::move(root));
    vis.initialize();
    vis.resize(QSize(kSize, kSize));
    QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
    vis.render(1.0f / 60.0f);
    vis.render(1.0f / 60.0f);
    MultiEffectVisualizer::setParamObserver({});
    return seen;
}

struct GlEnvironment
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QGuiApplication app{argc, argv};
    QOpenGLContext ctx;
    QOffscreenSurface surface;
    bool ok = false;

    GlEnvironment()
    {
        QSurfaceFormat fmt;
        fmt.setVersion(3, 3);
        fmt.setProfile(QSurfaceFormat::CoreProfile);
        ctx.setFormat(fmt);
        if (!ctx.create()) return;
        surface.setFormat(ctx.format());
        surface.create();
        ok = surface.isValid() && ctx.makeCurrent(&surface);
    }
};

std::string number(double v)
{
    std::ostringstream s;
    s << std::setprecision(10) << v;
    return s.str();
}

}  // namespace

namespace
{
/// Set every live field of the types that `accepts` accepts via the frame script and
/// find it again in the frame copy. Returns (types, fields).
std::pair<int, int> checkLiveFields(const std::function<bool(const ft::Type&)>& accepts)
{
    int types = 0;
    int fields = 0;
    for (std::size_t i = 0; i < std::variant_size_v<EffectParams>; ++i)
    {
        const ft::Type* type = ft::type(i);
        if (type == nullptr || !accepts(*type)) continue;
        EffectParams p = alternative(i);
        std::string code;
        std::vector<std::pair<const ft::Field*, double>> target;
        for (const ft::Field& f : type->fields)
        {
            if (f.fieldClass != ft::FieldClass::Live) continue;
            // F2b: the renderer's own names (point output, fixed input) are
            // deliberately not controllable via the frame script
            if (ft::rendererOwned(type->typeKey, f.name)) continue;
            const double v = counterValue(f, f.read(p));
            if (std::isnan(v)) continue;
            const std::string n(f.name);
            if (f.kind == ft::Kind::Color)
                code += n + "_r=0.2; " + n + "_g=0.4; " + n + "_b=0.6; ";
            else
                code += n + "=" + number(v) + "; ";
            target.emplace_back(&f, v);
        }
        if (target.empty() || !setScript(p, code)) continue;
        // Effect List (S86): its code only runs with "Use list code"
        if (auto* lp = std::get_if<ListParams>(&p)) lp->useCode = true;
        CAPTURE(std::string(type->typeKey));
        const auto copy = run(p, i);
        REQUIRE_MESSAGE(copy.has_value(), "no controlled frame copy seen");
        for (const auto& [f, v] : target)
        {
            CHECK_MESSAGE(f->read(*copy) == doctest::Approx(v),
                          std::string(type->typeKey) << "." << std::string(f->field)
                                                   << " expected " << v << " actual "
                                                   << f->read(*copy));
            ++fields;
        }
        ++types;
    }
    return {types, fields};
}
}  // namespace

TEST_CASE("Field control F2: every live field takes effect by frame script in the frame copy")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    const auto [types, fields] = checkLiveFields(
        [](const ft::Type& t) { return t.carrier == ft::Carrier::ParamScript; });
    CHECK(types > 45);   // Protection against a test that silently checks nothing
    CHECK(fields > 200);
}

TEST_CASE("Field control F2b: modules with their own script host set every live field too")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    const auto [types, fields] = checkLiveFields(
        [](const ft::Type& t) { return t.carrier == ft::Carrier::OwnHost; });
    // all modules with a script host of their own (S86: + SuperScope, Effect List,
    // Dynamic Movement, Host Switcher; S121: + Shape, XY Scope)
    CHECK(types == 25);
    CHECK(fields > 120);
}

namespace
{
/// F4: let a node (with modulations) run for two frames; returns the
/// last frame copy seen.
std::optional<EffectParams> runNode(ChainNode leaf)
{
    const std::size_t index = leaf.params.index();
    ChainNode root;
    root.params = ListParams{};
    root.children.push_back(std::move(leaf));
    std::optional<EffectParams> seen;
    MultiEffectVisualizer::setParamObserver(
        [&](const ChainNode&, const EffectParams& copy) {
            if (copy.index() == index) seen = copy;
        });
    MultiEffectVisualizer vis;
    vis.setChain(std::move(root));
    vis.initialize();
    vis.resize(QSize(kSize, kSize));
    QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
    vis.render(1.0f / 60.0f);
    vis.render(1.0f / 60.0f);
    MultiEffectVisualizer::setParamObserver({});
    return seen;
}

FieldModulation mod(const char* field, ModSource q, double depth, double rate = 0.0)
{
    FieldModulation m;
    m.field = field;
    m.source = q;
    m.depth = depth;
    m.rateHz = rate;
    return m;
}
}  // namespace

TEST_CASE("Modulation F4: depth; span; clamping; integer; fields that cannot be modulated")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // Square LFO with rate 0 is fixed at +1: value = control + depth * span
    ChainNode leaf;
    leaf.params = BloomParams{};  // intensity 1 (0..8), radius 8 (1..32), threshold 0 (0..1)
    leaf.mods = {mod("intensity", ModSource::LfoSquare, 0.1),
                 mod("radius", ModSource::LfoSquare, -0.1),
                 mod("threshold", ModSource::LfoSquare, 2.0),
                 mod("vignetteStrength", ModSource::LfoSquare, 0.0),
                 mod("post", ModSource::LfoSquare, 1.0)};
    const BloomParams defaultValue{};
    const auto k = runNode(leaf);
    REQUIRE(k.has_value());
    const auto& b = std::get<BloomParams>(*k);
    CHECK(b.intensity == doctest::Approx(1.0 + 0.1 * 8.0));  // Span = range 0..8
    CHECK(b.radius == 4);                                     // 8 - 3.1 = 4.9 -> truncated (E6)
    CHECK(b.threshold == doctest::Approx(1.0));               // clamped to hi
    CHECK(b.vignetteStrength == doctest::Approx(defaultValue.vignetteStrength));  // Depth 0
    CHECK(b.post == defaultValue.post);                            // Switch: cannot be modulated

    // Cross-check: node switch off or check box off -> control value. A
    // script without effect provides the frame copy that we see.
    ChainNode out = leaf;
    std::get<BloomParams>(out.params).frameCode = "zz = 0;";
    out.modsActive = false;
    const auto kOff = runNode(out);
    REQUIRE(kOff.has_value());
    CHECK(std::get<BloomParams>(*kOff).intensity == doctest::Approx(defaultValue.intensity));
    ChainNode checkBox = leaf;
    std::get<BloomParams>(checkBox.params).frameCode = "zz = 0;";
    for (FieldModulation& m : checkBox.mods) m.active = false;
    const auto kCheckBox = runNode(checkBox);
    REQUIRE(kCheckBox.has_value());
    CHECK(std::get<BloomParams>(*kCheckBox).radius == defaultValue.radius);
}

TEST_CASE("Modulation F4: order E5 — the script sees the value and may overwrite it")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    ChainNode leaf;
    BloomParams b;
    b.frameCode = "intensity = 0.5; vignettestrength = threshold;";
    leaf.params = b;
    leaf.mods = {mod("intensity", ModSource::LfoSquare, 0.1),
                 mod("threshold", ModSource::LfoSquare, 0.25)};
    const auto k = runNode(leaf);
    REQUIRE(k.has_value());
    const auto& e = std::get<BloomParams>(*k);
    CHECK(e.intensity == doctest::Approx(0.5));          // Script overrides
    CHECK(e.threshold == doctest::Approx(0.25));         // Modulation without script intervention
    CHECK(e.vignetteStrength == doctest::Approx(0.25));  // Script saw the modulated value
}

TEST_CASE("Modulation F4: LFOs run on the sim clock and random is the same per preset")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // Sawtooth 15 Hz, two frames at 1/60 s: phase 0.5 -> value 0 -> control value.
    // Sine 15 Hz: phase 0.5 -> sin(pi) = 0 likewise; triangle: 3 - 4*0.5 = 1.
    ChainNode leaf;
    leaf.params = BloomParams{};
    leaf.mods = {mod("intensity", ModSource::LfoSawtooth, 0.1, 15.0),
                 mod("threshold", ModSource::LfoTriangle, 0.5, 15.0),
                 mod("vignetteStrength", ModSource::LfoRandom, 0.4, 1.0)};
    const auto a = runNode(leaf);
    const auto b = runNode(leaf);
    REQUIRE(a.has_value());
    REQUIRE(b.has_value());
    const auto& ea = std::get<BloomParams>(*a);
    CHECK(ea.intensity == doctest::Approx(1.0).epsilon(1e-5));
    CHECK(ea.threshold == doctest::Approx(0.5).epsilon(1e-5));
    // Random: deterministic (same seed per node and field) and moving
    CHECK(std::get<BloomParams>(*b).vignetteStrength == ea.vignetteStrength);
    CHECK(ea.vignetteStrength != doctest::Approx(BloomParams{}.vignetteStrength));
}

TEST_CASE("Modulation F4c: SuperScope and Effect List without script carrier; other types closed")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // Square LFO with rate 0 is fixed at +1: value = control + depth * span
    ChainNode scope;
    scope.params = SuperScopeParams{};  // pointCount 256 (1..4096), lineWidth 2 (1..20),
                                        // dotSize 4 (1..50), colorCycleFrames 60 (1..600)
    scope.mods = {mod("pointCount", ModSource::LfoSquare, 0.1),
                  mod("lineWidth", ModSource::LfoSquare, 0.5),
                  mod("dotSize", ModSource::LfoSquare, -1.0),
                  mod("colorCycleFrames", ModSource::LfoSquare, 0.0),
                  mod("renderMode", ModSource::LfoSquare, 1.0)};
    const SuperScopeParams sv{};
    const auto ks = runNode(scope);
    REQUIRE(ks.has_value());
    const auto& s = std::get<SuperScopeParams>(*ks);
    CHECK(s.pointCount == 665);                           // 256 + 409.5 -> truncated (E6)
    CHECK(s.lineWidth == doctest::Approx(2.0 + 0.5 * 19.0));
    CHECK(s.dotSize == doctest::Approx(1.0));             // clamped to lo
    CHECK(s.colorCycleFrames == sv.colorCycleFrames);     // Depth 0
    CHECK(s.renderMode == sv.renderMode);                 // Enumeration: cannot be modulated

    // Effect List as a child of the root: the root itself carries no modulation
    ChainNode list;
    list.params = ListParams{};  // in/outAdjustAlpha 128 (0..255), onBeatFrames 1 (1..200)
    list.mods = {mod("inAdjustAlpha", ModSource::LfoSquare, 0.25),
                  mod("outAdjustAlpha", ModSource::LfoSquare, -1.0),
                  mod("bufferOut", ModSource::LfoSquare, 0.5),
                  mod("onBeatFrames", ModSource::LfoSquare, 0.0)};
    const auto kl = runNode(list);
    REQUIRE(kl.has_value());
    const auto& l = std::get<ListParams>(*kl);
    CHECK(l.inAdjustAlpha == 191);   // 128 + 63.75 -> truncated
    CHECK(l.outAdjustAlpha == 0);    // clamped to lo
    CHECK(l.bufferOut == 3);         // 0 + 3.5 -> truncated
    CHECK(l.onBeatFrames == 1);      // Depth 0

    // Cross-check: node switch off -> no copy, the renderer runs on
    // the control values (without a carrier the copy exists only with modulation)
    ChainNode out = scope;
    out.modsActive = false;
    CHECK(!runNode(out).has_value());

    // Teil 2: Text, AVI, Dynamic Movement, Debug Bars
    ChainNode text;
    text.params = TextParams{};
    text.mods = {mod("normSpeed", ModSource::LfoSquare, 0.1),      // 1..600
                 mod("fontHeight", ModSource::LfoSquare, 0.5)};    // Structure: closed
    const TextParams tv{};
    const auto kt = runNode(text);
    REQUIRE(kt.has_value());
    CHECK(std::get<TextParams>(*kt).normSpeed ==
          std::min(600, static_cast<int>(tv.normSpeed + 0.1 * 599.0)));
    CHECK(std::get<TextParams>(*kt).fontHeight == tv.fontHeight);

    ChainNode dm;
    dm.params = DynamicMovementParams{};
    dm.mods = {mod("buffern", ModSource::LfoSquare, 0.5),          // 0..8
               mod("xres", ModSource::LfoSquare, 0.5)};            // Structure: closed
    const DynamicMovementParams dv{};
    const auto kd = runNode(dm);
    REQUIRE(kd.has_value());
    CHECK(std::get<DynamicMovementParams>(*kd).buffern ==
          std::min(8, static_cast<int>(dv.buffern + 4.0)));
    CHECK(std::get<DynamicMovementParams>(*kd).xres == dv.xres);

    ChainNode bars;
    bars.params = DebugBarsParams{};
    bars.mods = {mod("orbitSpeed", ModSource::LfoSquare, 0.1)};    // -10..10
    const auto kb = runNode(bars);
    REQUIRE(kb.has_value());
    CHECK(std::get<DebugBarsParams>(*kb).orbitSpeed ==
          doctest::Approx(std::min(10.0, DebugBarsParams{}.orbitSpeed + 2.0)));

    ChainNode group;
    group.params = HostGroupParams{};  // outAdjustAlpha 128 (0..255)
    group.mods = {mod("outAdjustAlpha", ModSource::LfoSquare, 0.25),
                   mod("crossfadeSeconds", ModSource::LfoSquare, 0.5)};  // 0..60
    const auto kg = runNode(group);
    REQUIRE(kg.has_value());
    CHECK(std::get<HostGroupParams>(*kg).outAdjustAlpha == 191);
    CHECK(std::get<HostGroupParams>(*kg).crossfadeSeconds ==
          doctest::Approx(std::min(60.0, HostGroupParams{}.crossfadeSeconds + 30.0)));

    ChainNode avi;
    avi.params = AviParams{};
    avi.mods = {mod("persist", ModSource::LfoSquare, 0.5)};  // 0..32
    const auto ka = runNode(avi);
    REQUIRE(ka.has_value());
    CHECK(std::get<AviParams>(*ka).persist ==
          std::min(32, static_cast<int>(AviParams{}.persist + 16.0)));

    // Open are exactly these types without a carrier; Host Switcher and Render
    // Scale run before the frame and stay closed, Movement has no numeric field
    std::set<std::string_view> open;
    for (const ft::Type* t : ft::all())
    {
        if (t->carrier != ft::Carrier::None) continue;
        for (const ft::Field& f : t->fields)
            if (ft::canModulate(*t, f)) open.insert(t->typeKey);
    }
    CHECK(open == std::set<std::string_view>{"debugBars"});

    // Host Switcher: runs beforehand in runHostSwitchers with a copy of its own
    ChainNode sw;
    sw.params = HostSwitcherParams{};  // intervalSeconds 0..3600
    sw.mods = {mod("intervalSeconds", ModSource::LfoSquare, 0.01)};
    HostSwitcherParams hv;
    std::get<HostSwitcherParams>(sw.params).frameCode = "zz = 1;";  // Observer runs with a script
    const auto kw = runNode(sw);
    REQUIRE(kw.has_value());
    CHECK(std::get<HostSwitcherParams>(*kw).intervalSeconds ==
          doctest::Approx(hv.intervalSeconds + 36.0));
}

// S86 (finding Patrik): when dragging the window edge the blur trail broke off and
// the text flickered — every size change discarded the image memory of the list.
// Now the image is carried over into the new size (like AVS "reuse image on
// window resize").
TEST_CASE("Size change S86: list and root keep their image (trail stays)")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    clear.params = ClearParams{};
    ChainNode list;
    list.params = ListParams{};
    ChainNode text;
    TextParams tp;
    tp.text = "LumiViz";
    tp.fontHeight = -40;
    text.params = tp;
    ChainNode blur;
    blur.params = BlurParams{};
    ChainNode star;
    star.params = OscStarParams{};
    list.children = {text, blur, star};
    root.children = {clear, list};

    MultiEffectVisualizer vis;
    vis.setChain(std::move(root));
    vis.initialize();
    auto* f = QOpenGLContext::currentContext()->functions();
    const auto measure = [&](int w, int h, int frames) {
        vis.resize(QSize(w, h));
        f->glViewport(0, 0, w, h);
        for (int i = 0; i < frames; ++i) vis.render(1.0f / 60.0f);
        const QImage img = vis.debugGrabRootSurface();
        int maxChroma = 0;
        double luma = 0.0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
            {
                const QRgb p = img.pixel(x, y);
                maxChroma = std::max({maxChroma, std::abs(qRed(p) - qGreen(p)),
                                      std::abs(qGreen(p) - qBlue(p))});
                luma += qGray(p);
            }
        luma /= std::max(1, img.width() * img.height());
        CHECK(maxChroma == 0);  // white chain: no color anywhere
        return luma;
    };
    // Build up the trail, then change the size in small steps: the
    // image stays bright. Before S86 it dropped to around a quarter at every step.
    const double builtUp = measure(320, 240, 30);
    REQUIRE(builtUp > 5.0);
    for (const auto& [w, h] : {std::pair{321, 240}, {322, 241}, {310, 233}, {333, 251}})
    {
        CAPTURE(w);
        CHECK(measure(w, h, 1) > builtUp * 0.8);
    }
}

TEST_CASE("Text S86: tags of the title arrive from the song change through to the image")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace tt = lumi::multieffect::texttags;
    const auto bright = [](const std::string& templateValue) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode text;
        TextParams tp;
        tp.text = templateValue;
        tp.fontHeight = -24;
        text.params = tp;
        root.children = {clear, text};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.initialize();
        vis.resize(QSize(160, 80));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 160, 80);
        vis.render(1.0f / 60.0f);
        vis.render(1.0f / 60.0f);
        const QImage img = vis.debugGrabRootSurface();
        int n = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (qGray(img.pixel(x, y)) > 128) ++n;
        return n;
    };
    // no title: the template yields an empty word — nothing is drawn
    MultiEffectVisualizer::notifySongChanged(tt::SongTags{});
    CHECK(bright("[{artist} - ]{title}") == 0);
    // fixed text draws regardless
    const int fixed = bright("MMMM");
    CHECK(fixed > 20);

    tt::SongTags t;
    t.title = "MMMM";
    MultiEffectVisualizer::notifySongChanged(t);
    // the same glyphs as the fixed text
    CHECK(bright("[{artist} - ]{title}") == fixed);
    // with an artist the line gets longer
    t.artist = "MM";
    MultiEffectVisualizer::notifySongChanged(t);
    CHECK(bright("[{artist} - ]{title}") > fixed);

    MultiEffectVisualizer::notifySongChanged(tt::SongTags{});  // Reset the state
}

TEST_CASE("Lyrics S86: current line at the playback position; preview; unsynced block")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    // Line 1 is narrow ("I"), line 2 wide — the number of bright pixels reveals
    // which line is drawn in the color of the running line (white).
    const auto bright = [](const LyricsParams& lp) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        lyr.params = lp;
        root.children = {clear, lyr};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.initialize();
        vis.resize(QSize(320, 120));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 120);
        vis.render(1.0f / 60.0f);
        vis.render(1.0f / 60.0f);
        const QImage img = vis.debugGrabRootSurface();
        int n = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (qGray(img.pixel(x, y)) > 200) ++n;
        return n;
    };
    LyricsParams lp;
    lp.fontHeight = -24;
    lp.outline = false;
    lp.previewLines = 0;
    lp.colorNext = 0x202020;  // Preview dark: does not count as bright

    MultiEffectVisualizer::notifyPlayState(false);  // Position stands still (no wall clock in the test)
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    CHECK(bright(lp) == 0);  // no lyrics: nothing

    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]I\n[00:20.00]MMMMMMMM\n"));
    MultiEffectVisualizer::notifyPlayPosition(5000);
    CHECK(bright(lp) == 0);  // before the first line
    MultiEffectVisualizer::notifyPlayPosition(12000);
    const int narrow = bright(lp);
    CHECK(narrow > 0);
    MultiEffectVisualizer::notifyPlayPosition(25000);
    const int wide = bright(lp);
    CHECK(wide > narrow * 3);  // the second line is running

    // Offset: +9000 ms makes the second line appear as early as 12 s
    MultiEffectVisualizer::notifyPlayPosition(12000);
    lp.offsetMs = 9000;
    CHECK(bright(lp) == wide);
    lp.offsetMs = 0;
    // S88: the same offset only for the running title — same sense, and
    // it is added to the field of the node
    CHECK(bright(lp) == narrow);  // Cross-check: without an offset the first line
    MultiEffectVisualizer::setLyricsTitleOffset(9000);
    CHECK(bright(lp) == wide);
    lp.offsetMs = -9000;  // Node and title cancel each other out
    CHECK(bright(lp) == narrow);
    lp.offsetMs = 0;
    MultiEffectVisualizer::setLyricsTitleOffset(0);

    // Preview: the next line is there too (dark) — only the running one stays bright
    lp.previewLines = 1;
    CHECK(bright(lp) == doctest::Approx(narrow).epsilon(0.05));
    lp.colorNext = 0xFFFFFF;  // Cross-check: a bright preview is counted too
    CHECK(bright(lp) > narrow * 3);
    lp.previewLines = 0;
    lp.colorNext = 0x202020;

    // Word by word: only the sung words carry the color of the line
    MultiEffectVisualizer::setLyrics(
        ly::readLrc("[00:10.00]MMMM <00:14.00>MMMM\n"));
    MultiEffectVisualizer::notifyPlayPosition(12000);
    const int half = bright(lp);
    MultiEffectVisualizer::notifyPlayPosition(15000);
    const int whole = bright(lp);
    CHECK(half > 0);
    CHECK(whole > half * 1.6);

    // S87 (finding Patrik): the same line twice in a row — toward the end
    // of the first pass it fades to the preview color, with the second
    // time stamp it is fully back. A DIFFERENT following line does not fade.
    MultiEffectVisualizer::setLyrics(
        ly::readLrc("[00:10.00]MMMM\n[00:13.00]MMMM\n[00:16.00]IIII\n"));
    MultiEffectVisualizer::notifyPlayPosition(11000);
    const int full = bright(lp);
    CHECK(full > 0);
    MultiEffectVisualizer::notifyPlayPosition(12990);  // 10 ms before the repeat
    CHECK(bright(lp) == 0);                              // faded out (the preview color is dark)
    MultiEffectVisualizer::notifyPlayPosition(12700);  // in the middle of the fade
    CHECK(bright(lp) < full);
    MultiEffectVisualizer::notifyPlayPosition(13000);  // the repeat sets in
    CHECK(bright(lp) == full);
    MultiEffectVisualizer::notifyPlayPosition(15990);  // a different line follows after it
    CHECK(bright(lp) == full);

    // Unsynchronized: the block stands still — the position does not matter
    MultiEffectVisualizer::setLyrics(ly::readLrc("I\nMMMMMMMM\n"));
    lp.showSyncMark = false;
    MultiEffectVisualizer::notifyPlayPosition(0);
    const int block = bright(lp);
    MultiEffectVisualizer::notifyPlayPosition(999000);
    CHECK(bright(lp) == block);
    CHECK(block == doctest::Approx(narrow).epsilon(0.05));  // first line

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});  // Reset the state
    MultiEffectVisualizer::notifyPlayPosition(0);
}

TEST_CASE("Lyrics Trail S87: the line that has just ended for the hold time at the position of the Lyrics node")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);

    // Bright pixels and their center of gravity in y — the Lyrics node itself is
    // switched off (the eye), the trail only borrows its font and placement.
    struct Image
    {
        int bright = 0;
        double y = 0.0;
    };
    const auto drawAt = [](const LyricsTrailParams& tp, bool lyricsOn, bool trailOn,
                            const std::string& lyricsName = "Lyrics") {
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        LyricsParams lp;
        lp.fontHeight = -24;
        lp.outline = false;
        lp.previewLines = 0;
        lp.colorNext = 0x202020;
        lyr.params = lp;
        lyr.displayName = lyricsName;
        lyr.enabled = lyricsOn;
        ChainNode trail;
        trail.params = tp;
        trail.enabled = trailOn;
        root.children = {clear, lyr, trail};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        vis.render(1.0f / 60.0f);
        vis.render(1.0f / 60.0f);
        const QImage img = vis.debugGrabRootSurface();
        Image b;
        double sum = 0.0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (qGray(img.pixel(x, y)) > 200)
                {
                    ++b.bright;
                    sum += y;
                }
        if (b.bright > 0) b.y = sum / b.bright;
        return b;
    };

    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM\n[00:13.00]IIII\n"));
    LyricsTrailParams tp;  // Defaults: 300 ms, 8 % upward

    // the first line is still running: nothing has ended
    MultiEffectVisualizer::notifyPlayPosition(12000);
    CHECK(drawAt(tp, false, true).bright == 0);
    // 100 ms after the change: the OLD line ("MMMM", wide) is there
    MultiEffectVisualizer::notifyPlayPosition(13100);
    const Image old = drawAt(tp, false, true);
    CHECK(old.bright > 0);
    // … and above the position where the Lyrics node draws
    const Image fresh = drawAt(tp, true, false);  // only Lyrics: the new line "IIII"
    REQUIRE(fresh.bright > 0);
    CHECK(old.bright > fresh.bright * 2);  // "MMMM" is wider than "IIII"
    CHECK(old.y < fresh.y - 10.0);     // 8 % of 240 px = 19 px higher
    // without an offset it is exactly where it was just before
    LyricsTrailParams without = tp;
    without.yShift = 0;
    CHECK(drawAt(without, false, true).y == doctest::Approx(fresh.y).epsilon(0.02));
    // the hold time is over: nothing any more (the effects after it do the vanishing)
    MultiEffectVisualizer::notifyPlayPosition(13500);
    CHECK(drawAt(tp, false, true).bright == 0);
    LyricsTrailParams longLength = tp;
    longLength.holdMs = 1000;
    CHECK(drawAt(longLength, false, true).bright == old.bright);

    // Reference by name: a wrong name finds no Lyrics node
    MultiEffectVisualizer::notifyPlayPosition(13100);
    LyricsTrailParams named = tp;
    named.source = "Karaoke";
    CHECK(drawAt(named, false, true).bright == 0);
    CHECK(drawAt(named, false, true, "Karaoke").bright == old.bright);

    // own color instead of the line color
    LyricsTrailParams dark = tp;
    dark.useOwnColor = true;
    dark.color = 0x303030;
    CHECK(drawAt(dark, false, true).bright == 0);

    // unsynchronized text has no times: the trail draws nothing
    MultiEffectVisualizer::setLyrics(ly::readLrc("MMMM\nIIII\n"));
    CHECK(drawAt(tp, false, true).bright == 0);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90, LB1 (docs/visuals/Lyrics_Block_Konzept.md): finding by test before the
// trail is rebuilt. A pause line (a time without text) between two
// text lines — how often does the trail draw the line before it? Counted are
// the sections of consecutive frames in which the trail draws something.
TEST_CASE("Lyrics Trail S90: pause line — how often the old line is drawn")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);

    const auto sections = [](const char* lrc) {
        MultiEffectVisualizer::setLyrics(ly::readLrc(lrc));
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        LyricsParams lp;
        lp.fontHeight = -24;
        lp.outline = false;
        lp.previewLines = 0;
        lyr.params = lp;
        lyr.enabled = false;  // only the trail draws
        ChainNode trail;
        trail.params = LyricsTrailParams{};  // Hold time 300 ms
        root.children = {clear, lyr, trail};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        int n = 0;
        bool wasFilling = false;
        // 12.5 s to 17 s in steps of 1/60 s
        for (int frame = 0; frame <= 270; ++frame)
        {
            MultiEffectVisualizer::notifyPlayPosition(12500 + frame * 1000 / 60);
            vis.render(1.0f / 60.0f);
            const QImage img = vis.debugGrabRootSurface();
            bool bright = false;
            for (int y = 0; y < img.height() && !bright; ++y)
                for (int x = 0; x < img.width() && !bright; ++x)
                    bright = qGray(img.pixel(x, y)) > 200;
            if (bright && !wasFilling) ++n;
            wasFilling = bright;
        }
        return n;
    };

    // Cross-check: without the pause one change at 13 s and one at 16 s
    CHECK(sections("[00:10.00]MMMM\n[00:13.00]MMMM IIII\n[00:16.00]IIII\n") == 2);
    // with the pause: "MMMM" ends at 13 s — once is correct
    const int withPause = sections("[00:10.00]MMMM\n[00:13.00]\n[00:16.00]IIII\n");
    MESSAGE("Trail sections with pause line: " << withPause);
    CHECK(withPause == 1);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S91 (decision T2 a): the field Line on the Lyrics Trail — once per line that has
// left; `line` is the line that has just left (the one the trail draws).
TEST_CASE("Lyrics Trail S91: field Line runs once per line gone and knows line / linecount")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);

    LyricsTrailParams seen;
    MultiEffectVisualizer::setParamObserver([&](const ChainNode&, const EffectParams& p) {
        if (const auto* tp = std::get_if<LyricsTrailParams>(&p)) seen = *tp;
    });
    const auto chain = [](const LyricsParams& lp, const LyricsTrailParams& tp) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        lyr.params = lp;
        ChainNode trail;
        trail.params = tp;
        root.children = {clear, lyr, trail};
        return root;
    };
    const auto startUp = [](MultiEffectVisualizer& vis, ChainNode root) {
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(10);
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
    };
    LyricsParams lp;
    lp.fontHeight = -24;
    lp.previewLines = 0;

    {
        // synchronized: four lines, the third is a pause (a time without text)
        MultiEffectVisualizer::setLyrics(
            ly::readLrc("[00:10.00]AAAA\n[00:13.00]BBBB\n[00:16.00]\n[00:19.00]CCCC\n"));
        LyricsTrailParams tp;
        tp.initCode = "n = 0;";
        tp.lineCode = "n = n + 1; xshift = line; yshift = -n;";
        tp.frameCode = "holdms = 100 + linecount;";  // linecount is available in Frame too
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp, tp));
        const auto to = [&](int fromMs, int toMs) {
            for (int ms = fromMs; ms <= toMs; ms += 1000 / 60)
            {
                MultiEffectVisualizer::notifyPlayPosition(ms);
                vis.render(1.0f / 60.0f);
            }
        };
        to(9500, 12000);  // the first line is running: none has left yet — Line rests
        CHECK(seen.xShift == 0);
        CHECK(seen.yShift == -8);
        CHECK(seen.holdMs == 104);
        to(12000, 14000);  // line 1 has left
        CHECK(seen.xShift == 1);
        CHECK(seen.yShift == -1);
        to(14000, 17000);  // line 2 has left (the pause begins)
        CHECK(seen.xShift == 2);
        CHECK(seen.yShift == -2);
        to(17000, 20000);  // the pause ends: nothing left — Line does not run again
        CHECK(seen.xShift == 2);
        CHECK(seen.yShift == -2);
    }
    {
        // the two examples from the user manual (S90: no more unchecked
        // examples in the manual)
        LyricsTrailParams tp;
        tp.lineCode = "xshift = rand(21) - 10; yshift = -6 - rand(8); "
                      "blendstrength = if(line % 2, 100, 50);";
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp, tp));
        const auto to = [&](int fromMs, int toMs) {
            for (int ms = fromMs; ms <= toMs; ms += 1000 / 60)
            {
                MultiEffectVisualizer::notifyPlayPosition(ms);
                vis.render(1.0f / 60.0f);
            }
        };
        to(12500, 14000);  // line 1 has left: odd — full strength
        CHECK(seen.blendStrength == 100);
        CHECK(seen.xShift >= -10);
        CHECK(seen.xShift <= 10);
        CHECK(seen.yShift <= -6);
        CHECK(seen.yShift >= -13);
        to(14000, 17000);  // line 2 has left: even — half strength
        CHECK(seen.blendStrength == 50);
    }
    {
        // Cross-check: a script without the field Line (the observer only sees
        // nodes with a script) — the offset stays as it is set on the node
        seen = LyricsTrailParams{};
        LyricsTrailParams tp;
        tp.xShift = 7;
        tp.frameCode = "holdms = 111;";
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp, tp));
        for (int ms = 12500; ms <= 14000; ms += 1000 / 60)
        {
            MultiEffectVisualizer::notifyPlayPosition(ms);
            vis.render(1.0f / 60.0f);
        }
        CHECK(seen.holdMs == 111);
        CHECK(seen.xShift == 7);
    }
    {
        // unsynchronized: the Lyrics node advances via linetrigger; the trail sees
        // which line it has left
        MultiEffectVisualizer::setLyrics(ly::readLrc("AAAA\nBBBB\nCCCC\n"));
        LyricsParams advances = lp;
        advances.frameCode = "linetrigger = b;";  // Beats on frame 0, 10, 20, …
        LyricsTrailParams tp;
        tp.lineCode = "xshift = line;";
        MultiEffectVisualizer vis;
        startUp(vis, chain(advances, tp));
        for (int i = 0; i < 5; ++i) vis.render(1.0f / 60.0f);
        CHECK(seen.xShift == 1);  // one beat: line 1 has left
        for (int i = 0; i < 10; ++i) vis.render(1.0f / 60.0f);
        CHECK(seen.xShift == 2);  // second beat: line 2 has left
    }

    MultiEffectVisualizer::setParamObserver({});
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90, LB1 (line buffer): the trail puts up the image that WAS there — not
// a newly drawn version of the old line. Visible in the word status: the
// second word of the first line has not been sung yet at the line change
// (dark); until S89 the trail drew the whole line bright.
TEST_CASE("Lyrics Trail S90 LB1: the trail adopts the line image with word status and placement")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);

    struct Image
    {
        int bright = 0;     ///< bright pixels in the band
        double y = 0.0;   ///< their center of gravity
    };
    const auto band = [](const QImage& img, int yFrom, int yTo) {
        Image b;
        double sum = 0.0;
        for (int y = yFrom; y < yTo; ++y)
            for (int x = 0; x < img.width(); ++x)
                if (qGray(img.pixel(x, y)) > 200)
                {
                    ++b.bright;
                    sum += y;
                }
        if (b.bright > 0) b.y = sum / b.bright;
        return b;
    };
    // A visualizer runs from `fromMs` in steps of 1/60 s to `toMs` —
    // so the Lyrics node really draws the first line before it ends.
    const auto run = [](const char* lrc, const LyricsTrailParams& tp, bool layer, int fromMs,
                         int toMs, bool trailFirst = false) {
        MultiEffectVisualizer::setLyrics(ly::readLrc(lrc));
        MultiEffectVisualizer::setKaraokeLayer(layer);
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        root.children = {clear};
        if (!layer)
        {
            ChainNode lyr;
            LyricsParams lp;
            lp.fontHeight = -24;
            lp.outline = false;
            lp.previewLines = 0;
            lp.colorNext = 0x202020;  // what is not sung is dark
            lyr.params = lp;
            ChainNode trail;
            trail.params = tp;
            if (trailFirst) root.children.push_back(trail);
            root.children.push_back(lyr);
            if (!trailFirst) root.children.push_back(trail);
        }
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        for (int ms = fromMs; ms <= toMs; ms += 1000 / 60)
        {
            MultiEffectVisualizer::notifyPlayPosition(ms);
            vis.render(1.0f / 60.0f);
        }
        const QImage img = layer ? vis.debugGrabWithKaraoke() : vis.debugGrabRootSurface();
        MultiEffectVisualizer::setKaraokeLayer(false);
        return img;
    };
    // the second word only begins AFTER the end of the line: it stays unsung
    const char* half = "[00:10.00]MMMM <00:14.00>MMMM\n[00:13.00]IIII\n";
    const char* full = "[00:10.00]MMMM MMMM\n[00:13.00]IIII\n";
    LyricsTrailParams tp;
    tp.yShift = -30;  // 72 px above the line: a band of its own
    tp.holdMs = 1000;

    // before the change: the line is at the bottom, there is nothing at the top
    const QImage previous = run(full, tp, false, 12800, 12950);
    const Image row = band(previous, 120, 240);
    REQUIRE(row.bright > 0);
    CHECK(band(previous, 0, 120).bright == 0);

    // after the change, whole line sung: the trail shows it completely, 72 px higher
    const Image whole = band(run(full, tp, false, 12800, 13100), 0, 150);
    REQUIRE(whole.bright > 0);
    CHECK(whole.bright == doctest::Approx(row.bright).epsilon(0.03));
    CHECK(whole.y == doctest::Approx(row.y - 72.0).epsilon(0.02));

    // Word status: only the first word was sung — the trail shows exactly that
    const Image halfB = band(run(half, tp, false, 12800, 13100), 0, 150);
    CHECK(halfB.bright > whole.bright * 0.3);
    CHECK(halfB.bright < whole.bright * 0.7);
    // … even if the trail comes BEFORE the Lyrics node in the chain
    const Image before = band(run(half, tp, false, 12800, 13100, true), 0, 150);
    CHECK(before.bright == halfB.bright);
    // Cross-check: a fresh visualizer has never drawn the line — without
    // a line image the trail draws anew as until S89, the whole line bright
    const Image fresh = band(run(half, tp, false, 13100, 13120), 0, 150);
    CHECK(fresh.bright == doctest::Approx(whole.bright).epsilon(0.03));
    // own color: always drawn anew, in a single color (decision L1 a)
    LyricsTrailParams own = tp;
    own.useOwnColor = true;
    own.color = 0xFFFFFF;
    const Image ownB = band(run(half, own, false, 12800, 13100), 0, 150);
    CHECK(ownB.bright == doctest::Approx(whole.bright).epsilon(0.03));
    // the hold time still applies
    CHECK(band(run(half, tp, false, 12800, 14200), 0, 150).bright == 0);

    // Karaoke layer: there too the trail carries the word status — with a half-sung
    // line less is bright in the image than with a fully sung one
    const QImage layerHalf = run(half, tp, true, 12800, 13060);
    const QImage layerFull = run(full, tp, true, 12800, 13060);
    const int hH = band(layerHalf, 0, 240).bright;
    const int hV = band(layerFull, 0, 240).bright;
    MESSAGE("Layer: bright with half a line " << hH << ", with a whole one " << hV);
    if (const QString snapFile = qEnvironmentVariable("LUMIVIZ_LB1_SNAP"); !snapFile.isEmpty())
    {
        layerHalf.save(snapFile + "/trail_ebene_halb.png");
        layerFull.save(snapFile + "/trail_ebene_voll.png");
        run(half, tp, false, 12800, 13100).save(snapFile + "/trail_kette_halb.png");
        run(full, tp, false, 12800, 13100).save(snapFile + "/trail_kette_voll.png");
    }
    CHECK(hH > 0);
    CHECK(hH < hV * 0.9);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90 (finding Patrik): with a script the karaoke layer briefly shows a different
// version at the line change than afterwards — in the chain it does not. The test runs
// the same script in both across a line change and compares the
// text height frame by frame.
TEST_CASE("Lyrics S90: script on the Lyrics node — chain and karaoke layer run the same")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeStore(QString());
    MultiEffectVisualizer::setLyrics(
        ly::readLrc("[00:10.00]MMMM\n[00:10.50]HHHH\n[00:11.00]MMMM HH\n[00:20.00]ende\n"));

    // Height of the bright area per frame (0 = nothing): the font size
    // Default: the script from Patrik's Karaoke2.lvkar
    const auto sequence = [](bool layer, const char* init = "reffont = fontheight;",
                          const char* frame = "fontheight= reffont;",
                          const char* beat = "fontheight= 2 * reffont;") {
        LyricsParams lp;
        lp.fontHeight = -20;
        lp.outline = false;
        lp.previewLines = 0;
        lp.vAlign = 1;
        lp.yShift = 0;
        lp.initCode = init;
        lp.frameCode = frame;
        lp.beatCode = beat;
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        root.children = {clear};
        if (!layer)
        {
            ChainNode lyr;
            lyr.params = lp;
            root.children.push_back(lyr);
        }
        MultiEffectVisualizer::setKaraokeLayer(layer);
        MultiEffectVisualizer vis;
        if (layer)
        {
            vis.karaokeChain().children[0].params = lp;
            vis.karaokeChain().children[1].enabled = false;  // without the trail: only the line
            (void)vis.recompileKaraoke();
        }
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(12);
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        std::vector<int> pitches;
        for (int frame = 0; frame < 90; ++frame)
        {
            MultiEffectVisualizer::notifyPlayPosition(10000 + frame * 1000 / 60);
            vis.render(1.0f / 60.0f);
            const QImage img = layer ? vis.debugGrabWithKaraoke() : vis.debugGrabRootSurface();
            int top = -1, bottom = -1;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x)
                    if (qGray(img.pixel(x, y)) > 200)
                    {
                        if (top < 0) top = y;
                        bottom = y;
                        break;
                    }
            pitches.push_back(top < 0 ? 0 : bottom - top + 1);
        }
        MultiEffectVisualizer::setKaraokeLayer(false);
        return pitches;
    };
    const auto text = [](const std::vector<int>& v) {
        std::string s;
        for (const int h : v) s += std::to_string(h) + ' ';
        return s;
    };
    const std::vector<int> chain = sequence(false);
    const std::vector<int> layer = sequence(true);
    MESSAGE("Chain: " << text(chain));
    MESSAGE("Layer: " << text(layer));
    CHECK(chain == layer);
    // Decision B2 a / B1 b: size, placement and colors follow the script from
    // EVERY field (the graphics card assembles the line from word masks,
    // nothing is rasterized for it). The script thus does what it says: on
    // every beat (every 12 frames) one frame at double size, otherwise the
    // base size — and nothing changes at the line change (frame 30, 60).
    REQUIRE(chain.size() == 90);
    const int tiny = chain[5];
    const int large = chain[12];
    CHECK(tiny > 8);
    CHECK(large > tiny * 1.7);
    for (std::size_t i = 1; i < chain.size(); ++i)
    {
        CAPTURE(i);
        CHECK(chain[i] == (i % 12 == 0 ? large : tiny));
    }

    // The pulse example from the user manual: large on the beat, then
    // the size decays from frame to frame
    const std::vector<int> pulse =
        sequence(false, "ref = fontheight; p = 0;",
              "p = if(b, 1, p * 0.93); fontheight = ref * (1 + p);", "");
    MESSAGE("Puls: " << text(pulse));
    // S92 (Sichttest E1): 0.85 decayed too fast — with 0.93 the pulse
    // is still visible shortly before the next beat, with 0.85 it is already gone
    const std::vector<int> oldPulse =
        sequence(false, "ref = fontheight; p = 0;",
              "p = if(b, 1, p * 0.85); fontheight = ref * (1 + p);", "");
    CHECK(pulse[18] > oldPulse[18]);
    // Beat frame clearly larger than the frame before. The test beats every
    // 12 frames (300 BPM) — with 0.93 the pulse before has only half decayed,
    // hence 1.2 instead of the 1.5 that applied for 0.85
    CHECK(pulse[12] > pulse[11] * 1.2);
    CHECK(pulse[13] <= pulse[12]);
    CHECK(pulse[16] < pulse[12]);
    CHECK(pulse[23] < pulse[16]);        // keeps decaying
    CHECK(pulse[23] >= tiny);          // never below the base size

    // Cross-check: what the field LINE sets still applies at the line change —
    // even if a frame field overwrites the same variable afterwards
    const auto withLine = [](const char* frameCode) {
        LyricsParams lp;
        lp.fontHeight = -20;
        lp.outline = false;
        lp.previewLines = 0;
        lp.vAlign = 1;
        lp.yShift = 0;
        lp.lineCode = "fontheight = 20 + 20 * (line % 2);";  // line 1: 40, line 2: 20, line 3: 40
        lp.frameCode = frameCode;
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        lyr.params = lp;
        root.children = {clear, lyr};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        std::vector<int> pitches;
        for (const int ms : {10100, 10200, 10600, 10700, 11100, 11200})
        {
            MultiEffectVisualizer::notifyPlayPosition(ms);
            vis.render(1.0f / 60.0f);
            const QImage img = vis.debugGrabRootSurface();
            int top = -1, bottom = -1;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x)
                    if (qGray(img.pixel(x, y)) > 200)
                    {
                        if (top < 0) top = y;
                        bottom = y;
                        break;
                    }
            pitches.push_back(top < 0 ? 0 : bottom - top + 1);
        }
        return pitches;
    };
    const std::vector<int> lineOnly = withLine("");
    MESSAGE("Line alone: " << text(lineOnly));
    REQUIRE(lineOnly.size() == 6);
    CHECK(lineOnly[1] > lineOnly[3] * 1.6);  // line 1 large, line 2 small
    CHECK(lineOnly[5] == lineOnly[1]);       // line 3 large again
    CHECK(lineOnly[0] == lineOnly[1]);       // steady within the line
    // A frame field that overwrites the same variable now wins in
    // every frame (it runs after Line) — the text stays at its 7 px.
    const std::vector<int> withFrame = withLine("fontheight = 7;");
    MESSAGE("Line + Frame: " << text(withFrame));
    REQUIRE(withFrame.size() == 6);
    for (std::size_t i = 0; i < withFrame.size(); ++i)
    {
        CAPTURE(i);
        CHECK(withFrame[i] > 0);
        CHECK(withFrame[i] < lineOnly[3]);
    }

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90, LB1b (decision L4): style the preview lines separately — size,
// weight, placement relative to the running line, plus the line spacing. The
// running line stays where it is.
TEST_CASE("Lyrics S90 LB1b: preview lines — size; weight; placement; line spacing")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM\n[00:13.00]HHHH\n"));
    MultiEffectVisualizer::notifyPlayPosition(12000);

    struct Image
    {
        int bright = 0;
        double x = 0.0;
        double y = 0.0;
    };
    // `previewBright`: the preview line is bright and the running one dark —
    // or the other way round. This way each of the two can be measured alone.
    const auto measureTone = [](LyricsParams lp, bool previewBright) {
        lp.fontHeight = -24;
        lp.outline = false;
        lp.previewLines = 1;
        lp.vAlign = 0;  // top: the running line is the fixed point
        lp.yShift = 10;
        lp.color = previewBright ? 0x202020 : 0xFFFFFF;
        lp.colorNext = previewBright ? 0xFFFFFF : 0x202020;
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        lyr.params = lp;
        root.children = {clear, lyr};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        vis.render(1.0f / 60.0f);
        vis.render(1.0f / 60.0f);
        const QImage img = vis.debugGrabRootSurface();
        Image b;
        double sx = 0.0, sy = 0.0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (qGray(img.pixel(x, y)) > 200)
                {
                    ++b.bright;
                    sx += x;
                    sy += y;
                }
        if (b.bright > 0)
        {
            b.x = sx / b.bright;
            b.y = sy / b.bright;
        }
        return b;
    };

    const LyricsParams defaultValue;
    const Image row = measureTone(defaultValue, false);
    const Image preview = measureTone(defaultValue, true);
    REQUIRE(row.bright > 0);
    REQUIRE(preview.bright > 0);
    const double distance = preview.y - row.y;
    CHECK(distance > 20.0);  // the preview is one line lower

    // Size: half the font size = about a quarter of the area; the running one stays
    LyricsParams tiny;
    tiny.previewScale = 50;
    CHECK(measureTone(tiny, true).bright < preview.bright * 0.4);
    CHECK(measureTone(tiny, true).bright > preview.bright * 0.1);
    CHECK(measureTone(tiny, false).bright == row.bright);
    CHECK(measureTone(tiny, false).y == doctest::Approx(row.y));
    LyricsParams large;
    large.previewScale = 150;
    CHECK(measureTone(large, true).bright > preview.bright * 1.7);

    // Weight: normal instead of bold — thinner, so fewer bright pixels
    LyricsParams thin;
    thin.previewWeight = 400;
    CHECK(measureTone(thin, true).bright < preview.bright * 0.95);
    CHECK(measureTone(thin, false).bright == row.bright);  // the running one stays bold
    LyricsParams bold;
    bold.previewWeight = 700;  // like the line itself: nothing changes
    CHECK(measureTone(bold, true).bright == preview.bright);

    // Placement: 10 % of 320 px to the right, 20 % of 240 px down
    LyricsParams placement;
    placement.previewXShift = 10;
    placement.previewYShift = 20;
    const Image shifted = measureTone(placement, true);
    CHECK(shifted.bright == preview.bright);
    CHECK(shifted.x == doctest::Approx(preview.x + 32.0).epsilon(0.01));
    CHECK(shifted.y == doctest::Approx(preview.y + 48.0).epsilon(0.01));
    CHECK(measureTone(placement, false).x == doctest::Approx(row.x));
    CHECK(measureTone(placement, false).y == doctest::Approx(row.y));

    // Line spacing: twice as wide (230 instead of 115 %)
    LyricsParams farEnd;
    farEnd.lineSpacing = 230;
    CHECK(measureTone(farEnd, true).y - measureTone(farEnd, false).y ==
          doctest::Approx(2.0 * distance).epsilon(0.05));

    // by script: the fields are script variables (Init, because they rasterize anew)
    LyricsParams script;
    script.initCode = "previewscale = 50; previewyshift = 20;";
    const Image s = measureTone(script, true);
    LyricsParams bothParams = tiny;
    bothParams.previewYShift = 20;
    const Image f = measureTone(bothParams, true);
    // (with a script the graphics card assembles the line from masks, without one
    // the CPU rasterizes — the edges differ by fractions of a pixel)
    MESSAGE("Preview 50 %: bright pixels by script (masks) " << s.bright << ", by field (CPU) " << f.bright);
    CHECK(s.bright == doctest::Approx(f.bright).epsilon(0.3));
    CHECK(s.y == doctest::Approx(f.y).epsilon(0.01));

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90, LB2 (decisions L2 b with gliding, L3 a): the running word — own
// color, own size, two ways to sit (Reflow / Overlay), the size
// glides. Measured via three pure colors: sung red, running green,
// not yet blue.
TEST_CASE("Lyrics S90 LB2: the current word — color; size; Reflow/Overlay; flowing")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    const char* withWords = "[00:10.00]MMMM <00:11.00>HHHH <00:12.00>MMMM\n[00:14.00]ende\n";

    struct Part
    {
        int n = 0;
        int x0 = 1 << 20, x1 = -1, y0 = 1 << 20, y1 = -1;
        [[nodiscard]] int height() const { return n > 0 ? y1 - y0 + 1 : 0; }
    };
    struct Image
    {
        Part red, green, blue;
    };
    const auto values = [](const QImage& img) {
        Image b;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
            {
                const QRgb c = img.pixel(x, y);
                Part* t = qRed(c) > 200 && qGreen(c) < 60 && qBlue(c) < 60     ? &b.red
                          : qGreen(c) > 200 && qRed(c) < 60 && qBlue(c) < 60   ? &b.green
                          : qBlue(c) > 200 && qRed(c) < 60 && qGreen(c) < 60   ? &b.blue
                                                                               : nullptr;
                if (t == nullptr) continue;
                ++t->n;
                t->x0 = std::min(t->x0, x);
                t->x1 = std::max(t->x1, x);
                t->y0 = std::min(t->y0, y);
                t->y1 = std::max(t->y1, y);
            }
        return b;
    };
    const auto nodes = [](LyricsParams lp) {
        lp.fontHeight = -24;
        lp.outline = false;
        lp.previewLines = 0;
        lp.vAlign = 1;
        lp.yShift = 0;
        lp.color = 0xFF0000;
        lp.colorWord = 0x00FF00;
        lp.colorNext = 0x0000FF;
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        lyr.params = lp;
        root.children = {clear, lyr};
        return root;
    };
    // a visualizer from `fromMs` to `toMs` in steps of 1/60 s
    const auto run = [&](const LyricsParams& lp, int fromMs, int toMs, QSize size = QSize(480, 240)) {
        MultiEffectVisualizer vis;
        vis.setChain(nodes(lp));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(size);
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, size.width(),
                                                                 size.height());
        for (int ms = fromMs; ms <= toMs; ms += 1000 / 60)
        {
            MultiEffectVisualizer::notifyPlayPosition(ms);
            vis.render(1.0f / 60.0f);
        }
        return vis.debugGrabRootSurface();
    };
    const QString snapFile = qEnvironmentVariable("LUMIVIZ_LB1_SNAP");
    const auto remember = [&](const QImage& img, const char* name) {
        if (!snapFile.isEmpty()) img.save(snapFile + '/' + QLatin1String(name) + ".png");
        return img;
    };

    MultiEffectVisualizer::setLyrics(ly::readLrc(withWords));

    // --- defaults: two states as before, no "right now"
    const Image out = values(run(LyricsParams{}, 11400, 11500));
    CHECK(out.red.n > 0);
    CHECK(out.green.n == 0);
    CHECK(out.blue.n > 0);

    // --- own color: the second word is running (since 11.0 s) — between the other two
    LyricsParams colored;
    colored.useWordColor = true;
    colored.wordFlowMs = 0;
    const Image f = values(remember(run(colored, 11400, 11500), "lb2_farbe"));
    REQUIRE(f.red.n > 0);
    REQUIRE(f.green.n > 0);
    REQUIRE(f.blue.n > 0);
    CHECK(f.red.x1 < f.green.x0);
    CHECK(f.green.x1 < f.blue.x0);
    CHECK(f.green.height() == f.red.height());  // same size
    // before the first word there is no running one … (the line begins with the first word)
    const Image first = values(run(colored, 10400, 10500));
    CHECK(first.red.n == 0);
    CHECK(first.green.n > 0);
    CHECK(first.green.x1 < first.blue.x0);

    // --- size, Reflow: the word is twice as high, the neighbors move aside
    LyricsParams large = colored;
    large.wordScale = 200;
    const Image r = values(remember(run(large, 11400, 11500), "lb2_reflow"));
    REQUIRE(r.green.n > 0);
    CHECK(r.green.height() == doctest::Approx(2.0 * f.green.height()).epsilon(0.12));
    CHECK(r.red.x0 < f.red.x0 - 10);    // moved to the left
    CHECK(r.blue.x1 > f.blue.x1 + 10);  // moved to the right
    CHECK(r.red.height() == f.red.height());  // the neighbors keep their size
    CHECK(r.red.x1 < r.green.x0);       // nothing overlaps
    CHECK(r.green.x1 < r.blue.x0);

    // --- size, Overlay: the line stands still, the word grows around its center
    LyricsParams oversampling = large;
    oversampling.wordLayout = 1;
    const Image o = values(remember(run(oversampling, 11400, 11500), "lb2_overlay"));
    REQUIRE(o.green.n > 0);
    CHECK(o.green.height() == r.green.height());
    CHECK(o.red.x0 == f.red.x0);
    CHECK(o.blue.x1 == f.blue.x1);
    CHECK((o.green.x0 + o.green.x1) / 2 ==
          doctest::Approx((f.green.x0 + f.green.x1) / 2).epsilon(0.01));
    CHECK(o.green.x0 < f.green.x0);  // wider than the room: lies over the neighbors

    // --- gliding: still small right after the word change, at the target later, growing in between
    LyricsParams flowing = large;
    flowing.wordFlowMs = 300;
    const int brief = values(run(flowing, 10900, 11040)).green.height();
    const int center = values(run(flowing, 10900, 11250)).green.height();
    const int target = values(run(flowing, 10900, 13900)).green.height();  // third word since 12.0 s
    MESSAGE("Flowing: height after 40 ms " << brief << ", after 250 ms " << center << ", at the target "
                                          << target << " (hart: " << r.green.height() << ")");
    CHECK(brief < center);
    CHECK(center < target);
    CHECK(brief < r.green.height() * 0.75);
    CHECK(target == r.green.height());
    // the previous word shrinks meanwhile: 40 ms after the change, red is still larger than normal
    CHECK(values(run(flowing, 10900, 11040)).red.height() > f.red.height());

    // --- without word times no running word (decision L3 a)
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM HHHH MMMM\n[00:14.00]ende\n"));
    const Image without = values(run(large, 11400, 11500));
    CHECK(without.green.n == 0);
    CHECK(without.red.n > 0);

    // --- raster time (measurement, no verdict): 1920x1080, the line rasterizes anew in
    // every frame (gliding over 2 s) against a line at rest
    MultiEffectVisualizer::setLyrics(ly::readLrc(withWords));
    const auto time = [&](const LyricsParams& lp, bool contour = true) {
        LyricsParams gr = lp;
        MultiEffectVisualizer vis;
        ChainNode chain = nodes(gr);
        std::get<LyricsParams>(chain.children[1].params).fontHeight = -96;
        std::get<LyricsParams>(chain.children[1].params).outline = contour;
        vis.setChain(std::move(chain));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(QSize(1920, 1080));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 1920, 1080);
        MultiEffectVisualizer::notifyPlayPosition(10990);
        vis.render(1.0f / 60.0f);
        QElapsedTimer clock;
        clock.start();
        for (int i = 0; i < 60; ++i)
        {
            MultiEffectVisualizer::notifyPlayPosition(11000 + i * 1000 / 60);
            vis.render(1.0f / 60.0f);
        }
        QOpenGLContext::currentContext()->functions()->glFinish();
        return static_cast<double>(clock.nsecsElapsed()) / 60.0e6;
    };
    LyricsParams isResting = large;       // hard: after the first frame the line is settled
    LyricsParams glides = large;
    glides.wordFlowMs = 2000;       // glides for the whole measurement
    const double msResting = time(isResting);
    const double msGliding = time(glides);
    MESSAGE("Raster time 1920x1080, font 96 px with outline: at rest " << msResting
            << " ms/frame, gliding (rastered every frame) " << msGliding << " ms/frame; without outline gliding "
            << time(glides, false) << " ms/Frame");
    CHECK(msGliding > 0.0);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90, LB3: the running word in the script — `word`, `wordcount` and the slot
// "Word", which runs once per word change (after Line, before Frame). A
// running word exists only with real word times (decision L3 a).
TEST_CASE("Lyrics S90 LB3: slot Word runs once per word change and knows word/wordcount")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    // line 1: three words with times; line 2: without word times; line 3: two words
    MultiEffectVisualizer::setLyrics(ly::readLrc(
        "[00:10.00]MMMM <00:11.00>HHHH <00:12.00>MMMM\n[00:13.00]eins zwei drei vier\n"
        "[00:16.00]AAAA <00:17.00>BBBB\n"));

    std::map<std::string, LyricsParams> seen;
    MultiEffectVisualizer::setParamObserver([&](const ChainNode& n, const EffectParams& p) {
        if (const auto* lp = std::get_if<LyricsParams>(&p))
            seen[n.displayName.empty() ? std::string("Lyrics") : n.displayName] = *lp;
    });
    const auto chain = [](const LyricsParams& lp, bool scripts = true) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        lyr.params = lp;
        lyr.displayName = "Zeile";
        lyr.scriptsActive = scripts;
        root.children = {clear, lyr};
        return root;
    };
    const auto frames = [](MultiEffectVisualizer& vis, int posMs, int n = 8) {
        MultiEffectVisualizer::notifyPlayPosition(posMs);
        for (int i = 0; i < n; ++i) vis.render(1.0f / 60.0f);
    };
    const auto startUp = [](MultiEffectVisualizer& vis, ChainNode root) {
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);  // no beat: structure fields only come via Word
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
    };

    {
        // c counts the runs of the slot (xshift); yshift carries the word, previewlines wordcount
        LyricsParams lp;
        lp.initCode = "c=0;";
        lp.wordCode = "c=c+1; xshift=c; yshift=-word; previewlines=wordcount;";
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp));
        frames(vis, 10500);  // line 1, first word
        REQUIRE(seen.count("Zeile") == 1);
        CHECK(seen["Zeile"].xShift == 1);  // exactly once, over 8 frames too
        CHECK(seen["Zeile"].yShift == -1);
        CHECK(seen["Zeile"].previewLines == 3);
        frames(vis, 10800);  // the same word: no run
        CHECK(seen["Zeile"].xShift == 1);
        frames(vis, 11500);  // second word
        CHECK(seen["Zeile"].xShift == 2);
        CHECK(seen["Zeile"].yShift == -2);
        frames(vis, 12500);  // third word
        CHECK(seen["Zeile"].xShift == 3);
        CHECK(seen["Zeile"].yShift == -3);
        frames(vis, 14000);  // line 2 has no word times: the slot rests, the values stay
        CHECK(seen["Zeile"].xShift == 3);
        frames(vis, 16500);  // line 3, first word — even though the word number (1) has had its turn before
        CHECK(seen["Zeile"].xShift == 4);
        CHECK(seen["Zeile"].yShift == -1);
        CHECK(seen["Zeile"].previewLines == 2);
        frames(vis, 17500);  // second word of the third line
        CHECK(seen["Zeile"].xShift == 5);
        CHECK(seen["Zeile"].yShift == -2);
    }
    {
        // `word` / `wordcount` in the other fields; without word times word is 0
        // and wordcount counts the words by whitespace (four here)
        LyricsParams lp;
        lp.lineCode = "xshift = wordcount; yshift = -word;";
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp));
        frames(vis, 14000);  // line 2
        CHECK(seen["Zeile"].xShift == 4);
        CHECK(seen["Zeile"].yShift == 0);
        frames(vis, 16500);  // line 3: two words, the first one is running
        CHECK(seen["Zeile"].xShift == 2);
        CHECK(seen["Zeile"].yShift == -1);
    }
    {
        // Line change with word times: Line runs before Word — Word sees what Line has set
        LyricsParams lp;
        lp.lineCode = "xshift = 10;";
        lp.wordCode = "xshift = xshift + word;";
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp));
        frames(vis, 10500);
        CHECK(seen["Zeile"].xShift == 11);  // 10 from Line, +1 from Word
        frames(vis, 11500);
        CHECK(seen["Zeile"].xShift == 13);  // Word alone: +2
    }
    {
        // Fields that rasterize the masks anew (outline width, weight, italic)
        // still follow the script only from Init, Song, Beat, Line and Word:
        // a frame field does not come through at a word change (B1 a). Placement,
        // size and colors, by contrast, follow every field (B2 a).
        LyricsParams lp;
        lp.wordCode = "yshift = -word;";
        lp.frameCode = "outlinesize = 3 + word; xshift = 20 + word;";
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp));
        frames(vis, 10500);
        const int start = seen["Zeile"].outlineSize;  // the first frame is free: 4
        CHECK(start == 4);
        CHECK(seen["Zeile"].xShift == 21);
        frames(vis, 11500);
        CHECK(seen["Zeile"].outlineSize == start);  // not 5
        CHECK(seen["Zeile"].xShift == 22);          // Placement follows the frame field
        CHECK(seen["Zeile"].yShift == -2);          // Word itself takes effect
    }
    {
        // "Script active" off: Word rests too
        seen.clear();
        LyricsParams lp;
        lp.wordCode = "xshift=50;";
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp, false));
        frames(vis, 10500);
        CHECK(seen.count("Zeile") == 0);
    }
    {
        // the field survives saving and loading
        LyricsParams lp;
        lp.wordCode = "xshift=word;";
        QStringList report;
        const ChainNode back = nodeFromJson(nodeToJson(chain(lp)), &report);
        REQUIRE(back.children.size() == 2);
        CHECK(std::get<LyricsParams>(back.children[1].params).wordCode == "xshift=word;");
    }
    // Counting words (model)
    CHECK(ly::wordCount(ly::Row{0, "eins  zwei\tdrei ", ly::Voice::None, {}}) == 3);
    CHECK(ly::wordCount(ly::Row{0, "", ly::Voice::None, {}}) == 0);

    MultiEffectVisualizer::setParamObserver({});
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90 (side finding while rebuilding the text shader): the AVI node draws
// with the same shader as Text and Lyrics. Since S89 the shader carries a
// strength (`uStrength`) — the AVI path did not set it. The test counts what
// follows from that: an AVI image alone, and one after a Lyrics node with
// strength 0, must be as bright as one after a node with strength 100.
TEST_CASE("AVI S90: the image does not depend on the strength of a Text or Lyrics node before it")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    // the test video is in the repo: search upward from the source file
    std::filesystem::path video;
    for (std::filesystem::path p = std::filesystem::path(__FILE__).parent_path(); !p.empty();
         p = p.parent_path())
    {
        const auto candidate = p / "asset" / "calibration" / "fields" / "testvideo.avi";
        if (std::filesystem::exists(candidate))
        {
            video = candidate;
            break;
        }
        if (p == p.parent_path()) break;
    }
    REQUIRE_FALSE(video.empty());

    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM\n[00:20.00]ende\n"));
    MultiEffectVisualizer::notifyPlayPosition(11000);

    // mean brightness of the image; `lyricsStrength` < 0 = no Lyrics node before it
    const auto bright = [&](int lyricsStrength, bool withAvi) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        root.children = {clear};
        if (lyricsStrength >= 0)
        {
            ChainNode lyr;
            LyricsParams lp;
            lp.blendStrength = lyricsStrength;
            lyr.params = lp;
            root.children.push_back(lyr);
        }
        if (withAvi)
        {
            ChainNode avi;
            AviParams ap;
            ap.filename = video.filename().string();
            ap.resolvedPath = video.string();
            avi.params = ap;
            root.children.push_back(avi);
        }
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(QSize(160, 120));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 160, 120);
        for (int i = 0; i < 4; ++i) vis.render(1.0f / 60.0f);
        const QImage img = vis.debugGrabRootSurface();
        double sum = 0.0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x) sum += qGray(img.pixel(x, y));
        return sum / (img.width() * img.height());
    };

    const double afterFull = bright(100, true);  // Lyrics at full strength, then the video
    const double alone = bright(-1, true);
    const double afterZero = bright(0, true);    // Lyrics at strength 0, then the video
    MESSAGE("AVI brightness: after Lyrics 100 % " << afterFull << ", alone " << alone
            << ", after Lyrics 0 % " << afterZero);
    REQUIRE(afterFull > 5.0);  // the video is there (replaces the whole image)
    CHECK(alone == doctest::Approx(afterFull).epsilon(0.001));
    CHECK(afterZero == doctest::Approx(afterFull).epsilon(0.001));

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90, LB4 (decision L5 a): advance unsynchronized text by script —
// `linetrigger` one line, `wordtrigger` one word; both apply only to the
// frame in which they are set. At the end of a line `wordtrigger` leads into the
// next line.
TEST_CASE("Lyrics S90 LB4: linetrigger / wordtrigger advance the unsynced text")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    const char* block = "MMMM HHHH MMMM\nAAAA BBBB\nCCCC\n";

    std::map<std::string, LyricsParams> seen;
    MultiEffectVisualizer::setParamObserver([&](const ChainNode& n, const EffectParams& p) {
        if (const auto* lp = std::get_if<LyricsParams>(&p))
            seen[n.displayName.empty() ? std::string("Lyrics") : n.displayName] = *lp;
    });
    // Beats on frame 0, 10, 20, … — let `frames` frames run
    const auto run = [&](LyricsParams lp, int frames) {
        lp.fontHeight = -24;
        lp.outline = false;
        lp.previewLines = 0;
        lp.showSyncMark = false;
        lp.vAlign = 1;
        lp.yShift = 0;
        lp.color = 0xFF0000;
        lp.colorWord = 0x00FF00;
        lp.colorNext = 0x0000FF;
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        lyr.params = lp;
        lyr.displayName = "Zeile";
        root.children = {clear, lyr};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(10);
        vis.initialize();
        vis.resize(QSize(480, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 480, 240);
        for (int i = 0; i < frames; ++i) vis.render(1.0f / 60.0f);
        return vis.debugGrabRootSurface();
    };
    const auto count = [](const QImage& img, int channel) {  // 0 red, 1 green, 2 blue
        int n = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
            {
                const QRgb c = img.pixel(x, y);
                const int w[3] = {qRed(c), qGreen(c), qBlue(c)};
                if (w[channel] > 200 && w[(channel + 1) % 3] < 60 && w[(channel + 2) % 3] < 60) ++n;
            }
        return n;
    };

    MultiEffectVisualizer::setLyrics(ly::readLrc(block));
    {
        // linetrigger on every beat: exactly one line per beat (Line puts the number into xshift)
        LyricsParams lp;
        lp.lineCode = "xshift = line;";
        lp.frameCode = "linetrigger = b;";
        (void)run(lp, 5);   // one beat (frame 0)
        CHECK(seen["Zeile"].xShift == 2);
        (void)run(lp, 15);  // two beats
        CHECK(seen["Zeile"].xShift == 3);
        (void)run(lp, 45);  // five beats: at the end of the text the block stands still
        CHECK(seen["Zeile"].xShift == 3);
        // Cross-check: without a trigger the block stands still
        LyricsParams isSteady;
        isSteady.lineCode = "xshift = line;";
        (void)run(isSteady, 45);
        CHECK(seen["Zeile"].xShift == 1);
    }
    {
        // set once, it does not advance forever: the value applies only to its frame
        LyricsParams lp;
        lp.lineCode = "xshift = line;";
        lp.initCode = "linetrigger = 1;";
        (void)run(lp, 40);
        CHECK(seen["Zeile"].xShift == 2);
    }
    {
        // back: two beats forward, the third one back
        LyricsParams lp;
        lp.lineCode = "xshift = line;";
        lp.initCode = "k = 0;";
        lp.frameCode = "k = k + b; linetrigger = if(b, if(above(k, 2), -1, 1), 0);";
        (void)run(lp, 15);
        CHECK(seen["Zeile"].xShift == 3);
        (void)run(lp, 25);
        CHECK(seen["Zeile"].xShift == 2);
    }
    {
        // S92 (Sichttest G1): the example from the user manual — one
        // line on every FOURTH beat (every beat is too fast for lyrics)
        LyricsParams lp;
        lp.lineCode = "xshift = line;";
        lp.initCode = "n = 0;";
        lp.frameCode = "n = n + b; linetrigger = if(b, equal(n % 4, 0), 0);";
        (void)run(lp, 25);  // three beats: still the first line
        CHECK(seen["Zeile"].xShift == 1);
        (void)run(lp, 35);  // fourth beat (frame 30): second line
        CHECK(seen["Zeile"].xShift == 2);
        (void)run(lp, 65);  // seven beats: still the second
        CHECK(seen["Zeile"].xShift == 2);
        (void)run(lp, 75);  // eighth beat (frame 70): third line
        CHECK(seen["Zeile"].xShift == 3);
    }
    {
        // S92 (checker test_HandbuchBeispiele): two examples from the
        // user manual that have not run in any test so far. Field Line:
        // the alignment changes with the line (1 -> 1, 2 -> 2, 3 -> 0).
        LyricsParams lp;
        lp.lineCode = "halign = line % 3;";
        lp.frameCode = "linetrigger = b;";
        (void)run(lp, 5);   // one beat: second line
        CHECK(seen["Zeile"].hAlign == 2);
        (void)run(lp, 15);  // two beats: third line
        CHECK(seen["Zeile"].hAlign == 0);
        LyricsParams isSteady;
        isSteady.lineCode = "halign = line % 3;";
        (void)run(isSteady, 5);  // without a trigger: first line
        CHECK(seen["Zeile"].hAlign == 1);
        // Field Word: the line rises with every word
        LyricsParams wp;
        wp.frameCode = "wordtrigger = b;";
        wp.wordCode = "yshift = -6 - word;";
        (void)run(wp, 5);   // first word
        CHECK(seen["Zeile"].yShift == -7);
        (void)run(wp, 25);  // third word
        CHECK(seen["Zeile"].yShift == -9);
    }
    {
        // wordtrigger on every beat: word by word, at the end of the line into the next line (L5 a)
        LyricsParams lp;
        lp.frameCode = "wordtrigger = b;";
        lp.wordCode = "yshift = -word; xshift = line; previewlines = wordcount;";
        (void)run(lp, 5);   // beat 1: first word
        CHECK(seen["Zeile"].xShift == 1);
        CHECK(seen["Zeile"].yShift == -1);
        CHECK(seen["Zeile"].previewLines == 3);
        (void)run(lp, 25);  // beat 3: third word
        CHECK(seen["Zeile"].yShift == -3);
        (void)run(lp, 35);  // beat 4: next line, its first word
        CHECK(seen["Zeile"].xShift == 2);
        CHECK(seen["Zeile"].yShift == -1);
        CHECK(seen["Zeile"].previewLines == 2);
        (void)run(lp, 55);  // beat 6: third line, first word
        CHECK(seen["Zeile"].xShift == 3);
        CHECK(seen["Zeile"].yShift == -1);
        (void)run(lp, 95);  // at the end of the text: the last word stays
        CHECK(seen["Zeile"].xShift == 3);
        CHECK(seen["Zeile"].yShift == -1);
    }
    {
        // S91: the example from the user manual — hold at the end of the line.
        // The cross-check is the block above: `wordtrigger = b;` gets into the third line
        // in the same time.
        LyricsParams lp;
        lp.frameCode = "wordtrigger = if(below(word, wordcount), b, 0);";
        lp.wordCode = "yshift = -word; xshift = line;";
        (void)run(lp, 25);  // beat 3: third (last) word of the first line
        CHECK(seen["Zeile"].xShift == 1);
        CHECK(seen["Zeile"].yShift == -3);
        (void)run(lp, 95);  // ten beats: stays on the last word of the first line
        CHECK(seen["Zeile"].xShift == 1);
        CHECK(seen["Zeile"].yShift == -3);
    }
    {
        // Word status in the image: without wordtrigger the whole line in the voice color (red);
        // after two wordtriggers: first word red, second running (green), third blue
        LyricsParams lp;
        lp.useWordColor = true;
        lp.wordFlowMs = 0;
        const QImage without = run(lp, 5);
        CHECK(count(without, 0) > 0);
        CHECK(count(without, 1) == 0);
        CHECK(count(without, 2) == 0);
        lp.frameCode = "wordtrigger = b;";
        const QImage with = run(lp, 15);
        CHECK(count(with, 0) > 0);
        CHECK(count(with, 1) > 0);
        CHECK(count(with, 2) > 0);
        // … and after a linetrigger the new line is still unsung (blue)
        lp.frameCode = "wordtrigger = if(equal(n, 0), b, 0); linetrigger = if(equal(n, 1), b, 0); n = n + b;";
        lp.initCode = "n = 0;";
        const QImage fresh = run(lp, 15);
        CHECK(count(fresh, 0) == 0);
        CHECK(count(fresh, 1) == 0);
        CHECK(count(fresh, 2) > 0);
    }
    {
        // synchronized text: the playhead decides — the triggers have no effect
        MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM\n[00:13.00]HHHH\n"));
        MultiEffectVisualizer::notifyPlayPosition(11000);
        LyricsParams lp;
        lp.lineCode = "xshift = line;";
        lp.frameCode = "linetrigger = 1; wordtrigger = 1;";
        (void)run(lp, 20);
        CHECK(seen["Zeile"].xShift == 1);
    }
    // Words in pieces (model): joined together they give the text again
    {
        const auto st = ly::wordPieces(ly::Row{0, " eins  zwei drei ", ly::Voice::None, {}});
        REQUIRE(st.size() == 3);
        CHECK(st[0] == " eins  ");
        CHECK(st[1] == "zwei ");
        CHECK(st[2] == "drei ");
        CHECK(ly::wordPieces(ly::Row{0, "", ly::Voice::None, {}}).empty());
    }

    MultiEffectVisualizer::setParamObserver({});
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90 (question Patrik): why do line spacing and placement change when a
// script enlarges the font? A line that was too long was shrunk until
// it fit the width — but the line spacing was computed with the
// unshrunk font. Decision B3 a1: one font size per song.
TEST_CASE("Lyrics S90: one font size per song — long lines determine font and spacing")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyrics(
        ly::readLrc("[00:10.00]MMMM MMMM MMMM\n[00:13.00]HH\n"));
    MultiEffectVisualizer::notifyPlayPosition(11000);

    struct Mass
    {
        int height = 0;  ///< Height of the bright line
        int y = 0;      ///< its top edge
    };
    const auto measureTone = [](int textFont, bool previewBright) {
        LyricsParams lp;
        lp.fontHeight = -textFont;
        lp.outline = false;
        lp.previewLines = 1;
        lp.vAlign = 2;
        lp.yShift = -2;
        lp.color = previewBright ? 0x202020 : 0xFFFFFF;
        lp.colorNext = previewBright ? 0xFFFFFF : 0x202020;
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        lyr.params = lp;
        root.children = {clear, lyr};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.initialize();
        vis.resize(QSize(480, 270));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 480, 270);
        vis.render(1.0f / 60.0f);
        vis.render(1.0f / 60.0f);
        const QImage img = vis.debugGrabRootSurface();
        int top = -1, bottom = -1;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (qGray(img.pixel(x, y)) > 200)
                {
                    if (top < 0) top = y;
                    bottom = y;
                    break;
                }
        return Mass{top < 0 ? 0 : bottom - top + 1, top};
    };
    // Decision B3 a1: one font size per song. With the long line, 40 px does
    // not fit into a width of 480 px, 60 px even less — both are set to
    // the same size, and the line spacing goes along: same
    // line height, same spacing, same placement. (Until S90 the spacing followed
    // the font size that was set: same letters, but 1.5 times the spacing.)
    const Mass z40 = measureTone(40, false);
    const Mass z60 = measureTone(60, false);
    const Mass v40 = measureTone(40, true);
    const Mass v60 = measureTone(60, true);
    MESSAGE("Font 40: line y=" << z40.y << " h=" << z40.height << ", preview y=" << v40.y
            << " h=" << v40.height << " | Font 60: line y=" << z60.y << " h=" << z60.height
            << ", preview y=" << v60.y);
    REQUIRE(z40.height > 0);
    CHECK(std::abs(z60.height - z40.height) <= 1);
    CHECK(std::abs((v60.y - z60.y) - (v40.y - z40.y)) <= 2);
    CHECK(std::abs(z60.y - z40.y) <= 2);
    // the SHORT preview line carries the same font size as the long running one
    CHECK(std::abs(v40.height - z40.height) <= 1);
    // Lower limit 50 %: at 200 px the line does not fit even at half the font size
    // — it is then shrunk further on its own and is still completely in the image
    const Mass z200 = measureTone(200, false);
    CHECK(z200.height > 0);
    CHECK(z200.height <= z40.height + 1);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S92 (Sichttest D2, decision 1a): field "Word spacing (%)" — the distance
// between the words in percent of the space of the font. Measured is
// the width of the running line, on each of the three paths: CPU (without a script),
// masks (with a script), word by word (with word times).
TEST_CASE("Lyrics S92: word spacing — wider and narrower on all drawing paths; 100 = as before")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    MultiEffectVisualizer::notifyPlayPosition(12500);

    const auto width = [&](LyricsParams lp) {
        lp.fontHeight = -24;
        lp.outline = false;
        lp.previewLines = 0;
        lp.showSyncMark = false;
        lp.vAlign = 1;
        lp.yShift = 0;
        lp.color = 0xFFFFFF;
        lp.colorWord = 0xFFFFFF;
        lp.colorNext = 0xFFFFFF;
        lp.wordFlowMs = 0;
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        lyr.params = lp;
        root.children = {clear, lyr};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(QSize(480, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 480, 240);
        vis.render(1.0f / 60.0f);
        vis.render(1.0f / 60.0f);
        const QImage img = vis.debugGrabRootSurface();
        int left = -1, right = -1;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (qGray(img.pixel(x, y)) > 200)
                {
                    if (left < 0 || x < left) left = x;
                    right = std::max(right, x);
                }
        return left < 0 ? 0 : right - left + 1;
    };
    const auto with = [](int distance, const char* frameCode = "") {
        LyricsParams lp;
        lp.wordSpacing = distance;
        lp.frameCode = frameCode;
        return lp;
    };

    // --- CPU path: line without word times, node without a script ---
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MM MM MM\n[00:20.00]Ende\n"));
    const int cpu100 = width(with(100));
    const int cpu200 = width(with(200));
    const int cpu50 = width(with(50));
    const int cpu400 = width(with(400));
    MESSAGE("CPU: 50=" << cpu50 << " 100=" << cpu100 << " 200=" << cpu200 << " 400=" << cpu400);
    REQUIRE(cpu100 > 0);
    CHECK(cpu200 > cpu100 + 4);  // two gaps, each wider by one space
    CHECK(cpu50 < cpu100);
    CHECK(cpu400 > cpu200);
    // the gap grows evenly: 100 -> 200 is one space per gap,
    // 200 -> 400 is two
    CHECK(std::abs((cpu400 - cpu200) - 2 * (cpu200 - cpu100)) <= 3);
    // Values outside 50..400 are clamped
    CHECK(width(with(9999)) == cpu400);
    CHECK(width(with(0)) == cpu50);
    // a single word has no gap: the spacing changes nothing
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMMMM\n[00:20.00]Ende\n"));
    CHECK(width(with(100)) == width(with(300)));

    // --- mask path: the same text, the node carries a script ---
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MM MM MM\n[00:20.00]Ende\n"));
    const char* neutral = "xshift = xshift;";
    const int gpu100 = width(with(100, neutral));
    const int gpu200 = width(with(200, neutral));
    const int gpu50 = width(with(50, neutral));
    MESSAGE("Masks: 50=" << gpu50 << " 100=" << gpu100 << " 200=" << gpu200);
    CHECK(std::abs(gpu100 - cpu100) <= 2);  // both paths set the text the same way
    CHECK(std::abs(gpu200 - cpu200) <= 2);
    CHECK(std::abs(gpu50 - cpu50) <= 2);
    // by script: the field follows from Init (it makes the masks rasterize anew)
    {
        LyricsParams lp;
        lp.initCode = "wordspacing = 200;";
        CHECK(std::abs(width(lp) - cpu200) <= 2);
    }

    // --- word by word: text with word times, the running word colored ---
    MultiEffectVisualizer::setLyrics(
        ly::readLrc("[00:10.00]MM <00:11.00>MM <00:12.00>MM\n[00:20.00]Ende\n"));
    const auto words = [&](int distance, int layout) {
        LyricsParams lp;
        lp.wordSpacing = distance;
        lp.useWordColor = true;
        lp.wordLayout = layout;
        return width(lp);
    };
    const int word100 = words(100, 0);
    const int word200 = words(200, 0);
    MESSAGE("Words: 100=" << word100 << " 200=" << word200);
    CHECK(std::abs(word100 - cpu100) <= 2);
    CHECK(std::abs(word200 - cpu200) <= 2);
    CHECK(std::abs(words(200, 1) - word200) <= 1);  // Overlay without enlargement: same width

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90, LB1: images of the Lyrics node for the before/after comparison. With
// `LUMIVIZ_LB1_SNAP=<ordner>` the test writes one PNG per scene — the same
// run before and after a rebuild of the rasterizing, then compare the folders
// bit by bit. Without the variable it only checks that every scene draws something.
TEST_CASE("Lyrics S90 LB1: scenes of the Lyrics node (snapshots for the comparison)")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    const QString snapFile = qEnvironmentVariable("LUMIVIZ_LB1_SNAP");
    const char* synced = "[00:10.00]MMMM <00:11.50>gggg\n[00:13.00]IIII jjjj\n"
                           "[00:16.00]Third line\n[00:19.00]Fourth\n";

    const auto image = [&](const char* name, LyricsParams lp, bool withTrail, bool layer,
                          int posMs) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode beam;
        beam.params = DebugBarsParams{0x40C0FF, -2.5f};
        root.children = {beam};
        if (!layer)
        {
            ChainNode lyr;
            lyr.params = lp;
            root.children.push_back(lyr);
        }
        if (withTrail)
        {
            ChainNode trail;
            trail.params = LyricsTrailParams{};
            root.children.push_back(trail);
        }
        MultiEffectVisualizer::setKaraokeLayer(layer);
        MultiEffectVisualizer::notifyPlayPosition(posMs);
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(QSize(480, 270));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 480, 270);
        vis.render(1.0f / 60.0f);
        vis.render(1.0f / 60.0f);
        const QImage img = layer ? vis.debugGrabWithKaraoke() : vis.debugGrabRootSurface();
        MultiEffectVisualizer::setKaraokeLayer(false);
        if (!snapFile.isEmpty()) img.save(snapFile + '/' + QLatin1String(name) + ".png");
        return img;
    };
    // does the image differ from the bare background?
    const auto draws = [&](const QImage& img) {
        static QImage empty;
        if (empty.isNull())
        {
            MultiEffectVisualizer::setLyrics(ly::Lyrics{});
            empty = image("leer", LyricsParams{}, false, false, 0);
        }
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (img.pixel(x, y) != empty.pixel(x, y)) return true;
        return false;
    };
    (void)draws(QImage(1, 1, QImage::Format_RGB32));  // Get the background once

    MultiEffectVisualizer::setLyrics(ly::readLrc(synced));
    LyricsParams lp;
    lp.fontHeight = -28;
    lp.previewLines = 2;
    CHECK(draws(image("01_replace", lp, false, false, 12000)));
    LyricsParams a = lp;
    a.blend = 1;
    CHECK(draws(image("02_additive", a, false, false, 12000)));
    a.blend = 2;
    CHECK(draws(image("03_5050", a, false, false, 12000)));
    a.blend = 4;
    CHECK(draws(image("04_invert", a, false, false, 12000)));
    a = lp;
    a.blendStrength = 50;
    CHECK(draws(image("05_staerke50", a, false, false, 12000)));
    a = lp;
    a.outline = false;
    a.blend = 7;
    CHECK(draws(image("06_maximum_ohne_kontur", a, false, false, 12000)));
    a = lp;
    a.vAlign = 0;
    a.yShift = 4;
    a.previewLines = 0;
    CHECK(draws(image("07_oben_ohne_vorschau", a, false, false, 12000)));
    CHECK(draws(image("08_vor_der_ersten_zeile", lp, false, false, 5000)));
    CHECK(draws(image("09_trail_rueckfall", lp, true, false, 13100)));
    CHECK(draws(image("10_ebene", lp, false, true, 12000)));
    a = lp;
    a.outlineSize = 14;  // Rows overlap
    CHECK(draws(image("11_breite_kontur", a, false, false, 12000)));

    // LB1b: preview smaller, thinner, indented, set tighter (only to look at)
    a = lp;
    a.previewScale = 60;
    a.previewWeight = 400;
    a.previewXShift = 6;
    a.lineSpacing = 100;
    CHECK(draws(image("13_vorschau_gestaltet", a, false, false, 12000)));
    // B2 a: the same scenes on the mask path (a script that does nothing
    // switches it on) — to look at beside 01 and 04
    a = lp;
    a.initCode = "nichts = 0;";
    CHECK(draws(image("14_masken_replace", a, false, false, 12000)));
    a.blend = 4;
    CHECK(draws(image("15_masken_invert", a, false, false, 12000)));

    MultiEffectVisualizer::setLyrics(ly::readLrc("MMMM gggg\nIIII jjjj\nThird line\n"));
    CHECK(draws(image("12_unsynchron_marke", lp, false, false, 0)));

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S88, KE1 (docs/visuals/Karaoke_Ebene_Konzept.md): lyrics over every preset
// as a layer of their own. The core: the layer is only put on at present — the
// root surface (the feedback of the next frame) stays BIT-IDENTICAL whether the
// layer is on or off. And: a Lyrics node in the chain wins.
TEST_CASE("Karaoke layer S88: text above the image; root surface untouched; the chain wins")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));

    // A chain WITH feedback and without Clear: everything that got into the
    // root surface would stay there and be carried on.
    const auto chain = [](bool withLyrics, bool lyricsOn) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode beam;
        beam.params = DebugBarsParams{0x40C0FF, -2.5f};
        ChainNode drift;
        BlitterFeedbackParams bf;
        bf.scale = 34;
        bf.scale2 = 34;
        drift.params = bf;
        ChainNode fade;
        fade.params = FadeoutParams{2, 0x000000};
        root.children = {beam, drift, fade};
        if (withLyrics)
        {
            ChainNode lyr;
            LyricsParams lp;
            lp.vAlign = 0;  // top — the layer draws at the bottom
            lp.yShift = 6;
            lyr.params = lp;
            lyr.enabled = lyricsOn;
            root.children.push_back(lyr);
        }
        return root;
    };
    struct Run
    {
        QImage root;      ///< Root surface after the last frame
        QImage window;   ///< as in the window: root + layer
        bool drawn;  ///< the layer had its turn in the last frame
    };
    const auto run = [&](ChainNode root, bool layer, int posMs, int frames = 20) {
        MultiEffectVisualizer::setKaraokeLayer(layer);
        MultiEffectVisualizer::notifyPlayPosition(posMs);
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        for (int i = 0; i < frames; ++i) vis.render(1.0f / 60.0f);
        Run l{vis.debugGrabRootSurface(), vis.debugGrabWithKaraoke(), vis.debugKaraokeDrawn()};
        MultiEffectVisualizer::setKaraokeLayer(false);
        return l;
    };
    const auto difference = [](const QImage& a, const QImage& b, int yFrom, int yTo) {
        int n = 0;
        for (int y = yFrom; y < yTo; ++y)
            for (int x = 0; x < a.width(); ++x)
                if (a.pixel(x, y) != b.pixel(x, y)) ++n;
        return n;
    };

    // --- layer off: the window shows exactly the root surface
    const Run out = run(chain(false, false), false, 11000);
    REQUIRE_FALSE(out.root.isNull());
    REQUIRE(out.window.size() == out.root.size());
    CHECK_FALSE(out.drawn);
    CHECK(difference(out.window, out.root, 0, out.root.height()) == 0);

    // --- layer on, first line running: text in the window, at the bottom
    const Run on = run(chain(false, false), true, 11000);
    CHECK(on.drawn);
    CHECK(on.root == out.root);  // the core: the root surface is BIT-IDENTICAL
    const int h = on.root.height();
    // toImage() delivers the image with the origin at the top: the text is in the lower half
    CHECK(difference(on.window, on.root, h / 2, h) > 200);
    CHECK(difference(on.window, on.root, 0, h / 4) == 0);

    // --- shortly after the line change: trail and new line, root still bit-identical
    const Run changeOff = run(chain(false, false), false, 13060);
    const Run switchOn = run(chain(false, false), true, 13060);
    CHECK(switchOn.root == changeOff.root);
    CHECK(difference(switchOn.window, switchOn.root, h / 2, h) > 100);
    // Images to look at (rule from S87: check visual effects on images)
    if (const QString snap = qEnvironmentVariable("LUMIVIZ_KARAOKE_SNAP"); !snap.isEmpty())
    {
        on.window.save(snap + QStringLiteral("/karaoke_zeile.png"));
        switchOn.window.save(snap + QStringLiteral("/karaoke_wechsel.png"));
        on.root.save(snap + QStringLiteral("/karaoke_root.png"));
    }

    // --- without lyrics the layer draws nothing
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    const Run withoutText = run(chain(false, false), true, 11000);
    CHECK_FALSE(withoutText.drawn);
    CHECK(difference(withoutText.window, withoutText.root, 0, h) == 0);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));

    // --- the chain wins: a Lyrics node that is switched on (top), and the
    //     layer steps back — the window is the root surface, the text is there
    //     only once (top, from the node)
    const Run wins = run(chain(true, true), true, 11000);
    CHECK_FALSE(wins.drawn);
    CHECK(difference(wins.window, wins.root, 0, h) == 0);
    CHECK(difference(wins.root, out.root, 0, h / 2) > 200);  // Cross-check: the node draws
    // a Lyrics node that is switched OFF does not count: the layer takes over
    const Run nodeOff = run(chain(true, false), true, 11000);
    CHECK(nodeOff.drawn);
    CHECK(difference(nodeOff.window, nodeOff.root, h / 2, h) > 200);

    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S91: the trail of the layer persists across a change of the chain (new preset).
// The position runs across a line change, shortly afterwards the chain is
// swapped; counted are the pixels that the layer puts over the root surface
// in the window — with and without the swap.
TEST_CASE("Karaoke layer S91: the trail lasts across the change of the chain")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
    MultiEffectVisualizer::setKaraokeLayer(true);

    const auto chain = [](uint32_t color) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode beam;
        beam.params = DebugBarsParams{color, -2.5f};
        root.children = {clear, beam};
        return root;
    };
    const auto layerPixels = [](MultiEffectVisualizer& vis) {
        const QImage root = vis.debugGrabRootSurface();
        const QImage window = vis.debugGrabWithKaraoke();
        int n = 0;
        for (int y = 0; y < root.height(); ++y)
            for (int x = 0; x < root.width(); ++x)
                if (root.pixel(x, y) != window.pixel(x, y)) ++n;
        return n;
    };
    const QString snap = qEnvironmentVariable("LUMIVIZ_KARAOKE_SNAP");
    // Frame 30 crosses 13 s (line change); at frame `swap` the chain changes
    const auto run = [&](int swap, const char* name) {
        MultiEffectVisualizer vis;
        vis.setChain(chain(0x40C0FF));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        std::vector<int> pixel;
        for (int frame = 0; frame < 70; ++frame)
        {
            MultiEffectVisualizer::notifyPlayPosition(12500 + frame * 1000 / 60);
            if (frame == swap) vis.setChain(chain(0xFF8040));
            vis.render(1.0f / 60.0f);
            pixel.push_back(layerPixels(vis));
            if (!snap.isEmpty() && (frame == 36 || frame == 37 || frame == 45))
                vis.debugGrabWithKaraoke().save(
                    QStringLiteral("%1/wechsel_%2_f%3.png").arg(snap, QLatin1String(name)).arg(frame));
        }
        return pixel;
    };
    const std::vector<int> without = run(-1, "ohne");
    const std::vector<int> with = run(37, "mit");
    // The trail is there (cross-check: more is on top after the line change than before) …
    CHECK(without[36] > without[29]);
    // … and swapping the chain changes nothing about the layer: in every frame
    // the same number of pixels as without the swap. Before S91 the Lyrics node
    // of the layer was rebuilt on the swap, and the line that had left drifted off
    // from its position once more (measured in frame 37: 5428 instead of 6183 pixels).
    for (std::size_t f = 0; f < without.size(); ++f)
    {
        CAPTURE(f);
        CHECK(with[f] == without[f]);
    }

    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S92 (Patrik's request): trail presets — the trail list of the layer as a file.
// Every bundled preset is loaded, put into the layer and rendered across a
// line change. With `LUMIVIZ_TRAIL_PRESET_SNAP=<ordner>` the
// test writes five images per preset (contact sheet); with
// `LUMIVIZ_TRAIL_PRESET_REWRITE=1` it writes every file back the way the
// app saves it (after creating it by hand).
TEST_CASE("Trail presets S92: every bundled one loads and draws a trail and is complete in the file")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    namespace tp = lumi::multieffect::trailpresets;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
    MultiEffectVisualizer::setKaraokeLayer(true);
    const QString snap = qEnvironmentVariable("LUMIVIZ_TRAIL_PRESET_SNAP");
    const bool rewrite = qEnvironmentVariableIsSet("LUMIVIZ_TRAIL_PRESET_REWRITE");

    std::vector<tp::Entry> bundled;
    for (const tp::Entry& e : tp::list())
        if (e.builtin) bundled.push_back(e);
    QStringList names;
    for (const tp::Entry& e : bundled) names << e.name;
    CAPTURE(names.join(QStringLiteral(", ")).toStdString());
    REQUIRE(bundled.size() == 8);

    const auto layerPixels = [](MultiEffectVisualizer& vis) {
        const QImage root = vis.debugGrabRootSurface();
        const QImage window = vis.debugGrabWithKaraoke();
        int n = 0;
        for (int y = 0; y < root.height(); ++y)
            for (int x = 0; x < root.width(); ++x)
                if (root.pixel(x, y) != window.pixel(x, y)) ++n;
        return n;
    };
    // Cross-check: with the trail switched off only the new line is on top after the line change
    int withoutTrail = 0;

    for (int transmission = -1; transmission < static_cast<int>(bundled.size()); ++transmission)
    {
        ChainNode list;
        std::string name = "(trail off)";
        if (transmission >= 0)
        {
            const tp::Entry& e = bundled[static_cast<std::size_t>(transmission)];
            name = e.name.toStdString();
            QStringList report;
            REQUIRE_MESSAGE(tp::load(e.path, list, &report),
                            name << ": " << report.join(QStringLiteral("; ")).toStdString());
            if (rewrite) REQUIRE(saveChainToFile(list, e.path));
            // the file is written the way the app writes it (typo guard:
            // an unknown field would be lost on reading and be missing here)
            QFile f(e.path);
            REQUIRE(f.open(QIODevice::ReadOnly));
            const QJsonObject file = QJsonDocument::fromJson(f.readAll()).object();
            CHECK_MESSAGE(file == chainToJson(list), name << ": file differs from what the app writes");
            // a trail preset ends with exactly one Lyrics Trail
            REQUIRE_FALSE(list.children.empty());
            CHECK(std::holds_alternative<LyricsTrailParams>(list.children.back().params));
        }
        CAPTURE(name);

        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode beam;
        beam.params = DebugBarsParams{0x203040, -2.5f};
        root.children = {clear, beam};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);
        if (transmission >= 0)
        {
            REQUIRE(vis.setKaraokeTrailList(list));
            // the list of the layer is this preset afterwards
            CHECK(tp::same(vis.karaokeChain().children[1], list));
        }
        else
        {
            // the bundled look of the layer IS the preset "Drift Up"
            ChainNode drift;
            REQUIRE(tp::load(tp::find(QStringLiteral("Drift Up")).path, drift, nullptr));
            CHECK(tp::same(vis.karaokeChain().children[1], drift));
            vis.karaokeChain().children[1].enabled = false;
            (void)vis.recompileKaraoke();
        }
        vis.initialize();
        vis.resize(QSize(480, 270));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 480, 270);
        std::vector<int> pixel;
        // Frame 30 crosses 13 s (line change)
        for (int frame = 0; frame < 100; ++frame)
        {
            MultiEffectVisualizer::notifyPlayPosition(12500 + frame * 1000 / 60);
            vis.render(1.0f / 60.0f);
            pixel.push_back(layerPixels(vis));
            if (!snap.isEmpty() && transmission >= 0 &&
                (frame == 32 || frame == 38 || frame == 48 || frame == 65 || frame == 95))
                vis.debugGrabWithKaraoke().save(QStringLiteral("%1/%2_f%3.png")
                                                   .arg(snap, QString::fromStdString(name))
                                                   .arg(frame, 3, 10, QLatin1Char('0')));
        }
        if (transmission < 0)
        {
            withoutTrail = pixel[36];
            REQUIRE(withoutTrail > 0);
            continue;
        }
        MESSAGE(name << ": f29=" << pixel[29] << " f36=" << pixel[36] << " f60=" << pixel[60]
                     << " f99=" << pixel[99] << " (without trail f36=" << withoutTrail << ")");
        // the trail is there: shortly after the change clearly more is on top than the new line alone
        CHECK(pixel[36] > withoutTrail * 1.3);
    }

    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S88, K6 (decision Patrik a): blend modes of the karaoke layer — per part (line,
// trail) as known from the lists, plus Invert and a strength. Computed
// via GL blending on the finished image; checked at the pixels
// inside the letters (where the coverage is 1) over a single-colored ground.
TEST_CASE("Karaoke layer S88: blend modes of the line compute as stated; the outline stays normal")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    using Part = MultiEffectVisualizer::KaraokePart;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
    const QRgb reason = qRgb(64, 128, 192);
    const QString snap = qEnvironmentVariable("LUMIVIZ_KARAOKE_SNAP");

    const auto window = [&](int row, int lineStrength, int trail, int posMs, const char* name) {
        MultiEffectVisualizer::setKaraokeLayer(true);
        MultiEffectVisualizer::setKaraokeMix(Part::Line, row, lineStrength);
        MultiEffectVisualizer::setKaraokeMix(Part::Trail, trail, 100);
        MultiEffectVisualizer::notifyPlayPosition(posMs);
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        ClearParams cp;
        cp.color = 0x4080C0;
        clear.params = cp;
        root.children = {clear};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        for (int i = 0; i < 12; ++i) vis.render(1.0f / 60.0f);
        const QImage root0 = vis.debugGrabRootSurface();
        REQUIRE(root0.pixel(5, 5) == reason);  // the ground stands, the layer does not touch it
        REQUIRE(root0.pixel(160, 150) == reason);
        const QImage image = vis.debugGrabWithKaraoke();
        if (!snap.isEmpty()) image.save(snap + QStringLiteral("/misch_%1.png").arg(QLatin1String(name)));
        MultiEffectVisualizer::setKaraokeLayer(false);
        MultiEffectVisualizer::setKaraokeMix(Part::Line, 0, 100);
        MultiEffectVisualizer::setKaraokeMix(Part::Trail, 1, 100);
        return image;
    };

    // Normal: the pixels inside the running line are pure white — they
    // are the measuring points for all other modes
    const QImage normal = window(0, 100, 1, 11000, "0_normal");
    std::vector<QPoint> inner;
    for (int y = 0; y < normal.height(); ++y)
        for (int x = 0; x < normal.width(); ++x)
            if (normal.pixel(x, y) == qRgb(255, 255, 255)) inner.emplace_back(x, y);
    REQUIRE(inner.size() > 300);

    // Expectation per mode for source white, coverage 1, over (64,128,192)
    struct Case
    {
        int kind;
        const char* name;
        int r, g, b;
    };
    const Case cases[] = {
        {1, "1_additive", 255, 255, 255},
        {2, "2_5050", 160, 192, 224},
        {3, "3_subtract", 0, 0, 0},
        {4, "4_invert", 191, 127, 63},
        {5, "5_xor", 191, 127, 63},
        {6, "6_multiply", 64, 128, 192},
        {7, "7_maximum", 255, 255, 255},
        {8, "8_minimum", 64, 128, 192},
    };
    const auto wrongButton = [&](const QImage& image, int r, int g, int b) {
        int n = 0;
        for (const QPoint& p : inner)
        {
            const QRgb c = image.pixel(p);
            if (std::abs(qRed(c) - r) > 2 || std::abs(qGreen(c) - g) > 2 || std::abs(qBlue(c) - b) > 2)
                ++n;
        }
        return n;
    };
    for (const Case& f : cases)
    {
        CAPTURE(f.name);
        const QImage image = window(f.kind, 100, 1, 11000, f.name);
        CHECK(wrongButton(image, f.r, f.g, f.b) == 0);
        // outside the text the ground stays as it is
        CHECK(image.pixel(5, 5) == reason);
        // the outline stays normal: black pixels around the letters (except where
        // the fill itself becomes black — Subtract)
        int black = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (image.pixel(x, y) == qRgb(0, 0, 0)) ++black;
        CHECK(black > 100);
    }

    // Strength: Invert at 50 % — white with half coverage turns every ground into medium gray
    const QImage half = window(4, 50, 1, 11000, "4_invert_50");
    CHECK(wrongButton(half, 128, 128, 128) == 0);
    // Strength 0 = the fill is missing, the outline is still there
    const QImage null = window(4, 0, 1, 11000, "4_invert_0");
    CHECK(wrongButton(null, 64, 128, 192) == 0);

    // Trail: shortly after the line change; Additive brightens, Subtract darkens
    const QImage trailAdd = window(0, 100, 1, 13060, "trail_additive");
    const QImage trailSub = window(0, 100, 3, 13060, "trail_subtract");
    const QImage trailOff = window(0, 100, 1, 12900, "trail_keiner");  // before the change
    int brighter = 0;
    int darker = 0;
    for (int y = 0; y < trailAdd.height(); ++y)
        for (int x = 0; x < trailAdd.width(); ++x)
        {
            if (trailSub.pixel(x, y) == trailAdd.pixel(x, y)) continue;
            if (qGray(trailAdd.pixel(x, y)) > qGray(reason)) ++brighter;
            if (qGray(trailSub.pixel(x, y)) < qGray(reason)) ++darker;
        }
    CHECK(brighter > 100);
    CHECK(darker > 100);
    CHECK(trailOff != trailAdd);  // Cross-check: without a change no trail

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S89, K4 b (decision Patrik): the line of the karaoke layer rasterizes at
// window resolution. With Render Scale (divisor 2) the chain is half as large
// as the window — the text stays sharp, is at the same position as
// without Render Scale, and the root surface stays bit-identical.
TEST_CASE("Karaoke layer S89: line in window resolution — sharp with Render Scale; same placement")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
    MultiEffectVisualizer::notifyPlayPosition(11000);
    const QRgb reason = qRgb(64, 128, 192);

    struct Run
    {
        QImage root;
        QImage window;
    };
    const auto run = [&](bool layer, int divisor, QSize size) {
        MultiEffectVisualizer::setKaraokeLayer(layer);
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        ClearParams cp;
        cp.color = 0x4080C0;
        clear.params = cp;
        root.children = {clear};
        if (divisor > 1)
        {
            ChainNode scale;
            scale.params = RenderScaleParams{divisor, 0};
            root.children.push_back(scale);
        }
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(size);
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, size.width(),
                                                                  size.height());
        for (int i = 0; i < 12; ++i) vis.render(1.0f / 60.0f);
        Run l{vis.debugGrabRootSurface(), vis.debugGrabWithKaraoke()};
        MultiEffectVisualizer::setKaraokeLayer(false);
        return l;
    };
    const auto frame = [&](const QImage& image) {
        QRect r;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (image.pixel(x, y) != reason) r |= QRect(x, y, 1, 1);
        return r;
    };

    const Run tiny = run(true, 1, QSize(320, 240));    // Comparison: without Render Scale
    const Run large = run(true, 2, QSize(640, 480));    // Chain 320x240, window 640x480
    const Run largeOff = run(false, 2, QSize(640, 480));
    REQUIRE(large.root.size() == QSize(320, 240));
    REQUIRE(large.window.size() == QSize(640, 480));
    REQUIRE(tiny.window.size() == QSize(320, 240));
    CHECK(large.root == largeOff.root);  // Root surface bit-identical, layer on/off

    // Placement: the frame of the text is that of the small run times two
    const QRect rk = frame(tiny.window);
    const QRect rg = frame(large.window);
    REQUIRE(rk.width() > 50);
    CHECK(std::abs(rg.left() - 2 * rk.left()) <= 4);
    CHECK(std::abs(rg.top() - 2 * rk.top()) <= 4);
    CHECK(std::abs(rg.right() - (2 * rk.right() + 1)) <= 4);
    CHECK(std::abs(rg.bottom() - (2 * rk.bottom() + 1)) <= 4);

    // Sharp: an image scaled up from the chain resolution (nearest) would consist
    // of single-colored 2x2 blocks. Rasterized at window resolution, there are many
    // blocks at the edges that are not.
    int mixed = 0;
    for (int y = 0; y + 1 < large.window.height(); y += 2)
        for (int x = 0; x + 1 < large.window.width(); x += 2)
        {
            const QRgb c = large.window.pixel(x, y);
            if (large.window.pixel(x + 1, y) != c || large.window.pixel(x, y + 1) != c ||
                large.window.pixel(x + 1, y + 1) != c)
                ++mixed;
        }
    CHECK(mixed > 200);

    if (const QString snap = qEnvironmentVariable("LUMIVIZ_KARAOKE_SNAP"); !snap.isEmpty())
    {
        tiny.window.save(snap + QStringLiteral("/k4b_klein.png"));
        large.window.save(snap + QStringLiteral("/k4b_gross.png"));
    }

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S89, KE2 step 1: the layer is a tree of its own (Lyrics + trail list)
// that can be saved and loaded in the chain format (.lvkar). Only what has
// this form is loaded; once a store is set, every new instance loads it by itself.
TEST_CASE("Karaoke layer S89: save tree; load; store at start — foreign content is rejected")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString file = tmp.filePath(QStringLiteral("karaoke/current.lvkar"));
    constexpr std::uint64_t kBasis = 0xF000'0000'0000'0000ull;

    MultiEffectVisualizer::setKaraokeStore(QString());
    MultiEffectVisualizer a;
    // Default: Lyrics + list with three children, ids in their own range
    REQUIRE(a.karaokeChain().children.size() == 2);
    REQUIRE(std::holds_alternative<LyricsParams>(a.karaokeChain().children[0].params));
    REQUIRE(a.karaokeChain().children[1].children.size() == 3);
    CHECK(a.karaokeChain().children[0].nodeId > kBasis);
    CHECK(a.karaokeChain().children[1].children[2].nodeId > kBasis);
    CHECK(std::get<LyricsParams>(a.karaokeChain().children[0].params).vAlign == 2);

    // change (line to the top, trail hold time) and save — the folder is created
    std::get<LyricsParams>(a.karaokeChain().children[0].params).vAlign = 0;
    std::get<LyricsTrailParams>(a.karaokeChain().children[1].children[2].params).holdMs = 250;
    (void)a.recompileKaraoke();
    REQUIRE(a.saveKaraokeFile(file));
    REQUIRE(QFileInfo::exists(file));

    // a second instance loads the file
    MultiEffectVisualizer b;
    const std::uint64_t idBefore = b.karaokeChain().children[0].nodeId;
    REQUIRE(b.loadKaraokeFile(file));
    CHECK(std::get<LyricsParams>(b.karaokeChain().children[0].params).vAlign == 0);
    CHECK(std::get<LyricsTrailParams>(b.karaokeChain().children[1].children[2].params).holdMs == 250);
    CHECK(b.karaokeChain().children[0].nodeId > idBefore);  // fresh ids, never reused
    b.setKaraokeDefaults();
    CHECK(std::get<LyricsParams>(b.karaokeChain().children[0].params).vAlign == 2);

    // an ordinary chain is not a karaoke preset: rejected, layer unchanged
    const QString foreign = tmp.filePath(QStringLiteral("fremd.lvfx"));
    {
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        root.children = {clear};
        REQUIRE(saveChainToFile(root, foreign));
    }
    QStringList message;
    CHECK_FALSE(b.loadKaraokeFile(foreign, &message));
    CHECK_FALSE(message.isEmpty());
    CHECK(b.karaokeChain().children.size() == 2);
    CHECK_FALSE(b.loadKaraokeFile(tmp.filePath(QStringLiteral("gibtsnicht.lvkar"))));

    // Store set: a new instance carries the saved layer — and
    // draws the line at the top instead of at the bottom
    MultiEffectVisualizer::setKaraokeStore(file);
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
    MultiEffectVisualizer::notifyPlayPosition(11000);
    MultiEffectVisualizer::setKaraokeLayer(true);
    {
        MultiEffectVisualizer c;
        CHECK(std::get<LyricsParams>(c.karaokeChain().children[0].params).vAlign == 0);
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        ClearParams cp;
        cp.color = 0x4080C0;
        clear.params = cp;
        root.children = {clear};
        c.setChain(std::move(root));
        c.setBeatPeriodOverride(100000);
        c.initialize();
        c.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        for (int i = 0; i < 12; ++i) c.render(1.0f / 60.0f);
        const QImage image = c.debugGrabWithKaraoke();
        const QRgb reason = qRgb(64, 128, 192);
        int top = 0;
        int bottom = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (image.pixel(x, y) != reason) ++(y < image.height() / 2 ? top : bottom);
        CHECK(top > 200);
        CHECK(bottom == 0);
    }
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setKaraokeStore(QString());
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S89, KE2 step 4: blend mode and strength are in the NODES — the layer
// reads them from its Lyrics node, and the new field `blendStrength` also takes
// effect on the Lyrics node of a chain (it only reduces the fill).
TEST_CASE("Karaoke layer S89: blend mode and strength from the nodes; strength field on the Lyrics node")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
    MultiEffectVisualizer::notifyPlayPosition(11000);
    const QRgb reason = qRgb(64, 128, 192);

    // `layer`: blend mode/strength into the Lyrics node of the layer; otherwise a
    // Lyrics node in the chain with the same values (layer off)
    const auto image = [&](bool layer, int blend, int strength) {
        MultiEffectVisualizer::setKaraokeLayer(layer);
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        ClearParams cp;
        cp.color = 0x4080C0;
        clear.params = cp;
        root.children = {clear};
        if (!layer)
        {
            ChainNode lyr;
            LyricsParams lp;
            lp.blend = blend;
            lp.blendStrength = strength;
            lyr.params = lp;
            root.children.push_back(lyr);
        }
        MultiEffectVisualizer vis;
        if (layer)
        {
            auto& lp = std::get<LyricsParams>(vis.karaokeChain().children[0].params);
            lp.blend = blend;
            lp.blendStrength = strength;
            (void)vis.recompileKaraoke();
        }
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        for (int i = 0; i < 12; ++i) vis.render(1.0f / 60.0f);
        QImage b = layer ? vis.debugGrabWithKaraoke() : vis.debugGrabRootSurface();
        MultiEffectVisualizer::setKaraokeLayer(false);
        return b;
    };
    const auto innerOf = [](const QImage& normal) {
        std::vector<QPoint> inner;
        for (int y = 0; y < normal.height(); ++y)
            for (int x = 0; x < normal.width(); ++x)
                if (normal.pixel(x, y) == qRgb(255, 255, 255)) inner.emplace_back(x, y);
        return inner;
    };
    const auto wrongButton = [](const QImage& b, const std::vector<QPoint>& inner, int r, int g, int bl) {
        int n = 0;
        for (const QPoint& p : inner)
        {
            const QRgb c = b.pixel(p);
            if (std::abs(qRed(c) - r) > 2 || std::abs(qGreen(c) - g) > 2 || std::abs(qBlue(c) - bl) > 2)
                ++n;
        }
        return n;
    };
    const auto blackPixels = [](const QImage& b) {
        int n = 0;
        for (int y = 0; y < b.height(); ++y)
            for (int x = 0; x < b.width(); ++x)
                if (b.pixel(x, y) == qRgb(0, 0, 0)) ++n;
        return n;
    };

    // --- layer: the values of the node apply (the process-wide default is Normal/100)
    const std::vector<QPoint> innerE = innerOf(image(true, 0, 100));
    REQUIRE(innerE.size() > 300);
    CHECK(wrongButton(image(true, 4, 100), innerE, 191, 127, 63) == 0);   // Invert
    CHECK(wrongButton(image(true, 4, 50), innerE, 128, 128, 128) == 0);   // Invert, half strength
    const QImage halfE = image(true, 0, 50);                         // Normal, half strength
    CHECK(wrongButton(halfE, innerE, 160, 192, 224) == 0);
    CHECK(blackPixels(halfE) > 100);                                   // the outline stays
    const QImage nullE = image(true, 0, 0);
    CHECK(wrongButton(nullE, innerE, 64, 128, 192) == 0);                // Fill gone
    CHECK(blackPixels(nullE) > 100);
    CHECK(nullE.pixel(5, 5) == reason);

    // --- Lyrics node in the chain: the strength field reduces the fill
    const std::vector<QPoint> innerK = innerOf(image(false, 0, 100));
    REQUIRE(innerK.size() > 300);
    const QImage halfK = image(false, 0, 50);
    CHECK(wrongButton(halfK, innerK, 160, 192, 224) == 0);
    CHECK(blackPixels(halfK) > 100);
    CHECK(wrongButton(image(false, 4, 50), innerK, 128, 128, 128) == 0);
    CHECK(wrongButton(image(false, 1, 0), innerK, 64, 128, 192) == 0);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S89 (Patrik's order): the Lyrics node — and with it the karaoke layer — has
// a script field "Line": it runs once per line change, knows `line` and
// `linecount`, and fields that rasterize anew (placement, size, colors) follow it.
TEST_CASE("Lyrics S89: slot Line runs once per line change and knows line/linecount — also in the karaoke layer")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    MultiEffectVisualizer::setLyrics(
        ly::readLrc("[00:10.00]MMMM\n[00:13.00]IIII\n[00:16.00]WWWW\n"));

    // what the renderer really uses after the scripts, per node name
    std::map<std::string, LyricsParams> seen;
    MultiEffectVisualizer::setParamObserver([&](const ChainNode& n, const EffectParams& p) {
        if (const auto* lp = std::get_if<LyricsParams>(&p))
            seen[n.displayName.empty() ? std::string("Lyrics") : n.displayName] = *lp;
    });
    const auto chain = [](const std::string& lineCode) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        root.children = {clear};
        if (!lineCode.empty())
        {
            ChainNode lyr;
            LyricsParams lp;
            lp.initCode = "c=0;";
            lp.lineCode = lineCode;
            lyr.params = lp;
            lyr.displayName = "Zeile";
            root.children.push_back(lyr);
        }
        return root;
    };
    const auto frames = [](MultiEffectVisualizer& vis, int posMs, int n = 8) {
        MultiEffectVisualizer::notifyPlayPosition(posMs);
        for (int i = 0; i < n; ++i) vis.render(1.0f / 60.0f);
    };
    const auto startUp = [](MultiEffectVisualizer& vis, ChainNode root) {
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);  // no beat: structure fields may only come via Line
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
    };

    {
        // c counts the runs of the slot; xshift/yshift are fields that rasterize anew
        MultiEffectVisualizer vis;
        startUp(vis, chain("c=c+1; xshift=c; yshift=-line*10;"));
        frames(vis, 11000);  // first line is running
        REQUIRE(seen.count("Zeile") == 1);
        CHECK(seen["Zeile"].xShift == 1);   // ran exactly once (over 8 frames too)
        CHECK(seen["Zeile"].yShift == -10); // line = 1
        frames(vis, 12500);  // the same line: no run
        CHECK(seen["Zeile"].xShift == 1);
        frames(vis, 13100);  // second line
        CHECK(seen["Zeile"].xShift == 2);
        CHECK(seen["Zeile"].yShift == -20);
        frames(vis, 16500);  // third
        CHECK(seen["Zeile"].xShift == 3);
        CHECK(seen["Zeile"].yShift == -30);
        frames(vis, 5000);   // rewound to before the first line: line = 0
        CHECK(seen["Zeile"].xShift == 4);
        CHECK(seen["Zeile"].yShift == 0);
    }
    {
        // linecount
        MultiEffectVisualizer vis;
        startUp(vis, chain("xshift=linecount;"));
        frames(vis, 11000);
        CHECK(seen["Zeile"].xShift == 3);
    }
    {
        // "Script active" off: the Line slot rests too — the renderer sees the fields of the node
        seen.clear();
        ChainNode root = chain("xshift=50;");
        root.children[1].scriptsActive = false;
        MultiEffectVisualizer vis;
        startUp(vis, std::move(root));
        frames(vis, 11000);
        CHECK(seen.count("Zeile") == 0);  // no frame copy, no script run
    }
    {
        // Karaoke layer: its Lyrics node carries the same field
        seen.clear();
        MultiEffectVisualizer vis;
        std::get<LyricsParams>(vis.karaokeChain().children[0].params).lineCode = "yshift=-line*10;";
        (void)vis.recompileKaraoke();
        startUp(vis, chain(""));
        MultiEffectVisualizer::setKaraokeLayer(true);
        frames(vis, 13100);
        MultiEffectVisualizer::setKaraokeLayer(false);
        REQUIRE(seen.count("Karaoke Lyrics") == 1);
        CHECK(seen["Karaoke Lyrics"].yShift == -20);
    }
    {
        // Lyrics Trail: if Line places the lines differently, the OLD line
        // drifts away from where it was — not from the placement of the new one. Line 1
        // is at the top, line 2 at the bottom; shortly after the change the trail
        // (red) draws the old line at the top.
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        LyricsParams lp;
        lp.previewLines = 0;
        lp.lineCode = "valign = if(equal(line,1),0,2);";
        lyr.params = lp;
        ChainNode trail;
        LyricsTrailParams tp;
        tp.holdMs = 400;
        tp.xShift = 0;
        tp.yShift = 0;
        tp.useOwnColor = true;
        tp.color = 0xFF0000;
        trail.params = tp;
        root.children = {clear, lyr, trail};
        MultiEffectVisualizer vis;
        startUp(vis, std::move(root));
        frames(vis, 11000);      // line 1 is running (top)
        frames(vis, 13060, 2);   // 60 ms into line 2 (bottom) — the trail holds line 1
        const QImage image = vis.debugGrabRootSurface();
        REQUIRE(!image.isNull());
        int redTop = 0;
        int redBottom = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (image.pixel(x, y) == qRgb(255, 0, 0)) ++(y < image.height() / 2 ? redTop : redBottom);
        CHECK(redTop > 100);
        CHECK(redBottom == 0);
    }
    {
        // the field survives saving and loading
        ChainNode root = chain("xshift=line;");
        QStringList report;
        const ChainNode back = nodeFromJson(nodeToJson(root), &report);
        REQUIRE(back.children.size() == 2);
        CHECK(std::get<LyricsParams>(back.children[1].params).lineCode == "xshift=line;");
    }

    MultiEffectVisualizer::setParamObserver({});
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S88 (Patrik's follow-up question on K6): the same blend modes on the Lyrics node of the
// chain — "the chain wins" should not be poorer than the layer. Computed
// in the text shader; from Subtract on only the fill blends, the outline stays normal.
TEST_CASE("Lyrics S88: blend modes on the node compute as in the karaoke layer")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
    MultiEffectVisualizer::notifyPlayPosition(11000);
    const QRgb reason = qRgb(64, 128, 192);
    const QString snap = qEnvironmentVariable("LUMIVIZ_KARAOKE_SNAP");

    const auto image = [&](int blend, const char* name) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        ClearParams cp;
        cp.color = 0x4080C0;
        clear.params = cp;
        ChainNode lyr;
        LyricsParams lp;
        lp.blend = blend;
        lyr.params = lp;
        root.children = {clear, lyr};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(100000);
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        for (int i = 0; i < 4; ++i) vis.render(1.0f / 60.0f);
        const QImage img = vis.debugGrabRootSurface();
        if (!snap.isEmpty()) img.save(snap + QStringLiteral("/knoten_%1.png").arg(QLatin1String(name)));
        return img;
    };

    const QImage normal = image(0, "0_replace");
    std::vector<QPoint> inner;
    for (int y = 0; y < normal.height(); ++y)
        for (int x = 0; x < normal.width(); ++x)
            if (normal.pixel(x, y) == qRgb(255, 255, 255)) inner.emplace_back(x, y);
    REQUIRE(inner.size() > 300);
    int blackNormal = 0;
    for (int y = 0; y < normal.height(); ++y)
        for (int x = 0; x < normal.width(); ++x)
            if (normal.pixel(x, y) == qRgb(0, 0, 0)) ++blackNormal;
    REQUIRE(blackNormal > 100);  // the outline with Replace

    struct Case
    {
        int kind;
        const char* name;
        int r, g, b;
    };
    // Source white, coverage 1, over (64,128,192) — the same table as for the layer
    const Case cases[] = {
        {1, "1_additive", 255, 255, 255}, {2, "2_5050", 160, 192, 224},
        {3, "3_subtract", 0, 0, 0},       {4, "4_invert", 191, 127, 63},
        {5, "5_xor", 191, 127, 63},       {6, "6_multiply", 64, 128, 192},
        {7, "7_maximum", 255, 255, 255},  {8, "8_minimum", 64, 128, 192},
    };
    for (const Case& f : cases)
    {
        CAPTURE(f.name);
        const QImage img = image(f.kind, f.name);
        int wrongButton = 0;
        for (const QPoint& p : inner)
        {
            const QRgb c = img.pixel(p);
            if (std::abs(qRed(c) - f.r) > 2 || std::abs(qGreen(c) - f.g) > 2 ||
                std::abs(qBlue(c) - f.b) > 2)
                ++wrongButton;
        }
        CHECK(wrongButton == 0);
        CHECK(img.pixel(5, 5) == reason);  // unchanged outside the text
        if (f.kind >= 3)  // from Subtract on the outline stays normal: black ring
        {
            int black = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x)
                    if (img.pixel(x, y) == qRgb(0, 0, 0)) ++black;
            CHECK(black > 100);
        }
    }
    // a value beyond the list is clamped to the last mode, not turned into nonsense
    CHECK(image(99, "99_geklemmt") == image(8, "8_minimum"));

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S88: since ids are never reused (S87), the runtime of a node removed in the
// panel stayed around until the next load (textures, script
// hosts, a running video/camera feed). The render thread clears it away after
// the edit — and only it.
TEST_CASE("Runtimes S88: a removed node takes its runtime along; the others keep theirs")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:01.00]MMMM\n"));
    MultiEffectVisualizer::notifyPlayPosition(2000);

    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    clear.params = ClearParams{};
    ChainNode a;
    a.params = LyricsParams{};
    ChainNode list;  // the second Lyrics node is inside a list
    list.params = ListParams{};
    ChainNode b;
    b.params = LyricsParams{};
    list.children = {b};
    root.children = {clear, a, list};
    MultiEffectVisualizer vis;
    vis.setChain(std::move(root));
    vis.initialize();
    vis.resize(QSize(160, 120));
    QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 160, 120);
    vis.render(1.0f / 60.0f);
    vis.render(1.0f / 60.0f);

    const uint64_t idA = vis.chain().children[1].nodeId;
    const uint64_t idB = vis.chain().children[2].children[0].nodeId;
    REQUIRE(idA != 0);
    REQUIRE(idB != 0);
    REQUIRE(idA != idB);
    REQUIRE(vis.debugHasRuntime(idA));
    REQUIRE(vis.debugHasRuntime(idB));
    const std::size_t previous = vis.debugRuntimeCount();

    // Cross-check: an edit that removes nothing leaves all runtimes in place
    vis.recompileChain();
    vis.render(1.0f / 60.0f);
    CHECK(vis.debugRuntimeCount() == previous);
    CHECK(vis.debugHasRuntime(idA));

    // Remove node A (like the panel: change the tree, compile anew)
    vis.chain().children.erase(vis.chain().children.begin() + 1);
    vis.recompileChain();
    CHECK(vis.debugHasRuntime(idA));  // only the render thread clears it away
    vis.render(1.0f / 60.0f);
    CHECK_FALSE(vis.debugHasRuntime(idA));
    CHECK(vis.debugHasRuntime(idB));  // the one in the list stays
    CHECK(vis.debugRuntimeCount() == previous - 1);

    // a new node at the same position: new id, a fresh runtime of its own
    ChainNode fresh;
    fresh.params = LyricsParams{};
    vis.chain().children.insert(vis.chain().children.begin() + 1, fresh);
    vis.recompileChain();
    vis.render(1.0f / 60.0f);
    const uint64_t newId = vis.chain().children[1].nodeId;
    CHECK(newId != idA);
    CHECK(vis.debugHasRuntime(newId));
    CHECK_FALSE(vis.debugHasRuntime(idA));

    // remove the whole list: the runtime of the node in it goes too
    vis.chain().children.pop_back();
    vis.recompileChain();
    vis.render(1.0f / 60.0f);
    CHECK_FALSE(vis.debugHasRuntime(idB));
    CHECK(vis.debugHasRuntime(newId));

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S88: two leftovers of the trail. (1) It read the SAVED fields of the
// Lyrics node — with a script ("Karaoke Bounce") the old line was at
// the base position. (2) It did not know unsynchronized text; there the
// Lyrics node advances one line every N beats.
TEST_CASE("Lyrics Trail S88: follows the script values of the Lyrics node and knows unsynced text")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);

    struct Image
    {
        int bright = 0;
        double y = 0.0;
    };
    // The lines of the Lyrics node are dark, the trail draws in its own,
    // bright color — so bright pixels belong to the trail alone.
    const auto drawAt = [](LyricsParams lp, bool trailOn, int frames, int beatEvery) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        lp.fontHeight = -24;
        lp.outline = false;
        lp.previewLines = 0;
        lp.color = 0x202020;
        lp.colorNext = 0x202020;
        lyr.params = lp;
        ChainNode trail;
        LyricsTrailParams tp;
        tp.yShift = 0;
        tp.useOwnColor = true;
        tp.color = 0xFFFFFF;
        trail.params = tp;  // Hold time: default 300 ms
        trail.enabled = trailOn;
        root.children = {clear, lyr, trail};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(beatEvery);
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        for (int i = 0; i < frames; ++i) vis.render(1.0f / 60.0f);
        const QImage img = vis.debugGrabRootSurface();
        Image b;
        double sum = 0.0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (qGray(img.pixel(x, y)) > 200)
                {
                    ++b.bright;
                    sum += y;
                }
        if (b.bright > 0) b.y = sum / b.bright;
        return b;
    };

    // --- (1) script values: 100 ms after the line change
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM\n[00:13.00]IIII\n"));
    MultiEffectVisualizer::notifyPlayPosition(13100);
    LyricsParams simple;
    const Image bottom = drawAt(simple, true, 2, 100000);
    REQUIRE(bottom.bright > 0);
    CHECK(drawAt(simple, false, 2, 100000).bright == 0);  // Cross-check: only the trail is bright
    LyricsParams script;
    script.initCode = "yshift = -40;";  // the script raises the line by 40 % of the height
    const Image top = drawAt(script, true, 2, 100000);
    REQUIRE(top.bright > 0);
    CHECK(top.y < bottom.y - 60.0);  // 40 % of 240 px = 96 px — the trail goes along
    CHECK(top.bright == doctest::Approx(bottom.bright).epsilon(0.05));  // the same line

    // --- (2) unsynchronized: a beat on frame 0 advances from "MMMM" to "IIII"
    MultiEffectVisualizer::setLyrics(ly::readLrc("MMMM\nIIII\nIIII\n"));
    LyricsParams block;
    block.showSyncMark = false;
    block.beatsPerLine = 1;
    const Image old = drawAt(block, true, 2, 100000);
    CHECK(old.bright > 0);  // the line that just ended is there
    CHECK(old.bright == doctest::Approx(bottom.bright).epsilon(0.05));  // it is "MMMM"
    CHECK(old.y == doctest::Approx(bottom.y).epsilon(0.02));        // at the same position
    CHECK(drawAt(block, false, 2, 100000).bright == 0);
    // the hold time (300 ms = 18 frames) is over: nothing any more
    CHECK(drawAt(block, true, 30, 100000).bright == 0);
    // Cross-check: without advancing (beats per line 0) there is no change
    LyricsParams isSteady = block;
    isSteady.beatsPerLine = 0;
    CHECK(drawAt(isSteady, true, 2, 100000).bright == 0);
    // the mark "(not synced)" shifts the line — the trail takes it into account
    LyricsParams marker = block;
    marker.showSyncMark = true;
    marker.vAlign = 0;  // top: every row above it pushes downward
    LyricsParams withoutMarker = marker;
    withoutMarker.showSyncMark = false;
    CHECK(drawAt(marker, true, 2, 100000).y > drawAt(withoutMarker, true, 2, 100000).y + 5.0);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// Patrik's request S87: the trail in an Effect List that keeps its image —
// Blitter Feedback pulls the old line to the back (toward the image center, smaller),
// Fadeout makes it fade away. Exactly this list is in
// asset/effectchain/20261001.mix.lvfx2.
//
// Tuned on rendered images: `scale` 33 is too slow — the line
// then moves less than one pixel per frame, the Fadeout eats its
// front edge faster than it advances, and it shrinks to a
// stroke. 35 carries it away visibly. An additional blur does not help: without
// `roundUp` it wipes out thin strokes, with `roundUp` a gray haze remains.
TEST_CASE("Lyrics Trail S87: in a list with feedback the line drifts away to the back")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setLyrics(
        ly::readLrc("[00:10.00]MMMM MMMM MMMM\n[00:13.00]IIII\n[00:30.00]ende\n"));

    const QJsonObject list = QJsonDocument::fromJson(R"({
        "type": "list", "name": "Lyrics Trail", "enabled": true,
        "clearEveryFrame": false, "blendIn": 0, "blendOut": 4,
        "inAdjustAlpha": 128, "outAdjustAlpha": 128,
        "bufferIn": 0, "bufferOut": 0, "bufferInInvert": false, "bufferOutInvert": false,
        "onBeatRender": false, "onBeatFrames": 1, "useCode": false,
        "initCode": "", "frameCode": "",
        "children": [
            {"type": "blitterFeedback", "name": "Drift back", "enabled": true,
             "scale": 35, "scale2": 35, "onBeat": false, "blend": false, "subpixel": true,
             "initCode": "", "frameCode": "", "beatCode": ""},
            {"type": "fadeout", "name": "Fadeout", "enabled": true, "fadeLen": 4, "color": 0,
             "initCode": "", "frameCode": "", "beatCode": ""},
            {"type": "lyricsTrail", "name": "Lyrics Trail", "enabled": true,
             "source": "", "holdMs": 120, "xShift": 0, "yShift": -7,
             "useOwnColor": false, "color": 16777215, "blend": 0,
             "initCode": "", "frameCode": "", "beatCode": ""}
        ]})").object();
    REQUIRE_FALSE(list.isEmpty());

    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    clear.params = ClearParams{};
    ChainNode lyr;
    LyricsParams lp;
    lp.previewLines = 0;
    lp.fontHeight = -28;
    lyr.params = lp;
    lyr.enabled = false;  // count only the trail, not the running line
    QStringList report;
    root.children = {clear, nodeFromJson(list, &report), lyr};
    CHECK(report.isEmpty());
    REQUIRE(root.children[1].children.size() == 3);
    REQUIRE(std::holds_alternative<LyricsTrailParams>(root.children[1].children[2].params));

    MultiEffectVisualizer vis;
    vis.setChain(std::move(root));
    vis.initialize();
    vis.resize(QSize(480, 270));
    QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 480, 270);

    struct Image
    {
        double sum = 0.0;  ///< Brightness over everything
        double y = 0.0;      ///< Center of gravity in y
    };
    const QString snapFile = qEnvironmentVariable("LUMIVIZ_TRAIL_SNAP");
    const auto imageAt = [&](int frame) {
        const QImage img = vis.debugGrabRootSurface();
        if (!snapFile.isEmpty()) img.save(snapFile + QStringLiteral("/trail_%1.png").arg(frame, 3, 10, QLatin1Char('0')));
        Image b;
        double weighted = 0.0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
            {
                const int g = qGray(img.pixel(x, y));
                b.sum += g;
                weighted += static_cast<double>(g) * y;
            }
        if (b.sum > 0.0) b.y = weighted / b.sum;
        return b;
    };

    // from 12.95 s in steps of 1/60 s; the line changes at 13.00 s (frame 3)
    std::vector<Image> images;
    for (int frame = 0; frame <= 120; ++frame)
    {
        MultiEffectVisualizer::notifyPlayPosition(12950 + frame * 1000 / 60);
        vis.render(1.0f / 60.0f);
        images.push_back(imageAt(frame));
    }
    CHECK(images[1].sum == 0.0);  // before the change: nothing
    const Image& fresh = images[8];  // during the hold time: the line is there
    const Image& later = images[40];  // 0.5 s after the hold time: it still lingers …
    const Image& end = images[120];
    CHECK(fresh.sum > 0.0);
    CHECK(later.sum > 0.0);
    CHECK(later.sum < fresh.sum);       // … but weaker
    CHECK(later.y < fresh.y - 3.0);         // and moved toward the image center (to the back)
    CHECK(end.sum < fresh.sum * 0.05);   // after 2 s it is gone

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

TEST_CASE("Lyrics S87: every bundled preset draws; the scripts do what they say")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    namespace np = lumi::multieffect::nodepresets;

    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:20.00]MMMM\n"));
    MultiEffectVisualizer::notifyPlayPosition(12000);

    const auto entries = np::list(QStringLiteral("lyrics"));
    REQUIRE(entries.size() >= 13);
    for (const np::Entry& e : entries)
    {
        CAPTURE(e.name.toStdString());
        EffectParams params = LyricsParams{};
        REQUIRE(np::load(e.path, QStringLiteral("lyrics"), params, nullptr));
        // the song slot is on the node — read it from the file as well
        QFile f(e.path);
        REQUIRE(f.open(QIODevice::ReadOnly));
        const std::string song = QJsonDocument::fromJson(f.readAll())
                                     .object()
                                     .value(QStringLiteral("node"))
                                     .toObject()
                                     .value(QStringLiteral("songCode"))
                                     .toString()
                                     .toStdString();

        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode lyr;
        lyr.params = params;
        lyr.songCode = song;
        root.children = {clear, lyr};

        std::set<std::uint32_t> colors;
        std::set<int> xs, ys, placements;
        MultiEffectVisualizer::setParamObserver(
            [&](const ChainNode&, const EffectParams& copy) {
                if (const auto* lp = std::get_if<LyricsParams>(&copy))
                {
                    colors.insert(lp->color);
                    xs.insert(lp->xShift);
                    ys.insert(lp->yShift);
                    placements.insert(lp->vAlign);
                }
            });
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        vis.setBeatPeriodOverride(2);  // every second frame a beat
        for (int i = 0; i < 80; ++i) vis.render(1.0f / 60.0f);
        MultiEffectVisualizer::setParamObserver({});

        // (1) there is text in the image
        const QImage img = vis.debugGrabRootSurface();
        int bright = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (qGray(img.pixel(x, y)) > 90) ++bright;
        CHECK(bright > 50);

        // (2) the moving variants really move something
        if (e.name == QLatin1String("Karaoke Beat Colours"))
        {
            CHECK(colors.size() > 5);  // a new color per beat
        }
        else if (e.name == QLatin1String("Karaoke Song Colours"))
        {
            CHECK(colors.size() == 1);  // one color per song, no change during the run
            CHECK(*colors.begin() != 0xFFFFFFu);
        }
        else if (e.name == QLatin1String("Karaoke Bounce"))
        {
            CHECK(xs.size() > 1);
            CHECK(ys.size() > 1);
            CHECK(*xs.begin() >= -2);
            CHECK(*xs.rbegin() <= 2);
            CHECK(*ys.begin() >= -9);
            CHECK(*ys.rbegin() <= -6);
        }
        else if (e.name == QLatin1String("Karaoke Flip"))
        {
            CHECK(placements == std::set<int>{0, 2});  // bottom and top, never the middle
        }
    }
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

TEST_CASE("Modulation F4d: LFO rate in beats — on the beat; in phase; follows the tempo")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // Bloom.intensity (control 1, range 0..8), depth 0.1 -> swing +-0.8.
    // Fixed beat every `period` frames at 60 fps; read after `frames`.
    const auto value = [](ModSource q, double beats, int period, int frames) {
        ChainNode leaf;
        leaf.params = BloomParams{};
        FieldModulation m = mod("intensity", q, 0.1, 7.0);  // rateHz rests while beat-synced
        m.rateBeats = beats;
        leaf.mods = {m};
        ChainNode root;
        root.params = ListParams{};
        root.children.push_back(std::move(leaf));
        std::optional<EffectParams> seen;
        MultiEffectVisualizer::setParamObserver(
            [&](const ChainNode&, const EffectParams& copy) {
                if (std::holds_alternative<BloomParams>(copy)) seen = copy;
            });
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.setBeatPeriodOverride(period);
        vis.initialize();
        vis.resize(QSize(kSize, kSize));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
        for (int i = 0; i < frames; ++i) vis.render(1.0f / 60.0f);
        MultiEffectVisualizer::setParamObserver({});
        return seen ? static_cast<double>(std::get<BloomParams>(*seen).intensity)
                       : -1.0;
    };
    // Beat every 30 frames (120 BPM = the initial value of the beat clock). After 16
    // frames the clock is at half a beat.
    CHECK(value(ModSource::LfoSawtooth, 1.0, 30, 16) == doctest::Approx(1.0).epsilon(1e-4));
    CHECK(value(ModSource::LfoTriangle, 1.0, 30, 16) == doctest::Approx(1.8).epsilon(1e-4));
    CHECK(value(ModSource::LfoSawtooth, 2.0, 30, 16) == doctest::Approx(0.6).epsilon(1e-4));
    // the oscillation begins on the beat: sawtooth at the very bottom
    CHECK(value(ModSource::LfoSawtooth, 1.0, 30, 31) == doctest::Approx(0.2).epsilon(1e-4));
    // Square over two beats: first beat up, second down
    CHECK(value(ModSource::LfoSquare, 2.0, 30, 16) == doctest::Approx(1.8).epsilon(1e-4));
    CHECK(value(ModSource::LfoSquare, 2.0, 30, 46) == doctest::Approx(0.2).epsilon(1e-4));
    // different tempo (beat every 20 frames): after a few beats the clock has learned
    // the distance — half a beat after the seventh beat is the middle again
    CHECK(value(ModSource::LfoSawtooth, 1.0, 20, 20 * 7 + 11) ==
          doctest::Approx(1.0).epsilon(0.03));
    // Cross-check: without beat sync (rateBeats 0) the same LFO runs freely at 7 Hz
    CHECK(value(ModSource::LfoSawtooth, 0.0, 30, 16) != doctest::Approx(1.0).epsilon(1e-3));

    // File: rateBeats is stored too and is missing if the LFO runs freely
    ChainNode n;
    n.params = BloomParams{};
    FieldModulation m = mod("intensity", ModSource::LfoSine, 0.1, 2.0);
    m.rateBeats = 4.0;
    n.mods = {m, mod("radius", ModSource::LfoSine, 0.1, 2.0)};
    ChainNode root;
    root.params = ListParams{};
    root.children = {n};
    QStringList report;
    const ChainNode loaded = chainFromJson(chainToJson(root), &report);
    REQUIRE(loaded.children.size() == 1);
    REQUIRE(loaded.children[0].mods.size() == 2);
    CHECK(loaded.children[0].mods[0].rateBeats == doctest::Approx(4.0));
    CHECK(loaded.children[0].mods[1].rateBeats == doctest::Approx(0.0));
}

TEST_CASE("Modulation F4b: color fields — brightness; hue; channel")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // Square LFO with rate 0 is fixed at +1: change = depth
    const auto color = [](std::uint32_t start, ModTarget target, double depth) {
        ClearParams c;
        c.color = start;
        ChainNode n;
        n.params = c;
        FieldModulation m = mod("color", ModSource::LfoSquare, depth);
        m.target = target;
        n.mods = {m};
        const auto k = runNode(n);
        REQUIRE(k.has_value());
        return static_cast<std::uint32_t>(std::get<ClearParams>(*k).color);
    };
    const auto channel = [](std::uint32_t c, int k) {
        return static_cast<int>((c >> (16 - 8 * k)) & 0xFF);
    };
    // Channel: only this one moves, clamped
    CHECK(color(0x804020, ModTarget::Red, 0.25) == 0xC04020);
    CHECK(color(0x804020, ModTarget::Blue, 2.0) == 0x8040FF);
    CHECK(color(0x804020, ModTarget::Green, -1.0) == 0x800020);
    // Hue: a third of a turn makes red into green, a whole one changes nothing
    const std::uint32_t green = color(0xFF0000, ModTarget::Hue, 1.0 / 3.0);
    CHECK(channel(green, 1) == 255);
    CHECK(channel(green, 0) <= 1);
    CHECK(channel(green, 2) <= 1);
    // Brightness: bright up to the limit, the ratio of the channels stays
    const std::uint32_t bright = color(0x804020, ModTarget::Brightness, 1.0);
    CHECK(channel(bright, 0) == 255);
    CHECK(channel(bright, 1) == doctest::Approx(128).epsilon(0.02));
    CHECK(channel(bright, 2) == doctest::Approx(64).epsilon(0.04));
    CHECK(color(0x804020, ModTarget::Brightness, -1.0) == 0x000000);
    // `Value` on a color field counts as brightness
    CHECK(color(0x804020, ModTarget::Value, -1.0) == 0x000000);
    // Cross-check: depth 0 leaves the color bit-exact
    CHECK(color(0x804021, ModTarget::Brightness, 0.0) == 0x804021);
    CHECK(color(0x804021, ModTarget::Hue, 0.0) == 0x804021);

    // File: the target is stored too, on numeric fields it is not written
    ChainNode n;
    n.params = ClearParams{};
    FieldModulation m = mod("color", ModSource::Bass, 0.5);
    m.target = ModTarget::Hue;
    n.mods = {m};
    ChainNode root;
    root.params = ListParams{};
    root.children = {n};
    const QJsonObject json = chainToJson(root);
    QStringList report;
    const ChainNode loaded = chainFromJson(json, &report);
    REQUIRE(loaded.children.size() == 1);
    REQUIRE(loaded.children[0].mods.size() == 1);
    CHECK(loaded.children[0].mods[0].target == ModTarget::Hue);
}

TEST_CASE("Field control S86: Text and AVI carry a parameter script")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // Text: a live field follows the frame slot, the placement (rasterizes anew) only Init/Beat (E3)
    TextParams t;
    t.text = "EINS;ZWEI";
    t.xShift = 5;
    t.initCode = "yshift = 12;";
    t.frameCode = "normspeed = 33; xshift = xshift + 1;";
    EffectParams p = t;
    const auto k = run(p, p.index());
    REQUIRE(k.has_value());
    const auto& kt = std::get<TextParams>(*k);
    CHECK(kt.normSpeed == 33);
    CHECK(kt.yShift == 12);  // accepted from Init
    CHECK(kt.xShift == 6);   // frame 1 (fresh) accepted, frame 2 discarded

    // File: the scripts are stored too
    AviParams a;
    a.frameCode = "persist = 3;";
    ChainNode n;
    n.params = a;
    ChainNode n2;
    n2.params = t;
    ChainNode root;
    root.params = ListParams{};
    root.children = {n, n2};
    QStringList report;
    const ChainNode loaded = chainFromJson(chainToJson(root), &report);
    REQUIRE(loaded.children.size() == 2);
    CHECK(std::get<AviParams>(loaded.children[0].params).frameCode == "persist = 3;");
    CHECK(std::get<TextParams>(loaded.children[1].params).initCode == "yshift = 12;");
}

TEST_CASE("Field control S86: Dynamic Movement — blend stays a free script variable")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // 18 presets of the collection have a variable of their own named
    // `blend` in Dynamic Movement scripts. It must not toggle the switch "Blend"; `wrap`,
    // by contrast, is a field and follows the script.
    DynamicMovementParams dm;
    dm.blend = false;
    dm.wrap = false;
    dm.frameCode = "blend = 1; wrap = 1;";
    EffectParams p = dm;
    const auto k = run(p, p.index());
    REQUIRE(k.has_value());
    CHECK(std::get<DynamicMovementParams>(*k).blend == false);
    CHECK(std::get<DynamicMovementParams>(*k).wrap == true);
}

TEST_CASE("Field control S86: SuperScope — pointcount passes on to n and n stays the master")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // The point script counts its runs in reg20; a Bloom script after it
    // reads the counter of the frame into a field (radius 1..32).
    const auto points = [](const std::string& init, const std::string& frame) {
        SuperScopeParams sp;
        sp.pointCount = 8;
        sp.initCode = init;
        sp.frameCode = "reg20 = 0; " + frame;
        sp.pointCode = "reg20 = reg20 + 1; x = i; y = 0;";
        ChainNode scope;
        scope.params = sp;
        BloomParams b;
        b.frameCode = "radius = reg20;";
        ChainNode probe;
        probe.params = b;
        ChainNode root;
        root.params = ListParams{};
        root.children.push_back(scope);
        root.children.push_back(probe);
        std::optional<EffectParams> seen;
        MultiEffectVisualizer::setParamObserver(
            [&](const ChainNode&, const EffectParams& copy) {
                if (std::holds_alternative<BloomParams>(copy)) seen = copy;
            });
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.initialize();
        vis.resize(QSize(kSize, kSize));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
        for (int i = 0; i < 3; ++i) vis.render(1.0f / 60.0f);
        MultiEffectVisualizer::setParamObserver({});
        return seen ? std::get<BloomParams>(*seen).radius : -1;
    };
    CHECK(points("", "") == 8);                    // Control
    CHECK(points("n = 5;", "") == 5);              // n from Init (AVS)
    CHECK(points("", "pointcount = 12;") == 12);   // the field name takes effect
    CHECK(points("pointcount = 12;", "n = 6;") == 6);  // n has the last word
}

TEST_CASE("Field control S86: selection field without a known range stays when a script is running")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // Clear.blend is in the table with 0..0 (the list is created in the panel). Until
    // S86 reading back clamped every such field to 0 as soon as the node
    // carried any script (for the list: blendOut = Ignore = no image).
    ClearParams c;
    c.blend = 2;
    c.frameCode = "zz = 1;";
    EffectParams p = c;
    const auto k = run(p, p.index());
    REQUIRE(k.has_value());
    CHECK(std::get<ClearParams>(*k).blend == 2);
    // … and can still be set by script
    c.frameCode = "blend = 3;";
    p = c;
    const auto k2 = run(p, p.index());
    REQUIRE(k2.has_value());
    CHECK(std::get<ClearParams>(*k2).blend == 3);
}

TEST_CASE("Field control S86: Effect List — fields by list code; alphas after r_list")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    const auto list = [](const std::string& frame) {
        ListParams lp;
        lp.useCode = true;
        lp.frameCode = frame;
        EffectParams p = lp;
        // Root and leaf are both lists — only the leaf carries code
        const auto k = run(p, p.index());
        REQUIRE(k.has_value());
        return std::get<ListParams>(*k);
    };
    // the field name 0..255 takes effect as long as alphain is untouched
    CHECK(list("inadjustalpha = 200; bufferout = 3; onbeatframes = 7;").inAdjustAlpha == 200);
    CHECK(list("inadjustalpha = 200; bufferout = 3; onbeatframes = 7;").bufferOut == 3);
    CHECK(list("inadjustalpha = 200; bufferout = 3; onbeatframes = 7;").onBeatFrames == 7);
    // alphain (0..1) wins, truncated like (int)(alphain*255)
    CHECK(list("inadjustalpha = 200; alphain = 0.5;").inAdjustAlpha == 127);
    // untouched: control value
    CHECK(list("zz = 1;").outAdjustAlpha == 128);
}

TEST_CASE("Effect List S86: alphain/alphaout come from the control every frame (r_list:404)")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // The script keeps updating alphaout and mirrors the value it sees to
    // reg10. AVS presets alphaout anew every frame: after any number of
    // frames it is 128/255 * 0.5 — not (0.5)^n.
    ListParams lp;
    lp.useCode = true;
    lp.frameCode = "reg10 = alphaout; alphaout = alphaout * 0.5;";
    ChainNode list;
    list.params = lp;
    ChainNode probe;  // reads reg10 into a field via a parameter script
    BloomParams b;
    b.frameCode = "threshold = reg10;";
    probe.params = b;
    ChainNode root;
    root.params = ListParams{};
    root.children.push_back(list);
    root.children.push_back(probe);

    std::optional<EffectParams> seen;
    MultiEffectVisualizer::setParamObserver(
        [&](const ChainNode&, const EffectParams& copy) {
            if (std::holds_alternative<BloomParams>(copy)) seen = copy;
        });
    MultiEffectVisualizer vis;
    vis.setChain(std::move(root));
    vis.initialize();
    vis.resize(QSize(kSize, kSize));
    QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
    for (int i = 0; i < 4; ++i) vis.render(1.0f / 60.0f);
    REQUIRE(seen.has_value());
    CHECK(std::get<BloomParams>(*seen).threshold == doctest::Approx(128.0 / 255.0));

    // With modulation the script sees the modulated value (E5)
    vis.chain().children[0].mods = {mod("outAdjustAlpha", ModSource::LfoSquare, 0.25)};
    vis.recompileChain();
    for (int i = 0; i < 2; ++i) vis.render(1.0f / 60.0f);
    MultiEffectVisualizer::setParamObserver({});
    CHECK(std::get<BloomParams>(*seen).threshold == doctest::Approx(191.0 / 255.0));
}

TEST_CASE("Field control F2b: a control does not recompile — the script state stays")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // Fractal 2D counts frames in its script and writes the count to `power`.
    // Until S85 every control value was in the compile snapshot: a control
    // rebuilt the host, Init ran again, the counter started at 0.
    Fractal2DParams fr;
    fr.initCode = "k = 0;";
    fr.frameCode = "k = k + 1; power = 1 + k;";
    ChainNode root;
    root.params = ListParams{};
    ChainNode leaf;
    leaf.params = fr;
    root.children.push_back(std::move(leaf));

    std::optional<EffectParams> seen;
    MultiEffectVisualizer::setParamObserver(
        [&](const ChainNode&, const EffectParams& copy) { seen = copy; });
    MultiEffectVisualizer vis;
    vis.setChain(std::move(root));
    vis.initialize();
    vis.resize(QSize(kSize, kSize));
    QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
    vis.render(1.0f / 60.0f);
    vis.render(1.0f / 60.0f);
    REQUIRE(seen.has_value());
    CHECK(std::get<Fractal2DParams>(*seen).power == doctest::Approx(3.0));

    // Move a control as the panel does: change the value + recompileChain
    std::get<Fractal2DParams>(vis.chain().children[0].params).colorScale = 7.5f;
    vis.recompileChain();
    vis.render(1.0f / 60.0f);
    MultiEffectVisualizer::setParamObserver({});
    const auto& k = std::get<Fractal2DParams>(*seen);
    CHECK(k.power == doctest::Approx(4.0));         // The counter kept running (no Init)
    CHECK(k.colorScale == doctest::Approx(7.5));    // the moved control takes effect
}

TEST_CASE("Field control F2: structure field does not follow the frame slot (E3) but the live field does")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // Mesh Warp: gridx is structure (rebuild the mesh), mixamount is live.
    MeshWarpParams mw;
    mw.gridX = 16;
    mw.mixAmount = 0.1;
    mw.frameCode = "gridx = gridx + 1; mixamount = mixamount + 0.1;";
    EffectParams p = mw;
    const auto copy = run(p, p.index());
    REQUIRE(copy.has_value());
    const auto& k = std::get<MeshWarpParams>(*copy);
    // Frame 1 is fresh (Init frame): the change is accepted. Frame 2
    // without a beat: discarded — it stays at 17, not 18.
    CHECK(k.gridX == 17);
    CHECK(k.mixAmount == doctest::Approx(0.3));  // Cross-check: live follows every frame
}
