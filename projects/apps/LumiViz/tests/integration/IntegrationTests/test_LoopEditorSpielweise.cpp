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

struct Anwendung
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

/// Eine Gitarre mit eigener Strum-Vorgabe (Spread 12 ms, die erste Stelle Up)
/// und *Follow hand* als String choice.
Instrument gitarre()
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

TEST_CASE("Loop Instrument Editor Spielweise: S-W13 a — Vorgaben beim Wechsel des Instruments, je Feld")
{
    const StringSet ohne;
    const StringSet steel = gitarre().strings;
    StringSet nylon = steel;
    nylon.choice = StringChoice::PerSound;
    nylon.strum.spreadMs = 6.0;
    nylon.strum.hand = {};

    // eine neue Basis (ohne Saiten, leere Vorgaben) wird zur Gitarre mit deren Vorgaben
    Pattern m;
    switchDefaults(m, ohne, steel);
    CHECK(m.stringChoice == StringChoice::Hand);
    CHECK(m.strum == steel.strum);
    // auf ein anderes Saiteninstrument: das Muster traegt die Vorgaben von Steel — es folgt
    switchDefaults(m, steel, nylon);
    CHECK(m.stringChoice == StringChoice::PerSound);
    CHECK(m.strum == nylon.strum);

    // was am Muster geaendert wurde, bleibt — je Feld fuer sich
    Pattern eigen;
    applyDefaults(eigen, steel);
    eigen.strum.spreadMs = 30.0;  // nur Strum geaendert
    switchDefaults(eigen, steel, nylon);
    CHECK(eigen.strum.spreadMs == 30.0);
    CHECK(eigen.strum.hand == steel.strum.hand);
    CHECK(eigen.stringChoice == StringChoice::PerSound);  // String choice trug die Vorgabe: folgt

    // ueber ein Instrument ohne Saiten hinweg: die eigene Einstellung bleibt,
    // die Vorgabe wird zur leeren und dann zur naechsten Gitarre
    switchDefaults(eigen, nylon, ohne);
    CHECK(eigen.strum.spreadMs == 30.0);
    CHECK(eigen.stringChoice == ohne.choice);
    switchDefaults(eigen, ohne, steel);
    CHECK(eigen.strum.spreadMs == 30.0);
    CHECK(eigen.stringChoice == StringChoice::Hand);

    // Anschlaege bleiben stehen
    Pattern mitEintrag;
    mitEintrag.notes = {Note{0, 4, 40, 1.0, -1}};
    mitEintrag.strokes = {Stroke{0, StrokeKind::Up, -1.0}};
    switchDefaults(mitEintrag, ohne, steel);
    CHECK(mitEintrag.strokes.size() == 1);
}

