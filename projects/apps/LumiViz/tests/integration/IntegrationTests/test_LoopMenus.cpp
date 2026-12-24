/**
 * @file test_LoopMenues.cpp
 * @brief Die Menues des Rechtsklicks, die kleinen Dialoge (Rename, Tags) und die
 *        Schieber im Loop (S125, Offene_Punkte §6 Loop: „ohne Test") — ueber
 *        `lumi::ui::zeigeMenue` und `fuehreDialogAus`: der Test bekommt Menue und
 *        Dialog statt der Anzeige, es erscheint kein Fenster.
 */

#include <doctest.h>

#include "UI/widgets/OperationHelp.hpp"
#include "loop/DrumEditor.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/InstrumentPalette.hpp"  // der Editor haelt sie in einem QPointer
#include "loop/KitWindow.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/BarRuler.hpp"
#include "services/EventBus.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDialog>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMouseEvent>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QTemporaryDir>
#include <QToolButton>

using namespace lumi::loop;

namespace
{

/// Faengt Menues und Dialoge, solange er lebt.
struct Capture
{
    QStringList texts;     ///< die Eintraege des letzten Menues (ohne Trenner)
    QStringList gray;      ///< die grauen darunter
    QString select;        ///< diesen Eintrag waehlen; leer = keinen
    int menus = 0;
    QString dialogTitle;
    QString dialogText;    ///< bei einer Textfrage: was vorbelegt war
    std::function<int(QDialog&)> dialog = [](QDialog&) { return static_cast<int>(QDialog::Rejected); };

    Capture()
    {
        lumi::ui::setMenuObserverForTests([this](QMenu& menu) -> QAction* {
            ++menus;
            texts.clear();
            gray.clear();
            QAction* selected = nullptr;
            for (QAction* a : menu.actions())
            {
                if (a->isSeparator()) continue;
                texts << a->text();
                if (!a->isEnabled()) gray << a->text();
                if (!select.isEmpty() && a->text() == select) selected = a;
            }
            return selected;
        });
        lumi::ui::setDialogObserverForTests([this](QDialog& d) {
            dialogTitle = d.windowTitle();
            if (auto* prompt = qobject_cast<QInputDialog*>(&d)) dialogText = prompt->textValue();
            return dialog(d);
        });
    }
    ~Capture()
    {
        lumi::ui::setMenuObserverForTests({});
        lumi::ui::setDialogObserverForTests({});
    }
};

/// Eine Textfrage beantworten.
std::function<int(QDialog&)> answer(const QString& text)
{
    return [text](QDialog& d) {
        if (auto* prompt = qobject_cast<QInputDialog*>(&d)) prompt->setTextValue(text);
        return static_cast<int>(QDialog::Accepted);
    };
}

void right(QWidget& target, QPoint place)
{
    QContextMenuEvent event(QContextMenuEvent::Mouse, place, target.mapToGlobal(place));
    QCoreApplication::sendEvent(&target, &event);
}

/// Wie in test_LoopArrangement: A (4 Takte) und B (8), Drums: A 0–8, B 8–16; Perc: A 4–8.
Loop arrangement()
{
    Loop loop;
    Pattern a;
    a.name = QStringLiteral("A");
    a.bars = 4;
    Pattern b;
    b.name = QStringLiteral("B");
    b.bars = 8;
    loop.pattern = {a, b};
    loop.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("A"), 0, 2}, {QStringLiteral("B"), 8, 1}}},
                    {QStringLiteral("Perc"), true, {{QStringLiteral("A"), 4, 1}}}};
    return loop;
}

/// Wie in test_LoopDrumEditor: die Basis Grund mit Kick und Snare, zuletzt mit dem Kit 808
/// (dann bietet Add track die Rollen an, die fehlen).
Loop drums()
{
    Loop loop;
    Pattern reason;
    reason.name = QStringLiteral("Grund");
    reason.bars = 4;
    reason.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
                    {QStringLiteral("Snare"), QStringLiteral("kit:snare"), 0.8, 0.0, false}};
    reason.rows = {std::vector<double>(64, 0.0), std::vector<double>(64, 0.0)};
    reason.rows[0][0] = 1.0;
    reason.kit = QStringLiteral("808");
    loop.pattern = {reason};
    loop.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("Grund"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopMenues"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

}  // namespace

