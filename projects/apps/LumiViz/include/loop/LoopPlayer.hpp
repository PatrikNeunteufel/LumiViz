/**
 * @file LoopPlayer.hpp
 * @brief Loop: a loop plays alone, without a composer
 *        (docs/audio/Loop_Konzept.md, decisions L4 a and L7 a, stage 5b)
 *
 * The loop player takes over the audio for the Loop panel: a mixer of its own in the
 * audio engine, with the `SoundGenerator` in it. Whoever plays has the audio —
 * **ranking composer, Loop panel, player** (decision Patrik S108):
 *
 * - If the composer has the audio, the loop player does not play: `start` refuses,
 *   and a running one stops by itself on the next tick.
 * - As long as the loop player plays, the player is silent. On stop the player resumes
 *   if it was playing before.
 * - Volume and mute of the player apply to the mixer of the loop (as
 *   with the composer).
 *
 * No Qt object, no timer: whoever holds it calls `bar`. Works against
 * `IAudioEngine` and `IAudioPlayer` — in the test against fakes of both.
 *
 * Since stage 29d (decisions H2 a, TV5 a, TV6 a) it loads its sounds via
 * a `ToneJob`: if everything is in the tone cache, it plays immediately; otherwise
 * the job computes in the background. `start` then already takes over the audio
 * but plays silently (`isWaiting`) until the tones are there — `bar` switches over and
 * starts from the beginning (or at the position jumped to in the meantime).
 * If the loop changes while it is playing, the previous program sounds until
 * the new tones are done (`isPreparing`). `preload` computes the tones of an
 * opened loop ahead without playing; Play adopts such a
 * job. Its threads end with the loop player — it is destroyed before the engine
 * (Bootstrap_Integration.md §6.7).
 *
 * Since stage 30f frozen clips play their waveform (`frozenOf`); if
 * one cannot be loaded, it plans again and the clip plays live.
 */
#pragma once

#include "audio/IAudioEngine.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneJob.hpp"

#include <QStringList>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class IAudioPlayer;

namespace lumi::loop
{

class LoopPlayer
{
public:
    /// Does a higher-ranking one have the audio (the composer)? Empty = there is none.
    using Priority = std::function<bool()>;

    explicit LoopPlayer(Priority priority = {});
    ~LoopPlayer();
    LoopPlayer(const LoopPlayer&) = delete;
    LoopPlayer& operator=(const LoopPlayer&) = delete;

    /// Set the loop to be played (it is sanitized). If the
    /// loop player is playing, it applies from the next block; the sounds are only
    /// reloaded if the sounds of the lanes have changed.
    void setLoop(const Loop& loop);
    [[nodiscard]] const Loop& loop() const { return m_loop; }

    /// Take over the audio and play from the beginning. false = the composer has
    /// the audio, or the engine has no mixer — then everything stays as it
    /// was. If it is already playing, it starts from the beginning. If tones are missing, it plays silently
    /// until they are there (`isWaiting`).
    bool start(IAudioEngine& engine, IAudioPlayer& player);
    /// Compute the tones of the set loop ahead without playing (H1 a: when
    /// opening a loop). If it is already playing, this does nothing.
    void preload(IAudioEngine& engine);
    /// It has the audio but no program yet: the tones are being computed (TV5 a, A).
    [[nodiscard]] bool isWaiting() const { return isPlaying() && m_isWaiting; }
    /// A job is computing for playback — while waiting or after an edit
    /// (TV5 a, A and C). Not during preloading.
    [[nodiscard]] bool isPreparing() const { return isPlaying() && m_job != nullptr; }
    /// Is a job from `preload` computing?
    [[nodiscard]] bool isPreloading() const { return m_aheadJob != nullptr; }
    /// How far the job is: finished and all sounds; 0 and 0 without a job.
    [[nodiscard]] int prepared() const { return m_job != nullptr ? m_job->doneCount() : 0; }
    [[nodiscard]] int toPrepare() const { return m_job != nullptr ? m_job->total() : 0; }
    /// LS1 a (S253): how far the job is, weighted by the estimated compute time (0 … 1); 1 without a job.
    [[nodiscard]] double preparationShare() const;
    /// LS1-1 a: this many seconds until all tones are there; empty = cannot be estimated yet or no job.
    [[nodiscard]] std::optional<double> preparationRemainingS() const;
    /// LS2 a: it is already playing while tones are still being computed (`isWaiting` is then false).
    [[nodiscard]] bool isPlayingAhead() const { return isPlaying() && m_partial; }
    /// LS2 a: it is stopped at the position where a tone is still missing and waits silently for it.
    [[nodiscard]] bool isHalted() const;
    /// Wait until the running job is done and switch over — blocks. For
    /// tests and measurements.
    void waitForTones();
    /// Stop and release the audio. With `playerResumes` the player
    /// continues if it was playing at the takeover.
    void stop(bool playerResumes = true);
    [[nodiscard]] bool isPlaying() const { return m_engine != nullptr; }
    /// May it play right now — or does a higher-ranking one have the audio?
    [[nodiscard]] bool mayPlay() const { return !(m_priority && m_priority()); }

    /// One tick (about 30 times per second): stops if the composer has taken over
    /// the audio; keeps the player silent; updates the volume.
    void bar();

