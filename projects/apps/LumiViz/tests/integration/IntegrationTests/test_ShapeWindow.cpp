/**
 * @file test_ShapeWindow.cpp
 * @brief Sound from a shape, stage 20a: the window "Edit shape" — drawing
 *        with Pen, Move point, the list Contours, Preview and Play, Save and
 *        Save as..., and its way in from the Instrument Creator (Edit..., New
 *        shape...) (docs/audio/Shape_Konzept.md §8a; decisions Z1 a and Z2 a,
 *        Patrik S122)
 *
 * Without sound and without a shown window: Play plays into a fake engine,
 * own shapes and instruments lie in throwaway folders, the dialogs themselves
 * are not shown. `LUMIVIZ_SHAPE_WINDOW_IMAGE=<datei.png>` stores an image
 * of the window (two contours, Move point).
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

void mouse(QWidget& target, QEvent::Type kind, QPointF place, Qt::MouseButton key, Qt::MouseButtons keys)
{
    QMouseEvent event(kind, place, target.mapToGlobal(place), key, keys, Qt::NoModifier);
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

/// Own shapes and instruments in throwaway folders as long as it lives.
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

/// A triangle in the coordinates of the drawing.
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

    ShapeWindow window;  // not shown: no window
    ShapeCanvas* area = window.area();
    area->resize(400, 400);  // the empty view is 200 × 200: one pixel is half a unit
    REQUIRE(area->inImage(QPointF(50.0, 50.0)) == QPointF(100.0, 100.0));

    // --- new: empty, Pen selected, the ways in from outside and Bridge still gray, nothing to save
    CHECK(window.origin() == ShapeWindow::Origin::New);
    CHECK(window.windowTitle() == QStringLiteral("Edit shape – New shape"));
    CHECK(window.findChild<QLabel*>(QStringLiteral("shapeLocation"))->text() == QStringLiteral("Not saved yet"));
    CHECK(area->tool() == ShapeCanvas::Tool::Pen);
    CHECK(window.findChild<QToolButton*>(QStringLiteral("shapePen"))->isChecked());
    // Open SVG... since 20b, Open image... since 20c, Bridge and Use as since 20d; Show image and From image only with
    // an image
    for (const char* gray : {"shapeShowImage", "shapeFromImage"})
    {
        INFO(gray);
        auto* part = window.findChild<QWidget*>(QLatin1String(gray));
        REQUIRE(part != nullptr);
        CHECK_FALSE(part->isEnabled());
    }
    CHECK(window.findChild<QWidget*>(QStringLiteral("shapeDraw")) == nullptr);  // Z2 a: no Draw
    auto* save = window.findChild<QPushButton*>(QStringLiteral("shapeSave"));
    auto* saveAs = window.findChild<QPushButton*>(QStringLiteral("shapeSaveAs"));
    CHECK_FALSE(save->isEnabled());
    CHECK_FALSE(saveAs->isEnabled());
    CHECK(window.shape() == nullptr);
    CHECK(window.history()->left().empty());

    // --- three clicks and one click on the first point: a triangle
    click(*area, QPointF(100.0, 100.0));
    click(*area, QPointF(300.0, 100.0));
    CHECK(shape::anchorPoints(area->started()).size() == 2);
    CHECK(window.findChild<QLabel*>(QStringLiteral("shapeHint"))->text().contains(QStringLiteral("Enter to close")));
    click(*area, QPointF(200.0, 300.0));
    click(*area, QPointF(103.0, 102.0));  // within the snap circle around the first point
    CHECK(area->started().isEmpty());
    REQUIRE(window.drawing().contours.size() == 1);
    const shape::Contour first = window.drawing().contours[0];
    CHECK(first.id == 1);
    CHECK(shape::pathAsText(first.path) == QStringLiteral("M 50 50 L 150 50 L 100 150 L 50 50 Z"));
    CHECK(window.current() == 1);
    CHECK(window.shape() != nullptr);
    CHECK(window.share(1) == doctest::Approx(1.0));
    CHECK(window.history()->left().size() == 401);
    QTreeWidget* list = window.list();
    REQUIRE(list->topLevelItemCount() == 1);
    CHECK(list->topLevelItem(0)->text(0) == QStringLiteral("1 Contour"));
    CHECK(list->topLevelItem(0)->text(1) == QStringLiteral("100 %"));
    CHECK(window.findChild<QLabel*>(QStringLiteral("shapeContoursTitle"))->text() == QStringLiteral("Contours — 1 of 1 ticked"));
    CHECK(saveAs->isEnabled());
    CHECK_FALSE(save->isEnabled());  // a new shape has no name yet
    CHECK(window.changed());

    // --- freehand: a circle that ends at its start closes by itself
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
    // both take part: together the round trip without the two jumps, the circle is longer
    CHECK(window.share(1) + window.share(2) == doctest::Approx(1.0 - 2.0 * shape::kJumpShare));
    CHECK(window.share(2) > window.share(1));
    CHECK(window.history()->limits().size() == 1);

    // --- a double-click closes; the first click sets its point
    click(*area, QPointF(40.0, 40.0));
    click(*area, QPointF(80.0, 40.0));
    mouse(*area, QEvent::MouseButtonPress, QPointF(60.0, 80.0), Qt::LeftButton, Qt::LeftButton);
    mouse(*area, QEvent::MouseButtonRelease, QPointF(60.0, 80.0), Qt::LeftButton, Qt::NoButton);
    mouse(*area, QEvent::MouseButtonDblClick, QPointF(60.0, 80.0), Qt::LeftButton, Qt::LeftButton);
    mouse(*area, QEvent::MouseButtonRelease, QPointF(60.0, 80.0), Qt::LeftButton, Qt::NoButton);
    REQUIRE(window.drawing().contours.size() == 3);
    CHECK(shape::anchorPoints(window.drawing().contours[2].path).size() == 3);

    // --- Enter closes, but not from two points; Esc discards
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
    // one corner point and one freehand stroke in one contour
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

    // --- Undo takes back step by step, Redo brings it back
    CHECK(window.undo());
    CHECK(window.drawing().contours.size() == 4);
    CHECK(window.redo());
    CHECK(window.drawing().contours.size() == 5);
    CHECK_FALSE(window.redo());

    // leaving Pen with something started: whatever can be closed stays
    click(*area, QPointF(300.0, 20.0));
    click(*area, QPointF(330.0, 20.0));
    click(*area, QPointF(315.0, 50.0));
    window.setTool(ShapeCanvas::Tool::Move);
    CHECK(window.drawing().contours.size() == 6);
    window.setTool(ShapeCanvas::Tool::Pen);
    click(*area, QPointF(300.0, 20.0));
    window.setTool(ShapeCanvas::Tool::Move);  // a single point: discarded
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

    // --- the check box: a contour without it does not take part
    list->topLevelItem(0)->setCheckState(0, Qt::Unchecked);
    CHECK_FALSE(window.drawing().contours[0].selected);
    CHECK(window.share(a) == doctest::Approx(-1.0));
    CHECK(window.share(b) == doctest::Approx(1.0));
    CHECK(list->topLevelItem(0)->text(1) == QString::fromUtf8("–"));
    window.setSelected(a, true);
    CHECK(list->topLevelItem(0)->checkState(0) == Qt::Checked);

    // --- Rename, ↑ and ↓, Remove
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
    CHECK(window.drawing().nextId == 4);  // a deleted id does not come back

    // --- Move point: one point with the mouse — one step for Undo, computed on release
    window.setTool(ShapeCanvas::Tool::Move);
    ShapeCanvas* area = window.area();
    const QPointF peak = area->inImage(QPointF(100.0, 150.0));  // the lower corner of the first triangle
    const auto previous = window.history()->left();
    mouse(*area, QEvent::MouseButtonPress, peak, Qt::LeftButton, Qt::LeftButton);
    mouse(*area, QEvent::MouseMove, peak + QPointF(0.0, 20.0), Qt::NoButton, Qt::LeftButton);
    mouse(*area, QEvent::MouseMove, peak + QPointF(0.0, 40.0), Qt::NoButton, Qt::LeftButton);
    CHECK(window.history()->left() == previous);  // nothing is computed while dragging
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

    if (const QString target = qEnvironmentVariable("LUMIVIZ_SHAPE_WINDOW_IMAGE"); !target.isEmpty())
    {
        window.setAttribute(Qt::WA_DontShowOnScreen);
        window.show();  // the layout is only settled after showing; nothing reaches the screen
        QCoreApplication::processEvents();
        CHECK(window.grab().save(target));
        window.hide();
    }

    // --- Save as...: a new own shape; a taken name is not possible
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
    CHECK(shape::drawingVersion() > shapeBefore);  // the node Shape and the Creator read again
    CHECK(instrumentRevision() > instrumentBefore);  // computed tones are created anew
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

    // --- Used by: an own instrument with a Shape layer that names the shape
    Instrument lead;
    lead.title = QStringLiteral("Triangle Lead");
    lead.layers[0].oscillation = Oscillation::Shape;
    lead.layers[0].shape = soundRef;
    REQUIRE(saveOwn(lead, QStringLiteral("triangle_lead")));
    Instrument otherOne;
    otherOne.title = QStringLiteral("Heart Pad");
    otherOne.layers[0].oscillation = Oscillation::Shape;
    otherOne.layers[0].shape = QStringLiteral("heart");
    REQUIRE(saveOwn(otherOne, QStringLiteral("heart_pad")));
    CHECK(ownInstrumentsWithShape(soundRef) == QStringList{QStringLiteral("Triangle Lead")});
    CHECK(ownInstrumentsWithShape(QStringLiteral("heart")) == QStringList{QStringLiteral("Heart Pad")});

    // --- open again and Save: replaced, after a confirmation listing the instruments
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

    // --- a bundled shape: reading yes, Save no
    ShapeWindow third;
    REQUIRE(third.edit(QStringLiteral("heart")));
    CHECK(third.origin() == ShapeWindow::Origin::Bundled);
    CHECK(third.findChild<QLabel*>(QStringLiteral("shapeLocation"))->text() == QStringLiteral("Built-in, read-only"));
    CHECK_FALSE(third.findChild<QPushButton*>(QStringLiteral("shapeSave"))->isEnabled());
    CHECK(third.save().isEmpty());
    CHECK(third.userLine() == QStringLiteral("Used by: Heart Pad"));
    // Use as is gray, but shows what is in the file
    CHECK(third.findChild<QRadioButton*>(QStringLiteral("shapeUseAsLayers"))->isChecked());
    CHECK(third.findChild<QComboBox*>(QStringLiteral("shapeJumps"))->currentIndex() == 0);
    CHECK(third.suggestedTitle() == QStringLiteral("Heart 2"));
    CHECK_FALSE(third.edit(QStringLiteral("gibt_es_nicht")));
    CHECK(third.soundRef() == QStringLiteral("heart"));  // stays as it was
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
    CHECK_FALSE(play->isEnabled());  // without an engine
    CHECK_FALSE(window.play());

    // the circle: a cosine on the left, the same shifted by a quarter on the right
    const std::vector<float> sound = window.sound();
    REQUIRE(sound.size() == static_cast<std::size_t>(2 * ShapeWindow::kPlayRate));
    float peak = 0.0f;
    for (const float value : sound) peak = std::max(peak, std::abs(value));
    CHECK(peak == doctest::Approx(0.4).epsilon(0.02));
    // 11 round trips are exactly 2400 samples: that is where it repeats
    CHECK(sound[2 * 100] == doctest::Approx(sound[2 * 2500]).epsilon(1e-4));
    CHECK(sound[2 * 100 + 1] == doctest::Approx(sound[2 * 2500 + 1]).epsilon(1e-4));
    // the second repeats without a seam: the last value lies close to the first
    CHECK(std::abs(sound[2 * (ShapeWindow::kPlayRate - 1)] - sound[0]) < 0.02f);

    // Harmonics: 1 turns every shape into an ellipse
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

    InstrumentCreator creator;  // not shown: no window
    Instrument fresh;
    fresh.title = QStringLiteral("Shape test");
    fresh.layers[0].oscillation = Oscillation::Shape;
    fresh.layers[0].shape = QStringLiteral("heart");
    creator.openInstrument(fresh);
    auto* edit = creator.findChild<QPushButton*>(QStringLiteral("creatorShapeEdit"));
    REQUIRE(edit != nullptr);
    CHECK(edit->isEnabled());
    CHECK(edit->text() == QStringLiteral("Edit..."));
    auto* shapeName = creator.findChild<QLabel*>(QStringLiteral("creatorShapeName"));

    // --- Edit...: the bundled shape opens; Save as... creates an own one, the layer plays it
    REQUIRE(creator.openShapeEditing(false));
    ShapeWindow* window = creator.shapeWindow();
    REQUIRE(window != nullptr);
    CHECK(window->soundRef() == QStringLiteral("heart"));
    window->renameTo(1, QStringLiteral("Mein Herz"));
    REQUIRE(window->saveAs(QStringLiteral("Herz 2")) == QStringLiteral("user:herz_2"));
    CHECK(creator.layer().shape == QStringLiteral("user:herz_2"));
    CHECK(creator.layer().shapeContour == 1);  // Use as: Layers (the default) — the first checked contour (L1 a, since 20d)
    CHECK(shapeName->text() == QStringLiteral("Herz 2"));

    // --- New shape...: empty; what is saved is what the layer plays
    REQUIRE(creator.openNewShape(false));
    CHECK(window->origin() == ShapeWindow::Origin::New);
    CHECK(window->drawing().contours.empty());
    const int a = window->addContour(triangle());
    REQUIRE(window->saveAs(QStringLiteral("Dreieck")) == QStringLiteral("user:dreieck"));
    CHECK(creator.layer().shape == QStringLiteral("user:dreieck"));
    CHECK(shapeName->text() == QStringLiteral("Dreieck"));

    CHECK(creator.layer().shapeContour == a);

    // --- the same shape written anew, with a second contour: the open layer keeps its own, the new one gets
    // a copy of the open layer right after it (L1 a, since 20d)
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
    CHECK(creator.instrument().layers[1].shape == QStringLiteral("user:dreieck"));
    CHECK(creator.instrument().layers[1].harmonics == doctest::Approx(7.0));
    CHECK(creator.instrument().layers[1].name == QStringLiteral("Lead · Contour"));
    // saved once more: no duplicates
    REQUIRE(creator.openShapeEditing(false));
    window->renameTo(b, QStringLiteral("Rechts"));
    REQUIRE(window->save() == QStringLiteral("user:dreieck"));
    CHECK(creator.instrument().layers.size() == 2);
    auto* contour = creator.findChild<QComboBox*>(QStringLiteral("creatorShapeContour"));
    REQUIRE(contour != nullptr);
    CHECK(contour->count() == 3);  // All, one path and two contours: read again
    REQUIRE(creator.openShapeEditing(false));
    REQUIRE(window->remove(a));
    REQUIRE(window->save() == QStringLiteral("user:dreieck"));
    CHECK(creator.layer().shapeContour == b);  // its contour no longer exists: the first checked one
    // the image "Shape, as it plays" shows the new shape: the second triangle alone
    REQUIRE(creator.shapeImage() != nullptr);
    CHECK_FALSE(creator.shapeImage()->drawing().isEmpty());

    // --- a shape that does not exist: Edit... is gray
    creator.setShape(QStringLiteral("gibt_es_nicht"));
    CHECK_FALSE(edit->isEnabled());
    CHECK_FALSE(creator.openShapeEditing(false));
    // not a Shape layer: neither Edit... nor New shape...
    creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sine; });
    CHECK_FALSE(creator.openShapeEditing(false));
    CHECK_FALSE(creator.openNewShape(false));
}
