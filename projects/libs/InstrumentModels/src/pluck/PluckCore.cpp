/**
 * @file PluckCore.cpp
 * @brief InstrumentModels, core `pluckedString` algorithm version 2: table, values ↔ performance, adapter, presets
 *        (34k-7d-4 (c); derivation in the header of `PluckCore.hpp`). The version from IC (algorithm version 1) was
 *        here until S224 (ZB1 a).
 */
#include "InstrumentModels/pluck/PluckCore.hpp"

#include "InstrumentModels/pluck/Flageolet.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>

namespace lumi::core_models::pluck
{

namespace
{

constexpr int kKeyRangeMin = 21;   // A0
constexpr int kKeyRangeMax = 108;  // C8

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kStringSet = "stringSet";
constexpr std::string_view kFretless = "fretless";
/// GS-4-2 a (S261): per course the bridge point of the body; not in the dependencies of the round-trip table (the place
/// at the bridge does not change the string — the table computes with a rigid bridge)
constexpr std::string_view kBridgePoints = "bridgeKeys";
constexpr std::string_view kForceChoice = "pluckBy";
constexpr std::string_view kChoiceDisplacement = "displacement";
constexpr std::string_view kChoiceForce = "force";
constexpr std::string_view kBuffStop = "buffStop";
constexpr std::string_view kChoiceOff = "off";
constexpr std::string_view kChoiceOn = "on";
constexpr std::string_view kMechanism = "pedalMechanism";
constexpr std::string_view kChoiceNone = "none";
constexpr std::string_view kChoiceHarp = "harp";
/// The seven pedals in the order of `Pedals`.
constexpr std::string_view kPedalNames[] = {"pedalC", "pedalD", "pedalE", "pedalF", "pedalG", "pedalA", "pedalB"};
/// S304 (RG1 a): does the instrument have registers?
constexpr std::string_view kRegisterChoice = "registers";
constexpr std::string_view kChoiceHarpsichord = "harpsichord";
constexpr std::string_view kSympatheticResonance = "sympatheticStrings";
/// The choices in the order of `SympatheticResonance`.
constexpr std::string_view kSympatheticResonanceChoices[] = {"none", "openStrings", "octavesFifthsFourths", "registers"};

/// The groups of the table in their order (`valuesFrom` writes in the same one).
constexpr std::string_view kGroups[] = {"Keys", "Strings", "Pluck", "Left hand", "Articulation", "Sympathetic strings", "Pedals", "Key knock", "Registers", "Buff stop", "Tunable", "Output"};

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

/// A value of a performance (or of a list entry) in the table: spec, reading, setting.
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

Field<PluckPerformance> curve(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from,
                      double to, Scale scale, Curve PluckPerformance::* field)
{
    Field<PluckPerformance> f{spec(name, title, group, ValueKind::Curve, unit, from, to), [field](const PluckPerformance& s) { return Value{s.*field}; },
                      [field](PluckPerformance& s, const Value& w) {
                          if (const auto* k = std::get_if<Curve>(&w)) s.*field = *k;
                      }};
    f.spec.scale = scale;
    return f;
}

/// A string of the set as an entry of the list `stringSet`.
struct SetString
{
    int course = 0;
    int openNote = 40;
    int octave = 0;
    double lengthFactor = 1.0;
    double tension = 70.0, mass = 5e-4, bendingStiffness = 0.0, lossBending = 0.0, lossInner = 0.0, lossAir = 0.0, diameter = 0.0,
           density = 0.0;
};

const std::vector<Field<SetString>>& setFields()
{
    static const std::vector<Field<SetString>> f = {
        integer<SetString>("course", "Course (from the lowest, as the app counts strings)", "", "", 0, 31, &SetString::course),
        integer<SetString>("open", "Open string", "", "MIDI", kKeyRangeMin, kKeyRangeMax, &SetString::openNote),
        integer<SetString>("octave", "Above the course", "", "semitones", 0, 24, &SetString::octave),
        number<SetString>("lengthFactor", "Length factor (unison detuning)", "", "", 0.9, 1.1, &SetString::lengthFactor),
        number<SetString>("tension", "Tension", "", "N", 0.1, 5000.0, &SetString::tension),
        number<SetString>("mass", "Mass per length", "", "kg/m", 1e-7, 1.0, &SetString::mass),
        number<SetString>("bendingStiffness", "Bending stiffness EI", "", "N m²", 0.0, 1.0, &SetString::bendingStiffness),
        number<SetString>("lossBending", "Loss factor of bending η_B", "", "", 0.0, 1.0, &SetString::lossBending),
        number<SetString>("lossInternal", "Internal loss η_F (Valette)", "", "", 0.0, 1.0, &SetString::lossInner),
        number<SetString>("lossAir", "Air loss η_A (Valette)", "", "1/s", 0.0, 100.0, &SetString::lossAir),
        number<SetString>("diameter", "Diameter (monofilament; 0 = Valette)", "", "m", 0.0, 0.01, &SetString::diameter),
        number<SetString>("density", "Density (monofilament)", "", "kg/m³", 0.0, 30000.0, &SetString::density),
    };
    return f;
}

List setAsList(const StringSet& stringSet)
{
    List l;
    for (std::size_t c = 0; c < stringSet.courses.size(); ++c)
        for (const CourseString& cs : stringSet.courses[c].strings)
        {
            const SetString x{static_cast<int>(c), stringSet.courses[c].openNote, cs.octave, cs.lengthFactor, cs.values.tension, cs.values.mass,
                              cs.values.bendingStiffness, cs.values.lossBending, cs.values.lossInner, cs.values.lossAir,
                              cs.values.diameter, cs.values.density};
            Values e;
            for (const Field<SetString>& f : setFields()) e.fields.emplace_back(f.spec.name, f.read(x));
            l.entries.push_back(std::move(e));
        }
    return l;
}

/// The courses from the list (by `course`, per course the strings in the order of the list); the caller sets scale
/// length and frets.
std::vector<StringCourse> coursesFrom(const List& l)
{
    std::map<int, StringCourse> courses;
    for (const Values& e : l.entries)
    {
        SetString x;
        for (const Field<SetString>& f : setFields())
            if (const Value* w = e.find(f.spec.name)) f.set(x, *w);
        StringCourse& c = courses[x.course];
        c.openNote = x.openNote;
        c.bridgeKey = x.openNote;  // GS-4-2 a: until `bridgeKeys` (comes later in the table) says otherwise
        CourseString cs;
        cs.values = {x.tension, x.mass, x.bendingStiffness, x.lossBending, x.lossInner, x.lossAir, x.diameter, x.density};
        cs.octave = x.octave;
        cs.lengthFactor = x.lengthFactor;
        c.strings.push_back(cs);
    }
    std::vector<StringCourse> v;
    for (auto& [_, c] : courses) v.push_back(std::move(c));
    return v;
}

/// GS-4-2 a: an entry of the list `bridgeKeys` — the course and the key of its bridge point on the body.
struct BridgePoint
{
    int course = 0;
    int key = 40;
};

const std::vector<Field<BridgePoint>>& bridgePointFields()
{
    static const std::vector<Field<BridgePoint>> f = {
        integer<BridgePoint>("course", "Course (from the lowest, as the app counts strings)", "", "", 0, 31, &BridgePoint::course),
        integer<BridgePoint>("bridgeKey", "Bridge point of the body (its key)", "", "MIDI", kKeyRangeMin, kKeyRangeMax, &BridgePoint::key),
    };
    return f;
}

List bridgePointsAsList(const StringSet& stringSet)
{
    List l;
    for (std::size_t c = 0; c < stringSet.courses.size(); ++c)
    {
        const BridgePoint x{static_cast<int>(c), stringSet.courses[c].bridgeKey};
        Values e;
        for (const Field<BridgePoint>& f : bridgePointFields()) e.fields.emplace_back(f.spec.name, f.read(x));
        l.entries.push_back(std::move(e));
    }
    return l;
}

/// Sets the bridge points of the named courses; a course without an entry is attached at its open string (from
/// `stringSet`).
void bridgePointsFrom(const List& l, StringSet& stringSet)
{
    for (const Values& e : l.entries)
    {
        BridgePoint x;
        for (const Field<BridgePoint>& f : bridgePointFields())
            if (const Value* w = e.find(f.spec.name)) f.set(x, *w);
        if (x.course >= 0 && static_cast<std::size_t>(x.course) < stringSet.courses.size()) stringSet.courses[static_cast<std::size_t>(x.course)].bridgeKey = x.key;
    }
}

/// All values of the performance in the order of the table (group by group), except the reference.
const std::vector<Field<PluckPerformance>>& fields()
{
    static const std::vector<Field<PluckPerformance>> f = [] {
        std::vector<Field<PluckPerformance>> v = {
            integer<PluckPerformance>(kNameNoteMin, "Lowest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &PluckPerformance::noteMin),
            integer<PluckPerformance>(kNameNoteMax, "Highest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &PluckPerformance::noteMax),
            curve("stringLength", "String length per key", "Strings", "m", 0.01, 10.0, Scale::Linear, &PluckPerformance::length),
            curve("stringTension", "String tension per key", "Strings", "N", 0.1, 5000.0, Scale::Linear, &PluckPerformance::tension),
            curve("stringMass", "Mass per length per key", "Strings", "kg/m", 1e-7, 1.0, Scale::Linear, &PluckPerformance::mass),
            curve("bendingStiffness", "Bending stiffness EI per key", "Strings", "N m²", 0.0, 1.0, Scale::Linear, &PluckPerformance::bendingStiffness),
            curve("lossBending", "Loss factor of bending η_B per key", "Strings", "", 0.0, 1.0, Scale::Linear, &PluckPerformance::lossBending),
            curve("lossInternal", "Internal loss η_F per key (Valette)", "Strings", "", 0.0, 1.0, Scale::Linear, &PluckPerformance::lossInner),
            curve("lossAir", "Air loss η_A per key (Valette)", "Strings", "1/s", 0.0, 100.0, Scale::Linear, &PluckPerformance::lossAir),
            curve("stringDiameter", "Diameter per key (monofilament; 0 = Valette)", "Strings", "m", 0.0, 0.01, Scale::Linear,
                  &PluckPerformance::diameter),
            curve("stringDensity", "Density per key (monofilament)", "Strings", "kg/m³", 0.0, 30000.0, Scale::Linear, &PluckPerformance::density),
        };
        Field<PluckPerformance> stringSet{spec(kStringSet, "String set", "Strings", ValueKind::List),
                             [](const PluckPerformance& s) { return Value{setAsList(s.stringSet)}; },
                             [](PluckPerformance& s, const Value& w) {
                                 if (const List* l = std::get_if<List>(&w)) s.stringSet.courses = coursesFrom(*l);
                             }};
        for (const Field<SetString>& e : setFields())
        {
            ParameterSpec a = e.spec;
            a.defaultValue = e.read(SetString{});
            stringSet.spec.fields.push_back(std::move(a));
        }
        stringSet.spec.entriesMin = 0;
        stringSet.spec.entriesMax = 64;
        v.push_back(std::move(stringSet));
        // GS-4-2 a (S261): after `stringSet` (which sets the bridge points to the open strings), not in the
        // dependencies of the round-trip table
        Field<PluckPerformance> bridge{spec(kBridgePoints, "Bridge point per course", "Strings", ValueKind::List),
                             [](const PluckPerformance& s) { return Value{bridgePointsAsList(s.stringSet)}; },
                             [](PluckPerformance& s, const Value& w) {
                                 if (const List* l = std::get_if<List>(&w)) bridgePointsFrom(*l, s.stringSet);
                             }};
        for (const Field<BridgePoint>& e : bridgePointFields())
        {
            ParameterSpec a = e.spec;
            a.defaultValue = e.read(BridgePoint{});
            bridge.spec.fields.push_back(std::move(a));
        }
        bridge.spec.entriesMin = 0;
        bridge.spec.entriesMax = 64;
        v.push_back(std::move(bridge));
        v.push_back(Field<PluckPerformance>{spec("scaleLength", "Scale length", "Strings", ValueKind::Number, "m", 0.0, 2.0),
                                    [](const PluckPerformance& s) { return Value{s.stringSet.scaleLength}; },
                                    [](PluckPerformance& s, const Value& w) {
                                        if (const auto* d = std::get_if<double>(&w)) s.stringSet.scaleLength = *d;
                                    }});
        v.push_back(Field<PluckPerformance>{spec("frets", "Frets", "Strings", ValueKind::Integer, "", 0, 36),
                                    [](const PluckPerformance& s) { return Value{static_cast<std::int64_t>(s.stringSet.frets)}; },
                                    [](PluckPerformance& s, const Value& w) {
                                        if (const auto* g = std::get_if<std::int64_t>(&w)) s.stringSet.frets = static_cast<int>(*g);
                                    }});
        // 34k-8b (ZG2 a): without frets — for the planning of the app (string set), not for the round-trip table
        // (`kFretless` is not in its dependencies)
        v.push_back(Field<PluckPerformance>{spec(kFretless, "Fretless", "Strings", ValueKind::Switch),
                                    [](const PluckPerformance& s) { return Value{s.stringSet.fretless}; },
                                    [](PluckPerformance& s, const Value& w) {
                                        if (const auto* b = std::get_if<bool>(&w)) s.stringSet.fretless = *b;
                                    }});
        Field<PluckPerformance> mechanism{spec(kMechanism, "Pedals that shorten the strings", "Strings", ValueKind::Choice),
                                 [](const PluckPerformance& s) { return Value{std::string(s.hasPedals ? kChoiceHarp : kChoiceNone)}; },
                                 [](PluckPerformance& s, const Value& w) {
                                     if (const auto* t = std::get_if<std::string>(&w)) s.hasPedals = *t == kChoiceHarp;
                                 }};
        mechanism.spec.choices = {std::string(kChoiceNone), std::string(kChoiceHarp)};
        v.push_back(std::move(mechanism));
        v.push_back(curve("pluckPoint", "Plucking point per key (from the bridge)", "Pluck", "m", 0.001, 5.0, Scale::Linear, &PluckPerformance::pluckPoint));
        Field<PluckPerformance> choice{spec(kForceChoice, "Pluck by", "Pluck", ValueKind::Choice),
                             [](const PluckPerformance& s) { return Value{std::string(s.forceGiven ? kChoiceForce : kChoiceDisplacement)}; },
                             [](PluckPerformance& s, const Value& w) {
                                 if (const auto* t = std::get_if<std::string>(&w)) s.forceGiven = *t == kChoiceForce;
                             }};
        choice.spec.choices = {std::string(kChoiceDisplacement), std::string(kChoiceForce)};
        v.push_back(std::move(choice));
        v.push_back(number<PluckPerformance>("pluckDisplacement", "Displacement at release (level 0)", "Pluck", "m", 1e-6, 0.05, &PluckPerformance::displacement));
        v.push_back(curve("pluckForce", "Force at release per key (level 0)", "Pluck", "N", 1e-4, 1000.0, Scale::Logarithmic, &PluckPerformance::force));
        v.push_back(number<PluckPerformance>("levelPerStep", "Displacement or force per level", "Pluck", "dB/dB", 0.0, 2.0, &PluckPerformance::levelPerVelocityLevel));
        v.push_back(number<PluckPerformance>("tiltPerStep", "Tilt per level around 1 kHz", "Pluck", "dB/oct/dB", -1.0, 1.0, &PluckPerformance::tiltPerVelocityLevel));
        v.push_back(number<PluckPerformance>("pluckAngle", "Angle at release", "Pluck", "°", 0.0, 90.0, &PluckPerformance::angleDegrees));
        v.push_back(number<PluckPerformance>("fingerWidth", "Width of finger or plectrum", "Pluck", "m", 0.0, 0.05, &PluckPerformance::width));
        v.push_back(number<PluckPerformance>("releaseSpeed", "Speed at release (level 0)", "Pluck", "m/s", 0.0, 20.0, &PluckPerformance::tempo));
        v.push_back(number<PluckPerformance>("dampingTime", "Damping at the end of the note (−60 dB)", "Pluck", "s", 1e-3, 10.0, &PluckPerformance::dampS));
        // 34k-8c (ZG3 b): the left hand — slide and vibrato with a string set (harp and harpsichord do not read them)
        v.push_back(number<PluckPerformance>("slideTime", "Slide time per semitone", "Left hand", "ms", kGlideMsMin, kGlideMsMax, &PluckPerformance::glideMsPerSemitone));
        v.push_back(number<PluckPerformance>("slideLoss", "Slide: loss at the end of the string per slide", "Left hand", "dB", 0.0, 20.0, &PluckPerformance::slideLossDb));
        v.push_back(number<PluckPerformance>("vibratoRate", "Vibrato rate", "Left hand", "Hz", 0.1, 20.0, &PluckPerformance::vibratoHz));
        v.push_back(number<PluckPerformance>("vibratoOnset", "Vibrato onset", "Left hand", "ms", 0.0, 1000.0, &PluckPerformance::vibratoOnsetMs));
        // 34k-8d: the articulations with a string set (harp and harpsichord do not read them); not in the dependencies
        // of the round-trip table
        v.push_back(number<PluckPerformance>("upLevel", "Up level: offset of the pluck level against down", "Articulation", "dB", -40.0, 0.0, &PluckPerformance::toLevelDb));
        v.push_back(number<PluckPerformance>("palmMute", "Palm mute (rho = Mute²)", "Articulation", "", 0.0, 3.0, &PluckPerformance::palmMute));
        v.push_back(number<PluckPerformance>("palmMuteFrom", "Palm mute: hand from (from the bridge)", "Articulation", "m", 0.0, 0.2, &PluckPerformance::palmMuteFrom));
        v.push_back(number<PluckPerformance>("palmMuteTo", "Palm mute: hand to (from the bridge)", "Articulation", "m", 0.0, 0.2, &PluckPerformance::palmMuteTo));
        v.push_back(number<PluckPerformance>("harmonicTouch", "Harmonic: finger on the node (rho = R / z0)", "Articulation", "", 0.0, 10.0, &PluckPerformance::flageoletPressure));
        v.push_back(number<PluckPerformance>("harmonicPadWidth", "Harmonic: width of the fingertip", "Articulation", "m", 0.0, 0.05, &PluckPerformance::flageoletFingertipWidth));
        v.push_back(curve("action", "Action per open string (above the fret plane at the reference fret)", "Articulation", "m", 0.0, 0.02, Scale::Linear,
                          &PluckPerformance::stringAction));
        v.push_back(number<PluckPerformance>("actionNut", "Action at the nut (above the fret plane)", "Articulation", "m", 0.0, 0.005, &PluckPerformance::stringActionNut));
        v.push_back(number<PluckPerformance>("actionAt", "Action measured at", "Articulation", "semitones", 1.0, 24.0, &PluckPerformance::stringActionAt));
        v.push_back(number<PluckPerformance>("legatoSpeed", "Hammer-on: speed of the finger", "Articulation", "m/s", 0.01, 20.0, &PluckPerformance::legatoTempo));
        v.push_back(number<PluckPerformance>("tapSpeed", "Tapping: speed of the finger", "Articulation", "m/s", 0.01, 20.0, &PluckPerformance::tappingTempo));
        v.push_back(number<PluckPerformance>("pullOffDepth", "Pull-off: displacement at the old fret", "Articulation", "m", 0.0, 0.01, &PluckPerformance::pullOffDepth));
        v.push_back(number<PluckPerformance>("pullOffAngle", "Pull-off: angle against the soundboard normal", "Articulation", "°", 0.0, 90.0, &PluckPerformance::pullOffAngle));
        Field<PluckPerformance> sympathetic{spec(kSympatheticResonance, "Sympathetic strings", "Sympathetic strings", ValueKind::Choice),
                            [](const PluckPerformance& s) { return Value{std::string(kSympatheticResonanceChoices[static_cast<std::size_t>(s.sympatheticResonance)])}; },
                            [](PluckPerformance& s, const Value& w) {
                                if (const auto* t = std::get_if<std::string>(&w))
                                    for (std::size_t i = 0; i < std::size(kSympatheticResonanceChoices); ++i)
                                        if (*t == kSympatheticResonanceChoices[i]) s.sympatheticResonance = static_cast<SympatheticResonance>(i);
                            }};
        for (const std::string_view w : kSympatheticResonanceChoices) sympathetic.spec.choices.emplace_back(w);
        v.push_back(std::move(sympathetic));
        // LS3-2-2 a (S254): the limit of the coupling of the sympathetic strings to the body
        v.push_back(number<PluckPerformance>("sympatheticModesUpTo", "Sympathetic strings: body modes up to (20000 = all)", "Sympathetic strings", "Hz", 500.0,
                                    kSympatheticAllHz, &PluckPerformance::sympatheticToHz));
        static constexpr std::string_view kPedalTitles[] = {"C", "D", "E", "F", "G", "A", "B"};
        for (std::size_t i = 0; i < std::size(kPedalNames); ++i)
            v.push_back(Field<PluckPerformance>{spec(kPedalNames[i], std::string(kPedalTitles[i]) + " (−1 flat, 0 natural, +1 sharp)", "Pedals", ValueKind::Integer, "", -1, 1),
                                        [i](const PluckPerformance& s) { return Value{static_cast<std::int64_t>(s.pedals[i])}; },
                                        [i](PluckPerformance& s, const Value& w) {
                                            if (const auto* g = std::get_if<std::int64_t>(&w)) s.pedals[i] = std::clamp(static_cast<int>(*g), -1, 1);
                                        }});
        v.push_back(number<PluckPerformance>("knockImpulse", "Impulse on the soundboard (level 0; 0 = none)", "Key knock", "N s", 0.0, 1.0, &PluckPerformance::impulseMomentum));
        v.push_back(number<PluckPerformance>("knockWidth", "Width (standard deviation)", "Key knock", "s", 1e-4, 0.01, &PluckPerformance::impulseWidth));
        v.push_back(number<PluckPerformance>("knockPerStep", "Impulse per level", "Key knock", "dB/dB", 0.0, 4.0, &PluckPerformance::impulsePerVelocityLevel));
        // S304 (GZ12 a, RG1 a to RG3 a): the registers of the harpsichord; the switches carry the names of their lanes
        Field<PluckPerformance> reg{spec(kRegisterChoice, "Registers and manuals", "Registers", ValueKind::Choice),
                            [](const PluckPerformance& s) { return Value{std::string(s.hasRegisters ? kChoiceHarpsichord : kChoiceNone)}; },
                            [](PluckPerformance& s, const Value& w) {
                                if (const auto* t = std::get_if<std::string>(&w)) s.hasRegisters = *t == kChoiceHarpsichord;
                            }};
        reg.spec.choices = {std::string(kChoiceNone), std::string(kChoiceHarpsichord)};
        v.push_back(std::move(reg));
        v.push_back(integer<PluckPerformance>(kRegisterNames[0], "8' back drawn (lower manual)", "Registers", "", 0, 1, &PluckPerformance::eightBack));
        v.push_back(integer<PluckPerformance>(kRegisterNames[1], "8' front drawn (upper manual)", "Registers", "", 0, 1, &PluckPerformance::eightFront));
        v.push_back(integer<PluckPerformance>(kRegisterNames[2], "4' drawn (lower manual)", "Registers", "", 0, 1, &PluckPerformance::fourFoot));
        v.push_back(integer<PluckPerformance>(kRegisterNames[3], "Coupler: the lower manual plays the upper too", "Registers", "", 0, 1, &PluckPerformance::coupler));
        v.push_back(number<PluckPerformance>("frontOffset", "8' front: plucks farther from the nut by", "Registers", "m", 0.0, 0.1, &PluckPerformance::frontOffset));
        v.push_back(number<PluckPerformance>("frontDetune", "8' front: detuning against the back", "Registers", "cents", -20.0, 20.0, &PluckPerformance::frontCent));
        v.push_back(number<PluckPerformance>("fourForce", "4': force against the 8' of the key", "Registers", "dB", -40.0, 12.0, &PluckPerformance::fourForceDb));
        v.push_back(curve("fourPluckPoint", "4': plucking point per key (from the bridge)", "Registers", "m", 0.001, 5.0, Scale::Linear, &PluckPerformance::fourPluckPoint));
        v.push_back(curve("fourLength", "4': string length per key", "Registers", "m", 0.01, 10.0, Scale::Linear, &PluckPerformance::fourLength));
        v.push_back(curve("fourTension", "4': string tension per key", "Registers", "N", 0.1, 5000.0, Scale::Linear, &PluckPerformance::fourTension));
        v.push_back(curve("fourMass", "4': mass per length per key", "Registers", "kg/m", 1e-7, 1.0, Scale::Linear, &PluckPerformance::fourMass));
        v.push_back(curve("fourStiffness", "4': bending stiffness EI per key", "Registers", "N m²", 0.0, 1.0, Scale::Linear, &PluckPerformance::fourBendingStiffness));
        v.push_back(curve("fourLossBending", "4': loss factor of bending η_B per key", "Registers", "", 0.0, 1.0, Scale::Linear, &PluckPerformance::fourLossBending));
        v.push_back(curve("fourDiameter", "4': diameter per key", "Registers", "m", 0.0, 0.01, Scale::Linear, &PluckPerformance::fourDiameter));
        v.push_back(curve("fourDensity", "4': density per key", "Registers", "kg/m³", 0.0, 30000.0, Scale::Linear, &PluckPerformance::fourDensity));
        Field<PluckPerformance> tension{spec(kBuffStop, "Buff stop (lute stop)", "Buff stop", ValueKind::Choice),
                            [](const PluckPerformance& s) { return Value{std::string(s.buffStop ? kChoiceOn : kChoiceOff)}; },
                            [](PluckPerformance& s, const Value& w) {
                                if (const auto* t = std::get_if<std::string>(&w)) s.buffStop = *t == kChoiceOn;
                            }};
        tension.spec.choices = {std::string(kChoiceOff), std::string(kChoiceOn)};
        v.push_back(std::move(tension));
        v.push_back(number<PluckPerformance>("buffResistance", "Resistance of the pad", "Buff stop", "N s/m", 0.01, 10000.0, &PluckPerformance::feltResistance));
        v.push_back(number<PluckPerformance>("buffDistance", "Distance from the nut", "Buff stop", "m", 1e-5, 0.005, &PluckPerformance::feltDistance));
        Field<PluckPerformance> roundTrip{roundTripTableSpec(),
                               [](const PluckPerformance& s) { return Value{roundTripTableList(s.roundTrip)}; },
                               [](PluckPerformance& s, const Value& w) {
                                   if (const List* l = std::get_if<List>(&w)) s.roundTrip = roundTripTableEntries(*l);
                               }};
        roundTrip.spec.group = "Tunable";
        v.push_back(std::move(roundTrip));
        Field<PluckPerformance> fourFoot{roundTripTableSpec(),
                             [](const PluckPerformance& s) { return Value{roundTripTableList(s.fourRoundTrip)}; },
                             [](PluckPerformance& s, const Value& w) {
                                 if (const List* l = std::get_if<List>(&w)) s.fourRoundTrip = roundTripTableEntries(*l);
                             }};
        fourFoot.spec.name = std::string(kFourFootTable);
        fourFoot.spec.title = "Loop filter table of the 4' strings";
        fourFoot.spec.origin = "tuned from the 4' strings like the loop filter table, per key; empty without registers (RG1 a)";
        fourFoot.spec.group = "Tunable";
        fourFoot.spec.entriesMin = 0;
        v.push_back(std::move(fourFoot));
        return v;
    }();
    return f;
}

/// Evidence level and origin of the defaults that are not curves (table-wide, the text names the five instruments).
void evidence(ParameterSpec& a)
{
    const auto set = [&](EvidenceLevel b, std::string h) {
        a.evidenceLevel = b;
        a.origin = std::move(h);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax)
        set(EvidenceLevel::Source, "harpsichord FF–f3 (Taskin 1769), concert harp the keys with a bridge point 25–104 (KQ22 a), guitar, lute, "
                                  "oud from the lowest open string to the highest fret of the highest");
    else if (n == kStringSet || n == "scaleLength" || n == "frets")
        set(EvidenceLevel::Source, "guitar: Woodhouse et al. 2012 Tab. I set (a) nylon, scale 650 mm, 19 frets; lute: 8 courses in G after "
                                  "Woodhouse & Lynch-Aird 2019 Tab. II, 625 mm, 12 frets, unison ±2 cent; oud: D'Addario EJ95A, 600 mm "
                                  "(assumption), 12 frets, unison ±1.5 cent (GZ1-1 a, KQ4 a, KQ5 a); empty for harp and harpsichord");
    else if (n == kBridgePoints)
        set(EvidenceLevel::Calculation, "the bridge point of the body each course hangs on: its open string in standard tuning; a retuned "
                                    "string stays at the place of its string (guitar in D: the sixth at the bridge point of E2, "
                                    "GS-4-2 a); empty for harp and harpsichord");
    else if (n == kForceChoice)
        set(EvidenceLevel::Source, "the harpsichord's plectrum releases at a force, not a displacement (GZ13 a, Perng 2011); the others by "
                                  "displacement");
    else if (n == kSympatheticResonance)
        set(EvidenceLevel::Calculation, "strings that are not played but hang on the body: guitar, lute, oud the other strings of the set, "
                                    "open; harp the strings that sound 0, 5 or 7 semitones (modulo 12) from the note under the pedals (GZ8 a, PD2 a: "
                                    "within 0.40 LU and 1.1 dB of all 46); "
                                    "harpsichord the strings of the key whose stop is off, damped with the note (GZ8 a, RG1 a)");
    else if (n == "pluckDisplacement")
        set(EvidenceLevel::Source, "guitar 4 mm at 16 cm (Pavlidou 1997 after Scherrer 2013 Tab. 2.1, GZ6 a); lute, oud 4 mm (transferred from "
                                  "the guitar, LI3 a); "
                                  "harp 4 mm (Chadefaux et al. 2012)");
    else if (n == "levelPerStep")
        set(EvidenceLevel::Measured, "guitar 1 (GZ6 a, Iowa MIS); harp 1 (ZD1 a, ZD1-1 a: VCSL f against mf); lute, oud 1 (transferred, "
                                    "ZD2 a); harpsichord 1/18 — 1 dB less down to pp (GZ10 a)");
    else if (n == "tiltPerStep")
        set(EvidenceLevel::Measured, "guitar 0.16 dB per octave per dB level around 1 kHz (GZ6 a, fitted to Iowa MIS); lute, oud 0.16 "
                                    "(transferred, ZD2 a); harp 0 (ZD1-1 a: VCSL, not separable from 0, k −0.15 … +0.06); harpsichord 0");
    else if (n == "pluckAngle")
        set(EvidenceLevel::Source, "harpsichord 20° (Chadefaux et al. 2013 Tab. 1: 20 ± 1° fast); harp 25° (Chadefaux et al. 2012); guitar, "
                                  "lute, oud 30° (rest/free stroke after Scherrer & Depalle)");
    else if (n == "fingerWidth")
        set(EvidenceLevel::Source, "7.5 mm (Woodhouse 2012) for guitar, lute, oud, harp; harpsichord 3 mm (plectrum, assumption)");
    else if (n == "releaseSpeed")
        set(EvidenceLevel::Source, "harp 2 m/s at release (Chadefaux et al. 2012), as a distributed impulse over the triangle; the others 0");
    else if (n == kMechanism)
        set(EvidenceLevel::Source, "concert harp: seven pedals, each string in flat, natural or sharp (PD1 a); none for the others");
    else if (a.group == "Pedals")
        set(EvidenceLevel::Open, "the pedal diagram, fixed for the note: which string plays the key and how the others are tuned (PD2 a, PD3 a); "
                                 "C major unless set");
    else if (n == "knockImpulse")
        set(EvidenceLevel::Measured, "harpsichord 3.8 mN s at ff at the bridge point of the key, vertical (GZ10 a, KQ30 a, KQ75 a: fitted to "
                                    "VCSL recordings, 30–300 Hz in the first 0.2 s, range 1.3–5.4 mN s); place and shape assumed; others 0");
    else if (n == "knockWidth")
        set(EvidenceLevel::Open, "0.4 ms, a Gaussian around the release (assumption, GZ10 a)");
    else if (n == "knockPerStep")
        set(EvidenceLevel::Source, "10 dB less per step ff, mf, pp = level 0, −9, −18 (Penttinen 2006, body modes below 300 Hz; GZ10 a)");
    else if (n == kRegisterChoice)
        set(EvidenceLevel::Source, "harpsichord two 8' and one 4' on two manuals, the disposition of the Taskin 1769 (GZ12 a, RG1 a, RG2 a); the others none");
    else if (n == kRegisterNames[0] || n == kRegisterNames[1] || n == kRegisterNames[2] || n == kRegisterNames[3])
        set(EvidenceLevel::Open, "what is drawn unless a track says otherwise: 8' back alone, coupled (RG1 a, RG2 a); the strings of a stop that is "
                                 "off vibrate along when the key lifts their dampers (GZ8 a)");
    else if (n == "frontOffset")
        set(EvidenceLevel::Open, "29 mm: two rows of jacks 14.5 mm apart, the 4' between (assumption; no plucking point of the second 8' is documented "
                                 "for a French instrument, RG3 a)");
    else if (n == "frontDetune")
        set(EvidenceLevel::Open, "−2 cents, two 8' never beat at exactly zero (assumption, S200: ±1 cent)");
    else if (n == "fourForce")
        set(EvidenceLevel::Source, "−6.4 dB: fitted to the sound level of a copy after Ruckers, 4' 2 dB(A) below the 8', both 2 dB(A) above (Fletcher & "
                                  "Beebe 2010 p. 132–133; computed −1.9 / +2.2 dB(A), RG3 a); weighed at the key −4.9 dB (Di Veroli 2012)");
    else if (n == kBuffStop || n == "buffResistance" || n == "buffDistance")
        set(EvidenceLevel::Measured, "harpsichord: a pad at the nut, 40 N s/m at 0.5 mm for every key (GZ11 a: fitted to the English harpsichord "
                                    "of VCSL, lute against normal, 27 keys — level, early decay, pitch); off unless drawn");
    else if (n == "dampingTime")
        set(EvidenceLevel::Open, "a damper at the nut brings the string down by 60 dB in this time (ZN1 a): harpsichord 60 ms, harp "
                                 "150 ms, the others 80 ms (the values of the former IC model, open)");
    else if (n == "slideTime")
        set(EvidenceLevel::Open, "20 ms per semitone, the default slide time of the string layer (S-L10 a); with frets the hand rests 43 % "
                                 "of each fret step (S-L9 a, measured); ZG3 b");
    else if (n == "slideLoss")
        set(EvidenceLevel::Measured, "2 dB per slide as a resistance at the end of the string over the glide, a sin² bell (ZG8 a, GW1 a): fitted "
                                    "to electric guitars (S136: −1.7 / −2.1 / −2.6 dB already at 5–10 ms, per slide, not per time); the loss of "
                                    "a string at the fingertip is not documented (report 39); for the guitar, lute, oud only");
    else if (n == "vibratoRate" || n == "vibratoOnset")
        set(EvidenceLevel::Open, "5.5 Hz without onset, the default of the vibrato track (SK10 a: the most frequent value of the bundled "
                                 "instruments); the depth comes from the track; ZG3 b");
    else if (n == "sympatheticModesUpTo")
        set(EvidenceLevel::Calculation, "the sympathetic strings couple to the body modes up to this frequency, the plucked string to all (LS3-2 a, "
                                    "LS3-2-1 a): per instrument the lowest of 2, 3, 4 kHz that keeps every measured key within −40 dB of "
                                    "difference energy, 0.02 LU and 0.1 dB in the decay against all modes (test case `InstrumentModels LS3 "
                                    "Messfall`, S254) and that saves at least 20 % of the loop (measured alternately, `LS3-2 Zeit`): harp 2 kHz "
                                    "(saves 26 %); lute (3 kHz saves 7 %), oud (2 kHz saves 15 %) and guitar (4 kHz misses the decay) all "
                                    "(LS3-2-3 a); 20000 = all");
    else if (n == "upLevel")
        set(EvidenceLevel::Open, "0 dB: up plucks as strongly as down, like a lower level when set (ZG6 a, UD1 a: −40 … 0 dB); the angle of an up "
                                 "stroke is mirrored (the component parallel to the soundboard turns its sign). No difference of strength is "
                                 "documented as a number (report 39: oud down louder and sharper, lute thumb on the strong beats — teaching "
                                 "texts); for the guitar, lute, oud only");
    else if (n == "palmMute")
        set(EvidenceLevel::Measured, "0.6, rho = 0.36 over the whole hand (ZG7 a): the default of the string layer, fitted to electric guitars "
                                    "(IDMT-SMT-Guitar, S134); for the guitar, lute, oud only");
    else if (n == "palmMuteFrom" || n == "palmMuteTo")
        set(EvidenceLevel::Open, "the hand lies 20–60 mm from the bridge (ZG7 a: transferred from electric guitars, S134; report 39 gives the "
                                 "place in words only), three points at the middles of three equal parts");
    else if (n == "harmonicTouch")
        set(EvidenceLevel::Measured, "rho 0.3 at the node (ZG5 a, Pakarinen 2005: the finger as a resistance; S134: partials without a node "
                                    "fall 4-6 dB per period on electric guitars); the remainder of the pluck runs on the string with the finger; "
                                    "harp transferred (GS13 a: the heel of the left hand or the knuckle of the right, no measured value found, S259)");
    else if (n == "actionNut" || n == "actionAt")
        set(EvidenceLevel::Source, "guitar 0.41 mm at the nut (Lee 2024 S. 7: 0.2 mm over fret 1 when stopped at fret 2; own calculation), action "
                                  "measured at fret 12 (Lee 2024); lute at fret 9 (Vorreiter), nut transferred from the guitar (assumption); oud "
                                  "1.0 mm at the nut and the action at the body joint (Aydin-Tutak workshop), the joint at the fifth (assumption: "
                                  "neck one third of the scale) — ZG8 a, ZG9 a, report 39");
    else if (n == "legatoSpeed" || n == "tapSpeed")
        set(EvidenceLevel::Measured, "2.6 m/s: the end of the string moves by the action h in h / v towards the soundboard; fitted at the core to "
                                    "the jump of the level of the bridge force after a hammer-on in the measurement of S136 (Mitsou 2023, distorted, "
                                    "lower bound: median +3.3 dB) — ZG8 a, ZG11 a, LI2 a, LI4 a");
    else if (n == "pullOffDepth" || n == "pullOffAngle")
        set(EvidenceLevel::Measured, "a pluck at the old fret, 1.7 mm at 60° (fitted to the jump after a pull-off in S136, +2.7 dB as a lower bound; "
                                    "at the core +4.3 dB, every depth lies above because the resting new piece carries the jump; the angle is an "
                                    "assumption) — ZG8 a, ZG11 a");
    else if (n == "harmonicPadWidth")
        set(EvidenceLevel::Open, "10 mm, a Gaussian low-pass of the projected pluck like the finger width (ZG5 a (3); assumption, report 39 "
                                 "gives no width); harp the same (GS13 a: heel of the hand or knuckle, no measured width found, S259)");
    else
        set(EvidenceLevel::Open, "open");
}

/// QM1 a: the sources of a value without a curve in a preset, otherwise our own default.
std::vector<std::string> sourcesIn(const Preset& v, std::string_view name)
{
    for (const auto& [n, q] : v.sources)
        if (n == name) return q;
    return {"lumiviz"};
}

ParameterTable buildTable(const Preset& templateValue)
{
    const PluckPerformance& defaultValue = templateValue.performance;
    ParameterTable t;
    t.core = std::string(kCoreName);
    t.title = "Plucked string";
    t.algorithmVersion = kAlgorithmVersion;
    t.noteMin = kKeyRangeMin;
    t.noteMax = kKeyRangeMax;
    for (const std::string_view g : kGroups) t.groups.emplace_back(g);
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    std::vector<std::string> stringNames;  // what the table of the round-trip filter is tuned from: the strings
    std::vector<std::string> fourFootNames;    // and those of the 4' (S304)
    for (const std::string& group : t.groups)
        for (const Field<PluckPerformance>& f : fields())
            if (f.spec.group == group)
            {
                ParameterSpec a = f.spec;
                if (a.name == kRoundTripTable)
                {
                    a.tuned = true;
                    a.dependsOn = stringNames;
                }
                else if (a.name == kFourFootTable)
                {
                    a.tuned = true;
                    a.dependsOn = fourFootNames;
                }
                else
                {
                    const Value value = f.read(defaultValue);
                    a.defaultValue = value;
                    if (a.kind != ValueKind::Curve) evidence(a);
                    else if (const Curve* k = std::get_if<Curve>(&value))
                    {
                        a.evidenceLevel = k->evidenceLevel;
                        a.origin = k->origin;
                    }
                    a.sources = sourcesIn(templateValue, a.name);
                    a.definesSound = a.name != kNameNoteMin && a.name != kNameNoteMax;
                    // 34k-8b: fretless tunes nothing; GS-4-2 a: neither does the bridge point (the table computes with
                    // a rigid bridge)
                    if (a.group == "Strings" && a.name != kFretless && a.name != kBridgePoints) stringNames.push_back(a.name);
                    if (a.name == kNameNoteMin || a.name == kNameNoteMax || a.name == kRegisterChoice ||
                        (a.group == "Registers" && a.kind == ValueKind::Curve && a.name != "fourPluckPoint"))
                        fourFootNames.push_back(a.name);
                }
                t.values.push_back(std::move(a));
            }
    ParameterSpec reference = spec(kReference, "Output reference", "Output", ValueKind::Number, "", 1e-12, 1e12);
    reference.defaultValue = 1.0;
    reference.evidenceLevel = EvidenceLevel::Calculation;
    reference.origin = "normiere: peak 0.5 of the force at a rigid bridge at the middle key of the instrument, level 0, held 1 s "
                     "(IK2-10 a)";
    reference.definesSound = false;
    t.values.push_back(std::move(reference));
    t.referenceValue = std::string(kReference);
    return t;
}

/// A rigid bridge with one bridge point (without a body in the job).
const Bridge& rigidBridge(int key, Bridge& store)
{
    store = Bridge{};
    store.points.push_back({key, {}, 0.0});
    return store;
}

}  // namespace

namespace
{

/// QM1 a (S243, 34k-9): the sources of the values without a curve per instrument — the keys to the texts in `evidence`;
/// whatever is missing here names our own default (`lumiviz`). Values from recordings are figures that LumiViz has
/// measured (QL1 a).
using Q = std::vector<std::string>;

SourcesPerValue sourcesHarpsichord()
{
    return {{std::string(kNameNoteMin), Q{"diveroli2011"}}, {std::string(kNameNoteMax), Q{"diveroli2011"}},
            {std::string(kForceChoice), Q{"perng2011"}},    {"levelPerStep", Q{"vcsl-zupf"}},
            {"pluckAngle", Q{"chadefaux2013"}},             {"knockImpulse", Q{"vcsl-zupf"}},
            {"knockPerStep", Q{"penttinen2006"}},           {std::string(kBuffStop), Q{"vcsl-zupf"}},
            {"buffResistance", Q{"vcsl-zupf"}},             {"buffDistance", Q{"vcsl-zupf"}},
            {std::string(kRegisterChoice), Q{"diveroli2011"}}, {"fourForce", Q{"fletcher-beebe2010", "lumiviz"}}};
}

SourcesPerValue sourcesHarp()
{
    return {{std::string(kNameNoteMin), Q{"bell1988"}}, {std::string(kNameNoteMax), Q{"bell1988"}},
            {"pluckDisplacement", Q{"chadefaux2012"}},    {"levelPerStep", Q{"vcsl-zupf"}},
            {"tiltPerStep", Q{"vcsl-zupf"}},              {"pluckAngle", Q{"chadefaux2012"}},
            {"fingerWidth", Q{"woodhouse2012"}},          {"releaseSpeed", Q{"chadefaux2012"}}};
}

/// Guitar, lute, oud share pluck and left hand (transferred, ZD2 a, LI3 a); the set and the string action per instrument.
SourcesPerValue sourcesWithSet(const Q& stringSet, const Q& placement)
{
    return {{std::string(kNameNoteMin), stringSet},
            {std::string(kNameNoteMax), stringSet},
            {std::string(kStringSet), stringSet},
            {"scaleLength", stringSet},
            {"frets", stringSet},
            {"pluckDisplacement", Q{"pavlidou1997", "scherrer2013"}},
            {"levelPerStep", Q{"iowa-mis-gitarre"}},
            {"tiltPerStep", Q{"iowa-mis-gitarre"}},
            {"pluckAngle", Q{"scherrer2013"}},
            {"fingerWidth", Q{"woodhouse2012"}},
            {"slideTime", Q{"idmt-smt-guitar"}},
            {"slideLoss", Q{"idmt-smt-guitar"}},
            {"palmMute", Q{"idmt-smt-guitar"}},
            {"harmonicTouch", Q{"pakarinen2005", "idmt-smt-guitar"}},
            {"actionNut", placement},
            {"actionAt", placement},
            {"legatoSpeed", Q{"mitsou2023"}},
            {"tapSpeed", Q{"mitsou2023"}},
            {"pullOffDepth", Q{"mitsou2023"}},
            {"pullOffAngle", Q{"mitsou2023", "lumiviz"}}};
}

/// The oud: the set after D'Addario EJ95A, the key range upward to the rosette (GS7-3-1 a, report 49).
SourcesPerValue sourcesOud()
{
    SourcesPerValue q = sourcesWithSet(Q{"daddario-ej95a", "lumiviz"}, Q{"aydin-tutak-oud", "lumiviz"});
    for (auto& [name, sources] : q)
    {
        if (name == kNameNoteMax) sources = Q{"daddario-ej95a", "shaheen-afropop2023", "downing-fomrhi1936", "lumiviz"};
        if (name == "frets") sources = Q{"shaheen-afropop2023", "downing-fomrhi1936", "lumiviz"};
    }
    return q;
}

}  // namespace

const std::vector<Preset>& templates()
{
    static const std::vector<Preset> v = {
        {"harpsichord", "Harpsichord", buildDefaultHarpsichord(), sourcesHarpsichord(), true},
        {"concert_harp", "Concert harp", buildDefaultHarp(), sourcesHarp(), true},
        {"classical_guitar", "Classical guitar", buildDefaultGuitar(), sourcesWithSet(Q{"woodhouse2012"}, Q{"lee2024"}), true},
        // GS-4-1 a (S261): the sixth string in D (Tárrega, *Capricho árabe*), tuned via the tension (EK1 a)
        {"classical_guitar_6d", "Classical guitar (6th in D)", buildDefaultGuitar6D(), sourcesWithSet(Q{"woodhouse2012", "lumiviz"}, Q{"lee2024"}),
         true, "classical_guitar"},
        {"lute", "Lute", buildDefaultLute(), sourcesWithSet(Q{"woodhouse-lynchaird2019", "lumiviz"}, Q{"vorreiter-lute", "lumiviz"}), true},
        {"oud", "Oud", buildDefaultOud(), sourcesOud(), true},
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
        t.info.computePath = ComputePath::Chain;  // 34k-8c (ZG3 b): one tone across the slurred notes
        t.info.velocityLevelInName = true;
        t.info.lanes = {std::string(lane::kBend), std::string(lane::kVibrato)};
        // GS-5-2 (GS12 a): the diagram of the harp over time — one lane per pedal, read at the start of the tone
        // (`diagramFrom`)
        for (const std::string_view name : kPedalNames) t.info.lanes.emplace_back(name);
        // S304 (RG1 a, RG2 a): the registers of the harpsichord, read at the start of the tone (`registersFrom`); only
        // where there are any
        for (const std::string_view name : kRegisterNames) t.info.lanes.emplace_back(name);
        // S304 (sketch approved, Patrik): a register, the coupler, the buff stop are called off and on in their lane
        t.stepNames = [](const Values&, std::string_view lane) {
            if (std::find(std::begin(kRegisterNames), std::end(kRegisterNames), lane) == std::end(kRegisterNames)) return std::vector<std::string>{};
            return std::vector<std::string>{"off", "on"};
        };
        t.readsLane = [](const Values& w, std::string_view lane) {
            // S304: the pedals only with a pedal mechanism — otherwise the app offered them on harpsichord, guitar,
            // lute and oud without effect
            if (std::find(std::begin(kPedalNames), std::end(kPedalNames), lane) != std::end(kPedalNames))
            {
                const Value* mechanism = w.find(kMechanism);
                const auto* kind = mechanism != nullptr ? std::get_if<std::string>(mechanism) : nullptr;
                return kind != nullptr && *kind == kChoiceHarp;
            }
            if (std::find(std::begin(kRegisterNames), std::end(kRegisterNames), lane) == std::end(kRegisterNames)) return true;
            const Value* choice = w.find(kRegisterChoice);
            const auto* text = choice != nullptr ? std::get_if<std::string>(choice) : nullptr;
            return text != nullptr && *text == kChoiceHarpsichord;
        };
        t.info.innerQuantities = {};
        t.info.preparationExpensive = false;
        t.info.bodyOnLayer = false;
        t.info.bridgeInJob = true;  // GZ5 a, GZ7 a
        t.info.fixedRate = kCoreRate;  // RU1 a
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> { return std::make_shared<const PluckCore>(performanceFrom(w)); };
        t.info.stringSet = true;  // 34k-8b (GZ1-1 a, ZG2 a): guitar, lute, oud; harp and harpsichord without
        t.stringSetFrom = [](const Values& w) { return stringSetOf(performanceFrom(w)); };
        return t;
    }();
    return type;
}

Values valuesFrom(const PluckPerformance& performance)
{
    Values w;
    for (const std::string_view group : kGroups)
        for (const Field<PluckPerformance>& f : fields())
            if (f.spec.group == group) w.fields.emplace_back(f.spec.name, f.read(performance));
    w.fields.emplace_back(std::string(kReference), performance.outputReference);
    return w;
}

PluckPerformance performanceFrom(const Values& values)
{
    PluckPerformance s;
    for (const Field<PluckPerformance>& f : fields())
        if (const Value* w = values.find(f.spec.name)) f.set(s, *w);
    if (const Value* w = values.find(kReference))
        if (const auto* d = std::get_if<double>(w)) s.outputReference = *d;
    return s;
}

CoreStringSet stringSetOf(const PluckPerformance& performance)
{
    CoreStringSet k;
    if (!performance.perString()) return k;
    for (const StringCourse& c : performance.stringSet.courses) k.openStrings.push_back(c.openNote);
    k.scaleLength = performance.stringSet.scaleLength;
    k.frets = performance.stringSet.frets;
    k.fretless = performance.stringSet.fretless;
    return k;
}

namespace
{
/// The partial of a note: a flageolet (ZG5 a) with a string set and, since GS-5-4 (GS13 a), on the harp; otherwise 1.
int partialOf(const PluckPerformance& performance, const ChainNote& n)
{
    return performance.perString() || performance.hasPedals ? std::clamp(n.partial, 1, kFlageoletPartialMax) : 1;
}

/// The note of the plucked string: for a flageolet below the sounding pitch by the partial (ZG5 a, GS13 a).
int pluckedNote(const PluckPerformance& performance, const ChainNote& n)
{
    return n.note - static_cast<int>(std::lround(12.0 * std::log2(static_cast<double>(partialOf(performance, n)))));
}
}  // namespace

PluckCore::PluckCore(PluckPerformance performance) : m_performance(std::move(performance)) {}

Frames PluckCore::tail(const ToneJob& job, Frames maximum) const
{
    if (job.notes.empty()) return std::min<Frames>(maximum, 1);
    double modes = 0.0;  // the slowest mode of the bridge until −60 dB
    if (job.bridge)
        for (const Bridge::Mode& m : job.bridge->modes)
            if (m.hz > 0.0 && m.loss > 0.0) modes = std::max(modes, std::log(1000.0) / (std::numbers::pi * m.hz * m.loss));
    double s = kPreRoll + m_performance.dampS + modes + 0.02;
    if (job.bridge)  // NF1 a: the sympathetic strings ring out freely (GS-5-2: under the diagram of the job)
        for (const FreeString& f : freeStrings(m_performance, pluckedNote(m_performance, job.notes.front()), job.notes.front().stringIndex, false,
                                               capoFrom(m_performance, job.notes.front()), diagramFrom(m_performance, job)))
            if (const Bridge::Point* p = job.bridge->pointFor(f.bridgeKey)) s = std::max(s, kPreRoll + freeToSilence(f, *job.bridge, *p));
    return std::clamp<Frames>(static_cast<Frames>(std::ceil(s * job.rate)), 1, std::max<Frames>(1, maximum));
}

namespace
{
/// The job for the loop for a note: the plucked strings, the sympathetic ones, the bridge points and their keys.
struct NoteAtBridge
{
    LoopJob job;
    std::vector<int> keys;
    std::vector<int> bridges;  ///< per bridge point the bridge (S304: 1 = the 4' bridge); shorter = 0
    Frames start = 0;
    bool silent = true;  ///< no note, or one that does not work
    std::vector<double> rest;  ///< 34k-8d-2: the remainder of the flageolet at the bridge point of the note (index 0),
                               ///< per frame from the start
    Bridge starr;         ///< without a body in the job; `job.bridge` then points here
    std::shared_ptr<const Bridge> body;

    NoteAtBridge() = default;
    NoteAtBridge(const NoteAtBridge&) = delete;  // `job` points into `starr`
    NoteAtBridge& operator=(const NoteAtBridge&) = delete;
};

/// 34k-8d-3 (ZG8 a): the sources of the left hand on the plucked strings of the note (the first ones in `note.strings`)
/// — tapped, at the onset the velocity of the string end instead of the pluck (h above the fret of the open string,
/// *Tap level*); in the chain, per slurred legato note at its time on the new length: shorter, a hammer-on (h between
/// old and new fret, *Legato level*, tapped *Tap level*), longer, a pull-off (a pluck at the old fret). Empty if none
/// of this occurs (then `pluck` applies as before).
std::vector<PluckEvent> leftHand(const PluckPerformance& performance, const ToneJob& job, const PluckNote& note)
{
    const ChainNote& header = job.notes.front();
    const int openNote = note.bridgeKey;
    const int headPlacement = header.note - openNote;
    const std::size_t S = note.strings.size();
    PluckSpec first = note.pluck;
    bool isSpecial = false;
    if (header.tapped)
    {
        first = PluckSpec{};
        first.angleDegrees = 0.0;
        first.endHeight = heightAboveFret(performance, openNote, headPlacement, 0.0);
        first.endTempo = performance.tappingTempo;
        isSpecial = first.endHeight > 0.0;
    }
    std::vector<PluckEvent> later;
    const std::size_t members = chainMembers(job);
    for (std::size_t j = 1; j < members; ++j)
    {
        const ChainNote& k = job.notes[j];
        if (k.slur != Slur::Legato && k.slur != Slur::Soft) continue;
        const int previousPlacement = job.notes[j - 1].note - openNote, placement = k.note - openNote;
        if (placement == previousPlacement) continue;
        PluckSpec z;
        if (placement > previousPlacement)
        {
            z.angleDegrees = 0.0;
            z.endHeight = heightAboveFret(performance, openNote, placement, previousPlacement);
            z.endTempo = k.tapped ? performance.tappingTempo : performance.legatoTempo;
            if (!(z.endHeight > 0.0)) continue;
        }
        else
        {
            z.displacement = performance.pullOffDepth;
            z.angleDegrees = performance.pullOffAngle;
            z.width = performance.width;
            if (!(z.displacement > 0.0)) continue;
        }
        for (std::size_t i = 0; i < S; ++i)
        {
            const double l0 = note.strings[i].length;
            PluckEvent closed{i, z, k.start - header.start, l0 * std::exp2(-(placement - headPlacement) / 12.0)};
            if (placement < previousPlacement) closed.pluck.place = l0 * std::exp2(-(previousPlacement - headPlacement) / 12.0);  // pull-off: at the old fret
            later.push_back(closed);
        }
        isSpecial = true;
    }
    if (!isSpecial) return {};
    std::vector<PluckEvent> plucks;
    for (std::size_t i = 0; i < S; ++i) plucks.push_back({i, first, 0, 0.0});
    plucks.insert(plucks.end(), later.begin(), later.end());
    return plucks;
}

void buildNote(const PluckPerformance& performance, const ToneJob& job, NoteAtBridge& out)
{
    out.keys = {-1};
    if (job.notes.empty()) return;
    // 34k-8d-2 (ZG5 a): for a flageolet `note` is the sounding pitch, the string is fretted lower by the partial
    ChainNote n = job.notes.front();
    const int partial = partialOf(performance, n);
    n.note = pluckedNote(performance, n);
    // 34k-8c (ZG3 b): a chain holds until the end of its last slurred note; the hand moves the plucked strings
    const Frames end = performance.perString() ? job.notes[chainMembers(job) - 1].end : n.end;  // no chain without a set
    // 34k-8d-5 (ZG6 a, UD1 a): Up — the velocity level offset by *Up level*, the angle mirrored (only with a string set)
    const bool isOpen = n.direction == StrokeDirection::Up && performance.perString();
    const double velocityLevel = static_cast<double>(job.velocityLevel) + (isOpen ? performance.toLevelDb : 0.0);
    // GS-5-2 (GS12 a): on the harp the diagram of the job (the pedal lanes at the start), otherwise that of the table
    const Pedals diagram = diagramFrom(performance, job);
    PluckNote note = pluckNote(performance, n.note, n.stringIndex, velocityLevel, end - n.start, job.rate, diagram);
    out.keys = {note.bridgeKey};
    out.start = n.start;
    if (!note.errorText.empty()) return;
    if (isOpen) note.pluck.angleDegrees = -note.pluck.angleDegrees;
    std::string errorText;
    if (const std::optional<ChainPath> path = chainPath(performance, job, errorText))
    {
        if (!setPlacementRun(performance, note, n.note, n.stringIndex, path->path, end - n.start, job.rate)) return;
    }
    else if (!errorText.empty())
        return;
    // 34k-8d (ZG7 a, ZG10 a): palm mute — the hand lies close to the bridge on all strings of the set (only with a
    // string set)
    const bool hand = n.damped && performance.perString();
    if (hand)
        for (LoopString& s : note.strings) s.points = palmMutePoints(performance, s.values);
    out.silent = false;
    out.body = job.bridge;
    const Bridge* bridge = out.body.get();
    const Bridge::Point* point = bridge != nullptr ? bridge->pointFor(note.bridgeKey) : nullptr;
    LoopJob& a = out.job;
    a.strings = note.strings;
    a.sympatheticToHz = performance.sympatheticToHz;  // LS3-2-1 a
    if (point == nullptr)
    {
        bridge = &rigidBridge(note.bridgeKey, out.starr);
        a.points.push_back(&bridge->points.front());
    }
    else
    {
        a.points.push_back(point);
        a.impulseMomentum = note.impulseMomentum;
        a.impulseWidth = performance.impulseWidth;
        for (FreeString& f : freeStrings(performance, n.note, n.stringIndex, true, capoFrom(performance, n), diagram))
        {
            const Bridge::Point* q = bridge->pointFor(f.bridgeKey);
            if (q == nullptr) continue;
            const auto present = std::find(a.points.begin(), a.points.end(), q);
            f.stringIndex.point = static_cast<std::size_t>(present - a.points.begin());
            if (present == a.points.end())
            {
                a.points.push_back(q);
                out.keys.push_back(f.bridgeKey);
            }
            if (hand) f.stringIndex.points = palmMutePoints(performance, f.stringIndex.values);  // ZG10 a
            a.strings.push_back(std::move(f.stringIndex));
        }
    }
    // S304 (RG1 a, RG2 a): the registers of the key — each plucked string with its pluck, the raised silent ones
    // resonate sympathetically
    if (performance.hasRegisters)
    {
        std::string reason;
        const std::vector<RegisterString> strings = registerStrings(performance, note, n.note, registersFrom(performance, job), n.manual, reason);
        a.strings.clear();
        const Bridge::Point* fourth = point != nullptr ? bridge->pointFor(note.bridgeKey, 1) : nullptr;
        for (const RegisterString& r : strings)
        {
            if (!r.plucked && (point == nullptr || (r.bridge == 1 && fourth == nullptr))) continue;  // with a rigid bridge nothing resonates
                                                                                                     // sympathetically
            LoopString sa = r.stringIndex;
            sa.point = 0;
            if (r.bridge == 1 && fourth != nullptr)  // a body without a 4' bridge: the 4' is attached at the point of
                                                     // the 8'
            {
                sa.point = a.points.size();
                a.points.push_back(fourth);
                out.keys.push_back(note.bridgeKey);
                out.bridges = {0, 1};
            }
            if (r.plucked) a.plucks.push_back({a.strings.size(), r.pluck, 0, 0.0});
            a.strings.push_back(std::move(sa));
        }
        if (a.plucks.empty())  // no register on (RG1 a) or a string that does not work: silent
        {
            out.silent = true;
            return;
        }
        note.pluck = a.plucks.front().pluck;
    }
    // 34k-8d-2 (ZG5 a): the source is the n images of the pluck; the remainder runs on the string with the finger and
    // goes to the output
    if (partial >= 2)
    {
        note.pluck.partial = partial;
        note.pluck.fingertipWidth = performance.flageoletFingertipWidth;
        for (const LoopString& s : note.strings)
        {
            const std::vector<double> r =
                flageoletResidual(s.values, s.length, note.pluck, performance.flageoletPressure, point != nullptr ? bridge : nullptr, point, kPreRoll);
            if (out.rest.size() < r.size()) out.rest.resize(r.size(), 0.0);
            for (std::size_t i = 0; i < r.size(); ++i) out.rest[i] += r[i];
        }
    }
    a.pluck = note.pluck;
    if (performance.perString() && partial == 1) a.plucks = leftHand(performance, job, note);
    a.bridge = bridge;
    a.preRoll = kPreRoll;
}

/// NK1 a: the note in pieces.
class PluckCalculation final : public BridgeCalculation
{
public:
    PluckCalculation(const PluckPerformance& performance, const ToneJob& job) : m_factor(performance.outputReference > 0.0 ? 1.0 / performance.outputReference : 1.0)
    {
        buildNote(performance, job, m_note);
        if (!m_note.silent) m_loop.emplace(m_note.job);
    }

    void advance(Frames frames, std::vector<BridgeForce>& forces) override
    {
        const std::size_t length = static_cast<std::size_t>(std::max<Frames>(0, frames));
        forces.assign(m_note.keys.size(), BridgeForce{});
        for (std::size_t p = 0; p < forces.size(); ++p)
        {
            forces[p].key = m_note.keys[p];
            forces[p].bridge = p < m_note.bridges.size() ? m_note.bridges[p] : 0;
            forces[p].force.assign(length, 0.0f);
        }
        // before the start of the note it is silent, the loop runs from there
        const Frames from = std::clamp<Frames>(m_note.start - m_position, 0, static_cast<Frames>(length));
        m_position += static_cast<Frames>(length);
        if (!m_loop || from == static_cast<Frames>(length)) return;
        const LoopForce force = m_loop->advance(length - static_cast<std::size_t>(from));
        for (std::size_t p = 0; p < force.points.size(); ++p)
        {
            const std::vector<double>& vertical = force.points[p].vertical;
            for (std::size_t i = 0; i < vertical.size(); ++i)
            {
                double x = vertical[i];
                if (p == 0 && m_elapsed + i < m_note.rest.size()) x += m_note.rest[m_elapsed + i];  // 34k-8d-2
                forces[p].force[static_cast<std::size_t>(from) + i] = static_cast<float>(x * m_factor);
            }
        }
        m_elapsed += length - static_cast<std::size_t>(from);
    }

private:
    NoteAtBridge m_note;
    std::optional<Loop> m_loop;
    double m_factor;
    Frames m_position = 0;
    std::size_t m_elapsed = 0;  ///< the loop has computed this many frames
};
}  // namespace

void PluckCore::computeAtBridge(const ToneJob& job, std::vector<BridgeForce>& forces, InnerQuantities* innerQuantities) const
{
    (void)innerQuantities;  // the core outputs no internal quantities
    PluckCalculation(m_performance, job).advance(job.frames, forces);
}

std::unique_ptr<BridgeCalculation> PluckCore::beginAtBridge(const ToneJob& job) const
{
    return std::make_unique<PluckCalculation>(m_performance, job);
}

void PluckCore::compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const
{
    std::vector<BridgeForce> k;
    computeAtBridge(job, k, innerQuantities);
    tone = std::move(k.front().force);
    for (std::size_t p = 1; p < k.size(); ++p)
        for (std::size_t i = 0; i < tone.size(); ++i) tone[i] += k[p].force[i];
}

}  // namespace lumi::core_models::pluck
