/**
 ****************************************************************************************
 * @file   test_WavFile.cpp
 * @brief  Writing and reading a WAV file: 32-bit float, 24 and 16 bit
 *         (docs/audio/Spielweisen_Konzept.md §4.4, stage 30b; decision WX2 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * In throwaway folders. Checked are: the header of each kind byte for byte, the
 * reading back (32-bit float exactly, 24 and 16 bit to half an LSB), the
 * clipping above ±1 with its count, the dither at 16 bit (fixed: the same
 * values yield the same file; a tone below one LSB stays audible), the
 * limits (nothing to write, wrong place — then no file is created), a
 * mono file, reading without Qt (`WavFormat.hpp`, WL1 a: the same as with Qt,
 * `WAVE_FORMAT_EXTENSIBLE`, a chunk of odd length, truncated data), and:
 * the BassEngine reads all three kinds if there is an output device (otherwise
 * the last case reports that and checks nothing).
 ****************************************************************************************
 */

#include <doctest.h>

#include "audio/BassEngine.hpp"
#include "audio/WavFile.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <numbers>
#include <span>
#include <string>
#include <vector>

using namespace lumi::audio;

namespace
{

constexpr int kRate = 48000;

/// Half a second: on the left a sine of 440 Hz, on the right one of 660 Hz, both 0.8; plus
/// values at the start that lie exactly on the limits.
std::vector<float> probe()
{
    std::vector<float> values = {0.0f, 1.0f, -1.0f, 0.5f, 1e-6f, -1e-6f};
    for (int i = 0; i < kRate / 2; ++i)
    {
        const double t = static_cast<double>(i) / kRate;
        values.push_back(static_cast<float>(0.8 * std::sin(2.0 * std::numbers::pi * 440.0 * t)));
        values.push_back(static_cast<float>(0.8 * std::sin(2.0 * std::numbers::pi * 660.0 * t)));
    }
    return values;
}

QByteArray content(const QString& filePath)
{
    QFile file(filePath);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}

template <typename T>
T number(const QByteArray& raw, qsizetype position)
{
    T value;
    std::memcpy(&value, raw.constData() + position, sizeof(T));
    return qFromLittleEndian(value);
}

double largestDeviation(const std::vector<float>& a, const std::vector<float>& b)
{
    double deviation = 0.0;
    for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i)
        deviation = std::max(deviation, std::abs(static_cast<double>(a[i]) - b[i]));
    return deviation;
}

}  // namespace

