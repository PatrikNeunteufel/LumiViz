/**
 * @file test_XyScopeNode.cpp
 * @brief Sound from a shape, stage 19d: the node XY Scope of the effect chain —
 *        left against right, one point per sample
 *        (docs/audio/Shape_Konzept.md §10; decisions by Patrik M1 a, S120, and
 *        V4 a, X1 a, S121)
 *
 * The node in the file and in the field table, then with a GL context
 * without a window in the image: the test gives the visualizer computed stereo blocks
 * (a circle of sine and cosine, a mono tone, two alternating points).
 * `LUMIVIZ_XY_SCOPE_IMAGE=<datei.png>` stores a sheet with six settings.
 */

#include <doctest.h>

#include "scripting/ScriptSlotHost.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"
#include "visualizers/multieffect/FieldBindings.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"

#include <QColor>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QPainter>
#include <QStringList>
#include <QSurfaceFormat>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

using namespace lumi::multieffect;

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr int kImage = 128;
constexpr int kValueCount = 512;

/// A GL context without a window; `ok` = false where there is none (the case then reports it).
struct GlWithoutWindow
{
    QOpenGLContext ctx;
    QOffscreenSurface surface;
    bool ok = false;
    GlWithoutWindow()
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

double bright(const QImage& image, int x, int y)
{
    const QColor c = image.pixelColor(x, y);
    return std::max({c.redF(), c.greenF(), c.blueF()});
}

int litPixels(const QImage& image, int x0, int y0, int x1, int y1)
{
    int number = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (bright(image, x, y) > 0.2) ++number;
    return number;
}
int litPixels(const QImage& image) { return litPixels(image, 0, 0, image.width(), image.height()); }
bool glowsAt(const QImage& image, int x, int y) { return litPixels(image, x - 2, y - 2, x + 3, y + 3) > 0; }

/// The chain Clear -> XY Scope.
ChainNode chain(const XyScopeParams& scope)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    clear.params = ClearParams{};
    ChainNode nodes;
    nodes.params = scope;
    root.children.push_back(std::move(clear));
    root.children.push_back(std::move(nodes));
    return root;
}

/// A stereo block, interleaved (left, right, left, …).
using Block = std::vector<float>;

/// Left cosine, right sine: a circle with the radius `radius`.
Block circle(double radius = 1.0)
{
    Block b(2 * kValueCount);
    for (int n = 0; n < kValueCount; ++n)
    {
        const double a = 2.0 * kPi * n / (kValueCount - 1);
        b[static_cast<std::size_t>(2 * n)] = static_cast<float>(radius * std::cos(a));
        b[static_cast<std::size_t>(2 * n + 1)] = static_cast<float>(radius * std::sin(a));
    }
    return b;
}

/// Both sides the same, from −1 to 1: a mono tone.
Block mono()
{
    Block b(2 * kValueCount);
    for (int n = 0; n < kValueCount; ++n)
    {
        const auto w = static_cast<float>(-1.0 + 2.0 * n / (kValueCount - 1));
        b[static_cast<std::size_t>(2 * n)] = w;
        b[static_cast<std::size_t>(2 * n + 1)] = w;
    }
    return b;
}

/// Left alternating −1 and 1, right silent: two points between which the line travels back and forth.
Block twoPoints()
{
    Block b(2 * kValueCount, 0.0f);
    for (int n = 0; n < kValueCount; ++n) b[static_cast<std::size_t>(2 * n)] = n % 2 == 0 ? -1.0f : 1.0f;
    return b;
}

}  // namespace

