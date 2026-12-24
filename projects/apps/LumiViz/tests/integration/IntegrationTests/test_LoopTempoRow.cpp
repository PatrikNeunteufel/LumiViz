/**
 ****************************************************************************************
 * @file   test_LoopTempoZeile.cpp
 * @brief  Loop, SPT-5: die Tempo-Zeile im Loop-Panel
 *         (docs/audio/Loop_Konzept.md §4q; Entscheide Patrik SK-T1 a, SV2 a, TP1-1 a, TP1-3 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster. Zuerst die Logik ohne Widget (`loop/TempoZeile`):
 * der Wertebereich nach TP1-3 a, Punkte, Spruenge und q. Dann die Zeile in der Taktachse,
 * bedient wie im Programm ueber Maus, Menue und Doppelklick (Menue und Dialog beantwortet
 * der Test ueber `setzeMenueBeobachterFuerTests` / `setzeDialogBeobachterFuerTests`).
 * `LUMIVIZ_TEMPO_ZEILE_BILD=<datei.png>` legt ein Bild der Achse mit einer Spur ab
 * (*rit.* mit q = 3, Sprung als Fermate, *a tempo*).
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/widgets/OperationHelp.hpp"
#include "loop/Loop.hpp"
#include "loop/BarRuler.hpp"
#include "loop/Tempo.hpp"
#include "loop/TempoRow.hpp"

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>

#include <cmath>
#include <functional>
#include <vector>

using namespace lumi::loop;

namespace
{

void mouse(QWidget& target, QEvent::Type art, QPoint place, Qt::MouseButton key, Qt::MouseButtons keys,
          Qt::KeyboardModifiers add = Qt::NoModifier)
{
    QMouseEvent event(art, QPointF(place), QPointF(target.mapToGlobal(place)), key, keys, add);
    QCoreApplication::sendEvent(&target, &event);
}

void drag(QWidget& target, QPoint from, QPoint to, Qt::KeyboardModifiers add = Qt::NoModifier)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseMove, (from + to) / 2, Qt::NoButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton, add);
}

void click(QWidget& target, QPoint place, Qt::KeyboardModifiers add = Qt::NoModifier)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton, add);
}

/// Ein Rechtsklick; das Menue beantwortet `waehle` (nullptr = nichts).
void rightClick(QWidget& target, QPoint place, const std::function<QAction*(QMenu&)>& select)
{
    lumi::ui::setMenuObserverForTests(select);
    QContextMenuEvent event(QContextMenuEvent::Mouse, place, target.mapToGlobal(place));
    QCoreApplication::sendEvent(&target, &event);
    lumi::ui::setMenuObserverForTests({});
}

QAction* actionWithText(QMenu& menu, const QString& start)
{
    for (QAction* a : menu.actions())
    {
        if (a->text().startsWith(start)) return a;
        if (a->menu() != nullptr)
            if (QAction* inner = actionWithText(*a->menu(), start)) return inner;
    }
    return nullptr;
}

/// Acht Takte Muster A in einem Kanal, 120 BPM, vier Schritte je Schlag (16 je Takt).
Loop probe()
{
    Loop loop;
    loop.bpm = 120.0;
    loop.stepsPerBeat = 4;
    Pattern a;
    a.name = QStringLiteral("A");
    a.bars = 4;
    loop.pattern = {a};
    loop.channels = {{QStringLiteral("Piano"), true, {{QStringLiteral("A"), 0, 2}}}};
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_CASE("SPT-5 Tempo row: the value range follows the loop (TP1-3 a)")
{
    // ohne Punkte ±20 um das Feld
    CHECK(tempoRange(72.0, {}) == TempoRange{52.0, 92.0});
    CHECK(tempoRange(176.0, {}) == TempoRange{156.0, 196.0});
    // die Nocturne: 132 und ein rit. auf 66 — 15 % der Spanne als Rand
    const TempoRange nocturne = tempoRange(132.0, {TempoPoint{64.0, 132.0, 3}, TempoPoint{128.0, 66.0, 3}});
    CHECK(nocturne.bottom == doctest::Approx(66.0 - 9.9));
    CHECK(nocturne.top == doctest::Approx(132.0 + 20.0));  // ±20 um das Feld ist mehr als 9,9
    // ein Punkt weit darueber: der Rand nach der Spanne
    const TempoRange farEnd = tempoRange(100.0, {TempoPoint{0.0, 300.0, 3}});
    CHECK(farEnd.bottom == doctest::Approx(70.0));
    CHECK(farEnd.top == doctest::Approx(330.0));
    // an den Grenzen des Felds BPM
    CHECK(tempoRange(30.0, {}).bottom == kBpmMin);
    CHECK(tempoRange(390.0, {}).top == kBpmMax);
}

TEST_CASE("SPT-5 Tempo row: points; jumps and q (SV2 a; TP1-1 a)")
{
    std::vector<TempoPoint> lane{TempoPoint{0.0, 120.0, 2}, TempoPoint{32.0, 60.0, 2}};
    const TempoMap previous(120.0, 4, lane);
    CHECK(beginsTempoRamp(lane, 0));
    CHECK_FALSE(beginsTempoRamp(lane, 1));

    // ein Punkt mitten in die Rampe mit dem Tempo dort: q bleibt, die Kurve auch
    CHECK(placeTempoPoint(lane, TempoPoint{12.0, previous.bpmAt(12.0), kDefaultTempoQ}) == 1);
    REQUIRE(lane.size() == 3);
    CHECK(lane[1].q == 2);
    const TempoMap after(120.0, 4, lane);
    for (const double s : {4.0, 12.0, 20.0, 31.0, 40.0})
        CHECK(after.msAt(s) == doctest::Approx(previous.msAt(s)).epsilon(1e-10));

    // an einer Stelle mit Punkt nimmt er das Tempo
    CHECK(placeTempoPoint(lane, TempoPoint{32.0, 66.0, 1}) == 2);
    CHECK(lane.size() == 3);
    CHECK(lane[2].bpm == 66.0);
    CHECK(lane[2].q == 2);
    // hinter dem letzten Punkt die Vorgabe
    CHECK(placeTempoPoint(lane, TempoPoint{48.0, 66.0, kDefaultTempoQ}) == 3);
    CHECK(lane[3].q == kDefaultTempoQ);
    CHECK(placeTempoPoint(lane, TempoPoint{-1.0, 66.0, 3}) == -1);

    // ein Sprung: zwei Punkte an einer Stelle; ein zweites Mal nicht
    CHECK(placeTempoJump(lane, 2) == 3);
    CHECK(lane[3].position == 32.0);
    CHECK(inTempoJump(lane, 2));
    CHECK(inTempoJump(lane, 3));
    CHECK_FALSE(inTempoJump(lane, 1));
    CHECK(placeTempoJump(lane, 3) == -1);
    // an einem Sprung nimmt der zweite das Tempo
    CHECK(placeTempoPoint(lane, TempoPoint{32.0, 100.0, 3}) == 3);
    CHECK(lane[2].bpm == 66.0);
    CHECK(lane[3].bpm == 100.0);
}

TEST_CASE("SPT-5 Tempo row in the bar ruler: placement; click; drag; jump; menu; double-click")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    BarRuler tempoMap;  // nicht gezeigt: kein Fenster
    tempoMap.resize(900, 300);
    tempoMap.setLoop(probe(), true);
    int changes = 0;
    QString mostRecent;
    QObject::connect(&tempoMap, &BarRuler::edited, &tempoMap, [&](const Loop& fresh, const QString& was) {
        ++changes;
        mostRecent = was;
        tempoMap.showEdited(fresh);  // wie das Panel
    });
    QString hint;
    QObject::connect(&tempoMap, &BarRuler::hint, &tempoMap, [&](const QString& text) { hint = text; });
    const auto tempo = [&] { return tempoMap.loop().tempo; };

    // die Zeile direkt unter dem Lineal, ueber allen Kanaelen, zwei Kanalzeilen hoch
    const QRect row = tempoMap.tempoRectangle();
    CHECK(row.top() == BarRuler::kRulerHeight);
    CHECK(row.left() == tempoMap.headerWidth());
    CHECK(row.height() == 2 * BarRuler::kRowHeight);
    CHECK(tempoMap.channelAt(row.center().y()) == -1);
    CHECK(tempoMap.currentTempoRange() == TempoRange{100.0, 140.0});
    CHECK(tempoMap.tempoAtY(tempoMap.yOfTempo(110.0)) == 110.0);
    CHECK(tempoMap.tempoAtY(row.top()) == 140.0);
    CHECK(tempoMap.tempoAtY(row.bottom()) == 100.0);
    CHECK(tempoMap.tempoPositionAt(tempoMap.xOfTempoPosition(32.0), false) == 32.0);

    // ueber der Zeile ein Hinweis; ein Klick setzt einen Punkt mit dem Tempo der Linie
    const QPoint at32(tempoMap.xOfTempoPosition(32.0), row.bottom() - 6);
    mouse(tempoMap, QEvent::MouseMove, at32, Qt::NoButton, Qt::NoButton);
    CHECK(hint.startsWith(QStringLiteral("Click: add a tempo point")));
    click(tempoMap, at32);
    CHECK(changes == 1);
    CHECK(mostRecent == QStringLiteral("Add tempo point"));
    REQUIRE(tempo().size() == 1);
    CHECK(tempo()[0] == TempoPoint{32.0, 120.0, kDefaultTempoQ});

    // den Punkt ziehen: Stelle und Tempo, ein Undo-Schritt
    drag(tempoMap, QPoint(tempoMap.xOfTempoPosition(32.0), tempoMap.yOfTempo(120.0)),
          QPoint(tempoMap.xOfTempoPosition(48.0), tempoMap.yOfTempo(110.0)));
    CHECK(changes == 2);
    CHECK(mostRecent == QStringLiteral("Move tempo point"));
    REQUIRE(tempo().size() == 1);
    CHECK(tempo()[0].position == 48.0);
    CHECK(tempo()[0].bpm == 110.0);

    // mit Alt frei zwischen den Schritten (rund 2,9 Pixel je Schritt)
    drag(tempoMap, QPoint(tempoMap.xOfTempoPosition(48.0), tempoMap.yOfTempo(110.0)),
          QPoint(tempoMap.xOfTempoPosition(48.0) + 2, tempoMap.yOfTempo(110.0) - 2), Qt::AltModifier);
    CHECK(tempo()[0].position > 48.0);
    CHECK(tempo()[0].position < 49.0);
    CHECK(tempo()[0].position != std::round(tempo()[0].position));

    // Esc bricht einen Zug ab: kein neuer Punkt, keine Meldung
    mouse(tempoMap, QEvent::MouseButtonPress, QPoint(tempoMap.xOfTempoPosition(96.0), row.center().y()), Qt::LeftButton,
         Qt::LeftButton);
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(&tempoMap, &esc);
    mouse(tempoMap, QEvent::MouseButtonRelease, QPoint(tempoMap.xOfTempoPosition(96.0), row.center().y()), Qt::LeftButton,
         Qt::NoButton);
    CHECK(changes == 3);
    CHECK(tempo().size() == 1);

    // ein Punkt vorn und hinten: eine Rampe 120 -> 110 und zurueck auf das Feld
    tempoMap.setLoop(probe(), true);
    changes = 0;
    CHECK(tempoMap.setTempoPoint(TempoPoint{32.0, 120.0, 3}));
    CHECK(tempoMap.setTempoPoint(TempoPoint{64.0, 90.0, 3}));
    REQUIRE(tempo().size() == 2);
    CHECK(changes == 2);
    CHECK(tempoMap.currentTempoRange().bottom < 90.0);

    // Shift+Klick auf den hinteren Punkt und nach oben ziehen: ein Sprung (Fermate zurueck, TP1-2 a)
    const QPoint back(tempoMap.xOfTempoPosition(64.0), tempoMap.yOfTempo(90.0));
    mouse(tempoMap, QEvent::MouseMove, back, Qt::NoButton, Qt::NoButton);
    CHECK(hint.contains(QStringLiteral("Shift+click")));
    drag(tempoMap, back, QPoint(back.x() + 40, tempoMap.yOfTempo(120.0)), Qt::ShiftModifier);
    CHECK(mostRecent == QStringLiteral("Add tempo jump"));
    REQUIRE(tempo().size() == 3);
    CHECK(tempo()[1].position == 64.0);
    CHECK(tempo()[2].position == 64.0);  // ein Griff des Sprungs nur senkrecht
    CHECK(tempo()[1].bpm == 90.0);
    CHECK(tempo()[2].bpm == 120.0);

    // den Strich des Sprungs waagrecht ziehen: beide Punkte
    const int center = (tempoMap.yOfTempo(90.0) + tempoMap.yOfTempo(120.0)) / 2;
    REQUIRE(tempoMap.tempoLineAt(QPoint(back.x(), center)) == 1);
    drag(tempoMap, QPoint(back.x(), center), QPoint(tempoMap.xOfTempoPosition(80.0), center));
    CHECK(mostRecent == QStringLiteral("Move tempo jump"));
    CHECK(tempo()[1].position == 80.0);
    CHECK(tempo()[2].position == 80.0);
    CHECK(tempo()[1].bpm == 90.0);

    // Doppelklick: das Feld fuer das Tempo
    lumi::ui::setDialogObserverForTests([](QDialog& dialog) {
        auto* field = qobject_cast<QInputDialog*>(&dialog);
        REQUIRE(field != nullptr);
        CHECK(field->objectName() == QStringLiteral("loopTempoValueDialog"));
        CHECK(field->doubleValue() == 120.0);
        field->setDoubleValue(84.5);
        return static_cast<int>(QDialog::Accepted);
    });
    const QPoint front(tempoMap.xOfTempoPosition(32.0), tempoMap.yOfTempo(120.0));
    QMouseEvent doubled(QEvent::MouseButtonDblClick, QPointF(front), QPointF(tempoMap.mapToGlobal(front)), Qt::LeftButton,
                       Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&tempoMap, &doubled);
    lumi::ui::setDialogObserverForTests({});
    CHECK(mostRecent == QStringLiteral("Change tempo point"));
    CHECK(tempo()[0].bpm == 84.5);

    // im Menue am Punkt, an dem eine Rampe beginnt: ihre Form (TP1-1 a)
    const QPoint newFront(tempoMap.xOfTempoPosition(32.0), tempoMap.yOfTempo(84.5));
    bool formAn = false;
    rightClick(tempoMap, newFront, [&](QMenu& menu) -> QAction* {
        auto* form = menu.findChild<QMenu*>(QStringLiteral("loopTempoShapeMenu"));
        formAn = form != nullptr && form->isEnabled();
        return actionWithText(menu, QStringLiteral("2 —"));
    });
    CHECK(formAn);
    CHECK(mostRecent == QStringLiteral("Change ramp shape"));
    CHECK(tempo()[0].q == 2);
    // am zweiten Punkt des Sprungs beginnt keine Rampe: die Form ist gesperrt
    bool shapeAtEnd = true;
    rightClick(tempoMap, QPoint(tempoMap.xOfTempoPosition(80.0), tempoMap.yOfTempo(120.0)), [&](QMenu& menu) -> QAction* {
        auto* form = menu.findChild<QMenu*>(QStringLiteral("loopTempoShapeMenu"));
        shapeAtEnd = form != nullptr && form->isEnabled();
        return nullptr;
    });
    CHECK_FALSE(shapeAtEnd);

    // die Zeile zeichnet die Spur: anders als ohne
    const QImage with = tempoMap.grab().toImage();
    if (const QString file = qEnvironmentVariable("LUMIVIZ_TEMPO_ZEILE_BILD"); !file.isEmpty())
    {
        // rit. 120 -> 66 ueber vier Takte (q = 3), Fermate als Sprung auf 40 und zurueck, a tempo
        Loop image = probe();
        image.tempo = {TempoPoint{32.0, 120.0, 3}, TempoPoint{96.0, 66.0, 3},  TempoPoint{104.0, 66.0, 3},
                      TempoPoint{104.0, 40.0, 3}, TempoPoint{112.0, 40.0, 3}, TempoPoint{112.0, 120.0, 3}};
        image.sanitize();
        BarRuler showState;
        showState.resize(1100, 260);
        showState.setLoop(image, true);
        CHECK(showState.grab().save(file));
    }

    // Delete point im Menue, dann Clear tempo
    const int beforeDelete = changes;
    rightClick(tempoMap, QPoint(tempoMap.xOfTempoPosition(32.0), tempoMap.yOfTempo(84.5)),
                [&](QMenu& menu) { return actionWithText(menu, QStringLiteral("Delete point")); });
    CHECK(changes == beforeDelete + 1);
    CHECK(tempo().size() == 2);
    rightClick(tempoMap, QPoint(tempoMap.xOfTempoPosition(8.0), row.top() + 6),
                [&](QMenu& menu) { return actionWithText(menu, QStringLiteral("Clear tempo")); });
    CHECK(mostRecent == QStringLiteral("Clear tempo"));
    CHECK(tempo().empty());
    CHECK(tempoMap.grab().toImage() != with);
}
