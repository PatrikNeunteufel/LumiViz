/**
 * @file Instrument.cpp
 * @brief Loop: gerechnete Instrumente (Stufe 9)
 */

#include "loop/Instrument.hpp"

#include "loop/Once.hpp"

#include "loop/Soundboard.hpp"      // der Resonanzboden im Klang (Stufe 31c-7)
#include "loop/CoreFile.hpp"  // coreParams einer Kern-Schicht (Stufe 34d)

#include "InstrumentModels/Cores.hpp"  // die eingebauten Kerne (BK1 a)

#include "InstrumentCore/Checksum.hpp"  // der Abdruck der Werte eines Kerns (tonkernFuer)
#include "InstrumentCore/Resampler.hpp"    // die feste Rate eines Kerns (RU1 a)
#include "loop/Kit.hpp"
#include "loop/Noises.hpp"
#include "loop/SympatheticResonance.hpp"  // die Kraft fuer das Mitschwingen (31e-2)
#include "loop/StringPlan.hpp"  // kAbdaempfenMs (Stufe 23b)
#include "loop/BridgeTone.hpp"     // der Koerper am Steg (Stufe 34k-7e)
#include "loop/Sample.hpp"
#include "loop/Piecewise.hpp"  // die Expression im Ton (Stufe 28c-2b)
#include "loop/ToneState.hpp"     // LS1 a: Abbruch mitten im Ton
#include "shape/Contour.hpp"   // die Farbe einer Shape-Schicht (Stufe 20d)
#include "shape/ToneShape.hpp"  // die Schwingung Form (Stufe 19c)

#include <QDir>
#include <QFile>
#include <QFileInfo>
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
#include <map>
#include <memory>
#include <mutex>
#include <optional>

namespace lumi::loop
{

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr int kTableSize = 2048;        ///< Abtastwerte eines Wellenzugs
constexpr int kPartialsMax = 512;  ///< mehr traegt die Tafel nicht sauber
constexpr double kLevel = 0.5;      ///< Luft nach oben: ein Akkord addiert sich (Entscheid L6 a)
/// Die hoechste Spitze eines Saitentons bei Lautstaerke 1, vor dem Signal path —
/// die Grenze der Bemessung eines magnetischen Tonabnehmers (Entscheid S-K11 a).
constexpr double kStringPeakMax = 0.9;

/// Der Anteil des k-ten Teiltons (k ab 1) an der Schwingung.
double partial(const Layer& layer, int k)
{
    switch (layer.oscillation)
    {
    case Oscillation::Sinus:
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
    case Oscillation::Form:
        break;  // kein Wellenzug: die Saite, die Aufnahme, das Rauschen und die Form rechnen eigens
    }
    return 0.0;
}

/// Ein Wellenzug der Schwingung, ohne Teiltoene ueber `hoechsterTeilton`, auf
/// den Betrag 1 gebracht. Ein Wert mehr als `kTafel`: der erste noch einmal.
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

/// Die Huellkurve: Anstieg, Abfall auf `halten`, nach dem Ende der Note der
/// Ausklang — der am letzten Abtastwert bei null ankommt.
struct Envelope
{
    double rise = 1.0;   ///< in Abtastwerten
    double falloff = 1.0;    ///< Zeitkonstante des Abfalls
    double hold = 1.0;
    std::int64_t end = 0;  ///< hier endet die Note
    std::int64_t out = 1;   ///< so lang ist der Ausklang
    double releaseTail = 1.0;  ///< seine Zeitkonstante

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
    const double jeMs = rate / 1000.0;
    Envelope h;
    h.rise = std::max(1.0, layer.attackMs * jeMs);
    h.falloff = std::max(1.0, layer.decayMs * jeMs / 3.0);
    h.hold = std::clamp(layer.hold, 0.0, 1.0);
    h.end = std::max<std::int64_t>(1, std::llround(durationMs * jeMs));
    h.out = std::max<std::int64_t>(1, std::llround(std::max(5.0, layer.releaseMs) * jeMs));
    h.releaseTail = std::max(1.0, static_cast<double>(h.out) / 4.0);
    return h;
}

/// Der Verzerrer: formt den Augenblickswert um, ohne Gedaechtnis. Der Betrag
/// bleibt bei hoechstens 1; mit `staerke` gegen 0 geht er in nichts ueber.
struct Distortion
{
    double strength = 0.0;  ///< 0 = aus
    double norm = 1.0;

