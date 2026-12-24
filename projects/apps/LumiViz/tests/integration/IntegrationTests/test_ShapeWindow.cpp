/**
 * @file test_ShapeFenster.cpp
 * @brief Klang aus einer Form, Stufe 20a: das Fenster „Edit shape" — zeichnen
 *        mit Pen, Move point, die Liste Contours, Preview und Play, Save und
 *        Save as..., und sein Weg aus dem Instrument-Creator (Edit..., New
 *        shape...) (docs/audio/Shape_Konzept.md §8a; Entscheide Z1 a und Z2 a,
 *        Patrik S122)
 *
 * Ohne Ton und ohne gezeigtes Fenster: Play spielt in eine Engine aus Pappe,
 * eigene Formen und Instrumente liegen in Wegwerf-Ordnern, die Dialoge selbst
 * werden nicht gezeigt. `LUMIVIZ_SHAPE_FENSTER_BILD=<datei.png>` legt ein Bild
 * des Fensters ab (zwei Konturen, Move point).
 */

#include <doctest.h>

#include "FakeRecording.hpp"
#include "loop/ShapeWindow.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "shape/Contour.hpp"
#include "shape/Drawing.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QRadioButton>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeWidget>

#include <cmath>
#include <vector>

using namespace lumi::loop;
namespace shape = lumi::shape;

