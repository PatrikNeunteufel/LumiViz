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

void maus(QWidget& ziel, QEvent::Type art, QPoint ort, Qt::MouseButton taste, Qt::MouseButtons tasten,
          Qt::KeyboardModifiers dazu = Qt::NoModifier)
{
    QMouseEvent ereignis(art, QPointF(ort), QPointF(ziel.mapToGlobal(ort)), taste, tasten, dazu);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

void ziehe(QWidget& ziel, QPoint von, QPoint nach, Qt::KeyboardModifiers dazu = Qt::NoModifier)
{
    maus(ziel, QEvent::MouseButtonPress, von, Qt::LeftButton, Qt::LeftButton, dazu);
    maus(ziel, QEvent::MouseMove, (von + nach) / 2, Qt::NoButton, Qt::LeftButton, dazu);
    maus(ziel, QEvent::MouseMove, nach, Qt::NoButton, Qt::LeftButton, dazu);
    maus(ziel, QEvent::MouseButtonRelease, nach, Qt::LeftButton, Qt::NoButton, dazu);
}

void klick(QWidget& ziel, QPoint ort, Qt::KeyboardModifiers dazu = Qt::NoModifier)
{
    maus(ziel, QEvent::MouseButtonPress, ort, Qt::LeftButton, Qt::LeftButton, dazu);
    maus(ziel, QEvent::MouseButtonRelease, ort, Qt::LeftButton, Qt::NoButton, dazu);
}

/// Ein Rechtsklick; das Menue beantwortet `waehle` (nullptr = nichts).
void rechtsklick(QWidget& ziel, QPoint ort, const std::function<QAction*(QMenu&)>& waehle)
{
    lumi::ui::setzeMenueBeobachterFuerTests(waehle);
    QContextMenuEvent ereignis(QContextMenuEvent::Mouse, ort, ziel.mapToGlobal(ort));
    QCoreApplication::sendEvent(&ziel, &ereignis);
    lumi::ui::setzeMenueBeobachterFuerTests({});
}

QAction* aktionMitText(QMenu& menue, const QString& anfang)
{
    for (QAction* a : menue.actions())
    {
        if (a->text().startsWith(anfang)) return a;
        if (a->menu() != nullptr)
            if (QAction* innen = aktionMitText(*a->menu(), anfang)) return innen;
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

TEST_CASE("SPT-5 Tempo-Zeile: der Wertebereich folgt dem Loop (TP1-3 a)")
{
    // ohne Punkte ±20 um das Feld
    CHECK(tempoRange(72.0, {}) == TempoRange{52.0, 92.0});
    CHECK(tempoRange(176.0, {}) == TempoRange{156.0, 196.0});
    // die Nocturne: 132 und ein rit. auf 66 — 15 % der Spanne als Rand
    const TempoRange nocturne = tempoRange(132.0, {TempoPoint{64.0, 132.0, 3}, TempoPoint{128.0, 66.0, 3}});
    CHECK(nocturne.bottom == doctest::Approx(66.0 - 9.9));
    CHECK(nocturne.top == doctest::Approx(132.0 + 20.0));  // ±20 um das Feld ist mehr als 9,9
    // ein Punkt weit darueber: der Rand nach der Spanne
    const TempoRange weit = tempoRange(100.0, {TempoPoint{0.0, 300.0, 3}});
    CHECK(weit.bottom == doctest::Approx(70.0));
    CHECK(weit.top == doctest::Approx(330.0));
    // an den Grenzen des Felds BPM
    CHECK(tempoRange(30.0, {}).bottom == kBpmMin);
    CHECK(tempoRange(390.0, {}).top == kBpmMax);
}

TEST_CASE("SPT-5 Tempo-Zeile: Punkte, Spruenge und q (SV2 a, TP1-1 a)")
{
    std::vector<TempoPoint> spur{TempoPoint{0.0, 120.0, 2}, TempoPoint{32.0, 60.0, 2}};
    const TempoMap vorher(120.0, 4, spur);
    CHECK(beginsTempoRamp(spur, 0));
    CHECK_FALSE(beginsTempoRamp(spur, 1));

    // ein Punkt mitten in die Rampe mit dem Tempo dort: q bleibt, die Kurve auch
    CHECK(placeTempoPoint(spur, TempoPoint{12.0, vorher.bpmAt(12.0), kDefaultTempoQ}) == 1);
    REQUIRE(spur.size() == 3);
    CHECK(spur[1].q == 2);
    const TempoMap nachher(120.0, 4, spur);
    for (const double s : {4.0, 12.0, 20.0, 31.0, 40.0})
        CHECK(nachher.msAt(s) == doctest::Approx(vorher.msAt(s)).epsilon(1e-10));

    // an einer Stelle mit Punkt nimmt er das Tempo
    CHECK(placeTempoPoint(spur, TempoPoint{32.0, 66.0, 1}) == 2);
    CHECK(spur.size() == 3);
    CHECK(spur[2].bpm == 66.0);
    CHECK(spur[2].q == 2);
    // hinter dem letzten Punkt die Vorgabe
    CHECK(placeTempoPoint(spur, TempoPoint{48.0, 66.0, kDefaultTempoQ}) == 3);
    CHECK(spur[3].q == kDefaultTempoQ);
    CHECK(placeTempoPoint(spur, TempoPoint{-1.0, 66.0, 3}) == -1);

    // ein Sprung: zwei Punkte an einer Stelle; ein zweites Mal nicht
    CHECK(placeTempoJump(spur, 2) == 3);
    CHECK(spur[3].position == 32.0);
    CHECK(inTempoJump(spur, 2));
    CHECK(inTempoJump(spur, 3));
    CHECK_FALSE(inTempoJump(spur, 1));
    CHECK(placeTempoJump(spur, 3) == -1);
    // an einem Sprung nimmt der zweite das Tempo
    CHECK(placeTempoPoint(spur, TempoPoint{32.0, 100.0, 3}) == 3);
    CHECK(spur[2].bpm == 66.0);
    CHECK(spur[3].bpm == 100.0);
}

TEST_CASE("SPT-5 Tempo-Zeile in der Taktachse: Lage, Klick, Ziehen, Sprung, Menue, Doppelklick")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    BarRuler achse;  // nicht gezeigt: kein Fenster
    achse.resize(900, 300);
    achse.setLoop(probe(), true);
    int aenderungen = 0;
    QString zuletzt;
    QObject::connect(&achse, &BarRuler::edited, &achse, [&](const Loop& neu, const QString& was) {
        ++aenderungen;
        zuletzt = was;
        achse.showEdited(neu);  // wie das Panel
    });
    QString hinweis;
    QObject::connect(&achse, &BarRuler::hint, &achse, [&](const QString& text) { hinweis = text; });
    const auto tempo = [&] { return achse.loop().tempo; };

    // die Zeile direkt unter dem Lineal, ueber allen Kanaelen, zwei Kanalzeilen hoch
    const QRect zeile = achse.tempoRectangle();
    CHECK(zeile.top() == BarRuler::kLinealHoehe);
    CHECK(zeile.left() == achse.headerWidth());
    CHECK(zeile.height() == 2 * BarRuler::kZeilenHoehe);
    CHECK(achse.channelAt(zeile.center().y()) == -1);
    CHECK(achse.currentTempoRange() == TempoRange{100.0, 140.0});
    CHECK(achse.tempoAtY(achse.yOfTempo(110.0)) == 110.0);
    CHECK(achse.tempoAtY(zeile.top()) == 140.0);
    CHECK(achse.tempoAtY(zeile.bottom()) == 100.0);
    CHECK(achse.tempoPositionAt(achse.xOfTempoPosition(32.0), false) == 32.0);

    // ueber der Zeile ein Hinweis; ein Klick setzt einen Punkt mit dem Tempo der Linie
    const QPoint bei32(achse.xOfTempoPosition(32.0), zeile.bottom() - 6);
    maus(achse, QEvent::MouseMove, bei32, Qt::NoButton, Qt::NoButton);
    CHECK(hinweis.startsWith(QStringLiteral("Click: add a tempo point")));
    klick(achse, bei32);
    CHECK(aenderungen == 1);
    CHECK(zuletzt == QStringLiteral("Add tempo point"));
    REQUIRE(tempo().size() == 1);
    CHECK(tempo()[0] == TempoPoint{32.0, 120.0, kDefaultTempoQ});

    // den Punkt ziehen: Stelle und Tempo, ein Undo-Schritt
    ziehe(achse, QPoint(achse.xOfTempoPosition(32.0), achse.yOfTempo(120.0)),
          QPoint(achse.xOfTempoPosition(48.0), achse.yOfTempo(110.0)));
    CHECK(aenderungen == 2);
    CHECK(zuletzt == QStringLiteral("Move tempo point"));
    REQUIRE(tempo().size() == 1);
    CHECK(tempo()[0].position == 48.0);
    CHECK(tempo()[0].bpm == 110.0);

    // mit Alt frei zwischen den Schritten (rund 2,9 Pixel je Schritt)
    ziehe(achse, QPoint(achse.xOfTempoPosition(48.0), achse.yOfTempo(110.0)),
          QPoint(achse.xOfTempoPosition(48.0) + 2, achse.yOfTempo(110.0) - 2), Qt::AltModifier);
    CHECK(tempo()[0].position > 48.0);
    CHECK(tempo()[0].position < 49.0);
    CHECK(tempo()[0].position != std::round(tempo()[0].position));

    // Esc bricht einen Zug ab: kein neuer Punkt, keine Meldung
    maus(achse, QEvent::MouseButtonPress, QPoint(achse.xOfTempoPosition(96.0), zeile.center().y()), Qt::LeftButton,
         Qt::LeftButton);
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(&achse, &esc);
    maus(achse, QEvent::MouseButtonRelease, QPoint(achse.xOfTempoPosition(96.0), zeile.center().y()), Qt::LeftButton,
         Qt::NoButton);
    CHECK(aenderungen == 3);
    CHECK(tempo().size() == 1);

    // ein Punkt vorn und hinten: eine Rampe 120 -> 110 und zurueck auf das Feld
    achse.setLoop(probe(), true);
    aenderungen = 0;
    CHECK(achse.setTempoPoint(TempoPoint{32.0, 120.0, 3}));
    CHECK(achse.setTempoPoint(TempoPoint{64.0, 90.0, 3}));
    REQUIRE(tempo().size() == 2);
    CHECK(aenderungen == 2);
    CHECK(achse.currentTempoRange().bottom < 90.0);

    // Shift+Klick auf den hinteren Punkt und nach oben ziehen: ein Sprung (Fermate zurueck, TP1-2 a)
    const QPoint hinten(achse.xOfTempoPosition(64.0), achse.yOfTempo(90.0));
    maus(achse, QEvent::MouseMove, hinten, Qt::NoButton, Qt::NoButton);
    CHECK(hinweis.contains(QStringLiteral("Shift+click")));
    ziehe(achse, hinten, QPoint(hinten.x() + 40, achse.yOfTempo(120.0)), Qt::ShiftModifier);
    CHECK(zuletzt == QStringLiteral("Add tempo jump"));
    REQUIRE(tempo().size() == 3);
    CHECK(tempo()[1].position == 64.0);
    CHECK(tempo()[2].position == 64.0);  // ein Griff des Sprungs nur senkrecht
    CHECK(tempo()[1].bpm == 90.0);
    CHECK(tempo()[2].bpm == 120.0);

    // den Strich des Sprungs waagrecht ziehen: beide Punkte
    const int mitte = (achse.yOfTempo(90.0) + achse.yOfTempo(120.0)) / 2;
    REQUIRE(achse.tempoLineAt(QPoint(hinten.x(), mitte)) == 1);
    ziehe(achse, QPoint(hinten.x(), mitte), QPoint(achse.xOfTempoPosition(80.0), mitte));
    CHECK(zuletzt == QStringLiteral("Move tempo jump"));
    CHECK(tempo()[1].position == 80.0);
    CHECK(tempo()[2].position == 80.0);
    CHECK(tempo()[1].bpm == 90.0);

    // Doppelklick: das Feld fuer das Tempo
    lumi::ui::setzeDialogBeobachterFuerTests([](QDialog& dialog) {
        auto* feld = qobject_cast<QInputDialog*>(&dialog);
        REQUIRE(feld != nullptr);
        CHECK(feld->objectName() == QStringLiteral("loopTempoValueDialog"));
        CHECK(feld->doubleValue() == 120.0);
        feld->setDoubleValue(84.5);
        return static_cast<int>(QDialog::Accepted);
    });
    const QPoint vorn(achse.xOfTempoPosition(32.0), achse.yOfTempo(120.0));
    QMouseEvent doppel(QEvent::MouseButtonDblClick, QPointF(vorn), QPointF(achse.mapToGlobal(vorn)), Qt::LeftButton,
                       Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&achse, &doppel);
    lumi::ui::setzeDialogBeobachterFuerTests({});
    CHECK(zuletzt == QStringLiteral("Change tempo point"));
    CHECK(tempo()[0].bpm == 84.5);

    // im Menue am Punkt, an dem eine Rampe beginnt: ihre Form (TP1-1 a)
    const QPoint vornNeu(achse.xOfTempoPosition(32.0), achse.yOfTempo(84.5));
    bool formAn = false;
    rechtsklick(achse, vornNeu, [&](QMenu& menue) -> QAction* {
        auto* form = menue.findChild<QMenu*>(QStringLiteral("loopTempoShapeMenu"));
        formAn = form != nullptr && form->isEnabled();
        return aktionMitText(menue, QStringLiteral("2 —"));
    });
    CHECK(formAn);
    CHECK(zuletzt == QStringLiteral("Change ramp shape"));
    CHECK(tempo()[0].q == 2);
    // am zweiten Punkt des Sprungs beginnt keine Rampe: die Form ist gesperrt
    bool formAmEnde = true;
    rechtsklick(achse, QPoint(achse.xOfTempoPosition(80.0), achse.yOfTempo(120.0)), [&](QMenu& menue) -> QAction* {
        auto* form = menue.findChild<QMenu*>(QStringLiteral("loopTempoShapeMenu"));
        formAmEnde = form != nullptr && form->isEnabled();
        return nullptr;
    });
    CHECK_FALSE(formAmEnde);

    // die Zeile zeichnet die Spur: anders als ohne
    const QImage mit = achse.grab().toImage();
    if (const QString datei = qEnvironmentVariable("LUMIVIZ_TEMPO_ZEILE_BILD"); !datei.isEmpty())
    {
        // rit. 120 -> 66 ueber vier Takte (q = 3), Fermate als Sprung auf 40 und zurueck, a tempo
        Loop bild = probe();
        bild.tempo = {TempoPoint{32.0, 120.0, 3}, TempoPoint{96.0, 66.0, 3},  TempoPoint{104.0, 66.0, 3},
                      TempoPoint{104.0, 40.0, 3}, TempoPoint{112.0, 40.0, 3}, TempoPoint{112.0, 120.0, 3}};
        bild.sanitize();
        BarRuler zeige;
        zeige.resize(1100, 260);
        zeige.setLoop(bild, true);
        CHECK(zeige.grab().save(datei));
    }

    // Delete point im Menue, dann Clear tempo
    const int vorLoeschen = aenderungen;
    rechtsklick(achse, QPoint(achse.xOfTempoPosition(32.0), achse.yOfTempo(84.5)),
                [&](QMenu& menue) { return aktionMitText(menue, QStringLiteral("Delete point")); });
    CHECK(aenderungen == vorLoeschen + 1);
    CHECK(tempo().size() == 2);
    rechtsklick(achse, QPoint(achse.xOfTempoPosition(8.0), zeile.top() + 6),
                [&](QMenu& menue) { return aktionMitText(menue, QStringLiteral("Clear tempo")); });
    CHECK(zuletzt == QStringLiteral("Clear tempo"));
    CHECK(tempo().empty());
    CHECK(achse.grab().toImage() != mit);
}
