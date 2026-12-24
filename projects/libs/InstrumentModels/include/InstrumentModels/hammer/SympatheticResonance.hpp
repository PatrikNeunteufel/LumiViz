/**
 * @file SympatheticResonance.hpp
 * @brief InstrumentModels, core `hammerString`: the sympathetic resonance of the undamped strings of the grand piano
 *        through the body (Spielweisen_Konzept.md stage 31e-2; decisions UF8 a, UF9 a, MS1 a, MS2 a; prototype
 *        docs/modellierung/hammer-saite/proben/2026-12-21_S302_mitschwingen_probe.cpp, measurement `…_messung.md`)
 *
 * One-sided after Bank, Zambon & Fontana 2010, without back-reaction on the strings (UF8 a), with the body per bridge
 * point:
 *
 * 1. The bridge force of a key (the tones of the piece, in N) excites the modes of the body at its bridge point.
 * 2. The modes give the displacement at every bridge point. The share of a key's own force on its own string is dropped
 *    — the tone already carries it.
 * 3. Every open string oscillates with its own course modes (`hammerPartialModes`), excited at the moving end. **Trap**:
 *    at the moving end ω² / (ω_k² − ω²) counts per partial, not ω_k² / (ω_k² − ω²) — the static part is dropped
 *    (`staticPart`), otherwise the sympathetic resonance over 88 strings in equal phase would lie 18 dB above the piece.
 * 4. Its bridge force goes through the same modes of the body to the two listening points (pressure in Pa).
 *
 * **Coupling** (MS2 a): per partial at most so strong that the loss through the bridge (from Im of the compliance of the
 * body at the bridge point) does not exceed the whole loss of the first stage of the curves (`limited`); prepared for
 * extension b of UF8 a: the loss is available per partial (`coupling()`) instead of fixed from `decay`.
 *
 * **Rate** (MS2 a): computed at `kSympatheticRate` up to `kSympatheticLimitHz` — the modes of the body and of the strings
 * above are dropped. The forces come in at this rate, the pressure goes out at it; the resampling is done by the
 * caller.
 *
 * **Open** is a string in the stretches that `compute` receives for its key, and always from `undampedFrom` on; the
 * changes apply sample-exactly. A string that has been closed for `rest` (twice its time under the damper, −120 dB)
 * rests: its state becomes zero.
 *
 * **Exact in windows** (MS1 a): The system is linear and depends on time only through the stretches, not on the signal. The
 * responses to the forces of two time sections, each computed on its own with the same stretches, together give the
 * response to both — except for the thresholds at −120 dB: the body of a key computes for another
 * `bodyS` (−120 dB) after its last force, a calculation ends when its pressure stays below −120 dB against its peak for
 * 0.5 s. `reach` tells before computing how far a calculation reaches and which strings it can excite at all — only
 * their stretches determine its result.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentModels/hammer/HammerString.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"  // kDamperSteps

#include <array>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace lumi::core_models::hammer
{

/// The rate of the calculation (MS2 a): 6 kHz (48 kHz divided by 8).
inline constexpr int kSympatheticRate = 6000;
/// The upper limit of the calculation (MS2 a): 5 kHz cost 2.8 times as much at the same level (−9.3 against −9.4 dB).
inline constexpr double kSympatheticLimitHz = 2000.0;
/// The threshold of the calculation in dB below the start (body of a key, rest of a string, end of the calculation).
inline constexpr double kSympatheticThresholdDb = 120.0;

/// The body as the sympathetic resonance needs it: per mode frequency, loss factor η, the shape value perpendicular to
/// the top plate at every bridge point (order `bridgeKeys`, 1/√kg) and the radiation to two listening points (left,
/// right; √kg/m²).
struct SympatheticBody
{
    struct Mode
    {
        double hz = 0.0;
        double loss = 0.0;
        std::vector<double> shape;
        std::array<std::complex<double>, 2> radiation{};
    };
    std::vector<int> bridgeKeys;  ///< the key per bridge point (MIDI)
    std::vector<Mode> modes;      ///< all modes of the file (the coupling counts them all, the calculation goes up to
                                  ///< the limit)
};

/// The force of a key at the bridge: from `start` (samples at the rate of the calculation) one value in N per sample.
struct SympatheticSource
{
    int key = 60;
    std::int64_t start = 0;
    std::vector<float> force;
};

/// A stretch [from, to) in samples in which a string is free — or half free (S306, HP7-4 a): at step s of the damper
/// it sounds with σ + (max(σ, σ_D) − σ) · (1 − s/16)^2.5 (`damperShare`), without the touch of the tone (the
/// sympathetically resonating string is hardly displaced when the damper comes).
struct OpenStretch
{
    std::int64_t from = 0;
    std::int64_t to = 0;
    int velocityLevel = kDamperSteps;  ///< 1 … `kDamperSteps` (free)

    [[nodiscard]] bool operator==(const OpenStretch&) const = default;
};

/// Per key (index key − `kKeyMin`, 88 entries; missing = closed) the stretches, ordered and without overlap.
using OpenStrings = std::vector<std::vector<OpenStretch>>;

/// The coupling of a partial at the bridge (for reports and extension b of UF8 a), losses in 1/s.
struct SympatheticCoupling
{
    int key = 0;
    int partial = 0;
    double hz = 0.0;
    double bridgeLoss = 0.0;   ///< from Im of the compliance of the body at the bridge point, without limit
    double curveLoss = 0.0;  ///< the whole loss of the first stage (the fastest course mode with share > 0.02)
    double factor = 1.0;        ///< how much of the coupling remains after MS2 a (1 = without limit)
};

/// How far a calculation reaches (MS1 a).
struct SympatheticReach
{
    /// it reaches up to here (samples): all excited strings below −120 dB, plus the release tail of the body —
    /// including the strings without a damper (they decay according to their curves, their stretches are fixed)
    std::int64_t end = 0;
    /// the keys with a damper whose strings it can excite (open while the body carries force) — only their stretches
    /// determine the result, and per key only up to `to`
    std::vector<int> keys;
    /// per entry in `keys`: up to here (samples) its string is silent (−120 dB) — after that nothing excites it any
    /// more (after the end of the forces and the release tail of the body the bridge carries no motion from the window)
    std::vector<std::int64_t> to;
};

/// The body and the 88 strings at the rate of the calculation, ready for any number of calculations (from any thread).
class SympatheticResonance
{
public:
    /// `stringIndex` the curves of the grand piano, `undampedFrom` the first key without a damper, `body` with 88
    /// bridge points or fewer (a key without a bridge point does not couple). `limited` after MS2 a (without: the
    /// coupling from the body).
    SympatheticResonance(const HammerString& stringIndex, int undampedFrom, const SympatheticBody& body, int rate = kSympatheticRate,
                 double limitHz = kSympatheticLimitHz, bool limited = true, const Bridge* bridge = nullptr);

    /// The pressure at the two listening points (Pa, interleaved left/right) in response to the forces `sources` with
    /// the stretches `open`, at most `maximum` samples; ends earlier when the forces are over and the pressure stays
    /// `silenceDb` (default 120 dB) below its peak for 0.5 s. Empty without force.
    [[nodiscard]] std::vector<float> compute(const std::vector<SympatheticSource>& sources, const OpenStrings& open,
                                            std::int64_t maximum, double silenceDb = kSympatheticThresholdDb) const;
    /// Cross-check: the forces themselves through the modes of the body up to the limit to the listening points
    /// (without strings).
    [[nodiscard]] std::vector<float> throughBody(const std::vector<SympatheticSource>& sources, std::int64_t frames) const;

    /// How far a calculation reaches whose forces end at `forceEnd` (samples), with the stretches `open` (see
    /// `SympatheticReach`): per excited string its level from the end of the excitation on — open it falls with its time
    /// `ringS`, closed with the faster of `damperS` and `ringS`, at a step in between — down to `belowDb` (default −120
    /// dB); the latest plus `bodyS`.
    [[nodiscard]] SympatheticReach reach(const OpenStrings& open, std::int64_t forceEnd,
                                                  double belowDb = kSympatheticThresholdDb) const;

    [[nodiscard]] int rate() const { return m_rate; }
    [[nodiscard]] int undampedFrom() const { return m_undampedFrom; }
    [[nodiscard]] int bodyModes() const { return m_m; }
    [[nodiscard]] std::size_t stringModes() const { return m_sr.size(); }
    /// The time until −60 dB under the damper (`damperS` of the curves), s.
    [[nodiscard]] double damperS(int key) const;
    /// The time until −60 dB of the open string (its slowest course mode with share > 0.02 up to the limit), s; 0 =
    /// without a partial.
    [[nodiscard]] double ringS(int key) const;
    /// The time until −120 dB of the slowest body mode up to the limit, s.
    [[nodiscard]] double bodyS() const { return m_bodyS; }
    /// Per partial up to the limit the coupling at the bridge.
    [[nodiscard]] const std::vector<SympatheticCoupling>& coupling() const { return m_coupling; }

private:
    /// The poles and the response to a static displacement at a step between closed and free (per calculation on demand).
    struct StepPoles
    {
        std::vector<float> re, im, staticPart;
    };
    [[nodiscard]] StepPoles polesAt(int velocityLevel) const;

    int m_rate = kSympatheticRate;
    int m_undampedFrom = 89;
    int m_m = 0;                       ///< Modes of the body up to the limit
    std::vector<float> m_phi;          ///< [mode][key − 21]
    std::vector<float> m_pr, m_pi, m_in, m_w2;
    std::array<std::vector<float>, 2> m_gr, m_gi;
    std::vector<int> m_from;             ///< the range of its modes per string (89 entries)
    std::vector<float> m_sr, m_si, m_dr, m_di, m_cr, m_ci;
    std::vector<std::complex<double>> m_lambda, m_input;  ///< λ per mode and the exact coupling — for `polesAt`
    std::vector<float> m_static;     ///< per string the response to a static displacement (is subtracted)
    std::vector<double> m_damperS, m_ringS;
    double m_bodyS = 0.0;
    std::int64_t m_bodyTicks = 0;   ///< `bodyS` in samples
    std::vector<std::int64_t> m_restTicks;  ///< per string: closed for this long, then it rests (2 · `damperS`)
    std::vector<SympatheticCoupling> m_coupling;
};

}  // namespace lumi::core_models::hammer
