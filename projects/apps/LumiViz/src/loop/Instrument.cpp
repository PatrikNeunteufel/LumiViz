/**
 * @file Instrument.cpp
 * @brief Loop: computed instruments (stage 9)
 */

#include "loop/Instrument.hpp"

#include "loop/Once.hpp"

#include "loop/Soundboard.hpp"      // the soundboard in the sound (stage 31c-7)
#include "loop/CoreFile.hpp"  // coreParams of a core layer (stage 34d)

#include "InstrumentModels/Cores.hpp"  // the built-in cores (BK1 a)

#include "InstrumentCore/Checksum.hpp"  // the fingerprint of the values of a core (toneCoreFor)
#include "InstrumentCore/Resampler.hpp"    // the fixed rate of a core (RU1 a)
#include "loop/Kit.hpp"
#include "loop/Noises.hpp"
#include "loop/SympatheticResonance.hpp"  // the force for the sympathetic resonance (31e-2)
#include "loop/StringPlan.hpp"  // kDampOutMs (stage 23b)
#include "loop/BridgeTone.hpp"     // the body at the bridge (stage 34k-7e)
#include "loop/Sample.hpp"
#include "loop/Piecewise.hpp"  // the expression in the tone (stage 28c-2b)
#include "loop/ToneState.hpp"     // LS1 a: cancel in the middle of the tone
#include "shape/Contour.hpp"   // the color of a shape layer (stage 20d)
#include "shape/ToneShape.hpp"  // the oscillation Shape (stage 19c)
#include "core/Bundled.hpp"  // the local folder (36-10d)
#include "core/Language.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>

using lumi::core::language::trTable;

namespace lumi::loop
{

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr int kTableSize = 2048;        ///< samples of one waveform cycle
constexpr int kPartialsMax = 512;  ///< the table does not carry more cleanly
constexpr double kLevel = 0.5;      ///< headroom: a chord adds up (decision L6 a)
/// The highest peak of a string tone at volume 1, before the Signal path —
/// the limit for dimensioning a magnetic pickup (decision S-K11 a).
constexpr double kStringPeakMax = 0.9;

/// The share of the k-th partial (k from 1) in the oscillation.
double partial(const Layer& layer, int k)
{
    switch (layer.oscillation)
    {
    case Oscillation::Sine:
        if (k == 1) return 1.0;
        return k - 2 < static_cast<int>(layer.overtones.size()) ? layer.overtones[static_cast<std::size_t>(k - 2)]
                                                                     : 0.0;
    case Oscillation::Triangle:
        return k % 2 == 1 ? ((k / 2) % 2 == 0 ? 1.0 : -1.0) / (static_cast<double>(k) * k) : 0.0;
    case Oscillation::Sawtooth:
        return 1.0 / k;
    case Oscillation::Square:
        return k % 2 == 1 ? 1.0 / k : 0.0;
    case Oscillation::String:
    case Oscillation::Sample:
    case Oscillation::WhiteNoise:
    case Oscillation::Shape:
        break;  // no waveform cycle: string, recording, white noise and shape compute on their own
    }
    return 0.0;
}

/// One waveform cycle of the oscillation, without partials above `highestPartial`, scaled
/// to the magnitude 1. One value more than `kTableSize`: the first one again.
std::vector<float> waveTrain(const Layer& layer, int highestPartial)
{
    std::vector<double> sum(kTableSize, 0.0);
    for (int k = 1; k <= highestPartial; ++k)
    {
        const double share = partial(layer, k);
        if (share == 0.0) continue;
        for (int i = 0; i < kTableSize; ++i) sum[static_cast<std::size_t>(i)] += share * std::sin(2.0 * kPi * k * i / kTableSize);
    }
    double peak = 0.0;
    for (const double value : sum) peak = std::max(peak, std::abs(value));
    std::vector<float> table(kTableSize + 1, 0.0f);
    if (peak > 0.0)
        for (int i = 0; i < kTableSize; ++i) table[static_cast<std::size_t>(i)] = static_cast<float>(sum[static_cast<std::size_t>(i)] / peak);
    table[kTableSize] = table[0];
    return table;
}

/// The envelope: rise, falloff to `hold`, after the end of the note the
/// release tail — which arrives at zero at the last sample.
struct Envelope
{
    double rise = 1.0;   ///< in samples
    double falloff = 1.0;    ///< time constant of the falloff
    double hold = 1.0;
    std::int64_t end = 0;  ///< the note ends here
    std::int64_t out = 1;   ///< the length of the release tail
    double releaseTail = 1.0;  ///< its time constant

    [[nodiscard]] double held(std::int64_t t) const
    {
        if (t < rise) return static_cast<double>(t) / rise;
        return hold + (1.0 - hold) * std::exp(-(static_cast<double>(t) - rise) / falloff);
    }
    [[nodiscard]] double at(std::int64_t t) const
    {
        if (t < end) return held(t);
        const double to = static_cast<double>(t - end);
        if (to >= static_cast<double>(out)) return 0.0;
        return held(end) * std::exp(-to / releaseTail) * (1.0 - to / static_cast<double>(out));
    }
};

Envelope envelopeFor(const Layer& layer, double durationMs, int rate)
{
    const double perMs = rate / 1000.0;
    Envelope h;
    h.rise = std::max(1.0, layer.attackMs * perMs);
    h.falloff = std::max(1.0, layer.decayMs * perMs / 3.0);
    h.hold = std::clamp(layer.hold, 0.0, 1.0);
    h.end = std::max<std::int64_t>(1, std::llround(durationMs * perMs));
    h.out = std::max<std::int64_t>(1, std::llround(std::max(5.0, layer.releaseMs) * perMs));
    h.releaseTail = std::max(1.0, static_cast<double>(h.out) / 4.0);
    return h;
}

/// The distortion: reshapes the instantaneous value, without memory. The magnitude
/// stays at 1 at most; with `strength` towards 0 it fades into nothing.
struct Distortion
{
    double strength = 0.0;  ///< 0 = off
    double norm = 1.0;

    explicit Distortion(double distortion)
    {
        strength = 8.0 * std::clamp(distortion, 0.0, 1.0);
        if (strength > 0.0) norm = 1.0 / std::tanh(strength);
    }
    [[nodiscard]] double at(double value) const { return strength > 0.0 ? std::tanh(strength * value) * norm : value; }
};

/// The filter of a layer for one side of the tone (stage 11e).
///
/// A **low-pass without resonance** is the filter up to stage 11d, unchanged:
/// two first-order stages in series — every instrument from earlier
/// yields the same values. Everything else is computed by a biquad (the formulas of the
/// kit, `make_kit.py`): high-pass, band-pass with constant peak, and
/// the low-pass with resonance. The Q factor grows with `resonance` from 0.707
/// (no emphasis) to about 11; with low-pass and high-pass the tone is
/// turned down along with it, so that the peak at the cutoff does not run away.
struct Filter
{
    Filter(const LayerFilter& values, int rate) : m_kind(values.kind), m_rate(rate), m_on(values.partial > 0.0)
    {
        const double resonance = std::isfinite(values.resonance) ? std::clamp(values.resonance, 0.0, 1.0) : 0.0;
        m_old = m_kind == FilterKind::LowPass && resonance <= 0.0;
        m_qFactor = kNeutralQFactor * std::exp2(4.0 * resonance);
        if (m_kind != FilterKind::Bandpass) m_loudness = 1.0 / std::sqrt(m_qFactor / kNeutralQFactor);
    }
    [[nodiscard]] bool on() const { return m_on; }
    /// One sample through the filter; `limitHz` may change from value to value.
    [[nodiscard]] double at(double value, double limitHz)
    {
        if (m_old)
        {
            const double a = 1.0 - std::exp(-2.0 * kPi * limitHz / m_rate);
            m_f1 += a * (value - m_f1);
            m_f2 += a * (m_f1 - m_f2);
            return m_f2;
        }
        if (limitHz != m_limit)
        {
            // compute again only when the cutoff has moved (Envelope)
            m_limit = limitHz;
            const double w = 2.0 * kPi * limitHz / m_rate;
            const double alpha = std::sin(w) / (2.0 * m_qFactor);
            const double c = std::cos(w);
            const double a0 = 1.0 + alpha;
            switch (m_kind)
            {
            case FilterKind::LowPass:
                m_b0 = (1.0 - c) / 2.0 / a0;
                m_b1 = (1.0 - c) / a0;
                m_b2 = m_b0;
                break;
            case FilterKind::HighPass:
                m_b0 = (1.0 + c) / 2.0 / a0;
                m_b1 = -(1.0 + c) / a0;
                m_b2 = m_b0;
                break;
            case FilterKind::Bandpass:
                m_b0 = alpha / a0;
                m_b1 = 0.0;
                m_b2 = -alpha / a0;
                break;
            }
            m_a1 = -2.0 * c / a0;
            m_a2 = (1.0 - alpha) / a0;
        }
        const double out = m_b0 * value + m_b1 * m_x1 + m_b2 * m_x2 - m_a1 * m_y1 - m_a2 * m_y2;
        m_x2 = m_x1;
        m_x1 = value;
        m_y2 = m_y1;
        m_y1 = out;
        return out * m_loudness;
    }

private:
    static constexpr double kNeutralQFactor = 0.70710678118654752;
    FilterKind m_kind;
    int m_rate;
    bool m_on;
    bool m_old = true;
    double m_qFactor = kNeutralQFactor;
    double m_loudness = 1.0;
    double m_f1 = 0.0;
    double m_f2 = 0.0;
    double m_limit = -1.0;
    double m_b0 = 0.0;
    double m_b1 = 0.0;
    double m_b2 = 0.0;
    double m_a1 = 0.0;
    double m_a2 = 0.0;
    double m_x1 = 0.0;
    double m_x2 = 0.0;
    double m_y1 = 0.0;
    double m_y2 = 0.0;
};

/// Pitch sweep (stage 11d): the ratio to the pitch of the note, per
/// sample. The frequency moves from its start towards that of the note —
/// `f = target + (start − target) · e^(−t/τ)`, like the glide tone of the kit
/// (`asset/loop/kit/make_kit.py`); τ is a third of the time, as with Decay.
struct TonePath
{
    double more = 0.0;  ///< how far the start lies above the note, as a share; 0 = off
    double tau = 1.0;   ///< in samples

    TonePath(const Layer& layer, int rate)
    {
        const double start = inRange(layer.pitchStartHt, kPitchStartMin, kPitchStartMax);
        const double timeMs = inRange(layer.pitchTimeMs, 0.0, kPitchTimeMaxMs);
        if (start == 0.0 || timeMs <= 0.0) return;
        more = std::exp2(start / 12.0) - 1.0;
        tau = std::max(1.0, timeMs * rate / 1000.0 / 3.0);
    }
    [[nodiscard]] double at(std::int64_t t) const
    {
        return more == 0.0 ? 1.0 : 1.0 + more * std::exp(-static_cast<double>(t) / tau);
    }
    /// The largest ratio that occurs (at the start of a falling note).
    [[nodiscard]] double highest() const { return std::max(1.0, 1.0 + more); }

private:
    static double inRange(double value, double from, double to) { return std::isfinite(value) ? std::clamp(value, from, to) : 0.0; }
};

/// The pitch path of a tone with a contour or bend (stage 25c; since 25c-4 detached from
/// the `Trajectory`, so that every layer with *Follow string* follows it; since 34k-8c,
/// ZG3 b, in `InstrumentCore` as `core::HandPath` — here only the conversion of the
/// milliseconds into frames, as before with `llround(ms · rate / 1000)`, bit for bit).
class HandPath : public core_models::HandPath
{
public:
    /// `headTone` is the pitch at the onset, `offset` is added to every pitch of the
    /// contour (Transpose of the layer).
    HandPath(int rate, int headTone, int offset, const std::vector<ToneChange>& contour,
            const std::vector<ToneBend>& bend, bool fretless, double msPerSemitone)
        : core_models::HandPath(static_cast<double>(rate), headTone, changesFrom(rate, offset, contour), bendFrom(rate, bend), fretless,
                        msPerSemitone)
    {
    }

    /// The Pitch and Vibrato lanes of the pattern (stage 28c-1b): the pitch in cents,
    /// clamped to −`bottomHt` … +`topHt` semitones (*Pitch range*, SK3 a; on the string
    /// the tremolo arm, SK11 a), and the depth of the vibrato in cents with `vibratoHz` and
    /// the onset of the layer (SF4 a, SK10 a).
    void setLanes(int rate, const std::vector<TonePoint>& pitch, double bottomHt, double topHt,
                     const std::vector<TonePoint>& vibrato, double vibratoHz, double onsetMs)
    {
        const double bottom = std::clamp(bottomHt, 0.0, kPitchRangeMax);
        const double top = std::clamp(topHt, 0.0, kPitchRangeMax);
        std::vector<std::pair<std::int64_t, double>> tone, depth;
        for (const TonePoint& p : pitch)
            tone.push_back({std::llround(p.ms * static_cast<double>(rate) / 1000.0), std::clamp(p.cent / 100.0, -bottom, top)});
        for (const TonePoint& p : vibrato)
            depth.push_back({std::llround(p.ms * static_cast<double>(rate) / 1000.0), p.cent * 1.0});
        core_models::HandPath::setLanes(static_cast<double>(rate), std::move(tone), depth, vibratoHz, onsetMs);
    }

private:
    static std::vector<core_models::HandChange> changesFrom(int rate, int offset, const std::vector<ToneChange>& contour)
    {
        std::vector<core_models::HandChange> w;
        for (const ToneChange& v : contour)
            w.push_back({std::llround(v.ms * static_cast<double>(rate) / 1000.0), v.height + offset, v.glides});
        return w;
    }
    static std::vector<std::pair<std::int64_t, double>> bendFrom(int rate, const std::vector<ToneBend>& bend)
    {
        std::vector<std::pair<std::int64_t, double>> b;
        for (const ToneBend& p : bend) b.push_back({std::llround(p.ms * static_cast<double>(rate) / 1000.0), 0.25 * p.quarter});
        return b;
    }
};

/// The path of a layer's tone for one side (stage 16b; decisions Patrik
/// S117, K1 a and K2 a): the effect blocks of the chain, from front to back — every
/// filter with a memory of its own, Drive, and the position at which the envelope
/// shapes the tone. An open filter (Cutoff 0) and a Drive with 0 do nothing
/// and do not appear. For the chain Filter, Drive, Envelope this yields, value
/// for value, what was computed in fixed form up to stage 16a.
class FilterChain
{
public:
    /// `withFilter` = false: the string decays by itself and never had a
    /// filter — it keeps skipping the filters of the chain.
    FilterChain(const Layer& layer, int rate, bool withFilter = true) : m_limitMax(rate * 0.45)
    {
        bool envelope = false;
        for (const LayerEffectBlock& effectBlock : layer.series)
        {
            if (const auto* filter = std::get_if<LayerFilter>(&effectBlock))
            {
                if (withFilter && filter->partial > 0.0) m_steps.push_back(VelocityLevel{Kind::Filter, Filter(*filter, rate), Distortion(0.0), filter->partial, filter->envelope});
            }
            else if (const auto* drive = std::get_if<LayerDrive>(&effectBlock))
            {
                if (drive->value > 0.0) m_steps.push_back(VelocityLevel{Kind::Drive, Filter(LayerFilter{}, rate), Distortion(drive->value), 0.0, 0.0});
            }
            else if (!envelope)
            {
                envelope = true;
                m_steps.push_back(VelocityLevel{Kind::Envelope, Filter(LayerFilter{}, rate), Distortion(0.0), 0.0, 0.0});
            }
        }
        // after `sanitizeChain` there is no chain without Envelope — otherwise it shapes at the end
        if (!envelope) m_steps.push_back(VelocityLevel{Kind::Envelope, Filter(LayerFilter{}, rate), Distortion(0.0), 0.0, 0.0});
    }
    /// One sample through the chain. `h` is the envelope at this position (it also opens
    /// every filter, no matter where it stands), `hz` the pitch the filters follow.
    [[nodiscard]] double at(double value, double h, double hz)
    {
        for (VelocityLevel& velocityLevel : m_steps)
        {
            switch (velocityLevel.kind)
            {
            case Kind::Filter:
                value = velocityLevel.filter.at(value, std::clamp(hz * (velocityLevel.partial + velocityLevel.envelope * h), 40.0, m_limitMax));
                break;
            case Kind::Drive:
                value = velocityLevel.distortion.at(value);
                break;
            case Kind::Envelope:
                value *= h;
                break;
            }
        }
        return value;
    }

private:
    enum class Kind
    {
        Filter,
        Drive,
        Envelope,
    };
    struct VelocityLevel
    {
        Kind kind;
        Filter filter;
        Distortion distortion;
        double partial;  ///< filter only: Cutoff
        double envelope;   ///< filter only: Filter envelope
    };
    double m_limitMax;
    std::vector<VelocityLevel> m_steps;
};

/// Is there a filter in the chain that computes and stands behind Envelope? Then it rings on
/// when the envelope is already at zero — the tone would no longer end at zero.
bool filterAfterEnvelope(const Layer& layer)
{
    bool envelope = false;
    for (const LayerEffectBlock& effectBlock : layer.series)
    {
        if (std::holds_alternative<LayerEnvelope>(effectBlock))
            envelope = true;
        else if (const auto* filter = std::get_if<LayerFilter>(&effectBlock); envelope && filter != nullptr && filter->partial > 0.0)
            return true;
    }
    return false;
}

/// Take the last milliseconds of a tone to zero in a straight line.
void fadeOut(std::vector<float>& data, int rate)
{
    const auto frames = static_cast<std::int64_t>(data.size() / 2);
    const std::int64_t stretch = std::min<std::int64_t>(frames, std::max(1, rate / 200));  // 5 ms
    for (std::int64_t i = 0; i < stretch; ++i)
    {
        const auto share = static_cast<float>(i) / static_cast<float>(stretch);
        const auto t = static_cast<std::size_t>(frames - 1 - i);
        data[2 * t] *= share;
        data[2 * t + 1] *= share;
    }
}

/// `hand` (stage 25c-4): the pitch follows the string (*Follow string*); nullptr = it
/// stays, bit for bit as before. The same for the other kinds of oscillation.
void computeOscillation(const Layer& layer, double hz, const Envelope& envelope, int rate, std::vector<float>& data,
                      const HandPath* hand = nullptr)
{
    const auto frames = static_cast<std::int64_t>(data.size() / 2);
    const TonePath path(layer, rate);
    // Vibrato and detune raise the tone slightly: some distance to half the sample rate.
    // A falling note starts higher: the table carries only what stays below it there too.
    // If it follows the string, also what the highest grip and the bend reach.
    const double handHighest = hand != nullptr ? hand->highest() : 1.0;
    const int highest = std::clamp(static_cast<int>(rate / 2.0 / (hz * 1.06 * path.highest() * handHighest)), 1, kPartialsMax);
    const std::vector<float> table = waveTrain(layer, highest);
    const int voices = std::clamp(layer.voices, 1, 3);
    std::array<double, 3> ratio = {1.0, 1.0, 1.0};
    std::array<double, 3> phase = {0.0, 0.33, 0.67};  // fixed: the same tone yields the same values
    if (voices == 2) ratio = {std::exp2(-layer.detuneCent / 1200.0), std::exp2(layer.detuneCent / 1200.0), 1.0};
    if (voices == 3) ratio = {1.0, std::exp2(-layer.detuneCent / 1200.0), std::exp2(layer.detuneCent / 1200.0)};
    const double perVoice = 1.0 / std::sqrt(static_cast<double>(voices));

    const double onset = std::max(1.0, layer.vibratoOnsetMs * rate / 1000.0);
    // if the Vibrato lane leads (stage 28c-1b), that of the layer is silent: the lane sets the depth
    const bool vibrato = layer.vibratoHz > 0.0 && layer.vibratoCent > 0.0 && (hand == nullptr || !hand->drivesVibrato());
    FilterChain series(layer, rate);
    const double level = kLevel * layer.loudness;

    for (std::int64_t t = 0; t < frames; ++t)
    {
        const double h = envelope.at(t);
        const double soundingHz = hand != nullptr ? hz * hand->ratio(t) : hz;
        double step = soundingHz / rate * path.at(t);
        if (vibrato)
        {
            const double depth = layer.vibratoCent * std::min(1.0, static_cast<double>(t) / onset);
            step *= std::exp2(depth * std::sin(2.0 * kPi * layer.vibratoHz * static_cast<double>(t) / rate) / 1200.0);
        }
        double value = 0.0;
        for (int s = 0; s < voices; ++s)
        {
            double& p = phase[static_cast<std::size_t>(s)];
            const double place = p * kTableSize;
            const auto i = static_cast<std::size_t>(place);
            const double rest = place - static_cast<double>(i);
            value += table[i] + (table[i + 1] - table[i]) * rest;
            p += step * ratio[static_cast<std::size_t>(s)];
            p -= std::floor(p);
        }
        value *= perVoice;
        const auto out = static_cast<float>(series.at(value, h, soundingHz) * level);
        data[static_cast<std::size_t>(2 * t)] = out;
        data[static_cast<std::size_t>(2 * t + 1)] = out;
    }
}

/// Enlarge the ring for a `Trajectory` (stage 25c) or a following *Classic* string (25c-4):
/// every value keeps its age — what lay q samples back
/// lies just as far back afterwards.
std::vector<double> enlargeRing(const std::vector<double>& ring, std::size_t newSize)
{
    const std::size_t old = ring.size();
    if (newSize <= old) return ring;
    std::vector<double> fresh(newSize, 0.0);
    for (std::size_t q = 0; q < old; ++q) fresh[(newSize - q) % newSize] = ring[(old - q) % old];
    return fresh;
}

/// The plucked string (Karplus-Strong): an impulse of white noise runs through a
/// delay one oscillation long and becomes smoother and softer with every round trip.
/// If it follows the string (`hand`, stage 25c-4), the length of the round trip changes with the
/// pitch, and the loss per round trip with it; the impulse stays the same.
void computeString(const Layer& layer, int height, double hz, const Envelope& envelope, int rate,
                 std::vector<float>& data, const HandPath* hand = nullptr)
{
    const auto frames = static_cast<std::int64_t>(data.size() / 2);
    FilterChain series(layer, rate, false);  // without the filters: the string never had one
    // averaging two values delays by half a sample
    const double delay = std::max(2.0, rate / hz - 0.5);
    std::size_t size = static_cast<std::size_t>(delay) + 4;
    std::vector<double> ring(size, 0.0);
    // the impulse: white noise from a fixed sequence per pitch
    std::uint32_t sequence = 12345u + static_cast<std::uint32_t>(height) * 7919u;
    double whiteNoiseBefore = 0.0;
    for (double& value : ring)
    {
        sequence = sequence * 1664525u + 1013904223u;
        const double whiteNoise = static_cast<double>(sequence >> 8) / 8388608.0 - 1.0;
        value = 0.5 * (whiteNoise + whiteNoiseBefore);
        whiteNoiseBefore = whiteNoise;
    }
    // the loss per round trip such that all pitches sound for a similar time
    // (`stringDamping` applies at 220 Hz)
    const double damping = std::clamp(layer.stringDamping, 0.9, 0.9999);
    const double perRoundTrip = std::exp(std::log(damping) * 220.0 / hz);
    const double level = kLevel * layer.loudness;
    const double rise = std::max(1.0, layer.attackMs * rate / 1000.0);
    // the longest round trip that occurs: the ring grows, every value keeps its age
    if (hand != nullptr)
    {
        size = std::max(size, static_cast<std::size_t>(std::max(2.0, rate / (hz * hand->lowest()) - 0.5)) + 4);
        ring = enlargeRing(ring, size);
    }

    std::size_t writeIndex = 0;
    double before = 0.0;
    for (std::int64_t t = 0; t < frames; ++t)
    {
        double delayNow = delay;
        double roundTripNow = perRoundTrip;
        double soundingHz = hz;
        if (hand != nullptr)
        {
            soundingHz = hz * hand->ratio(t);
            delayNow = std::max(2.0, rate / soundingHz - 0.5);
            roundTripNow = std::exp(std::log(damping) * 220.0 / soundingHz);
        }
        double read = static_cast<double>(writeIndex) - delayNow;
        while (read < 0.0) read += static_cast<double>(size);
        const auto i = static_cast<std::size_t>(read);
        const double rest = read - static_cast<double>(i);
        const double y = ring[i % size] + (ring[(i + 1) % size] - ring[i % size]) * rest;
        ring[writeIndex] = 0.5 * (y + before) * roundTripNow;
        before = y;
        writeIndex = (writeIndex + 1) % size;

        // the string decays by itself; the envelope takes only onset and end
        double h = std::min(1.0, static_cast<double>(t) / rise);
        if (t >= envelope.end)
        {
            const double to = static_cast<double>(t - envelope.end);
            h *= std::exp(-to / envelope.releaseTail) * std::max(0.0, 1.0 - to / static_cast<double>(envelope.out));
        }
        const auto out = static_cast<float>(series.at(y, h, soundingHz) * level);
        data[static_cast<std::size_t>(2 * t)] = out;
        data[static_cast<std::size_t>(2 * t + 1)] = out;
    }
}

/// How far a filter with the frequency response `h` (at the angular frequency `w`, per
/// sample) delays the tone, in samples.
double phaseDelay(std::complex<double> h, double w)
{
    return -std::arg(h) / w;
}

/// A first-order low-pass (1 + a) / (1 + a z^-1), a in (−1, 0]: at 0
/// it lets everything through, the smaller a, the more it takes from the highs. 1 at DC.
std::complex<double> firstOrderLowPass(double a, double w)
{
    return (1.0 + a) / (1.0 + a * std::polar(1.0, -w));
}

/// A first-order all-pass (a + z^-1) / (1 + a z^-1).
std::complex<double> firstOrderAllpass(double a, double w)
{
    const std::complex<double> z1 = std::polar(1.0, -w);
    return (a + z1) / (1.0 + a * z1);
}

/// The round trip of an *Extended KS* or *Waveguide* string (stage 23c, 23d):
/// the loss filter and the stiffness filter as they are usually designed in string
/// synthesis (Vaelimaeki et al.), and the length of the delay.
///
/// - a **first-order low-pass with gain** (loss): the fundamental
///   falls by 60 dB in *Ring time*, tones at 2 kHz in *Ring time* times
///   10^(−2 · High damping) — both the same at every pitch;
/// - **eight all-passes** (stiffness): they let high partials travel round
///   faster; set so that the eighth partial lies where the
///   inharmonicity B = 0.001 · Stiffness² puts it (f_n = n f_1 √(1 + B n²)).
///
/// The delay is shorter by the transit time of the filters at the fundamental — so
/// the pitch is right. At no frequency does the tone grow in the round trip.
/// `thickness`, 0 … 1 (String variation): makes the string darker and stiffer.
struct RoundTrip
{
    static constexpr int kAllPasses = 8;
    double a = 0.0;             ///< low-pass of the loss
    double gain = 1.0;  ///< per round trip
    double fundamentalPerRoundTrip = 1.0; ///< what remains of the fundamental per round trip (the target from Ring time)
    double c = 0.0;             ///< all-passes of the stiffness; 0 = none
    double delay = 2.0;        ///< length of the delay, in samples
    std::size_t size = 6;    ///< room in the ring
    [[nodiscard]] bool withAllpass() const { return c != 0.0; }
};

RoundTrip designRoundTrip(const Layer& layer, double hz, int rate, double thickness)
{
    RoundTrip u;
    const double period = rate / hz;
    const double w0 = 2.0 * kPi * hz / rate;

    // --- loss: target per round trip at the fundamental and at 2 kHz (higher if the tone is)
    const double seconds = std::clamp(layer.ringSeconds, kRingSecondsMin, kRingSecondsMax);
    const double treble = std::clamp(layer.highDamping + 0.4 * thickness, 0.0, 1.0);
    const double targetFundamental = std::pow(10.0, -3.0 / (hz * seconds));
    u.fundamentalPerRoundTrip = targetFundamental;
    const double highHz = std::min(0.45 * rate, std::max(2000.0, 1.5 * hz));
    const double highW = 2.0 * kPi * highHz / rate;
    const double targetHigh = std::pow(10.0, -3.0 / (hz * seconds * std::pow(10.0, -2.0 * treble)));
    // a such that the low-pass falls by targetHigh / targetFundamental at 2 kHz against the fundamental
    const double ratio = targetHigh / targetFundamental;
    const auto falls = [&](double a) { return std::abs(firstOrderLowPass(a, highW)) / std::abs(firstOrderLowPass(a, w0)); };
    if (ratio < 1.0)
    {
        double flat = 0.0;
        double steep = -0.999;
        if (falls(steep) >= ratio)
            u.a = steep;
        else
        {
            for (int i = 0; i < 60; ++i)
            {
                const double center = 0.5 * (flat + steep);
                (falls(center) > ratio ? flat : steep) = center;
            }
            u.a = 0.5 * (flat + steep);
        }
    }
    const double a = u.a;
    // the gain: the fundamental hits its target — at most just below 1, also at DC
    u.gain = std::min(0.99995, targetFundamental / std::abs(firstOrderLowPass(a, w0)));

    // --- stiffness: eight all-passes with the same c; the reference partial lies below the band limit
    const double stiffness = std::clamp(layer.stiffness + 0.4 * thickness, 0.0, 1.0);
    const double inharmonic = 0.001 * stiffness * stiffness;
    const int reference = std::min(8, static_cast<int>(0.45 * kPi / w0));
    // the transit time of the filters at the fundamental, and from it the length of the delay
    const auto filterPhaseDelay = [&](double coefficient, double w) {
        return phaseDelay(firstOrderLowPass(a, w), w) + RoundTrip::kAllPasses * phaseDelay(firstOrderAllpass(coefficient, w), w);
    };
    const auto delayFor = [&](double coefficient) { return period - filterPhaseDelay(coefficient, w0); };
    if (inharmonic > 0.0 && reference >= 2)
    {
        // the phase of a round trip: delay plus filters; a partial lies where it is 2 pi n
        const auto partialW = [&](double coefficient, int n) {
            const double delay = delayFor(coefficient);
            const auto phase = [&](double w) { return w * delay + w * filterPhaseDelay(coefficient, w); };
            double bottom = (n - 0.5) * w0;
            double top = std::min(kPi * 0.999, (n + 1.5) * w0);
            for (int i = 0; i < 60; ++i)
            {
                const double center = 0.5 * (bottom + top);
                (phase(center) < 2.0 * kPi * n ? bottom : top) = center;
            }
            return 0.5 * (bottom + top);
        };
        const double targetRatio =
            reference * std::sqrt(1.0 + inharmonic * reference * reference) / std::sqrt(1.0 + inharmonic);
        double without = 0.0;
        double with = -0.95;
        // the delay must not fall below two samples: c goes at most this far
        while (delayFor(with) < 2.0 && with < -1e-4) with *= 0.5;
        if (partialW(with, reference) / w0 <= targetRatio)
            u.c = with;
        else
        {
            for (int i = 0; i < 50; ++i)
            {
                const double center = 0.5 * (without + with);
                (partialW(center, reference) / w0 < targetRatio ? without : with) = center;
            }
            u.c = 0.5 * (without + with);
        }
    }
    u.delay = std::max(2.0, u.withAllpass() ? delayFor(u.c) : period - phaseDelay(firstOrderLowPass(a, w0), w0));
    u.size = static_cast<std::size_t>(u.delay) + 4;
    return u;
}

/// The smoothing of the onset with *Tapping* (stage 24c): a finger needs
/// about 0.5 ms to reach the fret — a low-pass at 1/(pi · 0.5 ms) ≈ 640 Hz
/// (derived by Claude, S134: string action 1.5 mm and 3 m/s finger speed after the
/// simulation by Bilbao and Torin, DAFx-14, p. 7 — not a measurement).
inline constexpr double kTappingSmoothingHz = 640.0;

/// Twice a first-order low-pass with the cutoff according to the hardness of the
/// stroke (Pluck): from twice to eighty times the fundamental; with
/// *Tapping* `kTappingSmoothingHz`. 0 = it lets everything through (the cutoff lies above
/// the band limit).
double smoothingFor(const Layer& layer, double hz, int rate, bool tapping = false)
{
    const double hardness = std::clamp(layer.pluckHardness, 0.0, 1.0);
    const double limitHz = tapping ? kTappingSmoothingHz : hz * 2.0 * std::pow(40.0, hardness);
    return limitHz >= 0.45 * rate ? 0.0 : std::exp(-2.0 * kPi * limitHz / rate);
}

/// Without a DC component and as loud as the impulse of Classic (RMS value 1/sqrt(6)).
void normalizeImpulse(std::vector<double>& ring)
{
    double mean = 0.0;
    for (const double value : ring) mean += value;
    mean /= static_cast<double>(ring.size());
    double squares = 0.0;
    for (double& value : ring)
    {
        value -= mean;
        squares += value * value;
    }
    const double effective = std::sqrt(squares / static_cast<double>(ring.size()));
    if (effective > 0.0)
        for (double& value : ring) value *= (1.0 / std::sqrt(6.0)) / effective;
}

/// A damper at one point of the string (stage 24c, S-W6 a): the heel of the hand
/// with *Palm mute*, the finger on the node with *Harmonic*. After Pakarinen
/// (EUSIPCO 2005, eq. 2 and 3: a resistance R at a series node of two
/// equal string segments Z0): 2/(2 + rho) passes through, −rho/(2 + rho)
/// comes back, rho = R/Z0.
struct PointDamper
{
    double place = 0.5;  ///< share of the vibrating string measured from the bridge
    double rho = 0.0;  ///< R/Z0
};

/// A string whose length or tension changes while it sounds
/// (stage 25c, S-L1 a to S-L11 a): Legato, Slide, Bend. Per sample
/// `status` says how long the round trip is, which filters apply and with which factor
/// values are written back.
///
/// - **Pitch of the hand and bend:** the `HandPath` with `Slide time` of the string.
/// - **Filters:** a separate round trip per fretted pitch (`designRoundTrip`); mixed
///   in between during a slide, and after a jump within `kChangeMs` (set by
///   Claude: a recursive filter clicks when its values jump — Valimaki
///   1995 p. 117).
/// - **Factor when writing (S-L8 a):** for displacement waves g = 1 for length and
///   jump, with a bend the amplitude with √(delay); in a slide the extra loss
///   `kSlideLossDb` over the glide duration.
class Trajectory
{
public:
    /// Where a legato excites the string anew (S-L11 a).
    struct Excitation
    {
        std::int64_t frame = 0;
        bool hammer = true;  ///< Hammer-on (higher); otherwise Pull-off
        double beta = 0.0;   ///< share of the new length measured from the nut
    };
    struct Revision
    {
        double delay = 2.0;
        double a = 0.0;
        double gain = 1.0;
        double c = 0.0;
        double writeFactor = 1.0;
    };
    /// The extra loss of a slide (S-L8 a; IDMT-SMT-Guitar, median, research 25 §3).
    static constexpr double kSlideLossDb = 2.0;
    /// How long the filters glide to the new set after a jump (set by Claude).
    static constexpr double kChangeMs = 1.0;

