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

struct Anwendung
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    Anwendung()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopAkkordVoicing"));
        QSettings().clear();
    }
    ~Anwendung() { QSettings().clear(); }
};

struct Wegwerf
{
    QTemporaryDir ordner;
    Wegwerf() { setOwnChordFolderForTests(ordner.path()); }
    ~Wegwerf() { setOwnChordFolderForTests(QString()); }
};

Chord hole(const QString& nennung)
{
    Chord a;
    REQUIRE(getChord(nennung, a));
    return a;
}

std::vector<int> hoehen(const Pattern& m)
{
    std::vector<int> h;
    for (const Note& n : m.notes) h.push_back(n.height);
    return h;
}

}  // namespace

TEST_CASE("Loop Akkord Voicing 26f: Lage, Symbol, tiefster Ton, anhoeren, Toene setzen")
{
    // die Lage aus der Beschreibung der Vorlagen
    CHECK(placementText(hole(QStringLiteral("voicings/c_major_root"))) == QStringLiteral("root"));
    CHECK(placementText(hole(QStringLiteral("voicings/c_major_inv1"))) == QStringLiteral("1st inv."));
    CHECK(placementText(hole(QStringLiteral("voicings/c_7_inv3"))) == QStringLiteral("3rd inv."));
    CHECK(placementText(hole(QStringLiteral("voicings/c_major_open"))) == QStringLiteral("open"));
    CHECK(placementText(hole(QStringLiteral("voicings/c_7_drop2"))) == QStringLiteral("drop 2"));
    // ... und gerechnet, wenn die Beschreibung nichts sagt
    Chord eigen;
    eigen.title = QStringLiteral("C");
    eigen.art = QStringLiteral("major");
    eigen.intervals = {0, 3, 8};  // E G C
    CHECK(placementText(eigen) == QStringLiteral("1st inv."));
    eigen.intervals = {0, 4, 7};
    CHECK(placementText(eigen) == QStringLiteral("root"));
    eigen.intervals = {0, 7, 16};
    CHECK(placementText(eigen) == QStringLiteral("open"));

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
    CHECK(hoehen(m) == std::vector<int>{52, 55, 60});
    CHECK(m.strokes.empty());
    CHECK(std::all_of(m.notes.begin(), m.notes.end(), [](const Note& n) { return n.step == 0 && n.stringIndex == -1 && n.length == 8; }));

    // Toene setzen: der tiefste folgt, der letzte geht, die Weite haelt
    Chord v;
    int tiefster = 48;
    toggleVoicingTone(v, tiefster, 55);
    CHECK(v.intervals == std::vector<int>{0});
    CHECK(tiefster == 55);
    toggleVoicingTone(v, tiefster, 48);
    toggleVoicingTone(v, tiefster, 52);
    CHECK(v.intervals == std::vector<int>{0, 4, 7});
    CHECK(tiefster == 48);
    toggleVoicingTone(v, tiefster, 48);  // der tiefste geht: E wird der tiefste
    CHECK(v.intervals == std::vector<int>{0, 3});
    CHECK(tiefster == 52);
    toggleVoicingTone(v, tiefster, 52 + kVoicingExtentMax + 1);  // zu weit: bleibt
    CHECK(v.intervals == std::vector<int>{0, 3});
    toggleVoicingTone(v, tiefster, 52);
    toggleVoicingTone(v, tiefster, 55);
    CHECK(v.intervals.empty());
}

