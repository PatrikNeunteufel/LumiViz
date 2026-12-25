/**
 * @file Bores.hpp
 * @brief Class 7: the measured bores of algorithm version 2 (34m-7a; derivation
 *        `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §1.1, §4.1, §9.7 item 6, §10.1)
 *
 * - **Trombone (LR7 a):** Conn 88H after Braden 2006 (Edinburgh dissertation), Tab. 5.1 (PDF p. 89, printed 72) and
 *   element 1 (mouthpiece and leadpipe, 26.1 cm) from the vector data of Fig. 5.3 (PDF p. 88). The target quantity is
 *   the measured input impedance of Fig. 8.3.
 * - **Trumpet (LR22 a):** Smith-Watkins after Harrison-Harsley 2018 Fig. 4.15 (PDF p. 152, printed 130), 59 points from
 *   the vector data, 1.3813 m; plus the tuning slide 58.1 mm (tuned at mf in the steady state, §10.1) in the cylinder.
 * - **Alphorn (LR19 a, LR11-2 a):** mouthpiece after Schneider 1995 pp. 15–16 with the cup as a bowl (depth 23 mm, width
 *   18 mm, paraboloid, 3.5 cm³; shape assumed, Schneider names it), cones after Marcinnò et al. 2026 Tab. 3 horn 3,
 *   bell after Fig. 3b (S249 §4); the extension to F sharp sits in cone 1 (0.787114 m instead of 0.53992 m; 3.422 m without
 *   mouthpiece), the other cones and the bell are not stretched (derivation
 *   `docs/modellierung/lippe-rohr/2026-12-14_S273_herleitung_alphorn.md` §2.3, §6).
 *
 * All with the unflanged termination over the whole range (`Termination::Unflanged`, LR20 a).
 */
#pragma once

#include "InstrumentModels/common/WaveLoop.hpp"

namespace lumi::core_models::brass
{

/// The trombone Conn 88H, slide closed (first position); the slide lengthens the cylinder by up to `kSlideConn88HM`
/// (there and back: the cylinder stands for the path through both tubes of the slide).
[[nodiscard]] SplitBore tromboneConn88H();
inline constexpr double kSlideConn88HM = 1.06;

/// The tuning slide of the trumpet after LF2 a (S287, changes LR22 a: 58.1 mm had been set on the tone of the lip with one
/// oscillation): on the measured impedance (Harrison-Harsley 2018 Fig. 4.16, peaks 2–6 of the open bore at 20 °C to within
/// −7 … +9 cents).
inline constexpr double kTrumpetTuningSlideM = 0.021;
/// The trumpet Smith-Watkins with tuning slide (default 21 mm), valves open.
[[nodiscard]] SplitBore trumpetSmithWatkins(double tuningSlideM = kTrumpetTuningSlideM);
/// The extra length of all three valves (fingering 123 as a sum, derivation §10.1: L = c/(2·116.54 Hz) at 26.85 °C times
/// (2^(2/12) − 1) + (2^(1/12) − 1) + (2^(3/12) − 1)) — for mixing the sets; the valves themselves in 34m-7b.
inline constexpr double kAllValvesM = 0.1824 + 0.0886 + 0.2819;

/// The alphorn (whole bore, for the modal resonator) with the length of cone 1 (default `kAlphornCone1M`).
[[nodiscard]] Bore alphorn(double cone1M);
[[nodiscard]] Bore alphorn();
/// The length of cone 1 of the alphorn with the extension to F sharp (LR11-2 a), set after LF2 a (S287, S293) with the
/// two-oscillation lip and the air after LF1 a: at mf the tone lies at the center of the sounding range of the
/// lip (natural tones 4–12 at a median of 0 cents; with 0.787 m, 3.422 m, −16.5), within the maker's span of 3.40–3.47
/// m: 3.400 m without mouthpiece, the second natural tone reachable (probes `2026-12-19_S293_alphorn_laenge_*`).
inline constexpr double kAlphornCone1M = 0.76531;

}  // namespace lumi::core_models::brass
