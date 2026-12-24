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

void mouse(QWidget& target, QEvent::Type art, QPointF place, Qt::MouseButton key, Qt::MouseButtons keys)
{
    QMouseEvent event(art, place, target.mapToGlobal(place), key, keys, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &event);
}

void click(QWidget& target, QPointF place)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton);
}

void key(QWidget& target, int which)
{
    QKeyEvent event(QEvent::KeyPress, which, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &event);
}

/// Eigene Formen und Instrumente in Wegwerf-Ordnern, solange er lebt.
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

/// Ein Dreieck in den Koordinaten der Zeichnung.
QPainterPath triangle(double x = 0.0)
{
    QPainterPath filePath;
    filePath.moveTo(x + 50.0, 50.0);
    filePath.lineTo(x + 150.0, 50.0);
    filePath.lineTo(x + 100.0, 150.0);
    filePath.closeSubpath();
    return filePath;
}

}  // namespace

TEST_CASE("Shape window: draw with Pen — clicks; freehand; double-click; Enter; Esc")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    OwnFolders folder;

    ShapeWindow window;  // nicht gezeigt: kein Fenster
    ShapeCanvas* area = window.area();
    area->resize(400, 400);  // die leere Ansicht ist 200 × 200: ein Bildpunkt ist eine halbe Einheit
    REQUIRE(area->inImage(QPointF(50.0, 50.0)) == QPointF(100.0, 100.0));

    // --- neu: leer, Pen gewaehlt, die Wege von aussen und Bridge noch grau, nichts zu speichern
    CHECK(window.origin() == ShapeWindow::Origin::New);
    CHECK(window.windowTitle() == QStringLiteral("Edit shape – New shape"));
    CHECK(window.findChild<QLabel*>(QStringLiteral("shapeLocation"))->text() == QStringLiteral("Not saved yet"));
    CHECK(area->tool() == ShapeCanvas::Tool::Pen);
    CHECK(window.findChild<QToolButton*>(QStringLiteral("shapePen"))->isChecked());
    // Open SVG... seit 20b, Open image... seit 20c, Bridge und Use as seit 20d; Show image und From image erst mit einem Bild
    for (const char* gray : {"shapeShowImage", "shapeFromImage"})
    {
        INFO(gray);
        auto* part = window.findChild<QWidget*>(QLatin1String(gray));
        REQUIRE(part != nullptr);
        CHECK_FALSE(part->isEnabled());
    }
    CHECK(window.findChild<QWidget*>(QStringLiteral("shapeDraw")) == nullptr);  // Z2 a: kein Draw
    auto* save = window.findChild<QPushButton*>(QStringLiteral("shapeSave"));
    auto* saveAs = window.findChild<QPushButton*>(QStringLiteral("shapeSaveAs"));
    CHECK_FALSE(save->isEnabled());
    CHECK_FALSE(saveAs->isEnabled());
    CHECK(window.form() == nullptr);
    CHECK(window.history()->left().empty());

    // --- drei Klicks und ein Klick auf den ersten Punkt: ein Dreieck
    click(*area, QPointF(100.0, 100.0));
    click(*area, QPointF(300.0, 100.0));
    CHECK(shape::anchorPoints(area->started()).size() == 2);
    CHECK(window.findChild<QLabel*>(QStringLiteral("shapeHint"))->text().contains(QStringLiteral("Enter to close")));
    click(*area, QPointF(200.0, 300.0));
    click(*area, QPointF(103.0, 102.0));  // innerhalb des Fangkreises um den ersten Punkt
    CHECK(area->started().isEmpty());
    REQUIRE(window.drawing().contours.size() == 1);
    const shape::Contour first = window.drawing().contours[0];
    CHECK(first.id == 1);
    CHECK(shape::pathAsText(first.path) == QStringLiteral("M 50 50 L 150 50 L 100 150 L 50 50 Z"));
    CHECK(window.current() == 1);
    CHECK(window.form() != nullptr);
    CHECK(window.share(1) == doctest::Approx(1.0));
    CHECK(window.history()->left().size() == 401);
    QTreeWidget* list = window.list();
    REQUIRE(list->topLevelItemCount() == 1);
    CHECK(list->topLevelItem(0)->text(0) == QStringLiteral("1 Contour"));
    CHECK(list->topLevelItem(0)->text(1) == QStringLiteral("100 %"));
    CHECK(window.findChild<QLabel*>(QStringLiteral("shapeContoursTitle"))->text() == QStringLiteral("Contours — 1 of 1 ticked"));
    CHECK(saveAs->isEnabled());
    CHECK_FALSE(save->isEnabled());  // eine neue Form hat noch keinen Namen
    CHECK(window.changed());

    // --- frei Hand: ein Kreis, der am Anfang endet, schliesst von selbst
    std::vector<QPointF> circle;
    for (int n = 0; n <= 120; ++n)
    {
        const double w = 2.0 * kPi * n / 120.0;
        circle.emplace_back(200.0 + 120.0 * std::cos(w), 200.0 + 120.0 * std::sin(w));
    }
    mouse(*area, QEvent::MouseButtonPress, circle.front(), Qt::LeftButton, Qt::LeftButton);
    for (std::size_t n = 1; n < circle.size(); ++n) mouse(*area, QEvent::MouseMove, circle[n], Qt::NoButton, Qt::LeftButton);
    mouse(*area, QEvent::MouseButtonRelease, circle.back(), Qt::LeftButton, Qt::NoButton);
    REQUIRE(window.drawing().contours.size() == 2);
    const shape::Contour& round = window.drawing().contours[1];
    CHECK(round.id == 2);
    const std::vector<QPointF> roundAnchors = shape::anchorPoints(round.path);
    INFO("Anchor points in the circle: " << roundAnchors.size());
    CHECK(roundAnchors.size() >= 6);
    CHECK(roundAnchors.size() <= 40);
    for (const QPointF& a : roundAnchors) CHECK(std::abs(QLineF(a, QPointF(100.0, 100.0)).length() - 60.0) < 1.5);
    CHECK(window.current() == 2);
    // beide spielen mit: zusammen der Umlauf ohne die zwei Spruenge, der Kreis ist laenger
    CHECK(window.share(1) + window.share(2) == doctest::Approx(1.0 - 2.0 * shape::kJumpShare));
    CHECK(window.share(2) > window.share(1));
    CHECK(window.history()->limits().size() == 1);

    // --- Doppelklick schliesst; der erste Klick setzt seinen Punkt
    click(*area, QPointF(40.0, 40.0));
    click(*area, QPointF(80.0, 40.0));
    mouse(*area, QEvent::MouseButtonPress, QPointF(60.0, 80.0), Qt::LeftButton, Qt::LeftButton);
    mouse(*area, QEvent::MouseButtonRelease, QPointF(60.0, 80.0), Qt::LeftButton, Qt::NoButton);
    mouse(*area, QEvent::MouseButtonDblClick, QPointF(60.0, 80.0), Qt::LeftButton, Qt::LeftButton);
    mouse(*area, QEvent::MouseButtonRelease, QPointF(60.0, 80.0), Qt::LeftButton, Qt::NoButton);
    REQUIRE(window.drawing().contours.size() == 3);
    CHECK(shape::anchorPoints(window.drawing().contours[2].path).size() == 3);

    // --- Enter schliesst, aber nicht aus zwei Punkten; Esc verwirft
    click(*area, QPointF(350.0, 350.0));
    click(*area, QPointF(380.0, 350.0));
    key(*area, Qt::Key_Return);
    CHECK(window.drawing().contours.size() == 3);
    CHECK_FALSE(area->started().isEmpty());
    key(*area, Qt::Key_Escape);
    CHECK(area->started().isEmpty());
    click(*area, QPointF(350.0, 350.0));
    click(*area, QPointF(380.0, 350.0));
    click(*area, QPointF(365.0, 380.0));
    key(*area, Qt::Key_Enter);
    CHECK(window.drawing().contours.size() == 4);
    // ein Eckpunkt und ein Zug frei Hand in einer Kontur
    click(*area, QPointF(20.0, 380.0));
    std::vector<QPointF> bow;
    for (int n = 0; n <= 30; ++n) bow.emplace_back(60.0 + 30.0 * std::cos(kPi * n / 30.0), 380.0 - 30.0 * std::sin(kPi * n / 30.0));
    mouse(*area, QEvent::MouseButtonPress, bow.front(), Qt::LeftButton, Qt::LeftButton);
    for (std::size_t n = 1; n < bow.size(); ++n) mouse(*area, QEvent::MouseMove, bow[n], Qt::NoButton, Qt::LeftButton);
    mouse(*area, QEvent::MouseButtonRelease, bow.back(), Qt::LeftButton, Qt::NoButton);
    CHECK_FALSE(area->started().isEmpty());
    key(*area, Qt::Key_Return);
    REQUIRE(window.drawing().contours.size() == 5);
    const QPainterPath& mixed = window.drawing().contours[4].path;
    CHECK(mixed.elementAt(1).type == QPainterPath::LineToElement);
    CHECK(mixed.elementAt(2).type == QPainterPath::CurveToElement);

    // --- Undo nimmt Schritt fuer Schritt zurueck, Redo bringt es wieder
    CHECK(window.undo());
    CHECK(window.drawing().contours.size() == 4);
    CHECK(window.redo());
    CHECK(window.drawing().contours.size() == 5);
    CHECK_FALSE(window.redo());

    // wer Pen mit etwas Angefangenem verlaesst: was sich schliessen laesst, bleibt
    click(*area, QPointF(300.0, 20.0));
    click(*area, QPointF(330.0, 20.0));
    click(*area, QPointF(315.0, 50.0));
    window.setTool(ShapeCanvas::Tool::Move);
    CHECK(window.drawing().contours.size() == 6);
    window.setTool(ShapeCanvas::Tool::Pen);
    click(*area, QPointF(300.0, 20.0));
    window.setTool(ShapeCanvas::Tool::Move);  // ein Punkt allein: verworfen
    CHECK(window.drawing().contours.size() == 6);
    CHECK(area->started().isEmpty());
}

