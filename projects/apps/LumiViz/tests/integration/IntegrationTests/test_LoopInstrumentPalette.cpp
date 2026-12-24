/**
 * @file test_LoopInstrumentPalette.cpp
 * @brief Loop: das Fenster „Instruments" und sein Weg in den Instrument-Editor
 *        (docs/audio/Loop_Konzept.md §4h, Stufe 14c) — ohne Ton und ohne
 *        gezeigtes Fenster; eigene Einstellungen, eigene Instrumente in einem
 *        Wegwerf-Ordner.
 *
 * `LUMIVIZ_INSTRUMENT_PALETTE_BILD=<datei.png>` legt ein Bild des Fensters ab.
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

/// Eigene Einstellungen und ein eigener Ordner fuer eigene Instrumente —
/// nach dem Fall ist alles wieder, wie es war.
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

/// Ein Loop mit zwei Instrument-Mustern: „Mel" (piano) und „Bass" (bass).
Loop probe()
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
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
    InstrumentPalette window;  // nicht gezeigt: kein Fenster
    QStringList tones;
    QObject::connect(&window, &InstrumentPalette::toneRequested, &window,
                     [&](const QString& soundRef, int height) { tones << QStringLiteral("%1 %2").arg(soundRef).arg(height); });
    QStringList used;
    QObject::connect(&window, &InstrumentPalette::useRequested, &window,
                     [&](const QString& soundRef) { used << soundRef; });

    CHECK(window.windowTitle() == QStringLiteral("Instruments"));

    // --- die acht Arten mit ihrer Zahl; Favorites und Recently used gibt es noch nicht;
    //     „My files" steht da und sagt, wie man es fuellt
    const QStringList rows = window.rows();
    CHECK(rows.first() == QStringLiteral("[Keys]"));
    CHECK_FALSE(rows.contains(QStringLiteral("[Favorites]")));
    CHECK_FALSE(rows.contains(QStringLiteral("[Recently used]")));
    CHECK(rows.last() == QStringLiteral("[My files]"));
    // (S123: aus Formen, aus Samples und Drums dazu — wer Instrumente dazulegt, stellt die Zahlen nach,
    // wie in test_LoopInstrument)
    CHECK(window.below(QStringLiteral("Keys")).size() == 22);  // S302 (31h-1): zwei Glasfluegel; S244 (34k-9): harpsichord; S192 (34j-8): accordion, harmonium; S181 (34i): vier aus Klasse 1; S178 (34g): drei aus dem Kern bar; S157 (31d-8): grand_piano; S133 (Stufe 23g): die alten als <name>_old
    CHECK(window.below(QStringLiteral("Bass")).size() == 15);
    CHECK(window.below(QStringLiteral("Lead")).size() == 7);
    CHECK(window.below(QStringLiteral("Pads and strings")).size() == 9);
    CHECK(window.below(QStringLiteral("Plucked")).size() == 27);  // S262 (GS-4): classical_guitar_6d; S244 (34k-9): concert_harp, classical_guitar, lute, oud
    CHECK(window.below(QStringLiteral("Wind")).size() == 12);  // S274 (34m-9): alphorn; S273 (34m-9): trombone, trumpet; S192 (34j-8): melodica, harmonica
    CHECK(window.below(QStringLiteral("Percussion")).size() == 20);  // S179 (34h): vier aus dem Kern membrane; S178 (34g): sechs aus bar
    CHECK(window.below(QStringLiteral("Drums")).size() == 23);  // S179 (34h): drei aus membrane; Stufe 11f, S123, drei Besen S124
    CHECK(window.below(QStringLiteral("Unusual")).size() == 8);
    CHECK(window.below(QStringLiteral("My files")).isEmpty());
    CHECK(headerText(window, QStringLiteral("Bass")) == QStringLiteral("Bass  (15)"));
    CHECK(headerText(window, QStringLiteral("My files")) == QStringLiteral("My files"));
    // unter einer Art stehen sie nach Titel
    CHECK(window.below(QStringLiteral("Wind")) ==
          QStringList{QStringLiteral("alphorn"), QStringLiteral("alto_flute"), QStringLiteral("alto_sax"), QStringLiteral("brass"),
                      QStringLiteral("shape_flower_flute"), QStringLiteral("flute"), QStringLiteral("harmonica"),
                      QStringLiteral("melodica"), QStringLiteral("sax"), QStringLiteral("shakuhachi"),
                      QStringLiteral("trombone"), QStringLiteral("trumpet")});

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

    // --- das Fenster auf eine Art stellen (K3 a: aus einer Drum-Spur steht es auf Drums): ihr Kopf
    //     klappt auf; eine Art, unter der nichts steht, hat keinen Kopf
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
        CHECK(window.selected().isEmpty());  // stellen waehlt nichts
    }

    // --- nichts gewaehlt, kein Muster offen
    CHECK(window.selected().isEmpty());
    CHECK_FALSE(play->isEnabled());
    CHECK_FALSE(use->isEnabled());
    CHECK(target->text() == QStringLiteral("Open an instrument pattern to use an instrument"));
    CHECK_FALSE(window.audition());
    CHECK_FALSE(window.useSelected());

    // --- waehlen: unten Titel, Art, Genres und der Satz; ein Bass spielt tief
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
    CHECK_FALSE(use->isEnabled());  // weiter ohne Muster
    CHECK(tones.isEmpty());         // waehlen allein spielt nicht — das tut der Klick

    // --- anspielen: Play und die gewaehlte Tonhoehe; ein anderes Instrument stellt sie zurueck
    play->click();
    CHECK(tones == QStringList{QStringLiteral("slap_bass 36")});
    window.setPreviewPitch(48);
    REQUIRE(window.audition());
    CHECK(tones.last() == QStringLiteral("slap_bass 48"));
    REQUIRE(window.select(QStringLiteral("piano")));
    CHECK(window.previewPitch() == 60);
    // ein Instrument ohne Genre: nur Art (bis S136 die Guitar — seither steht sie in strum_demo, Folk)
    REQUIRE(window.select(QStringLiteral("violin")));
    CHECK(title->text() == QStringLiteral("<b>Violin</b> · Pads and strings"));
    CHECK(set->text().endsWith(QStringLiteral(" 1 layer.")));

    // --- verwenden: nur mit einem Muster; es rueckt in Recently used, die Wahl bleibt
    REQUIRE(window.select(QStringLiteral("piano")));
    window.setTarget(QStringLiteral("Mel"));
    CHECK(target->text() == QStringLiteral("For pattern: Mel"));
    CHECK(use->isEnabled());
    use->click();
    CHECK(used == QStringList{QStringLiteral("piano")});
    CHECK(window.mostRecent() == QStringList{QStringLiteral("piano")});
    CHECK(window.below(QStringLiteral("Recently used")) == QStringList{QStringLiteral("piano")});
    CHECK(window.selected() == QStringLiteral("piano"));
    REQUIRE(window.select(QStringLiteral("strings")));
    REQUIRE(window.useSelected());
    REQUIRE(window.select(QStringLiteral("piano")));
    REQUIRE(window.useSelected());  // noch einmal: rueckt nach vorn, steht nicht doppelt
    CHECK(window.mostRecent() == QStringList{QStringLiteral("piano"), QStringLiteral("strings")});

    // --- Favoriten
    CHECK_FALSE(favorite->isChecked());
    favorite->click();
    CHECK(window.isFavorite(QStringLiteral("piano")));
    CHECK(window.below(QStringLiteral("Favorites")) == QStringList{QStringLiteral("piano")});
    CHECK(window.rows().first() == QStringLiteral("[Favorites]"));
    CHECK(favorite->isChecked());
    // Knopf und Ueberschrift tragen den Stern, wie in der Effect Palette (S116)
    CHECK(favorite->text() == QString::fromUtf8("★"));
    {
        auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
        REQUIRE(tree != nullptr);
        CHECK(tree->topLevelItem(0)->text(0) == QString::fromUtf8("★ Favorites  (1)"));
        CHECK(tree->topLevelItem(1)->text(0) == QStringLiteral("Recently used  (2)"));
    }
    REQUIRE(window.select(QStringLiteral("strings")));
    CHECK_FALSE(favorite->isChecked());
    window.setFavorite(true);
    CHECK(window.favorites() == QStringList{QStringLiteral("piano"), QStringLiteral("strings")});
    window.setFavorite(false);
    CHECK(window.favorites() == QStringList{QStringLiteral("piano")});

    // --- die App merkt beides: ein neues Fenster zeigt es wieder
    {
        InstrumentPalette second;
        CHECK(second.favorites() == QStringList{QStringLiteral("piano")});
        CHECK(second.mostRecent() == QStringList{QStringLiteral("piano"), QStringLiteral("strings")});
        CHECK(second.below(QStringLiteral("Favorites")) == QStringList{QStringLiteral("piano")});
    }

    // --- Recently used traegt hoechstens acht
    for (const char* name : {"bass", "guitar", "lead", "organ", "violin", "bell", "flute", "sax", "brass"})
    {
        REQUIRE(window.select(QString::fromLatin1(name)));
        REQUIRE(window.useSelected());
    }
    CHECK(window.mostRecent().size() == InstrumentPalette::kMostRecentMax);
    CHECK(window.mostRecent().first() == QStringLiteral("brass"));
    CHECK_FALSE(window.mostRecent().contains(QStringLiteral("piano")));  // das aelteste fiel heraus

    if (const QString image = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_PALETTE_BILD"); !image.isEmpty())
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
    // „All" und die Genres, die die Instrumente tragen
    CHECK(genre->itemText(0) == QStringLiteral("All"));
    CHECK(genre->count() == knownGenres().size() + 1);
    CHECK(knownGenres().size() == 32);  // S261: Ragtime (die Rags von Joplin); S123: Chillout, Electronica, Jazz, World aus make_showcase.py; S133: Classical (pizzicato_demo); S136: Folk (strum_demo); S182: Fusion (make_modelled_loops.py)
    CHECK(knownGenres().contains(QStringLiteral("Funk")));

    // --- Genre: die vier aus dem Funk-Loop, je unter ihrer Art
    window.setGenre(QStringLiteral("Funk"));
    CHECK(window.rows() ==
          QStringList{QStringLiteral("[Keys]"), QStringLiteral("clavinet"), QStringLiteral("[Bass]"),
                      QStringLiteral("slap_bass"), QStringLiteral("[Plucked]"), QStringLiteral("muted_guitar"),
                      QStringLiteral("[Wind]"), QStringLiteral("brass")});
    CHECK(headerText(window, QStringLiteral("Bass")) == QStringLiteral("Bass  (1)"));
    // ein weggefiltertes laesst sich nicht waehlen
    CHECK_FALSE(window.select(QStringLiteral("piano")));
    REQUIRE(window.select(QStringLiteral("slap_bass")));

    // --- dazu die Suche: beides muss passen
    window.setSearch(QStringLiteral("string"));
    CHECK(window.rows().contains(QStringLiteral("slap_bass")));   // „A plucked string …"
    CHECK(window.rows().contains(QStringLiteral("clavinet")));
    CHECK_FALSE(window.rows().contains(QStringLiteral("brass")));
    window.setSearch(QStringLiteral("brass"));
    CHECK(window.rows() == QStringList{QStringLiteral("[Wind]"), QStringLiteral("brass")});
    // das gewaehlte ist jetzt weggefiltert: nichts ist gewaehlt
    CHECK(window.selected().isEmpty());

    // --- nur die Suche: Titel, Art, Genre, Beschreibung; mehrere Worte muessen alle vorkommen
    window.setGenre(QString());
    window.setSearch(QStringLiteral("PLUCK"));
    const QStringList plucked = window.rows();
    for (const char* da : {"pluck", "trance_pluck", "guitar", "nylon_guitar", "slap_bass", "upright_bass"})
    {
        CAPTURE(da);
        CHECK(plucked.contains(QString::fromLatin1(da)));
    }
    CHECK_FALSE(plucked.contains(QStringLiteral("piano")));
    CHECK_FALSE(plucked.contains(QStringLiteral("[My files]")));  // gefiltert und leer: der Kopf ist weg
    window.setSearch(QStringLiteral("bass sub"));
    CHECK(window.rows().contains(QStringLiteral("sub_bass")));
    CHECK(window.rows().contains(QStringLiteral("reese_bass")));
    CHECK_FALSE(window.rows().contains(QStringLiteral("slap_bass")));
    window.setSearch(QStringLiteral("trance"));  // ein Genre als Suchwort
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
    // ein eigenes steht nur dort, nicht unter seiner Art — auch wenn es Bass ist
    CHECK(window.below(QStringLiteral("Bass")).size() == 15);
    // sein Genre steht im Filter, und der Filter gilt auch fuer es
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

    // ein zweites kommt dazu, waehrend das Fenster offen ist
    Instrument two = bass;
    two.title = QStringLiteral("Anderer");
    REQUIRE(saveOwn(two, QStringLiteral("anderer")));
    window.reread();
    CHECK(window.below(QStringLiteral("My files")) ==
          QStringList{QStringLiteral("user:anderer"), QStringLiteral("user:mein_bass")});
    CHECK(window.selected() == QStringLiteral("user:mein_bass"));  // die Wahl bleibt

    // --- loeschen: nur ein eigenes; es verschwindet auch aus Favorites und Recently used
    REQUIRE(window.select(QStringLiteral("piano")));
    CHECK_FALSE(window.deleteSelected());
    REQUIRE(window.select(QStringLiteral("user:mein_bass")));
    REQUIRE(window.deleteSelected());
    CHECK(window.below(QStringLiteral("My files")) == QStringList{QStringLiteral("user:anderer")});
    CHECK(window.favorites().isEmpty());
    CHECK(window.mostRecent().isEmpty());
    CHECK_FALSE(QFileInfo::exists(ownFile(QStringLiteral("mein_bass"))));
    Instrument fetched;
    CHECK_FALSE(holeInstrument(QStringLiteral("user:mein_bass"), fetched));
}

TEST_CASE("Loop Instruments window in the editor: Browse opens it for the base — Use sets the instrument")
{
    Environment u;
    InstrumentEditor editor;  // nicht gezeigt: kein Fenster
    Loop loop = probe();
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
        reported << was;
        loop = fresh;
        editor.setLoop(loop);  // wie das Panel: die Fassung gilt
    });
    QStringList tones;
    QObject::connect(&editor, &InstrumentEditor::instrumentToneRequested, &editor,
                     [&](const QString& soundRef, int height) { tones << QStringLiteral("%1 %2").arg(soundRef).arg(height); });

    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    auto* row = editor.findChild<QLabel*>(QStringLiteral("instrumentSound"));
    REQUIRE(row != nullptr);
    CHECK(row->text() == QStringLiteral("Piano"));
    CHECK(editor.palette() == nullptr);

    // --- Browse: das Fenster waehlt fuer diese Basis, ihr Instrument ist gewaehlt — ohne Ton
    editor.openPalette(false);
    InstrumentPalette* window = editor.palette();
    REQUIRE(window != nullptr);
    CHECK(window->target() == QStringLiteral("Mel"));
    CHECK(window->selected() == QStringLiteral("piano"));
    CHECK(tones.isEmpty());

    // --- anspielen geht ueber den Editor hinaus; Use setzt das Instrument, ein Schritt fuer Undo
    REQUIRE(window->select(QStringLiteral("strings")));
    REQUIRE(window->audition());
    CHECK(tones == QStringList{QStringLiteral("strings 60")});
    REQUIRE(window->useSelected());
    CHECK(reported == QStringList{QStringLiteral("Change instrument")});
    CHECK(loop.pattern[0].instrument == QStringLiteral("strings"));
    CHECK(row->text() == QStringLiteral("Strings"));
    REQUIRE(window->useSelected());  // dasselbe noch einmal: am Loop aendert sich nichts
    CHECK(reported.size() == 1);

    // --- ein eigenes: in der Zeile steht „(My files)"
    Instrument bass = *findInstrument(QStringLiteral("slap_bass"));
    bass.title = QStringLiteral("Mein Bass");
    REQUIRE(saveOwn(bass, QStringLiteral("mein_bass")));
    window->reread();
    REQUIRE(window->select(QStringLiteral("user:mein_bass")));
    REQUIRE(window->useSelected());
    CHECK(loop.pattern[0].instrument == QStringLiteral("user:mein_bass"));
    CHECK(row->text() == QStringLiteral("Mein Bass (My files)"));

    // --- der Editor zeigt eine andere Basis: das Fenster folgt
    REQUIRE(editor.showState(loop, QStringLiteral("Bass")));
    CHECK(window->target() == QStringLiteral("Bass"));
    editor.openPalette(false);
    CHECK(window->selected() == QStringLiteral("bass"));
    CHECK(editor.palette() == window);  // dasselbe Fenster, kein zweites
}

TEST_CASE("Loop Instruments window in the panel: Ctrl+Z and Ctrl+Y work in the window — Undo and Redo of the program")
{
    // Befund Patrik S115 (Liste 10, P5): nach Use ist das Fenster das aktive, das
    // Kuerzel von Edit → Undo im Hauptfenster kam dort nicht an. Entscheid Z1 a.
    // Ohne gezeigtes Fenster: geprueft ist der Weg vom Kuerzel bis zum Loop, nicht
    // die Taste selbst.
    Environment u;
    ServiceContainer services;
    services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
    ICommandBus* bus = services.tryResolve<ICommandBus>();
    REQUIRE(bus != nullptr);

    LoopPanel panel(services);  // nicht gezeigt: kein Fenster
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

    REQUIRE(window->select(QStringLiteral("strings")));
    REQUIRE(window->useSelected());
    CHECK(instrument() == QStringLiteral("strings"));
    CHECK(bus->undoDescription() == "Change instrument");

    // --- zurueck und wieder vor, vom Fenster aus
    window->undo();
    CHECK(instrument() == QStringLiteral("piano"));
    CHECK(row->text() == QStringLiteral("Piano"));
    window->redo();
    CHECK(instrument() == QStringLiteral("strings"));
    CHECK(row->text() == QStringLiteral("Strings"));

    // --- die beiden Kuerzel am Fenster: Ctrl+Z und Ctrl+Y, sie loesen dasselbe aus
    auto* back = window->findChild<QShortcut*>(QStringLiteral("instrumentPaletteUndo"));
    auto* before = window->findChild<QShortcut*>(QStringLiteral("instrumentPaletteRedo"));
    REQUIRE(back != nullptr);
    REQUIRE(before != nullptr);
    CHECK(back->keys().contains(QKeySequence(Qt::CTRL | Qt::Key_Z)));
    CHECK(before->keys().contains(QKeySequence(Qt::CTRL | Qt::Key_Y)));
    Q_EMIT back->activated();
    CHECK(instrument() == QStringLiteral("piano"));
    Q_EMIT before->activated();
    CHECK(instrument() == QStringLiteral("strings"));

    // --- nichts mehr zurueckzunehmen: es geschieht nichts
    window->undo();
    window->undo();
    window->undo();
    CHECK(instrument() == QStringLiteral("piano"));
}
