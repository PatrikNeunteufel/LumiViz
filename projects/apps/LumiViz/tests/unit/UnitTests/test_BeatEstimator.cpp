/**
 ****************************************************************************************
 * @file   test_BeatEstimator.cpp
 * @brief  Tests for the predictive beat estimator (import phase roadmap 4.4,
 *         port of the AVS bpm.cpp logic) — synthetic onset sequences, no audio
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/modules/processing/BeatEstimator.hpp"

using lumi::modules::BeatEstimator;

namespace
{

/// Simulated frame clock (10 ms ticks) with onsets at a fixed interval
struct Sim
{
    BeatEstimator est{0};
    std::int64_t now = 0;
    int refinedBeats = 0;

    /// @param ms            duration of the simulation
    /// @param onsetInterval onset every N ms (0 = silence)
    void run(int ms, int onsetInterval)
    {
        constexpr int kTick = 10;
        for (int t = 0; t < ms; t += kTick)
        {
            now += kTick;
            const bool onset = onsetInterval > 0 && (now % onsetInterval) == 0;
            if (est.refine(onset, now)) ++refinedBeats;
        }
    }
};

} // namespace

TEST_CASE("BeatEstimator: a constant 120 BPM onset is learned")
{
    Sim sim;
    sim.run(12000, 500);   // 24 onsets on a 500 ms grid
    CHECK(sim.est.bpm() >= 118);   // resync nudge (±1 %) + 10 ms grid
    CHECK(sim.est.bpm() <= 122);
    CHECK(sim.est.confidence() >= 70);
}

TEST_CASE("BeatEstimator: the prediction continues without onsets (fade-out)")
{
    Sim sim;
    sim.run(12000, 500);
    REQUIRE(sim.est.bpm() >= 118);   // resync nudge (±1 %) + 10 ms grid
    REQUIRE(sim.est.bpm() <= 122);

    sim.refinedBeats = 0;
    sim.run(2000, 0);   // silence
    // Expected: ~4 predicted beats in 2 s at 120 BPM
    CHECK(sim.refinedBeats >= 3);
    CHECK(sim.refinedBeats <= 5);
}

TEST_CASE("BeatEstimator: an onset that is too fast (240 BPM) is halved")
{
    Sim sim;
    sim.run(20000, 250);
    CHECK(sim.est.bpm() >= 110);
    CHECK(sim.est.bpm() <= 130);
}

TEST_CASE("BeatEstimator: Sticky freezes the prediction")
{
    Sim sim;
    sim.est.setConfig({/*sticky=*/true, /*onlySticky=*/false});
    sim.run(12000, 500);
    REQUIRE(sim.est.bpm() >= 118);   // resync nudge (±1 %) + 10 ms grid
    REQUIRE(sim.est.bpm() <= 122);

    sim.est.setSticked(true);
    const int locked = sim.est.bpm();
    sim.run(12000, 600);   // tempo change to 100 BPM
    CHECK(sim.est.sticked());
    CHECK(sim.est.bpm() == locked);   // locked in: no adaptation
}

TEST_CASE("BeatEstimator: a tempo change after a track change is learned anew")
{
    // The original adapts to hard tempo jumps WITHIN a track only
    // sluggishly (prediction guesses pollute the history) — that is what
    // the song change detection is for. We test exactly this scenario.
    Sim sim;
    sim.est.setConfig({/*sticky=*/false, /*onlySticky=*/false});
    sim.run(12000, 500);
    REQUIRE(sim.est.bpm() >= 118);   // resync nudge (±1 %) + 10 ms grid
    REQUIRE(sim.est.bpm() <= 122);

    sim.est.notifyTrackChanged(sim.now);
    sim.run(15000, 600);   // new track with 100 BPM
    CHECK(sim.est.bpm() >= 95);
    CHECK(sim.est.bpm() <= 105);
}

TEST_CASE("BeatEstimator: onlySticky passes onsets through unchanged")
{
    Sim sim;
    sim.est.setConfig({/*sticky=*/true, /*onlySticky=*/true});
    sim.run(12000, 500);

    sim.refinedBeats = 0;
    sim.run(2000, 0);   // Silence: no prediction output without locking in
    CHECK(sim.refinedBeats == 0);
}

TEST_CASE("BeatEstimator: a track change resets the learning")
{
    Sim sim;
    sim.run(12000, 500);
    REQUIRE(sim.est.bpm() >= 118);   // resync nudge (±1 %) + 10 ms grid
    REQUIRE(sim.est.bpm() <= 122);
    sim.est.notifyTrackChanged(sim.now);
    CHECK(sim.est.bpm() == 0);
    CHECK_FALSE(sim.est.sticked());
    CHECK(sim.est.confidence() == 0);
}

TEST_CASE("BeatEstimator: Reset gives the learning state")
{
    Sim sim;
    sim.run(12000, 500);
    sim.est.reset(sim.now);
    CHECK(sim.est.bpm() == 0);
    // and learns again afterwards
    sim.run(12000, 500);
    CHECK(sim.est.bpm() >= 118);
    CHECK(sim.est.bpm() <= 122);
}

// =====================================================================================
// BeatModule::updateAvsOnset — onset detector faithful to AVS (import fidelity fix plan A3)
// =====================================================================================

#include "visualizers/modules/processing/BeatModule.hpp"

using lumi::modules::BeatModule;

TEST_CASE("BeatModule AVS onset: silence and soft sound below the floor never fire")
{
    BeatModule beat;
    int fired = 0;
    for (int i = 0; i < 200; ++i)
    {
        if (beat.updateAvsOnset(0.0f)) ++fired;
        // Floor of the original: sum > 576*16  <=>  mean|sample| > 16/128 = 0.125
        if (beat.updateAvsOnset(0.10f)) ++fired;
    }
    CHECK(fired == 0);
}

TEST_CASE("BeatModule AVS onset: a pulse sequence fires discretely per pulse")
{
    BeatModule beat;
    int fired = 0;
    for (int pulse = 0; pulse < 10; ++pulse)
    {
        for (int q = 0; q < 9; ++q)
        {
            if (beat.updateAvsOnset(0.05f)) ++fired;   // background noise
        }
        if (beat.updateAvsOnset(0.6f)) ++fired;        // beat
    }
    // Every beat exactly one event (peak raise + refire guard)
    CHECK(fired == 10);
}

TEST_CASE("BeatModule AVS onset: a sustained level creates no beat burst")
{
    BeatModule beat;
    // Settling at constant loudness: after a few frames the threshold moves
    // above the level (peak1 -> (lt+peak) / 2), then silence.
    int fired = 0;
    for (int i = 0; i < 100; ++i)
    {
        if (beat.updateAvsOnset(0.5f)) ++fired;
    }
    CHECK(fired >= 1);      // the onset itself is a beat
    CHECK(fired <= 4);      // but no continuous firing over 100 frames
}
