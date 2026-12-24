/**
 ****************************************************************************************
 * @file   test_LoopExchangeMenu.cpp
 * @brief  Loop, stage 33d: export and import of patterns, clips and tracks through the
 *         menus of the bar ruler (docs/audio/Loop_Konzept.md §4o; PE1, PE3 b, LC1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Through the window as in the program: right click, menu (through the menu observer),
 * file choice (replaced, `BarRuler::setFileChoiceForTests`), message (through the
 * dialog observer). The user folder is in a throwaway folder. The bar ruler is
 * not shown. `LUMIVIZ_AUSTAUSCH_BILD=<datei.png>` stores an image after the imports.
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

/// Catches menus, messages and the file choice for as long as it lives.
struct Capture
{
    QString select;          ///< select this entry; empty = none
    QStringList texts;       ///< the entries of the last menu
    QString response;         ///< what the file choice returns (empty = cancelled)
    QString suggestion;       ///< what the file choice suggested
    bool saving = false;
    QStringList messages;   ///< text of each message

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

/// A (4 bars) and B (8), Drums: A 0–8, B 8–16; Perc: A 4–8 — as in test_LoopMenues.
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

    BarRuler axis;  // not shown
    axis.resize(1400, 300);
    axis.setLoop(arrangement(), true);
    Loop last = arrangement();
    QString what;
    QObject::connect(&axis, &BarRuler::edited, &axis, [&](const Loop& fresh, const QString& w) {
        last = fresh;
        what = w;
        axis.showEdited(fresh);
    });
    // Places: the center of a clip; a free bar in a row
    const QRect perc = axis.clipRectangle(1, 0);  // A, bars 4–8
    const auto atBar = [&](int channel, int t) {
        return QPoint(axis.xOfBar(t) + 4, axis.clipRectangle(channel, 0).center().y());
    };

    // --- Export pattern... on B: suggested in the user folder as b.lvpattern
    capture.select = QStringLiteral("Export pattern...");
    capture.response = patterns.filePath(QStringLiteral("mein_b.lvpattern"));
    right(axis, axis.clipRectangle(0, 1).center());
    CHECK(capture.texts.contains(QStringLiteral("Export clip...")));
    CHECK(capture.saving);
    CHECK(QFileInfo(capture.suggestion) == QFileInfo(patterns.filePath(QStringLiteral("b.lvpattern"))));
    Loop loaded;
    REQUIRE(loadExchange(capture.response, ExchangeKind::Pattern, loaded));
    CHECK(loaded.pattern[0] == *arrangement().findPattern(QStringLiteral("B")));

    // --- Export clip... on the first clip (A with reverb, two repeats); appended without an extension
    capture.select = QStringLiteral("Export clip...");
    capture.response = tracks.filePath(QStringLiteral("hall"));
    right(axis, axis.clipRectangle(0, 0).center());
    CHECK(QFileInfo(capture.suggestion) == QFileInfo(tracks.filePath(QStringLiteral("a.lvclip"))));
    REQUIRE(loadExchange(tracks.filePath(QStringLiteral("hall.lvclip")), ExchangeKind::Clip, loaded));
    CHECK(loaded.channels[0].clips[0].repeats == 2);
    CHECK(loaded.channels[0].clips[0].effects.anyOn());

    // --- Export track... on the name of Perc
    capture.select = QStringLiteral("Export track...");
    capture.response = tracks.filePath(QStringLiteral("perc.lvtrack"));
    right(axis, QPoint(10, perc.center().y()));
    CHECK(QFileInfo(capture.suggestion) == QFileInfo(tracks.filePath(QStringLiteral("perc.lvtrack"))));
    REQUIRE(loadExchange(capture.response, ExchangeKind::Lane, loaded));
    CHECK(loaded.channels[0].gainDb == -6.0);
    CHECK(what.isEmpty());  // Exporting does not change the loop
    CHECK(capture.messages.isEmpty());

    // --- Import pattern... on a free bar in Perc: a clip B from bar 9, without a message
    capture.select = QStringLiteral("Import pattern...");
    capture.response = patterns.filePath(QStringLiteral("mein_b.lvpattern"));
    right(axis, atBar(1, 9));
    CHECK_FALSE(capture.saving);
    CHECK(capture.texts.contains(QStringLiteral("Import clip...")));
    CHECK(capture.texts.contains(QStringLiteral("Import track...")));
    CHECK(what == QStringLiteral("Import pattern"));
    REQUIRE(last.channels[1].clips.size() == 2);
    CHECK(last.channels[1].clips[1] == LoopClip(QStringLiteral("B"), 9, 1));
    CHECK(last.pattern.size() == 2);  // B shared
    CHECK(capture.messages.isEmpty());
    CHECK(axis.selectedChannel() == 1);
    REQUIRE(axis.selection() != nullptr);
    CHECK(axis.selection()->startBar == 9);

    // --- Import clip... on bar 2 in Perc: A with two repeats reaches into bar 4 — a new channel
    capture.select = QStringLiteral("Import clip...");
    capture.response = tracks.filePath(QStringLiteral("hall.lvclip"));
    right(axis, atBar(1, 2));
    CHECK(what == QStringLiteral("Import clip"));
    REQUIRE(last.channels.size() == 3);
    CHECK(last.channels[2].name == QStringLiteral("Drums"));
    REQUIRE(last.channels[2].clips.size() == 1);
    CHECK(last.channels[2].clips[0].startBar == 2);
    CHECK(last.channels[2].clips[0].effects.anyOn());
    REQUIRE(capture.messages.size() == 1);
    CHECK(capture.messages[0].contains(QStringLiteral("new channel")));

    // --- Import track...: Perc as the fourth channel, the clips at their bars, the fader too
    capture.select = QStringLiteral("Import track...");
    capture.response = tracks.filePath(QStringLiteral("perc.lvtrack"));
    right(axis, atBar(1, 20));
    CHECK(what == QStringLiteral("Import track"));
    REQUIRE(last.channels.size() == 4);
    CHECK(last.channels[3].name == QStringLiteral("Perc"));
    CHECK(last.channels[3].gainDb == -6.0);
    CHECK(last.channels[3].clips == std::vector<LoopClip>{LoopClip(QStringLiteral("A"), 4, 1)});
    CHECK(capture.messages.size() == 1);

    if (const QString image = qEnvironmentVariable("LUMIVIZ_AUSTAUSCH_BILD"); !image.isEmpty()) CHECK(axis.grab().save(image));

    // --- cancelled: nothing; a file of the wrong kind: a message, nothing
    what.clear();
    capture.response.clear();
    right(axis, atBar(1, 20));
    CHECK(what.isEmpty());
    capture.response = patterns.filePath(QStringLiteral("mein_b.lvpattern"));
    right(axis, atBar(1, 20));
    CHECK(what.isEmpty());
    REQUIRE(capture.messages.size() == 2);
    CHECK(capture.messages[1] == QStringLiteral("mein_b.lvpattern is not a track file."));
}