    /// The mixer of the loop — spectrum and waveform for the visuals.
    /// INVALID_STREAM = it is not playing.
    [[nodiscard]] AudioStreamHandle mixer() const { return m_mixer; }
    /// Jump to this position of the pass, in steps (decision Patrik
    /// B4, S124). Echo and reverb then forget what they have heard
    /// (`kJumpMs`). false = it is not playing.
    bool jumpTo(double step);
    /// The position in the running pass, in steps (with fraction); 0
    /// if it is not playing.
    [[nodiscard]] double positionSteps() const;
    /// Stage 15k-1 (WV10-1 a): the clock of the playback — the position of the sound generator in
    /// samples since the start, without wrapping at the end of the pass. Written in the audio
    /// thread, readable in every thread (the clock of a recording).
    [[nodiscard]] std::int64_t clock() const { return m_generator.position(); }
    /// The largest magnitude of the sum since the last call — before the
    /// volume of the player. Above 1 the loop clips (L6 a).
    [[nodiscard]] float takePeak() { return m_generator.takePeak(); }
    /// What was noticed when the sounds were last loaded (`Sound not loaded: …`).
    [[nodiscard]] const QStringList& report() const { return m_report; }

    /// The loop player that is playing right now — there is only one audio output, so
    /// at most one. nullptr = none.
    [[nodiscard]] static LoopPlayer* playingInstance();

private:
    /// What a job loads — and what a finished set of sounds belongs to.
    struct SoundSet
    {
        QStringList names;
        int rate = 0;
        std::uint64_t version = 0;  ///< `instrumentRevision()` when triggered
        Frozen frozen;    ///< the clips that play their waveform (stage 30f)
        bool operator==(const SoundSet&) const = default;
    };
    /// `fromStart`: it is just starting — if tones are missing, it plays silently until then.
    /// LS2 a: per name the first onset in the pass from step 0 (samples; ∞ = never needed).
    struct Onsets
    {
        std::vector<double> frames;
        std::vector<double> leads;  ///< per name so many frames earlier it is needed (`Voice::lead`, 36-9d)
        std::int64_t pass = 0;
        double stepFrames = 0.0;
        /// For the start position with a tempo lane (S276): as in the procedure; empty = `stepFrames` applies everywhere.
        std::vector<TempoPoint> tempo;
        double bpm = 0.0;
        int stepsPerBeat = 0;
        int rate = 0;
        /// S323: the planned procedure itself, for every program with these sounds; nullptr = the loop has changed since,
        /// plan again.
        std::shared_ptr<const Procedure> procedure;
    };
    [[nodiscard]] Onsets onsetsOf(const SoundSet& set) const;
    /// A new job for `set`, in the order of the onsets (LS2 a); its onsets go to `onset`.
    [[nodiscard]] std::unique_ptr<ToneJob> newJob(const SoundSet& set, IAudioEngine& engine, Onsets& onset) const;
    /// The distance from the start to the first onset of the name `i` in samples, its lead taken off; empty = never needed.
    [[nodiscard]] std::optional<double> fromStart(std::size_t i) const;
    /// LS2-1 a: is every tone, by the estimate plus margin, done before its onset?
    [[nodiscard]] bool safelyAhead(const ToneJob::Estimate& s) const;
    /// LS2 a: the program with the sounds that are already there and the limit before the first missing one.
    void playAhead(const ToneJob::Estimate& s);
    /// S323: the procedure of the loop with the sounds of `m_jobSet` — planned once per job and change of the loop, not
    /// for every sound that arrives.
    [[nodiscard]] const Procedure& plannedForJob();
    /// LS2 a: check the start while waiting, supply new sounds while playing ahead.
    void checkAhead();
    void loadProgram(bool fromStart);
    /// The set the loop needs now.
    [[nodiscard]] SoundSet currentSet(int rate) const;
    /// Adopt a finished job: its sounds, its report. false = a
    /// frozen waveform could not be loaded (stage 30f): no sounds, plan again.
    bool takeSounds(ToneJob& job, const SoundSet& set);
    /// If the job is done: switch over (and, when waiting, start from the beginning).
    void switchOver();
    /// Cancel a job; it is at rest once its last name is loaded.
    void discard(std::unique_ptr<ToneJob>& job);
    void cleanUp();

    Priority m_priority;
    Loop m_loop;
    SoundGenerator m_generator;  ///< lives longer than its source in the mixer
    std::shared_ptr<const Sounds> m_sounds;
    SoundSet m_set;               ///< what `m_sounds` belongs to
    QStringList m_report;
    std::unique_ptr<ToneJob> m_job;  ///< computes for playback
    SoundSet m_jobSet;
    Onsets m_jobOnsets;             ///< the onsets for `m_jobSet`
    std::unique_ptr<ToneJob> m_aheadJob;    ///< computes ahead (`preload`)
    SoundSet m_aheadSet;
    Onsets m_aheadOnsets;
    bool m_partial = false;               ///< LS2 a: plays while `m_job` is still computing
    int m_partialDoneCount = -1;           ///< this many were done at the last ahead program
    std::int64_t m_startFrame = 0;          ///< the position from which it plays ahead (in the pass)
    std::vector<std::unique_ptr<ToneJob>> m_discarded;  ///< cancelled, their threads are still finishing
    bool m_isWaiting = false;
    double m_startStep = 0.0;  ///< where it jumps to when switching over after waiting
    std::uint64_t m_frozenSeen = 0;  ///< `frozenRevision()` at the last planning (stage 30g)

    IAudioEngine* m_engine = nullptr;
    IAudioPlayer* m_player = nullptr;
    AudioStreamHandle m_mixer = INVALID_STREAM;
    AudioStreamHandle m_source = INVALID_STREAM;
    bool m_playerWasPlaying = false;
    float m_loudness = -1.0f;  ///< last set on the mixer
};

/// The mixer of the playing loop; INVALID_STREAM = none is playing. For
/// the place where the visuals get their audio (like `composer::audioMixer`).
[[nodiscard]] AudioStreamHandle audioMixer();

}  // namespace lumi::loop
