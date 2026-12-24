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

struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

Instrument guitar(bool fretless = false)
{
    Instrument i;
    i.title = QStringLiteral("Steel");
    i.strings.openNote = {40, 45, 50, 55, 59, 64};
    i.strings.scaleLengthMm = 645.0;
    i.strings.fretless = fretless;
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

void mouse(QWidget& target, QEvent::Type art, QPoint place, Qt::MouseButtons keys)
{
    QMouseEvent e(art, QPointF(place), QPointF(target.mapToGlobal(place)), Qt::LeftButton, keys, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &e);
}

void click(QWidget& target, QPoint place)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::NoButton);
}

void key(QWidget& target, Qt::Key key, const QString& text = {})
{
    QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, text);
    QCoreApplication::sendEvent(&target, &e);
}

/// Der Platz der Note an diesem Schritt mit dieser Tonhoehe; -1 = keine.
int slotOf(const Pattern& m, int step, int height)
{
    for (std::size_t i = 0; i < m.notes.size(); ++i)
        if (m.notes[i].step == step && m.notes[i].height == height) return static_cast<int>(i);
    return -1;
}

}  // namespace

TEST_CASE("Loop editor tab 26c: the tab lines — strings; fret numbers; the check mark Tab; without frets the tone name")
{
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString file = QDir(folder.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(guitar(), file));

    InstrumentEditor editor;
    Loop loop = probe(file);
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString&) {
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    NoteGrid* grid = editor.grid();
    auto* checkBox = editor.findChild<QCheckBox*>(QStringLiteral("editorTab"));
    REQUIRE(checkBox != nullptr);
    CHECK_FALSE(checkBox->isHidden());
    CHECK(checkBox->isChecked());  // in der Test-Exe merkt der Editor nichts: von sich aus an

    // A: je Saite eine Linie, oben die hoechste; unter der Spur Strum, ueber den Noten
    CHECK(grid->tabAn());
    CHECK(grid->tabTop() == grid->strumTop() + grid->strumHeight());
    CHECK(grid->tabHeight() == 6 * NoteGrid::kTabRow + 2 * NoteGrid::kTabMargin);
    CHECK(grid->gridTop() == grid->tabTop() + grid->tabHeight());
    CHECK(grid->tabLineY(5) < grid->tabLineY(0));  // die hohe e-Saite oben
    for (int position = 0; position < 6; ++position) CHECK(grid->tabStringAt(grid->tabLineY(position)) == position);
    CHECK(grid->tabStringAt(grid->tabTop() + 1) == -1);  // der Rand
    CHECK(grid->tabStringAt(grid->gridTop() + 1) == -1);
    CHECK(grid->strumAt(QPoint(grid->xFromStep(0) + 4, grid->tabLineY(5))) == -1);

    // B: an jeder Note der Bund — die leeren Saiten 0
    const Pattern& mel = grid->pattern();
    for (int i = 0; i < 4; ++i) CHECK(grid->tabText(i) == QStringLiteral("0"));
    const int g3 = slotOf(mel, 4, 55);
    REQUIRE(g3 >= 0);
    CHECK(grid->tabNoteAt(QPoint(grid->xFromStep(4) + 3, grid->tabLineY(3))) == g3);
    CHECK(grid->tabNoteAt(QPoint(grid->xFromStep(4) + 3, grid->tabLineY(2))) == -1);  // eine andere Saite
    CHECK(grid->tabNoteAt(QPoint(grid->xFromStep(6) + 3, grid->tabLineY(3))) == -1);

    // F: der Haken nimmt die Linien weg, die Noten ruecken hinauf
    const int withTab = grid->gridTop();
    checkBox->setChecked(false);
    CHECK(grid->tabHeight() == 0);
    CHECK(grid->gridTop() == withTab - 6 * NoteGrid::kTabRow - 2 * NoteGrid::kTabMargin);
    CHECK(grid->tabStringAt(grid->strumTop() + grid->strumHeight() + 6) == -1);
    checkBox->setChecked(true);
    CHECK(grid->gridTop() == withTab);

    // G: die Hinweiszeile nennt die Bedienung der Linien
    CHECK(editor.findChild<QLabel*>(QStringLiteral("instrumentStringHint"))->text().contains(QStringLiteral("Tab lines")));

    // ohne Buende (S-L9 a): statt der Bundzahl der Tonname
    const QString fretlessFile = QDir(folder.path()).filePath(QStringLiteral("fretless.lvinst"));
    REQUIRE(saveInstrument(guitar(true), fretlessFile));
    InstrumentEditor fretless;
    REQUIRE(fretless.showState(probe(fretlessFile), QStringLiteral("Mel")));
    CHECK(fretless.grid()->tabText(slotOf(fretless.grid()->pattern(), 4, 55)) == toneName(55));

    // ohne Saiten: keine Linien und kein Haken
    InstrumentEditor without;
    REQUIRE(without.showState(probe(QStringLiteral("piano")), QStringLiteral("Mel")));
    CHECK(without.grid()->tabHeight() == 0);
    CHECK(without.findChild<QCheckBox*>(QStringLiteral("editorTab"))->isHidden());

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_TAB_BILD"); !target.isEmpty())
    {
        // fuers Bild: ein paar Bünde mehr, die Tab-Marke steht auf Schritt 8, D-Saite
        grid->setTabMarker(8, 2);
        key(*grid, Qt::Key_5, QStringLiteral("5"));
        grid->setTabMarker(10, 3);
        key(*grid, Qt::Key_7, QStringLiteral("7"));
        grid->setTabMarker(12, 1);
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1280, 760);
        editor.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        grid->showPitch(52);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(target));
    }
}

