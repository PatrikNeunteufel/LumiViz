/**
 ****************************************************************************************
 * @file   test_LoopEditorSpielweise.cpp
 * @brief  Spielweisen, Stufe 24e: der Instrument-Editor zeigt Strum und Artikulationen
 *         (docs/audio/Saiten_Konzept.md §3 S-W5 a, S-W13 a; Skizze gebilligt, Patrik S134)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster; die Instrumente liegen als Dateien in einem
 * Wegwerf-Ordner. `LUMIVIZ_EDITOR_STRUM_BILD=<datei.png>` legt ein Bild des Editors ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Editing.hpp"  // musterIn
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

/// Eine Gitarre mit eigener Strum-Vorgabe (Spread 12 ms, die erste Stelle Up)
/// und *Follow hand* als String choice.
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

/// Ein Loop in 3/4 mit einem Muster „Mel" fuer dieses Instrument: ein Akkord E2 A2 D3
/// am Anfang, ein E2 allein auf Schritt 4.
Loop probe(const QString& instrument)
{
    Loop loop;
    loop.beatsPerBar = 3;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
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

    // eine neue Basis (ohne Saiten, leere Vorgaben) wird zur Gitarre mit deren Vorgaben
    Pattern m;
    switchDefaults(m, without, steel);
    CHECK(m.stringChoice == StringChoice::Hand);
    CHECK(m.strum == steel.strum);
    // auf ein anderes Saiteninstrument: das Muster traegt die Vorgaben von Steel — es folgt
    switchDefaults(m, steel, nylon);
    CHECK(m.stringChoice == StringChoice::PerSound);
    CHECK(m.strum == nylon.strum);

    // was am Muster geaendert wurde, bleibt — je Feld fuer sich
    Pattern own;
    applyDefaults(own, steel);
    own.strum.spreadMs = 30.0;  // nur Strum geaendert
    switchDefaults(own, steel, nylon);
    CHECK(own.strum.spreadMs == 30.0);
    CHECK(own.strum.hand == steel.strum.hand);
    CHECK(own.stringChoice == StringChoice::PerSound);  // String choice trug die Vorgabe: folgt

    // ueber ein Instrument ohne Saiten hinweg: die eigene Einstellung bleibt,
    // die Vorgabe wird zur leeren und dann zur naechsten Gitarre
    switchDefaults(own, nylon, without);
    CHECK(own.strum.spreadMs == 30.0);
    CHECK(own.stringChoice == without.choice);
    switchDefaults(own, without, steel);
    CHECK(own.strum.spreadMs == 30.0);
    CHECK(own.stringChoice == StringChoice::Hand);

    // Anschlaege bleiben stehen
    Pattern withEntry;
    withEntry.notes = {Note{0, 4, 40, 1.0, -1}};
    withEntry.strokes = {Stroke{0, StrokeKind::Up, -1.0}};
    switchDefaults(withEntry, without, steel);
    CHECK(withEntry.strokes.size() == 1);
}

TEST_CASE("Loop instrument editor articulation: I and K — offset of the chord notes; shortcuts of the articulations")
{
    Application application;
    // K: die Kuerzel, in fester Reihenfolge
    CHECK(NoteGrid::articulationAbbreviation(0).isEmpty());
    CHECK(NoteGrid::articulationAbbreviation(kPalmMute) == QStringLiteral("PM"));
    CHECK(NoteGrid::articulationAbbreviation(kHarmonic | kPalmMute) == QString::fromUtf8("PM ◇"));
    CHECK(NoteGrid::articulationAbbreviation(kAllArticulations) == QString::fromUtf8("PM LR T ◇ Gr ↘ ↗"));  // seit 34m-8 Growl, Fall, Doit

    // I: 4/4, vier Schritte je Schlag; Strum der Gitarre ohne die Up-Stelle: ↓ ↑ ↓ ↑ in Achteln, 8 ms
    StringSet strings = guitar().strings;
    strings.strum = Strum{};
    Pattern mel;
    mel.art = PatternKind::Instrument;
    applyDefaults(mel, strings);
    // ein Akkord E2 A2 D3 auf Schritt 0 (Down), derselbe auf Schritt 2 (Up), ein E2 allein auf 4
    mel.notes = {Note{0, 2, 40, 1.0, -1}, Note{0, 2, 45, 1.0, -1}, Note{0, 2, 50, 1.0, -1},
                 Note{2, 2, 40, 1.0, -1}, Note{2, 2, 45, 1.0, -1}, Note{2, 2, 50, 1.0, -1},
                 Note{4, 2, 40, 1.0, -1, kPalmMute}};
    NoteGrid grid;
    grid.setStrings(strings);
    grid.setTempo(120.0);
    grid.setPattern(mel, 4, 4);
    const std::vector<StrokePlan> plan = grid.strokes();
    REQUIRE(plan.size() == 7);
    // Down: die tiefe Saite zuerst, je Saite 8 ms
    CHECK(plan[0].direction == Direction::Ab);
    CHECK(plan[0].offsetMs == doctest::Approx(0.0));
    CHECK(plan[1].offsetMs == doctest::Approx(8.0));
    CHECK(plan[2].offsetMs == doctest::Approx(16.0));
    // Up: die hohe zuerst
    CHECK(plan[3].direction == Direction::Up);
    CHECK(plan[5].offsetMs == doctest::Approx(0.0));
    CHECK(plan[3].offsetMs == doctest::Approx(16.0));
    // ein Schritt dauert bei 120 bpm 125 ms und ist kSchrittBreite breit: 8 ms sind einen Pixel
    CHECK(grid.offsetPixels(125.0) == NoteGrid::kStepWidth);
    CHECK(grid.offsetPixels(8.0) == 1);
    CHECK(grid.offsetPixels(16.0) == 2);
    grid.setTempo(60.0);
    CHECK(grid.offsetPixels(16.0) == 1);

    // ohne Saiten: nichts versetzt
    grid.setStrings(StringSet{});
    for (const StrokePlan& a : grid.strokes()) CHECK(a.offsetMs == 0.0);

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_STRUM_BILD"); !target.isEmpty())
    {
        // ein Bild des Rasters allein, gross genug fuer die paar Pixel des Versatzes: langsam, Spread 30 ms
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
    mel.art = PatternKind::Instrument;
    applyDefaults(mel, strings);
    // Akkorde auf Schritt 0 (Hand: Down) und 2 (Hand: Up), ein E2 allein auf 4
    mel.notes = {Note{0, 2, 40, 1.0, -1}, Note{0, 2, 45, 1.0, -1}, Note{0, 2, 50, 1.0, -1},
                 Note{2, 2, 40, 1.0, -1}, Note{2, 2, 45, 1.0, -1}, Note{2, 2, 50, 1.0, -1}, Note{4, 2, 40, 1.0, -1}};

    NoteGrid grid;
    grid.setPattern(mel, 4, 4);
    grid.resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth,
                  NoteGrid::kHeaderHeight + 20 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight +
                      NoteGrid::kStrumHeight);
    // ohne Saiten gibt es die Spur nicht: die Noten beginnen unter der Zeile der Takte
    CHECK(grid.strumHeight() == 0);
    CHECK(grid.gridTop() == NoteGrid::kHeaderHeight);
    const int c8WithoutLane = grid.yOfPitch(kPitchMax);
    CHECK_FALSE(grid.toggleStroke(0));
    grid.setStrings(strings);
    // S-W14 a: die Spur liegt zwischen der Zeile der Takte und den Noten, Note vol. bleibt unten;
    // seit Stufe 26c (S-T5 a) folgen ihr die Tab-Linien, sechs Saiten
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
                     [&](const Pattern&, const QString& was) { reported << was; });
    // ein leerer Schritt: nichts
    CHECK_FALSE(grid.toggleStroke(1));
    CHECK(reported.isEmpty());
    // S-W15 a: eine einzelne Note schaltet Follow hand → Down → Up → Follow hand, ohne Together
    CHECK(grid.strokes()[6].direction == Direction::Ab);  // Stelle 2 der Hand: Down
    REQUIRE(grid.toggleStroke(4));
    CHECK(strokeAt(grid.pattern(), 4)->art == StrokeKind::Ab);
    REQUIRE(grid.toggleStroke(4));
    CHECK(strokeAt(grid.pattern(), 4)->art == StrokeKind::Up);
    CHECK(grid.strokes()[6].direction == Direction::Up);
    REQUIRE(grid.toggleStroke(4));
    CHECK(strokeAt(grid.pattern(), 4) == nullptr);
    CHECK(reported == QStringList{QStringLiteral("Strum: Down"), QStringLiteral("Strum: Up"),
                                  QStringLiteral("Strum: Follow hand")});
    reported.clear();

    // Follow hand → Down → Up → Together → Follow hand
    const auto art = [&](int step) -> std::optional<StrokeKind> {
        const Stroke* a = strokeAt(grid.pattern(), step);
        return a != nullptr ? std::optional<StrokeKind>(a->art) : std::nullopt;
    };
    CHECK_FALSE(art(2).has_value());
    CHECK(grid.strokes()[3].direction == Direction::Up);
    REQUIRE(grid.toggleStroke(2));
    CHECK(art(2) == StrokeKind::Ab);
    REQUIRE(reported.size() == 1);
    CHECK(reported.back() == QStringLiteral("Strum: Down"));
    CHECK(grid.strokes()[3].direction == Direction::Ab);  // die Planung folgt dem Eintrag
    REQUIRE(grid.toggleStroke(2));
    CHECK(art(2) == StrokeKind::Up);
    REQUIRE(grid.toggleStroke(2));
    CHECK(art(2) == StrokeKind::Together);
    for (const int slot : {3, 4, 5}) CHECK(grid.strokes()[static_cast<std::size_t>(slot)].offsetMs == 0.0);
    REQUIRE(grid.toggleStroke(2));
    CHECK_FALSE(art(2).has_value());
    CHECK(grid.pattern().strokes.empty());
    CHECK(reported.back() == QStringLiteral("Strum: Follow hand"));

    // ein eigener Spread bleibt beim Weiterschalten
    Pattern withSpread = grid.pattern();
    setStroke(withSpread, Stroke{0, StrokeKind::Hand, 25.0});
    grid.setPattern(withSpread, 4, 4);
    REQUIRE(grid.toggleStroke(0));
    REQUIRE(strokeAt(grid.pattern(), 0) != nullptr);
    CHECK(strokeAt(grid.pattern(), 0)->art == StrokeKind::Ab);
    CHECK(strokeAt(grid.pattern(), 0)->spreadMs == 25.0);

    // mit der Maus: ein Klick in die Spur am Schritt 2 (oben, unter der Zeile der Takte)
    const int previous = static_cast<int>(reported.size());
    const int playheadBefore = grid.playhead();
    const QPoint inLane(grid.xFromStep(2) + NoteGrid::kStepWidth / 2, grid.strumTop() + 8);
    QMouseEvent pressure(QEvent::MouseButtonPress, inLane, grid.mapToGlobal(inLane), Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
    QCoreApplication::sendEvent(&grid, &pressure);
    QMouseEvent los(QEvent::MouseButtonRelease, inLane, grid.mapToGlobal(inLane), Qt::LeftButton, Qt::NoButton,
                    Qt::NoModifier);
    QCoreApplication::sendEvent(&grid, &los);
    CHECK(static_cast<int>(reported.size()) == previous + 1);
    CHECK(art(2) == StrokeKind::Ab);
    CHECK(grid.pattern().notes.size() == 7);         // keine Note gesetzt
    CHECK(grid.playhead() == playheadBefore);    // und nicht die Abspielstelle versetzt

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_STRUM_BILD"); !target.isEmpty())
    {
        // fuers Bild: die einzelne E2 getippt — dort steht „T"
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
    // wie im Programm: das Raster meldet, der Editor baut die neue Fassung des Loops,
    // das Panel gibt sie mit setLoop zurueck (S135: der Editor uebernahm nur die Noten)
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Instrument steel = guitar();
    steel.strings.strum = Strum{};
    const QString file = QDir(folder.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(steel, file));

    InstrumentEditor editor;
    Loop loop = probe(file);  // 3/4: ein Akkord auf 0, ein E2 allein auf 4
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
        reported << was;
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

    // der Zeiger findet die Spur: an einem Schritt mit Note, nicht an einem leeren
    const QPoint inLane(grid->xFromStep(0) + NoteGrid::kStepWidth / 2, grid->strumTop() + 8);
    CHECK(grid->strumAt(inLane) == 0);
    CHECK(grid->strumAt(QPoint(grid->xFromStep(1) + 4, grid->strumTop() + 8)) == -1);
    CHECK(grid->strumAt(QPoint(grid->xFromStep(0) + 4, grid->gridTop() + 2)) == -1);

    // J: ein Klick in die Spur — der Eintrag steht danach im Loop
    QMouseEvent pressure(QEvent::MouseButtonPress, inLane, grid->mapToGlobal(inLane), Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
    QCoreApplication::sendEvent(grid, &pressure);
    QMouseEvent los(QEvent::MouseButtonRelease, inLane, grid->mapToGlobal(inLane), Qt::LeftButton, Qt::NoButton,
                    Qt::NoModifier);
    QCoreApplication::sendEvent(grid, &los);
    REQUIRE(reported.size() == 1);
    CHECK(reported.back() == QStringLiteral("Strum: Down"));
    REQUIRE(strokeAt(mel(), 0) != nullptr);
    CHECK(strokeAt(mel(), 0)->art == StrokeKind::Ab);
    CHECK(strokeAt(grid->pattern(), 0) != nullptr);  // und das Raster zeigt ihn weiter

    // L: das Menue Strum an der einzelnen E2
    grid->mark({NotePlace{4, 40}});
    REQUIRE(grid->setStrokeKind(StrokeKind::Up));
    REQUIRE(strokeAt(mel(), 4) != nullptr);
    CHECK(strokeAt(mel(), 4)->art == StrokeKind::Up);

    // der Eintrag wandert mit, wenn die Note geht (24a, S-W4 a)
    REQUIRE(grid->shift(2, 0));
    CHECK(strokeAt(mel(), 4) == nullptr);
    REQUIRE(strokeAt(mel(), 6) != nullptr);
    CHECK(strokeAt(mel(), 6)->art == StrokeKind::Up);
    CHECK(strokeAt(mel(), 0) != nullptr);  // der andere bleibt
}

TEST_CASE("Loop instrument editor articulation: L and M — the menu Strum; the check marks of the articulations; the hint row")
{
    Application application;
    StringSet strings = guitar().strings;
    strings.strum = Strum{};
    Pattern mel;
    mel.art = PatternKind::Instrument;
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
                     [&](const Pattern&, const QString& was) { reported << was; });

    // nichts markiert: nichts zu tun
    CHECK_FALSE(grid.setStrokeKind(StrokeKind::Up));
    CHECK_FALSE(grid.toggleArticulation(kPalmMute));

    // markiert: eine Note des ersten Akkords und die einzelne E2 — zwei Schritte
    grid.mark({NotePlace{0, 45}, NotePlace{4, 40}});
    REQUIRE(grid.setStrokeKind(StrokeKind::Up));
    CHECK(reported.back() == QStringLiteral("Strum: Up"));
    REQUIRE(strokeAt(grid.pattern(), 0) != nullptr);
    CHECK(strokeAt(grid.pattern(), 0)->art == StrokeKind::Up);
    REQUIRE(strokeAt(grid.pattern(), 4) != nullptr);  // auch die einzelne Note: so bekommt eine Melodie ihre Richtung
    CHECK(strokeAt(grid.pattern(), 2) == nullptr);
    // Spread: die Art bleibt; −1 = wie das Muster
    REQUIRE(grid.setStrokeSpread(30.0));
    CHECK(strokeAt(grid.pattern(), 0)->spreadMs == 30.0);
    CHECK(strokeAt(grid.pattern(), 0)->art == StrokeKind::Up);
    CHECK(reported.back() == QStringLiteral("Spread: 30 ms"));
    CHECK(grid.strokes()[2].offsetMs == doctest::Approx(0.0));  // Up: D3 zuerst
    CHECK(grid.strokes()[0].offsetMs == doctest::Approx(60.0));

    // die Haken: alle markierten bekommen Palm mute, beim zweiten Mal geht es weg
    REQUIRE(grid.toggleArticulation(kPalmMute));
    CHECK(reported.back() == QStringLiteral("Palm mute on"));
    CHECK(grid.pattern().notes[1].articulations == kPalmMute);
    CHECK(grid.pattern().notes[6].articulations == kPalmMute);
    CHECK(grid.pattern().notes[0].articulations == 0);  // nicht markiert
    REQUIRE(grid.toggleArticulation(kPalmMute));
    CHECK(reported.back() == QStringLiteral("Palm mute off"));
    CHECK(grid.pattern().notes[1].articulations == 0);

    // mit dem Menue: Together aus dem Untermenue Strum, dann der Haken Harmonic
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
    // seit Stufe 26d (S-L3 a E) darunter Legato und Slide
    CHECK(checkBox == QStringList{QStringLiteral("Palm mute"), QStringLiteral("Let ring"), QStringLiteral("Tapping"),
                               QStringLiteral("Harmonic"), QStringLiteral("Legato (hammer-on / pull-off)"),
                               QStringLiteral("Slide")});
    CHECK(strokeAt(grid.pattern(), 0)->art == StrokeKind::Together);
    CHECK(strokeAt(grid.pattern(), 0)->spreadMs == 30.0);
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        for (QAction* a : menu.actions())
            if (a->text() == QStringLiteral("Harmonic")) return a;
        return nullptr;
    });
    rightClick();
    CHECK(reported.back() == QStringLiteral("Harmonic on"));
    CHECK(grid.pattern().notes[6].articulations == kHarmonic);

    // Spread... ueber den Dialog: zurueck auf „wie das Muster"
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
    CHECK(strokeAt(grid.pattern(), 0)->art == StrokeKind::Together);

    // ohne Saiten: kein Strum und keine Haken im Menue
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
    CHECK_FALSE(grid.setStrokeKind(StrokeKind::Ab));

    // M: die Hinweiszeile nennt Pfeile und Kuerzel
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

    InstrumentEditor editor;  // nicht gezeigt: kein Fenster
    Loop loop = probe(keysFile);
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
        reported << was;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    StrumRow* row = editor.strumRow();
    REQUIRE(row != nullptr);
    CHECK(editor.findChild<QComboBox*>(QStringLiteral("editorStrumHand")) != nullptr);  // die Teile heissen editorStrum…

    // ohne Saiten: keine Zeile Strum
    CHECK(row->isHidden());

    // S-W13 a: der Wechsel auf die Gitarre bringt ihre Vorgaben — in einem Schritt fuer Undo
    editor.setInstrument(steelFile);
    CHECK(reported == QStringList{QStringLiteral("Change instrument")});
    const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };
    CHECK(mel().stringChoice == StringChoice::Hand);
    CHECK(mel().strum.spreadMs == 12.0);
    CHECK(mel().strum.hand == std::vector<Direction>{Direction::Up});
    CHECK_FALSE(row->isHidden());
    CHECK(editor.findChild<QComboBox*>(QStringLiteral("instrumentStringChoice"))->currentData().toInt() ==
          static_cast<int>(StringChoice::Hand));

    // H: die Zeile zeigt Strum des Musters, im Raster des Loops: 3/4, 1/2 beat = sechs Stellen
    CHECK(row->strum() == mel().strum);
    CHECK(row->positions() == 6);
    CHECK(row->deviates(0));  // die erste Stelle Up: hinterlegt
    CHECK_FALSE(row->deviates(1));

    // ein Klick auf ein Feld dreht es — am Muster, mit Undo
    row->flipPosition(1);
    CHECK(reported.back() == QStringLiteral("Change strum"));
    CHECK(mel().strum.hand == std::vector<Direction>{Direction::Up, Direction::Ab});
    CHECK(row->deviates(1));
    // Alternate setzt alle zurueck
    row->setAlternating();
    CHECK(mel().strum.hand.empty());
    // Spread und Hand
    row->setSpread(20.0);
    CHECK(mel().strum.spreadMs == 20.0);
    row->setHandGrid(HandGrid::Strike);
    CHECK(mel().strum.grid == HandGrid::Strike);
    CHECK(row->positions() == 3);
    const int steps = static_cast<int>(reported.size());

    // ein zweiter Wechsel: Strum ist geaendert und bleibt, String choice traegt die Vorgabe und folgt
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
    // dasselbe Instrument noch einmal: nichts
    editor.setInstrument(nylonFile);
    CHECK(static_cast<int>(reported.size()) == steps + 1);

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_STRUM_BILD"); !target.isEmpty())
    {
        Loop image = probe(steelFile);
        applyDefaults(*patternIn(image, QStringLiteral("Mel")), guitar().strings);
        InstrumentEditor shown;
        REQUIRE(shown.showState(image, QStringLiteral("Mel")));
        shown.setAttribute(Qt::WA_DontShowOnScreen);
        shown.resize(1280, 560);
        shown.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        QCoreApplication::processEvents();
        shown.grid()->showPitch(46);
        QCoreApplication::processEvents();
        CHECK(shown.grab().save(target));
    }
}
