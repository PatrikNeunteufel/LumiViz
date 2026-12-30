/**
 * @file LoopPanel.hpp
 * @brief Loop: the panel — the arrangement of a loop
 *        (docs/audio/Loop_Konzept.md §4c, stage 6a; decisions L4 a and L7 a)
 *
 * **File row:** name with asterisk, New, Load…, Save, Save As…. **Playback row:**
 * Play / Stop, BPM, a line with channels, bars and duration, the position as
 * bar and step, Fit. **Axis:** the `BarRuler` with its scroll bars — channels
 * as rows, clips as blocks. **Clip row:** basis, bars and copies of the
 * clicked clip.
 *
 * The panel holds the loop; every change goes through the CommandBus of the app
 * (undo / redo) and applies during playback from the next block on. The editors
 * of the patterns (stage 6b) do not exist yet.
 *
 * Play plays the loop alone, from the start, round and round; the player is
 * silent meanwhile, the visuals react to the loop. If the Composer has the audio,
 * Play is disabled and says why (L7 a); if the loop was playing, it stops.
 */
#pragma once

#include "UI/panels/PanelBase.hpp"
#include "audio/AudioEvents.hpp"  // TrackInfo
#include "loop/Editing.hpp"  // ClipPlace
#include "loop/Freeze.hpp"      // FrozenState (stage 30g)
#include "loop/FreezeJob.hpp"
#include "loop/BounceJob.hpp"  // Stage 15k-2
#include "loop/Loop.hpp"
#include "loop/LoopPlayer.hpp"
#include "services/IEventBus.hpp"

#include <QPointer>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

class QDoubleSpinBox;
class QCheckBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTimer;

namespace lumi::loop
{

class ClipEffectWindow;
class DrumEditor;
class InstrumentEditor;
class BarRuler;
class WaveEditor;
class RecordingWindow;
class MidiWindow;

/// The answer to the confirmation about unsaved changes.
enum class Confirmation
{
    Save,
    Discard,
    Stay
};

class LoopPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit LoopPanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~LoopPanel() override;

    /// The axis scrolls by itself (many channels).
    [[nodiscard]] bool scrollsItself() const override { return true; }
    [[nodiscard]] int preferredArea() const override { return Qt::BottomDockWidgetArea; }
    /// Wide and flat — not the tall format of the other panels.
    [[nodiscard]] QSize sizeHint() const override { return {760, 260}; }

    /// An empty loop with one channel, still without a file.
    void fresh();
    /// Load a `.lvloop`. false = the file is not a loop; everything stays as it was. If a loop is playing, the new one
    /// continues playing.
    bool load(const QString& filePath);
    /// Open a `.lvloop` from outside (double click in the Audio Browser, `LoadLoopEvent`): first the confirmation about
    /// unsaved changes, then load — and the panel comes to the front. false = cancelled or not a loop (that is then in
    /// the report of the panel).
    bool openFile(const QString& filePath);
    /// Open a MIDI file as a new loop (stage 35d, MI1 a): the window *Import MIDI as new loop*; after *Import* the loop
    /// is in the panel, unsaved and without a file. What was open is then gone — the caller asks for confirmation
    /// (*Load...*). false = cancelled, or not a readable MIDI file (that is then in the report of the panel).
    bool loadMidi(const QString& filePath);
    /// *Import MIDI tracks...*: asks for the file, shows the window and puts the selected tracks into the open loop
    /// from the bar given there on — one undo step. false = cancelled or not readable (with a message).
    bool importMidiTracks(int bar);
    /// Write the loop to the file; it is then the file of the panel.
    bool save(const QString& filePath);
    [[nodiscard]] const QString& file() const { return m_file; }
    [[nodiscard]] bool loaded() const { return m_loaded; }
    /// Are there changes that are not in the file?
    [[nodiscard]] bool unsaved() const { return m_loaded && !(m_loop == m_saved); }
    /// Before the loop of the panel would be lost — New, Load, quitting the app (`loop/OpenLoops.hpp`, `mayQuit`): if
    /// there are unsaved changes, the panel asks with Save, Discard and Cancel, like the Composer. false = stay
    /// (Cancel, or saving failed). `prompt` replaces the dialog (for tests without a window).
    [[nodiscard]] bool mayReplace(const QString& title, const std::function<Confirmation()>& prompt = {});

