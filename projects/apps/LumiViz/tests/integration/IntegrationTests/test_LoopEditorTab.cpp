/**
 ****************************************************************************************
 * @file   test_LoopEditorTab.cpp
 * @brief  Tabs und Akkorde, Stufe 26c: die Tab-Linien im Instrument-Editor
 *         (docs/audio/Saiten_Konzept.md §1; Skizze gebilligt, Patrik S137, S-T5 a A, B, F, G)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster; die Instrumente liegen als Dateien in einem
 * Wegwerf-Ordner. Bedient wird ueber den Editor (Merker S135): das Raster meldet, der
 * Editor baut die neue Fassung des Loops, sie kommt mit `setLoop` zurueck.
 * `LUMIVIZ_EDITOR_TAB_BILD=<datei.png>` legt ein Bild des Editors ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/StringSets.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QTemporaryDir>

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

Instrument gitarre(bool bundlos = false)
{
    Instrument i;
    i.title = QStringLiteral("Steel");
    i.strings.openNote = {40, 45, 50, 55, 59, 64};
    i.strings.scaleLengthMm = 645.0;
    i.strings.fretless = bundlos;
    i.layers[0].oscillation = Oscillation::String;
    return i;
}

/// Ein Loop in 4/4 mit „Mel": ein Akkord E2 A2 D3 am Anfang, ein G3 auf Schritt 4 (leere G-Saite).
Loop probe(const QString& instrument)
{
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
    mel.instrument = instrument;
    mel.notes = {Note{0, 4, 40, 1.0, -1}, Note{0, 4, 45, 1.0, -1}, Note{0, 4, 50, 1.0, -1}, Note{4, 2, 55, 1.0, -1}};
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

void maus(QWidget& ziel, QEvent::Type art, QPoint ort, Qt::MouseButtons tasten)
{
    QMouseEvent e(art, QPointF(ort), QPointF(ziel.mapToGlobal(ort)), Qt::LeftButton, tasten, Qt::NoModifier);
    QCoreApplication::sendEvent(&ziel, &e);
}

void klick(QWidget& ziel, QPoint ort)
{
    maus(ziel, QEvent::MouseButtonPress, ort, Qt::LeftButton);
    maus(ziel, QEvent::MouseButtonRelease, ort, Qt::NoButton);
}

void taste(QWidget& ziel, Qt::Key key, const QString& text = {})
{
    QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, text);
    QCoreApplication::sendEvent(&ziel, &e);
}

/// Der Platz der Note an diesem Schritt mit dieser Tonhoehe; -1 = keine.
int platzVon(const Pattern& m, int schritt, int hoehe)
{
    for (std::size_t i = 0; i < m.notes.size(); ++i)
        if (m.notes[i].step == schritt && m.notes[i].height == hoehe) return static_cast<int>(i);
    return -1;
}

}  // namespace

TEST_CASE("Loop Editor Tab 26c: die Tab-Linien — Saiten, Bundzahlen, der Haken Tab, ohne Buende der Tonname")
{
    Anwendung anwendung;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    const QString datei = QDir(ordner.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(gitarre(), datei));

    InstrumentEditor editor;
    Loop loop = probe(datei);
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString&) {
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    NoteGrid* raster = editor.grid();
    auto* haken = editor.findChild<QCheckBox*>(QStringLiteral("editorTab"));
    REQUIRE(haken != nullptr);
    CHECK_FALSE(haken->isHidden());
    CHECK(haken->isChecked());  // in der Test-Exe merkt der Editor nichts: von sich aus an

    // A: je Saite eine Linie, oben die hoechste; unter der Spur Strum, ueber den Noten
    CHECK(raster->tabAn());
    CHECK(raster->tabTop() == raster->strumTop() + raster->strumHeight());
    CHECK(raster->tabHeight() == 6 * NoteGrid::kTabRow + 2 * NoteGrid::kTabMargin);
    CHECK(raster->gridTop() == raster->tabTop() + raster->tabHeight());
    CHECK(raster->tabLineY(5) < raster->tabLineY(0));  // die hohe e-Saite oben
    for (int stelle = 0; stelle < 6; ++stelle) CHECK(raster->tabStringAt(raster->tabLineY(stelle)) == stelle);
    CHECK(raster->tabStringAt(raster->tabTop() + 1) == -1);  // der Rand
    CHECK(raster->tabStringAt(raster->gridTop() + 1) == -1);
    CHECK(raster->strumAt(QPoint(raster->xFromStep(0) + 4, raster->tabLineY(5))) == -1);

    // B: an jeder Note der Bund — die leeren Saiten 0
    const Pattern& mel = raster->pattern();
    for (int i = 0; i < 4; ++i) CHECK(raster->tabText(i) == QStringLiteral("0"));
    const int g3 = platzVon(mel, 4, 55);
    REQUIRE(g3 >= 0);
    CHECK(raster->tabNoteAt(QPoint(raster->xFromStep(4) + 3, raster->tabLineY(3))) == g3);
    CHECK(raster->tabNoteAt(QPoint(raster->xFromStep(4) + 3, raster->tabLineY(2))) == -1);  // eine andere Saite
    CHECK(raster->tabNoteAt(QPoint(raster->xFromStep(6) + 3, raster->tabLineY(3))) == -1);

    // F: der Haken nimmt die Linien weg, die Noten ruecken hinauf
    const int mitTab = raster->gridTop();
    haken->setChecked(false);
    CHECK(raster->tabHeight() == 0);
    CHECK(raster->gridTop() == mitTab - 6 * NoteGrid::kTabRow - 2 * NoteGrid::kTabMargin);
    CHECK(raster->tabStringAt(raster->strumTop() + raster->strumHeight() + 6) == -1);
    haken->setChecked(true);
    CHECK(raster->gridTop() == mitTab);

    // G: die Hinweiszeile nennt die Bedienung der Linien
    CHECK(editor.findChild<QLabel*>(QStringLiteral("instrumentStringHint"))->text().contains(QStringLiteral("Tab lines")));

    // ohne Buende (S-L9 a): statt der Bundzahl der Tonname
    const QString bundlosDatei = QDir(ordner.path()).filePath(QStringLiteral("fretless.lvinst"));
    REQUIRE(saveInstrument(gitarre(true), bundlosDatei));
    InstrumentEditor bundlos;
    REQUIRE(bundlos.showState(probe(bundlosDatei), QStringLiteral("Mel")));
    CHECK(bundlos.grid()->tabText(platzVon(bundlos.grid()->pattern(), 4, 55)) == toneName(55));

    // ohne Saiten: keine Linien und kein Haken
    InstrumentEditor ohne;
    REQUIRE(ohne.showState(probe(QStringLiteral("piano")), QStringLiteral("Mel")));
    CHECK(ohne.grid()->tabHeight() == 0);
    CHECK(ohne.findChild<QCheckBox*>(QStringLiteral("editorTab"))->isHidden());

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_EDITOR_TAB_BILD"); !ziel.isEmpty())
    {
        // fuers Bild: ein paar Bünde mehr, die Tab-Marke steht auf Schritt 8, D-Saite
        raster->setTabMarker(8, 2);
        taste(*raster, Qt::Key_5, QStringLiteral("5"));
        raster->setTabMarker(10, 3);
        taste(*raster, Qt::Key_7, QStringLiteral("7"));
        raster->setTabMarker(12, 1);
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1280, 760);
        editor.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        raster->showPitch(52);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(ziel));
    }
}

TEST_CASE("Loop Editor Tab 26c: ueber den Editor — Bund tippen (auch zweistellig), auf eine andere Saite ziehen")
{
    Anwendung anwendung;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    const QString datei = QDir(ordner.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(gitarre(), datei));

    InstrumentEditor editor;
    Loop loop = probe(datei);
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    QList<int> angespielt;
    QObject::connect(&editor, &InstrumentEditor::toneRequested, &editor, [&](int hoehe) { angespielt << hoehe; });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    NoteGrid* raster = editor.grid();
    raster->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 500);
    const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };

    // ein Klick auf die D-Saite an Schritt 8: die Tab-Marke, noch keine Note
    klick(*raster, QPoint(raster->xFromStep(8) + 4, raster->tabLineY(2)));
    CHECK(raster->tabStep() == 8);
    CHECK(raster->tabString() == 2);
    CHECK(mel().notes.size() == 4);
    CHECK(gemeldet.isEmpty());

    // „5": eine Note auf der D-Saite, 5. Bund (G3), die Saite steht an der Note (S-M2 a) — im Loop
    taste(*raster, Qt::Key_5, QStringLiteral("5"));
    REQUIRE(gemeldet.size() == 1);
    CHECK(gemeldet.back() == QStringLiteral("Fret 5"));
    int neu = platzVon(mel(), 8, 55);
    REQUIRE(neu >= 0);
    CHECK(mel().notes[static_cast<std::size_t>(neu)].stringIndex == 2);
    CHECK(mel().notes[static_cast<std::size_t>(neu)].length == 1);
    CHECK(raster->tabText(platzVon(raster->pattern(), 8, 55)) == QStringLiteral("5"));

    // „1", „2" kurz hintereinander: erst Bund 1, dann 12 — dieselbe Note, kein zweiter Ton
    taste(*raster, Qt::Key_1, QStringLiteral("1"));
    taste(*raster, Qt::Key_2, QStringLiteral("2"));
    CHECK(gemeldet.mid(1) == QStringList{QStringLiteral("Fret 1"), QStringLiteral("Fret 12")});
    CHECK(mel().notes.size() == 5);
    neu = platzVon(mel(), 8, 62);
    REQUIRE(neu >= 0);
    CHECK(mel().notes[static_cast<std::size_t>(neu)].stringIndex == 2);
    // ausserhalb der Buende: nichts
    raster->setTabMarker(8, 2);
    taste(*raster, Qt::Key_9, QStringLiteral("9"));
    taste(*raster, Qt::Key_9, QStringLiteral("9"));  // 99 gibt es nicht: die zweite 9 beginnt neu
    CHECK(platzVon(mel(), 8, 59) >= 0);

    // ziehen: die Zahl an Schritt 8 von der D- auf die G-Saite — derselbe Ton (B3), dort 4. Bund
    const QPoint zahl(raster->xFromStep(8) + 4, raster->tabLineY(2));
    REQUIRE(raster->tabNoteAt(zahl) >= 0);
    gemeldet.clear();
    maus(*raster, QEvent::MouseButtonPress, zahl, Qt::LeftButton);
    maus(*raster, QEvent::MouseMove, QPoint(zahl.x(), raster->tabLineY(3)), Qt::LeftButton);
    maus(*raster, QEvent::MouseButtonRelease, QPoint(zahl.x(), raster->tabLineY(3)), Qt::NoButton);
    REQUIRE(gemeldet.size() == 1);
    CHECK(gemeldet.back() == QStringLiteral("String 3"));
    neu = platzVon(mel(), 8, 59);
    REQUIRE(neu >= 0);
    CHECK(mel().notes[static_cast<std::size_t>(neu)].stringIndex == 3);
    CHECK(raster->tabText(platzVon(raster->pattern(), 8, 59)) == QStringLiteral("4"));
    CHECK(raster->tabString() == 3);  // die Marke geht mit: eine Zahl aendert jetzt dort den Bund

    // ein Klick auf eine Zahl markiert ihre Note; eine Zahl aendert dann ihren Bund
    const int g3 = platzVon(raster->pattern(), 4, 55);
    klick(*raster, QPoint(raster->xFromStep(4) + 4, raster->tabLineY(3)));
    CHECK(raster->selection() == g3);
    taste(*raster, Qt::Key_2, QStringLiteral("2"));
    CHECK(platzVon(mel(), 4, 57) >= 0);  // G-Saite, 2. Bund: A3
    CHECK(platzVon(mel(), 4, 55) < 0);

    // links der Name der Saite spielt die leere an; Escape nimmt die Tab-Marke weg
    klick(*raster, QPoint(10, raster->tabLineY(0)));
    CHECK(angespielt == QList<int>{40});
    taste(*raster, Qt::Key_Escape);
    CHECK(raster->tabStep() == -1);
    const std::size_t vorher = mel().notes.size();
    taste(*raster, Qt::Key_3, QStringLiteral("3"));  // ohne Marke: nichts
    CHECK(mel().notes.size() == vorher);
}

TEST_CASE("Loop Editor Tab Befund S137: die Hoehe eines Bends verdeckt keine Zahl")
{
    Anwendung anwendung;
    NoteGrid raster;
    raster.setStrings(gitarre().strings);
    // A3 auf der G-Saite (Bund 2), einen Schritt lang, mit Bend full — gleich danach H3 auf der H-Saite
    Note gebogen{0, 1, 57, 1.0, 3};
    gebogen.bend = bendTemplate(BendTemplate::Bend, 2.0);
    Pattern m;
    m.name = QStringLiteral("Mel");
    m.art = PatternKind::Instrument;
    m.bars = 1;
    m.notes = {gebogen, Note{1, 1, 59, 1.0, 4}};
    raster.setPattern(m, 4, 4);
    raster.resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 500);
    REQUIRE(raster.tabText(0) == QStringLiteral("2"));
    REQUIRE(raster.tabText(1) == QStringLiteral("0"));

    // die Hoehe laege auf der Zahl der naechsten Note: sie steht nicht da (der Tooltip nennt sie)
    CHECK(raster.tabBendField(0).isNull());
    // dieselbe Note auf der Saite gleich danach: ebenso
    m.notes[1] = Note{1, 1, 59, 1.0, 3};
    raster.setPattern(m, 4, 4);
    CHECK(raster.tabBendField(0).isNull());
    // mit Platz dahinter steht sie rechts des Pfeils, im Band zur Linie darueber
    m.notes[1] = Note{8, 1, 59, 1.0, 4};
    raster.setPattern(m, 4, 4);
    const QRect feld = raster.tabBendField(0);
    REQUIRE_FALSE(feld.isNull());
    CHECK(feld.left() > raster.xFromStep(0) + 10);
    CHECK(feld.bottom() < raster.tabLineY(3));
    CHECK(feld.top() >= raster.tabLineY(4) - NoteGrid::kTabRow / 2);
    // ohne Bend kein Feld
    CHECK(raster.tabBendField(1).isNull());
}
