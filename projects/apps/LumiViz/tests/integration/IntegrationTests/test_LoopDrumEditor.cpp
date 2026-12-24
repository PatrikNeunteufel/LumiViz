/**
 * @file test_LoopDrumEditor.cpp
 * @brief Loop, Stufe 6b: der Drum-Editor — die Funktionen auf dem Muster
 *        (`loop/Bearbeiten`), das Schritt-Raster und das Fenster des Editors,
 *        dazu der Weg ueber das Panel mit Undo
 *        (docs/audio/Loop_Konzept.md §4d)
 *
 * Ohne Ton und ohne Fenster: Raster, Editor und Panel werden nicht gezeigt,
 * die Maus kommt als Ereignis. „Play pattern" und die Spitze der Summe stehen
 * in `test_LoopSpieler.cpp` (dort gibt es die Engine aus Pappe).
 */

#include <doctest.h>

#include "FakeRecording.hpp"
#include "loop/RecordingWindow.hpp"
#include "loop/Editing.hpp"
#include "loop/DrumEditor.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/Kit.hpp"  // bibliotheksKlaenge
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/Sample.hpp"
#include "loop/SignalPath.hpp"
#include "loop/BarRuler.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QKeyEvent>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QToolButton>

#include <memory>
#include <vector>

using namespace lumi::loop;

namespace
{

/// Eine Basis „Grund" (4 Takte, 16 Schritte je Takt) mit Kick und Snare, in
/// Drums zweimal hintereinander (0 bis 8) und einmal ab Takt 8; dahinter in
/// Drums eine zweite Basis „Fill" ab Takt 12.
Loop probe()
{
    Loop loop;
    Pattern reason;
    reason.name = QStringLiteral("Grund");
    reason.bars = 4;
    reason.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
                    {QStringLiteral("Snare"), QStringLiteral("kit:snare"), 0.8, 0.0, false}};
    reason.rows = {std::vector<double>(64, 0.0), std::vector<double>(64, 0.0)};
    for (int bar = 0; bar < 4; ++bar)
    {
        reason.rows[0][static_cast<std::size_t>(bar * 16)] = 1.0;       // Schlag 1
        reason.rows[0][static_cast<std::size_t>(bar * 16 + 8)] = 0.5;   // Schlag 3
        reason.rows[1][static_cast<std::size_t>(bar * 16 + 4)] = 1.0;   // Schlag 2
        reason.rows[1][static_cast<std::size_t>(bar * 16 + 13)] = 0.7;  // im Schlag 4, zweites Sechzehntel
    }
    Pattern fill;
    fill.name = QStringLiteral("Fill");
    fill.bars = 4;
    loop.pattern = {reason, fill};
    loop.channels = {{QStringLiteral("Drums"),
                     true,
                     {{QStringLiteral("Grund"), 0, 1}, {QStringLiteral("Grund"), 4, 1}, {QStringLiteral("Fill"), 12, 1}}},
                    {QStringLiteral("Perc"), true, {{QStringLiteral("Grund"), 8, 1}}}};
    loop.sanitize();  // seit Stufe 15l: die Kennungen der Kanaele
    return loop;
}

bool isInOrder(const Loop& loop)
{
    Loop sanitized = loop;
    QStringList report;
    sanitized.sanitize(&report);
    return report.isEmpty() && sanitized == loop;
}

void mouse(QWidget& target, QEvent::Type art, QPoint place, Qt::MouseButton pianoKey, Qt::MouseButtons keys)
{
    QMouseEvent event(art, QPointF(place), QPointF(target.mapToGlobal(place)), pianoKey, keys, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &event);
}

void click(QWidget& target, QPoint place)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton);
}

/// Ein Klick mit gedrueckter Shift-Taste (in der Zeile der Takte: die Einfuegemarke, B4 b).
void shiftClick(QWidget& target, QPoint place)
{
    for (const auto& [art, keys] : {std::pair{QEvent::MouseButtonPress, Qt::MouseButtons(Qt::LeftButton)},
                                      std::pair{QEvent::MouseButtonRelease, Qt::MouseButtons(Qt::NoButton)}})
    {
        QMouseEvent event(art, QPointF(place), QPointF(target.mapToGlobal(place)), Qt::LeftButton, keys, Qt::ShiftModifier);
        QCoreApplication::sendEvent(&target, &event);
    }
}

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopDrumEditor"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

}  // namespace