TEST_CASE("Shape window: the list Contours; Move point; Save as... and Save; Used by")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    OwnFolders folder;

    ShapeWindow window;
    window.area()->resize(400, 400);
    const int a = window.addContour(triangle());
    const int b = window.addContour(triangle(60.0));
    REQUIRE(a == 1);
    REQUIRE(b == 2);
    QTreeWidget* list = window.list();

    // --- der Haken: eine Kontur ohne ihn spielt nicht mit
    list->topLevelItem(0)->setCheckState(0, Qt::Unchecked);
    CHECK_FALSE(window.drawing().contours[0].selected);
    CHECK(window.share(a) == doctest::Approx(-1.0));
    CHECK(window.share(b) == doctest::Approx(1.0));
    CHECK(list->topLevelItem(0)->text(1) == QString::fromUtf8("–"));
    window.setSelected(a, true);
    CHECK(list->topLevelItem(0)->checkState(0) == Qt::Checked);

    // --- Rename, ↑ und ↓, Remove
    window.renameTo(b, QStringLiteral("  Right  "));
    CHECK(window.drawing().contours[1].name == QStringLiteral("Right"));
    CHECK(list->topLevelItem(1)->text(0) == QStringLiteral("2 Right"));
    window.select(b);
    auto* upward = window.findChild<QPushButton*>(QStringLiteral("shapeUp"));
    auto* downButton = window.findChild<QPushButton*>(QStringLiteral("shapeDown"));
    CHECK(upward->isEnabled());
    CHECK_FALSE(downButton->isEnabled());
    upward->click();
    CHECK(window.drawing().contours[0].id == b);
    CHECK(list->topLevelItem(0)->text(0) == QStringLiteral("1 Right"));
    CHECK(window.current() == b);
    CHECK_FALSE(window.slide(b, -1));
    CHECK(window.slide(b, +1));
    CHECK(window.drawing().contours[1].id == b);
    const int c = window.addContour(triangle(-40.0));
    CHECK(c == 3);
    CHECK(window.remove(c));
    CHECK_FALSE(window.remove(c));
    CHECK(window.drawing().contours.size() == 2);
    CHECK(window.drawing().nextId == 4);  // eine geloeschte Kennung kommt nicht wieder

    // --- Move point: mit der Maus ein Punkt — ein Schritt fuer Undo, gerechnet beim Loslassen
    window.setTool(ShapeCanvas::Tool::Move);
    ShapeCanvas* area = window.area();
    const QPointF peak = area->inImage(QPointF(100.0, 150.0));  // die untere Ecke des ersten Dreiecks
    const auto previous = window.history()->left();
    mouse(*area, QEvent::MouseButtonPress, peak, Qt::LeftButton, Qt::LeftButton);
    mouse(*area, QEvent::MouseMove, peak + QPointF(0.0, 20.0), Qt::NoButton, Qt::LeftButton);
    mouse(*area, QEvent::MouseMove, peak + QPointF(0.0, 40.0), Qt::NoButton, Qt::LeftButton);
    CHECK(window.history()->left() == previous);  // waehrend des Ziehens wird nicht gerechnet
    mouse(*area, QEvent::MouseButtonRelease, peak + QPointF(0.0, 40.0), Qt::LeftButton, Qt::NoButton);
    const shape::Contour* left = window.drawing().find(a);
    REQUIRE(left != nullptr);
    CHECK(shape::anchorPoints(left->path)[2] == QPointF(100.0, 170.0));
    CHECK(window.history()->left() != previous);
    CHECK(window.undo());
    CHECK(shape::anchorPoints(window.drawing().find(a)->path)[2] == QPointF(100.0, 150.0));
    CHECK(window.moveAnchor(a, 0, QPointF(40.0, 40.0)));
    CHECK(shape::anchorPoints(window.drawing().find(a)->path)[0] == QPointF(40.0, 40.0));
    CHECK(shape::pathAsText(window.drawing().find(a)->path).endsWith(QStringLiteral("L 40 40 Z")));
    CHECK_FALSE(window.moveAnchor(a, 3, QPointF()));

    if (const QString target = qEnvironmentVariable("LUMIVIZ_SHAPE_FENSTER_BILD"); !target.isEmpty())
    {
        window.setAttribute(Qt::WA_DontShowOnScreen);
        window.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        QCoreApplication::processEvents();
        CHECK(window.grab().save(target));
        window.hide();
    }

    // --- Save as...: eine neue eigene Form; ein vergebener Name geht nicht
    CHECK(window.suggestedTitle() == QStringLiteral("My shape"));
    bool possible = false;
    CHECK(ShapeWindow::fileLine(QStringLiteral("Zwei Dreiecke"), &possible) == QStringLiteral("File: My files · contours · zwei_dreiecke.lvcontour"));
    CHECK(possible);
    CHECK(ShapeWindow::fileLine(QStringLiteral("!!"), &possible) == QStringLiteral("Type a name with letters or digits"));
    CHECK_FALSE(possible);
    const std::uint64_t shapeBefore = shape::drawingVersion();
    const std::uint64_t instrumentBefore = instrumentRevision();
    QStringList reported;
    QObject::connect(&window, &ShapeWindow::saved, [&reported](const QString& n) { reported << n; });
    const QString soundRef = window.saveAs(QStringLiteral("Zwei Dreiecke"));
    REQUIRE(soundRef == QStringLiteral("user:zwei_dreiecke"));
    CHECK(reported == QStringList{soundRef});
    CHECK(shape::drawingVersion() > shapeBefore);  // der Knoten Shape und der Creator lesen neu
    CHECK(instrumentRevision() > instrumentBefore);  // gerechnete Toene entstehen neu
    CHECK(window.origin() == ShapeWindow::Origin::Own);
    CHECK_FALSE(window.changed());
    shape::Drawing loaded;
    REQUIRE(shape::getDrawing(soundRef, loaded));
    CHECK(loaded.title == QStringLiteral("Zwei Dreiecke"));
    REQUIRE(loaded.contours.size() == 2);
    CHECK(loaded.contours[1].name == QStringLiteral("Right"));
    CHECK(loaded.contours == window.drawing().contours);
    CHECK(ShapeWindow::fileLine(QStringLiteral("Zwei Dreiecke"), &possible).contains(QStringLiteral("already holds")));
    CHECK_FALSE(possible);
    CHECK(window.saveAs(QStringLiteral("Zwei Dreiecke")).isEmpty());

    // --- Used by: ein eigenes Instrument mit einer Shape-Schicht, die die Form nennt
    Instrument lead;
    lead.title = QStringLiteral("Triangle Lead");
    lead.layers[0].oscillation = Oscillation::Form;
    lead.layers[0].form = soundRef;
    REQUIRE(saveOwn(lead, QStringLiteral("triangle_lead")));
    Instrument otherOne;
    otherOne.title = QStringLiteral("Heart Pad");
    otherOne.layers[0].oscillation = Oscillation::Form;
    otherOne.layers[0].form = QStringLiteral("heart");
    REQUIRE(saveOwn(otherOne, QStringLiteral("heart_pad")));
    CHECK(ownInstrumentsWithShape(soundRef) == QStringList{QStringLiteral("Triangle Lead")});
    CHECK(ownInstrumentsWithShape(QStringLiteral("heart")) == QStringList{QStringLiteral("Heart Pad")});

    // --- wieder oeffnen und Save: ersetzt, nach einer Rueckfrage mit den Instrumenten
    ShapeWindow second;
    REQUIRE(second.edit(soundRef));
    CHECK(second.windowTitle() == QStringLiteral("Edit shape – Zwei Dreiecke"));
    CHECK(second.findChild<QLabel*>(QStringLiteral("shapeLocation"))->text() == QStringLiteral("My shapes"));
    CHECK(second.userLine() == QStringLiteral("Used by: Triangle Lead"));
    CHECK(second.replacePrompt().contains(QStringLiteral("Triangle Lead — they will play the new version")));
    CHECK(second.suggestedTitle() == QStringLiteral("Zwei Dreiecke 2"));
    CHECK(second.findChild<QPushButton*>(QStringLiteral("shapeSave"))->isEnabled());
    second.renameTo(b, QStringLiteral("Rechts"));
    CHECK(second.save() == soundRef);
    REQUIRE(shape::getDrawing(soundRef, loaded));
    CHECK(loaded.contours[1].name == QStringLiteral("Rechts"));

    // --- eine mitgelieferte Form: lesen ja, Save nein
    ShapeWindow third;
    REQUIRE(third.edit(QStringLiteral("heart")));
    CHECK(third.origin() == ShapeWindow::Origin::Bundled);
    CHECK(third.findChild<QLabel*>(QStringLiteral("shapeLocation"))->text() == QStringLiteral("Built-in, read-only"));
    CHECK_FALSE(third.findChild<QPushButton*>(QStringLiteral("shapeSave"))->isEnabled());
    CHECK(third.save().isEmpty());
    CHECK(third.userLine() == QStringLiteral("Used by: Heart Pad"));
    // Use as ist grau, zeigt aber, was in der Datei steht
    CHECK(third.findChild<QRadioButton*>(QStringLiteral("shapeUseAsLayers"))->isChecked());
    CHECK(third.findChild<QComboBox*>(QStringLiteral("shapeJumps"))->currentIndex() == 0);
    CHECK(third.suggestedTitle() == QStringLiteral("Heart 2"));
    CHECK_FALSE(third.edit(QStringLiteral("gibt_es_nicht")));
    CHECK(third.soundRef() == QStringLiteral("heart"));  // bleibt, wie es war
}

