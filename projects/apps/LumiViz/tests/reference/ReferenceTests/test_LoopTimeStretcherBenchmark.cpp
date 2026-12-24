/**
 ****************************************************************************************
 * @file   test_LoopTimeStretcherBenchmark.cpp
 * @brief  Loop, stage 15h: TD-PSOLA and the benchmark of the time stretchers on computed voices
 *         (docs/audio/Loop_Konzept.md §4p, decision Patrik WV6 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without sound, without the engine, without a Qt application. **Computed voices** with known formants: a
 * Rosenberg pulse (Rosenberg 1971, opening 40 %, closing 16 % of the period), differentiated (the
 * radiation at the mouth), through three resonators in series (F1–F3 after Peterson & Barney 1952,
 * means of men and women; bandwidth 50 Hz + 6 % of the frequency — set by Claude).
 *
 * Measured per voice, pitch and conversion — **without pYIN**, so that the benchmark does not measure with
 * what it checks in PSOLA:
 * - **Error of the target pitch** in cents: every 20 ms the fundamental in the result against that in the sound times
 *   β, both as the sum of the partials in the spectrum (2048 values, ±100 cents around the known tone), the
 *   median of the magnitude in the middle.
 * - **Envelope:** the levels of the partials (power in the band ±f0/4, one second, Hann) up to 4.5 kHz
 *   against the envelope of the sound at the same frequency (linear between its partials), without the
 *   mean offset — RMS value in dB.
 * - **Formant position** F1 and F2: the highest partial between the midpoints to the neighboring formants,
 *   refined parabolically, in the result against the sound in percent (only at a peak).
 * - **Level** against the sound, and **level against the envelope** (the power of the new partials
 *   against the one that the envelope of the sound predicts there), in dB.
 * - **Side noise:** power outside the bands around the partials against the whole, in dB.
 * - **Compute time** in percent of real time.
 *
 * The permanent case checks PSOLA on two voices and ±5 semitones, and that the benchmark
 * recognizes Signalsmith without formant preservation as such. **The full benchmark** with
 * `LUMIVIZ_PRUEFSTEIN_15H=<Ordner>`: eight voices, six pitches and one stretch, every
 * conversion, plus Signalsmith with formant preservation (`timeStretcherSignalsmithFormants`); writes `pruefstein.md`
 * and the listening samples there; with `LUMIVIZ_VOCADITO=<Ordner von vocadito>` two real voices as listening samples
 * in addition. ****************************************************************************************
 */

#include <doctest.h>

#include "audio/WavFile.hpp"
#include "loop/Recording.hpp"  // writeWav
#include "loop/TimeStretcher.hpp"
#include "InstrumentCore/Fft.hpp"
#include "loop/PYin.hpp"
#include "loop/Psola.hpp"

#include <QDir>
#include <QFile>
#include <QString>
#include <QTextStream>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <map>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 48000;
constexpr double kEnvelopeToHz = 4500.0;

struct Voice
{
    const char* name;
    double f0;
    std::array<double, 3> formants;
    double vibratoCent = 0.0;  ///< Excursion, 5.5 Hz
};

/// Peterson & Barney 1952, Tab. II (means): men /a/ 730, 1090, 2440; /i/ 270, 2290,
/// 3010; women /a/ 850, 1220, 2810; /u/ 370, 950, 2670.
const std::array<Voice, 8> kVoices{{
    {"man_a_110", 110.0, {730.0, 1090.0, 2440.0}},
    {"man_i_130", 130.0, {270.0, 2290.0, 3010.0}},
    {"woman_a_220", 220.0, {850.0, 1220.0, 2810.0}},
    {"woman_u_262", 262.0, {370.0, 950.0, 2670.0}},
    {"woman_a_330", 330.0, {850.0, 1220.0, 2810.0}},
    {"woman_i_392", 392.0, {310.0, 2790.0, 3310.0}},
    {"woman_a_440", 440.0, {850.0, 1220.0, 2810.0}},
    {"man_a_165_vibrato", 165.0, {730.0, 1090.0, 2440.0}, 40.0},
}};

