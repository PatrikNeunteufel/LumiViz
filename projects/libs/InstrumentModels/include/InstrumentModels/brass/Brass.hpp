/**
 * @file Brass.hpp
 * @brief InstrumentModels, family 7 lip and tube, algorithm version 4 (34m-10g-3): one tone of a brass instrument —
 *        lip with two oscillations, one striking outwards, one inwards, the tube as a loop with an input term
 *        (trombone, trumpet) or as a modal resonator (alphorn), vocal tract in series, growl as a second valve
 *
 * Derivation and decisions: `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md`, concept §6 (subplan 34m-7).
 *
 * **Air** (LF1 a): the played bore, dry 26.85 °C (`BrassPerformance::airC`), per instrument.
 *
 * **Tube** (`Resonator`): *loop* (LR2 a for trombone and trumpet) — mouthpiece and leadpipe as the input term, the
 * cylinder as a delay (slide, valves, brassiness), the rest as reflection and radiation of fixed length, two sets
 * mixed by slide or fingering (`gemeinsam/Wellenschleife`, §2, LR20 a, LR26 a); *modal* (LR2 a, LR23 a, LR24 a, LR27 a
 * for the alphorn) — poles from the transfer, complex residues of the input impedance, output from the bank and a FIR 1024
 * (`gemeinsam/Modalresonator`), computed from the bore during preparation. The termination is unflanged over the whole
 * range (LR20 a). The lip solves its equation in the same sample: p_lip = before + D·U.
 *
 * **Lip** (§3; since algorithm version 4 with two oscillations, LB1-1 a after Cullen, Gilbert & Campbell 2000):
 * ÿ + (ω_L/Q)·ẏ + ω_L²·y = Δp/µ outwards, ÿ₂ + (ω₂/Q₂)·ẏ₂ + ω₂²·y₂ = −a₂·Δp/µ inwards, Δp = p_mouth − p_lip;
 * gap h = max(0, H0 + y + y₂); U = w·h·√(2|Δp|/ρ)·sgn Δp. One law for all three instruments (LW1 a, NG1 a):
 * µ = 16.7 kg/m² and H0 = 0.49 mm at 210 Hz, both ∝ f_L^(−0.6) (LR25 a), width 12 mm, Q 9.5, ω₂ = 1.18·ω_L, Q₂ 11.4,
 * a₂ = 1.1·(1 + (155 Hz/f_L)⁶)^(−1/3). With it the lip plays down through the resonance of the bore; a₂ = 0 is
 * the lip with one oscillation (algorithm versions 2 and 3).
 *
 * **Brassiness** (§7, LR12 a, LR13 a): in the cylinder of the loop with c + β_eff·(p⁺ − p⁺₀)/(ρc), p⁺₀ the static part
 * (low-pass 2 Hz); β_eff = β·V, V the ratio of the brassiness potential of the whole bore behind the mouthpiece to that
 * in the cylinder (Logie 2012 eq. 2.19: B ∝ ∫ D₀/D dx — D₀ and L_ecl cancel in the ratio), computed per slide position or
 * fingering (trombone 1st position 1.96, 7th position 1.63). The alphorn without brassiness (B = 0.25, §7.3).
 *
 * **Blowing pressure** (§8, LR14 a): P = S·1.25·(3.4/1.25)^e with the model's threshold S at the tuned tone (curve, tuned),
 * at most up to the end of the characteristic curve (curve, tuned; empty = no limit); without a tuned threshold the default
 * `thresholdWithoutTuningPa`.
 *
 * **Keys** (LR17 a, LR22 a, LR19 a): the playable keys as a list with the natural tone (0 = equal temperament;
 * otherwise the key sounds at n · `naturalFundamentalHz`, LR10 a); empty = every key from `noteMin` to `noteMax` in
 * equal temperament. A key outside the list does not sound.
 *
 * **Tuned per note** (since 34m-7d by the tuner of algorithm version 2, `InstrumentMeasure/BlechStimmen`): the lip
 * per note at pp, mf, ff, the extra length (slide position or fingering; with valves the fingering of the key), the
 * threshold (at the tuned mf lip, BS2 a) and the end of the characteristic curve.
 *
 * **Vibrato, pitch, fall, doit, growl, mute, wah-wah** as in algorithm version 1 (IC T3a a, T3b a, T3c a);
 * the mute as a Helmholtz branch at the bell, only on the loop.
 *
 * **Chain** (IC T2 a: a chain of connected notes is one tone; 34m-10h-1, derivation
 * `docs/modellierung/lippe-rohr/2026-12-20_S294_herleitung_bindung.md`): at the change the lip jumps to the tuned one
 * of the new note (BH2 a). Threshold, end of the characteristic curve, strength and rest level apply per link
 * (`BrassStroke::perLink`); blowing pressure and rest level cross over in 200 ms (`kPressureTransitionS`, centered on the
 * change, half cosine, logarithmic). Valves glide in
 * `valveTimeS` from the change on; the slide needs the time of the hand, T = 2 · √(path / a) with path = half the change of
 * the extra length and a = `handAcceleration`, half cosine, centered on the change, from the previous one at the
 * earliest. If changes follow closer than their transitions, each one crossfades from the running state. A tone with
 * one link computes none of this.
 *
 * **Slur per link** (34m-10h-2; BH1 a, BH3 a): *Legato* slurs without the tongue — with a slide, with a light tonguing
 * (`legatoTonguingDepth`) where the slide is running (its motion would detune the tone by more than `kSlideRunningCent`);
 * *Soft tongue* with a soft tonguing (`tonguingDepth`): the blowing pressure drops by this share at the change, a
 * cosine dip of width `tonguingWidthS`.
 * *Slide* glides: lip (geometrically), blowing pressure and slide move together in a half cosine and arrive at the
 * start of the note, `glissandoS` per semitone (with a slide at least the time of the hand), from the previous change
 * at the earliest. The slide stays on the partial of the previous note: if the new note is tuned on it, in its tuned
 * position, otherwise in the alternate position (effective length times f1 / f2, the lip keeps its ratio to the tone);
 * if the slide does not reach, the note slurs like Legato. On a fixed bore the lip glides across the natural tones; the
 * valves change in the middle of the way. The core reads `New` within a chain like Legato.
 *
 * **Fluctuation and noise** (34m-10d-1; AT1-1 a, AT1-2 a, AT2-1 a, SA1 a): with a seed (`BrassStroke::seed`) two
 * slow random processes on blowing pressure and lip frequency, strength and corner over the expression like the lip, and
 * the turbulence noise in the cup as a pressure jump ε · ½ρU² · ξ beside the flow at the gap (AT2-3 a; ξ through a
 * band-pass centered at K · U, `gemeinsam/Schwankung`; ε over the expression). Without a seed or with all values 0,
 * bit for bit as before. Measured in `docs/modellierung/lippe-rohr/proben/2026-12-16_S279_at1_at2_messung.md`.
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentModels/common/Dynamics.hpp"
#include "InstrumentModels/common/ModalResonator.hpp"
#include "InstrumentModels/common/Tube.hpp"
#include "InstrumentModels/common/WaveLoop.hpp"

#include <map>
#include <mutex>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace lumi::core_models::brass
{

/// A mute as a set (T3b a): a Helmholtz resonator at the bell.
struct Mute
{
    double hz = 0.0;            ///< resonance of the mute (0 = no mute)
    double q = 5.0;
    double remainingArea = 1.0;   ///< share of the bell's area that still radiates
    /// Wah-wah (T3b a): the remaining area when the hand closes the mute (0 = no wah-wah with this mute)
    double restClosed = 0.0;
    /// 34m-8 (sketch S271): the kind (`straight`, `cup`, `harmon`, `plunger`, `bucket`, `practice`) — the name of the
    /// step in the lane `mute`
    std::string kind = "straight";
};

/// A playable key (LR17 a, LR22 a, LR19 a).
struct Key
{
    int note = 60;
    int naturalTone = 0;  ///< 0 = equal temperament; n > 0: the key sounds at n · `naturalFundamentalHz` (LR10 a)
    /// With valves, the fingering of the key (bit k = valve k pressed; LR22 a standard fingerings), −1 = none given (the
    /// tuner chooses the nearest valley; 34m-7d)
    int grip = -1;
};

/// The kind of tube (LR2 a).
enum class Resonator
{
    Loop,
    Modal,
};

/// What `prepare` computes from bore and mutes.
struct BrassPrepared
{
    InputTerm term;
    /// per mute (index 0 = open) two sets: slide closed or valves open, slide fully out or all valves
    std::vector<LoopFilter> closed;
    std::vector<LoopFilter> whole;
    /// … the same with the hand closed (wah-wah; empty where there is none)
    std::vector<LoopFilter> handClosed;
    std::vector<LoopFilter> handWhole;
    double extraWholeM = 0.0;  ///< the extra length of the second set
    ModeSum impedance;       ///< modal: the input impedance
    OutputFilter output;    ///< modal: p(1 m) per flow of the lip
    int rate = 48000;          ///< S273 (rate, option b in the calculation): the rate for which the filters are designed
    /// S273: the sets for other rates, computed at the first tone at that rate (`preparedAt`)
    mutable std::mutex perRateLock;
    mutable std::map<int, std::shared_ptr<const BrassPrepared>> perRate;
};

/// 34m-10f-1: a measured point of the air flow — the flow in l/s at a frequency of the tone, for each strength pp / mf
/// / ff; 0 = not measured there at this strength (each strength is a law of its own over its points).
struct FlowPoint
{
    double hz = 0.0;
    double pp = 0.0;
    double mf = 0.0;
    double ff = 0.0;
};

/// 34m-10f-3 (FS1 a): the measured dynamics of a key — the level of pp, mf, ff in dB against ff (ff = 0).
struct DynamicsPoint
{
    int note = 60;
    double pp = -20.0;
    double mf = -9.0;
    double ff = 0.0;
};

/// 34m-10f-5 (ST1-1 a): the spread of the intonation at a partial — standard deviation in cents.
struct SpreadPoint
{
    int partial = 2;
    double cent = 0.0;
};

struct BrassPerformance
{
    std::string name;
    int noteMin = 40;
    int noteMax = 77;
    std::vector<Key> keys;           ///< empty = noteMin … noteMax in equal temperament
    double naturalFundamentalHz = 46.249302838954; ///< fundamental of the natural tones (alphorn: F#1)
    // --- Rohr ---
    Resonator resonator = Resonator::Loop;
    SplitBore bore;
    double mouthpieceM = 0.08;           ///< length of the mouthpiece in the input term (the brassiness potential
                                         ///< counts from there)
    double slideMaxM = 0.0;                ///< longer by at most this much (trombone: twice the outer slide)
    std::vector<double> valveM;         ///< extra lengths per valve (in the cylinder)
    int modalPole = 32;                  ///< modal: poles of the input impedance (LR23 a)
    /// LF1 a (S287, S293): the temperature of the dry air in the played bore, °C — core, analysis and tuner
    /// compute with `air()`. Whoever changes it calls `prepare` afterwards; the valve lengths apply to the air of the
    /// preset.
    double airC = 26.85;
    [[nodiscard]] Air air() const { return airAt(airC); }
    // --- lip ---
    double lipMassPerArea = 9.0;    ///< µ, kg/m²
    /// 34m-10g-2b (S288): the mass as a law over the lip frequency, µ(f_L) = µ · (f_L / `lipMassAtHz`)^exponent
    /// (`lipMass`); 0 Hz = fixed as before (no step differs)
    double lipMassAtHz = 0.0;
    double lipMassExponent = 0.0;
    double lipQFactor = 20.0;
    double lipWidthM = 0.012;
    double lipGapM = 2.42e-4;        ///< H_ref
    double lipGapAtHz = 235.0;      ///< f_ref
    double lipGapExponent = -0.333;  ///< k
    /// 34m-10g (LB1-1 a, S286): the second oscillation of the lip, striking inwards (Cullen, Gilbert & Campbell 2000
    /// Tab. B): y2'' + (w2/Q2) y2' + w2² y2 = −a2 · Δp/µ with w2 = ratio · w_L; the gap is H0 + y + y2. Strength
    /// a2 = |1/µ_L2| / (1/µ_L1); 0 = without (no step differs from the lip with one oscillation)
    double lipTransverseStrength = 0.0;
    double lipTransverseRatio = 1.18;  ///< f_L2 / f_L1
    double lipTransverseQFactor = 24.0;        ///< Q_L2
    /// 34m-10g-2e (LQ1 a, S291): the strength of the second oscillation as a law over the lip frequency,
    /// a2(f_L) = a2 · (f_L / `lipTransverseAtHz`)^exponent, at most `lipTransverseMax`; 0 Hz = fixed (no step differs).
    /// The presets carry NG1 a (S292): 155 Hz, exponent 2, at most 1.1, rounding 3.
    double lipTransverseAtHz = 0.0;
    double lipTransverseExponent = 0.0;
    double lipTransverseMax = 5.0;
    /// 34m-10g-2d (S292): how smoothly the law runs into its maximum — p > 0: a2 = (x^(−p) + maximum^(−p))^(−1/p) with
    /// x = a2 · (f_L / at)^exponent; 0 = the hard kink min(x, maximum) (no step differs)
    double lipTransverseRounding = 0.0;
    // --- pressure ---
    double ppFactor = 1.25;              ///< P at e = 0 in multiples of the threshold (LR14 a)
    double ffFactor = 3.4;               ///< … at e = 1
    double thresholdWithoutTuningPa = 1000.0;
    /// 34m-10g-2d (BF2 a): the highest blowing pressure, Pa — the tuner lets the end of the characteristic curve lie
    /// there at most and tunes ff there; 0 = without (it then checks the end of the curve up to 32 kPa). The presets
    /// carry 25 kPa
    double pressureMaxPa = 0.0;
    /// 34m-10g-2d (S292): the slide during tuning (only with a slide and with the second oscillation): longer, starting
    /// from the valley of the threshold, as long as the threshold on the key rises by at most this share and the tone
    /// lies at most `slidePositionCent` above the peak; 0 = in the valley. The trombone carries NG2 a: 0.02 and 30 cents
    double slideExtra = 0.0;
    double slidePositionCent = 30.0;
    double anblasS = 0.001;              ///< LR16 a (new): the pressure jumps within 1 ms when the tongue releases
    double detachS = 0.05;
    double slideMotionS = 0.05;          ///< the slide within a note (*pitch*): the whole extra length in this time
    /// 34m-10h-1: in a chain — time of the valves and acceleration of the hand on the slide (see header)
    double valveTimeS = 0.01;           ///< BH4 a (S297): with 20 ms soft slurs collapsed (25 of 192 pairs on the trumpet)
    double handAcceleration = 13.0;    ///< m/s²
    /// 34m-10h-2 (BH1 a, BH3 a): tonguing and glissando of slurred notes (see header)
    double tonguingDepth = 0.5;
    double tonguingWidthS = 0.06;
    double legatoTonguingDepth = 0.3;       ///< only with a slide; 0 = without
    double glissandoS = 0.05;            ///< s per semitone
    // --- brassiness ---
    double beta = 1.2;                   ///< (γ + 1)/2; β_eff = β · V (LR13 a); 0 = linear
    double brassinessCornerHz = 2.0;        ///< low-pass of the static part (LR12 a)
    // --- tuned per note ---
    Curve lipPerNote;                   ///< f_L/f_note at mf (linear)
    Curve lipPerNoteSoft;              ///< … at pp
    Curve lipPerNoteLoud;               ///< … at ff
    Curve slidePerNote;                     ///< extra length of the cylinder, m (linear)
    Curve thresholdPerNote;                ///< threshold of the model at the tuned tone, Pa (log)
    Curve endPerNote;                    ///< end of the characteristic curve, Pa (log); empty = no limit
    /// LR16 a (new, S271): the largest opening of the lip in the steady state above the rest gap (y_max / H0, linear)
    /// at mf, pp, ff — this is where the lip stands when the tongue releases; empty = at rest
    Curve openingPerNote;
    Curve openingPerNoteSoft;
    Curve openingPerNoteLoud;
    Curve tailPerNote;               ///< BW4 a: release tail after the end of the hold in pp down to −60 dB, s (log)
    /// BD1 a (S272): the expression at which the key's sustained tone is 2, 4 … 20 dB softer than at 1 (`dynamics::kSteps`)
    std::vector<Curve> strengthPerLevel = std::vector<Curve>(10);
    Curve dynamicsDb;                     ///< BD3 a: how much softer the key's sustained tone is at expression 0 than
                                          ///< at 1, dB
    /// ST1-2 a (S282): played cents per cent of lip offset at mf (linear); empty = 1. Does not enter the tone
    Curve lipSharePerNote;
    // --- fluctuation and noise (34m-10d-1; AT1-1 a, AT1-2 a, AT2-1 a; only effective with a seed, SA1 a) ---
    /// lip frequency times (1 + s_L · x_L) at pp, mf, ff (x_L an Ornstein-Uhlenbeck process with variance 1); in
    /// between like the lip (`betweenStrengths`); 0 = none
    double lipSpreadPp = 0.0, lipSpreadMf = 0.0, lipSpreadFf = 0.0;
    /// blowing pressure times (1 + s_P · x_P) at pp, mf, ff; 0 = none
    double pressureSpreadPp = 0.0, pressureSpreadMf = 0.0, pressureSpreadFf = 0.0;
    /// the common corner of both processes at pp, mf, ff, Hz
    double spreadCornerPp = 1.0, spreadCornerMf = 1.0, spreadCornerFf = 1.0;
    /// Turbulence in the cup (AT2-3 a): a pressure jump ε · ½ρU² · ξ with the smoothed jet velocity U, ξ noise
    /// through a band-pass centered at K · U (`gemeinsam/Schwankung`), as a flow Δp / d beside the flow at the gap into the
    /// bore; ε at pp, mf, ff, in between like the lip; 0 = none
    double jetNoisePp = 0.0, jetNoiseMf = 0.0, jetNoiseFf = 0.0;
    double jetNoiseQ = 1.4;
    double jetNoisePerU = 8.0;  ///< K, Hz je m/s
    /// 34m-10f-1 (AT4 a, FG1 a): the measured air flow per tone and strength (`flowAtHz`); it does not enter the tone, the
    /// planning uses it to manage the lungs. Empty = without lungs
    std::vector<FlowPoint> flow;
    /// 34m-10f-3 (FS1 a): the played dynamics per key from which the flow reads its strength (`flussBeiPegel`); empty = the
    /// strength of the core (as in 34m-10f-1)
    std::vector<DynamicsPoint> dynamicsTable;
    /// 34m-10f-5 (ST1-1 a): the fundamental of the open tube without slide and valves, Hz — together with the tuned
    /// extra length (`slidePerNote`) it gives the partial of a key (`partialAt`). 0 = none (then only the natural tone
    /// of the key). Does not enter the tone
    double tubeFundamentalHz = 0.0;
    /// 34m-10f-5 (ST1 a, ST1-1 a): the spread of the intonation per partial (`spreadCent`); does not enter the tone, the
    /// planning puts a fixed offset per occurrence on the line *lip*. Empty = no spread
    std::vector<SpreadPoint> spread;
    // --- vocal tract (T5 a, normally zero) ---
    double vowelWeight = 0.0;
    double vowelHz1 = 1500.0, vowelHz2 = 2500.0, vowelQ = 10.0, vowelPeakPa = 2e6;
    // --- Growl ---
    double growlAreaM2 = 2e-5;
    double mouthM3 = 5e-5;
    double growlInterval = -12.0;       ///< sung relative to the tone, semitones (34m-8, BW2 a: value of the instrument)
    // --- fall and doit (34m-8, BW1 a: values of the instrument) ---
    double endDepth = 5.0;              ///< semitones
    double endLengthS = 0.25;
    std::vector<Mute> dampers;
    /// 34m-8 (BW3 a): without a lane `mute`, the mute of the instrument (0 = open, k = the k-th of the list), and
    /// without a lane `wah`, the hand (1 = open … 0 = closed; only effective on a mute with wah-wah)
    int defaultMute = 0;
    double defaultWah = 1.0;
    std::shared_ptr<const BrassPrepared> prepared;
    double outputReference = 1.0;
};

/// A note of a chain (T2 a: a chain of connected notes is one tone).
struct ChainLink
{
    double fromS = 0.0;
    int note = 60;
    double hz = 261.63;
    bool growl = false;  ///< 34m-8 (BW2 a): Growl an dieser Note
    Slur slur = Slur::Legato;  ///< 34m-10h-2: to the previous one; without effect on the first link
};

/// The kind of a note's ending (T3c a).
enum class EndKind
{
    Normal,
    Fall,
    Doit,
};

/// 34m-10h-1: strength and rest level of a link in the chain (like the fields of the same name at the stroke).
struct LinkStrength
{
    double expression = 0.5;
    double level = 1.0;
    Lane expressionContour, levelContour;  ///< frames from the start of the chain; empty = the fixed value
};

/// 34m-10h-1: how long the blowing pressure takes to cross a change in the chain, centered on the change (Logie 2012
/// fig. 4.3, horn).
inline constexpr double kPressureTransitionS = 0.2;
/// 34m-10h-2: from this detuning caused by the motion of the slide on, the slide is "running" (this far the measurement
/// chain `Slur` still counts it as the same tone).
inline constexpr double kSlideRunningCent = 25.0;

struct BrassStroke
{
    std::vector<ChainLink> chain;  ///< at least one note
    /// 34m-10h-1: strength and rest level per link; empty = every link with `expression`, `level` and their contours below
    std::vector<LinkStrength> perLink;
    double expression = 0.5;        ///< 0 … 1
    double holdS = 1.0;           ///< until the stop
    double vibratoCent = 0.0;
    double vibratoHz = 5.0;
    double pitchCent = 0.0;         ///< bend of the whole chain
    /// 34m-8 (ZV3 a like the reed): running lanes in frames from the start of the first note; without points the fixed
    /// value above applies (bit for bit as in 34m-7). `expressionContour` 0 … 1 selects blowing pressure and lip per
    /// frame (LR14 a), `pitchContour` and `vibratoContour` in cents
    Lane expressionContour, pitchContour, vibratoContour;
    /// 34m-10e (AT3 a): the line *Lip* — the deviation of the lip frequency from the tuned one in cents, fixed and as a
    /// contour as above; the slide does not follow it. The *Breath* is part of `expression` and `expressionContour`
    /// (AT3-2 a).
    double lipCent = 0.0;
    Lane lipContour;
    EndKind end = EndKind::Normal;   ///< at the end of the chain (BW1 a); depth and length from the performance
    double vowel = 0.0;             ///< Lane "Vowel" 0 … 1 (only with a vocal tract)
    int dampers = -1;              ///< Index into `BrassPerformance::dampers`, −1 = open
    /// Wah-wah: the opening of the hand over time — control points (s, 0 = closed … 1 = open); empty = open
    std::vector<std::pair<double, double>> wah;
    bool outputCup = false;    ///< output the pressure at the lip instead of the radiated pressure (measurement)
    double level = 1.0;             ///< BD3 a: the factor at the output (the rest of a velocity level below the
                                    ///< dynamics of the key)
    /// SB1-1 a (S284): the rest over time when a running boost (factor above 1) changes it, in frames from the start
    /// of the first note; empty = `level` fixed (bit for bit as before)
    Lane levelContour;
    int rate = 48000;
    /// 34m-10d-1 (SA1 a): the seed of fluctuation and jet noise; 0 = without (tuner, reference, measurement: bit for bit as
    /// without the random values)
    std::uint32_t seed = 0;
};

/// 34m-10d-1: does the performance compute randomness with a seed (a spread or the jet noise above 0)?
[[nodiscard]] bool withRandom(const BrassPerformance& s);

/// The internal quantities of a tone for measuring (IK2-2 a).
struct BrassInner
{
    bool rememberCup = false;     ///< also remember the pressure at the lip per frame
    std::vector<double> sum;     ///< the output per frame before reference and fade-out
    std::vector<double> cup;    ///< the pressure at the lip (in the mouthpiece) per frame, Pa (only with `rememberCup`)
    std::vector<double> flow;     ///< the flow of the lip per frame, m³/s (only with `rememberCup`)
    std::vector<double> gap;     ///< the gap of the lip per frame, m (only with `rememberCup`; 34m-10g-2e)
    double cupMin = 1e300;      ///< in the last fifth of the held part
    double cupMax = -1e300;
    double lipMax = -1e300;      ///< largest displacement of the lip in the last fifth of the held part, m (LR16 a)
    double pressureMax = 0.0;         ///< the blowing pressure in the held part, Pa
};

/// 34m-10h-2: how a link of the chain is slurred to the previous one.
struct LinkChange
{
    double glideS = 0.0;  ///< how long lip, blowing pressure and slide glide up to the start of the link; 0 = the lip jumps
    double tonguing = 0.0;     ///< the blowing pressure drops by this share at the change
    int lipNote = 60;     ///< the key whose lip applies (in the alternate position that of the previous note)
};

/// What the tone needs per note of the chain (from the curves, or given when tuning and measuring).
struct BrassController
{
    std::vector<double> lipPerNote;  ///< f_L/f
    std::vector<double> extra;       ///< m
    double pressurePa = 0.0;             ///< > 0: the blowing pressure fixed (otherwise from threshold and expression)
    /// LR16 a (new): the lip at y_max / H0 when the tongue releases (at the start of the chain, velocity zero); 0 = at rest
    double lipStart = 0.0;
    /// 34m-10h-2: per link the change to it (the first has no effect); empty = every lip jumps, no impulse
    std::vector<LinkChange> changes = {};
};

/// The largest opening of the lip in the steady state above the rest gap at `expression` (LR16 a; from the three tuned
/// curves like the lip, 0 without them).
[[nodiscard]] double openingAt(const BrassPerformance& s, int note, double expression);

/// Is the key playable (in the list or in the key range)?
[[nodiscard]] bool playable(const BrassPerformance& s, int note);
/// The target tone of a key (equal-tempered or natural tone).
[[nodiscard]] double targetToneHz(const BrassPerformance& s, int note);
/// The rest gap at lip frequency f_L (LR25 a).
[[nodiscard]] double restGap(const BrassPerformance& s, double lipHz);
/// The mass of the lip per area at the lip frequency `lipHz` (34m-10g-2b; without a law `lipMassPerArea`).
[[nodiscard]] double lipMass(const BrassPerformance& s, double lipHz);
/// The strength a2 of the second oscillation at the lip frequency `lipHz` (LQ1 a; without a law `lipTransverseStrength`).
[[nodiscard]] double transverseStrength(const BrassPerformance& s, double lipHz);
/// The law alone (shared by core and analysis): `strength` · (lipHz / atHz)^exponent, running into `maximum` (`rounding`).
[[nodiscard]] double transverseLaw(double strength, double atHz, double exponent, double maximum, double rounding, double lipHz);
/// β_eff at extra length `extraM` (LR13 a; 0 on the modal resonator).
[[nodiscard]] double effectiveBeta(const BrassPerformance& s, double extraM);
/// The blowing pressure of a key at expression e from threshold, factors and end (LR14 a).
[[nodiscard]] double blowingPressure(const BrassPerformance& s, int note, double expression);
/// Strength and level of a key at a velocity level in dB (BD1 a, BD3 a; `dynamics::atLevel`): without tuned curves
/// 1 and 1.
[[nodiscard]] dynamics::AtLevel levelAt(const BrassPerformance& s, int note, double velocityLevelDb);

/// 34m-10f-1: does the performance have a flow law (each strength pp, mf, ff with at least one point)?
[[nodiscard]] bool withFlow(const BrassPerformance& s);
/// 34m-10f-1: the air flow in l/s at frequency `hz` and strength `strength` (0 = pp, 0.5 = mf, 1 = ff like
/// `betweenStrengths`). Per strength log Q is linear over log f between the measured points; outside with the slope of
/// the least-squares line over all points of this strength (one point: fixed). Between the strengths log Q is linear
/// (pp → mf → ff). Without a law 0.
[[nodiscard]] double flowAtHz(const BrassPerformance& s, double hz, double strength);
/// … at a key (target tone `targetToneHz`); 0 for a key that is not playable.
[[nodiscard]] double flowLs(const BrassPerformance& s, int note, double strength);
/// 34m-10f-3 (FS1 a): the level of a tone in dB relative to ff at the key — level `velocityLevelDb` and the factor of
/// the lanes `factor` (expression × breath) give the strength of the core (AT3-2 a); the tuned curves level → strength
/// read backwards give its level, plus the rest below the dynamics (BD3 a). At factor 1 exactly the velocity level.
/// Without tuned curves velocity level + 40 · lg factor (SK9 a). SB1-1 a (S284): a factor above 1 is a boost on the
/// velocity level (`levelWithFactor`), at most ff.
[[nodiscard]] double levelDbAt(const BrassPerformance& s, int note, double velocityLevelDb, double factor);
/// SB1 a, SB1-1 a (S284): how large the factor of the lanes (expression × breath) may become — the line *Breath* goes
/// up to 2.
inline constexpr double kBreathFactorMax = 2.0;
/// SB1-1 a (S284): strength and rest of a key at level `velocityLevelDb` and the factor of the lanes `factor`
/// (expression × breath, clamped to 0 … `kBreathFactorMax`). Up to 1 the strength of the velocity level times the
/// factor, and its rest (AT3-2 a). Above 1 a boost on the velocity level in dB — level + 40 · lg factor (the mirror
/// image of expression 0.5 = −12 dB), at most 0 dB (ff) — with strength and rest from the tuned curves there.
[[nodiscard]] dynamics::AtLevel levelWithFactor(const BrassPerformance& s, int note, double velocityLevelDb, double factor);
/// 34m-10f-3 (FS1 a): the strength of the flow law (0 = pp, 0.5 = mf, 1 = ff) of a tone with the level `levelDb` at the
/// key: against the table `dynamicsTable` (linear between the keys, outside them the nearest one) — up to pp 0, linear
/// in dB in between, from ff on 1. Without a table −1.
[[nodiscard]] double flowStrengthAtLevel(const BrassPerformance& s, int note, double levelDb);

/// 34m-10f-5 (ST1-1 a): the partial on which a key sounds — the natural tone of the key, otherwise target tone / f
/// rounded, with the fundamental of the tube including the extra length, f = 1 / (1 / `tubeFundamentalHz` + 2 · extra /
/// c) (extra from `slidePerNote`, 0 without tuning; c of the air). At least 1. 0 = unknown (no playable key, no natural
/// tone and no fundamental).
[[nodiscard]] int partialAt(const BrassPerformance& s, int note);
/// 34m-10f-5 (ST1-1 a): the spread of the intonation at a key in cents — the value of its partial (`partialAt`) in
/// `spread`; below the smallest partial of the table the value of that one, above the largest the value of that one,
/// linear in between where there is no entry. 0 without a table, at a key that is not playable and for an unknown partial.
[[nodiscard]] double spreadCent(const BrassPerformance& s, int note);
/// ST1-2 a (S282): the most an offset of the lip may vary for the spread (SD in cents, set by Claude:
/// from about ±100 cents the tone jumps to another natural tone, probe S281 `lippe_und_kanaele` §1).
inline constexpr double kSpreadLipMaxCent = 50.0;
/// ST1-2 a (S282): the standard deviation of the offset on the line *lip* that makes the played tone vary by `spreadCent`
/// — `spreadCent` divided by the magnitude of the tuned share (`lipSharePerNote`; 1 without tuning), at most
/// `kSpreadLipMaxCent`. 0 without spread.
[[nodiscard]] double spreadOnLip(const BrassPerformance& s, int note);

/// 34m-10h-1: the time the hand needs to change the extra length by `changeM` (the outer slide moves by
/// half of it), first accelerating, then braking.
[[nodiscard]] double handTimeS(const BrassPerformance& s, double changeM);

/// The control of a stroke from the tuned curves (per note of the chain).
[[nodiscard]] BrassController controllerFrom(const BrassPerformance& s, const BrassStroke& a);

/// Compute a tone (`frames` mono values, in units of `outputReference`); a first key that is not playable: silent.
void computeBrassTone(const BrassPerformance& s, const BrassStroke& a, std::vector<float>& mono, std::int64_t frames,
                    BrassInner* inner = nullptr);

/// The same with given control (one entry per link of the chain) — the path of the tuner and the measurement.
void computeBrassToneControlled(const BrassPerformance& s, const BrassStroke& a, const BrassController& st, std::vector<float>& mono,
                             std::int64_t frames, BrassInner* inner = nullptr);

/// The whole bore at extra length `extraM`.
[[nodiscard]] Bore wholeBore(const BrassPerformance& s, double extraM);

/// The peaks of the input impedance at extra length `extraM` up to `toHz` (the registers).
[[nodiscard]] std::vector<double> registerPeaks(const BrassPerformance& s, double extraM, double toHz);

/// The impedance that the lip sees at extra length `extraM` (loop: at the sampled filters, mixed as in the
/// tone; modal: the sum of modes) — for the analysis on the core.
[[nodiscard]] Complex impedanceInCore(const BrassPerformance& s, double extraM, double hz, int dampers = -1);

/// Compute filters, input term or poles, residues and output in advance (after every change to bore or mutes;
/// 48 kHz).
void prepare(BrassPerformance& s);
/// S273: the prepared set for `rate` — at 48 kHz the one from `prepare`, otherwise computed once per rate from the bore
/// and remembered in the set from `prepare`. The tone computes with the set of its rate.
[[nodiscard]] std::shared_ptr<const BrassPrepared> preparedAt(const BrassPerformance& s, int rate);

/// Limits (then `prepare`).
void sanitizeBrassPerformance(BrassPerformance& s);

/// The defaults (algorithm version 2), untuned, prepared.
[[nodiscard]] BrassPerformance buildDefaultTrombone();
[[nodiscard]] BrassPerformance buildDefaultAlphorn();
[[nodiscard]] BrassPerformance buildDefaultTrumpet();

}  // namespace lumi::core_models::brass
