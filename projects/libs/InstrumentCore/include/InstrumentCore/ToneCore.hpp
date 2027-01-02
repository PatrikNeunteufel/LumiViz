/**
 * @file ToneCore.hpp
 * @brief InstrumentCore: the one tone interface of the cores — `ToneCore`, the info per core and the factory
 *        by name (Instrumente_IC_Konzept.md IK2-0 a, IK2-3 a, IK2-4 a, IK2-10 a)
 *
 * A **core** is a calculation method (grand piano, tone bar, membrane, reed …). Its kind is described by a `CoreType`: the
 * parameter table, the info and `create`, which builds a `ToneCore` from sanitized values — in doing so the
 * core computes its preparation once (`vorbereite(Spiel)` in IK2-3 a: `prepare`, and whatever has to be computed on
 * loading). A `ToneCore` belongs to one instrument, is immutable afterwards and may compute from several threads at
 * once; the app holds it as `std::shared_ptr<const ToneCore>` and remembers it under the fingerprint of the instrument.
 *
 * The cores themselves are not here but in the library `InstrumentModels` (BK1 a): per class one adapter that
 * holds its `<X>Performance` and calls its `compute<X>Audio` (the grand piano:
 * `InstrumentModels/hammer/HammerCore.hpp`), plus the factory of the built-in cores (`InstrumentModels/Cores.hpp`).
 * This library knows no core; the tests also build their own factories.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentCore/ToneJob.hpp"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models
{

/// Over which span a core computes (IC T2 a).
enum class ComputePath : int
{
    Note = 0,   ///< one tone per note
    Chain = 1,  ///< one tone over several slurred notes
    Clip = 2,   ///< the notes of a clip in one piece (state across the notes)
};

/// What the planning has to know about a core without creating it (replaces `InstrumentInfo::hammer` in 34d).
/// Since 0.18.0 (34m-10e, AT3-1 a): a line that a core reads — a lane by name with values between `from` and `to`,
/// linear between the points; without points `defaultValue` applies (the core then computes bit for bit as without the
/// lane).
struct CoreLine
{
    std::string name;     ///< what the lane is called in the job, e.g. `breath`
    double from = 0.0;
    double to = 1.0;
    double defaultValue = 0.0;
    std::string unit;  ///< for the display, e.g. `cent`; empty = none
    std::string meaning{};  ///< since 0.38.0: what its ends are, e.g. `out −1 · as tuned 0 · in +1`; empty = the app says it

    [[nodiscard]] bool operator==(const CoreLine&) const = default;
};

struct CoreInfo
{
    ComputePath computePath = ComputePath::Note;
    /// the velocity level belongs to the name of the tone (`:a<velocityLevel>`) — the core computes differently per level
    bool velocityLevelInName = true;
    /// the lanes the core reads (`lane::kExpression` …); the editor shows exactly these (§6a)
    std::vector<std::string> lanes;
    /// the inner quantities the core hands out on request (contact force, modes …)
    std::vector<std::string> innerQuantities;
    /// the preparation (`create`) takes noticeable time (computing modes, tuning) — the app computes it in the background
    bool preparationExpensive = false;
    /// the body lies outside the core, at the layer (FU1 a: the app convolves it — the grand piano; class 2 with
    /// `bodyImpulseResponse`); otherwise the core computes it itself (classes 4 and 5, IK2-10 a) and the Creator shows
    /// no *Body* box (CK1 a, §6a 1; 34g)
    bool bodyOnLayer = false;
    /// the core excites continuously (wind, bow, breath — SK4 a, ZV3 a): the expression is the strength of the
    /// excitation, not a level. The app gives it the lanes of pattern and clip over time in the job and does not apply
    /// the expression as a level after the tone (34j-7; `bar` with a bow names `expression` and stays with the level)
    bool continuousExcitation = false;
    /// Since 0.7.0 (34k-7b, GZ5 a, GZ7 a): the core computes the body at the bridge in its string loop — it wants the
    /// `Bridge` in the job and outputs the force per bridge point with `computeAtBridge`; the app convolves each with
    /// the response of the body at its bridge point and adds them up (the plucked string from algorithm version 2 on)
    bool bridgeInJob = false;
    /// Since 0.11.0 (34k-7e, RU1 a): the core computes only at this rate (Hz); the app computes the layer including the
    /// convolution at it and resamples the tone (`Resampler.hpp`). 0 = any rate
    double fixedRate = 0.0;
    /// Since 0.12.0 (34k-8b, GZ1-1 a, ZG2 a): the core can play a string set — a note is then a fretted string with
    /// fret, direction and articulation (`ChainNote`). Which set an instrument carries is told by
    /// `CoreType::stringSetFrom` from its values (empty = none: the harp and the harpsichord of the core `pluckedString`)
    bool stringSet = false;
    /// Since 0.15.0 (34m-8, BW1 a, BW2 a): the core reads the articulation of a blown note (`ChainNote::endGesture`,
    /// `ChainNote::growl`) — the app then offers it on the note and puts it into the job
    bool blownArticulation = false;
    /// Since 0.37.0 (37-8e, RO24 a, RO25 a): the core reads how a note of a reed instrument is tongued and coloured
    /// (`ChainNote::staccato`, `slap`, `flutter`, `subtone`) and its `trill` — the app then offers them on the note
    bool reedArticulation = false;
    /// Since 0.18.0 (34m-10e, AT3-1 a): the lines among `lanes` — lanes the core reads linearly between their points
    /// (e.g. *Breath* and *Lip* on brass); all other lanes except Expression, Pitch, Vibrato and Bend are switches
    std::vector<CoreLine> lines;
    /// Since 0.20.0 (34m-10f-3): the line among `lines` that forms the strength together with level and expression
    /// (`breath` on brass, AT3-2 a) — the planning uses it for the factor of the flow law (`CoreType::flowLawFrom`);
    /// empty = none
    std::string breathLine;
    /// Since 0.38.0 (38-8, FL38 a): the switch lane that sets something running which all tones of an instrument share; while it is on, the job carries
    /// `ToneJob::startS`. Empty = none
    std::string sharedLane;
    /// Since 0.21.0 (34m-10f-5, ST1 a, ST1-1 a): the line among `lines` on which the planning puts the fixed intonation
    /// offset per occurrence (`CoreType::spreadLawFrom`; `lip` on brass); empty = none
    std::string spreadLine;
    /// Since 0.26.0 (S306, HP7-3 a): the lane through which the core reads the position of its damper (0 … 1; `damper`
    /// on the grand piano) — the planning forms it from the *Sustain* lane (`CoreType::damperLawFrom`); it is neither
    /// among `lanes` nor among `lines`, so that the editor does not show it as a separate lane. Empty = none
    std::string damperLane;

    [[nodiscard]] bool operator==(const CoreInfo&) const = default;
};

/// Since 0.12.0 (34k-8b, ZG2 a): the string set of an instrument as its core plays it. The app uses it for the planning
/// (tabs, chord diagrams, string choice, strum) and does not keep a second copy: in the core the tuning is tied to
/// tension, tuned tables and bridge points.
struct CoreStringSet
{
    /// per string the tone of the open string (MIDI) in the order of the core — the position is
    /// `ChainNote::stringIndex`; a course is one string. Empty = no string set
    std::vector<int> openStrings;
    double scaleLength = 0.0;  ///< the vibrating length from the nut to the bridge in m
    int frets = 0;       ///< this far the hand reaches (semitones above the open string; with `fretless` the same span
                         ///< without frets)
    bool fretless = false; ///< without frets: a slide glides continuously

    [[nodiscard]] bool isStringSet() const { return !openStrings.empty(); }
    [[nodiscard]] bool operator==(const CoreStringSet&) const = default;
};

/// Since 0.30.0 (36-8f): where the bow turns within the first tone of a job, in frames from its start, ascending.
using BowTurns = std::function<std::vector<Frames>(const ToneJob& job)>;

/// Since 0.29.0 (36-8e): a string of a bowed instrument. It has no frets, therefore no `CoreStringSet`.
struct BowedStringRange
{
    int openNote = 0;  ///< MIDI
    int highest = 0;   ///< the highest pitch above the open string, in semitones

    [[nodiscard]] bool operator==(const BowedStringRange&) const = default;
};

/// Since 0.16.0 (34m-9, NT1 a): a key that an instrument plays, as its core names it. The app marks the other
/// keys as silent in Creator and editor (sketch S273, concept §6a).
struct PlayableKey
{
    int note = 0;
    int naturalTone = 0;  ///< 0 = none named; n > 0: the key plays the n-th natural tone (the alphorn, LR4 a)

    [[nodiscard]] bool operator==(const PlayableKey&) const = default;
};

/// An inner quantity during the calculation (IK2-3 a: "on request as data, all measuring at the output in the
/// measurement").
struct InnerQuantity
{
    std::string name;
    std::string unit;
    std::vector<double> values;
};

/// The inner quantities a caller wants, and what the core delivers for them.
struct InnerQuantities
{
    std::vector<std::string> requested;
    std::vector<InnerQuantity> result;
};

/// What a core outputs at a bridge point (34k-7b, GZ5 a).
struct BridgeForce
{
    /// the key of the bridge point (`Bridge::Point::key`); −1 = no bridge point: `force` is the finished tone (the
    /// default of `computeAtBridge` for cores without `bridgeInJob`)
    int key = -1;
    /// per frame the force perpendicular to the top plate (`ToneJob::frames` values), in the scale of the core — after the
    /// convolution the app brings the tone to its level with the reference of the core
    std::vector<float> force;
    /// on which bridge (`Bridge::Point::bridge`, S304): 0 the main bridge, 1 the 4' bridge of the harpsichord
    int bridge = 0;
    /// Since 0.33.0 (36-9c, BO39 a): on which body — 0 that of `ToneJob::bridge`, n > 0 `ToneJob::otherBridges[n − 1]`
    int body = 0;
};

/// A running calculation at the bridge (NK1 a, since 0.11.0): every call gives the next frames.
class BridgeCalculation
{
public:
    virtual ~BridgeCalculation() = default;
    /// The next `frames` values per bridge point, in the same order as `ToneCore::computeAtBridge`.
    virtual void advance(Frames frames, std::vector<BridgeForce>& forces) = 0;
};

/// A core, prepared for an instrument.
class ToneCore
{
public:
    virtual ~ToneCore() = default;

    /// How long the tone sounds after the end of the last note, in frames, at most `maximum`.
    /// Counted from the end of the note in the output, a lead included.
    [[nodiscard]] virtual Frames tail(const ToneJob& job, Frames maximum) const = 0;

    /// Since 0.33.0 (36-9c, BO38 a): the output begins this many frames before the time 0 of the job — the players of a
    /// section who come in early. The notes may end up to as much later. `ToneJob::frames` counts the lead.
    [[nodiscard]] virtual Frames lead([[maybe_unused]] const ToneJob& job) const { return 0; }

    /// Compute the tone: afterwards `tone` has `job.frames` values in mono (peak around 0.5 at the reference note and
    /// level 0, `normalize`). With `innerQuantities` also the requested inner quantities, as far as the core knows them.
    virtual void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const = 0;

    /// Since 0.7.0 (34k-7b): the force per bridge point at which the tone excites the body — the played string and the
    /// sympathetically vibrating ones, one `BridgeForce` each. The default calls `compute` and returns the finished
    /// tone as one force without a bridge point (key −1); a core with `bridgeInJob` overrides it.
    virtual void computeAtBridge(const ToneJob& job, std::vector<BridgeForce>& forces, InnerQuantities* innerQuantities = nullptr) const;

    /// Since 0.11.0 (34k-7e, NK1 a): the same calculation in chunks, together bit for bit like `computeAtBridge`
    /// (`job.frames` does not count). The default is `nullptr`: the core computes only in one go.
    [[nodiscard]] virtual std::unique_ptr<BridgeCalculation> beginAtBridge(const ToneJob& job) const;
};

/// Since 0.19.0 (34m-10f-1): the air flow of a blown tone in l/s — key, velocity level in dB (≤ 0, like
/// `ToneJob::velocityLevel`) and the factor of the lanes at this time (expression × breath, 0 … 1). A key the instrument
/// does not play gives 0. The planning uses it to run the lungs (AZ1 a, LV1 a). Since 0.20.0 (34m-10f-3, FS1 a, FS1-1
/// a) also the scale of the pattern's dynamics (> 0, 1 = the levels are the played dynamics; 0.5 = they are compressed
/// to half): the law reads the level of the tone divided by it against the measured dynamics of the instrument.
using FlowLaw = std::function<double(int note, double velocityLevelDb, double factor, double scaleFactor)>;

/// Since 0.21.0 (34m-10f-5, ST1 a, ST1-1 a): the intonation spread of an instrument — per key the standard deviation
/// in cents of the fixed offset that the planning draws per occurrence of a note from its seed and puts on the line
/// `CoreInfo::spreadLine`. A key the instrument does not play gives 0.
using SpreadLaw = std::function<double(int note)>;

/// Since 0.37.0 (37-8e): what the ways of playing of a reed instrument change about its breathing. An empty function
/// changes nothing.
struct ReedAirLaws
{
    FlowLaw subtone;                                  ///< the air flow of a note with *Subtone*
    std::function<double(double lengthS)> staccatoS;  ///< how long the air flows in a *Staccato* note of this length
};

/// Since 0.38.0 (38-8, FL34 a): which ways of playing a blown note an instrument reads (`ChainNote`).
struct BlownWays
{
    bool slurs = false;       ///< bound notes: *Legato*, *Soft tongue*, *Slide*
    bool endGesture = false;  ///< *Fall*, *Doit*
    bool growl = false;
    bool staccato = false, slap = false, flutter = false, subtone = false;
    bool trill = false;
    std::string none{};       ///< why the instrument reads none of them, e.g. `Each pipe speaks for itself`; for the menu

    [[nodiscard]] bool operator==(const BlownWays&) const = default;
};

/// Since 0.26.0 (S306, HP7-3 a): this many steps the position of a damper counts — 0 rests fully on the string, this
/// one is free.
inline constexpr int kDamperSteps = 16;
/// … and how long (s to −60 dB) a key sounds at a step; 0 = the key has no damper. With this the planning
/// tells how far a contour of the pedal can still be heard.
using DamperLaw = std::function<double(int note, int velocityLevel)>;

/// Since 0.27.0 (31i-8, LT2 a): the load the strings of a key put on the body — their wave impedance N·√(T·µ) in kg/s.
struct StringLoad
{
    int key = 0;
    double impedance = 0.0;

    [[nodiscard]] bool operator==(const StringLoad&) const = default;
};

/// The kind of a core.
struct CoreType
{
    ParameterTable table;
    CoreInfo info;
    /// builds the core from values that are already sanitized against the table (`sanitizeValues` without errors)
    std::function<std::shared_ptr<const ToneCore>(const Values& values)> create;
    /// Since 0.12.0 (34k-8b, ZG2 a): the string set from sanitized values; mandatory if `info.stringSet`, otherwise empty
    std::function<CoreStringSet(const Values& values)> stringSetFrom;
    /// Since 0.29.0 (36-8e): the strings of a bowed instrument from sanitized values, in the order of
    /// `ChainNote::stringIndex`; the core then reads string, stroke direction, way of bowing and slur of a note.
    /// Empty (or no function) = not bowed. Optional; cheap — without `create`
    std::function<std::vector<BowedStringRange>(const Values& values)> bowedStringsFrom;
    /// Since 0.30.0 (36-8f): the turns of the bow of an instrument from sanitized values, as planned before the note is
    /// computed. Optional; cheap — without `create`
    std::function<BowTurns(const Values& values)> bowTurnsFrom;
    /// Since 0.15.0 (34m-8, sketch S271): the names of the steps of an integer switch lane from the values of an instrument
    /// (step 0, 1, … — e.g. `mute`: `open`, then the kind per mute); empty = without names (the number is shown). Optional
    std::function<std::vector<std::string>(const Values& values, std::string_view lane)> stepNames;
    /// Since 0.16.0 (34m-9, NT1 a): the keys the instrument plays with these values, ascending; empty (or no
    /// function) = every key of the range (`keyRangeOf`). Optional. Read via `playableKeys`
    std::function<std::vector<PlayableKey>(const Values& values)> playableKeysFrom;
    /// Since 0.17.0 (34m-10d-1, SA1 a): does the instrument compute randomness with these values (fluctuation, noise),
    /// so that every occurrence of a note sounds different? Then the app plans its tones per occurrence and gives each
    /// a seed (`ToneJob::seed`). Empty (no function) or false = no. Optional
    std::function<bool(const Values& values)> randomPerOccurrenceFrom;
    /// Since 0.19.0 (34m-10f-1): the flow law of the instrument with these (sanitized) values; an empty law (or no
    /// function) = the instrument does not breathe (no lungs). Optional; cheap — without `create`
    std::function<FlowLaw(const Values& values)> flowLawFrom;
    /// Since 0.37.0 (37-8e): how *Subtone* and *Staccato* breathe. Acts only with `flowLawFrom`. Optional; cheap
    std::function<ReedAirLaws(const Values& values)> reedAirLawsFrom;
    /// Since 0.38.0 (38-8): the ways of playing of the instrument with these values, where one core serves flutes and an organ. No function = those of the
    /// info. Optional; cheap. Read via `blownWays`
    std::function<BlownWays(const Values& values)> blownWaysFrom;
    /// Since 0.21.0 (34m-10f-5, ST1 a): the intonation spread of the instrument with these (sanitized) values; an empty
    /// law (or no function) = no spread. Acts only with `CoreInfo::spreadLine`. Optional; cheap — without
    /// `create`
    std::function<SpreadLaw(const Values& values)> spreadLawFrom;
    /// Since 0.26.0 (S306, HP7-3 a): the damper of the instrument with these (sanitized) values; an empty law (or no
    /// function) = none. Acts only with `CoreInfo::damperLane`. Optional; cheap — without `create`
    std::function<DamperLaw(const Values& values)> damperLawFrom;
    /// Since 0.24.0 (34m-10h-4, XB2 a): why an adjustable value has no effect on this instrument (English, short — e.g.
    /// `no valves`); empty (or no function) = it has an effect. Optional
    std::function<std::string(const Values& values, std::string_view value)> withoutEffect;
    /// Since 0.31.0 (36-8g): the default of an adjustable value for the instrument these values describe, where one core
    /// serves many (the tremolo of a viola is not that of a violin). No function = the default of the table. Optional
    std::function<Value(const Values& values, std::string_view value)> defaultFrom;
    /// Since 0.31.0 (36-8g): writes into the values what the core remembers of the body at its bridge (`nullptr` =
    /// rigid), so that values tuned with another body are stale. No function = nothing is tuned with the body. Optional
    std::function<void(Values& values, const Bridge* bridge)> setBody;
    /// S304 (RG1 a): does an instrument with these values read the lane `lane` of the info? (e.g. the registers only
    /// the harpsichord); no function = every one. Optional
    std::function<bool(const Values& values, std::string_view lane)> readsLane;
    /// Since 0.27.0 (31i-8, LT2 a): the load of the strings per key with these (sanitized) values. If a core names it,
    /// the app convolves its tone with the strung body (`body::stringUp`) and gives it that body as `ToneJob::bridge`:
    /// from it the core computes how the body brakes the string. No function = the body stays as it is in the file.
    /// Optional; cheap
    std::function<std::vector<StringLoad>(const Values& values)> stringLoadFrom;
    /// Since 0.34.0 (36-9d, BO40 a): the values an instrument has once per body — first what names the body (`setBody`),
    /// then what is tuned with it. Empty = the core knows one body. With `createWithBodies`
    std::vector<std::string> perBody;
    /// Since 0.34.0: the core with further bodies. `others`: per body the complete values (`withBody`), sanitized like
    /// `values`. In the job the bodies are `ToneJob::otherBridges` in the same order
    std::function<std::shared_ptr<const ToneCore>(const Values& values, const std::vector<Values>& others)> createWithBodies;
    /// Since 0.34.0: how many players an instrument with these values has. No function = one. Optional; cheap
    std::function<int(const Values& values)> playersFrom;
    /// Since 0.34.0: how long before the beat its tones begin at most, in s — what `ToneCore::lead` says, for the planning.
    /// No function = 0. Optional; cheap
    std::function<double(const Values& values)> leadFrom;
    /// Since 0.34.0: makes the values those of one player. The reference of the output is measured with them, so that it
    /// does not depend on the number of players. No function = as they are. Optional
    std::function<void(Values& values)> onePlayer;
};

/// Since 0.34.0 (36-9d): the values of an instrument at one of its further bodies — `values` with those of `body` that a
/// core has once per body (`CoreType::perBody`), their fingerprints included. What is missing in `body` stays that of `values`.
[[nodiscard]] Values withBody(const CoreType& type, const Values& values, const Values& body);
/// The other way round: only the values per body, with their fingerprints.
[[nodiscard]] Values perBodyOf(const CoreType& type, const Values& values);

/// Since 0.16.0 (NT1 a): the playable keys of an instrument — those of the core (`playableKeysFrom`), limited to the range
/// (`keyRangeOf`) and ascending, otherwise every key of the range with natural tone 0.
[[nodiscard]] std::vector<PlayableKey> playableKeys(const CoreType& type, const Values& values);

/// Since 0.38.0 (38-8): `blownWaysFrom`, otherwise what `blownArticulation`, `reedArticulation` and the computation path of the info say.
[[nodiscard]] BlownWays blownWays(const CoreType& type, const Values& values);

/// Since 0.31.0 (36-8g): the default of a value for this instrument — `defaultFrom`, otherwise that of the table.
[[nodiscard]] Value defaultOf(const CoreType& type, const Values& values, const ParameterSpec& spec);

/// Since 0.16.0 (NT1 a): the playable key nearest to the middle of the range (the lower one in a tie);
/// with a range without gaps the middle itself (rounded down) like `referenceProbe`. −1 if no key is playable.
[[nodiscard]] int middlePlayableKey(const CoreType& type, const Values& values);

/// The cores by name.
class Factory
{
public:
    /// Registers a type; what comes back is what is wrong (name empty or duplicate, table faulty, no
    /// `create`; since 0.12.0 a string set in the info without `stringSetFrom` or vice versa) — then it is not
    /// registered.
    std::vector<std::string> registerType(CoreType type);

    /// The type with this name, or `nullptr`.
    [[nodiscard]] const CoreType* type(std::string_view name) const;
    /// The names in the order of registration.
    [[nodiscard]] std::vector<std::string> names() const;

    /// Sanitizes `values` against the table and builds the core. `nullptr` if the name is unknown or the values
    /// have errors; `errors` then says which.
    [[nodiscard]] std::shared_ptr<const ToneCore> create(std::string_view name, Values values,
                                                         std::vector<std::string>* errors = nullptr) const;
    /// Since 0.34.0 (36-9d): the same with further bodies (`withBody`); without any like `create`. A core that knows only
    /// one body ignores them.
    [[nodiscard]] std::shared_ptr<const ToneCore> create(std::string_view name, Values values, std::vector<Values> others,
                                                         std::vector<std::string>* errors) const;

private:
    std::vector<CoreType> m_types;
};

/// This is the peak of the tone at the reference note at level 0 (IC `normalize`; LumiViz adjusts the level by LUFS).
inline constexpr double kNormPeak = 0.5;

/// The reference of the output (IK2-10 a, IC `normalize` per class — here once): first sets the value `referenceName`
/// (number) to 1, computes `probe` and sets it to raw peak / `kNormPeak`; the raw peak is the peak of the tone times the
/// reference it was computed with. `rounds` times (two if parts of the sound depend on the reference, like the noise shares
/// of the membrane). A silent tone gives 1. On errors (core unknown, values wrong) 0 and `errors`.
[[nodiscard]] double normalize(const Factory& factory, std::string_view core, Values values, std::string_view referenceName,
                              const ToneJob& probe, int rounds = 1, std::vector<std::string>* errors = nullptr);

/// The probe of the reference (IC `normalize`: "tone at the middle at level 0", J10): the middle note of the key range
/// (rounded down), equal-tempered to A4 = 440 Hz, level 0, held for one second and computed at 48 kHz.
[[nodiscard]] ToneJob referenceProbe(const ParameterTable& table);
/// The same at the middle of the instrument's range (`keyRangeOf`, KS1 a; IC normalizes at the middle of the instrument).
[[nodiscard]] ToneJob referenceProbe(const ParameterTable& table, const Values& values);

/// Since 0.16.0 (NT1 a): the same probe at the middle playable key (`middlePlayableKey`) — the same as
/// `referenceProbe(table, values)` as long as the core names no gaps.
[[nodiscard]] ToneJob referenceProbe(const CoreType& type, const Values& values);

/// The reference by the core's table (`referenceValue`, `referenceRounds`, `referenceProbe` at the middle playable
/// key). 0 and `errors` if the core is unknown or carries no reference.
[[nodiscard]] double normalizeByTable(const Factory& factory, std::string_view core, const Values& values, std::vector<std::string>* errors = nullptr);

}  // namespace lumi::core_models