/// The share of frames that pYIN finds sung (the voice sings throughout).
double sungPercent(const std::vector<float>& d)
{
    const PitchContour v = measurePitchContour(d, kRate);
    std::size_t sung = 0;
    for (const float f : v.hz) sung += f > 0.0f ? 1 : 0;
    return v.hz.empty() ? 0.0 : 100.0 * static_cast<double>(sung) / static_cast<double>(v.hz.size());
}

/// The voice, `frames` long, mono on both sides, peak 0.5.
std::vector<float> voice(const Voice& s, std::int64_t frames)
{
    std::vector<double> x(static_cast<std::size_t>(frames));
    double phase = 0.0;  // in periods
    double previous = 0.0;
    for (std::int64_t i = 0; i < frames; ++i)
    {
        const double t = static_cast<double>(i) / kRate;
        const double f = s.f0 * std::pow(2.0, s.vibratoCent / 1200.0 * std::sin(2.0 * std::numbers::pi * 5.5 * t));
        phase += f / kRate;
        const double p = phase - std::floor(phase);
        double flow = 0.0;  // Rosenberg: opening 0 … 0.4, closing 0.4 … 0.56
        if (p < 0.4)
            flow = 0.5 * (1.0 - std::cos(std::numbers::pi * p / 0.4));
        else if (p < 0.56)
            flow = std::cos(std::numbers::pi * (p - 0.4) / (2.0 * 0.16));
        x[static_cast<std::size_t>(i)] = flow - previous;
        previous = flow;
    }
    for (const double fz : s.formants)
    {
        const double r = std::exp(-std::numbers::pi * (50.0 + 0.06 * fz) / kRate);
        const double c = 2.0 * r * std::cos(2.0 * std::numbers::pi * fz / kRate);
        const double g = 1.0 - c + r * r;  // 1 at 0 Hz
        double y1 = 0.0;
        double y2 = 0.0;
        for (double& w : x)
        {
            const double y = g * w + c * y1 - r * r * y2;
            y2 = y1;
            y1 = y;
            w = y;
        }
    }
    double isPeak = 0.0;
    for (const double w : x) isPeak = std::max(isPeak, std::abs(w));
    std::vector<float> d(static_cast<std::size_t>(2 * frames));
    for (std::int64_t i = 0; i < frames; ++i)
        d[static_cast<std::size_t>(2 * i)] = d[static_cast<std::size_t>(2 * i + 1)] =
            static_cast<float>(0.5 * x[static_cast<std::size_t>(i)] / isPeak);
    return d;
}

double median(std::vector<double> w)
{
    if (w.empty()) return 0.0;
    std::nth_element(w.begin(), w.begin() + static_cast<std::ptrdiff_t>(w.size() / 2), w.end());
    return w[w.size() / 2];
}

/// The power spectrum of `length` samples from `from` on (left), Hann, padded to
/// `points`; bin k at k · rate / points.
struct Spectrum
{
    std::vector<double> power;
    double binHz = 0.0;

    /// The power between two frequencies (bins inclusive).
    [[nodiscard]] double band(double fromHz, double toHz) const
    {
        const auto a = static_cast<std::size_t>(std::max(0.0, std::ceil(fromHz / binHz)));
        const auto b = std::min(power.size() - 1, static_cast<std::size_t>(std::floor(toHz / binHz)));
        double s = 0.0;
        for (std::size_t k = a; k <= b; ++k) s += power[k];
        return s;
    }
    /// The magnitude at `hz`, linear between the bins (for the search for the fundamental).
    [[nodiscard]] double magnitudeAt(double hz) const
    {
        const double k = hz / binHz;
        const auto u = static_cast<std::size_t>(k);
        if (u + 1 >= power.size()) return 0.0;
        const double f = k - static_cast<double>(u);
        return (1.0 - f) * std::sqrt(power[u]) + f * std::sqrt(power[u + 1]);
    }
};

Spectrum spectrum(const std::vector<float>& d, std::int64_t from, std::int64_t length, std::size_t points)
{
    std::vector<double> x(points, 0.0);
    for (std::int64_t i = 0; i < length; ++i)
    {
        const std::int64_t j = from + i;
        if (j < 0 || 2 * j >= static_cast<std::int64_t>(d.size())) continue;
        const double w = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(length)));
        x[static_cast<std::size_t>(i)] = w * d[static_cast<std::size_t>(2 * j)];
    }
    std::vector<std::complex<double>> s(points / 2 + 1);
    lumi::core_models::fft().forward(x, s);
    Spectrum sp;
    sp.binHz = static_cast<double>(kRate) / static_cast<double>(points);
    for (const auto& c : s) sp.power.push_back(std::norm(c));
    return sp;
}

