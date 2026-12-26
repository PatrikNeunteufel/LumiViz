/**
 ****************************************************************************************
 * @file   test_LoopSalamanderTarget.cpp
 * @brief  Loop, stage 31d-7 B, 7.5.9: the target of the search — ratio to the tolerance with a lower limit, sum per key,
 *         the curves of the search and the tone of the model at the layers v6, v10, v16 (docs/audio/Spielweisen_Konzept.md
 *         §4.1; decisions Patrik S156/S157/S161: ZF1 a, ZF5 a, ZF6 a, SP2 a, SG1 a–SG3 a, UG1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * `LUMIVIZ_75_NULL_PROBE=<folder>` evaluates today's model once — the pure default, starting point 1 and
 * starting point 2 of the search — and stores `nullprobe.txt` in the folder; without the variable the case reports that
 * and checks nothing. The case "Salamander against itself" measures *Salamander* at key 60 and needs
 * `LUMIVIZ_SALAMANDER`. ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "InstrumentMeasure/HearingThresholds.hpp"
#include "InstrumentMeasure/Probe.hpp"
#include "ModelMeasurement.hpp"
#include "ModelTone.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"
#include "SearchCurves.hpp"
#include "InstrumentMeasure/TargetSum.hpp"

#include "audio/WavFile.hpp"
#include "InstrumentCore/Fft.hpp"
#include "GrandPianoLayer.hpp"

#include <QDateTime>
#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::measure;

namespace
{

const std::filesystem::path kStructureFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_struktur.txt";
const std::filesystem::path kTargetFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_ziel.txt";

const char* compilerName()
{
#if defined(__clang__)
    return "clang";
#elif defined(_MSC_VER)
    return "msvc";
#else
    return "anderer";
#endif
}

/// A quantity with the values at the channel mean per layer.
QuantityPerLayer size(const std::string& name, Scale scale, const std::vector<double>& mean)
{
    QuantityPerLayer g{name, scale, {}};
    for (const double m : mean)
    {
        LayerValues w;
        w.mean = m;
        g.layers.push_back(w);
    }
    return g;
}

TargetQuantity targetQuantity(Scale scale, double target, double tolerance)
{
    return TargetQuantity{scale, Value{target, 11}, Tolerance{scale, tolerance, tolerance / 2.0, 10, 11}};
}

const Deviation& deviation(const KeySum& t, const std::string& name)
{
    for (const Deviation& a : t.quantities)
        if (a.size == name) return a;
    FAIL("Quantity missing: " << name);
    return t.quantities.front();
}

}  // namespace

TEST_CASE("Loop Salamander 7.5.9 target: lower limit and ratio")
{
    // UG1 a: the measurement accuracy — 3 % for times, 0.5 dB, 2 % of the target for cents
    CHECK(lowerLimit(Scale::Factor, 2.0) == doctest::Approx(std::log(1.03)));
    CHECK(lowerLimit(Scale::Decibel, -12.0) == doctest::Approx(0.5));
    CHECK(lowerLimit(Scale::Cent, 5.0) == doctest::Approx(0.1));
    CHECK(lowerLimit(Scale::Cent, -5.0) == doctest::Approx(0.1));

    KeyTargets target;
    target["vorwaerts_t60"] = targetQuantity(Scale::Factor, 2.0, 0.2);   // Tolerance above the lower limit
    target["knick_tiefe_db"] = targetQuantity(Scale::Decibel, -3.0, 0.1);  // below: raised to 0.5 dB
    target["schwebung_db_1"] = targetQuantity(Scale::Decibel, 4.0, 1.0);   // the model does not yield it
    const std::vector<QuantityPerLayer> model{size("vorwaerts_t60", Scale::Factor, {2.3, 2.4, 2.5}),
                                             size("knick_tiefe_db", Scale::Decibel, {-2.0, -4.0, -1.0}),
                                             size("t60_spaet", Scale::Factor, {9.0})};  // without a target: does not count
    const KeySum t = compare(60, target, model);
    CHECK(t.midi == 60);
    REQUIRE(t.quantities.size() == 3);

    const Deviation& v = deviation(t, "vorwaerts_t60");
    CHECK(v.model == doctest::Approx(2.4));  // the median of the layers
    CHECK(v.tolerance == doctest::Approx(0.2));
    CHECK(v.ratio == doctest::Approx(std::log(1.2) / 0.2));
    CHECK(v.hit);
    CHECK_FALSE(v.missing);

    const Deviation& k = deviation(t, "knick_tiefe_db");
    CHECK(k.model == doctest::Approx(-2.0));
    CHECK(k.tolerance == doctest::Approx(0.5));
    CHECK(k.ratio == doctest::Approx(2.0));
    CHECK(k.residual == doctest::Approx(2.0));  // the model lies above the target
    CHECK(v.residual == doctest::Approx(std::log(1.2) / 0.2));
    CHECK_FALSE(k.hit);

    const Deviation& s = deviation(t, "schwebung_db_1");
    CHECK(s.missing);
    CHECK_FALSE(s.hit);
    CHECK(s.ratio == doctest::Approx(kMissingRatio));

    CHECK(t.sum == doctest::Approx(std::pow(std::log(1.2) / 0.2, 2.0) + 4.0 + 100.0));
    CHECK(t.hit == 1);
    CHECK(t.missingCount == 1);
    CHECK_FALSE(t.done);

    // a key at which everything hits is done; a target of zero in cents has the lower limit zero — the model is then
    // missing
    KeyTargets onlyOne;
    onlyOne["vorwaerts_t60"] = targetQuantity(Scale::Factor, 2.0, 0.2);
    CHECK(compare(63, onlyOne, model).done);
    KeyTargets null;
    null["schwebung_cent_1"] = TargetQuantity{Scale::Cent, Value{0.0, 11}, Tolerance{Scale::Cent, 0.0, 0.0, 10, 11}};
    CHECK(compare(63, null, {size("schwebung_cent_1", Scale::Cent, {0.0})}).quantities.front().missing);

    // total: outliers above three times the mean of the key sums (SP2 a)
    std::vector<KeySum> keys(4);
    for (int i = 0; i < 4; ++i)
    {
        keys[static_cast<std::size_t>(i)].midi = 21 + 3 * i;
        keys[static_cast<std::size_t>(i)].sum = i == 3 ? 20.0 : 1.0;
        keys[static_cast<std::size_t>(i)].quantities.resize(2);
        keys[static_cast<std::size_t>(i)].hit = 1;
    }
    keys[0].done = true;
    const Total g = total(keys);
    CHECK(g.sum == doctest::Approx(23.0));
    CHECK(g.quantities == 8);
    CHECK(g.hit == 4);
    CHECK(g.done == 1);
    CHECK(g.keys == 4);
    REQUIRE(g.outliers.size() == 1);
    CHECK(g.outliers.front() == 30);
    const std::string report = formatReport({t});
    CHECK(report.find("schwebung_db_1 10.000 (fehlt)") != std::string::npos);
    CHECK(report.find("Gesamt: Summe r^2") != std::string::npos);
}

TEST_CASE("Loop Salamander 7.5.9 target: Salamander against itself (LUMIVIZ_SALAMANDER)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_SALAMANDER=<folder> measures Salamander at key 60 against its own target");
        return;
    }
    const std::optional<Structures> structures = readStructure(kStructureFile);
    const std::optional<Targets> targets = readTargets(kTargetFile);
    REQUIRE(structures.has_value());
    REQUIRE(targets.has_value());
    const std::filesystem::path folder = variable.toStdU16String();
    const SalamanderKey key{60, "C4"};
    std::vector<std::array<ChannelMeasurement, 2>> measurements;
    std::vector<std::array<ChannelMeasurement, 2>> single;
    std::vector<ToneEnvelopes> envelopes;
    for (int e = 1; e <= kLayers; ++e)
    {
        const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(folder, key, e));
        REQUIRE_MESSAGE(wav.has_value(), salamanderFile(folder, key, e).string());
        std::array<ChannelMeasurement, 2> perChannel;
        ToneEnvelopes h;
        measurements.push_back(measureTone(wav->stereo, wav->rate, keyFrequency(key.midi), lumi::core_models::fft(), false, nullptr, &perChannel,
                                     e >= kCurvesFromLayer ? &h : nullptr));
        single.push_back(perChannel);
        if (e >= kCurvesFromLayer) envelopes.push_back(std::move(h));
    }
    std::vector<QuantityPerLayer> sizes = structureQuantities(envelopes, structures->at(key.midi));
    for (QuantityPerLayer& g : envelopeQuantities(measurements, single)) sizes.push_back(std::move(g));
    const KeyTargets& target = targets->at(key.midi);

    // all layers together: the median is the target itself (the file keeps six digits)
    const KeySum whole = compare(key.midi, target, sizes);
    CHECK(whole.missingCount == 0);
    for (const Deviation& a : whole.quantities)
    {
        CAPTURE(a.size);
        CHECK(a.ratio < 1e-3);
    }

    // each layer on its own (reading Claude S162): the tolerance is its own spread — the median of the r lies at
    // most at 1
    std::vector<double> r;
    for (std::size_t e = 0; e < envelopes.size(); ++e)
    {
        std::vector<QuantityPerLayer> one;
        for (const QuantityPerLayer& g : sizes) one.push_back({g.name, g.scale, {g.layers[e]}});
        for (const Deviation& a : compare(key.midi, target, one).quantities)
            if (!a.missing) r.push_back(a.ratio);
    }
    REQUIRE(r.size() > 100);
    const double median = detail::median(r);
    MESSAGE("Salamander at 60 per layer against its own target: " << r.size() << " values, median r " << median);
    CHECK(median <= 1.0);
}

TEST_CASE("Loop Salamander 7.5.9 target: curves of the search")
{
    using lumi::core_models::hammer::HammerString;
    using lumi::core_models::Scale;
    const std::optional<Structures> structures = readStructure(kStructureFile);
    REQUIRE(structures.has_value());
    const HammerString& defaultValue = lumi::core_models::hammer::defaultHammerString();
    const std::vector<int> keys = modeltest::salamanderMidi();
    REQUIRE(keys.size() == 30);
    const modeltest::SearchSpace space = modeltest::searchSpace(defaultValue, keys, *structures);

    // nine curves; in the course from two strings on lie 26 keys (from 33), with one string 4 (21–30)
    const std::vector<std::string> names{"decay", "lateDecay", "highDecay", "detune", "u leise", "u laut", "gamma", "delta", "h"};
    REQUIRE(space.curves.size() == names.size());
    for (std::size_t k = 0; k < names.size(); ++k)
    {
        const modeltest::SearchCurve& curve = space.curves[k];
        CAPTURE(curve.name);
        CHECK(curve.name == names[k]);
        CHECK(curve.keys.size() + curve.fixedKeys.size() == 30);
        const std::size_t free = curve.name == "delta" ? 4 : (curve.name == "detune" || curve.name.rfind("u ", 0) == 0 ? 26 : 30);
        CHECK(curve.keys.size() == free);
        for (std::size_t i = 0; i < curve.keys.size(); ++i)
        {
            CHECK(curve.bottom[i] <= curve.start[i]);
            CHECK(curve.start[i] <= curve.top[i]);
            CHECK(curve.bottom[i] < curve.top[i]);
        }
    }
    CHECK(space.number() == 5 * 30 + 3 * 26 + 4);
    CHECK(space.from(3) == 90);
    const auto find = [&space](const std::string& name) -> const modeltest::SearchCurve& {
        for (const modeltest::SearchCurve& k : space.curves)
            if (k.name == name) return k;
        return space.curves.front();
    };
    const auto index = [](const modeltest::SearchCurve& k, int key) {
        return static_cast<std::size_t>(std::find(k.keys.begin(), k.keys.end(), key) - k.keys.begin());
    };

    // Limits and start after the table: decay factor 3 around the default, gamma 0–45 with start 30, u start 0.25 (the
    // default is 0), detune up to 6 cents (from 90 up to 7.5), h 0–1 with start 0
    const modeltest::SearchCurve& decay = find("decay");
    const double d60 = lumi::core_models::valueAtNote(defaultValue.decayS, 60, lumi::core_models::Scale::Logarithmic);
    CHECK(decay.start[index(decay, 60)] == doctest::Approx(d60));
    CHECK(decay.bottom[index(decay, 60)] == doctest::Approx(d60 / 3.0));
    CHECK(decay.top[index(decay, 60)] == doctest::Approx(3.0 * d60));
    CHECK(decay.log);
    const modeltest::SearchCurve& gamma = find("gamma");
    CHECK(gamma.start[index(gamma, 21)] == doctest::Approx(30.0));
    CHECK(gamma.top[index(gamma, 108)] == doctest::Approx(45.0));
    CHECK_FALSE(gamma.log);
    CHECK(find("u leise").start[0] == doctest::Approx(0.25));
    CHECK(find("u laut").start[0] == doctest::Approx(0.25));
    const modeltest::SearchCurve& detune = find("detune");
    CHECK(detune.keys.front() == 33);
    CHECK(detune.top[index(detune, 87)] == doctest::Approx(6.0));
    CHECK(detune.top[index(detune, 90)] == doctest::Approx(7.5));
    CHECK(find("h").start[0] == doctest::Approx(0.0));
    CHECK(find("delta").keys.back() == 30);
    const modeltest::SearchCurve& high = find("highDecay");
    const auto [bandLow, bandHigh] = modeltest::bensaBand(60, lumi::core_models::valueAtNote(defaultValue.stringLengthM, 60, lumi::core_models::Scale::Logarithmic));
    CHECK(high.bottom[index(high, 60)] == doctest::Approx(bandLow));
    CHECK(high.top[index(high, 60)] == doctest::Approx(bandHigh));

    // detune at 60 (SG3 a): the median over the partials with beating of 1200·log₂(1 + f / (k·f_key)) — median as
    // everywhere in the measurement (`detail::median`): for an even number the upper of the two middle values
    {
        std::vector<double> cent;
        const ToneStructure& s = structures->at(60);
        for (std::size_t i = 0; i < s.size(); ++i)
            if (s[i].isBeating) cent.push_back(1200.0 * std::log2(1.0 + s[i].beatingHz / (static_cast<double>(i + 1) * keyFrequency(60))));
        REQUIRE_FALSE(cent.empty());
        std::sort(cent.begin(), cent.end());
        const double median = cent[cent.size() / 2];
        CHECK(detune.start[index(detune, 60)] == doctest::Approx(std::clamp(median, 0.0, 6.0)));
        MESSAGE("detune at 60: Start " << detune.start[index(detune, 60)] << " cents from " << cent.size() << " partials, default "
                                       << lumi::core_models::valueAtNote(defaultValue.detuneCent, 60, lumi::core_models::Scale::Linear));
    }

    // Starting point 2: log × 1.6, linear + 0.25 of the range, within the limits
    const std::vector<double> x1 = modeltest::startPoint(space, 1);
    const std::vector<double> x2 = modeltest::startPoint(space, 2);
    REQUIRE(x1.size() == space.number());
    REQUIRE(x2.size() == space.number());
    CHECK(x2 == modeltest::clamp(space, x2));
    {
        const std::size_t j = space.from(0) + index(decay, 60);
        CHECK(x2[j] == doctest::Approx(std::log(1.6 * d60)));
        const std::size_t g = space.from(6) + index(gamma, 60);
        CHECK(x2[g] == doctest::Approx(30.0 + 0.25 * 45.0));
        const std::size_t u = space.from(4);
        CHECK(x2[u] == doctest::Approx(0.5));
    }

    // the string from starting point 1: at every measured key the start or the default; no deviations; the late
    // stage never shorter than the early one
    const HammerString stringIndex = modeltest::stringFrom(space, x1);
    for (const modeltest::SearchCurve& k : space.curves)
    {
        CAPTURE(k.name);
        const lumi::core_models::Curve& curve = stringIndex.*k.field;
        CHECK(curve.deviations.empty());
        CHECK(curve.points.size() == 30);
        for (std::size_t i = 0; i < k.keys.size(); ++i)
            if (k.field != &HammerString::decayLateS)
                CHECK(lumi::core_models::valueAtNote(curve, k.keys[i], k.scale()) == doctest::Approx(k.start[i]).epsilon(1e-9));
        for (std::size_t i = 0; i < k.fixedKeys.size(); ++i)
            CHECK(lumi::core_models::valueAtNote(curve, k.fixedKeys[i], k.scale()) == doctest::Approx(k.fixedValues[i]).epsilon(1e-9));
    }
    for (const int t : keys)
        CHECK(lumi::core_models::valueAtNote(stringIndex.decayLateS, t, lumi::core_models::Scale::Logarithmic) >=
              lumi::core_models::valueAtNote(stringIndex.decayS, t, lumi::core_models::Scale::Logarithmic) * (1.0 - 1e-12));
    CHECK(lumi::core_models::valueAtNote(stringIndex.polarizationCent, 33, lumi::core_models::Scale::Linear) == doctest::Approx(0.0).epsilon(1e-12));

    // a support point acts at the measured keys only on its own key (the basis of the Jacobian per curve, 7.5.10)
    std::vector<double> x = x1;
    x[space.from(0) + index(decay, 60)] += 0.1;
    const HammerString different = modeltest::stringFrom(space, x);
    for (const int t : keys)
    {
        CAPTURE(t);
        const double a = lumi::core_models::valueAtNote(different.decayS, t, lumi::core_models::Scale::Logarithmic);
        const double b = lumi::core_models::valueAtNote(stringIndex.decayS, t, lumi::core_models::Scale::Logarithmic);
        if (t == 60) CHECK(a == doctest::Approx(b * std::exp(0.1)));
        else CHECK(a == doctest::Approx(b).epsilon(1e-12));
    }
}

TEST_CASE("Loop Salamander 7.5.9 target: model tone at key 60")
{
    const std::optional<Structures> structures = readStructure(kStructureFile);
    const std::optional<Targets> targets = readTargets(kTargetFile);
    REQUIRE(structures.has_value());
    REQUIRE(targets.has_value());
    const auto start = std::chrono::steady_clock::now();
    const std::vector<QuantityPerLayer> sizes = modeltest::modelAt(lumi::core_models::hammer::defaultHammerString(), 60, structures->at(60));
    const double duration = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

    // 18 quantities, each with three layers; every quantity of the target is there or named as missing
    REQUIRE(sizes.size() == 18);
    for (const QuantityPerLayer& g : sizes) CHECK(g.layers.size() == modeltest::kSearchLayers.size());
    const KeySum t = compare(60, targets->at(60), sizes);
    CHECK(t.quantities.size() == targets->at(60).size());
    std::ostringstream missingCount;
    for (const Deviation& a : t.quantities)
    {
        CHECK(std::isfinite(a.ratio));
        if (a.missing) missingCount << ' ' << a.size;
    }
    MESSAGE("Model tone at 60 (default, three layers, " << modeltest::durationMsFrom(structures->at(60)) << " ms): " << duration << " s, sum r^2 "
                                                      << t.sum << ", hit " << t.hit << " / " << t.quantities.size()
                                                      << ", missing:" << (t.missingCount == 0 ? std::string(" none") : missingCount.str()));
}

TEST_CASE("Loop Salamander 31i-7 the grand piano hits the recording")
{
    // The permanent test after 31i: the quantities of the search (decay, beating, envelope at three layers) on the entered
    // curves at all 30 keys, counted with the hearing thresholds (HW2 a). The limit lies just below the value of S310.
    const std::optional<Structures> structures = readStructure(kStructureFile);
    const std::optional<Targets> targets = readTargets(kTargetFile);
    const LoadedHearingThresholds thresholds = readHearingThresholds("projects/apps/LumiViz/tests/common/TestSupport/werte/hoerschwellen.txt");
    REQUIRE(structures.has_value());
    REQUIRE(targets.has_value());
    REQUIRE(thresholds.values.has_value());
    double seconds = 0.0;
    const std::vector<modeltest::Evaluation> evaluations =
        modeltest::valuesFrom({lumi::core_models::hammer::defaultHammerString(), lumi::core_models::hammer::familyHammerString()},
                              modeltest::salamanderMidi(), *structures, *targets, &seconds);
    REQUIRE(evaluations.size() == 2);
    const HearingCounts grand = hearingCounts(*thresholds.values, evaluations[0].keys);
    const HearingCounts before = hearingCounts(*thresholds.values, evaluations[1].keys);
    MESSAGE("Grand piano | curves of 31d-4: not audibly off " << grand.audiblyHit << " | " << before.audiblyHit << " of " << grand.quantities
                                                             << ", audibly the same " << grand.audiblySame << " | " << before.audiblySame
                                                             << ", within the tolerance " << grand.hit << " | " << before.hit << "; " << seconds << " s");
    // the table of FW1-1 a counts the 28 keys without the two outer ones: 221 of 438
    std::vector<KeySum> inner;
    for (const KeySum& k : evaluations[0].keys)
        if (k.midi >= 24 && k.midi <= 105) inner.push_back(k);
    const HearingCounts innerCounts = hearingCounts(*thresholds.values, inner);
    MESSAGE(inner.size() << " inner keys: " << innerCounts.audiblyHit << " of " << innerCounts.quantities);
    CHECK(grand.quantities == 456);
    CHECK(grand.audiblyHit >= 222);
}

TEST_CASE("Loop Salamander 7.5.9 null probe (LUMIVIZ_75_NULL_PROBE)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_75_NULL_PROBE");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_75_NULL_PROBE=<folder> evaluates the default and both start points of the search at all 30 keys");
        return;
    }
    const std::filesystem::path folder = variable.toStdU16String();
    std::filesystem::create_directories(folder);
    const std::optional<Structures> structures = readStructure(kStructureFile);
    const std::optional<Targets> targets = readTargets(kTargetFile);
    REQUIRE(structures.has_value());
    REQUIRE(targets.has_value());

    const lumi::core_models::hammer::HammerString& defaultValue = lumi::core_models::hammer::defaultHammerString();
    const std::vector<int> keys = modeltest::salamanderMidi();
    const modeltest::SearchSpace space = modeltest::searchSpace(defaultValue, keys, *structures);
    const std::vector<lumi::core_models::hammer::HammerString> strings{defaultValue, modeltest::stringFrom(space, modeltest::startPoint(space, 1)),
                                                      modeltest::stringFrom(space, modeltest::startPoint(space, 2))};
    const char* const title[] = {"Vorgabe (baueVorgabe, ohne Aenderung)", "Startpunkt 1 (gamma 30, detune an der Schwebung, u 0,25)",
                                 "Startpunkt 2 (log x 1,6, linear + 0,25 des Bereichs)"};
    double seconds = 0.0;
    const std::vector<modeltest::Evaluation> evaluations = modeltest::valuesFrom(strings, keys, *structures, *targets, &seconds);
    REQUIRE(evaluations.size() == strings.size());

    std::ostringstream b;
    b << std::fixed << std::setprecision(3);
    b << "# Nullprobe 7.5.9 (SM4 b, ZF5 a, UG1 a)\n"
      << "# Datum " << QDateTime::currentDateTime().toString(Qt::ISODate).toStdString() << ", Compiler " << compilerName() << ", "
      << modeltest::poolThreads() << " Threads, " << strings.size() << " Auswertungen x 30 Tasten x 3 Ebenen in " << seconds
      << " s (" << seconds / static_cast<double>(strings.size()) << " s je Auswertung)\n"
      << "# Ziel: werte/salamander_ziel.txt, Struktur: werte/salamander_struktur.txt; Ebenen v6, v10, v16 (SG1 a); r = d / max(tau, "
         "tau_min), tau_min = ln 1,03 | 0,5 dB | 2 % (UG1 a); fehlender Modellwert r = 10 (Lesart S161)\n"
      << "# Suchraum: " << space.number() << " Parameter in " << space.curves.size() << " Kurven\n";
    for (std::size_t s = 0; s < strings.size(); ++s)
    {
        const Total g = total(evaluations[s].keys);
        b << "\n## " << title[s] << "\n" << formatReport(evaluations[s].keys, true);
        MESSAGE(std::string(title[s]) << ": sum r^2 " << g.sum << ", hit " << g.hit << " / " << g.quantities << ", missing " << g.missingCount
                         << ", finished keys " << g.done);
    }
    // per quantity over the keys: how many hit, median r — which quantities the model hits today
    b << "\n## Je Groesse ueber die Tasten (getroffen / mit Ziel, fehlend, Median r)\n";
    for (std::size_t s = 0; s < strings.size(); ++s)
    {
        b << "### " << title[s] << "\n";
        std::map<std::string, std::vector<const Deviation*>> per;
        for (const KeySum& t : evaluations[s].keys)
            for (const Deviation& a : t.quantities) per[a.size].push_back(&a);
        for (const auto& [name, list] : per)
        {
            int hit = 0, missing = 0;
            std::vector<double> r;
            for (const Deviation* a : list)
            {
                hit += a->hit ? 1 : 0;
                missing += a->missing ? 1 : 0;
                r.push_back(a->ratio);
            }
            b << name << ": " << hit << " / " << list.size() << ", missing " << missing << ", Median r " << detail::median(r) << '\n';
        }
    }
    std::ofstream out(folder / "nullprobe.txt", std::ios::binary);
    out << b.str();
    REQUIRE(static_cast<bool>(out));
    MESSAGE("Null probe to " << (folder / "nullprobe.txt").string() << ", " << seconds << " s");
}
