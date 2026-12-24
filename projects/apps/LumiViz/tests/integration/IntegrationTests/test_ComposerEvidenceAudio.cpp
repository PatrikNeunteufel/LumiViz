/**
 ****************************************************************************************
 * @file   test_ComposerBelegeTon.cpp
 * @brief  Composer, vor C5b: Belege zum Ueberlagern der Audio-Kanaele
 *         (docs/ui/Composer_Konzept.md §4, Befund Patrik S96)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Diese Tests bauen NICHTS am Composer. Sie halten fest, was BASS und BASSmix
 * an unserer Engine koennen — bevor entschieden wird, woher die Streams der
 * Audio-Kanaele kommen und wessen Spektrum die Visuals sehen:
 *
 * - Teil 1: zwei Streams der echten `BassEngine` spielen zugleich; was Pegel
 *   und Spektrum eines Streams von seiner Lautstaerke merken; gleitende
 *   Lautstaerke.
 * - Teil 2: ein Mixer-Stream (BASSmix) liefert die Summe seiner Quellen mit
 *   ihren Pegeln — abgezaehlt am dekodierenden Mixer, und als Spektrum am
 *   spielenden.
 *
 * Die Faelle mit Geraet spielen etwa eine Sekunde sehr leisen Ton. Ohne
 * Ausgabegeraet melden sie das und pruefen nichts.
 *
 * BASSmix wird zur Laufzeit aus `externals/bass/bassmix24` geladen, nicht
 * gelinkt: CMakeCraft v0.9.0 reicht `external_options` eines App-Tests nicht
 * durch (AppCreate.cmake:767 uebergibt fest `{}`), `BASS_MIX` am Test-Target
 * bleibt deshalb ohne Wirkung. Die Konstanten unten stehen so in `bassmix.h`.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
 ****************************************************************************************
 */

#include <doctest.h>

#include "audio/BassEngine.hpp"

#include <QCoreApplication>
#include <QDataStream>
#include <QFile>
#include <QTemporaryDir>
#include <QThread>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <bass.h>

#include <QDir>
#include <QFileInfo>
#include <QLibrary>

namespace
{

// --- BASSmix, zur Laufzeit geladen (Werte und Signaturen aus bassmix.h) -------
constexpr DWORD kMixNoRampIn = 0x800000;  // BASS_MIXER_CHAN_NORAMPIN
constexpr DWORD kMixEnvVol = 2;           // BASS_MIXER_ENV_VOL
struct MixNode                          // BASS_MIXER_NODE
{
    QWORD pos;
    float value;
};

struct Mix
{
    QLibrary lib;
    HSTREAM(WINAPI* StreamCreate)(DWORD, DWORD, DWORD) = nullptr;
    BOOL(WINAPI* StreamAddChannel)(HSTREAM, DWORD, DWORD) = nullptr;
    BOOL(WINAPI* ChannelSetPosition)(DWORD, QWORD, DWORD) = nullptr;
    QWORD(WINAPI* ChannelGetPosition)(DWORD, DWORD) = nullptr;
    BOOL(WINAPI* ChannelSetEnvelope)(DWORD, DWORD, const MixNode*, DWORD) = nullptr;
    bool good = false;
    QString filePath;