TEST_CASE("Loop editor tab 26c: through the editor — type a fret (two digits too); drag onto another string")
{
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString file = QDir(folder.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(guitar(), file));

    InstrumentEditor editor;
    Loop loop = probe(file);
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
        reported << was;
        loop = fresh;
        editor.setLoop(loop);
    });
    QList<int> auditioned;
    QObject::connect(&editor, &InstrumentEditor::toneRequested, &editor, [&](int height) { auditioned << height; });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    NoteGrid* grid = editor.grid();
    grid->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 500);
    const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };

    // ein Klick auf die D-Saite an Schritt 8: die Tab-Marke, noch keine Note
    click(*grid, QPoint(grid->xFromStep(8) + 4, grid->tabLineY(2)));
    CHECK(grid->tabStep() == 8);
    CHECK(grid->tabString() == 2);
    CHECK(mel().notes.size() == 4);
    CHECK(reported.isEmpty());

    // „5": eine Note auf der D-Saite, 5. Bund (G3), die Saite steht an der Note (S-M2 a) — im Loop
    key(*grid, Qt::Key_5, QStringLiteral("5"));
    REQUIRE(reported.size() == 1);
    CHECK(reported.back() == QStringLiteral("Fret 5"));
    int fresh = slotOf(mel(), 8, 55);
    REQUIRE(fresh >= 0);
    CHECK(mel().notes[static_cast<std::size_t>(fresh)].stringIndex == 2);
    CHECK(mel().notes[static_cast<std::size_t>(fresh)].length == 1);
    CHECK(grid->tabText(slotOf(grid->pattern(), 8, 55)) == QStringLiteral("5"));

    // „1", „2" kurz hintereinander: erst Bund 1, dann 12 — dieselbe Note, kein zweiter Ton
    key(*grid, Qt::Key_1, QStringLiteral("1"));
    key(*grid, Qt::Key_2, QStringLiteral("2"));
    CHECK(reported.mid(1) == QStringList{QStringLiteral("Fret 1"), QStringLiteral("Fret 12")});
    CHECK(mel().notes.size() == 5);
    fresh = slotOf(mel(), 8, 62);
    REQUIRE(fresh >= 0);
    CHECK(mel().notes[static_cast<std::size_t>(fresh)].stringIndex == 2);
    // ausserhalb der Buende: nichts
    grid->setTabMarker(8, 2);
    key(*grid, Qt::Key_9, QStringLiteral("9"));
    key(*grid, Qt::Key_9, QStringLiteral("9"));  // 99 gibt es nicht: die zweite 9 beginnt neu
    CHECK(slotOf(mel(), 8, 59) >= 0);

    // ziehen: die Zahl an Schritt 8 von der D- auf die G-Saite — derselbe Ton (B3), dort 4. Bund
    const QPoint number(grid->xFromStep(8) + 4, grid->tabLineY(2));
    REQUIRE(grid->tabNoteAt(number) >= 0);
    reported.clear();
    mouse(*grid, QEvent::MouseButtonPress, number, Qt::LeftButton);
    mouse(*grid, QEvent::MouseMove, QPoint(number.x(), grid->tabLineY(3)), Qt::LeftButton);
    mouse(*grid, QEvent::MouseButtonRelease, QPoint(number.x(), grid->tabLineY(3)), Qt::NoButton);
    REQUIRE(reported.size() == 1);
    CHECK(reported.back() == QStringLiteral("String 3"));
    fresh = slotOf(mel(), 8, 59);
    REQUIRE(fresh >= 0);
    CHECK(mel().notes[static_cast<std::size_t>(fresh)].stringIndex == 3);
    CHECK(grid->tabText(slotOf(grid->pattern(), 8, 59)) == QStringLiteral("4"));
    CHECK(grid->tabString() == 3);  // die Marke geht mit: eine Zahl aendert jetzt dort den Bund

    // ein Klick auf eine Zahl markiert ihre Note; eine Zahl aendert dann ihren Bund
    const int g3 = slotOf(grid->pattern(), 4, 55);
    click(*grid, QPoint(grid->xFromStep(4) + 4, grid->tabLineY(3)));
    CHECK(grid->selection() == g3);
    key(*grid, Qt::Key_2, QStringLiteral("2"));
    CHECK(slotOf(mel(), 4, 57) >= 0);  // G-Saite, 2. Bund: A3
    CHECK(slotOf(mel(), 4, 55) < 0);

    // links der Name der Saite spielt die leere an; Escape nimmt die Tab-Marke weg
    click(*grid, QPoint(10, grid->tabLineY(0)));
    CHECK(auditioned == QList<int>{40});
    key(*grid, Qt::Key_Escape);
    CHECK(grid->tabStep() == -1);
    const std::size_t previous = mel().notes.size();
    key(*grid, Qt::Key_3, QStringLiteral("3"));  // ohne Marke: nichts
    CHECK(mel().notes.size() == previous);
}

