/**
 * @file Effekte.cpp
 * @brief Loop: die Effekte am Clip als Rechenbausteine
 */

#include "loop/Effects.hpp"

#include <algorithm>
#include <cmath>
#include <type_traits>

namespace lumi::loop
{

namespace
{

constexpr double kPi = 3.14159265358979323846;
/// Unter diesem Betrag gilt ein Nachklang als verklungen (60 dB).
constexpr double kDecayed = 0.001;

/// Sehr kleine Werte in den Rueckfuehrungen bremsen den Prozessor aus
/// (Denormale); ein Wert weit unter der Hoerschwelle haelt sie fern.
constexpr float kTiny = 1.0e-18f;

/// Der Beiwert eines Tiefpasses erster Ordnung fuer eine Grenzfrequenz:
/// `y += beiwert * (x - y)`.
float lowPassCoefficient(double hertz, int rate)
{
    if (rate <= 0) return 1.0f;
    const double coefficient = 1.0 - std::exp(-2.0 * kPi * hertz / rate);
    return static_cast<float>(std::clamp(coefficient, 0.0, 1.0));
}

// Die Laengen von Freeverb, fuer 44100 Hz; rechts um `kSpreizung` laenger.
constexpr int kCombLengths[] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
constexpr int kAllpassLengths[] = {556, 441, 341, 225};
constexpr int kSpread = 23;
constexpr float kAllpassFeedback = 0.5f;
/// Acht Kaemme addieren sich: die Eingabe kommt so leise hinein, dass der
/// Hall bei vollem Mix in der Groessenordnung der Eingabe bleibt.
constexpr float kReverbInput = 0.015f;
constexpr float kReverbOutput = 3.0f;

}  // namespace

double tailSeconds(const ClipEffects& effects, double bpm)
{
    // jeder Baustein, der nachklingt, haengt seinen Nachklang an den davor
    double seconds = 0.0;
    for (const ClipEffectBlock& effectBlock : effects.series)
    {
        if (const auto* echo = std::get_if<ClipEcho>(&effectBlock); echo != nullptr && echo->an && bpm > 0.0)
        {
            const double time = echoBeats(echo->time) * 60.0 / bpm;
            // so viele Wiederholungen, bis feedback^n unter 60 dB liegt
            const double feedback = std::clamp(echo->feedback, 0.0, kEchoFeedbackMax);
            const double repeats =
                feedback > 0.0 ? std::ceil(std::log(kDecayed) / std::log(feedback)) : 0.0;
            seconds += time * (1.0 + repeats);
        }
        else if (const auto* hall = std::get_if<ClipHall>(&effectBlock); hall != nullptr && hall->an)
            seconds += hall->seconds;
        else if (const auto* filter = std::get_if<ClipFilter>(&effectBlock); filter != nullptr && filter->an)
        {
            // ein Filter mit Resonanz schwingt nach: um 60 dB gefallen nach ln(1000) * Guete / (pi * Grenze)
            const double qFactor = 0.70710678118654752 * std::exp2(4.0 * std::clamp(filter->resonance, 0.0, 1.0));
            seconds += std::log(1.0 / kDecayed) * qFactor / (kPi * std::clamp(filter->hz, kClipFilterHzMin, kClipFilterHzMax));
        }
    }
    return seconds;
}

// --- Filter ---

void FilterEffect::setUp(const ClipFilter& values, int rate)
{
    m_an = values.an && rate > 0;
    clear();
    if (!m_an) return;
    // die Formeln des Filters einer Schicht (Instrument.cpp), mit fester Grenze
    constexpr double kNeutralQFactor = 0.70710678118654752;
    const double resonance = std::isfinite(values.resonance) ? std::clamp(values.resonance, 0.0, 1.0) : 0.0;
    const double qFactor = kNeutralQFactor * std::exp2(4.0 * resonance);
    const double hz = std::clamp(std::isfinite(values.hz) ? values.hz : kClipFilterHzMax, kClipFilterHzMin,
                                 std::min(kClipFilterHzMax, rate * 0.45));
    const double w = 2.0 * kPi * hz / rate;
    const double alpha = std::sin(w) / (2.0 * qFactor);
    const double c = std::cos(w);
    const double a0 = 1.0 + alpha;
    m_loudness = 1.0;
    switch (values.art)
    {
    case FilterArt::HighPass:
        m_b0 = (1.0 + c) / 2.0 / a0;
        m_b1 = -(1.0 + c) / a0;
        m_b2 = m_b0;
        m_loudness = 1.0 / std::sqrt(qFactor / kNeutralQFactor);
        break;
    case FilterArt::Bandpass:
        m_b0 = alpha / a0;
        m_b1 = 0.0;
        m_b2 = -alpha / a0;
        break;
    case FilterArt::LowPass:
    default:
        m_b0 = (1.0 - c) / 2.0 / a0;
        m_b1 = (1.0 - c) / a0;
        m_b2 = m_b0;
        m_loudness = 1.0 / std::sqrt(qFactor / kNeutralQFactor);
        break;
    }
    m_a1 = -2.0 * c / a0;
    m_a2 = (1.0 - alpha) / a0;
}

void FilterEffect::clear()
{
    m_state = {};
}

void FilterEffect::compute(float* stereo, int frames)
{
    if (!m_an) return;
    for (int f = 0; f < frames; ++f)
    {
        for (int side = 0; side < 2; ++side)
        {
            State& z = m_state[static_cast<std::size_t>(side)];
            float& value = stereo[2 * f + side];
            const double in = value;
            const double out = m_b0 * in + m_b1 * z.x1 + m_b2 * z.x2 - m_a1 * z.y1 - m_a2 * z.y2 + kTiny;
            z.x2 = z.x1;
            z.x1 = in;
            z.y2 = z.y1;
            z.y1 = out;
            value = static_cast<float>(out * m_loudness);
        }
    }
}

// --- Verzerrer ---

void Distortion::setUp(const ClipDistortion& values, int rate)
{
    m_an = values.an && values.mix > 0.0 && values.drive > 0.0;
    // dieselbe Kennlinie wie Drive je Schicht im Instrument (§4f)
    m_strength = static_cast<float>(8.0 * values.drive);
    m_norm = m_strength > 0.0f ? 1.0f / std::tanh(m_strength) : 1.0f;
    // Tone 0 = 800 Hz, 1 = 18 kHz, dazwischen gleichmaessig in Oktaven
    m_low = lowPassCoefficient(800.0 * std::pow(18000.0 / 800.0, values.tone), rate);
    m_mix = static_cast<float>(values.mix);
    clear();
}

void Distortion::clear()
{
    m_state = {};
}

void Distortion::compute(float* stereo, int frames)
{
    if (!m_an) return;
    for (int f = 0; f < frames; ++f)
    {
        for (int side = 0; side < 2; ++side)
        {
            float& value = stereo[2 * f + side];
            const float distorted = std::tanh(m_strength * value) * m_norm;
            float& state = m_state[static_cast<std::size_t>(side)];
            state += m_low * (distorted - state) + kTiny;
            value += m_mix * (state - value);
        }
    }
}

// --- Echo ---

void EchoEffect::setUp(const ClipEcho& values, int rate, double bpm, double slowestBpm)
{
    m_length = 0;
    m_sliding = false;
    if (rate > 0 && bpm > 0.0 && slowestBpm > 0.0)
    {
        // SPT-3 (TP1 a): gleitend — der Speicher fuer das langsamste Tempo, zwei Abtastwerte Rand fuer das Lesen
        m_sliding = true;
        m_beatsTimesRate = echoBeats(values.time) * 60.0 * rate;
        m_length = static_cast<int>(std::ceil(m_beatsTimesRate / std::min(bpm, slowestBpm))) + 2;
        m_delayFrom = m_beatsTimesRate / bpm;
        m_delayTo = m_delayFrom;
    }
    else if (rate > 0 && bpm > 0.0)
        m_length = std::max(1, static_cast<int>(std::lround(echoBeats(values.time) * 60.0 / bpm * rate)));
    m_an = values.an && values.mix > 0.0 && m_length > 0;
    m_feedback = static_cast<float>(std::clamp(values.feedback, 0.0, kEchoFeedbackMax));
    // Damping 0 = offen (jede Wiederholung klingt wie die davor), 1 = 1 kHz
    m_damping = values.damping <= 0.0
                      ? 1.0f
                      : lowPassCoefficient(18000.0 * std::pow(1000.0 / 18000.0, values.damping), rate);
    m_mix = static_cast<float>(values.mix);
    m_memory.assign(m_an ? 2 * static_cast<std::size_t>(m_length) : 0, 0.0f);
    clear();
}

void EchoEffect::clear()
{
    std::fill(m_memory.begin(), m_memory.end(), 0.0f);
    m_position = 0;
    m_state = {};
}

void EchoEffect::setTempo(double bpmStart, double bpmEnd)
{
    if (!m_sliding || bpmStart <= 0.0 || bpmEnd <= 0.0) return;
    const double maximum = static_cast<double>(m_length) - 2.0;
    m_delayFrom = std::clamp(m_beatsTimesRate / bpmStart, 1.0, maximum);
    m_delayTo = std::clamp(m_beatsTimesRate / bpmEnd, 1.0, maximum);
}

int EchoEffect::delay() const
{
    if (!m_an) return 0;
    return m_sliding ? static_cast<int>(std::lround(m_delayFrom)) : m_length;
}

void EchoEffect::computeSliding(float* stereo, int frames)
{
    float* memory = m_memory.data();
    const double step = frames > 0 ? (m_delayTo - m_delayFrom) / frames : 0.0;
    for (int f = 0; f < frames; ++f)
    {
        // gelesen vor der Verzoegerung an diesem Abtastwert, linear zwischen den Nachbarn
        const double d = m_delayFrom + step * f;
        double readPosition = static_cast<double>(m_position) - d;
        if (readPosition < 0.0) readPosition += m_length;
        const int a = static_cast<int>(readPosition);
        const int b = a + 1 < m_length ? a + 1 : 0;
        const auto share = static_cast<float>(readPosition - a);
        for (int side = 0; side < 2; ++side)
        {
            float& value = stereo[2 * f + side];
            const float echo = memory[2 * a + side] + share * (memory[2 * b + side] - memory[2 * a + side]);
            float& state = m_state[static_cast<std::size_t>(side)];
            state += m_damping * (echo - state) + kTiny;
            memory[2 * m_position + side] = value + state * m_feedback;
            value += m_mix * (echo - value);
        }
        if (++m_position >= m_length) m_position = 0;
    }
    m_delayFrom = m_delayTo;
}

void EchoEffect::compute(float* stereo, int frames)
{
    if (!m_an) return;
    if (m_sliding)
    {
        computeSliding(stereo, frames);
        return;
    }
    float* memory = m_memory.data();
    for (int f = 0; f < frames; ++f)
    {
        for (int side = 0; side < 2; ++side)
        {
            float& value = stereo[2 * f + side];
            float& slot = memory[2 * m_position + side];
            const float echo = slot;  // was vor einer Echo-Zeit hineinging
            float& state = m_state[static_cast<std::size_t>(side)];
            state += m_damping * (echo - state) + kTiny;
            slot = value + state * m_feedback;
            value += m_mix * (echo - value);
        }
        if (++m_position >= m_length) m_position = 0;
    }
}

// --- Hall ---

void ReverbEffect::setUp(const ClipHall& values, int rate)
{
    m_an = values.an && values.mix > 0.0 && rate > 0;
    m_mix = static_cast<float>(values.mix);
    // Damping: der Anteil, den der Tiefpass im Kamm vom alten Wert behaelt
    m_damping = static_cast<float>(std::clamp(values.damping, 0.0, 1.0) * 0.8);
    // Size streckt die Laengen: 0 = 0,6-fach, 1 = 1,4-fach
    const double stretch = (0.6 + 0.8 * std::clamp(values.size, 0.0, 1.0)) * (rate > 0 ? rate / 44100.0 : 1.0);
    const double seconds = std::clamp(values.seconds, kReverbSecMin, kReverbSecMax);
    for (int side = 0; side < 2; ++side)
    {
        for (int i = 0; i < kCombs; ++i)
        {
            Comb& comb = m_combs[static_cast<std::size_t>(side)][static_cast<std::size_t>(i)];
            const int length =
                std::max(1, static_cast<int>(std::lround((kCombLengths[i] + side * kSpread) * stretch)));
            comb.memory.assign(m_an ? static_cast<std::size_t>(length) : 0, 0.0f);
            // nach `sekunden` um 60 dB gefallen: je Umlauf 10^(-3 * Laenge / (Sekunden * Rate))
            comb.feedback = m_an ? static_cast<float>(std::pow(10.0, -3.0 * length / (seconds * rate))) : 0.0f;
        }
        for (int i = 0; i < kAllPasses; ++i)
        {
            Allpass& allpass = m_allPasses[static_cast<std::size_t>(side)][static_cast<std::size_t>(i)];
            const int length =
                std::max(1, static_cast<int>(std::lround((kAllpassLengths[i] + side * kSpread) * stretch)));
            allpass.memory.assign(m_an ? static_cast<std::size_t>(length) : 0, 0.0f);
        }
    }
    clear();
}

void ReverbEffect::clear()
{
    for (auto& side : m_combs)
        for (Comb& comb : side)
        {
            std::fill(comb.memory.begin(), comb.memory.end(), 0.0f);
            comb.position = 0;
            comb.state = 0.0f;
        }
    for (auto& side : m_allPasses)
        for (Allpass& allpass : side)
        {
            std::fill(allpass.memory.begin(), allpass.memory.end(), 0.0f);
            allpass.position = 0;
        }
}

void ReverbEffect::compute(float* stereo, int frames)
{
    if (!m_an) return;
    for (int f = 0; f < frames; ++f)
    {
        // der Raum hoert beide Seiten zusammen
        const float input = (stereo[2 * f] + stereo[2 * f + 1]) * kReverbInput + kTiny;
        for (int side = 0; side < 2; ++side)
        {
            float sum = 0.0f;
            for (Comb& comb : m_combs[static_cast<std::size_t>(side)])
            {
                float& slot = comb.memory[static_cast<std::size_t>(comb.position)];
                const float out = slot;
                comb.state = out * (1.0f - m_damping) + comb.state * m_damping;
                slot = input + comb.state * comb.feedback;
                if (++comb.position >= static_cast<int>(comb.memory.size())) comb.position = 0;
                sum += out;
            }
            for (Allpass& allpass : m_allPasses[static_cast<std::size_t>(side)])
            {
                float& slot = allpass.memory[static_cast<std::size_t>(allpass.position)];
                const float saved = slot;
                slot = sum + saved * kAllpassFeedback;
                if (++allpass.position >= static_cast<int>(allpass.memory.size())) allpass.position = 0;
                sum = saved - sum;
            }
            float& value = stereo[2 * f + side];
            value += m_mix * (sum * kReverbOutput - value);
        }
    }
}

// --- Kette ---

void ClipEffectChain::setTempo(double bpmStart, double bpmEnd)
{
    for (ChainLink& link : m_chainMembers)
        if (auto* echo = std::get_if<EchoEffect>(&link)) echo->setTempo(bpmStart, bpmEnd);
}

void ClipEffectChain::setUp(const ClipEffects& effects, int rate, double bpm, double slowestBpm)
{
    m_chainMembers.clear();
    m_chainMembers.reserve(effects.series.size());
    for (const ClipEffectBlock& effectBlock : effects.series)
    {
        if (const auto* filter = std::get_if<ClipFilter>(&effectBlock))
            std::get<FilterEffect>(m_chainMembers.emplace_back(FilterEffect{})).setUp(*filter, rate);
        else if (const auto* distortion = std::get_if<ClipDistortion>(&effectBlock))
            std::get<Distortion>(m_chainMembers.emplace_back(Distortion{})).setUp(*distortion, rate);
        else if (const auto* echo = std::get_if<ClipEcho>(&effectBlock))
            std::get<EchoEffect>(m_chainMembers.emplace_back(EchoEffect{})).setUp(*echo, rate, bpm, slowestBpm);
        else if (const auto* hall = std::get_if<ClipHall>(&effectBlock))
            std::get<ReverbEffect>(m_chainMembers.emplace_back(ReverbEffect{})).setUp(*hall, rate);
        else if (const auto* sidechain = std::get_if<ClipSidechain>(&effectBlock))
            std::get<SidechainEffect>(m_chainMembers.emplace_back(SidechainEffect{})).setUp(*sidechain, rate);
    }
    m_an = effects.anyOn();
}

// --- Sidechain (Stufe 15l) ---

void SidechainEffect::setUp(const ClipSidechain& values, int rate)
{
    m_an = values.an;
    m_depth = static_cast<float>(std::log(10.0) / 20.0 * std::clamp(values.depthDb, 0.0, kSidechainDepthMaxDb));
    // ein Tiefpass erster Ordnung mit der Zeitkonstante Attack bzw. Release
    const auto coefficient = [rate](double ms) {
        return rate > 0 ? static_cast<float>(1.0 - std::exp(-1000.0 / (ms * rate))) : 1.0f;
    };
    m_attack = coefficient(std::clamp(values.attackMs, kSidechainAttackMinMs, kSidechainAttackMaxMs));
    m_release = coefficient(std::clamp(values.releaseMs, kSidechainReleaseMinMs, kSidechainReleaseMaxMs));
    m_envelope = 0.0f;
}

void SidechainEffect::compute(float* stereo, int frames, const float* controller)
{
    if (!m_an || controller == nullptr) return;
    for (int f = 0; f < frames; ++f)
    {
        const float peak = std::max(std::abs(controller[2 * f]), std::abs(controller[2 * f + 1]));
        m_envelope += (peak > m_envelope ? m_attack : m_release) * (peak - m_envelope);
        if (m_envelope < kTiny) m_envelope = 0.0f;
        const float factor = std::exp(-m_depth * std::min(m_envelope, 1.0f));
        stereo[2 * f] *= factor;
        stereo[2 * f + 1] *= factor;
    }
}

void EchoEffect::apply(EchoEffect& old)
{
    if (!m_an || !old.m_an || m_sliding != old.m_sliding || m_length != old.m_length ||
        m_memory.size() != old.m_memory.size())
        return;
    m_memory.swap(old.m_memory);
    m_position = old.m_position;
    m_state = old.m_state;
    if (m_sliding) m_delayFrom = old.m_delayFrom;
}

void ReverbEffect::apply(ReverbEffect& old)
{
    if (!m_an || !old.m_an) return;
    for (std::size_t side = 0; side < 2; ++side)
    {
        for (std::size_t i = 0; i < m_combs[side].size(); ++i)
            if (m_combs[side][i].memory.size() != old.m_combs[side][i].memory.size()) return;
        for (std::size_t i = 0; i < m_allPasses[side].size(); ++i)
            if (m_allPasses[side][i].memory.size() != old.m_allPasses[side][i].memory.size()) return;
    }
    for (std::size_t side = 0; side < 2; ++side)
    {
        for (std::size_t i = 0; i < m_combs[side].size(); ++i)
        {
            Comb& comb = m_combs[side][i];
            Comb& previous = old.m_combs[side][i];
            comb.memory.swap(previous.memory);
            comb.position = previous.position;
            comb.state = previous.state;
        }
        for (std::size_t i = 0; i < m_allPasses[side].size(); ++i)
        {
            m_allPasses[side][i].memory.swap(old.m_allPasses[side][i].memory);
            m_allPasses[side][i].position = old.m_allPasses[side][i].position;
        }
    }
}

void ClipEffectChain::apply(ClipEffectChain& old)
{
    // der n-te Baustein einer Art hier gehoert zum n-ten derselben Art dort
    std::array<std::size_t, std::variant_size_v<ChainLink>> seen{};
    for (ChainLink& link : m_chainMembers)
    {
        const std::size_t art = link.index();
        std::size_t number = seen[art]++;
        for (ChainLink& previous : old.m_chainMembers)
        {
            if (previous.index() != art) continue;
            if (number-- > 0) continue;
            std::visit(
                [&previous](auto& fresh) { fresh.apply(std::get<std::remove_reference_t<decltype(fresh)>>(previous)); }, link);
            break;
        }
    }
}

void ClipEffectChain::clear()
{
    for (ChainLink& link : m_chainMembers)
        std::visit([](auto& effect) { effect.clear(); }, link);
}

void ClipEffectChain::compute(float* stereo, int frames, const float* const* controller)
{
    if (!m_an || frames <= 0) return;
    for (std::size_t i = 0; i < m_chainMembers.size(); ++i)
    {
        if (auto* sidechain = std::get_if<SidechainEffect>(&m_chainMembers[i]))
            sidechain->compute(stereo, frames, controller != nullptr ? controller[i] : nullptr);
        else
            std::visit(
                [stereo, frames](auto& effect) {
                    if constexpr (!std::is_same_v<std::decay_t<decltype(effect)>, SidechainEffect>)
                        effect.compute(stereo, frames);
                },
                m_chainMembers[i]);
    }
}

}  // namespace lumi::loop
