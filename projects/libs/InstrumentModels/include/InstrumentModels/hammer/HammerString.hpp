/**
 * @file HammerString.hpp
 * @brief InstrumentModels, core `hammerString`: the quantities of the hammer string as curves over the keyboard, their
 *        limits and defaults (Spielweisen_Konzept.md §4.1, stage 31a; HS1 a, HA1 a to HA4 a, HK1 a, HK2 a;
 *        Instrumente_IC_Konzept.md 34d, IK2-2 a, IK2-3 a)
 *
 * The **performance** of the grand piano core (IK2-3 a: the adapter holds the performance of its class). A quantity of
 * the grand piano — inharmonicity, decay time, hammer, damper — is a `Curve` of control points at keys (HA1 a),
 * monotone cubic in between on the scale of the quantity (HK1 a). Until S175 this was in `loop/HammerString.hpp` of the
 * app with a Qt file; the curve is now that of the library (`Curve.hpp`, the same calculation bit for bit).
 *
 * `curveSpecs()` is the one list of the 22 curves: field, name in the file, title, group, unit, scale,
 * limits. Sanitizing, table and file read it; no quantity is written twice.
 *
 * Where evidenced, the defaults come from the literature and from the measurement on *Salamander* (findings S146–S159);
 * every curve carries its evidence level and origin (IK2-4 a). Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"

#include <string_view>
#include <vector>

namespace lumi::core_models::hammer
{

/// The keys of a grand piano as MIDI numbers: A0 to C8. Key n of the literature (1 … 88) is MIDI n + 20.
inline constexpr int kKeyMin = 21;
inline constexpr int kKeyMax = 108;

/// Limits of the strings in the course.
inline constexpr int kCourseMin = 1;
inline constexpr int kCourseMax = 3;

/// The velocity levels at which `impulseSoft` and `impulseLoud` apply (US2 a): the middle of the layers v6–v10 and
/// v12–v16 of Salamander after V1 a (level = −30 + 2·(layer − 1)).
inline constexpr int kImpulseLevelSoft = -16;
inline constexpr int kImpulseLevelLoud = -4;

/// The hammer string: one curve over the keyboard per quantity. The scale, the limits and the unit of every quantity
/// are in `curveSpecs()`.
struct HammerString
{
    /// Inharmonicity B (log): f_k = k·f0·√(1 + B·k²). 1e-6 … 0,1.
    Curve inharmonicity;
    /// Decay (log): the time until the fundamental would have fallen by 60 dB in the first stage, in s. 0.05 … 120.
    /// With one string in the course, the whole decay time.
    Curve decayS;
    /// Late decay (log, HT3 a): the same for the second stage (the antiphase motions of the course), in s, 0.05 … 120;
    /// shorter than *Decay* counts as *Decay*.
    Curve decayLateS;
    /// High decay (log): the decay time of a partial at ten times the frequency of the fundamental, relative to
    /// that of the fundamental, 0.001 … 1. In between the losses grow with the square of the frequency (31b).
    Curve decayHigh;
    /// Strings (linear, rounded): strings in the course, `kCourseMin` … `kCourseMax`.
    Curve course;
    /// Detune (linear): how far apart the outer strings of the course lie, in cents, 0 … 20.
    Curve detuneCent;
    /// Hammer mass (linear), in g, 1 … 30.
    Curve hammerMassG;
    /// Hammer stiffness Q0 (log), in N/mm^p (F = Q0·u^p under slow load, Stulov Eq. 4), 1 … 1e6.
    Curve hammerStiffness;
    /// Hammer exponent p (linear), 1 … 6.
    Curve hammerExponent;
    /// Hammer hysteresis ε (linear, HU3-1 c): the share of the stiffness that the felt relaxes with the time τ — Stulov
    /// 2005 / Stulov & Kartofelev 2009, Eq. 2: F = F0·[u^p − (ε/τ)·∫u^p(ξ)·e^(−(t−ξ)/τ)dξ] with F0 = Q0/(1 − ε); 0 … 0.999.
    Curve hammerHysteresis;
    /// Hammer relaxation τ (log), in µs, 0,01 … 1000.
    Curve hammerRelaxationUs;
    /// Strike position (linear): where the hammer hits, as a share of the string from the agraffe, 0.02 … 0.5.
    Curve strikePosition;
    /// Damper (log): the time until a tone under the damper has fallen by 60 dB, in s, 0.01 … 10.
    Curve damperS;
    /// String length (log): the vibrating length, in m, 0.02 … 8.
    Curve stringLengthM;
    /// String mass (log): the mass per length µ, in g/m, 0.5 … 500.
    Curve stringMassGm;
    /// Longitudinal ratio (linear): the fundamental frequency of the longitudinal oscillation relative to the
    /// fundamental, 5 … 40.
    Curve longitudinalRatio;
    /// Bridge angle (linear, HT4 a): the angle of the string against the plane at the bridge, in degrees, 0 … 10.
    Curve bridgeAngleDegrees;
    /// Polarization angle γ (linear): the first principal direction against the vertical, in degrees, 0 … 90.
    Curve polarizationAngleDegrees;
    /// Polarization detune δ (linear): how much higher the second principal direction lies, in cents, 0 … 20.
    Curve polarizationCent;
    /// Horizontal ratio h (linear, P3-1 a): σ_H = h·σ_V, 0 … 1.
    Curve horizontalRatio;
    /// Strike unevenness, soft (linear): u at a soft strike, 0 … 1 (US2 a).
    Curve impulseSoft;
    /// Strike unevenness, loud (linear): u at a loud strike, 0 … 1.
    Curve impulseLoud;

    /// equal means: the same values (the origin does not count, `Curve::operator==`)
    [[nodiscard]] bool operator==(const HammerString&) const = default;
};

/// A curve of the hammer string with everything that describes it.
struct CurveSpec
{
    Curve HammerString::*field;
    std::string_view name;    ///< in `coreParams` (as in the block `hammerString` up to version 20)
    std::string_view title;   ///< im Creator
    std::string_view group;  ///< Group of the table (§6a)
    std::string_view unit;
    Scale scale;
    double from;
    double to;
};

/// The 22 curves in the order of the table.
[[nodiscard]] const std::vector<CurveSpec>& curveSpecs();

/// The strings in the course at a key: the curve, rounded to an integer (HK1 a).
[[nodiscard]] int courseAt(const HammerString& string, int key);

/// The defaults of a new hammer string (findings S146, S152, S159): hammer after Stulov & Kartofelev 2009 Eq. 9
/// (HU3-1 c); B up to E2 measured on *Salamander*, above after Rigaud Eq. 5; length, mass, longitudinal ratio and
/// strike position from RT-0425 appendix A; Decay, High decay, Detune and Bridge angle measured on *Salamander* through the
/// model (31d-4); from MIDI 51 on decay, detune, the second plane and the impulse from the search 31i-1 (FW1-1 a, S310);
/// Damper after Lehtonen et al. 2009 (FW2 a). Every curve with evidence level and origin.
[[nodiscard]] const HammerString& defaultHammerString();

/// The string of 31d-4, before the search 31i-1: what upright, honky-tonk, CP-70 and the dulcimers start from. They have
/// no soundboard; the curves of the search hold only on the strung soundboard of the grand piano (S310).
[[nodiscard]] const HammerString& familyHammerString();

/// Every curve into its limits (`curveSpecs()`); an empty one gets the default.
void sanitizeHammerString(HammerString& string);

// --- the other instruments of class 1 on this core (34i-1, from IC `VorgabenRest.cpp`) -----------------------

/// Upright (`upright_piano`, KL2 a): the grand piano with truncated bass lengths (Yamaha U1, 46.8″ — report only), heavier
/// strings at equal tension and a larger B (B ∝ 1/L², estimate in the report); the soundboard on the layer
/// (KL3 a). Unmeasured until K18.
[[nodiscard]] HammerString buildDefaultUpright();
/// Honky-tonk (`honky_tonk_piano`): the upright with ±1 Hz at A4 between the outer strings of the course from MIDI 41
/// (tuner practice, report only). Unmeasured.
[[nodiscard]] HammerString buildDefaultHonkytonk();
/// CP-70 (`electric_grand_piano`): the grand piano with one string up to MIDI 42, two above (smem, Modartt — report
/// only); 73 keys E1–E7, no soundboard (the piezo measures the bridge force). Unmeasured for lack of a free recording
/// (IC F-6 b).
[[nodiscard]] HammerString buildDefaultCp70();

/// Chabassier & Durufle, RT-0425, Eq. 2–4 — the quantities of the hammer at key i (1 … 88, i = MIDI − 20): mass in g,
/// exponent p, stiffness K_H in N·m⁻ᵖ and converted Q0 = K_H·10⁻³ᵖ in N/mm^p (HT2 a).
[[nodiscard]] double rtHammerMassG(int i);
[[nodiscard]] double rtHammerExponent(int i);
[[nodiscard]] double rtHammerStiffnessNm(int i);
[[nodiscard]] double rtHammerStiffness(int i);
/// The quantities of the hammer at key n (1 … 88, n = MIDI − 20): mass in g, exponent p, static stiffness Q0 in N/mm^p,
/// hysteresis ε and relaxation τ in µs. Mass, p, τ after Stulov & Kartofelev 2009, Eq. 9 (after Stulov 2005; HU3-1 c);
/// ε and Q0 = F0·(1 − ε) after Kartofelev & Stulov 2014, Eq. 5 and 7 (HS-3 a, S187 — p and τ the same there).
[[nodiscard]] double stulovHammerMassG(int n);
[[nodiscard]] double stulovHammerExponent(int n);
[[nodiscard]] double stulovHammerStiffness(int n);
[[nodiscard]] double stulovHammerHysteresis(int n);
[[nodiscard]] double stulovHammerRelaxationUs(int n);
/// Rigaud, David & Daudet 2011, Eq. 4/5: B at MIDI number m, with the treble bridge of the paper (s_T = 9.26·10⁻²,
/// y_T = −13.64) and the bass bridge `sB`, `yB`.
[[nodiscard]] double rigaudB(int m, double sB, double yB);
/// The bass bridge of the default: read off Fig. 1 of the paper (S146, provisional until 31d).
inline constexpr double kRigaudBassSlope = -0.0618;
inline constexpr double kRigaudBassIntercept = -6.89;

/// How fast the hammer hits at full volume of the note, in m/s (KTH, forte, "about 5 m/s"; Stulov: "not
/// greater than 5 m/s").
inline constexpr double kHammerTempoMax = 5.0;

/// The hammer velocity of a velocity level in m/s: vMax · `velocityFactor(velocityLevel)`.
[[nodiscard]] double hammerTempo(int velocityLevel);

}  // namespace lumi::core_models::hammer
