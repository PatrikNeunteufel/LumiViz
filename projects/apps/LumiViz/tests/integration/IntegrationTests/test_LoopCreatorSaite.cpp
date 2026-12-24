/**
 ****************************************************************************************
 * @file   test_LoopCreatorSaite.cpp
 * @brief  Saiteninstrumente, Stufe 23e: Model und die Gruppen String und Body im
 *         Instrument-Creator (docs/audio/Saiten_Konzept.md §4; Skizze gebilligt,
 *         Patrik S132: S-U1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster. `LUMIVIZ_CREATOR_SAITE_BILD=<datei.png>` legt
 * zwei Bilder ab: eine Saite Waveguide mit Korpus, und (mit `_classic` im Namen)
 * dieselbe als Classic.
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

struct Anwendung
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

Instrument saite(StringModel modell)
{
    Instrument instrument;
    instrument.title = QStringLiteral("String");
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::String;
    s.stringModel = modell;
    return instrument;
}

}  // namespace

TEST_CASE("Loop Instrument Creator Saite: Model, die Gruppen String und Body — was bei welchem Verfahren steht")
{
    Anwendung anwendung;
    InstrumentCreator creator;  // nicht gezeigt: kein Fenster
    auto* modell = creator.findChild<QComboBox*>(QStringLiteral("creatorStringModel"));
    auto* korpus = creator.findChild<QComboBox*>(QStringLiteral("creatorBody"));
    auto* daempfung = creator.findChild<QSlider*>(QStringLiteral("creatorDamping"));
    auto* ort = creator.findChild<QSlider*>(QStringLiteral("creatorPluckPosition"));
    auto* klingen = creator.findChild<QSlider*>(QStringLiteral("creatorRingTime"));
    auto* anteil = creator.findChild<QSlider*>(QStringLiteral("creatorBodyAmount"));
    auto* stringTitel = creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_string"));
    auto* bodyTitel = creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_body"));
    REQUIRE(modell != nullptr);
    REQUIRE(korpus != nullptr);
    REQUIRE(daempfung != nullptr);
    REQUIRE(ort != nullptr);
    REQUIRE(klingen != nullptr);
    REQUIRE(anteil != nullptr);
    REQUIRE(stringTitel != nullptr);
    REQUIRE(bodyTitel != nullptr);
    const auto quelle = [&] { return creator.signalPath()->boxes().front().value; };

    // keine Saite: weder Model noch String noch Body
    Instrument sinus;
    creator.openInstrument(sinus);
    CHECK(modell->isHidden());
    CHECK(stringTitel->isHidden());
    CHECK(bodyTitel->isHidden());
    CHECK(korpus->isHidden());

    // Classic: Model und Damping wie bisher, keine Gruppen
    creator.openInstrument(saite(StringModel::Classic));
    CHECK_FALSE(modell->isHidden());
    CHECK(modell->currentText() == QStringLiteral("Classic"));
    CHECK_FALSE(daempfung->isHidden());
    CHECK(stringTitel->isHidden());
    CHECK(ort->isHidden());
    CHECK(korpus->isHidden());
    CHECK(quelle() == QStringLiteral("Plucked string · Classic"));

    // Extended KS ueber die Auswahl: die Gruppen statt Damping
    modell->setCurrentIndex(modell->findData(static_cast<int>(StringModel::ExtendedKs)));
    Q_EMIT modell->activated(modell->currentIndex());
    CHECK(creator.layer().stringModel == StringModel::ExtendedKs);
    CHECK(daempfung->isHidden());
    CHECK_FALSE(stringTitel->isHidden());
    CHECK_FALSE(bodyTitel->isHidden());
    CHECK_FALSE(ort->isHidden());
    CHECK_FALSE(korpus->isHidden());
    CHECK(quelle() == QStringLiteral("Plucked string · Extended KS"));
    // ohne Korpus ist Body amount grau
    CHECK(korpus->currentText() == QStringLiteral("None"));
    CHECK_FALSE(anteil->isEnabled());

    // die Regler stellen die Schicht
    ort->setValue(25);
    CHECK(creator.layer().pluckPosition == doctest::Approx(0.25));
    CHECK(ort->minimum() == 2);
    CHECK(ort->maximum() == 50);
    klingen->setValue(klingen->maximum());
    CHECK(creator.layer().ringSeconds == doctest::Approx(kRingSecondsMax));
    klingen->setValue(klingen->minimum());
    CHECK(creator.layer().ringSeconds == doctest::Approx(kRingSecondsMin));
    klingen->setValue(500);  // die Mitte der Skala: das geometrische Mittel, rund 1,73 s
    CHECK(creator.layer().ringSeconds == doctest::Approx(std::sqrt(kRingSecondsMin * kRingSecondsMax)).epsilon(0.01));
    creator.findChild<QSlider*>(QStringLiteral("creatorStiffness"))->setValue(40);
    CHECK(creator.layer().stiffness == doctest::Approx(0.4));

    // Body: Classical guitar, dann Body amount
    korpus->setCurrentIndex(korpus->findData(static_cast<int>(BodyKind::Classical)));
    Q_EMIT korpus->activated(korpus->currentIndex());
    CHECK(creator.layer().body == BodyKind::Classical);
    CHECK(anteil->isEnabled());
    anteil->setValue(80);
    CHECK(creator.layer().bodyAmount == doctest::Approx(0.8));

    // Waveguide: dieselben Gruppen
    creator.changeLayer([](Layer& s) { s.stringModel = StringModel::Waveguide; });
    CHECK(quelle() == QStringLiteral("Plucked string · Waveguide"));
    CHECK_FALSE(stringTitel->isHidden());
    CHECK(korpus->currentText() == QStringLiteral("Classical guitar"));

    // einklappen: String zu, Body bleibt offen
    creator.setGroupClosed(QStringLiteral("string"), true);
    CHECK(ort->isHidden());
    CHECK_FALSE(korpus->isHidden());
    creator.setGroupClosed(QStringLiteral("string"), false);
    CHECK_FALSE(ort->isHidden());

    // zurueck auf Classic: Damping, die Gruppen weg; die Werte bleiben in der Schicht
    creator.changeLayer([](Layer& s) { s.stringModel = StringModel::Classic; });
    CHECK_FALSE(daempfung->isHidden());
    CHECK(stringTitel->isHidden());
    CHECK(creator.layer().body == BodyKind::Classical);

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_SAITE_BILD"); !ziel.isEmpty())
    {
        InstrumentCreator gezeigt;
        Instrument wg = saite(StringModel::Waveguide);
        wg.title = QStringLiteral("Nylon");
        wg.strings = StringSet{{40, 45, 50, 55, 59, 64}, 0, StringChoice::PerSound, 650.0};
        wg.layers[0].body = BodyKind::Classical;
        // zwei Tonabnehmer, damit das Saitenbild ihre Marken zeigt (die Gruppe Pickups kommt in Teilschritt 4)
        wg.layers[0].pickupNeck = Pickup{PickupKind::SingleCoil, 160.0};
        wg.layers[0].pickupBridge = Pickup{PickupKind::Humbucker, 41.0};
        gezeigt.openInstrument(wg);
        gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
        gezeigt.resize(1280, 900);
        gezeigt.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        QCoreApplication::processEvents();
        CHECK(gezeigt.grab().save(ziel));
        const QFileInfo info(ziel);
        CHECK(gezeigt.stringImage()->grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_bild.") + info.suffix())));
        // die Gruppe Pickups ganz: String und Body eingeklappt
        gezeigt.setGroupClosed(QStringLiteral("string"), true);
        gezeigt.setGroupClosed(QStringLiteral("body"), true);
        QCoreApplication::processEvents();
        CHECK(gezeigt.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_pickups.") + info.suffix())));
        gezeigt.setGroupClosed(QStringLiteral("string"), false);
        gezeigt.setGroupClosed(QStringLiteral("body"), false);
        gezeigt.changeLayer([](Layer& s) { s.stringModel = StringModel::Classic; });
        QCoreApplication::processEvents();
        CHECK(gezeigt.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_classic.") + info.suffix())));
    }
}

namespace
{

void maus(QWidget& ziel, QEvent::Type art, QPoint ort, Qt::MouseButtons knoepfe)
{
    QMouseEvent ereignis(art, QPointF(ort), QPointF(ziel.mapToGlobal(ort)),
                         art == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, knoepfe, Qt::NoModifier);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

/// Von `von` nach `nach` ziehen, mit der linken Taste.
void ziehe(QWidget& ziel, QPoint von, QPoint nach)
{
    maus(ziel, QEvent::MouseButtonPress, von, Qt::LeftButton);
    maus(ziel, QEvent::MouseMove, nach, Qt::LeftButton);
    maus(ziel, QEvent::MouseButtonRelease, nach, Qt::NoButton);
}

}  // namespace

TEST_CASE("Loop Instrument Creator Saite: das Saitenbild — die Marken pluck, neck, bridge lassen sich ziehen")
{
    Anwendung anwendung;
    StringImage bild;
    // 600 px Saite fuer 600 mm: ein Punkt ist ein Millimeter
    bild.resize(600 + 2 * 14, 92);
    REQUIRE(bild.xOf(0.0) - bild.xOf(1.0) == 600);
    double anschlag = -1.0;
    int platz = -1;
    double mm = -1.0;
    QObject::connect(&bild, &StringImage::strokeDragged, [&](double a) { anschlag = a; });
    QObject::connect(&bild, &StringImage::pickupDragged, [&](int p, double m) {
        platz = p;
        mm = m;
    });
    bild.set(0.25, 600.0, {Pickup{PickupKind::SingleCoil, 150.0}, Pickup{PickupKind::Humbucker, 40.0}}, true);

    // wo die Marken stehen, und was die Maus dort greift
    CHECK(bild.placeOf(StringImage::HandleStroke).x() == bild.xOf(0.25));
    CHECK(bild.placeOf(StringImage::HandleNeck).x() == bild.xOf(150.0 / 600.0));
    CHECK(bild.gripAt(bild.placeOf(StringImage::HandleStroke)) == StringImage::HandleStroke);
    CHECK(bild.gripAt(bild.placeOf(StringImage::HandleNeck)) == StringImage::HandleNeck);
    CHECK(bild.gripAt(bild.placeOf(StringImage::HandleBridge)) == StringImage::HandleBridge);
    // ein Humbucker greift man auch an seiner zweiten Spule (18 mm zum Sattel hin)
    CHECK(bild.gripAt(QPoint(bild.xOf(58.0 / 600.0), bild.placeOf(StringImage::HandleBridge).y())) == StringImage::HandleBridge);
    // daneben nichts
    CHECK(bild.gripAt(QPoint(bild.xOf(0.4), bild.placeOf(StringImage::HandleStroke).y())) == StringImage::NoHandle);

    // der Zeiger wechselt ueber einer Marke — und zurueck, wenn die Maus weiterzieht
    maus(bild, QEvent::MouseMove, bild.placeOf(StringImage::HandleStroke), Qt::NoButton);
    CHECK(bild.testAttribute(Qt::WA_SetCursor));
    CHECK(bild.cursor().shape() == Qt::SizeHorCursor);
    maus(bild, QEvent::MouseMove, QPoint(bild.xOf(0.45), 10), Qt::NoButton);
    CHECK(bild.cursor().shape() == Qt::ArrowCursor);  // (ein Fenster ohne Eltern behaelt WA_SetCursor)

    // pluck ziehen: der Anteil folgt der Maus, in den Grenzen der Schicht
    ziehe(bild, bild.placeOf(StringImage::HandleStroke), QPoint(bild.xOf(0.4), 20));
    CHECK(anschlag == doctest::Approx(0.4).epsilon(0.005));
    ziehe(bild, bild.placeOf(StringImage::HandleStroke), QPoint(bild.xOf(0.0) + 30, 20));
    CHECK(anschlag == kPluckPositionMin);
    ziehe(bild, bild.placeOf(StringImage::HandleStroke), QPoint(bild.xOf(1.0), 20));
    CHECK(anschlag == kPluckPositionMax);

    // neck ziehen: die Lage in mm vom Steg, auf den Millimeter
    ziehe(bild, bild.placeOf(StringImage::HandleNeck), QPoint(bild.xOf(200.0 / 600.0), 60));
    CHECK(platz == 0);
    CHECK(mm == 200.0);
    ziehe(bild, bild.placeOf(StringImage::HandleBridge), QPoint(bild.xOf(25.0 / 600.0), 60));
    CHECK(platz == 1);
    CHECK(mm == 25.0);

    // ein Piezo steht fest am Steg; ohne Tonabnehmer (Extended KS) gibt es keine Marken darunter
    bild.set(0.25, 600.0, {Pickup{}, Pickup{PickupKind::Piezo, 0.0}}, true);
    CHECK(bild.placeOf(StringImage::HandleBridge) == QPoint(-1, -1));
    CHECK(bild.placeOf(StringImage::HandleNeck) == QPoint(-1, -1));
    bild.set(0.25, 600.0, {Pickup{PickupKind::SingleCoil, 150.0}, Pickup{}}, false);
    CHECK(bild.gripAt(QPoint(bild.xOf(0.25), 60)) == StringImage::NoHandle);

    // im Creator: das Ziehen stellt die Schicht
    InstrumentCreator creator;
    Instrument wg = saite(StringModel::Waveguide);
    wg.strings = StringSet{{40, 45, 50, 55, 59, 64}, 0, StringChoice::PerSound, 600.0};
    wg.layers[0].pickupNeck = Pickup{PickupKind::SingleCoil, 160.0};
    creator.openInstrument(wg);
    StringImage* imCreator = creator.stringImage();
    REQUIRE(imCreator != nullptr);
    CHECK_FALSE(imCreator->isHidden());
    imCreator->resize(600 + 2 * 14, 92);
    ziehe(*imCreator, imCreator->placeOf(StringImage::HandleStroke), QPoint(imCreator->xOf(0.3), 20));
    CHECK(creator.layer().pluckPosition == doctest::Approx(0.3).epsilon(0.005));
    CHECK(creator.findChild<QSlider*>(QStringLiteral("creatorPluckPosition"))->value() == 30);  // der Regler zieht nach
    ziehe(*imCreator, imCreator->placeOf(StringImage::HandleNeck), QPoint(imCreator->xOf(120.0 / 600.0), 60));
    CHECK(creator.layer().pickupNeck.mmFromBridge == 120.0);
    // Classic: kein Saitenbild
    creator.changeLayer([](Layer& s) { s.stringModel = StringModel::Classic; });
    CHECK(imCreator->isHidden());
}

TEST_CASE("Loop Instrument Creator Saite: die Gruppe Pickups — Pickup select, Type, Position, Cable")
{
    Anwendung anwendung;
    InstrumentCreator creator;
    auto* titel = creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_pickups"));
    auto* halsArt = creator.findChild<QComboBox*>(QStringLiteral("creatorNeckType"));
    auto* stegArt = creator.findChild<QComboBox*>(QStringLiteral("creatorBridgeType"));
    auto* halsOrt = creator.findChild<QDoubleSpinBox*>(QStringLiteral("creatorNeckPosition"));
    auto* stegOrt = creator.findChild<QDoubleSpinBox*>(QStringLiteral("creatorBridgePosition"));
    auto* nimmHals = creator.findChild<QPushButton*>(QStringLiteral("creatorPickupNeck"));
    auto* nimmBeide = creator.findChild<QPushButton*>(QStringLiteral("creatorPickupBoth"));
    auto* nimmSteg = creator.findChild<QPushButton*>(QStringLiteral("creatorPickupBridge"));
    auto* kabel = creator.findChild<QSlider*>(QStringLiteral("creatorCable"));
    auto* resonanz = creator.findChild<QLabel*>(QStringLiteral("creatorPickupResonance"));
    REQUIRE(titel != nullptr);
    REQUIRE(halsArt != nullptr);
    REQUIRE(stegArt != nullptr);
    REQUIRE(halsOrt != nullptr);
    REQUIRE(stegOrt != nullptr);
    REQUIRE(nimmHals != nullptr);
    REQUIRE(nimmBeide != nullptr);
    REQUIRE(nimmSteg != nullptr);
    REQUIRE(kabel != nullptr);
    REQUIRE(resonanz != nullptr);
    const auto waehle = [](QComboBox* auswahl, PickupKind art) {
        auswahl->setCurrentIndex(auswahl->findData(static_cast<int>(art)));
        Q_EMIT auswahl->activated(auswahl->currentIndex());
    };

    // Extended KS: keine Tonabnehmer
    creator.openInstrument(saite(StringModel::ExtendedKs));
    CHECK(titel->isHidden());
    CHECK(halsArt->parentWidget()->isHidden());
    CHECK(kabel->isHidden());

    // Waveguide: die Gruppe, beide Plaetze auf None — die Position grau, Pickup select grau, Cable wirkungslos
    Instrument wg = saite(StringModel::Waveguide);
    wg.strings = StringSet{{40, 45, 50, 55, 59, 64}, 0, StringChoice::PerSound, 648.0};
    creator.openInstrument(wg);
    CHECK_FALSE(titel->isHidden());
    CHECK_FALSE(halsArt->parentWidget()->isHidden());
    CHECK(halsArt->currentText() == QStringLiteral("None (acoustic)"));
    CHECK_FALSE(halsOrt->isEnabled());
    CHECK_FALSE(nimmBeide->isEnabled());
    CHECK_FALSE(kabel->isEnabled());
    CHECK(resonanz->text() == QStringLiteral("Cable works only with a single coil or humbucker"));
    CHECK(halsOrt->value() == 160.0);  // die Vorgaben aus Zollner 2.8.2
    CHECK(stegOrt->value() == 40.0);
    CHECK(halsOrt->maximum() == 648.0);  // nicht weiter als die Saite

    // ein Single coil am Hals: die Position stellt sich, Cable wirkt, die Resonanz steht da
    waehle(halsArt, PickupKind::SingleCoil);
    CHECK(creator.layer().pickupNeck.art == PickupKind::SingleCoil);
    CHECK(halsOrt->isEnabled());
    CHECK(kabel->isEnabled());
    CHECK(resonanz->text().startsWith(QStringLiteral("Resonance: neck ≈ ")));
    CHECK_FALSE(nimmBeide->isEnabled());  // der andere Platz ist leer: es gibt nichts zu waehlen
    halsOrt->setValue(152.0);
    CHECK(creator.layer().pickupNeck.mmFromBridge == 152.0);

    // ein Humbucker am Steg: Pickup select wird waehlbar
    waehle(stegArt, PickupKind::Humbucker);
    CHECK(nimmBeide->isEnabled());
    CHECK(nimmBeide->isChecked());  // die Vorgabe: Both
    nimmSteg->click();
    CHECK(creator.layer().pickupSelection == PickupSelection::Bridge);
    CHECK(nimmSteg->isChecked());
    CHECK(resonanz->text().contains(QStringLiteral("bridge ≈ ")));
    // mehr Kapazitaet: die Resonanz sinkt
    const double vorher = pickupResonance(PickupKind::SingleCoil, creator.layer().cablePf).hz;
    kabel->setValue(1500);
    CHECK(creator.layer().cablePf == 1500.0);
    CHECK(pickupResonance(PickupKind::SingleCoil, 1500.0).hz < vorher);

    // ein Piezo am Steg: seine Position ist grau (er sitzt unter dem Steg)
    waehle(stegArt, PickupKind::Piezo);
    CHECK_FALSE(stegOrt->isEnabled());
    CHECK(nimmBeide->isEnabled());
    CHECK_FALSE(resonanz->text().contains(QStringLiteral("bridge")));

    // die Tonabnehmer-Marken im Saitenbild folgen dem Type
    StringImage* bild = creator.stringImage();
    bild->resize(600 + 2 * 14, 92);
    CHECK(bild->placeOf(StringImage::HandleNeck).x() == bild->xOf(152.0 / 648.0));
    CHECK(bild->placeOf(StringImage::HandleBridge) == QPoint(-1, -1));  // Piezo: keine ziehbare Marke

    // einklappen
    creator.setGroupClosed(QStringLiteral("pickups"), true);
    CHECK(halsArt->parentWidget()->isHidden());
    CHECK(kabel->isHidden());
    creator.setGroupClosed(QStringLiteral("pickups"), false);
    CHECK_FALSE(kabel->isHidden());
}
