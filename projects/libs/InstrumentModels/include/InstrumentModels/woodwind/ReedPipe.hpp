/**
 * @file ReedPipe.hpp
 * @brief Class 8 (reed and tube, stage 37): one note of a reed instrument — what the player does over time, on the reed and the tube
 *        of `Reed.hpp` and `Pipe.hpp` (37-7d; RO14 a, RO20 a, RO21 a)
 *
 * **Strength (RO14 a):** blowing pressure, closing pressure, opening and damping run geometrically between their tuned values at pp
 * (strength 0) and ff (strength 1); the resonance of the reed stays. Towards pp the lip closes the reed.
 *
 * **Pitch:** the fingering is fixed, and a lip alone moves a reed instrument by a fraction of a semitone before the register breaks. So that a
 * pitch in cents is met exactly, the time of the calculation runs faster or slower than that of the note — the same as an instrument of
 * another size, or warmer air. Vibrato, the tuned correction of the fingering and the tuning of the app (`hz`) take the same way.
 *
 * **Lip:** the line −1 … 1 closes (+) or opens (−) the reed by up to the factor `lipReach` at the same closing pressure: firmer sounds darker and
 * softer, looser brighter and louder, the pitch moves by a few cents. If the closing pressure followed the opening, as it does on the way of
 * the strength, one note in four would leave its register (37-7d).
 *
 * **Attack:** the tongue holds the reed on the lay while the pressure rises and lets go at time 0 (the hold lies before the note and is not
 * heard). **Soft (RO21 a):** the note is tongued at no more than `softStrength` and grows to its own strength within `softS`; a pressure that
 * rises without the tongue starts the higher register too often (37-7c §5).
 *
 * **Fluctuation and breath noise (37-7e):** only with a seed. Two slow random processes (`common/Fluctuation`, smoothed at 10 Hz: their steps
 * would sound as noise between the partials) move the pitch in cents and the strength — a fluctuation of the pressure alone acts very unevenly over the keys; the noise is the turbulence of the jet, a jump of the pressure ε·½ρU²·ξ in the mouthpiece with the smoothed velocity U of the jet
 * and ξ through a band-pass centred at K·U, drawn at half the rate of the calculation. All between pp, mf and ff over the strength.
 *
 * **Bound notes (37-8a):** a chain is one tone: at a change the tube of the next fingering joins at the same reed and the wave turns from one to
 * the other, while lip, pressure and pitch move. *Slide*, *Fall* and *Doit* run over the fingerings in between, a trill alternates between two (37-8b).
 *
 * **Tongue and sound (37-8c):** *Staccato* stops the reed with the tongue, *Slap* pulls it off and lets it go, flutter tongue swings pressure and
 * lip, growl adds a sung pressure, *Subtone* blows at a part of the strength through a smaller slit with more breath noise.
 *
 * **Air (37-8d):** what the player breathes out is the mean flow through the slit. It follows from pressure and lip and is measured on the held
 * tone at pp, mf and ff; the note does not read it, the lungs of the planning do (`airFlowAt`).
 *
 * **Rate:** computed at 96 kHz (RO20 a), put out at the rate of the stroke; one band-limited filter reads the sound at the places of the output.
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentModels/common/Dynamics.hpp"
#include "InstrumentModels/woodwind/Reed.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace lumi::core_models::woodwind
{

/// A value at pp, mf and ff.
struct PerStrength
{
    double pp = 0.0, mf = 0.0, ff = 0.0;
    /// Linear in between.
    [[nodiscard]] double at(double strength) const { return strength < 0.5 ? pp + 2.0 * strength * (mf - pp) : mf + (2.0 * strength - 1.0) * (ff - mf); }
    [[nodiscard]] bool any() const { return pp > 0.0 || mf > 0.0 || ff > 0.0; }
};

/// What the tuner aims for and where it searches (37-7f); the note itself does not read it.
struct ReedPipeGoal
{
    /// The sound outside in one register at one strength (0 = pp, 0.5 = mf, 1 = ff).
    struct Timbre
    {
        int resonance = 1;
        double strength = 0.5;
        std::array<double, 10> partialDb{};  ///< of the whole tone
        double centroid = 1.0;               ///< of the partials, weighted by their power
    };
    /// What players blow at a key [Pa]; between two entries linear, outside them held.
    struct Pressure
    {
        int key = 60;
        double ppFrom = 1500.0, ppTo = 3000.0, ffFrom = 3000.0, ffTo = 6000.0;
    };
    struct Range
    {
        double from = 0.0, to = 0.0;
    };
    double tiltDbPerOctave = 1.0;  ///< loudness over the keys
    double dynamicsDb = 14.0;      ///< from pp to ff
    double timbreTolerance = 1.0;  ///< 1 = 3 dB up to the fourth partial, 5 dB above
    Range closingPa{3000.0, 12000.0}, openingM{0.25e-3, 1.0e-3}, resonanceHz{500.0, 3000.0};
    double leastOpening = 0.35;    ///< at pp relative to ff
    std::vector<Pressure> pressure;
    std::vector<Timbre> timbre;
};

/// An instrument with everything the player does; the curves are tuned (per key, at pp and ff).
struct ReedPipePerformance
{
    Woodwind instrument;
    int noteMin = 21;
    int noteMax = 108;
    double airC = 26.85;
    double jetLoss = kJetLoss;     ///< in the register hole

    double attackS = 0.005;        ///< rise of the pressure behind the tongue
    double tongueS = 0.002;        ///< the tongue leaves the reed
    double releaseS = 0.05;        ///< the pressure falls after the end of the note
    int soft = 0;                  ///< 1 = every note starts softly unless a lane says otherwise
    double softStrength = 0.25;    ///< RO21 a: p
    double softS = 0.06;
    double lipReach = 1.25;
    /// 37-8a, at the change between two bound notes
    double fingerS = 0.002;        ///< a leap: from the old tube to the new one
    double stepS = 0.02;           ///< 37-8b, a step of up to a whole tone: fingers and lip …
    double stepDamping = 1.0;      ///< … and the lip damps this many times more, for `slurDampingS` as well
    double lipMoveS = 0.02;        ///< lip, pressure and pitch to those of the new note
    double slurDamping = 4.0;      ///< legato: the lip damps this many times more at the change, so that no higher resonance catches the reed …
    double slurDampingS = 0.06;    ///< … and is back after this long
    double softTongueDepth = 0.9;  ///< *Soft tongue*: this part of the slit is covered
    double softTongueS = 0.03;     ///< … for this long before the new note
    /// 37-8b: *Slide*, *Fall* and *Doit* run over the fingerings in between
    double slideS = 0.08;          ///< per semitone
    double slideSmooth = 1.0;      ///< 1 = the pitch glides between the fingerings, 0 = a chromatic run
    double endDepth = 5.0;         ///< *Fall*, *Doit* [semitones]
    double endLengthS = 0.25;
    int trillLipHeld = 0;          ///< 1 = in a trill the lip stays as for the note itself
    double vibratoHz = 5.0;

    /// 37-8c, ways of tonguing and colours
    double staccatoPart = 0.5;       ///< of the written length …
    double staccatoLongestS = 0.2;   ///< … but no longer than this
    double staccatoTongueS = 0.005;  ///< the tongue comes to the reed
    double slapDepth = 2.0;          ///< the tongue pulls the reed off by this many times its opening, at strength 1; below it less with the level of the key
    double slapBlowing = 1.0;        ///< this part of the blowing pressure follows the slap
    double slapDamping = 2.0;        ///< the lip damps this many times more, gone after `slurDampingS`
    double flutterHz = 28.0;
    double flutterDepth = 0.75;      ///< pressure and lip swing over this much of the strength, downwards as far as there is room
    double growlInterval = -12.0;    ///< sung relative to the note [semitones]
    double growlDepth = 0.15;        ///< amplitude of the sung pressure against the blowing pressure
    double subtoneStrength = 0.3;    ///< this part of the strength …
    double subtoneOpening = 0.9;     ///< … through this part of the opening …
    double subtonePressure = 1.05;   ///< … at this part of the pressure …
    double subtoneNoise = 3.0;       ///< … and with this many times the breath noise

    /// 37-7e, at pp, mf (strength 0.5) and ff; they act only with a seed
    PerStrength pitchSpreadCent;       ///< standard deviation of the pitch
    PerStrength strengthSpread;        ///< standard deviation of the strength
    PerStrength spreadCornerHz{1.0, 1.0, 1.0};
    PerStrength jetNoise;              ///< ε
    double jetNoiseQ = 1.0;
    double jetNoisePerU = 8.0;         ///< K [Hz per m/s]

    Curve pressurePp, pressureFf;  ///< in the mouth [Pa]
    Curve closingPp, closingFf;    ///< `Lip::closingPressurePa`
    Curve openingPp, openingFf;    ///< `Lip::openingM`
    Curve resonance;               ///< `Lip::resonanceHz`
    Curve dampingPp, dampingFf;    ///< `Lip::damping`
    Curve correctionPp, correctionMf, correctionFf;  ///< the fingering sounds this many cents too low
    Curve tail;                    ///< after the end of the note until −60 dB [s]
    Curve airFlowPp, airFlowMf, airFlowFf;  ///< mean flow of the held tone [l/s]
    std::vector<Curve> strengthPerLevel = std::vector<Curve>(static_cast<std::size_t>(dynamics::kLevels));
    Curve dynamicsDb;
    double outputReference = 1.0;  ///< the sound outside [Pa at 1 m] is divided by it
    ReedPipeGoal goal;
};

/// How long the fingers take from one key to the next within a glide; `ReedPipeStroke::Glide` meets the middle of it.
[[nodiscard]] double glideFingerS(const ReedPipePerformance& p);

/// Pressure and lip of a key at a strength (0 … 1) and a position of the line *lip* (−1 … 1).
struct Embouchure
{
    double pressurePa = 0.0;
    Lip lip;
};
[[nodiscard]] Embouchure embouchureAt(const ReedPipePerformance& p, int note, double strength, double lip = 0.0);
/// The correction of the pitch in cents, linear between pp, mf (strength 0.5) and ff.
[[nodiscard]] double correctionAt(const ReedPipePerformance& p, int note, double strength);

/// The mean air flow of a held note in l/s at a strength (0 … 1), geometric between pp, mf and ff; 0 for a key without a fingering or without
/// tuned curves (37-8d).
[[nodiscard]] double airFlowAt(const ReedPipePerformance& p, int note, double strength);

/// One note. Values over time: a lane in frames at `rate` from the start of the note, without points the fixed value.
struct ReedPipeStroke
{
    struct Contour
    {
        double value = 0.0;
        Lane lane;
        [[nodiscard]] double at(Frames frame) const { return laneValue(lane, frame, value); }
    };
    /// How a note sounds (37-8c).
    struct Colour
    {
        bool flutter = false, growl = false, subtone = false;
    };
    /// A further note, bound to the one before it (37-8a).
    struct Link
    {
        double startS = 0.0;  ///< from the start of the first note
        int note = 60;
        double hz = 261.6255653005986;
        bool tongued = false;  ///< *Soft tongue*
        bool gliding = false;  ///< a fingering on the way of a glide (37-8b)
        int lipNote = -1;      ///< the lip stays as for this key; -1 = that of the note
        Contour strength{1.0, {}}, level{1.0, {}};
        Colour colour = {};
    };
    /// The pitch glides from one frequency to another, whatever the fingers do; a gesture at the end starts slowly and stays where it arrives (37-8b).
    struct Glide
    {
        double fromS = 0.0, toS = 0.0;
        double fromHz = 440.0, toHz = 440.0;
        bool end = false;
    };
    int rate = 48000;
    int note = 60;
    double hz = 261.6255653005986;
    double holdS = 1.0;
    bool soft = false;
    Contour strength{1.0, {}}, level{1.0, {}}, lip, pitchCent, vibratoCent;
    double vibratoHz = 5.0;
    double vibratoPhase = 0.0;
    Colour colour;            ///< of the first note
    bool slap = false;        ///< it begins with a slap
    bool tongueEnds = false;  ///< *Staccato*: at `holdS` the tongue stops the reed
    std::vector<Link> chain;  ///< in the order of their starts; `holdS` runs to the end of the last one
    std::vector<Glide> glides;
    std::uint32_t seed = 0;  ///< of fluctuation and breath noise; 0 = without
};

/// What the reed does, a value per frame of the note.
struct ReedPipeInner
{
    std::vector<double> mouthpiecePa;
    std::vector<double> openingM;
    std::vector<double> flowM3S;  ///< through the slit
};

/// The note from its start, `frames` values at `stroke.rate`; silent if the instrument has no fingering for it or is not tuned.
/// A chain ends before the first note without a fingering.
void computeReedPipe(const ReedPipePerformance& p, const PipeSet& pipes, const ReedPipeStroke& stroke, Frames frames, std::vector<float>& tone,
                     ReedPipeInner* inner = nullptr);

}  // namespace lumi::core_models::woodwind
