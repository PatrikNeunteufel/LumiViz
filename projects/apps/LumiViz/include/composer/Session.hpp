/**
 * @file Session.hpp
 * @brief Composer: the loaded composition of a window and its transport
 *        (docs/ui/Composer_Konzept.md §7, §8, stage C2b)
 *
 * **Loaded is not on** (Patrik S95): the session holds the composition even when
 * the Composer is off — then the effect chain supplies the image, and things can
 * be prepared in the panel. **Composer on** sets the image source (seam R3), off
 * removes it; composition and position stay.
 *
 * The session is the one place through which menu, panel and startup operate the
 * Composer: loading, Composer on, Play / Pause / Stop / jump, Loop, the end
 * (configurable) and the state across a restart (Resume).
 *
 * Threads: lives in the GUI thread, as a child of the `VisualizerWidget`. The
 * clock is in the image source and is touched only under the render mutex; for
 * the display the session reads the state the image source mirrors per frame —
 * without waiting.
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`.
 */
#pragma once

#include "composer/Composition.hpp"
#include "composer/AudioRouting.hpp"

#include <QObject>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

class IEventBus;
class MultiEffectVisualizer;
class QTimer;
class VisualizerWidget;

namespace lumi::composer
{

class ImageSource;

/// What happens at the end of the composition when Loop is off (decision Patrik
/// S95: all three selectable, default Hold).
enum class AtEnd : int
{
    Hold = 0,       ///< the clock is at the end: black, karaoke is running, Composer stays on
    ToStart = 1,  ///< jump to the start and hold, like Stop
    ComposerOff = 2,  ///< the Composer switches itself off — the effect chain supplies the image
};

class Session : public QObject
{
    Q_OBJECT

public:
    ~Session() override;

    /// The session of this window; created on the first call.
    [[nodiscard]] static Session& forWidget(VisualizerWidget& widget);
    /// The session of this window, if there is one already.
    [[nodiscard]] static Session* find(const VisualizerWidget& widget);

    // --- The composition in the panel ---------------------------------------

    /// Load a `.lvcomp`. The Composer is switched off by this, the position goes to
    /// the start. false = not a composition; everything stays as it was.
    bool load(const QString& filePath, QStringList* report = nullptr);
    /// Opening by hand (menu): load, Composer on and — unless the setting
    /// "holds at the start" is set — play immediately.
    bool openFile(const QString& filePath, QStringList* report = nullptr);
    /// A new, empty composition (one channel) into the panel — without a file yet:
    /// `file()` is empty until it gets a name with `saveTo`.
    /// The Composer is switched off by this.
    void fresh();
    /// Composer off and the composition gone.
    void unload();

    [[nodiscard]] bool loaded() const { return m_loaded; }
    [[nodiscard]] const Composition& composition() const { return m_composition; }
    [[nodiscard]] const QString& file() const { return m_file; }

    // --- Editing and saving (C3a) ---------------------------------------------

    /// Replace the loaded composition with a changed version. File, Composer on,
    /// position and run state stay; if it is currently running, the change is
    /// visible immediately (the renderers of the clips are recreated for this).
    void applyComposition(Composition fresh);
    /// Does the composition deviate from what is in the file?
    [[nodiscard]] bool unsaved() const;
    /// Write to the loaded file. false = nothing loaded or write error.
    bool save();
    /// Write to a different file; it is the loaded one afterwards.
    bool saveTo(const QString& filePath);
    /// Counts loading and unloading — an undo step of an earlier load no longer
    /// applies.
    [[nodiscard]] int loadCount() const { return m_loadCount; }

    // --- Composer on ----------------------------------------------------------

    /// On: the composition supplies the image, at the remembered position, stopped.
    /// Off: the effect chain supplies it again. Without a loaded composition the
    /// Composer stays off.
    void setOn(bool on);
    [[nodiscard]] bool on() const { return source() != nullptr; }

    // --- Transport ------------------------------------------------------------

    /// Play; switches the Composer on if it is off. When at the end: from the
    /// beginning.
    void play();
    void pause();
    /// Stop and go to the start.
    void stop();
    /// Jump to a position; whether the clock is running stays unchanged. Also works
    /// with the Composer off — the position then applies when it is switched on.
    void jumpTo(std::int64_t positionMs);

