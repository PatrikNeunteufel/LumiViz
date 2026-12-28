/**
 * @file BowCore.cpp
 * @brief InstrumentModels, core `bowedString`: table, values ↔ performance, adapter (see header)
 */
#include "InstrumentModels/bow/BowCore.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <functional>
#include <utility>

namespace lumi::core_models::bow
{

namespace
{

constexpr int kKeyRangeMin = 21;   // A0
constexpr int kKeyRangeMax = 108;  // C8
constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kStrings = "strings";
constexpr std::string_view kGroups[] = {"Keys", "Strings", "Finger", "Rosin", "Bowing", "Fluctuation", "Tunable", "Output"};
constexpr std::string_view kStrengthNames[kStrengths] = {"Pp", "P", "Mf", "F", "Ff"};
// written out: the texts of the interface are looked up as they stand here
constexpr std::string_view kWayTitles[] = {"Distance to start from, pp", "Distance to start from, p", "Distance to start from, mf", "Distance to start from, f", "Distance to start from, ff"};
constexpr std::string_view kRatioTitles[] = {"Force over the least one, pp", "Force over the least one, p", "Force over the least one, mf", "Force over the least one, f", "Force over the least one, ff"};
constexpr std::string_view kDistanceTitles[] = {"Distance, pp", "Distance, p", "Distance, mf", "Distance, f", "Distance, ff"};
constexpr std::string_view kForceTitles[] = {"Force, pp", "Force, p", "Force, mf", "Force, f", "Force, ff"};
constexpr std::string_view kAccelerationTitles[] = {"Acceleration, pp", "Acceleration, p", "Acceleration, mf", "Acceleration, f", "Acceleration, ff"};
constexpr std::string_view kLevelTitles[] = {"Level against ff, pp", "Level against ff, p", "Level against ff, mf", "Level against ff, f"};

ParameterSpec spec(std::string name, std::string title, std::string_view group, ValueKind kind, std::string_view unit, double from, double to)
{
    ParameterSpec a;
    a.name = std::move(name);
    a.title = std::move(title);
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

/// A value in the table: spec, access to its place.
template <typename S>
struct Field
{
    ParameterSpec spec;
    std::function<double&(S&)> number;  ///< or
    std::function<int&(S&)> integer;

    [[nodiscard]] Value read(const S& s) const
    {
        S& place = const_cast<S&>(s);  // read only
        return number ? Value{number(place)} : Value{static_cast<std::int64_t>(integer(place))};
    }
    void set(S& s, const Value& w) const
    {
        if (const auto* d = std::get_if<double>(&w); d != nullptr && number) number(s) = *d;
        if (const auto* g = std::get_if<std::int64_t>(&w); g != nullptr && integer) integer(s) = static_cast<int>(*g);
    }
};

struct Evidence
{
    EvidenceLevel level = EvidenceLevel::Open;
    std::string_view origin;
};

template <typename S>
Field<S> number(std::string name, std::string title, std::string_view group, std::string_view unit, double from, double to, std::function<double&(S&)> at,
                Evidence evidence = {})
{
    Field<S> f{spec(std::move(name), std::move(title), group, ValueKind::Number, unit, from, to), std::move(at), {}};
    f.spec.evidenceLevel = evidence.level;
    f.spec.origin = std::string(evidence.origin);
    return f;
}

template <typename S>
Field<S> integer(std::string name, std::string title, std::string_view group, std::string_view unit, double from, double to, std::function<int&(S&)> at,
                 Evidence evidence = {})
{
    Field<S> f{spec(std::move(name), std::move(title), group, ValueKind::Integer, unit, from, to), {}, std::move(at)};
    f.spec.evidenceLevel = evidence.level;
    f.spec.origin = std::string(evidence.origin);
    return f;
}

const std::vector<Field<InstrumentString>>& stringFields()
{
    using S = InstrumentString;
    static const std::vector<Field<S>> f = {
        integer<S>("openKey", "Open string", "", "MIDI", 0, 127, [](S& s) -> int& { return s.openKey; }),
        integer<S>("highest", "Highest semitone", "", "", 0, 48, [](S& s) -> int& { return s.highest; }),
        number<S>("length", "Length", "", "m", 0.05, 3.0, [](S& s) -> double& { return s.length; }),
        number<S>("tension", "Tension", "", "N", 1.0, 2000.0, [](S& s) -> double& { return s.values.tension; }),
        number<S>("mass", "Mass per length", "", "kg/m", 1e-5, 1.0, [](S& s) -> double& { return s.values.mass; }),
        number<S>("bendingStiffness", "Bending stiffness", "", "N m²", 0.0, 1.0, [](S& s) -> double& { return s.values.bendingStiffness; }),
        number<S>("lossInner", "Loss, friction", "", "", 0.0, 0.1, [](S& s) -> double& { return s.values.lossInner; }),
        number<S>("lossBending", "Loss, bending", "", "", 0.0, 1.0, [](S& s) -> double& { return s.values.lossBending; }),
        number<S>("lossAir", "Loss, air", "", "1/s", 0.0, 10.0, [](S& s) -> double& { return s.values.lossAir; }),
        number<S>("torsionSpeed", "Torsion, wave speed ratio", "", "", 0.0, 50.0, [](S& s) -> double& { return s.torsion.speedRatio; }),
        number<S>("torsionImpedance", "Torsion, impedance ratio", "", "", 0.0, 50.0, [](S& s) -> double& { return s.torsion.impedanceRatio; }),
        number<S>("torsionQuality", "Torsion, quality", "", "", 1.0, 1000.0, [](S& s) -> double& { return s.torsion.quality; }),
    };
    return f;
}

/// The values of the performance without the lists, in the order of the table.
const std::vector<Field<BowPerformance>>& fields()
{
    using S = BowPerformance;
    static const std::vector<Field<S>> f = [] {
        constexpr Evidence kRosin{EvidenceLevel::Source,
                                  "van Walstijn et al. 2026 Tab. 1 (a cello G string, chosen there, not measured), BO6 a"};
        constexpr Evidence kWay{EvidenceLevel::Calculation,
                                "BO18 a: violin after Askenfelt 1988 (distance halves per 6 dB), transferred to the other instruments; the tuner starts "
                                "here (report 2026-12-28_S318_weg_der_staerke.md)"};
        constexpr Evidence kRatio{EvidenceLevel::Calculation,
                                  "BO22 a: chosen at the core for the timbre over the strength, not measured on players; Askenfelt 1988 finds the same "
                                  "factor from piano to forte on the violin (report 2026-12-28_S319_kern_bowedstring.md)"};
        constexpr Evidence kRatioAtLimit{EvidenceLevel::Open,
                                         "BO18 a: set, less than twice the least one where the greatest force ends the way (report "
                                         "2026-12-28_S318_weg_der_staerke.md)"};
        constexpr Evidence kForceLimit{EvidenceLevel::Open,
                                       "BO18 a, BO24 a: set; cello at the peak of one cellist on a short test string (O Neill et al. 2025), "
                                       "no source for viola and double bass (report 2026-12-28_S319_kern_bowedstring.md)"};
        constexpr Evidence kSpeedLimit{EvidenceLevel::Open, "set, no source for viola and double bass (BO18 a)"};
        constexpr Evidence kFinger{EvidenceLevel::Calculation, "fitted to the plucked notes of Iowa up to partial 24, the same for all four instruments (BO17 a)"};
        constexpr Evidence kWaver{EvidenceLevel::Calculation,
                                  "set at the core so that a held note wavers like the median of the recordings without vibrato (36-2, "
                                  "2026-12-26_S311_ziele_kennzahlen.md section 7)"};
        std::vector<Field<S>> v = {
            integer<S>(std::string(kNameNoteMin), "Lowest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, [](S& s) -> int& { return s.noteMin; },
                       {EvidenceLevel::Source, "the lowest open string"}),
            integer<S>(std::string(kNameNoteMax), "Highest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, [](S& s) -> int& { return s.noteMax; },
                       {EvidenceLevel::Open, "BO9 a"}),
            number<S>("fingerLoss", "Loss at the finger", "Finger", "", 0.0, 0.1, [](S& s) -> double& { return s.finger.loss; }, kFinger),
            number<S>("fingerPlace", "Loss at the finger, exponent of the place", "Finger", "", 0.0, 4.0, [](S& s) -> double& { return s.finger.place; }, kFinger),
            number<S>("frictionStatic", "Friction of cold rosin", "Rosin", "", 0.05, 5.0, [](S& s) -> double& { return s.friction.muStatic; }, kRosin),
            number<S>("frictionDynamic", "Friction of hot rosin", "Rosin", "", 0.01, 5.0, [](S& s) -> double& { return s.friction.muDynamic; }, kRosin),
            number<S>("bristleStiffness", "Stiffness of the contact", "Rosin", "1/m", 1e3, 1e9, [](S& s) -> double& { return s.friction.stiffness; }, kRosin),
            number<S>("softening", "Softening temperature", "Rosin", "K", 1.0, 500.0, [](S& s) -> double& { return s.friction.softening; }, kRosin),
            number<S>("shearFloor", "Shear strength left when hot", "Rosin", "", 0.0, 1.0, [](S& s) -> double& { return s.friction.shearFloor; }, kRosin),
            number<S>("breakaway", "Elastic share of the contact", "Rosin", "", 0.0, 0.99, [](S& s) -> double& { return s.friction.breakaway; }, kRosin),
            number<S>("heatCapacity", "Heat capacity of the contact", "Rosin", "", 1e-9, 1e-2, [](S& s) -> double& { return s.friction.heatCapacity; }, kRosin),
            number<S>("heatByMotion", "Heat carried off by motion", "Rosin", "", 0.0, 100.0, [](S& s) -> double& { return s.friction.heatByMotion; }, kRosin),
            number<S>("heatLoss", "Heat lost at rest", "Rosin", "", 1e-9, 1.0, [](S& s) -> double& { return s.friction.heatLoss; }, kRosin),
            number<S>("hairWidth", "Width of the hair", "Rosin", "m", 1e-3, 0.05, [](S& s) -> double& { return s.friction.hairWidth; }, kRosin),
            number<S>("hairMass", "Hair, mass per width", "Rosin", "kg/m", 1e-3, 100.0, [](S& s) -> double& { return s.friction.hairMass; }, kRosin),
            number<S>("hairStiffness", "Hair, stiffness per width", "Rosin", "N/m²", 1e3, 1e10, [](S& s) -> double& { return s.friction.hairStiffness; }, kRosin),
            number<S>("hairDamping", "Hair, damping per width", "Rosin", "N s/m²", 0.0, 1e6, [](S& s) -> double& { return s.friction.hairDamping; }, kRosin),
            number<S>("strengthSoftest", "Speed over distance at pp", "Bowing", "m/s", 0.05, 20.0, [](S& s) -> double& { return s.softest; }, kWay),
            number<S>("strengthLoudest", "Speed over distance at ff, at most", "Bowing", "m/s", 0.05, 40.0, [](S& s) -> double& { return s.loudest; }, kWay),
        };
        for (std::size_t i = 0; i < kStrengths; ++i)
            v.push_back(number<S>("wayDistance" + std::string(kStrengthNames[i]), std::string(kWayTitles[i]), "Bowing", "", 0.01,
                                  0.5, [i](S& s) -> double& { return s.distance[i]; }, kWay));
        for (std::size_t i = 0; i < kStrengths; ++i)
            v.push_back(number<S>("forceOverLeast" + std::string(kStrengthNames[i]), std::string(kRatioTitles[i]), "Bowing", "", 1.0, 10.0,
                                  [i](S& s) -> double& { return s.forceOverLeast[i]; }, kRatio));
        const std::vector<Field<S>> rest = {
            number<S>("forceOverLeastAtLimit", "Force over the least one at the limit", "Bowing", "", 1.0, 10.0,
                      [](S& s) -> double& { return s.forceOverLeastAtLimit; }, kRatioAtLimit),
            number<S>("forceLimit", "Greatest force", "Bowing", "N", 0.05, 50.0, [](S& s) -> double& { return s.forceLimit; }, kForceLimit),
            number<S>("speedLimit", "Greatest speed", "Bowing", "m/s", 0.05, 5.0, [](S& s) -> double& { return s.speedLimit; }, kSpeedLimit),
            number<S>("longestRamp", "Longest start of the bow", "Bowing", "s", 0.05, 3.0, [](S& s) -> double& { return s.longestRamp; },
                      {EvidenceLevel::Calculation, "BO19 a (report 2026-12-28_S319_ansatz_bogenwechsel.md)"}),
            number<S>("bowLength", "Hair per stroke", "Bowing", "m", 0.05, 1.0, [](S& s) -> double& { return s.bowLength; },
                      {EvidenceLevel::Source, "0.65 m, Guettler (bs01); the same for all four instruments (assumption)"}),
            number<S>("liftTime", "Lifting the bow", "Bowing", "s", 0.001, 1.0, [](S& s) -> double& { return s.liftTime; }, {EvidenceLevel::Open, "set"}),
            number<S>("vibratoRate", "Vibrato rate", "Bowing", "Hz", 0.5, 15.0, [](S& s) -> double& { return s.vibratoRate; },
                      {EvidenceLevel::Measured, "TinySOL: 5.0 to 5.8 Hz in the median of each instrument (36-2)"}),
            number<S>("fluctuationPitch", "Wavering of the pitch", "Fluctuation", "cent", 0.0, 50.0, [](S& s) -> double& { return s.fluctuationCent; }, kWaver),
            number<S>("fluctuationLevel", "Wavering of speed and force", "Fluctuation", "dB", 0.0, 12.0, [](S& s) -> double& { return s.fluctuationDb; }, kWaver),
            number<S>("fluctuationCorner", "Corner of the wavering", "Fluctuation", "Hz", 0.01, 20.0, [](S& s) -> double& { return s.fluctuationCorner; }, kWaver),
        };
        v.insert(v.end(), rest.begin(), rest.end());
        for (Field<S>& x : v)
            if (x.spec.group == "Fluctuation") x.spec.inFingerprint = false;
        return v;
    }();
    return f;
}

/// A curve of the tuned list.
struct PathField
{
    ParameterSpec spec;
    std::function<Curve&(StringPath&)> at;
};

const std::vector<PathField>& pathFields()
{
    static const std::vector<PathField> f = [] {
        std::vector<PathField> v;
        const auto add = [&](std::string name, std::string title, std::string_view unit, Scale scale, double from, double to, double defaultValue,
                             std::function<Curve&(StringPath&)> at) {
            ParameterSpec a = spec(std::move(name), std::move(title), "", ValueKind::Curve, unit, from, to);
            a.scale = scale;
            a.evidenceLevel = EvidenceLevel::Calculation;
            a.defaultValue = curveFromPoints({{60, defaultValue}}, EvidenceLevel::Calculation, "tuned through the model");
            v.push_back({std::move(a), std::move(at)});
        };
        add("loudest", "Speed over distance at ff", "m/s", Scale::Logarithmic, 0.05, 40.0, 7.0, [](StringPath& p) -> Curve& { return p.loudest; });
        for (std::size_t i = 0; i < kStrengths; ++i)
        {
            const std::string n(kStrengthNames[i]);
            add("distance" + n, std::string(kDistanceTitles[i]), "", Scale::Logarithmic, 0.01, 0.5, 0.1, [i](StringPath& p) -> Curve& { return p.distance[i]; });
            add("force" + n, std::string(kForceTitles[i]), "N", Scale::Logarithmic, 1e-3, 50.0, 1.0, [i](StringPath& p) -> Curve& { return p.force[i]; });
            add("acceleration" + n, std::string(kAccelerationTitles[i]), "m/s²", Scale::Logarithmic, 0.01, 100.0, 2.0,
                [i](StringPath& p) -> Curve& { return p.acceleration[i]; });
            if (i + 1 < kStrengths)
                add("level" + n, std::string(kLevelTitles[i]), "dB", Scale::Linear, -120.0, 0.0, -10.0, [i](StringPath& p) -> Curve& { return p.level[i]; });
        }
        return v;
    }();
    return f;
}

List stringList(const std::vector<InstrumentString>& strings)
{
    List l;
    for (const InstrumentString& s : strings)
    {
        Values e;
        for (const Field<InstrumentString>& f : stringFields()) e.fields.emplace_back(f.spec.name, f.read(s));
        l.entries.push_back(std::move(e));
    }
    return l;
}

List pathList(const std::vector<StringPath>& path)
{
    List l;
    for (const StringPath& p : path)
    {
        Values e;
        for (const PathField& f : pathFields()) e.fields.emplace_back(f.spec.name, f.at(const_cast<StringPath&>(p)));  // read only
        l.entries.push_back(std::move(e));
    }
    return l;
}

std::vector<std::string> sourcesIn(const Preset& p, std::string_view name)
{
    for (const auto& [n, q] : p.sources)
        if (n == name) return q;
    return {"lumiviz"};
}

ParameterTable buildTable(const Preset& preset)
{
    const BowPerformance& s = preset.performance;
    ParameterTable t;
    t.core = std::string(kCoreName);
    t.title = "Bowed string";
    t.algorithmVersion = 1;
    t.noteMin = kKeyRangeMin;
    t.noteMax = kKeyRangeMax;
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    for (const std::string_view group : kGroups)
    {
        t.groups.emplace_back(group);
        for (const Field<BowPerformance>& f : fields())
            if (f.spec.group == group)
            {
                ParameterSpec a = f.spec;
                a.defaultValue = f.read(s);
                a.sources = sourcesIn(preset, a.name);
                a.definesSound = group != "Keys";
                t.values.push_back(std::move(a));
            }
        if (group == "Strings")
        {
            ParameterSpec l = spec(std::string(kStrings), "Strings", group, ValueKind::List, "", 0.0, 1.0);
            const InstrumentString first = s.strings.front();
            for (const Field<InstrumentString>& f : stringFields())
            {
                ParameterSpec e = f.spec;
                e.defaultValue = f.read(first);
                l.fields.push_back(std::move(e));
            }
            l.entriesMin = 1;
            l.entriesMax = 8;
            l.defaultValue = stringList(s.strings);
            l.evidenceLevel = EvidenceLevel::Source;
            l.origin = "violin Pickering 1985 p. 7, cello Mansour 2016 Tab. 2.1 (both measured); viola and double bass the maker's tension (Thomastik); "
                       "torsion Mansour 2016 p. 70 and Wollman et al. 2010; what is transferred: report 2026-12-27_S313_saiten.md (BO7 a, BO8 a)";
            l.sources = sourcesIn(preset, kStrings);
            t.values.push_back(std::move(l));
        }
        if (group == "Tunable")
        {
            ParameterSpec c = spec(std::string(kBodyChecksum), "Tuned with the body", group, ValueKind::Integer, "", 0.0, 2147483647.0);
            c.defaultValue = std::int64_t{0};
            c.evidenceLevel = EvidenceLevel::Calculation;
            c.origin = "a number for the modes of the body at the bridge, 0 = a rigid bridge";
            c.definesSound = false;
            t.values.push_back(std::move(c));
            ParameterSpec l = spec(std::string(kBowPath), "Way of the strength", group, ValueKind::List, "", 0.0, 1.0);
            for (const PathField& f : pathFields()) l.fields.push_back(f.spec);
            l.entriesMin = 1;
            l.entriesMax = 8;
            l.defaultValue = List{};
            l.tuned = true;
            l.evidenceLevel = EvidenceLevel::Calculation;
            l.origin = "tuned through the model with the body at the bridge (BO18 a to BO20 a): per string and key the greatest strength that holds and speaks, "
                       "per strength the force over the least one of a Helmholtz motion and the acceleration of the attack";
            for (const ParameterSpec& a : t.values)
                if (a.group == "Strings" || a.group == "Finger" || a.group == "Rosin" || a.name == kBodyChecksum) l.dependsOn.push_back(a.name);
            for (const char* n : {"strengthSoftest", "strengthLoudest", "wayDistancePp", "wayDistanceP", "wayDistanceMf", "wayDistanceF", "wayDistanceFf",
                                  "forceOverLeastPp", "forceOverLeastP", "forceOverLeastMf", "forceOverLeastF", "forceOverLeastFf", "forceOverLeastAtLimit", "forceLimit", "speedLimit", "longestRamp"})
                l.dependsOn.emplace_back(n);
            t.values.push_back(std::move(l));
        }
    }
    ParameterSpec reference = spec(std::string(kReference), "Output reference", "Output", ValueKind::Number, "", 1e-12, 1e12);
    reference.defaultValue = 1.0;
    reference.evidenceLevel = EvidenceLevel::Calculation;
    reference.origin = "normalize: peak 0.5 of the bridge force at the middle key, level 0, held 1 s, with a rigid bridge (IK2-10 a)";
    reference.definesSound = false;
    t.values.push_back(std::move(reference));
    t.referenceValue = std::string(kReference);
    return t;
}

Preset presetFrom(std::string name, std::string title, BowPerformance s, std::vector<std::string> strings)
{
    SourcesPerValue q;
    q.emplace_back(std::string(kStrings), std::move(strings));
    for (const char* n : {"frictionStatic", "frictionDynamic", "bristleStiffness", "softening", "shearFloor", "breakaway", "heatCapacity", "heatByMotion", "heatLoss",
                          "hairWidth", "hairMass", "hairStiffness", "hairDamping"})
        q.emplace_back(n, std::vector<std::string>{"walstijn2026"});
    q.emplace_back("fingerLoss", std::vector<std::string>{"iowa-mis-streicher"});
    q.emplace_back("fingerPlace", std::vector<std::string>{"iowa-mis-streicher"});
    for (const char* n : {"strengthSoftest", "strengthLoudest", "wayDistancePp", "wayDistanceP", "wayDistanceMf", "wayDistanceF", "wayDistanceFf", "forceOverLeastPp", "forceOverLeastP",
                          "forceOverLeastMf", "forceOverLeastF", "forceOverLeastFf"})
        q.emplace_back(n, std::vector<std::string>{"askenfelt1988"});
    q.emplace_back("vibratoRate", std::vector<std::string>{"tinysol"});
    for (const char* n : {"fluctuationPitch", "fluctuationLevel", "fluctuationCorner"}) q.emplace_back(n, std::vector<std::string>{"iowa-mis-streicher"});
    return Preset{std::move(name), std::move(title), std::move(s), std::move(q)};
}

/// A note as it is computed: silent before its start.
class BowCalculation final : public BridgeCalculation
{
public:
    BowCalculation(const BowPerformance& performance, const std::shared_ptr<const SteadyFriction>& steady, const ToneJob& job)
        : m_factor(performance.outputReference > 0.0 ? 1.0 / performance.outputReference : 1.0)
    {
        const BowStroke stroke = strokeFrom(performance, job);
        if (stroke.string < 0) return;
        m_key = performance.strings[static_cast<std::size_t>(stroke.string)].openKey;
        m_start = job.notes.front().start;
        m_run = std::make_unique<BowRun>(performance, steady, stroke, bodyAt(job.bridge.get(), m_key));
    }

    void advance(Frames frames, std::vector<BridgeForce>& forces) override
    {
        forces.assign(1, BridgeForce{});
        forces[0].key = m_key;
        forces[0].force.assign(static_cast<std::size_t>(std::max<Frames>(0, frames)), 0.0f);
        for (float& x : forces[0].force)
            if (m_position++ >= m_start && m_run) x = static_cast<float>(m_run->next() * m_factor);
    }

    void giveInner(InnerQuantities& inner) const
    {
        const auto wanted = [&](std::string_view name) { return std::find(inner.requested.begin(), inner.requested.end(), name) != inner.requested.end(); };
        if (!m_run) return;
        if (wanted(kInnerSlips)) inner.result.push_back({std::string(kInnerSlips), "s", m_run->slips()});
        if (wanted(kInnerChanges)) inner.result.push_back({std::string(kInnerChanges), "s", m_run->changes()});
    }

private:
    double m_factor;
    int m_key = 0;
    Frames m_start = 0, m_position = 0;
    std::unique_ptr<BowRun> m_run;
};

}  // namespace

const std::vector<Preset>& templates()
{
    static const std::vector<Preset> v = {
        presetFrom("violin", "Violin", defaultViolin(), {"pickering1985", "mansour2016"}),
        presetFrom("viola", "Viola", defaultViola(), {"thomastik-streicher", "mansour2016"}),
        presetFrom("cello", "Cello", defaultCello(), {"mansour2016"}),
        presetFrom("double_bass", "Double bass", defaultBass(), {"thomastik-streicher", "wollman2010", "mansour2016"}),
    };
    return v;
}

Values valuesOf(const Preset& preset)
{
    Values w = valuesFrom(preset.performance);
    for (const ParameterSpec& a : coreType().table.values) w.setSources(a.name, sourcesIn(preset, a.name));
    return w;
}

const CoreType& coreType()
{
    static const CoreType type = [] {
        CoreType t;
        t.table = buildTable(templates().front());
        t.info.computePath = ComputePath::Note;
        t.info.velocityLevelInName = true;
        t.info.lanes = {std::string(lane::kExpression), std::string(lane::kPitch), std::string(lane::kVibrato)};
        t.info.innerQuantities = {std::string(kInnerSlips), std::string(kInnerChanges)};
        t.info.bodyOnLayer = true;
        t.info.continuousExcitation = true;
        t.info.bridgeInJob = true;
        t.info.fixedRate = kBowRate;
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> { return std::make_shared<const BowCore>(performanceFrom(w)); };
        t.randomPerOccurrenceFrom = [](const Values& w) { return w.number("fluctuationPitch") > 0.0 || w.number("fluctuationLevel") > 0.0; };
        return t;
    }();
    return type;
}

Values valuesFrom(const BowPerformance& performance)
{
    Values w;
    for (const std::string_view group : kGroups)
    {
        for (const Field<BowPerformance>& f : fields())
            if (f.spec.group == group) w.fields.emplace_back(f.spec.name, f.read(performance));
        if (group == "Strings") w.fields.emplace_back(std::string(kStrings), stringList(performance.strings));
        if (group == "Tunable")
        {
            w.fields.emplace_back(std::string(kBodyChecksum), static_cast<std::int64_t>(performance.bodyChecksum));
            w.fields.emplace_back(std::string(kBowPath), pathList(performance.path));
        }
    }
    w.fields.emplace_back(std::string(kReference), performance.outputReference);
    return w;
}

BowPerformance performanceFrom(const Values& values)
{
    BowPerformance s;
    for (const Field<BowPerformance>& f : fields())
        if (const Value* w = values.find(f.spec.name)) f.set(s, *w);
    if (const Value* w = values.find(kStrings))
        if (const List* l = std::get_if<List>(w))
            for (const Values& e : l->entries)
            {
                InstrumentString x;
                for (const Field<InstrumentString>& f : stringFields())
                    if (const Value* v = e.find(f.spec.name)) f.set(x, *v);
                s.strings.push_back(x);
            }
    if (const Value* w = values.find(kBowPath))
        if (const List* l = std::get_if<List>(w))
            for (const Values& e : l->entries)
            {
                StringPath p;
                for (const PathField& f : pathFields())
                    if (const Value* v = e.find(f.spec.name))
                        if (const Curve* k = std::get_if<Curve>(v)) f.at(p) = *k;
                s.path.push_back(std::move(p));
            }
    if (const Value* w = values.find(kBodyChecksum))
        if (const auto* g = std::get_if<std::int64_t>(w)) s.bodyChecksum = static_cast<int>(*g);
    if (const Value* w = values.find(kReference))
        if (const auto* d = std::get_if<double>(w)) s.outputReference = *d;
    return s;
}

int bodyChecksum(const BowPerformance& performance, const Bridge* bridge)
{
    std::uint64_t h = 1469598103934665603ULL;  // FNV-1a over the bits
    bool any = false;
    const auto take = [&](double x) {
        const auto bits = std::bit_cast<std::uint64_t>(x);
        for (int i = 0; i < 64; i += 8) h = (h ^ ((bits >> i) & 0xff)) * 1099511628211ULL;
    };
    for (const InstrumentString& s : performance.strings)
        for (const BodyMode& m : bodyAt(bridge, s.openKey))
        {
            any = true;
            take(m.hz), take(m.loss), take(m.shape);
        }
    return any ? std::max(1, static_cast<int>((h ^ (h >> 32)) & 0x7fffffffULL)) : 0;
}

void setBody(Values& values, const Bridge* bridge)
{
    values.set(std::string(kBodyChecksum), static_cast<std::int64_t>(bodyChecksum(performanceFrom(values), bridge)));
}

BowCore::BowCore(BowPerformance performance)
    : m_performance(std::move(performance)), m_steady(std::make_shared<const SteadyFriction>(m_performance.friction))
{
}

Frames BowCore::tail(const ToneJob& job, Frames maximum) const
{
    const BowStroke stroke = strokeFrom(m_performance, job);
    if (stroke.string < 0) return std::min<Frames>(maximum, 1);
    const auto f = static_cast<Frames>(std::ceil(ringTime(m_performance, stroke.string, stroke.note) * job.rate));
    return std::clamp<Frames>(f, 1, std::max<Frames>(1, maximum));
}

void BowCore::compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const
{
    std::vector<BridgeForce> forces;
    computeAtBridge(job, forces, innerQuantities);
    tone = std::move(forces.front().force);
}

void BowCore::computeAtBridge(const ToneJob& job, std::vector<BridgeForce>& forces, InnerQuantities* innerQuantities) const
{
    BowCalculation c(m_performance, m_steady, job);
    c.advance(job.frames, forces);
    if (innerQuantities != nullptr) c.giveInner(*innerQuantities);
}

std::unique_ptr<BridgeCalculation> BowCore::beginAtBridge(const ToneJob& job) const
{
    return std::make_unique<BowCalculation>(m_performance, m_steady, job);
}

}  // namespace lumi::core_models::bow