namespace
{

constexpr double kPi = 3.14159265358979323846;

void maus(QWidget& ziel, QEvent::Type art, QPointF ort, Qt::MouseButton taste, Qt::MouseButtons tasten)
{
    QMouseEvent ereignis(art, ort, ziel.mapToGlobal(ort), taste, tasten, Qt::NoModifier);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

void klick(QWidget& ziel, QPointF ort)
{
    maus(ziel, QEvent::MouseButtonPress, ort, Qt::LeftButton, Qt::LeftButton);
    maus(ziel, QEvent::MouseButtonRelease, ort, Qt::LeftButton, Qt::NoButton);
}

void taste(QWidget& ziel, int welche)
{
    QKeyEvent ereignis(QEvent::KeyPress, welche, Qt::NoModifier);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

/// Eigene Formen und Instrumente in Wegwerf-Ordnern, solange er lebt.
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

/// Ein Dreieck in den Koordinaten der Zeichnung.
QPainterPath dreieck(double x = 0.0)
{
    QPainterPath pfad;
    pfad.moveTo(x + 50.0, 50.0);
    pfad.lineTo(x + 150.0, 50.0);
    pfad.lineTo(x + 100.0, 150.0);
    pfad.closeSubpath();
    return pfad;
}

}  // namespace

TEST_CASE("Shape Fenster: zeichnen mit Pen — Klicks, frei Hand, Doppelklick, Enter, Esc")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    EigeneOrdner ordner;

    ShapeWindow fenster;  // nicht gezeigt: kein Fenster
    ShapeCanvas* flaeche = fenster.area();
    flaeche->resize(400, 400);  // die leere Ansicht ist 200 × 200: ein Bildpunkt ist eine halbe Einheit
    REQUIRE(flaeche->inImage(QPointF(50.0, 50.0)) == QPointF(100.0, 100.0));

    // --- neu: leer, Pen gewaehlt, die Wege von aussen und Bridge noch grau, nichts zu speichern
    CHECK(fenster.origin() == ShapeWindow::Origin::New);
    CHECK(fenster.windowTitle() == QStringLiteral("Edit shape – New shape"));
    CHECK(fenster.findChild<QLabel*>(QStringLiteral("shapeLocation"))->text() == QStringLiteral("Not saved yet"));
    CHECK(flaeche->tool() == ShapeCanvas::Tool::Pen);
    CHECK(fenster.findChild<QToolButton*>(QStringLiteral("shapePen"))->isChecked());
    // Open SVG... seit 20b, Open image... seit 20c, Bridge und Use as seit 20d; Show image und From image erst mit einem Bild
    for (const char* grau : {"shapeShowImage", "shapeFromImage"})
    {
        INFO(grau);
        auto* teil = fenster.findChild<QWidget*>(QLatin1String(grau));
        REQUIRE(teil != nullptr);
        CHECK_FALSE(teil->isEnabled());
    }
    CHECK(fenster.findChild<QWidget*>(QStringLiteral("shapeDraw")) == nullptr);  // Z2 a: kein Draw
    auto* sichern = fenster.findChild<QPushButton*>(QStringLiteral("shapeSave"));
    auto* sichernAls = fenster.findChild<QPushButton*>(QStringLiteral("shapeSaveAs"));
    CHECK_FALSE(sichern->isEnabled());
    CHECK_FALSE(sichernAls->isEnabled());
    CHECK(fenster.form() == nullptr);
    CHECK(fenster.history()->left().empty());

    // --- drei Klicks und ein Klick auf den ersten Punkt: ein Dreieck
    klick(*flaeche, QPointF(100.0, 100.0));
    klick(*flaeche, QPointF(300.0, 100.0));
    CHECK(shape::anchorPoints(flaeche->started()).size() == 2);
    CHECK(fenster.findChild<QLabel*>(QStringLiteral("shapeHint"))->text().contains(QStringLiteral("Enter to close")));
    klick(*flaeche, QPointF(200.0, 300.0));
    klick(*flaeche, QPointF(103.0, 102.0));  // innerhalb des Fangkreises um den ersten Punkt
    CHECK(flaeche->started().isEmpty());
    REQUIRE(fenster.drawing().contours.size() == 1);
    const shape::Contour erste = fenster.drawing().contours[0];
    CHECK(erste.id == 1);
    CHECK(shape::pathAsText(erste.path) == QStringLiteral("M 50 50 L 150 50 L 100 150 L 50 50 Z"));
    CHECK(fenster.current() == 1);
    CHECK(fenster.form() != nullptr);
    CHECK(fenster.share(1) == doctest::Approx(1.0));
    CHECK(fenster.history()->left().size() == 401);
    QTreeWidget* liste = fenster.list();
    REQUIRE(liste->topLevelItemCount() == 1);
    CHECK(liste->topLevelItem(0)->text(0) == QStringLiteral("1 Contour"));
    CHECK(liste->topLevelItem(0)->text(1) == QStringLiteral("100 %"));
    CHECK(fenster.findChild<QLabel*>(QStringLiteral("shapeContoursTitle"))->text() == QStringLiteral("Contours — 1 of 1 ticked"));
    CHECK(sichernAls->isEnabled());
    CHECK_FALSE(sichern->isEnabled());  // eine neue Form hat noch keinen Namen
    CHECK(fenster.changed());

    // --- frei Hand: ein Kreis, der am Anfang endet, schliesst von selbst
    std::vector<QPointF> kreis;
    for (int n = 0; n <= 120; ++n)
    {
        const double w = 2.0 * kPi * n / 120.0;
        kreis.emplace_back(200.0 + 120.0 * std::cos(w), 200.0 + 120.0 * std::sin(w));
    }
    maus(*flaeche, QEvent::MouseButtonPress, kreis.front(), Qt::LeftButton, Qt::LeftButton);
    for (std::size_t n = 1; n < kreis.size(); ++n) maus(*flaeche, QEvent::MouseMove, kreis[n], Qt::NoButton, Qt::LeftButton);
    maus(*flaeche, QEvent::MouseButtonRelease, kreis.back(), Qt::LeftButton, Qt::NoButton);
    REQUIRE(fenster.drawing().contours.size() == 2);
    const shape::Contour& rund = fenster.drawing().contours[1];
    CHECK(rund.id == 2);
    const std::vector<QPointF> rundAnker = shape::anchorPoints(rund.path);
    INFO("Ankerpunkte im Kreis: " << rundAnker.size());
    CHECK(rundAnker.size() >= 6);
    CHECK(rundAnker.size() <= 40);
    for (const QPointF& a : rundAnker) CHECK(std::abs(QLineF(a, QPointF(100.0, 100.0)).length() - 60.0) < 1.5);
    CHECK(fenster.current() == 2);
    // beide spielen mit: zusammen der Umlauf ohne die zwei Spruenge, der Kreis ist laenger
    CHECK(fenster.share(1) + fenster.share(2) == doctest::Approx(1.0 - 2.0 * shape::kJumpShare));
    CHECK(fenster.share(2) > fenster.share(1));
    CHECK(fenster.history()->limits().size() == 1);

    // --- Doppelklick schliesst; der erste Klick setzt seinen Punkt
    klick(*flaeche, QPointF(40.0, 40.0));
    klick(*flaeche, QPointF(80.0, 40.0));
    maus(*flaeche, QEvent::MouseButtonPress, QPointF(60.0, 80.0), Qt::LeftButton, Qt::LeftButton);
    maus(*flaeche, QEvent::MouseButtonRelease, QPointF(60.0, 80.0), Qt::LeftButton, Qt::NoButton);
    maus(*flaeche, QEvent::MouseButtonDblClick, QPointF(60.0, 80.0), Qt::LeftButton, Qt::LeftButton);
    maus(*flaeche, QEvent::MouseButtonRelease, QPointF(60.0, 80.0), Qt::LeftButton, Qt::NoButton);
    REQUIRE(fenster.drawing().contours.size() == 3);
    CHECK(shape::anchorPoints(fenster.drawing().contours[2].path).size() == 3);

    // --- Enter schliesst, aber nicht aus zwei Punkten; Esc verwirft
    klick(*flaeche, QPointF(350.0, 350.0));
    klick(*flaeche, QPointF(380.0, 350.0));
    taste(*flaeche, Qt::Key_Return);
    CHECK(fenster.drawing().contours.size() == 3);
    CHECK_FALSE(flaeche->started().isEmpty());
    taste(*flaeche, Qt::Key_Escape);
    CHECK(flaeche->started().isEmpty());
    klick(*flaeche, QPointF(350.0, 350.0));
    klick(*flaeche, QPointF(380.0, 350.0));
    klick(*flaeche, QPointF(365.0, 380.0));
    taste(*flaeche, Qt::Key_Enter);
    CHECK(fenster.drawing().contours.size() == 4);
    // ein Eckpunkt und ein Zug frei Hand in einer Kontur
    klick(*flaeche, QPointF(20.0, 380.0));
    std::vector<QPointF> bogen;
    for (int n = 0; n <= 30; ++n) bogen.emplace_back(60.0 + 30.0 * std::cos(kPi * n / 30.0), 380.0 - 30.0 * std::sin(kPi * n / 30.0));
    maus(*flaeche, QEvent::MouseButtonPress, bogen.front(), Qt::LeftButton, Qt::LeftButton);
    for (std::size_t n = 1; n < bogen.size(); ++n) maus(*flaeche, QEvent::MouseMove, bogen[n], Qt::NoButton, Qt::LeftButton);
    maus(*flaeche, QEvent::MouseButtonRelease, bogen.back(), Qt::LeftButton, Qt::NoButton);
    CHECK_FALSE(flaeche->started().isEmpty());
    taste(*flaeche, Qt::Key_Return);
    REQUIRE(fenster.drawing().contours.size() == 5);
    const QPainterPath& gemischt = fenster.drawing().contours[4].path;
    CHECK(gemischt.elementAt(1).type == QPainterPath::LineToElement);
    CHECK(gemischt.elementAt(2).type == QPainterPath::CurveToElement);

    // --- Undo nimmt Schritt fuer Schritt zurueck, Redo bringt es wieder
    CHECK(fenster.undo());
    CHECK(fenster.drawing().contours.size() == 4);
    CHECK(fenster.redo());
    CHECK(fenster.drawing().contours.size() == 5);
    CHECK_FALSE(fenster.redo());

    // wer Pen mit etwas Angefangenem verlaesst: was sich schliessen laesst, bleibt
    klick(*flaeche, QPointF(300.0, 20.0));
    klick(*flaeche, QPointF(330.0, 20.0));
    klick(*flaeche, QPointF(315.0, 50.0));
    fenster.setTool(ShapeCanvas::Tool::Move);
    CHECK(fenster.drawing().contours.size() == 6);
    fenster.setTool(ShapeCanvas::Tool::Pen);
    klick(*flaeche, QPointF(300.0, 20.0));
    fenster.setTool(ShapeCanvas::Tool::Move);  // ein Punkt allein: verworfen
    CHECK(fenster.drawing().contours.size() == 6);
    CHECK(flaeche->started().isEmpty());
}

TEST_CASE("Shape Fenster: die Liste Contours, Move point, Save as... und Save, Used by")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    EigeneOrdner ordner;

