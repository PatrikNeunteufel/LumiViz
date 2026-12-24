/**
 * @file test_ShapeKnoten.cpp
 * @brief Klang aus einer Form, Stufe 19b: der Knoten Shape der Effect Chain
 *        (docs/audio/Shape_Konzept.md §10; Entscheide Patrik S121: V1 a bis V4 a)
 *
 * Der erste Fall misst nur: was ein Feld Per point und was die Form selbst je
 * Bild kosten. Er meldet Zahlen und prueft nur, dass es traegt. Danach die
 * aufbereitete Zeichnung (`shape/Zeichenform.hpp`, ohne Qt-Anwendung), der
 * Knoten in der Datei, und zwei Faelle mit einem GL-Kontext ohne Fenster: der
 * Knoten im Bild — mit eigenen Zeichnungen in einem Wegwerf-Ordner — und die
 * mitgelieferten Presets aus `asset/nodepresets/shape`.
 * `LUMIVIZ_SHAPE_KNOTEN_BILD=<datei.png>` legt je Preset ein Bild auf ein Blatt.
 */

#include <doctest.h>

#include "scripting/ScriptSlotHost.hpp"
#include "shape/Contour.hpp"
#include "shape/DrawShape.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"
#include "visualizers/multieffect/FieldBindings.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"

#include <QColor>
#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QPainter>
#include <QPainterPath>
#include <QStringList>
#include <QSurfaceFormat>
#include <QTemporaryDir>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

using lumi::scripting::ScriptSlotHost;
using Slot = ScriptSlotHost::Slot;
using namespace lumi::shape;
using namespace lumi::multieffect;

namespace
{

/// Eine feste Rechenarbeit, gegen die sich eine Messung vergleichen laesst:
/// drosselt der Rechner, dauert auch sie laenger (S106).
double clockProbeMs()
{
    const auto start = std::chrono::steady_clock::now();
    volatile double sum = 0.0;
    for (int i = 1; i <= 4'000'000; ++i) sum = sum + std::sqrt(static_cast<double>(i));
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

QPainterPath square(double left = 0.0, double top = 0.0, double edge = 100.0)
{
    QPainterPath filePath;
    filePath.moveTo(left, top);
    filePath.lineTo(left + edge, top);
    filePath.lineTo(left + edge, top + edge);
    filePath.lineTo(left, top + edge);
    filePath.closeSubpath();
    return filePath;
}

/// Zwei Quadrate nebeneinander: links Kennung 1 (blau), rechts Kennung 2 (rot).
/// Der Rahmen ist 300 breit und 100 hoch — eingepasst liegt das linke um
/// x = −2/3, das rechte um x = +2/3, beide mit der Kante 2/3.
Drawing twoSquares()
{
    Drawing z;
    z.title = QStringLiteral("Two squares");
    REQUIRE(z.newContour(square(0.0), QStringLiteral("Left"), QStringLiteral("#0000ff")) == 1);
    REQUIRE(z.newContour(square(200.0), QStringLiteral("Right"), QStringLiteral("#ff0000")) == 2);
    return z;
}

/// Der Ordner der eigenen Zeichnungen fuer einen Fall; danach wieder der echte.
struct OwnFolder
{
    QTemporaryDir tmp;
    OwnFolder()
    {
        REQUIRE(tmp.isValid());
        setOwnContourFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("contours")));
    }
    ~OwnFolder() { setOwnContourFolderForTests(QString()); }
};

/// Ein GL-Kontext ohne Fenster; `ok` = false, wo es keinen gibt (dann meldet der Fall es).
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

constexpr int kImage = 128;

double bright(const QImage& image, int x, int y)
{
    const QColor c = image.pixelColor(x, y);
    return std::max({c.redF(), c.greenF(), c.blueF()});
}

/// Wie viele Pixel des Ausschnitts leuchten.
int litPixels(const QImage& image, int x0, int y0, int x1, int y1)
{
    int number = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (bright(image, x, y) > 0.2) ++number;
    return number;
}
int litPixels(const QImage& image) { return litPixels(image, 0, 0, image.width(), image.height()); }

