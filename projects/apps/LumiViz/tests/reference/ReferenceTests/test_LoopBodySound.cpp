/**
 ****************************************************************************************
 * @file   test_LoopBodySound.cpp
 * @brief  Loop, stage 31c-7: the response of the soundboard and the measurement part (docs/audio/
 *         Spielweisen_Konzept.md §4.1, decisions Patrik S149/S150: AW1 a, FT1 a, PG1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without the engine, without a Qt application; the Steinway is read from the working directory (start the
 * test exe from the project root).
 *
 * - A single-mass oscillator: the response as a time series against the closed-form solution
 *   a·(g''(t) + δ(t)), g(t) = e^(−σt) sin(ω_d t)/ω_d; the path force → pressure.
 * - The length of the response on the Steinway (AW1 a: lowest mode 38 Hz, η 1.1 % → about 5 s); a mode that sounds for 22 s
 *   (AW2 a, S151: no limit of 8 s any more); the fast response on the grid against the exact one (AW3-1 a,
 *   S151) on every bundled body, below −80 dB of the peak.
 * - The pre-roll of the response (VB1 a, S225): 20 ms before t = 0 belong to it; before that it stays on every bundled
 *   body below −60 dB of the peak, and with it its sum (the response to a static force) is small.
 * - A tone through the soundboard (step 3): longer by the response, stereo (listening points `left`/`right`),
 *   left equal to the convolution by hand, the response from the tone cache for the second tone, a
 *   missing body changes nothing. Empties the tone cache before and after.
 * - "Body not found" (SB1 a): an instrument in a throwaway folder whose body does not exist —
 *   the report of the tone job says so once, the tone sounds without the soundboard.
 * - `LUMIVIZ_31C_WAV=<folder>` stores listening samples (ZA1 a, VA1 a: A0, C2, C4, C6, C8 at mf, C4 at pp/mf/ff;
 *   family Steinway without soundboard, with soundboard and with the two glass soundboards through the instrument;
 *   family MAESSTRO RP against MP1–MP3 via the building blocks) with a list `liste.txt` — Patrik listens to them
 *   together later.
 * - **Measurement part** only with `LUMIVIZ_31C7_MEASUREMENT=1` (Release-clang, a few minutes): time and memory per
 *   response, compute time of the convolution per tone, sound pressure at the listening point for all 88 keys at the
 *   highest velocity level → the value of `kSoundPressureReference` (PG1 a). Reports only numbers. Since S151 (31c-8)
 *   for every bundled body, with the loudest tone in dBFS at the fixed reference (tipping point of PG1 a).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentBody/Response.hpp"
#include "loop/Soundboard.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"
#include "InstrumentModels/hammer/BackReaction.hpp"
#include "loop/Instrument.hpp"
#include "loop/Recording.hpp"  // writeWav
#include "loop/Kit.hpp"
#include "loop/Body.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneCache.hpp"
#include "GrandPianoLayer.hpp"
#include "FakeTone.hpp"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtGlobal>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <future>
#include <numbers>
#include <vector>

using namespace lumi::loop;
using namespace lumi::core_models::hammer;
namespace kp = lumi::body;

namespace
{

double secondsSince(std::chrono::steady_clock::time_point t)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
}

}  // namespace

TEST_CASE("Loop body 31c-7 response: a single-mass oscillator")
{
    // one mode at 100 Hz, η = 2 %, φ = 2, G = 0.5: H = φG·(−ω²)/(ω_n² − ω² + jηω_nω)
    kp::ModeInBody m;
    m.frequencyHz = 100.0;
    m.lossFactor = 0.02;
    m.atBridgePoint = {2.0};
    m.radiation = {std::complex<double>(0.5, 0.0)};
    const std::vector<kp::ModeInBody> modes{m};
    const int rate = 48000;
    const double t = 1.0 / rate;
    const std::vector<double> withPreRoll = soundboardResponse(modes, 0, 0, rate, 1.0);
    const std::size_t before = soundboardPreRoll(rate);
    REQUIRE(before == 960);  // 20 ms (VB1 a)
    REQUIRE(withPreRoll.size() == before + static_cast<std::size_t>(rate));
    // with real G the response is causal: before t = 0 only the ringing of the jump (below 1 % of the first value)
    double previous = 0.0;
    for (std::size_t k = 0; k + 1 < before; ++k) previous = std::max(previous, std::abs(withPreRoll[k]));
    MESSAGE("Single-mass oscillator before t = 0: largest value ", previous, " (without the last one before the jump)");
    CHECK(previous < 0.01);
    const std::vector<double> h(withPreRoll.begin() + static_cast<std::ptrdiff_t>(before), withPreRoll.end());
    // closed form: g'' = e^(−σt)·((σ² − ω_d²) sin ω_d t − 2σω_d cos ω_d t)/ω_d, per sample times T
    const double wn = 2.0 * std::numbers::pi * 100.0, sigma = 0.5 * 0.02 * wn, wd = wn * std::sqrt(1.0 - 0.0001);
    // g'' jumps by 2σ at t = 0; the band-limited signal reproduces the jump with a ringing
    // that decays like 1/k (at k = 1 about 0.6 % of the largest value) — compared from 1 ms on, there
    // about 10⁻⁴; the first values are reported
    double largest = 0.0, errorText = 0.0, errorStart = 0.0;
    std::size_t where = 0;
    for (std::size_t k = 1; k < 4800; ++k)
    {
        const double tk = static_cast<double>(k) * t;
        const double g2 = std::exp(-sigma * tk) * ((sigma * sigma - wd * wd) * std::sin(wd * tk) - 2.0 * sigma * wd * std::cos(wd * tk)) / wd;
        const double target = 1.0 * g2 * t;
        largest = std::max(largest, std::abs(target));
        if (k < 48)
            errorStart = std::max(errorStart, std::abs(h[k] - target));
        else if (std::abs(h[k] - target) > errorText)
        {
            errorText = std::abs(h[k] - target);
            where = k;
        }
    }
    MESSAGE("Single-mass oscillator: largest error from 1 ms on ", errorText / largest, " of the largest value (at k = ", where,
            "), before that ", errorStart / largest);
    CHECK(errorText < 1e-3 * largest);
    // the impulse carries a·δ: the first value is about φG = 1
    CHECK(h[0] == doctest::Approx(1.0).epsilon(0.01));
    // force → pressure: an impulse of one unit (kHammerForceReference N) gives the response times 200
    std::vector<float> impulse(10, 0.0f);
    impulse[0] = 1.0f;
    const std::vector<double> p = soundPressure(impulse, withPreRoll, rate);
    REQUIRE(p.size() == impulse.size() + h.size() - 1);
    for (std::size_t k = 0; k < 1000; ++k) CHECK(p[k] == doctest::Approx(kHammerForceReference * h[k]).epsilon(1e-9).scale(1e-9));
}

TEST_CASE("Loop body 31c-7 response: length on the Steinway")
{
    kp::Body body;
    REQUIRE_MESSAGE(loadBody(QStringLiteral("asset/loop/instrument_bodies/steinway_d.lvinstbody"), body),
                    "start the test exe from the project root");
    const double length = kp::responseLengthS(allModes(body));
    MESSAGE("Length of the response on the Steinway: ", length, " s");
    // until S160 over 4 s (slowest mode 38 Hz with eta 1.1 %); since HU4-1 a it falls with eta 3 % — about 1.9 s
    CHECK(length > 1.5);
    CHECK(length <= 4.0);
    CHECK(bridgePointOf(body, 21) == 0);
    CHECK(bridgePointOf(body, 108) == 87);
    CHECK(bridgePointOf(body, 20) == -1);
}

TEST_CASE("Loop body 31c-8 response fast against exact (AW3-1 a)")
{
    // the grid with the exact core of narrow resonances against every mode at every point — on every bundled body,
    // at two bridge points and both listening points each, with the full length and the drawn modes as in the app:
    // largest error below −80 dB of the peak
    const QDir folder(QStringLiteral("asset/loop/instrument_bodies"));
    const QStringList names = folder.entryList({QStringLiteral("*.lvinstbody")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(names.size() >= 3, "start the test exe from the project root");
    const int rate = 48000;
    for (const QString& name : names)
    {
        CAPTURE(name.toStdString());
        kp::Body body;
        REQUIRE(loadBody(folder.filePath(name), body));
        const std::vector<kp::ModeInBody> modes = allModes(body);
        const std::size_t n = lumi::core_models::powerOfTwoFrom(static_cast<std::size_t>(std::ceil(kp::responseLengthS(modes) * rate)));
        double timeExact = 0.0, timeFast = 0.0, worst = 0.0;
        // the keys 30 and 80 where the body has them (grand piano); otherwise its first and last bridge point (oud: 36, 60)
        REQUIRE_FALSE(body.bridgeKeys.empty());
        REQUIRE_FALSE(body.listeningPoints.empty());
        const bool both = bridgePointOf(body, 30) >= 0 && bridgePointOf(body, 80) >= 0;
        const int keys[2] = {both ? 30 : body.bridgeKeys.front(), both ? 80 : body.bridgeKeys.back()};
        int responses = 0;
        for (const int key : keys)
            for (std::size_t o = 0; o < std::min<std::size_t>(2, body.listeningPoints.size()); ++o)
            {
                REQUIRE(bridgePointOf(body, key) >= 0);
                ++responses;
                const auto j = static_cast<std::size_t>(bridgePointOf(body, key));
                auto t0 = std::chrono::steady_clock::now();
                const auto exact = kp::responseSpectrumExact(modes, j, o, rate, n);
                timeExact += secondsSince(t0);
                t0 = std::chrono::steady_clock::now();
                const auto fast = kp::responseSpectrum(modes, j, o, rate, n);
                timeFast += secondsSince(t0);
                REQUIRE(fast.size() == exact.size());
                double peak = 0.0, errorText = 0.0;
                for (std::size_t k = 0; k < exact.size(); ++k)
                {
                    peak = std::max(peak, std::abs(exact[k]));
                    errorText = std::max(errorText, std::abs(fast[k] - exact[k]));
                }
                worst = std::max(worst, errorText / peak);
            }
        MESSAGE(name.toStdString(), ": FFT ", n, ", largest error ", 20.0 * std::log10(worst), " dB of the peak; exact ",
                timeExact / responses, " s, fast ", timeFast / responses, " s per response (", timeExact / timeFast, "x)");
        CHECK(worst > 0.0);  // a response of nothing but zeros checks nothing
        CHECK(worst < 1e-4);
    }
}

TEST_CASE("Loop body 31c-8 response: longer than 8 s (AW2 a)")
{
    // one mode at 20 Hz, η = 0.5 % (like the lowest of the thin glass soundboard): down to −60 dB about 22 s — the response
    // reaches that far (no limit of 8 s any more), and at the beginning nothing wraps around from the end
    kp::ModeInBody m;
    m.frequencyHz = 20.0;
    m.lossFactor = 0.005;
    m.atBridgePoint = {2.0};
    m.radiation = {std::complex<double>(0.5, 0.0)};
    const std::vector<kp::ModeInBody> modes{m};
    const double wn = 2.0 * std::numbers::pi * 20.0, sigma = 0.5 * 0.005 * wn;
    const double length = kp::responseLengthS(modes);
    CHECK(length == doctest::Approx(std::log(1000.0) / sigma));
    CHECK(length > 20.0);
    const int rate = 8000;  // a small rate is enough for 20 Hz and keeps the case short
    const double t = 1.0 / rate;
    const std::vector<double> withPreRoll = soundboardResponse(modes, 0, 0, rate, length);
    const std::size_t before = soundboardPreRoll(rate);
    REQUIRE(withPreRoll.size() == before + static_cast<std::size_t>(std::ceil(length * rate)));
    const std::vector<double> h(withPreRoll.begin() + static_cast<std::ptrdiff_t>(before), withPreRoll.end());
    // against the closed-form solution (as for the single-mass oscillator) in the first second and around 8 s, from 1 ms on
    const double wd = wn * std::sqrt(1.0 - 0.005 * 0.005 / 4.0);
    double largest = 0.0, errorText = 0.0;
    for (const auto& [from, to] : {std::pair{8, rate}, std::pair{8 * rate - 400, 8 * rate + 400}})
        for (int k = from; k < to; ++k)
        {
            const double tk = k * t;
            const double target =
                std::exp(-sigma * tk) * ((sigma * sigma - wd * wd) * std::sin(wd * tk) - 2.0 * sigma * wd * std::cos(wd * tk)) / wd * t;
            largest = std::max(largest, std::abs(target));
            errorText = std::max(errorText, std::abs(h[static_cast<std::size_t>(k)] - target));
        }
    MESSAGE("Response ", length, " s; largest error against the closed-form solution ", errorText / largest, " of the largest value");
    CHECK(errorText < 1e-3 * largest);
    // around 8 s it still sounds clearly (about −22 dB of the beginning) — it used to end there
    double um8 = 0.0;
    for (int k = 8 * rate - 400; k < 8 * rate + 400; ++k) um8 = std::max(um8, std::abs(h[static_cast<std::size_t>(k)]));
    CHECK(um8 > 0.05 * largest);
}

TEST_CASE("Loop body pre-roll of the response (VB1 a)")
{
    // on every bundled body, at two bridge points and both listening points each: the response computed over 0.5 s more —
    // what lies before t = 0 is at the end of the periodic response. Before −20 ms (the pre-roll) it stays below −60 dB
    // of the peak; the sum of the response with pre-roll (= H(0), the response to a static force) is small against the
    // one without
    const QDir folder(QStringLiteral("asset/loop/instrument_bodies"));
    const QStringList names = folder.entryList({QStringLiteral("*.lvinstbody")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(names.size() >= 3, "start the test exe from the project root");
    const int rate = 48000;
    const std::size_t before = soundboardPreRoll(rate);
    const auto space = static_cast<std::size_t>(rate / 2);
    for (const QString& name : names)
    {
        CAPTURE(name.toStdString());
        kp::Body body;
        REQUIRE(loadBody(folder.filePath(name), body));
        const std::vector<kp::ModeInBody> modes = allModes(body);
        const double lengthS = kp::responseLengthS(modes);
        const auto frames = static_cast<std::size_t>(std::ceil(lengthS * rate));
        const std::size_t n = lumi::core_models::powerOfTwoFrom(frames + space);
        REQUIRE_FALSE(body.bridgeKeys.empty());
        const bool both = bridgePointOf(body, 30) >= 0 && bridgePointOf(body, 80) >= 0;
        const int keys[2] = {both ? 30 : body.bridgeKeys.front(), both ? 80 : body.bridgeKeys.back()};
        double early = 0.0, energyBefore = 0.0, sumWithout = 0.0, sumWith = 0.0;
        for (const int key : keys)
            for (std::size_t o = 0; o < std::min<std::size_t>(2, body.listeningPoints.size()); ++o)
            {
                const auto j = static_cast<std::size_t>(bridgePointOf(body, key));
                std::vector<double> time(n);
                lumi::core_models::fft().backward(kp::responseSpectrum(modes, j, o, rate, n), time);
                double peak = 0.0, previous = 0.0, ev = 0.0, en = 0.0;
                for (std::size_t k = 0; k < frames; ++k) peak = std::max(peak, std::abs(time[k]));
                for (std::size_t k = n - space; k < n - before; ++k) previous = std::max(previous, std::abs(time[k]));
                for (std::size_t k = n - before; k < n; ++k) ev += time[k] * time[k];
                for (std::size_t k = 0; k < before; ++k) en += time[k] * time[k];
                early = std::max(early, previous / peak);
                energyBefore = std::max(energyBefore, ev / en);
                // the response as the program takes it: with pre-roll, and without it (until S224)
                const std::vector<double> h = soundboardResponse(modes, j, o, rate, lengthS);
                REQUIRE(h.size() == before + frames);
                double without = 0.0, with = 0.0;
                for (std::size_t k = 0; k < h.size(); ++k)
                {
                    with += h[k];
                    if (k >= before) without += h[k];
                }
                sumWithout = std::max(sumWithout, std::abs(without));
                sumWith = std::max(sumWith, std::abs(with));
            }
        MESSAGE(name.toStdString(), ": before −20 ms at most ", 20.0 * std::log10(std::max(early, 1e-300)),
                " dB of the peak; energy of the 20 ms before t = 0 against the 20 ms after it at most ", 10.0 * std::log10(std::max(energyBefore, 1e-300)),
                " dB; sum of the response (Pa/N) without pre-roll up to ", sumWithout, ", with ", sumWith);
        CHECK(early < 1e-3);
        CHECK(sumWith <= std::max(0.05 * sumWithout, 1e-4));
    }
}

TEST_CASE("Loop body 31c-7 tone through the soundboard (AW1 a; FT1 a; PG1 a)")
{
    toneCache().clear();  // the response lies in the tone cache of the whole program
    Instrument without;
    without.layers[0] = grandpianotest::grandPianoLayer();
    without.keyboard = Keyboard{};
    Instrument with = without;
    with.layers[0].bodyRef = QStringLiteral("lib:steinway_d");
    const int rate = 48000;
    const std::shared_ptr<const SoundboardInSound> noiseFloor = soundboardOf(QStringLiteral("lib:steinway_d"));
    REQUIRE_MESSAGE(noiseFloor, "steinway_d.lvinstbody not found — start the test exe from the project root");
    CHECK(noiseFloor->body.listeningPoints[static_cast<std::size_t>(noiseFloor->left)] == "left");
    CHECK(noiseFloor->body.listeningPoints[static_cast<std::size_t>(noiseFloor->right)] == "right");
    CHECK(soundboardOf(QStringLiteral("lib:steinway_d")).get() == noiseFloor.get());  // loaded once

    const Sound a = renderTone(without, 60, 500.0, rate);
    auto t0 = std::chrono::steady_clock::now();
    const Sound b = renderTone(with, 60, 500.0, rate);
    MESSAGE("Tone with soundboard: ", secondsSince(t0), " s (with building the response)");
    // 31i-8 (LT2 a): the tone sounds through the strung soundboard, the file stays the bare one
    const std::shared_ptr<const SoundboardInSound> strung = soundboardFor(with.layers[0]);
    REQUIRE(strung);
    CHECK(soundboardFor(with.layers[0]).get() == strung.get());  // computed once
    CHECK(strung->fingerprint != noiseFloor->fingerprint);
    REQUIRE(strung->body.modes.size() == noiseFloor->body.modes.size());
    for (std::size_t i = 0; i < noiseFloor->body.modes.size(); ++i)
        REQUIRE(strung->body.modes[i].lossFactor > noiseFloor->body.modes[i].lossFactor);
    const std::shared_ptr<const Sound> response = soundboardResponseFor(*strung, 60, rate);
    REQUIRE(response);
    // without soundboard the force is equal on both sides; with soundboard longer by the response and stereo
    REQUIRE(b.frames() == a.frames() + soundboardReleaseTail(*response, rate));
    REQUIRE(soundboardReleaseTail(*response, rate) == response->frames() - 1 - static_cast<std::int64_t>(soundboardPreRoll(rate)));
    double difference = 0.0, peak = 0.0;
    for (std::int64_t i = 0; i < b.frames(); ++i)
    {
        difference = std::max(difference, static_cast<double>(std::abs(b.data[2 * i] - b.data[2 * i + 1])));
        peak = std::max(peak, static_cast<double>(std::abs(b.data[2 * i])));
    }
    MESSAGE("Peak left ", 20.0 * std::log10(peak), " dBFS, largest difference left/right ", difference);
    CHECK(difference > 0.01 * peak);
    CHECK(peak < 1.0);
    // left against the convolution by hand: the force of the core, braked by the soundboard, with the response left;
    // without a soundboard in the job it is the left side of the tone without a body
    const std::shared_ptr<const lumi::core_models::ToneCore> toneCore = toneCoreFor(without.layers[0]);
    REQUIRE(toneCore);
    lumi::core_models::ToneJob job = lumi::core_models::singleNote(60, toneHz(60), 0, rate / 2, a.frames(), rate);
    std::vector<float> force;
    toneCore->compute(job, force);
    REQUIRE(force.size() == static_cast<std::size_t>(a.frames()));
    double withoutSoundboard = 0.0;
    for (std::size_t i = 0; i < force.size(); ++i) withoutSoundboard = std::max(withoutSoundboard, static_cast<double>(std::abs(force[i] - a.data[2 * i])));
    CHECK(withoutSoundboard < 1e-6);
    // the core computes the braking per key once per instrument (numbers only)
    for (const int key : {21, 40, 60, 84})
    {
        t0 = std::chrono::steady_clock::now();
        const std::size_t partials = backReaction(defaultHammerString(), key, *strung->bridge).size();
        MESSAGE("Braking at key ", key, ": ", partials, " partials, ", 1000.0 * secondsSince(t0), " ms");
    }
    t0 = std::chrono::steady_clock::now();
    CHECK(soundboardFor(with.layers[0]) == strung);
    MESSAGE("soundboardFor from the remembered data: ", 1000.0 * secondsSince(t0), " ms");
    job.bridge = strung->bridge;
    toneCore->compute(job, force);
    std::vector<double> hLeft(static_cast<std::size_t>(response->frames()));
    for (std::size_t i = 0; i < hLeft.size(); ++i) hLeft[i] = response->data[2 * i];
    const std::vector<double> p = soundPressure(force, hLeft, rate);
    REQUIRE(p.size() == static_cast<std::size_t>(b.frames()));
    double errorText = 0.0;
    for (std::size_t i = 0; i < p.size(); ++i) errorText = std::max(errorText, std::abs(p[i] / kSoundPressureReference - b.data[2 * i]));
    MESSAGE("left against the convolution by hand: ", errorText / peak, " of the peak");
    CHECK(errorText < 1e-5 * peak);
    // the second tone takes the response from the tone cache and equals the first bit for bit
    const std::uint64_t previous = toneCache().status().matches;
    const Sound c = renderTone(with, 60, 500.0, rate);
    CHECK(toneCache().status().matches > previous);
    CHECK(c.data == b.data);
    // a body that does not exist, the tone does not have: it sounds as without a soundboard
    Instrument wrongButton = without;
    wrongButton.layers[0].bodyRef = QStringLiteral("lib:gibt_es_nicht");
    CHECK(soundboardOf(QStringLiteral("lib:gibt_es_nicht")) == nullptr);
    CHECK(renderTone(wrongButton, 60, 500.0, rate).data == a.data);
    toneCache().clear();
}

TEST_CASE("Loop Koerper 31c-7 Body not found (SB1 a)")
{
    // an instrument whose body does not exist: the tone sounds without a soundboard, the report says so once
    toneCache().clear();
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    Instrument instrument;
    instrument.layers[0] = grandpianotest::grandPianoLayer(defaultHammerString(), QStringLiteral("lib:gibt_es_nicht"));
    instrument.keyboard = Keyboard{};
    const QString filePath = tmp.filePath(QStringLiteral("fluegel.lvinst"));
    REQUIRE(saveInstrument(instrument, filePath));
    fake::FakeEngine engine;
    QStringList report;
    const Sounds sounds = loadSounds({toneSound(filePath, 60, 200), toneSound(filePath, 62, 200)}, engine, 48000, &report);
    REQUIRE(sounds.size() == 2);
    REQUIRE(sounds[0] != nullptr);
    CHECK(sounds[0]->frames() > 0);
    CHECK(report == QStringList{QStringLiteral("Body not found: lib:gibt_es_nicht")});
    toneCache().clear();
}

TEST_CASE("Loop body 31c listening samples (LUMIVIZ_31C_WAV)")
{
    // ZA1 a, VA1 a: per body A0, C2, C4, C6, C8 at mf, plus C4 at pp, mf, ff, stereo; per family against its
    // base — the Steinway without soundboard, with soundboard, with the two glass soundboards (as in the program,
    // `renderTone`); the MAESSTRO touchstone RP against MP1–MP3 (test data, not reachable via `lib:` — via the building
    // blocks of the program: force of the hammer string, response from the tone cache, convolution)
    const QString folder = qEnvironmentVariable("LUMIVIZ_31C_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_31C_WAV=<folder> stores listening samples");
        return;
    }
    REQUIRE(QDir().mkpath(folder));
    toneCache().clear();
    const int rate = 48000;
    const std::vector<std::pair<int, int>> mf{{21, -12}, {36, -12}, {60, -12}, {84, -12}, {108, -12}};
    const std::vector<std::pair<int, int>> c4{{60, -26}, {60, -12}, {60, 0}};
    // each tone held 1.2 s, one every 2.5 s; the tail runs over the next one
    const auto distance = static_cast<std::size_t>(2.5 * rate);
    const auto write = [&](const QString& name, const std::vector<float>& sequence) {
        float peak = 0.0f;
        for (const float v : sequence) peak = std::max(peak, std::abs(v));
        REQUIRE(writeWav(QDir(folder).filePath(name + QStringLiteral(".wav")), sequence, rate));
        MESSAGE(name.toStdString(), ": peak ", 20.0 * std::log10(std::max(peak, 1e-9f)), " dBFS");
    };
    const auto place = [&](const QString& name, const auto& tone, const std::vector<std::pair<int, int>>& tones) {
        std::vector<float> sequence;
        std::size_t position = 0;
        for (const auto& [height, velocityLevel] : tones)
        {
            const std::vector<float> k = tone(height, velocityLevel);
            const std::size_t from = 2 * position * distance;
            if (sequence.size() < from + k.size()) sequence.resize(from + k.size(), 0.0f);
            for (std::size_t i = 0; i < k.size(); ++i) sequence[from + i] += k[i];
            ++position;
        }
        write(name, sequence);
    };

    // Family Steinway: through the instrument as in the program
    Instrument without;
    without.layers[0] = grandpianotest::grandPianoLayer();
    without.keyboard = Keyboard{};
    const auto withBody = [&](const char* link) {
        Instrument i = without;
        i.layers[0].bodyRef = QLatin1String(link);
        REQUIRE_MESSAGE(soundboardOf(QLatin1String(link)), link, " not found — start the test exe from the project root");
        return i;
    };
    const std::vector<std::pair<QString, Instrument>> steinway{
        {QStringLiteral("ohne_boden"), without},
        {QStringLiteral("steinway_d"), withBody("lib:steinway_d")},
        {QStringLiteral("glas_wie_holz"), withBody("lib:steinway_d_glass")},
        {QStringLiteral("glas_gleiche_masse"), withBody("lib:steinway_d_glass_same_mass")}};
    int nr = 1;
    for (const auto& [part, set] : {std::pair{QStringLiteral("mf"), mf}, std::pair{QStringLiteral("c4_pp_mf_ff"), c4}})
        for (const auto& [name, instrument] : steinway)
        {
            const Instrument& in = instrument;
            place(QStringLiteral("%1_steinway_%2_%3").arg(nr++, 2, 10, QLatin1Char('0')).arg(part, name),
                 [&](int height, int velocityLevel) {
                     ToneSpec spec;
                     spec.height = height;
                     spec.durationMs = 1200;
                     spec.velocityLevel = velocityLevel;
                     return renderTone(in, spec, rate).data;
                 },
                 set);
        }

    // Family MAESSTRO: the force of the hammer string (like `renderTone`: held 1.2 s, damper below
    // `undampedFrom`), convolved with the response of the body per listening point
    const QString testData = QStringLiteral("projects/apps/LumiViz/tests/common/TestSupport/koerper/");
    const int undampedFrom = kDefaultUndampedFrom;
    for (const auto& [part, set] : {std::pair{QStringLiteral("mf"), mf}, std::pair{QStringLiteral("c4_pp_mf_ff"), c4}})
        for (const char* file : {"maesstro_rp", "maesstro_mp1", "maesstro_mp2", "maesstro_mp3"})
        {
            auto noiseFloor = std::make_shared<SoundboardInSound>();
            REQUIRE_MESSAGE(loadBody(testData + QLatin1String(file) + QStringLiteral(".lvinstbody"), noiseFloor->body), file);
            REQUIRE(noiseFloor->body.listeningPoints.size() == 2);  // left, right as in the program
            noiseFloor->modes = allModes(noiseFloor->body);
            noiseFloor->lengthS = kp::responseLengthS(noiseFloor->modes);
            noiseFloor->fingerprint = QStringLiteral("test:") + QLatin1String(file);
            noiseFloor->left = 0;
            noiseFloor->right = 1;
            place(QStringLiteral("%1_%2_%3").arg(nr++, 2, 10, QLatin1Char('0')).arg(QLatin1String(file).mid(9), part),
                 [&](int height, int velocityLevel) {
                     HammerStrike a;
                     a.key = height;
                     a.hz = toneHz(height);
                     a.velocityLevel = velocityLevel;
                     a.hold = static_cast<std::int64_t>(1.2 * rate);
                     a.damped = height < undampedFrom;
                     a.rate = rate;
                     std::vector<float> force;
                     computeHammerTone(defaultHammerString(), a, force, a.hold + hammerTail(defaultHammerString(), a, std::int64_t{30} * rate));
                     const std::shared_ptr<const Sound> response = soundboardResponseFor(*noiseFloor, height, rate);
                     REQUIRE(response);
                     std::vector<float> stereo;
                     convolveWithSoundboard(force, *response, rate, stereo);
                     return stereo;
                 },
                 set);
        }

    QFile list(QDir(folder).filePath(QStringLiteral("liste.txt")));
    REQUIRE(list.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    list.write("Hoerproben 31c (S151, ZA1 a, VA1 a): die Hammer-Saite des Steinway D durch verschiedene Resonanzboeden.\n"
                "Je Ton 1,2 s gehalten, alle 2,5 s einer; 48 kHz, Stereo (Hoerorte left/right 12 cm ueber den Saiten an\n"
                "MIDI 43 und 86). Teil mf: A0, C2, C4, C6, C8 bei mf (Stufe -12). Teil c4_pp_mf_ff: C4 bei pp, mf, ff\n"
                "(Stufen -26, -12, 0).\n\n"
                "Familie Steinway (01-08, durch das Instrument wie im Programm), je Teil gegeneinander hoeren:\n"
                "  ohne_boden          die Stegkraft, beide Seiten gleich (Einheiten von 200 N - nicht gleich laut gestellt)\n"
                "  steinway_d          der Fichtenboden nach RT-0425 (Grundlage)\n"
                "  glas_wie_holz       Platte aus Floatglas, Dicke wie Holz (6-10 mm), Rippen und Steg Holz\n"
                "  glas_gleiche_masse  Platte aus Floatglas mit der Masse der Holzplatte (0,9-1,5 mm)\n"
                "  Gedachte Instrumente: Bruch nicht gerechnet, in der Daempfung des Glases fehlen Rand und Abstrahlung -\n"
                "  sie klingen vermutlich laenger als echt (DM1 a).\n\n"
                "Familie MAESSTRO (09-16, ueber die Bausteine: Kraft, Antwort, Faltung), je Teil gegeneinander hoeren:\n"
                "  rp   der vereinfachte Steinway von MAESSTRO (Platte 8 mm, zwei Stege, 17 Rippen; Grundlage)\n"
                "  mp1  Platte 16 mm (steifer)\n"
                "  mp2  jede zweite Rippe (doppelter Rippenabstand)\n"
                "  mp3  ohne Rippen\n\n"
                "Pegel mit Boden in Einheiten von 97,3 Pa (kSchalldruckBezug), unnormiert: ob ein Boden lauter oder leiser\n"
                "klingt, gehoert zu ihm. Die Familien sind untereinander nicht gleich gestellt (MAESSTRO ohne Huellkurve der\n"
                "Schicht).\n");
    toneCache().clear();
}

namespace
{

/// The measurement part on one body: time per response, tone, convolution and sound pressure per key.
void measureBody(const kp::Body& body)
{
    const int rate = 48000;
    auto t0 = std::chrono::steady_clock::now();
    const std::vector<kp::ModeInBody> modes = allModes(body);
    MESSAGE("Modes: ", body.modes.size(), " computed, ", modes.size() - body.modes.size(), " drawn; drawing ",
            secondsSince(t0), " s");
    const double lengthS = kp::responseLengthS(modes);
    const auto frames = static_cast<std::size_t>(std::ceil(lengthS * rate));
    MESSAGE("Response: ", lengthS, " s, ", frames, " samples, FFT ", lumi::core_models::powerOfTwoFrom(frames), "; als float ",
            frames * 4.0 / 1048576.0, " MB per response, 88 x 2 listening points ", 176.0 * frames * 4.0 / 1048576.0, " MB");

    // (1) time per response, one thread
    for (const int key : {21, 40, 41, 60, 88, 108})
    {
        t0 = std::chrono::steady_clock::now();
        const std::vector<double> h = soundboardResponse(modes, static_cast<std::size_t>(bridgePointOf(body, key)), 0, rate, lengthS);
        MESSAGE("Response key ", key, ": ", secondsSince(t0), " s");
    }

    // (2) tone, convolution and sound pressure per key at the highest velocity level (0), held one second
    const HammerString& stringIndex = defaultHammerString();
    const int undampedFrom = kDefaultUndampedFrom;
    struct Result
    {
        int key = 0;
        double peakPa[2] = {0.0, 0.0};
        double toneS = 0.0, responseS = 0.0, convolutionS = 0.0;
        std::size_t toneFrames = 0;
    };
    const auto compute = [&](int key) {
        Result e;
        e.key = key;
        HammerStrike a;
        a.key = key;
        a.hz = toneHz(key);
        a.velocityLevel = 0;
        a.hold = rate;
        a.damped = key < undampedFrom;
        a.rate = rate;
        auto t = std::chrono::steady_clock::now();
        const std::int64_t frames = a.hold + hammerTail(stringIndex, a, std::int64_t{30} * rate);
        std::vector<float> force;
        computeHammerTone(stringIndex, a, force, frames);
        e.toneS = secondsSince(t);
        e.toneFrames = force.size();
        const auto j = static_cast<std::size_t>(bridgePointOf(body, key));
        for (std::size_t o = 0; o < 2; ++o)
        {
            t = std::chrono::steady_clock::now();
            const std::vector<double> h = soundboardResponse(modes, j, o, rate, lengthS);
            e.responseS += secondsSince(t);
            t = std::chrono::steady_clock::now();
            const std::vector<double> p = soundPressure(force, h, rate);
            e.convolutionS += secondsSince(t);
            for (const double v : p) e.peakPa[o] = std::max(e.peakPa[o], std::abs(v));
        }
        return e;
    };
    t0 = std::chrono::steady_clock::now();
    std::vector<Result> all;
    for (int from = 21; from <= 108; from += 8)  // eight at a time — one key takes about 70 MB
    {
        std::vector<std::future<Result>> running;
        for (int key = from; key < from + 8 && key <= 108; ++key) running.push_back(std::async(std::launch::async, compute, key));
        for (auto& f : running) all.push_back(f.get());
    }
    MESSAGE("88 keys, eight each at once: ", secondsSince(t0), " s");
    const Result* loudest = &all.front();
    double convolutionMax = 0.0, responseMax = 0.0;
    std::size_t toneMax = 0;
    for (const Result& e : all)
    {
        if (std::max(e.peakPa[0], e.peakPa[1]) > std::max(loudest->peakPa[0], loudest->peakPa[1])) loudest = &e;
        convolutionMax = std::max(convolutionMax, e.convolutionS / 2.0);
        responseMax = std::max(responseMax, e.responseS / 2.0);
        toneMax = std::max(toneMax, e.toneFrames);
        if (e.key % 12 == 0 || e.key == 21 || e.key == 108)
            MESSAGE("Key ", e.key, ": peak ", 20.0 * std::log10(e.peakPa[0] / 20e-6), " / ",
                    20.0 * std::log10(e.peakPa[1] / 20e-6), " dB SPL (left / right), tone ", e.toneFrames / double(rate),
                    " s, response per listening point ", e.responseS / 2.0, " s, convolution per listening point ", e.convolutionS / 2.0, " s");
    }
    const double peak = std::max(loudest->peakPa[0], loudest->peakPa[1]);
    MESSAGE("loudest tone: key ", loudest->key, ", peak ", peak, " Pa = ", 20.0 * std::log10(peak / 20e-6),
            " dB SPL; kSoundPressureReference for −6 dBFS peak: ", peak / std::pow(10.0, -6.0 / 20.0), " Pa");
    MESSAGE("at most (measured in parallel): response ", responseMax, " s, convolution ", convolutionMax, " s; longest tone ",
            toneMax / double(rate), " s");
    MESSAGE("with the fixed reference (kSoundPressureReference ", kSoundPressureReference, " Pa): loudest tone ",
            20.0 * std::log10(peak / kSoundPressureReference), " dBFS");
}

}  // namespace

TEST_CASE("Loop body 31c-7 measuring part (AW1 a; FT1 a; PG1 a)")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_31C7_MEASUREMENT") != 1)
    {
        MESSAGE("LUMIVIZ_31C7_MEASUREMENT not set — the measuring part does not run");
        return;
    }
    // every bundled body (S151, 31c-8: PG1 a tips if a variant goes above 0 dBFS at the fixed reference)
    const QDir folder(QStringLiteral("asset/loop/instrument_bodies"));
    const QStringList names = folder.entryList({QStringLiteral("*.lvinstbody")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(!names.isEmpty(), "start the test exe from the project root");
    for (const QString& name : names)
    {
        MESSAGE("=== ", name.toStdString());
        kp::Body body;
        REQUIRE(loadBody(folder.filePath(name), body));
        measureBody(body);
    }
}
