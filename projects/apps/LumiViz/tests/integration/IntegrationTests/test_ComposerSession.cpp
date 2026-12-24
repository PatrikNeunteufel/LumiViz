/**
 ****************************************************************************************
 * @file   test_ComposerSitzung.cpp
 * @brief  Composer, Stufe C2b: die Sitzung — geladen ist nicht an, Transport,
 *         das Ende, der Stand ueber den Neustart
 *         (docs/ui/Composer_Konzept.md §7, §8)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Alles ueber die echte Fassade (`VisualizerWidget` mit Render-Thread und
 * Fenster): nur so zeigt sich, ob das Bild wirklich von der Komposition bzw.
 * wieder von der Kette kommt. Die Einstellungen liegen in einem eigenen
 * QSettings-Bereich und werden am Ende geloescht.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestWindow.hpp"
#include "UI/panels/KaraokePanel.hpp"
#include "UI/widgets/VisualizerWidget.hpp"
#include "composer/AppConnection.hpp"
#include "composer/ImageSource.hpp"
#include "composer/Composition.hpp"
#include "composer/Session.hpp"
#include "services/EventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "services/events/UIEvents.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QImage>
#include <QMutexLocker>
#include <QSettings>
#include <QTemporaryDir>
#include <QThread>

#include <climits>
#include <functional>
#include <variant>

using namespace lumi::multieffect;
using namespace lumi::composer;

namespace
{

/// Eigener QSettings-Bereich fuer die Dauer des Tests, danach leer.
struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("ComposerSession"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

QString colorPreset(const QTemporaryDir& dir, const QString& name, uint32_t color)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.color = color;
    clear.params = cp;
    root.children.push_back(std::move(clear));
    const QString filePath = dir.filePath(name);
    REQUIRE(saveChainToFile(root, filePath));
    return filePath;
}

QString compositionFile(const QTemporaryDir& dir, const QString& name, const QString& preset,
                          std::int64_t lengthMs)
{
    VisualClip c;
    c.file = preset;
    c.startMs = 0;
    c.endMs = lengthMs;
    Channel k;
    k.art = ChannelKind::Visual;
    k.name = QStringLiteral("CH1");
    k.clips = {c};
    Composition composition;
    composition.channels.push_back(k);
    const QString filePath = dir.filePath(name);
    REQUIRE(saveComposition(composition, filePath));
    return filePath;
}

bool wait(const std::function<bool()>& condition, int maxMs = 8000)
{
    QElapsedTimer clock;
    clock.start();
    while (!condition())
    {
        if (clock.elapsed() > maxMs) return false;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(2);
    }
    return true;
}

}  // namespace

TEST_SUITE("ComposerSession")
{
    TEST_CASE("C2b Session: loaded is not on — Composer on; transport; end and restart through the facade")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString longLength = compositionFile(dir, QStringLiteral("lang.lvcomp"), red, 60000);
        const QString brief = compositionFile(dir, QStringLiteral("kurz.lvcomp"), red, 300);

        ServiceContainer services;
        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();

        QImage recording;
        int captures = 0;
        QObject::connect(&widget, &VisualizerWidget::frameCaptured, &app,
                         [&](const QImage& image) {
                             recording = image;
                             ++captures;
                         });
        const auto captureFrame = [&]() {
            const int previous = captures;
            widget.requestScreenshot();
            return wait([&] { return captures > previous; });
        };
        const auto center = [&]() {
            return recording.pixelColor(recording.width() / 2, recording.height() / 2);
        };
        // sicher ein Bild NACH dem letzten Eingriff
        const auto imageNow = [&]() {
            REQUIRE(captureFrame());
            REQUIRE(captureFrame());
            return center();
        };
        if (!widget.hasVisualizer() || !captureFrame())
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }
        const QColor kRed(255, 0, 0);

        CHECK(Session::find(widget) == nullptr);
        Session& session = Session::forWidget(widget);
        CHECK(Session::find(widget) == &session);
        CHECK(&Session::forWidget(widget) == &session);  // eine je Fenster
        int changes = 0;
        QObject::connect(&session, &Session::changed, &app, [&] { ++changes; });

        SUBCASE("loaded is not on; Composer on shows the remembered position paused")
        {
            // ohne Komposition tut nichts etwas
            session.setAn(true);
            session.play();
            CHECK_FALSE(session.an());
            CHECK_FALSE(session.loaded());
            CHECK(session.lengthMs() == 0);

            REQUIRE(session.load(longLength));
            CHECK(changes >= 1);
            CHECK(session.loaded());
            CHECK_FALSE(session.an());
            CHECK_FALSE(isCompositionRunning(widget));
            CHECK(session.lengthMs() == 60000);
            CHECK(session.composition().channels.size() == 1);
            CHECK(imageNow() != kRed);  // die Kette liefert das Bild

            // vorbereiten bei ausgeschaltetem Composer: die Stelle wird gemerkt
            session.jumpTo(20000);
            CHECK(session.positionMs() == 20000);
            session.jumpTo(999999);
            CHECK(session.positionMs() == 60000);  // geklemmt
            session.jumpTo(20000);

            session.setAn(true);
            REQUIRE(session.an());
            CHECK(isCompositionRunning(widget));
            CHECK_FALSE(session.running());
            CHECK(session.positionMs() == 20000);
            CHECK(imageNow() == kRed);
            CHECK(session.positionMs() == 20000);  // steht

            // Play, Pause, Sprung im Lauf, Stopp
            session.play();
            CHECK(session.running());  // sofort, nicht erst nach dem naechsten Bild
            REQUIRE(wait([&] { return session.positionMs() > 20050; }));
            session.pause();
            CHECK_FALSE(session.running());
            const std::int64_t held = session.positionMs();
            REQUIRE(captureFrame());
            CHECK(session.positionMs() == held);
            session.play();
            session.jumpTo(40000);
            CHECK(session.running());
            CHECK(session.positionMs() >= 40000);
            session.stop();
            CHECK_FALSE(session.running());
            CHECK(session.positionMs() == 0);
            CHECK(session.an());  // Stopp schaltet nicht aus

            // Composer aus: die Kette liefert wieder das Bild, die Stelle bleibt
            session.jumpTo(31000);
            session.setAn(false);
            CHECK_FALSE(session.an());
            CHECK(session.loaded());
            CHECK(session.positionMs() == 31000);
            CHECK(imageNow() != kRed);

            // Play bei ausgeschaltetem Composer schaltet ihn ein
            session.play();
            CHECK(session.an());
            CHECK(session.running());
            CHECK(session.positionMs() >= 31000);

            session.unload();
            CHECK_FALSE(session.an());
            CHECK_FALSE(session.loaded());
            CHECK(session.file().isEmpty());
            session.unload();  // zweimal schadet nicht
        }

        SUBCASE("C3a edit: the changed version continues at the same position; saving goes to the file")
        {
            // ohne Komposition gibt es nichts zu bearbeiten
            Composition empty;
            session.applyComposition(empty);
            CHECK_FALSE(session.loaded());
            CHECK_FALSE(session.unsaved());
            CHECK_FALSE(session.save());

            REQUIRE(session.openFile(longLength));
            const int loadCount = session.loadCount();
            session.jumpTo(20000);
            REQUIRE(session.running());
            int edited = 0;
            QObject::connect(&session, &Session::compositionEdited, &app, [&] { ++edited; });

            // dieselbe Fassung noch einmal: nichts geschieht
            session.applyComposition(session.composition());
            CHECK(edited == 0);
            CHECK_FALSE(session.unsaved());

            // der Clip endet frueher: laeuft weiter, die Stelle bleibt, die Laenge folgt
            Composition shorter = session.composition();
            shorter.channels[0].clips[0].endMs = 40000;
            session.applyComposition(shorter);
            CHECK(edited == 1);
            CHECK(session.unsaved());
            CHECK(session.an());
            CHECK(session.running());
            CHECK(session.lengthMs() == 40000);
            CHECK(session.positionMs() >= 20000);
            CHECK(session.positionMs() < 30000);
            CHECK(session.loadCount() == loadCount);  // bearbeitet ist nicht neu geladen
            CHECK(imageNow() == kRed);

            // kuerzer als die Stelle: die Uhr steht am neuen Ende
            shorter.channels[0].clips[0].endMs = 5000;
            session.applyComposition(shorter);
            CHECK(session.positionMs() == 5000);
            CHECK_FALSE(session.running());

            // zurueck auf die Fassung der Datei: nichts mehr offen
            Composition asLong;
            REQUIRE(loadComposition(longLength, asLong));
            session.applyComposition(asLong);
            CHECK_FALSE(session.unsaved());

            // speichern unter anderem Namen: das ist danach die geladene Datei
            session.applyComposition(shorter);
            const QString copy = dir.filePath(QStringLiteral("kopie.lvcomp"));
            REQUIRE(session.saveTo(copy));
            CHECK_FALSE(session.unsaved());
            CHECK(session.file() == QFileInfo(copy).absoluteFilePath());
            Composition loaded;
            REQUIRE(loadComposition(copy, loaded));
            CHECK(loaded.channels[0].clips[0].endMs == 5000);
            REQUIRE(loadComposition(longLength, loaded));
            CHECK(loaded.channels[0].clips[0].endMs == 60000);  // die alte Datei blieb

            // bei ausgeschaltetem Composer: die gemerkte Stelle bleibt im Clip
            session.setAn(false);
            session.jumpTo(4000);
            shorter.channels[0].clips[0].endMs = 2000;
            session.applyComposition(shorter);
            CHECK(session.positionMs() == 2000);
            REQUIRE(session.save());
            CHECK(session.loadCount() == loadCount);
        }

        SUBCASE("C3c Sync on Effect Chain: at the clicked clip or else at rest — and never at something that no longer exists")
        {
            // Der Bus der App: Effect Chain und Visualizer Config folgen diesem Ereignis.
            struct ScopedBus
            {
                EventBus bus;
                ScopedBus() { Session::setBus(&bus); }
                ~ScopedBus() { Session::setBus(nullptr); }
            } scopedBus;
            std::vector<void*> reported;
            scopedBus.bus.subscribe<VisualizerChangedEvent>(
                [&](const VisualizerChangedEvent& e) { reported.push_back(e.visualizerPtr); });
            void* const chain = static_cast<void*>(widget.visualizer());
            const auto asMessage = [](MultiEffectVisualizer* r) {
                return static_cast<void*>(static_cast<IVisualizer*>(r));
            };

            // CH1: Rot 0–30 s, Blau 30–60 s
            const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
            Composition k;
            Channel channel;
            channel.name = QStringLiteral("CH1");
            VisualClip a;
            a.file = red;
            a.startMs = 0;
            a.endMs = 30000;
            VisualClip b = a;
            b.file = blue;
            b.startMs = 30000;
            b.endMs = 60000;
            channel.clips = {a, b};
            k.channels = {channel};
            const QString two = dir.filePath(QStringLiteral("zwei.lvcomp"));
            REQUIRE(saveComposition(k, two));

            // geladen, Composer aus: Effect Chain bleibt an der Kette — nichts wird gemeldet
            REQUIRE(session.load(two));
            CHECK(session.slur() == Session::Slur::Chain);
            CHECK(reported.empty());

            // Composer an, Sync aus: Effect Chain ruht (zuletzt gemeldet: nichts)
            CHECK_FALSE(session.sync());
            session.setAn(true);
            CHECK(session.slur() == Session::Slur::Idle);
            REQUIRE(reported.size() == 2);
            CHECK(reported[0] == chain);  // erst die Kette — Visualizer Config uebergeht „nichts"
            CHECK(reported[1] == nullptr);

            // Sync an, aber kein Clip angeklickt: ruht weiter
            session.setSync(true);
            CHECK(QSettings().value(QStringLiteral("composer/syncEffectChain")).toBool());
            CHECK(session.slur() == Session::Slur::Idle);

            // ein Clip angeklickt: Effect Chain haengt an seinem Renderer
            session.selectClip(0, 0);
            REQUIRE(wait([&] { return session.slur() == Session::Slur::Clip; }));
            MultiEffectVisualizer* const first = session.boundRenderer();
            REQUIRE(first != nullptr);
            CHECK(reported.back() == asMessage(first));
            CHECK(reported.back() != chain);
            CHECK(imageNow() == kRed);

            // seine Kette aendern, wie es Effect Chain tut: sofort im Bild — auch bei stehender Uhr
            CHECK_FALSE(session.running());
            const QColor kGreen(0, 255, 0);
            {
                ChainNode root;
                root.params = ListParams{};
                ChainNode fillNode;
                ClearParams cp;
                cp.color = 0x00FF00;
                fillNode.params = cp;
                root.children.push_back(std::move(fillNode));
                QMutexLocker support(&widget.renderMutex());
                (void)first->setChain(std::move(root));
            }
            CHECK(imageNow() == kGreen);

            // die Komposition bearbeiten (der Clip wird kuerzer, der andere rueckt vor):
            // derselbe Renderer, die geaenderte Kette bleibt, nichts wird neu gemeldet
            const auto messages = reported.size();
            Composition edited = session.composition();
            edited.channels[0].clips[0].endMs = 20000;
            edited.channels[0].clips[1].startMs = 20000;
            session.applyComposition(edited);
            REQUIRE(wait([&] { return session.lengthMs() == 60000; }));
            for (int i = 0; i < 12; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            CHECK(imageNow() == kGreen);
            CHECK(session.slur() == Session::Slur::Clip);
            CHECK(session.boundRenderer() == first);
            CHECK(reported.size() == messages);

            // der Clip zieht an einen anderen Platz (hinter den zweiten): die Auswahl nennt ihn
            // unter seiner neuen Nummer — immer noch derselbe Renderer
            Composition swapped = session.composition();
            swapped.channels[0].clips[0].startMs = 70000;
            swapped.channels[0].clips[0].endMs = 90000;
            session.selectClip(0, 1);  // wie das Panel: erst die Auswahl,
            session.applyComposition(swapped);  // dann die neue Fassung
            for (int i = 0; i < 12; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            REQUIRE(captureFrame());
            CHECK(session.composition().channels[0].clips[1].file == red);
            CHECK(session.slur() == Session::Slur::Clip);
            CHECK(session.boundRenderer() == first);
            CHECK(reported.size() == messages);

            // ein anderer Clip angeklickt: erst zurueck an die Kette, dann an den neuen
            session.selectClip(0, 0);  // Blau
            REQUIRE(wait([&] {
                return session.slur() == Session::Slur::Clip && session.boundRenderer() != first;
            }));
            MultiEffectVisualizer* const second = session.boundRenderer();
            REQUIRE(second != nullptr);
            REQUIRE(reported.size() >= messages + 2);
            CHECK(reported[reported.size() - 2] == chain);
            CHECK(reported.back() == asMessage(second));

            // der angeklickte Clip wird geloescht: Effect Chain ruht — der Zeiger, den sie
            // bis dahin hielt, blieb gueltig (hier: der Lauf endet nicht in einem Absturz)
            Composition without = session.composition();
            without.channels[0].clips.erase(without.channels[0].clips.begin());
            session.selectClip(-1, -1);
            session.applyComposition(without);
            REQUIRE(wait([&] { return session.slur() == Session::Slur::Idle; }));
            CHECK(reported.back() == nullptr);
            CHECK(reported[reported.size() - 2] == chain);

            // wieder der verbliebene Clip (Rot mit der geaenderten Kette — sie ging mit dem
            // Abwaehlen verloren: er laedt neu aus seiner Datei)
            session.selectClip(0, 0);
            REQUIRE(wait([&] { return session.slur() == Session::Slur::Clip; }));
            CHECK(session.boundRenderer() != nullptr);

            // Sync aus: ruht; Composer aus: zurueck an die Kette der App
            session.setSync(false);
            CHECK(session.slur() == Session::Slur::Idle);
            CHECK(reported.back() == nullptr);
            session.setSync(true);
            REQUIRE(wait([&] { return session.slur() == Session::Slur::Clip; }));
            session.setAn(false);
            CHECK(session.slur() == Session::Slur::Chain);
            CHECK(reported.back() == chain);
            CHECK(imageNow() != kGreen);

            // ohne Bus (das Composer-Panel gab es nie): nichts wird gemeldet, nichts gebunden
            Session::setBus(nullptr);
            const auto previous = reported.size();
            session.setAn(true);
            for (int i = 0; i < 6; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            CHECK(session.slur() == Session::Slur::Chain);
            CHECK(reported.size() == previous);
            session.unload();
        }

        SUBCASE("S101 Karaoke panel while the Composer runs (finding by Patrik): it stays on the layer of the app — and the Composer follows")
        {
            using lumi::multieffect::LyricsParams;
            MultiEffectVisualizer::setKaraokeStore(dir.filePath(QStringLiteral("karaoke/current.lvkar")));
            MultiEffectVisualizer::setKaraokeLayer(false);
            struct CleanUp
            {
                ~CleanUp()
                {
                    Session::setBus(nullptr);
                    MultiEffectVisualizer::setKaraokeLayer(false);
                    MultiEffectVisualizer::setKaraokeStore(QString());
                }
            } cleanUp;

            // die Karaoke-Ebene gibt es nur am Multi Effect (das Fenster beginnt mit Pulsing)
            REQUIRE(widget.setVisualizer(QStringLiteral("multieffect")));
            REQUIRE(captureFrame());
            auto* const chain = dynamic_cast<MultiEffectVisualizer*>(widget.visualizer());
            REQUIRE(chain != nullptr);
            const auto yShiftOf = [&](const MultiEffectVisualizer* r) {
                QMutexLocker support(&widget.renderMutex());
                return std::get<LyricsParams>(r->karaokeChain().children[0].params).yShift;
            };
            const int defaultValue = yShiftOf(chain);
            // zwei Karaoke-Presets, am Feld „Y shift" zu unterscheiden
            const auto presetWith = [&](const QString& name, int yShift) {
                MultiEffectVisualizer v;
                std::get<LyricsParams>(v.karaokeChain().children[0].params).yShift = yShift;
                const QString filePath = dir.filePath(name);
                REQUIRE(v.saveKaraokeFile(filePath));
                return filePath;
            };
            const QString one = presetWith(QStringLiteral("Eins.lvkar"), defaultValue - 20);
            const QString two = presetWith(QStringLiteral("Zwei.lvkar"), defaultValue - 40);

            // ein Bus fuer Panel und Composer, wie in der App
            ServiceContainer panelServices;
            panelServices.registerInstance<IEventBus>(std::make_unique<EventBus>());
            IEventBus* const bus = panelServices.tryResolve<IEventBus>();
            Session::setBus(bus);
            KaraokePanel panel(panelServices);
            panel.resize(520, 700);
            testwindow::placeWindow(panel);
            panel.show();
            bus->publish(VisualizerChangedEvent("multieffect", "Multi Effect", widget.visualizer(),
                                                &widget.renderMutex()));
            QCoreApplication::processEvents();

            // Composer aus: laden geht, wie immer
            REQUIRE(panel.loadFile(one));
            CHECK(yShiftOf(chain) == defaultValue - 20);

            // Composer an, Sync aus: Effect Chain ruht — das Karaoke-Panel nicht
            REQUIRE(session.load(longLength));
            session.setAn(true);
            CHECK(session.slur() == Session::Slur::Idle);
            // die Ebene an: der Composer rechnet sie in einem eigenen Renderer
            // (dem Traeger) — er zeigt die Ebene der App
            MultiEffectVisualizer::setKaraokeLayer(true);
            const auto yShiftCarrier = [&]() {
                QMutexLocker support(&widget.renderMutex());
                const auto* q = dynamic_cast<const ImageSource*>(widget.imageSource());
                const MultiEffectVisualizer* t = q != nullptr ? q->karaokeHolderViewOnly() : nullptr;
                return t != nullptr ? std::get<LyricsParams>(t->karaokeChain().children[0].params).yShift
                                    : INT_MIN;
            };
            REQUIRE(wait([&] { return yShiftCarrier() == defaultValue - 20; }));

            CHECK(panel.loadFile(two));
            CHECK(yShiftOf(chain) == defaultValue - 40);
            CHECK(wait([&] { return yShiftCarrier() == defaultValue - 40; }));  // der Composer zieht nach

            // eine Einstellung, wie sie der Editor des Panels macht — ohne Datei
            {
                QMutexLocker support(&widget.renderMutex());
                std::get<LyricsParams>(chain->karaokeChain().children[0].params).yShift = defaultValue - 60;
                (void)chain->recompileKaraoke();
                chain->rememberKaraokeRevision();  // sonst fragt das naechste Laden nach dem Ungespeicherten
            }
            CHECK(wait([&] { return yShiftCarrier() == defaultValue - 60; }));

            // Sync an einem Clip: Effect Chain haengt an seinem Renderer — das
            // Karaoke-Panel weiter an der Ebene der App
            session.setSync(true);
            session.selectClip(0, 0);
            REQUIRE(wait([&] { return session.slur() == Session::Slur::Clip; }));
            CHECK(panel.loadFile(one));
            CHECK(yShiftOf(chain) == defaultValue - 20);
            CHECK(wait([&] { return yShiftCarrier() == defaultValue - 20; }));

            // Ebene aus und wieder an: der neue Traeger beginnt mit der Ebene
            // der App, nicht mit dem Stand der Ablage
            {
                QMutexLocker support(&widget.renderMutex());
                std::get<LyricsParams>(chain->karaokeChain().children[0].params).yShift = defaultValue - 80;
                (void)chain->recompileKaraoke();
            }
            MultiEffectVisualizer::setKaraokeLayer(false);
            REQUIRE(wait([&] { return yShiftCarrier() == INT_MIN; }));
            MultiEffectVisualizer::setKaraokeLayer(true);
            CHECK(wait([&] { return yShiftCarrier() == defaultValue - 80; }));

            session.setSync(false);
            session.setAn(false);
            session.unload();
        }

        SUBCASE("C3c Save: the chain of a clip is saved under a new name — the original stays and selected clips change along")
        {
            struct ScopedBus
            {
                EventBus bus;
                ScopedBus() { Session::setBus(&bus); }
                ~ScopedBus() { Session::setBus(nullptr); }
            } scopedBus;
            int reported = 0;
            scopedBus.bus.subscribe<VisualizerChangedEvent>([&](const VisualizerChangedEvent&) { ++reported; });

            // dreimal dasselbe Preset: CH1 0–10 s und 20–30 s, CH2 0–10 s
            Composition k;
            Channel one;
            one.name = QStringLiteral("CH1");
            VisualClip a;
            a.file = red;
            a.startMs = 0;
            a.endMs = 10000;
            VisualClip b = a;
            b.startMs = 20000;
            b.endMs = 30000;
            one.clips = {a, b};
            Channel two;
            two.name = QStringLiteral("CH2");
            two.clips = {a};
            k.channels = {one, two};
            const QString file = dir.filePath(QStringLiteral("drei.lvcomp"));
            REQUIRE(saveComposition(k, file));
            REQUIRE(session.load(file));

            // ohne gebundenen Clip gibt es nichts zu speichern
            const QString greenFile = dir.filePath(QStringLiteral("Gruen.lvfx"));
            CHECK(session.boundFile().isEmpty());
            CHECK(session.otherClipsWithFile().empty());
            CHECK_FALSE(session.saveClipChain(greenFile));
            CHECK_FALSE(isClipChainBound(widget));

            session.setSync(true);
            session.setAn(true);
            session.selectClip(0, 0);
            REQUIRE(wait([&] { return session.slur() == Session::Slur::Clip; }));
            CHECK(isClipChainBound(widget));
            MultiEffectVisualizer* const renderer = session.boundRenderer();
            CHECK(QFileInfo(session.boundFile()) == QFileInfo(red));
            CHECK_FALSE(session.boundChainHasHostGroup());
            const auto other = session.otherClipsWithFile();
            REQUIRE(other.size() == 2);
            CHECK(other[0] == std::pair<int, int>{0, 1});
            CHECK(other[1] == std::pair<int, int>{1, 0});

            // die Kette gruen machen (wie in Effect Chain)
            {
                ChainNode root;
                root.params = ListParams{};
                ChainNode fillNode;
                ClearParams cp;
                cp.color = 0x00FF00;
                fillNode.params = cp;
                root.children.push_back(std::move(fillNode));
                QMutexLocker support(&widget.renderMutex());
                (void)renderer->setChain(std::move(root));
                // (`setChain` merkt den Stand selbst als gespeichert — ob die
                // Kette als geaendert gilt, prueft dieser Test darum nicht)
            }

            // ueber das Original geht es nicht
            CHECK_FALSE(session.saveClipChain(red));
            CHECK(QFileInfo(session.boundFile()) == QFileInfo(red));

            // unter neuem Namen: dieser Clip und der in CH2 wechseln, der zweite in CH1 nicht
            const int messages = reported;
            REQUIRE(session.saveClipChain(greenFile, {{1, 0}}));
            const auto& channels = session.composition().channels;
            CHECK(QFileInfo(channels[0].clips[0].file) == QFileInfo(greenFile));
            CHECK(QFileInfo(channels[1].clips[0].file) == QFileInfo(greenFile));
            CHECK(QFileInfo(channels[0].clips[1].file) == QFileInfo(red));
            CHECK(session.unsaved());  // die Komposition verweist jetzt anders
            {
                QMutexLocker support(&widget.renderMutex());
                CHECK_FALSE(renderer->chainChanged());  // die Kette gilt als gespeichert
            }
            // die neue Datei traegt die geaenderte Kette, das Original die alte
            ChainNode loaded;
            QStringList report;
            REQUIRE(loadChainFromFile(greenFile, loaded, &report));
            REQUIRE(loaded.children.size() == 1);
            CHECK(std::get<ClearParams>(loaded.children[0].params).color == 0x00FF00);
            REQUIRE(loadChainFromFile(red, loaded, &report));
            CHECK(std::get<ClearParams>(loaded.children[0].params).color == 0xFF0000);

            // Effect Chain haengt weiter am selben Renderer — nichts wurde neu gemeldet
            for (int i = 0; i < 12; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            CHECK(session.slur() == Session::Slur::Clip);
            CHECK(session.boundRenderer() == renderer);
            CHECK(reported == messages);
            CHECK(session.otherClipsWithFile().size() == 1);  // jetzt: der Clip in CH2
            // im Bild: CH1 gruen, darueber CH2 — auch gruen, neu geladen aus der neuen Datei
            CHECK(imageNow() == QColor(0, 255, 0));
            // an der Stelle des zweiten CH1-Clips laeuft weiter das Original
            session.jumpTo(25000);
            CHECK(imageNow() == kRed);
            session.unload();
        }

        SUBCASE("Open by hand: plays at once — or holds at the start (setting)")
        {
            CHECK_FALSE(Session::openHolds());
            REQUIRE(session.openFile(longLength));
            CHECK(session.an());
            CHECK(session.running());

            Session::setOpenHolds(true);
            REQUIRE(session.openFile(longLength));
            CHECK(session.an());
            CHECK_FALSE(session.running());
            CHECK(session.positionMs() == 0);
            CHECK(imageNow() == kRed);

            // keine Komposition: es bleibt alles, wie es war
            CHECK_FALSE(session.openFile(red));
            CHECK(session.an());
            CHECK(session.file() == QFileInfo(longLength).absoluteFilePath());
        }

        SUBCASE("the end: hold; to the start; Composer off — and the loop")
        {
            CHECK(Session::atEnd() == AtEnd::Hold);
            REQUIRE(session.openFile(brief));
            REQUIRE(wait([&] { return !session.running(); }));
            CHECK(session.an());
            CHECK(session.positionMs() == 300);
            REQUIRE(captureFrame());
            CHECK(session.an());  // bleibt an
            session.play();     // am Ende: von vorn
            CHECK(session.running());
            CHECK(session.positionMs() < 300);

            Session::setAtEnd(AtEnd::ToStart);
            CHECK(Session::atEnd() == AtEnd::ToStart);
            REQUIRE(wait([&] { return !session.running() && session.positionMs() == 0; }));
            CHECK(session.an());

            Session::setAtEnd(AtEnd::ComposerOff);
            session.play();
            REQUIRE(wait([&] { return !session.an(); }));
            CHECK(session.loaded());  // die Komposition bleibt im Panel
            CHECK(session.positionMs() == 0);
            CHECK(imageNow() != kRed);

            // Schleife: laeuft ueber das Ende hinweg weiter, auch bei „Composer aus"
            session.setLoop(true);
            CHECK(QSettings().value(QStringLiteral("composer/loop")).toBool());
            session.play();
            QElapsedTimer clock;
            clock.start();
            REQUIRE(wait([&] { return clock.elapsed() > 800; }));
            CHECK(session.an());
            CHECK(session.running());
            CHECK(session.positionMs() < 300);
            // Schleife aus im Lauf: haelt wieder am Ende — hier: Composer aus
            session.setLoop(false);
            REQUIRE(wait([&] { return !session.an(); }));
        }

        SUBCASE("the restart: without Resume into the panel with Composer off — with Resume the status from quitting")
        {
            CHECK_FALSE(Session::resumeAn());
            CHECK_FALSE(session.redo());  // es gab nie eine

            REQUIRE(session.openFile(longLength));
            session.jumpTo(25000);
            session.saveState();  // wie bei aboutToQuit
            session.unload();       // „neu gestartet"

            // Resume aus: die Komposition liegt im Panel, die Kette laeuft
            REQUIRE(session.redo());
            CHECK(session.loaded());
            CHECK(session.file() == QFileInfo(longLength).absoluteFilePath());
            CHECK_FALSE(session.an());
            CHECK(session.positionMs() == 0);
            CHECK(imageNow() != kRed);

            // Resume an: lief sie, laeuft sie von der Stelle an weiter
            Session::setResume(true);
            session.unload();
            REQUIRE(session.redo());
            CHECK(session.an());
            CHECK(session.running());
            CHECK(session.positionMs() >= 25000);
            CHECK(session.positionMs() < 40000);
            CHECK(imageNow() == kRed);

            // angehalten beendet: an der Stelle, angehalten
            session.pause();
            session.jumpTo(12000);
            session.saveState();
            session.unload();
            REQUIRE(session.redo());
            CHECK(session.an());
            CHECK_FALSE(session.running());
            CHECK(session.positionMs() == 12000);

            // Composer aus beendet: geladen, aus, die Stelle gemerkt
            session.setAn(false);
            session.saveState();
            session.unload();
            REQUIRE(session.redo());
            CHECK_FALSE(session.an());
            CHECK(session.positionMs() == 12000);

            // ohne Komposition beendet: der fruehere Stand bleibt nicht stehen
            session.unload();
            session.saveState();
            CHECK_FALSE(session.redo());

            // der Weg des Starts (Naht N4) ueber die Fassade
            REQUIRE(session.openFile(longLength));
            session.saveState();
            session.unload();
            CHECK(restoreComposition(widget));
            CHECK(isCompositionRunning(widget));
        }
    }
}