    Mix()
    {
        // .../projects/apps/LumiViz/tests/integration/IntegrationTests -> Wurzel des Repos
        QDir rootNode = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
        for (int i = 0; i < 6; ++i) rootNode.cdUp();
        filePath = rootNode.filePath(QStringLiteral("externals/bass/bassmix24/win/x64/bassmix.dll"));
        lib.setFileName(filePath);
        if (!lib.load()) return;
        StreamCreate = reinterpret_cast<decltype(StreamCreate)>(lib.resolve("BASS_Mixer_StreamCreate"));
        StreamAddChannel =
            reinterpret_cast<decltype(StreamAddChannel)>(lib.resolve("BASS_Mixer_StreamAddChannel"));
        ChannelSetPosition =
            reinterpret_cast<decltype(ChannelSetPosition)>(lib.resolve("BASS_Mixer_ChannelSetPosition"));
        ChannelGetPosition =
            reinterpret_cast<decltype(ChannelGetPosition)>(lib.resolve("BASS_Mixer_ChannelGetPosition"));
        ChannelSetEnvelope =
            reinterpret_cast<decltype(ChannelSetEnvelope)>(lib.resolve("BASS_Mixer_ChannelSetEnvelope"));
        good = StreamCreate != nullptr && StreamAddChannel != nullptr && ChannelSetPosition != nullptr &&
              ChannelGetPosition != nullptr && ChannelSetEnvelope != nullptr;
    }
};

constexpr int kRate = 44100;
constexpr double kPi = 3.14159265358979323846;
constexpr float kFreqA = 1000.0f;
constexpr float kFreqB = 3000.0f;
constexpr float kAmpA = 0.5f;
constexpr float kAmpB = 0.25f;
constexpr float kSoft = 0.03f;  ///< Lautstaerke der Faelle mit Geraet
constexpr int kFft = 2048;

/// Der Wert, den die Sinus-Datei am Abtastwert `n` traegt (16 Bit, wie BASS ihn liest).
float sineValue(float freq, float amp, int n)
{
    const double v = amp * std::sin(2.0 * kPi * freq * n / kRate);
    return static_cast<float>(std::lround(v * 32767.0)) / 32768.0f;
}

/// Sinus als WAV: 16 Bit, Stereo, beide Kanaele gleich.
bool writeSine(const QString& file, float freq, float amp, int seconds)
{
    QFile f(file);
    if (!f.open(QIODevice::WriteOnly)) return false;
    const quint32 frames = static_cast<quint32>(kRate * seconds);
    const quint32 dataBytes = frames * 4;
    QDataStream s(&f);
    s.setByteOrder(QDataStream::LittleEndian);
    f.write("RIFF", 4);
    s << quint32(36 + dataBytes);
    f.write("WAVEfmt ", 8);
    s << quint32(16) << quint16(1) << quint16(2) << quint32(kRate) << quint32(kRate * 4) << quint16(4)
      << quint16(16);
    f.write("data", 4);
    s << dataBytes;
    for (quint32 n = 0; n < frames; ++n)
    {
        const auto w = static_cast<qint16>(
            std::lround(amp * std::sin(2.0 * kPi * freq * n / kRate) * 32767.0));
        s << w << w;
    }
    return f.error() == QFile::NoError;
}

/// Die zwei Sinus-Dateien eines Falls.
struct Files
{
    QTemporaryDir folder;
    QString a, b;
    bool good = false;
    Files()
    {
        if (!folder.isValid()) return;
        a = folder.filePath(QStringLiteral("a_1000.wav"));
        b = folder.filePath(QStringLiteral("b_3000.wav"));
        good = writeSine(a, kFreqA, kAmpA, 3) && writeSine(b, kFreqB, kAmpB, 3);
    }
};

/// Qt-Anwendung fuer einen Fall (die Engine fragt nach dem Ordner der Exe).
struct App
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    std::unique_ptr<QCoreApplication> app;
    App()
    {
        if (QCoreApplication::instance() == nullptr) app = std::make_unique<QCoreApplication>(argc, argv);
    }
};

/// Groesster Wert des Spektrums um `freq` (zwei Linien links und rechts).
float peakAt(const std::vector<float>& fft, float freq)
{
    const int center = static_cast<int>(std::lround(freq * kFft / kRate));
    float peak = 0.0f;
    for (int i = std::max(0, center - 2); i <= center + 2 && i < static_cast<int>(fft.size()); ++i)
        peak = std::max(peak, fft[static_cast<std::size_t>(i)]);
    return peak;
}

std::vector<float> spectrum(DWORD channel)
{
    std::vector<float> fft(kFft / 2);
    if (BASS_ChannelGetData(channel, fft.data(), BASS_DATA_FFT2048) == static_cast<DWORD>(-1)) fft.clear();
    return fft;
}

DWORD decodeSource(const QString& file)
{
    const std::string filePath = file.toLocal8Bit().constData();
    return BASS_StreamCreateFile(FALSE, filePath.c_str(), 0, 0, BASS_STREAM_DECODE | BASS_SAMPLE_FLOAT);
}

std::string number(double v)
{
    return std::to_string(v);
}

}  // namespace

// =============================================================================
// Teil 1 — zwei Streams an der echten Engine
// =============================================================================