    ShapeWindow fenster;
    fenster.area()->resize(400, 400);
    const int a = fenster.addContour(dreieck());
    const int b = fenster.addContour(dreieck(60.0));
    REQUIRE(a == 1);
    REQUIRE(b == 2);
    QTreeWidget* liste = fenster.list();

    // --- der Haken: eine Kontur ohne ihn spielt nicht mit
    liste->topLevelItem(0)->setCheckState(0, Qt::Unchecked);
    CHECK_FALSE(fenster.drawing().contours[0].selected);
    CHECK(fenster.share(a) == doctest::Approx(-1.0));
    CHECK(fenster.share(b) == doctest::Approx(1.0));
    CHECK(liste->topLevelItem(0)->text(1) == QString::fromUtf8("–"));
    fenster.setSelected(a, true);
    CHECK(liste->topLevelItem(0)->checkState(0) == Qt::Checked);

    // --- Rename, ↑ und ↓, Remove
    fenster.renameTo(b, QStringLiteral("  Right  "));
    CHECK(fenster.drawing().contours[1].name == QStringLiteral("Right"));
    CHECK(liste->topLevelItem(1)->text(0) == QStringLiteral("2 Right"));
    fenster.select(b);
    auto* hinauf = fenster.findChild<QPushButton*>(QStringLiteral("shapeUp"));
    auto* hinunter = fenster.findChild<QPushButton*>(QStringLiteral("shapeDown"));
    CHECK(hinauf->isEnabled());
    CHECK_FALSE(hinunter->isEnabled());
    hinauf->click();
    CHECK(fenster.drawing().contours[0].id == b);
    CHECK(liste->topLevelItem(0)->text(0) == QStringLiteral("1 Right"));
    CHECK(fenster.current() == b);
    CHECK_FALSE(fenster.slide(b, -1));
    CHECK(fenster.slide(b, +1));
    CHECK(fenster.drawing().contours[1].id == b);
    const int c = fenster.addContour(dreieck(-40.0));
    CHECK(c == 3);
    CHECK(fenster.remove(c));
    CHECK_FALSE(fenster.remove(c));
    CHECK(fenster.drawing().contours.size() == 2);
    CHECK(fenster.drawing().nextId == 4);  // eine geloeschte Kennung kommt nicht wieder

