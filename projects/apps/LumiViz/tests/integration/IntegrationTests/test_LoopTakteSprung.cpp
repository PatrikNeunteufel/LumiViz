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

struct EigeneEinstellungen
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    EigeneEinstellungen()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopTakteSprung"));
        QSettings().clear();
    }
    ~EigeneEinstellungen()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

void maus(QWidget& ziel, QEvent::Type art, QPoint ort, Qt::MouseButtons tasten, Qt::KeyboardModifiers dazu)
{
    QMouseEvent ereignis(art, QPointF(ort), QPointF(ziel.mapToGlobal(ort)), art == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                         tasten, dazu);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

void klick(QWidget& ziel, QPoint ort, Qt::KeyboardModifiers dazu = Qt::NoModifier)
{
    maus(ziel, QEvent::MouseButtonPress, ort, Qt::LeftButton, dazu);
    maus(ziel, QEvent::MouseButtonRelease, ort, Qt::NoButton, dazu);
}

/// Ein Drum-Muster „D" mit einer Spur und `takte` Takten (16 Schritte je Takt); Schritt `s` mit Wert `w`.
Loop drumLoop(int takte, std::vector<std::pair<int, double>> schritte)
{
    Loop loop;
    Pattern d;
    d.name = QStringLiteral("D");
    d.bars = takte;
    d.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    d.rows = {std::vector<double>(static_cast<std::size_t>(takte * 16), 0.0)};
    for (const auto& [s, w] : schritte) d.rows[0][static_cast<std::size_t>(s)] = w;
    loop.pattern = {d};
    loop.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("D"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_SUITE("LoopTakteSprung")
{
    TEST_CASE("Loop Takte: ein Muster ab 1 Takt, neue mit 4; Repeat when lengthening (B1 a, B2 a)")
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
        for (int takt = 0; takt < 4; ++takt)
        {
            CAPTURE(takt);
            CHECK(d->rows[0][static_cast<std::size_t>(takt * 16)] == 1.0);
            CHECK(d->rows[0][static_cast<std::size_t>(takt * 16 + 6)] == 0.5);
            CHECK(d->rows[0][static_cast<std::size_t>(takt * 16 + 1)] == 0.0);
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
        Loop noten;
        Pattern mel;
        mel.name = QStringLiteral("M");
        mel.art = PatternKind::Instrument;
        mel.instrument = QStringLiteral("piano");
        mel.bars = 1;
        mel.notes = {{0, 4, 60, 1.0}, {12, 4, 64, 0.5}};
        noten.pattern = {mel};
        noten.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("M"), 0, 1}}}};
        noten.sanitize();
        REQUIRE(setPatternBars(noten, QStringLiteral("M"), 3, true));
        const Pattern* m = noten.findPattern(QStringLiteral("M"));
        REQUIRE(m != nullptr);
        CHECK(m->notes.size() == 6u);
        CHECK(findNote(*m, {16, 60}) >= 0);
        CHECK(findNote(*m, {28, 64}) >= 0);
        CHECK(findNote(*m, {44, 64}) >= 0);
        CHECK(m->notes[static_cast<std::size_t>(findNote(*m, {44, 64}))].length == 4);  // endet genau mit dem Muster

        // --- ein neuer Clip ist 4 Takte lang
        Loop leer;
        (void)addChannel(leer);
        REQUIRE(newClip(leer, 0, 0, PatternKind::Drumkit) == 0);
        CHECK(leer.pattern[0].bars == kBarsNew);
    }

    TEST_CASE("Loop Takte: der Haken Repeat when lengthening in beiden Editoren (B2 a)")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;  // leer: der Haken ist an (die Vorgabe)
        CHECK(repeatWhenLengthening());

        DrumEditor editor;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& neu, const QString&) { editor.setLoop(neu); });
        REQUIRE(editor.showPattern(drumLoop(1, {{0, 1.0}, {8, 0.6}}), QStringLiteral("D")));
        auto* haken = editor.findChild<QCheckBox*>(QStringLiteral("drumRepeatBars"));
        REQUIRE(haken != nullptr);
        CHECK(haken->isChecked());
        editor.setBars(2);
        CHECK(editor.loop().findPattern(QStringLiteral("D"))->rows[0][24] == 0.6);
        // aus: die neuen Takte bleiben leer — und der Instrument-Editor sieht dieselbe Stellung
        haken->setChecked(false);
        CHECK_FALSE(repeatWhenLengthening());
        editor.setBars(3);
        CHECK(editor.loop().findPattern(QStringLiteral("D"))->rows[0][32] == 0.0);
        InstrumentEditor instrument;
        auto* andererHaken = instrument.findChild<QCheckBox*>(QStringLiteral("instrumentRepeatBars"));
        REQUIRE(andererHaken != nullptr);
        CHECK_FALSE(andererHaken->isChecked());
        // das Feld Bars geht bis 1 hinunter
        editor.setBars(1);
        CHECK(editor.loop().findPattern(QStringLiteral("D"))->bars == 1);
    }

    TEST_CASE("Loop Kopie: der Zeitraum des Rahmens geht mit — auch leere Raender (B3 a)")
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
        NoteCopy ohne = copyNotes(mel, {{4, 60}, {10, 62}});
        CHECK(ohne.steps == 7);  // von der ersten Note bis zum Ende der letzten
        CHECK(ohne.notes.front().step == 0);
        NoteCopy mit = copyNotes(mel, {{4, 60}, {10, 62}}, std::pair<int, int>{0, 16});
        CHECK(mit.steps == 16);
        CHECK(mit.notes.front().step == 4);

        // --- das Noten-Raster: Shift+Ziehen ueber Takt 1, darin eine Note bei Schritt 4
        NoteGrid raster;
        raster.resize(NoteGrid::kKeyboardWidth + 70 * NoteGrid::kStepWidth, 420);
        raster.setPattern(mel, 4, 4);
        raster.showPitch(61);
        Pattern zuletzt = mel;
        QObject::connect(&raster, &NoteGrid::changed, &raster, [&](const Pattern& neu, const QString&) {
            zuletzt = neu;
            raster.setPattern(neu, 4, 4);
        });
        const int y = raster.yOfPitch(60) + 3;
        maus(raster, QEvent::MouseButtonPress, QPoint(raster.xFromStep(0) + 1, y), Qt::LeftButton, Qt::ShiftModifier);
        maus(raster, QEvent::MouseMove, QPoint(raster.xFromStep(16) - 1, y + 4), Qt::LeftButton, Qt::ShiftModifier);
        maus(raster, QEvent::MouseButtonRelease, QPoint(raster.xFromStep(16) - 1, y + 4), Qt::NoButton, Qt::ShiftModifier);
        REQUIRE(raster.marked() == std::vector<NotePlace>{{4, 60}});
        REQUIRE(raster.timeSpan().has_value());
        CHECK(*raster.timeSpan() == std::pair<int, int>{0, 16});
        REQUIRE(raster.copy());
        raster.setInsertMarker(16);
        REQUIRE(raster.paste());
        CHECK(findNote(zuletzt, {20, 60}) >= 0);  // 4 hinter dem Anfang des Rahmens, nicht am Rahmen
        CHECK(raster.insertMarker() == 32);       // um die Breite des Rahmens weiter
        // Ctrl+A: das ganze Muster ist der Zeitraum
        raster.markAll();
        CHECK(*raster.timeSpan() == std::pair<int, int>{0, 64});
        // eine Note einzeln markiert: kein Zeitraum mehr — die Kopie beginnt an der Note
        raster.mark({{4, 60}});
        CHECK_FALSE(raster.timeSpan().has_value());

        // --- das Drum-Raster: ein Rahmen mit leeren Raendern (Befund Patrik S124) — der Versatz stimmt
        Loop loop = drumLoop(4, {{4, 1.0}, {9, 0.5}});
        StepGrid drum;
        drum.setPattern(*loop.findPattern(QStringLiteral("D")), 4, 4);
        std::vector<StepPlace> rahmen;
        for (int s = 0; s < 16; ++s) rahmen.push_back({0, s});  // Takt 1, Schritt 0 und 15 leer
        drum.mark(rahmen);
        REQUIRE(drum.copy());
        drum.setInsertMarker(16);
        REQUIRE(drum.paste());
        CHECK(drum.pattern().rows[0][20] == 1.0);
        CHECK(drum.pattern().rows[0][25] == 0.5);
        CHECK(drum.pattern().rows[0][16] == 0.0);
        CHECK(drum.insertMarker() == 32);
    }

    TEST_CASE("Loop Sprung: Klick ins Lineal und in die Taktzeile; zwei Marken in den Editoren (B4 b)")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        // --- Drum-Raster: Klick = Abspielstelle, Shift+Klick = Einfuegemarke
        Loop loop = drumLoop(4, {{0, 1.0}});
        StepGrid drum;
        drum.resize(drum.sizeHint());
        drum.setPattern(*loop.findPattern(QStringLiteral("D")), 4, 4);
        std::vector<int> gewaehlt;
        QObject::connect(&drum, &StepGrid::playheadSelected, &drum, [&](int s) { gewaehlt.push_back(s); });
        CHECK(drum.playhead() == 0);
        klick(drum, QPoint(drum.xFromStep(8) + 3, 5));
        CHECK(drum.playhead() == 8);
        CHECK(drum.insertMarker() == 0);
        CHECK(gewaehlt == std::vector<int>{8});
        klick(drum, QPoint(drum.xFromStep(8) + 3, 5));  // derselbe Schritt noch einmal: wieder springen
        CHECK(gewaehlt == std::vector<int>{8, 8});
        klick(drum, QPoint(drum.xFromStep(20) + 3, 5), Qt::ShiftModifier);
        CHECK(drum.insertMarker() == 20);
        CHECK(drum.playhead() == 8);
        // ein kuerzeres Muster: die Abspielstelle bleibt im Muster
        Pattern kurz = *loop.findPattern(QStringLiteral("D"));
        kurz.bars = 1;
        kurz.rows[0].resize(16);
        drum.setPlayhead(40);
        drum.setPattern(kurz, 4, 4);
        CHECK(drum.playhead() == 15);

        // --- Noten-Raster: dasselbe
        Pattern mel;
        mel.art = PatternKind::Instrument;
        mel.bars = 4;
        NoteGrid noten;
        noten.resize(NoteGrid::kKeyboardWidth + 70 * NoteGrid::kStepWidth, 420);
        noten.setPattern(mel, 4, 4);
        klick(noten, QPoint(noten.xFromStep(12) + 2, 5));
        CHECK(noten.playhead() == 12);
        CHECK(noten.insertMarker() == 0);
        klick(noten, QPoint(noten.xFromStep(24) + 1, 5), Qt::ShiftModifier);
        CHECK(noten.insertMarker() == 24);
        CHECK(noten.playhead() == 12);

        // --- die Taktachse: ein Klick ins Lineal waehlt eine Stelle in Schritten
        BarRuler achse;
        achse.resize(900, 260);
        Loop lang = drumLoop(4, {{0, 1.0}});
        lang.channels[0].clips = {{QStringLiteral("D"), 0, 2}};  // zwei Durchgaenge: 8 Takte
        lang.sanitize();
        achse.setLoop(lang, true);
        std::vector<int> stellen;
        QObject::connect(&achse, &BarRuler::positionSelected, &achse, [&](int s) { stellen.push_back(s); });
        // auf die Linie: seit dem breiteren Kopf (27e-2) ist ein Pixel daneben schon ueber einen halben Schritt
        klick(achse, QPoint(achse.xOfBar(2), 5));
        REQUIRE(stellen.size() == 1u);
        CHECK(stellen[0] == 32);  // Takt 3 beginnt bei Schritt 32
        maus(achse, QEvent::MouseButtonPress, QPoint(achse.xOfBar(1) + 1, 5), Qt::LeftButton, Qt::NoModifier);
        maus(achse, QEvent::MouseMove, QPoint(achse.xOfBar(5) + 1, 5), Qt::LeftButton, Qt::NoModifier);
        maus(achse, QEvent::MouseButtonRelease, QPoint(achse.xOfBar(5) + 1, 5), Qt::NoButton, Qt::NoModifier);
        CHECK(stellen.back() == 80);  // Ziehen: die Stelle folgt
        CHECK(achse.stepAtX(achse.xOfBar(100)) == lang.passSteps());  // nicht ueber das Ende

        // --- das Panel: die Startstelle steht als Marke im Lineal
        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        LoopPanel panel(dienste);
        panel.fresh();
        panel.setLoop(lang);
        CHECK(panel.startPosition() == 0);
        Q_EMIT panel.barRuler()->positionSelected(48);
        CHECK(panel.startPosition() == 48);
        CHECK(panel.barRuler()->startMarker() == 48.0);
        CHECK_FALSE(panel.play());  // ohne Audio-Engine spielt nichts — die Stelle bleibt
        CHECK(panel.startPosition() == 48);

        // --- der Spieler springt nur, wenn er spielt
        LoopPlayer spieler;
        CHECK_FALSE(spieler.jumpTo(8.0));
    }
}
