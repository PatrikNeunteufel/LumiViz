/**
 * @file JetPipe.hpp
 * @brief Class 9 (air jet and tube, stage 38): one note of a flute — what the player or the wind does over time, on the jet of `AirJet.hpp` and the
 *        tube of `FlutePipe.hpp` (38-7c; FL30 a, FL33 a)
 *
 * **Strength (FL16 a, FL24 a):** blowing pressure and opening of the lips run geometrically between their tuned values at pp (strength 0) and ff
 * (strength 1), the aim of the jet linearly; the opening keeps its form, so the jet grows thicker with it. Its way to the edge and the air that the
 * lips cover stay as they are for the key. An organ pipe has one pressure and a slit: pp and ff are the same there, only the level moves.
 *
 * **Pitch:** as at the reeds the time of the calculation runs faster or slower than that of the note, so cents are met exactly. Vibrato, the tuned
 * correction of the fingering, the fluctuation and the tuning of the app (`hz`) take this way.
 *
 * **Lip:** the line −1 … 1 turns the jet into the mouth hole (+) or out of it (−) by `lipAim` half widths and closes (+) or opens (−) the lips by the
 * factor `lipReach`, at the same pressure.
 *
 * **Attack (FL29 a, FL45 a):** the pressure comes up smoothly within `attackS`, at most `attackPeriods` periods, and the jet always has the velocity of
 * the moment: the mouth tones of a flute that speaks come from that alone. A tone that had to grow out of the noise would stay silent for some 60 ms
 * first; the tongue (at a pipe the opening valve) therefore sets the jet swinging at the pitch of the note, by `tonguePush` half widths, gone after
 * `tonguePushPeriods`. It also picks the register. After the end of the note the pressure falls within `releaseS`.
 *
 * **Breath noise (FL27 a):** only with a seed. A force at the edge that grows with the area of the jet: the jump of pressure over the mouth is
 * κ·(S_jet/S_mouth)·½ρU²·ξ, with ξ through a band-pass centred at k·U/W.
 *
 * **Fluctuation (FL28 a):** only with a seed. Slow random processes behind a low-pass at 10 Hz move pitch and strength; where the pressure is
 * the wind of a bellows or hardly moves the level, they move the pressure itself (`pressureSpread`) and, independent of it, the level (`levelSpreadDb`).
 *
 * **Air:** what the player breathes out is the jet, velocity times opening (`airFlowAt`); the note does not read it, the lungs of the planning do.
 *
 * **Rate:** computed at 96 kHz (FL33 a), put out at the rate of the stroke through the same filter as the reeds.
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include "InstrumentModels/common/Dynamics.hpp"
#include "InstrumentModels/woodwind/AirJet.hpp"
#include "InstrumentModels/woodwind/FlutePipe.hpp"
#include "InstrumentModels/woodwind/PlayerValues.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace lumi::core_models::woodwind
{

/// What the tuner aims for and where it searches (38-7e); the note itself does not read it.
struct JetPipeGoal
{
    /// The sound outside in one register at one strength (0 = pp, 0.5 = mf, 1 = ff).
    struct Timbre
    {
        int resonance = 1;  ///< 3: the third and everything above it
        double strength = 0.5;
        std::array<double, 8> partialDb{};  ///< of the whole tone
        double centroid = 1.0;              ///< of the partials, weighted by their power
    };
    /// What players blow at a key, from the softest to the loudest [Pa]; between two entries geometric, outside them held.
    struct Pressure
    {
        int key = 60;
        double leastPa = 100.0, greatestPa = 400.0;
    };
    struct Range
    {
        double from = 0.0, to = 0.0;
    };
    double loudnessDb = -20.0;       ///< at C5 and ff, K-weighted, at 1 m [dB re 1 Pa]
    double tiltDbPerOctave = 6.5;
    double dynamicsDb = 12.0;
    double timbreTolerance = 1.0;    ///< 1 = 3 dB up to the fourth partial, 5 dB above
    Range openingM{3e-3, 12e-3}, wayFactor{0.8, 1.2}, aim{-0.2, 1.6}, massFactor{0.1, 4.0};
    std::vector<Pressure> pressure;
    std::vector<Timbre> timbre;
    /// Of an organ pipe instead: wind under the slit at C4, its growth and the aim.
    double windPa = 180.0, windPerOctave = 0.55, windAim = 0.3;
};

/// An instrument with everything that is done to it; the curves are tuned (per key).
struct JetPipePerformance
{
    Flute instrument;         ///< of a rank only the fingerings (one per pipe) and the air
    bool rank = false;        ///< an organ stop: one pipe per key after `scale`
    PipeScale scale;
    int noteMin = 21;
    int noteMax = 108;

    /// The mouth. Left open beside the lips: a segment of the mouth hole whose width runs from `openLowM` at `openLowKey` to `openHighM`; or one area for
    /// all keys; or, at a window (both 0), way times width of the jet.
    double openLowM = 0.0, openHighM = 0.0;
    int openLowKey = 60, openHighKey = 91;
    double mouthAreaM2 = 0.0;
    double edgeWidthM = 0.0;       ///< a narrower jet meets only its share of the edge; 0 = it always meets all of it
    double lipRatio = 10.0;        ///< width over height of the opening; 0 = a slit of the height …
    double slitM = 0.7e-3;         ///< … at C4 …
    double slitPerOctave = 0.5;    ///< … doubled this often per octave downwards

    double attackS = 0.04;
    double attackPeriods = 1000.0;
    double tonguePush = 0.5;          ///< FL45 a [half widths of the jet]
    double tonguePushPeriods = 25.0;
    double releaseS = 0.05;
    double lipReach = 1.0;
    double lipAim = 0.0;
    double vibratoHz = 5.0;
    double vibratoBreath = 0.0;    ///< FL35 a: the strength swings with the pitch, this much per cent

    /// 38-8a, the change between two bound notes, as in `ReedPipePerformance`
    double fingerS = 0.002;        ///< a leap: from the old tube to the new one
    double stepS = 0.01;           ///< a step of up to a whole tone: fingers and lips
    double lipMoveS = 0.01;        ///< lips, pressure and pitch to those of the new note
    double slurDip = 0.0;          ///< legato: the pressure falls by this part at a leap …
    double slurDipS = 0.04;        ///< … and is back after this long
    double softTongueDepth = 0.9;  ///< *Soft tongue*: the tongue takes this part of the velocity of the jet …
    double softTongueS = 0.03;     ///< … for this long before the new note
    double tongueS = 0.002;        ///< it leaves the air stream
    /// 38-8b
    double slideS = 0.08;          ///< per semitone
    double slideSmooth = 1.0;      ///< 1 = the pitch glides between the fingerings, 0 = a chromatic run
    double endDepth = 5.0;         ///< *Fall*, *Doit* [semitones]
    double endLengthS = 0.25;
    int trillLipHeld = 0;          ///< 1 = in a trill the lips stay as for the note itself
    /// 38-8c
    double staccatoPart = 0.5;       ///< of the written length …
    double staccatoLongestS = 0.2;   ///< … but no longer than this
    double staccatoTongueS = 0.005;  ///< the tongue stops the air stream
    double flutterHz = 28.0;
    double flutterDepth = 0.75;      ///< the strength swings over this much, downwards as far as there is room

    /// FL37 a, the head (line −2 … 0.5 semitones; only with `headLow` above 1). The air in the mouth grows by `headLow` down to one semitone and shrinks to
    /// `headHigh` at 0.5; what that moves the pitch is tuned (`headLowCent`, `headHighCent`), the rest of the semitones is a tube of another length.
    double headLow = 0.0, headHigh = 1.0;
    double headSoftDb = 0.0;       ///< softer and darker by strength, per semitone downwards
    /// FL38 a, a rank: shutters and tremulant
    double swellClosedDb = -20.0;  ///< level with closed shutters …
    double swellClosedHz = 2000.0; ///< … and above this frequency the more the further they are closed
    double tremulantHz = 5.0;
    double tremulantDepth = 0.375; ///< amplitude against the wind
    double tremulantS = 0.15;      ///< until it runs, and until it stands still

    /// At pp, mf (strength 0.5) and ff; they act only with a seed.
    PerStrength pitchSpreadCent;       ///< standard deviation of the pitch
    PerStrength strengthSpread;        ///< standard deviation of the strength
    double pressureSpread = 0.0;       ///< of the logarithm of the pressure
    double levelSpreadDb = 0.0;
    double spreadCornerHz = 1.0;
    double jetNoise = 0.0;             ///< κ
    double jetNoiseQ = 0.2;
    double jetNoisePlace = 0.16;       ///< k

    Curve pressurePp, pressureFf;  ///< in the mouth or under the slit [Pa]
    Curve openingPp, openingFf;    ///< width of the jet [m]
    Curve way;                     ///< from the lips to the edge [m]
    Curve aimPp, aimFf;            ///< `AirJet::aim`
    Curve mass;                    ///< of the air in the mouth, as a factor on that of the instrument
    Curve correctionPp, correctionMf, correctionFf;  ///< the fingering sounds this many cents too low
    Curve headLowCent, headHighCent;  ///< what the air of the head moves the pitch at −1 and at 0.5
    Curve tail;                    ///< after the end of the note until −60 dB [s]
    std::vector<Curve> strengthPerLevel = std::vector<Curve>(static_cast<std::size_t>(dynamics::kLevels));
    Curve dynamicsDb;
    double outputReference = 1.0;  ///< the sound outside [Pa at 1 m] is divided by it
    JetPipeGoal goal;
};

/// The tubes of an instrument.
[[nodiscard]] FlutePipes pipesOf(const JetPipePerformance& p);

/// The embouchure of a key at a strength (0 … 1) and a position of the line *lip* (−1 … 1); `jet.velocity` belongs to the held pressure.
struct JetEmbouchure
{
    double pressurePa = 0.0;
    double openingM = 0.0;    ///< width of the jet
    double massFactor = 1.0;
    AirJet jet;
};
[[nodiscard]] JetEmbouchure jetEmbouchureAt(const JetPipePerformance& p, int note, double strength, double lip = 0.0);
/// What the lips leave open of the mouth [m²].
[[nodiscard]] double mouthAreaAt(const JetPipePerformance& p, const Mouth& mouth, int note);
/// The correction of the pitch in cents, linear between pp, mf (strength 0.5) and ff.
[[nodiscard]] double correctionAt(const JetPipePerformance& p, int note, double strength);
/// The air flow of a held note in l/s; 0 for a key without a fingering, without tuned curves and for a rank.
[[nodiscard]] double airFlowAt(const JetPipePerformance& p, int note, double strength);
/// Have all curves that the note reads been tuned?
[[nodiscard]] bool isTuned(const JetPipePerformance& p);

/// The embouchure with the head moved by `semitones`; `cent` gets what the length of the tube has to add.
void moveHead(const JetPipePerformance& p, int note, double semitones, JetEmbouchure& e, double& cent);

/// A chain of bound notes, or one. Values over time: a lane in frames at `rate` from the start of the note, without points the fixed value.
struct JetPipeStroke
{
    int rate = 48000;
    int note = 60;
    double hz = 261.6255653005986;
    double holdS = 1.0;
    Contour strength{1.0, {}}, level{1.0, {}}, lip, head, pitchCent, vibratoCent;
    Contour swell{1.0, {}}, tremulant;  ///< of a rank
    double vibratoHz = 5.0;
    double vibratoPhase = 0.0;
    double tremulantPhase = 0.0;  ///< at the start of the note: all pipes of a division swing together
    NoteColour colour;            ///< of the first note
    bool tongueEnds = false;      ///< *Staccato*: at `holdS` the tongue stops the air
    std::vector<ChainLink> chain; ///< in the order of their starts; `holdS` runs to the end of the last one
    std::vector<PitchGlide> glides;
    std::uint32_t seed = 0;  ///< of fluctuation and breath noise; 0 = without
};

/// What happens in the mouth, a value per frame of the note.
struct JetPipeInner
{
    std::vector<double> mouthFlowM3S;
    std::vector<double> displacementM;  ///< of the jet at the edge
    std::vector<double> airFlowM3S;     ///< what is blown
};

/// The note from its start, `frames` values at `stroke.rate`; silent if the instrument has no fingering for it or is not tuned.
void computeJetPipe(const JetPipePerformance& p, const FlutePipes& pipes, const JetPipeStroke& stroke, Frames frames, std::vector<float>& tone,
                    JetPipeInner* inner = nullptr);

}  // namespace lumi::core_models::woodwind