TEST_CASE("Loop Instrument Editor Spielweise: I und K — Versatz der Akkordnoten, Kuerzel der Artikulationen")
{
    Anwendung anwendung;
    // K: die Kuerzel, in fester Reihenfolge
    CHECK(NoteGrid::articulationAbbreviation(0).isEmpty());
    CHECK(NoteGrid::articulationAbbreviation(kPalmMute) == QStringLiteral("PM"));
    CHECK(NoteGrid::articulationAbbreviation(kHarmonic | kPalmMute) == QString::fromUtf8("PM ◇"));
    CHECK(NoteGrid::articulationAbbreviation(kAllArticulations) == QString::fromUtf8("PM LR T ◇ Gr ↘ ↗"));  // seit 34m-8 Growl, Fall, Doit

    // I: 4/4, vier Schritte je Schlag; Strum der Gitarre ohne die Up-Stelle: ↓ ↑ ↓ ↑ in Achteln, 8 ms
    StringSet saiten = gitarre().strings;
    saiten.strum = Strum{};
    Pattern mel;
    mel.art = PatternKind::Instrument;
    applyDefaults(mel, saiten);
    // ein Akkord E2 A2 D3 auf Schritt 0 (Down), derselbe auf Schritt 2 (Up), ein E2 allein auf 4
    mel.notes = {Note{0, 2, 40, 1.0, -1}, Note{0, 2, 45, 1.0, -1}, Note{0, 2, 50, 1.0, -1},
                 Note{2, 2, 40, 1.0, -1}, Note{2, 2, 45, 1.0, -1}, Note{2, 2, 50, 1.0, -1},
                 Note{4, 2, 40, 1.0, -1, kPalmMute}};
    NoteGrid raster;
    raster.setStrings(saiten);
    raster.setTempo(120.0);
    raster.setPattern(mel, 4, 4);
    const std::vector<StrokePlan> plan = raster.strokes();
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
    CHECK(raster.offsetPixels(125.0) == NoteGrid::kStepWidth);
    CHECK(raster.offsetPixels(8.0) == 1);
    CHECK(raster.offsetPixels(16.0) == 2);
    raster.setTempo(60.0);
    CHECK(raster.offsetPixels(16.0) == 1);

    // ohne Saiten: nichts versetzt
    raster.setStrings(StringSet{});
    for (const StrokePlan& a : raster.strokes()) CHECK(a.offsetMs == 0.0);

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_EDITOR_STRUM_BILD"); !ziel.isEmpty())
    {
        // ein Bild des Rasters allein, gross genug fuer die paar Pixel des Versatzes: langsam, Spread 30 ms
        NoteGrid gross;
        StringSet breit = saiten;
        breit.strum.spreadMs = 30.0;
        Pattern bild = mel;
        applyDefaults(bild, breit);
        bild.notes.push_back(Note{8, 4, 52, 1.0, -1, kLetRing | kHarmonic});
        bild.notes.push_back(Note{12, 4, 57, 1.0, -1, kTapping});
        gross.setStrings(breit);
        gross.setTempo(80.0);
        gross.setPattern(bild, 4, 4);
        gross.resize(NoteGrid::kKeyboardWidth + 18 * NoteGrid::kStepWidth,
                     NoteGrid::kHeaderHeight + 24 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight);
        gross.showPitch(48);
        QString datei = ziel;
        datei.replace(QStringLiteral(".png"), QStringLiteral("_raster.png"));
        CHECK(gross.grab().save(datei));
    }
}

