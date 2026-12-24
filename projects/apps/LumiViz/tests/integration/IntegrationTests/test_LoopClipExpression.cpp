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

#include "loop/ClipCurve.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/BarRuler.hpp"
#include "UI/widgets/OperationHelp.hpp"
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

void mouse(QWidget& target, QEvent::Type art, QPoint place, Qt::MouseButton key, Qt::MouseButtons keys,
          Qt::KeyboardModifiers add = Qt::NoModifier)
{
    QMouseEvent event(art, QPointF(place), QPointF(target.mapToGlobal(place)), key, keys, add);
    QCoreApplication::sendEvent(&target, &event);
}

void click(QWidget& target, QPoint place)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton);
}

void drag(QWidget& target, QPoint from, QPoint to, Qt::KeyboardModifiers add = Qt::NoModifier)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseMove, (from + to) / 2, Qt::NoButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton, add);
}

void key(QWidget& target, Qt::Key k, Qt::KeyboardModifiers add = Qt::NoModifier)
{
    QKeyEvent pressure(QEvent::KeyPress, k, add);
    QCoreApplication::sendEvent(&target, &pressure);
}

/// Die Eintraege des Menues am Ort, mit „ (off)“ fuer graue; `waehle` = dieser wird ausgeloest.
QStringList menuAt(QWidget& target, QPoint place, const QString& select = {})
{
    QStringList entries;
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        QAction* matches = nullptr;
        for (QAction* a : menu.actions())
        {
            if (a->isSeparator()) continue;
            entries << a->text() + (a->isEnabled() ? QString() : QStringLiteral(" (off)"));
            if (a->text() == select) matches = a;
        }
        return matches;
    });
    QContextMenuEvent right(QContextMenuEvent::Mouse, place, target.mapToGlobal(place));
    QCoreApplication::sendEvent(&target, &right);
    lumi::ui::setMenuObserverForTests({});
    return entries;
}

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopClipExpression"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Panel und Achse wie im Programm (nicht gezeigt), mit eigenem CommandBus.
struct Setup
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    OwnSettings settings;
    ServiceContainer services;
    ICommandBus* bus = nullptr;
    std::unique_ptr<LoopPanel> panel;
    BarRuler* axis = nullptr;
    QLabel* clipRow = nullptr;

    Setup()
    {
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        bus = services.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);
        panel = std::make_unique<LoopPanel>(services);
        panel->resize(1200, 300);
        clipRow = panel->findChild<QLabel*>(QStringLiteral("loopClip"));
        REQUIRE(clipRow != nullptr);
        panel->fresh();  // wie im Programm: erst New (oder Load), dann ist die Achse bereit
        panel->setLoop(probe());
        axis = panel->barRuler();
        axis->resize(1200, 220);
    }
    [[nodiscard]] const std::vector<LanePoint>& curve(int k, int c) const
    {
        return panel->loop().channels[static_cast<std::size_t>(k)].clips[static_cast<std::size_t>(c)].expression;
    }
    [[nodiscard]] const LoopClip& clip(int k, int c) const
    {
        return axis->loop().channels[static_cast<std::size_t>(k)].clips[static_cast<std::size_t>(c)];
    }
};

}  // namespace

