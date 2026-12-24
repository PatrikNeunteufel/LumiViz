/**
 ****************************************************************************************
 * @file   test_ComposerSeamAudio.cpp
 * @brief  Composer, stage C5 / C5b: the seams to the player — N7b access, N5 transport and
 *         display, N13, N15 — and the session that leads the audio
 *         (docs/ui/Composer_Konzept.md §12.2)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * - **The real `AudioPlayer`** with a fake audio engine: without a
 *   playlist (`setPlaylist(nullptr)`) nothing plays on at the end of a title — the
 *   evidence that the playlist can rest without a seam. (The case for the seam
 *   N7a, level in the player, was dropped with the seam in S98.)
 * - **The session** with a fake player and a fake audio engine in the services of the
 *   window (seam N7b): it takes over the audio (C5b: the songs run in the mixer
 *   of the engine, the clock leads, the player is silent), reports the running song,
 *   and the commands of the player panel (seam N5) control the whole Composer.
 *
 * The last case opens a real window (like the other Composer tests
 * with a facade); without a visible window it skips itself.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
 ****************************************************************************************
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "TestWindow.hpp"
#include "UI/panels/PlayerPanel.hpp"
#include "UI/panels/TagViewPanel.hpp"
#include "UI/widgets/VisualizerWidget.hpp"
#include "audio/AudioEvents.hpp"
#include "audio/AudioPlayer.hpp"
#include "audio/Playlist.hpp"
#include "composer/AppConnection.hpp"
#include "composer/Editing.hpp"
#include "composer/Composition.hpp"
#include "composer/Session.hpp"
#include "services/EventBus.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QTemporaryDir>
#include <QThread>

#include <cstdlib>
#include <functional>
#include <memory>

using namespace lumi::multieffect;
using namespace lumi::composer;
using fake::FakeEngine;
using fake::FakeMixEngine;
using fake::FakePlayer;

namespace
{

const QString kOne = QStringLiteral("C:/musik/eins.mp3");
const QString kTwo = QStringLiteral("C:/musik/zwei.mp3");
const QString kPlaylistFile = QStringLiteral("C:/musik/aus_der_playlist.mp3");

/// Own QSettings area for the duration of the test, empty afterwards.
struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("ComposerSeamAudio"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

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

TEST_SUITE("ComposerSeamAudio")
{
    TEST_CASE("The playlist rests without the seam: without a playlist the real player plays nothing more at the end of the title")
    {
        // the playlist only takes files that exist — empty ones suffice, playing is faked
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString kOne = dir.filePath(QStringLiteral("eins.mp3"));
        const QString kTwo = dir.filePath(QStringLiteral("zwei.mp3"));
        for (const QString& filePath : {kOne, kTwo})
        {
            QFile f(filePath);
            REQUIRE(f.open(QIODevice::WriteOnly));
        }
        EventBus bus;
        FakeEngine engine;
        engine.lengths = {{kOne, 60000}, {kTwo, 60000}};
        AudioPlayer player(engine, bus);
        Playlist list(bus);
        list.addTrack(kOne);
        list.addTrack(kTwo);
        REQUIRE(list.count() == 2);
        player.setPlaylist(&list);

        // as always: at the end of the first song the second one plays
        REQUIRE(player.playIndex(0));
        REQUIRE(player.isPlaying());
        engine.finish(engine.last());
        player.update();
        CHECK(player.currentTrack().filePath == kTwo);
        CHECK(player.isPlaying());
        CHECK(engine.opened.size() == 2);

        // detached: at the end the player stops, nothing is loaded
        player.setPlaylist(nullptr);
        CHECK(player.playlist() == nullptr);
        engine.finish(engine.last());
        player.update();
        CHECK_FALSE(player.isPlaying());
        CHECK(player.isStopped());
        CHECK(player.currentTrack().filePath == kTwo);
        CHECK(engine.opened.size() == 2);
        // and neither Next, Previous nor a double-click in the list do anything
        CHECK_FALSE(player.next());
        CHECK_FALSE(player.previous());
        CHECK_FALSE(player.playIndex(0));
        CHECK(engine.opened.size() == 2);
        // meanwhile the Composer can load and play the player itself
        REQUIRE(player.load(kOne));
        player.seek(5000);
        player.play();
        CHECK(player.isPlaying());
        CHECK(player.positionMs() == 5000);

        // attached again: as before
        player.setPlaylist(&list);
        CHECK(player.playIndex(1));
        CHECK(player.currentTrack().filePath == kTwo);
    }

    TEST_CASE("Seam N17: the level of the real player — a second factor beside the volume (mute for announcements)")
    {
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString kOne = dir.filePath(QStringLiteral("eins.mp3"));
        const QString kTwo = dir.filePath(QStringLiteral("zwei.mp3"));
        for (const QString& filePath : {kOne, kTwo})
        {
            QFile f(filePath);
            REQUIRE(f.open(QIODevice::WriteOnly));
        }
        EventBus bus;
        FakeEngine engine;
        engine.lengths = {{kOne, 60000}, {kTwo, 60000}};
        AudioPlayer player(engine, bus);
        int volumeReported = 0;
        bus.subscribe<VolumeChangedEvent>([&](const VolumeChangedEvent&) { ++volumeReported; });

        // Default 1: the volume goes to the engine as always
        CHECK(player.level() == doctest::Approx(1.0f));
        player.setVolume(0.8f);
        REQUIRE(player.load(kOne));
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.8f));
        const int reported = volumeReported;

        // the level: what is heard is volume times level — the control stays, no event
        player.setLevel(0.25f);
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.2f));
        CHECK(player.volume() == doctest::Approx(0.8f));
        CHECK(volumeReported == reported);
        // change the volume while it is lowered: both together
        player.setVolume(0.4f);
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.1f));
        // the hard mute wins — and gives back the lowered state when lifted
        player.setMuted(true);
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.0f));
        player.setLevel(0.5f);  // in hard mute: nothing to be heard, but it is remembered
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.0f));
        player.setMuted(false);
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.2f));
        // a newly loaded title starts with the level in effect
        REQUIRE(player.load(kTwo));
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.2f));
        // clamped
        player.setLevel(7.0f);
        CHECK(player.level() == doctest::Approx(1.0f));
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.4f));
    }

    TEST_CASE("C5b Session: the audio channels in the mixer — access (N7b); the clock leads; current song; transport (N5)")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        // an image clip over everything, below it two songs: one 0–60 s, two 70–90 s
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        ClearParams cp;
        cp.color = 0x00FF00;
        clear.params = cp;
        root.children.push_back(std::move(clear));
        const QString preset = dir.filePath(QStringLiteral("Gruen.lvfx"));
        REQUIRE(saveChainToFile(root, preset));
        Composition k = newComposition();
        REQUIRE(insertClip(k, 0, preset, 0, 90000) == 0);
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertSong(k, 1, kOne, 0, 60000) == 0);
        k.channels[1].clips[0].setFades(2000, 0);
        REQUIRE(insertSong(k, 1, kTwo, 70000, 20000) == 1);
        const QString file = dir.filePath(QStringLiteral("mitTon.lvcomp"));
        REQUIRE(saveComposition(k, file));

        ServiceContainer services;
        services.registerSingleton<IEventBus>([](ServiceContainer&) { return std::make_unique<EventBus>(); });
        services.registerSingleton<IAudioPlayer>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new FakePlayer); });
        services.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeMixEngine); });
        IEventBus* bus = services.tryResolve<IEventBus>();
        auto* player = dynamic_cast<FakePlayer*>(services.tryResolve<IAudioPlayer>());
        auto* engine = dynamic_cast<FakeMixEngine*>(services.tryResolve<IAudioEngine>());
        REQUIRE(bus != nullptr);
        REQUIRE(player != nullptr);
        REQUIRE(engine != nullptr);
        engine->lengths = {{kOne, 300000}, {kTwo, 300000}};
        player->lengths = {{kPlaylistFile, 300000}};
        int slot = 0;  // never used, only passed on: any address will do as a playlist
        auto* list = reinterpret_cast<IPlaylist*>(&slot);
        player->setPlaylist(list);
        // the running song as karaoke, Tag View and Audio Browser learn of it
        QString reported;
        const auto subscription =
            bus->subscribeScoped<TrackChangedEvent>([&](const TrackChangedEvent& e) { reported = e.track.filePath; });
        // ... and position and "running" as the player panel learns of them
        int positionReported = -1;
        int durationReported = 0;
        PlaybackState state = PlaybackState::Stopped;
        const auto positionSubscription = bus->subscribeScoped<PlaybackPositionEvent>([&](const PlaybackPositionEvent& e) {
            positionReported = e.positionMs;
            durationReported = e.durationMs;
        });
        const auto stateSubscription =
            bus->subscribeScoped<PlaybackStateEvent>([&](const PlaybackStateEvent& e) { state = e.state; });
        const auto source = [&](const QString& file) -> const FakeEngine::Stream* {
            const AudioStreamHandle h = engine->source(file);
            return h != INVALID_STREAM ? &engine->stream(h) : nullptr;
        };

        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        if (!widget.hasVisualizer() || !wait([&] { return widget.isVisible(); }))
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }
        // N7b: the window hands out the services it received
        CHECK(&widget.serviceContainer() == &services);

        Session& session = Session::forWidget(widget);
        REQUIRE(session.load(file));
        // loaded is not on: the player belongs to the playlist, commands go to it
        CHECK_FALSE(session.leadsAudio());
        CHECK(Session::leadingSession() == nullptr);
        CHECK(player->playlist() == list);
        CHECK_FALSE(transport(TransportCommandEvent::Action::PlayPause));
        CHECK(lumi::composer::audioMixer() == INVALID_STREAM);  // N13: the stream of the player as always
        // the playlist is currently playing a title
        REQUIRE(player->load(kPlaylistFile));
        player->play();

        // Composer on: the session takes over the audio — a mixer is created, the
        // player is silent, the playlist rests
        session.setAn(true);
        REQUIRE(session.an());
        REQUIRE(wait([&] { return session.leadsAudio(); }));
        CHECK(Session::leadingSession() == &session);
        CHECK(player->playlist() == nullptr);
        CHECK(player->isPaused());
        CHECK(session.audioMixer() == engine->mixer);
        CHECK(session.audioMixer() != INVALID_STREAM);
        // Seam N13: spectrum and waveform now take their stream from there
        CHECK(lumi::composer::audioMixer() == engine->mixer);

        // Play: the first song runs as a source in the mixer and is reported as the running song
        // (the source is ready while the clock is still stopped — it is only heard once the mixer plays)
        session.play();
        REQUIRE(wait([&] { return source(kOne) != nullptr && !source(kOne)->holds; }));
        REQUIRE(wait([&] { return engine->stream(engine->mixer).isPlaying; }));
        REQUIRE(wait([&] { return reported == kOne; }));
        // the clock leads: the fake engine does not advance — the clock runs anyway,
        // and the source is repositioned to follow it
        QThread::msleep(700);
        QCoreApplication::processEvents();
        CHECK(session.running());
        CHECK(session.positionMs() > 500);
        REQUIRE(wait([&] { return source(kOne)->pos > 400; }));
        // the player stays as it is: it does not play and loads nothing
        CHECK(player->isPaused());
        CHECK(player->currentTrack().filePath == kPlaylistFile);
        // the level of the clip is the volume of the source: full after the fade-in ...
        session.jumpTo(30000);
        REQUIRE(wait([&] { return std::abs(source(kOne)->volume - 1.0f) < 0.01f; }));
        CHECK(std::abs(source(kOne)->pos - 30000) < 700);
        // ... and a jump in the Composer sets the source: into the middle of the fade-in
        // (the clock is running — the source lands a few milliseconds after the second)
        session.jumpTo(1000);
        REQUIRE(wait([&] { return std::abs(source(kOne)->pos - 1000) < 150; }));
        REQUIRE(wait([&] { return std::abs(source(kOne)->volume - 0.5f) < 0.05f; }));
        // position in the song and "running" go over the bus, as with the player
        REQUIRE(wait([&] { return state == PlaybackState::Playing; }));
        REQUIRE(wait([&] { return positionReported >= 1000 && positionReported < 3000; }));
        CHECK(durationReported == 300000);
        // if the player plays after all (someone started it), the next tick pauses it —
        // and the running song of the composition is reported once more
        reported.clear();
        player->play();
        REQUIRE(wait([&] { return player->isPaused() && reported == kOne; }));

        // --- seam N5, display: the player panel shows the running song as "Composer - <song>"
        PlayerPanel panel(services);
        const auto title = [&]() -> QString {
            for (const QLabel* l : panel.findChildren<QLabel*>())
                if (l->text().startsWith(QStringLiteral("Composer - "))) return l->text();
            return {};
        };
        const auto loopButton = [&]() -> QPushButton* {
            for (QPushButton* b : panel.findChildren<QPushButton*>())
                if (b->toolTip().startsWith(QStringLiteral("Repeat current track")) ||
                    b->toolTip().contains(QStringLiteral("Composer panel")))
                    return b;
            return nullptr;
        };
        QSlider* beam = nullptr;
        for (QSlider* s : panel.findChildren<QSlider*>())
            if (s->maximum() == 1000) beam = s;
        REQUIRE(beam != nullptr);
        // the panel only becomes visible now: it takes the status from the Composer, not from the player
        panel.show();
        QCoreApplication::processEvents();
        CHECK(title() == QStringLiteral("Composer - eins"));
        REQUIRE(loopButton() != nullptr);
        CHECK_FALSE(loopButton()->isEnabled());  // the loop is in the Composer panel
        REQUIRE(wait([&] { return beam->value() > 0; }));  // the bar runs with the song
        // --- seam N15 (finding Patrik S98): Tag View too shows the running song of the
        //     composition when it becomes visible — not the title of the paused player
        {
            TagViewPanel tagView(services);
            tagView.show();
            QCoreApplication::processEvents();
            QStringList texts;
            for (const QLabel* l : tagView.findChildren<QLabel*>()) texts << l->text();
            CHECK(texts.contains(QStringLiteral("eins")));                                       // Title
            CHECK(texts.contains(QDir::toNativeSeparators(kOne)));                              // File
            CHECK_FALSE(texts.contains(QDir::toNativeSeparators(kPlaylistFile)));
        }
        // a click into the bar at one tenth of the song (30 s): the composition jumps there
        beam->setValue(100);
        Q_EMIT beam->sliderReleased();
        REQUIRE(wait([&] { return std::llabs(session.positionMs() - 30000) < 300; }));
        REQUIRE(wait([&] { return std::abs(source(kOne)->pos - 30000) < 700; }));
        CHECK(player->isPaused());  // the player was not moved for that
        CHECK(player->positionMs() == 0);

        // --- seam N5, transport: the commands of the player panel control the whole Composer
        player->log.clear();
        const auto command = [&](TransportCommandEvent::Action a) { bus->publish(TransportCommandEvent{a}); };
        command(TransportCommandEvent::Action::PlayPause);
        CHECK_FALSE(session.running());
        REQUIRE(wait([&] { return !engine->stream(engine->mixer).isPlaying; }));
        REQUIRE(wait([&] { return state == PlaybackState::Paused; }));
        command(TransportCommandEvent::Action::PlayPause);
        CHECK(session.running());
        REQUIRE(wait([&] { return engine->stream(engine->mixer).isPlaying; }));
        REQUIRE(wait([&] { return state == PlaybackState::Playing; }));
        // a gap (60–70 s): the composition runs, no song — the song shown last
        // stays, the bar stands still, and "running" stays (the Play button shows Pause)
        session.jumpTo(63000);
        REQUIRE(wait([&] { return source(kOne) == nullptr; }));
        QCoreApplication::processEvents();
        const int held = positionReported;
        QThread::msleep(300);
        QCoreApplication::processEvents();
        CHECK(positionReported == held);
        CHECK(state == PlaybackState::Playing);
        CHECK(title() == QStringLiteral("Composer - eins"));
        CHECK(session.running());
        session.jumpTo(1000);
        REQUIRE(wait([&] { return source(kOne) != nullptr; }));
        // Next: to the start of the second song
        command(TransportCommandEvent::Action::Next);
        REQUIRE(wait([&] { return reported == kTwo && source(kTwo) != nullptr && !source(kTwo)->holds; }));
        CHECK(std::llabs(session.positionMs() - 70000) < 150);
        CHECK(source(kOne) == nullptr);  // the first song is out of the mixer
        CHECK(title() == QStringLiteral("Composer - zwei"));
        // Previous in the first seconds of a song: to the song before
        command(TransportCommandEvent::Action::Previous);
        REQUIRE(wait([&] { return reported == kOne; }));
        CHECK(session.positionMs() < 150);
        // Stop: the composition stops at the start
        command(TransportCommandEvent::Action::Next);
        REQUIRE(wait([&] { return reported == kTwo; }));
        command(TransportCommandEvent::Action::Stop);
        CHECK_FALSE(session.running());
        CHECK(session.positionMs() == 0);
        REQUIRE(wait([&] { return !engine->stream(engine->mixer).isPlaying; }));
        // none of these commands went past the Composer to the player
        CHECK(player->number(QStringLiteral("toggle")) == 0);
        CHECK(player->number(QStringLiteral("stop")) == 0);
        CHECK(player->number(QStringLiteral("next")) == 0);
        CHECK(player->number(QStringLiteral("previous")) == 0);
        // Volume and mute stay with the player
        command(TransportCommandEvent::Action::ToggleMute);
        command(TransportCommandEvent::Action::VolumeUp);
        CHECK(player->number(QStringLiteral("mute")) == 1);
        CHECK(player->number(QStringLiteral("volume")) == 1);

        // the audio channel off: the session releases the audio — the mixer goes,
        // and the title of the player counts as the running song again
        const AudioStreamHandle firstMixer = engine->mixer;
        Composition muted = session.composition();
        muted.channels[1].an = false;
        session.applyComposition(muted);
        REQUIRE(wait([&] { return !session.leadsAudio(); }));
        CHECK(player->playlist() == list);
        CHECK(engine->stream(firstMixer).free);
        CHECK(engine->sourceCount() == 0);
        CHECK(session.audioMixer() == INVALID_STREAM);
        CHECK(reported == kPlaylistFile);
        // the panel shows the title of the player again, without a prefix, and the Loop button works again
        CHECK(title().isEmpty());
        CHECK(loopButton()->isEnabled());
        // the player was playing when the Composer took over: it continues by itself
        // (setting "Player resumes…", default on — Patrik's request S98)
        CHECK(player->isPlaying());
        CHECK(state == PlaybackState::Playing);
        muted.channels[1].an = true;
        session.applyComposition(muted);
        REQUIRE(wait([&] { return session.leadsAudio(); }));
        CHECK(engine->mixer != firstMixer);

        // Composer off, this time with the setting off: the player belongs to the playlist again and
        // stays paused, and the commands go to it as always
        CHECK(player->isPaused());  // the Composer has paused it again
        Session::setPlayerResumesPlaying(false);
        session.jumpTo(1000);
        REQUIRE(wait([&] { return reported == kOne; }));
        CHECK(title() == QStringLiteral("Composer - eins"));
        CHECK_FALSE(loopButton()->isEnabled());
        session.setAn(false);
        CHECK(title().isEmpty());
        CHECK(loopButton()->isEnabled());
        CHECK_FALSE(session.leadsAudio());
        CHECK(Session::leadingSession() == nullptr);
        CHECK(player->playlist() == list);
        CHECK(player->isPaused());
        CHECK(reported == kPlaylistFile);
        CHECK(engine->sourceCount() == 0);
        CHECK(lumi::composer::audioMixer() == INVALID_STREAM);  // N13: the stream of the player again
        player->log.clear();
        command(TransportCommandEvent::Action::PlayPause);
        command(TransportCommandEvent::Action::Next);
        CHECK(player->number(QStringLiteral("toggle")) == 1);
        CHECK(player->number(QStringLiteral("next")) == 1);

        // --- Composer on continues if the composition was running when switched off
        //     (setting "Composition continues…", default on — Patrik's request S98)
        session.play();
        REQUIRE(wait([&] { return session.running(); }));
        session.setAn(false);
        session.setAn(true);
        CHECK(session.running());
        // if it was stopped when switched off, it stays stopped afterwards
        session.pause();
        REQUIRE(wait([&] { return !session.running(); }));
        session.setAn(false);
        session.setAn(true);
        CHECK_FALSE(session.running());
        // with the setting off, Composer on waits at the remembered position
        Session::setResumesWhenSwitchedOn(false);
        session.play();
        REQUIRE(wait([&] { return session.running(); }));
        session.setAn(false);
        session.setAn(true);
        CHECK_FALSE(session.running());
        session.setAn(false);
    }

    // The gap from S98, closed in S99 (decision Patrik: a): the player
    // has NO title, the Composer leads the audio and is switched off. The
    // session reports an empty song change, and the player panel goes into
    // its idle state (seam N5, display — the fifth position). Counted before
    // building it: no song change, both panels kept showing the last song.
    TEST_CASE("C5b Session: Composer off without a title in the player — empty song change and the panels at rest")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        ChainNode root;
        root.params = ListParams{};
        const QString preset = dir.filePath(QStringLiteral("Leer.lvfx"));
        REQUIRE(saveChainToFile(root, preset));
        Composition k = newComposition();
        REQUIRE(insertClip(k, 0, preset, 0, 90000) == 0);
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertSong(k, 1, kOne, 0, 60000) == 0);
        const QString file = dir.filePath(QStringLiteral("mitTon.lvcomp"));
        REQUIRE(saveComposition(k, file));

        ServiceContainer services;
        services.registerSingleton<IEventBus>([](ServiceContainer&) { return std::make_unique<EventBus>(); });
        services.registerSingleton<IAudioPlayer>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new FakePlayer); });
        services.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeMixEngine); });
        IEventBus* bus = services.tryResolve<IEventBus>();
        auto* player = dynamic_cast<FakePlayer*>(services.tryResolve<IAudioPlayer>());
        auto* engine = dynamic_cast<FakeMixEngine*>(services.tryResolve<IAudioEngine>());
        REQUIRE(bus != nullptr);
        REQUIRE(player != nullptr);
        REQUIRE(engine != nullptr);
        engine->lengths = {{kOne, 300000}};
        REQUIRE_FALSE(player->hasTrack());  // the player has nothing loaded

        int songChanges = 0;
        QString reported;
        const auto subscription = bus->subscribeScoped<TrackChangedEvent>([&](const TrackChangedEvent& e) {
            ++songChanges;
            reported = e.track.filePath;
        });

        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        if (!widget.hasVisualizer() || !wait([&] { return widget.isVisible(); }))
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }

        const auto texts = [](const QWidget& w) {
            QStringList all;
            for (const QLabel* l : w.findChildren<QLabel*>()) all << l->text();
            return all;
        };
        PlayerPanel panel(services);
        TagViewPanel tagView(services);
        panel.show();
        tagView.show();
        QCoreApplication::processEvents();
        // before the Composer: both panels in the idle state
        CHECK(texts(panel).contains(QStringLiteral("No track loaded")));
        CHECK(texts(tagView).contains(QStringLiteral("No track loaded")));

        Session& session = Session::forWidget(widget);
        REQUIRE(session.load(file));
        session.setAn(true);
        REQUIRE(wait([&] { return session.leadsAudio(); }));
        session.play();
        REQUIRE(wait([&] { return reported == kOne; }));
        QCoreApplication::processEvents();
        CHECK(texts(panel).contains(QStringLiteral("Composer - eins")));
        CHECK(texts(tagView).contains(QDir::toNativeSeparators(kOne)));
        const int previous = songChanges;

        session.setAn(false);
        QCoreApplication::processEvents();
        REQUIRE_FALSE(session.leadsAudio());
        const QStringList imPlayer = texts(panel);
        const QStringList imTagView = texts(tagView);
        // exactly one song change, and it is empty
        CHECK(songChanges == previous + 1);
        CHECK(reported.isEmpty());
        // the player panel: idle state, no prefix, no "Unknown Title"
        CHECK(imPlayer.contains(QStringLiteral("No track loaded")));
        CHECK(imPlayer.contains(QStringLiteral("00:00 / 00:00")));
        CHECK_FALSE(imPlayer.contains(QStringLiteral("Composer - eins")));
        CHECK_FALSE(imPlayer.contains(QStringLiteral("Unknown Title")));
        CHECK_FALSE(imPlayer.contains(QStringLiteral("Unknown Artist")));
        for (const QSlider* s : panel.findChildren<QSlider*>())
            if (s->maximum() == 1000) CHECK(s->value() == 0);
        // Tag View: no title any more
        CHECK(imTagView.contains(QStringLiteral("No track loaded")));
        CHECK_FALSE(imTagView.contains(QDir::toNativeSeparators(kOne)));

        // Composer on without a song having been reported (the clock is after the
        // last song), and off again: no second empty song change
        session.pause();
        session.jumpTo(80000);
        session.setAn(true);
        REQUIRE(wait([&] { return session.leadsAudio(); }));
        QCoreApplication::processEvents();
        const int between = songChanges;
        if (reported.isEmpty())
        {
            session.setAn(false);
            QCoreApplication::processEvents();
            CHECK(songChanges == between);
        }
        else
        {
            session.setAn(false);
        }

        // Sichttest S99, A2: the player panel is not visible (another
        // tab lies in front of it) while the Composer is switched off — without
        // a subscription it misses the empty song change. When it becomes visible it must not
        // keep showing the last song of the composition.
        QCoreApplication::processEvents();
        reported.clear();
        session.jumpTo(0);
        session.setAn(true);
        REQUIRE(wait([&] { return session.leadsAudio(); }));
        session.play();
        REQUIRE(wait([&] { return reported == kOne; }));
        QCoreApplication::processEvents();
        REQUIRE(texts(panel).contains(QStringLiteral("Composer - eins")));
        panel.hide();
        QCoreApplication::processEvents();
        session.setAn(false);
        QCoreApplication::processEvents();
        REQUIRE_FALSE(session.leadsAudio());
        CHECK(reported.isEmpty());  // the empty song change came — just not at the panel
        panel.show();
        QCoreApplication::processEvents();
        const QStringList afterFadeIn = texts(panel);
        CHECK(afterFadeIn.contains(QStringLiteral("No track loaded")));
        CHECK(afterFadeIn.contains(QStringLiteral("00:00 / 00:00")));
        CHECK_FALSE(afterFadeIn.contains(QStringLiteral("Composer - eins")));
        for (const QSlider* s : panel.findChildren<QSlider*>())
            if (s->maximum() == 1000) CHECK(s->value() == 0);
    }

    TEST_CASE("S130 C1 c: the player panel shows a clip that is switched off with (off) — Tag View and position stay with the song")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        ChainNode root;
        root.params = ListParams{};
        const QString preset = dir.filePath(QStringLiteral("Leer.lvfx"));
        REQUIRE(saveChainToFile(root, preset));
        // A1: one 0–20 s · A2: two 20–40 s, switched off · then a gap until 60 s
        Composition k = newComposition();
        REQUIRE(insertClip(k, 0, preset, 0, 60000) == 0);
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertSong(k, 1, kOne, 0, 20000) == 0);
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 2);
        REQUIRE(insertSong(k, 2, kTwo, 20000, 20000) == 0);
        k.channels[2].clips[0].an = false;
        const QString file = dir.filePath(QStringLiteral("aus.lvcomp"));
        REQUIRE(saveComposition(k, file));

        ServiceContainer services;
        services.registerSingleton<IEventBus>([](ServiceContainer&) { return std::make_unique<EventBus>(); });
        services.registerSingleton<IAudioPlayer>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new FakePlayer); });
        services.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeMixEngine); });
        IEventBus* bus = services.tryResolve<IEventBus>();
        auto* engine = dynamic_cast<FakeMixEngine*>(services.tryResolve<IAudioEngine>());
        REQUIRE(bus != nullptr);
        REQUIRE(engine != nullptr);
        engine->lengths = {{kOne, 300000}, {kTwo, 300000}};
        // what karaoke, Tag View and the visuals learn
        QString reported;
        int positionReported = -1;
        const auto subscription =
            bus->subscribeScoped<TrackChangedEvent>([&](const TrackChangedEvent& e) { reported = e.track.filePath; });
        const auto positionSubscription = bus->subscribeScoped<PlaybackPositionEvent>(
            [&](const PlaybackPositionEvent& e) { positionReported = e.positionMs; });

        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        if (!widget.hasVisualizer() || !wait([&] { return widget.isVisible(); }))
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }
        PlayerPanel panel(services);
        testwindow::placeWindow(panel);
        panel.show();
        const auto title = [&]() -> QString {
            for (const QLabel* l : panel.findChildren<QLabel*>())
                if (l->text().startsWith(QStringLiteral("Composer - "))) return l->text();
            return {};
        };
        QSlider* beam = nullptr;
        for (QSlider* s : panel.findChildren<QSlider*>())
            if (s->maximum() == 1000) beam = s;
        REQUIRE(beam != nullptr);

        Session& session = Session::forWidget(widget);
        REQUIRE(session.load(file));
        session.setAn(true);
        REQUIRE(wait([&] { return session.leadsAudio(); }));
        session.jumpTo(5000);
        session.play();
        REQUIRE(wait([&] { return title() == QStringLiteral("Composer - eins"); }));
        REQUIRE(wait([&] { return positionReported >= 5000; }));

        // in the switched-off clip: the panel names it with (off), the bar runs through it
        session.jumpTo(25000);
        REQUIRE(wait([&] { return title() == QStringLiteral("Composer - zwei (off)"); }));
        REQUIRE(wait([&] { return beam->value() >= 16; }));  // 5 s of 300 s
        const int barBefore = beam->value();
        QThread::msleep(400);
        REQUIRE(wait([&] { return beam->value() > barBefore; }));
        // none of this went to karaoke, Tag View or the position of the visuals
        CHECK(reported == kOne);
        CHECK(positionReported < 20000);
        CHECK(engine->source(kTwo) == INVALID_STREAM);  // it does not sound
        // a panel that only becomes visible now shows it as well
        panel.hide();
        QCoreApplication::processEvents();
        panel.show();
        QCoreApplication::processEvents();
        CHECK(title() == QStringLiteral("Composer - zwei (off)"));
        // a click into the bar jumps within it: one hundredth (3 s in the song) = 23 s
        beam->setValue(10);
        Q_EMIT beam->sliderReleased();
        REQUIRE(wait([&] { return std::llabs(session.positionMs() - 23000) < 300; }));

        // in the gap after it: the last played song again, as in every gap (S98)
        session.jumpTo(45000);
        REQUIRE(wait([&] { return title() == QStringLiteral("Composer - eins"); }));
        CHECK(reported == kOne);
        // and back into the played song
        session.jumpTo(25000);
        REQUIRE(wait([&] { return title() == QStringLiteral("Composer - zwei (off)"); }));
        session.jumpTo(2000);
        REQUIRE(wait([&] { return title() == QStringLiteral("Composer - eins"); }));
        REQUIRE(wait([&] { return positionReported >= 2000 && positionReported < 4000; }));

        // Composer off during the switched-off clip: the panel does not fall back to it
        session.jumpTo(25000);
        REQUIRE(wait([&] { return title() == QStringLiteral("Composer - zwei (off)"); }));
        session.setAn(false);
        QCoreApplication::processEvents();
        CHECK(title().isEmpty());
    }
}
