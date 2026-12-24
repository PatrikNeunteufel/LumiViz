/**
 * @file Klangerzeuger.cpp
 * @brief Loop: die lebende Quelle im Mixer (Stufe 5)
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

/// Ein Bus, in den so lange nichts kam, gilt als verklungen.
constexpr std::int64_t kLongSilent = std::int64_t{1} << 60;

/// Im Ton-Thread: das neue Programm uebernimmt je Clip, den es im alten
/// schon gab (derselbe Kanal, derselbe Takt), was dessen Effekte gehoert
/// haben. Holt keinen Speicher.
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
    auto program = std::make_shared<Program>();
    program->procedure = plane(loop, rate, strings, frozen);
    program->sounds = std::move(sounds);
    program->readyUntil = readyUntil;
    const std::size_t buses = program->procedure.buses.size();
    const std::size_t taps = program->procedure.taps.size();
    if (buses > 0 || taps > 0)
    {
        // alles, was die Effekte an Speicher brauchen, entsteht hier — nicht
        // im Ton-Thread
        const auto block = 2 * static_cast<std::size_t>(kEffectFrames);
        auto state = std::make_shared<EffectState>();
        state->chains.resize(buses);
        state->tail.resize(buses);
        state->silence.assign(buses, kLongSilent);
        state->buffer.assign(buses * block, 0.0f);
        state->pointer.resize(buses);
        // Stufe 15l: die Bloecke der Abgriffe und je Baustein sein Steuersignal
        state->tapBuffer.assign(taps * block, 0.0f);
        state->tapPointers.resize(taps);
        for (std::size_t a = 0; a < taps; ++a) state->tapPointers[a] = state->tapBuffer.data() + a * block;
        state->controller.resize(buses);
        // SPT-3 (TP1 a): mit Tempo-Spur gleitet ein Echo mit dem Tempo; Speicher und Nachklang fuer das langsamste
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
    // was der Ton-Thread abgegeben hat, wird hier frei — nicht bei ihm
    if (m_handedOverFull.load(std::memory_order_acquire))
    {
        m_handedOver.reset();
        m_handedOverFull.store(false, std::memory_order_release);
    }
    const std::shared_ptr<const Program> old = m_program.load();
    if (old != nullptr && program != nullptr && old->procedure.stepFrames > 0.0 && program->procedure.stepFrames > 0.0)
    {
        // dieselbe Stelle in Schritten, in der neuen Schrittlaenge. Rechnet
        // der Ton-Thread gerade einen Block, zaehlt er danach nicht weiter
        // (`render` nimmt seine Stelle nur, wenn sie noch gilt).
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
        // SPT-3: mit einer Tempo-Spur ueber die Zeitachsen — die Stelle im Durchlauf in Schritten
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
        // ein neues Programm: das Gedaechtnis der Effekte geht mit, das alte
        // Programm geht zurueck an den, der es freigeben darf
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
    // LS2 a (S253): nur bis zur Grenze, bis zu der die Klaenge da sind; dahinter still, und die Stelle steht dort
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
        // ein weiter Sprung: Echo und Hall vergessen, was sie gehoert haben (G1 b)
        const std::int64_t jump = static_cast<std::int64_t>(p->procedure.rate) * kJumpMs / 1000;
        if (m_expected >= 0 && std::abs(from - m_expected) > jump)
        {
            for (ClipEffectChain& chain : effects->chains) chain.clear();
            std::fill(effects->silence.begin(), effects->silence.end(), kLongSilent);
        }
        const std::size_t buses = effects->chains.size();
        for (int ab = 0; ab < frames; ab += kEffectFrames)
        {
            const int n = std::min(kEffectFrames, frames - ab);
            const auto values = 2 * static_cast<std::ptrdiff_t>(n);
            float* const target = out + 2 * static_cast<std::ptrdiff_t>(ab);
            compute(p->procedure, sounds, from + ab, n, target, effects->pointer.data(), effects->tapPointers.data());
            // SPT-3: das Tempo am Anfang und Ende des Blocks an die gleitenden Echos (die Stelle im Durchlauf)
            if (effects->tempoMap && p->procedure.passFrames > 0 && p->procedure.rate > 0)
            {
                const auto bpmAt = [&](std::int64_t frame) {
                    const std::int64_t inPass = std::max<std::int64_t>(0, frame) % p->procedure.passFrames;
                    const TempoMap& tempoMap = *effects->tempoMap;
                    return tempoMap.bpmAt(tempoMap.stepAtMs(static_cast<double>(inPass) * 1000.0 / p->procedure.rate));
                };
                const double start = bpmAt(from + ab);
                const double end = bpmAt(from + ab + n);
                for (ClipEffectChain& chain : effects->chains) chain.setTempo(start, end);
            }
            // die Effekte eines Busses; nullptr = verklungen, nichts dazuzumischen
            const auto computeBus = [&](std::size_t b) -> const float* {
                float* const block = effects->pointer[b];
                const std::vector<const float*>& controller = effects->controller[b];
                const bool tone =
                    std::any_of(block, block + values, [](float value) { return value != 0.0f; });
                if (tone)
                    effects->silence[b] = 0;
                // mit Steuersignal nie verklungen: seine Huelle folgt dem Signal weiter (15l)
                else if (effects->silence[b] > effects->tail[b] && controller.empty())
                    return nullptr;
                else
                    effects->silence[b] += n;
                effects->chains[b].compute(block, n, controller.empty() ? nullptr : controller.data());
                return block;
            };
            // Stufe 15l (WV5 a): zuerst die genannten Kanaele, in ihrer Folge — ihre Busse in den
            // Abgriff, der Abgriff mal Fader und Loop in die Summe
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
                if (p->procedure.buses[b].tap >= 0) continue;  // schon im Abgriff
                const float* block = computeBus(b);
                if (block == nullptr) continue;
                // der Fader des Kanals nach den Effekten (Stufe 27e-1); bei 0 dB genau 1
                const float fader = p->procedure.buses[b].factor;
                for (std::ptrdiff_t i = 0; i < values; ++i) target[i] += block[i] * fader;
            }
        }
    }
    m_expected = from + frames;
    // die Spitze des Blocks fuer die Anzeige im Editor (L6 a)
    float peak = 0.0f;
    for (std::ptrdiff_t i = 0; i < 2 * static_cast<std::ptrdiff_t>(frames); ++i)
        peak = std::max(peak, std::abs(out[i]));
    float soFar = m_peak.load();
    while (peak > soFar && !m_peak.compare_exchange_weak(soFar, peak)) {}
    // weiterzaehlen — ausser jemand hat die Stelle inzwischen gesetzt
    m_position.compare_exchange_strong(from, from + frames);
}

}  // namespace lumi::loop