TEST_CASE("XY Scope node: the file — defaults; there and back; limits; the field table")
{
    CHECK(effectTypeKey(EffectParams{XyScopeParams{}}) == "xyScope");
    CHECK(std::string(effectTypeName(EffectParams{XyScopeParams{}})) == "XY Scope");

    ChainNode root;
    root.params = ListParams{};
    ChainNode leaf;
    XyScopeParams sp;
    sp.gain = 2.5f;
    sp.drawMode = 1;
    sp.lineWidth = 3.5f;
    sp.rotate45 = true;
    sp.xShift = -20.0f;
    sp.yShift = 15.0f;
    sp.size = 120.0f;
    sp.colorSource = 1;
    sp.colors = {0xFF0000, 0x00FF00};
    sp.gradientPreset = "Fire";
    sp.lineBlend = 3;
    sp.initCode = "t=0";
    sp.frameCode = "t=t+1";
    sp.beatCode = "gain=4";
    sp.pointCode = "x=x*2";
    leaf.params = sp;
    root.children.push_back(leaf);
    const ChainNode back = chainFromJson(chainToJson(root), nullptr);
    REQUIRE(back.children.size() == 1);
    const auto& p = std::get<XyScopeParams>(back.children[0].params);
    CHECK(p.gain == doctest::Approx(2.5f));
    CHECK(p.drawMode == 1);
    CHECK(p.lineWidth == doctest::Approx(3.5f));
    CHECK(p.rotate45);
    CHECK(p.xShift == doctest::Approx(-20.0f));
    CHECK(p.yShift == doctest::Approx(15.0f));
    CHECK(p.size == doctest::Approx(120.0f));
    CHECK(p.colorSource == 1);
    CHECK(p.colors == std::vector<uint32_t>{0xFF0000, 0x00FF00});
    CHECK(p.gradientPreset == "Fire");
    CHECK(p.lineBlend == 3);
    CHECK(p.initCode == "t=0");
    CHECK(p.frameCode == "t=t+1");
    CHECK(p.beatCode == "gain=4");
    CHECK(p.pointCode == "x=x*2");

    // --- what lies outside is brought within its limits; what is missing is the default
    {
        QJsonObject file = chainToJson(root);
        QJsonObject rootNode = file.value(QStringLiteral("root")).toObject();
        QJsonArray children = rootNode.value(QStringLiteral("children")).toArray();
        REQUIRE(children.size() == 1);
        QJsonObject nodes = children[0].toObject();
        nodes[QStringLiteral("gain")] = 9999;
        nodes[QStringLiteral("drawMode")] = 7;
        nodes[QStringLiteral("size")] = -5;
        nodes[QStringLiteral("lineBlend")] = 42;
        nodes.remove(QStringLiteral("colors"));
        nodes.remove(QStringLiteral("gradientPreset"));
        children[0] = nodes;
        rootNode[QStringLiteral("children")] = children;
        file[QStringLiteral("root")] = rootNode;
        const ChainNode loaded = chainFromJson(file, nullptr);
        REQUIRE(loaded.children.size() == 1);
        const auto& q = std::get<XyScopeParams>(loaded.children[0].params);
        CHECK(q.gain == doctest::Approx(16.0f));
        CHECK(q.drawMode == 1);
        CHECK(q.size == doctest::Approx(1.0f));
        CHECK(q.lineBlend == 9);
        CHECK(q.colors == XyScopeParams{}.colors);
        CHECK(q.gradientPreset == XyScopeParams{}.gradientPreset);
    }

    // --- the field table: own script host, every control with a number is a script variable
    const fieldtable::Type* type = fieldtable::type(EffectParams{XyScopeParams{}});
    REQUIRE(type != nullptr);
    CHECK(type->carrier == fieldtable::Carrier::OwnHost);
    for (const char* name : {"gain", "drawmode", "linewidth", "rotate45", "xshift", "yshift", "size", "colorsource", "lineblend"})
    {
        CAPTURE(name);
        const bool present = std::any_of(type->fields.begin(), type->fields.end(),
                                    [name](const fieldtable::Field& f) { return f.name == name; });
        CHECK(present);
    }
    for (const fieldtable::Field& f : type->fields) CHECK(f.fieldClass == fieldtable::FieldClass::Live);
}

