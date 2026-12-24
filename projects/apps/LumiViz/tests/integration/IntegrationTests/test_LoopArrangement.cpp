/**
 * @file test_LoopArrangement.cpp
 * @brief Loop, Stufe 6a: das Arrangement bearbeiten — die Funktionen auf dem
 *        Modell (`loop/Bearbeiten`), die Achse des Panels (`loop/Taktachse`)
 *        und das Panel mit Datei-Zeile und Undo
 *        (docs/audio/Loop_Konzept.md §4c)
 *
 * Ohne Ton und ohne Fenster: Achse und Panel werden nicht gezeigt, die Maus
 * kommt als Ereignis.
 */

#include <doctest.h>

#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/OpenLoops.hpp"
#include "loop/BarRuler.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "services/CommandBus.hpp"
#include "services/EventBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "services/events/UIEvents.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFile>
#include <QKeyEvent>
#include <QCheckBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>

#include <memory>

using namespace lumi::loop;

namespace
{

/// Zwei Basen (A: 4 Takte, B: 8 Takte), zwei Kanaele:
/// Drums: A ab Takt 0 zweimal (0 bis 8), B ab Takt 8 (8 bis 16)
/// Perc:  A ab Takt 4 (4 bis 8)
Loop probe()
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
    loop.sanitize();  // seit Stufe 15l: die Kennungen der Kanaele
    return loop;
}

const LoopClip& clipIn(const Loop& loop, int kanal, int clip)
{
    return loop.channels[static_cast<std::size_t>(kanal)].clips[static_cast<std::size_t>(clip)];
}

/// Die Regeln des Modells gelten noch: `richte` findet nichts zu richten.
bool inOrdnung(const Loop& loop)
{
    Loop gerichtet = loop;
    QStringList bericht;
    gerichtet.sanitize(&bericht);
    return bericht.isEmpty() && gerichtet == loop;
}

void maus(QWidget& ziel, QEvent::Type art, QPoint ort, Qt::MouseButton taste, Qt::MouseButtons tasten,
          Qt::KeyboardModifiers dazu = Qt::NoModifier)
{
    QMouseEvent ereignis(art, QPointF(ort), QPointF(ziel.mapToGlobal(ort)), taste, tasten, dazu);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

void ziehe(QWidget& ziel, QPoint von, QPoint nach, bool loslassen = true)
{
    maus(ziel, QEvent::MouseButtonPress, von, Qt::LeftButton, Qt::LeftButton);
    maus(ziel, QEvent::MouseMove, (von + nach) / 2, Qt::NoButton, Qt::LeftButton);
    maus(ziel, QEvent::MouseMove, nach, Qt::NoButton, Qt::LeftButton);
    if (loslassen) maus(ziel, QEvent::MouseButtonRelease, nach, Qt::LeftButton, Qt::NoButton);
}

void taste(QWidget& ziel, int key, Qt::KeyboardModifiers tasten = Qt::NoModifier)
{
    QKeyEvent ereignis(QEvent::KeyPress, key, tasten);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

struct EigeneEinstellungen
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    EigeneEinstellungen()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopArrangement"));
        QSettings().clear();
    }
    ~EigeneEinstellungen()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

}  // namespace