    /// The loop the panel shows and plays.
    [[nodiscard]] const Loop& loop() const { return m_loop; }
    /// Execute a change — through the CommandBus of the app (undo / redo), directly without it.
    void edit(const Loop& fresh, const QString& what);
    /// Set the version, without undo (the commands of the CommandBus do that).
    void setLoop(const Loop& loop);
    /// Set the tags of the loop (title, artist … — the same schema as for a song), with undo.
    void setTags(const LoopTags& tags);
    /// The grid of the whole loop (stage 15a, RS1 a: in the header next to BPM, up to S168 in the drum editor), with
    /// undo; each 1 to `kGridMax` (`setGrid` in Editing.hpp).
    void setGrid(int beatsPerBar, int stepsPerBeat);
    /// The swing of the whole loop, 0 … 1, with undo; a pattern deviates from it by its swing offset (RS1-1 a).
    void setSwing(double swing);
    /// Counts every New and Load: an undo step is only valid for the load in which it was created.
    [[nodiscard]] int loadCount() const { return m_loadCount; }

    /// Play the loaded loop from the start. false = nothing loaded, the Composer has the audio, or there is no audio
    /// engine.
    bool play();
    void stop();
    [[nodiscard]] const LoopPlayer& loopPlayer() const { return m_loopPlayer; }
    /// Wait until the tones in the background are done (stage 29d) — blocks. For tests.
    void waitForTones()
    {
        m_loopPlayer.waitForTones();
        showStatus();
    }
    [[nodiscard]] BarRuler* barRuler() const { return m_barRuler; }

    // --- the drum editor (stage 6b) -------------------------------------------
    /// Show the editor of this basis (it is created the first time). There is one editor window: another basis switches
    /// within it. false = the basis does not exist. `showWindow` false only fills it (for tests without a window).
    bool openEditor(const QString& pattern, bool showWindow = true);
    /// The window of the editor; nullptr as long as no basis has been opened yet.
    [[nodiscard]] DrumEditor* editor() const;
    /// The window of the instrument editor (stage 9b) — `openEditor` selects by the kind of the basis; nullptr as long
    /// as no instrument pattern has been opened yet. There is one window per kind.
    [[nodiscard]] InstrumentEditor* instrumentEditor() const;
    /// The window of the wave editor (stage 15d/15e); nullptr as long as no wave pattern has been opened yet.
    [[nodiscard]] WaveEditor* waveEditor() const;
    /// Stage 15k-1 (SK15k-1 a): open the window *Record sample* in the mode for wave clips — *Record wave clip...* from
    /// `bar` in `channel`, or with `pattern` *Record...* in the wave editor (the take replaces the file of this
    /// pattern, from its first clip on, as long as the pattern). The loop plays along; *Keep take* creates the clip
    /// (one undo step). false = no engine. `showWindow` false only fills it (for tests).
    bool recordWaveClip(int channel, int bar, const QString& pattern = {}, bool showWindow = true);
    [[nodiscard]] RecordingWindow* waveRecording() const;
    /// Audition a tone of the instrument of this basis, one beat long (a click on a key of the instrument editor). If
    /// the loop or a pattern is playing, nothing happens — it is already audible. false = not auditioned.
    bool playTone(const QString& pattern, int height);
    /// The same with an instrument named by its name or by the path of its file — this is how the instrument creator
    /// auditions what it is currently setting (stage 10b).
    /// `soundingMs` greater than zero ("Repeat note" in the creator): the total time the tone may sound, instead of one
    /// beat plus 600 ms.
    bool playInstrumentTone(const QString& soundRef, int height, int soundingMs = 0);
    /// The same with notes (stage 24d, *Play as* in the creator): each at step 0 and one beat long, with string,
    /// articulations, strum and strokes of the pattern — a chord stays a chord.
    bool playInstrumentNotes(const QString& soundRef, const Pattern& notes, int soundingMs = 0);
    /// Audition a chord diagram from the *Chords* window (stage 26e-2, S-T9 a): the notes at their steps and in their
    /// length — *Down-up* strikes twice —, with strum and strokes of the pattern; plus 600 ms release tail.
    bool previewChord(const QString& soundRef, const Pattern& notes);
    /// What the creator auditions: if all notes are at one step, like `playInstrumentNotes` (one beat, with *Repeat
    /// note*); if they are at different ones (*Hammer-on*, *Slide* from *Play as*, stage 26g), they keep steps and
    /// lengths like `previewChord`.
    bool playCreatorNotes(const QString& soundRef, const Pattern& notes, int soundingMs);
    /// Audition one beat of a track of a drum pattern, with volume and pan of the track (Play in the field behind "…"
    /// of the drum editor, stage 11c): its sound — or the tone of its instrument, with Note and Length. false = the
    /// track does not exist, it plays nothing, or the loop is playing.
    bool playTrack(const QString& pattern, int lane);
    /// One beat per track, one beat (of the loop) after the other — with volume and pan of the tracks (▶ and Play all
    /// in the Kits window, stage 21c). false = no track plays anything, or the loop is playing.
    bool playStrikes(const std::vector<Track>& tracks);
    /// B4 (S124): the position where Play starts, in steps; if the loop is playing, it jumps there.
    void setStartPosition(int step);
    /// The clip marked in the loop; empty = none (E1 a: the reference clip of the editors).
    [[nodiscard]] std::optional<ClipPlace> markedClip() const;
    [[nodiscard]] int startPosition() const { return m_startStep; }
    /// Is a tone being auditioned right now?
    [[nodiscard]] bool isPreviewing() const { return m_preview != 0; }
    /// "Play pattern": play only this pattern, round and round — to hear what is being changed. Play in the panel plays the
    /// whole loop again.
    bool playPattern(const QString& pattern);
    /// The pattern that is currently playing on its own; empty = none.
    [[nodiscard]] const QString& soloPattern() const { return m_solo; }
    /// Show marker, position and buttons now — otherwise on the timer tick, as long as the panel or an editor is
    /// visible (for tests without a window).
    void showStatusNow() { showStatus(); }

