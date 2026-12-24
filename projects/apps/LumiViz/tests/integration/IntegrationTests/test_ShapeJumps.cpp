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

QPainterPath quadrat(double x, double y, double seite = 20.0)
{
    QPainterPath pfad;
    pfad.addRect(x, y, seite, seite);
    return pfad;
}

double gesamtLaenge(const std::vector<std::pair<QPointF, QPointF>>& linien)
{
    double summe = 0.0;
    for (const auto& [von, nach] : linien) summe += QLineF(von, nach).length();
    return summe;
}

struct EigeneOrdner
{
    QTemporaryDir tmp;
    EigeneOrdner()
    {
        REQUIRE(tmp.isValid());
        shape::setOwnContourFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("contours")));
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
    }
    ~EigeneOrdner()
    {
        shape::setOwnContourFolderForTests(QString());
        setOwnInstrumentFolderForTests(QString());
    }
};

}  // namespace

TEST_CASE("Shape Spruenge: in Reihenfolge der Liste, auf den kuerzesten Wegen, von Hand — und keine Ringe")
{
    shape::Drawing z;
    z.usage = shape::Usage::OnePath;

    // --- zwei Quadrate in Reihenfolge der Liste: zwei Spruenge, je von Kante zu Kante (30)
    const int a = z.newContour(quadrat(0.0, 0.0));
    const int b = z.newContour(quadrat(50.0, 0.0));
    auto linien = shape::jumpLines(z);
    REQUIRE(linien.size() == 2);
    CHECK(QLineF(linien[0].first, linien[0].second).length() == doctest::Approx(30.0).epsilon(0.02));
    CHECK(QLineF(linien[1].first, linien[1].second).length() == doctest::Approx(30.0).epsilon(0.02));
    CHECK(shape::toneShape(z, 0).contours.size() == 2);
    // eine Kontur allein: kein Sprung
    CHECK(shape::jumpLines(shape::Drawing{}).empty());

    // --- Shortest: vier Quadrate an den Ecken, die Liste im Zickzack — die kuerzesten Wege sind kuerzer
    shape::Drawing ecken;
    ecken.usage = shape::Usage::OnePath;
    (void)ecken.newContour(quadrat(0.0, 0.0));
    (void)ecken.newContour(quadrat(100.0, 100.0));
    (void)ecken.newContour(quadrat(100.0, 0.0));
    (void)ecken.newContour(quadrat(0.0, 100.0));
    const double liste = gesamtLaenge(shape::jumpLines(ecken));
    ecken.jumps = shape::Jumps::Shortest;
    const double kurz = gesamtLaenge(shape::jumpLines(ecken));
    INFO("Liste " << liste << ", kuerzeste " << kurz);
    CHECK(kurz < liste - 50.0);  // die Liste waehlt schon naechste Punkte: 386 gegen 320
    CHECK(kurz == doctest::Approx(4.0 * 80.0).epsilon(0.03));  // einmal herum, je 80 von Kante zu Kante
    CHECK(shape::jumpLines(ecken).size() == 4);

    // --- von Hand: A — B — C in einer Reihe, B hat zwei Bruecken
    shape::Drawing reihe;
    reihe.usage = shape::Usage::OnePath;
    reihe.jumps = shape::Jumps::ByHand;
    const int ra = reihe.newContour(quadrat(0.0, 0.0));
    const int rb = reihe.newContour(quadrat(50.0, 0.0));
    const int rc = reihe.newContour(quadrat(100.0, 0.0));
    CHECK(shape::bridgingAllowed(reihe, ra, rb));
    reihe.bridgings.push_back({ra, QPointF(20.0, 10.0), rb, QPointF(50.0, 10.0)});
    CHECK(shape::bridgingAllowed(reihe, rb, rc));
    reihe.bridgings.push_back({rb, QPointF(70.0, 10.0), rc, QPointF(100.0, 10.0)});
    CHECK_FALSE(shape::bridgingAllowed(reihe, ra, rc));  // schloesse einen Ring ueber B
    CHECK_FALSE(shape::bridgingAllowed(reihe, ra, ra));
    CHECK_FALSE(shape::bridgingAllowed(reihe, ra, 99));
    linien = shape::jumpLines(reihe);
    // B wird an der Bruecke zu C verlassen und kommt dort zurueck: vier Spruenge, jeder eine Bruecke (30)
    REQUIRE(linien.size() == 4);
    for (const auto& [von, nach] : linien) CHECK(QLineF(von, nach).length() == doctest::Approx(30.0).epsilon(0.02));
    const shape::ToneShape form = shape::toneShape(reihe, 0);
    REQUIRE(form.contours.size() == 4);
    double summe = 4.0 * form.jump;
    double teilVonB = 0.0;
    for (const shape::ToneContour& k : form.contours)
    {
        summe += k.share;
        if (k.keyRange < 1.0) teilVonB += k.keyRange;
    }
    CHECK(summe == doctest::Approx(1.0));
    CHECK(teilVonB == doctest::Approx(1.0).epsilon(0.01));  // die beiden Stuecke von B ergeben B einmal ganz
    // der Ton bleibt im Rahmen und springt nicht ins Leere
    for (int n = 0; n < 2000; ++n)
    {
        const shape::Point p = shape::toneValue(form, n / 2000.0, 48.0);
        CHECK(std::isfinite(p.real()));
        CHECK(std::abs(p) < 1.3);
    }

    // eine Kontur ohne Bruecke kommt in Reihenfolge der Liste dazu
    (void)reihe.newContour(quadrat(0.0, 60.0));
    CHECK(shape::jumpLines(reihe).size() == 5);
    // eine Kontur ohne Haken spielt nicht mit, ihre Bruecken auch nicht
    reihe.contours[0].selected = false;
    CHECK(shape::jumpLines(reihe).size() == 3);  // B, C, D: die Bruecke B–C hin und zurueck, D angehaengt
    (void)a;
    (void)b;
}

