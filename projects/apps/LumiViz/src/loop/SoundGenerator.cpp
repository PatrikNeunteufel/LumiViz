/**
 * @file SoundGenerator.cpp
 * @brief Loop: the live source in the mixer (stage 5)
 */

#include "loop/SoundGenerator.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace lumi::loop
{

namespace
{

const Sounds kNoSounds;

/// A bus into which nothing has come for this long counts as faded away.
constexpr std::int64_t kLongSilent = std::int64_t{1} << 60;

/// In the audio thread: for every clip that already existed in the old program
/// (the same channel, the same bar), the new one takes over what its effects
/// have heard. Allocates no memory.
void adoptMemory(const Program* old, const Program& fresh)
{
    if (old == nullptr || old->effects == nullptr || fresh.effects == nullptr) return;
    if (old->procedure.rate != fresh.procedure.rate) return;
    EffectState& from = *old->effects;
    EffectState& to = *fresh.effects;
    for (std::size_t n = 0; n < fresh.procedure.buses.size(); ++n)
    {
        const Bus& bus = fresh.procedure.buses[n];
        for (std::size_t a = 0; a < old->procedure.buses.size(); ++a)
        {
            const Bus& previous = old->procedure.buses[a];
            if (previous.channel != bus.channel || previous.startBar != bus.startBar) continue;
            to.chains[n].apply(from.chains[a]);
            to.silence[n] = from.silence[a];
            break;
        }
    }
}

}  // namespace

std::shared_ptr<const Program> buildProgram(const Loop& loop, int rate,
                                             std::shared_ptr<const Sounds> sounds, const InstrumentLookup& strings,
                                             const Frozen& frozen, std::int64_t readyUntil)
{
    return buildProgram(loop, plane(loop, rate, strings, frozen), std::move(sounds), readyUntil);
}

std::shared_ptr<const Program> buildProgram(const Loop& loop, Procedure procedure, std::shared_ptr<const Sounds> sounds,
                                             std::int64_t readyUntil)
{
    const int rate = procedure.rate;
    auto program = std::make_shared<Program>();
    program->procedure = std::move(procedure);
    program->sounds = std::move(sounds);
    program->readyUntil = readyUntil;
    const std::size_t buses = program->procedure.buses.size();
    const std::size_t taps = program->procedure.taps.size();
    if (buses > 0 || taps > 0)
    {
        // all the memory the effects need is created here — not
        // in the audio thread
        const auto block = 2 * static_cast<std::size_t>(kEffectFrames);
        auto state = std::make_shared<EffectState>();
        state->chains.resize(buses);
        state->tail.resize(buses);
        state->silence.assign(buses, kLongSilent);
        state->buffer.assign(buses * block, 0.0f);
        state->pointer.resize(buses);
        // Stage 15l: the blocks of the taps and per effect block its control signal
        state->tapBuffer.assign(taps * block, 0.0f);
        state->tapPointers.resize(taps);
        for (std::size_t a = 0; a < taps; ++a) state->tapPointers[a] = state->tapBuffer.data() + a * block;
        state->controller.resize(buses);
        // SPT-3 (TP1 a): with a tempo lane an echo glides with the tempo; memory and tail for the slowest one
        double slowest = 0.0;
        if (!loop.tempo.empty() && loop.bpm > 0.0 && loop.stepsPerBeat > 0)
        {
            slowest = loop.bpm;
            for (const TempoPoint& p : loop.tempo) slowest = std::min(slowest, p.bpm);
            state->tempoMap.emplace(loop.timeline());
        }
        for (std::size_t b = 0; b < buses; ++b)
        {
            const Bus& bus = program->procedure.buses[b];
            state->chains[b].setUp(bus.effects, rate, loop.bpm, slowest);
            state->tail[b] =
                std::llround(tailSeconds(bus.effects, slowest > 0.0 ? slowest : loop.bpm) * rate);
            state->pointer[b] = state->buffer.data() + b * block;
            for (const int a : bus.controller)
                state->controller[b].push_back(a >= 0 ? state->tapPointers[static_cast<std::size_t>(a)] : nullptr);
        }
        program->effects = std::move(state);
    }
    return program;
}

void SoundGenerator::setProgram(std::shared_ptr<const Program> program)
{
    // what the audio thread has handed over is freed here — not there
    if (m_handedOverFull.load(std::memory_order_acquire))
    {
        m_handedOver.reset();
        m_handedOverFull.store(false, std::memory_order_release);
    }
    const std::shared_ptr<const Program> old = m_program.load();
    if (old != nullptr && program != nullptr && old->procedure.stepFrames > 0.0 && program->procedure.stepFrames > 0.0)
    {
        // the same position in steps, in the new step length. If the audio
        // thread is computing a block right now, it does not count on afterwards
        // (`render` takes its position only if it still applies).
        const Procedure& a = old->procedure;
        const Procedure& n = program->procedure;
        if (a.tempo.empty() && n.tempo.empty())
        {
            if (a.stepFrames != n.stepFrames)
            {
                const double steps = static_cast<double>(m_position.load()) / a.stepFrames;
                m_position.store(std::llround(steps * n.stepFrames));
            }
        }
        // SPT-3: with a tempo lane via the timelines — the position in the pass in steps
        else if (a.tempo != n.tempo || a.stepFrames != n.stepFrames || a.rate != n.rate)
        {
            const std::int64_t position = std::max<std::int64_t>(0, m_position.load());
            const std::int64_t pass = std::max<std::int64_t>(1, a.passFrames);
            const std::int64_t rounds = position / pass;
            const std::int64_t inPass = position % pass;
            const double steps = a.timeline().stepAtMs(static_cast<double>(inPass) * 1000.0 / a.rate);
            m_position.store(rounds * n.passFrames + std::llround(n.timeline().frameAt(steps, n.rate)));
        }
    }
    m_program.store(std::move(program));
    m_before = old;
}

std::int64_t SoundGenerator::positionInPass() const
{
    const std::shared_ptr<const Program> p = m_program.load();
    if (p == nullptr || p->procedure.passFrames <= 0) return 0;
    return m_position.load() % p->procedure.passFrames;
}

void SoundGenerator::render(float* out, int frames)
{
    if (frames <= 0) return;
    const std::shared_ptr<const Program> p = m_program.load();
    if (p != m_inAudioThread)
    {
        // a new program: the memory of the effects goes along, the old
        // program goes back to the one that may free it
        std::shared_ptr<const Program> old = std::move(m_inAudioThread);
        m_inAudioThread = p;
        if (p != nullptr) adoptMemory(old.get(), *p);
        if (old != nullptr && !m_handedOverFull.load(std::memory_order_acquire))
        {
            m_handedOver = std::move(old);
            m_handedOverFull.store(true, std::memory_order_release);
        }
    }
    if (p == nullptr)
    {
        std::fill(out, out + 2 * static_cast<std::ptrdiff_t>(frames), 0.0f);
        return;
    }
    std::int64_t from = m_position.load();
    // LS2 a (S253): only up to the limit up to which the sounds are there; behind it silent, and the position stops there
    if (const std::int64_t to = p->readyUntil; to - from < frames)
    {
        const int now = static_cast<int>(std::clamp<std::int64_t>(to - from, 0, frames));
        std::fill(out + 2 * static_cast<std::ptrdiff_t>(now), out + 2 * static_cast<std::ptrdiff_t>(frames), 0.0f);
        if (now == 0) return;
        frames = now;
    }
    const Sounds& sounds = p->sounds != nullptr ? *p->sounds : kNoSounds;
    EffectState* const effects = p->effects.get();
    if (effects == nullptr)
        compute(p->procedure, sounds, from, frames, out);
    else
    {
        // a wide jump: echo and reverb forget what they have heard (G1 b)
        const std::int64_t jump = static_cast<std::int64_t>(p->procedure.rate) * kJumpMs / 1000;
        if (m_expected >= 0 && std::abs(from - m_expected) > jump)
        {
            for (ClipEffectChain& chain : effects->chains) chain.clear();
            std::fill(effects->silence.begin(), effects->silence.end(), kLongSilent);
        }
        const std::size_t buses = effects->chains.size();
        for (int begin = 0; begin < frames; begin += kEffectFrames)
        {
            const int n = std::min(kEffectFrames, frames - begin);
            const auto values = 2 * static_cast<std::ptrdiff_t>(n);
            float* const target = out + 2 * static_cast<std::ptrdiff_t>(begin);
            compute(p->procedure, sounds, from + begin, n, target, effects->pointer.data(), effects->tapPointers.data());
            // SPT-3: the tempo at the start and end of the block to the gliding echoes (the position in the pass)
            if (effects->tempoMap && p->procedure.passFrames > 0 && p->procedure.rate > 0)
            {
                const auto bpmAt = [&](std::int64_t frame) {
                    const std::int64_t inPass = std::max<std::int64_t>(0, frame) % p->procedure.passFrames;
                    const TempoMap& tempoMap = *effects->tempoMap;
                    return tempoMap.bpmAt(tempoMap.stepAtMs(static_cast<double>(inPass) * 1000.0 / p->procedure.rate));
                };
                const double start = bpmAt(from + begin);
                const double end = bpmAt(from + begin + n);
                for (ClipEffectChain& chain : effects->chains) chain.setTempo(start, end);
            }
            // the effects of a bus; nullptr = faded away, nothing to mix in
            const auto computeBus = [&](std::size_t b) -> const float* {
                float* const block = effects->pointer[b];
                const std::vector<const float*>& controller = effects->controller[b];
                const bool tone =
                    std::any_of(block, block + values, [](float value) { return value != 0.0f; });
                if (tone)
                    effects->silence[b] = 0;
                // with a control signal never faded away: its envelope keeps following the signal (15l)
                else if (effects->silence[b] > effects->tail[b] && controller.empty())
                    return nullptr;
                else
                    effects->silence[b] += n;
                effects->chains[b].compute(block, n, controller.empty() ? nullptr : controller.data());
                return block;
            };
            // Stage 15l (WV5 a): first the named channels, in their sequence — their buses into the
            // tap, the tap times fader and loop into the sum
            for (std::size_t a = 0; a < p->procedure.taps.size(); ++a)
            {
                const Tap& tap = p->procedure.taps[a];
                float* const sum = effects->tapPointers[a];
                for (const int b : tap.buses)
                    if (const float* block = computeBus(static_cast<std::size_t>(b)))
                        for (std::ptrdiff_t i = 0; i < values; ++i) sum[i] += block[i];
                if (tap.factor != 0.0f)
                    for (std::ptrdiff_t i = 0; i < values; ++i) target[i] += sum[i] * tap.factor;
            }
            for (std::size_t b = 0; b < buses; ++b)
            {
                if (p->procedure.buses[b].tap >= 0) continue;  // already in the tap
                const float* block = computeBus(b);
                if (block == nullptr) continue;
                // the channel's fader after the effects (stage 27e-1); at 0 dB exactly 1
                const float fader = p->procedure.buses[b].factor;
                for (std::ptrdiff_t i = 0; i < values; ++i) target[i] += block[i] * fader;
            }
        }
    }
    m_expected = from + frames;
    // the peak of the block for the display in the editor (L6 a)
    float peak = 0.0f;
    for (std::ptrdiff_t i = 0; i < 2 * static_cast<std::ptrdiff_t>(frames); ++i)
        peak = std::max(peak, std::abs(out[i]));
    float soFar = m_peak.load();
    while (peak > soFar && !m_peak.compare_exchange_weak(soFar, peak)) {}
    // count on — unless somebody has set the position in the meantime
    m_position.compare_exchange_strong(from, from + frames);
}

}  // namespace lumi::loop