    // --- Move point: mit der Maus ein Punkt — ein Schritt fuer Undo, gerechnet beim Loslassen
    fenster.setTool(ShapeCanvas::Tool::Move);
    ShapeCanvas* flaeche = fenster.area();
    const QPointF spitze = flaeche->inImage(QPointF(100.0, 150.0));  // die untere Ecke des ersten Dreiecks
    const auto vorher = fenster.history()->left();
    maus(*flaeche, QEvent::MouseButtonPress, spitze, Qt::LeftButton, Qt::LeftButton);
    maus(*flaeche, QEvent::MouseMove, spitze + QPointF(0.0, 20.0), Qt::NoButton, Qt::LeftButton);
    maus(*flaeche, QEvent::MouseMove, spitze + QPointF(0.0, 40.0), Qt::NoButton, Qt::LeftButton);
    CHECK(fenster.history()->left() == vorher);  // waehrend des Ziehens wird nicht gerechnet
    maus(*flaeche, QEvent::MouseButtonRelease, spitze + QPointF(0.0, 40.0), Qt::LeftButton, Qt::NoButton);
    const shape::Contour* links = fenster.drawing().find(a);
    REQUIRE(links != nullptr);
    CHECK(shape::anchorPoints(links->path)[2] == QPointF(100.0, 170.0));
    CHECK(fenster.history()->left() != vorher);
    CHECK(fenster.undo());
    CHECK(shape::anchorPoints(fenster.drawing().find(a)->path)[2] == QPointF(100.0, 150.0));
    CHECK(fenster.moveAnchor(a, 0, QPointF(40.0, 40.0)));
    CHECK(shape::anchorPoints(fenster.drawing().find(a)->path)[0] == QPointF(40.0, 40.0));
    CHECK(shape::pathAsText(fenster.drawing().find(a)->path).endsWith(QStringLiteral("L 40 40 Z")));
    CHECK_FALSE(fenster.moveAnchor(a, 3, QPointF()));

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_SHAPE_FENSTER_BILD"); !ziel.isEmpty())
    {
        fenster.setAttribute(Qt::WA_DontShowOnScreen);
        fenster.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        QCoreApplication::processEvents();
        CHECK(fenster.grab().save(ziel));
        fenster.hide();
    }

