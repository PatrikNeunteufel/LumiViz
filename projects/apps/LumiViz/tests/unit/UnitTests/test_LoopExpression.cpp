/**
 ****************************************************************************************
 * @file   test_LoopExpression.cpp
 * @brief  Loop, stage 28c-1a: expression as a level in the compute core
 *         (docs/audio/Spielweisen_Konzept.md §3, decisions Patrik S140: SF5 d, SK4 a,
 *         SK8 a, SK9 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without a window, without engine, without files from the repo: the sounds are
 * computed sine tones.
 *
 * - The contour: the lane of the pattern per pass (before the first point the first one,
 *   a jump at the seam), the curve on the clip in bars, multiplied; behind the end
 *   of the clip the value there.
 * - The level is e² (SK9 a): 0.5 is −12 dB — measured on a drum kit with the curve on the clip,
 *   value for value.
 * - An instrument without strings: the lane shapes the tone over time.
 * - Without lane and curve everything stays as it was; an instrument with strings gets
 *   expression only with stage 28c-2.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"

#include <cmath>
#include <numbers>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

/// One bar of drums (16 steps, 120 BPM: a step is 125 ms) with beats on 0 and 8,
/// as a clip with `times` repeats.
Loop drumLoop(int times = 1)
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("D");
    m.bars = 1;
    m.lanes = {Track(QStringLiteral("Kick"), QStringLiteral("kit:kick"))};
    m.rows = {std::vector<double>(16, 0.0)};
    m.rows[0][0] = 1.0;
    m.rows[0][8] = 1.0;
    loop.pattern = {m};
    loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("D"), 0, times)}}};
    loop.sanitize();
    return loop;
}

/// One bar of an instrument without strings with one note over the whole bar.
Loop instrumentLoop()
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("P");
    m.kind = PatternKind::Instrument;
    m.bars = 1;
    m.instrument = QStringLiteral("probe");
    m.notes = {Note{0, 16, 69}};
    loop.pattern = {m};
    loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), 0, 1)}}};
    loop.sanitize();
    return loop;
}

/// Per sound a sine at 220 Hz, peak 0.5, `ms` long.
Sounds sinus(const Procedure& procedure, int ms)
{
    Sound k;
    const int frames = kRate * ms / 1000;
    for (int i = 0; i < frames; ++i)
    {
        const auto x = static_cast<float>(0.5 * std::sin(2.0 * std::numbers::pi * 220.0 * i / kRate));
        k.data.push_back(x);
        k.data.push_back(x);
    }
    return Sounds(static_cast<std::size_t>(procedure.soundNames.size()), std::make_shared<const Sound>(std::move(k)));
}

std::vector<float> computeLoop(const Loop& loop, int ms)
{
    const Procedure procedure = plane(loop, kRate);
    std::vector<float> out(static_cast<std::size_t>(procedure.passFrames) * 2);
    compute(procedure, sinus(procedure, ms), 0, static_cast<int>(procedure.passFrames), out.data());
    return out;
}

double effective(const std::vector<float>& out, double fromMs, double toMs)
{
    const auto from = static_cast<std::size_t>(fromMs * kRate / 1000.0);
    const auto to = std::min(out.size() / 2, static_cast<std::size_t>(toMs * kRate / 1000.0));
    double sum = 0.0;
    for (std::size_t f = from; f < to; ++f) sum += static_cast<double>(out[2 * f]) * out[2 * f];
    return to > from ? std::sqrt(sum / static_cast<double>(to - from)) : 0.0;
}

}  // namespace

TEST_SUITE("LoopExpression")
{
    TEST_CASE("Loop Expression 28c-1a: the contour — lane per pass; curve on the clip; multiplied; held past the end")
    {
        Loop loop = instrumentLoop();
        loop.pattern.front().timeLanes.from(ControlLane::Expression) = {{4.0, 0.5}, {12.0, 1.0}};
        loop.channels.front().clips.front().repeats = 2;
        loop.channels.front().clips.front().expression = {{0.0, 1.0}, {2.0, 0.0}};  // in bars
        loop.sanitize();
        const Procedure procedure = plane(loop, kRate);
        REQUIRE(procedure.expressions.size() == 1);
        const Expression& a = procedure.expressions.front();
        const double step = procedure.stepFrames;
        const auto at = [&](double s) { return a.value(std::llround(s * step)); };
        // Lane: before the first point the first one (0.5), then linear, at the end of the pass the last one
        // Curve: 1 at bar 0, 0 at bar 2 — so at step s 1 − s/32
        CHECK(at(0.0) == doctest::Approx(0.5 * 1.0));
        CHECK(at(8.0) == doctest::Approx(0.75 * (1.0 - 8.0 / 32.0)).epsilon(1e-3));
        CHECK(at(14.0) == doctest::Approx(1.0 * (1.0 - 14.0 / 32.0)).epsilon(1e-3));
        // at the seam the lane jumps to its first value
        CHECK(at(16.0) == doctest::Approx(0.5 * 0.5).epsilon(1e-3));
        // behind the end of the clip (step 32) the value there applies
        CHECK(a.value(a.end + 10000) == doctest::Approx(a.value(a.end)));
        CHECK(a.level(std::llround(16.0 * step)) == doctest::Approx(0.25 * 0.25).epsilon(1e-3));  // e²
        // every beat of the clip carries the contour
        for (const Voice& voice : procedure.voices)
            for (const Strike& s : voice.strikes) CHECK(s.expression == 0);
    }

    TEST_CASE("Loop Expression 28c-1a: the level is e² — on a drum kit with the curve on the clip; value by value")
    {
        const Loop without = drumLoop();
        Loop half = without;
        half.channels.front().clips.front().expression = {{0.0, 0.5}};
        half.sanitize();
        const std::vector<float> a = computeLoop(without, 300);
        const std::vector<float> b = computeLoop(half, 300);
        REQUIRE(a.size() == b.size());
        double largest = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            CHECK(b[i] == doctest::Approx(0.25 * a[i]).epsilon(1e-6));  // 0,5² — −12 dB
            largest = std::max(largest, static_cast<double>(std::abs(a[i])));
        }
        CHECK(largest > 0.4);
        MESSAGE("e = 0,5: " << 20.0 * std::log10(0.25) << " dB (40 lg e)");
    }

    TEST_CASE("Loop Expression 28c-1a: an instrument without strings — the lane shapes the tone over time")
    {
        Loop loop = instrumentLoop();
        // a crescendo over the bar: 0.2 at 0, 0.95 at 15 (a point at the end of the pattern,
        // step 16, is dropped when sanitizing like a note there)
        loop.pattern.front().timeLanes.from(ControlLane::Expression) = {{0.0, 0.2}, {15.0, 0.95}};
        loop.sanitize();
        REQUIRE(loop.pattern.front().timeLanes.from(ControlLane::Expression).size() == 2);
        const std::vector<float> out = computeLoop(loop, 2000);
        const std::vector<float> flat = computeLoop(instrumentLoop(), 2000);
        // around 250 ms (step 2) e = 0.2 + 0.75 · 2/15 = 0.3, around 1750 ms (step 14) 0.9
        const double early = effective(out, 200.0, 300.0) / effective(flat, 200.0, 300.0);
        const double late = effective(out, 1700.0, 1800.0) / effective(flat, 1700.0, 1800.0);
        MESSAGE("level early " << early << ", late " << late);
        CHECK(early == doctest::Approx(0.3 * 0.3).epsilon(0.05));
        CHECK(late == doctest::Approx(0.9 * 0.9).epsilon(0.05));
    }

    TEST_CASE("Loop Expression 28c-1a: without lane and curve as before; with strings no Expression yet")
    {
        const Procedure without = plane(drumLoop(), kRate);
        CHECK(without.expressions.empty());
        for (const Voice& voice : without.voices)
            for (const Strike& s : voice.strikes) CHECK(s.expression == -1);

        // an instrument with strings: the lane takes effect only with 28c-2 (through the pickups)
        Loop strings = instrumentLoop();
        strings.pattern.front().timeLanes.from(ControlLane::Expression) = {{0.0, 0.5}};
        strings.sanitize();
        const InstrumentLookup guitar = [](const QString&) {
            StringSet set;
            set.openNote = tuningTemplates()[0].openNote;
            return set;
        };
        CHECK(plane(strings, kRate, guitar).expressions.empty());
        CHECK(plane(strings, kRate).expressions.size() == 1);  // without info it counts as a synth
    }
}
