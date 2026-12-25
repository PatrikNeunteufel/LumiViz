/**
 * @file StruckString.hpp
 * @brief InstrumentModels, core `struckString` (34i-3, KL1 a; taken from IC
 *        `rechnung/klassen/01_hammer_saite/StruckString.hpp`, `bb7e6d6`, verbatim except for includes, namespace and
 *        the key range when sanitizing, KL4-1 a): a second string core for the instruments that the core of the grand
 *        piano does not support —
 *        **clavinet** (tangent: impulse and clamp, release to the whole string), **hammered dulcimer** and **cimbalom**
 *        (course of up to five strings, string divided 3 : 2 by the middle bridge, mallets)
 *        (`klassen/Klasse 1 - Hammer-Saite/modell-entwurf.md` §2.4, §2.5; decisions F-1 a, F-3 a, F-4-1 a, F-6 b)
 *
 * **String** as in the model it follows (`HammerTone`): per partial k the modes of the course in two planes from
 * `planeModes` (Bank 2010, eigensolver `InstrumentCore/EigenDecomposition`), f_k = k·f0·√(1 + B·k²),
 * two stages σ_early/σ_late, losses σ_k = σ_1·(1 + high·((f_k/f_1)² − 1)) (`decayHigh` as there:
 * T60 at 10·f_1 against T60 at f_1).
 *
 * **Tangent** (F-3 a, own excitation in SF10 a): the tangent strikes the string and holds it against the anvil
 * ("strikes the string and traps it against a metal stud … for the duration of the note, splitting the string into
 * speaking and nonspeaking parts", Gabrielli et al. 2013 p. 4, checked in IC Session 1). Computed as a moving end
 * of the sounding part: y = h(t)·(1 − x/L_s) + Σ q_k sin(kπx/L_s), the modes driven by −(2/(kπ))·ḧ(t); h(t) a
 * cosine rise to the travel d in the time d/v (v = key velocity "1 to 4 m/s", Gabrielli p. 11,
 * checked). **Deviation from the design:** no contact law of the rubber tip (Q0, p open; Gabrielli too uses
 * a fitted pulse) — the rise is the shape of the pulse, its duration follows from v. **Release:** displacement
 * and velocity of the sounding part (with the silent part as a straight line to the height h) are projected onto the
 * modes of the whole string, L_whole = L_s·2^(3/12) ("the pitch decrease after release is three semitones for the whole
 * keyboard", p. 6, checked), with the damping of the yarn winding. The **aftertouch** is a pitch that only goes up
 * with a **limit of 0 cents** until there is a measurement (F-4-1 a), the **damper slider** a continuous passage lane 0
 * … 1. Pickup: two electromagnetic pickups (velocity of the string at two positions; placements after Remaggi 2012 —
 * report only; the 4th-order characteristic curve, Gabrielli Tab. 2, is open), **since S183 (CL1 a) weighted with the
 * diameter of the string, ∝ d²**: at equal velocity the .032″ bass string gives 22 dB more than the .009″ treble string
 * — without that the level rose with f, 22 LU over five octaves (derivation
 * `docs/modellierung/anbindung-ic/2026-11-09_S183_vorgaben_je_taste.md` §4). For this the string carries its diameter
 * (`diameterMm`) instead of the mass per meter.
 *
 * **Middle bridge** (dulcimer, cimbalom): the bridge divides the course 3 : 2 ("the middle bridge splits string
 * courses into a length ratio of 3:2", Peterson 1994, report only) — the struck section and the other one with the
 * frequency ratio L_a/L_b; where a partial of one falls on one of the other (at 3 : 2 every third of the long one
 * on every second of the short one), both couple through the bridge (pair as in `InstrumentCore/Modal` `pairStep`,
 * the coupling as a loss at the bridge −σ_V as in the course of the model it follows). **Sympathetic resonance
 * of the other courses** (permanent without dampers, Deluxe, per clip after T2 a / K2 F-3 a): with
 * `StringStroke::sympatheticResonance` the strongest mode of every partial couples to the nearest mode of another
 * course (all notes of the key range, one section each) if it lies equal within 0.5 % — as at the middle bridge,
 * coupling `sympatheticCoupling`·σ_early. If the mode already has a partner at the middle bridge, the step is split per
 * sample (first the pair at the middle bridge exactly, then the coupling alone; error O(Δt²·c·σ)). Because everything
 * is linear,
 * a clip is the sum of its notes with sympathetic resonance (`computeStringClip`).
 *
 * Pure C++, deterministic.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/Modal.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace lumi::core_models::struckstring
{

/// The possible key range of all instruments of the core (the table, KS1 a): A0 … C8. The curves are aligned to it
/// (KL4-1 a); the key range of an instrument (`noteMin`/`noteMax`) does not move any control points.
inline constexpr int kStringKeyRangeMin = 21;
inline constexpr int kStringKeyRangeMax = 108;

enum class Excitation
{
    Mallet,  ///< Impulse (dulcimer, cimbalom)
    Tangent,   ///< Impulse and clamp (clavinet)
};

/// The choice of pickups on the clavinet (Gabrielli & Välimäki, ICMC 2011 p. 3: "selected individually, summed, …
/// summed in counter-phase"; Gabrielli et al. 2013 p. 3: "sums of pickup signals in phase or in anti-phase").
enum class PickupSelection
{
    Both,       ///< summed in phase
    Bridge,        ///< only the pickup at the bridge (`pickupPositions[0]`)
    Middle,       ///< only the middle one (`pickupPositions[1]`)
    OutOfPhase,  ///< bridge minus middle
};

enum class PickupPoint
{
    Bridge,        ///< the force at the bridge (like the grand piano)
    Magnetic,  ///< velocity at the pickups (clavinet)
};

struct StringPerformance
{
    std::string name;
    int noteMin = 36;
    int noteMax = 96;
    Curve lengthM;          ///< sounding length (log)
    /// Diameter of the string, mm (log; CL1 a, S183 — instead of the mass per meter): μ = ρ_steel·π·d²/4, and the magnetic
    /// pickup sees the string with its volume, weight ∝ d² (dipole moment of the string ∝ volume; Horton & Moore 2009)
    Curve diameterMm;
    Curve inharmonicity;  ///< B (log)
    Curve t60S;             ///< first stage at the first partial (log)
    Curve t60LateS;        ///< second stage (log); shorter than t60S counts as t60S
    Curve decayHigh;      ///< T60(10·f_1)/T60(f_1) (log)
    Curve course;             ///< strings per course 1 … 5 (linear, rounded)
    Curve detuneCent;  ///< outer strings of the course (linear)
    Curve polarizationAngleDegrees;  ///< γ (linear)
    Curve polarizationCent;        ///< δ (linear)
    Curve horizontalRatio;    ///< h (linear)
    Curve strikePosition;   ///< x/L of the sounding part, from its end at the tangent or at the bridge (linear)
    // --- excitation ---
    Excitation excitation = Excitation::Mallet;
    ImpulseExciter mallet;
    double tempoMax = 4.0;      ///< m/s at velocity level 0
    int oversampling = 16;
    double tangentTravelMm = 1.0; ///< d: how far the tangent pushes the string (open)
    // --- middle bridge ---
    double bridgeDivision = 0.0;   ///< L_a/L_whole of the struck section (0 = no middle bridge)
    /// coupling of the two sections at the middle bridge as a share of σ_early of the partial (open)
    double centerBridgeCoupling = 0.5;
    /// sympathetic resonance of the other courses (Deluxe, per clip): on/off, and the coupling as at the middle bridge
    /// (open)
    bool sympatheticResonance = false;
    double sympatheticCoupling = 0.5;
    // --- damper, clavinet ---
    Curve damperT60S;         ///< (log)
    bool damper = true;
    double wholePerSounding = 1.0;  ///< L_whole/L_s (clavinet 2^(3/12))
    Curve yarnT60S;             ///< T60 of the whole string after the release (yarn) (log)
    Curve sliderT60S;         ///< T60 under the damper slider in position 1 (log)
    double keyPressureLimitCent = 0.0;  ///< F-4-1 a: 0 until there is a measurement
    // --- pickup ---
    PickupPoint pickupPoint = PickupPoint::Bridge;
    std::vector<double> pickupPositions;  ///< x/L_s of the pickups (from the end at the bridge)
    /// The amplifier without tone switches: low shelf −3 dB at 130 Hz, high shelf +3 dB at 4 kHz (Gabrielli et al.
    /// 2013 p. 6, checked — read as second-order shelf filters with S = 1, open); off = without
    bool amplifier = false;
    double outputReference = 1.0;
    std::string label = "ungemessen";
};

struct StringStroke
{
    int note = 60;
    double hz = 261.63;
    int velocityLevel = 0;
    std::int64_t hold = 48000;   ///< this many samples until the release
    bool damped = true;         ///< does a damper act after the release (pedal not pressed)?
    double slider = 0.0;         ///< damper slider 0 … 1 (clavinet, passage lane)
    double keyPressureCent = 0.0;  ///< pitch upward from the pressure on the key, clipped at the limit
    bool sympatheticResonance = false;     ///< the other courses resonate (only with
                                           ///< `StringPerformance::sympatheticResonance`; per clip)
    PickupSelection pickupSelection = PickupSelection::Both;  ///< switch of the pickups (passage lane)
    int rate = 48000;
};

struct StringMeasurement
{
    double contactS = 0.0;
    double forcePeakN = 0.0;
    double hzAfterRelease = 0.0;  ///< clavinet: the first partial of the whole string
};

/// How long the tone sounds after the release (−60 dB), at most `maxFrames`.
[[nodiscard]] std::int64_t stringTail(const StringPerformance& s, const StringStroke& a, std::int64_t maxFrames);

void computeStringTone(const StringPerformance& s, const StringStroke& a, std::vector<float>& mono, std::int64_t frames,
                     StringMeasurement* measurement = nullptr);

/// A note of a clip: struck from `abS` on.
struct StringClipNote
{
    double fromS = 0.0;
    StringStroke stroke;
};

/// Compute the clip: per note the tone with sympathetic resonance, summed with time offsets (linear — the superposition
/// is exact).
void computeStringClip(const StringPerformance& s, const std::vector<StringClipNote>& notes, std::vector<float>& mono, std::int64_t frames);

/// Every curve into its limits.
void sanitizeStringPerformance(StringPerformance& s, const StringPerformance& defaultValue);

[[nodiscard]] StringPerformance buildDefaultClavinet();
[[nodiscard]] StringPerformance buildDefaultDulcimer();
[[nodiscard]] StringPerformance buildDefaultCimbalom();

}  // namespace lumi::core_models::struckstring