    // --- Save as...: eine neue eigene Form; ein vergebener Name geht nicht
    CHECK(fenster.suggestedTitle() == QStringLiteral("My shape"));
    bool geht = false;
    CHECK(ShapeWindow::fileLine(QStringLiteral("Zwei Dreiecke"), &geht) == QStringLiteral("File: My files · contours · zwei_dreiecke.lvcontour"));
    CHECK(geht);
    CHECK(ShapeWindow::fileLine(QStringLiteral("!!"), &geht) == QStringLiteral("Type a name with letters or digits"));
    CHECK_FALSE(geht);
    const std::uint64_t formVorher = shape::drawingVersion();
    const std::uint64_t instrumentVorher = instrumentRevision();
    QStringList gemeldet;
    QObject::connect(&fenster, &ShapeWindow::saved, [&gemeldet](const QString& n) { gemeldet << n; });
    const QString nennung = fenster.saveAs(QStringLiteral("Zwei Dreiecke"));
    REQUIRE(nennung == QStringLiteral("user:zwei_dreiecke"));
    CHECK(gemeldet == QStringList{nennung});
    CHECK(shape::drawingVersion() > formVorher);  // der Knoten Shape und der Creator lesen neu
    CHECK(instrumentRevision() > instrumentVorher);  // gerechnete Toene entstehen neu
    CHECK(fenster.origin() == ShapeWindow::Origin::Own);
    CHECK_FALSE(fenster.changed());
    shape::Drawing gelesen;
    REQUIRE(shape::getDrawing(nennung, gelesen));
    CHECK(gelesen.title == QStringLiteral("Zwei Dreiecke"));
    REQUIRE(gelesen.contours.size() == 2);
    CHECK(gelesen.contours[1].name == QStringLiteral("Right"));
    CHECK(gelesen.contours == fenster.drawing().contours);
    CHECK(ShapeWindow::fileLine(QStringLiteral("Zwei Dreiecke"), &geht).contains(QStringLiteral("already holds")));
    CHECK_FALSE(geht);
    CHECK(fenster.saveAs(QStringLiteral("Zwei Dreiecke")).isEmpty());

    // --- Used by: ein eigenes Instrument mit einer Shape-Schicht, die die Form nennt
    Instrument lead;
    lead.title = QStringLiteral("Triangle Lead");
    lead.layers[0].oscillation = Oscillation::Form;
    lead.layers[0].form = nennung;
    REQUIRE(saveOwn(lead, QStringLiteral("triangle_lead")));
    Instrument anderes;
    anderes.title = QStringLiteral("Heart Pad");
    anderes.layers[0].oscillation = Oscillation::Form;
    anderes.layers[0].form = QStringLiteral("heart");
    REQUIRE(saveOwn(anderes, QStringLiteral("heart_pad")));
    CHECK(ownInstrumentsWithShape(nennung) == QStringList{QStringLiteral("Triangle Lead")});
    CHECK(ownInstrumentsWithShape(QStringLiteral("heart")) == QStringList{QStringLiteral("Heart Pad")});

    // --- wieder oeffnen und Save: ersetzt, nach einer Rueckfrage mit den Instrumenten
    ShapeWindow zweites;
    REQUIRE(zweites.edit(nennung));
    CHECK(zweites.windowTitle() == QStringLiteral("Edit shape – Zwei Dreiecke"));
    CHECK(zweites.findChild<QLabel*>(QStringLiteral("shapeLocation"))->text() == QStringLiteral("My shapes"));
    CHECK(zweites.userLine() == QStringLiteral("Used by: Triangle Lead"));
    CHECK(zweites.replacePrompt().contains(QStringLiteral("Triangle Lead — they will play the new version")));
    CHECK(zweites.suggestedTitle() == QStringLiteral("Zwei Dreiecke 2"));
    CHECK(zweites.findChild<QPushButton*>(QStringLiteral("shapeSave"))->isEnabled());
    zweites.renameTo(b, QStringLiteral("Rechts"));
    CHECK(zweites.save() == nennung);
    REQUIRE(shape::getDrawing(nennung, gelesen));
    CHECK(gelesen.contours[1].name == QStringLiteral("Rechts"));

