/**
 * @file RecordingClock.hpp
 * @brief Loop: a recording tied to the playback — where a recorded sample lies in the clock
 *        of the playback, the latency, the take and the loop that plays along
 *        (docs/audio/Loop_Konzept.md §4p, stage 15k-1; Patrik's decisions WV10 a, WV10-1 a,
 *        WR1 a, sketch SK15k-1 a)
 *
 * **The clock.** While recording, the engine reads a clock of the playback at every block
 * (`IAudioEngine::setRecordClock`) — for the loop the position of the sound generator.
 * The markers yield an **offset**: sample k of the recording arrived when the clock was at
 * k + offset (the median over all blocks: the jitter of the blocks drops out).
 *
 * **The latency.** What the clock is playing is heard later, and what is sung arrives
 * later — both together are the latency L in samples. So at sample k the position
 * k + offset − L was played. It is measured with the same clock:
 * `ClickProvider` plays clicks at known positions, `measureLatency` finds them in the recording.
 * Any fixed distance between the clock and what is heard is thus contained in L — the value holds
 * for every generator in the mixer of the engine, so for the loop too.
 *
 * The clock is not tied to wave clips: notes will use it later (live loop mode, WV10 a).
 * No Qt widget.
 */
#pragma once

#include "audio/IAudioEngine.hpp"
#include "loop/Loop.hpp"

#include <QString>

#include <atomic>
#include <cstdint>
#include <optional>
#include <vector>

namespace lumi::loop
{

/// The offset of the recording against the clock: the median of clock − recorded over the
/// markers at which the clock had advanced since the previous one (before that it stands still).
/// Empty = no such marker.
[[nodiscard]] std::optional<std::int64_t> clockOffset(const std::vector<IAudioEngine::RecordClockMark>& markers);

// --- Measuring the latency (*Measure latency*, SK15k-1 a B) --------------------------

/// The number of clicks, their distance, and the pre-roll before the first one (set by Claude).
inline constexpr int kLatencyClicks = 5;
inline constexpr double kClickDistanceS = 0.5;
inline constexpr double kClickPreRollS = 0.3;
/// How far behind a click it is searched for in the recording.
inline constexpr double kMaxLatencyS = 0.4;
/// The length of a click: a decaying tone of 1 kHz.
inline constexpr double kClickS = 0.01;

/// Where the clicks lie in the clock of the `ClickProvider`, in samples.
[[nodiscard]] std::vector<std::int64_t> clickPositions(int rate);
/// The length of a measurement: until time is left for the latency after the last click.
[[nodiscard]] std::int64_t measurementFrames(int rate);
/// The value of a click `i` samples after its start; 0 after it.
[[nodiscard]] float clickValue(std::int64_t i, int rate);

/// Plays the clicks of a measurement — a generator in the mixer of the engine. Its position is
/// the clock of the measurement.
class ClickProvider final : public IAudioGenerator
{
public:
    explicit ClickProvider(int rate);
    void render(float* out, int frames) override;
    /// The clock: the number of samples computed.
    [[nodiscard]] std::int64_t clock() const { return m_position.load(); }
    /// Have all clicks been played and has the time for their latency passed?
    [[nodiscard]] bool done() const { return clock() >= measurementFrames(m_rate); }
    [[nodiscard]] int rate() const { return m_rate; }

private:
    int m_rate;
    std::vector<std::int64_t> m_clicks;
    std::atomic<std::int64_t> m_position{0};
};

/// What a measurement found.
struct LatencyMeasurement
{
    std::optional<double> ms;  ///< the median of the clicks found; empty = too few found
    double spreadMs = 0.0;   ///< largest minus smallest
    int found = 0;
    int expected = 0;
};

/// Search for the clicks `clicks` (positions in the clock) in the recording `stereo`, which is
/// aligned to the clock with `offset`: per click the first sample that reaches half of the peak in
/// its window (up to `kMaxLatencyS`) — only if the peak lies clearly above the noise before the
/// first click. At least three must be found.
[[nodiscard]] LatencyMeasurement measureLatency(const std::vector<float>& stereo, std::int64_t offset,
                                        const std::vector<std::int64_t>& clicks, int rate);

/// The remembered latency for this pair of input and output (names of the devices), in ms;
/// empty = none yet.
[[nodiscard]] std::optional<double> rememberedLatencyMs(const QString& input, const QString& output);
void rememberLatencyMs(const QString& input, const QString& output, double ms);

// --- The take ------------------------------------------------------------------------

/// From the recording `stereo` (aligned to the clock with `offset`, latency `latency`) the segment
/// that belongs to the playback from `fromClock` to `toClock`. What would lie before the start of the
/// recording is silent — so the take stays in its place.
[[nodiscard]] std::vector<float> cutTake(const std::vector<float>& stereo, std::int64_t offset,
                                              std::int64_t latency, std::int64_t fromClock, std::int64_t toClock);

// --- The loop that plays along with the recording --------------------------------------

/// The maximum length of a take (set by Claude).
inline constexpr double kTakeMaxSeconds = 600.0;

/// *Play while recording* (Patrik's decisions MH1 a, MH2 a, S169): what can be heard during the
/// take. Without headphones the microphone hears the speakers — then nothing. The values are
/// stored like this in the settings (`loop/recordPlayWhile`).
enum class Monitor
{
    LoopAndClick = 0,  ///< *Loop and click*: count in, the take sits in time (headphones)
    ClickOnly = 1,      ///< *Click only*: count in, only the click keeps playing (headphones)
    Free = 2,          ///< *Nothing — record right away*: like a sample, nothing plays (MH2 a)
};

/// What is recorded (SK15k-1 a A).
struct WaveRecordingPlan
{
    int startBar = 0;   ///< *Starts at bar*: the take starts here (0 = the first bar)
    int countIn = 1;  ///< *Count-in* in bars, 0 … 2
    int bars = 0;       ///< *Length* in bars; 0 = until *Stop*
    Monitor monitor = Monitor::Free;  ///< *Play while recording* (default MH2 a)

