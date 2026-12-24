/**
 ****************************************************************************************
 * @file   test_LoopSpieler.cpp
 * @brief  Loop, Stufe 5b: der Spieler — ein Loop spielt allein, mit der
 *         Rangfolge Composer, Loop-Panel, Player
 *         (docs/audio/Loop_Konzept.md, Entscheide L4 a und L7 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton: gegen einen Player und eine Audio-Engine aus Pappe (`PappTon.hpp`),
 * hier um die selbst rechnende Quelle und das Dekodieren erweitert.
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

/// Die Engine aus Pappe mit Mixer, dazu die Naht des Loops.
class FakeLoopEngine : public fake::FakeMixEngine
{
public:
    IAudioGenerator* generator = nullptr;  ///< der eingehaengte Generator; nullptr = keiner
    AudioStreamHandle generatorSource = INVALID_STREAM;
    QStringList decoded;                 ///< die Dateien, in der Reihenfolge von `decodeStereo`
    std::mutex lock;
    std::atomic<bool> hold{false};  ///< das Dekodieren wartet, bis der Fall es freigibt (Stufe 29d)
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
        s.holds = true;  // kommt angehalten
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
            const std::lock_guard<std::mutex> support(lock);  // die Threads eines Tonauftrags (Stufe 29d)
            decoded << filePath;
        }
        while (hold) std::this_thread::yield();
        if (filePath.contains(QStringLiteral("gibtsnicht"))) return {};
        return std::vector<float>(200, 0.5f);  // 100 Abtastwerte auf 0.5
    }
};

/// Ein Loop mit einem Kanal, einem Clip und einem Muster von vier Takten zu
/// je einem Schlag (16 Schritte je Durchlauf), mit einer Spur (Sample-Datei,
/// kein Kit).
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

/// Der Player aus Pappe mit einem geladenen Song.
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

/// Eigene Einstellungen fuer einen Fall mit Panel: die des Benutzers bleiben unberuehrt.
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

    // .../projects/apps/LumiViz/tests/integration/IntegrationTests -> Wurzel des Repos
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
        LoopPanel panel(services);  // nicht gezeigt: kein Fenster
        auto* play = panel.findChild<QPushButton*>(QStringLiteral("loopPlay"));
        auto* file = panel.findChild<QLabel*>(QStringLiteral("loopFile"));
        auto* info = panel.findChild<QLabel*>(QStringLiteral("loopInfo"));
        auto* report = panel.findChild<QLabel*>(QStringLiteral("loopReport"));
        REQUIRE(play != nullptr);
        REQUIRE(file != nullptr);
        REQUIRE(info != nullptr);
        REQUIRE(report != nullptr);

        // ohne Loop: nichts zu spielen
        CHECK(file->text() == QStringLiteral("No loop loaded"));
        CHECK(!play->isEnabled());
        CHECK(!panel.play());

        // eine Datei, die kein Loop ist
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
        panel.waitForTones();  // die Klaenge kommen aus dem Hintergrund (Stufe 29d)
        CHECK(engine->decoded.size() == 6);  // die sechs Klaenge des Kits
        CHECK(report->text().isEmpty());

        play->click();
        CHECK(!panel.loopPlayer().isPlaying());
        CHECK(play->text() == QStringLiteral("Play"));
        CHECK(player->isPlaying());

        play->click();  // spielt wieder: das Panel geht gleich, der Ton wird frei
        REQUIRE(panel.loopPlayer().isPlaying());
    }
    CHECK(lumi::loop::audioMixer() == INVALID_STREAM);
    CHECK(engine->generator == nullptr);

    // ein neues Panel: der Loop steht wieder da, gespielt wird nicht von selbst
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

    // .../projects/apps/LumiViz/tests/integration/IntegrationTests -> Wurzel des Repos: dort beginnen relative Dateien
    QDir rootFolder = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) rootFolder.cdUp();
    const QString root = rootFolder.absolutePath();
    const QString example = QStringLiteral("asset\\loop\\drums_demo.lvloop");

    ServiceContainer services;
    services.registerSingleton<IAudioEngine>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeLoopEngine); });
    services.registerSingleton<IAudioPlayer>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new PlaybackPlayer); });

    CHECK(action::panel() == nullptr);  // noch gibt es keines
    LoopPanel panel(services);           // nicht gezeigt: kein Fenster
    CHECK(action::panel() == &panel);

    // --- ohne Loop
    CHECK(action::playback(panel, with("wert", QStringLiteral("start"))).status == Result::Status::Error);
    CHECK(action::editor(panel, with("basis", QStringLiteral("Grund")), false).status == Result::Status::Error);

    // --- loop_laden: die Datei fehlt, gibt es nicht, ist kein Loop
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
    CHECK(action::playback(panel, with("wert", QStringLiteral("lauter"))).status == Result::Status::Invalid);
    CHECK(action::playback(panel, with("wert", QStringLiteral("start"))).status == Result::Status::Ok);
    CHECK(panel.loopPlayer().isPlaying());
    CHECK(action::playback(panel, with("wert", QStringLiteral("stopp"))).status == Result::Status::Ok);
    CHECK_FALSE(panel.loopPlayer().isPlaying());
    CHECK(action::playback(panel, with("wert", QStringLiteral("stopp"))).status == Result::Status::Ok);  // schon aus

    // --- loop_laden haelt einen spielenden Loop an und verwirft Ungespeichertes ohne Frage
    Loop changed = panel.loop();
    changed.bpm = 99.0;
    panel.edit(changed, QStringLiteral("Change tempo"));
    REQUIRE(panel.unsaved());
    REQUIRE(panel.play());
    CHECK(action::loadLoop(panel, root, with("datei", example)).status == Result::Status::Ok);
    CHECK_FALSE(panel.loopPlayer().isPlaying());
    CHECK_FALSE(panel.unsaved());
    CHECK(panel.loop().bpm == doctest::Approx(120.0));

    // --- loop_editor: die Basis fehlt, gibt es nicht (die Antwort nennt, was es gibt), gibt es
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

    LoopPanel panel(services);  // nicht gezeigt: kein Fenster
    panel.fresh();
    BarRuler* axis = panel.barRuler();
    auto* play = panel.findChild<QPushButton*>(QStringLiteral("loopPlay"));
    REQUIRE(play != nullptr);

    // --- ein Instrument-Clip und ein Drumkit-Clip: je Art ein Editor
    REQUIRE(axis->newClip(0, 0, PatternKind::Instrument));
    REQUIRE(axis->newClip(0, 4));
    REQUIRE(panel.loop().pattern.size() == 2);
    const QString notes = panel.loop().pattern[0].name;
    const QString drums = panel.loop().pattern[1].name;
    CHECK(panel.loop().pattern[0].art == PatternKind::Instrument);
    CHECK(panel.loop().pattern[0].instrument == QStringLiteral("piano"));
    CHECK(panel.loop().pattern[1].art == PatternKind::Drumkit);

    CHECK(panel.instrumentEditor() == nullptr);
    // auch die Aktion der Sichttest-Steuerung waehlt den Editor nach der Art der Basis
    CHECK(lumi::loop::sichttestaction::editor(panel, QJsonObject{{QStringLiteral("basis"), notes}}, false).status ==
          lumi::sichttest::Result::Status::Ok);
    CHECK(panel.instrumentEditor() != nullptr);
    CHECK(panel.editor() == nullptr);
    REQUIRE(panel.openEditor(notes, false));
    InstrumentEditor* editor = panel.instrumentEditor();
    REQUIRE(editor != nullptr);
    CHECK(panel.editor() == nullptr);  // der Drum-Editor ist ein anderes Fenster
    CHECK(editor->pattern() == notes);
    REQUIRE(panel.openEditor(drums, false));
    REQUIRE(panel.editor() != nullptr);
    CHECK(panel.editor()->pattern() == drums);
    CHECK(editor->pattern() == notes);  // jeder bleibt bei seiner Basis

    // --- eine Aenderung im Editor: das Panel fuehrt sie aus, alle zeigen sie
    editor->setInstrument(QStringLiteral("organ"));
    CHECK(panel.loop().findPattern(notes)->instrument == QStringLiteral("organ"));
    CHECK(editor->loop() == panel.loop());
    CHECK(axis->loop() == panel.loop());
    CHECK(panel.unsaved());

    // --- eine Taste spielt den Ton an: einen Schlag lang, dann haelt der Spieler wieder
    CHECK_FALSE(panel.playTone(drums, 60));               // ein Drumkit hat keine Toene
    CHECK_FALSE(panel.playTone(notes, kPitchMax + 1));
    CHECK_FALSE(panel.playTone(QStringLiteral("gibt es nicht"), 60));
    REQUIRE(panel.playTone(notes, 60));
    CHECK(panel.isPreviewing());
    CHECK(panel.loopPlayer().isPlaying());
    CHECK(engine->generator != nullptr);
    CHECK(!player->isPlaying());
    CHECK(play->text() == QStringLiteral("Play"));  // Anspielen zaehlt nicht als Spielen
    REQUIRE(panel.loopPlayer().loop().pattern.size() == 1);
    CHECK(panel.loopPlayer().loop().pattern[0].notes == std::vector<Note>{{0, 4, 60, 1.0}});
    CHECK(panel.loopPlayer().loop().pattern[0].instrument == QStringLiteral("organ"));
    // eine zweite Taste loest die erste ab
    REQUIRE(panel.playTone(notes, 64));
    CHECK(panel.loopPlayer().loop().pattern[0].notes == std::vector<Note>{{0, 4, 64, 1.0}});
    // nach dem Ton und seinem Ausklang (ein Schlag bei 120 BPM, dazu 600 ms) ist es still
    QElapsedTimer clock;
    clock.start();
    while (panel.isPreviewing() && clock.elapsed() < 4000) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    CHECK_FALSE(panel.isPreviewing());
    CHECK(clock.elapsed() >= 1000);
    CHECK_FALSE(panel.loopPlayer().isPlaying());
    CHECK(player->isPlaying());                     // der Player spielt weiter
    CHECK(panel.loopPlayer().loop() == panel.loop());  // und der Spieler hat den Loop wieder

    // --- eine Aenderung beendet das Anspielen sofort — sonst spielte ploetzlich der Loop
    REQUIRE(panel.playTone(notes, 60));
    editor->setInstrument(QStringLiteral("lead"));
    CHECK_FALSE(panel.isPreviewing());
    CHECK_FALSE(panel.loopPlayer().isPlaying());

    // --- Play waehrend eines angespielten Tons spielt den Loop; spielt er, wird nichts angespielt
    REQUIRE(panel.playTone(notes, 60));
    play->click();
    CHECK_FALSE(panel.isPreviewing());
    CHECK(panel.loopPlayer().isPlaying());
    CHECK(panel.loopPlayer().loop() == panel.loop());
    CHECK(play->text() == QStringLiteral("Stop"));
    CHECK_FALSE(panel.playTone(notes, 60));
    // der Editor sagt, warum die Tasten jetzt stumm bleiben
    auto* hint = editor->findChild<QLabel*>(QStringLiteral("instrumentHint"));
    REQUIRE(hint != nullptr);
    CHECK(hint->text() == QStringLiteral("Keys are silent while the loop plays"));
    play->click();
    CHECK_FALSE(panel.loopPlayer().isPlaying());
    CHECK(hint->text().isEmpty());

    // --- der Instrument-Creator spielt sein Instrument an: beim Namen oder beim Pfad einer Datei
    REQUIRE(panel.playInstrumentTone(QStringLiteral("strings"), 62));
    CHECK(panel.isPreviewing());
    CHECK(panel.loopPlayer().loop().pattern[0].instrument == QStringLiteral("strings"));
    CHECK(panel.loopPlayer().loop().pattern[0].notes == std::vector<Note>{{0, 4, 62, 1.0}});
    CHECK_FALSE(panel.playInstrumentTone(QString(), 62));
    CHECK_FALSE(panel.playInstrumentTone(QStringLiteral("strings"), 5));
    // „Repeat note" im Creator (S116): der Ton darf neun Sekunden klingen — das Muster ist so lang,
    // dass es nicht vorher von vorn beginnt (bei 120 BPM dauert ein Takt zwei Sekunden)
    REQUIRE(panel.playInstrumentTone(QStringLiteral("strings"), 62, 9000));
    CHECK(panel.isPreviewing());
    CHECK(panel.loopPlayer().loop().pattern[0].bars == 6);
    CHECK(panel.loopPlayer().loop().pattern[0].notes == std::vector<Note>{{0, 4, 62, 1.0}});  // die Note selbst bleibt ein Schlag
    panel.stop();
    CHECK_FALSE(panel.isPreviewing());
    CHECK(panel.loopPlayer().loop() == panel.loop());

    // --- Play as im Creator (Stufe 24d): Noten mit Saite, Artikulation und Anschlag — jede an
    //     Schritt 0, einen Schlag lang; ein Akkord bleibt einer
    {
        Pattern templateValue;
        templateValue.notes = {Note{7, 1, 52, 1.0, 2, kPalmMute}, Note{3, 9, 47, 0.5, 1}};
        templateValue.strokes = {Stroke{7, StrokeKind::Up}};
        templateValue.strum.spreadMs = 30.0;
        REQUIRE(panel.playInstrumentNotes(QStringLiteral("guitar"), templateValue));
        CHECK(panel.isPreviewing());
        const Pattern& played = panel.loopPlayer().loop().pattern[0];
        CHECK(played.instrument == QStringLiteral("guitar"));
        CHECK(played.art == PatternKind::Instrument);
        CHECK(played.notes == std::vector<Note>{Note{0, 4, 47, 0.5, 1}, Note{0, 4, 52, 1.0, 2, kPalmMute}});
        CHECK(played.strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Up}});
        CHECK(played.strum.spreadMs == doctest::Approx(30.0));
        CHECK_FALSE(panel.playInstrumentNotes(QStringLiteral("guitar"), Pattern{}));  // keine Noten
        panel.stop();
        // eine Taste des Editors nimmt die Abweichungen der Akkorde ihres Musters nicht mit
        CHECK(panel.playTone(notes, 60));
        CHECK(panel.loopPlayer().loop().pattern[0].strokes.empty());
        panel.stop();
        // das Fenster Chords (Stufe 26e-2): Down-up behaelt seine Schritte — zwei Anschlaege
        Pattern grip;
        grip.notes = {Note{0, 2, 48, 1.0, 1}, Note{0, 2, 52, 1.0, 2}, Note{2, 8, 48, 1.0, 1}, Note{2, 8, 52, 1.0, 2}};
        grip.strokes = {Stroke{0, StrokeKind::Ab}, Stroke{2, StrokeKind::Up}};
        REQUIRE(panel.previewChord(QStringLiteral("guitar"), grip));
        CHECK(panel.isPreviewing());
        CHECK(panel.loopPlayer().loop().pattern[0].notes == grip.notes);
        CHECK(panel.loopPlayer().loop().pattern[0].strokes == grip.strokes);
        CHECK(panel.loopPlayer().loop().pattern[0].instrument == QStringLiteral("guitar"));
        CHECK_FALSE(panel.previewChord(QStringLiteral("guitar"), Pattern{}));
        CHECK_FALSE(panel.previewChord(QString(), grip));
        panel.stop();
        // der Creator (Stufe 26g): Hammer-on behaelt seine Schritte, ein einzelner Schritt wird ein Schlag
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

    // --- der Drum-Editor spielt einen Schlag einer Instrument-Spur an (Stufe 11c, Schritt 2):
    //     ein Muster aus dieser einen Spur mit einem Schlag am Anfang, mit ihrer Note und Length
    {
        DrumEditor* drumEditor = panel.editor();
        REQUIRE(drumEditor != nullptr);
        drumEditor->addTrack();
        const int lane = static_cast<int>(panel.loop().findPattern(drums)->lanes.size()) - 1;
        REQUIRE(lane >= 0);
        CHECK_FALSE(drumEditor->playTrack(lane));  // noch ein Klang des Kits: Play gibt es nur am Instrument
        drumEditor->setTrackInstrument(lane, QStringLiteral("slap_bass"));
        drumEditor->setDuration(lane, 120);
        const Track& isSet = panel.loop().findPattern(drums)->lanes[static_cast<std::size_t>(lane)];
        CHECK(isSet.instrument == QStringLiteral("slap_bass"));
        CHECK(isSet.height == 36);  // ein Bass spielt tief (K2 a)
        CHECK(isSet.durationMs == 120);
        CHECK_FALSE(panel.playTrack(drums, lane + 1));
        CHECK_FALSE(panel.playTrack(notes, 0));  // ein Instrument-Muster hat keine Spuren
        CHECK_FALSE(panel.playTrack(QStringLiteral("gibt es nicht"), 0));
        REQUIRE(drumEditor->playTrack(lane));  // das Signal des Editors: das Panel spielt
        CHECK(panel.isPreviewing());
        CHECK(panel.loopPlayer().isPlaying());
        REQUIRE(panel.loopPlayer().loop().pattern.size() == 1);
        const Pattern& strike = panel.loopPlayer().loop().pattern[0];
        CHECK(strike.art == PatternKind::Drumkit);
        REQUIRE(strike.lanes.size() == 1);
        CHECK(strike.lanes[0].isPlaying() == toneSound(QStringLiteral("slap_bass"), 36, 120));
        REQUIRE(strike.rows.size() == 1);
        CHECK(strike.rows[0][0] == 1.0);
        CHECK(std::count_if(strike.rows[0].begin(), strike.rows[0].end(), [](double loudness) { return loudness > 0.0; }) == 1);
        panel.stop();
        CHECK_FALSE(panel.isPreviewing());
        CHECK(panel.loopPlayer().loop() == panel.loop());
    }

    // --- Play pattern im Instrument-Editor spielt nur das Muster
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
    // ein Mixer, darin der Generator; er laeuft, der Mixer spielt
    REQUIRE(engine.mixer != INVALID_STREAM);
    CHECK(loopPlayer.mixer() == engine.mixer);
    CHECK(audioMixer() == engine.mixer);
    REQUIRE(engine.generator != nullptr);
    CHECK(!engine.stream(engine.generatorSource).holds);
    CHECK(engine.stream(engine.mixer).isPlaying);
    // der Player schweigt
    CHECK(!player.isPlaying());
    CHECK(player.isPaused());
    // und es klingt: der erste Schlag, Klang 0.5
    loopPlayer.waitForTones();  // die Klaenge kommen aus dem Hintergrund (Stufe 29d)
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
    // der Player spielt weiter, weil er vorher spielte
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

// Stufe 27e-3 (S139, Entscheide Patrik LL7 a, LL13 a): der Begrenzer am Mixer des Loops
TEST_CASE("Loop limiter 27e-3: the loop player attaches the limiter as the loop says")
{
    FakeLoopEngine engine;
    PlaybackPlayer player;
    LoopPlayer loopPlayer;
    Loop loop = playLoop({1, 0, 0, 0});
    CHECK(loop.limiter);  // Vorgabe an
    loopPlayer.setLoop(loop);
    REQUIRE(loopPlayer.start(engine, player));
    REQUIRE_FALSE(engine.limiterCalls.empty());
    CHECK(engine.limiterAn);
    // aus: beim naechsten Stand des Loops, waehrend er spielt
    loop.limiter = false;
    loopPlayer.setLoop(loop);
    CHECK_FALSE(engine.limiterAn);
    loop.limiter = true;
    loopPlayer.setLoop(loop);
    CHECK(engine.limiterAn);
    loopPlayer.stop(false);
    // ein Loop, der aus ist, startet ohne Begrenzer
    loop.limiter = false;
    loopPlayer.setLoop(loop);
    REQUIRE(loopPlayer.start(engine, player));
    CHECK_FALSE(engine.limiterAn);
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
        CHECK(player.number(QStringLiteral("play")) == plays);  // nicht weitergespielt
        // und er startet nicht wieder, solange der Composer fuehrt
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
    // schon beim Start gesetzt, bevor etwas zu hoeren ist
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

    // jemand startet den Player: der Loop steht darueber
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
    CHECK(engine.decoded.isEmpty());  // geladen wird erst, wenn gespielt wird
    REQUIRE(loopPlayer.start(engine, player));
    loopPlayer.waitForTones();  // die Klaenge kommen aus dem Hintergrund (Stufe 29d)
    REQUIRE(engine.decoded.size() == 1);
    CHECK(engine.decoded[0] == QStringLiteral("C:/s/a.wav"));
    CHECK(firstValue(engine.generator) == 0.5f);

    // ein anderes Muster, halbe Lautstaerke auf dem ersten Schritt: kein neues Laden
    loopPlayer.setLoop(playLoop({0.5, 0, 0, 0}));
    CHECK(engine.decoded.size() == 1);
    loopPlayer.start(engine, player);  // von vorn
    CHECK(firstValue(engine.generator) == 0.25f);

    // ein anderer Klang: neu geladen
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}, QStringLiteral("C:/s/b.wav")));
    loopPlayer.waitForTones();  // die Klaenge kommen aus dem Hintergrund (Stufe 29d)
    REQUIRE(engine.decoded.size() == 2);
    CHECK(engine.decoded[1] == QStringLiteral("C:/s/b.wav"));
    CHECK(loopPlayer.report().isEmpty());

    // ein Klang, der sich nicht laden laesst: Bericht, die Spur schweigt
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}, QStringLiteral("C:/s/gibtsnicht.wav")));
    loopPlayer.waitForTones();  // die Klaenge kommen aus dem Hintergrund (Stufe 29d)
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
    loopPlayer.waitForTones();  // die Klaenge kommen aus dem Hintergrund (Stufe 29d)

    // der Mixer holt 11025 Abtastwerte: bei 120 BPM und 44100 Hz zwei Schritte
    std::vector<float> block(2 * 11025);
    engine.generator->render(block.data(), 11025);
    CHECK(loopPlayer.positionSteps() == doctest::Approx(2.0));
    // ueber den Durchlauf (16 Schritte) hinaus zaehlt sie wieder von vorn
    for (int i = 0; i < 8; ++i) engine.generator->render(block.data(), 11025);
    CHECK(loopPlayer.positionSteps() == doctest::Approx(2.0));

    REQUIRE(loopPlayer.start(engine, player));  // spielt schon: von vorn, kein zweiter Mixer
    CHECK(loopPlayer.positionSteps() == 0.0);
    CHECK(engine.number(QStringLiteral("mixer")) == 1);
}

TEST_CASE("Loop player S276: the position in steps follows the tempo lane")
{
    // Befund S276 (Guilmant): die Stelle teilte die Frames durch einen festen Schritt — bei schnellerem Tempo lief die
    // Marke zu langsam und sprang vor dem Ende der Spuren zum Anfang
    FakeLoopEngine engine;
    PlaybackPlayer player;
    LoopPlayer loopPlayer;
    Loop loop = playLoop({1, 0, 0, 0});
    REQUIRE(loop.bpm == doctest::Approx(120.0));
    loop.tempo = {TempoPoint{4.0, 120.0}, TempoPoint{4.0, 60.0}};  // ab Schritt 4 halb so schnell
    loopPlayer.setLoop(loop);
    REQUIRE(loopPlayer.start(engine, player));
    loopPlayer.waitForTones();

    // eine Sekunde: vier Schritte in 0,5 s bei 120 BPM, dann zwei in 0,5 s bei 60 BPM (fest waeren es acht)
    std::vector<float> block(2 * 11025);
    for (int i = 0; i < 4; ++i) engine.generator->render(block.data(), 11025);
    CHECK(loopPlayer.positionSteps() == doctest::Approx(6.0));

    // Springen und Stelle sind dieselbe Abbildung
    REQUIRE(loopPlayer.jumpTo(10.0));
    CHECK(loopPlayer.positionSteps() == doctest::Approx(10.0));
    engine.generator->render(block.data(), 11025);  // 0,25 s bei 60 BPM: ein Schritt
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
    // der zweite ist zerstoert: Quelle und Mixer sind frei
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
    CHECK(loopPlayer.takePeak() == 0.0f);  // er spielt nicht
    REQUIRE(loopPlayer.start(engine, player));
    REQUIRE(engine.generator != nullptr);
    loopPlayer.waitForTones();  // die Klaenge kommen aus dem Hintergrund (Stufe 29d)
    CHECK(loopPlayer.takePeak() == 0.0f);  // noch kein Block gerechnet
    CHECK(firstValue(engine.generator) == 0.5f);
    CHECK(loopPlayer.takePeak() == 0.5f);
    CHECK(loopPlayer.takePeak() == 0.0f);  // die Frage setzt sie zurueck

    // zwei Spuren auf demselben Schlag addieren sich: die Summe geht ueber 1 (L6 a)
    Loop loudness = playLoop({1, 0, 0, 0});
    loudness.pattern[0].lanes.push_back({QStringLiteral("B"), QStringLiteral("C:/s/b.wav"), 1.0, 0.0, false});
    loudness.pattern[0].lanes.push_back({QStringLiteral("C"), QStringLiteral("C:/s/c.wav"), 1.0, 0.0, false});
    loudness.pattern[0].rows = {{1, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}};
    loopPlayer.setLoop(loudness);
    REQUIRE(loopPlayer.start(engine, player));  // von vorn
    loopPlayer.waitForTones();  // die Klaenge kommen aus dem Hintergrund (Stufe 29d)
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

    LoopPanel panel(services);  // nicht gezeigt: kein Fenster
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
    // gespielt wird ein Loop aus einem Kanal mit einem Clip dieses Musters, so lang wie das Muster
    const Loop& alone = panel.loopPlayer().loop();
    REQUIRE(alone.pattern.size() == 1);
    CHECK(alone.pattern[0] == basis);
    REQUIRE(alone.channels.size() == 1);
    REQUIRE(alone.channels[0].clips.size() == 1);
    CHECK(alone.passBars() == basis.bars);
    CHECK(alone.bpm == panel.loop().bpm);
    CHECK(panel.loop().channels.size() == 2);  // der Loop des Panels bleibt, wie er ist

    // Play im Panel haelt an; danach spielt Play den ganzen Loop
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
// Stufe 7: ein Loop als Clip im Audio-Kanal des Composers (Loop_Konzept §4e)
// =============================================================================

namespace
{

/// Eine Komposition mit einem Audio-Kanal und einem Clip dieser Datei.
lumi::composer::Composition withClip(const QString& file, std::int64_t start, std::int64_t end,
                                    std::int64_t onset = 0)
{
    lumi::composer::Clip clip;
    clip.file = file;
    clip.startMs = start;
    clip.endMs = end;
    clip.onsetMs = onset;
    lumi::composer::Channel channel;
    channel.art = lumi::composer::ChannelKind::Audio;
    channel.name = QStringLiteral("A1");
    channel.clips = {clip};
    lumi::composer::Composition k;
    k.channels = {channel};
    return k;
}

/// Die Stelle des Klangerzeugers im Durchlauf, in Millisekunden.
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
    // 4 Takte zu einem Schlag, 4 Schritte je Schlag, 120 BPM: ein Durchlauf dauert 2000 ms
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
    // der Clip laeuft von 1000 bis 6000: zweieinhalb Durchlaeufe
    const lumi::composer::Composition k = withClip(filePath, 1000, 6000);

    SUBCASE("Pre-roll; entry; jump beyond the pass; end")
    {
        // im Vorlauf: die Quelle steht schon im Mixer, angehalten — einen Song meldet noch niemand
        AudioRouting::Result e = routing.bar(k, 0, true);
        routing.waitForTones();  // die Klaenge kommen aus dem Hintergrund (Stufe 29e)
        CHECK(routing.sources() == 1);
        CHECK(routing.loops() == 1);
        REQUIRE(engine.generator != nullptr);
        CHECK(engine.stream(engine.generatorSource).holds);
        CHECK_FALSE(e.hasSong);
        CHECK(engine.number(QStringLiteral("generator")) == 1);
        CHECK(engine.decoded == QStringList{QStringLiteral("C:/s/a.wav")});  // sein Klang ist geladen

        // der Einstieg: sie laeuft, von vorn — und ist der laufende Song, mit den Tags der Datei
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

        // derselbe Song im naechsten Takt: nicht noch einmal gemeldet
        e = routing.bar(k, 1033, true);
        CHECK(e.hasSong);
        CHECK_FALSE(e.songChanged);

        // ein Sprung der Uhr in den zweiten Durchlauf: 3500 ms im Clip sind 1500 ms im Loop
        e = routing.bar(k, 4500, true);
        CHECK(positionMs(engine) == doctest::Approx(1500.0).epsilon(0.001));
        CHECK(e.songPositionMs == 1500);
        CHECK(e.songDurationMs == 2000);
        CHECK(routing.repositionCount() == 0);  // ein Sprung ist kein Davonlaufen

        // hinter dem Clip: die Quelle geht
        e = routing.bar(k, 6100, true);
        CHECK(routing.sources() == 0);
        CHECK(engine.generator == nullptr);
        CHECK_FALSE(e.hasSong);
    }

    SUBCASE("if the sound generator runs away from the clock it is repositioned like a song (T1 a)")
    {
        (void)routing.bar(k, 1000, true);
        // die Engine aus Pappe rechnet nichts: der Klangerzeuger bleibt stehen, die Uhr laeuft
        for (std::int64_t position = 1033; position <= 1490; position += 33) (void)routing.bar(k, position, true);
        CHECK(routing.repositionCount() == 0);  // in der Schonfrist wird nicht geprueft
        for (std::int64_t position = 1500; position <= 1800; position += 33) (void)routing.bar(k, position, true);
        CHECK(routing.repositionCount() >= 1);
        // gesetzt wurde auf die Stelle der Uhr im Loop
        CHECK(positionMs(engine) > 500.0);
        CHECK(positionMs(engine) <= 800.0);
    }

    SUBCASE("the onset: the clip begins in the middle of the pass")
    {
        const lumi::composer::Composition withOnset = withClip(filePath, 1000, 6000, 500);
        AudioRouting::Result e = routing.bar(withOnset, 1000, true);
        CHECK(positionMs(engine) == doctest::Approx(500.0).epsilon(0.001));
        CHECK(e.songPositionMs == 500);
        // nach 1700 ms im Clip: 2200 ms im Loop, also 200 ms im zweiten Durchlauf
        e = routing.bar(withOnset, 1000, false);
        e = routing.bar(withOnset, 2700, false);
        CHECK(positionMs(engine) == doctest::Approx(200.0).epsilon(0.001));
        CHECK(e.songPositionMs == 200);
        CHECK_FALSE(e.songRunning);  // die Uhr steht
    }

    SUBCASE("if the Loop panel has the file open the clip plays its version and follows it (L7 a)")
    {
        AudioRouting::Result e = routing.bar(k, 1000, true);
        routing.waitForTones();  // die Klaenge kommen aus dem Hintergrund (Stufe 29e)
        REQUIRE(e.songChanged);
        e = routing.bar(k, 1400, true);
        CHECK_FALSE(e.songChanged);

        // das Panel meldet eine Fassung mit anderem Titel und doppeltem Tempo (Durchlauf 1000 ms)
        Loop open = loop;
        open.tags.title = QStringLiteral("Neuer Titel");
        open.bpm = 240.0;
        reportOpen(filePath, open);
        e = routing.bar(k, 1433, true);
        REQUIRE(e.songChanged);  // er heisst jetzt anders: neu gemeldet
        CHECK(e.song.title == QStringLiteral("Neuer Titel"));
        CHECK(e.song.durationMs == 1000);
        CHECK(e.songDurationMs == 1000);
        // dieselbe Stelle der Uhr liegt woanders im Loop: 433 ms im Clip sind 433 ms im kuerzeren Durchlauf
        CHECK(positionMs(engine) == doctest::Approx(433.0).epsilon(0.01));
        CHECK(engine.number(QStringLiteral("generator")) == 1);  // dieselbe Quelle, kein neuer Klangerzeuger
        CHECK(engine.decoded.size() == 1);                   // die Klaenge sind dieselben: nichts neu geladen

        // eine Meldung ohne Aenderung, und eine fuer eine andere Datei: nichts geschieht
        reportOpen(filePath, open);
        e = routing.bar(k, 1466, true);
        CHECK_FALSE(e.songChanged);
        Loop foreign = loop;
        foreign.tags.title = QStringLiteral("Fremd");
        reportOpen(folder.filePath(QStringLiteral("anderer.lvloop")), foreign);
        e = routing.bar(k, 1500, true);
        CHECK_FALSE(e.songChanged);
        reportOpen({}, {});  // aufraeumen: die Ablage gilt fuer das ganze Programm

        // eine neue Quelle (nach einem Ende) liest wieder die Datei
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
        // D: der Clip beginnt, sein Klang wird noch gerechnet — der Klangerzeuger laeuft, still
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

        // C: das Panel meldet eine Fassung mit einem anderen Klang — bis er da ist, klingt der bisherige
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

    // ein Loop mit Tags und zwei Mustern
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

    LoopPanel panel(services);  // nicht gezeigt: der Takt laeuft trotzdem
    REQUIRE(panel.load(filePath));
    bars();
    CHECK(songs.empty());  // nichts spielt: nichts gemeldet
    CHECK(runningLoop() == nullptr);

    // --- Play: der Loop ist der laufende Song, mit seinen Tags; „laeuft", die Stelle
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
    // das Player-Panel, erst jetzt sichtbar, zeigt ihn als „Loop - <Titel>"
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
    // ein Sprung: die Stelle kommt mit
    panel.setStartPosition(8);  // 8 von 16 Schritten = die Mitte des Durchlaufs
    bars();
    CHECK(positions.back() == static_cast<int>(std::lround(panel.loop().passMs() / 2.0)));
    CHECK(songs.size() == 1);  // derselbe Song: nicht noch einmal

    // --- andere Tags: neu gemeldet
    LoopTags newTags = panel.loop().tags;
    newTags.title = QStringLiteral("Anders");
    panel.setTags(newTags);
    bars();
    REQUIRE(songs.size() == 2);
    CHECK(songs[1].title == QStringLiteral("Anders"));
    CHECK(loopTitle() == QStringLiteral("Loop - Anders"));  // das Panel hoert am Bus mit

    // --- Play pattern: Vorhoeren — der Song des Players gilt wieder
    REQUIRE(panel.playPattern(QStringLiteral("N")));
    bars();
    REQUIRE(songs.size() == 3);
    CHECK(songs[2].filePath == QStringLiteral("song"));  // der Titel des Players
    CHECK(runningLoop() == nullptr);
    CHECK(states.back() == PlaybackState::Paused);

    // --- wieder Play, dann Stop: zurueck zum Player
    REQUIRE(panel.play());
    bars();
    REQUIRE(songs.size() == 4);
    CHECK(songs[3].title == QStringLiteral("Anders"));
    panel.stop();
    bars();
    REQUIRE(songs.size() == 5);
    CHECK(songs[4].filePath == QStringLiteral("song"));
    CHECK(runningLoop() == nullptr);
    CHECK(loopTitle().isEmpty());  // wieder der Titel des Players

    // --- ein Loop ohne Datei meldet sich nicht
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
    QCoreApplication app{argc, argv};  // die mitgelieferten Instrumente
    using namespace lumi::composer;
    QDir rootFolder = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) rootFolder.cdUp();
    const QString filePath = rootFolder.filePath(QStringLiteral("asset/loop/effects_demo.lvloop"));
    Loop withFx;
    REQUIRE(loadLoop(filePath, withFx));
    // die Stelle, an der ein Clip mit Effekten spielt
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
    // die Klaenge kommen aus dem Hintergrund (Stufe 29e); erst der naechste Takt schaltet um —
    // ohne das spielte der Clip still, wenn kein Fall davor den Tonspeicher gefuellt hat
    routing.waitForTones();
    (void)routing.bar(k, at, true);
    REQUIRE(routing.loops() == 1);
    const auto* generator = dynamic_cast<const SoundGenerator*>(engine.generator);
    REQUIRE(generator != nullptr);
    const auto program = generator->program();
    REQUIRE(program != nullptr);
    CHECK(program->effects != nullptr);  // die Effekte der Clips sind im Programm des Composers
    CHECK_FALSE(program->procedure.buses.empty());
    // er rechnet: an der Stelle eines Clips mit Effekten kommt Ton heraus, und nichts ist kaputt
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
    REQUIRE(saveLoop(playLoop({1, 0, 0, 0}), filePath));  // ein Durchlauf 2000 ms

    // A1: der Loop 1000–6000 auf vollem Pegel; A2: derselbe Loop 3000–8000, ab 300 ms, halb so laut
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
    CHECK(routing.loopPositionMs(filePath) == -1.0);  // fuehrt noch nicht
    REQUIRE(routing.apply(engine, player));
    (void)routing.bar(k, 0, true);
    CHECK(routing.loopPositionMs(filePath) == -1.0);  // im Vorlauf: noch kein Clip an der Stelle
    (void)routing.bar(k, 2500, true);
    CHECK(routing.loopPositionMs(filePath) == doctest::Approx(1500.0));
    // die Schreibweise des Pfads zaehlt nicht
    CHECK(routing.loopPositionMs(QDir::toNativeSeparators(filePath)) == doctest::Approx(1500.0));
    CHECK(routing.loopPositionMs(folder.filePath(QStringLiteral("anderer.lvloop"))) == -1.0);
    CHECK(routing.loopPositionMs({}) == -1.0);

    // beide spielen: A1 bei 2500 im Clip = 500 im Durchlauf, A2 bei 500 + 300 = 800 — A1 ist lauter
    (void)routing.bar(k, 3500, true);
    CHECK(routing.loopPositionMs(filePath) == doctest::Approx(500.0));
    // S130 W8 a: beide Stellen, der lauteste zuerst
    REQUIRE(routing.loopPositionsMs(filePath).size() == 2);
    CHECK(routing.loopPositionsMs(filePath)[0] == doctest::Approx(500.0));
    CHECK(routing.loopPositionsMs(filePath)[1] == doctest::Approx(800.0));
    // jetzt ist A2 lauter
    k.channels[0].clips[0].baseLevel = 0.4;
    k.channels[1].clips[0].baseLevel = 1.0;
    (void)routing.bar(k, 3533, true);
    CHECK(routing.loopPositionMs(filePath) == doctest::Approx(833.0));
    REQUIRE(routing.loopPositionsMs(filePath).size() == 2);
    CHECK(routing.loopPositionsMs(filePath)[1] == doctest::Approx(533.0));
    // das Gain zaehlt nicht (W2 a: die Pegelkurve)
    k.channels[0].clips[0].gainDb = 24.0;
    (void)routing.bar(k, 3566, true);
    CHECK(routing.loopPositionMs(filePath) == doctest::Approx(866.0));
    // nur noch A2: hinter dem Ende von A1
    (void)routing.bar(k, 7000, true);
    CHECK(routing.loopPositionMs(filePath) == doctest::Approx(300.0));  // 4000 + 300 = 4300 → 300
    CHECK(routing.loopPositionsMs(filePath).size() == 1);
    // dahinter keiner, und frei gegeben auch nicht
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

    LoopPanel panel(services);  // nicht gezeigt: kein Fenster
    REQUIRE(panel.load(example));
    const Loop& loop = panel.loop();
    const int spt = loop.stepsPerBar();
    // drums_demo: in Drums Grund (Takt 1–4), Fill (5–8), Grund (9–12), Break (13–16)
    const LoopClip& secondBase = loop.channels[0].clips[2];
    REQUIRE(secondBase.pattern == loop.channels[0].clips[0].pattern);
    const QString reason = secondBase.pattern;
    const QString fill = loop.channels[0].clips[1].pattern;
    REQUIRE(panel.openEditor(reason, false));
    DrumEditor* editor = panel.editor();
    REQUIRE(editor != nullptr);
    auto* play = editor->findChild<QPushButton*>(QStringLiteral("drumPlay"));

    // der Haken: da, Vorgabe an, gemerkt
    auto* followPlayhead = panel.findChild<QCheckBox*>(QStringLiteral("loopScrollWithPlayhead"));
    REQUIRE(followPlayhead != nullptr);
    CHECK(followPlayhead->isChecked());
    followPlayhead->setChecked(false);
    CHECK_FALSE(QSettings().value(QStringLiteral("loop/scrollWithPlayhead")).toBool());
    followPlayhead->setChecked(true);

    // nichts spielt: keine Marke
    panel.showStatusNow();
    CHECK(editor->grid()->marker() < 0.0);

    // Play des ganzen Loops, die Stelle in Takt 10, Schritt 4: im zweiten Clip Grund
    REQUIRE(panel.play());
    const int position = (secondBase.startBar + 1) * spt + 3;
    panel.setStartPosition(position);
    panel.showStatusNow();
    CHECK(panel.loopPlayer().positionSteps() == doctest::Approx(position));
    CHECK(panel.barRuler()->isPlaying());
    // die Kaskade (W1 a, Zusatz Patrik): der Editor zeigt die Stelle im Muster, ohne Play pattern
    CHECK(editor->grid()->marker() == doctest::Approx(spt + 3));
    if (play != nullptr) CHECK(play->text() == QStringLiteral("Play pattern"));
    CHECK(panel.barRuler()->followPlayhead() != lumi::ui::Axis::FollowPlayhead::Off);
    // ein anderes Muster im Editor: an dieser Stelle spielt es nicht
    REQUIRE(panel.openEditor(fill, false));
    panel.showStatusNow();
    CHECK(editor->grid()->marker() < 0.0);
    // ohne Haken rollt die Achse nicht mit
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

    LoopPanel panel(services);  // nicht gezeigt: kein Fenster
    REQUIRE(panel.load(example));
    const Loop& loop = panel.loop();
    const int spt = loop.stepsPerBar();
    // drums_demo: in Drums Grund (Takt 1–4), Fill (5–8), Grund (9–12), Break (13–16)
    const QString reason = loop.channels[0].clips[0].pattern;
    REQUIRE(loop.channels[0].clips[2].pattern == reason);
    REQUIRE(panel.openEditor(reason, false));
    DrumEditor* editor = panel.editor();
    REQUIRE(editor != nullptr);

    // der Composer spielt diesen Loop dreimal zugleich: der lauteste in Takt 10, Schritt 4
    // (zweiter Grund), leiser in Takt 2, Schritt 2 (erster Grund) und in Takt 6 (Fill)
    const double msPerStep = 1000.0 / loop.stepsFromMs(1000.0);
    const double loudest = 9 * spt + 3;
    const double softBase = 1 * spt + 1;
    const double softFill = 5 * spt;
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

    // die Achse: die Marke beim lautesten, die beiden anderen blasser
    CHECK(panel.barRuler()->isPlaying());
    const std::vector<double>& beside = panel.barRuler()->secondaryPositionSteps();
    REQUIRE(beside.size() == 2);
    CHECK(beside[0] == doctest::Approx(softBase));
    CHECK(beside[1] == doctest::Approx(softFill));
    // der Editor (Grund): die Marke im zweiten Clip Grund, blass die Stelle im ersten — Fill liegt nicht in Grund
    CHECK(editor->grid()->marker() == doctest::Approx(spt + 3));
    REQUIRE(editor->grid()->secondaryMarkers().size() == 1);
    CHECK(editor->grid()->secondaryMarkers()[0] == doctest::Approx(spt + 1));

    const QString image = qEnvironmentVariable("LUMIVIZ_LOOP_W8_BILD");
    if (!image.isEmpty())
    {
        panel.barRuler()->resize(900, 220);
        CHECK(panel.barRuler()->grab().save(image));
        editor->resize(900, 360);
        CHECK(editor->grab().save(QFileInfo(image).path() + QLatin1Char('/') + QFileInfo(image).completeBaseName() +
                                  QStringLiteral("_editor.png")));
    }

    // spielt er ihn nur noch einmal: keine blassen Marken mehr
    lumi::loop::setComposerQueries(
        {[] { return true; },
         [&](const QString&) { return std::vector<double>{loudest * msPerStep}; },
         [] { return false; }});
    panel.showStatusNow();
    CHECK(panel.barRuler()->secondaryPositionSteps().empty());
    CHECK(editor->grid()->secondaryMarkers().empty());
    CHECK(editor->grid()->marker() == doctest::Approx(spt + 3));
    // und gar nicht: keine Marke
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
    lumi::loop::setComposerQueries({});  // der Composer spielt nicht

    QDir rootFolder = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) rootFolder.cdUp();
    const QString example = rootFolder.filePath(QStringLiteral("asset/loop/drums_demo.lvloop"));
    REQUIRE(QFileInfo::exists(example));

    ServiceContainer services;
    services.registerSingleton<IAudioEngine>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeLoopEngine); });
    services.registerSingleton<IAudioPlayer>(
        [](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new PlaybackPlayer); });

    // wie im Sichttest 11 (beat_A): Grund in Drums ab Takt 1, dazu in Percussion ab Takt 2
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

    LoopPanel panel(services);  // nicht gezeigt: kein Fenster
    REQUIRE(panel.load(file));
    const int spt = panel.loop().stepsPerBar();
    REQUIRE(panel.openEditor(reason, false));
    DrumEditor* editor = panel.editor();
    REQUIRE(editor != nullptr);

    // Play des ganzen Loops, Takt 3, Schritt 13: in Drums Takt 3 des Musters, in Percussion Takt 2
    REQUIRE(panel.play());
    panel.setStartPosition(2 * spt + 12);
    panel.showStatusNow();
    // (der Spieler laeuft zwischen Setzen und Fragen ein paar Mikrosekunden weiter)
    CHECK(editor->grid()->marker() == doctest::Approx(spt + 12).epsilon(0.01));  // Percussion, zuletzt begonnen
    REQUIRE(editor->grid()->secondaryMarkers().size() == 1);
    CHECK(editor->grid()->secondaryMarkers()[0] == doctest::Approx(2 * spt + 12).epsilon(0.01));  // Drums, blasser
    // in Takt 1 liegt nur der Clip in Drums: eine Marke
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
    // ein Loop und ein Song, beide laenger als ihre Quelle (2000 ms)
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
    // der Song wird auf seine Laenge gekuerzt, der Loop bleibt und traegt keine Song-Laenge
    CHECK(k.channels[0].clips[0].endMs == 9000);
    CHECK(k.channels[0].clips[0].quellMs == 0);
    CHECK(k.channels[0].clips[1].endMs == 12000);
    CHECK(k.channels[0].clips[1].quellMs == 2000);

    // ein neuer Loop-Clip ist einen Durchlauf lang und laesst sich beliebig laenger ziehen
    lumi::composer::Channel empty;
    empty.art = ChannelKind::Audio;
    k.channels.push_back(empty);
    REQUIRE(insertSong(k, 1, QStringLiteral("C:/x/beat.lvloop"), 3000, 2000) == 0);
    CHECK(k.channels[1].clips[0].startMs == 3000);
    CHECK(k.channels[1].clips[0].endMs == 5000);
    CHECK(k.channels[1].clips[0].quellMs == 0);
    REQUIRE(dragEdge(k, 1, 0, false, 30000) == 0);
    CHECK(k.channels[1].clips[0].endMs == 30000);
    // ein Song daneben haelt an seiner Laenge an
    REQUIRE(insertSong(k, 1, QStringLiteral("C:/x/lied.mp3"), 40000, 2000) == 1);
    REQUIRE(dragEdge(k, 1, 1, false, 60000) == 1);
    CHECK(k.channels[1].clips[1].endMs == 42000);
    k.channels.pop_back();

    // ueber die Datei: dasselbe
    const QJsonObject json = alsJson(k);
    Composition loaded;
    REQUIRE(fromJson(json, loaded, {}, nullptr, [](const QString&) -> std::int64_t { return 2000; }));
    REQUIRE(loaded.channels.size() == 1);
    REQUIRE(loaded.channels[0].clips.size() == 2);
    CHECK(loaded.channels[0].clips[0].endMs == 9000);
    CHECK(loaded.channels[0].clips[0].quellMs == 0);
}

// =============================================================================
// Stufe 29d: Play wartet auf die Toene (H2 a, TV5 a, TV6 a)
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
    CHECK(firstValue(engine.generator) == 0.0f);  // still, solange gerechnet wird
    CHECK(loopPlayer.jumpTo(2.0));                  // gemerkt: dort beginnt er
    loopPlayer.bar();
    CHECK(loopPlayer.isWaiting());

    engine.hold = false;
    loopPlayer.waitForTones();
    CHECK_FALSE(loopPlayer.isWaiting());
    CHECK_FALSE(loopPlayer.isPreparing());
    CHECK(loopPlayer.positionSteps() == doctest::Approx(2.0));
    REQUIRE(loopPlayer.start(engine, player));  // von vorn
    CHECK(firstValue(engine.generator) == 0.5f);
    loopPlayer.stop();

    // Stop, waehrend gerechnet wird: nichts spielt, nichts wartet
    loopPlayer.setLoop(playLoop({1, 0, 0, 0}, QStringLiteral("C:/s/c.wav")));
    engine.hold = true;
    REQUIRE(loopPlayer.start(engine, player));
    CHECK(loopPlayer.isWaiting());
    loopPlayer.stop();
    CHECK_FALSE(loopPlayer.isPlaying());
    CHECK_FALSE(loopPlayer.isWaiting());
    CHECK_FALSE(loopPlayer.isPreparing());
    engine.hold = false;  // der verworfene Auftrag laeuft aus — der Spieler wartet am Ende auf ihn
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
    REQUIRE(loopPlayer.start(engine, player));  // von vorn: noch das bisherige Programm
    CHECK(firstValue(engine.generator) == 0.5f);

    engine.hold = false;
    loopPlayer.waitForTones();
    CHECK_FALSE(loopPlayer.isPreparing());
    REQUIRE(loopPlayer.start(engine, player));
    CHECK(firstValue(engine.generator) == 0.25f);  // jetzt die Bearbeitung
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
        CHECK_FALSE(loopPlayer.isWaiting());  // nichts zu rechnen: er spielt sofort
        CHECK(firstValue(engine.generator) == 0.5f);
        CHECK(engine.decoded.size() == 1);
    }
    {
        // Play mitten im Vorladen: derselbe Auftrag rechnet weiter, nichts doppelt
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
    toneCache().clear();  // die Kit-Klaenge sollen noch nicht im Speicher liegen
    {
        LoopPanel panel(services);
        auto* play = panel.findChild<QPushButton*>(QStringLiteral("loopPlay"));
        auto* position = panel.findChild<QLabel*>(QStringLiteral("loopPosition"));
        REQUIRE(play != nullptr);
        REQUIRE(position != nullptr);

        engine->hold = true;
        REQUIRE(panel.load(example));
        CHECK(panel.loopPlayer().isPreloading());  // H1 a: beim Oeffnen vorab
        play->click();
        CHECK(play->text() == QStringLiteral("Stop"));
        CHECK(panel.loopPlayer().isWaiting());
        CHECK_FALSE(panel.loopPlayer().isPreloading());  // Play hat den Auftrag uebernommen
        // LS1 a (S253): der Anteil nach der Rechenzeit; ohne fertigen Klang keine Restzeit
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

        // der Drum-Editor: Play pattern wartet, seine Hinweiszeile sagt es (Patrik S142)
        const QString basis = panel.loop().pattern[0].name;
        REQUIRE(panel.openEditor(basis, false));
        DrumEditor* editor = panel.editor();
        REQUIRE(editor != nullptr);
        auto* hint = editor->findChild<QLabel*>(QStringLiteral("drumHint"));
        REQUIRE(hint != nullptr);
        CHECK(hint->text().isEmpty());
        toneCache().clear();  // sonst laege alles schon im Speicher
        engine->hold = true;
        REQUIRE(panel.playPattern(basis));
        CHECK(panel.loopPlayer().isWaiting());
        CHECK(hint->text().startsWith(QStringLiteral("Preparing sounds… 0 %")));
        CHECK(position->text().isEmpty());  // ein Muster allein: im Arrangement keine Stelle
        engine->hold = false;
        panel.waitForTones();
        CHECK(hint->text().isEmpty());
        panel.stop();
    }
    toneCache().clear();  // Klaenge der Engine aus Pappe zu echten Dateien: nicht liegen lassen
}

namespace
{

/// Ein Wegwerf-Ordner `frozen` und ein leerer Tonspeicher fuer einen Fall (Stufe 30f).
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

/// Der Loop des Spielers mit eingefrorenem Clip; `abdruck` = sein jetziger Abdruck.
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
        CHECK(engine.decoded.isEmpty());  // das Muster liegt nur im eingefrorenen Clip
        CHECK(loopPlayer.report().isEmpty());
        loopPlayer.stop();
        // ein zweites Mal: aus dem Tonspeicher, sofort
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
        changed.pattern[0].rows[0][0] = 0.8;  // ein Schlag leiser: ein anderer Abdruck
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
        loopPlayer.waitForTones();  // die Wellenform fehlt: er plant neu
        CHECK_FALSE(QFileInfo::exists(frozenFile(fingerprint)));
        CHECK(frozenOf(loop, 44100, instrumentInfo()).empty());
        loopPlayer.waitForTones();  // die Toene fuer live
        CHECK(firstValue(engine.generator) == 0.5f);
        loopPlayer.stop();
        // neu abgelegt, zaehlt sie wieder
        REQUIRE(storeFrozen(fingerprint, std::vector<float>(200, 0.25f), 44100));
        CHECK(frozenOf(loop, 44100, instrumentInfo()).size() == 1);
    }
}

namespace
{

/// Wie `LoopPappEngine`, aber jede Datei klingt anders und zwei Sekunden lang: `a` 0.5, `b` 0.25,
/// jede andere 0.125 — so hoert man, welcher Klang an welcher Stimme liegt.
class FakeSoundEngine : public FakeLoopEngine
{
public:
    [[nodiscard]] std::vector<float> decodeStereo(const QString& filePath, int rate, double maxSeconds) override
    {
        (void)FakeLoopEngine::decodeStereo(filePath, rate, maxSeconds);  // mitschreiben, halten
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
    // jeder Schritt schlaegt a an: es klingt die ganze Zeit 0.5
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

    // das Panel meldet eine Fassung mit einer neuen Spur vorn (b, ohne Schlag): die Namen sind jetzt
    // [b, a] statt [a] — b wird noch dekodiert
    Loop open = loop;
    open.pattern[0].lanes.insert(open.pattern[0].lanes.begin(),
                                  Track{QStringLiteral("B"), QStringLiteral("C:/s/b.wav"), 1.0, 0.0, false});
    open.pattern[0].rows.insert(open.pattern[0].rows.begin(), std::vector<double>(4, 0.0));
    engine.hold = true;
    reportOpen(filePath, open);
    (void)routing.bar(k, 66, true);
    CHECK(routing.preparation().total == 2);  // b und a — a liegt nicht im Speicher (die Datei gibt es nicht)
    // C: bis b da ist, klingt das bisherige Programm — a auf jedem Schritt
    CHECK(firstValue(engine.generator) == 0.5f);

    engine.hold = false;
    routing.waitForTones();
    (void)routing.bar(k, 99, true);
    CHECK(routing.preparation().total == 0);
    CHECK(firstValue(engine.generator) == 0.5f);  // die neue Fassung: a schlaegt weiter, b schweigt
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
    CHECK(engine.decoded.isEmpty());  // nichts dekodiert: die Wellenform kommt aus `frozen`
    CHECK(firstValue(engine.generator) == 0.25f);
    routing.releaseHold();
}
