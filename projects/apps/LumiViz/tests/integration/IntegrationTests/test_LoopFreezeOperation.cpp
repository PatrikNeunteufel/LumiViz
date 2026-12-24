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

#include "LoopWithoutEngine.hpp"  // mitgelieferteLoops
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

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopFreezeBedienung"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Faengt das naechste Menue: seine Eintraege, und waehlt `waehle`, wenn es ihn gibt.
struct MenuCatcher
{
    QStringList texts;
    QString select;
    MenuCatcher()
    {
        lumi::ui::setMenuObserverForTests([this](QMenu& menu) -> QAction* {
            texts.clear();
            QAction* selected = nullptr;
            for (QAction* a : menu.actions())
            {
                if (a->isSeparator()) continue;
                texts << a->text();
                if (a->text() == select) selected = a;
            }
            return selected;
        });
    }
    ~MenuCatcher() { lumi::ui::setMenuObserverForTests({}); }
};

void right(QWidget& target, QPoint place)
{
    QContextMenuEvent event(QContextMenuEvent::Mouse, place, target.mapToGlobal(place));
    QCoreApplication::sendEvent(&target, &event);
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
    Pattern empty;
    empty.name = QStringLiteral("Beat");
    empty.bars = 2;
    Loop loop;
    loop.pattern = {keys, empty};
    loop.channels = {{QStringLiteral("Keys"), true, {{QStringLiteral("Keys"), 0, 1}, {QStringLiteral("Keys"), 4, 1}}},
                    {QStringLiteral("Drums"), true, {{QStringLiteral("Beat"), 0, 2}}}};
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_SUITE("Loop Freeze operation")
{
    TEST_CASE("Loop Freeze 30g-2: menu; marker; Undo; saving; hint row")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        setFrozenFolderForTests(folder.filePath(QStringLiteral("frozen")));
        toneCache().clear();

        const QString filePath = folder.filePath(QStringLiteral("probe.lvloop"));
        REQUIRE(saveLoop(probeLoop(), filePath));

        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);
        {
            LoopPanel panel(services);  // nicht gezeigt: kein Fenster
            panel.resize(1000, 320);
            REQUIRE(panel.load(filePath));
            BarRuler& axis = *panel.barRuler();
            axis.resize(1000, 240);
            MenuCatcher capture;
            CHECK(axis.freezeMarker(0, 0).state == FrozenState::Off);

            // --- B: im Menue des Clips „Freeze clip" — gewaehlt friert er ein, sofort im Hintergrund
            axis.select(0, 0);
            capture.select = QStringLiteral("Freeze clip");
            right(axis, axis.clipRectangle(0, 0).center());
            CHECK(capture.texts.contains(QStringLiteral("Freeze clip")));
            CHECK(capture.texts.indexOf(QStringLiteral("Freeze clip")) == capture.texts.indexOf(QStringLiteral("Export audio...")) + 1);
            CHECK_FALSE(panel.loop().channels[0].clips[0].frozen.isEmpty());
            CHECK(bus->undoDescription() == "Freeze clip");
            CHECK(panel.isFreezing());
            CHECK(panel.freezeHint().startsWith(QStringLiteral("Freezing clip 1 of 1")));
            panel.waitForFreeze();
            CHECK_FALSE(panel.isFreezing());
            CHECK(panel.freezeHint().isEmpty());
            CHECK(axis.freezeMarker(0, 0).state == FrozenState::Frozen);
            CHECK(BarRuler::freezeText(axis.freezeMarker(0, 0)) == QString(QChar(0x2744)) + QStringLiteral(" frozen"));
            CHECK(frozenStatus().files == 1);
            CHECK(panel.unsaved());  // die Marke ist eine Aenderung am Loop

            // --- der zweite, gleiche Clip: seine Datei liegt schon vor, nichts zu rechnen
            axis.select(0, 1);
            REQUIRE(panel.freeze(true));
            CHECK_FALSE(panel.isFreezing());
            CHECK(axis.freezeMarker(0, 4).state == FrozenState::Frozen);

            // --- an einem eingefrorenen Clip: „Unfreeze clip"; bei zwei markierten die Zahl
            capture.select.clear();
            right(axis, axis.clipRectangle(0, 1).center());
            CHECK(capture.texts.contains(QStringLiteral("Unfreeze clip")));
            axis.mark({ClipPlace{0, 0}, ClipPlace{1, 0}});
            right(axis, axis.clipRectangle(0, 0).center());
            CHECK(capture.texts.contains(QStringLiteral("Freeze 2 clips")));  // nicht alle sind eingefroren

            // --- `LUMIVIZ_FREEZE_BILD`: die Marken im Bild (eingefroren, gleich danach veraendert und rechnend)
            const QString image = qEnvironmentVariable("LUMIVIZ_FREEZE_BILD");
            if (!image.isEmpty()) CHECK(axis.grab().save(image));

            // --- C: bearbeitet — veraendert, spielt live; Undo — sofort wieder eingefroren
            Loop changed = panel.loop();
            for (Pattern& m : changed.pattern)
                if (m.name == QStringLiteral("Keys")) m.notes[1].height = 67;
            panel.edit(changed, QStringLiteral("Edit notes"));
            CHECK(axis.freezeMarker(0, 0).state == FrozenState::Changed);
            CHECK(BarRuler::freezeText(axis.freezeMarker(0, 0)) == QString(QChar(0x2744)) + QStringLiteral(" frozen · changed"));
            CHECK_FALSE(panel.isFreezing());  // nicht mitten im Bearbeiten (F2 a)
            if (!image.isEmpty())
            {
                QString second = image;
                second.insert(second.lastIndexOf(QLatin1Char('.')), QStringLiteral("_changed"));
                CHECK(axis.grab().save(second));
            }
            REQUIRE(bus->undo());
            CHECK(axis.freezeMarker(0, 0).state == FrozenState::Frozen);
            REQUIRE(bus->redo());
            CHECK(axis.freezeMarker(0, 0).state == FrozenState::Changed);

            // --- Speichern: die Marken bekommen den jetzigen Abdruck, der neue Stand friert ein
            REQUIRE(panel.save(filePath));
            CHECK(panel.isFreezing());
            CHECK(axis.freezeMarker(0, 0).isComputing);
            CHECK(BarRuler::freezeText(axis.freezeMarker(0, 0)).startsWith(QStringLiteral("computing")));
            if (!image.isEmpty())
            {
                QString third = image;
                third.insert(third.lastIndexOf(QLatin1Char('.')), QStringLiteral("_computing"));
                CHECK(axis.grab().save(third));
            }
            panel.waitForFreeze();
            CHECK(axis.freezeMarker(0, 0).state == FrozenState::Frozen);
            CHECK(axis.freezeMarker(0, 4).state == FrozenState::Frozen);
            CHECK_FALSE(panel.unsaved());
            CHECK(frozenStatus().files == 2);  // ueberschrieben wird nie (F1 a)
            Loop loaded;
            REQUIRE(loadLoop(filePath, loaded));
            CHECK(loaded.channels[0].clips[0].frozen == panel.loop().channels[0].clips[0].frozen);

            // --- F5 a: geraeumt — beim naechsten Blick fehlt sie und wird neu gerechnet
            CHECK(clearFrozen() == 2);
            REQUIRE(panel.load(filePath));
            CHECK(panel.isFreezing());
            panel.waitForFreeze();
            CHECK(axis.freezeMarker(0, 0).state == FrozenState::Frozen);

            // --- Unfreeze clip: die Marke geht (mit Undo), die Datei bleibt
            axis.mark({ClipPlace{0, 0}, ClipPlace{0, 4}});
            REQUIRE(panel.freeze(false));
            CHECK(bus->undoDescription() == "Unfreeze clips");
            CHECK(axis.freezeMarker(0, 0).state == FrozenState::Off);
            CHECK(panel.loop().channels[0].clips[0].frozen.isEmpty());
            CHECK(frozenStatus().files == 1);
            CHECK_FALSE(panel.freeze(false));  // nichts mehr zu loesen
        }
        setFrozenFolderForTests({});
        toneCache().clear();
    }

    TEST_CASE("Loop Freeze 30g-2: the short form on narrow clips — flake in the square; in the triangle; percent")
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
        BarRuler axis;  // nicht gezeigt
        axis.resize(1000, 200);
        axis.setLoop(loop, true);
        const QImage without = axis.grab().toImage();
        axis.setFreezeMarkers({{{0, 0}, FreezeMarker{FrozenState::Frozen, false, 0.0}},
                                 {{0, 2}, FreezeMarker{FrozenState::Changed, false, 0.0}},
                                 {{0, 4}, FreezeMarker{FrozenState::Missing, true, 0.4}},
                                 {{0, 6}, FreezeMarker{FrozenState::Missing, false, 0.0}}});
        const QImage with = axis.grab().toImage();
        CHECK(with != without);
        // die Flocke im Dreieck und die im Quadrat sehen verschieden aus
        const QRect a = axis.clipRectangle(0, 0);
        const QRect b = axis.clipRectangle(0, 1);
        CHECK(with.copy(a.adjusted(a.width() / 2, 0, 0, 0)) != with.copy(b.adjusted(b.width() / 2, 0, 0, 0)));
        if (const QString image = qEnvironmentVariable("LUMIVIZ_FREEZE_BILD"); !image.isEmpty())
        {
            QString brief = image;
            brief.insert(brief.lastIndexOf(QLatin1Char('.')), QStringLiteral("_short"));
            CHECK(with.save(brief));
        }
    }

    TEST_CASE("Loop Freeze 30h: the hourglass — text; tooltip with both numbers; menu; short form")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        MenuCatcher capture;
        Pattern m;
        m.name = QStringLiteral("Riff");
        m.bars = 4;
        Pattern narrow;
        narrow.name = QStringLiteral("Fill");
        narrow.bars = 1;
        Loop loop;
        loop.pattern = {m, narrow};
        loop.channels = {{QStringLiteral("Guitar"), true, {{QStringLiteral("Riff"), 0, 1}, {QStringLiteral("Fill"), 4, 1}}}};
        loop.sanitize();
        BarRuler axis;  // nicht gezeigt
        axis.resize(1000, 200);
        axis.setLoop(loop, true);

        FreezeMarker time;
        time.showTime = true;
        time.workMs = 3200.0;
        time.threads = 7;
        CHECK(BarRuler::timeText(time) == QString(QChar(0x23F3)) + QStringLiteral(" 3.2 s"));
        CHECK(BarRuler::freezeTooltip(time) ==
              QStringLiteral("Computing this clip takes 3.2 s of work (about 0.5 s waiting on 7 threads) — "
                             "Freeze clip to start it at once"));
        FreezeMarker waitingMarker = time;
        waitingMarker.waiting = true;
        CHECK(BarRuler::timeText(waitingMarker) == QString(QChar(0x23F3)) + QStringLiteral(" 0.5 s"));
        FreezeMarker frozen = time;
        frozen.state = FrozenState::Frozen;
        CHECK(BarRuler::timeText(frozen).isEmpty());  // eingefroren: keine Sanduhr

        const QImage without = axis.grab().toImage();
        axis.setFreezeMarkers({{{0, 0}, time}, {{0, 4}, time}});
        const QImage with = axis.grab().toImage();
        CHECK(with != without);
        // im Menue die Zeit
        axis.select(0, 0);
        right(axis, axis.clipRectangle(0, 0).center());
        CHECK(capture.texts.contains(QStringLiteral("Freeze clip (3.2 s to compute)")));
        if (const QString image = qEnvironmentVariable("LUMIVIZ_FREEZE_BILD"); !image.isEmpty())
        {
            QString hourglass = image;
            hourglass.insert(hourglass.lastIndexOf(QLatin1Char('.')), QStringLiteral("_hourglass"));
            CHECK(with.save(hourglass));
        }
    }

    TEST_CASE("Loop Freeze 30h: compute time from the tone cache; settings; hourglass in the panel")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        setFrozenFolderForTests(folder.filePath(QStringLiteral("frozen")));
        toneCache().clear();
        const InstrumentLookup strings = instrumentInfo();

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
        CHECK_FALSE(clipComputeTimeMs(loop, ClipPlace{0, 0}, 44100, strings).has_value());
        {
            const std::optional<Loop> version = clipVersion(loop, ClipPlace{0, 0}, strings);
            REQUIRE(version.has_value());
            ToneJob compute(version->soundNames(strings), 44100,
                              [](const QString&, int, double) { return std::vector<float>{}; });
            compute.computeHere();
        }
        const std::optional<double> measured = clipComputeTimeMs(loop, ClipPlace{0, 0}, 44100, strings);
        REQUIRE(measured.has_value());
        CHECK(*measured > 0.0);
        MESSAGE("Compute time of the keys, measured: " << *measured << " ms");
        // die Klaviertoene rechnen in Millisekunden: fuer den Fall mit Sanduhr bekommt jeder Ton
        // im Speicher 600 ms — die Summe ist dann genau bekannt
        int tones = 0;
        {
            const std::optional<Loop> version = clipVersion(loop, ClipPlace{0, 0}, strings);
            REQUIRE(version.has_value());
            for (const QString& name : version->soundNames(strings))
            {
                ToneSpec tone;
                REQUIRE(parseTone(name, tone));
                Instrument instrument;
                REQUIRE(holeInstrument(tone.instrument, instrument));
                const QString key = toneKey(name, 44100, instrumentFingerprint(instrument));
                const std::shared_ptr<const Sound> sound = toneCache().hole(key);
                REQUIRE(sound != nullptr);
                toneCache().store(key, sound, 600.0);
                ++tones;
            }
        }
        REQUIRE(tones == 2);
        const double work = 600.0 * tones;
        CHECK(clipComputeTimeMs(loop, ClipPlace{0, 0}, 44100, strings) == doctest::Approx(work));
        CHECK(clipComputeTimeMs(loop, ClipPlace{0, 4}, 44100, strings) == doctest::Approx(work));  // dieselben Toene
        CHECK(clipComputeTimeMs(loop, ClipPlace{1, 0}, 44100, strings) == doctest::Approx(0.0));  // ohne Klang

        // --- im Panel: ueber der Schwelle die Sanduhr, darunter nicht; eingefroren keine
        const QString filePath = folder.filePath(QStringLiteral("probe.lvloop"));
        REQUIRE(saveLoop(loop, filePath));
        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        {
            LoopPanel panel(services);
            REQUIRE(panel.load(filePath));  // Schwelle 1 s, computing work: 1,2 s
            BarRuler& axis = *panel.barRuler();
            const FreezeMarker marker = axis.freezeMarker(0, 0);
            CHECK(marker.showTime);
            CHECK(marker.workMs == doctest::Approx(work));
            CHECK(marker.threads == ToneJob::computeThreads());
            CHECK(BarRuler::timeText(marker) == QString(QChar(0x23F3)) + QStringLiteral(" 1.2 s"));
            CHECK_FALSE(axis.freezeMarker(1, 0).showTime);  // 0 s

            // waiting time: 1,2 s geteilt durch die Threads — unter 1 s, sobald es mehr als einer ist
            rememberFreezeHintKind(FreezeHintKind::Waiting);
            REQUIRE(panel.load(filePath));
            CHECK(axis.freezeMarker(0, 0).showTime == (work / 1000.0 / ToneJob::computeThreads() >= 1.0));
            rememberFreezeHintKind(FreezeHintKind::Work);

            rememberFreezeHintS(60.0);
            REQUIRE(panel.load(filePath));
            CHECK_FALSE(axis.freezeMarker(0, 0).showTime);  // unter 60 s
            rememberFreezeHintS(kFreezeHintDefaultS);
            REQUIRE(panel.load(filePath));
            REQUIRE(axis.freezeMarker(0, 0).showTime);

            axis.select(0, 0);
            REQUIRE(panel.freeze(true));
            panel.waitForFreeze();
            CHECK_FALSE(axis.freezeMarker(0, 0).showTime);  // eingefroren: keine Sanduhr
        }
        setFrozenFolderForTests({});
        toneCache().clear();
    }
}