TEST_CASE("Shape Spruenge im Fenster: Bridge mit der Maus, Ring abgewiesen, entfernen, Use as und Jumps, die Zahlen")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    ShapeWindow fenster;
    fenster.area()->resize(400, 400);  // die leere Ansicht 0 … 200: ein Bildpunkt ist eine halbe Einheit
    const int a = fenster.addContour(quadrat(10.0, 10.0));
    const int b = fenster.addContour(quadrat(60.0, 10.0));
    const int c = fenster.addContour(quadrat(110.0, 10.0));
    const shape::Drawing& z = fenster.drawing();
    auto* layers = fenster.findChild<QRadioButton*>(QStringLiteral("shapeUseAsLayers"));
    auto* zahlen = fenster.findChild<QLabel*>(QStringLiteral("shapeUseAsCount"));
    REQUIRE(layers != nullptr);
    CHECK(layers->isChecked());
    CHECK(layers->isEnabled());
    CHECK(zahlen->text() == QStringLiteral("3 ticked contours · one layer each"));

    // --- One path, in Reihenfolge der Liste: drei Spruenge
    fenster.setUsage(shape::Usage::OnePath);
    CHECK(z.usage == shape::Usage::OnePath);
    CHECK(fenster.numbersLine() == QStringLiteral("3 contours · 3 jumps"));
    fenster.setJumps(shape::Jumps::ByHand);
    CHECK(fenster.numbersLine().contains(QStringLiteral("No bridges yet")));

    // --- Bridge: ein Punkt auf A, einer auf B
    fenster.setTool(ShapeCanvas::Tool::Bridging);
    fenster.bridgingClick(QPointF(30.0, 20.0));  // die rechte Kante von A
    CHECK(fenster.bridgingMessage().contains(QStringLiteral("another contour")));
    fenster.bridgingClick(QPointF(28.0, 20.0));  // noch einmal A: eine Bruecke verbindet zwei verschiedene
    CHECK(fenster.bridgingMessage().contains(QStringLiteral("two different contours")));
    fenster.bridgingClick(QPointF(60.0, 20.0));  // die linke Kante von B
    REQUIRE(z.bridgings.size() == 1);
    CHECK(z.bridgings[0].from == a);
    CHECK(z.bridgings[0].to == b);
    CHECK(QLineF(z.bridgings[0].fromPoint, QPointF(30.0, 20.0)).length() < 1.0);
    CHECK(fenster.numbersLine() == QStringLiteral("3 contours · 3 jumps\n1 not reached by a bridge — added in list order"));
    // daneben ins Leere
    fenster.bridgingClick(QPointF(45.0, 150.0));
    CHECK(fenster.bridgingMessage() == QStringLiteral("Click on a contour"));

    // --- B — C, dann A — C: ein Ring, nicht genommen
    fenster.bridgingClick(QPointF(80.0, 20.0));
    fenster.bridgingClick(QPointF(110.0, 20.0));
    REQUIRE(z.bridgings.size() == 2);
    CHECK(fenster.numbersLine() == QStringLiteral("3 contours · 4 jumps"));
    fenster.bridgingClick(QPointF(20.0, 30.0));   // die untere Kante von A
    fenster.bridgingClick(QPointF(120.0, 30.0));  // die untere Kante von C
    CHECK(z.bridgings.size() == 2);
    CHECK(fenster.bridgingMessage().contains(QStringLiteral("close a ring")));

    // --- ein Klick auf die Mitte einer Bruecke entfernt sie; Undo bringt sie wieder
    fenster.bridgingClick(QPointF(45.0, 20.0));
    CHECK(z.bridgings.size() == 1);
    CHECK(fenster.bridgingMessage() == QStringLiteral("Bridge removed"));
    REQUIRE(fenster.undo());
    CHECK(z.bridgings.size() == 2);

    // --- per Aufruf: setzt One path und Drawn by hand; Remove einer Kontur nimmt ihre Bruecken mit
    fenster.setUsage(shape::Usage::Layers);
    CHECK_FALSE(fenster.setBridging(a, QPointF(), c, QPointF()));  // Ring
    REQUIRE(fenster.remove(b));
    CHECK(z.bridgings.empty());
    REQUIRE(fenster.setBridging(a, QPointF(30.0, 20.0), c, QPointF(110.0, 20.0)));
    CHECK(z.usage == shape::Usage::OnePath);
    CHECK(z.jumps == shape::Jumps::ByHand);
    CHECK(fenster.findChild<QRadioButton*>(QStringLiteral("shapeUseAsOnePath"))->isChecked());
    CHECK_FALSE(layers->isChecked());
    CHECK_FALSE(fenster.removeBridging(5));

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_SHAPE_SPRUENGE_BILD"); !ziel.isEmpty())
    {
        ShapeWindow gezeigt;
        gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
        gezeigt.show();
        QCoreApplication::processEvents();
        const int ga = gezeigt.addContour(quadrat(20.0, 40.0, 40.0));
        const int gb = gezeigt.addContour(quadrat(80.0, 40.0, 30.0));
        const int gc = gezeigt.addContour(quadrat(130.0, 40.0, 40.0));
        (void)gezeigt.addContour(quadrat(60.0, 120.0, 40.0));
        REQUIRE(gezeigt.setBridging(ga, QPointF(60.0, 60.0), gb, QPointF(80.0, 55.0)));
        REQUIRE(gezeigt.setBridging(gb, QPointF(110.0, 55.0), gc, QPointF(130.0, 60.0)));
        gezeigt.setTool(ShapeCanvas::Tool::Bridging);
        QCoreApplication::processEvents();
        CHECK(gezeigt.grab().save(ziel));
        gezeigt.hide();
    }
}

