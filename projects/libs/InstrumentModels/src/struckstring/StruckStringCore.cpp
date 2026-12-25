/**
 * @file StruckStringCore.cpp
 * @brief InstrumentModels, core `struckString`: table, values ↔ performance, adapter, presets (34i-3; derivation in the
 *        header of `StruckStringCore.hpp`)
 */
#include "InstrumentModels/struckstring/StruckStringCore.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <utility>

namespace lumi::core_models::struckstring
{

namespace
{

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kPickupPositions = "pickupPositions";
constexpr std::string_view kPosition = "position";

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

/// A value of the performance in the table (also a curve or the list of pickups): spec, reading, setting.
struct Field
{
    ParameterSpec spec;
    std::function<Value(const StringPerformance&)> read;
    std::function<void(StringPerformance&, const Value&)> set;
};

Field number(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from, double to,
          double StringPerformance::* field)
{
    return Field{spec(name, title, group, ValueKind::Number, unit, from, to), [field](const StringPerformance& s) { return Value{s.*field}; },
                [field](StringPerformance& s, const Value& w) {
                    if (const auto* d = std::get_if<double>(&w)) s.*field = *d;
                }};
}

Field integer(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from, double to,
              int StringPerformance::* field)
{
    return Field{spec(name, title, group, ValueKind::Integer, unit, from, to),
                [field](const StringPerformance& s) { return Value{static_cast<std::int64_t>(s.*field)}; },
                [field](StringPerformance& s, const Value& w) {
                    if (const auto* g = std::get_if<std::int64_t>(&w)) s.*field = static_cast<int>(*g);
                }};
}

Field switchControl(std::string_view name, std::string_view title, std::string_view group, bool StringPerformance::* field)
{
    return Field{spec(name, title, group, ValueKind::Switch), [field](const StringPerformance& s) { return Value{s.*field}; },
                [field](StringPerformance& s, const Value& w) {
                    if (const auto* b = std::get_if<bool>(&w)) s.*field = *b;
                }};
}

template <typename E>
Field choice(std::string_view name, std::string_view title, std::string_view group, std::vector<std::pair<std::string, E>> choices,
          E StringPerformance::* field)
{
    ParameterSpec a = spec(name, title, group, ValueKind::Choice);
    for (const auto& [n, e] : choices) a.choices.push_back(n);
    return Field{std::move(a),
                [field, choices](const StringPerformance& s) {
                    for (const auto& [n, e] : choices)
                        if (e == s.*field) return Value{n};
                    return Value{choices.front().first};
                },
                [field, choices](StringPerformance& s, const Value& w) {
                    if (const auto* t = std::get_if<std::string>(&w))
                        for (const auto& [n, e] : choices)
                            if (n == *t) s.*field = e;
                }};
}

/// A curve, the limits from `sanitizeStringPerformance`.
Field curve(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, Scale scale, double from,
           double to, Curve StringPerformance::* field)
{
    ParameterSpec a = spec(name, title, group, ValueKind::Curve, unit, from, to);
    a.scale = scale;
    return Field{std::move(a), [field](const StringPerformance& s) { return Value{s.*field}; },
                [field](StringPerformance& s, const Value& w) {
                    if (const auto* k = std::get_if<Curve>(&w)) s.*field = *k;
                }};
}

Field malletNumber(std::string_view name, std::string_view title, std::string_view unit, double from, double to, double ImpulseExciter::* field)
{
    return Field{spec(name, title, "Excitation", ValueKind::Number, unit, from, to),
                [field](const StringPerformance& s) { return Value{s.mallet.*field}; },
                [field](StringPerformance& s, const Value& w) {
                    if (const auto* d = std::get_if<double>(&w)) s.mallet.*field = *d;
                }};
}

/// All values of the table except the reference, in their order (groups like `StringPerformance`).
const std::vector<Field>& fields()
{
    using L = Scale;
    static const std::vector<Field> f = [] {
        std::vector<Field> v;
        v.push_back(integer(kNameNoteMin, "Lowest key", "Keys", "MIDI", kStringKeyRangeMin, kStringKeyRangeMax, &StringPerformance::noteMin));
        v.push_back(integer(kNameNoteMax, "Highest key", "Keys", "MIDI", kStringKeyRangeMin, kStringKeyRangeMax, &StringPerformance::noteMax));
        v.push_back(curve("stringLength", "String length", "String", "m", L::Logarithmic, 0.02, 8.0, &StringPerformance::lengthM));
        v.push_back(curve("stringDiameter", "String diameter", "String", "mm", L::Logarithmic, 0.05, 5.0, &StringPerformance::diameterMm));  // CL1 a (S183)
        v.push_back(curve("inharmonicity", "Inharmonicity", "String", "", L::Logarithmic, 1e-7, 0.1, &StringPerformance::inharmonicity));
        v.push_back(curve("decay", "Decay", "Decay", "s", L::Logarithmic, 0.01, 120.0, &StringPerformance::t60S));
        v.push_back(curve("lateDecay", "Late decay", "Decay", "s", L::Logarithmic, 0.01, 120.0, &StringPerformance::t60LateS));
        v.push_back(curve("highDecay", "High decay", "Decay", "", L::Logarithmic, 0.001, 1.0, &StringPerformance::decayHigh));
        v.push_back(curve("strings", "Strings", "Course", "", L::Linear, 1.0, 5.0, &StringPerformance::course));
        v.push_back(curve("detune", "Detune", "Course", "cent", L::Linear, 0.0, 20.0, &StringPerformance::detuneCent));
        v.push_back(curve("polarizationAngle", "Polarization angle", "Course", "deg", L::Linear, 0.0, 90.0, &StringPerformance::polarizationAngleDegrees));
        v.push_back(curve("polarizationDetune", "Polarization detune", "Course", "cent", L::Linear, 0.01, 20.0, &StringPerformance::polarizationCent));
        v.push_back(curve("horizontalRatio", "Horizontal ratio", "Course", "", L::Linear, 0.0, 1.0, &StringPerformance::horizontalRatio));
        v.push_back(number("middleBridgeSplit", "Middle bridge split", "Course", "", 0.0, 0.95, &StringPerformance::bridgeDivision));
        v.push_back(number("middleBridgeCoupling", "Middle bridge coupling", "Course", "", 0.0, 10.0, &StringPerformance::centerBridgeCoupling));
        v.push_back(switchControl("sympathetic", "Other courses resonate", "Course", &StringPerformance::sympatheticResonance));
        v.push_back(number("sympatheticCoupling", "Resonance coupling", "Course", "", 0.0, 10.0, &StringPerformance::sympatheticCoupling));
        v.push_back(choice<Excitation>("excitation", "Excitation", "Excitation", {{"mallet", Excitation::Mallet}, {"tangent", Excitation::Tangent}},
                                   &StringPerformance::excitation));
        v.push_back(curve("strikePosition", "Strike position", "Excitation", "", L::Linear, 0.0, 1.0, &StringPerformance::strikePosition));
        v.push_back(malletNumber("malletMass", "Mallet mass", "kg", 1e-4, 10.0, &ImpulseExciter::massKg));
        v.push_back(malletNumber("malletStiffness", "Mallet stiffness", "N/mm^p", 1e-6, 1e9, &ImpulseExciter::q0));
        v.push_back(malletNumber("malletExponent", "Mallet exponent", "", 1.0, 6.0, &ImpulseExciter::p));
        v.push_back(malletNumber("malletHysteresis", "Mallet hysteresis", "", 0.0, 0.999, &ImpulseExciter::eps));
        v.push_back(malletNumber("malletRelaxation", "Mallet relaxation", "s", 0.0, 1.0, &ImpulseExciter::tauS));
        v.push_back(Field{spec("malletHuntCrossley", "Hunt–Crossley contact", "Excitation", ValueKind::Switch),
                         [](const StringPerformance& s) { return Value{s.mallet.huntCrossley}; },
                         [](StringPerformance& s, const Value& w) {
                             if (const auto* b = std::get_if<bool>(&w)) s.mallet.huntCrossley = *b;
                         }});
        v.push_back(malletNumber("malletDampingHc", "Hunt–Crossley damping", "s/mm", 0.0, 1.0, &ImpulseExciter::lambdaHc));
        v.push_back(number("velocityMax", "Speed at full strength", "Excitation", "m/s", 0.01, 20.0, &StringPerformance::tempoMax));
        v.push_back(integer("oversampling", "Oversampling of the contact", "Excitation", "", 1, 256, &StringPerformance::oversampling));
        v.push_back(number("tangentTravel", "Tangent travel", "Tangent", "mm", 0.01, 10.0, &StringPerformance::tangentTravelMm));
        v.push_back(number("wholePerSpeaking", "Whole string per speaking part", "Tangent", "", 1.0, 4.0, &StringPerformance::wholePerSounding));
        v.push_back(curve("yarnDecay", "Decay under the yarn", "Tangent", "s", L::Logarithmic, 0.01, 10.0, &StringPerformance::yarnT60S));
        v.push_back(number("keyPressureLimit", "Key pressure limit", "Tangent", "cent", 0.0, 100.0, &StringPerformance::keyPressureLimitCent));
        v.push_back(switchControl("damper", "Damper", "Damper", &StringPerformance::damper));
        v.push_back(curve("damperDecay", "Damper", "Damper", "s", L::Logarithmic, 0.01, 10.0, &StringPerformance::damperT60S));
        v.push_back(curve("sliderDecay", "Damper slider", "Damper", "s", L::Logarithmic, 0.01, 10.0, &StringPerformance::sliderT60S));
        v.push_back(choice<PickupPoint>("pickup", "Pickup", "Pickups", {{"bridge", PickupPoint::Bridge}, {"magnetic", PickupPoint::Magnetic}},
                                  &StringPerformance::pickupPoint));
        {
            ParameterSpec l = spec(kPickupPositions, "Pickup positions", "Pickups", ValueKind::List);
            ParameterSpec e = spec(kPosition, "Position", "", ValueKind::Number, "x/L", 0.0, 1.0);
            e.defaultValue = 0.1;
            l.fields.push_back(std::move(e));
            l.entriesMin = 0;
            l.entriesMax = 2;
            v.push_back(Field{std::move(l),
                             [](const StringPerformance& s) {
                                 List li;
                                 for (const double x : s.pickupPositions)
                                 {
                                     Values w;
                                     w.set(std::string(kPosition), x);
                                     li.entries.push_back(std::move(w));
                                 }
                                 return Value{std::move(li)};
                             },
                             [](StringPerformance& s, const Value& w) {
                                 if (const List* li = std::get_if<List>(&w))
                                 {
                                     s.pickupPositions.clear();
                                     for (const Values& e : li->entries)
                                         if (const Value* x = e.find(kPosition))
                                             if (const auto* d = std::get_if<double>(x)) s.pickupPositions.push_back(*d);
                                 }
                             }});
        }
        v.push_back(switchControl("amplifier", "Amplifier", "Amp", &StringPerformance::amplifier));
        return v;
    }();
    return f;
}

/// Evidence level and origin of the values without a curve (table-wide; the curves carry theirs from the first preset); the
/// sources are given per preset (QM1 a, `sourcesOfString` below).
void evidence(ParameterSpec& a)
{
    const auto set = [&](EvidenceLevel b, std::string h) {
        a.evidenceLevel = b;
        a.origin = std::move(h);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax)
        set(EvidenceLevel::Open, "clavinet F1-E6, 60 keys (open); dulcimer G2-D6, cimbalom D2-E6 (IC, open)");
    else if (n == "velocityMax")
        set(EvidenceLevel::Source, "clavinet: key speed \"1 to 4 m/s\" (Gabrielli et al. 2013 p. 11); dulcimer and cimbalom 4 m/s (open)");
    else if (n == "wholePerSpeaking")
        set(EvidenceLevel::Source, "clavinet: \"the pitch decrease after release is three semitones\" (Gabrielli et al. 2013 p. 6): 2^(3/12)");
    else if (n == "amplifier")
        set(EvidenceLevel::Source, "shelves -3 dB at 130 Hz, +3 dB at 4 kHz (Gabrielli et al. 2013 p. 6), read as RBJ shelf S = 1 (open)");
    else if (n == kPickupPositions)
        set(EvidenceLevel::Open, "clavinet 0.10 and 0.30 of the speaking length (after Remaggi et al. 2012: 4 cm and 6.5-18.5 cm, report only)");
    else if (n == "keyPressureLimit")
        set(EvidenceLevel::Open, "0 until a measurement (IC K1 F-4-1 a)");
    else if (n.rfind("mallet", 0) == 0)
        set(EvidenceLevel::Open, "dulcimer: 8-12 g (Peterson 2005, report only), stiffness of the Orff mallet (Rucz & Ulveczki 2021, "
                                 "transferred); cimbalom: felt after Stulov at MIDI 40 (transferred); clavinet without mallet");
    else if (n == "middleBridgeSplit")
        set(EvidenceLevel::Open, "dulcimer and cimbalom 3 : 2 (Peterson 1994, report only)");
    else
        set(EvidenceLevel::Open, "IC SaitenVorgaben.cpp for each instrument (switch, choice or setting; open)");
}

/// QM1 a: the sources of a value without a curve in a preset, otherwise our own default.
std::vector<std::string> sourcesIn(const Preset& v, std::string_view name)
{
    for (const auto& [n, q] : v.sources)
        if (n == name) return q;
    return {"lumiviz"};
}

/// QM1 a: the sources of the values without a curve per instrument after `Defaults.cpp` (the curves are set by
/// `withSources` there).
/// - Clavinet: key velocity, three semitones after the release and amplifier after Gabrielli et al. 2013; the
///   placements of the pickups after Remaggi et al. 2012 (report only).
/// - Hammered dulcimer: mass of the mallet after Peterson 2005, stiffness and exponent from the Orff mallet after Rucz
///   & Ulveczki 2021.
/// - Cimbalom: the felt after Stulov & Kartofelev 2009 (transferred at MIDI 40), the mass after Peterson 2005.
SourcesPerValue sourcesOfString(std::string_view name)
{
    SourcesPerValue q;
    const auto add = [&](std::string_view value, std::vector<std::string> sourceKeys) { q.emplace_back(std::string(value), std::move(sourceKeys)); };
    if (name == "clavinet_modal")
    {
        for (const std::string_view w : {"velocityMax", "wholePerSpeaking", "amplifier"}) add(w, {"gabrielli2013"});
        add(kPickupPositions, {"remaggi2012"});
    }
    else if (name == "hammered_dulcimer")
    {
        add("malletMass", {"peterson2005"});
        add("malletStiffness", {"rucz2021"});
        add("malletExponent", {"rucz2021"});
    }
    else if (name == "cimbalom")
    {
        add("malletMass", {"peterson2005"});
        for (const std::string_view w : {"malletExponent", "malletRelaxation"}) add(w, {"stulov2009"});
        for (const std::string_view w : {"malletStiffness", "malletHysteresis"}) add(w, {"kartofelev2014"});  // HS-3 a
    }
    return q;
}

ParameterTable buildTable(const Preset& templateValue)
{
    const StringPerformance& defaultValue = templateValue.performance;
    ParameterTable t;
    t.core = std::string(kCoreName);
    t.title = "Struck string";
    t.algorithmVersion = 2;  // S183 (CL1 a): diameter instead of mass, the magnetic pickup weighted with d²
    t.noteMin = kStringKeyRangeMin;
    t.noteMax = kStringKeyRangeMax;
    t.groups = {"Keys", "String", "Decay", "Course", "Excitation", "Tangent", "Damper", "Pickups", "Amp", "Output"};
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    for (const Field& f : fields())
    {
        ParameterSpec a = f.spec;
        a.defaultValue = f.read(defaultValue);
        if (a.kind == ValueKind::Curve)
        {
            const Curve& k = std::get<Curve>(a.defaultValue);
            a.evidenceLevel = k.evidenceLevel;
            a.origin = k.origin;
            a.sources = k.sources;
        }
        else
        {
            evidence(a);
            a.sources = sourcesIn(templateValue, a.name);
        }
        a.definesSound = a.name != kNameNoteMin && a.name != kNameNoteMax;
        t.values.push_back(std::move(a));
    }
    ParameterSpec reference = spec(kReference, "Output reference", "Output", ValueKind::Number, "", 1e-12, 1e12);
    reference.defaultValue = 1.0;
    reference.evidenceLevel = EvidenceLevel::Calculation;
    reference.origin = "normiere: peak 0.5 at the middle key of the instrument, level 0 (IK2-10 a)";
    reference.definesSound = false;
    t.values.push_back(std::move(reference));
    t.referenceValue = std::string(kReference);
    t.referenceRounds = 1;
    return t;
}

double laneAtStart(const ToneJob& job, std::string_view name, Frames start, double without)
{
    const Lane* s = findLane(job, name);
    return s != nullptr ? laneValue(*s, start, without) : without;
}

}  // namespace

const std::vector<Preset>& templates()
{
    static const std::vector<Preset> v = [] {
        std::vector<Preset> l = {
            {"clavinet_modal", "Clavinet modal", buildDefaultClavinet(), true, {}},  // KL2 a: next to `clavinet` until the
                                                                                     // listening tests
            {"hammered_dulcimer", "Hammered dulcimer", buildDefaultDulcimer(), false, {}},  // not `dulcimer` (the LumiViz instrument)
            {"cimbalom", "Cimbalom", buildDefaultCimbalom(), false, {}},
        };
        for (Preset& x : l) x.sources = sourcesOfString(x.name);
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
        t.info.lanes = {std::string(kLaneSlider), std::string(kLaneKeyPressure), std::string(kLanePickup)};
        t.info.innerQuantities = {"contact", "release"};
        t.info.preparationExpensive = false;
        t.info.bodyOnLayer = false;
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> { return std::make_shared<const StringCore>(performanceFrom(w)); };
        return t;
    }();
    return type;
}

Values valuesFrom(const StringPerformance& performance)
{
    Values w;
    for (const Field& f : fields()) w.fields.emplace_back(f.spec.name, f.read(performance));
    w.fields.emplace_back(std::string(kReference), performance.outputReference);
    return w;
}

StringPerformance performanceFrom(const Values& values)
{
    StringPerformance s;
    for (const Field& f : fields())
        if (const Value* w = values.find(f.spec.name)) f.set(s, *w);
    if (const Value* w = values.find(kReference))
        if (const auto* d = std::get_if<double>(w)) s.outputReference = *d;
    // the rule L11 and the limits of the numbers that the table does not know (like IC)
    sanitizeStringPerformance(s, s);
    return s;
}

PickupSelection pickupSelectionFrom(double value)
{
    const int i = std::clamp(static_cast<int>(std::lround(value)), 0, 3);
    constexpr PickupSelection kChoices[4] = {PickupSelection::Both, PickupSelection::Bridge, PickupSelection::Middle, PickupSelection::OutOfPhase};
    return kChoices[i];
}

StringStroke strokeFrom(const StringPerformance& performance, const ToneJob& job)
{
    (void)performance;
    StringStroke a;
    a.rate = static_cast<int>(job.rate);
    a.velocityLevel = job.velocityLevel;
    if (job.notes.empty()) return a;
    const ChainNote& n = job.notes.front();
    a.note = n.note;
    a.hz = n.hz;
    a.hold = n.end - n.start;
    a.damped = true;  // sustain is part of the planning (the note holds longer)
    a.slider = laneAtStart(job, kLaneSlider, n.start, 0.0);
    a.keyPressureCent = laneAtStart(job, kLaneKeyPressure, n.start, 0.0);
    a.pickupSelection = pickupSelectionFrom(laneAtStart(job, kLanePickup, n.start, 0.0));
    a.sympatheticResonance = false;  // only per clip (calculation path clip, 31e/34k)
    return a;
}

StringCore::StringCore(StringPerformance performance) : m_performance(std::move(performance)) {}

Frames StringCore::tail(const ToneJob& job, Frames maximum) const
{
    if (job.notes.empty()) return std::min<Frames>(maximum, 1);
    const StringStroke a = strokeFrom(m_performance, job);
    return std::clamp<Frames>(stringTail(m_performance, a, maximum), 1, std::max<Frames>(1, maximum));
}

void StringCore::compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const
{
    if (job.notes.empty())
    {
        tone.assign(static_cast<std::size_t>(std::max<Frames>(0, job.frames)), 0.0f);
        return;
    }
    const auto wanted = [&](std::string_view name) {
        return innerQuantities != nullptr && std::find(innerQuantities->requested.begin(), innerQuantities->requested.end(), name) != innerQuantities->requested.end();
    };
    const bool measure = wanted("contact") || wanted("release");
    StringMeasurement measurement;
    computeStringTone(m_performance, strokeFrom(m_performance, job), tone, job.frames, measure ? &measurement : nullptr);
    if (wanted("contact")) innerQuantities->result.push_back(InnerQuantity{"contact", "s, N", {measurement.contactS, measurement.forcePeakN}});
    if (wanted("release")) innerQuantities->result.push_back(InnerQuantity{"release", "Hz", {measurement.hzAfterRelease}});
}

}  // namespace lumi::core_models::struckstring
