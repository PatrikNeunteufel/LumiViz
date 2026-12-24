/**
 * @file Reed.hpp
 * @brief InstrumentModels, class 10 free reed: a tone of an accordion, harmonium, melodica or harmonica —
 *        wind × reed with reed chamber (`klassen/Klasse 10 - Durchschlagende Zunge/modell-entwurf.md`; decisions Patrik
 *        2026-10-29: F-1 … F-9 a via FRAGEN_KONSOLIDIERT T1, T2, T3a, T3b, T5, T7, T8, E2)
 *
 * **Reed:** the first bending mode as mass-spring-damper (Millot & Baumann 2007 — report only), displacement y of the
 * tip, rest position y₀ above the slot; force S_r·p₂ with the pressure at the reed p₂ = ½ρ(U/S_u)² (S_r = ½·L·W,
 * open). **Flow** (Puranik & Scavone 2023 Eq. 1–5, checked p. 1811): the chamber (volume V₁) conserves
 * mass — V₁/(ρc²)·ṗ₁ = U_in − U − S_r·ẏ; the flow to the reed is inertial — ρ·(L₂/S₂)·U̇ = p₁ − p₂ with the flow area
 * S_u = W·√((y + y₀)² + a²) (ibid. p. 1812, report only; a the side gap); U_in through the valve (key) from the bellows p₀.
 * The inertia of the flow drives the oscillation ("the inertial effect of the upstream air flow", St. Hilaire after
 * Puranik & Scavone, checked p. 1809). **Output:** ρ/(4π)·dU/dt. Fourfold sampled (like Puranik & Scavone:
 * "4 × 44100 Hz", checked p. 1813).
 *
 * **Algorithm version 2** (34j-6, ZV4 a, S191): the equations as above (from IC, J67), but every quantity of the reed, the
 * channel, the chamber and the valve is a curve over the pitch of the reed (`ReedPerformance`, derivation
 * `docs/modellierung/zunge/2026-11-11_S190_vorgaben_je_taste.md`): IC scaled only the length (∝ 1/√f), so that
 * closing pressure and speaking threshold grew with f² (finding S188). One wind for all keys (ZV2 a): `windMinPa` at
 * expression 0 to `windMaxPa` at 1, geometric; f₀ is tuned at the mean pressure (ZV5 a), the pitch follows the
 * pressure as measured.
 *
 * **Bend** (accordion, melodica; F-2 a, ZV7 a–ZV9 a): the valve opening gets smaller (Adachi et al. 2026 — the
 * pitch falls), downward only; which opening gives which bend is measured by the tuner per key at the mean pressure, and
 * the limit of the key clips it (at higher pressure the same bend gets deeper, as measured).
 * **Courses** (F-4 a): one reed of its own per course, detuned against each other (beating in Hz over the key range,
 * Hergert); the quantities of the reed apply at its own pitch (note plus footage).
 *
 * Taken from IC `rechnung/klassen/10_zunge/` (`4409088`, original under `harvest/`), the calculation verbatim except for
 * the quantities per key; changed (Instrumente_IC_Konzept.md 34j-2, 34j-6, port journal J67, J70): namespace and
 * includes; measuring moves out of the core (IK2-2 a) — `ReedMeasurement` carries the internal quantity `reedTip` and, on
 * request, the displacement, pitch and speaking are measured by `InstrumentMeasure/ZungeStimmen`; `reedOfCourse` names f₀,
 * target and pitch of the reed of a course; the course without a name and the performance without `label` (IK2-9).
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentModels/common/Dynamics.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace lumi::core_models::reed
{

/// A course: footage (semitones against the note) and detune as beating against the base course.
struct Course
{
    int semitones = 0;        ///< 16′ −12, 8′ 0, 4′ +12
    double beatingA4Hz = 0.0;  ///< musette: the beating at A4, rising ∝ √(f/440) over the key range (open)
    double level = 1.0;
};

/// The defaults of an instrument. The curves run over the pitch of the reed (MIDI) and are read
/// logarithmically; outside their control points the edge value applies.
struct ReedPerformance
{
    std::string name;
    int noteMin = 53;
    int noteMax = 93;
    // --- the reed per key ---
    Curve lengthM;          ///< effective length
    Curve widthM;
    Curve arealMass;    ///< mass per effective area ½·L·W in kg/m² (∝ thickness); the mass is this times ½·L·W
    Curve zeta;             ///< damping ratio
    Curve restM;            ///< upward bend (rest opening above the slot)
    Curve sideGapM;     ///< a
    // --- chamber, channel, valve per key ---
    Curve reedChamberM3;
    Curve channelLengthM, channelAreaM2;  ///< L₂, S₂: the inertia of the flow drives the oscillation
    Curve valveAreaM2;               ///< the pallet open
    // --- wind (ZV2 a): one pressure for all keys ---
    double windMinPa = 200.0, windMaxPa = 1600.0;
    std::vector<Course> courses{{0, 0.0, 1.0}};  // 8′
    int bassFrom = 0;                                    ///< notes below: bass side (Stradella, F-5 a); 0 = none
    std::vector<Course> bassCourses;
    double housingLowPassHz = 0.0;                   ///< harmonium/cassotto (open); 0 = without
    bool bendByValve = false;                      ///< ZV7 a: accordion and melodica; otherwise without bend
    Curve naturalFrequencyPerNote;                         ///< f₀ of the reed per note (calculation, tuner)
    /// ZV8 a: the bend per key at the mean pressure — the pitch against open (cents, ≤ 0) at the valve openings
    /// `kBendSteps`; below the limit of the key a step carries the value of the limit
    std::vector<Curve> bendCentPerStep = std::vector<Curve>(7);  // kBendSteps
    Curve bendLimitOpening;  ///< the smallest opening (against open) at which the reed still speaks; 1 = no bend
    Curve bendLimitCent;      ///< the pitch there (cents against open, ≤ 0)
    /// ZV10 a: the strength (expression 0 … 1) at which the key sounds 2, 4 … 20 dB softer than at full strength
    /// (`kStrengthLevels`); it cannot be softer than at strength 0, there 0
    std::vector<Curve> strengthPerLevel = std::vector<Curve>(10);  // kStrengthLevels
    Curve dynamicsDb;  ///< BD3 a (S272): how much softer the key sounds at strength 0 than at 1, dB (`gemeinsam/Dynamik`)
    Curve tailS;  ///< ZV11 a, ZV13 a: the longest release tail after the wind until −60 dB below the loudest position
                  ///< of the note
    double outputReference = 1.0;
};

/// The levels of the curves velocity level → strength (ZV10 a): −2, −4 … −20 dB.
inline constexpr int kStrengthLevels = dynamics::kLevels;
static_assert(kStrengthLevels == 10, "adapt ReedPerformance::strengthPerLevel as well");
[[nodiscard]] constexpr int strengthLevelDb(int k) { return dynamics::velocityLevelDb(k); }  ///< k = 0 … kStrengthLevels − 1
/// Strength and level of a key at a velocity level in dB (ZV10 a, BD3 a; `dynamics::atLevel`): 1 at 0 dB,
/// linear between the tuned levels down to (−dynamics, 0), below that strength 0 and the rest as level; without
/// tuned curves 1 and 1 (the velocity level has no effect).
[[nodiscard]] dynamics::AtLevel levelAt(const ReedPerformance& s, int note, double velocityLevelDb);
/// Only the strength from `levelAt`.
[[nodiscard]] double strengthAt(const ReedPerformance& s, int note, double velocityLevelDb);
/// The release tail of a key after the end of the wind in seconds (ZV11 a); 1 s without a tuned curve.
[[nodiscard]] double tailAt(const ReedPerformance& s, int note);

/// The valve openings of the grid (ZV8 a): 2^(−k/4), k = 1 … 7 (0.84 … 0.30; the lowest limit is at about 0.26).
inline constexpr int kBendSteps = 7;
static_assert(kBendSteps == 7, "adapt ReedPerformance::bendCentPerStep as well");
[[nodiscard]] double bendStep(int k);  ///< k = 0 … kBendSteps − 1

/// The bend of a key, read from the tuned curves: the points (opening, cents) from open to the limit.
struct KeyBend
{
    bool isBending = false;
    std::vector<double> opening;  ///< falling, first 1
    std::vector<double> cent;      ///< first 0
};
[[nodiscard]] KeyBend bendAt(const ReedPerformance& s, int note);
/// The valve opening for a bend in cents (ZV9 a): downward only, clipped at the limit of the key, linear in
/// ln(opening); 1 without bend.
[[nodiscard]] double openingFor(const KeyBend& b, double cent);
/// The same at a note: `openingFor(bendAn(s, note), cent)`.
[[nodiscard]] double valveForCent(const ReedPerformance& s, int note, double cent);

/// The quantities of a reed at its pitch as the core reads them from the curves.
struct ReedAtKey
{
    double length = 0.0, width = 0.0, mass = 0.0;
    double zeta = 0.0, rest = 0.0, gap = 0.0;
    double reedChamber = 0.0, channelLength = 0.0, channelArea = 0.0, valve = 0.0;
};
[[nodiscard]] ReedAtKey reedAt(const ReedPerformance& s, int reedNote);

/// The pressure of the bellows at an expression (0 … 1): `windMinPa` · (`windMaxPa`/`windMinPa`)^e.
[[nodiscard]] double windAt(const ReedPerformance& s, double expression);
/// The mean pressure (expression 0.5) at which tuning is done (ZV5 a).
[[nodiscard]] double windCenter(const ReedPerformance& s);

struct ReedStroke
{
    int note = 60;
    double pressurePa = 0.0;      ///< > 0: the pressure directly (for the tuner); 0 = from the expression
    double expression = 0.5;
    double holdS = 1.0;
    double pitchCent = 0.0;     ///< bend via the valve (ZV7 a, ZV9 a): downward only, over the curve of the key, clipped
    double valveFactor = 0.0;  ///< > 0: the valve opening against open directly (for the tuner); 0 = from `pitchCent`
    double vibratoCent = 0.0;  ///< pressure modulation (bellows or breath vibrato)
    double vibratoHz = 5.0;
    double bellowsChangeS = -1.0;  ///< ≥ 0: pressure dip (F-3 a)
    double level = 1.0;          ///< BD3 a: the factor at the output (the rest of a velocity level below the dynamics
                                 ///< of the key)
    int rate = 48000;
    /// 34j-7 (ZV3 a): the contours over time, in frames from the start of the tone (linear between the points like
    /// `laneValue`); without points the fixed value above applies. `balg`: the direction of the bellows 0/1 — at every
    /// change (the value crosses 0.5) the pressure dips as with `bellowsChangeS`.
    Lane expressionContour, pitchContour, vibratoContour, bellowsContour;
    Lane levelContour;  ///< XB1 a (S296): the rest below the dynamics over time; empty = `level`
};

/// The internal quantity `reedTip`: the peak of the displacement in the second half of the hold; with `displacement` the
/// displacement of the tip per output value (for the tuner, IK2-2 a).
struct ReedMeasurement
{
    double amplitudeRel = 0.0;  ///< peak of the displacement / reed length (Cottingham: ≈ 15 %)
    std::vector<double>* displacement = nullptr;
};

void computeReedTone(const ReedPerformance& s, const ReedStroke& a, std::vector<float>& mono, std::int64_t frames,
                     ReedMeasurement* measurement = nullptr);
/// A single reed with the natural frequency f₀ at the pitch `reedNote` (for the tuner and tests).
void computeOneReed(const ReedPerformance& s, double f0, int reedNote, const ReedStroke& a, std::vector<double>& out, std::int64_t frames,
                     ReedMeasurement* measurement);
/// The reed of a course at a note: f₀ from the tuning, shifted by the beating, the target frequency and the
/// pitch of the reed (the path of `computeReedTone`; the tuner and the tests use it to compute the first reed alone).
struct ReedOfCourse
{
    double f0 = 0.0;
    double hz = 0.0;
    int note = 60;  ///< note plus footage, clamped to the key range — the quantities and f₀ apply there
};
[[nodiscard]] ReedOfCourse reedOfCourse(const ReedPerformance& s, const Course& c, int note);

/// The defaults without tuned values and reference (those are set by `InstrumentTuneTool`).
[[nodiscard]] ReedPerformance buildDefaultAccordion();
[[nodiscard]] ReedPerformance buildDefaultHarmonium();
[[nodiscard]] ReedPerformance buildDefaultMelodica();
[[nodiscard]] ReedPerformance buildDefaultHarmonica();

}  // namespace lumi::core_models::reed
