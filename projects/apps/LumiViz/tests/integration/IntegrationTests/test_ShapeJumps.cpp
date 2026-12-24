/**
 * @file test_ShapeJumps.cpp
 * @brief Sound from a shape, stage 20d: several contours — the three kinds
 *        of jumps in the tone, Bridge and Use as in the window Edit shape, Save
 *        with Layers in the Creator and the colors of the layers
 *        (docs/audio/Shape_Konzept.md §6, §8a, §9; decisions by Patrik B1,
 *        B2 d, G1 a, G2 a, S120, and L1 a, F1 a, S122)
 *
 * Without sound and without a shown window; own shapes and instruments in
 * throwaway folders. `LUMIVIZ_SHAPE_SPRUENGE_BILD=<datei.png>` stores an image of the
 * window with bridges and one of the Creator with colored layers
 * (`_creator`).
 */

#include <doctest.h>

#include "loop/ShapeWindow.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "shape/Contour.hpp"
#include "shape/ToneShape.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"

#include <QApplication>
#include <QDir>
#include <QJsonArray>
#include <QLabel>
#include <QLineF>
#include <QListWidget>
#include <QRadioButton>
#include <QTemporaryDir>

#include <cmath>
#include <vector>

using namespace lumi::loop;
namespace shape = lumi::shape;

namespace
{

QPainterPath square(double x, double y, double side = 20.0)
{
    QPainterPath filePath;
    filePath.addRect(x, y, side, side);
    return filePath;
}

double totalLength(const std::vector<std::pair<QPointF, QPointF>>& lines)
{
    double sum = 0.0;
    for (const auto& [from, to] : lines) sum += QLineF(from, to).length();
    return sum;
}

struct OwnFolders
{
    QTemporaryDir tmp;
    OwnFolders()
    {
        REQUIRE(tmp.isValid());
        shape::setOwnContourFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("contours")));
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
    }
    ~OwnFolders()
    {
        shape::setOwnContourFolderForTests(QString());
        setOwnInstrumentFolderForTests(QString());
    }
};

}  // namespace

