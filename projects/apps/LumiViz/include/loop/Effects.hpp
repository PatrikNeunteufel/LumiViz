/**
 * @file Effects.hpp
 * @brief Loop: the effects on the clip as processing units — distortion, echo, reverb
 *        (docs/audio/Loop_Konzept.md §4g, Patrik's decisions S113: E2 b, G1 b)
 *
 * By G1 b the effects of a clip are computed block by block in the audio thread.
 * Only the units are here: they know neither the loop nor the engine. A
 * `ClipEffectChain` is what ONE clip needs — the effect blocks of its chain
 * (filter, distortion, echo, reverb), in their sequence (stage 16b).
 *
 * The memory of the loop sits here (the compute core stays without one): echo and
 * reverb ring on. The same input gives the same output, no matter in which blocks
 * it is computed — so everything can be checked without audio.
 *
 * **In the audio thread** allowed: `compute` and `clear` — they allocate no memory.
 * **Not in the audio thread:** `setUp` (creates the delays).
 */
#pragma once

#include "loop/Loop.hpp"

#include <array>
#include <cstdint>
#include <variant>
#include <vector>

namespace lumi::loop
{

/// How long a clip with these effects still sounds after its last tone, in
/// seconds — until echo and reverb have fallen by 60 dB. 0 if neither echo nor
/// reverb is on. If there are several in the chain, each one counts.
[[nodiscard]] double tailSeconds(const ClipEffects& effects, double bpm);

/// Distortion: reshapes the instantaneous value, followed by a low-pass for the
/// timbre. Soft parts become louder, the peak does not: an input up to 1
/// stays up to 1.
class Distortion
{
public:
    void setUp(const ClipDistortion& values, int rate);
    void clear();
    void compute(float* stereo, int frames);
    void apply(Distortion& old) { m_state = old.m_state; }

private:
    bool m_an = false;
    float m_strength = 0.0f;  ///< 8 * Drive
    float m_norm = 1.0f;     ///< 1 / tanh(m_strength)
    float m_low = 1.0f;     ///< coefficient of the low-pass, 1 = open
    float m_mix = 1.0f;
    std::array<float, 2> m_state{};
};

/// Echo: a delay with feedback, a low-pass in the feedback path (every
/// repeat becomes darker). Left and right separate.
class EchoEffect
{
public:
    /// `bpm` determines the length: the time is a note value. With `slowestBpm` > 0 (the loop
    /// carries a tempo lane, SPT-3, TP1 a) the delay **glides** with the tempo that `setTempo`
    /// gives per block; the memory is large enough for the slowest tempo. In a ramp the pitch of
    /// the repeats changes slightly, as with a tape echo.
    void setUp(const ClipEcho& values, int rate, double bpm, double slowestBpm = 0.0);
    /// Only when gliding: the tempo at the start and at the end of the next block; in between the
    /// delay glides linearly. Allocates no memory.
    void setTempo(double bpmStart, double bpmEnd);
    void clear();
    void compute(float* stereo, int frames);
    /// The delay in samples; 0 = off. When gliding, the one at the start of the next block.
    [[nodiscard]] int delay() const;
    /// Adopt the memory of `old` if it matches (the same delay, when gliding the
    /// same memory size); `old` has this one afterwards. Allocates no memory.
    void apply(EchoEffect& old);

private:
    void computeSliding(float* stereo, int frames);

    bool m_an = false;
    int m_length = 0;  ///< fixed: the delay; gliding: the length of the memory
    int m_position = 0;
    bool m_sliding = false;
    double m_beatsTimesRate = 0.0;  ///< gliding: beats of the echo time times 60 times rate
    double m_delayFrom = 0.0;  ///< gliding: delay at the start of the block, in samples
    double m_delayTo = 0.0;
    float m_feedback = 0.0f;
    float m_damping = 0.0f;
    float m_mix = 0.0f;
    std::vector<float> m_memory;  ///< stereo, `2 * m_length`
    std::array<float, 2> m_state{};
};

/// Reverb: eight damped comb filters in parallel, followed by four all-passes, per
/// side — the design of Freeverb (Jezar, public domain). The feedback of each comb
/// follows from `seconds`: after this time it has fallen by 60 dB.
class ReverbEffect
{
public:
    void setUp(const ClipHall& values, int rate);
    void clear();
    void compute(float* stereo, int frames);
    /// As with the echo: only if all lengths are equal (the same size).
    void apply(ReverbEffect& old);

private:
    static constexpr int kCombs = 8;
    static constexpr int kAllPasses = 4;
    struct Comb
    {
        std::vector<float> memory;
        int position = 0;
        float feedback = 0.0f;
        float state = 0.0f;
    };
    struct Allpass
    {
        std::vector<float> memory;
        int position = 0;
    };

