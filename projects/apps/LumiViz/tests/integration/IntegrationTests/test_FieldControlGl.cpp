/**
 ****************************************************************************************
 * @file   test_FeldSteuerungGl.cpp
 * @brief  Block F, Stufe F2: jedes Tabellenfeld wirkt per Parameter-Skript
 *
 * @details
 * `test_ScriptVariablesGl` weist nach, DASS ein Name gebunden ist. Dieser Test
 * weist die WIRKUNG nach: ein Frame-Skript setzt jedes Live-Feld eines Knotens
 * auf einen Gegenwert — und die Frame-Kopie, die der Renderer als `params`
 * bekommt, traegt genau diesen Wert (Typpflege inklusive). Dazu die
 * Strukturregel E3: ein Strukturfeld folgt dem Frame-Slot nicht (Gegenprobe:
 * ein Live-Feld mit demselben Skript tut es).
 *
 * Gesehen wird die Kopie ueber `MultiEffectVisualizer::setzeParamBeobachter`.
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

/// Zulaessiger Wert ungleich der Vorgabe (wie test_FieldBindings); NaN = keiner.
double counterValue(const ft::Field& f, double defaultValue)
{
    switch (f.art)
    {
    case ft::Art::Switch:
        return defaultValue >= 0.5 ? 0.0 : 1.0;
    case ft::Art::Enumeration:
        if (f.hi <= f.lo) return std::nan("");
        return defaultValue == f.lo ? f.hi : f.lo;
    case ft::Art::Integer:
    case ft::Art::Decimal:
    {
        double v = std::isnan(f.lo) ? defaultValue + 1.0 : f.lo + (f.hi - f.lo) * 0.37;
        if (f.art == ft::Art::Integer) v = std::round(v);
        if (v == defaultValue) v = std::isnan(f.hi) ? defaultValue + 2.0 : (v == f.hi ? f.lo : f.hi);
        return v;
    }
    case ft::Art::Color:
        return static_cast<double>(0x336699);  // r=0.2, g=0.4, b=0.6
    }
    return std::nan("");
}

/// Skript in den Frame-Slot (ersatzweise Init), je nachdem was der Typ hat.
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

/// Zwei Frames rendern; liefert die letzte gesteuerte Frame-Kopie des Blatts.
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
/// Jedes Live-Feld der Typen, die `nimmt` annimmt, per Frame-Skript setzen und
/// in der Frame-Kopie wiederfinden. Liefert (Typen, Felder).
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
            // F2b: Renderer-eigene Namen (Punkt-Ausgabe, feste Eingabe) sind
            // bewusst nicht per Frame-Skript steuerbar
            if (ft::rendererOwned(type->typeKey, f.name)) continue;
            const double v = counterValue(f, f.read(p));
            if (std::isnan(v)) continue;
            const std::string n(f.name);
            if (f.art == ft::Art::Color)
                code += n + "_r=0.2; " + n + "_g=0.4; " + n + "_b=0.6; ";
            else
                code += n + "=" + number(v) + "; ";
            target.emplace_back(&f, v);
        }
        if (target.empty() || !setScript(p, code)) continue;
        // Effect List (S86): ihr Code laeuft nur mit „Use list code"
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
    CHECK(types > 45);   // Schutz gegen einen Test, der still nichts prueft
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
    // alle Module mit eigenem Skript-Host (S86: + SuperScope, Effect List,
    // Dynamic Movement, Host Switcher; S121: + Shape, XY Scope)
    CHECK(types == 25);
    CHECK(fields > 120);
}

namespace
{
/// F4: einen Knoten (mit Modulationen) zwei Frames laufen lassen; liefert die
/// letzte gesehene Frame-Kopie.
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
    // Rechteck-LFO mit Rate 0 steht fest auf +1: Wert = Regler + Tiefe * Spanne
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
    CHECK(b.intensity == doctest::Approx(1.0 + 0.1 * 8.0));  // Spanne = Bereich 0..8
    CHECK(b.radius == 4);                                     // 8 - 3.1 = 4.9 -> abgeschnitten (E6)
    CHECK(b.threshold == doctest::Approx(1.0));               // geklemmt auf hi
    CHECK(b.vignetteStrength == doctest::Approx(defaultValue.vignetteStrength));  // Tiefe 0
    CHECK(b.post == defaultValue.post);                            // Schalter: nicht modulierbar

    // Gegenprobe: Knotenschalter aus bzw. Haekchen aus -> Reglerwert. Ein
    // wirkungsloses Frame-Skript sorgt fuer die Frame-Kopie, die wir sehen.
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
    CHECK(e.intensity == doctest::Approx(0.5));          // Skript ueberschreibt
    CHECK(e.threshold == doctest::Approx(0.25));         // Modulation ohne Skript-Eingriff
    CHECK(e.vignetteStrength == doctest::Approx(0.25));  // Skript sah den modulierten Wert
}

TEST_CASE("Modulation F4: LFOs run on the sim clock and random is the same per preset")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // Saege 15 Hz, zwei Frames zu 1/60 s: Phase 0.5 -> Wert 0 -> Reglerwert.
    // Sinus 15 Hz: Phase 0.5 -> sin(pi) = 0 ebenso; Dreieck: 3 - 4*0.5 = 1.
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
    // Zufall: deterministisch (gleiche Saat je Knoten und Feld) und bewegt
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
    // Rechteck-LFO mit Rate 0 steht fest auf +1: Wert = Regler + Tiefe * Spanne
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
    CHECK(s.pointCount == 665);                           // 256 + 409.5 -> abgeschnitten (E6)
    CHECK(s.lineWidth == doctest::Approx(2.0 + 0.5 * 19.0));
    CHECK(s.dotSize == doctest::Approx(1.0));             // geklemmt auf lo
    CHECK(s.colorCycleFrames == sv.colorCycleFrames);     // Tiefe 0
    CHECK(s.renderMode == sv.renderMode);                 // Aufzaehlung: nicht modulierbar

    // Effect List als Kind der Wurzel: die Wurzel selbst traegt keine Modulation
    ChainNode list;
    list.params = ListParams{};  // in/outAdjustAlpha 128 (0..255), onBeatFrames 1 (1..200)
    list.mods = {mod("inAdjustAlpha", ModSource::LfoSquare, 0.25),
                  mod("outAdjustAlpha", ModSource::LfoSquare, -1.0),
                  mod("bufferOut", ModSource::LfoSquare, 0.5),
                  mod("onBeatFrames", ModSource::LfoSquare, 0.0)};
    const auto kl = runNode(list);
    REQUIRE(kl.has_value());
    const auto& l = std::get<ListParams>(*kl);
    CHECK(l.inAdjustAlpha == 191);   // 128 + 63.75 -> abgeschnitten
    CHECK(l.outAdjustAlpha == 0);    // geklemmt auf lo
    CHECK(l.bufferOut == 3);         // 0 + 3.5 -> abgeschnitten
    CHECK(l.onBeatFrames == 1);      // Tiefe 0

    // Gegenprobe: Knotenschalter aus -> keine Kopie, der Renderer laeuft auf
    // den Reglerwerten (ohne Traeger gibt es die Kopie nur bei Modulation)
    ChainNode out = scope;
    out.modsActive = false;
    CHECK(!runNode(out).has_value());

    // Teil 2: Text, AVI, Dynamic Movement, Debug Bars
    ChainNode text;
    text.params = TextParams{};
    text.mods = {mod("normSpeed", ModSource::LfoSquare, 0.1),      // 1..600
                 mod("fontHeight", ModSource::LfoSquare, 0.5)};    // Struktur: zu
    const TextParams tv{};
    const auto kt = runNode(text);
    REQUIRE(kt.has_value());
    CHECK(std::get<TextParams>(*kt).normSpeed ==
          std::min(600, static_cast<int>(tv.normSpeed + 0.1 * 599.0)));
    CHECK(std::get<TextParams>(*kt).fontHeight == tv.fontHeight);

    ChainNode dm;
    dm.params = DynamicMovementParams{};
    dm.mods = {mod("buffern", ModSource::LfoSquare, 0.5),          // 0..8
               mod("xres", ModSource::LfoSquare, 0.5)};            // Struktur: zu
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

    // Offen sind genau diese Typen ohne Traeger; Host Switcher und Render
    // Scale laufen vor dem Frame und bleiben zu, Movement hat kein Zahlfeld
    std::set<std::string_view> open;
    for (const ft::Type* t : ft::all())
    {
        if (t->carrier != ft::Carrier::None) continue;
        for (const ft::Field& f : t->fields)
            if (ft::canModulate(*t, f)) open.insert(t->typeKey);
    }
    CHECK(open == std::set<std::string_view>{"debugBars"});

    // Host Switcher: laeuft vorab in runHostSwitchers mit eigener Kopie
    ChainNode sw;
    sw.params = HostSwitcherParams{};  // intervalSeconds 0..3600
    sw.mods = {mod("intervalSeconds", ModSource::LfoSquare, 0.01)};
    HostSwitcherParams hv;
    std::get<HostSwitcherParams>(sw.params).frameCode = "zz = 1;";  // Beobachter laeuft mit Skript
    const auto kw = runNode(sw);
    REQUIRE(kw.has_value());
    CHECK(std::get<HostSwitcherParams>(*kw).intervalSeconds ==
          doctest::Approx(hv.intervalSeconds + 36.0));
}

// S86 (Befund Patrik): beim Ziehen am Fensterrand brach der Blur-Nachzug ab und
// der Text flackerte — jeder Groessenwechsel verwarf den Bildspeicher der Liste.
// Jetzt wird das Bild in die neue Groesse uebernommen (wie AVS „reuse image on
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
        CHECK(maxChroma == 0);  // weisse Kette: nirgends Farbe
        return luma;
    };
    // Nachzug aufbauen, dann in kleinen Schritten die Groesse aendern: das
    // Bild bleibt hell. Vor S86 fiel es bei jedem Schritt auf rund ein Viertel.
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
    // kein Titel: die Vorlage ergibt ein leeres Wort — es wird nichts gezeichnet
    MultiEffectVisualizer::notifySongChanged(tt::SongTags{});
    CHECK(bright("[{artist} - ]{title}") == 0);
    // fester Text zeichnet unabhaengig davon
    const int fixed = bright("MMMM");
    CHECK(fixed > 20);

    tt::SongTags t;
    t.title = "MMMM";
    MultiEffectVisualizer::notifySongChanged(t);
    // dieselben Glyphen wie der feste Text
    CHECK(bright("[{artist} - ]{title}") == fixed);
    // mit Interpret wird die Zeile laenger
    t.artist = "MM";
    MultiEffectVisualizer::notifySongChanged(t);
    CHECK(bright("[{artist} - ]{title}") > fixed);

    MultiEffectVisualizer::notifySongChanged(tt::SongTags{});  // Zustand zuruecksetzen
}

TEST_CASE("Lyrics S86: current line at the playback position; preview; unsynced block")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    // Zeile 1 ist schmal („I"), Zeile 2 breit — die Zahl heller Pixel verraet,
    // welche Zeile in der Farbe der laufenden Zeile (weiss) gezeichnet ist.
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
    lp.colorNext = 0x202020;  // Vorschau dunkel: zaehlt nicht als hell

    MultiEffectVisualizer::notifyPlayState(false);  // Position steht (keine Wanduhr im Test)
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    CHECK(bright(lp) == 0);  // kein Songtext: nichts

    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]I\n[00:20.00]MMMMMMMM\n"));
    MultiEffectVisualizer::notifyPlayPosition(5000);
    CHECK(bright(lp) == 0);  // vor der ersten Zeile
    MultiEffectVisualizer::notifyPlayPosition(12000);
    const int narrow = bright(lp);
    CHECK(narrow > 0);
    MultiEffectVisualizer::notifyPlayPosition(25000);
    const int wide = bright(lp);
    CHECK(wide > narrow * 3);  // die zweite Zeile laeuft

    // Versatz: +9000 ms laesst die zweite Zeile schon bei 12 s erscheinen
    MultiEffectVisualizer::notifyPlayPosition(12000);
    lp.offsetMs = 9000;
    CHECK(bright(lp) == wide);
    lp.offsetMs = 0;
    // S88: derselbe Versatz nur fuer den laufenden Titel — gleicher Sinn, und
    // er zaehlt zum Feld des Knotens dazu
    CHECK(bright(lp) == narrow);  // Gegenprobe: ohne Versatz die erste Zeile
    MultiEffectVisualizer::setLyricsTitleOffset(9000);
    CHECK(bright(lp) == wide);
    lp.offsetMs = -9000;  // Knoten und Titel heben sich auf
    CHECK(bright(lp) == narrow);
    lp.offsetMs = 0;
    MultiEffectVisualizer::setLyricsTitleOffset(0);

    // Vorschau: die naechste Zeile steht (dunkel) dabei — hell bleibt nur die laufende
    lp.previewLines = 1;
    CHECK(bright(lp) == doctest::Approx(narrow).epsilon(0.05));
    lp.colorNext = 0xFFFFFF;  // Gegenprobe: helle Vorschau zaehlt mit
    CHECK(bright(lp) > narrow * 3);
    lp.previewLines = 0;
    lp.colorNext = 0x202020;

    // Wort fuer Wort: nur die gesungenen Worte tragen die Farbe der Zeile
    MultiEffectVisualizer::setLyrics(
        ly::readLrc("[00:10.00]MMMM <00:14.00>MMMM\n"));
    MultiEffectVisualizer::notifyPlayPosition(12000);
    const int half = bright(lp);
    MultiEffectVisualizer::notifyPlayPosition(15000);
    const int whole = bright(lp);
    CHECK(half > 0);
    CHECK(whole > half * 1.6);

    // S87 (Befund Patrik): dieselbe Zeile zweimal hintereinander — gegen Ende
    // des ersten Durchgangs blendet sie zur Vorschau-Farbe, mit der zweiten
    // Zeitmarke ist sie wieder voll da. Eine ANDERE Folgezeile blendet nicht.
    MultiEffectVisualizer::setLyrics(
        ly::readLrc("[00:10.00]MMMM\n[00:13.00]MMMM\n[00:16.00]IIII\n"));
    MultiEffectVisualizer::notifyPlayPosition(11000);
    const int full = bright(lp);
    CHECK(full > 0);
    MultiEffectVisualizer::notifyPlayPosition(12990);  // 10 ms vor der Wiederholung
    CHECK(bright(lp) == 0);                              // ausgeblendet (Vorschau-Farbe ist dunkel)
    MultiEffectVisualizer::notifyPlayPosition(12700);  // mitten in der Blende
    CHECK(bright(lp) < full);
    MultiEffectVisualizer::notifyPlayPosition(13000);  // die Wiederholung setzt ein
    CHECK(bright(lp) == full);
    MultiEffectVisualizer::notifyPlayPosition(15990);  // danach folgt eine andere Zeile
    CHECK(bright(lp) == full);

    // Unsynchron: der Block steht — die Position spielt keine Rolle
    MultiEffectVisualizer::setLyrics(ly::readLrc("I\nMMMMMMMM\n"));
    lp.showSyncMark = false;
    MultiEffectVisualizer::notifyPlayPosition(0);
    const int block = bright(lp);
    MultiEffectVisualizer::notifyPlayPosition(999000);
    CHECK(bright(lp) == block);
    CHECK(block == doctest::Approx(narrow).epsilon(0.05));  // erste Zeile

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});  // Zustand zuruecksetzen
    MultiEffectVisualizer::notifyPlayPosition(0);
}

TEST_CASE("Lyrics Trail S87: the line that has just ended for the hold time at the position of the Lyrics node")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);

    // Helle Pixel und ihr Schwerpunkt in y — der Lyrics-Knoten selbst ist
    // ausgeschaltet (das Auge), der Trail leiht sich nur Schrift und Lage.
    struct Image
    {
        int bright = 0;
        double y = 0.0;
    };
    const auto drawAt = [](const LyricsTrailParams& tp, bool lyricsAn, bool trailAn,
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
        lyr.enabled = lyricsAn;
        ChainNode trail;
        trail.params = tp;
        trail.enabled = trailAn;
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
    LyricsTrailParams tp;  // Vorgaben: 300 ms, 8 % nach oben

    // die erste Zeile laeuft noch: nichts ist zu Ende
    MultiEffectVisualizer::notifyPlayPosition(12000);
    CHECK(drawAt(tp, false, true).bright == 0);
    // 100 ms nach dem Wechsel: die ALTE Zeile („MMMM", breit) steht da
    MultiEffectVisualizer::notifyPlayPosition(13100);
    const Image old = drawAt(tp, false, true);
    CHECK(old.bright > 0);
    // … und zwar oberhalb der Stelle, an der der Lyrics-Knoten zeichnet
    const Image fresh = drawAt(tp, true, false);  // nur Lyrics: die neue Zeile „IIII"
    REQUIRE(fresh.bright > 0);
    CHECK(old.bright > fresh.bright * 2);  // „MMMM" ist breiter als „IIII"
    CHECK(old.y < fresh.y - 10.0);     // 8 % von 240 px = 19 px hoeher
    // ohne Versatz steht sie genau dort, wo sie eben noch stand
    LyricsTrailParams without = tp;
    without.yShift = 0;
    CHECK(drawAt(without, false, true).y == doctest::Approx(fresh.y).epsilon(0.02));
    // die Haltezeit ist um: nichts mehr (das Verschwinden machen die Effekte danach)
    MultiEffectVisualizer::notifyPlayPosition(13500);
    CHECK(drawAt(tp, false, true).bright == 0);
    LyricsTrailParams longLength = tp;
    longLength.holdMs = 1000;
    CHECK(drawAt(longLength, false, true).bright == old.bright);

    // Bezug ueber den Namen: ein falscher Name findet keinen Lyrics-Knoten
    MultiEffectVisualizer::notifyPlayPosition(13100);
    LyricsTrailParams named = tp;
    named.source = "Karaoke";
    CHECK(drawAt(named, false, true).bright == 0);
    CHECK(drawAt(named, false, true, "Karaoke").bright == old.bright);

    // eigene Farbe statt der Zeilenfarbe
    LyricsTrailParams dark = tp;
    dark.useOwnColor = true;
    dark.color = 0x303030;
    CHECK(drawAt(dark, false, true).bright == 0);

    // unsynchroner Text hat keine Zeiten: der Trail zeichnet nichts
    MultiEffectVisualizer::setLyrics(ly::readLrc("MMMM\nIIII\n"));
    CHECK(drawAt(tp, false, true).bright == 0);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90, LB1 (docs/visuals/Lyrics_Block_Konzept.md): Befund per Test, bevor der
// Trail umgebaut wird. Eine Pause-Zeile (Zeit ohne Text) zwischen zwei
// Textzeilen — wie oft zeichnet der Trail die Zeile davor? Gezaehlt werden
// die Abschnitte zusammenhaengender Frames, in denen der Trail etwas zeichnet.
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
        lyr.enabled = false;  // nur der Trail zeichnet
        ChainNode trail;
        trail.params = LyricsTrailParams{};  // Haltezeit 300 ms
        root.children = {clear, lyr, trail};
        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
        int n = 0;
        bool wasFilling = false;
        // 12,5 s bis 17 s in Schritten von 1/60 s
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

    // Gegenprobe: ohne Pause ein Wechsel bei 13 s und einer bei 16 s
    CHECK(sections("[00:10.00]MMMM\n[00:13.00]MMMM IIII\n[00:16.00]IIII\n") == 2);
    // mit Pause: „MMMM" endet bei 13 s — einmal ist richtig
    const int withPause = sections("[00:10.00]MMMM\n[00:13.00]\n[00:16.00]IIII\n");
    MESSAGE("Trail sections with pause line: " << withPause);
    CHECK(withPause == 1);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S91 (Entscheid T2 a): das Feld Line am Lyrics Trail — einmal je gegangener
// Zeile; `line` ist die Zeile, die eben ging (die der Trail zeichnet).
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
        // synchron: vier Zeilen, die dritte ist eine Pause (Zeit ohne Text)
        MultiEffectVisualizer::setLyrics(
            ly::readLrc("[00:10.00]AAAA\n[00:13.00]BBBB\n[00:16.00]\n[00:19.00]CCCC\n"));
        LyricsTrailParams tp;
        tp.initCode = "n = 0;";
        tp.lineCode = "n = n + 1; xshift = line; yshift = -n;";
        tp.frameCode = "holdms = 100 + linecount;";  // linecount steht auch in Frame bereit
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp, tp));
        const auto to = [&](int fromMs, int toMs) {
            for (int ms = fromMs; ms <= toMs; ms += 1000 / 60)
            {
                MultiEffectVisualizer::notifyPlayPosition(ms);
                vis.render(1.0f / 60.0f);
            }
        };
        to(9500, 12000);  // die erste Zeile laeuft: noch ging keine — Line ruht
        CHECK(seen.xShift == 0);
        CHECK(seen.yShift == -8);
        CHECK(seen.holdMs == 104);
        to(12000, 14000);  // Zeile 1 ging
        CHECK(seen.xShift == 1);
        CHECK(seen.yShift == -1);
        to(14000, 17000);  // Zeile 2 ging (die Pause beginnt)
        CHECK(seen.xShift == 2);
        CHECK(seen.yShift == -2);
        to(17000, 20000);  // die Pause endet: nichts ging — Line laeuft nicht noch einmal
        CHECK(seen.xShift == 2);
        CHECK(seen.yShift == -2);
    }
    {
        // die beiden Beispiele aus dem Benutzerhandbuch (S90: kein ungeprueftes
        // Beispiel mehr ins Handbuch)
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
        to(12500, 14000);  // Zeile 1 ging: ungerade — volle Staerke
        CHECK(seen.blendStrength == 100);
        CHECK(seen.xShift >= -10);
        CHECK(seen.xShift <= 10);
        CHECK(seen.yShift <= -6);
        CHECK(seen.yShift >= -13);
        to(14000, 17000);  // Zeile 2 ging: gerade — halbe Staerke
        CHECK(seen.blendStrength == 50);
    }
    {
        // Gegenprobe: ein Skript ohne Feld Line (der Beobachter sieht nur
        // Knoten mit Skript) — der Versatz bleibt, wie er am Knoten steht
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
        // unsynchron: der Lyrics-Knoten rueckt per linetrigger; der Trail sieht,
        // welche Zeile er verlassen hat
        MultiEffectVisualizer::setLyrics(ly::readLrc("AAAA\nBBBB\nCCCC\n"));
        LyricsParams advances = lp;
        advances.frameCode = "linetrigger = b;";  // Beats auf Frame 0, 10, 20, …
        LyricsTrailParams tp;
        tp.lineCode = "xshift = line;";
        MultiEffectVisualizer vis;
        startUp(vis, chain(advances, tp));
        for (int i = 0; i < 5; ++i) vis.render(1.0f / 60.0f);
        CHECK(seen.xShift == 1);  // ein Beat: Zeile 1 ging
        for (int i = 0; i < 10; ++i) vis.render(1.0f / 60.0f);
        CHECK(seen.xShift == 2);  // zweiter Beat: Zeile 2 ging
    }

    MultiEffectVisualizer::setParamObserver({});
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90, LB1 (Zeilen-Puffer): der Trail legt das Bild auf, das STAND — nicht
// eine neu gezeichnete Fassung der alten Zeile. Sichtbar am Wort-Stand: das
// zweite Wort der ersten Zeile ist beim Zeilenwechsel noch nicht gesungen
// (dunkel); bis S89 zeichnete der Trail die ganze Zeile hell.
TEST_CASE("Lyrics Trail S90 LB1: the trail adopts the line image with word status and placement")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);

    struct Image
    {
        int bright = 0;     ///< helle Pixel im Band
        double y = 0.0;   ///< ihr Schwerpunkt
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
    // Ein Visualizer laeuft von `vonMs` in Schritten von 1/60 s bis `bisMs` —
    // der Lyrics-Knoten zeichnet die erste Zeile also wirklich, bevor sie endet.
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
            lp.colorNext = 0x202020;  // nicht Gesungenes dunkel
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
    // das zweite Wort beginnt erst NACH dem Zeilenende: es bleibt ungesungen
    const char* half = "[00:10.00]MMMM <00:14.00>MMMM\n[00:13.00]IIII\n";
    const char* full = "[00:10.00]MMMM MMMM\n[00:13.00]IIII\n";
    LyricsTrailParams tp;
    tp.yShift = -30;  // 72 px ueber der Zeile: ein eigenes Band
    tp.holdMs = 1000;

    // vor dem Wechsel: die Zeile steht unten, oben ist nichts
    const QImage previous = run(full, tp, false, 12800, 12950);
    const Image row = band(previous, 120, 240);
    REQUIRE(row.bright > 0);
    CHECK(band(previous, 0, 120).bright == 0);

    // nach dem Wechsel, ganze Zeile gesungen: der Trail zeigt sie ganz, 72 px hoeher
    const Image whole = band(run(full, tp, false, 12800, 13100), 0, 150);
    REQUIRE(whole.bright > 0);
    CHECK(whole.bright == doctest::Approx(row.bright).epsilon(0.03));
    CHECK(whole.y == doctest::Approx(row.y - 72.0).epsilon(0.02));

    // Wort-Stand: nur das erste Wort war gesungen — der Trail zeigt genau das
    const Image halfB = band(run(half, tp, false, 12800, 13100), 0, 150);
    CHECK(halfB.bright > whole.bright * 0.3);
    CHECK(halfB.bright < whole.bright * 0.7);
    // … auch wenn der Trail in der Kette VOR dem Lyrics-Knoten steht
    const Image before = band(run(half, tp, false, 12800, 13100, true), 0, 150);
    CHECK(before.bright == halfB.bright);
    // Gegenprobe: ein frischer Visualizer hat die Zeile nie gezeichnet — ohne
    // Zeilenbild zeichnet der Trail wie bis S89 neu, die ganze Zeile hell
    const Image fresh = band(run(half, tp, false, 13100, 13120), 0, 150);
    CHECK(fresh.bright == doctest::Approx(whole.bright).epsilon(0.03));
    // eigene Farbe: immer neu gezeichnet, einfarbig (Entscheid L1 a)
    LyricsTrailParams own = tp;
    own.useOwnColor = true;
    own.color = 0xFFFFFF;
    const Image ownB = band(run(half, own, false, 12800, 13100), 0, 150);
    CHECK(ownB.bright == doctest::Approx(whole.bright).epsilon(0.03));
    // die Haltezeit gilt weiter
    CHECK(band(run(half, tp, false, 12800, 14200), 0, 150).bright == 0);

    // Karaoke-Ebene: auch dort traegt der Trail den Wort-Stand — mit halb
    // gesungener Zeile ist weniger hell im Bild als mit ganz gesungener
    const QImage layerHalf = run(half, tp, true, 12800, 13060);
    const QImage layerFull = run(full, tp, true, 12800, 13060);
    const int hH = band(layerHalf, 0, 240).bright;
    const int hV = band(layerFull, 0, 240).bright;
    MESSAGE("Layer: bright with half a line " << hH << ", with a whole one " << hV);
    if (const QString schnapp = qEnvironmentVariable("LUMIVIZ_LB1_SNAP"); !schnapp.isEmpty())
    {
        layerHalf.save(schnapp + "/trail_ebene_halb.png");
        layerFull.save(schnapp + "/trail_ebene_voll.png");
        run(half, tp, false, 12800, 13100).save(schnapp + "/trail_kette_halb.png");
        run(full, tp, false, 12800, 13100).save(schnapp + "/trail_kette_voll.png");
    }
    CHECK(hH > 0);
    CHECK(hH < hV * 0.9);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90 (Befund Patrik): mit Skript zeigt die Karaoke-Ebene beim Zeilenwechsel
// kurz eine andere Fassung als danach — in der Kette nicht. Der Test faehrt
// dasselbe Skript in beiden ueber einen Zeilenwechsel und vergleicht die
// Schrifthoehe Frame fuer Frame.
TEST_CASE("Lyrics S90: script on the Lyrics node — chain and karaoke layer run the same")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeStore(QString());
    MultiEffectVisualizer::setLyrics(
        ly::readLrc("[00:10.00]MMMM\n[00:10.50]HHHH\n[00:11.00]MMMM HH\n[00:20.00]ende\n"));

    // Hoehe des hellen Bereichs je Frame (0 = nichts): die Schriftgroesse
    // Vorgabe: das Skript aus Patriks Karaoke2.lvkar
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
            vis.karaokeChain().children[1].enabled = false;  // ohne Trail: nur die Zeile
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
    // Entscheid B2 a / B1 b: Groesse, Lage und Farben folgen dem Skript aus
    // JEDEM Feld (die Grafikkarte setzt die Zeile aus Wort-Masken zusammen,
    // gerastert wird dafuer nichts). Das Skript tut damit, was es sagt: auf
    // jeden Beat (alle 12 Frames) ein Frame in doppelter Groesse, sonst die
    // Grundgroesse — und am Zeilenwechsel (Frame 30, 60) aendert sich nichts.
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

    // Das Puls-Beispiel aus dem Benutzerhandbuch: auf den Beat gross, dann
    // klingt die Groesse von Frame zu Frame ab
    const std::vector<int> pulse =
        sequence(false, "ref = fontheight; p = 0;",
              "p = if(b, 1, p * 0.93); fontheight = ref * (1 + p);", "");
    MESSAGE("Puls: " << text(pulse));
    // S92 (Sichttest E1): 0.85 klang zu schnell ab — mit 0.93 ist der Puls
    // kurz vor dem naechsten Beat noch zu sehen, mit 0.85 schon weg
    const std::vector<int> oldPulse =
        sequence(false, "ref = fontheight; p = 0;",
              "p = if(b, 1, p * 0.85); fontheight = ref * (1 + p);", "");
    CHECK(pulse[18] > oldPulse[18]);
    // Beat-Frame deutlich groesser als der Frame davor. Der Test schlaegt alle
    // 12 Frames (300 BPM) — mit 0.93 ist der Puls davor erst halb abgeklungen,
    // deshalb 1.2 statt der 1.5, die fuer 0.85 galten
    CHECK(pulse[12] > pulse[11] * 1.2);
    CHECK(pulse[13] <= pulse[12]);
    CHECK(pulse[16] < pulse[12]);
    CHECK(pulse[23] < pulse[16]);        // klingt weiter ab
    CHECK(pulse[23] >= tiny);          // nie unter die Grundgroesse

    // Gegenprobe: was das Feld LINE setzt, gilt beim Zeilenwechsel weiter —
    // auch wenn ein Frame-Feld danach dieselbe Variable ueberschreibt
    const auto withLine = [](const char* frameCode) {
        LyricsParams lp;
        lp.fontHeight = -20;
        lp.outline = false;
        lp.previewLines = 0;
        lp.vAlign = 1;
        lp.yShift = 0;
        lp.lineCode = "fontheight = 20 + 20 * (line % 2);";  // Zeile 1: 40, Zeile 2: 20, Zeile 3: 40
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
    CHECK(lineOnly[1] > lineOnly[3] * 1.6);  // Zeile 1 gross, Zeile 2 klein
    CHECK(lineOnly[5] == lineOnly[1]);       // Zeile 3 wieder gross
    CHECK(lineOnly[0] == lineOnly[1]);       // innerhalb der Zeile ruhig
    // Ein Frame-Feld, das dieselbe Variable ueberschreibt, gewinnt jetzt in
    // jedem Frame (es laeuft nach Line) — die Schrift bleibt bei seinen 7 px.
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

// S90, LB1b (Entscheid L4): die Vorschau-Zeilen eigens gestalten — Groesse,
// Gewicht, Lage relativ zur laufenden Zeile, dazu der Zeilenabstand. Die
// laufende Zeile bleibt, wo sie ist.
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
    // `vorschauHell`: die Vorschau-Zeile ist hell und die laufende dunkel —
    // oder umgekehrt. So laesst sich jede der beiden allein messen.
    const auto miss = [](LyricsParams lp, bool previewBright) {
        lp.fontHeight = -24;
        lp.outline = false;
        lp.previewLines = 1;
        lp.vAlign = 0;  // oben: die laufende Zeile ist der feste Punkt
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
    const Image row = miss(defaultValue, false);
    const Image preview = miss(defaultValue, true);
    REQUIRE(row.bright > 0);
    REQUIRE(preview.bright > 0);
    const double distance = preview.y - row.y;
    CHECK(distance > 20.0);  // die Vorschau steht eine Zeile tiefer

    // Groesse: halbe Schrift = etwa ein Viertel der Flaeche; die laufende bleibt
    LyricsParams tiny;
    tiny.previewScale = 50;
    CHECK(miss(tiny, true).bright < preview.bright * 0.4);
    CHECK(miss(tiny, true).bright > preview.bright * 0.1);
    CHECK(miss(tiny, false).bright == row.bright);
    CHECK(miss(tiny, false).y == doctest::Approx(row.y));
    LyricsParams large;
    large.previewScale = 150;
    CHECK(miss(large, true).bright > preview.bright * 1.7);

    // Gewicht: normal statt fett — duenner, also weniger helle Pixel
    LyricsParams thin;
    thin.previewWeight = 400;
    CHECK(miss(thin, true).bright < preview.bright * 0.95);
    CHECK(miss(thin, false).bright == row.bright);  // die laufende bleibt fett
    LyricsParams bold;
    bold.previewWeight = 700;  // wie die Zeile selbst: nichts aendert sich
    CHECK(miss(bold, true).bright == preview.bright);

    // Lage: 10 % von 320 px nach rechts, 20 % von 240 px nach unten
    LyricsParams placement;
    placement.previewXShift = 10;
    placement.previewYShift = 20;
    const Image shifted = miss(placement, true);
    CHECK(shifted.bright == preview.bright);
    CHECK(shifted.x == doctest::Approx(preview.x + 32.0).epsilon(0.01));
    CHECK(shifted.y == doctest::Approx(preview.y + 48.0).epsilon(0.01));
    CHECK(miss(placement, false).x == doctest::Approx(row.x));
    CHECK(miss(placement, false).y == doctest::Approx(row.y));

    // Zeilenabstand: doppelt so weit (230 statt 115 %)
    LyricsParams farEnd;
    farEnd.lineSpacing = 230;
    CHECK(miss(farEnd, true).y - miss(farEnd, false).y ==
          doctest::Approx(2.0 * distance).epsilon(0.05));

    // per Skript: die Felder sind Skriptvariablen (Init, weil sie neu rastern)
    LyricsParams script;
    script.initCode = "previewscale = 50; previewyshift = 20;";
    const Image s = miss(script, true);
    LyricsParams bothParams = tiny;
    bothParams.previewYShift = 20;
    const Image f = miss(bothParams, true);
    // (mit Skript setzt die Grafikkarte die Zeile aus Masken zusammen, ohne
    // rastert die CPU — die Kanten weichen um Bruchteile eines Pixels ab)
    MESSAGE("Preview 50 %: bright pixels by script (masks) " << s.bright << ", by field (CPU) " << f.bright);
    CHECK(s.bright == doctest::Approx(f.bright).epsilon(0.3));
    CHECK(s.y == doctest::Approx(f.y).epsilon(0.01));

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90, LB2 (Entscheide L2 b mit Fliessen, L3 a): das laufende Wort — eigene
// Farbe, eigene Groesse, zwei Arten zu sitzen (Reflow / Overlay), die Groesse
// gleitet. Gemessen ueber drei reine Farben: gesungen rot, laufend gruen,
// noch nicht blau.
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
    // ein Visualizer von `vonMs` bis `bisMs` in Schritten von 1/60 s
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
    const QString schnapp = qEnvironmentVariable("LUMIVIZ_LB1_SNAP");
    const auto remember = [&](const QImage& img, const char* name) {
        if (!schnapp.isEmpty()) img.save(schnapp + '/' + QLatin1String(name) + ".png");
        return img;
    };

    MultiEffectVisualizer::setLyrics(ly::readLrc(withWords));

    // --- Vorgaben: zwei Zustaende wie bisher, kein „gerade jetzt"
    const Image out = values(run(LyricsParams{}, 11400, 11500));
    CHECK(out.red.n > 0);
    CHECK(out.green.n == 0);
    CHECK(out.blue.n > 0);

    // --- eigene Farbe: das zweite Wort laeuft (seit 11,0 s) — zwischen den beiden anderen
    LyricsParams colored;
    colored.useWordColor = true;
    colored.wordFlowMs = 0;
    const Image f = values(remember(run(colored, 11400, 11500), "lb2_farbe"));
    REQUIRE(f.red.n > 0);
    REQUIRE(f.green.n > 0);
    REQUIRE(f.blue.n > 0);
    CHECK(f.red.x1 < f.green.x0);
    CHECK(f.green.x1 < f.blue.x0);
    CHECK(f.green.height() == f.red.height());  // gleiche Groesse
    // vor dem ersten Wort gibt es kein laufendes … (die Zeile beginnt mit dem ersten Wort)
    const Image first = values(run(colored, 10400, 10500));
    CHECK(first.red.n == 0);
    CHECK(first.green.n > 0);
    CHECK(first.green.x1 < first.blue.x0);

    // --- Groesse, Reflow: das Wort ist doppelt so hoch, die Nachbarn ruecken zur Seite
    LyricsParams large = colored;
    large.wordScale = 200;
    const Image r = values(remember(run(large, 11400, 11500), "lb2_reflow"));
    REQUIRE(r.green.n > 0);
    CHECK(r.green.height() == doctest::Approx(2.0 * f.green.height()).epsilon(0.12));
    CHECK(r.red.x0 < f.red.x0 - 10);    // nach links gerueckt
    CHECK(r.blue.x1 > f.blue.x1 + 10);  // nach rechts gerueckt
    CHECK(r.red.height() == f.red.height());  // die Nachbarn behalten ihre Groesse
    CHECK(r.red.x1 < r.green.x0);       // nichts ueberdeckt sich
    CHECK(r.green.x1 < r.blue.x0);

    // --- Groesse, Overlay: die Zeile bleibt stehen, das Wort waechst um seine Mitte
    LyricsParams oversampling = large;
    oversampling.wordLayout = 1;
    const Image o = values(remember(run(oversampling, 11400, 11500), "lb2_overlay"));
    REQUIRE(o.green.n > 0);
    CHECK(o.green.height() == r.green.height());
    CHECK(o.red.x0 == f.red.x0);
    CHECK(o.blue.x1 == f.blue.x1);
    CHECK((o.green.x0 + o.green.x1) / 2 ==
          doctest::Approx((f.green.x0 + f.green.x1) / 2).epsilon(0.01));
    CHECK(o.green.x0 < f.green.x0);  // breiter als der Platz: liegt ueber den Nachbarn

    // --- Fliessen: gleich nach dem Wortwechsel noch klein, spaeter am Ziel, dazwischen wachsend
    LyricsParams flowing = large;
    flowing.wordFlowMs = 300;
    const int brief = values(run(flowing, 10900, 11040)).green.height();
    const int center = values(run(flowing, 10900, 11250)).green.height();
    const int target = values(run(flowing, 10900, 13900)).green.height();  // drittes Wort seit 12,0 s
    MESSAGE("Flowing: height after 40 ms " << brief << ", after 250 ms " << center << ", at the target "
                                          << target << " (hart: " << r.green.height() << ")");
    CHECK(brief < center);
    CHECK(center < target);
    CHECK(brief < r.green.height() * 0.75);
    CHECK(target == r.green.height());
    // das vorige Wort schrumpft waehrenddessen: 40 ms nach dem Wechsel ist Rot noch groesser als normal
    CHECK(values(run(flowing, 10900, 11040)).red.height() > f.red.height());

    // --- ohne Wort-Zeiten kein laufendes Wort (Entscheid L3 a)
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM HHHH MMMM\n[00:14.00]ende\n"));
    const Image without = values(run(large, 11400, 11500));
    CHECK(without.green.n == 0);
    CHECK(without.red.n > 0);

    // --- Rasterzeit (Messung, kein Urteil): 1920x1080, die Zeile rastert in
    // jedem Frame neu (Fliessen ueber 2 s) gegen eine ruhende Zeile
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
    LyricsParams isResting = large;       // hart: nach dem ersten Frame steht die Zeile
    LyricsParams glides = large;
    glides.wordFlowMs = 2000;       // gleitet die ganze Messung ueber
    const double msResting = time(isResting);
    const double msGliding = time(glides);
    MESSAGE("Raster time 1920x1080, font 96 px with outline: at rest " << msResting
            << " ms/frame, gliding (rastered every frame) " << msGliding << " ms/frame; without outline gliding "
            << time(glides, false) << " ms/Frame");
    CHECK(msGliding > 0.0);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90, LB3: das laufende Wort im Skript — `word`, `wordcount` und der Slot
// „Word", der einmal je Wortwechsel laeuft (nach Line, vor Frame). Ein
// laufendes Wort gibt es nur mit echten Wort-Zeiten (Entscheid L3 a).
TEST_CASE("Lyrics S90 LB3: slot Word runs once per word change and knows word/wordcount")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    // Zeile 1: drei Worte mit Zeiten; Zeile 2: ohne Wort-Zeiten; Zeile 3: zwei Worte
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
        vis.setBeatPeriodOverride(100000);  // kein Beat: Strukturfelder kommen nur ueber Word
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
    };

    {
        // c zaehlt die Laeufe des Slots (xshift); yshift traegt das Wort, previewlines wordcount
        LyricsParams lp;
        lp.initCode = "c=0;";
        lp.wordCode = "c=c+1; xshift=c; yshift=-word; previewlines=wordcount;";
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp));
        frames(vis, 10500);  // Zeile 1, erstes Wort
        REQUIRE(seen.count("Zeile") == 1);
        CHECK(seen["Zeile"].xShift == 1);  // genau einmal, auch ueber 8 Frames
        CHECK(seen["Zeile"].yShift == -1);
        CHECK(seen["Zeile"].previewLines == 3);
        frames(vis, 10800);  // dasselbe Wort: kein Lauf
        CHECK(seen["Zeile"].xShift == 1);
        frames(vis, 11500);  // zweites Wort
        CHECK(seen["Zeile"].xShift == 2);
        CHECK(seen["Zeile"].yShift == -2);
        frames(vis, 12500);  // drittes Wort
        CHECK(seen["Zeile"].xShift == 3);
        CHECK(seen["Zeile"].yShift == -3);
        frames(vis, 14000);  // Zeile 2 hat keine Wort-Zeiten: der Slot ruht, die Werte bleiben
        CHECK(seen["Zeile"].xShift == 3);
        frames(vis, 16500);  // Zeile 3, erstes Wort — auch wenn die Wortnummer (1) schon einmal dran war
        CHECK(seen["Zeile"].xShift == 4);
        CHECK(seen["Zeile"].yShift == -1);
        CHECK(seen["Zeile"].previewLines == 2);
        frames(vis, 17500);  // zweites Wort der dritten Zeile
        CHECK(seen["Zeile"].xShift == 5);
        CHECK(seen["Zeile"].yShift == -2);
    }
    {
        // `word` / `wordcount` in den anderen Feldern; ohne Wort-Zeiten ist word 0
        // und wordcount zaehlt die Worte am Leerraum (hier vier)
        LyricsParams lp;
        lp.lineCode = "xshift = wordcount; yshift = -word;";
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp));
        frames(vis, 14000);  // Zeile 2
        CHECK(seen["Zeile"].xShift == 4);
        CHECK(seen["Zeile"].yShift == 0);
        frames(vis, 16500);  // Zeile 3: zwei Worte, das erste laeuft
        CHECK(seen["Zeile"].xShift == 2);
        CHECK(seen["Zeile"].yShift == -1);
    }
    {
        // Zeilenwechsel mit Wort-Zeiten: Line laeuft vor Word — Word sieht, was Line gesetzt hat
        LyricsParams lp;
        lp.lineCode = "xshift = 10;";
        lp.wordCode = "xshift = xshift + word;";
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp));
        frames(vis, 10500);
        CHECK(seen["Zeile"].xShift == 11);  // 10 von Line, +1 von Word
        frames(vis, 11500);
        CHECK(seen["Zeile"].xShift == 13);  // Word allein: +2
    }
    {
        // Felder, die die Masken neu rastern (Konturbreite, Gewicht, kursiv),
        // folgen dem Skript weiter nur aus Init, Song, Beat, Line und Word:
        // ein Frame-Feld schlaegt beim Wortwechsel nicht durch (B1 a). Lage,
        // Groesse und Farben dagegen folgen jedem Feld (B2 a).
        LyricsParams lp;
        lp.wordCode = "yshift = -word;";
        lp.frameCode = "outlinesize = 3 + word; xshift = 20 + word;";
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp));
        frames(vis, 10500);
        const int start = seen["Zeile"].outlineSize;  // der erste Frame ist frei: 4
        CHECK(start == 4);
        CHECK(seen["Zeile"].xShift == 21);
        frames(vis, 11500);
        CHECK(seen["Zeile"].outlineSize == start);  // nicht 5
        CHECK(seen["Zeile"].xShift == 22);          // Lage folgt dem Frame-Feld
        CHECK(seen["Zeile"].yShift == -2);          // Word selbst wirkt
    }
    {
        // „Script active" aus: auch Word ruht
        seen.clear();
        LyricsParams lp;
        lp.wordCode = "xshift=50;";
        MultiEffectVisualizer vis;
        startUp(vis, chain(lp, false));
        frames(vis, 10500);
        CHECK(seen.count("Zeile") == 0);
    }
    {
        // das Feld ueberlebt Speichern und Laden
        LyricsParams lp;
        lp.wordCode = "xshift=word;";
        QStringList report;
        const ChainNode back = nodeFromJson(nodeToJson(chain(lp)), &report);
        REQUIRE(back.children.size() == 2);
        CHECK(std::get<LyricsParams>(back.children[1].params).wordCode == "xshift=word;");
    }
    // Worte zaehlen (Modell)
    CHECK(ly::wordCount(ly::Row{0, "eins  zwei\tdrei ", ly::Voice::None, {}}) == 3);
    CHECK(ly::wordCount(ly::Row{0, "", ly::Voice::None, {}}) == 0);

    MultiEffectVisualizer::setParamObserver({});
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90 (Nebenbefund beim Umbau des Text-Shaders): der AVI-Knoten zeichnet
// ueber denselben Shader wie Text und Lyrics. Seit S89 traegt der Shader eine
// Staerke (`uStrength`) — der AVI-Pfad setzte sie nicht. Der Test zaehlt, was
// daraus folgt: ein AVI-Bild allein, und eines hinter einem Lyrics-Knoten mit
// Staerke 0, muessen so hell sein wie eines hinter einem mit Staerke 100.
TEST_CASE("AVI S90: the image does not depend on the strength of a Text or Lyrics node before it")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    // das Testvideo liegt im Repo: vom Quelltext aus nach oben suchen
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

    // mittlere Helligkeit des Bilds; `lyricsStaerke` < 0 = kein Lyrics-Knoten davor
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

    const double afterFull = bright(100, true);  // Lyrics mit voller Staerke, dann das Video
    const double alone = bright(-1, true);
    const double afterZero = bright(0, true);    // Lyrics mit Staerke 0, dann das Video
    MESSAGE("AVI brightness: after Lyrics 100 % " << afterFull << ", alone " << alone
            << ", after Lyrics 0 % " << afterZero);
    REQUIRE(afterFull > 5.0);  // das Video ist da (ersetzt das ganze Bild)
    CHECK(alone == doctest::Approx(afterFull).epsilon(0.001));
    CHECK(afterZero == doctest::Approx(afterFull).epsilon(0.001));

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90, LB4 (Entscheid L5 a): unsynchronen Text per Skript weiterruecken —
// `linetrigger` eine Zeile, `wordtrigger` ein Wort; beide gelten nur fuer den
// Frame, in dem sie gesetzt werden. Am Zeilenende fuehrt `wordtrigger` in die
// naechste Zeile.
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
    // Beats auf Frame 0, 10, 20, … — `frames` Frames laufen lassen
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
    const auto count = [](const QImage& img, int channel) {  // 0 rot, 1 gruen, 2 blau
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
        // linetrigger auf jeden Beat: je Beat genau eine Zeile (Line traegt die Nummer nach xshift)
        LyricsParams lp;
        lp.lineCode = "xshift = line;";
        lp.frameCode = "linetrigger = b;";
        (void)run(lp, 5);   // ein Beat (Frame 0)
        CHECK(seen["Zeile"].xShift == 2);
        (void)run(lp, 15);  // zwei Beats
        CHECK(seen["Zeile"].xShift == 3);
        (void)run(lp, 45);  // fuenf Beats: am Textende bleibt der Block stehen
        CHECK(seen["Zeile"].xShift == 3);
        // Gegenprobe: ohne Ausloeser steht der Block
        LyricsParams isSteady;
        isSteady.lineCode = "xshift = line;";
        (void)run(isSteady, 45);
        CHECK(seen["Zeile"].xShift == 1);
    }
    {
        // einmal gesetzt rueckt nicht ewig: der Wert gilt nur fuer seinen Frame
        LyricsParams lp;
        lp.lineCode = "xshift = line;";
        lp.initCode = "linetrigger = 1;";
        (void)run(lp, 40);
        CHECK(seen["Zeile"].xShift == 2);
    }
    {
        // zurueck: zwei Beats vor, der dritte zurueck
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
        // S92 (Sichttest G1): das Beispiel aus dem Benutzerhandbuch — eine
        // Zeile auf jeden VIERTEN Beat (je Beat ist fuer einen Text zu schnell)
        LyricsParams lp;
        lp.lineCode = "xshift = line;";
        lp.initCode = "n = 0;";
        lp.frameCode = "n = n + b; linetrigger = if(b, equal(n % 4, 0), 0);";
        (void)run(lp, 25);  // drei Beats: noch die erste Zeile
        CHECK(seen["Zeile"].xShift == 1);
        (void)run(lp, 35);  // vierter Beat (Frame 30): zweite Zeile
        CHECK(seen["Zeile"].xShift == 2);
        (void)run(lp, 65);  // sieben Beats: immer noch die zweite
        CHECK(seen["Zeile"].xShift == 2);
        (void)run(lp, 75);  // achter Beat (Frame 70): dritte Zeile
        CHECK(seen["Zeile"].xShift == 3);
    }
    {
        // S92 (Pruefer test_HandbuchBeispiele): zwei Beispiele aus dem
        // Benutzerhandbuch, die bisher in keinem Test liefen. Feld Line:
        // die Ausrichtung wechselt mit der Zeile (1 -> 1, 2 -> 2, 3 -> 0).
        LyricsParams lp;
        lp.lineCode = "halign = line % 3;";
        lp.frameCode = "linetrigger = b;";
        (void)run(lp, 5);   // ein Beat: zweite Zeile
        CHECK(seen["Zeile"].hAlign == 2);
        (void)run(lp, 15);  // zwei Beats: dritte Zeile
        CHECK(seen["Zeile"].hAlign == 0);
        LyricsParams isSteady;
        isSteady.lineCode = "halign = line % 3;";
        (void)run(isSteady, 5);  // ohne Ausloeser: erste Zeile
        CHECK(seen["Zeile"].hAlign == 1);
        // Feld Word: die Zeile steigt mit jedem Wort
        LyricsParams wp;
        wp.frameCode = "wordtrigger = b;";
        wp.wordCode = "yshift = -6 - word;";
        (void)run(wp, 5);   // erstes Wort
        CHECK(seen["Zeile"].yShift == -7);
        (void)run(wp, 25);  // drittes Wort
        CHECK(seen["Zeile"].yShift == -9);
    }
    {
        // wordtrigger auf jeden Beat: Wort fuer Wort, am Zeilenende in die naechste Zeile (L5 a)
        LyricsParams lp;
        lp.frameCode = "wordtrigger = b;";
        lp.wordCode = "yshift = -word; xshift = line; previewlines = wordcount;";
        (void)run(lp, 5);   // Beat 1: erstes Wort
        CHECK(seen["Zeile"].xShift == 1);
        CHECK(seen["Zeile"].yShift == -1);
        CHECK(seen["Zeile"].previewLines == 3);
        (void)run(lp, 25);  // Beat 3: drittes Wort
        CHECK(seen["Zeile"].yShift == -3);
        (void)run(lp, 35);  // Beat 4: naechste Zeile, ihr erstes Wort
        CHECK(seen["Zeile"].xShift == 2);
        CHECK(seen["Zeile"].yShift == -1);
        CHECK(seen["Zeile"].previewLines == 2);
        (void)run(lp, 55);  // Beat 6: dritte Zeile, erstes Wort
        CHECK(seen["Zeile"].xShift == 3);
        CHECK(seen["Zeile"].yShift == -1);
        (void)run(lp, 95);  // am Textende: das letzte Wort bleibt
        CHECK(seen["Zeile"].xShift == 3);
        CHECK(seen["Zeile"].yShift == -1);
    }
    {
        // S91: das Beispiel aus dem Benutzerhandbuch — am Zeilenende halten.
        // Gegenprobe ist der Block darueber: `wordtrigger = b;` laeuft in
        // derselben Zeit bis in die dritte Zeile.
        LyricsParams lp;
        lp.frameCode = "wordtrigger = if(below(word, wordcount), b, 0);";
        lp.wordCode = "yshift = -word; xshift = line;";
        (void)run(lp, 25);  // Beat 3: drittes (letztes) Wort der ersten Zeile
        CHECK(seen["Zeile"].xShift == 1);
        CHECK(seen["Zeile"].yShift == -3);
        (void)run(lp, 95);  // zehn Beats: bleibt auf dem letzten Wort der ersten Zeile
        CHECK(seen["Zeile"].xShift == 1);
        CHECK(seen["Zeile"].yShift == -3);
    }
    {
        // Wort-Stand im Bild: ohne wordtrigger die ganze Zeile in der Stimmfarbe (rot);
        // nach zwei wordtriggern: erstes Wort rot, zweites laeuft (gruen), drittes blau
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
        // … und nach einem linetrigger steht die neue Zeile noch ungesungen (blau)
        lp.frameCode = "wordtrigger = if(equal(n, 0), b, 0); linetrigger = if(equal(n, 1), b, 0); n = n + b;";
        lp.initCode = "n = 0;";
        const QImage fresh = run(lp, 15);
        CHECK(count(fresh, 0) == 0);
        CHECK(count(fresh, 1) == 0);
        CHECK(count(fresh, 2) > 0);
    }
    {
        // synchroner Text: die Abspielposition bestimmt — die Ausloeser wirken nicht
        MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM\n[00:13.00]HHHH\n"));
        MultiEffectVisualizer::notifyPlayPosition(11000);
        LyricsParams lp;
        lp.lineCode = "xshift = line;";
        lp.frameCode = "linetrigger = 1; wordtrigger = 1;";
        (void)run(lp, 20);
        CHECK(seen["Zeile"].xShift == 1);
    }
    // Worte in Stuecken (Modell): aneinandergereiht wieder der Text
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

// S90 (Frage Patrik): warum aendern sich Zeilenabstand und Lage, wenn ein
// Skript die Schrift vergroessert? Eine zu lange Zeile wurde verkleinert, bis
// sie in die Breite passte — der Zeilenabstand aber rechnete mit der
// unverkleinerten Schrift. Entscheid B3 a1: eine Schriftgroesse je Song.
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
        int height = 0;  ///< Hoehe der hellen Zeile
        int y = 0;      ///< ihre Oberkante
    };
    const auto miss = [](int textFont, bool previewBright) {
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
    // Entscheid B3 a1: eine Schriftgroesse je Song. 40 px passt mit der langen
    // Zeile nicht in 480 px Breite, 60 px erst recht nicht — beide werden auf
    // dieselbe Groesse gesetzt, und der Zeilenabstand geht mit: gleiche
    // Zeilenhoehe, gleicher Abstand, gleiche Lage. (Bis S90 folgte der Abstand
    // der eingestellten Schrift: gleiche Buchstaben, aber 1,5-facher Abstand.)
    const Mass z40 = miss(40, false);
    const Mass z60 = miss(60, false);
    const Mass v40 = miss(40, true);
    const Mass v60 = miss(60, true);
    MESSAGE("Font 40: line y=" << z40.y << " h=" << z40.height << ", preview y=" << v40.y
            << " h=" << v40.height << " | Font 60: line y=" << z60.y << " h=" << z60.height
            << ", preview y=" << v60.y);
    REQUIRE(z40.height > 0);
    CHECK(std::abs(z60.height - z40.height) <= 1);
    CHECK(std::abs((v60.y - z60.y) - (v40.y - z40.y)) <= 2);
    CHECK(std::abs(z60.y - z40.y) <= 2);
    // die KURZE Vorschau-Zeile traegt dieselbe Schrift wie die lange laufende
    CHECK(std::abs(v40.height - z40.height) <= 1);
    // Untergrenze 50 %: bei 200 px passt die Zeile auch mit halber Schrift
    // nicht — sie wird dann einzeln weiter verkleinert und steht trotzdem ganz im Bild
    const Mass z200 = miss(200, false);
    CHECK(z200.height > 0);
    CHECK(z200.height <= z40.height + 1);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S92 (Sichttest D2, Entscheid 1a): Feld „Word spacing (%)" — der Abstand
// zwischen den Worten in Prozent des Leerzeichens der Schrift. Gemessen wird
// die Breite der laufenden Zeile, auf jedem der drei Wege: CPU (ohne Skript),
// Masken (mit Skript), Wort fuer Wort (mit Wort-Zeiten).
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

    // --- CPU-Weg: Zeile ohne Wort-Zeiten, Knoten ohne Skript ---
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MM MM MM\n[00:20.00]Ende\n"));
    const int cpu100 = width(with(100));
    const int cpu200 = width(with(200));
    const int cpu50 = width(with(50));
    const int cpu400 = width(with(400));
    MESSAGE("CPU: 50=" << cpu50 << " 100=" << cpu100 << " 200=" << cpu200 << " 400=" << cpu400);
    REQUIRE(cpu100 > 0);
    CHECK(cpu200 > cpu100 + 4);  // zwei Luecken, jede um ein Leerzeichen weiter
    CHECK(cpu50 < cpu100);
    CHECK(cpu400 > cpu200);
    // die Luecke waechst gleichmaessig: 100 -> 200 ist ein Leerzeichen je Luecke,
    // 200 -> 400 sind zwei
    CHECK(std::abs((cpu400 - cpu200) - 2 * (cpu200 - cpu100)) <= 3);
    // Werte ausserhalb 50..400 klemmen
    CHECK(width(with(9999)) == cpu400);
    CHECK(width(with(0)) == cpu50);
    // ein Wort allein hat keine Luecke: der Abstand aendert nichts
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMMMM\n[00:20.00]Ende\n"));
    CHECK(width(with(100)) == width(with(300)));

    // --- Masken-Weg: derselbe Text, der Knoten traegt ein Skript ---
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MM MM MM\n[00:20.00]Ende\n"));
    const char* neutral = "xshift = xshift;";
    const int gpu100 = width(with(100, neutral));
    const int gpu200 = width(with(200, neutral));
    const int gpu50 = width(with(50, neutral));
    MESSAGE("Masks: 50=" << gpu50 << " 100=" << gpu100 << " 200=" << gpu200);
    CHECK(std::abs(gpu100 - cpu100) <= 2);  // beide Wege setzen gleich
    CHECK(std::abs(gpu200 - cpu200) <= 2);
    CHECK(std::abs(gpu50 - cpu50) <= 2);
    // per Skript: das Feld folgt aus Init (es laesst die Masken neu rastern)
    {
        LyricsParams lp;
        lp.initCode = "wordspacing = 200;";
        CHECK(std::abs(width(lp) - cpu200) <= 2);
    }

    // --- Wort fuer Wort: Text mit Wort-Zeiten, das laufende Wort eingefaerbt ---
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
    CHECK(std::abs(words(200, 1) - word200) <= 1);  // Overlay ohne Vergroesserung: gleich breit

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S90, LB1: Bilder des Lyrics-Knotens fuer den Vergleich vorher/nachher. Mit
// `LUMIVIZ_LB1_SNAP=<ordner>` schreibt der Test je Szene ein PNG — derselbe
// Lauf vor und nach einem Umbau am Rastern, die Ordner dann bitweise
// vergleichen. Ohne die Variable prueft er nur, dass jede Szene etwas zeichnet.
TEST_CASE("Lyrics S90 LB1: scenes of the Lyrics node (snapshots for the comparison)")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    const QString schnapp = qEnvironmentVariable("LUMIVIZ_LB1_SNAP");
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
        if (!schnapp.isEmpty()) img.save(schnapp + '/' + QLatin1String(name) + ".png");
        return img;
    };
    // weicht das Bild vom blossen Hintergrund ab?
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
    (void)draws(QImage(1, 1, QImage::Format_RGB32));  // Hintergrund einmal holen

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
    a.outlineSize = 14;  // Reihen ueberlappen sich
    CHECK(draws(image("11_breite_kontur", a, false, false, 12000)));

    // LB1b: Vorschau kleiner, duenner, eingerueckt, enger gesetzt (nur zum Ansehen)
    a = lp;
    a.previewScale = 60;
    a.previewWeight = 400;
    a.previewXShift = 6;
    a.lineSpacing = 100;
    CHECK(draws(image("13_vorschau_gestaltet", a, false, false, 12000)));
    // B2 a: dieselben Szenen auf dem Masken-Weg (ein Skript, das nichts tut,
    // schaltet ihn ein) — zum Ansehen neben 01 und 04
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

// S88, KE1 (docs/visuals/Karaoke_Ebene_Konzept.md): Songtext ueber jedem Preset
// als eigene Ebene. Der Kern: die Ebene wird erst beim Present aufgelegt — die
// Root-Surface (das Feedback des naechsten Frames) bleibt BITGLEICH, ob die
// Ebene an oder aus ist. Und: ein Lyrics-Knoten in der Kette gewinnt.
TEST_CASE("Karaoke layer S88: text above the image; root surface untouched; the chain wins")
{
    GlEnvironment gl;
    if (!gl.ok) return;
    namespace ly = lumi::multieffect::lyrics;
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));

    // Eine Kette MIT Rueckkopplung und ohne Clear: alles, was in die
    // Root-Surface geriete, bliebe dort und wuerde weitergetragen.
    const auto chain = [](bool withLyrics, bool lyricsAn) {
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
            lp.vAlign = 0;  // oben — die Ebene zeichnet unten
            lp.yShift = 6;
            lyr.params = lp;
            lyr.enabled = lyricsAn;
            root.children.push_back(lyr);
        }
        return root;
    };
    struct Run
    {
        QImage root;      ///< Root-Surface nach dem letzten Frame
        QImage window;   ///< wie am Fenster: Root + Ebene
        bool drawn;  ///< die Ebene war im letzten Frame dran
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

    // --- Ebene aus: das Fenster zeigt genau die Root-Surface
    const Run out = run(chain(false, false), false, 11000);
    REQUIRE_FALSE(out.root.isNull());
    REQUIRE(out.window.size() == out.root.size());
    CHECK_FALSE(out.drawn);
    CHECK(difference(out.window, out.root, 0, out.root.height()) == 0);

    // --- Ebene an, erste Zeile laeuft: Text im Fenster, unten
    const Run an = run(chain(false, false), true, 11000);
    CHECK(an.drawn);
    CHECK(an.root == out.root);  // der Kern: die Root-Surface ist BITGLEICH
    const int h = an.root.height();
    // toImage() liefert das Bild mit dem Ursprung oben: der Text steht in der unteren Haelfte
    CHECK(difference(an.window, an.root, h / 2, h) > 200);
    CHECK(difference(an.window, an.root, 0, h / 4) == 0);

    // --- kurz nach dem Zeilenwechsel: Trail und neue Zeile, Root weiter bitgleich
    const Run changeOff = run(chain(false, false), false, 13060);
    const Run switchOn = run(chain(false, false), true, 13060);
    CHECK(switchOn.root == changeOff.root);
    CHECK(difference(switchOn.window, switchOn.root, h / 2, h) > 100);
    // Bilder zum Ansehen (Merkregel S87: Bildwirkung an Bildern pruefen)
    if (const QString snap = qEnvironmentVariable("LUMIVIZ_KARAOKE_SNAP"); !snap.isEmpty())
    {
        an.window.save(snap + QStringLiteral("/karaoke_zeile.png"));
        switchOn.window.save(snap + QStringLiteral("/karaoke_wechsel.png"));
        an.root.save(snap + QStringLiteral("/karaoke_root.png"));
    }

    // --- ohne Songtext zeichnet die Ebene nichts
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    const Run withoutText = run(chain(false, false), true, 11000);
    CHECK_FALSE(withoutText.drawn);
    CHECK(difference(withoutText.window, withoutText.root, 0, h) == 0);
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));

    // --- die Kette gewinnt: ein eingeschalteter Lyrics-Knoten (oben), und die
    //     Ebene tritt zurueck — das Fenster ist die Root-Surface, der Text steht
    //     nur einmal da (oben, vom Knoten)
    const Run wins = run(chain(true, true), true, 11000);
    CHECK_FALSE(wins.drawn);
    CHECK(difference(wins.window, wins.root, 0, h) == 0);
    CHECK(difference(wins.root, out.root, 0, h / 2) > 200);  // Gegenprobe: der Knoten zeichnet
    // ein AUSGESCHALTETER Lyrics-Knoten zaehlt nicht: die Ebene uebernimmt
    const Run nodeOff = run(chain(true, false), true, 11000);
    CHECK(nodeOff.drawn);
    CHECK(difference(nodeOff.window, nodeOff.root, h / 2, h) > 200);

    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S91: der Trail der Ebene haelt ueber den Wechsel der Kette (neues Preset).
// Die Position laeuft ueber einen Zeilenwechsel, kurz danach wird die Kette
// getauscht; gezaehlt werden die Pixel, die die Ebene im Fenster ueber die
// Root-Surface legt — mit und ohne Tausch.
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
    // Frame 30 ueberschreitet 13 s (Zeilenwechsel); bei Frame `tausch` wechselt die Kette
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
    // Der Trail ist da (Gegenprobe: nach dem Zeilenwechsel liegt mehr auf als davor) …
    CHECK(without[36] > without[29]);
    // … und der Tausch der Kette aendert an der Ebene nichts: in jedem Frame
    // dieselbe Zahl Pixel wie ohne Tausch. Vor S91 baute sich der Lyrics-Knoten
    // der Ebene beim Tausch neu auf, die gegangene Zeile wehte noch einmal von
    // ihrer Stelle los (gemessen in Frame 37: 5428 statt 6183 Pixel).
    for (std::size_t f = 0; f < without.size(); ++f)
    {
        CAPTURE(f);
        CHECK(with[f] == without[f]);
    }

    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S92 (Wunsch Patrik): Trail-Presets — die Trail-Liste der Ebene als Datei.
// Jedes mitgelieferte Preset wird geladen, in die Ebene gesetzt und ueber einen
// Zeilenwechsel gerendert. Mit `LUMIVIZ_TRAIL_PRESET_SNAP=<ordner>` schreibt der
// Test je Preset fuenf Bilder (Kontaktbogen); mit
// `LUMIVIZ_TRAIL_PRESET_REWRITE=1` schreibt er jede Datei so zurueck, wie die
// App sie speichert (nach dem Anlegen von Hand).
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
    // Gegenprobe: mit ausgeschaltetem Trail liegt nach dem Zeilenwechsel nur die neue Zeile auf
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
            // die Datei steht so da, wie die App sie schreibt (Tippfehler-Wache:
            // ein unbekanntes Feld ginge beim Lesen verloren und fehlte hier)
            QFile f(e.path);
            REQUIRE(f.open(QIODevice::ReadOnly));
            const QJsonObject file = QJsonDocument::fromJson(f.readAll()).object();
            CHECK_MESSAGE(file == chainToJson(list), name << ": file differs from what the app writes");
            // ein Trail-Preset endet auf genau einen Lyrics Trail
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
            // die Liste der Ebene ist danach dieses Preset
            CHECK(tp::same(vis.karaokeChain().children[1], list));
        }
        else
        {
            // das mitgelieferte Aussehen der Ebene IST das Preset „Drift Up"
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
        // Frame 30 ueberschreitet 13 s (Zeilenwechsel)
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
        // der Trail ist da: kurz nach dem Wechsel liegt deutlich mehr auf als die neue Zeile allein
        CHECK(pixel[36] > withoutTrail * 1.3);
    }

    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S88, K6 (Entscheid Patrik a): Mischarten der Karaoke-Ebene — je Teil (Zeile,
// Trail) wie bei den Listen bekannt, dazu Invert und eine Staerke. Gerechnet
// wird per GL-Blending auf dem fertigen Bild; geprueft an den Pixeln im
// Inneren der Buchstaben (dort ist die Deckung 1) ueber einfarbigem Grund.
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
        REQUIRE(root0.pixel(5, 5) == reason);  // der Grund steht, die Ebene fasst ihn nicht an
        REQUIRE(root0.pixel(160, 150) == reason);
        const QImage image = vis.debugGrabWithKaraoke();
        if (!snap.isEmpty()) image.save(snap + QStringLiteral("/misch_%1.png").arg(QLatin1String(name)));
        MultiEffectVisualizer::setKaraokeLayer(false);
        MultiEffectVisualizer::setKaraokeMix(Part::Line, 0, 100);
        MultiEffectVisualizer::setKaraokeMix(Part::Trail, 1, 100);
        return image;
    };

    // Normal: die Pixel im Inneren der laufenden Zeile sind reinweiss — sie
    // sind die Messpunkte fuer alle anderen Arten
    const QImage normal = window(0, 100, 1, 11000, "0_normal");
    std::vector<QPoint> inner;
    for (int y = 0; y < normal.height(); ++y)
        for (int x = 0; x < normal.width(); ++x)
            if (normal.pixel(x, y) == qRgb(255, 255, 255)) inner.emplace_back(x, y);
    REQUIRE(inner.size() > 300);

    // Erwartung je Art fuer Quelle weiss, Deckung 1, ueber (64,128,192)
    struct Fall
    {
        int art;
        const char* name;
        int r, g, b;
    };
    const Fall cases[] = {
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
    for (const Fall& f : cases)
    {
        CAPTURE(f.name);
        const QImage image = window(f.art, 100, 1, 11000, f.name);
        CHECK(wrongButton(image, f.r, f.g, f.b) == 0);
        // ausserhalb des Texts bleibt der Grund, wie er ist
        CHECK(image.pixel(5, 5) == reason);
        // die Kontur bleibt normal: schwarze Pixel um die Buchstaben (ausser dort,
        // wo die Fuellung selbst schwarz wird — Subtract)
        int black = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (image.pixel(x, y) == qRgb(0, 0, 0)) ++black;
        CHECK(black > 100);
    }

    // Staerke: Invert zu 50 % — weiss mit halber Deckung macht aus jedem Grund Mittelgrau
    const QImage half = window(4, 50, 1, 11000, "4_invert_50");
    CHECK(wrongButton(half, 128, 128, 128) == 0);
    // Staerke 0 = die Fuellung fehlt, die Kontur steht noch
    const QImage null = window(4, 0, 1, 11000, "4_invert_0");
    CHECK(wrongButton(null, 64, 128, 192) == 0);

    // Trail: kurz nach dem Zeilenwechsel; Additive hellt auf, Subtract dunkelt ab
    const QImage trailAdd = window(0, 100, 1, 13060, "trail_additive");
    const QImage trailSub = window(0, 100, 3, 13060, "trail_subtract");
    const QImage trailOff = window(0, 100, 1, 12900, "trail_keiner");  // vor dem Wechsel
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
    CHECK(trailOff != trailAdd);  // Gegenprobe: ohne Wechsel kein Trail

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S89, K4 b (Entscheid Patrik): die Zeile der Karaoke-Ebene rastert in
// Fensteraufloesung. Mit Render Scale (Divisor 2) ist die Kette halb so gross
// wie das Fenster — der Text bleibt scharf, steht an derselben Stelle wie
// ohne Render Scale, und die Root-Surface bleibt bitgleich.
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

    const Run tiny = run(true, 1, QSize(320, 240));    // Vergleich: ohne Render Scale
    const Run large = run(true, 2, QSize(640, 480));    // Kette 320x240, Fenster 640x480
    const Run largeOff = run(false, 2, QSize(640, 480));
    REQUIRE(large.root.size() == QSize(320, 240));
    REQUIRE(large.window.size() == QSize(640, 480));
    REQUIRE(tiny.window.size() == QSize(320, 240));
    CHECK(large.root == largeOff.root);  // Root-Surface bitgleich, Ebene an/aus

    // Lage: der Rahmen des Texts ist der des kleinen Laufs mal zwei
    const QRect rk = frame(tiny.window);
    const QRect rg = frame(large.window);
    REQUIRE(rk.width() > 50);
    CHECK(std::abs(rg.left() - 2 * rk.left()) <= 4);
    CHECK(std::abs(rg.top() - 2 * rk.top()) <= 4);
    CHECK(std::abs(rg.right() - (2 * rk.right() + 1)) <= 4);
    CHECK(std::abs(rg.bottom() - (2 * rk.bottom() + 1)) <= 4);

    // Scharf: ein aus der Kettenaufloesung (nearest) hochgezogenes Bild bestuende
    // aus einfarbigen 2x2-Bloecken. In Fensteraufloesung gerastert gibt es an den
    // Kanten viele Bloecke, die es nicht sind.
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

// S89, KE2 Schritt 1: die Ebene ist ein eigener Baum (Lyrics + Trail-Liste),
// der sich im Kettenformat speichern und laden laesst (.lvkar). Geladen wird
// nur, was diese Form hat; eine gesetzte Ablage laedt jede neue Instanz selbst.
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
    // Vorgabe: Lyrics + Liste mit drei Kindern, Ids im eigenen Bereich
    REQUIRE(a.karaokeChain().children.size() == 2);
    REQUIRE(std::holds_alternative<LyricsParams>(a.karaokeChain().children[0].params));
    REQUIRE(a.karaokeChain().children[1].children.size() == 3);
    CHECK(a.karaokeChain().children[0].nodeId > kBasis);
    CHECK(a.karaokeChain().children[1].children[2].nodeId > kBasis);
    CHECK(std::get<LyricsParams>(a.karaokeChain().children[0].params).vAlign == 2);

    // aendern (Zeile nach oben, Trail-Haltezeit) und speichern — der Ordner entsteht
    std::get<LyricsParams>(a.karaokeChain().children[0].params).vAlign = 0;
    std::get<LyricsTrailParams>(a.karaokeChain().children[1].children[2].params).holdMs = 250;
    (void)a.recompileKaraoke();
    REQUIRE(a.saveKaraokeFile(file));
    REQUIRE(QFileInfo::exists(file));

    // eine zweite Instanz laedt die Datei
    MultiEffectVisualizer b;
    const std::uint64_t idBefore = b.karaokeChain().children[0].nodeId;
    REQUIRE(b.loadKaraokeFile(file));
    CHECK(std::get<LyricsParams>(b.karaokeChain().children[0].params).vAlign == 0);
    CHECK(std::get<LyricsTrailParams>(b.karaokeChain().children[1].children[2].params).holdMs == 250);
    CHECK(b.karaokeChain().children[0].nodeId > idBefore);  // frische Ids, nie wiederverwendet
    b.setKaraokeDefaults();
    CHECK(std::get<LyricsParams>(b.karaokeChain().children[0].params).vAlign == 2);

    // eine gewoehnliche Kette ist kein Karaoke-Preset: abgewiesen, Ebene unveraendert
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

    // Ablage gesetzt: eine neue Instanz traegt die gespeicherte Ebene — und
    // zeichnet die Zeile oben statt unten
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

// S89, KE2 Schritt 4: Mischart und Staerke stehen in den KNOTEN — die Ebene
// liest sie aus ihrem Lyrics-Knoten, und das neue Feld `blendStrength` wirkt
// auch am Lyrics-Knoten einer Kette (nimmt nur die Fuellung zurueck).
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

    // `ebene`: Mischart/Staerke in den Lyrics-Knoten der Ebene; sonst ein
    // Lyrics-Knoten in der Kette mit denselben Werten (Ebene aus)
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

    // --- Ebene: die Werte des Knotens gelten (die prozessweite Vorgabe ist Normal/100)
    const std::vector<QPoint> innerE = innerOf(image(true, 0, 100));
    REQUIRE(innerE.size() > 300);
    CHECK(wrongButton(image(true, 4, 100), innerE, 191, 127, 63) == 0);   // Invert
    CHECK(wrongButton(image(true, 4, 50), innerE, 128, 128, 128) == 0);   // Invert, halbe Staerke
    const QImage halfE = image(true, 0, 50);                         // Normal, halbe Staerke
    CHECK(wrongButton(halfE, innerE, 160, 192, 224) == 0);
    CHECK(blackPixels(halfE) > 100);                                   // die Kontur bleibt
    const QImage nullE = image(true, 0, 0);
    CHECK(wrongButton(nullE, innerE, 64, 128, 192) == 0);                // Fuellung weg
    CHECK(blackPixels(nullE) > 100);
    CHECK(nullE.pixel(5, 5) == reason);

    // --- Lyrics-Knoten in der Kette: das Staerke-Feld nimmt die Fuellung zurueck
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

// S89 (Auftrag Patrik): der Lyrics-Knoten — und damit die Karaoke-Ebene — hat
// ein Skriptfeld „Line": es laeuft einmal je Zeilenwechsel, kennt `line` und
// `linecount`, und Felder, die neu rastern (Lage, Groesse, Farben), folgen ihm.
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

    // was der Renderer nach den Skripten wirklich benutzt, je Knotenname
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
        vis.setBeatPeriodOverride(100000);  // kein Beat: Strukturfelder duerfen nur ueber Line kommen
        vis.initialize();
        vis.resize(QSize(320, 240));
        QOpenGLContext::currentContext()->functions()->glViewport(0, 0, 320, 240);
    };

    {
        // c zaehlt die Laeufe des Slots; xshift/yshift sind Felder, die neu rastern
        MultiEffectVisualizer vis;
        startUp(vis, chain("c=c+1; xshift=c; yshift=-line*10;"));
        frames(vis, 11000);  // erste Zeile laeuft
        REQUIRE(seen.count("Zeile") == 1);
        CHECK(seen["Zeile"].xShift == 1);   // genau einmal gelaufen (auch ueber 8 Frames)
        CHECK(seen["Zeile"].yShift == -10); // line = 1
        frames(vis, 12500);  // dieselbe Zeile: kein Lauf
        CHECK(seen["Zeile"].xShift == 1);
        frames(vis, 13100);  // zweite Zeile
        CHECK(seen["Zeile"].xShift == 2);
        CHECK(seen["Zeile"].yShift == -20);
        frames(vis, 16500);  // dritte
        CHECK(seen["Zeile"].xShift == 3);
        CHECK(seen["Zeile"].yShift == -30);
        frames(vis, 5000);   // zurueckgespult vor die erste Zeile: line = 0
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
        // „Script active" aus: auch der Line-Slot ruht — der Renderer sieht die Felder des Knotens
        seen.clear();
        ChainNode root = chain("xshift=50;");
        root.children[1].scriptsActive = false;
        MultiEffectVisualizer vis;
        startUp(vis, std::move(root));
        frames(vis, 11000);
        CHECK(seen.count("Zeile") == 0);  // keine Frame-Kopie, kein Skriptlauf
    }
    {
        // Karaoke-Ebene: ihr Lyrics-Knoten traegt dasselbe Feld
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
        // Lyrics Trail: stellt Line die Zeilen verschieden, weht die ALTE Zeile
        // von dort weg, wo sie stand — nicht von der Lage der neuen. Zeile 1
        // steht oben, Zeile 2 unten; kurz nach dem Wechsel zeichnet der Trail
        // (rot) die alte Zeile oben.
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
        frames(vis, 11000);      // Zeile 1 laeuft (oben)
        frames(vis, 13060, 2);   // 60 ms in Zeile 2 (unten) — der Trail haelt Zeile 1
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
        // das Feld ueberlebt Speichern und Laden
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

// S88 (Folgefrage Patrik zu K6): dieselben Mischarten am Lyrics-Knoten der
// Kette — „die Kette gewinnt" soll nicht aermer sein als die Ebene. Gerechnet
// im Text-Shader; ab Subtract mischt nur die Fuellung, die Kontur bleibt normal.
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
    REQUIRE(blackNormal > 100);  // die Kontur bei Replace

    struct Fall
    {
        int art;
        const char* name;
        int r, g, b;
    };
    // Quelle weiss, Deckung 1, ueber (64,128,192) — dieselbe Tabelle wie bei der Ebene
    const Fall cases[] = {
        {1, "1_additive", 255, 255, 255}, {2, "2_5050", 160, 192, 224},
        {3, "3_subtract", 0, 0, 0},       {4, "4_invert", 191, 127, 63},
        {5, "5_xor", 191, 127, 63},       {6, "6_multiply", 64, 128, 192},
        {7, "7_maximum", 255, 255, 255},  {8, "8_minimum", 64, 128, 192},
    };
    for (const Fall& f : cases)
    {
        CAPTURE(f.name);
        const QImage img = image(f.art, f.name);
        int wrongButton = 0;
        for (const QPoint& p : inner)
        {
            const QRgb c = img.pixel(p);
            if (std::abs(qRed(c) - f.r) > 2 || std::abs(qGreen(c) - f.g) > 2 ||
                std::abs(qBlue(c) - f.b) > 2)
                ++wrongButton;
        }
        CHECK(wrongButton == 0);
        CHECK(img.pixel(5, 5) == reason);  // ausserhalb des Texts unveraendert
        if (f.art >= 3)  // ab Subtract bleibt die Kontur normal: schwarzer Ring
        {
            int black = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x)
                    if (img.pixel(x, y) == qRgb(0, 0, 0)) ++black;
            CHECK(black > 100);
        }
    }
    // ein Wert jenseits der Liste wird auf die letzte Art geklemmt, nicht zu Unsinn
    CHECK(image(99, "99_geklemmt") == image(8, "8_minimum"));

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S88: seit Ids nie wiederverwendet werden (S87), blieb die Laufzeit eines im
// Panel entfernten Knotens bis zum naechsten Laden liegen (Texturen, Skript-
// Hosts, ein laufender Video-/Kamera-Feed). Der Render-Thread raeumt sie nach
// dem Edit ab — und nur sie.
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
    ChainNode list;  // der zweite Lyrics-Knoten steckt in einer Liste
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

    // Gegenprobe: ein Edit, der nichts entfernt, laesst alle Laufzeiten stehen
    vis.recompileChain();
    vis.render(1.0f / 60.0f);
    CHECK(vis.debugRuntimeCount() == previous);
    CHECK(vis.debugHasRuntime(idA));

    // Knoten A entfernen (wie das Panel: Baum aendern, neu uebersetzen)
    vis.chain().children.erase(vis.chain().children.begin() + 1);
    vis.recompileChain();
    CHECK(vis.debugHasRuntime(idA));  // erst der Render-Thread raeumt ab
    vis.render(1.0f / 60.0f);
    CHECK_FALSE(vis.debugHasRuntime(idA));
    CHECK(vis.debugHasRuntime(idB));  // der in der Liste bleibt
    CHECK(vis.debugRuntimeCount() == previous - 1);

    // ein neuer Knoten an derselben Stelle: neue Id, eigene, frische Laufzeit
    ChainNode fresh;
    fresh.params = LyricsParams{};
    vis.chain().children.insert(vis.chain().children.begin() + 1, fresh);
    vis.recompileChain();
    vis.render(1.0f / 60.0f);
    const uint64_t newId = vis.chain().children[1].nodeId;
    CHECK(newId != idA);
    CHECK(vis.debugHasRuntime(newId));
    CHECK_FALSE(vis.debugHasRuntime(idA));

    // die ganze Liste entfernen: auch die Laufzeit des Knotens darin geht
    vis.chain().children.pop_back();
    vis.recompileChain();
    vis.render(1.0f / 60.0f);
    CHECK_FALSE(vis.debugHasRuntime(idB));
    CHECK(vis.debugHasRuntime(newId));

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// S88: zwei Reste des Trails. (1) Er las die GESPEICHERTEN Felder des
// Lyrics-Knotens — mit einem Skript („Karaoke Bounce") stand die alte Zeile an
// der Grundposition. (2) Unsynchronen Text kannte er nicht; dort rueckt der
// Lyrics-Knoten alle N Beats eine Zeile weiter.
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
    // Die Zeilen des Lyrics-Knotens sind dunkel, der Trail zeichnet in eigener,
    // heller Farbe — helle Pixel gehoeren damit allein dem Trail.
    const auto drawAt = [](LyricsParams lp, bool trailAn, int frames, int beatEvery) {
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
        trail.params = tp;  // Haltezeit: Vorgabe 300 ms
        trail.enabled = trailAn;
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

    // --- (1) Skriptwerte: 100 ms nach dem Zeilenwechsel
    MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM\n[00:13.00]IIII\n"));
    MultiEffectVisualizer::notifyPlayPosition(13100);
    LyricsParams simple;
    const Image bottom = drawAt(simple, true, 2, 100000);
    REQUIRE(bottom.bright > 0);
    CHECK(drawAt(simple, false, 2, 100000).bright == 0);  // Gegenprobe: hell ist nur der Trail
    LyricsParams script;
    script.initCode = "yshift = -40;";  // das Skript hebt die Zeile um 40 % der Hoehe
    const Image top = drawAt(script, true, 2, 100000);
    REQUIRE(top.bright > 0);
    CHECK(top.y < bottom.y - 60.0);  // 40 % von 240 px = 96 px — der Trail geht mit
    CHECK(top.bright == doctest::Approx(bottom.bright).epsilon(0.05));  // dieselbe Zeile

    // --- (2) unsynchron: Beat auf Frame 0 rueckt von „MMMM" zu „IIII"
    MultiEffectVisualizer::setLyrics(ly::readLrc("MMMM\nIIII\nIIII\n"));
    LyricsParams block;
    block.showSyncMark = false;
    block.beatsPerLine = 1;
    const Image old = drawAt(block, true, 2, 100000);
    CHECK(old.bright > 0);  // die eben beendete Zeile steht da
    CHECK(old.bright == doctest::Approx(bottom.bright).epsilon(0.05));  // es ist „MMMM"
    CHECK(old.y == doctest::Approx(bottom.y).epsilon(0.02));        // an derselben Stelle
    CHECK(drawAt(block, false, 2, 100000).bright == 0);
    // die Haltezeit (300 ms = 18 Frames) ist um: nichts mehr
    CHECK(drawAt(block, true, 30, 100000).bright == 0);
    // Gegenprobe: ohne Weiterruecken (beats per line 0) gibt es keinen Wechsel
    LyricsParams isSteady = block;
    isSteady.beatsPerLine = 0;
    CHECK(drawAt(isSteady, true, 2, 100000).bright == 0);
    // die Marke „(not synced)" verschiebt die Zeile — der Trail rechnet sie ein
    LyricsParams marker = block;
    marker.showSyncMark = true;
    marker.vAlign = 0;  // oben: jede Reihe darueber schiebt nach unten
    LyricsParams withoutMarker = marker;
    withoutMarker.showSyncMark = false;
    CHECK(drawAt(marker, true, 2, 100000).y > drawAt(withoutMarker, true, 2, 100000).y + 5.0);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::notifyPlayPosition(0);
}

// Wunsch Patrik S87: der Trail in einer Effect List, die ihr Bild behaelt —
// Blitter Feedback zieht die alte Zeile nach hinten (zur Bildmitte, kleiner),
// Fadeout laesst sie verblassen. Genau diese Liste steht in
// asset/effectchain/20261001.mix.lvfx2.
//
// Abstimmung an gerenderten Bildern: `scale` 33 ist zu langsam — die Zeile
// wandert dann weniger als ein Pixel je Frame, das Fadeout frisst ihre
// Vorderkante schneller, als sie vorankommt, und sie schrumpft zu einem
// Strich. 35 traegt sie sichtbar weg. Ein Blur dazu hilft nicht: ohne
// `roundUp` loescht er duenne Striche, mit `roundUp` bleibt ein Grauschleier.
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
    lyr.enabled = false;  // nur die Spur zaehlen, nicht die laufende Zeile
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
        double sum = 0.0;  ///< Helligkeit ueber alles
        double y = 0.0;      ///< Schwerpunkt in y
    };
    const QString schnapp = qEnvironmentVariable("LUMIVIZ_TRAIL_SNAP");
    const auto imageAt = [&](int frame) {
        const QImage img = vis.debugGrabRootSurface();
        if (!schnapp.isEmpty()) img.save(schnapp + QStringLiteral("/trail_%1.png").arg(frame, 3, 10, QLatin1Char('0')));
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

    // ab 12,95 s in Schritten von 1/60 s; die Zeile wechselt bei 13,00 s (Frame 3)
    std::vector<Image> images;
    for (int frame = 0; frame <= 120; ++frame)
    {
        MultiEffectVisualizer::notifyPlayPosition(12950 + frame * 1000 / 60);
        vis.render(1.0f / 60.0f);
        images.push_back(imageAt(frame));
    }
    CHECK(images[1].sum == 0.0);  // vor dem Wechsel: nichts
    const Image& fresh = images[8];  // waehrend der Haltezeit: die Zeile steht da
    const Image& later = images[40];  // 0,5 s nach der Haltezeit: sie haengt noch nach …
    const Image& end = images[120];
    CHECK(fresh.sum > 0.0);
    CHECK(later.sum > 0.0);
    CHECK(later.sum < fresh.sum);       // … aber schwaecher
    CHECK(later.y < fresh.y - 3.0);         // und zur Bildmitte hin gewandert (nach hinten)
    CHECK(end.sum < fresh.sum * 0.05);   // nach 2 s ist sie weg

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
        // der Song-Slot liegt am Knoten — aus der Datei dazulesen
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
        vis.setBeatPeriodOverride(2);  // jeder zweite Frame ein Beat
        for (int i = 0; i < 80; ++i) vis.render(1.0f / 60.0f);
        MultiEffectVisualizer::setParamObserver({});

        // (1) es steht Text im Bild
        const QImage img = vis.debugGrabRootSurface();
        int bright = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (qGray(img.pixel(x, y)) > 90) ++bright;
        CHECK(bright > 50);

        // (2) die bewegten Varianten bewegen wirklich etwas
        if (e.name == QLatin1String("Karaoke Beat Colours"))
        {
            CHECK(colors.size() > 5);  // je Beat eine neue Farbe
        }
        else if (e.name == QLatin1String("Karaoke Song Colours"))
        {
            CHECK(colors.size() == 1);  // eine Farbe je Song, kein Wechsel im Lauf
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
            CHECK(placements == std::set<int>{0, 2});  // unten und oben, nie Mitte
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
    // Bloom.intensity (Regler 1, Bereich 0..8), Tiefe 0.1 -> Ausschlag +-0.8.
    // Fester Beat alle `periode` Frames bei 60 fps; gelesen wird nach `frames`.
    const auto value = [](ModSource q, double beats, int period, int frames) {
        ChainNode leaf;
        leaf.params = BloomParams{};
        FieldModulation m = mod("intensity", q, 0.1, 7.0);  // rateHz ruht im Takt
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
    // Beat alle 30 Frames (120 BPM = der Startwert der Beat-Uhr). Nach 16
    // Frames steht die Uhr bei einem halben Beat.
    CHECK(value(ModSource::LfoSawtooth, 1.0, 30, 16) == doctest::Approx(1.0).epsilon(1e-4));
    CHECK(value(ModSource::LfoTriangle, 1.0, 30, 16) == doctest::Approx(1.8).epsilon(1e-4));
    CHECK(value(ModSource::LfoSawtooth, 2.0, 30, 16) == doctest::Approx(0.6).epsilon(1e-4));
    // auf dem Beat beginnt die Schwingung: Saege ganz unten
    CHECK(value(ModSource::LfoSawtooth, 1.0, 30, 31) == doctest::Approx(0.2).epsilon(1e-4));
    // Rechteck ueber zwei Beats: erster Beat oben, zweiter unten
    CHECK(value(ModSource::LfoSquare, 2.0, 30, 16) == doctest::Approx(1.8).epsilon(1e-4));
    CHECK(value(ModSource::LfoSquare, 2.0, 30, 46) == doctest::Approx(0.2).epsilon(1e-4));
    // anderes Tempo (Beat alle 20 Frames): nach einigen Beats hat die Uhr den
    // Abstand gelernt — ein halber Beat nach dem siebten Beat ist wieder Mitte
    CHECK(value(ModSource::LfoSawtooth, 1.0, 20, 20 * 7 + 11) ==
          doctest::Approx(1.0).epsilon(0.03));
    // Gegenprobe: ohne Takt (rateBeats 0) laeuft derselbe LFO frei mit 7 Hz
    CHECK(value(ModSource::LfoSawtooth, 0.0, 30, 16) != doctest::Approx(1.0).epsilon(1e-3));

    // Datei: rateBeats laeuft mit und fehlt, wenn der LFO frei laeuft
    ChainNode n;
    n.params = BloomParams{};
    FieldModulation m = mod("intensity", ModSource::LfoSinus, 0.1, 2.0);
    m.rateBeats = 4.0;
    n.mods = {m, mod("radius", ModSource::LfoSinus, 0.1, 2.0)};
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
    // Rechteck-LFO mit Rate 0 steht fest auf +1: Aenderung = Tiefe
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
    // Kanal: nur dieser bewegt sich, geklemmt
    CHECK(color(0x804020, ModTarget::Red, 0.25) == 0xC04020);
    CHECK(color(0x804020, ModTarget::Blue, 2.0) == 0x8040FF);
    CHECK(color(0x804020, ModTarget::Green, -1.0) == 0x800020);
    // Farbton: ein Drittel Umlauf macht aus Rot Gruen, ein ganzer nichts
    const std::uint32_t green = color(0xFF0000, ModTarget::Hue, 1.0 / 3.0);
    CHECK(channel(green, 1) == 255);
    CHECK(channel(green, 0) <= 1);
    CHECK(channel(green, 2) <= 1);
    // Helligkeit: bis zum Anschlag hell, Verhaeltnis der Kanaele bleibt
    const std::uint32_t bright = color(0x804020, ModTarget::Brightness, 1.0);
    CHECK(channel(bright, 0) == 255);
    CHECK(channel(bright, 1) == doctest::Approx(128).epsilon(0.02));
    CHECK(channel(bright, 2) == doctest::Approx(64).epsilon(0.04));
    CHECK(color(0x804020, ModTarget::Brightness, -1.0) == 0x000000);
    // `Wert` an einem Farbfeld gilt als Helligkeit
    CHECK(color(0x804020, ModTarget::Value, -1.0) == 0x000000);
    // Gegenprobe: Tiefe 0 laesst die Farbe bitgenau stehen
    CHECK(color(0x804021, ModTarget::Brightness, 0.0) == 0x804021);
    CHECK(color(0x804021, ModTarget::Hue, 0.0) == 0x804021);

    // Datei: das Ziel laeuft mit, an Zahlfeldern steht es nicht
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
    // Text: Live-Feld folgt dem Frame-Slot, die Lage (rastert neu) nur Init/Beat (E3)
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
    CHECK(kt.yShift == 12);  // aus Init angenommen
    CHECK(kt.xShift == 6);   // Frame 1 (frisch) angenommen, Frame 2 verworfen

    // Datei: die Skripte laufen mit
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
    // 18 Presets der Sammlung fuehren in Dynamic-Movement-Skripten eine eigene
    // Variable `blend`. Sie darf den Schalter „Blend" nicht umlegen; `wrap`
    // dagegen ist Feld und folgt dem Skript.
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
    // Das Punkt-Skript zaehlt seine Laeufe in reg20; ein Bloom-Skript dahinter
    // liest den Zaehler des Frames in ein Feld (radius 1..32).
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
    CHECK(points("", "") == 8);                    // Regler
    CHECK(points("n = 5;", "") == 5);              // n aus Init (AVS)
    CHECK(points("", "pointcount = 12;") == 12);   // Feldname wirkt
    CHECK(points("pointcount = 12;", "n = 6;") == 6);  // n hat das letzte Wort
}

TEST_CASE("Field control S86: selection field without a known range stays when a script is running")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // Clear.blend steht mit 0..0 in der Tabelle (Liste entsteht im Panel). Bis
    // S86 klemmte das Zuruecklesen jedes solche Feld auf 0, sobald der Knoten
    // irgendein Skript trug (bei der Liste: blendOut = Ignore = kein Bild).
    ClearParams c;
    c.blend = 2;
    c.frameCode = "zz = 1;";
    EffectParams p = c;
    const auto k = run(p, p.index());
    REQUIRE(k.has_value());
    CHECK(std::get<ClearParams>(*k).blend == 2);
    // … und laesst sich weiter per Skript setzen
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
        // Wurzel und Blatt sind beide Listen — nur das Blatt traegt Code
        const auto k = run(p, p.index());
        REQUIRE(k.has_value());
        return std::get<ListParams>(*k);
    };
    // Feldname 0..255 wirkt, solange alphain unberuehrt bleibt
    CHECK(list("inadjustalpha = 200; bufferout = 3; onbeatframes = 7;").inAdjustAlpha == 200);
    CHECK(list("inadjustalpha = 200; bufferout = 3; onbeatframes = 7;").bufferOut == 3);
    CHECK(list("inadjustalpha = 200; bufferout = 3; onbeatframes = 7;").onBeatFrames == 7);
    // alphain (0..1) gewinnt, abgeschnitten wie (int)(alphain*255)
    CHECK(list("inadjustalpha = 200; alphain = 0.5;").inAdjustAlpha == 127);
    // unberuehrt: Reglerwert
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
    // Das Skript schreibt alphaout fort und spiegelt den gesehenen Wert nach
    // reg10. AVS belegt alphaout jeden Frame neu vor: nach beliebig vielen
    // Frames steht 128/255 * 0.5 — nicht (0.5)^n.
    ListParams lp;
    lp.useCode = true;
    lp.frameCode = "reg10 = alphaout; alphaout = alphaout * 0.5;";
    ChainNode list;
    list.params = lp;
    ChainNode probe;  // liest reg10 ueber ein Parameter-Skript in ein Feld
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

    // Mit Modulation sieht das Skript den modulierten Wert (E5)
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
    // Fractal 2D zaehlt im Skript Frames mit und schreibt sie nach `power`.
    // Bis S85 stand jeder Reglerwert im Kompilier-Schnappschuss: ein Regler
    // baute den Host neu, Init lief wieder, der Zaehler begann bei 0.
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

    // Regler bewegen wie das Panel: Wert aendern + recompileChain
    std::get<Fractal2DParams>(vis.chain().children[0].params).colorScale = 7.5f;
    vis.recompileChain();
    vis.render(1.0f / 60.0f);
    MultiEffectVisualizer::setParamObserver({});
    const auto& k = std::get<Fractal2DParams>(*seen);
    CHECK(k.power == doctest::Approx(4.0));         // Zaehler lief weiter (kein Init)
    CHECK(k.colorScale == doctest::Approx(7.5));    // der bewegte Regler gilt
}

TEST_CASE("Field control F2: structure field does not follow the frame slot (E3) but the live field does")
{
    GlEnvironment gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    // Mesh Warp: gridx ist Struktur (Mesh neu bauen), mixamount ist live.
    MeshWarpParams mw;
    mw.gridX = 16;
    mw.mixAmount = 0.1;
    mw.frameCode = "gridx = gridx + 1; mixamount = mixamount + 0.1;";
    EffectParams p = mw;
    const auto copy = run(p, p.index());
    REQUIRE(copy.has_value());
    const auto& k = std::get<MeshWarpParams>(*copy);
    // Frame 1 ist frisch (Init-Frame): die Aenderung wird angenommen. Frame 2
    // ohne Beat: verworfen — es bleibt bei 17, nicht 18.
    CHECK(k.gridX == 17);
    CHECK(k.mixAmount == doctest::Approx(0.3));  // Gegenprobe: live folgt jedem Frame
}
