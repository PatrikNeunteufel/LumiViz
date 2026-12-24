/**
 ****************************************************************************************
 * @file   AudioDateiQuelle.cpp
 * @brief  Umsetzung von AudioDateiQuelle — Dekodieren, FFT, bild-indizierte Zufuhr
 ****************************************************************************************
 */

#include "AudioFileSource.hpp"

#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QAudioFormat>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace lumi::tool
{

namespace
{

constexpr double kPi = 3.14159265358979323846;
/// Notbremse: ein kaputter Dekoder darf den Standalone nicht aufhaengen
constexpr int kDecodeTimeoutMs = 120000;

/// Cooley-Tukey in-place, Laenge muss Zweierpotenz sein. Die Drehfaktoren
/// werden direkt gerechnet (kein Rekurrenz-Fehler) — bei 1024 Punkten
/// vernachlaessigbar teuer und dafuer bitgleich reproduzierbar.
void fftInPlace(double* re, double* im, int n)
{
    for (int i = 1, j = 0; i < n; ++i)
    {
        int bit = n >> 1;
        for (; (j & bit) != 0; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j)
        {
            std::swap(re[i], re[j]);
            std::swap(im[i], im[j]);
        }
    }
    for (int len = 2; len <= n; len <<= 1)
    {
        const int half = len / 2;
        for (int i = 0; i < n; i += len)
        {
            for (int k = 0; k < half; ++k)
            {
                const double angle = -2.0 * kPi * k / len;
                const double cr = std::cos(angle);
                const double ci = std::sin(angle);
                const double ur = re[i + k];
                const double ui = im[i + k];
                const double vr = re[i + k + half] * cr - im[i + k + half] * ci;
                const double vi = re[i + k + half] * ci + im[i + k + half] * cr;
                re[i + k] = ur + vr;
                im[i + k] = ui + vi;
                re[i + k + half] = ur - vr;
                im[i + k + half] = ui - vi;
            }
        }
    }
}

/// Hann-Fenster, einmal gerechnet (die FFT laeuft je Bild zweimal)
const std::vector<double>& hannWindow()
{
    static const std::vector<double> window = [] {
        std::vector<double> f(AudioFileSource::kFftSize);
        for (int i = 0; i < AudioFileSource::kFftSize; ++i)
        {
            f[static_cast<std::size_t>(i)] =
                0.5 - 0.5 * std::cos(2.0 * kPi * i / (AudioFileSource::kFftSize - 1));
        }
        return f;
    }();
    return window;
}

/// Einen dekodierten Block als interleaved Stereo-Float anhaengen.
/// Deckt die Formate ab, die Qt-Backends liefern koennen — der FFmpeg-Backend
/// haelt sich an setAudioFormat(), andere nicht zwingend.
///
/// LEISTUNG: Basiszeiger und Formatverzweigung liegen AUSSERHALB der
/// Sample-Schleife. Mit `constData<T>()` je Sample brauchte eine Vier-Minuten-
/// Datei ~68 s zum Einlesen (~21 Mio. Aufrufe) — der Standalone sah dabei aus,
/// als haenge er beim Start.
void appendBlock(std::vector<float>& target, const QAudioBuffer& buffer)
{
    const QAudioFormat fmt = buffer.format();
    const int channels = std::max(1, fmt.channelCount());
    const int frameCount = buffer.frameCount();
    if (frameCount <= 0) return;

    const std::size_t old = target.size();
    target.resize(old + static_cast<std::size_t>(frameCount) * 2);
    float* out = target.data() + old;
    const int right = (channels > 1) ? 1 : 0;

    const auto transfer = [&](const auto* source, auto normalize) {
        for (int f = 0; f < frameCount; ++f)
        {
            const int basis = f * channels;
            out[f * 2 + 0] = normalize(source[basis]);
            out[f * 2 + 1] = normalize(source[basis + right]);
        }
    };

    switch (fmt.sampleFormat())
    {
    case QAudioFormat::Float:
        transfer(buffer.constData<float>(), [](float v) { return v; });
        break;
    case QAudioFormat::Int16:
        transfer(buffer.constData<qint16>(),
                    [](qint16 v) { return v / 32768.0f; });
        break;
    case QAudioFormat::Int32:
        transfer(buffer.constData<qint32>(),
                    [](qint32 v) { return static_cast<float>(v / 2147483648.0); });
        break;
    case QAudioFormat::UInt8:
        transfer(buffer.constData<quint8>(),
                    [](quint8 v) { return (static_cast<int>(v) - 128) / 128.0f; });
        break;
    default:
        std::fill(out, out + static_cast<std::size_t>(frameCount) * 2, 0.0f);
        break;
    }
}

/// Lineare Umtastung auf kAbtastrate (nur noetig, wenn der Backend die
/// gewuenschte Rate ignoriert hat)
std::vector<float> resample(const std::vector<float>& source, int fromRate)
{
    if (fromRate == AudioFileSource::kSampleRate || fromRate <= 0) return source;
    const std::size_t sourceFrames = source.size() / 2;
    if (sourceFrames < 2) return source;
    const double ratio =
        static_cast<double>(AudioFileSource::kSampleRate) / fromRate;
    const std::size_t targetFrames = static_cast<std::size_t>(sourceFrames * ratio);
    std::vector<float> target(targetFrames * 2, 0.0f);
    for (std::size_t i = 0; i < targetFrames; ++i)
    {
        const double pos = i / ratio;
        const std::size_t a = static_cast<std::size_t>(pos);
        const std::size_t b = std::min(a + 1, sourceFrames - 1);
        const double t = pos - a;
        for (int k = 0; k < 2; ++k)
        {
            target[i * 2 + k] = static_cast<float>(
                source[a * 2 + k] * (1.0 - t) + source[b * 2 + k] * t);
        }
    }
    return target;
}

}  // namespace

// =============================================================================================
// AudioDateiQuelle
// =============================================================================================

bool AudioFileSource::load(const QString& filePath, QString* errorText)
{
    const auto fail = [&](const QString& text) {
        if (errorText != nullptr) *errorText = text;
        m_pcm.clear();
        m_frames = 0;
        return false;
    };

    const QFileInfo info(filePath);
    if (!info.isFile()) return fail(QStringLiteral("Datei nicht gefunden: %1").arg(filePath));

    QAudioFormat request;
    request.setSampleRate(kSampleRate);
    request.setChannelCount(kChannels);
    request.setSampleFormat(QAudioFormat::Float);

    QAudioDecoder decoder;
    decoder.setAudioFormat(request);
    decoder.setSource(QUrl::fromLocalFile(info.absoluteFilePath()));

    std::vector<float> raw;
    int rawRate = kSampleRate;
    bool rateSeen = false;
    QString decoderError;

    QEventLoop eventLoop;
    QObject::connect(&decoder, &QAudioDecoder::bufferReady, &decoder, [&] {
        const QAudioBuffer buffer = decoder.read();
        if (!buffer.isValid()) return;
        if (!rateSeen)
        {
            rawRate = buffer.format().sampleRate();
            rateSeen = true;
        }
        appendBlock(raw, buffer);
    });
    QObject::connect(&decoder, &QAudioDecoder::finished, &eventLoop, &QEventLoop::quit);
    // Das Fehlersignal heisst in Qt6 `error` wie der gleichnamige Getter —
    // qOverload loest die Mehrdeutigkeit auf
    QObject::connect(&decoder, qOverload<QAudioDecoder::Error>(&QAudioDecoder::error),
                     &decoder, [&](QAudioDecoder::Error) {
                         decoderError = decoder.errorString();
                         eventLoop.quit();
                     });
    QTimer::singleShot(kDecodeTimeoutMs, &eventLoop, &QEventLoop::quit);

    decoder.start();
    eventLoop.exec();
    decoder.stop();

    if (raw.empty())
    {
        return fail(decoderError.isEmpty()
                             ? QStringLiteral("keine Audiodaten dekodiert: %1").arg(filePath)
                             : decoderError);
    }

    m_pcm = resample(raw, rateSeen ? rawRate : kSampleRate);
    m_frames = static_cast<std::int64_t>(m_pcm.size() / 2);
    m_source = info.fileName();
    // Startversatz erneut klemmen — setStartSekunden() kann vor laden() gerufen
    // worden sein, als die Laenge noch unbekannt war
    m_startFrame = std::clamp<std::int64_t>(m_startFrame, 0, std::max<std::int64_t>(0, m_frames - 1));
    return true;
}

void AudioFileSource::setStartSeconds(double seconds)
{
    const std::int64_t frameCount =
        static_cast<std::int64_t>(std::llround(std::max(0.0, seconds) * kSampleRate));
    m_startFrame = (m_frames > 0) ? std::clamp<std::int64_t>(frameCount, 0, m_frames - 1) : frameCount;
}

void AudioFileSource::setGain(double factor)
{
    m_gain = (factor > 0.0) ? factor : 1.0;
}

double AudioFileSource::durationSeconds() const
{
    return static_cast<double>(m_frames) / kSampleRate;
}

void AudioFileSource::fillFrame(std::int64_t frameIndex, float* wave, float* spec) const
{
    if (wave != nullptr) std::memset(wave, 0, sizeof(float) * kWaveFrames * 2);
    if (spec != nullptr) std::memset(spec, 0, sizeof(float) * kBins * 2);
    if (m_frames <= 0) return;

    // Leseposition ALLEIN aus dem Bild-Index — das ist der Determinismus-Vertrag
    const std::int64_t offset =
        static_cast<std::int64_t>(std::llround(frameIndex * kSampleRate / kFrameRate));
    const std::int64_t basis = m_startFrame + offset;

    // Umlaufend lesen: laeuft die Datei aus, geht es am Anfang weiter
    const auto probe = [&](std::int64_t frameCount, int channel) -> double {
        std::int64_t r = frameCount % m_frames;
        if (r < 0) r += m_frames;
        return m_pcm[static_cast<std::size_t>(r) * 2 + static_cast<std::size_t>(channel)];
    };

    if (wave != nullptr)
    {
        for (int i = 0; i < kWaveFrames; ++i)
        {
            wave[static_cast<std::size_t>(i) * 2 + 0] =
                static_cast<float>(probe(basis + i, 0) * m_gain);
            wave[static_cast<std::size_t>(i) * 2 + 1] =
                static_cast<float>(probe(basis + i, 1) * m_gain);
        }
    }

    if (spec == nullptr) return;

    // Spektrum je Kanal: Hann-gefensterte kFftGroesse-Punkt-FFT ab derselben
    // Position wie die Wellenform. Normiert auf n/4 (Hann-Kohaerenzgewinn 0,5),
    // damit ein Vollausschlag-Sinus rund 1,0 ergibt — dieselbe Groessenordnung
    // wie die BASS-Baender der App.
    const std::vector<double>& window = hannWindow();
    std::vector<double> re(kFftSize);
    std::vector<double> im(kFftSize);
    for (int channel = 0; channel < 2; ++channel)
    {
        for (int i = 0; i < kFftSize; ++i)
        {
            re[static_cast<std::size_t>(i)] =
                probe(basis + i, channel) * window[static_cast<std::size_t>(i)];
            im[static_cast<std::size_t>(i)] = 0.0;
        }
        fftInPlace(re.data(), im.data(), kFftSize);
        const double norm = 4.0 / kFftSize;
        for (int b = 0; b < kBins; ++b)
        {
            const double magnitude = std::hypot(re[static_cast<std::size_t>(b)],
                                             im[static_cast<std::size_t>(b)]) *
                                  norm * m_gain;
            spec[static_cast<std::size_t>(b) * 2 + static_cast<std::size_t>(channel)] =
                static_cast<float>(magnitude);
        }
    }
}

// =============================================================================================
// Musik-Profil
// =============================================================================================

namespace
{

constexpr int kProfileBands = 8;
constexpr double kBandBottom = 40.0;
constexpr double kBandTop = 16000.0;

}  // namespace

bool AudioFileSource::writeProfile(const QString& targetFile, double seconds,
                                       QString* errorText) const
{
    const auto fail = [&](const QString& text) {
        if (errorText != nullptr) *errorText = text;
        return false;
    };
    if (m_frames <= 0) return fail(QStringLiteral("keine Audiodaten geladen"));

    const int frames = static_cast<int>(std::llround(std::max(1.0, seconds) * kFrameRate));

    // --- Bandgrenzen, log-verteilt ------------------------------------------------------
    std::vector<double> edges(kProfileBands + 1);
    const double step = std::pow(kBandTop / kBandBottom, 1.0 / kProfileBands);
    edges[0] = kBandBottom;
    for (int k = 1; k <= kProfileBands; ++k) edges[static_cast<std::size_t>(k)] =
        edges[static_cast<std::size_t>(k) - 1] * step;
    std::vector<double> centers(kProfileBands);
    for (int k = 0; k < kProfileBands; ++k)
    {
        centers[static_cast<std::size_t>(k)] =
            std::sqrt(edges[static_cast<std::size_t>(k)] *
                      edges[static_cast<std::size_t>(k) + 1]);
    }

    // --- Je Bild eine FFT, daraus die Bandenergien --------------------------------------
    const std::vector<double>& window = hannWindow();
    std::vector<double> re(kFftSize);
    std::vector<double> im(kFftSize);
    std::vector<double> raw(static_cast<std::size_t>(frames) * kProfileBands, 0.0);

    for (int f = 0; f < frames; ++f)
    {
        const std::int64_t basis =
            m_startFrame + static_cast<std::int64_t>(std::llround(f * kSampleRate / kFrameRate));
        for (int i = 0; i < kFftSize; ++i)
        {
            std::int64_t r = (basis + i) % m_frames;
            if (r < 0) r += m_frames;
            const double mono = 0.5 * (m_pcm[static_cast<std::size_t>(r) * 2 + 0] +
                                       m_pcm[static_cast<std::size_t>(r) * 2 + 1]);
            re[static_cast<std::size_t>(i)] = mono * window[static_cast<std::size_t>(i)];
            im[static_cast<std::size_t>(i)] = 0.0;
        }
        fftInPlace(re.data(), im.data(), kFftSize);

        for (int k = 0; k < kProfileBands; ++k)
        {
            const int from = std::clamp(
                static_cast<int>(edges[static_cast<std::size_t>(k)] / (kSampleRate * 0.5) * kBins),
                0, kBins - 1);
            const int to = std::clamp(
                static_cast<int>(edges[static_cast<std::size_t>(k) + 1] / (kSampleRate * 0.5) *
                                 kBins),
                from + 1, kBins);
            double sum = 0.0;
            for (int b = from; b < to; ++b)
            {
                sum += std::hypot(re[static_cast<std::size_t>(b)],
                                    im[static_cast<std::size_t>(b)]);
            }
            raw[static_cast<std::size_t>(f) * kProfileBands + k] = sum / (to - from);
        }
    }

    // --- Je Band auf sein eigenes 95er-Perzentil normieren (s. Kopfkommentar) ------------
    std::vector<double> norm(kProfileBands, 1.0);
    for (int k = 0; k < kProfileBands; ++k)
    {
        std::vector<double> values(static_cast<std::size_t>(frames));
        for (int f = 0; f < frames; ++f)
            values[static_cast<std::size_t>(f)] = raw[static_cast<std::size_t>(f) * kProfileBands + k];
        std::sort(values.begin(), values.end());
        const double p95 = values[static_cast<std::size_t>(frames * 95 / 100)];
        norm[static_cast<std::size_t>(k)] = (p95 > 1e-9) ? 1.0 / p95 : 0.0;
    }

    std::vector<unsigned char> envelopes(static_cast<std::size_t>(frames) * kProfileBands, 0);
    for (std::size_t i = 0; i < envelopes.size(); ++i)
    {
        const double v = raw[i] * norm[i % kProfileBands];
        envelopes[i] = static_cast<unsigned char>(std::clamp(v, 0.0, 1.0) * 255.0 + 0.5);
    }

    // --- Beat-Spur: Spektralfluss der drei unteren Baender -------------------------------
    std::vector<double> flow(static_cast<std::size_t>(frames), 0.0);
    for (int f = 1; f < frames; ++f)
    {
        double s = 0.0;
        for (int k = 0; k < 3; ++k)
        {
            const double d = envelopes[static_cast<std::size_t>(f) * kProfileBands + k] -
                             envelopes[static_cast<std::size_t>(f - 1) * kProfileBands + k];
            if (d > 0.0) s += d;
        }
        flow[static_cast<std::size_t>(f)] = s;
    }
    // Rohe Anschlaege: lokale Spitzen ueber dem gleitenden Mittel (±0,5 s).
    // Eine feste Schwelle taugt nicht — laute und leise Passagen unterscheiden
    // sich um Groessenordnungen.
    std::vector<unsigned char> onsets(static_cast<std::size_t>(frames), 0);
    for (int f = 1; f < frames; ++f)
    {
        const int from = std::max(0, f - 30);
        const int to = std::min(frames, f + 31);
        double mean = 0.0;
        for (int i = from; i < to; ++i) mean += flow[static_cast<std::size_t>(i)];
        mean /= (to - from);
        const bool peak =
            flow[static_cast<std::size_t>(f)] >= flow[static_cast<std::size_t>(f - 1)] &&
            (f + 1 >= frames ||
             flow[static_cast<std::size_t>(f)] >= flow[static_cast<std::size_t>(f + 1)]);
        if (peak && flow[static_cast<std::size_t>(f)] > mean * 1.5 && mean > 0.5)
        {
            onsets[static_cast<std::size_t>(f)] = 1;
        }
    }

    // --- Tempo: Autokorrelation des Flusses ---------------------------------------------
    // Die rohen Anschlaege allein taugen NICHT als Beat-Spur: ein Onset-Detektor
    // sieht auch Achtel und Hi-Hats, und der Median der Abstaende landet dann
    // beim Zwei- oder Vierfachen des Tempos (erster Lauf: 257 statt ~129 BPM).
    // Darum erst die Periode bestimmen, dann die Anschlaege auf deren Raster
    // legen — was daneben liegt, ist eine Unterteilung und faellt weg.
    const int pMin = 18;  // 200 BPM
    const int pMax = 60;  // 60 BPM
    int period = 0;
    int phase = 0;
    double best = -1.0;
    for (int p = pMin; p <= pMax && p < frames; ++p)
    {
        // Tempo-Prior um 120 BPM (Sigma 0,7 Oktaven). OHNE ihn gewinnt
        // zuverlaessig eine Oktave daneben: das mittlere Raster-Mittel steigt,
        // je duenner das Raster ist (jeder zweite Schlag trifft staerker), und
        // ein Onset-Detektor liefert zusaetzlich Achtel. Erster Lauf ohne
        // Prior: 257 BPM, danach mit reiner Mittelung: 63 BPM — beides
        // Oktavfehler zum tatsaechlichen ~129er-Takt.
        const double bpmP = 60.0 * kFrameRate / p;
        const double octaves = std::log2(bpmP / 120.0);
        const double prior = std::exp(-0.5 * (octaves / 0.7) * (octaves / 0.7));
        for (int ph = 0; ph < p; ++ph)
        {
            double sum = 0.0;
            int number = 0;
            for (int f = ph; f < frames; f += p)
            {
                sum += flow[static_cast<std::size_t>(f)];
                ++number;
            }
            if (number < 4) continue;
            const double value = (sum / number) * prior;
            if (value > best)
            {
                best = value;
                period = p;
                phase = ph;
            }
        }
    }

    // --- Beat-Spur: Rasterstellen, an denen die Musik auch wirklich anschlaegt ------------
    // Reines Raster waere nur ein schoeneres --beat-period. Die Kopplung an die
    // Anschlaege haelt die Struktur der Vorlage: waehrend eines Breaks bleiben
    // Rasterstellen leer, im Refrain sitzt jede.
    std::vector<unsigned char> beats(static_cast<std::size_t>(frames), 0);
    if (period > 0)
    {
        for (int f = phase; f < frames; f += period)
        {
            for (int d = -3; d <= 3; ++d)
            {
                const int i = f + d;
                if (i >= 0 && i < frames && onsets[static_cast<std::size_t>(i)] != 0)
                {
                    beats[static_cast<std::size_t>(f)] = 1;
                    break;
                }
            }
        }
    }

    // --- Schleifenlaenge auf ein Vielfaches der Periode runden ---------------------------
    int eventLoop = frames;
    if (period > 0) eventLoop = std::max(period, (frames / period) * period);

    // --- Schreiben ----------------------------------------------------------------------
    QFile file(targetFile);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        return fail(QStringLiteral("nicht schreibbar: %1").arg(targetFile));

    const double bpm = (period > 0) ? 60.0 * kFrameRate / period : 0.0;
    int beatCount = 0;
    for (int f = 0; f < eventLoop; ++f) beatCount += beats[static_cast<std::size_t>(f)];

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << "/**\n"
        << " ****************************************************************************************\n"
        << " * @file   MusicProfile.hpp\n"
        << " * @brief  GENERATED FILE — envelope profile for the music pattern (S74)\n"
        << " *\n"
        << " * @details\n"
        << " * Do not edit by hand. Regenerate with:\n"
        << " *   AvsStandalone --audio-datei <file> --audio-start <sec>\n"
        << " *                 --audio-profil-schreiben <target.hpp> --audio-profil-dauer <sec>\n"
        << " *\n"
        << " * This file contains NO recording — only " << kProfileBands
        << " band envelopes per frame and\n"
        << " * a beat track. From these SynthAudio.hpp synthesizes a test signal with the\n"
        << " * dynamics of the template. The template cannot be reconstructed from it.\n"
        << " *\n"
        << " * Source:      " << m_source << "\n"
        << " * Excerpt:     from " << QString::number(m_startFrame / kSampleRate, 'f', 1)
        << " s, " << QString::number(eventLoop / kFrameRate, 'f', 2) << " s loop ("
        << eventLoop << " frames)\n"
        << " * Beats:       " << beatCount << " (~" << QString::number(bpm, 'f', 1) << " BPM)\n"
        << " ****************************************************************************************\n"
        << " */\n\n"
        << "#ifndef LUMI_MUSIC_PROFILE_HPP\n"
        << "#define LUMI_MUSIC_PROFILE_HPP\n\n"
        << "#include \"SynthAudio.hpp\"\n\n"
        << "namespace lumi\n{\nnamespace synth\n{\n\n"
        << "inline const MusicProfile& builtInProfile()\n{\n"
        << "    static const float centers[] = {";
    for (int k = 0; k < kProfileBands; ++k)
    {
        out << (k > 0 ? ", " : "")
            << QString::number(centers[static_cast<std::size_t>(k)], 'f', 1) << "f";
    }
    out << "};\n\n    static const unsigned char envelopes[] = {\n";
    for (int f = 0; f < eventLoop; ++f)
    {
        out << "        ";
        for (int k = 0; k < kProfileBands; ++k)
        {
            out << envelopes[static_cast<std::size_t>(f) * kProfileBands + k] << ",";
        }
        out << "\n";
    }
    out << "    };\n\n    static const unsigned char beats[] = {\n";
    for (int f = 0; f < eventLoop; ++f)
    {
        if (f % 60 == 0) out << "        ";
        out << beats[static_cast<std::size_t>(f)] << ",";
        if (f % 60 == 59) out << "\n";
    }
    if (eventLoop % 60 != 0) out << "\n";
    out << "    };\n\n"
        << "    static const MusicProfile profile = {" << kProfileBands << ", " << eventLoop
        << ", centers, envelopes, beats,\n"
        << "                                        \"" << m_source << " ab "
        << QString::number(m_startFrame / kSampleRate, 'f', 1) << " s\"};\n"
        << "    return profile;\n}\n\n"
        << "}  // namespace synth\n}  // namespace lumi\n\n"
        << "#endif  // LUMI_MUSIC_PROFILE_HPP\n";
    out.flush();
    file.close();

    std::printf("[Profil] %s: %d Bilder (%.2f s), %d Schlaege (~%.1f BPM), %d Baender\n",
                qPrintable(QFileInfo(targetFile).fileName()), eventLoop, eventLoop / kFrameRate,
                beatCount, bpm, kProfileBands);
    std::fflush(stdout);
    return true;
}

// =============================================================================================
// PcmGeber
// =============================================================================================

PcmProvider::PcmProvider(const AudioFileSource& source)
    : m_source(&source)
    , m_pos(source.startFrame() * 2)
{
}

qint64 PcmProvider::readData(char* data, qint64 maxSize)
{
    const std::vector<float>& pcm = m_source->pcm();
    if (pcm.empty() || maxSize <= 0) return 0;

    const qint64 samples = std::min<qint64>(maxSize / static_cast<qint64>(sizeof(float)),
                                            static_cast<qint64>(pcm.size()));
    if (samples <= 0) return 0;

    auto* target = reinterpret_cast<float*>(data);
    for (qint64 i = 0; i < samples; ++i)
    {
        if (m_pos >= static_cast<std::int64_t>(pcm.size()))
        {
            m_pos = m_source->startFrame() * 2;  // umlaufend, wie die Bild-Zufuhr
        }
        target[i] = pcm[static_cast<std::size_t>(m_pos++)];
    }
    return samples * static_cast<qint64>(sizeof(float));
}

}  // namespace lumi::werkzeug
