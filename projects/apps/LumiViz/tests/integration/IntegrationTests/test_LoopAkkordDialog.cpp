/**
 ****************************************************************************************
 * @file   test_LoopAkkordDialog.cpp
 * @brief  Tabs und Akkorde, Stufe 26e-3: eigene Griffbilder — die Regeln zum Bearbeiten,
 *         der Dialog *Edit chord* (S-T11 a I–P) und *New / Edit / Duplicate / Delete* im
 *         Fenster *Chords* (S-T8 a H) — docs/audio/Saiten_Konzept.md §1
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Eigene Akkorde in einem Wegwerf-Ordner (`setzeEigenenAkkordOrdnerFuerTests`), eigene
 * Einstellungen (`LumiVizTest` / `LoopAkkordDialog`); Menue und Dialoge ueber die
 * Bedienhilfe abgefangen, kein Fenster erscheint. Die Regeln ohne Qt-Anwendung.
 * `LUMIVIZ_CHORD_EDIT_BILD=<datei.png>` legt ein Bild des Dialogs ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/widgets/OperationHelp.hpp"
#include "loop/ChordDialog.hpp"
#include "loop/ChordWindow.hpp"
#include "loop/ChordDiagramImage.hpp"

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QSettings>
#include <QTemporaryDir>
#include <QToolButton>

#include <vector>

using namespace lumi::loop;

namespace
{

struct Anwendung
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    Anwendung()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopAkkordDialog"));
        QSettings().clear();
    }
    ~Anwendung() { QSettings().clear(); }
};

/// Eigene Akkorde in einem Wegwerf-Ordner, solange er lebt.
struct Wegwerf
{
    QTemporaryDir ordner;
    Wegwerf() { setOwnChordFolderForTests(ordner.path()); }
    ~Wegwerf() { setOwnChordFolderForTests(QString()); }
};

StringSet standard()
{
    StringSet s;
    s.openNote = {40, 45, 50, 55, 59, 64};
    return s;
}

Chord leeresGriffbild()
{
    Chord a;
    a.art = QStringLiteral("major");
    a.emptyStrings = standard().openNote;
    a.frets.assign(6, -1);
    a.finger.assign(6, 0);
    return a;
}

void klicke(QWidget* w, QPointF ort, Qt::MouseButton taste)
{
    QMouseEvent druck(QEvent::MouseButtonPress, ort, w->mapToGlobal(ort), taste, taste, Qt::NoModifier);
    QCoreApplication::sendEvent(w, &druck);
    QMouseEvent los(QEvent::MouseButtonRelease, ort, w->mapToGlobal(ort), taste, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(w, &los);
}

}  // namespace

TEST_CASE("Loop Akkord Dialog 26e-3: die Regeln zum Bearbeiten eines Griffbilds, freie Namen")
{
    Chord a = leeresGriffbild();
    // ein Punkt je Saite; derselbe Bund nimmt ihn weg (×), ein anderer versetzt ihn
    togglePoint(a, 1, 3);
    CHECK(a.frets == std::vector<int>{-1, 3, -1, -1, -1, -1});
    togglePoint(a, 1, 2);
    CHECK(a.frets[1] == 2);
    togglePoint(a, 1, 2);
    CHECK(a.frets[1] == -1);
    togglePoint(a, 9, 2);           // keine Saite
    togglePoint(a, 1, kFretsMax + 1);  // kein Bund
    CHECK(a.frets == std::vector<int>(6, -1));
    // ueber dem Sattel: × ↔ ○, ein Punkt geht dabei weg
    toggleOpenString(a, 3);
    CHECK(a.frets[3] == 0);
    toggleOpenString(a, 3);
    CHECK(a.frets[3] == -1);
    togglePoint(a, 3, 4);
    toggleOpenString(a, 3);  // ein gegriffener Punkt wird ○
    CHECK(a.frets[3] == 0);
    // der Finger nur an einem gegriffenen Bund; ein neuer Punkt verliert ihn
    togglePoint(a, 2, 2);
    setFinger(a, 2, 2);
    CHECK(a.finger[2] == 2);
    setFinger(a, 0, 1);  // die Saite spielt nicht
    CHECK(a.finger[0] == 0);
    setFinger(a, 2, 7);
    CHECK(a.finger[2] == 4);
    togglePoint(a, 2, 3);
    CHECK(a.finger[2] == 0);

    // ein Barre: F-Dur aus E-Dur — erst die Form, dann der Barre am 1. Bund ueber alle Saiten
    Chord f = leeresGriffbild();
    togglePoint(f, 1, 3);
    togglePoint(f, 2, 3);
    togglePoint(f, 3, 2);
    setFinger(f, 1, 3);
    togglePoint(f, 0, 1);
    setBarre(f, 0, 5, 1);
    CHECK(f.frets == std::vector<int>{1, 3, 3, 2, 1, 1});  // hoeher gegriffene bleiben
    CHECK(f.barre == std::vector<int>{1});
    CHECK(f.finger[0] == 1);
    CHECK(f.finger[5] == 1);
    CHECK(f.finger[1] == 3);
    // nimmt man Punkte des Barres weg, bis nur einer bleibt, faellt er weg
    togglePoint(f, 4, 1);
    CHECK(f.barre == std::vector<int>{1});
    togglePoint(f, 5, 1);
    CHECK(f.barre.empty());

    // freie Namen und Loeschen, in einem Wegwerf-Ordner
    Wegwerf wegwerf;
    REQUIRE(wegwerf.ordner.isValid());
    CHECK(freeChordName(QStringLiteral("C/E")) == QStringLiteral("c_e"));
    CHECK(freeChordName(QString()) == QStringLiteral("chord"));
    Chord c = leeresGriffbild();
    c.title = QStringLiteral("C");
    c.frets = {-1, 3, 2, 0, 1, 0};
    REQUIRE(saveChord(ownChordFile(QStringLiteral("c")), c));
    CHECK(freeChordName(QStringLiteral("C")) == QStringLiteral("c_2"));
    REQUIRE(saveChord(ownChordFile(QStringLiteral("c_2")), c));
    CHECK(freeChordName(QStringLiteral("C")) == QStringLiteral("c_3"));
    CHECK(deleteOwnChord(QStringLiteral("user:c_2")));
    CHECK_FALSE(QFileInfo::exists(ownChordFile(QStringLiteral("c_2"))));
    CHECK_FALSE(deleteOwnChord(QStringLiteral("guitar/c_major_1")));
    CHECK_FALSE(deleteOwnChord(QStringLiteral("user:gibt_es_nicht")));
}

TEST_CASE("Loop Akkord Dialog 26e-3: der Dialog Edit chord — Griffbrett mit der Maus, Name, Undo, Save (LUMIVIZ_CHORD_EDIT_BILD)")
{
    Anwendung anwendung;
    Wegwerf wegwerf;
    REQUIRE(wegwerf.ordner.isValid());
    Strum strum;
    ChordDialog dialog(leeresGriffbild(), standard(), strum, 4, ChordPlayingStyle::Ab);
    CHECK(dialog.windowTitle() == QStringLiteral("New chord — your chords"));
    std::vector<Pattern> gehoert;
    QObject::connect(&dialog, &ChordDialog::previewRequested, &dialog, [&](const Pattern& m) { gehoert.push_back(m); });

    // P: ohne gespielte Saite wird nicht gespeichert, ein Hinweis sagt warum
    CHECK_FALSE(dialog.save());
    CHECK(dialog.hint() == QStringLiteral("Set at least one string to play"));
    CHECK(dialog.result() != QDialog::Accepted);

    // N: mit der Maus — x32010
    ChordDiagramInput* brett = dialog.input();
    brett->resize(220, 260);
    const auto lage = [&] { return brett->placement(); };
    klicke(brett, lage().point(1, 3), Qt::LeftButton);
    klicke(brett, lage().point(2, 2), Qt::LeftButton);
    klicke(brett, lage().point(4, 1), Qt::LeftButton);
    klicke(brett, lage().top(3), Qt::LeftButton);
    klicke(brett, lage().top(5), Qt::LeftButton);
    CHECK(dialog.chord().frets == std::vector<int>{-1, 3, 2, 0, 1, 0});
    CHECK(dialog.hint().isEmpty());  // die Aenderung nimmt den Hinweis weg
    // Rechtsklick auf einen Punkt: das Menue der Finger
    QStringList eintraege;
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        for (QAction* a : menue.actions()) eintraege << a->text();
        return menue.actions().at(3);  // Finger 3
    });
    klicke(brett, lage().point(1, 3), Qt::RightButton);
    lumi::ui::setzeMenueBeobachterFuerTests({});
    CHECK(eintraege == QStringList{QStringLiteral("No finger"), QStringLiteral("Finger 1"), QStringLiteral("Finger 2"),
                                   QStringLiteral("Finger 3"), QStringLiteral("Finger 4")});
    CHECK(dialog.chord().finger[1] == 3);

    // L: der Vorschlag, Use name
    REQUIRE(dialog.suggestion().has_value());
    CHECK(*dialog.suggestion() == ChordName{0, QStringLiteral("major"), -1});
    REQUIRE(dialog.applySuggestion());

    // M: anhoeren, die Spielart wechselt im Dialog und meldet sich
    std::vector<ChordPlayingStyle> gewaehlt;
    QObject::connect(&dialog, &ChordDialog::playingStyleSelected, &dialog, [&](ChordPlayingStyle a) { gewaehlt.push_back(a); });
    auto* zugleich = dialog.findChild<QToolButton*>(QStringLiteral("chordPlayTogether"));
    REQUIRE(zugleich != nullptr);
    zugleich->click();
    CHECK(gewaehlt == std::vector<ChordPlayingStyle>{ChordPlayingStyle::Together});
    REQUIRE(gehoert.size() == 1);
    CHECK(gehoert.back().strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Together}});

    // O: Undo und Redo — der Finger, dann der letzte Punkt
    REQUIRE(dialog.undo());
    CHECK(dialog.chord().finger[1] == 0);
    REQUIRE(dialog.undo());
    CHECK(dialog.chord().frets[5] == -1);
    REQUIRE(dialog.redo());
    REQUIRE(dialog.redo());
    CHECK(dialog.chord().finger[1] == 3);
    CHECK_FALSE(dialog.redo());

    // J: der erste Bund — ein Barre gezogen am 5. Bund (A-Form um zwei Saiten)
    dialog.setFirstFret(5);
    CHECK(dialog.firstFret() == 5);
    CHECK(brett->fretWindow() == ChordDiagramWindow{5, ChordDialog::kFretsInDialog});
    Chord jetzt = dialog.chord();
    klicke(brett, lage().point(2, 7), Qt::LeftButton);  // die D-Saite auf 7
    CHECK(dialog.chord().frets[2] == 7);
    {
        // vom Punkt am 7. Bund ueber die G- und die H-Saite gezogen: ein Barre am 7. Bund
        const QPointF von = lage().point(2, 7);
        const QPointF bis = lage().point(4, 7);
        QMouseEvent druck(QEvent::MouseButtonPress, von, brett->mapToGlobal(von), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(brett, &druck);
        QMouseEvent los(QEvent::MouseButtonRelease, bis, brett->mapToGlobal(bis), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(brett, &los);
    }
    CHECK(dialog.chord().frets == std::vector<int>{-1, 3, 7, 7, 7, 0});
    CHECK(dialog.chord().barre == std::vector<int>{7});
    REQUIRE(dialog.undo());
    REQUIRE(dialog.undo());
    CHECK(dialog.chord().frets == jetzt.frets);
    dialog.setFirstFret(1);

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CHORD_EDIT_BILD"); !ziel.isEmpty())
    {
        dialog.setAttribute(Qt::WA_DontShowOnScreen);
        dialog.show();
        QCoreApplication::processEvents();
        CHECK(dialog.grab().save(ziel));
        MESSAGE("Dialog Edit chord: " << ziel.toStdString());
        dialog.hide();
    }

    // P: Save schreibt ein eigenes (Titel aus Use name), der Dialog ist angenommen
    dialog.setDescription(QStringLiteral("My open C"));
    REQUIRE(dialog.save());
    CHECK(dialog.result() == QDialog::Accepted);
    CHECK(dialog.saved() == QStringLiteral("user:c"));
    Chord gelesen;
    REQUIRE(getChord(QStringLiteral("user:c"), gelesen));
    CHECK(gelesen.title == QStringLiteral("C"));
    CHECK(gelesen.art == QStringLiteral("major"));
    CHECK(gelesen.description == QStringLiteral("My open C"));
    CHECK(gelesen.frets == std::vector<int>{-1, 3, 2, 0, 1, 0});
    CHECK(gelesen.finger == std::vector<int>{0, 3, 0, 0, 0, 0});
    CHECK(gelesen.origin.isEmpty());
}

TEST_CASE("Loop Akkord Dialog 26e-3: im Fenster — New, Edit (Vorlage und eigenes), Duplicate, Delete")
{
    Anwendung anwendung;
    Wegwerf wegwerf;
    REQUIRE(wegwerf.ordner.isValid());
    ChordWindow fenster;
    Strum strum;
    fenster.setTarget(QStringLiteral("Mel"), QStringLiteral("Steel"), standard(), strum, 4);
    fenster.reread();

    // New: der Dialog kommt mit einem leeren Griffbild dieser Stimmung
    lumi::ui::setzeDialogBeobachterFuerTests([](QDialog& d) {
        auto& dialog = dynamic_cast<ChordDialog&>(d);
        CHECK(dialog.chord().emptyStrings == standard().openNote);
        CHECK(dialog.chord().frets == std::vector<int>(6, -1));
        for (const auto& [s, b] : std::vector<std::pair<int, int>>{{1, 3}, {2, 2}, {4, 1}}) dialog.clickFret(s, b);
        dialog.clickTop(3);
        dialog.clickTop(5);
        REQUIRE(dialog.applySuggestion());
        REQUIRE(dialog.save());
        return dialog.result();
    });
    REQUIRE(fenster.fresh());
    CHECK(fenster.selected() == QStringLiteral("user:c"));
    CHECK(fenster.folder() == QStringLiteral("own"));
    CHECK(fenster.treeRows().back() == QStringLiteral("Your chords (1)"));
    CHECK(fenster.galleryRows() == QStringList{QStringLiteral("[C major · 1]"), QStringLiteral("user:c")});

    // Edit an einer Vorlage, zwei Buende verschoben: eine eigene Kopie (user:c_2) in der verschobenen Lage
    REQUIRE(fenster.selectFolder(QStringLiteral("root:0:major")));
    REQUIRE(fenster.select(QStringLiteral("guitar/c_major_1")));
    REQUIRE(fenster.shiftFrets(2));
    QString titel;
    lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& d) {
        auto& dialog = dynamic_cast<ChordDialog&>(d);
        titel = dialog.windowTitle();
        CHECK(dialog.chord().frets == std::vector<int>{-1, 5, 4, 2, 3, 2});
        REQUIRE(dialog.save());
        return dialog.result();
    });
    REQUIRE(fenster.edit());
    CHECK(titel == QStringLiteral("New chord — your chords"));
    CHECK(fenster.selected() == QStringLiteral("user:c_2"));
    Chord vorlage;
    REQUIRE(getChord(QStringLiteral("guitar/c_major_1"), vorlage));
    CHECK(vorlage.frets == std::vector<int>{-1, 3, 2, 0, 1, 0});  // die Vorlage bleibt

    // Edit an einem eigenen: es ersetzt sich, kein neues
    lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& d) {
        auto& dialog = dynamic_cast<ChordDialog&>(d);
        titel = dialog.windowTitle();
        dialog.setTitle(QStringLiteral("D shape"));
        REQUIRE(dialog.save());
        return dialog.result();
    });
    REQUIRE(fenster.edit());
    CHECK(titel == QStringLiteral("Edit chord — your chords"));
    CHECK(fenster.selected() == QStringLiteral("user:c_2"));
    Chord ersetzt;
    REQUIRE(getChord(QStringLiteral("user:c_2"), ersetzt));
    CHECK(ersetzt.title == QStringLiteral("D shape"));
    CHECK(QDir(wegwerf.ordner.path()).entryList({QStringLiteral("*.lvchord")}).size() == 2);
    // Cancel speichert nichts
    lumi::ui::setzeDialogBeobachterFuerTests([](QDialog&) { return static_cast<int>(QDialog::Rejected); });
    CHECK_FALSE(fenster.edit());
    CHECK_FALSE(fenster.fresh());

    // Duplicate: ohne Dialog, Keep both
    REQUIRE(fenster.select(QStringLiteral("user:c")));
    REQUIRE(fenster.duplicate());
    CHECK(fenster.selected() == QStringLiteral("user:c_3"));

    // Delete: nur ein eigenes, nach Rueckfrage; Favoriten und Zuletzt verlieren es
    fenster.setFavorite(true);
    REQUIRE(fenster.favorites().contains(QStringLiteral("user:c_3")));
    QString frage;
    lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& d) {
        frage = d.objectName();
        return static_cast<int>(QMessageBox::No);
    });
    CHECK_FALSE(fenster.deleteSelected());
    CHECK(frage == QStringLiteral("chordDeleteQuestion"));
    CHECK(QFileInfo::exists(ownChordFile(QStringLiteral("c_3"))));
    lumi::ui::setzeDialogBeobachterFuerTests([](QDialog&) { return static_cast<int>(QMessageBox::Yes); });
    REQUIRE(fenster.deleteSelected());
    lumi::ui::setzeDialogBeobachterFuerTests({});
    CHECK_FALSE(QFileInfo::exists(ownChordFile(QStringLiteral("c_3"))));
    CHECK_FALSE(fenster.favorites().contains(QStringLiteral("user:c_3")));
    CHECK(fenster.treeRows().back() == QStringLiteral("Your chords (2)"));
    REQUIRE(fenster.select(QStringLiteral("guitar/c_major_1")));
    CHECK_FALSE(fenster.deleteSelected());  // eine Vorlage nicht
}