TEST_CASE("Loop Akkord Voicing 26f: die Klaviatur — Tasten, Treffer, Punkte")
{
    Anwendung anwendung;
    const KeyboardPlacement lage(QRectF(0, 0, 140, 40), 48, 71);  // C3 … B4: 14 weisse Tasten
    CHECK(lage.key(48) == QRectF(0, 0, 10, 40));
    CHECK(lage.key(50).left() == doctest::Approx(10));
    CHECK(KeyboardPlacement::black(49));
    CHECK(lage.key(49).center().x() == doctest::Approx(10));  // zwischen C und D
    CHECK(lage.key(49).height() < 40);
    for (int t = 48; t <= 71; ++t) CHECK(lage.toneAt(lage.point(t)) == t);
    CHECK_FALSE(lage.toneAt(QPointF(-1, 10)).has_value());
    CHECK(lage.key(47).isEmpty());
    CHECK(keyboardRange({52, 55, 60}, 2) == std::pair<int, int>{48, 71});
    CHECK(keyboardRange({52, 55, 60, 88}, 2) == std::pair<int, int>{48, 95});
    CHECK(keyboardRange({}, 3, 36) == std::pair<int, int>{36, 71});

    // das Bild: ein Punkt auf E3, keiner auf F3
    QPalette palette;
    palette.setColor(QPalette::Base, Qt::white);
    palette.setColor(QPalette::Text, Qt::black);
    palette.setColor(QPalette::Highlight, QColor(0x37, 0x8A, 0xDD));
    QImage bild(140, 40, QImage::Format_ARGB32);
    bild.fill(Qt::white);
    QPainter p(&bild);
    drawKeyboard(p, QRectF(0, 0, 140, 40), 48, 71, {52, 55, 60}, ChordDiagramSize::Small, palette);
    p.end();
    const auto blau = [&](int ton) {
        const QRgb farbe = bild.pixel(lage.point(ton).toPoint());
        return qBlue(farbe) > 180 && qRed(farbe) < 120;
    };
    CHECK(blau(52));
    CHECK(blau(60));
    CHECK_FALSE(blau(53));
}

