/**
 * @file test_LoopTakteSprung.cpp
 * @brief Loop, S124: Muster ab 1 Takt (B1 a), Repeat when lengthening (B2 a),
 *        die Kopie traegt den Zeitraum des Rahmens (B3 a), ein Klick in den
 *        Zeitstrahl springt (B4 b) — Entscheide Patrik S124
 *
 * Ohne Ton und ohne gezeigtes Fenster; eigene Einstellungen (`LumiVizTest` /
 * `LoopTakteSprung`).
 */

#include <doctest.h>

#include "loop/Selection.hpp"
#include "loop/Editing.hpp"
#include "loop/DrumEditor.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/LoopPlayer.hpp"
#include "loop/BarRuler.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QCoreApplication>
#include <QMouseEvent>
#include <QSettings>

#include <vector>

using namespace lumi::loop;

namespace
{

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopBarsJump"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

void mouse(QWidget& target, QEvent::Type art, QPoint place, Qt::MouseButtons keys, Qt::KeyboardModifiers add)
{
    QMouseEvent event(art, QPointF(place), QPointF(target.mapToGlobal(place)), art == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                         keys, add);
    QCoreApplication::sendEvent(&target, &event);
}

void click(QWidget& target, QPoint place, Qt::KeyboardModifiers add = Qt::NoModifier)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton, add);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::NoButton, add);
}

