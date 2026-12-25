/**
 ****************************************************************************************
 * @file   test_LoopStringKs.cpp
 * @brief  String instruments, stage 23c: the *Extended KS* string — measured on the
 *         computed tone (docs/audio/Saiten_Konzept.md; decisions by Patrik S132:
 *         S-K1 a + b, S-K2 b, S-K3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without audio, without engine, without a Qt application. Every control has a known effect,
 * and that is what is measured: the pitch, Ring time (the fundamental falls by 60 dB in this
 * time, equal at every pitch), Pluck position (at a quarter the fourth
 * partial is missing), High damping and Pluck (the highs), Stiffness (the overtones
 * lie higher), String variation (a low string is darker). *Classic* stays
 * as it was. `LUMIVIZ_23C_WAV=<folder>` writes listening samples.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Recording.hpp"  // writeWav
#include "loop/Instrument.hpp"
#include "loop/StringSets.hpp"

#include "StringMeasurement.hpp"  // magnitude, peak, cent, dB, partial

#include <QDir>
#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

using namespace lumi::loop;

namespace
{

using namespace stringtest;
constexpr int kRate = kStringRate;

/// An instrument with one *Extended KS* string; `position` changes the layer.
template <class F>
Instrument ksString(F position)
{
    Instrument instrument;
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::String;
    s.stringModel = StringModel::ExtendedKs;
    s.attackMs = 1.0;
    s.releaseMs = 200.0;
    s.highDamping = 0.0;
    s.stiffness = 0.0;
    s.pluckHardness = 1.0;
    s.ringSeconds = 6.0;
    position(s);
    return instrument;
}
Instrument ksString()
{
    return ksString([](Layer&) {});
}

}  // namespace

TEST_CASE("Loop string KS: the file — the controls only on an Extended KS string; Classic as before")
{
    Instrument ks = ksString([](Layer& s) {
        s.pluckPosition = 0.2;
        s.pluckHardness = 0.3;
        s.ringSeconds = 2.5;
        s.highDamping = 0.6;
        s.stiffness = 0.4;
        s.stringVariation = 0.7;
    });
    const QJsonObject json = asJson(ks);
    const QJsonObject layer = json.value(QStringLiteral("layers")).toArray().at(0).toObject();
    CHECK(layer.value(QStringLiteral("stringModel")).toString() == QStringLiteral("extendedKS"));
    CHECK(layer.value(QStringLiteral("pluckPosition")).toDouble() == 0.2);
    CHECK(layer.value(QStringLiteral("ringTime")).toDouble() == 2.5);
    Instrument loaded;
    REQUIRE(fromJson(json, loaded));
    CHECK(loaded == ks);

    // Classic: no field of the new string, the old values stay
    Instrument classic;
    classic.layers[0].oscillation = Oscillation::String;
    const QJsonObject old = asJson(classic).value(QStringLiteral("layers")).toArray().at(0).toObject();
    for (const char* field : {"stringModel", "pluckPosition", "pluck", "ringTime", "highDamping", "stiffness", "stringVariation"})
        CHECK_FALSE(old.contains(QLatin1String(field)));
    CHECK(old.contains(QStringLiteral("damping")));
    // an unknown method reads as Classic; values outside are brought into their limits
    QJsonObject wild = layer;
    wild[QStringLiteral("stringModel")] = QStringLiteral("quantum");
    wild[QStringLiteral("pluckPosition")] = 0.9;
    wild[QStringLiteral("ringTime")] = 999.0;
    QJsonObject root = json;
    root[QStringLiteral("layers")] = QJsonArray{wild};
    REQUIRE(fromJson(root, loaded));
    CHECK(loaded.layers[0].stringModel == StringModel::Classic);
    CHECK(loaded.layers[0].pluckPosition == kPluckPositionMax);
    CHECK(loaded.layers[0].ringSeconds == kRingSecondsMax);
}

TEST_CASE("Loop string KS: Classic computes as before — the new controls have no effect there")
{
    Instrument classic;
    classic.layers[0].oscillation = Oscillation::String;
    const Sound previous = renderTone(classic, 57, 600.0, kRate);
    Instrument withControls = classic;
    Layer& s = withControls.layers[0];
    s.pluckPosition = 0.4;
    s.pluckHardness = 0.1;
    s.ringSeconds = 0.5;
    s.highDamping = 1.0;
    s.stiffness = 1.0;
    s.stringVariation = 1.0;
    withControls.strings = StringSet{tuningTemplates()[0].openNote, 0, StringChoice::PerSound};
    CHECK(renderTone(withControls, 57, 600.0, kRate).data == previous.data);
    CHECK(renderTone(withControls, ToneSpec{QString(), 57, 600, 0, 0}, kRate).data == previous.data);
}

TEST_CASE("Loop string KS: the pitch is right — with every High damping and without Stiffness")
{
    for (const int height : {33, 45, 57, 69, 81})
        for (const double treble : {0.0, 0.5, 1.0})
        {
            CAPTURE(height);
            CAPTURE(treble);
            const Sound tone = renderTone(ksString([&](Layer& s) { s.highDamping = treble; }), height, 2000.0, kRate);
            const double target = toneHz(height);
            CHECK(std::abs(cent(peak(tone, target, 60.0), target)) < 3.0);
        }
}

TEST_CASE("Loop string KS: Ring time — the fundamental falls by 60 dB in this time at every pitch")
{
    for (const int height : {40, 57, 76})
        for (const double seconds : {1.0, 3.0})
        {
            CAPTURE(height);
            CAPTURE(seconds);
            const Sound tone = renderTone(ksString([&](Layer& s) { s.ringSeconds = seconds; }), height, 4000.0, kRate);
            const double f0 = peak(tone, toneHz(height), 30.0);
            const double a = magnitude(tone, f0, 0.2, 0.2);
            const double b = magnitude(tone, f0, 0.8, 0.2);
            const double dbPerSecond = (db(a) - db(b)) / 0.6;
            const double t60 = 60.0 / dbPerSecond;
            MESSAGE("Ring time " << seconds << " s at " << toneName(height).toStdString() << ": measured " << t60 << " s");
            CHECK(t60 == doctest::Approx(seconds).epsilon(0.15));
        }
}

TEST_CASE("Loop string KS: Pluck position — at a quarter the fourth partial is missing")
{
    const double f0 = toneHz(45);
    const Sound quarter = renderTone(ksString([](Layer& s) { s.pluckPosition = 0.25; }), 45, 1000.0, kRate);
    const double t3 = partial(quarter, f0, 3);
    const double t4 = partial(quarter, f0, 4);
    const double t5 = partial(quarter, f0, 5);
    MESSAGE("Pluck position 1/4: partial 4 against 3 " << db(t4 / t3) << " dB, against 5 " << db(t4 / t5) << " dB");
    CHECK(db(t4 / t3) < -15.0);
    CHECK(db(t4 / t5) < -15.0);
    // at a fifth the fifth one is missing, the fourth is there
    const Sound fifth = renderTone(ksString([](Layer& s) { s.pluckPosition = 0.2; }), 45, 1000.0, kRate);
    CHECK(db(partial(fifth, f0, 5) / partial(fifth, f0, 4)) < -15.0);
    CHECK(db(partial(fifth, f0, 4) / partial(fifth, f0, 3)) > -10.0);
}

TEST_CASE("Loop string KS: High damping and Pluck make the highs softer")
{
    const double f0 = toneHz(45);
    const auto bright = [&](const Instrument& instrument) {
        const Sound tone = renderTone(instrument, 45, 1500.0, kRate);
        const double h = peak(tone, 7.0 * f0, 40.0, 0.4, 0.3);
        return db(magnitude(tone, h, 0.4, 0.3) / magnitude(tone, peak(tone, f0, 30.0, 0.4, 0.3), 0.4, 0.3));
    };
    const double little = bright(ksString([](Layer& s) { s.highDamping = 0.1; }));
    const double much = bright(ksString([](Layer& s) { s.highDamping = 0.9; }));
    MESSAGE("partial 7 against the fundamental after 0.4 s: High damping 0.1 " << little << " dB, 0,9 " << much << " dB");
    CHECK(much < little - 6.0);
    const double hard = bright(ksString([](Layer& s) { s.pluckHardness = 1.0; }));
    const double soft = bright(ksString([](Layer& s) { s.pluckHardness = 0.0; }));
    MESSAGE("Pluck hart " << hard << " dB, soft " << soft << " dB");
    CHECK(soft < hard - 6.0);
}

TEST_CASE("Loop string KS: Stiffness raises the overtones — the fundamental stays")
{
    const double f0 = toneHz(40);
    const auto partialPlacement = [&](double stiffness) {
        const Sound tone = renderTone(ksString([&](Layer& s) { s.stiffness = stiffness; }), 40, 2000.0, kRate);
        const double reason = peak(tone, f0, 40.0);
        const double eighth = peak(tone, 8.0 * reason, 150.0, 0.1, 0.5);
        return std::pair{reason, cent(eighth, 8.0 * reason)};
    };
    const auto [baseWithout, without] = partialPlacement(0.0);
    const auto [baseWith, with] = partialPlacement(1.0);
    MESSAGE("partial 8 against 8 x fundamental: Stiffness 0 " << without << " Cent, Stiffness 1 " << with << " Cent");
    CHECK(std::abs(without) < 5.0);
    CHECK(with > without + 10.0);
    CHECK(std::abs(cent(baseWithout, f0)) < 3.0);
    CHECK(std::abs(cent(baseWith, f0)) < 3.0);
}

TEST_CASE("Loop string KS: String variation — the same note on a lower string sounds darker")
{
    // E3 on the low E string (thick) and on the D string
    const auto tone = [](double difference, int stringIndex) {
        Instrument instrument = ksString([&](Layer& s) {
            s.stringVariation = difference;
            s.highDamping = 0.2;
        });
        instrument.strings = StringSet{tuningTemplates()[0].openNote, 0, StringChoice::PerSound};
        return renderTone(instrument, ToneSpec{QString(), 52, 1500, stringIndex, 0}, kRate);
    };
    const double f0 = toneHz(52);
    const auto bright = [&](const Sound& k) {
        return db(magnitude(k, peak(k, 6.0 * f0, 60.0, 0.3, 0.3), 0.3, 0.3) / magnitude(k, peak(k, f0, 30.0, 0.3, 0.3), 0.3, 0.3));
    };
    CHECK(tone(0.0, 0).data == tone(0.0, 2).data);  // equal without a difference
    const double thick = bright(tone(1.0, 0));
    const double thinner = bright(tone(1.0, 2));
    MESSAGE("partial 6 against the fundamental: low E string " << thick << " dB, D string " << thinner << " dB");
    CHECK(thick < thinner - 3.0);
    // without a string no thickness: like the thinnest one
    CHECK(tone(1.0, -1).data == tone(1.0, 5).data);
}

TEST_CASE("Loop string KS: every tone in the key range stays finite and within bounds with every setting")
{
    for (const int height : {kPitchMin, 40, 64, 88, kPitchMax})
        for (const double value : {0.0, 1.0})
        {
            CAPTURE(height);
            CAPTURE(value);
            const Instrument instrument = ksString([&](Layer& s) {
                s.highDamping = value;
                s.stiffness = value;
                s.pluckHardness = value;
                s.pluckPosition = value > 0.0 ? kPluckPositionMax : kPluckPositionMin;
                s.ringSeconds = value > 0.0 ? kRingSecondsMax : kRingSecondsMin;
            });
            const Sound tone = renderTone(instrument, height, 500.0, 48000);
            bool isFinite = true;
            float largest = 0.0f;
            for (const float x : tone.data)
            {
                if (!std::isfinite(x)) isFinite = false;
                largest = std::max(largest, std::abs(x));
            }
            CHECK(isFinite);
            CHECK(largest <= 0.9f);
            CHECK(largest > 0.001f);  // it sounds
            CHECK(std::abs(tone.data[tone.data.size() - 2]) < 0.002f);  // and ends at zero
            CHECK(renderTone(instrument, height, 500.0, 48000).data == tone.data);  // the same call, the same values
        }
}

TEST_CASE("Loop string KS: listening samples (LUMIVIZ_23C_WAV)")
{
    const QString folder = qEnvironmentVariable("LUMIVIZ_23C_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_23C_WAV=<folder> stores listening samples");
        return;
    }
    REQUIRE(QDir().mkpath(folder));
    struct Probe
    {
        const char* name;
        Instrument instrument;
    };
    Instrument classic;
    classic.layers[0].oscillation = Oscillation::String;
    const std::vector<Probe> probes = {
        {"00_classic", classic},
        {"01_ks_vorgabe", ksString([](Layer& s) { s = Layer{}; s.oscillation = Oscillation::String; s.stringModel = StringModel::ExtendedKs; })},
        {"02_ks_pluck_mitte", ksString([](Layer& s) { s.pluckPosition = 0.5; })},
        {"03_ks_pluck_steg", ksString([](Layer& s) { s.pluckPosition = 0.04; })},
        {"04_ks_finger", ksString([](Layer& s) { s.pluckHardness = 0.0; s.highDamping = 0.4; })},
        {"05_ks_kurz", ksString([](Layer& s) { s.ringSeconds = 0.4; })},
        {"06_ks_dunkel", ksString([](Layer& s) { s.highDamping = 0.9; })},
        {"07_ks_steif", ksString([](Layer& s) { s.stiffness = 1.0; })},
    };
    for (const Probe& probe : probes)
    {
        // a small sequence: E2, A2, E3, A3, E4, half a second apart, every tone 2 s
        std::vector<float> sequence(static_cast<std::size_t>(2 * kRate * 5), 0.0f);
        int nr = 0;
        for (const int height : {40, 45, 52, 57, 64})
        {
            const Sound tone = renderTone(probe.instrument, height, 2000.0, kRate);
            const auto from = static_cast<std::size_t>(2 * nr * kRate / 2);
            for (std::size_t i = 0; i < tone.data.size() && from + i < sequence.size(); ++i) sequence[from + i] += tone.data[i] * 0.5f;
            ++nr;
        }
        REQUIRE(writeWav(QDir(folder).filePath(QString::fromLatin1(probe.name) + QStringLiteral(".wav")), sequence, kRate));
    }
    MESSAGE(probes.size() << " listening samples in " << folder.toStdString());
}
