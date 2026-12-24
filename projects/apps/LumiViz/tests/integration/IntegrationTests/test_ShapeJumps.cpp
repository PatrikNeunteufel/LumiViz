/**
 * @file test_ShapeSpruenge.cpp
 * @brief Klang aus einer Form, Stufe 20d: mehrere Konturen — die drei Arten
 *        der Spruenge im Ton, Bridge und Use as im Fenster Edit shape, Save
 *        mit Layers im Creator und die Farben der Schichten
 *        (docs/audio/Shape_Konzept.md §6, §8a, §9; Entscheide Patrik B1,
 *        B2 d, G1 a, G2 a, S120, und L1 a, F1 a, S122)
 *
 * Ohne Ton und ohne gezeigtes Fenster; eigene Formen und Instrumente in
 * Wegwerf-Ordnern. `LUMIVIZ_SHAPE_SPRUENGE_BILD=<datei.png>` legt ein Bild des
 * Fensters mit Bruecken und eines des Creators mit farbigen Schichten
 * (`_creator`) ab.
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

    // --- zwei Quadrate in Reihenfolge der Liste: zwei Spruenge, je von Kante zu Kante (30)
    const int a = z.newContour(square(0.0, 0.0));
    const int b = z.newContour(square(50.0, 0.0));
    auto lines = shape::jumpLines(z);
    REQUIRE(lines.size() == 2);
    CHECK(QLineF(lines[0].first, lines[0].second).length() == doctest::Approx(30.0).epsilon(0.02));
    CHECK(QLineF(lines[1].first, lines[1].second).length() == doctest::Approx(30.0).epsilon(0.02));
    CHECK(shape::toneShape(z, 0).contours.size() == 2);
    // eine Kontur allein: kein Sprung
    CHECK(shape::jumpLines(shape::Drawing{}).empty());

    // --- Shortest: vier Quadrate an den Ecken, die Liste im Zickzack — die kuerzesten Wege sind kuerzer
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
    CHECK(brief < list - 50.0);  // die Liste waehlt schon naechste Punkte: 386 gegen 320
    CHECK(brief == doctest::Approx(4.0 * 80.0).epsilon(0.03));  // einmal herum, je 80 von Kante zu Kante
    CHECK(shape::jumpLines(corners).size() == 4);

    // --- von Hand: A — B — C in einer Reihe, B hat zwei Bruecken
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
    CHECK_FALSE(shape::bridgingAllowed(series, ra, rc));  // schloesse einen Ring ueber B
    CHECK_FALSE(shape::bridgingAllowed(series, ra, ra));
    CHECK_FALSE(shape::bridgingAllowed(series, ra, 99));
    lines = shape::jumpLines(series);
    // B wird an der Bruecke zu C verlassen und kommt dort zurueck: vier Spruenge, jeder eine Bruecke (30)
    REQUIRE(lines.size() == 4);
    for (const auto& [from, to] : lines) CHECK(QLineF(from, to).length() == doctest::Approx(30.0).epsilon(0.02));
    const shape::ToneShape form = shape::toneShape(series, 0);
    REQUIRE(form.contours.size() == 4);
    double sum = 4.0 * form.jump;
    double partOfB = 0.0;
    for (const shape::ToneContour& k : form.contours)
    {
        sum += k.share;
        if (k.keyRange < 1.0) partOfB += k.keyRange;
    }
    CHECK(sum == doctest::Approx(1.0));
    CHECK(partOfB == doctest::Approx(1.0).epsilon(0.01));  // die beiden Stuecke von B ergeben B einmal ganz
    // der Ton bleibt im Rahmen und springt nicht ins Leere
    for (int n = 0; n < 2000; ++n)
    {
        const shape::Point p = shape::toneValue(form, n / 2000.0, 48.0);
        CHECK(std::isfinite(p.real()));
        CHECK(std::abs(p) < 1.3);
    }

    // eine Kontur ohne Bruecke kommt in Reihenfolge der Liste dazu
    (void)series.newContour(square(0.0, 60.0));
    CHECK(shape::jumpLines(series).size() == 5);
    // eine Kontur ohne Haken spielt nicht mit, ihre Bruecken auch nicht
    series.contours[0].selected = false;
    CHECK(shape::jumpLines(series).size() == 3);  // B, C, D: die Bruecke B–C hin und zurueck, D angehaengt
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
    window.area()->resize(400, 400);  // die leere Ansicht 0 … 200: ein Bildpunkt ist eine halbe Einheit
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

    // --- One path, in Reihenfolge der Liste: drei Spruenge
    window.setUsage(shape::Usage::OnePath);
    CHECK(z.usage == shape::Usage::OnePath);
    CHECK(window.numbersLine() == QStringLiteral("3 contours · 3 jumps"));
    window.setJumps(shape::Jumps::ByHand);
    CHECK(window.numbersLine().contains(QStringLiteral("No bridges yet")));

    // --- Bridge: ein Punkt auf A, einer auf B
    window.setTool(ShapeCanvas::Tool::Bridging);
    window.bridgingClick(QPointF(30.0, 20.0));  // die rechte Kante von A
    CHECK(window.bridgingMessage().contains(QStringLiteral("another contour")));
    window.bridgingClick(QPointF(28.0, 20.0));  // noch einmal A: eine Bruecke verbindet zwei verschiedene
    CHECK(window.bridgingMessage().contains(QStringLiteral("two different contours")));
    window.bridgingClick(QPointF(60.0, 20.0));  // die linke Kante von B
    REQUIRE(z.bridgings.size() == 1);
    CHECK(z.bridgings[0].from == a);
    CHECK(z.bridgings[0].to == b);
    CHECK(QLineF(z.bridgings[0].fromPoint, QPointF(30.0, 20.0)).length() < 1.0);
    CHECK(window.numbersLine() == QStringLiteral("3 contours · 3 jumps\n1 not reached by a bridge — added in list order"));
    // daneben ins Leere
    window.bridgingClick(QPointF(45.0, 150.0));
    CHECK(window.bridgingMessage() == QStringLiteral("Click on a contour"));

    // --- B — C, dann A — C: ein Ring, nicht genommen
    window.bridgingClick(QPointF(80.0, 20.0));
    window.bridgingClick(QPointF(110.0, 20.0));
    REQUIRE(z.bridgings.size() == 2);
    CHECK(window.numbersLine() == QStringLiteral("3 contours · 4 jumps"));
    window.bridgingClick(QPointF(20.0, 30.0));   // die untere Kante von A
    window.bridgingClick(QPointF(120.0, 30.0));  // die untere Kante von C
    CHECK(z.bridgings.size() == 2);
    CHECK(window.bridgingMessage().contains(QStringLiteral("close a ring")));

    // --- ein Klick auf die Mitte einer Bruecke entfernt sie; Undo bringt sie wieder
    window.bridgingClick(QPointF(45.0, 20.0));
    CHECK(z.bridgings.size() == 1);
    CHECK(window.bridgingMessage() == QStringLiteral("Bridge removed"));
    REQUIRE(window.undo());
    CHECK(z.bridgings.size() == 2);

    // --- per Aufruf: setzt One path und Drawn by hand; Remove einer Kontur nimmt ihre Bruecken mit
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

    // --- die Farben (F1 a): Familien je Waveform, die n-te derselben Art die n-te Abstufung
    Instrument i;
    i.layers.assign(5, Layer{});
    i.layers[1].oscillation = Oscillation::Sawtooth;
    i.layers[3].oscillation = Oscillation::Sawtooth;
    const QColor sinus1 = layerColor(i, 0);
    const QColor sinus2 = layerColor(i, 2);
    const QColor sawtooth1 = layerColor(i, 1);
    CHECK(sinus1.isValid());
    CHECK(sinus1 != sinus2);
    CHECK(sinus1.blue() > sinus1.red());  // Sine: Blau
    CHECK(sawtooth1.red() > sawtooth1.blue());  // Saw: Rot
    CHECK(layerColor(i, 3) != sawtooth1);
    CHECK(layerColor(i, 4) == QColor(QStringLiteral("#2556a8")));  // die dritte Sine-Schicht: die dritte Abstufung
    CHECK_FALSE(layerColor(i, 9).isValid());
    // eine eigene Farbe gilt statt der abgeleiteten — und steht in der Datei
    i.layers[0].color = QStringLiteral("#123456");
    CHECK(layerColor(i, 0) == QColor(QStringLiteral("#123456")));
    CHECK(derivedLayerColor(i, 0) == sinus1);
    Instrument loaded;
    REQUIRE(fromJson(alsJson(i), loaded));
    CHECK(loaded.layers[0].color == QStringLiteral("#123456"));
    CHECK(loaded.layers[1].color.isEmpty());
    QJsonObject broken = alsJson(i);
    QJsonArray layers = broken.value(QStringLiteral("layers")).toArray();
    QJsonObject first = layers[0].toObject();
    first[QStringLiteral("color")] = QStringLiteral("keine farbe");
    layers[0] = first;
    broken[QStringLiteral("layers")] = layers;
    REQUIRE(fromJson(broken, loaded));
    CHECK(loaded.layers[0].color.isEmpty());  // keine Farbe: die abgeleitete

    // --- eine Form mit drei Konturen in eigenen Farben; Shape-Schichten tragen die Farbe ihrer Kontur
    shape::Drawing three;
    three.title = QStringLiteral("Drei");
    const int k1 = three.newContour(square(0.0, 0.0), QStringLiteral("Links"), QStringLiteral("#ff0000"));
    const int k2 = three.newContour(square(50.0, 0.0), QStringLiteral("Mitte"), QStringLiteral("#00ff00"));
    const int k3 = three.newContour(square(100.0, 0.0), QString(), QStringLiteral("#0000ff"));
    REQUIRE(shape::saveOwnDrawing(three, QStringLiteral("drei")));

    InstrumentCreator creator;  // nicht gezeigt
    Instrument fresh;
    fresh.title = QStringLiteral("Drei Schichten");
    fresh.layers[0].oscillation = Oscillation::Form;
    fresh.layers[0].form = QStringLiteral("user:drei");
    fresh.layers[0].name = QStringLiteral("Pad");
    fresh.layers[0].loudness = 0.5;
    fresh.layers[0].color = QStringLiteral("#abcdef");
    creator.openInstrument(fresh);

    // --- Save mit Layers: die offene Schicht die erste, je weitere eine Kopie dahinter
    REQUIRE(creator.openShapeEditing(false));
    REQUIRE(creator.shapeWindow()->save() == QStringLiteral("user:drei"));
    const auto& s = creator.instrument().layers;
    REQUIRE(s.size() == 3);
    CHECK(s[0].shapeContour == k1);
    CHECK(s[1].shapeContour == k2);
    CHECK(s[2].shapeContour == k3);
    CHECK(s[1].name == QStringLiteral("Pad · Mitte"));
    CHECK(s[2].name == QStringLiteral("Pad · Contour"));
    CHECK(s[2].loudness == doctest::Approx(0.5));  // eine Kopie der offenen Schicht
    CHECK(s[0].color == QStringLiteral("#abcdef"));  // die offene behaelt ihre eigene Farbe
    CHECK(s[1].color.isEmpty());                     // die Kopien tragen die ihrer Kontur
    CHECK(layerColor(creator.instrument(), 1) == QColor(QStringLiteral("#00ff00")));
    CHECK(layerColor(creator.instrument(), 2) == QColor(QStringLiteral("#0000ff")));
    CHECK(creator.shapeMessage().isEmpty());
    // in der Liste der Schichten: der Farbpunkt
    auto* list = creator.findChild<QListWidget*>(QStringLiteral("creatorLayers"));
    REQUIRE(list != nullptr);
    CHECK(list->item(1)->data(Qt::UserRole).toString() == QStringLiteral("#00ff00"));
    CHECK_FALSE(list->item(1)->icon().isNull());
    // die eigene Farbe einer Schicht, und Automatic
    creator.setLayerColor(2, QStringLiteral("#ffff00"));
    CHECK(list->item(2)->data(Qt::UserRole).toString() == QStringLiteral("#ffff00"));
    creator.setLayerColor(2, QString());
    CHECK(list->item(2)->data(Qt::UserRole).toString() == QStringLiteral("#0000ff"));

    // --- One path: die offene Schicht spielt alle als einen Pfad
    REQUIRE(creator.openShapeEditing(false));
    creator.shapeWindow()->setUsage(shape::Usage::OnePath);
    REQUIRE(creator.shapeWindow()->save() == QStringLiteral("user:drei"));
    CHECK(creator.layer().shapeContour == 0);
    CHECK(creator.instrument().layers.size() == 3);

    // --- bis acht: mehr Konturen, als Platz ist — so viele, wie passen, und die Meldung
    shape::Drawing ten;
    ten.title = QStringLiteral("Zehn");
    for (int n = 0; n < 10; ++n) (void)ten.newContour(square(n * 30.0, 0.0));
    REQUIRE(shape::saveOwnDrawing(ten, QStringLiteral("zehn")));
    creator.select(0);
    REQUIRE(creator.layer().oscillation == Oscillation::Form);
    creator.setShape(QStringLiteral("user:zehn"));
    REQUIRE(creator.openShapeEditing(false));
    REQUIRE(creator.shapeWindow()->save() == QStringLiteral("user:zehn"));
    CHECK(creator.instrument().layers.size() == static_cast<std::size_t>(kLayersMax));
    // drei waren da (eine davon die offene, sie spielt die erste), fuenf kamen dazu, vier der neun weiteren passten nicht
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
        colorful.layers[4].oscillation = Oscillation::Form;
        colorful.layers[4].form = QStringLiteral("user:drei");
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
    // die Vorlagen der Liste Sichttest_Shape (S122) — vom Arbeitsordner aus (die Test-Exe aus dem Projekt-Root starten)
    namespace me = lumi::multieffect;
    me::ChainNode chain;
    QStringList report;
    REQUIRE(me::loadChainFromFile(QDir::current().filePath(QStringLiteral("asset/sichttest/presets/Shape.lvfx")), chain, &report));
    REQUIRE(chain.children.size() == 1);
    const auto* form = std::get_if<me::ShapeParams>(&chain.children[0].params);
    REQUIRE(form != nullptr);
    CHECK(form->shape == "heart");
    CHECK(form->showCircles);
    me::ChainNode scope;
    REQUIRE(me::loadChainFromFile(QDir::current().filePath(QStringLiteral("asset/sichttest/presets/XyScope.lvfx")), scope, &report));
    REQUIRE(scope.children.size() == 1);
    const auto* xy = std::get_if<me::XyScopeParams>(&scope.children[0].params);
    REQUIRE(xy != nullptr);
    CHECK_FALSE(xy->rotate45);  // eine Schicht mit Stereo XY zeichnet ihre Form aufrecht
}
