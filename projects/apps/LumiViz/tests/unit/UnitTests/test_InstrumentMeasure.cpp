/**
 ****************************************************************************************
 * @file   test_InstrumentMeasure.cpp
 * @brief  InstrumentMeasure, stage 34e-3: the building blocks B1–B8 from IC, the measurement on the structure of the
 *         reference, the target format and the access to local recordings (docs/audio/Instrumente_IC_Konzept.md 34e,
 *         IK2-2 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without a Qt application, without sound, without engine. The cases are taken over from IC
 * `rechnung/messung/test_messung.cpp` (bb7e6d6, IC Session 5), with the same signals and limits (journal J21, J22);
 * only the names of the interfaces (`lumi::core::fft()`, `lumi::core::kLn1000`) and the paths have been changed. Not
 * taken over: the case "B6 modal fit on the model" — it computes a xylophone tone with the core of family 4, which
 * comes only with 34g. The target format reads the files under `werte/` from the working directory — start the test exe
 * from the project root. ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Modal.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "InstrumentMeasure/Samples.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"
#include "InstrumentMeasure/PartialMeasurement.hpp"
#include "InstrumentModels/tonebar/ToneBar.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <string>
#include <vector>

using namespace lumi::measure;
using lumi::core_models::fft;
using lumi::core_models::kLn1000;
using lumi::core_models::sigmaFromT60;

namespace
{

constexpr double kPi = std::numbers::pi;

const std::filesystem::path kValuesFile = "projects/apps/LumiViz/tests/common/TestSupport/werte";

double dB(double x)
{
    return 20.0 * std::log10(std::max(x, 1e-300));
}

/// A fixed random source (xorshift64*, start value fixed as in IC) with a Gaussian after Box–Muller.
struct Random
{
    std::uint64_t s = 0x9E3779B97F4A7C15ull;
    double same()
    {
        s ^= s >> 12;
        s ^= s << 25;
        s ^= s >> 27;
        return static_cast<double>((s * 0x2545F4914F6CDD1Dull) >> 11) / 9007199254740992.0;
    }
    double gauss()
    {
        const double u = std::max(1e-300, same());
        return std::sqrt(-2.0 * std::log(u)) * std::cos(2.0 * kPi * same());
    }
};

}  // namespace

TEST_CASE("InstrumentMeasure 34e Partial measurement on a synthetic tone (case from IC)")
{
    // ten partials f_k = k·f0·√(1 + B·k²), T60 falling per partial, partial 2 with beating of 1.5 Hz (two strings)
    const int rate = 48000;
    const double f0 = 110.0, b = 4e-4;
    std::vector<double> tone(static_cast<std::size_t>(8 * rate), 0.0);
    for (int k = 1; k <= 10; ++k)
    {
        const double fk = k * f0 * std::sqrt(1.0 + b * k * k);
        const double t60 = 6.0 / (1.0 + 0.3 * (k - 1));
        const double sigma = kLn1000 / t60;
        for (std::size_t i = 0; i < tone.size(); ++i)
        {
            const double t = static_cast<double>(i) / rate;
            double a = std::exp(-sigma * t) / k;
            if (k == 2) a *= std::abs(std::cos(kPi * 1.5 * t)) * 0.6 + 0.4;  // beating 1.5 Hz
            tone[i] += a * std::sin(2.0 * kPi * fk * t);
        }
    }
    // only ten partials present: without noise the search finds leaks of the window above them — the limit tells it so
    Settings settings;
    settings.highestPartial = 10;
    const Result e = measureTone(tone, rate, f0 * std::sqrt(1.0 + b), fft(), settings);
    REQUIRE(e.detected);
    CHECK(e.b == doctest::Approx(b).epsilon(0.03));
    CHECK(e.f0 == doctest::Approx(f0).epsilon(1e-5));
    const Partial* t1 = e.partial(1);
    REQUIRE(t1 != nullptr);
    REQUIRE(t1->decay.detected);
    CHECK(t1->decay.t60Late == doctest::Approx(6.0).epsilon(0.03));
    const Partial* t4 = e.partial(4);
    REQUIRE(t4 != nullptr);
    CHECK(t4->decay.t60Late == doctest::Approx(6.0 / 1.9).epsilon(0.03));
    const Partial* t2 = e.partial(2);
    REQUIRE(t2 != nullptr);
    REQUIRE(t2->beating.detected);
    // the envelope |cos(π·1.5·t)| beats at 1.5 Hz
    CHECK(t2->beating.frequency == doctest::Approx(1.5).epsilon(0.02));
}

TEST_CASE("InstrumentMeasure 34e B6 Modal fit: three modes without a series with noise at −60 dB")
{
    const int rate = 48000;
    const double f[3] = {220.0, 880.0, 2200.0};
    const double t60[3] = {1.2, 0.4, 0.15};
    const double a[3] = {1.0, 0.3, 0.1};
    std::vector<double> x(static_cast<std::size_t>(rate), 0.0);
    Random z;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double t = static_cast<double>(i) / rate;
        for (int k = 0; k < 3; ++k) x[i] += a[k] * std::exp(-sigmaFromT60(t60[k]) * t) * std::cos(2.0 * kPi * f[k] * t + 0.3 * k);
        x[i] += 1e-3 * z.gauss();
    }
    // the signal downsampled to 8 kHz (the modes lie below) — ESPRIT thus sees more periods per row
    std::vector<double> d;
    for (std::size_t i = 0; i < x.size(); i += 6) d.push_back(x[i]);
    const std::vector<ModalfitMode> m = modalfit(d, rate / 6, 0, 4000, 3, 120);
    REQUIRE(m.size() == 3);
    for (int k = 0; k < 3; ++k)
    {
        CAPTURE(k);
        CHECK(m[static_cast<std::size_t>(k)].hz == doctest::Approx(f[k]).epsilon(1e-4));
        CHECK(kLn1000 / m[static_cast<std::size_t>(k)].sigma == doctest::Approx(t60[k]).epsilon(0.03));
        CHECK(std::abs(dB(m[static_cast<std::size_t>(k)].amplitude / a[k])) < 0.5);
    }
}

TEST_CASE("InstrumentMeasure 34g B6 Modal fit on the model: find the modes of a computed xylophone tone again (1 : 3 : 9)")
{
    // from IC `rechnung/messung/test_messung.cpp:119-149` (`bb7e6d6`, J41) — put back in 34e (it needs the tone bar)
    namespace tonebar = lumi::core_models::tonebar;
    const tonebar::ToneBarPerformance s = tonebar::buildDefaultXylophone();
    tonebar::ToneBarStroke on;
    on.note = 72;
    on.hz = 523.25;
    on.velocityLevel = -12;
    tonebar::ToneBarPerformance withoutTube = s;
    withoutTube.partner = tonebar::PartnerKind::None;
    std::vector<float> tone;
    tonebar::computeToneBarTone(withoutTube, on, tone, 48000);
    std::vector<double> x(tone.begin() + 480, tone.end());
    const tonebar::ToneBarModes target = tonebar::toneBarModes(withoutTube, on);
    const std::vector<ModalfitMode> m = modalfit(x, 48000, 0, 12000, 8, 160);
    // the first and third mode of the model with their T60 (the second gets nothing at the middle)
    for (int k = 0; k < 3; k += 2)
    {
        double best = 1e9;
        const ModalfitMode* matches = nullptr;
        for (const ModalfitMode& mm : m)
            if (std::abs(mm.hz - target.toneBar[static_cast<std::size_t>(k)].hz) < best)
            {
                best = std::abs(mm.hz - target.toneBar[static_cast<std::size_t>(k)].hz);
                matches = &mm;
            }
        REQUIRE(matches != nullptr);
        CAPTURE(k);
        CHECK(matches->hz == doctest::Approx(target.toneBar[static_cast<std::size_t>(k)].hz).epsilon(1e-3));
        CHECK(kLn1000 / matches->sigma == doctest::Approx(target.toneBar[static_cast<std::size_t>(k)].t60S).epsilon(0.03));
    }
}

TEST_CASE("InstrumentMeasure 34e B2 Pitch (YIN) and B3 vibrato: 5.5 Hz; 30 cents; AM 2 dB in phase")
{
    const int rate = 48000;
    const double f0 = 330.0, rateV = 5.5, depth = 30.0, atDb = 2.0;
    std::vector<double> x(static_cast<std::size_t>(3 * rate));
    double phase = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double t = static_cast<double>(i) / rate;
        const double mod = std::sin(2.0 * kPi * rateV * t);
        const double f = f0 * std::exp2(depth * mod / 1200.0);
        phase += 2.0 * kPi * f / rate;
        const double a = std::pow(10.0, atDb * mod / 20.0);
        x[i] = a * (std::sin(phase) + 0.5 * std::sin(2.0 * phase) + 0.25 * std::sin(3.0 * phase));
    }
    const Pitch t = pitch(x, rate, 100.0, 1000.0);
    REQUIRE(t.hz.size() > 100);
    double mean = 0.0;
    for (const double h : t.hz) mean += std::log2(h);
    mean /= static_cast<double>(t.hz.size());
    CHECK(std::exp2(mean) == doctest::Approx(f0).epsilon(1e-3));
    // the envelope per frame of the pitch
    std::vector<double> envelope;
    const auto n = static_cast<std::size_t>(0.04 * rate);
    for (std::size_t r = 0; r < t.hz.size(); ++r)
    {
        const std::size_t from = r * static_cast<std::size_t>(0.005 * rate);
        double s = 0.0;
        for (std::size_t i = 0; i < n; ++i) s += x[from + i] * x[from + i];
        envelope.push_back(10.0 * std::log10(s / n));
    }
    const Vibrato v = vibrato(t.hz, envelope, t.stepS, 3.0, 10.0, 0.04);
    REQUIRE(v.detected);
    CHECK(v.rateHz == doctest::Approx(rateV).epsilon(0.02));
    CHECK(v.depthCent == doctest::Approx(depth).epsilon(0.05));
    CHECK(v.atDepthDb == doctest::Approx(atDb).epsilon(0.1));
    CHECK(std::abs(v.atPhaseDegrees) < 20.0);
}

TEST_CASE("InstrumentMeasure 34e B1 Tracking; B4 remainder; B8 gliding")
{
    // three partials + noise −30 dB; one mode glides by 5 %
    const int rate = 48000;
    Random z;
    std::vector<double> x(static_cast<std::size_t>(rate));
    double whiteNoise = 0.0, periodic = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double t = static_cast<double>(i) / rate;
        const double p = std::sin(2.0 * kPi * 200.0 * t) + 0.5 * std::sin(2.0 * kPi * 400.0 * t + 1.0) + 0.25 * std::sin(2.0 * kPi * 600.0 * t + 2.0);
        const double r = 0.05 * z.gauss();
        x[i] = p + r;
        periodic += p * p;
        whiteNoise += r * r;
    }
    const Tracking v = trackPartials(x, rate, fft(), 0.046, 0.01, -40.0);
    int found = 0;
    for (const Track& s : v.lanes)
    {
        double m = 0.0;
        for (const double h : s.hz) m += h;
        m /= static_cast<double>(s.hz.size());
        if (s.hz.size() > 80 && (std::abs(m - 200.0) < 0.5 || std::abs(m - 400.0) < 0.5 || std::abs(m - 600.0) < 0.5)) ++found;
    }
    CHECK(found == 3);
    const Rest r = rest(x, rate, v, fft());
    CHECK(r.distanceDb == doctest::Approx(10.0 * std::log10(periodic / whiteNoise)).epsilon(0.03));
    // glide: f(t) = 150·(1 + 0.05·e^(−t/0.1))
    std::vector<double> g(static_cast<std::size_t>(rate / 2));
    double ph = 0.0;
    for (std::size_t i = 0; i < g.size(); ++i)
    {
        const double t = static_cast<double>(i) / rate;
        ph += 2.0 * kPi * 150.0 * (1.0 + 0.05 * std::exp(-t / 0.1)) / rate;
        g[i] = std::exp(-t) * std::sin(ph);
    }
    const Tracking vg = trackPartials(g, rate, fft(), 0.03, 0.005, -40.0);
    const std::vector<double> f = glide(vg, 0.3);
    REQUIRE(f.size() > 40);
    // the frame at 0.2 s (middle of the window at 0.2 + 0.015)
    const double t = 40 * 0.005 + 0.015;
    CHECK(f[40] == doctest::Approx(150.0 * (1.0 + 0.05 * std::exp(-t / 0.1))).epsilon(2e-3));
}

TEST_CASE("InstrumentMeasure 34e B5 Attack transient and B7 bands")
{
    // a tone that builds up within 80 ms; centroid of a sine
    const int rate = 48000;
    std::vector<double> x(static_cast<std::size_t>(rate));
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double t = static_cast<double>(i) / rate;
        x[i] = (1.0 - std::exp(-t / 0.03)) * std::sin(2.0 * kPi * 440.0 * t);
    }
    // −3 dB in power: (1 − e^(−t/τ))² = 0.5 → t = −τ·ln(1 − 1/√2) = 36.8 ms
    CHECK(attackTransient(x, rate) == doctest::Approx(-0.03 * std::log(1.0 - 1.0 / std::sqrt(2.0))).epsilon(0.15));
    const Bands b = bandsOverTime(x, rate, fft());
    REQUIRE(!b.centroidHz.empty());
    CHECK(b.centroidHz.back() == doctest::Approx(440.0).epsilon(0.03));
}

TEST_CASE("InstrumentMeasure 34e Measurement at the structure of the reference: continuous in the parameter of the model (L4)")
{
    // a partial with a wandering frequency: measured at the fixed frequency of the reference, the level changes smoothly
    const int rate = 48000;
    double previous = 0.0;
    int jumps = 0;
    for (int i = 0; i <= 20; ++i)
    {
        const double f = 440.0 * (1.0 + 0.0005 * i);
        std::vector<double> x(static_cast<std::size_t>(rate / 2));
        for (std::size_t j = 0; j < x.size(); ++j) x[j] = std::sin(2.0 * kPi * f * static_cast<double>(j) / rate);
        const double db = amplitudesAt(x, rate, 440.0, {0.25}, 0.1).front();
        if (i > 0 && std::abs(db - previous) > 3.0) ++jumps;
        previous = db;
    }
    CHECK(jumps == 0);
}

TEST_CASE("InstrumentMeasure 34e Target format: read salamander_ziel.txt and salamander_struktur.txt and write them again")
{
    const std::optional<Targets> z = readTargets(kValuesFile / "salamander_ziel.txt");
    REQUIRE_MESSAGE(z.has_value(), "werte/salamander_ziel.txt not found — start the test exe from the project root");
    CHECK(!z->empty());
    const auto filePath = std::filesystem::temp_directory_path() / "lumiviz_34e_ziel.txt";
    REQUIRE(writeTargets(filePath, *z));
    const std::optional<Targets> z2 = readTargets(filePath);
    REQUIRE(z2.has_value());
    CHECK(z2->size() == z->size());
    const std::optional<Structures> s = readStructure(kValuesFile / "salamander_struktur.txt");
    REQUIRE(s.has_value());
    CHECK(!s->empty());
    const auto filePath2 = std::filesystem::temp_directory_path() / "lumiviz_34e_struktur.txt";
    REQUIRE(writeStructure(filePath2, *s));
    const std::optional<Structures> s2 = readStructure(filePath2);
    REQUIRE(s2.has_value());
    CHECK(s2->size() == s->size());
    std::filesystem::remove(filePath);
    std::filesystem::remove(filePath2);
}

TEST_CASE("InstrumentMeasure 34e Samples: a clear message without the variable; with a folder read sums and check files")
{
    std::string message;
    CHECK_FALSE(samplesRootFrom("LUMIVIZ_PROBE_SAMPLES", nullptr, message).has_value());
    CHECK(message.find("LUMIVIZ_PROBE_SAMPLES") != std::string::npos);
    CHECK_FALSE(samplesRootFrom("LUMIVIZ_PROBE_SAMPLES", "/gibt/es/nicht", message).has_value());
    CHECK(message.find("does not point to a folder") != std::string::npos);
    const auto folder = std::filesystem::temp_directory_path() / "lumiviz_34e_samples";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder / "Klasse 4 - Platte und Stab" / "Probe");
    const auto file = folder / "Klasse 4 - Platte und Stab" / "Probe" / "ton.wav";
    {
        // any content will do (in IC a WAV file from `writeWav`)
        std::ofstream s(file, std::ios::binary);
        for (int i = 0; i < 4000; ++i) s.put(static_cast<char>(i * 13 + 1));
    }
    const std::string sha = sha256File(file);
    CHECK(sha.size() == 64);
    {
        std::ofstream s(folder / "SHA256SUMS");
        s << "# Kommentar\n" << sha << "  Klasse 4 - Platte und Stab/Probe/ton.wav\n";
    }
    const auto root = samplesRootFrom("LUMIVIZ_PROBE_SAMPLES", folder.string().c_str(), message);
    REQUIRE(root.has_value());
    const std::vector<ChecksumEntry> e = readChecksums(folder / "SHA256SUMS");
    REQUIRE(e.size() == 1);
    CHECK(e[0].filePath == "Klasse 4 - Platte und Stab/Probe/ton.wav");
    CHECK(checkFile(*root / e[0].filePath, e[0].sha256));
    CHECK_FALSE(checkFile(*root / e[0].filePath, std::string(64, '0')));
    std::filesystem::remove_all(folder);
}
