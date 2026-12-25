/**
 * @file ToneState.hpp
 * @brief Loop: how far a tone is in its computation, and whether it should go on (Spielweisen_Konzept.md §4.2, LS1 a,
 *        LS1-1 a)
 *
 * A tone job computes one tone after another per thread (`renderTone`). While a tone is computing, a `ToneState` is
 * attached to the thread: whoever computes the tone in pieces reports its share there (0 … 1) and asks whether the job
 * has been cancelled. Today `computeBridgeTone` reports (the cores with the body at the bridge, NK1 a): its share is
 * what has been computed against the upper limit of the tone — if the tone ends earlier by the pressure, the share
 * jumps to one at the end. A tone that is computed in one go reports nothing; the job then estimates it by time.
 *
 * Thread-local: the tone does not know its job, and `renderTone` keeps its interface. Without `ToneStateOnThread`
 * (a tone for the sound of a test, the preview) the functions report to nowhere and never cancel.
 */
#pragma once

#include <atomic>

namespace lumi::loop
{

/// The state of a tone — the job reads it from another thread.
struct ToneState
{
    std::atomic<double> share{0.0};      ///< 0 … 1, as far as the tone reports it
    const std::atomic<bool>* cancel = nullptr;  ///< the cancellation of the job; nullptr = never
};

/// Attaches `status` to the calling thread for its lifetime (and re-attaches the previous one afterwards).
class ToneStateOnThread
{
public:
    explicit ToneStateOnThread(ToneState* status);
    ~ToneStateOnThread();
    ToneStateOnThread(const ToneStateOnThread&) = delete;
    ToneStateOnThread& operator=(const ToneStateOnThread&) = delete;

private:
    ToneState* m_before;
};

/// Report the share of the tone on the calling thread (0 … 1).
void reportToneShare(double share);
/// Has the job of the tone on the calling thread been cancelled? Then the tone may stop; its result is not valid.
[[nodiscard]] bool toneCancelled();

}  // namespace lumi::loop