TEST_CASE("Evidence audio 1: two streams of the BassEngine play at the same time")
{
    App app;
    Files files;
    REQUIRE(files.good);
    BassEngine engine;
    if (!engine.initialize())
    {
        MESSAGE("no output device: nothing checked (" << engine.getLastError().toStdString() << ")");
        return;
    }

    const AudioStreamHandle a = engine.createStream(files.a);
    const AudioStreamHandle b = engine.createStream(files.b);
    REQUIRE(a != INVALID_STREAM);
    REQUIRE(b != INVALID_STREAM);
    REQUIRE(a != b);
    engine.setVolume(a, kSoft);
    engine.setVolume(b, kSoft);
    REQUIRE(engine.play(a));
    REQUIRE(engine.play(b));
    QThread::msleep(300);

    SUBCASE("both run and each has its own position")
    {
        CHECK(engine.isPlaying(a));
        CHECK(engine.isPlaying(b));
        const int posA = engine.getPositionMs(a);
        const int posB = engine.getPositionMs(b);
        CHECK(posA > 100);
        CHECK(posB > 100);
        // jeder laesst sich fuer sich setzen, der andere laeuft weiter
        REQUIRE(engine.setPositionMs(b, 1500));
        QThread::msleep(150);
        CHECK(engine.getPositionMs(b) >= 1500);
        CHECK(engine.getPositionMs(a) > posA);
        CHECK(engine.getPositionMs(a) < 1000);
        // und fuer sich halten
        REQUIRE(engine.pause(a));
        CHECK(!engine.isPlaying(a));
        CHECK(engine.isPlaying(b));
    }

    SUBCASE("the spectrum of a stream knows only that stream — no sum")
    {
        const std::vector<float> fftA = spectrum(a);
        const std::vector<float> fftB = spectrum(b);
        REQUIRE(!fftA.empty());
        REQUIRE(!fftB.empty());
        MESSAGE("Stream A: 1000 Hz " << number(peakAt(fftA, kFreqA)) << ", 3000 Hz "
                                     << number(peakAt(fftA, kFreqB)));
        MESSAGE("Stream B: 1000 Hz " << number(peakAt(fftB, kFreqA)) << ", 3000 Hz "
                                     << number(peakAt(fftB, kFreqB)));
        CHECK(peakAt(fftA, kFreqA) > 20.0f * peakAt(fftA, kFreqB));
        CHECK(peakAt(fftB, kFreqB) > 20.0f * peakAt(fftB, kFreqA));
    }

    SUBCASE("Spectrum and level of a stream: what they notice of the volume")
    {
        const float atSoft = peakAt(spectrum(a), kFreqA);
        float lSoft = 0.0f, rSoft = 0.0f;
        engine.getChannelLevels(a, lSoft, rSoft);
        engine.setVolume(a, kSoft / 10.0f);
        QThread::msleep(200);
        const float atSofter = peakAt(spectrum(a), kFreqA);
        float lSofter = 0.0f, rSofter = 0.0f;
        engine.getChannelLevels(a, lSofter, rSofter);
        MESSAGE("Spectrum 1000 Hz at volume " << number(kSoft) << ": " << number(atSoft) << ", at "
                                                    << number(kSoft / 10.0f) << ": " << number(atSofter));
        MESSAGE("Level left at " << number(kSoft) << ": " << number(lSoft) << ", at " << number(kSoft / 10.0f)
                                   << ": " << number(lSofter));
        // LUECKE fuer „die Visuals sehen die Summe mit den Pegeln": Spektrum und
        // Pegel eines Streams sind die der Datei — seine Lautstaerke aendert nichts.
        CHECK(atSoft > 0.1f);
        CHECK(atSofter == doctest::Approx(atSoft).epsilon(0.01));
        CHECK(lSoft > 0.1f);
        CHECK(lSofter == doctest::Approx(lSoft).epsilon(0.01));
    }

    SUBCASE("sliding volume: BASS can do it but the engine does not pass it on")
    {
        REQUIRE(BASS_ChannelSlideAttribute(a, BASS_ATTRIB_VOL, 0.0f, 200) != 0);
        CHECK(BASS_ChannelIsSliding(a, BASS_ATTRIB_VOL) != 0);
        QThread::msleep(80);
        const float onTheWay = engine.getVolume(a);
        QThread::msleep(250);
        MESSAGE("Volume on the way: " << number(onTheWay) << ", at the end: " << number(engine.getVolume(a)));
        CHECK(onTheWay > 0.0f);
        CHECK(onTheWay < kSoft);
        CHECK(engine.getVolume(a) == doctest::Approx(0.0f));
        CHECK(BASS_ChannelIsSliding(a, BASS_ATTRIB_VOL) == 0);
    }

    engine.freeStream(a);
    engine.freeStream(b);
}

// =============================================================================
// Teil 2 — der Mixer (BASSmix)
// =============================================================================

