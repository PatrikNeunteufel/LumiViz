/**
 * @file ReedPipeCore.cpp
 * @brief InstrumentModels, core `reedPipe`: table, values ↔ performance, adapter, presets (derivation in the header)
 */
#include "InstrumentModels/woodwind/ReedPipeCore.hpp"

#include "ReedPipeGoals.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <functional>
#include <memory>
#include <utility>

namespace lumi::core_models::woodwind
{

namespace
{

constexpr int kKeyRangeMin = 21;   // A0
constexpr int kKeyRangeMax = 108;  // C8
constexpr double kBreathMax = 2.0;  // as on brass (SB1 a)

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kFingerings = "fingerings";
constexpr std::string_view kSections = "boreSections";
constexpr std::string_view kHoles = "toneHoles";
constexpr std::string_view kChannel = "reedChannel";
constexpr std::string_view kTrillLipHeld = "trillLipHeld";
constexpr std::string_view kBoundNotes = "Bound notes";  // 37-8a, as for the brass
constexpr std::string_view kTongueSound = "Tongue and sound";  // 37-8c
constexpr std::string_view kGroups[] = {"Keys", "Bore", "Reed", "Blowing", kBoundNotes, kTongueSound, "Breath", "Goals", "Tunable", "Output"};
/// The tuner computes neither with a soft attack nor with the lines and the vibrato.
constexpr std::string_view kPlayerOnly[] = {kLaneSoft, "softStrength", "softTime", "lipReach", "vibratoRate"};
/// With one of these above 0 every occurrence of a note sounds different (SA1 a).
constexpr std::string_view kRandomOn[] = {"pitchSpreadPp", "pitchSpreadMf", "pitchSpreadFf", "strengthSpreadPp", "strengthSpreadMf", "strengthSpreadFf",
                                          "jetNoisePp",    "jetNoiseMf",    "jetNoiseFf"};
constexpr std::string_view kBreathGroup = "Breath";
constexpr std::string_view kGoals = "Goals";
constexpr std::string_view kGoalTimbre = "goalTimbre";
constexpr std::string_view kGoalPressure = "goalPressure";

ParameterSpec spec(std::string_view name, std::string_view title, std::string_view group, ValueKind kind, std::string_view unit = {}, double from = 0.0,
                   double to = 1.0)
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

/// A value of S in the table: spec, reading, setting.
template <typename S>
struct Field
{
    ParameterSpec spec;
    std::function<Value(const S&)> read;
    std::function<void(S&, const Value&)> set;
};

/// `at` gives the field for a changeable S.
template <typename S, typename T>
Field<S> field(ParameterSpec a, std::function<T&(S&)> at)
{
    using Stored = std::conditional_t<std::is_same_v<T, bool>, bool, std::conditional_t<std::is_integral_v<T>, std::int64_t, T>>;
    return {std::move(a), [at](const S& s) { return Value{static_cast<Stored>(at(const_cast<S&>(s)))}; },  // read only
            [at](S& s, const Value& w) {
                if (const auto* x = std::get_if<Stored>(&w)) at(s) = static_cast<T>(*x);
            }};
}
template <typename S>
Field<S> number(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from, double to, double S::* m)
{
    return field<S, double>(spec(name, title, group, ValueKind::Number, unit, from, to), [m](S& s) -> double& { return s.*m; });
}
template <typename S>
Field<S> integer(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from, double to, int S::* m)
{
    return field<S, int>(spec(name, title, group, ValueKind::Integer, unit, from, to), [m](S& s) -> int& { return s.*m; });
}
Field<ReedPipePerformance> ofInstrument(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from, double to,
                                        double Woodwind::* m)
{
    return field<ReedPipePerformance, double>(spec(name, title, group, ValueKind::Number, unit, from, to),
                                              [m](ReedPipePerformance& s) -> double& { return s.instrument.*m; });
}
Field<ReedPipePerformance> ofReed(std::string_view name, std::string_view title, std::string_view unit, double from, double to, double ReedShape::* m)
{
    return field<ReedPipePerformance, double>(spec(name, title, "Reed", ValueKind::Number, unit, from, to),
                                              [m](ReedPipePerformance& s) -> double& { return s.instrument.reed.*m; });
}
/// A value of the group *Breath* at pp, mf or ff.
Field<ReedPipePerformance> ofBreath(std::string_view name, std::string_view title, std::string_view unit, double from, double to,
                                    PerStrength ReedPipePerformance::* m, double PerStrength::* at)
{
    return field<ReedPipePerformance, double>(spec(name, title, kBreathGroup, ValueKind::Number, unit, from, to),
                                              [m, at](ReedPipePerformance& s) -> double& { return s.*m.*at; });
}

/// A value that acts only between two bound notes: adjustable, and nothing is tuned with it.
Field<ReedPipePerformance> ofBoundNotes(std::string_view name, std::string_view title, std::string_view unit, double from, double to, double ReedPipePerformance::* m)
{
    Field<ReedPipePerformance> f = number<ReedPipePerformance>(name, title, kBoundNotes, unit, from, to, m);
    f.spec.adjustable = true;
    return f;
}

Field<ReedPipePerformance> ofTongueSound(std::string_view name, std::string_view title, std::string_view unit, double from, double to, double ReedPipePerformance::* m)
{
    Field<ReedPipePerformance> f = ofBoundNotes(name, title, unit, from, to, m);
    f.spec.group = std::string(kTongueSound);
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

const std::vector<Field<ToneHole>>& holeFields()
{
    static const std::vector<Field<ToneHole>> f = {
        number<ToneHole>("position", "Distance from the input", "", "m", 0.0, 20.0, &ToneHole::positionM),
        number<ToneHole>("radius", "Radius", "", "m", 1e-5, 0.1, &ToneHole::radiusM),
        number<ToneHole>("chimney", "Chimney height", "", "m", 0.0, 0.2, &ToneHole::chimneyM),
        number<ToneHole>("outerRadius", "Radius of the body (0 = flat)", "", "m", 0.0, 1.0, &ToneHole::outerRadiusM),
        number<ToneHole>("mouthExtra", "Extra length under the open pad", "", "m", 0.0, 0.1, &ToneHole::mouthExtraM),
        number<ToneHole>("padAbsorption", "Absorption of the closed pad", "", "", 0.0, 1.0, &ToneHole::padAbsorption),
        number<ToneHole>("place", "Place along the body (-1 = distance)", "", "m", -1.0, 20.0, &ToneHole::placeM),
    };
    return f;
}

/// An entry of the list `fingerings`; bit k of `open` is hole k.
struct FingeringRow
{
    int key = 60, resonance = 1, open = 0, half = -1;
};

const std::vector<Field<FingeringRow>>& fingeringFields()
{
    static const std::vector<Field<FingeringRow>> f = {
        integer<FingeringRow>("key", "Key", "", "MIDI", kKeyRangeMin, kKeyRangeMax, &FingeringRow::key),
        integer<FingeringRow>("resonance", "Resonance that carries the note", "", "", 1, 3, &FingeringRow::resonance),
        integer<FingeringRow>("open", "Open holes (bit k = hole k)", "", "", 0, 2147483647.0, &FingeringRow::open),
        integer<FingeringRow>("half", "Half open hole (-1 = none)", "", "", -1, 30, &FingeringRow::half),
    };
    return f;
}

std::vector<FingeringRow> rowsOf(const Woodwind& w)
{
    std::vector<FingeringRow> rows;
    for (const Fingering& f : w.fingerings)
    {
        FingeringRow r{f.key, f.resonance, 0, f.half};
        for (const int hole : f.open) r.open |= 1 << hole;
        rows.push_back(r);
    }
    return rows;
}

/// Holes that the instrument does not have are dropped, of a key named twice the first fingering holds.
std::vector<Fingering> fingeringsOf(const std::vector<FingeringRow>& rows, int holes)
{
    std::vector<Fingering> all;
    for (const FingeringRow& r : rows)
    {
        if (std::any_of(all.begin(), all.end(), [&](const Fingering& f) { return f.key == r.key; })) continue;
        Fingering f{r.key, r.resonance, {}, -1};
        for (int k = 0; k < std::min(holes, 31); ++k)
            if ((r.open >> k & 1) != 0) f.open.push_back(k);
        if (std::find(f.open.begin(), f.open.end(), r.half) != f.open.end()) f.half = r.half;
        all.push_back(std::move(f));
    }
    std::sort(all.begin(), all.end(), [](const Fingering& a, const Fingering& b) { return a.key < b.key; });
    return all;
}

const std::vector<Field<ReedPipeGoal::Timbre>>& timbreFields()
{
    using T = ReedPipeGoal::Timbre;
    static const std::vector<Field<T>> f = [] {
        std::vector<Field<T>> v = {
            integer<T>("resonance", "Resonance that carries the note", "", "", 1, 3, &T::resonance),
            number<T>("strength", "Strength (0 = pp, 1 = ff)", "", "", 0.0, 1.0, &T::strength),
            number<T>("centroid", "Centroid of the partials", "", "", 1.0, 40.0, &T::centroid),
        };
        const char* const titles[] = {
            "Partial 1 of the whole tone", "Partial 2 of the whole tone", "Partial 3 of the whole tone", "Partial 4 of the whole tone", "Partial 5 of the whole tone",
            "Partial 6 of the whole tone", "Partial 7 of the whole tone", "Partial 8 of the whole tone", "Partial 9 of the whole tone", "Partial 10 of the whole tone"};
        for (std::size_t h = 0; h < 10; ++h)
            v.push_back(field<T, double>(spec("partial" + std::to_string(h + 1), titles[h], "", ValueKind::Number, "dB", -120.0, 0.0),
                                         [h](T& t) -> double& { return t.partialDb[h]; }));
        return v;
    }();
    return f;
}

const std::vector<Field<ReedPipeGoal::Pressure>>& pressureFields()
{
    using T = ReedPipeGoal::Pressure;
    static const std::vector<Field<T>> f = {
        integer<T>("key", "Key", "", "MIDI", kKeyRangeMin, kKeyRangeMax, &T::key),
        number<T>("ppFrom", "Least pressure, pp", "", "Pa", 1.0, 1e5, &T::ppFrom),
        number<T>("ppTo", "Greatest pressure, pp", "", "Pa", 1.0, 1e5, &T::ppTo),
        number<T>("ffFrom", "Least pressure, ff", "", "Pa", 1.0, 1e5, &T::ffFrom),
        number<T>("ffTo", "Greatest pressure, ff", "", "Pa", 1.0, 1e5, &T::ffTo),
    };
    return f;
}

/// A value of the group *Goals*.
Field<ReedPipePerformance> ofGoal(std::string_view name, std::string_view title, std::string_view unit, double from, double to, double ReedPipeGoal::* m)
{
    return field<ReedPipePerformance, double>(spec(name, title, kGoals, ValueKind::Number, unit, from, to), [m](ReedPipePerformance& s) -> double& { return s.goal.*m; });
}
Field<ReedPipePerformance> ofGoal(std::string_view name, std::string_view title, std::string_view unit, double from, double to,
                                  ReedPipeGoal::Range ReedPipeGoal::* m, double ReedPipeGoal::Range::* end)
{
    return field<ReedPipePerformance, double>(spec(name, title, kGoals, ValueKind::Number, unit, from, to),
                                              [m, end](ReedPipePerformance& s) -> double& { return s.goal.*m.*end; });
}

/// The values except the lists and the tuned ones, in the order of the table.
const std::vector<Field<ReedPipePerformance>>& fields()
{
    using P = ReedPipePerformance;
    static const std::vector<Field<P>> f = {
        integer<P>(kNameNoteMin, "Lowest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &P::noteMin),
        integer<P>(kNameNoteMax, "Highest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &P::noteMax),
        field<P, double>(spec("endPlace", "Place of the end along the body (-1 = length)", "Bore", ValueKind::Number, "m", -1.0, 20.0),
                         [](P& s) -> double& { return s.instrument.bore.endPlaceM; }),
        ofInstrument("halfHoleRadius", "Radius of a half open finger hole", "Bore", "m", 0.0, 0.1, &Woodwind::halfRadiusM),
        ofInstrument("inputShortening", "Taken off at the input for the reed", "Bore", "m", 0.0, 0.1, &Woodwind::shortenedM),
        number<P>("airTemperature", "Temperature of the (dry) air in the played bore", "Bore", "°C", 0.0, 45.0, &P::airC),
        number<P>("jetLoss", "Loss of the jet in the register hole", "Bore", "", 0.0, 5.0, &P::jetLoss),
        ofInstrument("coneTip", "Cone as a mass of this length (0 = cylinder)", "Bore", "m", 0.0, 10.0, &Woodwind::coneTipM),
        ofInstrument("coneFactor", "Wave impedance beside that mass", "Bore", "", 0.1, 10.0, &Woodwind::coneFactor),
        {spec("reflectionLength", "Length of the reflection at 48 kHz", "Bore", ValueKind::Integer, "samples", 256, 16384),
         [](const P& s) { return Value{static_cast<std::int64_t>(s.instrument.reflectionTaps)}; },
         [](P& s, const Value& w) {
             if (const auto* x = std::get_if<std::int64_t>(&w)) s.instrument.reflectionTaps = static_cast<std::size_t>(*x);
         }},
        field<P, bool>(spec("twoBlades", "Double reed", "Reed", ValueKind::Switch), [](P& s) -> bool& { return s.instrument.reed.twoBlades; }),
        ofReed("reedArea", "Area of the blade under pressure", "m²", 1e-7, 1e-2, &ReedShape::areaM2),
        ofReed("reedWidth", "Width of the slit", "m", 1e-4, 0.1, &ReedShape::widthM),
        ofReed("layStiffness", "Contact stiffness of the lay", "Pa/m²", 0.0, 1e15, &ReedShape::contact),
        ofReed("layGap", "Opening at which the reed touches the lay", "m", 0.0, 1e-2, &ReedShape::contactGapM),
        ofReed("layDamping", "Contact damping of the lay", "s/m", 0.0, 1000.0, &ReedShape::contactDamping),
        ofInstrument("reedVolume", "Volume of mouthpiece and reed", "Reed", "m³", 0.0, 1e-3, &Woodwind::playedVolumeM3),
        number<P>("attackTime", "Rise of the pressure", "Blowing", "s", 1e-4, 1.0, &P::attackS),
        number<P>("tongueTime", "Release of the tongue", "Blowing", "s", 1e-4, 0.1, &P::tongueS),
        number<P>("pressureRelease", "Release of the pressure", "Blowing", "s", 1e-4, 2.0, &P::releaseS),
        integer<P>(kLaneSoft, "Soft attack (0 = off, 1 = on)", "Blowing", "", 0, 1, &P::soft),
        number<P>("softStrength", "Soft attack: strength at the start", "Blowing", "", 0.0, 1.0, &P::softStrength),
        number<P>("softTime", "Soft attack: growing time", "Blowing", "s", 0.0, 2.0, &P::softS),
        number<P>("lipReach", "Lip lane: opening at the end of the lane", "Blowing", "", 1.0, 3.0, &P::lipReach),
        number<P>("vibratoRate", "Vibrato rate", "Blowing", "Hz", 0.1, 20.0, &P::vibratoHz),
        ofBoundNotes("fingerTime", "Fingers: time of the change", "s", 1e-3, 0.2, &P::fingerS),
        ofBoundNotes("stepTime", "Step up to a whole tone: time of the change", "s", 1e-3, 0.2, &P::stepS),
        ofBoundNotes("stepDamping", "Step up to a whole tone: damping of the lip", "", 1.0, 10.0, &P::stepDamping),
        ofBoundNotes("lipMoveTime", "Lip: time of the change", "s", 1e-3, 0.5, &P::lipMoveS),
        ofBoundNotes("slurDamping", "Legato: damping of the lip at the change", "", 1.0, 10.0, &P::slurDamping),
        ofBoundNotes("slurDampingTime", "Legato: time of that damping", "s", 1e-3, 0.5, &P::slurDampingS),
        ofBoundNotes("softTongueDepth", "Soft tongue depth", "", 0.0, 1.0, &P::softTongueDepth),
        ofBoundNotes("softTongueWidth", "Soft tongue width", "s", 0.005, 0.3, &P::softTongueS),
        ofBoundNotes("glissandoTime", "Slide time per semitone", "s", 0.025, 1.0, &P::slideS),
        ofBoundNotes("slideSmooth", "Slide: gliding pitch (0 = chromatic run)", "", 0.0, 1.0, &P::slideSmooth),
        ofBoundNotes("endDepth", "Fall / doit: depth", "semitones", 0.0, 12.0, &P::endDepth),
        ofBoundNotes("endLength", "Fall / doit: length", "s", 0.01, 2.0, &P::endLengthS),
        []
        {
            Field<P> f = integer<P>(kTrillLipHeld, "Trill: the lip stays as for the note (0 = off, 1 = on)", kBoundNotes, "", 0, 1, &P::trillLipHeld);
            f.spec.adjustable = true;
            return f;
        }(),
        ofTongueSound("staccatoPart", "Staccato: part of the written length", "", 0.05, 1.0, &P::staccatoPart),
        ofTongueSound("staccatoLongest", "Staccato: longest note", "s", 0.02, 5.0, &P::staccatoLongestS),
        ofTongueSound("staccatoTongue", "Staccato: the tongue comes to the reed", "s", 1e-3, 0.1, &P::staccatoTongueS),
        ofTongueSound("slapDepth", "Slap: the reed is pulled off, against its opening", "", 0.0, 10.0, &P::slapDepth),
        ofTongueSound("slapBlowing", "Slap: blowing pressure after it (0 = only the slap)", "", 0.0, 1.0, &P::slapBlowing),
        ofTongueSound("slapDamping", "Slap: damping of the lip after it", "", 1.0, 20.0, &P::slapDamping),
        ofTongueSound("flutterRate", "Flutter tongue: rate", "Hz", 1.0, 80.0, &P::flutterHz),
        ofTongueSound("flutterDepth", "Flutter tongue: depth in strength", "", 0.0, 1.0, &P::flutterDepth),
        ofTongueSound("growlInterval", "Growl: sung interval to the note", "semitones", -36.0, 36.0, &P::growlInterval),
        ofTongueSound("growlDepth", "Growl: sung pressure against the blowing pressure", "", 0.0, 1.0, &P::growlDepth),
        ofTongueSound("subtoneStrength", "Subtone: part of the strength", "", 0.0, 1.0, &P::subtoneStrength),
        ofTongueSound("subtoneOpening", "Subtone: opening of the reed", "", 0.3, 2.0, &P::subtoneOpening),
        ofTongueSound("subtonePressure", "Subtone: blowing pressure", "", 0.1, 1.5, &P::subtonePressure),
        ofTongueSound("subtoneNoise", "Subtone: breath noise", "", 0.0, 10.0, &P::subtoneNoise),
        ofBreath("pitchSpreadPp", "Pitch: natural spread, pp", "cent", 0.0, 50.0, &P::pitchSpreadCent, &PerStrength::pp),
        ofBreath("pitchSpreadMf", "Pitch: natural spread, mf", "cent", 0.0, 50.0, &P::pitchSpreadCent, &PerStrength::mf),
        ofBreath("pitchSpreadFf", "Pitch: natural spread, ff", "cent", 0.0, 50.0, &P::pitchSpreadCent, &PerStrength::ff),
        ofBreath("strengthSpreadPp", "Strength: natural spread, pp", "", 0.0, 0.3, &P::strengthSpread, &PerStrength::pp),
        ofBreath("strengthSpreadMf", "Strength: natural spread, mf", "", 0.0, 0.3, &P::strengthSpread, &PerStrength::mf),
        ofBreath("strengthSpreadFf", "Strength: natural spread, ff", "", 0.0, 0.3, &P::strengthSpread, &PerStrength::ff),
        ofBreath("spreadCornerPp", "Natural spread: corner frequency, pp", "Hz", 0.05, 20.0, &P::spreadCornerHz, &PerStrength::pp),
        ofBreath("spreadCornerMf", "Natural spread: corner frequency, mf", "Hz", 0.05, 20.0, &P::spreadCornerHz, &PerStrength::mf),
        ofBreath("spreadCornerFf", "Natural spread: corner frequency, ff", "Hz", 0.05, 20.0, &P::spreadCornerHz, &PerStrength::ff),
        ofBreath("jetNoisePp", "Breath noise: turbulence of the jet, pp", "", 0.0, 1.0, &P::jetNoise, &PerStrength::pp),
        ofBreath("jetNoiseMf", "Breath noise: turbulence of the jet, mf", "", 0.0, 1.0, &P::jetNoise, &PerStrength::mf),
        ofBreath("jetNoiseFf", "Breath noise: turbulence of the jet, ff", "", 0.0, 1.0, &P::jetNoise, &PerStrength::ff),
        number<P>("jetNoiseQ", "Breath noise: quality factor of the band", kBreathGroup, "", 0.1, 20.0, &P::jetNoiseQ),
        number<P>("jetNoisePerVelocity", "Breath noise: band centre per jet velocity", kBreathGroup, "Hz/(m/s)", 0.0, 1000.0, &P::jetNoisePerU),
        ofGoal("goalTilt", "Loudness over the keys", "dB/octave", -20.0, 20.0, &ReedPipeGoal::tiltDbPerOctave),
        ofGoal("goalDynamics", "Loudness from pp to ff", "dB", 0.0, 60.0, &ReedPipeGoal::dynamicsDb),
        ofGoal("goalTolerance", "Tolerance of the timbre (1 = 3 and 5 dB)", "", 0.1, 10.0, &ReedPipeGoal::timbreTolerance),
        ofGoal("goalClosingFrom", "Least closing pressure, ff", "Pa", 1.0, 1e6, &ReedPipeGoal::closingPa, &ReedPipeGoal::Range::from),
        ofGoal("goalClosingTo", "Greatest closing pressure, ff", "Pa", 1.0, 1e6, &ReedPipeGoal::closingPa, &ReedPipeGoal::Range::to),
        ofGoal("goalOpeningFrom", "Least opening, ff", "m", 1e-6, 1e-2, &ReedPipeGoal::openingM, &ReedPipeGoal::Range::from),
        ofGoal("goalOpeningTo", "Greatest opening, ff", "m", 1e-6, 1e-2, &ReedPipeGoal::openingM, &ReedPipeGoal::Range::to),
        ofGoal("goalResonanceFrom", "Least resonance of the reed", "Hz", 50.0, 20000.0, &ReedPipeGoal::resonanceHz, &ReedPipeGoal::Range::from),
        ofGoal("goalResonanceTo", "Greatest resonance of the reed", "Hz", 50.0, 20000.0, &ReedPipeGoal::resonanceHz, &ReedPipeGoal::Range::to),
        ofGoal("goalLeastOpening", "Least opening at pp relative to ff", "", 0.05, 1.0, &ReedPipeGoal::leastOpening),
    };
    return f;
}

struct TunedField
{
    std::string name, title, unit, origin;
    double from, to;
    Scale scale;
    std::function<Curve&(ReedPipePerformance&)> at;
};

const std::vector<TunedField>& tunedFields()
{
    using P = ReedPipePerformance;
    static const std::vector<TunedField> f = [] {
        const std::string way = "tuned through the model (RO14 a): blowing pressure and lip per key so that it plays its register at the pitch, level and "
                                "timbre of its strength; between pp and ff geometrically";
        std::vector<TunedField> v = {
            {"blowingPressurePp", "Blowing pressure per key, pp", "Pa", way, 1.0, 1e5, Scale::Logarithmic, &P::pressurePp},
            {"blowingPressureFf", "Blowing pressure per key, ff", "Pa", way, 1.0, 1e5, Scale::Logarithmic, &P::pressureFf},
            {"closingPressurePp", "Closing pressure of the reed, pp", "Pa", way, 1.0, 1e6, Scale::Logarithmic, &P::closingPp},
            {"closingPressureFf", "Closing pressure of the reed, ff", "Pa", way, 1.0, 1e6, Scale::Logarithmic, &P::closingFf},
            {"reedOpeningPp", "Opening of the reed at rest, pp", "m", way, 1e-6, 1e-2, Scale::Logarithmic, &P::openingPp},
            {"reedOpeningFf", "Opening of the reed at rest, ff", "m", way, 1e-6, 1e-2, Scale::Logarithmic, &P::openingFf},
            {"reedResonance", "Resonance of the reed under the lip", "Hz", way, 50.0, 20000.0, Scale::Logarithmic, &P::resonance},
            {"reedDampingPp", "Damping of the reed under the lip, pp", "", way, 1e-3, 100.0, Scale::Logarithmic, &P::dampingPp},
            {"reedDampingFf", "Damping of the reed under the lip, ff", "", way, 1e-3, 100.0, Scale::Logarithmic, &P::dampingFf},
        };
        const std::string pitch = "tuned through the model: what the steady tone of the key lacks to its pitch";
        v.push_back({"pitchCorrectionPp", "Pitch correction, pp", "cent", pitch, -600.0, 600.0, Scale::Linear, &P::correctionPp});
        v.push_back({"pitchCorrectionMf", "Pitch correction, mf", "cent", pitch, -600.0, 600.0, Scale::Linear, &P::correctionMf});
        v.push_back({"pitchCorrectionFf", "Pitch correction, ff", "cent", pitch, -600.0, 600.0, Scale::Linear, &P::correctionFf});
        for (int k = 0; k < dynamics::kLevels; ++k)
            v.push_back({dynamics::levelName(k), "Strength at " + std::to_string(dynamics::velocityLevelDb(k)) + " dB", "",
                         "tuned through the model: the strength at which the steady tone of the key sounds this many dB quieter than at strength 1", 0.0,
                         1.0, Scale::Linear, [k](P& s) -> Curve& { return s.strengthPerLevel[static_cast<std::size_t>(k)]; }});
        v.push_back({std::string(dynamics::kDynamics), "Dynamic range", "dB",
                     "tuned through the model: how much quieter the steady tone of the key sounds at strength 0 than at 1; below it the output is lowered", 0.0,
                     120.0, Scale::Linear, &P::dynamicsDb});
        v.push_back({"releaseTime", "Release time per key", "s",
                     "tuned through the model: after the end of the note until the sound stays 60 dB below the held note", 0.001, 20.0, Scale::Logarithmic,
                     &P::tail});
        const std::string air = "tuned through the model: the mean air through the slit of the held tone, for the lungs (not used for the sound); no flow of players per key was "
                                "found, on the bassoon it lies in the range of Grothe 2014 Fig. 5.12, on the others below the greatest flow after Bouhuys (in Cugell 1986)";
        v.push_back({"airFlowPp", "Air flow, pp", "l/s", air, 1e-4, 10.0, Scale::Logarithmic, &P::airFlowPp});
        v.push_back({"airFlowMf", "Air flow, mf", "l/s", air, 1e-4, 10.0, Scale::Logarithmic, &P::airFlowMf});
        v.push_back({"airFlowFf", "Air flow, ff", "l/s", air, 1e-4, 10.0, Scale::Logarithmic, &P::airFlowFf});
        return v;
    }();
    return f;
}

/// Evidence level and origin of the defaults (table-wide, the text names all instruments; details in `Bores.hpp`).
void addOrigin(ParameterSpec& a)
{
    const auto set = [&](EvidenceLevel level, std::string text) {
        a.evidenceLevel = level;
        a.origin = std::move(text);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax) set(EvidenceLevel::Calculation, "the range of the fingerings");
    else if (n == kFingerings)
        set(EvidenceLevel::Source, "standard fingerings; which hole a key or ring moves is concluded from places, chimneys and the tuning of the steps "
                                   "(37-2, 37-3); bassoon from F#3 with a register hole (RO16 a, assumed)");
    else if (n == kSections)
        set(EvidenceLevel::Source, "clarinet after Debut et al. 2005 Tab. 3, oboe after Nederveen & de Bruijn 1967 Fig. 1, bassoon after Rachor 2024 (Heckel 1) "
                                   "with the crook after Grothe 2014, saxophones as cones after Chen et al. 2009 and Petersen et al. 2020 with the bell "
                                   "after Jensch & Grothe 2021 (RO10 a)");
    else if (n == kHoles)
        set(EvidenceLevel::Source, "clarinet, oboe and bassoon from the surveys of their bores; the side holes of the bassoon (RO12 a) and all holes of the "
                                   "saxophones placed by the pitch, sizes of the saxophones after Jensch & Grothe 2021 (RO10 a); absorption of the pads "
                                   "fitted to published resonances (RO11-1 a)");
    else if (n == kChannel)
        set(EvidenceLevel::Source, "oboe read from Almeida et al. 2007 Fig. 14, bassoon after Grothe 2014 p. 62 (10 mm over the crook assumed)");
    else if (n == "endPlace") set(EvidenceLevel::Calculation, "from the folding of the body");
    else if (n == "halfHoleRadius") set(EvidenceLevel::Open, "bassoon: half hole 3 mm wide (RO16 a, assumed)");
    else if (n == "inputShortening" || n == "reedVolume")
        set(EvidenceLevel::Calculation, "clarinet and oboe fitted to the tuning; bassoon after Grothe 2014 less the channel of the reed; saxophones the missing "
                                        "tip of the cone with the reed (37-2, 37-3, 37-6)");
    else if (n == "airTemperature")
        set(EvidenceLevel::Source, "dry air at 26.85 °C as for the brass (LF1 a): Harrison-Harsley 2018 Tab. 2.4; transferred to the reeds");
    else if (n == "jetLoss") set(EvidenceLevel::Source, "0.5 for sharp edges, Szwarcberg et al. 2024 eq. 11 (RO15 a)");
    else if (n == "coneTip" || n == "coneFactor" || n == "reflectionLength")
        set(EvidenceLevel::Calculation, "chosen so that the reflection of the bore is short; does not change the bore (RO13 a, 37-7a)");
    else if (n == "twoBlades") set(EvidenceLevel::Source, "oboe and bassoon: opening over pressure after Grothe 2014 p. 85");
    else if (n == "reedArea" || n == "reedWidth")
        set(EvidenceLevel::Source, "clarinet after Chatziioannou et al. 2024, bassoon Grothe 2014 Tab. 3.2, oboe width from Almeida et al. 2007 Fig. 14; the area "
                                   "of the oboe and both values of the saxophones assumed");
    else if (n == "layStiffness" || n == "layGap" || n == "layDamping")
        set(EvidenceLevel::Source, "clarinet after Chatziioannou et al. 2024 with 0.6 of the stiffness (37-5), saxophones assumed; without effect on a double reed");
    else if (n == "softStrength" || n == "softTime" || n == kLaneSoft)
        set(EvidenceLevel::Calculation, "RO21 a: tongued at p, grown in 60 ms; 909 of 940 notes stay in their register, with a slow rise of the pressure alone 807");
    else if (n == "attackTime" || n == "tongueTime") set(EvidenceLevel::Open, "assumed; with them 923 of 940 notes start in their register (37-7c)");
    else if (n == "stepTime")
        set(EvidenceLevel::Open, "assumed, chosen on all pairs a semitone or a whole tone apart: at 20 ms they stay in their register and the level falls by 1 to 11 dB "
                                 "instead of 7 to 18 dB (37-8b)");
    else if (n == "stepDamping" || n == kTrillLipHeld)
        set(EvidenceLevel::Open, "assumed, chosen per instrument on slides and on trills with 4, 6 and 8 turns per second so that the notes stay in their register (37-8b)");
    else if (n == "slideSmooth")
        set(EvidenceLevel::Open, "clarinet after Chen, Smith, Wolfe 2009: a sliding finger glides from written G3 to G4 and from D5 up, the pitch stays within about a semitone of "
                                 "the fingering; in between and on the saxophones assumed, oboe and bassoon assumed as a chromatic run");
    else if (n == "glissandoTime")
        set(EvidenceLevel::Open, "assumed, chosen on slides of 3, 7 and 12 semitones: from 80 ms on the pitch follows on all instruments, faster ones leave the "
                                 "register more often (37-8b)");
    else if (n == "endDepth" || n == "endLength") set(EvidenceLevel::Open, "assumed, as for the brass");
    else if (n == "staccatoLongest") set(EvidenceLevel::Measured, "measured on 40 staccato notes of a tenor saxophone (VCSL): 148 to 210 ms down to -10 dB, over the whole range; "
                                     "transferred to the others");
    else if (n == "staccatoPart" || n == "staccatoTongue")
        set(EvidenceLevel::Open, "after Li, Almeida, Inwood, Smith, Wolfe 2018 the tongue stops the reed while the player still blows and the sound dies "
                                     "in the bore; how long it takes, and that a short written note is halved, is assumed");
    else if (n.starts_with("slap")) set(EvidenceLevel::Open, "assumed, no measurement found: the tongue holds the reed by suction and pulls it off until it snaps back; chosen so "
                                     "that all 564 notes (every key at pp, mf, ff) stay in their register");
    else if (n.starts_with("flutter")) set(EvidenceLevel::Open, "assumed, no measurement at a reed instrument found; spoken trills of the tongue run at 26 to 33 Hz (secondary source); "
                                     "the depth is chosen so that all 564 notes stay in their register, the level then swings by 3 to 7 dB");
    else if (n.starts_with("growl")) set(EvidenceLevel::Open, "assumed, no measurement found: the singing voice an octave below modulates the pressure in the mouth; chosen so that "
                                     "558 of 564 notes stay in their register");
    else if (n.starts_with("subtone")) set(EvidenceLevel::Open, "assumed; soft and dark after Chen, Smith, Wolfe 2011 and near the edge of playability after Chatziioannou et al. 2024; "
                                     "chosen so that 561 of 564 notes stay in their register, at ff 8 to 10 dB quieter");
    else if (a.group == kBoundNotes)
        set(EvidenceLevel::Open, "assumed, chosen on 4668 pairs of bound notes at pp, mf and ff so that the second one sounds in its register (37-8a); a key takes longer "
                                 "to open, the change of the resonances is what counts here");
    else if (n == "lipReach") set(EvidenceLevel::Calculation, "at 1.25 both ends keep 97 of 100 notes in their register, the centroid of the partials moves by -14 and +16 % (37-7d)");
    else if (a.group == kBreathGroup)
        set(EvidenceLevel::Measured, "37-7e: natural fluctuation of pitch and level in the held note and the noise of the jet, measured on 1058 recorded notes (Iowa MIS, "
                                     "TinySOL, VCSL) and on the core with the same chain and set through the model; pitch of the tenor saxophone "
                                     "taken from the alto, its pp assumed (no recording); act only with a seed per occurrence");
    else if (n == kGoalTimbre)
        set(EvidenceLevel::Measured, "our own evaluation of recordings (37-1): per register and strength the median over the notes, the collections averaged");
    else if (n == "goalTilt" || n == "goalDynamics" || n == "goalTolerance")
        set(EvidenceLevel::Calculation, "the middle of the thresholds of the class after recordings (RO6 a to RO8 a, 37-1 §8)");
    else if (n == kGoalPressure) set(EvidenceLevel::Source, "breath of players after Fuks & Sundberg 1996; oboe and bassoon per key, 10 % beyond the two players");
    else if (a.group == kGoals)
        set(EvidenceLevel::Source, "range of the search: bassoon after Grothe 2014, oboe after Almeida et al. 2007 (resonance assumed), single reeds chosen around "
                                   "published values (37-5, 37-6)");
    else set(EvidenceLevel::Open, "assumed");
}

std::vector<std::string> sourcesIn(const Preset& v, std::string_view name)
{
    for (const auto& [n, q] : v.sources)
        if (n == name) return q;
    return {"lumiviz"};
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

template <typename E>
ParameterSpec list(std::string_view name, std::string_view title, std::string_view group, const std::vector<Field<E>>& entryFields, std::size_t min,
                   std::size_t max, const std::vector<E>& entries)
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
    l.defaultValue = listFrom(entries, entryFields);
    return l;
}

/// The lists of a group with the entries of `s` as defaults.
std::vector<ParameterSpec> listsOf(std::string_view group, const ReedPipePerformance& s)
{
    if (group == "Keys") return {list<FingeringRow>(kFingerings, "Fingerings", group, fingeringFields(), 1, 88, rowsOf(s.instrument))};
    if (group == "Bore")
        return {list<Section>(kSections, "Bore", group, sectionFields(), 1, 512, s.instrument.bore.sections),
                list<ToneHole>(kHoles, "Tone holes", group, holeFields(), 0, 31, s.instrument.bore.holes),
                list<Section>(kChannel, "Channel of the double reed", group, sectionFields(), 0, 64, s.instrument.channel)};
    if (group == kGoals)
        return {list<ReedPipeGoal::Pressure>(kGoalPressure, "Blowing pressure of players", group, pressureFields(), 0, 88, s.goal.pressure),
                list<ReedPipeGoal::Timbre>(kGoalTimbre, "Partials of the recordings", group, timbreFields(), 0, 9, s.goal.timbre)};
    return {};
}

bool isPlayerOnly(std::string_view name) { return std::find(std::begin(kPlayerOnly), std::end(kPlayerOnly), name) != std::end(kPlayerOnly); }

ParameterTable buildTable(const Preset& preset)
{
    ParameterTable t;
    t.core = std::string(kCoreName);
    t.title = "Reed pipe";
    t.algorithmVersion = 1;
    t.noteMin = kKeyRangeMin;
    t.noteMax = kKeyRangeMax;
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    const auto add = [&](ParameterSpec a) {
        addOrigin(a);
        a.sources = sourcesIn(preset, a.name);
        a.definesSound = a.name != kNameNoteMin && a.name != kNameNoteMax && a.group != kGoals;
        a.inFingerprint = !isPlayerOnly(a.name) && a.group != kBreathGroup && a.group != kBoundNotes && a.group != kTongueSound;  // the tuner tunes single notes without randomness
        t.values.push_back(std::move(a));
    };
    for (const std::string_view group : kGroups)
    {
        t.groups.emplace_back(group);
        for (const Field<ReedPipePerformance>& f : fields())
            if (f.spec.group == group)
            {
                ParameterSpec a = f.spec;
                a.defaultValue = f.read(preset.performance);
                add(std::move(a));
            }
        for (ParameterSpec& l : listsOf(group, preset.performance)) add(std::move(l));
        if (group == "Tunable")
            for (const TunedField& g : tunedFields())
            {
                ParameterSpec a = spec(g.name, g.title, group, ValueKind::Curve, g.unit, g.from, g.to);
                a.scale = g.scale;
                a.defaultValue = Curve{};
                a.tuned = true;
                a.evidenceLevel = EvidenceLevel::Calculation;
                a.origin = g.origin;
                t.values.push_back(std::move(a));
            }
    }
    ParameterSpec reference = spec(kReference, "Output reference", "Output", ValueKind::Number, "", 1e-12, 1e12);
    reference.defaultValue = 1.0;
    reference.evidenceLevel = EvidenceLevel::Calculation;
    reference.origin = "peak 0.5 at the middle key of the instrument, level 0, held 1 s (IK2-10 a)";
    reference.definesSound = false;
    t.values.push_back(std::move(reference));
    t.referenceValue = std::string(kReference);
    return t;
}

using Keys = std::vector<std::string>;

/// Fluctuation and noise of an instrument (37-7e), each at pp, mf and ff; measured from `recordings`.
struct Breath
{
    PerStrength pitchCent, strength, cornerHz, jetNoise;
    double q = 1.0, perVelocity = 8.0;
    Keys recordings;
};

Preset preset(std::string name, std::string title, Woodwind instrument, Breath breath, SourcesPerValue sources)
{
    Preset v{std::move(name), std::move(title), {}, std::move(sources)};
    v.performance.noteMin = instrument.fingerings.front().key;
    v.performance.noteMax = instrument.fingerings.back().key;
    v.performance.instrument = std::move(instrument);
    v.sources.emplace_back("airTemperature", Keys{"harrisonharsley2018"});
    v.sources.emplace_back("jetLoss", Keys{"szwarcberg2024"});
    v.performance.goal = goalOf(v.name);
    v.sources.emplace_back(std::string(kGoalTimbre), breath.recordings);
    v.sources.emplace_back(std::string(kGoalPressure), Keys{"fuks1996"});
    v.performance.pitchSpreadCent = breath.pitchCent;
    v.performance.strengthSpread = breath.strength;
    v.performance.spreadCornerHz = breath.cornerHz;
    v.performance.jetNoise = breath.jetNoise;
    v.performance.jetNoiseQ = breath.q;
    v.performance.jetNoisePerU = breath.perVelocity;
    for (const Field<ReedPipePerformance>& f : fields())
        if (f.spec.group == kBreathGroup) v.sources.emplace_back(f.spec.name, breath.recordings);
    if (v.name == "tenor_saxophone") v.performance.slurDamping = 1.5, v.performance.slurDampingS = 0.04;  // more throws its low notes into the octave (37-8a)
    if (v.name == "bassoon") v.performance.slurDamping = 2.0;
    if (v.name == "soprano_saxophone" || v.name == "alto_saxophone" || v.name == "oboe") v.performance.stepDamping = 1.5;
    if (v.name == "oboe" || v.name == "bassoon") v.performance.slideSmooth = 0.0;
    if (v.name == "oboe") v.performance.subtonePressure = 1.0;
    if (v.name == "clarinet" || v.name == "tenor_saxophone") v.performance.trillLipHeld = 1;
    if (v.name == "clarinet") v.sources.emplace_back("slideSmooth", Keys{"chen2009gliss"});
    return v;
}

SourcesPerValue saxophoneSources(const std::string& cone)
{
    return {{std::string(kSections), {cone, "jensch2021", "lumiviz"}}, {std::string(kHoles), {"jensch2021", "lumiviz"}}, {"reedVolume", {cone, "lumiviz"}}};
}

}  // namespace

const std::vector<Preset>& presets()
{
    const Keys both = {"iowa-mis-holzblaeser", "tinysol"};
    static const std::vector<Preset> v = {
        preset("clarinet", "Clarinet", clarinet(),
               {{2.5, 3.0, 3.3}, {0.024, 0.047, 0.069}, {0.2, 0.2, 0.2}, {0.0012, 0.0055, 0.0148}, 3.0, 4.0, both},
               {{std::string(kSections), {"debut2005"}},
                {std::string(kHoles), {"debut2005"}},
                {"reedArea", {"chatziioannou2024"}},
                {"reedWidth", {"chatziioannou2024"}},
                {"layStiffness", {"chatziioannou2024", "lumiviz"}},
                {"layGap", {"chatziioannou2024"}},
                {"layDamping", {"chatziioannou2024"}}}),
        preset("soprano_saxophone", "Soprano saxophone", sopranoSaxophone(),
               {{1.9, 3.9, 3.8}, {0.054, 0.047, 0.065}, {0.5, 0.2, 0.2}, {0.0030, 0.0082, 0.0129}, 3.0, 9.0, {"iowa-mis-holzblaeser"}},
               saxophoneSources("chen2009")),
        preset("alto_saxophone", "Alto saxophone", altoSaxophone(),
               {{1.9, 2.2, 2.2}, {0.063, 0.058, 0.061}, {0.2, 0.2, 0.4}, {0.0025, 0.0114, 0.0149}, 0.7, 3.0, both}, saxophoneSources("petersen2020")),
        preset("tenor_saxophone", "Tenor saxophone", tenorSaxophone(),
               {{1.9, 2.2, 2.2}, {0.063, 0.055, 0.051}, {0.5, 0.5, 0.5}, {0.0100, 0.0346, 0.0230}, 3.0, 4.0,
                {"vcsl-tenorsaxophon", "iowa-mis-holzblaeser", "tinysol"}},
               saxophoneSources("chen2009")),
        preset("oboe", "Oboe", oboe(),
               {{2.3, 1.9, 2.1}, {0.046, 0.033, 0.031}, {1.0, 1.0, 1.0}, {0.0097, 0.0113, 0.0241}, 1.4, 14.0, both},
               {{std::string(kSections), {"nederveen1967"}},
                {std::string(kHoles), {"nederveen1967", "lumiviz"}},
                {std::string(kChannel), {"almeida2007"}},
                {"twoBlades", {"grothe2014"}},
                {"reedWidth", {"almeida2007"}},
                {"reedArea", {"grothe2014", "lumiviz"}}}),
        preset("bassoon", "Bassoon", bassoon(),
               {{3.0, 1.9, 2.0}, {0.049, 0.037, 0.032}, {1.0, 1.0, 0.5}, {0.0180, 0.0320, 0.0339}, 4.0, 18.0, both},
               {{std::string(kSections), {"rachor2024", "grothe2014"}},
                {std::string(kHoles), {"rachor2024", "lumiviz"}},
                {std::string(kChannel), {"grothe2014", "lumiviz"}},
                {"twoBlades", {"grothe2014"}},
                {"reedWidth", {"grothe2014"}},
                {"reedArea", {"grothe2014"}},
                {"reedVolume", {"grothe2014", "lumiviz"}}}),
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
        t.info.computePath = ComputePath::Chain;  // 37-8a: bound notes are one tone
        t.info.velocityLevelInName = true;
        t.info.lanes = {std::string(lane::kExpression), std::string(lane::kPitch), std::string(lane::kVibrato),
                        std::string(kLaneBreath),       std::string(kLaneLip),     std::string(kLaneSoft)};
        t.info.lines = {CoreLine{std::string(kLaneBreath), 0.0, kBreathMax, 1.0, ""}, CoreLine{std::string(kLaneLip), -1.0, 1.0, 0.0, ""}};
        t.info.breathLine = std::string(kLaneBreath);  // 37-8d
        t.info.blownArticulation = true;  // 37-8e: bound notes, fall, doit, growl like the brass
        t.info.reedArticulation = true;
        t.info.continuousExcitation = true;
        t.info.innerQuantities = {std::string(kInnerPressure), std::string(kInnerOpening), std::string(kInnerFlow)};
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> { return std::make_shared<const ReedPipeCore>(performanceFrom(w)); };
        t.playableKeysFrom = [](const Values& w) {
            std::vector<PlayableKey> keys;
            if (const Value* l = w.find(kFingerings))
                for (const FingeringRow& r : entriesFrom(*l, fingeringFields())) keys.push_back({r.key, 0});
            return keys;
        };
        // 37-8d: the level of the note with the factor of the lanes, through the scale of the pattern (FS1-1 a), gives the strength like the note itself
        static const auto flowLaw = [](std::shared_ptr<const ReedPipePerformance> p, double part, double slit) -> FlowLaw {
            if (p->airFlowPp.points.empty() || p->airFlowMf.points.empty() || p->airFlowFf.points.empty()) return {};
            return [p, part, slit](int note, double velocityLevelDb, double factor, double scaleFactor) {
                const double f = std::clamp(factor, 0.0, kBreathMax);
                const double level = std::min(0.0, velocityLevelDb + 40.0 * std::log10(std::max(f, 1e-4))) / (scaleFactor > 0.0 ? scaleFactor : 1.0);
                return slit * airFlowAt(*p, note, part * dynamics::atLevel(p->strengthPerLevel, p->dynamicsDb, note, level).strength);
            };
        };
        t.flowLawFrom = [](const Values& w) { return flowLaw(std::make_shared<const ReedPipePerformance>(performanceFrom(w)), 1.0, 1.0); };
        // 37-8e: a subtone is blown at its part of the strength, through its smaller slit at its pressure (188 keys at mf and ff: within 4 to 7 % of
        // the flow measured at the core for nine in ten, plus 1 to 7 % per instrument); the tongue shuts the reed at the end of a staccato note
        t.reedAirLawsFrom = [](const Values& w) -> ReedAirLaws {
            auto p = std::make_shared<const ReedPipePerformance>(performanceFrom(w));
            return {flowLaw(p, p->subtoneStrength, p->subtoneOpening * std::sqrt(p->subtonePressure)), [p](double lengthS) { return std::min(p->staccatoPart * lengthS, p->staccatoLongestS); }};
        };
        t.randomPerOccurrenceFrom = [](const Values& w) {
            return std::any_of(std::begin(kRandomOn), std::end(kRandomOn), [&](std::string_view name) {
                const Value* x = w.find(name);
                const auto* d = x != nullptr ? std::get_if<double>(x) : nullptr;
                return d != nullptr && *d > 0.0;
            });
        };
        return t;
    }();
    return type;
}

Values valuesFrom(const ReedPipePerformance& performance)
{
    Values w;
    for (const std::string_view group : kGroups)
    {
        for (const Field<ReedPipePerformance>& f : fields())
            if (f.spec.group == group) w.fields.emplace_back(f.spec.name, f.read(performance));
        for (ParameterSpec& l : listsOf(group, performance)) w.fields.emplace_back(l.name, std::move(l.defaultValue));
        if (group == "Tunable")
            for (const TunedField& g : tunedFields()) w.fields.emplace_back(g.name, g.at(const_cast<ReedPipePerformance&>(performance)));  // read only
    }
    w.fields.emplace_back(std::string(kReference), performance.outputReference);
    return w;
}

ReedPipePerformance performanceFrom(const Values& values)
{
    ReedPipePerformance s;
    s.instrument.bore.end = Termination::Unflanged;
    for (const Field<ReedPipePerformance>& f : fields())
        if (const Value* w = values.find(f.spec.name)) f.set(s, *w);
    if (const Value* w = values.find(kSections)) s.instrument.bore.sections = entriesFrom(*w, sectionFields());
    if (const Value* w = values.find(kHoles)) s.instrument.bore.holes = entriesFrom(*w, holeFields());
    if (const Value* w = values.find(kChannel)) s.instrument.channel = entriesFrom(*w, sectionFields());
    if (const Value* w = values.find(kFingerings))
        s.instrument.fingerings = fingeringsOf(entriesFrom(*w, fingeringFields()), static_cast<int>(s.instrument.bore.holes.size()));
    if (const Value* w = values.find(kGoalPressure)) s.goal.pressure = entriesFrom(*w, pressureFields());
    if (const Value* w = values.find(kGoalTimbre)) s.goal.timbre = entriesFrom(*w, timbreFields());
    for (const TunedField& g : tunedFields())
        if (const Value* w = values.find(g.name))
            if (const Curve* k = std::get_if<Curve>(w)) g.at(s) = *k;
    if (const Value* w = values.find(kReference))
        if (const auto* d = std::get_if<double>(w)) s.outputReference = *d;
    return s;
}

ReedPipeStroke strokeFrom(const ToneJob& job, const ReedPipePerformance& performance)
{
    ReedPipeStroke a;
    a.rate = static_cast<int>(job.rate);
    a.soft = performance.soft != 0;
    a.vibratoHz = job.vibratoRate.value_or(performance.vibratoHz);
    a.vibratoPhase = job.vibratoPhase;
    a.seed = job.seed;
    if (job.notes.empty()) return a;
    const auto colourOf = [](const ChainNote& n) { return ReedPipeStroke::Colour{n.flutter, n.growl, n.subtone}; };
    const ChainNote& first = job.notes.front();
    a.note = first.note;
    a.hz = first.hz;
    a.holdS = static_cast<double>(job.notes.back().end - first.start) / job.rate;
    a.colour = colourOf(first);
    a.slap = first.slap;
    if (const ChainNote& last = job.notes.back(); last.staccato)
    {
        const double startS = static_cast<double>(last.start - first.start) / job.rate;
        a.holdS = startS + std::min(performance.staccatoPart * (a.holdS - startS), performance.staccatoLongestS);
        a.tongueEnds = true;
    }

    /// The lane in frames from the start of the note, within its limits; empty without one.
    const auto laneOf = [&](std::string_view name, double from, double to) {
        const Lane* s = findLane(job, name);
        Lane v = s != nullptr ? *s : Lane{};
        for (LanePoint& p : v.points) p.frame -= first.start, p.value = std::clamp(p.value, from, to);
        return v;
    };
    const int velocityLevel = first.velocityLevel.value_or(job.velocityLevel);
    dynamics::LevelContour v = dynamics::levelContour(laneOf(lane::kExpression, 0.0, 1.0), laneOf(kLaneBreath, 0.0, kBreathMax), job.rate, [&](double f) {
        return dynamics::atLevelWithFactor(performance.strengthPerLevel, performance.dynamicsDb, first.note, velocityLevel, f);
    });
    a.strength = {v.start.strength, std::move(v.strength)};
    a.level = {v.start.level, std::move(v.rest)};
    a.lip = {0.0, laneOf(kLaneLip, -1.0, 1.0)};
    /// The fingers go on to `note`, played like `n`.
    const auto finger = [&](const ChainNote& n, double startS, int note, double hz, bool tongued) {
        const int level = n.velocityLevel.value_or(job.velocityLevel);
        dynamics::LevelContour c = dynamics::levelContour(laneOf(lane::kExpression, 0.0, 1.0), laneOf(kLaneBreath, 0.0, kBreathMax), job.rate, [&](double f) {
            return dynamics::atLevelWithFactor(performance.strengthPerLevel, performance.dynamicsDb, note, level, f);
        });
        ReedPipeStroke::Link l;
        l.startS = startS, l.note = note, l.hz = hz, l.tongued = tongued, l.colour = colourOf(n);
        l.strength = {c.start.strength, std::move(c.strength)};
        l.level = {c.start.level, std::move(c.rest)};
        a.chain.push_back(std::move(l));
    };
    /// The fingers follow a pitch that moves by `semitones` from `from`; `when(s)`: the time at which it has moved by s. Keys without a fingering are left out.
    const auto run = [&](const ChainNote& n, int from, double hz, int semitones, bool withLast, const auto& when) {
        const int way = semitones < 0 ? -1 : 1, count = std::abs(semitones);
        for (int j = 1; j <= count; ++j)
        {
            const int note = from + way * j;
            if ((j < count || !withLast) && fingeringFor(performance.instrument, note) == nullptr) continue;
            const double early = a.chain.empty() ? 1e-3 : a.chain.back().startS + 1e-3;
            finger(n, std::max(early, when(j - 0.5) - 0.5 * glideFingerS(performance)), note, hz * std::exp2(way * j / 12.0), false);
            a.chain.back().gliding = true;
        }
    };
    double free = 0.0;  // no glide begins before this time
    for (std::size_t k = 0; k < job.notes.size(); ++k)
    {
        const ChainNote& n = job.notes[k];
        const double startS = static_cast<double>(n.start - first.start) / job.rate;
        const int semitones = k > 0 ? n.note - job.notes[k - 1].note : 0;
        if (k > 0 && n.slur == Slur::Slide && semitones != 0)
        {
            // it arrives at the start of the note
            const double time = std::min(performance.slideS * std::abs(semitones), startS - free), from = startS - time;
            a.glides.push_back({from, startS, job.notes[k - 1].hz, n.hz, false});
            run(n, job.notes[k - 1].note, job.notes[k - 1].hz, semitones, true,
                [&](double s) { return from + time * std::acos(1.0 - 2.0 * s / std::abs(semitones)) / std::numbers::pi; });
            a.chain.back().hz = n.hz;
        }
        else if (k > 0) finger(n, startS, n.note, n.hz, n.slur == Slur::Soft || n.slur == Slur::New);
        free = startS;
        // a trill ends on the note itself, before a slide to the next one
        double endS = k + 1 < job.notes.size() ? static_cast<double>(job.notes[k + 1].start - first.start) / job.rate : a.holdS;
        if (k + 1 < job.notes.size() && job.notes[k + 1].slur == Slur::Slide) endS -= std::min(0.5 * (endS - startS), performance.slideS * std::abs(job.notes[k + 1].note - n.note));
        if (k + 1 == job.notes.size() && n.endGesture != EndGesture::None) endS -= std::min(0.5 * (endS - startS), performance.endLengthS);
        if (n.trill.semitones > 0 && fingeringFor(performance.instrument, n.note + n.trill.semitones) != nullptr)
        {
            const double half = 0.5 / n.trill.rate, from = startS + std::max(n.trill.startS, k == 0 ? 0.03 : performance.stepS);
            const int turns = static_cast<int>(std::floor((endS - from) / half + 1e-6)) / 2;
            for (int j = 0; j < 2 * turns; ++j)
            {
                const bool upper = j % 2 == 0;
                finger(n, from + j * half, n.note + (upper ? n.trill.semitones : 0), upper ? n.hz * std::exp2(n.trill.semitones / 12.0) : n.hz, false);
                if (performance.trillLipHeld != 0) a.chain.back().lipNote = n.note;
                free = from + j * half;
            }
        }
    }
    if (const ChainNote& last = job.notes.back(); last.endGesture != EndGesture::None && performance.endDepth > 0.0)
    {
        const double time = std::min(performance.endLengthS, a.holdS - free), from = a.holdS - time, way = last.endGesture == EndGesture::Fall ? -1.0 : 1.0;
        a.glides.push_back({from, a.holdS, last.hz, last.hz * std::exp2(way * performance.endDepth / 12.0), true});
        run(last, last.note, last.hz, static_cast<int>(way) * static_cast<int>(std::floor(performance.endDepth + 0.5)), false,
            [&](double s) { return from + time * std::sqrt(std::min(1.0, s / performance.endDepth)); });
    }
    a.pitchCent = {0.0, laneOf(lane::kPitch, -4800.0, 4800.0)};
    a.vibratoCent = {0.0, laneOf(lane::kVibrato, -1200.0, 1200.0)};
    // a switch holds from its first point on (BW5 a)
    if (const Lane soft = laneOf(kLaneSoft, 0.0, 1.0); !soft.points.empty() && soft.points.front().frame <= 0) a.soft = laneValue(soft, 0, 0.0) >= 0.5;
    return a;
}

ReedPipeCore::ReedPipeCore(ReedPipePerformance performance)
    : m_performance(std::move(performance)), m_pipes(m_performance.instrument, airAt(m_performance.airC))
{
}

Frames ReedPipeCore::tail(const ToneJob& job, Frames maximum) const
{
    if (job.notes.empty()) return std::min<Frames>(maximum, 1);
    const double tuned = valueAtNote(m_performance.tail, job.notes.back().note, Scale::Logarithmic);
    const auto f = static_cast<Frames>(std::ceil((tuned > 0.0 ? tuned : 1.0) * job.rate));
    return std::clamp<Frames>(f, 1, std::max<Frames>(1, maximum));
}

void ReedPipeCore::compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const
{
    const bool sounds = !job.notes.empty() && job.notes.front().note >= m_performance.noteMin && job.notes.front().note <= m_performance.noteMax;
    if (!sounds)
    {
        tone.assign(static_cast<std::size_t>(std::max<Frames>(0, job.frames)), 0.0f);
        return;
    }
    const auto wanted = [&](std::string_view name) {
        return innerQuantities != nullptr &&
               std::find(innerQuantities->requested.begin(), innerQuantities->requested.end(), name) != innerQuantities->requested.end();
    };
    const bool pressure = wanted(kInnerPressure), opening = wanted(kInnerOpening), flow = wanted(kInnerFlow);
    ReedPipeInner inner;
    computeReedPipe(m_performance, m_pipes, strokeFrom(job, m_performance), job.frames, tone, pressure || opening || flow ? &inner : nullptr);
    const auto handOut = [&](std::string_view name, std::string unit, std::vector<double>& values) {
        innerQuantities->result.push_back(InnerQuantity{std::string(name), std::move(unit), std::move(values)});
    };
    if (pressure) handOut(kInnerPressure, "Pa", inner.mouthpiecePa);
    if (opening) handOut(kInnerOpening, "m", inner.openingM);
    if (flow) handOut(kInnerFlow, "m³/s", inner.flowM3S);
}

}  // namespace lumi::core_models::woodwind
