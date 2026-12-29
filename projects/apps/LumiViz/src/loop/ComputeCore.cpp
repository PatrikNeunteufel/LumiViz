/**
 * @file ComputeCore.cpp
 * @brief Loop: turns a loop and a position into samples
 */

#include "loop/ComputeCore.hpp"

#include "InstrumentCore/Strike.hpp"  // velocityRemainder (stage 31b, in the library since S175)
#include "loop/Noises.hpp"  // release and pedal (S303)
#include "loop/SympatheticResonance.hpp"  // the windows of the sympathetic resonance (31e-2)
#include "loop/PedalPlan.hpp"
#include "loop/BowPlan.hpp"  // 36-8e
#include "loop/StringPlan.hpp"
#include "loop/Piecewise.hpp"
#include "loop/WaveSound.hpp"

#include <QHash>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <utility>

namespace lumi::loop
{

namespace
{

/// The voice of a wave pattern in `voiceOf`: no track has this number.
constexpr std::size_t kWaveVoice = std::numeric_limits<std::size_t>::max();

/// The curve of a lane over the repeats of a clip (stage 28c-1): per pass the first value at the start, the points, the
/// last one up to the seam.
Pieces overRepeats(const std::vector<LanePoint>& lane, double clipStep, double steps, int times,
                               const TempoMap& axis, int rate)
{
    Pieces pieces;
    if (lane.empty()) return pieces;
    // SPT-3: without a tempo lane `(clipStep + step) * stepFrames`
    const auto frame = [&](double step) { return std::llround(axis.frameAt(clipStep + step, rate)); };
    for (int r = 0; r < times; ++r)
    {
        const double before = r * steps;
        pieces.emplace_back(frame(before), lane.front().value);
        for (const LanePoint& p : lane) pieces.emplace_back(frame(before + p.position), p.value);
        pieces.emplace_back(frame(before + steps), lane.back().value);
    }
    return pieces;
}

/// The channels whose control signal the effect blocks in the channel `channel` get (stage 15l): only effective ones — the
/// clip not frozen (its effects are contained in the waveform), its effects active, the effect block on —, without a cycle
/// (`controlChannel`).
std::vector<int> namedChannels(const Loop& loop, std::size_t channel, const Frozen& frozen)
{
    std::vector<int> targets;
    for (const LoopClip& clip : loop.channels[channel].clips)
    {
        if (!clip.effectsActive() || frozen.contains({static_cast<int>(channel), clip.startBar})) continue;
        for (const ClipEffectBlock& effectBlock : clip.effects.series)
            if (effectBlockOn(effectBlock))
                if (const int target = controlChannel(loop, static_cast<int>(channel), effectBlock); target >= 0) targets.push_back(target);
    }
    return targets;
}

/// The taps (stage 15l, WV5 a): starting from the channels that are switched on, every channel named by an effective effect
/// block, also indirectly — one each, each after those whose signal it needs itself (always possible without a cycle).
/// `tapOf` gets the index or -1 per channel.
std::vector<Tap> planTaps(const Loop& loop, const Frozen& frozen, std::vector<int>& tapOf)
{
    std::vector<Tap> taps;
    tapOf.assign(loop.channels.size(), -1);
    std::vector<bool> visited(loop.channels.size(), false);
    const auto visit = [&](const auto& self, std::size_t channel) -> void {
        for (const int target : namedChannels(loop, channel, frozen))
        {
            const auto z = static_cast<std::size_t>(target);
            if (visited[z]) continue;
            visited[z] = true;
            self(self, z);  // first what the named channel itself needs
            tapOf[z] = static_cast<int>(taps.size());
            taps.push_back(Tap{target, 0.0f, {}});
        }
    };
    for (std::size_t k = 0; k < loop.channels.size(); ++k)
        if (loop.channels[k].on) visit(visit, k);
    return taps;
}

}  // namespace

double Expression::value(std::int64_t frame) const
{
    const std::int64_t x = std::min(frame, end);
    PieceReader m(pattern);
    PieceReader c(clip);
    return m.at(x) * c.at(x);
}

Procedure plane(const Loop& loop, int rate, const InstrumentLookup& strings, const Frozen& frozen)
{
    Procedure procedure;
    procedure.rate = rate;
    procedure.soundNames = loop.soundNames(strings, frozen);
    procedure.bpm = loop.bpm;
    procedure.tempo = loop.tempo;
    procedure.stepsPerBeat = loop.stepsPerBeat;
    if (rate <= 0 || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return procedure;

    // SPT-3: the position of a step in frames via the tempo map — without a tempo lane exactly `step * stepFrames` with
    // `stepFrames = rate * 60 / bpm / stepsPerBeat`
    const TempoMap axis = loop.timeline();
    const auto frameAt = [&](double step) { return axis.frameAt(step, rate); };
    const auto stepFramesAt = [&](double step) { return axis.stepFramesAt(step, rate); };
    const double stepFrames = stepFramesAt(0.0);
    procedure.stepFrames = stepFrames;
    // Stage 15a (RS1-1 a): the swing per pattern — that of the loop with the offset of the pattern, in the length of
    // the step at its position
    const auto swingFramesAt = [&](const Pattern& m, double step) {
        return swingOf(loop, m) * 0.5 * stepFramesAt(step);
    };
    const int perBar = loop.stepsPerBar();
    QHash<QString, int> soundOf;
    for (int i = 0; i < procedure.soundNames.size(); ++i) soundOf.insert(procedure.soundNames[i], i);
    // Stage 15l (WV5 a): the channels an effect block names as its control signal
    std::vector<int> tapOf;
    procedure.taps = planTaps(loop, frozen, tapOf);

    for (std::size_t channelIndex = 0; channelIndex < loop.channels.size(); ++channelIndex)
    {
        const Channel& channel = loop.channels[channelIndex];
        // a named channel sounds even when switched off — only as a control signal (before the switch)
        const int tap = tapOf[channelIndex];
        if (!channel.on && tap < 0) continue;
        // the fader (stage 27e-1) and the volume of the loop (stage 30, WX5 a): without effects on the beat, with
        // effects on the bus — after the effects, as on a mixing console. In a named channel the tap carries both,
        // after the control signal (15l).
        const double fader = channel.gainFactor();
        const auto output = static_cast<float>(channel.on ? fader * loop.loudness : 0.0);
        if (tap >= 0) procedure.taps[static_cast<std::size_t>(tap)].factor = output;
        const double faderWithoutBus = tap < 0 ? fader : 1.0;
        const double loopWithoutBus = tap < 0 ? loop.loudness : 1.0;
        // per channel: (pattern, track) -> voice
        std::map<std::pair<const Pattern*, std::size_t>, std::size_t> voiceOf;
        // per channel: (instrument pattern, tone) -> voice. Every tone — pitch and duration — is a voice of its own: a
        // chord sounds together, and only the same tone cuts itself off.
        std::map<std::pair<const Pattern*, int>, std::size_t> toneVoiceOf;
        // the tones of the string instruments per occurrence (stage 23b); empty without `strings`
        const std::vector<ClipTones> stringTones = tonesInChannel(loop, channelIndex, strings);
        // 31e-2: per clip what a window of the sympathetic resonance carries on its beat (volume, bus, expression, tap)
        struct AtStrike
        {
            bool isSet = false;
            double loudness = 1.0;
            double pan = 0.0;
            int bus = -1;
            int expression = -1;
            int tap = -1;
        };
        std::vector<AtStrike> atStrike(channel.clips.size());
        for (std::size_t clipNr = 0; clipNr < channel.clips.size(); ++clipNr)
        {
            const LoopClip& clip = channel.clips[clipNr];
            const ClipTones& tonesOfClip = stringTones[clipNr];
            const Pattern* pattern = loop.findPattern(clip.pattern);
            if (pattern == nullptr) continue;
            // 36-9d (BO38 a): the players of a section begin before the beat
            const std::int64_t leadOfPattern =
                pattern->kind == PatternKind::Instrument && strings ? std::llround(strings(pattern->instrument).leadS * rate) : 0;
            // frozen (stage 30f): the waveform as one sound from the start of the clip, with fader and volume of the
            // loop (F3 a) — effects and expression are contained in it
            if (const auto place = frozen.find({static_cast<int>(channelIndex), clip.startBar}); place != frozen.end())
            {
                Voice voice;
                voice.sound = soundOf.value(frozenSound(place->second), -1);
                voice.cuts = false;  // FV1 a
                voice.lead = leadOfPattern;
                Strike strike;
                strike.frame = std::llround(frameAt(static_cast<double>(clip.startBar) * perBar));
                strike.left = static_cast<float>(faderWithoutBus * loopWithoutBus);
                strike.right = strike.left;
                strike.tap = tap;
                voice.strikes.push_back(strike);
                procedure.voices.push_back(std::move(voice));
                continue;
            }
            // a clip with effects: its beats go into a bus of their own — not if its switch is off (E1 a): then it
            // sounds dry
            int bus = -1;
            if (clip.effectsActive())
            {
                bus = static_cast<int>(procedure.buses.size());
                Bus fresh{static_cast<int>(channelIndex), clip.startBar, clip.effects,
                        tap < 0 ? static_cast<float>(fader * loop.loudness) : output};
                // Stage 15l: per effect block the control signal it gets
                fresh.tap = tap;
                for (const ClipEffectBlock& effectBlock : clip.effects.series)
                {
                    const int target = effectBlockOn(effectBlock) ? controlChannel(loop, static_cast<int>(channelIndex), effectBlock) : -1;
                    fresh.controller.push_back(target >= 0 ? tapOf[static_cast<std::size_t>(target)] : -1);
                }
                if (std::all_of(fresh.controller.begin(), fresh.controller.end(), [](int s) { return s < 0; })) fresh.controller.clear();
                if (tap >= 0) procedure.taps[static_cast<std::size_t>(tap)].buses.push_back(bus);
                procedure.buses.push_back(std::move(fresh));
            }
            const double faderAtStrike = bus < 0 ? faderWithoutBus : 1.0;
            const double loopAtStrike = bus < 0 ? loopWithoutBus : 1.0;
            const int tapAtStrike = bus < 0 ? tap : -1;
            // Expression (stage 28c-1): the lane of the pattern and the curve of the clip — for a drum kit only the
            // curve; an instrument with strings carries it in the tone (28c-2b, SK12 a); a wave pattern (stage 15c)
            // like an instrument without strings XB1 a (S296): an instrument with sustained excitation (brass, reed)
            // carries it in the tone, as the strength of the excitation
            int expression = -1;
            const bool inTone = pattern->kind == PatternKind::Instrument && strings && expressionInTone(strings(pattern->instrument));
            if (tonesOfClip.empty() && !inTone)
            {
                static const std::vector<LanePoint> kNone;
                const std::vector<LanePoint>& lane = pattern->kind == PatternKind::Instrument || pattern->kind == PatternKind::Wave
                                                         ? pattern->timeLanes.from(ControlLane::Expression)
                                                         : kNone;
                if (!lane.empty() || !clip.expression.empty())
                {
                    const double steps = static_cast<double>(pattern->bars) * perBar;
                    const double clipStep = static_cast<double>(clip.startBar) * perBar;
                    const int times = std::max(1, clip.repeats);
                    Expression a;
                    a.pattern = overRepeats(lane, clipStep, steps, times, axis, rate);
                    for (const LanePoint& p : clip.expression)
                        a.clip.emplace_back(std::llround(frameAt((clip.startBar + p.position) * perBar)), p.value);
                    a.end = std::llround(frameAt(clipStep + times * steps));
                    expression = static_cast<int>(procedure.expressions.size());
                    procedure.expressions.push_back(std::move(a));
                }
            }
            atStrike[clipNr] = {true, loopAtStrike * faderAtStrike, pattern->pan, bus, expression, tapAtStrike};
            if (pattern->kind == PatternKind::Wave)
            {
                // Stage 15c (WV8 a): per repeat one beat at the start of the pattern — without swing, without pan; the
                // next repeat cuts off the previous one (it ends there)
                if (pattern->wave.file.isEmpty()) continue;
                const auto loudness = static_cast<float>(loopAtStrike * faderAtStrike);
                if (!loop.tempo.empty())
                {
                    // SPT-3 (SPT3-1 a): per repeat a sound of its own — placement, length and stretch at its position;
                    // one voice per sound (they end at the end of their repeat)
                    for (int round = 0; round < clip.repeats; ++round)
                    {
                        const WaveSound wave = waveSoundOf(loop, *pattern, clip.startBar, round);
                        const int sound = soundOf.value(waveSoundName(wave), -1);
                        const auto [place, fresh] = toneVoiceOf.try_emplace({pattern, sound}, procedure.voices.size());
                        if (fresh)
                        {
                            Voice voice;
                            voice.sound = sound;
                            voice.lead = std::llround(wave.leadMs * rate / 1000.0);
                            procedure.voices.push_back(std::move(voice));
                        }
                        Strike strike;
                        strike.frame = std::llround(frameAt(static_cast<double>(clip.startBar + round * pattern->bars) * perBar));
                        strike.left = loudness;
                        strike.right = loudness;
                        strike.bus = bus;
                        strike.expression = expression;
                        strike.tap = tapAtStrike;
                        procedure.voices[place->second].strikes.push_back(strike);
                    }
                    continue;
                }
                const WaveSound wave = waveSoundOf(loop, *pattern);
                const int sound = soundOf.value(waveSoundName(wave), -1);
                const auto [place, fresh] = voiceOf.try_emplace({pattern, kWaveVoice}, procedure.voices.size());
                if (fresh)
                {
                    Voice voice;
                    voice.sound = sound;
                    voice.lead = std::llround(wave.leadMs * rate / 1000.0);
                    procedure.voices.push_back(std::move(voice));
                }
                for (int round = 0; round < clip.repeats; ++round)
                {
                    Strike strike;
                    strike.frame = std::llround(frameAt(static_cast<double>(clip.startBar + round * pattern->bars) * perBar));
                    strike.left = loudness;
                    strike.right = loudness;
                    strike.bus = bus;
                    strike.expression = expression;
                    strike.tap = tapAtStrike;
                    procedure.voices[place->second].strikes.push_back(strike);
                }
                continue;
            }
            if (pattern->kind == PatternKind::Instrument)
            {
                if (pattern->muted) continue;
                const double patternVolume = pattern->loudness * loopAtStrike * faderAtStrike;
                // Stage 31b (HK2 a): on a hammer string the tone carries the step, the rest is level
                // GS-5-1: the whole info — step and the switches of the core belong to the name of the tone
                const InstrumentInfo info = strings ? strings(pattern->instrument) : InstrumentInfo{};
                const bool hammer = info.velocityLevelInName;
                // S259: the ends of *Let ring* on the harp once per clip (otherwise quadratic in the notes)
                const std::vector<double> harpEnds = harpEndsInClip(loop, *pattern, clip.repeats, info);
                const std::uint32_t reason = seedBaseOf(channel, clip);  // 34m-10d-1 (SA1 a)
                const std::vector<int> lungs = lungsInClip(loop, *pattern, clip, info);  // 34m-10f-3 (LV1 a)
                const std::vector<int> slurs = slursInPattern(loop, *pattern, info);  // 34m-10h-3
                const BowedClip bowed = bowedClip(loop, *pattern, clip.repeats, clip.startBar, info, &clip);  // 36-8e
                for (int round = 0; round < clip.repeats; ++round)
                {
                    const std::int64_t stepBefore =
                        static_cast<std::int64_t>(clip.startBar + round * pattern->bars) * perBar;
                    const Pattern& played = bowed.at(*pattern, round);
                    for (std::size_t noteNr = 0; noteNr < pattern->notes.size(); ++noteNr)
                    {
                        const Note& note = played.notes[noteNr];
                        const PlannedTone* planned =
                            tonesOfClip.empty() ? nullptr : &tonesOfClip[static_cast<std::size_t>(round)][noteNr];
                        const bool shifted = (note.step % loop.stepsPerBeat) % 2 == 1;
                        // Strum (stage 24b): a string of the chord is struck this much later
                        const double strumFrames = planned == nullptr ? 0.0 : planned->offsetMs * rate / 1000.0;
                        // 31d-9 (N1 a): the offset of the start in fractions of a step; without it + 0
                        // SPT-3: swing and offset in the length of the step at the position of the note
                        const double step = static_cast<double>(stepBefore + note.step);
                        const double position = frameAt(step) + (shifted ? swingFramesAt(*pattern, step) : 0.0) +
                                              strumFrames + note.startOffset * stepFramesAt(step);
                        const double loudness =
                            (hammer ? core_models::velocityRemainder(note.loudness, velocityLevelOfNote(note, true)) : note.loudness) * patternVolume;
                        const auto strum = [&](const QString& name) {
                            const int sound = soundOf.value(name, -1);
                            const auto [place, fresh] = toneVoiceOf.try_emplace({pattern, sound}, procedure.voices.size());
                            if (fresh)
                            {
                                Voice voice;
                                voice.sound = sound;
                                voice.lead = leadOfPattern;
                                procedure.voices.push_back(std::move(voice));
                            }
                            Strike strike;
                            strike.frame = std::llround(position);
                            strike.left = static_cast<float>(loudness * std::min(1.0, 1.0 - pattern->pan));
                            strike.right = static_cast<float>(loudness * std::min(1.0, 1.0 + pattern->pan));
                            strike.bus = bus;
                            strike.expression = expression;
                            strike.tap = tapAtStrike;
                            procedure.voices[place->second].strikes.push_back(strike);
                        };
                        // without strings: as long as the pedals hold (stage 28b), with pitch and vibrato (28c-1b) —
                        // without lanes the same name as up to stage 27
                        if (planned == nullptr)
                        {
                            // 34m-10f-3: none without air supply; 34m-10h-3: slurred blown notes sound in the tone of
                            // their head
                            for (const ToneSpec& tone : tonesInClip(loop, played, clip.repeats, round, noteNr, info, harpEnds,
                                                                    clip.startBar, reason, lungs, slurs, &clip, bowed.planned()))
                                strum(toneSound(tone));
                        }
                        else
                            strum(toneSound(*planned));
                        // Stage 25c (S-L12 a): at the head of a chain the string over the whole chain
                        if (planned != nullptr)
                            for (const ToneSpec& extra : planned->extra) strum(toneSound(extra));
                    }
                }
                continue;
            }
            const int steps = pattern->bars * perBar;
            const std::size_t rows = std::min(pattern->rows.size(), pattern->lanes.size());
            for (int round = 0; round < clip.repeats; ++round)
            {
                const std::int64_t stepBefore =
                    static_cast<std::int64_t>(clip.startBar + round * pattern->bars) * perBar;
                for (std::size_t s = 0; s < rows; ++s)
                {
                    const Track& lane = pattern->lanes[s];
                    if (lane.muted) continue;
                    const std::vector<double>& row = pattern->rows[s];
                    const int count = std::min(steps, static_cast<int>(row.size()));
                    for (int i = 0; i < count; ++i)
                    {
                        const double value = row[static_cast<std::size_t>(i)];
                        if (value <= 0.0) continue;
                        const auto [place, fresh] = voiceOf.try_emplace({pattern, s}, procedure.voices.size());
                        if (fresh)
                        {
                            Voice voice;
                            voice.sound = static_cast<int>(procedure.soundNames.indexOf(lane.isPlaying()));
                            procedure.voices.push_back(std::move(voice));
                        }
                        const bool shifted = (i % loop.stepsPerBeat) % 2 == 1;
                        const double step = static_cast<double>(stepBefore + i);
                        const double position = frameAt(step) + (shifted ? swingFramesAt(*pattern, step) : 0.0);
                        const double loudness = value * lane.loudness * loopAtStrike * faderAtStrike;
                        Strike strike;
                        strike.frame = std::llround(position);
                        strike.left = static_cast<float>(loudness * std::min(1.0, 1.0 - lane.pan));
                        strike.right = static_cast<float>(loudness * std::min(1.0, 1.0 + lane.pan));
                        strike.bus = bus;
                        strike.expression = expression;
                        strike.tap = tapAtStrike;
                        procedure.voices[place->second].strikes.push_back(strike);
                    }
                }
            }
        }
        // S303 (GR2 a): the noises of the mechanics — one voice per sound that does not cut itself. What lies exactly
        // at the end of the pass (the last key, the pedal at the end of the clip) starts in its last frame and sounds
        // across the seam
        std::map<QString, std::size_t> noiseVoice;
        const std::int64_t last = std::llround(frameAt(static_cast<double>(loop.passSteps()))) - 1;
        for (const PlannedNoise& g : noisesInChannel(loop, channelIndex, strings, frozen))
        {
            const AtStrike& c = atStrike[g.clip];
            if (!c.isSet) continue;
            const auto [place, fresh] = noiseVoice.try_emplace(g.name, procedure.voices.size());
            if (fresh)
            {
                Voice voice;
                voice.sound = soundOf.value(g.name, -1);
                voice.cuts = false;
                procedure.voices.push_back(std::move(voice));
            }
            Strike strike;
            strike.frame = std::clamp<std::int64_t>(std::llround(frameAt(g.step)), 0, std::max<std::int64_t>(0, last));
            strike.left = static_cast<float>(g.factor * c.loudness * std::min(1.0, 1.0 - c.pan));
            strike.right = static_cast<float>(g.factor * c.loudness * std::min(1.0, 1.0 + c.pan));
            strike.bus = c.bus;
            strike.expression = c.expression;
            strike.tap = c.tap;
            procedure.voices[place->second].strikes.push_back(strike);
        }
        // 31e-2 (MS1 a): the windows of the sympathetic resonance — each a voice with one beat at its start that does
        // not cut itself (its tail extends into the next window and across the seam), with the clip of its first tone
        for (const PlannedSympatheticResonance& window : sympatheticResonanceInChannel(loop, channelIndex, strings, frozen))
        {
            const AtStrike& c = atStrike[window.clip];
            if (!c.isSet) continue;
            Voice voice;
            voice.sound = soundOf.value(window.name, -1);
            voice.cuts = false;
            Strike strike;
            strike.frame = std::llround(static_cast<double>(window.bar) * rate / core_models::hammer::kSympatheticRate);
            strike.left = static_cast<float>(c.loudness * std::min(1.0, 1.0 - c.pan));
            strike.right = static_cast<float>(c.loudness * std::min(1.0, 1.0 + c.pan));
            strike.bus = c.bus;
            strike.expression = c.expression;
            strike.tap = c.tap;
            voice.strikes.push_back(strike);
            procedure.voices.push_back(std::move(voice));
        }
    }
    procedure.passFrames = std::llround(frameAt(static_cast<double>(loop.passSteps())));
    return procedure;
}

void compute(const Procedure& procedure, const Sounds& sounds, std::int64_t from, int frames, float* out,
            float* const* busOutputs, float* const* tapOutputs)
{
    if (frames <= 0) return;
    std::fill(out, out + 2 * static_cast<std::ptrdiff_t>(frames), 0.0f);
    if (busOutputs != nullptr)
        for (std::size_t b = 0; b < procedure.buses.size(); ++b)
            std::fill(busOutputs[b], busOutputs[b] + 2 * static_cast<std::ptrdiff_t>(frames), 0.0f);
    if (tapOutputs != nullptr)
        for (std::size_t a = 0; a < procedure.taps.size(); ++a)
            std::fill(tapOutputs[a], tapOutputs[a] + 2 * static_cast<std::ptrdiff_t>(frames), 0.0f);
    const std::int64_t pass = procedure.passFrames;
    const std::int64_t to = from + frames;
    if (pass <= 0 || to <= 0) return;
    const std::int64_t begin = std::max<std::int64_t>(0, from);

    for (const Voice& voice : procedure.voices)
    {
        const std::vector<Strike>& strikes = voice.strikes;
        const auto count = static_cast<std::int64_t>(strikes.size());
        if (count == 0 || voice.sound < 0 || static_cast<std::size_t>(voice.sound) >= sounds.size()) continue;
        const Sound* found = sounds[static_cast<std::size_t>(voice.sound)].get();
        if (found == nullptr) continue;
        const Sound& soundOfVoice = *found;
        const std::int64_t length = soundOfVoice.frames();
        if (length == 0) continue;
        const float* sound = soundOfVoice.data.data();

        const std::int64_t lead = soundOfVoice.lead;

        // The beats of the voice over all passes, numbered consecutively from 0.
        const auto beatOf = [&](std::int64_t g) {
            return (g / count) * pass + strikes[static_cast<std::size_t>(g % count)].frame;
        };
        // The last beat that has already started at `ab` — and the one before it: it may still sound in its cut fade.
        // If the voice does not cut itself (FV1 a), as far back as its sound reaches.
        const std::int64_t round = begin / pass;
        std::int64_t g = 0;
        if (voice.cuts)
        {
            const auto after = std::upper_bound(strikes.begin(), strikes.end(), begin - round * pass,
                                                 [](std::int64_t position, const Strike& h) { return position < h.frame; });
            g = round * count + (after - strikes.begin()) - 2;
        }
        else
            g = (round - length / pass - 1) * count;
        g = std::max<std::int64_t>(0, g);

        for (;; ++g)
        {
            const std::int64_t start = beatOf(g) - lead;
            if (start >= to) break;
            const std::int64_t next =
                voice.cuts ? beatOf(g + 1) : std::numeric_limits<std::int64_t>::max();
            const std::int64_t end =
                voice.cuts ? std::min(start + length, next + kCutFrames) : start + length;
            const Strike& strike = strikes[static_cast<std::size_t>(g % count)];
            // the lead of the very first beat lies before sample 0
            const auto entry = [&](std::int64_t f) {
                return start < 0 && f < kLeadInFrames ? static_cast<float>(f) / kLeadInFrames : 1.0f;
            };
            // the cut fade of a beat also stays in its bus (or tap, 15l)
            float* target = out;
            // without buses a beat with effects goes unprocessed to `out` — then with the fader; likewise a beat of a
            // named channel without taps
            float fader = 1.0f;
            if (strike.bus >= 0)
            {
                if (busOutputs != nullptr)
                    target = busOutputs[strike.bus];
                else
                    fader = procedure.buses[static_cast<std::size_t>(strike.bus)].factor;
            }
            else if (strike.tap >= 0)
            {
                if (tapOutputs != nullptr)
                    target = tapOutputs[strike.tap];
                else
                    fader = procedure.taps[static_cast<std::size_t>(strike.tap)].factor;
            }
            if (strike.expression < 0)
            {
                for (std::int64_t f = std::max(begin, start); f < std::min(to, end); ++f)
                {
                    const float fade =
                        f < next ? entry(f) : 1.0f - static_cast<float>(f - next) / kCutFrames;
                    const std::int64_t inSound = f - start;
                    const std::int64_t inBlock = f - from;
                    target[2 * inBlock] += sound[2 * inSound] * strike.left * fade * fader;
                    target[2 * inBlock + 1] += sound[2 * inSound + 1] * strike.right * fade * fader;
                }
                continue;
            }
            // Expression (stage 28c-1, SK9 a): the level e² at the position of the sample in the pass — beyond the end
            // of the clip the value there
            const Expression& expression = procedure.expressions[static_cast<std::size_t>(strike.expression)];
            PieceReader pattern(expression.pattern);
            PieceReader clip(expression.clip);
            for (std::int64_t f = std::max(begin, start); f < std::min(to, end); ++f)
            {
                const float fade =
                    f < next ? entry(f) : 1.0f - static_cast<float>(f - next) / kCutFrames;
                const std::int64_t inSound = f - start;
                const std::int64_t inBlock = f - from;
                const std::int64_t x = std::min(strike.frame - lead + inSound, expression.end);
                const double e = pattern.at(x) * clip.at(x);
                const auto level = static_cast<float>(e * e);
                target[2 * inBlock] += sound[2 * inSound] * strike.left * fade * fader * level;
                target[2 * inBlock + 1] += sound[2 * inSound + 1] * strike.right * fade * fader * level;
            }
        }
    }
}

}  // namespace lumi::loop
