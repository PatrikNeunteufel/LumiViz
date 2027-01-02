/**
 * @file PlayerChain.hpp
 * @brief Bound notes as the players of the cores `reedPipe` and `jetPipe` share them (37-8a, 37-8b; shared since 38-8a): the chain of a job with its
 *        slides, trills and gestures, when fingers, lip and tongue move, the sound of the tubes one after the other; internal to the library
 *
 * `P` is the performance, `A` the stroke of a core; both name these values alike (`fingerS`, `stepS`, `slideS` …, `chain`, `glides`).
 */
#pragma once

#include "InstrumentModels/common/Dynamics.hpp"
#include "InstrumentModels/woodwind/PlayerValues.hpp"
#include "PlayerTools.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

namespace lumi::core_models::woodwind::player
{

/// How long the fingers take from one key to the next within a glide.
template <class P>
[[nodiscard]] double glideFinger(const P& p) { return 0.6 * p.slideS; }

/// The tongue touches the reed for a bound note `k` from here on.
template <class P, class A>
[[nodiscard]] double touchS(const P& p, const A& a, std::size_t k)
{
    const double before = k > 0 ? a.chain[k - 1].startS : 0.0;
    return a.chain[k].startS - std::min(p.softTongueS, 0.5 * (a.chain[k].startS - before));
}

/// Fingers and lip move from here on: at the start of a bound note, for a tongued one while the tongue is on the reed.
template <class P, class A>
[[nodiscard]] double changeS(const P& p, const A& a, std::size_t k)
{
    constexpr double kTouchS = 0.004;
    return a.chain[k].tongued ? std::min(a.chain[k].startS, touchS(p, a, k) + kTouchS) : a.chain[k].startS;
}

/// The time a motion at the start of link `k` may take: what it wants, but done well before the next note.
template <class P, class A>
[[nodiscard]] double motionS(const P& p, const A& a, std::size_t k, double wanted)
{
    if (a.chain[k].tongued) return std::max(1e-3, std::min(wanted, a.chain[k].startS - changeS(p, a, k)));
    const double end = k + 1 < a.chain.size() ? a.chain[k + 1].startS : a.holdS;
    return std::max(1e-3, std::min(wanted, 0.8 * (end - a.chain[k].startS)));
}

/// Fingers and lip of the change to link `k`: a step of up to a whole tone is slow, a leap is quick.
struct ChangeTimes
{
    double fingerS, lipS;
    bool step;
};
template <class P, class A>
[[nodiscard]] ChangeTimes changeTimes(const P& p, const A& a, std::size_t k)
{
    const int step = std::abs(a.chain[k].note - (k > 0 ? a.chain[k - 1].note : a.note));
    if (a.chain[k].tongued || step > 2) return {p.fingerS, p.lipMoveS, false};
    const double time = a.chain[k].gliding ? glideFinger(p) : p.stepS;
    return {time, time, true};
}

/// The pitch a glide wants at `t`; `hz` without one.
template <class P, class A>
[[nodiscard]] double glidingHz(const P& p, const A& a, double t, double hz)
{
    for (const PitchGlide& g : a.glides)
    {
        if (t < g.fromS || (t >= g.toS && !g.end)) continue;
        const double x = std::min(1.0, (t - g.fromS) / std::max(1e-3, g.toS - g.fromS)), way = g.end ? x * x : 0.5 - 0.5 * std::cos(std::numbers::pi * x);
        return geometric(hz, geometric(g.fromHz, g.toHz, way), p.slideSmooth);
    }
    return hz;
}

/// Reed or air stream are covered this much by the tongue of a bound note [0 … 1] at `t`; it goes when the note begins.
template <class P, class A>
[[nodiscard]] double coveredAt(const P& p, const A& a, double t)
{
    constexpr double kTouchS = 0.004;
    for (std::size_t k = 0; k < a.chain.size(); ++k)
    {
        if (!a.chain[k].tongued) continue;
        const double start = a.chain[k].startS, touch = touchS(p, a, k);
        if (t < touch) return 0.0;
        if (t < start + p.tongueS) return p.softTongueDepth * std::min(1.0, (t - touch) / kTouchS) * std::min(1.0, (start + p.tongueS - t) / p.tongueS);
    }
    return 0.0;
}

/// The stroke up to the first note without a fingering; nothing if it plays all of them.
template <class A, class Plays>
[[nodiscard]] std::optional<A> playable(const A& stroke, const Plays& plays)
{
    for (std::size_t k = 0; k < stroke.chain.size(); ++k)
        if (!plays(stroke.chain[k].note))
        {
            A shorter = stroke;
            shorter.holdS = std::min(stroke.holdS, stroke.chain[k].startS);
            shorter.chain.resize(k);
            return shorter;
        }
    return std::nullopt;
}

/// What one tube sends out: its forward wave from sample `from` on, and its gain (empty = 1).
struct Sounding
{
    std::shared_ptr<const PipeFilter> filter;
    std::size_t from = 0;
    std::vector<double> forward, gain;
};

/// The sound outside from the tubes of a note, `steps` samples.
[[nodiscard]] inline std::vector<double> soundOf(const std::vector<Sounding>& sounding, std::size_t steps)
{
    if (sounding.size() == 1) return soundOutside(*sounding.front().filter, sounding.front().forward);
    std::vector<double> outside(steps, 0.0);
    for (const Sounding& s : sounding)
    {
        const std::vector<double> x = soundOutside(*s.filter, s.forward);
        for (std::size_t i = 0; i < x.size(); ++i) outside[s.from + i] += (i < s.gain.size() ? s.gain[i] : 1.0) * x[i];
    }
    return outside;
}

/// The notes of a job as one chain: pitch, strength and level of each, slides, trills, fall and doit, the end of a staccato note.
/// `levels(note, velocityLevel)`: strength and level over time.
template <class P, class A, class Levels>
void chainFrom(A& a, const ToneJob& job, const P& performance, const Levels& levels)
{
    const auto colourOf = [](const ChainNote& n) { return NoteColour{n.flutter, n.growl, n.subtone}; };
    const ChainNote& first = job.notes.front();
    a.note = first.note;
    a.hz = first.hz;
    a.holdS = static_cast<double>(job.notes.back().end - first.start) / job.rate;
    a.colour = colourOf(first);
    if (const ChainNote& last = job.notes.back(); last.staccato)
    {
        const double startS = static_cast<double>(last.start - first.start) / job.rate;
        a.holdS = startS + std::min(performance.staccatoPart * (a.holdS - startS), performance.staccatoLongestS);
        a.tongueEnds = true;
    }

    dynamics::LevelContour v = levels(first.note, first.velocityLevel.value_or(job.velocityLevel));
    a.strength = {v.start.strength, std::move(v.strength)};
    a.level = {v.start.level, std::move(v.rest)};
    /// The fingers go on to `note`, played like `n`.
    const auto finger = [&](const ChainNote& n, double startS, int note, double hz, bool tongued) {
        const int level = n.velocityLevel.value_or(job.velocityLevel);
        dynamics::LevelContour c = levels(note, level);
        ChainLink l;
        l.startS = startS, l.note = note, l.hz = hz, l.tongued = tongued, l.colour = colourOf(n);
        l.strength = {c.start.strength, std::move(c.strength)};
        l.level = {c.start.level, std::move(c.rest)};
        a.chain.push_back(std::move(l));
    };
    /// The fingers follow a pitch that moves by `semitones` from `from`; `when(s)`: the time at which it has moved by s. Keys without a fingering are left out.
    const auto run = [&](const ChainNote& n, int from, double hz, int semitones, bool withLast, const auto& when) {
        const int way = semitones < 0 ? -1 : 1, count = std::abs(semitones);
        for (int j = 1; j <= count; ++j)
        {
            const int note = from + way * j;
            if ((j < count || !withLast) && fingeringFor(performance.instrument, note) == nullptr) continue;
            const double early = a.chain.empty() ? 1e-3 : a.chain.back().startS + 1e-3;
            finger(n, std::max(early, when(j - 0.5) - 0.5 * glideFinger(performance)), note, hz * std::exp2(way * j / 12.0), false);
            a.chain.back().gliding = true;
        }
    };
    double free = 0.0;  // no glide begins before this time
    for (std::size_t k = 0; k < job.notes.size(); ++k)
    {
        const ChainNote& n = job.notes[k];
        const double startS = static_cast<double>(n.start - first.start) / job.rate;
        const int semitones = k > 0 ? n.note - job.notes[k - 1].note : 0;
        if (k > 0 && n.slur == Slur::Slide && semitones != 0)
        {
            // it arrives at the start of the note
            const double time = std::min(performance.slideS * std::abs(semitones), startS - free), from = startS - time;
            a.glides.push_back({from, startS, job.notes[k - 1].hz, n.hz, false});
            run(n, job.notes[k - 1].note, job.notes[k - 1].hz, semitones, true,
                [&](double s) { return from + time * std::acos(1.0 - 2.0 * s / std::abs(semitones)) / std::numbers::pi; });
            a.chain.back().hz = n.hz;
        }
        else if (k > 0) finger(n, startS, n.note, n.hz, n.slur == Slur::Soft || n.slur == Slur::New);
        free = startS;
        // a trill ends on the note itself, before a slide to the next one
        double endS = k + 1 < job.notes.size() ? static_cast<double>(job.notes[k + 1].start - first.start) / job.rate : a.holdS;
        if (k + 1 < job.notes.size() && job.notes[k + 1].slur == Slur::Slide) endS -= std::min(0.5 * (endS - startS), performance.slideS * std::abs(job.notes[k + 1].note - n.note));
        if (k + 1 == job.notes.size() && n.endGesture != EndGesture::None) endS -= std::min(0.5 * (endS - startS), performance.endLengthS);
        if (n.trill.semitones > 0 && fingeringFor(performance.instrument, n.note + n.trill.semitones) != nullptr)
        {
            const double half = 0.5 / n.trill.rate, from = startS + std::max(n.trill.startS, k == 0 ? 0.03 : performance.stepS);
            const int turns = static_cast<int>(std::floor((endS - from) / half + 1e-6)) / 2;
            for (int j = 0; j < 2 * turns; ++j)
            {
                const bool upper = j % 2 == 0;
                finger(n, from + j * half, n.note + (upper ? n.trill.semitones : 0), upper ? n.hz * std::exp2(n.trill.semitones / 12.0) : n.hz, false);
                if (performance.trillLipHeld != 0) a.chain.back().lipNote = n.note;
                free = from + j * half;
            }
        }
    }
    if (const ChainNote& last = job.notes.back(); last.endGesture != EndGesture::None && performance.endDepth > 0.0)
    {
        const double time = std::min(performance.endLengthS, a.holdS - free), from = a.holdS - time, way = last.endGesture == EndGesture::Fall ? -1.0 : 1.0;
        a.glides.push_back({from, a.holdS, last.hz, last.hz * std::exp2(way * performance.endDepth / 12.0), true});
        run(last, last.note, last.hz, static_cast<int>(way) * static_cast<int>(std::floor(performance.endDepth + 0.5)), false,
            [&](double s) { return from + time * std::sqrt(std::min(1.0, s / performance.endDepth)); });
    }
}

}  // namespace lumi::core_models::woodwind::player
