/**
 ****************************************************************************************
 * @file   test_LoopPYin.cpp
 * @brief  Loop, stage 15g: the pitch contour with pYIN (Mauch & Dixon 2014) and its cache
 *         (docs/audio/Loop_Konzept.md §4p, decisions by Patrik WV6 a, WV8 a, GA1 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Measured on computed tones with a known contour (three partials, so that it sounds like a voice
 * and YIN has to work): a held tone between silence, gliding over an octave,
 * vibrato, a tone with a weak fundamental (octave errors), the same times at 48 kHz, equal
 * twice. The cache: file round trip, measured once per file, changed
 * content is measured anew. The compute time only reports numbers.
 *
 * **Measurement case on real singing (GA1 a):** with `LUMIVIZ_VOCADITO=<folder of vocadito>` pYIN
 * measures all 40 excerpts with the three distributions of the paper against the annotated
 * pitch and writes the report to
 * `docs/modellierung/wave-clips/proben/S170_pyin_vocadito.md` (since PY2 a; the status before in
 * `S169_pyin_vocadito.md`). Without the variable it reports that and checks nothing.
 *
 * **Dip rule (PY2 a, S170):** a computed sound whose half period lies above the HMM
 * (soprano at 440 Hz) is detected as sung.
 ****************************************************************************************
 */

#include <doctest.h>

#include "audio/WavFile.hpp"
#include "loop/PYin.hpp"
#include "loop/PitchCache.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextStream>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <numbers>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

/// A tone following a contour of the frequency (`hz(t)` in s), three partials with `parts`, in
/// both channels; before and after it `silence` seconds of silence.
std::vector<float> tone(const std::function<double(double)>& hz, double seconds, int rate = kRate,
                       std::array<double, 3> parts = {1.0, 0.5, 0.3}, double silence = 0.0)
{
    const auto front = static_cast<std::int64_t>(silence * rate);
    const auto n = static_cast<std::int64_t>(seconds * rate);
    std::vector<float> d(static_cast<std::size_t>(2 * (n + 2 * front)), 0.0f);
    double phase = 0.0;
    for (std::int64_t i = 0; i < n; ++i)
    {
        phase += 2.0 * std::numbers::pi * hz(static_cast<double>(i) / rate) / rate;
        const double w = 0.3 * (parts[0] * std::sin(phase) + parts[1] * std::sin(2.0 * phase) + parts[2] * std::sin(3.0 * phase));
        d[static_cast<std::size_t>(2 * (front + i))] = static_cast<float>(w);
        d[static_cast<std::size_t>(2 * (front + i) + 1)] = static_cast<float>(w);
    }
    return d;
}

double cent(double actual, double target)
{
    return 1200.0 * std::log2(actual / target);
}

/// The errors in cents over the frames with time in [from, to), against `target(t)`; frames without a tone count in
/// `missing`.
struct Deviation
{
    std::vector<double> cent;
    int missing = 0;
    [[nodiscard]] double median() const
    {
        std::vector<double> c = cent;
        std::sort(c.begin(), c.end());
        return c.empty() ? 1e9 : c[c.size() / 2];
    }
    [[nodiscard]] double largest() const { return cent.empty() ? 1e9 : *std::max_element(cent.begin(), cent.end()); }
};

Deviation deviation(const PitchContour& v, double from, double to, const std::function<double(double)>& target)
{
    Deviation a;
    for (std::size_t k = 0; k < v.hz.size(); ++k)
    {
        const double t = v.timeS(k);
        if (t < from || t >= to) continue;
        if (v.hz[k] <= 0.0f)
            ++a.missing;
        else
            a.cent.push_back(std::abs(cent(v.hz[k], target(t))));
    }
    return a;
}

}  // namespace

