/**
 ****************************************************************************************
 * @file   test_InstrumentModels.cpp
 * @brief  InstrumentModels, Stufe 34d: die eingebauten Kerne, der Fluegel als Kern `hammerString`
 *         (docs/audio/Instrumente_IC_Konzept.md BK1 a, IK2-3 a, IK2-4 a, FU2 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine.
 *
 * - `kerne()` kennt `hammerString`; seine Tafel besteht `pruefeTafel`, Gruppen und Reihenfolge wie §6a.
 * - Werte ↔ Spiel ohne Verlust, Vorgaben der Tafel = Vorgabe der Saite, ungemessen (IK2-9).
 * - Der Adapter rechnet Bit fuer Bit wie `rechneHammerTon` (Auftrag ↔ Anschlag), Nachklang ebenso.
 * - Soft und Practice wirken nur ueber ihre Spuren; mit Faktor 1 bzw. ohne Spur Bit fuer Bit wie ohne (FU2 a).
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
    // seit 34g dazu der Kern `bar` (Klasse 4, test_InstrumentModelsStab.cpp), seit 34h `membrane` (Klasse 5,
    // test_InstrumentModelsMembran.cpp)
    CHECK(cores().names() == std::vector<std::string>{std::string(kCoreName), "bar", "membrane", "struckString", "freeReed", "pluckedString", "lipReed"});  // 34m: lipReed
    const CoreType* type = cores().type(kCoreName);
    REQUIRE(type != nullptr);
    CHECK(checkTable(type->table).empty());
    CHECK(type->table.noteMin == kKeyMin);
    CHECK(type->table.noteMax == kKeyMax);
    CHECK(type->table.values.size() == curveSpecs().size() + 6);  // seit KL4 a dazu noteMin, noteMax
    CHECK(type->table.groups == std::vector<std::string>{"Keys", "String", "Choir", "Decay", "Hammer", "Damper", "Pedals"});
    CHECK(type->table.keyRangeFrom == "noteMin");  // KL4 a
    CHECK(type->table.keyRangeTo == "noteMax");
    CHECK(type->info.computePath == ComputePath::Note);
    CHECK(type->info.velocityLevelInName);
    CHECK(type->info.lanes == std::vector<std::string>{std::string(kLaneSoft), std::string(kLanePractice), std::string(kLaneUnaCorda)});  // 31f: unaCorda
    // jede Kurve der Tafel mit Skala und Grenzen aus `kurvenAngaben()`, Vorgabe = Vorgabe der Saite
    for (const CurveSpec& k : curveSpecs())
    {
        CAPTURE(std::string(k.name));
        const ParameterSpec* a = findSpec(type->table, k.name);
        REQUIRE(a != nullptr);
        CHECK(a->art == ValueKind::Curve);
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
    // die Vorgaben der Tafel sind die der Saite und der Pedale
    Values v = defaults(type.table);
    CHECK(sanitizeValues(type.table, v).empty());
    CHECK(stringFrom(v) == defaultHammerString());
    CHECK(pedalValuesFrom(v) == PedalValues{});
    CHECK(v == valuesFrom(defaultHammerString()));
    // hin und zurueck ohne Verlust, auch mit geaenderten Werten
    HammerString s = defaultHammerString();
    s.detuneCent = constantCurve(4.5, EvidenceLevel::Open, "test", kKeyMin, kKeyMax);
    PedalValues p;
    p.undampedFrom = 95;
    p.softFactor = 0.8;
    Values w = valuesFrom(s, p);
    CHECK(sanitizeValues(type.table, w).empty());
    CHECK(stringFrom(w) == s);
    CHECK(pedalValuesFrom(w) == p);
    // der Fluegel ist ungemessen: Late decay, Damper und mehr sind offen (IK2-9, Uebernahme-Journal J13)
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
    // oberhalb von `undampedFrom` ohne Daempfer
    ToneJob high = singleNote(96, 2093.0, 0, kRate / 4, kRate / 2, kRate);
    HammerStrike a = strokeFrom(high, PedalValues{});
    CHECK_FALSE(a.damped);
    PedalValues allDamped;
    allDamped.undampedFrom = kKeyMax + 1;
    CHECK(strokeFrom(high, allDamped).damped);
    // innere Groesse `contact`: Kontaktzeit und Kraftspitze
    std::vector<float> tone;
    InnerQuantities innerQuantities;
    innerQuantities.requested = {"contact"};
    core->compute(jobC4(0, kRate / 2, kRate / 10), tone, &innerQuantities);
    REQUIRE(innerQuantities.result.size() == 1);
    CHECK(innerQuantities.result[0].values.size() == 2);
    CHECK(innerQuantities.result[0].values[0] > 0.0);
    CHECK(innerQuantities.result[0].values[1] > 0.0);
    // ohne Note still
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

    // Spur da, aber nicht getreten (0): Bit fuer Bit wie ohne
    ToneJob rejected = without;
    rejected.lanes.push_back(Lane{std::string(kLaneSoft), {{0, 0.0}}});
    rejected.lanes.push_back(Lane{std::string(kLanePractice), {{0, 0.0}}});
    std::vector<float> tone;
    core->compute(rejected, tone);
    CHECK(tone == normal);

    // Soft getreten: der Hammer trifft halb so schnell — leiser
    ToneJob soft = without;
    soft.lanes.push_back(Lane{std::string(kLaneSoft), {{0, 1.0}}});
    std::vector<float> softTone;
    core->compute(soft, softTone);
    CHECK(peak(softTone) < 0.8 * peak(normal));

    // Practice getreten: der Moderator daempft den Anschlag
    ToneJob practice = without;
    practice.lanes.push_back(Lane{std::string(kLanePractice), {{0, 1.0}}});
    std::vector<float> filz;
    core->compute(practice, filz);
    CHECK(filz != normal);
    CHECK(peak(filz) < peak(normal));

    // Soft mit Faktor 1 (Vorgabe): Bit fuer Bit wie ohne (IC: tempo · 1)
    const std::shared_ptr<const ToneCore> neutral = cores().create(kCoreName, valuesFrom(defaultHammerString()));
    std::vector<float> a, b;
    neutral->compute(without, a);
    neutral->compute(soft, b);
    CHECK(a == b);
}
