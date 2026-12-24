/**
 ****************************************************************************************
 * @file   test_LoopChordWindow.cpp
 * @brief  Tabs and chords, stage 26e-2: the window *Chords* — tree, gallery, bar,
 *         preview in four playing styles, favorites, *Recently used*, *unusual*, and the way
 *         through the instrument editor: *Chords...*, **Use**, dragging into the grid
 *         (docs/audio/Saiten_Konzept.md S-T8 a to S-T12 b)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound and without a shown window; own settings (`LumiVizTest` /
 * `LoopAkkordFenster`). The test exe does not remember the playing style (line below). The
 * bundled chords from the working folder — start the test exe from the project root.
 * `LUMIVIZ_CHORD_WINDOW_IMAGE=<datei.png>` stores an image of the window.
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

// the test exe does not remember the playing style (S-T10 a) — otherwise the outcome would depend on the program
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

// Measurement (S158, Patrik: Chords and Edit instrument take "forever" with the grand piano): the time for opening
// the editor, Chords and the Creator per instrument; only reports numbers, runs only with LUMIVIZ_OPEN_MEASUREMENT=1
TEST_CASE("Loop chord window S158: time to open per instrument (LUMIVIZ_OPEN_MEASUREMENT)")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_OPEN_MEASUREMENT") != 1)
    {
        MESSAGE("LUMIVIZ_OPEN_MEASUREMENT not set — no measurement");
        return;
    }
    Application application;
    for (const char* name : {"guitar", "house_piano", "grand_piano", "guitar", "grand_piano"})
    {
        Loop loop;
        Pattern mel;
        mel.name = QStringLiteral("Mel");
        mel.kind = PatternKind::Instrument;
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
        // what the Creator then measures in the foreground through its timer (m_measurementTimer)
        Instrument instrument;
        REQUIRE(fetchInstrument(mel.instrument, instrument));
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
    c.kind = QStringLiteral("major");
    c.emptyStrings = standard().openNote;
    c.frets = {-1, 3, 2, 0, 1, 0};
    Strum strum;
    strum.spreadMs = 12.0;

    const Pattern from = chordForListening(c, standard(), strum, ChordPlayingStyle::Down, 4);
    CHECK(pitches(from) == std::vector<int>{48, 52, 55, 60, 64});
    CHECK(from.notes.front() == Note{0, 8, 48, 1.0, 1});  // on their string, two beats long
    CHECK(from.strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Down}});
    CHECK(from.strum.spreadMs == 12.0);
    CHECK(chordForListening(c, standard(), strum, ChordPlayingStyle::Up, 4).strokes ==
          std::vector<Stroke>{Stroke{0, StrokeKind::Up}});
    CHECK(chordForListening(c, standard(), strum, ChordPlayingStyle::Together, 4).strokes ==
          std::vector<Stroke>{Stroke{0, StrokeKind::Together}});
    // Down-up: down, up half a beat later
    const Pattern downUp = chordForListening(c, standard(), strum, ChordPlayingStyle::DownUp, 4);
    REQUIRE(downUp.notes.size() == 10);
    CHECK(downUp.notes[0].step == 0);
    CHECK(downUp.notes[0].length == 2);
    CHECK(downUp.notes[5].step == 2);
    CHECK(downUp.strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Down}, Stroke{2, StrokeKind::Up}});
    CHECK(chordForListening(c, standard(), strum, ChordPlayingStyle::DownUp, 3).strokes.back().step == 1);
    // with capo two: everything two semitones higher, the same strings
    StringSet capo = standard();
    capo.capo = 2;
    CHECK(pitches(chordForListening(c, capo, strum, ChordPlayingStyle::Down, 4)) == std::vector<int>{50, 54, 57, 62, 66});
    // a different tuning: nothing
    StringSet dropD = standard();
    dropD.openNote[0] = 38;
    CHECK(chordForListening(c, dropD, strum, ChordPlayingStyle::Down, 4).notes.empty());

    // the position, as the gallery names it
    CHECK(placementText(c) == QStringLiteral("open"));
    Chord barre = c;
    barre.frets = {-1, 3, 5, 5, 5, 3};
    CHECK(placementText(barre) == QStringLiteral("fr 3"));

    // foreign tones (S-T12 b): chords-db bb_6_4 plays C#, F#, A for Bb6
    CHECK(foreignPitchClasses(c) == std::vector<int>{});
    CHECK(foreignPitchClasses(getOrEmpty(QStringLiteral("guitar/bb_6_4"))) == std::vector<int>{1, 6, 9});
    // a slash: the bass belongs to it (A/G#)
    CHECK(foreignPitchClasses(getOrEmpty(QStringLiteral("guitar/a_over_ab_1"))) == std::vector<int>{});
    // alt: unknown, no verdict
    for (const Chord& a : bundledChords())
        if (a.kind == QLatin1String("alt"))
        {
            CHECK_FALSE(foreignPitchClasses(a).has_value());
            break;
        }
}

TEST_CASE("Loop chord window 26e-2: tree; gallery; bar; playing style; favorites (LUMIVIZ_CHORD_WINDOW_IMAGE)")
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

    // C: the tree — favorites and recently used at the top, then the root notes of the guitar (only it: the tuning)
    const QStringList tree = window.treeRows();
    REQUIRE(tree.size() > 14);
    CHECK(tree[0] == QString::fromUtf8("★ Favorites (0)"));
    CHECK(tree[1] == QStringLiteral("Recently used (0)"));
    CHECK(tree[2].startsWith(QStringLiteral("C (")));
    CHECK(tree[3] == QStringLiteral("  major (4)"));
    CHECK(tree.back() == QStringLiteral("Your chords (0)"));
    CHECK(window.folder() == QStringLiteral("root:0"));  // C at the start

    // D: the gallery for "C major" — the four positions of the guitar, none of Drop D
    REQUIRE(window.selectFolder(QStringLiteral("root:0:major")));
    CHECK(window.galleryRows() == QStringList{QStringLiteral("[C major · 4]"), QStringLiteral("guitar/c_major_1"),
                                                 QStringLiteral("guitar/c_major_2"), QStringLiteral("guitar/c_major_3"),
                                                 QStringLiteral("guitar/c_major_4")});
    // C alone: all kinds below headers, major and minor first
    REQUIRE(window.selectFolder(QStringLiteral("root:0")));
    const QStringList all = window.galleryRows();
    CHECK(all.front() == QStringLiteral("[C major · 4]"));
    CHECK(all.indexOf(QStringLiteral("[C minor · 4]")) == 5);
    CHECK(std::any_of(all.begin(), all.end(), [](const QString& z) { return z.startsWith(QStringLiteral("[C/E · ")); }));

    // E: selecting shows title and tones; F: shifting
    REQUIRE(window.select(QStringLiteral("guitar/c_major_1")));
    CHECK(window.detailText() == QStringLiteral("Notes: C3 E3 G3 C4 E4"));
    CHECK(window.field()->chord().frets == std::vector<int>{-1, 3, 2, 0, 1, 0});
    REQUIRE(window.shiftFrets(2));
    CHECK(window.detailText() == QStringLiteral("Notes: D3 F#3 A3 D4 F#4"));
    CHECK(window.field()->chord().frets == std::vector<int>{-1, 5, 4, 2, 3, 2});
    CHECK_FALSE(window.shiftFrets(-3));  // not below the nut
    CHECK(window.shift() == 2);

    // G: preview — Down at the start; the playing style stays for the next click
    CHECK(window.playingStyle() == ChordPlayingStyle::Down);
    REQUIRE(window.audition());
    REQUIRE(heard.size() == 1);
    CHECK(heard.back().strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Down}});
    CHECK(pitches(heard.back()) == std::vector<int>{50, 54, 57, 62, 66});  // the shifted position
    auto* downUp = window.findChild<QToolButton*>(QStringLiteral("chordPlayDownUp"));
    REQUIRE(downUp != nullptr);
    downUp->click();
    CHECK(window.playingStyle() == ChordPlayingStyle::DownUp);
    REQUIRE(heard.size() == 2);
    CHECK(heard.back().strokes.size() == 2);
    // a click on another image of the gallery: selects (shift 0) and plays Down-up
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
    CHECK(heard.back().strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Down}, Stroke{2, StrokeKind::Up}});
    // not remembered in the test exe
    CHECK_FALSE(QSettings().contains(QStringLiteral("chordWindow/playAs")));

    // ★ and Recently used
    window.setFavorite(true);
    CHECK(window.favorites() == QStringList{QStringLiteral("guitar/c_major_2")});
    CHECK(window.treeRows().front() == QString::fromUtf8("★ Favorites (1)"));
    REQUIRE(window.useSelected());
    REQUIRE(used.size() == 1);
    CHECK(used.back().frets == getOrEmpty(QStringLiteral("guitar/c_major_2")).frets);
    CHECK(window.mostRecent() == QStringList{QStringLiteral("guitar/c_major_2")});
    REQUIRE(window.selectFolder(QStringLiteral("recent")));
    CHECK(window.galleryRows() == QStringList{QStringLiteral("[Recently used]"), QStringLiteral("guitar/c_major_2")});
    // remembered in the settings; a new window reads them
    ChordWindow second;
    second.setTarget(QStringLiteral("Mel"), QStringLiteral("Steel"), standard(), strum, 4);
    CHECK(second.favorites() == QStringList{QStringLiteral("guitar/c_major_2")});
    CHECK(second.mostRecent() == QStringList{QStringLiteral("guitar/c_major_2")});

    // B: searching across all root notes, the kind filters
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

    // S-T4 a: computed for a different tuning — Drop D
    StringSet dropD = standard();
    dropD.openNote[0] = 38;
    window.setTarget(QStringLiteral("Mel"), QStringLiteral("Drop D"), dropD, strum, 4);
    CHECK(window.selected().isEmpty());  // c_major_1 of the guitar does not exist here
    REQUIRE(window.select(QStringLiteral("drop_d/d_major_1")));
    auto* computed = window.findChild<QLabel*>(QStringLiteral("chordComputed"));
    REQUIRE(computed != nullptr);
    CHECK(computed->isVisibleTo(&window));

    // without a pattern: Use is off
    window.setTarget(QString(), QString(), dropD, strum, 4);
    CHECK_FALSE(window.useSelected());

    if (const QString target = qEnvironmentVariable("LUMIVIZ_CHORD_WINDOW_IMAGE"); !target.isEmpty())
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
    mel.kind = PatternKind::Instrument;
    mel.instrument = file;
    mel.notes = {Note{4, 2, 40, 1.0, 0}, Note{4, 2, 55, 1.0, 3}};  // E2 on the low E string and G3 on the G string at
                                                                   // step 4
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();

    InstrumentEditor editor;
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
        reported << what;
        loop = fresh;
        editor.setLoop(loop);
    });
    QStringList auditioned;
    QObject::connect(&editor, &InstrumentEditor::chordPreviewRequested, &editor,
                     [&](const QString& ref, const Pattern&) { auditioned << ref; });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    const auto* button = editor.findChild<QPushButton*>(QStringLiteral("instrumentChords"));
    REQUIRE(button != nullptr);
    CHECK_FALSE(button->isHidden());  // a string instrument

    editor.openChords(false);
    ChordWindow* window = editor.chordWindow();
    REQUIRE(window != nullptr);
    CHECK(window->findChild<QLabel*>(QStringLiteral("chordTarget"))->text() ==
          QStringLiteral("For: Steel · Mel — E2 A2 D3 G3 B3 E4, capo 0"));
    REQUIRE(window->select(QStringLiteral("guitar/c_major_1")));
    REQUIRE(window->audition());
    CHECK(auditioned == QStringList{file});  // with the instrument of the pattern

    // Use at the insertion marker (step 4): what lies there on its strings gives way — E2 on the free string stays
    NoteGrid* grid = editor.grid();
    grid->setInsertMarker(4);
    REQUIRE(window->useSelected());
    REQUIRE(!reported.isEmpty());
    CHECK(reported.back() == QStringLiteral("Chord C"));
    const Pattern* now = loop.findPattern(QStringLiteral("Mel"));
    REQUIRE(now != nullptr);
    std::vector<std::pair<int, int>> atFour;  // (pitch, string)
    for (const Note& n : now->notes)
        if (n.step == 4) atFour.emplace_back(n.height, n.stringIndex);
    std::sort(atFour.begin(), atFour.end());
    CHECK(atFour == std::vector<std::pair<int, int>>{{40, 0}, {48, 1}, {52, 2}, {55, 3}, {60, 4}, {64, 5}});
    CHECK(grid->marked().size() == 5);

    // dragging: a chord diagram lands at the step below the mouse, with its shift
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
    CHECK(atTen == std::vector<int>{50, 54, 57, 62, 66});  // D major: two frets higher
    // the grid drops anything else
    QMimeData foreign;
    foreign.setText(QStringLiteral("C"));
    QDragEnterEvent different(place.toPoint(), Qt::CopyAction, &foreign, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(grid, &different);
    CHECK_FALSE(different.isAccepted());

    // without strings: the button stays, the window shows voicings (26f, S-T14 a)
    Instrument flat;
    flat.title = QStringLiteral("Pad");
    const QString flatFile = QDir(folder.path()).filePath(QStringLiteral("pad.lvinst"));
    REQUIRE(saveInstrument(flat, flatFile));
    editor.setInstrument(flatFile);
    CHECK_FALSE(button->isHidden());
    CHECK(window->showsVoicings());
}
