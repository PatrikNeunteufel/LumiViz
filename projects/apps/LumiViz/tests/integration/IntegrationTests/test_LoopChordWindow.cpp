/**
 ****************************************************************************************
 * @file   test_LoopAkkordFenster.cpp
 * @brief  Tabs und Akkorde, Stufe 26e-2: das Fenster *Chords* — Baum, Galerie, Leiste,
 *         Anhoeren in vier Spielarten, Favoriten, *Recently used*, *unusual*, und der Weg
 *         ueber den Instrument-Editor: *Chords...*, **Use**, Ziehen ins Raster
 *         (docs/audio/Saiten_Konzept.md S-T8 a bis S-T12 b)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster; eigene Einstellungen (`LumiVizTest` /
 * `LoopAkkordFenster`). Die Spielart merkt die Test-Exe nicht (Zeile unten). Die
 * mitgelieferten Akkorde vom Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
 * `LUMIVIZ_CHORD_WINDOW_BILD=<datei.png>` legt ein Bild des Fensters ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/ChordWindow.hpp"
#include "loop/ChordDiagramImage.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/Level.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QLabel>
#include <QMimeData>
#include <QMouseEvent>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QToolButton>

#include <algorithm>
#include <utility>
#include <vector>

using namespace lumi::loop;

namespace
{

// die Test-Exe merkt die Spielart nicht (S-T10 a) — sonst hinge der Ausgang am Programm
const bool kDoNotRememberPlayingStyle = [] {
    ChordWindow::setRememberPlayingStyle(false);
    return true;
}();

struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    Application()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopAkkordFenster"));
        QSettings().clear();
    }
    ~Application() { QSettings().clear(); }
};

StringSet standard()
{
    StringSet s;
    s.openNote = {40, 45, 50, 55, 59, 64};
    return s;
}

Chord getOrEmpty(const QString& ref)
{
    Chord a;
    REQUIRE(getChord(ref, a));
    return a;
}

std::vector<int> pitches(const Pattern& m)
{
    std::vector<int> h;
    for (const Note& n : m.notes) h.push_back(n.height);
    return h;
}

}  // namespace

// Messung (S158, Patrik: Chords und Edit instrument dauern beim Fluegel „ewig“): die Zeit fuer das Oeffnen von
// Editor, Chords und Creator je Instrument; meldet nur Zahlen, laeuft nur mit LUMIVIZ_OEFFNEN_MESSUNG=1
TEST_CASE("Loop chord window S158: time to open per instrument (LUMIVIZ_OEFFNEN_MESSUNG)")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_OEFFNEN_MESSUNG") != 1)
    {
        MESSAGE("LUMIVIZ_OEFFNEN_MESSUNG not set — no measurement");
        return;
    }
    Application application;
    for (const char* name : {"guitar", "house_piano", "grand_piano", "guitar", "grand_piano"})
    {
        Loop loop;
        Pattern mel;
        mel.name = QStringLiteral("Mel");
        mel.art = PatternKind::Instrument;
        mel.instrument = QLatin1String(name);
        mel.notes = {Note{0, 4, 60, 0.8}};
        loop.pattern = {mel};
        loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
        loop.sanitize();
        QElapsedTimer clock;
        clock.start();
        InstrumentEditor editor;
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        const qint64 showWindow = clock.restart();
        editor.openChords(false);
        const qint64 chords1 = clock.restart();
        editor.openChords(false);
        const qint64 chords2 = clock.restart();
        const bool creator = editor.openCreator(false);
        const qint64 edit = clock.restart();
        // was der Creator ueber seinen Takt (m_messTakt) danach im Vordergrund misst
        Instrument instrument;
        REQUIRE(holeInstrument(mel.instrument, instrument));
        clock.restart();
        const auto distance = distanceToReference(instrument, 44100);
        const qint64 measure = clock.restart();
        MESSAGE(std::string(name) << ": show " << showWindow << " ms, Chords " << chords1 << " ms, once more "
                                  << chords2 << " ms, Creator " << edit << " ms"
                                  << (creator ? "" : " (not opened)") << ", measure level " << measure << " ms ("
                                  << (distance ? *distance : 0.0) << " dB)");
    }
}

TEST_CASE("Loop chord window 26e-2: audition in four playing styles; foreign tones; placement")
{
    Chord c;
    c.title = QStringLiteral("C");
    c.rootNote = 0;
    c.art = QStringLiteral("major");
    c.emptyStrings = standard().openNote;
    c.frets = {-1, 3, 2, 0, 1, 0};
    Strum strum;
    strum.spreadMs = 12.0;

    const Pattern ab = chordForListening(c, standard(), strum, ChordPlayingStyle::Ab, 4);
    CHECK(pitches(ab) == std::vector<int>{48, 52, 55, 60, 64});
    CHECK(ab.notes.front() == Note{0, 8, 48, 1.0, 1});  // auf ihrer Saite, zwei Schlaege lang
    CHECK(ab.strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Ab}});
    CHECK(ab.strum.spreadMs == 12.0);
    CHECK(chordForListening(c, standard(), strum, ChordPlayingStyle::Up, 4).strokes ==
          std::vector<Stroke>{Stroke{0, StrokeKind::Up}});
    CHECK(chordForListening(c, standard(), strum, ChordPlayingStyle::Together, 4).strokes ==
          std::vector<Stroke>{Stroke{0, StrokeKind::Together}});
    // Down-up: Down, eine halbe Zaehlzeit spaeter Up
    const Pattern downUp = chordForListening(c, standard(), strum, ChordPlayingStyle::DownUp, 4);
    REQUIRE(downUp.notes.size() == 10);
    CHECK(downUp.notes[0].step == 0);
    CHECK(downUp.notes[0].length == 2);
    CHECK(downUp.notes[5].step == 2);
    CHECK(downUp.strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Ab}, Stroke{2, StrokeKind::Up}});
    CHECK(chordForListening(c, standard(), strum, ChordPlayingStyle::DownUp, 3).strokes.back().step == 1);
    // mit Capo zwei: alles zwei Halbtoene hoeher, dieselben Saiten
    StringSet capo = standard();
    capo.capo = 2;
    CHECK(pitches(chordForListening(c, capo, strum, ChordPlayingStyle::Ab, 4)) == std::vector<int>{50, 54, 57, 62, 66});
    // eine andere Stimmung: nichts
    StringSet dropD = standard();
    dropD.openNote[0] = 38;
    CHECK(chordForListening(c, dropD, strum, ChordPlayingStyle::Ab, 4).notes.empty());

    // die Lage, wie die Galerie sie nennt
    CHECK(placementText(c) == QStringLiteral("open"));
    Chord barre = c;
    barre.frets = {-1, 3, 5, 5, 5, 3};
    CHECK(placementText(barre) == QStringLiteral("fr 3"));

    // fremde Toene (S-T12 b): chords-db bb_6_4 spielt C#, F#, A zu Bb6
    CHECK(foreignPitchClasses(c) == std::vector<int>{});
    CHECK(foreignPitchClasses(getOrEmpty(QStringLiteral("guitar/bb_6_4"))) == std::vector<int>{1, 6, 9});
    // ein Slash: der Bass gehoert dazu (A/G#)
    CHECK(foreignPitchClasses(getOrEmpty(QStringLiteral("guitar/a_over_ab_1"))) == std::vector<int>{});
    // alt: unbekannt, kein Urteil
    for (const Chord& a : bundledChords())
        if (a.art == QLatin1String("alt"))
        {
            CHECK_FALSE(foreignPitchClasses(a).has_value());
            break;
        }
}

TEST_CASE("Loop chord window 26e-2: tree; gallery; bar; playing style; favorites (LUMIVIZ_CHORD_WINDOW_BILD)")
{
    Application application;
    ChordWindow window;
    Strum strum;
    window.setTarget(QStringLiteral("Mel"), QStringLiteral("Steel"), standard(), strum, 4);
    window.reread();
    std::vector<Pattern> heard;
    QObject::connect(&window, &ChordWindow::previewRequested, &window, [&](const Pattern& m) { heard.push_back(m); });
    std::vector<Chord> used;
    QObject::connect(&window, &ChordWindow::useRequested, &window, [&](const Chord& a) { used.push_back(a); });

    // C: der Baum — oben Favoriten und Zuletzt, dann die Grundtoene der Gitarre (nur sie: die Stimmung)
    const QStringList tree = window.treeRows();
    REQUIRE(tree.size() > 14);
    CHECK(tree[0] == QString::fromUtf8("★ Favorites (0)"));
    CHECK(tree[1] == QStringLiteral("Recently used (0)"));
    CHECK(tree[2].startsWith(QStringLiteral("C (")));
    CHECK(tree[3] == QStringLiteral("  major (4)"));
    CHECK(tree.back() == QStringLiteral("Your chords (0)"));
    CHECK(window.folder() == QStringLiteral("root:0"));  // zu Beginn C

    // D: die Galerie zu „C major" — die vier Lagen der Gitarre, keine von Drop D
    REQUIRE(window.selectFolder(QStringLiteral("root:0:major")));
    CHECK(window.galleryRows() == QStringList{QStringLiteral("[C major · 4]"), QStringLiteral("guitar/c_major_1"),
                                                 QStringLiteral("guitar/c_major_2"), QStringLiteral("guitar/c_major_3"),
                                                 QStringLiteral("guitar/c_major_4")});
    // C allein: alle Arten unter Koepfen, Dur und Moll vorn
    REQUIRE(window.selectFolder(QStringLiteral("root:0")));
    const QStringList all = window.galleryRows();
    CHECK(all.front() == QStringLiteral("[C major · 4]"));
    CHECK(all.indexOf(QStringLiteral("[C minor · 4]")) == 5);
    CHECK(std::any_of(all.begin(), all.end(), [](const QString& z) { return z.startsWith(QStringLiteral("[C/E · ")); }));

    // E: waehlen zeigt Titel und Toene; F: verschieben
    REQUIRE(window.select(QStringLiteral("guitar/c_major_1")));
    CHECK(window.detailText() == QStringLiteral("Notes: C3 E3 G3 C4 E4"));
    CHECK(window.field()->chord().frets == std::vector<int>{-1, 3, 2, 0, 1, 0});
    REQUIRE(window.shiftFrets(2));
    CHECK(window.detailText() == QStringLiteral("Notes: D3 F#3 A3 D4 F#4"));
    CHECK(window.field()->chord().frets == std::vector<int>{-1, 5, 4, 2, 3, 2});
    CHECK_FALSE(window.shiftFrets(-3));  // unter den Sattel nicht
    CHECK(window.shift() == 2);

    // G: anhoeren — zu Beginn Down; die Spielart bleibt fuer den naechsten Klick
    CHECK(window.playingStyle() == ChordPlayingStyle::Ab);
    REQUIRE(window.audition());
    REQUIRE(heard.size() == 1);
    CHECK(heard.back().strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Ab}});
    CHECK(pitches(heard.back()) == std::vector<int>{50, 54, 57, 62, 66});  // die verschobene Lage
    auto* downUp = window.findChild<QToolButton*>(QStringLiteral("chordPlayDownUp"));
    REQUIRE(downUp != nullptr);
    downUp->click();
    CHECK(window.playingStyle() == ChordPlayingStyle::DownUp);
    REQUIRE(heard.size() == 2);
    CHECK(heard.back().strokes.size() == 2);
    // ein Klick auf ein anderes Bild der Galerie: waehlt (Verschiebung 0) und spielt Down-up
    window.resize(680, 620);
    window.gallery()->resize(470, window.gallery()->minimumHeight());
    const QRect cell = window.gallery()->cell(QStringLiteral("guitar/c_major_2"));
    REQUIRE(!cell.isEmpty());
    QMouseEvent pressure(QEvent::MouseButtonPress, cell.center(), window.gallery()->mapToGlobal(cell.center()), Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(window.gallery(), &pressure);
    CHECK(window.selected() == QStringLiteral("guitar/c_major_2"));
    CHECK(window.shift() == 0);
    REQUIRE(heard.size() == 3);
    CHECK(heard.back().strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Ab}, Stroke{2, StrokeKind::Up}});
    // nicht gemerkt in der Test-Exe
    CHECK_FALSE(QSettings().contains(QStringLiteral("chordWindow/playAs")));

    // ★ und Recently used
    window.setFavorite(true);
    CHECK(window.favorites() == QStringList{QStringLiteral("guitar/c_major_2")});
    CHECK(window.treeRows().front() == QString::fromUtf8("★ Favorites (1)"));
    REQUIRE(window.useSelected());
    REQUIRE(used.size() == 1);
    CHECK(used.back().frets == getOrEmpty(QStringLiteral("guitar/c_major_2")).frets);
    CHECK(window.mostRecent() == QStringList{QStringLiteral("guitar/c_major_2")});
    REQUIRE(window.selectFolder(QStringLiteral("recent")));
    CHECK(window.galleryRows() == QStringList{QStringLiteral("[Recently used]"), QStringLiteral("guitar/c_major_2")});
    // gemerkt in den Einstellungen; ein neues Fenster liest sie
    ChordWindow second;
    second.setTarget(QStringLiteral("Mel"), QStringLiteral("Steel"), standard(), strum, 4);
    CHECK(second.favorites() == QStringList{QStringLiteral("guitar/c_major_2")});
    CHECK(second.mostRecent() == QStringList{QStringLiteral("guitar/c_major_2")});

    // B: suchen ueber alle Grundtoene, die Art filtert
    window.setSearch(QStringLiteral("Cm7"));
    CHECK(window.galleryRows().contains(QStringLiteral("guitar/c_m7_1")));
    CHECK_FALSE(window.galleryRows().contains(QStringLiteral("guitar/c_major_1")));
    window.setSearch(QString());
    REQUIRE(window.selectFolder(QStringLiteral("root:7")));
    window.setKind(QStringLiteral("sus4"));
    CHECK(window.galleryRows().front().startsWith(QStringLiteral("[Gsus4 · ")));
    CHECK(window.galleryRows().size() > 1);
    window.setKind(QString());

    // S-T12 b: unusual
    REQUIRE(window.select(QStringLiteral("guitar/bb_6_4")));
    CHECK(window.unusualText() == QStringLiteral("unusual: C#, F#, A not in Bb6"));
    REQUIRE(window.select(QStringLiteral("guitar/c_major_1")));
    CHECK(window.unusualText().isEmpty());

    // S-T4 a: computed bei einer anderen Stimmung — Drop D
    StringSet dropD = standard();
    dropD.openNote[0] = 38;
    window.setTarget(QStringLiteral("Mel"), QStringLiteral("Drop D"), dropD, strum, 4);
    CHECK(window.selected().isEmpty());  // c_major_1 der Gitarre gibt es hier nicht
    REQUIRE(window.select(QStringLiteral("drop_d/d_major_1")));
    auto* computed = window.findChild<QLabel*>(QStringLiteral("chordComputed"));
    REQUIRE(computed != nullptr);
    CHECK(computed->isVisibleTo(&window));

    // ohne Muster: Use ist aus
    window.setTarget(QString(), QString(), dropD, strum, 4);
    CHECK_FALSE(window.useSelected());

    if (const QString target = qEnvironmentVariable("LUMIVIZ_CHORD_WINDOW_BILD"); !target.isEmpty())
    {
        window.setTarget(QStringLiteral("Mel"), QStringLiteral("Steel"), standard(), strum, 4);
        REQUIRE(window.selectFolder(QStringLiteral("root:0")));
        REQUIRE(window.select(QStringLiteral("guitar/c_major_1")));
        window.setAttribute(Qt::WA_DontShowOnScreen);
        window.show();
        QCoreApplication::processEvents();
        CHECK(window.grab().save(target));
        MESSAGE("Chords window: " << target.toStdString());
        window.hide();
    }
}

TEST_CASE("Loop chord window 26e-2: through the editor — Chords...; Use at the insert marker; drag into the grid")
{
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Instrument steel;
    steel.title = QStringLiteral("Steel");
    steel.strings.openNote = standard().openNote;
    steel.layers[0].oscillation = Oscillation::String;
    const QString file = QDir(folder.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(steel, file));

    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
    mel.instrument = file;
    mel.notes = {Note{4, 2, 40, 1.0, 0}, Note{4, 2, 55, 1.0, 3}};  // E2 auf der tiefen E-Saite und G3 auf der G-Saite an Schritt 4
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();

    InstrumentEditor editor;
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
        reported << was;
        loop = fresh;
        editor.setLoop(loop);
    });
    QStringList auditioned;
    QObject::connect(&editor, &InstrumentEditor::chordPreviewRequested, &editor,
                     [&](const QString& ref, const Pattern&) { auditioned << ref; });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    const auto* button = editor.findChild<QPushButton*>(QStringLiteral("instrumentChords"));
    REQUIRE(button != nullptr);
    CHECK_FALSE(button->isHidden());  // ein Saiteninstrument

    editor.openChords(false);
    ChordWindow* window = editor.chordWindow();
    REQUIRE(window != nullptr);
    CHECK(window->findChild<QLabel*>(QStringLiteral("chordTarget"))->text() ==
          QStringLiteral("For: Steel · Mel — E2 A2 D3 G3 B3 E4, capo 0"));
    REQUIRE(window->select(QStringLiteral("guitar/c_major_1")));
    REQUIRE(window->audition());
    CHECK(auditioned == QStringList{file});  // mit dem Instrument des Musters

    // Use an die Einfuegemarke (Schritt 4): was dort auf seinen Saiten liegt, weicht — E2 auf der freien Saite bleibt
    NoteGrid* grid = editor.grid();
    grid->setInsertMarker(4);
    REQUIRE(window->useSelected());
    REQUIRE(!reported.isEmpty());
    CHECK(reported.back() == QStringLiteral("Chord C"));
    const Pattern* now = loop.findPattern(QStringLiteral("Mel"));
    REQUIRE(now != nullptr);
    std::vector<std::pair<int, int>> atFour;  // (Hoehe, Saite)
    for (const Note& n : now->notes)
        if (n.step == 4) atFour.emplace_back(n.height, n.stringIndex);
    std::sort(atFour.begin(), atFour.end());
    CHECK(atFour == std::vector<std::pair<int, int>>{{40, 0}, {48, 1}, {52, 2}, {55, 3}, {60, 4}, {64, 5}});
    CHECK(grid->marked().size() == 5);

    // ziehen: ein Griffbild landet am Schritt unter der Maus, mit seiner Verschiebung
    grid->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);
    QMimeData data;
    data.setData(QLatin1String(ChordWindow::kMimeType), QByteArrayLiteral("guitar/c_major_1\n2"));
    const QPointF place(grid->xFromStep(10) + 4, grid->tabLineY(2));
    QDragEnterEvent intoSegment(place.toPoint(), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(grid, &intoSegment);
    CHECK(intoSegment.isAccepted());
    QDropEvent dropEvent(place, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(grid, &dropEvent);
    CHECK(dropEvent.isAccepted());
    now = loop.findPattern(QStringLiteral("Mel"));
    std::vector<int> atTen;
    for (const Note& n : now->notes)
        if (n.step == 10) atTen.push_back(n.height);
    std::sort(atTen.begin(), atTen.end());
    CHECK(atTen == std::vector<int>{50, 54, 57, 62, 66});  // D-Dur: zwei Buende hoeher
    // etwas anderes laesst das Raster fallen
    QMimeData foreign;
    foreign.setText(QStringLiteral("C"));
    QDragEnterEvent different(place.toPoint(), Qt::CopyAction, &foreign, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(grid, &different);
    CHECK_FALSE(different.isAccepted());

    // ohne Saiten: der Knopf bleibt, das Fenster zeigt Voicings (26f, S-T14 a)
    Instrument flat;
    flat.title = QStringLiteral("Pad");
    const QString flatFile = QDir(folder.path()).filePath(QStringLiteral("pad.lvinst"));
    REQUIRE(saveInstrument(flat, flatFile));
    editor.setInstrument(flatFile);
    CHECK_FALSE(button->isHidden());
    CHECK(window->showsVoicings());
}
