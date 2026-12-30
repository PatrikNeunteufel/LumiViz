/**
 * @file SoundGenerator.hpp
 * @brief Loop: the live source in the mixer (docs/audio/Loop_Konzept.md,
 *        decision L1 a, stage 5)
 *
 * The sound generator is attached to the audio engine's mixer as an `IAudioGenerator` and
 * computes in the audio thread, block by block, what its **program** makes audible at its
 * **position**. Both are set from outside, without stopping the audio thread:
 *
 * - The program is a completely compiled loop with its sounds and
 *   never changes. Whoever adjusts the loop builds a new one and sets it; it applies
 *   from the next block on.
 * - The position is kept by the sound generator itself (evidence §6: BASSmix does not
 *   set it). It counts samples since the start and runs on across the
 *   passes.
 *
 * Whether it runs is decided by the mixer: a paused source is not called.
 */
#pragma once

#include "audio/IAudioEngine.hpp"
#include "loop/Effects.hpp"
#include "loop/ComputeCore.hpp"

#include <atomic>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <vector>

namespace lumi::loop
{

/// The number of samples the sound generator computes in one go if clips
/// have effects — the mixer fetches blocks of up to more than 8000 (evidence §6), but
/// the blocks of the buses are fixed.
inline constexpr int kEffectFrames = 1024;
/// If the position jumps further than this, echo and reverb forget what they
/// have heard; below it (the re-seeking according to T1 a) they keep sounding
/// (decision Patrik S113, G1 b — the value was set by Claude).
inline constexpr int kJumpMs = 200;

/// The memory of a program's effects (G1 b): per bus of the procedure
/// a chain and a block for its unprocessed audio. Created with the
/// program, afterwards touched **only by the audio thread**.
struct EffectState
{
    std::vector<ClipEffectChain> chains;
    std::vector<std::int64_t> tail;  ///< per bus: how long it sounds after its last tone, in samples
    std::vector<std::int64_t> silence;     ///< per bus: for how long no tone has come in
    std::vector<float> buffer;            ///< per bus `2 * kEffectFrames` values
    std::vector<float*> pointer;           ///< per bus the start of its block
    /// Stage 15l: per tap of the procedure `2 * kEffectFrames` values and the start of its block
    std::vector<float> tapBuffer;
    std::vector<float*> tapPointers;
    /// Per bus and effect block of its chain the block of the control signal or nullptr; empty = none
    std::vector<std::vector<const float*>> controller;
    /// SPT-3: with a tempo lane the tempo map of the loop — a gliding echo hears per block the
    /// tempo at its position; empty without a lane.
    std::optional<TempoMap> tempoMap;
};

/// A compiled loop with its sounds — immutable. The sounds
/// are shared: if only a pattern changes, the set stays the same.
struct Program
{
    Procedure procedure;
    std::shared_ptr<const Sounds> sounds;
    /// nullptr if no clip has effects and no channel sounds as a control signal
    /// (stage 15l). The program stays as it is —
    /// what changes here is only what the effects have heard.
    std::shared_ptr<EffectState> effects;
    /// LS2 a (S253): up to this position (samples since the start, like `SoundGenerator::position`) the sounds are
    /// there; there the sound generator pauses — silent, the position stands still — until a program with a later limit
    /// comes. The default: no pause.
    std::int64_t readyUntil = std::numeric_limits<std::int64_t>::max();
};

/// Compile a sanitized loop for `rate` and join it with its sounds
/// (one per track, at the same rate) into a program. `strings` as
/// for `plane` (stage 23b): the same info with which the sounds for
/// `loop.soundNames(strings)` were loaded; `frozen` likewise (stage 30f).
[[nodiscard]] std::shared_ptr<const Program> buildProgram(const Loop& loop, int rate,
                                                           std::shared_ptr<const Sounds> sounds,
                                                           const InstrumentLookup& strings = {},
                                                           const Frozen& frozen = {},
                                                           std::int64_t readyUntil = std::numeric_limits<std::int64_t>::max());

/// S323: the same from a procedure that is already planned (`plane` for the same loop, rate, info and frozen clips) —
/// planning a whole piece takes up to a second, more sounds or a later limit change nothing about it.
[[nodiscard]] std::shared_ptr<const Program> buildProgram(const Loop& loop, Procedure procedure,
                                                           std::shared_ptr<const Sounds> sounds,
                                                           std::int64_t readyUntil = std::numeric_limits<std::int64_t>::max());

class SoundGenerator final : public IAudioGenerator
{
public:
    SoundGenerator() = default;
    SoundGenerator(const SoundGenerator&) = delete;
    SoundGenerator& operator=(const SoundGenerator&) = delete;

    /// Set a new program (nullptr = silence). The position stays
    /// **musically** the same: if the tempo changes, it is converted to the new
    /// step length — the loop does not jump within the bar.
    void setProgram(std::shared_ptr<const Program> program);
    [[nodiscard]] std::shared_ptr<const Program> program() const { return m_program.load(); }

    /// The position in samples since the start.
    void setPosition(std::int64_t frame) { m_position.store(frame < 0 ? 0 : frame); }
    [[nodiscard]] std::int64_t position() const { return m_position.load(); }
    /// The position in the current pass; 0 without a program.
    [[nodiscard]] std::int64_t positionInPass() const;

    /// In the audio thread (`IAudioGenerator`): compute a block and count the
    /// position on. Without a program silence; the position then stands still.
    void render(float* out, int frames) override;

    /// The largest magnitude of the sum since the last call (decision Patrik
    /// S108, L6 a: the core does not limit — above 1 it overdrives); resets
    /// it to zero.
    [[nodiscard]] float takePeak() { return m_peak.exchange(0.0f); }

private:
    std::atomic<float> m_peak{0.0f};
    std::atomic<std::shared_ptr<const Program>> m_program;
    /// The program replaced most recently: keeps it alive so that its memory
    /// is not freed in the audio thread, which still uses it for one more block.
    std::shared_ptr<const Program> m_before;
    std::atomic<std::int64_t> m_position{0};

    // --- only in the audio thread ---
    /// The program the audio thread computed most recently: from it
    /// the next one takes over the memory of its effects.
    std::shared_ptr<const Program> m_inAudioThread;
    /// The position at which the next block starts if nobody jumps.
    std::int64_t m_expected = -1;

    // --- handover from the audio thread back ---
    /// The audio thread hands over a program it no longer needs here
    /// instead of releasing it itself (its memory should not be freed in the
    /// audio thread); `setProgram` cleans it up. If the slot is occupied,
    /// the audio thread does release it itself after all — for that two changes
    /// would have to arrive without `setProgram` having run in between.
    std::shared_ptr<const Program> m_handedOver;
    std::atomic<bool> m_handedOverFull{false};
};

}  // namespace lumi::loop