TEST_CASE("Loop Instrument Editor Spielweise: J — die Spur Strum oben, ein Klick schaltet den Anschlag weiter (S-W14 a, S-W15 a)")
{
    Anwendung anwendung;
    StringSet saiten = gitarre().strings;
    saiten.strum = Strum{};
    Pattern mel;
    mel.art = PatternKind::Instrument;
    applyDefaults(mel, saiten);
    // Akkorde auf Schritt 0 (Hand: Down) und 2 (Hand: Up), ein E2 allein auf 4
    mel.notes = {Note{0, 2, 40, 1.0, -1}, Note{0, 2, 45, 1.0, -1}, Note{0, 2, 50, 1.0, -1},
                 Note{2, 2, 40, 1.0, -1}, Note{2, 2, 45, 1.0, -1}, Note{2, 2, 50, 1.0, -1}, Note{4, 2, 40, 1.0, -1}};

    NoteGrid raster;
    raster.setPattern(mel, 4, 4);
    raster.resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth,
                  NoteGrid::kHeaderHeight + 20 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight +
                      NoteGrid::kStrumHeight);
    // ohne Saiten gibt es die Spur nicht: die Noten beginnen unter der Zeile der Takte
    CHECK(raster.strumHeight() == 0);
    CHECK(raster.gridTop() == NoteGrid::kHeaderHeight);
    const int c8OhneSpur = raster.yOfPitch(kPitchMax);
    CHECK_FALSE(raster.toggleStroke(0));
    raster.setStrings(saiten);
    // S-W14 a: die Spur liegt zwischen der Zeile der Takte und den Noten, Note vol. bleibt unten;
    // seit Stufe 26c (S-T5 a) folgen ihr die Tab-Linien, sechs Saiten
    CHECK(raster.strumHeight() == NoteGrid::kStrumHeight);
    CHECK(raster.strumTop() == NoteGrid::kHeaderHeight);
    CHECK(raster.tabTop() == NoteGrid::kHeaderHeight + NoteGrid::kStrumHeight);
    CHECK(raster.tabHeight() == 6 * NoteGrid::kTabRow + 2 * NoteGrid::kTabMargin);
    CHECK(raster.gridTop() == NoteGrid::kHeaderHeight + NoteGrid::kStrumHeight + raster.tabHeight());
    CHECK(raster.yOfPitch(kPitchMax) == c8OhneSpur + NoteGrid::kStrumHeight + raster.tabHeight());
    CHECK(raster.loudnessTop() == raster.height() - NoteGrid::kLoudnessHeight);
    CHECK(raster.pitchAt(raster.strumTop() + 3) == -1);
    CHECK(raster.pitchAt(raster.gridTop()) >= kPitchMin);

    QStringList gemeldet;
    QObject::connect(&raster, &NoteGrid::changed, &raster,
                     [&](const Pattern&, const QString& was) { gemeldet << was; });
    // ein leerer Schritt: nichts
    CHECK_FALSE(raster.toggleStroke(1));
    CHECK(gemeldet.isEmpty());
    // S-W15 a: eine einzelne Note schaltet Follow hand → Down → Up → Follow hand, ohne Together
    CHECK(raster.strokes()[6].direction == Direction::Ab);  // Stelle 2 der Hand: Down
    REQUIRE(raster.toggleStroke(4));
    CHECK(strokeAt(raster.pattern(), 4)->art == StrokeKind::Ab);
    REQUIRE(raster.toggleStroke(4));
    CHECK(strokeAt(raster.pattern(), 4)->art == StrokeKind::Up);
    CHECK(raster.strokes()[6].direction == Direction::Up);
    REQUIRE(raster.toggleStroke(4));
    CHECK(strokeAt(raster.pattern(), 4) == nullptr);
    CHECK(gemeldet == QStringList{QStringLiteral("Strum: Down"), QStringLiteral("Strum: Up"),
                                  QStringLiteral("Strum: Follow hand")});
    gemeldet.clear();

    // Follow hand → Down → Up → Together → Follow hand
    const auto art = [&](int schritt) -> std::optional<StrokeKind> {
        const Stroke* a = strokeAt(raster.pattern(), schritt);
        return a != nullptr ? std::optional<StrokeKind>(a->art) : std::nullopt;
    };
    CHECK_FALSE(art(2).has_value());
    CHECK(raster.strokes()[3].direction == Direction::Up);
    REQUIRE(raster.toggleStroke(2));
    CHECK(art(2) == StrokeKind::Ab);
    REQUIRE(gemeldet.size() == 1);
    CHECK(gemeldet.back() == QStringLiteral("Strum: Down"));
    CHECK(raster.strokes()[3].direction == Direction::Ab);  // die Planung folgt dem Eintrag
    REQUIRE(raster.toggleStroke(2));
    CHECK(art(2) == StrokeKind::Up);
    REQUIRE(raster.toggleStroke(2));
    CHECK(art(2) == StrokeKind::Together);
    for (const int platz : {3, 4, 5}) CHECK(raster.strokes()[static_cast<std::size_t>(platz)].offsetMs == 0.0);
    REQUIRE(raster.toggleStroke(2));
    CHECK_FALSE(art(2).has_value());
    CHECK(raster.pattern().strokes.empty());
    CHECK(gemeldet.back() == QStringLiteral("Strum: Follow hand"));

    // ein eigener Spread bleibt beim Weiterschalten
    Pattern mitSpread = raster.pattern();
    setStroke(mitSpread, Stroke{0, StrokeKind::Hand, 25.0});
    raster.setPattern(mitSpread, 4, 4);
    REQUIRE(raster.toggleStroke(0));
    REQUIRE(strokeAt(raster.pattern(), 0) != nullptr);
    CHECK(strokeAt(raster.pattern(), 0)->art == StrokeKind::Ab);
    CHECK(strokeAt(raster.pattern(), 0)->spreadMs == 25.0);

    // mit der Maus: ein Klick in die Spur am Schritt 2 (oben, unter der Zeile der Takte)
    const int vorher = static_cast<int>(gemeldet.size());
    const int abspielVorher = raster.playhead();
    const QPoint inSpur(raster.xFromStep(2) + NoteGrid::kStepWidth / 2, raster.strumTop() + 8);
    QMouseEvent druck(QEvent::MouseButtonPress, inSpur, raster.mapToGlobal(inSpur), Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
    QCoreApplication::sendEvent(&raster, &druck);
    QMouseEvent los(QEvent::MouseButtonRelease, inSpur, raster.mapToGlobal(inSpur), Qt::LeftButton, Qt::NoButton,
                    Qt::NoModifier);
    QCoreApplication::sendEvent(&raster, &los);
    CHECK(static_cast<int>(gemeldet.size()) == vorher + 1);
    CHECK(art(2) == StrokeKind::Ab);
    CHECK(raster.pattern().notes.size() == 7);         // keine Note gesetzt
    CHECK(raster.playhead() == abspielVorher);    // und nicht die Abspielstelle versetzt

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_EDITOR_STRUM_BILD"); !ziel.isEmpty())
    {
        // fuers Bild: die einzelne E2 getippt — dort steht „T"
        Pattern getippt = raster.pattern();
        getippt.notes[6].articulations = kTapping;
        raster.setPattern(getippt, 4, 4);
        raster.showPitch(46);
        QString datei = ziel;
        datei.replace(QStringLiteral(".png"), QStringLiteral("_spur.png"));
        CHECK(raster.grab().save(datei));
    }
}