TEST_SUITE("WavFile")
{
    TEST_CASE("WavFile 30b: three kinds — the header and what comes back")
    {
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const std::vector<float> values = probe();
        const auto frames = static_cast<qsizetype>(values.size() / 2);

        SUBCASE("32-bit float: format 3 with fact and every value exact")
        {
            const QString filePath = QDir(tmp.path()).filePath(QStringLiteral("f32.wav"));
            const WavResult e = writeWav(filePath, values, kRate, WavDepth::Float32);
            REQUIRE(e.written);
            CHECK(e.truncated == 0);
            CHECK(e.peak == 1.0f);
            const QByteArray raw = content(filePath);
            REQUIRE(raw.size() == 58 + frames * 8);
            CHECK(raw.left(4) == "RIFF");
            CHECK(number<quint32>(raw, 4) == raw.size() - 8);
            CHECK(raw.mid(8, 8) == "WAVEfmt ");
            CHECK(number<quint32>(raw, 16) == 18);
            CHECK(number<quint16>(raw, 20) == 3);
            CHECK(number<quint16>(raw, 22) == 2);
            CHECK(number<quint32>(raw, 24) == kRate);
            CHECK(number<quint32>(raw, 28) == kRate * 8);
            CHECK(number<quint16>(raw, 32) == 8);
            CHECK(number<quint16>(raw, 34) == 32);
            CHECK(raw.mid(38, 4) == "fact");
            CHECK(number<quint32>(raw, 46) == frames);
            CHECK(raw.mid(50, 4) == "data");
            CHECK(number<quint32>(raw, 54) == frames * 8);
            const std::optional<WavContent> loaded = readWav(filePath);
            REQUIRE(loaded.has_value());
            CHECK(loaded->rate == kRate);
            CHECK(loaded->depth == WavDepth::Float32);
            CHECK(loaded->stereo == values);
        }
        SUBCASE("24 bit: PCM; three bytes; to half an LSB")
        {
            const QString filePath = QDir(tmp.path()).filePath(QStringLiteral("p24.wav"));
            REQUIRE(writeWav(filePath, values, kRate, WavDepth::Pcm24).written);
            const QByteArray raw = content(filePath);
            REQUIRE(raw.size() == 44 + frames * 6);
            CHECK(number<quint16>(raw, 20) == 1);
            CHECK(number<quint16>(raw, 32) == 6);
            CHECK(number<quint16>(raw, 34) == 24);
            // 1 and -1 as largest and smallest value, 0.5 rounded
            CHECK((static_cast<qint32>(number<quint32>(raw, 44 + 3) << 8) >> 8) == 8388607);
            const std::optional<WavContent> loaded = readWav(filePath);
            REQUIRE(loaded.has_value());
            CHECK(loaded->depth == WavDepth::Pcm24);
            REQUIRE(loaded->stereo.size() == values.size());
            CHECK(loaded->stereo[1] == 1.0f);
            CHECK(loaded->stereo[2] == -1.0f);
            CHECK(largestDeviation(loaded->stereo, values) <= 0.5 / 8388607.0 + 1e-9);
        }
        SUBCASE("16 bit without dither: PCM; rounded; to half an LSB — like the writer of the recording since 11b")
        {
            const QString filePath = QDir(tmp.path()).filePath(QStringLiteral("p16.wav"));
            REQUIRE(writeWav(filePath, values, kRate, WavDepth::Pcm16).written);
            const QByteArray raw = content(filePath);
            REQUIRE(raw.size() == 44 + frames * 4);
            CHECK(number<quint16>(raw, 34) == 16);
            for (qsizetype i = 0; i < 2 * frames; ++i)
            {
                const double value = std::clamp(static_cast<double>(values[static_cast<std::size_t>(i)]), -1.0, 1.0);
                if (number<qint16>(raw, 44 + 2 * i) != static_cast<qint16>(std::lround(value * 32767.0)))
                {
                    FAIL("Value " << i << " other than lround(value * 32767)");
                    break;
                }
            }
            const std::optional<WavContent> loaded = readWav(filePath);
            REQUIRE(loaded.has_value());
            CHECK(loaded->depth == WavDepth::Pcm16);
            CHECK(largestDeviation(loaded->stereo, values) <= 0.5 / 32767.0 + 1e-9);
        }
    }

    TEST_CASE("WavFile 30b: above 0 dB — 32-bit float keeps it; 24 and 16 bit clip and count")
    {
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const std::vector<float> values = {0.25f, 1.5f, -2.0f, 0.9f, 1.0f, -1.0001f};
        const QString f32 = QDir(tmp.path()).filePath(QStringLiteral("f32.wav"));
        const WavResult free = writeWav(f32, values, kRate, WavDepth::Float32);
        REQUIRE(free.written);
        CHECK(free.truncated == 0);
        CHECK(free.peak == 2.0f);
        CHECK(readWav(f32)->stereo == values);

        for (const WavDepth depth : {WavDepth::Pcm24, WavDepth::Pcm16})
        {
            const QString filePath = QDir(tmp.path()).filePath(QStringLiteral("pcm.wav"));
            const WavResult e = writeWav(filePath, values, kRate, depth);
            REQUIRE(e.written);
            CHECK(e.truncated == 3);  // 1.5, -2 and -1.0001; exactly 1 is not clipped
            CHECK(e.peak == 2.0f);
            const std::vector<float> loaded = readWav(filePath)->stereo;
            CHECK(loaded[1] == 1.0f);
            CHECK(loaded[2] == -1.0f);
        }
    }

    TEST_CASE("WavFile 30b: dither at 16 bit — fixed; at most one and a half LSB; a soft tone stays")
    {
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        // a sine with 0.4 LSB: without dither it becomes all zero
        std::vector<float> soft;
        for (int i = 0; i < kRate; ++i)
        {
            const auto w = static_cast<float>(0.4 / 32767.0 * std::sin(2.0 * std::numbers::pi * 100.0 * i / kRate));
            soft.push_back(w);
            soft.push_back(w);
        }
        const QString without = QDir(tmp.path()).filePath(QStringLiteral("ohne.wav"));
        const QString with1 = QDir(tmp.path()).filePath(QStringLiteral("mit1.wav"));
        const QString with2 = QDir(tmp.path()).filePath(QStringLiteral("mit2.wav"));
        REQUIRE(writeWav(without, soft, kRate, WavDepth::Pcm16).written);
        REQUIRE(writeWav(with1, soft, kRate, WavDepth::Pcm16, true).written);
        REQUIRE(writeWav(with2, soft, kRate, WavDepth::Pcm16, true).written);
        CHECK(content(with1) == content(with2));  // the same seed: the same file

        const std::vector<float> nothing = readWav(without)->stereo;
        CHECK(std::all_of(nothing.begin(), nothing.end(), [](float w) { return w == 0.0f; }));
        const std::vector<float> dithered = readWav(with1)->stereo;
        CHECK(largestDeviation(dithered, soft) <= 1.5 / 32767.0 + 1e-9);
        // the tone is within the noise: the mean of tone times read value is clearly above zero
        double correlation = 0.0;
        double energy = 0.0;
        for (std::size_t i = 0; i < soft.size(); ++i)
        {
            correlation += static_cast<double>(soft[i]) * dithered[i];
            energy += static_cast<double>(soft[i]) * soft[i];
        }
        MESSAGE("Dither: tone times read / energy of the tone = " << correlation / energy);
        CHECK(correlation / energy == doctest::Approx(1.0).epsilon(0.15));

        // 24 bit and 32-bit float know no dither — the switch changes nothing there
        const QString a = QDir(tmp.path()).filePath(QStringLiteral("a.wav"));
        const QString b = QDir(tmp.path()).filePath(QStringLiteral("b.wav"));
        REQUIRE(writeWav(a, soft, kRate, WavDepth::Pcm24).written);
        REQUIRE(writeWav(b, soft, kRate, WavDepth::Pcm24, true).written);
        CHECK(content(a) == content(b));
    }

    TEST_CASE("WavFile 30b: limits — nothing to write; wrong place; read mono")
    {
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString filePath = QDir(tmp.path()).filePath(QStringLiteral("x.wav"));
        CHECK_FALSE(writeWav(filePath, std::vector<float>{}, kRate, WavDepth::Pcm16).written);
        CHECK_FALSE(writeWav(filePath, std::vector<float>{0.1f}, kRate, WavDepth::Pcm16).written);  // not a whole frame
        CHECK_FALSE(writeWav(filePath, std::vector<float>{0.1f, 0.1f}, 0, WavDepth::Pcm16).written);
        CHECK_FALSE(QFileInfo::exists(filePath));
        CHECK_FALSE(writeWav(QDir(tmp.path()).filePath(QStringLiteral("gibt/es/nicht/x.wav")),
                                std::vector<float>{0.1f, 0.1f}, kRate, WavDepth::Float32)
                        .written);
        CHECK_FALSE(readWav(QDir(tmp.path()).filePath(QStringLiteral("fehlt.wav"))).has_value());

        // a mono file with 16 bit, by hand: the value to both sides
        QByteArray mono;
        const auto append = [&mono](auto value) {
            const auto tiny = qToLittleEndian(value);
            mono.append(reinterpret_cast<const char*>(&tiny), sizeof(tiny));
        };
        mono.append("RIFF", 4);
        append(quint32{36 + 4});
        mono.append("WAVEfmt ", 8);
        append(quint32{16});
        append(quint16{1});
        append(quint16{1});
        append(quint32{22050});
        append(quint32{44100});
        append(quint16{2});
        append(quint16{16});
        mono.append("data", 4);
        append(quint32{4});
        append(qint16{16384});
        append(qint16{-32767});
        QFile file(filePath);
        REQUIRE(file.open(QIODevice::WriteOnly));
        REQUIRE(file.write(mono) == mono.size());
        file.close();
        const std::optional<WavContent> loaded = readWav(filePath);
        REQUIRE(loaded.has_value());
        CHECK(loaded->rate == 22050);
        REQUIRE(loaded->stereo.size() == 4);
        CHECK(loaded->stereo[0] == loaded->stereo[1]);
        CHECK(loaded->stereo[0] == doctest::Approx(16384.0 / 32767.0));
        CHECK(loaded->stereo[3] == -1.0f);
    }

    TEST_CASE("WavFile 31d-2: read without Qt — the same as readWav; EXTENSIBLE; odd section (WL1 a)")
    {
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const std::vector<float> values = probe();
        for (const WavDepth depth : {WavDepth::Float32, WavDepth::Pcm24, WavDepth::Pcm16})
        {
            const QString filePath = QDir(tmp.path()).filePath(QStringLiteral("probe.wav"));
            REQUIRE(writeWav(filePath, values, kRate, depth).written);
            const std::optional<WavContent> withQt = readWav(filePath);
            const std::optional<WavContent> withoutQt = readWavFile(std::filesystem::path(filePath.toStdU16String()));
            REQUIRE(withQt.has_value());
            REQUIRE(withoutQt.has_value());
            CHECK(withoutQt->rate == withQt->rate);
            CHECK(withoutQt->depth == withQt->depth);
            CHECK(withoutQt->stereo == withQt->stereo);
        }
        CHECK_FALSE(readWavFile(std::filesystem::path(QDir(tmp.path()).filePath(QStringLiteral("fehlt.wav")).toStdU16String())).has_value());

        // by hand: WAVE_FORMAT_EXTENSIBLE with PCM 24 bit, before it a chunk of odd length
        std::vector<std::byte> raw;
        const auto text = [&raw](const char* s) {
            for (int i = 0; i < 4; ++i) raw.push_back(static_cast<std::byte>(s[i]));
        };
        const auto number = [&raw](std::uint32_t value, int bytes) {
            for (int i = 0; i < bytes; ++i) raw.push_back(static_cast<std::byte>((value >> (8 * i)) & 0xFF));
        };
        text("RIFF");
        number(0, 4);  // nobody reads the size
        text("WAVE");
        text("fmt ");
        number(40, 4);
        number(0xFFFE, 2);
        number(2, 2);
        number(48000, 4);
        number(48000 * 6, 4);
        number(6, 2);
        number(24, 2);
        number(22, 2);  // length of the extension
        number(24, 2);  // valid bits
        number(3, 4);   // layout of the channels
        number(1, 2);   // subtype PCM, plus 14 bytes of the GUID
        for (int i = 0; i < 14; ++i) raw.push_back(std::byte{0});
        text("LIST");
        number(3, 4);
        number(0x414141, 3);
        raw.push_back(std::byte{0});  // padding byte after an odd length
        text("data");
        number(12, 4);
        number(0x7FFFFF, 3);  // left +1
        number(0x800001, 3);  // right −1
        number(0x400000, 3);  // left +0.5
        number(0xC00000, 3);  // right −0.5 (exactly −2^22)
        const std::optional<WavContent> extended = readWavBytes(raw);
        REQUIRE(extended.has_value());
        CHECK(extended->rate == 48000);
        CHECK(extended->depth == WavDepth::Pcm24);
        REQUIRE(extended->stereo.size() == 4);
        CHECK(extended->stereo[0] == 1.0f);
        CHECK(extended->stereo[1] == -1.0f);
        CHECK(extended->stereo[2] == doctest::Approx(4194304.0 / 8388607.0));
        CHECK(extended->stereo[3] == doctest::Approx(-4194304.0 / 8388607.0));

        // truncated or foreign: nothing
        CHECK_FALSE(readWavBytes(std::span(raw).first(11)).has_value());
        CHECK_FALSE(readWavBytes(std::span(raw).first(60)).has_value());  // without data
        std::vector<std::byte> foreign = raw;
        foreign[20] = std::byte{2};  // Format 2 (ADPCM)
        foreign[44] = std::byte{2};  // the subtype too
        CHECK_FALSE(readWavBytes(foreign).has_value());
    }

    TEST_CASE("WavFile 30b: the BassEngine reads all three kinds (only with an output device)")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};
        BassEngine engine;
        if (!engine.initialize())
        {
            MESSAGE("no output device: reading back through BASS is not checked (" << engine.getLastError().toStdString() << ")");
            return;
        }
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const std::vector<float> values = probe();
        const struct
        {
            WavDepth depth;
            const char* name;
            double limit;
        } kinds[] = {// BASS reads PCM with 1/32768 (1/8388608), writing uses 32767 (8388607) as since
                     // 11b: plus half an LSB of rounding — together at most one and a half LSB
                     {WavDepth::Float32, "f32.wav", 1e-7},
                     {WavDepth::Pcm24, "p24.wav", 1.5 / 8388607.0},
                     {WavDepth::Pcm16, "p16.wav", 1.5 / 32767.0}};
        for (const auto& kind : kinds)
        {
            const std::string name = kind.name;
            CAPTURE(name);
            const QString filePath = QDir(tmp.path()).filePath(QString::fromLatin1(kind.name));
            REQUIRE(writeWav(filePath, values, kRate, kind.depth).written);
            const std::vector<float> loaded = engine.decodeStereo(filePath, kRate, 30.0);
            REQUIRE(loaded.size() == values.size());
            const double deviation = largestDeviation(loaded, values);
            MESSAGE(name << " through the BassEngine: largest deviation " << deviation);
            CHECK(deviation <= kind.limit);
        }
    }
}
