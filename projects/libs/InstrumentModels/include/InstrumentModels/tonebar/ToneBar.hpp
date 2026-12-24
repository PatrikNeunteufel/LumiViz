/**
 * @file ToneBar.hpp
 * @brief InstrumentModels, class 4 plate and tone bar: a tone of a bar percussion instrument — modal tone bar (bending
 *        and torsional modes), mallet in the time domain, partners of the modes (resonator tube, tonebar, wooden box)
 *        as coupled oscillators, motor of the vibraphone as a time-dependent coupling, damper (damper bar or
 *        individual), pickup acoustic or through a pickup (magnetic, electrostatic); also the tine of the kalimba
 *        (plucking) and the bow on the tone bar
 *
 * Taken from IC `rechnung/klassen/04_platte_stab/ToneBar.hpp`/`.cpp` (`bb7e6d6`; IC design
 * `klassen/Klasse 4 - Platte und Stab/modell-entwurf.md`, decisions Patrik 2026-10-29: F-1 a … F-6 a, F-7 c) — the
 * calculation verbatim, changed only (Instrumente_IC_Konzept.md 34g-3, port journal):
 * - Namespace `lumi::core::toneBar`, building blocks from `InstrumentCore` (`Curve`, `Modal`) and
 *   `InstrumentModels/gemeinsam` (`Beam`, `Reibung`).
 * - **No measuring code in the core** (IK2-2 a): for the bowed tone IC measured the pitch itself (`measurement::pitch`,
 *   `ToneBarMeasurement::playingHz`); here the core hands over the held part (`ToneBarMeasurement::held`), measuring is
 *   done in the tuner (`InstrumentMeasure/StabStimmen`).
 * - `stimmeBogen` (window of the bow force on the model) and setting the level of the partner (`setzePartnerAbstrahl`)
 *   move into the measurement as tuners (IK2-11 a, KS2 a, KS3 a); `normalize` is `core::normalizeByTable` (IK2-10 a);
 *   `stufeAus` is `core::velocityLevel` (IK2-2 a, "once each"). `Tuning.inc` is dropped — the windows are data.
 *
 * **Core** (design §2): per mode q̈ + 2σq̇ + ω²q = φ(x_s)·F/m; the mallet a mass with F = Q0·δ^p (Hertz,
 * Rucz & Ulveczki 2021 Eq. 6) or Hunt–Crossley (felt/neoprene), 8 to 200 times finer during the contact
 * (`InstrumentCore/Modal` `applyImpulse`). The shapes φ_n(x) of the bending modes are those of the uniform free–free beam
 * (`gemeinsam/Balken`) — **deviation from the design:** the undercut changes the shapes; without a profile with a source
 * they stay uniform (IC offen.md). The frequencies are given as curves of the ratios f_n/f_1 (literature).
 * Torsional modes (design §2 item 1: "draws off energy") with shape φ_t = √24·(e/b)·cos(kπx/L) for the rigid
 * cross-section (calculation: displacement θ·y, J = m·b²/12, normalized to the modal mass m), excited only off the
 * longitudinal axis (offset e).
 *
 * **Partners** (design §3, T4 a for box and tonebar): one mode of the tone bar and one mode of the partner with almost
 * equal frequency as a coupled pair in complex form (the slow envelopes, rotating-wave approximation):
 *   ż_s = λ_s z_s − iκ z_p,  ż_p = λ_p z_p − iκ z_s,
 * eigenvalues λ = (λ_s + λ_p)/2 ± √(((λ_s − λ_p)/2)² − κ²). Per sample the exact 2 × 2 exponential matrix — with
 * time-dependent κ (motor) anew for every sample. The coupling κ is given as a multiple of the critical κ_c = |σ_p − σ_s|/2 (from
 * there on both modes carry the mean of the dampings — Rucz: T60 of the fundamental from "close to 10 s" to 0.7 s, with
 * ξ_a = 8.8·10⁻³ and ξ_m = 2.57·10⁻⁴, (ξ_a + ξ_m)/2 is exactly T60 = 0.71 s; test). At κ = κ_c the eigenvalues
 * coincide (degenerate, L11) — the limit excludes 0.95 … 1.05. The tube of the bar percussion instruments is closed at
 * the bottom: partner modes at (2m − 1)·f_r (calculation, ideal with fixed end correction); every mode of the tone bar
 * is coupled to the nearest partner mode if it lies within `kPairWindow` (a threshold at which the model changes its
 * structure — L4, set, not searched).
 *
 * **Motor** (T2 a, decision F-2 a): the rotation speed is a passage lane (switch points with rotation speed, off = 0); the
 * phase of the discs runs on across the tone (start angle from the time of the note), run-up and run-down with `runUpS`;
 * the opening w(θ) = r + (1 − r)·(1 + cos 2θ)/2 (two periods per revolution, residual opening r) acts on coupling and
 * radiation of the tube. **Open:** depth, periods per revolution, holding angle (design §3).
 *
 * **Dampers** (T3b a, F-3 a): *damper bar* (vibraphone, tubular bells: the pedal damps all tone bars, the
 * end of the note does not; half pedal as contact pressure after SK6 a) or *individual damper* (celesta, Rhodes,
 * Wurlitzer: like the hammer string, the end of the note damps). The caller gives the sample from which damping starts,
 * and the contact pressure.
 *
 * **S183 (LP2 b — loudness over the key range, derivation
 * `docs/modellierung/anbindung-ic/2026-11-09_S183_vorgaben_je_taste.md`):** the defaults of Wurlitzer and kalimba per
 * key instead of fixed (WU1 a: mass of the reed from length, width, thickness and solder; KA1 a: length and mass of the
 * tine from Chapman 2006), plus two changes to the core: plucking gives a **force** (`pluckForceN`) instead of a
 * travel, and two pickups — **slot** (the pickup of the Wurlitzer as a cutout of the plate, which saturates at large
 * travel) and **bridge** (the force at the clamping: the board of the kalimba radiates). Algorithm version 2 of the
 * table; the IC fingerprints of kalimba and Wurlitzer are new, with reasons (journal J60 ff.).
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/Modal.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace lumi::core_models::tonebar
{

/// Partner modes only for tone bar modes within this share (|f_s − f_p| / f_s) — threshold (L4), set.
inline constexpr double kPairWindow = 0.06;
/// At most this many bending modes.
inline constexpr int kBendingModesMax = 24;
/// Partials only up to this share of the sample rate (like the grand piano).
inline constexpr double kPartialLimit = 0.45;

/// The partner of a tone bar mode: resonator tube (closed at the bottom, odd modes), tonebar or box (one mode).
enum class PartnerKind
{
    None,
    TubeClosed,
    SingleMode,
};

enum class DamperKind
{
    None,
    Bar,
    Single,
};

enum class PickupPoint
{
    Acoustic,        ///< Σ g_n·q̈_n plus Partner
    Magnetic,       ///< Rhodes: dΦ(y)/dt, Φ ∝ 1/√((y − y0)² + d²) (pole model — open)
    Electrostatic,  ///< Plate capacitor: u0·dC(y)/dt, C ∝ 1/(d − y) — the Wurlitzer until S183; jams at large travel (open)
    Slot,          ///< Wurlitzer (WU1 a, S183): the reed oscillates through a cutout of the charged plate (Pfeifle 2017
                   ///< Fig. 2, "vibrate freely between the symmetric cutouts"); C(y) ∝ 1/(1 + ((y − y0)/T)²) with T =
                   ///< `pickupDistanceM` (width of the bell curve, the plate thickness) and y0 = `pickupOffsetM`
                   ///< (operating point — the service manual adjusts tones that are too loud by bending the plate end
                   ///< up by 1/32″ … 1/16″). Large travels give one pulse of fixed area per passage: the fundamental
                   ///< saturates, the bass becomes rich in overtones, not louder
    Bridge,             ///< Kalimba (KA1 a, S183): the force at the clamping, m·Σ g_n·q̈_n plus partner — the board
                        ///< radiates, not the tine
};

enum class Excitation
{
    Impulse,   ///< mallet, hammer
    Pluck,  ///< Kalimba: the tine is displaced at the position with the force `pluckForceN` and released (KA1 a, S183:
            ///< force, not travel — the thumb gives a force, the travel follows from the stiffness of the tine)
};

/// The possible key range of all bar percussion instruments (the table of the core `bar`, KS1 a): A0 … C8. The curves
/// are aligned to it (KL4-1 a); the key range of an instrument (`noteMin`/`noteMax`) does not move any control points.
inline constexpr int kToneBarKeyRangeMin = 21;
inline constexpr int kToneBarKeyRangeMax = 108;

/// The quantities of a bar percussion instrument as curves over the key range (MIDI); scale per quantity at the field.
struct ToneBarPerformance
{
    std::string name;
    int noteMin = 48;
    int noteMax = 96;
    /// Pitch of the note → frequency of the first bending mode: f_1 = f_note · `fundamentalPerNote` (1 for tone bars;
    /// for the tubular bells the strike note lies below mode 4, linear)
    Curve fundamentalPerNote;
    /// Ratios f_n/f_1 of bending modes 2 and 3 (linear); above that the spacing of the uniform beam
    Curve ratio2;
    Curve ratio3;
    /// Instead of the curves a fixed list of the ratios (tone field of the steel drum), empty = the curves
    std::vector<double> fixedRatios;
    /// Decay time of the first bending mode without partner, s (log)
    Curve t60S;
    /// Exponent κ of the damping over frequency: ξ_n = ξ_1·(f_n/f_1)^κ (linear; 0 = fixed loss factor)
    Curve dampingExponent;
    /// Mass of the tone bar, kg (log) — modal mass of every mode in the shapes of the uniform beam
    Curve massKg;
    /// First torsional mode relative to f_1 (linear, 0 = none); further ones k·f_t1
    Curve torsionRatio;
    /// Decay time of the torsional modes, s (log)
    Curve torsionT60S;
    /// Support: free–free (tone bar) or cantilever (tongue: Rhodes tine, Wurlitzer, kalimba)
    bool cantilever = false;
    /// Radiation weight of the bending modes over the mode (mode 1 = 1): g_n = n^`radiationExponent` (linear)
    Curve radiationExponent;
    /// --- Partner ---
    PartnerKind partner = PartnerKind::None;
    Curve partnerRatio;   ///< f_r/f_1 (linear)
    Curve partnerXi;            ///< Damping ratio ξ of the partner modes (log)
    Curve couplingPerCritical;   ///< κ/κ_c (linear)
    Curve partnerRadiation;      ///< Radiation weight of the partner against the tone bar (log) — tuned (KS2 a)
    /// the target of the tuned `partnerRadiation` (KS2 a; in IC `setzePartnerAbstrahl(s, note, dB)`): at
    /// `partnerTargetNote` the tone with partner is louder than without by `partnerTargetDb` (RMS of the first 0.5 s at
    /// velocity level −6). The tone reads neither, only the tuner does
    double partnerTargetDb = 15.0;
    int partnerTargetNote = 65;
    /// --- mallet ---
    Excitation excitation = Excitation::Impulse;
    ImpulseExciter mallet;
    Curve strikePosition;       ///< x_s/L (linear)
    Curve transverseOffset;          ///< e/b, the offset from the longitudinal axis (linear)
    double tempoMax = 5.0;      ///< m/s at velocity level 0 (impulse)
    double pluckForceN = 3.0;    ///< N at velocity level 0 (plucking, KA1 a): q_n(0) = F·φ_n/(m·ω_n²), the travel δ =
                                 ///< F/k follows from the stiffness
    int oversampling = 64;
    /// --- damper --- (decision after FRAGEN_KONSOLIDIERT T3b a)
    DamperKind damper = DamperKind::None;
    Curve damperT60S;         ///< Decay time under the damper at full contact pressure (log)
    /// --- motor (only with a tube) --- (decision after FRAGEN_KONSOLIDIERT T2 a)
    bool motor = false;
    double residualOpening = 0.0;  ///< r: the opening when the disc is closed
    double runUpS = 0.5;     ///< how long the motor takes from 0 to the new rotation speed
    /// --- pickup ---
    PickupPoint pickupPoint = PickupPoint::Acoustic;
    Curve pickupPosition;       ///< x/L at the pickup (tip of the tongue: 1)
    double pickupDistanceM = 1e-3;  ///< d: distance (magnetic, electrostatic) or width T of the bell curve (slot)
    double pickupOffsetM = 0.0;   ///< y0: offset of the rest position (magnetic) or operating point (slot)
    double outputReference = 1.0;  ///< the output that is output as 1
    /// --- geometric nonlinearity (steel drum, Deluxe): quadratic coupling of the modes in the ratio 1 : 2
    /// (Thomas, Monteil & Touzé 2014, p. 2: "quadratic terms for 1:2:2 and 1:2:4" — report only): potential
    /// V = c·m·ω_j²·q_i²·q_j/L0 with L0 = 1 mm; c = 0 switches it off (limit 0 until there is a measurement, T8 a) ---
    double quadraticCoupling = 0.0;
    /// --- bow × tone bar (FRAGEN_KONSOLIDIERT T1 a, K4 F-4 a): the friction of class 3 (`gemeinsam/Reibung`) at the
    /// position `bowPosition` (end of the tone bar), expression as a path as there: v_B geometric from `bowVbPp` to
    /// `bowVbFf`; F_B in the geometric middle of the window that the tuner searches on the model per note at pp, mf and ff
    /// (piecewise geometric in between; if a window is missing, the nearest one of the note applies) ---
    bool bow = false;
    double bowPosition = 0.0;      ///< x/L (0 = end of the tone bar)
    double bowMuS = 1.2;         ///< static friction (Galluzzo, hair on gut — transferred, open)
    double bowVbPp = 0.08;       ///< m/s (like class 3, Chudy — transferred, open)
    double bowVbFf = 0.4;
    double bowAttackS = 0.05;    ///< rise and release of the force
    std::array<Curve, 3> bowForceLow, bowForceHigh;  ///< N at pp, mf (v_B = √(v_pp·v_ff)), ff (log) — tuned
    /// bowed only from this note on, struck below it (KS3 a: IC classification C excludes the low register, the
    /// IC test checks the upper register from E♭4 = 63). The tone does not read it, the adapter does
    int bowFrom = 63;
};

/// A switch point of the motor lane: from `timeS` (time in the tone; negative = before the strike) the rotation speed
/// in rev/s.
struct MotorPoint
{
    double timeS = 0.0;
    double rotationSpeed = 0.0;
};

/// What a tone needs.
struct ToneBarStroke
{
    int note = 60;
    double hz = 261.63;
    int velocityLevel = 0;                       ///< velocity level ≤ 0 (dB of the velocity, as in HA3 a)
    std::int64_t damperStart = -1;        ///< from this sample on the damper acts (−1 = never)
    double contactPressure = 1.0;                ///< 0 … 1 (half pedal, SK6 a)
    std::vector<MotorPoint> motor;      ///< passage lane of the rotation speed (empty = motor off, discs open)
    double motorPhaseStart = 0.0;        ///< angle of the discs at the strike, rad (from the time of the note)
    /// deviation of the strike position from the default (passage lane mallet position; decision after
    /// FRAGEN_KONSOLIDIERT T3b a)
    double positionOffset = 0.0;
    /// --- bowed (only with `ToneBarPerformance::bow`) ---
    bool bowed = false;
    double expression = 0.5;             ///< 0 … 1
    double holdS = 1.0;                ///< how long the bow is on
    double bowForceN = 0.0;            ///< > 0: the force directly (for the tuner), otherwise from the window
    double bowVbMS = 0.0;              ///< > 0: v_B directly, otherwise from the expression
    int rate = 48000;
};

/// What happened at the strike.
struct ToneBarMeasurement
{
    double contactS = 0.0;
    double forcePeakN = 0.0;
    int contacts = 0;
    double displacementPeakM = 0.0;  ///< largest displacement at the pickup (only with a pickup)
    // --- bowed ---
    /// the held part of the output (second half of the hold, before reference and fade), if it is longer than
    /// 4800 samples — the tuner measures the pitch (in IC: `playingHz`, `isOscillating`, measured in the core)
    std::vector<double> held;
    double stickShare = 0.0;         ///< share of the samples sticking to the bow (second half of the hold)
};

/// A mode as the tone computes it (for tests and the measurement on the model).
struct ToneBarMode
{
    double hz = 0.0;
    double t60S = 0.0;
    double shape = 0.0;      ///< φ at the strike position
    double pickup = 0.0;  ///< φ at the pickup
    double radiation = 0.0;
    bool torsion = false;
    int partner = -1;       ///< index of the partner mode or −1
};

struct PartnerMode
{
    double hz = 0.0;
    double t60S = 0.0;
    double coupling = 0.0;  ///< κ in 1/s
    double radiation = 0.0;
};

struct ToneBarModes
{
    std::vector<ToneBarMode> toneBar;
    std::vector<PartnerMode> partner;
};

/// The modes at a note, from the curves (the same calculation as in the tone).
[[nodiscard]] ToneBarModes toneBarModes(const ToneBarPerformance& s, const ToneBarStroke& a);

/// How long the tone sounds, until −60 dB of the weakest mode (without damper), at most `maxFrames`.
[[nodiscard]] std::int64_t toneBarTail(const ToneBarPerformance& s, const ToneBarStroke& a, std::int64_t maxFrames);

/// Compute a tone: `frames` mono values, in units of `outputReference`.
void computeToneBarTone(const ToneBarPerformance& s, const ToneBarStroke& a, std::vector<float>& mono, std::int64_t frames,
                   ToneBarMeasurement* measurement = nullptr);

/// Every curve into its limits (limits in IC `modell.md`); an empty one gets the default of the instrument. The table
/// sanitizes with the same limits (`coreType`); in addition rule L11 stays here (κ/κ_c not in 0.95 … 1.05).
void sanitizeToneBarPerformance(ToneBarPerformance& s, const ToneBarPerformance& defaultValue);

// --- the instruments of the class (defaults, `Defaults.cpp`) ---------------------------------------------------
// Without the tuned values (level of the partner, windows of the bow) and without reference: those are computed by the
// tuner (`InstrumentMeasure/StabStimmen`, KS2 a, KS3 a), the reference by `core::normalizeByTable` (IK2-10 a).
[[nodiscard]] ToneBarPerformance buildDefaultMarimba();
[[nodiscard]] ToneBarPerformance buildDefaultXylophone();
[[nodiscard]] ToneBarPerformance buildDefaultVibraphone();
[[nodiscard]] ToneBarPerformance buildDefaultGlockenspiel();
[[nodiscard]] ToneBarPerformance buildDefaultTubularBells();
[[nodiscard]] ToneBarPerformance buildDefaultCelesta();
[[nodiscard]] ToneBarPerformance buildDefaultKalimba();
[[nodiscard]] ToneBarPerformance buildDefaultRhodes();
[[nodiscard]] ToneBarPerformance buildDefaultWurlitzer();
/// Deluxe in IC, not shipped (KS4 a): the tone fields are placeholders (beam instead of shell).
[[nodiscard]] ToneBarPerformance buildDefaultSteelDrum();
/// All ten, in the order of IC `allToneBarPerformances`.
[[nodiscard]] std::vector<ToneBarPerformance> allToneBarPerformances();

}  // namespace lumi::core_models::tonebar
