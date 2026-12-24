/**
 ****************************************************************************************
 * @file   test_LoopEditorStimmen.cpp
 * @brief  Loop, 31g: die Stimmen im Instrument-Editor (docs/audio/Spielweisen_Konzept.md
 *         HD2 a; Skizze gebilligt, Patrik S304)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster. `LUMIVIZ_EDITOR_STIMMEN_BILD=<datei.png>` legt drei
 * Bilder ab: vier Stimmen mit einer ausgeblendeten, zehn Stimmen (`_viele`), ein Muster ohne
 * Stimmen (`_ohne`).
 *
 * - Die Regeln ohne Fenster: Zahl, Namen, Farben, anlegen, benennen, entfernen.
 * - Durch den Editor wie im Programm: der Haken *Voices*, die Zeile, das Menue einer Stimme, das
 *   Untermenue *Voice* an der Note; je Aenderung ein Schritt fuer Undo, im Loop angekommen.
 * - Ausgeblendete Noten lassen sich nicht treffen, markieren oder ueberschreiben.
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

/// Ein Loop mit einem Muster „Mel"; ohne Instrument-Datei.
Loop probe(std::vector<Note> notes, const QStringList& voices)
{
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
    mel.notes = std::move(notes);
    mel.voices = voices;
    loop.pattern = {mel};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

void mouse(QWidget* target, QEvent::Type art, QPoint place, Qt::MouseButtons pressed, Qt::KeyboardModifiers keys = Qt::NoModifier)
{
    const Qt::MouseButton button = art == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent e(art, place, target->mapToGlobal(place), button, pressed, keys);
    QCoreApplication::sendEvent(target, &e);
}

void click(QWidget* target, QPoint place)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::NoButton);
}

/// Die Mitte des Schritts auf dieser Tonhoehe.
QPoint position(NoteGrid* grid, int step, int height)
{
    return {grid->xFromStep(step) + grid->stepWidth() / 2, grid->yOfPitch(height) + grid->rowHeight() / 2};
}

/// Im Menue (oder dem Untermenue mit diesem Namen) den Eintrag mit diesem Text waehlen; er schreibt alle Eintraege mit.
void selectInMenu(const QString& submenu, const QString& text, QStringList* all = nullptr)
{
    lumi::ui::setMenuObserverForTests([=](QMenu& menu) -> QAction* {
        QMenu* wo = submenu.isEmpty() ? &menu : menu.findChild<QMenu*>(submenu);
        REQUIRE(wo != nullptr);
        QAction* choice = nullptr;
        for (QAction* a : wo->actions())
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
        CHECK(voiceCount(m) == 3);  // eine Note traegt mehr, als benannt ist
        CHECK(voiceName(m, 1) == QStringLiteral("Left"));
        CHECK(voiceName(m, 3) == QStringLiteral("Voice 3"));

        CHECK(createVoice(m, QStringLiteral("Tenor")) == 4);
        CHECK(m.voices == QStringList{QStringLiteral("Left"), QString(), QString(), QStringLiteral("Tenor")});
        CHECK(renameVoice(m, 3, QStringLiteral("Right")));
        CHECK_FALSE(renameVoice(m, 5, QStringLiteral("x")));

        // entfernen: die Noten bleiben ohne Stimme, die hoeheren ruecken nach
        CHECK(removeVoice(m, 1));
        CHECK(m.notes.size() == 3);
        CHECK(m.notes[0].voice == 0);
        CHECK(m.notes[1].voice == 2);
        CHECK(voiceName(m, 2) == QStringLiteral("Right"));
        CHECK_FALSE(removeVoice(m, 9));

        // acht Farben, danach dieselben mit Streifen; keine ist das Rot der nicht spielbaren Noten
        std::set<QRgb> colors;
        for (int nr = 1; nr <= kVoiceColors; ++nr) colors.insert(voiceColor(nr).rgb());
        CHECK(colors.size() == static_cast<std::size_t>(kVoiceColors));
        CHECK(colors.count(QColor(226, 75, 74).rgb()) == 0);
        CHECK(colors.count(voiceColor(0).rgb()) == 0);
        CHECK(voiceColor(9) == voiceColor(1));
        CHECK_FALSE(voiceWithStrip(8));
        CHECK(voiceWithStrip(9));

        // mehr als sechzehn gibt es nicht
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
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
            reported.push_back(was);
            mostRecent = fresh;
            editor.setLoop(fresh);  // wie das Loop-Panel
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

        // das Muster traegt Stimmen: der Haken ist an, die erste ist gewaehlt, Noten ohne Stimme haben ihr Feld
        CHECK(editor.voicesCheckBox()->isChecked());
        CHECK_FALSE(row->isHidden());
        CHECK(row->numbers() == std::vector<int>{1, 2, 0});
        CHECK(row->button(1)->text() == QStringLiteral("1 Right hand"));
        CHECK(grid->activeVoice() == 1);

        // eine neue Note bekommt die gewaehlte Stimme
        row->button(2)->click();
        CHECK(grid->activeVoice() == 2);
        click(grid, position(grid, 12, 65));
        REQUIRE(notes().size() == 4);
        CHECK(notes()[3].voice == 2);

        // ausblenden: nichts am Muster aendert sich, die Note ist nicht zu treffen und nicht zu markieren
        const std::size_t previous = reported.size();
        row->eye(2)->click();
        CHECK(reported.size() == previous);
        CHECK(grid->covered(notes()[1]));
        CHECK(grid->activeVoice() == 0);  // in eine ausgeblendete Stimme kommt keine neue Note
        grid->markAll();
        CHECK(grid->marked().size() == 2);
        // ein Klick auf den Umriss setzt nichts und sagt, warum
        click(grid, position(grid, 4, 64));
        CHECK(notes().size() == 4);
        CHECK(reported.size() == previous);
        CHECK(grid->message().contains(QStringLiteral("hidden")));
        // auch ueber eine andere Note laesst sie sich nicht ersetzen: 60 auf Schritt 0 nach 64 auf Schritt 4
        grid->mark({{0, 60}});
        CHECK_FALSE(grid->shift(4, 4));
        CHECK(mostRecent.pattern.front().notes.size() == 4);
        CHECK(reported.size() == previous);

        // das Menue einer Stimme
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

        // Rechtsklick auf eine der markierten Noten: Voice > ... fuer alle zugleich
        entries.clear();
        selectInMenu(QStringLiteral("instrumentVoiceMenu"), QStringLiteral("1 Right hand"), &entries);
        rightClick(grid, position(grid, 4, 64));
        CHECK(entries == QStringList{QStringLiteral("None"), QStringLiteral("1 Right hand"), QStringLiteral("2 Left hand [x]"),
                                       QStringLiteral("New voice...")});
        CHECK(reported.back() == QStringLiteral("Voice: Right hand"));
        CHECK(reported.size() == previous + 1);
        CHECK(notes()[1].voice == 1);
        CHECK(notes()[3].voice == 1);
        // eine Stimme ohne Noten bleibt
        CHECK(row->numbers() == std::vector<int>{1, 2, 0});

        // New voice... an der Note: anlegen und zuweisen in einem Schritt, der Name kommt in den Loop
        grid->mark({{8, 67}});
        answer(QStringLiteral("Solo & more"));
        selectInMenu(QStringLiteral("instrumentVoiceMenu"), QStringLiteral("New voice..."));
        rightClick(grid, position(grid, 8, 67));
        lumi::ui::setDialogObserverForTests({});
        CHECK(reported.size() == previous + 2);
        CHECK(mostRecent.pattern.front().voices.value(2) == QStringLiteral("Solo & more"));
        CHECK(notes()[2].voice == 3);
        CHECK(grid->activeVoice() == 3);
        CHECK(row->numbers() == std::vector<int>{1, 2, 3});  // keine Note mehr ohne Stimme

        // umbenennen und entfernen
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

        // Haken aus: alles greifbar wie ohne Stimmen, neue Noten ohne Stimme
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
        // die Note ohne Stimme ausblenden, dann die Stimme zuruecknehmen: sie ist wieder zu sehen
        editor.voiceRow()->eye(0)->click();
        CHECK(editor.grid()->covered(loop.pattern.front().notes.front()));
        editor.setLoop(loop);
        CHECK(editor.voiceRow()->numbers().empty());
        CHECK_FALSE(editor.grid()->covered(loop.pattern.front().notes.front()));
        CHECK(editor.grid()->activeVoice() == 0);

        // bis sechzehn; ab sieben Feldern nur die Nummer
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
        CHECK(first.blue() > first.red());    // Stimme 1: blau
        CHECK(second.red() > second.blue());  // Stimme 2: orange
    }

    TEST_CASE("Loop editor voices 31g: images of the editor")
    {
        const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_STIMMEN_BILD");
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