    // --- the effects on the clip (stage 12d) --------------------------------------
    /// Show the window "Clip effects" for the marked clips (it is created the first time and then follows the markers).
    /// false = no loop loaded. `showWindow` false only fills it (for tests without a window).
    bool openEffects(bool showWindow = true);
    /// "Export audio..." (stage 30c; WX6 a, WX7 a, WX8 a): the window for one clip or — without `clip` — the whole
    /// loop, modal via `lumi::ui::executeDialog` (a test catches it with `setDialogObserverForTests`). false = no loop
    /// loaded.
    bool openExport(std::optional<ClipPlace> clip = std::nullopt);
    /// *Export MIDI...* or — with `channel` — *Export track as MIDI...* (stage 35f, ME1 a): asks for the file via
    /// `BarRuler::askForFilePath` (suggested according to ME5 a, in the folder last chosen for MIDI), writes it and reports
    /// what MIDI does not carry (`lumi::ui::executeDialog`). false = no loop, cancelled, nothing to write or not written.
    bool exportMidi(std::optional<int> channel = std::nullopt);
    /// The name Export and Save suggest (ME5 a): the name of the loop file, otherwise the title, otherwise that of the
    /// loaded MIDI file, otherwise "untitled".
    [[nodiscard]] QString suggestedName() const;
    /// The window; nullptr as long as it has never been opened.
    [[nodiscard]] ClipEffectWindow* effectWindow() const;

    // --- Freeze (stage 30g; decisions F2 a, F5 a, FZ4 a) ---------------------
    /// *Freeze clip* / *Unfreeze clip* for the marked clips — one undo step; when freezing, a job immediately computes
    /// in the background what is missing. false = no clip marked, or nothing changes.
    bool freeze(bool shouldFreeze);
    /// Is a job computing right now?
    [[nodiscard]] bool isFreezing() const { return m_freeze != nullptr; }
    /// Wait until all jobs are done, and apply them — blocks. For tests.
    void waitForFreeze();
    /// What the hint line says while freezing (FZ4 a D); empty = nothing is being computed.
    [[nodiscard]] QString freezeHint() const;

