/**
 * @file HammerCore.cpp
 * @brief InstrumentModels, core `hammerString`: table, values ↔ performance, adapter (34d)
 */
#include "InstrumentModels/hammer/HammerCore.hpp"

#include "InstrumentModels/hammer/BackReaction.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

namespace lumi::core_models::hammer
{

namespace
{

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kUndamped = "undampedFrom";
constexpr std::string_view kSoft = "softFactor";
constexpr std::string_view kModeratorStiffness = "moderatorStiffness";
constexpr std::string_view kModeratorExponent = "moderatorExponent";

ParameterSpec number(std::string_view name, std::string_view title, std::string_view unit, double from, double to,
                     double defaultValue, EvidenceLevel evidenceLevel, std::string_view origin)
{
    ParameterSpec a;
    a.name = std::string(name);
    a.title = std::string(title);
    a.group = "Pedals";
    a.kind = ValueKind::Number;
    a.rendering = Rendering::Control;
    a.unit = std::string(unit);
    a.from = from;
    a.to = to;
    a.defaultValue = defaultValue;
    a.evidenceLevel = evidenceLevel;
    a.origin = std::string(origin);
    a.sources = {"lumiviz"};  // WZ1 a: the three pedal values are open as in IC — our own default
    return a;
}

ParameterTable buildTable()
{
    ParameterTable t;
    t.core = std::string(kCoreName);
    t.title = "Hammer string";  // TT1 a (S181): the method, not an instrument (upright, honky-tonk, CP-70 on the same core)
    t.algorithmVersion = 2;  // S187 (HS-3 a): the contact 32-fold instead of 8-fold
    t.noteMin = kKeyMin;
    t.noteMax = kKeyMax;
    t.groups = {"Keys", "String", "Choir", "Decay", "Hammer", "Damper", "Pedals"};
    // KL4 a (S181): the key range per instrument as two integers as in the core `bar` (KS1 a) — the CP-70 has 73 keys
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    for (const auto& [name, title, defaultValue] : {std::tuple{kNameNoteMin, "Lowest key", kKeyMin}, std::tuple{kNameNoteMax, "Highest key", kKeyMax}})
    {
        ParameterSpec a;
        a.name = std::string(name);
        a.title = title;
        a.group = "Keys";
        a.kind = ValueKind::Integer;
        a.rendering = Rendering::Control;
        a.unit = "MIDI";
        a.from = kKeyMin;
        a.to = kKeyMax;
        a.defaultValue = std::int64_t{defaultValue};
        // table-wide (the text names all instruments); the sources per instrument at the value (QM1 a): the grand piano
        // Salamander
        a.evidenceLevel = EvidenceLevel::Open;
        a.origin = "grand piano 88 keys A0-C8 (Salamander: Yamaha C5, sampled A0 to C8); upright and honky-tonk A0-C8 (open); "
                     "CP-70 73 keys E1-E7 (IC, open)";
        a.sources = {"salamander"};
        a.definesSound = false;
        t.values.push_back(std::move(a));
    }
    const HammerString& v = defaultHammerString();
    for (const CurveSpec& k : curveSpecs())
    {
        ParameterSpec a;
        a.name = std::string(k.name);
        a.title = std::string(k.title);
        a.group = std::string(k.group);
        a.kind = ValueKind::Curve;
        a.rendering = Rendering::Curve;
        a.unit = std::string(k.unit);
        a.scale = k.scale;
        a.from = k.from;
        a.to = k.to;
        a.defaultValue = v.*k.field;
        a.evidenceLevel = (v.*k.field).evidenceLevel;
        a.origin = (v.*k.field).origin;
        a.sources = (v.*k.field).sources;
        t.values.push_back(std::move(a));
    }
    ParameterSpec undamped;
    undamped.name = std::string(kUndamped);
    undamped.title = "Undamped from";
    undamped.group = "Pedals";
    undamped.kind = ValueKind::Integer;
    undamped.rendering = Rendering::Control;
    undamped.unit = "MIDI";
    undamped.from = kKeyMin;
    undamped.to = kKeyMax + 1;
    undamped.defaultValue = std::int64_t{kDefaultUndampedFrom};
    undamped.evidenceLevel = EvidenceLevel::Source;
    undamped.origin = "Salamander SFZ (Holm): notes without dampers from lokey=89 (D1 a)";
    undamped.sources = {"salamander"};
    t.values.push_back(std::move(undamped));
    t.values.push_back(number(kSoft, "Soft factor", "", 0.1, 1.0, 1.0, EvidenceLevel::Open,
                           "open: \"nearly negligible\" (forum, report only); 1 = as without (IC K1 F-4-1 a)"));
    t.values.push_back(number(kModeratorStiffness, "Moderator stiffness", "N/mm^p", 0.01, 1e4, 2.0, EvidenceLevel::Open,
                           "open: no model found in the literature (IC draft section 2.1)"));
    t.values.push_back(number(kModeratorExponent, "Moderator exponent", "", 1.0, 6.0, 2.0, EvidenceLevel::Open,
                           "open: no model found in the literature (IC draft section 2.1)"));
    return t;
}

bool isPedalDown(const ToneJob& job, std::string_view laneName, Frames start)
{
    const Lane* s = findLane(job, laneName);
    return s != nullptr && laneValue(*s, start, 0.0) >= 0.5;
}

}  // namespace

const CoreType& coreType()
{
    static const CoreType type = [] {
        CoreType t;
        t.table = buildTable();
        t.info.computePath = ComputePath::Note;
        t.info.velocityLevelInName = true;
        t.info.lanes = {std::string(kLaneSoft), std::string(kLanePractice), std::string(kLaneUnaCorda)};
        t.info.innerQuantities = {"contact"};
        t.info.preparationExpensive = false;
        t.info.bodyOnLayer = true;  // FU1 a: the soundboard on the layer, the app convolves it
        t.info.damperLane = std::string(kLaneMute);  // S306 (HP7-3 a): half pedal
        t.damperLawFrom = [](const Values& w) -> DamperLaw {
            return [stringIndex = stringFrom(w), from = pedalValuesFrom(w).undampedFrom](int note, int velocityLevel) {
                return note < from ? damperReleaseTailS(stringIndex, note, velocityLevel) : 0.0;
            };
        };
        t.stringLoadFrom = [](const Values& w) {
            const std::pair<int, int> keyRange = keyRangeOf(coreType().table, w);
            return stringLoad(stringFrom(w), keyRange.first, keyRange.second);
        };
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> {
            return std::make_shared<const HammerCore>(stringFrom(w), pedalValuesFrom(w));
        };
        return t;
    }();
    return type;
}

const std::vector<Preset>& templates()
{
    // the pedal values as in IC `Keyboard` (default for all three); `undampedFrom` taken over from the grand piano
    // (Salamander)
    static const std::vector<Preset> v = [] {
        // the key range: upright and honky-tonk as in IC `tastaturUpright` (default A0–C8, our own assumption), the
        // CP-70 after IC `tastaturCp70` 73 keys E1–E7 (open, without a named source)
        const SourcesPerValue fromGrandPiano = {{std::string(kUndamped), {"salamander"}}};
        return std::vector<Preset>{
            {"upright_piano", "Upright piano", buildDefaultUpright(), PedalValues{}, {kKeyMin, kKeyMax}, true, fromGrandPiano},
            {"honky_tonk_piano", "Honky-tonk piano", buildDefaultHonkytonk(), PedalValues{}, {kKeyMin, kKeyMax}, true, fromGrandPiano},
            {"electric_grand_piano", "Electric grand piano", buildDefaultCp70(), PedalValues{}, {28, 100}, true, fromGrandPiano},
        };
    }();
    return v;
}

Values valuesOf(const Preset& templateValue)
{
    Values w = valuesFrom(templateValue.stringIndex, templateValue.pedals, templateValue.keyRange);
    for (const ParameterSpec& a : coreType().table.values)
    {
        if (a.kind == ValueKind::Curve) continue;
        std::vector<std::string> q{"lumiviz"};
        for (const auto& [n, s] : templateValue.sources)
            if (n == a.name) q = s;
        w.setSources(a.name, q);
    }
    return w;
}

Values valuesFrom(const HammerString& stringIndex, const PedalValues& pedals, std::pair<int, int> keyRange)
{
    Values w;
    w.fields.emplace_back(std::string(kNameNoteMin), std::int64_t{keyRange.first});
    w.fields.emplace_back(std::string(kNameNoteMax), std::int64_t{keyRange.second});
    for (const CurveSpec& k : curveSpecs()) w.fields.emplace_back(std::string(k.name), stringIndex.*k.field);
    w.fields.emplace_back(std::string(kUndamped), std::int64_t{pedals.undampedFrom});
    w.fields.emplace_back(std::string(kSoft), pedals.softFactor);
    w.fields.emplace_back(std::string(kModeratorStiffness), pedals.moderatorStiffness);
    w.fields.emplace_back(std::string(kModeratorExponent), pedals.moderatorExponent);
    return w;
}

HammerString stringFrom(const Values& values)
{
    HammerString s;
    for (const CurveSpec& k : curveSpecs())
        if (const Value* w = values.find(k.name))
            if (const Curve* curve = std::get_if<Curve>(w)) s.*k.field = *curve;
    return s;
}

PedalValues pedalValuesFrom(const Values& values)
{
    PedalValues p;
    if (const Value* w = values.find(kUndamped))
        if (const auto* g = std::get_if<std::int64_t>(w)) p.undampedFrom = static_cast<int>(*g);
    if (const Value* w = values.find(kSoft))
        if (const auto* z = std::get_if<double>(w)) p.softFactor = *z;
    if (const Value* w = values.find(kModeratorStiffness))
        if (const auto* z = std::get_if<double>(w)) p.moderatorStiffness = *z;
    if (const Value* w = values.find(kModeratorExponent))
        if (const auto* z = std::get_if<double>(w)) p.moderatorExponent = *z;
    return p;
}

HammerStrike strokeFrom(const ToneJob& job, const PedalValues& pedals)
{
    HammerStrike a;
    a.rate = static_cast<int>(job.rate);
    a.velocityLevel = job.velocityLevel;
    if (job.notes.empty()) return a;
    const ChainNote& n = job.notes.front();
    a.key = n.note;
    a.hz = n.hz;
    a.hold = n.end - n.start;
    a.damped = n.note < pedals.undampedFrom;
    if (const Lane* damper = findLane(job, kLaneMute); damper != nullptr && !damper->points.empty())
    {
        // S306 (HP7-3 a): the first point is the release of the key
        for (const LanePoint& p : damper->points)
            a.dampers.push_back({p.frame - n.start, static_cast<int>(std::lround(std::clamp(p.value, 0.0, 1.0) * kDamperSteps))});
        a.hold = std::clamp<std::int64_t>(a.dampers.front().fromFrame, 1, std::max<std::int64_t>(1, a.hold));
    }
    if (isPedalDown(job, kLaneSoft, n.start)) a.tempoFactor = pedals.softFactor;
    a.unaCorda = isPedalDown(job, kLaneUnaCorda, n.start);  // 31f (UF11 a)
    if (isPedalDown(job, kLanePractice, n.start))
    {
        a.moderatorStiffness = pedals.moderatorStiffness;
        a.moderatorExponent = pedals.moderatorExponent;
    }
    return a;
}

HammerCore::HammerCore(HammerString stringIndex, PedalValues pedals) : m_string(std::move(stringIndex)), m_pedals(pedals) {}

Frames HammerCore::tail(const ToneJob& job, Frames maximum) const
{
    const HammerStrike a = strokeFrom(job, m_pedals);
    if (a.dampers.empty()) return hammerTail(m_string, a, maximum);
    // after the end of the note, not after the release: with a contour the key can be released earlier
    const Frames note = job.notes.front().end - job.notes.front().start;
    const Frames farEnd = maximum + std::max<Frames>(0, note - a.hold);
    return std::clamp<Frames>(a.hold + hammerTail(m_string, a, farEnd) - note, 1, std::max<Frames>(1, maximum));
}

std::vector<double> HammerCore::brakingFor(const std::shared_ptr<const Bridge>& bridge, int key) const
{
    const std::pair<std::shared_ptr<const Bridge>, int> place{bridge, key};
    {
        const std::lock_guard<std::mutex> lock(m_mutex);
        if (const auto present = m_braking.find(place); present != m_braking.end()) return present->second;
    }
    // computed without a lock: if two threads request the same key at the same time, both compute the same
    std::vector<double> fresh = backReaction(m_string, key, *bridge);
    const std::lock_guard<std::mutex> lock(m_mutex);
    return m_braking.emplace(place, std::move(fresh)).first->second;
}

void HammerCore::compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const
{
    if (job.notes.empty())
    {
        tone.assign(static_cast<std::size_t>(std::max<Frames>(0, job.frames)), 0.0f);
        return;
    }
    HammerMeasurement measurement;
    const bool measure = innerQuantities != nullptr &&
                        std::find(innerQuantities->requested.begin(), innerQuantities->requested.end(), "contact") != innerQuantities->requested.end();
    HammerStrike strike = strokeFrom(job, m_pedals);
    if (job.bridge) strike.braking = brakingFor(job.bridge, strike.key);
    computeHammerTone(m_string, strike, tone, job.frames, measure ? &measurement : nullptr);
    if (measure) innerQuantities->result.push_back(InnerQuantity{"contact", "s, N", {measurement.contactS, measurement.forcePeakN}});
}

}  // namespace lumi::core_models::hammer