/// Leuchtet es in der Naehe dieser Stelle (ein Pixel Spiel fuer die Linienbreite)?
bool glowsAt(const QImage& image, int x, int y) { return litPixels(image, x - 2, y - 2, x + 3, y + 3) > 0; }

/// Die Kette Clear -> Shape.
ChainNode chain(const ShapeParams& shape)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    clear.params = ClearParams{};
    ChainNode nodes;
    nodes.params = shape;
    root.children.push_back(std::move(clear));
    root.children.push_back(std::move(nodes));
    return root;
}

/// Die kuerzeste von drei Messungen, mit der laengsten Taktprobe daneben.
template <typename Work>
void measure(const std::string& name, Work&& work)
{
    double best = 1.0e30;
    double bar = 0.0;
    for (int run = 0; run < 3; ++run)
    {
        bar = std::max(bar, clockProbeMs());
        const auto start = std::chrono::steady_clock::now();
        work();
        best = std::min(
            best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    MESSAGE(name << ": " << best << " ms per frame (clock probe " << bar << " ms)");
}

}  // namespace

TEST_CASE("Shape node measurement: Per point and the shape per frame")
{
    // --- Per point: das Skript von Wave Outline und Rainbow Outline zusammen, je Punkt
    //     vier Werte hinein und sechs heraus — wie es der Knoten taete
    ScriptSlotHost host("shape", {}, ScriptSlotHost::Dialect::Avs);
    host.setSource(Slot::Point, "r=1+v*0.3; x=x*r; y=y*r; red=0.5+0.5*sin(i*6.283); "
                                "green=0.5+0.5*sin(i*6.283+2.094); blue=0.5+0.5*sin(i*6.283+4.189);");
    REQUIRE_MESSAGE(host.compileAll(), host.lastError());
    auto& engine = host.engine();
    const auto perPoint = [&](int points) {
        double sum = 0.0;
        for (int p = 0; p < points; ++p)
        {
            const double i = static_cast<double>(p) / points;
            engine.setNumber("i", i);
            engine.setNumber("x", std::cos(i * 6.283));
            engine.setNumber("y", std::sin(i * 6.283));
            engine.setNumber("contour", 1.0);
            engine.setNumber("v", 0.25);
            engine.setNumber("red", 1.0);
            engine.setNumber("green", 1.0);
            engine.setNumber("blue", 1.0);
            engine.setNumber("skip", 0.0);
            host.run(Slot::Point);
            sum += engine.number("x") + engine.number("y") + engine.number("red") + engine.number("green") +
                     engine.number("blue") + engine.number("skip");
        }
        return sum;
    };
    double support = 0.0;
    for (const int points : {512, 4096, 4 * 4096})
        measure("Per point, " + std::to_string(points) + " Punkte", [&] { support += perPoint(points); });
    CHECK(std::isfinite(support));

    // --- die Form: umriss rechnet je Punkt jede Harmonische
    const Series r = series(normalized(sample(square())));
    REQUIRE(r.harmonics() == kHarmonicsMax);
    std::size_t pointsTotal = 0;
    for (const int points : {512, 4096})
        for (const double harmonics : {16.0, 64.0, 512.0})
            measure("umriss, " + std::to_string(points) + " Punkte, " + std::to_string(static_cast<int>(harmonics)) +
                      " Harmonics",
                  [&] { pointsTotal += outline(r, harmonics, points).size(); });
    CHECK(pointsTotal > 0);
}

TEST_CASE("Shape draw shape: fitted together — which contour is meant — outline and circles")
{
    Drawing drawing = twoSquares();
    DrawShape form = drawShape(drawing);
    REQUIRE(form.contours.size() == 2);

    // --- alle Konturen liegen gemeinsam in −1 … 1, jede an ihrer Stelle
    const auto frame = [](const DrawContour& k) {
        double l = 9.0, r = -9.0, u = 9.0, o = -9.0;
        for (const Point& p : k.points)
        {
            l = std::min(l, p.real());
            r = std::max(r, p.real());
            u = std::min(u, p.imag());
            o = std::max(o, p.imag());
        }
        return std::array<double, 4>{l, r, u, o};
    };
    const auto left = frame(form.contours[0]);
    const auto right = frame(form.contours[1]);
    CHECK(left[0] == doctest::Approx(-1.0));
    CHECK(left[1] == doctest::Approx(-1.0 / 3.0));
    CHECK(right[0] == doctest::Approx(1.0 / 3.0));
    CHECK(right[1] == doctest::Approx(1.0));
    CHECK(left[2] == doctest::Approx(-1.0 / 3.0));
    CHECK(left[3] == doctest::Approx(1.0 / 3.0));
    // die Farbe kommt aus der Datei
    CHECK(form.contours[0].blue == doctest::Approx(1.0f));
    CHECK(form.contours[0].red == doctest::Approx(0.0f));
    CHECK(form.contours[1].red == doctest::Approx(1.0f));

    // --- welche Kontur gemeint ist: 0 = jede mit Haken, sonst die eine Kennung
    CHECK(addressedContours(form, 0) == std::vector<std::size_t>{0, 1});
    CHECK(addressedContours(form, 2) == std::vector<std::size_t>{1});
    CHECK(addressedContours(form, 7).empty());
    drawing.contours[1].selected = false;
    DrawShape withoutCheckBox = drawShape(drawing);
    CHECK(addressedContours(withoutCheckBox, 0) == std::vector<std::size_t>{0});
    CHECK(addressedContours(withoutCheckBox, 2) == std::vector<std::size_t>{1});  // beim Namen genannt: auch ohne Haken
    // ohne Haken steht die andere trotzdem, wo sie stand
    CHECK(frame(withoutCheckBox.contours[0])[0] == doctest::Approx(-1.0));
    // eine leere Zeichnung ergibt eine leere Form
    CHECK(drawShape(Drawing{}).empty());

    // --- der Umriss: mit vielen Teiltoenen das Quadrat an seiner Stelle
    DrawContour& k = form.contours[1];
    const std::vector<Point>& fine = outlineOf(k, 512.0, 256);
    REQUIRE(fine.size() == 256);
    double l = 9.0, r = -9.0;
    for (const Point& p : fine)
    {
        l = std::min(l, p.real());
        r = std::max(r, p.real());
    }
    CHECK(l == doctest::Approx(1.0 / 3.0).epsilon(0.02));
    CHECK(r == doctest::Approx(1.0).epsilon(0.02));
    // gemerkt: dieselben Werte, dieselbe Liste; ein anderer Wert rechnet neu
    const Point* before = fine.data();
    CHECK(outlineOf(k, 512.0, 256).data() == before);
    const Point first = fine.front();
    CHECK(outlineOf(k, 1.0, 256).front() != first);
    CHECK(outlineOf(k, 1.0, 64).size() == 64);
    // mit einem Teilton ist das Quadrat ein Kreis um seine Mitte
    const std::vector<Point>& circle = outlineOf(k, 1.0, 64);
    const Point center{2.0 / 3.0, 0.0};
    const double radius = std::abs(circle.front() - center);
    CHECK(radius > 0.3);
    for (const Point& p : circle) CHECK(std::abs(p - center) == doctest::Approx(radius).epsilon(0.001));

    // --- die Kreise: jeder sitzt auf dem vorigen, die Spitze ist der Punkt des Umrisses
    for (const double roundTrip : {0.0, 0.3, 0.77})
    {
        const PhasorImage image = phasorImage(k, roundTrip, 8.0);
        REQUIRE(image.circles.size() == 16);  // +1, −1, … +8, −8
        REQUIRE(image.arms.size() == 17);
        CHECK(std::abs(image.arms.front() - center) < 1.0e-9);
        for (std::size_t n = 0; n < image.circles.size(); ++n)
        {
            CHECK(std::abs(image.circles[n].center - image.arms[n]) < 1.0e-12);
            CHECK(image.circles[n].radius == doctest::Approx(std::abs(image.arms[n + 1] - image.arms[n])));
        }
        CHECK(std::abs(image.arms.back() - value(k.series, roundTrip, 8.0, true)) < 1.0e-9);
    }
    // Harmonics laeuft weich: bei 2,5 spielt das dritte Paar halb mit
    const PhasorImage half = phasorImage(k, 0.1, 2.5);
    const PhasorImage whole = phasorImage(k, 0.1, 3.0);
    REQUIRE(half.circles.size() == 6);
    CHECK(half.circles[4].radius == doctest::Approx(whole.circles[4].radius * 0.5));
}

TEST_CASE("Shape node: the file — defaults; there and back; limits; the field table")
{
    CHECK(effectTypeKey(EffectParams{ShapeParams{}}) == "shape");
    CHECK(std::string(effectTypeName(EffectParams{ShapeParams{}})) == "Shape");

    ChainNode root;
    root.params = ListParams{};
    ChainNode leaf;
    ShapeParams sp;
    sp.shape = "user:mein_herz";
    sp.contour = 3;
    sp.harmonics = 12.5f;
    sp.points = 1024;
    sp.lineWidth = 3.5f;
    sp.xShift = -20.0f;
    sp.yShift = 15.0f;
    sp.size = 120.0f;
    sp.rotation = 90.0f;
    sp.useOwnColor = true;
    sp.color = 0x336699;
    sp.lineBlend = 3;
    sp.showCircles = true;
    sp.speed = 1.5f;
    sp.initCode = "t=0";
    sp.frameCode = "t=t+1";
    sp.beatCode = "size=100";
    sp.pointCode = "x=x*2";
    leaf.params = sp;
    root.children.push_back(leaf);
    const ChainNode back = chainFromJson(chainToJson(root), nullptr);
    REQUIRE(back.children.size() == 1);
    const auto& p = std::get<ShapeParams>(back.children[0].params);
    CHECK(p.shape == "user:mein_herz");
    CHECK(p.contour == 3);
    CHECK(p.harmonics == doctest::Approx(12.5f));
    CHECK(p.points == 1024);
    CHECK(p.lineWidth == doctest::Approx(3.5f));
    CHECK(p.xShift == doctest::Approx(-20.0f));
    CHECK(p.yShift == doctest::Approx(15.0f));
    CHECK(p.size == doctest::Approx(120.0f));
    CHECK(p.rotation == doctest::Approx(90.0f));
    CHECK(p.useOwnColor);
    CHECK(p.color == 0x336699u);
    CHECK(p.lineBlend == 3);
    CHECK(p.showCircles);
    CHECK(p.speed == doctest::Approx(1.5f));
    CHECK(p.initCode == "t=0");
    CHECK(p.frameCode == "t=t+1");
    CHECK(p.beatCode == "size=100");
    CHECK(p.pointCode == "x=x*2");

    // --- was ausserhalb liegt, kommt in seine Grenzen; was fehlt, ist die Vorgabe
    {
        QJsonObject file = chainToJson(root);
        QJsonObject rootNode = file.value(QStringLiteral("root")).toObject();
        QJsonArray children = rootNode.value(QStringLiteral("children")).toArray();
        REQUIRE(children.size() == 1);
        QJsonObject nodes = children[0].toObject();
        nodes[QStringLiteral("harmonics")] = 9999;
        nodes[QStringLiteral("points")] = 3;
        nodes[QStringLiteral("size")] = -5;
        nodes[QStringLiteral("lineBlend")] = 42;
        nodes[QStringLiteral("contour")] = -4;
        nodes.remove(QStringLiteral("speed"));
        nodes.remove(QStringLiteral("shape"));
        children[0] = nodes;
        rootNode[QStringLiteral("children")] = children;
        file[QStringLiteral("root")] = rootNode;
        const ChainNode loaded = chainFromJson(file, nullptr);
        REQUIRE(loaded.children.size() == 1);
        const auto& q = std::get<ShapeParams>(loaded.children[0].params);
        CHECK(q.harmonics == doctest::Approx(512.0f));
        CHECK(q.points == 16);
        CHECK(q.size == doctest::Approx(1.0f));
        CHECK(q.lineBlend == 9);
        CHECK(q.contour == 0);
        CHECK(q.speed == doctest::Approx(ShapeParams{}.speed));
        CHECK(q.shape == ShapeParams{}.shape);
    }

    // --- die Feldtabelle: eigener Skript-Host, jeder Regler ist Skriptvariable
    const fieldtable::Type* type = fieldtable::type(EffectParams{ShapeParams{}});
    REQUIRE(type != nullptr);
    CHECK(type->carrier == fieldtable::Carrier::OwnHost);
    for (const char* name : {"contour", "harmonics", "points", "linewidth", "xshift", "yshift", "size", "rotation",
                             "useowncolor", "color", "lineblend", "showcircles", "speed"})
    {
        CAPTURE(name);
        const bool da = std::any_of(type->fields.begin(), type->fields.end(),
                                    [name](const fieldtable::Field& f) { return f.name == name; });
        CHECK(da);
    }
    // aus dem Feld Frame steuerbar: kein Feld baut etwas Teures neu
    for (const fieldtable::Field& f : type->fields) CHECK(f.fieldClass == fieldtable::FieldClass::Live);
}

TEST_CASE("Shape node in the image: placement; size; rotation; color; Contour; the script fields; Show circles")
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

    // Zwei eigene Zeichnungen im Wegwerf-Ordner: ein rotes Quadrat, zwei Quadrate nebeneinander
    OwnFolder folder;
    {
        Drawing one;
        REQUIRE(one.newContour(square(), QStringLiteral("Square"), QStringLiteral("#ff0000")) == 1);
        REQUIRE(saveOwnDrawing(one, QStringLiteral("quadrat")));
        Drawing two = twoSquares();
        REQUIRE(saveOwnDrawing(two, QStringLiteral("zwei")));
    }

    MultiEffectVisualizer vis;
    vis.setChain(chain(ShapeParams{}));
    vis.initialize();
    vis.resize(QSize(kImage, kImage));
    gl.ctx.functions()->glViewport(0, 0, kImage, kImage);
    const float dt = 1.0f / 60.0f;
    const auto imageOf = [&](const ShapeParams& p, bool scriptsOn = true, int images = 1) {
        ChainNode k = chain(p);
        k.children[1].scriptsActive = scriptsOn;
        vis.setChain(std::move(k));
        for (int n = 0; n < images; ++n) vis.render(dt);
        return vis.debugGrabRootSurface();
    };

    // Das Quadrat fuellt eingepasst −1 … 1; mit Size 50 liegen seine Kanten bei 32 und 96.
    ShapeParams reason;
    reason.shape = "user:quadrat";
    reason.size = 50.0f;
    reason.harmonics = 512.0f;
    const QImage image = imageOf(reason);
    REQUIRE(!image.isNull());
    REQUIRE(image.width() == kImage);
    CHECK(glowsAt(image, 96, 64));
    CHECK(glowsAt(image, 32, 64));
    CHECK(glowsAt(image, 64, 32));
    CHECK(glowsAt(image, 64, 96));
    CHECK(glowsAt(image, 96, 96));  // die Ecke
    CHECK_FALSE(glowsAt(image, 64, 64));  // ein Umriss, keine Flaeche
    CHECK_FALSE(glowsAt(image, 10, 10));
    {
        // die Farbe der Kontur aus der Datei: rot
        double rot = 0.0, blue = 0.0;
        for (int x = 92; x <= 100; ++x)
        {
            rot = std::max(rot, static_cast<double>(image.pixelColor(x, 64).redF()));
            blue = std::max(blue, static_cast<double>(image.pixelColor(x, 64).blueF()));
        }
        CHECK(rot > 0.8);
        CHECK(blue < 0.1);
    }

    // --- Harmonics: mit einem Teilton ein Kreis — die Ecke bleibt dunkel
    {
        ShapeParams p = reason;
        p.harmonics = 1.0f;
        const QImage circle = imageOf(p);
        CHECK(litPixels(circle) > 50);
        CHECK_FALSE(glowsAt(circle, 96, 96));
    }
    // --- Rotation 45°: eine Spitze zeigt nach rechts, die Kantenmitte ist leer
    {
        ShapeParams p = reason;
        p.rotation = 45.0f;
        const QImage rotated = imageOf(p);
        CHECK(glowsAt(rotated, 109, 64));
        CHECK_FALSE(glowsAt(rotated, 96, 64));
    }
    // --- X shift 10 %: ein Zehntel der Breite nach rechts
    {
        ShapeParams p = reason;
        p.xShift = 10.0f;
        const QImage shifted = imageOf(p);
        CHECK(glowsAt(shifted, 109, 64));
        CHECK_FALSE(glowsAt(shifted, 96, 64));
    }
    // --- Y shift negativ: nach oben
    {
        ShapeParams p = reason;
        p.yShift = -20.0f;
        const QImage top = imageOf(p);
        CHECK(litPixels(top, 0, 0, kImage, 60) > litPixels(top, 0, 68, kImage, kImage));
    }
    // --- Use own color
    {
        ShapeParams p = reason;
        p.useOwnColor = true;
        p.color = 0x00FF00;
        const QImage green = imageOf(p);
        double g = 0.0, r = 0.0;
        for (int x = 92; x <= 100; ++x)
        {
            g = std::max(g, static_cast<double>(green.pixelColor(x, 64).greenF()));
            r = std::max(r, static_cast<double>(green.pixelColor(x, 64).redF()));
        }
        CHECK(g > 0.8);
        CHECK(r < 0.1);
    }
    // --- eine Zeichnung, die es nicht gibt: nichts, und nichts stuerzt
    {
        ShapeParams p = reason;
        p.shape = "user:gibt_es_nicht";
        CHECK(litPixels(imageOf(p)) == 0);
    }

    // --- Contour: 0 zeichnet beide, eine Kennung nur die eine, eine fremde nichts
    ShapeParams two = reason;
    two.shape = "user:zwei";
    {
        const QImage both = imageOf(two);
        CHECK(litPixels(both, 0, 0, 60, kImage) > 20);
        CHECK(litPixels(both, 68, 0, kImage, kImage) > 20);
        ShapeParams p = two;
        p.contour = 2;
        const QImage right = imageOf(p);
        CHECK(litPixels(right, 0, 0, 60, kImage) == 0);
        CHECK(litPixels(right, 68, 0, kImage, kImage) > 20);
        p.contour = 7;
        CHECK(litPixels(imageOf(p)) == 0);
    }

    // --- Frame: ein Skript setzt einen Regler
    {
        ShapeParams p = reason;
        p.frameCode = "size=25";
        const QImage tiny = imageOf(p);
        CHECK(glowsAt(tiny, 80, 64));
        CHECK_FALSE(glowsAt(tiny, 96, 64));
        // Script active aus: der Regler gilt
        const QImage without = imageOf(p, /*skripteAn=*/false);
        CHECK(glowsAt(without, 96, 64));
    }
    // --- Init laeuft einmal, Frame schreibt fort: Harmonics waechst weich aus dem Kreis
    {
        ShapeParams p = reason;
        p.initCode = "harmonics=1";
        p.frameCode = "harmonics=harmonics+0.5";
        CHECK_FALSE(glowsAt(imageOf(p, true, 1), 96, 96));
        CHECK(glowsAt(imageOf(p, true, 400), 96, 96));
    }
    // --- Beat
    {
        ShapeParams p = reason;
        p.beatCode = "rotation=45";
        vis.setBeatPeriodOverride(1);
        const QImage rotated = imageOf(p);
        vis.setBeatPeriodOverride(0);
        CHECK(glowsAt(rotated, 109, 64));
    }
    // --- Point: x und y je Punkt, y nach unten wie bei SuperScope
    {
        ShapeParams p = reason;
        p.pointCode = "x=x*0.5";
        const QImage narrow = imageOf(p);
        CHECK(glowsAt(narrow, 80, 64));
        CHECK(glowsAt(narrow, 64, 32));
        CHECK_FALSE(glowsAt(narrow, 96, 64));
        p.pointCode = "y=y-0.4";
        const QImage top = imageOf(p);
        CHECK(litPixels(top, 0, 0, kImage, 60) > litPixels(top, 0, 68, kImage, kImage));
        p.pointCode = "skip=1";
        CHECK(litPixels(imageOf(p)) == 0);
        p.pointCode = "skip = above(i, 0.5);";  // Beispiel im Handbuch §11
        const int half = litPixels(imageOf(p));
        CHECK(half > 50);
        CHECK(half < litPixels(image) * 3 / 4);
    }
    // --- die Beispiele des Handbuchs (§11 Shape), woertlich
    {
        // Beat laesst die Form zusammenfallen, Frame laesst sie wieder scharf werden
        ShapeParams p = reason;
        p.beatCode = "harmonics = 3;";
        p.frameCode = "harmonics = harmonics + (64 - harmonics) * 0.06;";
        vis.setBeatPeriodOverride(1);
        CHECK_FALSE(glowsAt(imageOf(p, true, 5), 96, 96));  // jeder Beat: drei Teiltoene, die Ecke fehlt
        vis.setBeatPeriodOverride(0);
        CHECK(glowsAt(imageOf(p, true, 200), 96, 96));  // ohne Beat waechst es auf 64
        // die Wellenform schiebt jeden Punkt nach aussen: mit v = 1 um 35 %
        ShapeParams q = reason;
        q.pointCode = "r = 1 + v * 0.35; x = x * r; y = y * r;";
        const std::vector<float> spectrum(2 * 512, 0.0f);
        const std::vector<float> waveform(2 * 512, 1.0f);
        vis.setChain(chain(q));
        vis.updateAudioStereo(spectrum.data(), 512, waveform.data(), 512, 2);
        vis.render(dt);
        const QImage farEnd = vis.debugGrabRootSurface();
        CHECK(glowsAt(farEnd, 107, 64));  // 64 + 32 * 1,35
        CHECK_FALSE(glowsAt(farEnd, 96, 64));
        const std::vector<float> still(2 * 512, 0.0f);
        vis.updateAudioStereo(spectrum.data(), 512, still.data(), 512, 2);
    }
    // --- Point: `contour` nennt die Kontur, die gerade gezeichnet wird — und die Wahl bleibt
    {
        ShapeParams p = two;
        p.pointCode = "red=if(equal(contour,2),0,1); green=if(equal(contour,2),1,0); blue=0;";
        const QImage colored = imageOf(p, true, 3);
        double leftRed = 0.0, leftGreen = 0.0, rightRed = 0.0, rightGreen = 0.0;
        for (int y = 0; y < kImage; ++y)
            for (int x = 0; x < kImage; ++x)
            {
                const QColor c = colored.pixelColor(x, y);
                double& rot = x < 64 ? leftRed : rightRed;
                double& green = x < 64 ? leftGreen : rightGreen;
                rot = std::max(rot, static_cast<double>(c.redF()));
                green = std::max(green, static_cast<double>(c.greenF()));
            }
        CHECK(leftRed > 0.8);
        CHECK(leftGreen < 0.1);
        CHECK(rightGreen > 0.8);
        CHECK(rightRed < 0.1);
    }
    // --- Show circles: Kreise und Arme kommen dazu, der erste Arm beginnt in der Mitte
    {
        ShapeParams p = reason;
        p.harmonics = 8.0f;
        const int without = litPixels(imageOf(p));
        p.showCircles = true;
        p.speed = 0.0f;
        const QImage with = imageOf(p);
        CHECK(litPixels(with) > without + 50);
        CHECK(glowsAt(with, 64, 64));
    }

    vis.cleanup();
    gl.ctx.doneCurrent();
}