/// Ein Drum-Muster „D" mit einer Spur und `takte` Takten (16 Schritte je Takt); Schritt `s` mit Wert `w`.
Loop drumLoop(int bars, std::vector<std::pair<int, double>> steps)
{
    Loop loop;
    Pattern d;
    d.name = QStringLiteral("D");
    d.bars = bars;
    d.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    d.rows = {std::vector<double>(static_cast<std::size_t>(bars * 16), 0.0)};
    for (const auto& [s, w] : steps) d.rows[0][static_cast<std::size_t>(s)] = w;
    loop.pattern = {d};
    loop.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("D"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_SUITE("LoopBarsJump")
{
    TEST_CASE("Loop bars: a pattern from 1 bar on; new ones with 4; Repeat when lengthening (B1 a; B2 a)")
    {
        CHECK(kBarsMin == 1);
        CHECK(kBarsNew == 4);
        CHECK(Pattern().bars == kBarsNew);

        // --- Drum: 1 Takt mit zwei Schritten, auf 4 verlaengert — viermal derselbe Takt
        Loop loop = drumLoop(1, {{0, 1.0}, {6, 0.5}});
        REQUIRE(setPatternBars(loop, QStringLiteral("D"), 4, true));
        const Pattern* d = loop.findPattern(QStringLiteral("D"));
        REQUIRE(d != nullptr);
        CHECK(d->bars == 4);
        for (int bar = 0; bar < 4; ++bar)
        {
            CAPTURE(bar);
            CHECK(d->rows[0][static_cast<std::size_t>(bar * 16)] == 1.0);
            CHECK(d->rows[0][static_cast<std::size_t>(bar * 16 + 6)] == 0.5);
            CHECK(d->rows[0][static_cast<std::size_t>(bar * 16 + 1)] == 0.0);
        }
        // --- 3 Takte auf 4: die Takte 1, 2, 3, 1
        loop = drumLoop(3, {{0, 1.0}, {16, 0.7}, {32, 0.4}});
        REQUIRE(setPatternBars(loop, QStringLiteral("D"), 4, true));
        CHECK(loop.findPattern(QStringLiteral("D"))->rows[0][48] == 1.0);
        // --- ohne Wiederholen: Stille wie bisher
        loop = drumLoop(1, {{0, 1.0}});
        REQUIRE(setPatternBars(loop, QStringLiteral("D"), 2, false));
        CHECK(loop.findPattern(QStringLiteral("D"))->rows[0][16] == 0.0);
        // --- kuerzer: schneidet ab, das Wiederholen tut nichts
        loop = drumLoop(4, {{0, 1.0}, {20, 1.0}});
        REQUIRE(setPatternBars(loop, QStringLiteral("D"), 1, true));
        CHECK(loop.findPattern(QStringLiteral("D"))->bars == 1);
        CHECK(loop.findPattern(QStringLiteral("D"))->rows[0].size() == 16u);

        // --- Noten: 1 Takt auf 3, eine Note reicht ueber das Ende des Takts hinaus? Nein — sie wird
        // bei der letzten Wiederholung am Ende des Musters gekuerzt, wenn sie hinausreichte
        Loop notes;
        Pattern mel;
        mel.name = QStringLiteral("M");
        mel.art = PatternKind::Instrument;
        mel.instrument = QStringLiteral("piano");
        mel.bars = 1;
        mel.notes = {{0, 4, 60, 1.0}, {12, 4, 64, 0.5}};
        notes.pattern = {mel};
        notes.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("M"), 0, 1}}}};
        notes.sanitize();
        REQUIRE(setPatternBars(notes, QStringLiteral("M"), 3, true));
        const Pattern* m = notes.findPattern(QStringLiteral("M"));
        REQUIRE(m != nullptr);
        CHECK(m->notes.size() == 6u);
        CHECK(findNote(*m, {16, 60}) >= 0);
        CHECK(findNote(*m, {28, 64}) >= 0);
        CHECK(findNote(*m, {44, 64}) >= 0);
        CHECK(m->notes[static_cast<std::size_t>(findNote(*m, {44, 64}))].length == 4);  // endet genau mit dem Muster

        // --- ein neuer Clip ist 4 Takte lang
        Loop empty;
        (void)addChannel(empty);
        REQUIRE(newClip(empty, 0, 0, PatternKind::Drumkit) == 0);
        CHECK(empty.pattern[0].bars == kBarsNew);
    }

    TEST_CASE("Loop bars: the check mark Repeat when lengthening in both editors (B2 a)")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;  // leer: der Haken ist an (die Vorgabe)
        CHECK(repeatWhenLengthening());

        DrumEditor editor;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString&) { editor.setLoop(fresh); });
        REQUIRE(editor.showPattern(drumLoop(1, {{0, 1.0}, {8, 0.6}}), QStringLiteral("D")));
        auto* checkBox = editor.findChild<QCheckBox*>(QStringLiteral("drumRepeatBars"));
        REQUIRE(checkBox != nullptr);
        CHECK(checkBox->isChecked());
        editor.setBars(2);
        CHECK(editor.loop().findPattern(QStringLiteral("D"))->rows[0][24] == 0.6);
        // aus: die neuen Takte bleiben leer — und der Instrument-Editor sieht dieselbe Stellung
        checkBox->setChecked(false);
        CHECK_FALSE(repeatWhenLengthening());
        editor.setBars(3);
        CHECK(editor.loop().findPattern(QStringLiteral("D"))->rows[0][32] == 0.0);
        InstrumentEditor instrument;
        auto* otherCheckBox = instrument.findChild<QCheckBox*>(QStringLiteral("instrumentRepeatBars"));
        REQUIRE(otherCheckBox != nullptr);
        CHECK_FALSE(otherCheckBox->isChecked());
        // das Feld Bars geht bis 1 hinunter
        editor.setBars(1);
        CHECK(editor.loop().findPattern(QStringLiteral("D"))->bars == 1);
    }

    TEST_CASE("Loop copy: the time span of the frame goes along — empty edges too (B3 a)")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        // --- das Modell: mit Zeitraum beginnt die Kopie am Rahmen
        Pattern mel;
        mel.art = PatternKind::Instrument;
        mel.bars = 4;
        mel.notes = {{4, 2, 60, 1.0}, {10, 1, 62, 1.0}};
        NoteCopy without = copyNotes(mel, {{4, 60}, {10, 62}});
        CHECK(without.steps == 7);  // von der ersten Note bis zum Ende der letzten
        CHECK(without.notes.front().step == 0);
        NoteCopy with = copyNotes(mel, {{4, 60}, {10, 62}}, std::pair<int, int>{0, 16});
        CHECK(with.steps == 16);
        CHECK(with.notes.front().step == 4);

        // --- das Noten-Raster: Shift+Ziehen ueber Takt 1, darin eine Note bei Schritt 4
        NoteGrid grid;
        grid.resize(NoteGrid::kKeyboardWidth + 70 * NoteGrid::kStepWidth, 420);
        grid.setPattern(mel, 4, 4);
        grid.showPitch(61);
        Pattern mostRecent = mel;
        QObject::connect(&grid, &NoteGrid::changed, &grid, [&](const Pattern& fresh, const QString&) {
            mostRecent = fresh;
            grid.setPattern(fresh, 4, 4);
        });
        const int y = grid.yOfPitch(60) + 3;
        mouse(grid, QEvent::MouseButtonPress, QPoint(grid.xFromStep(0) + 1, y), Qt::LeftButton, Qt::ShiftModifier);
        mouse(grid, QEvent::MouseMove, QPoint(grid.xFromStep(16) - 1, y + 4), Qt::LeftButton, Qt::ShiftModifier);
        mouse(grid, QEvent::MouseButtonRelease, QPoint(grid.xFromStep(16) - 1, y + 4), Qt::NoButton, Qt::ShiftModifier);
        REQUIRE(grid.marked() == std::vector<NotePlace>{{4, 60}});
        REQUIRE(grid.timeSpan().has_value());
        CHECK(*grid.timeSpan() == std::pair<int, int>{0, 16});
        REQUIRE(grid.copy());
        grid.setInsertMarker(16);
        REQUIRE(grid.paste());
        CHECK(findNote(mostRecent, {20, 60}) >= 0);  // 4 hinter dem Anfang des Rahmens, nicht am Rahmen
        CHECK(grid.insertMarker() == 32);       // um die Breite des Rahmens weiter
        // Ctrl+A: das ganze Muster ist der Zeitraum
        grid.markAll();
        CHECK(*grid.timeSpan() == std::pair<int, int>{0, 64});
        // eine Note einzeln markiert: kein Zeitraum mehr — die Kopie beginnt an der Note
        grid.mark({{4, 60}});
        CHECK_FALSE(grid.timeSpan().has_value());

        // --- das Drum-Raster: ein Rahmen mit leeren Raendern (Befund Patrik S124) — der Versatz stimmt
        Loop loop = drumLoop(4, {{4, 1.0}, {9, 0.5}});
        StepGrid drum;
        drum.setPattern(*loop.findPattern(QStringLiteral("D")), 4, 4);
        std::vector<StepPlace> frame;
        for (int s = 0; s < 16; ++s) frame.push_back({0, s});  // Takt 1, Schritt 0 und 15 leer
        drum.mark(frame);
        REQUIRE(drum.copy());
        drum.setInsertMarker(16);
        REQUIRE(drum.paste());
        CHECK(drum.pattern().rows[0][20] == 1.0);
        CHECK(drum.pattern().rows[0][25] == 0.5);
        CHECK(drum.pattern().rows[0][16] == 0.0);
        CHECK(drum.insertMarker() == 32);
    }

    TEST_CASE("Loop jump: click into the ruler and into the bar row; two markers in the editors (B4 b)")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        // --- Drum-Raster: Klick = Abspielstelle, Shift+Klick = Einfuegemarke
        Loop loop = drumLoop(4, {{0, 1.0}});
        StepGrid drum;
        drum.resize(drum.sizeHint());
        drum.setPattern(*loop.findPattern(QStringLiteral("D")), 4, 4);
        std::vector<int> selected;
        QObject::connect(&drum, &StepGrid::playheadSelected, &drum, [&](int s) { selected.push_back(s); });
        CHECK(drum.playhead() == 0);
        click(drum, QPoint(drum.xFromStep(8) + 3, 5));
        CHECK(drum.playhead() == 8);
        CHECK(drum.insertMarker() == 0);
        CHECK(selected == std::vector<int>{8});
        click(drum, QPoint(drum.xFromStep(8) + 3, 5));  // derselbe Schritt noch einmal: wieder springen
        CHECK(selected == std::vector<int>{8, 8});
        click(drum, QPoint(drum.xFromStep(20) + 3, 5), Qt::ShiftModifier);
        CHECK(drum.insertMarker() == 20);
        CHECK(drum.playhead() == 8);
        // ein kuerzeres Muster: die Abspielstelle bleibt im Muster
        Pattern brief = *loop.findPattern(QStringLiteral("D"));
        brief.bars = 1;
        brief.rows[0].resize(16);
        drum.setPlayhead(40);
        drum.setPattern(brief, 4, 4);
        CHECK(drum.playhead() == 15);

        // --- Noten-Raster: dasselbe
        Pattern mel;
        mel.art = PatternKind::Instrument;
        mel.bars = 4;
        NoteGrid notes;
        notes.resize(NoteGrid::kKeyboardWidth + 70 * NoteGrid::kStepWidth, 420);
        notes.setPattern(mel, 4, 4);
        click(notes, QPoint(notes.xFromStep(12) + 2, 5));
        CHECK(notes.playhead() == 12);
        CHECK(notes.insertMarker() == 0);
        click(notes, QPoint(notes.xFromStep(24) + 1, 5), Qt::ShiftModifier);
        CHECK(notes.insertMarker() == 24);
        CHECK(notes.playhead() == 12);

        // --- die Taktachse: ein Klick ins Lineal waehlt eine Stelle in Schritten
        BarRuler axis;
        axis.resize(900, 260);
        Loop longLength = drumLoop(4, {{0, 1.0}});
        longLength.channels[0].clips = {{QStringLiteral("D"), 0, 2}};  // zwei Durchgaenge: 8 Takte
        longLength.sanitize();
        axis.setLoop(longLength, true);
        std::vector<int> positions;
        QObject::connect(&axis, &BarRuler::positionSelected, &axis, [&](int s) { positions.push_back(s); });
        // auf die Linie: seit dem breiteren Kopf (27e-2) ist ein Pixel daneben schon ueber einen halben Schritt
        click(axis, QPoint(axis.xOfBar(2), 5));
        REQUIRE(positions.size() == 1u);
        CHECK(positions[0] == 32);  // Takt 3 beginnt bei Schritt 32
        mouse(axis, QEvent::MouseButtonPress, QPoint(axis.xOfBar(1) + 1, 5), Qt::LeftButton, Qt::NoModifier);
        mouse(axis, QEvent::MouseMove, QPoint(axis.xOfBar(5) + 1, 5), Qt::LeftButton, Qt::NoModifier);
        mouse(axis, QEvent::MouseButtonRelease, QPoint(axis.xOfBar(5) + 1, 5), Qt::NoButton, Qt::NoModifier);
        CHECK(positions.back() == 80);  // Ziehen: die Stelle folgt
        CHECK(axis.stepAtX(axis.xOfBar(100)) == longLength.passSteps());  // nicht ueber das Ende

        // --- das Panel: die Startstelle steht als Marke im Lineal
        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        LoopPanel panel(services);
        panel.fresh();
        panel.setLoop(longLength);
        CHECK(panel.startPosition() == 0);
        Q_EMIT panel.barRuler()->positionSelected(48);
        CHECK(panel.startPosition() == 48);
        CHECK(panel.barRuler()->startMarker() == 48.0);
        CHECK_FALSE(panel.play());  // ohne Audio-Engine spielt nichts — die Stelle bleibt
        CHECK(panel.startPosition() == 48);

        // --- der Spieler springt nur, wenn er spielt
        LoopPlayer loopPlayer;
        CHECK_FALSE(loopPlayer.jumpTo(8.0));
    }
}
