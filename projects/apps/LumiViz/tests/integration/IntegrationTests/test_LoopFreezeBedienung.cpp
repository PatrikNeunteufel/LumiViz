/**
 ****************************************************************************************
 * @file   test_LoopFreezeBedienung.cpp
 * @brief  Loop: Freeze bedienen — Marke, Menue, Undo, Speichern, Hinweiszeile
 *         (docs/audio/Spielweisen_Konzept.md §4.4, Stufe 30g-2; Entscheide F2 a, F5 a, FZ4 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne Fenster: das Loop-Panel mit einem CommandBus, ohne Audio-Engine
 * (eingefroren wird in 44100 Hz; die Toene des Klaviers werden gerechnet). Die Dateien
 * liegen in einem Wegwerf-Ordner (`setzeFrozenOrdnerFuerTests`), die Einstellungen unter
 * `LumiVizTest` / `LoopFreezeBedienung`; Menues faengt `setzeMenueBeobachterFuerTests`.
 * `LUMIVIZ_FREEZE_BILD=<datei.png>` legt ein Bild der Achse mit den Marken ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopOhneEngine.hpp"  // mitgelieferteLoops
#include "UI/widgets/OperationHelp.hpp"
#include "loop/Freeze.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/BarRuler.hpp"
#include "loop/ToneJob.hpp"
#include "loop/ToneCache.hpp"
#include "loop/Waveform.hpp"  // clipFassung
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QApplication>
#include <QContextMenuEvent>
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QImage>
#include <QLabel>
#include <QMenu>
#include <QSettings>
#include <QTemporaryDir>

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
        QCoreApplication::setApplicationName(QStringLiteral("LoopFreezeBedienung"));
        QSettings().clear();
    }
    ~EigeneEinstellungen()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Faengt das naechste Menue: seine Eintraege, und waehlt `waehle`, wenn es ihn gibt.
struct MenueFang
{
    QStringList texte;
    QString waehle;
    MenueFang()
    {
        lumi::ui::setzeMenueBeobachterFuerTests([this](QMenu& menue) -> QAction* {
            texte.clear();
            QAction* gewaehlt = nullptr;
            for (QAction* a : menue.actions())
            {
                if (a->isSeparator()) continue;
                texte << a->text();
                if (a->text() == waehle) gewaehlt = a;
            }
            return gewaehlt;
        });
    }
    ~MenueFang() { lumi::ui::setzeMenueBeobachterFuerTests({}); }
};

void rechts(QWidget& ziel, QPoint ort)
{
    QContextMenuEvent ereignis(QContextMenuEvent::Mouse, ort, ziel.mapToGlobal(ort));
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

/// Keys (Klavier) in zwei gleichen Clips zu vier Takten (breit genug fuer den Text der Marke),
/// Drums (ohne Klang) in einem.
Loop probeLoop()
{
    Pattern keys;
    keys.name = QStringLiteral("Keys");
    keys.art = PatternKind::Instrument;
    keys.instrument = QStringLiteral("piano");
    keys.bars = 4;
    keys.notes = {Note{0, 4, 60}, Note{8, 4, 64}};
    Pattern leer;
    leer.name = QStringLiteral("Beat");
    leer.bars = 2;
    Loop loop;
    loop.pattern = {keys, leer};
    loop.channels = {{QStringLiteral("Keys"), true, {{QStringLiteral("Keys"), 0, 1}, {QStringLiteral("Keys"), 4, 1}}},
                    {QStringLiteral("Drums"), true, {{QStringLiteral("Beat"), 0, 2}}}};
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_SUITE("Loop Freeze Bedienung")
{
    TEST_CASE("Loop Freeze 30g-2: Menue, Marke, Undo, Speichern, Hinweiszeile")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        setFrozenFolderForTests(ordner.filePath(QStringLiteral("frozen")));
        toneCache().clear();

        const QString pfad = ordner.filePath(QStringLiteral("probe.lvloop"));
        REQUIRE(saveLoop(probeLoop(), pfad));

        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = dienste.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);
        {
            LoopPanel panel(dienste);  // nicht gezeigt: kein Fenster
            panel.resize(1000, 320);
            REQUIRE(panel.load(pfad));
            BarRuler& achse = *panel.barRuler();
            achse.resize(1000, 240);
            MenueFang fang;
            CHECK(achse.freezeMarker(0, 0).state == FrozenState::Off);

            // --- B: im Menue des Clips „Freeze clip" — gewaehlt friert er ein, sofort im Hintergrund
            achse.select(0, 0);
            fang.waehle = QStringLiteral("Freeze clip");
            rechts(achse, achse.clipRectangle(0, 0).center());
            CHECK(fang.texte.contains(QStringLiteral("Freeze clip")));
            CHECK(fang.texte.indexOf(QStringLiteral("Freeze clip")) == fang.texte.indexOf(QStringLiteral("Export audio...")) + 1);
            CHECK_FALSE(panel.loop().channels[0].clips[0].frozen.isEmpty());
            CHECK(bus->undoDescription() == "Freeze clip");
            CHECK(panel.isFreezing());
            CHECK(panel.freezeHint().startsWith(QStringLiteral("Freezing clip 1 of 1")));
            panel.waitForFreeze();
            CHECK_FALSE(panel.isFreezing());
            CHECK(panel.freezeHint().isEmpty());
            CHECK(achse.freezeMarker(0, 0).state == FrozenState::Frozen);
            CHECK(BarRuler::freezeText(achse.freezeMarker(0, 0)) == QString(QChar(0x2744)) + QStringLiteral(" frozen"));
            CHECK(frozenStatus().files == 1);
            CHECK(panel.unsaved());  // die Marke ist eine Aenderung am Loop

            // --- der zweite, gleiche Clip: seine Datei liegt schon vor, nichts zu rechnen
            achse.select(0, 1);
            REQUIRE(panel.freeze(true));
            CHECK_FALSE(panel.isFreezing());
            CHECK(achse.freezeMarker(0, 4).state == FrozenState::Frozen);

            // --- an einem eingefrorenen Clip: „Unfreeze clip"; bei zwei markierten die Zahl
            fang.waehle.clear();
            rechts(achse, achse.clipRectangle(0, 1).center());
            CHECK(fang.texte.contains(QStringLiteral("Unfreeze clip")));
            achse.mark({ClipPlace{0, 0}, ClipPlace{1, 0}});
            rechts(achse, achse.clipRectangle(0, 0).center());
            CHECK(fang.texte.contains(QStringLiteral("Freeze 2 clips")));  // nicht alle sind eingefroren

            // --- `LUMIVIZ_FREEZE_BILD`: die Marken im Bild (eingefroren, gleich danach veraendert und rechnend)
            const QString bild = qEnvironmentVariable("LUMIVIZ_FREEZE_BILD");
            if (!bild.isEmpty()) CHECK(achse.grab().save(bild));

            // --- C: bearbeitet — veraendert, spielt live; Undo — sofort wieder eingefroren
            Loop geaendert = panel.loop();
            for (Pattern& m : geaendert.pattern)
                if (m.name == QStringLiteral("Keys")) m.notes[1].height = 67;
            panel.edit(geaendert, QStringLiteral("Edit notes"));
            CHECK(achse.freezeMarker(0, 0).state == FrozenState::Changed);
            CHECK(BarRuler::freezeText(achse.freezeMarker(0, 0)) == QString(QChar(0x2744)) + QStringLiteral(" frozen · changed"));
            CHECK_FALSE(panel.isFreezing());  // nicht mitten im Bearbeiten (F2 a)
            if (!bild.isEmpty())
            {
                QString zweites = bild;
                zweites.insert(zweites.lastIndexOf(QLatin1Char('.')), QStringLiteral("_changed"));
                CHECK(achse.grab().save(zweites));
            }
            REQUIRE(bus->undo());
            CHECK(achse.freezeMarker(0, 0).state == FrozenState::Frozen);
            REQUIRE(bus->redo());
            CHECK(achse.freezeMarker(0, 0).state == FrozenState::Changed);

            // --- Speichern: die Marken bekommen den jetzigen Abdruck, der neue Stand friert ein
            REQUIRE(panel.save(pfad));
            CHECK(panel.isFreezing());
            CHECK(achse.freezeMarker(0, 0).isComputing);
            CHECK(BarRuler::freezeText(achse.freezeMarker(0, 0)).startsWith(QStringLiteral("computing")));
            if (!bild.isEmpty())
            {
                QString drittes = bild;
                drittes.insert(drittes.lastIndexOf(QLatin1Char('.')), QStringLiteral("_computing"));
                CHECK(achse.grab().save(drittes));
            }
            panel.waitForFreeze();
            CHECK(achse.freezeMarker(0, 0).state == FrozenState::Frozen);
            CHECK(achse.freezeMarker(0, 4).state == FrozenState::Frozen);
            CHECK_FALSE(panel.unsaved());
            CHECK(frozenStatus().files == 2);  // ueberschrieben wird nie (F1 a)
            Loop gelesen;
            REQUIRE(loadLoop(pfad, gelesen));
            CHECK(gelesen.channels[0].clips[0].frozen == panel.loop().channels[0].clips[0].frozen);

            // --- F5 a: geraeumt — beim naechsten Blick fehlt sie und wird neu gerechnet
            CHECK(clearFrozen() == 2);
            REQUIRE(panel.load(pfad));
            CHECK(panel.isFreezing());
            panel.waitForFreeze();
            CHECK(achse.freezeMarker(0, 0).state == FrozenState::Frozen);

            // --- Unfreeze clip: die Marke geht (mit Undo), die Datei bleibt
            achse.mark({ClipPlace{0, 0}, ClipPlace{0, 4}});
            REQUIRE(panel.freeze(false));
            CHECK(bus->undoDescription() == "Unfreeze clips");
            CHECK(achse.freezeMarker(0, 0).state == FrozenState::Off);
            CHECK(panel.loop().channels[0].clips[0].frozen.isEmpty());
            CHECK(frozenStatus().files == 1);
            CHECK_FALSE(panel.freeze(false));  // nichts mehr zu loesen
        }
        setFrozenFolderForTests({});
        toneCache().clear();
    }

    TEST_CASE("Loop Freeze 30g-2: die Kurzform auf schmalen Clips — Flocke im Quadrat, im Dreieck, Prozent")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        // vier Clips zu einem Takt: frozen, changed, computing, missing
        Pattern m;
        m.name = QStringLiteral("Keys");
        m.bars = 1;
        Loop loop;
        loop.pattern = {m};
        loop.channels = {{QStringLiteral("Keys"), true,
                         {{QStringLiteral("Keys"), 0, 1}, {QStringLiteral("Keys"), 2, 1},
                          {QStringLiteral("Keys"), 4, 1}, {QStringLiteral("Keys"), 6, 1}}}};
        loop.sanitize();
        BarRuler achse;  // nicht gezeigt
        achse.resize(1000, 200);
        achse.setLoop(loop, true);
        const QImage ohne = achse.grab().toImage();
        achse.setFreezeMarkers({{{0, 0}, FreezeMarker{FrozenState::Frozen, false, 0.0}},
                                 {{0, 2}, FreezeMarker{FrozenState::Changed, false, 0.0}},
                                 {{0, 4}, FreezeMarker{FrozenState::Missing, true, 0.4}},
                                 {{0, 6}, FreezeMarker{FrozenState::Missing, false, 0.0}}});
        const QImage mit = achse.grab().toImage();
        CHECK(mit != ohne);
        // die Flocke im Dreieck und die im Quadrat sehen verschieden aus
        const QRect a = achse.clipRectangle(0, 0);
        const QRect b = achse.clipRectangle(0, 1);
        CHECK(mit.copy(a.adjusted(a.width() / 2, 0, 0, 0)) != mit.copy(b.adjusted(b.width() / 2, 0, 0, 0)));
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_FREEZE_BILD"); !bild.isEmpty())
        {
            QString kurz = bild;
            kurz.insert(kurz.lastIndexOf(QLatin1Char('.')), QStringLiteral("_short"));
            CHECK(mit.save(kurz));
        }
    }

    TEST_CASE("Loop Freeze 30h: die Sanduhr — Text, Tooltip mit beiden Zahlen, Menue, Kurzform")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        MenueFang fang;
        Pattern m;
        m.name = QStringLiteral("Riff");
        m.bars = 4;
        Pattern schmal;
        schmal.name = QStringLiteral("Fill");
        schmal.bars = 1;
        Loop loop;
        loop.pattern = {m, schmal};
        loop.channels = {{QStringLiteral("Guitar"), true, {{QStringLiteral("Riff"), 0, 1}, {QStringLiteral("Fill"), 4, 1}}}};
        loop.sanitize();
        BarRuler achse;  // nicht gezeigt
        achse.resize(1000, 200);
        achse.setLoop(loop, true);

        FreezeMarker zeit;
        zeit.showTime = true;
        zeit.workMs = 3200.0;
        zeit.threads = 7;
        CHECK(BarRuler::timeText(zeit) == QString(QChar(0x23F3)) + QStringLiteral(" 3.2 s"));
        CHECK(BarRuler::freezeTooltip(zeit) ==
              QStringLiteral("Computing this clip takes 3.2 s of work (about 0.5 s waiting on 7 threads) — "
                             "Freeze clip to start it at once"));
        FreezeMarker wartend = zeit;
        wartend.waiting = true;
        CHECK(BarRuler::timeText(wartend) == QString(QChar(0x23F3)) + QStringLiteral(" 0.5 s"));
        FreezeMarker eingefroren = zeit;
        eingefroren.state = FrozenState::Frozen;
        CHECK(BarRuler::timeText(eingefroren).isEmpty());  // eingefroren: keine Sanduhr

        const QImage ohne = achse.grab().toImage();
        achse.setFreezeMarkers({{{0, 0}, zeit}, {{0, 4}, zeit}});
        const QImage mit = achse.grab().toImage();
        CHECK(mit != ohne);
        // im Menue die Zeit
        achse.select(0, 0);
        rechts(achse, achse.clipRectangle(0, 0).center());
        CHECK(fang.texte.contains(QStringLiteral("Freeze clip (3.2 s to compute)")));
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_FREEZE_BILD"); !bild.isEmpty())
        {
            QString sanduhr = bild;
            sanduhr.insert(sanduhr.lastIndexOf(QLatin1Char('.')), QStringLiteral("_hourglass"));
            CHECK(mit.save(sanduhr));
        }
    }

    TEST_CASE("Loop Freeze 30h: Rechenzeit aus dem Tonspeicher, Settings, Sanduhr im Panel")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        setFrozenFolderForTests(ordner.filePath(QStringLiteral("frozen")));
        toneCache().clear();
        const InstrumentLookup saiten = instrumentInfo();

        // --- Settings: Vorgabe 1 s und computing work, geklemmt, gemerkt
        CHECK(rememberedFreezeHintS() == doctest::Approx(1.0));
        CHECK(rememberedFreezeHintKind() == FreezeHintKind::Work);
        rememberFreezeHintS(100.0);
        CHECK(rememberedFreezeHintS() == doctest::Approx(60.0));
        rememberFreezeHintKind(FreezeHintKind::Waiting);
        CHECK(rememberedFreezeHintKind() == FreezeHintKind::Waiting);
        rememberFreezeHintKind(FreezeHintKind::Work);
        rememberFreezeHintS(kFreezeHintDefaultS);
        CHECK_FALSE(QSettings().contains(QStringLiteral("loop/freezeHintS")));  // die Vorgabe wird nicht eingetragen

        // --- vor dem ersten Rechnen keine Zahl; danach die Summe, bei gleichen Clips dieselbe
        const Loop loop = probeLoop();
        CHECK_FALSE(clipComputeTimeMs(loop, ClipPlace{0, 0}, 44100, saiten).has_value());
        {
            const std::optional<Loop> fassung = clipVersion(loop, ClipPlace{0, 0}, saiten);
            REQUIRE(fassung.has_value());
            ToneJob rechne(fassung->soundNames(saiten), 44100,
                              [](const QString&, int, double) { return std::vector<float>{}; });
            rechne.computeHere();
        }
        const std::optional<double> gemessen = clipComputeTimeMs(loop, ClipPlace{0, 0}, 44100, saiten);
        REQUIRE(gemessen.has_value());
        CHECK(*gemessen > 0.0);
        MESSAGE("Rechenzeit der Keys, gemessen: " << *gemessen << " ms");
        // die Klaviertoene rechnen in Millisekunden: fuer den Fall mit Sanduhr bekommt jeder Ton
        // im Speicher 600 ms — die Summe ist dann genau bekannt
        int toene = 0;
        {
            const std::optional<Loop> fassung = clipVersion(loop, ClipPlace{0, 0}, saiten);
            REQUIRE(fassung.has_value());
            for (const QString& name : fassung->soundNames(saiten))
            {
                ToneSpec ton;
                REQUIRE(parseTone(name, ton));
                Instrument instrument;
                REQUIRE(holeInstrument(ton.instrument, instrument));
                const QString schluessel = toneKey(name, 44100, instrumentFingerprint(instrument));
                const std::shared_ptr<const Sound> klang = toneCache().hole(schluessel);
                REQUIRE(klang != nullptr);
                toneCache().store(schluessel, klang, 600.0);
                ++toene;
            }
        }
        REQUIRE(toene == 2);
        const double arbeit = 600.0 * toene;
        CHECK(clipComputeTimeMs(loop, ClipPlace{0, 0}, 44100, saiten) == doctest::Approx(arbeit));
        CHECK(clipComputeTimeMs(loop, ClipPlace{0, 4}, 44100, saiten) == doctest::Approx(arbeit));  // dieselben Toene
        CHECK(clipComputeTimeMs(loop, ClipPlace{1, 0}, 44100, saiten) == doctest::Approx(0.0));  // ohne Klang

        // --- im Panel: ueber der Schwelle die Sanduhr, darunter nicht; eingefroren keine
        const QString pfad = ordner.filePath(QStringLiteral("probe.lvloop"));
        REQUIRE(saveLoop(loop, pfad));
        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        {
            LoopPanel panel(dienste);
            REQUIRE(panel.load(pfad));  // Schwelle 1 s, computing work: 1,2 s
            BarRuler& achse = *panel.barRuler();
            const FreezeMarker marke = achse.freezeMarker(0, 0);
            CHECK(marke.showTime);
            CHECK(marke.workMs == doctest::Approx(arbeit));
            CHECK(marke.threads == ToneJob::computeThreads());
            CHECK(BarRuler::timeText(marke) == QString(QChar(0x23F3)) + QStringLiteral(" 1.2 s"));
            CHECK_FALSE(achse.freezeMarker(1, 0).showTime);  // 0 s

            // waiting time: 1,2 s geteilt durch die Threads — unter 1 s, sobald es mehr als einer ist
            rememberFreezeHintKind(FreezeHintKind::Waiting);
            REQUIRE(panel.load(pfad));
            CHECK(achse.freezeMarker(0, 0).showTime == (arbeit / 1000.0 / ToneJob::computeThreads() >= 1.0));
            rememberFreezeHintKind(FreezeHintKind::Work);

            rememberFreezeHintS(60.0);
            REQUIRE(panel.load(pfad));
            CHECK_FALSE(achse.freezeMarker(0, 0).showTime);  // unter 60 s
            rememberFreezeHintS(kFreezeHintDefaultS);
            REQUIRE(panel.load(pfad));
            REQUIRE(achse.freezeMarker(0, 0).showTime);

            achse.select(0, 0);
            REQUIRE(panel.freeze(true));
            panel.waitForFreeze();
            CHECK_FALSE(achse.freezeMarker(0, 0).showTime);  // eingefroren: keine Sanduhr
        }
        setFrozenFolderForTests({});
        toneCache().clear();
    }
}

// FZ8 a (S259): jeder Clip jedes mitgelieferten Loops nennt allein (`clipFassung` mit Auskunft) nur Klaenge, die der Spieler
// im ganzen Loop rechnet — sonst faende die Sanduhr nie eine Zeit, und eingefroren klaenge er anders als live. Nur Namen,
// nichts wird gerechnet.
TEST_CASE("Loop Freeze FZ8 a: jeder Clip allein nennt die Klaenge des Spielers")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    const QStringList loops = looptest::mitgelieferteLoops();
    REQUIRE(loops.size() > 50);
    const InstrumentLookup saiten = instrumentInfo();
    int clips = 0;
    for (const QString& pfad : loops)
    {
        Loop loop;
        REQUIRE_MESSAGE(loadLoop(pfad, loop), pfad.toStdString());
        loop.sanitize();
        const QStringList imLoop = loop.soundNames(saiten);
        const QSet<QString> bekannt(imLoop.begin(), imLoop.end());
        for (std::size_t k = 0; k < loop.channels.size(); ++k)
            for (const LoopClip& clip : loop.channels[k].clips)
            {
                const std::optional<Loop> fassung = clipVersion(loop, ClipPlace{static_cast<int>(k), clip.startBar}, saiten);
                REQUIRE(fassung.has_value());
                QStringList fremd;
                for (const QString& name : fassung->soundNames(saiten))
                    if (!bekannt.contains(name)) fremd << name;
                CHECK_MESSAGE(fremd.isEmpty(), QFileInfo(pfad).fileName().toStdString()
                                                   << " Kanal " << k << " Takt " << clip.startBar << ": "
                                                   << fremd.size() << " fremd, etwa " << fremd.value(0).toStdString());
                ++clips;
            }
    }
    MESSAGE(loops.size() << " Loops, " << clips << " Clips");
}

// S259 (Meldung Patrik: keine Sanduhr am Faure, an Gitarre, Laute, Oud): rechnet die Klaenge eines Loops wie der Spieler
// (gerichtet, ganzer Loop) in einen Speicher ohne Grenze und sieht dann je Clip nach, was die Sanduhr fragt
// (`clipRechenzeitMs` mit dem Loop des Panels, ungerichtet) — welche Namen ihr fehlen, und wie viel Speicher der Loop
// belegt. `LUMIVIZ_FZ_SANDUHR_MESSUNG=1`, `LUMIVIZ_FZ_LOOPS=<pfad,...>` (unter asset/loop/modelled_instruments).
TEST_CASE("Loop Freeze S259: Sanduhr fragt andere Klaenge als der Spieler (Messfall)")
{
    if (qgetenv("LUMIVIZ_FZ_SANDUHR_MESSUNG").isEmpty())
    {
        MESSAGE("LUMIVIZ_FZ_SANDUHR_MESSUNG=1 misst je Clip, ob die Sanduhr die Klaenge des Spielers findet");
        return;
    }
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    QStringList loops = QString::fromLocal8Bit(qgetenv("LUMIVIZ_FZ_LOOPS")).split(QLatin1Char(','), Qt::SkipEmptyParts);
    if (loops.isEmpty())
        loops = {QStringLiteral("classical_guitar.lvloop"), QStringLiteral("lute.lvloop"), QStringLiteral("oud.lvloop"),
                 QStringLiteral("concert_harp.lvloop")};
    const QDir basis(QStringLiteral("asset/loop/modelled_instruments"));
    const InstrumentLookup saiten = instrumentInfo();
    constexpr int kRate = 48000;
    const auto fehlt = [](const QString& name) {
        ToneJob nachsehen({name}, kRate, {});
        return !nachsehen.cachedComputeTimeMs().has_value();
    };
    for (const QString& relativ : loops)
    {
        Loop roh;
        REQUIRE_MESSAGE(loadLoop(basis.filePath(relativ), roh), relativ.toStdString());
        Loop gerichtet = roh;
        gerichtet.sanitize();
        toneCache().clear();
        toneCache().setLimit(std::size_t{48} << 30);
        const QStringList namen = gerichtet.soundNames(saiten);
        {
            ToneJob auftrag(namen, kRate, [](const QString&, int, double) { return std::vector<float>{}; });
            auftrag.start(ToneJob::computeThreads());
            auftrag.wait();
        }
        const ToneCacheStatus stand = toneCache().status();
        MESSAGE(relativ.toStdString() << ": " << namen.size() << " Klaenge, im Speicher " << stand.tones << ", "
                                      << static_cast<double>(stand.bytes) / (1 << 20) << " MB");
        for (std::size_t k = 0; k < roh.channels.size(); ++k)
            for (const LoopClip& clip : roh.channels[k].clips)
            {
                const ClipPlace ort{static_cast<int>(k), clip.startBar};
                for (const bool richten : {false, true})
                {
                    const Loop& quelle = richten ? gerichtet : roh;
                    const std::optional<Loop> fassung = clipVersion(quelle, ort, saiten);
                    REQUIRE(fassung.has_value());
                    const QStringList clipNamen = fassung->soundNames(saiten);
                    QStringList ohne;
                    for (const QString& n : clipNamen)
                        if (fehlt(n)) ohne << n;
                    const std::optional<double> ms = clipComputeTimeMs(quelle, ort, kRate, saiten);
                    MESSAGE("  Kanal " << k << " Clip " << clip.pattern.toStdString()
                                       << std::string(richten ? " gerichtet" : " wie im Panel")
                                       << ": " << clipNamen.size() << " Namen, " << ohne.size() << " nicht beim Spieler; Sanduhr "
                                       << (ms ? std::to_string(*ms / 1000.0) + " s" : std::string("keine")));
                    for (qsizetype i = 0; i < std::min<qsizetype>(3, ohne.size()); ++i)
                    {
                        // der naechste Name des Spielers mit demselben Anfang (bis zum zweiten Doppelpunkt)
                        const QString kopf = ohne[i].section(QLatin1Char(':'), 0, 2);
                        QString nachbar;
                        for (const QString& n : namen)
                            if (n.startsWith(kopf)) { nachbar = n; break; }
                        MESSAGE("    fehlt  " << ohne[i].toStdString() << "\n    Spieler " << nachbar.toStdString());
                    }
                }
            }
    }
    toneCache().clear();
    toneCache().setLimit(kToneCacheDefaultBytes);
}
