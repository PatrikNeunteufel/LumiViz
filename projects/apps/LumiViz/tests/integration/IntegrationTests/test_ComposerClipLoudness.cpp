/**
 ****************************************************************************************
 * @file   test_ComposerClipLautheit.cpp
 * @brief  Composer, Lautstaerke-Abgleich G5: einen Ton-Clip messen und gemessene
 *         Songs merken (docs/ui/Composer_Konzept.md §9g, L3b a, G5-3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * - Gemerkte Songs in einer Datei in einem Wegwerf-Ordner: merken, lesen,
 *   eine geaenderte Datei gilt nicht mehr, vergessen.
 * - Ein Loop: zwei Durchlaeufe, gemessen der zweite — gegen dieselbe Rechnung
 *   von Hand; Abbruch ueber den Fortschritt. Ohne Engine (Klaenge aus dem Repo).
 * - Ein Song ueber die echte BassEngine: ein gerechneter WAV mit Stille und
 *   einem Sinus von −23 dBFS; der Ausschnitt entscheidet, was gemessen wird.
 *   Ohne Ausgabegeraet meldet der Fall das und prueft nichts. Spielt keinen Ton.
 * - Messung: mit `LUMIVIZ_BELEG_SONG=<Datei>` dekodiert und misst der letzte
 *   Fall einen echten Song und meldet die Zeit (prueft nichts).
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "audio/BassEngine.hpp"
#include "composer/ClipLoudness.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"

#include <QCoreApplication>
#include <QDataStream>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>

#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

using namespace lumi::composer;
using lumi::audio::kLufsSilence;
using lumi::audio::Loudness;
using lumi::audio::LoudnessMeasurement;
using lumi::audio::measureLoudness;

namespace
{

constexpr int kRate = 44100;

/// WAV, 16 Bit, Stereo, 44,1 kHz: erst `stilleS` Sekunden Stille, dann
/// `tonS` Sekunden Sinus 1 kHz mit der Spitze `dbfs` in beiden Kanaelen.
bool writeWav(const QString& file, double silenceS, double toneS, double dbfs)
{
    QFile f(file);
    if (!f.open(QIODevice::WriteOnly)) return false;
    const auto silence = static_cast<quint32>(std::llround(silenceS * kRate));
    const auto tone = static_cast<quint32>(std::llround(toneS * kRate));
    const quint32 dataBytes = (silence + tone) * 4;
    QDataStream s(&f);
    s.setByteOrder(QDataStream::LittleEndian);
    f.write("RIFF", 4);
    s << quint32(36 + dataBytes);
    f.write("WAVEfmt ", 8);
    s << quint32(16) << quint16(1) << quint16(2) << quint32(kRate) << quint32(kRate * 4) << quint16(4) << quint16(16);
    f.write("data", 4);
    s << dataBytes;
    const double amp = std::pow(10.0, dbfs / 20.0);
    for (quint32 n = 0; n < silence + tone; ++n)
    {
        const qint16 w = n < silence ? qint16(0)
                                    : static_cast<qint16>(std::lround(
                                          amp * std::sin(2.0 * std::numbers::pi * 1000.0 * (n - silence) / kRate) * 32767.0));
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

}  // namespace

TEST_SUITE("ComposerClipLoudness")
{
    TEST_CASE("G5 Remembered songs: file; size and modification time; forget")
    {
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString song = folder.filePath(QStringLiteral("song.wav"));
        const QString other = folder.filePath(QStringLiteral("anderer.wav"));
        REQUIRE(writeWav(song, 0.0, 1.0, -20.0));
        REQUIRE(writeWav(other, 0.0, 1.0, -20.0));
        const QString cache = folder.filePath(QStringLiteral("cache/composer_loudness.json"));

        Loudness value;
        value.lufs = -14.25;
        value.peakDb = -0.5;
        value.silence = false;
        {
            SongLoudnesses s(cache);
            CHECK_FALSE(s.hole(song, 0, 1000, kRate).has_value());
            s.remember(song, 0, 1000, kRate, value);
            s.remember(other, 0, 1000, kRate, value);
            s.remember(folder.filePath(QStringLiteral("fehlt.wav")), 0, 1000, kRate, value);  // gibt es nicht: nichts
            CHECK(s.count() == 2);
            REQUIRE(s.write());  // legt auch den Ordner an
        }
        {
            SongLoudnesses s(cache);  // nach einem Neustart
            const std::optional<Loudness> da = s.hole(song, 0, 1000, kRate);
            REQUIRE(da.has_value());
            CHECK(da->lufs == doctest::Approx(-14.25));
            CHECK(da->peakDb == doctest::Approx(-0.5));
            CHECK_FALSE(da->silence);
            // ein anderer Ausschnitt, eine andere Rate: nicht gemessen
            CHECK_FALSE(s.hole(song, 500, 1000, kRate).has_value());
            CHECK_FALSE(s.hole(song, 0, 2000, kRate).has_value());
            CHECK_FALSE(s.hole(song, 0, 1000, 48000).has_value());
            // Measure again: vergessen, nur dieser Song
            s.forget(song);
            CHECK_FALSE(s.hole(song, 0, 1000, kRate).has_value());
            CHECK(s.hole(other, 0, 1000, kRate).has_value());
            REQUIRE(s.write());
        }
        {
            SongLoudnesses s(cache);
            CHECK(s.count() == 1);
            // die Datei ersetzt (andere Groesse): gilt nicht mehr
            REQUIRE(writeWav(other, 0.0, 2.0, -20.0));
            CHECK_FALSE(s.hole(other, 0, 1000, kRate).has_value());
        }
        // eine kaputte oder fremde Datei: leer, kein Absturz
        {
            QFile f(cache);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write("{ kein json");
        }
        CHECK(SongLoudnesses(cache).count() == 0);
        // die Vorgabe laesst sich fuer Tests umlenken
        SongLoudnesses::setFileForTests(cache);
        CHECK(SongLoudnesses::defaultFile() == cache);
        SongLoudnesses::setFileForTests({});
        CHECK(SongLoudnesses::defaultFile() != cache);
    }

    TEST_CASE("G5 Measure a loop: two passes and the second one measured; cancel through the progress")
    {
        const App app;
        const QString filePath = looptest::repoRoot().filePath(QStringLiteral("asset/loop/effects_demo.lvloop"));
        lumi::loop::Loop loop;
        REQUIRE(lumi::loop::loadLoop(filePath, loop));
        loop.sanitize();
        const lumi::loop::Procedure procedure = lumi::loop::plane(loop, kRate);
        REQUIRE(procedure.passFrames > 0);
        const auto sounds =
            std::make_shared<const lumi::loop::Sounds>(looptest::soundsWithoutEngine(procedure));

        // von Hand: zwei Durchlaeufe am Stueck, gemessen der zweite
        Loudness expected;
        {
            lumi::loop::SoundGenerator generator;
            generator.setProgram(lumi::loop::buildProgram(loop, kRate, sounds));
            const auto frames = static_cast<std::size_t>(procedure.passFrames);
            std::vector<float> two(frames * 4);
            for (std::size_t position = 0; position < 2 * frames; position += 441)
                generator.render(two.data() + 2 * position, static_cast<int>(std::min<std::size_t>(441, 2 * frames - position)));
            expected = measureLoudness(std::vector<float>(two.begin() + static_cast<std::ptrdiff_t>(2 * frames), two.end()),
                                     kRate);
        }
        REQUIRE_FALSE(expected.silence);

        double mostRecent = -1.0;
        int messages = 0;
        const std::optional<Loudness> measured =
            measureLoop(lumi::loop::buildProgram(loop, kRate, sounds), kRate, [&](double share) {
                CHECK(share >= mostRecent);
                mostRecent = share;
                ++messages;
                return true;
            });
        REQUIRE(measured.has_value());
        CHECK(measured->lufs == doctest::Approx(expected.lufs).epsilon(1e-6));
        CHECK(measured->peakDb == doctest::Approx(expected.peakDb).epsilon(1e-6));
        CHECK(mostRecent == doctest::Approx(1.0));
        CHECK(messages > 10);
        MESSAGE("effects_demo: " << measured->lufs << " LUFS, peak " << measured->peakDb << " dB");

        // abgebrochen: kein Ergebnis
        int to = 0;
        CHECK_FALSE(measureLoop(lumi::loop::buildProgram(loop, kRate, sounds), kRate, [&](double) {
                        return ++to < 5;
                    }).has_value());
        CHECK(to == 5);
        // kein Programm, keine Rate
        CHECK_FALSE(measureLoop(nullptr, kRate, {}).has_value());
        CHECK_FALSE(measureLoop(lumi::loop::buildProgram(loop, kRate, sounds), 0, {}).has_value());
    }

    TEST_CASE("G5 Measure a song through the BassEngine: the excerpt decoded piece by piece")
    {
        const App app;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString song = folder.filePath(QStringLiteral("stille_dann_ton.wav"));
        REQUIRE(writeWav(song, 5.0, 5.0, -23.0));  // EBU Tech 3341 Fall 1: −23 dBFS ergibt −23 LUFS

        BassEngine bass;
        if (!bass.initialize())
        {
            MESSAGE("no output device: nothing checked (" << bass.getLastError().toStdString() << ")");
            return;
        }
        IAudioEngine& engine = bass;
        const int rate = engine.getSampleRate();
        REQUIRE(rate > 0);

        // nur der Ton
        double mostRecent = 0.0;
        const std::optional<Loudness> tone = measureSong(engine, song, 5000, 5000, rate, [&](double a) {
            mostRecent = a;
            return true;
        });
        REQUIRE(tone.has_value());
        CHECK_FALSE(tone->silence);
        CHECK(tone->lufs == doctest::Approx(-23.0).epsilon(0.005));  // ±0,1 LU
        CHECK(tone->peakDb == doctest::Approx(-23.0).epsilon(0.01));
        CHECK(mostRecent == doctest::Approx(1.0).epsilon(0.01));
        // nur die Stille
        const std::optional<Loudness> still = measureSong(engine, song, 0, 4000, rate, {});
        REQUIRE(still.has_value());
        CHECK(still->silence);
        // bis zum Ende (Dauer 0): die Stille liegt unter dem Gate, gemessen wird
        // der Ton — dazu die Bloecke von 400 ms ueber der Grenze von Stille zu
        // Ton; sie liegen ueber beiden Gates und ziehen leicht nach unten
        // (gemessen −23,12 LUFS, so rechnet R128)
        const std::optional<Loudness> whole = measureSong(engine, song, 0, 0, rate, {});
        REQUIRE(whole.has_value());
        CHECK(whole->lufs < tone->lufs);
        CHECK(whole->lufs > tone->lufs - 0.2);
        // abgebrochen, nicht lesbar
        CHECK_FALSE(measureSong(engine, song, 0, 0, rate, [](double) { return false; }).has_value());
        CHECK_FALSE(measureSong(engine, folder.filePath(QStringLiteral("fehlt.wav")), 0, 0, rate, {}).has_value());
    }

    TEST_CASE("G5 Measurement: decode and measure a real song (LUMIVIZ_BELEG_SONG; reports numbers only)")
    {
        const QString song = qEnvironmentVariable("LUMIVIZ_BELEG_SONG");
        if (song.isEmpty())
        {
            MESSAGE("LUMIVIZ_BELEG_SONG not set — nothing measured");
            return;
        }
        const App app;
        BassEngine bass;
        if (!bass.initialize())
        {
            MESSAGE("no output device: nothing measured");
            return;
        }
        const int rate = bass.getSampleRate();
        for (int run = 1; run <= 3; ++run)
        {
            QElapsedTimer clock;
            clock.start();
            const std::optional<Loudness> l = measureSong(bass, song, 0, 0, rate, {});
            const qint64 ms = clock.elapsed();
            REQUIRE(l.has_value());
            MESSAGE("Run " << run << ": " << ms << " ms — " << l->lufs << " LUFS, peak " << l->peakDb << " dB");
        }
    }
}
