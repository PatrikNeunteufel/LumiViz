/**
 ****************************************************************************************
 * @file   test_LoopAustauschMenue.cpp
 * @brief  Loop, Stufe 33d: Export und Import von Mustern, Clips und Spuren ueber die
 *         Menues der Taktachse (docs/audio/Loop_Konzept.md §4o; PE1, PE3 b, LC1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Durch das Fenster wie im Programm: Rechtsklick, Menue (ueber den Menuebeobachter),
 * Dateiwahl (ersetzt, `Taktachse::setzeDateiwahlFuerTests`), Meldung (ueber den
 * Dialogbeobachter). Der Benutzerordner liegt in einem Wegwerf-Ordner. Die Taktachse wird
 * nicht gezeigt. `LUMIVIZ_AUSTAUSCH_BILD=<datei.png>` legt ein Bild nach den Importen ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/widgets/OperationHelp.hpp"
#include "loop/Exchange.hpp"
#include "loop/Loop.hpp"
#include "loop/BarRuler.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QTemporaryDir>

using namespace lumi::loop;

namespace
{

/// Faengt Menues, Meldungen und die Dateiwahl, solange er lebt.
struct Capture
{
    QString select;          ///< diesen Eintrag waehlen; leer = keinen
    QStringList texts;       ///< die Eintraege des letzten Menues
    QString response;         ///< was die Dateiwahl zurueckgibt (leer = abgebrochen)
    QString suggestion;       ///< was die Dateiwahl vorschlug
    bool saving = false;
    QStringList messages;   ///< Text jeder Meldung

    Capture()
    {
        lumi::ui::setMenuObserverForTests([this](QMenu& menu) -> QAction* {
            texts.clear();
            QAction* selected = nullptr;
            for (QAction* a : menu.actions())
            {
                if (a->isSeparator()) continue;
                texts << a->text();
                if (!select.isEmpty() && a->text() == select) selected = a;
            }
            return selected;
        });
        lumi::ui::setDialogObserverForTests([this](QDialog& d) {
            if (auto* box = qobject_cast<QMessageBox*>(&d)) messages << box->text();
            return static_cast<int>(QDialog::Accepted);
        });
        BarRuler::setFileChoiceForTests([this](bool forSaving, const QString&, const QString& v, const QString&) {
            saving = forSaving;
            suggestion = v;
            return response;
        });
    }
    ~Capture()
    {
        lumi::ui::setMenuObserverForTests({});
        lumi::ui::setDialogObserverForTests({});
        BarRuler::setFileChoiceForTests({});
        setExchangeBaseForTests({});
    }
};

void right(QWidget& target, QPoint place)
{
    QContextMenuEvent event(QContextMenuEvent::Mouse, place, target.mapToGlobal(place));
    QCoreApplication::sendEvent(&target, &event);
}

/// A (4 Takte) und B (8), Drums: A 0–8, B 8–16; Perc: A 4–8 — wie in test_LoopMenues.
Loop arrangement()
{
    Loop loop;
    Pattern a;
    a.name = QStringLiteral("A");
    a.bars = 4;
    a.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    Pattern b = a;
    b.name = QStringLiteral("B");
    b.bars = 8;
    loop.pattern = {a, b};
    LoopClip withReverb(QStringLiteral("A"), 0, 2);
    withReverb.effects.series = {ClipHall{true}};
    loop.channels = {{QStringLiteral("Drums"), true, {withReverb, {QStringLiteral("B"), 8, 1}}},
                    {QStringLiteral("Perc"), true, {{QStringLiteral("A"), 4, 1}}}};
    loop.channels[1].gainDb = -6.0;
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_CASE("Loop exchange 33d: export and import through the menus of the bar ruler")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Capture capture;
    setExchangeBaseForTests(folder.path());
    const QDir patterns(folder.filePath(QStringLiteral("patterns")));
    const QDir tracks(folder.filePath(QStringLiteral("tracks")));

    BarRuler axis;  // nicht gezeigt
    axis.resize(1400, 300);
    axis.setLoop(arrangement(), true);
    Loop last = arrangement();
    QString was;
    QObject::connect(&axis, &BarRuler::edited, &axis, [&](const Loop& fresh, const QString& w) {
        last = fresh;
        was = w;
        axis.showEdited(fresh);
    });
    // Orte: die Mitte eines Clips; ein freier Takt in einer Zeile
    const QRect perc = axis.clipRectangle(1, 0);  // A, Takte 4–8
    const auto atBar = [&](int channel, int t) {
        return QPoint(axis.xOfBar(t) + 4, axis.clipRectangle(channel, 0).center().y());
    };

    // --- Export pattern... an B: vorgeschlagen im Benutzerordner als b.lvpattern
    capture.select = QStringLiteral("Export pattern...");
    capture.response = patterns.filePath(QStringLiteral("mein_b.lvpattern"));
    right(axis, axis.clipRectangle(0, 1).center());
    CHECK(capture.texts.contains(QStringLiteral("Export clip...")));
    CHECK(capture.saving);
    CHECK(QFileInfo(capture.suggestion) == QFileInfo(patterns.filePath(QStringLiteral("b.lvpattern"))));
    Loop loaded;
    REQUIRE(loadExchange(capture.response, ExchangeKind::Pattern, loaded));
    CHECK(loaded.pattern[0] == *arrangement().findPattern(QStringLiteral("B")));

    // --- Export clip... am ersten Clip (A mit Hall, zwei Wiederholungen); ohne Endung angehaengt
    capture.select = QStringLiteral("Export clip...");
    capture.response = tracks.filePath(QStringLiteral("hall"));
    right(axis, axis.clipRectangle(0, 0).center());
    CHECK(QFileInfo(capture.suggestion) == QFileInfo(tracks.filePath(QStringLiteral("a.lvclip"))));
    REQUIRE(loadExchange(tracks.filePath(QStringLiteral("hall.lvclip")), ExchangeKind::Clip, loaded));
    CHECK(loaded.channels[0].clips[0].repeats == 2);
    CHECK(loaded.channels[0].clips[0].effects.anyOn());

    // --- Export track... am Namen von Perc
    capture.select = QStringLiteral("Export track...");
    capture.response = tracks.filePath(QStringLiteral("perc.lvtrack"));
    right(axis, QPoint(10, perc.center().y()));
    CHECK(QFileInfo(capture.suggestion) == QFileInfo(tracks.filePath(QStringLiteral("perc.lvtrack"))));
    REQUIRE(loadExchange(capture.response, ExchangeKind::Lane, loaded));
    CHECK(loaded.channels[0].gainDb == -6.0);
    CHECK(was.isEmpty());  // Exportieren aendert den Loop nicht
    CHECK(capture.messages.isEmpty());

    // --- Import pattern... auf einen freien Takt in Perc: ein Clip B ab Takt 9, ohne Meldung
    capture.select = QStringLiteral("Import pattern...");
    capture.response = patterns.filePath(QStringLiteral("mein_b.lvpattern"));
    right(axis, atBar(1, 9));
    CHECK_FALSE(capture.saving);
    CHECK(capture.texts.contains(QStringLiteral("Import clip...")));
    CHECK(capture.texts.contains(QStringLiteral("Import track...")));
    CHECK(was == QStringLiteral("Import pattern"));
    REQUIRE(last.channels[1].clips.size() == 2);
    CHECK(last.channels[1].clips[1] == LoopClip(QStringLiteral("B"), 9, 1));
    CHECK(last.pattern.size() == 2);  // B mitbenutzt
    CHECK(capture.messages.isEmpty());
    CHECK(axis.selectedChannel() == 1);
    REQUIRE(axis.selection() != nullptr);
    CHECK(axis.selection()->startBar == 9);

    // --- Import clip... auf Takt 2 in Perc: A mit zwei Wiederholungen reicht in Takt 4 — ein neuer Kanal
    capture.select = QStringLiteral("Import clip...");
    capture.response = tracks.filePath(QStringLiteral("hall.lvclip"));
    right(axis, atBar(1, 2));
    CHECK(was == QStringLiteral("Import clip"));
    REQUIRE(last.channels.size() == 3);
    CHECK(last.channels[2].name == QStringLiteral("Drums"));
    REQUIRE(last.channels[2].clips.size() == 1);
    CHECK(last.channels[2].clips[0].startBar == 2);
    CHECK(last.channels[2].clips[0].effects.anyOn());
    REQUIRE(capture.messages.size() == 1);
    CHECK(capture.messages[0].contains(QStringLiteral("new channel")));

    // --- Import track...: Perc als vierter Kanal, die Clips an ihren Takten, Fader mit
    capture.select = QStringLiteral("Import track...");
    capture.response = tracks.filePath(QStringLiteral("perc.lvtrack"));
    right(axis, atBar(1, 20));
    CHECK(was == QStringLiteral("Import track"));
    REQUIRE(last.channels.size() == 4);
    CHECK(last.channels[3].name == QStringLiteral("Perc"));
    CHECK(last.channels[3].gainDb == -6.0);
    CHECK(last.channels[3].clips == std::vector<LoopClip>{LoopClip(QStringLiteral("A"), 4, 1)});
    CHECK(capture.messages.size() == 1);

    if (const QString image = qEnvironmentVariable("LUMIVIZ_AUSTAUSCH_BILD"); !image.isEmpty()) CHECK(axis.grab().save(image));

    // --- abgebrochen: nichts; eine Datei der falschen Art: eine Meldung, nichts
    was.clear();
    capture.response.clear();
    right(axis, atBar(1, 20));
    CHECK(was.isEmpty());
    capture.response = patterns.filePath(QStringLiteral("mein_b.lvpattern"));
    right(axis, atBar(1, 20));
    CHECK(was.isEmpty());
    REQUIRE(capture.messages.size() == 2);
    CHECK(capture.messages[1] == QStringLiteral("mein_b.lvpattern is not a track file."));
}