TEST_CASE("Shape window: Preview and Play — one round; left to the side and right upward; without a seam")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    ShapeWindow window;
    REQUIRE(window.edit(QStringLiteral("circle")));
    auto* play = window.findChild<QPushButton*>(QStringLiteral("shapePlay"));
    CHECK_FALSE(play->isEnabled());  // ohne Engine
    CHECK_FALSE(window.play());

    // der Kreis: links ein Kosinus, rechts derselbe um ein Viertel versetzt
    const std::vector<float> sound = window.sound();
    REQUIRE(sound.size() == static_cast<std::size_t>(2 * ShapeWindow::kPlayRate));
    float peak = 0.0f;
    for (const float value : sound) peak = std::max(peak, std::abs(value));
    CHECK(peak == doctest::Approx(0.4).epsilon(0.02));
    // 11 Umlaeufe sind genau 2400 Abtastwerte: dort wiederholt es sich
    CHECK(sound[2 * 100] == doctest::Approx(sound[2 * 2500]).epsilon(1e-4));
    CHECK(sound[2 * 100 + 1] == doctest::Approx(sound[2 * 2500 + 1]).epsilon(1e-4));
    // die Sekunde wiederholt ohne Naht: der letzte Wert liegt beim ersten
    CHECK(std::abs(sound[2 * (ShapeWindow::kPlayRate - 1)] - sound[0]) < 0.02f);

    // Harmonics: 1 macht aus jeder Form eine Ellipse
    window.setHarmonics(0.3);
    CHECK(window.harmonics() == doctest::Approx(1.0));
    window.setHarmonics(5000.0);
    CHECK(window.harmonics() == doctest::Approx(shape::kHarmonicsMax));

    fake::RecordingEngine engine;
    window.setEngine(&engine);
    CHECK(play->isEnabled());
    play->click();
    REQUIRE(window.isPlaying());
    REQUIRE(engine.generator != nullptr);
    std::vector<float> out(2 * 2400, 0.0f);
    engine.generator->render(out.data(), 2400);
    float loudness = 0.0f;
    for (const float value : out) loudness = std::max(loudness, std::abs(value));
    CHECK(loudness > 0.3f);
    CHECK(play->text() == QStringLiteral("■ Stop playing"));
    play->click();
    CHECK_FALSE(window.isPlaying());
    window.setEngine(nullptr);
}