    [[nodiscard]] bool operator==(const WaveRecordingPlan&) const = default;
};

/// The loop the player plays for the recording, and where in it playing and recording happen.
struct RecordingVersion
{
    Loop loop;
    int playbackBar = 0;   ///< the playback starts here (with the count-in)
    int recordingBar = 0;  ///< the take starts here
};

/// The version for recording: if the count-in reaches before bar 0, all clips move back by that
/// many bars; plus a channel with the click (`kit:hat_closed` on every beat, beat one
/// louder) — during the count-in and the recording. With *Loop and click* to the end of the take,
/// with *Length* "until Stop" to the end of the loop. With *Click only* the loop ends at the
/// recording bar (`cutFrom`), and the click reaches to the end of the take — with "until Stop"
/// to `kTakeMaxSeconds`, so that the player does not jump back to the start.
/// `Monitor::Free` plays no version (the window then records like a sample).
[[nodiscard]] RecordingVersion recordingVersion(const Loop& loop, const WaveRecordingPlan& plan);

/// The loop ends at the bar `bar`: clips from there on are dropped, a repeat that reaches across it
/// plays a copy of its pattern shortened to the bars before it (`<Name> (count-in)`, with
/// effects and curve of the clip, not frozen). Then `sanitize`.
void cutFrom(Loop& loop, int bar);

/// One bar in samples at `rate` (the way the compute core computes it).
[[nodiscard]] double barFrames(const Loop& loop, int rate);

// --- The indicator light (decision Patrik LD1 a, S169) ---------------------------------

/// What the light in the window shows: briefly on at every beat, bright on beat one.
enum class IndicatorLight
{
    Off,
    Beat,
    One,
};
/// How long it is lit per beat, in seconds (set by Claude).
inline constexpr double kIndicatorLightS = 0.12;
/// The light at the position `position` (samples from the start of bar 0, at `rate`):
/// beats and bars by tempo and time signature of `loop`. Before 0: off.
[[nodiscard]] IndicatorLight indicatorLightAt(std::int64_t position, const Loop& loop, int rate);

/// A clock that only advances in blocks (the recording every 25 ms, the player per buffer),
/// extrapolated between the blocks by the elapsed time — otherwise the light would jitter by one
/// block. At most `kAheadS` beyond the last reading.
class SmoothClock
{
public:
    static constexpr double kAheadS = 0.05;
    /// Read the raw reading `raw` at the time `ms`; the time is only remembered when the reading changes.
    void read(std::int64_t raw, std::int64_t ms);
    /// The position at the time `ms` at `rate`; 0 before the first read.
    [[nodiscard]] std::int64_t now(std::int64_t ms, int rate) const;
    void forget() { m_raw = -1; }

private:
    std::int64_t m_raw = -1;
    std::int64_t m_ms = 0;
};

}  // namespace lumi::loop