    explicit Distortion(double distortion)
    {
        strength = 8.0 * std::clamp(distortion, 0.0, 1.0);
        if (strength > 0.0) norm = 1.0 / std::tanh(strength);
    }
    [[nodiscard]] double at(double value) const { return strength > 0.0 ? std::tanh(strength * value) * norm : value; }
};

/// Der Filter einer Schicht fuer eine Seite des Tons (Stufe 11e).
///
/// Ein **Tiefpass ohne Resonanz** ist der Filter bis Stufe 11d, unveraendert:
/// zwei Stufen erster Ordnung hintereinander — jedes Instrument von frueher
/// ergibt dieselben Werte. Alles andere rechnet ein Biquad (die Formeln des
/// Kits, `make_kit.py`): Hochpass, Bandpass mit gleichbleibender Spitze, und
/// der Tiefpass mit Resonanz. Die Guete waechst mit `resonanz` von 0,707
/// (keine Betonung) bis rund 11; bei Tiefpass und Hochpass wird der Ton dabei
/// leiser gestellt, damit die Spitze an der Grenze nicht davonlaeuft.
struct Filter
{
    Filter(const LayerFilter& values, int rate) : m_art(values.art), m_rate(rate), m_an(values.partial > 0.0)
    {
        const double resonance = std::isfinite(values.resonance) ? std::clamp(values.resonance, 0.0, 1.0) : 0.0;
        m_old = m_art == FilterArt::LowPass && resonance <= 0.0;
        m_qFactor = kNeutralQFactor * std::exp2(4.0 * resonance);
        if (m_art != FilterArt::Bandpass) m_loudness = 1.0 / std::sqrt(m_qFactor / kNeutralQFactor);
    }
    [[nodiscard]] bool an() const { return m_an; }
    /// Ein Abtastwert durch den Filter; `grenzeHz` darf sich von Wert zu Wert aendern.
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
            // nur neu rechnen, wenn die Grenze sich bewegt hat (Envelope)
            m_limit = limitHz;
            const double w = 2.0 * kPi * limitHz / m_rate;
            const double alpha = std::sin(w) / (2.0 * m_qFactor);
            const double c = std::cos(w);
            const double a0 = 1.0 + alpha;
            switch (m_art)
            {
            case FilterArt::LowPass:
                m_b0 = (1.0 - c) / 2.0 / a0;
                m_b1 = (1.0 - c) / a0;
                m_b2 = m_b0;
                break;
            case FilterArt::HighPass:
                m_b0 = (1.0 + c) / 2.0 / a0;
                m_b1 = -(1.0 + c) / a0;
                m_b2 = m_b0;
                break;
            case FilterArt::Bandpass:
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
    FilterArt m_art;
    int m_rate;
    bool m_an;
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

/// Pitch sweep (Stufe 11d): das Verhaeltnis zur Tonhoehe der Note, je
/// Abtastwert. Die Frequenz laeuft von ihrem Start auf die der Note zu —
/// `f = ziel + (start − ziel) · e^(−t/τ)`, wie der Gleitton des Kits
/// (`asset/loop/kit/make_kit.py`); τ ist ein Drittel der Zeit, wie bei Decay.
struct TonePath
{
    double more = 0.0;  ///< um so viel liegt der Start ueber der Note, als Anteil; 0 = aus
    double tau = 1.0;   ///< in Abtastwerten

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
    /// Das groesste Verhaeltnis, das vorkommt (am Anfang einer fallenden Note).
    [[nodiscard]] double highest() const { return std::max(1.0, 1.0 + more); }

private:
    static double inRange(double value, double from, double to) { return std::isfinite(value) ? std::clamp(value, from, to) : 0.0; }
};

/// Der Weg der Tonhoehe eines Tons mit Verlauf oder Bend (Stufe 25c; seit 25c-4 aus
/// der `Bahn` geloest, damit jede Schicht mit *Follow string* ihm folgt; seit 34k-8c,
/// ZG3 b, in `InstrumentCore` als `kern::Handweg` — hier nur die Umrechnung der
/// Millisekunden in Frames, wie vorher mit `llround(ms · rate / 1000)`, Bit fuer Bit).
class HandPath : public core_models::HandPath
{
public:
    /// `kopfTon` ist die Tonhoehe am Anschlag, `versatz` kommt auf jede Hoehe des
    /// Verlaufs dazu (Transpose der Schicht).
    HandPath(int rate, int headTone, int offset, const std::vector<ToneChange>& contour,
            const std::vector<ToneBend>& bend, bool fretless, double msPerSemitone)
        : core_models::HandPath(static_cast<double>(rate), headTone, changesFrom(rate, offset, contour), bendFrom(rate, bend), fretless,
                        msPerSemitone)
    {
    }

    /// Die Spuren Pitch und Vibrato des Musters (Stufe 28c-1b): die Tonhoehe in Cent,
    /// gekappt auf −`untenHt` … +`obenHt` Halbtoene (*Pitch range*, SK3 a; an der Saite
    /// der Vibratohebel, SK11 a), und die Tiefe des Vibratos in Cent mit `vibratoHz` und
    /// dem Einsatz der Schicht (SF4 a, SK10 a).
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

/// Der Weg des Tons einer Schicht fuer eine Seite (Stufe 16b; Entscheide Patrik
/// S117, K1 a und K2 a): die Bausteine der Reihe, von vorn nach hinten — jeder
/// Filter mit eigenem Gedaechtnis, Drive, und die Stelle, an der die Huellkurve
/// den Ton formt. Ein offener Filter (Cutoff 0) und ein Drive mit 0 tun nichts
/// und kommen nicht vor. Fuer die Reihe Filter, Drive, Envelope ergibt das Wert
/// fuer Wert, was bis Stufe 16a fest gerechnet wurde.
class FilterChain
{
public:
    /// `mitFilter` = false: die Saite klingt von selbst aus und hatte nie einen
    /// Filter — sie ueberspringt die Filter der Reihe weiter.
    FilterChain(const Layer& layer, int rate, bool withFilter = true) : m_limitMax(rate * 0.45)
    {
        bool envelope = false;
        for (const LayerEffectBlock& effectBlock : layer.series)
        {
            if (const auto* filter = std::get_if<LayerFilter>(&effectBlock))
            {
                if (withFilter && filter->partial > 0.0) m_steps.push_back(VelocityLevel{Art::Filter, Filter(*filter, rate), Distortion(0.0), filter->partial, filter->envelope});
            }
            else if (const auto* drive = std::get_if<LayerDrive>(&effectBlock))
            {
                if (drive->value > 0.0) m_steps.push_back(VelocityLevel{Art::Drive, Filter(LayerFilter{}, rate), Distortion(drive->value), 0.0, 0.0});
            }
            else if (!envelope)
            {
                envelope = true;
                m_steps.push_back(VelocityLevel{Art::Envelope, Filter(LayerFilter{}, rate), Distortion(0.0), 0.0, 0.0});
            }
        }
        // eine Reihe ohne Envelope gibt es nach `richteReihe` nicht — sonst formt sie am Ende
        if (!envelope) m_steps.push_back(VelocityLevel{Art::Envelope, Filter(LayerFilter{}, rate), Distortion(0.0), 0.0, 0.0});
    }
    /// Ein Abtastwert durch die Reihe. `h` ist die Huellkurve an dieser Stelle (sie oeffnet
    /// auch jeden Filter, gleich wo er steht), `hz` die Tonhoehe, der die Filter folgen.
    [[nodiscard]] double at(double value, double h, double hz)
    {
        for (VelocityLevel& velocityLevel : m_steps)
        {
            switch (velocityLevel.art)
            {
            case Art::Filter:
                value = velocityLevel.filter.at(value, std::clamp(hz * (velocityLevel.partial + velocityLevel.envelope * h), 40.0, m_limitMax));
                break;
            case Art::Drive:
                value = velocityLevel.distortion.at(value);
                break;
            case Art::Envelope:
                value *= h;
                break;
            }
        }
        return value;
    }

private:
    enum class Art
    {
        Filter,
        Drive,
        Envelope,
    };
    struct VelocityLevel
    {
        Art art;
        Filter filter;
        Distortion distortion;
        double partial;  ///< nur Filter: Cutoff
        double envelope;   ///< nur Filter: Filter envelope
    };
    double m_limitMax;
    std::vector<VelocityLevel> m_steps;
};

/// Steht in der Reihe ein Filter, der rechnet, hinter der Envelope? Dann schwingt er nach,
/// wenn die Huellkurve schon bei null ist — der Ton endete nicht mehr bei null.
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

/// Die letzten Millisekunden eines Tons geradlinig auf null fuehren.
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

/// `hand` (Stufe 25c-4): die Tonhoehe folgt der Saite (*Follow string*); nullptr = sie
/// bleibt, Bit fuer Bit wie bisher. Dasselbe bei den anderen Schwingungsarten.
void computeOscillation(const Layer& layer, double hz, const Envelope& envelope, int rate, std::vector<float>& data,
                      const HandPath* hand = nullptr)
{
    const auto frames = static_cast<std::int64_t>(data.size() / 2);
    const TonePath path(layer, rate);
    // Vibrato und Verstimmung heben den Ton leicht: etwas Abstand zur halben Abtastrate.
    // Eine fallende Note beginnt hoeher: die Tafel traegt nur, was auch dort darunter bleibt.
    // Folgt sie der Saite, auch was der hoechste Griff und der Bend erreichen.
    const double handHighest = hand != nullptr ? hand->highest() : 1.0;
    const int highest = std::clamp(static_cast<int>(rate / 2.0 / (hz * 1.06 * path.highest() * handHighest)), 1, kPartialsMax);
    const std::vector<float> table = waveTrain(layer, highest);
    const int voices = std::clamp(layer.voices, 1, 3);
    std::array<double, 3> ratio = {1.0, 1.0, 1.0};
    std::array<double, 3> phase = {0.0, 0.33, 0.67};  // fest: derselbe Ton ergibt dieselben Werte
    if (voices == 2) ratio = {std::exp2(-layer.detuneCent / 1200.0), std::exp2(layer.detuneCent / 1200.0), 1.0};
    if (voices == 3) ratio = {1.0, std::exp2(-layer.detuneCent / 1200.0), std::exp2(layer.detuneCent / 1200.0)};
    const double perVoice = 1.0 / std::sqrt(static_cast<double>(voices));

    const double onset = std::max(1.0, layer.vibratoOnsetMs * rate / 1000.0);
    // fuehrt die Spur Vibrato (Stufe 28c-1b), schweigt das der Schicht: die Spur setzt die Tiefe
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

/// Den Ring fuer eine `Bahn` (Stufe 25c) oder eine folgende Saite *Classic* (25c-4)
/// vergroessern: jeder Wert behaelt sein Alter — was q Abtastwerte zurueck lag,
/// liegt danach ebenso weit zurueck.
std::vector<double> enlargeRing(const std::vector<double>& ring, std::size_t newSize)
{
    const std::size_t old = ring.size();
    if (newSize <= old) return ring;
    std::vector<double> fresh(newSize, 0.0);
    for (std::size_t q = 0; q < old; ++q) fresh[(newSize - q) % newSize] = ring[(old - q) % old];
    return fresh;
}

/// Die gezupfte Saite (Karplus-Strong): ein Stoss Rauschen laeuft durch eine
/// Verzoegerung von einer Schwingung Laenge und wird bei jedem Umlauf weicher
/// und leiser. Folgt sie der Saite (`hand`, Stufe 25c-4), aendert sich die Laenge des Umlaufs mit der
/// Tonhoehe, der Verlust je Umlauf mit ihr; der Stoss bleibt derselbe.
void computeString(const Layer& layer, int height, double hz, const Envelope& envelope, int rate,
                 std::vector<float>& data, const HandPath* hand = nullptr)
{
    const auto frames = static_cast<std::int64_t>(data.size() / 2);
    FilterChain series(layer, rate, false);  // ohne die Filter: die Saite hatte nie einen
    // das Mitteln zweier Werte verzoegert um einen halben Abtastwert
    const double delay = std::max(2.0, rate / hz - 0.5);
    std::size_t size = static_cast<std::size_t>(delay) + 4;
    std::vector<double> ring(size, 0.0);
    // der Stoss: Rauschen aus einer festen Folge je Tonhoehe
    std::uint32_t sequence = 12345u + static_cast<std::uint32_t>(height) * 7919u;
    double whiteNoiseBefore = 0.0;
    for (double& value : ring)
    {
        sequence = sequence * 1664525u + 1013904223u;
        const double whiteNoise = static_cast<double>(sequence >> 8) / 8388608.0 - 1.0;
        value = 0.5 * (whiteNoise + whiteNoiseBefore);
        whiteNoiseBefore = whiteNoise;
    }
    // der Verlust je Umlauf so, dass alle Tonhoehen aehnlich lang klingen
    // (`saiteDaempfung` gilt bei 220 Hz)
    const double damping = std::clamp(layer.stringDamping, 0.9, 0.9999);
    const double perRoundTrip = std::exp(std::log(damping) * 220.0 / hz);
    const double level = kLevel * layer.loudness;
    const double rise = std::max(1.0, layer.attackMs * rate / 1000.0);
    // der laengste Umlauf, der vorkommt: der Ring waechst, jeder Wert behaelt sein Alter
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

        // die Saite klingt von selbst aus; die Huelle nimmt nur Einsatz und Ende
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

/// Wie weit ein Filter mit dem Frequenzgang `h` (bei der Kreisfrequenz `w`, je
/// Abtastwert) den Ton verzoegert, in Abtastwerten.
double phaseDelay(std::complex<double> h, double w)
{
    return -std::arg(h) / w;
}

/// Ein Tiefpass erster Ordnung (1 + a) / (1 + a z^-1), a in (−1, 0]: bei 0
/// laesst er alles, je kleiner a, desto mehr nimmt er den Hoehen. Bei DC 1.
std::complex<double> firstOrderLowPass(double a, double w)
{
    return (1.0 + a) / (1.0 + a * std::polar(1.0, -w));
}

/// Ein Allpass erster Ordnung (a + z^-1) / (1 + a z^-1).
std::complex<double> firstOrderAllpass(double a, double w)
{
    const std::complex<double> z1 = std::polar(1.0, -w);
    return (a + z1) / (1.0 + a * z1);
}

/// Der Umlauf einer Saite *Extended KS* oder *Waveguide* (Stufe 23c, 23d):
/// der Verlust- und der Steifheitsfilter, wie sie in der Saitensynthese
/// ueblich entworfen werden (Vaelimaeki u. a.), und die Laenge der Verzoegerung.
///
/// - ein **Tiefpass erster Ordnung mit Verstaerkung** (Verlust): der Grundton
///   faellt in *Ring time* um 60 dB, Toene bei 2 kHz in *Ring time* mal
///   10^(−2 · High damping) — beides gleich bei jeder Tonhoehe;
/// - **acht Allpaesse** (Steifheit): sie lassen hohe Teiltoene schneller
///   umlaufen; eingestellt so, dass der achte Teilton liegt, wo ihn die
///   Inharmonizitaet B = 0,001 · Stiffness² hinlegt (f_n = n f_1 √(1 + B n²)).
///
/// Die Verzoegerung ist um die Laufzeit der Filter beim Grundton kuerzer — so
/// stimmt die Tonhoehe. Bei keiner Frequenz waechst der Ton im Umlauf.
/// `dicke`, 0 … 1 (String variation): macht die Saite dunkler und steifer.
struct RoundTrip
{
    static constexpr int kAllPasses = 8;
    double a = 0.0;             ///< Tiefpass des Verlusts
    double gain = 1.0;  ///< je Umlauf
    double fundamentalPerRoundTrip = 1.0; ///< so viel bleibt dem Grundton je Umlauf (das Ziel aus Ring time)
    double c = 0.0;             ///< Allpaesse der Steifheit; 0 = keine
    double delay = 2.0;        ///< Laenge der Verzoegerung, in Abtastwerten
    std::size_t size = 6;    ///< Platz im Ring
    [[nodiscard]] bool withAllpass() const { return c != 0.0; }
};

RoundTrip designRoundTrip(const Layer& layer, double hz, int rate, double thickness)
{
    RoundTrip u;
    const double period = rate / hz;
    const double w0 = 2.0 * kPi * hz / rate;

    // --- Verlust: Ziel je Umlauf beim Grundton und bei 2 kHz (hoeher, wenn der Ton es ist)
    const double seconds = std::clamp(layer.ringSeconds, kRingSecondsMin, kRingSecondsMax);
    const double treble = std::clamp(layer.highDamping + 0.4 * thickness, 0.0, 1.0);
    const double targetFundamental = std::pow(10.0, -3.0 / (hz * seconds));
    u.fundamentalPerRoundTrip = targetFundamental;
    const double highHz = std::min(0.45 * rate, std::max(2000.0, 1.5 * hz));
    const double highW = 2.0 * kPi * highHz / rate;
    const double targetHigh = std::pow(10.0, -3.0 / (hz * seconds * std::pow(10.0, -2.0 * treble)));
    // a so, dass der Tiefpass bei 2 kHz gegen den Grundton um zielHoch / zielGrund faellt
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
    // die Verstaerkung: der Grundton trifft sein Ziel — hoechstens knapp unter 1, auch bei DC
    u.gain = std::min(0.99995, targetFundamental / std::abs(firstOrderLowPass(a, w0)));

    // --- Steifheit: acht Allpaesse mit gleichem c; der Bezugsteilton liegt unter der Bandgrenze
    const double stiffness = std::clamp(layer.stiffness + 0.4 * thickness, 0.0, 1.0);
    const double inharmonic = 0.001 * stiffness * stiffness;
    const int reference = std::min(8, static_cast<int>(0.45 * kPi / w0));
    // die Laufzeit der Filter beim Grundton, und daraus die Laenge der Verzoegerung
    const auto filterPhaseDelay = [&](double coefficient, double w) {
        return phaseDelay(firstOrderLowPass(a, w), w) + RoundTrip::kAllPasses * phaseDelay(firstOrderAllpass(coefficient, w), w);
    };
    const auto delayFor = [&](double coefficient) { return period - filterPhaseDelay(coefficient, w0); };
    if (inharmonic > 0.0 && reference >= 2)
    {
        // die Phase eines Umlaufs: Verzoegerung plus Filter; ein Teilton liegt, wo sie 2 pi n ist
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
        // die Verzoegerung darf nicht unter zwei Abtastwerte fallen: so weit geht c hoechstens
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

/// Die Glaettung des Anschlags beim *Tapping* (Stufe 24c): ein Finger braucht
/// rund 0,5 ms auf den Bund — ein Tiefpass bei 1/(pi · 0,5 ms) ≈ 640 Hz
/// (abgeleitet von Claude, S134: Saitenlage 1,5 mm und 3 m/s Fingertempo nach der
/// Simulation von Bilbao und Torin, DAFx-14, S. 7 — keine Messung).
inline constexpr double kTappingSmoothingHz = 640.0;

/// Zweimal ein Tiefpass erster Ordnung mit der Grenze nach der Haerte des
/// Anschlags (Pluck): vom Doppelten bis zum Achtzigfachen des Grundtons; beim
/// *Tapping* `kTappingGlaettenHz`. 0 = er laesst alles (die Grenze liegt ueber
/// der Bandgrenze).
double smoothingFor(const Layer& layer, double hz, int rate, bool tapping = false)
{
    const double hardness = std::clamp(layer.pluckHardness, 0.0, 1.0);
    const double limitHz = tapping ? kTappingSmoothingHz : hz * 2.0 * std::pow(40.0, hardness);
    return limitHz >= 0.45 * rate ? 0.0 : std::exp(-2.0 * kPi * limitHz / rate);
}

/// Ohne Gleichanteil und gleich laut wie der Stoss von Classic (Effektivwert 1/sqrt(6)).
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

/// Ein Daempfer an einem Punkt der Saite (Stufe 24c, S-W6 a): der Handballen
/// bei *Palm mute*, der Finger auf dem Knoten bei *Harmonic*. Nach Pakarinen
/// (EUSIPCO 2005, Gl. 2 und 3: ein Widerstand R an einem Serienknoten zweier
/// gleicher Saitenstuecke Z0): durch geht 2/(2 + rho), zurueck kommt
/// −rho/(2 + rho), rho = R/Z0.
struct PointDamper
{
    double place = 0.5;  ///< Anteil der schwingenden Saite vom Steg aus
    double rho = 0.0;  ///< R/Z0
};

/// Eine Saite, deren Laenge oder Spannung sich waehrend des Klingens aendert
/// (Stufe 25c, S-L1 a bis S-L11 a): Legato, Slide, Bend. Je Abtastwert sagt
/// `stand`, wie lang der Umlauf ist, welche Filter gelten und mit welchem Faktor
/// zurueckgeschrieben wird.
///
/// - **Tonhoehe der Hand und Bend:** der `Handweg` mit `Slide time` der Saite.
/// - **Filter:** je gegriffener Tonhoehe ein eigener Umlauf (`entwerfeUmlauf`); im
///   Slide dazwischen gemischt, nach einem Sprung in `kWechselMs` (von Claude
///   gesetzt: ein rekursiver Filter knackt, wenn seine Werte springen — Valimaki
///   1995 S. 117).
/// - **Faktor beim Schreiben (S-L8 a):** fuer Auslenkungswellen g = 1 bei Laenge und
///   Sprung, beim Bend die Amplitude mit √(Verzoegerung); im Slide der Mehrverlust
///   `kSlideVerlustDb` ueber die Gleitdauer.
class Trajectory
{
public:
    /// Wo ein Legato die Saite neu anregt (S-L11 a).
    struct Excitation
    {
        std::int64_t frame = 0;
        bool hammer = true;  ///< Hammer-on (hoeher); sonst Pull-off
        double beta = 0.0;   ///< Anteil der neuen Laenge vom Sattel her
    };
    struct Revision
    {
        double delay = 2.0;
        double a = 0.0;
        double gain = 1.0;
        double c = 0.0;
        double writeFactor = 1.0;
    };
    /// Der Mehrverlust eines Slide (S-L8 a; IDMT-SMT-Guitar, Median, Recherche 25 §3).
    static constexpr double kSlideLossDb = 2.0;
    /// So lange gleiten die Filter nach einem Sprung zum neuen Satz (von Claude gesetzt).
    static constexpr double kChangeMs = 1.0;

    Trajectory(const Layer& layer, int rate, double thickness, int headTone, int offset, const std::vector<ToneChange>& contour,
         const std::vector<ToneBend>& bend, bool fretless)
        : m_rate(rate), m_path(rate, headTone, offset, contour, bend, fretless, layer.glideMsPerSemitone)
    {
        const auto newTone = [&](int tone) {
            const double hz = toneHz(tone);
            const RoundTrip u = designRoundTrip(layer, hz, rate, thickness);
            m_roundTrips.push_back(u);
            m_filterDelay.push_back(rate / hz - u.delay);  // die Laufzeit der Filter beim Grundton
            m_size = std::max(m_size, u.size + 8);
        };
        newTone(headTone);
        for (const HandPath::Section& ab : m_path.sections())
        {
            newTone(ab.to);
            if (!ab.glides && ab.to != ab.from)
                m_excitations.push_back({ab.arrival, ab.to > ab.from, ab.to > ab.from ? kPluckPositionMin
                                                                                       : std::clamp(1.0 - std::exp2(-std::abs(ab.to - ab.from) / 12.0),
                                                                                                    kPluckPositionMin, kPluckPositionMax)});
        }
    }

    /// Stufe 28c-2a: die Spuren Pitch (nur mit Vibratohebel, gekappt auf seine Grenzen) und
    /// Vibrato ueber die Spannung. Ein Hebel senkt den Ton unter alles, was die Noten
    /// greifen: der Ring waechst mit dem tiefsten Stand.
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
        // der Bend (S-L14 a): es gilt der Verlust der gebogenen Hoehe — der Gewinn beim Grundton
        // mit dem Verhaeltnis der Perioden, g0^(P/P0); so klingt er wie gegriffen auf dieser Hoehe
        if (now.bend != 0.0)
        {
            const double reason = u0.fundamentalPerRoundTrip + (u1.fundamentalPerRoundTrip - u0.fundamentalPerRoundTrip) * w;
            s.gain *= std::pow(reason, std::exp2(-now.bend / 12.0) - 1.0);
        }
        // der Bend: die Amplitude der Auslenkung mit √(Verzoegerung) — je Umlauf der Faktor
        // aus dem Verhaeltnis zum Stand einen Umlauf frueher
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
        double bendRatio = 1.0;  ///< Verzoegerung mit Bend durch die ohne
        double bend = 0.0;             ///< die Biegung, in Halbtoenen
        std::size_t filterFrom = 0;
        std::size_t filterTo = 0;
        double filterMix = 0.0;
        double glideFrames = 0.0;  ///< > 0: mitten in einem Slide, so lang ist er
    };

    [[nodiscard]] Placement placement(std::int64_t t) const
    {
        Placement l;
        double tone = m_path.headPitch();
        const std::size_t k = m_path.begun(t);  // der zuletzt erreichte Abschnitt + 1 (0 = noch der Kopf)
        double filterDelay = m_filterDelay[0];
        if (k == 0) l.filterFrom = l.filterTo = 0;
        else
        {
            const HandPath::Section& ab = m_path.sections()[k - 1];
            const std::size_t from = k - 1;  // die Umlaeufe: 0 der Kopf, k der k-te Wechsel
            const std::size_t to = k;
            if (t < ab.arrival)
            {
                // mitten im Slide
                const double w = HandPath::share(ab, t);
                tone = m_path.glide(ab.from, ab.to, w);
                l.filterFrom = from;
                l.filterTo = to;
                l.filterMix = w;
                l.glideFrames = static_cast<double>(ab.arrival - ab.start);
            }
            else
            {
                tone = ab.to;
                const double changes = kChangeMs * m_rate / 1000.0;
                const double since = static_cast<double>(t - ab.arrival);
                l.filterFrom = ab.glides || since >= changes ? to : from;
                l.filterTo = to;
                l.filterMix = ab.glides || since >= changes ? 0.0 : since / changes;
            }
            filterDelay = m_filterDelay[l.filterFrom] + (m_filterDelay[l.filterTo] - m_filterDelay[l.filterFrom]) * l.filterMix;
        }
        const double withoutBend = m_rate / (440.0 * std::exp2((tone - 69.0) / 12.0)) - filterDelay;
        // Stufe 28c-2a: Vibrato und Vibratohebel aendern die Spannung wie der Bend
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

/// Die Expression eines Tons (Stufe 28c-2b; SF6 a, SF7 a, SK9 a, SK12 a): die Spur des
/// Musters und die Kurve am Clip in Abtastwerten ab dem Anschlag. Gelesen wird je Schicht
/// mit eigenen Lesern (`pegel`); der Pegel ist e², e das Produkt beider.
class ExpressionPath
{
public:
    ExpressionPath(int rate, const std::vector<LevelPoint>& pattern, const std::vector<LevelPoint>& clip)
        : m_pattern(pieces(rate, pattern)), m_clip(pieces(rate, clip))
    {
    }
    /// Ein Leser des Pegels, vorwaerts: `bei(t)` mit `t` in Abtastwerten ab dem Anschlag.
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

/// Wie die Saite gespielt wird (Stufe 24c): ohne Daempfer und ohne Tapping
/// rechnet sie Bit fuer Bit wie bis Stufe 24b.
struct PlayingStyle
{
    std::vector<PointDamper> damper;
    bool tapping = false;  ///< am Bund angeschlagen, weich (statt an der Anschlagstelle)
    /// Stufe 25c: Legato, Slide, Bend — nullptr = eine Laenge, wie bisher.
    const Trajectory* trajectory = nullptr;
    /// Stufe 25c (S-L11 a): wie fest Hammer-on und Pull-off neu anregen.
    double legatoLevel = 0.0;
    /// Stufe 28c-2b (SK12 a): die Expression — sie wirkt nur hinter einem Tonabnehmer, vor
    /// der Reihe der Schicht; nullptr = keine. `ausdruckAb`: so viele Abtastwerte nach dem
    /// Anschlag setzt die Schicht ein.
    const ExpressionPath* expression = nullptr;
    std::int64_t expressionFrom = 0;
};

/// Wo der Handballen bei *Palm mute* liegt, in mm vom Steg (Stufe 24c):
/// abgeleitet von Claude (S134) aus dem Abklingen der Teiltoene gedaempfter Toene
/// in IDMT-SMT-Guitar (Datensatz 2, drei Gitarren, ≈ 40 mm, Spanne 5–96 mm);
/// passt zu Biral et al. (ICMC 2014, S. 1485: „the first few centimeters of each
/// string").
inline constexpr double kHandFromBridgeMm = 40.0;

/// Einen Wert `d` Abtastwerte zurueck aus dem Ring lesen, mit Lagrange 5. Ordnung
/// (Stufe 25c, S-L7 a, nach PPV08 S. 46): sechs Abgriffe so gelegt, dass die
/// Verzoegerung im Fenster zwischen 2 und 3 liegt — dort ist der Interpolator
/// nahezu flach und bleibt passiv. `ring[(jetzt − q) mod groesse]` liegt q zurueck;
/// `abQ` ist der juengste Abgriff, der schon gilt (1 vor dem Schreiben des Takts,
/// sonst 0). Fuer sehr kleine `d` rueckt das Fenster an `abQ` heran.
double readLagrange(const std::vector<double>& ring, std::size_t now, double d, int abQ)
{
    const std::size_t size = ring.size();
    const auto m = static_cast<int>(std::floor(d));
    const int first = std::max(abQ, m - 2);
    const double placement = d - first;  // die Verzoegerung im Fenster, sonst 2 … 3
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

/// Was `abnahme` zum Lesen bekommt: `lese(d)` die Welle, die vor `d` Abtastwerten
/// den Steg verliess, und `verzug`, wie lang der Umlauf gerade ist (Stufe 25c:
/// bei Legato, Slide und Bend aendert er sich — ein Tonabnehmer bleibt am Ort).
struct Reader
{
    const std::vector<double>& ring;
    const std::size_t& writeIndex;
    double delay = 2.0;
    double operator()(double d) const { return readLagrange(ring, writeIndex, d, 0); }
};

/// Den Umlauf rechnen: lesen, Verlust und Steifheit, zurueckschreiben. Was in
/// den Ton geht, sagt `abnahme(y, lese)`: `y` ist die Welle, die am Steg
/// ankommt; `lese(d)` die Welle, die vor `d` Abtastwerten den Steg verliess
/// (der eben geschriebene Wert ist d = 0). Ein Punkt x der Saite liegt im
/// Umlauf zweimal: auf dem Weg zum Sattel bei x · L/2, auf dem Rueckweg (am
/// Sattel umgedreht) bei (2 − x) · L/2 — dort greifen die Daempfer an. Mit einer
/// `Bahn` (Stufe 25c) aendern sich Laenge, Filter und Faktor je Abtastwert, und
/// `anregen(ring, schreib, verzug, anregung)` setzt die Anregungen eines Legato.
template <class PickupPoint, class Excite>
void runRoundTrips(const Layer& layer, double hz, const Envelope& envelope, int rate, const RoundTrip& u, std::vector<double> ring,
             std::vector<float>& data, const PlayingStyle& performance, PickupPoint pickupPoint, Excite excite)
{
    struct Node
    {
        double x = 0.5;        ///< Anteil der Saite vom Steg
        std::size_t forwardOffset = 0;   ///< so weit vom eben geschriebenen Wert: die Welle zum Sattel
        std::size_t her = 0;   ///< die Welle zurueck zum Steg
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
    FilterChain series(layer, rate, false);  // die Saite ueberspringt die Filter wie Classic
    const double level = kLevel * layer.loudness;
    const double rise = std::max(1.0, layer.attackMs * rate / 1000.0);
    std::array<double, RoundTrip::kAllPasses> apIn{};
    std::array<double, RoundTrip::kAllPasses> apOut{};
    std::size_t writeIndex = 0;
    double low = 0.0;  // das Gedaechtnis des Tiefpasses
    // Lagrange 5. Ordnung (S-L7 a, bis Stufe 25b linear): nach dem Schreiben gilt der eben
    // geschriebene Wert (d = 0)
    Reader read{ring, writeIndex, u.delay};
    std::size_t nextExcitation = 0;
    for (std::int64_t t = 0; t < frames; ++t)
    {
        // ohne Bahn: der feste Umlauf, Bit fuer Bit wie bis Stufe 25b
        Trajectory::Revision st{u.delay, u.a, u.gain, u.c, 1.0};
        if (performance.trajectory != nullptr)
        {
            st = performance.trajectory->status(t);
            read.delay = st.delay;
            for (Node& k : nodes) (void)place(k, st.delay);
        }
        // vor dem Schreiben: am Platz `schreib` steht noch der aelteste Wert
        const double y = readLagrange(ring, writeIndex, st.delay, 1);
        // Verlust: y_n = g (1 + a) x_n − a y_(n−1)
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
        // Stufe 25c: ein Legato regt die Saite an seinem Schritt neu an (S-L11 a)
        if (performance.trajectory != nullptr)
            for (const auto& excitations = performance.trajectory->excitations();
                 nextExcitation < excitations.size() && excitations[nextExcitation].frame <= t; ++nextExcitation)
                excite(ring, writeIndex, st.delay, excitations[nextExcitation]);
        // die Daempfer: beide Wellen am Punkt geben denselben Anteil ihrer Summe ab (die Welle
        // zurueck steht im Umlauf mit umgedrehtem Vorzeichen)
        for (const Node& k : nodes)
        {
            if (k.her >= size || k.forwardOffset >= k.her) continue;
            double& forwardOffset = ring[(writeIndex + size - k.forwardOffset) % size];
            double& her = ring[(writeIndex + size - k.her) % size];
            const double ab = k.share * (forwardOffset - her);
            forwardOffset -= ab;
            her += ab;
        }
        const double tone = pickupPoint(y, read);
        writeIndex = (writeIndex + 1) % size;

        // die Saite klingt von selbst aus; die Huelle nimmt nur Einsatz und Ende (wie Classic)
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

/// Ein Schwinger des Korpus: eine Mode von Decke oder Boden, oder die Luft im
/// Schallloch — ein Kolben mit wirksamer Masse und Flaeche (Wright 1996,
/// Gl. A.20–A.24, fuer beliebig viele Kolben).
struct BodyPiston
{
    double mass = 1.0;      ///< wirksame Masse, kg
    double stiffness = 0.0;     ///< Steife ohne die Luft im Korpus, N/m
    double damping = 0.0;  ///< R, Ns/m
    double area = 0.0;    ///< wirksame Flaeche, m^2; nach aussen positiv
    bool driven = false;  ///< die Kraft am Steg greift an (Decke) — nicht am Boden, nicht an der Luft
};

/// Ein Kolben aus den entkoppelten Werten einer Mode, wie Wright sie angibt:
/// die Frequenz bei geschlossenem Schallloch — die Luft im Korpus federt mit
/// alpha A^2 (Gl. A.12, A.28) —, die wirksame Masse und Flaeche, die Guete.
BodyPiston pistonFromMode(double hz, double mass, double area, double qFactor, bool driven, double alpha)
{
    const double w = 2.0 * kPi * hz;
    return {mass, mass * w * w - alpha * area * area, mass * w / qFactor, area, driven};
}

/// Der Korpus (Stufe 23d, S-K8 a; Classical S-K10 a): Decke, Boden und Luft
/// als gekoppelte Schwinger nach Christensen und Vistisen (1980), wie Wright
/// (1996) Gl. A.1 bis A.7 und A.20 bis A.24 sie schreibt — je Kolben i
///
///   m_i x_i'' = F_i − k_i x_i − R_i x_i' + A_i P,   P = −(rho c² / V) Σ A_j x_j,
///
/// die Luft im Schallloch ein Kolben ohne eigene Steife. Die Kraft F greift
/// am Steg an, an jeder Mode der Decke (wirksame Massen am Steg); abgestrahlt
/// wird, was der Volumenfluss U = Σ A_i x_i' sich aendert (eine Punktquelle,
/// Wright Gl. 4.17). Die Werte:
/// - *Parlor*: Hess (2013), Tab. 1 — eine Decke und die Luft;
/// - *Classical guitar*: Wright, Satz TOP26 (S. 138–140): zehn Moden der Decke
///   und B(1,1) aus Tab. 7.1, Luft f_h = 133 Hz, Q_h = 30, A_h, V.
/// Gerechnet mit der Trapezregel — stabil, und bei 900 Hz an 44,1 kHz kaum
/// verschoben. Weil alle Kolben nur ueber den einen Druck P gekoppelt sind,
/// loest sich der Schritt je Kolben, und P ergibt sich aus einer Gleichung.
class Body
{
public:
    Body(BodyKind art, int rate)
    {
        if (rate <= 0) return;
        if (art == BodyKind::Parlor)
            setParlor();
        else if (art == BodyKind::Classical)
            setClassical();
        else
            return;
        m_an = true;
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
    [[nodiscard]] bool an() const { return m_an; }
    /// Ein Abtastwert: die Kraft am Steg hinein, der abgestrahlte Schall heraus.
    [[nodiscard]] double step(double force)
    {
        if (!m_an) return 0.0;
        // der Druck im Korpus jetzt, und der Schall jetzt: die Aenderung des Volumenflusses
        double volumeM3 = 0.0;
        for (const State& z : m_pistons) volumeM3 += z.piston.area * z.x;
        const double pressure = -m_alpha * volumeM3;
        double speedOfSound = 0.0;
        // weiter zum naechsten Abtastwert: die Trapezregel nimmt diese Kraft und die davor
        // (die naechste ist noch unbekannt — der Korpus hoert die Saite einen Abtastwert spaeter)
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
        constexpr double c = 343.0;          // Schallgeschwindigkeit, m/s
        constexpr double rho = 1.205;        // Dichte der Luft, kg/m^3
        constexpr double volumeM3 = 0.01183;  // Korpus, m^3
        m_alpha = rho * c * c / volumeM3;
        // Decke: Masse, Steife, Daempfung, wirksame Flaeche
        m_pistons.push_back({BodyPiston{0.06653, 9.995e4, 8.994, 0.03747, true}});
        // Luft im Schallloch: Masse, Daempfung, Flaeche des Schalllochs
        m_pistons.push_back({BodyPiston{0.001182, 0.0, 0.03803, 0.008107, false}});
    }

    void setClassical()
    {
        // Wright, S. 138: A_h und V; die Luft wie beim Parlor (Wright nennt rho und c nicht)
        constexpr double c = 343.0;
        constexpr double rho = 1.205;
        constexpr double volumeM3 = 14e-3;     // m^3
        constexpr double soundHole = 5.7e-3;  // m^2
        m_alpha = rho * c * c / volumeM3;
        // Tab. 7.1: Frequenz (entkoppelt), wirksame Masse, wirksame Flaeche, Guete
        struct Mode
        {
            double hz, mass, area, qFactor;
            bool topPlate;
        };
        constexpr std::array<Mode, 11> top26 = {{
            {185.0, 0.080, 0.0381, 20.0, true},     // T(1,1)
            {215.0, 0.150, 0.0250, 25.0, false},    // B(1,1), der Boden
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
        // die Luft: f_h = 133 Hz, Q_h = 30 (Tab. 7.1); aus omega_h² = alpha A_h² / m_h (Gl. A.14)
        const double wh = 2.0 * kPi * 133.0;
        const double mh = m_alpha * soundHole * soundHole / (wh * wh);
        m_pistons.push_back({BodyPiston{mh, 0.0, mh * wh / 30.0, soundHole, false}});
    }

    bool m_an = false;
    std::vector<State> m_pistons;
    double m_alpha = 0.0;
    double m_denominator = 1.0;
    double m_h = 0.0;
    double m_before = 0.0;
};

/// Den Umlauf rechnen, mit Korpus (`amSteg`: der Ton wird am Steg abgenommen —
/// ohne Tonabnehmer). Der Korpus ist so bemessen, dass er im ersten Zehntel
/// einer Sekunde so laut ist wie die Saite allein (Effektivwert, der Anfang
/// einmal vorab gerechnet); Body amount mischt beide. `fabrik()` gibt je Lauf
/// eine frische Abnahme (mit eigenem Gedaechtnis).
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

/// Die Saite *Extended KS* (Stufe 23c; S-K1 b, S-K3 a): das erweiterte
/// Karplus-Strong nach Jaffe und Smith (1983). Ein Stoss Rauschen — durch die
/// Haerte des Anschlags gefiltert und an der Anschlagstelle gekaemmt (die
/// Teiltoene mit einem Knoten dort fehlen) — laeuft durch den Umlauf
/// (`entwerfeUmlauf`). Der Ton ist die Welle, die am Steg ankommt. Beim
/// *Tapping* (Stufe 24c) liegt die Anschlagstelle am Bund, der Stoss ist weich.
void computeStringKs(const Layer& layer, int height, double hz, const Envelope& envelope, int rate, double thickness,
                   const PlayingStyle& performance, std::vector<float>& data)
{
    const RoundTrip u = designRoundTrip(layer, hz, rate, thickness);
    const double period = rate / hz;
    const std::size_t size = u.size;
    std::vector<double> ring(size, 0.0);

    // --- der Stoss: dieselbe feste Folge je Tonhoehe wie Classic, durch die Haerte gefiltert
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
    // an der Anschlagstelle gekaemmt: (1 - z^-M), M = Anteil mal Periode, im Umlauf gezaehlt
    const double pluckPosition = performance.tapping ? kPluckPositionMin : std::clamp(layer.pluckPosition, kPluckPositionMin, kPluckPositionMax);
    const auto comb = static_cast<std::size_t>(std::max<long long>(1, std::llround(pluckPosition * period)));
    for (std::size_t i = 0; i < size; ++i) ring[i] = impulse[i] - impulse[(i + size - comb % size) % size];
    normalizeImpulse(ring);
    if (performance.trajectory != nullptr) ring = enlargeRing(ring, performance.trajectory->size());

    // Stufe 25c (S-L11 a): ein Legato regt neu an — ein Stoss wie der Anschlag, gekaemmt an der
    // Stelle des Fingers (vom Sattel her gezaehlt; der Kamm ist von beiden Enden gleich), beim
    // Pull-off weich wie ein Finger, beim Hammer-on hart (von Claude gesetzt)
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

/// Der Hochpass eines Piezo-Tonabnehmers (S-K5 a): eine kapazitive Quelle an
/// einem Widerstand, f = 1 / (2 pi R C) — mit 1,5 nF und 1 MOhm 106 Hz
/// (Zollner, *Physics of the Electric Guitar* 6.2).
inline constexpr double kPiezoHighPassHz = 106.0;

/// Die Saite *Waveguide* (Stufe 23d; S-K1 a, S-K5 a, S-U3 a): die Saite als
/// zwei gegenlaeufige Wellen zwischen Steg und Sattel. Gerechnet wird ein
/// Umlauf (`entwerfeUmlauf`) — eine Welle laeuft vom Steg zum Sattel, kehrt
/// dort mit umgedrehtem Vorzeichen um und kommt zurueck; am Steg sitzen
/// Verlust und Steifheit. Die Auslenkung an der Stelle x (Anteil der Saite vom
/// Steg) ist die Summe beider Wellen dort: die eine vor x · L/2 vom Steg
/// losgelaufen, die andere vor (2 − x) · L/2 und am Sattel umgedreht.
///
/// - **Anschlag:** die Saite wird an der Anschlagstelle zu einem Dreieck
///   ausgelenkt und losgelassen (beide Wellen je die Haelfte); die Haerte
///   rundet die Spitze.
/// - **Abnahme:** ohne Tonabnehmer die Welle am Steg (wie akustisch). Ein
///   magnetischer Tonabnehmer misst die Geschwindigkeit der Saite an seiner
///   Stelle (Single coil: eine Stelle; Humbucker: zwei, 18 mm auseinander, zur
///   Haelfte je); ein Piezo die Kraft am Steg, durch seinen Hochpass. Ein
///   magnetischer Tonabnehmer ist so bemessen, dass er im ersten Zehntel einer
///   Sekunde so laut ist wie die Saite am Steg (im Effektivwert), mit der Spitze
///   des fertigen Tons hoechstens bei `kSpitzeSaiteMax` (S-K11 a) — der Anfang
///   wird dafuer einmal vorab gerechnet. *Pickup select* nimmt einen oder
///   beide (zur Haelfte je).
/// - **Spielart** (Stufe 24c): beim *Tapping* die Spitze des Dreiecks am Bund
///   (am sattelseitigen Ende, gerechnet als die gleichwertige Stelle
///   `kAnschlagOrtMin`), weich; die Daempfer greifen im Umlauf an (`laufeUm`).
void computeStringWg(const Layer& layer, double hz, const Envelope& envelope, int rate, double thickness, double scaleLengthMm,
                   const PlayingStyle& performance, std::vector<float>& data)
{
    const RoundTrip u = designRoundTrip(layer, hz, rate, thickness);
    const double length = u.delay;  // der Umlauf: zweimal die Saite
    const std::size_t size = u.size;

    // --- der Anschlag: ein Dreieck mit der Spitze an der Anschlagstelle, die Spitze durch die Haerte gerundet
    const double place = performance.tapping ? kPluckPositionMin : std::clamp(layer.pluckPosition, kPluckPositionMin, kPluckPositionMax);
    const auto triangle = [place](double x) { return x <= place ? x / place : (1.0 - x) / (1.0 - place); };
    std::vector<double> ring(size, 0.0);
    for (std::size_t alter = 0; alter < size; ++alter)
    {
        const double k = std::min(static_cast<double>(alter), length);
        // bis zur halben Laenge die Welle zum Sattel hin, danach die zurueck (am Sattel umgedreht)
        const double value = k <= 0.5 * length ? 0.5 * triangle(2.0 * k / length) : -0.5 * triangle(2.0 - 2.0 * k / length);
        ring[(size - alter) % size] = value;
    }
    if (const double smooth = smoothingFor(layer, hz, rate, performance.tapping); smooth > 0.0)
    {
        // im Kreis geglaettet: zwei Runden, damit der Anfang nicht anders ist als das Ende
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

    // Stufe 25c (S-L11 a): ein Legato regt neu an — ein Dreieck der Auslenkung mit der Spitze am
    // Finger, vom Sattel her gezaehlt: beim Hammer-on hart am neuen Bund, beim Pull-off an der
    // alten Bundstelle, weich wie ein Finger (von Claude gesetzt)
    const auto excite = [&layer, &performance, rate](std::vector<double>& r, std::size_t writeIndex, double delay,
                                                  const Trajectory::Excitation& a) {
        const double peak = std::clamp(1.0 - a.beta, kPluckPositionMin, 1.0 - kPluckPositionMin);
        const auto form = [peak](double x) { return x <= peak ? x / peak : (1.0 - x) / (1.0 - peak); };
        const auto length = static_cast<std::size_t>(std::max(2.0, std::floor(delay)));
        std::vector<double> fresh(length, 0.0);
        for (std::size_t alter = 0; alter < length; ++alter)
        {
            const double k = static_cast<double>(alter);
            fresh[alter] = k <= 0.5 * delay ? 0.5 * form(2.0 * k / delay) : -0.5 * form(2.0 - 2.0 * k / delay);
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

    // --- die Abnahme
    const double scaleLength = scaleLengthMm > 0.0 ? scaleLengthMm : kScaleLengthDefaultMm;
    struct Position
    {
        double x = 0.0;      ///< Anteil vom Steg
        double before = 0.0;  ///< die Auslenkung im Abtastwert davor
        bool first = true;  ///< noch kein Abtastwert: die Saite ruht beim Loslassen (Geschwindigkeit 0)
    };
    struct Slot
    {
        PickupKind art = PickupKind::None;
        std::array<Position, 2> positions{};
        double piezoInputBefore = 0.0;
        double piezoOutputBefore = 0.0;
        double factor = 1.0;  ///< die Bemessung eines magnetischen Tonabnehmers
        // die Resonanz mit Kabel und Last: ein Tiefpass zweiter Ordnung (RBJ), normiert auf a0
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
        p.art = a.art;
        const double x = std::clamp(a.mmFromBridge / scaleLength, 0.002, 0.998);
        p.positions[0].x = x;
        p.positions[1].x = std::clamp(x + kHumbuckerDistanceMm / scaleLength, 0.002, 0.998);
        if (const Resonance r = pickupResonance(a.art, layer.cablePf); r.hz > 0.0)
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
    const bool neck = layer.pickupNeck.art != PickupKind::None;
    const bool bridge = layer.pickupBridge.art != PickupKind::None;
    const bool takeNeck = neck && (layer.pickupSelection != PickupSelection::Bridge || !bridge);
    const bool takeBridge = bridge && (layer.pickupSelection != PickupSelection::Neck || !neck);
    const double piezo = 1.0 / (1.0 + 2.0 * kPi * kPiezoHighPassHz / rate);

    // ein Tonabnehmer an seinem Platz: was er bei jedem Abtastwert abgibt (`y` die Welle am Steg)
    const auto signal = [&](Slot& p, double y, const auto& read) {
        if (p.art == PickupKind::Piezo)
        {
            // die Kraft am Steg, durch den Hochpass
            const double out = piezo * (p.piezoOutputBefore + y - p.piezoInputBefore);
            p.piezoInputBefore = y;
            p.piezoOutputBefore = out;
            return out;
        }
        // magnetisch: die Geschwindigkeit der Saite an der Stelle (bei zwei Spulen je zur Haelfte)
        const int coils = p.art == PickupKind::Humbucker ? 2 : 1;
        double sum = 0.0;
        for (int s = 0; s < coils; ++s)
        {
            Position& position = p.positions[static_cast<std::size_t>(s)];
            // die Laenge des Umlaufs, wie sie gerade ist (Stufe 25c: Legato, Slide, Bend)
            const double now = read(position.x * 0.5 * read.delay) - read((2.0 - position.x) * 0.5 * read.delay);
            if (position.first)
            {
                // die Saite ist ausgelenkt, aber in Ruhe — ohne das waere der erste Abtastwert ein
                // Sprung um die ganze Auslenkung, und die Bemessung richtete sich nach ihm
                position.before = now;
                position.first = false;
            }
            sum += now - position.before;
            position.before = now;
        }
        return p.factor * p.resonance(sum / coils);
    };

    std::array<Slot, 2> slotList = {slot(layer.pickupNeck), slot(layer.pickupBridge)};
    if ((takeNeck && slotList[0].art != PickupKind::Piezo) || (takeBridge && slotList[1].art != PickupKind::Piezo))
    {
        // die Bemessung: ein magnetischer Tonabnehmer ist im ersten Zehntel einer Sekunde so laut
        // wie die Saite am Steg (im Effektivwert) — dafuer wird der Anfang einmal vorab gerechnet
        std::vector<float> start(static_cast<std::size_t>(2 * std::max(1, rate / 10)), 0.0f);
        std::array<Slot, 2> probe = slotList;
        std::array<double, 2> squares{};
        std::array<double, 2> peaks{};
        double bridgeSquares = 0.0;
        runRoundTrips(layer, hz, envelope, rate, u, ring, start, performance, [&](double y, const auto& read) {
            bridgeSquares += y * y;
            for (std::size_t k = 0; k < 2; ++k)
                if (probe[k].art != PickupKind::None)
                {
                    const double s = signal(probe[k], y, read);
                    squares[k] += s * s;
                    peaks[k] = std::max(peaks[k], std::abs(s));
                }
            return y;
        }, excite);
        // so laut wie am Steg (S-K11 a) — die Spitze darf ueber der am Steg liegen (die
        // Geschwindigkeit hebt jeden Teilton an, ein tiefer Ton nah am Steg hat Hunderte), der
        // fertige Ton aber hoechstens bei kSpitzeSaiteMax
        for (std::size_t k = 0; k < 2; ++k)
            if (slotList[k].art != PickupKind::None && slotList[k].art != PickupKind::Piezo && squares[k] > 0.0)
                slotList[k].factor = std::min(std::sqrt(bridgeSquares / squares[k]), kStringPeakMax / kLevel / peaks[k]);
    }

    // je Lauf eine frische Abnahme mit eigenem Gedaechtnis der Tonabnehmer
    // Stufe 28c-2b (SK12 a): die Expression direkt hinter dem Tonabnehmer, wie der Knopf am
    // Instrument — vor der Reihe der Schicht (ein leiserer Ton zerrt weniger)
    const auto factory = [&] {
        std::optional<ExpressionPath::Reader> expression;
        if (performance.expression != nullptr) expression.emplace(*performance.expression);
        return [&signal, takeNeck, takeBridge, own = slotList, expression, t = performance.expressionFrom](double y,
                                                                                                const auto& read) mutable {
            if (!takeNeck && !takeBridge) return y;  // akustisch: die Welle am Steg
            const double fromNeck = takeNeck ? signal(own[0], y, read) : 0.0;
            const double fromBridge = takeBridge ? signal(own[1], y, read) : 0.0;
            const double out = takeNeck && takeBridge ? 0.5 * (fromNeck + fromBridge) : fromNeck + fromBridge;
            return expression ? out * expression->level(t++) : out;
        };
    };
    runWithBody(layer, hz, envelope, rate, u, std::move(ring), data, performance, factory, !takeNeck && !takeBridge, excite);
}

/// Das Rauschen (Stufe 11d): gleichverteilt, aus einem festen Zaehlwerk —
/// dasselbe wie im Kit (`rauschen` in `make_kit.py`) und bei jeder Note
/// dieselbe Folge: derselbe Ton ergibt dieselben Werte. Es hat keine
/// Tonhoehe; die Note (mit Transpose) bewegt nur den Filter, der ihr folgt.
/// Zwei Rauschen-Schichten eines Instruments tragen dieselbe Folge.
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
        const double soundingHz = hand != nullptr ? hz * hand->ratio(t) : hz;  // der Filter folgt
        const auto out = static_cast<float>(series.at(value, h, soundingHz) * level);
        data[static_cast<std::size_t>(2 * t)] = out;
        data[static_cast<std::size_t>(2 * t + 1)] = out;
    }
}

/// So lang blendet ein Sustain loop an seiner Naht hoechstens ueber.
constexpr double kSeamMs = 10.0;

/// Eine Aufnahme, je Note schneller oder langsamer abgespielt (Stufe 11a):
/// der Abstand zum Grundton bestimmt das Tempo, zwischen den Abtastwerten
/// wird geradlinig gelesen. Solange die Note dauert, wiederholt sich der
/// Sustain loop — an seiner Naht kurz ueberblendet; danach laeuft die
/// Aufnahme weiter bis an ihr Ende. Ist zu `schicht.sample` nichts gemerkt,
/// bleibt die Schicht still. Die beiden Seiten der Aufnahme bleiben getrennt.
/// Die Aufnahme spielt so laut, wie sie ist — ohne die Luft nach oben, die eine
/// gerechnete Schwingung bekommt (`kPegel`): bei der Note ihres Grundtons
/// klingt sie wie die Datei (seit Stufe 11c; davor halb so laut).
void computeSample(const Layer& layer, int height, double hz, const Envelope& envelope, int rate, std::vector<float>& data,
                  const HandPath* hand = nullptr)
{
    const std::shared_ptr<const SampleData> source = sampleData(layer.sample);
    if (source == nullptr || source->rate <= 0 || source->sound.frames() < 2) return;
    const std::vector<float>& raw = source->sound.data;
    const auto length = static_cast<double>(source->sound.frames());
    const auto frames = static_cast<std::int64_t>(data.size() / 2);
    const double jeMs = source->rate / 1000.0;

    const double distance = (height - std::clamp(layer.rootNote, 0, 127)) / 12.0 -
                           std::clamp(layer.fineCent, -100.0, 100.0) / 1200.0;
    const double step = std::exp2(distance) * source->rate / rate;
    double place = std::clamp(layer.sampleStartMs * jeMs, 0.0, length - 1.0);

    const double from = std::clamp(layer.loopFromMs * jeMs, 0.0, length - 1.0);
    const double to = std::clamp(layer.loopToMs * jeMs, 0.0, length - 1.0);
    const bool loop = layer.loop && to - from >= 2.0;
    const double seam = loop ? std::min({kSeamMs * jeMs, (to - from) / 4.0, from}) : 0.0;

    const auto read = [&raw, length](double p, std::size_t side) {
        if (p < 0.0 || p >= length - 1.0) return 0.0;
        const auto i = static_cast<std::size_t>(p);
        const double rest = p - static_cast<double>(i);
        const double a = raw[2 * i + side];
        const double b = raw[2 * i + 2 + side];
        return a + (b - a) * rest;
    };

    std::array<FilterChain, 2> series = {FilterChain(layer, rate), FilterChain(layer, rate)};  // je Seite einer: jeder Filter hat sein Gedaechtnis  // je Seite einer
    const double level = layer.loudness;
    // Pitch sweep (N2 a): die Aufnahme laeuft am Anfang schneller (oder langsamer) und kommt
    // auf ihr Tempo — der Sustain loop rechnet mit jedem Schritt
    const TonePath path(layer, rate);

    for (std::int64_t t = 0; t < frames; ++t)
    {
        if (place >= length - 1.0) break;  // die Aufnahme ist zu Ende: der Rest bleibt still
        const double h = envelope.at(t);
        const double follows = hand != nullptr ? hand->ratio(t) : 1.0;
        const double soundingHz = hand != nullptr ? hz * follows : hz;
        const bool held = loop && t < envelope.end;
        // an der Naht: was gleich wieder beginnt, kommt schon dazu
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

/// Die Form (Stufe 19c, Shape_Konzept §5): der Stift faehrt mit der Tonhoehe
/// der Note um die Kontur, der Ton ist seine Bewegung. Gerechnet wird je
/// Abtastwert die Reihe selbst — Harmonics darf sich mit der Huellkurve von
/// Wert zu Wert aendern, ohne dass etwas springt (Z4 a). Stimmen, Verstimmung,
/// Vibrato und Pitch sweep wie bei `rechneSchwingung`.
void computeShape(const Layer& layer, double hz, const Envelope& envelope, int rate, std::vector<float>& data,
                const HandPath* hand = nullptr)
{
    const std::shared_ptr<const shape::ToneShape> form = shape::toneShapeFor(layer.form, layer.shapeContour);
    if (form == nullptr || form->empty()) return;  // keine Form: die Schicht schweigt
    const auto frames = static_cast<std::int64_t>(data.size() / 2);
    const TonePath path(layer, rate);
    // Die Bandgrenze je Note: kein Teilton ueber 0,45 der Abtastrate. Vibrato und Verstimmung
    // heben den Ton leicht, eine fallende Note beginnt hoeher (wie bei den anderen Schwingungen).
    const double handHighest = hand != nullptr ? hand->highest() : 1.0;
    const double highest = std::max(1.0, 0.45 * rate / (hz * 1.06 * path.highest() * handHighest));
    const int voices = std::clamp(layer.voices, 1, 3);
    std::array<double, 3> ratio = {1.0, 1.0, 1.0};
    std::array<double, 3> phase = {0.0, 0.33, 0.67};  // fest: derselbe Ton ergibt dieselben Werte
    if (voices == 2) ratio = {std::exp2(-layer.detuneCent / 1200.0), std::exp2(layer.detuneCent / 1200.0), 1.0};
    if (voices == 3) ratio = {1.0, std::exp2(-layer.detuneCent / 1200.0), std::exp2(layer.detuneCent / 1200.0)};
    const double perVoice = 1.0 / std::sqrt(static_cast<double>(voices));

    const double onset = std::max(1.0, layer.vibratoOnsetMs * rate / 1000.0);
    // fuehrt die Spur Vibrato (Stufe 28c-1b), schweigt das der Schicht
    const bool vibrato = layer.vibratoHz > 0.0 && layer.vibratoCent > 0.0 && (hand == nullptr || !hand->drivesVibrato());
    const auto inRange = [](double value, double from, double to, double fallback) {
        return std::isfinite(value) ? std::clamp(value, from, to) : fallback;
    };
    const double harmonics = inRange(layer.harmonics, 1.0, kShapeHarmonicsMax, 1.0);
    const double withEnvelope = inRange(layer.harmonicsEnvelope, -kShapeEnvelopeMax, kShapeEnvelopeMax, 0.0);
    // Angle: z' = e^(−i·θ)·z; Start: ein anderer Anfang im Umlauf; Reverse: andersherum
    const shape::Point rotate = std::polar(1.0, -inRange(layer.angleDegrees, 0.0, 360.0, 0.0) * kPi / 180.0);
    const double start = inRange(layer.shapeStartPercent, 0.0, 100.0, 0.0) / 100.0;
    const double direction = layer.backward ? -1.0 : 1.0;
    std::array<FilterChain, 2> series = {FilterChain(layer, rate), FilterChain(layer, rate)};  // je Seite einer: jeder Filter hat sein Gedaechtnis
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
            z += shape::toneValue(*form, start + direction * p, partials, highest / ratio[static_cast<std::size_t>(s)]);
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
// Die Datei `.lvinst`
// =============================================================================

namespace
{

const QString kFormat = QStringLiteral("lumiviz-instrument");

struct WaveName
{
    Oscillation oscillation;
    const char* name;
};
constexpr std::array<WaveName, 8> kWaves = {{{Oscillation::Sinus, "sine"},
                                                {Oscillation::Triangle, "triangle"},
                                                {Oscillation::Sawtooth, "saw"},
                                                {Oscillation::Square, "square"},
                                                {Oscillation::String, "string"},
                                                {Oscillation::Sample, "sample"},
                                                {Oscillation::WhiteNoise, "noise"},
                                                {Oscillation::Form, "shape"}}};

double inLimits(double value, double from, double to, double fallback)
{
    return std::isfinite(value) ? std::clamp(value, from, to) : fallback;
}

/// Atomar (Stufe 29a): Toene werden im Hintergrund gerechnet, die Fassung liest jeder Thread.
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

/// Ein Baustein der Reihe als Eintrag von `path`.
struct EffectBlockToJson
{
    QJsonObject operator()(const LayerFilter& filter) const
    {
        QJsonObject b;
        b[QStringLiteral("type")] = kEffectBlockFilter;
        b[QStringLiteral("filterType")] = filterArtName(filter.art);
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

/// Die Werte eines Bausteins in ihre Grenzen.
struct SanitizeEffectBlock
{
    void operator()(LayerFilter& filter) const
    {
        if (filter.art < FilterArt::LowPass || filter.art > FilterArt::Bandpass) filter.art = FilterArt::LowPass;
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
    o[QStringLiteral("on")] = layer.an;
    o[QStringLiteral("transpose")] = layer.offsetSemitones;
    o[QStringLiteral("startOffset")] = layer.onsetMs;
    // Stufe 25c-4 (S-L12 a): immer, ausser an der Saite, die ohnehin folgt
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
    o[QStringLiteral("pitchRange")] = layer.pitchRangeHt;  // seit Fassung 14, immer
    o[QStringLiteral("damping")] = layer.stringDamping;
    o[QStringLiteral("level")] = layer.loudness;
    o[QStringLiteral("pan")] = layer.pan;  // seit Fassung 8
    // seit Fassung 5 (Pitch sweep): Halbtoene neben der Note, und die Zeit des Wegs
    o[QStringLiteral("pitchStart")] = layer.pitchStartHt;
    o[QStringLiteral("pitchTime")] = layer.pitchTimeMs;
    // seit Fassung 7: der Weg des Tons als Reihe, von vorn nach hinten
    QJsonArray series;
    for (const LayerEffectBlock& effectBlock : layer.series) series.append(std::visit(EffectBlockToJson{}, effectBlock));
    o[QStringLiteral("path")] = series;
    if (layer.oscillation == Oscillation::Sample)
    {
        // seit Fassung 4; nur eine Sample-Schicht traegt sie
        o[QStringLiteral("sample")] = layer.sample;
        o[QStringLiteral("rootNote")] = layer.rootNote;
        o[QStringLiteral("fineTune")] = layer.fineCent;
        o[QStringLiteral("sampleStart")] = layer.sampleStartMs;
        o[QStringLiteral("sustainLoop")] = layer.loop;
        o[QStringLiteral("loopFrom")] = layer.loopFromMs;
        o[QStringLiteral("loopTo")] = layer.loopToMs;
    }
    if (layer.oscillation == Oscillation::Form)
    {
        // seit Fassung 9; nur eine Shape-Schicht traegt sie
        o[QStringLiteral("shape")] = layer.form;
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
        // seit Fassung 10 (Stufe 23c); eine Saite Classic traegt sie nicht — sie bleibt, wie sie war
        const bool waveguide = layer.stringModel == StringModel::Waveguide;
        o[QStringLiteral("stringModel")] = waveguide ? QStringLiteral("waveguide") : QStringLiteral("extendedKS");
        o[QStringLiteral("excitation")] = QStringLiteral("pluck");  // seit Fassung 16 (HA2 a), immer
        if (waveguide)
        {
            // Stufe 23d: die Tonabnehmer, nur am Waveguide
            const auto pickup = [](const Pickup& a) {
                return QJsonObject{{QStringLiteral("type"), pickupKindName(a.art)},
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
        // seit Fassung 11 (Stufe 24a): die Spielweisen
        o[QStringLiteral("playing")] = QJsonObject{{QStringLiteral("upLevel"), layer.upstrokeLevel},
                                                   {QStringLiteral("mute"), layer.handDamping},
                                                   {QStringLiteral("tapLevel"), layer.tappingLevel},
                                                   {QStringLiteral("touch"), layer.nodePressure},
                                                   // seit Fassung 12 (S-L10 a, S-L11 a)
                                                   {QStringLiteral("slideTime"), layer.glideMsPerSemitone},
                                                   {QStringLiteral("legatoLevel"), layer.legatoLevel}};
    }
    if (isCoreLayer(layer))
    {
        // seit Fassung 21 (Stufe 34d, IK2-4 a, FU1 a): der Kern, seine Werte nach der Tafel und der Koerper, immer
        o[QStringLiteral("core")] = layer.coreName;
        if (const core_models::CoreType* type = core_models::cores().type(layer.coreName.toStdString()))
        {
            o[QStringLiteral("coreParams")] = valuesToJson(type->table, layer.coreValues);
            // seit Fassung 23 (QM1 a): die Quellen je Wert ohne Kurve, immer
            o[QStringLiteral("coreSources")] = sourcesToJson(type->table, layer.coreValues);
        }
        o[QStringLiteral("body")] = layer.bodyRef;
    }
    // die eigene Farbe (F1 a, Stufe 20d); ohne sie die abgeleitete
    if (!layer.color.isEmpty()) o[QStringLiteral("color")] = layer.color;
    return o;
}

/// Eine Schicht lesen: aus einem Eintrag von `layers` — oder aus der Wurzel
/// einer Datei der Fassung 1, die dieselben Felder flach traegt. Was an einer
/// Kern-Schicht nicht stimmt, kommt nach `fehler` (34d).
Layer layerFromJson(const QJsonObject& root, std::vector<std::string>* errorText)
{
    const Layer defaultValue;
    Layer fresh;
    fresh.name = root.value(QStringLiteral("name")).toString();
    fresh.an = root.value(QStringLiteral("on")).toBool(true);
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
    fresh.pitchRangeHt = number("pitchRange", defaultValue.pitchRangeHt, 0.0, kPitchRangeMax);  // seit Fassung 14
    fresh.stringDamping = number("damping", defaultValue.stringDamping, 0.9, 0.9999);
    fresh.loudness = number("level", defaultValue.loudness, 0.0, 1.0);
    fresh.pan = number("pan", defaultValue.pan, -1.0, 1.0);  // seit Fassung 8; fehlt es, steht die Schicht in der Mitte
    fresh.onsetMs = number("startOffset", defaultValue.onsetMs, 0.0, 1000.0);
    // Stufe 25c-4 (S-L12 a); fehlt es oder ist es unbekannt: Own note
    fresh.followsString = root.value(QStringLiteral("inALegato")).toString() == QLatin1String("followString");
    // seit Fassung 4; in einer aelteren Datei und an anderen Schichten fehlen sie
    const double longestMs = kSoundMaxSeconds * 1000.0;
    fresh.sample = root.value(QStringLiteral("sample")).toString();
    fresh.rootNote = std::clamp(root.value(QStringLiteral("rootNote")).toInt(defaultValue.rootNote), 0, 127);
    fresh.fineCent = number("fineTune", defaultValue.fineCent, -100.0, 100.0);
    fresh.sampleStartMs = number("sampleStart", defaultValue.sampleStartMs, 0.0, longestMs);
    fresh.loop = root.value(QStringLiteral("sustainLoop")).toBool(false);
    fresh.loopFromMs = number("loopFrom", defaultValue.loopFromMs, 0.0, longestMs);
    fresh.loopToMs = number("loopTo", defaultValue.loopToMs, 0.0, longestMs);
    // seit Fassung 5; in einer aelteren Datei fehlen sie — dann kein Pitch sweep
    fresh.pitchStartHt = number("pitchStart", defaultValue.pitchStartHt, kPitchStartMin, kPitchStartMax);
    fresh.pitchTimeMs = number("pitchTime", defaultValue.pitchTimeMs, 0.0, kPitchTimeMaxMs);
    // seit Fassung 9; in einer aelteren Datei und an anderen Schichten fehlen sie
    fresh.form = root.value(QStringLiteral("shape")).toString();
    fresh.shapeContour = std::max(0, root.value(QStringLiteral("shapeContour")).toInt(defaultValue.shapeContour));
    fresh.harmonics = number("shapeHarmonics", defaultValue.harmonics, 1.0, kShapeHarmonicsMax);
    fresh.harmonicsEnvelope = number("shapeHarmonicsEnvelope", defaultValue.harmonicsEnvelope, -kShapeEnvelopeMax, kShapeEnvelopeMax);
    fresh.angleDegrees = number("shapeAngle", defaultValue.angleDegrees, 0.0, 360.0);
    fresh.shapeStartPercent = number("shapeStart", defaultValue.shapeStartPercent, 0.0, 100.0);
    fresh.stereoXY = root.value(QStringLiteral("shapeStereoXY")).toBool(false);
    fresh.backward = root.value(QStringLiteral("shapeReverse")).toBool(false);
    // seit Fassung 10 (Stufe 23c); fehlt `stringModel` oder ist es unbekannt: Classic
    const QString model = root.value(QStringLiteral("stringModel")).toString();
    // `modal` (Fassung 16–20) ist seit Fassung 21 der Kern `hammerString` und wird nicht mehr gelesen (Classic)
    fresh.stringModel = model == QLatin1String("extendedKS")  ? StringModel::ExtendedKs
                       : model == QLatin1String("waveguide") ? StringModel::Waveguide
                                                              : StringModel::Classic;
    // seit Fassung 21 (Stufe 34d, IK2-4 a, FU1 a): eine Kern-Schicht — der Kern, seine Werte nach der Tafel, der Koerper
    fresh.coreName = root.value(QStringLiteral("core")).toString();
    if (!fresh.coreName.isEmpty())
    {
        if (const core_models::CoreType* type = core_models::cores().type(fresh.coreName.toStdString()))
        {
            fresh.coreValues = valuesFromJson(type->table, root.value(QStringLiteral("coreParams")).toObject());
            // seit Fassung 23 (QM1 a); fehlen sie, setzt `richteWerte` die der Tafel
            sourcesFromJson(type->table, root.value(QStringLiteral("coreSources")).toObject(), fresh.coreValues);
        }
        fresh.bodyRef = root.value(QStringLiteral("body")).toString();
    }
    // Stufe 23d: die Tonabnehmer; fehlen sie, gelten die Vorgaben
    const auto pickup = [&](const char* key, const Pickup& defaultPickup) {
        const QJsonObject o = root.value(QLatin1String(key)).toObject();
        Pickup a;
        a.art = pickupKindFromName(o.value(QStringLiteral("type")).toString());
        a.mmFromBridge = inLimits(o.value(QStringLiteral("position")).toDouble(defaultPickup.mmFromBridge), 0.0,
                                kScaleLengthMaxMm, defaultPickup.mmFromBridge);
        return a;
    };
    fresh.pickupNeck = pickup("pickupNeck", defaultValue.pickupNeck);
    fresh.pickupBridge = pickup("pickupBridge", defaultValue.pickupBridge);
    fresh.cablePf = number("cable", defaultValue.cablePf, kCableMinPf, kCableMaxPf);
    // ein Korpus, den dieses Programm nicht kennt: keiner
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
    // seit Fassung 11 (Stufe 24a); fehlen sie, gelten die Vorgaben
    const QJsonObject performance = root.value(QStringLiteral("playing")).toObject();
    const auto performanceNumber = [&performance](const char* key, double fallback) {
        return inLimits(performance.value(QLatin1String(key)).toDouble(fallback), 0.0, 1.0, fallback);
    };
    fresh.upstrokeLevel = performanceNumber("upLevel", defaultValue.upstrokeLevel);
    fresh.handDamping = performanceNumber("mute", defaultValue.handDamping);
    fresh.tappingLevel = performanceNumber("tapLevel", defaultValue.tappingLevel);
    fresh.nodePressure = performanceNumber("touch", defaultValue.nodePressure);
    // seit Fassung 12 (S-L10 a, S-L11 a)
    fresh.glideMsPerSemitone = inLimits(performance.value(QLatin1String("slideTime")).toDouble(defaultValue.glideMsPerSemitone), kGlideMsMin,
                                     kGlideMsMax, defaultValue.glideMsPerSemitone);
    fresh.legatoLevel = performanceNumber("legatoLevel", defaultValue.legatoLevel);
    // die eigene Farbe (Stufe 20d); fehlt sie oder ist sie keine, gilt die abgeleitete
    if (const QColor color(root.value(QStringLiteral("color")).toString()); color.isValid())
        fresh.color = color.name(QColor::HexRgb);
    fresh.series.clear();
    if (const QJsonValue series = root.value(QStringLiteral("path")); series.isArray())
    {
        // seit Fassung 7: die Reihe steht in der Datei. Einen Baustein, den dieses Programm
        // nicht kennt, laesst es weg.
        for (const QJsonValue& entry : series.toArray())
        {
            const QJsonObject b = entry.toObject();
            const QString art = b.value(QStringLiteral("type")).toString();
            if (art == kEffectBlockFilter)
            {
                LayerFilter filter;
                filter.art = filterKindFrom(b.value(QStringLiteral("filterType")).toString());
                filter.partial = b.value(QStringLiteral("cutoff")).toDouble(filter.partial);
                filter.envelope = b.value(QStringLiteral("envelope")).toDouble(filter.envelope);
                filter.resonance = b.value(QStringLiteral("resonance")).toDouble(filter.resonance);
                fresh.series.emplace_back(filter);
            }
            else if (art == kEffectBlockDrive)
                fresh.series.emplace_back(LayerDrive{b.value(QStringLiteral("amount")).toDouble(0.0)});
            else if (art == kEffectBlockEnvelope)
                fresh.series.emplace_back(LayerEnvelope{});
        }
    }
    else
    {
        // bis Fassung 6: flache Felder, gerechnet wurde fest Filter, Drive, Envelope. Ein Filter
        // mit Cutoff 0 und ein Drive mit 0 taten nichts — sie werden kein Baustein (K2 a).
        // `filterType` und `filterResonance` gibt es seit Fassung 6; fehlt die Art oder ist sie
        // unbekannt, gilt der Tiefpass.
        LayerFilter filter;
        filter.partial = root.value(QStringLiteral("filterCutoff")).toDouble(0.0);
        filter.envelope = root.value(QStringLiteral("filterEnvelope")).toDouble(0.0);
        filter.art = filterKindFrom(root.value(QStringLiteral("filterType")).toString());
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
    // die Werte nach der Tafel (IK2-4 a): Grenzen, Reihenfolge; was fehlt oder nicht passt, wird gemeldet, nicht ersetzt
    const std::vector<std::string> f = core_models::sanitizeValues(type->table, layer.coreValues);
    if (errorText != nullptr) errorText->insert(errorText->end(), f.begin(), f.end());
}

bool velocityLevelInName(const Instrument& instrument)
{
    return std::any_of(instrument.layers.begin(), instrument.layers.end(), [](const Layer& s) {
        if (!s.an || !isCoreLayer(s)) return false;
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
        if (!s.an) continue;
        if (!isCoreLayer(s)) return {};  // eine andere Schicht klingt auf jeder Taste
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        if (type == nullptr) continue;
        if (type->playableKeysFrom && !type->playableKeysFrom(s.coreValues).empty()) anyNames = true;
        for (core_models::PlayableKey t : core_models::playableKeys(*type, s.coreValues))
        {
            t.note -= s.offsetSemitones;  // die Schicht spielt Note + Versatz: diese Note klingt
            const auto da = std::find_if(keys.begin(), keys.end(), [&](const core_models::PlayableKey& x) { return x.note == t.note; });
            if (da == keys.end()) keys.push_back(t);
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

bool coreReadsLane(const Layer& layer, std::string_view lane)
{
    if (!isCoreLayer(layer)) return false;
    const core_models::CoreType* type = core_models::cores().type(layer.coreName.toStdString());
    if (type == nullptr) return false;
    const std::vector<std::string>& reads = type->info.lanes;
    return std::find(reads.begin(), reads.end(), lane) != reads.end();
}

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
        strings.frets = 0;  // 34k-8f: ohne Kern keine Grenze des Instruments (die Kern-Schicht ist weg)
        return;
    }
    strings.openNote = set.openStrings;
    strings.scaleLengthMm = set.scaleLength * 1000.0;
    strings.fretless = set.fretless;
    strings.frets = set.frets;
    strings.tremoloArmDownHt = 0.0;  // ZG2 a: der Kern hat keinen Hebel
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
    if (!isCoreLayer(layer)) return false;
    const core_models::CoreType* type = core_models::cores().type(layer.coreName.toStdString());
    return type != nullptr && type->info.computePath == core_models::ComputePath::Chain && type->info.continuousExcitation &&
           type->info.blownArticulation;
}

namespace
{

/// Punkte in ms ab dem Anschlag als Spurpunkte in Frames ab dem Einsatz der Schicht.
template <typename P, typename W>
std::vector<core_models::LanePoint> lanePoints(const std::vector<P>& points, W value, int rate, std::int64_t onset)
{
    std::vector<core_models::LanePoint> s;
    s.reserve(points.size());
    for (const P& p : points) s.push_back({std::llround(p.ms * static_cast<double>(rate) / 1000.0) - onset, value(p)});
    return s;
}

}  // namespace

std::vector<TonePoint> vibratoWithLayer(const std::vector<TonePoint>& vibrato, double layerCent)
{
    std::vector<TonePoint> v = vibrato;
    const int depth = static_cast<int>(std::lround(std::max(0.0, layerCent)));
    for (TonePoint& p : v)
        if (p.cent < 0) p.cent = depth;  // `kVibratoDerSchicht`: vor dem ersten Punkt der Spur (SV1 a)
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
    // die Expression: Muster mal Clip (SK4 a). Ist eine leer, die andere wie sie ist; sonst das Produkt an jedem Punkt
    // beider und dazwischen je Millisekunde (zwei lineare Stuecke ergeben eine Parabel)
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
            // an einem Sprung (zwei Punkte an derselben Stelle) der Wert davor und danach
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
    // 34m-8 (BW5 a): Schalter-Spuren ueber die Zeit (die Stufen wie gezeichnet; vor dem ersten Punkt nimmt der Kern seine Vorgabe)
    for (const SwitchContour& v : tone.switchContour)
        job.lanes.push_back({v.name.toStdString(), lanePoints(v.points, [](const SwitchPoint& p) { return p.value; }, rate, onset)});
    if (!tone.vibrato.empty())
        job.lanes.push_back(
            {std::string(core_models::lane::kVibrato), lanePoints(vibratoWithLayer(tone.vibrato, layerVibrato), cent, rate, onset)});
}

std::shared_ptr<const core_models::ToneCore> toneCoreFor(const Layer& layer)
{
    if (!isCoreLayer(layer)) return nullptr;
    // gemerkt unter dem Abdruck von Kern und Werten (IK2-3 a); die Vorbereitung rechnet je Abdruck einmal, auch wenn viele
    // Threads sie zugleich verlangen (S304: das Alphorn 2,6 s, vorher 15-mal nebeneinander 16,5 s)
    core_models::Sha256 sha;
    sha.add(layer.coreName.toStdString() + "\n");
    for (const auto& [name, value] : layer.coreValues.fields) sha.add(name + " " + core_models::valueAsText(value) + "\n");
    const std::string fingerprint = sha.finish();
    static OncePer<std::string, core_models::ToneCore> remembered(256);  // eine Suche (31d) rechnet tausende Saiten nacheinander
    return remembered.hole(fingerprint, [&]() -> std::shared_ptr<const core_models::ToneCore> {
        return core_models::cores().create(layer.coreName.toStdString(), layer.coreValues);
    });
}

void sanitizeChain(std::vector<LayerEffectBlock>& series)
{
    const auto isEnvelope = [](const LayerEffectBlock& effectBlock) { return std::holds_alternative<LayerEnvelope>(effectBlock); };
    // genau eine Envelope: von mehreren bleibt die erste
    auto first = std::find_if(series.begin(), series.end(), isEnvelope);
    if (first != series.end()) series.erase(std::remove_if(first + 1, series.end(), isEnvelope), series.end());
    const auto limit = static_cast<std::size_t>(kEffectBlocksMax);
    if (series.size() > limit) series.erase(series.begin() + kEffectBlocksMax, series.end());
    if (std::none_of(series.begin(), series.end(), isEnvelope))
    {
        // sie fehlte — oder stand hinter dem achten: sie kommt ans Ende, der letzte weicht ihr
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

LayerFilter& Layer::holeFilter()
{
    for (LayerEffectBlock& effectBlock : series)
        if (auto* values = std::get_if<LayerFilter>(&effectBlock)) return *values;
    return std::get<LayerFilter>(*series.insert(series.begin(), LayerFilter{}));
}

LayerDrive& Layer::holeDrive()
{
    for (LayerEffectBlock& effectBlock : series)
        if (auto* values = std::get_if<LayerDrive>(&effectBlock)) return *values;
    const auto envelope = std::find_if(series.begin(), series.end(), [](const LayerEffectBlock& effectBlock) {
        return std::holds_alternative<LayerEnvelope>(effectBlock);
    });
    return std::get<LayerDrive>(*series.insert(envelope, LayerDrive{}));
}

QJsonObject alsJson(const Instrument& instrument)
{
    QJsonObject o;
    o[QStringLiteral("format")] = kFormat;
    o[QStringLiteral("version")] = kInstrumentFormatVersion;
    o[QStringLiteral("title")] = instrument.title;
    o[QStringLiteral("category")] = instrument.art;
    o[QStringLiteral("genres")] = QJsonArray::fromStringList(instrument.genres);
    o[QStringLiteral("description")] = instrument.description;
    o[QStringLiteral("level")] = instrument.loudness;
    QJsonArray layers;
    for (const Layer& layer : instrument.layers) layers.append(layerToJson(layer));
    o[QStringLiteral("layers")] = layers;
    // seit Fassung 10: die Saiten gehoeren dem Instrument (S-M1 a); seit 34k-8e (ZG2 a) traegt ein Instrument mit dem
    // Saitensatz seines Kerns nur die Felder der Planung (Capo, Saitenwahl, Strum) — den Satz gibt der Kern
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
        if (!fromCore && instrument.strings.scaleLengthMm > 0.0) strings[QStringLiteral("scale")] = instrument.strings.scaleLengthMm;  // Stufe 23d
        // seit Fassung 11 (Stufe 24a): die Vorgabe fuer neue Muster — immer (S-W11 a)
        strings[QStringLiteral("strum")] = strumAlsJson(instrument.strings.strum);
        if (!fromCore)
        {
            strings[QStringLiteral("fretless")] = instrument.strings.fretless;  // seit Fassung 12 (S-L9 a), immer
            // seit Fassung 15 (Stufe 28c-2a, SK11 a): der Vibratohebel, immer
            strings[QStringLiteral("tremoloDown")] = instrument.strings.tremoloArmDownHt;
            strings[QStringLiteral("tremoloUp")] = instrument.strings.tremoloArmUpHt;
        }
        o[QStringLiteral("strings")] = strings;
    }
    // seit Fassung 16 (Stufe 31a, HA4 a): die Tastatur, wenn das Instrument eine hat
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
        // eine Fassung von morgen: lieber schweigen als etwas anderes spielen
        if (tooNew != nullptr) *tooNew = true;
        return false;
    }
    Instrument fresh;
    fresh.name = instrument.name;
    fresh.title = root.value(QStringLiteral("title")).toString();
    // seit Fassung 3; in einer aelteren Datei fehlen sie einfach
    fresh.art = root.value(QStringLiteral("category")).toString().trimmed();
    for (const QJsonValue& genre : root.value(QStringLiteral("genres")).toArray())
    {
        const QString text = genre.toString().trimmed();
        if (!text.isEmpty() && !fresh.genres.contains(text, Qt::CaseInsensitive)) fresh.genres << text;
    }
    fresh.description = root.value(QStringLiteral("description")).toString().trimmed();
    fresh.layers.clear();
    // was an einer Kern-Schicht nicht stimmt (34d): die Datei gilt als nicht lesbar — kein stiller Ersatz (IK2-11 a)
    std::vector<std::string> errorText;
    if (version < 2)
    {
        // Fassung 1 ist flach: eine Schicht, `level` ist ihre Lautstaerke
        fresh.layers.push_back(layerFromJson(root, &errorText));
    }
    else
    {
        // seit Fassung 13 auch ueber 1 (LL6 a); aeltere trugen nie mehr als 1
        fresh.loudness = inLimits(root.value(QStringLiteral("level")).toDouble(1.0), 0.0, kInstrumentLoudnessMax, 1.0);
        for (const QJsonValue& layer : root.value(QStringLiteral("layers")).toArray())
        {
            if (fresh.layers.size() >= static_cast<std::size_t>(kLayersMax)) break;
            fresh.layers.push_back(layerFromJson(layer.toObject(), &errorText));
        }
    }
    if (!errorText.empty()) return false;
    if (fresh.layers.empty()) fresh.layers.push_back(Layer{});
    // seit Fassung 10; fehlt der Block, ist es kein Saiteninstrument
    const QJsonObject strings = root.value(QStringLiteral("strings")).toObject();
    for (const QJsonValue& tone : strings.value(QStringLiteral("open")).toArray())
        if (tone.isDouble()) fresh.strings.openNote.push_back(tone.toInt());
    fresh.strings.capo = strings.value(QStringLiteral("capo")).toInt(0);
    fresh.strings.choice = stringChoiceFromName(strings.value(QStringLiteral("stringChoice")).toString());
    fresh.strings.scaleLengthMm = strings.value(QStringLiteral("scale")).toDouble(0.0);
    fresh.strings.strum = strumFromJson(strings.value(QStringLiteral("strum")).toObject());  // seit Fassung 11
    fresh.strings.fretless = strings.value(QStringLiteral("fretless")).toBool(false);       // seit Fassung 12
    fresh.strings.tremoloArmDownHt = strings.value(QStringLiteral("tremoloDown")).toDouble(0.0);  // seit Fassung 15
    fresh.strings.tremoloArmUpHt = strings.value(QStringLiteral("tremoloUp")).toDouble(0.0);
    sanitizeStrings(fresh.strings);
    adoptCoreStrings(fresh);  // 34k-8e (ZG2 a): der Saitensatz eines Kerns geht vor, was die Datei nennt
    // seit Fassung 16; fehlt der Block, hat das Instrument keine Tastatur
    if (const QJsonValue keyboard = root.value(QStringLiteral("keyboard")); keyboard.isObject())
        fresh.keyboard = keyboardFromJson(keyboard.toObject());
    instrument = std::move(fresh);
    return true;
}

bool saveInstrument(const Instrument& instrument, const QString& filePath)
{
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    if (file.write(QJsonDocument(alsJson(instrument)).toJson(QJsonDocument::Indented)) < 0 || !file.commit())
        return false;
    ++version();  // wer Toene dieses Instruments gerechnet hat, rechnet neu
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

const std::vector<Instrument>& instruments()
{
    // einmal gelesen und gemerkt — aber nur, wenn der Ordner da war. Seit Stufe 29a von jedem
    // Thread aus: `alle` wird genau einmal gesetzt, unter der Sperre, und danach nie mehr
    // veraendert; leer zurueckgegeben wird eine eigene Liste, die niemand fuellt.
    static const std::vector<Instrument> kNone;
    static std::mutex lock;
    static std::vector<Instrument> all;
    const std::lock_guard<std::mutex> support(lock);
    if (!all.empty()) return all;
    const QString folder = instrumentFolder();
    if (folder.isEmpty()) return kNone;
    std::vector<Instrument> loaded;
    const QStringList files = QDir(folder).entryList({QStringLiteral("*.lvinst")}, QDir::Files, QDir::Name);
    for (const QString& file : files)
    {
        Instrument instrument;
        if (!loadInstrument(QDir(folder).filePath(file), instrument)) continue;
        instrument.name = QFileInfo(file).completeBaseName();  // ein mitgeliefertes heisst wie seine Datei
        loaded.push_back(std::move(instrument));
    }
    if (loaded.empty()) return kNone;
    std::stable_sort(loaded.begin(), loaded.end(), [](const Instrument& a, const Instrument& b) {
        return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
    });
    all = std::move(loaded);
    return all;
}

// --- die Arten ---------------------------------------------------------------

const std::vector<InstrumentArt>& instrumentKinds()
{
    static const std::vector<InstrumentArt> kKinds = {
        {"keys", "Keys"},
        {"bass", "Bass"},
        {"lead", "Lead"},
        {"pads", "Pads and strings"},
        {"plucked", "Plucked"},
        {"wind", "Wind"},
        {"percussion", "Percussion"},
        {"drums", "Drums"},  // seit S115 (Entscheid K3 a): Schlaege fuer eine Drum-Spur
        {"unusual", "Unusual"},
    };
    return kKinds;
}

QString validKind(const QString& art)
{
    for (const InstrumentArt& one : instrumentKinds())
        if (art.compare(QLatin1String(one.key), Qt::CaseInsensitive) == 0)
            return QLatin1String(one.key);
    return QLatin1String(instrumentKinds().back().key);
}

QString kindTitle(const QString& art)
{
    const QString key = validKind(art);
    for (const InstrumentArt& one : instrumentKinds())
        if (key == QLatin1String(one.key)) return QLatin1String(one.title);
    return {};
}

// --- eigene Instrumente im Benutzerordner -----------------------------------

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
            name.append(QLatin1Char('_'));  // alles andere wird ein Trenner, nie zwei hintereinander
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
        if (!isOwnName(name)) continue;  // von Hand hineingelegt, mit einem Namen, den kein Muster nennen kann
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
            return s.oscillation == Oscillation::Form && s.form == soundRef;
        });
        if (playsIt) title << instrument.title;
    }
    return title;
}

namespace
{

/// Vier Abstufungen je Familie (F1 a): die n-te Schicht derselben Art bekommt die n-te.
struct Family
{
    Oscillation oscillation;
    std::array<const char*, 4> colors;
};
constexpr std::array<Family, 7> kFamilies = {{
    {Oscillation::Sinus, {"#3b7be0", "#7aa9f0", "#2556a8", "#a9c8f7"}},
    {Oscillation::Triangle, {"#2fa356", "#6ccb88", "#1d7039", "#a3e0b4"}},
    {Oscillation::Sawtooth, {"#d93f3f", "#ef7a7a", "#9c2626", "#f6aeae"}},
    {Oscillation::Square, {"#e5801f", "#f3a85f", "#a85a10", "#f8cb98"}},
    {Oscillation::String, {"#c9a227", "#e2c55e", "#8d7116", "#efdc9c"}},
    {Oscillation::WhiteNoise, {"#8c8c8c", "#b3b3b3", "#5f5f5f", "#d2d2d2"}},
    {Oscillation::Sample, {"#9160d9", "#b590f0", "#653ba3", "#d2bdf6"}},
}};

/// Die Farbe einer Kontur in einer Form — gelesen einmal je Nennung und Fassung der Zeichnungen.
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
        if (!it->second.found) return QColor(0x8c, 0x8c, 0x8c);  // nicht gefunden: grau wie eine stumme Schicht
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
    if (layer.oscillation == Oscillation::Form) return contourColorIn(layer.form, layer.shapeContour);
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
    ++version();  // wer Toene dieses Instruments gerechnet hat, rechnet neu
    return true;
}

QString addToOwnInstruments(const QString& source)
{
    const QFileInfo info(source);
    const QString folder = ownInstrumentFolder();
    Instrument instrument;
    if (!info.isFile() || folder.isEmpty() || !loadInstrument(source, instrument)) return {};
    // der Name der Datei — und wenn daraus keiner wird, der Titel des Instruments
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
            ++version();  // ein eigenes ist dazugekommen
            return QLatin1String(kOwnPrefix) + name;
        }
        // dieselbe Datei liegt schon da (auch: sie wurde aus dem Ordner selbst gewaehlt)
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

bool holeInstrument(const QString& soundRef, Instrument& instrument, bool* tooNew)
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

/// Wie dick eine Saite gegen die duennste des Instruments ist, mal String
/// variation der Schicht (Stufe 23c): 0 bei der hoechsten leeren Saite, 1 bei
/// der tiefsten; ohne Saite oder mit nur einer 0.
double stringThickness(const StringSet& strings, int stringIndex)
{
    if (stringIndex < 0 || stringIndex >= strings.count() || strings.count() < 2) return 0.0;
    const auto [low, high] = std::minmax_element(strings.openNote.begin(), strings.openNote.end());
    if (*high == *low) return 0.0;
    return static_cast<double>(*high - strings.openNote[static_cast<std::size_t>(stringIndex)]) / static_cast<double>(*high - *low);
}

/// Wie eine Saiten-Schicht *Extended KS* oder *Waveguide* einen Ton spielt
/// (Stufe 24c, S-W6 a, S-W7 a, S-W8 a): ihr Grundton, die Spielart, der
/// Faktor auf den fertigen Ton. Ohne Spielweise: der Ton, keine Spielart, 1.
struct StringPerformance
{
    int tone = 60;          ///< die Tonhoehe der schwingenden Saite (bei einem Flageolett tiefer als die klingende)
    PlayingStyle art;
    double factor = 1.0;   ///< Up: −Up level (das Vorzeichen dreht sich um); Tapping: Tap level
};

StringPerformance stringPerformanceFor(const Instrument& instrument, const Layer& layer, int tone, const ToneSpec* spec)
{
    StringPerformance performance;
    performance.tone = tone;
    if (spec == nullptr) return performance;
    const int partial = std::clamp(spec->partial, 1, kFlageoletPartialMax);
    performance.tone = tone - partialSemitones(partial);
    // die schwingende Laenge: von der Stelle, an der die Saite gegriffen ist, bis zum Steg
    const StringSet& strings = instrument.strings;
    int aboveOpen = 0;
    if (spec->stringIndex >= 0 && spec->stringIndex < strings.count())
        aboveOpen = std::max(0, spec->height - partialSemitones(partial) - strings.openNote[static_cast<std::size_t>(spec->stringIndex)]);
    const double vibratingMm = scaleLengthOf(strings) * std::exp2(-aboveOpen / 12.0);
    // Palm mute: der Handballen bei kHandVomStegMm, rho = Mute² (die gemessenen Stufen liegen so
    // gleichmaessig ueber dem Regler — von Claude gesetzt nach der Messung, S134)
    if ((spec->articulations & kPalmMute) != 0 && layer.handDamping > 0.0)
    {
        const double m = std::clamp(layer.handDamping, 0.0, 1.0);
        performance.art.damper.push_back({std::min(0.5, kHandFromBridgeMm / vibratingMm), m * m});
    }
    // Harmonic: der Finger auf dem Knoten 1/n vom Sattel (ueber dem Griffbrett), rho = Touch; er
    // bleibt die ganze Note liegen (die Moden mit Knoten dort beruehrt er nicht)
    if (partial > 1 && layer.nodePressure > 0.0)
        performance.art.damper.push_back({1.0 - 1.0 / partial, std::clamp(layer.nodePressure, 0.0, 1.0)});
    performance.art.tapping = (spec->articulations & kTapping) != 0;
    if (performance.art.tapping)  // ein getippter Ton hat keine Richtung
        performance.factor = tappingFactor(layer.tappingLevel, toneHz(performance.tone));
    else if (spec->direction == Direction::Up)
        performance.factor = -std::clamp(layer.upstrokeLevel, 0.0, 1.0);
    return performance;
}

/// Ein Kern, der den Koerper am Steg in seiner Schleife rechnet (34k-7e)?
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
    job.seed = spec->seed;  // 34m-10d-1 (SA1 a): je Vorkommen
    for (const CoreLaneValue& w : spec->coreTracks)
        job.lanes.push_back(core_models::Lane{w.name.toStdString(), {core_models::LanePoint{0, w.value}}});
    // ZK2 a: Saite und Bund aus der Saitenwahl — nur fuer die Note selbst (eine versetzte Schicht liegt woanders). Seit 34k-8e
    // zaehlt der Bund eines Flageoletts die gegriffene Stelle (die Note ist die klingende Hoehe, KettenNote::teilton)
    const StringSet& strings = instrument.strings;
    const bool thisNote = tone == spec->height;
    const bool onString = thisNote && spec->stringIndex >= 0 && spec->stringIndex < strings.count();
    const int partial = std::clamp(spec->partial, 1, core_models::kFlageoletPartialMax);
    // nur ein greifbarer Bund (seit 34k-8e: bis zur Grenze des Instruments) — sonst waehlt der Kern selbst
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
    // GS-5-4 (GS13 a): an der Harfe das Flageolett der Note selbst (die Planung setzt den Teilton nur dort, der Kern prueft es)
    if (thisNote) header.partial = partial;
    if ((spec->articulations & kUpperManual) != 0) header.manual = core_models::Manual::Top;  // S304 (RG2 a)
    if (!corePlaysStrings(layer)) return job;  // die Harfe, das Cembalo: Saite, Bund und Teilton, sonst nichts

    // 34k-8e (ZG1 a, GZ1-1 a): die Spielweise der Note — der Kern rechnet sie selbst (34k-8d)
    header.direction = spec->direction == Direction::Up ? core_models::StrokeDirection::Up : core_models::StrokeDirection::Ab;
    header.damped = (spec->articulations & kPalmMute) != 0;
    header.tapped = (spec->articulations & kTapping) != 0;
    header.partial = partial;
    // die Kette (ZG3 b): je Wechsel eine gebundene Note auf derselben Saite; die vorige endet, wo die naechste beginnt
    const std::int64_t ab = inCore(onset);
    const auto frameOf = [&](int ms) { return std::llround(ms * static_cast<double>(coreRate) / 1000.0) - ab; };
    const int offset = tone - spec->height;
    for (const ToneChange& w : spec->contour)
    {
        core_models::ChainNote& previous = job.notes.back();
        const core_models::Frames start = std::max<core_models::Frames>(frameOf(w.ms), previous.start + 1);
        if (start >= previous.end) break;  // nach dem Ende der Note: kein Glied mehr
        core_models::ChainNote link = previous;
        link.start = start;
        link.note = std::clamp(w.height + offset, 0, 127);
        link.hz = toneHz(link.note);
        link.slur = w.glides ? core_models::Slur::Slide : core_models::Slur::Legato;
        link.fret = previous.stringIndex >= 0 ? playable(fretOn(strings, previous.stringIndex, link.note)) : -1;
        if (link.fret < 0) link.stringIndex = -1;
        link.tapped = false;  // die Hand bindet, sie schlaegt nicht an
        link.partial = 1;
        previous.end = start;
        job.notes.push_back(link);
    }
    // Bend und Vibrato als Spuren, wenn der Kern sie liest (Pitch nicht: der Kern hat keinen Hebel, ZG2 a)
    if (!spec->bend.empty() && coreReadsLane(layer, core_models::lane::kBend))
        job.lanes.push_back({std::string(core_models::lane::kBend),
                                  lanePoints(spec->bend, [](const ToneBend& b) { return 50.0 * b.quarter; }, coreRate, ab)});
    if (!spec->vibrato.empty() && coreReadsLane(layer, core_models::lane::kVibrato))
        job.lanes.push_back({std::string(core_models::lane::kVibrato),
                                  lanePoints(vibratoWithLayer(spec->vibrato, layer.vibratoCent),
                                             [](const TonePoint& p) { return static_cast<double>(p.cent); }, coreRate, ab)});
    return job;
}

namespace
{

/// Der Ton eines solchen Kerns, stereo verschraenkt bei `rate`: gerechnet bei der Rate des Kerns (RU1 a) und einmal umgesetzt,
/// hoechstens `hoechstens` Frames; `ende` ist das Ende der Note und `einsatz` der Einsatz der Schicht in Frames bei `rate` (der
/// Auftrag aus `auftragAmSteg`). Ohne Koerper der Ton des Kerns (starrer Steg), auf beiden Seiten gleich.
std::vector<float> computeAtBridge(const Instrument& instrument, const Layer& layer, const core_models::ToneCore& toneCore, int tone, double hz,
                                const ToneSpec* spec, std::int64_t end, std::int64_t onset, std::int64_t maximum, int rate)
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
        job.bridge = noiseFloor->bridge;
        stereo = computeBridgeTone(toneCore, job, *noiseFloor, limit).stereo;
        if (toneCancelled()) return {};  // LS1 a: der Auftrag ist abgebrochen — nicht noch ohne Koerper rechnen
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
    stereo = core_models::resample(stereo, 2, coreRate, rate);
    if (static_cast<std::int64_t>(stereo.size() / 2) > maximum) stereo.resize(static_cast<std::size_t>(2 * maximum));
    return stereo;
}

/// Einen Ton rechnen; `saite` ist die Saite des Tons (−1 = keine), sie gibt
/// einer Saite *Extended KS* ihre Dicke (String variation). `angabe` (seit
/// Stufe 24c) traegt die Spielweise — sie wirkt nur auf Saiten *Extended KS*
/// und *Waveguide*; jede andere Schicht spielt die klingende Tonhoehe wie immer.
Sound renderToneOnString(const Instrument& instrument, int height, double durationMs, int rate, int stringIndex,
                         const ToneSpec* spec = nullptr)
{
    Sound sound;
    if (rate <= 0 || durationMs <= 0.0) return sound;
    const double thickness = stringThickness(instrument.strings, stringIndex);
    const auto maximum = static_cast<std::int64_t>(kToneMaxSeconds * rate);
    std::vector<float> one;
    bool first = true;
    // Stufe 25c-4 (S-L12 a): was der Saite folgt, gleitet so schnell wie sie — mit Slide time
    // der ersten Saiten-Schicht
    const bool withContour = spec != nullptr && (!spec->contour.empty() || !spec->bend.empty());
    double glideMs = kGlideMsDefault;
    // Stufe 28c-2a: das Vibrato der Saite (Rate und Einsatz der ersten Saiten-Schicht, ohne
    // Rate die Vorgabe, SK10 a) — was ihr folgt, schwingt mit ihr
    double stringVibratoHz = kVibratoHzDefault;
    double stringVibratoOnsetMs = 0.0;
    for (const Layer& layer : instrument.layers)
        if (layer.an && isStringLayer(layer))
        {
            glideMs = layer.glideMsPerSemitone;
            if (layer.vibratoHz > 0.0)
            {
                stringVibratoHz = layer.vibratoHz;
                stringVibratoOnsetMs = layer.vibratoOnsetMs;
            }
            break;
        }
        else if (layer.an && corePlaysStrings(layer))
        {
            // 34k-8e: ist ein Kern die Saite, gleitet und schwingt, was ihr folgt, mit seinen Werten (ZG3 b: Werte des Kerns)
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
    // Stufe 28c-2b (SF6 a, SF7 a, SK12 a): Expression — an der Saite nur mit Tonabnehmer, an
    // jeder anderen Schicht immer
    std::optional<ExpressionPath> expression;
    if (spec != nullptr && (!spec->patternExpression.empty() || !spec->clipExpression.empty()))
        expression.emplace(rate, spec->patternExpression, spec->clipExpression);
    // 31e-2: die Schicht, deren Kraft das Mitschwingen braucht (nur fuer einen Ton aus der Planung, mit Angabe)
    const int sympatheticSlot = spec != nullptr ? sympatheticLayer(instrument) : -1;
    for (const Layer& layer : instrument.layers)
    {
        if (!layer.an) continue;
        // Stufe 25c (S-L12 a): in einer Kette rechnet der Ton der Saite die Saite und was ihr
        // folgt, die Toene der Noten die Schichten mit Own note
        if (spec != nullptr && spec->part != TonePart::All &&
            (layerFollowsString(layer) || slursBlown(layer)) != (spec->part == TonePart::Following))
            continue;
        // die Schicht setzt spaeter ein und endet mit der Note; ist die Note
        // kuerzer als der Einsatz, bleibt ein kurzer Anschlag
        const double onsetMs = std::clamp(layer.onsetMs, 0.0, 1000.0);
        const auto onset = std::min<std::int64_t>(std::llround(onsetMs * rate / 1000.0), maximum - 2);
        const int tone = height + std::clamp(layer.offsetSemitones, -24, 24);
        const double hz = toneHz(tone);
        Envelope envelope = envelopeFor(layer, std::max(1.0, durationMs - onsetMs), rate);
        // Stufe 34d (IK2-3 a): eine Kern-Schicht rechnet ihren Ton im Kern — eine Note mit Stufe,
        // gehalten bis zum Ende der Huelle; sie klingt danach so lange, wie der Kern es sagt
        // (die Hammer-Saite: Daempfer und Saite, nicht Release)
        const std::shared_ptr<const core_models::ToneCore> toneCore = toneCoreFor(layer);
        core_models::ToneJob job;
        // Stufe 31c-7 (AW1 a, FT1 a): mit Koerper klingt der Ton durch seine Antwort — er wird
        // um ihre Laenge laenger
        std::shared_ptr<const Sound> soundboardSound;
        std::int64_t afterSoundboard = 0;
        // Stufe 34k-7e: ein Kern mit dem Koerper am Steg rechnet seinen Ton gleich hier — sein Ende ergibt sich am Druck (NK1 a)
        std::vector<float> atBridge;
        if (toneCore && bridgeInJob(layer))
        {
            std::int64_t slot = maximum - onset;
            // RA1 a (S241): endet der Ton am Abdaempfen (`endeMs`), rechnet der Kern nur bis dorthin und eine Reserve — der Rest fiele
            // in `rendereTon` ohnehin weg. Die Reserve deckt die Blende von `rechneStegTon` und die Breite des Umsetzers, so bleibt
            // jeder behaltene Wert Bit fuer Bit wie mit der Grenze `kTonMaxSekunden`.
            if (spec != nullptr && spec->endMs > 0)
            {
                const std::int64_t toEnd = std::llround(spec->endMs * static_cast<double>(rate) / 1000.0) - onset +
                                             std::llround(kLimitAfterEndS * rate);
                slot = std::clamp<std::int64_t>(toEnd, 2, slot);
            }
            envelope.end = std::clamp<std::int64_t>(envelope.end, 1, std::max<std::int64_t>(1, slot - 1));
            atBridge = computeAtBridge(instrument, layer, *toneCore, tone, hz, spec, envelope.end, onset, slot, rate);
            const auto soundingFrames = static_cast<std::int64_t>(atBridge.size() / 2);
            envelope.end = std::min(envelope.end, std::max<std::int64_t>(1, soundingFrames));
            envelope.out = std::max<std::int64_t>(0, soundingFrames - envelope.end);
        }
        else if (toneCore)
        {
            job = core_models::singleNote(tone, hz, spec != nullptr ? spec->velocityLevel : 0, envelope.end, 0, rate);
            // 34m-8 (BW1 a, BW2 a): Fall, Doit und Growl der Note (nur ein Kern mit `geblaseneSpielweise` liest sie)
            if (spec != nullptr)
            {
                job.seed = spec->seed;  // 34m-10d-1 (SA1 a): je Vorkommen
                core_models::ChainNote& n = job.notes.front();
                n.endGesture = (spec->articulations & kFall) != 0   ? core_models::EndGesture::Fall
                             : (spec->articulations & kDoit) != 0 ? core_models::EndGesture::Doit
                                                                     : core_models::EndGesture::None;
                n.growl = (spec->articulations & kGrowl) != 0;
                // 34m-10h-3 (BH1 a): die gebundenen Noten als Glieder derselben Kette — die Endgeste gehoert der letzten
                if (slursBlown(layer))
                    for (const ToneChange& w : spec->contour)
                    {
                        core_models::ChainNote& previous = job.notes.back();
                        const core_models::Frames start =
                            std::max<core_models::Frames>(std::llround(w.ms * static_cast<double>(rate) / 1000.0) - onset, previous.start + 1);
                        if (start >= previous.end) break;  // nach dem Ende des Tons: kein Glied mehr
                        core_models::ChainNote link;
                        link.start = start;
                        link.end = previous.end;
                        link.note = std::clamp(w.height + tone - height, 0, 127);
                        link.hz = toneHz(link.note);
                        link.slur = w.glides ? core_models::Slur::Slide : w.soft ? core_models::Slur::Soft : core_models::Slur::Legato;
                        link.velocityLevel = w.velocityLevel;
                        link.growl = w.growl;
                        link.endGesture = std::exchange(previous.endGesture, core_models::EndGesture::None);
                        previous.end = start;
                        job.notes.push_back(link);
                    }
            }
            // Stufe 34h-5 (TM2 a): die festen Werte der Spuren des Kerns am Beginn des Tons (Spielweise einer Drum-Spur
            // oder Kit-Rolle) — vor dem Nachklang, ein Wirbel verlaengert ihn
            if (spec != nullptr)
                for (const CoreLaneValue& w : spec->coreTracks)
                    job.lanes.push_back(core_models::Lane{w.name.toStdString(), {core_models::LanePoint{0, w.value}}});
            // Stufe 34j-7 (ZV3 a): ein Kern mit dauernder Anregung liest Expression, Pitch und Vibrato ueber die Zeit
            if (spec != nullptr && continuousExcitation(layer))
                appendContours(*spec, rate, onset, job, layer.vibratoCent);
            else if (const core_models::CoreType* type = spec != nullptr ? core_models::cores().type(layer.coreName.toStdString()) : nullptr; type != nullptr)
                appendDamper(*spec, type->info.damperLane, rate, onset, job);  // S306 (HP7-3 a)
            if (!layer.bodyRef.isEmpty())
                if (const std::shared_ptr<const SoundboardInSound> noiseFloor = soundboardFor(layer))
                {
                    soundboardSound = soundboardResponseFor(*noiseFloor, tone, rate);
                    // 31i-8 (LT2 a): der Boden bremst die Saite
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
            // Stufe 25c: ein Ton mit Verlauf oder Bend laeuft auf einer Bahn (Legato, Slide, Bend)
            std::optional<Trajectory> trajectory;
            // Stufe 28c-2a (SF6 a): Vibrato hat jede Saite (der Finger), Pitch nur mit Vibratohebel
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
                performance.art.trajectory = &*trajectory;
                performance.art.legatoLevel = std::clamp(layer.legatoLevel, 0.0, 1.0);
            }
            if (expression)
            {
                performance.art.expression = &*expression;
                performance.art.expressionFrom = onset;
            }
            if (layer.stringModel == StringModel::ExtendedKs)
                computeStringKs(layer, performance.tone, stringHz, envelope, rate, layerThickness, performance.art, one);
            else
                computeStringWg(layer, stringHz, envelope, rate, layerThickness, instrument.strings.scaleLengthMm, performance.art, one);
            if (performance.factor != 1.0)
                for (float& value : one) value = static_cast<float>(value * performance.factor);
        }
        else
        {
            // Stufe 25c-4: Follow string — die Tonhoehe geht den Weg der Hand mit; Own note
            // spielt die Note, wie sie ist (auch beim Bend)
            std::optional<HandPath> hand;
            if (withContour && layer.followsString)
                hand.emplace(rate, tone, std::clamp(layer.offsetSemitones, -24, 24), spec->contour, spec->bend,
                             instrument.strings.fretless, glideMs);
            // Stufe 28c-1b: die Spuren Pitch und Vibrato des Musters — die Tonhoehe bis
            // *Pitch range*, das Vibrato mit Rate und Einsatz der Schicht, ohne Rate 5,5 Hz
            // ohne Einsatz (SK10 a)
            if (withLanes)
            {
                if (!hand) hand.emplace(rate, tone, 0, std::vector<ToneChange>{}, std::vector<ToneBend>{}, true, glideMs);
                // Stufe 28c-2a (SF7 a): eine Schicht mit Follow string folgt der Saite, wo die Saite
                // die Spur traegt — dem Vibrato immer, Pitch mit Vibratohebel in seinen Grenzen;
                // ohne Hebel rechnet sie Pitch selbst, mit ihrer Pitch range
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
                // Stufe 34d: der Kern (der Fluegel: `kern::hammer::HammerKern`) — ohne Koerper der Ton auf
                // beiden Seiten gleich, mit Koerper (31c-7) gefaltet mit seiner Antwort je Hoerort
                job.notes.front().end = envelope.end;
                job.frames = std::max<std::int64_t>(1, frames - afterSoundboard);
                std::vector<float> mono;
                toneCore->compute(job, mono);
                // 31e-2 (MS1 a): die Kraft der Schicht, die mitschwingen laesst, fuer die Fenster des Mitschwingens ablegen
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
            else if (layer.oscillation == Oscillation::Form)
                computeShape(layer, hz, envelope, rate, one, path);
            else
                computeOscillation(layer, hz, envelope, rate, one, path);
            // Stufe 28c-2b (SK12 a): eine Schicht ohne Saite nimmt die Expression am Ende — ausser ein Kern mit dauernder
            // Anregung (34j-7, SK4 a): dort ist sie der Wind und steht schon im Auftrag
            // seit 34k-8e (EX1 a): ein Kern, der die Saiten spielt, nimmt sie nur, wenn er die Spur liest — wie eine Saite ohne
            // Tonabnehmer (SF6 a)
            if (expression && !(toneCore && continuousExcitation(layer)) &&
                !(corePlaysStrings(layer) && !coreReadsLane(layer, core_models::lane::kExpression)))
            {
                ExpressionPath::Reader reader(*expression);
                for (std::size_t i = 0; i + 1 < one.size(); i += 2)
                {
                    const auto level = static_cast<float>(reader.level(onset + static_cast<std::int64_t>(i / 2)));
                    one[i] *= level;
                    one[i + 1] *= level;
                }
            }
        }
        // der Klang endet bei null — auch wenn hinter der Envelope ein Filter nachschwingt
        // (die Saite und eine Kern-Schicht enden von selbst; bis 34d war der Fluegel eine Saite)
        if (!isCoreLayer(layer) && layer.oscillation != Oscillation::String && filterAfterEnvelope(layer))
            fadeOut(one, rate);
        // Pan (Stufe 18): das Gesetz von Spur und Muster. In der Mitte bleibt jeder Wert,
        // wie er ist — alte Instrumente rechnen Bit fuer Bit wie vorher.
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
            sound.data.swap(one);  // eine Schicht allein: ihre Werte, unveraendert
            first = false;
            continue;
        }
        first = false;
        const auto ab = static_cast<std::size_t>(2 * onset);
        if (sound.data.size() < ab + one.size()) sound.data.resize(ab + one.size(), 0.0f);
        for (std::size_t i = 0; i < one.size(); ++i) sound.data[ab + i] += one[i];
    }
    if (sound.data.empty())
    {
        // keine Schicht an: so lang wie die Note, still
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
                           [&](const Layer& s) { return s.an && carries(s); });
    };
    switch (lane)
    {
        case ControlLane::Sustain:
        case ControlLane::Sostenuto:
            // Stufe 28b: mit Saiten halten die Pedale nur die Schichten mit Own note
            return anyLayer([&](const Layer& s) { return !withStrings || !layerFollowsString(s); });
        case ControlLane::Expression:
            // Stufe 28c-2b: an der Saite nur mit Tonabnehmer; seit 34k-8e (EX1 a) an einem Kern, der die Saiten spielt, nur
            // wenn er die Spur liest (die akustische Saite des Kerns hat keinen Tonabnehmer, SF6 a)
            return anyLayer([&](const Layer& s) {
                if (corePlaysStrings(s)) return coreReadsLane(s, core_models::lane::kExpression);
                return !withStrings || !isStringLayer(s) || hasPickup(s);
            });
        case ControlLane::Vibrato:
            return anyLayer([](const Layer& s) { return !corePlaysStrings(s) || coreReadsLane(s, core_models::lane::kVibrato); });
        case ControlLane::Pitch:
            // Stufe 28c-2a: an der Saite nur mit Vibratohebel; seit 34k-8e an einem Kern, der die Saiten spielt, nur wenn er
            // die Spur liest (ZG2 a: kein Hebel)
            return anyLayer([&](const Layer& s) {
                if (corePlaysStrings(s)) return coreReadsLane(s, core_models::lane::kPitch);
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
        if (!s.an) continue;
        if (!isStringLayer(s))
            range = std::max(range, std::clamp(s.pitchRangeHt, 0.0, kPitchRangeMax));
        else if (instrument.strings.hasTremoloArm())
            range = std::max({range, instrument.strings.tremoloArmDownHt, instrument.strings.tremoloArmUpHt});
    }
    return std::min(range, kPitchSemitonesMax);
}

std::vector<double> bodyImpulseResponse(BodyKind art, int rate, int frames)
{
    Body body(art, rate);
    if (!body.an() || frames <= 0) return {};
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

Resonance pickupResonance(PickupKind art, double cablePf)
{
    // je Bauart: Bezugsfrequenz, Bezugskapazitaet, Guete (Belege in Instrument.hpp)
    double referenceHz = 0.0;
    double referencePf = 0.0;
    double qFactor = 0.0;
    if (art == PickupKind::SingleCoil)
    {
        referenceHz = 3500.0;
        referencePf = 600.0;
        qFactor = std::pow(10.0, 4.0 / 20.0);  // +4 dB Ueberhoehung, 20 lg Q
    }
    else if (art == PickupKind::Humbucker)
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
    // abdaempfen (S-M3 a): bis zum Ende still, die letzten Millisekunden ausgeblendet
    const std::int64_t end = std::max<std::int64_t>(1, std::llround(tone.endMs * static_cast<double>(rate) / 1000.0));
    if (sound.frames() <= end) return sound;  // er endet von selbst vorher
    const std::int64_t fade = std::min<std::int64_t>(end, std::max<std::int64_t>(1, std::llround(kDampOutMs * rate / 1000.0)));
    const std::int64_t ab = end - fade;
    for (std::int64_t f = ab; f < end; ++f)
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
    // GS-5-1 (GS12 a): die Spuren der eingeschalteten Kern-Schichten ohne die Steuer-Spuren; der Bereich aus der Angabe
    // gleichen Namens in der Tafel (Ganzzahl oder Zahl), sonst ein Schalter 0 … 1
    static const std::vector<std::string_view> controller = {core_models::lane::kExpression, core_models::lane::kPitch, core_models::lane::kVibrato,
                                                         core_models::lane::kBend};
    // 31f/31g (UF12 a, SF6 a): ein Pedal der Tastatur nur, wo die Ausstattung es traegt — der Fluegel Una corda, das Upright
    // Soft und Practice
    const auto missingPedal = [&](const std::string& name) {
        const PedalArt art = pedalFromName(QString::fromStdString(name));
        if (art != PedalArt::UnaCorda && art != PedalArt::Soft && art != PedalArt::Moderator) return false;
        if (!instrument.keyboard) return false;  // ohne Angabe zur Tastatur wie bisher
        const Keyboard& t = *instrument.keyboard;
        return t.left != art && t.center != art && t.right != art;
    };
    std::vector<CoreSwitch> switchControl;
    for (const Layer& s : instrument.layers)
    {
        if (!s.an || !isCoreLayer(s)) continue;
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        if (type == nullptr) continue;
        for (const std::string& name : type->info.lanes)
        {
            if (std::find(controller.begin(), controller.end(), name) != controller.end()) continue;
            if (missingPedal(name)) continue;
            if (type->readsLane && !type->readsLane(s.coreValues, name)) continue;  // S304 (RG1 a): Register nur am Cembalo
            // 34m-10e (AT3-1 a): eine Linie ist kein Schalter
            if (std::any_of(type->info.lines.begin(), type->info.lines.end(), [&](const core_models::CoreLine& l) { return l.name == name; }))
                continue;
            CoreSwitch k{QString::fromStdString(name)};
            if (const core_models::ParameterSpec* a = core_models::findSpec(type->table, name);
                a != nullptr && (a->art == core_models::ValueKind::Integer || a->art == core_models::ValueKind::Number))
            {
                k.from = a->from;
                k.to = a->to;
                k.integer = a->art == core_models::ValueKind::Integer;
                // 34m-8 (BW5 a): der Wert ohne Spur — der des Instruments, sonst die Vorgabe der Tafel
                const auto numberOf = [](const core_models::Value& w, double fallback) {
                    if (const auto* d = std::get_if<double>(&w)) return *d;
                    if (const auto* i = std::get_if<std::int64_t>(&w)) return static_cast<double>(*i);
                    return fallback;
                };
                k.defaultValue = numberOf(a->defaultValue, 0.0);
                if (const core_models::Value* w = s.coreValues.find(name)) k.defaultValue = numberOf(*w, k.defaultValue);
            }
            // S304 (RG1 a): der Lautenzug steht in der Tafel als Wahl off / on
            else if (a != nullptr && a->art == core_models::ValueKind::Choice && a->choices == std::vector<std::string>{"off", "on"})
            {
                const core_models::Value* w = s.coreValues.find(name);
                const auto* text = std::get_if<std::string>(w != nullptr ? w : &a->defaultValue);
                k.integer = true;
                k.defaultValue = text != nullptr && *text == "on" ? 1.0 : 0.0;
            }
            // 34m-8 (Skizze S271): die Namen der Stufen aus den Werten des Instruments (mute: open und die Art je Daempfer)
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
    // 34m-10e (AT3-1 a): die Linien der eingeschalteten Kern-Schichten, je Name die erste
    std::vector<CoreLineSpec> lines;
    for (const Layer& s : instrument.layers)
    {
        if (!s.an || !isCoreLayer(s)) continue;
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        if (type == nullptr) continue;
        for (const core_models::CoreLine& l : type->info.lines)
        {
            CoreLineSpec k{QString::fromStdString(l.name), l.from, l.to, l.defaultValue, QString::fromStdString(l.unit)};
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
        if (!s.an || !isCoreLayer(s)) continue;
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
                                                [](const Layer& s) { return s.an && continuousExcitation(s); });  // 34m-8 (BW5 a)
    info.blown = std::any_of(instrument.layers.begin(), instrument.layers.end(), [](const Layer& s) {
        if (!s.an || !isCoreLayer(s)) return false;
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        return type != nullptr && type->info.blownArticulation;
    });  // 34m-8 (BW1 a, BW2 a)
    // 34m-10h-3 (BH1 a): bindet eine Schicht geblasene Noten, welche klingen neben ihr, und welche Tasten klingen
    info.slurs = !instrument.strings.isStringInstrument() &&
                      std::any_of(instrument.layers.begin(), instrument.layers.end(), [](const Layer& s) { return s.an && slursBlown(s); });
    if (info.slurs)
    {
        info.ownLayers = std::any_of(instrument.layers.begin(), instrument.layers.end(),
                                               [](const Layer& s) { return s.an && !slursBlown(s) && !layerFollowsString(s); });
        for (const core_models::PlayableKey& t : corePlayableKeys(instrument)) info.soundingKeys.push_back(t.note);
    }
    info.harp = harpOf(instrument);  // GS-5-4, GS-5-5 (GS13 a, GS14 a)
    info.sympatheticResonance = sympatheticInfo(instrument);  // 31e-2 (UF8 a, MS1 a)
    info.noises = noiseInfo(instrument);  // S303 (GR2 a)
    info.randomPerOccurrence = std::any_of(instrument.layers.begin(), instrument.layers.end(), [](const Layer& s) {
        if (!s.an || !isCoreLayer(s)) return false;
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        return type != nullptr && type->randomPerOccurrenceFrom && type->randomPerOccurrenceFrom(s.coreValues);
    });  // 34m-10d-1 (SA1 a)
    // 34m-10f-3: das Flussgesetz der ersten eingeschalteten Kern-Schicht, die eines hat
    for (const Layer& s : instrument.layers)
    {
        if (!s.an || !isCoreLayer(s)) continue;
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        if (type == nullptr || !type->flowLawFrom) continue;
        core_models::FlowLaw law = type->flowLawFrom(s.coreValues);
        if (!law) continue;
        info.flow = FlowInfo{std::make_shared<const core_models::FlowLaw>(std::move(law)),
                                       QString::fromStdString(type->info.breathLine)};
        break;
    }
    // 34m-10f-5 (ST1 a): die Streuung der Intonation der ersten eingeschalteten Kern-Schicht, die eine hat — nur mit einer Linie
    for (const Layer& s : instrument.layers)
    {
        if (!s.an || !isCoreLayer(s)) continue;
        const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
        if (type == nullptr || !type->spreadLawFrom || type->info.spreadLine.empty()) continue;
        core_models::SpreadLaw law = type->spreadLawFrom(s.coreValues);
        if (!law) continue;
        info.spread = SpreadInfo{std::make_shared<const core_models::SpreadLaw>(std::move(law)),
                                          QString::fromStdString(type->info.spreadLine)};
        break;
    }
    // S306 (HP7-3 a): die Schichten, deren Daempfer der Spur *Sustain* folgt
    std::vector<std::pair<int, core_models::DamperLaw>> damper;  // Versatz der Schicht, Gesetz
    bool other = false;
    QString damperLane;
    for (const Layer& s : instrument.layers)
    {
        if (!s.an) continue;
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
            if (holeInstrument(soundRef, instrument)) info = infoOf(instrument);
            place = remembered->emplace(soundRef, std::move(info)).first;
        }
        return place->second;
    };
}

}  // namespace lumi::loop