    Trajectory(const Layer& layer, int rate, double thickness, int headTone, int offset, const std::vector<ToneChange>& contour,
         const std::vector<ToneBend>& bend, bool fretless)
        : m_rate(rate), m_path(rate, headTone, offset, contour, bend, fretless, layer.glideMsPerSemitone)
    {
        const auto newTone = [&](int tone) {
            const double hz = toneHz(tone);
            const RoundTrip u = designRoundTrip(layer, hz, rate, thickness);
            m_roundTrips.push_back(u);
            m_filterDelay.push_back(rate / hz - u.delay);  // the transit time of the filters at the fundamental
            m_size = std::max(m_size, u.size + 8);
        };
        newTone(headTone);
        for (const HandPath::Section& segment : m_path.sections())
        {
            newTone(segment.to);
            if (!segment.glides && segment.to != segment.from)
                m_excitations.push_back({segment.arrival, segment.to > segment.from, segment.to > segment.from ? kPluckPositionMin
                                                                                       : std::clamp(1.0 - std::exp2(-std::abs(segment.to - segment.from) / 12.0),
                                                                                                    kPluckPositionMin, kPluckPositionMax)});
        }
    }

    /// Stage 28c-2a: the lanes Pitch (only with a tremolo arm, clamped to its limits) and
    /// Vibrato through the tension. An arm lowers the tone below everything the notes
    /// fret: the ring grows with the lowest position.
    void setLanes(int rate, const std::vector<TonePoint>& pitch, double bottomHt, double topHt,
                     const std::vector<TonePoint>& vibrato, double vibratoHz, double onsetMs)
    {
        m_path.setLanes(rate, pitch, bottomHt, topHt, vibrato, vibratoHz, onsetMs);
        m_size = std::max(m_size, static_cast<std::size_t>(std::ceil(static_cast<double>(m_size) / m_path.lowest())) + 8);
    }

    [[nodiscard]] std::size_t size() const { return m_size; }
    [[nodiscard]] const std::vector<Excitation>& excitations() const { return m_excitations; }

    [[nodiscard]] Revision status(std::int64_t t) const
    {
        const Placement now = placement(t);
        Revision s;
        const RoundTrip& u0 = m_roundTrips[now.filterFrom];
        const RoundTrip& u1 = m_roundTrips[now.filterTo];
        const double w = now.filterMix;
        s.a = u0.a + (u1.a - u0.a) * w;
        s.gain = u0.gain + (u1.gain - u0.gain) * w;
        s.c = u0.c + (u1.c - u0.c) * w;
        s.delay = now.delay;
        // the bend (S-L14 a): the loss of the bent pitch applies — the gain at the fundamental
        // with the ratio of the periods, g0^(P/P0); so it sounds as if fretted at this pitch
        if (now.bend != 0.0)
        {
            const double reason = u0.fundamentalPerRoundTrip + (u1.fundamentalPerRoundTrip - u0.fundamentalPerRoundTrip) * w;
            s.gain *= std::pow(reason, std::exp2(-now.bend / 12.0) - 1.0);
        }
        // the bend: the amplitude of the displacement with √(delay) — per round trip the factor
        // from the ratio to the state one round trip earlier
        const Placement earlier = placement(t - static_cast<std::int64_t>(now.delay));
        if (earlier.bendRatio > 0.0) s.writeFactor = std::sqrt(now.bendRatio / earlier.bendRatio);
        if (now.glideFrames > 0.0)
            s.writeFactor *= std::pow(10.0, -kSlideLossDb / 20.0 * now.delay / now.glideFrames);
        return s;
    }

private:
    struct Placement
    {
        double delay = 2.0;
        double bendRatio = 1.0;  ///< delay with bend divided by the one without
        double bend = 0.0;             ///< the bend, in semitones
        std::size_t filterFrom = 0;
        std::size_t filterTo = 0;
        double filterMix = 0.0;
        double glideFrames = 0.0;  ///< > 0: in the middle of a slide, this is its length
    };

    [[nodiscard]] Placement placement(std::int64_t t) const
    {
        Placement l;
        double tone = m_path.headPitch();
        const std::size_t k = m_path.begun(t);  // the section reached last + 1 (0 = still the head)
        double filterDelay = m_filterDelay[0];
        if (k == 0) l.filterFrom = l.filterTo = 0;
        else
        {
            const HandPath::Section& segment = m_path.sections()[k - 1];
            const std::size_t from = k - 1;  // the round trips: 0 the head, k the k-th change
            const std::size_t to = k;
            if (t < segment.arrival)
            {
                // mitten im Slide
                const double w = HandPath::share(segment, t);
                tone = m_path.glide(segment.from, segment.to, w);
                l.filterFrom = from;
                l.filterTo = to;
                l.filterMix = w;
                l.glideFrames = static_cast<double>(segment.arrival - segment.start);
            }
            else
            {
                tone = segment.to;
                const double changes = kChangeMs * m_rate / 1000.0;
                const double since = static_cast<double>(t - segment.arrival);
                l.filterFrom = segment.glides || since >= changes ? to : from;
                l.filterTo = to;
                l.filterMix = segment.glides || since >= changes ? 0.0 : since / changes;
            }
            filterDelay = m_filterDelay[l.filterFrom] + (m_filterDelay[l.filterTo] - m_filterDelay[l.filterFrom]) * l.filterMix;
        }
        const double withoutBend = m_rate / (440.0 * std::exp2((tone - 69.0) / 12.0)) - filterDelay;
        // Stage 28c-2a: vibrato and tremolo arm change the tension like the bend
        l.bend = m_path.bendAt(t) + m_path.laneAt(t);
        const double withBend = m_rate / (440.0 * std::exp2((tone + l.bend - 69.0) / 12.0)) - filterDelay;
        l.delay = std::max(2.0, withBend);
        l.bendRatio = withoutBend > 0.0 ? l.delay / withoutBend : 1.0;
        return l;
    }

    int m_rate = 44100;
    HandPath m_path;
    std::size_t m_size = 6;
    std::vector<RoundTrip> m_roundTrips;
    std::vector<double> m_filterDelay;
    std::vector<Excitation> m_excitations;
};

/// The expression of a tone (stage 28c-2b; SF6 a, SF7 a, SK9 a, SK12 a): the lane of the
/// pattern and the curve on the clip in samples from the onset. It is read per layer
/// with separate readers (`level`); the level is e², e the product of both.
class ExpressionPath
{
public:
    ExpressionPath(int rate, const std::vector<LevelPoint>& pattern, const std::vector<LevelPoint>& clip)
        : m_pattern(pieces(rate, pattern)), m_clip(pieces(rate, clip))
    {
    }
    /// A reader of the level, forward: `at(t)` with `t` in samples from the onset.
    class Reader
    {
    public:
        explicit Reader(const ExpressionPath& path) : m_pattern(path.m_pattern), m_clip(path.m_clip) {}
        double level(std::int64_t t)
        {
            const double e = m_pattern.at(t) * m_clip.at(t);
            return e * e;
        }

    private:
        PieceReader m_pattern;
        PieceReader m_clip;
    };

private:
    static Pieces pieces(int rate, const std::vector<LevelPoint>& points)
    {
        Pieces s;
        for (const LevelPoint& p : points)
            s.emplace_back(std::llround(p.ms * static_cast<double>(rate) / 1000.0), p.thousandths / 1000.0);
        return s;
    }
    Pieces m_pattern;
    Pieces m_clip;
};

/// How the string is played (stage 24c): without a damper and without tapping
/// it computes bit for bit as up to stage 24b.
struct PlayingStyle
{
    std::vector<PointDamper> damper;
    bool tapping = false;  ///< struck at the fret, soft (instead of at the pluck position)
    /// Stage 25c: Legato, Slide, Bend — nullptr = one length, as before.
    const Trajectory* trajectory = nullptr;
    /// Stage 25c (S-L11 a): how firmly Hammer-on and Pull-off excite anew.
    double legatoLevel = 0.0;
    /// Stage 28c-2b (SK12 a): the expression — it only acts behind a pickup, before
    /// the chain of the layer; nullptr = none. `expressionFrom`: the layer sets in this many
    /// samples after the onset.
    const ExpressionPath* expression = nullptr;
    std::int64_t expressionFrom = 0;
};

/// Where the heel of the hand lies with *Palm mute*, in mm from the bridge (stage 24c):
/// derived by Claude (S134) from the decay of the partials of damped tones
/// in IDMT-SMT-Guitar (dataset 2, three guitars, ≈ 40 mm, span 5–96 mm);
/// matches Biral et al. (ICMC 2014, p. 1485: "the first few centimeters of each
/// string").
inline constexpr double kHandFromBridgeMm = 40.0;

/// Read a value `d` samples back from the ring, with 5th-order Lagrange
/// (stage 25c, S-L7 a, after PPV08 p. 46): six taps placed so that the
/// delay lies between 2 and 3 in the window — there the interpolator is
/// nearly flat and stays passive. `ring[(now − q) mod size]` lies q back;
/// `abQ` is the most recent tap that is already valid (1 before writing the current sample,
/// otherwise 0). For very small `d` the window moves up to `abQ`.
double readLagrange(const std::vector<double>& ring, std::size_t now, double d, int fromQ)
{
    const std::size_t size = ring.size();
    const auto m = static_cast<int>(std::floor(d));
    const int first = std::max(fromQ, m - 2);
    const double placement = d - first;  // the delay in the window, otherwise 2 … 3
    double sum = 0.0;
    for (int k = 0; k < 6; ++k)
    {
        double h = 1.0;
        for (int j = 0; j < 6; ++j)
            if (j != k) h *= (placement - j) / static_cast<double>(k - j);
        const auto q = static_cast<std::size_t>(first + k) % size;
        sum += h * ring[(now + size - q) % size];
    }
    return sum;
}

/// What `pickupPoint` gets for reading: `read(d)` the wave that left the bridge `d` samples
/// ago, and `delay`, how long the round trip currently is (stage 25c:
/// with Legato, Slide and Bend it changes — a pickup stays in place).
struct Reader
{
    const std::vector<double>& ring;
    const std::size_t& writeIndex;
    double delay = 2.0;
    double operator()(double d) const { return readLagrange(ring, writeIndex, d, 0); }
};

/// Compute the round trip: read, loss and stiffness, write back. What goes into
/// the tone is up to `pickupPoint(y, read)`: `y` is the wave that arrives at the
/// bridge; `read(d)` the wave that left the bridge `d` samples ago
/// (the value just written is d = 0). A point x of the string lies in the
/// round trip twice: on the way to the nut at x · L/2, on the way back (inverted
/// at the nut) at (2 − x) · L/2 — the dampers act there. With a
/// `Trajectory` (stage 25c) length, filters and factor change per sample, and
/// `excite(ring, writeIndex, delay, excitation)` sets the excitations of a legato.
template <class PickupPoint, class Excite>
void runRoundTrips(const Layer& layer, double hz, const Envelope& envelope, int rate, const RoundTrip& u, std::vector<double> ring,
             std::vector<float>& data, const PlayingStyle& performance, PickupPoint pickupPoint, Excite excite)
{
    struct Node
    {
        double x = 0.5;        ///< share of the string from the bridge
        std::size_t forwardOffset = 0;   ///< this far from the value just written: the wave towards the nut
        std::size_t her = 0;   ///< the wave back towards the bridge
        double share = 0.0;   ///< rho/(2 + rho)
    };
    const std::size_t size = ring.size();
    const auto place = [size](Node& k, double delay) {
        k.forwardOffset = static_cast<std::size_t>(std::max(1.0, std::round(k.x * 0.5 * delay)));
        k.her = static_cast<std::size_t>(std::max(1.0, std::round((2.0 - k.x) * 0.5 * delay)));
        return k.her < size && k.forwardOffset < k.her;
    };
    std::vector<Node> nodes;
    for (const PointDamper& d : performance.damper)
    {
        if (d.rho <= 0.0) continue;
        Node k{std::clamp(d.place, 0.005, 0.995), 0, 0, d.rho / (2.0 + d.rho)};
        if (place(k, u.delay)) nodes.push_back(k);
    }
    const auto frames = static_cast<std::int64_t>(data.size() / 2);
    FilterChain series(layer, rate, false);  // the string skips the filters like Classic
    const double level = kLevel * layer.loudness;
    const double rise = std::max(1.0, layer.attackMs * rate / 1000.0);
    std::array<double, RoundTrip::kAllPasses> apIn{};
    std::array<double, RoundTrip::kAllPasses> apOut{};
    std::size_t writeIndex = 0;
    double low = 0.0;  // the memory of the low-pass
    // 5th-order Lagrange (S-L7 a, linear up to stage 25b): after writing, the value just
    // written is valid (d = 0)
    Reader read{ring, writeIndex, u.delay};
    std::size_t nextExcitation = 0;
    for (std::int64_t t = 0; t < frames; ++t)
    {
        // without a trajectory: the fixed round trip, bit for bit as up to stage 25b
        Trajectory::Revision st{u.delay, u.a, u.gain, u.c, 1.0};
        if (performance.trajectory != nullptr)
        {
            st = performance.trajectory->status(t);
            read.delay = st.delay;
            for (Node& k : nodes) (void)place(k, st.delay);
        }
        // before writing: the slot `writeIndex` still holds the oldest value
        const double y = readLagrange(ring, writeIndex, st.delay, 1);
        // loss: y_n = g (1 + a) x_n − a y_(n−1)
        low = st.gain * (1.0 + st.a) * y - st.a * low;
        double v = low;
        if (st.c != 0.0)
            for (std::size_t k = 0; k < static_cast<std::size_t>(RoundTrip::kAllPasses); ++k)
            {
                const double out = st.c * v + apIn[k] - st.c * apOut[k];
                apIn[k] = v;
                apOut[k] = out;
                v = out;
            }
        ring[writeIndex] = performance.trajectory != nullptr ? v * st.writeFactor : v;
        // stage 25c: a legato excites the string anew at its step (S-L11 a)
        if (performance.trajectory != nullptr)
            for (const auto& excitations = performance.trajectory->excitations();
                 nextExcitation < excitations.size() && excitations[nextExcitation].frame <= t; ++nextExcitation)
                excite(ring, writeIndex, st.delay, excitations[nextExcitation]);
        // the dampers: both waves at the point give up the same share of their sum (the wave
        // back is in the round trip with inverted sign)
        for (const Node& k : nodes)
        {
            if (k.her >= size || k.forwardOffset >= k.her) continue;
            double& forwardOffset = ring[(writeIndex + size - k.forwardOffset) % size];
            double& her = ring[(writeIndex + size - k.her) % size];
            const double segment = k.share * (forwardOffset - her);
            forwardOffset -= segment;
            her += segment;
        }
        const double tone = pickupPoint(y, read);
        writeIndex = (writeIndex + 1) % size;

        // the string decays by itself; the envelope takes only onset and end (like Classic)
        double h = std::min(1.0, static_cast<double>(t) / rise);
        if (t >= envelope.end)
        {
            const double to = static_cast<double>(t - envelope.end);
            h *= std::exp(-to / envelope.releaseTail) * std::max(0.0, 1.0 - to / static_cast<double>(envelope.out));
        }
        const auto out = static_cast<float>(series.at(tone, h, hz) * level);
        data[static_cast<std::size_t>(2 * t)] = out;
        data[static_cast<std::size_t>(2 * t + 1)] = out;
    }
}

/// An oscillator of the body: a mode of top plate or back plate, or the air in the
/// sound hole — a piston with effective mass and area (Wright 1996,
/// eq. A.20–A.24, for any number of pistons).
struct BodyPiston
{
    double mass = 1.0;      ///< effective mass, kg
    double stiffness = 0.0;     ///< stiffness without the air in the body, N/m
    double damping = 0.0;  ///< R, Ns/m
    double area = 0.0;    ///< effective area, m^2; positive outwards
    bool driven = false;  ///< the force at the bridge acts on it (top plate) — not on the back plate, not on the air
};

/// A piston from the uncoupled values of a mode, as Wright gives them:
/// the frequency with the sound hole closed — the air in the body acts as a spring with
/// alpha A^2 (eq. A.12, A.28) —, the effective mass and area, the Q factor.
BodyPiston pistonFromMode(double hz, double mass, double area, double qFactor, bool driven, double alpha)
{
    const double w = 2.0 * kPi * hz;
    return {mass, mass * w * w - alpha * area * area, mass * w / qFactor, area, driven};
}

/// The body (stage 23d, S-K8 a; Classical S-K10 a): top plate, back plate and air
/// as coupled oscillators after Christensen and Vistisen (1980), as Wright
/// (1996) writes them in eq. A.1 to A.7 and A.20 to A.24 — per piston i
///
///   m_i x_i'' = F_i − k_i x_i − R_i x_i' + A_i P,   P = −(rho c² / V) Σ A_j x_j,
///
/// the air in the sound hole a piston without stiffness of its own. The force F acts
/// at the bridge, on every mode of the top plate (effective masses at the bridge); what is
/// radiated is the change of the volume flow U = Σ A_i x_i' (a point source,
/// Wright eq. 4.17). The values:
/// - *Parlor*: Hess (2013), Tab. 1 — one top plate and the air;
/// - *Classical guitar*: Wright, set TOP26 (p. 138–140): ten modes of the top plate
///   and B(1,1) from Tab. 7.1, air f_h = 133 Hz, Q_h = 30, A_h, V.
/// Computed with the trapezoidal rule — stable, and at 900 Hz hardly shifted
/// at 44.1 kHz. Because all pistons are coupled only through the one pressure P,
/// the step is solved per piston, and P results from one equation.
class Body
{
public:
    Body(BodyKind kind, int rate)
    {
        if (rate <= 0) return;
        if (kind == BodyKind::Parlor)
            setParlor();
        else if (kind == BodyKind::Classical)
            setClassical();
        else
            return;
        m_on = true;
        const double h = 1.0 / rate;
        const double denominatorSum = [&] {
            double sum = 0.0;
            for (State& z : m_pistons)
            {
                const BodyPiston& k = z.piston;
                const double inertia = 4.0 * k.mass / (h * h) + 2.0 * k.damping / h;
                z.g = 1.0 / (inertia + k.stiffness);
                z.previous = inertia - k.stiffness;
                z.v4 = 4.0 * k.mass / h;
                sum += k.area * k.area * z.g;
            }
            return sum;
        }();
        m_denominator = 1.0 + m_alpha * denominatorSum;
        m_h = h;
    }
    [[nodiscard]] bool on() const { return m_on; }
    /// One sample: the force at the bridge in, the radiated sound out.
    [[nodiscard]] double step(double force)
    {
        if (!m_on) return 0.0;
        // the pressure in the body now, and the sound now: the change of the volume flow
        double volumeM3 = 0.0;
        for (const State& z : m_pistons) volumeM3 += z.piston.area * z.x;
        const double pressure = -m_alpha * volumeM3;
        double speedOfSound = 0.0;
        // on to the next sample: the trapezoidal rule takes this force and the one before
        // (the next is still unknown — the body hears the string one sample later)
        double sum = 0.0;
        for (State& z : m_pistons)
        {
            const BodyPiston& k = z.piston;
            const double now = (k.driven ? force : 0.0) + k.area * pressure;
            speedOfSound += k.area * (now - k.stiffness * z.x - k.damping * z.v) / k.mass;
            const double before = (k.driven ? m_before : 0.0) + k.area * pressure;
            z.basis = z.g * (before + z.previous * z.x + z.v4 * z.v) + (k.driven ? z.g * force : 0.0);
            sum += k.area * z.basis;
        }
        const double newPressure = -m_alpha * sum / m_denominator;
        for (State& z : m_pistons)
        {
            const double x = z.basis + z.g * z.piston.area * newPressure;
            z.v = 2.0 * (x - z.x) / m_h - z.v;
            z.x = x;
        }
        m_before = force;
        return speedOfSound;
    }

private:
    struct State
    {
        BodyPiston piston;
        double g = 0.0;       // x_n+1 = basis + g u_n+1
        double previous = 0.0;  // 4m/h² + 2R/h − k
        double v4 = 0.0;      // 4m/h
        double basis = 0.0;
        double x = 0.0;
        double v = 0.0;
    };

