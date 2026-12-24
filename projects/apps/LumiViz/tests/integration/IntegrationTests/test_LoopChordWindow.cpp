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
const bool kSpielartNichtMerken = [] {
    ChordWindow::setRememberPlayingStyle(false);
    return true;
}();

struct Anwendung
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    Anwendung()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopAkkordFenster"));
        QSettings().clear();
    }
    ~Anwendung() { QSettings().clear(); }
};

StringSet standard()
{
    StringSet s;
    s.openNote = {40, 45, 50, 55, 59, 64};
    return s;
}

Chord holeOderLeer(const QString& nennung)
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

// Messung (S158, Patrik: Chords und Edit instrument dauern beim Fluegel „ewig“): die Zeit fuer das Oeffnen von
// Editor, Chords und Creator je Instrument; meldet nur Zahlen, laeuft nur mit LUMIVIZ_OEFFNEN_MESSUNG=1
TEST_CASE("Loop Akkord Fenster S158: Zeit fuer das Oeffnen je Instrument (LUMIVIZ_OEFFNEN_MESSUNG)")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_OEFFNEN_MESSUNG") != 1)
    {
        MESSAGE("LUMIVIZ_OEFFNEN_MESSUNG nicht gesetzt — keine Messung");
        return;
    }
    Anwendung anwendung;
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
        QElapsedTimer uhr;
        uhr.start();
        InstrumentEditor editor;
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        const qint64 zeigen = uhr.restart();
        editor.openChords(false);
        const qint64 akkorde1 = uhr.restart();
        editor.openChords(false);
        const qint64 akkorde2 = uhr.restart();
        const bool creator = editor.openCreator(false);
        const qint64 bearbeiten = uhr.restart();
        // was der Creator ueber seinen Takt (m_messTakt) danach im Vordergrund misst
        Instrument instrument;
        REQUIRE(holeInstrument(mel.instrument, instrument));
        uhr.restart();
        const auto abstand = distanceToReference(instrument, 44100);
        const qint64 messen = uhr.restart();
        MESSAGE(std::string(name) << ": zeige " << zeigen << " ms, Chords " << akkorde1 << " ms, noch einmal "
                                  << akkorde2 << " ms, Creator " << bearbeiten << " ms"
                                  << (creator ? "" : " (nicht geoeffnet)") << ", Pegel messen " << messen << " ms ("
                                  << (abstand ? *abstand : 0.0) << " dB)");
    }
}

TEST_CASE("Loop Akkord Fenster 26e-2: anhoeren in vier Spielarten, fremde Toene, Lage")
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
    CHECK(hoehen(ab) == std::vector<int>{48, 52, 55, 60, 64});
    CHECK(ab.notes.front() == Note{0, 8, 48, 1.0, 1});  // auf ihrer Saite, zwei Schlaege lang
    CHECK(ab.strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Ab}});
    CHECK(ab.strum.spreadMs == 12.0);
    CHECK(chordForListening(c, standard(), strum, ChordPlayingStyle::Up, 4).strokes ==
          std::vector<Stroke>{Stroke{0, StrokeKind::Up}});
    CHECK(chordForListening(c, standard(), strum, ChordPlayingStyle::Together, 4).strokes ==
          std::vector<Stroke>{Stroke{0, StrokeKind::Together}});
    // Down-up: Down, eine halbe Zaehlzeit spaeter Up
    const Pattern abAuf = chordForListening(c, standard(), strum, ChordPlayingStyle::DownUp, 4);
    REQUIRE(abAuf.notes.size() == 10);
    CHECK(abAuf.notes[0].step == 0);
    CHECK(abAuf.notes[0].length == 2);
    CHECK(abAuf.notes[5].step == 2);
    CHECK(abAuf.strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Ab}, Stroke{2, StrokeKind::Up}});
    CHECK(chordForListening(c, standard(), strum, ChordPlayingStyle::DownUp, 3).strokes.back().step == 1);
    // mit Capo zwei: alles zwei Halbtoene hoeher, dieselben Saiten
    StringSet capo = standard();
    capo.capo = 2;
    CHECK(hoehen(chordForListening(c, capo, strum, ChordPlayingStyle::Ab, 4)) == std::vector<int>{50, 54, 57, 62, 66});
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
    CHECK(foreignPitchClasses(holeOderLeer(QStringLiteral("guitar/bb_6_4"))) == std::vector<int>{1, 6, 9});
    // ein Slash: der Bass gehoert dazu (A/G#)
    CHECK(foreignPitchClasses(holeOderLeer(QStringLiteral("guitar/a_over_ab_1"))) == std::vector<int>{});
    // alt: unbekannt, kein Urteil
    for (const Chord& a : bundledChords())
        if (a.art == QLatin1String("alt"))
        {
            CHECK_FALSE(foreignPitchClasses(a).has_value());
            break;
        }
}