/// The fundamental near `estimate`: the sum of the magnitudes of the partials up to 3 kHz, searched ±100
/// cents in steps of 0.5 cents, refined parabolically. Independent of pYIN — the benchmark
/// must not measure with what it checks in PSOLA.
double fundamentalAt(const Spectrum& sp, double estimate)
{
    const auto sum = [&sp](double f0) {
        double s = 0.0;
        for (int h = 1; h * f0 < 3000.0; ++h) s += sp.magnitudeAt(h * f0);
        return s;
    };
    int best = 0;
    double bestValue = -1.0;
    std::vector<double> values;
    for (int c = -200; c <= 200; ++c)
    {
        values.push_back(sum(estimate * std::pow(2.0, c / 2400.0)));
        if (values.back() > bestValue)
        {
            bestValue = values.back();
            best = c;
        }
    }
    double offset = 0.0;
    const auto i = static_cast<std::size_t>(best + 200);
    if (i > 0 && i + 1 < values.size())
    {
        const double denominator = values[i - 1] - 2.0 * values[i] + values[i + 1];
        if (denominator < 0.0) offset = std::clamp(0.5 * (values[i - 1] - values[i + 1]) / denominator, -0.5, 0.5);
    }
    return estimate * std::pow(2.0, (best + offset) / 2400.0);
}

/// The fundamental of the voice at sample t of the sound (known, with vibrato).
double expectedF0(const Voice& s, double t)
{
    return s.f0 * std::pow(2.0, s.vibratoCent / 1200.0 * std::sin(2.0 * std::numbers::pi * 5.5 * t / kRate));
}

/// The error of the target pitch in cents: every 20 ms in the middle the fundamental in the result against that
/// in the sound times β (both with `fundamentalAt` over 2048 samples), median of the magnitude. When
/// stretching, sample t of the result lies at t · ratio in the sound.
double centError(const Voice& s, const std::vector<float>& in, const std::vector<float>& out, double beta)
{
    const auto n = static_cast<std::int64_t>(in.size() / 2);
    const auto outN = static_cast<std::int64_t>(out.size() / 2);
    const double ratio = static_cast<double>(n) / static_cast<double>(outN);
    std::vector<double> errorText;
    for (std::int64_t t = outN / 4; t < 3 * outN / 4; t += kRate / 50)
    {
        const double tIn = static_cast<double>(t) * ratio;
        const double f0In = fundamentalAt(spectrum(in, std::llround(tIn) - 1024, 2048, 16384), expectedF0(s, tIn));
        const double f0Out = fundamentalAt(spectrum(out, t - 1024, 2048, 16384), f0In * beta);
        errorText.push_back(std::abs(1200.0 * std::log2(f0Out / (f0In * beta))));
    }
    return median(errorText);
}

/// The partials of one second from `from` on: per partial frequency and amplitude from the power in the band
/// ±f0/4 (insensitive to a little error in the fundamental).
struct Partial
{
    double hz;
    double amplitude;
};

std::vector<Partial> partials(const Spectrum& sp, double f0, double toHz)
{
    std::vector<Partial> t;
    for (int h = 1; h * f0 < toHz; ++h) t.push_back({h * f0, std::sqrt(sp.band((h - 0.25) * f0, (h + 0.25) * f0))});
    return t;
}

double db(double a)
{
    return 20.0 * std::log10(std::max(a, 1e-12));
}

/// The envelope (dB) at `hz`, linear between the partials; NaN outside.
double envelopeAt(const std::vector<Partial>& t, double hz)
{
    for (std::size_t i = 1; i < t.size(); ++i)
        if (hz >= t[i - 1].hz && hz <= t[i].hz)
        {
            const double f = (hz - t[i - 1].hz) / (t[i].hz - t[i - 1].hz);
            return db(t[i - 1].amplitude) + f * (db(t[i].amplitude) - db(t[i - 1].amplitude));
        }
    return std::nan("");
}