TEST_SUITE("LoopArrangement")
{
    TEST_CASE("Loop bearbeiten: ein neuer Clip ist eine leere Basis von vier Takten und braucht Platz")
    {
        Loop loop = probe();
        REQUIRE(inOrdnung(loop));
        CHECK(isFree(loop, 1, 0, 4));
        CHECK_FALSE(isFree(loop, 1, 2, 4));  // reicht in den Clip ab Takt 4
        CHECK_FALSE(isFree(loop, 0, 4, 4));
        CHECK(isFree(loop, 0, 4, 4, 0));     // der Clip selbst zaehlt nicht
        CHECK_FALSE(isFree(loop, 5, 0, 4));  // den Kanal gibt es nicht
        CHECK_FALSE(isFree(loop, 1, -1, 4));

        CHECK(newClip(loop, 1, 2) == -1);
        CHECK(loop == probe());
        CHECK(newClip(loop, 1, 8) == 1);
        CHECK(newClip(loop, 1, 0) == 0);  // sortiert: er liegt jetzt vorn
        REQUIRE(loop.pattern.size() == 4);
        CHECK(clipIn(loop, 1, 0).pattern == QStringLiteral("Pattern 2"));
        CHECK(clipIn(loop, 1, 2).pattern == QStringLiteral("Pattern 1"));
        const Pattern* neu = loop.findPattern(QStringLiteral("Pattern 1"));
        REQUIRE(neu != nullptr);
        CHECK(neu->bars == kBarsNew);
        CHECK(neu->art == PatternKind::Drumkit);
        CHECK(neu->lanes.empty());
        CHECK(loop.clipBars(clipIn(loop, 1, 0)) == 4);
        CHECK(inOrdnung(loop));
    }

    TEST_CASE("Loop bearbeiten: verschieben — an den Wunsch, sonst an die naechste freie Kante")
    {
        Loop loop = probe();
        // im selben Kanal, frei: B von 8 nach 10
        CHECK(shiftClip(loop, 0, 1, 0, 10) == 1);
        CHECK(clipIn(loop, 0, 1).startBar == 10);
        // in den Clip davor hinein: er haelt an dessen Ende
        CHECK(shiftClip(loop, 0, 1, 0, 6) == 1);
        CHECK(clipIn(loop, 0, 1).startBar == 8);
        // vor den Anfang: Takt 0 ist besetzt, also wieder ans Ende von A
        CHECK(shiftClip(loop, 0, 1, 0, -5) == 1);
        CHECK(clipIn(loop, 0, 1).startBar == 8);
        CHECK(loop == probe());

        // in den anderen Kanal, wo kein Platz ist: hinter den letzten Clip
        CHECK(shiftClip(loop, 1, 0, 0, 4) == 2);
        CHECK(loop.channels[1].clips.empty());
        REQUIRE(loop.channels[0].clips.size() == 3);
        CHECK(clipIn(loop, 0, 2).startBar == 16);
        CHECK(clipIn(loop, 0, 2).pattern == QStringLiteral("A"));
        // und zurueck, an den Anfang des leeren Kanals
        CHECK(shiftClip(loop, 0, 2, 1, 0) == 0);
        CHECK(clipIn(loop, 1, 0).startBar == 0);
        CHECK(inOrdnung(loop));

        // A (zweimal, 8 Takte) ueber B hinweg: ab der Mitte liegt die Kante dahinter naeher
        CHECK(shiftClip(loop, 0, 0, 0, 7) == 0);
        CHECK(clipIn(loop, 0, 0).startBar == 0);
        CHECK(shiftClip(loop, 0, 0, 0, 9) == 1);
        CHECK(clipIn(loop, 0, 1).startBar == 16);
        CHECK(clipIn(loop, 0, 0).pattern == QStringLiteral("B"));
        CHECK(inOrdnung(loop));

        CHECK(shiftClip(loop, 0, 7, 0, 0) == -1);  // den Clip gibt es nicht
        CHECK(shiftClip(loop, 0, 0, 9, 0) == -1);  // den Kanal nicht
    }

    TEST_CASE("Loop bearbeiten: an den Kanten wird der Clip in ganzen Mustern laenger und kuerzer")
    {
        Loop loop = probe();
        // rechte Kante von A (zweimal, der naechste Clip beginnt bei 8)
        CHECK(setEnd(loop, 0, 0, 13) == 0);
        CHECK(clipIn(loop, 0, 0).repeats == 2);  // weiter geht es nicht
        CHECK(setEnd(loop, 0, 0, 5) == 0);
        CHECK(clipIn(loop, 0, 0).repeats == 1);
        CHECK(setEnd(loop, 0, 0, -3) == 0);
        CHECK(clipIn(loop, 0, 0).repeats == 1);  // mindestens einmal
        CHECK(setEnd(loop, 0, 0, 6) == 0);
        CHECK(clipIn(loop, 0, 0).repeats == 2);  // 6 liegt naeher an 8 als an 4
        // ohne Nachbarn: so oft, wie die Maus reicht
        CHECK(setEnd(loop, 1, 0, 17) == 0);
        CHECK(clipIn(loop, 1, 0).repeats == 3);
        CHECK(loop.clipBars(clipIn(loop, 1, 0)) == 12);
        CHECK(setEnd(loop, 1, 0, 8) == 0);
        CHECK(loop == probe());

        // linke Kante: das Ende bleibt
        CHECK(setStart(loop, 1, 0, 0) == 0);
        CHECK(clipIn(loop, 1, 0).startBar == 0);
        CHECK(clipIn(loop, 1, 0).repeats == 2);
        CHECK(setStart(loop, 1, 0, -9) == 0);
        CHECK(clipIn(loop, 1, 0).startBar == 0);  // vor Takt 0 geht es nicht
        CHECK(setStart(loop, 1, 0, 7) == 0);
        CHECK(clipIn(loop, 1, 0).startBar == 4);
        CHECK(clipIn(loop, 1, 0).repeats == 1);
        // B (8 Takte) stoesst links an A: es bleibt, wie es ist
        CHECK(setStart(loop, 0, 1, 0) == 1);
        CHECK(loop == probe());
        CHECK(inOrdnung(loop));
    }

    TEST_CASE("Loop bearbeiten: Kopien bleiben verbunden, eine Basis ohne Clip geht")
    {
        Loop loop = probe();
        CHECK(baseUsers(loop, QStringLiteral("A")) == 2);
        // hinter A liegt B: die Kopie kommt hinter B
        CHECK(duplicate(loop, 0, 0) == 2);
        CHECK(clipIn(loop, 0, 2).startBar == 16);
        CHECK(clipIn(loop, 0, 2).repeats == 2);
        CHECK(clipIn(loop, 0, 2).pattern == QStringLiteral("A"));
        CHECK(loop.pattern.size() == 2);  // keine neue Basis
        CHECK(baseUsers(loop, QStringLiteral("A")) == 3);
        CHECK(loop.passBars() == 24);

        // umbenennen gilt fuer alle Kopien
        CHECK_FALSE(renameBase(loop, QStringLiteral("A"), QStringLiteral("B")));
        CHECK_FALSE(renameBase(loop, QStringLiteral("A"), QStringLiteral("  ")));
        CHECK_FALSE(renameBase(loop, QStringLiteral("gibt es nicht"), QStringLiteral("X")));
        CHECK(renameBase(loop, QStringLiteral("A"), QStringLiteral(" Grund ")));
        CHECK(baseUsers(loop, QStringLiteral("Grund")) == 3);
        CHECK(baseUsers(loop, QStringLiteral("A")) == 0);
        CHECK(loop.findPattern(QStringLiteral("A")) == nullptr);
        CHECK(inOrdnung(loop));

        // der letzte Clip einer Basis nimmt sie mit
        CHECK(deleteClip(loop, 0, 1));
        CHECK(loop.findPattern(QStringLiteral("B")) == nullptr);
        CHECK(loop.pattern.size() == 1);
        CHECK(deleteClip(loop, 0, 0));
        CHECK(loop.findPattern(QStringLiteral("Grund")) != nullptr);  // zwei Kopien spielen sie noch
        CHECK_FALSE(deleteClip(loop, 0, 5));
        CHECK(inOrdnung(loop));
    }

    TEST_CASE("Loop bearbeiten: Kanaele anlegen, umbenennen, schalten, loeschen")
    {
        Loop loop = probe();
        CHECK(addChannel(loop) == 2);
        CHECK(loop.channels[2].name == QStringLiteral("Channel 1"));
        CHECK(loop.channels[2].an);
        CHECK(addChannel(loop) == 3);
        CHECK(loop.channels[3].name == QStringLiteral("Channel 2"));
        CHECK(renameChannel(loop, 3, QStringLiteral(" Bass ")));
        CHECK(loop.channels[3].name == QStringLiteral("Bass"));
        CHECK_FALSE(renameChannel(loop, 3, QString()));
        CHECK_FALSE(renameChannel(loop, 9, QStringLiteral("X")));
        CHECK(setChannelOn(loop, 0, false));
        CHECK_FALSE(loop.channels[0].an);
        CHECK(loop.passBars() == 16);  // ein Kanal, der aus ist, zaehlt fuer die Laenge

        // Drums geht: B spielte nur dort, A lebt in Perc weiter
        CHECK(removeChannel(loop, 0));
        REQUIRE(loop.channels.size() == 3);
        CHECK(loop.channels[0].name == QStringLiteral("Perc"));
        CHECK(loop.findPattern(QStringLiteral("B")) == nullptr);
        CHECK(loop.findPattern(QStringLiteral("A")) != nullptr);
        CHECK_FALSE(removeChannel(loop, 3));
        CHECK(inOrdnung(loop));
    }

    TEST_CASE("Loop bearbeiten: mehrere Clips zugleich versetzen, kopieren und loeschen")
    {
        // Stufe 12c (S113). probe(): Drums A 0 bis 8, B 8 bis 16; Perc A 4 bis 8
        Loop loop = probe();
        loop.channels[1].clips[0].effects.hole<ClipEcho>().an = true;
        const Loop vorher = loop;
        CHECK(findClip(loop, {0, 8}) == 1);
        CHECK(findClip(loop, {0, 9}) == -1);
        CHECK(findClip(loop, {7, 0}) == -1);

        SUBCASE("versetzen: alle um dieselben Takte, die Lage zueinander bleibt")
        {
            std::vector<ClipPlace> orte = {{0, 0}, {1, 4}};
            REQUIRE(shiftClips(loop, orte, 0, 16));
            CHECK(orte == std::vector<ClipPlace>{{0, 16}, {1, 20}});
            CHECK(clipIn(loop, 0, 1) == LoopClip{QStringLiteral("A"), 16, 2});
            CHECK(clipIn(loop, 1, 0).startBar == 20);
            CHECK(clipIn(loop, 1, 0).effects.value<ClipEcho>().an);  // die Effekte reisen mit
            CHECK(inOrdnung(loop));
        }
        SUBCASE("liegt an einem der Ziele ein anderer Clip, geschieht nichts")
        {
            std::vector<ClipPlace> orte = {{0, 0}, {1, 4}};
            CHECK_FALSE(shiftClips(loop, orte, 0, 4));  // A kaeme auf 4 bis 12, dort liegt B
            CHECK(loop == vorher);
            CHECK(orte == std::vector<ClipPlace>{{0, 0}, {1, 4}});
            // die Gruppe darf dabei ueber sich selbst rutschen
            std::vector<ClipPlace> beide = {{0, 0}, {0, 8}};
            REQUIRE(shiftClips(loop, beide, 0, 4));
            CHECK(clipIn(loop, 0, 0).startBar == 4);
            CHECK(clipIn(loop, 0, 1).startBar == 12);
            CHECK(inOrdnung(loop));
        }
        SUBCASE("der Versatz wird gekuerzt: nicht vor Takt 0, nicht aus den Kanaelen")
        {
            std::vector<ClipPlace> perc = {{1, 4}};
            REQUIRE(shiftClips(loop, perc, 0, -100));
            CHECK(perc == std::vector<ClipPlace>{{1, 0}});
            std::vector<ClipPlace> b = {{0, 8}};
            REQUIRE(shiftClips(loop, b, 5, 0));  // nur ein Kanal weiter gibt es
            CHECK(b == std::vector<ClipPlace>{{1, 8}});
            CHECK(inOrdnung(loop));
            // bleibt vom Versatz nichts uebrig, ist nichts geaendert
            std::vector<ClipPlace> vorn = {{0, 0}};
            CHECK_FALSE(shiftClips(loop, vorn, -3, -3));
            std::vector<ClipPlace> fehlt = {{0, 3}};
            CHECK_FALSE(shiftClips(loop, fehlt, 0, 4));
        }
        SUBCASE("kopieren: die Gruppe als Ganzes an die erste Stelle dahinter, an der alle Platz haben")
        {
            std::vector<ClipPlace> orte = {{0, 0}, {1, 4}};
            REQUIRE(duplicateClips(loop, orte));
            // direkt dahinter (ab Takt 8) laege die Kopie von A auf B: erst ab 16 passt es
            CHECK(orte == std::vector<ClipPlace>{{0, 16}, {1, 20}});
            CHECK(loop.channels[0].clips.size() == 3u);
            CHECK(loop.channels[1].clips.size() == 2u);
            CHECK(clipIn(loop, 0, 0) == clipIn(vorher, 0, 0));  // die Vorlagen bleiben
            CHECK(clipIn(loop, 1, 1).effects.value<ClipEcho>().an);          // die Kopie nimmt die Effekte mit
            CHECK(clipIn(loop, 1, 1).pattern == QStringLiteral("A"));  // und bleibt verbunden
            CHECK(inOrdnung(loop));
        }
        SUBCASE("loeschen: alle genannten, eine Basis ohne Clip geht mit")
        {
            REQUIRE(deleteClips(loop, {{0, 0}, {1, 4}}));
            CHECK(loop.channels[0].clips.size() == 1u);
            CHECK(loop.channels[1].clips.empty());
            CHECK(loop.findPattern(QStringLiteral("A")) == nullptr);
            CHECK(loop.findPattern(QStringLiteral("B")) != nullptr);
            CHECK_FALSE(deleteClips(loop, {{0, 0}}));  // den gibt es nicht mehr
            CHECK_FALSE(deleteClips(loop, {}));
        }
    }

    TEST_CASE("Taktachse: mehrere Clips markieren — Ctrl+Klick, Rahmen, und was dann fuer alle gilt")
    {
        // Stufe 12c (S113), Skizze §4g
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        BarRuler achse;
        achse.resize(900, 260);
        Loop loop = probe();
        loop.channels[1].clips[0].effects.hole<ClipHall>().an = true;  // traegt die Marke fx
        achse.setLoop(loop, true);

        int aenderungen = 0;
        QString zuletzt;
        QObject::connect(&achse, &BarRuler::edited, &achse, [&](const Loop& neu, const QString& was) {
            ++aenderungen;
            zuletzt = was;
            achse.showEdited(neu);
        });
        const auto klick = [&achse](QPoint ort, Qt::KeyboardModifiers dazu = Qt::NoModifier) {
            maus(achse, QEvent::MouseButtonPress, ort, Qt::LeftButton, Qt::LeftButton, dazu);
            maus(achse, QEvent::MouseButtonRelease, ort, Qt::LeftButton, Qt::NoButton, dazu);
        };
        const QPoint drumsA = achse.clipRectangle(0, 0).center();
        const QPoint drumsB = achse.clipRectangle(0, 1).center();
        const QPoint percA = achse.clipRectangle(1, 0).center();
        const int jeTakt = achse.xOfBar(1) - achse.xOfBar(0);

        SUBCASE("Ctrl+Klick nimmt einen Clip dazu und wieder heraus")
        {
            klick(drumsA);
            CHECK(achse.marked() == std::vector<ClipPlace>{{0, 0}});
            klick(percA, Qt::ControlModifier);
            CHECK(achse.marked() == std::vector<ClipPlace>{{0, 0}, {1, 4}});
            CHECK(achse.isMarked(0, 0));
            CHECK(achse.isMarked(1, 0));
            CHECK_FALSE(achse.isMarked(0, 1));
            // der zuletzt angeklickte ist der Clip der Auswahl
            CHECK(achse.selectedChannel() == 1);
            klick(percA, Qt::ControlModifier);
            CHECK(achse.marked() == std::vector<ClipPlace>{{0, 0}});
            CHECK(achse.selectedChannel() == 0);
            klick(drumsA, Qt::ControlModifier);
            CHECK(achse.marked().empty());
            CHECK(achse.selection() == nullptr);
            CHECK(aenderungen == 0);
        }
        SUBCASE("ein Rahmen auf freier Flaeche markiert, was er beruehrt")
        {
            // von der freien Flaeche hinter Perc A hinauf bis in Drums B
            const QPoint frei(achse.xOfBar(10), achse.yVonZeile(1));
            ziehe(achse, frei, QPoint(achse.xOfBar(6), achse.yVonZeile(0)));
            CHECK(achse.marked().size() == 3u);  // Drums A (bis 8), Drums B (ab 8), Perc A (bis 8)
            // ein Rahmen, der nichts trifft, nimmt die Marken weg
            ziehe(achse, QPoint(achse.xOfBar(17), achse.yVonZeile(1)), QPoint(achse.xOfBar(19), achse.yVonZeile(1) + 6));
            CHECK(achse.marked().empty());
            // mit Ctrl kommt der Rahmen zu den Marken dazu
            klick(drumsA);
            maus(achse, QEvent::MouseButtonPress, frei, Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
            maus(achse, QEvent::MouseMove, QPoint(achse.xOfBar(7), achse.yVonZeile(1)), Qt::NoButton, Qt::LeftButton,
                 Qt::ControlModifier);
            maus(achse, QEvent::MouseButtonRelease, QPoint(achse.xOfBar(7), achse.yVonZeile(1)), Qt::LeftButton,
                 Qt::NoButton, Qt::ControlModifier);
            CHECK(achse.marked() == std::vector<ClipPlace>{{0, 0}, {1, 4}});
            CHECK(aenderungen == 0);
            // Ctrl+A markiert alle
            taste(achse, Qt::Key_A, Qt::ControlModifier);
            CHECK(achse.marked().size() == 3u);
        }
        SUBCASE("ein Klick auf einen von mehreren markierten laesst nur ihn uebrig")
        {
            achse.mark({{0, 0}, {1, 4}});
            maus(achse, QEvent::MouseButtonPress, percA, Qt::LeftButton, Qt::LeftButton);
            CHECK(achse.marked().size() == 2u);  // beim Druck noch beide: es koennte ein Zug werden
            maus(achse, QEvent::MouseButtonRelease, percA, Qt::LeftButton, Qt::NoButton);
            CHECK(achse.marked() == std::vector<ClipPlace>{{1, 4}});
        }
        SUBCASE("ziehen bewegt alle markierten zusammen — und bleibt stehen, wo kein Platz ist")
        {
            achse.mark({{0, 8}, {1, 4}});  // Drums B und Perc A
            // vier Takte nach rechts: B auf 12 bis 20, Perc A auf 8 bis 12
            ziehe(achse, drumsB, drumsB + QPoint(4 * jeTakt, 0));
            CHECK(aenderungen == 1);
            CHECK(zuletzt == QStringLiteral("Move clips"));
            CHECK(clipIn(achse.loop(), 0, 1).startBar == 12);
            CHECK(clipIn(achse.loop(), 1, 0).startBar == 8);
            CHECK(clipIn(achse.loop(), 1, 0).effects.value<ClipHall>().an);
            CHECK(achse.marked() == std::vector<ClipPlace>{{0, 12}, {1, 8}});
            CHECK(inOrdnung(achse.loop()));
            // zurueck nach links ueber Drums A hinweg geht nicht: die Gruppe bleibt an der
            // letzten Stelle, an der Platz war (B direkt hinter A)
            // (die Maus kommt auf dem Weg an vier Takten vorbei, dort ist Platz; bei zehn nicht mehr)
            // Der Loop ist laenger geworden, die Achse zeigt mehr Takte: der Massstab ist neu.
            const QPoint jetzt = achse.clipRectangle(0, 1).center();
            const QPoint vier(achse.xOfBar(12) - achse.xOfBar(8), 0);
            const QPoint zehn(achse.xOfBar(12) - achse.xOfBar(2), 0);
            maus(achse, QEvent::MouseButtonPress, jetzt, Qt::LeftButton, Qt::LeftButton);
            maus(achse, QEvent::MouseMove, jetzt - vier, Qt::NoButton, Qt::LeftButton);
            CHECK(clipIn(achse.loop(), 0, 1).startBar == 8);
            maus(achse, QEvent::MouseMove, jetzt - zehn, Qt::NoButton, Qt::LeftButton);
            maus(achse, QEvent::MouseButtonRelease, jetzt - zehn, Qt::LeftButton, Qt::NoButton);
            CHECK(clipIn(achse.loop(), 0, 1).startBar == 8);
            CHECK(clipIn(achse.loop(), 1, 0).startBar == 4);
            CHECK(inOrdnung(achse.loop()));
            // Esc im Zug: alles wie vorher, auch die Marken
            const Loop davor = achse.loop();
            const QPoint wieder = achse.clipRectangle(0, 1).center();
            ziehe(achse, wieder, wieder + QPoint(achse.xOfBar(4) - achse.xOfBar(0), 0), false);
            CHECK(clipIn(achse.loop(), 0, 1).startBar == 12);  // im Zug schon zu sehen
            taste(achse, Qt::Key_Escape);
            maus(achse, QEvent::MouseButtonRelease, wieder, Qt::LeftButton, Qt::NoButton);
            CHECK(achse.loop() == davor);
            CHECK(achse.marked() == std::vector<ClipPlace>{{0, 8}, {1, 4}});
        }
        SUBCASE("Ctrl+D kopiert alle markierten, Entf loescht sie")
        {
            achse.mark({{0, 0}, {1, 4}});
            taste(achse, Qt::Key_D, Qt::ControlModifier);
            CHECK(zuletzt == QStringLiteral("Duplicate clips"));
            CHECK(achse.loop().channels[0].clips.size() == 3u);
            CHECK(achse.marked() == std::vector<ClipPlace>{{0, 16}, {1, 20}});  // markiert sind die Kopien
            taste(achse, Qt::Key_Delete);
            CHECK(zuletzt == QStringLiteral("Delete clips"));
            CHECK(achse.loop() == loop);
            CHECK(achse.marked().empty());
            CHECK(aenderungen == 2);
        }
        SUBCASE("eine Kante gehoert einem Clip: der Zug an ihr laesst nur ihn markiert")
        {
            achse.mark({{0, 0}, {1, 4}});
            const QRect r = achse.clipRectangle(1, 0);
            ziehe(achse, QPoint(r.right() - 2, r.center().y()), QPoint(r.right() - 2 + 4 * jeTakt, r.center().y()));
            CHECK(zuletzt == QStringLiteral("Resize clip"));
            CHECK(clipIn(achse.loop(), 1, 0).repeats == 2);
            CHECK(achse.marked() == std::vector<ClipPlace>{{1, 4}});
            CHECK(clipIn(achse.loop(), 0, 0) == clipIn(loop, 0, 0));
        }
        SUBCASE("das Bild: markierte Clips tragen einen Rand, ein Clip mit Effekt die Marke fx")
        {
            achse.mark({{0, 8}, {1, 4}});
            const QImage bild = achse.grab().toImage();
            CHECK_FALSE(bild.isNull());
            achse.mark({});
            CHECK(achse.grab().toImage() != bild);  // ohne Marken sieht es anders aus
            if (const QString datei = qEnvironmentVariable("LUMIVIZ_LOOP_MARKEN_BILD"); !datei.isEmpty())
                CHECK(bild.save(datei));
        }
    }

    TEST_CASE("Taktachse: Geometrie in Takten, Auswahl, Ziehen und die Aktionen des Rechtsklicks")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        BarRuler achse;  // nicht gezeigt: kein Fenster
        achse.resize(900, 260);
        achse.setLoop(probe(), true);
        CHECK_FALSE(achse.grab().isNull());

        int aenderungen = 0;
        QString zuletzt;
        QObject::connect(&achse, &BarRuler::edited, &achse, [&](const Loop& neu, const QString& was) {
            ++aenderungen;
            zuletzt = was;
            achse.showEdited(neu);  // wie das Panel: die Fassung kommt zurueck
        });

        SUBCASE("Geometrie: 16 Takte und Luft dahinter, ein Clip liegt auf seinen Takten")
        {
            CHECK(BarRuler::displayBars(probe()) == 20);
            CHECK(BarRuler::displayBars(Loop{}) == 16);
            CHECK(achse.zeitGanz());
            CHECK(achse.xOfBar(0) == achse.headerWidth());
            CHECK(achse.xOfBar(20) == achse.width() - BarRuler::kRand);
            CHECK(achse.barAt(achse.xOfBar(5) + 3) == 5);
            const QRect a = achse.clipRectangle(0, 0);
            CHECK(a.left() == achse.xOfBar(0));
            CHECK(a.right() + 1 == achse.xOfBar(8));
            CHECK(a.top() == achse.zeileOben(0) + 3);
            CHECK(achse.clipRectangle(0, 9).isNull());
            CHECK(achse.channelAt(achse.yVonZeile(1)) == 1);
            CHECK(achse.channelAt(achse.yVonZeile(2)) == -1);  // die Zeile fuer einen neuen Kanal
            CHECK(achse.channelAt(10) == -1);                  // das Lineal
            // SPT-5: unter dem Lineal die Tempo-Zeile (zwei Kanalzeilen hoch), darunter der erste Kanal
            CHECK(achse.kopfHoch() == 2 * achse.kanalHoch());
            CHECK(achse.zeileOben(0) == BarRuler::kLinealHoehe + achse.kopfHoch());
            // verbundene Kopien tragen eine Farbe, eine andere Basis eine andere
            CHECK(achse.baseColor(QStringLiteral("A"), true) != achse.baseColor(QStringLiteral("B"), true));
            CHECK(achse.baseColor(QStringLiteral("A"), true) != achse.baseColor(QStringLiteral("A"), false));
        }

        SUBCASE("ein Klick waehlt den Clip, einer daneben nimmt die Auswahl weg")
        {
            int gewaehlt = 0;
            QObject::connect(&achse, &BarRuler::selectionChanged, &achse, [&] { ++gewaehlt; });
            const QPoint imClip = achse.clipRectangle(1, 0).center();
            maus(achse, QEvent::MouseButtonPress, imClip, Qt::LeftButton, Qt::LeftButton);
            maus(achse, QEvent::MouseButtonRelease, imClip, Qt::LeftButton, Qt::NoButton);
            CHECK(achse.selectedChannel() == 1);
            CHECK(achse.selectedClip() == 0);
            REQUIRE(achse.selection() != nullptr);
            CHECK(achse.selection()->pattern == QStringLiteral("A"));
            CHECK(gewaehlt == 1);
            CHECK(aenderungen == 0);  // ein Klick aendert nichts
            const QPoint daneben(achse.xOfBar(12) + 4, achse.yVonZeile(1));
            maus(achse, QEvent::MouseButtonPress, daneben, Qt::LeftButton, Qt::LeftButton);
            maus(achse, QEvent::MouseButtonRelease, daneben, Qt::LeftButton, Qt::NoButton);
            CHECK(achse.selection() == nullptr);
            CHECK(gewaehlt == 2);
        }

        SUBCASE("verschieben: der Clip folgt der Maus in ganzen Takten, auch in den anderen Kanal")
        {
            const QPoint von = achse.clipRectangle(1, 0).center();
            ziehe(achse, von, von + QPoint(achse.xOfBar(8) - achse.xOfBar(4), 0));
            CHECK(aenderungen == 1);
            CHECK(zuletzt == QStringLiteral("Move clip"));
            CHECK(clipIn(achse.loop(), 1, 0).startBar == 8);
            CHECK(achse.selectedChannel() == 1);

            // nach oben in Drums, hinter B (ab Takt 16)
            const QPoint jetzt = achse.clipRectangle(1, 0).center();
            ziehe(achse, jetzt, QPoint(jetzt.x() + achse.xOfBar(8) - achse.xOfBar(0), achse.yVonZeile(0)));
            CHECK(aenderungen == 2);
            CHECK(achse.loop().channels[1].clips.empty());
            REQUIRE(achse.loop().channels[0].clips.size() == 3);
            CHECK(clipIn(achse.loop(), 0, 2).startBar == 16);
            CHECK(achse.selectedChannel() == 0);
            CHECK(achse.selectedClip() == 2);
            CHECK(inOrdnung(achse.loop()));
        }

        SUBCASE("Kanten: rechts laenger in ganzen Mustern, links bleibt das Ende; Esc bricht ab")
        {
            const QRect r = achse.clipRectangle(1, 0);
            ziehe(achse, QPoint(r.right() - 1, r.center().y()), QPoint(achse.xOfBar(16), r.center().y()));
            CHECK(aenderungen == 1);
            CHECK(zuletzt == QStringLiteral("Resize clip"));
            CHECK(clipIn(achse.loop(), 1, 0).repeats == 3);
            CHECK(clipIn(achse.loop(), 1, 0).startBar == 4);

            const QRect lang = achse.clipRectangle(1, 0);
            ziehe(achse, QPoint(lang.left() + 1, lang.center().y()), QPoint(achse.xOfBar(0), lang.center().y()));
            CHECK(aenderungen == 2);
            CHECK(clipIn(achse.loop(), 1, 0).startBar == 0);
            CHECK(clipIn(achse.loop(), 1, 0).repeats == 4);

            // mitten im Zug Esc: es bleibt, wie es war, und nichts wird gemeldet
            const Loop vorher = achse.loop();
            const QRect voll = achse.clipRectangle(1, 0);
            ziehe(achse, QPoint(voll.right() - 1, voll.center().y()), QPoint(achse.xOfBar(8), voll.center().y()),
                  false);
            CHECK(clipIn(achse.loop(), 1, 0).repeats == 2);  // waehrend des Zugs schon zu sehen
            taste(achse, Qt::Key_Escape);
            maus(achse, QEvent::MouseButtonRelease, QPoint(achse.xOfBar(8), voll.center().y()), Qt::LeftButton,
                 Qt::NoButton);
            CHECK(achse.loop() == vorher);
            CHECK(aenderungen == 2);
        }

        SUBCASE("neuer Clip, Kopie, umbenennen, loeschen — und die Tasten Entf und Ctrl+D")
        {
            CHECK_FALSE(achse.newClip(1, 2));  // kein Platz
            CHECK(aenderungen == 0);
            CHECK(achse.newClip(1, 12));
            CHECK(zuletzt == QStringLiteral("New clip"));
            CHECK(achse.selectedChannel() == 1);
            CHECK(achse.selectedClip() == 1);
            REQUIRE(achse.selection() != nullptr);
            CHECK(achse.selection()->pattern == QStringLiteral("Pattern 1"));

            CHECK(achse.renameBase(QStringLiteral("Fill")));
            CHECK(achse.selection()->pattern == QStringLiteral("Fill"));
            CHECK_FALSE(achse.renameBase(QStringLiteral("A")));  // vergeben

            CHECK(achse.duplicateSelection());
            CHECK(zuletzt == QStringLiteral("Duplicate clip"));
            CHECK(achse.selectedClip() == 2);
            CHECK(clipIn(achse.loop(), 1, 2).startBar == 16);
            CHECK(baseUsers(achse.loop(), QStringLiteral("Fill")) == 2);

            taste(achse, Qt::Key_D, Qt::ControlModifier);
            CHECK(baseUsers(achse.loop(), QStringLiteral("Fill")) == 3);
            taste(achse, Qt::Key_Delete);
            CHECK(zuletzt == QStringLiteral("Delete clip"));
            CHECK(baseUsers(achse.loop(), QStringLiteral("Fill")) == 2);
            CHECK(achse.selection() == nullptr);
            CHECK_FALSE(achse.deleteSelection());  // nichts angeklickt
            CHECK(inOrdnung(achse.loop()));
            CHECK_FALSE(achse.grab().isNull());
        }

        SUBCASE("Kanaele: anlegen, umbenennen, schalten, loeschen — die Auswahl folgt ihrem Kanal")
        {
            achse.select(1, 0);
            achse.addChannel();
            CHECK(zuletzt == QStringLiteral("Add channel"));
            REQUIRE(achse.loop().channels.size() == 3);
            CHECK(achse.channelAt(achse.yVonZeile(2)) == 2);
            achse.renameChannel(2, QStringLiteral("Bass"));
            CHECK(achse.loop().channels[2].name == QStringLiteral("Bass"));
            const int vorher = aenderungen;
            achse.renameChannel(2, QStringLiteral("Bass"));  // derselbe Name: kein Schritt fuer Undo
            achse.setChannelOn(2, true);                       // schon an
            CHECK(aenderungen == vorher);
            achse.setChannelOn(0, false);
            CHECK(zuletzt == QStringLiteral("Channel off"));
            CHECK_FALSE(achse.loop().channels[0].an);
            achse.removeChannel(0);
            CHECK(zuletzt == QStringLiteral("Delete channel"));
            REQUIRE(achse.loop().channels.size() == 2);
            CHECK(achse.selectedChannel() == 0);  // Perc ist jetzt die erste Zeile
            CHECK(achse.selectedClip() == 0);
            achse.removeChannel(0);
            CHECK(achse.selection() == nullptr);
            CHECK(achse.loop().pattern.empty());
            CHECK_FALSE(achse.grab().isNull());
        }

        SUBCASE("die Abspielmarke: Schritte werden zu Ticks, und der Zoom der Basis gilt auch hier")
        {
            achse.setPlaying(true);
            achse.setPositionSteps(24.0);  // 16 Schritte je Takt: anderthalb Takte
            CHECK(achse.stelle() == BarRuler::kTicksPerBar * 3 / 2);
            achse.zoomeZeit(4.0, achse.xOfBar(4));
            CHECK_FALSE(achse.zeitGanz());
            CHECK(achse.rollXMax() > 0);
            achse.zoomeZeit(1e9, achse.xOfBar(4));
            CHECK(achse.einheitJePixel() == doctest::Approx(BarRuler::kFinestTicksPerPixel));
            CHECK(achse.xOfBar(5) - achse.xOfBar(4) == 240);
            CHECK_FALSE(achse.grab().isNull());
            achse.setzeZoomZurueck();
            CHECK(achse.zeitGanz());
        }

        SUBCASE("ohne Loop: der Hinweis, und nichts laesst sich anlegen")
        {
            achse.setLoop({}, false);
            CHECK_FALSE(achse.grab().isNull());
            CHECK_FALSE(achse.newClip(0, 0));
            achse.addChannel();
            CHECK(aenderungen == 0);
        }
    }

    TEST_CASE("Loop Panel: New, bearbeiten mit Undo, der Stern, Save und wieder laden")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = dienste.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);

        LoopPanel panel(dienste);  // nicht gezeigt: kein Fenster
        auto* datei = panel.findChild<QLabel*>(QStringLiteral("loopFile"));
        auto* clipZeile = panel.findChild<QLabel*>(QStringLiteral("loopClip"));
        auto* speichern = panel.findChild<QPushButton*>(QStringLiteral("loopSave"));
        auto* speichernUnter = panel.findChild<QPushButton*>(QStringLiteral("loopSaveAs"));
        auto* bpm = panel.findChild<QDoubleSpinBox*>(QStringLiteral("loopBpm"));
        BarRuler* achse = panel.barRuler();
        REQUIRE(datei != nullptr);
        REQUIRE(clipZeile != nullptr);
        REQUIRE(speichern != nullptr);
        REQUIRE(speichernUnter != nullptr);
        REQUIRE(bpm != nullptr);
        REQUIRE(achse != nullptr);

        // ohne Loop
        CHECK_FALSE(panel.loaded());
        CHECK_FALSE(speichern->isEnabled());
        CHECK_FALSE(speichernUnter->isEnabled());
        CHECK_FALSE(bpm->isEnabled());
        // das Datei-Icon der Loops vor dem Namen (S120): erst mit einem Loop
        auto* dateiIcon = panel.findChild<QLabel*>(QStringLiteral("loopFileIcon"));
        REQUIRE(dateiIcon != nullptr);
        CHECK_FALSE(dateiIcon->pixmap().isNull());
        CHECK(dateiIcon->isHidden());

        // New: ein leerer Loop mit einem Kanal, noch ohne Datei
        panel.fresh();
        CHECK(panel.loaded());
        CHECK_FALSE(dateiIcon->isHidden());
        CHECK(datei->text() == QStringLiteral("untitled"));
        CHECK_FALSE(panel.unsaved());
        CHECK(speichern->isEnabled());  // noch nie gespeichert
        REQUIRE(panel.loop().channels.size() == 1);
        CHECK(panel.loop().channels[0].name == QStringLiteral("Channel 1"));
        CHECK(bpm->value() == doctest::Approx(120.0));

        // ein Clip ueber die Achse: das Panel fuehrt ihn ueber den CommandBus aus
        REQUIRE(achse->newClip(0, 0));
        CHECK(panel.loop().channels[0].clips.size() == 1);
        CHECK(panel.loopPlayer().loop() == panel.loop());  // was gespielt wuerde, ist die neue Fassung
        CHECK(datei->text() == QStringLiteral("untitled *"));
        CHECK(bus->undoDescription() == "New clip");
        CHECK(clipZeile->text().startsWith(QStringLiteral("Clip: Pattern 1 · bars 1 to 4 · 1 × 4 bars")));
        CHECK(clipZeile->text().endsWith(QStringLiteral("used by 1 clips")));

        REQUIRE(achse->duplicateSelection());
        CHECK(panel.loop().channels[0].clips.size() == 2);
        CHECK(clipZeile->text().contains(QStringLiteral("bars 5 to 8")));
        CHECK(clipZeile->text().endsWith(QStringLiteral("used by 2 clips")));

        // Undo und Redo
        REQUIRE(bus->undo());
        CHECK(panel.loop().channels[0].clips.size() == 1);
        CHECK(achse->loop() == panel.loop());
        REQUIRE(bus->undo());
        CHECK(panel.loop().channels[0].clips.empty());
        CHECK(panel.loop().pattern.empty());
        CHECK(datei->text() == QStringLiteral("untitled"));  // wieder wie beim New: kein Stern
        REQUIRE(bus->redo());
        REQUIRE(bus->redo());
        CHECK(panel.loop().channels[0].clips.size() == 2);

        // das Tempo
        bpm->setValue(140.0);
        CHECK(panel.loop().bpm == doctest::Approx(140.0));
        CHECK(bus->undoDescription() == "Change tempo");
        REQUIRE(bus->undo());
        CHECK(panel.loop().bpm == doctest::Approx(120.0));
        CHECK(bpm->value() == doctest::Approx(120.0));
        REQUIRE(bus->redo());

        // Save: die Datei gehoert jetzt zum Panel, der Stern geht
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const QString pfad = ordner.filePath(QStringLiteral("probe.lvloop"));
        REQUIRE(panel.save(pfad));
        CHECK(panel.file() == pfad);
        CHECK(datei->text() == QStringLiteral("probe.lvloop"));
        CHECK_FALSE(speichern->isEnabled());
        CHECK(speichernUnter->isEnabled());
        const Loop gespeichert = panel.loop();

        achse->addChannel();
        CHECK(datei->text() == QStringLiteral("probe.lvloop *"));
        CHECK(speichern->isEnabled());
        REQUIRE(bus->undo());
        CHECK(datei->text() == QStringLiteral("probe.lvloop"));  // zurueck auf dem Stand der Datei

        // laden: dieselbe Fassung, und ein alter Schritt fuer Undo gilt nicht mehr
        const std::size_t schritte = bus->undoCount();
        REQUIRE(panel.load(pfad));
        CHECK(panel.loop() == gespeichert);
        CHECK(achse->loop() == gespeichert);
        CHECK_FALSE(panel.unsaved());
        if (schritte > 0)
        {
            (void)bus->undo();  // ein Schritt aus der Ladung davor: er tut nichts
            CHECK(panel.loop() == gespeichert);
        }

        // --- die Tags: dasselbe Schema wie bei einem Song (S109), ueber Undo und in der Datei
        CHECK_FALSE(alsJson(panel.loop()).contains(QStringLiteral("tags")));  // ohne Tags kein Block
        LoopTags tags;
        tags.title = QStringLiteral("Mein Beat");
        tags.artist = QStringLiteral("Ich");
        tags.album = QStringLiteral("Erste Loops");
        tags.year = QStringLiteral("2026");
        tags.genre = QStringLiteral("Drums");
        tags.trackNumber = QStringLiteral("3");
        tags.text = QStringLiteral("[00:01.00]la la");
        panel.setTags(tags);
        CHECK(panel.loop().tags == tags);
        CHECK(bus->undoDescription() == "Edit tags");
        CHECK(panel.unsaved());
        REQUIRE(bus->undo());
        CHECK(panel.loop().tags == LoopTags{});
        REQUIRE(bus->redo());
        REQUIRE(panel.save(pfad));
        Loop mitTags;
        REQUIRE(loadLoop(pfad, mitTags));
        CHECK(mitTags.tags == tags);
        CHECK(mitTags == panel.loop());
        const Loop gespeichertMitTags = panel.loop();

        // --- was das Panel offen hat, sehen die anderen (L7 a): auch die ungespeicherte Fassung
        Loop offen;
        REQUIRE(getOpenLoop(pfad, offen));
        CHECK(offen == panel.loop());
        const std::uint64_t fassung = openVersion();
        achse->addChannel();
        CHECK(openVersion() != fassung);
        REQUIRE(getOpenLoop(pfad, offen));
        CHECK(offen == panel.loop());
        CHECK_FALSE(offen == gespeichertMitTags);
        CHECK_FALSE(getOpenLoop(ordner.filePath(QStringLiteral("anderer.lvloop")), offen));
        REQUIRE(bus->undo());

        // ein neues Panel: der zuletzt gespeicherte Loop steht wieder da
        LoopPanel wieder(dienste);
        CHECK(wieder.file() == pfad);
        CHECK(wieder.loop() == gespeichertMitTags);
        // ein Loop ohne Datei kann nirgends als Clip liegen: er ist nicht „offen"
        wieder.fresh();
        CHECK_FALSE(getOpenLoop(pfad, offen));
        REQUIRE(wieder.load(pfad));
        CHECK(getOpenLoop(pfad, offen));

        // `LUMIVIZ_LOOP_PANEL_BILD=<datei.png>` legt ein Bild des Panels mit dem Probe-Loop ab
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_LOOP_PANEL_BILD"); !bild.isEmpty())
        {
            Loop gezeigt = probe();
            (void)addChannel(gezeigt);
            (void)setChannelOn(gezeigt, 2, false);
            gezeigt.channels[2].clips = {{QStringLiteral("A"), 0, 1}};
            wieder.setLoop(gezeigt);
            wieder.barRuler()->select(0, 0);
            wieder.resize(900, 300);
            CHECK(wieder.grab().save(bild));
        }
    }

    TEST_CASE("Loop Panel: die Rueckfrage bei Ungespeichertem vor New und Load und vor dem Beenden der App")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        ServiceContainer dienste;
        const QString titel = QStringLiteral("Quit LumiViz");

        // --- die Ablage: ohne Panel fragt niemand; wer geht, nimmt nur die eigene Frage mit
        CHECK(mayQuit(titel));
        {
            const int einer = 0;
            const int anderer = 0;
            QString gesehen;
            registerQuitPrompt(&einer, [&gesehen](const QString& t) {
                gesehen = t;
                return false;
            });
            CHECK_FALSE(mayQuit(titel));
            CHECK(gesehen == titel);
            forgetQuitPrompt(&anderer);
            CHECK_FALSE(mayQuit(titel));
            forgetQuitPrompt(&einer);
            CHECK(mayQuit(titel));
        }

        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const QString pfad = ordner.filePath(QStringLiteral("beat.lvloop"));
        REQUIRE(saveLoop(probe(), pfad));
        {
            LoopPanel panel(dienste);  // nicht gezeigt: kein Fenster, die Antwort kommt vom Test
            REQUIRE(panel.load(pfad));
            const Loop geladen = panel.loop();
            int gefragt = 0;
            const auto antwort = [&gefragt](Confirmation r) {
                return [&gefragt, r] {
                    ++gefragt;
                    return r;
                };
            };

            // nichts geaendert: keine Frage — auch nicht ueber die Ablage, wie das Hauptfenster fragt
            CHECK(panel.mayReplace(titel, antwort(Confirmation::Stay)));
            CHECK(gefragt == 0);
            CHECK(mayQuit(titel));

            panel.barRuler()->addChannel();
            REQUIRE(panel.unsaved());

            // Cancel: bleiben, nichts geschieht
            CHECK_FALSE(panel.mayReplace(titel, antwort(Confirmation::Stay)));
            CHECK(gefragt == 1);
            CHECK(panel.unsaved());

            // Discard: es darf weitergehen, die Datei bleibt, wie sie war
            CHECK(panel.mayReplace(titel, antwort(Confirmation::Discard)));
            CHECK(gefragt == 2);
            Loop inDatei;
            REQUIRE(loadLoop(pfad, inDatei));
            CHECK(inDatei == geladen);

            // Save: in die eigene Datei, ohne Dialog — danach gibt es nichts Ungespeichertes
            CHECK(panel.mayReplace(titel, antwort(Confirmation::Save)));
            CHECK(gefragt == 3);
            CHECK_FALSE(panel.unsaved());
            REQUIRE(loadLoop(pfad, inDatei));
            CHECK(inDatei == panel.loop());
            CHECK(inDatei.channels.size() == geladen.channels.size() + 1);
            CHECK(mayQuit(titel));
        }
        CHECK(mayQuit(titel));  // das Panel ist weg
    }

    TEST_CASE("Loop Panel: ein Loop aus dem Audio Browser (LoadLoopEvent) wird geladen")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        ServiceContainer dienste;
        dienste.registerSingleton<IEventBus>([](ServiceContainer&) { return std::make_unique<EventBus>(); });
        IEventBus* bus = dienste.tryResolve<IEventBus>();
        REQUIRE(bus != nullptr);

        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const QString pfad = ordner.filePath(QStringLiteral("beat.lvloop"));
        REQUIRE(saveLoop(probe(), pfad));
        const QString fremd = ordner.filePath(QStringLiteral("fremd.lvloop"));
        {
            QFile f(fremd);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write("{ \"format\": \"etwas anderes\" }");
        }

        LoopPanel panel(dienste);  // nicht gezeigt und nie sichtbar gewesen: das Abo steht trotzdem
        auto* bericht = panel.findChild<QLabel*>(QStringLiteral("loopReport"));
        REQUIRE(bericht != nullptr);
        CHECK_FALSE(panel.loaded());

        bus->publish(LoadLoopEvent{pfad.toStdString()});
        CHECK(panel.loaded());
        // Publish (S125): der Knopf in der Datei-Zeile; ▶ aus Import package erreicht das Panel (ohne Engine: still)
        auto* publish = panel.findChild<QPushButton*>(QStringLiteral("loopPublish"));
        REQUIRE(publish != nullptr);
        CHECK(publish->text() == QStringLiteral("Publish..."));
        bus->publish(PreviewSoundFileEvent(false, pfad.toStdString()));
        bus->publish(PreviewSoundFileEvent(true, pfad.toStdString()));
        CHECK(panel.file() == pfad);
        REQUIRE(panel.loop().channels.size() == 2);
        CHECK(panel.loop().channels[0].name == QStringLiteral("Drums"));
        CHECK(panel.barRuler()->loop() == panel.loop());
        CHECK_FALSE(panel.unsaved());

        // eine Datei, die kein Loop ist: es bleibt, was geladen war, und der Bericht sagt es
        bus->publish(LoadLoopEvent{fremd.toStdString()});
        CHECK(panel.file() == pfad);
        CHECK(bericht->text().contains(QStringLiteral("Not a loop file")));
        CHECK_FALSE(panel.openFile(fremd));
        CHECK(panel.openFile(pfad));
        CHECK(bericht->text().isEmpty());
    }
    // Stufe 27e-2 (S139, Entscheid Patrik LL12 a): der Fader im Kopf jedes Kanals —
    // ueber das Panel und die Achse, wie im Programm (Memory „Test-Eingaben wie im Programm")
    TEST_CASE("Loop Fader 27e-2: im Kopf der Kanaele — Feld, Ziehen, Rad, Ctrl+Klick, Doppelklick, Undo, Hinweis")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = dienste.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);
        LoopPanel panel(dienste);  // nicht gezeigt
        panel.resize(900, 300);
        auto* clipZeile = panel.findChild<QLabel*>(QStringLiteral("loopClip"));
        REQUIRE(clipZeile != nullptr);
        Loop loop = probe();
        loop.channels[1].gainDb = 4.0;
        panel.fresh();  // wie im Programm: erst New (oder Load), dann ist die Achse bereit
        panel.setLoop(loop);
        BarRuler& achse = *panel.barRuler();
        achse.resize(900, 220);
        const auto gain = [&achse](int k) { return achse.loop().channels[static_cast<std::size_t>(k)].gainDb; };

        // --- der Kopf ist breiter, das Feld steht rechts darin
        CHECK(achse.headerWidth() == BarRuler::kLoopHeaderWidth);
        CHECK(achse.xOfBar(0) == achse.headerWidth());
        const QRect feld0 = achse.faderField(0);
        REQUIRE_FALSE(feld0.isEmpty());
        CHECK(feld0.right() < achse.headerWidth());
        CHECK(feld0.left() > 60);  // der Name behaelt Platz
        CHECK(achse.faderField(9).isEmpty());
        CHECK(BarRuler::faderText(0.0) == QStringLiteral("0.0 dB"));
        CHECK(BarRuler::faderText(4.0) == QStringLiteral("+4.0 dB"));
        CHECK(BarRuler::faderText(-6.5) == QStringLiteral("−6.5 dB"));
        CHECK(BarRuler::faderText(kChannelGainMinDb) == QStringLiteral("−∞ dB"));
        CHECK(BarRuler::faderText(-0.04) == QStringLiteral("0.0 dB"));

        // --- ueber dem Feld: der Hinweis in der Zeile, wieder weg daneben
        maus(achse, QEvent::MouseMove, feld0.center(), Qt::NoButton, Qt::NoButton);
        CHECK(clipZeile->text() == BarRuler::faderHint());
        CHECK(achse.cursor().shape() == Qt::SizeVerCursor);
        maus(achse, QEvent::MouseMove, QPoint(20, feld0.center().y()), Qt::NoButton, Qt::NoButton);
        CHECK(clipZeile->text() != BarRuler::faderHint());

        // --- ziehen: 20 Pixel hinauf = +2,0 dB, ein Undo-Schritt; der Name wird dabei nicht gezogen
        const QPoint mitte = feld0.center();
        maus(achse, QEvent::MouseButtonPress, mitte, Qt::LeftButton, Qt::LeftButton);
        maus(achse, QEvent::MouseMove, mitte - QPoint(0, 10), Qt::NoButton, Qt::LeftButton);
        CHECK(achse.draggedFader() == 0);
        CHECK(achse.draggedChannel() == -1);
        maus(achse, QEvent::MouseMove, mitte - QPoint(0, 20), Qt::NoButton, Qt::LeftButton);
        CHECK(clipZeile->text() == QStringLiteral("Channel gain: +2.0 dB"));
        CHECK(gain(0) == doctest::Approx(2.0));
        CHECK(panel.loop().channels[0].gainDb == 0.0);  // erst beim Loslassen
        maus(achse, QEvent::MouseButtonRelease, mitte - QPoint(0, 20), Qt::LeftButton, Qt::NoButton);
        CHECK(panel.loop().channels[0].gainDb == doctest::Approx(2.0));
        CHECK(bus->undoDescription() == "Channel gain");
        // mit Shift fein: 10 Pixel = 0,2 dB, in Schritten von 0,1
        maus(achse, QEvent::MouseButtonPress, mitte, Qt::LeftButton, Qt::LeftButton);
        maus(achse, QEvent::MouseMove, mitte - QPoint(0, 10), Qt::NoButton, Qt::LeftButton, Qt::ShiftModifier);
        maus(achse, QEvent::MouseButtonRelease, mitte - QPoint(0, 10), Qt::LeftButton, Qt::NoButton, Qt::ShiftModifier);
        CHECK(panel.loop().channels[0].gainDb == doctest::Approx(2.2));
        // weit hinunter: an der unteren Grenze still
        maus(achse, QEvent::MouseButtonPress, mitte, Qt::LeftButton, Qt::LeftButton);
        maus(achse, QEvent::MouseMove, mitte + QPoint(0, 2000), Qt::NoButton, Qt::LeftButton);
        maus(achse, QEvent::MouseButtonRelease, mitte + QPoint(0, 2000), Qt::LeftButton, Qt::NoButton);
        CHECK(panel.loop().channels[0].gainDb == kChannelGainMinDb);
        // Undo nimmt die Zuege einzeln zurueck
        REQUIRE(bus->undo());
        CHECK(panel.loop().channels[0].gainDb == doctest::Approx(2.2));
        REQUIRE(bus->undo());
        REQUIRE(bus->undo());
        CHECK(panel.loop().channels[0].gainDb == 0.0);

        // --- das Rad: 0,5 dB je Raste, mit Shift 0,1 dB; es rollt dort nicht
        const auto rad = [&achse](QPoint ort, int grad, Qt::KeyboardModifiers dazu = Qt::NoModifier) {
            QWheelEvent ereignis(QPointF(ort), QPointF(achse.mapToGlobal(ort)), QPoint(), QPoint(0, grad), Qt::NoButton,
                                 dazu, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(&achse, &ereignis);
        };
        const QRect feld1 = achse.faderField(1);
        rad(feld1.center(), 240);
        CHECK(panel.loop().channels[1].gainDb == doctest::Approx(5.0));
        rad(feld1.center(), -120, Qt::ShiftModifier);
        CHECK(panel.loop().channels[1].gainDb == doctest::Approx(4.9));
        rad(feld1.center(), 60);  // eine halbe Raste: noch nichts
        CHECK(panel.loop().channels[1].gainDb == doctest::Approx(4.9));
        rad(feld1.center(), 60);
        CHECK(panel.loop().channels[1].gainDb == doctest::Approx(5.5));  // 4,9 + 0,5 = 5,4, auf den halben dB gerundet
        // Ctrl+Klick: 0 dB
        maus(achse, QEvent::MouseButtonPress, feld1.center(), Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
        maus(achse, QEvent::MouseButtonRelease, feld1.center(), Qt::LeftButton, Qt::NoButton, Qt::ControlModifier);
        CHECK(panel.loop().channels[1].gainDb == 0.0);
        // die obere Grenze
        achse.setChannelGain(1, 99.0);
        CHECK(panel.loop().channels[1].gainDb == kChannelGainMaxDb);

        // --- Doppelklick: tippen, auch mit Komma, Minuszeichen und -inf
        QString frage;
        QString antwort = QStringLiteral("−6,5 dB");
        lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& d) {
            auto* feld = d.findChild<QLineEdit*>();
            REQUIRE(feld != nullptr);
            frage = d.windowTitle();
            feld->setText(antwort);
            return static_cast<int>(QDialog::Accepted);
        });
        const auto doppelklick = [&achse](QPoint ort) {
            maus(achse, QEvent::MouseButtonPress, ort, Qt::LeftButton, Qt::LeftButton);
            maus(achse, QEvent::MouseButtonRelease, ort, Qt::LeftButton, Qt::NoButton);
            maus(achse, QEvent::MouseButtonDblClick, ort, Qt::LeftButton, Qt::LeftButton);
            maus(achse, QEvent::MouseButtonRelease, ort, Qt::LeftButton, Qt::NoButton);
        };
        doppelklick(feld0.center());
        CHECK(frage == QStringLiteral("Channel gain"));
        CHECK(panel.loop().channels[0].gainDb == doctest::Approx(-6.5));
        antwort = QStringLiteral("-inf");
        doppelklick(feld0.center());
        CHECK(panel.loop().channels[0].gainDb == kChannelGainMinDb);
        antwort = QStringLiteral("abc");  // keine Zahl: nichts
        doppelklick(feld0.center());
        CHECK(panel.loop().channels[0].gainDb == kChannelGainMinDb);
        lumi::ui::setzeDialogBeobachterFuerTests({});

        // --- der Schalter Limiter (27e-3, LL7 a): gehoert zum Loop, Vorgabe an, ein Undo-Schritt
        auto* limiter = panel.findChild<QCheckBox*>(QStringLiteral("loopLimiter"));
        REQUIRE(limiter != nullptr);
        CHECK(limiter->isChecked());
        limiter->click();
        CHECK_FALSE(panel.loop().limiter);
        CHECK(bus->undoDescription() == "Turn off limiter");
        REQUIRE(bus->undo());
        CHECK(panel.loop().limiter);
        CHECK(limiter->isChecked());
        Loop ohneLimiter = panel.loop();
        ohneLimiter.limiter = false;
        panel.setLoop(ohneLimiter);
        CHECK_FALSE(limiter->isChecked());

        // --- `LUMIVIZ_LOOP_FADER_BILD=<datei.png>` legt ein Bild des Panels mit Fadern ab
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_LOOP_FADER_BILD"); !bild.isEmpty())
        {
            Loop gezeigt = probe();
            (void)addChannel(gezeigt);
            (void)setChannelOn(gezeigt, 2, false);
            gezeigt.channels[2].clips = {{QStringLiteral("A"), 0, 1}};
            gezeigt.channels[0].gainDb = 4.0;
            gezeigt.channels[1].gainDb = -6.5;
            gezeigt.channels[2].gainDb = kChannelGainMinDb;
            panel.setLoop(gezeigt);
            panel.barRuler()->select(0, 0);
            maus(*panel.barRuler(), QEvent::MouseMove, panel.barRuler()->faderField(1).center(), Qt::NoButton,
                 Qt::NoButton);
            CHECK(panel.grab().save(bild));
        }
    }
}
