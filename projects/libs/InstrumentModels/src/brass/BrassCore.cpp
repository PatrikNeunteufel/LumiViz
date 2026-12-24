/**
 * @file BrassCore.cpp
 * @brief InstrumentModels, core `lipReed`: table, values ↔ performance, adapter, presets (algorithm version 4, 34m-10g-3;
 *        derivation in the header of `BrassCore.hpp` and `Brass.hpp`)
 */
#include "InstrumentModels/brass/BrassCore.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <utility>

namespace lumi::core_models::brass
{

namespace
{

constexpr int kKeyRangeMin = 21;   // A0
constexpr int kKeyRangeMax = 108;  // C8

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kKeys = "keys";
constexpr std::string_view kResonator = "resonator";
constexpr std::string_view kMouthpiece = "mouthpieceSections";
constexpr std::string_view kValves = "valves";
constexpr std::string_view kSections = "boreSections";
constexpr std::string_view kMutes = "mutes";
constexpr std::string_view kLosses = "boreLosses";
/// 34m-10f-1: the flow law (list of `FlowPoint`)
constexpr std::string_view kFlow = "airFlow";
/// 34m-10f-3 (FS1 a): the played dynamics per key (list of `DynamicsPoint`)
constexpr std::string_view kDynamicsTable = "dynamicLevels";
/// 34m-10f-5 (ST1-1 a): the fundamental of the open tube and the spread of the intonation per partial (list of
/// `SpreadPoint`)
constexpr std::string_view kTubeFundamental = "openPipeFundamental";
constexpr std::string_view kSpread = "intonationSpread";
/// 34m-10g-3 (S293): values that only the tuner computes with (BF2 a, NG2 a) — they make no sound themselves but make tuned
/// values stale
constexpr std::string_view kChainOnly[] = {"valveTime",       "slideAcceleration", "softTongueDepth",
                                         "softTongueWidth", "slideLegatoTongue", "glissandoTime"};  ///< 34m-10h: act only at the change within a
                                                                                                    ///< chain
constexpr std::string_view kTunerOnly[] = {"pressureMost", "slideAllowance", "slideAboveResonance"};

/// The groups of the table in their order (`valuesFrom` writes in the same one).
constexpr std::string_view kSlurredNotes = "Bound notes";  ///< 34m-10h-4 (XB2 a): im Creator stellbar
constexpr std::string_view kGroups[] = {"Keys",   "Bore",  "Mouthpiece", "Lip",    "Blowing", kSlurredNotes,
                                         "Breath", "Mutes", "Tunable",    "Output"};

/// 34m-10d-1 (AT1-1 a, AT2-1 a, SA1 a): the values of the randomness — they act only with a seed and do not enter the
/// fingerprint of tuned values (the tuner tunes without randomness)
constexpr std::string_view kRandomValues[] = {"lipSpreadPp",      "lipSpreadMf",      "lipSpreadFf",      "pressureSpreadPp",
                                              "pressureSpreadMf", "pressureSpreadFf", "spreadCornerPp",   "spreadCornerMf",
                                              "spreadCornerFf",   "jetNoisePp",       "jetNoiseMf",       "jetNoiseFf",
                                              "jetNoiseQ",        "jetNoisePerVelocity"};
/// … of these, the ones that switch randomness on (above 0)
constexpr std::string_view kRandomOn[] = {"lipSpreadPp",      "lipSpreadMf",      "lipSpreadFf", "pressureSpreadPp",
                                          "pressureSpreadMf", "pressureSpreadFf", "jetNoisePp",  "jetNoiseMf",
                                          "jetNoiseFf"};

/// The performance from sanitized values without `prepare` (cheap: no filters, no poles) — `performanceFrom` and the info.
BrassPerformance performanceUnprepared(const Values& values);

bool isRandomValue(std::string_view name)
{
    return std::find(std::begin(kRandomValues), std::end(kRandomValues), name) != std::end(kRandomValues);
}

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

/// A value of the performance (or of a list entry) in the table: spec, reading, setting.
template <typename S>
struct Field
{
    ParameterSpec spec;
    std::function<Value(const S&)> read;
    std::function<void(S&, const Value&)> set;
};

/// A number that is not directly a field of S (for example in the bore): reading and setting as functions.
template <typename S>
Field<S> numberVia(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from, double to,
                  std::function<double(const S&)> read, std::function<void(S&, double)> set)
{
    return Field<S>{spec(name, title, group, ValueKind::Number, unit, from, to), [read](const S& s) { return Value{read(s)}; },
                   [set](S& s, const Value& w) {
                       if (const auto* d = std::get_if<double>(&w)) set(s, *d);
                   }};
}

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

/// An entry of the list `valves`: the extra length of a valve.
struct Valve
{
    double lengthM = 0.0;
};

const std::vector<Field<Valve>>& valveFields()
{
    static const std::vector<Field<Valve>> f = {number<Valve>("length", "Extra length", "", "m", 0.0, 10.0, &Valve::lengthM)};
    return f;
}

const std::vector<Field<Key>>& keyFields()
{
    static const std::vector<Field<Key>> f = {
        integer<Key>("key", "Key", "", "MIDI", kKeyRangeMin, kKeyRangeMax, &Key::note),
        integer<Key>("harmonic", "Natural tone (0 = equal temperament)", "", "", 0, 64, &Key::naturalTone),
        integer<Key>("fingering", "Valves pressed (bit k = valve k; -1 = none given)", "", "", -1, 255, &Key::grip),
    };
    return f;
}

const std::vector<Field<DynamicsPoint>>& dynamicsFields()
{
    static const std::vector<Field<DynamicsPoint>> f = {
        integer<DynamicsPoint>("key", "Key", "", "MIDI", kKeyRangeMin, kKeyRangeMax, &DynamicsPoint::note),
        number<DynamicsPoint>("pp", "Level of pp under ff", "", "dB", -60.0, 0.0, &DynamicsPoint::pp),
        number<DynamicsPoint>("mf", "Level of mf under ff", "", "dB", -60.0, 0.0, &DynamicsPoint::mf),
        number<DynamicsPoint>("ff", "Level of ff", "", "dB", -60.0, 0.0, &DynamicsPoint::ff),
    };
    return f;
}

const std::vector<Field<SpreadPoint>>& spreadFields()
{
    static const std::vector<Field<SpreadPoint>> f = {
        integer<SpreadPoint>("harmonic", "Harmonic of the bore the key sounds on", "", "", 1, 64, &SpreadPoint::partial),
        number<SpreadPoint>("sd", "Standard deviation of the intonation", "", "cent", 0.0, 100.0, &SpreadPoint::cent),
    };
    return f;
}

const std::vector<Field<FlowPoint>>& flowFields()
{
    static const std::vector<Field<FlowPoint>> f = {
        number<FlowPoint>("frequency", "Frequency of the note", "", "Hz", 0.0, 20000.0, &FlowPoint::hz),
        number<FlowPoint>("flowPp", "Air flow at pp (0 = not measured here)", "", "l/s", 0.0, 10.0, &FlowPoint::pp),
        number<FlowPoint>("flowMf", "Air flow at mf (0 = not measured here)", "", "l/s", 0.0, 10.0, &FlowPoint::mf),
        number<FlowPoint>("flowFf", "Air flow at ff (0 = not measured here)", "", "l/s", 0.0, 10.0, &FlowPoint::ff),
    };
    return f;
}

const std::vector<Field<Section>>& sectionFields()
{
    static const std::vector<Field<Section>> f = {
        number<Section>("length", "Length", "", "m", 0.0, 20.0, &Section::lengthM),
        number<Section>("radiusIn", "Radius at the start", "", "m", 1e-5, 1.0, &Section::radiusInM),
        number<Section>("radiusOut", "Radius at the end", "", "m", 1e-5, 1.0, &Section::radiusOutM),
    };
    return f;
}

const std::vector<Field<Mute>>& muteFields()
{
    static const std::vector<Field<Mute>> f = {
        number<Mute>("frequency", "Resonance", "", "Hz", 0.0, 20000.0, &Mute::hz),
        number<Mute>("q", "Quality factor", "", "", 0.1, 100.0, &Mute::q),
        number<Mute>("openArea", "Radiating share of the bell", "", "", 0.0, 1.0, &Mute::remainingArea),
        number<Mute>("closedArea", "Share with the hand closed (wah-wah)", "", "", 0.0, 1.0, &Mute::restClosed),
        [] {
            // 34m-8 (sketch S271): the kind of the mute, its name appears in the lane `mute`
            ParameterSpec a = spec("kind", "Kind", "", ValueKind::Choice);
            a.choices = {kMuteKinds.begin(), kMuteKinds.end()};
            return Field<Mute>{std::move(a), [](const Mute& d) { return Value{d.kind}; },
                                  [](Mute& d, const Value& w) {
                                      if (const auto* t = std::get_if<std::string>(&w)) d.kind = *t;
                                  }};
        }(),
    };
    return f;
}

/// The fields of the performance except the lists and the tuned values, in the order of the table.
const std::vector<Field<BrassPerformance>>& fields()
{
    static const std::vector<Field<BrassPerformance>> f = [] {
        std::vector<Field<BrassPerformance>> v = {
            integer<BrassPerformance>(kNameNoteMin, "Lowest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &BrassPerformance::noteMin),
            integer<BrassPerformance>(kNameNoteMax, "Highest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &BrassPerformance::noteMax),
            number<BrassPerformance>("naturalBase", "Fundamental of the natural tones", "Keys", "Hz", 1.0, 1000.0, &BrassPerformance::naturalFundamentalHz),
        };
        ParameterSpec r = spec(kResonator, "Air column", "Bore", ValueKind::Choice);
        r.choices = {"loop", "modal"};
        v.push_back(Field<BrassPerformance>{std::move(r),
                                     [](const BrassPerformance& s) { return Value{std::string(s.resonator == Resonator::Modal ? "modal" : "loop")}; },
                                     [](BrassPerformance& s, const Value& w) {
                                         if (const auto* t = std::get_if<std::string>(&w)) s.resonator = *t == "modal" ? Resonator::Modal : Resonator::Loop;
                                     }});
        v.push_back(numberVia<BrassPerformance>(
            "cylinderRadius", "Cylinder radius", "Bore", "m", 1e-4, 0.2, [](const BrassPerformance& s) { return s.bore.cylinderRadiusM; },
            [](BrassPerformance& s, double x) { s.bore.cylinderRadiusM = x; }));
        v.push_back(numberVia<BrassPerformance>(
            "cylinderLength", "Cylinder length", "Bore", "m", 0.0, 20.0, [](const BrassPerformance& s) { return s.bore.cylinderLengthM; },
            [](BrassPerformance& s, double x) { s.bore.cylinderLengthM = x; }));
        v.push_back(number<BrassPerformance>("slideMax", "Slide extension at most", "Bore", "m", 0.0, 2.0, &BrassPerformance::slideMaxM));
        v.push_back(number<BrassPerformance>("slideAllowance", "Tuning: longer slide while the threshold rises at most by this share", "Bore", "", 0.0,
                                     1.0, &BrassPerformance::slideExtra));
        v.push_back(number<BrassPerformance>("slideAboveResonance", "Tuning: longer slide, the note at most this far above the resonance", "Bore",
                                     "cent", 0.0, 200.0, &BrassPerformance::slidePositionCent));
        v.push_back(number<BrassPerformance>("airTemperature", "Temperature of the (dry) air in the played bore", "Bore", "°C", 0.0, 45.0,
                                     &BrassPerformance::airC));
        // 34m-10f-5 (ST1-1 a): the fundamental of the open tube — with the tuned extra length the partial per key
        v.push_back(number<BrassPerformance>(kTubeFundamental, "Fundamental of the open pipe (0 = natural tones only)", "Bore", "Hz", 0.0, 1000.0,
                                     &BrassPerformance::tubeFundamentalHz));
        v.push_back(Field<BrassPerformance>{spec(kLosses, "Wall losses", "Bore", ValueKind::Switch),
                                     [](const BrassPerformance& s) { return Value{s.bore.rest.losses}; },
                                     [](BrassPerformance& s, const Value& w) {
                                         if (const auto* b = std::get_if<bool>(&w)) s.bore.rest.losses = s.bore.input.losses = *b;
                                     }});
        v.push_back(integer<BrassPerformance>("modalPoles", "Poles of the modal air column", "Bore", "", 1, 256, &BrassPerformance::modalPole));
        v.push_back(number<BrassPerformance>("brassiness", "Brassiness (gamma + 1) / 2", "Bore", "", 0.0, 2.0, &BrassPerformance::beta));
        v.push_back(number<BrassPerformance>("brassinessCutoff", "Brassiness: cutoff of the mean pressure", "Bore", "Hz", 0.0, 100.0,
                                     &BrassPerformance::brassinessCornerHz));
        v.push_back(number<BrassPerformance>("mouthpieceLength", "Length of the mouthpiece", "Mouthpiece", "m", 0.0, 1.0, &BrassPerformance::mouthpieceM));
        v.push_back(number<BrassPerformance>("lipMass", "Lip mass per area at the reference frequency", "Lip", "kg/m²", 0.05, 50.0,
                                     &BrassPerformance::lipMassPerArea));
        v.push_back(number<BrassPerformance>("lipMassFrequency", "Reference frequency of the lip mass (0 = constant)", "Lip", "Hz", 0.0, 5000.0,
                                     &BrassPerformance::lipMassAtHz));
        v.push_back(number<BrassPerformance>("lipMassExponent", "Exponent of the lip mass over the lip frequency", "Lip", "", -3.0, 3.0,
                                     &BrassPerformance::lipMassExponent));
        v.push_back(number<BrassPerformance>("lipQ", "Lip quality factor", "Lip", "", 0.3, 100.0, &BrassPerformance::lipQFactor));
        v.push_back(number<BrassPerformance>("lipWidth", "Lip width", "Lip", "m", 1e-3, 0.05, &BrassPerformance::lipWidthM));
        v.push_back(number<BrassPerformance>("lipGap", "Lip rest opening at the reference frequency", "Lip", "m", 0.0, 1e-2, &BrassPerformance::lipGapM));
        v.push_back(number<BrassPerformance>("lipGapFrequency", "Reference frequency of the rest opening", "Lip", "Hz", 0.0, 5000.0,
                                     &BrassPerformance::lipGapAtHz));
        v.push_back(number<BrassPerformance>("lipGapExponent", "Exponent of the rest opening over the lip frequency", "Lip", "", -3.0, 3.0,
                                     &BrassPerformance::lipGapExponent));
        // LB1-1 a, LW1 a, NG1 a: the second oscillation, inward-striking
        v.push_back(number<BrassPerformance>("lipSecondStrength", "Second lip mode (inward): strength against the first (0 = none)", "Lip", "", 0.0,
                                     5.0, &BrassPerformance::lipTransverseStrength));
        v.push_back(number<BrassPerformance>("lipSecondRatio", "Second lip mode: frequency over the first", "Lip", "", 1.01, 3.0,
                                     &BrassPerformance::lipTransverseRatio));
        v.push_back(number<BrassPerformance>("lipSecondQ", "Second lip mode: quality factor", "Lip", "", 0.3, 100.0, &BrassPerformance::lipTransverseQFactor));
        v.push_back(number<BrassPerformance>("lipSecondFrequency", "Second lip mode: reference frequency of the strength (0 = constant)", "Lip", "Hz",
                                     0.0, 5000.0, &BrassPerformance::lipTransverseAtHz));
        v.push_back(number<BrassPerformance>("lipSecondExponent", "Second lip mode: exponent of the strength over the lip frequency", "Lip", "", -5.0,
                                     5.0, &BrassPerformance::lipTransverseExponent));
        v.push_back(number<BrassPerformance>("lipSecondMost", "Second lip mode: strength at most", "Lip", "", 0.0, 5.0,
                                     &BrassPerformance::lipTransverseMax));
        v.push_back(number<BrassPerformance>("lipSecondRounding", "Second lip mode: rounding into the most (0 = hard corner)", "Lip", "", 0.0, 20.0,
                                     &BrassPerformance::lipTransverseRounding));
        v.push_back(number<BrassPerformance>("pressurePp", "Blowing pressure at pp (times the threshold)", "Blowing", "", 1.0, 20.0, &BrassPerformance::ppFactor));
        v.push_back(number<BrassPerformance>("pressureFf", "Blowing pressure at ff (times the threshold)", "Blowing", "", 1.0, 50.0, &BrassPerformance::ffFactor));
        v.push_back(number<BrassPerformance>("pressureMost", "Tuning: blowing pressure at most (0 = no limit)", "Blowing", "Pa", 0.0, 1e5,
                                     &BrassPerformance::pressureMaxPa));
        v.push_back(number<BrassPerformance>("untunedThreshold", "Threshold without tuning", "Blowing", "Pa", 1.0, 1e5, &BrassPerformance::thresholdWithoutTuningPa));
        v.push_back(number<BrassPerformance>("attackTime", "Rise of the pressure", "Blowing", "s", 1e-4, 1.0, &BrassPerformance::anblasS));
        v.push_back(number<BrassPerformance>("pressureRelease", "Release of the pressure", "Blowing", "s", 1e-4, 2.0, &BrassPerformance::detachS));
        v.push_back(number<BrassPerformance>("slideTime", "Slide movement", "Blowing", "s", 1e-3, 2.0, &BrassPerformance::slideMotionS));
        // 34m-10h-1, 34m-10h-2 (BH1 a, BH3 a): at the change between two slurred notes; adjustable in the Creator since
        // 34m-10h-4 (XB2 a)
        const auto slurred = [&v](Field<BrassPerformance> f, Scale scale) {
            f.spec.scale = scale;
            f.spec.adjustable = true;
            v.push_back(std::move(f));
        };
        slurred(number<BrassPerformance>("softTongueDepth", "Soft tongue depth", kSlurredNotes, "", 0.0, 1.0, &BrassPerformance::tonguingDepth), Scale::Linear);
        slurred(number<BrassPerformance>("softTongueWidth", "Soft tongue width", kSlurredNotes, "s", 0.005, 0.3, &BrassPerformance::tonguingWidthS), Scale::Linear);
        slurred(number<BrassPerformance>("slideLegatoTongue", "Legato tongue (slide moves)", kSlurredNotes, "", 0.0, 1.0, &BrassPerformance::legatoTonguingDepth),
                 Scale::Linear);
        slurred(number<BrassPerformance>("glissandoTime", "Slide time per semitone", kSlurredNotes, "s", 0.025, 1.0, &BrassPerformance::glissandoS),
                 Scale::Logarithmic);
        slurred(number<BrassPerformance>("slideAcceleration", "Hand acceleration (slide)", kSlurredNotes, "m/s²", 0.5, 1000.0, &BrassPerformance::handAcceleration),
                 Scale::Logarithmic);
        slurred(number<BrassPerformance>("valveTime", "Valve time", kSlurredNotes, "s", 0.0, 0.5, &BrassPerformance::valveTimeS), Scale::Linear);
        v.push_back(number<BrassPerformance>("vocalWeight", "Vocal tract", "Blowing", "", 0.0, 1.0, &BrassPerformance::vowelWeight));
        v.push_back(number<BrassPerformance>("vocalFormant1", "Vocal tract resonance 1", "Blowing", "Hz", 50.0, 10000.0, &BrassPerformance::vowelHz1));
        v.push_back(number<BrassPerformance>("vocalFormant2", "Vocal tract resonance 2", "Blowing", "Hz", 50.0, 10000.0, &BrassPerformance::vowelHz2));
        v.push_back(number<BrassPerformance>("vocalQ", "Vocal tract quality factor", "Blowing", "", 0.5, 100.0, &BrassPerformance::vowelQ));
        v.push_back(number<BrassPerformance>("vocalPeak", "Vocal tract impedance peak", "Blowing", "Pa·s/m³", 0.0, 1e9, &BrassPerformance::vowelPeakPa));
        v.push_back(number<BrassPerformance>("growlArea", "Growl: opening of the vocal folds", "Blowing", "m²", 0.0, 1e-3, &BrassPerformance::growlAreaM2));
        v.push_back(number<BrassPerformance>("mouthVolume", "Growl: mouth volume", "Blowing", "m³", 1e-7, 1e-2, &BrassPerformance::mouthM3));
        v.push_back(number<BrassPerformance>("growlInterval", "Growl: sung interval to the note", "Blowing", "semitones", -36.0, 36.0,
                                     &BrassPerformance::growlInterval));
        v.push_back(number<BrassPerformance>("endDepth", "Fall / doit: depth", "Blowing", "semitones", 0.0, 24.0, &BrassPerformance::endDepth));
        v.push_back(number<BrassPerformance>("endLength", "Fall / doit: length", "Blowing", "s", 0.01, 2.0, &BrassPerformance::endLengthS));
        // 34m-10d-1 (AT1-1 a, AT1-2 a, AT2-3 a): fluctuation in the sustained tone and turbulence in the cup, only with
        // a seed
        v.push_back(number<BrassPerformance>("lipSpreadPp", "Lip resonance: natural spread, pp", "Breath", "", 0.0, 0.05, &BrassPerformance::lipSpreadPp));
        v.push_back(number<BrassPerformance>("lipSpreadMf", "Lip resonance: natural spread, mf", "Breath", "", 0.0, 0.05, &BrassPerformance::lipSpreadMf));
        v.push_back(number<BrassPerformance>("lipSpreadFf", "Lip resonance: natural spread, ff", "Breath", "", 0.0, 0.05, &BrassPerformance::lipSpreadFf));
        v.push_back(number<BrassPerformance>("pressureSpreadPp", "Blowing pressure: natural spread, pp", "Breath", "", 0.0, 0.5,
                                     &BrassPerformance::pressureSpreadPp));
        v.push_back(number<BrassPerformance>("pressureSpreadMf", "Blowing pressure: natural spread, mf", "Breath", "", 0.0, 0.5,
                                     &BrassPerformance::pressureSpreadMf));
        v.push_back(number<BrassPerformance>("pressureSpreadFf", "Blowing pressure: natural spread, ff", "Breath", "", 0.0, 0.5,
                                     &BrassPerformance::pressureSpreadFf));
        v.push_back(number<BrassPerformance>("spreadCornerPp", "Natural spread: corner frequency, pp", "Breath", "Hz", 0.05, 20.0, &BrassPerformance::spreadCornerPp));
        v.push_back(number<BrassPerformance>("spreadCornerMf", "Natural spread: corner frequency, mf", "Breath", "Hz", 0.05, 20.0, &BrassPerformance::spreadCornerMf));
        v.push_back(number<BrassPerformance>("spreadCornerFf", "Natural spread: corner frequency, ff", "Breath", "Hz", 0.05, 20.0, &BrassPerformance::spreadCornerFf));
        // AT2-3 a: turbulence in the cup as a pressure jump ε · ½ρU² · ξ, ε per strength
        v.push_back(number<BrassPerformance>("jetNoisePp", "Breath noise: turbulence in the cup, pp", "Breath", "", 0.0, 1.0, &BrassPerformance::jetNoisePp));
        v.push_back(number<BrassPerformance>("jetNoiseMf", "Breath noise: turbulence in the cup, mf", "Breath", "", 0.0, 1.0, &BrassPerformance::jetNoiseMf));
        v.push_back(number<BrassPerformance>("jetNoiseFf", "Breath noise: turbulence in the cup, ff", "Breath", "", 0.0, 1.0, &BrassPerformance::jetNoiseFf));
        v.push_back(number<BrassPerformance>("jetNoiseQ", "Breath noise: quality factor of the band", "Breath", "", 0.1, 20.0, &BrassPerformance::jetNoiseQ));
        v.push_back(number<BrassPerformance>("jetNoisePerVelocity", "Breath noise: band centre per jet velocity", "Breath", "Hz/(m/s)", 0.0, 1000.0,
                                     &BrassPerformance::jetNoisePerU));
        v.push_back(integer<BrassPerformance>(kLaneMute, "Mute (0 = open, k = the k-th of the list)", "Mutes", "", 0, 8, &BrassPerformance::defaultMute));
        v.push_back(number<BrassPerformance>(kLaneWah, "Wah-wah: the hand at the mute (1 = open … 0 = closed)", "Mutes", "", 0.0, 1.0,
                                     &BrassPerformance::defaultWah));
        return v;
    }();
    return f;
}

/// A tuned curve of the performance in the table (IK2-11 a), in the order of the tuner.
struct TunedField
{
    std::string name, title, unit, origin;
    double from, to;
    Scale scale;
    std::function<Curve&(BrassPerformance&)> closed;  ///< an accessor since S272 (BD1 a): the velocity levels are kept in a
                                                  ///< list
};

const std::vector<TunedField>& tunedFields()
{
    static const std::vector<TunedField> f = [] {
        std::vector<TunedField> v = {
        {std::string(kLip), "Lip resonance / key, mf", "", "tuned through the model: the lip resonance over the target of the key so that it plays the key at mf",
         0.01, 10.0, Scale::Linear, &BrassPerformance::lipPerNote},
        {std::string(kLipSoft), "Lip resonance / key, pp", "", "tuned through the model like lipRatio, at pp", 0.01, 10.0, Scale::Linear,
         &BrassPerformance::lipPerNoteSoft},
        {std::string(kLipLoud), "Lip resonance / key, ff", "", "tuned through the model like lipRatio, at ff", 0.01, 10.0, Scale::Linear,
         &BrassPerformance::lipPerNoteLoud},
        {std::string(kSlide), "Extra cylinder length per key", "m",
         "tuned through the model: the slide position (with a slide) or the fingering (with valves) for the key", 0.0, 10.0, Scale::Linear,
         &BrassPerformance::slidePerNote},
        {std::string(kThreshold), "Blowing threshold per key", "Pa",
         "tuned through the model: the threshold at the tuned note (LR14 a: pp blows 1.25 times, ff 3.4 times this)", 1.0, 1e6,
         Scale::Logarithmic, &BrassPerformance::thresholdPerNote},
        {std::string(kEnd), "End of the characteristic per key", "Pa",
         "tuned through the model: the first drop of the characteristic over the blowing pressure (LR14 a: ff at most this)", 1.0, 1e6,
         Scale::Logarithmic, &BrassPerformance::endPerNote},
        {std::string(kOpening), "Lip opening at the start / rest opening, mf", "",
         "tuned through the model: the largest opening of the lip in the steady state of the key at mf over the rest opening; there the "
         "lip starts when the tongue releases it (LR16 a)",
         0.0, 100.0, Scale::Linear, &BrassPerformance::openingPerNote},
        {std::string(kOpeningSoft), "Lip opening at the start / rest opening, pp", "", "tuned through the model like lipOpening, at pp", 0.0, 100.0,
         Scale::Linear, &BrassPerformance::openingPerNoteSoft},
        {std::string(kOpeningLoud), "Lip opening at the start / rest opening, ff", "", "tuned through the model like lipOpening, at ff", 0.0, 100.0,
         Scale::Linear, &BrassPerformance::openingPerNoteLoud},
        {std::string(kTail), "Release time per key", "s",
         "tuned through the model: after the end of the note until the sound stays 60 dB below the held note, at pp (BW4 a, like ZV11 a)",
         0.001, 20.0, Scale::Logarithmic, &BrassPerformance::tailPerNote},
        };
        // BD1 a, BD2 a (S272): velocity level → strength per key on the sustained tone, like ZV10 a on the reed
        for (int k = 0; k < dynamics::kLevels; ++k)
        {
            const std::string title = "Strength at " + std::to_string(dynamics::velocityLevelDb(k)) + " dB";
            v.push_back({dynamics::levelName(k), title, "",
                         "tuned through the model (BD1 a, BD2 a): the expression at which the key sounds this many dB quieter than "
                         "at expression 1, at the steady tone (K-weighted level in 1 m of the last 0.6 s, within 0.05 dB); 0 below "
                         "the dynamics of the key, the rest goes to the level (BD3 a); strength = this value times the expression "
                         "(SK4 a)",
                         0.0, 1.0, Scale::Linear,
                         [k](BrassPerformance& s) -> Curve& { return s.strengthPerLevel[static_cast<std::size_t>(k)]; }});
        }
        v.push_back({std::string(dynamics::kDynamics), "Dynamic range", "dB",
                     "tuned through the model (BD3 a): how much quieter the steady tone of the key sounds at expression 0 than at "
                     "1; below it a level plays expression 0 and lowers the output by the rest",
                     0.0, 120.0, Scale::Linear, [](BrassPerformance& s) -> Curve& { return s.dynamicsDb; }});
        // ST1-2 a (S282): the share of a lip offset in the played tone — for the spread per occurrence; does not enter
        // the tone
        v.push_back({std::string(kLipShare), "Played pitch per cent of lip offset, mf", "",
                     "tuned through the model (ST1-2 a, S282): the steady tone of the key at mf with the lane lip at +10 and -10 "
                     "cent, the change of the played pitch over 20 cent (tonhoeheNahe); the spread of the intonation divides "
                     "its standard deviation by this share so that the played pitch spreads as measured (Bertsch 1998), at most "
                     "50 cent on the lip; not used for the sound",
                     -10.0, 10.0, Scale::Linear, [](BrassPerformance& s) -> Curve& { return s.lipSharePerNote; }});
        return v;
    }();
    return f;
}

/// Evidence level and origin of the defaults (table-wide, the text names all three instruments; derivation lippe-rohr
/// S250).
void addSources(ParameterSpec& a)
{
    const auto set = [&](EvidenceLevel b, std::string h) {
        a.evidenceLevel = b;
        a.origin = std::move(h);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax || n == kKeys)
        set(EvidenceLevel::Calculation, "the playable keys computed in S252: trombone B-flat1 and E2 … D5 without E2 (LR17 a), trumpet F#3 … A#5 with "
                                    "standard fingerings (LR22 a), alphorn natural tones 2 … 18 on their keys: those whose pp blows below "
                                    "25 kPa (BF2 a, S290; LR10 a)");
    else if (n == "naturalBase")
        set(EvidenceLevel::Calculation, "alphorn in F#: the natural tones sound on n · F#1 = n · 46.249 Hz (LR10 a)");
    else if (n == kResonator)
        set(EvidenceLevel::Calculation, "trombone and trumpet as a loop with the mouthpiece as an input element, alphorn as a modal air column "
                                    "with poles of the transfer and complex residues (LR2 a, LR23 a, LR24 a, LR27 a)");
    else if (n == "cylinderRadius" || n == "cylinderLength" || n == "slideMax" || n == kSections || n == kMouthpiece || n == "mouthpieceLength")
        set(EvidenceLevel::Source, "trombone Conn 88H after Braden 2006 Tab. 5.1 and Fig. 5.3 (LR7 a), trumpet Smith-Watkins after "
                                  "Harrison-Harsley 2018 Fig. 4.15 with a tuning slide of 21 mm set on the measured impedance, Fig. 4.16 "
                                  "(LR22 a, LF2 a), alphorn after Marcinno et al. "
                                  "2026 Tab. 3 horn 3 and Fig. 3b with the mouthpiece after Schneider 1995, the cup as a bowl (depth 23 mm, "
                                  "rim 18 mm, paraboloid, 3.5 cm3; shape assumed, Schneider names it) and the extension to F# in cone 1 "
                                  "(LR11-2 a; 3.400 m without mouthpiece so that mf lies in the middle of the sounding range, LF2 a); "
                                  "the end without flange after Silva et al. 2009 (LR20 a)");
    else if (n == kValves)
        set(EvidenceLevel::Calculation, "trumpet: 2 / 1 / 3 semitones as L·(2^(k/12) − 1) with L = c/(2 · 116.54 Hz) = 1.4898 m at 26.85 °C (computed; "
                                    "measured valve slides open)");
    else if (n == kLosses)
        set(EvidenceLevel::Open, "wall losses after Keefe 1984 / Chaigne & Kergomard 2016 in first order (from memory in IC, open)");
    else if (n == "modalPoles")
        set(EvidenceLevel::Calculation, "alphorn: all 115 poles below 6 kHz (3.400 m, 26.85 °C), above them a high-pass with its corner at half the last pole, "
                                    "carrying the mean real part of the exact input impedance up to 20 kHz at every rate; passive, peaks "
                                    "1–22 within 1.1 cent (RT3 e, S274; before 32 poles up to 1.5 kHz, LR23 a)");
    else if (n == "brassiness" || n == "brassinessCutoff")
        set(EvidenceLevel::Source, "(gamma + 1) / 2 = 1.2 (Burgers), times the ratio of the brassiness potential of the bore behind the "
                                  "mouthpiece to that of the cylinder (Logie 2012 eq. 2.19; LR13 a); the wave without its mean "
                                  "(low pass 2 Hz, LR12 a); alphorn without (B = 0.25)");
    else if (n == "airTemperature")
        set(EvidenceLevel::Source, "dry air at 26.85 °C (300 K) after Benade / Keefe, Harrison-Harsley 2018 Tab. 2.4 (LF1 a, S287): the played "
                                  "trombone measured equivalent to 25.0–28.8 °C dry, carbon dioxide against warmth and humidity (Boutin et al. "
                                  "2013); transferred to trumpet and alphorn");
    else if (n == "lipMassExponent" || n == "lipGapExponent")
        set(EvidenceLevel::Calculation, "one law for trombone, trumpet and alphorn (LW1 a, S289): the exponent with the smallest common spread of the "
                                    "computed over the measured threshold on trombone (Gilbert et al. 2018 Fig. 4) and trumpet (Doc et al. "
                                    "2023 Tab. I) out of 16 pairs: mean 0.73, factor 1.09");
    else if (n == "lipMass" || n == "lipMassFrequency" || n == "lipGap" || n == "lipGapFrequency" || n == "lipQ" || n == "lipWidth")
        set(EvidenceLevel::Source, "one lip for trombone, trumpet and alphorn (LW1 a, S289; changes LR8 a, HP5 a, LR15 a): Cullen, Gilbert & "
                                  "Campbell 2000 Tab. B, embouchures 8–10 of artificial lips at 210 Hz: 16.7 kg/m², rest opening 0.49 mm, Q 9.5; "
                                  "width 12 mm; measured on artificial lips, transferred (human lips at rest: Q 1.5–2.4, Newton 2009 Tab. 4.2)");
    else if (n == "lipSecondStrength" || n == "lipSecondRatio" || n == "lipSecondQ")
        set(EvidenceLevel::Source, "the second lip mode, striking inwards (LB1-1 a, S286): medians of Cullen, Gilbert & Campbell 2000 Tab. B — "
                                  "strength 1.1 (0.81–2.0), ratio 1.18 (1.17–1.24), Q2 = 1.2 · Q1 (0.76–1.68); with it the note passes the "
                                  "resonance downwards as measured (Boutin, Smith & Wolfe 2020)");
    else if (n == "lipSecondFrequency" || n == "lipSecondExponent" || n == "lipSecondMost" || n == "lipSecondRounding")
        set(EvidenceLevel::Calculation, "fitted (NG1 a, S292; changes LQ1 a): strength = 1.1 · (1 + (155 Hz / f_L)^6)^(-1/3), set on the loudness "
                                    "over the range (trombone 19.6 LU), the threshold of B-flat2 (0.99 of Gilbert et al. 2018) and the "
                                    "tuning; the direction, a weaker second mode at low lips, after Newton 2009 (two players, pp. 111–115); "
                                    "known deviation: trumpet B-flat3 at 1.32 times the threshold of Doc et al. 2023");
    else if (n == "slideAllowance" || n == "slideAboveResonance")
        set(EvidenceLevel::Calculation, "fitted, for the tuning only (NG2 a, S292): from the lowest threshold the slide of the trombone goes longer "
                                    "while the threshold rises at most 2 %, at most 30 cent above the resonance (players measured 14–27 cent "
                                    "above it on B-flat2, Boutin et al. 2013, 2020); 0 = off (no slide)");
    else if (n == "pressureMost")
        set(EvidenceLevel::Source, "for the tuning only (BF2 a, S290): the largest blowing pressure measured on a player, 25 kPa (Fletcher & "
                                  "Tarnopolsky 1999 p. 875, trumpet); the end of the characteristic and ff lie there at most; transferred to "
                                  "trombone and alphorn");
    else if (n == "pressurePp" || n == "pressureFf")
        set(EvidenceLevel::Source, "1.25 and 3.4 times the threshold of the model at the tuned note (LR14 a, BF1 a; 3.4 the median of the largest "
                                  "over the smallest pressure in Velut 2016 and Fletcher & Tarnopolsky 1999; 1.25: the piano of Gilbert et al. "
                                  "2018 at 1.24–1.49 times)");
    else if (n == "untunedThreshold")
        set(EvidenceLevel::Open, "used only without a tuned threshold (open)");
    else if (n == "valveTime")
        set(EvidenceLevel::Source, "BH4 a (S297): the extra length of the valves glides for 10 ms from the change of two bound notes; no measured "
                                  "travel time of a valve was found, the 20-30 ms on the page The Viennese Horn of the IWK Vienna are the "
                                  "audible effect of a slur; with 20 ms 25-27 of 192 quiet valve slurs of the trumpet broke down, with 10 ms "
                                  "5-6, and the click of the jump is still gone; assumption");
    else if (n == "slideAcceleration")
        set(EvidenceLevel::Source, "34m-10h-1 (S294): T = 2 * sqrt(travel of the hand / a), half a cosine centred on the change of two bound "
                                  "notes; 13 m/s² read from Ekdahl 2001 Fig. 5.4 (0.43 m at a peak of 2.3-2.5 m/s) and Kemp et al. 2015 "
                                  "Fig. 2 (0.3 m in 0.3 s): the fast limit, neighbouring positions are slower in quiet playing");
    else if (n == "softTongueDepth" || n == "softTongueWidth" || n == "slideLegatoTongue")
        set(EvidenceLevel::Open, "34m-10h-2 (BH1 a): the tongue narrows the way to the lip at the change of two bound notes, the blowing pressure drops "
                                 "by this share in a cosine dip; 50 % for soft tongue, 30 % for a legato in which the slide of the trombone moves "
                                 "(it hides the smear), 60 ms wide; assumption, no measurement on a brass instrument found (S294)");
    else if (n == "glissandoTime")
        set(EvidenceLevel::Open, "34m-10h-2 (BH3 a): the glide of lip, pressure and slide into the next note, at least the time of the hand at the "
                                 "slide; 50 ms per semitone, from 25 ms the trumpet dips 18 dB downwards; assumption (S294)");
    else if (n == kMutes)
        set(EvidenceLevel::Open, "trombone straight ~77 Hz, cup −20 dB around 1 kHz (report only), harmon with wah-wah (the hand closes "
                                 "to a fifth, open) — Helmholtz resonators at the bell; values open");
    else if (n.rfind("vocal", 0) == 0)
        set(EvidenceLevel::Open, "two resonances after Fletcher et al. 2006 II Tab. I (report only); off (weight 0) on all three");
    else if (n == "growlArea" || n == "mouthVolume" || n == "growlInterval")
        set(EvidenceLevel::Open, "growl as a second valve before the lip (IC T3c a), an articulation of the note (BW2 a); values open");
    else if (n == "endDepth" || n == "endLength")
        set(EvidenceLevel::Open, "fall and doit: the lip glides down or up at the end of the chain, a quadratic glide (IC T3a a), an "
                                 "articulation of the note (BW1 a); values open");
    else if (isRandomValue(n))
        set(EvidenceLevel::Open, "34m-10d-1: natural spread of pitch and level in the held tone and the breath noise, measured S279 on "
                                 "TU Berlin and Iowa MIS recordings with the same measurement chain as the core "
                                 "(lippe-rohr/proben/2026-12-16_S279_at1_at2_messung.md: lip 0.20-0.35 %, pressure 2-5 %, corner 1-2 Hz; "
                                 "band centre K * U, K about 8 Hz/(m/s), Q 1.4, epsilon 0.01-0.02); values set in 34m-10d-2, the spread again "
                                 "in S293 for the lip with two modes against the same recordings; act only "
                                 "with a seed per occurrence (SA1 a)");
    else if (n == kFlow)
        set(EvidenceLevel::Source, "34m-10f-1: the air flow per note and strength for the lungs (not used for the sound): trumpet after "
                                  "Freour, Causse & Cossette 2010 (Q1 in the tuning slide, mean over three players, B-flat3 / D5 / "
                                  "B-flat5 at pp / mf / ff), trombone after Freour 2013 Fig. 6.12 (comfortable strength taken as mf) "
                                  "and Fig. 6.13 (smallest and largest flow of pp -> ff -> pp taken as pp and ff), alphorn the law of the "
                                  "trombone as an assumption (FG1 a; no flow measured); report lippe-rohr/recherche/"
                                  "2026-12-17_S281_blech_fluss_volumen_atemstellen.md. Between points log Q is linear over log f, outside "
                                  "along the least-squares slope of that strength, between strengths log Q is linear");
    else if (n == kDynamicsTable)
        set(EvidenceLevel::Source, "34m-10f-3 (FS1 a): the played dynamics per key for the lungs (not used for the sound) — the air "
                                  "flow reads the level of a note against it: trombone pp and mf from the Iowa MIS recordings 1997 "
                                  "against ff on the same key, averaged over five neighbouring keys (DT2 a), trumpet the distance "
                                  "pp - ff from the TU Berlin trumpet (Weinzierl et al.), mf at 0.61 of the way as on the Iowa trombone "
                                  "(AR3-1 a), measured by LumiViz (lippe-rohr/proben/2026-12-15_S276_dynamiktafel_*); alphorn "
                                  "-21.5 / -9 / 0 dB on every natural tone, the mean of the trombone (assumption, no recording)");
    else if (n == kTubeFundamental)
        set(EvidenceLevel::Calculation, "34m-10f-5 (ST1-1 a): the nominal fundamental of the open instrument without slide or valves (trumpet "
                                    "in B-flat B-flat2 = 116.54 Hz as for the valves, tenor trombone B-flat1 = 58.27 Hz); with the tuned "
                                    "extra length it names the harmonic of a key, f = 1 / (1 / f0 + 2 * extra / c); not used for the "
                                    "sound; alphorn 0 (the natural tone of the key)");
    else if (n == kSpread)
        set(EvidenceLevel::Source, "34m-10f-5 (ST1 a, ST1-1 a): the spread of the intonation per harmonic — Bertsch 1998 Tab. 1 (35 "
                                  "trumpeters on their own instruments, sounding F3 - F5, standard deviation per note against equal "
                                  "temperament), averaged per harmonic: 2 -> 14.0, 3 -> 9.9, 4 -> 7.4, 5 -> 6.7, 6 -> 8.3 cent (above 6 as "
                                  "6, harmonic 1 as 2); trombone and alphorn with the values of the trumpet as an assumption. Not used "
                                  "for the sound: with Spread on, the planning puts a fixed offset per occurrence of a note on the lane "
                                  "lip, drawn from its seed");
    else if (n == kLaneMute || n == kLaneWah)
        set(EvidenceLevel::Calculation, "played without a lane; the switch lanes mute (at the start of each chain) and wah (over the time) "
                                    "set them (BW3 a)");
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

template <typename E>
ParameterSpec list(std::string_view name, std::string_view title, std::string_view group, const std::vector<Field<E>>& entryFields,
                      std::size_t min, std::size_t max, const Value& defaultValue)
{
    ParameterSpec l = spec(name, title, group, ValueKind::List);
    for (const Field<E>& f : entryFields)
    {
        ParameterSpec e = f.spec;
        e.defaultValue = f.read(E{});
        l.fields.push_back(std::move(e));
    }
    l.entriesMin = min;
    l.entriesMax = max;
    l.defaultValue = defaultValue;
    return l;
}

template <typename E>
List listFrom(const std::vector<E>& entries, const std::vector<Field<E>>& entryFields)
{
    List l;
    for (const E& x : entries)
    {
        Values e;
        for (const Field<E>& f : entryFields) e.fields.emplace_back(f.spec.name, f.read(x));
        l.entries.push_back(std::move(e));
    }
    return l;
}

template <typename E>
std::vector<E> entriesFrom(const Value& w, const std::vector<Field<E>>& entryFields)
{
    std::vector<E> v;
    if (const List* l = std::get_if<List>(&w))
        for (const Values& e : l->entries)
        {
            E x{};
            for (const Field<E>& f : entryFields)
                if (const Value* y = e.find(f.spec.name)) f.set(x, *y);
            v.push_back(x);
        }
    return v;
}

std::vector<Valve> valvesOf(const BrassPerformance& s)
{
    std::vector<Valve> v;
    for (const double l : s.valveM) v.push_back(Valve{l});
    return v;
}

/// The lists of a group in their order, with value and spec.
void listsOfGroup(std::string_view group, const BrassPerformance& s, const std::function<void(std::string_view, Value, ParameterSpec)>& doIt)
{
    if (group == "Keys")
        doIt(kKeys, listFrom(s.keys, keyFields()),
            list<Key>(kKeys, "Playable keys (empty = every key of the range)", "Keys", keyFields(), 0, 88, listFrom(s.keys, keyFields())));
    if (group == "Bore")
    {
        doIt(kValves, listFrom(valvesOf(s), valveFields()),
            list<Valve>(kValves, "Valves", "Bore", valveFields(), 0, 8, listFrom(valvesOf(s), valveFields())));
        doIt(kSections, listFrom(s.bore.rest.sections, sectionFields()),
            list<Section>(kSections, "Bore behind the cylinder", "Bore", sectionFields(), 0, 512,
                             listFrom(s.bore.rest.sections, sectionFields())));
    }
    if (group == "Mouthpiece")
        doIt(kMouthpiece, listFrom(s.bore.input.sections, sectionFields()),
            list<Section>(kMouthpiece, "Mouthpiece and mouthpipe (modal: the whole bore)", "Mouthpiece", sectionFields(), 1, 512,
                             listFrom(s.bore.input.sections, sectionFields())));
    if (group == "Breath")
        doIt(kFlow, listFrom(s.flow, flowFields()),
            list<FlowPoint>(kFlow, "Air flow per note and strength (empty = no lungs)", "Breath", flowFields(), 0, 64,
                              listFrom(s.flow, flowFields())));
    if (group == "Breath")
        doIt(kDynamicsTable, listFrom(s.dynamicsTable, dynamicsFields()),
            list<DynamicsPoint>(kDynamicsTable, "Played dynamics per key for the air flow (empty = the strength of the core)", "Breath",
                                dynamicsFields(), 0, 88, listFrom(s.dynamicsTable, dynamicsFields())));
    if (group == "Breath")
        doIt(kSpread, listFrom(s.spread, spreadFields()),
            list<SpreadPoint>(kSpread, "Spread of the intonation per harmonic (empty = no spread)", "Breath", spreadFields(), 0, 64,
                              listFrom(s.spread, spreadFields())));
    if (group == "Mutes")
        doIt(kMutes, listFrom(s.dampers, muteFields()),
            list<Mute>(kMutes, "Mutes", "Mutes", muteFields(), 0, 8, listFrom(s.dampers, muteFields())));
}

ParameterTable buildTable(const Preset& preset)
{
    const BrassPerformance& defaultValue = preset.performance;
    ParameterTable t;
    t.core = std::string(kCoreName);
    t.title = "Lip reed";
    // 3 (S277, 34m-10c, SS1 a): the running stretch in the cylinder as a concave envelope, band-limited
    // 4 (S293, 34m-10g-3): the lip with two oscillations, the air of the played bore
    t.algorithmVersion = 4;
    t.noteMin = kKeyRangeMin;
    t.noteMax = kKeyRangeMax;
    for (const std::string_view g : kGroups) t.groups.emplace_back(g);
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    for (const std::string& group : t.groups)
    {
        for (const Field<BrassPerformance>& f : fields())
            if (f.spec.group == group)
            {
                ParameterSpec a = f.spec;
                a.defaultValue = f.read(defaultValue);
                addSources(a);
                a.sources = sourcesIn(preset, a.name);
                // 34m-10f-5: the fundamental of the open tube only names the partial for the spread — it does not enter
                // the tone
                a.definesSound = a.name != kNameNoteMin && a.name != kNameNoteMax && a.name != kTubeFundamental &&
                                    std::find(std::begin(kTunerOnly), std::end(kTunerOnly), a.name) == std::end(kTunerOnly);
                a.inFingerprint = !isRandomValue(a.name) && a.name != kTubeFundamental &&  // 34m-10d-1: the tuner tunes without
                                                                                           // randomness
                              std::find(std::begin(kChainOnly), std::end(kChainOnly), a.name) == std::end(kChainOnly);  // … and without a chain
                t.values.push_back(std::move(a));
            }
        listsOfGroup(group, defaultValue, [&](std::string_view, Value, ParameterSpec l) {
            addSources(l);
            l.sources = sourcesIn(preset, l.name);
            if (l.name == kFlow || l.name == kDynamicsTable || l.name == kSpread)
            {
                // 34m-10f-1: the flow does not enter the tone — it makes no tuned values stale
                l.definesSound = false;
                l.inFingerprint = false;
            }
            t.values.push_back(std::move(l));
        });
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
    reference.origin = "normiere: peak 0.5 at the middle key of the instrument, level 0 (expression 1), held 1 s (IK2-10 a)";
    reference.definesSound = false;
    t.values.push_back(std::move(reference));
    t.referenceValue = std::string(kReference);
    return t;
}

/// QM1 a: the sources of the values without a curve per preset (34m-7b).
/// The lip, the air and the values of the tuner are the same for all three since 34m-10g-3 (LW1 a, NG1 a, LF1 a).
SourcesPerValue sourcesOfBore(std::vector<std::string> bore)
{
    SourcesPerValue q;
    for (const std::string_view n : {kMouthpiece, kSections, std::string_view("cylinderRadius"), std::string_view("cylinderLength"),
                                     std::string_view("slideMax"), std::string_view("mouthpieceLength")})
        q.emplace_back(std::string(n), bore);
    for (const std::string_view n : {"lipMass", "lipMassFrequency", "lipQ", "lipWidth", "lipGap", "lipGapFrequency", "lipSecondStrength",
                                     "lipSecondRatio", "lipSecondQ"})
        q.emplace_back(std::string(n), std::vector<std::string>{"cullen2000"});
    for (const std::string_view n : {"lipMassExponent", "lipGapExponent"})
        q.emplace_back(std::string(n), std::vector<std::string>{"lumiviz", "gilbert2018", "doc2023"});
    for (const std::string_view n : {"lipSecondFrequency", "lipSecondExponent", "lipSecondMost", "lipSecondRounding"})
        q.emplace_back(std::string(n), std::vector<std::string>{"lumiviz", "gilbert2018", "newton2009"});
    q.emplace_back("airTemperature", std::vector<std::string>{"harrisonharsley2018", "boutin2013"});
    q.emplace_back("pressureMost", std::vector<std::string>{"fletcher1999"});
    for (const std::string_view n : {"slideAllowance", "slideAboveResonance"})
        q.emplace_back(std::string(n), std::vector<std::string>{"lumiviz", "boutin2013", "boutin2020"});
    q.emplace_back("brassiness", std::vector<std::string>{"logie2012"});
    // 34m-10h-1: the motion at the change between two slurred notes
    q.emplace_back("valveTime", std::vector<std::string>{"iwkvienna"});
    q.emplace_back("slideAcceleration", std::vector<std::string>{"ekdahl2001", "kemp2015"});
    return q;
}

}  // namespace

const std::vector<Preset>& presets()
{
    // 34m-10f-1: the sources of the flow law (the alphorn with that of the trombone, FG1 a)
    // 34m-10f-5 (ST1-1 a): plus the spread of the intonation after Bertsch 1998 (on all three, on trombone and alphorn
    // as an assumption)
    const auto includingFlow = [](SourcesPerValue q, std::string source) {
        q.emplace_back(std::string(kFlow), std::vector<std::string>{std::move(source)});
        q.emplace_back(std::string(kSpread), std::vector<std::string>{"bertsch1998"});
        return q;
    };
    static const std::vector<Preset> v = {
        {"trombone", "Trombone", buildDefaultTrombone(), includingFlow(sourcesOfBore({"braden2006", "silva2009"}), "freour2013")},
        {"alphorn", "Alphorn", buildDefaultAlphorn(),
         includingFlow(sourcesOfBore({"marcinno2026", "schneider1995", "silva2009"}), "freour2013")},
        {"trumpet", "Trumpet", buildDefaultTrumpet(), includingFlow(sourcesOfBore({"harrisonharsley2018", "silva2009"}), "freour2010")},
    };
    return v;
}

Values valuesOf(const Preset& preset)
{
    Values w = valuesFrom(preset.performance);
    for (const ParameterSpec& a : coreType().table.values)
        if (a.kind != ValueKind::Curve) w.setSources(a.name, sourcesIn(preset, a.name));
    return w;
}

const CoreType& coreType()
{
    static const CoreType type = [] {
        CoreType t;
        t.table = buildTable(presets().front());
        t.info.computePath = ComputePath::Chain;  // T2 a: a chain of connected notes is one tone
        t.info.velocityLevelInName = true;
        t.info.lanes = {std::string(lane::kExpression), std::string(lane::kPitch), std::string(lane::kVibrato),
                             std::string(kLaneMute), std::string(kLaneWah), std::string(kLaneBreath), std::string(kLaneLip)};
        // 34m-10e (AT3-1 a): *Breath* and *Lip* are lines, not switches
        t.info.lines = {CoreLine{std::string(kLaneBreath), 0.0, kBreathMax, 1.0, ""},  // SB1 a: up to 2
                             CoreLine{std::string(kLaneLip), -kLipCentMax, kLipCentMax, 0.0, "cent"}};
        t.info.breathLine = std::string(kLaneBreath);  // 34m-10f-3: the factor of the flow law is expression × breath
        t.info.spreadLine = std::string(kLaneLip);  // 34m-10f-5 (ST1 a): the offset per occurrence lies on the lip
        t.info.continuousExcitation = true;  // 34m-8 (SK4 a, like ZV3 a): the expression is the blowing pressure, not a
                                             // level
        t.info.blownArticulation = true;  // 34m-8 (BW1 a, BW2 a): fall, doit, growl on the note
        t.info.innerQuantities = {std::string(kInnerCup)};
        t.info.preparationExpensive = true;  // Filters or poles from the bore (up to about 1.2 s for the alphorn on
                                             // threads)
        t.info.bodyOnLayer = false;
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> { return std::make_shared<const BrassCore>(performanceFrom(w)); };
        // 34m-8 (sketch S271): the steps of the lane mute — open, then the kind for each mute of the list
        t.stepNames = [](const Values& w, std::string_view lane) {
            std::vector<std::string> names;
            if (lane != kLaneMute) return names;
            names.emplace_back("open");
            if (const Value* list = w.find(kMutes))
                for (const Mute& d : entriesFrom(*list, muteFields())) names.push_back(d.kind);
            return names;
        };
        // 34m-9 (NT1 a): the playable keys with the natural tone (LR4 a, LR17 a, LR19 a, LR22 a); empty = the whole key
        // range
        t.playableKeysFrom = [](const Values& w) {
            std::vector<PlayableKey> keys;
            if (const Value* list = w.find(kKeys))
                for (const Key& key : entriesFrom(*list, keyFields())) keys.push_back({key.note, key.naturalTone});
            return keys;
        };
        // 34m-10d-1 (SA1 a): randomness as soon as a spread or the jet noise is above 0 (without `performanceFrom`: that
        // prepares the bore)
        t.randomPerOccurrenceFrom = [](const Values& w) {
            return std::any_of(std::begin(kRandomOn), std::end(kRandomOn), [&](std::string_view name) {
                const Value* x = w.find(name);
                const auto* d = x != nullptr ? std::get_if<double>(x) : nullptr;
                return d != nullptr && *d > 0.0;
            });
        };
        // 34m-10f-1, 34m-10f-3 (FS1 a, FS1-1 a): the flow law — the level of the tone (velocity level and factor of the
        // lanes via the tuned curves) through the scale of the pattern against the played dynamics of the key; without
        // a table the strength of the core (velocity level × factor, AT3-2 a). Without `prepare`
        t.flowLawFrom = [](const Values& w) -> FlowLaw {
            auto s = std::make_shared<const BrassPerformance>(performanceUnprepared(w));
            if (!withFlow(*s)) return {};
            return [s](int note, double velocityLevelDb, double factor, double scaleFactor) {
                if (!playable(*s, note)) return 0.0;
                const double f = std::clamp(factor, 0.0, kBreathMax);  // SB1-1 a: above 1 a thrust on the velocity level
                if (s->dynamicsTable.empty())
                    return flowLs(*s, note, levelWithFactor(*s, note, velocityLevelDb, f).strength);  // XB1 a: below 1 too on the velocity level
                const double level = levelDbAt(*s, note, velocityLevelDb, f) / (scaleFactor > 0.0 ? scaleFactor : 1.0);
                return flowLs(*s, note, flowStrengthAtLevel(*s, note, level));
            };
        };
        // 34m-10h-4 (XB2 a): the Creator shows in gray whatever has no effect on this instrument
        t.withoutEffect = [](const Values& w, std::string_view name) -> std::string {
            if (name == "valveTime")
            {
                const Value* v = w.find(kValves);
                const auto* l = v != nullptr ? std::get_if<List>(v) : nullptr;
                return l == nullptr || l->entries.empty() ? "no valves" : std::string();
            }
            if (name == "slideAcceleration" || name == "slideLegatoTongue")
            {
                const Value* z = w.find("slideMax");
                const auto* d = z != nullptr ? std::get_if<double>(z) : nullptr;
                return d == nullptr || *d <= 0.0 ? "no slide" : std::string();
            }
            return {};
        };
        // 34m-10f-5 (ST1 a, ST1-1 a): the spread of the intonation by the partial of the key; none without a table.
        // Without `prepare`
        t.spreadLawFrom = [](const Values& w) -> SpreadLaw {
            auto s = std::make_shared<const BrassPerformance>(performanceUnprepared(w));
            if (s->spread.empty()) return {};
            return [s](int note) { return spreadOnLip(*s, note); };  // ST1-2 a: the SD on the line lip
        };
        return t;
    }();
    return type;
}

Values valuesFrom(const BrassPerformance& performance)
{
    Values w;
    for (const std::string_view group : kGroups)
    {
        for (const Field<BrassPerformance>& f : fields())
            if (f.spec.group == group) w.fields.emplace_back(f.spec.name, f.read(performance));
        listsOfGroup(group, performance, [&](std::string_view name, Value value, ParameterSpec) { w.fields.emplace_back(std::string(name), std::move(value)); });
        if (group == "Tunable")
            for (const TunedField& g : tunedFields()) w.fields.emplace_back(g.name, g.closed(const_cast<BrassPerformance&>(performance)));  // read only
    }
    w.fields.emplace_back(std::string(kReference), performance.outputReference);
    return w;
}

BrassPerformance performanceFrom(const Values& values)
{
    BrassPerformance s = performanceUnprepared(values);
    prepare(s);
    return s;
}

namespace
{

BrassPerformance performanceUnprepared(const Values& values)
{
    BrassPerformance s;
    s.bore.rest.end = Termination::Unflanged;  // LR20 a
    for (const Field<BrassPerformance>& f : fields())
        if (const Value* w = values.find(f.spec.name)) f.set(s, *w);
    if (const Value* w = values.find(kKeys)) s.keys = entriesFrom(*w, keyFields());
    if (const Value* w = values.find(kValves))
    {
        s.valveM.clear();
        for (const Valve& v : entriesFrom(*w, valveFields())) s.valveM.push_back(v.lengthM);
    }
    if (const Value* w = values.find(kMouthpiece)) s.bore.input.sections = entriesFrom(*w, sectionFields());
    if (const Value* w = values.find(kSections)) s.bore.rest.sections = entriesFrom(*w, sectionFields());
    if (const Value* w = values.find(kMutes)) s.dampers = entriesFrom(*w, muteFields());
    if (const Value* w = values.find(kFlow)) s.flow = entriesFrom(*w, flowFields());
    if (const Value* w = values.find(kDynamicsTable)) s.dynamicsTable = entriesFrom(*w, dynamicsFields());
    if (const Value* w = values.find(kSpread)) s.spread = entriesFrom(*w, spreadFields());
    for (const TunedField& g : tunedFields())
        if (const Value* w = values.find(g.name))
            if (const Curve* k = std::get_if<Curve>(w)) g.closed(s) = *k;
    if (const Value* w = values.find(kReference))
        if (const auto* d = std::get_if<double>(w)) s.outputReference = *d;
    return s;
}

}  // namespace

BrassStroke strokeFrom(const ToneJob& job, const BrassPerformance& performance)
{
    BrassStroke a;
    a.rate = static_cast<int>(job.rate);
    a.seed = job.seed;  // 34m-10d-1 (SA1 a): per occurrence from the app
    a.expression = 1.0;  // SK4 a: without a lane "as the note is played"
    if (job.notes.empty()) return a;
    const ChainNote& first = job.notes.front();
    a.chain.clear();
    for (const ChainNote& n : job.notes)
        a.chain.push_back(ChainLink{static_cast<double>(n.start - first.start) / job.rate, n.note, targetToneHz(performance, n.note), n.growl, n.slur});
    a.holdS = static_cast<double>(job.notes.back().end - first.start) / job.rate;
    // BW1 a: fall and doit on the note that ends the chain
    switch (job.notes.back().endGesture)
    {
    case EndGesture::Fall: a.end = EndKind::Fall; break;
    case EndGesture::Doit: a.end = EndKind::Doit; break;
    case EndGesture::None: break;
    }
    // the value at the start of the chain; if the lane runs (more than one point), the core reads it over time (34m-8
    // like ZV3 a), in frames from the start of the first note
    const auto isMoving = [](const Lane* s) { return s != nullptr && s->points.size() > 1; };
    const auto fromStart = [&](const Lane& s, double from, double to) {
        Lane v = s;
        for (LanePoint& p : v.points)
        {
            p.frame -= first.start;
            p.value = std::clamp(p.value, from, to);
        }
        return v;
    };
    constexpr double kUnlimited = 1e300;
    // BD1 a, BD3 a (S272): the velocity level sets the strength on the curve of the key, times the expression (SK4 a);
    // below the dynamics of the key expression 0 and the remainder as a level; at velocity level 0 exactly 1
    // 34m-10h-1: per link of the chain with its key and velocity level; the contours of a link only in the window
    // [from, to] in which it sounds or passes over into the neighboring link
    const Lane* e = findLane(job, lane::kExpression);
    const Lane* breathLane = findLane(job, kLaneBreath);
    const auto strengthOf = [&](const ChainNote& note, Frames from, Frames to) {
        LinkStrength g;
        const int velocityLevelDb = note.velocityLevel.value_or(job.velocityLevel);
        const auto inWindow = [&](Lane v) {
            if (v.points.empty() || (v.points.front().frame >= from && v.points.back().frame <= to)) return v;
            Lane t{v.name, {}};
            if (v.points.front().frame < from) t.points.push_back({from, laneValue(v, from, 1.0)});
            for (const LanePoint& p : v.points)
                if (p.frame >= from && p.frame <= to) t.points.push_back(p);
            if (v.points.back().frame > to) t.points.push_back({to, laneValue(v, to, 1.0)});
            return t;
        };
        const dynamics::AtLevel velocityLevel = levelAt(performance, note.note, velocityLevelDb);
        g.expression = velocityLevel.strength;
        g.level = velocityLevel.level;
        // XB1 a (S296): expression × breath acts on the velocity level in dB (`levelWithFactor`), above 1 a thrust
        // (SB1-1 a), below the dynamics of the key the remainder as a level; if one of the two runs, per millisecond.
        // Lanes that are 1 everywhere change no bit
        const auto isEffective = [](const Lane* s) {
            return s != nullptr && std::any_of(s->points.begin(), s->points.end(), [](const LanePoint& p) { return p.value != 1.0; });
        };
        if (isEffective(e) || isEffective(breathLane))
        {
            const Lane ea = e != nullptr ? inWindow(fromStart(*e, 0.0, 1.0)) : Lane{};
            const Lane aa = breathLane != nullptr ? inWindow(fromStart(*breathLane, 0.0, kBreathMax)) : Lane{};
            dynamics::LevelContour v = dynamics::levelContour(ea, aa, job.rate, [&](double f) { return levelWithFactor(performance, note.note, velocityLevelDb, f); });
            g.expression = v.start.strength;
            g.level = v.start.level;
            g.expressionContour = std::move(v.strength);
            g.levelContour = std::move(v.rest);
        }
        return g;
    };
    constexpr Frames kFromStart = std::numeric_limits<Frames>::min(), kToEnd = std::numeric_limits<Frames>::max();
    if (job.notes.size() == 1)
    {
        LinkStrength g = strengthOf(first, kFromStart, kToEnd);
        a.expression = g.expression;
        a.level = g.level;
        a.expressionContour = std::move(g.expressionContour);
        a.levelContour = std::move(g.levelContour);
    }
    else
    {
        const auto rim = static_cast<Frames>(std::ceil(0.5 * kPressureTransitionS * job.rate));
        for (std::size_t i = 0; i < job.notes.size(); ++i)
        {
            const Frames begin = job.notes[i].start - first.start;
            const Frames from = i == 0 ? kFromStart : std::min(job.notes[i - 1].start - first.start, begin - rim);
            const Frames to = i + 1 == job.notes.size() ? kToEnd : job.notes[i + 1].start - first.start + rim;
            a.perLink.push_back(strengthOf(job.notes[i], from, to));
        }
        a.expression = a.perLink.front().expression;
        a.level = a.perLink.front().level;
    }
    // 34m-10e (AT3 a): the *Lip* line in cents
    if (const Lane* l = findLane(job, kLaneLip); l != nullptr && !l->points.empty())
    {
        a.lipCent = std::clamp(laneValue(*l, first.start, 0.0), -kLipCentMax, kLipCentMax);
        if (isMoving(l)) a.lipContour = fromStart(*l, -kLipCentMax, kLipCentMax);
    }
    if (const Lane* p = findLane(job, lane::kPitch))
    {
        a.pitchCent = laneValue(*p, first.start, 0.0);
        if (isMoving(p)) a.pitchContour = fromStart(*p, -kUnlimited, kUnlimited);
    }
    if (const Lane* v = findLane(job, lane::kVibrato))
    {
        a.vibratoCent = laneValue(*v, first.start, 0.0);
        if (isMoving(v)) a.vibratoContour = fromStart(*v, -kUnlimited, kUnlimited);
    }
    // BW3 a: the mute at the start of the chain (0 = open, k = the k-th of the list), the hand on the mute over time
    // BW5 a: a switch lane applies from its first point on; before that the default of the instrument (like
    // `switchesAtOnset`)
    double damper = performance.defaultMute;
    if (const Lane* d = findLane(job, kLaneMute); d != nullptr && !d->points.empty() && d->points.front().frame <= first.start)
        damper = laneValue(*d, first.start, damper);
    const auto k = static_cast<int>(std::lround(std::clamp(damper, 0.0, 8.0)));
    a.dampers = k >= 1 && k <= static_cast<int>(performance.dampers.size()) ? k - 1 : -1;
    if (const Lane* w = findLane(job, kLaneWah); w != nullptr && !w->points.empty())
    {
        const Lane begin = fromStart(*w, 0.0, 1.0);
        if (begin.points.front().frame > 0)
        {
            const double defaultValue = std::clamp(performance.defaultWah, 0.0, 1.0);
            a.wah = {{0.0, defaultValue}, {static_cast<double>(begin.points.front().frame) / job.rate, defaultValue}};
        }
        for (const LanePoint& p : begin.points)
            a.wah.emplace_back(std::max(0.0, static_cast<double>(p.frame) / job.rate), p.value);
    }
    else if (performance.defaultWah < 1.0)
        a.wah = {{0.0, std::clamp(performance.defaultWah, 0.0, 1.0)}};
    return a;
}

BrassCore::BrassCore(BrassPerformance performance) : m_performance(std::move(performance)) {}

Frames BrassCore::tail(const ToneJob& job, Frames maximum) const
{
    if (job.notes.empty()) return std::min<Frames>(maximum, 1);
    // BW4 a: the tuned release tail at the key of the last note (measured at pp, where it rings longest)
    const int note = std::clamp(job.notes.back().note, m_performance.noteMin, m_performance.noteMax);
    const double s = m_performance.tailPerNote.points.empty() ? 1.0 : std::max(0.0, valueAtNote(m_performance.tailPerNote, note, Scale::Logarithmic));
    const auto f = static_cast<Frames>(std::ceil(s * job.rate));
    return std::clamp<Frames>(f, 1, std::max<Frames>(1, maximum));
}

void BrassCore::compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const
{
    if (job.notes.empty())
    {
        tone.assign(static_cast<std::size_t>(std::max<Frames>(0, job.frames)), 0.0f);
        return;
    }
    const bool cup = innerQuantities != nullptr && std::find(innerQuantities->requested.begin(), innerQuantities->requested.end(), kInnerCup) != innerQuantities->requested.end();
    BrassInner i;
    i.rememberCup = cup;
    computeBrassTone(m_performance, strokeFrom(job, m_performance), tone, job.frames, cup ? &i : nullptr);
    if (cup) innerQuantities->result.push_back(InnerQuantity{std::string(kInnerCup), "Pa", std::move(i.cup)});
}

}  // namespace lumi::core_models::brass