TEST_CASE("Shape node: the nine bundled presets load and compile and draw")
{
    static int argc = 1;
    static char arg0[] = "UnitTests";
    static char* argv[] = {arg0, nullptr};
    QGuiApplication app(argc, argv);

    const auto entries = nodepresets::list(QStringLiteral("shape"));
    // Entscheid V3 a (Patrik S121): Heart, Epicycles, Harmonics Sweep, Beat Harmonics, Beat Pulse,
    // Bass Spin, Wave Outline, Rainbow Outline, Contour Switch — wer eines dazulegt, stellt die Zahl nach
    REQUIRE(entries.size() == 9);

    std::vector<std::pair<QString, ShapeParams>> presets;
    for (const nodepresets::Entry& e : entries)
    {
        CAPTURE(e.name.toStdString());
        EffectParams params{ShapeParams{}};
        QStringList report;
        REQUIRE(nodepresets::load(e.path, QStringLiteral("shape"), params, &report));
        const ShapeParams& p = std::get<ShapeParams>(params);
        // die Form gibt es, und die genannte Kontur auch
        Drawing drawing;
        REQUIRE(getDrawing(QString::fromStdString(p.shape), drawing));
        if (p.contour != 0) CHECK(drawing.find(p.contour) != nullptr);
        // jedes Skriptfeld uebersetzt
        ScriptSlotHost host("shape", {}, ScriptSlotHost::Dialect::Avs);
        host.setSource(Slot::Init, p.initCode);
        host.setSource(Slot::Frame, p.frameCode);
        host.setSource(Slot::Beat, p.beatCode);
        host.setSource(Slot::Point, p.pointCode);
        CHECK_MESSAGE(host.compileAll(), host.lastError());
        presets.emplace_back(e.name, p);
    }

    GlWithoutWindow gl;
    if (!gl.ok)
    {
        MESSAGE("No GL context possible (headless?) — the drawing skipped");
        return;
    }
    constexpr int kTile = 256;
    MultiEffectVisualizer vis;
    vis.setChain(chain(ShapeParams{}));
    vis.initialize();
    vis.resize(QSize(kTile, kTile));
    gl.ctx.functions()->glViewport(0, 0, kTile, kTile);
    vis.setBeatPeriodOverride(12);  // ein Beat alle zwoelf Bilder
    QImage leaf(3 * kTile, 3 * kTile, QImage::Format_RGB32);
    leaf.fill(Qt::black);
    QPainter painter(&leaf);
    painter.setPen(Qt::white);
    int slot = 0;
    for (const auto& [name, p] : presets)
    {
        CAPTURE(name.toStdString());
        vis.setChain(chain(p));
        for (int n = 0; n < 40; ++n) vis.render(1.0f / 60.0f);
        const QImage image = vis.debugGrabRootSurface();
        REQUIRE(!image.isNull());
        CHECK(litPixels(image) > 100);
        const QPoint corner((slot % 3) * kTile, (slot / 3) * kTile);
        painter.drawImage(corner, image);
        painter.drawText(corner + QPoint(6, 14), name);
        ++slot;
    }
    painter.end();
    const QString target = qEnvironmentVariable("LUMIVIZ_SHAPE_KNOTEN_BILD");
    if (!target.isEmpty())
    {
        CHECK(leaf.save(target));
        MESSAGE("Sheet of the presets: " << target.toStdString());
    }
    vis.cleanup();
    gl.ctx.doneCurrent();
}