TEST_CASE("Shape jumps: in the order of the list; by the shortest paths; by hand — and no rings")
{
    shape::Drawing z;
    z.usage = shape::Usage::OnePath;

    // --- two squares in list order: two jumps, each from edge to edge (30)
    const int a = z.newContour(square(0.0, 0.0));
    const int b = z.newContour(square(50.0, 0.0));
    auto lines = shape::jumpLines(z);
    REQUIRE(lines.size() == 2);
    CHECK(QLineF(lines[0].first, lines[0].second).length() == doctest::Approx(30.0).epsilon(0.02));
    CHECK(QLineF(lines[1].first, lines[1].second).length() == doctest::Approx(30.0).epsilon(0.02));
    CHECK(shape::toneShape(z, 0).contours.size() == 2);
    // a single contour: no jump
    CHECK(shape::jumpLines(shape::Drawing{}).empty());

    // --- Shortest: four squares at the corners, the list in a zigzag — the shortest paths are shorter
    shape::Drawing corners;
    corners.usage = shape::Usage::OnePath;
    (void)corners.newContour(square(0.0, 0.0));
    (void)corners.newContour(square(100.0, 100.0));
    (void)corners.newContour(square(100.0, 0.0));
    (void)corners.newContour(square(0.0, 100.0));
    const double list = totalLength(shape::jumpLines(corners));
    corners.jumps = shape::Jumps::Shortest;
    const double brief = totalLength(shape::jumpLines(corners));
    INFO("List " << list << ", shortest " << brief);
    CHECK(brief < list - 50.0);  // the list already selects nearest points: 386 against 320
    CHECK(brief == doctest::Approx(4.0 * 80.0).epsilon(0.03));  // once around, 80 each from edge to edge
    CHECK(shape::jumpLines(corners).size() == 4);

    // --- by hand: A — B — C in a row, B has two bridges
    shape::Drawing series;
    series.usage = shape::Usage::OnePath;
    series.jumps = shape::Jumps::ByHand;
    const int ra = series.newContour(square(0.0, 0.0));
    const int rb = series.newContour(square(50.0, 0.0));
    const int rc = series.newContour(square(100.0, 0.0));
    CHECK(shape::bridgingAllowed(series, ra, rb));
    series.bridgings.push_back({ra, QPointF(20.0, 10.0), rb, QPointF(50.0, 10.0)});
    CHECK(shape::bridgingAllowed(series, rb, rc));
    series.bridgings.push_back({rb, QPointF(70.0, 10.0), rc, QPointF(100.0, 10.0)});
    CHECK_FALSE(shape::bridgingAllowed(series, ra, rc));  // would close a ring through B
    CHECK_FALSE(shape::bridgingAllowed(series, ra, ra));
    CHECK_FALSE(shape::bridgingAllowed(series, ra, 99));
    lines = shape::jumpLines(series);
    // B is left at the bridge to C and comes back there: four jumps, each one a bridge (30)
    REQUIRE(lines.size() == 4);
    for (const auto& [from, to] : lines) CHECK(QLineF(from, to).length() == doctest::Approx(30.0).epsilon(0.02));
    const shape::ToneShape shape = shape::toneShape(series, 0);
    REQUIRE(shape.contours.size() == 4);
    double sum = 4.0 * shape.jump;
    double partOfB = 0.0;
    for (const shape::ToneContour& k : shape.contours)
    {
        sum += k.share;
        if (k.keyRange < 1.0) partOfB += k.keyRange;
    }
    CHECK(sum == doctest::Approx(1.0));
    CHECK(partOfB == doctest::Approx(1.0).epsilon(0.01));  // the two pieces of B make up B exactly once
    // the tone stays within the frame and does not jump into the void
    for (int n = 0; n < 2000; ++n)
    {
        const shape::Point p = shape::toneValue(shape, n / 2000.0, 48.0);
        CHECK(std::isfinite(p.real()));
        CHECK(std::abs(p) < 1.3);
    }

    // a contour without a bridge is added in list order
    (void)series.newContour(square(0.0, 60.0));
    CHECK(shape::jumpLines(series).size() == 5);
    // an unchecked contour does not take part, nor do its bridges
    series.contours[0].selected = false;
    CHECK(shape::jumpLines(series).size() == 3);  // B, C, D: the bridge B–C there and back, D appended
    (void)a;
    (void)b;
}

