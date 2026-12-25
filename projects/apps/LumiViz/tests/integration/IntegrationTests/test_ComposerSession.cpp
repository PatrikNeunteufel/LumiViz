/**
 ****************************************************************************************
 * @file   test_ComposerSession.cpp
 * @brief  Composer, stage C2b: the session — loaded is not on, transport,
 *         the end, the status across the restart
 *         (docs/ui/Composer_Konzept.md §7, §8)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Everything via the real facade (`VisualizerWidget` with render thread and
 * window): only this shows whether the image really comes from the composition or
 * from the chain again. The settings are in a QSettings area of their
 * own and are deleted at the end.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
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

/// Own QSettings area for the duration of the test, empty afterwards.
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
    k.kind = ChannelKind::Visual;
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
        // certainly a frame AFTER the last intervention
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
        CHECK(&Session::forWidget(widget) == &session);  // one per window
        int changes = 0;
        QObject::connect(&session, &Session::changed, &app, [&] { ++changes; });

        SUBCASE("loaded is not on; Composer on shows the remembered position paused")
        {
            // without a composition nothing does anything
            session.setOn(true);
            session.play();
            CHECK_FALSE(session.on());
            CHECK_FALSE(session.loaded());
            CHECK(session.lengthMs() == 0);

            REQUIRE(session.load(longLength));
            CHECK(changes >= 1);
            CHECK(session.loaded());
            CHECK_FALSE(session.on());
            CHECK_FALSE(isCompositionRunning(widget));
            CHECK(session.lengthMs() == 60000);
            CHECK(session.composition().channels.size() == 1);
            CHECK(imageNow() != kRed);  // the chain delivers the image

            // prepare with the Composer off: the position is remembered
            session.jumpTo(20000);
            CHECK(session.positionMs() == 20000);
            session.jumpTo(999999);
            CHECK(session.positionMs() == 60000);  // clamped
            session.jumpTo(20000);

            session.setOn(true);
            REQUIRE(session.on());
            CHECK(isCompositionRunning(widget));
            CHECK_FALSE(session.running());
            CHECK(session.positionMs() == 20000);
            CHECK(imageNow() == kRed);
            CHECK(session.positionMs() == 20000);  // stopped

            // Play, Pause, jump while running, Stop
            session.play();
            CHECK(session.running());  // at once, not only after the next frame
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
            CHECK(session.on());  // Stop does not switch off

            // Composer off: the chain delivers the image again, the position stays
            session.jumpTo(31000);
            session.setOn(false);
            CHECK_FALSE(session.on());
            CHECK(session.loaded());
            CHECK(session.positionMs() == 31000);
            CHECK(imageNow() != kRed);

            // Play with the Composer off switches it on
            session.play();
            CHECK(session.on());
            CHECK(session.running());
            CHECK(session.positionMs() >= 31000);

            session.unload();
            CHECK_FALSE(session.on());
            CHECK_FALSE(session.loaded());
            CHECK(session.file().isEmpty());
            session.unload();  // doing it twice does no harm
        }

        SUBCASE("C3a edit: the changed version continues at the same position; saving goes to the file")
        {
            // without a composition there is nothing to edit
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

            // the same version once more: nothing happens
            session.applyComposition(session.composition());
            CHECK(edited == 0);
            CHECK_FALSE(session.unsaved());

            // the clip ends earlier: keeps running, the position stays, the length follows
            Composition shorter = session.composition();
            shorter.channels[0].clips[0].endMs = 40000;
            session.applyComposition(shorter);
            CHECK(edited == 1);
            CHECK(session.unsaved());
            CHECK(session.on());
            CHECK(session.running());
            CHECK(session.lengthMs() == 40000);
            CHECK(session.positionMs() >= 20000);
            CHECK(session.positionMs() < 30000);
            CHECK(session.loadCount() == loadCount);  // edited is not loaded anew
            CHECK(imageNow() == kRed);

            // shorter than the position: the clock is stopped at the new end
            shorter.channels[0].clips[0].endMs = 5000;
            session.applyComposition(shorter);
            CHECK(session.positionMs() == 5000);
            CHECK_FALSE(session.running());

            // back to the version of the file: nothing unsaved any more
            Composition asLong;
            REQUIRE(loadComposition(longLength, asLong));
            session.applyComposition(asLong);
            CHECK_FALSE(session.unsaved());

            // save under another name: that is the loaded file afterwards
            session.applyComposition(shorter);
            const QString copy = dir.filePath(QStringLiteral("kopie.lvcomp"));
            REQUIRE(session.saveTo(copy));
            CHECK_FALSE(session.unsaved());
            CHECK(session.file() == QFileInfo(copy).absoluteFilePath());
            Composition loaded;
            REQUIRE(loadComposition(copy, loaded));
            CHECK(loaded.channels[0].clips[0].endMs == 5000);
            REQUIRE(loadComposition(longLength, loaded));
            CHECK(loaded.channels[0].clips[0].endMs == 60000);  // the old file stayed

            // with the Composer off: the remembered position stays in the clip
            session.setOn(false);
            session.jumpTo(4000);
            shorter.channels[0].clips[0].endMs = 2000;
            session.applyComposition(shorter);
            CHECK(session.positionMs() == 2000);
            REQUIRE(session.save());
            CHECK(session.loadCount() == loadCount);
        }

        SUBCASE("C3c Sync on Effect Chain: at the clicked clip or else at rest — and never at something that no longer exists")
        {
            // The bus of the app: Effect Chain and Visualizer Config follow this event.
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

            // CH1: red 0–30 s, blue 30–60 s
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

            // loaded, Composer off: Effect Chain stays with the chain — nothing is reported
            REQUIRE(session.load(two));
            CHECK(session.slur() == Session::Slur::Chain);
            CHECK(reported.empty());

            // Composer on, Sync off: Effect Chain rests (most recently reported: nothing)
            CHECK_FALSE(session.sync());
            session.setOn(true);
            CHECK(session.slur() == Session::Slur::Idle);
            REQUIRE(reported.size() == 2);
            CHECK(reported[0] == chain);  // the chain first — Visualizer Config ignores "nothing"
            CHECK(reported[1] == nullptr);

            // Sync on, but no clip clicked: still rests
            session.setSync(true);
            CHECK(QSettings().value(QStringLiteral("composer/syncEffectChain")).toBool());
            CHECK(session.slur() == Session::Slur::Idle);

            // a clip clicked: Effect Chain is attached to its renderer
            session.selectClip(0, 0);
            REQUIRE(wait([&] { return session.slur() == Session::Slur::Clip; }));
            MultiEffectVisualizer* const first = session.boundRenderer();
            REQUIRE(first != nullptr);
            CHECK(reported.back() == asMessage(first));
            CHECK(reported.back() != chain);
            CHECK(imageNow() == kRed);

            // change its chain as Effect Chain does: in the image at once — even with the clock stopped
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

            // edit the composition (the clip gets shorter, the other one moves up):
            // the same renderer, the changed chain stays, nothing is reported anew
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

            // the clip moves to another slot (after the second one): the selection names it
            // under its new number — still the same renderer
            Composition swapped = session.composition();
            swapped.channels[0].clips[0].startMs = 70000;
            swapped.channels[0].clips[0].endMs = 90000;
            session.selectClip(0, 1);  // like the panel: first the selection,
            session.applyComposition(swapped);  // then the new version
            for (int i = 0; i < 12; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            REQUIRE(captureFrame());
            CHECK(session.composition().channels[0].clips[1].file == red);
            CHECK(session.slur() == Session::Slur::Clip);
            CHECK(session.boundRenderer() == first);
            CHECK(reported.size() == messages);

            // another clip clicked: first back to the chain, then to the new one
            session.selectClip(0, 0);  // Blue
            REQUIRE(wait([&] {
                return session.slur() == Session::Slur::Clip && session.boundRenderer() != first;
            }));
            MultiEffectVisualizer* const second = session.boundRenderer();
            REQUIRE(second != nullptr);
            REQUIRE(reported.size() >= messages + 2);
            CHECK(reported[reported.size() - 2] == chain);
            CHECK(reported.back() == asMessage(second));

            // the clicked clip is deleted: Effect Chain rests — the pointer it
            // held until then stayed valid (here: the run does not end in a crash)
            Composition without = session.composition();
            without.channels[0].clips.erase(without.channels[0].clips.begin());
            session.selectClip(-1, -1);
            session.applyComposition(without);
            REQUIRE(wait([&] { return session.slur() == Session::Slur::Idle; }));
            CHECK(reported.back() == nullptr);
            CHECK(reported[reported.size() - 2] == chain);

            // the remaining clip again (red with the changed chain — which was lost on
            // deselecting: it loads anew from its file)
            session.selectClip(0, 0);
            REQUIRE(wait([&] { return session.slur() == Session::Slur::Clip; }));
            CHECK(session.boundRenderer() != nullptr);

            // Sync off: rests; Composer off: back to the chain of the app
            session.setSync(false);
            CHECK(session.slur() == Session::Slur::Idle);
            CHECK(reported.back() == nullptr);
            session.setSync(true);
            REQUIRE(wait([&] { return session.slur() == Session::Slur::Clip; }));
            session.setOn(false);
            CHECK(session.slur() == Session::Slur::Chain);
            CHECK(reported.back() == chain);
            CHECK(imageNow() != kGreen);

            // without a bus (the Composer panel never existed): nothing is reported, nothing bound
            Session::setBus(nullptr);
            const auto previous = reported.size();
            session.setOn(true);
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

            // the karaoke layer exists only on the Multi Effect (the window starts with Pulsing)
            REQUIRE(widget.setVisualizer(QStringLiteral("multieffect")));
            REQUIRE(captureFrame());
            auto* const chain = dynamic_cast<MultiEffectVisualizer*>(widget.visualizer());
            REQUIRE(chain != nullptr);
            const auto yShiftOf = [&](const MultiEffectVisualizer* r) {
                QMutexLocker support(&widget.renderMutex());
                return std::get<LyricsParams>(r->karaokeChain().children[0].params).yShift;
            };
            const int defaultValue = yShiftOf(chain);
            // two karaoke presets, distinguishable by the field "Y shift"
            const auto presetWith = [&](const QString& name, int yShift) {
                MultiEffectVisualizer v;
                std::get<LyricsParams>(v.karaokeChain().children[0].params).yShift = yShift;
                const QString filePath = dir.filePath(name);
                REQUIRE(v.saveKaraokeFile(filePath));
                return filePath;
            };
            const QString one = presetWith(QStringLiteral("Eins.lvkar"), defaultValue - 20);
            const QString two = presetWith(QStringLiteral("Zwei.lvkar"), defaultValue - 40);

            // one bus for panel and Composer, as in the app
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

            // Composer off: loading works as always
            REQUIRE(panel.loadFile(one));
            CHECK(yShiftOf(chain) == defaultValue - 20);

            // Composer on, Sync off: Effect Chain rests — the Karaoke panel does not
            REQUIRE(session.load(longLength));
            session.setOn(true);
            CHECK(session.slur() == Session::Slur::Idle);
            // the layer on: the Composer computes it in a renderer of its own
            // (the carrier) — it shows the layer of the app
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
            CHECK(wait([&] { return yShiftCarrier() == defaultValue - 40; }));  // the Composer follows

            // a setting as the editor of the panel makes it — without a file
            {
                QMutexLocker support(&widget.renderMutex());
                std::get<LyricsParams>(chain->karaokeChain().children[0].params).yShift = defaultValue - 60;
                (void)chain->recompileKaraoke();
                chain->rememberKaraokeRevision();  // otherwise the next load asks about the unsaved changes
            }
            CHECK(wait([&] { return yShiftCarrier() == defaultValue - 60; }));

            // Sync on a clip: Effect Chain is attached to its renderer — the
            // Karaoke panel still to the layer of the app
            session.setSync(true);
            session.selectClip(0, 0);
            REQUIRE(wait([&] { return session.slur() == Session::Slur::Clip; }));
            CHECK(panel.loadFile(one));
            CHECK(yShiftOf(chain) == defaultValue - 20);
            CHECK(wait([&] { return yShiftCarrier() == defaultValue - 20; }));

            // Layer off and on again: the new carrier starts with the layer
            // of the app, not with the status of the store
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
            session.setOn(false);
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

            // the same preset three times: CH1 0–10 s and 20–30 s, CH2 0–10 s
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

            // without a bound clip there is nothing to save
            const QString greenFile = dir.filePath(QStringLiteral("Gruen.lvfx"));
            CHECK(session.boundFile().isEmpty());
            CHECK(session.otherClipsWithFile().empty());
            CHECK_FALSE(session.saveClipChain(greenFile));
            CHECK_FALSE(isClipChainBound(widget));

            session.setSync(true);
            session.setOn(true);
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

            // make the chain green (as in Effect Chain)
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
                // (`setChain` itself remembers the status as saved — so this test
                // does not check whether the chain counts as changed)
            }

            // overwriting the original is not possible
            CHECK_FALSE(session.saveClipChain(red));
            CHECK(QFileInfo(session.boundFile()) == QFileInfo(red));

            // under a new name: this clip and the one in CH2 change, the second one in CH1 does not
            const int messages = reported;
            REQUIRE(session.saveClipChain(greenFile, {{1, 0}}));
            const auto& channels = session.composition().channels;
            CHECK(QFileInfo(channels[0].clips[0].file) == QFileInfo(greenFile));
            CHECK(QFileInfo(channels[1].clips[0].file) == QFileInfo(greenFile));
            CHECK(QFileInfo(channels[0].clips[1].file) == QFileInfo(red));
            CHECK(session.unsaved());  // the composition now refers to something else
            {
                QMutexLocker support(&widget.renderMutex());
                CHECK_FALSE(renderer->chainChanged());  // the chain counts as saved
            }
            // the new file carries the changed chain, the original the old one
            ChainNode loaded;
            QStringList report;
            REQUIRE(loadChainFromFile(greenFile, loaded, &report));
            REQUIRE(loaded.children.size() == 1);
            CHECK(std::get<ClearParams>(loaded.children[0].params).color == 0x00FF00);
            REQUIRE(loadChainFromFile(red, loaded, &report));
            CHECK(std::get<ClearParams>(loaded.children[0].params).color == 0xFF0000);

            // Effect Chain is still attached to the same renderer — nothing was reported anew
            for (int i = 0; i < 12; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            CHECK(session.slur() == Session::Slur::Clip);
            CHECK(session.boundRenderer() == renderer);
            CHECK(reported == messages);
            CHECK(session.otherClipsWithFile().size() == 1);  // now: the clip in CH2
            // in the image: CH1 green, above it CH2 — green too, loaded anew from the new file
            CHECK(imageNow() == QColor(0, 255, 0));
            // at the position of the second CH1 clip the original still runs
            session.jumpTo(25000);
            CHECK(imageNow() == kRed);
            session.unload();
        }

        SUBCASE("Open by hand: plays at once — or holds at the start (setting)")
        {
            CHECK_FALSE(Session::openHolds());
            REQUIRE(session.openFile(longLength));
            CHECK(session.on());
            CHECK(session.running());

            Session::setOpenHolds(true);
            REQUIRE(session.openFile(longLength));
            CHECK(session.on());
            CHECK_FALSE(session.running());
            CHECK(session.positionMs() == 0);
            CHECK(imageNow() == kRed);

            // no composition: everything stays as it was
            CHECK_FALSE(session.openFile(red));
            CHECK(session.on());
            CHECK(session.file() == QFileInfo(longLength).absoluteFilePath());
        }

        SUBCASE("the end: hold; to the start; Composer off — and the loop")
        {
            CHECK(Session::atEnd() == AtEnd::Hold);
            REQUIRE(session.openFile(brief));
            REQUIRE(wait([&] { return !session.running(); }));
            CHECK(session.on());
            CHECK(session.positionMs() == 300);
            REQUIRE(captureFrame());
            CHECK(session.on());  // stays on
            session.play();     // at the end: from the start
            CHECK(session.running());
            CHECK(session.positionMs() < 300);

            Session::setAtEnd(AtEnd::ToStart);
            CHECK(Session::atEnd() == AtEnd::ToStart);
            REQUIRE(wait([&] { return !session.running() && session.positionMs() == 0; }));
            CHECK(session.on());

            Session::setAtEnd(AtEnd::ComposerOff);
            session.play();
            REQUIRE(wait([&] { return !session.on(); }));
            CHECK(session.loaded());  // the composition stays in the panel
            CHECK(session.positionMs() == 0);
            CHECK(imageNow() != kRed);

            // Loop: continues across the end, even with "Composer off"
            session.setLoop(true);
            CHECK(QSettings().value(QStringLiteral("composer/loop")).toBool());
            session.play();
            QElapsedTimer clock;
            clock.start();
            REQUIRE(wait([&] { return clock.elapsed() > 800; }));
            CHECK(session.on());
            CHECK(session.running());
            CHECK(session.positionMs() < 300);
            // Loop off while running: stops at the end again — here: Composer off
            session.setLoop(false);
            REQUIRE(wait([&] { return !session.on(); }));
        }

        SUBCASE("the restart: without Resume into the panel with Composer off — with Resume the status from quitting")
        {
            CHECK_FALSE(Session::resumeOn());
            CHECK_FALSE(session.redo());  // there never was one

            REQUIRE(session.openFile(longLength));
            session.jumpTo(25000);
            session.saveState();  // as with aboutToQuit
            session.unload();       // "restarted"

            // Resume off: the composition is in the panel, the chain runs
            REQUIRE(session.redo());
            CHECK(session.loaded());
            CHECK(session.file() == QFileInfo(longLength).absoluteFilePath());
            CHECK_FALSE(session.on());
            CHECK(session.positionMs() == 0);
            CHECK(imageNow() != kRed);

            // Resume on: if it was running, it continues from the position
            Session::setResume(true);
            session.unload();
            REQUIRE(session.redo());
            CHECK(session.on());
            CHECK(session.running());
            CHECK(session.positionMs() >= 25000);
            CHECK(session.positionMs() < 40000);
            CHECK(imageNow() == kRed);

            // quit while paused: at the position, paused
            session.pause();
            session.jumpTo(12000);
            session.saveState();
            session.unload();
            REQUIRE(session.redo());
            CHECK(session.on());
            CHECK_FALSE(session.running());
            CHECK(session.positionMs() == 12000);

            // quit with the Composer off: loaded, off, the position remembered
            session.setOn(false);
            session.saveState();
            session.unload();
            REQUIRE(session.redo());
            CHECK_FALSE(session.on());
            CHECK(session.positionMs() == 12000);

            // quit without a composition: the earlier status does not remain
            session.unload();
            session.saveState();
            CHECK_FALSE(session.redo());

            // the path of the start (seam N4) via the facade
            REQUIRE(session.openFile(longLength));
            session.saveState();
            session.unload();
            CHECK(restoreComposition(widget));
            CHECK(isCompositionRunning(widget));
        }
    }
}
