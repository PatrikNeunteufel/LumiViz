/**
 * @file test_LoopKitFenster.cpp
 * @brief Loop, Stufe 21c: das Fenster Kits (docs/audio/Loop_Konzept.md §4l,
 *        Entscheide K7 a, K8 a, Patrik S123)
 *
 * Ohne Ton und ohne gezeigtes Fenster; eigene Kits in einem Wegwerf-Ordner,
 * die mitgelieferten aus dem Repo, eigene Einstellungen (`LumiVizTest` /
 * `LoopKitFenster`). `LUMIVIZ_KIT_FENSTER_BILD=<datei.png>` legt zwei Bilder
 * ab: ein mitgeliefertes Kit und (mit `_mine`) ein eigenes.
 */

#include <doctest.h>

#include "loop/DrumEditor.hpp"
#include "loop/DrumKit.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/KitWindow.hpp"
#include "loop/SoundSelection.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include "LoopWithoutEngine.hpp"  // mitgelieferteLoops

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeWidget>

#include <vector>

using namespace lumi::loop;

namespace
{

struct EigeneEinstellungen
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    EigeneEinstellungen()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopKitFenster"));
        QSettings().clear();
    }
    ~EigeneEinstellungen()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Ein Loop mit einem Drum-Muster „Grund" (Kick, Snare), das `kit` nennt.
Loop loopMitKit(const QString& kit)
{
    Loop loop;
    Pattern grund;
    grund.name = QStringLiteral("Grund");
    grund.bars = 4;
    grund.kit = kit;
    grund.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
                    {QStringLiteral("Snare"), QStringLiteral("kit:snare"), 0.8, 0.0, false}};
    grund.rows = {std::vector<double>(64, 0.0), std::vector<double>(64, 0.0)};
    grund.rows[0][0] = 1.0;
    grund.rows[1][4] = 1.0;
    loop.pattern = {grund};
    loop.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("Grund"), 0, 1}}}};
    return loop;
}

}  // namespace

