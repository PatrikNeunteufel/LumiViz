/**
 ****************************************************************************************
 * @file   test_ComposerNahtTon.cpp
 * @brief  Composer, Stufe C5 / C5b: die Naehte zum Player — N7b Zugang, N5 Transport und
 *         Anzeige, N13, N15 — und die Sitzung, die den Ton fuehrt
 *         (docs/ui/Composer_Konzept.md §12.2)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * - **Der echte `AudioPlayer`** mit einer Audio-Engine aus Pappe: ohne
 *   Playlist (`setPlaylist(nullptr)`) spielt am Titelende nichts weiter — der
 *   Beleg dafuer, dass die Playlist ohne Naht ruhen kann. (Der Fall zur Naht
 *   N7a, Pegel im Player, ist mit der Naht in S98 entfallen.)
 * - **Die Sitzung** mit Player und Audio-Engine aus Pappe in den Diensten des
 *   Fensters (Naht N7b): sie uebernimmt den Ton (C5b: die Songs laufen im Mixer
 *   der Engine, die Uhr fuehrt, der Player schweigt), meldet den laufenden Song,
 *   und die Befehle des Player-Panels (Naht N5) steuern den ganzen Composer.
 *
 * Der letzte Fall oeffnet ein echtes Fenster (wie die anderen Composer-Tests
 * mit Fassade); ohne sichtbares Fenster ueberspringt er sich.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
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

/// Eigener QSettings-Bereich fuer die Dauer des Tests, danach leer.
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
        // die Playlist nimmt nur Dateien, die es gibt — leere genuegen, gespielt wird aus Pappe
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

        // wie immer: am Ende des ersten Songs spielt der zweite
        REQUIRE(player.playIndex(0));
        REQUIRE(player.isPlaying());
        engine.finish(engine.last());
        player.update();
        CHECK(player.currentTrack().filePath == kTwo);
        CHECK(player.isPlaying());
        CHECK(engine.opened.size() == 2);

        // ausgehaengt: am Ende haelt der Player, nichts wird geladen
        player.setPlaylist(nullptr);
        CHECK(player.playlist() == nullptr);
        engine.finish(engine.last());
        player.update();
        CHECK_FALSE(player.isPlaying());
        CHECK(player.isStopped());
        CHECK(player.currentTrack().filePath == kTwo);
        CHECK(engine.opened.size() == 2);
        // und weder Next, Previous noch ein Doppelklick in der Liste tun etwas
        CHECK_FALSE(player.next());
        CHECK_FALSE(player.previous());
        CHECK_FALSE(player.playIndex(0));
        CHECK(engine.opened.size() == 2);
        // der Composer kann den Player dabei selbst laden und spielen
        REQUIRE(player.load(kOne));
        player.seek(5000);
        player.play();
        CHECK(player.isPlaying());
        CHECK(player.positionMs() == 5000);

        // wieder eingehaengt: wie zuvor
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

        // Vorgabe 1: die Lautstaerke geht an die Engine wie immer
        CHECK(player.level() == doctest::Approx(1.0f));
        player.setVolume(0.8f);
        REQUIRE(player.load(kOne));
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.8f));
        const int reported = volumeReported;

        // der Pegel: zu hoeren ist Lautstaerke mal Pegel — der Regler bleibt, kein Ereignis
        player.setLevel(0.25f);
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.2f));
        CHECK(player.volume() == doctest::Approx(0.8f));
        CHECK(volumeReported == reported);
        // die Lautstaerke aendern, waehrend abgesenkt ist: beides zusammen
        player.setVolume(0.4f);
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.1f));
        // das harte Mute gewinnt — und gibt beim Aufheben den abgesenkten Stand zurueck
        player.setMuted(true);
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.0f));
        player.setLevel(0.5f);  // im harten Mute: nichts zu hoeren, gemerkt wird er
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.0f));
        player.setMuted(false);
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.2f));
        // ein neu geladener Titel beginnt mit dem Pegel, der gilt
        REQUIRE(player.load(kTwo));
        CHECK(engine.getVolume(engine.last()) == doctest::Approx(0.2f));
        // geklemmt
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
        // ein Bild-Clip ueber alles, darunter zwei Songs: eins 0–60 s, zwei 70–90 s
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
        int slot = 0;  // nie benutzt, nur weitergereicht: irgendeine Adresse genuegt als Playlist
        auto* list = reinterpret_cast<IPlaylist*>(&slot);
        player->setPlaylist(list);
        // der laufende Song, wie ihn Karaoke, Tag View und Audio Browser erfahren
        QString reported;
        const auto subscription =
            bus->subscribeScoped<TrackChangedEvent>([&](const TrackChangedEvent& e) { reported = e.track.filePath; });
        // ... und Stelle und „laeuft", wie sie das Player-Panel erfaehrt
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
        // N7b: das Fenster gibt die Dienste heraus, die es bekam
        CHECK(&widget.serviceContainer() == &services);

        Session& session = Session::forWidget(widget);
        REQUIRE(session.load(file));
        // geladen ist nicht an: der Player gehoert der Playlist, Befehle gehen an ihn
        CHECK_FALSE(session.leadsAudio());
        CHECK(Session::leadingSession() == nullptr);
        CHECK(player->playlist() == list);
        CHECK_FALSE(transport(TransportCommandEvent::Action::PlayPause));
        CHECK(lumi::composer::audioMixer() == INVALID_STREAM);  // N13: der Stream des Players wie immer
        // die Playlist spielt gerade einen Titel
        REQUIRE(player->load(kPlaylistFile));
        player->play();

        // Composer on: die Sitzung uebernimmt den Ton — ein Mixer entsteht, der
        // Player schweigt, die Playlist ruht
        session.setAn(true);
        REQUIRE(session.an());
        REQUIRE(wait([&] { return session.leadsAudio(); }));
        CHECK(Session::leadingSession() == &session);
        CHECK(player->playlist() == nullptr);
        CHECK(player->isPaused());
        CHECK(session.audioMixer() == engine->mixer);
        CHECK(session.audioMixer() != INVALID_STREAM);
        // Naht N13: daher nehmen Spektrum und Wellenform jetzt ihren Stream
        CHECK(lumi::composer::audioMixer() == engine->mixer);

        // Play: der erste Song laeuft als Quelle im Mixer und ist als laufender Song gemeldet
        // (die Quelle steht schon bei stehender Uhr bereit — zu hoeren ist sie erst, wenn der Mixer spielt)
        session.play();
        REQUIRE(wait([&] { return source(kOne) != nullptr && !source(kOne)->holds; }));
        REQUIRE(wait([&] { return engine->stream(engine->mixer).isPlaying; }));
        REQUIRE(wait([&] { return reported == kOne; }));
        // die Uhr fuehrt: die Engine aus Pappe rueckt nicht vor — die Uhr laeuft trotzdem,
        // und die Quelle wird ihr nachgesetzt
        QThread::msleep(700);
        QCoreApplication::processEvents();
        CHECK(session.running());
        CHECK(session.positionMs() > 500);
        REQUIRE(wait([&] { return source(kOne)->pos > 400; }));
        // der Player bleibt, wie er ist: er spielt nicht und laedt nichts
        CHECK(player->isPaused());
        CHECK(player->currentTrack().filePath == kPlaylistFile);
        // der Pegel des Clips ist die Lautstaerke der Quelle: nach der Einblendung voll ...
        session.jumpTo(30000);
        REQUIRE(wait([&] { return std::abs(source(kOne)->volume - 1.0f) < 0.01f; }));
        CHECK(std::abs(source(kOne)->pos - 30000) < 700);
        // ... und ein Sprung im Composer setzt die Quelle: mitten in die Einblendung
        // (die Uhr laeuft — die Quelle landet ein paar Millisekunden hinter der Sekunde)
        session.jumpTo(1000);
        REQUIRE(wait([&] { return std::abs(source(kOne)->pos - 1000) < 150; }));
        REQUIRE(wait([&] { return std::abs(source(kOne)->volume - 0.5f) < 0.05f; }));
        // Stelle im Song und „laeuft" gehen ueber den Bus, wie beim Player
        REQUIRE(wait([&] { return state == PlaybackState::Playing; }));
        REQUIRE(wait([&] { return positionReported >= 1000 && positionReported < 3000; }));
        CHECK(durationReported == 300000);
        // spielt der Player doch (jemand hat ihn gestartet), haelt ihn der naechste Takt an —
        // und der laufende Song der Komposition wird noch einmal gemeldet
        reported.clear();
        player->play();
        REQUIRE(wait([&] { return player->isPaused() && reported == kOne; }));

        // --- Naht N5, Anzeige: das Player-Panel zeigt den laufenden Song als „Composer - <Song>"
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
        // das Panel wird erst jetzt sichtbar: es nimmt den Stand vom Composer, nicht vom Player
        panel.show();
        QCoreApplication::processEvents();
        CHECK(title() == QStringLiteral("Composer - eins"));
        REQUIRE(loopButton() != nullptr);
        CHECK_FALSE(loopButton()->isEnabled());  // die Schleife steht im Composer-Panel
        REQUIRE(wait([&] { return beam->value() > 0; }));  // der Balken laeuft mit dem Song
        // --- Naht N15 (Befund Patrik S98): auch Tag View zeigt beim Einblenden den laufenden
        //     Song der Komposition — nicht den Titel des angehaltenen Players
        {
            TagViewPanel tagView(services);
            tagView.show();
            QCoreApplication::processEvents();
            QStringList texts;
            for (const QLabel* l : tagView.findChildren<QLabel*>()) texts << l->text();
            CHECK(texts.contains(QStringLiteral("eins")));                                       // Titel
            CHECK(texts.contains(QDir::toNativeSeparators(kOne)));                              // Datei
            CHECK_FALSE(texts.contains(QDir::toNativeSeparators(kPlaylistFile)));
        }
        // ein Klick in den Balken bei einem Zehntel des Songs (30 s): die Komposition springt dorthin
        beam->setValue(100);
        Q_EMIT beam->sliderReleased();
        REQUIRE(wait([&] { return std::llabs(session.positionMs() - 30000) < 300; }));
        REQUIRE(wait([&] { return std::abs(source(kOne)->pos - 30000) < 700; }));
        CHECK(player->isPaused());  // der Player wurde dafuer nicht bewegt
        CHECK(player->positionMs() == 0);

        // --- Naht N5, Transport: die Befehle des Player-Panels steuern den ganzen Composer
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
        // eine Luecke (60–70 s): die Komposition laeuft, kein Song — der zuletzt gezeigte
        // Song bleibt stehen, der Balken haelt, und „laeuft" bleibt (der Play-Knopf zeigt Pause)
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
        // Next: zum Anfang des zweiten Songs
        command(TransportCommandEvent::Action::Next);
        REQUIRE(wait([&] { return reported == kTwo && source(kTwo) != nullptr && !source(kTwo)->holds; }));
        CHECK(std::llabs(session.positionMs() - 70000) < 150);
        CHECK(source(kOne) == nullptr);  // der erste Song ist aus dem Mixer
        CHECK(title() == QStringLiteral("Composer - zwei"));
        // Previous in den ersten Sekunden eines Songs: zum Song davor
        command(TransportCommandEvent::Action::Previous);
        REQUIRE(wait([&] { return reported == kOne; }));
        CHECK(session.positionMs() < 150);
        // Stop: die Komposition haelt am Anfang
        command(TransportCommandEvent::Action::Next);
        REQUIRE(wait([&] { return reported == kTwo; }));
        command(TransportCommandEvent::Action::Stop);
        CHECK_FALSE(session.running());
        CHECK(session.positionMs() == 0);
        REQUIRE(wait([&] { return !engine->stream(engine->mixer).isPlaying; }));
        // keiner dieser Befehle ging am Composer vorbei an den Player
        CHECK(player->number(QStringLiteral("toggle")) == 0);
        CHECK(player->number(QStringLiteral("stop")) == 0);
        CHECK(player->number(QStringLiteral("next")) == 0);
        CHECK(player->number(QStringLiteral("previous")) == 0);
        // Lautstaerke und Mute bleiben beim Player
        command(TransportCommandEvent::Action::ToggleMute);
        command(TransportCommandEvent::Action::VolumeUp);
        CHECK(player->number(QStringLiteral("mute")) == 1);
        CHECK(player->number(QStringLiteral("volume")) == 1);

        // der Audio-Kanal aus: die Sitzung gibt den Ton frei — der Mixer geht,
        // und der Titel des Players gilt wieder als laufender Song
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
        // das Panel zeigt wieder den Titel des Players, ohne Vorsatz, und der Loop-Knopf geht wieder
        CHECK(title().isEmpty());
        CHECK(loopButton()->isEnabled());
        // der Player spielte, als der Composer uebernahm: er spielt von selbst weiter
        // (Einstellung „Player resumes…", Vorgabe an — Wunsch Patrik S98)
        CHECK(player->isPlaying());
        CHECK(state == PlaybackState::Playing);
        muted.channels[1].an = true;
        session.applyComposition(muted);
        REQUIRE(wait([&] { return session.leadsAudio(); }));
        CHECK(engine->mixer != firstMixer);

        // Composer aus, die Einstellung diesmal aus: der Player gehoert wieder der Playlist und
        // bleibt angehalten, und die Befehle gehen wie immer an ihn
        CHECK(player->isPaused());  // der Composer hat ihn wieder angehalten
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
        CHECK(lumi::composer::audioMixer() == INVALID_STREAM);  // N13: wieder der Stream des Players
        player->log.clear();
        command(TransportCommandEvent::Action::PlayPause);
        command(TransportCommandEvent::Action::Next);
        CHECK(player->number(QStringLiteral("toggle")) == 1);
        CHECK(player->number(QStringLiteral("next")) == 1);

        // --- Composer on laeuft weiter, wenn die Komposition beim Ausschalten lief
        //     (Einstellung „Composition continues…", Vorgabe an — Wunsch Patrik S98)
        session.play();
        REQUIRE(wait([&] { return session.running(); }));
        session.setAn(false);
        session.setAn(true);
        CHECK(session.running());
        // hielt sie beim Ausschalten, haelt sie auch danach
        session.pause();
        REQUIRE(wait([&] { return !session.running(); }));
        session.setAn(false);
        session.setAn(true);
        CHECK_FALSE(session.running());
        // mit ausgeschalteter Einstellung wartet Composer on an der gemerkten Stelle
        Session::setResumesWhenSwitchedOn(false);
        session.play();
        REQUIRE(wait([&] { return session.running(); }));
        session.setAn(false);
        session.setAn(true);
        CHECK_FALSE(session.running());
        session.setAn(false);
    }

    // Die Luecke aus S98, geschlossen in S99 (Entscheid Patrik: a): der Player
    // hat KEINEN Titel, der Composer fuehrt den Ton und wird ausgeschaltet. Die
    // Sitzung meldet einen leeren Songwechsel, und das Player-Panel geht in
    // seinen Ruhezustand (Naht N5, Anzeige — die fuenfte Stelle). Vor dem Bau
    // gezaehlt: kein Songwechsel, beide Panels zeigten weiter den letzten Song.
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
        REQUIRE_FALSE(player->hasTrack());  // der Player hat nichts geladen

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
        // vor dem Composer: beide Panels im Ruhezustand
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
        // genau ein Songwechsel, und er ist leer
        CHECK(songChanges == previous + 1);
        CHECK(reported.isEmpty());
        // das Player-Panel: Ruhezustand, kein Vorsatz, kein „Unknown Title"
        CHECK(imPlayer.contains(QStringLiteral("No track loaded")));
        CHECK(imPlayer.contains(QStringLiteral("00:00 / 00:00")));
        CHECK_FALSE(imPlayer.contains(QStringLiteral("Composer - eins")));
        CHECK_FALSE(imPlayer.contains(QStringLiteral("Unknown Title")));
        CHECK_FALSE(imPlayer.contains(QStringLiteral("Unknown Artist")));
        for (const QSlider* s : panel.findChildren<QSlider*>())
            if (s->maximum() == 1000) CHECK(s->value() == 0);
        // Tag View: kein Titel mehr
        CHECK(imTagView.contains(QStringLiteral("No track loaded")));
        CHECK_FALSE(imTagView.contains(QDir::toNativeSeparators(kOne)));

        // Composer on, ohne dass ein Song gemeldet wurde (die Uhr steht hinter dem
        // letzten Song), und wieder aus: kein zweiter leerer Songwechsel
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

        // Sichttest S99, A2: das Player-Panel ist nicht zu sehen (ein anderer
        // Reiter liegt davor), waehrend der Composer ausgeschaltet wird — ohne
        // Abo verpasst es den leeren Songwechsel. Beim Einblenden darf es nicht
        // weiter den letzten Song der Komposition zeigen.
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
        CHECK(reported.isEmpty());  // der leere Songwechsel kam — nur nicht beim Panel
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
        // A1: eins 0–20 s · A2: zwei 20–40 s, ausgeschaltet · danach eine Luecke bis 60 s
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
        // was Karaoke, Tag View und die Visuals erfahren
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

        // im ausgeschalteten Clip: das Panel nennt ihn mit (off), der Balken laeuft durch ihn
        session.jumpTo(25000);
        REQUIRE(wait([&] { return title() == QStringLiteral("Composer - zwei (off)"); }));
        REQUIRE(wait([&] { return beam->value() >= 16; }));  // 5 s von 300 s
        const int barBefore = beam->value();
        QThread::msleep(400);
        REQUIRE(wait([&] { return beam->value() > barBefore; }));
        // nichts davon ging an Karaoke, Tag View oder die Stelle der Visuals
        CHECK(reported == kOne);
        CHECK(positionReported < 20000);
        CHECK(engine->source(kTwo) == INVALID_STREAM);  // er klingt nicht
        // ein Panel, das erst jetzt sichtbar wird, zeigt ihn ebenso
        panel.hide();
        QCoreApplication::processEvents();
        panel.show();
        QCoreApplication::processEvents();
        CHECK(title() == QStringLiteral("Composer - zwei (off)"));
        // ein Klick in den Balken springt in ihm: ein Hundertstel (3 s im Song) = 23 s
        beam->setValue(10);
        Q_EMIT beam->sliderReleased();
        REQUIRE(wait([&] { return std::llabs(session.positionMs() - 23000) < 300; }));

        // in der Luecke danach: wieder der letzte gespielte Song, wie in jeder Luecke (S98)
        session.jumpTo(45000);
        REQUIRE(wait([&] { return title() == QStringLiteral("Composer - eins"); }));
        CHECK(reported == kOne);
        // und zurueck in den gespielten Song
        session.jumpTo(25000);
        REQUIRE(wait([&] { return title() == QStringLiteral("Composer - zwei (off)"); }));
        session.jumpTo(2000);
        REQUIRE(wait([&] { return title() == QStringLiteral("Composer - eins"); }));
        REQUIRE(wait([&] { return positionReported >= 2000 && positionReported < 4000; }));

        // Composer aus waehrend des ausgeschalteten Clips: das Panel faellt nicht auf ihn zurueck
        session.jumpTo(25000);
        REQUIRE(wait([&] { return title() == QStringLiteral("Composer - zwei (off)"); }));
        session.setAn(false);
        QCoreApplication::processEvents();
        CHECK(title().isEmpty());
    }
}
