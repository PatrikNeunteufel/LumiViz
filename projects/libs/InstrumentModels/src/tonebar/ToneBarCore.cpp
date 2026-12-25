/**
 * @file ToneBarCore.cpp
 * @brief InstrumentModels, core `bar`: table, values ↔ performance, adapter, presets (34g-3; derivation in the header of
 *        `ToneBarCore.hpp`)
 */
#include "InstrumentModels/tonebar/ToneBarCore.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <utility>

namespace lumi::core_models::tonebar
{

namespace
{

constexpr int kKeyRangeMin = kToneBarKeyRangeMin;  // A0
constexpr int kKeyRangeMax = kToneBarKeyRangeMax;  // C8

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kPartnerTargetDb = "partnerGainDb";
constexpr std::string_view kPartnerTargetNote = "partnerGainNote";
constexpr std::string_view kBowFrom = "bowedFrom";
constexpr std::string_view kFixedRatios = "fixedRatios";
constexpr std::string_view kRatio = "ratio";

/// A curve of the performance in the table.
struct CurveField
{
    std::string_view name, title, group, unit;
    Scale scale;
    double from, to;
    Curve ToneBarPerformance::* field;
};

/// The curves in the order of the table, the limits from IC `sanitizeToneBarPerformance` (`modell.md`); the level of
/// the partner with 1e-6 instead of 0 at the bottom (logarithmic; an instrument without an acoustic partner carries 1,
/// without effect).
const std::vector<CurveField>& curveFields()
{
    static const std::vector<CurveField> f = {
        {"fundamentalRatio", "Fundamental per note", "Bar", "", Scale::Linear, 0.05, 2.0, &ToneBarPerformance::fundamentalPerNote},
        {"ratio2", "Ratio of mode 2", "Bar", "", Scale::Linear, 1.5, 20.0, &ToneBarPerformance::ratio2},
        {"ratio3", "Ratio of mode 3", "Bar", "", Scale::Linear, 2.0, 60.0, &ToneBarPerformance::ratio3},
        {"t60", "Decay T60 of mode 1", "Bar", "s", Scale::Logarithmic, 0.01, 200.0, &ToneBarPerformance::t60S},
        {"dampingExponent", "Damping exponent", "Bar", "", Scale::Linear, 0.0, 3.0, &ToneBarPerformance::dampingExponent},
        {"mass", "Mass of the bar", "Bar", "kg", Scale::Logarithmic, 1e-4, 10.0, &ToneBarPerformance::massKg},
        {"torsionRatio", "Ratio of torsion 1", "Bar", "", Scale::Linear, 0.0, 20.0, &ToneBarPerformance::torsionRatio},
        {"torsionT60", "Decay T60 of torsion", "Bar", "s", Scale::Logarithmic, 0.01, 200.0, &ToneBarPerformance::torsionT60S},
        {"radiationExponent", "Radiation exponent", "Bar", "", Scale::Linear, -2.0, 2.0, &ToneBarPerformance::radiationExponent},
        {"partnerRatio", "Partner ratio", "Partner", "", Scale::Linear, 0.8, 1.25, &ToneBarPerformance::partnerRatio},
        {"partnerDamping", "Partner damping ratio", "Partner", "", Scale::Logarithmic, 1e-5, 0.2, &ToneBarPerformance::partnerXi},
        {"couplingPerCritical", "Coupling per critical", "Partner", "", Scale::Linear, 0.0, 10.0, &ToneBarPerformance::couplingPerCritical},
        {"strikePosition", "Strike position", "Mallet", "x/L", Scale::Linear, 0.0, 1.0, &ToneBarPerformance::strikePosition},
        {"offAxis", "Off the axis", "Mallet", "e/b", Scale::Linear, -0.5, 0.5, &ToneBarPerformance::transverseOffset},
        {"damperT60", "Decay T60 under the damper", "Damper", "s", Scale::Logarithmic, 0.01, 10.0, &ToneBarPerformance::damperT60S},
        {"pickupPosition", "Pickup position", "Pickup", "x/L", Scale::Linear, 0.0, 1.0, &ToneBarPerformance::pickupPosition},
    };
    return f;
}

/// A number, integer, switch or selection of the performance in the table.
struct Field
{
    ParameterSpec spec;
    std::function<Value(const ToneBarPerformance&)> read;
    std::function<void(ToneBarPerformance&, const Value&)> set;
};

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

Field number(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from, double to,
          double ToneBarPerformance::* field)
{
    return Field{spec(name, title, group, ValueKind::Number, unit, from, to), [field](const ToneBarPerformance& s) { return Value{s.*field}; },
                [field](ToneBarPerformance& s, const Value& w) {
                    if (const auto* d = std::get_if<double>(&w)) s.*field = *d;
                }};
}

Field malletNumber(std::string_view name, std::string_view title, std::string_view unit, double from, double to, double ImpulseExciter::* field)
{
    return Field{spec(name, title, "Mallet", ValueKind::Number, unit, from, to), [field](const ToneBarPerformance& s) { return Value{s.mallet.*field}; },
                [field](ToneBarPerformance& s, const Value& w) {
                    if (const auto* d = std::get_if<double>(&w)) s.mallet.*field = *d;
                }};
}

Field integer(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from, double to,
              int ToneBarPerformance::* field)
{
    return Field{spec(name, title, group, ValueKind::Integer, unit, from, to),
                [field](const ToneBarPerformance& s) { return Value{static_cast<std::int64_t>(s.*field)}; },
                [field](ToneBarPerformance& s, const Value& w) {
                    if (const auto* g = std::get_if<std::int64_t>(&w)) s.*field = static_cast<int>(*g);
                }};
}

Field switchControl(std::string_view name, std::string_view title, std::string_view group, bool ToneBarPerformance::* field)
{
    return Field{spec(name, title, group, ValueKind::Switch), [field](const ToneBarPerformance& s) { return Value{s.*field}; },
                [field](ToneBarPerformance& s, const Value& w) {
                    if (const auto* b = std::get_if<bool>(&w)) s.*field = *b;
                }};
}

template <typename E>
Field choice(std::string_view name, std::string_view title, std::string_view group, std::vector<std::pair<std::string, E>> choices, E ToneBarPerformance::* field)
{
    ParameterSpec a = spec(name, title, group, ValueKind::Choice);
    for (const auto& [n, e] : choices) a.choices.push_back(n);
    return Field{std::move(a),
                [field, choices](const ToneBarPerformance& s) {
                    for (const auto& [n, e] : choices)
                        if (e == s.*field) return Value{n};
                    return Value{choices.front().first};
                },
                [field, choices](ToneBarPerformance& s, const Value& w) {
                    if (const auto* t = std::get_if<std::string>(&w))
                        for (const auto& [n, e] : choices)
                            if (n == *t) s.*field = e;
                }};
}

/// The fields except the curves, each with its group — the table arranges them by group together with the curves.
const std::vector<Field>& fields()
{
    static const std::vector<Field> f = [] {
        std::vector<Field> v;
        v.push_back(integer(kNameNoteMin, "Lowest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &ToneBarPerformance::noteMin));
        v.push_back(integer(kNameNoteMax, "Highest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &ToneBarPerformance::noteMax));
        v.push_back(switchControl("cantilever", "Clamped at one end", "Bar", &ToneBarPerformance::cantilever));
        v.push_back(number("quadraticCoupling", "Quadratic coupling", "Bar", "", 0.0, 10.0, &ToneBarPerformance::quadraticCoupling));
        v.push_back(choice<PartnerKind>("partner", "Partner", "Partner",
                                     {{"none", PartnerKind::None}, {"closedTube", PartnerKind::TubeClosed}, {"singleMode", PartnerKind::SingleMode}},
                                     &ToneBarPerformance::partner));
        v.push_back(number(kPartnerTargetDb, "Partner gain target", "Partner", "dB", 0.0, 40.0, &ToneBarPerformance::partnerTargetDb));
        v.push_back(integer(kPartnerTargetNote, "Partner gain at key", "Partner", "MIDI", kKeyRangeMin, kKeyRangeMax, &ToneBarPerformance::partnerTargetNote));
        v.push_back(choice<Excitation>("excitation", "Excitation", "Mallet", {{"strike", Excitation::Impulse}, {"pluck", Excitation::Pluck}}, &ToneBarPerformance::excitation));
        v.push_back(malletNumber("malletMass", "Mallet mass", "kg", 1e-4, 10.0, &ImpulseExciter::massKg));
        v.push_back(malletNumber("malletStiffness", "Mallet stiffness", "N/mm^p", 1e-3, 1e9, &ImpulseExciter::q0));
        v.push_back(malletNumber("malletExponent", "Mallet exponent", "", 1.0, 6.0, &ImpulseExciter::p));
        v.push_back(malletNumber("malletHysteresis", "Mallet hysteresis", "", 0.0, 0.999, &ImpulseExciter::eps));
        v.push_back(malletNumber("malletRelaxation", "Mallet relaxation", "s", 0.0, 1.0, &ImpulseExciter::tauS));
        v.push_back(Field{spec("malletHuntCrossley", "Hunt–Crossley contact", "Mallet", ValueKind::Switch),
                         [](const ToneBarPerformance& s) { return Value{s.mallet.huntCrossley}; },
                         [](ToneBarPerformance& s, const Value& w) {
                             if (const auto* b = std::get_if<bool>(&w)) s.mallet.huntCrossley = *b;
                         }});
        v.push_back(malletNumber("malletDampingHc", "Hunt–Crossley damping", "s/mm", 0.0, 1.0, &ImpulseExciter::lambdaHc));
        v.push_back(number("velocityMax", "Speed at full strength", "Mallet", "m/s", 0.01, 20.0, &ToneBarPerformance::tempoMax));
        v.push_back(number("pluckForce", "Pluck force at full strength", "Mallet", "N", 1e-3, 100.0, &ToneBarPerformance::pluckForceN));  // KA1 a (S183)
        v.push_back(integer("oversampling", "Oversampling of the contact", "Mallet", "", 1, 256, &ToneBarPerformance::oversampling));
        v.push_back(choice<DamperKind>("damper", "Damper", "Damper",
                                      {{"none", DamperKind::None}, {"bar", DamperKind::Bar}, {"single", DamperKind::Single}},
                                      &ToneBarPerformance::damper));
        v.push_back(switchControl("motor", "Motor", "Motor", &ToneBarPerformance::motor));
        v.push_back(number("closedOpening", "Opening when closed", "Motor", "", 0.0, 1.0, &ToneBarPerformance::residualOpening));
        v.push_back(number("spinUp", "Spin-up time", "Motor", "s", 0.01, 10.0, &ToneBarPerformance::runUpS));
        v.push_back(choice<PickupPoint>("pickup", "Pickup", "Pickup",
                                  {{"acoustic", PickupPoint::Acoustic},
                                   {"magnetic", PickupPoint::Magnetic},
                                   {"electrostatic", PickupPoint::Electrostatic},
                                   {"slot", PickupPoint::Slot},    // WU1 a (S183): the Wurlitzer
                                   {"bridge", PickupPoint::Bridge}},    // KA1 a (S183): die Kalimba
                                  &ToneBarPerformance::pickupPoint));
        v.push_back(number("pickupDistance", "Pickup distance", "Pickup", "m", 1e-5, 0.1, &ToneBarPerformance::pickupDistanceM));
        v.push_back(number("pickupOffset", "Pickup offset", "Pickup", "m", -0.1, 0.1, &ToneBarPerformance::pickupOffsetM));
        v.push_back(switchControl("bow", "Bowed", "Bow", &ToneBarPerformance::bow));
        v.push_back(integer(kBowFrom, "Bowed from key", "Bow", "MIDI", kKeyRangeMin, kKeyRangeMax + 1, &ToneBarPerformance::bowFrom));
        v.push_back(number("bowPosition", "Bow position", "Bow", "x/L", 0.0, 1.0, &ToneBarPerformance::bowPosition));
        v.push_back(number("bowStaticFriction", "Static friction", "Bow", "", 0.0, 5.0, &ToneBarPerformance::bowMuS));
        v.push_back(number("bowVelocityPp", "Bow speed pp", "Bow", "m/s", 1e-3, 5.0, &ToneBarPerformance::bowVbPp));
        v.push_back(number("bowVelocityFf", "Bow speed ff", "Bow", "m/s", 1e-3, 5.0, &ToneBarPerformance::bowVbFf));
        v.push_back(number("bowAttack", "Bow attack", "Bow", "s", 1e-3, 1.0, &ToneBarPerformance::bowAttackS));
        return v;
    }();
    return f;
}

ParameterSpec tunedSpec(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from,
                                double to)
{
    ParameterSpec a = spec(name, title, group, ValueKind::Curve, unit, from, to);
    a.scale = Scale::Logarithmic;
    a.defaultValue = Curve{};
    a.tuned = true;
    a.evidenceLevel = EvidenceLevel::Calculation;
    return a;
}

/// Evidence level and origin of the numbers (of the default of the table, the marimba; the text also names the other
/// instruments); the sources are given per preset (QM1 a, `sourcesOfToneBar` below), the table carries those of the
/// first preset.
void evidence(ParameterSpec& a)
{
    const auto set = [&](EvidenceLevel b, std::string h) {
        a.evidenceLevel = b;
        a.origin = std::move(h);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax)
        set(EvidenceLevel::Source, "the range of each instrument as in IC Vorgaben.cpp (Iowa MIS, CCRMA, Freesound pages — report only; facts, no data used)");
    else if (n == kPartnerTargetDb)
        set(EvidenceLevel::Source, "\"by as much as 15 dB\" (Rucz & Ulveczki 2021 p. 7, xylophone); celesta: transferred (open)");
    else if (n == kPartnerTargetNote)
        set(EvidenceLevel::Calculation, "the key the target holds at: F4 as in Rucz (tube instruments), C6 for the celesta box (IC)");
    else if (n.rfind("mallet", 0) == 0)
        set(EvidenceLevel::Source, "default (marimba): mallet 25 g, K = 5e7 N/m^1.5, Hertz p = 1.5 (Rucz & Ulveczki 2021 Tab. 1 p. 5); "
                                  "celesta: Stulov 2009 eq. 9; tine piano: Hunt–Crossley after Soenderbo 2024 Tab. 3.2; reed piano: small hard "
                                  "maple-and-felt hammer, Hunt–Crossley 3 g, p 1.5, 300 N/mm^1.5 (estimate, S183 WU2 a, open until M8)");
    else if (n == "pluckForce")
        set(EvidenceLevel::Open, "kalimba: 3 N at full strength, the thumb's force (open; S183 KA1 a) — the displacement follows from the "
                                 "tine's stiffness, so the force at the mount is even over the range");
    else if (n == "pickupDistance" || n == "pickupOffset")
        set(EvidenceLevel::Open, "tine piano: 1 mm after Falaize & Helie 2015 (report only), offset 0.5 mm voicing (open); reed piano slot: "
                                 "bell width 1 mm (plate thickness, open) and working point 0.5 mm — the 200/200A service manual voices loud "
                                 "notes by bending the pickup end 1/32-1/16 in (S183 WU1 a)");
    else if (n == kBowFrom)
        set(EvidenceLevel::Calculation, "IC test of the upper register from E-flat 4 (63); the low register is IC class C (KS3 a)");
    else if (n.rfind("bow", 0) == 0)
        set(EvidenceLevel::Open, "transferred from class 3 (Galluzzo friction, Chudy bow speed — report only), open");
    else if (n == "quadraticCoupling")
        set(EvidenceLevel::Open, "0 until a measurement (IC T8 a; steelpan, Deluxe)");
    else
        set(EvidenceLevel::Open, "IC Vorgaben.cpp for each instrument (switch, choice or setting; open)");
}

/// QM1 a: the sources of a value without a curve in a preset, otherwise our own default.
std::vector<std::string> sourcesIn(const Preset& v, std::string_view name)
{
    for (const auto& [n, q] : v.sources)
        if (n == name) return q;
    return {"lumiviz"};
}

/// QM1 a (S180): the sources of the values without a curve per mallet instrument after `Defaults.cpp` (the curves are
/// set by `withSources` there).
/// - Mallets: Rucz & Ulveczki (mass, stiffness, exponent after Hertz) on the bars with `ruczMallet`; celesta the
///   felt hammer after Stulov & Kartofelev 2009 eq. 9 (mass, stiffness, exponent, hysteresis, relaxation); tine
///   electric piano Hunt–Crossley after Sønderbo 2024 tab. 3.2 (mass, stiffness, exponent, switch, damping) and v up to
///   4 m/s; reed electric piano since S183 (WU2 a) a small hard hammer as an estimate (`lumiviz`); the kalimba is
///   plucked (force `pluckForce`, KA1 a, `lumiviz`).
/// - Target of the partner: "by as much as 15 dB" (Rucz) with a tube (marimba, xylophone, vibraphone) and on the box of
///   the celesta (transferred); the key F4 as in Rucz on the tubes, C6 of the celesta is IC.
/// - Pickup of the tine electric piano: 1 mm distance after Falaize & Hélie 2015.
/// - Fixed ratios of the steelpan: Thomas, Monteil & Touzé 2014.
SourcesPerValue sourcesOfToneBar(std::string_view name)
{
    SourcesPerValue q;
    const auto add = [&](std::string_view value, std::vector<std::string> sourceKeys) { q.emplace_back(std::string(value), std::move(sourceKeys)); };
    const auto all = [&](std::initializer_list<std::string_view> values, const std::vector<std::string>& sourceKeys) {
        for (const std::string_view w : values) add(w, sourceKeys);
    };
    const bool tube = name == "marimba" || name == "xylophone" || name == "vibraphone";
    if (tube || name == "glockenspiel" || name == "tubular_bells" || name == "steelpan")
        all({"malletMass", "malletStiffness", "malletExponent"}, {"rucz2021"});
    if (tube)
    {
        add(kPartnerTargetDb, {"rucz2021"});
        add(kPartnerTargetNote, {"rucz2021"});
    }
    if (name == "celesta")
    {
        all({"malletMass", "malletExponent", "malletRelaxation"}, {"stulov2009"});
        all({"malletStiffness", "malletHysteresis"}, {"kartofelev2014"});  // HS-3 a (S187)
        add(kPartnerTargetDb, {"rucz2021"});
    }
    if (name == "reed_electric_piano")
    {
        // WU2 a (S183): the hammer is an estimate for the component (manual: maple with felt), no longer Stulov — `lumiviz`
        // WU1 a (S183): the slot after Pfeifle 2017 Fig. 2, the working point after the service manual (bending the
        // plate end open)
        add("pickupDistance", {"pfeifle2017", "wurlitzer-manual-200"});
        add("pickupOffset", {"wurlitzer-manual-200"});
    }
    if (name == "tine_electric_piano")
    {
        all({"malletMass", "malletStiffness", "malletExponent", "malletHuntCrossley", "malletDampingHc", "velocityMax"}, {"soenderbo2024"});
        add("pickupDistance", {"falaize2015"});
    }
    if (name == "steelpan") add(kFixedRatios, {"thomas2014"});
    return q;
}

ParameterTable buildTable(const Preset& templateValue)
{
    const ToneBarPerformance& defaultValue = templateValue.performance;
    ParameterTable t;
    t.core = std::string(kCoreName);
    t.title = "Bar and plate";
    t.algorithmVersion = 2;  // S183 (LP2 b): plucking with force, pickup points slot and bridge — the input
                             // fingerprints change
    t.noteMin = kKeyRangeMin;
    t.noteMax = kKeyRangeMax;
    t.groups = {"Keys", "Bar", "Partner", "Mallet", "Damper", "Motor", "Pickup", "Bow", "Output"};
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    const Values v = valuesFrom(defaultValue);
    for (const std::string& group : t.groups)
    {
        for (const Field& f : fields())
            if (f.spec.group == group)
            {
                ParameterSpec a = f.spec;
                a.defaultValue = f.read(defaultValue);
                evidence(a);
                a.sources = sourcesIn(templateValue, a.name);
                a.definesSound = a.name != kNameNoteMin && a.name != kNameNoteMax && a.name != kPartnerTargetNote;
                t.values.push_back(std::move(a));
            }
        for (const CurveField& k : curveFields())
            if (k.group == group)
            {
                ParameterSpec a = spec(k.name, k.title, k.group, ValueKind::Curve, k.unit, k.from, k.to);
                a.scale = k.scale;
                a.defaultValue = defaultValue.*k.field;
                a.evidenceLevel = (defaultValue.*k.field).evidenceLevel;
                a.origin = (defaultValue.*k.field).origin;
                a.sources = (defaultValue.*k.field).sources;
                t.values.push_back(std::move(a));
            }
        if (group == "Bar")
        {
            ParameterSpec l = spec(kFixedRatios, "Fixed mode ratios", "Bar", ValueKind::List);
            l.fields.push_back(spec(kRatio, "Ratio", "", ValueKind::Number, "", 0.1, 100.0));
            l.fields.back().defaultValue = 1.0;
            l.entriesMin = 0;
            l.entriesMax = static_cast<std::size_t>(kBendingModesMax);
            l.defaultValue = *v.find(kFixedRatios);
            l.origin = "empty = the curves; the steelpan's tone field (Thomas, Monteil & Touze 2014, report only)";
            l.sources = sourcesIn(templateValue, l.name);
            t.values.push_back(std::move(l));
        }
        if (group == "Partner")
        {
            // KS2 a: the level of the partner, tuned through the model to the target
            ParameterSpec g = tunedSpec(kPartnerLevel, "Partner gain", "Partner", "", 1e-6, 1e6);
            g.origin = "tuned through the model: the partner raises the level by the target at its key";
            g.sources = {"rucz2021"};
            t.values.push_back(std::move(g));
        }
        if (group == "Bow")
        {
            // KS3 a: the windows of the bow force per velocity level, tuned after the level of the partner (they depend
            // on it)
            static constexpr std::string_view kVelocityLevel[3] = {"pp", "mf", "ff"};
            for (int i = 0; i < 3; ++i)
            {
                t.values.push_back(tunedSpec(kBowLow[i], std::string("Bow force low ") + std::string(kVelocityLevel[i]), "Bow", "N", 1e-3, 1e3));
                t.values.push_back(tunedSpec(kBowHigh[i], std::string("Bow force high ") + std::string(kVelocityLevel[i]), "Bow", "N", 1e-3, 1e3));
            }
        }
    }
    ParameterSpec reference = spec(kReference, "Output reference", "Output", ValueKind::Number, "", 1e-12, 1e12);
    reference.defaultValue = 1.0;
    reference.evidenceLevel = EvidenceLevel::Calculation;
    reference.origin = "normiere: peak 0.5 at the middle key of the instrument, level 0 (IK2-10 a)";
    reference.definesSound = false;
    t.values.push_back(std::move(reference));
    t.referenceValue = std::string(kReference);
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
            {"marimba", "Marimba", buildDefaultMarimba(), true, {}},
            {"xylophone", "Xylophone", buildDefaultXylophone(), true, {}},
            {"vibraphone", "Vibraphone", buildDefaultVibraphone(), true, {}},
            {"glockenspiel", "Glockenspiel", buildDefaultGlockenspiel(), true, {}},
            {"tubular_bells", "Tubular bells", buildDefaultTubularBells(), true, {}},
            {"celesta", "Celesta", buildDefaultCelesta(), true, {}},
            {"kalimba", "Kalimba", buildDefaultKalimba(), true, {}},
            {"tine_electric_piano", "Tine electric piano", buildDefaultRhodes(), true, {}},
            {"reed_electric_piano", "Reed electric piano", buildDefaultWurlitzer(), true, {}},
            {"steelpan", "Steelpan", buildDefaultSteelDrum(), false, {}},
        };
        for (Preset& x : l) x.sources = sourcesOfToneBar(x.name);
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
        t.info.lanes = {std::string(lane::kExpression), std::string(kLaneMotor), std::string(kLaneBowed), std::string(kLaneMalletPlace),
                             std::string(kLaneDamperPressure)};
        t.info.innerQuantities = {"contact"};
        t.info.preparationExpensive = false;
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> { return std::make_shared<const ToneBarCore>(performanceFrom(w)); };
        return t;
    }();
    return type;
}

Values valuesFrom(const ToneBarPerformance& performance)
{
    Values w;
    for (const Field& f : fields()) w.fields.emplace_back(f.spec.name, f.read(performance));
    for (const CurveField& k : curveFields()) w.fields.emplace_back(std::string(k.name), performance.*k.field);
    List l;
    for (const double r : performance.fixedRatios)
    {
        Values e;
        e.set(std::string(kRatio), r);
        l.entries.push_back(std::move(e));
    }
    w.fields.emplace_back(std::string(kFixedRatios), std::move(l));
    w.fields.emplace_back(std::string(kPartnerLevel), performance.partnerRadiation);
    for (int i = 0; i < 3; ++i)
    {
        w.fields.emplace_back(std::string(kBowLow[i]), performance.bowForceLow[static_cast<std::size_t>(i)]);
        w.fields.emplace_back(std::string(kBowHigh[i]), performance.bowForceHigh[static_cast<std::size_t>(i)]);
    }
    w.fields.emplace_back(std::string(kReference), performance.outputReference);
    return w;
}

ToneBarPerformance performanceFrom(const Values& values)
{
    ToneBarPerformance s;
    for (const Field& f : fields())
        if (const Value* w = values.find(f.spec.name)) f.set(s, *w);
    for (const CurveField& k : curveFields())
        if (const Value* w = values.find(k.name))
            if (const Curve* curve = std::get_if<Curve>(w)) s.*k.field = *curve;
    if (const Value* w = values.find(kFixedRatios))
        if (const List* l = std::get_if<List>(w))
            for (const Values& e : l->entries)
                if (const Value* r = e.find(kRatio))
                    if (const auto* d = std::get_if<double>(r)) s.fixedRatios.push_back(*d);
    if (const Value* w = values.find(kPartnerLevel))
        if (const Curve* k = std::get_if<Curve>(w)) s.partnerRadiation = *k;
    for (int i = 0; i < 3; ++i)
    {
        if (const Value* w = values.find(kBowLow[i]))
            if (const Curve* k = std::get_if<Curve>(w)) s.bowForceLow[static_cast<std::size_t>(i)] = *k;
        if (const Value* w = values.find(kBowHigh[i]))
            if (const Curve* k = std::get_if<Curve>(w)) s.bowForceHigh[static_cast<std::size_t>(i)] = *k;
    }
    if (const Value* w = values.find(kReference))
        if (const auto* d = std::get_if<double>(w)) s.outputReference = *d;
    // L11: avoid the degeneracy of the coupling (the table sanitizes the limits, not this rule)
    sanitizeToneBarPerformance(s, s);
    return s;
}

ToneBarStroke strokeFrom(const ToneBarPerformance& performance, const ToneJob& job)
{
    ToneBarStroke a;
    a.rate = static_cast<int>(job.rate);
    a.velocityLevel = job.velocityLevel;
    if (job.notes.empty()) return a;
    const ChainNote& n = job.notes.front();
    a.note = n.note;
    a.hz = n.hz;
    const Frames hold = n.end - n.start;
    a.damperStart = hold;
    if (const Lane* p = findLane(job, kLaneDamperPressure)) a.contactPressure = std::clamp(laneValue(*p, n.start, 1.0), 0.0, 1.0);
    if (const Lane* o = findLane(job, kLaneMalletPlace)) a.positionOffset = laneValue(*o, n.start, 0.0);
    if (const Lane* m = findLane(job, kLaneMotor))
        for (const LanePoint& p : m->points)
            a.motor.push_back(MotorPoint{static_cast<double>(p.frame - n.start) / job.rate, std::max(0.0, p.value)});
    a.motorPhaseStart = 0.0;
    a.bowed = performance.bow && isPedalDown(job, kLaneBowed, n.start) && n.note >= performance.bowFrom;
    if (a.bowed)
    {
        a.holdS = static_cast<double>(hold) / job.rate;
        if (const Lane* e = findLane(job, lane::kExpression)) a.expression = std::clamp(laneValue(*e, n.start, 0.5), 0.0, 1.0);
    }
    return a;
}

ToneBarCore::ToneBarCore(ToneBarPerformance performance) : m_performance(std::move(performance)) {}

Frames ToneBarCore::tail(const ToneJob& job, Frames maximum) const
{
    if (job.notes.empty()) return std::min<Frames>(maximum, 1);
    const ToneBarStroke a = strokeFrom(m_performance, job);
    const ChainNote& n = job.notes.front();
    const Frames hold = n.end - n.start;
    // counted from the strike (without damper); after the end of the note the rest
    Frames rest = std::max<Frames>(1, toneBarTail(m_performance, a, maximum + hold) - hold);
    if (m_performance.damper != DamperKind::None && a.contactPressure > 0.0)
    {
        // under the damper each mode rings at most with its decay time (it shortens, it never lengthens)
        const int note = std::clamp(a.note, m_performance.noteMin, m_performance.noteMax);
        const double sigma = sigmaFromT60(valueAtNote(m_performance.damperT60S, note, Scale::Logarithmic)) * a.contactPressure;
        if (sigma > 0.0) rest = std::min<Frames>(rest, static_cast<Frames>(std::ceil(kLn1000 / sigma * job.rate)));
    }
    return std::clamp<Frames>(rest, 1, std::max<Frames>(1, maximum));
}

void ToneBarCore::compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const
{
    if (job.notes.empty())
    {
        tone.assign(static_cast<std::size_t>(std::max<Frames>(0, job.frames)), 0.0f);
        return;
    }
    ToneBarMeasurement measurement;
    const bool measure = innerQuantities != nullptr && std::find(innerQuantities->requested.begin(), innerQuantities->requested.end(), "contact") != innerQuantities->requested.end();
    computeToneBarTone(m_performance, strokeFrom(m_performance, job), tone, job.frames, measure ? &measurement : nullptr);
    if (measure) innerQuantities->result.push_back(InnerQuantity{"contact", "s, N", {measurement.contactS, measurement.forcePeakN}});
}

}  // namespace lumi::core_models::tonebar