    // --- Bounce (stage 15k-2, decision WV7 a) -------------------------------------
    /// *Bounce to wave clip* for the drum or instrument clip at `place`: computes in the background, stores the file as
    /// a user sample and replaces the clip — one undo step. false = not possible, or a bounce is already running.
    bool bounce(ClipPlace place);
    /// *Bounce again* on the wave clip `place` (with origin): recompute the original clip with the current pattern; the
    /// wave pattern then names the new file.
    bool bounceAgain(ClipPlace place);
    /// *Revert to source*: immediately, one undo step.
    bool restoreSourceOf(ClipPlace place);
    [[nodiscard]] bool isBouncing() const { return m_bounce != nullptr; }
    /// Wait until the bounce is done, and apply it — blocks. For tests.
    void waitForBounce();
    /// What did not succeed in the last bounce (sounds that were missing, a changed clip); empty = nothing.
    [[nodiscard]] const QStringList& bounceReport() const { return m_bounceReport; }

private:
    void startBounce(Loop calculation, ClipPlace place, QString wave);
    void checkBounce();
    void setupUI();
    void askForFilePath();
    void askForTags();
    /// Report file and version to the rest of the program (`loop/OpenLoops.hpp`).
    void reportStatus();
    /// false = cancelled or not written (then with a message).
    bool saveWithDialog(bool saveAs);
    void showFile();
    void showClip();
    void showStatus();
    void onTick();
    /// The whole loop plays on its own: report it as the running song — song change, "playing", position (S127,
    /// decision Patrik 7a). When that ends, the song of the player applies again (or that of the Composer that took
    /// over the audio).
    void reportSong();
    /// End the audition (if one is running): the player stops and gets the loop back.
    void finishPreview();
    /// End the running audition after `durationMs` (a newer tone keeps running).
    void finishPreviewAfter(int durationMs);
    /// Play a tone for one beat: a loop from a pattern like `templateValue` with this one note.
    bool playPreview(const Pattern& templateValue, int height, int soundingMs = 0);
    /// Play the notes of `templateValue` for one beat, each at step 0 (stage 24d).
    bool playPreviewNotes(const Pattern& templateValue, int soundingMs);
    /// Audition a loop from a pattern "Preview" once; after `durationMs` the player stops again and gets the loop of
    /// the panel back.
    bool playAlone(const Pattern& pattern, int durationMs);
    /// The same with a whole loop, from `startStep` on (stage 35d: the first bars of a MIDI track).
    bool playAlone(const Loop& alone, int startStep, int durationMs);
    /// Show a loop without a file (New, MIDI import); `saved` = what counts as unchanged.
    void showNew(const Loop& loop, const Loop& saved);
    /// The window *Import MIDI* with the audition paths; false = Cancel.
    bool executeMidi(MidiWindow& window);
    /// What the player plays: the whole loop — or, for "Play pattern", a loop from one channel with one clip of this
    /// pattern.
    [[nodiscard]] Loop playVersion();
    /// The rate used for freezing: that of the engine (like the player), otherwise 44100.
    [[nodiscard]] int freezeRate();
    /// Start a job for these clips — if one is already computing, they come next.
    void startFreeze(std::vector<ClipPlace> places);
    /// If the job is done: apply the report, start the next one, refresh the markers.
    void checkFreeze();
    /// Determine the state of the frozen clips anew (after every change); what is missing although unchanged is recomputed
    /// (F5 a) — unless it has just failed (until the next change, `afterChange`).
    void determineFreeze(bool afterChange = true);
    /// The markers of the axis from the state and the running job — plus the hourglasses (stage 30h) according to
    /// threshold and style from the settings.
    void showFreezeMarkers();
    /// The compute time per clip without a marker from the tone cache (stage 30h, FZ6 a).
    void determineTimes();
    /// S323: the same with the keys from the last `determineTimes`, while sounds are being computed.
    void updateTimes();

    /// Permanent: a loop from the Audio Browser arrives even if the panel has never been visible.
    IEventBus::SubscriberHandle m_loadSubscription;
    IEventBus::SubscriberHandle m_previewSubscription;  ///< ▶ im Dialog Import package (Publish, S125)
    IEventBus::SubscriberHandle m_importSubscription;   ///< reread after an import (S125)
    QPointer<DrumEditor> m_editor;
    QPointer<InstrumentEditor> m_instrumentEditor;
    QPointer<WaveEditor> m_waveEditor;  ///< Stage 15e
    // --- Stage 15k-1: recording into a wave clip
    QPointer<RecordingWindow> m_waveRecording;
    int m_recordingChannel = -1;
    QString m_recordingPattern;  ///< empty = a new clip; otherwise the pattern whose file is replaced
    bool playRecording(const Loop& version, int playbackBar);
    void holdRecording();
    void applyTake(const QString& soundRef, int startBar, int bars);
    QPointer<ClipEffectWindow> m_effects;
    QPointer<MidiWindow> m_midi;  ///< as long as it is open (stage 35d)
    int m_preview = 0;    ///< the number of the tone being auditioned; 0 = none
    bool m_reportsSong = false;  ///< the loop is reported as the running song (7a)
    TrackInfo m_reported;       ///< as it was reported
    int m_reportedPosition = -1; ///< the position last reported to the bus (ms)
    int m_positionTicks = 0;
    int m_previewNumber = 0;
    /// An auditioned tone whose sound is still being computed (TV6 a): how long it sounds once it is there; 0 = none
    /// waiting.
    int m_previewDurationMs = 0;
    QString m_solo;       ///< the pattern that plays on its own; empty = the whole loop
    float m_peak = 0.0f;  ///< the largest magnitude of the sum since Play or the last change

