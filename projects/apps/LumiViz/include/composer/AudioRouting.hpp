/**
 * @file AudioRouting.hpp
 * @brief Composer: the audio channels in the mixer (docs/ui/Composer_Konzept.md
 *        §4 and §8, stage C5b)
 *
 * The songs of all enabled audio channels run as sources in ONE mixer of the
 * audio engine and overlay each other, each with its level curve (decisions
 * Patrik S97):
 *
 * - **The clock leads — always.** Per timer tick the session states the position
 *   of the clock; the routing keeps the sources to it: a source is positioned
 *   when its clip is entered, after a jump of the clock and when it has run away
 *   from the clock. If the clock holds, the mixer holds.
 * - **The level** of a clip is the volume of its source in the mix, per timer
 *   tick. Volume and mute of the player apply to the whole mixer.
 * - **The running song** is the clip with the highest value of the level curve at
 *   the position; on a tie the previous one stays, otherwise the top channel
 *   applies. The routing names it in the result of the timer tick — whoever
 *   drives the ticks reports it onward (Karaoke, tags, Tag View …).
 *
 * **Loops** (`.lvloop`, S109, docs/audio/Loop_Konzept.md §4e): a loop lies as a
 * clip in the audio channel like a song. Its source is not a file but a sound
 * generator of its own in the mixer; it repeats until the clip ends. It stays on
 * the clock by the same rule as a song (decision Patrik S109, T1 a) — what is
 * compared and set is the position of the sound generator itself. If the loop
 * panel has the same file open, the clip plays that version, even the unsaved
 * one, and follows every change (L7 a). A loop counts as a running song like any
 * other (decision Patrik S109): title and the other tags are in the `.lvloop`
 * (`LoopTags`), its length is one pass.
 *
 * While the routing has the audio, the player is silent and the playlist rests:
 * it is detached from the player (`setPlaylist(nullptr)`) and attached again on
 * release.
 *
 * No Qt object, no thread, no clock, no event bus. Runs against `IAudioEngine`
 * and `IAudioPlayer` — in the test against fakes of both.
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`.
 */
#pragma once

#include "audio/AudioEvents.hpp"
#include "audio/IAudioEngine.hpp"
#include "composer/Composition.hpp"
#include "loop/ToneJob.hpp"

#include <QString>

#include <cstdint>
#include <memory>
#include <vector>

class IAudioPlayer;
class IPlaylist;

namespace lumi::composer
{

class AudioRouting
{
public:
    /// How far a source may deviate from its base distance to the clock before it is
    /// repositioned. The base distance is the latency of the output: it is measured
    /// once after each positioning (after the grace period) and then counts as
    /// "correct". My own choice (S98), not decided: every repositioning is audible.
    static constexpr std::int64_t kToleranceMs = 80;
    /// After a positioning the source is not checked for this long; after that its
    /// base distance is measured first.
    static constexpr std::int64_t kGracePeriodMs = 500;
    /// A step of the clock between two timer ticks that is larger counts as a jump.
    static constexpr std::int64_t kJumpMs = 1500;
    /// A song is opened (stopped) this long before its start, so that opening the
    /// file does not delay the onset. My own choice (S98).
    static constexpr std::int64_t kPreRollMs = 2000;
    /// "Previous" within the first seconds of a song goes to the song before it.
    static constexpr std::int64_t kBackMs = 3000;

    AudioRouting() = default;
    ~AudioRouting() { releaseHold(false); }
    AudioRouting(const AudioRouting&) = delete;
    AudioRouting& operator=(const AudioRouting&) = delete;

    /// Take over the audio: a mixer is created, the player is stopped, the playlist
    /// rests. false = the engine has no mixer — then everything stays as it was. A
    /// second call while the routing is running does nothing.
    bool apply(IAudioEngine& engine, IAudioPlayer& player);
    /// Release the audio: sources and mixer go, the playlist is attached again. With
    /// `playerResumes` the player continues if it was playing when the audio was
    /// taken over; otherwise it stays stopped.
    void releaseHold(bool playerResumes = false);
    [[nodiscard]] bool isLeading() const { return m_engine != nullptr; }
    /// The mixer — spectrum and waveform of the sum (seam N13). INVALID_STREAM = none.
    [[nodiscard]] AudioStreamHandle mixer() const { return m_mixer; }

