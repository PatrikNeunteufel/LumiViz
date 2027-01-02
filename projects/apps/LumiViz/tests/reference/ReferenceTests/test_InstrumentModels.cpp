/**
 ****************************************************************************************
 * @file   test_InstrumentModels.cpp
 * @brief  InstrumentModels, stage 34d: the built-in cores, the grand piano as core `hammerString`
 *         (docs/audio/Instrumente_IC_Konzept.md BK1 a, IK2-3 a, IK2-4 a, FU2 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without a Qt application, without sound, without an engine.
 *
 * - `cores()` knows `hammerString`; its table passes `checkTable`, groups and order as in §6a.
 * - Values ↔ performance without loss, defaults of the table = default of the string, unmeasured (IK2-9).
 * - The adapter computes bit for bit like `computeHammerTone` (job ↔ strike), the tail likewise.
 * - Soft and Practice act only through their lanes; with factor 1 or without a lane bit for bit as without (FU2 a).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/hammer/HammerCore.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::hammer;

namespace
{

constexpr int kRate = 48000;

ToneJob jobC4(int velocityLevel, Frames hold, Frames frames)
{
    return singleNote(60, 261.6255653005986, velocityLevel, hold, frames, kRate);
}

double peak(const std::vector<float>& tone)
{
    double s = 0.0;
    for (const float x : tone) s = std::max(s, static_cast<double>(std::abs(x)));
    return s;
}

}  // namespace

TEST_CASE("InstrumentModels 34d cores() knows the grand piano")
{
    // since 34g additionally the core `bar` (class 4, test_InstrumentModelsToneBar.cpp), since 34h `membrane` (class 5,
    // test_InstrumentModelsMembrane.cpp)
    CHECK(cores().names() == std::vector<std::string>{std::string(kCoreName), "bar", "membrane", "struckString", "freeReed", "pluckedString", "lipReed", "bowedString", "reedPipe", "jetPipe"});  // 36-7: bowedString
    const CoreType* type = cores().type(kCoreName);
    REQUIRE(type != nullptr);
    CHECK(checkTable(type->table).empty());
    CHECK(type->table.noteMin == kKeyMin);
    CHECK(type->table.noteMax == kKeyMax);
    CHECK(type->table.values.size() == curveSpecs().size() + 6);  // since KL4 a additionally noteMin, noteMax
    CHECK(type->table.groups == std::vector<std::string>{"Keys", "String", "Choir", "Decay", "Hammer", "Damper", "Pedals"});
    CHECK(type->table.keyRangeFrom == "noteMin");  // KL4 a
    CHECK(type->table.keyRangeTo == "noteMax");
    CHECK(type->info.computePath == ComputePath::Note);
    CHECK(type->info.velocityLevelInName);
    CHECK(type->info.lanes == std::vector<std::string>{std::string(kLaneSoft), std::string(kLanePractice), std::string(kLaneUnaCorda)});  // 31f: unaCorda
    // every curve of the table with scale and limits from `curveSpecs()`, default = default of the string
    for (const CurveSpec& k : curveSpecs())
    {
        CAPTURE(std::string(k.name));
        const ParameterSpec* a = findSpec(type->table, k.name);
        REQUIRE(a != nullptr);
        CHECK(a->kind == ValueKind::Curve);
        CHECK(a->scale == k.scale);
        CHECK(a->from == k.from);
        CHECK(a->to == k.to);
        CHECK(std::get<Curve>(a->defaultValue) == defaultHammerString().*k.field);
        CHECK_FALSE((defaultHammerString().*k.field).origin.empty());
    }
}

TEST_CASE("InstrumentModels 34d values and performance of the grand piano")
{
    const CoreType& type = coreType();
    // the defaults of the table are those of the string and of the pedals
    Values v = defaults(type.table);
    CHECK(sanitizeValues(type.table, v).empty());
    CHECK(stringFrom(v) == defaultHammerString());
    CHECK(pedalValuesFrom(v) == PedalValues{});
    CHECK(v == valuesFrom(defaultHammerString()));
    // there and back without loss, with changed values too
    HammerString s = defaultHammerString();
    s.detuneCent = constantCurve(4.5, EvidenceLevel::Open, "test", kKeyMin, kKeyMax);
    PedalValues p;
    p.undampedFrom = 95;
    p.softFactor = 0.8;
    Values w = valuesFrom(s, p);
    CHECK(sanitizeValues(type.table, w).empty());
    CHECK(stringFrom(w) == s);
    CHECK(pedalValuesFrom(w) == p);
    // the grand piano is unmeasured: Late decay, Damper and more are open (IK2-9, takeover journal J13)
    CHECK(isUnmeasured(type.table, v));
}

TEST_CASE("InstrumentModels 34d the adapter computes like computeHammerTone")
{
    const std::shared_ptr<const ToneCore> core = cores().create(kCoreName, valuesFrom(defaultHammerString()));
    REQUIRE(core);
    for (const int velocityLevel : {0, -12})
    {
        CAPTURE(velocityLevel);
        const ToneJob job = jobC4(velocityLevel, kRate / 2, kRate);
        std::vector<float> viaCore;
        core->compute(job, viaCore);
        HammerStrike a;
        a.key = 60;
        a.hz = 261.6255653005986;
        a.velocityLevel = velocityLevel;
        a.hold = kRate / 2;
        a.rate = kRate;
        a.damped = true;
        std::vector<float> direct;
        computeHammerTone(defaultHammerString(), a, direct, kRate);
        CHECK(viaCore == direct);
        CHECK(core->tail(job, 1'000'000) == hammerTail(defaultHammerString(), a, 1'000'000));
    }
    // above `undampedFrom` without a damper
    ToneJob high = singleNote(96, 2093.0, 0, kRate / 4, kRate / 2, kRate);
    HammerStrike a = strokeFrom(high, PedalValues{});
    CHECK_FALSE(a.damped);
    PedalValues allDamped;
    allDamped.undampedFrom = kKeyMax + 1;
    CHECK(strokeFrom(high, allDamped).damped);
    // inner quantity `contact`: contact time and force peak
    std::vector<float> tone;
    InnerQuantities innerQuantities;
    innerQuantities.requested = {"contact"};
    core->compute(jobC4(0, kRate / 2, kRate / 10), tone, &innerQuantities);
    REQUIRE(innerQuantities.result.size() == 1);
    CHECK(innerQuantities.result[0].values.size() == 2);
    CHECK(innerQuantities.result[0].values[0] > 0.0);
    CHECK(innerQuantities.result[0].values[1] > 0.0);
    // silent without a note
    ToneJob empty = jobC4(0, 10, 100);
    empty.notes.clear();
    core->compute(empty, tone);
    CHECK(tone == std::vector<float>(100, 0.0f));
}

TEST_CASE("InstrumentModels 34d Soft and Practice through lanes")
{
    PedalValues p;
    p.softFactor = 0.5;
    p.moderatorStiffness = 0.5;
    const std::shared_ptr<const ToneCore> core = cores().create(kCoreName, valuesFrom(defaultHammerString(), p));
    REQUIRE(core);
    const ToneJob without = jobC4(0, kRate / 4, kRate / 2);
    std::vector<float> normal;
    core->compute(without, normal);

    // lane present but not pressed (0): bit for bit as without
    ToneJob rejected = without;
    rejected.lanes.push_back(Lane{std::string(kLaneSoft), {{0, 0.0}}});
    rejected.lanes.push_back(Lane{std::string(kLanePractice), {{0, 0.0}}});
    std::vector<float> tone;
    core->compute(rejected, tone);
    CHECK(tone == normal);

    // Soft pressed: the hammer hits half as fast — softer
    ToneJob soft = without;
    soft.lanes.push_back(Lane{std::string(kLaneSoft), {{0, 1.0}}});
    std::vector<float> softTone;
    core->compute(soft, softTone);
    CHECK(peak(softTone) < 0.8 * peak(normal));

    // Practice pressed: the moderator damps the strike
    ToneJob practice = without;
    practice.lanes.push_back(Lane{std::string(kLanePractice), {{0, 1.0}}});
    std::vector<float> felt;
    core->compute(practice, felt);
    CHECK(felt != normal);
    CHECK(peak(felt) < peak(normal));

    // Soft with factor 1 (default): bit for bit as without (IC: tempo · 1)
    const std::shared_ptr<const ToneCore> neutral = cores().create(kCoreName, valuesFrom(defaultHammerString()));
    std::vector<float> a, b;
    neutral->compute(without, a);
    neutral->compute(soft, b);
    CHECK(a == b);
}
