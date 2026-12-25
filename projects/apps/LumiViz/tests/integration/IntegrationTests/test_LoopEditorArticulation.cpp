/**
 ****************************************************************************************
 * @file   test_LoopEditorArticulation.cpp
 * @brief  Articulations, stage 24e: the instrument editor shows strum and articulations
 *         (docs/audio/Saiten_Konzept.md §3 S-W5 a, S-W13 a; sketch approved, Patrik S134)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound and without a shown window; the instruments are files in a
 * throwaway folder. `LUMIVIZ_EDITOR_STRUM_IMAGE=<datei.png>` stores an image of the editor.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Editing.hpp"  // patternIn
#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/StringSets.hpp"
#include "loop/Articulation.hpp"
#include "loop/StrumRow.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QTemporaryDir>

#include <optional>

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

/// A guitar with its own strum default (Spread 12 ms, the first position Up)
/// and *Follow hand* as String choice.
Instrument guitar()
{
    Instrument i;
    i.title = QStringLiteral("Steel");
    i.strings.openNote = {40, 45, 50, 55, 59, 64};
    i.strings.choice = StringChoice::Hand;
    i.strings.scaleLengthMm = 645.0;
    i.strings.strum.spreadMs = 12.0;
    i.strings.strum.hand = {Direction::Up};
    i.layers[0].oscillation = Oscillation::String;
    return i;
}

/// A loop in 3/4 with a pattern "Mel" for this instrument: a chord E2 A2 D3
/// at the start, an E2 alone on step 4.
Loop probe(const QString& instrument)
{
    Loop loop;
    loop.beatsPerBar = 3;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.kind = PatternKind::Instrument;
    mel.instrument = instrument;
    mel.notes = {Note{0, 4, 40, 1.0, -1}, Note{0, 4, 45, 1.0, -1}, Note{0, 4, 50, 1.0, -1}, Note{4, 2, 40, 1.0, -1}};
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_CASE("Loop instrument editor articulation: S-W13 a — defaults when the instrument changes; per field")
{
    const StringSet without;
    const StringSet steel = guitar().strings;
    StringSet nylon = steel;
    nylon.choice = StringChoice::PerSound;
    nylon.strum.spreadMs = 6.0;
    nylon.strum.hand = {};

    // a new base (without strings, empty defaults) becomes a guitar with its defaults
    Pattern m;
    switchDefaults(m, without, steel);
    CHECK(m.stringChoice == StringChoice::Hand);
    CHECK(m.strum == steel.strum);
    // to a different string instrument: the pattern carries the defaults of Steel — it follows
    switchDefaults(m, steel, nylon);
    CHECK(m.stringChoice == StringChoice::PerSound);
    CHECK(m.strum == nylon.strum);

    // what was changed at the pattern stays — each field on its own
    Pattern own;
    applyDefaults(own, steel);
    own.strum.spreadMs = 30.0;  // only Strum changed
    switchDefaults(own, steel, nylon);
    CHECK(own.strum.spreadMs == 30.0);
    CHECK(own.strum.hand == steel.strum.hand);
    CHECK(own.stringChoice == StringChoice::PerSound);  // String choice carried the default: follows

    // across an instrument without strings: the own setting stays,
    // the default becomes the empty one and then that of the next guitar
    switchDefaults(own, nylon, without);
    CHECK(own.strum.spreadMs == 30.0);
    CHECK(own.stringChoice == without.choice);
    switchDefaults(own, without, steel);
    CHECK(own.strum.spreadMs == 30.0);
    CHECK(own.stringChoice == StringChoice::Hand);

    // strokes stay
    Pattern withEntry;
    withEntry.notes = {Note{0, 4, 40, 1.0, -1}};
    withEntry.strokes = {Stroke{0, StrokeKind::Up, -1.0}};
    switchDefaults(withEntry, without, steel);
    CHECK(withEntry.strokes.size() == 1);
}

TEST_CASE("Loop instrument editor articulation: I and K — offset of the chord notes; shortcuts of the articulations")
{
    Application application;
    // K: the abbreviations, in a fixed order
    CHECK(NoteGrid::articulationAbbreviation(0).isEmpty());
    CHECK(NoteGrid::articulationAbbreviation(kPalmMute) == QStringLiteral("PM"));
    CHECK(NoteGrid::articulationAbbreviation(kHarmonic | kPalmMute) == QString::fromUtf8("PM ◇"));
    CHECK(NoteGrid::articulationAbbreviation(kAllArticulations) == QString::fromUtf8("PM LR T ◇ Gr ↘ ↗"));  // since 34m-8 growl, fall, doit

    // I: 4/4, four steps per beat; Strum of the guitar without the Up position: ↓ ↑ ↓ ↑ in eighths, 8 ms
    StringSet strings = guitar().strings;
    strings.strum = Strum{};
    Pattern mel;
    mel.kind = PatternKind::Instrument;
    applyDefaults(mel, strings);
    // a chord E2 A2 D3 on step 0 (Down), the same on step 2 (Up), an E2 alone on 4
    mel.notes = {Note{0, 2, 40, 1.0, -1}, Note{0, 2, 45, 1.0, -1}, Note{0, 2, 50, 1.0, -1},
                 Note{2, 2, 40, 1.0, -1}, Note{2, 2, 45, 1.0, -1}, Note{2, 2, 50, 1.0, -1},
                 Note{4, 2, 40, 1.0, -1, kPalmMute}};
    NoteGrid grid;
    grid.setStrings(strings);
    grid.setTempo(120.0);
    grid.setPattern(mel, 4, 4);
    const std::vector<StrokePlan> plan = grid.strokes();
    REQUIRE(plan.size() == 7);
    // Down: the low string first, 8 ms per string
    CHECK(plan[0].direction == Direction::Down);
    CHECK(plan[0].offsetMs == doctest::Approx(0.0));
    CHECK(plan[1].offsetMs == doctest::Approx(8.0));
    CHECK(plan[2].offsetMs == doctest::Approx(16.0));
    // Up: the high one first
    CHECK(plan[3].direction == Direction::Up);
    CHECK(plan[5].offsetMs == doctest::Approx(0.0));
    CHECK(plan[3].offsetMs == doctest::Approx(16.0));
    // a step lasts 125 ms at 120 bpm and is kStepWidth wide: 8 ms are one pixel
    CHECK(grid.offsetPixels(125.0) == NoteGrid::kStepWidth);
    CHECK(grid.offsetPixels(8.0) == 1);
    CHECK(grid.offsetPixels(16.0) == 2);
    grid.setTempo(60.0);
    CHECK(grid.offsetPixels(16.0) == 1);

    // without strings: nothing shifted
    grid.setStrings(StringSet{});
    for (const StrokePlan& a : grid.strokes()) CHECK(a.offsetMs == 0.0);

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_STRUM_IMAGE"); !target.isEmpty())
    {
        // an image of the grid alone, large enough for the few pixels of the offset: slow, Spread 30 ms
        NoteGrid large;
        StringSet wide = strings;
        wide.strum.spreadMs = 30.0;
        Pattern image = mel;
        applyDefaults(image, wide);
        image.notes.push_back(Note{8, 4, 52, 1.0, -1, kLetRing | kHarmonic});
        image.notes.push_back(Note{12, 4, 57, 1.0, -1, kTapping});
        large.setStrings(wide);
        large.setTempo(80.0);
        large.setPattern(image, 4, 4);
        large.resize(NoteGrid::kKeyboardWidth + 18 * NoteGrid::kStepWidth,
                     NoteGrid::kHeaderHeight + 24 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight);
        large.showPitch(48);
        QString file = target;
        file.replace(QStringLiteral(".png"), QStringLiteral("_raster.png"));
        CHECK(large.grab().save(file));
    }
}

TEST_CASE("Loop instrument editor articulation: J — the lane Strum at the top; a click moves the stroke on (S-W14 a; S-W15 a)")
{
    Application application;
    StringSet strings = guitar().strings;
    strings.strum = Strum{};
    Pattern mel;
    mel.kind = PatternKind::Instrument;
    applyDefaults(mel, strings);
    // chords on step 0 (hand: Down) and 2 (hand: Up), an E2 alone on 4
    mel.notes = {Note{0, 2, 40, 1.0, -1}, Note{0, 2, 45, 1.0, -1}, Note{0, 2, 50, 1.0, -1},
                 Note{2, 2, 40, 1.0, -1}, Note{2, 2, 45, 1.0, -1}, Note{2, 2, 50, 1.0, -1}, Note{4, 2, 40, 1.0, -1}};

    NoteGrid grid;
    grid.setPattern(mel, 4, 4);
    grid.resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth,
                  NoteGrid::kHeaderHeight + 20 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight +
                      NoteGrid::kStrumHeight);
    // without strings the lane does not exist: the notes start below the row of the bars
    CHECK(grid.strumHeight() == 0);
    CHECK(grid.gridTop() == NoteGrid::kHeaderHeight);
    const int c8WithoutLane = grid.yOfPitch(kPitchMax);
    CHECK_FALSE(grid.toggleStroke(0));
    grid.setStrings(strings);
    // S-W14 a: the lane lies between the row of the bars and the notes, Note vol. stays at the bottom;
    // since stage 26c (S-T5 a) the tab lines follow it, six strings
    CHECK(grid.strumHeight() == NoteGrid::kStrumHeight);
    CHECK(grid.strumTop() == NoteGrid::kHeaderHeight);
    CHECK(grid.tabTop() == NoteGrid::kHeaderHeight + NoteGrid::kStrumHeight);
    CHECK(grid.tabHeight() == 6 * NoteGrid::kTabRow + 2 * NoteGrid::kTabMargin);
    CHECK(grid.gridTop() == NoteGrid::kHeaderHeight + NoteGrid::kStrumHeight + grid.tabHeight());
    CHECK(grid.yOfPitch(kPitchMax) == c8WithoutLane + NoteGrid::kStrumHeight + grid.tabHeight());
    CHECK(grid.loudnessTop() == grid.height() - NoteGrid::kLoudnessHeight);
    CHECK(grid.pitchAt(grid.strumTop() + 3) == -1);
    CHECK(grid.pitchAt(grid.gridTop()) >= kPitchMin);

    QStringList reported;
    QObject::connect(&grid, &NoteGrid::changed, &grid,
                     [&](const Pattern&, const QString& what) { reported << what; });
    // an empty step: nothing
    CHECK_FALSE(grid.toggleStroke(1));
    CHECK(reported.isEmpty());
    // S-W15 a: a single note cycles Follow hand → Down → Up → Follow hand, without Together
    CHECK(grid.strokes()[6].direction == Direction::Down);  // position 2 of the hand: Down
    REQUIRE(grid.toggleStroke(4));
    CHECK(strokeAt(grid.pattern(), 4)->kind == StrokeKind::Down);
    REQUIRE(grid.toggleStroke(4));
    CHECK(strokeAt(grid.pattern(), 4)->kind == StrokeKind::Up);
    CHECK(grid.strokes()[6].direction == Direction::Up);
    REQUIRE(grid.toggleStroke(4));
    CHECK(strokeAt(grid.pattern(), 4) == nullptr);
    CHECK(reported == QStringList{QStringLiteral("Strum: Down"), QStringLiteral("Strum: Up"),
                                  QStringLiteral("Strum: Follow hand")});
    reported.clear();

    // Follow hand → Down → Up → Together → Follow hand
    const auto kind = [&](int step) -> std::optional<StrokeKind> {
        const Stroke* a = strokeAt(grid.pattern(), step);
        return a != nullptr ? std::optional<StrokeKind>(a->kind) : std::nullopt;
    };
    CHECK_FALSE(kind(2).has_value());
    CHECK(grid.strokes()[3].direction == Direction::Up);
    REQUIRE(grid.toggleStroke(2));
    CHECK(kind(2) == StrokeKind::Down);
    REQUIRE(reported.size() == 1);
    CHECK(reported.back() == QStringLiteral("Strum: Down"));
    CHECK(grid.strokes()[3].direction == Direction::Down);  // the planning follows the entry
    REQUIRE(grid.toggleStroke(2));
    CHECK(kind(2) == StrokeKind::Up);
    REQUIRE(grid.toggleStroke(2));
    CHECK(kind(2) == StrokeKind::Together);
    for (const int slot : {3, 4, 5}) CHECK(grid.strokes()[static_cast<std::size_t>(slot)].offsetMs == 0.0);
    REQUIRE(grid.toggleStroke(2));
    CHECK_FALSE(kind(2).has_value());
    CHECK(grid.pattern().strokes.empty());
    CHECK(reported.back() == QStringLiteral("Strum: Follow hand"));

    // an own Spread stays when cycling
    Pattern withSpread = grid.pattern();
    setStroke(withSpread, Stroke{0, StrokeKind::Hand, 25.0});
    grid.setPattern(withSpread, 4, 4);
    REQUIRE(grid.toggleStroke(0));
    REQUIRE(strokeAt(grid.pattern(), 0) != nullptr);
    CHECK(strokeAt(grid.pattern(), 0)->kind == StrokeKind::Down);
    CHECK(strokeAt(grid.pattern(), 0)->spreadMs == 25.0);

    // with the mouse: a click into the lane at step 2 (at the top, below the row of the bars)
    const int previous = static_cast<int>(reported.size());
    const int playheadBefore = grid.playhead();
    const QPoint inLane(grid.xFromStep(2) + NoteGrid::kStepWidth / 2, grid.strumTop() + 8);
    QMouseEvent pressure(QEvent::MouseButtonPress, inLane, grid.mapToGlobal(inLane), Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
    QCoreApplication::sendEvent(&grid, &pressure);
    QMouseEvent release(QEvent::MouseButtonRelease, inLane, grid.mapToGlobal(inLane), Qt::LeftButton, Qt::NoButton,
                    Qt::NoModifier);
    QCoreApplication::sendEvent(&grid, &release);
    CHECK(static_cast<int>(reported.size()) == previous + 1);
    CHECK(kind(2) == StrokeKind::Down);
    CHECK(grid.pattern().notes.size() == 7);         // no note set
    CHECK(grid.playhead() == playheadBefore);    // and the playhead not moved

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_STRUM_IMAGE"); !target.isEmpty())
    {
        // for the image: the single E2 tapped — "T" is shown there
        Pattern tapped = grid.pattern();
        tapped.notes[6].articulations = kTapping;
        grid.setPattern(tapped, 4, 4);
        grid.showPitch(46);
        QString file = target;
        file.replace(QStringLiteral(".png"), QStringLiteral("_spur.png"));
        CHECK(grid.grab().save(file));
    }
}

TEST_CASE("Loop instrument editor articulation: J and L through the editor — the strokes arrive in the loop")
{
    // as in the program: the grid reports, the editor builds the new version of the loop,
    // the panel returns it with setLoop (S135: the editor took over only the notes)
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Instrument steel = guitar();
    steel.strings.strum = Strum{};
    const QString file = QDir(folder.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(steel, file));

    InstrumentEditor editor;
    Loop loop = probe(file);  // 3/4: a chord on 0, an E2 alone on 4
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
        reported << what;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    NoteGrid* grid = editor.grid();
    grid->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth,
                   NoteGrid::kHeaderHeight + NoteGrid::kStrumHeight + grid->tabHeight() + 20 * NoteGrid::kRowHeight +
                       NoteGrid::kLoudnessHeight);
    grid->showPitch(45);
    const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };

    // the cursor finds the lane: at a step with a note, not at an empty one
    const QPoint inLane(grid->xFromStep(0) + NoteGrid::kStepWidth / 2, grid->strumTop() + 8);
    CHECK(grid->strumAt(inLane) == 0);
    CHECK(grid->strumAt(QPoint(grid->xFromStep(1) + 4, grid->strumTop() + 8)) == -1);
    CHECK(grid->strumAt(QPoint(grid->xFromStep(0) + 4, grid->gridTop() + 2)) == -1);

    // J: a click into the lane — the entry is then in the loop
    QMouseEvent pressure(QEvent::MouseButtonPress, inLane, grid->mapToGlobal(inLane), Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
    QCoreApplication::sendEvent(grid, &pressure);
    QMouseEvent release(QEvent::MouseButtonRelease, inLane, grid->mapToGlobal(inLane), Qt::LeftButton, Qt::NoButton,
                    Qt::NoModifier);
    QCoreApplication::sendEvent(grid, &release);
    REQUIRE(reported.size() == 1);
    CHECK(reported.back() == QStringLiteral("Strum: Down"));
    REQUIRE(strokeAt(mel(), 0) != nullptr);
    CHECK(strokeAt(mel(), 0)->kind == StrokeKind::Down);
    CHECK(strokeAt(grid->pattern(), 0) != nullptr);  // and the grid keeps showing it

    // L: the menu Strum at the single E2
    grid->mark({NotePlace{4, 40}});
    REQUIRE(grid->setStrokeKind(StrokeKind::Up));
    REQUIRE(strokeAt(mel(), 4) != nullptr);
    CHECK(strokeAt(mel(), 4)->kind == StrokeKind::Up);

    // the entry moves along when the note goes (24a, S-W4 a)
    REQUIRE(grid->shift(2, 0));
    CHECK(strokeAt(mel(), 4) == nullptr);
    REQUIRE(strokeAt(mel(), 6) != nullptr);
    CHECK(strokeAt(mel(), 6)->kind == StrokeKind::Up);
    CHECK(strokeAt(mel(), 0) != nullptr);  // the other one stays
}

TEST_CASE("Loop instrument editor articulation: L and M — the menu Strum; the check marks of the articulations; the hint row")
{
    Application application;
    StringSet strings = guitar().strings;
    strings.strum = Strum{};
    Pattern mel;
    mel.kind = PatternKind::Instrument;
    applyDefaults(mel, strings);
    mel.notes = {Note{0, 2, 40, 1.0, -1}, Note{0, 2, 45, 1.0, -1}, Note{0, 2, 50, 1.0, -1},
                 Note{2, 2, 40, 1.0, -1}, Note{2, 2, 45, 1.0, -1}, Note{2, 2, 50, 1.0, -1}, Note{4, 2, 40, 1.0, -1}};
    NoteGrid grid;
    grid.setStrings(strings);
    grid.setPattern(mel, 4, 4);
    grid.resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth,
                  NoteGrid::kHeaderHeight + 20 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight +
                      NoteGrid::kStrumHeight + grid.tabHeight());
    grid.showPitch(45);
    QStringList reported;
    QObject::connect(&grid, &NoteGrid::changed, &grid,
                     [&](const Pattern&, const QString& what) { reported << what; });

    // nothing marked: nothing to do
    CHECK_FALSE(grid.setStrokeKind(StrokeKind::Up));
    CHECK_FALSE(grid.toggleArticulation(kPalmMute));

    // marked: a note of the first chord and the single E2 — two steps
    grid.mark({NotePlace{0, 45}, NotePlace{4, 40}});
    REQUIRE(grid.setStrokeKind(StrokeKind::Up));
    CHECK(reported.back() == QStringLiteral("Strum: Up"));
    REQUIRE(strokeAt(grid.pattern(), 0) != nullptr);
    CHECK(strokeAt(grid.pattern(), 0)->kind == StrokeKind::Up);
    REQUIRE(strokeAt(grid.pattern(), 4) != nullptr);  // the single note too: this is how a melody gets its direction
    CHECK(strokeAt(grid.pattern(), 2) == nullptr);
    // Spread: the kind stays; −1 = like the pattern
    REQUIRE(grid.setStrokeSpread(30.0));
    CHECK(strokeAt(grid.pattern(), 0)->spreadMs == 30.0);
    CHECK(strokeAt(grid.pattern(), 0)->kind == StrokeKind::Up);
    CHECK(reported.back() == QStringLiteral("Spread: 30 ms"));
    CHECK(grid.strokes()[2].offsetMs == doctest::Approx(0.0));  // Up: D3 first
    CHECK(grid.strokes()[0].offsetMs == doctest::Approx(60.0));

    // the check boxes: all marked ones get Palm mute, the second time it goes away
    REQUIRE(grid.toggleArticulation(kPalmMute));
    CHECK(reported.back() == QStringLiteral("Palm mute on"));
    CHECK(grid.pattern().notes[1].articulations == kPalmMute);
    CHECK(grid.pattern().notes[6].articulations == kPalmMute);
    CHECK(grid.pattern().notes[0].articulations == 0);  // not marked
    REQUIRE(grid.toggleArticulation(kPalmMute));
    CHECK(reported.back() == QStringLiteral("Palm mute off"));
    CHECK(grid.pattern().notes[1].articulations == 0);

    // with the menu: Together from the submenu Strum, then the check box Harmonic
    QStringList strumEntries;
    QStringList checkBox;
    const auto rightClick = [&] {
        const QPoint onNote(grid.xFromStep(4) + 6, grid.yOfPitch(40) + NoteGrid::kRowHeight / 2);
        QContextMenuEvent right(QContextMenuEvent::Mouse, onNote, grid.mapToGlobal(onNote));
        QCoreApplication::sendEvent(&grid, &right);
    };
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        auto* strum = menu.findChild<QMenu*>(QStringLiteral("instrumentStrumMenu"));
        REQUIRE(strum != nullptr);
        QAction* together = nullptr;
        for (QAction* a : strum->actions())
        {
            if (a->isSeparator()) continue;
            strumEntries << a->text() + (a->isChecked() ? QStringLiteral(" [x]") : QString());
            if (a->text() == QStringLiteral("Together")) together = a;
        }
        for (QAction* a : menu.actions())
            if (a->isCheckable()) checkBox << a->text();
        return together;
    });
    rightClick();
    MESSAGE("Menu Strum: " << strumEntries.join(QStringLiteral(" | ")).toStdString());
    CHECK(strumEntries == QStringList{QStringLiteral("Follow hand"), QStringLiteral("Down"), QStringLiteral("Up [x]"),
                                        QStringLiteral("Together"), QStringLiteral("Spread... (30 ms)")});
    // since stage 26d (S-L3 a E) Legato and Slide below
    CHECK(checkBox == QStringList{QStringLiteral("Palm mute"), QStringLiteral("Let ring"), QStringLiteral("Tapping"),
                               QStringLiteral("Harmonic"), QStringLiteral("Legato (hammer-on / pull-off)"),
                               QStringLiteral("Slide")});
    CHECK(strokeAt(grid.pattern(), 0)->kind == StrokeKind::Together);
    CHECK(strokeAt(grid.pattern(), 0)->spreadMs == 30.0);
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        for (QAction* a : menu.actions())
            if (a->text() == QStringLiteral("Harmonic")) return a;
        return nullptr;
    });
    rightClick();
    CHECK(reported.back() == QStringLiteral("Harmonic on"));
    CHECK(grid.pattern().notes[6].articulations == kHarmonic);

    // Spread... through the dialog: back to "like the pattern"
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        for (QAction* a : menu.findChild<QMenu*>(QStringLiteral("instrumentStrumMenu"))->actions())
            if (a->text().startsWith(QStringLiteral("Spread"))) return a;
        return nullptr;
    });
    lumi::ui::setDialogObserverForTests([&](QDialog& dialog) {
        CHECK(dialog.objectName() == QStringLiteral("strumSpreadQuestion"));
        auto* valueBox = dialog.findChild<QDoubleSpinBox*>(QStringLiteral("strumSpreadValue"));
        REQUIRE(valueBox != nullptr);
        CHECK(valueBox->value() == 30.0);
        valueBox->setValue(valueBox->minimum());
        CHECK(valueBox->text().startsWith(QStringLiteral("Like the pattern")));
        return static_cast<int>(QDialog::Accepted);
    });
    rightClick();
    lumi::ui::setDialogObserverForTests({});
    lumi::ui::setMenuObserverForTests({});
    CHECK(reported.back() == QStringLiteral("Spread: like the pattern"));
    CHECK(strokeAt(grid.pattern(), 0)->spreadMs == -1.0);
    CHECK(strokeAt(grid.pattern(), 0)->kind == StrokeKind::Together);

    // without strings: no Strum and no check boxes in the menu
    grid.setStrings(StringSet{});
    bool hasStrum = true;
    int checkableWithout = 0;
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        hasStrum = menu.findChild<QMenu*>(QStringLiteral("instrumentStrumMenu")) != nullptr;
        for (QAction* a : menu.actions())
            if (a->isCheckable()) ++checkableWithout;
        return nullptr;
    });
    grid.showPitch(45);
    rightClick();
    lumi::ui::setMenuObserverForTests({});
    CHECK_FALSE(hasStrum);
    CHECK(checkableWithout == 0);
    CHECK_FALSE(grid.setStrokeKind(StrokeKind::Down));

    // M: the hint line names arrows and abbreviations
    InstrumentEditor editor;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString file = QDir(folder.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(guitar(), file));
    REQUIRE(editor.showState(probe(file), QStringLiteral("Mel")));
    const QString hint = editor.findChild<QLabel*>(QStringLiteral("instrumentStringHint"))->text();
    CHECK(hint.contains(QStringLiteral("Strum lane")));
    CHECK(hint.contains(QStringLiteral("PM palm mute")));
    CHECK(hint.contains(QString::fromUtf8("◇ harmonic")));
}

TEST_CASE("Loop instrument editor articulation: H — the row Strum of the pattern in the grid of the loop")
{
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString steelFile = QDir(folder.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(guitar(), steelFile));
    Instrument piano;
    piano.title = QStringLiteral("Keys");
    const QString keysFile = QDir(folder.path()).filePath(QStringLiteral("keys.lvinst"));
    REQUIRE(saveInstrument(piano, keysFile));

    InstrumentEditor editor;  // not shown: no window
    Loop loop = probe(keysFile);
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
        reported << what;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    StrumRow* row = editor.strumRow();
    REQUIRE(row != nullptr);
    CHECK(editor.findChild<QComboBox*>(QStringLiteral("editorStrumHand")) != nullptr);  // the parts are called editorStrum…

    // without strings: no row Strum
    CHECK(row->isHidden());

    // S-W13 a: the change to the guitar brings its defaults — in one step for undo
    editor.setInstrument(steelFile);
    CHECK(reported == QStringList{QStringLiteral("Change instrument")});
    const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };
    CHECK(mel().stringChoice == StringChoice::Hand);
    CHECK(mel().strum.spreadMs == 12.0);
    CHECK(mel().strum.hand == std::vector<Direction>{Direction::Up});
    CHECK_FALSE(row->isHidden());
    CHECK(editor.findChild<QComboBox*>(QStringLiteral("instrumentStringChoice"))->currentData().toInt() ==
          static_cast<int>(StringChoice::Hand));

    // H: the row shows Strum of the pattern, in the grid of the loop: 3/4, 1/2 beat = six positions
    CHECK(row->strum() == mel().strum);
    CHECK(row->positions() == 6);
    CHECK(row->deviates(0));  // the first position Up: highlighted
    CHECK_FALSE(row->deviates(1));

    // a click on a field turns it — at the pattern, with undo
    row->flipPosition(1);
    CHECK(reported.back() == QStringLiteral("Change strum"));
    CHECK(mel().strum.hand == std::vector<Direction>{Direction::Up, Direction::Down});
    CHECK(row->deviates(1));
    // Alternate resets all
    row->setAlternating();
    CHECK(mel().strum.hand.empty());
    // Spread and Hand
    row->setSpread(20.0);
    CHECK(mel().strum.spreadMs == 20.0);
    row->setHandGrid(HandGrid::Strike);
    CHECK(mel().strum.grid == HandGrid::Strike);
    CHECK(row->positions() == 3);
    const int steps = static_cast<int>(reported.size());

    // a second change: Strum has been changed and stays, String choice carries the default and follows
    Instrument nylon = guitar();
    nylon.title = QStringLiteral("Nylon");
    nylon.strings.choice = StringChoice::PerSound;
    nylon.strings.strum = Strum{};
    const QString nylonFile = QDir(folder.path()).filePath(QStringLiteral("nylon.lvinst"));
    REQUIRE(saveInstrument(nylon, nylonFile));
    editor.setInstrument(nylonFile);
    CHECK(static_cast<int>(reported.size()) == steps + 1);
    CHECK(mel().strum.spreadMs == 20.0);
    CHECK(mel().strum.grid == HandGrid::Strike);
    CHECK(mel().stringChoice == StringChoice::PerSound);
    // the same instrument once more: nothing
    editor.setInstrument(nylonFile);
    CHECK(static_cast<int>(reported.size()) == steps + 1);

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_STRUM_IMAGE"); !target.isEmpty())
    {
        Loop image = probe(steelFile);
        applyDefaults(*patternIn(image, QStringLiteral("Mel")), guitar().strings);
        InstrumentEditor shown;
        REQUIRE(shown.showState(image, QStringLiteral("Mel")));
        shown.setAttribute(Qt::WA_DontShowOnScreen);
        shown.resize(1280, 560);
        shown.show();  // the layout is only settled after showing; nothing appears on the screen
        QCoreApplication::processEvents();
        shown.grid()->showPitch(46);
        QCoreApplication::processEvents();
        CHECK(shown.grab().save(target));
    }
}