    struct Result
    {
        bool hasSong = false;          ///< a song is running at the position
        bool songChanged = false;   ///< a different one than on the last timer tick — `song` is new
        TrackInfo song;                ///< the running song (filled only with `songChanged`)
        std::int64_t songPositionMs = 0; ///< the position in the running song
        int songDurationMs = 0;           ///< its length
        bool songRunning = false;       ///< the clock is running and the song is not over
        /// No song is heard at the position, but a disabled audio clip lies there
        /// (S130, decision Patrik C1 c) — the Player panel names it with "(off)". It is
        /// not a running song: `hasSong` stays false.
        bool hasDisabled = false;
        bool disabledChanged = false;    ///< a different one (or new) since the last timer tick — `out` is new
        TrackInfo out;                 ///< the disabled clip (filled only with `disabledChanged`)
        std::int64_t disabledPositionMs = 0;  ///< the position in it
        int disabledDurationMs = 0;            ///< its length
        /// The player was playing after all (somebody started it) and was stopped on
        /// this timer tick — its notifications have overwritten those of the running
        /// song, whoever drives the ticks reports it once more.
        bool playerHalted = false;
    };
    /// One timer tick: `positionMs` is the position of the clock, `running` whether it is running.
    ///
    /// `loop` (overlap in the loop, S99): in the window the songs of the front and
    /// the rear position play at the same time. A song that lies in both gets a
    /// second source (`Composition::songsOverlap`) — otherwise it plays out its end
    /// and jumps afterwards. Before the wrap-around the first songs of the next
    /// round are opened. The wrap-around itself is not a jump: a source whose song
    /// continues is not repositioned.
    Result bar(const Composition& composition, std::int64_t positionMs, bool running,
                  LoopPlacement loop = {});

    /// The position of the composition at which the `share` (0…1) of the length of
    /// the most recently reported running song is heard — for the click into the
    /// bar of the Player panel. Stays within the clip of the song (clamped). -1 =
    /// there has been no running song yet, or its clip is no longer there.
    [[nodiscard]] std::int64_t positionInRunning(const Composition& composition, double share) const;
    /// The same in the disabled clip the last timer tick reported
    /// (`Result::hasDisabled`, S130). -1 = the last timer tick reported none.
    [[nodiscard]] std::int64_t positionInDisabled(const Composition& composition, double share) const;

    /// How often a source was repositioned because it ran away from the clock —
    /// since the audio was taken over.
    [[nodiscard]] int repositionCount() const { return m_repositionCount; }
    /// What the loop clips are computing in the background (stage 29e, TV7 a): finished ones
    /// and all sounds of their jobs; `gaps` = at least one plays without the missing notes
    /// (D), otherwise the previous program sounds (C). 0 and 0 = nothing to compute.
    struct Preparation
    {
        int doneCount = 0;
        int total = 0;
        bool gaps = false;
    };
    [[nodiscard]] Preparation preparation() const;
    /// Wait until the jobs of the loop clips are done, and switch over — blocks.
    /// For tests.
    void waitForTones();
    /// How many sources the mixer currently has (including those in the pre-roll).
    [[nodiscard]] int sources() const;
    /// How many of them are loops.
    [[nodiscard]] int loops() const;
    /// The position in one pass of the loop `file` (ms) as it was heard on the last
    /// timer tick — for the marker in the Loop panel and in the editors (S127,
    /// decisions Patrik W1 a, W2 a). If several clips of this loop play at the same
    /// time, that of the loudest (level curve, without gain); -1 = no clip of this
    /// loop lies at the position.
    [[nodiscard]] double loopPositionMs(const QString& file) const;
    /// All positions at which the last timer tick played the loop `file` (S130,
    /// decision Patrik W8 a): first that of the loudest clip (like
    /// `loopPositionMs`), then the softer ones by their level. Empty = none.
    [[nodiscard]] std::vector<double> loopPositionsMs(const QString& file) const;

