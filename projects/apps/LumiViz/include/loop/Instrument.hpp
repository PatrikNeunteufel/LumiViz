/**
 * @file Instrument.hpp
 * @brief Loop: computed instruments — a set of settings and a pitch
 *        become a tone (docs/audio/Loop_Konzept.md §4f, stage 9,
 *        decision I1 c)
 *
 * An instrument consists of one to four layers (stage 10c); each is
 * a set of settings for a sound generator:
 * oscillation (the function generator), envelope, filter, vibrato,
 * detune — plus the plucked string as a kind of its own. `renderTone` computes
 * from this a tone of a given duration **ahead** into a `Sound`; the
 * compute core plays it like the strike of a drum kit. So the compute core stays
 * without memory, although filter and string have one.
 *
 * The same call yields the same values: no randomness from outside (the
 * white noise of the string comes from a fixed sequence per pitch).
 *
 * No Qt widget, no audio engine.
 */
#pragma once

#include "loop/EffectBlocks.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Keyboard.hpp"

#include "InstrumentCore/HandPath.hpp"  // the limits of the Slide time (ZG3 b: the path of the hand lives in the core)
#include "InstrumentCore/ToneCore.hpp"  // core layer (34d): values, tone core
#include "loop/Info.hpp"  // InstrumentLookup (HT5 a); brings StringSets.hpp along