    void setParlor()
    {
        // Hess, Tab. 1
        constexpr double c = 343.0;          // speed of sound, m/s
        constexpr double rho = 1.205;        // density of the air, kg/m^3
        constexpr double volumeM3 = 0.01183;  // body, m^3
        m_alpha = rho * c * c / volumeM3;
        // top plate: mass, stiffness, damping, effective area
        m_pistons.push_back({BodyPiston{0.06653, 9.995e4, 8.994, 0.03747, true}});
        // air in the sound hole: mass, damping, area of the sound hole
        m_pistons.push_back({BodyPiston{0.001182, 0.0, 0.03803, 0.008107, false}});
    }

    void setClassical()
    {
        // Wright, p. 138: A_h and V; the air as with the Parlor (Wright does not give rho and c)
        constexpr double c = 343.0;
        constexpr double rho = 1.205;
        constexpr double volumeM3 = 14e-3;     // m^3
        constexpr double soundHole = 5.7e-3;  // m^2
        m_alpha = rho * c * c / volumeM3;
        // Tab. 7.1: frequency (uncoupled), effective mass, effective area, Q factor
        struct Mode
        {
            double hz, mass, area, qFactor;
            bool topPlate;
        };
        constexpr std::array<Mode, 11> top26 = {{
            {185.0, 0.080, 0.0381, 20.0, true},     // T(1,1)
            {215.0, 0.150, 0.0250, 25.0, false},    // B(1,1), the back plate
            {243.9, 0.488, 0.0, 36.0, true},        // T(2,1)
            {435.8, 2.715, -0.1215, 47.0, true},    // T(1,2)
            {506.8, 0.256, -0.0265, 35.0, true},    // T(3,1)
            {612.0, 1.093, 0.0, 22.0, true},        // T(4,1)
            {674.3, 0.490, -0.0576, 28.0, true},    // T(1,3)
            {737.7, 2.049, 0.0, 35.0, true},        // T(2,2)
            {863.6, 0.272, 0.0097, 25.0, true},     // T(1,4)
            {878.6, 0.646, 0.0107, 40.0, true},     // T(5,1)1
            {908.0, 0.437, 0.0017, 40.0, true},     // T(5,1)2
        }};
        for (const Mode& m : top26)
            m_pistons.push_back({pistonFromMode(m.hz, m.mass, m.area, m.qFactor, m.topPlate, m_alpha)});
        // the air: f_h = 133 Hz, Q_h = 30 (Tab. 7.1); from omega_h² = alpha A_h² / m_h (eq. A.14)
        const double wh = 2.0 * kPi * 133.0;
        const double mh = m_alpha * soundHole * soundHole / (wh * wh);
        m_pistons.push_back({BodyPiston{mh, 0.0, mh * wh / 30.0, soundHole, false}});
    }

    bool m_on = false;
    std::vector<State> m_pistons;
    double m_alpha = 0.0;
    double m_denominator = 1.0;
    double m_h = 0.0;
    double m_before = 0.0;
};

/// Compute the round trip, with a body (`atBridge`: the tone is picked up at the bridge —
/// without a pickup). The body is dimensioned so that in the first tenth
/// of a second it is as loud as the string alone (RMS value, the start
/// computed once ahead); Body amount mixes both. `factory()` gives a
/// fresh pickup point per run (with a memory of its own).
template <class Factory, class Excite>
void runWithBody(const Layer& layer, double hz, const Envelope& envelope, int rate, const RoundTrip& u,
                    std::vector<double> ring, std::vector<float>& data, const PlayingStyle& performance, Factory factory,
                    bool atBridge, Excite excite)
{
    const double share = std::clamp(layer.bodyAmount, 0.0, 1.0);
    if (layer.body == BodyKind::None || !atBridge || share <= 0.0)
    {
        runRoundTrips(layer, hz, envelope, rate, u, std::move(ring), data, performance, factory(), excite);
        return;
    }
    std::vector<float> start(static_cast<std::size_t>(2 * std::max(1, rate / 10)), 0.0f);
    Body probe(layer.body, rate);
    auto probePickupPoint = factory();
    double stringSquares = 0.0;
    double bodySquares = 0.0;
    runRoundTrips(layer, hz, envelope, rate, u, ring, start, performance, [&](double y, const auto& read) {
        const double stringIndex = probePickupPoint(y, read);
        const double speedOfSound = probe.step(stringIndex);
        stringSquares += stringIndex * stringIndex;
        bodySquares += speedOfSound * speedOfSound;
        return stringIndex;
    }, excite);
    const double factor = bodySquares > 0.0 ? std::sqrt(stringSquares / bodySquares) : 0.0;
    Body body(layer.body, rate);
    auto pickupPoint = factory();
    runRoundTrips(layer, hz, envelope, rate, u, std::move(ring), data, performance, [&](double y, const auto& read) {
        const double stringIndex = pickupPoint(y, read);
        return (1.0 - share) * stringIndex + share * factor * body.step(stringIndex);
    }, excite);
}

/// The *Extended KS* string (stage 23c; S-K1 b, S-K3 a): the extended
/// Karplus-Strong after Jaffe and Smith (1983). An impulse of white noise — filtered by the
/// hardness of the stroke and combed at the pluck position (the
/// partials with a node there are missing) — runs through the round trip
/// (`designRoundTrip`). The tone is the wave that arrives at the bridge. With
/// *Tapping* (stage 24c) the pluck position lies at the fret and the impulse is soft.
void computeStringKs(const Layer& layer, int height, double hz, const Envelope& envelope, int rate, double thickness,
                   const PlayingStyle& performance, std::vector<float>& data)
{
    const RoundTrip u = designRoundTrip(layer, hz, rate, thickness);
    const double period = rate / hz;
    const std::size_t size = u.size;
    std::vector<double> ring(size, 0.0);

    // --- the impulse: the same fixed sequence per pitch as Classic, filtered by the hardness
    std::uint32_t sequence = 12345u + static_cast<std::uint32_t>(height) * 7919u;
    const double smooth = smoothingFor(layer, hz, rate, performance.tapping);
    std::vector<double> impulse(size, 0.0);
    double one = 0.0;
    double two = 0.0;
    for (double& value : impulse)
    {
        sequence = sequence * 1664525u + 1013904223u;
        const double whiteNoise = static_cast<double>(sequence >> 8) / 8388608.0 - 1.0;
        one = (1.0 - smooth) * whiteNoise + smooth * one;
        two = (1.0 - smooth) * one + smooth * two;
        value = two;
    }
    // combed at the pluck position: (1 - z^-M), M = share times period, counted in the round trip
    const double pluckPosition = performance.tapping ? kPluckPositionMin : std::clamp(layer.pluckPosition, kPluckPositionMin, kPluckPositionMax);
    const auto comb = static_cast<std::size_t>(std::max<long long>(1, std::llround(pluckPosition * period)));
    for (std::size_t i = 0; i < size; ++i) ring[i] = impulse[i] - impulse[(i + size - comb % size) % size];
    normalizeImpulse(ring);
    if (performance.trajectory != nullptr) ring = enlargeRing(ring, performance.trajectory->size());

    // Stage 25c (S-L11 a): a legato excites anew — an impulse like the stroke, combed at the
    // position of the finger (counted from the nut; the comb is the same from both ends), with
    // Pull-off soft like a finger, with Hammer-on hard (set by Claude)
    const auto excite = [&layer, &performance, rate, height](std::vector<double>& r, std::size_t writeIndex, double delay,
                                                         const Trajectory::Excitation& a) {
        const auto length = static_cast<std::size_t>(std::max(2.0, std::floor(delay)));
        std::uint32_t f = 7777u + static_cast<std::uint32_t>(height) * 7919u + static_cast<std::uint32_t>(a.frame);
        const double soft = a.hammer ? 0.0 : smoothingFor(layer, rate / delay, rate, true);
        std::vector<double> fresh(length, 0.0);
        double e1 = 0.0;
        double e2 = 0.0;
        for (double& value : fresh)
        {
            f = f * 1664525u + 1013904223u;
            const double whiteNoise = static_cast<double>(f >> 8) / 8388608.0 - 1.0;
            e1 = (1.0 - soft) * whiteNoise + soft * e1;
            e2 = (1.0 - soft) * e1 + soft * e2;
            value = e2;
        }
        const auto k = static_cast<std::size_t>(std::max<long long>(1, std::llround(a.beta * delay)));
        std::vector<double> combed(length, 0.0);
        for (std::size_t i = 0; i < length; ++i) combed[i] = fresh[i] - fresh[(i + length - k % length) % length];
        normalizeImpulse(combed);
        const std::size_t g = r.size();
        for (std::size_t q = 0; q < length; ++q) r[(writeIndex + g - q) % g] += performance.legatoLevel * combed[q];
    };
    runWithBody(
        layer, hz, envelope, rate, u, std::move(ring), data, performance,
        [] { return [](double y, const auto&) { return y; }; }, true, excite);
}

/// The high-pass of a piezo pickup (S-K5 a): a capacitive source into
/// a resistance, f = 1 / (2 pi R C) — with 1.5 nF and 1 MOhm 106 Hz
/// (Zollner, *Physics of the Electric Guitar* 6.2).
inline constexpr double kPiezoHighPassHz = 106.0;

/// The *Waveguide* string (stage 23d; S-K1 a, S-K5 a, S-U3 a): the string as
/// two waves travelling in opposite directions between bridge and nut. One
/// round trip is computed (`designRoundTrip`) — a wave runs from the bridge to the nut, turns
/// round there with inverted sign and comes back; loss and stiffness sit at
/// the bridge. The displacement at the position x (share of the string from the
/// bridge) is the sum of both waves there: one left the bridge x · L/2
/// ago, the other (2 − x) · L/2 ago and was inverted at the nut.
///
/// - **Stroke:** the string is displaced into a triangle at the pluck position
///   and released (each wave one half); the hardness
///   rounds the peak.
/// - **Pickup point:** without a pickup the wave at the bridge (as acoustic). A
///   magnetic pickup measures the velocity of the string at its
///   position (Single coil: one position; Humbucker: two, 18 mm apart, one
///   half each); a piezo the force at the bridge, through its high-pass. A
///   magnetic pickup is dimensioned so that in the first tenth of a
///   second it is as loud as the string at the bridge (in RMS value), with the peak
///   of the finished tone at `kStringPeakMax` at most (S-K11 a) — the start
///   is computed once ahead for this. *Pickup select* takes one or
///   both (one half each).
/// - **Playing style** (stage 24c): with *Tapping* the peak of the triangle at the fret
///   (at the nut-side end, computed as the equivalent position
///   `kPluckPositionMin`), soft; the dampers act in the round trip (`runRoundTrips`).
void computeStringWg(const Layer& layer, double hz, const Envelope& envelope, int rate, double thickness, double scaleLengthMm,
                   const PlayingStyle& performance, std::vector<float>& data)
{
    const RoundTrip u = designRoundTrip(layer, hz, rate, thickness);
    const double length = u.delay;  // the round trip: twice the string
    const std::size_t size = u.size;

    // --- the stroke: a triangle with its peak at the pluck position, the peak rounded by the hardness
    const double place = performance.tapping ? kPluckPositionMin : std::clamp(layer.pluckPosition, kPluckPositionMin, kPluckPositionMax);
    const auto triangle = [place](double x) { return x <= place ? x / place : (1.0 - x) / (1.0 - place); };
    std::vector<double> ring(size, 0.0);
    for (std::size_t alter = 0; alter < size; ++alter)
    {
        const double k = std::min(static_cast<double>(alter), length);
        // up to half the length the wave towards the nut, after that the one back (inverted at the nut)
        const double value = k <= 0.5 * length ? 0.5 * triangle(2.0 * k / length) : -0.5 * triangle(2.0 - 2.0 * k / length);
        ring[(size - alter) % size] = value;
    }
    if (const double smooth = smoothingFor(layer, hz, rate, performance.tapping); smooth > 0.0)
    {
        // smoothed in a circle: two rounds, so that the start is no different from the end
        double one = 0.0;
        double two = 0.0;
        for (int round = 0; round < 2; ++round)
            for (std::size_t i = 0; i < size; ++i)
            {
                one = (1.0 - smooth) * ring[i] + smooth * one;
                two = (1.0 - smooth) * one + smooth * two;
                if (round == 1) ring[i] = two;
            }
    }
    normalizeImpulse(ring);
    if (performance.trajectory != nullptr) ring = enlargeRing(ring, performance.trajectory->size());

    // Stage 25c (S-L11 a): a legato excites anew — a triangle of the displacement with its peak at the
    // finger, counted from the nut: with Hammer-on hard at the new fret, with Pull-off at the
    // old fret position, soft like a finger (set by Claude)
    const auto excite = [&layer, &performance, rate](std::vector<double>& r, std::size_t writeIndex, double delay,
                                                  const Trajectory::Excitation& a) {
        const double peak = std::clamp(1.0 - a.beta, kPluckPositionMin, 1.0 - kPluckPositionMin);
        const auto shape = [peak](double x) { return x <= peak ? x / peak : (1.0 - x) / (1.0 - peak); };
        const auto length = static_cast<std::size_t>(std::max(2.0, std::floor(delay)));
        std::vector<double> fresh(length, 0.0);
        for (std::size_t alter = 0; alter < length; ++alter)
        {
            const double k = static_cast<double>(alter);
            fresh[alter] = k <= 0.5 * delay ? 0.5 * shape(2.0 * k / delay) : -0.5 * shape(2.0 - 2.0 * k / delay);
        }
        if (!a.hammer)
            if (const double soft = smoothingFor(layer, rate / delay, rate, true); soft > 0.0)
            {
                double e1 = 0.0;
                double e2 = 0.0;
                for (double& value : fresh)
                {
                    e1 = (1.0 - soft) * value + soft * e1;
                    e2 = (1.0 - soft) * e1 + soft * e2;
                    value = e2;
                }
            }
        normalizeImpulse(fresh);
        const std::size_t g = r.size();
        for (std::size_t alter = 0; alter < length; ++alter) r[(writeIndex + g - alter) % g] += performance.legatoLevel * fresh[alter];
    };

    // --- the pickup point
    const double scaleLength = scaleLengthMm > 0.0 ? scaleLengthMm : kScaleLengthDefaultMm;
    struct Position
    {
        double x = 0.0;      ///< share from the bridge
        double before = 0.0;  ///< the displacement in the previous sample
        bool first = true;  ///< no sample yet: the string is at rest when released (velocity 0)
    };
    struct Slot
    {
        PickupKind kind = PickupKind::None;
        std::array<Position, 2> positions{};
        double piezoInputBefore = 0.0;
        double piezoOutputBefore = 0.0;
        double factor = 1.0;  ///< the dimensioning of a magnetic pickup
        // the resonance with cable and load: a second-order low-pass (RBJ), normalized to a0
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
        [[nodiscard]] double resonance(double x)
        {
            const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1;
            x1 = x;
            y2 = y1;
            y1 = y;
            return y;
        }
    };
    const auto slot = [&](const Pickup& a) {
        Slot p;
        p.kind = a.kind;
        const double x = std::clamp(a.mmFromBridge / scaleLength, 0.002, 0.998);
        p.positions[0].x = x;
        p.positions[1].x = std::clamp(x + kHumbuckerDistanceMm / scaleLength, 0.002, 0.998);
        if (const Resonance r = pickupResonance(a.kind, layer.cablePf); r.hz > 0.0)
        {
            const double w = 2.0 * kPi * std::min(r.hz, 0.45 * rate) / rate;
            const double alpha = std::sin(w) / (2.0 * r.qFactor);
            const double a0 = 1.0 + alpha;
            p.b0 = 0.5 * (1.0 - std::cos(w)) / a0;
            p.b1 = (1.0 - std::cos(w)) / a0;
            p.b2 = p.b0;
            p.a1 = -2.0 * std::cos(w) / a0;
            p.a2 = (1.0 - alpha) / a0;
        }
        return p;
    };
    const bool neck = layer.pickupNeck.kind != PickupKind::None;
    const bool bridge = layer.pickupBridge.kind != PickupKind::None;
    const bool takeNeck = neck && (layer.pickupSelection != PickupSelection::Bridge || !bridge);
    const bool takeBridge = bridge && (layer.pickupSelection != PickupSelection::Neck || !neck);
    const double piezo = 1.0 / (1.0 + 2.0 * kPi * kPiezoHighPassHz / rate);

    // a pickup in its place: what it outputs at every sample (`y` the wave at the bridge)
    const auto signal = [&](Slot& p, double y, const auto& read) {
        if (p.kind == PickupKind::Piezo)
        {
            // the force at the bridge, through the high-pass
            const double out = piezo * (p.piezoOutputBefore + y - p.piezoInputBefore);
            p.piezoInputBefore = y;
            p.piezoOutputBefore = out;
            return out;
        }
        // magnetic: the velocity of the string at the position (with two coils one half each)
        const int coils = p.kind == PickupKind::Humbucker ? 2 : 1;
        double sum = 0.0;
        for (int s = 0; s < coils; ++s)
        {
            Position& position = p.positions[static_cast<std::size_t>(s)];
            // the length of the round trip as it currently is (stage 25c: Legato, Slide, Bend)
            const double now = read(position.x * 0.5 * read.delay) - read((2.0 - position.x) * 0.5 * read.delay);
            if (position.first)
            {
                // the string is displaced but at rest — without this the first sample would be a
                // jump by the whole displacement, and the dimensioning would go by it
                position.before = now;
                position.first = false;
            }
            sum += now - position.before;
            position.before = now;
        }
        return p.factor * p.resonance(sum / coils);
    };

    std::array<Slot, 2> slotList = {slot(layer.pickupNeck), slot(layer.pickupBridge)};
    if ((takeNeck && slotList[0].kind != PickupKind::Piezo) || (takeBridge && slotList[1].kind != PickupKind::Piezo))
    {
        // the dimensioning: in the first tenth of a second a magnetic pickup is as loud
        // as the string at the bridge (in RMS value) — for this the start is computed once ahead
        std::vector<float> start(static_cast<std::size_t>(2 * std::max(1, rate / 10)), 0.0f);
        std::array<Slot, 2> probe = slotList;
        std::array<double, 2> squares{};
        std::array<double, 2> peaks{};
        double bridgeSquares = 0.0;
        runRoundTrips(layer, hz, envelope, rate, u, ring, start, performance, [&](double y, const auto& read) {
            bridgeSquares += y * y;
            for (std::size_t k = 0; k < 2; ++k)
                if (probe[k].kind != PickupKind::None)
                {
                    const double s = signal(probe[k], y, read);
                    squares[k] += s * s;
                    peaks[k] = std::max(peaks[k], std::abs(s));
                }
            return y;
        }, excite);
        // as loud as at the bridge (S-K11 a) — the peak may lie above that at the bridge (the
        // velocity raises every partial, a low tone close to the bridge has hundreds), but the
        // finished tone at kStringPeakMax at most
        for (std::size_t k = 0; k < 2; ++k)
            if (slotList[k].kind != PickupKind::None && slotList[k].kind != PickupKind::Piezo && squares[k] > 0.0)
                slotList[k].factor = std::min(std::sqrt(bridgeSquares / squares[k]), kStringPeakMax / kLevel / peaks[k]);
    }

    // per run a fresh pickup point with its own memory of the pickups
    // Stage 28c-2b (SK12 a): the expression directly behind the pickup, like the knob on the
    // instrument — before the chain of the layer (a softer tone distorts less)
    const auto factory = [&] {
        std::optional<ExpressionPath::Reader> expression;
        if (performance.expression != nullptr) expression.emplace(*performance.expression);
        return [&signal, takeNeck, takeBridge, own = slotList, expression, t = performance.expressionFrom](double y,
                                                                                                const auto& read) mutable {
            if (!takeNeck && !takeBridge) return y;  // acoustic: the wave at the bridge
            const double fromNeck = takeNeck ? signal(own[0], y, read) : 0.0;
            const double fromBridge = takeBridge ? signal(own[1], y, read) : 0.0;
            const double out = takeNeck && takeBridge ? 0.5 * (fromNeck + fromBridge) : fromNeck + fromBridge;
            return expression ? out * expression->level(t++) : out;
        };
    };
    runWithBody(layer, hz, envelope, rate, u, std::move(ring), data, performance, factory, !takeNeck && !takeBridge, excite);
}

/// The white noise (stage 11d): uniformly distributed, from a fixed counter —
/// the same as in the kit (`whiteNoise` in `make_kit.py`) and the same
/// sequence for every note: the same tone yields the same values. It has no
/// pitch; the note (with Transpose) moves only the filter that follows it.
/// Two white noise layers of an instrument carry the same sequence.
void computeWhiteNoise(const Layer& layer, double hz, const Envelope& envelope, int rate, std::vector<float>& data,
                    const HandPath* hand = nullptr)
{
    const auto frames = static_cast<std::int64_t>(data.size() / 2);
    FilterChain series(layer, rate);
    const double level = kLevel * layer.loudness;
    std::uint32_t sequence = 22222u;
    for (std::int64_t t = 0; t < frames; ++t)
    {
        const double h = envelope.at(t);
        sequence = sequence * 1664525u + 1013904223u;
        const double value = static_cast<double>(sequence >> 8) / 8388608.0 - 1.0;
        const double soundingHz = hand != nullptr ? hz * hand->ratio(t) : hz;  // the filter follows
        const auto out = static_cast<float>(series.at(value, h, soundingHz) * level);
        data[static_cast<std::size_t>(2 * t)] = out;
        data[static_cast<std::size_t>(2 * t + 1)] = out;
    }
}

/// The longest crossfade of a sustain loop at its seam.
constexpr double kSeamMs = 10.0;

/// A recording, played faster or slower per note (stage 11a):
/// the distance to the fundamental determines the speed, between the samples
/// it is read linearly. As long as the note lasts, the
/// sustain loop repeats — briefly crossfaded at its seam; after that the
/// recording runs on to its end. If nothing is remembered for `layer.sample`,
/// the layer stays silent. The two sides of the recording stay separate.
/// The recording plays as loud as it is — without the headroom a
/// computed oscillation gets (`kLevel`): at the note of its fundamental
/// it sounds like the file (since stage 11c; half as loud before).
void computeSample(const Layer& layer, int height, double hz, const Envelope& envelope, int rate, std::vector<float>& data,
                  const HandPath* hand = nullptr)
{
    const std::shared_ptr<const SampleData> source = sampleData(layer.sample);
    if (source == nullptr || source->rate <= 0 || source->sound.frames() < 2) return;
    const std::vector<float>& raw = source->sound.data;
    const auto length = static_cast<double>(source->sound.frames());
    const auto frames = static_cast<std::int64_t>(data.size() / 2);
    const double perMs = source->rate / 1000.0;

    const double distance = (height - std::clamp(layer.rootNote, 0, 127)) / 12.0 -
                           std::clamp(layer.fineCent, -100.0, 100.0) / 1200.0;
    const double step = std::exp2(distance) * source->rate / rate;
    double place = std::clamp(layer.sampleStartMs * perMs, 0.0, length - 1.0);

    const double from = std::clamp(layer.loopFromMs * perMs, 0.0, length - 1.0);
    const double to = std::clamp(layer.loopToMs * perMs, 0.0, length - 1.0);
    const bool loop = layer.loop && to - from >= 2.0;
    const double seam = loop ? std::min({kSeamMs * perMs, (to - from) / 4.0, from}) : 0.0;

    const auto read = [&raw, length](double p, std::size_t side) {
        if (p < 0.0 || p >= length - 1.0) return 0.0;
        const auto i = static_cast<std::size_t>(p);
        const double rest = p - static_cast<double>(i);
        const double a = raw[2 * i + side];
        const double b = raw[2 * i + 2 + side];
        return a + (b - a) * rest;
    };

    std::array<FilterChain, 2> series = {FilterChain(layer, rate), FilterChain(layer, rate)};  // one per side: every filter has its
                                                                                               // memory  // one per side
    const double level = layer.loudness;
    // Pitch sweep (N2 a): the recording runs faster (or slower) at the start and reaches
    // its speed — the sustain loop accounts for every step
    const TonePath path(layer, rate);

    for (std::int64_t t = 0; t < frames; ++t)
    {
        if (place >= length - 1.0) break;  // the recording is over: the rest stays silent
        const double h = envelope.at(t);
        const double follows = hand != nullptr ? hand->ratio(t) : 1.0;
        const double soundingHz = hand != nullptr ? hz * follows : hz;
        const bool held = loop && t < envelope.end;
        // at the seam: what is about to start again is already added
        const double fade = held && seam > 0.0 && place > to - seam ? (place - (to - seam)) / seam : 0.0;
        for (std::size_t side = 0; side < 2; ++side)
        {
            double value = read(place, side);
            if (fade > 0.0) value = value * (1.0 - fade) + read(place - (to - from), side) * fade;
            data[static_cast<std::size_t>(2 * t) + side] = static_cast<float>(series[side].at(value, h, soundingHz) * level);
        }
        if (hand != nullptr)
            place += step * path.at(t) * follows;
        else
            place += step * path.at(t);
        if (held && place >= to) place -= to - from;
    }
}

/// The shape (stage 19c, Shape_Konzept §5): the pen travels round the contour at the pitch
/// of the note, the tone is its movement. The series itself is computed per
/// sample — Harmonics may change with the envelope from
/// value to value without anything jumping (Z4 a). Voices, detune,
/// vibrato and Pitch sweep as in `computeOscillation`.
void computeShape(const Layer& layer, double hz, const Envelope& envelope, int rate, std::vector<float>& data,
                const HandPath* hand = nullptr)
{
    const std::shared_ptr<const shape::ToneShape> shape = shape::toneShapeFor(layer.shape, layer.shapeContour);
    if (shape == nullptr || shape->empty()) return;  // no shape: the layer is silent
    const auto frames = static_cast<std::int64_t>(data.size() / 2);
    const TonePath path(layer, rate);
    // The band limit per note: no partial above 0.45 of the sample rate. Vibrato and detune
    // raise the tone slightly, a falling note starts higher (as with the other oscillations).
    const double handHighest = hand != nullptr ? hand->highest() : 1.0;
    const double highest = std::max(1.0, 0.45 * rate / (hz * 1.06 * path.highest() * handHighest));
    const int voices = std::clamp(layer.voices, 1, 3);
    std::array<double, 3> ratio = {1.0, 1.0, 1.0};
    std::array<double, 3> phase = {0.0, 0.33, 0.67};  // fixed: the same tone yields the same values
    if (voices == 2) ratio = {std::exp2(-layer.detuneCent / 1200.0), std::exp2(layer.detuneCent / 1200.0), 1.0};
    if (voices == 3) ratio = {1.0, std::exp2(-layer.detuneCent / 1200.0), std::exp2(layer.detuneCent / 1200.0)};
    const double perVoice = 1.0 / std::sqrt(static_cast<double>(voices));

    const double onset = std::max(1.0, layer.vibratoOnsetMs * rate / 1000.0);
    // if the Vibrato lane leads (stage 28c-1b), that of the layer is silent
    const bool vibrato = layer.vibratoHz > 0.0 && layer.vibratoCent > 0.0 && (hand == nullptr || !hand->drivesVibrato());
    const auto inRange = [](double value, double from, double to, double fallback) {
        return std::isfinite(value) ? std::clamp(value, from, to) : fallback;
    };
    const double harmonics = inRange(layer.harmonics, 1.0, kShapeHarmonicsMax, 1.0);
    const double withEnvelope = inRange(layer.harmonicsEnvelope, -kShapeEnvelopeMax, kShapeEnvelopeMax, 0.0);
    // Angle: z' = e^(−i·θ)·z; Start: a different start in the round trip; Reverse: the other way round
    const shape::Point rotate = std::polar(1.0, -inRange(layer.angleDegrees, 0.0, 360.0, 0.0) * kPi / 180.0);
    const double start = inRange(layer.shapeStartPercent, 0.0, 100.0, 0.0) / 100.0;
    const double direction = layer.backward ? -1.0 : 1.0;
    std::array<FilterChain, 2> series = {FilterChain(layer, rate), FilterChain(layer, rate)};  // one per side: every filter has its memory
    const double level = kLevel * layer.loudness;

    for (std::int64_t t = 0; t < frames; ++t)
    {
        const double h = envelope.at(t);
        const double soundingHz = hand != nullptr ? hz * hand->ratio(t) : hz;
        double step = soundingHz / rate * path.at(t);
        if (vibrato)
        {
            const double depth = layer.vibratoCent * std::min(1.0, static_cast<double>(t) / onset);
            step *= std::exp2(depth * std::sin(2.0 * kPi * layer.vibratoHz * static_cast<double>(t) / rate) / 1200.0);
        }
        const double partials = std::clamp(harmonics + withEnvelope * h, 1.0, kShapeHarmonicsMax);
        shape::Point z{0.0, 0.0};
        for (int s = 0; s < voices; ++s)
        {
            double& p = phase[static_cast<std::size_t>(s)];
            z += shape::toneValue(*shape, start + direction * p, partials, highest / ratio[static_cast<std::size_t>(s)]);
            p += step * ratio[static_cast<std::size_t>(s)];
            p -= std::floor(p);
        }
        z *= perVoice;
        z *= rotate;
        const auto left = static_cast<float>(series[0].at(z.real(), h, soundingHz) * level);
        data[static_cast<std::size_t>(2 * t)] = left;
        data[static_cast<std::size_t>(2 * t + 1)] =
            layer.stereoXY ? static_cast<float>(series[1].at(z.imag(), h, soundingHz) * level) : left;
    }
}

}  // namespace