TEST_CASE("Evidence audio 2a: the decoding mixer delivers the sum with the levels — sample-exact")
{
    Files files;
    REQUIRE(files.good);
    // Geraet 0 = kein Ton: dekodieren geht ohne Ausgabegeraet
    REQUIRE(BASS_Init(0, kRate, 0, nullptr, nullptr) != 0);
    Mix mix;
    REQUIRE_MESSAGE(mix.good, "bassmix.dll not loaded: " << mix.filePath.toStdString());

    const DWORD a = decodeSource(files.a);
    const DWORD b = decodeSource(files.b);
    REQUIRE(a != 0);
    REQUIRE(b != 0);
    const HSTREAM mixer = mix.StreamCreate(kRate, 2, BASS_STREAM_DECODE | BASS_SAMPLE_FLOAT);
    REQUIRE(mixer != 0);
    const auto read = [mixer](int frames) {
        std::vector<float> buffer(static_cast<std::size_t>(frames) * 2);
        const DWORD bytes = static_cast<DWORD>(buffer.size() * sizeof(float));
        const DWORD loaded = BASS_ChannelGetData(mixer, buffer.data(), bytes | BASS_DATA_FLOAT);
        buffer.resize(loaded == static_cast<DWORD>(-1) ? 0 : loaded / sizeof(float));
        return buffer;
    };
    /// Groesste Abweichung des Mixes von `pegelA * A + pegelB * B` ab Abtastwert `ab`.
    const auto deviation = [](const std::vector<float>& mix, int ab, float levelA, float levelB) {
        float largest = 0.0f;
        for (std::size_t i = 0; i + 1 < mix.size(); i += 2)
        {
            const int n = ab + static_cast<int>(i / 2);
            const float expected = levelA * sineValue(kFreqA, kAmpA, n) + levelB * sineValue(kFreqB, kAmpB, n);
            largest = std::max(largest, std::abs(mix[i] - expected));
            largest = std::max(largest, std::abs(mix[i + 1] - expected));
        }
        return largest;
    };

    SUBCASE("Sum with a fixed level per source")
    {
        REQUIRE(BASS_ChannelSetAttribute(b, BASS_ATTRIB_VOL, 0.5f) != 0);
        REQUIRE(mix.StreamAddChannel(mixer, a, kMixNoRampIn) != 0);
        REQUIRE(mix.StreamAddChannel(mixer, b, kMixNoRampIn) != 0);
        const std::vector<float> sum = read(4096);
        REQUIRE(sum.size() == 4096u * 2u);
        const float errorText = deviation(sum, 0, 1.0f, 0.5f);
        MESSAGE("largest deviation from A + 0.5 * B: " << number(errorText));
        CHECK(errorText < 2e-3f);
        // und die Gegenprobe: ohne den Pegel von B stimmt es nicht
        CHECK(deviation(sum, 0, 1.0f, 1.0f) > 0.05f);
    }

    SUBCASE("the spectrum of the mixer shows both sources in the ratio of their levels")
    {
        REQUIRE(BASS_ChannelSetAttribute(b, BASS_ATTRIB_VOL, 0.5f) != 0);
        REQUIRE(mix.StreamAddChannel(mixer, a, kMixNoRampIn) != 0);
        REQUIRE(mix.StreamAddChannel(mixer, b, kMixNoRampIn) != 0);
        const std::vector<float> fft = spectrum(mixer);
        REQUIRE(!fft.empty());
        const float atA = peakAt(fft, kFreqA);
        const float atB = peakAt(fft, kFreqB);
        MESSAGE("Mixer: 1000 Hz " << number(atA) << ", 3000 Hz " << number(atB) << ", ratio "
                                  << number(atA / atB));
        // A traegt 0.5, B traegt 0.25 * 0.5: Verhaeltnis 4
        CHECK(atA / atB == doctest::Approx(4.0f).epsilon(0.15));
    }

    SUBCASE("Level curve per source: an envelope fades A out while B stays")
    {
        REQUIRE(mix.StreamAddChannel(mixer, a, kMixNoRampIn) != 0);
        REQUIRE(mix.StreamAddChannel(mixer, b, kMixNoRampIn) != 0);
        // von 1 auf 0 in den ersten 8192 Abtastwerten
        const MixNode nodes[2] = {{0, 1.0f}, {8192u * 2u * sizeof(float), 0.0f}};
        REQUIRE(mix.ChannelSetEnvelope(a, kMixEnvVol, nodes, 2) != 0);
        const std::vector<float> start = read(4096);  // mitten in der Blende
        const std::vector<float> after = read(8192);  // 4096 … 12288: die Blende endet darin
        const std::vector<float> late = read(4096);   // 12288 …: A ist aus
        REQUIRE(late.size() == 4096u * 2u);
        // in der Mitte der Blende (Abtastwert 4096) steht A auf halbem Pegel
        const std::vector<float> center(after.begin(), after.begin() + 64);
        MESSAGE("Deviation at the start from A + B: " << number(deviation({start.begin(), start.begin() + 64}, 0, 1.0f, 1.0f))
                << ", in the middle from 0.5 * A + B: " << number(deviation(center, 4096, 0.5f, 1.0f))
                << ", then from B alone: " << number(deviation(late, 12288, 0.0f, 1.0f)));
        CHECK(deviation(center, 4096, 0.5f, 1.0f) < 1e-2f);
        CHECK(deviation(late, 12288, 0.0f, 1.0f) < 2e-3f);
    }

    SUBCASE("every source has its position and can be set on its own")
    {
        REQUIRE(mix.StreamAddChannel(mixer, a, kMixNoRampIn) != 0);
        REQUIRE(mix.StreamAddChannel(mixer, b, kMixNoRampIn) != 0);
        (void)read(4096);
        // B eine Sekunde vor, A bleibt
        const QWORD target = BASS_ChannelSeconds2Bytes(b, 1.0);
        REQUIRE(mix.ChannelSetPosition(b, target, BASS_POS_BYTE) != 0);
        const std::vector<float> sum = read(4096);
        REQUIRE(sum.size() == 4096u * 2u);
        // A steht bei 4096, B bei 44100
        float largest = 0.0f;
        for (std::size_t i = 512; i + 1 < sum.size(); i += 2)
        {
            const int n = static_cast<int>(i / 2);
            const float expected = sineValue(kFreqA, kAmpA, 4096 + n) + sineValue(kFreqB, kAmpB, kRate + n);
            largest = std::max(largest, std::abs(sum[i] - expected));
        }
        MESSAGE("Deviation after the jump of B: " << number(largest));
        CHECK(largest < 2e-3f);
    }

    BASS_StreamFree(mixer);
    BASS_StreamFree(a);
    BASS_StreamFree(b);
    BASS_Free();
}