TEST_CASE("Loop Akkord Voicing 26f: das Fenster ohne Saiten — Galerie, Oktave, Play, eigene Voicings (LUMIVIZ_VOICING_BILD)")
{
    Anwendung anwendung;
    Wegwerf wegwerf;
    REQUIRE(wegwerf.ordner.isValid());
    ChordWindow fenster;
    fenster.setTarget(QStringLiteral("Chords"), QStringLiteral("Warm pad"), StringSet{}, Strum{}, 4, 48);
    fenster.reread();
    CHECK(fenster.showsVoicings());
    CHECK(fenster.findChild<QLabel*>(QStringLiteral("chordTarget"))->text() ==
          QStringLiteral("For: Warm pad · Chords — voicings (no strings)"));
    CHECK(fenster.treeRows()[2] == QStringLiteral("C (73)"));  // 876 Voicings, je Grundton 73; keine Griffbilder
    REQUIRE(fenster.selectFolder(QStringLiteral("root:0:major")));
    const QStringList galerie = fenster.galleryRows();
    CHECK(galerie.front() == QStringLiteral("[C major · 4]"));
    CHECK(galerie.contains(QStringLiteral("voicings/c_major_inv1")));
    CHECK_FALSE(std::any_of(galerie.begin(), galerie.end(), [](const QString& z) { return z.startsWith(QStringLiteral("guitar/")); }));

    std::vector<Pattern> gehoert;
    QObject::connect(&fenster, &ChordWindow::previewRequested, &fenster, [&](const Pattern& m) { gehoert.push_back(m); });
    std::vector<std::pair<Chord, int>> verwendet;
    QObject::connect(&fenster, &ChordWindow::useRequested, &fenster,
                     [&](const Chord& a, int bezug) { verwendet.emplace_back(a, bezug); });

    // E, F: der tiefste Ton beginnt in der Oktave 3; −8va / +8va
    REQUIRE(fenster.select(QStringLiteral("voicings/c_major_inv1")));
    CHECK(fenster.lowest() == 52);
    CHECK(fenster.detailText() == QStringLiteral("Notes: E3 G3 C4"));
    CHECK(fenster.findChild<QLabel*>(QStringLiteral("chordMoveLabel"))->text() == QStringLiteral("Lowest note E3"));
    REQUIRE(fenster.shiftOctave(1));
    CHECK(fenster.detailText() == QStringLiteral("Notes: E4 G4 C5"));
    CHECK_FALSE(fenster.shiftFrets(1));  // Buende gibt es hier nicht
    // G: ein Knopf Play, keine Spielarten
    auto* play = fenster.findChild<QPushButton*>(QStringLiteral("chordPlay"));
    REQUIRE(play != nullptr);
    CHECK_FALSE(play->isHidden());
    CHECK(fenster.findChild<QToolButton*>(QStringLiteral("chordPlayDownUp"))->isHidden());
    CHECK(fenster.findChild<QPushButton*>(QStringLiteral("chordMoveUp"))->isHidden());
    play->click();
    REQUIRE(gehoert.size() == 1);
    CHECK(hoehen(gehoert.back()) == std::vector<int>{64, 67, 72});
    CHECK(gehoert.back().strokes.empty());
    // Use: mit dem gezeigten tiefsten Ton
    REQUIRE(fenster.useSelected());
    REQUIRE(verwendet.size() == 1);
    CHECK(verwendet.back().second == 64);
    CHECK(verwendet.back().first.intervals == std::vector<int>{0, 3, 8});

    // B: die Suche findet die Lage
    fenster.setSearch(QStringLiteral("drop 2"));
    CHECK(fenster.galleryRows().contains(QStringLiteral("voicings/c_7_drop2")));
    CHECK_FALSE(fenster.galleryRows().contains(QStringLiteral("voicings/c_7_root")));
    fenster.setSearch(QString());

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_VOICING_BILD"); !ziel.isEmpty())
    {
        REQUIRE(fenster.selectFolder(QStringLiteral("root:0")));
        REQUIRE(fenster.select(QStringLiteral("voicings/c_major_inv1")));
        fenster.setAttribute(Qt::WA_DontShowOnScreen);
        fenster.show();
        QCoreApplication::processEvents();
        CHECK(fenster.grab().save(ziel));
        MESSAGE("Fenster mit Voicings: " << ziel.toStdString());
        fenster.hide();
    }

    // H: New — der Dialog mit der Klaviatur, Toene mit der Maus
    lumi::ui::setzeDialogBeobachterFuerTests([](QDialog& d) {
        auto& dialog = dynamic_cast<ChordDialog&>(d);
        CHECK(dialog.isVoicing());
        CHECK(dialog.keyboardFrom() == 36);  // drei Oktaven ab dem C unter der Oktave 3
        ChordDiagramInput* tasten = dialog.input();
        tasten->resize(300, 200);
        for (const int ton : {48, 55, 64})  // C3 G3 E4: eine offene Lage
        {
            const QPointF ort = tasten->keyboardPlacement().point(ton);
            QMouseEvent druck(QEvent::MouseButtonPress, ort, tasten->mapToGlobal(ort), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(tasten, &druck);
            QMouseEvent los(QEvent::MouseButtonRelease, ort, tasten->mapToGlobal(ort), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(tasten, &los);
        }
        CHECK(dialog.chord().intervals == std::vector<int>{0, 7, 16});
        CHECK(dialog.lowest() == 48);
        REQUIRE(dialog.suggestion().has_value());
        CHECK(*dialog.suggestion() == ChordName{0, QStringLiteral("major"), -1});
        REQUIRE(dialog.applySuggestion());
        REQUIRE(dialog.undo());  // der letzte Ton
        CHECK(dialog.chord().intervals == std::vector<int>{0, 7});
        REQUIRE(dialog.redo());
        if (const QString ziel = qEnvironmentVariable("LUMIVIZ_VOICING_BILD"); !ziel.isEmpty())
        {
            dialog.setAttribute(Qt::WA_DontShowOnScreen);
            dialog.show();
            QCoreApplication::processEvents();
            CHECK(dialog.grab().save(QString(ziel).replace(QStringLiteral(".png"), QStringLiteral("_dialog.png"))));
            dialog.hide();
        }
        REQUIRE(dialog.save());
        return dialog.result();
    });
    REQUIRE(fenster.fresh());
    lumi::ui::setzeDialogBeobachterFuerTests({});
    CHECK(fenster.selected() == QStringLiteral("user:c"));
    const Chord gespeichert = hole(QStringLiteral("user:c"));
    CHECK_FALSE(gespeichert.isChordDiagram());
    CHECK(gespeichert.intervals == std::vector<int>{0, 7, 16});
    CHECK(placementText(gespeichert) == QStringLiteral("open"));
    // ohne Ton wird nicht gespeichert
    ChordDialog leer(Chord{}, StringSet{}, Strum{}, 4, ChordPlayingStyle::Ab, nullptr, 48);
    CHECK_FALSE(leer.save());
    CHECK(leer.hint() == QStringLiteral("Set at least one note"));
}

TEST_CASE("Loop Akkord Voicing 26f: ueber den Editor — Chords... ohne Saiten, Use, Ziehen auf eine Zeile")
{
    Anwendung anwendung;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    Instrument pad;
    pad.title = QStringLiteral("Pad");
    const QString datei = QDir(ordner.path()).filePath(QStringLiteral("pad.lvinst"));
    REQUIRE(saveInstrument(pad, datei));
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
    mel.instrument = datei;
    mel.notes = {Note{4, 2, 52, 1.0, -1}, Note{4, 2, 72, 1.0, -1}};  // E3 und C5 an Schritt 4
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();

    InstrumentEditor editor;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString&) {
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    CHECK_FALSE(editor.findChild<QPushButton*>(QStringLiteral("instrumentChords"))->isHidden());
    editor.openChords(false);
    ChordWindow* fenster = editor.chordWindow();
    REQUIRE(fenster != nullptr);
    CHECK(fenster->showsVoicings());
    CHECK(fenster->findChild<QLabel*>(QStringLiteral("chordTarget"))->text() ==
          QStringLiteral("For: Pad · Mel — voicings (no strings)"));

    // Use an die Einfuegemarke: C3 E3 G3 — E3 dort weicht (derselbe Ton), C5 bleibt
    NoteGrid* raster = editor.grid();
    raster->setInsertMarker(4);
    REQUIRE(fenster->select(QStringLiteral("voicings/c_major_root")));
    REQUIRE(fenster->useSelected());
    std::vector<int> anVier;
    for (const Note& n : loop.findPattern(QStringLiteral("Mel"))->notes)
        if (n.step == 4) anVier.push_back(n.height);
    std::sort(anVier.begin(), anVier.end());
    CHECK(anVier == std::vector<int>{48, 52, 55, 72});

    // ziehen: der tiefste Ton landet auf der Zeile unter der Maus (S-T6 a)
    raster->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);
    raster->showPitch(57);
    QMimeData daten;
    daten.setData(QLatin1String(ChordWindow::kMimeType), QByteArrayLiteral("voicings/c_major_inv1\n52"));
    const QPointF ort(raster->xFromStep(10) + 4, raster->yOfPitch(57) + raster->rowHeight() / 2);
    QDragEnterEvent hinein(ort.toPoint(), Qt::CopyAction, &daten, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(raster, &hinein);
    CHECK(hinein.isAccepted());
    QDropEvent fallen(ort, Qt::CopyAction, &daten, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(raster, &fallen);
    CHECK(fallen.isAccepted());
    std::vector<int> anZehn;
    for (const Note& n : loop.findPattern(QStringLiteral("Mel"))->notes)
        if (n.step == 10) anZehn.push_back(n.height);
    std::sort(anZehn.begin(), anZehn.end());
    CHECK(anZehn == std::vector<int>{57, 60, 65});  // die Form der ersten Umkehrung ab A3
}