TEST_CASE("Shape jumps in the window: Bridge with the mouse; ring rejected; remove; Use as and Jumps; the numbers")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    ShapeWindow window;
    window.area()->resize(400, 400);  // the empty view 0 … 200: one pixel is half a unit
    const int a = window.addContour(square(10.0, 10.0));
    const int b = window.addContour(square(60.0, 10.0));
    const int c = window.addContour(square(110.0, 10.0));
    const shape::Drawing& z = window.drawing();
    auto* layers = window.findChild<QRadioButton*>(QStringLiteral("shapeUseAsLayers"));
    auto* numbers = window.findChild<QLabel*>(QStringLiteral("shapeUseAsCount"));
    REQUIRE(layers != nullptr);
    CHECK(layers->isChecked());
    CHECK(layers->isEnabled());
    CHECK(numbers->text() == QStringLiteral("3 ticked contours · one layer each"));

    // --- One path, in list order: three jumps
    window.setUsage(shape::Usage::OnePath);
    CHECK(z.usage == shape::Usage::OnePath);
    CHECK(window.numbersLine() == QStringLiteral("3 contours · 3 jumps"));
    window.setJumps(shape::Jumps::ByHand);
    CHECK(window.numbersLine().contains(QStringLiteral("No bridges yet")));

    // --- Bridge: one point on A, one on B
    window.setTool(ShapeCanvas::Tool::Bridging);
    window.bridgingClick(QPointF(30.0, 20.0));  // the right edge of A
    CHECK(window.bridgingMessage().contains(QStringLiteral("another contour")));
    window.bridgingClick(QPointF(28.0, 20.0));  // A once more: a bridge connects two different ones
    CHECK(window.bridgingMessage().contains(QStringLiteral("two different contours")));
    window.bridgingClick(QPointF(60.0, 20.0));  // the left edge of B
    REQUIRE(z.bridgings.size() == 1);
    CHECK(z.bridgings[0].from == a);
    CHECK(z.bridgings[0].to == b);
    CHECK(QLineF(z.bridgings[0].fromPoint, QPointF(30.0, 20.0)).length() < 1.0);
    CHECK(window.numbersLine() == QStringLiteral("3 contours · 3 jumps\n1 not reached by a bridge — added in list order"));
    // next to it, into the void
    window.bridgingClick(QPointF(45.0, 150.0));
    CHECK(window.bridgingMessage() == QStringLiteral("Click on a contour"));

    // --- B — C, then A — C: a ring, not accepted
    window.bridgingClick(QPointF(80.0, 20.0));
    window.bridgingClick(QPointF(110.0, 20.0));
    REQUIRE(z.bridgings.size() == 2);
    CHECK(window.numbersLine() == QStringLiteral("3 contours · 4 jumps"));
    window.bridgingClick(QPointF(20.0, 30.0));   // the lower edge of A
    window.bridgingClick(QPointF(120.0, 30.0));  // the lower edge of C
    CHECK(z.bridgings.size() == 2);
    CHECK(window.bridgingMessage().contains(QStringLiteral("close a ring")));

    // --- a click on the middle of a bridge removes it; Undo brings it back
    window.bridgingClick(QPointF(45.0, 20.0));
    CHECK(z.bridgings.size() == 1);
    CHECK(window.bridgingMessage() == QStringLiteral("Bridge removed"));
    REQUIRE(window.undo());
    CHECK(z.bridgings.size() == 2);

    // --- by call: sets One path and Drawn by hand; Remove of a contour takes its bridges along
    window.setUsage(shape::Usage::Layers);
    CHECK_FALSE(window.setBridging(a, QPointF(), c, QPointF()));  // Ring
    REQUIRE(window.remove(b));
    CHECK(z.bridgings.empty());
    REQUIRE(window.setBridging(a, QPointF(30.0, 20.0), c, QPointF(110.0, 20.0)));
    CHECK(z.usage == shape::Usage::OnePath);
    CHECK(z.jumps == shape::Jumps::ByHand);
    CHECK(window.findChild<QRadioButton*>(QStringLiteral("shapeUseAsOnePath"))->isChecked());
    CHECK_FALSE(layers->isChecked());
    CHECK_FALSE(window.removeBridging(5));

    if (const QString target = qEnvironmentVariable("LUMIVIZ_SHAPE_SPRUENGE_BILD"); !target.isEmpty())
    {
        ShapeWindow shown;
        shown.setAttribute(Qt::WA_DontShowOnScreen);
        shown.show();
        QCoreApplication::processEvents();
        const int ga = shown.addContour(square(20.0, 40.0, 40.0));
        const int gb = shown.addContour(square(80.0, 40.0, 30.0));
        const int gc = shown.addContour(square(130.0, 40.0, 40.0));
        (void)shown.addContour(square(60.0, 120.0, 40.0));
        REQUIRE(shown.setBridging(ga, QPointF(60.0, 60.0), gb, QPointF(80.0, 55.0)));
        REQUIRE(shown.setBridging(gb, QPointF(110.0, 55.0), gc, QPointF(130.0, 60.0)));
        shown.setTool(ShapeCanvas::Tool::Bridging);
        QCoreApplication::processEvents();
        CHECK(shown.grab().save(target));
        shown.hide();
    }
}

