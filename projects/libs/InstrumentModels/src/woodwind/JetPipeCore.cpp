/**
 * @file JetPipeCore.cpp
 * @brief InstrumentModels, core `jetPipe`: table, values ↔ performance, adapter, presets (derivation in the header)
 */
#include "InstrumentModels/woodwind/JetPipeCore.hpp"

#include "JetPipeGoals.hpp"
#include "PlayerChain.hpp"
#include "TableTools.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace lumi::core_models::woodwind::jet
{

using namespace table;

namespace
{

using P = JetPipePerformance;

constexpr double kBreathMax = 2.0;  // as on brass (SB1 a)

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kFingerings = "fingerings";
constexpr std::string_view kSections = "boreSections";
constexpr std::string_view kHoles = "toneHoles";
constexpr std::string_view kBreathGroup = "Breath";
constexpr std::string_view kBoundNotes = "Bound notes";
constexpr std::string_view kTongueSound = "Tongue and sound";
constexpr std::string_view kHead = "Head";
constexpr std::string_view kDivision = "Swell and tremulant";
constexpr std::string_view kGoals = "Goals";
constexpr std::string_view kGoalTimbre = "goalTimbre";
constexpr std::string_view kGoalPressure = "goalPressure";
constexpr std::string_view kGroups[] = {"Keys", "Bore", "Mouth", "Blowing", kBoundNotes, kTongueSound, kHead, kDivision, kBreathGroup, kGoals, "Tunable", "Output"};
/// The tuner computes neither with these nor with the groups of the ways of playing.
constexpr std::string_view kPlayerOnly[] = {"lipReach", "lipAim", "vibratoRate", "vibratoBreath", "headSoft"};
bool isPlayerOnly(const ParameterSpec& a)
{
    return a.group == kBoundNotes || a.group == kTongueSound || a.group == kDivision ||
           std::find(std::begin(kPlayerOnly), std::end(kPlayerOnly), a.name) != std::end(kPlayerOnly);
}
/// With one of these above 0 every occurrence of a note sounds different (SA1 a).
constexpr std::string_view kRandomOn[] = {"pitchSpreadPp",    "pitchSpreadMf",  "pitchSpreadFf", "strengthSpreadPp", "strengthSpreadMf",
                                          "strengthSpreadFf", "pressureSpread", "levelSpread",   "jetNoise"};

Field<P> ofMouth(std::string_view name, std::string_view title, std::string_view unit, double from, double to, double Mouth::* m)
{
    return field<P, double>(spec(name, title, "Mouth", ValueKind::Number, unit, from, to), [m](P& s) -> double& { return s.instrument.mouth.*m; });
}
Field<P> ofScale(std::string_view name, std::string_view title, std::string_view unit, double from, double to, double PipeScale::* m)
{
    return field<P, double>(spec(name, title, "Bore", ValueKind::Number, unit, from, to), [m](P& s) -> double& { return s.scale.*m; });
}
/// A way of playing: adjustable, and nothing is tuned with it.
Field<P> ofPlaying(std::string_view group, std::string_view name, std::string_view title, std::string_view unit, double from, double to, double P::* m)
{
    Field<P> f = number<P>(name, title, group, unit, from, to, m);
    f.spec.adjustable = true;
    return f;
}
/// A value of the group *Breath* at pp, mf or ff.
Field<P> ofBreath(std::string_view name, std::string_view title, std::string_view unit, double from, double to, PerStrength P::* m, double PerStrength::* at)
{
    return field<P, double>(spec(name, title, kBreathGroup, ValueKind::Number, unit, from, to), [m, at](P& s) -> double& { return s.*m.*at; });
}
/// A value of the group *Goals*.
Field<P> ofGoal(std::string_view name, std::string_view title, std::string_view unit, double from, double to, double JetPipeGoal::* m)
{
    return field<P, double>(spec(name, title, kGoals, ValueKind::Number, unit, from, to), [m](P& s) -> double& { return s.goal.*m; });
}
Field<P> ofGoal(std::string_view name, std::string_view title, std::string_view unit, double from, double to, JetPipeGoal::Range JetPipeGoal::* m,
                double JetPipeGoal::Range::* end)
{
    return field<P, double>(spec(name, title, kGoals, ValueKind::Number, unit, from, to), [m, end](P& s) -> double& { return s.goal.*m.*end; });
}

const std::vector<Field<FingeringRow>>& fingeringFields()
{
    static const std::vector<Field<FingeringRow>> f = {
        integer<FingeringRow>("key", "Key", "", "MIDI", kKeyRangeMin, kKeyRangeMax, &FingeringRow::key),
        integer<FingeringRow>("resonance", "Minimum of the impedance that carries the note", "", "", 1, 12, &FingeringRow::resonance),
        integer<FingeringRow>("open", "Open holes (bit k = hole k)", "", "", 0, 2147483647.0, &FingeringRow::open),
        integer<FingeringRow>("half", "Half open hole (-1 = none)", "", "", -1, 30, &FingeringRow::half),
        number<FingeringRow>("halfRadius", "Radius that it leaves free", "", "m", 0.0, 0.1, &FingeringRow::halfRadiusM),
    };
    return f;
}

const std::vector<Field<JetPipeGoal::Timbre>>& timbreFields()
{
    using T = JetPipeGoal::Timbre;
    static const std::vector<Field<T>> f = [] {
        std::vector<Field<T>> v = {
            integer<T>("resonance", "Minimum of the impedance that carries the note", "", "", 1, 3, &T::resonance),
            number<T>("strength", "Strength (0 = pp, 1 = ff)", "", "", 0.0, 1.0, &T::strength),
            number<T>("centroid", "Centroid of the partials", "", "", 1.0, 40.0, &T::centroid),
        };
        const char* const titles[] = {"Partial 1 of the whole tone", "Partial 2 of the whole tone", "Partial 3 of the whole tone", "Partial 4 of the whole tone",
                                      "Partial 5 of the whole tone", "Partial 6 of the whole tone", "Partial 7 of the whole tone", "Partial 8 of the whole tone"};
        for (std::size_t h = 0; h < 8; ++h)
            v.push_back(field<T, double>(spec("partial" + std::to_string(h + 1), titles[h], "", ValueKind::Number, "dB", -120.0, 0.0),
                                         [h](T& t) -> double& { return t.partialDb[h]; }));
        return v;
    }();
    return f;
}

const std::vector<Field<JetPipeGoal::Pressure>>& pressureFields()
{
    using T = JetPipeGoal::Pressure;
    static const std::vector<Field<T>> f = {
        integer<T>("key", "Key", "", "MIDI", kKeyRangeMin, kKeyRangeMax, &T::key),
        number<T>("least", "Least pressure", "", "Pa", 1.0, 1e5, &T::leastPa),
        number<T>("greatest", "Greatest pressure", "", "Pa", 1.0, 1e5, &T::greatestPa),
    };
    return f;
}

/// The values except the lists and the tuned ones, in the order of the table.
const std::vector<Field<P>>& fields()
{
    using G = JetPipeGoal;
    static const std::vector<Field<P>> f = {
        integer<P>(kNameNoteMin, "Lowest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &P::noteMin),
        integer<P>(kNameNoteMax, "Highest key", "Keys", "MIDI", kKeyRangeMin, kKeyRangeMax, &P::noteMax),
        field<P, double>(spec("airTemperature", "Temperature of the (dry) air in the played bore", "Bore", ValueKind::Number, "°C", 0.0, 45.0),
                         [](P& s) -> double& { return s.instrument.celsius; }),
        field<P, bool>(spec("dividedAtThumbHole", "Thumb hole is a register hole", "Bore", ValueKind::Switch), [](P& s) -> bool& { return s.instrument.divides; }),
        field<P, bool>(spec("onePipePerKey", "One pipe per key", "Bore", ValueKind::Switch), [](P& s) -> bool& { return s.rank; }),
        ofScale("pipeDiameter", "Pipes: diameter at C2 of the normal scale", "m", 0.01, 1.0, &PipeScale::diameterAtC2M),
        ofScale("pipeHalving", "Pipes: keys until the diameter is halved", "semitones", 1.0, 100.0, &PipeScale::halvedAfterKeys),
        ofScale("pipeNarrower", "Pipes: narrower by this many keys", "semitones", -24.0, 24.0, &PipeScale::narrowerByKeys),
        ofScale("pipeMouth", "Pipes: width of the mouth against the girth", "", 0.01, 1.0, &PipeScale::mouthShare),
        ofScale("pipeCutUp", "Pipes: cut-up against the width of the mouth", "", 0.01, 2.0, &PipeScale::cutUpShare),
        ofMouth("windowMass", "Air in the window (length over area)", "1/m", 0.0, 1e4, &Mouth::massPerDensity),
        ofMouth("mouthHoleIn", "Mouth hole: radius at the bore (0 = window)", "m", 0.0, 0.1, &Mouth::holeInRadiusM),
        ofMouth("mouthHoleOut", "Mouth hole: radius outside", "m", 0.0, 0.1, &Mouth::holeOutRadiusM),
        ofMouth("riserHeight", "Mouth hole: height", "m", 0.0, 0.1, &Mouth::riserM),
        ofMouth("corkRadius", "Radius of the bore up to the cork", "m", 0.0, 0.1, &Mouth::corkRadiusM),
        ofMouth("corkLength", "Distance to the cork", "m", 0.0, 1.0, &Mouth::corkLengthM),
        ofMouth("lipRadius", "Lips as a pipe: radius", "m", 0.0, 0.1, &Mouth::lipRadiusM),
        ofMouth("lipLength", "Lips as a pipe: length", "m", 0.0, 0.1, &Mouth::lipLengthM),
        number<P>("mouthOpenLow", "Left open beside the lips at the lower key (0 = no lips)", "Mouth", "m", 0.0, 0.1, &P::openLowM),
        number<P>("mouthOpenHigh", "Left open beside the lips at the upper key", "Mouth", "m", 0.0, 0.1, &P::openHighM),
        integer<P>("mouthOpenLowKey", "Lower key", "Mouth", "MIDI", kKeyRangeMin, kKeyRangeMax, &P::openLowKey),
        integer<P>("mouthOpenHighKey", "Upper key", "Mouth", "MIDI", kKeyRangeMin, kKeyRangeMax, &P::openHighKey),
        number<P>("mouthArea", "Open area of the mouth (0 = from lips or window)", "Mouth", "m²", 0.0, 0.01, &P::mouthAreaM2),
        number<P>("edgeWidth", "Width of the edge (0 = the jet meets all of it)", "Mouth", "m", 0.0, 1.0, &P::edgeWidthM),
        number<P>("lipRatio", "Opening of the lips: width over height (0 = a slit)", "Mouth", "", 0.0, 100.0, &P::lipRatio),
        number<P>("slitHeight", "Height of the slit at C4", "Mouth", "m", 1e-5, 0.02, &P::slitM),
        number<P>("slitPerOctave", "Slit: doublings per octave downwards", "Mouth", "", -2.0, 2.0, &P::slitPerOctave),
        number<P>("attackTime", "Rise of the pressure", "Blowing", "s", 1e-3, 1.0, &P::attackS),
        number<P>("attackPeriods", "Rise of the pressure, at most", "Blowing", "periods", 1.0, 1000.0, &P::attackPeriods),
        number<P>("tonguePush", "Tongue: sets the jet swinging", "Blowing", "half widths", 0.0, 4.0, &P::tonguePush),
        number<P>("tonguePushPeriods", "Tongue: gone after", "Blowing", "periods", 1.0, 1000.0, &P::tonguePushPeriods),
        number<P>("pressureRelease", "Release of the pressure", "Blowing", "s", 1e-3, 2.0, &P::releaseS),
        number<P>("lipReach", "Lip lane: opening at the end of the lane", "Blowing", "", 1.0, 3.0, &P::lipReach),
        number<P>("lipAim", "Lip lane: aim of the jet at the end of the lane", "Blowing", "half widths", -2.0, 2.0, &P::lipAim),
        number<P>("vibratoRate", "Vibrato rate", "Blowing", "Hz", 0.1, 20.0, &P::vibratoHz),
        number<P>("vibratoBreath", "Vibrato: the strength swings with the pitch", "Blowing", "per cent", 0.0, 0.1, &P::vibratoBreath),
        ofPlaying(kBoundNotes, "fingerTime", "Fingers: time of the change", "s", 1e-3, 0.2, &P::fingerS),
        ofPlaying(kBoundNotes, "stepTime", "Step up to a whole tone: time of the change", "s", 1e-3, 0.2, &P::stepS),
        ofPlaying(kBoundNotes, "lipMoveTime", "Lip: time of the change", "s", 1e-3, 0.5, &P::lipMoveS),
        ofPlaying(kBoundNotes, "slurDip", "Legato: the pressure gives way at a leap", "", 0.0, 1.0, &P::slurDip),
        ofPlaying(kBoundNotes, "slurDipTime", "Legato: time of that", "s", 1e-3, 0.5, &P::slurDipS),
        ofPlaying(kBoundNotes, "softTongueDepth", "Soft tongue depth", "", 0.0, 1.0, &P::softTongueDepth),
        ofPlaying(kBoundNotes, "softTongueWidth", "Soft tongue width", "s", 0.005, 0.3, &P::softTongueS),
        ofPlaying(kBoundNotes, "tongueTime", "Release of the tongue", "s", 1e-4, 0.1, &P::tongueS),
        ofPlaying(kBoundNotes, "glissandoTime", "Slide time per semitone", "s", 0.025, 1.0, &P::slideS),
        ofPlaying(kBoundNotes, "slideSmooth", "Slide: gliding pitch (0 = chromatic run)", "", 0.0, 1.0, &P::slideSmooth),
        ofPlaying(kBoundNotes, "endDepth", "Fall / doit: depth", "semitones", 0.0, 12.0, &P::endDepth),
        ofPlaying(kBoundNotes, "endLength", "Fall / doit: length", "s", 0.01, 2.0, &P::endLengthS),
        []
        {
            Field<P> f = integer<P>("trillLipHeld", "Trill: the lip stays as for the note (0 = off, 1 = on)", kBoundNotes, "", 0, 1, &P::trillLipHeld);
            f.spec.adjustable = true;
            return f;
        }(),
        ofPlaying(kTongueSound, "staccatoPart", "Staccato: part of the written length", "", 0.05, 1.0, &P::staccatoPart),
        ofPlaying(kTongueSound, "staccatoLongest", "Staccato: longest note", "s", 0.02, 5.0, &P::staccatoLongestS),
        ofPlaying(kTongueSound, "staccatoTongue", "Staccato: the tongue stops the air", "s", 1e-3, 0.1, &P::staccatoTongueS),
        ofPlaying(kTongueSound, "flutterRate", "Flutter tongue: rate", "Hz", 1.0, 80.0, &P::flutterHz),
        ofPlaying(kTongueSound, "flutterDepth", "Flutter tongue: depth in strength", "", 0.0, 1.0, &P::flutterDepth),
        number<P>("headLow", "Head lowered by a semitone: air in the mouth (0 = the head stays)", kHead, "", 0.0, 10.0, &P::headLow),
        number<P>("headHigh", "Head raised by half a semitone: air in the mouth", kHead, "", 0.1, 1.0, &P::headHigh),
        number<P>("headSoft", "Head lowered: softer and darker per semitone", kHead, "dB", 0.0, 20.0, &P::headSoftDb),
        ofPlaying(kDivision, "swellClosed", "Swell closed: level", "dB", -60.0, 0.0, &P::swellClosedDb),
        ofPlaying(kDivision, "swellClosedCorner", "Swell closed: duller above", "Hz", 50.0, 20000.0, &P::swellClosedHz),
        ofPlaying(kDivision, "tremulantRate", "Tremulant: rate", "Hz", 0.5, 15.0, &P::tremulantHz),
        ofPlaying(kDivision, "tremulantDepth", "Tremulant: depth against the wind", "", 0.0, 0.9, &P::tremulantDepth),
        ofPlaying(kDivision, "tremulantTime", "Tremulant: until it runs or stands", "s", 0.01, 5.0, &P::tremulantS),
        ofBreath("pitchSpreadPp", "Pitch: natural spread, pp", "cent", 0.0, 50.0, &P::pitchSpreadCent, &PerStrength::pp),
        ofBreath("pitchSpreadMf", "Pitch: natural spread, mf", "cent", 0.0, 50.0, &P::pitchSpreadCent, &PerStrength::mf),
        ofBreath("pitchSpreadFf", "Pitch: natural spread, ff", "cent", 0.0, 50.0, &P::pitchSpreadCent, &PerStrength::ff),
        ofBreath("strengthSpreadPp", "Strength: natural spread, pp", "", 0.0, 0.5, &P::strengthSpread, &PerStrength::pp),
        ofBreath("strengthSpreadMf", "Strength: natural spread, mf", "", 0.0, 0.5, &P::strengthSpread, &PerStrength::mf),
        ofBreath("strengthSpreadFf", "Strength: natural spread, ff", "", 0.0, 0.5, &P::strengthSpread, &PerStrength::ff),
        number<P>("pressureSpread", "Pressure: natural spread", kBreathGroup, "", 0.0, 0.5, &P::pressureSpread),
        number<P>("levelSpread", "Level: natural spread", kBreathGroup, "dB", 0.0, 10.0, &P::levelSpreadDb),
        number<P>("spreadCorner", "Natural spread: corner frequency", kBreathGroup, "Hz", 0.05, 20.0, &P::spreadCornerHz),
        number<P>("jetNoise", "Breath noise: force of the jet at the edge", kBreathGroup, "", 0.0, 2.0, &P::jetNoise),
        number<P>("jetNoiseQ", "Breath noise: quality factor of the band", kBreathGroup, "", 0.1, 20.0, &P::jetNoiseQ),
        number<P>("jetNoisePlace", "Breath noise: band centre against velocity over way of the jet", kBreathGroup, "", 0.0, 10.0, &P::jetNoisePlace),
        ofGoal("goalLoudness", "Loudness at C5 and ff, at 1 m", "dB (1 Pa)", -80.0, 40.0, &G::loudnessDb),
        ofGoal("goalTilt", "Loudness over the keys", "dB/octave", -20.0, 20.0, &G::tiltDbPerOctave),
        ofGoal("goalDynamics", "Loudness from pp to ff", "dB", 0.0, 60.0, &G::dynamicsDb),
        ofGoal("goalTolerance", "Tolerance of the timbre (1 = 3 and 5 dB)", "", 0.1, 10.0, &G::timbreTolerance),
        ofGoal("goalOpeningFrom", "Least opening of the lips", "m", 1e-4, 0.1, &G::openingM, &G::Range::from),
        ofGoal("goalOpeningTo", "Greatest opening of the lips", "m", 1e-4, 0.1, &G::openingM, &G::Range::to),
        ofGoal("goalWayFrom", "Least way of the jet against Fletcher's rule", "", 0.1, 10.0, &G::wayFactor, &G::Range::from),
        ofGoal("goalWayTo", "Greatest way of the jet against Fletcher's rule", "", 0.1, 10.0, &G::wayFactor, &G::Range::to),
        ofGoal("goalAimFrom", "Least aim of the jet", "half widths", -5.0, 5.0, &G::aim, &G::Range::from),
        ofGoal("goalAimTo", "Greatest aim of the jet", "half widths", -5.0, 5.0, &G::aim, &G::Range::to),
        ofGoal("goalMassFrom", "Least air in the mouth", "", 0.01, 20.0, &G::massFactor, &G::Range::from),
        ofGoal("goalMassTo", "Greatest air in the mouth", "", 0.01, 20.0, &G::massFactor, &G::Range::to),
        ofGoal("windPressure", "Pipes: wind under the slit at C4", "Pa", 1.0, 1e4, &G::windPa),
        ofGoal("windPerOctave", "Pipes: doublings of the wind per octave upwards", "", -2.0, 2.0, &G::windPerOctave),
        ofGoal("windAim", "Pipes: aim of the jet", "half widths", -5.0, 5.0, &G::windAim),
    };
    return f;
}

struct TunedField
{
    std::string name, title, unit, origin;
    double from, to;
    Scale scale;
    std::function<Curve&(P&)> at;
};

const std::vector<TunedField>& tunedFields()
{
    static const std::vector<TunedField> f = [] {
        const std::string way = "tuned through the model (FL16 a to FL24 a): pressure, lips and jet per key so that it plays its register at the pitch, level and timbre of its "
                                "strength; between pp and ff geometrically, the aim linearly. Organ pipes: the wind after the rule in Goals, their own mouth";
        std::vector<TunedField> v = {
            {"blowingPressurePp", "Blowing pressure per key, pp", "Pa", way, 1.0, 1e5, Scale::Logarithmic, &P::pressurePp},
            {"blowingPressureFf", "Blowing pressure per key, ff", "Pa", way, 1.0, 1e5, Scale::Logarithmic, &P::pressureFf},
            {"jetWidthPp", "Width of the jet, pp", "m", way, 1e-4, 1.0, Scale::Logarithmic, &P::openingPp},
            {"jetWidthFf", "Width of the jet, ff", "m", way, 1e-4, 1.0, Scale::Logarithmic, &P::openingFf},
            {"jetLength", "Way of the jet to the edge", "m", way, 1e-4, 1.0, Scale::Logarithmic, &P::way},
            {"jetAimPp", "Aim of the jet beside the edge, pp", "half widths", way, -5.0, 5.0, Scale::Linear, &P::aimPp},
            {"jetAimFf", "Aim of the jet beside the edge, ff", "half widths", way, -5.0, 5.0, Scale::Linear, &P::aimFf},
            {"mouthAir", "Air in the mouth against the instrument", "", way, 0.01, 20.0, Scale::Logarithmic, &P::mass},
        };
        const std::string pitch = "tuned through the model: what the steady tone of the key lacks to its pitch";
        v.push_back({"pitchCorrectionPp", "Pitch correction, pp", "cent", pitch, -600.0, 600.0, Scale::Linear, &P::correctionPp});
        v.push_back({"pitchCorrectionMf", "Pitch correction, mf", "cent", pitch, -600.0, 600.0, Scale::Linear, &P::correctionMf});
        v.push_back({"pitchCorrectionFf", "Pitch correction, ff", "cent", pitch, -600.0, 600.0, Scale::Linear, &P::correctionFf});
        const std::string head = "tuned through the model: how far the air that the head adds or takes moves the pitch at mf (FL37 a); 0 without a head";
        v.push_back({"headLowCent", "Head lowered by a semitone: pitch by the air", "cent", head, -600.0, 0.0, Scale::Linear, &P::headLowCent});
        v.push_back({"headHighCent", "Head raised by half a semitone: pitch by the air", "cent", head, 0.0, 600.0, Scale::Linear, &P::headHighCent});
        for (int k = 0; k < dynamics::kLevels; ++k)
            v.push_back({dynamics::levelName(k), "Strength at " + std::to_string(dynamics::velocityLevelDb(k)) + " dB", "",
                         "tuned through the model: the strength at which the steady tone of the key sounds this many dB quieter than at strength 1", 0.0, 1.0,
                         Scale::Linear, [k](P& s) -> Curve& { return s.strengthPerLevel[static_cast<std::size_t>(k)]; }});
        v.push_back({std::string(dynamics::kDynamics), "Dynamic range", "dB",
                     "tuned through the model: how much quieter the steady tone of the key sounds at strength 0 than at 1; below it the output is lowered", 0.0, 120.0,
                     Scale::Linear, &P::dynamicsDb});
        v.push_back({"releaseTime", "Release time per key", "s",
                     "tuned through the model: after the end of the note until the sound stays 60 dB below the held note", 0.001, 20.0, Scale::Logarithmic, &P::tail});
        return v;
    }();
    return f;
}

/// Evidence level and origin of the defaults (table-wide, the text names all instruments; details in `Flutes.hpp`).
void addOrigin(ParameterSpec& a)
{
    const auto set = [&](EvidenceLevel level, std::string text) {
        a.evidenceLevel = level;
        a.origin = std::move(text);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax) set(EvidenceLevel::Calculation, "the range of the fingerings; of the organ an 8' stop from C2");
    else if (n == kFingerings)
        set(EvidenceLevel::Source, "flute after Wolfe & Smith 2003 Tab. II, the alto flute the same a fourth lower (FL5 a); shakuhachi the common fingerings without half "
                                   "holes, half holes assumed and opened so far that they are in tune with 46 mm of air at the mouth (FL26 a)");
    else if (n == kSections || n == kHoles)
        set(EvidenceLevel::Source, "flute after Dickens 2007 (Pearl PF-661 with C foot), alto flute the same times 4/3 (FL5 a), shakuhachi after Yoshikawa & Kajiwara 2015; "
                                   "an organ pipe has neither");
    else if (n == "airTemperature") set(EvidenceLevel::Calculation, "the flutes dry air at 26.85 °C as for the brass and the reeds (LF1 a), the organ at 20 °C");
    else if (n == "dividedAtThumbHole") set(EvidenceLevel::Calculation, "only the recorder");
    else if (n == "onePipePerKey") set(EvidenceLevel::Calculation, "the organ pipe");
    else if (n == "pipeDiameter" || n == "pipeHalving") set(EvidenceLevel::Source, "normal scale after Töpfer 1855: 155.5 mm at 8' C, halved at the 17th pipe (FL15 a)");
    else if (n.starts_with("pipe"))
        set(EvidenceLevel::Source, "principals surveyed by Castellengo 1999 are 2.4 and 4.4 keys narrower; their width of the mouth, cut-up a third of it (FL15 a)");
    else if (n == "windowMass") set(EvidenceLevel::Calculation, "shakuhachi: 46 mm of air, fitted to the frequencies of Yoshikawa & Kajiwara 2015; organ pipe per key after its mouth");
    else if (n == "lipRadius" || n == "lipLength") set(EvidenceLevel::Source, "lips and face as a pipe after Wolfe et al. 2001 section 3.4");
    else if (n.starts_with("mouthHole") || n == "riserHeight" || n.starts_with("cork")) set(EvidenceLevel::Source, "flute after Dickens 2007, alto flute times 4/3");
    else if (n.starts_with("mouthOpen")) set(EvidenceLevel::Source, "Fletcher 1975: 6 mm at C4, 3.5 mm at G6 (Coltman, quoted there); alto flute times 4/3");
    else if (n == "mouthArea") set(EvidenceLevel::Open, "shakuhachi 50 mm², replacement without a measurement (FL26 a)");
    else if (n == "edgeWidth") set(EvidenceLevel::Source, "flute: the mouth hole; shakuhachi 14 mm assumed");
    else if (n == "lipRatio") set(EvidenceLevel::Calculation, "10, chosen on loudness and timbre of the flute (FL16 a); organ pipe: a slit");
    else if (n.starts_with("slit")) set(EvidenceLevel::Open, "0.7 mm at C4 and 2^0.5 per octave, replacement without a measured rank (FL25 a); at E5 below the 0.5 mm of Castellengo 1999");
    else if (n == "attackTime" || n == "attackPeriods")
        set(EvidenceLevel::Calculation, "FL45 a: 40 ms; with the push of the tongue every key keeps its register (before, FL29 a, the flutes needed 100 ms)");
    else if (n.starts_with("tonguePush"))
        set(EvidenceLevel::Calculation, "FL45 a: chosen so that the flute grows from 30 to 3 dB below its level as fast as in the recordings without vibrato (Iowa MIS: 58 ms at mf, 53 ms at ff); organ pipe assumed alike");
    else if (n == "pressureRelease") set(EvidenceLevel::Open, "assumed");
    else if (n == "lipReach" || n == "lipAim")
        set(EvidenceLevel::Calculation, "chosen on all keys at pp, mf and ff so that the notes stay in their register at the ends of the lane (38-7c); an organ pipe has no lips");
    else if (n == "vibratoBreath")
        set(EvidenceLevel::Calculation, "FL35 a: 0.2 of the strength at 17 cents; pitch and level then swing as on recordings of the flute (9 to 15 cents, 1.2 to 1.8 dB, Iowa MIS)");
    else if (n.starts_with("flutter"))
        set(EvidenceLevel::Open, "assumed as for the reeds; no measurement at a flute found, Scavone 2005 p. 94 estimates up to 50 Hz");
    else if (n.starts_with("staccato")) set(EvidenceLevel::Open, "assumed as for the reeds (length measured on a tenor saxophone); the tongue cuts off the air");
    else if (n == "headLow" || n == "headHigh")
        set(EvidenceLevel::Calculation, "FL37 a: as much air as nearly all keys bear; the directions after Yoshikawa & Kajiwara 2015 and Wolfe, the rest is the length of the tube");
    else if (n == "headSoft") set(EvidenceLevel::Calculation, "FL37 a: continues what more air at the mouth does to loudness and centroid on the keys that bear it; not measured");
    else if (n.starts_with("swell")) set(EvidenceLevel::Open, "FL38 a: assumed, no measurement of a swell box found");
    else if (n.starts_with("tremulant"))
        set(EvidenceLevel::Open, "FL38 a: Pykett names some 75 % of the wind from peak to peak and 4 to 6 Hz (read in a summary only); time to start assumed");
    else if (n == "stepTime" || n == "lipMoveTime")
        set(EvidenceLevel::Open, "assumed, chosen on trills of a half and a whole step with 4, 6 and 8 turns per second: at 10 ms 97 of 100 end in their register, at 20 ms 93 (38-8b)");
    else if (n == "slurDip" || n == "slurDipTime")
        set(EvidenceLevel::Open, "assumed, chosen on bound leaps of the flute: when the pressure gives way by half for 40 ms every leap downwards from the highest keys arrives in its "
                                 "register, without it 95 of 100 (38-8a); the other flutes need none");
    else if (a.group == kBoundNotes) set(EvidenceLevel::Open, "assumed as for the reeds, checked on all keys so that the notes stay in their register (38-8a, 38-8b)");
    else if (a.group == kBreathGroup)
        set(EvidenceLevel::Measured, "FL27 a, FL28 a: fluctuation and noise of the held note, measured on recordings (Iowa MIS, TinySOL, VCSL, for the shakuhachi our own "
                                     "local evaluation) and on the test bench of the jet with the same chain; act only with a seed per occurrence");
    else if (n == kGoalTimbre)
        set(EvidenceLevel::Measured, "our own evaluation of recordings (38-1): per register and strength the median over the notes, the collections averaged");
    else if (n == kGoalPressure) set(EvidenceLevel::Source, "four players, Fletcher 1975: the softest at p and the loudest at f; transferred to alto flute and shakuhachi");
    else if (n.starts_with("wind")) set(EvidenceLevel::Open, "180 Pa at C4, 2^0.55 per octave, replacement without a measured rank; holds loudness and register over all pipes (FL25 a)");
    else if (n.starts_with("goalWay")) set(EvidenceLevel::Source, "around the rule of Fletcher 1975 eq. 2, 1.8 mm + 100 mm / sqrt(f)");
    else if (n == "goalLoudness" || n == "goalTilt" || n == "goalDynamics" || n == "goalTolerance")
        set(EvidenceLevel::Calculation, "the thresholds of the class after recordings (FL10 a to FL12 a) and what the jet reaches with the pressures of the players (38-4, 38-5)");
    else set(EvidenceLevel::Calculation, "range of the search (38-4, 38-5)");
}

std::vector<std::string> sourcesIn(const Preset& v, std::string_view name)
{
    for (const auto& [n, q] : v.sources)
        if (n == name) return q;
    return {"lumiviz"};
}

/// The lists of a group with the entries of `s` as defaults.
std::vector<ParameterSpec> listsOf(std::string_view group, const P& s)
{
    if (group == "Keys") return {list<FingeringRow>(kFingerings, "Fingerings", group, fingeringFields(), 1, 88, rowsOf(s.instrument.fingerings))};
    if (group == "Bore")
        return {list<Section>(kSections, "Bore", group, sectionFields(), 0, 512, s.instrument.bore.sections),
                list<ToneHole>(kHoles, "Tone holes", group, holeFields(), 0, 31, s.instrument.bore.holes)};
    if (group == kGoals)
        return {list<JetPipeGoal::Pressure>(kGoalPressure, "Blowing pressure of players", group, pressureFields(), 0, 88, s.goal.pressure),
                list<JetPipeGoal::Timbre>(kGoalTimbre, "Partials of the recordings", group, timbreFields(), 0, 9, s.goal.timbre)};
    return {};
}

ParameterTable buildTable(const Preset& preset)
{
    ParameterTable t;
    t.core = std::string(kCoreName);
    t.title = "Jet pipe";
    t.algorithmVersion = 1;
    t.noteMin = kKeyRangeMin;
    t.noteMax = kKeyRangeMax;
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    const auto add = [&](ParameterSpec a) {
        addOrigin(a);
        a.sources = sourcesIn(preset, a.name);
        a.definesSound = a.name != kNameNoteMin && a.name != kNameNoteMax && a.group != kGoals;
        // the tuner plays with randomness: whether a key keeps its register depends on it
        a.inFingerprint = !isPlayerOnly(a);
        t.values.push_back(std::move(a));
    };
    for (const std::string_view group : kGroups)
    {
        t.groups.emplace_back(group);
        for (const Field<P>& f : fields())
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

/// The line *lip*: firm lips open to 1/1.2 and blow a little less beside the edge, loose ones the other way round (38-7c).
constexpr double kLipReach = 1.2, kLipAim = -0.25;
/// FL35 a: the strength per cent of vibrato.
constexpr double kVibratoBreath = 0.2 / 17.0;

Preset preset(std::string name, std::string title, Flute instrument, Keys breathFrom, SourcesPerValue sources)
{
    Preset v{std::move(name), std::move(title), {}, std::move(sources)};
    P& p = v.performance;
    p.noteMin = instrument.fingerings.front().key;
    p.noteMax = instrument.fingerings.back().key;
    p.instrument = std::move(instrument);
    p.goal = goalOf(v.name);
    if (!p.goal.timbre.empty()) v.sources.emplace_back(std::string(kGoalTimbre), v.name == "flute" ? Keys{"iowa-mis-holzblaeser", "tinysol"} : Keys{"iowa-mis-holzblaeser"});
    if (!p.goal.pressure.empty())
    {
        v.sources.emplace_back(std::string(kGoalPressure), Keys{"fletcher1975"});
        for (const char* n : {"goalWayFrom", "goalWayTo"}) v.sources.emplace_back(n, Keys{"fletcher1975", "lumiviz"});
    }
    for (const Field<P>& f : fields())
        if (f.spec.group == kBreathGroup) v.sources.emplace_back(f.spec.name, breathFrom);
    return v;
}

/// Flute and alto flute, which has every dimension times `scale`.
Preset concertFlute(std::string name, std::string title, Flute instrument, double scale, double noise, Keys breathFrom)
{
    Preset v = preset(std::move(name), std::move(title), std::move(instrument), std::move(breathFrom),
                      {{std::string(kFingerings), {"wolfe2003"}}, {std::string(kSections), {"dickens2007"}}, {std::string(kHoles), {"dickens2007"}}});
    for (const char* n : {"mouthHoleIn", "mouthHoleOut", "riserHeight", "corkRadius", "corkLength", "edgeWidth"}) v.sources.emplace_back(n, Keys{"dickens2007"});
    for (const char* n : {"lipRadius", "lipLength"}) v.sources.emplace_back(n, Keys{"wolfe2001"});
    for (const char* n : {"mouthOpenLow", "mouthOpenHigh"}) v.sources.emplace_back(n, Keys{"fletcher1975"});
    P& p = v.performance;
    p.openLowM = 6.0e-3 * scale, p.openHighM = 3.5e-3 * scale;
    p.openLowKey = p.noteMin, p.openHighKey = p.noteMin + 31;
    p.edgeWidthM = 2.0 * p.instrument.mouth.holeOutRadiusM;
    if (v.name == "flute") p.slurDip = 0.5;
    p.vibratoBreath = kVibratoBreath;
    p.lipReach = kLipReach, p.lipAim = kLipAim;
    p.pitchSpreadCent = {2.0, 2.3, 2.3};
    p.strengthSpread = {0.105, 0.08, 0.08};
    p.jetNoise = noise;
    return v;
}

Preset shakuhachiPreset()
{
    Preset v = preset("shakuhachi", "Shakuhachi", shakuhachi(), {"lumiviz"},
                      {{std::string(kFingerings), {"yoshikawa2015", "lumiviz"}}, {std::string(kSections), {"yoshikawa2015"}}, {std::string(kHoles), {"yoshikawa2015"}},
                       {"windowMass", {"yoshikawa2015", "lumiviz"}}});
    P& p = v.performance;
    p.mouthAreaM2 = 50e-6;
    p.edgeWidthM = 14e-3;
    p.lipReach = kLipReach, p.lipAim = kLipAim;
    p.vibratoBreath = kVibratoBreath;
    p.headLow = 1.4, p.headHigh = 0.7, p.headSoftDb = 2.0;
    p.pitchSpreadCent = {4.0, 4.0, 4.0};
    p.strengthSpread = {0.14, 0.14, 0.14};
    p.jetNoise = 0.15;
    return v;
}

Preset organPreset()
{
    Flute f;
    f.name = "pipe_organ";
    f.celsius = PipeScale{}.celsius;
    for (int key = 36; key <= 96; ++key) f.fingerings.push_back({key, 1, {}, -1});
    Preset v = preset("pipe_organ", "Pipe organ", std::move(f), {"vcsl-floeten"}, {{"pipeDiameter", {"toepfer1855"}}, {"pipeHalving", {"toepfer1855"}}});
    for (const char* n : {"pipeNarrower", "pipeMouth", "pipeCutUp"}) v.sources.emplace_back(n, Keys{"castellengo1999", "lumiviz"});
    P& p = v.performance;
    p.rank = true;
    p.lipRatio = 0.0;
    p.pressureSpread = 0.012;
    p.jetNoise = 0.065, p.jetNoiseQ = 1.0, p.jetNoisePlace = 0.1;
    return v;
}

}  // namespace

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> v = {
        concertFlute("flute", "Flute", flute(), 1.0, 0.029, {"iowa-mis-holzblaeser", "tinysol", "vcsl-floeten"}),
        concertFlute("alto_flute", "Alto flute", altoFlute(), 4.0 / 3.0, 0.053, {"iowa-mis-holzblaeser"}),
        shakuhachiPreset(),
        organPreset(),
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
        t.info.computePath = ComputePath::Chain;  // 38-8a: bound notes are one tone
        t.info.velocityLevelInName = true;
        t.info.lanes = {std::string(lane::kExpression), std::string(lane::kPitch), std::string(lane::kVibrato), std::string(kLaneBreath), std::string(kLaneLip), std::string(kLaneHead),
                        std::string(kLaneSwell), std::string(kLaneTremulant)};
        t.info.lines = {CoreLine{std::string(kLaneBreath), 0.0, kBreathMax, 1.0, ""}, CoreLine{std::string(kLaneLip), -1.0, 1.0, 0.0, "", "the jet on the edge: out −1 · as tuned 0 · in +1"},
                        CoreLine{std::string(kLaneHead), -2.0, 0.5, 0.0, "semitones", "the head against the blowing edge: meri −2 · as tuned 0 · kari +½"},
                        CoreLine{std::string(kLaneSwell), 0.0, 1.0, 1.0, "", "the shutters of the swell box, for all pipes: closed 0 · open 1"}};
        t.info.sharedLane = std::string(kLaneTremulant);
        t.stepNames = [](const Values&, std::string_view lane) { return lane == kLaneTremulant ? std::vector<std::string>{"off", "on"} : std::vector<std::string>{}; };
        t.withoutEffect = [](const Values& w, std::string_view name) -> std::string {
            const auto isIn = [&](std::string_view group) {
                const ParameterSpec* a = findSpec(coreType().table, name);
                return a != nullptr && a->group == group;
            };
            const Value* rank = w.find("onePipePerKey");
            const bool organ = rank != nullptr && std::get_if<bool>(rank) != nullptr && *std::get_if<bool>(rank);
            if (organ) return isIn(kBoundNotes) || isIn(kTongueSound) ? "each pipe speaks for itself" : std::string();
            return isIn(kDivision) ? "only an organ" : std::string();
        };
        t.readsLane = [](const Values& w, std::string_view lane) {
            const auto valueOf = [&](std::string_view name) { return w.find(name); };
            const Value *rank = valueOf("onePipePerKey"), *low = valueOf("headLow");
            const bool organ = rank != nullptr && std::get_if<bool>(rank) != nullptr && *std::get_if<bool>(rank);
            const bool head = low != nullptr && std::get_if<double>(low) != nullptr && *std::get_if<double>(low) > 1.0;
            if (lane == kLaneSwell || lane == kLaneTremulant) return organ;
            if (organ) return false;  // FL38 a: nobody shapes a single pipe
            return lane == kLaneHead ? head : lane == kLaneLip ? !head : true;
        };
        // FL34 a: as on the reeds without what only a reed has; an organ binds nothing
        t.blownWaysFrom = [](const Values& w) {
            const Value* rank = w.find("onePipePerKey");
            const bool flute = rank == nullptr || std::get_if<bool>(rank) == nullptr || !*std::get_if<bool>(rank);
            BlownWays b;
            b.slurs = b.endGesture = b.staccato = b.flutter = b.trill = flute;
            if (!flute) b.none = "Each pipe speaks for itself";
            return b;
        };
        t.info.blownArticulation = true;
        t.info.breathLine = std::string(kLaneBreath);
        t.info.continuousExcitation = true;
        t.info.innerQuantities = {std::string(kInnerMouth), std::string(kInnerJet), std::string(kInnerFlow)};
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> { return std::make_shared<const JetPipeCore>(performanceFrom(w)); };
        t.playableKeysFrom = [](const Values& w) {
            std::vector<PlayableKey> keys;
            if (const Value* l = w.find(kFingerings))
                for (const FingeringRow& r : entriesFrom(*l, fingeringFields())) keys.push_back({r.key, 0});
            return keys;
        };
        // the level of the note with the factor of the lanes, through the scale of the pattern (FS1-1 a), gives the strength like the note itself; an
        // organ does not breathe
        t.flowLawFrom = [](const Values& w) -> FlowLaw {
            const auto p = std::make_shared<const P>(performanceFrom(w));
            if (p->rank || !isTuned(*p)) return {};
            return [p](int note, double velocityLevelDb, double factor, double scaleFactor) {
                const double f = std::clamp(factor, 0.0, kBreathMax);
                const double level = std::min(0.0, velocityLevelDb + 40.0 * std::log10(std::max(f, 1e-4))) / (scaleFactor > 0.0 ? scaleFactor : 1.0);
                return airFlowAt(*p, note, dynamics::atLevel(p->strengthPerLevel, p->dynamicsDb, note, level).strength);
            };
        };
        t.reedAirLawsFrom = [](const Values& w) -> ReedAirLaws {  // the tongue stops the air at the end of a staccato note
            const P p = performanceFrom(w);
            return {{}, [part = p.staccatoPart, longest = p.staccatoLongestS](double lengthS) { return std::min(part * lengthS, longest); }};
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

Values valuesFrom(const P& performance)
{
    Values w;
    for (const std::string_view group : kGroups)
    {
        for (const Field<P>& f : fields())
            if (f.spec.group == group) w.fields.emplace_back(f.spec.name, f.read(performance));
        for (ParameterSpec& l : listsOf(group, performance)) w.fields.emplace_back(l.name, std::move(l.defaultValue));
        if (group == "Tunable")
            for (const TunedField& g : tunedFields()) w.fields.emplace_back(g.name, g.at(const_cast<P&>(performance)));  // read only
    }
    w.fields.emplace_back(std::string(kReference), performance.outputReference);
    return w;
}

P performanceFrom(const Values& values)
{
    P s;
    s.instrument.bore.end = Termination::Unflanged;
    for (const Field<P>& f : fields())
        if (const Value* w = values.find(f.spec.name)) f.set(s, *w);
    if (const Value* w = values.find(kSections)) s.instrument.bore.sections = entriesFrom(*w, sectionFields());
    if (const Value* w = values.find(kHoles)) s.instrument.bore.holes = entriesFrom(*w, holeFields());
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

JetPipeStroke strokeFrom(const ToneJob& job, const P& performance)
{
    if (performance.rank)
    {
        // every pipe speaks for itself: no bound notes, no ways of playing, of the lanes only those of the whole division (FL38 a)
        const auto foreign = [](const Lane& l) { return l.name != kLaneSwell && l.name != kLaneTremulant; };
        ChainNote plain;
        if (!job.notes.empty()) plain = job.notes.front();
        plain.staccato = plain.slap = plain.flutter = plain.subtone = plain.growl = false;
        plain.trill = {};
        plain.endGesture = EndGesture::None;
        if (std::any_of(job.lanes.begin(), job.lanes.end(), foreign) || job.notes.size() > 1 || (!job.notes.empty() && !(plain == job.notes.front())))
        {
            ToneJob own = job;
            std::erase_if(own.lanes, foreign);
            own.notes = {plain};
            return strokeFrom(own, performance);
        }
    }
    JetPipeStroke a;
    a.rate = static_cast<int>(job.rate);
    a.vibratoHz = job.vibratoRate.value_or(performance.vibratoHz);
    a.vibratoPhase = job.vibratoPhase;
    a.seed = job.seed;
    if (job.notes.empty()) return a;
    const ChainNote& first = job.notes.front();
    /// The lane in frames from the start of the note, within its limits; empty without one.
    const auto laneOf = [&](std::string_view name, double from, double to) {
        const Lane* s = findLane(job, name);
        Lane v = s != nullptr ? *s : Lane{};
        for (LanePoint& p : v.points) p.frame -= first.start, p.value = std::clamp(p.value, from, to);
        return v;
    };
    const auto levels = [&](int note, int level) {
        return dynamics::levelContour(laneOf(lane::kExpression, 0.0, 1.0), laneOf(kLaneBreath, 0.0, kBreathMax), job.rate, [&](double f) {
            return dynamics::atLevelWithFactor(performance.strengthPerLevel, performance.dynamicsDb, note, level, f);
        });
    };
    player::chainFrom(a, job, performance, levels);
    if (performance.rank)
    {
        a.swell = {1.0, laneOf(kLaneSwell, 0.0, 1.0)};
        a.tremulant = {0.0, laneOf(kLaneTremulant, 0.0, 1.0)};
        a.tremulantPhase = 2.0 * std::numbers::pi * std::fmod(performance.tremulantHz * job.startS, 1.0);
    }
    a.lip = {0.0, laneOf(kLaneLip, -1.0, 1.0)};
    a.head = {0.0, laneOf(kLaneHead, -2.0, 0.5)};
    a.pitchCent = {0.0, laneOf(lane::kPitch, -4800.0, 4800.0)};
    a.vibratoCent = {0.0, laneOf(lane::kVibrato, -1200.0, 1200.0)};
    return a;
}

JetPipeCore::JetPipeCore(P performance) : m_performance(std::move(performance)), m_pipes(pipesOf(m_performance)) {}

Frames JetPipeCore::tail(const ToneJob& job, Frames maximum) const
{
    if (job.notes.empty()) return std::min<Frames>(maximum, 1);
    const double tuned = valueAtNote(m_performance.tail, job.notes.back().note, Scale::Logarithmic);
    const auto f = static_cast<Frames>(std::ceil((tuned > 0.0 ? tuned : 1.0) * job.rate));
    return std::clamp<Frames>(f, 1, std::max<Frames>(1, maximum));
}

void JetPipeCore::compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const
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
    const bool mouth = wanted(kInnerMouth), jet = wanted(kInnerJet), flow = wanted(kInnerFlow);
    JetPipeInner inner;
    computeJetPipe(m_performance, m_pipes, strokeFrom(job, m_performance), job.frames, tone, mouth || jet || flow ? &inner : nullptr);
    const auto handOut = [&](std::string_view name, std::string unit, std::vector<double>& values) {
        innerQuantities->result.push_back(InnerQuantity{std::string(name), std::move(unit), std::move(values)});
    };
    if (mouth) handOut(kInnerMouth, "m³/s", inner.mouthFlowM3S);
    if (jet) handOut(kInnerJet, "m", inner.displacementM);
    if (flow) handOut(kInnerFlow, "m³/s", inner.airFlowM3S);
}

}  // namespace lumi::core_models::woodwind::jet