TEST_SUITE("Loop menus")
{
    TEST_CASE("Loop menus: the bar ruler — clip; channel; free position; several clips; ruler")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        Capture capture;

        BarRuler axis;  // nicht gezeigt
        axis.resize(900, 260);
        axis.setLoop(arrangement(), true);
        int changes = 0;
        Loop last = arrangement();
        QObject::connect(&axis, &BarRuler::edited, &axis, [&](const Loop& fresh, const QString&) {
            ++changes;
            last = fresh;
            axis.showEdited(fresh);
        });
        const int drumsY = axis.clipRectangle(0, 0).center().y();
        const int percY = axis.clipRectangle(1, 0).center().y();

        // --- auf einem Clip: die Eintraege, Rename base... fragt mit dem Namen der Basis
        right(axis, axis.clipRectangle(0, 0).center());
        for (const char* text :
             {"Edit base", "Make new base and edit", "Effects...", "Export audio...", "Freeze clip", "Duplicate",
              "Rename base...", "Delete"})
        {
            CAPTURE(text);
            CHECK(capture.texts.contains(QString::fromLatin1(text)));
        }
        // grau nur Clear expression (Stufe 28e): der Clip hat keine Kurve
        CHECK(capture.gray == QStringList{QStringLiteral("Clear expression")});
        capture.select = QStringLiteral("Rename base...");
        capture.dialog = answer(QStringLiteral("Neu"));
        right(axis, axis.clipRectangle(0, 0).center());
        CHECK(capture.dialogTitle == QStringLiteral("Rename base"));
        CHECK(capture.dialogText == QStringLiteral("A"));
        CHECK(changes == 1);
        CHECK(last.channels[0].clips[0].pattern == QStringLiteral("Neu"));

        // --- am Kanalnamen: abgebrochen geschieht nichts
        capture.select = QStringLiteral("Rename channel...");
        capture.dialog = [](QDialog&) { return static_cast<int>(QDialog::Rejected); };
        right(axis, QPoint(10, percY));
        CHECK(capture.texts == QStringList{QStringLiteral("Rename channel..."), QStringLiteral("Move channel up"),
                                        QStringLiteral("Move channel down"), QStringLiteral("Turn channel off"),
                                        QStringLiteral("Delete channel"), QStringLiteral("Export track..."),
                                        QStringLiteral("Export track as MIDI...")});
        CHECK(capture.gray == QStringList{QStringLiteral("Move channel down")});  // Perc ist der letzte
        CHECK(capture.dialogTitle == QStringLiteral("Rename channel"));
        CHECK(capture.dialogText == QStringLiteral("Perc"));
        CHECK(changes == 1);

        // --- an einer freien Stelle: ein neuer Clip
        capture.select = QStringLiteral("New drumkit clip");
        const QPoint free(axis.xOfBar(17) + 4, drumsY);
        right(axis, free);
        for (const char* text : {"New drumkit clip", "New instrument clip", "Add channel", "Select all clips"})
        {
            CAPTURE(text);
            CHECK(capture.texts.contains(QString::fromLatin1(text)));
        }
        CHECK(changes == 2);
        CHECK(last.channels[0].clips.size() == 3);

        // --- alle markiert: Duplicate und Delete fuer alle, die Basis grau
        capture.select = QStringLiteral("Select all clips");
        right(axis, QPoint(axis.xOfBar(19) + 4, percY));
        capture.select.clear();
        right(axis, axis.clipRectangle(0, 0).center());
        CHECK(capture.texts.contains(QStringLiteral("Duplicate 4 clips")));
        CHECK(capture.texts.contains(QStringLiteral("Delete 4 clips")));
        CHECK(capture.gray.contains(QStringLiteral("Edit base")));
        CHECK(capture.gray.contains(QStringLiteral("Rename base...")));

        // --- im Lineal: nur der Zoom
        right(axis, QPoint(axis.xOfBar(2), 5));
        CHECK_FALSE(capture.texts.isEmpty());
        CHECK_FALSE(capture.texts.contains(QStringLiteral("Delete")));
        CHECK(changes == 2);
    }

    TEST_CASE("Loop menus: the drum editor — step; track; role; Add track; the sliders")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        Capture capture;

        DrumEditor editor;  // nicht gezeigt
        int changes = 0;
        QString mostRecent;
        Loop last = drums();
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
            ++changes;
            mostRecent = was;
            last = fresh;
            editor.setLoop(fresh);
        });
        REQUIRE(editor.showPattern(drums(), QStringLiteral("Grund")));
        const auto reason = [&last]() -> const Pattern& { return last.pattern[0]; };

        // --- ein gesetzter Schritt: Clear this step
        StepGrid& grid = *editor.grid();
        capture.select = QStringLiteral("Clear this step");
        right(grid, QPoint(grid.xFromStep(0) + 3, grid.yFromTrack(0) + 5));
        CHECK(capture.texts.contains(QStringLiteral("Clear this step")));
        CHECK(capture.texts.contains(QStringLiteral("Select all")));
        CHECK(changes == 1);
        CHECK(reason().rows[0][0] == 0.0);

        // --- die Spur: Rename track...
        capture.select = QStringLiteral("Rename track...");
        capture.dialog = answer(QStringLiteral("Snare 2"));
        editor.trackMenu(1, QPoint());
        CHECK(capture.texts.contains(QStringLiteral("Remove track")));
        CHECK(capture.dialogText == QStringLiteral("Snare"));
        CHECK(reason().lanes[1].name == QStringLiteral("Snare 2"));

        // --- das Etikett Role: ein Menue mit den Rollen und No role
        capture.select = QStringLiteral("snare");
        auto* role = editor.findChild<QToolButton*>(QStringLiteral("drumTrackRole1"));
        REQUIRE(role != nullptr);
        role->click();
        CHECK(capture.texts.contains(QStringLiteral("kick")));
        CHECK(capture.texts.contains(QStringLiteral("No role")));
        CHECK(reason().lanes[1].role == QStringLiteral("snare"));

        // --- Add track: die Rollen des Kits, die fehlen, darunter Empty track
        capture.select = QStringLiteral("Empty track");
        auto* fresh = editor.findChild<QPushButton*>(QStringLiteral("drumAddTrack"));
        REQUIRE(fresh != nullptr);
        fresh->click();
        CHECK(capture.texts.contains(QStringLiteral("Empty track")));
        CHECK(capture.texts.contains(QStringLiteral("Clap \u2014 from 808")));
        CHECK(reason().lanes.size() == 3);

        // --- die Schieber: beim Ziehen nichts, beim Loslassen ein Schritt; ein Klick ohne Ziehen sofort
        const int previous = changes;
        auto* loudness = editor.findChild<QSlider*>(QStringLiteral("drumTrackVolume0"));
        auto* pan = editor.findChild<QSlider*>(QStringLiteral("drumTrackPan0"));
        REQUIRE(loudness != nullptr);
        REQUIRE(pan != nullptr);
        loudness->setSliderDown(true);
        loudness->setValue(55);
        loudness->setValue(40);
        CHECK(changes == previous);
        loudness->setSliderDown(false);
        CHECK(changes == previous + 1);
        CHECK(reason().lanes[0].loudness == doctest::Approx(0.4));
        pan->setValue(-50);
        CHECK(changes == previous + 2);
        CHECK(reason().lanes[0].pan == doctest::Approx(-0.5));
    }

    TEST_CASE("Loop menus: the instrument editor — without a selection Copy; Cut; Duplicate; Delete are gray")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        Capture capture;

        Loop loop;
        Pattern mel;
        mel.name = QStringLiteral("Mel");
        mel.art = PatternKind::Instrument;
        mel.instrument = QStringLiteral("piano");
        loop.pattern = {mel};
        loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
        loop.sanitize();
        InstrumentEditor editor;  // nicht gezeigt
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        NoteGrid& grid = *editor.grid();
        grid.resize(900, 400);
        // gleich unter der Zeile der Takte: welche Tonhoehe dort liegt, haengt am Ausschnitt
        right(grid, QPoint(grid.xFromStep(2) + 3, NoteGrid::kHeaderHeight + 4));
        CHECK(capture.menus == 1);
        CHECK(capture.texts == QStringList{QStringLiteral("Copy"), QStringLiteral("Cut"), QStringLiteral("Paste here"),
                                        QStringLiteral("Duplicate"), QStringLiteral("Delete"), QStringLiteral("Voice"),
                                        QStringLiteral("Select all")});
        CHECK(capture.gray == QStringList{QStringLiteral("Copy"), QStringLiteral("Cut"), QStringLiteral("Paste here"),
                                       QStringLiteral("Duplicate"), QStringLiteral("Delete"), QStringLiteral("Voice")});
    }

    TEST_CASE("Loop menus: the dialog Tags... — prefilled; filled in; one step for Undo")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        Capture capture;

        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString filePath = folder.filePath(QStringLiteral("beat.lvloop"));
        Loop withTags = arrangement();
        withTags.tags.artist = QStringLiteral("Patrik");
        REQUIRE(saveLoop(withTags, filePath));

        ServiceContainer services;
        services.registerSingleton<IEventBus>([](ServiceContainer&) { return std::make_unique<EventBus>(); });
        LoopPanel panel(services);  // nicht gezeigt
        REQUIRE(panel.load(filePath));

        QStringList seen;
        capture.dialog = [&seen](QDialog& d) {
            const QList<QLineEdit*> fields = d.findChildren<QLineEdit*>();
            for (QLineEdit* f : fields) seen << f->text();
            if (fields.size() >= 6) fields[0]->setText(QStringLiteral("  Mein Beat "));
            if (auto* text = d.findChild<QPlainTextEdit*>()) text->setPlainText(QStringLiteral("la la"));
            return static_cast<int>(QDialog::Accepted);
        };
        auto* button = panel.findChild<QPushButton*>(QStringLiteral("loopTags"));
        REQUIRE(button != nullptr);
        button->click();
        CHECK(capture.dialogTitle == QStringLiteral("Loop tags"));
        REQUIRE(seen.size() == 6);  // Title, Artist, Album, Year, Genre, Track
        CHECK(seen[1] == QStringLiteral("Patrik"));
        CHECK(panel.loop().tags.title == QStringLiteral("Mein Beat"));  // getrimmt
        CHECK(panel.loop().tags.artist == QStringLiteral("Patrik"));
        CHECK(panel.loop().tags.text == QStringLiteral("la la"));

        // abgebrochen: nichts
        capture.dialog = [](QDialog& d) {
            if (auto* f = d.findChild<QLineEdit*>()) f->setText(QStringLiteral("anders"));
            return static_cast<int>(QDialog::Rejected);
        };
        button->click();
        CHECK(panel.loop().tags.title == QStringLiteral("Mein Beat"));
    }

    TEST_CASE("S127 7b Loop: move in the model — channel; track with row; the slot after it")
    {
        Loop loop = arrangement();
        CHECK_FALSE(shiftChannel(loop, 0, 0));
        CHECK_FALSE(shiftChannel(loop, 0, 2));
        REQUIRE(shiftChannel(loop, 0, 1));
        CHECK(loop.channels[0].name == QStringLiteral("Perc"));
        CHECK(loop.channels[1].name == QStringLiteral("Drums"));
        CHECK(loop.channels[1].clips.size() == 2);  // die Clips gehen mit

        Loop strike = drums();
        strike.pattern[0].lanes.push_back({QStringLiteral("Hat"), QStringLiteral("kit:hat"), 0.5, 0.0, false});
        strike.sanitize();
        strike.pattern[0].rows[2][3] = 0.7;
        REQUIRE(moveTrack(strike, QStringLiteral("Grund"), 2, 0));
        const Pattern& m = strike.pattern[0];
        CHECK(m.lanes[0].name == QStringLiteral("Hat"));
        CHECK(m.lanes[1].name == QStringLiteral("Kick"));
        CHECK(m.rows[0][3] == doctest::Approx(0.7));  // die Schritte gehen mit
        CHECK(m.rows[1][0] == doctest::Approx(1.0));
        CHECK_FALSE(moveTrack(strike, QStringLiteral("Grund"), 0, 3));
        CHECK_FALSE(moveTrack(strike, QStringLiteral("Gibts nicht"), 0, 1));

        // der Platz anderer nach einem Verschieben von 1 nach 3 (und zurueck)
        CHECK(slotAfterMove(1, 1, 3) == 3);
        CHECK(slotAfterMove(2, 1, 3) == 1);
        CHECK(slotAfterMove(3, 1, 3) == 2);
        CHECK(slotAfterMove(0, 1, 3) == 0);
        CHECK(slotAfterMove(4, 1, 3) == 4);
        CHECK(slotAfterMove(1, 3, 1) == 2);
        CHECK(slotAfterMove(3, 3, 1) == 1);
    }

    TEST_CASE("S127 7b Bar ruler: drag channels by the name; Esc; right-click Move channel up/down")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        Capture capture;

        BarRuler axis;  // nicht gezeigt
        axis.resize(900, 260);
        Loop three = arrangement();
        three.channels.push_back({QStringLiteral("Bass"), true, {}});
        axis.setLoop(three, true);
        Loop last = three;
        QString was;
        QObject::connect(&axis, &BarRuler::edited, &axis, [&](const Loop& fresh, const QString& w) {
            last = fresh;
            was = w;
            axis.showEdited(fresh);
        });
        // die Mitte einer Zeile — einmal am Anfang gemessen (nach dem Umsortieren hat Kanal 0 keinen Clip mehr)
        const int y0 = axis.clipRectangle(0, 0).center().y();
        const int row = axis.clipRectangle(1, 0).center().y() - y0;
        const auto center = [&](int channel) { return y0 + channel * row; };
        const auto mouse = [&](QEvent::Type art, QPoint place, Qt::MouseButtons keys) {
            QMouseEvent e(art, QPointF(place), QPointF(axis.mapToGlobal(place)), Qt::LeftButton, keys, Qt::NoModifier);
            QCoreApplication::sendEvent(&axis, &e);
        };

        // ein Clip in Drums markiert: er folgt seinem Kanal
        axis.select(0, 1);
        // --- Drums am Namen ganz nach unten ziehen: ein Strich, beim Loslassen ein Schritt
        mouse(QEvent::MouseButtonPress, QPoint(10, center(0)), Qt::LeftButton);
        CHECK(axis.draggedChannel() == 0);
        mouse(QEvent::MouseMove, QPoint(10, center(2)), Qt::LeftButton);
        CHECK(axis.channelTarget() == 2);
        if (const QString image = qEnvironmentVariable("LUMIVIZ_LOOP_UMSORTIEREN_BILD"); !image.isEmpty())
            CHECK(axis.grab().save(image + QStringLiteral(".kanal.png")));
        mouse(QEvent::MouseButtonRelease, QPoint(10, center(2)), Qt::NoButton);
        CHECK(axis.draggedChannel() == -1);
        CHECK(was == QStringLiteral("Move channel"));
        CHECK(last.channels[0].name == QStringLiteral("Perc"));
        CHECK(last.channels[1].name == QStringLiteral("Bass"));
        CHECK(last.channels[2].name == QStringLiteral("Drums"));
        CHECK(axis.selectedChannel() == 2);  // die Auswahl ist mitgegangen
        CHECK(axis.selection() != nullptr);
        CHECK(axis.selection()->pattern == QStringLiteral("B"));

        // --- ein Klick ohne Bewegung verschiebt nichts; Esc bricht ab
        was.clear();
        mouse(QEvent::MouseButtonPress, QPoint(10, center(0)), Qt::LeftButton);
        mouse(QEvent::MouseButtonRelease, QPoint(10, center(0)), Qt::NoButton);
        CHECK(was.isEmpty());
        mouse(QEvent::MouseButtonPress, QPoint(10, center(0)), Qt::LeftButton);
        mouse(QEvent::MouseMove, QPoint(10, center(2)), Qt::LeftButton);
        QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(&axis, &esc);
        CHECK(axis.draggedChannel() == -1);
        mouse(QEvent::MouseButtonRelease, QPoint(10, center(2)), Qt::NoButton);
        CHECK(was.isEmpty());

        // --- Rechtsklick: oben ist Move channel up grau; Move channel down legt ihn eins tiefer
        right(axis, QPoint(10, center(0)));
        CHECK(capture.gray == QStringList{QStringLiteral("Move channel up")});
        capture.select = QStringLiteral("Move channel down");
        right(axis, QPoint(10, center(0)));
        CHECK(last.channels[0].name == QStringLiteral("Bass"));
        CHECK(last.channels[1].name == QStringLiteral("Perc"));
        capture.select = QStringLiteral("Move channel up");
        right(axis, QPoint(10, center(2)));
        CHECK(last.channels[1].name == QStringLiteral("Drums"));
        CHECK(last.channels[2].name == QStringLiteral("Perc"));
    }

    TEST_CASE("S127 7b Drum editor: drag tracks by the name; Esc; right-click Move track up/down")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        Capture capture;

        Loop strike = drums();
        strike.pattern[0].lanes.push_back({QStringLiteral("Hat"), QStringLiteral("kit:hat"), 0.5, 0.0, false});
        strike.sanitize();
        DrumEditor editor;  // gelegt, aber nicht auf dem Bildschirm: die Zeilen brauchen ihre Lage
        Loop last = strike;
        QString was;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString& w) {
            last = fresh;
            was = w;
            editor.setLoop(fresh);
        });
        REQUIRE(editor.showPattern(strike, QStringLiteral("Grund")));
        editor.resize(900, 500);
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.show();
        QCoreApplication::processEvents();
        const auto name = [&](int s) { return editor.trackRow(s)->findChild<QLabel*>(); };
        const auto names = [&] {
            QStringList n;
            for (const Track& s : last.pattern[0].lanes) n << s.name;
            return n;
        };
        const auto mouse = [&](int lane, QEvent::Type art, int targetTrack, Qt::MouseButtons keys) {
            QLabel* l = name(lane);
            QWidget* target = editor.trackRow(targetTrack);
            const QPoint global = target->mapToGlobal(QPoint(5, target->height() / 2));
            QMouseEvent e(art, QPointF(l->mapFromGlobal(global)), QPointF(global), Qt::LeftButton, keys, Qt::NoModifier);
            QCoreApplication::sendEvent(l, &e);
        };
        REQUIRE(name(0) != nullptr);
        CHECK(name(0)->cursor().shape() == Qt::OpenHandCursor);

        // --- Kick (0) ans Ende ziehen; die gewaehlte Spur geht mit
        mouse(0, QEvent::MouseButtonPress, 0, Qt::LeftButton);
        CHECK(editor.draggedTrack() == 0);
        mouse(0, QEvent::MouseMove, 2, Qt::LeftButton);
        CHECK(editor.trackTarget() == 2);
        auto* tick = editor.findChild<QWidget*>(QStringLiteral("drumTrackDropLine"));
        REQUIRE(tick != nullptr);
        CHECK_FALSE(tick->isHidden());
        if (const QString image = qEnvironmentVariable("LUMIVIZ_LOOP_UMSORTIEREN_BILD"); !image.isEmpty())
            CHECK(editor.grab().save(image + QStringLiteral(".spur.png")));
        mouse(0, QEvent::MouseButtonRelease, 2, Qt::NoButton);
        CHECK(was == QStringLiteral("Move track"));
        CHECK(names() == QStringList{QStringLiteral("Snare"), QStringLiteral("Hat"), QStringLiteral("Kick")});
        CHECK(last.pattern[0].rows[2][0] == doctest::Approx(1.0));  // die Schritte der Kick gingen mit
        CHECK(editor.grid()->track() == 2);
        CHECK(tick->isHidden());

        // --- Esc bricht ab
        was.clear();
        mouse(0, QEvent::MouseButtonPress, 0, Qt::LeftButton);
        mouse(0, QEvent::MouseMove, 2, Qt::LeftButton);
        QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(&editor, &esc);
        CHECK(editor.draggedTrack() == -1);
        mouse(0, QEvent::MouseButtonRelease, 2, Qt::NoButton);
        CHECK(was.isEmpty());

        // --- Rechtsklick: unten ist Move track down grau; Move track up
        editor.trackMenu(2, QPoint());
        CHECK(capture.gray == QStringList{QStringLiteral("Move track down")});
        CHECK(capture.texts.contains(QStringLiteral("Move track up")));
        capture.select = QStringLiteral("Move track up");
        editor.trackMenu(2, QPoint());
        CHECK(names() == QStringList{QStringLiteral("Snare"), QStringLiteral("Kick"), QStringLiteral("Hat")});
        capture.select = QStringLiteral("Move track down");
        editor.trackMenu(0, QPoint());
        CHECK(names() == QStringList{QStringLiteral("Kick"), QStringLiteral("Snare"), QStringLiteral("Hat")});
    }
}