TEST_CASE("Shape jumps in the Creator: Save with Layers creates copies up to eight — and the colors of the layers")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    OwnFolders folder;

    // --- the colors (F1 a): families per waveform, the n-th of the same kind gets the n-th shade
    Instrument i;
    i.layers.assign(5, Layer{});
    i.layers[1].oscillation = Oscillation::Sawtooth;
    i.layers[3].oscillation = Oscillation::Sawtooth;
    const QColor sinus1 = layerColor(i, 0);
    const QColor sinus2 = layerColor(i, 2);
    const QColor sawtooth1 = layerColor(i, 1);
    CHECK(sinus1.isValid());
    CHECK(sinus1 != sinus2);
    CHECK(sinus1.blue() > sinus1.red());  // Sine: blue
    CHECK(sawtooth1.red() > sawtooth1.blue());  // Saw: red
    CHECK(layerColor(i, 3) != sawtooth1);
    CHECK(layerColor(i, 4) == QColor(QStringLiteral("#2556a8")));  // the third Sine layer: the third shade
    CHECK_FALSE(layerColor(i, 9).isValid());
    // an own color applies instead of the derived one — and is in the file
    i.layers[0].color = QStringLiteral("#123456");
    CHECK(layerColor(i, 0) == QColor(QStringLiteral("#123456")));
    CHECK(derivedLayerColor(i, 0) == sinus1);
    Instrument loaded;
    REQUIRE(fromJson(asJson(i), loaded));
    CHECK(loaded.layers[0].color == QStringLiteral("#123456"));
    CHECK(loaded.layers[1].color.isEmpty());
    QJsonObject broken = asJson(i);
    QJsonArray layers = broken.value(QStringLiteral("layers")).toArray();
    QJsonObject first = layers[0].toObject();
    first[QStringLiteral("color")] = QStringLiteral("keine farbe");
    layers[0] = first;
    broken[QStringLiteral("layers")] = layers;
    REQUIRE(fromJson(broken, loaded));
    CHECK(loaded.layers[0].color.isEmpty());  // no color: the derived one

    // --- a shape with three contours in own colors; Shape layers carry the color of their contour
    shape::Drawing three;
    three.title = QStringLiteral("Drei");
    const int k1 = three.newContour(square(0.0, 0.0), QStringLiteral("Links"), QStringLiteral("#ff0000"));
    const int k2 = three.newContour(square(50.0, 0.0), QStringLiteral("Mitte"), QStringLiteral("#00ff00"));
    const int k3 = three.newContour(square(100.0, 0.0), QString(), QStringLiteral("#0000ff"));
    REQUIRE(shape::saveOwnDrawing(three, QStringLiteral("drei")));

    InstrumentCreator creator;  // not shown
    Instrument fresh;
    fresh.title = QStringLiteral("Drei Schichten");
    fresh.layers[0].oscillation = Oscillation::Shape;
    fresh.layers[0].shape = QStringLiteral("user:drei");
    fresh.layers[0].name = QStringLiteral("Pad");
    fresh.layers[0].loudness = 0.5;
    fresh.layers[0].color = QStringLiteral("#abcdef");
    creator.openInstrument(fresh);

    // --- Save with Layers: the open layer the first one, for each further one a copy after it
    REQUIRE(creator.openShapeEditing(false));
    REQUIRE(creator.shapeWindow()->save() == QStringLiteral("user:drei"));
    const auto& s = creator.instrument().layers;
    REQUIRE(s.size() == 3);
    CHECK(s[0].shapeContour == k1);
    CHECK(s[1].shapeContour == k2);
    CHECK(s[2].shapeContour == k3);
    CHECK(s[1].name == QStringLiteral("Pad · Mitte"));
    CHECK(s[2].name == QStringLiteral("Pad · Contour"));
    CHECK(s[2].loudness == doctest::Approx(0.5));  // a copy of the open layer
    CHECK(s[0].color == QStringLiteral("#abcdef"));  // the open one keeps its own color
    CHECK(s[1].color.isEmpty());                     // the copies carry that of their contour
    CHECK(layerColor(creator.instrument(), 1) == QColor(QStringLiteral("#00ff00")));
    CHECK(layerColor(creator.instrument(), 2) == QColor(QStringLiteral("#0000ff")));
    CHECK(creator.shapeMessage().isEmpty());
    // in the list of layers: the color dot
    auto* list = creator.findChild<QListWidget*>(QStringLiteral("creatorLayers"));
    REQUIRE(list != nullptr);
    CHECK(list->item(1)->data(Qt::UserRole).toString() == QStringLiteral("#00ff00"));
    CHECK_FALSE(list->item(1)->icon().isNull());
    // the own color of a layer, and Automatic
    creator.setLayerColor(2, QStringLiteral("#ffff00"));
    CHECK(list->item(2)->data(Qt::UserRole).toString() == QStringLiteral("#ffff00"));
    creator.setLayerColor(2, QString());
    CHECK(list->item(2)->data(Qt::UserRole).toString() == QStringLiteral("#0000ff"));

    // --- One path: the open layer plays all of them as one path
    REQUIRE(creator.openShapeEditing(false));
    creator.shapeWindow()->setUsage(shape::Usage::OnePath);
    REQUIRE(creator.shapeWindow()->save() == QStringLiteral("user:drei"));
    CHECK(creator.layer().shapeContour == 0);
    CHECK(creator.instrument().layers.size() == 3);

    // --- up to eight: more contours than there is room — as many as fit, and the message
    shape::Drawing ten;
    ten.title = QStringLiteral("Zehn");
    for (int n = 0; n < 10; ++n) (void)ten.newContour(square(n * 30.0, 0.0));
    REQUIRE(shape::saveOwnDrawing(ten, QStringLiteral("zehn")));
    creator.select(0);
    REQUIRE(creator.layer().oscillation == Oscillation::Shape);
    creator.setShape(QStringLiteral("user:zehn"));
    REQUIRE(creator.openShapeEditing(false));
    REQUIRE(creator.shapeWindow()->save() == QStringLiteral("user:zehn"));
    CHECK(creator.instrument().layers.size() == static_cast<std::size_t>(kLayersMax));
    // three were there (one of them the open one, it plays the first), five were added, four of the nine further ones
    // did not fit
    CHECK(creator.shapeMessage() == QStringLiteral("4 ticked contours did not fit — an instrument holds 8 layers"));

    if (const QString target = qEnvironmentVariable("LUMIVIZ_SHAPE_SPRUENGE_BILD"); !target.isEmpty())
    {
        InstrumentCreator shown;
        Instrument colorful;
        colorful.title = QStringLiteral("Colours");
        colorful.layers.assign(6, Layer{});
        colorful.layers[1].oscillation = Oscillation::Sawtooth;
        colorful.layers[2].oscillation = Oscillation::Sawtooth;
        colorful.layers[3].oscillation = Oscillation::Square;
        colorful.layers[4].oscillation = Oscillation::Shape;
        colorful.layers[4].shape = QStringLiteral("user:drei");
        colorful.layers[4].shapeContour = k2;
        colorful.layers[5].color = QStringLiteral("#ff00ff");
        shown.openInstrument(colorful);
        shown.setAttribute(Qt::WA_DontShowOnScreen);
        shown.show();
        QCoreApplication::processEvents();
        CHECK(shown.grab().save(QString(target).replace(QStringLiteral(".png"), QStringLiteral("_creator.png"))));
        shown.hide();
    }
}

TEST_CASE("Shape Sichttest templates: Shape.lvfx and XyScope.lvfx load with their node")
{
    // the presets of the list Sichttest_Shape (S122) — from the working folder (start the test exe from the project root)
    namespace me = lumi::multieffect;
    me::ChainNode chain;
    QStringList report;
    REQUIRE(me::loadChainFromFile(QDir::current().filePath(QStringLiteral("asset/sichttest/presets/Shape.lvfx")), chain, &report));
    REQUIRE(chain.children.size() == 1);
    const auto* shape = std::get_if<me::ShapeParams>(&chain.children[0].params);
    REQUIRE(shape != nullptr);
    CHECK(shape->shape == "heart");
    CHECK(shape->showCircles);
    me::ChainNode scope;
    REQUIRE(me::loadChainFromFile(QDir::current().filePath(QStringLiteral("asset/sichttest/presets/XyScope.lvfx")), scope, &report));
    REQUIRE(scope.children.size() == 1);
    const auto* xy = std::get_if<me::XyScopeParams>(&scope.children[0].params);
    REQUIRE(xy != nullptr);
    CHECK_FALSE(xy->rotate45);  // a layer with Stereo XY draws its shape upright
}