TEST_CASE("XY Scope node in the image: left against right — Gain; Rotate 45; Draw; color; placement; the script fields")
{
    static int argc = 1;
    static char arg0[] = "UnitTests";
    static char* argv[] = {arg0, nullptr};
    QGuiApplication app(argc, argv);
    GlWithoutWindow gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — skipped");
        return;
    }

    MultiEffectVisualizer vis;
    vis.setChain(chain(XyScopeParams{}));
    vis.initialize();
    vis.resize(QSize(kImage, kImage));
    gl.ctx.functions()->glViewport(0, 0, kImage, kImage);
    const float dt = 1.0f / 60.0f;
    const std::vector<float> spectrum(2 * kValueCount, 0.0f);
    const auto imageOf = [&](const XyScopeParams& p, const Block& block, bool scriptsOn = true, int images = 1) {
        ChainNode k = chain(p);
        k.children[1].scriptsActive = scriptsOn;
        vis.setChain(std::move(k));
        vis.updateAudioStereo(spectrum.data(), kValueCount, block.data(), kValueCount, 2);
        for (int n = 0; n < images; ++n) vis.render(dt);
        return vis.debugGrabRootSurface();
    };

    // Full scale fills half the side with Size 50: the circle has the radius 32 around the center.
    XyScopeParams reason;
    reason.size = 50.0f;
    reason.colors = {0xFF0000};
    const QImage image = imageOf(reason, circle());
    REQUIRE(!image.isNull());
    REQUIRE(image.width() == kImage);
    CHECK(glowsAt(image, 96, 64));
    CHECK(glowsAt(image, 32, 64));
    CHECK(glowsAt(image, 64, 32));
    CHECK(glowsAt(image, 64, 96));
    CHECK_FALSE(glowsAt(image, 64, 64));
    CHECK_FALSE(glowsAt(image, 96, 96));  // a circle, not a square
    {
        // the color from the table: red
        double rot = 0.0, blue = 0.0;
        for (int x = 92; x <= 100; ++x)
        {
            rot = std::max(rot, static_cast<double>(image.pixelColor(x, 64).redF()));
            blue = std::max(blue, static_cast<double>(image.pixelColor(x, 64).blueF()));
        }
        CHECK(rot > 0.8);
        CHECK(blue < 0.1);
    }

    // --- right points upwards: a point with left 0 and right 1 lies above the center
    {
        Block top(2 * kValueCount, 0.0f);
        for (int n = 0; n < kValueCount; ++n) top[static_cast<std::size_t>(2 * n + 1)] = n % 2 == 0 ? 0.0f : 1.0f;
        const QImage tick = imageOf(reason, top);
        CHECK(glowsAt(tick, 64, 40));
        CHECK_FALSE(glowsAt(tick, 64, 88));
    }
    // --- Gain: half the deflection
    {
        XyScopeParams p = reason;
        p.gain = 0.5f;
        const QImage tiny = imageOf(p, circle());
        CHECK(glowsAt(tiny, 80, 64));
        CHECK_FALSE(glowsAt(tiny, 96, 64));
        // and a soft tone with Gain 2 fills again
        p.gain = 2.0f;
        CHECK(glowsAt(imageOf(p, circle(0.5)), 96, 64));
    }
    // --- Mono: a diagonal from bottom left to top right; with Rotate 45 it stands vertical
    {
        const QImage oblique = imageOf(reason, mono());
        CHECK(glowsAt(oblique, 80, 48));
        CHECK(glowsAt(oblique, 48, 80));
        CHECK_FALSE(glowsAt(oblique, 80, 80));
        XyScopeParams p = reason;
        p.rotate45 = true;
        const QImage vertical = imageOf(p, mono());
        CHECK(glowsAt(vertical, 64, 32));
        CHECK(glowsAt(vertical, 64, 96));
        CHECK_FALSE(glowsAt(vertical, 80, 48));
        CHECK(litPixels(vertical, 0, 0, 58, kImage) == 0);
    }
    // --- Draw: Lines connects the samples, Dots places one point per value
    {
        const QImage lines = imageOf(reason, twoPoints());
        CHECK(glowsAt(lines, 64, 64));
        XyScopeParams p = reason;
        p.drawMode = 1;
        p.lineWidth = 4.0f;
        const QImage points = imageOf(p, twoPoints());
        CHECK_FALSE(glowsAt(points, 64, 64));
        CHECK(glowsAt(points, 32, 64));
        CHECK(glowsAt(points, 96, 64));
    }
    // --- X shift, Y shift, Size
    {
        XyScopeParams p = reason;
        p.xShift = 10.0f;
        const QImage right = imageOf(p, circle());
        CHECK(glowsAt(right, 109, 64));
        CHECK_FALSE(glowsAt(right, 96, 64));
        p = reason;
        p.yShift = -20.0f;
        const QImage top = imageOf(p, circle());
        CHECK(litPixels(top, 0, 0, kImage, 40) > litPixels(top, 0, 88, kImage, kImage));
        p = reason;
        p.size = 25.0f;
        CHECK(glowsAt(imageOf(p, circle()), 80, 64));
    }
    // --- Color from: the table gives one color for the whole line, the gradient runs along it
    const auto hues = [](const QImage& b) {
        // the largest distance between two lit pixels, measured in hue
        double smallest = 2.0, largest = -1.0;
        for (int y = 0; y < b.height(); ++y)
            for (int x = 0; x < b.width(); ++x)
            {
                const QColor c = b.pixelColor(x, y);
                if (std::max({c.redF(), c.greenF(), c.blueF()}) < 0.5) continue;
                const double share = c.redF() / (c.redF() + c.greenF() + c.blueF());
                smallest = std::min(smallest, share);
                largest = std::max(largest, share);
            }
        return largest - smallest;
    };
    {
        CHECK(hues(image) < 0.05);
        XyScopeParams p = reason;
        p.colorSource = 1;
        p.gradientPreset = "Neon";
        p.lineBlend = 0;  // replace: start and end of the circle lie on top of each other
        CHECK(hues(imageOf(p, circle())) > 0.2);
    }

    // --- Frame, Beat: a script sets a control; Script active off: the control applies
    {
        XyScopeParams p = reason;
        p.frameCode = "gain=0.5";
        const QImage tiny = imageOf(p, circle());
        CHECK(glowsAt(tiny, 80, 64));
        CHECK_FALSE(glowsAt(tiny, 96, 64));
        CHECK(glowsAt(imageOf(p, circle(), /*scriptsOn=*/false), 96, 64));
        p = reason;
        p.beatCode = "rotate45=1";
        vis.setBeatPeriodOverride(1);
        const QImage rotated = imageOf(p, mono());
        vis.setBeatPeriodOverride(0);
        CHECK(glowsAt(rotated, 64, 32));
    }
    // --- Point: x is left, y is right; color and skip per point
    {
        XyScopeParams p = reason;
        p.pointCode = "x=0";
        const QImage vertical = imageOf(p, circle());
        CHECK(glowsAt(vertical, 64, 32));
        CHECK_FALSE(glowsAt(vertical, 96, 64));
        p.pointCode = "y=y*0.5";
        const QImage flat = imageOf(p, circle());
        CHECK(glowsAt(flat, 96, 64));
        CHECK(glowsAt(flat, 64, 48));
        CHECK_FALSE(glowsAt(flat, 64, 32));
        p.pointCode = "skip=1";
        CHECK(litPixels(imageOf(p, circle())) == 0);
        p.pointCode = "skip=above(i,0.5)";
        const QImage half = imageOf(p, circle());
        CHECK(glowsAt(half, 64, 32));        // the first half: the upper arc (right positive = up)
        CHECK_FALSE(glowsAt(half, 64, 96));
        p.pointCode = "red=0; green=1; blue=0;";
        const QImage green = imageOf(p, circle());
        double g = 0.0, r = 0.0;
        for (int x = 92; x <= 100; ++x)
        {
            g = std::max(g, static_cast<double>(green.pixelColor(x, 64).greenF()));
            r = std::max(r, static_cast<double>(green.pixelColor(x, 64).redF()));
        }
        CHECK(g > 0.8);
        CHECK(r < 0.1);
    }
    // --- the examples of the manual (§11 XY Scope), verbatim
    {
        // the beat inflates the image, afterwards it falls back
        XyScopeParams p = reason;
        p.beatCode = "gain = 2.5;";
        p.frameCode = "gain = gain + (1 - gain) * 0.12;";
        vis.setBeatPeriodOverride(1);
        CHECK(glowsAt(imageOf(p, circle(0.4), true, 3), 96, 64));  // 0.4 times 2.5: full scale
        vis.setBeatPeriodOverride(0);
        CHECK(glowsAt(imageOf(p, circle(0.4), true, 120), 77, 64));  // without a beat back to 0.4
        // only the left side, spread over the height: an oscilloscope made of the scope
        XyScopeParams q = reason;
        q.pointCode = "y = x; x = i * 2 - 1;";
        const QImage waveform = imageOf(q, mono());
        CHECK(glowsAt(waveform, 80, 48));  // the ramp of the mono tone runs from bottom left to top right
        CHECK(glowsAt(waveform, 34, 94));
    }
    // --- silence: nothing crashes, at most one point in the center
    {
        const Block silent(2 * kValueCount, 0.0f);
        CHECK(litPixels(imageOf(reason, silent)) < 30);
    }

    // --- the six bundled presets (decision X2 a, Patrik S121): Goniometer, Lissajous,
    //     Beat Zoom, Slow Spin, Rainbow Trace, Corner Meter — load, compile, draw;
    //     whoever adds one adjusts the number
    std::vector<std::pair<QString, XyScopeParams>> presets;
    {
        const auto entries = nodepresets::list(QStringLiteral("xyScope"));
        REQUIRE(entries.size() == 6);
        vis.setBeatPeriodOverride(12);
        for (const nodepresets::Entry& e : entries)
        {
            CAPTURE(e.name.toStdString());
            EffectParams params{XyScopeParams{}};
            QStringList report;
            REQUIRE(nodepresets::load(e.path, QStringLiteral("xyScope"), params, &report));
            const XyScopeParams& p = std::get<XyScopeParams>(params);
            lumi::scripting::ScriptSlotHost host("xyscope", {}, lumi::scripting::ScriptSlotHost::Dialect::Avs);
            using Slot = lumi::scripting::ScriptSlotHost::Slot;
            host.setSource(Slot::Init, p.initCode);
            host.setSource(Slot::Frame, p.frameCode);
            host.setSource(Slot::Beat, p.beatCode);
            host.setSource(Slot::Point, p.pointCode);
            CHECK_MESSAGE(host.compileAll(), host.lastError());
            CHECK(litPixels(imageOf(p, circle(0.8), true, 30)) > 20);
            presets.emplace_back(e.name, p);
        }
        vis.setBeatPeriodOverride(0);
    }

    // --- one sheet: six settings, among them the six presets
    if (const QString target = qEnvironmentVariable("LUMIVIZ_XY_SCOPE_IMAGE"); !target.isEmpty())
    {
        // a tone with two frequencies: three oscillations on the left, two on the right
        Block figure(2 * kValueCount);
        for (int n = 0; n < kValueCount; ++n)
        {
            const double a = 2.0 * kPi * n / (kValueCount - 1);
            figure[static_cast<std::size_t>(2 * n)] = static_cast<float>(0.9 * std::sin(3.0 * a));
            figure[static_cast<std::size_t>(2 * n + 1)] = static_cast<float>(0.9 * std::sin(2.0 * a + 0.5));
        }
        constexpr int kTile = 256;
        vis.resize(QSize(kTile, kTile));
        gl.ctx.functions()->glViewport(0, 0, kTile, kTile);
        QImage leaf(3 * kTile, 4 * kTile, QImage::Format_RGB32);
        leaf.fill(Qt::black);
        QPainter painter(&leaf);
        painter.setPen(Qt::white);
        int slot = 0;
        const auto tile = [&](const QString& name, const XyScopeParams& p, const Block& block, int images = 1) {
            const QImage single = imageOf(p, block, true, images);
            const QPoint corner((slot % 3) * kTile, (slot / 3) * kTile);
            painter.drawImage(corner, single);
            painter.drawText(corner + QPoint(6, 14), name);
            ++slot;
        };
        XyScopeParams p;
        tile("Lines, table (defaults)", p, figure);
        p.colorSource = 1;
        tile("Lines, gradient Neon", p, figure);
        p.drawMode = 1;
        p.lineWidth = 3.0f;
        tile("Dots, gradient", p, figure);
        p = XyScopeParams{};
        p.rotate45 = true;
        tile("Mono, Rotate 45", p, mono());
        p = XyScopeParams{};
        p.pointCode = "a=6.2832*i; red=0.5+0.5*sin(a); green=0.5+0.5*sin(a+2.094); blue=0.5+0.5*sin(a+4.189);";
        tile("Point: colour by i", p, circle(0.9));
        p = XyScopeParams{};
        p.size = 30.0f;
        p.xShift = 33.0f;
        p.yShift = -33.0f;
        p.rotate45 = true;
        p.drawMode = 1;
        tile("Small, in the corner", p, figure);
        vis.setBeatPeriodOverride(12);
        for (const auto& [name, preset] : presets) tile(QStringLiteral("Preset: ") + name, preset, figure, 40);
        vis.setBeatPeriodOverride(0);
        painter.end();
        CHECK(leaf.save(target));
        MESSAGE("Blatt: " << target.toStdString());
    }

    vis.cleanup();
    gl.ctx.doneCurrent();
}
