/**
 * @file TimeStretcher.cpp
 * @brief Loop: duration and pitch with Signalsmith Stretch (stage 15f, S169)
 */

#include "loop/TimeStretcher.hpp"

#include "loop/PYin.hpp"
#include "loop/Psola.hpp"

#include <signalsmith-stretch.h>

#include <algorithm>
#include <cmath>
#include <random>

namespace lumi::loop
{

namespace
{

/// The seed of the random numbers (set by Claude): Stretch distributes the time per band
/// slightly at random. Fixed, so that the same sound is always computed the same way (tone cache, Freeze).
constexpr long kSeed = 0x4C756D69;  // „Lumi"

/// Two channels as pointers, from a position on — this is how Stretch reads and writes (`channel[c][i]`).
struct Channels
{
    float* left = nullptr;
    float* right = nullptr;
    float* operator[](int c) const { return c == 0 ? left : right; }
};

/// Signalsmith Stretch (externals/signalsmith-stretch, WV6 a): for any material, *General*.
/// For a piece of fixed length as in the README of the library: at the start `seek` with
/// `inputLatency()` samples, at the end `inputLatency()` silence and `flush`; the result carries
/// `outputLatency()` of pre-roll, which is dropped.
/// With `formants` Stretch keeps the envelope of the spectrum fixed (`setFormantFactor(1, true)`,
/// fundamental for the envelope per block from pYIN, `setFormantBase`) — the rival candidate to PSOLA
/// in benchmark 15h.
class TimeStretcherSignalsmith final : public TimeStretcher
{
public:
    explicit TimeStretcherSignalsmith(bool formants = false) : m_formants(formants) {}

    [[nodiscard]] std::string name() const override
    {
        return m_formants ? "Signalsmith Stretch 1.4.0, formants kept" : "Signalsmith Stretch 1.4.0";
    }
    [[nodiscard]] bool keepsFormants() const override { return m_formants; }

    [[nodiscard]] std::vector<float> compute(const std::vector<float>& stereo, int rate, std::int64_t outFrames,
                                            const std::function<double(std::int64_t)>& semitones,
                                            const std::function<double(double)>& map) const override
    {
        if (outFrames <= 0 || rate <= 0) return {};
        std::vector<float> result(static_cast<std::size_t>(2 * outFrames), 0.0f);
        const auto n = static_cast<std::int64_t>(stereo.size() / 2);
        if (n == 0) return result;

        signalsmith::stretch::SignalsmithStretch<float, std::mt19937> stretch(kSeed);
        stretch.presetDefault(2, static_cast<float>(rate));
        if (m_formants) stretch.setFormantFactor(1.0f, true);
        const std::int64_t in = stretch.inputLatency();
        const std::int64_t out = stretch.outputLatency();

        // separated by channel, silence at the back: `in` samples so that the computation reaches the
        // end — and for a sound shorter than `in` as much as lets `seek` read `in`
        const std::int64_t all = std::max(n, in) + in;
        std::vector<float> left(static_cast<std::size_t>(all), 0.0f);
        std::vector<float> right(static_cast<std::size_t>(all), 0.0f);
        for (std::int64_t i = 0; i < n; ++i)
        {
            left[static_cast<std::size_t>(i)] = stereo[static_cast<std::size_t>(2 * i)];
            right[static_cast<std::size_t>(i)] = stereo[static_cast<std::size_t>(2 * i + 1)];
        }
        std::vector<float> outLeft(static_cast<std::size_t>(outFrames + out), 0.0f);
        std::vector<float> outRight(static_cast<std::size_t>(outFrames + out), 0.0f);

        const double ratio = static_cast<double>(n) / static_cast<double>(outFrames);
        // the position of the input under sample o of the result; without a map exactly `o * ratio` (SPT3-1 a)
        const auto inputAt = [&](std::int64_t o) {
            return map ? map(static_cast<double>(o)) : static_cast<double>(o) * ratio;
        };
        const double first = map ? (map(static_cast<double>(std::min<std::int64_t>(kTimeStretcherBlock, outFrames))) - map(0.0)) /
                                          static_cast<double>(std::min<std::int64_t>(kTimeStretcherBlock, outFrames))
                                    : ratio;
        stretch.seek(Channels{left.data(), right.data()}, static_cast<int>(in), first);
        // the position of the input up to which has been read: after `seek` the computation is at the
        // start of the sound, its first `in` samples have been read; `process` then reads exactly n
        const std::int64_t start = in;
        std::int64_t loaded = start;
        double pitch = std::nan("");
        // with formant preservation: the fundamental for the envelope from pYIN instead of Stretch's own
        // estimate (which was an octave off for low voices, benchmark 15h)
        const PitchContour contour = m_formants ? measurePitchContour(stereo, rate) : PitchContour{};
        double rootNote = std::nan("");
        for (std::int64_t k = 0; k < outFrames; k += kTimeStretcherBlock)
        {
            const std::int64_t block = std::min<std::int64_t>(kTimeStretcherBlock, outFrames - k);
            if (m_formants && contour.step > 0 && !contour.hz.empty())
            {
                const auto frame = std::clamp<std::int64_t>(
                    std::llround(inputAt(k + block / 2) / contour.step), 0,
                    static_cast<std::int64_t>(contour.hz.size()) - 1);
                const double hz = contour.hz[static_cast<std::size_t>(frame)];  // 0 = silent: Stretch estimates by itself
                if (!(hz == rootNote))
                {
                    // in fractions of the sample rate like all frequencies of Stretch (`stft.freqToBin`)
                    stretch.setFormantBase(static_cast<float>(hz / rate));
                    rootNote = hz;
                }
            }
            // the pitch applies at the position being computed right now — `out` before the output,
            // so exactly at sample k of the result
            const double ht = semitones ? semitones(k + block / 2) : 0.0;
            if (!(ht == pitch))
            {
                stretch.setTransposeSemitones(static_cast<float>(ht));
                pitch = ht;
            }
            const std::int64_t to = start + std::llround(inputAt(k + block));
            const std::int64_t read = std::max<std::int64_t>(0, to - loaded);
            stretch.process(Channels{left.data() + loaded, right.data() + loaded}, static_cast<int>(read),
                            Channels{outLeft.data() + k, outRight.data() + k}, static_cast<int>(block));
            loaded += read;
        }
        stretch.flush(Channels{outLeft.data() + outFrames, outRight.data() + outFrames}, static_cast<int>(out));

        for (std::int64_t k = 0; k < outFrames; ++k)
        {
            result[static_cast<std::size_t>(2 * k)] = outLeft[static_cast<std::size_t>(k + out)];
            result[static_cast<std::size_t>(2 * k + 1)] = outRight[static_cast<std::size_t>(k + out)];
        }
        return result;
    }

private:
    bool m_formants = false;
};

}  // namespace

std::vector<std::unique_ptr<TimeStretcher>> timeStretcherImplementations()
{
    std::vector<std::unique_ptr<TimeStretcher>> all;
    all.push_back(std::make_unique<TimeStretcherSignalsmith>());
    all.push_back(timeStretcherPsola());
    return all;
}

std::unique_ptr<TimeStretcher> timeStretcherSignalsmithFormants()
{
    return std::make_unique<TimeStretcherSignalsmith>(true);
}

const TimeStretcher& timeStretcher()
{
    static const TimeStretcherSignalsmith defaultValue;
    return defaultValue;
}

const TimeStretcher& timeStretcherForVoice()
{
    static const std::unique_ptr<TimeStretcher> voice = timeStretcherPsola();
    return *voice;
}

}  // namespace lumi::loop
