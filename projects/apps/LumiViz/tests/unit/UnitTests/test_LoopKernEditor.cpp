/**
 ****************************************************************************************
 * @file   test_LoopKernEditor.cpp
 * @brief  Loop, Stufe 31g: eine Kern-Schicht im Creator bearbeiten — Regler, Liste,
 *         Haken, Zahlenfeld, Kurveneditor, Koerper, Retune, Play at
 *         (docs/audio/Instrumente_IC_Konzept.md §6a, Spielweisen_Konzept.md UF12 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Durch den Creator, wie im Programm; ohne Ton und ohne gezeigtes Fenster.
 * `LUMIVIZ_KERN_EDITOR_BILD=<datei.png>` legt zwei Bilder ab: den Fluegel mit einer
 * geaenderten Kurve und (mit `_retune`) die Marimba mit veralteten gestimmten Werten.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Anschlag.hpp"
#include "InstrumentModels/Kerne.hpp"
#include "UI/widgets/Bedienhilfe.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/KernAnsicht.hpp"
#include "loop/KernKurvenEditor.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTableWidget>
#include <QTemporaryDir>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <thread>
#include <variant>

using namespace lumi::loop;
namespace kern = lumi::kern;

namespace
{

void maus(QWidget& ziel, QEvent::Type art, QPointF ort, Qt::MouseButton taste, Qt::MouseButtons tasten,
          Qt::KeyboardModifiers dazu = Qt::NoModifier)
{
    QMouseEvent ereignis(art, ort, ziel.mapToGlobal(ort), taste, tasten, dazu);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

void ziehe(QWidget& ziel, QPointF von, QPointF nach, Qt::KeyboardModifiers dazu = Qt::NoModifier)
{
    maus(ziel, QEvent::MouseButtonPress, von, Qt::LeftButton, Qt::LeftButton, dazu);
    maus(ziel, QEvent::MouseMove, nach, Qt::NoButton, Qt::LeftButton, dazu);
    maus(ziel, QEvent::MouseButtonRelease, nach, Qt::LeftButton, Qt::NoButton, dazu);
}

/// Rechtsklick; gewaehlt wird der Eintrag, der so beginnt.
void rechts(QWidget& ziel, QPointF ort, const QString& eintrag)
{
    bool gefunden = false;
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        for (QAction* a : menue.actions())
            if (a->text().startsWith(eintrag) && a->isEnabled())
            {
                gefunden = true;
                return a;
            }
        return nullptr;
    });
    QContextMenuEvent ereignis(QContextMenuEvent::Mouse, ort.toPoint(), ziel.mapToGlobal(ort.toPoint()));
    QCoreApplication::sendEvent(&ziel, &ereignis);
    lumi::ui::setzeMenueBeobachterFuerTests({});
    CAPTURE(eintrag.toStdString());
    CHECK(gefunden);
}

const kern::Werte& werte(const InstrumentCreator& c)
{
    return c.instrument().schichten.front().kernWerte;
}

QString marke(const KernAnsicht& ansicht, const char* name)
{
    const auto* m = ansicht.findChild<QLabel*>(QStringLiteral("creatorCoreEvidence_") + QLatin1String(name));
    return m != nullptr ? m->text() : QStringLiteral("(keine)");
}

struct EigenerOrdner
{
    QTemporaryDir tmp;
    EigenerOrdner() { setzeEigenenInstrumentOrdnerFuerTests(QDir(tmp.path()).filePath(QStringLiteral("instruments"))); }
    ~EigenerOrdner() { setzeEigenenInstrumentOrdnerFuerTests(QString()); }
};

}  // namespace

TEST_CASE("Loop Kern-Editor 31g: der Fluegel — Regler, Zahlenfeld, Kurveneditor mit der Maus, Reset, Koerper, Play at, Save as (LUMIVIZ_KERN_EDITOR_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const EigenerOrdner ordner;
    Instrument fluegel;
    REQUIRE_MESSAGE(holeInstrument(QStringLiteral("grand_piano"), fluegel), "grand_piano nicht gefunden — aus dem Projekt-Root starten");

    InstrumentCreator creator;
    creator.oeffne(fluegel);
    KernAnsicht* ansicht = creator.kernAnsicht();
    REQUIRE(ansicht != nullptr);
    CHECK_FALSE(creator.geaendert());

    // --- eine Zahl: der Regler, die Marke, zurueck auf den alten Wert mit dem alten Beleg
    QSlider* weich = ansicht->reglerVon(QStringLiteral("softFactor"));
    REQUIRE(weich != nullptr);
    const double weichVorher = werte(creator).zahl("softFactor");
    const QString belegVorher = marke(*ansicht, "softFactor");
    weich->setValue(weich->value() > 500 ? 200 : 800);
    CHECK(werte(creator).zahl("softFactor") != weichVorher);
    CHECK(marke(*ansicht, "softFactor") == QStringLiteral("Set by you"));
    CHECK(ansicht->reglerVon(QStringLiteral("softFactor")) == weich);  // nicht neu gebaut
    CHECK(creator.geaendert());

    // --- eine Taste: das Zahlenfeld
    auto* ab = ansicht->findChild<QSpinBox*>(QStringLiteral("creatorCoreNumber_undampedFrom"));
    REQUIRE(ab != nullptr);
    CHECK(ab->value() == 89);
    CHECK(ab->text() == QStringLiteral("F6 (89)"));
    ab->setValue(91);
    CHECK(werte(creator).ganzzahl("undampedFrom") == 91);
    creator.setzeZurueck();
    CHECK_FALSE(creator.geaendert());
    CHECK(ab->value() == 89);
    CHECK(marke(*ansicht, "softFactor") == belegVorher);

    // --- eine Kurve: ein Klick auf ihre Zeile oeffnet sie rechts
    CHECK_FALSE(ansicht->gewaehlteKurve().isEmpty());  // die erste steht schon da
    auto* bild = ansicht->findChild<KernKurvenBild*>(QStringLiteral("creatorCoreCurve_decay"));
    REQUIRE(bild != nullptr);
    maus(*bild, QEvent::MouseButtonPress, {5, 5}, Qt::LeftButton, Qt::LeftButton);
    CHECK(ansicht->gewaehlteKurve() == QStringLiteral("decay"));
    CHECK_FALSE(ansicht->kurvenFeld()->isHidden());
    KernKurvenEditor* editor = ansicht->kurvenEditor();
    editor->resize(600, 260);
    const kern::Kurve vorher = werte(creator).kurve("decay");
    REQUIRE(vorher.punkte.size() >= 3);
    CHECK(editor->kurve() == vorher);
    const kern::ParameterAngabe& angabe = *kern::findeAngabe(kern::kerne().typ("hammerString")->tafel, "decay");

    // ein Zug an einem Punkt mit Shift: nur der Wert; gemeldet beim Loslassen
    const kern::NotenWert punkt = vorher.punkte[1];
    const QPointF ort = editor->ortVon(punkt.note, punkt.wert);
    CHECK(editor->noteAn(ort.x()) == punkt.note);
    ziehe(*editor, ort, ort + QPointF(80, -30), Qt::ShiftModifier);
    const kern::Kurve gezogen = werte(creator).kurve("decay");
    REQUIRE(gezogen.punkte.size() == vorher.punkte.size());
    CHECK(gezogen.punkte[1].note == punkt.note);
    CHECK(gezogen.punkte[1].wert > punkt.wert);
    CHECK(gezogen.punkte[0] == vorher.punkte[0]);
    CHECK(gezogen.belegkraft == kern::Belegkraft::Offen);
    CHECK(marke(*ansicht, "decay") == QStringLiteral("Set by you"));
    auto* herkunft = creator.findChild<QLabel*>(QStringLiteral("creatorCoreCurveOrigin"));
    REQUIRE(herkunft != nullptr);
    CHECK(herkunft->text().contains(QStringLiteral("by hand")));

    // waagrecht haelt ein Punkt vor seinem Nachbarn an
    const kern::NotenWert hier = gezogen.punkte[1];
    ziehe(*editor, editor->ortVon(hier.note, hier.wert), {editor->width() - 1.0, 60.0});
    CHECK(werte(creator).kurve("decay").punkte[1].note == vorher.punkte[2].note - 1);
    CHECK(werte(creator).kurve("decay").punkte.size() == vorher.punkte.size());

    // Doppelklick: ein neuer Punkt; Rechtsklick: ihn entfernen, einer Taste einen eigenen Wert geben und nehmen
    auto* zurueck = creator.findChild<QPushButton*>(QStringLiteral("creatorCoreCurveReset"));
    REQUIRE(zurueck != nullptr);
    CHECK(zurueck->isEnabled());
    zurueck->click();
    CHECK(werte(creator).kurve("decay") == vorher);
    CHECK(werte(creator).kurve("decay").belegkraft == vorher.belegkraft);
    CHECK(werte(creator).kurve("decay").quellen == vorher.quellen);
    CHECK_FALSE(zurueck->isEnabled());
    CHECK_FALSE(creator.geaendert());
    int frei = 40;  // eine Taste ohne Punkt weit genug daneben
    const auto nah = [&](int note) {
        return std::any_of(vorher.punkte.begin(), vorher.punkte.end(), [note](const kern::NotenWert& p) { return std::abs(p.note - note) < 3; });
    };
    while (nah(frei)) ++frei;
    const QPointF neben = editor->ortVon(frei, kern::wertAn(vorher, frei, angabe.skala)) + QPointF(0, -25);
    maus(*editor, QEvent::MouseButtonDblClick, neben, Qt::LeftButton, Qt::LeftButton);
    REQUIRE(werte(creator).kurve("decay").punkte.size() == vorher.punkte.size() + 1);
    rechts(*editor, editor->ortVon(frei, kern::wertAn(werte(creator).kurve("decay"), frei, angabe.skala)), QStringLiteral("Remove point"));
    CHECK(werte(creator).kurve("decay") == vorher);
    rechts(*editor, neben, QStringLiteral("Give"));
    REQUIRE(werte(creator).kurve("decay").abweichungen.size() == vorher.abweichungen.size() + 1);
    CHECK(kern::wertAn(werte(creator).kurve("decay"), frei, angabe.skala) > kern::wertAn(vorher, frei, angabe.skala));
    CHECK(kern::wertAn(werte(creator).kurve("decay"), frei + 1, angabe.skala) == kern::wertAn(vorher, frei + 1, angabe.skala));

    // CK2 a: Ctrl+Klick legt eine zweite Kurve blass dahinter, noch einmal nimmt sie weg
    auto* steife = ansicht->findChild<KernKurvenBild*>(QStringLiteral("creatorCoreCurve_hammerStiffness"));
    REQUIRE(steife != nullptr);
    maus(*steife, QEvent::MouseButtonPress, {5, 5}, Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
    CHECK(ansicht->gewaehlteKurve() == QStringLiteral("decay"));
    CHECK(editor->vergleich() == werte(creator).kurve("hammerStiffness"));

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_KERN_EDITOR_BILD"); !ziel.isEmpty())
    {
        creator.resize(1500, 950);
        creator.setAttribute(Qt::WA_DontShowOnScreen);
        creator.show();
        QCoreApplication::processEvents();
        CHECK(creator.grab().save(ziel));
        creator.waehleStelle(InstrumentCreator::kStelleKoerper);
        QCoreApplication::processEvents();
        const QFileInfo info(ziel);
        CHECK(creator.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_body.") + info.suffix())));
        creator.waehleStelle(InstrumentCreator::kStelleSource);
    }

    maus(*ansicht->findChild<KernKurvenBild*>(QStringLiteral("creatorCoreCurve_hammerStiffness")), QEvent::MouseButtonPress, {5, 5},
         Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
    CHECK(editor->vergleich().punkte.empty());

    // --- Save as: der eigene Wert und sein Beleg stehen in der Datei; der Ton der Taste ist ein anderer
    REQUIRE(creator.speichereAlsEigenes(QStringLiteral("Mein Fluegel")));
    Instrument gelesen;
    REQUIRE(ladeInstrument(creator.datei(), gelesen));
    CHECK(gelesen.schichten == creator.instrument().schichten);
    CHECK(gelesen.schichten[0].kernWerte.kurve("decay").quellen == std::vector<std::string>{KernAnsicht::kVonHand});
    CHECK(rendereTon(gelesen, frei, 300.0, 48000).daten != rendereTon(fluegel, frei, 300.0, 48000).daten);
    CHECK(rendereTon(gelesen, frei + 1, 300.0, 48000).daten == rendereTon(fluegel, frei + 1, 300.0, 48000).daten);

    // --- Body: aus der Liste, „none“, die Hoerorte genannt; der Kurveneditor ist weg
    creator.waehleStelle(InstrumentCreator::kStelleKoerper);
    CHECK(ansicht->kurvenFeld()->isHidden());
    auto* koerper = ansicht->findChild<QComboBox*>(QStringLiteral("creatorCoreBody"));
    REQUIRE(koerper != nullptr);
    CHECK(koerper->currentData().toString() == QStringLiteral("lib:steinway_d"));
    auto* orte = ansicht->findChild<QLabel*>(QStringLiteral("creatorCoreBodyPlaces"));
    REQUIRE(orte != nullptr);
    CHECK(orte->text().contains(QStringLiteral("left")));
    const int glas = koerper->findData(QStringLiteral("lib:steinway_d_glass"));
    REQUIRE(glas >= 0);
    koerper->setCurrentIndex(glas);
    CHECK(creator.instrument().schichten.front().koerper == QStringLiteral("lib:steinway_d_glass"));
    koerper->setCurrentIndex(koerper->findData(QString()));
    CHECK(creator.instrument().schichten.front().koerper.isEmpty());
    CHECK(ansicht->zeilen().front().contains(QStringLiteral("none")));

    // --- Play at: die Stufe als Lautstaerke der gespielten Note
    auto* stufe = creator.findChild<QSlider*>(QStringLiteral("creatorPlayAt"));
    REQUIRE(stufe != nullptr);
    CHECK_FALSE(stufe->parentWidget()->isHidden());
    CHECK(creator.vorhoerNoten(60).noten.front().laut == 1.0);
    stufe->setValue(-12);
    CHECK(kern::anschlagStufe(creator.vorhoerNoten(60).noten.front().laut) == -12);
}

TEST_CASE("Loop Kern-Editor 31g: Retune an der Harfe — Cancel, anderes Instrument, Schliessen und Ende in unter 2 s, die Werte bleiben")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const EigenerOrdner ordner;
    Instrument harfe, marimba;
    REQUIRE(holeInstrument(QStringLiteral("concert_harp"), harfe));
    REQUIRE(holeInstrument(QStringLiteral("marimba"), marimba));
    auto creator = std::make_unique<InstrumentCreator>();
    // eine Kurve, aus der die Tafel gestimmt wird, ein wenig anders: ihr Entwurf dauerte rund eine Stunde
    const kern::Parametertafel& tafel = kern::kerne().typ("pluckedString")->tafel;
    const auto veralte = [&] {
        creator->oeffne(harfe);
        const kern::ParameterAngabe* gestimmt = kern::findeAngabe(tafel, "loopFilterTable");
        REQUIRE(gestimmt != nullptr);
        for (const kern::ParameterAngabe& a : tafel.werte)
        {
            const bool davon = !a.gestimmt && (gestimmt->abhaengigVon.empty() || std::find(gestimmt->abhaengigVon.begin(), gestimmt->abhaengigVon.end(), a.name) != gestimmt->abhaengigVon.end());
            const auto* k = std::get_if<kern::Kurve>(werte(*creator).finde(a.name));
            if (!davon || k == nullptr || k->punkte.size() < 2) continue;
            const kern::NotenWert p = k->punkte[1];
            creator->kernAnsicht()->waehleKurve(QString::fromStdString(a.name));
            if (creator->kernAnsicht()->kurvenEditor()->fuegePunktEin(p.note, 1.01 * p.wert) && creator->geaendert()) break;
        }
        REQUIRE_FALSE(kern::veralteteGestimmte(tafel, werte(*creator)).empty());
        REQUIRE(creator->stimmeNach());
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));  // mitten in den Entwurf
        REQUIRE(creator->stimmt());
    };
    const auto sekunden = [](const std::function<void()>& tu) {
        const auto t0 = std::chrono::steady_clock::now();
        tu();
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    };

    veralte();
    const kern::Werte vorher = werte(*creator);
    auto* knopf = creator->kernAnsicht()->findChild<QPushButton*>(QStringLiteral("creatorCoreRetune"));
    REQUIRE(knopf != nullptr);
    const double cancel = sekunden([&] {
        knopf->click();
        CHECK_FALSE(knopf->isEnabled());
        creator->warteAufStimmen();
    });
    CHECK(cancel < 2.0);
    CHECK(werte(*creator) == vorher);
    CHECK(creator->kernAnsicht()->stimmHinweis().startsWith(QStringLiteral("Retune cancelled")));
    CHECK(knopf->text() == QStringLiteral("Retune"));

    veralte();
    const double anderes = sekunden([&] { creator->oeffne(marimba); });
    CHECK(anderes < 2.0);
    CHECK_FALSE(creator->stimmt());

    veralte();
    creator->setzeZurueck();  // sonst fragt das Schliessen nach dem Speichern
    const double schliessen = sekunden([&] {
        QCloseEvent zu;
        QCoreApplication::sendEvent(creator.get(), &zu);
    });
    CHECK(schliessen < 2.0);
    CHECK_FALSE(creator->stimmt());

    // das Ende des Programms: der Creator stirbt mit seinem Panel (Bootstrap_Integration.md §6.8). Vorher ist seine Messung
    // des Pegels fertig — sie laesst sich nicht abbrechen und zaehlte sonst mit
    veralte();
    creator->warteAufAbstand();
    const double ende = sekunden([&] { creator.reset(); });
    CHECK(ende < 2.0);
    MESSAGE("Cancel " << cancel << " s, anderes Instrument " << anderes << " s, Schliessen " << schliessen << " s, Ende " << ende << " s");
}

TEST_CASE("Loop Kern-Editor 31g: die Felle der Snare — Edit..., Zahl, Add, Remove, Cancel")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const EigenerOrdner ordner;
    Instrument snare;
    REQUIRE(holeInstrument(QStringLiteral("snare_drum"), snare));
    InstrumentCreator creator;
    creator.oeffne(snare);
    KernAnsicht* ansicht = creator.kernAnsicht();
    const kern::ParameterAngabe& angabe = *kern::findeAngabe(kern::kerne().typ("membrane")->tafel, "heads");
    auto* knopf = ansicht->findChild<QPushButton*>(QStringLiteral("creatorCoreList_heads"));
    REQUIRE(knopf != nullptr);

    // OK ohne Aenderung und Cancel nach einer: nichts geschieht
    const auto mit = [&](int ausgang, const std::function<void(QDialog&, QTableWidget&)>& tu) {
        lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& dialog) {
            auto* tabelle = dialog.findChild<QTableWidget*>(QStringLiteral("creatorCoreListTable"));
            REQUIRE(tabelle != nullptr);
            tu(dialog, *tabelle);
            return ausgang;
        });
        knopf->click();
        lumi::ui::setzeDialogBeobachterFuerTests({});
    };
    int spalte = 0;  // die erste Zahl
    while (angabe.felder[static_cast<std::size_t>(spalte)].art != kern::WertArt::Zahl) ++spalte;
    const kern::ParameterAngabe& feld = angabe.felder[static_cast<std::size_t>(spalte)];
    mit(QDialog::Accepted, [&](QDialog&, QTableWidget& t) {
        CHECK(t.rowCount() == 2);
        CHECK(t.columnCount() == static_cast<int>(angabe.felder.size()));
    });
    CHECK_FALSE(creator.geaendert());
    const double alt = snare.schichten.front().kernWerte.liste("heads").eintraege[0].zahl(feld.name);
    const double neu = std::clamp(1.02 * alt, feld.von, feld.bis);
    REQUIRE(neu != alt);
    mit(QDialog::Rejected, [&](QDialog&, QTableWidget& t) { t.item(0, spalte)->setText(QString::number(neu)); });
    CHECK_FALSE(creator.geaendert());

    mit(QDialog::Accepted, [&](QDialog&, QTableWidget& t) { t.item(0, spalte)->setText(QString::number(neu, 'g', 12)); });
    CHECK(werte(creator).liste("heads").eintraege[0].zahl(feld.name) == doctest::Approx(neu));
    CHECK(werte(creator).liste("heads").eintraege[1] == snare.schichten.front().kernWerte.liste("heads").eintraege[1]);
    CHECK(marke(*ansicht, "heads") == QStringLiteral("Set by you"));
    creator.setzeZurueck();
    CHECK_FALSE(creator.geaendert());

    // entfernen und verdoppeln in den Grenzen der Tafel
    mit(QDialog::Rejected, [&](QDialog& d, QTableWidget& t) {
        auto* weg = d.findChild<QPushButton*>(QStringLiteral("creatorCoreListRemove"));
        auto* dazu = d.findChild<QPushButton*>(QStringLiteral("creatorCoreListAdd"));
        REQUIRE(weg != nullptr);
        REQUIRE(dazu != nullptr);
        CHECK(dazu->isEnabled() == (angabe.eintraegeMax > 2));
        REQUIRE(angabe.eintraegeMin == 1);
        weg->click();
        CHECK(t.rowCount() == 1);
        CHECK_FALSE(weg->isEnabled());  // eines muss bleiben
        CHECK(dazu->isEnabled());
        dazu->click();
        CHECK(t.rowCount() == 2);
        CHECK(t.item(0, spalte)->text() == t.item(1, spalte)->text());
    });
    CHECK_FALSE(creator.geaendert());
}

TEST_CASE("Loop Kern-Editor 31g: die Marimba — Liste und Haken, veraltete gestimmte Werte, Retune, der Umfang (LUMIVIZ_KERN_EDITOR_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const EigenerOrdner ordner;
    Instrument marimba;
    REQUIRE(holeInstrument(QStringLiteral("marimba"), marimba));
    InstrumentCreator creator;
    creator.oeffne(marimba);
    KernAnsicht* ansicht = creator.kernAnsicht();
    REQUIRE(ansicht != nullptr);
    CHECK(ansicht->stimmHinweis().isEmpty());

    // der Bezug des Ausgangs und die gestimmten Kurven stellt niemand von Hand
    CHECK(ansicht->reglerVon(QStringLiteral("outputReference")) == nullptr);
    ansicht->waehleKurve(QStringLiteral("partnerGain"));
    CHECK_FALSE(ansicht->kurvenEditor()->fuegePunktEin(60, 1.0));

    // ein Haken und eine Liste; zurueck
    auto* kontakt = ansicht->findChild<QCheckBox*>(QStringLiteral("creatorCoreCheck_malletHuntCrossley"));
    REQUIRE(kontakt != nullptr);
    CHECK_FALSE(kontakt->isChecked());
    kontakt->setChecked(true);
    CHECK(werte(creator).schalter("malletHuntCrossley"));
    kontakt->setChecked(false);
    CHECK_FALSE(creator.geaendert());
    auto* daempfer = ansicht->findChild<QComboBox*>(QStringLiteral("creatorCoreChoice_damper"));
    REQUIRE(daempfer != nullptr);
    CHECK(daempfer->currentText() == QStringLiteral("none"));
    REQUIRE(daempfer->count() > 1);
    daempfer->setCurrentIndex(1);
    CHECK(werte(creator).wahl("damper") == daempfer->itemText(1).toStdString());
    creator.setzeZurueck();
    CHECK(daempfer->currentText() == QStringLiteral("none"));
    CHECK(ansicht->stimmHinweis().isEmpty());

    // eine Groesse, aus der gestimmt wird: der Hinweis nennt sie, Retune rechnet im Hintergrund
    const kern::Kurve gestimmt = werte(creator).kurve("partnerGain");
    ansicht->reglerVon(QStringLiteral("partnerGainDb"))->setValue(300);
    const double ziel = werte(creator).zahl("partnerGainDb");
    CHECK(ziel != 15.0);
    CAPTURE(ansicht->stimmHinweis().toStdString());
    CHECK(ansicht->stimmHinweis().contains(QStringLiteral("no longer fit")));
    auto* nach = ansicht->findChild<QPushButton*>(QStringLiteral("creatorCoreRetune"));
    REQUIRE(nach != nullptr);
    CHECK(nach->isEnabled());
    if (const QString datei = qEnvironmentVariable("LUMIVIZ_KERN_EDITOR_BILD"); !datei.isEmpty())
    {
        creator.resize(1500, 950);
        creator.setAttribute(Qt::WA_DontShowOnScreen);
        creator.show();
        QCoreApplication::processEvents();
        const QFileInfo info(datei);
        CHECK(creator.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_retune.") + info.suffix())));
    }
    nach->click();
    CHECK(creator.stimmt());
    CHECK(nach->text() == QStringLiteral("Cancel"));
    creator.warteAufStimmen();
    CHECK_FALSE(creator.stimmt());
    CHECK(werte(creator).zahl("partnerGainDb") == ziel);
    CHECK_FALSE(werte(creator).kurve("partnerGain") == gestimmt);
    CHECK(ansicht->stimmHinweis() == QStringLiteral("Tuned values fit"));
    CHECK(kern::veralteteGestimmte(kern::kerne().typ("bar")->tafel, werte(creator)).empty());

    CHECK(nach->text() == QStringLiteral("Retune"));

    // wer waehrenddessen weiter stellt, bekommt das alte Ergebnis nicht
    ansicht->reglerVon(QStringLiteral("partnerGainDb"))->setValue(500);
    REQUIRE(creator.stimmeNach());
    ansicht->reglerVon(QStringLiteral("partnerGainDb"))->setValue(600);
    const kern::Werte dazwischen = werte(creator);
    creator.warteAufStimmen();
    CHECK(werte(creator) == dazwischen);
    CHECK(ansicht->stimmHinweis().contains(QStringLiteral("dropped")));

    // der Umfang: ein Ende haelt vor dem anderen an, der Kopf folgt
    auto* tief = ansicht->findChild<QSpinBox*>(QStringLiteral("creatorCoreNumber_noteMin"));
    REQUIRE(tief != nullptr);
    tief->setValue(48);
    CHECK(ansicht->unterzeile().contains(QStringLiteral("C3 (48)")));
    tief->setValue(tief->maximum());
    CHECK(werte(creator).ganzzahl("noteMin") == 96);
    CHECK(tief->value() == 96);
}