TEST_CASE("Shape Spruenge im Creator: Save mit Layers legt Kopien an, bis acht — und die Farben der Schichten")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    EigeneOrdner ordner;

    // --- die Farben (F1 a): Familien je Waveform, die n-te derselben Art die n-te Abstufung
    Instrument i;
    i.layers.assign(5, Layer{});
    i.layers[1].oscillation = Oscillation::Sawtooth;
    i.layers[3].oscillation = Oscillation::Sawtooth;
    const QColor sinus1 = layerColor(i, 0);
    const QColor sinus2 = layerColor(i, 2);
    const QColor saege1 = layerColor(i, 1);
    CHECK(sinus1.isValid());
    CHECK(sinus1 != sinus2);
    CHECK(sinus1.blue() > sinus1.red());  // Sine: Blau
    CHECK(saege1.red() > saege1.blue());  // Saw: Rot
    CHECK(layerColor(i, 3) != saege1);
    CHECK(layerColor(i, 4) == QColor(QStringLiteral("#2556a8")));  // die dritte Sine-Schicht: die dritte Abstufung
    CHECK_FALSE(layerColor(i, 9).isValid());
    // eine eigene Farbe gilt statt der abgeleiteten — und steht in der Datei
    i.layers[0].color = QStringLiteral("#123456");
    CHECK(layerColor(i, 0) == QColor(QStringLiteral("#123456")));
    CHECK(derivedLayerColor(i, 0) == sinus1);
    Instrument gelesen;
    REQUIRE(fromJson(alsJson(i), gelesen));
    CHECK(gelesen.layers[0].color == QStringLiteral("#123456"));
    CHECK(gelesen.layers[1].color.isEmpty());
    QJsonObject kaputt = alsJson(i);
    QJsonArray schichten = kaputt.value(QStringLiteral("layers")).toArray();
    QJsonObject erste = schichten[0].toObject();
    erste[QStringLiteral("color")] = QStringLiteral("keine farbe");
    schichten[0] = erste;
    kaputt[QStringLiteral("layers")] = schichten;
    REQUIRE(fromJson(kaputt, gelesen));
    CHECK(gelesen.layers[0].color.isEmpty());  // keine Farbe: die abgeleitete

    // --- eine Form mit drei Konturen in eigenen Farben; Shape-Schichten tragen die Farbe ihrer Kontur
    shape::Drawing drei;
    drei.title = QStringLiteral("Drei");
    const int k1 = drei.newContour(quadrat(0.0, 0.0), QStringLiteral("Links"), QStringLiteral("#ff0000"));
    const int k2 = drei.newContour(quadrat(50.0, 0.0), QStringLiteral("Mitte"), QStringLiteral("#00ff00"));
    const int k3 = drei.newContour(quadrat(100.0, 0.0), QString(), QStringLiteral("#0000ff"));
    REQUIRE(shape::saveOwnDrawing(drei, QStringLiteral("drei")));

    InstrumentCreator creator;  // nicht gezeigt
    Instrument neu;
    neu.title = QStringLiteral("Drei Schichten");
    neu.layers[0].oscillation = Oscillation::Form;
    neu.layers[0].form = QStringLiteral("user:drei");
    neu.layers[0].name = QStringLiteral("Pad");
    neu.layers[0].loudness = 0.5;
    neu.layers[0].color = QStringLiteral("#abcdef");
    creator.openInstrument(neu);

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
    auto* liste = creator.findChild<QListWidget*>(QStringLiteral("creatorLayers"));
    REQUIRE(liste != nullptr);
    CHECK(liste->item(1)->data(Qt::UserRole).toString() == QStringLiteral("#00ff00"));
    CHECK_FALSE(liste->item(1)->icon().isNull());
    // die eigene Farbe einer Schicht, und Automatic
    creator.setLayerColor(2, QStringLiteral("#ffff00"));
    CHECK(liste->item(2)->data(Qt::UserRole).toString() == QStringLiteral("#ffff00"));
    creator.setLayerColor(2, QString());
    CHECK(liste->item(2)->data(Qt::UserRole).toString() == QStringLiteral("#0000ff"));

    // --- One path: die offene Schicht spielt alle als einen Pfad
    REQUIRE(creator.openShapeEditing(false));
    creator.shapeWindow()->setUsage(shape::Usage::OnePath);
    REQUIRE(creator.shapeWindow()->save() == QStringLiteral("user:drei"));
    CHECK(creator.layer().shapeContour == 0);
    CHECK(creator.instrument().layers.size() == 3);

    // --- bis acht: mehr Konturen, als Platz ist — so viele, wie passen, und die Meldung
    shape::Drawing zehn;
    zehn.title = QStringLiteral("Zehn");
    for (int n = 0; n < 10; ++n) (void)zehn.newContour(quadrat(n * 30.0, 0.0));
    REQUIRE(shape::saveOwnDrawing(zehn, QStringLiteral("zehn")));
    creator.select(0);
    REQUIRE(creator.layer().oscillation == Oscillation::Form);
    creator.setShape(QStringLiteral("user:zehn"));
    REQUIRE(creator.openShapeEditing(false));
    REQUIRE(creator.shapeWindow()->save() == QStringLiteral("user:zehn"));
    CHECK(creator.instrument().layers.size() == static_cast<std::size_t>(kLayersMax));
    // drei waren da (eine davon die offene, sie spielt die erste), fuenf kamen dazu, vier der neun weiteren passten nicht
    CHECK(creator.shapeMessage() == QStringLiteral("4 ticked contours did not fit — an instrument holds 8 layers"));

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_SHAPE_SPRUENGE_BILD"); !ziel.isEmpty())
    {
        InstrumentCreator gezeigt;
        Instrument bunt;
        bunt.title = QStringLiteral("Colours");
        bunt.layers.assign(6, Layer{});
        bunt.layers[1].oscillation = Oscillation::Sawtooth;
        bunt.layers[2].oscillation = Oscillation::Sawtooth;
        bunt.layers[3].oscillation = Oscillation::Square;
        bunt.layers[4].oscillation = Oscillation::Form;
        bunt.layers[4].form = QStringLiteral("user:drei");
        bunt.layers[4].shapeContour = k2;
        bunt.layers[5].color = QStringLiteral("#ff00ff");
        gezeigt.openInstrument(bunt);
        gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
        gezeigt.show();
        QCoreApplication::processEvents();
        CHECK(gezeigt.grab().save(QString(ziel).replace(QStringLiteral(".png"), QStringLiteral("_creator.png"))));
        gezeigt.hide();
    }
}