TEST_CASE("Loop Akkord Fenster 26e-2: Baum, Galerie, Leiste, Spielart, Favoriten (LUMIVIZ_CHORD_WINDOW_BILD)")
{
    Anwendung anwendung;
    ChordWindow fenster;
    Strum strum;
    fenster.setTarget(QStringLiteral("Mel"), QStringLiteral("Steel"), standard(), strum, 4);
    fenster.reread();
    std::vector<Pattern> gehoert;
    QObject::connect(&fenster, &ChordWindow::previewRequested, &fenster, [&](const Pattern& m) { gehoert.push_back(m); });
    std::vector<Chord> verwendet;
    QObject::connect(&fenster, &ChordWindow::useRequested, &fenster, [&](const Chord& a) { verwendet.push_back(a); });

    // C: der Baum — oben Favoriten und Zuletzt, dann die Grundtoene der Gitarre (nur sie: die Stimmung)
    const QStringList baum = fenster.treeRows();
    REQUIRE(baum.size() > 14);
    CHECK(baum[0] == QString::fromUtf8("★ Favorites (0)"));
    CHECK(baum[1] == QStringLiteral("Recently used (0)"));
    CHECK(baum[2].startsWith(QStringLiteral("C (")));
    CHECK(baum[3] == QStringLiteral("  major (4)"));
    CHECK(baum.back() == QStringLiteral("Your chords (0)"));
    CHECK(fenster.folder() == QStringLiteral("root:0"));  // zu Beginn C

    // D: die Galerie zu „C major" — die vier Lagen der Gitarre, keine von Drop D
    REQUIRE(fenster.selectFolder(QStringLiteral("root:0:major")));
    CHECK(fenster.galleryRows() == QStringList{QStringLiteral("[C major · 4]"), QStringLiteral("guitar/c_major_1"),
                                                 QStringLiteral("guitar/c_major_2"), QStringLiteral("guitar/c_major_3"),
                                                 QStringLiteral("guitar/c_major_4")});
    // C allein: alle Arten unter Koepfen, Dur und Moll vorn
    REQUIRE(fenster.selectFolder(QStringLiteral("root:0")));
    const QStringList alle = fenster.galleryRows();
    CHECK(alle.front() == QStringLiteral("[C major · 4]"));
    CHECK(alle.indexOf(QStringLiteral("[C minor · 4]")) == 5);
    CHECK(std::any_of(alle.begin(), alle.end(), [](const QString& z) { return z.startsWith(QStringLiteral("[C/E · ")); }));

    // E: waehlen zeigt Titel und Toene; F: verschieben
    REQUIRE(fenster.select(QStringLiteral("guitar/c_major_1")));
    CHECK(fenster.detailText() == QStringLiteral("Notes: C3 E3 G3 C4 E4"));
    CHECK(fenster.field()->chord().frets == std::vector<int>{-1, 3, 2, 0, 1, 0});
    REQUIRE(fenster.shiftFrets(2));
    CHECK(fenster.detailText() == QStringLiteral("Notes: D3 F#3 A3 D4 F#4"));
    CHECK(fenster.field()->chord().frets == std::vector<int>{-1, 5, 4, 2, 3, 2});
    CHECK_FALSE(fenster.shiftFrets(-3));  // unter den Sattel nicht
    CHECK(fenster.shift() == 2);

    // G: anhoeren — zu Beginn Down; die Spielart bleibt fuer den naechsten Klick
    CHECK(fenster.playingStyle() == ChordPlayingStyle::Ab);
    REQUIRE(fenster.audition());
    REQUIRE(gehoert.size() == 1);
    CHECK(gehoert.back().strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Ab}});
    CHECK(hoehen(gehoert.back()) == std::vector<int>{50, 54, 57, 62, 66});  // die verschobene Lage
    auto* abAuf = fenster.findChild<QToolButton*>(QStringLiteral("chordPlayDownUp"));
    REQUIRE(abAuf != nullptr);
    abAuf->click();
    CHECK(fenster.playingStyle() == ChordPlayingStyle::DownUp);
    REQUIRE(gehoert.size() == 2);
    CHECK(gehoert.back().strokes.size() == 2);
    // ein Klick auf ein anderes Bild der Galerie: waehlt (Verschiebung 0) und spielt Down-up
    fenster.resize(680, 620);
    fenster.gallery()->resize(470, fenster.gallery()->minimumHeight());
    const QRect zelle = fenster.gallery()->cell(QStringLiteral("guitar/c_major_2"));
    REQUIRE(!zelle.isEmpty());
    QMouseEvent druck(QEvent::MouseButtonPress, zelle.center(), fenster.gallery()->mapToGlobal(zelle.center()), Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(fenster.gallery(), &druck);
    CHECK(fenster.selected() == QStringLiteral("guitar/c_major_2"));
    CHECK(fenster.shift() == 0);
    REQUIRE(gehoert.size() == 3);
    CHECK(gehoert.back().strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Ab}, Stroke{2, StrokeKind::Up}});
    // nicht gemerkt in der Test-Exe
    CHECK_FALSE(QSettings().contains(QStringLiteral("chordWindow/playAs")));

    // ★ und Recently used
    fenster.setFavorite(true);
    CHECK(fenster.favorites() == QStringList{QStringLiteral("guitar/c_major_2")});
    CHECK(fenster.treeRows().front() == QString::fromUtf8("★ Favorites (1)"));
    REQUIRE(fenster.useSelected());
    REQUIRE(verwendet.size() == 1);
    CHECK(verwendet.back().frets == holeOderLeer(QStringLiteral("guitar/c_major_2")).frets);
    CHECK(fenster.mostRecent() == QStringList{QStringLiteral("guitar/c_major_2")});
    REQUIRE(fenster.selectFolder(QStringLiteral("recent")));
    CHECK(fenster.galleryRows() == QStringList{QStringLiteral("[Recently used]"), QStringLiteral("guitar/c_major_2")});
    // gemerkt in den Einstellungen; ein neues Fenster liest sie
    ChordWindow zweites;
    zweites.setTarget(QStringLiteral("Mel"), QStringLiteral("Steel"), standard(), strum, 4);
    CHECK(zweites.favorites() == QStringList{QStringLiteral("guitar/c_major_2")});
    CHECK(zweites.mostRecent() == QStringList{QStringLiteral("guitar/c_major_2")});

    // B: suchen ueber alle Grundtoene, die Art filtert
    fenster.setSearch(QStringLiteral("Cm7"));
    CHECK(fenster.galleryRows().contains(QStringLiteral("guitar/c_m7_1")));
    CHECK_FALSE(fenster.galleryRows().contains(QStringLiteral("guitar/c_major_1")));
    fenster.setSearch(QString());
    REQUIRE(fenster.selectFolder(QStringLiteral("root:7")));
    fenster.setKind(QStringLiteral("sus4"));
    CHECK(fenster.galleryRows().front().startsWith(QStringLiteral("[Gsus4 · ")));
    CHECK(fenster.galleryRows().size() > 1);
    fenster.setKind(QString());

    // S-T12 b: unusual
    REQUIRE(fenster.select(QStringLiteral("guitar/bb_6_4")));
    CHECK(fenster.unusualText() == QStringLiteral("unusual: C#, F#, A not in Bb6"));
    REQUIRE(fenster.select(QStringLiteral("guitar/c_major_1")));
    CHECK(fenster.unusualText().isEmpty());

    // S-T4 a: computed bei einer anderen Stimmung — Drop D
    StringSet dropD = standard();
    dropD.openNote[0] = 38;
    fenster.setTarget(QStringLiteral("Mel"), QStringLiteral("Drop D"), dropD, strum, 4);
    CHECK(fenster.selected().isEmpty());  // c_major_1 der Gitarre gibt es hier nicht
    REQUIRE(fenster.select(QStringLiteral("drop_d/d_major_1")));
    auto* gerechnet = fenster.findChild<QLabel*>(QStringLiteral("chordComputed"));
    REQUIRE(gerechnet != nullptr);
    CHECK(gerechnet->isVisibleTo(&fenster));

    // ohne Muster: Use ist aus
    fenster.setTarget(QString(), QString(), dropD, strum, 4);
    CHECK_FALSE(fenster.useSelected());

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CHORD_WINDOW_BILD"); !ziel.isEmpty())
    {
        fenster.setTarget(QStringLiteral("Mel"), QStringLiteral("Steel"), standard(), strum, 4);
        REQUIRE(fenster.selectFolder(QStringLiteral("root:0")));
        REQUIRE(fenster.select(QStringLiteral("guitar/c_major_1")));
        fenster.setAttribute(Qt::WA_DontShowOnScreen);
        fenster.show();
        QCoreApplication::processEvents();
        CHECK(fenster.grab().save(ziel));
        MESSAGE("Fenster Chords: " << ziel.toStdString());
        fenster.hide();
    }
}