// FZ8 a (S259): jeder Clip jedes mitgelieferten Loops nennt allein (`clipFassung` mit Auskunft) nur Klaenge, die der Spieler
// im ganzen Loop rechnet — sonst faende die Sanduhr nie eine Zeit, und eingefroren klaenge er anders als live. Nur Namen,
// nichts wird gerechnet.
TEST_CASE("Loop Freeze FZ8 a: every clip alone names the sounds of the loop player")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    const QStringList loops = looptest::bundledLoops();
    REQUIRE(loops.size() > 50);
    const InstrumentLookup strings = instrumentInfo();
    int clips = 0;
    for (const QString& filePath : loops)
    {
        Loop loop;
        REQUIRE_MESSAGE(loadLoop(filePath, loop), filePath.toStdString());
        loop.sanitize();
        const QStringList imLoop = loop.soundNames(strings);
        const QSet<QString> known(imLoop.begin(), imLoop.end());
        for (std::size_t k = 0; k < loop.channels.size(); ++k)
            for (const LoopClip& clip : loop.channels[k].clips)
            {
                const std::optional<Loop> version = clipVersion(loop, ClipPlace{static_cast<int>(k), clip.startBar}, strings);
                REQUIRE(version.has_value());
                QStringList foreign;
                for (const QString& name : version->soundNames(strings))
                    if (!known.contains(name)) foreign << name;
                CHECK_MESSAGE(foreign.isEmpty(), QFileInfo(filePath).fileName().toStdString()
                                                   << " channel " << k << " bar " << clip.startBar << ": "
                                                   << foreign.size() << " foreign, about " << foreign.value(0).toStdString());
                ++clips;
            }
    }
    MESSAGE(loops.size() << " Loops, " << clips << " Clips");
}