// =============================================================================
// The `.lvinst` file
// =============================================================================

namespace
{

const QString kFormat = QStringLiteral("lumiviz-instrument");

struct WaveName
{
    Oscillation oscillation;
    const char* name;
};
constexpr std::array<WaveName, 8> kWaves = {{{Oscillation::Sine, "sine"},
                                                {Oscillation::Triangle, "triangle"},
                                                {Oscillation::Sawtooth, "saw"},
                                                {Oscillation::Square, "square"},
                                                {Oscillation::String, "string"},
                                                {Oscillation::Sample, "sample"},
                                                {Oscillation::WhiteNoise, "noise"},
                                                {Oscillation::Shape, "shape"}}};

double inLimits(double value, double from, double to, double fallback)
{
    return std::isfinite(value) ? std::clamp(value, from, to) : fallback;
}

/// Atomic (stage 29a): tones are computed in the background, every thread reads the revision.
std::atomic<std::uint64_t>& version()
{
    static std::atomic<std::uint64_t> one{0};
    return one;
}

}  // namespace

namespace
{

const QString kEffectBlockFilter = QStringLiteral("filter");
const QString kEffectBlockDrive = QStringLiteral("drive");
const QString kEffectBlockEnvelope = QStringLiteral("envelope");

/// An effect block of the chain as an entry of `path`.
struct EffectBlockToJson
{
    QJsonObject operator()(const LayerFilter& filter) const
    {
        QJsonObject b;
        b[QStringLiteral("type")] = kEffectBlockFilter;
        b[QStringLiteral("filterType")] = filterKindName(filter.kind);
        b[QStringLiteral("cutoff")] = filter.partial;
        b[QStringLiteral("envelope")] = filter.envelope;
        b[QStringLiteral("resonance")] = filter.resonance;
        return b;
    }
    QJsonObject operator()(const LayerDrive& drive) const
    {
        QJsonObject b;
        b[QStringLiteral("type")] = kEffectBlockDrive;
        b[QStringLiteral("amount")] = drive.value;
        return b;
    }
    QJsonObject operator()(const LayerEnvelope&) const
    {
        QJsonObject b;
        b[QStringLiteral("type")] = kEffectBlockEnvelope;
        return b;
    }
};

/// Clamp the values of an effect block to their limits.
struct SanitizeEffectBlock
{
    void operator()(LayerFilter& filter) const
    {
        if (filter.kind < FilterKind::LowPass || filter.kind > FilterKind::Bandpass) filter.kind = FilterKind::LowPass;
        filter.partial = inLimits(filter.partial, 0.0, 64.0, 0.0);
        filter.envelope = inLimits(filter.envelope, 0.0, 64.0, 0.0);
        filter.resonance = inLimits(filter.resonance, 0.0, 1.0, 0.0);
    }
    void operator()(LayerDrive& drive) const { drive.value = inLimits(drive.value, 0.0, 1.0, 0.0); }
    void operator()(LayerEnvelope&) const {}
};

QJsonObject layerToJson(const Layer& layer)
{
    QJsonObject o;
    o[QStringLiteral("name")] = layer.name;
    o[QStringLiteral("on")] = layer.on;
    o[QStringLiteral("transpose")] = layer.offsetSemitones;
    o[QStringLiteral("startOffset")] = layer.onsetMs;
    // stage 25c-4 (S-L12 a): always, except on the string, which follows anyway
    if (!isStringLayer(layer))
        o[QStringLiteral("inALegato")] = layer.followsString ? QStringLiteral("followString") : QStringLiteral("ownNote");
    for (const WaveName& waveform : kWaves)
        if (waveform.oscillation == layer.oscillation) o[QStringLiteral("waveform")] = QLatin1String(waveform.name);
    QJsonArray overtones;
    for (const double share : layer.overtones) overtones.append(share);
    o[QStringLiteral("harmonics")] = overtones;
    o[QStringLiteral("voices")] = layer.voices;
    o[QStringLiteral("detune")] = layer.detuneCent;
    o[QStringLiteral("attack")] = layer.attackMs;
    o[QStringLiteral("decay")] = layer.decayMs;
    o[QStringLiteral("sustain")] = layer.hold;
    o[QStringLiteral("release")] = layer.releaseMs;
    o[QStringLiteral("vibratoRate")] = layer.vibratoHz;
    o[QStringLiteral("vibratoDepth")] = layer.vibratoCent;
    o[QStringLiteral("vibratoDelay")] = layer.vibratoOnsetMs;
    o[QStringLiteral("pitchRange")] = layer.pitchRangeHt;  // since version 14, always
    o[QStringLiteral("damping")] = layer.stringDamping;
    o[QStringLiteral("level")] = layer.loudness;
    o[QStringLiteral("pan")] = layer.pan;  // since version 8
    // since version 5 (Pitch sweep): semitones beside the note, and the time of the path
    o[QStringLiteral("pitchStart")] = layer.pitchStartHt;
    o[QStringLiteral("pitchTime")] = layer.pitchTimeMs;
    // since version 7: the path of the tone as a chain, from front to back
    QJsonArray series;
    for (const LayerEffectBlock& effectBlock : layer.series) series.append(std::visit(EffectBlockToJson{}, effectBlock));
    o[QStringLiteral("path")] = series;
    if (layer.oscillation == Oscillation::Sample)
    {
        // since version 4; only a sample layer carries them
        o[QStringLiteral("sample")] = layer.sample;
        o[QStringLiteral("rootNote")] = layer.rootNote;
        o[QStringLiteral("fineTune")] = layer.fineCent;
        o[QStringLiteral("sampleStart")] = layer.sampleStartMs;
        o[QStringLiteral("sustainLoop")] = layer.loop;
        o[QStringLiteral("loopFrom")] = layer.loopFromMs;
        o[QStringLiteral("loopTo")] = layer.loopToMs;
    }
    if (layer.oscillation == Oscillation::Shape)
    {
        // since version 9; only a shape layer carries them
        o[QStringLiteral("shape")] = layer.shape;
        o[QStringLiteral("shapeContour")] = layer.shapeContour;
        o[QStringLiteral("shapeHarmonics")] = layer.harmonics;
        o[QStringLiteral("shapeHarmonicsEnvelope")] = layer.harmonicsEnvelope;
        o[QStringLiteral("shapeAngle")] = layer.angleDegrees;
        o[QStringLiteral("shapeStart")] = layer.shapeStartPercent;
        o[QStringLiteral("shapeStereoXY")] = layer.stereoXY;
        o[QStringLiteral("shapeReverse")] = layer.backward;
    }
    if (isStringLayer(layer))
    {
        // since version 10 (stage 23c); a Classic string does not carry them — it stays as it was
        const bool waveguide = layer.stringModel == StringModel::Waveguide;
        o[QStringLiteral("stringModel")] = waveguide ? QStringLiteral("waveguide") : QStringLiteral("extendedKS");
        o[QStringLiteral("excitation")] = QStringLiteral("pluck");  // since version 16 (HA2 a), always
        if (waveguide)
        {
            // stage 23d: the pickups, only on the Waveguide
            const auto pickup = [](const Pickup& a) {
                return QJsonObject{{QStringLiteral("type"), pickupKindName(a.kind)},
                                   {QStringLiteral("position"), a.mmFromBridge}};
            };
            o[QStringLiteral("pickupNeck")] = pickup(layer.pickupNeck);
            o[QStringLiteral("pickupBridge")] = pickup(layer.pickupBridge);
            o[QStringLiteral("cable")] = layer.cablePf;
            o[QStringLiteral("pickupSelect")] = layer.pickupSelection == PickupSelection::Neck   ? QStringLiteral("neck")
                                                : layer.pickupSelection == PickupSelection::Bridge ? QStringLiteral("bridge")
                                                                                             : QStringLiteral("both");
        }
        o[QStringLiteral("pluckPosition")] = layer.pluckPosition;
        o[QStringLiteral("pluck")] = layer.pluckHardness;
        o[QStringLiteral("ringTime")] = layer.ringSeconds;
        o[QStringLiteral("highDamping")] = layer.highDamping;
        o[QStringLiteral("stiffness")] = layer.stiffness;
        o[QStringLiteral("stringVariation")] = layer.stringVariation;
        o[QStringLiteral("body")] = layer.body == BodyKind::Parlor    ? QStringLiteral("parlor")
                                    : layer.body == BodyKind::Classical ? QStringLiteral("classical")
                                                                           : QStringLiteral("none");
        o[QStringLiteral("bodyAmount")] = layer.bodyAmount;
        // since version 11 (stage 24a): the articulations
        o[QStringLiteral("playing")] = QJsonObject{{QStringLiteral("upLevel"), layer.upstrokeLevel},
                                                   {QStringLiteral("mute"), layer.handDamping},
                                                   {QStringLiteral("tapLevel"), layer.tappingLevel},
                                                   {QStringLiteral("touch"), layer.nodePressure},
                                                   // since version 12 (S-L10 a, S-L11 a)
                                                   {QStringLiteral("slideTime"), layer.glideMsPerSemitone},
                                                   {QStringLiteral("legatoLevel"), layer.legatoLevel}};
    }
    if (isCoreLayer(layer))
    {
        // since version 21 (stage 34d, IK2-4 a, FU1 a): the core, its values according to the table and the body, always
        o[QStringLiteral("core")] = layer.coreName;
        if (const core_models::CoreType* type = core_models::cores().type(layer.coreName.toStdString()))
        {
            o[QStringLiteral("coreParams")] = valuesToJson(type->table, layer.coreValues);
            // since version 23 (QM1 a): the sources per value without a curve, always
            o[QStringLiteral("coreSources")] = sourcesToJson(type->table, layer.coreValues);
        }
        o[QStringLiteral("body")] = layer.bodyRef;
        // since version 26 (36-9d, BO40 a): the further bodies of a section, always for a core with values per body
        if (const core_models::CoreType* type = core_models::cores().type(layer.coreName.toStdString()); type != nullptr && !type->perBody.empty())
        {
            QJsonArray others;
            for (const LayerBody& b : layer.otherBodies)
                others.append(QJsonObject{{QStringLiteral("body"), b.bodyRef}, {QStringLiteral("coreParams"), valuesToJson(perBodyTable(*type), b.values)}});
            o[QStringLiteral("otherBodies")] = others;
        }
    }
    // the own color (F1 a, stage 20d); without it the derived one
    if (!layer.color.isEmpty()) o[QStringLiteral("color")] = layer.color;
    return o;
}

/// Read a layer: from an entry of `layers` — or from the root
/// of a version 1 file, which carries the same fields flat. Whatever is wrong with a
/// core layer goes to `errorText` (34d).
Layer layerFromJson(const QJsonObject& root, std::vector<std::string>* errorText)
{
    const Layer defaultValue;
    Layer fresh;
    fresh.name = root.value(QStringLiteral("name")).toString();
    fresh.on = root.value(QStringLiteral("on")).toBool(true);
    fresh.offsetSemitones = std::clamp(root.value(QStringLiteral("transpose")).toInt(0), -24, 24);
    const QString waveName = root.value(QStringLiteral("waveform")).toString();
    for (const WaveName& waveform : kWaves)
        if (waveName == QLatin1String(waveform.name)) fresh.oscillation = waveform.oscillation;
    for (const QJsonValue& share : root.value(QStringLiteral("harmonics")).toArray())
    {
        if (fresh.overtones.size() >= static_cast<std::size_t>(kOvertonesMax)) break;
        fresh.overtones.push_back(inLimits(share.toDouble(), -1.0, 1.0, 0.0));
    }
    const auto number = [&root](const char* key, double fallback, double from, double to) {
        return inLimits(root.value(QLatin1String(key)).toDouble(fallback), from, to, fallback);
    };
    fresh.voices = std::clamp(root.value(QStringLiteral("voices")).toInt(defaultValue.voices), 1, 3);
    fresh.detuneCent = number("detune", defaultValue.detuneCent, 0.0, 100.0);
    fresh.attackMs = number("attack", defaultValue.attackMs, 0.0, 5000.0);
    fresh.decayMs = number("decay", defaultValue.decayMs, 0.0, 10000.0);
    fresh.hold = number("sustain", defaultValue.hold, 0.0, 1.0);
    fresh.releaseMs = number("release", defaultValue.releaseMs, 0.0, 5000.0);
    fresh.vibratoHz = number("vibratoRate", defaultValue.vibratoHz, 0.0, 20.0);
    fresh.vibratoCent = number("vibratoDepth", defaultValue.vibratoCent, 0.0, 100.0);
    fresh.vibratoOnsetMs = number("vibratoDelay", defaultValue.vibratoOnsetMs, 0.0, 5000.0);
    fresh.pitchRangeHt = number("pitchRange", defaultValue.pitchRangeHt, 0.0, kPitchRangeMax);  // since version 14
    fresh.stringDamping = number("damping", defaultValue.stringDamping, 0.9, 0.9999);
    fresh.loudness = number("level", defaultValue.loudness, 0.0, 1.0);
    fresh.pan = number("pan", defaultValue.pan, -1.0, 1.0);  // since version 8; if it is missing, the layer is in the
                                                             // center
    fresh.onsetMs = number("startOffset", defaultValue.onsetMs, 0.0, 1000.0);
    // stage 25c-4 (S-L12 a); if missing or unknown: Own note
    fresh.followsString = root.value(QStringLiteral("inALegato")).toString() == QLatin1String("followString");
    // since version 4; missing in an older file and on other layers
    const double longestMs = kSoundMaxSeconds * 1000.0;
    fresh.sample = root.value(QStringLiteral("sample")).toString();
    fresh.rootNote = std::clamp(root.value(QStringLiteral("rootNote")).toInt(defaultValue.rootNote), 0, 127);
    fresh.fineCent = number("fineTune", defaultValue.fineCent, -100.0, 100.0);
    fresh.sampleStartMs = number("sampleStart", defaultValue.sampleStartMs, 0.0, longestMs);
    fresh.loop = root.value(QStringLiteral("sustainLoop")).toBool(false);
    fresh.loopFromMs = number("loopFrom", defaultValue.loopFromMs, 0.0, longestMs);
    fresh.loopToMs = number("loopTo", defaultValue.loopToMs, 0.0, longestMs);
    // since version 5; missing in an older file — then no Pitch sweep
    fresh.pitchStartHt = number("pitchStart", defaultValue.pitchStartHt, kPitchStartMin, kPitchStartMax);
    fresh.pitchTimeMs = number("pitchTime", defaultValue.pitchTimeMs, 0.0, kPitchTimeMaxMs);
    // since version 9; missing in an older file and on other layers
    fresh.shape = root.value(QStringLiteral("shape")).toString();
    fresh.shapeContour = std::max(0, root.value(QStringLiteral("shapeContour")).toInt(defaultValue.shapeContour));
    fresh.harmonics = number("shapeHarmonics", defaultValue.harmonics, 1.0, kShapeHarmonicsMax);
    fresh.harmonicsEnvelope = number("shapeHarmonicsEnvelope", defaultValue.harmonicsEnvelope, -kShapeEnvelopeMax, kShapeEnvelopeMax);
    fresh.angleDegrees = number("shapeAngle", defaultValue.angleDegrees, 0.0, 360.0);
    fresh.shapeStartPercent = number("shapeStart", defaultValue.shapeStartPercent, 0.0, 100.0);
    fresh.stereoXY = root.value(QStringLiteral("shapeStereoXY")).toBool(false);
    fresh.backward = root.value(QStringLiteral("shapeReverse")).toBool(false);
    // since version 10 (stage 23c); if `stringModel` is missing or unknown: Classic
    const QString model = root.value(QStringLiteral("stringModel")).toString();
    // `modal` (version 16–20) has been the core `hammerString` since version 21 and is no longer read (Classic)
    fresh.stringModel = model == QLatin1String("extendedKS")  ? StringModel::ExtendedKs
                       : model == QLatin1String("waveguide") ? StringModel::Waveguide
                                                              : StringModel::Classic;
    // since version 21 (stage 34d, IK2-4 a, FU1 a): a core layer — the core, its values according to the table, the body
    fresh.coreName = root.value(QStringLiteral("core")).toString();
    if (!fresh.coreName.isEmpty())
    {
        if (const core_models::CoreType* type = core_models::cores().type(fresh.coreName.toStdString()))
        {
            fresh.coreValues = valuesFromJson(type->table, root.value(QStringLiteral("coreParams")).toObject());
            // since version 23 (QM1 a); if missing, `sanitizeValues` sets those of the table
            sourcesFromJson(type->table, root.value(QStringLiteral("coreSources")).toObject(), fresh.coreValues);
        }
        fresh.bodyRef = root.value(QStringLiteral("body")).toString();
        // since version 26 (36-9d, BO40 a); missing in an older file
        if (const core_models::CoreType* type = core_models::cores().type(fresh.coreName.toStdString()))
            for (const QJsonValue& entry : root.value(QStringLiteral("otherBodies")).toArray())
            {
                const QJsonObject b = entry.toObject();
                fresh.otherBodies.push_back(
                    {b.value(QStringLiteral("body")).toString(), valuesFromJson(perBodyTable(*type), b.value(QStringLiteral("coreParams")).toObject())});
            }
    }
    // stage 23d: the pickups; if missing, the defaults apply
    const auto pickup = [&](const char* key, const Pickup& defaultPickup) {
        const QJsonObject o = root.value(QLatin1String(key)).toObject();
        Pickup a;
        a.kind = pickupKindFromName(o.value(QStringLiteral("type")).toString());
        a.mmFromBridge = inLimits(o.value(QStringLiteral("position")).toDouble(defaultPickup.mmFromBridge), 0.0,
                                kScaleLengthMaxMm, defaultPickup.mmFromBridge);
        return a;
    };
    fresh.pickupNeck = pickup("pickupNeck", defaultValue.pickupNeck);
    fresh.pickupBridge = pickup("pickupBridge", defaultValue.pickupBridge);
    fresh.cablePf = number("cable", defaultValue.cablePf, kCableMinPf, kCableMaxPf);
    // a body this program does not know: none
    const QString body = root.value(QStringLiteral("body")).toString();
    fresh.body = body == QLatin1String("parlor")      ? BodyKind::Parlor
                 : body == QLatin1String("classical") ? BodyKind::Classical
                                                        : BodyKind::None;
    fresh.bodyAmount = number("bodyAmount", defaultValue.bodyAmount, 0.0, 1.0);
    const QString choice = root.value(QStringLiteral("pickupSelect")).toString();
    fresh.pickupSelection = choice == QLatin1String("neck")     ? PickupSelection::Neck
                       : choice == QLatin1String("bridge") ? PickupSelection::Bridge
                                                         : PickupSelection::Both;
    fresh.pluckPosition = number("pluckPosition", defaultValue.pluckPosition, kPluckPositionMin, kPluckPositionMax);
    fresh.pluckHardness = number("pluck", defaultValue.pluckHardness, 0.0, 1.0);
    fresh.ringSeconds = number("ringTime", defaultValue.ringSeconds, kRingSecondsMin, kRingSecondsMax);
    fresh.highDamping = number("highDamping", defaultValue.highDamping, 0.0, 1.0);
    fresh.stiffness = number("stiffness", defaultValue.stiffness, 0.0, 1.0);
    fresh.stringVariation = number("stringVariation", defaultValue.stringVariation, 0.0, 1.0);
    // since version 11 (stage 24a); if missing, the defaults apply
    const QJsonObject performance = root.value(QStringLiteral("playing")).toObject();
    const auto performanceNumber = [&performance](const char* key, double fallback) {
        return inLimits(performance.value(QLatin1String(key)).toDouble(fallback), 0.0, 1.0, fallback);
    };
    fresh.upstrokeLevel = performanceNumber("upLevel", defaultValue.upstrokeLevel);
    fresh.handDamping = performanceNumber("mute", defaultValue.handDamping);
    fresh.tappingLevel = performanceNumber("tapLevel", defaultValue.tappingLevel);
    fresh.nodePressure = performanceNumber("touch", defaultValue.nodePressure);
    // since version 12 (S-L10 a, S-L11 a)
    fresh.glideMsPerSemitone = inLimits(performance.value(QLatin1String("slideTime")).toDouble(defaultValue.glideMsPerSemitone), kGlideMsMin,
                                     kGlideMsMax, defaultValue.glideMsPerSemitone);
    fresh.legatoLevel = performanceNumber("legatoLevel", defaultValue.legatoLevel);
    // the own color (stage 20d); if missing or not a color, the derived one applies
    if (const QColor color(root.value(QStringLiteral("color")).toString()); color.isValid())
        fresh.color = color.name(QColor::HexRgb);
    fresh.series.clear();
    if (const QJsonValue series = root.value(QStringLiteral("path")); series.isArray())
    {
        // since version 7: the chain is in the file. An effect block this program
        // does not know is dropped.
        for (const QJsonValue& entry : series.toArray())
        {
            const QJsonObject b = entry.toObject();
            const QString kind = b.value(QStringLiteral("type")).toString();
            if (kind == kEffectBlockFilter)
            {
                LayerFilter filter;
                filter.kind = filterKindFrom(b.value(QStringLiteral("filterType")).toString());
                filter.partial = b.value(QStringLiteral("cutoff")).toDouble(filter.partial);
                filter.envelope = b.value(QStringLiteral("envelope")).toDouble(filter.envelope);
                filter.resonance = b.value(QStringLiteral("resonance")).toDouble(filter.resonance);
                fresh.series.emplace_back(filter);
            }
            else if (kind == kEffectBlockDrive)
                fresh.series.emplace_back(LayerDrive{b.value(QStringLiteral("amount")).toDouble(0.0)});
            else if (kind == kEffectBlockEnvelope)
                fresh.series.emplace_back(LayerEnvelope{});
        }
    }
    else
    {
        // up to version 6: flat fields, computed in the fixed order Filter, Drive, Envelope. A filter
        // with Cutoff 0 and a Drive with 0 did nothing — they do not become an effect block (K2 a).
        // `filterType` and `filterResonance` exist since version 6; if the kind is missing or
        // unknown, the low-pass applies.
        LayerFilter filter;
        filter.partial = root.value(QStringLiteral("filterCutoff")).toDouble(0.0);
        filter.envelope = root.value(QStringLiteral("filterEnvelope")).toDouble(0.0);
        filter.kind = filterKindFrom(root.value(QStringLiteral("filterType")).toString());
        filter.resonance = root.value(QStringLiteral("filterResonance")).toDouble(0.0);
        if (std::isfinite(filter.partial) && filter.partial > 0.0) fresh.series.emplace_back(filter);
        const double drive = root.value(QStringLiteral("drive")).toDouble(0.0);
        if (std::isfinite(drive) && drive > 0.0) fresh.series.emplace_back(LayerDrive{drive});
        fresh.series.emplace_back(LayerEnvelope{});
    }
    sanitizeChain(fresh.series);
    sanitizeLayer(fresh, errorText);
    return fresh;
}

}  // namespace