TEST_CASE("Loop Akkord Fenster 26e-2: ueber den Editor — Chords..., Use an die Einfuegemarke, Ziehen ins Raster")
{
    Anwendung anwendung;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    Instrument steel;
    steel.title = QStringLiteral("Steel");
    steel.strings.openNote = standard().openNote;
    steel.layers[0].oscillation = Oscillation::String;
    const QString datei = QDir(ordner.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(steel, datei));

    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
    mel.instrument = datei;
    mel.notes = {Note{4, 2, 40, 1.0, 0}, Note{4, 2, 55, 1.0, 3}};  // E2 auf der tiefen E-Saite und G3 auf der G-Saite an Schritt 4
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();

    InstrumentEditor editor;
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    QStringList angespielt;
    QObject::connect(&editor, &InstrumentEditor::chordPreviewRequested, &editor,
                     [&](const QString& nennung, const Pattern&) { angespielt << nennung; });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    const auto* knopf = editor.findChild<QPushButton*>(QStringLiteral("instrumentChords"));
    REQUIRE(knopf != nullptr);
    CHECK_FALSE(knopf->isHidden());  // ein Saiteninstrument

    editor.openChords(false);
    ChordWindow* fenster = editor.chordWindow();
    REQUIRE(fenster != nullptr);
    CHECK(fenster->findChild<QLabel*>(QStringLiteral("chordTarget"))->text() ==
          QStringLiteral("For: Steel · Mel — E2 A2 D3 G3 B3 E4, capo 0"));
    REQUIRE(fenster->select(QStringLiteral("guitar/c_major_1")));
    REQUIRE(fenster->audition());
    CHECK(angespielt == QStringList{datei});  // mit dem Instrument des Musters

    // Use an die Einfuegemarke (Schritt 4): was dort auf seinen Saiten liegt, weicht — E2 auf der freien Saite bleibt
    NoteGrid* raster = editor.grid();
    raster->setInsertMarker(4);
    REQUIRE(fenster->useSelected());
    REQUIRE(!gemeldet.isEmpty());
    CHECK(gemeldet.back() == QStringLiteral("Chord C"));
    const Pattern* jetzt = loop.findPattern(QStringLiteral("Mel"));
    REQUIRE(jetzt != nullptr);
    std::vector<std::pair<int, int>> anVier;  // (Hoehe, Saite)
    for (const Note& n : jetzt->notes)
        if (n.step == 4) anVier.emplace_back(n.height, n.stringIndex);
    std::sort(anVier.begin(), anVier.end());
    CHECK(anVier == std::vector<std::pair<int, int>>{{40, 0}, {48, 1}, {52, 2}, {55, 3}, {60, 4}, {64, 5}});
    CHECK(raster->marked().size() == 5);

    // ziehen: ein Griffbild landet am Schritt unter der Maus, mit seiner Verschiebung
    raster->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);
    QMimeData daten;
    daten.setData(QLatin1String(ChordWindow::kMimeType), QByteArrayLiteral("guitar/c_major_1\n2"));
    const QPointF ort(raster->xFromStep(10) + 4, raster->tabLineY(2));
    QDragEnterEvent hinein(ort.toPoint(), Qt::CopyAction, &daten, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(raster, &hinein);
    CHECK(hinein.isAccepted());
    QDropEvent fallen(ort, Qt::CopyAction, &daten, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(raster, &fallen);
    CHECK(fallen.isAccepted());
    jetzt = loop.findPattern(QStringLiteral("Mel"));
    std::vector<int> anZehn;
    for (const Note& n : jetzt->notes)
        if (n.step == 10) anZehn.push_back(n.height);
    std::sort(anZehn.begin(), anZehn.end());
    CHECK(anZehn == std::vector<int>{50, 54, 57, 62, 66});  // D-Dur: zwei Buende hoeher
    // etwas anderes laesst das Raster fallen
    QMimeData fremd;
    fremd.setText(QStringLiteral("C"));
    QDragEnterEvent anders(ort.toPoint(), Qt::CopyAction, &fremd, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(raster, &anders);
    CHECK_FALSE(anders.isAccepted());

    // ohne Saiten: der Knopf bleibt, das Fenster zeigt Voicings (26f, S-T14 a)
    Instrument flach;
    flach.title = QStringLiteral("Pad");
    const QString flachDatei = QDir(ordner.path()).filePath(QStringLiteral("pad.lvinst"));
    REQUIRE(saveInstrument(flach, flachDatei));
    editor.setInstrument(flachDatei);
    CHECK_FALSE(knopf->isHidden());
    CHECK(fenster->showsVoicings());
}
