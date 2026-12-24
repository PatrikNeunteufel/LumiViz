/**
 ****************************************************************************************
 * @file   test_LoopEditorSaiten.cpp
 * @brief  Saiteninstrumente, Stufe 23f: der Instrument-Editor zeigt die Saiten
 *         (docs/audio/Saiten_Konzept.md §3; Skizze gebilligt, Patrik S133: S-U2 a, S-U2b a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster; das Instrument liegt als Datei in einem
 * Wegwerf-Ordner. Das Menue der Noten faengt `setzeMenueBeobachterFuerTests`.
 * `LUMIVIZ_EDITOR_SAITEN_BILD=<datei.png>` legt ein Bild des Editors ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/StringSets.hpp"
#include "loop/StringRow.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDir>
#include <QLabel>
#include <QMenu>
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

/// Ein Loop mit einem Muster „Mel" fuer dieses Instrument: ein Akkord E2 A2 D3 am Anfang,
/// ein C2 (auf keiner Saite greifbar), ein E3 auf der D-Saite (selbst gesetzt), ein E2 allein.
Loop probe(const QString& instrument)
{
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
    mel.instrument = instrument;
    mel.notes = {Note{0, 4, 40, 1.0, -1}, Note{0, 4, 45, 1.0, -1}, Note{0, 4, 50, 1.0, -1}, Note{4, 2, 36, 1.0, -1},
                 Note{8, 4, 52, 1.0, 2},  Note{12, 2, 40, 1.0, -1}};
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

int slotOf(const Pattern& pattern, int step, int height)
{
    for (std::size_t i = 0; i < pattern.notes.size(); ++i)
        if (pattern.notes[i].step == step && pattern.notes[i].height == height) return static_cast<int>(i);
    return -1;
}

}  // namespace

TEST_CASE("Loop instrument editor strings: String choice; the numbers; pin; out of reach; the menu String")
{
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Instrument guitar;
    guitar.title = QStringLiteral("Nylon");
    guitar.strings = StringSet{{40, 45, 50, 55, 59, 64}, 0, StringChoice::PerSound, 650.0};
    guitar.layers[0].oscillation = Oscillation::String;
    const QString file = QDir(folder.path()).filePath(QStringLiteral("nylon.lvinst"));
    REQUIRE(saveInstrument(guitar, file));

    InstrumentEditor editor;  // nicht gezeigt: kein Fenster
    Loop loop = probe(file);
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
        reported << was;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    NoteGrid* grid = editor.grid();
    auto* choice = editor.findChild<QComboBox*>(QStringLiteral("instrumentStringChoice"));
    auto* hint = editor.findChild<QLabel*>(QStringLiteral("instrumentStringHint"));
    REQUIRE(choice != nullptr);
    REQUIRE(hint != nullptr);

    // A und G: mit Saiten stehen String choice und die Hinweiszeile da
    CHECK_FALSE(choice->isHidden());
    CHECK_FALSE(hint->isHidden());
    CHECK(choice->currentText() == QStringLiteral("Per chord"));
    CHECK(grid->strings().count() == 6);

    // C: die Nummern — gezaehlt wie am Instrument, die hohe E-Saite ist 1 (S-U2b a)
    CHECK(NoteGrid::stringNumber(grid->strings(), 5) == 1);
    CHECK(NoteGrid::stringNumber(grid->strings(), 0) == 6);
    const Pattern& mel = *loop.findPattern(QStringLiteral("Mel"));
    std::vector<Handle> grips = grid->grips();
    REQUIRE(grips.size() == mel.notes.size());
    // der Akkord E2 A2 D3: drei leere Saiten 6, 5, 4
    CHECK(NoteGrid::stringNumber(grid->strings(), grips[static_cast<std::size_t>(slotOf(mel, 0, 40))].stringIndex) == 6);
    CHECK(NoteGrid::stringNumber(grid->strings(), grips[static_cast<std::size_t>(slotOf(mel, 0, 45))].stringIndex) == 5);
    // E: C2 liegt unter der tiefsten Saite — nicht greifbar
    CHECK_FALSE(grips[static_cast<std::size_t>(slotOf(mel, 4, 36))].playable);
    // D: E3 auf der D-Saite (Stelle 2), selbst gesetzt: Saite 4, Bund 2
    const Handle isSet = grips[static_cast<std::size_t>(slotOf(mel, 8, 52))];
    CHECK(isSet.playable);
    CHECK(isSet.stringIndex == 2);
    CHECK(isSet.fret == 2);

    // A: String choice stellt die Regel dieses Musters (mit Undo)
    choice->setCurrentIndex(choice->findData(static_cast<int>(StringChoice::Hand)));
    Q_EMIT choice->activated(choice->currentIndex());
    CHECK(loop.findPattern(QStringLiteral("Mel"))->stringChoice == StringChoice::Hand);
    CHECK(reported.back() == QStringLiteral("Change string choice"));

    // F: das Menue String an der einzelnen E2 (Schritt 12)
    grid->resize(NoteGrid::kKeyboardWidth + 64 * NoteGrid::kStepWidth,
                   NoteGrid::kHeaderHeight + 20 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight);
    grid->showPitch(45);
    grid->mark({NotePlace{12, 40}});
    QStringList entries;
    bool autoChecked = false;
    int locked = 0;
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        auto* stringIndex = menu.findChild<QMenu*>(QStringLiteral("instrumentStringMenu"));
        if (stringIndex == nullptr) return nullptr;
        QAction* choiceE2 = nullptr;
        for (QAction* a : stringIndex->actions())
        {
            entries << a->text();
            if (a->text().startsWith(QStringLiteral("Auto"))) autoChecked = a->isChecked();
            if (!a->isEnabled()) ++locked;
            if (a->text() == QString::fromUtf8("6 · E2")) choiceE2 = a;
        }
        return choiceE2;
    });
    const QPoint onNote(grid->xFromStep(12) + 4, grid->yOfPitch(40) + NoteGrid::kRowHeight / 2);
    QContextMenuEvent right(QContextMenuEvent::Mouse, onNote, grid->mapToGlobal(onNote));
    QCoreApplication::sendEvent(grid, &right);
    lumi::ui::setMenuObserverForTests({});
    MESSAGE("Menu String: " << entries.join(QStringLiteral(" | ")).toStdString());
    REQUIRE(entries.size() == 7);
    CHECK(entries.front() == QStringLiteral("Auto (now 6)"));
    CHECK(autoChecked);
    CHECK(entries[1] == QString::fromUtf8("1 · E4 (not playable)"));
    CHECK(locked == 5);  // E2 geht nur auf der tiefen E-Saite
    // gewaehlt: Saite 6 — die Note traegt sie jetzt selbst
    const auto stringOfE2 = [&] {
        const Pattern& now = *loop.findPattern(QStringLiteral("Mel"));
        return now.notes[static_cast<std::size_t>(slotOf(now, 12, 40))].stringIndex;
    };
    CHECK(stringOfE2() == 0);
    CHECK(reported.back() == QStringLiteral("String 6"));
    // und zurueck auf Auto
    CHECK(grid->setString(-1));
    CHECK(stringOfE2() == -1);

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_SAITEN_BILD"); !target.isEmpty())
    {
        InstrumentEditor shown;
        REQUIRE(shown.showState(probe(file), QStringLiteral("Mel")));
        shown.setAttribute(Qt::WA_DontShowOnScreen);
        shown.resize(1280, 520);
        shown.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        QCoreApplication::processEvents();
        shown.grid()->showPitch(46);
        QCoreApplication::processEvents();
        CHECK(shown.grab().save(target));
    }
}

TEST_CASE("Loop instrument editor strings: without strings everything stays as before — and the row Tuning names the strings")
{
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Instrument piano;
    piano.title = QStringLiteral("Keys");
    const QString file = QDir(folder.path()).filePath(QStringLiteral("keys.lvinst"));
    REQUIRE(saveInstrument(piano, file));

    InstrumentEditor editor;
    REQUIRE(editor.showState(probe(file), QStringLiteral("Mel")));
    CHECK(editor.findChild<QComboBox*>(QStringLiteral("instrumentStringChoice"))->isHidden());
    CHECK(editor.findChild<QLabel*>(QStringLiteral("instrumentStringHint"))->isHidden());
    CHECK_FALSE(editor.grid()->strings().isStringInstrument());
    // im Menue kein String
    NoteGrid* grid = editor.grid();
    grid->resize(NoteGrid::kKeyboardWidth + 64 * NoteGrid::kStepWidth,
                   NoteGrid::kHeaderHeight + 20 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight);
    grid->showPitch(45);
    grid->mark({NotePlace{12, 40}});
    bool hasString = true;
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        hasString = menu.findChild<QMenu*>(QStringLiteral("instrumentStringMenu")) != nullptr;
        return nullptr;
    });
    const QPoint onNote(grid->xFromStep(12) + 4, grid->yOfPitch(40) + NoteGrid::kRowHeight / 2);
    QContextMenuEvent right(QContextMenuEvent::Mouse, onNote, grid->mapToGlobal(onNote));
    QCoreApplication::sendEvent(grid, &right);
    lumi::ui::setMenuObserverForTests({});
    CHECK_FALSE(hasString);
    CHECK_FALSE(grid->setString(0));

    // die Zeile Tuning: jedes Feld nennt seine Nummer, die erste Saite der Liste ist die hoechste Nummer
    StringRow row;
    row.showState(StringSet{{40, 45, 50, 55, 59, 64}, 0, StringChoice::PerSound, 648.0});
    CHECK(row.findChild<ToneField*>(QStringLiteral("creatorString1"))->toolTip().startsWith(QStringLiteral("String 6")));
    CHECK(row.findChild<ToneField*>(QStringLiteral("creatorString6"))->toolTip().startsWith(QStringLiteral("String 1")));
}
