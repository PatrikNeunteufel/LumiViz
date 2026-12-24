/**
 ****************************************************************************************
 * @file   test_LoopStringWg.cpp
 * @brief  String instruments, stage 23d (first part): the *Waveguide* string, the scale length
 *         and the pickups as sampling positions — measured on the computed tone
 *         (docs/audio/Saiten_Konzept.md; decisions by Patrik S132: S-K1 a, S-K5 a, S-U3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without audio, without engine, without a Qt application. The resonance of the pickups with the cable
 * comes in the second part of 23d. Measured: pitch and ring time as for *Extended KS*;
 * the pluck position and the placement of a pickup each cancel the partials with
 * a node there; a humbucker (two coils, 18 mm) takes away the partials whose half
 * wavelength is 18 mm; *Pickup select*; the piezo high-pass (106 Hz).
 * `LUMIVIZ_23D_WAV=<folder>` writes listening samples.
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
#include <sstream>
#include <vector>

using namespace lumi::loop;
using namespace stringtest;

namespace
{

constexpr int kRate = kStringRate;

template <class F>
Instrument wgString(F position)
{
    Instrument instrument;
    instrument.strings = StringSet{tuningTemplates()[0].openNote, 0, StringChoice::PerSound, 648.0};
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::String;
    s.stringModel = StringModel::Waveguide;
    s.attackMs = 1.0;
    s.releaseMs = 200.0;
    s.highDamping = 0.0;
    s.stiffness = 0.0;
    s.pluckHardness = 1.0;
    s.ringSeconds = 6.0;
    s.stringVariation = 0.0;
    position(s);
    return instrument;
}

}  // namespace

TEST_CASE("Loop string WG: the file — Waveguide; pickup; scale length")
{
    Instrument wg = wgString([](Layer& s) {
        s.pickupNeck = Pickup{PickupKind::SingleCoil, 152.0};
        s.pickupBridge = Pickup{PickupKind::Humbucker, 41.0};
        s.pickupSelection = PickupSelection::Bridge;
    });
    const QJsonObject json = asJson(wg);
    const QJsonObject layer = json.value(QStringLiteral("layers")).toArray().at(0).toObject();
    CHECK(layer.value(QStringLiteral("stringModel")).toString() == QStringLiteral("waveguide"));
    CHECK(layer.value(QStringLiteral("pickupNeck")).toObject().value(QStringLiteral("type")).toString() == QStringLiteral("singleCoil"));
    CHECK(layer.value(QStringLiteral("pickupBridge")).toObject().value(QStringLiteral("position")).toDouble() == 41.0);
    CHECK(layer.value(QStringLiteral("pickupSelect")).toString() == QStringLiteral("bridge"));
    CHECK(json.value(QStringLiteral("strings")).toObject().value(QStringLiteral("scale")).toDouble() == 648.0);
    Instrument loaded;
    REQUIRE(fromJson(json, loaded));
    CHECK(loaded == wg);

    // Extended KS carries no pickups; a scale length of 0 is not in the file
    Instrument ks = wg;
    ks.layers[0].stringModel = StringModel::ExtendedKs;
    ks.strings.scaleLengthMm = 0.0;
    const QJsonObject ksJson = asJson(ks);
    CHECK_FALSE(ksJson.value(QStringLiteral("layers")).toArray().at(0).toObject().contains(QStringLiteral("pickupNeck")));
    CHECK_FALSE(ksJson.value(QStringLiteral("strings")).toObject().contains(QStringLiteral("scale")));
    CHECK(scaleLengthOf(ks.strings) == kScaleLengthDefaultMm);
    // Limits
    StringSet wild = wg.strings;
    wild.scaleLengthMm = 5000.0;
    sanitizeStrings(wild);
    CHECK(wild.scaleLengthMm == kScaleLengthMaxMm);
    wild.scaleLengthMm = -3.0;
    sanitizeStrings(wild);
    CHECK(wild.scaleLengthMm == 0.0);
}

TEST_CASE("Loop string WG: pitch and Ring time as Extended KS")
{
    for (const int height : {40, 57, 76})
    {
        CAPTURE(height);
        const Sound tone = renderTone(wgString([](Layer& s) { s.ringSeconds = 2.0; }), height, 3000.0, kRate);
        const double target = toneHz(height);
        const double f0 = peak(tone, target, 60.0);
        CHECK(std::abs(cent(f0, target)) < 3.0);
        const double t60 = 60.0 / ((db(magnitude(tone, f0, 0.2, 0.2)) - db(magnitude(tone, f0, 0.8, 0.2))) / 0.6);
        MESSAGE("Waveguide " << toneName(height).toStdString() << ": Ring time 2 s, measured " << t60 << " s");
        CHECK(t60 == doctest::Approx(2.0).epsilon(0.15));
    }
}

TEST_CASE("Loop string WG: the pluck point and the placement of the pickup cancel their partials")
{
    const double f0 = toneHz(45);
    // plucked at a quarter, picked up at the bridge: the fourth partial is missing
    const Sound quarter = renderTone(wgString([](Layer& s) { s.pluckPosition = 0.25; }), 45, 1000.0, kRate);
    const double a = db(partial(quarter, f0, 4) / partial(quarter, f0, 3));
    MESSAGE("Waveguide, pluck 1/4: partial 4 against 3 " << a << " dB");
    CHECK(a < -15.0);
    // a single coil at a fifth of the scale length (from the bridge): the fifth is missing, plucked elsewhere
    const Sound pickup = renderTone(wgString([](Layer& s) {
                                          s.pluckPosition = 0.13;
                                          s.pickupBridge = Pickup{PickupKind::SingleCoil, 648.0 / 5.0};
                                      }),
                                      45, 1000.0, kRate);
    const double b = db(partial(pickup, f0, 5) / partial(pickup, f0, 4));
    MESSAGE("Single coil at 1/5: partial 5 against 4 " << b << " dB");
    CHECK(b < -15.0);
    // the same string without a pickup has the fifth
    const Sound acoustic = renderTone(wgString([](Layer& s) { s.pluckPosition = 0.13; }), 45, 1000.0, kRate);
    CHECK(db(partial(acoustic, f0, 5) / partial(acoustic, f0, 4)) > -10.0);
}

TEST_CASE("Loop string WG: a humbucker takes away the partials whose half wavelength is 18 mm")
{
    // E2 on 648 mm: partial n has a half wavelength of 648/n mm; at n = 36 that is 18 mm
    const double f0 = toneHz(40);
    const auto tone = [](PickupKind kind) {
        return renderTone(wgString([&](Layer& s) {
                              s.pluckPosition = 0.11;
                              s.pickupBridge = Pickup{kind, 40.0};
                          }),
                          40, 1000.0, kRate);
    };
    const Sound simple = tone(PickupKind::SingleCoil);
    const Sound doubled = tone(PickupKind::Humbucker);
    const double gap = db(partial(doubled, f0, 36) / partial(simple, f0, 36));
    const double low = db(partial(doubled, f0, 3) / partial(simple, f0, 3));
    MESSAGE("Humbucker against Single coil: partial 3 " << low << " dB, partial 36 " << gap << " dB");
    // both are scaled to the same level: the low partials lie close together
    CHECK(std::abs(low) < 3.0);
    CHECK(gap < -12.0);
}

TEST_CASE("Loop string WG: Pickup select — Neck; Bridge; Both; one at None")
{
    const auto tone = [](PickupSelection choice, PickupKind neck = PickupKind::SingleCoil) {
        return renderTone(wgString([&](Layer& s) {
                              s.pickupNeck = Pickup{neck, 160.0};
                              s.pickupBridge = Pickup{PickupKind::SingleCoil, 40.0};
                              s.pickupSelection = choice;
                          }),
                          45, 600.0, kRate);
    };
    const Sound neck = tone(PickupSelection::Neck);
    const Sound bridge = tone(PickupSelection::Bridge);
    const Sound both = tone(PickupSelection::Both);
    CHECK(neck.data != bridge.data);
    REQUIRE(both.data.size() == neck.data.size());
    double deviation = 0.0;
    for (std::size_t i = 0; i < both.data.size(); ++i)
        deviation = std::max(deviation, std::abs(static_cast<double>(both.data[i]) -
                                                   0.5 * (static_cast<double>(neck.data[i]) + bridge.data[i])));
    CHECK(deviation < 1e-5);  // Both is half of each
    // if the neck is set to None, Neck means the bridge
    CHECK(tone(PickupSelection::Neck, PickupKind::None).data == bridge.data);
    // the bridge pickup sounds brighter than the one at the neck (more high partials)
    const double f0 = toneHz(45);
    const auto bright = [&](const Sound& k) { return db(partial(k, f0, 9) / partial(k, f0, 1)); };
    MESSAGE("partial 9 against 1: Neck " << bright(neck) << " dB, Bridge " << bright(bridge) << " dB");
    CHECK(bright(bridge) > bright(neck) + 3.0);
}

TEST_CASE("Loop string WG: the piezo takes the force at the bridge through its high-pass at 106 Hz")
{
    // E1 (41.2 Hz): the high-pass lets |H| = f / sqrt(f^2 + 106^2) through, about −8.7 dB
    const double f0 = toneHz(28);
    const auto tone = [](PickupKind kind) {
        return renderTone(wgString([&](Layer& s) { s.pickupBridge = Pickup{kind, 0.0}; }), 28, 2000.0, kRate);
    };
    const Sound acoustic = tone(PickupKind::None);
    const Sound piezo = tone(PickupKind::Piezo);
    const double reason = db(magnitude(piezo, f0, 0.3, 0.6) / magnitude(acoustic, f0, 0.3, 0.6));
    const double target = db(f0 / std::sqrt(f0 * f0 + 106.0 * 106.0));
    MESSAGE("Piezo against acoustic at the fundamental E1: " << reason << " dB (first-order high-pass: " << target << " dB)");
    CHECK(reason == doctest::Approx(target).epsilon(0.15));
    // far up it lets almost everything through
    CHECK(db(partial(piezo, f0, 30) / partial(acoustic, f0, 30)) > -1.0);
}

TEST_CASE("Loop string WG: Cable — the resonance of a magnetic pickup from measured values")
{
    // the reference values (Saiten_Konzept §6b): single coil 3.5 kHz at 600 pF, +4 dB; humbucker 3 kHz at 450 pF, Q 1.83
    const Resonance single = pickupResonance(PickupKind::SingleCoil, 600.0);
    CHECK(single.hz == doctest::Approx(3500.0));
    CHECK(db(single.qFactor) == doctest::Approx(4.0));
    const Resonance humbucker = pickupResonance(PickupKind::Humbucker, 450.0);
    CHECK(humbucker.hz == doctest::Approx(3000.0));
    CHECK(humbucker.qFactor == doctest::Approx(1.83));
    // four times the capacitance: half the frequency (f ∝ 1/√C), the Q factor stays
    CHECK(pickupResonance(PickupKind::Humbucker, 1800.0).hz == doctest::Approx(1500.0));
    CHECK(pickupResonance(PickupKind::Humbucker, 1800.0).qFactor == doctest::Approx(1.83));
    // Piezo and None have none
    CHECK(pickupResonance(PickupKind::Piezo, 500.0).hz == 0.0);
    CHECK(pickupResonance(PickupKind::None, 500.0).hz == 0.0);
    // Limits: the cable is clamped to kCableMinPf … kCableMaxPf
    CHECK(pickupResonance(PickupKind::SingleCoil, 1.0).hz == doctest::Approx(3500.0 * std::sqrt(600.0 / kCableMinPf)));
    CHECK(pickupResonance(PickupKind::SingleCoil, 1e6).hz == doctest::Approx(3500.0 * std::sqrt(600.0 / kCableMaxPf)));

    // in the tone: a short cable lets clearly more through around 5 kHz than a long one
    const double f0 = toneHz(52);
    const auto bright = [&](double pf) {
        const Sound tone = renderTone(wgString([&](Layer& s) {
                                         s.pickupBridge = Pickup{PickupKind::SingleCoil, 41.0};
                                         s.cablePf = pf;
                                     }),
                                     52, 1000.0, kRate);
        const int k = static_cast<int>(std::lround(5000.0 / f0));
        return db(partial(tone, f0, k) / partial(tone, f0, 1));
    };
    const double brief = bright(300.0);
    const double longLength = bright(1500.0);
    MESSAGE("Single coil, partial around 5 kHz against the fundamental: 300 pF " << brief << " dB, 1500 pF " << longLength << " dB");
    CHECK(brief > longLength + 10.0);
    // the file carries Cable
    Instrument withCable = wgString([](Layer& s) { s.cablePf = 820.0; });
    Instrument loaded;
    REQUIRE(fromJson(asJson(withCable), loaded));
    CHECK(loaded.layers[0].cablePf == 820.0);
}

TEST_CASE("Loop string WG: every tone in the key range stays finite and within bounds")
{
    for (const int height : {kPitchMin, 40, 64, 88, kPitchMax})
        for (const PickupKind kind : {PickupKind::None, PickupKind::SingleCoil, PickupKind::Humbucker, PickupKind::Piezo})
        {
            CAPTURE(height);
            CAPTURE(static_cast<int>(kind));
            const Instrument instrument = wgString([&](Layer& s) {
                s.highDamping = 0.5;
                s.stiffness = 1.0;
                s.pickupNeck = Pickup{kind, 160.0};
                s.pickupBridge = Pickup{kind, 5.0};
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
            CHECK(largest > 0.0005f);
            CHECK(std::abs(tone.data[tone.data.size() - 2]) < 0.002f);
        }
}

TEST_CASE("Loop string WG: a magnetic pickup is as loud as acoustic and the peak at most 0.9 (S-K11 a)")
{
    const auto effectiveStart = [](const Sound& tone, float& peak) {
        const std::size_t frames = tone.data.size() / 2;
        const std::size_t start = std::min(frames, static_cast<std::size_t>(kRate / 10));
        double q = 0.0;
        peak = 0.0f;
        for (std::size_t i = 0; i < frames; ++i)
        {
            const double x = tone.data[2 * i];
            if (i < start) q += x * x;
            peak = std::max(peak, std::abs(tone.data[2 * i]));
        }
        return std::sqrt(q / static_cast<double>(start));
    };
    const std::vector<std::pair<const char*, Pickup>> kinds = {
        {"Single Neck", {PickupKind::SingleCoil, 152.0}},
        {"Single Bridge", {PickupKind::SingleCoil, 41.0}},
        {"Humbucker Bridge", {PickupKind::Humbucker, 41.0}},
    };
    // the defaults of the layer (pluck, high damping, stiffness), as in the program
    const auto defaultValue = [](Layer& s) {
        const Layer empty;
        s.pluckPosition = empty.pluckPosition;
        s.pluckHardness = empty.pluckHardness;
        s.ringSeconds = empty.ringSeconds;
        s.highDamping = empty.highDamping;
        s.stiffness = empty.stiffness;
    };
    for (const int height : {28, 40, 52, 64, 76})
    {
        float peakAcoustic = 0.0f;
        const double acoustic = effectiveStart(renderTone(wgString(defaultValue), height, 600.0, kRate), peakAcoustic);
        for (const auto& kind : kinds)
        {
            const char* const name = kind.first;
            const Pickup pickup = kind.second;
            CAPTURE(height);
            CAPTURE(name);
            float peak = 0.0f;
            const double level = effectiveStart(renderTone(wgString([&](Layer& s) {
                                                                defaultValue(s);
                                                                s.pickupBridge = pickup;
                                                                s.pickupSelection = PickupSelection::Bridge;
                                                            }),
                                                            height, 600.0, kRate),
                                                peak);
            CHECK(peak <= 0.9f + 1e-4f);
            // never louder than acoustic; from E3 (52) the limit of the peak no longer applies
            CHECK(db(level / acoustic) <= 0.5);
            if (height >= 52) CHECK(std::abs(db(level / acoustic)) <= 1.0);
        }
    }
}

TEST_CASE("Loop string WG: measurement — the scaling of the pickups against the acoustic pickup point")
{
    // only reports numbers (S133, S-P2 a): per pickup and note the finished tone against the acoustic one,
    // in the first tenth (that is where it is scaled) and over the whole tone; plus the peak that a
    // pure matching of the RMS value in the first tenth would give
    const auto defaultValue = [](Layer& s) {
        const Layer empty;
        s.pluckPosition = empty.pluckPosition;
        s.pluckHardness = empty.pluckHardness;
        s.ringSeconds = empty.ringSeconds;
        s.highDamping = empty.highDamping;
        s.stiffness = empty.stiffness;
    };
    struct Kind
    {
        const char* name;
        Instrument instrument;
    };
    const std::vector<Kind> kinds = {
        {"akustisch", wgString(defaultValue)},
        {"Single Neck", wgString([&](Layer& s) { defaultValue(s); s.pickupNeck = {PickupKind::SingleCoil, 152.0}; s.pickupSelection = PickupSelection::Neck; })},
        {"Single Bridge", wgString([&](Layer& s) { defaultValue(s); s.pickupBridge = {PickupKind::SingleCoil, 41.0}; s.pickupSelection = PickupSelection::Bridge; })},
        {"Humbucker Bridge", wgString([&](Layer& s) { defaultValue(s); s.pickupBridge = {PickupKind::Humbucker, 41.0}; s.pickupSelection = PickupSelection::Bridge; })},
        {"Both", wgString([&](Layer& s) { defaultValue(s); s.pickupNeck = {PickupKind::SingleCoil, 152.0}; s.pickupBridge = {PickupKind::SingleCoil, 41.0}; })},
        {"Piezo", wgString([&](Layer& s) { defaultValue(s); s.pickupBridge = {PickupKind::Piezo, 0.0}; s.pickupSelection = PickupSelection::Bridge; })},
    };
    struct Values
    {
        double rmsStart = 0.0, rmsWhole = 0.0, peak = 0.0;
    };
    const auto measureTone = [](const Sound& tone) {
        Values w;
        const std::size_t frames = tone.data.size() / 2;
        const auto start = static_cast<std::size_t>(kRate / 10);
        double qa = 0.0;
        double qg = 0.0;
        for (std::size_t i = 0; i < frames; ++i)
        {
            const double x = tone.data[2 * i];
            qg += x * x;
            if (i < start) qa += x * x;
            w.peak = std::max(w.peak, std::abs(x));
        }
        w.rmsStart = std::sqrt(qa / static_cast<double>(std::min(start, frames)));
        w.rmsWhole = std::sqrt(qg / static_cast<double>(frames));
        return w;
    };
    for (const int height : {28, 40, 45, 52, 57, 64, 76})
    {
        const Values acoustic = measureTone(renderTone(kinds[0].instrument, height, 2000.0, kRate));
        std::ostringstream row;
        row << "Note " << height << ": akustisch RMS Anfang " << db(acoustic.rmsStart) << " dBFS, ganz " << db(acoustic.rmsWhole)
              << ", Spitze " << db(acoustic.peak);
        for (std::size_t k = 1; k < kinds.size(); ++k)
        {
            const Values w = measureTone(renderTone(kinds[k].instrument, height, 2000.0, kRate));
            const double matching = acoustic.rmsStart / w.rmsStart;  // what a pure RMS matching would add on top
            row << "\n    " << kinds[k].name << ": Anfang " << db(w.rmsStart / acoustic.rmsStart) << " dB, ganz "
                  << db(w.rmsWhole / acoustic.rmsWhole) << " dB, Spitze " << db(w.peak) << " dBFS"
                  << " | RMS-Abgleich: +" << db(matching) << " dB, Spitze dann " << db(w.peak * matching) << " dBFS ("
                  << db(w.peak * matching / acoustic.peak) << " dB ueber akustisch)";
        }
        MESSAGE(row.str());
    }
}

TEST_CASE("Loop string WG: listening samples (LUMIVIZ_23D_WAV)")
{
    const QString folder = qEnvironmentVariable("LUMIVIZ_23D_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_23D_WAV=<folder> stores listening samples");
        return;
    }
    REQUIRE(QDir().mkpath(folder));
    struct Probe
    {
        const char* name;
        Instrument instrument;
    };
    const auto defaultValue = [](Layer& s) {
        const Layer empty;
        s.pluckPosition = empty.pluckPosition;
        s.pluckHardness = empty.pluckHardness;
        s.ringSeconds = empty.ringSeconds;
        s.highDamping = empty.highDamping;
        s.stiffness = empty.stiffness;
    };
    const std::vector<Probe> probes = {
        {"01_wg_akustisch", wgString(defaultValue)},
        {"02_wg_single_neck", wgString([&](Layer& s) { defaultValue(s); s.pickupNeck = {PickupKind::SingleCoil, 152.0}; s.pickupSelection = PickupSelection::Neck; })},
        {"03_wg_single_bridge", wgString([&](Layer& s) { defaultValue(s); s.pickupBridge = {PickupKind::SingleCoil, 41.0}; s.pickupSelection = PickupSelection::Bridge; })},
        {"04_wg_humbucker_bridge", wgString([&](Layer& s) { defaultValue(s); s.pickupBridge = {PickupKind::Humbucker, 41.0}; s.pickupSelection = PickupSelection::Bridge; })},
        {"05_wg_both", wgString([&](Layer& s) { defaultValue(s); s.pickupNeck = {PickupKind::SingleCoil, 152.0}; s.pickupBridge = {PickupKind::SingleCoil, 41.0}; })},
        {"06_wg_piezo", wgString([&](Layer& s) { defaultValue(s); s.pickupBridge = {PickupKind::Piezo, 0.0}; s.pickupSelection = PickupSelection::Bridge; })},
    };
    for (const Probe& probe : probes)
    {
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
