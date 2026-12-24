/**
 * @file ReedCore.cpp
 * @brief InstrumentModels, core `freeReed`: table, values ↔ performance, adapter, presets (34j-2, algorithm version 2
 *        since 34j-6; derivation in the header of `ReedCore.hpp`)
 */
#include "InstrumentModels/reed/ReedCore.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <utility>

namespace lumi::core_models::reed
{

namespace
{

constexpr int kKeyRangeMin = 21;   // A0
constexpr int kKeyRangeMax = 108;  // C8

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kNameBassBelow = "bassBelow";
constexpr std::string_view kRanks = "ranks";
constexpr std::string_view kBassRanks = "bassRanks";
constexpr std::string_view kRankSemitones = "semitones";
constexpr std::string_view kRankBeating = "beatA4";
constexpr std::string_view kRankLevel = "level";
constexpr std::string_view kWindMin = "windMin";
constexpr std::string_view kWindMax = "windMax";
constexpr std::string_view kBendValve = "palletBend";

/// The groups of the table in their order (`valuesFrom` writes in the same one).
constexpr std::string_view kGroups[] = {"Keys", "Reed", "Chamber", "Wind", "Ranks", "Bass ranks", "Case", "Tunable", "Output"};

ParameterSpec spec(std::string_view name, std::string_view title, std::string_view group, ValueKind kind, std::string_view unit = {},
                       double from = 0.0, double to = 1.0)
{
    ParameterSpec a;
    a.name = std::string(name);
    a.title = std::string(title);
    a.group = std::string(group);
    a.kind = kind;
    a.rendering = renderingFor(kind);
    a.unit = std::string(unit);
    a.from = from;
    a.to = to;
    a.evidenceLevel = EvidenceLevel::Open;
    a.sources = {"lumiviz"};
    return a;
}

/// A value of the performance (or of a rank) in the table: spec, reading, setting.
template <typename S>
struct Field
{
    ParameterSpec spec;
    std::function<Value(const S&)> read;
    std::function<void(S&, const Value&)> set;
};

template <typename S>
Field<S> number(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from, double to,
             double S::* field)
{
    return Field<S>{spec(name, title, group, ValueKind::Number, unit, from, to), [field](const S& s) { return Value{s.*field}; },
                   [field](S& s, const Value& w) {
                       if (const auto* d = std::get_if<double>(&w)) s.*field = *d;
                   }};
}

template <typename S>
Field<S> integer(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from, double to,
                 int S::* field)
{
    return Field<S>{spec(name, title, group, ValueKind::Integer, unit, from, to),
                   [field](const S& s) { return Value{static_cast<std::int64_t>(s.*field)}; },
                   [field](S& s, const Value& w) {
                       if (const auto* g = std::get_if<std::int64_t>(&w)) s.*field = static_cast<int>(*g);
                   }};
}

template <typename S>
Field<S> switchControl(std::string_view name, std::string_view title, std::string_view group, bool S::* field)
{
    return Field<S>{spec(name, title, group, ValueKind::Switch), [field](const S& s) { return Value{s.*field}; },
                   [field](S& s, const Value& w) {
                       if (const auto* b = std::get_if<bool>(&w)) s.*field = *b;
                   }};
}

/// The fields of a rank (an entry of the lists `ranks` and `bassRanks`).
const std::vector<Field<Course>>& rankFields()
{
    static const std::vector<Field<Course>> f = {
        integer<Course>(kRankSemitones, "Footage in semitones", "", "", -36, 36, &Course::semitones),
        number<Course>(kRankBeating, "Beating at A4", "", "Hz", -20.0, 20.0, &Course::beatingA4Hz),
        number<Course>(kRankLevel, "Level", "", "", 0.0, 10.0, &Course::level),
    };
    return f;
}

/// The values of the performance without a curve, except the lists of the ranks, in the order of the table.
const std::vector<Field<ReedPerformance>>& fields()
{
    static const std::vector<Field<ReedPerformance>> f = {
        integer<ReedPerformance>(kNameNoteMin, "Lowest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &ReedPerformance::noteMin),
        integer<ReedPerformance>(kNameNoteMax, "Highest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &ReedPerformance::noteMax),
        integer<ReedPerformance>(kNameBassBelow, "Bass side below key", "Keys", "MIDI", 0, kKeyRangeMax + 1, &ReedPerformance::bassFrom),
        number<ReedPerformance>(kWindMin, "Wind at expression 0", "Wind", "Pa", 1.0, 20000.0, &ReedPerformance::windMinPa),
        number<ReedPerformance>(kWindMax, "Wind at expression 1", "Wind", "Pa", 1.0, 20000.0, &ReedPerformance::windMaxPa),
        switchControl<ReedPerformance>(kBendValve, "Bend by the pallet", "Wind", &ReedPerformance::bendByValve),
        number<ReedPerformance>("caseLowpass", "Case low-pass", "Case", "Hz", 0.0, 20000.0, &ReedPerformance::housingLowPassHz),
    };
    return f;
}

/// A curve per key of the performance in the table (34j-6): over the pitch of the reed, logarithmic; evidence level,
/// origin and sources are carried by the curve of the preset.
struct CurveField
{
    std::string_view name, title, group, unit;
    double from, to;
    Curve ReedPerformance::* field;
};

const std::vector<CurveField>& curveFields()
{
    static const std::vector<CurveField> f = {
        {"reedLength", "Reed length", "Reed", "m", 1e-3, 0.3, &ReedPerformance::lengthM},
        {"reedWidth", "Reed width", "Reed", "m", 1e-4, 0.05, &ReedPerformance::widthM},
        {"reedMassPerArea", "Reed mass per area", "Reed", "kg/m²", 1e-3, 100.0, &ReedPerformance::arealMass},
        {"reedDamping", "Reed damping ratio", "Reed", "", 1e-5, 0.5, &ReedPerformance::zeta},
        {"reedRest", "Rest opening", "Reed", "m", 1e-6, 0.01, &ReedPerformance::restM},
        {"sideGap", "Side gap", "Reed", "m", 1e-7, 0.01, &ReedPerformance::sideGapM},
        {"chamberVolume", "Chamber volume", "Chamber", "m³", 1e-9, 0.1, &ReedPerformance::reedChamberM3},
        {"channelLength", "Channel length", "Chamber", "m", 1e-4, 1.0, &ReedPerformance::channelLengthM},
        {"channelArea", "Channel area", "Chamber", "m²", 1e-8, 0.01, &ReedPerformance::channelAreaM2},
        {"valveArea", "Pallet opening", "Chamber", "m²", 1e-8, 0.01, &ReedPerformance::valveAreaM2},
    };
    return f;
}

/// A tuned curve of the performance in the table (IK2-11 a), in the order of the tuner.
struct TunedField
{
    std::string name, title, unit, origin;
    Scale scale;
    double from, to;
    std::function<Curve&(ReedPerformance&)> closed;
};

const std::vector<TunedField>& tunedFields()
{
    static const std::vector<TunedField> f = [] {
        std::vector<TunedField> v = {
            {std::string(kNaturalFrequency), "Reed frequency per key", "Hz",
             "tuned through the model: f0 of the reed so that it plays the key at the middle wind (ZV5 a; it sounds \"somewhat below\" "
             "f0, Cottingham)",
             Scale::Logarithmic, 1.0, 20000.0, [](ReedPerformance& s) -> Curve& { return s.naturalFrequencyPerNote; }},
        };
        for (int k = 0; k < kBendSteps; ++k)
        {
            char title[64];
            std::snprintf(title, sizeof title, "Bend at pallet %.2f", bendStep(k));
            v.push_back({bendStepName(k), title, "cent",
                         "tuned through the model (ZV8 a): the pitch against the open pallet at the middle wind with the pallet opening "
                         "2^(-k/4); below the key's limit the value of the limit; 0 without bend",
                         Scale::Linear, -1200.0, 0.0,
                         [k](ReedPerformance& s) -> Curve& { return s.bendCentPerStep[static_cast<std::size_t>(k)]; }});
        }
        v.push_back({std::string(kBendLimitOpening), "Bend limit, pallet opening", "",
                     "tuned through the model (ZV8 a): the smallest pallet opening at which the reed still speaks at the middle wind, "
                     "within 1 %; 1 without bend",
                     Scale::Logarithmic, 1e-3, 1.0, [](ReedPerformance& s) -> Curve& { return s.bendLimitOpening; }});
        v.push_back({std::string(kBendLimitCent), "Bend limit", "cent",
                     "tuned through the model (ZV8 a): the pitch there against the open pallet — the deepest bend of the key (SK3 a: "
                     "the instrument carries the limit); 0 without bend",
                     Scale::Linear, -1200.0, 0.0, [](ReedPerformance& s) -> Curve& { return s.bendLimitCent; }});
        for (int k = 0; k < kStrengthLevels; ++k)
        {
            char title[64];
            std::snprintf(title, sizeof title, "Strength at %d dB", strengthLevelDb(k));
            v.push_back({strengthLevelName(k), title, "",
                         "tuned through the model (ZV10 a): the strength (expression 0 … 1) at which the whole tone of the key sounds "
                         "this many dB quieter than at full strength (momentary loudness of the last 0.4 s of 1 s held, within 0.05 LU); "
                         "0 below the dynamics of the key, the rest goes to the level (BD3 a); strength = this value times the "
                         "expression (SK4 a)",
                         Scale::Linear, 0.0, 1.0,
                         [k](ReedPerformance& s) -> Curve& { return s.strengthPerLevel[static_cast<std::size_t>(k)]; }});
        }
        v.push_back({std::string(dynamics::kDynamics), "Dynamic range", "dB",
                     "tuned through the model (BD3 a): how much quieter the whole tone of the key sounds at strength 0 than at 1 "
                     "(momentary loudness of the last 0.4 s of 1 s held); below it a level plays strength 0 and lowers the output "
                     "by the rest",
                     Scale::Linear, 0.0, 120.0, [](ReedPerformance& s) -> Curve& { return s.dynamicsDb; }});
        v.push_back({std::string(kTail), "Release time", "s",
                     "tuned through the model (ZV11 a, ZV13 a): the whole tone of the key, the longest release over the hold times "
                     "0.1, 0.25, 0.5, 1, 2, 4 s and the strengths 0, 0.5, 1 — from the end of the wind until every 5 ms block stays 60 dB "
                     "below the loudest block of the same note",
                     Scale::Logarithmic, 1e-3, 60.0, [](ReedPerformance& s) -> Curve& { return s.tailS; }});
        return v;
    }();
    return f;
}

Curve& curveIn(ReedPerformance& s, const TunedField& g)
{
    return g.closed(s);
}

const Curve& curveIn(const ReedPerformance& s, const TunedField& g)
{
    return g.closed(const_cast<ReedPerformance&>(s));  // read only
}

/// Evidence level and origin of the values without a curve (table-wide, the text names all four instruments); the
/// curves carry their own (`Defaults.cpp`).
void evidence(ParameterSpec& a)
{
    const auto set = [&](EvidenceLevel b, std::string h) {
        a.evidenceLevel = b;
        a.origin = std::move(h);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax)
        set(EvidenceLevel::Open, "the range of each instrument as in IC Vorgaben.cpp: accordion F1–A6 (bass side below F3), harmonium "
                                 "C3–F6, melodica F3–C6, harmonica C4–C7 (open)");
    else if (n == kNameBassBelow)
        set(EvidenceLevel::Open, "accordion: the Stradella bass side below F3 (IC F-5 a; open); 0 = none");
    else if (n == kWindMin || n == kWindMax)
        set(EvidenceLevel::Open, "one wind for all keys (ZV2 a), geometric over the expression: accordion and melodica 200–1600 Pa "
                                 "(assumption; the lab axis of Adachi et al. 2026 is 0–2.5 kPa), harmonium 200–1500 Pa (\"0.2-1.5 kPa in a "
                                 "real harmonium\", Puranik & Scavone 2023 p. 1810), harmonica 150–1000 Pa (assumption; Millot & Baumann "
                                 "compute 570 and 783 Pa); every key speaks over its range (S190 34j-5)");
    else if (n == kBendValve)
        set(EvidenceLevel::Source, "accordion and melodica (ZV7 a): a half pressed key closes the pallet and lowers the pitch (Adachi et al. "
                                  "2026); the bend over the pallet per key is tuned through the model (ZV8 a); harmonium and harmonica "
                                  "without bend");
    else if (n == kRanks)
        set(EvidenceLevel::Source, "accordion musette M + M+ beating 2.00 Hz at A4 = 7.9 ct (Hergert p. 4460, read in IC), rising ∝ "
                                  "√(f/440) over the range (open); levels open; the others one 8′ rank");
    else if (n == kBassRanks)
        set(EvidenceLevel::Calculation, "accordion bass side 8′ + 4′ (ZV6 a): the 16′ of F1 would lie at 21.8 Hz, the lowest real reed about "
                                    "E1; the reeds F0–E1 do not speak at 200 Pa (S190 34j-5)");
    else if (n == "caseLowpass")
        set(EvidenceLevel::Open, "harmonium 3 kHz, first order (DAFx23: ten biquads, values not available — open); 0 = none");
    else
        set(EvidenceLevel::Open, "IC Vorgaben.cpp (open)");
}

/// QM1 a: the sources of a value without a curve in a preset, otherwise our own default.
std::vector<std::string> sourcesIn(const Preset& v, std::string_view name)
{
    for (const auto& [n, q] : v.sources)
        if (n == name) return q;
    return {"lumiviz"};
}

ParameterSpec rankList(std::string_view name, std::string_view title, std::string_view group, std::size_t min, const Value& defaultValue)
{
    ParameterSpec l = spec(name, title, group, ValueKind::List);
    for (const Field<Course>& f : rankFields())
    {
        ParameterSpec e = f.spec;
        e.defaultValue = f.read(Course{});
        l.fields.push_back(std::move(e));
    }
    l.entriesMin = min;
    l.entriesMax = 8;
    l.defaultValue = defaultValue;
    return l;
}

ParameterTable buildTable(const Preset& templateValue)
{
    const ReedPerformance& defaultValue = templateValue.performance;
    ParameterTable t;
    t.core = std::string(kCoreName);
    t.title = "Free reed";
    t.algorithmVersion = 2;  // S191 (34j-6): quantities per key as curves, one wind, f₀ at the mean pressure
    t.noteMin = kKeyRangeMin;
    t.noteMax = kKeyRangeMax;
    for (const std::string_view g : kGroups) t.groups.emplace_back(g);
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    const Values v = valuesFrom(defaultValue);
    for (const std::string& group : t.groups)
    {
        for (const Field<ReedPerformance>& f : fields())
            if (f.spec.group == group)
            {
                ParameterSpec a = f.spec;
                a.defaultValue = f.read(defaultValue);
                evidence(a);
                a.sources = sourcesIn(templateValue, a.name);
                a.definesSound = a.name != kNameNoteMin && a.name != kNameNoteMax;
                t.values.push_back(std::move(a));
            }
        for (const CurveField& k : curveFields())
            if (k.group == group)
            {
                ParameterSpec a = spec(k.name, k.title, k.group, ValueKind::Curve, k.unit, k.from, k.to);
                a.scale = Scale::Logarithmic;
                a.defaultValue = defaultValue.*k.field;
                a.evidenceLevel = (defaultValue.*k.field).evidenceLevel;
                a.origin = (defaultValue.*k.field).origin;
                a.sources = (defaultValue.*k.field).sources;
                t.values.push_back(std::move(a));
            }
        if (group == "Ranks" || group == "Bass ranks")
        {
            const bool bass = group == "Bass ranks";
            const std::string_view name = bass ? kBassRanks : kRanks;
            ParameterSpec l = rankList(name, bass ? "Bass ranks" : "Ranks", group, bass ? 0 : 1, *v.find(name));
            evidence(l);
            l.sources = sourcesIn(templateValue, l.name);
            t.values.push_back(std::move(l));
        }
        if (group == "Tunable")
            for (const TunedField& g : tunedFields())
            {
                ParameterSpec a = spec(g.name, g.title, "Tunable", ValueKind::Curve, g.unit, g.from, g.to);
                a.scale = g.scale;
                a.defaultValue = Curve{};
                a.tuned = true;
                a.evidenceLevel = EvidenceLevel::Calculation;
                a.origin = std::string(g.origin);
                t.values.push_back(std::move(a));
            }
    }
    ParameterSpec reference = spec(kReference, "Output reference", "Output", ValueKind::Number, "", 1e-12, 1e12);
    reference.defaultValue = 1.0;
    reference.evidenceLevel = EvidenceLevel::Calculation;
    reference.origin = "normiere: peak 0.5 at the middle key of the instrument, level 0 (expression 1), held 1 s (IK2-10 a; IC: 0.6 s at "
                     "the middle above the bass side)";
    reference.definesSound = false;
    t.values.push_back(std::move(reference));
    t.referenceValue = std::string(kReference);
    return t;
}

List rankListFrom(const std::vector<Course>& courses)
{
    List l;
    for (const Course& c : courses)
    {
        Values e;
        for (const Field<Course>& f : rankFields()) e.fields.emplace_back(f.spec.name, f.read(c));
        l.entries.push_back(std::move(e));
    }
    return l;
}

std::vector<Course> ranksFrom(const Value& w)
{
    std::vector<Course> v;
    if (const List* l = std::get_if<List>(&w))
        for (const Values& e : l->entries)
        {
            Course c;
            for (const Field<Course>& f : rankFields())
                if (const Value* x = e.find(f.spec.name)) f.set(c, *x);
            v.push_back(c);
        }
    return v;
}

/// QM1 a: the sources of the values without a curve per preset (the curves carry their own).
SourcesPerValue sourcesOfReed(const ReedPerformance& s)
{
    SourcesPerValue q;
    if (s.name == "Akkordeon")
    {
        q.emplace_back(std::string(kRanks), std::vector<std::string>{"hergert2023"});
        q.emplace_back(std::string(kBassRanks), std::vector<std::string>{"accordionists-info"});
    }
    if (s.name == "Harmonium")
    {
        q.emplace_back(std::string(kWindMin), std::vector<std::string>{"puranik2023"});
        q.emplace_back(std::string(kWindMax), std::vector<std::string>{"puranik2023"});
    }
    return q;
}

Preset presetFrom(std::string name, std::string title, ReedPerformance s)
{
    SourcesPerValue q = sourcesOfReed(s);
    return Preset{std::move(name), std::move(title), std::move(s), std::move(q)};
}

}  // namespace

std::string bendStepName(int k)
{
    return "bendStep" + std::to_string(k + 1);
}

std::string strengthLevelName(int k)
{
    return dynamics::levelName(k);
}

std::vector<std::string> tunedNames()
{
    std::vector<std::string> v;
    for (const TunedField& g : tunedFields()) v.push_back(g.name);
    return v;
}

const std::vector<Preset>& templates()
{
    static const std::vector<Preset> v = {
        presetFrom("accordion", "Accordion", buildDefaultAccordion()),
        presetFrom("harmonium", "Harmonium", buildDefaultHarmonium()),
        presetFrom("melodica", "Melodica", buildDefaultMelodica()),
        presetFrom("harmonica", "Harmonica", buildDefaultHarmonica()),
    };
    return v;
}

Values valuesOf(const Preset& templateValue)
{
    Values w = valuesFrom(templateValue.performance);
    for (const ParameterSpec& a : coreType().table.values)
        if (a.kind != ValueKind::Curve) w.setSources(a.name, sourcesIn(templateValue, a.name));
    return w;
}

const CoreType& coreType()
{
    static const CoreType type = [] {
        CoreType t;
        t.table = buildTable(templates().front());
        t.info.computePath = ComputePath::Note;
        t.info.velocityLevelInName = true;
        t.info.lanes = {std::string(lane::kExpression), std::string(lane::kPitch), std::string(lane::kVibrato), std::string(kLaneBellows)};
        t.info.continuousExcitation = true;  // 34j-7 (ZV3 a, SK4 a): the expression is the wind, not a level
        t.info.innerQuantities = {std::string(kInnerTip)};
        t.info.preparationExpensive = false;
        t.info.bodyOnLayer = false;
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> { return std::make_shared<const ReedCore>(performanceFrom(w)); };
        return t;
    }();
    return type;
}

Values valuesFrom(const ReedPerformance& performance)
{
    Values w;
    for (const std::string_view group : kGroups)
    {
        for (const Field<ReedPerformance>& f : fields())
            if (f.spec.group == group) w.fields.emplace_back(f.spec.name, f.read(performance));
        for (const CurveField& k : curveFields())
            if (k.group == group) w.fields.emplace_back(std::string(k.name), performance.*k.field);
        if (group == "Ranks") w.fields.emplace_back(std::string(kRanks), rankListFrom(performance.courses));
        if (group == "Bass ranks") w.fields.emplace_back(std::string(kBassRanks), rankListFrom(performance.bassCourses));
        if (group == "Tunable")
            for (const TunedField& g : tunedFields()) w.fields.emplace_back(g.name, curveIn(performance, g));
    }
    w.fields.emplace_back(std::string(kReference), performance.outputReference);
    return w;
}

ReedPerformance performanceFrom(const Values& values)
{
    ReedPerformance s;
    for (const Field<ReedPerformance>& f : fields())
        if (const Value* w = values.find(f.spec.name)) f.set(s, *w);
    for (const CurveField& k : curveFields())
        if (const Value* w = values.find(k.name))
            if (const Curve* curve = std::get_if<Curve>(w)) s.*k.field = *curve;
    if (const Value* w = values.find(kRanks)) s.courses = ranksFrom(*w);
    if (const Value* w = values.find(kBassRanks)) s.bassCourses = ranksFrom(*w);
    for (const TunedField& g : tunedFields())
        if (const Value* w = values.find(g.name))
            if (const Curve* k = std::get_if<Curve>(w)) curveIn(s, g) = *k;
    if (const Value* w = values.find(kReference))
        if (const auto* d = std::get_if<double>(w)) s.outputReference = *d;
    return s;
}

ReedStroke strokeFrom(const ReedPerformance& performance, const ToneJob& job)
{
    ReedStroke a;
    a.rate = static_cast<int>(job.rate);
    a.expression = 1.0;  // SK4 a: without a lane "as the note is played"
    if (job.notes.empty()) return a;
    const ChainNote& n = job.notes.front();
    a.note = n.note;
    a.holdS = static_cast<double>(n.end - n.start) / job.rate;
    // ZV10 a: the strength of the velocity level at the played key, times the expression (SK4 a); at velocity level 0
    // exactly 1; below the dynamics of the key strength 0 and the remainder as a level (BD3 a)
    const dynamics::AtLevel velocityLevel = levelAt(performance, n.note, job.velocityLevel);
    a.expression = velocityLevel.strength;
    a.level = velocityLevel.level;
    // the value at the start of the note; if the lane runs (more than one point), the core reads it over time (34j-7,
    // ZV3 a)
    const auto run = [](const Lane* s) { return s != nullptr && s->points.size() > 1; };
    if (const Lane* e = findLane(job, lane::kExpression))
    {
        // XB1 a (S296): on the velocity level in dB, below the dynamics of the key the remainder as a level; 1
        // everywhere changes no bit
        if (std::any_of(e->points.begin(), e->points.end(), [](const LanePoint& p) { return p.value != 1.0; }))
        {
            Lane ea = *e;
            for (LanePoint& p : ea.points) p.value = std::clamp(p.value, 0.0, 1.0);
            const int note = std::clamp(n.note, performance.noteMin, performance.noteMax);
            dynamics::LevelContour v = dynamics::levelContour(ea, Lane{}, job.rate, [&](double f) {
                return dynamics::atLevelWithFactor(performance.strengthPerLevel, performance.dynamicsDb, note, job.velocityLevel, f);
            });
            a.expression = v.start.strength;
            a.level = v.start.level;
            a.expressionContour = std::move(v.strength);
            a.levelContour = std::move(v.rest);
        }
    }
    if (const Lane* p = findLane(job, lane::kPitch))
    {
        a.pitchCent = laneValue(*p, n.start, 0.0);
        if (run(p)) a.pitchContour = *p;
    }
    if (const Lane* v = findLane(job, lane::kVibrato))
    {
        a.vibratoCent = laneValue(*v, n.start, 0.0);
        if (run(v)) a.vibratoContour = *v;
    }
    if (const Lane* b = findLane(job, kLaneBellows); b != nullptr && !b->points.empty())
    {
        a.bellowsContour = *b;
        // BW5 a (S271): a switch lane applies from its first point on; before it the direction without a lane (0),
        // there the jump
        if (const Frames first = b->points.front().frame; first > n.start)
            a.bellowsContour.points.insert(a.bellowsContour.points.begin(), {LanePoint{n.start, 0.0}, LanePoint{first, 0.0}});
    }
    return a;
}

ReedCore::ReedCore(ReedPerformance performance) : m_performance(std::move(performance)) {}

Frames ReedCore::tail(const ToneJob& job, Frames maximum) const
{
    if (job.notes.empty()) return std::min<Frames>(maximum, 1);
    // ZV11 a: the tuned release tail of the played key (measured at `windMin`, where it rings longest)
    const auto f = static_cast<Frames>(std::ceil(tailAt(m_performance, job.notes.front().note) * job.rate));
    return std::clamp<Frames>(f, 1, std::max<Frames>(1, maximum));
}

void ReedCore::compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const
{
    if (job.notes.empty())
    {
        tone.assign(static_cast<std::size_t>(std::max<Frames>(0, job.frames)), 0.0f);
        return;
    }
    const bool measure = innerQuantities != nullptr && std::find(innerQuantities->requested.begin(), innerQuantities->requested.end(), kInnerTip) != innerQuantities->requested.end();
    ReedMeasurement m;
    computeReedTone(m_performance, strokeFrom(m_performance, job), tone, job.frames, measure ? &m : nullptr);
    if (measure) innerQuantities->result.push_back(InnerQuantity{std::string(kInnerTip), "1/L", {m.amplitudeRel}});
}

}  // namespace lumi::core_models::reed