void sanitizeLayer(Layer& layer, std::vector<std::string>* errorText)
{
    if (layer.stringModel < StringModel::Classic || layer.stringModel > StringModel::Waveguide)
        layer.stringModel = StringModel::Classic;
    if (!isCoreLayer(layer)) return;
    layer.bodyRef = layer.bodyRef.trimmed();
    const core_models::CoreType* type = core_models::cores().type(layer.coreName.toStdString());
    if (type == nullptr)
    {
        if (errorText != nullptr) errorText->push_back("unknown core: " + layer.coreName.toStdString());
        return;
    }
    // the values according to the table (IK2-4 a): limits, order; what is missing or does not fit is reported, not replaced
    const std::vector<std::string> f = core_models::sanitizeValues(type->table, layer.coreValues);
    if (errorText != nullptr) errorText->insert(errorText->end(), f.begin(), f.end());
    // 36-9d: the further bodies — each with its own values, which fit together with those of the layer
    if (type->perBody.empty()) layer.otherBodies.clear();
    if (layer.otherBodies.size() > static_cast<std::size_t>(kOtherBodiesMax)) layer.otherBodies.resize(static_cast<std::size_t>(kOtherBodiesMax));
    for (std::size_t i = 0; i < layer.otherBodies.size(); ++i)
    {
        LayerBody& b = layer.otherBodies[i];
        b.bodyRef = b.bodyRef.trimmed();
        std::vector<std::string> wrong;
        for (const std::string& name : type->perBody)
            if (b.values.find(name) == nullptr) wrong.push_back("missing value: " + name);
        for (const auto& [name, value] : b.values.fields)
            if (std::find(type->perBody.begin(), type->perBody.end(), name) == type->perBody.end()) wrong.push_back("not a value per body: " + name);
        core_models::Values whole = core_models::withBody(*type, layer.coreValues, b.values);
        if (wrong.empty() && f.empty()) wrong = core_models::sanitizeValues(type->table, whole);
        if (wrong.empty()) b.values = core_models::perBodyOf(*type, whole);
        if (errorText != nullptr)
            for (const std::string& w : wrong) errorText->push_back("body " + std::to_string(i + 2) + ": " + w);
    }
}

std::vector<QString> bodiesOf(const Layer& layer)
{
    if (!isCoreLayer(layer) || layer.bodyRef.isEmpty()) return {};
    std::vector<QString> bodies{layer.bodyRef};
    for (const LayerBody& b : layer.otherBodies) bodies.push_back(b.bodyRef);
    return bodies;
}

core_models::Values valuesAtBody(const Layer& layer, std::size_t body)
{
    const core_models::CoreType* type = isCoreLayer(layer) ? core_models::cores().type(layer.coreName.toStdString()) : nullptr;
    if (type == nullptr || body == 0 || body > layer.otherBodies.size()) return layer.coreValues;
    return core_models::withBody(*type, layer.coreValues, layer.otherBodies[body - 1].values);
}

int playersOf(const Layer& layer)
{
    const core_models::CoreType* type = isCoreLayer(layer) ? core_models::cores().type(layer.coreName.toStdString()) : nullptr;
    return type != nullptr && type->playersFrom ? std::max(1, type->playersFrom(layer.coreValues)) : 1;
}

double leadSecondsOf(const Layer& layer)
{
    const core_models::CoreType* type = isCoreLayer(layer) ? core_models::cores().type(layer.coreName.toStdString()) : nullptr;
    return type != nullptr && type->leadFrom ? std::max(0.0, type->leadFrom(layer.coreValues)) : 0.0;
}

bool velocityLevelInName(const Instrument& instrument)
{
    return std::any_of(instrument.layers.begin(), instrument.layers.end(), [](const Layer& s) {
        if (!s.on || !isCoreLayer(s)) return false;
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        return type != nullptr && type->info.velocityLevelInName;
    });
}

core_models::CoreStringSet coreStringSet(const Instrument& instrument)
{
    for (const Layer& s : instrument.layers)
    {
        if (!isCoreLayer(s)) continue;
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        if (type == nullptr || !type->info.stringSet || !type->stringSetFrom) continue;
        core_models::CoreStringSet set = type->stringSetFrom(s.coreValues);
        if (set.isStringSet()) return set;
    }
    return {};
}

std::vector<core_models::PlayableKey> corePlayableKeys(const Instrument& instrument)
{
    std::vector<core_models::PlayableKey> keys;
    bool anyNames = false;
    for (const Layer& s : instrument.layers)
    {
        if (!s.on) continue;
        if (!isCoreLayer(s)) return {};  // any other layer sounds on every key
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        if (type == nullptr) continue;
        if (type->playableKeysFrom && !type->playableKeysFrom(s.coreValues).empty()) anyNames = true;
        for (core_models::PlayableKey t : core_models::playableKeys(*type, s.coreValues))
        {
            t.note -= s.offsetSemitones;  // the layer plays note + offset: this note sounds
            const auto present = std::find_if(keys.begin(), keys.end(), [&](const core_models::PlayableKey& x) { return x.note == t.note; });
            if (present == keys.end()) keys.push_back(t);
        }
    }
    if (!anyNames) return {};
    std::sort(keys.begin(), keys.end(), [](const core_models::PlayableKey& a, const core_models::PlayableKey& b) { return a.note < b.note; });
    return keys;
}

bool keyIsSounding(const std::vector<core_models::PlayableKey>& keys, int note)
{
    return keys.empty() ||
           std::any_of(keys.begin(), keys.end(), [note](const core_models::PlayableKey& t) { return t.note == note; });
}

bool corePlaysStrings(const Layer& layer)
{
    if (!isCoreLayer(layer)) return false;
    const core_models::CoreType* type = core_models::cores().type(layer.coreName.toStdString());
    return type != nullptr && type->info.stringSet && type->info.computePath == core_models::ComputePath::Chain && type->stringSetFrom &&
           type->stringSetFrom(layer.coreValues).isStringSet();
}

std::vector<core_models::BowedStringRange> bowedStringsOf(const Layer& layer)
{
    if (!isCoreLayer(layer)) return {};
    const core_models::CoreType* type = core_models::cores().type(layer.coreName.toStdString());
    return type != nullptr && type->bowedStringsFrom ? type->bowedStringsFrom(layer.coreValues) : std::vector<core_models::BowedStringRange>{};
}

namespace
{

/// S323: the turns of the bow already asked for, by content of the instrument and name of the tone (it carries everything
/// that determines the tone, as in the tone cache). The planning asks for every stroke each time it runs; asking the core
/// took nearly all of its time.
class RememberedTurns
{
public:
    std::vector<int> of(const QString& key, const std::function<std::vector<int>()>& compute)
    {
        {
            const std::lock_guard<std::mutex> guard(m_lock);
            if (const auto place = m_turns.constFind(key); place != m_turns.constEnd()) return *place;
        }
        std::vector<int> ms = compute();
        const std::lock_guard<std::mutex> guard(m_lock);
        if (m_turns.size() >= kMost) m_turns.clear();
        m_turns.insert(key, ms);
        return ms;
    }

private:
    static constexpr qsizetype kMost = 100000;  ///< then start over; a whole movement asks for about 6000
    std::mutex m_lock;
    QHash<QString, std::vector<int>> m_turns;
};

RememberedTurns& rememberedTurns()
{
    static RememberedTurns turns;
    return turns;
}

}  // namespace

std::optional<BowInfo> bowOf(const Instrument& instrument)
{
    for (std::size_t i = 0; i < instrument.layers.size(); ++i)
    {
        const Layer& layer = instrument.layers[i];
        if (!layer.on) continue;
        BowInfo bow{bowedStringsOf(layer), playersOf(layer), {}};
        if (bow.strings.empty()) continue;
        const core_models::CoreType* type = core_models::cores().type(layer.coreName.toStdString());
        if (type->bowTurnsFrom)
        {
            // 36-8f: the job as the tone gets it, at the rate of the core
            const int rate = type->info.fixedRate > 0 ? type->info.fixedRate : 48000;
            bow.turns = [held = std::make_shared<const Instrument>(instrument), i, rate, turns = type->bowTurnsFrom(layer.coreValues),
                         content = QString::fromLatin1(
                             QCryptographicHash::hash(QJsonDocument(asJson(instrument)).toJson(QJsonDocument::Compact), QCryptographicHash::Sha1).toHex())](
                            const ToneSpec& tone) {
                return rememberedTurns().of(toneSound(tone) + QLatin1Char('|') + content, [&] {
                    const auto end = static_cast<std::int64_t>(std::llround(tone.durationMs * static_cast<double>(rate) / 1000.0));
                    std::vector<int> ms;
                    for (const core_models::Frames f : turns(jobAtBridge(*held, held->layers[i], tone.height, toneHz(tone.height), &tone, end, 0, rate, rate)))
                        ms.push_back(static_cast<int>(std::lround(static_cast<double>(f) * 1000.0 / rate)));
                    return ms;
                });
            };
        }
        return bow;
    }
    return std::nullopt;
}

bool isBowed(const Instrument& instrument)
{
    return std::any_of(instrument.layers.begin(), instrument.layers.end(), [](const Layer& s) { return s.on && !bowedStringsOf(s).empty(); });
}

bool coreReadsLane(const Layer& layer, std::string_view lane)
{
    if (!isCoreLayer(layer)) return false;
    const core_models::CoreType* type = core_models::cores().type(layer.coreName.toStdString());
    if (type == nullptr) return false;
    const std::vector<std::string>& reads = type->info.lanes;
    return std::find(reads.begin(), reads.end(), lane) != reads.end() && (!type->readsLane || type->readsLane(layer.coreValues, lane));
}

namespace
{

/// 38-8 (FL38 a): a core that knows the lane but does not read it on this instrument, like Expression on an organ.
bool coreRefusesLane(const Layer& layer, std::string_view lane)
{
    const core_models::CoreType* type = isCoreLayer(layer) ? core_models::cores().type(layer.coreName.toStdString()) : nullptr;
    return type != nullptr && type->readsLane && !type->readsLane(layer.coreValues, lane);
}

/// What the instrument of the layer reads of a blown note.
core_models::BlownWays blownWaysOf(const Layer& layer)
{
    const core_models::CoreType* type = isCoreLayer(layer) ? core_models::cores().type(layer.coreName.toStdString()) : nullptr;
    return type != nullptr ? core_models::blownWays(*type, layer.coreValues) : core_models::BlownWays{};
}

}  // namespace

bool stringsFromCore(const Instrument& instrument)
{
    return coreStringSet(instrument).isStringSet();
}

void adoptCoreStrings(Instrument& instrument)
{
    const core_models::CoreStringSet set = coreStringSet(instrument);
    StringSet& strings = instrument.strings;
    if (!set.isStringSet())
    {
        strings.frets = 0;  // 34k-8f: without a core no limit of the instrument (the core layer is gone)
        if (isBowed(instrument)) strings = StringSet{};  // 36-8e: bowed strings have no frets, no capo, no strum
        return;
    }
    strings.openNote = set.openStrings;
    strings.scaleLengthMm = set.scaleLength * 1000.0;
    strings.fretless = set.fretless;
    strings.frets = set.frets;
    strings.tremoloArmDownHt = 0.0;  // ZG2 a: the core has no lever
    strings.tremoloArmUpHt = 0.0;
    sanitizeStrings(strings);
}

bool continuousExcitation(const Layer& layer)
{
    if (!isCoreLayer(layer)) return false;
    const core_models::CoreType* type = core_models::cores().type(layer.coreName.toStdString());
    return type != nullptr && type->info.continuousExcitation;
}

bool slursBlown(const Layer& layer)
{
    return blownWaysOf(layer).slurs;
}

namespace
{

/// Points in ms from the onset as lane points in frames from the onset of the layer.
template <typename P, typename W>
std::vector<core_models::LanePoint> lanePoints(const std::vector<P>& points, W value, int rate, std::int64_t onset)
{
    std::vector<core_models::LanePoint> s;
    s.reserve(points.size());
    for (const P& p : points) s.push_back({std::llround(p.ms * static_cast<double>(rate) / 1000.0) - onset, value(p)});
    return s;
}

}  // namespace

bool slursNotes(const Layer& layer)
{
    return slursBlown(layer) || !bowedStringsOf(layer).empty();
}

std::vector<TonePoint> vibratoWithLayer(const std::vector<TonePoint>& vibrato, double layerCent)
{
    std::vector<TonePoint> v = vibrato;
    const int depth = static_cast<int>(std::lround(std::max(0.0, layerCent)));
    for (TonePoint& p : v)
        if (p.cent < 0) p.cent = depth;  // `kVibratoOfLayer`: before the first point of the lane (SV1 a)
    return v;
}

void appendDamper(const ToneSpec& tone, const std::string& damperLane, int rate, std::int64_t onset, core_models::ToneJob& job)
{
    if (damperLane.empty()) return;
    const QString name = QString::fromStdString(damperLane);
    for (const SwitchContour& v : tone.switchContour)
        if (v.name == name)
            job.lanes.push_back({damperLane, lanePoints(v.points, [](const SwitchPoint& p) { return p.value; }, rate, onset)});
}

void appendContours(const ToneSpec& tone, int rate, std::int64_t onset, core_models::ToneJob& job, double layerVibrato)
{
    const auto thousandths = [](const LevelPoint& p) { return p.thousandths / 1000.0; };
    const auto cent = [](const TonePoint& p) { return static_cast<double>(p.cent); };
    // the expression: pattern times clip (SK4 a). If one is empty, the other as it is; otherwise the product at every point
    // of both and every millisecond in between (two linear pieces yield a parabola)
    if (!tone.patternExpression.empty() || !tone.clipExpression.empty())
    {
        core_models::Lane e{std::string(core_models::lane::kExpression), {}};
        if (tone.clipExpression.empty())
            e.points = lanePoints(tone.patternExpression, thousandths, rate, onset);
        else if (tone.patternExpression.empty())
            e.points = lanePoints(tone.clipExpression, thousandths, rate, onset);
        else
        {
            const core_models::Lane m{"", lanePoints(tone.patternExpression, thousandths, rate, onset)};
            const core_models::Lane c{"", lanePoints(tone.clipExpression, thousandths, rate, onset)};
            std::vector<core_models::Frames> positions;
            for (const core_models::LanePoint& p : m.points) positions.push_back(p.frame);
            for (const core_models::LanePoint& p : c.points) positions.push_back(p.frame);
            std::sort(positions.begin(), positions.end());
            positions.erase(std::unique(positions.begin(), positions.end()), positions.end());
            const core_models::Frames ms = std::max<core_models::Frames>(1, rate / 1000);
            const auto at = [&](core_models::Frames f) { return core_models::laneValue(m, f, 1.0) * core_models::laneValue(c, f, 1.0); };
            // at a jump (two points at the same position) the value before and after
            const auto before = [&](core_models::Frames f) { return core_models::laneValue(m, f - 1, 1.0) * core_models::laneValue(c, f - 1, 1.0); };
            for (std::size_t i = 0; i < positions.size(); ++i)
            {
                const core_models::Frames f = positions[i];
                if (i > 0)
                    for (core_models::Frames g = positions[i - 1] + ms; g < f; g += ms) e.points.push_back({g, at(g)});
                if (i > 0 && before(f) != at(f) && f - 1 > e.points.back().frame) e.points.push_back({f - 1, before(f)});
                e.points.push_back({f, at(f)});
            }
        }
        job.lanes.push_back(std::move(e));
    }
    if (!tone.pitch.empty()) job.lanes.push_back({std::string(core_models::lane::kPitch), lanePoints(tone.pitch, cent, rate, onset)});
    // 34m-8 (BW5 a): switch lanes over time (the steps as drawn; before the first point the core takes its default)
    for (const SwitchContour& v : tone.switchContour)
        job.lanes.push_back({v.name.toStdString(), lanePoints(v.points, [](const SwitchPoint& p) { return p.value; }, rate, onset)});
    if (!tone.vibrato.empty())
        job.lanes.push_back(
            {std::string(core_models::lane::kVibrato), lanePoints(vibratoWithLayer(tone.vibrato, layerVibrato), cent, rate, onset)});
}