TEST_CASE("Evidence audio 2b: the playing mixer — its spectrum is the sum that is heard")
{
    App app;
    Files files;
    REQUIRE(files.good);
    BassEngine engine;
    if (!engine.initialize())
    {
        MESSAGE("no output device: nothing checked (" << engine.getLastError().toStdString() << ")");
        return;
    }
    Mix mix;
    REQUIRE_MESSAGE(mix.good, "bassmix.dll not loaded: " << mix.filePath.toStdString());

    const DWORD a = decodeSource(files.a);
    const DWORD b = decodeSource(files.b);
    REQUIRE(a != 0);
    REQUIRE(b != 0);
    const HSTREAM mixer = mix.StreamCreate(kRate, 2, BASS_SAMPLE_FLOAT);
    REQUIRE(mixer != 0);
    REQUIRE(mix.StreamAddChannel(mixer, a, 0) != 0);
    REQUIRE(mix.StreamAddChannel(mixer, b, 0) != 0);
    // der Mixer ist fuer die Engine ein Stream wie jeder andere
    const auto grip = static_cast<AudioStreamHandle>(mixer);
    engine.setVolume(grip, kSoft);
    REQUIRE(engine.play(grip));
    QThread::msleep(300);
    CHECK(engine.isPlaying(grip));

    std::vector<float> fft(kFft / 2);
    REQUIRE(engine.getFFTData(grip, fft.data(), kFft));
    const float atA = peakAt(fft, kFreqA);
    const float atB = peakAt(fft, kFreqB);
    MESSAGE("playing mixer, both full: 1000 Hz " << number(atA) << ", 3000 Hz " << number(atB));
    CHECK(atA > 0.01f);
    CHECK(atB > 0.01f);

    // B auf null: nach dem Puffer des Mixers ist B aus dem Spektrum
    REQUIRE(BASS_ChannelSetAttribute(b, BASS_ATTRIB_VOL, 0.0f) != 0);
    // wie lange es dauert, bis die Aenderung im Spektrum (also am Ohr) ankommt:
    // der Mixer rechnet voraus, ein neuer Pegel gilt erst hinter seinem Puffer
    int delayMs = -1;
    for (int ms = 0; ms <= 700; ms += 10)
    {
        REQUIRE(engine.getFFTData(grip, fft.data(), kFft));
        if (peakAt(fft, kFreqB) < atB / 20.0f)
        {
            delayMs = ms;
            break;
        }
        QThread::msleep(10);
    }
    float bufferSec = 0.0f;
    BASS_ChannelGetAttribute(mixer, BASS_ATTRIB_BUFFER, &bufferSec);
    MESSAGE("Level change of a source arrives after about " << delayMs << " ms; buffer of the mixer "
            << number(bufferSec) << " s, BASS_CONFIG_BUFFER " << BASS_GetConfig(BASS_CONFIG_BUFFER) << " ms");
    CHECK(delayMs >= 0);
    QThread::msleep(static_cast<unsigned long>(std::max(0, 700 - delayMs)));
    REQUIRE(engine.getFFTData(grip, fft.data(), kFft));
    MESSAGE("playing mixer, B at zero: 1000 Hz " << number(peakAt(fft, kFreqA)) << ", 3000 Hz "
                                                     << number(peakAt(fft, kFreqB)));
    CHECK(peakAt(fft, kFreqA) > 0.01f);
    CHECK(peakAt(fft, kFreqB) < atB / 20.0f);

    // die Stelle jeder Quelle, wie sie zu hoeren ist
    const double positionA = BASS_ChannelBytes2Seconds(a, mix.ChannelGetPosition(a, BASS_POS_BYTE));
    MESSAGE("Position of A in the mixer after about 1 s: " << number(positionA) << " s; position of the decoded channel: "
            << number(BASS_ChannelBytes2Seconds(a, BASS_ChannelGetPosition(a, BASS_POS_BYTE))) << " s");
    CHECK(positionA > 0.7);
    CHECK(positionA < 1.4);

    BASS_StreamFree(mixer);
    BASS_StreamFree(a);
    BASS_StreamFree(b);
}

