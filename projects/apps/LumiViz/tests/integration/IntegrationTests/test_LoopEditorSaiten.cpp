/**
 ****************************************************************************************
 * @file   test_LoopEditorSaiten.cpp
 * @brief  Saiteninstrumente, Stufe 23f: der Instrument-Editor zeigt die Saiten
 *         (docs/audio/Saiten_Konzept.md §3; Skizze gebilligt, Patrik S133: S-U2 a, S-U2b a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster; das Instrument liegt als Datei in einem
 * Wegwerf-Ordner. Das Menue der Noten faengt `setzeMenueBeobachterFuerTests`.
 * `LUMIVIZ_EDITOR_SAITEN_BILD=<datei.png>` legt ein Bild des Editors ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/StringSets.hpp"
#include "loop/StringRow.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDir>
#include <QLabel>
#include <QMenu>
#include <QTemporaryDir>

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

/// Ein Loop mit einem Muster „Mel" fuer dieses Instrument: ein Akkord E2 A2 D3 am Anfang,
/// ein C2 (auf keiner Saite greifbar), ein E3 auf der D-Saite (selbst gesetzt), ein E2 allein.
Loop probe(const QString& instrument)
{
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
    mel.instrument = instrument;
    mel.notes = {Note{0, 4, 40, 1.0, -1}, Note{0, 4, 45, 1.0, -1}, Note{0, 4, 50, 1.0, -1}, Note{4, 2, 36, 1.0, -1},
                 Note{8, 4, 52, 1.0, 2},  Note{12, 2, 40, 1.0, -1}};
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

int platzVon(const Pattern& muster, int schritt, int hoehe)
{
    for (std::size_t i = 0; i < muster.notes.size(); ++i)
        if (muster.notes[i].step == schritt && muster.notes[i].height == hoehe) return static_cast<int>(i);
    return -1;
}

}  // namespace

TEST_CASE("Loop Instrument Editor Saiten: String choice, die Nummern, Nadel, nicht greifbar, das Menue String")
{
    Anwendung anwendung;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    Instrument gitarre;
    gitarre.title = QStringLiteral("Nylon");
    gitarre.strings = StringSet{{40, 45, 50, 55, 59, 64}, 0, StringChoice::PerSound, 650.0};
    gitarre.layers[0].oscillation = Oscillation::String;
    const QString datei = QDir(ordner.path()).filePath(QStringLiteral("nylon.lvinst"));
    REQUIRE(saveInstrument(gitarre, datei));

    InstrumentEditor editor;  // nicht gezeigt: kein Fenster
    Loop loop = probe(datei);
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    NoteGrid* raster = editor.grid();
    auto* wahl = editor.findChild<QComboBox*>(QStringLiteral("instrumentStringChoice"));
    auto* hinweis = editor.findChild<QLabel*>(QStringLiteral("instrumentStringHint"));
    REQUIRE(wahl != nullptr);
    REQUIRE(hinweis != nullptr);

    // A und G: mit Saiten stehen String choice und die Hinweiszeile da
    CHECK_FALSE(wahl->isHidden());
    CHECK_FALSE(hinweis->isHidden());
    CHECK(wahl->currentText() == QStringLiteral("Per chord"));
    CHECK(raster->strings().count() == 6);

    // C: die Nummern — gezaehlt wie am Instrument, die hohe E-Saite ist 1 (S-U2b a)
    CHECK(NoteGrid::stringNumber(raster->strings(), 5) == 1);
    CHECK(NoteGrid::stringNumber(raster->strings(), 0) == 6);
    const Pattern& mel = *loop.findPattern(QStringLiteral("Mel"));
    std::vector<Handle> griffe = raster->grips();
    REQUIRE(griffe.size() == mel.notes.size());
    // der Akkord E2 A2 D3: drei leere Saiten 6, 5, 4
    CHECK(NoteGrid::stringNumber(raster->strings(), griffe[static_cast<std::size_t>(platzVon(mel, 0, 40))].stringIndex) == 6);
    CHECK(NoteGrid::stringNumber(raster->strings(), griffe[static_cast<std::size_t>(platzVon(mel, 0, 45))].stringIndex) == 5);
    // E: C2 liegt unter der tiefsten Saite — nicht greifbar
    CHECK_FALSE(griffe[static_cast<std::size_t>(platzVon(mel, 4, 36))].playable);
    // D: E3 auf der D-Saite (Stelle 2), selbst gesetzt: Saite 4, Bund 2
    const Handle gesetzt = griffe[static_cast<std::size_t>(platzVon(mel, 8, 52))];
    CHECK(gesetzt.playable);
    CHECK(gesetzt.stringIndex == 2);
    CHECK(gesetzt.fret == 2);

    // A: String choice stellt die Regel dieses Musters (mit Undo)
    wahl->setCurrentIndex(wahl->findData(static_cast<int>(StringChoice::Hand)));
    Q_EMIT wahl->activated(wahl->currentIndex());
    CHECK(loop.findPattern(QStringLiteral("Mel"))->stringChoice == StringChoice::Hand);
    CHECK(gemeldet.back() == QStringLiteral("Change string choice"));

    // F: das Menue String an der einzelnen E2 (Schritt 12)
    raster->resize(NoteGrid::kKeyboardWidth + 64 * NoteGrid::kStepWidth,
                   NoteGrid::kHeaderHeight + 20 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight);
    raster->showPitch(45);
    raster->mark({NotePlace{12, 40}});
    QStringList eintraege;
    bool autoGehakt = false;
    int gesperrt = 0;
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        auto* saite = menue.findChild<QMenu*>(QStringLiteral("instrumentStringMenu"));
        if (saite == nullptr) return nullptr;
        QAction* wahlE2 = nullptr;
        for (QAction* a : saite->actions())
        {
            eintraege << a->text();
            if (a->text().startsWith(QStringLiteral("Auto"))) autoGehakt = a->isChecked();
            if (!a->isEnabled()) ++gesperrt;
            if (a->text() == QString::fromUtf8("6 · E2")) wahlE2 = a;
        }
        return wahlE2;
    });
    const QPoint aufNote(raster->xFromStep(12) + 4, raster->yOfPitch(40) + NoteGrid::kRowHeight / 2);
    QContextMenuEvent rechts(QContextMenuEvent::Mouse, aufNote, raster->mapToGlobal(aufNote));
    QCoreApplication::sendEvent(raster, &rechts);
    lumi::ui::setzeMenueBeobachterFuerTests({});
    MESSAGE("Menue String: " << eintraege.join(QStringLiteral(" | ")).toStdString());
    REQUIRE(eintraege.size() == 7);
    CHECK(eintraege.front() == QStringLiteral("Auto (now 6)"));
    CHECK(autoGehakt);
    CHECK(eintraege[1] == QString::fromUtf8("1 · E4 (not playable)"));
    CHECK(gesperrt == 5);  // E2 geht nur auf der tiefen E-Saite
    // gewaehlt: Saite 6 — die Note traegt sie jetzt selbst
    const auto saiteDerE2 = [&] {
        const Pattern& jetzt = *loop.findPattern(QStringLiteral("Mel"));
        return jetzt.notes[static_cast<std::size_t>(platzVon(jetzt, 12, 40))].stringIndex;
    };
    CHECK(saiteDerE2() == 0);
    CHECK(gemeldet.back() == QStringLiteral("String 6"));
    // und zurueck auf Auto
    CHECK(raster->setString(-1));
    CHECK(saiteDerE2() == -1);

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_EDITOR_SAITEN_BILD"); !ziel.isEmpty())
    {
        InstrumentEditor gezeigt;
        REQUIRE(gezeigt.showState(probe(datei), QStringLiteral("Mel")));
        gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
        gezeigt.resize(1280, 520);
        gezeigt.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        QCoreApplication::processEvents();
        gezeigt.grid()->showPitch(46);
        QCoreApplication::processEvents();
        CHECK(gezeigt.grab().save(ziel));
    }
}

TEST_CASE("Loop Instrument Editor Saiten: ohne Saiten bleibt alles wie bisher — und die Zeile Tuning nennt die Saiten")
{
    Anwendung anwendung;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    Instrument klavier;
    klavier.title = QStringLiteral("Keys");
    const QString datei = QDir(ordner.path()).filePath(QStringLiteral("keys.lvinst"));
    REQUIRE(saveInstrument(klavier, datei));

    InstrumentEditor editor;
    REQUIRE(editor.showState(probe(datei), QStringLiteral("Mel")));
    CHECK(editor.findChild<QComboBox*>(QStringLiteral("instrumentStringChoice"))->isHidden());
    CHECK(editor.findChild<QLabel*>(QStringLiteral("instrumentStringHint"))->isHidden());
    CHECK_FALSE(editor.grid()->strings().isStringInstrument());
    // im Menue kein String
    NoteGrid* raster = editor.grid();
    raster->resize(NoteGrid::kKeyboardWidth + 64 * NoteGrid::kStepWidth,
                   NoteGrid::kHeaderHeight + 20 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight);
    raster->showPitch(45);
    raster->mark({NotePlace{12, 40}});
    bool hatString = true;
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        hatString = menue.findChild<QMenu*>(QStringLiteral("instrumentStringMenu")) != nullptr;
        return nullptr;
    });
    const QPoint aufNote(raster->xFromStep(12) + 4, raster->yOfPitch(40) + NoteGrid::kRowHeight / 2);
    QContextMenuEvent rechts(QContextMenuEvent::Mouse, aufNote, raster->mapToGlobal(aufNote));
    QCoreApplication::sendEvent(raster, &rechts);
    lumi::ui::setzeMenueBeobachterFuerTests({});
    CHECK_FALSE(hatString);
    CHECK_FALSE(raster->setString(0));

    // die Zeile Tuning: jedes Feld nennt seine Nummer, die erste Saite der Liste ist die hoechste Nummer
    StringRow zeile;
    zeile.showState(StringSet{{40, 45, 50, 55, 59, 64}, 0, StringChoice::PerSound, 648.0});
    CHECK(zeile.findChild<ToneField*>(QStringLiteral("creatorString1"))->toolTip().startsWith(QStringLiteral("String 6")));
    CHECK(zeile.findChild<ToneField*>(QStringLiteral("creatorString6"))->toolTip().startsWith(QStringLiteral("String 1")));
}