    [[nodiscard]] bool running() const;
    /// Play waits for the tones of the loop clips (stage 29e, H2 a, TV7 a A): the
    /// clock still stands, it starts as soon as everything is there. `pause` and `stop` cancel.
    [[nodiscard]] bool isWaitingForTones() const { return m_isWaitingForTones; }
    /// How far the tones of all loop clips are prepared: finished ones and all; 0 and 0 =
    /// nothing pending.
    [[nodiscard]] int tonesPrepared() const { return m_tones != nullptr ? m_tones->doneCount() : 0; }
    [[nodiscard]] int tonesToPrepare() const { return m_tones != nullptr ? m_tones->total() : 0; }
    /// What the audio routing computes while playing (TV7 a C and D).
    [[nodiscard]] AudioRouting::Preparation audioPreparation() const { return m_audio.preparation(); }
    /// Wait until the tones of the loop clips are prepared — blocks. For tests.
    void waitForTones();
    [[nodiscard]] std::int64_t positionMs() const;
    /// The position in the rear window that runs at the same time in the loop with
    /// overlap (S99); -1 = none, also with the Composer off.
    [[nodiscard]] std::int64_t secondPositionMs() const;
    [[nodiscard]] std::int64_t lengthMs() const { return m_loaded ? m_composition.length() : 0; }

    /// Loop over the whole composition; persists across a restart
    /// (`composer/loop`).
    void setLoop(bool on);
    [[nodiscard]] bool loop() const { return m_loop; }

    // --- Sync on Effect Chain (C3c) -------------------------------------------
    //
    // While a composition supplies the image, Effect Chain (and Visualizer Config)
    // is either attached to the renderer of the clicked clip — Sync on — or rests.
    // This is announced through `VisualizerChangedEvent`, which both panels follow
    // anyway: no seam. If the Composer is off, they are attached to the chain of
    // the app again.

    /// The EventBus of the app — set once (by the Composer panel). Without it Effect
    /// Chain stays attached to the chain of the app, as before C3c.
    static void setBus(IEventBus* bus);
    /// Switch "Sync on Effect Chain"; persists across a restart
    /// (`composer/syncEffectChain`).
    void setSync(bool on);
    [[nodiscard]] bool sync() const { return m_sync; }
    /// The clip clicked in the Composer, (-1, -1) = none.
    void selectClip(int channel, int clip);

    /// What Effect Chain is currently attached to.
    enum class Slur
    {
        Chain,  ///< to the chain of the app (Composer off — or no bus)
        Idle,   ///< to nothing
        Clip,   ///< to the renderer of the clicked clip
    };
    [[nodiscard]] Slur slur() const { return m_binding; }
    /// The renderer Effect Chain is attached to (only with `Slur::Clip`).
    [[nodiscard]] MultiEffectVisualizer* boundRenderer() const { return m_bound; }
    /// Is a session currently sending its `VisualizerChangedEvent` (seam N16,
    /// S101)? The editors of the karaoke layer ignore such notifications.
    [[nodiscard]] static bool isReportingBinding();

    // --- Saving the chain of a clip (C3c step 2, decision Patrik S95) ---------
    //
    // Always as Save As: the original stays untouched, the clip points to the new
    // file afterwards.

    /// The preset file of the clip Effect Chain is attached to (empty = none).
    [[nodiscard]] QString boundFile() const;
    /// Does the chain of this clip have a host group? (determines the extension)
    [[nodiscard]] bool boundChainHasHostGroup() const;
    /// The other clips of the composition that use the same file as the bound
    /// one — as (channel, clip).
    [[nodiscard]] std::vector<std::pair<int, int>> otherClipsWithFile() const;
    /// Write the chain of the bound clip to `filePath`; it and the clips in `alsoThese`
    /// point to this file afterwards. false = no clip bound, `filePath` is the original,
    /// or write error — then nothing changes.
    bool saveClipChain(const QString& filePath,
                            const std::vector<std::pair<int, int>>& alsoThese = {});

    // --- Settings (QSettings under `composer/…`) ------------------------------