std::shared_ptr<const core_models::ToneCore> toneCoreFor(const Layer& layer)
{
    if (!isCoreLayer(layer)) return nullptr;
    // remembered under the fingerprint of core and values (IK2-3 a); the preparation computes once per fingerprint,
    // even if many threads request it at the same time (S304: the alphorn 2.6 s, before that 15 times side by side 16.5 s)
    core_models::Sha256 sha;
    sha.add(layer.coreName.toStdString() + "\n");
    for (const auto& [name, value] : layer.coreValues.fields) sha.add(name + " " + core_models::valueAsText(value) + "\n");
    // 36-9d: a section also with its further bodies; one player does not sit at them
    const bool section = playersOf(layer) > 1;
    if (section)
        for (const LayerBody& b : layer.otherBodies)
        {
            sha.add("body\n");
            for (const auto& [name, value] : b.values.fields) sha.add(name + " " + core_models::valueAsText(value) + "\n");
        }
    const std::string fingerprint = sha.finish();
    static OncePer<std::string, core_models::ToneCore> remembered(256);  // a search (31d) computes thousands of strings
                                                                         // one after another
    return remembered.fetch(fingerprint, [&]() -> std::shared_ptr<const core_models::ToneCore> {
        std::vector<core_models::Values> others;
        if (section)
            for (std::size_t i = 1; i <= layer.otherBodies.size(); ++i) others.push_back(valuesAtBody(layer, i));
        return core_models::cores().create(layer.coreName.toStdString(), layer.coreValues, std::move(others), nullptr);
    });
}

void sanitizeChain(std::vector<LayerEffectBlock>& series)
{
    const auto isEnvelope = [](const LayerEffectBlock& effectBlock) { return std::holds_alternative<LayerEnvelope>(effectBlock); };
    // exactly one Envelope: of several the first stays
    auto first = std::find_if(series.begin(), series.end(), isEnvelope);
    if (first != series.end()) series.erase(std::remove_if(first + 1, series.end(), isEnvelope), series.end());
    const auto limit = static_cast<std::size_t>(kEffectBlocksMax);
    if (series.size() > limit) series.erase(series.begin() + kEffectBlocksMax, series.end());
    if (std::none_of(series.begin(), series.end(), isEnvelope))
    {
        // it was missing — or stood behind the eighth: it goes to the end, the last one makes way for it
        if (series.size() == limit) series.pop_back();
        series.emplace_back(LayerEnvelope{});
    }
    for (LayerEffectBlock& effectBlock : series) std::visit(SanitizeEffectBlock{}, effectBlock);
}

LayerFilter Layer::filter() const
{
    for (const LayerEffectBlock& effectBlock : series)
        if (const auto* values = std::get_if<LayerFilter>(&effectBlock)) return *values;
    return {};
}

LayerDrive Layer::drive() const
{
    for (const LayerEffectBlock& effectBlock : series)
        if (const auto* values = std::get_if<LayerDrive>(&effectBlock)) return *values;
    return {};
}

LayerFilter& Layer::fetchFilter()
{
    for (LayerEffectBlock& effectBlock : series)
        if (auto* values = std::get_if<LayerFilter>(&effectBlock)) return *values;
    return std::get<LayerFilter>(*series.insert(series.begin(), LayerFilter{}));
}

LayerDrive& Layer::fetchDrive()
{
    for (LayerEffectBlock& effectBlock : series)
        if (auto* values = std::get_if<LayerDrive>(&effectBlock)) return *values;
    const auto envelope = std::find_if(series.begin(), series.end(), [](const LayerEffectBlock& effectBlock) {
        return std::holds_alternative<LayerEnvelope>(effectBlock);
    });
    return std::get<LayerDrive>(*series.insert(envelope, LayerDrive{}));
}

QJsonObject asJson(const Instrument& instrument)
{
    QJsonObject o;
    o[QStringLiteral("format")] = kFormat;
    o[QStringLiteral("version")] = kInstrumentFormatVersion;
    o[QStringLiteral("title")] = instrument.title;
    o[QStringLiteral("category")] = instrument.kind;
    o[QStringLiteral("genres")] = QJsonArray::fromStringList(instrument.genres);
    o[QStringLiteral("description")] = instrument.description;
    o[QStringLiteral("level")] = instrument.loudness;
    QJsonArray layers;
    for (const Layer& layer : instrument.layers) layers.append(layerToJson(layer));
    o[QStringLiteral("layers")] = layers;
    // since version 10: the strings belong to the instrument (S-M1 a); since 34k-8e (ZG2 a) an instrument with the
    // string set of its core carries only the fields for planning (Capo, string choice, Strum) — the core provides the set
    if (const bool fromCore = stringsFromCore(instrument); fromCore || instrument.strings.isStringInstrument())
    {
        QJsonObject strings;
        if (!fromCore)
        {
            QJsonArray empty;
            for (const int tone : instrument.strings.openNote) empty.append(tone);
            strings[QStringLiteral("open")] = empty;
        }
        strings[QStringLiteral("capo")] = instrument.strings.capo;
        strings[QStringLiteral("stringChoice")] = stringChoiceName(instrument.strings.choice);
        if (!fromCore && instrument.strings.scaleLengthMm > 0.0) strings[QStringLiteral("scale")] = instrument.strings.scaleLengthMm;  // stage 23d
        // since version 11 (stage 24a): the default for new patterns — always (S-W11 a)
        strings[QStringLiteral("strum")] = strumAsJson(instrument.strings.strum);
        if (!fromCore)
        {
            strings[QStringLiteral("fretless")] = instrument.strings.fretless;  // since version 12 (S-L9 a), always
            // since version 15 (stage 28c-2a, SK11 a): the tremolo arm, always
            strings[QStringLiteral("tremoloDown")] = instrument.strings.tremoloArmDownHt;
            strings[QStringLiteral("tremoloUp")] = instrument.strings.tremoloArmUpHt;
        }
        o[QStringLiteral("strings")] = strings;
    }
    // since version 16 (stage 31a, HA4 a): the keyboard, if the instrument has one
    if (instrument.keyboard) o[QStringLiteral("keyboard")] = keyboardToJson(*instrument.keyboard);
    return o;
}

bool fromJson(const QJsonObject& root, Instrument& instrument, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    if (root.value(QStringLiteral("format")).toString() != kFormat) return false;
    const int version = root.value(QStringLiteral("version")).toInt(1);
    if (version > kInstrumentFormatVersion)
    {
        // a version from tomorrow: better silent than playing something else
        if (tooNew != nullptr) *tooNew = true;
        return false;
    }
    Instrument fresh;
    fresh.name = instrument.name;
    fresh.title = root.value(QStringLiteral("title")).toString();
    // since version 3; in an older file they are simply missing
    fresh.kind = root.value(QStringLiteral("category")).toString().trimmed();
    for (const QJsonValue& genre : root.value(QStringLiteral("genres")).toArray())
    {
        const QString text = genre.toString().trimmed();
        if (!text.isEmpty() && !fresh.genres.contains(text, Qt::CaseInsensitive)) fresh.genres << text;
    }
    fresh.description = root.value(QStringLiteral("description")).toString().trimmed();
    fresh.layers.clear();
    // whatever is wrong with a core layer (34d): the file counts as not readable — no silent fallback (IK2-11 a)
    std::vector<std::string> errorText;
    if (version < 2)
    {
        // version 1 is flat: one layer, `level` is its volume
        fresh.layers.push_back(layerFromJson(root, &errorText));
    }
    else
    {
        // since version 13 also above 1 (LL6 a); older ones never carried more than 1
        fresh.loudness = inLimits(root.value(QStringLiteral("level")).toDouble(1.0), 0.0, kInstrumentLoudnessMax, 1.0);
        for (const QJsonValue& layer : root.value(QStringLiteral("layers")).toArray())
        {
            if (fresh.layers.size() >= static_cast<std::size_t>(kLayersMax)) break;
            fresh.layers.push_back(layerFromJson(layer.toObject(), &errorText));
        }
    }
    if (!errorText.empty()) return false;
    if (fresh.layers.empty()) fresh.layers.push_back(Layer{});
    // since version 10; if the block is missing, it is not a string instrument
    const QJsonObject strings = root.value(QStringLiteral("strings")).toObject();
    for (const QJsonValue& tone : strings.value(QStringLiteral("open")).toArray())
        if (tone.isDouble()) fresh.strings.openNote.push_back(tone.toInt());
    fresh.strings.capo = strings.value(QStringLiteral("capo")).toInt(0);
    fresh.strings.choice = stringChoiceFromName(strings.value(QStringLiteral("stringChoice")).toString());
    fresh.strings.scaleLengthMm = strings.value(QStringLiteral("scale")).toDouble(0.0);
    fresh.strings.strum = strumFromJson(strings.value(QStringLiteral("strum")).toObject());  // since version 11
    fresh.strings.fretless = strings.value(QStringLiteral("fretless")).toBool(false);       // since version 12
    fresh.strings.tremoloArmDownHt = strings.value(QStringLiteral("tremoloDown")).toDouble(0.0);  // since version 15
    fresh.strings.tremoloArmUpHt = strings.value(QStringLiteral("tremoloUp")).toDouble(0.0);
    sanitizeStrings(fresh.strings);
    adoptCoreStrings(fresh);  // 34k-8e (ZG2 a): the string set of a core takes precedence over what the file names
    // since version 16; if the block is missing, the instrument has no keyboard
    if (const QJsonValue keyboard = root.value(QStringLiteral("keyboard")); keyboard.isObject())
        fresh.keyboard = keyboardFromJson(keyboard.toObject());
    instrument = std::move(fresh);
    return true;
}

bool saveInstrument(const Instrument& instrument, const QString& filePath)
{
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    if (file.write(QJsonDocument(asJson(instrument)).toJson(QJsonDocument::Indented)) < 0 || !file.commit())
        return false;
    ++version();  // whoever computed tones of this instrument computes again
    return true;
}

bool loadInstrument(const QString& filePath, Instrument& instrument, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    Instrument fresh;
    if (!fromJson(doc.object(), fresh, tooNew)) return false;
    fresh.name = filePath;
    if (fresh.title.isEmpty()) fresh.title = QFileInfo(filePath).completeBaseName();
    instrument = std::move(fresh);
    return true;
}

void countInstrumentRevision()
{
    ++version();
}

std::uint64_t instrumentRevision()
{
    return version();
}

QString instrumentFolder()
{
    const QString kit = kitFolder();
    return kit.isEmpty() ? QString() : QDir::cleanPath(kit + QStringLiteral("/../instruments"));
}

namespace
{
std::atomic<bool>& localSwitch()
{
    static std::atomic<bool> on{qEnvironmentVariableIntValue("LUMIVIZ_LOCAL_INSTRUMENTS") == 1};
    return on;
}
}  // namespace

QString localFolder()
{
    // only in the project folder: a copy beside an exe would have been passed on
    static const QString kFolder = [] {
        const core::bundled::FoundItem found =
            core::bundled::search(QCoreApplication::applicationDirPath(), QStringLiteral("loop/local"), QStringLiteral("instruments"), true);
        return found.origin == core::bundled::Origin::Project ? found.folder : QString();
    }();
    return kFolder;
}

void setLocalInstruments(bool on)
{
    localSwitch() = on;
}

bool localInstruments()
{
    return localSwitch();
}

bool isLocalInstrument(const QString& name)
{
    if (!localInstruments() || localFolder().isEmpty() || name.isEmpty()) return false;
    const QString file = name + QStringLiteral(".lvinst");
    return QFileInfo::exists(localFolder() + QStringLiteral("/instruments/") + file) && !QFileInfo::exists(QDir(instrumentFolder()).filePath(file));
}

const std::vector<Instrument>& instruments()
{
    // read once and remembered — but only if the folder was there. Since stage 29a from any
    // thread: `all` is set exactly once, under the lock, and never changed
    // after that; when empty, a separate list is returned that nobody fills.
    static const std::vector<Instrument> kNone;
    static std::mutex lock;
    static std::vector<Instrument> all;
    const std::lock_guard<std::mutex> support(lock);
    if (!all.empty()) return all;
    const QString folder = instrumentFolder();
    if (folder.isEmpty()) return kNone;
    std::vector<Instrument> loaded;
    const auto load = [&loaded](const QString& from) {
        const QStringList files = QDir(from).entryList({QStringLiteral("*.lvinst")}, QDir::Files, QDir::Name);
        for (const QString& file : files)
        {
            Instrument instrument;
            const QString name = QFileInfo(file).completeBaseName();  // a bundled one is named like its file
            const bool there = std::any_of(loaded.begin(), loaded.end(), [&name](const Instrument& i) { return i.name == name; });
            if (there || !loadInstrument(QDir(from).filePath(file), instrument)) continue;
            instrument.name = name;
            loaded.push_back(std::move(instrument));
        }
    };
    load(folder);
    if (loaded.empty()) return kNone;
    if (localInstruments() && !localFolder().isEmpty()) load(localFolder() + QStringLiteral("/instruments"));  // 36-10d
    std::stable_sort(loaded.begin(), loaded.end(), [](const Instrument& a, const Instrument& b) {
        return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
    });
    all = std::move(loaded);
    return all;
}

// --- the kinds ---------------------------------------------------------------

const std::vector<InstrumentKind>& instrumentKinds()
{
    static const std::vector<InstrumentKind> kKinds = {
        {"keys", "Keys"},
        {"bass", "Bass"},
        {"lead", "Lead"},
        {"pads", "Pads and strings"},
        {"plucked", "Plucked"},
        {"wind", "Wind"},
        {"percussion", "Percussion"},
        {"drums", "Drums"},  // since S115 (decision K3 a): strikes for a drum track
        {"unusual", "Unusual"},
    };
    return kKinds;
}

QString validKind(const QString& kind)
{
    for (const InstrumentKind& one : instrumentKinds())
        if (kind.compare(QLatin1String(one.key), Qt::CaseInsensitive) == 0)
            return QLatin1String(one.key);
    return QLatin1String(instrumentKinds().back().key);
}

QString kindTitle(const QString& kind)
{
    const QString key = validKind(kind);
    for (const InstrumentKind& one : instrumentKinds())
        if (key == QLatin1String(one.key)) return QLatin1String(one.title);
    return {};
}

// --- own instruments in the user folder -----------------------------------

namespace
{
QString& ownFolderInTest()
{
    static QString folder;
    return folder;
}
}  // namespace

bool isOwnInstrument(const QString& soundRef)
{
    return soundRef.startsWith(QLatin1String(kOwnPrefix));
}

QString shownTitle(const Instrument& instrument)
{
    return isOwnInstrument(instrument.name) || isInstrumentFile(instrument.name) ? instrument.title : trTable(instrument.title);
}

QString shownDescription(const Instrument& instrument)
{
    return isOwnInstrument(instrument.name) || isInstrumentFile(instrument.name) ? instrument.description
                                                                                  : trTable(instrument.description);
}

QString ownInstrumentFolder()
{
    if (!ownFolderInTest().isEmpty()) return ownFolderInTest();
    const QString basis = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return basis.isEmpty() ? QString() : QDir(basis).filePath(QStringLiteral("instruments"));
}

void setOwnInstrumentFolderForTests(const QString& folder)
{
    ownFolderInTest() = folder;
}

QString ownName(const QString& title)
{
    QString name;
    for (const QChar character : title.trimmed().toLower())
    {
        if ((character >= QLatin1Char('a') && character <= QLatin1Char('z')) ||
            (character >= QLatin1Char('0') && character <= QLatin1Char('9')))
            name.append(character);
        else if (!name.isEmpty() && !name.endsWith(QLatin1Char('_')))
            name.append(QLatin1Char('_'));  // everything else becomes a separator, never two in a row
    }
    while (name.endsWith(QLatin1Char('_'))) name.chop(1);
    return name.left(64);
}

bool isOwnName(const QString& name)
{
    return !name.isEmpty() && ownName(name) == name;
}

QString ownFile(const QString& name)
{
    const QString folder = ownInstrumentFolder();
    if (folder.isEmpty() || !isOwnName(name)) return {};
    return QDir(folder).filePath(name + QStringLiteral(".lvinst"));
}

std::vector<Instrument> ownInstruments()
{
    std::vector<Instrument> all;
    const QString folder = ownInstrumentFolder();
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) return all;
    const QStringList files = QDir(folder).entryList({QStringLiteral("*.lvinst")}, QDir::Files, QDir::Name);
    for (const QString& file : files)
    {
        const QString name = QFileInfo(file).completeBaseName();
        if (!isOwnName(name)) continue;  // put there by hand, with a name no pattern can refer to
        Instrument instrument;
        if (!loadInstrument(QDir(folder).filePath(file), instrument)) continue;
        instrument.name = QLatin1String(kOwnPrefix) + name;
        all.push_back(std::move(instrument));
    }
    std::stable_sort(all.begin(), all.end(), [](const Instrument& a, const Instrument& b) {
        return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
    });
    return all;
}

QStringList ownInstrumentsWithSample(const QString& soundRef)
{
    QStringList title;
    if (soundRef.isEmpty()) return title;
    for (const Instrument& instrument : ownInstruments())
    {
        const bool playsIt = std::any_of(instrument.layers.begin(), instrument.layers.end(), [&soundRef](const Layer& s) {
            return s.oscillation == Oscillation::Sample && s.sample == soundRef;
        });
        if (playsIt) title << instrument.title;
    }
    return title;
}

QStringList ownInstrumentsWithShape(const QString& soundRef)
{
    QStringList title;
    if (soundRef.isEmpty()) return title;
    for (const Instrument& instrument : ownInstruments())
    {
        const bool playsIt = std::any_of(instrument.layers.begin(), instrument.layers.end(), [&soundRef](const Layer& s) {
            return s.oscillation == Oscillation::Shape && s.shape == soundRef;
        });
        if (playsIt) title << instrument.title;
    }
    return title;
}

namespace
{

/// Four shades per family (F1 a): the n-th layer of the same kind gets the n-th.
struct Family
{
    Oscillation oscillation;
    std::array<const char*, 4> colors;
};
constexpr std::array<Family, 7> kFamilies = {{
    {Oscillation::Sine, {"#3b7be0", "#7aa9f0", "#2556a8", "#a9c8f7"}},
    {Oscillation::Triangle, {"#2fa356", "#6ccb88", "#1d7039", "#a3e0b4"}},
    {Oscillation::Sawtooth, {"#d93f3f", "#ef7a7a", "#9c2626", "#f6aeae"}},
    {Oscillation::Square, {"#e5801f", "#f3a85f", "#a85a10", "#f8cb98"}},
    {Oscillation::String, {"#c9a227", "#e2c55e", "#8d7116", "#efdc9c"}},
    {Oscillation::WhiteNoise, {"#8c8c8c", "#b3b3b3", "#5f5f5f", "#d2d2d2"}},
    {Oscillation::Sample, {"#9160d9", "#b590f0", "#653ba3", "#d2bdf6"}},
}};

/// The color of a contour in a shape — read once per ref and revision of the drawings.
QColor contourColorIn(const QString& soundRef, int contour)
{
    struct ReadResult
    {
        std::uint64_t version = 0;
        bool found = false;
        shape::Drawing drawing;
    };
    static std::mutex lock;
    static std::map<QString, ReadResult> remembered;
    const std::uint64_t version = shape::drawingVersion();
    shape::Drawing drawing;
    {
        const std::lock_guard<std::mutex> support(lock);
        auto it = remembered.find(soundRef);
        if (it == remembered.end() || it->second.version != version)
        {
            ReadResult fresh;
            fresh.version = version;
            fresh.found = shape::getDrawing(soundRef, fresh.drawing);
            it = remembered.insert_or_assign(soundRef, std::move(fresh)).first;
        }
        if (!it->second.found) return QColor(0x8c, 0x8c, 0x8c);  // not found: gray like a muted layer
        drawing = it->second.drawing;
    }
    for (const shape::Contour& k : drawing.contours)
        if (contour == 0 ? k.selected : k.id == contour) return QColor(k.color);
    return QColor(0x8c, 0x8c, 0x8c);
}

}  // namespace

QColor derivedLayerColor(const Instrument& instrument, int slot)
{
    if (slot < 0 || slot >= static_cast<int>(instrument.layers.size())) return {};
    const Layer& layer = instrument.layers[static_cast<std::size_t>(slot)];
    if (layer.oscillation == Oscillation::Shape) return contourColorIn(layer.shape, layer.shapeContour);
    int before = 0;
    for (int i = 0; i < slot; ++i) before += instrument.layers[static_cast<std::size_t>(i)].oscillation == layer.oscillation ? 1 : 0;
    for (const Family& f : kFamilies)
        if (f.oscillation == layer.oscillation) return QColor(QLatin1String(f.colors[static_cast<std::size_t>(before) % f.colors.size()]));
    return QColor(0x8c, 0x8c, 0x8c);
}

QColor layerColor(const Instrument& instrument, int slot)
{
    if (slot < 0 || slot >= static_cast<int>(instrument.layers.size())) return {};
    const QString& own = instrument.layers[static_cast<std::size_t>(slot)].color;
    if (const QColor color(own); !own.isEmpty() && color.isValid()) return color;
    return derivedLayerColor(instrument, slot);
}

bool saveOwn(Instrument& instrument, const QString& name)
{
    const QString filePath = ownFile(name);
    if (filePath.isEmpty() || !QDir().mkpath(QFileInfo(filePath).absolutePath())) return false;
    if (!saveInstrument(instrument, filePath)) return false;
    instrument.name = QLatin1String(kOwnPrefix) + name;
    return true;
}

bool deleteOwn(const QString& name)
{
    const QString filePath = ownFile(name);
    if (filePath.isEmpty() || !QFile::remove(filePath)) return false;
    ++version();  // whoever computed tones of this instrument computes again
    return true;
}