TEST_SUITE("LoopKitFenster")
{
    TEST_CASE("Kits 21c: Liste, mitgeliefert schreibgeschuetzt, Duplicate, Rename, Delete")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString ordner = QDir(tmp.path()).filePath(QStringLiteral("kits"));
        setOwnKitFolderForTests(ordner);

        KitWindow fenster;
        int geschrieben = 0;
        int geaendertListe = 0;
        QObject::connect(&fenster, &KitWindow::saved, &fenster, [&] { ++geschrieben; });
        QObject::connect(&fenster, &KitWindow::kitsChanged, &fenster, [&] { ++geaendertListe; });

        // --- ein mitgeliefertes Kit: offen, mit Schloss, nichts zu aendern
        fenster.openFile(QStringLiteral("808"));
        CHECK(fenster.soundRef() == QStringLiteral("808"));
        CHECK(fenster.kit().title == QStringLiteral("808"));
        CHECK(fenster.isWriteProtected());
        CHECK(fenster.hintLine() == QStringLiteral("Built-in, read-only — Duplicate makes your own copy"));
        const QStringList liste = fenster.listRows();
        CHECK(liste.first() == QStringLiteral("[Built-in kits]"));
        CHECK(liste.contains(QStringLiteral("*808")));
        CHECK(liste.contains(QStringLiteral("classic")));
        CHECK_FALSE(liste.contains(QStringLiteral("[My kits]")));  // noch keine eigenen
        CHECK(liste.size() == 1 + static_cast<int>(bundledKits().size()));
        CHECK_FALSE(fenster.list()->currentItem()->icon(0).isNull());  // das Schloss
        REQUIRE(fenster.table()->rowCount() == 8);
        CHECK(fenster.table()->item(0, 0)->text() == QStringLiteral("kick"));
        CHECK(fenster.table()->item(7, 0)->text() == QStringLiteral("crash"));
        CHECK_FALSE(fenster.soundSelection(1)->isEnabled());
        CHECK_FALSE(fenster.setLoudness(1, 0.3));
        CHECK_FALSE(fenster.setSound(1, QStringLiteral("kit:snare")));
        CHECK(fenster.addRole(QStringLiteral("fx")) == -1);
        CHECK_FALSE(fenster.removeRole(0));
        CHECK_FALSE(fenster.openPalette(0, false));
        CHECK(fenster.save().isEmpty());
        CHECK_FALSE(fenster.renameTo(QStringLiteral("Mein 808")));
        CHECK_FALSE(fenster.deleteKit());
        CHECK_FALSE(fenster.changed());
        CHECK_FALSE(fenster.findChild<QPushButton*>(QStringLiteral("kitsSave"))->isEnabled());
        CHECK_FALSE(fenster.findChild<QPushButton*>(QStringLiteral("kitsRename"))->isEnabled());
        CHECK(fenster.findChild<QPushButton*>(QStringLiteral("kitsDuplicate"))->isEnabled());
        // die Auswahl Sound nennt, was die Rolle spielt: ein Instrument bzw. ein Sample; kein Record sample...
        CHECK(fenster.soundLines(0).first() == QStringLiteral("instrument:drum_kick_808"));
        CHECK(fenster.soundSelection(1)->currentData().toString() == QStringLiteral("lib:snare_808"));
        CHECK(fenster.soundLines(1).contains(QStringLiteral("[Samples]")));
        CHECK(fenster.soundLines(1).contains(QStringLiteral("Sample file...")));
        CHECK_FALSE(fenster.soundLines(1).contains(QStringLiteral("Record sample...")));

        // ein Kit, das es nicht gibt: das erste der Liste
        fenster.openFile(QStringLiteral("gibt_es_nicht"));
        CHECK(fenster.soundRef() == bundledKits().front().name);
        CHECK_FALSE(fenster.select(QStringLiteral("gibt_es_nicht")));
        REQUIRE(fenster.select(QStringLiteral("808")));

        // --- Duplicate: eine eigene Kopie, sofort geschrieben und offen
        CHECK(fenster.duplicate() == QStringLiteral("user:808_copy"));
        CHECK(geaendertListe == 1);
        CHECK(QFileInfo::exists(QDir(ordner).filePath(QStringLiteral("808_copy.lvkit"))));
        CHECK(fenster.soundRef() == QStringLiteral("user:808_copy"));
        CHECK(fenster.kit().title == QStringLiteral("808 copy"));
        CHECK_FALSE(fenster.isWriteProtected());
        CHECK(fenster.hintLine().isEmpty());
        CHECK(fenster.kit().sounds.size() == 8);
        CHECK(fenster.listRows().contains(QStringLiteral("[My kits]")));
        CHECK(fenster.listRows().last() == QStringLiteral("*user:808_copy"));
        CHECK(fenster.list()->currentItem()->icon(0).isNull());  // ein eigenes: kein Schloss
        CHECK(fenster.soundSelection(1)->isEnabled());
        // noch einmal: die naechste Nummer
        REQUIRE(fenster.select(QStringLiteral("808")));
        CHECK(fenster.duplicate() == QStringLiteral("user:808_copy_2"));
        CHECK(fenster.kit().title == QStringLiteral("808 copy 2"));

        // --- Rename: der Titel aendert sich, die Datei behaelt ihren Namen
        REQUIRE(fenster.select(QStringLiteral("user:808_copy")));
        CHECK_FALSE(fenster.renameTo(QStringLiteral("   ")));
        REQUIRE(fenster.renameTo(QStringLiteral("Mein 808")));
        CHECK(geschrieben == 1);
        CHECK(fenster.soundRef() == QStringLiteral("user:808_copy"));
        DrumKit gelesen;
        REQUIRE(holeKit(QStringLiteral("user:808_copy"), gelesen));
        CHECK(gelesen.title == QStringLiteral("Mein 808"));
        CHECK(fenster.list()->currentItem()->text(0) == QStringLiteral("Mein 808"));
        // eine Aenderung von Hand bleibt beim Rename offen, ungespeichert
        REQUIRE(fenster.setLoudness(0, 0.5));
        REQUIRE(fenster.renameTo(QStringLiteral("Mein 808 neu")));
        CHECK(fenster.changed());
        REQUIRE(holeKit(QStringLiteral("user:808_copy"), gelesen));
        CHECK(gelesen.title == QStringLiteral("Mein 808 neu"));
        DrumKit original;  // das Volume steht seit Stufe 27d aus der Messung (make_kits.py), nicht als Zahl hier
        REQUIRE(holeKit(QStringLiteral("808"), original));
        CHECK(gelesen.sounds[0].loudness == doctest::Approx(original.sounds[0].loudness));  // geschrieben ist, was gespeichert war
        REQUIRE(fenster.undo());  // Undo nimmt die Aenderung, nicht den Titel
        CHECK(fenster.kit().title == QStringLiteral("Mein 808 neu"));
        CHECK_FALSE(fenster.changed());

        // --- Delete: die Datei ist weg, das erste der Liste ist offen
        REQUIRE(fenster.select(QStringLiteral("user:808_copy_2")));
        REQUIRE(fenster.deleteKit());
        CHECK_FALSE(QFileInfo::exists(QDir(ordner).filePath(QStringLiteral("808_copy_2.lvkit"))));
        CHECK(fenster.soundRef() == bundledKits().front().name);
        CHECK_FALSE(fenster.listRows().contains(QStringLiteral("user:808_copy_2")));
        CHECK(fenster.listRows().contains(QStringLiteral("user:808_copy")));
        setOwnKitFolderForTests(QString());
    }

    TEST_CASE("Kits 21c: Rollen bearbeiten — Sound, Volume, Pan, Add role, Remove role, Undo, Save, anspielen")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnKitFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("kits")));

        KitWindow fenster;
        fenster.setKitSounds({QStringLiteral("kit:kick"), QStringLiteral("kit:snare"), QStringLiteral("kit:clap")});
        std::vector<std::vector<Track>> angespielt;
        QObject::connect(&fenster, &KitWindow::auditionRequested, &fenster,
                         [&](const std::vector<Track>& spuren) { angespielt.push_back(spuren); });
        int geschrieben = 0;
        QObject::connect(&fenster, &KitWindow::saved, &fenster, [&] { ++geschrieben; });
        fenster.openFile(QStringLiteral("classic"));
        REQUIRE(fenster.duplicate() == QStringLiteral("user:classic_copy"));
        const DrumKit start = fenster.kit();
        REQUIRE(start.sounds.size() == 6);  // kick, snare, clap, hat, open hat, tom 1
        CHECK_FALSE(fenster.canUndo());

        // --- Sound, Volume, Pan: je ein Schritt fuer Undo
        REQUIRE(fenster.setSound(1, QStringLiteral("kit:clap")));
        CHECK(fenster.kit().sounds[1].sound == QStringLiteral("kit:clap"));
        CHECK(fenster.soundSelection(1)->currentData().toString() == QStringLiteral("kit:clap"));
        CHECK_FALSE(fenster.setSound(1, QStringLiteral("kit:clap")));  // dasselbe noch einmal: kein Schritt
        REQUIRE(fenster.setLoudness(1, 0.25));
        REQUIRE(fenster.setPan(1, -0.5));
        CHECK(fenster.kit().sounds[1].loudness == doctest::Approx(0.25));
        CHECK(fenster.kit().sounds[1].pan == doctest::Approx(-0.5));
        auto* tabelle = fenster.table();
        CHECK(qobject_cast<QSlider*>(tabelle->cellWidget(1, 2))->value() == 25);
        CHECK(qobject_cast<QSlider*>(tabelle->cellWidget(1, 3))->value() == -50);
        REQUIRE(fenster.setLoudness(1, 7.0));  // in den Grenzen
        CHECK(fenster.kit().sounds[1].loudness == doctest::Approx(1.0));
        CHECK(fenster.changed());
        CHECK(fenster.windowTitle().endsWith(QStringLiteral(" *")));
        CHECK(fenster.findChild<QPushButton*>(QStringLiteral("kitsSave"))->isEnabled());
        // ein Instrument: Note nach seiner Art, Length 250 ms; ein Klang danach nimmt es wieder weg
        REQUIRE(fenster.setInstrument(2, QStringLiteral("drum_clap")));
        CHECK(fenster.kit().sounds[2].instrument == QStringLiteral("drum_clap"));
        CHECK(fenster.kit().sounds[2].height == 36);
        CHECK(fenster.kit().sounds[2].durationMs == kTrackDurationMs);
        CHECK(fenster.soundLines(2).first() == QStringLiteral("instrument:drum_clap"));
        // die Auswahl ist ein und dieselbe Zeile geblieben (an Ort und Stelle nachgestellt)
        SoundSelection* auswahl2 = fenster.soundSelection(2);
        REQUIRE(fenster.setSound(2, QStringLiteral("kit:clap")));
        CHECK(fenster.soundSelection(2) == auswahl2);
        CHECK(fenster.kit().sounds[2].instrument.isEmpty());

        // --- Instrument... oeffnet das Fenster Instruments fuer die Rolle; Use setzt es
        REQUIRE(fenster.openPalette(0, false));
        InstrumentPalette* palette = fenster.instrumentWindow();
        REQUIRE(palette != nullptr);
        REQUIRE(palette->select(QStringLiteral("drum_kick_808")));
        REQUIRE(palette->useSelected());
        CHECK(fenster.kit().sounds[0].instrument == QStringLiteral("drum_kick_808"));
        // Ctrl+Z im Fenster Instruments: das Undo des Kits
        palette->undo();
        CHECK(fenster.kit().sounds[0].instrument == start.sounds[0].instrument);
        palette->redo();
        CHECK(fenster.kit().sounds[0].instrument == QStringLiteral("drum_kick_808"));

        // --- Add role: je Art die naechste Nummer, an ihren Platz
        const QStringList frei = fenster.freeRoles();
        CHECK(frei.contains(QStringLiteral("kick 2")));
        CHECK(frei.contains(QStringLiteral("tom 2")));
        CHECK(frei.contains(QStringLiteral("ride")));
        CHECK(frei.contains(QStringLiteral("perc 1")));
        CHECK_FALSE(frei.contains(QStringLiteral("tom 1")));
        // der Knopf Add role ▾: sein Menue nennt beim Aufklappen genau diese Rollen
        auto* neuKnopf = fenster.findChild<QPushButton*>(QStringLiteral("kitsAddRole"));
        REQUIRE(neuKnopf != nullptr);
        REQUIRE(neuKnopf->menu() != nullptr);
        Q_EMIT neuKnopf->menu()->aboutToShow();
        QStringList imMenue;
        for (const QAction* eintrag : neuKnopf->menu()->actions()) imMenue << eintrag->text();
        CHECK(imMenue == frei);
        CHECK(fenster.addRole(QStringLiteral("snare")) == -1);  // schon da
        CHECK(fenster.addRole(QStringLiteral("cowbell")) == -1);  // keine Rolle
        const int ride = fenster.addRole(QStringLiteral("ride"));
        CHECK(ride == 5);  // nach open hat, vor tom 1 (die Reihenfolge der Arten)
        CHECK(fenster.row() == ride);
        CHECK(tabelle->item(ride, 0)->text() == QStringLiteral("ride"));
        CHECK(fenster.kit().sounds[static_cast<std::size_t>(ride)].sound.isEmpty());
        CHECK(fenster.soundLines(ride).first() == QStringLiteral("(none)"));
        CHECK_FALSE(fenster.playRole(ride));  // spielt nichts
        CHECK_FALSE(qobject_cast<QToolButton*>(tabelle->cellWidget(ride, 4))->isEnabled());
        REQUIRE(fenster.setSound(ride, QStringLiteral("kit:hat_open")));
        CHECK(fenster.addRole(QStringLiteral("perc 1")) == 7);  // ganz hinten nach tom 1
        CHECK(fenster.kit().sounds.size() == 8);
        // --- Remove role
        REQUIRE(fenster.removeRole(7));
        CHECK(fenster.kit().sounds.size() == 7);
        CHECK_FALSE(fenster.removeRole(9));

        // --- Undo bis zum Anfang, Redo bis zum Ende
        const DrumKit ende = fenster.kit();
        int schritte = 0;
        while (fenster.undo()) ++schritte;
        CHECK(fenster.kit() == start);
        CHECK_FALSE(fenster.changed());
        CHECK(tabelle->rowCount() == 6);
        for (int n = 0; n < schritte; ++n) REQUIRE(fenster.redo());
        CHECK(fenster.kit() == ende);
        CHECK_FALSE(fenster.redo());
        // eine neue Aenderung nimmt Redo weg
        REQUIRE(fenster.undo());
        REQUIRE(fenster.setPan(0, 0.1));
        CHECK_FALSE(fenster.canRedo());

        // --- Save: die Datei traegt den Stand, Undo bleibt danach moeglich
        const DrumKit gespeichert = fenster.kit();
        CHECK(fenster.save() == QStringLiteral("user:classic_copy"));
        CHECK(geschrieben == 1);
        CHECK_FALSE(fenster.changed());
        DrumKit gelesen;
        REQUIRE(holeKit(QStringLiteral("user:classic_copy"), gelesen));
        CHECK(gelesen == gespeichert);
        CHECK(fenster.canUndo());

        // --- ▶ und Play all: Spuren mit Klang, Volume und Pan der Rolle
        REQUIRE(fenster.playRole(1));
        REQUIRE(angespielt.size() == 1);
        REQUIRE(angespielt[0].size() == 1);
        CHECK(angespielt[0][0].sound == QStringLiteral("kit:clap"));
        CHECK(angespielt[0][0].role == QStringLiteral("snare"));
        CHECK(angespielt[0][0].loudness == doctest::Approx(1.0));
        CHECK(angespielt[0][0].pan == doctest::Approx(-0.5));
        REQUIRE(fenster.playAll());
        REQUIRE(angespielt.size() == 2);
        // perc 1 kam mit dem Undo vor setzePan zurueck, ohne Klang: sie spielt nicht mit
        REQUIRE(fenster.kit().sounds.size() == 8);
        CHECK(fenster.kit().sounds[7].role == QStringLiteral("perc 1"));
        CHECK(angespielt[1].size() == 7);
        CHECK(angespielt[1][0].instrument == QStringLiteral("drum_kick_808"));
        CHECK_FALSE(fenster.playRole(-1));
        setOwnKitFolderForTests(QString());
    }

    TEST_CASE("Kits 21c: Used by, Edit kits... im Drum-Editor, die Auswahl Sound kuerzt, Play all im Panel")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        // gezaehlt werden nur die mitgelieferten Loops aus asset/Asset.cmake — Arbeitsdateien
        // unter asset/loop nicht (KF1 a, S167, wie W1 a)
        const QStringList geliefert = looptest::mitgelieferteLoops();
        REQUIRE(geliefert.size() >= 40);
        setBundledLoopsForTests(geliefert);
        struct Zurueck
        {
            ~Zurueck() { setBundledLoopsForTests(std::nullopt); }
        } zurueck;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnKitFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("kits")));

        // --- die zuletzt geoeffneten Loops: juengster zuerst, hoechstens zehn, nur vorhandene
        CHECK(recentlyOpenedLoops().isEmpty());
        const QString mitKit = QDir(tmp.path()).filePath(QStringLiteral("mit_808.lvloop"));
        const QString ohneKit = QDir(tmp.path()).filePath(QStringLiteral("ohne_kit.lvloop"));
        REQUIRE(saveLoop(loopMitKit(QStringLiteral("808")), mitKit));
        REQUIRE(saveLoop(loopMitKit(QString()), ohneKit));
        rememberOpenedLoop(mitKit);
        rememberOpenedLoop(ohneKit);
        rememberOpenedLoop(QDir(tmp.path()).filePath(QStringLiteral("weg.lvloop")));  // gibt es nicht
        CHECK(recentlyOpenedLoops() == QStringList{QFileInfo(ohneKit).absoluteFilePath(), QFileInfo(mitKit).absoluteFilePath()});
        rememberOpenedLoop(mitKit);  // noch einmal: nach vorn, nicht doppelt
        CHECK(recentlyOpenedLoops().first() == QFileInfo(mitKit).absoluteFilePath());
        CHECK(recentlyOpenedLoops().size() == 2);
        for (int n = 0; n < 15; ++n) rememberOpenedLoop(QDir(tmp.path()).filePath(QStringLiteral("x%1.lvloop").arg(n)));
        CHECK(QSettings().value(QStringLiteral("loop/recentFiles")).toStringList().size() == kRecentLoopsMax);
        rememberOpenedLoop(mitKit);
        CHECK(namesKit(loopMitKit(QStringLiteral("808")), QStringLiteral("808")));
        CHECK_FALSE(namesKit(loopMitKit(QStringLiteral("808")), QStringLiteral("classic")));
        CHECK(loopsWithKit(QStringLiteral("808"), {mitKit, ohneKit, mitKit}) == QStringList{QStringLiteral("mit_808")});
        CHECK_FALSE(bundledLoopFiles().isEmpty());
        CHECK(bundledLoopFiles().filter(QStringLiteral("/genres/")).size() >= 9);

        // --- Edit kits... im Drum-Editor: das Fenster auf dem Kit des Musters
        DrumEditor editor;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& neu, const QString&) { editor.setLoop(neu); });
        REQUIRE(editor.showPattern(loopMitKit(QString()), QStringLiteral("Grund")));
        REQUIRE(editor.applyKit(QStringLiteral("808")));
        CHECK(editor.kitWindow() == nullptr);
        editor.openKits(false);
        KitWindow* fenster = editor.kitWindow();
        REQUIRE(fenster != nullptr);
        CHECK(fenster->isHidden());
        CHECK(fenster->soundRef() == QStringLiteral("808"));
        // Used by: der offene Loop und die Datei unter den zuletzt geoeffneten
        CHECK(fenster->userLine().startsWith(QStringLiteral("Used by: the open loop, mit_808 · counted: built-in loops")));
        CHECK(fenster->findChild<QLabel*>(QStringLiteral("kitsUsedBy"))->text() == fenster->userLine());
        REQUIRE(fenster->select(QStringLiteral("classic")));
        CHECK(fenster->userLine().startsWith(QStringLiteral("Not used by any loop LumiViz knows")));

        // ▶ im Fenster geht ueber den Editor hinaus
        int angespielt = 0;
        QObject::connect(&editor, &DrumEditor::kitAuditionRequested, &editor, [&](const std::vector<Track>&) { ++angespielt; });
        REQUIRE(fenster->playRole(0));
        CHECK(angespielt == 1);

        // ein eigenes Kit, im Fenster gespeichert: der Knopf Kit sagt danach „(changed)"
        REQUIRE(fenster->select(QStringLiteral("808")));
        REQUIRE(fenster->duplicate() == QStringLiteral("user:808_copy"));
        CHECK(editor.kitLines().contains(QStringLiteral("user:808_copy")));  // gleich im Menue
        REQUIRE(editor.applyKit(QStringLiteral("user:808_copy")));
        CHECK(editor.kitText() == QStringLiteral("Kit: 808 copy"));
        REQUIRE(fenster->setLoudness(1, 0.1));  // snare
        CHECK(editor.kitText() == QStringLiteral("Kit: 808 copy"));  // erst nach Save
        REQUIRE_FALSE(fenster->save().isEmpty());
        CHECK(editor.kitText() == QStringLiteral("Kit: 808 copy (changed)"));
        auto* knopf = editor.findChild<QPushButton*>(QStringLiteral("drumKit"));
        REQUIRE(knopf != nullptr);
        CHECK(knopf->text() == editor.kitText());
        // Edit kits... noch einmal, auf demselben Kit: nichts geht verloren
        REQUIRE(fenster->setPan(1, 0.4));
        editor.openKits(false);
        CHECK(fenster->changed());
        CHECK(fenster->kit().sounds[1].pan == doctest::Approx(0.4));
        REQUIRE(fenster->undo());
        CHECK_FALSE(fenster->changed());

        // --- die Auswahl Sound: ein langer Name endet im schmalen Feld mit „…" und steht ganz im Tooltip
        SoundSelection auswahl;
        Track lang;
        lang.sound = QStringLiteral("C:/Proben/ein_sehr_langer_name_fuer_eine_aufnahme_mit_vielen_woertern.wav");
        auswahl.fill(lang, {}, {}, {}, true);
        auswahl.resize(110, auswahl.sizeHint().height());
        CHECK(auswahl.currentText() == QStringLiteral("ein_sehr_langer_name_fuer_eine_aufnahme_mit_vielen_woertern.wav"));
        CHECK(auswahl.visibleText().endsWith(QString::fromUtf8("\xE2\x80\xA6")));
        CHECK(auswahl.visibleText().size() < auswahl.currentText().size());
        CHECK(auswahl.toolTip().startsWith(auswahl.currentText()));
        CHECK(auswahl.rows().contains(QStringLiteral("[File]")));
        CHECK(auswahl.rows().last() == QStringLiteral("Record sample..."));
        auswahl.resize(900, auswahl.height());
        CHECK(auswahl.visibleText() == auswahl.currentText());

        // --- Play all im Panel: ohne Audio-Engine wird nichts gespielt, nichts bricht
        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        LoopPanel panel(dienste);
        CHECK_FALSE(panel.playStrikes({}));
        panel.fresh();
        CHECK_FALSE(panel.playStrikes({Track{}}));  // spielt nichts
        CHECK_FALSE(panel.playStrikes(std::vector<Track>(3, loopMitKit(QString()).pattern[0].lanes[0])));

        // `LUMIVIZ_KIT_FENSTER_BILD=<datei.png>` legt zwei Bilder ab: ein mitgeliefertes Kit, ein eigenes (`_mine`)
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_KIT_FENSTER_BILD"); !bild.isEmpty())
        {
            REQUIRE(fenster->select(QStringLiteral("808")));
            fenster->resize(880, 520);
            CHECK(fenster->grab().save(bild));
            REQUIRE(fenster->select(QStringLiteral("user:808_copy")));
            REQUIRE(fenster->addRole(QStringLiteral("perc 1")) >= 0);
            REQUIRE(fenster->setSound(fenster->row(), QStringLiteral("lib:tambourine")));
            const QFileInfo ziel(bild);
            CHECK(fenster->grab().save(ziel.dir().filePath(ziel.completeBaseName() + QStringLiteral("_mine.") + ziel.suffix())));
        }
        setOwnKitFolderForTests(QString());
    }
}
