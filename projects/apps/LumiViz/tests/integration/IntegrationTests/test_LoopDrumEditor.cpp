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
    Pattern grund;
    grund.name = QStringLiteral("Grund");
    grund.bars = 4;
    grund.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
                    {QStringLiteral("Snare"), QStringLiteral("kit:snare"), 0.8, 0.0, false}};
    grund.rows = {std::vector<double>(64, 0.0), std::vector<double>(64, 0.0)};
    for (int takt = 0; takt < 4; ++takt)
    {
        grund.rows[0][static_cast<std::size_t>(takt * 16)] = 1.0;       // Schlag 1
        grund.rows[0][static_cast<std::size_t>(takt * 16 + 8)] = 0.5;   // Schlag 3
        grund.rows[1][static_cast<std::size_t>(takt * 16 + 4)] = 1.0;   // Schlag 2
        grund.rows[1][static_cast<std::size_t>(takt * 16 + 13)] = 0.7;  // im Schlag 4, zweites Sechzehntel
    }
    Pattern fill;
    fill.name = QStringLiteral("Fill");
    fill.bars = 4;
    loop.pattern = {grund, fill};
    loop.channels = {{QStringLiteral("Drums"),
                     true,
                     {{QStringLiteral("Grund"), 0, 1}, {QStringLiteral("Grund"), 4, 1}, {QStringLiteral("Fill"), 12, 1}}},
                    {QStringLiteral("Perc"), true, {{QStringLiteral("Grund"), 8, 1}}}};
    loop.sanitize();  // seit Stufe 15l: die Kennungen der Kanaele
    return loop;
}

bool inOrdnung(const Loop& loop)
{
    Loop gerichtet = loop;
    QStringList bericht;
    gerichtet.sanitize(&bericht);
    return bericht.isEmpty() && gerichtet == loop;
}

void maus(QWidget& ziel, QEvent::Type art, QPoint ort, Qt::MouseButton taste, Qt::MouseButtons tasten)
{
    QMouseEvent ereignis(art, QPointF(ort), QPointF(ziel.mapToGlobal(ort)), taste, tasten, Qt::NoModifier);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

void klick(QWidget& ziel, QPoint ort)
{
    maus(ziel, QEvent::MouseButtonPress, ort, Qt::LeftButton, Qt::LeftButton);
    maus(ziel, QEvent::MouseButtonRelease, ort, Qt::LeftButton, Qt::NoButton);
}

/// Ein Klick mit gedrueckter Shift-Taste (in der Zeile der Takte: die Einfuegemarke, B4 b).
void shiftKlick(QWidget& ziel, QPoint ort)
{
    for (const auto& [art, tasten] : {std::pair{QEvent::MouseButtonPress, Qt::MouseButtons(Qt::LeftButton)},
                                      std::pair{QEvent::MouseButtonRelease, Qt::MouseButtons(Qt::NoButton)}})
    {
        QMouseEvent ereignis(art, QPointF(ort), QPointF(ziel.mapToGlobal(ort)), Qt::LeftButton, tasten, Qt::ShiftModifier);
        QCoreApplication::sendEvent(&ziel, &ereignis);
    }
}

struct EigeneEinstellungen
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    EigeneEinstellungen()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopDrumEditor"));
        QSettings().clear();
    }
    ~EigeneEinstellungen()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

}  // namespace