    /// The start of the next (`before`) or previous song of the composition, from
    /// `positionMs` — for Next / Previous. Backward: in the middle of a song first
    /// to its start, in its first seconds to the song before it. -1 = there is
    /// none.
    [[nodiscard]] static std::int64_t songStart(const Composition& composition, std::int64_t positionMs,
                                                 bool before);

private:
    /// How an audio clip is recognized again; empty = none.
    struct Key
    {
        QString file;
        std::int64_t startMs = -1;
        std::int64_t onsetMs = 0;
        [[nodiscard]] bool operator==(const Key& o) const
        {
            return file == o.file && startMs == o.startMs && onsetMs == o.onsetMs;
        }
    };
    /// What a loop clip needs besides the handle: its sound generator, its loop and
    /// the sounds of that loop (in the .cpp).
    struct LoopSource;
    /// An audio clip in the mixer.
    struct Source
    {
        Key key;
        AudioStreamHandle handle = INVALID_STREAM;  ///< INVALID_STREAM = could not be opened
        std::shared_ptr<LoopSource> loop;           ///< only for a loop clip
        int durationMs = 0;
        bool imClip = false;             ///< the clock was within its clip on the last timer tick
        float level = -1.0f;             ///< last set
        /// The position in the song at which the source should have been on the last
        /// timer tick — by it the source is recognized on the next one (two sources of
        /// the same song in the window of the loop) and a jump is noticed.
        std::int64_t targetMs = 0;
        std::int64_t setAtMs = 0;   ///< position of its voice on the timeline at the last positioning
        bool hasBaseOffset = false;           ///< the base distance has been measured since the last positioning
        std::int64_t baseOffsetMs = 0;        ///< position of the source minus clock, as resulting from the output latency
        bool taken = false;           ///< assigned to a voice on this timer tick
    };

    IAudioEngine* m_engine = nullptr;
    IAudioPlayer* m_player = nullptr;
    IPlaylist* m_playlist = nullptr;  ///< the detached playlist
    bool m_playerWasPlaying = false;     ///< it was playing when the routing stopped it
    AudioStreamHandle m_mixer = INVALID_STREAM;
    std::vector<Source> m_sources;
    /// Loops whose source has just been removed from the mixer: their sound
    /// generator lives on for a few timer ticks — a callback of the audio thread
    /// that was already running during the removal should not have the ground pulled
    /// from under it.
    struct Replaced
    {
        std::shared_ptr<LoopSource> loop;
        int bars = 0;
    };
    std::vector<Replaced> m_replaced;
    /// Jobs of the loops that are cancelled and running out (stage 29e); they end with
    /// the routing at the latest — before the engine (Bootstrap_Integration §6.7).
    std::vector<std::unique_ptr<lumi::loop::ToneJob>> m_discarded;
    /// Cancel the job of a loop and let it run out.
    void discardJob(LoopSource& loop);
    float m_loudness = -1.0f;             ///< last set on the mixer
    int m_limiter = -1;               ///< limiter last set on the mixer: 1 on, 0 off, −1 not set yet
    /// Per loop file of the last timer tick: position in the pass and level of its loudest clip.
    struct LoopPosition
    {
        QString file;
        double ms = 0.0;
        double level = -1.0;
    };
    std::vector<LoopPosition> m_loopPositions;

    Key m_running;             ///< the running song of the last timer tick
    int m_runningDurationMs = 0;         ///< its length
    Key m_off;                 ///< the disabled clip of the last timer tick (S130); empty = none
    int m_disabledDurationMs = 0;             ///< its length
    bool m_disabledIsLoop = false;           ///< it is a loop: the position wraps around within the pass
    bool m_ranLast = false;       ///< the clock was running on the last timer tick
    int m_repositionCount = 0;
};

}  // namespace lumi::composer