    /// Resume after restart (off by default).
    [[nodiscard]] static bool resumeOn();
    static void setResume(bool on);
    /// Open Composition holds at the start instead of playing immediately (off by default).
    [[nodiscard]] static bool openHolds();
    static void setOpenHolds(bool holds);
    [[nodiscard]] static AtEnd atEnd();
    static void setAtEnd(AtEnd kind);
    /// Switching between player and Composer (request Patrik S98, both on by
    /// default): if the player was playing when the Composer took over the audio, it
    /// continues after the release (`composer/playerResumes`); if the composition
    /// was running when the Composer was switched off, it continues when switched
    /// on (`composer/resumesWhenSwitchedOn`).
    [[nodiscard]] static bool playerResumesPlaying();
    static void setPlayerResumesPlaying(bool on);
    [[nodiscard]] static bool resumesWhenSwitchedOn();
    static void setResumesWhenSwitchedOn(bool on);
    /// Length of an image clip dragged in (request Patrik S98), configurable in
    /// seconds (`composer/newClipSeconds`, default 20, 1 to 600).
    [[nodiscard]] static std::int64_t newClipMs();
    static void setNewClipSeconds(int seconds);
    /// The timeline following the playhead (S102, decision Patrik ZO6): the switch
    /// "Scroll with playhead" of the panel (`composer/scrollWithPlayheadOn`, on by
    /// default) and the kind (`composer/scrollWithPlayhead`: 0 = continuous, the
    /// default — the marker stays in the middle; 1 = page by page).
    [[nodiscard]] static bool followPlayheadOn();
    static void setFollowPlayheadOn(bool on);
    [[nodiscard]] static bool followPlayheadPageWise();
    static void setFollowPlayheadPageWise(bool pageWise);
    /// Sichttest control (S105, decision Patrik L1: a with a setting): the action
    /// `komposition_laden` holds at the start, Composer off — the default. On: it
    /// switches the Composer on and plays
    /// (`composer/sichttestPlaysAfterLoad`).
    [[nodiscard]] static bool sichttestPlaysAfterLoad();
    static void setSichttestPlaysAfterLoad(bool on);

    // --- Across a restart (concept §8 "Der Start") ----------------------------

    /// Record file, "Composer on", position and "was running" — always, even
    /// without a composition, so that no earlier state is left behind.
    void saveState() const;
    /// On startup: put the most recently loaded composition back into the panel;
    /// with Resume its state too. false = there was none (or the file is missing).
    bool redo(QStringList* report = nullptr);

    /// The measurement of the running composition including the start-up per clip to the log.
    void logMeasurement();

    // --- The audio channels (C5, C5b) ------------------------------------------
    //
    // If the Composer is on and the composition has an enabled audio channel, the
    // session controls the audio (`AudioRouting`): the songs of the audio clips run
    // in a mixer of the audio engine and overlay each other, the clock leads, the
    // player is silent and the playlist rests. The session reports the running song
    // like the player does (`TrackChangedEvent`, position and "running" to the
    // renderer). It gets engine, player and bus from the services of the window
    // (seam N7b) — if engine or player is missing, or the engine has no mixer,
    // everything stays as it was.

    /// Does this session currently control the audio?
    [[nodiscard]] bool leadsAudio() const { return m_audio.isLeading(); }
    /// The mixer in which the songs of the composition run — spectrum and waveform of
    /// the sum. 0 = the session does not control the audio.
    [[nodiscard]] std::uint32_t audioMixer() const { return m_audio.mixer(); }
    /// The positions in the pass of the loop `file` as the Composer is currently
    /// playing it (ms; S127, W1 a) — the loudest clip first, then the softer ones
    /// (S130, W8 a); empty = it is not playing it, or it does not control the audio.
    [[nodiscard]] std::vector<double> loopPositionsMs(const QString& file) const
    {
        return m_audio.isLeading() ? m_audio.loopPositionsMs(file) : std::vector<double>{};
    }
    /// The session that controls the audio — there is only one player, so at most
    /// one. nullptr = none.
    [[nodiscard]] static Session* leadingSession();
    /// The most recently reported running song and its position — what the Player
    /// panel shows when it only becomes visible now. `hasSong` false = there has not
    /// been one yet.
    struct AudioState
    {
        bool hasSong = false;
        TrackInfo song;
        int positionMs = 0;
        /// only a disabled clip is at the position (S130, C1 c) — it does not replace
        /// the running song, the Player panel shows it alongside
        bool hasDisabled = false;
        TrackInfo out;
        int disabledPositionMs = 0;
    };
    [[nodiscard]] AudioState audioState() const { return m_audioState; }
    /// Jump to the `share` (0…1) of the running song's length — the position of the
    /// composition is computed from it (click into the bar of the Player panel).
    /// false = there is no running song.
    bool seekInSong(double share);
    /// Jump to the start of the next (`before`) or previous song of the composition.
    /// false = there is none.
    bool jumpToSong(bool before);

Q_SIGNALS:
    /// A different composition is loaded — or none any more.
    void compositionChanged();
    /// The loaded composition was edited (also: undo, redo).
    void compositionEdited();
    /// Composition, Composer on, Loop, transport or the "saved" state have changed.
    void changed();
    /// While the Composer is on: about 30 times per second — read the position again.
    void bar();

private:
    explicit Session(VisualizerWidget& widget);