TEST_CASE("Evidence audio 2c: the delay of the playing mixer depends on its buffer")
{
    App app;
    Files files;
    REQUIRE(files.good);
    BassEngine engine;
    if (!engine.initialize())
    {
        MESSAGE("no output device: nothing checked (" << engine.getLastError().toStdString() << ")");
        return;
    }
    Mix mix;
    REQUIRE_MESSAGE(mix.good, "bassmix.dll not loaded: " << mix.filePath.toStdString());

    /// Zeit, bis ein Pegelwechsel von B im Spektrum des Mixers ankommt; -1 = nie.
    const auto delay = [&](float bufferSec) {
        const DWORD a = decodeSource(files.a);
        const DWORD b = decodeSource(files.b);
        const HSTREAM mixer = mix.StreamCreate(kRate, 2, BASS_SAMPLE_FLOAT);
        REQUIRE(mixer != 0);
        REQUIRE(BASS_ChannelSetAttribute(mixer, BASS_ATTRIB_BUFFER, bufferSec) != 0);
        REQUIRE(mix.StreamAddChannel(mixer, a, 0) != 0);
        REQUIRE(mix.StreamAddChannel(mixer, b, 0) != 0);
        const auto grip = static_cast<AudioStreamHandle>(mixer);
        engine.setVolume(grip, kSoft);
        REQUIRE(engine.play(grip));
        QThread::msleep(400);
        std::vector<float> fft(kFft / 2);
        REQUIRE(engine.getFFTData(grip, fft.data(), kFft));
        const float atB = peakAt(fft, kFreqB);
        REQUIRE(atB > 0.01f);
        REQUIRE(BASS_ChannelSetAttribute(b, BASS_ATTRIB_VOL, 0.0f) != 0);
        int ms = -1;
        for (int t = 0; t <= 800; t += 5)
        {
            REQUIRE(engine.getFFTData(grip, fft.data(), kFft));
            if (peakAt(fft, kFreqB) < atB / 20.0f)
            {
                ms = t;
                break;
            }
            QThread::msleep(5);
        }
        BASS_StreamFree(mixer);
        BASS_StreamFree(a);
        BASS_StreamFree(b);
        return ms;
    };

    const int atHalf = delay(0.5f);
    const int atTenth = delay(0.1f);
    const int atZero = delay(0.0f);
    MESSAGE("Delay of a level change: buffer 0.5 s -> " << atHalf << " ms, 0.1 s -> " << atTenth
            << " ms, 0 s -> " << atZero << " ms");
    CHECK(atHalf > 300);
    CHECK(atTenth >= 0);
    CHECK(atTenth < atHalf);
    CHECK(atZero >= 0);
    CHECK(atZero < 150);
}