TEST_CASE("Shape window in the Creator: Edit... and New shape... — the layer plays what is saved")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    OwnFolders folder;

    InstrumentCreator creator;  // nicht gezeigt: kein Fenster
    Instrument fresh;
    fresh.title = QStringLiteral("Shape test");
    fresh.layers[0].oscillation = Oscillation::Form;
    fresh.layers[0].form = QStringLiteral("heart");
    creator.openInstrument(fresh);
    auto* edit = creator.findChild<QPushButton*>(QStringLiteral("creatorShapeEdit"));
    REQUIRE(edit != nullptr);
    CHECK(edit->isEnabled());
    CHECK(edit->text() == QStringLiteral("Edit..."));
    auto* formName = creator.findChild<QLabel*>(QStringLiteral("creatorShapeName"));

    // --- Edit...: die mitgelieferte Form oeffnet sich; Save as... legt eine eigene an, die Schicht spielt sie
    REQUIRE(creator.openShapeEditing(false));
    ShapeWindow* window = creator.shapeWindow();
    REQUIRE(window != nullptr);
    CHECK(window->soundRef() == QStringLiteral("heart"));
    window->renameTo(1, QStringLiteral("Mein Herz"));
    REQUIRE(window->saveAs(QStringLiteral("Herz 2")) == QStringLiteral("user:herz_2"));
    CHECK(creator.layer().form == QStringLiteral("user:herz_2"));
    CHECK(creator.layer().shapeContour == 1);  // Use as: Layers (die Vorgabe) — die erste angehakte Kontur (L1 a, seit 20d)
    CHECK(formName->text() == QStringLiteral("Herz 2"));

    // --- New shape...: leer; was gespeichert wird, spielt die Schicht
    REQUIRE(creator.openNewShape(false));
    CHECK(window->origin() == ShapeWindow::Origin::New);
    CHECK(window->drawing().contours.empty());
    const int a = window->addContour(triangle());
    REQUIRE(window->saveAs(QStringLiteral("Dreieck")) == QStringLiteral("user:dreieck"));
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
    const int b = window->addContour(triangle(60.0));
    REQUIRE(window->save() == QStringLiteral("user:dreieck"));
    CHECK(creator.layer().shapeContour == a);
    REQUIRE(creator.instrument().layers.size() == 2);
    CHECK(creator.instrument().layers[1].shapeContour == b);
    CHECK(creator.instrument().layers[1].form == QStringLiteral("user:dreieck"));
    CHECK(creator.instrument().layers[1].harmonics == doctest::Approx(7.0));
    CHECK(creator.instrument().layers[1].name == QStringLiteral("Lead · Contour"));
    // noch einmal gespeichert: keine Doppelten
    REQUIRE(creator.openShapeEditing(false));
    window->renameTo(b, QStringLiteral("Rechts"));
    REQUIRE(window->save() == QStringLiteral("user:dreieck"));
    CHECK(creator.instrument().layers.size() == 2);
    auto* contour = creator.findChild<QComboBox*>(QStringLiteral("creatorShapeContour"));
    REQUIRE(contour != nullptr);
    CHECK(contour->count() == 3);  // All, one path und zwei Konturen: neu gelesen
    REQUIRE(creator.openShapeEditing(false));
    REQUIRE(window->remove(a));
    REQUIRE(window->save() == QStringLiteral("user:dreieck"));
    CHECK(creator.layer().shapeContour == b);  // ihre Kontur gibt es nicht mehr: die erste angehakte
    // das Bild „Shape, as it plays" zeigt die neue Form: das zweite Dreieck allein
    REQUIRE(creator.shapeImage() != nullptr);
    CHECK_FALSE(creator.shapeImage()->drawing().isEmpty());

    // --- eine Form, die es nicht gibt: Edit... ist grau
    creator.setShape(QStringLiteral("gibt_es_nicht"));
    CHECK_FALSE(edit->isEnabled());
    CHECK_FALSE(creator.openShapeEditing(false));
    // keine Shape-Schicht: weder Edit... noch New shape...
    creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sinus; });
    CHECK_FALSE(creator.openShapeEditing(false));
    CHECK_FALSE(creator.openNewShape(false));
}