TEST_CASE("Shape Sichttest-Vorlagen: Shape.lvfx und XyScope.lvfx laden mit ihrem Knoten")
{
    // die Vorlagen der Liste Sichttest_Shape (S122) — vom Arbeitsordner aus (die Test-Exe aus dem Projekt-Root starten)
    namespace me = lumi::multieffect;
    me::ChainNode kette;
    QStringList bericht;
    REQUIRE(me::loadChainFromFile(QDir::current().filePath(QStringLiteral("asset/sichttest/presets/Shape.lvfx")), kette, &bericht));
    REQUIRE(kette.children.size() == 1);
    const auto* form = std::get_if<me::ShapeParams>(&kette.children[0].params);
    REQUIRE(form != nullptr);
    CHECK(form->shape == "heart");
    CHECK(form->showCircles);
    me::ChainNode scope;
    REQUIRE(me::loadChainFromFile(QDir::current().filePath(QStringLiteral("asset/sichttest/presets/XyScope.lvfx")), scope, &bericht));
    REQUIRE(scope.children.size() == 1);
    const auto* xy = std::get_if<me::XyScopeParams>(&scope.children[0].params);
    REQUIRE(xy != nullptr);
    CHECK_FALSE(xy->rotate45);  // eine Schicht mit Stereo XY zeichnet ihre Form aufrecht
}
