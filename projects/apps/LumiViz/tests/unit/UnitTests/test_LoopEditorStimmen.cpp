/**
 ****************************************************************************************
 * @file   test_LoopEditorStimmen.cpp
 * @brief  Loop, 31g: die Stimmen im Instrument-Editor (docs/audio/Spielweisen_Konzept.md
 *         HD2 a; Skizze gebilligt, Patrik S304)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster. `LUMIVIZ_EDITOR_STIMMEN_BILD=<datei.png>` legt drei
 * Bilder ab: vier Stimmen mit einer ausgeblendeten, zehn Stimmen (`_viele`), ein Muster ohne
 * Stimmen (`_ohne`).
 *
 * - Die Regeln ohne Fenster: Zahl, Namen, Farben, anlegen, benennen, entfernen.
 * - Durch den Editor wie im Programm: der Haken *Voices*, die Zeile, das Menue einer Stimme, das
 *   Untermenue *Voice* an der Note; je Aenderung ein Schritt fuer Undo, im Loop angekommen.
 * - Ausgeblendete Noten lassen sich nicht treffen, markieren oder ueberschreiben.
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/widgets/Bedienhilfe.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/Stimmen.hpp"
#include "loop/StimmenZeile.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QImage>
#include <QInputDialog>
#include <QMenu>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QToolButton>

#include <set>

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

Note note(int schritt, int hoehe, int stimme, double laut = 1.0)
{
    Note n{schritt, 2, hoehe, laut};
    n.stimme = stimme;
    return n;
}

/// Ein Loop mit einem Muster „Mel"; ohne Instrument-Datei.
Loop probe(std::vector<Note> noten, const QStringList& stimmen)
{
    Loop loop;
    Muster mel;
    mel.name = QStringLiteral("Mel");
    mel.art = MusterArt::Instrument;
    mel.noten = std::move(noten);
    mel.stimmen = stimmen;
    loop.muster = {mel};
    loop.kanaele = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.richte();
    return loop;
}

void maus(QWidget* ziel, QEvent::Type art, QPoint ort, Qt::MouseButtons gedrueckt, Qt::KeyboardModifiers tasten = Qt::NoModifier)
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

/// Die Mitte des Schritts auf dieser Tonhoehe.
QPoint stelle(NotenRaster* raster, int schritt, int hoehe)
{
    return {raster->xVonSchritt(schritt) + raster->schrittBreite() / 2, raster->yVonHoehe(hoehe) + raster->zeilenHoehe() / 2};
}

/// Im Menue (oder dem Untermenue mit diesem Namen) den Eintrag mit diesem Text waehlen; er schreibt alle Eintraege mit.
void waehleImMenue(const QString& untermenue, const QString& text, QStringList* alle = nullptr)
{
    lumi::ui::setzeMenueBeobachterFuerTests([=](QMenu& menue) -> QAction* {
        QMenu* wo = untermenue.isEmpty() ? &menue : menue.findChild<QMenu*>(untermenue);
        REQUIRE(wo != nullptr);
        QAction* wahl = nullptr;
        for (QAction* a : wo->actions())
        {
            if (a->isSeparator()) continue;
            if (alle != nullptr) *alle << a->text() + (a->isChecked() ? QStringLiteral(" [x]") : QString());
            if (a->text() == text) wahl = a;
        }
        return wahl;
    });
}

void rechtsklick(QWidget* ziel, QPoint ort)
{
    QContextMenuEvent e(QContextMenuEvent::Mouse, ort, ziel->mapToGlobal(ort));
    QCoreApplication::sendEvent(ziel, &e);
    lumi::ui::setzeMenueBeobachterFuerTests({});
}

void stimmenMenue(StimmenZeile* zeile, int nr, const QString& text, QStringList* alle = nullptr)
{
    waehleImMenue({}, text, alle);
    REQUIRE(zeile->knopf(nr) != nullptr);
    Q_EMIT zeile->knopf(nr)->customContextMenuRequested(QPoint(3, 3));
    lumi::ui::setzeMenueBeobachterFuerTests({});
}

void antworte(const QString& name)
{
    lumi::ui::setzeDialogBeobachterFuerTests([name](QDialog& d) {
        auto* feld = qobject_cast<QInputDialog*>(&d);
        REQUIRE(feld != nullptr);
        feld->setTextValue(name);
        return static_cast<int>(QDialog::Accepted);
    });
}

}  // namespace

TEST_SUITE("LoopEditorStimmen")
{
    TEST_CASE("Loop Editor Stimmen 31g: Zahl, Namen, Farben, entfernen")
    {
        Muster m;
        CHECK(stimmenZahl(m) == 0);
        CHECK(stimmenName(m, 0) == QStringLiteral("No voice"));
        m.stimmen = {QStringLiteral("Left")};
        m.noten = {note(0, 40, 1), note(2, 60, 3), note(4, 62, 0)};
        CHECK(stimmenZahl(m) == 3);  // eine Note traegt mehr, als benannt ist
        CHECK(stimmenName(m, 1) == QStringLiteral("Left"));
        CHECK(stimmenName(m, 3) == QStringLiteral("Voice 3"));

        CHECK(legeStimmeAn(m, QStringLiteral("Tenor")) == 4);
        CHECK(m.stimmen == QStringList{QStringLiteral("Left"), QString(), QString(), QStringLiteral("Tenor")});
        CHECK(benenneStimme(m, 3, QStringLiteral("Right")));
        CHECK_FALSE(benenneStimme(m, 5, QStringLiteral("x")));

        // entfernen: die Noten bleiben ohne Stimme, die hoeheren ruecken nach
        CHECK(entferneStimme(m, 1));
        CHECK(m.noten.size() == 3);
        CHECK(m.noten[0].stimme == 0);
        CHECK(m.noten[1].stimme == 2);
        CHECK(stimmenName(m, 2) == QStringLiteral("Right"));
        CHECK_FALSE(entferneStimme(m, 9));

        // acht Farben, danach dieselben mit Streifen; keine ist das Rot der nicht spielbaren Noten
        std::set<QRgb> farben;
        for (int nr = 1; nr <= kStimmenFarben; ++nr) farben.insert(stimmenFarbe(nr).rgb());
        CHECK(farben.size() == static_cast<std::size_t>(kStimmenFarben));
        CHECK(farben.count(QColor(226, 75, 74).rgb()) == 0);
        CHECK(farben.count(stimmenFarbe(0).rgb()) == 0);
        CHECK(stimmenFarbe(9) == stimmenFarbe(1));
        CHECK_FALSE(stimmeMitStreifen(8));
        CHECK(stimmeMitStreifen(9));

        // mehr als sechzehn gibt es nicht
        while (stimmenZahl(m) < kStimmenMax) REQUIRE(legeStimmeAn(m, QString()) > 0);
        CHECK(legeStimmeAn(m, QStringLiteral("zu viel")) == 0);
    }

    TEST_CASE("Loop Editor Stimmen 31g: Zeile, Ansicht und Noten durch den Editor")
    {
        Anwendung anwendung;
        const Loop loop = probe({note(0, 60, 1), note(4, 64, 2), note(8, 67, 0)}, {QStringLiteral("Right hand"), QStringLiteral("Left hand")});
        InstrumentEditor editor;
        std::vector<QString> gemeldet;
        Loop zuletzt = loop;
        QObject::connect(&editor, &InstrumentEditor::bearbeitet, &editor, [&](const Loop& neu, const QString& was) {
            gemeldet.push_back(was);
            zuletzt = neu;
            editor.setLoop(neu);  // wie das Loop-Panel
        });
        REQUIRE(editor.zeige(loop, QStringLiteral("Mel")));
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1200, 760);
        editor.show();
        QCoreApplication::processEvents();
        NotenRaster* raster = editor.raster();
        raster->zeigeHoehe(64);
        StimmenZeile* zeile = editor.stimmenZeile();
        const auto noten = [&]() -> const std::vector<Note>& { return zuletzt.muster.front().noten; };

        // das Muster traegt Stimmen: der Haken ist an, die erste ist gewaehlt, Noten ohne Stimme haben ihr Feld
        CHECK(editor.stimmenHaken()->isChecked());
        CHECK_FALSE(zeile->isHidden());
        CHECK(zeile->nummern() == std::vector<int>{1, 2, 0});
        CHECK(zeile->knopf(1)->text() == QStringLiteral("1 Right hand"));
        CHECK(raster->aktiveStimme() == 1);

        // eine neue Note bekommt die gewaehlte Stimme
        zeile->knopf(2)->click();
        CHECK(raster->aktiveStimme() == 2);
        klick(raster, stelle(raster, 12, 65));
        REQUIRE(noten().size() == 4);
        CHECK(noten()[3].stimme == 2);

        // ausblenden: nichts am Muster aendert sich, die Note ist nicht zu treffen und nicht zu markieren
        const std::size_t vorher = gemeldet.size();
        zeile->auge(2)->click();
        CHECK(gemeldet.size() == vorher);
        CHECK(raster->verdeckt(noten()[1]));
        CHECK(raster->aktiveStimme() == 0);  // in eine ausgeblendete Stimme kommt keine neue Note
        raster->markiereAlle();
        CHECK(raster->markierte().size() == 2);
        // ein Klick auf den Umriss setzt nichts und sagt, warum
        klick(raster, stelle(raster, 4, 64));
        CHECK(noten().size() == 4);
        CHECK(gemeldet.size() == vorher);
        CHECK(raster->meldung().contains(QStringLiteral("hidden")));
        // auch ueber eine andere Note laesst sie sich nicht ersetzen: 60 auf Schritt 0 nach 64 auf Schritt 4
        raster->markiere({{0, 60}});
        CHECK_FALSE(raster->versetze(4, 4));
        CHECK(zuletzt.muster.front().noten.size() == 4);
        CHECK(gemeldet.size() == vorher);

        // das Menue einer Stimme
        QStringList eintraege;
        stimmenMenue(zeile, 1, QStringLiteral("Show only this voice"), &eintraege);
        CHECK(eintraege == QStringList{QStringLiteral("Select its notes"), QStringLiteral("Show only this voice"),
                                       QStringLiteral("Show all voices"), QStringLiteral("Rename..."),
                                       QStringLiteral("Remove voice (its notes stay)")});
        CHECK(raster->verdeckt(noten()[2]));
        CHECK_FALSE(raster->verdeckt(noten()[0]));
        stimmenMenue(zeile, 1, QStringLiteral("Show all voices"));
        CHECK_FALSE(raster->verdeckt(noten()[2]));
        stimmenMenue(zeile, 2, QStringLiteral("Select its notes"));
        CHECK(raster->markierte().size() == 2);

        // Rechtsklick auf eine der markierten Noten: Voice > ... fuer alle zugleich
        eintraege.clear();
        waehleImMenue(QStringLiteral("instrumentVoiceMenu"), QStringLiteral("1 Right hand"), &eintraege);
        rechtsklick(raster, stelle(raster, 4, 64));
        CHECK(eintraege == QStringList{QStringLiteral("None"), QStringLiteral("1 Right hand"), QStringLiteral("2 Left hand [x]"),
                                       QStringLiteral("New voice...")});
        CHECK(gemeldet.back() == QStringLiteral("Voice: Right hand"));
        CHECK(gemeldet.size() == vorher + 1);
        CHECK(noten()[1].stimme == 1);
        CHECK(noten()[3].stimme == 1);
        // eine Stimme ohne Noten bleibt
        CHECK(zeile->nummern() == std::vector<int>{1, 2, 0});

        // New voice... an der Note: anlegen und zuweisen in einem Schritt, der Name kommt in den Loop
        raster->markiere({{8, 67}});
        antworte(QStringLiteral("Solo & more"));
        waehleImMenue(QStringLiteral("instrumentVoiceMenu"), QStringLiteral("New voice..."));
        rechtsklick(raster, stelle(raster, 8, 67));
        lumi::ui::setzeDialogBeobachterFuerTests({});
        CHECK(gemeldet.size() == vorher + 2);
        CHECK(zuletzt.muster.front().stimmen.value(2) == QStringLiteral("Solo & more"));
        CHECK(noten()[2].stimme == 3);
        CHECK(raster->aktiveStimme() == 3);
        CHECK(zeile->nummern() == std::vector<int>{1, 2, 3});  // keine Note mehr ohne Stimme

        // umbenennen und entfernen
        antworte(QStringLiteral("Bass"));
        stimmenMenue(zeile, 2, QStringLiteral("Rename..."));
        lumi::ui::setzeDialogBeobachterFuerTests({});
        CHECK(zuletzt.muster.front().stimmen.value(1) == QStringLiteral("Bass"));
        stimmenMenue(zeile, 1, QStringLiteral("Remove voice (its notes stay)"));
        CHECK(noten().size() == 4);
        CHECK(noten()[0].stimme == 0);
        CHECK(noten()[2].stimme == 2);
        CHECK(raster->aktiveStimme() == 2);
        CHECK(zuletzt.muster.front().stimmen == QStringList{QStringLiteral("Bass"), QStringLiteral("Solo & more")});

        // Haken aus: alles greifbar wie ohne Stimmen, neue Noten ohne Stimme
        zeile->auge(2)->click();
        editor.stimmenHaken()->setChecked(false);
        CHECK(zeile->isHidden());
        CHECK_FALSE(raster->verdeckt(noten()[2]));
        klick(raster, stelle(raster, 14, 62));
        REQUIRE(noten().size() == 5);
        CHECK(noten().back().stimme == 0);
    }

    TEST_CASE("Loop Editor Stimmen 31g: ohne Stimmen, + Voice und zurueck durch Undo")
    {
        Anwendung anwendung;
        const Loop loop = probe({note(0, 60, 0)}, {});
        InstrumentEditor editor;
        Loop zuletzt = loop;
        QObject::connect(&editor, &InstrumentEditor::bearbeitet, &editor, [&](const Loop& neu, const QString&) {
            zuletzt = neu;
            editor.setLoop(neu);
        });
        REQUIRE(editor.zeige(loop, QStringLiteral("Mel")));
        CHECK_FALSE(editor.stimmenHaken()->isChecked());
        CHECK(editor.stimmenZeile()->isHidden());
        CHECK(editor.stimmenZeile()->nummern().empty());

        editor.stimmenHaken()->setChecked(true);
        CHECK_FALSE(editor.stimmenZeile()->isHidden());
        editor.stimmenZeile()->neu()->click();
        CHECK(zuletzt.muster.front().stimmen == QStringList{QStringLiteral("Voice 1")});
        CHECK(editor.raster()->aktiveStimme() == 1);
        // die Note ohne Stimme ausblenden, dann die Stimme zuruecknehmen: sie ist wieder zu sehen
        editor.stimmenZeile()->auge(0)->click();
        CHECK(editor.raster()->verdeckt(loop.muster.front().noten.front()));
        editor.setLoop(loop);
        CHECK(editor.stimmenZeile()->nummern().empty());
        CHECK_FALSE(editor.raster()->verdeckt(loop.muster.front().noten.front()));
        CHECK(editor.raster()->aktiveStimme() == 0);

        // bis sechzehn; ab sieben Feldern nur die Nummer
        for (int i = 0; i < kStimmenMax; ++i) editor.stimmenZeile()->neu()->click();
        CHECK(zuletzt.muster.front().stimmen.size() == kStimmenMax);
        CHECK_FALSE(editor.stimmenZeile()->neu()->isEnabled());
        CHECK(editor.stimmenZeile()->knopf(12)->text() == QStringLiteral("12"));
        CHECK(editor.stimmenZeile()->knopf(12)->toolTip().contains(QStringLiteral("Voice 12")));
    }

    TEST_CASE("Loop Editor Stimmen 31g: Stimmen am selben Schritt teilen sich den Balken in Note vol.")
    {
        Anwendung anwendung;
        InstrumentEditor editor;
        REQUIRE(editor.zeige(probe({note(4, 60, 1), note(4, 64, 2)}, {}), QStringLiteral("Mel")));
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1200, 760);
        editor.show();
        QCoreApplication::processEvents();
        NotenRaster* raster = editor.raster();
        const QPixmap bild = raster->grab();
        const QImage punkte = bild.toImage();
        const auto farbe = [&](int x) {
            const double dichte = bild.devicePixelRatio();
            return punkte.pixelColor(static_cast<int>(x * dichte), static_cast<int>((raster->height() - 12) * dichte));
        };
        const int breite = raster->schrittBreite() - 5;
        REQUIRE(breite >= 6);
        const int links = raster->xVonSchritt(4) + 2;
        const QColor erste = farbe(links + 1);
        const QColor zweite = farbe(links + breite - 2);
        CHECK(erste.blue() > erste.red());    // Stimme 1: blau
        CHECK(zweite.red() > zweite.blue());  // Stimme 2: orange
    }

    TEST_CASE("Loop Editor Stimmen 31g: Bilder des Editors")
    {
        const QString ziel = qEnvironmentVariable("LUMIVIZ_EDITOR_STIMMEN_BILD");
        if (ziel.isEmpty()) return;
        Anwendung anwendung;
        const auto bild = [&](const Loop& loop, const QString& zusatz, int verdeckt) {
            InstrumentEditor editor;
            REQUIRE(editor.zeige(loop, QStringLiteral("Mel")));
            editor.setAttribute(Qt::WA_DontShowOnScreen);
            editor.resize(1280, 760);
            editor.show();
            QCoreApplication::processEvents();
            editor.raster()->zeigeHoehe(62);
            if (verdeckt > 0) editor.raster()->setzeStimmeSichtbar(verdeckt, false);
            QCoreApplication::processEvents();
            QString datei = ziel;
            datei.insert(datei.lastIndexOf(QLatin1Char('.')), zusatz);
            CHECK(editor.grab().save(datei));
        };
        std::vector<Note> vier;
        for (int s = 0; s < 16; s += 2)
        {
            const double laut = 0.3 + 0.1 * (s / 2);
            vier.push_back(note(s, 70 + (s / 2) % 3, 1, laut));
            vier.push_back(note(s, 65 - (s / 2) % 2, 2, laut));
            vier.push_back(note(s, 60 + (s / 2) % 2, 3, laut));
            vier.push_back(note(s, 55, s < 8 ? 4 : 0, laut));
        }
        const QStringList namen{QStringLiteral("Solo"), QStringLiteral("Piano right"), QStringLiteral("Piano left"), QStringLiteral("Bass")};
        bild(probe(vier, namen), QString(), 3);
        std::vector<Note> zehn;
        for (int nr = 1; nr <= 10; ++nr) zehn.push_back(note(nr, 56 + nr, nr, nr % 2 == 0 ? 0.4 : 1.0));
        bild(probe(zehn, {}), QStringLiteral("_viele"), 0);
        bild(probe({note(0, 60, 0), note(4, 64, 0, 0.4)}, {}), QStringLiteral("_ohne"), 0);
    }
}