    // --- eine mitgelieferte Form: lesen ja, Save nein
    ShapeWindow drittes;
    REQUIRE(drittes.edit(QStringLiteral("heart")));
    CHECK(drittes.origin() == ShapeWindow::Origin::Bundled);
    CHECK(drittes.findChild<QLabel*>(QStringLiteral("shapeLocation"))->text() == QStringLiteral("Built-in, read-only"));
    CHECK_FALSE(drittes.findChild<QPushButton*>(QStringLiteral("shapeSave"))->isEnabled());
    CHECK(drittes.save().isEmpty());
    CHECK(drittes.userLine() == QStringLiteral("Used by: Heart Pad"));
    // Use as ist grau, zeigt aber, was in der Datei steht
    CHECK(drittes.findChild<QRadioButton*>(QStringLiteral("shapeUseAsLayers"))->isChecked());
    CHECK(drittes.findChild<QComboBox*>(QStringLiteral("shapeJumps"))->currentIndex() == 0);
    CHECK(drittes.suggestedTitle() == QStringLiteral("Heart 2"));
    CHECK_FALSE(drittes.edit(QStringLiteral("gibt_es_nicht")));
    CHECK(drittes.soundRef() == QStringLiteral("heart"));  // bleibt, wie es war
}

TEST_CASE("Shape Fenster: Preview und Play — ein Umlauf links zur Seite, rechts nach oben, ohne Naht")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    ShapeWindow fenster;
    REQUIRE(fenster.edit(QStringLiteral("circle")));
    auto* play = fenster.findChild<QPushButton*>(QStringLiteral("shapePlay"));
    CHECK_FALSE(play->isEnabled());  // ohne Engine
    CHECK_FALSE(fenster.play());

    // der Kreis: links ein Kosinus, rechts derselbe um ein Viertel versetzt
    const std::vector<float> klang = fenster.sound();
    REQUIRE(klang.size() == static_cast<std::size_t>(2 * ShapeWindow::kPlayRate));
    float spitze = 0.0f;
    for (const float wert : klang) spitze = std::max(spitze, std::abs(wert));
    CHECK(spitze == doctest::Approx(0.4).epsilon(0.02));
    // 11 Umlaeufe sind genau 2400 Abtastwerte: dort wiederholt es sich
    CHECK(klang[2 * 100] == doctest::Approx(klang[2 * 2500]).epsilon(1e-4));
    CHECK(klang[2 * 100 + 1] == doctest::Approx(klang[2 * 2500 + 1]).epsilon(1e-4));
    // die Sekunde wiederholt ohne Naht: der letzte Wert liegt beim ersten
    CHECK(std::abs(klang[2 * (ShapeWindow::kPlayRate - 1)] - klang[0]) < 0.02f);

    // Harmonics: 1 macht aus jeder Form eine Ellipse
    fenster.setHarmonics(0.3);
    CHECK(fenster.harmonics() == doctest::Approx(1.0));
    fenster.setHarmonics(5000.0);
    CHECK(fenster.harmonics() == doctest::Approx(shape::kHarmonicsMax));

    papp::AufnahmeEngine engine;
    fenster.setEngine(&engine);
    CHECK(play->isEnabled());
    play->click();
    REQUIRE(fenster.isPlaying());
    REQUIRE(engine.generator != nullptr);
    std::vector<float> aus(2 * 2400, 0.0f);
    engine.generator->render(aus.data(), 2400);
    float laut = 0.0f;
    for (const float wert : aus) laut = std::max(laut, std::abs(wert));
    CHECK(laut > 0.3f);
    CHECK(play->text() == QStringLiteral("■ Stop playing"));
    play->click();
    CHECK_FALSE(fenster.isPlaying());
    fenster.setEngine(nullptr);
}