TEST_CASE("Loop editor tab finding S137: the height of a bend covers no number")
{
    Application application;
    NoteGrid grid;
    grid.setStrings(guitar().strings);
    // A3 auf der G-Saite (Bund 2), einen Schritt lang, mit Bend full — gleich danach H3 auf der H-Saite
    Note bent{0, 1, 57, 1.0, 3};
    bent.bend = bendTemplate(BendTemplate::Bend, 2.0);
    Pattern m;
    m.name = QStringLiteral("Mel");
    m.art = PatternKind::Instrument;
    m.bars = 1;
    m.notes = {bent, Note{1, 1, 59, 1.0, 4}};
    grid.setPattern(m, 4, 4);
    grid.resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 500);
    REQUIRE(grid.tabText(0) == QStringLiteral("2"));
    REQUIRE(grid.tabText(1) == QStringLiteral("0"));

    // die Hoehe laege auf der Zahl der naechsten Note: sie steht nicht da (der Tooltip nennt sie)
    CHECK(grid.tabBendField(0).isNull());
    // dieselbe Note auf der Saite gleich danach: ebenso
    m.notes[1] = Note{1, 1, 59, 1.0, 3};
    grid.setPattern(m, 4, 4);
    CHECK(grid.tabBendField(0).isNull());
    // mit Platz dahinter steht sie rechts des Pfeils, im Band zur Linie darueber
    m.notes[1] = Note{8, 1, 59, 1.0, 4};
    grid.setPattern(m, 4, 4);
    const QRect field = grid.tabBendField(0);
    REQUIRE_FALSE(field.isNull());
    CHECK(field.left() > grid.xFromStep(0) + 10);
    CHECK(field.bottom() < grid.tabLineY(3));
    CHECK(field.top() >= grid.tabLineY(4) - NoteGrid::kTabRow / 2);
    // ohne Bend kein Feld
    CHECK(grid.tabBendField(1).isNull());
}