/// How far the level deviates from the one the envelope of the sound predicts: the power of the
/// partials of the result against the power of the envelope at their frequencies, in dB. At 0 dB
/// a loss of level follows only from the new partials lying differently under the formants.
double levelAgainstEnvelope(const std::vector<Partial>& in, const std::vector<Partial>& out)
{
    double actual = 0.0;
    double target = 0.0;
    for (const Partial& t : out)
    {
        const double h = envelopeAt(in, t.hz);
        if (std::isnan(h)) continue;
        actual += t.amplitude * t.amplitude;
        target += std::pow(10.0, h / 10.0);
    }
    return target > 0.0 ? 10.0 * std::log10(actual / target) : std::nan("");
}

/// The error of the envelope in dB: RMS value without the mean offset.
double envelopeError(const std::vector<Partial>& in, const std::vector<Partial>& out)
{
    std::vector<double> d;
    for (const Partial& t : out)
    {
        const double h = envelopeAt(in, t.hz);
        if (!std::isnan(h)) d.push_back(db(t.amplitude) - h);
    }
    if (d.empty()) return 99.0;
    double mean = 0.0;
    for (const double w : d) mean += w;
    mean /= static_cast<double>(d.size());
    double sum = 0.0;
    for (const double w : d) sum += (w - mean) * (w - mean);
    return std::sqrt(sum / static_cast<double>(d.size()));
}

/// The position of formant i: the highest partial between the midpoints to the neighboring formants
/// (below F1 from 0.6 · F1), parabolic in dB over its neighbors. 0 = cannot be measured (no
/// peak: the highest is smaller than a neighbor outside the range, or without neighbors).
double formant(const std::vector<Partial>& t, const std::array<double, 3>& f, std::size_t i)
{
    const double bottom = i == 0 ? 0.6 * f[0] : 0.5 * (f[i - 1] + f[i]);
    const double top = i + 1 < f.size() ? 0.5 * (f[i] + f[i + 1]) : 1.3 * f[i];
    std::size_t best = t.size();
    for (std::size_t k = 0; k < t.size(); ++k)
        if (t[k].hz >= bottom && t[k].hz <= top && (best == t.size() || t[k].amplitude > t[best].amplitude)) best = k;
    if (best == t.size() || best == 0 || best + 1 >= t.size()) return 0.0;
    if (t[best - 1].amplitude > t[best].amplitude || t[best + 1].amplitude > t[best].amplitude) return 0.0;
    const double a = db(t[best - 1].amplitude);
    const double b = db(t[best].amplitude);
    const double c = db(t[best + 1].amplitude);
    const double denominator = a - 2.0 * b + c;
    const double delta = denominator < 0.0 ? std::clamp(0.5 * (a - c) / denominator, -0.5, 0.5) : 0.0;
    return t[best].hz + delta * (t[best + 1].hz - t[best].hz);
}

double effective(const std::vector<float>& d, std::int64_t from, std::int64_t to)
{
    double sum = 0.0;
    for (std::int64_t i = from; i < to; ++i) sum += static_cast<double>(d[static_cast<std::size_t>(2 * i)]) * d[static_cast<std::size_t>(2 * i)];
    return std::sqrt(sum / static_cast<double>(to - from));
}

/// Power outside the bands ±f0/4 around the partials against the whole, in dB, up to 20 kHz.
double sideNoise(const Spectrum& sp, double f0)
{
    double part = 0.0;
    for (const Partial& t : partials(sp, f0, 20000.0)) part += t.amplitude * t.amplitude;
    const double all = sp.band(0.75 * f0, 20000.0);
    return 10.0 * std::log10(std::max(all - part, all * 1e-9) / all);
}

/// One result of the benchmark.
struct Measurement
{
    double cent = 0.0;
    double envelopeDb = 0.0;
    double f1Percent = std::nan("");
    double f2Percent = std::nan("");
    double f1Hz = 0.0;
    double f2Hz = 0.0;
    double levelDb = 0.0;
    double levelEnvelopeDb = std::nan("");  ///< `levelAgainstEnvelope`
    double secondaryDb = 0.0;   ///< of the result
    double sideInDb = 0.0;  ///< of the sound
    double ms = 0.0;
};