TEST_CASE("Loop Instrument Editor Spielweise: J und L ueber den Editor — die Anschlaege kommen im Loop an")
{
    // wie im Programm: das Raster meldet, der Editor baut die neue Fassung des Loops,
    // das Panel gibt sie mit setLoop zurueck (S135: der Editor uebernahm nur die Noten)
    Anwendung anwendung;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    Instrument steel = gitarre();
    steel.strings.strum = Strum{};
    const QString datei = QDir(ordner.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(steel, datei));

    InstrumentEditor editor;
    Loop loop = probe(datei);  // 3/4: ein Akkord auf 0, ein E2 allein auf 4
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    NoteGrid* raster = editor.grid();
    raster->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth,
                   NoteGrid::kHeaderHeight + NoteGrid::kStrumHeight + raster->tabHeight() + 20 * NoteGrid::kRowHeight +
                       NoteGrid::kLoudnessHeight);
    raster->showPitch(45);
    const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };

    // der Zeiger findet die Spur: an einem Schritt mit Note, nicht an einem leeren
    const QPoint inSpur(raster->xFromStep(0) + NoteGrid::kStepWidth / 2, raster->strumTop() + 8);
    CHECK(raster->strumAt(inSpur) == 0);
    CHECK(raster->strumAt(QPoint(raster->xFromStep(1) + 4, raster->strumTop() + 8)) == -1);
    CHECK(raster->strumAt(QPoint(raster->xFromStep(0) + 4, raster->gridTop() + 2)) == -1);

    // J: ein Klick in die Spur — der Eintrag steht danach im Loop
    QMouseEvent druck(QEvent::MouseButtonPress, inSpur, raster->mapToGlobal(inSpur), Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
    QCoreApplication::sendEvent(raster, &druck);
    QMouseEvent los(QEvent::MouseButtonRelease, inSpur, raster->mapToGlobal(inSpur), Qt::LeftButton, Qt::NoButton,
                    Qt::NoModifier);
    QCoreApplication::sendEvent(raster, &los);
    REQUIRE(gemeldet.size() == 1);
    CHECK(gemeldet.back() == QStringLiteral("Strum: Down"));
    REQUIRE(strokeAt(mel(), 0) != nullptr);
    CHECK(strokeAt(mel(), 0)->art == StrokeKind::Ab);
    CHECK(strokeAt(raster->pattern(), 0) != nullptr);  // und das Raster zeigt ihn weiter

    // L: das Menue Strum an der einzelnen E2
    raster->mark({NotePlace{4, 40}});
    REQUIRE(raster->setStrokeKind(StrokeKind::Up));
    REQUIRE(strokeAt(mel(), 4) != nullptr);
    CHECK(strokeAt(mel(), 4)->art == StrokeKind::Up);

    // der Eintrag wandert mit, wenn die Note geht (24a, S-W4 a)
    REQUIRE(raster->shift(2, 0));
    CHECK(strokeAt(mel(), 4) == nullptr);
    REQUIRE(strokeAt(mel(), 6) != nullptr);
    CHECK(strokeAt(mel(), 6)->art == StrokeKind::Up);
    CHECK(strokeAt(mel(), 0) != nullptr);  // der andere bleibt
}