    [[nodiscard]] ImageSource* source() const;
    void onTick();
    /// Attach Effect Chain to where it belongs according to Composer on, Sync and
    /// selection. What is not possible yet (the render thread has not processed the
    /// request yet) is caught up on by the timer tick.
    void bindChain();
    /// Effect Chain back to the chain of the app — before anything that removes the
    /// image source.
    void detachChain();
    void reportChain();
    void reportNothing();
    /// The karaoke layer (S101): if it has changed on the renderer of the app — or
    /// if it is a different renderer — the image source gets a copy for its karaoke
    /// carrier. Call under the render mutex.
    void syncKaraoke(ImageSource& q);
    /// Per timer tick: take over or release the audio, drive the routing and report
    /// the running song.
    void routeAudio(ImageSource& q);
    /// Release the audio — the playlist is attached again. `notifyBus`: the player's
    /// track counts as the running song again (not when quitting).
    void releaseAudio(bool notifyBus = true);
    /// Compute the tones of all loop clips of the composition ahead (stage 29e, H1 a) —
    /// again only if their names, the rate or an instrument have changed. Reads every
    /// loop file for this (the open version of the loop panel first).
    void prepareTones();
    /// Without reading again: is the job done? true = all tones are there.
    bool tonesPresent();
    /// Start the clock (what `play` does as soon as the tones are there).
    void startClock();
    void discardTones();

    AudioRouting m_audio;
    /// Computes the tones of all loop clips (stage 29e); nullptr = nothing pending.
    std::unique_ptr<lumi::loop::ToneJob> m_tones;
    QStringList m_toneNames;          ///< what `m_tones` (or the finished state) belongs to
    int m_tonesRate = 0;
    std::uint64_t m_tonesVersion = 0;
    bool m_tonesChecked = false;      ///< `m_toneNames` has been determined once
    bool m_isWaitingForTones = false;
    /// Cancelled jobs that are running out; they end with the session at the latest.
    std::vector<std::unique_ptr<lumi::loop::ToneJob>> m_tonesDiscarded;
    bool m_audioFailed = false;  ///< the engine has no mixer: do not try again on every timer tick
    bool m_ranBeforeOff = false;  ///< the composition was running when the Composer was switched off
    bool m_songWasRunning = false;    ///< last reported to the renderer
    int m_reportedRunning = -1;  ///< "the composition is running", last reported to the bus; -1 = never yet
    int m_positionTicks = 0;      ///< timer ticks since the last position to the bus
    int m_disabledTicks = 0;         ///< the same for the disabled clip (S130)
    AudioState m_audioState;

    bool m_sync = false;
    int m_selectedChannel = -1;
    int m_selectedClip = -1;
    Slur m_binding = Slur::Chain;
    MultiEffectVisualizer* m_bound = nullptr;
    bool m_bindingPending = false;  ///< the timer tick should try once more
    int m_pinRevision = -1;
    const void* m_karaokeSource = nullptr;  ///< whose layer the image source has — only for comparison
    std::uint64_t m_karaokeVersion = 0;  ///< and in which version

    VisualizerWidget& m_widget;
    Composition m_composition;
    Composition m_saved;  ///< what is in the file
    QString m_file;
    int m_loadCount = 0;
    bool m_loaded = false;
    bool m_loop = false;
    std::int64_t m_positionMs = 0;  ///< the position while the Composer is off
    QTimer* m_tickTimer = nullptr;
};

}  // namespace lumi::composer
