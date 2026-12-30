/**
 ****************************************************************************************
 * @file   test_LoopLoopPlayer.cpp
 * @brief  Loop, stage 5b: the loop player: a loop plays on its own, with the
 *         order of precedence Composer, Loop panel, Player
 *         (docs/audio/Loop_Konzept.md, decisions L4 a and L7 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound: against a fake player and a fake audio engine (`FakeTone.hpp`),
 * extended here by the self-computing source and the decoding.
 ****************************************************************************************
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "TestWindow.hpp"
#include "UI/panels/PlayerPanel.hpp"
#include "audio/AudioEvents.hpp"
#include "composer/Editing.hpp"
#include "composer/Composition.hpp"
#include "composer/AudioRouting.hpp"
#include "loop/ComposerQueries.hpp"
#include "loop/DrumEditor.hpp"
#include "loop/Freeze.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/BarRuler.hpp"
#include "loop/OpenLoops.hpp"
#include "loop/SichttestActions.hpp"
#include "loop/LoopPlayer.hpp"
#include "loop/ToneCache.hpp"
#include "services/EventBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <climits>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

using namespace lumi::loop;

namespace
{

/// The fake engine with a mixer, plus the loop's seam.
class FakeLoopEngine : public fake::FakeMixEngine
{
public:
    IAudioGenerator* generator = nullptr;  ///< the generator attached; nullptr = none
    AudioStreamHandle generatorSource = INVALID_STREAM;
    QStringList decoded;                 ///< the files, in the order of `decodeStereo`
    std::mutex lock;
    std::atomic<bool> hold{false};  ///< decoding waits until the case releases it (stage 29d)
    bool withoutMixer = false;

    [[nodiscard]] AudioStreamHandle createMixer() override
    {
        return withoutMixer ? INVALID_STREAM : FakeMixEngine::createMixer();
    }
    [[nodiscard]] AudioStreamHandle mixerAddGenerator(AudioStreamHandle, IAudioGenerator* gen) override
    {
        log << QStringLiteral("generator");
        Stream s;
        s.file = QStringLiteral("<generator>");
        s.duration = INT_MAX;
        s.holds = true;  // arrives paused
        m_streams.push_back(s);
        generator = gen;
        generatorSource = last();
        return generatorSource;
    }
    void mixerRemoveSource(AudioStreamHandle source) override
    {
        if (source == generatorSource) generator = nullptr;
        FakeMixEngine::mixerRemoveSource(source);
    }
    [[nodiscard]] std::vector<float> decodeStereo(const QString& filePath, int, double) override
    {
        {
            const std::lock_guard<std::mutex> support(lock);  // the threads of a tone job (stage 29d)
            decoded << filePath;
        }
        while (hold) std::this_thread::yield();
        if (filePath.contains(QStringLiteral("gibtsnicht"))) return {};
        return std::vector<float>(200, 0.5f);  // 100 samples at 0.5
    }
};

/// A loop with one channel, one clip and one pattern of four bars of
/// one beat each (16 steps per pass), with one track (sample file,
/// no kit).
Loop playLoop(std::vector<double> row, const QString& sound = QStringLiteral("C:/s/a.wav"))
{
    Loop loop;
    loop.loudness = 1.0;
    loop.beatsPerBar = 1;
    Pattern m;
    m.name = QStringLiteral("M");
    m.lanes = {{QStringLiteral("A"), sound, 1.0, 0.0, false}};
    m.rows = {std::move(row)};
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("M"), 0, 1}}}};
    return loop;
}

/// The fake player with a loaded song.
struct PlaybackPlayer : fake::FakePlayer
{
    PlaybackPlayer()
    {
        lengths[QStringLiteral("song")] = 60000;
        load(QStringLiteral("song"));
    }
};

float firstValue(IAudioGenerator* generator)
{
    std::vector<float> block(200, 9.0f);
    generator->render(block.data(), 100);
    return block[0];
}

/// Own settings for a case with a panel: those of the user stay untouched.
struct LoopSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    LoopSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopPanel"));
        QSettings().clear();
    }
    ~LoopSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

}  // namespace

TEST_CASE("Loop panel: load; Play and Stop; and the most recently loaded loop comes back")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    LoopSettings settings;
    toneCache().clear();  // cases before this one may have loaded the kit

    // .../projects/apps/LumiViz/tests/integration/IntegrationTests -> root of the repo
    QDir rootFolder = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) rootFolder.cdUp();
    const QString example = rootFolder.filePath(QStringLiteral("asset/loop/drums_demo.lvloop"));
    REQUIRE(QFileInfo::exists(example));

    ServiceContainer services;
    services.registerSingleton<IAudioEngine>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeLoopEngine); });
    services.registerSingleton<IAudioPlayer>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new PlaybackPlayer); });
    auto* engine = dynamic_cast<FakeLoopEngine*>(services.tryResolve<IAudioEngine>());
    IAudioPlayer* player = services.tryResolve<IAudioPlayer>();
    REQUIRE(engine != nullptr);
    REQUIRE(player != nullptr);
    player->play();

    {
        LoopPanel panel(services);  // not shown: no window
        auto* play = panel.findChild<QPushButton*>(QStringLiteral("loopPlay"));
        auto* file = panel.findChild<QLabel*>(QStringLiteral("loopFile"));
        auto* info = panel.findChild<QLabel*>(QStringLiteral("loopInfo"));
        auto* report = panel.findChild<QLabel*>(QStringLiteral("loopReport"));
        REQUIRE(play != nullptr);
        REQUIRE(file != nullptr);
        REQUIRE(info != nullptr);
        REQUIRE(report != nullptr);

        // without a loop: nothing to play
        CHECK(file->text() == QStringLiteral("No loop loaded"));
        CHECK(!play->isEnabled());
        CHECK(!panel.play());

        // a file that is not a loop
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString foreign = folder.filePath(QStringLiteral("fremd.lvloop"));
        {
            QFile f(foreign);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write("{ \"format\": \"etwas anderes\" }");
        }
        CHECK(!panel.load(foreign));
        CHECK(panel.file().isEmpty());

        REQUIRE(panel.load(example));
        CHECK(file->text() == QStringLiteral("drums_demo.lvloop"));
        CHECK(info->text().startsWith(QStringLiteral("120 BPM")));
        CHECK(info->text().contains(QStringLiteral("channels: 2")));
        CHECK(info->text().contains(QStringLiteral("bars: 16")));
        CHECK(info->text().contains(QStringLiteral("32.0 s")));
        CHECK(play->isEnabled());
        CHECK(play->text() == QStringLiteral("Play"));
        CHECK(report->text().isEmpty());

        play->click();
        CHECK(panel.loopPlayer().isPlaying());
        CHECK(play->text() == QStringLiteral("Stop"));
        CHECK(!player->isPlaying());
        CHECK(lumi::loop::audioMixer() == engine->mixer);
        panel.waitForTones();  // the sounds come from the background (stage 29d)
        CHECK(engine->decoded.size() == 6);  // the six sounds of the kit
        CHECK(report->text().isEmpty());

        play->click();
        CHECK(!panel.loopPlayer().isPlaying());
        CHECK(play->text() == QStringLiteral("Play"));
        CHECK(player->isPlaying());

        play->click();  // playing again: the panel goes right away, the sound is released
        REQUIRE(panel.loopPlayer().isPlaying());
    }
    CHECK(lumi::loop::audioMixer() == INVALID_STREAM);
    CHECK(engine->generator == nullptr);

    // a new panel: the loop is there again, it does not start playing by itself
    LoopPanel again(services);
    CHECK(again.file() == example);
    CHECK(!again.loopPlayer().isPlaying());
    CHECK(again.findChild<QPushButton*>(QStringLiteral("loopPlay"))->isEnabled());
}

TEST_CASE("Loop sichttest actions: loop_laden holds and loads without asking; loop_wiedergabe; loop_editor")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    LoopSettings settings;
    using lumi::sichttest::Result;
    namespace action = lumi::loop::sichttestaction;
    const auto with = [](const char* key, const QString& text) {
        return QJsonObject{{QString::fromLatin1(key), text}};
    };

    // .../projects/apps/LumiViz/tests/integration/IntegrationTests -> root of the repo: relative files start there
    QDir rootFolder = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) rootFolder.cdUp();
    const QString root = rootFolder.absolutePath();
    const QString example = QStringLiteral("asset\\loop\\drums_demo.lvloop");

    ServiceContainer services;
    services.registerSingleton<IAudioEngine>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeLoopEngine); });
    services.registerSingleton<IAudioPlayer>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new PlaybackPlayer); });

    CHECK(action::panel() == nullptr);  // there is none yet
    LoopPanel panel(services);           // not shown: no window
    CHECK(action::panel() == &panel);

    // --- without a loop
    CHECK(action::playback(panel, with("value", QStringLiteral("start"))).status == Result::Status::Error);
    CHECK(action::editor(panel, with("basis", QStringLiteral("Grund")), false).status == Result::Status::Error);

    // --- loop_laden: the file is missing, does not exist, is not a loop
    CHECK(action::loadLoop(panel, root, QJsonObject{}).status == Result::Status::Invalid);
    CHECK(action::loadLoop(panel, root, with("datei", QStringLiteral("asset/nirgends.lvloop"))).status ==
          Result::Status::Invalid);
    CHECK(action::loadLoop(panel, root, with("datei", QStringLiteral("Solution.json"))).status ==
          Result::Status::Error);
    CHECK_FALSE(panel.loaded());

    CHECK(action::loadLoop(panel, root, with("datei", example)).status == Result::Status::Ok);
    CHECK(QFileInfo(panel.file()) == QFileInfo(rootFolder.filePath(example)));
    CHECK_FALSE(panel.unsaved());

    // --- loop_wiedergabe
    CHECK(action::playback(panel, QJsonObject{}).status == Result::Status::Invalid);
    CHECK(action::playback(panel, with("value", QStringLiteral("lauter"))).status == Result::Status::Invalid);
    CHECK(action::playback(panel, with("value", QStringLiteral("start"))).status == Result::Status::Ok);
    CHECK(panel.loopPlayer().isPlaying());
    CHECK(action::playback(panel, with("value", QStringLiteral("stopp"))).status == Result::Status::Ok);
    CHECK_FALSE(panel.loopPlayer().isPlaying());
    CHECK(action::playback(panel, with("value", QStringLiteral("stopp"))).status == Result::Status::Ok);  // already off

    // --- loop_laden stops a playing loop and discards unsaved changes without asking
    Loop changed = panel.loop();
    changed.bpm = 99.0;
    panel.edit(changed, QStringLiteral("Change tempo"));
    REQUIRE(panel.unsaved());
    REQUIRE(panel.play());
    CHECK(action::loadLoop(panel, root, with("datei", example)).status == Result::Status::Ok);
    CHECK_FALSE(panel.loopPlayer().isPlaying());
    CHECK_FALSE(panel.unsaved());
    CHECK(panel.loop().bpm == doctest::Approx(120.0));

    // --- loop_editor: the base is missing, does not exist (the answer names those that do), exists
    CHECK(action::editor(panel, QJsonObject{}, false).status == Result::Status::Invalid);
    const Result none = action::editor(panel, with("basis", QStringLiteral("gibt es nicht")), false);
    CHECK(none.status == Result::Status::Error);
    CHECK(none.text.contains(QStringLiteral("Grund")));
    CHECK(panel.editor() == nullptr);
    CHECK(action::editor(panel, with("basis", QStringLiteral("Grund")), false).status == Result::Status::Ok);
    CHECK(panel.editor() != nullptr);
}

TEST_CASE("Loop panel: New instrument clip and the instrument editor — a key auditions the tone")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    LoopSettings settings;

    ServiceContainer services;
    services.registerSingleton<IAudioEngine>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeLoopEngine); });
    services.registerSingleton<IAudioPlayer>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new PlaybackPlayer); });
    auto* engine = dynamic_cast<FakeLoopEngine*>(services.tryResolve<IAudioEngine>());
    IAudioPlayer* player = services.tryResolve<IAudioPlayer>();
    REQUIRE(engine != nullptr);
    player->play();

    LoopPanel panel(services);  // not shown: no window
    panel.fresh();
    BarRuler* axis = panel.barRuler();
    auto* play = panel.findChild<QPushButton*>(QStringLiteral("loopPlay"));
    REQUIRE(play != nullptr);

    // --- an instrument clip and a drum kit clip: one editor per kind
    REQUIRE(axis->newClip(0, 0, PatternKind::Instrument));
    REQUIRE(axis->newClip(0, 4));
    REQUIRE(panel.loop().pattern.size() == 2);
    const QString notes = panel.loop().pattern[0].name;
    const QString drums = panel.loop().pattern[1].name;
    CHECK(panel.loop().pattern[0].kind == PatternKind::Instrument);
    CHECK(panel.loop().pattern[0].instrument == QStringLiteral("piano"));
    CHECK(panel.loop().pattern[1].kind == PatternKind::Drumkit);

    CHECK(panel.instrumentEditor() == nullptr);
    // the action of the sichttest controller also chooses the editor by the kind of the base
    CHECK(lumi::loop::sichttestaction::editor(panel, QJsonObject{{QStringLiteral("basis"), notes}}, false).status ==
          lumi::sichttest::Result::Status::Ok);
    CHECK(panel.instrumentEditor() != nullptr);
    CHECK(panel.editor() == nullptr);
    REQUIRE(panel.openEditor(notes, false));
    InstrumentEditor* editor = panel.instrumentEditor();
    REQUIRE(editor != nullptr);
    CHECK(panel.editor() == nullptr);  // the drum editor is a different window
    CHECK(editor->pattern() == notes);
    REQUIRE(panel.openEditor(drums, false));
    REQUIRE(panel.editor() != nullptr);
    CHECK(panel.editor()->pattern() == drums);
    CHECK(editor->pattern() == notes);  // each stays with its base

    // --- a change in the editor: the panel executes it, all show it
    editor->setInstrument(QStringLiteral("organ"));
    CHECK(panel.loop().findPattern(notes)->instrument == QStringLiteral("organ"));
    CHECK(editor->loop() == panel.loop());
    CHECK(axis->loop() == panel.loop());
    CHECK(panel.unsaved());

    // --- a key auditions the tone: for one beat, then the loop player stops again
    CHECK_FALSE(panel.playTone(drums, 60));               // a drum kit has no tones
    CHECK_FALSE(panel.playTone(notes, kPitchMax + 1));
    CHECK_FALSE(panel.playTone(QStringLiteral("gibt es nicht"), 60));
    REQUIRE(panel.playTone(notes, 60));
    CHECK(panel.isPreviewing());
    CHECK(panel.loopPlayer().isPlaying());
    CHECK(engine->generator != nullptr);
    CHECK(!player->isPlaying());
    CHECK(play->text() == QStringLiteral("Play"));  // auditioning does not count as playing
    REQUIRE(panel.loopPlayer().loop().pattern.size() == 1);
    CHECK(panel.loopPlayer().loop().pattern[0].notes == std::vector<Note>{{0, 4, 60, 1.0}});
    CHECK(panel.loopPlayer().loop().pattern[0].instrument == QStringLiteral("organ"));
    // a second key takes over from the first
    REQUIRE(panel.playTone(notes, 64));
    CHECK(panel.loopPlayer().loop().pattern[0].notes == std::vector<Note>{{0, 4, 64, 1.0}});
    // after the tone and its release tail (one beat at 120 BPM, plus 600 ms) it is silent
    QElapsedTimer clock;
    clock.start();
    while (panel.isPreviewing() && clock.elapsed() < 4000) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    CHECK_FALSE(panel.isPreviewing());
    CHECK(clock.elapsed() >= 1000);
    CHECK_FALSE(panel.loopPlayer().isPlaying());
    CHECK(player->isPlaying());                     // the player goes on playing
    CHECK(panel.loopPlayer().loop() == panel.loop());  // and the loop player has the loop again

    // --- a change ends the audition at once, otherwise the loop would suddenly play
    REQUIRE(panel.playTone(notes, 60));
    editor->setInstrument(QStringLiteral("lead"));
    CHECK_FALSE(panel.isPreviewing());
    CHECK_FALSE(panel.loopPlayer().isPlaying());

    // --- Play during an auditioned tone plays the loop; while it plays, nothing is auditioned
    REQUIRE(panel.playTone(notes, 60));
    play->click();
    CHECK_FALSE(panel.isPreviewing());
    CHECK(panel.loopPlayer().isPlaying());
    CHECK(panel.loopPlayer().loop() == panel.loop());
    CHECK(play->text() == QStringLiteral("Stop"));
    CHECK_FALSE(panel.playTone(notes, 60));
    // the editor says why the keys stay silent now
    auto* hint = editor->findChild<QLabel*>(QStringLiteral("instrumentHint"));
    REQUIRE(hint != nullptr);
    CHECK(hint->text() == QStringLiteral("Keys are silent while the loop plays"));
    play->click();
    CHECK_FALSE(panel.loopPlayer().isPlaying());
    CHECK(hint->text().isEmpty());

    // --- the instrument creator auditions its instrument: by name or by the path of a file
    REQUIRE(panel.playInstrumentTone(QStringLiteral("synth_strings"), 62));
    CHECK(panel.isPreviewing());
    CHECK(panel.loopPlayer().loop().pattern[0].instrument == QStringLiteral("synth_strings"));
    CHECK(panel.loopPlayer().loop().pattern[0].notes == std::vector<Note>{{0, 4, 62, 1.0}});
    CHECK_FALSE(panel.playInstrumentTone(QString(), 62));
    CHECK_FALSE(panel.playInstrumentTone(QStringLiteral("synth_strings"), 5));
    // "Repeat note" in the creator (S116): the tone may sound for nine seconds; the pattern is long enough
    // not to start over before that (at 120 BPM a bar lasts two seconds)
    REQUIRE(panel.playInstrumentTone(QStringLiteral("synth_strings"), 62, 9000));
    CHECK(panel.isPreviewing());
    CHECK(panel.loopPlayer().loop().pattern[0].bars == 6);
    CHECK(panel.loopPlayer().loop().pattern[0].notes == std::vector<Note>{{0, 4, 62, 1.0}});  // the note itself stays one beat
    panel.stop();
    CHECK_FALSE(panel.isPreviewing());
    CHECK(panel.loopPlayer().loop() == panel.loop());

    // --- Play as in the creator (stage 24d): notes with string, articulation and stroke, each at
    //     step 0, one beat long; a chord stays one
    {
        Pattern templateValue;
        templateValue.notes = {Note{7, 1, 52, 1.0, 2, kPalmMute}, Note{3, 9, 47, 0.5, 1}};
        templateValue.strokes = {Stroke{7, StrokeKind::Up}};
        templateValue.strum.spreadMs = 30.0;
        REQUIRE(panel.playInstrumentNotes(QStringLiteral("guitar"), templateValue));
        CHECK(panel.isPreviewing());
        const Pattern& played = panel.loopPlayer().loop().pattern[0];
        CHECK(played.instrument == QStringLiteral("guitar"));
        CHECK(played.kind == PatternKind::Instrument);
        CHECK(played.notes == std::vector<Note>{Note{0, 4, 47, 0.5, 1}, Note{0, 4, 52, 1.0, 2, kPalmMute}});
        CHECK(played.strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Up}});
        CHECK(played.strum.spreadMs == doctest::Approx(30.0));
        CHECK_FALSE(panel.playInstrumentNotes(QStringLiteral("guitar"), Pattern{}));  // no notes
        panel.stop();
        // a key of the editor does not take along the chord deviations of its pattern
        CHECK(panel.playTone(notes, 60));
        CHECK(panel.loopPlayer().loop().pattern[0].strokes.empty());
        panel.stop();
        // the window Chords (stage 26e-2): Down-up keeps its steps: two strokes
        Pattern grip;
        grip.notes = {Note{0, 2, 48, 1.0, 1}, Note{0, 2, 52, 1.0, 2}, Note{2, 8, 48, 1.0, 1}, Note{2, 8, 52, 1.0, 2}};
        grip.strokes = {Stroke{0, StrokeKind::Down}, Stroke{2, StrokeKind::Up}};
        REQUIRE(panel.previewChord(QStringLiteral("guitar"), grip));
        CHECK(panel.isPreviewing());
        CHECK(panel.loopPlayer().loop().pattern[0].notes == grip.notes);
        CHECK(panel.loopPlayer().loop().pattern[0].strokes == grip.strokes);
        CHECK(panel.loopPlayer().loop().pattern[0].instrument == QStringLiteral("guitar"));
        CHECK_FALSE(panel.previewChord(QStringLiteral("guitar"), Pattern{}));
        CHECK_FALSE(panel.previewChord(QString(), grip));
        panel.stop();
        // the creator (stage 26g): Hammer-on keeps its steps, a single step becomes a beat
        Pattern hammer;
        hammer.notes = {Note{0, 2, 55, 1.0}, Note{2, 4, 57, 1.0, -1, kLegato}};
        REQUIRE(panel.playCreatorNotes(QStringLiteral("guitar"), hammer, 0));
        CHECK(panel.loopPlayer().loop().pattern[0].notes == hammer.notes);
        panel.stop();
        Pattern single;
        single.notes = {Note{0, 1, 57, 1.0}};
        REQUIRE(panel.playCreatorNotes(QStringLiteral("guitar"), single, 0));
        CHECK(panel.loopPlayer().loop().pattern[0].notes == std::vector<Note>{Note{0, 4, 57, 1.0}});
        panel.stop();
    }

    // --- the drum editor auditions one strike of an instrument track (stage 11c, step 2):
    //     a pattern of this one track with one strike at the start, with its note and Length
    {
        DrumEditor* drumEditor = panel.editor();
        REQUIRE(drumEditor != nullptr);
        drumEditor->addTrack();
        const int lane = static_cast<int>(panel.loop().findPattern(drums)->lanes.size()) - 1;
        REQUIRE(lane >= 0);
        CHECK_FALSE(drumEditor->playTrack(lane));  // still a sound of the kit: Play exists only on the instrument
        drumEditor->setTrackInstrument(lane, QStringLiteral("slap_bass"));
        drumEditor->setDuration(lane, 120);
        const Track& isSet = panel.loop().findPattern(drums)->lanes[static_cast<std::size_t>(lane)];
        CHECK(isSet.instrument == QStringLiteral("slap_bass"));
        CHECK(isSet.height == 36);  // a bass plays low (K2 a)
        CHECK(isSet.durationMs == 120);
        CHECK_FALSE(panel.playTrack(drums, lane + 1));
        CHECK_FALSE(panel.playTrack(notes, 0));  // an instrument pattern has no tracks
        CHECK_FALSE(panel.playTrack(QStringLiteral("gibt es nicht"), 0));
        REQUIRE(drumEditor->playTrack(lane));  // the editor's signal: the panel plays
        CHECK(panel.isPreviewing());
        CHECK(panel.loopPlayer().isPlaying());
        REQUIRE(panel.loopPlayer().loop().pattern.size() == 1);
        const Pattern& strike = panel.loopPlayer().loop().pattern[0];
        CHECK(strike.kind == PatternKind::Drumkit);
        REQUIRE(strike.lanes.size() == 1);
        CHECK(strike.lanes[0].isPlaying() == toneSound(QStringLiteral("slap_bass"), 36, 120));
        REQUIRE(strike.rows.size() == 1);
        CHECK(strike.rows[0][0] == 1.0);
        CHECK(std::count_if(strike.rows[0].begin(), strike.rows[0].end(), [](double loudness) { return loudness > 0.0; }) == 1);
        panel.stop();
        CHECK_FALSE(panel.isPreviewing());
        CHECK(panel.loopPlayer().loop() == panel.loop());
    }

    // --- Play pattern in the instrument editor plays only the pattern
    auto* playPattern = editor->findChild<QPushButton*>(QStringLiteral("instrumentPlay"));
    REQUIRE(playPattern != nullptr);
    playPattern->click();
    CHECK(panel.soloPattern() == notes);
    CHECK(playPattern->text() == QStringLiteral("Stop"));
    playPattern->click();
    CHECK(panel.soloPattern().isEmpty());
    CHECK_FALSE(panel.loopPlayer().isPlaying());
}

TEST_CASE("Loop player: takes over the audio; the Player is silent and then plays on")
{
    FakeLoopEngine engine;
    PlaybackPlayer player;
    player.play();
    LoopPlayer loopPlayer;
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}));
    CHECK(!loopPlayer.isPlaying());
    CHECK(audioMixer() == INVALID_STREAM);
    CHECK(LoopPlayer::playingInstance() == nullptr);

    REQUIRE(loopPlayer.start(engine, player));
    CHECK(loopPlayer.isPlaying());
    CHECK(LoopPlayer::playingInstance() == &loopPlayer);
    // one mixer with the generator in it; it is running, the mixer plays
    REQUIRE(engine.mixer != INVALID_STREAM);
    CHECK(loopPlayer.mixer() == engine.mixer);
    CHECK(audioMixer() == engine.mixer);
    REQUIRE(engine.generator != nullptr);
    CHECK(!engine.stream(engine.generatorSource).holds);
    CHECK(engine.stream(engine.mixer).isPlaying);
    // the player is silent
    CHECK(!player.isPlaying());
    CHECK(player.isPaused());
    // and it sounds: the first beat, sound 0.5
    loopPlayer.waitForTones();  // the sounds come from the background (stage 29d)
    CHECK(firstValue(engine.generator) == 0.5f);
    CHECK(loopPlayer.report().isEmpty());

    const int plays = player.number(QStringLiteral("play"));
    loopPlayer.stop();
    CHECK(!loopPlayer.isPlaying());
    CHECK(audioMixer() == INVALID_STREAM);
    CHECK(LoopPlayer::playingInstance() == nullptr);
    CHECK(engine.generator == nullptr);
    CHECK(engine.number(QStringLiteral("remove <generator>")) == 1);
    CHECK(engine.number(QStringLiteral("free mixer")) == 1);
    // the player goes on playing because it was playing before
    CHECK(player.number(QStringLiteral("play")) == plays + 1);
    CHECK(player.isPlaying());

    SUBCASE("if the Player was not playing before it stays silent")
    {
        player.pause();
        REQUIRE(loopPlayer.start(engine, player));
        const int previous = player.number(QStringLiteral("play"));
        loopPlayer.stop();
        CHECK(player.number(QStringLiteral("play")) == previous);
        CHECK(!player.isPlaying());
    }
    SUBCASE("stop without playerResumes leaves the Player silent")
    {
        REQUIRE(loopPlayer.start(engine, player));
        loopPlayer.stop(false);
        CHECK(!player.isPlaying());
    }
}

// Stage 27e-3 (S139, decisions Patrik LL7 a, LL13 a): the limiter on the loop's mixer
TEST_CASE("Loop limiter 27e-3: the loop player attaches the limiter as the loop says")
{
    FakeLoopEngine engine;
    PlaybackPlayer player;
    LoopPlayer loopPlayer;
    Loop loop = playLoop({1, 0, 0, 0});
    CHECK(loop.limiter);  // on by default
    loopPlayer.setLoop(loop);
    REQUIRE(loopPlayer.start(engine, player));
    REQUIRE_FALSE(engine.limiterCalls.empty());
    CHECK(engine.limiterOn);
    // off: with the next revision of the loop, while it plays
    loop.limiter = false;
    loopPlayer.setLoop(loop);
    CHECK_FALSE(engine.limiterOn);
    loop.limiter = true;
    loopPlayer.setLoop(loop);
    CHECK(engine.limiterOn);
    loopPlayer.stop(false);
    // a loop that has it off starts without a limiter
    loop.limiter = false;
    loopPlayer.setLoop(loop);
    REQUIRE(loopPlayer.start(engine, player));
    CHECK_FALSE(engine.limiterOn);
    loopPlayer.stop(false);
}

TEST_CASE("Loop player: ranking — the Composer stands above the loop")
{
    FakeLoopEngine engine;
    PlaybackPlayer player;
    player.play();
    bool composerLeads = false;
    LoopPlayer loopPlayer([&composerLeads] { return composerLeads; });
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}));

    SUBCASE("if the Composer leads the loop does not play — nothing is touched")
    {
        composerLeads = true;
        CHECK(!loopPlayer.mayPlay());
        CHECK(!loopPlayer.start(engine, player));
        CHECK(!loopPlayer.isPlaying());
        CHECK(engine.log.isEmpty());
        CHECK(player.isPlaying());
    }
    SUBCASE("when the Composer takes over the loop stops at the next tick — the Player stays with the Composer")
    {
        REQUIRE(loopPlayer.start(engine, player));
        loopPlayer.bar();
        CHECK(loopPlayer.isPlaying());
        composerLeads = true;
        const int plays = player.number(QStringLiteral("play"));
        loopPlayer.bar();
        CHECK(!loopPlayer.isPlaying());
        CHECK(audioMixer() == INVALID_STREAM);
        CHECK(engine.number(QStringLiteral("free mixer")) == 1);
        CHECK(player.number(QStringLiteral("play")) == plays);  // not played on
        // and it does not start again as long as the composer leads
        CHECK(!loopPlayer.start(engine, player));
        composerLeads = false;
        CHECK(loopPlayer.start(engine, player));
    }
}

TEST_CASE("Loop player: on the tick the Player is silent and its volume applies to the loop")
{
    FakeLoopEngine engine;
    PlaybackPlayer player;
    LoopPlayer loopPlayer;
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}));
    player.loudness = 0.8f;
    REQUIRE(loopPlayer.start(engine, player));
    // already set at the start, before anything can be heard
    CHECK(engine.stream(engine.mixer).volume == 0.8f);

    player.loudness = 0.4f;
    loopPlayer.bar();
    CHECK(engine.stream(engine.mixer).volume == 0.4f);
    player.muted = true;
    loopPlayer.bar();
    CHECK(engine.stream(engine.mixer).volume == 0.0f);
    player.muted = false;
    loopPlayer.bar();
    CHECK(engine.stream(engine.mixer).volume == 0.4f);

    // someone starts the player: the loop takes precedence
    player.play();
    REQUIRE(player.isPlaying());
    loopPlayer.bar();
    CHECK(!player.isPlaying());
    CHECK(loopPlayer.isPlaying());
}

TEST_CASE("Loop player: a changed loop applies at once and sounds are only reloaded when needed")
{
    FakeLoopEngine engine;
    PlaybackPlayer player;
    LoopPlayer loopPlayer;
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}));
    CHECK(engine.decoded.isEmpty());  // loading only happens on playing
    REQUIRE(loopPlayer.start(engine, player));
    loopPlayer.waitForTones();  // the sounds come from the background (stage 29d)
    REQUIRE(engine.decoded.size() == 1);
    CHECK(engine.decoded[0] == QStringLiteral("C:/s/a.wav"));
    CHECK(firstValue(engine.generator) == 0.5f);

    // another pattern, half volume on the first step: no reloading
    loopPlayer.setLoop(playLoop({0.5, 0, 0, 0}));
    CHECK(engine.decoded.size() == 1);
    loopPlayer.start(engine, player);  // from the start
    CHECK(firstValue(engine.generator) == 0.25f);

    // another sound: loaded again
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}, QStringLiteral("C:/s/b.wav")));
    loopPlayer.waitForTones();  // the sounds come from the background (stage 29d)
    REQUIRE(engine.decoded.size() == 2);
    CHECK(engine.decoded[1] == QStringLiteral("C:/s/b.wav"));
    CHECK(loopPlayer.report().isEmpty());

    // a sound that cannot be loaded: a report, the track is silent
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}, QStringLiteral("C:/s/gibtsnicht.wav")));
    loopPlayer.waitForTones();  // the sounds come from the background (stage 29d)
    REQUIRE(loopPlayer.report().size() == 1);
    CHECK(loopPlayer.report()[0].startsWith(QStringLiteral("Sound not loaded: ")));
    loopPlayer.start(engine, player);
    CHECK(firstValue(engine.generator) == 0.0f);
}

TEST_CASE("Loop player: the position in steps and Play starts from the beginning")
{
    FakeLoopEngine engine;
    PlaybackPlayer player;
    LoopPlayer loopPlayer;
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}));
    CHECK(loopPlayer.positionSteps() == 0.0);
    REQUIRE(loopPlayer.start(engine, player));
    CHECK(loopPlayer.positionSteps() == 0.0);
    loopPlayer.waitForTones();  // the sounds come from the background (stage 29d)

    // the mixer fetches 11025 samples: at 120 BPM and 44100 Hz two steps
    std::vector<float> block(2 * 11025);
    engine.generator->render(block.data(), 11025);
    CHECK(loopPlayer.positionSteps() == doctest::Approx(2.0));
    // beyond the pass (16 steps) it counts from the start again
    for (int i = 0; i < 8; ++i) engine.generator->render(block.data(), 11025);
    CHECK(loopPlayer.positionSteps() == doctest::Approx(2.0));

    REQUIRE(loopPlayer.start(engine, player));  // already playing: from the start, no second mixer
    CHECK(loopPlayer.positionSteps() == 0.0);
    CHECK(engine.number(QStringLiteral("mixer")) == 1);
}

TEST_CASE("Loop player S276: the position in steps follows the tempo lane")
{
    // Finding S276 (Guilmant): the position divided the frames by a fixed step; at a faster tempo the
    // marker ran too slowly and jumped to the start before the end of the lanes
    FakeLoopEngine engine;
    PlaybackPlayer player;
    LoopPlayer loopPlayer;
    Loop loop = playLoop({1, 0, 0, 0});
    REQUIRE(loop.bpm == doctest::Approx(120.0));
    loop.tempo = {TempoPoint{4.0, 120.0}, TempoPoint{4.0, 60.0}};  // half as fast from step 4
    loopPlayer.setLoop(loop);
    REQUIRE(loopPlayer.start(engine, player));
    loopPlayer.waitForTones();

    // one second: four steps in 0.5 s at 120 BPM, then two in 0.5 s at 60 BPM (with a fixed step it would be eight)
    std::vector<float> block(2 * 11025);
    for (int i = 0; i < 4; ++i) engine.generator->render(block.data(), 11025);
    CHECK(loopPlayer.positionSteps() == doctest::Approx(6.0));

    // seeking and position are the same mapping
    REQUIRE(loopPlayer.jumpTo(10.0));
    CHECK(loopPlayer.positionSteps() == doctest::Approx(10.0));
    engine.generator->render(block.data(), 11025);  // 0.25 s at 60 BPM: one step
    CHECK(loopPlayer.positionSteps() == doctest::Approx(11.0));
}

TEST_CASE("Loop player: without a mixer or without the seam everything stays as it was")
{
    PlaybackPlayer player;
    player.play();
    LoopPlayer loopPlayer;
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}));

    SUBCASE("the engine has no mixer")
    {
        FakeLoopEngine engine;
        engine.withoutMixer = true;
        CHECK(!loopPlayer.start(engine, player));
    }
    SUBCASE("the engine knows no self-computing source: the mixer goes away again")
    {
        fake::FakeMixEngine engine;
        CHECK(!loopPlayer.start(engine, player));
        CHECK(engine.number(QStringLiteral("free mixer")) == 1);
    }
    CHECK(!loopPlayer.isPlaying());
    CHECK(player.isPlaying());
    CHECK(audioMixer() == INVALID_STREAM);
}

TEST_CASE("Loop player: there is only one audio output — and whoever leaves releases it")
{
    FakeLoopEngine engine;
    PlaybackPlayer player;
    LoopPlayer first;
    first.setLoop(playLoop({1, 0, 0, 0}));
    REQUIRE(first.start(engine, player));
    {
        LoopPlayer second;
        second.setLoop(playLoop({1, 1, 1, 1}));
        REQUIRE(second.start(engine, player));
        CHECK(!first.isPlaying());
        CHECK(LoopPlayer::playingInstance() == &second);
        CHECK(engine.number(QStringLiteral("free mixer")) == 1);
    }
    // the second one is destroyed: source and mixer are free
    CHECK(LoopPlayer::playingInstance() == nullptr);
    CHECK(engine.generator == nullptr);
    CHECK(engine.number(QStringLiteral("free mixer")) == 2);
}

TEST_CASE("Loop player: the peak of the sum — the largest magnitude since the last query")
{
    FakeLoopEngine engine;
    PlaybackPlayer player;
    LoopPlayer loopPlayer;
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}));
    CHECK(loopPlayer.takePeak() == 0.0f);  // it does not play
    REQUIRE(loopPlayer.start(engine, player));
    REQUIRE(engine.generator != nullptr);
    loopPlayer.waitForTones();  // the sounds come from the background (stage 29d)
    CHECK(loopPlayer.takePeak() == 0.0f);  // no block computed yet
    CHECK(firstValue(engine.generator) == 0.5f);
    CHECK(loopPlayer.takePeak() == 0.5f);
    CHECK(loopPlayer.takePeak() == 0.0f);  // the query resets it

    // two tracks on the same beat add up: the sum goes above 1 (L6 a)
    Loop loudness = playLoop({1, 0, 0, 0});
    loudness.pattern[0].lanes.push_back({QStringLiteral("B"), QStringLiteral("C:/s/b.wav"), 1.0, 0.0, false});
    loudness.pattern[0].lanes.push_back({QStringLiteral("C"), QStringLiteral("C:/s/c.wav"), 1.0, 0.0, false});
    loudness.pattern[0].rows = {{1, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}};
    loopPlayer.setLoop(loudness);
    REQUIRE(loopPlayer.start(engine, player));  // from the start
    loopPlayer.waitForTones();  // the sounds come from the background (stage 29d)
    (void)firstValue(engine.generator);
    CHECK(loopPlayer.takePeak() == doctest::Approx(1.5f));
}

TEST_CASE("Loop panel: Play pattern plays one pattern alone and Play the whole loop again")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    LoopSettings settings;

    QDir rootFolder = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) rootFolder.cdUp();
    const QString example = rootFolder.filePath(QStringLiteral("asset/loop/drums_demo.lvloop"));
    REQUIRE(QFileInfo::exists(example));

    ServiceContainer services;
    services.registerSingleton<IAudioEngine>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeLoopEngine); });
    services.registerSingleton<IAudioPlayer>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new PlaybackPlayer); });
    IAudioPlayer* player = services.tryResolve<IAudioPlayer>();
    REQUIRE(player != nullptr);
    player->play();

    LoopPanel panel(services);  // not shown: no window
    REQUIRE(panel.load(example));
    auto* play = panel.findChild<QPushButton*>(QStringLiteral("loopPlay"));
    REQUIRE(play != nullptr);
    REQUIRE(panel.loop().pattern.size() >= 2);
    const Pattern basis = panel.loop().pattern[0];

    CHECK_FALSE(panel.playPattern(QStringLiteral("gibt es nicht")));
    CHECK_FALSE(panel.loopPlayer().isPlaying());

    REQUIRE(panel.playPattern(basis.name));
    CHECK(panel.loopPlayer().isPlaying());
    CHECK(panel.soloPattern() == basis.name);
    CHECK(play->text() == QStringLiteral("Stop"));
    CHECK_FALSE(player->isPlaying());
    // what plays is a loop of one channel with one clip of this pattern, as long as the pattern
    const Loop& alone = panel.loopPlayer().loop();
    REQUIRE(alone.pattern.size() == 1);
    CHECK(alone.pattern[0] == basis);
    REQUIRE(alone.channels.size() == 1);
    REQUIRE(alone.channels[0].clips.size() == 1);
    CHECK(alone.passBars() == basis.bars);
    CHECK(alone.bpm == panel.loop().bpm);
    CHECK(panel.loop().channels.size() == 2);  // the panel's loop stays as it is

    // Play in the panel stops; after that Play plays the whole loop
    play->click();
    CHECK_FALSE(panel.loopPlayer().isPlaying());
    CHECK(panel.soloPattern().isEmpty());
    CHECK(panel.loopPlayer().loop() == panel.loop());
    CHECK(player->isPlaying());
    REQUIRE(panel.playPattern(basis.name));
    REQUIRE(panel.play());
    CHECK(panel.soloPattern().isEmpty());
    CHECK(panel.loopPlayer().loop() == panel.loop());
    panel.stop();
}

// =============================================================================
// Stage 7: a loop as a clip in the audio channel of the composer (Loop_Konzept §4e)
// =============================================================================

namespace
{

/// A composition with one audio channel and one clip of this file.
lumi::composer::Composition withClip(const QString& file, std::int64_t start, std::int64_t end,
                                    std::int64_t onset = 0)
{
    lumi::composer::Clip clip;
    clip.file = file;
    clip.startMs = start;
    clip.endMs = end;
    clip.onsetMs = onset;
    lumi::composer::Channel channel;
    channel.kind = lumi::composer::ChannelKind::Audio;
    channel.name = QStringLiteral("A1");
    channel.clips = {clip};
    lumi::composer::Composition k;
    k.channels = {channel};
    return k;
}

/// The position of the sound generator within the pass, in milliseconds.
double positionMs(const FakeLoopEngine& engine)
{
    const auto* generator = dynamic_cast<const SoundGenerator*>(engine.generator);
    REQUIRE(generator != nullptr);
    return 1000.0 * static_cast<double>(generator->positionInPass()) / engine.getSampleRate();
}

}  // namespace

TEST_CASE("Loop in the Composer: a loop clip is a sound generator in the mixer; it repeats and counts as a song")
{
    using lumi::composer::AudioRouting;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    // 4 bars of one beat, 4 steps per beat, 120 BPM: a pass lasts 2000 ms
    Loop loop = playLoop({1, 0, 0, 0});
    loop.tags.title = QStringLiteral("Mein Beat");
    loop.tags.artist = QStringLiteral("Ich");
    loop.tags.album = QStringLiteral("Erste Loops");
    loop.tags.year = QStringLiteral("2026");
    loop.tags.text = QStringLiteral("la la");
    const QString filePath = folder.filePath(QStringLiteral("beat.lvloop"));
    REQUIRE(saveLoop(loop, filePath));

    FakeLoopEngine engine;
    PlaybackPlayer player;
    AudioRouting routing;
    REQUIRE(routing.apply(engine, player));
    // the clip runs from 1000 to 6000: two and a half passes
    const lumi::composer::Composition k = withClip(filePath, 1000, 6000);

    SUBCASE("Pre-roll; entry; jump beyond the pass; end")
    {
        // in the pre-roll: the source is already in the mixer, paused; nobody reports a song yet
        AudioRouting::Result e = routing.bar(k, 0, true);
        routing.waitForTones();  // the sounds come from the background (stage 29e)
        CHECK(routing.sources() == 1);
        CHECK(routing.loops() == 1);
        REQUIRE(engine.generator != nullptr);
        CHECK(engine.stream(engine.generatorSource).holds);
        CHECK_FALSE(e.hasSong);
        CHECK(engine.number(QStringLiteral("generator")) == 1);
        CHECK(engine.decoded == QStringList{QStringLiteral("C:/s/a.wav")});  // its sound is loaded

        // the entry: it runs, from the start, and is the running song, with the tags of the file
        e = routing.bar(k, 1000, true);
        CHECK_FALSE(engine.stream(engine.generatorSource).holds);
        CHECK(positionMs(engine) == doctest::Approx(0.0));
        REQUIRE(e.hasSong);
        REQUIRE(e.songChanged);
        CHECK(e.song.filePath == filePath);
        CHECK(e.song.title == QStringLiteral("Mein Beat"));
        CHECK(e.song.artist == QStringLiteral("Ich"));
        CHECK(e.song.album == QStringLiteral("Erste Loops"));
        CHECK(e.song.year == QStringLiteral("2026"));
        CHECK(e.song.lyricsPlain == QStringLiteral("la la"));
        CHECK(e.song.durationMs == 2000);
        CHECK(e.songDurationMs == 2000);
        CHECK(e.songPositionMs == 0);
        CHECK(e.songRunning);

        // the same song at the next timer tick: not reported again
        e = routing.bar(k, 1033, true);
        CHECK(e.hasSong);
        CHECK_FALSE(e.songChanged);

        // a jump of the clock into the second pass: 3500 ms in the clip are 1500 ms in the loop
        e = routing.bar(k, 4500, true);
        CHECK(positionMs(engine) == doctest::Approx(1500.0).epsilon(0.001));
        CHECK(e.songPositionMs == 1500);
        CHECK(e.songDurationMs == 2000);
        CHECK(routing.repositionCount() == 0);  // a jump is not a drift

        // behind the clip: the source goes
        e = routing.bar(k, 6100, true);
        CHECK(routing.sources() == 0);
        CHECK(engine.generator == nullptr);
        CHECK_FALSE(e.hasSong);
    }

    SUBCASE("if the sound generator runs away from the clock it is repositioned like a song (T1 a)")
    {
        (void)routing.bar(k, 1000, true);
        // the fake engine computes nothing: the sound generator stands still, the clock runs
        for (std::int64_t position = 1033; position <= 1490; position += 33) (void)routing.bar(k, position, true);
        CHECK(routing.repositionCount() == 0);  // no check during the grace period
        for (std::int64_t position = 1500; position <= 1800; position += 33) (void)routing.bar(k, position, true);
        CHECK(routing.repositionCount() >= 1);
        // it was set to the position of the clock in the loop
        CHECK(positionMs(engine) > 500.0);
        CHECK(positionMs(engine) <= 800.0);
    }

    SUBCASE("the onset: the clip begins in the middle of the pass")
    {
        const lumi::composer::Composition withOnset = withClip(filePath, 1000, 6000, 500);
        AudioRouting::Result e = routing.bar(withOnset, 1000, true);
        CHECK(positionMs(engine) == doctest::Approx(500.0).epsilon(0.001));
        CHECK(e.songPositionMs == 500);
        // after 1700 ms in the clip: 2200 ms in the loop, so 200 ms into the second pass
        e = routing.bar(withOnset, 1000, false);
        e = routing.bar(withOnset, 2700, false);
        CHECK(positionMs(engine) == doctest::Approx(200.0).epsilon(0.001));
        CHECK(e.songPositionMs == 200);
        CHECK_FALSE(e.songRunning);  // the clock is stopped
    }

    SUBCASE("if the Loop panel has the file open the clip plays its version and follows it (L7 a)")
    {
        AudioRouting::Result e = routing.bar(k, 1000, true);
        routing.waitForTones();  // the sounds come from the background (stage 29e)
        REQUIRE(e.songChanged);
        e = routing.bar(k, 1400, true);
        CHECK_FALSE(e.songChanged);

        // the panel reports a version with another title and double tempo (pass 1000 ms)
        Loop open = loop;
        open.tags.title = QStringLiteral("Neuer Titel");
        open.bpm = 240.0;
        reportOpen(filePath, open);
        e = routing.bar(k, 1433, true);
        REQUIRE(e.songChanged);  // it has a different name now: reported again
        CHECK(e.song.title == QStringLiteral("Neuer Titel"));
        CHECK(e.song.durationMs == 1000);
        CHECK(e.songDurationMs == 1000);
        // the same position of the clock lies elsewhere in the loop: 433 ms in the clip are 433 ms in the shorter pass
        CHECK(positionMs(engine) == doctest::Approx(433.0).epsilon(0.01));
        CHECK(engine.number(QStringLiteral("generator")) == 1);  // the same source, no new sound generator
        CHECK(engine.decoded.size() == 1);                   // the sounds are the same: nothing loaded again

        // a report without a change, and one for another file: nothing happens
        reportOpen(filePath, open);
        e = routing.bar(k, 1466, true);
        CHECK_FALSE(e.songChanged);
        Loop foreign = loop;
        foreign.tags.title = QStringLiteral("Fremd");
        reportOpen(folder.filePath(QStringLiteral("anderer.lvloop")), foreign);
        e = routing.bar(k, 1500, true);
        CHECK_FALSE(e.songChanged);
        reportOpen({}, {});  // clean up: the store applies to the whole program

        // a new source (after an end) reads the file again
        (void)routing.bar(k, 9000, true);
        CHECK(engine.generator == nullptr);
        e = routing.bar(k, 2000, true);
        REQUIRE(e.songChanged);
        CHECK(e.song.title == QStringLiteral("Mein Beat"));
        CHECK(e.song.durationMs == 2000);
    }

    SUBCASE("a file that is no loop or is missing: one attempt and then silence")
    {
        const lumi::composer::Composition missing = withClip(folder.filePath(QStringLiteral("fehlt.lvloop")), 0, 4000);
        AudioRouting::Result e = routing.bar(missing, 100, true);
        CHECK(routing.sources() == 0);
        CHECK(routing.loops() == 0);
        CHECK(engine.generator == nullptr);
        e = routing.bar(missing, 133, true);
        CHECK(engine.number(QStringLiteral("generator")) == 0);
    }

    SUBCASE("Stage 29e: if tones are missing only they are silent (D); after a change the previous version sounds (C)")
    {
        // D: the clip begins, its sound is still being computed; the sound generator runs, silent
        engine.hold = true;
        (void)routing.bar(k, 1000, true);
        AudioRouting::Preparation v = routing.preparation();
        CHECK(v.total == 1);
        CHECK(v.doneCount == 0);
        CHECK(v.gaps);
        REQUIRE(engine.generator != nullptr);
        CHECK(firstValue(engine.generator) == 0.0f);
        engine.hold = false;
        routing.waitForTones();
        CHECK(routing.preparation().total == 0);

        // C: the panel reports a version with another sound; until it is there, the previous one sounds
        Loop open = loop;
        open.pattern[0].lanes[0].sound = QStringLiteral("C:/s/b.wav");
        engine.hold = true;
        reportOpen(filePath, open);
        (void)routing.bar(k, 1033, true);
        v = routing.preparation();
        CHECK(v.total == 1);
        CHECK_FALSE(v.gaps);
        engine.hold = false;
        routing.waitForTones();
        CHECK(routing.preparation().total == 0);
        CHECK(engine.decoded.contains(QStringLiteral("C:/s/b.wav")));
        reportOpen({}, {});
    }

    SUBCASE("without a title in the tags the file name applies")
    {
        Loop without = playLoop({1, 0, 0, 0});
        const QString nameless = folder.filePath(QStringLiteral("Drums am Abend.lvloop"));
        REQUIRE(saveLoop(without, nameless));
        const AudioRouting::Result e = routing.bar(withClip(nameless, 0, 4000), 0, true);
        REQUIRE(e.songChanged);
        CHECK(e.song.title == QStringLiteral("Drums am Abend"));
        CHECK(e.song.artist.isEmpty());
    }

    routing.releaseHold();
    CHECK(engine.generator == nullptr);
}

TEST_CASE("S127 7a Loop panel: Play of the whole loop reports it as the current song; Play pattern does not; Stop gives back")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    LoopSettings settings;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());

    // a loop with tags and two patterns
    Loop loop = playLoop({1, 0, 0, 0});
    loop.tags.title = QStringLiteral("Mein Beat");
    loop.tags.artist = QStringLiteral("Ich");
    loop.tags.text = QStringLiteral("la la");
    Pattern two = loop.pattern[0];
    two.name = QStringLiteral("N");
    loop.pattern.push_back(two);
    const QString filePath = folder.filePath(QStringLiteral("beat.lvloop"));
    REQUIRE(saveLoop(loop, filePath));

    ServiceContainer services;
    services.registerSingleton<IEventBus>([](ServiceContainer&) { return std::make_unique<EventBus>(); });
    services.registerSingleton<IAudioEngine>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeLoopEngine); });
    services.registerSingleton<IAudioPlayer>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new PlaybackPlayer); });
    IEventBus* bus = services.tryResolve<IEventBus>();
    REQUIRE(bus != nullptr);
    std::vector<TrackInfo> songs;
    std::vector<int> positions;
    std::vector<PlaybackState> states;
    const auto songSubscription = bus->subscribeScoped<TrackChangedEvent>([&](const TrackChangedEvent& e) { songs.push_back(e.track); });
    const auto positionSubscription =
        bus->subscribeScoped<PlaybackPositionEvent>([&](const PlaybackPositionEvent& e) { positions.push_back(e.positionMs); });
    const auto stateSubscription =
        bus->subscribeScoped<PlaybackStateEvent>([&](const PlaybackStateEvent& e) { states.push_back(e.state); });
    const auto bars = [] {
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < 150) QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    };

    LoopPanel panel(services);  // not shown: the timer runs all the same
    REQUIRE(panel.load(filePath));
    bars();
    CHECK(songs.empty());  // nothing plays: nothing reported
    CHECK(runningLoop() == nullptr);

    // --- Play: the loop is the running song, with its tags; "running", the position
    REQUIRE(panel.play());
    bars();
    REQUIRE(songs.size() == 1);
    CHECK(songs[0].filePath == filePath);
    CHECK(songs[0].title == QStringLiteral("Mein Beat"));
    CHECK(songs[0].artist == QStringLiteral("Ich"));
    CHECK(songs[0].lyricsPlain == QStringLiteral("la la"));
    CHECK(songs[0].durationMs == static_cast<int>(std::lround(panel.loop().passMs())));
    REQUIRE(runningLoop() != nullptr);
    CHECK(runningLoop()->title == QStringLiteral("Mein Beat"));
    // the player panel, visible only now, shows it as "Loop - <title>"
    PlayerPanel playerPanel(services);
    testwindow::placeWindow(playerPanel);
    playerPanel.show();
    QCoreApplication::processEvents();
    const auto loopTitle = [&]() -> QString {
        for (const QLabel* l : playerPanel.findChildren<QLabel*>())
            if (l->text().startsWith(QStringLiteral("Loop - "))) return l->text();
        return {};
    };
    CHECK(loopTitle() == QStringLiteral("Loop - Mein Beat"));
    REQUIRE_FALSE(states.empty());
    CHECK(states.back() == PlaybackState::Playing);
    CHECK_FALSE(positions.empty());
    // a jump: the position comes along
    panel.setStartPosition(8);  // 8 of 16 steps = the middle of the pass
    bars();
    CHECK(positions.back() == static_cast<int>(std::lround(panel.loop().passMs() / 2.0)));
    CHECK(songs.size() == 1);  // the same song: not again

    // --- other tags: reported again
    LoopTags newTags = panel.loop().tags;
    newTags.title = QStringLiteral("Anders");
    panel.setTags(newTags);
    bars();
    REQUIRE(songs.size() == 2);
    CHECK(songs[1].title == QStringLiteral("Anders"));
    CHECK(loopTitle() == QStringLiteral("Loop - Anders"));  // the panel listens on the bus as well

    // --- Play pattern: preview; the player's song counts again
    REQUIRE(panel.playPattern(QStringLiteral("N")));
    bars();
    REQUIRE(songs.size() == 3);
    CHECK(songs[2].filePath == QStringLiteral("song"));  // the player's title
    CHECK(runningLoop() == nullptr);
    CHECK(states.back() == PlaybackState::Paused);

    // --- Play again, then Stop: back to the player
    REQUIRE(panel.play());
    bars();
    REQUIRE(songs.size() == 4);
    CHECK(songs[3].title == QStringLiteral("Anders"));
    panel.stop();
    bars();
    REQUIRE(songs.size() == 5);
    CHECK(songs[4].filePath == QStringLiteral("song"));
    CHECK(runningLoop() == nullptr);
    CHECK(loopTitle().isEmpty());  // the player's title again

    // --- a loop without a file does not report itself
    panel.fresh();
    const std::size_t previous = songs.size();
    if (panel.play()) bars();
    CHECK(songs.size() == previous);
    CHECK(runningLoop() == nullptr);
    panel.stop();
}

TEST_CASE("S127 Loop 3b in the Composer: a loop with effects — the sound generator of the clip carries them")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};  // the bundled instruments
    using namespace lumi::composer;
    QDir rootFolder = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) rootFolder.cdUp();
    const QString filePath = rootFolder.filePath(QStringLiteral("asset/loop/effects_demo.lvloop"));
    Loop withFx;
    REQUIRE(loadLoop(filePath, withFx));
    // the position at which a clip with effects plays
    int startBar = -1;
    for (const auto& channel : withFx.channels)
        for (const LoopClip& c : channel.clips)
            if (c.effectsActive() && startBar < 0) startBar = c.startBar;
    REQUIRE(startBar >= 0);
    const double msPerBar = withFx.passMs() / withFx.passBars();

    FakeLoopEngine engine;
    PlaybackPlayer player;
    AudioRouting routing;
    REQUIRE(routing.apply(engine, player));
    const auto at = static_cast<std::int64_t>(std::llround(startBar * msPerBar));
    const Composition k = withClip(filePath, 0, 120000);
    (void)routing.bar(k, at, true);
    // the sounds come from the background (stage 29e); only the next timer tick switches over;
    // without that the clip would play silent if no earlier case had filled the tone cache
    routing.waitForTones();
    (void)routing.bar(k, at, true);
    REQUIRE(routing.loops() == 1);
    const auto* generator = dynamic_cast<const SoundGenerator*>(engine.generator);
    REQUIRE(generator != nullptr);
    const auto program = generator->program();
    REQUIRE(program != nullptr);
    CHECK(program->effects != nullptr);  // the effects of the clips are in the composer's program
    CHECK_FALSE(program->procedure.buses.empty());
    // it computes: at the position of a clip with effects sound comes out, and nothing is broken
    std::vector<float> block(2 * 4096, 0.0f);
    float peak = 0.0f;
    int broken = 0;
    for (int i = 0; i < 20; ++i)
    {
        engine.generator->render(block.data(), 4096);
        for (float x : block)
        {
            if (!std::isfinite(x)) ++broken;
            peak = std::max(peak, std::abs(x));
        }
    }
    CHECK(broken == 0);
    CHECK(peak > 0.0f);
    routing.releaseHold();
}

TEST_CASE("S127 W2 Loop in the Composer: the position per loop for panel and editors — the loudest clip; -1 without one")
{
    using namespace lumi::composer;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString filePath = folder.filePath(QStringLiteral("beat.lvloop"));
    REQUIRE(saveLoop(playLoop({1, 0, 0, 0}), filePath));  // a pass is 2000 ms

    // A1: the loop 1000–6000 at full level; A2: the same loop 3000–8000, from 300 ms, half as loud
    Composition k = withClip(filePath, 1000, 6000);
    lumi::composer::Channel second = k.channels[0];
    second.name = QStringLiteral("A2");
    second.clips[0].startMs = 3000;
    second.clips[0].endMs = 8000;
    second.clips[0].onsetMs = 300;
    second.clips[0].baseLevel = 0.5;
    k.channels.push_back(second);

    FakeLoopEngine engine;
    PlaybackPlayer player;
    AudioRouting routing;
    CHECK(routing.loopPositionMs(filePath) == -1.0);  // does not lead yet
    REQUIRE(routing.apply(engine, player));
    (void)routing.bar(k, 0, true);
    CHECK(routing.loopPositionMs(filePath) == -1.0);  // in the pre-roll: no clip at the position yet
    (void)routing.bar(k, 2500, true);
    CHECK(routing.loopPositionMs(filePath) == doctest::Approx(1500.0));
    // the spelling of the path does not count
    CHECK(routing.loopPositionMs(QDir::toNativeSeparators(filePath)) == doctest::Approx(1500.0));
    CHECK(routing.loopPositionMs(folder.filePath(QStringLiteral("anderer.lvloop"))) == -1.0);
    CHECK(routing.loopPositionMs({}) == -1.0);

    // both play: A1 at 2500 in the clip = 500 in the pass, A2 at 500 + 300 = 800; A1 is louder
    (void)routing.bar(k, 3500, true);
    CHECK(routing.loopPositionMs(filePath) == doctest::Approx(500.0));
    // S130 W8 a: both positions, the loudest first
    REQUIRE(routing.loopPositionsMs(filePath).size() == 2);
    CHECK(routing.loopPositionsMs(filePath)[0] == doctest::Approx(500.0));
    CHECK(routing.loopPositionsMs(filePath)[1] == doctest::Approx(800.0));
    // now A2 is louder
    k.channels[0].clips[0].baseLevel = 0.4;
    k.channels[1].clips[0].baseLevel = 1.0;
    (void)routing.bar(k, 3533, true);
    CHECK(routing.loopPositionMs(filePath) == doctest::Approx(833.0));
    REQUIRE(routing.loopPositionsMs(filePath).size() == 2);
    CHECK(routing.loopPositionsMs(filePath)[1] == doctest::Approx(533.0));
    // the gain does not count (W2 a: the level curve)
    k.channels[0].clips[0].gainDb = 24.0;
    (void)routing.bar(k, 3566, true);
    CHECK(routing.loopPositionMs(filePath) == doctest::Approx(866.0));
    // only A2 left: behind the end of A1
    (void)routing.bar(k, 7000, true);
    CHECK(routing.loopPositionMs(filePath) == doctest::Approx(300.0));  // 4000 + 300 = 4300 → 300
    CHECK(routing.loopPositionsMs(filePath).size() == 1);
    // none after that, and none when released either
    (void)routing.bar(k, 9000, true);
    CHECK(routing.loopPositionMs(filePath) == -1.0);
    (void)routing.bar(k, 2500, true);
    routing.releaseHold();
    CHECK(routing.loopPositionMs(filePath) == -1.0);
}

TEST_CASE("S127 W1 W3 Loop panel: the marker in the editors during Play of the arrangement; Scroll with playhead")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    LoopSettings settings;

    QDir rootFolder = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) rootFolder.cdUp();
    const QString example = rootFolder.filePath(QStringLiteral("asset/loop/drums_demo.lvloop"));
    REQUIRE(QFileInfo::exists(example));

    ServiceContainer services;
    services.registerSingleton<IAudioEngine>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeLoopEngine); });
    services.registerSingleton<IAudioPlayer>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new PlaybackPlayer); });

    LoopPanel panel(services);  // not shown: no window
    REQUIRE(panel.load(example));
    const Loop& loop = panel.loop();
    const int perBar = loop.stepsPerBar();
    // drums_demo: in Drums Grund (bars 1–4), Fill (5–8), Grund (9–12), Break (13–16)
    const LoopClip& secondBase = loop.channels[0].clips[2];
    REQUIRE(secondBase.pattern == loop.channels[0].clips[0].pattern);
    const QString reason = secondBase.pattern;
    const QString fill = loop.channels[0].clips[1].pattern;
    REQUIRE(panel.openEditor(reason, false));
    DrumEditor* editor = panel.editor();
    REQUIRE(editor != nullptr);
    auto* play = editor->findChild<QPushButton*>(QStringLiteral("drumPlay"));

    // the check box: present, on by default, remembered
    auto* followPlayhead = panel.findChild<QCheckBox*>(QStringLiteral("loopScrollWithPlayhead"));
    REQUIRE(followPlayhead != nullptr);
    CHECK(followPlayhead->isChecked());
    followPlayhead->setChecked(false);
    CHECK_FALSE(QSettings().value(QStringLiteral("loop/scrollWithPlayhead")).toBool());
    followPlayhead->setChecked(true);

    // nothing plays: no marker
    panel.showStatusNow();
    CHECK(editor->grid()->marker() < 0.0);

    // Play of the whole loop, the position in bar 10, step 4: in the second clip Grund
    REQUIRE(panel.play());
    const int position = (secondBase.startBar + 1) * perBar + 3;
    panel.setStartPosition(position);
    panel.showStatusNow();
    CHECK(panel.loopPlayer().positionSteps() == doctest::Approx(position));
    CHECK(panel.barRuler()->isPlaying());
    // the cascade (W1 a, addition Patrik): the editor shows the position in the pattern, without Play pattern
    CHECK(editor->grid()->marker() == doctest::Approx(perBar + 3));
    if (play != nullptr) CHECK(play->text() == QStringLiteral("Play pattern"));
    CHECK(panel.barRuler()->followPlayhead() != lumi::ui::Axis::FollowPlayhead::Off);
    // another pattern in the editor: it does not play at this position
    REQUIRE(panel.openEditor(fill, false));
    panel.showStatusNow();
    CHECK(editor->grid()->marker() < 0.0);
    // without the check box the timeline does not scroll along
    followPlayhead->setChecked(false);
    panel.showStatusNow();
    CHECK(panel.barRuler()->followPlayhead() == lumi::ui::Axis::FollowPlayhead::Off);
    panel.stop();
    panel.showStatusNow();
    CHECK(editor->grid()->marker() < 0.0);
}

TEST_CASE("S130 W8 a Loop panel: if the Composer plays the same loop several times the softer clips are paler — in axis and editor")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    LoopSettings settings;

    QDir rootFolder = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) rootFolder.cdUp();
    const QString example = rootFolder.filePath(QStringLiteral("asset/loop/drums_demo.lvloop"));
    REQUIRE(QFileInfo::exists(example));

    ServiceContainer services;
    services.registerSingleton<IAudioEngine>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeLoopEngine); });
    services.registerSingleton<IAudioPlayer>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new PlaybackPlayer); });

    LoopPanel panel(services);  // not shown: no window
    REQUIRE(panel.load(example));
    const Loop& loop = panel.loop();
    const int perBar = loop.stepsPerBar();
    // drums_demo: in Drums Grund (bars 1–4), Fill (5–8), Grund (9–12), Break (13–16)
    const QString reason = loop.channels[0].clips[0].pattern;
    REQUIRE(loop.channels[0].clips[2].pattern == reason);
    REQUIRE(panel.openEditor(reason, false));
    DrumEditor* editor = panel.editor();
    REQUIRE(editor != nullptr);

    // the composer plays this loop three times at once: the loudest in bar 10, step 4
    // (second Grund), softer in bar 2, step 2 (first Grund) and in bar 6 (Fill)
    const double msPerStep = 1000.0 / loop.stepsFromMs(1000.0);
    const double loudest = 9 * perBar + 3;
    const double softBase = 1 * perBar + 1;
    const double softFill = 5 * perBar;
    const QString file = panel.file();
    lumi::loop::setComposerQueries(
        {[] { return true; },
         [&](const QString& asked) {
             return asked == file ? std::vector<double>{loudest * msPerStep, softBase * msPerStep,
                                                           softFill * msPerStep}
                                     : std::vector<double>{};
         },
         [] { return false; }});
    panel.showStatusNow();

    // the timeline: the marker at the loudest one, the two others fainter
    CHECK(panel.barRuler()->isPlaying());
    const std::vector<double>& beside = panel.barRuler()->secondaryPositionSteps();
    REQUIRE(beside.size() == 2);
    CHECK(beside[0] == doctest::Approx(softBase));
    CHECK(beside[1] == doctest::Approx(softFill));
    // the editor (Grund): the marker in the second clip Grund, the position in the first one faint; Fill does not lie
    // in Grund
    CHECK(editor->grid()->marker() == doctest::Approx(perBar + 3));
    REQUIRE(editor->grid()->secondaryMarkers().size() == 1);
    CHECK(editor->grid()->secondaryMarkers()[0] == doctest::Approx(perBar + 1));

    const QString image = qEnvironmentVariable("LUMIVIZ_LOOP_W8_IMAGE");
    if (!image.isEmpty())
    {
        panel.barRuler()->resize(900, 220);
        CHECK(panel.barRuler()->grab().save(image));
        editor->resize(900, 360);
        CHECK(editor->grab().save(QFileInfo(image).path() + QLatin1Char('/') + QFileInfo(image).completeBaseName() +
                                  QStringLiteral("_editor.png")));
    }

    // if it plays it only once: no faint markers any more
    lumi::loop::setComposerQueries(
        {[] { return true; },
         [&](const QString&) { return std::vector<double>{loudest * msPerStep}; },
         [] { return false; }});
    panel.showStatusNow();
    CHECK(panel.barRuler()->secondaryPositionSteps().empty());
    CHECK(editor->grid()->secondaryMarkers().empty());
    CHECK(editor->grid()->marker() == doctest::Approx(perBar + 3));
    // and not at all: no marker
    lumi::loop::setComposerQueries({});
    panel.showStatusNow();
    CHECK_FALSE(panel.barRuler()->isPlaying());
    CHECK(editor->grid()->marker() < 0.0);
    CHECK(editor->grid()->secondaryMarkers().empty());
}

TEST_CASE("S130 W8-2 a Loop panel: if a pattern lies in two channels at once the editor shows both positions — the clip begun last at full strength")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    LoopSettings settings;
    lumi::loop::setComposerQueries({});  // the composer does not play

    QDir rootFolder = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) rootFolder.cdUp();
    const QString example = rootFolder.filePath(QStringLiteral("asset/loop/drums_demo.lvloop"));
    REQUIRE(QFileInfo::exists(example));

    ServiceContainer services;
    services.registerSingleton<IAudioEngine>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeLoopEngine); });
    services.registerSingleton<IAudioPlayer>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new PlaybackPlayer); });

    // as in sichttest 11 (beat_A): Grund in Drums from bar 1, and in Percussion from bar 2
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Loop templateValue;
    REQUIRE(lumi::loop::loadLoop(example, templateValue));
    const QString reason = templateValue.channels[0].clips[0].pattern;
    REQUIRE(templateValue.channels.size() >= 2);
    templateValue.channels[1].clips.push_back({reason, 1, 1});
    templateValue.sanitize();
    const QString file = folder.filePath(QStringLiteral("doppelt.lvloop"));
    REQUIRE(lumi::loop::saveLoop(templateValue, file));

    LoopPanel panel(services);  // not shown: no window
    REQUIRE(panel.load(file));
    const int perBar = panel.loop().stepsPerBar();
    REQUIRE(panel.openEditor(reason, false));
    DrumEditor* editor = panel.editor();
    REQUIRE(editor != nullptr);

    // Play of the whole loop, bar 3, step 13: in Drums bar 3 of the pattern, in Percussion bar 2
    REQUIRE(panel.play());
    panel.setStartPosition(2 * perBar + 12);
    panel.showStatusNow();
    // (the loop player runs on for a few microseconds between setting and asking)
    CHECK(editor->grid()->marker() == doctest::Approx(perBar + 12).epsilon(0.01));  // Percussion, started last
    REQUIRE(editor->grid()->secondaryMarkers().size() == 1);
    CHECK(editor->grid()->secondaryMarkers()[0] == doctest::Approx(2 * perBar + 12).epsilon(0.01));  // Drums, fainter
    // in bar 1 there is only the clip in Drums: one marker
    panel.setStartPosition(5);
    panel.showStatusNow();
    CHECK(editor->grid()->marker() == doctest::Approx(5).epsilon(0.01));
    CHECK(editor->grid()->secondaryMarkers().empty());
    panel.stop();
    panel.showStatusNow();
    CHECK(editor->grid()->marker() < 0.0);
    CHECK(editor->grid()->secondaryMarkers().empty());
}

TEST_CASE("Loop in the Composer: a loop clip has no end — the composition leaves it its length")
{
    using namespace lumi::composer;
    // a loop and a song, both longer than their source (2000 ms)
    Composition k = withClip(QStringLiteral("C:/x/beat.lvloop"), 0, 9000);
    Clip song;
    song.file = QStringLiteral("C:/x/lied.mp3");
    song.startMs = 10000;
    song.endMs = 19000;
    k.channels[0].clips.push_back(song);
    CHECK(isLoop(QStringLiteral("C:/x/beat.lvloop")));
    CHECK(isLoop(QStringLiteral("C:/x/BEAT.LVLOOP")));
    CHECK_FALSE(isLoop(QStringLiteral("C:/x/lied.mp3")));

    k.completeAudio([](const QString&) -> std::int64_t { return 2000; });
    // the song is shortened to its length, the loop stays and carries no song length
    CHECK(k.channels[0].clips[0].endMs == 9000);
    CHECK(k.channels[0].clips[0].sourceMs == 0);
    CHECK(k.channels[0].clips[1].endMs == 12000);
    CHECK(k.channels[0].clips[1].sourceMs == 2000);

    // a new loop clip is one pass long and can be dragged to any longer length
    lumi::composer::Channel empty;
    empty.kind = ChannelKind::Audio;
    k.channels.push_back(empty);
    REQUIRE(insertSong(k, 1, QStringLiteral("C:/x/beat.lvloop"), 3000, 2000) == 0);
    CHECK(k.channels[1].clips[0].startMs == 3000);
    CHECK(k.channels[1].clips[0].endMs == 5000);
    CHECK(k.channels[1].clips[0].sourceMs == 0);
    REQUIRE(dragEdge(k, 1, 0, false, 30000) == 0);
    CHECK(k.channels[1].clips[0].endMs == 30000);
    // a song beside it stops at its length
    REQUIRE(insertSong(k, 1, QStringLiteral("C:/x/lied.mp3"), 40000, 2000) == 1);
    REQUIRE(dragEdge(k, 1, 1, false, 60000) == 1);
    CHECK(k.channels[1].clips[1].endMs == 42000);
    k.channels.pop_back();

    // via the file: the same
    const QJsonObject json = asJson(k);
    Composition loaded;
    REQUIRE(fromJson(json, loaded, {}, nullptr, [](const QString&) -> std::int64_t { return 2000; }));
    REQUIRE(loaded.channels.size() == 1);
    REQUIRE(loaded.channels[0].clips.size() == 2);
    CHECK(loaded.channels[0].clips[0].endMs == 9000);
    CHECK(loaded.channels[0].clips[0].sourceMs == 0);
}

// =============================================================================
// Stage 29d: Play waits for the tones (H2 a, TV5 a, TV6 a)
// =============================================================================

TEST_CASE("Loop player 29d: Play waits silently until the tones are there — Stop cancels")
{
    FakeLoopEngine engine;
    PlaybackPlayer player;
    LoopPlayer loopPlayer;
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}));
    engine.hold = true;
    REQUIRE(loopPlayer.start(engine, player));
    CHECK(loopPlayer.isPlaying());
    CHECK(loopPlayer.isWaiting());
    CHECK(loopPlayer.isPreparing());
    CHECK(loopPlayer.toPrepare() == 1);
    CHECK(loopPlayer.prepared() == 0);
    REQUIRE(engine.generator != nullptr);
    CHECK(firstValue(engine.generator) == 0.0f);  // silent while computing
    CHECK(loopPlayer.jumpTo(2.0));                  // remembered: it starts there
    loopPlayer.bar();
    CHECK(loopPlayer.isWaiting());

    engine.hold = false;
    loopPlayer.waitForTones();
    CHECK_FALSE(loopPlayer.isWaiting());
    CHECK_FALSE(loopPlayer.isPreparing());
    CHECK(loopPlayer.positionSteps() == doctest::Approx(2.0));
    REQUIRE(loopPlayer.start(engine, player));  // from the start
    CHECK(firstValue(engine.generator) == 0.5f);
    loopPlayer.stop();

    // Stop while computing: nothing plays, nothing waits
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}, QStringLiteral("C:/s/c.wav")));
    engine.hold = true;
    REQUIRE(loopPlayer.start(engine, player));
    CHECK(loopPlayer.isWaiting());
    loopPlayer.stop();
    CHECK_FALSE(loopPlayer.isPlaying());
    CHECK_FALSE(loopPlayer.isWaiting());
    CHECK_FALSE(loopPlayer.isPreparing());
    engine.hold = false;  // the discarded job runs out; the loop player waits for it at the end
}

TEST_CASE("Loop player 29d: an edit during playback — the old tones sound until the new ones are there")
{
    FakeLoopEngine engine;
    PlaybackPlayer player;
    LoopPlayer loopPlayer;
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}));
    REQUIRE(loopPlayer.start(engine, player));
    loopPlayer.waitForTones();
    CHECK(firstValue(engine.generator) == 0.5f);

    engine.hold = true;
    loopPlayer.setLoop(playLoop({0.5, 0, 0, 0}, QStringLiteral("C:/s/b.wav")));
    CHECK(loopPlayer.isPreparing());
    CHECK_FALSE(loopPlayer.isWaiting());
    REQUIRE(loopPlayer.start(engine, player));  // from the start: still the previous program
    CHECK(firstValue(engine.generator) == 0.5f);

    engine.hold = false;
    loopPlayer.waitForTones();
    CHECK_FALSE(loopPlayer.isPreparing());
    REQUIRE(loopPlayer.start(engine, player));
    CHECK(firstValue(engine.generator) == 0.25f);  // now the edit
}

TEST_CASE("Loop player 29d: preload — Play finds the tones ready or takes over the job")
{
    FakeLoopEngine engine;
    PlaybackPlayer player;
    {
        LoopPlayer loopPlayer;
        loopPlayer.setLoop(playLoop({1, 0, 0, 0}));
        loopPlayer.preload(engine);
        CHECK(loopPlayer.isPreloading());
        for (int i = 0; i < 2000 && loopPlayer.isPreloading(); ++i)
        {
            loopPlayer.bar();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE_FALSE(loopPlayer.isPreloading());
        CHECK(engine.decoded.size() == 1);
        REQUIRE(loopPlayer.start(engine, player));
        CHECK_FALSE(loopPlayer.isWaiting());  // nothing to compute: it plays at once
        CHECK(firstValue(engine.generator) == 0.5f);
        CHECK(engine.decoded.size() == 1);
    }
    {
        // Play in the middle of preloading: the same job goes on computing, nothing twice
        LoopPlayer loopPlayer;
        loopPlayer.setLoop(playLoop({1, 0, 0, 0}, QStringLiteral("C:/s/d.wav")));
        engine.hold = true;
        loopPlayer.preload(engine);
        REQUIRE(loopPlayer.start(engine, player));
        CHECK(loopPlayer.isWaiting());
        CHECK_FALSE(loopPlayer.isPreloading());
        engine.hold = false;
        loopPlayer.waitForTones();
        CHECK(engine.decoded.count(QStringLiteral("C:/s/d.wav")) == 1);
        CHECK(firstValue(engine.generator) == 0.5f);
    }
}

TEST_CASE("Loop panel 29d: in the place of Bar · Step it says what is being prepared")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    LoopSettings settings;
    QDir rootFolder = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) rootFolder.cdUp();
    const QString example = rootFolder.filePath(QStringLiteral("asset/loop/drums_demo.lvloop"));

    ServiceContainer services;
    services.registerSingleton<IAudioEngine>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeLoopEngine); });
    services.registerSingleton<IAudioPlayer>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new PlaybackPlayer); });
    auto* engine = dynamic_cast<FakeLoopEngine*>(services.tryResolve<IAudioEngine>());
    REQUIRE(engine != nullptr);
    toneCache().clear();  // the kit sounds must not be in memory yet
    {
        LoopPanel panel(services);
        auto* play = panel.findChild<QPushButton*>(QStringLiteral("loopPlay"));
        auto* position = panel.findChild<QLabel*>(QStringLiteral("loopPosition"));
        REQUIRE(play != nullptr);
        REQUIRE(position != nullptr);

        engine->hold = true;
        REQUIRE(panel.load(example));
        CHECK(panel.loopPlayer().isPreloading());  // H1 a: ahead of time on opening
        play->click();
        CHECK(play->text() == QStringLiteral("Stop"));
        CHECK(panel.loopPlayer().isWaiting());
        CHECK_FALSE(panel.loopPlayer().isPreloading());  // Play took over the job
        // LS1 a (S253): the share by compute time; no remaining time without a finished sound
        CHECK(position->text() == QStringLiteral("Preparing sounds… 0 %"));
        auto* beam = panel.findChild<QProgressBar*>(QStringLiteral("loopSoundProgress"));
        REQUIRE(beam != nullptr);
        CHECK(beam->isVisibleTo(&panel));

        engine->hold = false;
        panel.waitForTones();
        CHECK_FALSE(panel.loopPlayer().isWaiting());
        CHECK(position->text() == QStringLiteral("Bar 1 · Step 1"));
        CHECK_FALSE(beam->isVisibleTo(&panel));
        play->click();
        CHECK(play->text() == QStringLiteral("Play"));

        // the drum editor: Play pattern waits, its hint line says so (Patrik S142)
        const QString basis = panel.loop().pattern[0].name;
        REQUIRE(panel.openEditor(basis, false));
        DrumEditor* editor = panel.editor();
        REQUIRE(editor != nullptr);
        auto* hint = editor->findChild<QLabel*>(QStringLiteral("drumHint"));
        REQUIRE(hint != nullptr);
        CHECK(hint->text().isEmpty());
        toneCache().clear();  // otherwise everything would already be in memory
        engine->hold = true;
        REQUIRE(panel.playPattern(basis));
        CHECK(panel.loopPlayer().isWaiting());
        CHECK(hint->text().startsWith(QStringLiteral("Preparing sounds… 0 %")));
        CHECK(position->text().isEmpty());  // a pattern alone: no position in the arrangement
        engine->hold = false;
        panel.waitForTones();
        CHECK(hint->text().isEmpty());
        panel.stop();
    }
    toneCache().clear();  // sounds of the fake engine for real files: do not leave them behind
}

namespace
{

/// A throwaway folder `frozen` and an empty tone cache for one case (stage 30f).
struct FrozenFolder
{
    QTemporaryDir folder;
    FrozenFolder()
    {
        REQUIRE(folder.isValid());
        setFrozenFolderForTests(folder.path());
        toneCache().clear();
    }
    ~FrozenFolder()
    {
        setFrozenFolderForTests({});
        toneCache().clear();
    }
};

/// The loop player's loop with a frozen clip; `fingerprint` = its current fingerprint.
Loop frozenLoop(QByteArray& fingerprint)
{
    Loop loop = playLoop({1, 0, 0, 0});
    loop.sanitize();
    fingerprint = clipFingerprint(loop, ClipPlace{0, 0}, 44100, instrumentInfo());
    REQUIRE(fingerprint.size() == 40);
    loop.channels[0].clips[0].frozen = QString::fromLatin1(fingerprint);
    return loop;
}

}  // namespace

TEST_CASE("Loop player 30f: a frozen clip plays its waveform — live without a file; an unreadable one goes away")
{
    FrozenFolder frozen;
    FakeLoopEngine engine;
    PlaybackPlayer player;
    QByteArray fingerprint;
    const Loop loop = frozenLoop(fingerprint);

    SUBCASE("the file is present: the waveform; nothing decoded and nothing computed")
    {
        REQUIRE(storeFrozen(fingerprint, std::vector<float>(200, 0.25f), 44100));
        CHECK(frozenOf(loop, 44100, instrumentInfo()).size() == 1);
        LoopPlayer loopPlayer;
        loopPlayer.setLoop(loop);
        REQUIRE(loopPlayer.start(engine, player));
        loopPlayer.waitForTones();
        CHECK(firstValue(engine.generator) == 0.25f);
        CHECK(engine.decoded.isEmpty());  // the pattern is only in the frozen clip
        CHECK(loopPlayer.report().isEmpty());
        loopPlayer.stop();
        // a second time: from the tone cache, at once
        LoopPlayer again;
        again.setLoop(loop);
        REQUIRE(again.start(engine, player));
        CHECK_FALSE(again.isWaiting());
        CHECK(firstValue(engine.generator) == 0.25f);
        again.stop();
    }
    SUBCASE("no file for the present fingerprint: live as without the marker")
    {
        CHECK(frozenOf(loop, 44100, instrumentInfo()).empty());
        LoopPlayer loopPlayer;
        loopPlayer.setLoop(loop);
        REQUIRE(loopPlayer.start(engine, player));
        loopPlayer.waitForTones();
        CHECK(firstValue(engine.generator) == 0.5f);
        CHECK(engine.decoded == QStringList{QStringLiteral("C:/s/a.wav")});
        loopPlayer.stop();
    }
    SUBCASE("changed since freezing: the file for the saved fingerprint does not play (FV2 a)")
    {
        REQUIRE(storeFrozen(fingerprint, std::vector<float>(200, 0.25f), 44100));
        Loop changed = loop;
        changed.pattern[0].rows[0][0] = 0.8;  // one beat softer: another fingerprint
        CHECK(frozenOf(changed, 44100, instrumentInfo()).empty());
        LoopPlayer loopPlayer;
        loopPlayer.setLoop(changed);
        REQUIRE(loopPlayer.start(engine, player));
        loopPlayer.waitForTones();
        CHECK(firstValue(engine.generator) == doctest::Approx(0.4f));  // live: 0.5 mal 0.8
        loopPlayer.stop();
    }
    SUBCASE("a file that cannot be read: it goes away and the clip plays live")
    {
        {
            QFile broken(frozenFile(fingerprint));
            REQUIRE(broken.open(QIODevice::WriteOnly));
            broken.write("keine WAV");
        }
        LoopPlayer loopPlayer;
        loopPlayer.setLoop(loop);
        REQUIRE(loopPlayer.start(engine, player));
        loopPlayer.waitForTones();  // the waveform is missing: it plans anew
        CHECK_FALSE(QFileInfo::exists(frozenFile(fingerprint)));
        CHECK(frozenOf(loop, 44100, instrumentInfo()).empty());
        loopPlayer.waitForTones();  // the tones for live
        CHECK(firstValue(engine.generator) == 0.5f);
        loopPlayer.stop();
        // stored again, it counts again
        REQUIRE(storeFrozen(fingerprint, std::vector<float>(200, 0.25f), 44100));
        CHECK(frozenOf(loop, 44100, instrumentInfo()).size() == 1);
    }
}

namespace
{

/// Like `FakeLoopEngine`, but every file sounds different and lasts two seconds: `a` 0.5, `b` 0.25,
/// any other 0.125; this makes it audible which sound is on which voice.
class FakeSoundEngine : public FakeLoopEngine
{
public:
    [[nodiscard]] std::vector<float> decodeStereo(const QString& filePath, int rate, double maxSeconds) override
    {
        (void)FakeLoopEngine::decodeStereo(filePath, rate, maxSeconds);  // record, hold
        const float value = filePath.endsWith(QStringLiteral("a.wav"))   ? 0.5f
                           : filePath.endsWith(QStringLiteral("b.wav")) ? 0.25f
                                                                        : 0.125f;
        return std::vector<float>(2 * 88200, value);
    }
};

}  // namespace

TEST_CASE("Loop in the Composer S144: after a change the previous version sounds until the new tones arrive (C) — even when the names shift")
{
    using lumi::composer::AudioRouting;
    toneCache().clear();
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    // every step strikes a: 0.5 sounds the whole time
    const Loop loop = playLoop({1, 1, 1, 1});
    const QString filePath = folder.filePath(QStringLiteral("namen.lvloop"));
    REQUIRE(saveLoop(loop, filePath));

    FakeSoundEngine engine;
    PlaybackPlayer player;
    AudioRouting routing;
    REQUIRE(routing.apply(engine, player));
    const lumi::composer::Composition k = withClip(filePath, 0, 60000);
    (void)routing.bar(k, 0, true);
    routing.waitForTones();
    (void)routing.bar(k, 33, true);
    REQUIRE(engine.generator != nullptr);
    CHECK(firstValue(engine.generator) == 0.5f);

    // the panel reports a version with a new track in front (b, without a beat): the names are now
    // [b, a] instead of [a]; b is still being decoded
    Loop open = loop;
    open.pattern[0].lanes.insert(open.pattern[0].lanes.begin(),
                                  Track{QStringLiteral("B"), QStringLiteral("C:/s/b.wav"), 1.0, 0.0, false});
    open.pattern[0].rows.insert(open.pattern[0].rows.begin(), std::vector<double>(4, 0.0));
    engine.hold = true;
    reportOpen(filePath, open);
    (void)routing.bar(k, 66, true);
    CHECK(routing.preparation().total == 2);  // b and a; a is not in memory (the file does not exist)
    // C: until b is there, the previous program sounds: a on every step
    CHECK(firstValue(engine.generator) == 0.5f);

    engine.hold = false;
    routing.waitForTones();
    (void)routing.bar(k, 99, true);
    CHECK(routing.preparation().total == 0);
    CHECK(firstValue(engine.generator) == 0.5f);  // the new version: a goes on striking, b is silent
    reportOpen({}, {});
    routing.releaseHold();
    toneCache().clear();
}

TEST_CASE("Loop in the Composer 30f: a frozen clip in the loop clip plays its waveform")
{
    FrozenFolder frozen;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    QByteArray fingerprint;
    const Loop loop = frozenLoop(fingerprint);
    const QString filePath = folder.filePath(QStringLiteral("frozen.lvloop"));
    REQUIRE(saveLoop(loop, filePath));
    REQUIRE(storeFrozen(fingerprint, std::vector<float>(200, 0.25f), 44100));

    FakeLoopEngine engine;
    PlaybackPlayer player;
    lumi::composer::AudioRouting routing;
    REQUIRE(routing.apply(engine, player));
    const lumi::composer::Composition k = withClip(filePath, 1000, 6000);
    (void)routing.bar(k, 0, true);
    routing.waitForTones();
    REQUIRE(engine.generator != nullptr);
    CHECK(engine.decoded.isEmpty());  // nothing decoded: the waveform comes from `frozen`
    CHECK(firstValue(engine.generator) == 0.25f);
    routing.releaseHold();
}

TEST_CASE("Loop player S323: a change while the sounds are computed plays the changed loop, planned once per change")
{
    // the player keeps the planned procedure for the job; the job stays the same when only the loudness changes
    toneCache().clear();
    FakeLoopEngine engine;
    fake::FakePlayer player;
    LoopPlayer loopPlayer;
    Loop loop = playLoop({1, 1, 1, 1});
    loopPlayer.setLoop(loop);
    engine.hold = true;
    REQUIRE(loopPlayer.start(engine, player));
    CHECK(loopPlayer.isWaiting());
    loop.loudness = 0.5;
    loopPlayer.setLoop(loop);
    engine.hold = false;
    loopPlayer.waitForTones();
    REQUIRE(engine.generator != nullptr);
    std::vector<float> block(2 * 50, 0.0f);
    engine.generator->render(block.data(), 50);
    CHECK(block[2 * 20] == doctest::Approx(0.25f));  // 0.5 of the sample times the new loudness
    loopPlayer.stop(false);
    toneCache().clear();
}

TEST_CASE("Loop player S323: the keys of the clips give the same compute time as asking clip by clip")
{
    int argc = 1;
    char arg0[] = "IntegrationTests";
    char* argv[] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    toneCache().clear();
    Loop loop;
    QStringList errorText;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/full/mozart_kv525_3_demo.lvloop"), loop, &errorText));
    loop.sanitize();
    constexpr int kRate = 48000;
    const InstrumentLookup strings = instrumentInfo();
    const std::vector<ClipSoundKeys> clips = clipSoundKeys(loop, kRate, strings);
    REQUIRE(clips.size() > 1);
    const auto same = [&](const ClipSoundKeys& clip) {
        const std::optional<ClipComputeTime> a = computeTimeOf(clip.keys);
        const std::optional<ClipComputeTime> b = clipComputeTime(loop, clip.place, kRate, strings);
        REQUIRE(a.has_value() == b.has_value());
        if (!a) return;
        CHECK(a->ms == doctest::Approx(b->ms));
        CHECK(a->estimated == b->estimated);
    };
    for (const ClipSoundKeys& clip : clips)
    {
        CHECK_FALSE(clip.keys.empty());
        CHECK_FALSE(computeTimeOf(clip.keys).has_value());  // nothing measured yet
    }
    // a part of the first clip measured: estimated; then all of it
    const std::vector<QString>& keys = clips.front().keys;
    toneCache().store(keys.front(), std::make_shared<const Sound>(), 10.0);
    REQUIRE(computeTimeOf(keys).has_value());
    CHECK(computeTimeOf(keys)->estimated == (keys.size() > 1));
    CHECK(computeTimeOf(keys)->ms == doctest::Approx(10.0 * static_cast<double>(keys.size())));
    for (const ClipSoundKeys& clip : clips) same(clip);
    for (const QString& key : keys) toneCache().store(key, std::make_shared<const Sound>(), 5.0);
    CHECK_FALSE(computeTimeOf(keys)->estimated);
    for (const ClipSoundKeys& clip : clips) same(clip);
    toneCache().clear();
}

TEST_CASE("Loop player S323: how long a tick holds the main thread (measurement case)")
{
    // LUMIVIZ_TICK_MEASUREMENT=<file.md> plays LUMIVIZ_TICK_LOOPS=<path,...> (relative to
    // asset/loop/modelled_instruments/) from an empty tone cache for LUMIVIZ_TICK_SECONDS (default 15) like the program:
    // a tick every 33 ms with what the Loop panel asks, and a thread that takes blocks of 10 ms like the audio output.
    const QByteArray target = qgetenv("LUMIVIZ_TICK_MEASUREMENT");
    if (target.isEmpty())
    {
        MESSAGE("LUMIVIZ_TICK_MEASUREMENT=<file.md> measures how long the ticks of the loop player hold the main thread");
        return;
    }
    int argc = 1;
    char arg0[] = "IntegrationTests";
    char* argv[] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    using Clock = std::chrono::steady_clock;
    const auto msSince = [](Clock::time_point from) {
        return std::chrono::duration<double, std::milli>(Clock::now() - from).count();
    };
    const int wanted = qEnvironmentVariableIntValue("LUMIVIZ_TICK_SECONDS");
    const int seconds = wanted > 0 ? wanted : 15;
    QString report = QStringLiteral(
        "| Loop | sounds | start ms | plane ms | names ms | clip keys ms | clip times ms | ticks | tick mean ms | tick max ms | ticks > 50 ms | "
        "main thread busy % | first sound s | halted s | done | block max ms | blocks > 10 ms |\n"
        "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n");
    const QStringList loops =
        QString::fromLocal8Bit(qgetenv("LUMIVIZ_TICK_LOOPS")).split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString& relative : loops)
    {
        Loop loop;
        QStringList errorText;
        REQUIRE_MESSAGE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/") + relative, loop, &errorText),
                        relative.toStdString());
        loop.sanitize();
        toneCache().clear();
        FakeLoopEngine engine;
        fake::FakePlayer player;
        const int rate = engine.getSampleRate();
        const InstrumentLookup strings = instrumentInfo();
        auto t = Clock::now();
        const Procedure procedure = plane(loop, rate, strings);
        const double planeMs = msSince(t);
        t = Clock::now();
        const QStringList names = loop.soundNames(strings);
        const double namesMs = msSince(t);
        t = Clock::now();
        const std::vector<ClipSoundKeys> keys = clipSoundKeys(loop, rate, strings);
        const double clipTimesMs = msSince(t);
        t = Clock::now();
        for (const ClipSoundKeys& clip : keys) (void)computeTimeOf(clip.keys);
        const double updateMs = msSince(t);

        LoopPlayer loopPlayer;
        loopPlayer.setLoop(loop);
        t = Clock::now();
        REQUIRE(loopPlayer.start(engine, player));
        const double startMs = msSince(t);
        std::atomic<bool> stop{false};
        double blockMax = 0.0;
        int late = 0;
        IAudioGenerator* const generator = engine.generator;
        std::thread audio([&] {
            std::vector<float> block(static_cast<std::size_t>(rate / 100) * 2);
            auto next = Clock::now();
            while (!stop)
            {
                const auto from = Clock::now();
                generator->render(block.data(), rate / 100);
                const double ms = msSince(from);
                blockMax = std::max(blockMax, ms);
                late += ms > 10.0 ? 1 : 0;
                next += std::chrono::milliseconds(10);
                std::this_thread::sleep_until(next);
            }
        });
        const auto begin = Clock::now();
        double sum = 0.0, longest = 0.0, firstS = -1.0, haltedS = 0.0;
        int ticks = 0, slow = 0;
        while (msSince(begin) < seconds * 1000.0)
        {
            const auto from = Clock::now();
            loopPlayer.bar();
            (void)loopPlayer.preparationShare();
            (void)loopPlayer.preparationRemainingS();
            const double ms = msSince(from);
            sum += ms;
            longest = std::max(longest, ms);
            slow += ms > 50.0 ? 1 : 0;
            ++ticks;
            if (firstS < 0.0 && !loopPlayer.isWaiting()) firstS = msSince(begin) / 1000.0;
            const bool halted = loopPlayer.isHalted();
            std::this_thread::sleep_until(from + std::chrono::milliseconds(33));
            if (halted) haltedS += msSince(from) / 1000.0;
        }
        const double wall = msSince(begin);
        const QString done = QStringLiteral("%1 / %2").arg(loopPlayer.prepared()).arg(loopPlayer.toPrepare());
        stop = true;
        audio.join();
        loopPlayer.stop(false);
        const auto f = [](double v) { return QString::number(v, 'f', 1); };
        report += QStringLiteral("| ") +
                  QStringList{relative, QString::number(names.size()), f(startMs), f(planeMs), f(namesMs), f(clipTimesMs), f(updateMs),
                              QString::number(ticks), f(sum / ticks), f(longest), QString::number(slow),
                              f(100.0 * sum / wall), f(firstS), f(haltedS), done, f(blockMax), QString::number(late)}
                      .join(QStringLiteral(" | ")) +
                  QStringLiteral(" |\n");
        QFile file(QString::fromLocal8Bit(target));
        REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(report.toUtf8());  // after every loop: an interim status
    }
    toneCache().clear();
}