    bool m_an = false;
    float m_damping = 0.0f;
    float m_mix = 0.0f;
    std::array<std::array<Comb, kCombs>, 2> m_combs;
    std::array<std::array<Allpass, kAllPasses>, 2> m_allPasses;
};

/// Filter (stage 16b; decision Patrik S117, K3 a): second-order low-pass, high-pass or
/// band-pass with the cutoff in hertz — it follows no pitch and no envelope. The
/// resonance acts as on the filter of a layer: the Q factor grows from 0.707 to around
/// 11, with low-pass and high-pass the tone is turned down along with it. Left and
/// right separate.
class FilterEffect
{
public:
    void setUp(const ClipFilter& values, int rate);
    void clear();
    void compute(float* stereo, int frames);
    void apply(FilterEffect& old) { m_state = old.m_state; }

private:
    struct State
    {
        double x1 = 0.0;
        double x2 = 0.0;
        double y1 = 0.0;
        double y2 = 0.0;
    };
    bool m_an = false;
    double m_b0 = 1.0;
    double m_b1 = 0.0;
    double m_b2 = 0.0;
    double m_a1 = 0.0;
    double m_a2 = 0.0;
    double m_loudness = 1.0;
    std::array<State, 2> m_state{};
};

/// Sidechain (stage 15l, Patrik's decisions WV5 a, ST1 a): lowers the tone when the
/// control signal is loud. The envelope follows the peak of both sides of the control signal
/// (Attack when rising, Release when falling, first-order low-passes), at most 1;
/// the tone becomes softer by `depthDb` times envelope dB. Without a control signal it stays as it is.
class SidechainEffect
{
public:
    void setUp(const ClipSidechain& values, int rate);
    void clear() { m_envelope = 0.0f; }
    /// `controller`: the block of the referenced channel (stereo, `2 * frames` values); nullptr = none.
    void compute(float* stereo, int frames, const float* controller);
    void apply(SidechainEffect& old) { m_envelope = old.m_envelope; }

private:
    bool m_an = false;
    float m_depth = 0.0f;   ///< ln(10) / 20 · `depthDb`: the factor is exp(−m_depth · envelope)
    float m_attack = 1.0f;  ///< coefficient when rising
    float m_release = 1.0f; ///< coefficient when falling
    float m_envelope = 0.0f;
};

/// What a clip needs: the effect blocks of its chain, from front to back
/// (since stage 16b; before that fixed distortion, echo, reverb). A disabled
/// effect block is in the chain and is skipped.
class ClipEffectChain
{
public:
    /// Apply the values and create the delays; the memory is empty
    /// afterwards. Allocates memory — not in the audio thread.
    void setUp(const ClipEffects& effects, int rate, double bpm, double slowestBpm = 0.0);
    /// SPT-3: the tempo at the start and end of the next block to every gliding echo.
    void setTempo(double bpmStart, double bpmEnd);
    /// Echo and reverb forget what they have heard (after a far jump of the
    /// position, G1 b). Allocates no memory.
    void clear();
    /// Process a block in place (stereo, `2 * frames` values). `controller` (stage 15l): per
    /// effect block of the chain the block of its control signal or nullptr; without `controller`
    /// none has one.
    void compute(float* stereo, int frames, const float* const* controller = nullptr);
    [[nodiscard]] bool an() const { return m_an; }
    /// Adopt the memory that matches from the chain of the same clip in the previous
    /// program: if someone changes only Mix, Feedback, Decay or Damping — or the
    /// pattern —, the tail is not cut off. If the echo time, the tempo or the size of
    /// the room changes, this effect starts empty. The first effect block of a kind here
    /// belongs to the first one there, the second to the second — moving an effect
    /// block or adding one of a different kind cuts nothing off. Allowed in the
    /// audio thread: allocates no memory.
    void apply(ClipEffectChain& old);

private:
    using ChainLink = std::variant<FilterEffect, Distortion, EchoEffect, ReverbEffect, SidechainEffect>;
    bool m_an = false;
    std::vector<ChainLink> m_chainMembers;  ///< one per effect block of the chain, in its order
};

}  // namespace lumi::loop
