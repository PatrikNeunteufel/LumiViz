/**
 ****************************************************************************************
 * @file   test_LoopEditorVoices.cpp
 * @brief  Loop, 31g: the voices in the instrument editor (docs/audio/Spielweisen_Konzept.md
 *         HD2 a; sketch approved, Patrik S304)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without sound and without a shown window. `LUMIVIZ_EDITOR_VOICES_IMAGE=<datei.png>` stores three
 * images: four voices with one hidden, ten voices (`_viele`), a pattern without
 * voices (`_ohne`).
 *
 * - The rules without a window: count, names, colors, creating, naming, removing.
 * - Through the editor as in the program: the check box *Voices*, the row, the menu of a voice, the
 *   submenu *Voice* at the note; one step for undo per change, arrived in the loop.
 * - Hidden notes cannot be hit, marked or overwritten.
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/widgets/OperationHelp.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/Voices.hpp"
#include "loop/VoiceRow.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QImage>
#include <QInputDialog>
#include <QMenu>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QToolButton>

#include <set>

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

Note note(int step, int height, int voice, double loudness = 1.0)
{
    Note n{step, 2, height, loudness};
    n.voice = voice;
    return n;
}

/// A loop with a pattern "Mel"; without an instrument file.
Loop probe(std::vector<Note> notes, const QStringList& voices)
{
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.kind = PatternKind::Instrument;
    mel.notes = std::move(notes);
    mel.voices = voices;
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

void mouse(QWidget* target, QEvent::Type kind, QPoint place, Qt::MouseButtons pressed, Qt::KeyboardModifiers keys = Qt::NoModifier)
{
    const Qt::MouseButton button = kind == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent e(kind, place, target->mapToGlobal(place), button, pressed, keys);
    QCoreApplication::sendEvent(target, &e);
}

void click(QWidget* target, QPoint place)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::NoButton);
}

/// The center of the step at this pitch.
QPoint position(NoteGrid* grid, int step, int height)
{
    return {grid->xFromStep(step) + grid->stepWidth() / 2, grid->yOfPitch(height) + grid->rowHeight() / 2};
}

/// Select the entry with this text in the menu (or the submenu with this name); it also records all entries.
void selectInMenu(const QString& submenu, const QString& text, QStringList* all = nullptr)
{
    lumi::ui::setMenuObserverForTests([=](QMenu& menu) -> QAction* {
        QMenu* where = submenu.isEmpty() ? &menu : menu.findChild<QMenu*>(submenu);
        REQUIRE(where != nullptr);
        QAction* choice = nullptr;
        for (QAction* a : where->actions())
        {
            if (a->isSeparator()) continue;
            if (all != nullptr) *all << a->text() + (a->isChecked() ? QStringLiteral(" [x]") : QString());
            if (a->text() == text) choice = a;
        }
        return choice;
    });
}

void rightClick(QWidget* target, QPoint place)
{
    QContextMenuEvent e(QContextMenuEvent::Mouse, place, target->mapToGlobal(place));
    QCoreApplication::sendEvent(target, &e);
    lumi::ui::setMenuObserverForTests({});
}

void voiceMenu(VoiceRow* row, int nr, const QString& text, QStringList* all = nullptr)
{
    selectInMenu({}, text, all);
    REQUIRE(row->button(nr) != nullptr);
    Q_EMIT row->button(nr)->customContextMenuRequested(QPoint(3, 3));
    lumi::ui::setMenuObserverForTests({});
}

void answer(const QString& name)
{
    lumi::ui::setDialogObserverForTests([name](QDialog& d) {
        auto* field = qobject_cast<QInputDialog*>(&d);
        REQUIRE(field != nullptr);
        field->setTextValue(name);
        return static_cast<int>(QDialog::Accepted);
    });
}

}  // namespace

TEST_SUITE("LoopEditorVoices")
{
    TEST_CASE("Loop editor voices 31g: number; names; colors; remove")
    {
        Pattern m;
        CHECK(voiceCount(m) == 0);
        CHECK(voiceName(m, 0) == QStringLiteral("No voice"));
        m.voices = {QStringLiteral("Left")};
        m.notes = {note(0, 40, 1), note(2, 60, 3), note(4, 62, 0)};
        CHECK(voiceCount(m) == 3);  // a note carries more than has been named
        CHECK(voiceName(m, 1) == QStringLiteral("Left"));
        CHECK(voiceName(m, 3) == QStringLiteral("Voice 3"));

        CHECK(createVoice(m, QStringLiteral("Tenor")) == 4);
        CHECK(m.voices == QStringList{QStringLiteral("Left"), QString(), QString(), QStringLiteral("Tenor")});
        CHECK(renameVoice(m, 3, QStringLiteral("Right")));
        CHECK_FALSE(renameVoice(m, 5, QStringLiteral("x")));

        // removing: the notes are left without a voice, the higher ones move up
        CHECK(removeVoice(m, 1));
        CHECK(m.notes.size() == 3);
        CHECK(m.notes[0].voice == 0);
        CHECK(m.notes[1].voice == 2);
        CHECK(voiceName(m, 2) == QStringLiteral("Right"));
        CHECK_FALSE(removeVoice(m, 9));

        // eight colors, after that the same ones with stripes; none is the red of the notes that cannot be played
        std::set<QRgb> colors;
        for (int nr = 1; nr <= kVoiceColors; ++nr) colors.insert(voiceColor(nr).rgb());
        CHECK(colors.size() == static_cast<std::size_t>(kVoiceColors));
        CHECK(colors.count(QColor(226, 75, 74).rgb()) == 0);
        CHECK(colors.count(voiceColor(0).rgb()) == 0);
        CHECK(voiceColor(9) == voiceColor(1));
        CHECK_FALSE(voiceWithStrip(8));
        CHECK(voiceWithStrip(9));

        // there are no more than sixteen
        while (voiceCount(m) < kVoicesMax) REQUIRE(createVoice(m, QString()) > 0);
        CHECK(createVoice(m, QStringLiteral("zu viel")) == 0);
    }

    TEST_CASE("Loop editor voices 31g: row and view and notes through the editor")
    {
        Application application;
        const Loop loop = probe({note(0, 60, 1), note(4, 64, 2), note(8, 67, 0)}, {QStringLiteral("Right hand"), QStringLiteral("Left hand")});
        InstrumentEditor editor;
        std::vector<QString> reported;
        Loop mostRecent = loop;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
            reported.push_back(what);
            mostRecent = fresh;
            editor.setLoop(fresh);  // like the loop panel
        });
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1200, 760);
        editor.show();
        QCoreApplication::processEvents();
        NoteGrid* grid = editor.grid();
        grid->showPitch(64);
        VoiceRow* row = editor.voiceRow();
        const auto notes = [&]() -> const std::vector<Note>& { return mostRecent.pattern.front().notes; };

        // the pattern carries voices: the check box is on, the first is selected, notes without a voice have their field
        CHECK(editor.voicesCheckBox()->isChecked());
        CHECK_FALSE(row->isHidden());
        CHECK(row->numbers() == std::vector<int>{1, 2, 0});
        CHECK(row->button(1)->text() == QStringLiteral("1 Right hand"));
        CHECK(grid->activeVoice() == 1);

        // a new note gets the selected voice
        row->button(2)->click();
        CHECK(grid->activeVoice() == 2);
        click(grid, position(grid, 12, 65));
        REQUIRE(notes().size() == 4);
        CHECK(notes()[3].voice == 2);

        // hiding: nothing changes at the pattern, the note cannot be hit and cannot be marked
        const std::size_t previous = reported.size();
        row->eye(2)->click();
        CHECK(reported.size() == previous);
        CHECK(grid->covered(notes()[1]));
        CHECK(grid->activeVoice() == 0);  // no new note goes into a hidden voice
        grid->markAll();
        CHECK(grid->marked().size() == 2);
        // a click on the outline sets nothing and says why
        click(grid, position(grid, 4, 64));
        CHECK(notes().size() == 4);
        CHECK(reported.size() == previous);
        CHECK(grid->message().contains(QStringLiteral("hidden")));
        // nor can it be replaced through another note: 60 on step 0 to 64 on step 4
        grid->mark({{0, 60}});
        CHECK_FALSE(grid->shift(4, 4));
        CHECK(mostRecent.pattern.front().notes.size() == 4);
        CHECK(reported.size() == previous);

        // the menu of a voice
        QStringList entries;
        voiceMenu(row, 1, QStringLiteral("Show only this voice"), &entries);
        CHECK(entries == QStringList{QStringLiteral("Select its notes"), QStringLiteral("Show only this voice"),
                                       QStringLiteral("Show all voices"), QStringLiteral("Rename..."),
                                       QStringLiteral("Remove voice (its notes stay)")});
        CHECK(grid->covered(notes()[2]));
        CHECK_FALSE(grid->covered(notes()[0]));
        voiceMenu(row, 1, QStringLiteral("Show all voices"));
        CHECK_FALSE(grid->covered(notes()[2]));
        voiceMenu(row, 2, QStringLiteral("Select its notes"));
        CHECK(grid->marked().size() == 2);

        // Right click on one of the marked notes: Voice > ... for all at once
        entries.clear();
        selectInMenu(QStringLiteral("instrumentVoiceMenu"), QStringLiteral("1 Right hand"), &entries);
        rightClick(grid, position(grid, 4, 64));
        CHECK(entries == QStringList{QStringLiteral("None"), QStringLiteral("1 Right hand"), QStringLiteral("2 Left hand [x]"),
                                       QStringLiteral("New voice...")});
        CHECK(reported.back() == QStringLiteral("Voice: Right hand"));
        CHECK(reported.size() == previous + 1);
        CHECK(notes()[1].voice == 1);
        CHECK(notes()[3].voice == 1);
        // a voice without notes stays
        CHECK(row->numbers() == std::vector<int>{1, 2, 0});

        // New voice... at the note: creating and assigning in one step, the name goes into the loop
        grid->mark({{8, 67}});
        answer(QStringLiteral("Solo & more"));
        selectInMenu(QStringLiteral("instrumentVoiceMenu"), QStringLiteral("New voice..."));
        rightClick(grid, position(grid, 8, 67));
        lumi::ui::setDialogObserverForTests({});
        CHECK(reported.size() == previous + 2);
        CHECK(mostRecent.pattern.front().voices.value(2) == QStringLiteral("Solo & more"));
        CHECK(notes()[2].voice == 3);
        CHECK(grid->activeVoice() == 3);
        CHECK(row->numbers() == std::vector<int>{1, 2, 3});  // no note without a voice any more

        // renaming and removing
        answer(QStringLiteral("Bass"));
        voiceMenu(row, 2, QStringLiteral("Rename..."));
        lumi::ui::setDialogObserverForTests({});
        CHECK(mostRecent.pattern.front().voices.value(1) == QStringLiteral("Bass"));
        voiceMenu(row, 1, QStringLiteral("Remove voice (its notes stay)"));
        CHECK(notes().size() == 4);
        CHECK(notes()[0].voice == 0);
        CHECK(notes()[2].voice == 2);
        CHECK(grid->activeVoice() == 2);
        CHECK(mostRecent.pattern.front().voices == QStringList{QStringLiteral("Bass"), QStringLiteral("Solo & more")});

        // check box off: everything can be grabbed as without voices, new notes without a voice
        row->eye(2)->click();
        editor.voicesCheckBox()->setChecked(false);
        CHECK(row->isHidden());
        CHECK_FALSE(grid->covered(notes()[2]));
        click(grid, position(grid, 14, 62));
        REQUIRE(notes().size() == 5);
        CHECK(notes().back().voice == 0);
    }

    TEST_CASE("Loop editor voices 31g: without voices; + Voice and back through Undo")
    {
        Application application;
        const Loop loop = probe({note(0, 60, 0)}, {});
        InstrumentEditor editor;
        Loop mostRecent = loop;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString&) {
            mostRecent = fresh;
            editor.setLoop(fresh);
        });
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        CHECK_FALSE(editor.voicesCheckBox()->isChecked());
        CHECK(editor.voiceRow()->isHidden());
        CHECK(editor.voiceRow()->numbers().empty());

        editor.voicesCheckBox()->setChecked(true);
        CHECK_FALSE(editor.voiceRow()->isHidden());
        editor.voiceRow()->fresh()->click();
        CHECK(mostRecent.pattern.front().voices == QStringList{QStringLiteral("Voice 1")});
        CHECK(editor.grid()->activeVoice() == 1);
        // hide the note without a voice, then take the voice back: it is visible again
        editor.voiceRow()->eye(0)->click();
        CHECK(editor.grid()->covered(loop.pattern.front().notes.front()));
        editor.setLoop(loop);
        CHECK(editor.voiceRow()->numbers().empty());
        CHECK_FALSE(editor.grid()->covered(loop.pattern.front().notes.front()));
        CHECK(editor.grid()->activeVoice() == 0);

        // up to sixteen; from seven fields on only the number
        for (int i = 0; i < kVoicesMax; ++i) editor.voiceRow()->fresh()->click();
        CHECK(mostRecent.pattern.front().voices.size() == kVoicesMax);
        CHECK_FALSE(editor.voiceRow()->fresh()->isEnabled());
        CHECK(editor.voiceRow()->button(12)->text() == QStringLiteral("12"));
        CHECK(editor.voiceRow()->button(12)->toolTip().contains(QStringLiteral("Voice 12")));
    }

    TEST_CASE("Loop editor voices 31g: voices at the same step share the bar in Note vol.")
    {
        Application application;
        InstrumentEditor editor;
        REQUIRE(editor.showState(probe({note(4, 60, 1), note(4, 64, 2)}, {}), QStringLiteral("Mel")));
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1200, 760);
        editor.show();
        QCoreApplication::processEvents();
        NoteGrid* grid = editor.grid();
        const QPixmap image = grid->grab();
        const QImage points = image.toImage();
        const auto color = [&](int x) {
            const double density = image.devicePixelRatio();
            return points.pixelColor(static_cast<int>(x * density), static_cast<int>((grid->height() - 12) * density));
        };
        const int width = grid->stepWidth() - 5;
        REQUIRE(width >= 6);
        const int left = grid->xFromStep(4) + 2;
        const QColor first = color(left + 1);
        const QColor second = color(left + width - 2);
        CHECK(first.blue() > first.red());    // voice 1: blue
        CHECK(second.red() > second.blue());  // voice 2: orange
    }

    TEST_CASE("Loop editor voices 31g: images of the editor")
    {
        const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_VOICES_IMAGE");
        if (target.isEmpty()) return;
        Application application;
        const auto image = [&](const Loop& loop, const QString& extra, int covered) {
            InstrumentEditor editor;
            REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
            editor.setAttribute(Qt::WA_DontShowOnScreen);
            editor.resize(1280, 760);
            editor.show();
            QCoreApplication::processEvents();
            editor.grid()->showPitch(62);
            if (covered > 0) editor.grid()->setVoiceVisible(covered, false);
            QCoreApplication::processEvents();
            QString file = target;
            file.insert(file.lastIndexOf(QLatin1Char('.')), extra);
            CHECK(editor.grab().save(file));
        };
        std::vector<Note> four;
        for (int s = 0; s < 16; s += 2)
        {
            const double loudness = 0.3 + 0.1 * (s / 2);
            four.push_back(note(s, 70 + (s / 2) % 3, 1, loudness));
            four.push_back(note(s, 65 - (s / 2) % 2, 2, loudness));
            four.push_back(note(s, 60 + (s / 2) % 2, 3, loudness));
            four.push_back(note(s, 55, s < 8 ? 4 : 0, loudness));
        }
        const QStringList names{QStringLiteral("Solo"), QStringLiteral("Piano right"), QStringLiteral("Piano left"), QStringLiteral("Bass")};
        image(probe(four, names), QString(), 3);
        std::vector<Note> ten;
        for (int nr = 1; nr <= 10; ++nr) ten.push_back(note(nr, 56 + nr, nr, nr % 2 == 0 ? 0.4 : 1.0));
        image(probe(ten, {}), QStringLiteral("_viele"), 0);
        image(probe({note(0, 60, 0), note(4, 64, 0, 0.4)}, {}), QStringLiteral("_ohne"), 0);
    }
}
