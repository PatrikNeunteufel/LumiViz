/**
 * @file test_LoopInstrumentPalette.cpp
 * @brief Loop: the window "Instruments" and its way into the instrument editor
 *        (docs/audio/Loop_Konzept.md §4h, stage 14c), without sound and without
 *        a shown window; own settings, own instruments in a throwaway folder.
 *
 * `LUMIVIZ_INSTRUMENT_PALETTE_IMAGE=<datei.png>` stores an image of the window.
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeWidget>

#include <memory>

using namespace lumi::loop;

namespace
{

/// Own settings and an own folder for own instruments;
/// after the case everything is as it was before.
struct Environment
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    QTemporaryDir tmp;

    Environment()
    {
        REQUIRE(tmp.isValid());
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopInstrumentPalette"));
        QSettings().clear();
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
    }
    ~Environment()
    {
        QSettings().clear();
        setOwnInstrumentFolderForTests(QString());
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// A loop with two instrument patterns: "Mel" (piano) and "Bass" (bass).
Loop probe()
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.kind = PatternKind::Instrument;
    mel.instrument = QStringLiteral("piano");
    mel.notes = {{0, 4, 60, 1.0}};
    Pattern bass = mel;
    bass.name = QStringLiteral("Bass");
    bass.instrument = QStringLiteral("bass");
    loop.pattern = {mel, bass};
    loop.channels = {{QStringLiteral("K1"), true, {{QStringLiteral("Mel"), 0, 1}}},
                    {QStringLiteral("K2"), true, {{QStringLiteral("Bass"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

QString headerText(const InstrumentPalette& window, const QString& beginning)
{
    const auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
    for (int i = 0; i < tree->topLevelItemCount(); ++i)
        if (tree->topLevelItem(i)->text(0).startsWith(beginning)) return tree->topLevelItem(i)->text(0);
    return {};
}

}  // namespace

TEST_CASE("Loop Instruments window: the tree by kind — select; audition; use; favorites")
{
    Environment u;
    InstrumentPalette window;  // not shown: no window
    QStringList tones;
    QObject::connect(&window, &InstrumentPalette::toneRequested, &window,
                     [&](const QString& soundRef, int height) { tones << QStringLiteral("%1 %2").arg(soundRef).arg(height); });
    QStringList used;
    QObject::connect(&window, &InstrumentPalette::useRequested, &window,
                     [&](const QString& soundRef) { used << soundRef; });

    CHECK(window.windowTitle() == QStringLiteral("Instruments"));

    // --- the eight kinds with their number; Favorites and Recently used do not exist yet;
    //     "My files" is there and says how to fill it
    const QStringList rows = window.rows();
    CHECK(rows.first() == QStringLiteral("[Keys]"));
    CHECK_FALSE(rows.contains(QStringLiteral("[Favorites]")));
    CHECK_FALSE(rows.contains(QStringLiteral("[Recently used]")));
    CHECK(rows.last() == QStringLiteral("[My files]"));
    // (S123: plus those from shapes, from samples and drums; whoever adds instruments adjusts the numbers,
    // as in test_LoopInstrument)
    CHECK(window.below(QStringLiteral("Keys")).size() == 23);  // S331 (38-9): pipe_organ; S302 (31h-1): two glass grand pianos; S244 (34k-9):
                                                               // harpsichord; S192 (34j-8): accordion, harmonium; S181
                                                               // (34i): four from family 1; S178 (34g): three from the
                                                               // core bar; S157 (31d-8): grand_piano; S133 (stage 23g):
                                                               // the old ones as <name>_old
    CHECK(window.below(QStringLiteral("Bass")).size() == 15);
    CHECK(window.below(QStringLiteral("Lead")).size() == 7);
    CHECK(window.below(QStringLiteral("Pads and strings")).size() == 15);  // S323 (36-10c): three string sections; S323 (36-10b): violin, viola, cello
    CHECK(window.below(QStringLiteral("Plucked")).size() == 27);  // S262 (GS-4): classical_guitar_6d; S244 (34k-9): concert_harp, classical_guitar, lute, oud
    CHECK(window.below(QStringLiteral("Wind")).size() == 21);  // S331 (38-9): flute, alto_flute, shakuhachi; S326 (37-9): six reed instruments; S274 (34m-9): alphorn; S273 (34m-9): trombone, trumpet; S192 (34j-8): melodica, harmonica
    CHECK(window.below(QStringLiteral("Percussion")).size() == 20);  // S179 (34h): four from the core membrane; S178
                                                                     // (34g): six from bar
    CHECK(window.below(QStringLiteral("Drums")).size() == 23);  // S179 (34h): three from membrane; stage 11f, S123,
                                                                // three brushes S124
    CHECK(window.below(QStringLiteral("Unusual")).size() == 8);
    CHECK(window.below(QStringLiteral("My files")).isEmpty());
    CHECK(headerText(window, QStringLiteral("Bass")) == QStringLiteral("Bass  (15)"));
    CHECK(headerText(window, QStringLiteral("My files")) == QStringLiteral("My files"));
    // under a kind they are ordered by title
    CHECK(window.below(QStringLiteral("Wind")) ==
          QStringList{QStringLiteral("alphorn"), QStringLiteral("alto_flute"), QStringLiteral("alto_saxophone"), QStringLiteral("bassoon"),
                      QStringLiteral("brass"), QStringLiteral("clarinet"), QStringLiteral("shape_flower_flute"), QStringLiteral("flute"),
                      QStringLiteral("harmonica"), QStringLiteral("melodica"), QStringLiteral("oboe"), QStringLiteral("sampled_alto_flute"),
                      QStringLiteral("sampled_alto_sax"), QStringLiteral("sampled_shakuhachi"), QStringLiteral("shakuhachi"),
                      QStringLiteral("soprano_saxophone"), QStringLiteral("synth_flute"), QStringLiteral("synth_sax"),
                      QStringLiteral("tenor_saxophone"), QStringLiteral("trombone"), QStringLiteral("trumpet")});

    auto* title = window.findChild<QLabel*>(QStringLiteral("instrumentPaletteTitle"));
    auto* set = window.findChild<QLabel*>(QStringLiteral("instrumentPaletteDescription"));
    auto* target = window.findChild<QLabel*>(QStringLiteral("instrumentPaletteTarget"));
    auto* use = window.findChild<QPushButton*>(QStringLiteral("instrumentPaletteUse"));
    auto* play = window.findChild<QPushButton*>(QStringLiteral("instrumentPalettePlay"));
    auto* favorite = window.findChild<QToolButton*>(QStringLiteral("instrumentPaletteFavorite"));
    REQUIRE(title != nullptr);
    REQUIRE(set != nullptr);
    REQUIRE(target != nullptr);
    REQUIRE(use != nullptr);
    REQUIRE(play != nullptr);
    REQUIRE(favorite != nullptr);

    // --- set the window to a kind (K3 a: from a drum track it is set to Drums): its header
    //     expands; a kind with nothing under it has no header
    {
        auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
        REQUIRE(tree != nullptr);
        QTreeWidgetItem* bass = nullptr;
        for (int i = 0; i < tree->topLevelItemCount(); ++i)
            if (tree->topLevelItem(i)->text(0).startsWith(QStringLiteral("Bass"))) bass = tree->topLevelItem(i);
        REQUIRE(bass != nullptr);
        bass->setExpanded(false);
        CHECK(window.showKind(QStringLiteral("bass")));
        CHECK(bass->isExpanded());
        window.setSearch(QStringLiteral("gibt es ganz sicher nicht"));
        CHECK_FALSE(window.showKind(QStringLiteral("bass")));
        window.setSearch(QString());
        CHECK(window.selected().isEmpty());  // setting it selects nothing
    }

    // --- nothing selected, no pattern open
    CHECK(window.selected().isEmpty());
    CHECK_FALSE(play->isEnabled());
    CHECK_FALSE(use->isEnabled());
    CHECK(target->text() == QStringLiteral("Open an instrument pattern to use an instrument"));
    CHECK_FALSE(window.audition());
    CHECK_FALSE(window.useSelected());

    // --- selecting: title, kind, genres and the sentence at the bottom; a bass plays low
    CHECK_FALSE(window.select(QStringLiteral("tuba")));
    REQUIRE(window.select(QStringLiteral("slap_bass")));
    CHECK(window.selected() == QStringLiteral("slap_bass"));
    CHECK(title->text() == QStringLiteral("<b>Slap Bass</b> · Bass · Funk"));
    CHECK(set->text() == findInstrument(QStringLiteral("slap_bass"))->description + QStringLiteral(" 3 layers."));
    CHECK(InstrumentPalette::pitchForKind(QStringLiteral("bass")) == 36);
    CHECK(InstrumentPalette::pitchForKind(QStringLiteral("keys")) == 60);
    CHECK(InstrumentPalette::pitchForKind(QString()) == 60);
    CHECK(window.previewPitch() == 36);
    CHECK(play->isEnabled());
    CHECK_FALSE(use->isEnabled());  // still without a pattern
    CHECK(tones.isEmpty());         // selecting alone does not play; the click does

    // --- auditioning: Play and the selected pitch; another instrument resets it
    play->click();
    CHECK(tones == QStringList{QStringLiteral("slap_bass 36")});
    window.setPreviewPitch(48);
    REQUIRE(window.audition());
    CHECK(tones.last() == QStringLiteral("slap_bass 48"));
    REQUIRE(window.select(QStringLiteral("piano")));
    CHECK(window.previewPitch() == 60);
    // an instrument without a genre: only the kind (the guitar until S136; since then it is in strum_demo, Folk)
    REQUIRE(window.select(QStringLiteral("synth_violin")));
    CHECK(title->text() == QStringLiteral("<b>Synth Violin</b> · Pads and strings"));
    CHECK(set->text().endsWith(QStringLiteral(" 1 layer.")));

    // --- using: only with a pattern; it moves into Recently used, the selection stays
    REQUIRE(window.select(QStringLiteral("piano")));
    window.setTarget(QStringLiteral("Mel"));
    CHECK(target->text() == QStringLiteral("For pattern: Mel"));
    CHECK(use->isEnabled());
    use->click();
    CHECK(used == QStringList{QStringLiteral("piano")});
    CHECK(window.mostRecent() == QStringList{QStringLiteral("piano")});
    CHECK(window.below(QStringLiteral("Recently used")) == QStringList{QStringLiteral("piano")});
    CHECK(window.selected() == QStringLiteral("piano"));
    REQUIRE(window.select(QStringLiteral("synth_strings")));
    REQUIRE(window.useSelected());
    REQUIRE(window.select(QStringLiteral("piano")));
    REQUIRE(window.useSelected());  // once more: moves to the front, is not listed twice
    CHECK(window.mostRecent() == QStringList{QStringLiteral("piano"), QStringLiteral("synth_strings")});

    // --- favorites
    CHECK_FALSE(favorite->isChecked());
    favorite->click();
    CHECK(window.isFavorite(QStringLiteral("piano")));
    CHECK(window.below(QStringLiteral("Favorites")) == QStringList{QStringLiteral("piano")});
    CHECK(window.rows().first() == QStringLiteral("[Favorites]"));
    CHECK(favorite->isChecked());
    // button and heading carry the star, as in the Effect Palette (S116)
    CHECK(favorite->text() == QString::fromUtf8("★"));
    {
        auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
        REQUIRE(tree != nullptr);
        CHECK(tree->topLevelItem(0)->text(0) == QString::fromUtf8("★ Favorites  (1)"));
        CHECK(tree->topLevelItem(1)->text(0) == QStringLiteral("Recently used  (2)"));
    }
    REQUIRE(window.select(QStringLiteral("synth_strings")));
    CHECK_FALSE(favorite->isChecked());
    window.setFavorite(true);
    CHECK(window.favorites() == QStringList{QStringLiteral("piano"), QStringLiteral("synth_strings")});
    window.setFavorite(false);
    CHECK(window.favorites() == QStringList{QStringLiteral("piano")});

    // --- the app remembers both: a new window shows it again
    {
        InstrumentPalette second;
        CHECK(second.favorites() == QStringList{QStringLiteral("piano")});
        CHECK(second.mostRecent() == QStringList{QStringLiteral("piano"), QStringLiteral("synth_strings")});
        CHECK(second.below(QStringLiteral("Favorites")) == QStringList{QStringLiteral("piano")});
    }

    // --- Recently used holds at most eight
    for (const char* name : {"bass", "guitar", "lead", "organ", "synth_violin", "bell", "synth_flute", "synth_sax", "brass"})
    {
        REQUIRE(window.select(QString::fromLatin1(name)));
        REQUIRE(window.useSelected());
    }
    CHECK(window.mostRecent().size() == InstrumentPalette::kMostRecentMax);
    CHECK(window.mostRecent().first() == QStringLiteral("brass"));
    CHECK_FALSE(window.mostRecent().contains(QStringLiteral("piano")));  // the oldest one dropped out

    if (const QString image = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_PALETTE_IMAGE"); !image.isEmpty())
    {
        REQUIRE(window.select(QStringLiteral("slap_bass")));
        window.resize(440, 760);
        CHECK(window.grab().toImage().save(image));
    }
}

TEST_CASE("Loop Instruments window: search and genre — what does not fit disappears together with its header")
{
    Environment u;
    InstrumentPalette window;
    auto* genre = window.findChild<QComboBox*>(QStringLiteral("instrumentPaletteGenre"));
    REQUIRE(genre != nullptr);
    // "All" and the genres the instruments carry
    CHECK(genre->itemText(0) == QStringLiteral("All"));
    CHECK(genre->count() == knownGenres().size() + 1);
    CHECK(knownGenres().size() == 32);  // S261: Ragtime (the rags by Joplin); S123: Chillout, Electronica, Jazz, World
                                        // from make_showcase.py; S133: Classical (pizzicato_demo); S136: Folk
                                        // (strum_demo); S182: Fusion (make_modelled_loops.py)
    CHECK(knownGenres().contains(QStringLiteral("Funk")));

    // --- genre: the four from the funk loop, each under its kind
    window.setGenre(QStringLiteral("Funk"));
    CHECK(window.rows() ==
          QStringList{QStringLiteral("[Keys]"), QStringLiteral("clavinet"), QStringLiteral("[Bass]"),
                      QStringLiteral("slap_bass"), QStringLiteral("[Plucked]"), QStringLiteral("muted_guitar"),
                      QStringLiteral("[Wind]"), QStringLiteral("brass")});
    CHECK(headerText(window, QStringLiteral("Bass")) == QStringLiteral("Bass  (1)"));
    // one that is filtered out cannot be selected
    CHECK_FALSE(window.select(QStringLiteral("piano")));
    REQUIRE(window.select(QStringLiteral("slap_bass")));

    // --- the search in addition: both must match
    window.setSearch(QStringLiteral("string"));
    CHECK(window.rows().contains(QStringLiteral("slap_bass")));   // „A plucked string …"
    CHECK(window.rows().contains(QStringLiteral("clavinet")));
    CHECK_FALSE(window.rows().contains(QStringLiteral("brass")));
    window.setSearch(QStringLiteral("brass"));
    CHECK(window.rows() == QStringList{QStringLiteral("[Wind]"), QStringLiteral("brass")});
    // the selected one is now filtered out: nothing is selected
    CHECK(window.selected().isEmpty());

    // --- the search only: title, kind, genre, description; several words must all occur
    window.setGenre(QString());
    window.setSearch(QStringLiteral("PLUCK"));
    const QStringList plucked = window.rows();
    for (const char* present : {"pluck", "trance_pluck", "guitar", "nylon_guitar", "slap_bass", "upright_bass"})
    {
        CAPTURE(present);
        CHECK(plucked.contains(QString::fromLatin1(present)));
    }
    CHECK_FALSE(plucked.contains(QStringLiteral("piano")));
    CHECK_FALSE(plucked.contains(QStringLiteral("[My files]")));  // filtered and empty: the header is gone
    window.setSearch(QStringLiteral("bass sub"));
    CHECK(window.rows().contains(QStringLiteral("sub_bass")));
    CHECK(window.rows().contains(QStringLiteral("reese_bass")));
    CHECK_FALSE(window.rows().contains(QStringLiteral("slap_bass")));
    window.setSearch(QStringLiteral("trance"));  // a genre as a search word
    CHECK(window.rows().contains(QStringLiteral("super_saw")));
    window.setSearch(QStringLiteral("gibt es nicht"));
    CHECK(window.rows().isEmpty());
    window.setSearch(QString());
    CHECK(window.below(QStringLiteral("Bass")).size() == 15);
    CHECK(window.rows().last() == QStringLiteral("[My files]"));
}

TEST_CASE("Loop Instruments window: My files — your own from the user folder; delete")
{
    Environment u;
    Instrument bass = *findInstrument(QStringLiteral("slap_bass"));
    bass.title = QStringLiteral("Mein Bass");
    bass.genres = {QStringLiteral("Funk"), QStringLiteral("Garage")};
    REQUIRE(saveOwn(bass, QStringLiteral("mein_bass")));

    InstrumentPalette window;
    CHECK(window.below(QStringLiteral("My files")) == QStringList{QStringLiteral("user:mein_bass")});
    CHECK(headerText(window, QStringLiteral("My files")) == QStringLiteral("My files  (1)"));
    // an own one is listed only there, not under its kind, even if it is Bass
    CHECK(window.below(QStringLiteral("Bass")).size() == 15);
    // its genre is in the filter, and the filter applies to it too
    auto* genre = window.findChild<QComboBox*>(QStringLiteral("instrumentPaletteGenre"));
    CHECK(genre->findData(QStringLiteral("Garage")) > 0);
    window.setGenre(QStringLiteral("Garage"));
    CHECK(window.rows() == QStringList{QStringLiteral("[My files]"), QStringLiteral("user:mein_bass")});
    window.setGenre(QString());

    REQUIRE(window.select(QStringLiteral("user:mein_bass")));
    CHECK(window.findChild<QLabel*>(QStringLiteral("instrumentPaletteTitle"))->text() ==
          QStringLiteral("<b>Mein Bass</b> · Bass · Funk, Garage · My files (mein_bass.lvinst)"));
    CHECK(window.previewPitch() == 36);
    window.setFavorite(true);
    window.setTarget(QStringLiteral("Mel"));
    REQUIRE(window.useSelected());
    CHECK(window.below(QStringLiteral("Favorites")) == QStringList{QStringLiteral("user:mein_bass")});

    // a second one is added while the window is open
    Instrument two = bass;
    two.title = QStringLiteral("Anderer");
    REQUIRE(saveOwn(two, QStringLiteral("anderer")));
    window.reread();
    CHECK(window.below(QStringLiteral("My files")) ==
          QStringList{QStringLiteral("user:anderer"), QStringLiteral("user:mein_bass")});
    CHECK(window.selected() == QStringLiteral("user:mein_bass"));  // the selection stays

    // --- deleting: only an own one; it also disappears from Favorites and Recently used
    REQUIRE(window.select(QStringLiteral("piano")));
    CHECK_FALSE(window.deleteSelected());
    REQUIRE(window.select(QStringLiteral("user:mein_bass")));
    REQUIRE(window.deleteSelected());
    CHECK(window.below(QStringLiteral("My files")) == QStringList{QStringLiteral("user:anderer")});
    CHECK(window.favorites().isEmpty());
    CHECK(window.mostRecent().isEmpty());
    CHECK_FALSE(QFileInfo::exists(ownFile(QStringLiteral("mein_bass"))));
    Instrument fetched;
    CHECK_FALSE(fetchInstrument(QStringLiteral("user:mein_bass"), fetched));
}

TEST_CASE("Loop Instruments window in the editor: Browse opens it for the base — Use sets the instrument")
{
    Environment u;
    InstrumentEditor editor;  // not shown: no window
    Loop loop = probe();
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
        reported << what;
        loop = fresh;
        editor.setLoop(loop);  // like the panel: the version counts
    });
    QStringList tones;
    QObject::connect(&editor, &InstrumentEditor::instrumentToneRequested, &editor,
                     [&](const QString& soundRef, int height) { tones << QStringLiteral("%1 %2").arg(soundRef).arg(height); });

    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    auto* row = editor.findChild<QLabel*>(QStringLiteral("instrumentSound"));
    REQUIRE(row != nullptr);
    CHECK(row->text() == QStringLiteral("Piano"));
    CHECK(editor.palette() == nullptr);

    // --- Browse: the window chooses for this base, its instrument is selected, without sound
    editor.openPalette(false);
    InstrumentPalette* window = editor.palette();
    REQUIRE(window != nullptr);
    CHECK(window->target() == QStringLiteral("Mel"));
    CHECK(window->selected() == QStringLiteral("piano"));
    CHECK(tones.isEmpty());

    // --- auditioning goes out through the editor; Use sets the instrument, one step for Undo
    REQUIRE(window->select(QStringLiteral("synth_strings")));
    REQUIRE(window->audition());
    CHECK(tones == QStringList{QStringLiteral("synth_strings 60")});
    REQUIRE(window->useSelected());
    CHECK(reported == QStringList{QStringLiteral("Change instrument")});
    CHECK(loop.pattern[0].instrument == QStringLiteral("synth_strings"));
    CHECK(row->text() == QStringLiteral("Synth Strings"));
    REQUIRE(window->useSelected());  // the same once more: nothing changes in the loop
    CHECK(reported.size() == 1);

    // --- an own one: the row says "(My files)"
    Instrument bass = *findInstrument(QStringLiteral("slap_bass"));
    bass.title = QStringLiteral("Mein Bass");
    REQUIRE(saveOwn(bass, QStringLiteral("mein_bass")));
    window->reread();
    REQUIRE(window->select(QStringLiteral("user:mein_bass")));
    REQUIRE(window->useSelected());
    CHECK(loop.pattern[0].instrument == QStringLiteral("user:mein_bass"));
    CHECK(row->text() == QStringLiteral("Mein Bass (My files)"));

    // --- the editor shows another base: the window follows
    REQUIRE(editor.showState(loop, QStringLiteral("Bass")));
    CHECK(window->target() == QStringLiteral("Bass"));
    editor.openPalette(false);
    CHECK(window->selected() == QStringLiteral("bass"));
    CHECK(editor.palette() == window);  // the same window, not a second one
}

TEST_CASE("Loop Instruments window in the panel: Ctrl+Z and Ctrl+Y work in the window — Undo and Redo of the program")
{
    // Finding Patrik S115 (list 10, P5): after Use this window is the active one, and the
    // shortcut of Edit → Undo in the main window did not arrive there. Decision Z1 a.
    // Without a shown window: the way from the shortcut to the loop is checked, not
    // the key itself.
    Environment u;
    ServiceContainer services;
    services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
    ICommandBus* bus = services.tryResolve<ICommandBus>();
    REQUIRE(bus != nullptr);

    LoopPanel panel(services);  // not shown: no window
    panel.fresh();
    panel.setLoop(probe());
    REQUIRE(panel.openEditor(QStringLiteral("Mel"), false));
    InstrumentEditor* editor = panel.instrumentEditor();
    REQUIRE(editor != nullptr);
    editor->openPalette(false);
    InstrumentPalette* window = editor->palette();
    REQUIRE(window != nullptr);
    auto* row = editor->findChild<QLabel*>(QStringLiteral("instrumentSound"));
    REQUIRE(row != nullptr);
    const auto instrument = [&] { return panel.loop().findPattern(QStringLiteral("Mel"))->instrument; };

    REQUIRE(window->select(QStringLiteral("synth_strings")));
    REQUIRE(window->useSelected());
    CHECK(instrument() == QStringLiteral("synth_strings"));
    CHECK(bus->undoDescription() == "Change instrument");

    // --- back and forward again, from the window
    window->undo();
    CHECK(instrument() == QStringLiteral("piano"));
    CHECK(row->text() == QStringLiteral("Piano"));
    window->redo();
    CHECK(instrument() == QStringLiteral("synth_strings"));
    CHECK(row->text() == QStringLiteral("Synth Strings"));

    // --- the two shortcuts on the window: Ctrl+Z and Ctrl+Y, they trigger the same
    auto* back = window->findChild<QShortcut*>(QStringLiteral("instrumentPaletteUndo"));
    auto* before = window->findChild<QShortcut*>(QStringLiteral("instrumentPaletteRedo"));
    REQUIRE(back != nullptr);
    REQUIRE(before != nullptr);
    CHECK(back->keys().contains(QKeySequence(Qt::CTRL | Qt::Key_Z)));
    CHECK(before->keys().contains(QKeySequence(Qt::CTRL | Qt::Key_Y)));
    Q_EMIT back->activated();
    CHECK(instrument() == QStringLiteral("piano"));
    Q_EMIT before->activated();
    CHECK(instrument() == QStringLiteral("synth_strings"));

    // --- nothing left to take back: nothing happens
    window->undo();
    window->undo();
    window->undo();
    CHECK(instrument() == QStringLiteral("piano"));
}
