/**
 * @file Loop.hpp
 * @brief InstrumentModels, core `pluckedString` algorithm version 2: the string loop of a note at its bridge points
 *        (Instrumente_IC_Konzept.md GZ5 a, GZ5-1 a, ZU1 a, UL3 a, GZ8 a, DSP1 a; work sequence 34k-7d-4 (a), 7d-5;
 *        derivation `docs/modellierung/gezupfte-saite/2026-11-18_S205_herleitung.md`)
 *
 * What the reference of the test bench (`proben/2026-11-26_S222_bezug_zupf.py`, `werte/zupf_pruefstand.txt`) computes
 * in closed form per frequency is computed here sample by sample like the candidate S200
 * (`proben/2026-11-16_S200_zeitbereich_kandidat.py`) — since SU1 a (S225) at 96 kHz (`kLoopRate`), the force back at
 * the sample rate of the core (`kCoreRate`, 48 kHz) as every second value: source and loop carry nothing above 24 kHz
 * (the band limit of the source, VL5 a, above it −120 dB; the loop is linear). At 48 kHz the "foh" bridge fell off
 * 0.5–1.2 dB too little above 8 kHz — harpsichord 84 +0.066 LU, high partials 11.5 % too slow
 * (`proben/2026-11-28_S225_steg_zaehler.txt`):
 *
 * - **Source** (ZU1 a): the wave that the pluck feeds in at the bridge, per string exactly from the frequency response
 *   and brought into samples with an FFT (`sourceInTick`, like `source` of the reference): force step F0 = T d L / (x_p
 *   (L − x_p)), finger width as a Gaussian low-pass, tilt per velocity level without level change with the magnitude
 *   10^(level k lb(f / 1 kHz) / 20) (GZ6 a; the level is carried by d), causal as a minimum-phase filter (VL2 a)
 *   together with the band limit (VL5 a: 1 to 20 kHz, above it to −120 dB; `causalSourceFilter`), on the harp the
 *   velocity at the detachment as a distributed force impulse over the triangle; the angle splits it between the two
 *   polarizations (vertical cos, parallel sin). Computed on the straight line ω − i s₀ with an FFT of fixed length (VL3
 *   a: 2¹⁸ values, s₀ · duration = 8 as on the test bench, the first half is used), the tone starts after `preRoll`
 *   (what lies before the release — pre-ringing of the band limit, VL1 — falls into it).
 * - **Round trip** bridge → nut → bridge: per string and polarization the round-trip filter
 *   (`roundTrip::RoundTripFilter`, UL3 a; from the table of the core, the term tuned at the fundamental), with the
 *   integer delay N ≥ 1 as a ring buffer: v⁺[n] = g[n] − (H ∗ (u − v⁺))[n].
 * - **Bridge** (GZ5 a): the modes of the body file (`Bridge::modes`, the shape value of the bridge point vertical φ cos
 *   α, parallel φ sin α), discretized "exact for piecewise linear force" (`moden_diskret` "foh" of the candidate:
 *   z[n] = pole z[n−1] + B1 (e F)[n−1] + B0 (e F)[n], u = Re Σ e z), plus the **damper** above 5 kHz (GZ5-1 a) as seven
 *   broad modes (Q 1.5; centers 6 … 23 kHz) only vertical, the weights φ² ≥ 0 fitted by NNLS to Re Y = n(f) φ_rms² / 4
 *   (`damperAt`, like `damper` of the reference). The **pass-through** B0 makes the bridge solvable in one step:
 *   (I + M Z) u = u_free + 2 M Z v⁺ with M = Σ Re B0 e eᵀ and Z = diag(√(T m)) per string and polarization, equal to
 *   F = Z A (2 v⁺ − u_free) with A = (I + M Z)⁻¹.
 * - **Several bridge points** (34k-7d-5, GZ8 a): the modes of the file couple them, the damper sits at every point on
 *   its own (the dense modes are independent from point to point). The pass-through goes over all points at once (DSP1 a;
 *   solved only per point the bridge would not be passive, `proben/2026-11-30_S227_durchgriff_punkte.txt`). A sympathetic
 *   string (`plucked` false) has no source. LS3-2 a / LS3-2-1 a (S254): at a bridge point where no string is
 *   plucked, only the modes up to `sympatheticToHz` couple — the shape values above are zero (also in the
 *   pass-through), the mode step skips them (the modes of the file ascend by frequency; otherwise the row stays long
 *   and computes zeros as well). Without a limit bit for bit as before.
 * - **End of the note** (ZN1 a): a damper at the nut — the same building block as the buff stop (GZ11 a). A resistance
 *   R close to the nut (R ≫ Z₀) reflects the wave with (R − Z₀) / (R + Z₀) instead of 1, equally for all partials
 *   (derivation §7); here as a conductance G = 1/R, driven linearly from 0 to `damperConductance` over `damperRamp`
 *   frames from `damperStart` on, factor (1 − Z₀ G) / (1 + Z₀ G) on the returning wave. `conductanceForDecay` gives the
 *   conductance with which the string falls by 60 dB over the ramp.
 * - **Buff stop** (34k-7d-6; GZ11 a): a damper R at the distance a from the nut (40 N s/m, 0.5 mm). The piece behind it
 *   is short against every wave, a spring K = T / a; the reflection at the nut per sample is ρ = F(z) A(z) z^m with
 *   F = ((z₀ − R) s − K) / ((z₀ + R) s + K), bilinear (passive for every R ≥ 0), and the advance by Δ = 2 a f_s / c
 *   samples:
 *   the ring shorter by m = ⌊Δ + 0.3⌋ + 1 samples, the remainder m − Δ a 1st-order all-pass. |F| ≤ 1, |A| = 1 — the loop stays
 *   as passive as without (the tipping point of GZ11 a, ZN1 a does not occur; against the closed-form nut ≤ 0.02 LU,
 *   `proben/2026-11-30_S228_lautenzug_takt.txt`). The source carries the closed-form reflection (`nutAt`).
 * - **Key impulse** (34k-7d-6; GZ10 a, KQ30 a): a force impulse perpendicular to the soundboard at the first bridge
 *   point, a Gaussian around `preRoll`. It moves the bridge to which the strings are attached: u = u_free + M (Z w +
 *   f), hence F = Z A (2 v⁺ − u_free − M f); the soundboard carries F + f (against the simple sum at the listening
 *   point ≤ 0.06 LU, `proben/2026-11-30_S228_tastenstoss_kopplung.txt`).
 * - **Points in the ring** (34k-8d, ZG7 a; palm mute): the ring of a string divided at points close to the bridge
 *   (`RingPoint`) — per piece up to the last point an outward and a return path of pure delay, at every point the
 *   scattering of a resistance, behind it the ring with the round-trip filter, shorter by twice the distance of the
 *   last point. The source feeds in there, earlier by that distance; what the return path carries arrives at the
 *   bridge. Without points bit for bit as before.
 * - **Slide** (34k-8d-4, ZG8 a, GW1 a, GW2 a): per slide a resistance at the string end over the glide duration (at
 *   least one round trip), a sin² bell, its peak such that the energy of the wave falls by the loss
 *   (`PlacementRun::GlideWindow`); without frets the returning wave carries exp(m(t) − m(t − N)) per round trip (E / ω
 *   stays, `PlacementRun::glideMeasure`), and with smooth lengthening no piece rests. Without a slide bit for bit as
 *   before.
 * - **Output**: the bridge force per bridge point (including the key impulse); the core outputs the one perpendicular
 *   to the top plate (GZ5 a).
 *
 * Several strings of a course are attached to the same bridge point and couple through it.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/HandPath.hpp"
#include "InstrumentCore/Bridge.hpp"
#include "InstrumentModels/common/RoundTrip.hpp"

#include <array>
#include <complex>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace lumi::core_models::pluck
{

/// The core's rate to the outside (job, note frames, output).
inline constexpr double kCoreRate = 48000.0;
/// The loop rate (SU1 a): source, round trip, bridge and damper.
inline constexpr double kLoopRate = roundtrip::kRate;
/// This many loop ticks per core tick.
inline constexpr std::size_t kOversampling = static_cast<std::size_t>(kLoopRate / kCoreRate);
static_assert(static_cast<double>(kOversampling) * kCoreRate == kLoopRate, "the loop rate is a multiple of the core rate");
/// The FFT of the source (VL3 a): always this many values (5.46 s), of which the first half is used.
inline constexpr std::size_t kSourceLength = (std::size_t{1} << 18) * kOversampling;
/// The line ω − i s₀ of the source, 1/s: s₀ · duration = 8 as on the test bench (4 s · 2 1/s), VL3 a.
inline constexpr double kSourceS0 = 8.0 * kLoopRate / static_cast<double>(kSourceLength);
/// The grid of the real axis on which the source filter becomes causal (VL2 a, like `NFEIN` of the reference: 2²¹ at 48
/// kHz, the same resolution in Hz).
inline constexpr std::size_t kTiltFine = (std::size_t{1} << 21) * kOversampling;
/// The band limit of the source (VL5 a): magnitude 1 up to here, above that down to the floor with a half cosine until
/// kBandStop (as the reference does up to f_s / 2 at 48 kHz), above that the floor.
inline constexpr double kBandPass = 20000.0;
inline constexpr double kBandStop = kCoreRate / 2.0;
inline constexpr double kBandFloorDb = -120.0;
/// The centers of the damper's broad modes (GZ5-1 a), Hz, and their loss factor (Q 1.5).
inline constexpr std::array<double, 7> kDamperCenters = {6000.0, 7500.0, 9500.0, 12000.0, 15000.0, 19000.0, 23000.0};
inline constexpr double kDamperLoss = 1.0 / 1.5;

/// The pluck of a note (the same on all strings of a course).
struct PluckSpec
{
    double place = 0.16;          ///< x_p, m from the bridge
    double displacement = 0.004;  ///< d, m
    double angleDegrees = 30.0;   ///< against the normal of the top plate
    double width = 0.0075;     ///< finger width, m (Gaussian low-pass)
    double tempo = 0.0;         ///< velocity at release, m/s (harp; 0 = none)
    double tilt = 0.0;       ///< velocity level in dB (≤ 0) for the tilt per octave (GZ6 a); 0 = none
    double tiltPerLevel = 0.0;          ///< k: dB per octave around 1 kHz per dB of velocity level (guitar, lute, oud
                                        ///< 0.16; harp, harpsichord 0)
    /// 34k-8d-2 (ZG5 a): for a flageolet the partial n ≥ 2 — the source is then the n images of the pluck force (±F₀ /
    /// n at the places x_p + 2 L m / n of the odd continuation, `flageoletImages`): exactly the partials with a node at
    /// the finger
    int partial = 1;
    double fingertipWidth = 0.0;         ///< width of the fingertip, m: Gaussian low-pass of the images like the finger
                                         ///< width (ZG5 a (3))
    /// 34k-8d-3 (ZG8 a): hammer-on and tapping — instead of the pluck the string end moves by `endHeight` (h, m)
    /// towards the top plate within h / v (`endTempo`, v in m/s; 0 = a pluck). The source is the velocity of the end
    /// that travels to the bridge: g = v_end e^(−i k L) with v_end = −h (1 − e^(−i ω τ)) / (i ω τ), τ = h / v, and the
    /// source filter (derivation §10a), vertical
    double endHeight = 0.0;
    double endTempo = 0.0;
};

/// 34k-8d-2 (ZG5 a): the projection of a force at `place` onto the partials with a node at L / n (from the nut) — the mean
/// over the n shifts by 2 L / n of the odd, 2 L-periodic continuation: n forces ±1 / n at the mirrored places (place
/// from the bridge, weight). The modes of the string with fixed ends are sin(j π x / L), those of the stiff one too:
/// this holds exactly.
[[nodiscard]] std::vector<std::pair<double, double>> flageoletImages(double place, double length, int partial);

/// 34k-8c (ZG3 b): for this many loop ticks one round-trip filter of a string with changing placement is valid (0.25 ms).
inline constexpr long long kPlacementStep = 24;
/// The placement grid on which `PlacementRun` precomputes the delay of the term (semitones): at 1/8 the delay between the
/// grid points was up to 0.0103 cents off `filterAn`, at 1/16 a quarter of that (UL2 a: fundamental ±0.1 cents).
inline constexpr double kPlacementGrid = 0.0625;
/// The loop rounds the placement to this many parts of a semitone and remembers the filter per rounded placement (a vibrato
/// keeps returning to the same ones): at most 0.05 cents of rounding.
inline constexpr double kPlacementParts = 1024.0;

/// 34k-8c (ZG3 b, GZ9 a): the placement of a fretted string of the set over time — legato, slide, bend, vibrato from the
/// `HandPath` as an equivalent length — and its round-trip filter at each placement: chain and loss from the table (for
/// this the placement is held within 0 … frets), the term at fundamental and delay, which `termTargetAtFundamental`
/// precomputes on a grid of `kPlacementGrid` semitones, linear in between (exactly `filterAn` at the grid points).
class PlacementRun
{
public:
    /// 34k-8d-4 (ZG8 a, GW1 a): a slide as a resistance at the string end over its glide duration — in the loop ticks
    /// [`from`, `to`) the bell a(t) = `peak` · sin²(π (t − from) / (to − from)), and on the returning wave the factor
    /// (1 − a) / (1 + a) (a = z₀ G as at the end of the note, ZN1 a). `peak` is chosen so that the energy of the wave
    /// afterwards, averaged over its phase, falls by `slideLossDb`: 10 lg ⟨Π_k r(t_k)²⟩ over the passes t_k of one
    /// position at the end (distance N = f_s / f₁ at the placement); for long windows equal to the sum over the round
    /// trips. At most `kGlidePeakMax` (then `reached` is false).
    struct GlideWindow
    {
        long long from = 0;
        long long to = 0;
        double peak = 0.0;
        bool reached = true;
    };
    static constexpr double kGlidePeakMax = 0.999;

    /// `placementStart`: the placement at the onset (semitones above the open string, with the offset of a detuned course);
    /// `preRollFrames`: the tone sets in this many frames (core rate) after the start of the note — the path runs from
    /// there; `slideLossDb`: the loss per slide (34k-8d-4; 0 = none, as up to 34k-8d-3).
    PlacementRun(roundtrip::StringTable table, roundtrip::StringValues values, double placementStart, HandPath path, long long preRollFrames,
             double slideLossDb = 0.0);

    /// Is the run valid (every grid point has a fundamental and a term)?
    [[nodiscard]] bool valid() const { return m_valid; }
    /// The placement at the loop tick `tick`.
    [[nodiscard]] double placementAt(long long tick) const;
    /// 34k-8d-3: the fretted placement at tick `tick` — the hand without bend and lanes (a shorter placement means the
    /// string really gets longer; a bend changes the tension, not the length).
    [[nodiscard]] double gripAt(long long tick) const;
    /// The filter at the placement (the placement held within the grid); `std::nullopt` if the term does not fit.
    [[nodiscard]] std::optional<roundtrip::RoundTripFilter> filterAn(double placement) const;
    /// The largest integer delay that occurs (the ring has to hold it).
    [[nodiscard]] int maxDelay() const { return m_maxDelay; }
    /// The length at the placement, m.
    [[nodiscard]] double lengthAt(double placement) const;

    /// 34k-8d-4: the slides as a resistance at the string end (see `GlideWindow`), in the order of the path.
    [[nodiscard]] const std::vector<GlideWindow>& glideWindows() const { return m_glides; }
    /// a(t) at tick `tick` (0 outside all windows).
    [[nodiscard]] double glideDamping(long long tick) const;
    /// 34k-8d-4 (ZG8 a; derivation §10a): if the hand glides smoothly (no frets), each partial keeps E / ω (Pakarinen
    /// et al. 2005) and the velocity grows as 1 / L. The measure m(t) = Σ ln(L before the slide / L(t)), only over
    /// gliding sections (a legato jumps, a bend changes the tension); the returning wave carries exp(m(t) − m(t − N))
    /// per round trip — over the round trips exactly L before / L after. With frets and without a slide 0.
    [[nodiscard]] double glideMeasure(long long tick) const;
    /// Does `glideMeasure` act anywhere (fretless and at least one slide)?
    [[nodiscard]] bool glidesSmoothly() const { return m_smooth; }
    /// Does the hand glide smoothly at tick `tick` (fretless, within a slide)? Then no new piece is at rest while the
    /// string gets longer — the wave is stretched at the end (the ring reads old ticks once more) and `glideMeasure`
    /// carries the level; the rest applies to jumps (pull-off, legato, fret). `proben/2026-12-04_S236_slide_glatt.txt`:
    /// this way against the string with a moving end after d'Alembert ≤ 0.11 dB up to 7 semitones, with rest and factor
    /// together doubled downward (−6.30 instead of −3.51 dB).
    [[nodiscard]] bool glidesSmoothlyAt(long long tick) const;
    /// The round trip at tick `tick` in loop ticks: f_s / f₁ at the placement (per `kPlacementStep` ticks). Not the
    /// delay of the ring — the remainder of the round trip is carried by the term and chain of the filter. f₁ from the
    /// grid of the terms, linear in between (UB1 a, S238: the way the term is tuned; the exact fundamental per block
    /// cost up to 156 % of real time on the smooth slide).
    [[nodiscard]] double roundTripAt(long long tick) const;

private:
    /// The frame of the path at the loop tick (0 before the onset).
    [[nodiscard]] long long frameAt(long long tick) const;

    roundtrip::StringTable m_table;
    roundtrip::StringValues m_values;
    double m_start = 0.0;
    HandPath m_path;
    long long m_preRoll = 0;
    std::vector<GlideWindow> m_glides;
    bool m_smooth = false;
    double m_from = 0.0;  ///< the first point of the grid
    std::vector<roundtrip::TermTarget> m_targets;
    int m_maxDelay = 0;
    bool m_valid = false;
};

/// 34k-8d (ZG7 a): a point in the ring close to the bridge — the hand as a resistance R on the string. The wave travels
/// from the bridge to the last point as a pure delay on whole ticks (without dispersion and loss); at each point it
/// returns with −ρ / (2 + ρ) and passes with 2 / (2 + ρ) (Pakarinen 2005; derivation §10a); the rest of the ring
/// carries the whole round-trip filter, so without resistance the round trip stays exactly that of the string. The
/// pluck source feeds in behind the last point.
struct RingPoint
{
    std::size_t ticks = 1;  ///< distance from the bridge in loop ticks (one way), strictly increasing, ≥ 1
    double rho = 0.0;       ///< ρ = R / z₀ (≥ 0)
};

/// 34k-8d-3 (ZG8 a; derivation §10a, `proben/2026-12-03_S234_legato_sprung.py`): the string gets longer (pull-off, a slide
/// downward) — the new piece is at rest. In the ring (`ring`, written at `position`, read `old` ticks behind it) it lies in
/// the middle, where the wave turns around at the end: the older `old` / 2 ticks move back by `fresh` − `old`, zero in
/// between; afterwards reading happens `fresh` ticks behind. Without this the ring reads old ticks once more (single
/// partials up to ±6 dB). Requires `old` < `fresh` < size of the ring.
void restIntoCenter(std::vector<double>& ring, std::size_t position, std::size_t old, std::size_t fresh, std::size_t before = 0);

/// A string in the loop.
struct LoopString
{
    roundtrip::StringValues values;
    double length = 0.0;            ///< vibrating length, m
    roundtrip::RoundTripFilter filter;    ///< with a tuned term (N ≥ 1)
    long long damperStart = -1;      ///< ZN1 a: the damper engages from this frame on (core rate); −1 = none
    long long damperRamp = 0;    ///< this many frames (core rate) until the full conductance (0 = at once)
    double damperConductance = 0.0;  ///< G = 1/R at the end of the ramp, m/(N s)
    double nutResistance = 0.0;  ///< buff stop: R, N s/m (0 = rigid nut)
    double nutDistance = 0.0005;  ///< buff stop: a, m from the nut
    std::size_t point = 0;          ///< which bridge point of the job
    bool plucked = true;            ///< false: only resonates sympathetically (no source)
    /// 34k-8c: the placement over time (`nullptr` = fixed, as before); `filter` then applies only to the source, the loop
    /// takes the filter at the placement every `kPlacementStep` ticks
    std::shared_ptr<const PlacementRun> placement = nullptr;
    /// 34k-8d (ZG7 a): points in the ring close to the bridge (empty = none, as before); not together with the buff stop
    std::vector<RingPoint> points;
};

/// ZN1 a: the conductance G with which a string (wave impedance `z0`, `roundTrips` round trips per second — its
/// fundamental) falls by 60 dB over a linear ramp from 0 to G in `seconds`: f₁ τ ∫₀¹ ln((1 − a x) / (1 + a x)) dx = −ln
/// 1000 with a = Z₀ G, in closed form ∫ = −[(1 − a) ln(1 − a) + (1 + a) ln(1 + a)] / a, solved for a by bisection. If
/// the round trips do not suffice even with a → 1 (f₁ τ < 4.98), a = 0.999 applies.
[[nodiscard]] double conductanceForDecay(double z0, double roundTrips, double seconds);

/// The damper at a bridge point: φ_rms vertical and the weights φ² per center.
struct Damper
{
    double spread = 0.0;
    std::array<double, kDamperCenters.size()> weights{};
};

/// GZ5-1 a: the weights of the damper from the density of the statistical part and φ_rms vertical (like `damper` of the
/// reference: grid 0.5–4.5 kHz and 5.25–20 kHz in 250 Hz, below `fromHz` target 0 with weight 3). Without a density all 0.
[[nodiscard]] Damper damperAt(const Bridge::Density& density, double spread);

/// The wavenumber k and the impedance z₀ = T k / ω of the string at the complex angular frequency ω − i s₀ (VL7 a, like
/// `wellen_kausal` of the reference): k′(T′, EI′) continued plus `roundTrip::causalLossOn(stringIndex, s₀)` — the loss
/// together with its dispersion as one analytic function on the line.
struct Wave
{
    std::complex<double> k, z0;
    /// the lossless part of the impedance T′ k_vf / ω and its limit for long waves √(T′ μ) (ZT1 a: the source
    /// takes out the share of the stiffness that the string does not carry at the bridge with fixed z)
    std::complex<double> zLossless;
    double zLongWave = 0.0;
    /// the share of the stiffness in the tension x = EI′ k_vf² / T′ (ZI1 a: the force of the hinged stiff string at the
    /// bridge)
    std::complex<double> stiffness;
};
[[nodiscard]] Wave waveAt(const roundtrip::StringValues& stringIndex, double length, std::complex<double> omega);
/// The same with the remembered values of the string at hand (`causalLossOn(stringIndex, s₀)` with s₀ = −Im ω,
/// `causallyFitted(stringIndex, length)`) — for many ω of the same string (RK2 a), bit for bit as above.
[[nodiscard]] Wave waveAt(const roundtrip::StringValues& stringIndex, std::complex<double> omega, const roundtrip::CausalLossOnStraightLine& loss,
                             const roundtrip::CausallyFitted& fitted);

/// The causal source filter (VL2 a, VL5 a): the response h per tick (kSourceLength values) of the minimum-phase filter with
/// the magnitude 10^(p lb(max(f, 20 Hz) / 1 kHz) / 20) (the tilt per velocity level, p = level · k in dB per octave around
/// 1 kHz) times the band limit (kBandPass, kBandFloorDb). Computed once per p, shared.
[[nodiscard]] std::shared_ptr<const std::vector<double>> causalSourceFilter(double tiltDb);

/// The reflection at the nut with a damper R at distance a in front of it, referred to the plane of the nut (like `nut` of
/// probe S200): (z₀ − z_l) / (z₀ + z_l) e^(2 i k a), z_l = R + z₀ / (i tan k a); without a damper (R = 0) −1.
[[nodiscard]] std::complex<double> nutAt(std::complex<double> k, std::complex<double> z0, double resistance, double distance);

/// The same reflection at the loop rate (see header, buff stop): `advance` ticks from the ring, then `step`.
struct NutFilter
{
    std::size_t advance = 0;          ///< m
    double b0 = 1.0, b1 = 0.0, a1 = 0.0;  ///< −F
    double g = 0.0;                     ///< the all-pass
    double fx = 0.0, fy = 0.0, ax = 0.0, ay = 0.0;

    double step(double x)
    {
        fy = b0 * x + b1 * fx - a1 * fy;
        fx = x;
        ay = g * fy + ax - g * ay;
        ax = fy;
        return ay;
    }
};
[[nodiscard]] NutFilter nutFilterFor(const roundtrip::StringValues& stringIndex, double resistance, double distance);

/// The source g of a string at the bridge at the loop rate (not split among the polarizations), `frames` values at
/// kLoopRate, the tone from `preRoll` seconds on (see header); zero from half the FFT (kSourceLength / 2) on. With
/// `nutResistance` > 0 the nut reflects with the buff stop.
[[nodiscard]] std::vector<double> sourceInTick(const roundtrip::StringValues& stringIndex, double length, const PluckSpec& pluck,
                                               std::size_t frames, double preRoll, double nutResistance = 0.0,
                                               double nutDistance = 0.0005);

/// A pluck on one string of a job (BZ1 a: several notes in one loop).
struct PluckEvent
{
    std::size_t stringIndex = 0;  ///< which string of the job
    PluckSpec pluck;
    long long start = 0;   ///< frame at the core rate (≥ 0); the tone sets in `preRoll` after it
    double length = 0.0;    ///< 34k-8d-3: the length of the string for this source, m (0 = that of the string; legato
                            ///< in a chain)
};

/// What the loop computes.
struct LoopJob
{
    std::vector<LoopString> strings;  ///< per string its bridge point (a course: at the same one, plucked together)
    PluckSpec pluck;                     ///< on every string with `plucked`, from frame 0 (if `plucks` is empty)
    std::vector<PluckEvent> plucks;          ///< BZ1 a: instead of `pluck`, string and start per pluck (`plucked` then
                                             ///< does not count)
    const Bridge* bridge = nullptr;          ///< the modes and the density
    std::vector<const Bridge::Point*> points;  ///< the bridge points (distinct) that `LoopString::point` refers to
    std::size_t frames = 0;              ///< at the core rate (the loop computes kOversampling times as many)
    double preRoll = 0.0;                ///< s
    double impulseMomentum = 0.0;            ///< key impulse, N s (0 = none), at the first bridge point, vertical
    double impulseWidth = 0.0004;         ///< standard deviation of the Gaussian, s
    /// LS3-2 a, LS3-2-1 a (S254): at bridge points without a plucked string (only sympathetic ones) only the modes up
    /// to here couple, Hz; infinite = all (as before)
    double sympatheticToHz = std::numeric_limits<double>::infinity();
};

/// The bridge force, per frame at the core rate.
struct LoopForce
{
    /// At one bridge point.
    struct Point
    {
        std::vector<double> vertical;  ///< sum over the strings at the point and the key impulse, normal to the top
                                       ///< plate (the output)
        std::vector<double> parallel;   ///< sum over the strings at the point, parallel to the top plate
        Damper damper;
    };
    std::vector<Point> points;  ///< like `LoopJob::points`
};

/// Computes the loop (see header). Throws `std::invalid_argument` if strings, bridge or points are missing, a point
/// does not carry as many shape values as the bridge has modes, a string refers to no point, a filter has N < 1, or the
/// buff stop advances more ticks than the ring holds (N ≤ m), or the points in the ring do not fit (not strictly
/// increasing from 1, ρ < 0, N ≤ 2 · distance of the last one, together with the buff stop).
[[nodiscard]] LoopForce computeLoop(const LoopJob& job);

/// The same loop in pieces (NK1 a, S229): each call of `advance` computes the next frames. Taken together bit for bit
/// like `computeLoop` over the whole length, no matter how it is divided (the source has a fixed FFT, VL3 a;
/// `LoopJob::frames` does not count here). Bridge and points of the job are read only on construction.
class Loop
{
public:
    /// Throws like `computeLoop`, and also if a pluck refers to no string or starts before frame 0.
    explicit Loop(const LoopJob& job);
    ~Loop();
    Loop(Loop&&) noexcept;
    Loop& operator=(Loop&&) noexcept;

    [[nodiscard]] LoopForce advance(std::size_t frames);

private:
    struct State;
    std::unique_ptr<State> m_z;
};

}  // namespace lumi::core_models::pluck
