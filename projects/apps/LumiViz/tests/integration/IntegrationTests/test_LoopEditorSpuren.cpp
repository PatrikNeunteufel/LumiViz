/**
 ****************************************************************************************
 * @file   test_LoopEditorSpuren.cpp
 * @brief  Loop, Stufe 28d: die Spuren ueber der Zeit im Instrument-Editor
 *         (docs/audio/Spielweisen_Konzept.md §1a, §3; Entscheide Patrik S140: SF6 a,
 *         SF7 a, SK1 a, SK2 a, SK3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster; die Instrumente liegen als Dateien in einem
 * Wegwerf-Ordner. `LUMIVIZ_EDITOR_SPUREN_BILD=<datei.png>` legt ein Bild des Editors ab
 * (eine Gitarre mit Tonabnehmer und einer Schicht mit Own note: alle fuenf Spuren).
 *
 * - Welche Spuren ein Instrument traegt (`traegtSpur`, `pitchBereichHt`).
 * - Die Leiste im Raster: Lage unter der Spur Strum, ueber den Tab-Linien; Werte und
 *   Stellen; Kuerzel und Namen; der Wert als Text.
 * - Ueber den Editor, wie im Programm: die Zeile *Lanes*, ein Punkt setzen, ziehen (mit
 *   Alt frei), Doppelklick, *Clear lane* — je ein Schritt fuer Undo, im Loop angekommen;
 *   ausblenden ist nur Ansicht (SK1 a).
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/StringSets.hpp"
#include "loop/TimeLane.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDir>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QTemporaryDir>

using namespace lumi::loop;
using Leiste = NoteGrid::StripLane;

namespace
{

struct Anwendung
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

/// Eine Gitarre mit einer Saite: *Extended KS* ohne Tonabnehmer, oder *Waveguide* mit einem.
Instrument gitarre(bool abnehmer = false)
{
    Instrument i;
    i.title = QStringLiteral("Steel");
    i.strings.openNote = {40, 45, 50, 55, 59, 64};
    i.strings.scaleLengthMm = 645.0;
    Layer& s = i.layers[0];
    s.oscillation = Oscillation::String;
    s.stringModel = abnehmer ? StringModel::Waveguide : StringModel::ExtendedKs;
    if (abnehmer) s.pickupBridge = Pickup{PickupKind::Humbucker, 40.0};
    return i;
}

/// Eine Sinus-Schicht, die der Saite folgt oder ihre eigene Note spielt.
Layer sinus(bool folgt)
{
    Layer s;
    s.followsString = folgt;
    s.pitchRangeHt = 5.0;
    return s;
}

/// Ein Loop in 4/4 mit einem Muster „Mel" fuer dieses Instrument: zwei Noten.
Loop probe(const QString& instrument)
{
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
    mel.instrument = instrument;
    mel.notes = {Note{0, 4, 52, 1.0, -1}, Note{8, 4, 55, 1.0, -1}};
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

void maus(QWidget* ziel, QEvent::Type art, QPoint ort, Qt::MouseButtons gedrueckt,
          Qt::KeyboardModifiers tasten = Qt::NoModifier)
{
    const Qt::MouseButton knopf = art == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent e(art, ort, ziel->mapToGlobal(ort), knopf, gedrueckt, tasten);
    QCoreApplication::sendEvent(ziel, &e);
}

void klick(QWidget* ziel, QPoint ort)
{
    maus(ziel, QEvent::MouseButtonPress, ort, Qt::LeftButton);
    maus(ziel, QEvent::MouseButtonRelease, ort, Qt::NoButton);
}

}  // namespace

TEST_SUITE("LoopEditorSpuren")
{
    TEST_CASE("Loop Editor Spuren 28d-1: welche Spuren ein Instrument traegt (SF6 a, SF7 a)")
    {
        const auto spuren = [](const Instrument& i) {
            std::vector<bool> traegt;
            for (const ControlLane s : kAllControlLanes) traegt.push_back(carriesLane(i, s));
            return traegt;  // Sustain, Sostenuto, Expression, Vibrato, Pitch
        };
        // ein Synth: alle fuenf, Pitch so weit wie seine Pitch range
        Instrument synth;
        CHECK(spuren(synth) == std::vector<bool>{true, true, true, true, true});
        CHECK(instrumentPitchRangeHt(synth) == kPitchRangeDefault);
        // die Saite allein, ohne Tonabnehmer und Hebel: nur Vibrato (der Finger)
        Instrument ks = gitarre();
        CHECK(spuren(ks) == std::vector<bool>{false, false, false, true, false});
        CHECK(instrumentPitchRangeHt(ks) == 0.0);
        // mit Vibratohebel: Pitch, so weit wie seine groessere Grenze
        ks.strings.tremoloArmDownHt = 3.0;
        ks.strings.tremoloArmUpHt = 1.0;
        CHECK(spuren(ks) == std::vector<bool>{false, false, false, true, true});
        CHECK(instrumentPitchRangeHt(ks) == 3.0);
        // mit Tonabnehmer: Expression
        CHECK(spuren(gitarre(true)) == std::vector<bool>{false, false, true, true, false});
        // eine Schicht, die der Saite folgt: Expression, Vibrato, Pitch — die Pedale nicht (28b)
        Instrument folgend = gitarre();
        folgend.layers.push_back(sinus(true));
        CHECK(spuren(folgend) == std::vector<bool>{false, false, true, true, true});
        CHECK(instrumentPitchRangeHt(folgend) == 5.0);
        // eine mit Own note: alle fuenf
        Instrument eigen = gitarre();
        eigen.layers.push_back(sinus(false));
        CHECK(spuren(eigen) == std::vector<bool>{true, true, true, true, true});
        // keine Schicht an: keine
        synth.layers[0].an = false;
        CHECK(spuren(synth) == std::vector<bool>{false, false, false, false, false});
    }

    TEST_CASE("Loop Editor Spuren 28d-2: die Leiste im Raster — Lage, Werte, Stellen, Namen")
    {
        Anwendung anwendung;
        NoteGrid raster;
        Pattern m = probe(QStringLiteral("probe")).pattern.front();
        m.timeLanes.from(ControlLane::Expression) = {{4.0, 0.5}, {12.0, 1.0}};
        m.timeLanes.from(ControlLane::Pitch) = {{0.0, 0.0}, {8.0, 7.0}};  // jenseits des Bereichs: gekappt gezeichnet
        raster.setPattern(m, 4, 4);
        raster.setCarriedLanes({true, true, true, true, true}, 2.0);
        raster.resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);

        // SK1 a: beim Oeffnen die Spuren mit Werten
        CHECK(raster.visibleLanes().empty());
        raster.showLanesWithValues();
        const std::vector<Leiste> sichtbar = raster.visibleLanes();
        REQUIRE(sichtbar.size() == 2);
        CHECK(sichtbar[0] == Leiste{ControlLane::Expression, {}});
        CHECK(sichtbar[1] == Leiste{ControlLane::Pitch, {}});
        CHECK(raster.offeredLanes().size() == 5);
        // ohne Saiten: unter der Zeile der Takte, darueber die Noten
        CHECK(raster.lanesTop() == NoteGrid::kHeaderHeight);
        CHECK(raster.lanesHeight() == 2 * NoteGrid::kLaneHeight);
        CHECK(raster.gridTop() == NoteGrid::kHeaderHeight + 2 * NoteGrid::kLaneHeight);
        CHECK(raster.laneAt(raster.laneTop(1) + 3) == 1);
        CHECK(raster.laneAt(raster.gridTop() + 1) == -1);
        CHECK(raster.pitchAt(raster.laneTop(0) + 2) == -1);  // die Spuren sind keine Tonhoehen

        // Werte: Expression 0 … 1, Pitch im Bereich des Instruments, eine Spur hin und zurueck
        CHECK(raster.laneRange(sichtbar[0]) == std::pair<double, double>{0.0, 1.0});
        CHECK(raster.laneRange(sichtbar[1]) == std::pair<double, double>{-2.0, 2.0});
        CHECK(raster.valueAt(0, raster.yOfValue(0, 0.5)) == doctest::Approx(0.5));
        CHECK(raster.valueAt(1, raster.yOfValue(1, -1.0)) == doctest::Approx(-1.0));
        CHECK(raster.valueAt(1, raster.laneTop(1)) == 2.0);  // ganz oben: die Grenze
        // Stellen: auf den Schritt, mit Alt frei
        CHECK(raster.positionAt(raster.xOfPosition(5.0) + 3, false) == 5.0);
        CHECK(raster.positionAt(raster.xOfPosition(5.0) + 4, true) == 5.25);
        CHECK(raster.lanePointAt(0, QPoint(raster.xOfPosition(4.0) + 2, raster.yOfValue(0, 0.5) - 1)) == 0);
        CHECK(raster.lanePointAt(0, QPoint(raster.xOfPosition(8.0), raster.yOfValue(0, 0.5))) == -1);

        // SK2 a: Kuerzel und Namen; der Wert als Text
        CHECK(NoteGrid::laneAbbreviation(sichtbar[0]) == QStringLiteral("Expr"));
        CHECK(NoteGrid::laneAbbreviation(Leiste{ControlLane::Sostenuto, {}}) == QStringLiteral("Sost"));
        CHECK(NoteGrid::laneAbbreviation(Leiste{ControlLane::Sustain, QStringLiteral("unaCorda")}) == QStringLiteral("unaCor"));
        CHECK(NoteGrid::laneName(sichtbar[1]) == QStringLiteral("Pitch"));
        CHECK(NoteGrid::valueText(sichtbar[0], 0.5) == QStringLiteral("0.50 (-12.0 dB)"));
        CHECK(NoteGrid::valueText(Leiste{ControlLane::Sustain, {}}, 0.5) == QStringLiteral("50 %"));
        CHECK(NoteGrid::valueText(sichtbar[1], 1.5) == QStringLiteral("+1.50 semitones"));
        CHECK(NoteGrid::valueText(Leiste{ControlLane::Vibrato, {}}, 30.0) == QStringLiteral("30 cents"));

        // mit Saiten: Strum, dann die Spuren, dann die Tab-Linien
        StringSet saiten = gitarre().strings;
        raster.setStrings(saiten);
        CHECK(raster.lanesTop() == raster.strumTop() + NoteGrid::kStrumHeight);
        CHECK(raster.tabTop() == raster.lanesTop() + 2 * NoteGrid::kLaneHeight);
        CHECK(raster.gridTop() == raster.tabTop() + raster.tabHeight());
        CHECK(raster.strumAt(QPoint(raster.xFromStep(0) + 4, raster.strumTop() + 8)) == 0);
        CHECK(raster.strumAt(QPoint(raster.xFromStep(0) + 4, raster.laneTop(0) + 8)) == -1);
        CHECK(raster.tabStringAt(raster.laneTop(1) + 8) == -1);

        // ausblenden ist nur Ansicht (SK1 a)
        raster.setLaneVisible(sichtbar[1], false);
        CHECK(raster.visibleLanes().size() == 1);
        CHECK(raster.hasValues(sichtbar[1]));
        CHECK(raster.pattern().timeLanes.from(ControlLane::Pitch).size() == 2);
    }

    TEST_CASE("Loop Editor Spuren 28d-3: ueber den Editor — setzen, ziehen, loeschen, Clear lane")
    {
        // wie im Programm: das Raster meldet, der Editor baut die neue Fassung des Loops,
        // das Panel gibt sie mit setLoop zurueck
        Anwendung anwendung;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        Instrument keys;
        keys.title = QStringLiteral("Keys");
        const QString datei = QDir(ordner.path()).filePath(QStringLiteral("keys.lvinst"));
        REQUIRE(saveInstrument(keys, datei));

        InstrumentEditor editor;
        Loop loop = probe(datei);
        QStringList gemeldet;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
            gemeldet << was;
            loop = neu;
            editor.setLoop(loop);
        });
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        NoteGrid* raster = editor.grid();
        raster->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);
        const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };
        const auto expression = [&]() { return mel().timeLanes.from(ControlLane::Expression); };

        // die Zeile Lanes: je Spur des Synths ein Haken, in der Reihenfolge der Skizze; ohne Werte aus
        const std::vector<QCheckBox*>& haken = editor.laneCheckBoxes();
        REQUIRE(haken.size() == 5);
        CHECK(haken[0]->text() == QStringLiteral("Sustain"));
        CHECK(haken[4]->text() == QStringLiteral("Pitch"));
        for (QCheckBox* h : haken) CHECK_FALSE(h->isChecked());
        CHECK(raster->lanesHeight() == 0);
        const int notenVorher = raster->gridTop();
        haken[2]->setChecked(true);  // Expression
        REQUIRE(raster->visibleLanes().size() == 1);
        CHECK(raster->gridTop() == notenVorher + NoteGrid::kLaneHeight);
        CHECK(gemeldet.isEmpty());  // einblenden aendert den Loop nicht

        // ein Klick setzt einen Punkt auf den Schritt — ein Schritt fuer Undo, im Loop angekommen
        const int y = raster->yOfValue(0, 0.5);
        klick(raster, QPoint(raster->xOfPosition(4.0) + 3, y));
        REQUIRE(gemeldet.size() == 1);
        CHECK(gemeldet.back() == QStringLiteral("Add lane point"));
        CHECK(expression() == std::vector<LanePoint>{{4.0, 0.5}});
        CHECK(raster->pattern().timeLanes.from(ControlLane::Expression).size() == 1);

        // ziehen: auf Schritt 6 und hoeher; mit Alt frei
        const QPoint punkt(raster->xOfPosition(4.0), y);
        maus(raster, QEvent::MouseButtonPress, punkt, Qt::LeftButton);
        maus(raster, QEvent::MouseMove, QPoint(raster->xOfPosition(6.0) + 2, raster->yOfValue(0, 0.75)), Qt::LeftButton);
        maus(raster, QEvent::MouseButtonRelease, QPoint(raster->xOfPosition(6.0) + 2, raster->yOfValue(0, 0.75)), Qt::NoButton);
        REQUIRE(gemeldet.size() == 2);
        CHECK(gemeldet.back() == QStringLiteral("Move lane point"));
        CHECK(expression() == std::vector<LanePoint>{{6.0, 0.75}});
        const QPoint neu(raster->xOfPosition(6.0), raster->yOfValue(0, 0.75));
        maus(raster, QEvent::MouseButtonPress, neu, Qt::LeftButton, Qt::AltModifier);
        maus(raster, QEvent::MouseMove, QPoint(raster->xOfPosition(6.0) + 4, neu.y()), Qt::LeftButton, Qt::AltModifier);
        maus(raster, QEvent::MouseButtonRelease, QPoint(raster->xOfPosition(6.0) + 4, neu.y()), Qt::NoButton, Qt::AltModifier);
        CHECK(expression() == std::vector<LanePoint>{{6.25, 0.75}});

        // ein Punkt bleibt zwischen seinen Nachbarn
        klick(raster, QPoint(raster->xOfPosition(10.0), raster->yOfValue(0, 0.25)));
        REQUIRE(expression().size() == 2);
        maus(raster, QEvent::MouseButtonPress, QPoint(raster->xOfPosition(10.0), raster->yOfValue(0, 0.25)), Qt::LeftButton);
        maus(raster, QEvent::MouseMove, QPoint(raster->xOfPosition(2.0), raster->yOfValue(0, 0.25)), Qt::LeftButton);
        maus(raster, QEvent::MouseButtonRelease, QPoint(raster->xOfPosition(2.0), raster->yOfValue(0, 0.25)), Qt::NoButton);
        CHECK(expression().back().position == 10.0);

        // §4q (SPT-2): ein Doppelklick oeffnet das Feld fuer den Wert, ein Rechtsklick auf den Punkt loescht ihn
        const int vorDoppel = static_cast<int>(gemeldet.size());
        const QPoint zweiter(raster->xOfPosition(10.0), raster->yOfValue(0, 0.25));
        maus(raster, QEvent::MouseButtonPress, zweiter, Qt::LeftButton);
        maus(raster, QEvent::MouseButtonRelease, zweiter, Qt::NoButton);
        CHECK(static_cast<int>(gemeldet.size()) == vorDoppel);  // greifen ohne ziehen aendert nichts
        QString titel;
        lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& d) {
            auto* feld = qobject_cast<QInputDialog*>(&d);
            REQUIRE(feld != nullptr);
            titel = d.windowTitle();
            CHECK(feld->doubleValue() == doctest::Approx(0.25));
            feld->setDoubleValue(0.4);
            return static_cast<int>(QDialog::Accepted);
        });
        maus(raster, QEvent::MouseButtonDblClick, zweiter, Qt::LeftButton);
        lumi::ui::setzeDialogBeobachterFuerTests({});
        CHECK(titel == QStringLiteral("Expression"));
        CHECK(gemeldet.back() == QStringLiteral("Change lane point"));
        CHECK(expression() == std::vector<LanePoint>{{6.25, 0.75}, {10.0, 0.4}});
        const QPoint geaendert(raster->xOfPosition(10.0), raster->yOfValue(0, 0.4));
        QContextMenuEvent aufPunkt(QContextMenuEvent::Mouse, geaendert, raster->mapToGlobal(geaendert));
        QCoreApplication::sendEvent(raster, &aufPunkt);
        CHECK(gemeldet.back() == QStringLiteral("Delete lane point"));
        CHECK(expression() == std::vector<LanePoint>{{6.25, 0.75}});

        // das Menue: Clear lane
        QStringList eintraege;
        lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
            QAction* leeren = nullptr;
            for (QAction* a : menue.actions())
            {
                eintraege << a->text() + (a->isEnabled() ? QString() : QStringLiteral(" (off)"));
                if (a->text() == QStringLiteral("Clear lane")) leeren = a;
            }
            return leeren;
        });
        const QPoint frei(raster->xOfPosition(12.0), raster->laneTop(0) + 10);
        QContextMenuEvent rechts(QContextMenuEvent::Mouse, frei, raster->mapToGlobal(frei));
        QCoreApplication::sendEvent(raster, &rechts);
        lumi::ui::setzeMenueBeobachterFuerTests({});
        CHECK(eintraege == QStringList{QStringLiteral("Clear lane")});  // SPT-2: einen Punkt loescht der Rechtsklick auf ihn
        CHECK(gemeldet.back() == QStringLiteral("Clear lane"));
        CHECK(expression().empty());
        CHECK(raster->visibleLanes().size() == 1);  // die Spur bleibt eingeblendet, jetzt leer

        // SK1 a: eine ausgeblendete Spur mit Werten traegt einen Punkt hinter dem Namen und klingt weiter
        klick(raster, QPoint(raster->xOfPosition(2.0), raster->yOfValue(0, 0.5)));
        haken[2]->setChecked(false);
        CHECK(haken[2]->text() == QString::fromUtf8("Expression •"));
        CHECK(haken[2]->toolTip() == QStringLiteral("hidden, still playing"));
        CHECK(expression().size() == 1);
        CHECK(raster->lanesHeight() == 0);

        // ein Instrument, das Expression nicht traegt: die Spur mit Werten bleibt angeboten
        Instrument steel = gitarre();
        const QString steelDatei = QDir(ordner.path()).filePath(QStringLiteral("steel.lvinst"));
        REQUIRE(saveInstrument(steel, steelDatei));
        editor.setInstrument(steelDatei);
        CHECK(gemeldet.back() == QStringLiteral("Change instrument"));
        REQUIRE(editor.laneCheckBoxes().size() == 2);  // Expression (mit Werten) und Vibrato
        CHECK(editor.laneCheckBoxes()[0]->text() == QString::fromUtf8("Expression •"));
        CHECK(editor.laneCheckBoxes()[0]->toolTip().contains(QStringLiteral("does not use it")));
        CHECK(editor.laneCheckBoxes()[1]->text() == QStringLiteral("Vibrato"));
    }

    TEST_CASE("Loop Editor Spuren SPT-2: ueber den Editor — Vorgabe, Sprung, Griff, Strich, Zeiger, Pedal als Rampe")
    {
        Anwendung anwendung;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        Instrument keys;
        keys.title = QStringLiteral("Keys");
        keys.layers[0].vibratoCent = 25.0;
        const QString datei = QDir(ordner.path()).filePath(QStringLiteral("keys.lvinst"));
        REQUIRE(saveInstrument(keys, datei));

        InstrumentEditor editor;
        Loop loop = probe(datei);
        QStringList gemeldet;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
            gemeldet << was;
            loop = neu;
            editor.setLoop(loop);
        });
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        NoteGrid* raster = editor.grid();
        raster->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);
        const auto spur = [&](ControlLane s) { return loop.findPattern(QStringLiteral("Mel"))->timeLanes.from(s); };

        // SV1 a: die Vorgaben — Expression 1, Vibrato die Tiefe der Schicht, Pedale 0
        CHECK(raster->defaultOfLane(Leiste{ControlLane::Expression, {}}) == 1.0);
        CHECK(raster->defaultOfLane(Leiste{ControlLane::Vibrato, {}}) == 25.0);
        CHECK(raster->defaultOfLane(Leiste{ControlLane::Sustain, {}}) == 0.0);

        editor.laneCheckBoxes()[2]->setChecked(true);  // Expression
        REQUIRE(raster->visibleLanes().size() == 1);
        klick(raster, QPoint(raster->xOfPosition(4.0), raster->yOfValue(0, 0.1)));
        REQUIRE(spur(ControlLane::Expression).size() == 1);
        CHECK(spur(ControlLane::Expression)[0].position == 4.0);
        CHECK(std::abs(spur(ControlLane::Expression)[0].value - 0.1) < 0.04);  // der Wert unter der Maus: auf eine Pixelzeile

        // Zeiger und Hinweis (§4q): ueber dem Punkt die offene Hand, daneben das Fadenkreuz
        const QLabel* geste = editor.findChild<QLabel*>(QStringLiteral("instrumentGestureHint"));
        REQUIRE(geste != nullptr);
        maus(raster, QEvent::MouseMove, QPoint(raster->xOfPosition(4.0), raster->yOfValue(0, 0.1)), Qt::NoButton);
        CHECK(raster->cursor().shape() == Qt::OpenHandCursor);
        CHECK(geste->text().contains(QStringLiteral("Shift+click: make it a jump")));
        maus(raster, QEvent::MouseMove, QPoint(raster->xOfPosition(12.0), raster->yOfValue(0, 0.5)), Qt::NoButton);
        CHECK(raster->cursor().shape() == Qt::CrossCursor);
        CHECK(geste->text().startsWith(QStringLiteral("Click: add a point")));

        // Shift+Klick: ein Sprung — der zweite Griff wird gleich nach oben gezogen
        maus(raster, QEvent::MouseButtonPress, QPoint(raster->xOfPosition(4.0), raster->yOfValue(0, 0.1)), Qt::LeftButton,
             Qt::ShiftModifier);
        maus(raster, QEvent::MouseMove, QPoint(raster->xOfPosition(6.0), raster->yOfValue(0, 0.9)), Qt::LeftButton, Qt::ShiftModifier);
        maus(raster, QEvent::MouseButtonRelease, QPoint(raster->xOfPosition(6.0), raster->yOfValue(0, 0.9)), Qt::NoButton,
             Qt::ShiftModifier);
        CHECK(gemeldet.back() == QStringLiteral("Add jump"));
        REQUIRE(spur(ControlLane::Expression).size() == 2);
        CHECK(spur(ControlLane::Expression)[0].position == 4.0);
        CHECK(std::abs(spur(ControlLane::Expression)[0].value - 0.1) < 0.04);
        CHECK(spur(ControlLane::Expression)[1].position == 4.0);  // der Griff bleibt an der Stelle
        CHECK(spur(ControlLane::Expression)[1].value == doctest::Approx(0.9).epsilon(0.05));

        // ein Griff des Sprungs: nur senkrecht
        const double oben = spur(ControlLane::Expression)[1].value;
        maus(raster, QEvent::MouseButtonPress, QPoint(raster->xOfPosition(4.0), raster->yOfValue(0, oben)), Qt::LeftButton);
        maus(raster, QEvent::MouseMove, QPoint(raster->xOfPosition(8.0), raster->yOfValue(0, 0.8)), Qt::LeftButton);
        maus(raster, QEvent::MouseButtonRelease, QPoint(raster->xOfPosition(8.0), raster->yOfValue(0, 0.8)), Qt::NoButton);
        CHECK(gemeldet.back() == QStringLiteral("Move lane point"));
        CHECK(spur(ControlLane::Expression)[1].position == 4.0);
        CHECK(spur(ControlLane::Expression)[1].value == doctest::Approx(0.8).epsilon(0.05));

        // der Strich zwischen den Griffen: beide waagrecht, die Werte bleiben
        const QPoint strich(raster->xOfPosition(4.0), raster->yOfValue(0, 0.45));
        CHECK(raster->jumpLineAt(0, strich) == 0);
        maus(raster, QEvent::MouseMove, strich, Qt::NoButton);
        CHECK(raster->cursor().shape() == Qt::SizeHorCursor);
        CHECK(geste->text() == QStringLiteral("Drag sideways: move the jump"));
        const double untenWert = spur(ControlLane::Expression)[0].value;
        const double obenWert = spur(ControlLane::Expression)[1].value;
        maus(raster, QEvent::MouseButtonPress, strich, Qt::LeftButton);
        maus(raster, QEvent::MouseMove, QPoint(raster->xOfPosition(8.0), strich.y() + 6), Qt::LeftButton);
        maus(raster, QEvent::MouseButtonRelease, QPoint(raster->xOfPosition(8.0), strich.y() + 6), Qt::NoButton);
        CHECK(spur(ControlLane::Expression) == std::vector<LanePoint>{{8.0, untenWert}, {8.0, obenWert}});

        // ein Pedal ist eine Linie (SV2 a): zwei Klicks sind eine Rampe, kein Treppenschritt
        editor.laneCheckBoxes()[2]->setChecked(false);
        editor.laneCheckBoxes()[0]->setChecked(true);  // Sustain
        REQUIRE(raster->visibleLanes().size() == 1);
        klick(raster, QPoint(raster->xOfPosition(2.0), raster->yOfValue(0, 1.0)));
        klick(raster, QPoint(raster->xOfPosition(10.0), raster->yOfValue(0, 0.0)));
        CHECK(spur(ControlLane::Sustain) == std::vector<LanePoint>{{2.0, 1.0}, {10.0, 0.0}});
        CHECK(curveAt(spur(ControlLane::Sustain), 6.0, 0.0) == doctest::Approx(0.5));
    }

    TEST_CASE("Loop Editor Spuren 28d: ein anderes Muster oeffnen zeigt seine Spuren mit Werten (SK1 a)")
    {
        Anwendung anwendung;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        Instrument keys;
        const QString datei = QDir(ordner.path()).filePath(QStringLiteral("keys.lvinst"));
        REQUIRE(saveInstrument(keys, datei));
        Loop loop = probe(datei);
        Pattern zweites = loop.pattern.front();
        zweites.name = QStringLiteral("Bass");
        zweites.timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}, {8.0, 0.0}};
        loop.pattern.push_back(zweites);
        loop.channels.front().clips.push_back(LoopClip(QStringLiteral("Bass"), 1, 1));
        loop.sanitize();

        InstrumentEditor editor;
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        CHECK(editor.grid()->visibleLanes().empty());
        REQUIRE(editor.showState(loop, QStringLiteral("Bass")));
        REQUIRE(editor.grid()->visibleLanes().size() == 1);
        CHECK(editor.grid()->visibleLanes()[0] == Leiste{ControlLane::Sustain, {}});
        CHECK(editor.laneCheckBoxes()[0]->isChecked());
    }

    TEST_CASE("Loop Editor Spuren 28d: Bild des Editors mit allen fuenf Spuren")
    {
        const QString ziel = qEnvironmentVariable("LUMIVIZ_EDITOR_SPUREN_BILD");
        if (ziel.isEmpty()) return;
        Anwendung anwendung;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        Instrument voll = gitarre(true);
        voll.strings.tremoloArmDownHt = 2.0;
        voll.strings.tremoloArmUpHt = 1.0;
        voll.layers.push_back(sinus(false));
        const QString datei = QDir(ordner.path()).filePath(QStringLiteral("voll.lvinst"));
        REQUIRE(saveInstrument(voll, datei));
        Loop bild = probe(datei);
        TimeLanes& z = bild.pattern.front().timeLanes;
        // SPT-2: Spruenge als Strich mit zwei Griffen, eine Rampe, die Vorgabe gestrichelt bis zum ersten Punkt
        z.from(ControlLane::Sustain) = {{0.0, 1.0}, {7.0, 1.0}, {7.0, 0.0}, {8.0, 0.0}, {8.0, 0.5}, {12.0, 0.5}, {14.0, 0.0}};
        z.from(ControlLane::Expression) = {{0.0, 0.3}, {8.0, 1.0}, {12.0, 0.6}};
        z.from(ControlLane::Vibrato) = {{4.0, 0.0}, {10.0, 40.0}};
        z.from(ControlLane::Pitch) = {{8.0, 0.0}, {10.0, -2.0}, {12.0, 7.0}};  // 7 jenseits von ±5: gekappt gezeichnet
        bild.sanitize();
        InstrumentEditor gezeigt;
        REQUIRE(gezeigt.showState(bild, QStringLiteral("Mel")));
        gezeigt.laneCheckBoxes()[1]->setChecked(true);  // Sostenuto leer: die Vorgabe „0 % (default)" unten
        gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
        gezeigt.resize(1280, 760);
        gezeigt.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        QCoreApplication::processEvents();
        gezeigt.grid()->showPitch(52);
        QCoreApplication::processEvents();
        CHECK(gezeigt.grab().save(ziel));
    }
}
