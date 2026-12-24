/**
 * @file AufnahmeUhr.cpp
 * @brief Loop: eine Aufnahme an der Wiedergabe (Stufe 15k-1, S169)
 */

#include "loop/RecordingClock.hpp"

#include <QSettings>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::loop
{

namespace
{

constexpr int kMinFound = 3;
const QString kClickName = QStringLiteral("Click (recording)");
std::int64_t median(std::vector<std::int64_t> values)
{
    const auto center = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
    std::nth_element(values.begin(), center, values.end());
    return *center;
}

/// Ein Name fuer die Latenz in den Einstellungen: ohne `/` und `\` (sie trennten Gruppen).
QString keyPart(QString name)
{
    name.replace(QLatin1Char('/'), QLatin1Char('_'));
    name.replace(QLatin1Char('\\'), QLatin1Char('_'));
    return name.isEmpty() ? QStringLiteral("default") : name;
}

QString latencyKey(const QString& input, const QString& output)
{
    return QStringLiteral("loop/latency/") + keyPart(input) + QLatin1Char('|') + keyPart(output);
}

}  // namespace

std::optional<std::int64_t> clockOffset(const std::vector<IAudioEngine::RecordClockMark>& markers)
{
    // nur Bloecke, waehrend derer die Uhr lief — vor dem Start der Wiedergabe steht sie still
    std::vector<std::int64_t> distances;
    distances.reserve(markers.size());
    for (std::size_t i = 1; i < markers.size(); ++i)
        if (markers[i].clock > markers[i - 1].clock) distances.push_back(markers[i].clock - markers[i].recorded);
    if (distances.empty()) return std::nullopt;
    return median(std::move(distances));
}

std::vector<std::int64_t> clickPositions(int rate)
{
    std::vector<std::int64_t> positions;
    for (int i = 0; i < kLatencyClicks; ++i)
        positions.push_back(std::llround((kClickPreRollS + i * kClickDistanceS) * rate));
    return positions;
}

std::int64_t measurementFrames(int rate)
{
    return std::llround((kClickPreRollS + (kLatencyClicks - 1) * kClickDistanceS + kMaxLatencyS + 0.1) * rate);
}

float clickValue(std::int64_t i, int rate)
{
    const auto length = static_cast<std::int64_t>(kClickS * rate);
    if (i < 0 || i >= length || rate <= 0) return 0.0f;
    const double t = static_cast<double>(i) / rate;
    // ein Ton von 1 kHz, der in 10 ms abklingt — kurz und scharf, gut wiederzufinden
    return static_cast<float>(0.8 * std::sin(2.0 * std::numbers::pi * 1000.0 * t) * (1.0 - t / kClickS));
}

ClickProvider::ClickProvider(int rate) : m_rate(rate), m_clicks(clickPositions(rate)) {}

void ClickProvider::render(float* out, int frames)
{
    const std::int64_t from = m_position.load();
    for (int f = 0; f < frames; ++f)
    {
        float value = 0.0f;
        for (const std::int64_t k : m_clicks) value += clickValue(from + f - k, m_rate);
        out[2 * f] = value;
        out[2 * f + 1] = value;
    }
    m_position.store(from + frames);
}

LatencyMeasurement measureLatency(const std::vector<float>& stereo, std::int64_t offset,
                          const std::vector<std::int64_t>& clicks, int rate)
{
    LatencyMeasurement m;
    m.expected = static_cast<int>(clicks.size());
    const auto n = static_cast<std::int64_t>(stereo.size() / 2);
    if (n == 0 || rate <= 0 || clicks.empty()) return m;
    const auto magnitude = [&stereo](std::int64_t k) {
        return std::max(std::abs(stereo[static_cast<std::size_t>(2 * k)]), std::abs(stereo[static_cast<std::size_t>(2 * k + 1)]));
    };
    // das Rauschen: die Spitze vor dem ersten Klick (dort spielt noch nichts)
    float whiteNoise = 0.0f;
    for (std::int64_t k = 0; k < std::min(n, clicks.front() - offset); ++k) whiteNoise = std::max(whiteNoise, magnitude(k));
    const auto window = static_cast<std::int64_t>(kMaxLatencyS * rate);
    std::vector<std::int64_t> latencies;
    for (const std::int64_t click : clicks)
    {
        // gesucht wird ab der Stelle, an der der Klick ohne Latenz ankaeme
        const std::int64_t from = std::max<std::int64_t>(0, click - offset);
        const std::int64_t to = std::min(n, from + window);
        if (to <= from) continue;
        float peak = 0.0f;
        for (std::int64_t k = from; k < to; ++k) peak = std::max(peak, magnitude(k));
        if (peak < 0.01f || peak < 4.0f * whiteNoise) continue;
        for (std::int64_t k = from; k < to; ++k)
            if (magnitude(k) >= 0.5f * peak)
            {
                latencies.push_back(offset + k - click);
                break;
            }
    }
    m.found = static_cast<int>(latencies.size());
    if (m.found < kMinFound) return m;
    const auto [smallest, largest] = std::minmax_element(latencies.begin(), latencies.end());
    m.spreadMs = static_cast<double>(*largest - *smallest) * 1000.0 / rate;
    m.ms = static_cast<double>(median(latencies)) * 1000.0 / rate;
    return m;
}

std::optional<double> rememberedLatencyMs(const QString& input, const QString& output)
{
    const QVariant value = QSettings().value(latencyKey(input, output));
    if (!value.isValid()) return std::nullopt;
    bool ok = false;
    const double ms = value.toDouble(&ok);
    return ok ? std::optional<double>(ms) : std::nullopt;
}

void rememberLatencyMs(const QString& input, const QString& output, double ms)
{
    QSettings().setValue(latencyKey(input, output), ms);
}

std::vector<float> cutTake(const std::vector<float>& stereo, std::int64_t offset, std::int64_t latency,
                                std::int64_t fromClock, std::int64_t toClock)
{
    if (toClock <= fromClock) return {};
    const auto n = static_cast<std::int64_t>(stereo.size() / 2);
    // Abtastwert k gehoert zur gespielten Stelle k + versatz − latenz
    const std::int64_t first = fromClock - offset + latency;
    std::vector<float> take(static_cast<std::size_t>(2 * (toClock - fromClock)), 0.0f);
    for (std::int64_t i = 0; i < toClock - fromClock; ++i)
    {
        const std::int64_t k = first + i;
        if (k < 0 || k >= n) continue;
        take[static_cast<std::size_t>(2 * i)] = stereo[static_cast<std::size_t>(2 * k)];
        take[static_cast<std::size_t>(2 * i + 1)] = stereo[static_cast<std::size_t>(2 * k + 1)];
    }
    return take;
}

RecordingVersion recordingVersion(const Loop& loop, const WaveRecordingPlan& plan)
{
    RecordingVersion f;
    f.loop = loop;
    const int start = std::max(0, plan.startBar);
    const int countIn = std::clamp(plan.countIn, 0, 2);
    // reicht das Einzaehlen vor Takt 0, ruecken alle Clips nach hinten
    const int shifted = std::max(0, countIn - start);
    for (Channel& channel : f.loop.channels)
        for (LoopClip& clip : channel.clips) clip.startBar += shifted;
    f.recordingBar = start + shifted;
    f.playbackBar = f.recordingBar - countIn;

    // die Takte des Takes, die die Fassung traegt: bei Loop and click bis Stop bis zum Ende des
    // Loops (dann beginnt er von vorn); bei Click only schweigt der Loop ab dem Take, und der
    // Klick muss bis zur hoechsten Laenge reichen, sonst sprang der Spieler zurueck an den Anfang
    const int pass = f.loop.passBars();
    const double barS = f.loop.bpm > 0.0 ? 60.0 / f.loop.bpm * f.loop.beatsPerBar : 2.0;
    const int recording = plan.bars > 0                                  ? plan.bars
                         : plan.monitor == Monitor::LoopAndClick ? std::max(1, pass - f.recordingBar)
                                                                         : static_cast<int>(std::ceil(kTakeMaxSeconds / barS)) + 1;
    if (plan.monitor != Monitor::LoopAndClick) cutFrom(f.loop, f.recordingBar);
    // der Klick: auf jedem Schlag, die Eins lauter
    Pattern click;
    click.name = kClickName;
    for (int n = 2; f.loop.findPattern(click.name) != nullptr; ++n) click.name = kClickName + QStringLiteral(" %1").arg(n);
    click.bars = 1;
    click.lanes = {{QStringLiteral("Click"), QStringLiteral("kit:hat_closed"), 1.0, 0.0, false}};
    std::vector<double> row(static_cast<std::size_t>(f.loop.stepsPerBar()), 0.0);
    for (int beat = 0; beat < f.loop.beatsPerBar; ++beat)
        row[static_cast<std::size_t>(beat * f.loop.stepsPerBeat)] = beat == 0 ? 1.0 : 0.6;
    click.rows = {row};
    f.loop.pattern.push_back(click);
    Channel channel;
    channel.name = click.name;
    channel.clips = {LoopClip(click.name, f.playbackBar, countIn + recording)};
    f.loop.channels.push_back(std::move(channel));
    f.loop.sanitize();
    return f;
}

void cutFrom(Loop& loop, int bar)
{
    std::vector<Pattern> copies;
    for (Channel& channel : loop.channels)
    {
        std::vector<LoopClip> remaining;
        for (const LoopClip& clip : channel.clips)
        {
            const Pattern* pattern = loop.findPattern(clip.pattern);
            if (pattern == nullptr || clip.startBar >= bar) continue;
            const int length = std::max(1, pattern->bars);
            const int before = bar - clip.startBar;
            const int whole = std::min(clip.repeats, before / length);
            if (whole > 0)
            {
                LoopClip c = clip;
                c.repeats = whole;
                remaining.push_back(std::move(c));
            }
            const int rest = before - whole * length;
            if (whole >= clip.repeats || rest <= 0) continue;
            // die angeschnittene Wiederholung: das Muster auf die Takte davor gekuerzt (richte
            // nimmt, was dahinter liegt) — ein anderer Klang, also nicht eingefroren
            Pattern brief = *pattern;
            const QString basis = pattern->name + QStringLiteral(" (count-in)");
            brief.name = basis;
            const auto taken = [&](const QString& name) {
                return loop.findPattern(name) != nullptr ||
                       std::any_of(copies.begin(), copies.end(), [&name](const Pattern& m) { return m.name == name; });
            };
            for (int n = 2; taken(brief.name); ++n) brief.name = basis + QStringLiteral(" %1").arg(n);
            brief.bars = rest;
            LoopClip c = clip;
            c.pattern = brief.name;
            c.startBar = clip.startBar + whole * length;
            c.repeats = 1;
            c.frozen.clear();
            for (LanePoint& p : c.expression) p.position -= whole * length;  // die Kurve bleibt, wo sie war
            remaining.push_back(std::move(c));
            copies.push_back(std::move(brief));
        }
        channel.clips = std::move(remaining);
    }
    for (Pattern& m : copies) loop.pattern.push_back(std::move(m));
    loop.sanitize();
}

double barFrames(const Loop& loop, int rate)
{
    if (loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return 0.0;
    const double stepFrames = rate * 60.0 / loop.bpm / loop.stepsPerBeat;
    return stepFrames * loop.stepsPerBar();
}

IndicatorLight indicatorLightAt(std::int64_t position, const Loop& loop, int rate)
{
    if (position < 0 || loop.bpm <= 0.0 || loop.beatsPerBar <= 0 || rate <= 0) return IndicatorLight::Off;
    if (!loop.tempo.empty() && loop.stepsPerBeat > 0)
    {
        // SPT-3: der Schlag an der Stelle ueber die Tempoachse, das Leuchten ab seinem Anfang
        const TempoMap axis = loop.timeline();
        const double step = axis.stepAtMs(static_cast<double>(position) * 1000.0 / rate);
        const auto number = static_cast<std::int64_t>(std::floor(step / loop.stepsPerBeat + 1e-9));
        const double start = axis.frameAt(static_cast<double>(number) * loop.stepsPerBeat, rate);
        if (static_cast<double>(position) - start >= kIndicatorLightS * rate) return IndicatorLight::Off;
        return number % loop.beatsPerBar == 0 ? IndicatorLight::One : IndicatorLight::Beat;
    }
    const double beat = rate * 60.0 / loop.bpm;
    const auto number = static_cast<std::int64_t>(std::floor(static_cast<double>(position) / beat));
    const double inBeat = static_cast<double>(position) - static_cast<double>(number) * beat;
    if (inBeat >= kIndicatorLightS * rate) return IndicatorLight::Off;
    return number % loop.beatsPerBar == 0 ? IndicatorLight::One : IndicatorLight::Beat;
}

void SmoothClock::read(std::int64_t raw, std::int64_t ms)
{
    if (raw == m_raw) return;
    m_raw = raw;
    m_ms = ms;
}

std::int64_t SmoothClock::now(std::int64_t ms, int rate) const
{
    if (m_raw < 0) return 0;
    const auto ahead = static_cast<std::int64_t>(std::max<std::int64_t>(0, ms - m_ms) * rate / 1000);
    return m_raw + std::min(ahead, static_cast<std::int64_t>(kAheadS * rate));
}

}  // namespace lumi::loop
