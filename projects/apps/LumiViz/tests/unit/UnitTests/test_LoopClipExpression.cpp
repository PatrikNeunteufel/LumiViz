/**
 ****************************************************************************************
 * @file   test_LoopClipExpression.cpp
 * @brief  Loop, Stufen 28e und 28g: die Expression als Kurve auf dem Clip im Loop-Panel,
 *         bearbeitet in einer Ueberlagerung (docs/audio/Spielweisen_Konzept.md §1a;
 *         Entscheide Patrik S140/S141: SF5 d, SK8 a; S280: Ü1 a, Ü2 a — loesen SK13 a ab)
 *
 * @author Patrik Neunteufel
 * @date   October 2026, December 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster, wie im Programm: die Achse meldet, das Panel
 * fuehrt ueber den CommandBus aus. `LUMIVIZ_LOOP_EXPRESSION_BILD=<datei.png>` legt zwei
 * Bilder der Achse ab: ohne Ueberlagerung (ein stiller Clip mit „silent“) und mit
 * (`_overlay`: alle Kurven mit Punkten, ein Clip ohne Kurve mit der Linie bei 1).
 *
 * - Geometrie: Wert und Stelle hin und zurueck, Sechzehntel eines Takts, mit Alt frei.
 * - Ohne Ueberlagerung ist keine Kurve greifbar: ein Zug an der Linie verschiebt den Clip
 *   (der Befund S280: dort entstand vorher der Punkt `[0, 0]`).
 * - Die Ueberlagerung mit E, Knopf und Menue ein, mit E, Knopf und Esc aus.
 * - In ihr setzt ein Klick irgendwo im Clip einen Punkt, ziehen verschiebt (zwischen den
 *   Nachbarn), Doppelklick loescht (und oeffnet keinen Editor), im Menue *Delete point* und
 *   *Clear expression* — je ein Undo-Schritt; Clips werden weder verschoben noch markiert.
 * - „silent“ am Namen eines Clips, der auf ganzer Laenge still ist.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/ClipKurve.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/Taktachse.hpp"
#include "UI/widgets/Bedienhilfe.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QFileInfo>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QSettings>

#include <memory>

using namespace lumi::loop;

namespace
{

/// Zwei Basen (A: 4 Takte, B: 8 Takte), zwei Kanaele — wie in test_LoopArrangement:
/// Drums: A ab Takt 0 zweimal, B ab Takt 8; Perc: A ab Takt 4.
Loop probe()
{
    Loop loop;
    Muster a;
    a.name = QStringLiteral("A");
    a.takte = 4;
    Muster b;
    b.name = QStringLiteral("B");
    b.takte = 8;
    loop.muster = {a, b};
    loop.kanaele = {{QStringLiteral("Drums"), true, {{QStringLiteral("A"), 0, 2}, {QStringLiteral("B"), 8, 1}}},
                    {QStringLiteral("Perc"), true, {{QStringLiteral("A"), 4, 1}}}};
    return loop;
}

void maus(QWidget& ziel, QEvent::Type art, QPoint ort, Qt::MouseButton taste, Qt::MouseButtons tasten,
          Qt::KeyboardModifiers dazu = Qt::NoModifier)
{
    QMouseEvent ereignis(art, QPointF(ort), QPointF(ziel.mapToGlobal(ort)), taste, tasten, dazu);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

void klick(QWidget& ziel, QPoint ort)
{
    maus(ziel, QEvent::MouseButtonPress, ort, Qt::LeftButton, Qt::LeftButton);
    maus(ziel, QEvent::MouseButtonRelease, ort, Qt::LeftButton, Qt::NoButton);
}

void ziehe(QWidget& ziel, QPoint von, QPoint nach, Qt::KeyboardModifiers dazu = Qt::NoModifier)
{
    maus(ziel, QEvent::MouseButtonPress, von, Qt::LeftButton, Qt::LeftButton, dazu);
    maus(ziel, QEvent::MouseMove, (von + nach) / 2, Qt::NoButton, Qt::LeftButton, dazu);
    maus(ziel, QEvent::MouseMove, nach, Qt::NoButton, Qt::LeftButton, dazu);
    maus(ziel, QEvent::MouseButtonRelease, nach, Qt::LeftButton, Qt::NoButton, dazu);
}

void taste(QWidget& ziel, Qt::Key k, Qt::KeyboardModifiers dazu = Qt::NoModifier)
{
    QKeyEvent druck(QEvent::KeyPress, k, dazu);
    QCoreApplication::sendEvent(&ziel, &druck);
}

/// Die Eintraege des Menues am Ort, mit „ (off)“ fuer graue; `waehle` = dieser wird ausgeloest.
QStringList menueAm(QWidget& ziel, QPoint ort, const QString& waehle = {})
{
    QStringList eintraege;
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        QAction* treffer = nullptr;
        for (QAction* a : menue.actions())
        {
            if (a->isSeparator()) continue;
            eintraege << a->text() + (a->isEnabled() ? QString() : QStringLiteral(" (off)"));
            if (a->text() == waehle) treffer = a;
        }
        return treffer;
    });
    QContextMenuEvent rechts(QContextMenuEvent::Mouse, ort, ziel.mapToGlobal(ort));
    QCoreApplication::sendEvent(&ziel, &rechts);
    lumi::ui::setzeMenueBeobachterFuerTests({});
    return eintraege;
}

struct EigeneEinstellungen
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    EigeneEinstellungen()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopClipExpression"));
        QSettings().clear();
    }
    ~EigeneEinstellungen()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Panel und Achse wie im Programm (nicht gezeigt), mit eigenem CommandBus.
struct Aufbau
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    EigeneEinstellungen einstellungen;
    ServiceContainer dienste;
    ICommandBus* bus = nullptr;
    std::unique_ptr<LoopPanel> panel;
    Taktachse* achse = nullptr;
    QLabel* clipZeile = nullptr;

    Aufbau()
    {
        dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        bus = dienste.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);
        panel = std::make_unique<LoopPanel>(dienste);
        panel->resize(1200, 300);
        clipZeile = panel->findChild<QLabel*>(QStringLiteral("loopClip"));
        REQUIRE(clipZeile != nullptr);
        panel->neu();  // wie im Programm: erst New (oder Load), dann ist die Achse bereit
        panel->setzeLoop(probe());
        achse = panel->taktachse();
        achse->resize(1200, 220);
    }
    [[nodiscard]] const std::vector<SpurPunkt>& kurve(int k, int c) const
    {
        return panel->loop().kanaele[static_cast<std::size_t>(k)].clips[static_cast<std::size_t>(c)].expression;
    }
    [[nodiscard]] const LoopClip& clip(int k, int c) const
    {
        return achse->loop().kanaele[static_cast<std::size_t>(k)].clips[static_cast<std::size_t>(c)];
    }
};

}  // namespace

TEST_SUITE("LoopClipExpression")
{
    TEST_CASE("Loop Clip Expression 28g: ohne Ueberlagerung verschiebt ein Zug an der Linie den Clip (Befund S280)")
    {
        Aufbau a;
        Taktachse& achse = *a.achse;
        achse.waehle(0, 1);  // B allein markiert — wie vor S280 die Bedingung fuer die Linie
        const QRect r = achse.clipRechteck(0, 1);
        CHECK(achse.ueberlagerung().isEmpty());
        CHECK_FALSE(achse.kurveGreifbar(0, 1));
        // der Griff 4 px unter der Oberkante, wo bis S280 die Linie „Expression 1“ lag: nach links
        // unten gezogen — in den Kanal Perc, an Takt 12 (dort ist Platz)
        const QPoint oben(r.center().x(), Taktachse::yVonAusdruck(r, 1.0));
        const QRect perc = achse.clipRechteck(1, 0);
        const QPoint ziel(oben.x() + achse.xVonTakt(4) - achse.xVonTakt(0), perc.bottom() + 30);
        ziehe(achse, oben, ziel);
        CHECK(a.bus->undoDescription() == "Move clip");
        REQUIRE(a.panel->loop().kanaele[1].clips.size() == 2);
        for (const Kanal& kanal : a.panel->loop().kanaele)
            for (const LoopClip& clip : kanal.clips) CHECK(clip.expression.empty());
        // auch ein Klick setzt keinen Punkt, und der Doppelklick oeffnet den Editor wie immer
        int editoren = 0;
        QObject::connect(&achse, &Taktachse::editorVerlangt, &achse, [&editoren](const QString&) { ++editoren; });
        const QPoint mitte = achse.clipRechteck(0, 0).center();
        klick(achse, mitte);
        maus(achse, QEvent::MouseButtonDblClick, mitte, Qt::LeftButton, Qt::LeftButton);
        maus(achse, QEvent::MouseButtonRelease, mitte, Qt::LeftButton, Qt::NoButton);
        CHECK(editoren == 1);
        CHECK(a.kurve(0, 0).empty());
    }

    TEST_CASE("Loop Clip Expression 28g: die Ueberlagerung ein und aus — Taste E, Knopf, Menue, Esc")
    {
        Aufbau a;
        Taktachse& achse = *a.achse;
        QStringList gemeldet;
        QObject::connect(&achse, &Taktachse::ueberlagerungGeaendert, &achse,
                         [&gemeldet](const QString& kennung) { gemeldet << kennung; });
        REQUIRE(clipKurven().size() == 1);
        CHECK(clipKurven().front().kennung == kennungExpression());
        // die Taste E schaltet ein und wieder aus
        taste(achse, Qt::Key_E);
        CHECK(achse.ueberlagerung() == kennungExpression());
        CHECK(a.clipZeile->text().startsWith(QStringLiteral("Expression overlay")));
        taste(achse, Qt::Key_E);
        CHECK(achse.ueberlagerung().isEmpty());
        // Ctrl+E ist nicht die Taste (Ü2 a: ohne Modifier)
        taste(achse, Qt::Key_E, Qt::ControlModifier);
        CHECK(achse.ueberlagerung().isEmpty());
        // der Knopf im Kopf: links neben dem Lineal, ganz in der Namensspalte
        const QRect knopf = achse.ueberlagerungKnopf(0);
        REQUIRE(knopf.isValid());
        CHECK(knopf.right() < achse.kopfBreite());
        CHECK(knopf.bottom() < 24);
        klick(achse, knopf.center());
        CHECK(achse.ueberlagerung() == kennungExpression());
        // Esc schaltet aus
        taste(achse, Qt::Key_Escape);
        CHECK(achse.ueberlagerung().isEmpty());
        // das Menue eines Clips bietet sie an
        const QStringList eintraege = menueAm(achse, achse.clipRechteck(0, 0).center(), QStringLiteral("Edit expression (E)"));
        CHECK(eintraege.contains(QStringLiteral("Edit expression (E)")));
        CHECK(eintraege.contains(QStringLiteral("Clear expression (off)")));
        CHECK(achse.ueberlagerung() == kennungExpression());
        klick(achse, knopf.center());
        CHECK(achse.ueberlagerung().isEmpty());
        CHECK(gemeldet == QStringList{kennungExpression(), QString(), kennungExpression(), QString(), kennungExpression(), QString()});
    }

    TEST_CASE("Loop Clip Expression 28g: in der Ueberlagerung setzen, ziehen, loeschen, Clear expression, Undo")
    {
        Aufbau a;
        Taktachse& achse = *a.achse;
        int editoren = 0;
        QObject::connect(&achse, &Taktachse::editorVerlangt, &achse, [&editoren](const QString&) { ++editoren; });

        // --- Geometrie: Wert und Stelle hin und zurueck
        const QRect r = achse.clipRechteck(0, 0);
        REQUIRE(r.height() >= 20);
        CHECK(Taktachse::ausdruckBei(r, Taktachse::yVonAusdruck(r, 0.5)) == doctest::Approx(0.5));
        CHECK(Taktachse::yVonAusdruck(r, 1.0) < Taktachse::yVonAusdruck(r, 0.0));
        CHECK(Taktachse::ausdruckBei(r, r.top()) == 1.0);
        CHECK(achse.clipStelleBei(a.clip(0, 0), achse.xVonClipStelle(a.clip(0, 0), 2.5), false) == 2.5);
        CHECK(achse.clipStelleBei(a.clip(0, 0), achse.xVonClipStelle(a.clip(0, 0), 3.0), false) == 3.0);

        // --- in der Ueberlagerung ist jeder Clip greifbar, auch ohne Markierung
        const QPoint aufLinie(achse.xVonClipStelle(a.clip(0, 0), 2.0), Taktachse::yVonAusdruck(r, 1.0));
        CHECK_FALSE(achse.aufAusdruck(0, 0, aufLinie));
        taste(achse, Qt::Key_E);
        REQUIRE(achse.ueberlagerung() == kennungExpression());
        CHECK(achse.kurveGreifbar(0, 0));
        CHECK(achse.kurveGreifbar(0, 1));
        CHECK(achse.kurveGreifbar(1, 0));
        CHECK(achse.aufAusdruck(0, 0, aufLinie));
        CHECK(achse.aufAusdruck(0, 0, aufLinie + QPoint(0, 10)));  // irgendwo im Clip
        // ueber dem Clip: Zeiger und Hinweis
        maus(achse, QEvent::MouseMove, aufLinie, Qt::NoButton, Qt::NoButton);
        CHECK(achse.cursor().shape() == Qt::CrossCursor);
        CHECK(a.clipZeile->text().startsWith(QStringLiteral("Expression: click to set a point")));

        // --- ein Klick setzt einen Punkt — ein Undo-Schritt, im Loop angekommen
        klick(achse, aufLinie);
        CHECK(a.bus->undoDescription() == "Add expression point");
        CHECK(a.kurve(0, 0) == std::vector<SpurPunkt>{{2.0, 1.0}});
        CHECK(a.clip(0, 0).startTakt == 0);  // der Clip ist nicht verschoben

        // --- ziehen: auf Takt 3, halbe Staerke
        const QPoint ziel(achse.xVonClipStelle(a.clip(0, 0), 3.0), Taktachse::yVonAusdruck(r, 0.5));
        ziehe(achse, aufLinie, ziel);
        CHECK(a.bus->undoDescription() == "Move expression point");
        CHECK(a.kurve(0, 0) == std::vector<SpurPunkt>{{3.0, 0.5}});
        CHECK(a.clip(0, 0).startTakt == 0);
        // ueber dem Punkt: der Hinweis nennt den Pegel (SK9 a)
        maus(achse, QEvent::MouseMove, ziel, Qt::NoButton, Qt::NoButton);
        CHECK(achse.cursor().shape() == Qt::SizeAllCursor);
        CHECK(a.clipZeile->text().startsWith(QStringLiteral("Expression -12.0 dB")));
        // mit Alt frei
        const QPoint frei(ziel.x() + 3, ziel.y());
        ziehe(achse, ziel, frei, Qt::AltModifier);
        CHECK(a.kurve(0, 0).front().stelle == achse.clipStelleBei(a.clip(0, 0), frei.x(), true));
        const double stelleFrei = a.kurve(0, 0).front().stelle;

        // --- ein zweiter Punkt; er bleibt beim Ziehen hinter dem ersten
        const QPoint zweiter(achse.xVonClipStelle(a.clip(0, 0), 6.0), Taktachse::yVonAusdruck(r, 0.5));
        klick(achse, zweiter);
        REQUIRE(a.kurve(0, 0).size() == 2);
        // (der Zug geht ueber Takt 3,5 — dort war noch Platz, dort bleibt er; Takt 1 laege davor)
        ziehe(achse, zweiter, QPoint(achse.xVonClipStelle(a.clip(0, 0), 1.0), zweiter.y()));
        REQUIRE(a.kurve(0, 0).size() == 2);
        CHECK(a.kurve(0, 0).back().stelle == 3.5);
        CHECK(a.kurve(0, 0).back().stelle > a.kurve(0, 0).front().stelle);
        REQUIRE(a.bus->undo());  // wieder auf Takt 6
        REQUIRE(a.kurve(0, 0).back().stelle == 6.0);

        // --- ein Doppelklick auf den Punkt loescht ihn — und oeffnet keinen Editor
        maus(achse, QEvent::MouseButtonPress, zweiter, Qt::LeftButton, Qt::LeftButton);
        maus(achse, QEvent::MouseButtonRelease, zweiter, Qt::LeftButton, Qt::NoButton);
        maus(achse, QEvent::MouseButtonDblClick, zweiter, Qt::LeftButton, Qt::LeftButton);
        maus(achse, QEvent::MouseButtonRelease, zweiter, Qt::LeftButton, Qt::NoButton);
        CHECK(a.bus->undoDescription() == "Delete expression point");
        CHECK(a.kurve(0, 0) == std::vector<SpurPunkt>{{stelleFrei, 0.5}});
        CHECK(editoren == 0);
        REQUIRE(a.bus->undo());  // Undo bringt ihn zurueck
        CHECK(a.kurve(0, 0).size() == 2);

        // --- das Menue in der Ueberlagerung: am Punkt Delete point, sonst grau; Clear expression
        CHECK(menueAm(achse, zweiter, QStringLiteral("Delete point")) ==
              QStringList{QStringLiteral("Delete point"), QStringLiteral("Clear expression"), QStringLiteral("Back to the clips (E)")});
        CHECK(a.bus->undoDescription() == "Delete expression point");
        REQUIRE(a.bus->undo());
        const QPoint mitte = achse.clipRechteck(0, 0).center() + QPoint(0, -2);
        REQUIRE(achse.ausdruckPunktBei(0, 0, mitte) < 0);
        CHECK(menueAm(achse, mitte, QStringLiteral("Clear expression")).front() == QStringLiteral("Delete point (off)"));
        CHECK(a.bus->undoDescription() == "Clear expression");
        CHECK(a.kurve(0, 0).empty());
        CHECK(menueAm(achse, mitte).contains(QStringLiteral("Clear expression (off)")));
        REQUIRE(a.bus->undo());  // die Kurve wieder da
        REQUIRE(a.kurve(0, 0).size() == 2);

        // --- Clips werden nicht verschoben oder markiert: ein Zug setzt einen Punkt in Perc
        achse.waehle(0, 0);
        const QRect perc = achse.clipRechteck(1, 0);
        const QPoint percMitte = perc.center();
        ziehe(achse, percMitte, percMitte + QPoint(achse.xVonTakt(1) - achse.xVonTakt(0), 0));
        CHECK(a.bus->undoDescription() == "Add expression point");
        CHECK(a.clip(1, 0).startTakt == 4);
        CHECK(a.kurve(1, 0).size() == 1);
        // auf freier Flaeche kein Rahmen und keine Abwahl; Entf und Ctrl+D tun nichts
        klick(achse, QPoint(achse.xVonTakt(20), perc.center().y()));
        CHECK(achse.gewaehlterKanal() == 1);
        const std::size_t clipsVorher = a.panel->loop().kanaele[1].clips.size();
        taste(achse, Qt::Key_D, Qt::ControlModifier);
        taste(achse, Qt::Key_Delete);
        CHECK(a.panel->loop().kanaele[1].clips.size() == clipsVorher);
        CHECK(a.bus->undoDescription() == "Add expression point");

        // --- Esc waehrend eines Zugs bricht nur den Zug ab, der zweite Esc verlaesst die Ueberlagerung
        maus(achse, QEvent::MouseButtonPress, percMitte, Qt::LeftButton, Qt::LeftButton);
        taste(achse, Qt::Key_Escape);
        maus(achse, QEvent::MouseButtonRelease, percMitte, Qt::LeftButton, Qt::NoButton);
        CHECK(achse.ueberlagerung() == kennungExpression());
        taste(achse, Qt::Key_Escape);
        CHECK(achse.ueberlagerung().isEmpty());
        CHECK_FALSE(achse.kurveGreifbar(0, 0));

        if (const QString bild = qEnvironmentVariable("LUMIVIZ_LOOP_EXPRESSION_BILD"); !bild.isEmpty())
        {
            // ohne Ueberlagerung: A x 2 mit Kurve, B ohne, Perc still auf ganzer Laenge („silent“)
            Loop mitKurven = a.panel->loop();
            mitKurven.kanaele[1].clips[0].expression = {{0.0, 0.0}};
            a.panel->setzeLoop(mitKurven);
            achse.resize(1200, 160);
            CHECK(achse.grab().save(bild));
            taste(achse, Qt::Key_E);
            const QFileInfo info(bild);
            CHECK(achse.grab().save(info.path() + QStringLiteral("/") + info.completeBaseName() + QStringLiteral("_overlay.") +
                                    info.suffix()));
        }
    }

    TEST_CASE("Loop Clip Expression 28g: still auf ganzer Laenge — „silent“ am Namen")
    {
        LoopClip clip{QStringLiteral("A"), 0, 2};
        CHECK_FALSE(stillAufGanzerLaenge(clip, 8.0));  // ohne Kurve: 1
        clip.expression = {{0.0, 0.0}};                 // der Fall aus dem Kuehreihen (S280)
        CHECK(stillAufGanzerLaenge(clip, 8.0));
        clip.expression = {{-2.0, 0.0}, {9.0, 0.0}};    // Punkte nur ausserhalb, beide 0
        CHECK(stillAufGanzerLaenge(clip, 8.0));
        clip.expression = {{1.0, 0.0}};                 // davor gilt die Vorgabe 1
        CHECK_FALSE(stillAufGanzerLaenge(clip, 8.0));
        clip.expression = {{0.0, 1.0}, {2.0, 0.0}};     // erst laut, dann still
        CHECK_FALSE(stillAufGanzerLaenge(clip, 8.0));
        clip.expression = {{0.0, 0.0}, {4.0, 0.0}, {4.0, 0.3}};  // ein Sprung nach oben
        CHECK_FALSE(stillAufGanzerLaenge(clip, 8.0));
        clip.expression = {{0.0, 0.0}, {9.0, 0.5}};     // steigt im Clip
        CHECK_FALSE(stillAufGanzerLaenge(clip, 8.0));
    }
}
