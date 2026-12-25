/**
 ****************************************************************************************
 * @file   test_LoopTimeStretcher.cpp
 * @brief  Loop, stage 15f: duration and pitch behind `lumi::loop::TimeStretcher`
 *         (docs/audio/Loop_Konzept.md §4p, decision Patrik WV6 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without sound, without engine, without a Qt application. Every case runs against every implementation from
 * `timeStretcherImplementations()` (memory "Externals austauschbar einbinden"). Measured on the
 * computed tone: the frequency via zero crossings in the middle (the edges carry the
 * settling in and out of the method), the level as RMS value.
 *
 * - Pitch: +12, −12, +7 and 0 semitones on a sine, the length stays — only for
 *   implementations without formant preservation (with it the level follows the envelope, a sine does not stay a
 *   sine of the new pitch); on a sound with overtones for every one (stage 15h), measured with
 *   pYIN.
 * - Duration: twice and half as long, the pitch stays.
 * - A curve per block: first 0, then +7 semitones, on the sound with overtones.
 * - Computed twice is bit for bit the same; short and empty sounds.
 * - Reference values `werte/dehner_bezug.txt` (the default) and `werte/dehner_bezug_<name>.txt` (every
 *   further implementation, stage 15h) — both compilers check against the same file; anew with
 *   `LUMIVIZ_TIME_STRETCHER_REFERENCE_WRITE=1` (writes all).
 * - Compute time (reports only numbers).
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "loop/TimeStretcher.hpp"
#include "loop/PYin.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <QTextStream>

#include <chrono>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <numbers>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 48000;

/// A sine in both channels.
std::vector<float> sine(double hz, std::int64_t frames, double level = 0.5)
{
    std::vector<float> d(static_cast<std::size_t>(2 * frames));
    for (std::int64_t i = 0; i < frames; ++i)
    {
        const auto w = static_cast<float>(level * std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / kRate));
        d[static_cast<std::size_t>(2 * i)] = w;
        d[static_cast<std::size_t>(2 * i + 1)] = w;
    }
    return d;
}

/// The frequency on the left between the samples `from` and `to`: rising zero crossings,
/// located linearly between the samples.
double frequency(const std::vector<float>& d, std::int64_t from, std::int64_t to)
{
    double first = -1.0;
    double last = -1.0;
    int crossings = 0;
    for (std::int64_t i = from + 1; i < to; ++i)
    {
        const double a = d[static_cast<std::size_t>(2 * (i - 1))];
        const double b = d[static_cast<std::size_t>(2 * i)];
        if (a < 0.0 && b >= 0.0)
        {
            const double t = static_cast<double>(i - 1) + a / (a - b);
            if (first < 0.0) first = t;
            last = t;
            ++crossings;
        }
    }
    if (crossings < 2) return 0.0;
    return (crossings - 1) * kRate / (last - first);
}

/// The RMS value on the left between `from` and `to`.
double effective(const std::vector<float>& d, std::int64_t from, std::int64_t to)
{
    double sum = 0.0;
    for (std::int64_t i = from; i < to; ++i) sum += static_cast<double>(d[static_cast<std::size_t>(2 * i)]) * d[static_cast<std::size_t>(2 * i)];
    return std::sqrt(sum / static_cast<double>(to - from));
}

const auto constant = [](double ht) { return [ht](std::int64_t) { return ht; }; };

/// A sound with overtones (stage 15h): all partials below 6 kHz with 1 / k, in both channels.
std::vector<float> overtones(double hz, std::int64_t frames, double level = 0.2)
{
    std::vector<float> d(static_cast<std::size_t>(2 * frames));
    for (std::int64_t i = 0; i < frames; ++i)
    {
        double w = 0.0;
        for (int k = 1; k * hz < 6000.0; ++k)
            w += std::sin(2.0 * std::numbers::pi * k * hz * static_cast<double>(i) / kRate) / k;
        d[static_cast<std::size_t>(2 * i)] = static_cast<float>(level * w);
        d[static_cast<std::size_t>(2 * i + 1)] = static_cast<float>(level * w);
    }
    return d;
}

/// The fundamental between `from` and `to` with pYIN: the median of the sung frames.
double rootNote(const std::vector<float>& d, std::int64_t from, std::int64_t to)
{
    const std::vector<float> piece(d.begin() + static_cast<std::ptrdiff_t>(2 * from), d.begin() + static_cast<std::ptrdiff_t>(2 * to));
    std::vector<float> hz;
    for (const float f : measurePitchContour(piece, kRate).hz)
        if (f > 0.0f) hz.push_back(f);
    if (hz.empty()) return 0.0;
    std::nth_element(hz.begin(), hz.begin() + static_cast<std::ptrdiff_t>(hz.size() / 2), hz.end());
    return hz[hz.size() / 2];
}

/// Numbers in [−1, 1), the same on every computer (SplitMix64).
std::vector<float> whiteNoise(std::int64_t frames, std::uint64_t seed)
{
    std::vector<float> d(static_cast<std::size_t>(2 * frames));
    for (float& w : d)
    {
        seed += 0x9E3779B97F4A7C15ull;
        std::uint64_t z = seed;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        z ^= z >> 31;
        w = static_cast<float>(static_cast<double>(z >> 11) / 9007199254740992.0 * 2.0 - 1.0);
    }
    return d;
}

/// The reference file of an implementation: the default `dehner_bezug.txt`, every further one
/// `dehner_bezug_<name>.txt` (lowercase letters and digits, otherwise `-`).
QString referenceFile(const TimeStretcher& u, bool defaultValue)
{
    QString file = QStringLiteral("werte/dehner_bezug.txt");
    if (!defaultValue)
    {
        QString brief;
        for (const QChar c : QString::fromStdString(u.name()).toLower())
            brief += c.isLetterOrNumber() ? c : QLatin1Char('-');
        while (brief.contains(QStringLiteral("--"))) brief.replace(QStringLiteral("--"), QStringLiteral("-"));
        file = QStringLiteral("werte/dehner_bezug_") + brief + QStringLiteral(".txt");
    }
    return testpaths::qFolder().filePath(file);
}

}  // namespace

TEST_SUITE("LoopTimeStretcher")
{
    TEST_CASE("Loop time stretcher 15f Pitch: the sine rises and falls and the length stays")
    {
        const std::int64_t n = 2 * kRate;
        const std::vector<float> in = sine(440.0, n);
        const double levelIn = effective(in, kRate / 2, 3 * kRate / 2);
        for (const auto& u : timeStretcherImplementations())
        {
            if (u->keepsFormants()) continue;  // the case with overtones covers that
            CAPTURE(u->name());
            for (const double ht : {12.0, -12.0, 7.0, 0.0})
            {
                CAPTURE(ht);
                const std::vector<float> out = u->compute(in, kRate, n, constant(ht));
                REQUIRE(out.size() == in.size());
                CHECK(frequency(out, kRate / 2, 3 * kRate / 2) == doctest::Approx(440.0 * std::pow(2.0, ht / 12.0)).epsilon(0.005));
                // the level stays within ±1.5 dB
                const double ratio = effective(out, kRate / 2, 3 * kRate / 2) / levelIn;
                CHECK(ratio > 0.84);
                CHECK(ratio < 1.19);
            }
        }
    }

    TEST_CASE("Loop time stretcher 15h Pitch: a sound with overtones rises and falls; every implementation")
    {
        const std::int64_t n = 2 * kRate;
        const std::vector<float> in = overtones(220.0, n);
        for (const auto& u : timeStretcherImplementations())
        {
            CAPTURE(u->name());
            for (const double ht : {12.0, -12.0, 7.0, 0.0})
            {
                CAPTURE(ht);
                const std::vector<float> out = u->compute(in, kRate, n, constant(ht));
                REQUIRE(out.size() == in.size());
                CHECK(rootNote(out, kRate / 2, 3 * kRate / 2) == doctest::Approx(220.0 * std::pow(2.0, ht / 12.0)).epsilon(0.005));
            }
        }
    }

    TEST_CASE("Loop time stretcher 15f Duration: twice and half as long and the pitch stays")
    {
        const std::int64_t n = 2 * kRate;
        const std::vector<float> in = sine(440.0, n);
        for (const auto& u : timeStretcherImplementations())
        {
            CAPTURE(u->name());
            const std::vector<float> longLength = u->compute(in, kRate, 2 * n, {});
            REQUIRE(longLength.size() == 2 * in.size());
            CHECK(frequency(longLength, kRate, 3 * kRate) == doctest::Approx(440.0).epsilon(0.005));
            const std::vector<float> brief = u->compute(in, kRate, n / 2, {});
            REQUIRE(brief.size() == in.size() / 2);
            CHECK(frequency(brief, kRate / 4, 3 * kRate / 4) == doctest::Approx(440.0).epsilon(0.005));
        }
    }

    TEST_CASE("Loop time stretcher 15f Curve: the pitch per block; first 0 and then +7 semitones")
    {
        // since 15h on the sound with overtones, measured with pYIN — so the case applies to every implementation
        const std::int64_t n = 2 * kRate;
        const std::vector<float> in = overtones(220.0, n);
        for (const auto& u : timeStretcherImplementations())
        {
            CAPTURE(u->name());
            std::vector<std::int64_t> asked;
            const std::vector<float> out = u->compute(in, kRate, n, [&asked](std::int64_t k) {
                asked.push_back(k);
                return k < kRate ? 0.0 : 7.0;
            });
            CHECK(rootNote(out, kRate / 5, 4 * kRate / 5) == doctest::Approx(220.0).epsilon(0.005));
            CHECK(rootNote(out, 6 * kRate / 5, 9 * kRate / 5) == doctest::Approx(220.0 * std::pow(2.0, 7.0 / 12.0)).epsilon(0.005));
            // asked once per block, in the middle of the block
            REQUIRE(!asked.empty());
            CHECK(asked.front() == kTimeStretcherBlock / 2);
            CHECK(asked.size() == static_cast<std::size_t>((n + kTimeStretcherBlock - 1) / kTimeStretcherBlock));
        }
    }

    TEST_CASE("Loop time stretcher 15f Same: twice bit for bit; short and empty sounds")
    {
        const std::vector<float> in = whiteNoise(kRate / 2, 7);
        for (const auto& u : timeStretcherImplementations())
        {
            CAPTURE(u->name());
            const auto curve = [](std::int64_t k) { return 3.0 * std::sin(static_cast<double>(k) / 4000.0); };
            CHECK(u->compute(in, kRate, kRate / 2, curve) == u->compute(in, kRate, kRate / 2, curve));
            // shorter than the latency of the method, and empty
            const std::vector<float> few = sine(1000.0, 300);
            CHECK(u->compute(few, kRate, 300, constant(5.0)).size() == 600);
            CHECK(u->compute({}, kRate, 100, {}) == std::vector<float>(200, 0.0f));
            CHECK(u->compute(few, kRate, 0, {}).empty());
        }
    }

    TEST_CASE("Loop time stretcher 15f Reference values: both compilers compute the same")
    {
        // two tones and a little noise, one second, the pitch slowly up to +5
        std::vector<float> in = sine(220.0, kRate, 0.3);
        const std::vector<float> second = sine(330.0, kRate, 0.2);
        const std::vector<float> rest = whiteNoise(kRate, 11);
        for (std::size_t i = 0; i < in.size(); ++i) in[i] += second[i] + 0.02f * rest[i];
        const auto curve = [](std::int64_t k) { return 5.0 * static_cast<double>(k) / kRate; };
        const std::vector<std::unique_ptr<TimeStretcher>> all = timeStretcherImplementations();
        for (std::size_t nr = 0; nr < all.size(); ++nr)
        {
            const TimeStretcher& u = *all[nr];
            CAPTURE(u.name());
            const QString filePath = referenceFile(u, nr == 0);
            const std::vector<float> out = u.compute(in, kRate, kRate * 5 / 4, curve);
            REQUIRE(out.size() == static_cast<std::size_t>(2 * kRate * 5 / 4));
            // the RMS value per quarter and ten individual samples, left and right
            std::vector<double> values;
            for (int v = 0; v < 5; ++v) values.push_back(effective(out, v * kRate / 4, (v + 1) * kRate / 4));
            for (int j = 1; j <= 10; ++j)
            {
                const auto i = static_cast<std::size_t>(2 * (j * 5800));
                values.push_back(out[i]);
                values.push_back(out[i + 1]);
            }
            if (qEnvironmentVariableIntValue("LUMIVIZ_TIME_STRETCHER_REFERENCE_WRITE") == 1)
            {
                QFile file(filePath);
                REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
                QTextStream writer(&file);
                writer.setRealNumberPrecision(12);
                writer << "# " << QString::fromStdString(u.name())
                        << ": 220 + 330 Hz und Rauschen, 1 s auf 1,25 s, Tonhoehe 0 bis +5 Halbtoene - geschrieben von "
                           "test_LoopDehner.cpp (LUMIVIZ_TIME_STRETCHER_REFERENCE_WRITE=1)\n";
                writer << "# fuenf Effektivwerte je Viertelsekunde, dann zehnmal links und rechts an 5800 j\n";
                for (const double w : values) writer << w << '\n';
                MESSAGE(QFileInfo(filePath).fileName().toStdString() << " written anew");
                continue;
            }
            QFile file(filePath);
            REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly | QIODevice::Text),
                            QFileInfo(filePath).fileName().toStdString() << " missing — write it with LUMIVIZ_TIME_STRETCHER_REFERENCE_WRITE=1");
            std::vector<double> reference;
            while (!file.atEnd())
            {
                const QString row = QString::fromUtf8(file.readLine()).trimmed();
                if (row.isEmpty() || row.startsWith(QLatin1Char('#'))) continue;
                reference.push_back(row.toDouble());
            }
            REQUIRE(reference.size() == values.size());
            for (std::size_t i = 0; i < values.size(); ++i)
            {
                CAPTURE(i);
                CHECK(values[i] == doctest::Approx(reference[i]).epsilon(1e-5).scale(0.3));
            }
        }
    }

    TEST_CASE("Loop time stretcher 15f Compute time (reports numbers only)")
    {
        const std::vector<float> in = sine(440.0, 10 * kRate);
        for (const auto& u : timeStretcherImplementations())
        {
            const auto start = std::chrono::steady_clock::now();
            const std::vector<float> out = u->compute(in, kRate, 10 * kRate, constant(3.0));
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            CHECK(out.size() == in.size());
            MESSAGE(u->name() << ": 10 s stereo, +3 semitones, in " << ms << " ms (" << ms / 100.0 << " % of real time)");
        }
    }
}
