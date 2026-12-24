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
struct Umgebung
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    QTemporaryDir tmp;

    Umgebung()
    {
        REQUIRE(tmp.isValid());
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopInstrumentPalette"));
        QSettings().clear();
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
    }
    ~Umgebung()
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

QString kopfText(const InstrumentPalette& fenster, const QString& beginnt)
{
    const auto* baum = fenster.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
    for (int i = 0; i < baum->topLevelItemCount(); ++i)
        if (baum->topLevelItem(i)->text(0).startsWith(beginnt)) return baum->topLevelItem(i)->text(0);
    return {};
}

}  // namespace

TEST_CASE("Loop Instruments-Fenster: der Baum nach Art — waehlen, anspielen, verwenden, Favoriten")
{
    Umgebung u;
    InstrumentPalette fenster;  // nicht gezeigt: kein Fenster
    QStringList toene;
    QObject::connect(&fenster, &InstrumentPalette::toneRequested, &fenster,
                     [&](const QString& nennung, int hoehe) { toene << QStringLiteral("%1 %2").arg(nennung).arg(hoehe); });
    QStringList verwendet;
    QObject::connect(&fenster, &InstrumentPalette::useRequested, &fenster,
                     [&](const QString& nennung) { verwendet << nennung; });

    CHECK(fenster.windowTitle() == QStringLiteral("Instruments"));

    // --- die acht Arten mit ihrer Zahl; Favorites und Recently used gibt es noch nicht;
    //     „My files" steht da und sagt, wie man es fuellt
    const QStringList zeilen = fenster.rows();
    CHECK(zeilen.first() == QStringLiteral("[Keys]"));
    CHECK_FALSE(zeilen.contains(QStringLiteral("[Favorites]")));
    CHECK_FALSE(zeilen.contains(QStringLiteral("[Recently used]")));
    CHECK(zeilen.last() == QStringLiteral("[My files]"));
    // (S123: aus Formen, aus Samples und Drums dazu — wer Instrumente dazulegt, stellt die Zahlen nach,
    // wie in test_LoopInstrument)
    CHECK(fenster.below(QStringLiteral("Keys")).size() == 22);  // S302 (31h-1): zwei Glasfluegel; S244 (34k-9): harpsichord; S192 (34j-8): accordion, harmonium; S181 (34i): vier aus Klasse 1; S178 (34g): drei aus dem Kern bar; S157 (31d-8): grand_piano; S133 (Stufe 23g): die alten als <name>_old
    CHECK(fenster.below(QStringLiteral("Bass")).size() == 15);
    CHECK(fenster.below(QStringLiteral("Lead")).size() == 7);
    CHECK(fenster.below(QStringLiteral("Pads and strings")).size() == 9);
    CHECK(fenster.below(QStringLiteral("Plucked")).size() == 27);  // S262 (GS-4): classical_guitar_6d; S244 (34k-9): concert_harp, classical_guitar, lute, oud
    CHECK(fenster.below(QStringLiteral("Wind")).size() == 12);  // S274 (34m-9): alphorn; S273 (34m-9): trombone, trumpet; S192 (34j-8): melodica, harmonica
    CHECK(fenster.below(QStringLiteral("Percussion")).size() == 20);  // S179 (34h): vier aus dem Kern membrane; S178 (34g): sechs aus bar
    CHECK(fenster.below(QStringLiteral("Drums")).size() == 23);  // S179 (34h): drei aus membrane; Stufe 11f, S123, drei Besen S124
    CHECK(fenster.below(QStringLiteral("Unusual")).size() == 8);
    CHECK(fenster.below(QStringLiteral("My files")).isEmpty());
    CHECK(kopfText(fenster, QStringLiteral("Bass")) == QStringLiteral("Bass  (15)"));
    CHECK(kopfText(fenster, QStringLiteral("My files")) == QStringLiteral("My files"));
    // unter einer Art stehen sie nach Titel
    CHECK(fenster.below(QStringLiteral("Wind")) ==
          QStringList{QStringLiteral("alphorn"), QStringLiteral("alto_flute"), QStringLiteral("alto_sax"), QStringLiteral("brass"),
                      QStringLiteral("shape_flower_flute"), QStringLiteral("flute"), QStringLiteral("harmonica"),
                      QStringLiteral("melodica"), QStringLiteral("sax"), QStringLiteral("shakuhachi"),
                      QStringLiteral("trombone"), QStringLiteral("trumpet")});

    auto* titel = fenster.findChild<QLabel*>(QStringLiteral("instrumentPaletteTitle"));
    auto* satz = fenster.findChild<QLabel*>(QStringLiteral("instrumentPaletteDescription"));
    auto* ziel = fenster.findChild<QLabel*>(QStringLiteral("instrumentPaletteTarget"));
    auto* use = fenster.findChild<QPushButton*>(QStringLiteral("instrumentPaletteUse"));
    auto* play = fenster.findChild<QPushButton*>(QStringLiteral("instrumentPalettePlay"));
    auto* favorit = fenster.findChild<QToolButton*>(QStringLiteral("instrumentPaletteFavorite"));
    REQUIRE(titel != nullptr);
    REQUIRE(satz != nullptr);
    REQUIRE(ziel != nullptr);
    REQUIRE(use != nullptr);
    REQUIRE(play != nullptr);
    REQUIRE(favorit != nullptr);

    // --- das Fenster auf eine Art stellen (K3 a: aus einer Drum-Spur steht es auf Drums): ihr Kopf
    //     klappt auf; eine Art, unter der nichts steht, hat keinen Kopf
    {
        auto* baum = fenster.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
        REQUIRE(baum != nullptr);
        QTreeWidgetItem* bass = nullptr;
        for (int i = 0; i < baum->topLevelItemCount(); ++i)
            if (baum->topLevelItem(i)->text(0).startsWith(QStringLiteral("Bass"))) bass = baum->topLevelItem(i);
        REQUIRE(bass != nullptr);
        bass->setExpanded(false);
        CHECK(fenster.showKind(QStringLiteral("bass")));
        CHECK(bass->isExpanded());
        fenster.setSearch(QStringLiteral("gibt es ganz sicher nicht"));
        CHECK_FALSE(fenster.showKind(QStringLiteral("bass")));
        fenster.setSearch(QString());
        CHECK(fenster.selected().isEmpty());  // stellen waehlt nichts
    }

    // --- nichts gewaehlt, kein Muster offen
    CHECK(fenster.selected().isEmpty());
    CHECK_FALSE(play->isEnabled());
    CHECK_FALSE(use->isEnabled());
    CHECK(ziel->text() == QStringLiteral("Open an instrument pattern to use an instrument"));
    CHECK_FALSE(fenster.audition());
    CHECK_FALSE(fenster.useSelected());

    // --- waehlen: unten Titel, Art, Genres und der Satz; ein Bass spielt tief
    CHECK_FALSE(fenster.select(QStringLiteral("tuba")));
    REQUIRE(fenster.select(QStringLiteral("slap_bass")));
    CHECK(fenster.selected() == QStringLiteral("slap_bass"));
    CHECK(titel->text() == QStringLiteral("<b>Slap Bass</b> · Bass · Funk"));
    CHECK(satz->text() == findInstrument(QStringLiteral("slap_bass"))->description + QStringLiteral(" 3 layers."));
    CHECK(InstrumentPalette::pitchForKind(QStringLiteral("bass")) == 36);
    CHECK(InstrumentPalette::pitchForKind(QStringLiteral("keys")) == 60);
    CHECK(InstrumentPalette::pitchForKind(QString()) == 60);
    CHECK(fenster.previewPitch() == 36);
    CHECK(play->isEnabled());
    CHECK_FALSE(use->isEnabled());  // weiter ohne Muster
    CHECK(toene.isEmpty());         // waehlen allein spielt nicht — das tut der Klick

    // --- anspielen: Play und die gewaehlte Tonhoehe; ein anderes Instrument stellt sie zurueck
    play->click();
    CHECK(toene == QStringList{QStringLiteral("slap_bass 36")});
    fenster.setPreviewPitch(48);
    REQUIRE(fenster.audition());
    CHECK(toene.last() == QStringLiteral("slap_bass 48"));
    REQUIRE(fenster.select(QStringLiteral("piano")));
    CHECK(fenster.previewPitch() == 60);
    // ein Instrument ohne Genre: nur Art (bis S136 die Guitar — seither steht sie in strum_demo, Folk)
    REQUIRE(fenster.select(QStringLiteral("violin")));
    CHECK(titel->text() == QStringLiteral("<b>Violin</b> · Pads and strings"));
    CHECK(satz->text().endsWith(QStringLiteral(" 1 layer.")));

    // --- verwenden: nur mit einem Muster; es rueckt in Recently used, die Wahl bleibt
    REQUIRE(fenster.select(QStringLiteral("piano")));
    fenster.setTarget(QStringLiteral("Mel"));
    CHECK(ziel->text() == QStringLiteral("For pattern: Mel"));
    CHECK(use->isEnabled());
    use->click();
    CHECK(verwendet == QStringList{QStringLiteral("piano")});
    CHECK(fenster.mostRecent() == QStringList{QStringLiteral("piano")});
    CHECK(fenster.below(QStringLiteral("Recently used")) == QStringList{QStringLiteral("piano")});
    CHECK(fenster.selected() == QStringLiteral("piano"));
    REQUIRE(fenster.select(QStringLiteral("strings")));
    REQUIRE(fenster.useSelected());
    REQUIRE(fenster.select(QStringLiteral("piano")));
    REQUIRE(fenster.useSelected());  // noch einmal: rueckt nach vorn, steht nicht doppelt
    CHECK(fenster.mostRecent() == QStringList{QStringLiteral("piano"), QStringLiteral("strings")});

    // --- Favoriten
    CHECK_FALSE(favorit->isChecked());
    favorit->click();
    CHECK(fenster.isFavorite(QStringLiteral("piano")));
    CHECK(fenster.below(QStringLiteral("Favorites")) == QStringList{QStringLiteral("piano")});
    CHECK(fenster.rows().first() == QStringLiteral("[Favorites]"));
    CHECK(favorit->isChecked());
    // Knopf und Ueberschrift tragen den Stern, wie in der Effect Palette (S116)
    CHECK(favorit->text() == QString::fromUtf8("★"));
    {
        auto* baum = fenster.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
        REQUIRE(baum != nullptr);
        CHECK(baum->topLevelItem(0)->text(0) == QString::fromUtf8("★ Favorites  (1)"));
        CHECK(baum->topLevelItem(1)->text(0) == QStringLiteral("Recently used  (2)"));
    }
    REQUIRE(fenster.select(QStringLiteral("strings")));
    CHECK_FALSE(favorit->isChecked());
    fenster.setFavorite(true);
    CHECK(fenster.favorites() == QStringList{QStringLiteral("piano"), QStringLiteral("strings")});
    fenster.setFavorite(false);
    CHECK(fenster.favorites() == QStringList{QStringLiteral("piano")});

    // --- die App merkt beides: ein neues Fenster zeigt es wieder
    {
        InstrumentPalette zweites;
        CHECK(zweites.favorites() == QStringList{QStringLiteral("piano")});
        CHECK(zweites.mostRecent() == QStringList{QStringLiteral("piano"), QStringLiteral("strings")});
        CHECK(zweites.below(QStringLiteral("Favorites")) == QStringList{QStringLiteral("piano")});
    }

    // --- Recently used traegt hoechstens acht
    for (const char* name : {"bass", "guitar", "lead", "organ", "violin", "bell", "flute", "sax", "brass"})
    {
        REQUIRE(fenster.select(QString::fromLatin1(name)));
        REQUIRE(fenster.useSelected());
    }
    CHECK(fenster.mostRecent().size() == InstrumentPalette::kMostRecentMax);
    CHECK(fenster.mostRecent().first() == QStringLiteral("brass"));
    CHECK_FALSE(fenster.mostRecent().contains(QStringLiteral("piano")));  // das aelteste fiel heraus

    if (const QString bild = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_PALETTE_BILD"); !bild.isEmpty())
    {
        REQUIRE(fenster.select(QStringLiteral("slap_bass")));
        fenster.resize(440, 760);
        CHECK(fenster.grab().toImage().save(bild));
    }
}

TEST_CASE("Loop Instruments-Fenster: Suche und Genre — was nicht passt, verschwindet samt Kopf")
{
    Umgebung u;
    InstrumentPalette fenster;
    auto* genre = fenster.findChild<QComboBox*>(QStringLiteral("instrumentPaletteGenre"));
    REQUIRE(genre != nullptr);
    // „All" und die Genres, die die Instrumente tragen
    CHECK(genre->itemText(0) == QStringLiteral("All"));
    CHECK(genre->count() == knownGenres().size() + 1);
    CHECK(knownGenres().size() == 32);  // S261: Ragtime (die Rags von Joplin); S123: Chillout, Electronica, Jazz, World aus make_showcase.py; S133: Classical (pizzicato_demo); S136: Folk (strum_demo); S182: Fusion (make_modelled_loops.py)
    CHECK(knownGenres().contains(QStringLiteral("Funk")));

    // --- Genre: die vier aus dem Funk-Loop, je unter ihrer Art
    fenster.setGenre(QStringLiteral("Funk"));
    CHECK(fenster.rows() ==
          QStringList{QStringLiteral("[Keys]"), QStringLiteral("clavinet"), QStringLiteral("[Bass]"),
                      QStringLiteral("slap_bass"), QStringLiteral("[Plucked]"), QStringLiteral("muted_guitar"),
                      QStringLiteral("[Wind]"), QStringLiteral("brass")});
    CHECK(kopfText(fenster, QStringLiteral("Bass")) == QStringLiteral("Bass  (1)"));
    // ein weggefiltertes laesst sich nicht waehlen
    CHECK_FALSE(fenster.select(QStringLiteral("piano")));
    REQUIRE(fenster.select(QStringLiteral("slap_bass")));

    // --- dazu die Suche: beides muss passen
    fenster.setSearch(QStringLiteral("string"));
    CHECK(fenster.rows().contains(QStringLiteral("slap_bass")));   // „A plucked string …"
    CHECK(fenster.rows().contains(QStringLiteral("clavinet")));
    CHECK_FALSE(fenster.rows().contains(QStringLiteral("brass")));
    fenster.setSearch(QStringLiteral("brass"));
    CHECK(fenster.rows() == QStringList{QStringLiteral("[Wind]"), QStringLiteral("brass")});
    // das gewaehlte ist jetzt weggefiltert: nichts ist gewaehlt
    CHECK(fenster.selected().isEmpty());

    // --- nur die Suche: Titel, Art, Genre, Beschreibung; mehrere Worte muessen alle vorkommen
    fenster.setGenre(QString());
    fenster.setSearch(QStringLiteral("PLUCK"));
    const QStringList gezupft = fenster.rows();
    for (const char* da : {"pluck", "trance_pluck", "guitar", "nylon_guitar", "slap_bass", "upright_bass"})
    {
        CAPTURE(da);
        CHECK(gezupft.contains(QString::fromLatin1(da)));
    }
    CHECK_FALSE(gezupft.contains(QStringLiteral("piano")));
    CHECK_FALSE(gezupft.contains(QStringLiteral("[My files]")));  // gefiltert und leer: der Kopf ist weg
    fenster.setSearch(QStringLiteral("bass sub"));
    CHECK(fenster.rows().contains(QStringLiteral("sub_bass")));
    CHECK(fenster.rows().contains(QStringLiteral("reese_bass")));
    CHECK_FALSE(fenster.rows().contains(QStringLiteral("slap_bass")));
    fenster.setSearch(QStringLiteral("trance"));  // ein Genre als Suchwort
    CHECK(fenster.rows().contains(QStringLiteral("super_saw")));
    fenster.setSearch(QStringLiteral("gibt es nicht"));
    CHECK(fenster.rows().isEmpty());
    fenster.setSearch(QString());
    CHECK(fenster.below(QStringLiteral("Bass")).size() == 15);
    CHECK(fenster.rows().last() == QStringLiteral("[My files]"));
}

TEST_CASE("Loop Instruments-Fenster: My files — die eigenen aus dem Benutzerordner, loeschen")
{
    Umgebung u;
    Instrument bass = *findInstrument(QStringLiteral("slap_bass"));
    bass.title = QStringLiteral("Mein Bass");
    bass.genres = {QStringLiteral("Funk"), QStringLiteral("Garage")};
    REQUIRE(saveOwn(bass, QStringLiteral("mein_bass")));

    InstrumentPalette fenster;
    CHECK(fenster.below(QStringLiteral("My files")) == QStringList{QStringLiteral("user:mein_bass")});
    CHECK(kopfText(fenster, QStringLiteral("My files")) == QStringLiteral("My files  (1)"));
    // ein eigenes steht nur dort, nicht unter seiner Art — auch wenn es Bass ist
    CHECK(fenster.below(QStringLiteral("Bass")).size() == 15);
    // sein Genre steht im Filter, und der Filter gilt auch fuer es
    auto* genre = fenster.findChild<QComboBox*>(QStringLiteral("instrumentPaletteGenre"));
    CHECK(genre->findData(QStringLiteral("Garage")) > 0);
    fenster.setGenre(QStringLiteral("Garage"));
    CHECK(fenster.rows() == QStringList{QStringLiteral("[My files]"), QStringLiteral("user:mein_bass")});
    fenster.setGenre(QString());

    REQUIRE(fenster.select(QStringLiteral("user:mein_bass")));
    CHECK(fenster.findChild<QLabel*>(QStringLiteral("instrumentPaletteTitle"))->text() ==
          QStringLiteral("<b>Mein Bass</b> · Bass · Funk, Garage · My files (mein_bass.lvinst)"));
    CHECK(fenster.previewPitch() == 36);
    fenster.setFavorite(true);
    fenster.setTarget(QStringLiteral("Mel"));
    REQUIRE(fenster.useSelected());
    CHECK(fenster.below(QStringLiteral("Favorites")) == QStringList{QStringLiteral("user:mein_bass")});

    // ein zweites kommt dazu, waehrend das Fenster offen ist
    Instrument zwei = bass;
    zwei.title = QStringLiteral("Anderer");
    REQUIRE(saveOwn(zwei, QStringLiteral("anderer")));
    fenster.reread();
    CHECK(fenster.below(QStringLiteral("My files")) ==
          QStringList{QStringLiteral("user:anderer"), QStringLiteral("user:mein_bass")});
    CHECK(fenster.selected() == QStringLiteral("user:mein_bass"));  // die Wahl bleibt

    // --- loeschen: nur ein eigenes; es verschwindet auch aus Favorites und Recently used
    REQUIRE(fenster.select(QStringLiteral("piano")));
    CHECK_FALSE(fenster.deleteSelected());
    REQUIRE(fenster.select(QStringLiteral("user:mein_bass")));
    REQUIRE(fenster.deleteSelected());
    CHECK(fenster.below(QStringLiteral("My files")) == QStringList{QStringLiteral("user:anderer")});
    CHECK(fenster.favorites().isEmpty());
    CHECK(fenster.mostRecent().isEmpty());
    CHECK_FALSE(QFileInfo::exists(ownFile(QStringLiteral("mein_bass"))));
    Instrument geholt;
    CHECK_FALSE(holeInstrument(QStringLiteral("user:mein_bass"), geholt));
}

TEST_CASE("Loop Instruments-Fenster im Editor: Browse oeffnet es fuer die Basis — Use setzt das Instrument")
{
    Umgebung u;
    InstrumentEditor editor;  // nicht gezeigt: kein Fenster
    Loop loop = probe();
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);  // wie das Panel: die Fassung gilt
    });
    QStringList toene;
    QObject::connect(&editor, &InstrumentEditor::instrumentToneRequested, &editor,
                     [&](const QString& nennung, int hoehe) { toene << QStringLiteral("%1 %2").arg(nennung).arg(hoehe); });

    REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
    auto* zeile = editor.findChild<QLabel*>(QStringLiteral("instrumentSound"));
    REQUIRE(zeile != nullptr);
    CHECK(zeile->text() == QStringLiteral("Piano"));
    CHECK(editor.palette() == nullptr);

    // --- Browse: das Fenster waehlt fuer diese Basis, ihr Instrument ist gewaehlt — ohne Ton
    editor.openPalette(false);
    InstrumentPalette* fenster = editor.palette();
    REQUIRE(fenster != nullptr);
    CHECK(fenster->target() == QStringLiteral("Mel"));
    CHECK(fenster->selected() == QStringLiteral("piano"));
    CHECK(toene.isEmpty());

    // --- anspielen geht ueber den Editor hinaus; Use setzt das Instrument, ein Schritt fuer Undo
    REQUIRE(fenster->select(QStringLiteral("strings")));
    REQUIRE(fenster->audition());
    CHECK(toene == QStringList{QStringLiteral("strings 60")});
    REQUIRE(fenster->useSelected());
    CHECK(gemeldet == QStringList{QStringLiteral("Change instrument")});
    CHECK(loop.pattern[0].instrument == QStringLiteral("strings"));
    CHECK(zeile->text() == QStringLiteral("Strings"));
    REQUIRE(fenster->useSelected());  // dasselbe noch einmal: am Loop aendert sich nichts
    CHECK(gemeldet.size() == 1);

    // --- ein eigenes: in der Zeile steht „(My files)"
    Instrument bass = *findInstrument(QStringLiteral("slap_bass"));
    bass.title = QStringLiteral("Mein Bass");
    REQUIRE(saveOwn(bass, QStringLiteral("mein_bass")));
    fenster->reread();
    REQUIRE(fenster->select(QStringLiteral("user:mein_bass")));
    REQUIRE(fenster->useSelected());
    CHECK(loop.pattern[0].instrument == QStringLiteral("user:mein_bass"));
    CHECK(zeile->text() == QStringLiteral("Mein Bass (My files)"));

    // --- der Editor zeigt eine andere Basis: das Fenster folgt
    REQUIRE(editor.showState(loop, QStringLiteral("Bass")));
    CHECK(fenster->target() == QStringLiteral("Bass"));
    editor.openPalette(false);
    CHECK(fenster->selected() == QStringLiteral("bass"));
    CHECK(editor.palette() == fenster);  // dasselbe Fenster, kein zweites
}