QString addToOwnInstruments(const QString& source)
{
    const QFileInfo info(source);
    const QString folder = ownInstrumentFolder();
    Instrument instrument;
    if (!info.isFile() || folder.isEmpty() || !loadInstrument(source, instrument)) return {};
    // the name of the file — and if that does not yield one, the title of the instrument
    QString reason = ownName(info.completeBaseName());
    if (reason.isEmpty()) reason = ownName(instrument.title);
    if (reason.isEmpty()) return {};
    const auto contentOf = [](const QString& filePath) {
        QFile file(filePath);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const QByteArray content = contentOf(source);
    if (content.isEmpty() || !QDir().mkpath(folder)) return {};

    for (int number = 1; number < 1000; ++number)
    {
        const QString name = number == 1 ? reason : reason.left(60) + QLatin1Char('_') + QString::number(number);
        const QString target = ownFile(name);
        if (target.isEmpty()) return {};
        if (!QFileInfo::exists(target))
        {
            if (!QFile::copy(source, target)) return {};
            ++version();  // an own one has been added
            return QLatin1String(kOwnPrefix) + name;
        }
        // the same file is already there (also: it was selected from the folder itself)
        if (contentOf(target) == content) return QLatin1String(kOwnPrefix) + name;
    }
    return {};
}

QStringList knownGenres()
{
    QStringList all;
    const auto take = [&all](const Instrument& instrument) {
        for (const QString& genre : instrument.genres)
            if (!all.contains(genre, Qt::CaseInsensitive)) all << genre;
    };
    for (const Instrument& instrument : instruments()) take(instrument);
    for (const Instrument& instrument : ownInstruments()) take(instrument);
    all.sort(Qt::CaseInsensitive);
    return all;
}

bool fetchInstrument(const QString& soundRef, Instrument& instrument, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    if (isOwnInstrument(soundRef))
    {
        const QString filePath = ownFile(soundRef.mid(static_cast<int>(qstrlen(kOwnPrefix))));
        Instrument own;
        if (filePath.isEmpty() || !loadInstrument(filePath, own, tooNew)) return false;
        own.name = soundRef;
        instrument = std::move(own);
        return true;
    }
    if (isInstrumentFile(soundRef)) return loadInstrument(soundRef, instrument, tooNew);
    const Instrument* found = findInstrument(soundRef);
    if (found == nullptr) return false;
    instrument = *found;
    return true;
}

const Instrument* findInstrument(const QString& name)
{
    const std::vector<Instrument>& all = instruments();
    const auto it = std::find_if(all.begin(), all.end(), [&name](const Instrument& i) { return i.name == name; });
    return it == all.end() ? nullptr : &*it;
}

double toneHz(int height)
{
    return 440.0 * std::exp2((height - 69) / 12.0);
}

double tappingFactor(double tapLevel, double stringHz)
{
    const double reference = std::sqrt(kTappingReferenceHz / std::max(stringHz, 1.0));
    return std::min(std::clamp(tapLevel, 0.0, 1.0) * reference, kTappingFactorMax);
}

QString toneName(int height)
{
    static const std::array<const char*, 12> kNames = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const int velocityLevel = ((height % 12) + 12) % 12;
    const int octave = (height - velocityLevel) / 12 - 1;
    return QString::fromLatin1(kNames[static_cast<std::size_t>(velocityLevel)]) + QString::number(octave);
}

namespace
{

/// How thick a string is compared with the thinnest of the instrument, times String
/// variation of the layer (stage 23c): 0 for the highest open string, 1 for
/// the lowest; 0 without a string or with only one.
double stringThickness(const StringSet& strings, int stringIndex)
{
    if (stringIndex < 0 || stringIndex >= strings.count() || strings.count() < 2) return 0.0;
    const auto [low, high] = std::minmax_element(strings.openNote.begin(), strings.openNote.end());
    if (*high == *low) return 0.0;
    return static_cast<double>(*high - strings.openNote[static_cast<std::size_t>(stringIndex)]) / static_cast<double>(*high - *low);
}

/// How an *Extended KS* or *Waveguide* string layer plays a tone
/// (stage 24c, S-W6 a, S-W7 a, S-W8 a): its fundamental, the playing style, the
/// factor on the finished tone. Without an articulation: the tone, no playing style, 1.
struct StringPerformance
{
    int tone = 60;          ///< the pitch of the vibrating string (for a flageolet lower than the sounding one)
    PlayingStyle kind;
    double factor = 1.0;   ///< Up: −Up level (the sign is inverted); Tapping: Tap level
};

StringPerformance stringPerformanceFor(const Instrument& instrument, const Layer& layer, int tone, const ToneSpec* spec)
{
    StringPerformance performance;
    performance.tone = tone;
    if (spec == nullptr) return performance;
    const int partial = std::clamp(spec->partial, 1, kFlageoletPartialMax);
    performance.tone = tone - partialSemitones(partial);
    // the vibrating length: from the position where the string is fretted to the bridge
    const StringSet& strings = instrument.strings;
    int aboveOpen = 0;
    if (spec->stringIndex >= 0 && spec->stringIndex < strings.count())
        aboveOpen = std::max(0, spec->height - partialSemitones(partial) - strings.openNote[static_cast<std::size_t>(spec->stringIndex)]);
    const double vibratingMm = scaleLengthOf(strings) * std::exp2(-aboveOpen / 12.0);
    // Palm mute: the heel of the hand at kHandFromBridgeMm, rho = Mute² (this spreads the measured steps
    // evenly over the control — set by Claude after the measurement, S134)
    if ((spec->articulations & kPalmMute) != 0 && layer.handDamping > 0.0)
    {
        const double m = std::clamp(layer.handDamping, 0.0, 1.0);
        performance.kind.damper.push_back({std::min(0.5, kHandFromBridgeMm / vibratingMm), m * m});
    }
    // Harmonic: the finger on the node 1/n from the nut (above the fretboard), rho = Touch; it
    // stays there for the whole note (it does not touch the modes with a node there)
    if (partial > 1 && layer.nodePressure > 0.0)
        performance.kind.damper.push_back({1.0 - 1.0 / partial, std::clamp(layer.nodePressure, 0.0, 1.0)});
    performance.kind.tapping = (spec->articulations & kTapping) != 0;
    if (performance.kind.tapping)  // a tapped tone has no direction
        performance.factor = tappingFactor(layer.tappingLevel, toneHz(performance.tone));
    else if (spec->direction == Direction::Up)
        performance.factor = -std::clamp(layer.upstrokeLevel, 0.0, 1.0);
    return performance;
}

/// A core that computes the body at the bridge in its loop (34k-7e)?
bool bridgeInJob(const Layer& layer)
{
    if (!isCoreLayer(layer)) return false;
    const core_models::CoreType* type = core_models::cores().type(layer.coreName.toStdString());
    return type != nullptr && type->info.bridgeInJob;
}

}  // namespace

core_models::ToneJob jobAtBridge(const Instrument& instrument, const Layer& layer, int tone, double hz, const ToneSpec* spec,
                               std::int64_t end, std::int64_t onset, int rate, int coreRate)
{
    const auto inCore = [&](std::int64_t frames) { return frames * coreRate / rate; };
    core_models::ToneJob job = core_models::singleNote(tone, hz, spec != nullptr ? spec->velocityLevel : 0, std::max<std::int64_t>(1, inCore(end)), 0, coreRate);
    if (spec == nullptr) return job;
    job.seed = spec->seed;  // 34m-10d-1 (SA1 a): per occurrence
    for (const CoreLaneValue& w : spec->coreTracks)
        job.lanes.push_back(core_models::Lane{w.name.toStdString(), {core_models::LanePoint{0, w.value}}});
    // ZK2 a: string and fret from the string choice — only for the note itself (a transposed layer lies elsewhere).
    // Since 34k-8e the fret of a flageolet counts the fretted position (the note is the sounding pitch, ChainNote::partial)
    const StringSet& strings = instrument.strings;
    const bool thisNote = tone == spec->height;
    const bool onString = thisNote && spec->stringIndex >= 0 && spec->stringIndex < strings.count();
    const int partial = std::clamp(spec->partial, 1, core_models::kFlageoletPartialMax);
    // only a fret that can be reached (since 34k-8e: up to the limit of the instrument) — otherwise the core chooses itself
    const auto playable = [&](int fret) { return fret >= 0 && fret <= highestFret(strings) ? fret : -1; };
    const auto fretOf = [&](int sounding, int n) {
        return onString ? playable(fretOn(strings, spec->stringIndex, sounding - partialSemitones(n))) : -1;
    };
    core_models::ChainNote& header = job.notes.front();
    if (const int fret = fretOf(tone, partial); fret >= 0)
    {
        header.stringIndex = spec->stringIndex;
        header.fret = fret;
    }
    // GS-5-4 (GS13 a): on the harp the flageolet of the note itself (planning sets the partial only there, the core
    // checks it)
    if (thisNote) header.partial = partial;
    if ((spec->articulations & kUpperManual) != 0) header.manual = core_models::Manual::Top;  // S304 (RG2 a)
    if (!bowedStringsOf(layer).empty())
    {
        // 36-8e (BO26 a to BO28 a): string, stroke and way of bowing from the plan of the bow; the chain like brass
        const std::int64_t from = inCore(onset);
        header.stringIndex = thisNote ? spec->stringIndex : -1;
        header.direction = spec->direction == Direction::Up ? core_models::StrokeDirection::Up : core_models::StrokeDirection::Down;
        header.bowStyle = (spec->articulations & kSpiccato) != 0    ? core_models::BowStyle::Spiccato
                          : (spec->articulations & kTremolo) != 0   ? core_models::BowStyle::Tremolo
                          : (spec->articulations & kColLegno) != 0  ? core_models::BowStyle::ColLegno
                          : (spec->articulations & kPizzicato) != 0 ? core_models::BowStyle::Pizzicato
                                                                    : core_models::BowStyle::Arco;
        for (const ToneChange& w : spec->contour)
        {
            core_models::ChainNote& previous = job.notes.back();
            const core_models::Frames start =
                std::max<core_models::Frames>(std::llround(w.ms * static_cast<double>(coreRate) / 1000.0) - from, previous.start + 1);
            if (start >= previous.end) break;  // after the end of the tone: no more links
            core_models::ChainNote link = previous;
            link.start = start;
            link.note = std::clamp(w.height + tone - spec->height, 0, 127);
            link.hz = toneHz(link.note);
            link.slur = w.glides ? core_models::Slur::Slide : core_models::Slur::Legato;
            link.velocityLevel = w.velocityLevel;
            previous.end = start;
            job.notes.push_back(link);
        }
        appendContours(*spec, coreRate, from, job, layer.vibratoCent);
        return job;
    }
    if (!corePlaysStrings(layer)) return job;  // the harp, the harpsichord: string, fret and partial, nothing else

    // 34k-8e (ZG1 a, GZ1-1 a): the articulation of the note — the core computes it itself (34k-8d)
    header.direction = spec->direction == Direction::Up ? core_models::StrokeDirection::Up : core_models::StrokeDirection::Down;
    header.damped = (spec->articulations & kPalmMute) != 0;
    header.tapped = (spec->articulations & kTapping) != 0;
    header.partial = partial;
    // the chain (ZG3 b): per change a slurred note on the same string; the previous one ends where the next starts
    const std::int64_t segment = inCore(onset);
    const auto frameOf = [&](int ms) { return std::llround(ms * static_cast<double>(coreRate) / 1000.0) - segment; };
    const int offset = tone - spec->height;
    for (const ToneChange& w : spec->contour)
    {
        core_models::ChainNote& previous = job.notes.back();
        const core_models::Frames start = std::max<core_models::Frames>(frameOf(w.ms), previous.start + 1);
        if (start >= previous.end) break;  // after the end of the note: no more links
        core_models::ChainNote link = previous;
        link.start = start;
        link.note = std::clamp(w.height + offset, 0, 127);
        link.hz = toneHz(link.note);
        link.slur = w.glides ? core_models::Slur::Slide : core_models::Slur::Legato;
        link.fret = previous.stringIndex >= 0 ? playable(fretOn(strings, previous.stringIndex, link.note)) : -1;
        if (link.fret < 0) link.stringIndex = -1;
        link.tapped = false;  // the hand slurs, it does not strike
        link.partial = 1;
        previous.end = start;
        job.notes.push_back(link);
    }
    // bend and vibrato as lanes if the core reads them (not Pitch: the core has no lever, ZG2 a)
    if (!spec->bend.empty() && coreReadsLane(layer, core_models::lane::kBend))
        job.lanes.push_back({std::string(core_models::lane::kBend),
                                  lanePoints(spec->bend, [](const ToneBend& b) { return 50.0 * b.quarter; }, coreRate, segment)});
    if (!spec->vibrato.empty() && coreReadsLane(layer, core_models::lane::kVibrato))
        job.lanes.push_back({std::string(core_models::lane::kVibrato),
                                  lanePoints(vibratoWithLayer(spec->vibrato, layer.vibratoCent),
                                             [](const TonePoint& p) { return static_cast<double>(p.cent); }, coreRate, segment)});
    return job;
}

namespace
{

/// The tone of such a core, stereo interleaved at `rate`: computed at the rate of the core (RU1 a) and resampled once,
/// at most `maximum` frames; `end` is the end of the note and `onset` the onset of the layer in frames at `rate` (the
/// job from `jobAtBridge`). Without a body the tone of the core (rigid bridge), the same on both sides. The tone begins
/// `lead` frames before the note (36-9d); `maximum` counts them.
std::vector<float> computeAtBridge(const Instrument& instrument, const Layer& layer, const core_models::ToneCore& toneCore, int tone, double hz,
                                const ToneSpec* spec, std::int64_t end, std::int64_t onset, std::int64_t maximum, int rate, std::int64_t& lead)
{
    const double fixed = core_models::cores().type(layer.coreName.toStdString())->info.fixedRate;
    const int coreRate = fixed > 0.0 ? static_cast<int>(fixed) : rate;
    const auto inCore = [&](std::int64_t frames) { return frames * coreRate / rate; };
    core_models::ToneJob job = jobAtBridge(instrument, layer, tone, hz, spec, end, onset, rate, coreRate);
    const std::int64_t limit = std::max<std::int64_t>(1, inCore(maximum));
    std::vector<float> stereo;
    const std::shared_ptr<const SoundboardInSound> noiseFloor = layer.bodyRef.isEmpty() ? nullptr : soundboardOf(layer.bodyRef);
    if (noiseFloor)
    {
        // 36-9d (BO39 a): the players of a section at their bodies; one that is missing is reported by the tone job, its
        // players sit at the first
        std::vector<std::shared_ptr<const SoundboardInSound>> bodies{noiseFloor};
        if (playersOf(layer) > 1)
            for (const LayerBody& b : layer.otherBodies)
            {
                const std::shared_ptr<const SoundboardInSound> other = b.bodyRef.isEmpty() ? nullptr : soundboardOf(b.bodyRef);
                bodies.push_back(other ? other : noiseFloor);
            }
        stereo = computeBridgeTone(toneCore, job, bodies, limit).stereo;
        if (toneCancelled()) return {};  // LS1 a: the job is cancelled — do not compute it without a body on top
    }
    if (stereo.empty())
    {
        job.bridge = nullptr;
        job.frames = std::min<std::int64_t>(limit, job.notes.back().end + toneCore.tail(job, limit));
        std::vector<float> mono;
        toneCore.compute(job, mono);
        stereo.resize(2 * mono.size());
        for (std::size_t i = 0; i < mono.size(); ++i) stereo[2 * i] = stereo[2 * i + 1] = mono[i];
    }
    lead = std::llround(static_cast<double>(toneCore.lead(job)) * rate / coreRate);
    stereo = core_models::resample(stereo, 2, coreRate, rate);
    if (static_cast<std::int64_t>(stereo.size() / 2) > maximum) stereo.resize(static_cast<std::size_t>(2 * maximum));
    return stereo;
}

/// Compute a tone; `stringIndex` is the string of the tone (−1 = none), it gives
/// an *Extended KS* string its thickness (String variation). `spec` (since
/// stage 24c) carries the articulation — it only acts on *Extended KS*
/// and *Waveguide* strings; every other layer plays the sounding pitch as always.
Sound renderToneOnString(const Instrument& instrument, int height, double durationMs, int rate, int stringIndex,
                         const ToneSpec* spec = nullptr)
{
    Sound sound;
    if (rate <= 0 || durationMs <= 0.0) return sound;
    const double thickness = stringThickness(instrument.strings, stringIndex);
    const auto maximum = static_cast<std::int64_t>(kToneMaxSeconds * rate);
    std::vector<float> one;
    bool first = true;
    // Stage 25c-4 (S-L12 a): what follows the string glides as fast as it does — with the Slide time
    // of the first string layer
    const bool withContour = spec != nullptr && (!spec->contour.empty() || !spec->bend.empty());
    double glideMs = kGlideMsDefault;
    // Stage 28c-2a: the vibrato of the string (rate and onset of the first string layer, without a
    // rate the default, SK10 a) — what follows it oscillates with it
    double stringVibratoHz = kVibratoHzDefault;
    double stringVibratoOnsetMs = 0.0;
    for (const Layer& layer : instrument.layers)
        if (layer.on && isStringLayer(layer))
        {
            glideMs = layer.glideMsPerSemitone;
            if (layer.vibratoHz > 0.0)
            {
                stringVibratoHz = layer.vibratoHz;
                stringVibratoOnsetMs = layer.vibratoOnsetMs;
            }
            break;
        }
        else if (layer.on && corePlaysStrings(layer))
        {
            // 34k-8e: if a core is the string, what follows it glides and oscillates with its values (ZG3 b: values of
            // the core)
            const auto number = [&](std::string_view name, double without) {
                const core_models::Value* w = layer.coreValues.find(name);
                const double* d = w != nullptr ? std::get_if<double>(w) : nullptr;
                return d != nullptr ? *d : without;
            };
            glideMs = number("slideTime", glideMs);
            stringVibratoHz = number("vibratoRate", stringVibratoHz);
            stringVibratoOnsetMs = number("vibratoOnset", stringVibratoOnsetMs);
            break;
        }
    const bool withLanes = spec != nullptr && (!spec->pitch.empty() || !spec->vibrato.empty());
    const bool lever = instrument.strings.hasTremoloArm();
    // Stage 28c-2b (SF6 a, SF7 a, SK12 a): Expression — on the string only with a pickup, on
    // every other layer always
    std::optional<ExpressionPath> expression;
    if (spec != nullptr && (!spec->patternExpression.empty() || !spec->clipExpression.empty()))
        expression.emplace(rate, spec->patternExpression, spec->clipExpression);
    // 31e-2: the layer whose force the sympathetic resonance needs (only for a tone from planning, with a spec)
    const int sympatheticSlot = spec != nullptr ? sympatheticLayer(instrument) : -1;
    for (const Layer& layer : instrument.layers)
    {
        if (!layer.on) continue;
        // Stage 25c (S-L12 a): in a chain the tone of the string computes the string and what
        // follows it, the tones of the notes the layers with Own note
        if (spec != nullptr && spec->part != TonePart::All &&
            (layerFollowsString(layer) || slursNotes(layer)) != (spec->part == TonePart::Following))
            continue;
        // the layer sets in later and ends with the note; if the note is
        // shorter than the onset delay, a short stroke remains
        const double onsetMs = std::clamp(layer.onsetMs, 0.0, 1000.0);
        const auto onset = std::min<std::int64_t>(std::llround(onsetMs * rate / 1000.0), maximum - 2);
        const int tone = height + std::clamp(layer.offsetSemitones, -24, 24);
        const double hz = toneHz(tone);
        Envelope envelope = envelopeFor(layer, std::max(1.0, durationMs - onsetMs), rate);
        // Stage 34d (IK2-3 a): a core layer computes its tone in the core — a note with a velocity level,
        // held until the end of the envelope; after that it sounds for as long as the core says
        // (the hammer string: damper and string, not Release)
        const std::shared_ptr<const core_models::ToneCore> toneCore = toneCoreFor(layer);
        core_models::ToneJob job;
        // Stage 31c-7 (AW1 a, FT1 a): with a body the tone sounds through its response — it becomes
        // longer by the length of the response
        std::shared_ptr<const Sound> soundboardSound;
        std::int64_t afterSoundboard = 0;
        // Stage 34k-7e: a core with the body at the bridge computes its tone right here — its end follows from the
        // pressure (NK1 a)
        std::vector<float> atBridge;
        std::int64_t lead = 0;  // 36-9d: this layer begins so many frames before its onset
        if (toneCore && bridgeInJob(layer))
        {
            std::int64_t slot = maximum - onset;
            // RA1 a (S241): if the tone ends by damping (`endMs`), the core computes only up to there plus a reserve —
            // the rest would be dropped in `renderTone` anyway. The reserve covers the fade of `computeBridgeTone` and
            // the width of the resampler, so every value kept stays bit for bit as with the limit `kToneMaxSeconds`.
            if (spec != nullptr && spec->endMs > 0)
            {
                const std::int64_t toEnd = std::llround(spec->endMs * static_cast<double>(rate) / 1000.0) - onset +
                                             std::llround((kLimitAfterEndS + leadSecondsOf(layer)) * rate);
                slot = std::clamp<std::int64_t>(toEnd, 2, slot);
            }
            envelope.end = std::clamp<std::int64_t>(envelope.end, 1, std::max<std::int64_t>(1, slot - 1));
            atBridge = computeAtBridge(instrument, layer, *toneCore, tone, hz, spec, envelope.end, onset, slot, rate, lead);
            const auto soundingFrames = static_cast<std::int64_t>(atBridge.size() / 2);
            envelope.end = std::min(envelope.end, std::max<std::int64_t>(1, soundingFrames));
            envelope.out = std::max<std::int64_t>(0, soundingFrames - envelope.end);
        }
        else if (toneCore)
        {
            job = core_models::singleNote(tone, hz, spec != nullptr ? spec->velocityLevel : 0, envelope.end, 0, rate);
            // 34m-8 (BW1 a, BW2 a): Fall, Doit and Growl of the note (only a core with `blownArticulation` reads them)
            if (spec != nullptr)
            {
                job.seed = spec->seed;  // 34m-10d-1 (SA1 a): per occurrence
                job.startS = 0.001 * spec->startMs;  // 38-8
                core_models::ChainNote& n = job.notes.front();
                n.endGesture = (spec->articulations & kFall) != 0   ? core_models::EndGesture::Fall
                             : (spec->articulations & kDoit) != 0 ? core_models::EndGesture::Doit
                                                                     : core_models::EndGesture::None;
                n.growl = (spec->articulations & kGrowl) != 0;
                // 37-8e: tongue, sound and trill (only a core with `reedArticulation` reads them)
                n.staccato = (spec->articulations & kStaccato) != 0;
                n.slap = (spec->articulations & kSlap) != 0;
                n.flutter = (spec->articulations & kFlutterTongue) != 0;
                n.subtone = (spec->articulations & kSubtone) != 0;
                n.trill = spec->trill;
                // 34m-10h-3 (BH1 a): the slurred notes as links of the same chain — the end gesture belongs to the last one
                if (slursBlown(layer))
                    for (const ToneChange& w : spec->contour)
                    {
                        core_models::ChainNote& previous = job.notes.back();
                        const core_models::Frames start =
                            std::max<core_models::Frames>(std::llround(w.ms * static_cast<double>(rate) / 1000.0) - onset, previous.start + 1);
                        if (start >= previous.end) break;  // after the end of the tone: no more links
                        core_models::ChainNote link;
                        link.start = start;
                        link.end = previous.end;
                        link.note = std::clamp(w.height + tone - height, 0, 127);
                        link.hz = toneHz(link.note);
                        link.slur = w.glides ? core_models::Slur::Slide : w.soft ? core_models::Slur::Soft : core_models::Slur::Legato;
                        link.velocityLevel = w.velocityLevel;
                        link.growl = w.growl;
                        link.flutter = w.flutter;
                        link.subtone = w.subtone;
                        link.trill = w.trill;
                        link.staccato = std::exchange(previous.staccato, false);  // like the end gesture
                        link.endGesture = std::exchange(previous.endGesture, core_models::EndGesture::None);
                        previous.end = start;
                        job.notes.push_back(link);
                    }
            }
            // Stage 34h-5 (TM2 a): the fixed values of the core's lanes at the start of the tone (articulation of a
            // drum track or kit role) — before the tail, a roll extends it
            if (spec != nullptr)
                for (const CoreLaneValue& w : spec->coreTracks)
                    job.lanes.push_back(core_models::Lane{w.name.toStdString(), {core_models::LanePoint{0, w.value}}});
            // Stage 34j-7 (ZV3 a): a core with sustained excitation reads Expression, Pitch and Vibrato over time
            if (spec != nullptr && continuousExcitation(layer))
                appendContours(*spec, rate, onset, job, layer.vibratoCent);
            else if (const core_models::CoreType* type = spec != nullptr ? core_models::cores().type(layer.coreName.toStdString()) : nullptr; type != nullptr)
                appendDamper(*spec, type->info.damperLane, rate, onset, job);  // S306 (HP7-3 a)
            if (!layer.bodyRef.isEmpty())
                if (const std::shared_ptr<const SoundboardInSound> noiseFloor = soundboardFor(layer))
                {
                    soundboardSound = soundboardResponseFor(*noiseFloor, tone, rate);
                    // 31i-8 (LT2 a): the soundboard brakes the string
                    if (soundboardSound && core_models::cores().type(layer.coreName.toStdString())->stringLoadFrom) job.bridge = noiseFloor->bridge;
                }
            if (soundboardSound) afterSoundboard = soundboardReleaseTail(*soundboardSound, rate);
            envelope.out = toneCore->tail(job, maximum) + afterSoundboard;
        }
        envelope.out = std::min<std::int64_t>(envelope.out, maximum - onset - 1);
        if (onset + envelope.end + envelope.out > maximum)
            envelope.end = std::max<std::int64_t>(1, maximum - onset - envelope.out);
        const std::int64_t frames = envelope.end + envelope.out;
        one.assign(static_cast<std::size_t>(2 * frames), 0.0f);
        if (isStringLayer(layer))
        {
            StringPerformance performance = stringPerformanceFor(instrument, layer, tone, spec);
            const double stringHz = performance.tone == tone ? hz : toneHz(performance.tone);
            const double layerThickness = std::clamp(layer.stringVariation, 0.0, 1.0) * thickness;
            // Stage 25c: a tone with a contour or bend runs on a trajectory (Legato, Slide, Bend)
            std::optional<Trajectory> trajectory;
            // Stage 28c-2a (SF6 a): every string has Vibrato (the finger), Pitch only with a tremolo arm
            static const std::vector<TonePoint> kNone;
            const std::vector<TonePoint>& stringPitch = spec != nullptr && lever ? spec->pitch : kNone;
            const bool stringLanes = spec != nullptr && (!stringPitch.empty() || !spec->vibrato.empty());
            if (spec != nullptr && (!spec->contour.empty() || !spec->bend.empty() || stringLanes))
            {
                trajectory.emplace(layer, rate, layerThickness, performance.tone, std::clamp(layer.offsetSemitones, -24, 24),
                             spec->contour, spec->bend, instrument.strings.fretless);
                if (stringLanes)
                    trajectory->setLanes(rate, stringPitch, instrument.strings.tremoloArmDownHt, instrument.strings.tremoloArmUpHt,
                                      vibratoWithLayer(spec->vibrato, layer.vibratoCent), stringVibratoHz,
                                      stringVibratoOnsetMs);
                performance.kind.trajectory = &*trajectory;
                performance.kind.legatoLevel = std::clamp(layer.legatoLevel, 0.0, 1.0);
            }
            if (expression)
            {
                performance.kind.expression = &*expression;
                performance.kind.expressionFrom = onset;
            }
            if (layer.stringModel == StringModel::ExtendedKs)
                computeStringKs(layer, performance.tone, stringHz, envelope, rate, layerThickness, performance.kind, one);
            else
                computeStringWg(layer, stringHz, envelope, rate, layerThickness, instrument.strings.scaleLengthMm, performance.kind, one);
            if (performance.factor != 1.0)
                for (float& value : one) value = static_cast<float>(value * performance.factor);
        }
        else
        {
            // Stage 25c-4: Follow string — the pitch follows the path of the hand; Own note
            // plays the note as it is (also with a bend)
            std::optional<HandPath> hand;
            if (withContour && layer.followsString)
                hand.emplace(rate, tone, std::clamp(layer.offsetSemitones, -24, 24), spec->contour, spec->bend,
                             instrument.strings.fretless, glideMs);
            // Stage 28c-1b: the Pitch and Vibrato lanes of the pattern — the pitch up to
            // *Pitch range*, the vibrato with rate and onset of the layer, without a rate 5.5 Hz
            // without an onset delay (SK10 a)
            if (withLanes)
            {
                if (!hand) hand.emplace(rate, tone, 0, std::vector<ToneChange>{}, std::vector<ToneBend>{}, true, glideMs);
                // Stage 28c-2a (SF7 a): a layer with Follow string follows the string where the string
                // carries the lane — the vibrato always, Pitch with a tremolo arm within its limits;
                // without an arm it computes Pitch itself, with its own Pitch range
                const bool follows = layer.followsString && instrument.strings.isStringInstrument();
                const bool ownRate = layer.vibratoHz > 0.0;
                const double bottom = follows && lever ? instrument.strings.tremoloArmDownHt : layer.pitchRangeHt;
                const double top = follows && lever ? instrument.strings.tremoloArmUpHt : layer.pitchRangeHt;
                const double hz = follows ? stringVibratoHz : ownRate ? layer.vibratoHz : kVibratoHzDefault;
                const double vibratoOnset = follows ? stringVibratoOnsetMs : ownRate ? layer.vibratoOnsetMs : 0.0;
                hand->setLanes(rate, spec->pitch, bottom, top, vibratoWithLayer(spec->vibrato, layer.vibratoCent),
                                  hz, vibratoOnset);
            }
            const HandPath* path = hand ? &*hand : nullptr;
            if (toneCore && bridgeInJob(layer))
                std::copy_n(atBridge.begin(), std::min(atBridge.size(), one.size()), one.begin());
            else if (toneCore)
            {
                // Stage 34d: the core (the grand piano: `core::hammer::HammerCore`) — without a body the tone is
                // the same on both sides, with a body (31c-7) convolved with its response per listening point
                job.notes.front().end = envelope.end;
                job.frames = std::max<std::int64_t>(1, frames - afterSoundboard);
                std::vector<float> mono;
                toneCore->compute(job, mono);
                // 31e-2 (MS1 a): store the force of the layer that drives the sympathetic resonance for the windows of
                // that resonance
                if (soundboardSound && spec != nullptr && sympatheticSlot >= 0 &&
                    &layer == &instrument.layers[static_cast<std::size_t>(sympatheticSlot)])
                    storeForce(instrument, *spec, rate, mono, onset);
                if (soundboardSound)
                {
                    std::vector<float> stereo;
                    convolveWithSoundboard(mono, *soundboardSound, rate, stereo);
                    std::copy_n(stereo.begin(), std::min(stereo.size(), one.size()), one.begin());
                }
                else
                    for (std::size_t i = 0; i < mono.size(); ++i) one[2 * i] = one[2 * i + 1] = mono[i];
            }
            else if (layer.oscillation == Oscillation::String)
                computeString(layer, tone, hz, envelope, rate, one, path);  // Classic (S-K2 b)
            else if (layer.oscillation == Oscillation::Sample)
                computeSample(layer, tone, hz, envelope, rate, one, path);
            else if (layer.oscillation == Oscillation::WhiteNoise)
                computeWhiteNoise(layer, hz, envelope, rate, one, path);
            else if (layer.oscillation == Oscillation::Shape)
                computeShape(layer, hz, envelope, rate, one, path);
            else
                computeOscillation(layer, hz, envelope, rate, one, path);
            // Stage 28c-2b (SK12 a): a layer without a string takes the expression at the end — except a core with
            // sustained excitation (34j-7, SK4 a): there it is the wind and is already in the job
            // since 34k-8e (EX1 a): a core that plays the strings takes it only if it reads the lane — like a string
            // without a pickup (SF6 a)
            // 38-8 (FL38 a): an instrument that refuses the lane, like an organ, still fades with the curve of its clip
            std::optional<ExpressionPath> ofClip;
            if (spec != nullptr && !spec->clipExpression.empty() && coreRefusesLane(layer, core_models::lane::kExpression))
                ofClip.emplace(rate, std::vector<LevelPoint>{}, spec->clipExpression);
            const ExpressionPath* levels = ofClip ? &*ofClip : nullptr;
            if (expression && !(toneCore && continuousExcitation(layer)) &&
                !(corePlaysStrings(layer) && !coreReadsLane(layer, core_models::lane::kExpression)))
                levels = &*expression;
            if (levels != nullptr)
            {
                ExpressionPath::Reader reader(*levels);
                for (std::size_t i = 0; i + 1 < one.size(); i += 2)
                {
                    const auto level = static_cast<float>(reader.level(onset + static_cast<std::int64_t>(i / 2)));
                    one[i] *= level;
                    one[i + 1] *= level;
                }
            }
        }
        // the sound ends at zero — even if a filter behind the Envelope rings on
        // (the string and a core layer end by themselves; up to 34d the grand piano was a string)
        if (!isCoreLayer(layer) && layer.oscillation != Oscillation::String && filterAfterEnvelope(layer))
            fadeOut(one, rate);
        // Pan (stage 18): the law of lane and pattern. In the center every value stays
        // as it is — old instruments compute bit for bit as before.
        if (const double pan = std::clamp(layer.pan, -1.0, 1.0); pan != 0.0)
        {
            const auto left = static_cast<float>(std::min(1.0, 1.0 - pan));
            const auto right = static_cast<float>(std::min(1.0, 1.0 + pan));
            for (std::size_t i = 0; i + 1 < one.size(); i += 2)
            {
                one[i] *= left;
                one[i + 1] *= right;
            }
        }
        if (first && onset == 0)
        {
            sound.data.swap(one);  // a single layer: its values, unchanged
            sound.lead = lead;
            first = false;
            continue;
        }
        first = false;
        if (lead - onset > sound.lead)
        {
            // 36-9d: it begins before the others: they move back by the difference
            sound.data.insert(sound.data.begin(), static_cast<std::size_t>(2 * (lead - onset - sound.lead)), 0.0f);
            sound.lead = lead - onset;
        }
        const auto segment = static_cast<std::size_t>(2 * (sound.lead + onset - lead));
        if (sound.data.size() < segment + one.size()) sound.data.resize(segment + one.size(), 0.0f);
        for (std::size_t i = 0; i < one.size(); ++i) sound.data[segment + i] += one[i];
    }
    if (sound.data.empty())
    {
        // no layer on: as long as the note, silent
        const std::int64_t frames = std::min<std::int64_t>(std::max<std::int64_t>(1, std::llround(durationMs * rate / 1000.0)), maximum);
        sound.data.assign(static_cast<std::size_t>(2 * frames), 0.0f);
    }
    if (instrument.loudness != 1.0)
    {
        const auto loudness = static_cast<float>(std::clamp(instrument.loudness, 0.0, kInstrumentLoudnessMax));
        for (float& value : sound.data) value *= loudness;
    }
    return sound;
}

}  // namespace

Sound renderTone(const Instrument& instrument, int height, double durationMs, int rate)
{
    return renderToneOnString(instrument, height, durationMs, rate, -1);
}

bool carriesLane(const Instrument& instrument, ControlLane lane)
{
    const bool withStrings = instrument.strings.isStringInstrument();
    const auto anyLayer = [&](const auto& carries) {
        return std::any_of(instrument.layers.begin(), instrument.layers.end(),
                           [&](const Layer& s) { return s.on && carries(s); });
    };
    switch (lane)
    {
        case ControlLane::Sustain:
        case ControlLane::Sostenuto:
            if (isBowed(instrument)) return false;  // 36-8e (BO26 a): the bow has no pedal
            // Stage 28b: with strings the pedals hold only the layers with Own note
            return anyLayer([&](const Layer& s) { return !withStrings || !layerFollowsString(s); });
        case ControlLane::Expression:
            // Stage 28c-2b: on the string only with a pickup; since 34k-8e (EX1 a) on a core that plays the strings only
            // if it reads the lane (the acoustic string of the core has no pickup, SF6 a)
            return anyLayer([&](const Layer& s) {
                if (corePlaysStrings(s)) return coreReadsLane(s, core_models::lane::kExpression);
                if (coreRefusesLane(s, core_models::lane::kExpression)) return false;
                return !withStrings || !isStringLayer(s) || hasPickup(s);
            });
        case ControlLane::Vibrato:
            return anyLayer([](const Layer& s) {
                return corePlaysStrings(s) ? coreReadsLane(s, core_models::lane::kVibrato) : !coreRefusesLane(s, core_models::lane::kVibrato);
            });
        case ControlLane::Pitch:
            // Stage 28c-2a: on the string only with a tremolo arm; since 34k-8e on a core that plays the strings only if
            // it reads the lane (ZG2 a: no lever)
            return anyLayer([&](const Layer& s) {
                if (corePlaysStrings(s)) return coreReadsLane(s, core_models::lane::kPitch);
                if (coreRefusesLane(s, core_models::lane::kPitch)) return false;
                return !isStringLayer(s) || instrument.strings.hasTremoloArm();
            });
    }
    return false;
}

double instrumentPitchRangeHt(const Instrument& instrument)
{
    double range = 0.0;
    for (const Layer& s : instrument.layers)
    {
        if (!s.on) continue;
        if (!isStringLayer(s))
            range = std::max(range, std::clamp(s.pitchRangeHt, 0.0, kPitchRangeMax));
        else if (instrument.strings.hasTremoloArm())
            range = std::max({range, instrument.strings.tremoloArmDownHt, instrument.strings.tremoloArmUpHt});
    }
    return std::min(range, kPitchSemitonesMax);
}

std::vector<double> bodyImpulseResponse(BodyKind kind, int rate, int frames)
{
    Body body(kind, rate);
    if (!body.on() || frames <= 0) return {};
    std::vector<double> response(static_cast<std::size_t>(frames), 0.0);
    double largest = 0.0;
    for (std::size_t n = 0; n < response.size(); ++n)
    {
        response[n] = body.step(n == 0 ? 1.0 : 0.0);
        largest = std::max(largest, std::abs(response[n]));
    }
    if (largest > 0.0)
        for (double& value : response) value /= largest;
    return response;
}

Resonance pickupResonance(PickupKind kind, double cablePf)
{
    // per type: reference frequency, reference capacitance, Q factor (evidence in Instrument.hpp)
    double referenceHz = 0.0;
    double referencePf = 0.0;
    double qFactor = 0.0;
    if (kind == PickupKind::SingleCoil)
    {
        referenceHz = 3500.0;
        referencePf = 600.0;
        qFactor = std::pow(10.0, 4.0 / 20.0);  // +4 dB resonance peak, 20 lg Q
    }
    else if (kind == PickupKind::Humbucker)
    {
        referenceHz = 3000.0;
        referencePf = 450.0;
        qFactor = 1.83;
    }
    else
        return {};
    const double cable = std::isfinite(cablePf) ? std::clamp(cablePf, kCableMinPf, kCableMaxPf) : kCableDefaultPf;
    return {referenceHz * std::sqrt(referencePf / cable), qFactor};
}

Sound renderTone(const Instrument& instrument, const ToneSpec& tone, int rate)
{
    Sound sound = renderToneOnString(instrument, tone.height, tone.durationMs, rate, tone.stringIndex, &tone);
    if (tone.endMs <= 0 || rate <= 0) return sound;
    // damp (S-M3 a): silent by the end, the last milliseconds faded out; the end counts from the note, behind a lead (36-9d)
    const std::int64_t end = sound.lead + std::max<std::int64_t>(1, std::llround(tone.endMs * static_cast<double>(rate) / 1000.0));
    if (sound.frames() <= end) return sound;  // it ends by itself before that
    const std::int64_t fade = std::min<std::int64_t>(end, std::max<std::int64_t>(1, std::llround(kDampOutMs * rate / 1000.0)));
    const std::int64_t segment = end - fade;
    for (std::int64_t f = segment; f < end; ++f)
    {
        const auto factor = static_cast<float>(static_cast<double>(end - f) / static_cast<double>(fade + 1));
        sound.data[static_cast<std::size_t>(2 * f)] *= factor;
        sound.data[static_cast<std::size_t>(2 * f + 1)] *= factor;
    }
    sound.data.resize(static_cast<std::size_t>(2 * end));
    return sound;
}

std::vector<CoreSwitch> coreSwitches(const Instrument& instrument)
{
    // GS-5-1 (GS12 a): the lanes of the enabled core layers without the control lanes; the range from the spec
    // of the same name in the table (integer or number), otherwise a switch 0 … 1
    static const std::vector<std::string_view> controller = {core_models::lane::kExpression, core_models::lane::kPitch, core_models::lane::kVibrato,
                                                         core_models::lane::kBend};
    // 31f/31g (UF12 a, SF6 a): a pedal of the keyboard only where the equipment carries it — the grand piano Una corda,
    // the upright Soft and Practice
    const auto missingPedal = [&](const std::string& name) {
        const PedalKind kind = pedalFromName(QString::fromStdString(name));
        if (kind != PedalKind::UnaCorda && kind != PedalKind::Soft && kind != PedalKind::Moderator) return false;
        if (!instrument.keyboard) return false;  // without a keyboard spec as before
        const Keyboard& t = *instrument.keyboard;
        return t.left != kind && t.center != kind && t.right != kind;
    };
    std::vector<CoreSwitch> switchControl;
    for (const Layer& s : instrument.layers)
    {
        if (!s.on || !isCoreLayer(s)) continue;
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        if (type == nullptr) continue;
        for (const std::string& name : type->info.lanes)
        {
            if (std::find(controller.begin(), controller.end(), name) != controller.end()) continue;
            if (missingPedal(name)) continue;
            if (type->readsLane && !type->readsLane(s.coreValues, name)) continue;  // S304 (RG1 a): registers only on the
                                                                                    // harpsichord
            // 34m-10e (AT3-1 a): a line is not a switch
            if (std::any_of(type->info.lines.begin(), type->info.lines.end(), [&](const core_models::CoreLine& l) { return l.name == name; }))
                continue;
            CoreSwitch k{QString::fromStdString(name)};
            if (const core_models::ParameterSpec* a = core_models::findSpec(type->table, name);
                a != nullptr && (a->kind == core_models::ValueKind::Integer || a->kind == core_models::ValueKind::Number))
            {
                k.from = a->from;
                k.to = a->to;
                k.integer = a->kind == core_models::ValueKind::Integer;
                // 34m-8 (BW5 a): the value without a lane — that of the instrument, otherwise the default of the table
                const auto numberOf = [](const core_models::Value& w, double fallback) {
                    if (const auto* d = std::get_if<double>(&w)) return *d;
                    if (const auto* i = std::get_if<std::int64_t>(&w)) return static_cast<double>(*i);
                    return fallback;
                };
                k.defaultValue = numberOf(a->defaultValue, 0.0);
                if (const core_models::Value* w = s.coreValues.find(name)) k.defaultValue = numberOf(*w, k.defaultValue);
            }
            // S304 (RG1 a): the buff stop is in the table as the choice off / on
            else if (a != nullptr && a->kind == core_models::ValueKind::Choice && a->choices == std::vector<std::string>{"off", "on"})
            {
                const core_models::Value* w = s.coreValues.find(name);
                const auto* text = std::get_if<std::string>(w != nullptr ? w : &a->defaultValue);
                k.integer = true;
                k.defaultValue = text != nullptr && *text == "on" ? 1.0 : 0.0;
            }
            // 34m-8 (sketch S271): the names of the steps from the values of the instrument (mute: open and the kind
            // per mute)
            if (type->stepNames)
                for (const std::string& n : type->stepNames(s.coreValues, name)) k.steps.push_back(QString::fromStdString(n));
            if (!k.steps.empty()) k.to = std::min(k.to, static_cast<double>(k.steps.size() - 1));
            if (std::none_of(switchControl.begin(), switchControl.end(), [&](const CoreSwitch& x) { return x.name == k.name; }))
                switchControl.push_back(std::move(k));
        }
    }
    std::sort(switchControl.begin(), switchControl.end(), [](const CoreSwitch& a, const CoreSwitch& b) { return a.name < b.name; });
    return switchControl;
}

std::vector<CoreLineSpec> coreLines(const Instrument& instrument)
{
    // 34m-10e (AT3-1 a): the lines of the enabled core layers, the first one per name
    std::vector<CoreLineSpec> lines;
    for (const Layer& s : instrument.layers)
    {
        if (!s.on || !isCoreLayer(s)) continue;
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        if (type == nullptr) continue;
        for (const core_models::CoreLine& l : type->info.lines)
        {
            if (type->readsLane && !type->readsLane(s.coreValues, l.name)) continue;  // 38-8
            CoreLineSpec k{QString::fromStdString(l.name), l.from, l.to, l.defaultValue, QString::fromStdString(l.unit), QString::fromStdString(l.meaning)};
            if (std::none_of(lines.begin(), lines.end(), [&](const CoreLineSpec& x) { return x.name == k.name; }))
                lines.push_back(std::move(k));
        }
    }
    std::sort(lines.begin(), lines.end(), [](const CoreLineSpec& a, const CoreLineSpec& b) { return a.name < b.name; });
    return lines;
}

std::optional<HarpInfo> harpOf(const Instrument& instrument)
{
    static constexpr std::array<std::string_view, 7> kNames = {"pedalC", "pedalD", "pedalE", "pedalF", "pedalG", "pedalA", "pedalB"};
    for (const Layer& s : instrument.layers)
    {
        if (!s.on || !isCoreLayer(s)) continue;
        const core_models::Value* mechanism = s.coreValues.find("pedalMechanism");
        const auto* choice = mechanism != nullptr ? std::get_if<std::string>(mechanism) : nullptr;
        if (choice == nullptr || *choice != "harp" || !coreReadsLane(s, kNames.front())) continue;
        HarpInfo harp;
        for (std::size_t i = 0; i < kNames.size(); ++i)
            if (const core_models::Value* w = s.coreValues.find(kNames[i]))
                if (const auto* g = std::get_if<std::int64_t>(w)) harp.table[i] = std::clamp(static_cast<int>(*g), -1, 1);
        const auto whole = [&](std::string_view name, int defaultValue) {
            const core_models::Value* w = s.coreValues.find(name);
            const auto* g = w != nullptr ? std::get_if<std::int64_t>(w) : nullptr;
            return g != nullptr ? static_cast<int>(*g) : defaultValue;
        };
        harp.noteMin = whole("noteMin", 0);
        harp.noteMax = whole("noteMax", 127);
        return harp;
    }
    return std::nullopt;
}

std::optional<std::array<int, 7>> harpPedals(const Instrument& instrument)
{
    const std::optional<HarpInfo> harp = harpOf(instrument);
    return harp ? std::optional<std::array<int, 7>>(harp->table) : std::nullopt;
}

InstrumentInfo infoOf(const Instrument& instrument)
{
    InstrumentInfo info(instrument.strings, velocityLevelInName(instrument));
    info.switches = coreSwitches(instrument);
    info.lines = coreLines(instrument);  // 34m-10e (AT3-1 a)
    info.switchesOverTime = std::any_of(instrument.layers.begin(), instrument.layers.end(),
                                                [](const Layer& s) { return s.on && continuousExcitation(s); });  // 34m-8 (BW5 a)
    // 34m-8, 37-8e, 38-8: the ways of playing a blown note
    for (const Layer& s : instrument.layers)
    {
        if (!s.on || !isCoreLayer(s)) continue;
        const core_models::BlownWays w = blownWaysOf(s);
        for (const auto& [reads, bit] : {std::pair{w.endGesture, kFall | kDoit}, {w.growl, +kGrowl}, {w.staccato, +kStaccato}, {w.slap, +kSlap},
                                         {w.flutter, +kFlutterTongue}, {w.subtone, +kSubtone}})
            if (reads) info.blownWays |= bit;
        info.trills = info.trills || w.trill;
        if (info.unshaped.isEmpty()) info.unshaped = QString::fromStdString(w.none);
        if (info.sharedLane.isEmpty()) info.sharedLane = QString::fromStdString(core_models::cores().type(s.coreName.toStdString())->info.sharedLane);
    }
    // 34m-10h-3 (BH1 a): does a layer slur blown notes, which ones sound beside it, and which keys sound
    info.slurs = !instrument.strings.isStringInstrument() &&
                      std::any_of(instrument.layers.begin(), instrument.layers.end(), [](const Layer& s) { return s.on && slursNotes(s); });
    if (info.slurs)
    {
        info.ownLayers = std::any_of(instrument.layers.begin(), instrument.layers.end(),
                                               [](const Layer& s) { return s.on && !slursNotes(s) && !layerFollowsString(s); });
        for (const core_models::PlayableKey& t : corePlayableKeys(instrument)) info.soundingKeys.push_back(t.note);
    }
    info.harp = harpOf(instrument);  // GS-5-4, GS-5-5 (GS13 a, GS14 a)
    if (!instrument.strings.isStringInstrument()) info.bow = bowOf(instrument);  // 36-8e
    // 36-9d (BO38 a): how early its tones begin — the largest of the layers behind their onsets
    for (const Layer& s : instrument.layers)
        if (s.on) info.leadS = std::max(info.leadS, leadSecondsOf(s) - 0.001 * std::clamp(s.onsetMs, 0.0, 1000.0));
    if (info.bow)
    {
        info.soundingKeys.clear();
        for (int note = 0; note < 128; ++note)
            if (std::any_of(info.bow->strings.begin(), info.bow->strings.end(),
                            [note](const core_models::BowedStringRange& s) { return note >= s.openNote && note <= s.openNote + s.highest; }))
                info.soundingKeys.push_back(note);
    }
    info.sympatheticResonance = sympatheticInfo(instrument);  // 31e-2 (UF8 a, MS1 a)
    info.noises = noiseInfo(instrument);  // S303 (GR2 a)
    info.randomPerOccurrence = std::any_of(instrument.layers.begin(), instrument.layers.end(), [](const Layer& s) {
        if (!s.on || !isCoreLayer(s)) return false;
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        return type != nullptr && type->randomPerOccurrenceFrom && type->randomPerOccurrenceFrom(s.coreValues);
    });  // 34m-10d-1 (SA1 a)
    // 34m-10f-3: the flow law of the first enabled core layer that has one
    for (const Layer& s : instrument.layers)
    {
        if (!s.on || !isCoreLayer(s)) continue;
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        if (type == nullptr || !type->flowLawFrom) continue;
        core_models::FlowLaw law = type->flowLawFrom(s.coreValues);
        if (!law) continue;
        info.flow = FlowInfo{std::make_shared<const core_models::FlowLaw>(std::move(law)),
                                       QString::fromStdString(type->info.breathLine)};
        if (type->reedAirLawsFrom) info.flow->reed = std::make_shared<const core_models::ReedAirLaws>(type->reedAirLawsFrom(s.coreValues));  // 37-8e
        break;
    }
    // 34m-10f-5 (ST1 a): the spread of the intonation of the first enabled core layer that has one — only with a line
    for (const Layer& s : instrument.layers)
    {
        if (!s.on || !isCoreLayer(s)) continue;
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        if (type == nullptr || !type->spreadLawFrom || type->info.spreadLine.empty()) continue;
        core_models::SpreadLaw law = type->spreadLawFrom(s.coreValues);
        if (!law) continue;
        info.spread = SpreadInfo{std::make_shared<const core_models::SpreadLaw>(std::move(law)),
                                          QString::fromStdString(type->info.spreadLine)};
        break;
    }
    // S306 (HP7-3 a): the layers whose damper follows the *Sustain* lane
    std::vector<std::pair<int, core_models::DamperLaw>> damper;  // offset of the layer, law
    bool other = false;
    QString damperLane;
    for (const Layer& s : instrument.layers)
    {
        if (!s.on) continue;
        const core_models::CoreType* type = isCoreLayer(s) ? core_models::cores().type(s.coreName.toStdString()) : nullptr;
        core_models::DamperLaw law = type != nullptr && type->damperLawFrom && !type->info.damperLane.empty() ? type->damperLawFrom(s.coreValues) : nullptr;
        if (!law)
        {
            other = true;
            continue;
        }
        damperLane = QString::fromStdString(type->info.damperLane);
        damper.emplace_back(std::clamp(s.offsetSemitones, -24, 24), std::move(law));
    }
    if (!damper.empty())
        info.damper = DamperInfo{std::make_shared<const core_models::DamperLaw>([damper = std::move(damper)](int height, int velocityLevel) {
                                                 double s = 0.0;
                                                 for (const auto& [offset, law] : damper) s = std::max(s, law(height + offset, velocityLevel));
                                                 return s;
                                             }),
                                             damperLane, other};
    return info;
}

InstrumentLookup instrumentInfo()
{
    auto remembered = std::make_shared<std::map<QString, InstrumentInfo>>();
    return [remembered](const QString& soundRef) {
        auto place = remembered->find(soundRef);
        if (place == remembered->end())
        {
            Instrument instrument;
            InstrumentInfo info;
            if (fetchInstrument(soundRef, instrument)) info = infoOf(instrument);
            place = remembered->emplace(soundRef, std::move(info)).first;
        }
        return place->second;
    };
}

}  // namespace lumi::loop
