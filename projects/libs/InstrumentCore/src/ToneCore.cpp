/**
 * @file ToneCore.cpp
 * @brief InstrumentCore: factory of the cores and `normalize` (IK2-3 a, IK2-10 a)
 */
#include "InstrumentCore/ToneCore.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace lumi::core_models
{

void ToneCore::computeAtBridge(const ToneJob& job, std::vector<BridgeForce>& forces, InnerQuantities* innerQuantities) const
{
    forces.assign(1, BridgeForce{});
    compute(job, forces.front().force, innerQuantities);
}

std::unique_ptr<BridgeCalculation> ToneCore::beginAtBridge(const ToneJob&) const
{
    return nullptr;
}

std::vector<std::string> Factory::registerType(CoreType type)
{
    std::vector<std::string> errors = checkTable(type.table);
    if (!type.create) errors.push_back("no create function");
    if (type.perBody.empty() == static_cast<bool>(type.createWithBodies)) errors.push_back("values per body without createWithBodies or the other way round");
    if (type.info.stringSet && !type.stringSetFrom) errors.push_back("string set announced without stringSetFrom");
    if (!type.info.stringSet && type.stringSetFrom) errors.push_back("stringSetFrom without string set in the information");
    if (!type.table.core.empty() && this->type(type.table.core) != nullptr) errors.push_back("core registered twice: " + type.table.core);
    if (errors.empty()) m_types.push_back(std::move(type));
    return errors;
}

const CoreType* Factory::type(std::string_view name) const
{
    for (const CoreType& t : m_types)
        if (t.table.core == name) return &t;
    return nullptr;
}

std::vector<std::string> Factory::names() const
{
    std::vector<std::string> n;
    n.reserve(m_types.size());
    for (const CoreType& t : m_types) n.push_back(t.table.core);
    return n;
}

Values withBody(const CoreType& type, const Values& values, const Values& body)
{
    Values whole = values;
    for (const std::string& name : type.perBody)
    {
        if (const Value* w = body.find(name)) whole.set(name, *w);
        if (const std::string fingerprint = body.fingerprintOf(name); !fingerprint.empty()) whole.rememberFingerprint(name, fingerprint);
    }
    return whole;
}

Values perBodyOf(const CoreType& type, const Values& values)
{
    Values own;
    for (const std::string& name : type.perBody)
    {
        if (const Value* w = values.find(name)) own.set(name, *w);
        if (const std::string fingerprint = values.fingerprintOf(name); !fingerprint.empty()) own.rememberFingerprint(name, fingerprint);
    }
    return own;
}

std::shared_ptr<const ToneCore> Factory::create(std::string_view name, Values values, std::vector<std::string>* errors) const
{
    return create(name, std::move(values), {}, errors);
}

std::shared_ptr<const ToneCore> Factory::create(std::string_view name, Values values, std::vector<Values> others, std::vector<std::string>* errors) const
{
    const CoreType* t = type(name);
    if (t == nullptr)
    {
        if (errors != nullptr) errors->push_back("unknown core: " + std::string(name));
        return nullptr;
    }
    std::vector<std::string> f = sanitizeValues(t->table, values);
    if (!t->createWithBodies) others.clear();
    for (Values& w : others)
    {
        const std::vector<std::string> more = sanitizeValues(t->table, w);
        f.insert(f.end(), more.begin(), more.end());
    }
    if (!f.empty())
    {
        if (errors != nullptr) errors->insert(errors->end(), f.begin(), f.end());
        return nullptr;
    }
    return others.empty() ? t->create(values) : t->createWithBodies(values, others);
}

double normalize(const Factory& factory, std::string_view core, Values values, std::string_view referenceName, const ToneJob& probe,
                int rounds, std::vector<std::string>* errors)
{
    const CoreType* t = factory.type(core);
    const ParameterSpec* spec = t != nullptr ? findSpec(t->table, referenceName) : nullptr;
    if (t != nullptr && (spec == nullptr || spec->kind != ValueKind::Number))
    {
        if (errors != nullptr) errors->push_back("reference is not a number of the table: " + std::string(referenceName));
        return 0.0;
    }
    double reference = 1.0;
    for (int round = 0; round < std::max(1, rounds); ++round)
    {
        values.set(std::string(referenceName), reference);
        const std::shared_ptr<const ToneCore> k = factory.create(core, values, errors);
        if (!k) return 0.0;
        std::vector<float> tone;
        k->compute(probe, tone);
        double peak = 0.0;
        for (const float x : tone) peak = std::max(peak, static_cast<double>(std::abs(x)));
        const double raw = peak * reference;
        reference = raw > 0.0 ? raw / kNormPeak : 1.0;
    }
    return reference;
}

ToneJob referenceProbe(const ParameterTable& table)
{
    return referenceProbe(table, Values{});
}

namespace
{

ToneJob probeAt(int note)
{
    constexpr double kRate = 48000.0;
    const double hz = 440.0 * std::exp2((note - 69) / 12.0);
    return singleNote(note, hz, 0, static_cast<Frames>(kRate), static_cast<Frames>(kRate), kRate);
}

}

ToneJob referenceProbe(const ParameterTable& table, const Values& values)
{
    const auto [noteMin, noteMax] = keyRangeOf(table, values);
    return probeAt((noteMin + noteMax) / 2);
}

BlownWays blownWays(const CoreType& type, const Values& values)
{
    if (type.blownWaysFrom) return type.blownWaysFrom(values);
    const bool blown = type.info.blownArticulation, reed = type.info.reedArticulation;
    return {blown && type.info.continuousExcitation && type.info.computePath == ComputePath::Chain, blown, blown, reed, reed, reed, reed, reed};
}

std::vector<PlayableKey> playableKeys(const CoreType& type, const Values& values)
{
    const auto [noteMin, noteMax] = keyRangeOf(type.table, values);
    std::vector<PlayableKey> keys;
    if (type.playableKeysFrom) keys = type.playableKeysFrom(values);
    if (keys.empty())
    {
        for (int n = noteMin; n <= noteMax; ++n) keys.push_back({n, 0});
        return keys;
    }
    std::erase_if(keys, [&](const PlayableKey& t) { return t.note < noteMin || t.note > noteMax; });
    std::stable_sort(keys.begin(), keys.end(), [](const PlayableKey& a, const PlayableKey& b) { return a.note < b.note; });
    keys.erase(std::unique(keys.begin(), keys.end(), [](const PlayableKey& a, const PlayableKey& b) { return a.note == b.note; }),
                 keys.end());
    return keys;
}

Value defaultOf(const CoreType& type, const Values& values, const ParameterSpec& spec)
{
    return type.defaultFrom ? type.defaultFrom(values, spec.name) : spec.defaultValue;
}

int middlePlayableKey(const CoreType& type, const Values& values)
{
    const auto [noteMin, noteMax] = keyRangeOf(type.table, values);
    const int center = (noteMin + noteMax) / 2;
    int best = -1;
    for (const PlayableKey& t : playableKeys(type, values))
        if (best < 0 || std::abs(t.note - center) < std::abs(best - center)) best = t.note;  // ascending: the lower one in a tie
    return best;
}

ToneJob referenceProbe(const CoreType& type, const Values& values)
{
    const int note = middlePlayableKey(type, values);
    if (note < 0) return referenceProbe(type.table, values);
    return probeAt(note);
}

double normalizeByTable(const Factory& factory, std::string_view core, const Values& values, std::vector<std::string>* errors)
{
    const CoreType* t = factory.type(core);
    if (t == nullptr || t->table.referenceValue.empty())
    {
        if (errors != nullptr) errors->push_back(t == nullptr ? "unknown core: " + std::string(core) : "core has no reference: " + std::string(core));
        return 0.0;
    }
    // NT1 a: at the middle playable key — the values sanitized so that the core can name its keys
    Values sanitized = values;
    if (!sanitizeValues(t->table, sanitized).empty()) sanitized = values;
    Values played = values;
    if (t->onePlayer) t->onePlayer(played);  // 36-9d
    return normalize(factory, core, std::move(played), t->table.referenceValue, referenceProbe(*t, sanitized), t->table.referenceRounds, errors);
}

}  // namespace lumi::core_models
