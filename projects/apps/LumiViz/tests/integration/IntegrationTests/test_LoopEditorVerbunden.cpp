/**
 ****************************************************************************************
 * @file   test_LoopEditorVerbunden.cpp
 * @brief  Tabs und Akkorde, Stufe 26d: Hammer-on, Pull-off, Slide und Bend im
 *         Instrument-Editor setzen und zeigen (docs/audio/Saiten_Konzept.md S-L3 a A–G,
 *         S-T5 a C, E; Skizzen gebilligt, Patrik S136/S137)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster; Menue und Dialog ueber die Bedienhilfe abgefangen.
 * Bedient wird ueber den Editor: die Aenderung kommt im Loop an. Die Vorlagen und die
 * Schrift der Hoehe ohne Qt-Anwendung. `LUMIVIZ_EDITOR_VERBUNDEN_BILD=<datei.png>` legt ein
 * Bild des Editors ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/BendCurve.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/StringSets.hpp"
#include "loop/Articulation.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QMenu>
#include <QMouseEvent>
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

Instrument gitarre()
{
    Instrument i;
    i.title = QStringLiteral("Steel");
    i.strings.openNote = {40, 45, 50, 55, 59, 64};
    i.layers[0].oscillation = Oscillation::String;
    return i;
}

/// „Mel": A3 auf 0, B3 auf 2, C4 auf 4, G3 auf 8 (alle zwei Schritte lang).
Loop probe(const QString& instrument)
{
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
    mel.instrument = instrument;
    mel.notes = {Note{0, 2, 57, 1.0, -1}, Note{2, 2, 59, 1.0, -1}, Note{4, 2, 60, 1.0, -1}, Note{8, 4, 55, 1.0, -1}};
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

int platzVon(const Pattern& m, int schritt)
{
    for (std::size_t i = 0; i < m.notes.size(); ++i)
        if (m.notes[i].step == schritt) return static_cast<int>(i);
    return -1;
}

/// Im Menue (und seinen Untermenues) die Aktion mit diesem Text.
QAction* finde(QMenu& menue, const QString& text)
{
    for (QAction* a : menue.actions())
    {
        if (a->text() == text) return a;
        if (a->menu() != nullptr)
            if (QAction* tiefer = finde(*a->menu(), text)) return tiefer;
    }
    return nullptr;
}

}  // namespace

TEST_CASE("Loop Editor Verbunden 26d: Vorlagen des Bends und die Schrift seiner Hoehe")
{
    CHECK(bendText(1.0) == QStringLiteral("½"));
    CHECK(bendText(2.0) == QStringLiteral("full"));
    CHECK(bendText(3.0) == QStringLiteral("1½"));
    CHECK(bendText(4.0) == QStringLiteral("2"));  // die Grenze nach S-L15 b
    CHECK(kBendSemitonesMax == 4.0);
    CHECK(bendText(0.5) == QStringLiteral("¼"));
    CHECK(bendText(2.5) == QStringLiteral("1¼"));
    CHECK(bendText(0.0) == QStringLiteral("0"));

    CHECK(bendTemplate(BendTemplate::None, 2.0).empty());
    CHECK(bendTemplate(BendTemplate::Bend, 2.0) == std::vector<BendPoint>{{0.0, 0.0}, {0.3, 2.0}});
    CHECK(bendTemplate(BendTemplate::BendRelease, 1.0) == std::vector<BendPoint>{{0.0, 0.0}, {0.3, 1.0}, {0.6, 1.0}, {0.9, 0.0}});
    CHECK(bendTemplate(BendTemplate::PreBend, 3.0) == std::vector<BendPoint>{{0.0, 3.0}});
    CHECK(bendTemplate(BendTemplate::PreBendRelease, 2.0) == std::vector<BendPoint>{{0.0, 2.0}, {0.5, 2.0}, {0.8, 0.0}});
    CHECK(bendTemplate(BendTemplate::Bend, 9.0) == std::vector<BendPoint>{{0.0, 0.0}, {0.3, kBendSemitonesMax}});  // die Grenze
    for (const BendTemplate art : {BendTemplate::None, BendTemplate::Bend, BendTemplate::BendRelease, BendTemplate::PreBend,
                                  BendTemplate::PreBendRelease})
        for (const double h : {1.0, 2.0, 3.0, 4.0}) CHECK(bendTemplateOf(bendTemplate(art, h)) == art);
    CHECK(bendTemplate(BendTemplate::Bend, 4.0) == std::vector<BendPoint>{{0.0, 0.0}, {0.3, 4.0}});
    CHECK_FALSE(bendTemplateOf({{0.0, 0.0}, {0.5, 1.0}, {1.0, 0.5}}).has_value());  // eine eigene Form
    CHECK(bendHeight({{0.0, 0.5}, {0.5, 2.5}}) == 2.5);
}

TEST_CASE("Loop Editor Verbunden 26d: ueber den Editor — Legato und Slide im Menue, Bend mit Vorlage, Hoehe, Edit bend...")
{
    Anwendung anwendung;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    const QString datei = QDir(ordner.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(gitarre(), datei));
    InstrumentEditor editor;
    Loop loop = probe(datei);
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    NoteGrid* raster = editor.grid();
    raster->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);
    raster->showPitch(58);
    const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };
    const auto rechtsklickAuf = [&](int schritt) {
        const Note& note = raster->pattern().notes[static_cast<std::size_t>(platzVon(raster->pattern(), schritt))];
        const QPoint ort(raster->xFromStep(schritt) + 6, raster->yOfPitch(note.height) + NoteGrid::kRowHeight / 2);
        raster->mark({NotePlace{note.step, note.height}});
        QContextMenuEvent rechts(QContextMenuEvent::Mouse, ort, raster->mapToGlobal(ort));
        QCoreApplication::sendEvent(raster, &rechts);
    };
    const auto waehle = [&](const QString& text) {
        lumi::ui::setzeMenueBeobachterFuerTests([text](QMenu& menue) -> QAction* { return finde(menue, text); });
    };

    // E: unter den vier Haken zwei neue — Legato und Slide
    QStringList haken;
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        for (QAction* a : menue.actions())
            if (a->isCheckable()) haken << a->text();
        return nullptr;
    });
    rechtsklickAuf(2);
    CHECK(haken == QStringList{QStringLiteral("Palm mute"), QStringLiteral("Let ring"), QStringLiteral("Tapping"),
                               QStringLiteral("Harmonic"), QStringLiteral("Legato (hammer-on / pull-off)"), QStringLiteral("Slide")});

    // B3 auf 2 per Legato von A3: ein Hammer-on — im Loop, und die Planung kennt die vorige Note
    waehle(QStringLiteral("Legato (hammer-on / pull-off)"));
    rechtsklickAuf(2);
    REQUIRE(!gemeldet.isEmpty());
    CHECK(gemeldet.back() == QStringLiteral("Legato (hammer-on / pull-off) on"));
    CHECK((mel().notes[static_cast<std::size_t>(platzVon(mel(), 2))].articulations & kLegato) != 0);
    CHECK(raster->grips()[static_cast<std::size_t>(platzVon(raster->pattern(), 2))].previous == platzVon(raster->pattern(), 0));
    // Slide schliesst Legato aus
    waehle(QStringLiteral("Slide"));
    rechtsklickAuf(2);
    const int b3 = platzVon(mel(), 2);
    CHECK((mel().notes[static_cast<std::size_t>(b3)].articulations & kSlide) != 0);
    CHECK((mel().notes[static_cast<std::size_t>(b3)].articulations & kLegato) == 0);
    // G3 auf 8 per Legato: ein Pull-off von der vorigen Note auf der G-Saite — das ist B3 (4. Bund);
    // C4 dazwischen liegt nach Per chord auf der H-Saite (1. Bund)
    waehle(QStringLiteral("Legato (hammer-on / pull-off)"));
    rechtsklickAuf(8);
    CHECK((mel().notes[static_cast<std::size_t>(platzVon(mel(), 8))].articulations & kLegato) != 0);
    CHECK(raster->grips()[static_cast<std::size_t>(platzVon(raster->pattern(), 8))].previous == platzVon(raster->pattern(), 2));
    CHECK_FALSE(raster->grips()[static_cast<std::size_t>(platzVon(raster->pattern(), 8))].connectionMissing);

    // F: Bend and release an A3, dann die Hoehe 1½, dann keiner
    waehle(QStringLiteral("Bend and release"));
    rechtsklickAuf(0);
    CHECK(gemeldet.back() == QStringLiteral("Bend: Bend and release"));
    CHECK(mel().notes[static_cast<std::size_t>(platzVon(mel(), 0))].bend == bendTemplate(BendTemplate::BendRelease, 2.0));
    waehle(QStringLiteral("Height 1½"));
    rechtsklickAuf(0);
    CHECK(mel().notes[static_cast<std::size_t>(platzVon(mel(), 0))].bend == bendTemplate(BendTemplate::BendRelease, 3.0));
    // das Menue zeigt, was gilt
    QStringList bendEintraege;
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        auto* bend = menue.findChild<QMenu*>(QStringLiteral("instrumentBendMenu"));
        REQUIRE(bend != nullptr);
        for (QAction* a : bend->actions())
            if (!a->isSeparator()) bendEintraege << a->text() + (a->isChecked() ? QStringLiteral(" [x]") : QString());
        return nullptr;
    });
    rechtsklickAuf(0);
    CHECK(bendEintraege == QStringList{QStringLiteral("None"), QStringLiteral("Bend"), QStringLiteral("Bend and release [x]"),
                                       QStringLiteral("Pre-bend"), QStringLiteral("Pre-bend and release"),
                                       QStringLiteral("Height ½"), QStringLiteral("Height full"),
                                       QStringLiteral("Height 1½ [x]"), QStringLiteral("Height 2"), QStringLiteral("Edit bend...")});
    // S-L15 b: die Hoehe 2 (zwei Ganztoene) ueber das Menue
    waehle(QStringLiteral("Height 2"));
    rechtsklickAuf(0);
    CHECK(gemeldet.back() == QStringLiteral("Bend: 2"));
    CHECK(mel().notes[static_cast<std::size_t>(platzVon(mel(), 0))].bend == bendTemplate(BendTemplate::BendRelease, 4.0));
    // „None" steht auch im Untermenue Voice (31g)
    lumi::ui::setzeMenueBeobachterFuerTests([](QMenu& menue) -> QAction* {
        return finde(*menue.findChild<QMenu*>(QStringLiteral("instrumentBendMenu")), QStringLiteral("None"));
    });
    rechtsklickAuf(0);
    CHECK(mel().notes[static_cast<std::size_t>(platzVon(mel(), 0))].bend.empty());
    CHECK(gemeldet.back() == QStringLiteral("No bend"));

    // G: Edit bend... — Pre-bend aus der Vorlage, dazu per Doppelklick ein Punkt in der Mitte
    waehle(QStringLiteral("Edit bend..."));
    bool gesehen = false;
    lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& dialog) {
        gesehen = dialog.objectName() == QStringLiteral("bendDialog");
        auto* kurve = dialog.findChild<BendCurve*>(QStringLiteral("bendCurve"));
        auto* vorlage = dialog.findChild<QComboBox*>(QStringLiteral("bendTemplate"));
        auto* hoehe = dialog.findChild<QComboBox*>(QStringLiteral("bendHeight"));
        REQUIRE(kurve != nullptr);
        REQUIRE(vorlage != nullptr);
        REQUIRE(hoehe != nullptr);
        CHECK(vorlage->currentText() == QStringLiteral("None"));  // ohne Bend
        CHECK(hoehe->currentText() == QStringLiteral("full"));
        REQUIRE(hoehe->count() == 4);  // bis 2 Ganztoene (S-L15 b)
        CHECK(hoehe->itemText(3) == QStringLiteral("2"));
        vorlage->setCurrentIndex(vorlage->findText(QStringLiteral("Pre-bend")));
        Q_EMIT vorlage->activated(vorlage->currentIndex());
        CHECK(kurve->points() == bendTemplate(BendTemplate::PreBend, 2.0));
        kurve->resize(400, 200);
        const QPointF mitte = kurve->placeOf({0.5, 1.0});
        QMouseEvent doppelt(QEvent::MouseButtonDblClick, mitte, kurve->mapToGlobal(mitte), Qt::LeftButton, Qt::LeftButton,
                            Qt::NoModifier);
        QCoreApplication::sendEvent(kurve, &doppelt);
        CHECK(kurve->points().size() == 2);
        CHECK(vorlage->currentIndex() == -1);  // eine eigene Form: keine Vorlage mehr
        return static_cast<int>(QDialog::Accepted);
    });
    rechtsklickAuf(0);
    lumi::ui::setzeDialogBeobachterFuerTests({});
    lumi::ui::setzeMenueBeobachterFuerTests({});
    CHECK(gesehen);
    const std::vector<BendPoint> gesetzt = mel().notes[static_cast<std::size_t>(platzVon(mel(), 0))].bend;
    REQUIRE(gesetzt.size() == 2);
    CHECK(gesetzt[0] == BendPoint{0.0, 2.0});
    CHECK(gesetzt[1].time == doctest::Approx(0.5).epsilon(0.02));
    CHECK(gesetzt[1].semitones == 1.0);
    CHECK(gemeldet.back() == QStringLiteral("Edit bend"));

    // in den Tab-Linien: ein Rechtsklick auf eine Zahl markiert ihre Note und oeffnet dasselbe Menue
    lumi::ui::setzeMenueBeobachterFuerTests([](QMenu& menue) -> QAction* {
        // die Vorlage „Bend" im Untermenue (das Untermenue selbst heisst auch so)
        auto* bend = menue.findChild<QMenu*>(QStringLiteral("instrumentBendMenu"));
        return bend != nullptr ? finde(*bend, QStringLiteral("Bend")) : nullptr;
    });
    raster->mark({});
    const int g3 = platzVon(raster->pattern(), 8);
    const QPoint zahl(raster->xFromStep(8) + 4, raster->tabLineY(raster->grips()[static_cast<std::size_t>(g3)].stringIndex));
    REQUIRE(raster->tabNoteAt(zahl) == g3);
    QContextMenuEvent rechts(QContextMenuEvent::Mouse, zahl, raster->mapToGlobal(zahl));
    QCoreApplication::sendEvent(raster, &rechts);
    lumi::ui::setzeMenueBeobachterFuerTests({});
    CHECK(mel().notes[static_cast<std::size_t>(platzVon(mel(), 8))].bend == bendTemplate(BendTemplate::Bend, 2.0));

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_EDITOR_VERBUNDEN_BILD"); !ziel.isEmpty())
    {
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1280, 820);
        editor.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        raster->showPitch(59);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(ziel));
    }
}