TEST_SUITE("LoopClipExpression")
{
    TEST_CASE("Loop clip expression 28g: without the overlay a drag on the line moves the clip (finding S280)")
    {
        Setup a;
        BarRuler& axis = *a.axis;
        axis.select(0, 1);  // B allein markiert — wie vor S280 die Bedingung fuer die Linie
        const QRect r = axis.clipRectangle(0, 1);
        CHECK(axis.overlay().isEmpty());
        CHECK_FALSE(axis.curveGrabbable(0, 1));
        // der Griff 4 px unter der Oberkante, wo bis S280 die Linie „Expression 1“ lag: nach links
        // unten gezogen — in den Kanal Perc, an Takt 12 (dort ist Platz)
        const QPoint top(r.center().x(), BarRuler::yOfExpression(r, 1.0));
        const QRect perc = axis.clipRectangle(1, 0);
        const QPoint target(top.x() + axis.xOfBar(4) - axis.xOfBar(0), perc.bottom() + 30);
        drag(axis, top, target);
        CHECK(a.bus->undoDescription() == "Move clip");
        REQUIRE(a.panel->loop().channels[1].clips.size() == 2);
        for (const Channel& channel : a.panel->loop().channels)
            for (const LoopClip& clip : channel.clips) CHECK(clip.expression.empty());
        // auch ein Klick setzt keinen Punkt, und der Doppelklick oeffnet den Editor wie immer
        int editors = 0;
        QObject::connect(&axis, &BarRuler::editorRequested, &axis, [&editors](const QString&) { ++editors; });
        const QPoint center = axis.clipRectangle(0, 0).center();
        click(axis, center);
        mouse(axis, QEvent::MouseButtonDblClick, center, Qt::LeftButton, Qt::LeftButton);
        mouse(axis, QEvent::MouseButtonRelease, center, Qt::LeftButton, Qt::NoButton);
        CHECK(editors == 1);
        CHECK(a.curve(0, 0).empty());
    }

    TEST_CASE("Loop clip expression 28g: the overlay on and off — key E; button; menu; Esc")
    {
        Setup a;
        BarRuler& axis = *a.axis;
        QStringList reported;
        QObject::connect(&axis, &BarRuler::overlayChanged, &axis,
                         [&reported](const QString& id) { reported << id; });
        REQUIRE(clipCurves().size() == 1);
        CHECK(clipCurves().front().id == expressionId());
        // die Taste E schaltet ein und wieder aus
        key(axis, Qt::Key_E);
        CHECK(axis.overlay() == expressionId());
        CHECK(a.clipRow->text().startsWith(QStringLiteral("Expression overlay")));
        key(axis, Qt::Key_E);
        CHECK(axis.overlay().isEmpty());
        // Ctrl+E ist nicht die Taste (Ü2 a: ohne Modifier)
        key(axis, Qt::Key_E, Qt::ControlModifier);
        CHECK(axis.overlay().isEmpty());
        // der Knopf im Kopf: links neben dem Lineal, ganz in der Namensspalte
        const QRect button = axis.overlayButton(0);
        REQUIRE(button.isValid());
        CHECK(button.right() < axis.headerWidth());
        CHECK(button.bottom() < 24);
        click(axis, button.center());
        CHECK(axis.overlay() == expressionId());
        // Esc schaltet aus
        key(axis, Qt::Key_Escape);
        CHECK(axis.overlay().isEmpty());
        // das Menue eines Clips bietet sie an
        const QStringList entries = menuAt(axis, axis.clipRectangle(0, 0).center(), QStringLiteral("Edit expression (E)"));
        CHECK(entries.contains(QStringLiteral("Edit expression (E)")));
        CHECK(entries.contains(QStringLiteral("Clear expression (off)")));
        CHECK(axis.overlay() == expressionId());
        click(axis, button.center());
        CHECK(axis.overlay().isEmpty());
        CHECK(reported == QStringList{expressionId(), QString(), expressionId(), QString(), expressionId(), QString()});
    }

    TEST_CASE("Loop clip expression 28g: in the overlay set; drag; delete; Clear expression; Undo")
    {
        Setup a;
        BarRuler& axis = *a.axis;
        int editors = 0;
        QObject::connect(&axis, &BarRuler::editorRequested, &axis, [&editors](const QString&) { ++editors; });

        // --- Geometrie: Wert und Stelle hin und zurueck
        const QRect r = axis.clipRectangle(0, 0);
        REQUIRE(r.height() >= 20);
        CHECK(BarRuler::expressionAt(r, BarRuler::yOfExpression(r, 0.5)) == doctest::Approx(0.5));
        CHECK(BarRuler::yOfExpression(r, 1.0) < BarRuler::yOfExpression(r, 0.0));
        CHECK(BarRuler::expressionAt(r, r.top()) == 1.0);
        CHECK(axis.clipPositionAt(a.clip(0, 0), axis.xOfClipPosition(a.clip(0, 0), 2.5), false) == 2.5);
        CHECK(axis.clipPositionAt(a.clip(0, 0), axis.xOfClipPosition(a.clip(0, 0), 3.0), false) == 3.0);

        // --- in der Ueberlagerung ist jeder Clip greifbar, auch ohne Markierung
        const QPoint onLine(axis.xOfClipPosition(a.clip(0, 0), 2.0), BarRuler::yOfExpression(r, 1.0));
        CHECK_FALSE(axis.onExpression(0, 0, onLine));
        key(axis, Qt::Key_E);
        REQUIRE(axis.overlay() == expressionId());
        CHECK(axis.curveGrabbable(0, 0));
        CHECK(axis.curveGrabbable(0, 1));
        CHECK(axis.curveGrabbable(1, 0));
        CHECK(axis.onExpression(0, 0, onLine));
        CHECK(axis.onExpression(0, 0, onLine + QPoint(0, 10)));  // irgendwo im Clip
        // ueber dem Clip: Zeiger und Hinweis
        mouse(axis, QEvent::MouseMove, onLine, Qt::NoButton, Qt::NoButton);
        CHECK(axis.cursor().shape() == Qt::CrossCursor);
        CHECK(a.clipRow->text().startsWith(QStringLiteral("Expression: click to set a point")));

        // --- ein Klick setzt einen Punkt — ein Undo-Schritt, im Loop angekommen
        click(axis, onLine);
        CHECK(a.bus->undoDescription() == "Add expression point");
        CHECK(a.curve(0, 0) == std::vector<LanePoint>{{2.0, 1.0}});
        CHECK(a.clip(0, 0).startBar == 0);  // der Clip ist nicht verschoben

        // --- ziehen: auf Takt 3, halbe Staerke
        const QPoint target(axis.xOfClipPosition(a.clip(0, 0), 3.0), BarRuler::yOfExpression(r, 0.5));
        drag(axis, onLine, target);
        CHECK(a.bus->undoDescription() == "Move expression point");
        CHECK(a.curve(0, 0) == std::vector<LanePoint>{{3.0, 0.5}});
        CHECK(a.clip(0, 0).startBar == 0);
        // ueber dem Punkt: der Hinweis nennt den Pegel (SK9 a)
        mouse(axis, QEvent::MouseMove, target, Qt::NoButton, Qt::NoButton);
        CHECK(axis.cursor().shape() == Qt::SizeAllCursor);
        CHECK(a.clipRow->text().startsWith(QStringLiteral("Expression -12.0 dB")));
        // mit Alt frei
        const QPoint free(target.x() + 3, target.y());
        drag(axis, target, free, Qt::AltModifier);
        CHECK(a.curve(0, 0).front().position == axis.clipPositionAt(a.clip(0, 0), free.x(), true));
        const double positionFree = a.curve(0, 0).front().position;

        // --- ein zweiter Punkt; er bleibt beim Ziehen hinter dem ersten
        const QPoint second(axis.xOfClipPosition(a.clip(0, 0), 6.0), BarRuler::yOfExpression(r, 0.5));
        click(axis, second);
        REQUIRE(a.curve(0, 0).size() == 2);
        // (der Zug geht ueber Takt 3,5 — dort war noch Platz, dort bleibt er; Takt 1 laege davor)
        drag(axis, second, QPoint(axis.xOfClipPosition(a.clip(0, 0), 1.0), second.y()));
        REQUIRE(a.curve(0, 0).size() == 2);
        CHECK(a.curve(0, 0).back().position == 3.5);
        CHECK(a.curve(0, 0).back().position > a.curve(0, 0).front().position);
        REQUIRE(a.bus->undo());  // wieder auf Takt 6
        REQUIRE(a.curve(0, 0).back().position == 6.0);

        // --- ein Doppelklick auf den Punkt loescht ihn — und oeffnet keinen Editor
        mouse(axis, QEvent::MouseButtonPress, second, Qt::LeftButton, Qt::LeftButton);
        mouse(axis, QEvent::MouseButtonRelease, second, Qt::LeftButton, Qt::NoButton);
        mouse(axis, QEvent::MouseButtonDblClick, second, Qt::LeftButton, Qt::LeftButton);
        mouse(axis, QEvent::MouseButtonRelease, second, Qt::LeftButton, Qt::NoButton);
        CHECK(a.bus->undoDescription() == "Delete expression point");
        CHECK(a.curve(0, 0) == std::vector<LanePoint>{{positionFree, 0.5}});
        CHECK(editors == 0);
        REQUIRE(a.bus->undo());  // Undo bringt ihn zurueck
        CHECK(a.curve(0, 0).size() == 2);

        // --- das Menue in der Ueberlagerung: am Punkt Delete point, sonst grau; Clear expression
        CHECK(menuAt(axis, second, QStringLiteral("Delete point")) ==
              QStringList{QStringLiteral("Delete point"), QStringLiteral("Clear expression"), QStringLiteral("Back to the clips (E)")});
        CHECK(a.bus->undoDescription() == "Delete expression point");
        REQUIRE(a.bus->undo());
        const QPoint center = axis.clipRectangle(0, 0).center() + QPoint(0, -2);
        REQUIRE(axis.expressionPointAt(0, 0, center) < 0);
        CHECK(menuAt(axis, center, QStringLiteral("Clear expression")).front() == QStringLiteral("Delete point (off)"));
        CHECK(a.bus->undoDescription() == "Clear expression");
        CHECK(a.curve(0, 0).empty());
        CHECK(menuAt(axis, center).contains(QStringLiteral("Clear expression (off)")));
        REQUIRE(a.bus->undo());  // die Kurve wieder da
        REQUIRE(a.curve(0, 0).size() == 2);

        // --- Clips werden nicht verschoben oder markiert: ein Zug setzt einen Punkt in Perc
        axis.select(0, 0);
        const QRect perc = axis.clipRectangle(1, 0);
        const QPoint percCenter = perc.center();
        drag(axis, percCenter, percCenter + QPoint(axis.xOfBar(1) - axis.xOfBar(0), 0));
        CHECK(a.bus->undoDescription() == "Add expression point");
        CHECK(a.clip(1, 0).startBar == 4);
        CHECK(a.curve(1, 0).size() == 1);
        // auf freier Flaeche kein Rahmen und keine Abwahl; Entf und Ctrl+D tun nichts
        click(axis, QPoint(axis.xOfBar(20), perc.center().y()));
        CHECK(axis.selectedChannel() == 1);
        const std::size_t clipsBefore = a.panel->loop().channels[1].clips.size();
        key(axis, Qt::Key_D, Qt::ControlModifier);
        key(axis, Qt::Key_Delete);
        CHECK(a.panel->loop().channels[1].clips.size() == clipsBefore);
        CHECK(a.bus->undoDescription() == "Add expression point");

        // --- Esc waehrend eines Zugs bricht nur den Zug ab, der zweite Esc verlaesst die Ueberlagerung
        mouse(axis, QEvent::MouseButtonPress, percCenter, Qt::LeftButton, Qt::LeftButton);
        key(axis, Qt::Key_Escape);
        mouse(axis, QEvent::MouseButtonRelease, percCenter, Qt::LeftButton, Qt::NoButton);
        CHECK(axis.overlay() == expressionId());
        key(axis, Qt::Key_Escape);
        CHECK(axis.overlay().isEmpty());
        CHECK_FALSE(axis.curveGrabbable(0, 0));

        if (const QString image = qEnvironmentVariable("LUMIVIZ_LOOP_EXPRESSION_BILD"); !image.isEmpty())
        {
            // ohne Ueberlagerung: A x 2 mit Kurve, B ohne, Perc still auf ganzer Laenge („silent“)
            Loop withCurves = a.panel->loop();
            withCurves.channels[1].clips[0].expression = {{0.0, 0.0}};
            a.panel->setLoop(withCurves);
            axis.resize(1200, 160);
            CHECK(axis.grab().save(image));
            key(axis, Qt::Key_E);
            const QFileInfo info(image);
            CHECK(axis.grab().save(info.path() + QStringLiteral("/") + info.completeBaseName() + QStringLiteral("_overlay.") +
                                    info.suffix()));
        }
    }

    TEST_CASE("Loop clip expression 28g: silent over the whole length — \"silent\" beside the name")
    {
        LoopClip clip{QStringLiteral("A"), 0, 2};
        CHECK_FALSE(silentOverWholeLength(clip, 8.0));  // ohne Kurve: 1
        clip.expression = {{0.0, 0.0}};                 // der Fall aus dem Kuehreihen (S280)
        CHECK(silentOverWholeLength(clip, 8.0));
        clip.expression = {{-2.0, 0.0}, {9.0, 0.0}};    // Punkte nur ausserhalb, beide 0
        CHECK(silentOverWholeLength(clip, 8.0));
        clip.expression = {{1.0, 0.0}};                 // davor gilt die Vorgabe 1
        CHECK_FALSE(silentOverWholeLength(clip, 8.0));
        clip.expression = {{0.0, 1.0}, {2.0, 0.0}};     // erst laut, dann still
        CHECK_FALSE(silentOverWholeLength(clip, 8.0));
        clip.expression = {{0.0, 0.0}, {4.0, 0.0}, {4.0, 0.3}};  // ein Sprung nach oben
        CHECK_FALSE(silentOverWholeLength(clip, 8.0));
        clip.expression = {{0.0, 0.0}, {9.0, 0.5}};     // steigt im Clip
        CHECK_FALSE(silentOverWholeLength(clip, 8.0));
    }
}