#include <QColor>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace lumi::loop
{

/// The oscillation of an instrument. The first four are a waveform cycle without
/// partials above half the sample rate; the string is a plucked string
/// (Karplus-Strong) that decays by itself. The sample is a recording,
/// played faster or slower per note (stage 11a). The white noise has
/// no pitch: a fixed sequence, the same for every note (stage 11d).
/// The shape is the movement of a pen around a drawn contour
/// (`shape/ToneShape.hpp`; stage 19c, docs/audio/Shape_Konzept.md §5).
enum class Oscillation : int
{
    Sine = 0,
    Triangle,
    Sawtooth,
    Square,
    String,
    Sample,
    WhiteNoise,
    Shape,
};

/// The method of a string (stage 23c; decisions Patrik S132: S-K1 a + b,
/// S-K2 b). *Classic* is the string up to stage 22, untouched (Damping);
/// *Extended KS* the extended Karplus-Strong after Jaffe and Smith with the
/// controls following the physics (S-K3 a). The Waveguide comes with stage 23d.
enum class StringModel : int
{
    Classic = 0,
    ExtendedKs = 1,
    /// Waveguide (stage 23d, S-K1 a): the string as two waves travelling in opposite directions
    /// between nut and bridge — it can be picked up at any position.
    Waveguide = 2,
    // Modal (Hammer + Modal, stage 31a to S174) is since stage 34d the core `hammerString` of a core layer
    // (`Layer::coreName`, InstrumentModels/hammer/HammerCore.hpp).
};

/// The type of a pickup (stage 23d, S-K5 a).
enum class PickupKind : int
{
    None = 0,     ///< None (acoustic): no pickup at this slot
    SingleCoil = 1, ///< one coil: senses at one position
    Humbucker = 2,  ///< two coils, `kHumbuckerDistanceMm` apart
    Piezo = 3,      ///< under the bridge: picks up the force at the bridge
};

/// Pickup select: which pickup sounds.
enum class PickupSelection : int
{
    Neck = 0,   ///< Neck
    Both = 1,  ///< Both
    Bridge = 2,   ///< Bridge
};

/// The distance between the two coils of a humbucker (S-U3 a; Zollner, *Physics
/// of the Electric Guitar* 5.4.4: Gibson humbucker 18 to 19 mm).
inline constexpr double kHumbuckerDistanceMm = 18.0;

/// How the type is written in a file: `none`, `singleCoil`, `humbucker`, `piezo`.
[[nodiscard]] inline QLatin1String pickupKindName(PickupKind kind)
{
    switch (kind)
    {
    case PickupKind::SingleCoil: return QLatin1String("singleCoil");
    case PickupKind::Humbucker: return QLatin1String("humbucker");
    case PickupKind::Piezo: return QLatin1String("piezo");
    case PickupKind::None: break;
    }
    return QLatin1String("none");
}
/// If the type is missing or unknown: none.
[[nodiscard]] inline PickupKind pickupKindFromName(const QString& name)
{
    if (name == QLatin1String("singleCoil")) return PickupKind::SingleCoil;
    if (name == QLatin1String("humbucker")) return PickupKind::Humbucker;
    if (name == QLatin1String("piezo")) return PickupKind::Piezo;
    return PickupKind::None;
}

/// Body: the body behind the bridge (stage 23c/23d; decisions S-K4 a,
/// S-K7 a, S-K8 a). Only bodies whose values are sourced
/// (docs/audio/Saiten_Konzept.md §6, §6b).
enum class BodyKind : int
{
    None = 0,  ///< None: the string alone
    /// Acoustic guitar (Parlor): the coupled model of top plate and air after
    /// Christensen and Vistisen with the values from D. P. Hess, "Frequency
    /// Response Evaluation of Acoustic Guitar Modifications", *Savart
    /// Journal* 1(3), 2013, Tab. 1 (a Loar LH-200).
    Parlor = 1,
    /// Classical guitar: the same model with eleven modes of top plate and back plate after
    /// H. Wright, *The Acoustics and Psychoacoustics of the Guitar*, Diss.
    /// Cardiff 1996, set TOP26 (p. 138–140, Tab. 7.1; decision S-K10 a).
    Classical = 2,
};

/// The impulse response of a body (for tests and images): what it radiates
/// when a single force impulse acts at the bridge — `frames` samples,
/// scaled to the largest magnitude 1. Empty = no body.
[[nodiscard]] std::vector<double> bodyImpulseResponse(BodyKind kind, int rate, int frames);

/// Cable: the capacitance of cable and load, in pF (stage 23d; Zollner,
/// *Physics of the Electric Guitar* 9.4: usually 300 to 600 pF).
inline constexpr double kCableMinPf = 100.0;
inline constexpr double kCableMaxPf = 2000.0;
inline constexpr double kCableDefaultPf = 500.0;

/// The resonance of a magnetic pickup with cable and load
/// (S-K5 a, S-K7 a): measured per type at a reference capacitance and
/// converted with the capacitance, f ∝ 1/√C (a resonant circuit of coil and
/// capacitance); the Q factor stays. Evidence in docs/audio/Saiten_Konzept.md §6b:
/// - Single coil: 3.5 kHz at 600 pF and 111 kOhm, resonance peak +4 dB, so
///   Q ≈ 1.58 after 20·lg Q (Zollner 5.5.4, fig. 5.5.9 — read off);
/// - Humbucker: ≈ 3 kHz at 450 pF and 333 kOhm (figure read off), Q = 1.83
///   (Zollner/Zwicker, "Factoring in the Q", GITEC 2019, p. 6 — verbatim).
struct Resonance
{
    double hz = 0.0;     ///< 0 = none (not a magnetic pickup)
    double qFactor = 0.0;
};
[[nodiscard]] Resonance pickupResonance(PickupKind kind, double cablePf);

/// A pickup in its slot (Neck or Bridge).
struct Pickup
{
    PickupKind kind = PickupKind::None;
    /// Position: this far from the bridge, in mm (does not count for Piezo).
    double mmFromBridge = 0.0;

    [[nodiscard]] bool operator==(const Pickup&) const = default;
};

/// The limits of the controls of the new string (stage 23c).
inline constexpr double kPluckPositionMin = 0.02;  ///< Pluck position: close to the bridge
inline constexpr double kPluckPositionMax = 0.5;   ///< the middle of the string
inline constexpr double kRingSecondsMin = 0.1;
inline constexpr double kRingSecondsMax = 30.0;

/// The limits of the shape layer (stage 19c): Harmonics and the amount by which
/// the envelope raises or lowers them.
inline constexpr double kShapeHarmonicsMax = 512.0;
inline constexpr double kShapeEnvelopeMax = 128.0;

/// Pitch sweep (stage 11d, decision N1): how far beside its pitch a note
/// may start, in semitones — above (it falls) or below
/// (it rises) — and how long the path may last.
inline constexpr double kPitchStartMin = -24.0;
inline constexpr double kPitchStartMax = 48.0;
inline constexpr double kPitchTimeMaxMs = 2000.0;

// --- the path of a layer's tone (stage 16a; decisions Patrik S117:
// K1 a a chain, K2 a the effect blocks, K4 a at most eight) ---------------
// Between what creates the tone (Source: oscillation, voices, sample,
// Pitch sweep, vibrato) and the volume of the layer (Level) stands a
// chain of effect blocks: Filter and Drive any number of times, Envelope exactly once.

/// Filter: follows the pitch. Kind and resonance since stage 11e (decision
/// H1 b, Patrik S116).
struct LayerFilter
{
    FilterKind kind = FilterKind::LowPass;
    double partial = 0.0;  ///< Cutoff: the limit as a multiple of the fundamental, 0…64; 0 = open
    double envelope = 0.0;   ///< Filter envelope: the envelope of the layer opens it by this many multiples more
    /// Resonance, 0…1: the emphasis at the cutoff; with the band-pass the width
    /// (more = narrower). A low-pass with 0 is the filter up to stage 11d,
    /// unchanged — above that it computes like high-pass and band-pass.
    double resonance = 0.0;

    [[nodiscard]] bool operator==(const LayerFilter&) const = default;
};

/// Drive: the distortion per tone (decision E1 a).
struct LayerDrive
{
    double value = 0.0;  ///< 0…1, 0 = off

    [[nodiscard]] bool operator==(const LayerDrive&) const = default;
};

/// Envelope: the position at which the envelope shapes the tone. Its values
/// (Attack, Decay, Sustain, Release) are on the layer — it exists exactly
/// once, and the Filter envelope of every filter follows it.
struct LayerEnvelope
{
    [[nodiscard]] bool operator==(const LayerEnvelope&) const = default;
};

using LayerEffectBlock = std::variant<LayerFilter, LayerDrive, LayerEnvelope>;

/// Sanitize a chain: exactly one Envelope (if missing, it goes to the end;
/// of several the first stays), at most `kEffectBlocksMax` — what stands behind
/// that is dropped, the Envelope never —, every value within its limits.
void sanitizeChain(std::vector<LayerEffectBlock>& series);

/// Slide time (stage 25c, S-L10 a): default and limits, ms per semitone.
/// *Pitch range* of a layer (stage 28c-1b, SK3 a): the default like the pitch wheel
/// of a keyboard, the limit the largest span of the Pitch lane.
inline constexpr double kPitchRangeDefault = 2.0;
inline constexpr double kPitchRangeMax = 24.0;
/// The rate of the Vibrato lane on a layer without a rate of its own (SK10 a: the most frequent
/// value of the bundled instruments, counted S140).
inline constexpr double kVibratoHzDefault = 5.5;
inline constexpr double kGlideMsDefault = 20.0;
inline constexpr double kGlideMsMin = core_models::kGlideMsMin;  // ZG3 b: from the core
inline constexpr double kGlideMsMax = core_models::kGlideMsMax;
/// Legato level (stage 25c, S-L11 a): dimensioned on the measurement case (eighths at 100 BPM,
/// Hammer-on and Pull-off over 1 to 3 semitones on A3): jump of +3 dB in the median —
/// 0.375 for Extended KS, 0.374 for Waveguide (test_LoopArticulationSound "25c: Legato").
inline constexpr double kLegatoLevelDefault = 0.38;

/// Since 36-9d: a further body of a section, with the values of the core that belong to it.
struct LayerBody
{
    QString bodyRef;             ///< like `Layer::bodyRef`
    core_models::Values values;  ///< only those per body (`core::CoreType::perBody`), with their fingerprints

    [[nodiscard]] bool operator==(const LayerBody&) const = default;
};
inline constexpr int kOtherBodiesMax = 7;

/// A layer of an instrument: a full set of settings for the
/// sound generator, plus what concerns only the layer (stage 10c; sketch
/// approved, Patrik S111). The layers of an instrument are added
/// when a tone is computed.
struct Layer
{
    QString name;                ///< as it appears in the list; empty = "Layer n"
    bool on = true;              ///< off = muted, but stays in the instrument
    int offsetSemitones = 0;    ///< -24…24: how far the layer lies beside the note
    double onsetMs = 0.0;      ///< 0…1000: how long after the onset it sets in (not an echo)
    /// In a legato (stage 25c-4, S-L12 a, S-L13 a): false = *Own note* — the layer plays every note of a
    /// chain (Hammer-on, Pull-off, Slide) as a tone of its own, a bend does not
    /// bend it; true = *Follow string* — it follows the contour of the string as one tone, with
    /// jumps, glides and bends. An *Extended KS* or *Waveguide* string always
    /// follows (`layerFollowsString`).
    bool followsString = false;

    /// The path of the tone between Source and Level, from front to back. A
    /// new layer has only the Envelope; a file up to version 6 reads
    /// as Filter, Drive, Envelope — that was the fixed computation until then.
    std::vector<LayerEffectBlock> series = {LayerEnvelope{}};

    Oscillation oscillation = Oscillation::Sine;
    /// Sine only: the shares of the 2nd, 3rd, … partial (the fundamental counts 1).
    std::vector<double> overtones;
    int voices = 1;               ///< 1…3 identical oscillations on top of each other
    double detuneCent = 0.0;  ///< how far the outer voices lie beside the tone

    // --- envelope ---
    double attackMs = 5.0;    ///< until full volume
    double decayMs = 200.0;   ///< after that down to `hold`
    double hold = 0.7;       ///< 0…1, as long as the note lasts
    double releaseMs = 150.0; ///< after the end of the note

    // --- Vibrato ---
    double vibratoHz = 0.0;
    double vibratoCent = 0.0;
    double vibratoOnsetMs = 0.0;  ///< how long it takes to grow
    /// *Pitch range* (stage 28c-1b, SK3 a): how far the layer follows the Pitch lane, in
    /// semitones up and down (0 … `kPitchRangeMax`); whatever goes beyond that
    /// is clamped when computing. In the file `pitchRange` (since version 14, always).
    double pitchRangeHt = kPitchRangeDefault;

    double stringDamping = 0.996;  ///< *Classic* string only: 0.9…0.9999, larger sounds longer

    // --- string only, method and controls following the physics (stage 23c, S-K3 a) ---
    /// Model: a file up to version 9 (and without the field) is *Classic*.
    StringModel stringModel = StringModel::Classic;
    /// Pluck position: where the string is plucked, as a share of the string from the bridge
    /// (`kPluckPositionMin` … `kPluckPositionMax`). At 1/n the n-th partial is missing.
    double pluckPosition = 0.13;
    /// Pluck: the shape of the stroke, 0 (soft, finger) … 1 (hard, plectrum).
    double pluckHardness = 0.65;
    /// Ring time: the time until the fundamental has fallen by 60 dB, in seconds
    /// — the same for every pitch (`kRingSecondsMin` … `kRingSecondsMax`).
    double ringSeconds = 3.2;
    /// High damping, 0 … 1: how much faster the highs decay.
    double highDamping = 0.3;
    /// Stiffness, 0 … 1: how stiff the string is — the overtones lie higher
    /// than a multiple of the fundamental.
    double stiffness = 0.1;
    /// String variation, 0 … 1: how strongly the strings of the instrument
    /// differ — a lower string is thicker: darker and stiffer.
    /// 0 = all the same; without strings on the instrument it has no effect.
    double stringVariation = 0.5;
    // --- Waveguide only: the pickups (stage 23d, S-K5 a, S-U3 a) ---
    /// Neck and Bridge; both *None* = the tone is picked up at the bridge, like
    /// an acoustic string. Defaults: the placements from Zollner 2.8.2 (16 cm and
    /// 4 cm from the bridge).
    Pickup pickupNeck{PickupKind::None, 160.0};
    Pickup pickupBridge{PickupKind::None, 40.0};
    PickupSelection pickupSelection = PickupSelection::Both;
    /// Cable, in pF (`kCableMinPf` … `kCableMaxPf`): for both pickups;
    /// it determines the resonance of the magnetic ones (`pickupResonance`).
    double cablePf = kCableDefaultPf;
    // --- Extended KS and Waveguide: the body (S-K3 a, S-K8 a) ---
    /// Body: acts on the tone picked up at the bridge — without a
    /// pickup, and with Extended KS always; a pickup picks up the string
    /// itself, before the body.
    BodyKind body = BodyKind::None;
    /// Body amount, 0 … 1: how much of the tone comes through the body, the rest
    /// is the string alone.
    double bodyAmount = 0.6;
    double loudness = 1.0;              ///< the volume of the layer
    /// Pan, -1 (left) … 1 (right); 0 = center (stage 18, decision Z3 a).
    /// The same law as on lane and pattern (compute core): left
    /// `min(1, 1 - pan)`, right `min(1, 1 + pan)` — in the center both
    /// sides are full, towards one side the other becomes softer. Nothing is
    /// mixed: each side is taken with its factor.
    double pan = 0.0;

    // --- sample only (stage 11a; sketch approved, Patrik S115) ---
    /// The recording: an own sample (`user:<name>`, Sample.hpp) or the
    /// path of a sound file; empty = none, the layer is silent.
    QString sample;
    int rootNote = 60;              ///< Root note: the recording is this tone (0…127)
    double fineCent = 0.0;          ///< Fine tune, -100…100: how far the recording lies above the fundamental
    double sampleStartMs = 0.0;     ///< Sample start: from here in the recording
    bool loop = false;          ///< Sustain loop: a piece repeats as long as the note lasts
    double loopFromMs = 0.0;     ///< Loop from, in the recording
    double loopToMs = 0.0;     ///< Loop to; not larger than from = no loop

    // --- Pitch sweep (stage 11d; decisions N1 and N2, Patrik S116) ---
    // For sine, triangle, sawtooth, square and sample; string and white noise do not have it.
    /// How many semitones beside its pitch every note starts: greater than
    /// zero above (it falls to the tone), less below (it rises);
    /// 0 = off. `kPitchStartMin` … `kPitchStartMax`.
    double pitchStartHt = 0.0;
    /// After this time the pitch has arrived (to within a twentieth
    /// of the path, like Decay); 0 = no path, the note starts on its tone.
    double pitchTimeMs = 100.0;

    // --- shape only (stage 19c; decisions Z2 a, Z4 a, G1 a, T1 a, T2 a) ---
    // Voices, detune, vibrato and Pitch sweep apply as with sine and sawtooth.
    /// The shape: a bundled one by name (`heart`), an own one
    /// (`user:<name>`) or the path of a `.lvcontour`; empty or not
    /// found = the layer is silent.
    QString shape;
    /// Contour: the id of a contour of the file — or 0 = all checked ones,
    /// one after another in one round trip (All, one path).
    int shapeContour = 0;
    /// Harmonics, 1 … `kShapeHarmonicsMax`, continuous: how many partials
    /// draw the shape. A high note gets fewer by itself.
    double harmonics = 24.0;
    /// Harmonics envelope, −`kShapeEnvelopeMax` … `kShapeEnvelopeMax`: by how many
    /// partials the envelope of the layer raises (or lowers) Harmonics.
    double harmonicsEnvelope = 0.0;
    /// Angle, 0 … 360 degrees: rotates the shape before the tone is taken from it
    /// (0 = the x movement of the pen, 90 = the y movement).
    double angleDegrees = 0.0;
    double shapeStartPercent = 0.0;  ///< Start, 0 … 100: every note starts here in the round trip
    /// Stereo XY: on the left the x movement of the (rotated) shape, on the right its
    /// y movement; otherwise the x movement on both sides.
    bool stereoXY = false;
    bool backward = false;  ///< Reverse: the pen travels the other way round

    /// The own color of the layer (`#rrggbb`, F1 a, stage 20d); empty = the
    /// derived one (`layerColor`).
    QString color;

    // --- Extended KS and Waveguide string only: Playing (stage 24a, S-W6 a) ---
    // Per articulation a deviation of the existing quantities, each control
    // exactly one. Defaults derived since stage 24c (evidence in
    // docs/audio/Saiten_Konzept.md §5o).
    /// Up level, 0 … 1: how loud the hand strikes upwards compared with downwards
    /// (the sign of the stroke is always inverted for it). Default 1: there is no evidence for a
    /// level difference per string; that Up hits fewer strings
    /// is the work of the chord, not of the level.
    double upstrokeLevel = 1.0;
    /// Mute, 0 … 1: how strongly the heel of the hand damps at the bridge with *Palm mute* — a
    /// point damper 40 mm in front of the bridge with rho = Mute² (default 0.6: with Ring time
    /// 3.2 s A3 sounds for about 0.86 s).
    double handDamping = 0.6;
    /// Tap level, 0 … 1: how loud a tone is with *Tapping* (struck at the fret,
    /// soft). Default 0.75: derived, not measured.
    double tappingLevel = 0.75;
    /// Touch, 0 … 1: how firmly the finger rests on the node with *Harmonic* — the
    /// resistance rho = R/Z0 (Pakarinen 2005); 0.3: the partials without a node there
    /// fall by about 5 dB per round trip.
    double nodePressure = 0.3;
    /// Slide time, ms per semitone (stage 25c, S-L10 a): how long a *Slide* glides
    /// per semitone of travel — 20 ms measured in context (IDMT-SMT-Guitar, licks).
    double glideMsPerSemitone = kGlideMsDefault;
    /// Legato level, 0 … 1 (stage 25c, S-L11 a): how firmly the finger strikes with Hammer-on
    /// or plucks with Pull-off. Default: in the measurement case (eighths, 1 to 3
    /// semitones) a jump of +3 dB above the decayed level — a
    /// lower limit from a compressed recording (Saiten_Konzept S-L11 a).
    double legatoLevel = kLegatoLevelDefault;

    // --- a core layer only (stage 34d, IK2-3 a, IK2-4 a, FU1 a) ---
    /// The core of the InstrumentCore library (`core`, a name from `core::cores()`); empty = not a core layer.
    /// A core layer computes its tone entirely in the core — oscillation, Envelope and the string fields do not
    /// apply to it.
    QString coreName;
    /// The values of the core according to its table (`coreParams`), sanitized (`sanitizeLayer`).
    core_models::Values coreValues;
    /// The body with which the app convolves the tone (FU1 a, `body`): `lib:<name>` =
    /// `asset/loop/instrument_bodies/<name>.lvinstbody`; empty = without. If the file is missing, the tone sounds
    /// without a body and the tone job reports "Body not found".
    QString bodyRef;
    /// Since 36-9d (BO39 a, BO40 a): the further bodies of a section — its players take `bodyRef` and these in turn. Only for
    /// a core that has values per body (`core::CoreType::perBody`); at most `kOtherBodiesMax`.
    std::vector<LayerBody> otherBodies;

    [[nodiscard]] bool operator==(const Layer&) const = default;

    // --- the first filter and the first drive ---------------------------
    // Shortcuts for whoever builds a chain by hand or inspects one (tests):
    // the first filter and the first drive, in the old order Filter, Drive,
    // Envelope. Creator and sound generator have worked with the whole
    // chain since stage 16.

    /// The first filter of the chain — or the default (open) if there is none.
    [[nodiscard]] LayerFilter filter() const;
    /// The first drive of the chain — or the default (off).
    [[nodiscard]] LayerDrive drive() const;
    /// The first filter for changing; if missing, it is added at the front.
    LayerFilter& fetchFilter();
    /// The first drive for changing; if missing, it goes in front of the Envelope.
    LayerDrive& fetchDrive();
};

/// Since 36-9d: the bodies of a layer, `Layer::bodyRef` first; without a body empty.
[[nodiscard]] std::vector<QString> bodiesOf(const Layer& layer);
/// The complete values of the core at body `body` (0 = `Layer::bodyRef`, n > 0 `otherBodies[n − 1]`).
[[nodiscard]] core_models::Values valuesAtBody(const Layer& layer, std::size_t body);
/// How many players the layer has (`core::CoreType::playersFrom`), otherwise 1.
[[nodiscard]] int playersOf(const Layer& layer);
/// How long before the beat its tones begin at most, s (`core::CoreType::leadFrom`), otherwise 0.
[[nodiscard]] double leadSecondsOf(const Layer& layer);

/// Is the layer a core layer (stage 34d) — does a core of the library compute its tone?
[[nodiscard]] inline bool isCoreLayer(const Layer& layer)
{
    return !layer.coreName.isEmpty();
}
/// Is the layer a string that knows the articulations (*Extended KS*, *Waveguide*)?
/// A core layer is not (the grand piano is a key, not a fretted string, HA2 a).
[[nodiscard]] inline bool isStringLayer(const Layer& layer)
{
    return !isCoreLayer(layer) && layer.oscillation == Oscillation::String &&
           (layer.stringModel == StringModel::ExtendedKs || layer.stringModel == StringModel::Waveguide);
}
/// Clamp a layer to its limits as far as string and core are concerned: the method of the string among the known ones; on
/// a core layer the values according to the table (`core::sanitizeValues`) and the body without whitespace. What
/// `sanitizeValues` reports is then in `errorText` (if given); an unknown core reports "unknown core".
void sanitizeLayer(Layer& layer, std::vector<std::string>* errorText = nullptr);
/// Since 34k-8e (ZG2 a): does the core layer play a string set — its core computes chains (`core::ComputePath::Chain`) and
/// names a set from its values (`stringSetFrom`; guitar, lute, oud, not harp and harpsichord)? Then it is the
/// string of the instrument: it follows it in chain and bend and gets the whole chain as one job.
[[nodiscard]] bool corePlaysStrings(const Layer& layer);
/// Since 36-8e: the strings of a core layer whose core bows them (`core::CoreType::bowedStringsFrom`); empty for any
/// other layer. They have no frets and are not in `Instrument::strings`.
[[nodiscard]] std::vector<core_models::BowedStringRange> bowedStringsOf(const Layer& layer);
/// Does the core of the layer read this lane (`core::CoreInfo::lanes`, for example `core::lane::kVibrato`)? Any other
/// layer: no.
[[nodiscard]] bool coreReadsLane(const Layer& layer, std::string_view lane);
/// Does the layer follow the string in a chain and with a bend (S-L12 a)? The string itself
/// always, since 34k-8e also a core that plays the strings (`corePlaysStrings`); any other according to *In a legato*.
[[nodiscard]] inline bool layerFollowsString(const Layer& layer)
{
    return isStringLayer(layer) || layer.followsString || corePlaysStrings(layer);
}
/// Does a pickup pick up the string (*Waveguide* only)? Then Expression acts on it
/// (stage 28c-2b, SF6 a, SK12 a).
[[nodiscard]] inline bool hasPickup(const Layer& layer)
{
    return layer.oscillation == Oscillation::String && layer.stringModel == StringModel::Waveguide &&
           (layer.pickupNeck.kind != PickupKind::None || layer.pickupBridge.kind != PickupKind::None);
}

/// *Tap level* applies at this frequency of the vibrating string, like *Ring time*
/// (S-W18 a, Patrik S136).
inline constexpr double kTappingReferenceHz = 220.0;
/// A lower tapped tone gets louder than *Tap level* by this much at most
/// (set by Claude, S-W18 a: +3.5 dB; without a limit E1 would be at 1.7).
inline constexpr double kTappingFactorMax = 1.5;
/// The factor on a tapped tone (S-W18 a): Tap level · √(220 Hz / f1), f1
/// the frequency of the vibrating string — the energy of the tap falls with 1/f1
/// (derivation docs/audio/Saiten_Konzept.md §5o), at most `kTappingFactorMax`.
[[nodiscard]] double tappingFactor(double tapLevel, double stringHz);

/// The maximum number of layers an instrument carries: each is computed separately
/// per tone. Four up to stage 17; eight since stage 18 (decision
/// Patrik S120, measured beforehand: the compute time grows linearly with the number,
/// test_LoopEffectBlocks.cpp "Loop instrument measurement") — with version 8 of the
/// file, because an older program silently shortened a longer list.
inline constexpr int kLayersMax = 8;

/// A kind of instrument: this is how the "Instruments" window is organized
/// (stage 14, decision P1 a; sketch approved, Patrik S114).
struct InstrumentKind
{
    const char* key;  ///< is in the file (`category`)
    const char* title;       ///< as shown in the program
};

/// The nine kinds in the order of the window (since S115 with "Drums",
/// decision K3 a); the last one is "Unusual".
[[nodiscard]] const std::vector<InstrumentKind>& instrumentKinds();
/// The key of a kind — or `unusual` if `art` does not exist (also empty).
[[nodiscard]] QString validKind(const QString& kind);
/// The title of a kind ("Pads and strings").
[[nodiscard]] QString kindTitle(const QString& kind);

struct Instrument
{
    /// How a pattern names it: the name of a bundled instrument
    /// (`piano` — the file `asset/loop/instruments/piano.lvinst`), an
    /// own one from the user folder (`user:mein_bass`, decision P2 a) or
    /// the path of a `.lvinst` file in any other location. Not in the file.
    QString name;
    QString title;      ///< as shown in the program
    /// The volume of the whole instrument, 0 … `kInstrumentLoudnessMax` (since
    /// version 13, stage 27c, decision LL6 a: also above 1, up to +24 dB). The
    /// bundled ones thereby sit at the reference (`kInstrumentReferenceLufs`, Level.hpp).
    double loudness = 1.0;
    /// At least one, at most `kLayersMax`.
    std::vector<Layer> layers = {Layer{}};
    // --- since version 3 (decision F3 b): for the "Instruments" window
    /// The kind (`keys`, `bass`, …). Empty or unknown counts as `unusual` —
    /// the file keeps what it said.
    QString kind;
    /// Where it belongs ("Funk", "Disco"); empty = only under "All".
    QStringList genres;
    QString description;  ///< one sentence
    /// The strings (since version 10, stage 23a, decision S-M1 a): tuning,
    /// Capo and the default of the rule for new patterns. Without strings
    /// (`isStringInstrument()` = false) the instrument is as up to stage 22.
    /// The layers remain the sound.
    StringSet strings;
    /// Keyboard (since version 16, stage 31a, HA2 a, HA4 a): key range and pedals of a keyboard — beside the strings, which
    /// remain for the fretted ones; the dampers have been in the table of the core since version 21 (FU2 a).
    /// Empty = no keyboard (as up to stage 30).
    std::optional<Keyboard> keyboard;

    [[nodiscard]] bool operator==(const Instrument&) const = default;
};

/// Does the instrument carry an enabled core layer whose core puts the velocity level into the name
/// (`core::CoreInfo::velocityLevelInName`; up to 34d "has a hammer string")? Then its tones carry the level of the
/// velocity in the name (`:a<velocityLevel>`, HK2 a).
[[nodiscard]] bool velocityLevelInName(const Instrument& instrument);

/// Since 34k-8e (ZG2 a): the string set played by the core of a core layer — of the first layer (enabled or
/// disabled, so that the planning stays when muting) whose core supports a string set
/// (`core::CoreInfo::stringSet`) and names it from its values (`stringSetFrom`). Empty = none: the strings are
/// then in the file (string layer), or the instrument has none.
[[nodiscard]] core_models::CoreStringSet coreStringSet(const Instrument& instrument);
/// Since 34m-9 (NT1 a, concept §6a "Nicht spielbare Tasten"): the keys on which the instrument sounds if every
/// enabled layer is a core layer and at least one core names its keys (`core::playableKeys`) — the
/// union over the layers, shifted by the offset of the layer (the note the layer plays on the key of the
/// core); the natural tone of the first layer that names it. Empty = no restriction (another layer sounds everywhere,
/// or no core names keys).
[[nodiscard]] std::vector<core_models::PlayableKey> corePlayableKeys(const Instrument& instrument);
/// Does the note sound on the instrument (`corePlayableKeys` empty or the note in it)?
[[nodiscard]] bool keyIsSounding(const std::vector<core_models::PlayableKey>& keys, int note);
/// Does the instrument carry a string set from its core (`coreStringSet`)?
[[nodiscard]] bool stringsFromCore(const Instrument& instrument);
/// Since 34k-8e (ZG2 a): applies open strings, scale length, fretless and the fret limit from the core, the arm is 0;
/// Capo, string choice and Strum stay. Without a string set from the core the strings stay, only the fret limit is dropped
/// (since 34k-8f; `frets` 0); a bowed instrument has none (36-8e). Loading calls it (`loadInstrument`), the Creator at every change; whoever builds an
/// instrument in the program calls it themselves.
void adoptCoreStrings(Instrument& instrument);
/// Since 36-8e: the bow of the instrument for the planning: the first enabled layer that bows.
[[nodiscard]] std::optional<BowInfo> bowOf(const Instrument& instrument);
/// … whether there is one (cheaper).
[[nodiscard]] bool isBowed(const Instrument& instrument);
/// The job of a core layer whose core computes the body at the bridge (`core::CoreInfo::bridgeInJob`), from the
/// spec of the tone (34k-7e; since 34k-8e with articulation and chain, ZG1 a, ZG3 b). `tone` is the note of the layer
/// (with its offset; string and fret only for the note itself), `end` the end of the note and `onset` the onset of the
/// layer in frames at `rate`; the job counts in frames at `coreRate`. If the core plays the strings
/// (`corePlaysStrings`), the note carries direction, Palm mute, Tapping and partial (the fret of a flageolet counts the
/// fretted position), every change of the contour a slurred note (Legato or Slide) on the same string, and bend
/// (quarter tone = 50 cents) and vibrato go along as lanes if the core reads them. If the core bows its strings
/// (`bowedStringsOf`, 36-8e), the note carries string, stroke and way of bowing, every change a slurred note with its
/// velocity level, and all contours go along as lanes (`appendContours`). Without a spec a note like
/// `core::singleNote`.
[[nodiscard]] core_models::ToneJob jobAtBridge(const Instrument& instrument, const Layer& layer, int tone, double hz, const ToneSpec* spec,
                                             std::int64_t end, std::int64_t onset, int rate, int coreRate);

/// The core of a core layer, prepared for its values — computed once per core and values and remembered (IK2-3 a:
/// under the fingerprint of the values). `nullptr` for any other layer or an unknown core.
[[nodiscard]] std::shared_ptr<const core_models::ToneCore> toneCoreFor(const Layer& layer);

/// Is the layer a core layer whose core excites continuously (`core::CoreInfo::continuousExcitation`, 34j-7, ZV3 a)?
/// Then the expression is the strength of the excitation: it goes into the job as a lane together with Pitch and
/// Vibrato and does not act as a level behind the tone.
[[nodiscard]] bool continuousExcitation(const Layer& layer);
/// 34m-10h-3 (BH1 a): does the core of the layer play slurred blown notes as one tone — compute path chain, sustained
/// excitation and blown articulation (today `lipReed`)? Its links are in `ToneSpec::contour`.
[[nodiscard]] bool slursBlown(const Layer& layer);
/// 36-8e: … or slurred bowed ones (`bowedStringsOf`)?
[[nodiscard]] bool slursNotes(const Layer& layer);
/// Expression (pattern times clip), Pitch and Vibrato of a tone as lanes of the core, in frames from the onset of the layer
/// (34j-7): a single expression with its points, both together as a product at the points of both and every
/// millisecond in between; at a jump the value before it one frame earlier. Vibrato before the first point of the lane
/// (`kVibratoOfLayer`) becomes `layerVibrato` cents (SV1 a).
void appendContours(const ToneSpec& tone, int rate, std::int64_t onset, core_models::ToneJob& job,
                       double layerVibrato = 0.0);
/// S306 (HP7-3 a): the contour of the damper of a tone (`ToneSpec::switchContour` with the name `damperLane`) as a lane
/// of the core, in frames from the onset of the layer; without it (or with an empty name) the job stays as it is.
void appendDamper(const ToneSpec& tone, const std::string& damperLane, int rate, std::int64_t onset, core_models::ToneJob& job);
/// The Vibrato contour of a tone with the depth of the layer where the lane had no point yet
/// (`TonePoint::cent` < 0, `kVibratoOfLayer`; SV1 a).
[[nodiscard]] std::vector<TonePoint> vibratoWithLayer(const std::vector<TonePoint>& vibrato, double layerCent);

// --- the `.lvinst` file (decisions Patrik S110, I2 b and I3 a; S111, F1 a) --
// An instrument is a file, stored like the sounds of the kit: the
// bundled ones under `asset/loop/instruments`, own ones anywhere. The program
// itself no longer contains any instrument.
//
// Version 2 carries the layers as the list `layers`; version 1 is flat and
// is read as an instrument with one layer. Version 3 (S114, decision
// F3 b) adds `category`, `genres` and `description`; all three
// may be missing. Version 4 (S115, stage 11a) knows the oscillation `sample`
// with `sample`, `rootNote`, `fineTune`, `sampleStart`, `sustainLoop`,
// `loopFrom`, `loopTo` — a version of its own, because an older program would otherwise
// silently play such a layer as a sine. Version 5 (S116, stage 11d)
// knows the oscillation `noise` and on every layer `pitchStart` (semitones)
// and `pitchTime` (ms) — a version of its own for the same reason: an older
// program played white noise as a sine and a falling tone straight.
// Version 6 (S116, stage 11e) knows on every layer `filterType` (`lowpass`,
// `highpass`, `bandpass`) and `filterResonance` — an older program
// played a high-pass as a low-pass. Version 7 (S118, stage 16a) carries on
// every layer the chain `path` — entries with `type`: `filter` (with
// `filterType`, `cutoff`, `envelope`, `resonance`), `drive` (with `amount`),
// `envelope` — instead of the flat fields `drive`, `filterCutoff`,
// `filterEnvelope`, `filterType`, `filterResonance`; Attack, Decay, Sustain
// and Release stay on the layer. A file up to version 6 reads as
// Filter, Drive, Envelope; a filter with Cutoff 0 and a Drive with 0 do not
// become an effect block (K2 a). Version 8 (S120, stage 18) knows on every
// layer `pan` (-1 … 1) and up to eight layers instead of four — a version of
// its own, because an older program would otherwise silently play a layer in the
// center and drop the fifth to eighth. In an older file
// `pan` is missing: the layer is in the center. Version 9 (S121, stage 19c)
// knows the oscillation `shape` with `shape` (the shape), `shapeContour`,
// `shapeHarmonics`, `shapeHarmonicsEnvelope`, `shapeAngle`, `shapeStart`,
// `shapeStereoXY`, `shapeReverse` — a version of its own, because an older
// program would otherwise silently play such a layer as a sine. (`harmonics`
// alone has been the list of the sine's overtones since version 1.) Since stage 20d
// (S122, decision V1 a) a layer can carry `color`, its own color —
// without a new version: an older program skips the field and shows the
// derived color; the sound does not change. Version 10 (S132, stage 23a,
// decision S-M1 a) knows on the instrument the block `strings` with `open` (the
// tones of the open strings as MIDI numbers), `capo` and `stringChoice`
// (`perChord`, `followHand`); an instrument without strings does not carry it.
// A version of its own, because an older program would silently ignore the strings.
// In the same version (stage 23c, not yet released) a string
// with `stringModel` `extendedKS` also carries `pluckPosition`, `pluck`, `ringTime`,
// `highDamping`, `stiffness`, `stringVariation`; without `stringModel` it is
// *Classic* and carries only `damping` as before. Version 11 (S134, stage 24a,
// decisions S-W2 a, S-W6 a) knows under `strings` the block `strum` (`spread`,
// `hand`, `pattern` — the default for new patterns, always, S-W11 a) and on an *Extended KS* or *Waveguide* string the
// block `playing` with `upLevel`, `mute`, `tapLevel`, `touch`. A version of
// its own, because an older program would silently ignore the articulations.
// Version 12 (S136, stage 25c, decisions S-L9 a to S-L11 a) knows under
// `strings` the field `fretless` (always) and in `playing` also `slideTime` (ms per
// semitone) and `legatoLevel` — an older program would let a fretless slide
// glide in steps. In the same version (stage 25c-4, S-L12 a, not yet
// released) every layer except an *Extended KS* or
// *Waveguide* string carries `inALegato` (`ownNote`, `followString`; always).
// Version 13 (S139, stage 27c, decision LL6 a): `level` of the whole instrument
// may exceed 1, up to `kInstrumentLoudnessMax` (+24 dB) — an older program
// would cut it to 1 and play the instrument too softly.
// Version 14 (S140, stage 28c-1b, decision SK3 a): every layer carries `pitchRange`
// (semitones, always) — an older program did not follow the Pitch lane and does not know
// the field.
// Version 15 (S140, stage 28c-2a, decision SK11 a): `strings` carries the tremolo arm
// `tremoloDown` and `tremoloUp` (semitones, always) — an older program would not know the
// arm.
// Version 16 (S146, stage 31a, decisions HA1 a to HA4 a, HK1 a): a string carries
// `excitation` (`pluck`, `hammer`; on every string except Classic, always); the
// hammer string has `stringModel` `modal` and the block `hammerString` with, per quantity,
// a curve over the keyboard (`points`, `overrides`) and `soundboard`; on the
// instrument the block `keyboard` (`range`, `undampedFrom`, `pedals`) if it has a
// keyboard. An older program silently played a hammer string as Classic.
// Version 17 (S150, stage 31c-7, decision SB1 a): `soundboard` carries only `body` — the
// reference to a body (`lib:<name>`, always, empty = without a soundboard); `amount` is dropped
// (skipped in version 16 — it never had an effect). An older program played the tone without a soundboard.
// Version 18 (S153, stage 31d-7, decisions P2 a, P3 a, P3-1 a, P7 a): `hammerString` carries the second
// plane of oscillation — `polarizationAngle` (γ, degrees), `polarizationDetune` (δ, cents), `horizontalRatio`
// (h, σ_H/σ_V), one curve each, always written; an older file gets the default for them like for every
// missing curve. An older program computed every string in one plane.
// Version 19 (S154, stage 31d-7 B, decisions US2 a, US4 a): `hammerString` carries the impulse per string —
// `strikeUnevennessSoft` and `strikeUnevennessLoud` (u, 0 … 1, at velocity levels −16 and −4), one curve each,
// always written; an older file gets the default for them. An older program struck all
// strings of a course equally.
// Version 20 (S159, HU3-1 c): `hammerString` carries the hysteresis of the felt after Stulov — `hammerHysteresis`
// (ε, 0 … 0.999) and `hammerRelaxation` (τ in µs), one curve each, always written; an older file gets
// the default for them (Stulov eq. 9). An older program computed the hammer as a spring F = Q0·u^p.
// Version 21 (S175, stage 34d, IK2-4 a, FU1 a, FU2 a): a core layer carries `core` (name of the core, for example
// `hammerString`), `coreParams` (the values according to its table, `loop/CoreFile.hpp`; curves with `evidence` and
// `source`, all values always) and `body` (the body, `lib:<name>`, empty = without; always). `excitation` now exists only
// as `pluck`, `stringModel` `modal` and the block `hammerString` are dropped and are **no longer read** — a
// layer of version 16–20 with `hammerString` reads as a *Classic* string (no legacy handling, `grand_piano`
// has been rewritten). `keyboard` carries `range`, `pedals` and `bassSustainBelow`; `undampedFrom` is in the table
// (skipped in the block). An older program would not know any core.
// Version 22 (S177, stage 34f-1, WZ1 a): every curve in `coreParams` carries `sources` — the keys of its sources in the
// register `asset/loop/instrument_quellen.json`, always written (also empty); the guard of the sources checks them.
// An older program skips them.
// Version 23 (S180, QM1 a): a core layer carries beside `coreParams` the block `coreSources` — per value without a curve
// (number, integer, switch, choice, list as a whole) the keys of its sources, always written (also empty);
// an older file gets the sources of the table. An older program skips them.
// Version 24 (S181, KL4 a): the block `keyboard` no longer carries a key range `range` — the table of the core carries it
// (`noteMin`/`noteMax`, also on the grand piano); a `range` in an older file is skipped, a core file of the
// grand piano up to version 23 lacks the two values (unreadable, IK2-11 a: no silent fallback).
// Version 25 (S303, GR2 a): the block `keyboard` carries `noises` (`none`, `grand`) — the mechanical noises
// (`loop/Noises.hpp`), always written; an older file lacks them (none). An older program played without.
// Version 26 (S322, 36-9d, BO40 a): a layer whose core has values per body (the bowed string) carries `otherBodies` — per
// further body of a section `body` and `coreParams` with the values tuned with it, always written (also empty); an older file
// has none. An older program does not know the values of the group *Section*, it cannot read such a file.
// Version 26 is written.

/// The version this program writes; it does not read a higher one.
inline constexpr int kInstrumentFormatVersion = 26;

/// The maximum volume of a whole instrument: +24 dB (LL6 a, like the
/// fader per channel and the gain in the Composer).
inline constexpr double kInstrumentLoudnessMax = 15.848931924611133;

/// The instrument as JSON (without `name` — that is how the pattern names it).
[[nodiscard]] QJsonObject asJson(const Instrument& instrument);
/// Reads an instrument, values within their limits. false = not an instrument
/// (wrong format) or a version this program does not know — then
/// `tooNew` is set; `instrument` stays as it was. `name` stays.
bool fromJson(const QJsonObject& root, Instrument& instrument, bool* tooNew = nullptr);
bool saveInstrument(const Instrument& instrument, const QString& filePath);
/// Reads the file; `name` becomes the path. Without a title in the file its name applies.
bool loadInstrument(const QString& filePath, Instrument& instrument, bool* tooNew = nullptr);

/// The folder of the bundled instruments: `asset/loop/instruments`, next to
/// the kit (`kitFolder`). Empty = not found.
[[nodiscard]] QString instrumentFolder();
/// Since 36-10d: instruments that exist only on this computer, because the licence of their data is not settled (the
/// *Double bass* and the *Double bass section*, BO16 a): `asset/loop/local/instruments`, their bodies beside them in
/// `instrument_bodies`. Neither in the repo nor beside the exe (a test guards both), so only a program inside the project
/// folder finds them. Empty = not there.
[[nodiscard]] QString localFolder();
/// Do `instruments()` and `soundboardFile` look there as well? Off by default, so that the tests see what the repo holds;
/// the program switches it on at its start, before the first call of `instruments()`. For a tool:
/// `LUMIVIZ_LOCAL_INSTRUMENTS=1`.
void setLocalInstruments(bool on);
[[nodiscard]] bool localInstruments();
/// Is this one of them?
[[nodiscard]] bool isLocalInstrument(const QString& name);
/// The bundled instruments — what lies in the folder as `.lvinst`, sorted by
/// title; `name` is the file name without extension. Read once and
/// remembered. Empty = the folder is not there. With `localInstruments()` also those of `localFolder()`.
[[nodiscard]] const std::vector<Instrument>& instruments();
/// Does the instrument carry this control lane (stage 28d; SF6 a, SF7 a, sketch §1a)? The
/// instrument editor shows only those. Without strings every layer carries all five. With
/// strings (as the planning computes, stages 28b, 28c-2): the pedals hold only layers
/// with *Own note*; Expression acts on every layer except a string without a pickup;
/// Vibrato on every layer (on the string the finger); Pitch on every layer except the
/// string, on that only with a tremolo arm. Without an enabled layer, none.
[[nodiscard]] bool carriesLane(const Instrument& instrument, ControlLane lane);
/// How far the Pitch lane acts on this instrument, in semitones to both sides:
/// the largest *Pitch range* of the layers without a string, with a tremolo arm its larger
/// limit (SK3 a, SK11 a). The lane shows this range; 0 = it has no effect.
[[nodiscard]] double instrumentPitchRangeHt(const Instrument& instrument);

/// The bundled instrument with this name; nullptr = none.
[[nodiscard]] const Instrument* findInstrument(const QString& name);
/// The instrument a pattern names: a bundled one by name, an
/// own one as `user:<name>` or a file by its path (`isInstrumentFile`).
/// false = not found or not readable; `tooNew` = the file has a
/// version this program does not know.
bool fetchInstrument(const QString& soundRef, Instrument& instrument, bool* tooNew = nullptr);

// --- own instruments in the user folder (decision P2 a, Patrik S114) -----
// An own instrument lies as `<name>.lvinst` in the user folder of the app
// under `instruments`, and a pattern names it as `user:<name>`. This is a
// separate space: an own `piano` does not displace the bundled one, a
// loop keeps sounding the way it was saved. A file in any other location
// is in the pattern by its path as before.

inline constexpr const char* kOwnPrefix = "user:";

/// Does `soundRef` name an own instrument (`user:<name>`)?
[[nodiscard]] bool isOwnInstrument(const QString& soundRef);
/// Title and description as shown: a bundled instrument in the language of the interface,
/// the user's own one as it was written.
[[nodiscard]] QString shownTitle(const Instrument& instrument);
[[nodiscard]] QString shownDescription(const Instrument& instrument);
/// The folder of the own instruments (is not created); empty = Qt names
/// no user folder.
[[nodiscard]] QString ownInstrumentFolder();
/// For tests only: a different folder; empty = the real one again.
void setOwnInstrumentFolderForTests(const QString& folder);
/// From a title the name of an own file: lower case, `a`–`z`, digits and
/// `_` ("Mein Bass 2" -> `mein_bass_2`). Empty = it does not yield a name.
[[nodiscard]] QString ownName(const QString& title);
/// Is `name` a name as `ownName` forms it? Only such names are searched for in the
/// user folder — so a pattern cannot refer to anything outside.
[[nodiscard]] bool isOwnName(const QString& name);
/// The file of an own instrument; empty = not a valid name or no folder.
[[nodiscard]] QString ownFile(const QString& name);
/// The own instruments, sorted by title; `name` is `user:<name>`.
/// Read anew every time — the folder changes while the program is running.
[[nodiscard]] std::vector<Instrument> ownInstruments();
/// The titles of the own instruments in which a sample layer names this
/// sample (`user:<name>`, `kit:<name>` or a path) — sorted by title,
/// each once. For the confirmation before a sample is replaced
/// (stage 17, decision M3 a). It does not know loops in other locations.
[[nodiscard]] QStringList ownInstrumentsWithSample(const QString& soundRef);
/// The same for a shape: the titles of the own instruments in which a
/// shape layer names this shape (stage 20a, "Used by" in the Edit shape window).
[[nodiscard]] QStringList ownInstrumentsWithShape(const QString& soundRef);

/// The color of the layer at `slot` (F1 a, Patrik S122): its own, otherwise
/// derived — one family per waveform in four shades (the n-th
/// layer of the same kind gets the n-th), a shape layer the color of its
/// contour from the shape (with All, one path that of the first checked one; the shape
/// is read once per revision of the drawings). Invalid = the slot does not exist.
[[nodiscard]] QColor layerColor(const Instrument& instrument, int slot);
/// The derived color alone, without the own one (for "Automatic").
[[nodiscard]] QColor derivedLayerColor(const Instrument& instrument, int slot);
/// Write an own instrument to the user folder (creates it).
/// `instrument.name` becomes `user:<name>`. false = not a valid name or
/// not writable.
bool saveOwn(Instrument& instrument, const QString& name);
/// Delete an own instrument. false = there was none.
bool deleteOwn(const QString& name);
/// Copy a `.lvinst` from anywhere to the own ones (decision E3 a, S117;
/// modelled on `addToOwn` of the samples): it is named after its file, with
/// a number appended if the name is taken; if the same file is already
/// there — also: it was selected from the folder itself —, nothing is copied.
/// Returns `user:<name>`; empty = not readable or not writable.
[[nodiscard]] QString addToOwnInstruments(const QString& source);

/// Every genre carried by a bundled or own instrument — once,
/// in alphabetical order. For the filter in the window and the suggestions in the Creator.
[[nodiscard]] QStringList knownGenres();
/// Counts every saved instrument file (`saveInstrument`): whoever has
/// computed tones and remembers the number can see whether to compute again.
[[nodiscard]] std::uint64_t instrumentRevision();
/// Increment without writing an instrument: a sample has been added,
/// replaced or deleted (Sample.hpp) — tones that play it have to be computed again.
void countInstrumentRevision();

/// The maximum number of overtones an instrument carries (the 2nd to 17th partial).
inline constexpr int kOvertonesMax = 16;

/// The frequency of a pitch (MIDI number): 69 = 440 Hz.
[[nodiscard]] double toneHz(int height);
/// The name of a pitch: 60 = "C4", 61 = "C#4".
[[nodiscard]] QString toneName(int height);

/// A tone longer than this is cut off (like a sample, `kSoundMaxSeconds`).
inline constexpr double kToneMaxSeconds = 30.0;
/// RA1 a (S241): how far beyond the end of a tone (`ToneSpec::endMs`) a core with the body at the bridge
/// (`bridgeInJob`) computes — the fade at the end of `computeBridgeTone` (0.05 s) and the width of the resampler (under
/// 0.01 s) with a reserve.
inline constexpr double kLimitAfterEndS = 0.1;

/// Compute a tone: held for `durationMs`, then the release tail of the
/// instrument; the sound ends at zero. Stereo; the sides are equal
/// as long as no layer has a Pan away from the center (stage 18).
/// The enabled layers are added — each at its pitch and
/// from its onset; the sound is as long as the longest. If none is on,
/// it is silent. Empty = `rate` or `durationMs` not greater than 0.
/// A sample layer plays what is remembered for its recording
/// (`sampleData`, Sample.hpp) — if nothing is remembered, it is silent. If
/// sample layers are included, the two sides may differ.
/// A shape layer plays the shape it names (`shape::toneShapeFor`) —
/// if it does not exist, it is silent; with Stereo XY the sides differ.
[[nodiscard]] Sound renderTone(const Instrument& instrument, int height, double durationMs, int rate);
/// Compute a tone from its spec (stage 23b): as above; if it carries an
/// end (`ToneSpec::endMs`), the tone is silent there — it fades out over the
/// last `kDampOutMs` (StringPlan.hpp, decision S-M3 a). A tone that
/// ends by itself before that stays the same bit for bit. A core with the
/// body at the bridge computes only up to `kLimitAfterEndS` past the end (RA1 a) —
/// what is kept is the same as without this limit. The string gives
/// an *Extended KS* layer its thickness (String variation, stage 23c); without
/// a string it computes without thickness.
[[nodiscard]] Sound renderTone(const Instrument& instrument, const ToneSpec& tone, int rate);

/// The info for planning (decisions S-A1 a, HT5 a): the strings of an
/// instrument by name and whether its tones carry the velocity level in the name (`velocityLevelInName`), through
/// `fetchInstrument` — read once per name and remembered as long as the info
/// lives. An instrument that is not found has neither strings nor a hammer.
[[nodiscard]] InstrumentLookup instrumentInfo();
/// The same info for an instrument that is already there (also unsaved).
[[nodiscard]] InstrumentInfo infoOf(const Instrument& instrument);
/// The switches of the enabled core layers (GS-5-1, GS12 a; `InstrumentInfo::switchControl`).
[[nodiscard]] std::vector<CoreSwitch> coreSwitches(const Instrument& instrument);
/// Since 34m-10e (AT3-1 a): the lines of the enabled core layers (`InstrumentInfo::lines`).
[[nodiscard]] std::vector<CoreLineSpec> coreLines(const Instrument& instrument);
/// GS-5-3 (GS15 a): the pedal diagram of the table (C D E F G A H, −1 … 1) if an enabled core layer has a
/// pedal mechanism (`pedalMechanism` = `harp`) and its core reads the pedals as switches; otherwise empty.
[[nodiscard]] std::optional<std::array<int, 7>> harpPedals(const Instrument& instrument);
/// GS-5-5 (GS14 a): the same with the range of the strings (`noteMin`, `noteMax` of the core layer); otherwise empty.
[[nodiscard]] std::optional<HarpInfo> harpOf(const Instrument& instrument);

}  // namespace lumi::loop
