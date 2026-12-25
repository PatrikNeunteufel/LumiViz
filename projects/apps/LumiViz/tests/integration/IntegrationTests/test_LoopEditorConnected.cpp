/**
 ****************************************************************************************
 * @file   test_LoopEditorConnected.cpp
 * @brief  Tabs and chords, stage 26d: setting and showing hammer-on, pull-off, slide and
 *         bend in the instrument editor (docs/audio/Saiten_Konzept.md S-L3 a A–G,
 *         S-T5 a C, E; sketches approved, Patrik S136/S137)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound and without a shown window; menu and dialog intercepted by the operation helper.
 * Operated through the editor: the change arrives in the loop. The templates and the
 * lettering of the height without a Qt application. `LUMIVIZ_EDITOR_CONNECTED_IMAGE=<datei.png>` stores an
 * image of the editor.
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

struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

Instrument guitar()
{
    Instrument i;
    i.title = QStringLiteral("Steel");
    i.strings.openNote = {40, 45, 50, 55, 59, 64};
    i.layers[0].oscillation = Oscillation::String;
    return i;
}

/// "Mel": A3 on 0, B3 on 2, C4 on 4, G3 on 8 (all two steps long).
Loop probe(const QString& instrument)
{
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.kind = PatternKind::Instrument;
    mel.instrument = instrument;
    mel.notes = {Note{0, 2, 57, 1.0, -1}, Note{2, 2, 59, 1.0, -1}, Note{4, 2, 60, 1.0, -1}, Note{8, 4, 55, 1.0, -1}};
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

int slotOf(const Pattern& m, int step)
{
    for (std::size_t i = 0; i < m.notes.size(); ++i)
        if (m.notes[i].step == step) return static_cast<int>(i);
    return -1;
}

/// The action with this text in the menu (and its submenus).
QAction* find(QMenu& menu, const QString& text)
{
    for (QAction* a : menu.actions())
    {
        if (a->text() == text) return a;
        if (a->menu() != nullptr)
            if (QAction* lower = find(*a->menu(), text)) return lower;
    }
    return nullptr;
}

}  // namespace

TEST_CASE("Loop editor connected 26d: templates of the bend and the font of its height")
{
    CHECK(bendText(1.0) == QStringLiteral("½"));
    CHECK(bendText(2.0) == QStringLiteral("full"));
    CHECK(bendText(3.0) == QStringLiteral("1½"));
    CHECK(bendText(4.0) == QStringLiteral("2"));  // the limit according to S-L15 b
    CHECK(kBendSemitonesMax == 4.0);
    CHECK(bendText(0.5) == QStringLiteral("¼"));
    CHECK(bendText(2.5) == QStringLiteral("1¼"));
    CHECK(bendText(0.0) == QStringLiteral("0"));

    CHECK(bendTemplate(BendTemplate::None, 2.0).empty());
    CHECK(bendTemplate(BendTemplate::Bend, 2.0) == std::vector<BendPoint>{{0.0, 0.0}, {0.3, 2.0}});
    CHECK(bendTemplate(BendTemplate::BendRelease, 1.0) == std::vector<BendPoint>{{0.0, 0.0}, {0.3, 1.0}, {0.6, 1.0}, {0.9, 0.0}});
    CHECK(bendTemplate(BendTemplate::PreBend, 3.0) == std::vector<BendPoint>{{0.0, 3.0}});
    CHECK(bendTemplate(BendTemplate::PreBendRelease, 2.0) == std::vector<BendPoint>{{0.0, 2.0}, {0.5, 2.0}, {0.8, 0.0}});
    CHECK(bendTemplate(BendTemplate::Bend, 9.0) == std::vector<BendPoint>{{0.0, 0.0}, {0.3, kBendSemitonesMax}});  // the limit
    for (const BendTemplate kind : {BendTemplate::None, BendTemplate::Bend, BendTemplate::BendRelease, BendTemplate::PreBend,
                                  BendTemplate::PreBendRelease})
        for (const double h : {1.0, 2.0, 3.0, 4.0}) CHECK(bendTemplateOf(bendTemplate(kind, h)) == kind);
    CHECK(bendTemplate(BendTemplate::Bend, 4.0) == std::vector<BendPoint>{{0.0, 0.0}, {0.3, 4.0}});
    CHECK_FALSE(bendTemplateOf({{0.0, 0.0}, {0.5, 1.0}, {1.0, 0.5}}).has_value());  // an own shape
    CHECK(bendHeight({{0.0, 0.5}, {0.5, 2.5}}) == 2.5);
}

TEST_CASE("Loop editor connected 26d: through the editor — Legato and Slide in the menu; Bend with template; height; Edit bend...")
{
    Application application;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString file = QDir(folder.path()).filePath(QStringLiteral("steel.lvinst"));
    REQUIRE(saveInstrument(guitar(), file));
    InstrumentEditor editor;
    Loop loop = probe(file);
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
        reported << what;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    NoteGrid* grid = editor.grid();
    grid->resize(NoteGrid::kKeyboardWidth + 32 * NoteGrid::kStepWidth, 600);
    grid->showPitch(58);
    const auto mel = [&]() -> const Pattern& { return *loop.findPattern(QStringLiteral("Mel")); };
    const auto rightClickOn = [&](int step) {
        const Note& note = grid->pattern().notes[static_cast<std::size_t>(slotOf(grid->pattern(), step))];
        const QPoint place(grid->xFromStep(step) + 6, grid->yOfPitch(note.height) + NoteGrid::kRowHeight / 2);
        grid->mark({NotePlace{note.step, note.height}});
        QContextMenuEvent right(QContextMenuEvent::Mouse, place, grid->mapToGlobal(place));
        QCoreApplication::sendEvent(grid, &right);
    };
    const auto select = [&](const QString& text) {
        lumi::ui::setMenuObserverForTests([text](QMenu& menu) -> QAction* { return find(menu, text); });
    };

    // E: two new ones below the four check boxes — Legato and Slide
    QStringList checkBox;
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        for (QAction* a : menu.actions())
            if (a->isCheckable()) checkBox << a->text();
        return nullptr;
    });
    rightClickOn(2);
    CHECK(checkBox == QStringList{QStringLiteral("Palm mute"), QStringLiteral("Let ring"), QStringLiteral("Tapping"),
                               QStringLiteral("Harmonic"), QStringLiteral("Legato (hammer-on / pull-off)"), QStringLiteral("Slide")});

    // B3 on 2 by legato from A3: a hammer-on — in the loop, and the planning knows the previous note
    select(QStringLiteral("Legato (hammer-on / pull-off)"));
    rightClickOn(2);
    REQUIRE(!reported.isEmpty());
    CHECK(reported.back() == QStringLiteral("Legato (hammer-on / pull-off) on"));
    CHECK((mel().notes[static_cast<std::size_t>(slotOf(mel(), 2))].articulations & kLegato) != 0);
    CHECK(grid->grips()[static_cast<std::size_t>(slotOf(grid->pattern(), 2))].previous == slotOf(grid->pattern(), 0));
    // Slide excludes Legato
    select(QStringLiteral("Slide"));
    rightClickOn(2);
    const int b3 = slotOf(mel(), 2);
    CHECK((mel().notes[static_cast<std::size_t>(b3)].articulations & kSlide) != 0);
    CHECK((mel().notes[static_cast<std::size_t>(b3)].articulations & kLegato) == 0);
    // G3 on 8 by legato: a pull-off from the previous note on the G string — that is B3 (4th fret);
    // C4 in between lies on the B string (1st fret) according to Per chord
    select(QStringLiteral("Legato (hammer-on / pull-off)"));
    rightClickOn(8);
    CHECK((mel().notes[static_cast<std::size_t>(slotOf(mel(), 8))].articulations & kLegato) != 0);
    CHECK(grid->grips()[static_cast<std::size_t>(slotOf(grid->pattern(), 8))].previous == slotOf(grid->pattern(), 2));
    CHECK_FALSE(grid->grips()[static_cast<std::size_t>(slotOf(grid->pattern(), 8))].connectionMissing);

    // F: Bend and release on A3, then the height 1½, then none
    select(QStringLiteral("Bend and release"));
    rightClickOn(0);
    CHECK(reported.back() == QStringLiteral("Bend: Bend and release"));
    CHECK(mel().notes[static_cast<std::size_t>(slotOf(mel(), 0))].bend == bendTemplate(BendTemplate::BendRelease, 2.0));
    select(QStringLiteral("Height 1½"));
    rightClickOn(0);
    CHECK(mel().notes[static_cast<std::size_t>(slotOf(mel(), 0))].bend == bendTemplate(BendTemplate::BendRelease, 3.0));
    // the menu shows what applies
    QStringList bendEntries;
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        auto* bend = menu.findChild<QMenu*>(QStringLiteral("instrumentBendMenu"));
        REQUIRE(bend != nullptr);
        for (QAction* a : bend->actions())
            if (!a->isSeparator()) bendEntries << a->text() + (a->isChecked() ? QStringLiteral(" [x]") : QString());
        return nullptr;
    });
    rightClickOn(0);
    CHECK(bendEntries == QStringList{QStringLiteral("None"), QStringLiteral("Bend"), QStringLiteral("Bend and release [x]"),
                                       QStringLiteral("Pre-bend"), QStringLiteral("Pre-bend and release"),
                                       QStringLiteral("Height ½"), QStringLiteral("Height full"),
                                       QStringLiteral("Height 1½ [x]"), QStringLiteral("Height 2"), QStringLiteral("Edit bend...")});
    // S-L15 b: the height 2 (two whole tones) through the menu
    select(QStringLiteral("Height 2"));
    rightClickOn(0);
    CHECK(reported.back() == QStringLiteral("Bend: 2"));
    CHECK(mel().notes[static_cast<std::size_t>(slotOf(mel(), 0))].bend == bendTemplate(BendTemplate::BendRelease, 4.0));
    // "None" is also in the submenu Voice (31g)
    lumi::ui::setMenuObserverForTests([](QMenu& menu) -> QAction* {
        return find(*menu.findChild<QMenu*>(QStringLiteral("instrumentBendMenu")), QStringLiteral("None"));
    });
    rightClickOn(0);
    CHECK(mel().notes[static_cast<std::size_t>(slotOf(mel(), 0))].bend.empty());
    CHECK(reported.back() == QStringLiteral("No bend"));

    // G: Edit bend... — Pre-bend from the template, plus a point in the middle by double click
    select(QStringLiteral("Edit bend..."));
    bool seen = false;
    lumi::ui::setDialogObserverForTests([&](QDialog& dialog) {
        seen = dialog.objectName() == QStringLiteral("bendDialog");
        auto* curve = dialog.findChild<BendCurve*>(QStringLiteral("bendCurve"));
        auto* templateValue = dialog.findChild<QComboBox*>(QStringLiteral("bendTemplate"));
        auto* height = dialog.findChild<QComboBox*>(QStringLiteral("bendHeight"));
        REQUIRE(curve != nullptr);
        REQUIRE(templateValue != nullptr);
        REQUIRE(height != nullptr);
        CHECK(templateValue->currentText() == QStringLiteral("None"));  // without a bend
        CHECK(height->currentText() == QStringLiteral("full"));
        REQUIRE(height->count() == 4);  // up to 2 whole tones (S-L15 b)
        CHECK(height->itemText(3) == QStringLiteral("2"));
        templateValue->setCurrentIndex(templateValue->findText(QStringLiteral("Pre-bend")));
        Q_EMIT templateValue->activated(templateValue->currentIndex());
        CHECK(curve->points() == bendTemplate(BendTemplate::PreBend, 2.0));
        curve->resize(400, 200);
        const QPointF center = curve->placeOf({0.5, 1.0});
        QMouseEvent doubled(QEvent::MouseButtonDblClick, center, curve->mapToGlobal(center), Qt::LeftButton, Qt::LeftButton,
                            Qt::NoModifier);
        QCoreApplication::sendEvent(curve, &doubled);
        CHECK(curve->points().size() == 2);
        CHECK(templateValue->currentIndex() == -1);  // an own shape: no longer a template
        return static_cast<int>(QDialog::Accepted);
    });
    rightClickOn(0);
    lumi::ui::setDialogObserverForTests({});
    lumi::ui::setMenuObserverForTests({});
    CHECK(seen);
    const std::vector<BendPoint> isSet = mel().notes[static_cast<std::size_t>(slotOf(mel(), 0))].bend;
    REQUIRE(isSet.size() == 2);
    CHECK(isSet[0] == BendPoint{0.0, 2.0});
    CHECK(isSet[1].time == doctest::Approx(0.5).epsilon(0.02));
    CHECK(isSet[1].semitones == 1.0);
    CHECK(reported.back() == QStringLiteral("Edit bend"));

    // in the tab lines: a right click on a number marks its note and opens the same menu
    lumi::ui::setMenuObserverForTests([](QMenu& menu) -> QAction* {
        // the template "Bend" in the submenu (the submenu itself has that name too)
        auto* bend = menu.findChild<QMenu*>(QStringLiteral("instrumentBendMenu"));
        return bend != nullptr ? find(*bend, QStringLiteral("Bend")) : nullptr;
    });
    grid->mark({});
    const int g3 = slotOf(grid->pattern(), 8);
    const QPoint number(grid->xFromStep(8) + 4, grid->tabLineY(grid->grips()[static_cast<std::size_t>(g3)].stringIndex));
    REQUIRE(grid->tabNoteAt(number) == g3);
    QContextMenuEvent right(QContextMenuEvent::Mouse, number, grid->mapToGlobal(number));
    QCoreApplication::sendEvent(grid, &right);
    lumi::ui::setMenuObserverForTests({});
    CHECK(mel().notes[static_cast<std::size_t>(slotOf(mel(), 8))].bend == bendTemplate(BendTemplate::Bend, 2.0));

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_CONNECTED_IMAGE"); !target.isEmpty())
    {
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1280, 820);
        editor.show();  // the layout is only settled after showing; nothing appears on the screen
        grid->showPitch(59);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(target));
    }
}
