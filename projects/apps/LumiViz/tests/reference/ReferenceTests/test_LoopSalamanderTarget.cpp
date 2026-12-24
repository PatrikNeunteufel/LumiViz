/**
 ****************************************************************************************
 * @file   test_LoopSalamanderZiel.cpp
 * @brief  Loop, Stufe 31d-7 B, 7.5.9: das Ziel der Suche — Verhaeltnis zur Toleranz mit Untergrenze, Summe je Taste,
 *         die Kurven der Suche und der Ton des Modells an den Ebenen v6, v10, v16 (docs/audio/Spielweisen_Konzept.md
 *         §4.1; Entscheide Patrik S156/S157/S161: ZF1 a, ZF5 a, ZF6 a, SP2 a, SG1 a–SG3 a, UG1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * `LUMIVIZ_75_NULLPROBE=<Ordner>` wertet das heutige Modell einmal aus — die reine Vorgabe, Startpunkt 1 und
 * Startpunkt 2 der Suche — und legt `nullprobe.txt` in den Ordner; ohne die Variable meldet der Fall das und prueft
 * nichts. Der Fall „Salamander gegen sich selbst“ misst *Salamander* an Taste 60 und braucht `LUMIVIZ_SALAMANDER`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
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

/// Eine Groesse mit den Werten am Kanalmittel je Ebene.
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
    // UG1 a: die Messgenauigkeit — 3 % bei Zeiten, 0,5 dB, 2 % des Ziels bei Cent
    CHECK(lowerLimit(Scale::Factor, 2.0) == doctest::Approx(std::log(1.03)));
    CHECK(lowerLimit(Scale::Decibel, -12.0) == doctest::Approx(0.5));
    CHECK(lowerLimit(Scale::Cent, 5.0) == doctest::Approx(0.1));
    CHECK(lowerLimit(Scale::Cent, -5.0) == doctest::Approx(0.1));

    KeyTargets target;
    target["vorwaerts_t60"] = targetQuantity(Scale::Factor, 2.0, 0.2);   // Toleranz ueber der Untergrenze
    target["knick_tiefe_db"] = targetQuantity(Scale::Decibel, -3.0, 0.1);  // darunter: auf 0,5 dB angehoben
    target["schwebung_db_1"] = targetQuantity(Scale::Decibel, 4.0, 1.0);   // das Modell gibt sie nicht her
    const std::vector<QuantityPerLayer> model{size("vorwaerts_t60", Scale::Factor, {2.3, 2.4, 2.5}),
                                             size("knick_tiefe_db", Scale::Decibel, {-2.0, -4.0, -1.0}),
                                             size("t60_spaet", Scale::Factor, {9.0})};  // ohne Ziel: zaehlt nicht
    const KeySum t = compare(60, target, model);
    CHECK(t.midi == 60);
    REQUIRE(t.quantities.size() == 3);

    const Deviation& v = deviation(t, "vorwaerts_t60");
    CHECK(v.model == doctest::Approx(2.4));  // der Median der Ebenen
    CHECK(v.tolerance == doctest::Approx(0.2));
    CHECK(v.ratio == doctest::Approx(std::log(1.2) / 0.2));
    CHECK(v.hit);
    CHECK_FALSE(v.missing);

    const Deviation& k = deviation(t, "knick_tiefe_db");
    CHECK(k.model == doctest::Approx(-2.0));
    CHECK(k.tolerance == doctest::Approx(0.5));
    CHECK(k.ratio == doctest::Approx(2.0));
    CHECK(k.residual == doctest::Approx(2.0));  // das Modell liegt ueber dem Ziel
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

    // eine Taste, an der alles trifft, ist fertig; ein Ziel von null in Cent hat die Untergrenze null — das Modell fehlt dann
    KeyTargets onlyOne;
    onlyOne["vorwaerts_t60"] = targetQuantity(Scale::Factor, 2.0, 0.2);
    CHECK(compare(63, onlyOne, model).done);
    KeyTargets null;
    null["schwebung_cent_1"] = TargetQuantity{Scale::Cent, Value{0.0, 11}, Tolerance{Scale::Cent, 0.0, 0.0, 10, 11}};
    CHECK(compare(63, null, {size("schwebung_cent_1", Scale::Cent, {0.0})}).quantities.front().missing);

    // gesamt: Ausreisser ueber dem Dreifachen des Mittels der Tastensummen (SP2 a)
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

    // alle Ebenen zusammen: der Median ist das Ziel selbst (die Datei haelt sechs Stellen)
    const KeySum whole = compare(key.midi, target, sizes);
    CHECK(whole.missingCount == 0);
    for (const Deviation& a : whole.quantities)
    {
        CAPTURE(a.size);
        CHECK(a.ratio < 1e-3);
    }

    // je Ebene fuer sich (Lesart Claude S162): die Toleranz ist die eigene Streuung — der Median der r liegt bei
    // hoechstens 1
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

    // neun Kurven; im Chor ab zwei Saiten liegen 26 Tasten (ab 33), bei einer Saite 4 (21–30)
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
    CHECK(space.ab(3) == 90);
    const auto find = [&space](const std::string& name) -> const modeltest::SearchCurve& {
        for (const modeltest::SearchCurve& k : space.curves)
            if (k.name == name) return k;
        return space.curves.front();
    };
    const auto index = [](const modeltest::SearchCurve& k, int key) {
        return static_cast<std::size_t>(std::find(k.keys.begin(), k.keys.end(), key) - k.keys.begin());
    };

    // Grenzen und Start nach der Tabelle: decay Faktor 3 um die Vorgabe, gamma 0–45 mit Start 30, u Start 0,25 (die
    // Vorgabe ist 0), detune bis 6 Cent (ab 90 bis 7,5), h 0–1 mit Start 0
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
    const auto [hu, ho] = modeltest::bensaBand(60, lumi::core_models::valueAtNote(defaultValue.stringLengthM, 60, lumi::core_models::Scale::Logarithmic));
    CHECK(high.bottom[index(high, 60)] == doctest::Approx(hu));
    CHECK(high.top[index(high, 60)] == doctest::Approx(ho));

    // detune an 60 (SG3 a): der Median ueber die Teiltoene mit Schwebung von 1200·log₂(1 + f / (k·f_Taste)) — Median wie
    // ueberall in der Messung (`detail::median`): bei gerader Zahl der obere der beiden mittleren Werte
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

    // Startpunkt 2: log × 1,6, linear + 0,25 des Bereichs, in den Grenzen
    const std::vector<double> x1 = modeltest::startPoint(space, 1);
    const std::vector<double> x2 = modeltest::startPoint(space, 2);
    REQUIRE(x1.size() == space.number());
    REQUIRE(x2.size() == space.number());
    CHECK(x2 == modeltest::clamp(space, x2));
    {
        const std::size_t j = space.ab(0) + index(decay, 60);
        CHECK(x2[j] == doctest::Approx(std::log(1.6 * d60)));
        const std::size_t g = space.ab(6) + index(gamma, 60);
        CHECK(x2[g] == doctest::Approx(30.0 + 0.25 * 45.0));
        const std::size_t u = space.ab(4);
        CHECK(x2[u] == doctest::Approx(0.5));
    }

    // die Saite aus Startpunkt 1: an jeder gemessenen Taste der Start bzw. die Vorgabe; keine Abweichungen; die spaete
    // Stufe nie kuerzer als die fruehe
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

    // ein Stuetzpunkt wirkt an den gemessenen Tasten nur auf seine Taste (die Grundlage der Jacobi-Matrix je Kurve, 7.5.10)
    std::vector<double> x = x1;
    x[space.ab(0) + index(decay, 60)] += 0.1;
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

    // 18 Groessen, jede mit drei Ebenen; jede Groesse des Ziels ist da oder als fehlend benannt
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

TEST_CASE("Loop Salamander 7.5.9 null probe (LUMIVIZ_75_NULLPROBE)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_75_NULLPROBE");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_75_NULLPROBE=<folder> evaluates the default and both start points of the search at all 30 keys");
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
    // je Groesse ueber die Tasten: wie viele getroffen, Median r — welche Groessen das Modell heute trifft
    b << "\n## Je Groesse ueber die Tasten (getroffen / mit Ziel, fehlend, Median r)\n";
    for (std::size_t s = 0; s < strings.size(); ++s)
    {
        b << "### " << title[s] << "\n";
        std::map<std::string, std::vector<const Deviation*>> je;
        for (const KeySum& t : evaluations[s].keys)
            for (const Deviation& a : t.quantities) je[a.size].push_back(&a);
        for (const auto& [name, list] : je)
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