TEST_CASE("Shape Fenster im Creator: Edit... und New shape... — die Schicht spielt, was gespeichert wird")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    EigeneOrdner ordner;

    InstrumentCreator creator;  // nicht gezeigt: kein Fenster
    Instrument neu;
    neu.title = QStringLiteral("Shape test");
    neu.layers[0].oscillation = Oscillation::Form;
    neu.layers[0].form = QStringLiteral("heart");
    creator.openInstrument(neu);
    auto* bearbeiten = creator.findChild<QPushButton*>(QStringLiteral("creatorShapeEdit"));
    REQUIRE(bearbeiten != nullptr);
    CHECK(bearbeiten->isEnabled());
    CHECK(bearbeiten->text() == QStringLiteral("Edit..."));
    auto* formName = creator.findChild<QLabel*>(QStringLiteral("creatorShapeName"));

    // --- Edit...: die mitgelieferte Form oeffnet sich; Save as... legt eine eigene an, die Schicht spielt sie
    REQUIRE(creator.openShapeEditing(false));
    ShapeWindow* fenster = creator.shapeWindow();
    REQUIRE(fenster != nullptr);
    CHECK(fenster->soundRef() == QStringLiteral("heart"));
    fenster->renameTo(1, QStringLiteral("Mein Herz"));
    REQUIRE(fenster->saveAs(QStringLiteral("Herz 2")) == QStringLiteral("user:herz_2"));
    CHECK(creator.layer().form == QStringLiteral("user:herz_2"));
    CHECK(creator.layer().shapeContour == 1);  // Use as: Layers (die Vorgabe) — die erste angehakte Kontur (L1 a, seit 20d)
    CHECK(formName->text() == QStringLiteral("Herz 2"));

    // --- New shape...: leer; was gespeichert wird, spielt die Schicht
    REQUIRE(creator.openNewShape(false));
    CHECK(fenster->origin() == ShapeWindow::Origin::New);
    CHECK(fenster->drawing().contours.empty());
    const int a = fenster->addContour(dreieck());
    REQUIRE(fenster->saveAs(QStringLiteral("Dreieck")) == QStringLiteral("user:dreieck"));
    CHECK(creator.layer().form == QStringLiteral("user:dreieck"));
    CHECK(formName->text() == QStringLiteral("Dreieck"));

    CHECK(creator.layer().shapeContour == a);

    // --- dieselbe Form neu geschrieben, mit einer zweiten Kontur: die offene Schicht behaelt ihre, die neue bekommt
    // eine Kopie der offenen Schicht gleich dahinter (L1 a, seit 20d)
    creator.changeLayer([](Layer& s) {
        s.name = QStringLiteral("Lead");
        s.harmonics = 7.0;
    });
    REQUIRE(creator.openShapeEditing(false));
    const int b = fenster->addContour(dreieck(60.0));
    REQUIRE(fenster->save() == QStringLiteral("user:dreieck"));
    CHECK(creator.layer().shapeContour == a);
    REQUIRE(creator.instrument().layers.size() == 2);
    CHECK(creator.instrument().layers[1].shapeContour == b);
    CHECK(creator.instrument().layers[1].form == QStringLiteral("user:dreieck"));
    CHECK(creator.instrument().layers[1].harmonics == doctest::Approx(7.0));
    CHECK(creator.instrument().layers[1].name == QStringLiteral("Lead · Contour"));
    // noch einmal gespeichert: keine Doppelten
    REQUIRE(creator.openShapeEditing(false));
    fenster->renameTo(b, QStringLiteral("Rechts"));
    REQUIRE(fenster->save() == QStringLiteral("user:dreieck"));
    CHECK(creator.instrument().layers.size() == 2);
    auto* kontur = creator.findChild<QComboBox*>(QStringLiteral("creatorShapeContour"));
    REQUIRE(kontur != nullptr);
    CHECK(kontur->count() == 3);  // All, one path und zwei Konturen: neu gelesen
    REQUIRE(creator.openShapeEditing(false));
    REQUIRE(fenster->remove(a));
    REQUIRE(fenster->save() == QStringLiteral("user:dreieck"));
    CHECK(creator.layer().shapeContour == b);  // ihre Kontur gibt es nicht mehr: die erste angehakte
    // das Bild „Shape, as it plays" zeigt die neue Form: das zweite Dreieck allein
    REQUIRE(creator.shapeImage() != nullptr);
    CHECK_FALSE(creator.shapeImage()->drawing().isEmpty());

    // --- eine Form, die es nicht gibt: Edit... ist grau
    creator.setShape(QStringLiteral("gibt_es_nicht"));
    CHECK_FALSE(bearbeiten->isEnabled());
    CHECK_FALSE(creator.openShapeEditing(false));
    // keine Shape-Schicht: weder Edit... noch New shape...
    creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sinus; });
    CHECK_FALSE(creator.openShapeEditing(false));
    CHECK_FALSE(creator.openNewShape(false));
}