TEST_CASE("Loop Instrument Editor Spielweise: L und M — das Menue Strum, die Haken der Artikulationen, die Hinweiszeile")
{
    Anwendung anwendung;
    StringSet saiten = gitarre().strings;
    saiten.strum = Strum{};
    Pattern mel;
    mel.art = PatternKind::Instrument;
    applyDefaults(mel, saiten);
    mel.notes = {Note{0, 2, 40, 1.0, -1}, Note{0, 2, 45, 1.0, -1}, Note{0, 2, 50, 1.0, -1},
                 Note{2, 2, 40, 1.0, -1}, Note{2, 2, 45, 1.0, -1}, Note{2, 2, 50, 1.0, -1}, Note{4, 2, 40, 1.0, -1}};
    NoteGrid raster;
    raster.setStrings(saiten);
    raster.setPattern(mel, 4, 4);
    raster.resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth,
                  NoteGrid::kHeaderHeight + 20 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight +
                      NoteGrid::kStrumHeight + raster.tabHeight());
    raster.showPitch(45);
    QStringList gemeldet;
    QObject::connect(&raster, &NoteGrid::changed, &raster,
                     [&](const Pattern&, const QString& was) { gemeldet << was; });

    // nichts markiert: nichts zu tun
    CHECK_FALSE(raster.setStrokeKind(StrokeKind::Up));
    CHECK_FALSE(raster.toggleArticulation(kPalmMute));

    // markiert: eine Note des ersten Akkords und die einzelne E2 — zwei Schritte
    raster.mark({NotePlace{0, 45}, NotePlace{4, 40}});
    REQUIRE(raster.setStrokeKind(StrokeKind::Up));
    CHECK(gemeldet.back() == QStringLiteral("Strum: Up"));
    REQUIRE(strokeAt(raster.pattern(), 0) != nullptr);
    CHECK(strokeAt(raster.pattern(), 0)->art == StrokeKind::Up);
    REQUIRE(strokeAt(raster.pattern(), 4) != nullptr);  // auch die einzelne Note: so bekommt eine Melodie ihre Richtung
    CHECK(strokeAt(raster.pattern(), 2) == nullptr);
    // Spread: die Art bleibt; −1 = wie das Muster
    REQUIRE(raster.setStrokeSpread(30.0));
    CHECK(strokeAt(raster.pattern(), 0)->spreadMs == 30.0);
    CHECK(strokeAt(raster.pattern(), 0)->art == StrokeKind::Up);
    CHECK(gemeldet.back() == QStringLiteral("Spread: 30 ms"));
    CHECK(raster.strokes()[2].offsetMs == doctest::Approx(0.0));  // Up: D3 zuerst
    CHECK(raster.strokes()[0].offsetMs == doctest::Approx(60.0));

    // die Haken: alle markierten bekommen Palm mute, beim zweiten Mal geht es weg
    REQUIRE(raster.toggleArticulation(kPalmMute));
    CHECK(gemeldet.back() == QStringLiteral("Palm mute on"));
    CHECK(raster.pattern().notes[1].articulations == kPalmMute);
    CHECK(raster.pattern().notes[6].articulations == kPalmMute);
    CHECK(raster.pattern().notes[0].articulations == 0);  // nicht markiert
    REQUIRE(raster.toggleArticulation(kPalmMute));
    CHECK(gemeldet.back() == QStringLiteral("Palm mute off"));
    CHECK(raster.pattern().notes[1].articulations == 0);

    // mit dem Menue: Together aus dem Untermenue Strum, dann der Haken Harmonic
    QStringList strumEintraege;
    QStringList haken;
    const auto rechtsklick = [&] {
        const QPoint aufNote(raster.xFromStep(4) + 6, raster.yOfPitch(40) + NoteGrid::kRowHeight / 2);
        QContextMenuEvent rechts(QContextMenuEvent::Mouse, aufNote, raster.mapToGlobal(aufNote));
        QCoreApplication::sendEvent(&raster, &rechts);
    };
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        auto* strum = menue.findChild<QMenu*>(QStringLiteral("instrumentStrumMenu"));
        REQUIRE(strum != nullptr);
        QAction* together = nullptr;
        for (QAction* a : strum->actions())
        {
            if (a->isSeparator()) continue;
            strumEintraege << a->text() + (a->isChecked() ? QStringLiteral(" [x]") : QString());
            if (a->text() == QStringLiteral("Together")) together = a;
        }
        for (QAction* a : menue.actions())
            if (a->isCheckable()) haken << a->text();
        return together;
    });
    rechtsklick();
    MESSAGE("Menue Strum: " << strumEintraege.join(QStringLiteral(" | ")).toStdString());
    CHECK(strumEintraege == QStringList{QStringLiteral("Follow hand"), QStringLiteral("Down"), QStringLiteral("Up [x]"),
                                        QStringLiteral("Together"), QStringLiteral("Spread... (30 ms)")});
    // seit Stufe 26d (S-L3 a E) darunter Legato und Slide
    CHECK(haken == QStringList{QStringLiteral("Palm mute"), QStringLiteral("Let ring"), QStringLiteral("Tapping"),
                               QStringLiteral("Harmonic"), QStringLiteral("Legato (hammer-on / pull-off)"),
                               QStringLiteral("Slide")});
    CHECK(strokeAt(raster.pattern(), 0)->art == StrokeKind::Together);
    CHECK(strokeAt(raster.pattern(), 0)->spreadMs == 30.0);
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        for (QAction* a : menue.actions())
            if (a->text() == QStringLiteral("Harmonic")) return a;
        return nullptr;
    });
    rechtsklick();
    CHECK(gemeldet.back() == QStringLiteral("Harmonic on"));
    CHECK(raster.pattern().notes[6].articulations == kHarmonic);

    // Spread... ueber den Dialog: zurueck auf „wie das Muster"
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        for (QAction* a : menue.findChild<QMenu*>(QStringLiteral("instrumentStrumMenu"))->actions())
            if (a->text().startsWith(QStringLiteral("Spread"))) return a;
        return nullptr;
    });
    lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& dialog) {
        CHECK(dialog.objectName() == QStringLiteral("strumSpreadQuestion"));
        auto* wert = dialog.findChild<QDoubleSpinBox*>(QStringLiteral("strumSpreadValue"));
        REQUIRE(wert != nullptr);
        CHECK(wert->value() == 30.0);
        wert->setValue(wert->minimum());
        CHECK(wert->text().startsWith(QStringLiteral("Like the pattern")));
        return static_cast<int>(QDialog::Accepted);
    });
    rechtsklick();
    lumi::ui::setzeDialogBeobachterFuerTests({});
    lumi::ui::setzeMenueBeobachterFuerTests({});
    CHECK(gemeldet.back() == QStringLiteral("Spread: like the pattern"));
    CHECK(strokeAt(raster.pattern(), 0)->spreadMs == -1.0);
    CHECK(strokeAt(raster.pattern(), 0)->art == StrokeKind::Together);

    // ohne Saiten: kein Strum und keine Haken im Menue
    raster.setStrings(StringSet{});
    bool hatStrum = true;
    int hakenOhne = 0;
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        hatStrum = menue.findChild<QMenu*>(QStringLiteral("instrumentStrumMenu")) != nullptr;
        for (QAction* a : menue.actions())
            if (a->isCheckable()) ++hakenOhne;
        return nullptr;
    });
    raster.showPitch(45);
    rechtsklick();
    lumi::ui::setzeMenueBeobachterFuerTests({});
    CHECK_FALSE(hatStrum);
    CHECK(hakenOhne == 0);
    CHECK_FALSE(raster.setStrokeKind(StrokeKind::Ab));

    // M: die Hinweiszeile nennt Pfeile und Kuerzel
    InstrumentEditor editor;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    const QString datei = QDir(ordner.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(gitarre(), datei));
    REQUIRE(editor.showState(probe(datei), QStringLiteral("Mel")));
    const QString hinweis = editor.findChild<QLabel*>(QStringLiteral("instrumentStringHint"))->text();
    CHECK(hinweis.contains(QStringLiteral("Strum lane")));
    CHECK(hinweis.contains(QStringLiteral("PM palm mute")));
    CHECK(hinweis.contains(QString::fromUtf8("◇ harmonic")));
}