/// One voice through one conversion, `ht` semitones, length times `stretch`; measured in the middle.
Measurement measureTone(const TimeStretcher& u, const Voice& s, const std::vector<float>& in, double ht, double stretch,
             std::vector<float>* output = nullptr)
{
    const auto n = static_cast<std::int64_t>(in.size() / 2);
    const auto outN = static_cast<std::int64_t>(std::llround(static_cast<double>(n) * stretch));
    const auto start = std::chrono::steady_clock::now();
    std::vector<float> out = u.compute(in, kRate, outN, [ht](std::int64_t) { return ht; });
    Measurement m;
    m.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    const double beta = std::pow(2.0, ht / 12.0);
    m.cent = centError(s, in, out, beta);
    const std::int64_t centerIn = n / 2 - kRate / 2;
    const std::int64_t centerOut = outN / 2 - kRate / 2;
    if (s.vibratoCent == 0.0)
    {
        const Spectrum se = spectrum(in, centerIn, kRate, 65536);
        const Spectrum sa = spectrum(out, centerOut, kRate, 65536);
        const double f0In = fundamentalAt(se, s.f0);
        const double f0Out = fundamentalAt(sa, f0In * beta);
        const std::vector<Partial> te = partials(se, f0In, kEnvelopeToHz);
        const std::vector<Partial> ta = partials(sa, f0Out, kEnvelopeToHz);
        m.envelopeDb = envelopeError(te, ta);
        m.levelEnvelopeDb = levelAgainstEnvelope(te, ta);
        const double f1e = formant(te, s.formants, 0);
        const double f1a = formant(ta, s.formants, 0);
        const double f2e = formant(te, s.formants, 1);
        const double f2a = formant(ta, s.formants, 1);
        m.f1Hz = f1a;
        m.f2Hz = f2a;
        if (f1e > 0.0 && f1a > 0.0) m.f1Percent = 100.0 * (f1a / f1e - 1.0);
        if (f2e > 0.0 && f2a > 0.0) m.f2Percent = 100.0 * (f2a / f2e - 1.0);
        m.secondaryDb = sideNoise(sa, f0Out);
        m.sideInDb = sideNoise(se, f0In);
    }
    m.levelDb = db(effective(out, centerOut, centerOut + kRate)) - db(effective(in, centerIn, centerIn + kRate));
    if (output) *output = std::move(out);
    return m;
}

/// Short name of a conversion for files and tables.
std::string brief(const TimeStretcher& u)
{
    if (u.name().rfind("TD-PSOLA", 0) == 0) return "psola";
    return u.keepsFormants() ? "signalsmith_formants" : "signalsmith";
}

QString number(double w, int positions = 1)
{
    return std::isnan(w) ? QStringLiteral("–") : QString::number(w, 'f', positions);
}

}  // namespace

