/**
 * @file DrumCore.cpp
 * @brief InstrumentModels, core `membrane`: table, values ↔ performance, adapter, presets (34h-3; derivation in the
 *        header of `DrumCore.hpp`)
 */
#include "InstrumentModels/drum/DrumCore.hpp"

#include "InstrumentCore/Strike.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <utility>

namespace lumi::core_models::drum
{

namespace
{

constexpr int kKeyRangeMin = 21;   // A0
constexpr int kKeyRangeMax = 108;  // C8

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kMembranes = "heads";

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

/// A value of the performance (or of a membrane) in the table: spec, reading, setting.
template <typename S>
struct Field
{
    ParameterSpec spec;
    std::function<Value(const S&)> read;
    std::function<void(S&, const Value&)> set;
};

template <typename S, typename T>
Field<S> numberOf(ParameterSpec a, T S::* field)
{
    return Field<S>{std::move(a), [field](const S& s) { return Value{static_cast<double>(s.*field)}; },
                   [field](S& s, const Value& w) {
                       if (const auto* d = std::get_if<double>(&w)) s.*field = *d;
                   }};
}

template <typename S>
Field<S> number(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from, double to,
             double S::* field)
{
    return numberOf(spec(name, title, group, ValueKind::Number, unit, from, to), field);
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

Field<DrumPerformance> malletNumber(std::string_view name, std::string_view title, std::string_view unit, double from, double to,
                                 double ImpulseExciter::* field)
{
    return Field<DrumPerformance>{spec(name, title, "Stroke", ValueKind::Number, unit, from, to),
                              [field](const DrumPerformance& s) { return Value{s.mallet.*field}; },
                              [field](DrumPerformance& s, const Value& w) {
                                  if (const auto* d = std::get_if<double>(&w)) s.mallet.*field = *d;
                              }};
}

/// A membrane with its padding (an entry of the list `heads`).
struct MembraneWithPadding
{
    Fell fell;
    Padding padding;
};

/// The fields of an entry of the list `heads`.
const std::vector<Field<MembraneWithPadding>>& membraneFields()
{
    static const std::vector<Field<MembraneWithPadding>> f = [] {
        std::vector<Field<MembraneWithPadding>> v;
        const auto fz = [](std::string_view name, std::string_view title, std::string_view unit, double from, double to, double Fell::* field) {
            return Field<MembraneWithPadding>{spec(name, title, "", ValueKind::Number, unit, from, to),
                                      [field](const MembraneWithPadding& s) { return Value{s.fell.*field}; },
                                      [field](MembraneWithPadding& s, const Value& w) {
                                          if (const auto* d = std::get_if<double>(&w)) s.fell.*field = *d;
                                      }};
        };
        const auto bz = [](std::string_view name, std::string_view title, double from, double to, double Padding::* field) {
            return Field<MembraneWithPadding>{spec(name, title, "", ValueKind::Number, "", from, to),
                                      [field](const MembraneWithPadding& s) { return Value{s.padding.*field}; },
                                      [field](MembraneWithPadding& s, const Value& w) {
                                          if (const auto* d = std::get_if<double>(&w)) s.padding.*field = *d;
                                      }};
        };
        v.push_back(fz("radius", "Radius", "m", 0.01, 1.0, &Fell::radiusM));
        v.push_back(fz("tension", "Tension", "N/m", 10.0, 20000.0, &Fell::tensionNm));
        v.push_back(fz("density", "Area density", "kg/m²", 0.01, 5.0, &Fell::densityKgM2));
        v.push_back(fz("damping1", "Damping d1", "kg/(m²·s)", 0.0, 100.0, &Fell::d1));
        v.push_back(fz("damping3", "Damping d3", "kg/s", 0.0, 0.1, &Fell::d3));
        v.push_back(Field<MembraneWithPadding>{spec("radiating", "Radiates", "", ValueKind::Switch),
                                       [](const MembraneWithPadding& s) { return Value{s.fell.radiation}; },
                                       [](MembraneWithPadding& s, const Value& w) {
                                           if (const auto* b = std::get_if<bool>(&w)) s.fell.radiation = *b;
                                       }});
        v.push_back(fz("innerAir", "Air mass inside", "", 0.0, 2.0, &Fell::innerAir));
        v.push_back(Field<MembraneWithPadding>{spec("inlay", "Inlay", "", ValueKind::Switch), [](const MembraneWithPadding& s) { return Value{s.padding.on}; },
                                       [](MembraneWithPadding& s, const Value& w) {
                                           if (const auto* b = std::get_if<bool>(&w)) s.padding.on = *b;
                                       }});
        v.push_back(bz("inlaySigma", "Inlay sigma", 1.0, 10.0, &Padding::sigma));
        v.push_back(bz("inlayEdge", "Inlay edge", 0.0, 1.0, &Padding::edge));
        v.push_back(bz("inlayWidth", "Inlay width", 0.001, 1.0, &Padding::width));
        return v;
    }();
    return f;
}

/// The fields of the performance except the list of membranes, in the order of the table.
const std::vector<Field<DrumPerformance>>& fields()
{
    static const std::vector<Field<DrumPerformance>> f = [] {
        std::vector<Field<DrumPerformance>> v;
        v.push_back(integer<DrumPerformance>(kNameNoteMin, "Lowest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &DrumPerformance::note));
        v.push_back(integer<DrumPerformance>(kNameNoteMax, "Highest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &DrumPerformance::noteMax));
        v.push_back(switchControl<DrumPerformance>("tunable", "Tuned by the key", "Keys", &DrumPerformance::tunable));
        v.push_back(number<DrumPerformance>("modesUpTo", "Modes up to", "Heads", "Hz", 100.0, 20000.0, &DrumPerformance::toHz));
        v.push_back(Field<DrumPerformance>{spec("shellVolume", "Shell volume", "Shell", ValueKind::Number, "m³", 0.0, 1.0),
                                       [](const DrumPerformance& s) { return Value{s.kettle.volumeM3}; },
                                       [](DrumPerformance& s, const Value& w) {
                                           if (const auto* d = std::get_if<double>(&w)) s.kettle.volumeM3 = *d;
                                       }});
        v.push_back(number<DrumPerformance>("strikePosition", "Strike position", "Stroke", "r/a", 0.0, 1.0, &DrumPerformance::strikePositionRel));
        v.push_back(malletNumber("malletMass", "Mallet mass", "kg", 1e-4, 10.0, &ImpulseExciter::massKg));
        v.push_back(malletNumber("malletStiffness", "Mallet stiffness", "N/mm^p", 1e-6, 1e9, &ImpulseExciter::q0));
        v.push_back(malletNumber("malletExponent", "Mallet exponent", "", 1.0, 6.0, &ImpulseExciter::p));
        v.push_back(malletNumber("malletHysteresis", "Mallet hysteresis", "", 0.0, 0.999, &ImpulseExciter::eps));
        v.push_back(malletNumber("malletRelaxation", "Mallet relaxation", "s", 0.0, 1.0, &ImpulseExciter::tauS));
        v.push_back(Field<DrumPerformance>{spec("malletHuntCrossley", "Hunt–Crossley contact", "Stroke", ValueKind::Switch),
                                       [](const DrumPerformance& s) { return Value{s.mallet.huntCrossley}; },
                                       [](DrumPerformance& s, const Value& w) {
                                           if (const auto* b = std::get_if<bool>(&w)) s.mallet.huntCrossley = *b;
                                       }});
        v.push_back(malletNumber("malletDampingHc", "Hunt–Crossley damping", "s/mm", 0.0, 1.0, &ImpulseExciter::lambdaHc));
        v.push_back(number<DrumPerformance>("velocityMax", "Speed at full strength", "Stroke", "m/s", 0.01, 20.0, &DrumPerformance::tempoFf));
        v.push_back(number<DrumPerformance>("glideStiffness", "Head stiffness E·h", "Glide", "N/m", 0.0, 1e7, &DrumPerformance::youngH));
        v.push_back(number<DrumPerformance>("poisson", "Poisson ratio", "Glide", "", 0.0, 0.49, &DrumPerformance::nu));
        v.push_back(switchControl<DrumPerformance>("snares", "Snares", "Snares", &DrumPerformance::snares));
        v.push_back(number<DrumPerformance>("snaresLevel", "Snares level", "Snares", "", 0.0, 10.0, &DrumPerformance::snaresLevel));
        v.push_back(number<DrumPerformance>("highLevel", "High part level", "Noise", "per 100 N", 0.0, 10.0, &DrumPerformance::highLevel));
        v.push_back(number<DrumPerformance>("clickLevel", "Rim click level", "Noise", "", 0.0, 10.0, &DrumPerformance::clickLevel));
        v.push_back(number<DrumPerformance>("rollRate", "Roll strokes per second", "Roll", "1/s", 1.0, 50.0, &DrumPerformance::rollHz));
        v.push_back(integer<DrumPerformance>("bounces", "Bounces per stroke", "Roll", "", 1, 16, &DrumPerformance::bounces));
        return v;
    }();
    return f;
}

/// Evidence level and origin of the defaults (table-wide, the text names all instruments); the sources are given per preset
/// (QM1 a, `sourcesOfDrum` below), the table carries those of the first preset.
void evidence(ParameterSpec& a)
{
    const auto set = [&](EvidenceLevel b, std::string h) {
        a.evidenceLevel = b;
        a.origin = std::move(h);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax)
        set(EvidenceLevel::Open, "the key of the role in a General MIDI kit (low tom 45, bass drum 36, snare 38); timpani 25 inch C3–G3 (open)");
    else if (n == "tunable")
        set(EvidenceLevel::Open, "timpani: the key sets the tension, mode (1,1) on the key (IC F-5 a); air load not solved again (open)");
    else if (n == kMembranes)
        set(EvidenceLevel::Open,
              "tom R 0.165 m, T 2000/1800 N/m, d1 1.25, d3 5e-4 (Avanzini & Marogna 2010 p. 898 — report only); timpani a 0.32 m, "
              "T 5360 N/m, 0.262 kg/m² (Packer 1993 — numbers only, report); snare 3325 N/m, 0.26 kg/m² (Bilbao, Torin & Chatziioannou — "
              "report only); tabla inlay (Sathej & Adhikari 2008 — report only, the reading of sigma squared open); sizes otherwise from "
              "retailers, tensions open");
    else if (n == "modesUpTo")
        set(EvidenceLevel::Calculation, "the modes up to this frequency per instrument (IC Vorgaben.cpp), above it the statistical part");
    else if (n == "shellVolume")
        set(EvidenceLevel::Open, "pi·R²·depth (depths open); timpani as half ellipsoid with L/a = 1.2 (Packer 1993 p. 48 — numbers only); "
                                 "conga and bongo open (0)");
    else if (n == "strikePosition")
        set(EvidenceLevel::Open, "timpani a quarter of the radius from the rim (report only); otherwise open");
    else if (n.rfind("mallet", 0) == 0)
        set(EvidenceLevel::Open,
              "timpani mallet 0.028 kg, K = 1.6e8, alpha 2.54 (Bilbao, Torin & Chatziioannou — report only); the stick of tom and snare "
              "set at the contact time 5–8 ms mf (Dahl 2011) and 3–6 ms (Wagner 2006); felt, finger, hand open");
    else if (n == "velocityMax")
        set(EvidenceLevel::Open, "ff speed: stick 8 m/s (Dahl 2011: an accent about twice the speed), timpani 5 m/s (Torin et al. — report only)");
    else if (n == "glideStiffness" || n == "poisson")
        set(EvidenceLevel::Open, "pitch glide after Marogna, Avanzini & Bank 2010 eq. 20 (source); E 3.5 GPa, h 0.2 mm, nu 0.2 "
                                 "(Avanzini & Marogna 2010 p. 898 — report only)");
    else if (n == "bounces")
        set(EvidenceLevel::Open, "1 (snare buzz 4–9 after Miura 2023 — report only, not used)");
    else
        set(EvidenceLevel::Open, "IC Vorgaben.cpp (switch or setting; open)");
}

/// QM1 a: the sources of a value without a curve in a preset, otherwise our own default.
std::vector<std::string> sourcesIn(const Preset& v, std::string_view name)
{
    for (const auto& [n, q] : v.sources)
        if (n == name) return q;
    return {"lumiviz"};
}

/// QM1 a (S180): the sources per drum after `Defaults.cpp` and `Drum.hpp`/`Membrane.hpp` — only what supports the
/// values of this instrument (per drum 2–5 of the 9 sources); everything else is our own default.
/// - Membranes: d1, d3 and (without a spec of their own) σ 0.27 after Avanzini & Marogna for all; timpani Packer, snare
///   Bilbao et al., tabla the padding after Sathej & Adhikari.
/// - Glide (E·h, ν): Marogna et al. eq. 20 with the numbers of Avanzini & Marogna, for all (the default of the structure).
/// - Stick (tom, snare): set to the contact time after Dahl and Wagner; the timpani mallet after Bilbao et al.
/// - Velocity ff: stick 8 m/s after Dahl (tom, snare), timpani 5 m/s after Torin et al.
/// - Kettle: the timpani after Packer (L/a = 1.2).
SourcesPerValue sourcesOfDrum(std::string_view name)
{
    const std::vector<std::string> glide = {"marogna2010", "avanzini2010"};
    const std::vector<std::string> stock = {"dahl2011", "wagner2006"};
    SourcesPerValue q = {{"glideStiffness", glide}, {"poisson", glide}};
    const auto add = [&](std::string_view value, std::vector<std::string> key) { q.emplace_back(std::string(value), std::move(key)); };
    const auto mallet = [&](const std::vector<std::string>& key) {
        for (const std::string_view w : {"malletMass", "malletStiffness", "malletExponent"}) add(w, key);
    };
    if (name == "low_tom")
    {
        add(kMembranes, {"avanzini2010"});
        mallet(stock);
        add("velocityMax", {"dahl2011"});
    }
    else if (name == "timpani")
    {
        add(kMembranes, {"packer1993", "avanzini2010"});
        add("shellVolume", {"packer1993"});
        mallet({"bilbao2014"});
        add("velocityMax", {"torin2014"});
    }
    else if (name == "snare_drum")
    {
        add(kMembranes, {"bilbao2014", "avanzini2010"});
        mallet(stock);
        add("velocityMax", {"dahl2011"});
    }
    else if (name == "tabla")
        add(kMembranes, {"sathej2008", "avanzini2010"});
    else  // bass_drum, conga, bongo: membranes with d1, d3 (bass drum also σ) after Avanzini & Marogna
        add(kMembranes, {"avanzini2010"});
    return q;
}

ParameterTable buildTable(const Preset& templateValue)
{
    const DrumPerformance& defaultValue = templateValue.performance;
    ParameterTable t;
    t.core = std::string(kCoreName);
    t.title = "Membrane";
    t.algorithmVersion = 1;
    t.noteMin = kKeyRangeMin;
    t.noteMax = kKeyRangeMax;
    t.groups = {"Keys", "Heads", "Shell", "Stroke", "Glide", "Snares", "Noise", "Roll", "Output"};
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    const Values v = valuesFrom(defaultValue);
    for (const std::string& group : t.groups)
    {
        if (group == "Heads")
        {
            ParameterSpec l = spec(kMembranes, "Heads", "Heads", ValueKind::List);
            for (const Field<MembraneWithPadding>& f : membraneFields())
            {
                ParameterSpec e = f.spec;
                e.defaultValue = f.read(MembraneWithPadding{});
                l.fields.push_back(std::move(e));
            }
            l.entriesMin = 1;
            l.entriesMax = 2;
            l.defaultValue = *v.find(kMembranes);
            evidence(l);
            l.sources = sourcesIn(templateValue, l.name);
            t.values.push_back(std::move(l));
        }
        for (const Field<DrumPerformance>& f : fields())
            if (f.spec.group == group)
            {
                ParameterSpec a = f.spec;
                a.defaultValue = f.read(defaultValue);
                evidence(a);
                a.sources = sourcesIn(templateValue, a.name);
                a.definesSound = a.name != kNameNoteMin && a.name != kNameNoteMax;
                t.values.push_back(std::move(a));
            }
    }
    ParameterSpec reference = spec(kReference, "Output reference", "Output", ValueKind::Number, "", 1e-12, 1e12);
    reference.defaultValue = 1.0;
    reference.evidenceLevel = EvidenceLevel::Calculation;
    reference.origin = "normiere: peak 0.5 at the middle key of the instrument, level 0, two rounds (the noise parts follow it; IK2-10 a)";
    reference.definesSound = false;
    t.values.push_back(std::move(reference));
    t.referenceValue = std::string(kReference);
    t.referenceRounds = 2;
    return t;
}

bool isPedalDown(const ToneJob& job, std::string_view laneName, Frames start)
{
    const Lane* s = findLane(job, laneName);
    return s != nullptr && laneValue(*s, start, 0.0) >= 0.5;
}

}  // namespace

const std::vector<Preset>& templates()
{
    static const std::vector<Preset> v = [] {
        std::vector<Preset> l = {
            {"low_tom", "Low tom", buildDefaultTom(), {}},       {"timpani", "Timpani", buildDefaultTimpani(), {}},
            {"bass_drum", "Bass drum", buildDefaultBassDrum(), {}}, {"snare_drum", "Snare drum", buildDefaultSnare(), {}},
            {"tabla", "Tabla", buildDefaultTabla(), {}},          {"conga", "Conga", buildDefaultConga(), {}},
            {"bongo", "Bongo", buildDefaultBongo(), {}},
        };
        for (Preset& x : l) x.sources = sourcesOfDrum(x.name);
        return l;
    }();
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
        t.info.lanes = {std::string(kLaneStrike), std::string(kLaneRoll), std::string(kLaneWithoutSnares), std::string(lane::kPitch)};
        t.info.innerQuantities = {"contact", "glide"};
        t.info.preparationExpensive = true;  // the modes per instrument 0.05–0.3 s (S179)
        t.info.bodyOnLayer = false;
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> { return std::make_shared<const DrumCore>(performanceFrom(w)); };
        return t;
    }();
    return type;
}

Values valuesFrom(const DrumPerformance& performance)
{
    Values w;
    const auto add = [&](const std::string& group) {
        for (const Field<DrumPerformance>& f : fields())
            if (f.spec.group == group) w.fields.emplace_back(f.spec.name, f.read(performance));
    };
    add("Keys");
    List l;
    for (std::size_t i = 0; i < performance.membranes.size(); ++i)
    {
        const MembraneWithPadding fb{performance.membranes[i], i < performance.paddings.size() ? performance.paddings[i] : Padding{}};
        Values e;
        for (const Field<MembraneWithPadding>& f : membraneFields()) e.fields.emplace_back(f.spec.name, f.read(fb));
        l.entries.push_back(std::move(e));
    }
    w.fields.emplace_back(std::string(kMembranes), std::move(l));
    for (const std::string group : {"Heads", "Shell", "Stroke", "Glide", "Snares", "Noise", "Roll"}) add(group);
    w.fields.emplace_back(std::string(kReference), performance.outputReference);
    return w;
}

DrumPerformance performanceFrom(const Values& values)
{
    DrumPerformance s;
    for (const Field<DrumPerformance>& f : fields())
        if (const Value* w = values.find(f.spec.name)) f.set(s, *w);
    if (const Value* w = values.find(kMembranes))
        if (const List* l = std::get_if<List>(w))
        {
            s.membranes.clear();
            s.paddings.clear();
            for (const Values& e : l->entries)
            {
                MembraneWithPadding fb;
                for (const Field<MembraneWithPadding>& f : membraneFields())
                    if (const Value* x = e.find(f.spec.name)) f.set(fb, *x);
                fb.fell.padding = paddingFunction(fb.padding);
                s.membranes.push_back(std::move(fb.fell));
                s.paddings.push_back(fb.padding);
            }
        }
    if (const Value* w = values.find(kReference))
        if (const auto* d = std::get_if<double>(w)) s.outputReference = *d;
    return s;
}

Strike strikeFrom(double value)
{
    const int i = std::clamp(static_cast<int>(std::lround(value)), 0, 5);
    constexpr Strike kStrikes[6] = {Strike::Normal, Strike::Center, Strike::Rim, Strike::Rimshot, Strike::Hoop, Strike::Damped};
    return kStrikes[i];
}

DrumStrike strokeFrom(const DrumPerformance& performance, const ToneJob& job)
{
    DrumStrike a;
    a.rate = static_cast<int>(job.rate);
    // TM1 a: the velocity follows the velocity level in dB (at level 0 exactly tempoFf, like IC with strength 1)
    a.tempo = performance.tempoFf * velocityFactor(job.velocityLevel);
    a.strength = 1.0;
    if (job.notes.empty()) return a;
    const ChainNote& n = job.notes.front();
    a.note = n.note;
    if (const Lane* s = findLane(job, kLaneStrike)) a.strike = strikeFrom(laneValue(*s, n.start, 0.0));
    if (isPedalDown(job, kLaneRoll, n.start)) a.rollS = static_cast<double>(n.end - n.start) / job.rate;
    a.withoutSnares = isPedalDown(job, kLaneWithoutSnares, n.start);
    if (const Lane* p = findLane(job, lane::kPitch); p != nullptr && !p->points.empty())
    {
        a.pitch.name = p->name;
        for (const LanePoint& x : p->points) a.pitch.points.push_back(LanePoint{x.frame - n.start, x.value});
    }
    return a;
}

DrumCore::DrumCore(DrumPerformance performance) : m_performance(std::move(performance)) { prepare(m_performance); }

Frames DrumCore::tail(const ToneJob& job, Frames maximum) const
{
    if (job.notes.empty()) return std::min<Frames>(maximum, 1);
    const DrumStrike a = strokeFrom(m_performance, job);
    const ChainNote& n = job.notes.front();
    const Frames hold = n.end - n.start;
    const Frames rest = drumTail(m_performance, a, maximum + hold) - hold;
    return std::clamp<Frames>(rest, 1, std::max<Frames>(1, maximum));
}

void DrumCore::compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const
{
    if (job.notes.empty())
    {
        tone.assign(static_cast<std::size_t>(std::max<Frames>(0, job.frames)), 0.0f);
        return;
    }
    const auto wanted = [&](std::string_view name) {
        return innerQuantities != nullptr && std::find(innerQuantities->requested.begin(), innerQuantities->requested.end(), name) != innerQuantities->requested.end();
    };
    const bool measure = wanted("contact") || wanted("glide");
    DrumMeasurement measurement;
    computeDrumTone(m_performance, strokeFrom(m_performance, job), tone, job.frames, measure ? &measurement : nullptr);
    if (wanted("contact")) innerQuantities->result.push_back(InnerQuantity{"contact", "s, N", {measurement.contactS, measurement.forcePeakN}});
    if (wanted("glide")) innerQuantities->result.push_back(InnerQuantity{"glide", "cent", {measurement.glideCent}});
}

}  // namespace lumi::core_models::drum
