/**
 ****************************************************************************************
 * @file   test_LoopCreatorString.cpp
 * @brief  String instruments, stage 23e: Model and the groups String and Body in the
 *         instrument Creator (docs/audio/Saiten_Konzept.md §4; sketch approved,
 *         Patrik S132: S-U1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound and without a shown window. `LUMIVIZ_CREATOR_STRING_IMAGE=<datei.png>` stores
 * two images: a Waveguide string with a body, and (with `_classic` in the name)
 * the same one as Classic.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/StringImage.hpp"
#include "loop/SignalPath.hpp"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QPushButton>
#include <QLabel>
#include <QMouseEvent>
#include <QSlider>
#include <QToolButton>

#include <cmath>

using namespace lumi::loop;

namespace
{

struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

Instrument stringIndex(StringModel model)
{
    Instrument instrument;
    instrument.title = QStringLiteral("String");
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::String;
    s.stringModel = model;
    return instrument;
}

}  // namespace

TEST_CASE("Loop Instrument Creator string: Model; the groups String and Body — what is shown for which method")
{
    Application application;
    InstrumentCreator creator;  // not shown: no window
    auto* model = creator.findChild<QComboBox*>(QStringLiteral("creatorStringModel"));
    auto* body = creator.findChild<QComboBox*>(QStringLiteral("creatorBody"));
    auto* damping = creator.findChild<QSlider*>(QStringLiteral("creatorDamping"));
    auto* place = creator.findChild<QSlider*>(QStringLiteral("creatorPluckPosition"));
    auto* ringTime = creator.findChild<QSlider*>(QStringLiteral("creatorRingTime"));
    auto* share = creator.findChild<QSlider*>(QStringLiteral("creatorBodyAmount"));
    auto* stringTitle = creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_string"));
    auto* bodyTitle = creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_body"));
    REQUIRE(model != nullptr);
    REQUIRE(body != nullptr);
    REQUIRE(damping != nullptr);
    REQUIRE(place != nullptr);
    REQUIRE(ringTime != nullptr);
    REQUIRE(share != nullptr);
    REQUIRE(stringTitle != nullptr);
    REQUIRE(bodyTitle != nullptr);
    const auto source = [&] { return creator.signalPath()->boxes().front().value; };

    // not a string: neither Model nor String nor Body
    Instrument sine;
    creator.openInstrument(sine);
    CHECK(model->isHidden());
    CHECK(stringTitle->isHidden());
    CHECK(bodyTitle->isHidden());
    CHECK(body->isHidden());

    // Classic: Model and Damping as before, no groups
    creator.openInstrument(stringIndex(StringModel::Classic));
    CHECK_FALSE(model->isHidden());
    CHECK(model->currentText() == QStringLiteral("Classic"));
    CHECK_FALSE(damping->isHidden());
    CHECK(stringTitle->isHidden());
    CHECK(place->isHidden());
    CHECK(body->isHidden());
    CHECK(source() == QStringLiteral("Plucked string · Classic"));

    // Extended KS through the selection: the groups instead of Damping
    model->setCurrentIndex(model->findData(static_cast<int>(StringModel::ExtendedKs)));
    Q_EMIT model->activated(model->currentIndex());
    CHECK(creator.layer().stringModel == StringModel::ExtendedKs);
    CHECK(damping->isHidden());
    CHECK_FALSE(stringTitle->isHidden());
    CHECK_FALSE(bodyTitle->isHidden());
    CHECK_FALSE(place->isHidden());
    CHECK_FALSE(body->isHidden());
    CHECK(source() == QStringLiteral("Plucked string · Extended KS"));
    // without a body, Body amount is gray
    CHECK(body->currentText() == QStringLiteral("None"));
    CHECK_FALSE(share->isEnabled());

    // the controls set the layer
    place->setValue(25);
    CHECK(creator.layer().pluckPosition == doctest::Approx(0.25));
    CHECK(place->minimum() == 2);
    CHECK(place->maximum() == 50);
    ringTime->setValue(ringTime->maximum());
    CHECK(creator.layer().ringSeconds == doctest::Approx(kRingSecondsMax));
    ringTime->setValue(ringTime->minimum());
    CHECK(creator.layer().ringSeconds == doctest::Approx(kRingSecondsMin));
    ringTime->setValue(500);  // the center of the scale: the geometric mean, about 1.73 s
    CHECK(creator.layer().ringSeconds == doctest::Approx(std::sqrt(kRingSecondsMin * kRingSecondsMax)).epsilon(0.01));
    creator.findChild<QSlider*>(QStringLiteral("creatorStiffness"))->setValue(40);
    CHECK(creator.layer().stiffness == doctest::Approx(0.4));

    // Body: Classical guitar, dann Body amount
    body->setCurrentIndex(body->findData(static_cast<int>(BodyKind::Classical)));
    Q_EMIT body->activated(body->currentIndex());
    CHECK(creator.layer().body == BodyKind::Classical);
    CHECK(share->isEnabled());
    share->setValue(80);
    CHECK(creator.layer().bodyAmount == doctest::Approx(0.8));

    // Waveguide: the same groups
    creator.changeLayer([](Layer& s) { s.stringModel = StringModel::Waveguide; });
    CHECK(source() == QStringLiteral("Plucked string · Waveguide"));
    CHECK_FALSE(stringTitle->isHidden());
    CHECK(body->currentText() == QStringLiteral("Classical guitar"));

    // collapsing: String closed, Body stays open
    creator.setGroupClosed(QStringLiteral("string"), true);
    CHECK(place->isHidden());
    CHECK_FALSE(body->isHidden());
    creator.setGroupClosed(QStringLiteral("string"), false);
    CHECK_FALSE(place->isHidden());

    // back to Classic: Damping, the groups gone; the values stay in the layer
    creator.changeLayer([](Layer& s) { s.stringModel = StringModel::Classic; });
    CHECK_FALSE(damping->isHidden());
    CHECK(stringTitle->isHidden());
    CHECK(creator.layer().body == BodyKind::Classical);

    if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_STRING_IMAGE"); !target.isEmpty())
    {
        InstrumentCreator shown;
        Instrument wg = stringIndex(StringModel::Waveguide);
        wg.title = QStringLiteral("Nylon");
        wg.strings = StringSet{{40, 45, 50, 55, 59, 64}, 0, StringChoice::PerSound, 650.0};
        wg.layers[0].body = BodyKind::Classical;
        // two pickups, so that the string image shows their markers (the group Pickups comes in sub-step 4)
        wg.layers[0].pickupNeck = Pickup{PickupKind::SingleCoil, 160.0};
        wg.layers[0].pickupBridge = Pickup{PickupKind::Humbucker, 41.0};
        shown.openInstrument(wg);
        shown.setAttribute(Qt::WA_DontShowOnScreen);
        shown.resize(1280, 900);
        shown.show();  // the layout is only settled after showing; nothing appears on the screen
        QCoreApplication::processEvents();
        CHECK(shown.grab().save(target));
        const QFileInfo info(target);
        CHECK(shown.stringImage()->grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_bild.") + info.suffix())));
        // the group Pickups whole: String and Body collapsed
        shown.setGroupClosed(QStringLiteral("string"), true);
        shown.setGroupClosed(QStringLiteral("body"), true);
        QCoreApplication::processEvents();
        CHECK(shown.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_pickups.") + info.suffix())));
        shown.setGroupClosed(QStringLiteral("string"), false);
        shown.setGroupClosed(QStringLiteral("body"), false);
        shown.changeLayer([](Layer& s) { s.stringModel = StringModel::Classic; });
        QCoreApplication::processEvents();
        CHECK(shown.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_classic.") + info.suffix())));
    }
}

namespace
{

void mouse(QWidget& target, QEvent::Type kind, QPoint place, Qt::MouseButtons buttons)
{
    QMouseEvent event(kind, QPointF(place), QPointF(target.mapToGlobal(place)),
                         kind == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, buttons, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &event);
}

/// Drag from `from` to `to`, with the left button.
void drag(QWidget& target, QPoint from, QPoint to)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton);
    mouse(target, QEvent::MouseMove, to, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, to, Qt::NoButton);
}

}  // namespace

TEST_CASE("Loop Instrument Creator string: the string image — the markers pluck; neck; bridge can be dragged")
{
    Application application;
    StringImage image;
    // 600 px of string for 600 mm: one pixel is one millimeter
    image.resize(600 + 2 * 14, 92);
    REQUIRE(image.xOf(0.0) - image.xOf(1.0) == 600);
    double stroke = -1.0;
    int slot = -1;
    double mm = -1.0;
    QObject::connect(&image, &StringImage::strokeDragged, [&](double a) { stroke = a; });
    QObject::connect(&image, &StringImage::pickupDragged, [&](int p, double m) {
        slot = p;
        mm = m;
    });
    image.set(0.25, 600.0, {Pickup{PickupKind::SingleCoil, 150.0}, Pickup{PickupKind::Humbucker, 40.0}}, true);

    // where the markers are, and what the mouse grabs there
    CHECK(image.placeOf(StringImage::HandleStroke).x() == image.xOf(0.25));
    CHECK(image.placeOf(StringImage::HandleNeck).x() == image.xOf(150.0 / 600.0));
    CHECK(image.gripAt(image.placeOf(StringImage::HandleStroke)) == StringImage::HandleStroke);
    CHECK(image.gripAt(image.placeOf(StringImage::HandleNeck)) == StringImage::HandleNeck);
    CHECK(image.gripAt(image.placeOf(StringImage::HandleBridge)) == StringImage::HandleBridge);
    // a humbucker can also be grabbed at its second coil (18 mm toward the nut)
    CHECK(image.gripAt(QPoint(image.xOf(58.0 / 600.0), image.placeOf(StringImage::HandleBridge).y())) == StringImage::HandleBridge);
    // nothing beside it
    CHECK(image.gripAt(QPoint(image.xOf(0.4), image.placeOf(StringImage::HandleStroke).y())) == StringImage::NoHandle);

    // the cursor changes over a marker — and back when the mouse moves on
    mouse(image, QEvent::MouseMove, image.placeOf(StringImage::HandleStroke), Qt::NoButton);
    CHECK(image.testAttribute(Qt::WA_SetCursor));
    CHECK(image.cursor().shape() == Qt::SizeHorCursor);
    mouse(image, QEvent::MouseMove, QPoint(image.xOf(0.45), 10), Qt::NoButton);
    CHECK(image.cursor().shape() == Qt::ArrowCursor);  // (a window without a parent keeps WA_SetCursor)

    // dragging pluck: the share follows the mouse, within the limits of the layer
    drag(image, image.placeOf(StringImage::HandleStroke), QPoint(image.xOf(0.4), 20));
    CHECK(stroke == doctest::Approx(0.4).epsilon(0.005));
    drag(image, image.placeOf(StringImage::HandleStroke), QPoint(image.xOf(0.0) + 30, 20));
    CHECK(stroke == kPluckPositionMin);
    drag(image, image.placeOf(StringImage::HandleStroke), QPoint(image.xOf(1.0), 20));
    CHECK(stroke == kPluckPositionMax);

    // dragging neck: the position in mm from the bridge, to the millimeter
    drag(image, image.placeOf(StringImage::HandleNeck), QPoint(image.xOf(200.0 / 600.0), 60));
    CHECK(slot == 0);
    CHECK(mm == 200.0);
    drag(image, image.placeOf(StringImage::HandleBridge), QPoint(image.xOf(25.0 / 600.0), 60));
    CHECK(slot == 1);
    CHECK(mm == 25.0);

    // a piezo is fixed at the bridge; without pickups (Extended KS) there are no markers below
    image.set(0.25, 600.0, {Pickup{}, Pickup{PickupKind::Piezo, 0.0}}, true);
    CHECK(image.placeOf(StringImage::HandleBridge) == QPoint(-1, -1));
    CHECK(image.placeOf(StringImage::HandleNeck) == QPoint(-1, -1));
    image.set(0.25, 600.0, {Pickup{PickupKind::SingleCoil, 150.0}, Pickup{}}, false);
    CHECK(image.gripAt(QPoint(image.xOf(0.25), 60)) == StringImage::NoHandle);

    // in the Creator: dragging sets the layer
    InstrumentCreator creator;
    Instrument wg = stringIndex(StringModel::Waveguide);
    wg.strings = StringSet{{40, 45, 50, 55, 59, 64}, 0, StringChoice::PerSound, 600.0};
    wg.layers[0].pickupNeck = Pickup{PickupKind::SingleCoil, 160.0};
    creator.openInstrument(wg);
    StringImage* inCreator = creator.stringImage();
    REQUIRE(inCreator != nullptr);
    CHECK_FALSE(inCreator->isHidden());
    inCreator->resize(600 + 2 * 14, 92);
    drag(*inCreator, inCreator->placeOf(StringImage::HandleStroke), QPoint(inCreator->xOf(0.3), 20));
    CHECK(creator.layer().pluckPosition == doctest::Approx(0.3).epsilon(0.005));
    CHECK(creator.findChild<QSlider*>(QStringLiteral("creatorPluckPosition"))->value() == 30);  // the control follows
    drag(*inCreator, inCreator->placeOf(StringImage::HandleNeck), QPoint(inCreator->xOf(120.0 / 600.0), 60));
    CHECK(creator.layer().pickupNeck.mmFromBridge == 120.0);
    // Classic: no string image
    creator.changeLayer([](Layer& s) { s.stringModel = StringModel::Classic; });
    CHECK(inCreator->isHidden());
}

TEST_CASE("Loop Instrument Creator string: the group Pickups — Pickup select; Type; Position; Cable")
{
    Application application;
    InstrumentCreator creator;
    auto* title = creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_pickups"));
    auto* neckKind = creator.findChild<QComboBox*>(QStringLiteral("creatorNeckType"));
    auto* bridgeKind = creator.findChild<QComboBox*>(QStringLiteral("creatorBridgeType"));
    auto* neckPlace = creator.findChild<QDoubleSpinBox*>(QStringLiteral("creatorNeckPosition"));
    auto* bridgePlace = creator.findChild<QDoubleSpinBox*>(QStringLiteral("creatorBridgePosition"));
    auto* takeNeck = creator.findChild<QPushButton*>(QStringLiteral("creatorPickupNeck"));
    auto* takeBoth = creator.findChild<QPushButton*>(QStringLiteral("creatorPickupBoth"));
    auto* takeBridge = creator.findChild<QPushButton*>(QStringLiteral("creatorPickupBridge"));
    auto* cable = creator.findChild<QSlider*>(QStringLiteral("creatorCable"));
    auto* resonance = creator.findChild<QLabel*>(QStringLiteral("creatorPickupResonance"));
    REQUIRE(title != nullptr);
    REQUIRE(neckKind != nullptr);
    REQUIRE(bridgeKind != nullptr);
    REQUIRE(neckPlace != nullptr);
    REQUIRE(bridgePlace != nullptr);
    REQUIRE(takeNeck != nullptr);
    REQUIRE(takeBoth != nullptr);
    REQUIRE(takeBridge != nullptr);
    REQUIRE(cable != nullptr);
    REQUIRE(resonance != nullptr);
    const auto select = [](QComboBox* selection, PickupKind kind) {
        selection->setCurrentIndex(selection->findData(static_cast<int>(kind)));
        Q_EMIT selection->activated(selection->currentIndex());
    };

    // Extended KS: no pickups
    creator.openInstrument(stringIndex(StringModel::ExtendedKs));
    CHECK(title->isHidden());
    CHECK(neckKind->parentWidget()->isHidden());
    CHECK(cable->isHidden());

    // Waveguide: the group, both slots at None — the position gray, Pickup select gray, Cable without effect
    Instrument wg = stringIndex(StringModel::Waveguide);
    wg.strings = StringSet{{40, 45, 50, 55, 59, 64}, 0, StringChoice::PerSound, 648.0};
    creator.openInstrument(wg);
    CHECK_FALSE(title->isHidden());
    CHECK_FALSE(neckKind->parentWidget()->isHidden());
    CHECK(neckKind->currentText() == QStringLiteral("None (acoustic)"));
    CHECK_FALSE(neckPlace->isEnabled());
    CHECK_FALSE(takeBoth->isEnabled());
    CHECK_FALSE(cable->isEnabled());
    CHECK(resonance->text() == QStringLiteral("Cable works only with a single coil or humbucker"));
    CHECK(neckPlace->value() == 160.0);  // the defaults from Zollner 2.8.2
    CHECK(bridgePlace->value() == 40.0);
    CHECK(neckPlace->maximum() == 648.0);  // no further than the string

    // a single coil at the neck: the position can be set, Cable takes effect, the resonance is displayed
    select(neckKind, PickupKind::SingleCoil);
    CHECK(creator.layer().pickupNeck.kind == PickupKind::SingleCoil);
    CHECK(neckPlace->isEnabled());
    CHECK(cable->isEnabled());
    CHECK(resonance->text().startsWith(QStringLiteral("Resonance: neck ≈ ")));
    CHECK_FALSE(takeBoth->isEnabled());  // the other slot is empty: there is nothing to select
    neckPlace->setValue(152.0);
    CHECK(creator.layer().pickupNeck.mmFromBridge == 152.0);

    // a humbucker at the bridge: Pickup select becomes selectable
    select(bridgeKind, PickupKind::Humbucker);
    CHECK(takeBoth->isEnabled());
    CHECK(takeBoth->isChecked());  // the default: Both
    takeBridge->click();
    CHECK(creator.layer().pickupSelection == PickupSelection::Bridge);
    CHECK(takeBridge->isChecked());
    CHECK(resonance->text().contains(QStringLiteral("bridge ≈ ")));
    // more capacitance: the resonance falls
    const double previous = pickupResonance(PickupKind::SingleCoil, creator.layer().cablePf).hz;
    cable->setValue(1500);
    CHECK(creator.layer().cablePf == 1500.0);
    CHECK(pickupResonance(PickupKind::SingleCoil, 1500.0).hz < previous);

    // a piezo at the bridge: its position is gray (it sits below the bridge)
    select(bridgeKind, PickupKind::Piezo);
    CHECK_FALSE(bridgePlace->isEnabled());
    CHECK(takeBoth->isEnabled());
    CHECK_FALSE(resonance->text().contains(QStringLiteral("bridge")));

    // the pickup markers in the string image follow the Type
    StringImage* image = creator.stringImage();
    image->resize(600 + 2 * 14, 92);
    CHECK(image->placeOf(StringImage::HandleNeck).x() == image->xOf(152.0 / 648.0));
    CHECK(image->placeOf(StringImage::HandleBridge) == QPoint(-1, -1));  // Piezo: no draggable marker

    // collapsing
    creator.setGroupClosed(QStringLiteral("pickups"), true);
    CHECK(neckKind->parentWidget()->isHidden());
    CHECK(cable->isHidden());
    creator.setGroupClosed(QStringLiteral("pickups"), false);
    CHECK_FALSE(cable->isHidden());
}