TEST_SUITE("LoopTimeStretcherBenchmark")
{
    TEST_CASE("Loop time stretcher 15h markers: one per period and without a change PSOLA gives the sound back")
    {
        const Voice& s = kVoices[0];
        const std::vector<float> in = voice(s, 2 * kRate);
        std::vector<double> mono(in.size() / 2);
        for (std::size_t i = 0; i < mono.size(); ++i) mono[i] = in[2 * i];
        const std::vector<PsolaMarker> markers = psolaMarkers(mono, kRate, measurePitchContour(in, kRate));
        // sung in the middle, distance one period (to 3 %) at 95 % of the marks
        int good = 0;
        int all = 0;
        for (std::size_t i = 1; i < markers.size(); ++i)
        {
            if (markers[i].position < kRate / 2 || markers[i].position > 3 * kRate / 2) continue;
            ++all;
            CHECK(markers[i].sung);
            const double distance = static_cast<double>(markers[i].position - markers[i - 1].position);
            if (std::abs(distance / (kRate / s.f0) - 1.0) < 0.03) ++good;
        }
        CHECK(all == doctest::Approx(s.f0).epsilon(0.02));
        CHECK(good >= 0.95 * all);
        // silence has marks every 5 ms and is not sung
        const std::vector<double> silent(static_cast<std::size_t>(kRate / 10), 0.0);
        const std::vector<PsolaMarker> empty = psolaMarkers(silent, kRate, measurePitchContour(std::vector<float>(kRate / 5, 0.0f), kRate));
        REQUIRE(empty.size() == 20);
        CHECK(empty[1] == PsolaMarker{240, false});

        // without a change: the grains give the sound again (between the first and the last mark)
        const std::vector<float> out = timeStretcherPsola()->compute(in, kRate, 2 * kRate, {});
        double largest = 0.0;
        for (std::int64_t i = kRate / 10; i < 2 * kRate - kRate / 10; ++i)
            largest = std::max(largest, static_cast<double>(std::abs(out[static_cast<std::size_t>(2 * i)] - in[static_cast<std::size_t>(2 * i)])));
        CHECK(largest < 1e-6);
    }

    TEST_CASE("Loop time stretcher 15h benchmark: PSOLA holds formants and hits the pitch")
    {
        const std::unique_ptr<TimeStretcher> psola = timeStretcherPsola();
        const std::unique_ptr<TimeStretcher> signalsmith = std::move(timeStretcherImplementations().front());
        for (const Voice* s : {&kVoices[0], &kVoices[2]})
        {
            const std::string name = s->name;
            CAPTURE(name);
            const std::vector<float> in = voice(*s, 2 * kRate);
            for (const double ht : {-5.0, 5.0})
            {
                CAPTURE(ht);
                const Measurement p = measureTone(*psola, *s, in, ht, 1.0);
                MESSAGE("PSOLA " << name << " " << ht << ": " << p.cent << " cents, envelope " << p.envelopeDb << " dB, F1 "
                                 << p.f1Percent << " %, F2 " << p.f2Percent << " %, level " << p.levelDb << " dB, beside "
                                 << p.secondaryDb << " dB (sound " << p.sideInDb << ")");
                CHECK(p.cent < 5.0);
                CHECK(p.envelopeDb < 3.0);
                CHECK(std::abs(p.levelDb) < 3.0);
                // without formant preservation the envelope moves along: the benchmark must see that
                const Measurement g = measureTone(*signalsmith, *s, in, ht, 1.0);
                CHECK(g.cent < 5.0);
                CHECK(g.envelopeDb > 2.0 * p.envelopeDb);
            }
        }
    }

    TEST_CASE("Loop time stretcher 15h benchmark in full (LUMIVIZ_PRUEFSTEIN_15H)")
    {
        const QString folder = qEnvironmentVariable("LUMIVIZ_PRUEFSTEIN_15H");
        if (folder.isEmpty())
        {
            MESSAGE("LUMIVIZ_PRUEFSTEIN_15H not set — the full benchmark does not run");
            return;
        }
        REQUIRE(QDir().mkpath(folder));
        std::vector<std::unique_ptr<TimeStretcher>> all = timeStretcherImplementations();
        // for comparison: Signalsmith with formant preservation (the rival candidate)
        all.insert(all.begin() + 1, timeStretcherSignalsmithFormants());
        const std::array<double, 6> pitches{-12.0, -7.0, -3.0, 3.0, 7.0, 12.0};
        QString text;
        QTextStream t(&text);
        t << "# Prüfstein 15h — Dehner an gerechneten Stimmen\n\n"
          << "Geschrieben von `test_LoopDehnerPruefstein.cpp` (`LUMIVIZ_PRUEFSTEIN_15H`). Je Zeile: Fehler der "
             "Zieltonhöhe (Median, Cent), Fehler der Hülle bis 4,5 kHz (dB), Lage F1 und F2 gegen den Klang (%), "
             "Pegel gegen den Klang (dB), Pegel gegen die Hülle des Klangs an den neuen Teiltönen (dB; 0 = der "
             "Pegel folgt allein den Formanten), Nebengeräusch des Ergebnisses (dB, in Klammern der Klang).\n\n";
        std::map<std::string, double> msPer;
        std::map<std::string, double> secondsPer;
        for (const Voice& s : kVoices)
        {
            const std::vector<float> in = voice(s, 3 * kRate);
            REQUIRE(writeWav(QDir(folder).filePath(QString::fromLatin1(s.name) + QStringLiteral("_0.wav")), in, kRate));
            t << "## " << s.name << " (F " << s.formants[0] << ", " << s.formants[1] << ", " << s.formants[2] << " Hz"
              << (s.vibratoCent > 0.0 ? ", Vibrato ±40 Cent" : "") << ")\n\n"
              << "pYIN findet am Klang " << number(sungPercent(in)) << " % der Rahmen gesungen (PSOLA verschiebt nur, wo "
              << "gesungen).\n\n"
              << "| Umsetzung | Halbtöne | Dauer | Cent | Hülle dB | F1 % | F2 % | F1 Hz | F2 Hz | Pegel dB | Pegel gegen Hülle dB | Neben dB |\n"
              << "|---|---|---|---|---|---|---|---|---|---|---|---|\n";
            std::vector<std::pair<double, double>> cases;
            for (const double ht : pitches) cases.emplace_back(ht, 1.0);
            cases.emplace_back(0.0, 1.25);
            for (const auto& [ht, stretch] : cases)
                for (const auto& u : all)
                {
                    std::vector<float> out;
                    const Measurement m = measureTone(*u, s, in, ht, stretch, &out);
                    msPer[brief(*u)] += m.ms;
                    secondsPer[brief(*u)] += 3.0 * stretch;
                    t << "| " << QString::fromStdString(brief(*u)) << " | " << ht << " | " << stretch << " | " << number(m.cent)
                      << " | " << (s.vibratoCent > 0.0 ? QStringLiteral("–") : number(m.envelopeDb)) << " | " << number(m.f1Percent)
                      << " | " << number(m.f2Percent) << " | " << number(m.f1Hz, 0) << " | " << number(m.f2Hz, 0) << " | "
                      << number(m.levelDb) << " | " << number(m.levelEnvelopeDb) << " | "
                      << (s.vibratoCent > 0.0 ? QStringLiteral("–") : number(m.secondaryDb) + QStringLiteral(" (") + number(m.sideInDb) + QStringLiteral(")"))
                      << " |\n";
                    const QString file = QStringLiteral("%1_%2%3_%4.wav")
                                              .arg(QString::fromLatin1(s.name))
                                              .arg(ht > 0.0 ? QStringLiteral("+") : QString())
                                              .arg(stretch == 1.0 ? QString::number(ht) : QStringLiteral("stretch125"))
                                              .arg(QString::fromStdString(brief(*u)));
                    REQUIRE(writeWav(QDir(folder).filePath(file), out, kRate));
                }
            t << "\n";
        }
        t << "## Rechenzeit (Release oder Testing, wie gebaut)\n\n| Umsetzung | % der Echtzeit |\n|---|---|\n";
        for (const auto& [name, ms] : msPer) t << "| " << QString::fromStdString(name) << " | " << number(ms / 10.0 / secondsPer[name], 2) << " |\n";

        // real voices (vocadito, CC BY 4.0) only as listening samples
        const QString vocadito = qEnvironmentVariable("LUMIVIZ_VOCADITO");
        if (!vocadito.isEmpty())
            for (const int nr : {2, 4})
            {
                const auto content = lumi::audio::readWav(QDir(vocadito).filePath(QStringLiteral("Audio/vocadito_%1.wav").arg(nr)));
                REQUIRE(content.has_value());
                std::vector<float> in = content->stereo;
                in.resize(std::min<std::size_t>(in.size(), static_cast<std::size_t>(2 * 8 * content->rate)));
                const QString name = QStringLiteral("vocadito_%1").arg(nr);
                REQUIRE(writeWav(QDir(folder).filePath(name + QStringLiteral("_0.wav")), in, content->rate));
                for (const double ht : {-7.0, -3.0, 3.0, 7.0})
                    for (const auto& u : all)
                    {
                        const std::vector<float> out = u->compute(in, content->rate, static_cast<std::int64_t>(in.size() / 2),
                                                                 [ht](std::int64_t) { return ht; });
                        const QString probe = QStringLiteral("%1_%2%3_%4.wav")
                                                  .arg(name)
                                                  .arg(ht > 0.0 ? QStringLiteral("+") : QString())
                                                  .arg(ht)
                                                  .arg(QString::fromStdString(brief(*u)));
                        REQUIRE(writeWav(QDir(folder).filePath(probe), out, content->rate));
                    }
            }

        QFile file(QDir(folder).filePath(QStringLiteral("pruefstein.md")));
        REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(text.toUtf8());
        MESSAGE("pruefstein.md and listening samples under " << folder.toStdString());
    }
}