TEST_CASE("Loop Instruments-Fenster im Panel: Ctrl+Z und Ctrl+Y gelten im Fenster — Undo und Redo des Programms")
{
    // Befund Patrik S115 (Liste 10, P5): nach Use ist das Fenster das aktive, das
    // Kuerzel von Edit → Undo im Hauptfenster kam dort nicht an. Entscheid Z1 a.
    // Ohne gezeigtes Fenster: geprueft ist der Weg vom Kuerzel bis zum Loop, nicht
    // die Taste selbst.
    Umgebung u;
    ServiceContainer dienste;
    dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
    ICommandBus* bus = dienste.tryResolve<ICommandBus>();
    REQUIRE(bus != nullptr);

    LoopPanel panel(dienste);  // nicht gezeigt: kein Fenster
    panel.fresh();
    panel.setLoop(probe());
    REQUIRE(panel.openEditor(QStringLiteral("Mel"), false));
    InstrumentEditor* editor = panel.instrumentEditor();
    REQUIRE(editor != nullptr);
    editor->openPalette(false);
    InstrumentPalette* fenster = editor->palette();
    REQUIRE(fenster != nullptr);
    auto* zeile = editor->findChild<QLabel*>(QStringLiteral("instrumentSound"));
    REQUIRE(zeile != nullptr);
    const auto instrument = [&] { return panel.loop().findPattern(QStringLiteral("Mel"))->instrument; };

    REQUIRE(fenster->select(QStringLiteral("strings")));
    REQUIRE(fenster->useSelected());
    CHECK(instrument() == QStringLiteral("strings"));
    CHECK(bus->undoDescription() == "Change instrument");

    // --- zurueck und wieder vor, vom Fenster aus
    fenster->undo();
    CHECK(instrument() == QStringLiteral("piano"));
    CHECK(zeile->text() == QStringLiteral("Piano"));
    fenster->redo();
    CHECK(instrument() == QStringLiteral("strings"));
    CHECK(zeile->text() == QStringLiteral("Strings"));

    // --- die beiden Kuerzel am Fenster: Ctrl+Z und Ctrl+Y, sie loesen dasselbe aus
    auto* zurueck = fenster->findChild<QShortcut*>(QStringLiteral("instrumentPaletteUndo"));
    auto* vor = fenster->findChild<QShortcut*>(QStringLiteral("instrumentPaletteRedo"));
    REQUIRE(zurueck != nullptr);
    REQUIRE(vor != nullptr);
    CHECK(zurueck->keys().contains(QKeySequence(Qt::CTRL | Qt::Key_Z)));
    CHECK(vor->keys().contains(QKeySequence(Qt::CTRL | Qt::Key_Y)));
    Q_EMIT zurueck->activated();
    CHECK(instrument() == QStringLiteral("piano"));
    Q_EMIT vor->activated();
    CHECK(instrument() == QStringLiteral("strings"));

    // --- nichts mehr zurueckzunehmen: es geschieht nichts
    fenster->undo();
    fenster->undo();
    fenster->undo();
    CHECK(instrument() == QStringLiteral("piano"));
}
