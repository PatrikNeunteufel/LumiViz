/**
 * @file Friction.hpp
 * @brief InstrumentModels, common: the friction between bow and vibrating body (class 4 bowed tone bar, later
 *        class 3 string — IC FRAGEN_KONSOLIDIERT T1 a: "the bowed tone bar is the pair bow × tone bar and comes with the
 *        bow model of class 3")
 *
 * Taken from IC `rechnung/gemeinsam/Friction.hpp`/`.cpp` (`bb7e6d6`) verbatim except for namespace and header
 * (Instrumente_IC_Konzept.md 34g-1, KS3 a, port journal).
 *
 * μ(|Δv|) after Galluzzo et al. 2017 Eq. 1 (checked in IC, p. 5); sticking up to μ_s·F_B. The vibrating body responds at the
 * bow point within the sample with v = v_h + f/z_eff (v_h: without the force of this sample; z_eff: the impedance the
 * bow sees within the sample — on the string 2·Z0, both sides; on the tone bar m/(Δt·Σφ²)). Wanted is the intersection
 * of this straight line with the friction curve after Friedlander with hysteresis: it keeps sticking as long as the
 * static friction suffices; if it slips, the outermost intersection.
 *
 * Pure C++ without Qt.
 */
#pragma once

namespace lumi::core_models
{

/// Galluzzo et al. 2017 Eq. 1: μ over |Δv| (m/s).
[[nodiscard]] double frictionCoefficientGalluzzo(double x);

/// The friction force at the bow point (force on the vibrating body) from v_h, v_B, F_B; `sticks` carries the
/// hysteresis, `last` the last slip point (start value for Newton, initially −1).
[[nodiscard]] double friction(double vh, double vb, double fb, double zEff, double muS, bool& sticks, double& last);

}  // namespace lumi::core_models
