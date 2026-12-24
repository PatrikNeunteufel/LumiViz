/**
 * @file Dehner.cpp
 * @brief Loop: Dauer und Tonhoehe mit Signalsmith Stretch (Stufe 15f, S169)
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

/// Der Samen der Zufallszahlen (von Claude gesetzt): Stretch verteilt die Zeit je Band ein
/// wenig zufaellig. Fest, damit derselbe Klang immer gleich gerechnet wird (Tonspeicher, Freeze).
constexpr long kSeed = 0x4C756D69;  // „Lumi"

/// Zwei Kanaele als Zeiger, ab einer Stelle — so liest und schreibt Stretch (`kanal[c][i]`).
struct Channels
{
    float* left = nullptr;
    float* right = nullptr;
    float* operator[](int c) const { return c == 0 ? left : right; }
};

/// Signalsmith Stretch (externals/signalsmith-stretch, WV6 a): fuer jedes Material, *General*.
/// Fuer ein Stueck fester Laenge wie im README der Bibliothek: am Anfang `seek` mit
/// `inputLatency()` Abtastwerten, am Ende `inputLatency()` Stille und `flush`; das Ergebnis traegt
/// `outputLatency()` Vorlauf, der wegfaellt.
/// Mit `formanten` haelt Stretch die Huelle des Spektrums fest (`setFormantFactor(1, true)`,
/// Grundton fuer die Huelle je Block aus pYIN, `setFormantBase`) — der Gegenkandidat zu PSOLA im
/// Pruefstein 15h.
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

        // getrennt nach Kanaelen, hinten Stille: `ein` Abtastwerte, damit die Rechnung das Ende
        // erreicht — und bei einem Klang kuerzer als `ein` so viel, dass `seek` `ein` lesen kann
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
        // die Stelle der Eingabe unter Abtastwert o des Ergebnisses; ohne Karte genau `o * verhaeltnis` (SPT3-1 a)
        const auto inputAt = [&](std::int64_t o) {
            return map ? map(static_cast<double>(o)) : static_cast<double>(o) * ratio;
        };
        const double first = map ? (map(static_cast<double>(std::min<std::int64_t>(kTimeStretcherBlock, outFrames))) - map(0.0)) /
                                          static_cast<double>(std::min<std::int64_t>(kTimeStretcherBlock, outFrames))
                                    : ratio;
        stretch.seek(Channels{left.data(), right.data()}, static_cast<int>(in), first);
        // die Stelle der Eingabe, bis zu der gelesen ist: nach `seek` steht die Rechnung am Anfang
        // des Klangs, gelesen sind seine ersten `ein` Abtastwerte; `process` liest danach genau n
        const std::int64_t start = in;
        std::int64_t loaded = start;
        double pitch = std::nan("");
        // mit Formanterhalt: der Grundton fuer die Huelle aus pYIN statt der eigenen Schaetzung von
        // Stretch (die bei tiefen Stimmen eine Oktave daneben lag, Pruefstein 15h)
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
                const double hz = contour.hz[static_cast<std::size_t>(frame)];  // 0 = stumm: Stretch schaetzt selbst
                if (!(hz == rootNote))
                {
                    // in Bruchteilen der Abtastrate wie alle Frequenzen von Stretch (`stft.freqToBin`)
                    stretch.setFormantBase(static_cast<float>(hz / rate));
                    rootNote = hz;
                }
            }
            // die Tonhoehe gilt an der Stelle, die gerade gerechnet wird — `aus` vor der Ausgabe,
            // also genau bei Abtastwert k des Ergebnisses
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