TEST_CASE("Loop Instrument Editor Spielweise: H — die Zeile Strum des Musters, im Raster des Loops")
{
    Anwendung anwendung;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    const QString steelDatei = QDir(ordner.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(gitarre(), steelDatei));
    Instrument klavier;
    klavier.title = QStringLiteral("Keys");
    const QString keysDatei = QDir(ordner.path()).filePath(QStringLiteral("keys.lvinst"));
    REQUIRE(saveInstrument(klavier, keysDatei));

    InstrumentEditor editor;  // nicht gezeigt: kein Fenster
    Loop loop = probe(keysDatei);
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    StrumRow* zeile = editor.strumRow();
    REQUIRE(zeile != nullptr);
    CHECK(editor.findChild<QComboBox*>(QStringLiteral("editorStrumHand")) != nullptr);  // die Teile heissen editorStrum…

    // ohne Saiten: keine Zeile Strum
    CHECK(zeile->isHidden());

    // S-W13 a: der Wechsel auf die Gitarre bringt ihre Vorgaben — in einem Schritt fuer Undo
    editor.setInstrument(steelDatei);
    CHECK(gemeldet == QStringList{QStringLiteral("Change instrument")});
    const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };
    CHECK(mel().stringChoice == StringChoice::Hand);
    CHECK(mel().strum.spreadMs == 12.0);
    CHECK(mel().strum.hand == std::vector<Direction>{Direction::Up});
    CHECK_FALSE(zeile->isHidden());
    CHECK(editor.findChild<QComboBox*>(QStringLiteral("instrumentStringChoice"))->currentData().toInt() ==
          static_cast<int>(StringChoice::Hand));

    // H: die Zeile zeigt Strum des Musters, im Raster des Loops: 3/4, 1/2 beat = sechs Stellen
    CHECK(zeile->strum() == mel().strum);
    CHECK(zeile->positions() == 6);
    CHECK(zeile->deviates(0));  // die erste Stelle Up: hinterlegt
    CHECK_FALSE(zeile->deviates(1));

    // ein Klick auf ein Feld dreht es — am Muster, mit Undo
    zeile->flipPosition(1);
    CHECK(gemeldet.back() == QStringLiteral("Change strum"));
    CHECK(mel().strum.hand == std::vector<Direction>{Direction::Up, Direction::Ab});
    CHECK(zeile->deviates(1));
    // Alternate setzt alle zurueck
    zeile->setAlternating();
    CHECK(mel().strum.hand.empty());
    // Spread und Hand
    zeile->setSpread(20.0);
    CHECK(mel().strum.spreadMs == 20.0);
    zeile->setHandGrid(HandGrid::Strike);
    CHECK(mel().strum.grid == HandGrid::Strike);
    CHECK(zeile->positions() == 3);
    const int schritte = static_cast<int>(gemeldet.size());

    // ein zweiter Wechsel: Strum ist geaendert und bleibt, String choice traegt die Vorgabe und folgt
    Instrument nylon = gitarre();
    nylon.title = QStringLiteral("Nylon");
    nylon.strings.choice = StringChoice::PerSound;
    nylon.strings.strum = Strum{};
    const QString nylonDatei = QDir(ordner.path()).filePath(QStringLiteral("nylon.lvinst"));
    REQUIRE(saveInstrument(nylon, nylonDatei));
    editor.setInstrument(nylonDatei);
    CHECK(static_cast<int>(gemeldet.size()) == schritte + 1);
    CHECK(mel().strum.spreadMs == 20.0);
    CHECK(mel().strum.grid == HandGrid::Strike);
    CHECK(mel().stringChoice == StringChoice::PerSound);
    // dasselbe Instrument noch einmal: nichts
    editor.setInstrument(nylonDatei);
    CHECK(static_cast<int>(gemeldet.size()) == schritte + 1);

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_EDITOR_STRUM_BILD"); !ziel.isEmpty())
    {
        Loop bild = probe(steelDatei);
        applyDefaults(*patternIn(bild, QStringLiteral("Mel")), gitarre().strings);
        InstrumentEditor gezeigt;
        REQUIRE(gezeigt.showState(bild, QStringLiteral("Mel")));
        gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
        gezeigt.resize(1280, 560);
        gezeigt.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        QCoreApplication::processEvents();
        gezeigt.grid()->showPitch(46);
        QCoreApplication::processEvents();
        CHECK(gezeigt.grab().save(ziel));
    }
}