// S259 (Meldung Patrik: keine Sanduhr am Faure, an Gitarre, Laute, Oud): rechnet die Klaenge eines Loops wie der Spieler
// (gerichtet, ganzer Loop) in einen Speicher ohne Grenze und sieht dann je Clip nach, was die Sanduhr fragt
// (`clipRechenzeitMs` mit dem Loop des Panels, ungerichtet) — welche Namen ihr fehlen, und wie viel Speicher der Loop
// belegt. `LUMIVIZ_FZ_SANDUHR_MESSUNG=1`, `LUMIVIZ_FZ_LOOPS=<pfad,...>` (unter asset/loop/modelled_instruments).
TEST_CASE("Loop Freeze S259: hourglass asks for other sounds than the loop player (measurement case)")
{
    if (qgetenv("LUMIVIZ_FZ_SANDUHR_MESSUNG").isEmpty())
    {
        MESSAGE("LUMIVIZ_FZ_SANDUHR_MESSUNG=1 measures per clip whether the hourglass finds the sounds of the loop player");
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
    const InstrumentLookup strings = instrumentInfo();
    constexpr int kRate = 48000;
    const auto missing = [](const QString& name) {
        ToneJob lookUp({name}, kRate, {});
        return !lookUp.cachedComputeTimeMs().has_value();
    };
    for (const QString& relative : loops)
    {
        Loop raw;
        REQUIRE_MESSAGE(loadLoop(basis.filePath(relative), raw), relative.toStdString());
        Loop sanitized = raw;
        sanitized.sanitize();
        toneCache().clear();
        toneCache().setLimit(std::size_t{48} << 30);
        const QStringList names = sanitized.soundNames(strings);
        {
            ToneJob job(names, kRate, [](const QString&, int, double) { return std::vector<float>{}; });
            job.start(ToneJob::computeThreads());
            job.wait();
        }
        const ToneCacheStatus status = toneCache().status();
        MESSAGE(relative.toStdString() << ": " << names.size() << " sounds, in memory " << status.tones << ", "
                                      << static_cast<double>(status.bytes) / (1 << 20) << " MB");
        for (std::size_t k = 0; k < raw.channels.size(); ++k)
            for (const LoopClip& clip : raw.channels[k].clips)
            {
                const ClipPlace place{static_cast<int>(k), clip.startBar};
                for (const bool withSanitize : {false, true})
                {
                    const Loop& source = withSanitize ? sanitized : raw;
                    const std::optional<Loop> version = clipVersion(source, place, strings);
                    REQUIRE(version.has_value());
                    const QStringList clipNames = version->soundNames(strings);
                    QStringList without;
                    for (const QString& n : clipNames)
                        if (missing(n)) without << n;
                    const std::optional<double> ms = clipComputeTimeMs(source, place, kRate, strings);
                    MESSAGE("  channel " << k << " Clip " << clip.pattern.toStdString()
                                       << std::string(withSanitize ? " sanitized" : " as in the panel")
                                       << ": " << clipNames.size() << " names, " << without.size() << " not in the loop player; hourglass "
                                       << (ms ? std::to_string(*ms / 1000.0) + " s" : std::string("none")));
                    for (qsizetype i = 0; i < std::min<qsizetype>(3, without.size()); ++i)
                    {
                        // der naechste Name des Spielers mit demselben Anfang (bis zum zweiten Doppelpunkt)
                        const QString header = without[i].section(QLatin1Char(':'), 0, 2);
                        QString neighbor;
                        for (const QString& n : names)
                            if (n.startsWith(header)) { neighbor = n; break; }
                        MESSAGE("    missing  " << without[i].toStdString() << "\n    loop player " << neighbor.toStdString());
                    }
                }
            }
    }
    toneCache().clear();
    toneCache().setLimit(kToneCacheDefaultBytes);
}