TEST_SUITE("LoopDrumEditor")
{
    TEST_CASE("Loop bearbeiten: einen Clip von seiner Basis loesen")
    {
        Loop loop = probe();
        REQUIRE(inOrdnung(loop));
        CHECK(baseUsers(loop, QStringLiteral("Grund")) == 3);
        CHECK(newBaseFrom(loop, 0, 1) == QStringLiteral("Grund 2"));
        CHECK(loop.channels[0].clips[1].pattern == QStringLiteral("Grund 2"));
        CHECK(baseUsers(loop, QStringLiteral("Grund")) == 2);
        REQUIRE(loop.findPattern(QStringLiteral("Grund 2")) != nullptr);
        // die Kopie traegt denselben Inhalt
        Pattern kopie = *loop.findPattern(QStringLiteral("Grund 2"));
        kopie.name = QStringLiteral("Grund");
        CHECK(kopie == *loop.findPattern(QStringLiteral("Grund")));
        // der naechste freie Name
        CHECK(newBaseFrom(loop, 1, 0) == QStringLiteral("Grund 3"));
        // der letzte Clip der Basis: das Original geht mit
        CHECK(newBaseFrom(loop, 0, 0) == QStringLiteral("Grund 4"));
        CHECK(loop.findPattern(QStringLiteral("Grund")) == nullptr);
        CHECK(newBaseFrom(loop, 0, 9).isEmpty());
        CHECK(inOrdnung(loop));
    }

    TEST_CASE("Loop bearbeiten: die Laenge des Musters — seine Clips wachsen mit, Clips dahinter ruecken")
    {
        Loop loop = probe();
        REQUIRE(setPatternBars(loop, QStringLiteral("Grund"), 6));
        const Pattern* grund = loop.findPattern(QStringLiteral("Grund"));
        REQUIRE(grund != nullptr);
        CHECK(grund->bars == 6);
        CHECK(grund->rows[0].size() == 96);
        CHECK(grund->rows[0][48] == 1.0);  // was da war, bleibt
        CHECK(grund->rows[0][64] == 0.0);  // angehaengt wird Stille
        // Drums: 0 bis 6, dann 6 bis 12 (rueckt von 4), Fill bleibt bei 12
        CHECK(loop.channels[0].clips[0].startBar == 0);
        CHECK(loop.channels[0].clips[1].startBar == 6);
        CHECK(loop.channels[0].clips[2].startBar == 12);
        CHECK(loop.channels[1].clips[0].startBar == 8);
        CHECK(inOrdnung(loop));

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
        CHECK(inOrdnung(loop));
    }

    TEST_CASE("Loop bearbeiten: das Raster — jeder Schritt bleibt an seiner Stelle im Takt, wo es sie noch gibt")
    {
        Loop loop = probe();
        CHECK_FALSE(setGrid(loop, 4, 4));  // schon so
        // groeber: zwei Schritte je Schlag — die Achtel bleiben, die Sechzehntel dazwischen gehen
        REQUIRE(setGrid(loop, 4, 2));
        CHECK(loop.stepsPerBar() == 8);
        const Pattern* grund = loop.findPattern(QStringLiteral("Grund"));
        REQUIRE(grund->rows[0].size() == 32);
        CHECK(grund->rows[0][0] == 1.0);   // Schlag 1
        CHECK(grund->rows[0][4] == 0.5);   // Schlag 3
        CHECK(grund->rows[1][2] == 1.0);   // Schlag 2
        CHECK(grund->rows[1][6] == 0.0);   // das zweite Sechzehntel im Schlag 4 gibt es nicht mehr
        CHECK(grund->rows[1][7] == 0.0);
        CHECK(inOrdnung(loop));

        // feiner: jeder Schritt steht, wo er stand
        Loop fein = probe();
        REQUIRE(setGrid(fein, 4, 8));
        const Pattern* f = fein.findPattern(QStringLiteral("Grund"));
        REQUIRE(f->rows[1].size() == 128);
        CHECK(f->rows[1][8] == 1.0);    // Schlag 2
        CHECK(f->rows[1][26] == 0.7);   // Schlag 4, zweites Sechzehntel = drittes Zweiunddreissigstel
        CHECK(f->rows[1][25] == 0.0);
        CHECK(inOrdnung(fein));

        // weniger Schlaege je Takt: der vierte Schlag faellt weg, die ersten drei bleiben
        Loop drei = probe();
        REQUIRE(setGrid(drei, 3, 4));
        const Pattern* d = drei.findPattern(QStringLiteral("Grund"));
        REQUIRE(d->rows[0].size() == 48);
        CHECK(d->rows[0][0] == 1.0);
        CHECK(d->rows[0][8] == 0.5);
        CHECK(d->rows[0][12] == 1.0);  // der naechste Takt beginnt jetzt hier
        CHECK(d->rows[1][4] == 1.0);
        CHECK(inOrdnung(drei));
        // in ihren Grenzen
        REQUIRE(setGrid(drei, 99, 0));
        CHECK(drei.beatsPerBar == kGridMax);
        CHECK(drei.stepsPerBeat == 1);
    }

    TEST_CASE("Loop bearbeiten: Spuren anhaengen und entfernen")
    {
        Loop loop = probe();
        const QStringList kit = {QStringLiteral("kit:clap"), QStringLiteral("kit:kick"), QStringLiteral("kit:snare")};
        CHECK(addTrack(loop, QStringLiteral("Grund"), kit) == 2);
        const Pattern* grund = loop.findPattern(QStringLiteral("Grund"));
        CHECK(grund->lanes[2].name == QStringLiteral("Track 1"));
        CHECK(grund->lanes[2].sound == QStringLiteral("kit:clap"));  // der erste, den das Muster noch nicht spielt
        CHECK(grund->rows[2].size() == 64);
        CHECK(addTrack(loop, QStringLiteral("Grund"), kit) == 3);
        grund = loop.findPattern(QStringLiteral("Grund"));
        CHECK(grund->lanes[3].name == QStringLiteral("Track 2"));
        CHECK(grund->lanes[3].sound.isEmpty());  // alle vergeben
        // ein leeres Muster bekommt seine erste Spur
        CHECK(addTrack(loop, QStringLiteral("Fill"), {}) == 0);
        CHECK(addTrack(loop, QStringLiteral("gibt es nicht"), kit) == -1);
        CHECK(inOrdnung(loop));

        CHECK(deleteTrack(loop, QStringLiteral("Grund"), 0));
        grund = loop.findPattern(QStringLiteral("Grund"));
        REQUIRE(grund->lanes.size() == 3);
        CHECK(grund->lanes[0].name == QStringLiteral("Snare"));
        CHECK(grund->rows[0][4] == 1.0);  // ihre Zeile ist mitgekommen
        CHECK_FALSE(deleteTrack(loop, QStringLiteral("Grund"), 3));
        CHECK(inOrdnung(loop));
    }

    TEST_CASE("Schritt-Raster: ein Klick schaltet, Ziehen malt, unten zieht man die Lautstaerke")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        StepGrid raster;  // nicht gezeigt: kein Fenster
        const Loop loop = probe();
        raster.setPattern(loop.pattern[0], 4, 4);
        CHECK_FALSE(raster.grab().isNull());

        int aenderungen = 0;
        QString zuletzt;
        QObject::connect(&raster, &StepGrid::changed, &raster, [&](const Pattern&, const QString& was) {
            ++aenderungen;
            zuletzt = was;
        });
        int gewaehlt = -1;
        QObject::connect(&raster, &StepGrid::trackSelected, &raster, [&](int spur) { gewaehlt = spur; });

        // Geometrie: 64 Schritte, zwischen den Schlaegen mehr Luft
        const int breit = StepGrid::kStepWidth + StepGrid::kStepGap;
        CHECK(raster.xFromStep(1) - raster.xFromStep(0) == breit);
        CHECK(raster.xFromStep(4) - raster.xFromStep(3) == breit + StepGrid::kBeatGap);
        CHECK(raster.stepAt(raster.xFromStep(13) + 3) == 13);
        CHECK(raster.stepAt(raster.xFromStep(3) + StepGrid::kStepWidth + 1) == -1);  // die Luecke
        CHECK(raster.stepAt(raster.xFromStep(63) + 3) == 63);
        CHECK(raster.stepAt(raster.xFromStep(64) + 3) == -1);
        CHECK(raster.sizeHint().width() > 64 * breit);
        CHECK(raster.loudnessTop() == raster.yFromTrack(2) + StepGrid::kGapHeight);
        CHECK(raster.track() == 0);  // die erste Spur ist angeklickt

        const auto zelle = [&](int spur, int schritt) {
            return QPoint(raster.xFromStep(schritt) + 4, raster.yFromTrack(spur) + StepGrid::kRowHeight / 2);
        };

        // ein freier Schritt geht an, mit voller Lautstaerke — und die Spur ist gewaehlt
        klick(raster, zelle(1, 2));
        CHECK(aenderungen == 1);
        CHECK(zuletzt == QStringLiteral("Edit steps"));
        CHECK(raster.pattern().rows[1][2] == 1.0);
        CHECK(gewaehlt == 1);
        CHECK(raster.track() == 1);
        // ein gesetzter geht aus
        klick(raster, zelle(1, 4));
        CHECK(raster.pattern().rows[1][4] == 0.0);
        CHECK(aenderungen == 2);

        // ziehen malt: von einem freien Schritt aus gehen alle ueberfahrenen an, einmal gemeldet
        maus(raster, QEvent::MouseButtonPress, zelle(0, 1), Qt::LeftButton, Qt::LeftButton);
        maus(raster, QEvent::MouseMove, zelle(0, 2), Qt::NoButton, Qt::LeftButton);
        maus(raster, QEvent::MouseMove, zelle(0, 3), Qt::NoButton, Qt::LeftButton);
        maus(raster, QEvent::MouseMove, zelle(1, 3), Qt::NoButton, Qt::LeftButton);  // in die Zeile daneben: es bleibt bei der Spur
        maus(raster, QEvent::MouseButtonRelease, zelle(0, 3), Qt::LeftButton, Qt::NoButton);
        CHECK(aenderungen == 3);
        CHECK(raster.pattern().rows[0][1] == 1.0);
        CHECK(raster.pattern().rows[0][2] == 1.0);
        CHECK(raster.pattern().rows[0][3] == 1.0);
        CHECK(raster.pattern().rows[1][3] == 0.0);
        // von einem gesetzten aus gehen sie aus; ein Schritt mit halber Lautstaerke auch
        maus(raster, QEvent::MouseButtonPress, zelle(0, 8), Qt::LeftButton, Qt::LeftButton);
        maus(raster, QEvent::MouseMove, zelle(0, 3), Qt::NoButton, Qt::LeftButton);
        maus(raster, QEvent::MouseButtonRelease, zelle(0, 3), Qt::LeftButton, Qt::NoButton);
        CHECK(raster.pattern().rows[0][8] == 0.0);
        CHECK(raster.pattern().rows[0][3] == 0.0);
        CHECK(raster.pattern().rows[0][2] == 1.0);  // nicht ueberfahren (die Maus sprang)
        CHECK(aenderungen == 4);

        // die Lautstaerke je Schritt der angeklickten Spur (Kick): oben voll, in der Mitte halb, ganz unten aus
        REQUIRE(raster.track() == 0);
        const int oben = raster.loudnessTop();
        const int hoch = StepGrid::kLoudnessHeight;
        klick(raster, QPoint(raster.xFromStep(0) + 4, oben + 3 + (hoch - 6) / 2));
        CHECK(zuletzt == QStringLiteral("Change step volume"));
        CHECK(raster.pattern().rows[0][0] == doctest::Approx(0.5).epsilon(0.05));
        klick(raster, QPoint(raster.xFromStep(5) + 4, oben + 3));  // ein freier Schritt: er geht an
        CHECK(raster.pattern().rows[0][5] == doctest::Approx(1.0));
        klick(raster, QPoint(raster.xFromStep(5) + 4, oben + hoch - 2));
        CHECK(raster.pattern().rows[0][5] == 0.0);
        const int vorher = aenderungen;
        klick(raster, QPoint(raster.xFromStep(6) + 4, oben + hoch - 2));  // aus bleibt aus: nichts zu melden
        CHECK(aenderungen == vorher);

        raster.setMarker(17.5);
        CHECK_FALSE(raster.grab().isNull());
    }

    TEST_CASE("Drum-Editor: mehrere Schritte markieren, kopieren, einfuegen, versetzen und drehen")
    {
        // Stufe 13b (S113), Skizze §4i; Entscheide V1 a, V2 a, V3 a.
        // probe(): je Takt Kick auf Schritt 0 (1,0) und 8 (0,5), Snare auf 4 (1,0) und 13 (0,7)
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        DrumEditor editor;  // nicht gezeigt: kein Fenster
        int aenderungen = 0;
        QString zuletzt;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
            ++aenderungen;
            zuletzt = was;
            editor.setLoop(neu);  // wie das Panel: die Fassung kommt zurueck
        });
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        StepGrid& raster = *editor.grid();
        auto* zeile = editor.findChild<QLabel*>(QStringLiteral("drumSelection"));
        REQUIRE(zeile != nullptr);
        const auto kick = [&editor](int schritt) {
            return editor.loop().findPattern(QStringLiteral("Grund"))->rows[0][static_cast<std::size_t>(schritt)];
        };
        const auto snare = [&editor](int schritt) {
            return editor.loop().findPattern(QStringLiteral("Grund"))->rows[1][static_cast<std::size_t>(schritt)];
        };
        const auto ort = [&raster](int spur, int schritt) {
            return QPoint(raster.xFromStep(schritt) + 3, raster.yFromTrack(spur) + 10);
        };
        const auto mausMit = [&raster](QEvent::Type art, QPoint wo, Qt::MouseButtons tasten, Qt::KeyboardModifiers dazu) {
            QMouseEvent ereignis(art, QPointF(wo), QPointF(raster.mapToGlobal(wo)),
                                 art == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, tasten, dazu);
            QCoreApplication::sendEvent(&raster, &ereignis);
        };
        const auto taste = [&raster](int key, Qt::KeyboardModifiers dazu = Qt::NoModifier) {
            QKeyEvent ereignis(QEvent::KeyPress, key, dazu);
            QCoreApplication::sendEvent(&raster, &ereignis);
        };
        const auto rahmen = [&](int spurVon, int schrittVon, int spurBis, int schrittBis) {
            mausMit(QEvent::MouseButtonPress, ort(spurVon, schrittVon), Qt::LeftButton, Qt::ShiftModifier);
            mausMit(QEvent::MouseMove, ort(spurBis, schrittBis), Qt::LeftButton, Qt::ShiftModifier);
            mausMit(QEvent::MouseButtonRelease, ort(spurBis, schrittBis), Qt::NoButton, Qt::ShiftModifier);
        };

        // ohne Auswahl sagt die Zeile, wie man markiert
        CHECK(zeile->text().startsWith(QStringLiteral("Shift+drag selects steps")));
        CHECK(raster.insertMarker() == 0);

        SUBCASE("Shift+Ziehen markiert einen Bereich, Ctrl+Klick einen Schritt, nichts davon aendert das Muster")
        {
            rahmen(0, 0, 1, 15);
            CHECK(raster.marked().size() == 32u);  // der ganze Bereich, auch die leeren Schritte
            CHECK(raster.isMarked(1, 7));
            CHECK(zeile->text().startsWith(QStringLiteral("32 steps in 2 tracks selected")));
            // von rechts unten nach links oben gezogen ist es derselbe Bereich
            rahmen(1, 15, 0, 0);
            CHECK(raster.marked().size() == 32u);
            // Ctrl+Klick nimmt einen heraus und einen dazu
            mausMit(QEvent::MouseButtonPress, ort(0, 3), Qt::LeftButton, Qt::ControlModifier);
            mausMit(QEvent::MouseButtonRelease, ort(0, 3), Qt::NoButton, Qt::ControlModifier);
            CHECK(raster.marked().size() == 31u);
            CHECK_FALSE(raster.isMarked(0, 3));
            mausMit(QEvent::MouseButtonPress, ort(1, 40), Qt::LeftButton, Qt::ControlModifier);
            mausMit(QEvent::MouseButtonRelease, ort(1, 40), Qt::NoButton, Qt::ControlModifier);
            CHECK(raster.isMarked(1, 40));
            CHECK(aenderungen == 0);
            CHECK(kick(3) == 0.0);  // der Ctrl+Klick hat den Schritt nicht gesetzt
            // ein Klick ohne Taste setzt weiter einen Schritt — die Marken bleiben
            klick(raster, ort(0, 3));
            CHECK(kick(3) == 1.0);
            CHECK(raster.marked().size() == 32u);
            taste(Qt::Key_Escape);
            CHECK(raster.marked().empty());
            taste(Qt::Key_A, Qt::ControlModifier);
            CHECK(raster.marked().size() == 128u);
        }
        SUBCASE("Ctrl+C und Ctrl+V: die Kopie ersetzt den Bereich an der Einfuegemarke, die Marke rueckt weiter")
        {
            klick(raster, ort(0, 33));  // im dritten Takt ein Schritt, den der erste nicht hat
            REQUIRE(kick(33) == 1.0);
            rahmen(0, 0, 1, 15);
            taste(Qt::Key_C, Qt::ControlModifier);
            CHECK(raster.hasCopy());
            // Shift+Klick in die Zeile der Takte setzt die Marke (B4 b; ein Klick setzt die Abspielstelle)
            shiftKlick(raster, QPoint(raster.xFromStep(32) + 3, 5));
            CHECK(raster.insertMarker() == 32);
            const int vorher = aenderungen;
            taste(Qt::Key_V, Qt::ControlModifier);
            CHECK(aenderungen == vorher + 1);
            CHECK(zuletzt == QStringLiteral("Paste steps"));
            CHECK(kick(33) == 0.0);  // V1 a: wo die Kopie leer ist, ist es danach leer
            CHECK(kick(32) == 1.0);
            CHECK(snare(45) == 0.7);
            CHECK(raster.insertMarker() == 48);
            CHECK(raster.marked().size() == 32u);  // markiert ist, was eingefuegt wurde
            CHECK(raster.isMarked(0, 32));
            CHECK(inOrdnung(editor.loop()));
            // hinter dem Ende passt nichts mehr: der Editor sagt es
            shiftKlick(raster, QPoint(raster.xFromStep(63) + StepGrid::kStepWidth + 2, 5));
            CHECK(raster.insertMarker() == 64);
            taste(Qt::Key_V, Qt::ControlModifier);
            CHECK(aenderungen == vorher + 1);
            CHECK(raster.message() == QStringLiteral("4 step(s) did not fit into the pattern"));
            CHECK(zeile->text().startsWith(QStringLiteral("4 step(s) did not fit into the pattern")));
            // halb ueber das Ende: der vordere Teil kommt, der Rest wird gezaehlt
            raster.setInsertMarker(56);
            taste(Qt::Key_V, Qt::ControlModifier);
            CHECK(kick(56) == 1.0);
            CHECK(raster.message() == QStringLiteral("2 step(s) did not fit into the pattern"));
        }
        SUBCASE("dazulegen laesst stehen, was am Ziel gesetzt ist; Ctrl+X leert die Quelle")
        {
            klick(raster, ort(0, 33));
            rahmen(0, 0, 0, 15);  // nur die Kick im ersten Takt
            taste(Qt::Key_X, Qt::ControlModifier);
            CHECK(zuletzt == QStringLiteral("Clear steps"));
            CHECK(kick(0) == 0.0);
            CHECK(kick(8) == 0.0);
            // die Kopie (Kick auf 0 und 8) zwei Schritte hinter den Taktanfang: auf 34 und 42
            raster.setInsertMarker(34);
            taste(Qt::Key_V, Qt::ControlModifier | Qt::ShiftModifier);
            CHECK(zuletzt == QStringLiteral("Paste steps, keep existing"));
            CHECK(kick(34) == 1.0);
            CHECK(kick(42) == 0.5);
            CHECK(kick(33) == 1.0);  // lag im Bereich der Kopie auf einem leeren Schritt — und bleibt
            CHECK(kick(40) == 0.5);
            CHECK(snare(36) == 1.0); // die Snare war nicht in der Kopie
        }
        SUBCASE("verstreute Schritte: nur ihre Stellen werden geschrieben (V2 a)")
        {
            raster.mark({{0, 0}, {0, 8}});
            REQUIRE(raster.copy());
            klick(raster, ort(0, 20));  // zwischen den Zielen ein Schritt
            REQUIRE(raster.insertAt({0, 17}, true));
            CHECK(kick(17) == 1.0);
            CHECK(kick(25) == 0.5);
            CHECK(kick(20) == 1.0);  // unberuehrt
            CHECK(raster.marked() == std::vector<StepPlace>{{0, 17}, {0, 25}});
            // Paste here in eine andere Spur
            REQUIRE(raster.insertAt({1, 0}, true));
            CHECK(snare(0) == 1.0);
            CHECK(snare(8) == 0.5);
        }
        SUBCASE("die Pfeiltasten versetzen — was unterwegs ueberfahren wird, bleibt; am Rand ist Schluss")
        {
            raster.mark({{0, 0}});
            for (int i = 0; i < 8; ++i) taste(Qt::Key_Right);
            CHECK(zuletzt == QStringLiteral("Move steps"));
            CHECK(aenderungen == 8);
            CHECK(kick(0) == 0.0);
            CHECK(kick(8) == 1.0);  // liegt jetzt auf der leisen Kick von Schritt 8
            taste(Qt::Key_Right);
            CHECK(kick(9) == 1.0);
            CHECK(kick(8) == 0.5);  // die ueberfahrene ist wieder da
            CHECK(raster.marked() == std::vector<StepPlace>{{0, 9}});
            taste(Qt::Key_Down);
            CHECK(snare(9) == 1.0);
            CHECK(kick(9) == 0.0);
            // am Rand: unter der Snare ist keine Spur mehr (V3 a)
            const int vorher = aenderungen;
            taste(Qt::Key_Down);
            CHECK(aenderungen == vorher);
            CHECK(snare(9) == 1.0);
            // links am Anfang ebenso, fuer die ganze Auswahl
            raster.mark({{0, 16}, {1, 20}, {1, 0}});
            taste(Qt::Key_Left);
            CHECK(aenderungen == vorher);
            CHECK(kick(16) == 1.0);
            CHECK(inOrdnung(editor.loop()));
        }
        SUBCASE("Alt+Pfeil dreht im Kreis, Entf leert, Ctrl+D haengt die Auswahl noch einmal an")
        {
            raster.mark({{1, 61}});  // die leise Snare im letzten Takt
            for (int i = 0; i < 3; ++i) taste(Qt::Key_Right, Qt::AltModifier);
            CHECK(zuletzt == QStringLiteral("Rotate steps"));
            CHECK(snare(61) == 0.0);
            CHECK(snare(0) == 0.7);  // hinten hinaus, vorn herein
            taste(Qt::Key_Left, Qt::AltModifier);
            CHECK(snare(63) == 0.7);
            CHECK(snare(0) == 0.0);

            raster.mark({{0, 0}, {0, 8}});
            taste(Qt::Key_Delete);
            CHECK(zuletzt == QStringLiteral("Clear steps"));
            CHECK(kick(0) == 0.0);
            CHECK(kick(8) == 0.0);

            rahmen(1, 0, 1, 7);  // die Snare, erste Takthaelfte (ein Schlag auf 4)
            klick(raster, ort(1, 9));  // dahinter ein Schritt, den die Kopie ersetzt
            taste(Qt::Key_D, Qt::ControlModifier);
            CHECK(zuletzt == QStringLiteral("Duplicate steps"));
            CHECK(snare(12) == 1.0);
            CHECK(snare(9) == 0.0);
            CHECK(snare(13) == 0.0);  // die leise Snare auf 13 lag im Ziel und ist ersetzt
            CHECK(raster.marked().size() == 8u);
            CHECK(raster.isMarked(1, 8));
        }
        SUBCASE("der Haken Right-click deletes: aus oeffnet der Rechtsklick das Menue, an leert er den Schritt")
        {
            // Wunsch Patrik S113; die App merkt die Stellung
            auto* haken = editor.findChild<QCheckBox*>(QStringLiteral("drumRightClickDeletes"));
            REQUIRE(haken != nullptr);
            CHECK_FALSE(haken->isChecked());  // frische Einstellungen: aus
            CHECK_FALSE(raster.rightClickDeletes());
            const auto rechts = [&](QPoint wo) {
                QMouseEvent ereignis(QEvent::MouseButtonPress, QPointF(wo), QPointF(raster.mapToGlobal(wo)),
                                     Qt::RightButton, Qt::RightButton, Qt::NoModifier);
                QCoreApplication::sendEvent(&raster, &ereignis);
            };
            rechts(ort(0, 0));
            CHECK(aenderungen == 0);  // aus: der Rechtsklick leert nichts
            CHECK(kick(0) == 1.0);
            // was das Menue fuer den Schritt unter der Maus tut
            REQUIRE(raster.clearStep({0, 0}));
            CHECK(zuletzt == QStringLiteral("Clear step"));
            CHECK(kick(0) == 0.0);
            CHECK_FALSE(raster.clearStep({0, 0}));  // schon aus

            haken->setChecked(true);
            CHECK(raster.rightClickDeletes());
            CHECK(QSettings().value(QStringLiteral("loop/drumRightClickDeletes")).toBool());
            rechts(ort(0, 8));
            CHECK(kick(8) == 0.0);
            CHECK(zuletzt == QStringLiteral("Clear step"));
            const int vorher = aenderungen;
            rechts(ort(0, 9));  // ein leerer Schritt: nichts zu leeren
            CHECK(aenderungen == vorher);
            // auf einem von mehreren markierten leert er nicht (dort oeffnet sich das Menue)
            raster.mark({{1, 4}, {1, 13}});
            rechts(ort(1, 4));
            CHECK(aenderungen == vorher);
            CHECK(snare(4) == 1.0);
            // ein neues Fenster kennt die Stellung
            DrumEditor zweiter;
            auto* zweiterHaken = zweiter.findChild<QCheckBox*>(QStringLiteral("drumRightClickDeletes"));
            REQUIRE(zweiterHaken != nullptr);
            CHECK(zweiterHaken->isChecked());
            CHECK(zweiter.grid()->rightClickDeletes());
        }
        SUBCASE("das Bild: markierte Schritte tragen einen Rand, die Einfuegemarke steht im Kopf")
        {
            rahmen(0, 0, 1, 15);
            raster.setInsertMarker(24);  // im sichtbaren Teil: Takt 2, dritter Schlag
            const QImage bild = editor.grab().toImage();
            CHECK_FALSE(bild.isNull());
            if (const QString datei = qEnvironmentVariable("LUMIVIZ_DRUM_MARKEN_BILD"); !datei.isEmpty())
                CHECK(bild.save(datei));
        }
    }

    TEST_CASE("Drum-Editor: zeigt eine Basis, jede Aenderung ist eine neue Fassung des Loops")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        DrumEditor editor;  // nicht gezeigt: kein Fenster
        editor.setKitSounds({QStringLiteral("kit:clap"), QStringLiteral("kit:kick"), QStringLiteral("kit:snare")});
        int aenderungen = 0;
        QString zuletzt;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
            ++aenderungen;
            zuletzt = was;
            editor.setLoop(neu);  // wie das Panel: die Fassung kommt zurueck
        });

        CHECK_FALSE(editor.showPattern(probe(), QStringLiteral("gibt es nicht")));
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        CHECK(editor.windowTitle() == QStringLiteral("Drum pattern: Grund"));
        auto* basis = editor.findChild<QLabel*>(QStringLiteral("drumBase"));
        auto* nutzer = editor.findChild<QLabel*>(QStringLiteral("drumUsers"));
        auto* takte = editor.findChild<QSpinBox*>(QStringLiteral("drumBars"));
        // Stufe 15a (RS1 a): das Raster steht hier nur noch als Text — eingestellt wird es im Loop-Panel
        auto* rasterText = editor.findChild<QLabel*>(QStringLiteral("drumGrid"));
        auto* offset = editor.findChild<QDoubleSpinBox*>(QStringLiteral("drumSwingOffset"));
        auto* spielt = editor.findChild<QLabel*>(QStringLiteral("drumSwingPlays"));
        CHECK(editor.findChild<QSpinBox*>(QStringLiteral("drumBeats")) == nullptr);
        CHECK(editor.findChild<QDoubleSpinBox*>(QStringLiteral("drumSwing")) == nullptr);
        auto* laut = editor.findChild<QLabel*>(QStringLiteral("drumStepVolume"));
        auto* spitze = editor.findChild<QLabel*>(QStringLiteral("drumPeak"));
        auto* play = editor.findChild<QPushButton*>(QStringLiteral("drumPlay"));
        REQUIRE(basis != nullptr);
        REQUIRE(nutzer != nullptr);
        REQUIRE(takte != nullptr);
        REQUIRE(rasterText != nullptr);
        REQUIRE(offset != nullptr);
        REQUIRE(spielt != nullptr);
        REQUIRE(laut != nullptr);
        REQUIRE(spitze != nullptr);
        REQUIRE(play != nullptr);
        CHECK(basis->text() == QStringLiteral("Grund"));
        CHECK(nutzer->text().contains(QStringLiteral("used by 3 clips")));
        CHECK(takte->value() == 4);
        CHECK(rasterText->text() == QStringLiteral("Grid of the loop: 4 beats per bar · 4 steps per beat · swing 0 %"));
        CHECK_FALSE(rasterText->isEnabled());  // grau: eine Auskunft
        CHECK(offset->value() == 0.0);
        CHECK(spielt->text() == QStringLiteral("plays 0 %"));
        CHECK(laut->text() == QStringLiteral("Step volume: Kick"));
        CHECK(editor.grid()->pattern() == probe().pattern[0]);
        CHECK_FALSE(editor.grab().isNull());
        CHECK(aenderungen == 0);  // zeigen aendert nichts

        // die Takte: das Feld meldet, die Clips wachsen mit
        takte->setValue(6);
        CHECK(zuletzt == QStringLiteral("Change pattern length"));
        CHECK(editor.loop().findPattern(QStringLiteral("Grund"))->bars == 6);
        CHECK(editor.loop().channels[0].clips[1].startBar == 6);
        CHECK(editor.grid()->pattern().rows[0].size() == 96);
        // das Raster des ganzen Loops kommt vom Panel (setLoop) und steht dann da
        {
            Loop anders = editor.loop();
            REQUIRE(setGrid(anders, 3, 4));
            anders.swing = 0.25;
            editor.setLoop(anders);
        }
        CHECK(rasterText->text() == QStringLiteral("Grid of the loop: 3 beats per bar · 4 steps per beat · swing 25 %"));
        CHECK(spielt->text() == QStringLiteral("plays 25 %"));
        // der Swing offset dieses Musters (RS1-1 a): das Feld meldet, gespielt wird Loop + Offset
        offset->setValue(-10.0);
        CHECK(zuletzt == QStringLiteral("Change swing offset"));
        CHECK(editor.loop().findPattern(QStringLiteral("Grund"))->swingOffset == doctest::Approx(-0.1));
        CHECK(spielt->text() == QStringLiteral("plays 15 %"));
        const int vorher = aenderungen;
        editor.setSwingOffset(-0.1);  // derselbe Wert: kein Schritt fuer Undo
        CHECK(aenderungen == vorher);
        editor.setSwingOffset(-0.5);  // mehr, als der Loop swingt: gespielt wird 0
        CHECK(spielt->text() == QStringLiteral("plays 0 %"));
        editor.setSwingOffset(0.0);

        // Spuren
        editor.addTrack();
        CHECK(zuletzt == QStringLiteral("Add track"));
        const Pattern* grund = editor.loop().findPattern(QStringLiteral("Grund"));
        REQUIRE(grund->lanes.size() == 3);
        CHECK(grund->lanes[2].sound == QStringLiteral("kit:clap"));
        CHECK(laut->text() == QStringLiteral("Step volume: Track 1"));  // die neue Spur ist angeklickt
        editor.renameTrack(2, QStringLiteral(" Clap "));
        editor.setSound(2, QStringLiteral("C:/samples/hand.wav"));
        editor.setLoudness(2, 0.6);
        editor.setPan(2, -0.3);
        editor.setMuted(2, true);
        grund = editor.loop().findPattern(QStringLiteral("Grund"));
        CHECK(grund->lanes[2].name == QStringLiteral("Clap"));
        CHECK(grund->lanes[2].sound == QStringLiteral("C:/samples/hand.wav"));
        CHECK(grund->lanes[2].loudness == doctest::Approx(0.6));
        CHECK(grund->lanes[2].pan == doctest::Approx(-0.3));
        CHECK(grund->lanes[2].muted);
        CHECK(zuletzt == QStringLiteral("Mute track"));
        CHECK_FALSE(editor.grab().isNull());
        // `LUMIVIZ_DRUM_EDITOR_BILD=<datei.png>` legt ein Bild des Editors ab
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_DRUM_EDITOR_BILD"); !bild.isEmpty())
        {
            editor.grid()->setMarker(9.5);
            editor.setPeak(0.84);
            CHECK(editor.grab().save(bild));
            editor.grid()->setMarker(-1.0);
            editor.setPeak(-1.0);
        }

        // ein Schritt im Raster wird eine Fassung des Loops
        StepGrid* raster = editor.grid();
        klick(*raster, QPoint(raster->xFromStep(2) + 4, raster->yFromTrack(2) + StepGrid::kRowHeight / 2));
        CHECK(zuletzt == QStringLiteral("Edit steps"));
        CHECK(editor.loop().findPattern(QStringLiteral("Grund"))->rows[2][2] == 1.0);

        editor.deleteTrack(2);
        CHECK(zuletzt == QStringLiteral("Remove track"));
        CHECK(editor.loop().findPattern(QStringLiteral("Grund"))->lanes.size() == 2);

        // ein Muster ohne Spuren (Befund Patrik S111: der leere Editor sah zerrissen aus):
        // ein Hinweis steht da, und ein hohes Fenster laesst die Luft unten, nicht zwischen den Zeilen
        {
            auto* hinweis = editor.findChild<QLabel*>(QStringLiteral("drumEmptyHint"));
            REQUIRE(hinweis != nullptr);
            CHECK(hinweis->isHidden());
            Loop leerLoop;
            Pattern leer;
            leer.name = QStringLiteral("Leer");
            leerLoop.pattern = {leer};
            leerLoop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("Leer"), 0, 1}}}};
            leerLoop.sanitize();
            DrumEditor leerer;
            REQUIRE(leerer.showPattern(leerLoop, QStringLiteral("Leer")));
            auto* leerHinweis = leerer.findChild<QLabel*>(QStringLiteral("drumEmptyHint"));
            REQUIRE(leerHinweis != nullptr);
            CHECK_FALSE(leerHinweis->isHidden());
            leerer.resize(1230, 900);
            leerer.setAttribute(Qt::WA_DontShowOnScreen);
            leerer.show();
            QCoreApplication::processEvents();
            auto* takteFeld = leerer.findChild<QSpinBox*>(QStringLiteral("drumBars"));
            auto* neu = leerer.findChild<QPushButton*>(QStringLiteral("drumAddTrack"));
            if (takteFeld != nullptr && neu != nullptr)
            {
                // Kopf, Raster-Zeile und Spuren stehen dicht untereinander, oben im Fenster
                const int kopfY = takteFeld->mapTo(&leerer, QPoint(0, 0)).y();
                const int neuY = neu->mapTo(&leerer, QPoint(0, 0)).y();
                CHECK(kopfY < 40);
                CHECK(neuY < 200);
                CHECK(leerHinweis->mapTo(&leerer, QPoint(0, 0)).y() < 320);
            }
            else
                MESSAGE("drumBars oder drumAddTrack nicht gefunden — Lage nicht geprueft");
            if (const QString bild = qEnvironmentVariable("LUMIVIZ_DRUM_EDITOR_BILD"); !bild.isEmpty())
                CHECK(leerer.grab().save(bild + QStringLiteral(".leer.png")));
            leerer.addTrack();
        }

        // Play pattern und die Spitze
        int verlangt = 0;
        bool spielen = false;
        QObject::connect(&editor, &DrumEditor::playRequested, &editor, [&](bool an) {
            ++verlangt;
            spielen = an;
        });
        play->click();
        CHECK(verlangt == 1);
        CHECK(spielen);
        editor.setPlaying(true, 5.5);
        CHECK(play->text() == QStringLiteral("Stop"));
        play->click();
        CHECK_FALSE(spielen);
        editor.setPlaying(false, 0.0);
        CHECK(play->text() == QStringLiteral("Play pattern"));
        editor.setPeak(0.84);
        CHECK(spitze->text() == QStringLiteral("0.84"));
        CHECK(spitze->styleSheet().isEmpty());
        editor.setPeak(1.21);
        CHECK(spitze->text() == QStringLiteral("1.21"));
        CHECK_FALSE(spitze->styleSheet().isEmpty());  // ueber 1: rot
        editor.setPeak(-1.0);
        CHECK(spitze->text() == QStringLiteral("–"));

        // die Basis heisst jetzt anders: der Editor folgt ihr
        Loop umbenannt = editor.loop();
        REQUIRE(renameBase(umbenannt, QStringLiteral("Grund"), QStringLiteral("Beat")));
        editor.setLoop(umbenannt);
        CHECK(editor.pattern() == QStringLiteral("Beat"));
        CHECK(basis->text() == QStringLiteral("Beat"));
        // die Basis gibt es nicht mehr: der Editor hat keine mehr
        Loop ohne = editor.loop();
        ohne.channels.clear();
        ohne.pattern.clear();
        editor.setLoop(ohne);
        CHECK(editor.pattern().isEmpty());
    }

    TEST_CASE("Loop Panel: Edit base oeffnet den Editor, seine Aenderungen laufen ueber Undo")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = dienste.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);

        LoopPanel panel(dienste);  // nicht gezeigt: kein Fenster
        panel.fresh();
        panel.setLoop(probe());
        BarRuler* achse = panel.barRuler();
        CHECK(panel.editor() == nullptr);
        CHECK_FALSE(panel.openEditor(QStringLiteral("gibt es nicht"), false));

        // die Achse verlangt den Editor der Basis des angeklickten Clips
        QString verlangt;
        QObject::connect(achse, &BarRuler::editorRequested, achse, [&](const QString& muster) { verlangt = muster; });
        achse->blockSignals(false);
        CHECK_FALSE(achse->editBase());  // nichts angeklickt

        REQUIRE(panel.openEditor(QStringLiteral("Grund"), false));
        DrumEditor* editor = panel.editor();
        REQUIRE(editor != nullptr);
        CHECK(editor->pattern() == QStringLiteral("Grund"));
        CHECK(editor->loop() == panel.loop());

        // eine Aenderung im Editor: das Panel fuehrt sie aus, die Achse zeigt sie, Undo nimmt sie zurueck
        const Loop vorher = panel.loop();
        editor->setBars(6);
        CHECK(panel.loop().findPattern(QStringLiteral("Grund"))->bars == 6);
        CHECK(achse->loop() == panel.loop());
        CHECK(editor->loop() == panel.loop());
        CHECK(bus->undoDescription() == "Change pattern length");
        REQUIRE(bus->undo());
        CHECK(panel.loop() == vorher);
        CHECK(editor->loop() == vorher);
        CHECK(editor->grid()->pattern().rows[0].size() == 64);
        REQUIRE(bus->redo());
        CHECK(editor->grid()->pattern().rows[0].size() == 96);
        REQUIRE(bus->undo());

        // umbenennen im Arrangement: der Editor folgt
        achse->select(0, 0);
        REQUIRE(achse->renameBase(QStringLiteral("Beat")));
        CHECK(editor->pattern() == QStringLiteral("Beat"));

        // der Clip bekommt eine eigene Basis — die anderen zwei bleiben bei „Beat"
        achse->select(0, 1);
        const int basen = static_cast<int>(panel.loop().pattern.size());
        REQUIRE(panel.barRuler()->selection() != nullptr);
        Loop geloest = panel.loop();
        const QString neu = newBaseFrom(geloest, 0, 1);
        CHECK(neu == QStringLiteral("Beat 2"));
        panel.edit(geloest, QStringLiteral("Make new base"));
        CHECK(static_cast<int>(panel.loop().pattern.size()) == basen + 1);
        CHECK(baseUsers(panel.loop(), QStringLiteral("Beat")) == 2);
        REQUIRE(panel.openEditor(neu, false));
        CHECK(editor->pattern() == QStringLiteral("Beat 2"));  // dasselbe Fenster, die andere Basis
        editor->addTrack();
        CHECK(panel.loop().findPattern(QStringLiteral("Beat 2"))->lanes.size() == 3);
        CHECK(panel.loop().findPattern(QStringLiteral("Beat"))->lanes.size() == 2);  // das Original bleibt

        // ein anderer Loop: die Basis des Editors gibt es nicht mehr
        panel.fresh();
        CHECK(editor->pattern().isEmpty());
        (void)verlangt;
    }

    // Stufe 11c, Schritt 2 (Entscheid K1 a, Skizze gebilligt S115): die Auswahl „Sound" einer
    // Spur nennt Kit, My samples und darunter Instrument..., Sample file..., Record sample...;
    // an einer Instrument-Spur der Knopf „…" mit Note, Length, Play, Browse..., Edit instrument...
    TEST_CASE("Drum-Editor: der Klang einer Spur — Kit, eigene Samples, Instrument mit Note und Length, Datei, Aufnahme")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnSampleFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("samples")));
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        forgetSampleData();
        struct Zurueck
        {
            ~Zurueck()
            {
                setOwnSampleFolderForTests(QString());
                setOwnInstrumentFolderForTests(QString());
                forgetSampleData();
            }
        } zurueck;
        const auto datei = [&tmp](const QString& rel, const QByteArray& inhalt) {
            const QString pfad = QDir(tmp.path()).filePath(rel);
            REQUIRE(QDir().mkpath(QFileInfo(pfad).absolutePath()));
            QFile f(pfad);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(inhalt);
            return pfad;
        };
        (void)datei(QStringLiteral("samples/knock.wav"), QByteArray("eins"));

        DrumEditor editor;  // nicht gezeigt: kein Fenster
        editor.setKitSounds({QStringLiteral("kit:clap"), QStringLiteral("kit:kick"), QStringLiteral("kit:snare")});
        int aenderungen = 0;
        QString zuletzt;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
            ++aenderungen;
            zuletzt = was;
            editor.setLoop(neu);
        });
        int neuGeladen = 0;
        QObject::connect(&editor, &DrumEditor::soundsChanged, &editor, [&] { ++neuGeladen; });
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        const auto spur = [&editor](int nr) -> const Track& {
            return editor.loop().findPattern(editor.pattern())->lanes[static_cast<std::size_t>(nr)];
        };
        auto* klang0 = editor.findChild<QComboBox*>(QStringLiteral("drumTrackSound0"));
        auto* klang1 = editor.findChild<QComboBox*>(QStringLiteral("drumTrackSound1"));
        auto* mehr0 = editor.findChild<QToolButton*>(QStringLiteral("drumTrackMore0"));
        auto* mehr1 = editor.findChild<QToolButton*>(QStringLiteral("drumTrackMore1"));
        REQUIRE(klang0 != nullptr);
        REQUIRE(klang1 != nullptr);
        REQUIRE(mehr0 != nullptr);
        REQUIRE(mehr1 != nullptr);

        // --- die Auswahl: Kit, die mitgelieferten Samples (S123), My samples, darunter die drei Wege
        const QStringList wege{QStringLiteral("Instrument..."), QStringLiteral("Sample file..."),
                               QStringLiteral("Record sample...")};
        const QStringList bibliothek = lumi::loop::librarySounds();
        REQUIRE_FALSE(bibliothek.isEmpty());
        CHECK(editor.soundLines(0) == QStringList{QStringLiteral("[Kit]"), QStringLiteral("kit:clap"), QStringLiteral("kit:kick"),
                                                    QStringLiteral("kit:snare"), QStringLiteral("[Samples]")} +
                                           bibliothek + QStringList{QStringLiteral("[My samples]"), QStringLiteral("user:knock")} +
                                           wege);
        CHECK(klang0->currentText() == QStringLiteral("kick"));
        CHECK(mehr0->isHidden());  // „…" gibt es nur an einer Instrument-Spur
        CHECK(mehr1->isHidden());
        CHECK(editor.soundLines(7).isEmpty());
        // eine Ueberschrift laesst sich nicht waehlen
        CHECK_FALSE(klang0->model()->index(0, 0).flags().testFlag(Qt::ItemIsEnabled));
        CHECK(klang0->model()->index(1, 0).flags().testFlag(Qt::ItemIsEnabled));

        // --- ein eigenes Sample als Klang
        editor.setSound(0, QStringLiteral("user:knock"));
        CHECK(zuletzt == QStringLiteral("Change sound"));
        CHECK(spur(0).sound == QStringLiteral("user:knock"));
        CHECK(spur(0).isPlaying() == QStringLiteral("user:knock"));
        CHECK(klang0->currentText() == QStringLiteral("knock"));
        const int vorher = aenderungen;
        editor.setSound(0, QStringLiteral("user:knock"));  // dasselbe noch einmal: kein Schritt fuer Undo
        CHECK(aenderungen == vorher);
        // ein eigenes, das es nicht mehr gibt, bleibt stehen und sagt es
        editor.setSound(0, QStringLiteral("user:weg"));
        CHECK(klang0->currentText() == QStringLiteral("weg (not found)"));
        CHECK(editor.soundLines(0).contains(QStringLiteral("user:weg")));
        // eine Datei an freiem Ort steht unter „File"
        editor.setSound(0, QStringLiteral("C:/samples/hand.wav"));
        CHECK(klang0->currentText() == QStringLiteral("hand.wav"));
        CHECK(editor.soundLines(0).contains(QStringLiteral("[File]")));
        CHECK_FALSE(editor.soundLines(1).contains(QStringLiteral("[File]")));

        // --- Sample file...: kopiert zu den eigenen (S2 a) oder am Ort gelassen
        const QString fremd = datei(QStringLiteral("fremd/Hand Clap.wav"), QByteArray("zwei"));
        REQUIRE(editor.takeSampleFile(0, fremd, true));
        CHECK(spur(0).sound == QStringLiteral("user:hand_clap"));
        CHECK(QFileInfo::exists(QDir(ownSampleFolder()).filePath(QStringLiteral("hand_clap.wav"))));
        CHECK(editor.soundLines(0).contains(QStringLiteral("user:hand_clap")));  // steht gleich unter My samples
        REQUIRE(editor.takeSampleFile(0, fremd, false));
        CHECK(spur(0).sound == fremd);
        CHECK_FALSE(editor.takeSampleFile(0, QDir(tmp.path()).filePath(QStringLiteral("gibt/es/nicht.wav")), true));
        CHECK(spur(0).sound == fremd);

        // --- ein Instrument: die Note nach seiner Art, Length 250 ms; der Klang bleibt daneben stehen
        editor.setTrackInstrument(1, QStringLiteral("slap_bass"));
        CHECK(zuletzt == QStringLiteral("Change sound"));
        CHECK(spur(1).instrument == QStringLiteral("slap_bass"));
        CHECK(spur(1).sound == QStringLiteral("kit:snare"));
        CHECK(spur(1).height == 36);  // ein Bass: C2
        CHECK(spur(1).durationMs == kTrackDurationMs);
        CHECK(spur(1).isPlaying() == toneSound(QStringLiteral("slap_bass"), 36, 250));
        CHECK(klang1->currentText() == QStringLiteral("Slap Bass"));
        CHECK(editor.soundLines(1).first() == QStringLiteral("instrument:slap_bass"));
        CHECK_FALSE(mehr1->isHidden());
        CHECK(mehr0->isHidden());
        CHECK(inOrdnung(editor.loop()));

        // --- „…": Note, Length, Play
        CHECK(editor.detail() == nullptr);
        CHECK_FALSE(editor.openDetail(0, false));  // die Spur spielt kein Instrument
        REQUIRE(editor.openDetail(1, false));
        REQUIRE(editor.detail() != nullptr);
        CHECK(editor.detailTrack() == 1);
        auto* note = editor.detail()->findChild<QComboBox*>(QStringLiteral("drumTrackNote"));
        auto* dauer = editor.detail()->findChild<QSpinBox*>(QStringLiteral("drumTrackLength"));
        auto* play = editor.detail()->findChild<QPushButton*>(QStringLiteral("drumTrackPlay"));
        auto* titel = editor.detail()->findChild<QLabel*>(QStringLiteral("drumTrackDetailTitle"));
        REQUIRE(note != nullptr);
        REQUIRE(dauer != nullptr);
        REQUIRE(play != nullptr);
        REQUIRE(titel != nullptr);
        CHECK(editor.detail()->findChild<QPushButton*>(QStringLiteral("drumTrackBrowse")) != nullptr);
        CHECK(editor.detail()->findChild<QPushButton*>(QStringLiteral("drumTrackEditInstrument")) != nullptr);
        CHECK(titel->text() == QStringLiteral("Snare plays Slap Bass"));
        CHECK(note->currentText() == QStringLiteral("C2"));
        CHECK(note->count() == kPitchMax - kPitchMin + 1);
        CHECK(dauer->value() == 250);
        dauer->setValue(120);
        CHECK(zuletzt == QStringLiteral("Change length"));
        CHECK(spur(1).durationMs == 120);
        editor.setNote(1, 40);
        CHECK(zuletzt == QStringLiteral("Change note"));
        CHECK(spur(1).height == 40);
        CHECK(note->currentData().toInt() == 40);  // das Feld folgt
        editor.setDuration(1, 0);
        CHECK(spur(1).durationMs == kTrackDurationMinMs);
        editor.setDuration(1, 99999);
        CHECK(spur(1).durationMs == kTrackDurationMaxMs);
        editor.setNote(1, 200);
        CHECK(spur(1).height == kPitchMax);
        editor.setNote(1, 40);
        editor.setDuration(1, 120);
        {
            const int davor = aenderungen;
            editor.setNote(0, 50);  // keine Instrument-Spur: nichts
            editor.setDuration(0, 50);
            CHECK(aenderungen == davor);
        }
        QStringList gespielt;
        QObject::connect(&editor, &DrumEditor::trackToneRequested, &editor,
                         [&](const QString& basis, int nr) { gespielt << QStringLiteral("%1 %2").arg(basis).arg(nr); });
        play->click();
        CHECK(gespielt == QStringList{QStringLiteral("Grund 1")});
        CHECK_FALSE(editor.playTrack(0));
        CHECK(gespielt.size() == 1);
        // `LUMIVIZ_DRUM_KLANG_BILD=<datei.png>` legt ein Bild des Editors und eines des Felds ab
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_DRUM_KLANG_BILD"); !bild.isEmpty())
        {
            CHECK(editor.grab().save(bild));
            editor.detail()->adjustSize();
            CHECK(editor.detail()->grab().save(bild + QStringLiteral(".feld.png")));
        }

        // --- Browse... / Instrument...: das Fenster Instruments waehlt fuer die Spur
        CHECK(editor.palette() == nullptr);
        CHECK_FALSE(editor.openPalette(9, false));
        REQUIRE(editor.openPalette(1, false));
        InstrumentPalette* palette = editor.palette();
        REQUIRE(palette != nullptr);
        auto* ziel = palette->findChild<QLabel*>(QStringLiteral("instrumentPaletteTarget"));
        REQUIRE(ziel != nullptr);
        CHECK(ziel->text() == QStringLiteral("For track: Snare (Grund)"));
        CHECK(palette->selected() == QStringLiteral("slap_bass"));  // das Instrument der Spur ist gewaehlt
        REQUIRE(palette->select(QStringLiteral("piano")));
        REQUIRE(palette->useSelected());
        CHECK(spur(1).instrument == QStringLiteral("piano"));
        CHECK(spur(1).height == 40);    // ein anderes Instrument: Note und Length bleiben
        CHECK(spur(1).durationMs == 120);
        CHECK(titel->text() == QStringLiteral("Snare plays Piano"));
        // ein Klick im Fenster spielt das Instrument an — der Editor reicht es weiter
        QStringList toene;
        QObject::connect(&editor, &DrumEditor::instrumentToneRequested, &editor,
                         [&](const QString& nennung, int hoehe) { toene << QStringLiteral("%1 %2").arg(nennung).arg(hoehe); });
        REQUIRE(palette->audition());
        CHECK(toene == QStringList{QStringLiteral("piano 60")});
        // fuer eine Spur ohne Instrument: Use macht sie zur Instrument-Spur
        REQUIRE(editor.openPalette(0, false));
        CHECK(ziel->text() == QStringLiteral("For track: Kick (Grund)"));
        REQUIRE(palette->select(QStringLiteral("strings")));
        REQUIRE(palette->useSelected());
        CHECK(spur(0).instrument == QStringLiteral("strings"));
        CHECK(spur(0).height == 60);
        CHECK(spur(0).sound == fremd);
        CHECK_FALSE(mehr0->isHidden());
        // die Spur heisst anders: die Zeile im Fenster folgt
        editor.renameTrack(0, QStringLiteral("Pad"));
        CHECK(ziel->text() == QStringLiteral("For track: Pad (Grund)"));

        // --- Edit instrument...: der Creator; was er speichert, nennt die Spur danach
        CHECK(editor.creator() == nullptr);
        REQUIRE(editor.openCreator(1, false));
        InstrumentCreator* creator = editor.creator();
        REQUIRE(creator != nullptr);
        CHECK(creator->instrument().title == QStringLiteral("Piano"));
        REQUIRE(creator->saveAsOwn(QStringLiteral("Mein Schlag")));
        CHECK(spur(1).instrument == QStringLiteral("user:mein_schlag"));
        CHECK(zuletzt == QStringLiteral("Change sound"));
        CHECK(neuGeladen == 1);
        CHECK(klang1->currentText() == QStringLiteral("Mein Schlag (My files)"));
        CHECK(spur(1).height == 40);
        // eine Spur, die inzwischen wieder einen Klang spielt, bleibt dabei
        editor.setSound(1, QStringLiteral("kit:snare"));
        REQUIRE(creator->save());
        CHECK(spur(1).instrument.isEmpty());
        CHECK(neuGeladen == 2);
        editor.setTrackInstrument(1, QStringLiteral("user:mein_schlag"));

        // --- ein Klang aus der Auswahl: die Spur spielt kein Instrument mehr, das Feld schliesst
        REQUIRE(editor.openDetail(1, false));
        editor.setSound(1, QStringLiteral("kit:kick"));
        CHECK(spur(1).instrument.isEmpty());
        CHECK(spur(1).sound == QStringLiteral("kit:kick"));
        CHECK(spur(1).height == Track().height);
        CHECK(spur(1).durationMs == kTrackDurationMs);
        CHECK(spur(1).isPlaying() == QStringLiteral("kit:kick"));
        CHECK(mehr1->isHidden());
        CHECK(editor.detailTrack() == -1);
        CHECK_FALSE(editor.openCreator(1, false));  // kein Instrument: nichts zu bearbeiten

        // --- Record sample...: Save and use setzt die Aufnahme als Klang der Spur
        CHECK(editor.recordingWindow() == nullptr);
        CHECK_FALSE(editor.openRecording(9, false));
        papp::AufnahmeEngine aufnahmeEngine;
        aufnahmeEngine.eingaenge = {papp::eingang(0, QStringLiteral("Default"), true)};
        editor.setEngineProvider([&aufnahmeEngine]() -> IAudioEngine* { return &aufnahmeEngine; });
        REQUIRE(editor.openRecording(0, false));
        RecordingWindow* aufnahme = editor.recordingWindow();
        REQUIRE(aufnahme != nullptr);
        CHECK(aufnahme->findChild<QPushButton*>(QStringLiteral("recordStart"))->isEnabled());
        aufnahme->setRecording(std::vector<float>(2 * 24000, 0.25f), 48000);
        const int geladenVorher = neuGeladen;
        CHECK(aufnahme->saveAs(QStringLiteral("Tisch")) == QStringLiteral("user:tisch"));
        CHECK(spur(0).sound == QStringLiteral("user:tisch"));
        CHECK(spur(0).instrument.isEmpty());  // die Spur spielte „strings": jetzt die Aufnahme
        CHECK(mehr0->isHidden());
        CHECK(klang0->currentText() == QStringLiteral("tisch"));
        CHECK(neuGeladen == geladenVorher + 1);
        // dasselbe Sample ersetzt (seit Stufe 17 nur ueber Save an einem geoeffneten):
        // am Loop aendert sich nichts, aber wer spielt, laedt neu
        REQUIRE(editor.openRecording(0, false));
        aufnahme->setRecording(std::vector<float>(2 * 12000, 0.5f), 48000);
        CHECK(aufnahme->saveAs(QStringLiteral("tisch")).isEmpty());  // vergeben: Save as... nimmt den Namen nicht
        aufnahme->edit(QStringLiteral("user:tisch"), std::vector<float>(2 * 12000, 0.5f), 48000);
        const int schritte = aenderungen;
        CHECK(aufnahme->save() == QStringLiteral("user:tisch"));
        CHECK(aenderungen == schritte);
        CHECK(neuGeladen == geladenVorher + 2);
        editor.setEngineProvider({});
        aufnahme->setEngine(nullptr);  // die Engine aus Pappe geht vor dem Fenster

        // --- Edit sound... (Schritt 3, K1 a): aus dem Klang wird ein Instrument mit einer Sample-Schicht;
        //     am Loop aendert sich nichts, bis der Creator speichert
        {
            // wer die Audio-Engine hat, dekodiert — hier gibt der Test die Daten heraus: 100 ms
            QObject::connect(&editor, &DrumEditor::sampleRequested, &editor, [](const QString& nennung) {
                rememberSampleData(nennung, 48000, std::vector<float>(2 * 4800, 0.1f));
            });
            const Instrument aus = DrumEditor::instrumentFromSound(QStringLiteral("user:knock"));
            CHECK(aus.name.isEmpty());  // noch keine Datei
            CHECK(aus.title == QStringLiteral("Knock"));
            CHECK(aus.art == QStringLiteral("drums"));  // K3 a
            REQUIRE(aus.layers.size() == 1);
            CHECK(aus.layers[0].oscillation == Oscillation::Sample);
            CHECK(aus.layers[0].sample == QStringLiteral("user:knock"));
            CHECK(aus.layers[0].rootNote == 60);
            CHECK(aus.layers[0].attackMs == 0.0);
            CHECK(aus.layers[0].hold == 1.0);
            CHECK(DrumEditor::instrumentFromSound(QStringLiteral("kit:hat_closed")).title == QStringLiteral("Hat closed"));
            CHECK(DrumEditor::instrumentFromSound(QStringLiteral("C:/x/Big Tom.wav")).title == QStringLiteral("Big Tom"));

            editor.setSound(1, QStringLiteral("user:knock"));
            const int davor = aenderungen;
            REQUIRE(editor.editSound(1, false));
            CHECK(aenderungen == davor);  // nichts aendert sich vor Save
            CHECK(spur(1).instrument.isEmpty());
            CHECK(creator->instrument().title == QStringLiteral("Knock"));
            CHECK(creator->file().isEmpty());
            CHECK(creator->suggestedTitle() == QStringLiteral("Knock"));  // ein neues: sein Titel, keine Zahl dahinter
            creator->changeLayer([](Layer& s) { s.rootNote = 48; });
            REQUIRE(creator->saveAsOwn(QStringLiteral("Mein Knock")));
            CHECK(zuletzt == QStringLiteral("Edit sound"));
            CHECK(spur(1).instrument == QStringLiteral("user:mein_knock"));
            CHECK(spur(1).sound == QStringLiteral("user:knock"));  // bleibt daneben stehen
            CHECK(spur(1).height == 48);     // K2 a: der Root note der Schicht
            CHECK(spur(1).durationMs == 100);  // und die Laenge der Aufnahme
            CHECK(spur(1).isPlaying() == toneSound(QStringLiteral("user:mein_knock"), 48, 100));
            CHECK(klang1->currentText() == QStringLiteral("Mein Knock (My files)"));
            CHECK_FALSE(mehr1->isHidden());
            // noch einmal gespeichert: Note und Length bleiben, wie sie jetzt stehen
            editor.setNote(1, 50);
            REQUIRE(creator->save());
            CHECK(spur(1).height == 50);
            // an einer Instrument-Spur ist Edit sound... dasselbe wie Edit instrument...
            REQUIRE(editor.editSound(1, false));
            CHECK(creator->instrument().name == QStringLiteral("user:mein_knock"));
            // die Spur spielt beim Save etwas anderes als beim Edit sound...: sie bleibt dabei
            editor.setSound(1, QStringLiteral("kit:kick"));
            REQUIRE(editor.editSound(1, false));
            CHECK(creator->instrument().title == QStringLiteral("Kick"));
            editor.setSound(1, QStringLiteral("kit:snare"));
            REQUIRE(creator->saveAsOwn(QStringLiteral("Kick eigen")));
            CHECK(spur(1).instrument.isEmpty());
            CHECK(spur(1).sound == QStringLiteral("kit:snare"));
            // eine Spur ohne Klang: nichts zu bearbeiten
            editor.setSound(1, QString());
            CHECK_FALSE(editor.editSound(1, false));
            CHECK_FALSE(editor.editSound(9, false));
            editor.setSound(1, QStringLiteral("kit:kick"));
        }

        // --- eine Spur weniger: die Nummern verrutschen — das Fenster Instruments waehlt fuer keine mehr
        REQUIRE(editor.openPalette(1, false));
        CHECK(ziel->text() == QStringLiteral("For track: Snare (Grund)"));
        editor.deleteTrack(0);
        CHECK(palette->target().isEmpty());
        REQUIRE(palette->select(QStringLiteral("piano")));
        CHECK_FALSE(palette->useSelected());
        CHECK(spur(0).instrument.isEmpty());
        CHECK(inOrdnung(editor.loop()));
    }

    TEST_CASE("Loop Panel: der Klang einer Drum-Spur laeuft ueber Undo")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = dienste.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);

        LoopPanel panel(dienste);  // nicht gezeigt: kein Fenster
        panel.fresh();
        panel.setLoop(probe());
        REQUIRE(panel.openEditor(QStringLiteral("Grund"), false));
        DrumEditor* editor = panel.editor();
        REQUIRE(editor != nullptr);
        const Loop vorher = panel.loop();

        editor->setTrackInstrument(1, QStringLiteral("slap_bass"));
        CHECK(panel.loop().findPattern(QStringLiteral("Grund"))->lanes[1].instrument == QStringLiteral("slap_bass"));
        CHECK(bus->undoDescription() == "Change sound");
        editor->setNote(1, 43);
        CHECK(bus->undoDescription() == "Change note");
        REQUIRE(bus->undo());
        CHECK(panel.loop().findPattern(QStringLiteral("Grund"))->lanes[1].height == 36);
        REQUIRE(bus->undo());
        CHECK(panel.loop() == vorher);
        CHECK(editor->loop() == vorher);
        CHECK(editor->soundLines(1).first() == QStringLiteral("[Kit]"));  // die Auswahl zeigt wieder den Klang
        REQUIRE(bus->redo());
        CHECK(editor->soundLines(1).first() == QStringLiteral("instrument:slap_bass"));

        // Ctrl+Z im Fenster Instruments, geoeffnet aus dem Drum-Editor: derselbe Undo
        REQUIRE(editor->openPalette(1, false));
        editor->palette()->undo();
        CHECK(panel.loop() == vorher);
        editor->palette()->redo();
        CHECK(panel.loop().findPattern(QStringLiteral("Grund"))->lanes[1].instrument == QStringLiteral("slap_bass"));

        // ohne Audio-Engine wird nichts angespielt
        CHECK_FALSE(panel.playTrack(QStringLiteral("Grund"), 1));
    }

    // Stufe 21b (S123; Entscheide K1 a bis K5 a): der Knopf Kit, das Etikett Role, Add track mit den Rollen des
    // Kits, Save as kit.... Eigene Kits in einem Wegwerf-Ordner; die mitgelieferten aus dem Repo.
    TEST_CASE("Drum-Editor 21b: Kit wechseln, Rollen, Add track aus dem Kit, Save as kit")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnKitFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("kits")));
        DrumEditor::setKitOptions(KitOptions{});  // dieser Fall prueft K2 a: beide Haken aus (K10 a)

        DrumEditor editor;
        int aenderungen = 0;
        QString zuletzt;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
            ++aenderungen;
            zuletzt = was;
            editor.setLoop(neu);
        });
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        const auto grund = [&editor] { return *editor.loop().findPattern(QStringLiteral("Grund")); };
        auto* knopf = editor.findChild<QPushButton*>(QStringLiteral("drumKit"));
        auto* zeile = editor.findChild<QLabel*>(QStringLiteral("drumKitMessage"));
        REQUIRE(knopf != nullptr);
        REQUIRE(zeile != nullptr);

        // --- vor dem ersten Kit: kein Name, die Rollen geraten in Klammern
        CHECK(editor.kitText() == QStringLiteral("Kit"));
        CHECK(knopf->text() == QStringLiteral("Kit"));  // den Pfeil des Menues zeichnet der Knopf selbst
        CHECK(editor.roleLabel(0) == QStringLiteral("(kick)"));
        CHECK(editor.roleLabel(1) == QStringLiteral("(snare)"));
        CHECK(editor.missingRoles().isEmpty());
        const QStringList menue = editor.kitLines();
        CHECK(menue.first() == QStringLiteral("[Built-in kits]"));
        CHECK(menue.contains(QStringLiteral("808")));
        CHECK_FALSE(menue.contains(QStringLiteral("[My kits]")));  // noch keine eigenen
        CHECK(menue.mid(menue.size() - 2) == QStringList{QStringLiteral("Save as kit..."), QStringLiteral("Edit kits...")});
        CHECK(menue.contains(QStringLiteral("[ ] Add all roles of the kit")));
        Q_EMIT knopf->menu()->aboutToShow();
        const QList<QAction*> eintraege = knopf->menu()->actions();
        const auto bearbeiten = std::find_if(eintraege.begin(), eintraege.end(),
                                             [](QAction* a) { return a->text() == QStringLiteral("Edit kits..."); });
        REQUIRE(bearbeiten != eintraege.end());
        CHECK((*bearbeiten)->isEnabled());  // das Fenster Kits (21c, test_LoopKitFenster.cpp)

        // --- 808 anwenden: Klang je Rolle, die Schritte bleiben, Undo-Schritt „Kit: 808"
        const Pattern vorher = grund();
        CHECK_FALSE(editor.applyKit(QStringLiteral("gibt_es_nicht")));
        REQUIRE(editor.applyKit(QStringLiteral("808")));
        CHECK(aenderungen == 1);
        CHECK(zuletzt == QStringLiteral("Kit: 808"));
        CHECK(grund().rows == vorher.rows);
        CHECK(grund().kit == QStringLiteral("808"));
        CHECK(grund().lanes[0].instrument == QStringLiteral("drum_kick_808"));
        CHECK(grund().lanes[1].sound == QStringLiteral("lib:snare_808"));
        CHECK(grund().lanes[0].role == QStringLiteral("kick"));
        CHECK(editor.roleLabel(0) == QStringLiteral("kick"));
        CHECK(editor.kitText() == QStringLiteral("Kit: 808"));
        CHECK(knopf->text() == QStringLiteral("Kit: 808"));
        CHECK(editor.kitLines().contains(QStringLiteral("*808")));
        CHECK(editor.kitMessage().startsWith(QStringLiteral("808: 2 of 2 tracks took a sound from the kit")));
        CHECK(zeile->text() == editor.kitMessage());
        CHECK(editor.missingRoles() == QStringList{QStringLiteral("clap"), QStringLiteral("hat"), QStringLiteral("open hat"),
                                                     QStringLiteral("tom 1"), QStringLiteral("tom 2"), QStringLiteral("crash")});

        // --- von Hand geaendert: „(changed)"; eine Rolle, die das Kit nicht hat: durchgestrichen
        editor.setLoudness(0, 0.3);
        CHECK(editor.kitText() == QStringLiteral("Kit: 808 (changed)"));
        editor.setRole(1, QStringLiteral("Rim"));
        CHECK(grund().lanes[1].role == QStringLiteral("rim"));
        CHECK(zuletzt == QStringLiteral("Change role"));
        CHECK(editor.roleMissingInKit(1));
        CHECK_FALSE(editor.roleMissingInKit(0));
        const int vorUngueltig = aenderungen;
        editor.setRole(1, QStringLiteral("cowbell"));  // keine Rolle: nichts
        CHECK(aenderungen == vorUngueltig);
        editor.setRole(1, QStringLiteral("snare"));
        CHECK_FALSE(editor.roleMissingInKit(1));

        // --- Add track: eine Rolle des Kits als neue Spur mit leeren Schritten
        CHECK(editor.trackFromKit(QStringLiteral("cowbell")) == -1);
        const int clap = editor.trackFromKit(QStringLiteral("clap"));
        REQUIRE(clap == 2);
        CHECK(grund().lanes[2].name == QStringLiteral("Clap"));
        CHECK(grund().lanes[2].role == QStringLiteral("clap"));
        CHECK(grund().lanes[2].instrument == QStringLiteral("drum_clap"));
        const std::vector<double> leer = grund().rows[2];
        CHECK(std::all_of(leer.begin(), leer.end(), [](double w) { return w == 0.0; }));
        CHECK_FALSE(editor.missingRoles().contains(QStringLiteral("clap")));

        // --- ein anderes Kit: was eine Rolle hat, wechselt; die Spur ohne Gegenstueck bleibt
        REQUIRE(editor.applyKit(QStringLiteral("hand_drums")));
        CHECK(grund().lanes[0].sound == QStringLiteral("lib:djembe_low"));
        CHECK(grund().lanes[0].instrument.isEmpty());
        CHECK(grund().lanes[2].instrument == QStringLiteral("drum_clap"));  // Hand drums hat keinen Clap
        CHECK(editor.roleMissingInKit(2));
        CHECK(editor.kitMessage().contains(QStringLiteral("not in the kit, kept: clap")));
        CHECK(editor.kitText() == QStringLiteral("Kit: Hand drums"));

        // --- Save as kit...: ein eigenes Kit, danach nennt das Muster es
        CHECK(editor.saveAsKit(QStringLiteral("  ")).isEmpty());
        CHECK(editor.saveAsKit(QStringLiteral("Mein Beat")) == QStringLiteral("user:mein_beat"));
        CHECK(zuletzt == QStringLiteral("Save as kit"));
        CHECK(grund().kit == QStringLiteral("user:mein_beat"));
        CHECK(editor.kitText() == QStringLiteral("Kit: Mein Beat"));
        REQUIRE(ownKits().size() == 1);
        CHECK(ownKits()[0].sounds.size() == 3);
        CHECK(editor.kitLines().contains(QStringLiteral("[My kits]")));
        CHECK(editor.kitLines().contains(QStringLiteral("*user:mein_beat")));
        CHECK(editor.saveAsKit(QStringLiteral("Mein Beat")).isEmpty());  // vergeben
        CHECK(editor.saveAsKit(QStringLiteral("Mein Beat"), true) == QStringLiteral("user:mein_beat"));

        // `LUMIVIZ_DRUM_KIT_BILD=<datei.png>` legt ein Bild des Editors mit Kit und Rollen ab
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_DRUM_KIT_BILD"); !bild.isEmpty())
        {
            REQUIRE(editor.applyKit(QStringLiteral("808")));
            editor.resize(editor.sizeHint().expandedTo(QSize(944, 330)));
            CHECK(editor.grab().save(bild));
        }
        setOwnKitFolderForTests(QString());
    }

    // Entscheide K10 a und K11 a (S124): die beiden Haken im Menue, das * im Etikett Role, die Zeile darunter
    TEST_CASE("Drum-Editor K10/K11: Kit legt Spuren an, leere fremde fallen weg, * fuer fremde mit Schritten")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;  // leer: beide Haken an (die Vorgabe)

        DrumEditor editor;
        int aenderungen = 0;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& neu, const QString&) {
            ++aenderungen;
            editor.setLoop(neu);
        });
        CHECK(DrumEditor::kitOptions().allRoles);
        CHECK(DrumEditor::kitOptions().removeEmpty);
        CHECK(editor.kitLines().contains(QStringLiteral("[x] Add all roles of the kit")));
        CHECK(editor.kitLines().contains(QStringLiteral("[x] Remove empty tracks the kit doesn't have")));

        // --- ein leeres Muster („Fill"): 808 legt alle acht Rollen an, ein Schritt fuer Undo
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Fill")));
        REQUIRE(editor.applyKit(QStringLiteral("808")));
        CHECK(aenderungen == 1);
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
            Loop neu = editor.loop();
            Pattern* g = nullptr;
            for (Pattern& m : neu.pattern)
                if (m.name == QStringLiteral("Grund")) g = &m;
            REQUIRE(g != nullptr);
            g->rows[2][6] = 1.0;  // die Rim-Spur traegt einen Schritt
            editor.setLoop(neu);
        }
        aenderungen = 0;
        REQUIRE(editor.applyKit(QStringLiteral("hand_drums")));
        CHECK(aenderungen == 1);
        const auto grund = [&editor] { return *editor.loop().findPattern(QStringLiteral("Grund")); };
        QStringList rollen;
        for (const Track& s : grund().lanes) rollen << s.role;
        CHECK_FALSE(rollen.contains(QStringLiteral("clap")));  // leer, nicht in Electro: weg
        CHECK(rollen.contains(QStringLiteral("rim")));          // traegt einen Schritt: bleibt
        CHECK(editor.kitMessage().contains(QStringLiteral("empty, not in the kit, removed: ")));
        const int rim = static_cast<int>(rollen.indexOf(QStringLiteral("rim")));
        REQUIRE(rim >= 0);
        CHECK(editor.roleLabel(rim) == QStringLiteral("rim *"));
        CHECK(editor.roleMissingInKit(rim));
        auto* etikett = editor.findChild<QToolButton*>(QStringLiteral("drumTrackRole%1").arg(rim));
        REQUIRE(etikett != nullptr);
        CHECK_FALSE(etikett->font().strikeOut());  // K11 a: keine Durchstreichung mehr
        CHECK(etikett->palette().color(QPalette::ButtonText) == SignalPath::deviationColor(etikett->palette()));
        CHECK(editor.foreignLine() == QStringLiteral("* not in the kit Hand drums — the track keeps its own sound"));
        CHECK_FALSE(editor.findChild<QLabel*>(QStringLiteral("drumNotInKit"))->isHidden());
        CHECK(rollen.contains(QStringLiteral("perc 3")));  // Hand drums hat drei Percussions: angelegt
        CHECK(editor.missingRoles().isEmpty());

        // --- ein Kit mit rim: das * verschwindet, die Zeile auch
        REQUIRE(editor.applyKit(QStringLiteral("lo_fi")));
        for (int s = 0; s < static_cast<int>(grund().lanes.size()); ++s) CHECK_FALSE(editor.roleMissingInKit(s));
        CHECK(editor.foreignLine().isEmpty());

        // --- die Haken aus: wieder K2 a
        DrumEditor::setKitOptions(KitOptions{});
        CHECK(editor.kitLines().contains(QStringLiteral("[ ] Add all roles of the kit")));
        const std::size_t vorher = grund().lanes.size();
        REQUIRE(editor.applyKit(QStringLiteral("electro")));
        CHECK(grund().lanes.size() == vorher);

        // `LUMIVIZ_DRUM_K11_BILD=<datei.png>` legt ein Bild mit dem * und der Zeile ab
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_DRUM_K11_BILD"); !bild.isEmpty())
        {
            DrumEditor::setKitOptions(KitOptions{true, true});
            REQUIRE(editor.applyKit(QStringLiteral("hand_drums")));
            editor.resize(editor.sizeHint().expandedTo(QSize(944, 420)));
            CHECK(editor.grab().save(bild));
        }
    }
}