    LoopPlayer m_loopPlayer;
    Loop m_loop;         ///< what the panel shows and plays
    Loop m_saved;  ///< what is in the file (or was created by New)
    QString m_file;     ///< empty = never saved yet
    /// The MIDI file the loop came from (ME5 a): *Save* suggests its name; empty after the first save or after loading
    /// another file.
    QString m_midiFile;
    bool m_loaded = false;
    int m_loadCount = 0;
    QStringList m_loadReport;  ///< what was noticed when reading the file

    QLabel* m_fileIcon = nullptr;  ///< the file icon of loops in front of the name (S120, A2 a)
    QLabel* m_fileRow = nullptr;
    QPushButton* m_new = nullptr;
    QPushButton* m_load = nullptr;
    QPushButton* m_save = nullptr;
    QPushButton* m_saveAs = nullptr;
    QPushButton* m_publish = nullptr;
    QPushButton* m_export = nullptr;  ///< Export audio... (WX8 a)
    QPushButton* m_exportMidi = nullptr;   ///< Export MIDI... (ME1 a)
    QPushButton* m_tags = nullptr;
    QPushButton* m_play = nullptr;
    QDoubleSpinBox* m_bpm = nullptr;
    QSpinBox* m_beats = nullptr;   ///< Beats per bar (stage 15a, RS1 a)
    QSpinBox* m_perBeat = nullptr;   ///< Steps per beat
    QDoubleSpinBox* m_swing = nullptr;
    QLabel* m_info = nullptr;
    QLabel* m_position = nullptr;
    QProgressBar* m_toneProgress = nullptr;  ///< LS1 a: tones are being computed
    QPushButton* m_fit = nullptr;
    QCheckBox* m_followPlayhead = nullptr;  ///< Scroll with playhead (S127, W3 a)
    QCheckBox* m_limiter = nullptr;    ///< the limiter at the output (27e-3, LL7 a), belongs to the loop
    BarRuler* m_barRuler = nullptr;
    QLabel* m_clipRow = nullptr;
    QLabel* m_hint = nullptr;
    QLabel* m_report = nullptr;
    QTimer* m_tickTimer = nullptr;
    int m_startStep = 0;  ///< B4: where Play starts

    std::unique_ptr<FreezeJob> m_freeze;  ///< is computing (stage 30g); ends before the engine
    std::unique_ptr<BounceJob> m_bounce;  ///< is computing (stage 15k-2); ends before the engine
    QString m_bounceWave;                     ///< *Bounce again*: this wave pattern; empty = a new bounce
    std::optional<Loop> m_bounceBefore;       ///< the clip as it was at the start (`clipFile`) — if it changes, the
                                              ///< bounce is not valid
    QStringList m_bounceReport;
    std::vector<ClipPlace> m_freezeQueue;       ///< come next after the running job
    std::map<std::pair<int, int>, FrozenState> m_freezeState;  ///< per frozen clip
    QStringList m_freezeReport;              ///< what was noticed during the last freeze
    std::vector<ClipPlace> m_freezeFailed;  ///< not again on its own until something changes
    std::map<std::pair<int, int>, ClipComputeTime> m_freezeTime;  ///< compute time per clip, where known (30h;
                                                                  ///< estimated FZ9 a)
    std::vector<ClipSoundKeys> m_clipKeys;  ///< S323: the sounds of the clips, for the loop as `determineTimes` saw it
    std::uint64_t m_placedSeen = ~std::uint64_t{0};   ///< `ToneCache::status().stored` at the last measurement
    int m_timeTicks = 0;  ///< FZ9 a: ticks since the last measurement — measured anew at most about every second
    int m_hintTicks = 0;                              ///< counts ticks until the next look at the settings
};

}  // namespace lumi::loop