TEST_SUITE("LoopPYin")
{
    TEST_CASE("Loop PYin 15g Candidates: the fundamental with the greatest probability")
    {
        const std::vector<float> stereo = tone([](double) { return 220.0; }, 0.5);
        std::vector<double> mono(stereo.size() / 2);
        for (std::size_t i = 0; i < mono.size(); ++i) mono[i] = stereo[2 * i];
        const std::vector<PYinCandidate> k = pyinCandidates(mono, kRate, kRate / 4);
        REQUIRE(!k.empty());
        const auto best = std::max_element(k.begin(), k.end(), [](const auto& a, const auto& b) { return a.p < b.p; });
        CHECK(std::abs(cent(best->hz, 220.0)) < 2.0);
        double sum = 0.0;
        for (const auto& c : k) sum += c.p;
        CHECK(sum > 0.9);  // a clear tone: almost everything voiced
        CHECK(sum <= 1.0 + 1e-9);
        CHECK(pyinStepHz(0) == doctest::Approx(55.0));
        CHECK(pyinStepHz(479) == doctest::Approx(55.0 * std::pow(2.0, 479.0 / 120.0)));
    }

    TEST_CASE("Loop PYin 15g Contour: a held tone between silence")
    {
        const std::vector<float> stereo = tone([](double) { return 196.0; }, 1.0, kRate, {1.0, 0.5, 0.3}, 0.5);
        const PitchContour v = measurePitchContour(stereo, kRate);
        CHECK(v.rate == kRate);
        CHECK(v.step == 256);
        CHECK(v.hz.size() == static_cast<std::size_t>((stereo.size() / 2 + 255) / 256));
        CHECK(v.timeS(172) == doctest::Approx(172.0 * 256.0 / kRate));
        // within the tone (one frame distance to the edges): sung, to a few cents
        const Deviation im = deviation(v, 0.55, 1.45, [](double) { return 196.0; });
        CHECK(im.missing == 0);
        CHECK(im.largest() < 5.0);
        // in the silence: not sung
        int loudness = 0;
        for (std::size_t k = 0; k < v.hz.size(); ++k)
            if ((v.timeS(k) < 0.45 || v.timeS(k) > 1.55) && v.hz[k] > 0.0f) ++loudness;
        CHECK(loudness == 0);
    }

    TEST_CASE("Loop PYin 15g Gliding and vibrato: the contour follows")
    {
        // one octave in 1 s, uniform in cents
        const auto glide = [](double t) { return 220.0 * std::pow(2.0, std::clamp(t - 0.25, 0.0, 1.0)); };
        const PitchContour g = measurePitchContour(tone(glide, 1.5), kRate);
        const Deviation ag = deviation(g, 0.1, 1.4, glide);
        CHECK(ag.missing == 0);
        CHECK(ag.median() < 5.0);
        CHECK(ag.largest() < 30.0);
        // Vibrato: ±50 cents at 5.5 Hz around 330 Hz
        const auto vibrato = [](double t) { return 330.0 * std::pow(2.0, 0.5 / 12.0 * std::sin(2.0 * std::numbers::pi * 5.5 * t)); };
        const PitchContour vb = measurePitchContour(tone(vibrato, 1.5), kRate);
        const Deviation av = deviation(vb, 0.1, 1.4, vibrato);
        CHECK(av.missing == 0);
        CHECK(av.median() < 10.0);
        CHECK(av.largest() < 40.0);
    }

    TEST_CASE("Loop PYin 15g Octave: a weak fundamental stays the fundamental")
    {
        // the second partial three times as strong as the first
        const std::vector<float> stereo = tone([](double) { return 150.0; }, 1.0, kRate, {0.3, 1.0, 0.5});
        const PitchContour v = measurePitchContour(stereo, kRate);
        const Deviation a = deviation(v, 0.1, 0.9, [](double) { return 150.0; });
        CHECK(a.missing == 0);
        CHECK(a.largest() < 5.0);
    }

    TEST_CASE("Loop PYin PY2 a Valley rule: the half period above the HMM does not mute the frame")
    {
        // 440 Hz, the second partial ten times as strong: d′ has a deep dip at half the period
        // (880 Hz, above the topmost level 875 Hz) — searched from τ = 2, every frame counted as unvoiced
        const std::vector<float> stereo = tone([](double) { return 440.0; }, 1.0, kRate, {0.1, 1.0, 0.0});
        const PitchContour v = measurePitchContour(stereo, kRate);
        const Deviation a = deviation(v, 0.1, 0.9, [](double) { return 440.0; });
        CHECK(a.missing == 0);
        CHECK(a.largest() < 5.0);
    }

    TEST_CASE("Loop PYin 15g Rate and repeat: 48 kHz measures the same times; twice the same")
    {
        const auto glide = [](double t) { return 180.0 * std::pow(2.0, 0.5 * t); };
        const PitchContour a = measurePitchContour(tone(glide, 1.0, 48000), 48000);
        CHECK(a.step == 279);  // 256 · 48 000 / 44 100, rounded
        const Deviation from = deviation(a, 0.1, 0.9, glide);
        CHECK(from.missing == 0);
        CHECK(from.median() < 5.0);
        CHECK(measurePitchContour(tone(glide, 1.0, 48000), 48000) == a);
        CHECK(measurePitchContour({}, kRate).hz.empty());
    }

    TEST_CASE("Loop PYin 15g Cache: measured once per file; remembered under the content")
    {
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        setPitchFolderForTests(folder.filePath(QStringLiteral("pitch")));
        forgetPitchContours();
        const QString wav = folder.filePath(QStringLiteral("stimme.wav"));
        const std::vector<float> stereo = tone([](double) { return 247.0; }, 0.5);
        REQUIRE(lumi::audio::writeWav(wav, stereo, kRate, lumi::audio::WavDepth::Float32).written);
        int called = 0;
        const Decoder decoder = [&called](const QString& filePath, int, double) {
            ++called;
            const auto content = lumi::audio::readWav(filePath);
            return content ? content->stereo : std::vector<float>{};
        };
        const auto first = pitchContourOf(wav, decoder, kRate);
        REQUIRE(first.has_value());
        CHECK(called == 1);
        CHECK(*first == measurePitchContour(stereo, kRate));
        // the file in the folder pitch, under the fingerprint
        const QByteArray fingerprint = pitchFingerprint(wav);
        CHECK(fingerprint.size() == 40);
        const QString rememberedFile = QDir(folder.filePath(QStringLiteral("pitch"))).filePath(QString::fromLatin1(fingerprint) + QStringLiteral(".lvpitch"));
        CHECK(QFileInfo::exists(rememberedFile));
        CHECK(readPitchContour(rememberedFile) == first);
        // once more: from memory, then (after forgetting) from the file
        CHECK(pitchContourOf(wav, decoder, kRate) == first);
        forgetPitchContours();
        CHECK(pitchContourOf(wav, decoder, kRate) == first);
        CHECK(called == 1);
        // renamed: the same content, no new measuring; changed: anew
        const QString different = folder.filePath(QStringLiteral("umbenannt.wav"));
        REQUIRE(QFile::copy(wav, different));
        CHECK(pitchFingerprint(different) == fingerprint);
        REQUIRE(lumi::audio::writeWav(wav, tone([](double) { return 330.0; }, 0.5), kRate, lumi::audio::WavDepth::Float32).written);
        CHECK(pitchFingerprint(wav) != fingerprint);
        (void)pitchContourOf(wav, decoder, kRate);
        CHECK(called == 2);
        // a broken file does not count
        QFile broken(rememberedFile);
        REQUIRE(broken.open(QIODevice::WriteOnly | QIODevice::Truncate));
        broken.write("LVPITCHxx");
        broken.close();
        CHECK_FALSE(readPitchContour(rememberedFile).has_value());
        CHECK_FALSE(pitchContourOf(folder.filePath(QStringLiteral("fehlt.wav")), decoder, kRate).has_value());
        forgetPitchContours();
        setPitchFolderForTests(QString());
    }

    TEST_CASE("Loop PYin 15g Compute time (reports numbers only)")
    {
        const auto glide = [](double t) { return 200.0 * std::pow(2.0, 0.1 * std::sin(t)); };
        const std::vector<float> stereo = tone(glide, 30.0);
        const auto start = std::chrono::steady_clock::now();
        const PitchContour v = measurePitchContour(stereo, kRate);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        CHECK(!v.hz.empty());
        MESSAGE("pYIN: 30 s at 44.1 kHz in " << ms << " ms (" << ms / 300.0 << " % of real time)");
    }

    TEST_CASE("Loop PYin 15g Measurement case on vocadito (LUMIVIZ_VOCADITO)")
    {
        const QString root = qEnvironmentVariable("LUMIVIZ_VOCADITO");
        if (root.isEmpty())
        {
            MESSAGE("LUMIVIZ_VOCADITO not set — the measurement case on real singing does not run");
            return;
        }
        struct Number
        {
            long long sung = 0, hit50 = 0, hit100 = 0, detected = 0, muted = 0, falseAlarm = 0, octave = 0, both = 0;
        };
        const auto evaluate = [](Number& z, const PitchContour& v, const std::vector<double>& target, int offset) {
            for (std::size_t k = 0; k < target.size(); ++k)
            {
                const auto i = static_cast<std::int64_t>(k) + offset;
                const double actual = i >= 0 && i < static_cast<std::int64_t>(v.hz.size()) ? v.hz[static_cast<std::size_t>(i)] : 0.0;
                if (target[k] > 0.0)
                {
                    ++z.sung;
                    if (actual > 0.0)
                    {
                        ++z.detected;
                        ++z.both;
                        const double c = cent(actual, target[k]);
                        if (std::abs(c) <= 50.0) ++z.hit50;
                        if (std::abs(c) <= 100.0) ++z.hit100;
                        const double rest = std::abs(c - 1200.0 * std::round(c / 1200.0));
                        if (std::abs(c) > 600.0 && rest <= 50.0) ++z.octave;
                    }
                }
                else
                {
                    ++z.muted;
                    if (actual > 0.0) ++z.falseAlarm;
                }
            }
        };
        const auto share = [](long long a, long long b) { return b > 0 ? 100.0 * static_cast<double>(a) / static_cast<double>(b) : 0.0; };
        QString report;
        QTextStream b(&report);
        b << "# pYIN an vocadito (S170, nach PY2 a — Talregel in Stufe 1)\n\n"
          << "Seit PY2 a nimmt Stufe 1 je Schwelle das erste Tal von d′ im Bereich des HMM (wie librosa `pyin`); "
             "der Stand davor steht in `S169_pyin_vocadito.md`.\n\n"
          << "Geschrieben von `test_LoopPYin.cpp` (Fall „Messfall an vocadito“, `LUMIVIZ_VOCADITO`). Quelle: vocadito, "
             "Zenodo 5578807, CC BY 4.0 (`docs/modellierung/wave-clips/daten/Vocadito_Zenodo5578807/HERKUNFT.md`). "
             "Rahmen 2048, Schritt 256 bei 44,1 kHz — dasselbe Raster wie die Beschriftung; Rahmen k ist um k · 256 "
             "zentriert. Gemessen gegen `Annotations/F0` (0 Hz = nicht gesungen).\n\n"
          << "- **RPA 50 / 100:** Anteil der gesungenen Rahmen, die gesungen erkannt sind und auf 50 / 100 Cent stimmen "
             "(100 Cent: das Mass des Papers, „within one semitone“).\n"
          << "- **Erkannt:** gesungen erkannt unter den gesungenen; **Fehlalarm:** gesungen erkannt unter den stummen.\n"
          << "- **Oktave:** unter den beiderseits gesungenen Rahmen der Anteil mit einer ganzen Oktave daneben (±50 Cent).\n\n";
        const std::array<double, 3> mean{0.10, 0.15, 0.20};
        std::array<Number, 3> total{};
        double ms = 0.0;
        double seconds = 0.0;
        std::array<long long, 7> offsetHits{};
        long long offsetSung = 0;
        b << "| Ausschnitt | Dauer s | RPA 50 % (0,10 / 0,15 / 0,20) | RPA 100 % | Erkannt % | Fehlalarm % | Oktave % |\n"
          << "|---|---|---|---|---|---|---|\n";
        for (int n = 1; n <= 40; ++n)
        {
            const QString wav = QDir(root).filePath(QStringLiteral("Audio/vocadito_%1.wav").arg(n));
            const auto content = lumi::audio::readWav(wav);
            REQUIRE_MESSAGE(content.has_value(), wav.toStdString());
            REQUIRE(content->rate == 44100);
            QFile f0(QDir(root).filePath(QStringLiteral("Annotations/F0/vocadito_%1_f0.csv").arg(n)));
            REQUIRE(f0.open(QIODevice::ReadOnly | QIODevice::Text));
            std::vector<double> target;
            while (!f0.atEnd())
            {
                const QStringList parts = QString::fromUtf8(f0.readLine()).trimmed().split(QLatin1Char(','));
                if (parts.size() == 2) target.push_back(parts[1].toDouble());
            }
            const double duration = static_cast<double>(content->stereo.size() / 2) / content->rate;
            seconds += duration;
            std::array<Number, 3> here{};
            for (std::size_t m = 0; m < mean.size(); ++m)
            {
                PYinSettings e;
                e.thresholdMean = mean[m];
                const auto start = std::chrono::steady_clock::now();
                const PitchContour v = measurePitchContour(content->stereo, content->rate, e);
                ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
                evaluate(here[m], v, target, 0);
                evaluate(total[m], v, target, 0);
                if (m == 0)
                    for (int d = -3; d <= 3; ++d)
                    {
                        Number z;
                        evaluate(z, v, target, d);
                        offsetHits[static_cast<std::size_t>(d + 3)] += z.hit50;
                        if (d == 0) offsetSung += z.sung;
                    }
            }
            b << "| " << n << " | " << QString::number(duration, 'f', 1) << " | "
              << QString::number(share(here[0].hit50, here[0].sung), 'f', 1) << " / "
              << QString::number(share(here[1].hit50, here[1].sung), 'f', 1) << " / "
              << QString::number(share(here[2].hit50, here[2].sung), 'f', 1) << " | "
              << QString::number(share(here[0].hit100, here[0].sung), 'f', 1) << " | "
              << QString::number(share(here[0].detected, here[0].sung), 'f', 1) << " | "
              << QString::number(share(here[0].falseAlarm, here[0].muted), 'f', 1) << " | "
              << QString::number(share(here[0].octave, here[0].both), 'f', 2) << " |\n";
        }
        b << "\n(je Ausschnitt RPA 100, Erkannt, Fehlalarm und Oktave mit Mittelwert 0,10)\n\n## Gesamt\n\n"
          << "| Mittelwert der Schwellen | RPA 50 % | RPA 100 % | Erkannt % | Fehlalarm % | Oktave % | Praezision % | F % |\n"
          << "|---|---|---|---|---|---|---|---|\n";
        for (std::size_t m = 0; m < mean.size(); ++m)
        {
            const Number& z = total[m];
            // as in the paper (§3.1, measure 100 cents): precision = correct among all detected as sung, F = 2PR / (P + R)
            const double precision = share(z.hit100, z.detected + z.falseAlarm);
            const double recall = share(z.hit100, z.sung);
            const double f = precision + recall > 0.0 ? 2.0 * precision * recall / (precision + recall) : 0.0;
            b << "| " << QString::number(mean[m], 'f', 2) << " | " << QString::number(share(z.hit50, z.sung), 'f', 2) << " | "
              << QString::number(recall, 'f', 2) << " | " << QString::number(share(z.detected, z.sung), 'f', 2)
              << " | " << QString::number(share(z.falseAlarm, z.muted), 'f', 2) << " | " << QString::number(share(z.octave, z.both), 'f', 3)
              << " | " << QString::number(precision, 'f', 2) << " | " << QString::number(f, 'f', 2) << " |\n";
        }
        b << "\nRahmen gesungen / stumm laut Beschriftung: " << total[0].sung << " / " << total[0].muted << "\n";
        b << "\n## Versatz der Rahmen (Gegenprobe der Zeiten, Mittelwert 0,10)\n\nRPA 50 %, wenn die Messung um d Rahmen "
             "gegen die Beschriftung verschoben wird — der Gipfel muss bei 0 liegen:\n\n| d | ";
        for (int d = -3; d <= 3; ++d) b << d << " | ";
        b << "\n|---|---|---|---|---|---|---|---|\n| RPA 50 % | ";
        for (int d = -3; d <= 3; ++d) b << QString::number(share(offsetHits[static_cast<std::size_t>(d + 3)], offsetSung), 'f', 2) << " | ";
        b << "\n\n**Rechenzeit:** " << QString::number(ms / 1000.0, 'f', 1) << " s fuer 3 × " << QString::number(seconds, 'f', 1)
          << " s Ton (" << QString::number(ms / (30.0 * seconds), 'f', 2) << " % der Echtzeit je Messung), Build siehe Lauf.\n";
        b.flush();

        const QString target = QDir(QFileInfo(QString::fromLocal8Bit(__FILE__)).absolutePath())
                                 .filePath(QStringLiteral("../../../docs/modellierung/wave-clips/proben/S170_pyin_vocadito.md"));
        QDir().mkpath(QFileInfo(target).absolutePath());
        QFile out(target);
        REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
        out.write(report.toUtf8());
        MESSAGE("report: " << QFileInfo(target).canonicalFilePath().toStdString());
        MESSAGE(report.section(QStringLiteral("## Gesamt"), 1).toStdString());
        CHECK(total[0].sung > 0);
    }
}
