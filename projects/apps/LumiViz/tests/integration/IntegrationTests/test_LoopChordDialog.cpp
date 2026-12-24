/**
 ****************************************************************************************
 * @file   test_LoopChordDialog.cpp
 * @brief  Tabs and chords, stage 26e-3: own chord diagrams — the rules for editing,
 *         the dialog *Edit chord* (S-T11 a I–P) and *New / Edit / Duplicate / Delete* in
 *         the window *Chords* (S-T8 a H) — docs/audio/Saiten_Konzept.md §1
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Own chords in a throwaway folder (`setOwnChordFolderForTests`), own
 * settings (`LumiVizTest` / `LoopAkkordDialog`); menus and dialogs intercepted by the
 * operation helper, no window appears. The rules without a Qt application.
 * `LUMIVIZ_CHORD_EDIT_IMAGE=<datei.png>` stores an image of the dialog.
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

struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    Application()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopAkkordDialog"));
        QSettings().clear();
    }
    ~Application() { QSettings().clear(); }
};

/// Own chords in a throwaway folder, for as long as it lives.
struct Throwaway
{
    QTemporaryDir folder;
    Throwaway() { setOwnChordFolderForTests(folder.path()); }
    ~Throwaway() { setOwnChordFolderForTests(QString()); }
};

StringSet standard()
{
    StringSet s;
    s.openNote = {40, 45, 50, 55, 59, 64};
    return s;
}

Chord emptyChordDiagram()
{
    Chord a;
    a.kind = QStringLiteral("major");
    a.emptyStrings = standard().openNote;
    a.frets.assign(6, -1);
    a.finger.assign(6, 0);
    return a;
}

void click(QWidget* w, QPointF place, Qt::MouseButton key)
{
    QMouseEvent pressure(QEvent::MouseButtonPress, place, w->mapToGlobal(place), key, key, Qt::NoModifier);
    QCoreApplication::sendEvent(w, &pressure);
    QMouseEvent release(QEvent::MouseButtonRelease, place, w->mapToGlobal(place), key, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(w, &release);
}

}  // namespace

TEST_CASE("Loop chord dialog 26e-3: the rules for editing a chord diagram; free names")
{
    Chord a = emptyChordDiagram();
    // one dot per string; the same fret removes it (×), another one moves it
    togglePoint(a, 1, 3);
    CHECK(a.frets == std::vector<int>{-1, 3, -1, -1, -1, -1});
    togglePoint(a, 1, 2);
    CHECK(a.frets[1] == 2);
    togglePoint(a, 1, 2);
    CHECK(a.frets[1] == -1);
    togglePoint(a, 9, 2);           // no string
    togglePoint(a, 1, kFretsMax + 1);  // no fret
    CHECK(a.frets == std::vector<int>(6, -1));
    // above the nut: × ↔ ○, a dot is removed in the process
    toggleOpenString(a, 3);
    CHECK(a.frets[3] == 0);
    toggleOpenString(a, 3);
    CHECK(a.frets[3] == -1);
    togglePoint(a, 3, 4);
    toggleOpenString(a, 3);  // a fretted dot becomes ○
    CHECK(a.frets[3] == 0);
    // the finger only at a fretted position; a new dot loses it
    togglePoint(a, 2, 2);
    setFinger(a, 2, 2);
    CHECK(a.finger[2] == 2);
    setFinger(a, 0, 1);  // the string does not play
    CHECK(a.finger[0] == 0);
    setFinger(a, 2, 7);
    CHECK(a.finger[2] == 4);
    togglePoint(a, 2, 3);
    CHECK(a.finger[2] == 0);

    // a barre: F major from E major — first the shape, then the barre at the 1st fret across all strings
    Chord f = emptyChordDiagram();
    togglePoint(f, 1, 3);
    togglePoint(f, 2, 3);
    togglePoint(f, 3, 2);
    setFinger(f, 1, 3);
    togglePoint(f, 0, 1);
    setBarre(f, 0, 5, 1);
    CHECK(f.frets == std::vector<int>{1, 3, 3, 2, 1, 1});  // those fretted higher stay
    CHECK(f.barre == std::vector<int>{1});
    CHECK(f.finger[0] == 1);
    CHECK(f.finger[5] == 1);
    CHECK(f.finger[1] == 3);
    // if dots of the barre are removed until only one is left, the barre is dropped
    togglePoint(f, 4, 1);
    CHECK(f.barre == std::vector<int>{1});
    togglePoint(f, 5, 1);
    CHECK(f.barre.empty());

    // free names and deleting, in a throwaway folder
    Throwaway throwaway;
    REQUIRE(throwaway.folder.isValid());
    CHECK(freeChordName(QStringLiteral("C/E")) == QStringLiteral("c_e"));
    CHECK(freeChordName(QString()) == QStringLiteral("chord"));
    Chord c = emptyChordDiagram();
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

TEST_CASE("Loop chord dialog 26e-3: the dialog Edit chord — fretboard with the mouse; name; Undo; Save (LUMIVIZ_CHORD_EDIT_IMAGE)")
{
    Application application;
    Throwaway throwaway;
    REQUIRE(throwaway.folder.isValid());
    Strum strum;
    ChordDialog dialog(emptyChordDiagram(), standard(), strum, 4, ChordPlayingStyle::Down);
    CHECK(dialog.windowTitle() == QStringLiteral("New chord — your chords"));
    std::vector<Pattern> heard;
    QObject::connect(&dialog, &ChordDialog::previewRequested, &dialog, [&](const Pattern& m) { heard.push_back(m); });

    // P: without a played string nothing is saved, a hint says why
    CHECK_FALSE(dialog.save());
    CHECK(dialog.hint() == QStringLiteral("Set at least one string to play"));
    CHECK(dialog.result() != QDialog::Accepted);

    // N: with the mouse — x32010
    ChordDiagramInput* fretboard = dialog.input();
    fretboard->resize(220, 260);
    const auto placement = [&] { return fretboard->placement(); };
    click(fretboard, placement().point(1, 3), Qt::LeftButton);
    click(fretboard, placement().point(2, 2), Qt::LeftButton);
    click(fretboard, placement().point(4, 1), Qt::LeftButton);
    click(fretboard, placement().top(3), Qt::LeftButton);
    click(fretboard, placement().top(5), Qt::LeftButton);
    CHECK(dialog.chord().frets == std::vector<int>{-1, 3, 2, 0, 1, 0});
    CHECK(dialog.hint().isEmpty());  // the change removes the hint
    // Right click on a dot: the menu of the fingers
    QStringList entries;
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        for (QAction* a : menu.actions()) entries << a->text();
        return menu.actions().at(3);  // Finger 3
    });
    click(fretboard, placement().point(1, 3), Qt::RightButton);
    lumi::ui::setMenuObserverForTests({});
    CHECK(entries == QStringList{QStringLiteral("No finger"), QStringLiteral("Finger 1"), QStringLiteral("Finger 2"),
                                   QStringLiteral("Finger 3"), QStringLiteral("Finger 4")});
    CHECK(dialog.chord().finger[1] == 3);

    // L: the suggestion, Use name
    REQUIRE(dialog.suggestion().has_value());
    CHECK(*dialog.suggestion() == ChordName{0, QStringLiteral("major"), -1});
    REQUIRE(dialog.applySuggestion());

    // M: preview, the playing style changes in the dialog and is reported
    std::vector<ChordPlayingStyle> selected;
    QObject::connect(&dialog, &ChordDialog::playingStyleSelected, &dialog, [&](ChordPlayingStyle a) { selected.push_back(a); });
    auto* atOnce = dialog.findChild<QToolButton*>(QStringLiteral("chordPlayTogether"));
    REQUIRE(atOnce != nullptr);
    atOnce->click();
    CHECK(selected == std::vector<ChordPlayingStyle>{ChordPlayingStyle::Together});
    REQUIRE(heard.size() == 1);
    CHECK(heard.back().strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Together}});

    // O: undo and redo — the finger, then the last dot
    REQUIRE(dialog.undo());
    CHECK(dialog.chord().finger[1] == 0);
    REQUIRE(dialog.undo());
    CHECK(dialog.chord().frets[5] == -1);
    REQUIRE(dialog.redo());
    REQUIRE(dialog.redo());
    CHECK(dialog.chord().finger[1] == 3);
    CHECK_FALSE(dialog.redo());

    // J: the first fret — a barre dragged at the 5th fret (A shape across two strings)
    dialog.setFirstFret(5);
    CHECK(dialog.firstFret() == 5);
    CHECK(fretboard->fretWindow() == ChordDiagramWindow{5, ChordDialog::kFretsInDialog});
    Chord now = dialog.chord();
    click(fretboard, placement().point(2, 7), Qt::LeftButton);  // the D string to 7
    CHECK(dialog.chord().frets[2] == 7);
    {
        // dragged from the dot at the 7th fret across the G and the B string: a barre at the 7th fret
        const QPointF from = placement().point(2, 7);
        const QPointF to = placement().point(4, 7);
        QMouseEvent pressure(QEvent::MouseButtonPress, from, fretboard->mapToGlobal(from), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(fretboard, &pressure);
        QMouseEvent release(QEvent::MouseButtonRelease, to, fretboard->mapToGlobal(to), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(fretboard, &release);
    }
    CHECK(dialog.chord().frets == std::vector<int>{-1, 3, 7, 7, 7, 0});
    CHECK(dialog.chord().barre == std::vector<int>{7});
    REQUIRE(dialog.undo());
    REQUIRE(dialog.undo());
    CHECK(dialog.chord().frets == now.frets);
    dialog.setFirstFret(1);

    if (const QString target = qEnvironmentVariable("LUMIVIZ_CHORD_EDIT_IMAGE"); !target.isEmpty())
    {
        dialog.setAttribute(Qt::WA_DontShowOnScreen);
        dialog.show();
        QCoreApplication::processEvents();
        CHECK(dialog.grab().save(target));
        MESSAGE("Dialog Edit chord: " << target.toStdString());
        dialog.hide();
    }

    // P: Save writes an own one (title from Use name), the dialog is accepted
    dialog.setDescription(QStringLiteral("My open C"));
    REQUIRE(dialog.save());
    CHECK(dialog.result() == QDialog::Accepted);
    CHECK(dialog.saved() == QStringLiteral("user:c"));
    Chord loaded;
    REQUIRE(getChord(QStringLiteral("user:c"), loaded));
    CHECK(loaded.title == QStringLiteral("C"));
    CHECK(loaded.kind == QStringLiteral("major"));
    CHECK(loaded.description == QStringLiteral("My open C"));
    CHECK(loaded.frets == std::vector<int>{-1, 3, 2, 0, 1, 0});
    CHECK(loaded.finger == std::vector<int>{0, 3, 0, 0, 0, 0});
    CHECK(loaded.origin.isEmpty());
}

TEST_CASE("Loop chord dialog 26e-3: in the window — New; Edit (template and own); Duplicate; Delete")
{
    Application application;
    Throwaway throwaway;
    REQUIRE(throwaway.folder.isValid());
    ChordWindow window;
    Strum strum;
    window.setTarget(QStringLiteral("Mel"), QStringLiteral("Steel"), standard(), strum, 4);
    window.reread();

    // New: the dialog comes up with an empty chord diagram of this tuning
    lumi::ui::setDialogObserverForTests([](QDialog& d) {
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
    REQUIRE(window.fresh());
    CHECK(window.selected() == QStringLiteral("user:c"));
    CHECK(window.folder() == QStringLiteral("own"));
    CHECK(window.treeRows().back() == QStringLiteral("Your chords (1)"));
    CHECK(window.galleryRows() == QStringList{QStringLiteral("[C major · 1]"), QStringLiteral("user:c")});

    // Edit on a template, shifted by two frets: an own copy (user:c_2) in the shifted position
    REQUIRE(window.selectFolder(QStringLiteral("root:0:major")));
    REQUIRE(window.select(QStringLiteral("guitar/c_major_1")));
    REQUIRE(window.shiftFrets(2));
    QString title;
    lumi::ui::setDialogObserverForTests([&](QDialog& d) {
        auto& dialog = dynamic_cast<ChordDialog&>(d);
        title = dialog.windowTitle();
        CHECK(dialog.chord().frets == std::vector<int>{-1, 5, 4, 2, 3, 2});
        REQUIRE(dialog.save());
        return dialog.result();
    });
    REQUIRE(window.edit());
    CHECK(title == QStringLiteral("New chord — your chords"));
    CHECK(window.selected() == QStringLiteral("user:c_2"));
    Chord chordTemplate;
    REQUIRE(getChord(QStringLiteral("guitar/c_major_1"), chordTemplate));
    CHECK(chordTemplate.frets == std::vector<int>{-1, 3, 2, 0, 1, 0});  // the template stays

    // Edit on an own one: it replaces itself, no new one
    lumi::ui::setDialogObserverForTests([&](QDialog& d) {
        auto& dialog = dynamic_cast<ChordDialog&>(d);
        title = dialog.windowTitle();
        dialog.setTitle(QStringLiteral("D shape"));
        REQUIRE(dialog.save());
        return dialog.result();
    });
    REQUIRE(window.edit());
    CHECK(title == QStringLiteral("Edit chord — your chords"));
    CHECK(window.selected() == QStringLiteral("user:c_2"));
    Chord replaced;
    REQUIRE(getChord(QStringLiteral("user:c_2"), replaced));
    CHECK(replaced.title == QStringLiteral("D shape"));
    CHECK(QDir(throwaway.folder.path()).entryList({QStringLiteral("*.lvchord")}).size() == 2);
    // Cancel saves nothing
    lumi::ui::setDialogObserverForTests([](QDialog&) { return static_cast<int>(QDialog::Rejected); });
    CHECK_FALSE(window.edit());
    CHECK_FALSE(window.fresh());

    // Duplicate: without a dialog, Keep both
    REQUIRE(window.select(QStringLiteral("user:c")));
    REQUIRE(window.duplicate());
    CHECK(window.selected() == QStringLiteral("user:c_3"));

    // Delete: only an own one, after confirmation; favorites and recently used lose it
    window.setFavorite(true);
    REQUIRE(window.favorites().contains(QStringLiteral("user:c_3")));
    QString prompt;
    lumi::ui::setDialogObserverForTests([&](QDialog& d) {
        prompt = d.objectName();
        return static_cast<int>(QMessageBox::No);
    });
    CHECK_FALSE(window.deleteSelected());
    CHECK(prompt == QStringLiteral("chordDeleteQuestion"));
    CHECK(QFileInfo::exists(ownChordFile(QStringLiteral("c_3"))));
    lumi::ui::setDialogObserverForTests([](QDialog&) { return static_cast<int>(QMessageBox::Yes); });
    REQUIRE(window.deleteSelected());
    lumi::ui::setDialogObserverForTests({});
    CHECK_FALSE(QFileInfo::exists(ownChordFile(QStringLiteral("c_3"))));
    CHECK_FALSE(window.favorites().contains(QStringLiteral("user:c_3")));
    CHECK(window.treeRows().back() == QStringLiteral("Your chords (2)"));
    REQUIRE(window.select(QStringLiteral("guitar/c_major_1")));
    CHECK_FALSE(window.deleteSelected());  // not a template
}