TEST_SUITE("LoopDrumEditor")
{
    TEST_CASE("Loop editing: detach a clip from its base")
    {
        Loop loop = probe();
        REQUIRE(isInOrder(loop));
        CHECK(baseUsers(loop, QStringLiteral("Grund")) == 3);
        CHECK(newBaseFrom(loop, 0, 1) == QStringLiteral("Grund 2"));
        CHECK(loop.channels[0].clips[1].pattern == QStringLiteral("Grund 2"));
        CHECK(baseUsers(loop, QStringLiteral("Grund")) == 2);
        REQUIRE(loop.findPattern(QStringLiteral("Grund 2")) != nullptr);
        // die Kopie traegt denselben Inhalt
        Pattern copy = *loop.findPattern(QStringLiteral("Grund 2"));
        copy.name = QStringLiteral("Grund");
        CHECK(copy == *loop.findPattern(QStringLiteral("Grund")));
        // der naechste freie Name
        CHECK(newBaseFrom(loop, 1, 0) == QStringLiteral("Grund 3"));
        // der letzte Clip der Basis: das Original geht mit
        CHECK(newBaseFrom(loop, 0, 0) == QStringLiteral("Grund 4"));
        CHECK(loop.findPattern(QStringLiteral("Grund")) == nullptr);
        CHECK(newBaseFrom(loop, 0, 9).isEmpty());
        CHECK(isInOrder(loop));
    }

    TEST_CASE("Loop editing: the length of the pattern — its clips grow along and clips behind move on")
    {
        Loop loop = probe();
        REQUIRE(setPatternBars(loop, QStringLiteral("Grund"), 6));
        const Pattern* reason = loop.findPattern(QStringLiteral("Grund"));
        REQUIRE(reason != nullptr);
        CHECK(reason->bars == 6);
        CHECK(reason->rows[0].size() == 96);
        CHECK(reason->rows[0][48] == 1.0);  // was da war, bleibt
        CHECK(reason->rows[0][64] == 0.0);  // angehaengt wird Stille
        // Drums: 0 bis 6, dann 6 bis 12 (rueckt von 4), Fill bleibt bei 12
        CHECK(loop.channels[0].clips[0].startBar == 0);
        CHECK(loop.channels[0].clips[1].startBar == 6);
        CHECK(loop.channels[0].clips[2].startBar == 12);
        CHECK(loop.channels[1].clips[0].startBar == 8);
        CHECK(isInOrder(loop));

        // noch laenger: jetzt rueckt auch Fill
        REQUIRE(setPatternBars(loop, QStringLiteral("Grund"), 8));
        CHECK(loop.channels[0].clips[1].startBar == 8);
        CHECK(loop.channels[0].clips[2].startBar == 16);
        // kuerzer schneidet hinten ab; die Clips bleiben, wo sie sind
        REQUIRE(setPatternBars(loop, QStringLiteral("Grund"), 4));
        CHECK(loop.findPattern(QStringLiteral("Grund"))->rows[0].size() == 64);
        CHECK(loop.channels[0].clips[1].startBar == 8);
        // in ihren Grenzen
        REQUIRE(setPatternBars(loop, QStringLiteral("Grund"), 0));
        CHECK(loop.findPattern(QStringLiteral("Grund"))->bars == kBarsMin);
        REQUIRE(setPatternBars(loop, QStringLiteral("Grund"), 999));
        CHECK(loop.findPattern(QStringLiteral("Grund"))->bars == kBarsMax);
        CHECK_FALSE(setPatternBars(loop, QStringLiteral("gibt es nicht"), 8));
        CHECK(isInOrder(loop));
    }

    TEST_CASE("Loop editing: the grid — every step stays at its position in the bar where it still exists")
    {
        Loop loop = probe();
        CHECK_FALSE(setGrid(loop, 4, 4));  // schon so
        // groeber: zwei Schritte je Schlag — die Achtel bleiben, die Sechzehntel dazwischen gehen
        REQUIRE(setGrid(loop, 4, 2));
        CHECK(loop.stepsPerBar() == 8);
        const Pattern* reason = loop.findPattern(QStringLiteral("Grund"));
        REQUIRE(reason->rows[0].size() == 32);
        CHECK(reason->rows[0][0] == 1.0);   // Schlag 1
        CHECK(reason->rows[0][4] == 0.5);   // Schlag 3
        CHECK(reason->rows[1][2] == 1.0);   // Schlag 2
        CHECK(reason->rows[1][6] == 0.0);   // das zweite Sechzehntel im Schlag 4 gibt es nicht mehr
        CHECK(reason->rows[1][7] == 0.0);
        CHECK(isInOrder(loop));

        // feiner: jeder Schritt steht, wo er stand
        Loop fine = probe();
        REQUIRE(setGrid(fine, 4, 8));
        const Pattern* f = fine.findPattern(QStringLiteral("Grund"));
        REQUIRE(f->rows[1].size() == 128);
        CHECK(f->rows[1][8] == 1.0);    // Schlag 2
        CHECK(f->rows[1][26] == 0.7);   // Schlag 4, zweites Sechzehntel = drittes Zweiunddreissigstel
        CHECK(f->rows[1][25] == 0.0);
        CHECK(isInOrder(fine));

        // weniger Schlaege je Takt: der vierte Schlag faellt weg, die ersten drei bleiben
        Loop three = probe();
        REQUIRE(setGrid(three, 3, 4));
        const Pattern* d = three.findPattern(QStringLiteral("Grund"));
        REQUIRE(d->rows[0].size() == 48);
        CHECK(d->rows[0][0] == 1.0);
        CHECK(d->rows[0][8] == 0.5);
        CHECK(d->rows[0][12] == 1.0);  // der naechste Takt beginnt jetzt hier
        CHECK(d->rows[1][4] == 1.0);
        CHECK(isInOrder(three));
        // in ihren Grenzen
        REQUIRE(setGrid(three, 99, 0));
        CHECK(three.beatsPerBar == kGridMax);
        CHECK(three.stepsPerBeat == 1);
    }

    TEST_CASE("Loop editing: append and remove tracks")
    {
        Loop loop = probe();
        const QStringList kit = {QStringLiteral("kit:clap"), QStringLiteral("kit:kick"), QStringLiteral("kit:snare")};
        CHECK(addTrack(loop, QStringLiteral("Grund"), kit) == 2);
        const Pattern* reason = loop.findPattern(QStringLiteral("Grund"));
        CHECK(reason->lanes[2].name == QStringLiteral("Track 1"));
        CHECK(reason->lanes[2].sound == QStringLiteral("kit:clap"));  // der erste, den das Muster noch nicht spielt
        CHECK(reason->rows[2].size() == 64);
        CHECK(addTrack(loop, QStringLiteral("Grund"), kit) == 3);
        reason = loop.findPattern(QStringLiteral("Grund"));
        CHECK(reason->lanes[3].name == QStringLiteral("Track 2"));
        CHECK(reason->lanes[3].sound.isEmpty());  // alle vergeben
        // ein leeres Muster bekommt seine erste Spur
        CHECK(addTrack(loop, QStringLiteral("Fill"), {}) == 0);
        CHECK(addTrack(loop, QStringLiteral("gibt es nicht"), kit) == -1);
        CHECK(isInOrder(loop));

        CHECK(deleteTrack(loop, QStringLiteral("Grund"), 0));
        reason = loop.findPattern(QStringLiteral("Grund"));
        REQUIRE(reason->lanes.size() == 3);
        CHECK(reason->lanes[0].name == QStringLiteral("Snare"));
        CHECK(reason->rows[0][4] == 1.0);  // ihre Zeile ist mitgekommen
        CHECK_FALSE(deleteTrack(loop, QStringLiteral("Grund"), 3));
        CHECK(isInOrder(loop));
    }

    TEST_CASE("Step grid: a click toggles; dragging paints; at the bottom the volume is dragged")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        StepGrid grid;  // nicht gezeigt: kein Fenster
        const Loop loop = probe();
        grid.setPattern(loop.pattern[0], 4, 4);
        CHECK_FALSE(grid.grab().isNull());

        int changes = 0;
        QString mostRecent;
        QObject::connect(&grid, &StepGrid::changed, &grid, [&](const Pattern&, const QString& was) {
            ++changes;
            mostRecent = was;
        });
        int selected = -1;
        QObject::connect(&grid, &StepGrid::trackSelected, &grid, [&](int track) { selected = track; });

        // Geometrie: 64 Schritte, zwischen den Schlaegen mehr Luft
        const int wide = StepGrid::kStepWidth + StepGrid::kStepGap;
        CHECK(grid.xFromStep(1) - grid.xFromStep(0) == wide);
        CHECK(grid.xFromStep(4) - grid.xFromStep(3) == wide + StepGrid::kBeatGap);
        CHECK(grid.stepAt(grid.xFromStep(13) + 3) == 13);
        CHECK(grid.stepAt(grid.xFromStep(3) + StepGrid::kStepWidth + 1) == -1);  // die Luecke
        CHECK(grid.stepAt(grid.xFromStep(63) + 3) == 63);
        CHECK(grid.stepAt(grid.xFromStep(64) + 3) == -1);
        CHECK(grid.sizeHint().width() > 64 * wide);
        CHECK(grid.loudnessTop() == grid.yFromTrack(2) + StepGrid::kGapHeight);
        CHECK(grid.track() == 0);  // die erste Spur ist angeklickt

        const auto cell = [&](int track, int step) {
            return QPoint(grid.xFromStep(step) + 4, grid.yFromTrack(track) + StepGrid::kRowHeight / 2);
        };

        // ein freier Schritt geht an, mit voller Lautstaerke — und die Spur ist gewaehlt
        click(grid, cell(1, 2));
        CHECK(changes == 1);
        CHECK(mostRecent == QStringLiteral("Edit steps"));
        CHECK(grid.pattern().rows[1][2] == 1.0);
        CHECK(selected == 1);
        CHECK(grid.track() == 1);
        // ein gesetzter geht aus
        click(grid, cell(1, 4));
        CHECK(grid.pattern().rows[1][4] == 0.0);
        CHECK(changes == 2);

        // ziehen malt: von einem freien Schritt aus gehen alle ueberfahrenen an, einmal gemeldet
        mouse(grid, QEvent::MouseButtonPress, cell(0, 1), Qt::LeftButton, Qt::LeftButton);
        mouse(grid, QEvent::MouseMove, cell(0, 2), Qt::NoButton, Qt::LeftButton);
        mouse(grid, QEvent::MouseMove, cell(0, 3), Qt::NoButton, Qt::LeftButton);
        mouse(grid, QEvent::MouseMove, cell(1, 3), Qt::NoButton, Qt::LeftButton);  // in die Zeile daneben: es bleibt bei der Spur
        mouse(grid, QEvent::MouseButtonRelease, cell(0, 3), Qt::LeftButton, Qt::NoButton);
        CHECK(changes == 3);
        CHECK(grid.pattern().rows[0][1] == 1.0);
        CHECK(grid.pattern().rows[0][2] == 1.0);
        CHECK(grid.pattern().rows[0][3] == 1.0);
        CHECK(grid.pattern().rows[1][3] == 0.0);
        // von einem gesetzten aus gehen sie aus; ein Schritt mit halber Lautstaerke auch
        mouse(grid, QEvent::MouseButtonPress, cell(0, 8), Qt::LeftButton, Qt::LeftButton);
        mouse(grid, QEvent::MouseMove, cell(0, 3), Qt::NoButton, Qt::LeftButton);
        mouse(grid, QEvent::MouseButtonRelease, cell(0, 3), Qt::LeftButton, Qt::NoButton);
        CHECK(grid.pattern().rows[0][8] == 0.0);
        CHECK(grid.pattern().rows[0][3] == 0.0);
        CHECK(grid.pattern().rows[0][2] == 1.0);  // nicht ueberfahren (die Maus sprang)
        CHECK(changes == 4);

        // die Lautstaerke je Schritt der angeklickten Spur (Kick): oben voll, in der Mitte halb, ganz unten aus
        REQUIRE(grid.track() == 0);
        const int top = grid.loudnessTop();
        const int high = StepGrid::kLoudnessHeight;
        click(grid, QPoint(grid.xFromStep(0) + 4, top + 3 + (high - 6) / 2));
        CHECK(mostRecent == QStringLiteral("Change step volume"));
        CHECK(grid.pattern().rows[0][0] == doctest::Approx(0.5).epsilon(0.05));
        click(grid, QPoint(grid.xFromStep(5) + 4, top + 3));  // ein freier Schritt: er geht an
        CHECK(grid.pattern().rows[0][5] == doctest::Approx(1.0));
        click(grid, QPoint(grid.xFromStep(5) + 4, top + high - 2));
        CHECK(grid.pattern().rows[0][5] == 0.0);
        const int previous = changes;
        click(grid, QPoint(grid.xFromStep(6) + 4, top + high - 2));  // aus bleibt aus: nichts zu melden
        CHECK(changes == previous);

        grid.setMarker(17.5);
        CHECK_FALSE(grid.grab().isNull());
    }

    TEST_CASE("Drum editor: mark; copy; insert; shift and rotate several steps")
    {
        // Stufe 13b (S113), Skizze §4i; Entscheide V1 a, V2 a, V3 a.
        // probe(): je Takt Kick auf Schritt 0 (1,0) und 8 (0,5), Snare auf 4 (1,0) und 13 (0,7)
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        DrumEditor editor;  // nicht gezeigt: kein Fenster
        int changes = 0;
        QString mostRecent;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
            ++changes;
            mostRecent = was;
            editor.setLoop(fresh);  // wie das Panel: die Fassung kommt zurueck
        });
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        StepGrid& grid = *editor.grid();
        auto* row = editor.findChild<QLabel*>(QStringLiteral("drumSelection"));
        REQUIRE(row != nullptr);
        const auto kick = [&editor](int step) {
            return editor.loop().findPattern(QStringLiteral("Grund"))->rows[0][static_cast<std::size_t>(step)];
        };
        const auto snare = [&editor](int step) {
            return editor.loop().findPattern(QStringLiteral("Grund"))->rows[1][static_cast<std::size_t>(step)];
        };
        const auto place = [&grid](int track, int step) {
            return QPoint(grid.xFromStep(step) + 3, grid.yFromTrack(track) + 10);
        };
        const auto mouseWith = [&grid](QEvent::Type art, QPoint wo, Qt::MouseButtons keys, Qt::KeyboardModifiers add) {
            QMouseEvent event(art, QPointF(wo), QPointF(grid.mapToGlobal(wo)),
                                 art == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, keys, add);
            QCoreApplication::sendEvent(&grid, &event);
        };
        const auto pianoKey = [&grid](int key, Qt::KeyboardModifiers add = Qt::NoModifier) {
            QKeyEvent event(QEvent::KeyPress, key, add);
            QCoreApplication::sendEvent(&grid, &event);
        };
        const auto frame = [&](int trackFrom, int stepFrom, int trackTo, int stepTo) {
            mouseWith(QEvent::MouseButtonPress, place(trackFrom, stepFrom), Qt::LeftButton, Qt::ShiftModifier);
            mouseWith(QEvent::MouseMove, place(trackTo, stepTo), Qt::LeftButton, Qt::ShiftModifier);
            mouseWith(QEvent::MouseButtonRelease, place(trackTo, stepTo), Qt::NoButton, Qt::ShiftModifier);
        };

        // ohne Auswahl sagt die Zeile, wie man markiert
        CHECK(row->text().startsWith(QStringLiteral("Shift+drag selects steps")));
        CHECK(grid.insertMarker() == 0);

        SUBCASE("Shift+drag marks a range and Ctrl+click a step; none of it changes the pattern")
        {
            frame(0, 0, 1, 15);
            CHECK(grid.marked().size() == 32u);  // der ganze Bereich, auch die leeren Schritte
            CHECK(grid.isMarked(1, 7));
            CHECK(row->text().startsWith(QStringLiteral("32 steps in 2 tracks selected")));
            // von rechts unten nach links oben gezogen ist es derselbe Bereich
            frame(1, 15, 0, 0);
            CHECK(grid.marked().size() == 32u);
            // Ctrl+Klick nimmt einen heraus und einen dazu
            mouseWith(QEvent::MouseButtonPress, place(0, 3), Qt::LeftButton, Qt::ControlModifier);
            mouseWith(QEvent::MouseButtonRelease, place(0, 3), Qt::NoButton, Qt::ControlModifier);
            CHECK(grid.marked().size() == 31u);
            CHECK_FALSE(grid.isMarked(0, 3));
            mouseWith(QEvent::MouseButtonPress, place(1, 40), Qt::LeftButton, Qt::ControlModifier);
            mouseWith(QEvent::MouseButtonRelease, place(1, 40), Qt::NoButton, Qt::ControlModifier);
            CHECK(grid.isMarked(1, 40));
            CHECK(changes == 0);
            CHECK(kick(3) == 0.0);  // der Ctrl+Klick hat den Schritt nicht gesetzt
            // ein Klick ohne Taste setzt weiter einen Schritt — die Marken bleiben
            click(grid, place(0, 3));
            CHECK(kick(3) == 1.0);
            CHECK(grid.marked().size() == 32u);
            pianoKey(Qt::Key_Escape);
            CHECK(grid.marked().empty());
            pianoKey(Qt::Key_A, Qt::ControlModifier);
            CHECK(grid.marked().size() == 128u);
        }
        SUBCASE("Ctrl+C and Ctrl+V: the copy replaces the range at the insert marker and the marker moves on")
        {
            click(grid, place(0, 33));  // im dritten Takt ein Schritt, den der erste nicht hat
            REQUIRE(kick(33) == 1.0);
            frame(0, 0, 1, 15);
            pianoKey(Qt::Key_C, Qt::ControlModifier);
            CHECK(grid.hasCopy());
            // Shift+Klick in die Zeile der Takte setzt die Marke (B4 b; ein Klick setzt die Abspielstelle)
            shiftClick(grid, QPoint(grid.xFromStep(32) + 3, 5));
            CHECK(grid.insertMarker() == 32);
            const int previous = changes;
            pianoKey(Qt::Key_V, Qt::ControlModifier);
            CHECK(changes == previous + 1);
            CHECK(mostRecent == QStringLiteral("Paste steps"));
            CHECK(kick(33) == 0.0);  // V1 a: wo die Kopie leer ist, ist es danach leer
            CHECK(kick(32) == 1.0);
            CHECK(snare(45) == 0.7);
            CHECK(grid.insertMarker() == 48);
            CHECK(grid.marked().size() == 32u);  // markiert ist, was eingefuegt wurde
            CHECK(grid.isMarked(0, 32));
            CHECK(isInOrder(editor.loop()));
            // hinter dem Ende passt nichts mehr: der Editor sagt es
            shiftClick(grid, QPoint(grid.xFromStep(63) + StepGrid::kStepWidth + 2, 5));
            CHECK(grid.insertMarker() == 64);
            pianoKey(Qt::Key_V, Qt::ControlModifier);
            CHECK(changes == previous + 1);
            CHECK(grid.message() == QStringLiteral("4 step(s) did not fit into the pattern"));
            CHECK(row->text().startsWith(QStringLiteral("4 step(s) did not fit into the pattern")));
            // halb ueber das Ende: der vordere Teil kommt, der Rest wird gezaehlt
            grid.setInsertMarker(56);
            pianoKey(Qt::Key_V, Qt::ControlModifier);
            CHECK(kick(56) == 1.0);
            CHECK(grid.message() == QStringLiteral("2 step(s) did not fit into the pattern"));
        }
        SUBCASE("adding leaves what is set at the target; Ctrl+X clears the source")
        {
            click(grid, place(0, 33));
            frame(0, 0, 0, 15);  // nur die Kick im ersten Takt
            pianoKey(Qt::Key_X, Qt::ControlModifier);
            CHECK(mostRecent == QStringLiteral("Clear steps"));
            CHECK(kick(0) == 0.0);
            CHECK(kick(8) == 0.0);
            // die Kopie (Kick auf 0 und 8) zwei Schritte hinter den Taktanfang: auf 34 und 42
            grid.setInsertMarker(34);
            pianoKey(Qt::Key_V, Qt::ControlModifier | Qt::ShiftModifier);
            CHECK(mostRecent == QStringLiteral("Paste steps, keep existing"));
            CHECK(kick(34) == 1.0);
            CHECK(kick(42) == 0.5);
            CHECK(kick(33) == 1.0);  // lag im Bereich der Kopie auf einem leeren Schritt — und bleibt
            CHECK(kick(40) == 0.5);
            CHECK(snare(36) == 1.0); // die Snare war nicht in der Kopie
        }
        SUBCASE("scattered steps: only their positions are written (V2 a)")
        {
            grid.mark({{0, 0}, {0, 8}});
            REQUIRE(grid.copy());
            click(grid, place(0, 20));  // zwischen den Zielen ein Schritt
            REQUIRE(grid.insertAt({0, 17}, true));
            CHECK(kick(17) == 1.0);
            CHECK(kick(25) == 0.5);
            CHECK(kick(20) == 1.0);  // unberuehrt
            CHECK(grid.marked() == std::vector<StepPlace>{{0, 17}, {0, 25}});
            // Paste here in eine andere Spur
            REQUIRE(grid.insertAt({1, 0}, true));
            CHECK(snare(0) == 1.0);
            CHECK(snare(8) == 0.5);
        }
        SUBCASE("the arrow keys shift — what is passed over on the way stays; at the edge it ends")
        {
            grid.mark({{0, 0}});
            for (int i = 0; i < 8; ++i) pianoKey(Qt::Key_Right);
            CHECK(mostRecent == QStringLiteral("Move steps"));
            CHECK(changes == 8);
            CHECK(kick(0) == 0.0);
            CHECK(kick(8) == 1.0);  // liegt jetzt auf der leisen Kick von Schritt 8
            pianoKey(Qt::Key_Right);
            CHECK(kick(9) == 1.0);
            CHECK(kick(8) == 0.5);  // die ueberfahrene ist wieder da
            CHECK(grid.marked() == std::vector<StepPlace>{{0, 9}});
            pianoKey(Qt::Key_Down);
            CHECK(snare(9) == 1.0);
            CHECK(kick(9) == 0.0);
            // am Rand: unter der Snare ist keine Spur mehr (V3 a)
            const int previous = changes;
            pianoKey(Qt::Key_Down);
            CHECK(changes == previous);
            CHECK(snare(9) == 1.0);
            // links am Anfang ebenso, fuer die ganze Auswahl
            grid.mark({{0, 16}, {1, 20}, {1, 0}});
            pianoKey(Qt::Key_Left);
            CHECK(changes == previous);
            CHECK(kick(16) == 1.0);
            CHECK(isInOrder(editor.loop()));
        }
        SUBCASE("Alt+arrow rotates in a circle; Del clears; Ctrl+D appends the selection once more")
        {
            grid.mark({{1, 61}});  // die leise Snare im letzten Takt
            for (int i = 0; i < 3; ++i) pianoKey(Qt::Key_Right, Qt::AltModifier);
            CHECK(mostRecent == QStringLiteral("Rotate steps"));
            CHECK(snare(61) == 0.0);
            CHECK(snare(0) == 0.7);  // hinten hinaus, vorn herein
            pianoKey(Qt::Key_Left, Qt::AltModifier);
            CHECK(snare(63) == 0.7);
            CHECK(snare(0) == 0.0);

            grid.mark({{0, 0}, {0, 8}});
            pianoKey(Qt::Key_Delete);
            CHECK(mostRecent == QStringLiteral("Clear steps"));
            CHECK(kick(0) == 0.0);
            CHECK(kick(8) == 0.0);

            frame(1, 0, 1, 7);  // die Snare, erste Takthaelfte (ein Schlag auf 4)
            click(grid, place(1, 9));  // dahinter ein Schritt, den die Kopie ersetzt
            pianoKey(Qt::Key_D, Qt::ControlModifier);
            CHECK(mostRecent == QStringLiteral("Duplicate steps"));
            CHECK(snare(12) == 1.0);
            CHECK(snare(9) == 0.0);
            CHECK(snare(13) == 0.0);  // die leise Snare auf 13 lag im Ziel und ist ersetzt
            CHECK(grid.marked().size() == 8u);
            CHECK(grid.isMarked(1, 8));
        }
        SUBCASE("the check mark Right-click deletes: off the right-click opens the menu; on it clears the step")
        {
            // Wunsch Patrik S113; die App merkt die Stellung
            auto* checkBox = editor.findChild<QCheckBox*>(QStringLiteral("drumRightClickDeletes"));
            REQUIRE(checkBox != nullptr);
            CHECK_FALSE(checkBox->isChecked());  // frische Einstellungen: aus
            CHECK_FALSE(grid.rightClickDeletes());
            const auto right = [&](QPoint wo) {
                QMouseEvent event(QEvent::MouseButtonPress, QPointF(wo), QPointF(grid.mapToGlobal(wo)),
                                     Qt::RightButton, Qt::RightButton, Qt::NoModifier);
                QCoreApplication::sendEvent(&grid, &event);
            };
            right(place(0, 0));
            CHECK(changes == 0);  // aus: der Rechtsklick leert nichts
            CHECK(kick(0) == 1.0);
            // was das Menue fuer den Schritt unter der Maus tut
            REQUIRE(grid.clearStep({0, 0}));
            CHECK(mostRecent == QStringLiteral("Clear step"));
            CHECK(kick(0) == 0.0);
            CHECK_FALSE(grid.clearStep({0, 0}));  // schon aus

            checkBox->setChecked(true);
            CHECK(grid.rightClickDeletes());
            CHECK(QSettings().value(QStringLiteral("loop/drumRightClickDeletes")).toBool());
            right(place(0, 8));
            CHECK(kick(8) == 0.0);
            CHECK(mostRecent == QStringLiteral("Clear step"));
            const int previous = changes;
            right(place(0, 9));  // ein leerer Schritt: nichts zu leeren
            CHECK(changes == previous);
            // auf einem von mehreren markierten leert er nicht (dort oeffnet sich das Menue)
            grid.mark({{1, 4}, {1, 13}});
            right(place(1, 4));
            CHECK(changes == previous);
            CHECK(snare(4) == 1.0);
            // ein neues Fenster kennt die Stellung
            DrumEditor second;
            auto* secondCheckBox = second.findChild<QCheckBox*>(QStringLiteral("drumRightClickDeletes"));
            REQUIRE(secondCheckBox != nullptr);
            CHECK(secondCheckBox->isChecked());
            CHECK(second.grid()->rightClickDeletes());
        }
        SUBCASE("the image: marked steps have a border and the insert marker is in the header")
        {
            frame(0, 0, 1, 15);
            grid.setInsertMarker(24);  // im sichtbaren Teil: Takt 2, dritter Schlag
            const QImage image = editor.grab().toImage();
            CHECK_FALSE(image.isNull());
            if (const QString file = qEnvironmentVariable("LUMIVIZ_DRUM_MARKEN_BILD"); !file.isEmpty())
                CHECK(image.save(file));
        }
    }

    TEST_CASE("Drum editor: shows a base; every change is a new version of the loop")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        DrumEditor editor;  // nicht gezeigt: kein Fenster
        editor.setKitSounds({QStringLiteral("kit:clap"), QStringLiteral("kit:kick"), QStringLiteral("kit:snare")});
        int changes = 0;
        QString mostRecent;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
            ++changes;
            mostRecent = was;
            editor.setLoop(fresh);  // wie das Panel: die Fassung kommt zurueck
        });

        CHECK_FALSE(editor.showPattern(probe(), QStringLiteral("gibt es nicht")));
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        CHECK(editor.windowTitle() == QStringLiteral("Drum pattern: Grund"));
        auto* basis = editor.findChild<QLabel*>(QStringLiteral("drumBase"));
        auto* users = editor.findChild<QLabel*>(QStringLiteral("drumUsers"));
        auto* bars = editor.findChild<QSpinBox*>(QStringLiteral("drumBars"));
        // Stufe 15a (RS1 a): das Raster steht hier nur noch als Text — eingestellt wird es im Loop-Panel
        auto* gridText = editor.findChild<QLabel*>(QStringLiteral("drumGrid"));
        auto* offset = editor.findChild<QDoubleSpinBox*>(QStringLiteral("drumSwingOffset"));
        auto* isPlaying = editor.findChild<QLabel*>(QStringLiteral("drumSwingPlays"));
        CHECK(editor.findChild<QSpinBox*>(QStringLiteral("drumBeats")) == nullptr);
        CHECK(editor.findChild<QDoubleSpinBox*>(QStringLiteral("drumSwing")) == nullptr);
        auto* loudness = editor.findChild<QLabel*>(QStringLiteral("drumStepVolume"));
        auto* peak = editor.findChild<QLabel*>(QStringLiteral("drumPeak"));
        auto* play = editor.findChild<QPushButton*>(QStringLiteral("drumPlay"));
        REQUIRE(basis != nullptr);
        REQUIRE(users != nullptr);
        REQUIRE(bars != nullptr);
        REQUIRE(gridText != nullptr);
        REQUIRE(offset != nullptr);
        REQUIRE(isPlaying != nullptr);
        REQUIRE(loudness != nullptr);
        REQUIRE(peak != nullptr);
        REQUIRE(play != nullptr);
        CHECK(basis->text() == QStringLiteral("Grund"));
        CHECK(users->text().contains(QStringLiteral("used by 3 clips")));
        CHECK(bars->value() == 4);
        CHECK(gridText->text() == QStringLiteral("Grid of the loop: 4 beats per bar · 4 steps per beat · swing 0 %"));
        CHECK_FALSE(gridText->isEnabled());  // grau: eine Auskunft
        CHECK(offset->value() == 0.0);
        CHECK(isPlaying->text() == QStringLiteral("plays 0 %"));
        CHECK(loudness->text() == QStringLiteral("Step volume: Kick"));
        CHECK(editor.grid()->pattern() == probe().pattern[0]);
        CHECK_FALSE(editor.grab().isNull());
        CHECK(changes == 0);  // zeigen aendert nichts

        // die Takte: das Feld meldet, die Clips wachsen mit
        bars->setValue(6);
        CHECK(mostRecent == QStringLiteral("Change pattern length"));
        CHECK(editor.loop().findPattern(QStringLiteral("Grund"))->bars == 6);
        CHECK(editor.loop().channels[0].clips[1].startBar == 6);
        CHECK(editor.grid()->pattern().rows[0].size() == 96);
        // das Raster des ganzen Loops kommt vom Panel (setLoop) und steht dann da
        {
            Loop different = editor.loop();
            REQUIRE(setGrid(different, 3, 4));
            different.swing = 0.25;
            editor.setLoop(different);
        }
        CHECK(gridText->text() == QStringLiteral("Grid of the loop: 3 beats per bar · 4 steps per beat · swing 25 %"));
        CHECK(isPlaying->text() == QStringLiteral("plays 25 %"));
        // der Swing offset dieses Musters (RS1-1 a): das Feld meldet, gespielt wird Loop + Offset
        offset->setValue(-10.0);
        CHECK(mostRecent == QStringLiteral("Change swing offset"));
        CHECK(editor.loop().findPattern(QStringLiteral("Grund"))->swingOffset == doctest::Approx(-0.1));
        CHECK(isPlaying->text() == QStringLiteral("plays 15 %"));
        const int previous = changes;
        editor.setSwingOffset(-0.1);  // derselbe Wert: kein Schritt fuer Undo
        CHECK(changes == previous);
        editor.setSwingOffset(-0.5);  // mehr, als der Loop swingt: gespielt wird 0
        CHECK(isPlaying->text() == QStringLiteral("plays 0 %"));
        editor.setSwingOffset(0.0);

        // Spuren
        editor.addTrack();
        CHECK(mostRecent == QStringLiteral("Add track"));
        const Pattern* reason = editor.loop().findPattern(QStringLiteral("Grund"));
        REQUIRE(reason->lanes.size() == 3);
        CHECK(reason->lanes[2].sound == QStringLiteral("kit:clap"));
        CHECK(loudness->text() == QStringLiteral("Step volume: Track 1"));  // die neue Spur ist angeklickt
        editor.renameTrack(2, QStringLiteral(" Clap "));
        editor.setSound(2, QStringLiteral("C:/samples/hand.wav"));
        editor.setLoudness(2, 0.6);
        editor.setPan(2, -0.3);
        editor.setMuted(2, true);
        reason = editor.loop().findPattern(QStringLiteral("Grund"));
        CHECK(reason->lanes[2].name == QStringLiteral("Clap"));
        CHECK(reason->lanes[2].sound == QStringLiteral("C:/samples/hand.wav"));
        CHECK(reason->lanes[2].loudness == doctest::Approx(0.6));
        CHECK(reason->lanes[2].pan == doctest::Approx(-0.3));
        CHECK(reason->lanes[2].muted);
        CHECK(mostRecent == QStringLiteral("Mute track"));
        CHECK_FALSE(editor.grab().isNull());
        // `LUMIVIZ_DRUM_EDITOR_BILD=<datei.png>` legt ein Bild des Editors ab
        if (const QString image = qEnvironmentVariable("LUMIVIZ_DRUM_EDITOR_BILD"); !image.isEmpty())
        {
            editor.grid()->setMarker(9.5);
            editor.setPeak(0.84);
            CHECK(editor.grab().save(image));
            editor.grid()->setMarker(-1.0);
            editor.setPeak(-1.0);
        }

        // ein Schritt im Raster wird eine Fassung des Loops
        StepGrid* grid = editor.grid();
        click(*grid, QPoint(grid->xFromStep(2) + 4, grid->yFromTrack(2) + StepGrid::kRowHeight / 2));
        CHECK(mostRecent == QStringLiteral("Edit steps"));
        CHECK(editor.loop().findPattern(QStringLiteral("Grund"))->rows[2][2] == 1.0);

        editor.deleteTrack(2);
        CHECK(mostRecent == QStringLiteral("Remove track"));
        CHECK(editor.loop().findPattern(QStringLiteral("Grund"))->lanes.size() == 2);

        // ein Muster ohne Spuren (Befund Patrik S111: der leere Editor sah zerrissen aus):
        // ein Hinweis steht da, und ein hohes Fenster laesst die Luft unten, nicht zwischen den Zeilen
        {
            auto* hint = editor.findChild<QLabel*>(QStringLiteral("drumEmptyHint"));
            REQUIRE(hint != nullptr);
            CHECK(hint->isHidden());
            Loop emptyLoop;
            Pattern empty;
            empty.name = QStringLiteral("Leer");
            emptyLoop.pattern = {empty};
            emptyLoop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("Leer"), 0, 1}}}};
            emptyLoop.sanitize();
            DrumEditor emptyEditor;
            REQUIRE(emptyEditor.showPattern(emptyLoop, QStringLiteral("Leer")));
            auto* emptyHint = emptyEditor.findChild<QLabel*>(QStringLiteral("drumEmptyHint"));
            REQUIRE(emptyHint != nullptr);
            CHECK_FALSE(emptyHint->isHidden());
            emptyEditor.resize(1230, 900);
            emptyEditor.setAttribute(Qt::WA_DontShowOnScreen);
            emptyEditor.show();
            QCoreApplication::processEvents();
            auto* barsField = emptyEditor.findChild<QSpinBox*>(QStringLiteral("drumBars"));
            auto* fresh = emptyEditor.findChild<QPushButton*>(QStringLiteral("drumAddTrack"));
            if (barsField != nullptr && fresh != nullptr)
            {
                // Kopf, Raster-Zeile und Spuren stehen dicht untereinander, oben im Fenster
                const int headerY = barsField->mapTo(&emptyEditor, QPoint(0, 0)).y();
                const int newY = fresh->mapTo(&emptyEditor, QPoint(0, 0)).y();
                CHECK(headerY < 40);
                CHECK(newY < 200);
                CHECK(emptyHint->mapTo(&emptyEditor, QPoint(0, 0)).y() < 320);
            }
            else
                MESSAGE("drumBars or drumAddTrack not found — placement not checked");
            if (const QString image = qEnvironmentVariable("LUMIVIZ_DRUM_EDITOR_BILD"); !image.isEmpty())
                CHECK(emptyEditor.grab().save(image + QStringLiteral(".leer.png")));
            emptyEditor.addTrack();
        }

        // Play pattern und die Spitze
        int requested = 0;
        bool isPlayingNow = false;
        QObject::connect(&editor, &DrumEditor::playRequested, &editor, [&](bool an) {
            ++requested;
            isPlayingNow = an;
        });
        play->click();
        CHECK(requested == 1);
        CHECK(isPlayingNow);
        editor.setPlaying(true, 5.5);
        CHECK(play->text() == QStringLiteral("Stop"));
        play->click();
        CHECK_FALSE(isPlayingNow);
        editor.setPlaying(false, 0.0);
        CHECK(play->text() == QStringLiteral("Play pattern"));
        editor.setPeak(0.84);
        CHECK(peak->text() == QStringLiteral("0.84"));
        CHECK(peak->styleSheet().isEmpty());
        editor.setPeak(1.21);
        CHECK(peak->text() == QStringLiteral("1.21"));
        CHECK_FALSE(peak->styleSheet().isEmpty());  // ueber 1: rot
        editor.setPeak(-1.0);
        CHECK(peak->text() == QStringLiteral("–"));

        // die Basis heisst jetzt anders: der Editor folgt ihr
        Loop renamed = editor.loop();
        REQUIRE(renameBase(renamed, QStringLiteral("Grund"), QStringLiteral("Beat")));
        editor.setLoop(renamed);
        CHECK(editor.pattern() == QStringLiteral("Beat"));
        CHECK(basis->text() == QStringLiteral("Beat"));
        // die Basis gibt es nicht mehr: der Editor hat keine mehr
        Loop without = editor.loop();
        without.channels.clear();
        without.pattern.clear();
        editor.setLoop(without);
        CHECK(editor.pattern().isEmpty());
    }

    TEST_CASE("Loop panel: Edit base opens the editor and its changes go through Undo")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);

        LoopPanel panel(services);  // nicht gezeigt: kein Fenster
        panel.fresh();
        panel.setLoop(probe());
        BarRuler* axis = panel.barRuler();
        CHECK(panel.editor() == nullptr);
        CHECK_FALSE(panel.openEditor(QStringLiteral("gibt es nicht"), false));

        // die Achse verlangt den Editor der Basis des angeklickten Clips
        QString requested;
        QObject::connect(axis, &BarRuler::editorRequested, axis, [&](const QString& pattern) { requested = pattern; });
        axis->blockSignals(false);
        CHECK_FALSE(axis->editBase());  // nichts angeklickt

        REQUIRE(panel.openEditor(QStringLiteral("Grund"), false));
        DrumEditor* editor = panel.editor();
        REQUIRE(editor != nullptr);
        CHECK(editor->pattern() == QStringLiteral("Grund"));
        CHECK(editor->loop() == panel.loop());

        // eine Aenderung im Editor: das Panel fuehrt sie aus, die Achse zeigt sie, Undo nimmt sie zurueck
        const Loop previous = panel.loop();
        editor->setBars(6);
        CHECK(panel.loop().findPattern(QStringLiteral("Grund"))->bars == 6);
        CHECK(axis->loop() == panel.loop());
        CHECK(editor->loop() == panel.loop());
        CHECK(bus->undoDescription() == "Change pattern length");
        REQUIRE(bus->undo());
        CHECK(panel.loop() == previous);
        CHECK(editor->loop() == previous);
        CHECK(editor->grid()->pattern().rows[0].size() == 64);
        REQUIRE(bus->redo());
        CHECK(editor->grid()->pattern().rows[0].size() == 96);
        REQUIRE(bus->undo());

        // umbenennen im Arrangement: der Editor folgt
        axis->select(0, 0);
        REQUIRE(axis->renameBase(QStringLiteral("Beat")));
        CHECK(editor->pattern() == QStringLiteral("Beat"));

        // der Clip bekommt eine eigene Basis — die anderen zwei bleiben bei „Beat"
        axis->select(0, 1);
        const int bases = static_cast<int>(panel.loop().pattern.size());
        REQUIRE(panel.barRuler()->selection() != nullptr);
        Loop detached = panel.loop();
        const QString fresh = newBaseFrom(detached, 0, 1);
        CHECK(fresh == QStringLiteral("Beat 2"));
        panel.edit(detached, QStringLiteral("Make new base"));
        CHECK(static_cast<int>(panel.loop().pattern.size()) == bases + 1);
        CHECK(baseUsers(panel.loop(), QStringLiteral("Beat")) == 2);
        REQUIRE(panel.openEditor(fresh, false));
        CHECK(editor->pattern() == QStringLiteral("Beat 2"));  // dasselbe Fenster, die andere Basis
        editor->addTrack();
        CHECK(panel.loop().findPattern(QStringLiteral("Beat 2"))->lanes.size() == 3);
        CHECK(panel.loop().findPattern(QStringLiteral("Beat"))->lanes.size() == 2);  // das Original bleibt

        // ein anderer Loop: die Basis des Editors gibt es nicht mehr
        panel.fresh();
        CHECK(editor->pattern().isEmpty());
        (void)requested;
    }

    // Stufe 11c, Schritt 2 (Entscheid K1 a, Skizze gebilligt S115): die Auswahl „Sound" einer
    // Spur nennt Kit, My samples und darunter Instrument..., Sample file..., Record sample...;
    // an einer Instrument-Spur der Knopf „…" mit Note, Length, Play, Browse..., Edit instrument...
    TEST_CASE("Drum editor: the sound of a track — kit; own samples; instrument with Note and Length; file; recording")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnSampleFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("samples")));
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        forgetSampleData();
        struct Restore
        {
            ~Restore()
            {
                setOwnSampleFolderForTests(QString());
                setOwnInstrumentFolderForTests(QString());
                forgetSampleData();
            }
        } back;
        const auto file = [&tmp](const QString& rel, const QByteArray& content) {
            const QString filePath = QDir(tmp.path()).filePath(rel);
            REQUIRE(QDir().mkpath(QFileInfo(filePath).absolutePath()));
            QFile f(filePath);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(content);
            return filePath;
        };
        (void)file(QStringLiteral("samples/knock.wav"), QByteArray("eins"));

        DrumEditor editor;  // nicht gezeigt: kein Fenster
        editor.setKitSounds({QStringLiteral("kit:clap"), QStringLiteral("kit:kick"), QStringLiteral("kit:snare")});
        int changes = 0;
        QString mostRecent;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
            ++changes;
            mostRecent = was;
            editor.setLoop(fresh);
        });
        int reloaded = 0;
        QObject::connect(&editor, &DrumEditor::soundsChanged, &editor, [&] { ++reloaded; });
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        const auto track = [&editor](int nr) -> const Track& {
            return editor.loop().findPattern(editor.pattern())->lanes[static_cast<std::size_t>(nr)];
        };
        auto* sound0 = editor.findChild<QComboBox*>(QStringLiteral("drumTrackSound0"));
        auto* sound1 = editor.findChild<QComboBox*>(QStringLiteral("drumTrackSound1"));
        auto* more0 = editor.findChild<QToolButton*>(QStringLiteral("drumTrackMore0"));
        auto* more1 = editor.findChild<QToolButton*>(QStringLiteral("drumTrackMore1"));
        REQUIRE(sound0 != nullptr);
        REQUIRE(sound1 != nullptr);
        REQUIRE(more0 != nullptr);
        REQUIRE(more1 != nullptr);

        // --- die Auswahl: Kit, die mitgelieferten Samples (S123), My samples, darunter die drei Wege
        const QStringList paths{QStringLiteral("Instrument..."), QStringLiteral("Sample file..."),
                               QStringLiteral("Record sample...")};
        const QStringList library = lumi::loop::librarySounds();
        REQUIRE_FALSE(library.isEmpty());
        CHECK(editor.soundLines(0) == QStringList{QStringLiteral("[Kit]"), QStringLiteral("kit:clap"), QStringLiteral("kit:kick"),
                                                    QStringLiteral("kit:snare"), QStringLiteral("[Samples]")} +
                                           library + QStringList{QStringLiteral("[My samples]"), QStringLiteral("user:knock")} +
                                           paths);
        CHECK(sound0->currentText() == QStringLiteral("kick"));
        CHECK(more0->isHidden());  // „…" gibt es nur an einer Instrument-Spur
        CHECK(more1->isHidden());
        CHECK(editor.soundLines(7).isEmpty());
        // eine Ueberschrift laesst sich nicht waehlen
        CHECK_FALSE(sound0->model()->index(0, 0).flags().testFlag(Qt::ItemIsEnabled));
        CHECK(sound0->model()->index(1, 0).flags().testFlag(Qt::ItemIsEnabled));

        // --- ein eigenes Sample als Klang
        editor.setSound(0, QStringLiteral("user:knock"));
        CHECK(mostRecent == QStringLiteral("Change sound"));
        CHECK(track(0).sound == QStringLiteral("user:knock"));
        CHECK(track(0).isPlaying() == QStringLiteral("user:knock"));
        CHECK(sound0->currentText() == QStringLiteral("knock"));
        const int previous = changes;
        editor.setSound(0, QStringLiteral("user:knock"));  // dasselbe noch einmal: kein Schritt fuer Undo
        CHECK(changes == previous);
        // ein eigenes, das es nicht mehr gibt, bleibt stehen und sagt es
        editor.setSound(0, QStringLiteral("user:weg"));
        CHECK(sound0->currentText() == QStringLiteral("weg (not found)"));
        CHECK(editor.soundLines(0).contains(QStringLiteral("user:weg")));
        // eine Datei an freiem Ort steht unter „File"
        editor.setSound(0, QStringLiteral("C:/samples/hand.wav"));
        CHECK(sound0->currentText() == QStringLiteral("hand.wav"));
        CHECK(editor.soundLines(0).contains(QStringLiteral("[File]")));
        CHECK_FALSE(editor.soundLines(1).contains(QStringLiteral("[File]")));

        // --- Sample file...: kopiert zu den eigenen (S2 a) oder am Ort gelassen
        const QString foreign = file(QStringLiteral("fremd/Hand Clap.wav"), QByteArray("zwei"));
        REQUIRE(editor.takeSampleFile(0, foreign, true));
        CHECK(track(0).sound == QStringLiteral("user:hand_clap"));
        CHECK(QFileInfo::exists(QDir(ownSampleFolder()).filePath(QStringLiteral("hand_clap.wav"))));
        CHECK(editor.soundLines(0).contains(QStringLiteral("user:hand_clap")));  // steht gleich unter My samples
        REQUIRE(editor.takeSampleFile(0, foreign, false));
        CHECK(track(0).sound == foreign);
        CHECK_FALSE(editor.takeSampleFile(0, QDir(tmp.path()).filePath(QStringLiteral("gibt/es/nicht.wav")), true));
        CHECK(track(0).sound == foreign);

        // --- ein Instrument: die Note nach seiner Art, Length 250 ms; der Klang bleibt daneben stehen
        editor.setTrackInstrument(1, QStringLiteral("slap_bass"));
        CHECK(mostRecent == QStringLiteral("Change sound"));
        CHECK(track(1).instrument == QStringLiteral("slap_bass"));
        CHECK(track(1).sound == QStringLiteral("kit:snare"));
        CHECK(track(1).height == 36);  // ein Bass: C2
        CHECK(track(1).durationMs == kTrackDurationMs);
        CHECK(track(1).isPlaying() == toneSound(QStringLiteral("slap_bass"), 36, 250));
        CHECK(sound1->currentText() == QStringLiteral("Slap Bass"));
        CHECK(editor.soundLines(1).first() == QStringLiteral("instrument:slap_bass"));
        CHECK_FALSE(more1->isHidden());
        CHECK(more0->isHidden());
        CHECK(isInOrder(editor.loop()));

        // --- „…": Note, Length, Play
        CHECK(editor.detail() == nullptr);
        CHECK_FALSE(editor.openDetail(0, false));  // die Spur spielt kein Instrument
        REQUIRE(editor.openDetail(1, false));
        REQUIRE(editor.detail() != nullptr);
        CHECK(editor.detailTrack() == 1);
        auto* note = editor.detail()->findChild<QComboBox*>(QStringLiteral("drumTrackNote"));
        auto* duration = editor.detail()->findChild<QSpinBox*>(QStringLiteral("drumTrackLength"));
        auto* play = editor.detail()->findChild<QPushButton*>(QStringLiteral("drumTrackPlay"));
        auto* title = editor.detail()->findChild<QLabel*>(QStringLiteral("drumTrackDetailTitle"));
        REQUIRE(note != nullptr);
        REQUIRE(duration != nullptr);
        REQUIRE(play != nullptr);
        REQUIRE(title != nullptr);
        CHECK(editor.detail()->findChild<QPushButton*>(QStringLiteral("drumTrackBrowse")) != nullptr);
        CHECK(editor.detail()->findChild<QPushButton*>(QStringLiteral("drumTrackEditInstrument")) != nullptr);
        CHECK(title->text() == QStringLiteral("Snare plays Slap Bass"));
        CHECK(note->currentText() == QStringLiteral("C2"));
        CHECK(note->count() == kPitchMax - kPitchMin + 1);
        CHECK(duration->value() == 250);
        duration->setValue(120);
        CHECK(mostRecent == QStringLiteral("Change length"));
        CHECK(track(1).durationMs == 120);
        editor.setNote(1, 40);
        CHECK(mostRecent == QStringLiteral("Change note"));
        CHECK(track(1).height == 40);
        CHECK(note->currentData().toInt() == 40);  // das Feld folgt
        editor.setDuration(1, 0);
        CHECK(track(1).durationMs == kTrackDurationMinMs);
        editor.setDuration(1, 99999);
        CHECK(track(1).durationMs == kTrackDurationMaxMs);
        editor.setNote(1, 200);
        CHECK(track(1).height == kPitchMax);
        editor.setNote(1, 40);
        editor.setDuration(1, 120);
        {
            const int before = changes;
            editor.setNote(0, 50);  // keine Instrument-Spur: nichts
            editor.setDuration(0, 50);
            CHECK(changes == before);
        }
        QStringList played;
        QObject::connect(&editor, &DrumEditor::trackToneRequested, &editor,
                         [&](const QString& basis, int nr) { played << QStringLiteral("%1 %2").arg(basis).arg(nr); });
        play->click();
        CHECK(played == QStringList{QStringLiteral("Grund 1")});
        CHECK_FALSE(editor.playTrack(0));
        CHECK(played.size() == 1);
        // `LUMIVIZ_DRUM_KLANG_BILD=<datei.png>` legt ein Bild des Editors und eines des Felds ab
        if (const QString image = qEnvironmentVariable("LUMIVIZ_DRUM_KLANG_BILD"); !image.isEmpty())
        {
            CHECK(editor.grab().save(image));
            editor.detail()->adjustSize();
            CHECK(editor.detail()->grab().save(image + QStringLiteral(".feld.png")));
        }

        // --- Browse... / Instrument...: das Fenster Instruments waehlt fuer die Spur
        CHECK(editor.palette() == nullptr);
        CHECK_FALSE(editor.openPalette(9, false));
        REQUIRE(editor.openPalette(1, false));
        InstrumentPalette* palette = editor.palette();
        REQUIRE(palette != nullptr);
        auto* target = palette->findChild<QLabel*>(QStringLiteral("instrumentPaletteTarget"));
        REQUIRE(target != nullptr);
        CHECK(target->text() == QStringLiteral("For track: Snare (Grund)"));
        CHECK(palette->selected() == QStringLiteral("slap_bass"));  // das Instrument der Spur ist gewaehlt
        REQUIRE(palette->select(QStringLiteral("piano")));
        REQUIRE(palette->useSelected());
        CHECK(track(1).instrument == QStringLiteral("piano"));
        CHECK(track(1).height == 40);    // ein anderes Instrument: Note und Length bleiben
        CHECK(track(1).durationMs == 120);
        CHECK(title->text() == QStringLiteral("Snare plays Piano"));
        // ein Klick im Fenster spielt das Instrument an — der Editor reicht es weiter
        QStringList tones;
        QObject::connect(&editor, &DrumEditor::instrumentToneRequested, &editor,
                         [&](const QString& soundRef, int height) { tones << QStringLiteral("%1 %2").arg(soundRef).arg(height); });
        REQUIRE(palette->audition());
        CHECK(tones == QStringList{QStringLiteral("piano 60")});
        // fuer eine Spur ohne Instrument: Use macht sie zur Instrument-Spur
        REQUIRE(editor.openPalette(0, false));
        CHECK(target->text() == QStringLiteral("For track: Kick (Grund)"));
        REQUIRE(palette->select(QStringLiteral("strings")));
        REQUIRE(palette->useSelected());
        CHECK(track(0).instrument == QStringLiteral("strings"));
        CHECK(track(0).height == 60);
        CHECK(track(0).sound == foreign);
        CHECK_FALSE(more0->isHidden());
        // die Spur heisst anders: die Zeile im Fenster folgt
        editor.renameTrack(0, QStringLiteral("Pad"));
        CHECK(target->text() == QStringLiteral("For track: Pad (Grund)"));

        // --- Edit instrument...: der Creator; was er speichert, nennt die Spur danach
        CHECK(editor.creator() == nullptr);
        REQUIRE(editor.openCreator(1, false));
        InstrumentCreator* creator = editor.creator();
        REQUIRE(creator != nullptr);
        CHECK(creator->instrument().title == QStringLiteral("Piano"));
        REQUIRE(creator->saveAsOwn(QStringLiteral("Mein Schlag")));
        CHECK(track(1).instrument == QStringLiteral("user:mein_schlag"));
        CHECK(mostRecent == QStringLiteral("Change sound"));
        CHECK(reloaded == 1);
        CHECK(sound1->currentText() == QStringLiteral("Mein Schlag (My files)"));
        CHECK(track(1).height == 40);
        // eine Spur, die inzwischen wieder einen Klang spielt, bleibt dabei
        editor.setSound(1, QStringLiteral("kit:snare"));
        REQUIRE(creator->save());
        CHECK(track(1).instrument.isEmpty());
        CHECK(reloaded == 2);
        editor.setTrackInstrument(1, QStringLiteral("user:mein_schlag"));

        // --- ein Klang aus der Auswahl: die Spur spielt kein Instrument mehr, das Feld schliesst
        REQUIRE(editor.openDetail(1, false));
        editor.setSound(1, QStringLiteral("kit:kick"));
        CHECK(track(1).instrument.isEmpty());
        CHECK(track(1).sound == QStringLiteral("kit:kick"));
        CHECK(track(1).height == Track().height);
        CHECK(track(1).durationMs == kTrackDurationMs);
        CHECK(track(1).isPlaying() == QStringLiteral("kit:kick"));
        CHECK(more1->isHidden());
        CHECK(editor.detailTrack() == -1);
        CHECK_FALSE(editor.openCreator(1, false));  // kein Instrument: nichts zu bearbeiten

        // --- Record sample...: Save and use setzt die Aufnahme als Klang der Spur
        CHECK(editor.recordingWindow() == nullptr);
        CHECK_FALSE(editor.openRecording(9, false));
        fake::RecordingEngine recordingEngine;
        recordingEngine.inputs = {fake::input(0, QStringLiteral("Default"), true)};
        editor.setEngineProvider([&recordingEngine]() -> IAudioEngine* { return &recordingEngine; });
        REQUIRE(editor.openRecording(0, false));
        RecordingWindow* recording = editor.recordingWindow();
        REQUIRE(recording != nullptr);
        CHECK(recording->findChild<QPushButton*>(QStringLiteral("recordStart"))->isEnabled());
        recording->setRecording(std::vector<float>(2 * 24000, 0.25f), 48000);
        const int reloadedBefore = reloaded;
        CHECK(recording->saveAs(QStringLiteral("Tisch")) == QStringLiteral("user:tisch"));
        CHECK(track(0).sound == QStringLiteral("user:tisch"));
        CHECK(track(0).instrument.isEmpty());  // die Spur spielte „strings": jetzt die Aufnahme
        CHECK(more0->isHidden());
        CHECK(sound0->currentText() == QStringLiteral("tisch"));
        CHECK(reloaded == reloadedBefore + 1);
        // dasselbe Sample ersetzt (seit Stufe 17 nur ueber Save an einem geoeffneten):
        // am Loop aendert sich nichts, aber wer spielt, laedt neu
        REQUIRE(editor.openRecording(0, false));
        recording->setRecording(std::vector<float>(2 * 12000, 0.5f), 48000);
        CHECK(recording->saveAs(QStringLiteral("tisch")).isEmpty());  // vergeben: Save as... nimmt den Namen nicht
        recording->edit(QStringLiteral("user:tisch"), std::vector<float>(2 * 12000, 0.5f), 48000);
        const int steps = changes;
        CHECK(recording->save() == QStringLiteral("user:tisch"));
        CHECK(changes == steps);
        CHECK(reloaded == reloadedBefore + 2);
        editor.setEngineProvider({});
        recording->setEngine(nullptr);  // die Engine aus Pappe geht vor dem Fenster

        // --- Edit sound... (Schritt 3, K1 a): aus dem Klang wird ein Instrument mit einer Sample-Schicht;
        //     am Loop aendert sich nichts, bis der Creator speichert
        {
            // wer die Audio-Engine hat, dekodiert — hier gibt der Test die Daten heraus: 100 ms
            QObject::connect(&editor, &DrumEditor::sampleRequested, &editor, [](const QString& soundRef) {
                rememberSampleData(soundRef, 48000, std::vector<float>(2 * 4800, 0.1f));
            });
            const Instrument out = DrumEditor::instrumentFromSound(QStringLiteral("user:knock"));
            CHECK(out.name.isEmpty());  // noch keine Datei
            CHECK(out.title == QStringLiteral("Knock"));
            CHECK(out.art == QStringLiteral("drums"));  // K3 a
            REQUIRE(out.layers.size() == 1);
            CHECK(out.layers[0].oscillation == Oscillation::Sample);
            CHECK(out.layers[0].sample == QStringLiteral("user:knock"));
            CHECK(out.layers[0].rootNote == 60);
            CHECK(out.layers[0].attackMs == 0.0);
            CHECK(out.layers[0].hold == 1.0);
            CHECK(DrumEditor::instrumentFromSound(QStringLiteral("kit:hat_closed")).title == QStringLiteral("Hat closed"));
            CHECK(DrumEditor::instrumentFromSound(QStringLiteral("C:/x/Big Tom.wav")).title == QStringLiteral("Big Tom"));

            editor.setSound(1, QStringLiteral("user:knock"));
            const int before = changes;
            REQUIRE(editor.editSound(1, false));
            CHECK(changes == before);  // nichts aendert sich vor Save
            CHECK(track(1).instrument.isEmpty());
            CHECK(creator->instrument().title == QStringLiteral("Knock"));
            CHECK(creator->file().isEmpty());
            CHECK(creator->suggestedTitle() == QStringLiteral("Knock"));  // ein neues: sein Titel, keine Zahl dahinter
            creator->changeLayer([](Layer& s) { s.rootNote = 48; });
            REQUIRE(creator->saveAsOwn(QStringLiteral("Mein Knock")));
            CHECK(mostRecent == QStringLiteral("Edit sound"));
            CHECK(track(1).instrument == QStringLiteral("user:mein_knock"));
            CHECK(track(1).sound == QStringLiteral("user:knock"));  // bleibt daneben stehen
            CHECK(track(1).height == 48);     // K2 a: der Root note der Schicht
            CHECK(track(1).durationMs == 100);  // und die Laenge der Aufnahme
            CHECK(track(1).isPlaying() == toneSound(QStringLiteral("user:mein_knock"), 48, 100));
            CHECK(sound1->currentText() == QStringLiteral("Mein Knock (My files)"));
            CHECK_FALSE(more1->isHidden());
            // noch einmal gespeichert: Note und Length bleiben, wie sie jetzt stehen
            editor.setNote(1, 50);
            REQUIRE(creator->save());
            CHECK(track(1).height == 50);
            // an einer Instrument-Spur ist Edit sound... dasselbe wie Edit instrument...
            REQUIRE(editor.editSound(1, false));
            CHECK(creator->instrument().name == QStringLiteral("user:mein_knock"));
            // die Spur spielt beim Save etwas anderes als beim Edit sound...: sie bleibt dabei
            editor.setSound(1, QStringLiteral("kit:kick"));
            REQUIRE(editor.editSound(1, false));
            CHECK(creator->instrument().title == QStringLiteral("Kick"));
            editor.setSound(1, QStringLiteral("kit:snare"));
            REQUIRE(creator->saveAsOwn(QStringLiteral("Kick eigen")));
            CHECK(track(1).instrument.isEmpty());
            CHECK(track(1).sound == QStringLiteral("kit:snare"));
            // eine Spur ohne Klang: nichts zu bearbeiten
            editor.setSound(1, QString());
            CHECK_FALSE(editor.editSound(1, false));
            CHECK_FALSE(editor.editSound(9, false));
            editor.setSound(1, QStringLiteral("kit:kick"));
        }

        // --- eine Spur weniger: die Nummern verrutschen — das Fenster Instruments waehlt fuer keine mehr
        REQUIRE(editor.openPalette(1, false));
        CHECK(target->text() == QStringLiteral("For track: Snare (Grund)"));
        editor.deleteTrack(0);
        CHECK(palette->target().isEmpty());
        REQUIRE(palette->select(QStringLiteral("piano")));
        CHECK_FALSE(palette->useSelected());
        CHECK(track(0).instrument.isEmpty());
        CHECK(isInOrder(editor.loop()));
    }

    TEST_CASE("Loop panel: the sound of a drum track goes through Undo")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);

        LoopPanel panel(services);  // nicht gezeigt: kein Fenster
        panel.fresh();
        panel.setLoop(probe());
        REQUIRE(panel.openEditor(QStringLiteral("Grund"), false));
        DrumEditor* editor = panel.editor();
        REQUIRE(editor != nullptr);
        const Loop previous = panel.loop();

        editor->setTrackInstrument(1, QStringLiteral("slap_bass"));
        CHECK(panel.loop().findPattern(QStringLiteral("Grund"))->lanes[1].instrument == QStringLiteral("slap_bass"));
        CHECK(bus->undoDescription() == "Change sound");
        editor->setNote(1, 43);
        CHECK(bus->undoDescription() == "Change note");
        REQUIRE(bus->undo());
        CHECK(panel.loop().findPattern(QStringLiteral("Grund"))->lanes[1].height == 36);
        REQUIRE(bus->undo());
        CHECK(panel.loop() == previous);
        CHECK(editor->loop() == previous);
        CHECK(editor->soundLines(1).first() == QStringLiteral("[Kit]"));  // die Auswahl zeigt wieder den Klang
        REQUIRE(bus->redo());
        CHECK(editor->soundLines(1).first() == QStringLiteral("instrument:slap_bass"));

        // Ctrl+Z im Fenster Instruments, geoeffnet aus dem Drum-Editor: derselbe Undo
        REQUIRE(editor->openPalette(1, false));
        editor->palette()->undo();
        CHECK(panel.loop() == previous);
        editor->palette()->redo();
        CHECK(panel.loop().findPattern(QStringLiteral("Grund"))->lanes[1].instrument == QStringLiteral("slap_bass"));

        // ohne Audio-Engine wird nichts angespielt
        CHECK_FALSE(panel.playTrack(QStringLiteral("Grund"), 1));
    }

    // Stufe 21b (S123; Entscheide K1 a bis K5 a): der Knopf Kit, das Etikett Role, Add track mit den Rollen des
    // Kits, Save as kit.... Eigene Kits in einem Wegwerf-Ordner; die mitgelieferten aus dem Repo.
    TEST_CASE("Drum editor 21b: change kit; roles; Add track from the kit; Save as kit")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnKitFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("kits")));
        DrumEditor::setKitOptions(KitOptions{});  // dieser Fall prueft K2 a: beide Haken aus (K10 a)

        DrumEditor editor;
        int changes = 0;
        QString mostRecent;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
            ++changes;
            mostRecent = was;
            editor.setLoop(fresh);
        });
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        const auto reason = [&editor] { return *editor.loop().findPattern(QStringLiteral("Grund")); };
        auto* button = editor.findChild<QPushButton*>(QStringLiteral("drumKit"));
        auto* row = editor.findChild<QLabel*>(QStringLiteral("drumKitMessage"));
        REQUIRE(button != nullptr);
        REQUIRE(row != nullptr);

        // --- vor dem ersten Kit: kein Name, die Rollen geraten in Klammern
        CHECK(editor.kitText() == QStringLiteral("Kit"));
        CHECK(button->text() == QStringLiteral("Kit"));  // den Pfeil des Menues zeichnet der Knopf selbst
        CHECK(editor.roleLabel(0) == QStringLiteral("(kick)"));
        CHECK(editor.roleLabel(1) == QStringLiteral("(snare)"));
        CHECK(editor.missingRoles().isEmpty());
        const QStringList menu = editor.kitLines();
        CHECK(menu.first() == QStringLiteral("[Built-in kits]"));
        CHECK(menu.contains(QStringLiteral("808")));
        CHECK_FALSE(menu.contains(QStringLiteral("[My kits]")));  // noch keine eigenen
        CHECK(menu.mid(menu.size() - 2) == QStringList{QStringLiteral("Save as kit..."), QStringLiteral("Edit kits...")});
        CHECK(menu.contains(QStringLiteral("[ ] Add all roles of the kit")));
        Q_EMIT button->menu()->aboutToShow();
        const QList<QAction*> entries = button->menu()->actions();
        const auto edit = std::find_if(entries.begin(), entries.end(),
                                             [](QAction* a) { return a->text() == QStringLiteral("Edit kits..."); });
        REQUIRE(edit != entries.end());
        CHECK((*edit)->isEnabled());  // das Fenster Kits (21c, test_LoopKitFenster.cpp)

        // --- 808 anwenden: Klang je Rolle, die Schritte bleiben, Undo-Schritt „Kit: 808"
        const Pattern previous = reason();
        CHECK_FALSE(editor.applyKit(QStringLiteral("gibt_es_nicht")));
        REQUIRE(editor.applyKit(QStringLiteral("808")));
        CHECK(changes == 1);
        CHECK(mostRecent == QStringLiteral("Kit: 808"));
        CHECK(reason().rows == previous.rows);
        CHECK(reason().kit == QStringLiteral("808"));
        CHECK(reason().lanes[0].instrument == QStringLiteral("drum_kick_808"));
        CHECK(reason().lanes[1].sound == QStringLiteral("lib:snare_808"));
        CHECK(reason().lanes[0].role == QStringLiteral("kick"));
        CHECK(editor.roleLabel(0) == QStringLiteral("kick"));
        CHECK(editor.kitText() == QStringLiteral("Kit: 808"));
        CHECK(button->text() == QStringLiteral("Kit: 808"));
        CHECK(editor.kitLines().contains(QStringLiteral("*808")));
        CHECK(editor.kitMessage().startsWith(QStringLiteral("808: 2 of 2 tracks took a sound from the kit")));
        CHECK(row->text() == editor.kitMessage());
        CHECK(editor.missingRoles() == QStringList{QStringLiteral("clap"), QStringLiteral("hat"), QStringLiteral("open hat"),
                                                     QStringLiteral("tom 1"), QStringLiteral("tom 2"), QStringLiteral("crash")});

        // --- von Hand geaendert: „(changed)"; eine Rolle, die das Kit nicht hat: durchgestrichen
        editor.setLoudness(0, 0.3);
        CHECK(editor.kitText() == QStringLiteral("Kit: 808 (changed)"));
        editor.setRole(1, QStringLiteral("Rim"));
        CHECK(reason().lanes[1].role == QStringLiteral("rim"));
        CHECK(mostRecent == QStringLiteral("Change role"));
        CHECK(editor.roleMissingInKit(1));
        CHECK_FALSE(editor.roleMissingInKit(0));
        const int beforeInvalid = changes;
        editor.setRole(1, QStringLiteral("cowbell"));  // keine Rolle: nichts
        CHECK(changes == beforeInvalid);
        editor.setRole(1, QStringLiteral("snare"));
        CHECK_FALSE(editor.roleMissingInKit(1));

        // --- Add track: eine Rolle des Kits als neue Spur mit leeren Schritten
        CHECK(editor.trackFromKit(QStringLiteral("cowbell")) == -1);
        const int clap = editor.trackFromKit(QStringLiteral("clap"));
        REQUIRE(clap == 2);
        CHECK(reason().lanes[2].name == QStringLiteral("Clap"));
        CHECK(reason().lanes[2].role == QStringLiteral("clap"));
        CHECK(reason().lanes[2].instrument == QStringLiteral("drum_clap"));
        const std::vector<double> empty = reason().rows[2];
        CHECK(std::all_of(empty.begin(), empty.end(), [](double w) { return w == 0.0; }));
        CHECK_FALSE(editor.missingRoles().contains(QStringLiteral("clap")));

        // --- ein anderes Kit: was eine Rolle hat, wechselt; die Spur ohne Gegenstueck bleibt
        REQUIRE(editor.applyKit(QStringLiteral("hand_drums")));
        CHECK(reason().lanes[0].sound == QStringLiteral("lib:djembe_low"));
        CHECK(reason().lanes[0].instrument.isEmpty());
        CHECK(reason().lanes[2].instrument == QStringLiteral("drum_clap"));  // Hand drums hat keinen Clap
        CHECK(editor.roleMissingInKit(2));
        CHECK(editor.kitMessage().contains(QStringLiteral("not in the kit, kept: clap")));
        CHECK(editor.kitText() == QStringLiteral("Kit: Hand drums"));

        // --- Save as kit...: ein eigenes Kit, danach nennt das Muster es
        CHECK(editor.saveAsKit(QStringLiteral("  ")).isEmpty());
        CHECK(editor.saveAsKit(QStringLiteral("Mein Beat")) == QStringLiteral("user:mein_beat"));
        CHECK(mostRecent == QStringLiteral("Save as kit"));
        CHECK(reason().kit == QStringLiteral("user:mein_beat"));
        CHECK(editor.kitText() == QStringLiteral("Kit: Mein Beat"));
        REQUIRE(ownKits().size() == 1);
        CHECK(ownKits()[0].sounds.size() == 3);
        CHECK(editor.kitLines().contains(QStringLiteral("[My kits]")));
        CHECK(editor.kitLines().contains(QStringLiteral("*user:mein_beat")));
        CHECK(editor.saveAsKit(QStringLiteral("Mein Beat")).isEmpty());  // vergeben
        CHECK(editor.saveAsKit(QStringLiteral("Mein Beat"), true) == QStringLiteral("user:mein_beat"));

        // `LUMIVIZ_DRUM_KIT_BILD=<datei.png>` legt ein Bild des Editors mit Kit und Rollen ab
        if (const QString image = qEnvironmentVariable("LUMIVIZ_DRUM_KIT_BILD"); !image.isEmpty())
        {
            REQUIRE(editor.applyKit(QStringLiteral("808")));
            editor.resize(editor.sizeHint().expandedTo(QSize(944, 330)));
            CHECK(editor.grab().save(image));
        }
        setOwnKitFolderForTests(QString());
    }

    // Entscheide K10 a und K11 a (S124): die beiden Haken im Menue, das * im Etikett Role, die Zeile darunter
    TEST_CASE("Drum editor K10/K11: kit creates tracks; empty foreign ones are dropped; * for foreign ones with steps")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;  // leer: beide Haken an (die Vorgabe)

        DrumEditor editor;
        int changes = 0;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString&) {
            ++changes;
            editor.setLoop(fresh);
        });
        CHECK(DrumEditor::kitOptions().allRoles);
        CHECK(DrumEditor::kitOptions().removeEmpty);
        CHECK(editor.kitLines().contains(QStringLiteral("[x] Add all roles of the kit")));
        CHECK(editor.kitLines().contains(QStringLiteral("[x] Remove empty tracks the kit doesn't have")));

        // --- ein leeres Muster („Fill"): 808 legt alle acht Rollen an, ein Schritt fuer Undo
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Fill")));
        REQUIRE(editor.applyKit(QStringLiteral("808")));
        CHECK(changes == 1);
        const auto fill = [&editor] { return *editor.loop().findPattern(QStringLiteral("Fill")); };
        CHECK(fill().lanes.size() == 8);
        CHECK(editor.kitMessage().contains(QStringLiteral("8 tracks created")));
        CHECK(editor.kitMessage().startsWith(QStringLiteral("808: 0 of 0 tracks took a sound from the kit")));
        CHECK(editor.kitText() == QStringLiteral("Kit: 808"));
        CHECK(editor.missingRoles().isEmpty());
        CHECK(editor.foreignLine().isEmpty());
        CHECK(editor.findChild<QLabel*>(QStringLiteral("drumNotInKit"))->isHidden());

        // --- „Grund" mit einer Rim-Spur mit Schritt und einer leeren Clap-Spur: Lo-fi hat rim und clap,
        // Hand drums hat beide nicht — die leere faellt weg, die mit Schritten bleibt mit *
        REQUIRE(editor.showPattern(editor.loop(), QStringLiteral("Grund")));
        editor.addTrack();
        editor.setRole(2, QStringLiteral("rim"));
        editor.setSound(2, QStringLiteral("lib:rim"));
        editor.addTrack();
        editor.setRole(3, QStringLiteral("clap"));
        REQUIRE(editor.grid() != nullptr);
        {
            Loop fresh = editor.loop();
            Pattern* g = nullptr;
            for (Pattern& m : fresh.pattern)
                if (m.name == QStringLiteral("Grund")) g = &m;
            REQUIRE(g != nullptr);
            g->rows[2][6] = 1.0;  // die Rim-Spur traegt einen Schritt
            editor.setLoop(fresh);
        }
        changes = 0;
        REQUIRE(editor.applyKit(QStringLiteral("hand_drums")));
        CHECK(changes == 1);
        const auto reason = [&editor] { return *editor.loop().findPattern(QStringLiteral("Grund")); };
        QStringList roles;
        for (const Track& s : reason().lanes) roles << s.role;
        CHECK_FALSE(roles.contains(QStringLiteral("clap")));  // leer, nicht in Electro: weg
        CHECK(roles.contains(QStringLiteral("rim")));          // traegt einen Schritt: bleibt
        CHECK(editor.kitMessage().contains(QStringLiteral("empty, not in the kit, removed: ")));
        const int rim = static_cast<int>(roles.indexOf(QStringLiteral("rim")));
        REQUIRE(rim >= 0);
        CHECK(editor.roleLabel(rim) == QStringLiteral("rim *"));
        CHECK(editor.roleMissingInKit(rim));
        auto* label = editor.findChild<QToolButton*>(QStringLiteral("drumTrackRole%1").arg(rim));
        REQUIRE(label != nullptr);
        CHECK_FALSE(label->font().strikeOut());  // K11 a: keine Durchstreichung mehr
        CHECK(label->palette().color(QPalette::ButtonText) == SignalPath::deviationColor(label->palette()));
        CHECK(editor.foreignLine() == QStringLiteral("* not in the kit Hand drums — the track keeps its own sound"));
        CHECK_FALSE(editor.findChild<QLabel*>(QStringLiteral("drumNotInKit"))->isHidden());
        CHECK(roles.contains(QStringLiteral("perc 3")));  // Hand drums hat drei Percussions: angelegt
        CHECK(editor.missingRoles().isEmpty());

        // --- ein Kit mit rim: das * verschwindet, die Zeile auch
        REQUIRE(editor.applyKit(QStringLiteral("lo_fi")));
        for (int s = 0; s < static_cast<int>(reason().lanes.size()); ++s) CHECK_FALSE(editor.roleMissingInKit(s));
        CHECK(editor.foreignLine().isEmpty());

        // --- die Haken aus: wieder K2 a
        DrumEditor::setKitOptions(KitOptions{});
        CHECK(editor.kitLines().contains(QStringLiteral("[ ] Add all roles of the kit")));
        const std::size_t previous = reason().lanes.size();
        REQUIRE(editor.applyKit(QStringLiteral("electro")));
        CHECK(reason().lanes.size() == previous);

        // `LUMIVIZ_DRUM_K11_BILD=<datei.png>` legt ein Bild mit dem * und der Zeile ab
        if (const QString image = qEnvironmentVariable("LUMIVIZ_DRUM_K11_BILD"); !image.isEmpty())
        {
            DrumEditor::setKitOptions(KitOptions{true, true});
            REQUIRE(editor.applyKit(QStringLiteral("hand_drums")));
            editor.resize(editor.sizeHint().expandedTo(QSize(944, 420)));
            CHECK(editor.grab().save(image));
        }
    }
}
