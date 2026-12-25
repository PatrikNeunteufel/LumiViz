/**
 ****************************************************************************************
 * @file   test_ComposerSeamMixer.cpp
 * @brief  Composer, seam N12: the mixer in the engine
 *         (docs/ui/Composer_Konzept.md §4 and §12.2, stage C5b)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Proves the mixer calls of `IAudioEngine` on the real `BassEngine`:
 * sources enter the mixer paused, each has its position and its
 * level, can be paused and removed on its own — and the spectrum of the
 * mixer is the sum of what can be heard. In addition: an engine that does not
 * know the mixer reports that instead of doing something.
 *
 * The case with a device plays about two seconds of very soft audio. Without
 * an output device it reports that and checks nothing.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
 ****************************************************************************************
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "audio/BassEngine.hpp"

#include <bass.h>  // Evidence G4: a DSP on the mixer

#include <QCoreApplication>
#include <QDataStream>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <QThread>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace
{

constexpr int kRate = 44100;
constexpr double kPi = 3.14159265358979323846;
constexpr float kFreqA = 1000.0f;
constexpr float kFreqB = 3000.0f;
constexpr float kSoft = 0.03f;  ///< Volume of the mixer in the test
constexpr int kFft = 2048;

/// Sine as WAV: 16 bit, stereo, both channels equal.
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

/// Largest value of the spectrum around `freq`, read via the engine.
float peakAt(IAudioEngine& engine, AudioStreamHandle stream, float freq)
{
    std::vector<float> fft(kFft / 2);
    if (!engine.getFFTData(stream, fft.data(), kFft)) return -1.0f;
    const int center = static_cast<int>(std::lround(freq * kFft / kRate));
    float peak = 0.0f;
    for (int i = std::max(0, center - 2); i <= center + 2 && i < static_cast<int>(fft.size()); ++i)
        peak = std::max(peak, fft[static_cast<std::size_t>(i)]);
    return peak;
}

}  // namespace

TEST_CASE("Seam N12: an engine without a mixer reports it and does nothing")
{
    fake::FakeEngine engine;
    engine.lengths.insert(QStringLiteral("a.mp3"), 180000);
    CHECK(engine.createMixer() == INVALID_STREAM);
    CHECK(engine.mixerAddSource(1, QStringLiteral("a.mp3")) == INVALID_STREAM);
    CHECK(engine.opened.isEmpty());  // nothing opened
    engine.mixerRemoveSource(1);
    CHECK(engine.getSourcePositionMs(1) == 0);
    CHECK(!engine.setSourcePositionMs(1, 1000));
    CHECK(!engine.setSourcePaused(1, false));
    CHECK(!engine.isSourcePlaying(1));
}

TEST_CASE("Seam N12: the mixer of the BassEngine — sources; position; level; sum")
{
    App app;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString fileA = folder.filePath(QStringLiteral("a_1000.wav"));
    const QString fileB = folder.filePath(QStringLiteral("b_3000.wav"));
    REQUIRE(writeSine(fileA, kFreqA, 0.5f, 3));
    REQUIRE(writeSine(fileB, kFreqB, 0.5f, 3));

    BassEngine bass;
    if (!bass.initialize())
    {
        MESSAGE("no output device: nothing checked (" << bass.getLastError().toStdString() << ")");
        return;
    }
    IAudioEngine& engine = bass;  // only via the interface

    const AudioStreamHandle mixer = engine.createMixer();
    REQUIRE(mixer != INVALID_STREAM);
    engine.setVolume(mixer, kSoft);

    // --- a file that does not exist does not get in
    CHECK(engine.mixerAddSource(mixer, folder.filePath(QStringLiteral("fehlt.wav"))) == INVALID_STREAM);

    const AudioStreamHandle a = engine.mixerAddSource(mixer, fileA);
    const AudioStreamHandle b = engine.mixerAddSource(mixer, fileB);
    REQUIRE(a != INVALID_STREAM);
    REQUIRE(b != INVALID_STREAM);
    CHECK(engine.getDurationMs(a) == doctest::Approx(3000).epsilon(0.01));

    // --- the mixer is running, the sources arrive paused
    REQUIRE(engine.play(mixer));
    QThread::msleep(250);
    CHECK(engine.isPlaying(mixer));
    CHECK(!engine.isSourcePlaying(a));
    CHECK(!engine.isSourcePlaying(b));
    CHECK(engine.getSourcePositionMs(a) == 0);
    CHECK(peakAt(engine, mixer, kFreqA) < 0.005f);
    CHECK(peakAt(engine, mixer, kFreqB) < 0.005f);

    // --- A runs alone
    REQUIRE(engine.setSourcePaused(a, false));
    QThread::msleep(250);
    CHECK(engine.isSourcePlaying(a));
    const int posA = engine.getSourcePositionMs(a);
    CHECK(posA > 100);
    CHECK(posA < 600);
    const float onlyA = peakAt(engine, mixer, kFreqA);
    CHECK(onlyA > 0.3f);
    CHECK(peakAt(engine, mixer, kFreqB) < onlyA / 50.0f);
    // ... and everything `MainWindow::onAudioUpdate` reads from a stream
    // (seam N13), the mixer delivers too: waveform, channel count, spectrum per channel
    {
        std::vector<float> waveform(1024, 0.0f);
        CHECK(engine.getWaveformData(mixer, waveform.data(), 1024));
        float largest = 0.0f;
        for (const float w : waveform) largest = std::max(largest, std::abs(w));
        CHECK(largest > 0.1f);
        CHECK(engine.getStreamChannels(mixer) == 2);
        std::vector<float> perChannel(1024 * 2, 0.0f);
        CHECK(engine.getFFTDataStereo(mixer, perChannel.data(), 1024));
    }

    // --- B added: at its own position, at half level — the sum with the levels
    REQUIRE(engine.setSourcePositionMs(b, 1000));
    REQUIRE(engine.setVolume(b, 0.5f));
    REQUIRE(engine.setSourcePaused(b, false));
    QThread::msleep(250);
    CHECK(engine.getSourcePositionMs(b) >= 1000);
    CHECK(engine.getSourcePositionMs(b) < 1600);
    CHECK(engine.getSourcePositionMs(a) > posA);  // A kept running
    const float aInSum = peakAt(engine, mixer, kFreqA);
    const float bInSum = peakAt(engine, mixer, kFreqB);
    MESSAGE("Sum: 1000 Hz " << std::to_string(aInSum) << ", 3000 Hz " << std::to_string(bInSum));
    CHECK(aInSum == doctest::Approx(onlyA).epsilon(0.1));
    CHECK(bInSum == doctest::Approx(onlyA * 0.5f).epsilon(0.2));  // same file amplitude, half level

    // --- A pauses: out of the sum, its position stands still, B keeps running
    REQUIRE(engine.setSourcePaused(a, true));
    QThread::msleep(200);
    CHECK(!engine.isSourcePlaying(a));
    const int positionA = engine.getSourcePositionMs(a);
    QThread::msleep(100);
    CHECK(engine.getSourcePositionMs(a) == positionA);
    CHECK(peakAt(engine, mixer, kFreqA) < onlyA / 50.0f);
    CHECK(peakAt(engine, mixer, kFreqB) > 0.1f);

    // --- remove B: the mixer keeps running without sources and plays silence
    engine.mixerRemoveSource(b);
    QThread::msleep(200);
    CHECK(engine.isPlaying(mixer));
    CHECK(peakAt(engine, mixer, kFreqB) < 0.005f);

    // --- the end of a source: it is silent and stands at its end, but stays
    //     in the mixer — when set back it plays again by itself
    REQUIRE(engine.setSourcePositionMs(a, 2800));
    REQUIRE(engine.setSourcePaused(a, false));
    QThread::msleep(500);
    CHECK(!engine.isSourcePlaying(a));
    CHECK(engine.getSourcePositionMs(a) == doctest::Approx(3000).epsilon(0.01));
    CHECK(peakAt(engine, mixer, kFreqA) < onlyA / 50.0f);
    REQUIRE(engine.setSourcePositionMs(a, 500));
    QThread::msleep(250);
    CHECK(engine.isSourcePlaying(a));
    CHECK(engine.getSourcePositionMs(a) > 500);
    CHECK(engine.getSourcePositionMs(a) < 1100);
    CHECK(peakAt(engine, mixer, kFreqA) > 0.3f);

    engine.mixerRemoveSource(a);
    engine.freeStream(mixer);
}

namespace
{

/// An ID3v2.3 frame with Latin-1 text.
QByteArray id3Frame(const char* id, const QByteArray& content)
{
    QByteArray r(id, 4);
    const auto n = static_cast<quint32>(content.size());
    r.append(static_cast<char>(n >> 24)).append(static_cast<char>(n >> 16));
    r.append(static_cast<char>(n >> 8)).append(static_cast<char>(n));
    r.append(2, '\0');  // Flags
    return r + content;
}

/// An MP3 made of silent frames (MPEG-1 Layer III, 128 kbit/s, 44.1 kHz) with
/// an ID3v2.3 header: title, artist, album, year and lyrics (USLT).
bool writeMp3WithTags(const QString& file)
{
    QByteArray frame;
    frame += id3Frame("TIT2", QByteArray(1, '\0') + "Titel der Quelle");
    frame += id3Frame("TPE1", QByteArray(1, '\0') + "Kuenstler");
    frame += id3Frame("TALB", QByteArray(1, '\0') + "Album");
    frame += id3Frame("TYER", QByteArray(1, '\0') + "1999");
    frame += id3Frame("USLT", QByteArray(1, '\0') + "eng" + QByteArray(1, '\0') + "erste Zeile\nzweite Zeile");
    QByteArray header("ID3\x03\x00\x00", 6);
    const auto n = static_cast<quint32>(frame.size());  // syncsafe: je Byte sieben Bit
    header.append(static_cast<char>((n >> 21) & 0x7F)).append(static_cast<char>((n >> 14) & 0x7F));
    header.append(static_cast<char>((n >> 7) & 0x7F)).append(static_cast<char>(n & 0x7F));

    QByteArray silent(417, '\0');  // 144 * 128000 / 44100, without padding
    silent[0] = static_cast<char>(0xFF);
    silent[1] = static_cast<char>(0xFB);
    silent[2] = static_cast<char>(0x90);
    silent[3] = static_cast<char>(0x00);

    QFile f(file);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(header + frame);
    for (int i = 0; i < 120; ++i) f.write(silent);  // about three seconds
    return f.error() == QFile::NoError;
}

}  // namespace

TEST_CASE("Measurement: how far a source of the mixer is off the clock after entry and jump and start")
{
    // Finding in the listening test S98 (log): the routing repositioned sources by around 280 ms about one
    // second after an entry. Measured here is where that comes from: how long opening and
    // setting take, and how the position the engine reports then runs against the wall
    // clock. Checks nothing, reports numbers. With LUMIVIZ_EVIDENCE_SONG=<file> on a real
    // song, otherwise on a sine of 20 s.
    App app;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    QString file = QString::fromLocal8Bit(qgetenv("LUMIVIZ_EVIDENCE_SONG"));
    int target = 60000;
    if (file.isEmpty() || !QFile::exists(file))
    {
        file = folder.filePath(QStringLiteral("sinus_20s.wav"));
        REQUIRE(writeSine(file, kFreqA, 0.5f, 20));
        target = 5000;
    }
    BassEngine bass;
    if (!bass.initialize())
    {
        MESSAGE("no output device: nothing measured");
        return;
    }
    IAudioEngine& engine = bass;
    const AudioStreamHandle mixer = engine.createMixer();
    REQUIRE(mixer != INVALID_STREAM);
    engine.setVolume(mixer, 0.02f);
    REQUIRE(engine.play(mixer));
    QThread::msleep(300);

    QElapsedTimer clock;

    // --- 1) cold entry: open, set, let it run — like a jump into the middle of a clip
    clock.start();
    const AudioStreamHandle a = engine.mixerAddSource(mixer, file);
    const qint64 msOpen = clock.elapsed();
    REQUIRE(a != INVALID_STREAM);
    clock.restart();
    REQUIRE(engine.setSourcePositionMs(a, target));
    const qint64 msSet = clock.elapsed();
    REQUIRE(engine.setSourcePaused(a, false));
    clock.restart();
    MESSAGE("open " << std::to_string(msOpen) << " ms, set " << std::to_string(msSet) << " ms ("
                       << file.toStdString() << ")");
    const auto measure = [&](const char* name, int basis) {
        std::string row = std::string(name) + ": Stelle minus Uhr [ms] alle 100 ms:";
        for (int i = 0; i < 15; ++i)
        {
            QThread::msleep(100);
            const qint64 target = basis + clock.elapsed();
            row += " " + std::to_string(engine.getSourcePositionMs(a) - target);
        }
        MESSAGE(row);
    };
    measure("kalter Einstieg", target);

    // --- 2) jump with the source running
    REQUIRE(engine.setSourcePositionMs(a, target + 30000 > engine.getDurationMs(a) ? 1000 : target + 30000));
    const int afterJump = target + 30000 > engine.getDurationMs(a) ? 1000 : target + 30000;
    clock.restart();
    measure("Sprung im Lauf", afterJump);

    // --- 3) the mixer pauses and runs again (Pause, Play)
    REQUIRE(engine.pause(mixer));
    QThread::msleep(500);
    const int held = engine.getSourcePositionMs(a);
    REQUIRE(engine.play(mixer));
    clock.restart();
    measure("nach Pause und Play", held);

    // --- 4) set with the mixer paused, then Play (click into the ruler with the clock stopped)
    REQUIRE(engine.pause(mixer));
    QThread::msleep(300);
    REQUIRE(engine.setSourcePositionMs(a, target));
    MESSAGE("set while the mixer is paused: the engine reports "
            << std::to_string(engine.getSourcePositionMs(a) - target) << " ms off the target");
    REQUIRE(engine.play(mixer));
    clock.restart();
    measure("gesetzt im Halt, dann Play", target);

    engine.mixerRemoveSource(a);
    engine.freeStream(mixer);
}

TEST_CASE("Seam N12: the engine also reads tags and lyrics from a source of the mixer")
{
    // Evidence before C5b step 2: the running song of the composition gets its
    // tags from the source — the same ones a stream of the player carries.
    App app;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString file = folder.filePath(QStringLiteral("mit_tags.mp3"));
    REQUIRE(writeMp3WithTags(file));

    BassEngine bass;
    if (!bass.initialize())
    {
        MESSAGE("no output device: nothing checked (" << bass.getLastError().toStdString() << ")");
        return;
    }
    IAudioEngine& engine = bass;

    // Precondition: the tags are on the stream of the player
    const AudioStreamHandle stream = engine.createStream(file);
    REQUIRE(stream != INVALID_STREAM);
    QString title, artist, album, year, genre, number, lrc, text;
    REQUIRE(engine.getMetadata(stream, title, artist, album));
    REQUIRE(title == QStringLiteral("Titel der Quelle"));
    (void)engine.getMetadataExtra(stream, year, genre, number);
    REQUIRE(year == QStringLiteral("1999"));
    REQUIRE(engine.getLyrics(stream, lrc, text));
    const QString textAtStream = text;
    REQUIRE(textAtStream.contains(QStringLiteral("zweite Zeile")));
    const int duration = engine.getDurationMs(stream);
    engine.freeStream(stream);

    // the same file as a source in the mixer: the same
    const AudioStreamHandle mixer = engine.createMixer();
    REQUIRE(mixer != INVALID_STREAM);
    const AudioStreamHandle source = engine.mixerAddSource(mixer, file);
    REQUIRE(source != INVALID_STREAM);
    title.clear();
    year.clear();
    text.clear();
    CHECK(engine.getMetadata(source, title, artist, album));
    CHECK(title == QStringLiteral("Titel der Quelle"));
    CHECK(artist == QStringLiteral("Kuenstler"));
    CHECK(album == QStringLiteral("Album"));
    (void)engine.getMetadataExtra(source, year, genre, number);
    CHECK(year == QStringLiteral("1999"));
    CHECK(engine.getLyrics(source, lrc, text));
    CHECK(text == textAtStream);
    CHECK(engine.getDurationMs(source) == doctest::Approx(duration).epsilon(0.02));

    engine.mixerRemoveSource(source);
    engine.freeStream(mixer);
}

namespace
{

/// A DSP that multiplies everything by a factor (floating point, like the mixer).
void CALLBACK halve(HDSP, DWORD, void* buffer, DWORD length, void* factor)
{
    auto* values = static_cast<float*>(buffer);
    const float f = *static_cast<const float*>(factor);
    for (DWORD i = 0; i < length / sizeof(float); ++i) values[i] *= f;
}

}  // namespace

// Evidence before G4 (Composer_Konzept §9g, L4 a): do the visuals see the signal
// BEFORE or AFTER an effect block (DSP) on the mixer? They read waveform and
// spectrum at the mixer (`MainWindow::onAudioUpdate`). Also: does the gain
// of a source (BASS_ATTRIB_VOL, above 1 too) act BEFORE the DSP?
TEST_CASE("Evidence G4: waveform and spectrum of the mixer show the signal behind a DSP on the mixer")
{
    App app;
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString file = folder.filePath(QStringLiteral("a_1000.wav"));
    REQUIRE(writeSine(file, kFreqA, 0.25f, 8));  // longer than the whole case

    BassEngine bass;
    if (!bass.initialize())
    {
        MESSAGE("no output device: nothing checked (" << bass.getLastError().toStdString() << ")");
        return;
    }
    IAudioEngine& engine = bass;
    const AudioStreamHandle mixer = engine.createMixer();
    REQUIRE(mixer != INVALID_STREAM);
    engine.setVolume(mixer, kSoft);
    const AudioStreamHandle a = engine.mixerAddSource(mixer, file);
    REQUIRE(a != INVALID_STREAM);
    REQUIRE(engine.play(mixer));
    REQUIRE(engine.setSourcePaused(a, false));
    QThread::msleep(300);

    const auto wavePeak = [&] {
        std::vector<float> waveform(2048, 0.0f);
        REQUIRE(engine.getWaveformData(mixer, waveform.data(), 2048));
        float largest = 0.0f;
        for (const float w : waveform) largest = std::max(largest, std::abs(w));
        return largest;
    };
    const float previous = wavePeak();
    const float spectrumBefore = peakAt(engine, mixer, kFreqA);
    MESSAGE("without DSP: peak of the waveform " << previous << ", spectrum " << spectrumBefore);
    CHECK(previous == doctest::Approx(0.25f).epsilon(0.1));

    // a DSP on the mixer that halves
    static float factor = 0.5f;
    const HDSP dsp = BASS_ChannelSetDSP(static_cast<HSTREAM>(mixer), &halve, &factor, 0);
    REQUIRE(dsp != 0);
    QThread::msleep(400);
    const float withDsp = wavePeak();
    const float spectrumWithDsp = peakAt(engine, mixer, kFreqA);
    MESSAGE("with DSP x0.5: peak of the waveform " << withDsp << ", spectrum " << spectrumWithDsp);
    CHECK(withDsp == doctest::Approx(previous * 0.5f).epsilon(0.1));
    CHECK(spectrumWithDsp == doctest::Approx(spectrumBefore * 0.5f).epsilon(0.15));

    // the gain of the source above 1 acts before the DSP: ×4 at the source, ×0.5 at the mixer = ×2
    REQUIRE(engine.setVolume(a, 4.0f));
    CHECK(engine.getVolume(a) == doctest::Approx(4.0f));  // clamped at 1 until S126
    REQUIRE(engine.setVolume(a, 100.0f));
    CHECK(engine.getVolume(a) == doctest::Approx(kMaxVolume));
    REQUIRE(engine.setVolume(a, 4.0f));
    QThread::msleep(400);
    const float gainAndDsp = wavePeak();
    MESSAGE("source x4, DSP x0.5: peak " << gainAndDsp << " (the sum can exceed 1)");
    CHECK(gainAndDsp == doctest::Approx(previous * 2.0f).epsilon(0.1));

    REQUIRE(BASS_ChannelRemoveDSP(static_cast<HSTREAM>(mixer), dsp) != 0);

    // --- G4: the limiter of the engine on the mixer. Source ×8: the sum would be at 2.0
    REQUIRE(engine.setVolume(a, 8.0f));
    QThread::msleep(400);
    const float withoutLimiter = wavePeak();
    MESSAGE("source x8, without limiter: peak " << withoutLimiter);
    CHECK(withoutLimiter == doctest::Approx(2.0f).epsilon(0.1));
    CHECK(engine.mixerLimiterFrames(mixer) == -1);
    REQUIRE(engine.setMixerLimiter(mixer, true));
    REQUIRE(engine.setMixerLimiter(mixer, true));  // on twice: one
    QThread::msleep(400);
    const float withLimiter = wavePeak();
    MESSAGE("source x8, with limiter: peak " << withLimiter << ", limited frames "
                                               << engine.mixerLimiterFrames(mixer));
    CHECK(withLimiter <= 0.99f);
    CHECK(withLimiter > 0.9f);
    CHECK(engine.mixerLimiterFrames(mixer) > 0);
    // below the ceiling it does not act: source ×1 (0.25) — after its release the same as without
    REQUIRE(engine.setVolume(a, 1.0f));
    QThread::msleep(1600);
    CHECK(wavePeak() == doctest::Approx(previous).epsilon(0.02));
    REQUIRE(engine.setMixerLimiter(mixer, false));
    CHECK(engine.mixerLimiterFrames(mixer) == -1);
    REQUIRE(engine.setVolume(a, 8.0f));
    QThread::msleep(400);
    CHECK(wavePeak() == doctest::Approx(2.0f).epsilon(0.1));

    engine.mixerRemoveSource(a);
    REQUIRE(engine.setMixerLimiter(mixer, true));
    engine.freeStream(mixer);  // takes the limiter with it
    CHECK(engine.mixerLimiterFrames(mixer) == -1);
}

TEST_CASE("G4: an engine without a limiter reports it")
{
    fake::FakeEngine engine;
    CHECK_FALSE(engine.setMixerLimiter(1, true));
    CHECK(engine.mixerLimiterFrames(1) == -1);
}
