/**
 ****************************************************************************************
 * @file   test_LoopAkkordVoicing.cpp
 * @brief  Tabs und Akkorde, Stufe 26f: Voicings im Fenster *Chords* fuer Instrumente ohne
 *         Saiten — Lage und Symbol, die Klaviatur, das Fenster, der Dialog mit Tasten, der
 *         Weg ueber den Editor (docs/audio/Saiten_Konzept.md S-T6 a, S-T14 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Die Regeln ohne Qt-Anwendung; das Uebrige ohne gezeigtes Fenster, eigene Einstellungen
 * (`LumiVizTest` / `LoopAkkordVoicing`), eigene Akkorde in einem Wegwerf-Ordner.
 * `LUMIVIZ_VOICING_BILD=<datei.png>` legt Bilder von Fenster und Dialog ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/widgets/OperationHelp.hpp"
#include "loop/ChordDialog.hpp"
#include "loop/ChordWindow.hpp"
#include "loop/ChordDiagramImage.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QDropEvent>
#include <QImage>
#include <QLabel>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QToolButton>

#include <algorithm>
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
        QCoreApplication::setApplicationName(QStringLiteral("LoopAkkordVoicing"));
        QSettings().clear();
    }
    ~Application() { QSettings().clear(); }
};

struct Throwaway
{
    QTemporaryDir folder;
    Throwaway() { setOwnChordFolderForTests(folder.path()); }
    ~Throwaway() { setOwnChordFolderForTests(QString()); }
};

Chord hole(const QString& ref)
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

TEST_CASE("Loop chord voicing 26f: placement; symbol; lowest tone; audition; set tones")
{
    // die Lage aus der Beschreibung der Vorlagen
    CHECK(placementText(hole(QStringLiteral("voicings/c_major_root"))) == QStringLiteral("root"));
    CHECK(placementText(hole(QStringLiteral("voicings/c_major_inv1"))) == QStringLiteral("1st inv."));
    CHECK(placementText(hole(QStringLiteral("voicings/c_7_inv3"))) == QStringLiteral("3rd inv."));
    CHECK(placementText(hole(QStringLiteral("voicings/c_major_open"))) == QStringLiteral("open"));
    CHECK(placementText(hole(QStringLiteral("voicings/c_7_drop2"))) == QStringLiteral("drop 2"));
    // ... und gerechnet, wenn die Beschreibung nichts sagt
    Chord own;
    own.title = QStringLiteral("C");
    own.art = QStringLiteral("major");
    own.intervals = {0, 3, 8};  // E G C
    CHECK(placementText(own) == QStringLiteral("1st inv."));
    own.intervals = {0, 4, 7};
    CHECK(placementText(own) == QStringLiteral("root"));
    own.intervals = {0, 7, 16};
    CHECK(placementText(own) == QStringLiteral("open"));

    // welcher Ton unten liegt, und wo er zuerst liegt
    CHECK(lowestPitchClass(hole(QStringLiteral("voicings/c_major_inv1"))) == 4);
    CHECK(lowestPitchClass(hole(QStringLiteral("voicings/c_major_inv2"))) == 7);
    CHECK(lowestPitchClass(hole(QStringLiteral("voicings/c_major_root"))) == 0);
    CHECK(defaultLowest(hole(QStringLiteral("voicings/c_major_inv1")), 48) == 52);  // E3
    CHECK(defaultLowest(hole(QStringLiteral("voicings/c_major_inv1")), 36) == 40);  // ein Bass: E2
    CHECK(gallerySymbol(hole(QStringLiteral("voicings/c_major_inv1"))) == QStringLiteral("C/E"));
    CHECK(gallerySymbol(hole(QStringLiteral("voicings/c_major_root"))) == QStringLiteral("C"));
    CHECK_FALSE(lowestPitchClass(hole(QStringLiteral("guitar/c_major_1"))).has_value());

    // anhoeren: alle Toene zugleich, ohne Saiten und Anschlag
    const Pattern m = chordForListening(hole(QStringLiteral("voicings/c_major_inv1")), StringSet{}, Strum{},
                                       ChordPlayingStyle::DownUp, 4, 52);
    CHECK(pitches(m) == std::vector<int>{52, 55, 60});
    CHECK(m.strokes.empty());
    CHECK(std::all_of(m.notes.begin(), m.notes.end(), [](const Note& n) { return n.step == 0 && n.stringIndex == -1 && n.length == 8; }));

    // Toene setzen: der tiefste folgt, der letzte geht, die Weite haelt
    Chord v;
    int lowest = 48;
    toggleVoicingTone(v, lowest, 55);
    CHECK(v.intervals == std::vector<int>{0});
    CHECK(lowest == 55);
    toggleVoicingTone(v, lowest, 48);
    toggleVoicingTone(v, lowest, 52);
    CHECK(v.intervals == std::vector<int>{0, 4, 7});
    CHECK(lowest == 48);
    toggleVoicingTone(v, lowest, 48);  // der tiefste geht: E wird der tiefste
    CHECK(v.intervals == std::vector<int>{0, 3});
    CHECK(lowest == 52);
    toggleVoicingTone(v, lowest, 52 + kVoicingExtentMax + 1);  // zu weit: bleibt
    CHECK(v.intervals == std::vector<int>{0, 3});
    toggleVoicingTone(v, lowest, 52);
    toggleVoicingTone(v, lowest, 55);
    CHECK(v.intervals.empty());
}

TEST_CASE("Loop chord voicing 26f: the keyboard — keys; hits; dots")
{
    Application application;
    const KeyboardPlacement placement(QRectF(0, 0, 140, 40), 48, 71);  // C3 … B4: 14 weisse Tasten
    CHECK(placement.key(48) == QRectF(0, 0, 10, 40));
    CHECK(placement.key(50).left() == doctest::Approx(10));
    CHECK(KeyboardPlacement::black(49));
    CHECK(placement.key(49).center().x() == doctest::Approx(10));  // zwischen C und D
    CHECK(placement.key(49).height() < 40);
    for (int t = 48; t <= 71; ++t) CHECK(placement.toneAt(placement.point(t)) == t);
    CHECK_FALSE(placement.toneAt(QPointF(-1, 10)).has_value());
    CHECK(placement.key(47).isEmpty());
    CHECK(keyboardRange({52, 55, 60}, 2) == std::pair<int, int>{48, 71});
    CHECK(keyboardRange({52, 55, 60, 88}, 2) == std::pair<int, int>{48, 95});
    CHECK(keyboardRange({}, 3, 36) == std::pair<int, int>{36, 71});

    // das Bild: ein Punkt auf E3, keiner auf F3
    QPalette palette;
    palette.setColor(QPalette::Base, Qt::white);
    palette.setColor(QPalette::Text, Qt::black);
    palette.setColor(QPalette::Highlight, QColor(0x37, 0x8A, 0xDD));
    QImage image(140, 40, QImage::Format_ARGB32);
    image.fill(Qt::white);
    QPainter p(&image);
    drawKeyboard(p, QRectF(0, 0, 140, 40), 48, 71, {52, 55, 60}, ChordDiagramSize::Small, palette);
    p.end();
    const auto blue = [&](int tone) {
        const QRgb color = image.pixel(placement.point(tone).toPoint());
        return qBlue(color) > 180 && qRed(color) < 120;
    };
    CHECK(blue(52));
    CHECK(blue(60));
    CHECK_FALSE(blue(53));
}

TEST_CASE("Loop chord voicing 26f: the window without strings — gallery; octave; Play; own voicings (LUMIVIZ_VOICING_BILD)")
{
    Application application;
    Throwaway throwaway;
    REQUIRE(throwaway.folder.isValid());
    ChordWindow window;
    window.setTarget(QStringLiteral("Chords"), QStringLiteral("Warm pad"), StringSet{}, Strum{}, 4, 48);
    window.reread();
    CHECK(window.showsVoicings());
    CHECK(window.findChild<QLabel*>(QStringLiteral("chordTarget"))->text() ==
          QStringLiteral("For: Warm pad · Chords — voicings (no strings)"));
    CHECK(window.treeRows()[2] == QStringLiteral("C (73)"));  // 876 Voicings, je Grundton 73; keine Griffbilder
    REQUIRE(window.selectFolder(QStringLiteral("root:0:major")));
    const QStringList gallery = window.galleryRows();
    CHECK(gallery.front() == QStringLiteral("[C major · 4]"));
    CHECK(gallery.contains(QStringLiteral("voicings/c_major_inv1")));
    CHECK_FALSE(std::any_of(gallery.begin(), gallery.end(), [](const QString& z) { return z.startsWith(QStringLiteral("guitar/")); }));

    std::vector<Pattern> heard;
    QObject::connect(&window, &ChordWindow::previewRequested, &window, [&](const Pattern& m) { heard.push_back(m); });
    std::vector<std::pair<Chord, int>> used;
    QObject::connect(&window, &ChordWindow::useRequested, &window,
                     [&](const Chord& a, int reference) { used.emplace_back(a, reference); });

    // E, F: der tiefste Ton beginnt in der Oktave 3; −8va / +8va
    REQUIRE(window.select(QStringLiteral("voicings/c_major_inv1")));
    CHECK(window.lowest() == 52);
    CHECK(window.detailText() == QStringLiteral("Notes: E3 G3 C4"));
    CHECK(window.findChild<QLabel*>(QStringLiteral("chordMoveLabel"))->text() == QStringLiteral("Lowest note E3"));
    REQUIRE(window.shiftOctave(1));
    CHECK(window.detailText() == QStringLiteral("Notes: E4 G4 C5"));
    CHECK_FALSE(window.shiftFrets(1));  // Buende gibt es hier nicht
    // G: ein Knopf Play, keine Spielarten
    auto* play = window.findChild<QPushButton*>(QStringLiteral("chordPlay"));
    REQUIRE(play != nullptr);
    CHECK_FALSE(play->isHidden());
    CHECK(window.findChild<QToolButton*>(QStringLiteral("chordPlayDownUp"))->isHidden());
    CHECK(window.findChild<QPushButton*>(QStringLiteral("chordMoveUp"))->isHidden());
    play->click();
    REQUIRE(heard.size() == 1);
    CHECK(pitches(heard.back()) == std::vector<int>{64, 67, 72});
    CHECK(heard.back().strokes.empty());
    // Use: mit dem gezeigten tiefsten Ton
    REQUIRE(window.useSelected());
    REQUIRE(used.size() == 1);
    CHECK(used.back().second == 64);
    CHECK(used.back().first.intervals == std::vector<int>{0, 3, 8});

    // B: die Suche findet die Lage
    window.setSearch(QStringLiteral("drop 2"));
    CHECK(window.galleryRows().contains(QStringLiteral("voicings/c_7_drop2")));
    CHECK_FALSE(window.galleryRows().contains(QStringLiteral("voicings/c_7_root")));
    window.setSearch(QString());

    if (const QString target = qEnvironmentVariable("LUMIVIZ_VOICING_BILD"); !target.isEmpty())
    {
        REQUIRE(window.selectFolder(QStringLiteral("root:0")));
        REQUIRE(window.select(QStringLiteral("voicings/c_major_inv1")));
        window.setAttribute(Qt::WA_DontShowOnScreen);
        window.show();
        QCoreApplication::processEvents();
        CHECK(window.grab().save(target));
        MESSAGE("Window with voicings: " << target.toStdString());
        window.hide();
    }

    // H: New — der Dialog mit der Klaviatur, Toene mit der Maus
    lumi::ui::setDialogObserverForTests([](QDialog& d) {
        auto& dialog = dynamic_cast<ChordDialog&>(d);
        CHECK(dialog.isVoicing());
        CHECK(dialog.keyboardFrom() == 36);  // drei Oktaven ab dem C unter der Oktave 3
        ChordDiagramInput* keys = dialog.input();
        keys->resize(300, 200);
        for (const int tone : {48, 55, 64})  // C3 G3 E4: eine offene Lage
        {
            const QPointF place = keys->keyboardPlacement().point(tone);
            QMouseEvent pressure(QEvent::MouseButtonPress, place, keys->mapToGlobal(place), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(keys, &pressure);
            QMouseEvent los(QEvent::MouseButtonRelease, place, keys->mapToGlobal(place), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(keys, &los);
        }
        CHECK(dialog.chord().intervals == std::vector<int>{0, 7, 16});
        CHECK(dialog.lowest() == 48);
        REQUIRE(dialog.suggestion().has_value());
        CHECK(*dialog.suggestion() == ChordName{0, QStringLiteral("major"), -1});
        REQUIRE(dialog.applySuggestion());
        REQUIRE(dialog.undo());  // der letzte Ton
        CHECK(dialog.chord().intervals == std::vector<int>{0, 7});
        REQUIRE(dialog.redo());
        if (const QString target = qEnvironmentVariable("LUMIVIZ_VOICING_BILD"); !target.isEmpty())
        {
            dialog.setAttribute(Qt::WA_DontShowOnScreen);
            dialog.show();
            QCoreApplication::processEvents();
            CHECK(dialog.grab().save(QString(target).replace(QStringLiteral(".png"), QStringLiteral("_dialog.png"))));
            dialog.hide();
        }
        REQUIRE(dialog.save());
        return dialog.result();
    });
    REQUIRE(window.fresh());
    lumi::ui::setDialogObserverForTests({});
    CHECK(window.selected() == QStringLiteral("user:c"));
    const Chord saved = hole(QStringLiteral("user:c"));
    CHECK_FALSE(saved.isChordDiagram());
    CHECK(saved.intervals == std::vector<int>{0, 7, 16});
    CHECK(placementText(saved) == QStringLiteral("open"));
    // ohne Ton wird nicht gespeichert
    ChordDialog empty(Chord{}, StringSet{}, Strum{}, 4, ChordPlayingStyle::Ab, nullptr, 48);
    CHECK_FALSE(empty.save());
    CHECK(empty.hint() == QStringLiteral("Set at least one note"));
}

TEST_CASE("Loop chord voicing 26f: through the editor — Chords... without strings; Use; drag onto a row")
{
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Instrument pad;
    pad.title = QStringLiteral("Pad");
    const QString file = QDir(folder.path()).filePath(QStringLiteral("pad.lvinst"));
    REQUIRE(saveInstrument(pad, file));
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
    mel.instrument = file;
    mel.notes = {Note{4, 2, 52, 1.0, -1}, Note{4, 2, 72, 1.0, -1}};  // E3 und C5 an Schritt 4
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();

    InstrumentEditor editor;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString&) {
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    CHECK_FALSE(editor.findChild<QPushButton*>(QStringLiteral("instrumentChords"))->isHidden());
    editor.openChords(false);
    ChordWindow* window = editor.chordWindow();
    REQUIRE(window != nullptr);
    CHECK(window->showsVoicings());
    CHECK(window->findChild<QLabel*>(QStringLiteral("chordTarget"))->text() ==
          QStringLiteral("For: Pad · Mel — voicings (no strings)"));

    // Use an die Einfuegemarke: C3 E3 G3 — E3 dort weicht (derselbe Ton), C5 bleibt
    NoteGrid* grid = editor.grid();
    grid->setInsertMarker(4);
    REQUIRE(window->select(QStringLiteral("voicings/c_major_root")));
    REQUIRE(window->useSelected());
    std::vector<int> atFour;
    for (const Note& n : loop.findPattern(QStringLiteral("Mel"))->notes)
        if (n.step == 4) atFour.push_back(n.height);
    std::sort(atFour.begin(), atFour.end());
    CHECK(atFour == std::vector<int>{48, 52, 55, 72});

    // ziehen: der tiefste Ton landet auf der Zeile unter der Maus (S-T6 a)
    grid->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);
    grid->showPitch(57);
    QMimeData data;
    data.setData(QLatin1String(ChordWindow::kMimeType), QByteArrayLiteral("voicings/c_major_inv1\n52"));
    const QPointF place(grid->xFromStep(10) + 4, grid->yOfPitch(57) + grid->rowHeight() / 2);
    QDragEnterEvent intoSegment(place.toPoint(), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(grid, &intoSegment);
    CHECK(intoSegment.isAccepted());
    QDropEvent dropEvent(place, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(grid, &dropEvent);
    CHECK(dropEvent.isAccepted());
    std::vector<int> atTen;
    for (const Note& n : loop.findPattern(QStringLiteral("Mel"))->notes)
        if (n.step == 10) atTen.push_back(n.height);
    std::sort(atTen.begin(), atTen.end());
    CHECK(atTen == std::vector<int>{57, 60, 65});  // die Form der ersten Umkehrung ab A3
}
