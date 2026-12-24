/**
 * @file Defaults.cpp
 * @brief InstrumentModels, family 5: defaults — tom (core first, F-1 a), timpani, bass drum, snare, tabla; conga and
 *        bongo built and unmeasured (F-7 a modified: postpone nothing)
 *
 * Taken over from IC `rechnung/klassen/05_membran/Defaults.cpp` (`bb7e6d6`), the values verbatim; changed
 * (Instrumente_IC_Konzept.md 34h-3, adoption journal J45): `normalize` is `core::normalizeByTable` (two rounds,
 * IK2-10 a), the modes are computed only by `prepare` in the core (the defaults stay data); the label "unmeasured"
 * follows from the origin (IK2-9); the padding of the tabla is stored as values (`Padding`).
 *
 * Evidence level: *source* (Dahl 2011 PDF p. 2, Marogna et al. 2010, checked in the original IC session 1), *report
 * only* (report `klassen/Klasse 5 - Membran/recherche/2026-10-26_physik_rechenverfahren.md`: Packer 1993, Avanzini &
 * Marogna 2010, Bilbao et al., Sathej & Adhikari 2008), *dealer*, *calculation*, *open*. Table: `klassen/Klasse 5 -
 * Membran/modell.md`.
 */
#include "InstrumentModels/drum/Drum.hpp"

#include <cmath>
#include <numbers>

namespace lumi::core_models::drum
{

namespace
{

constexpr double kPi = std::numbers::pi;

/// The stick (snare, tom): mass and contact open — set to the contact time 5–8 ms (Dahl) or 3–6 ms (Wagner).
ImpulseExciter stock()
{
    ImpulseExciter s;
    s.massKg = 0.05;  // open
    s.q0 = 60.0;       // N/mm^1.5 (open, set to the contact time)
    s.p = 1.5;
    return s;
}

/// The timpani mallet after Bilbao et al. (report only): 0.028 kg, K = 1.6·10⁸ N/m^2.54 = 4.0 N/mm^2.54.
ImpulseExciter timpaniMallet()
{
    ImpulseExciter s;
    s.massKg = 0.028;
    s.q0 = 1.6e8 * std::pow(1e-3, 2.54);
    s.p = 2.54;
    return s;
}

Fell fell(double radius, double tension, double density = 0.27)
{
    Fell f;
    f.radiusM = radius;
    f.tensionNm = tension;
    f.densityKgM2 = density;  // Avanzini & Marogna p. 898: 0.27 kg/m² (report only)
    f.innerAir = 1.0;      // the air in the kettle as a mass like a half-space (approximation, open)
    return f;
}

}  // namespace

DrumPerformance buildDefaultTom()
{
    DrumPerformance s;
    s.name = "Tom";
    s.note = 45;  // role tom (A2 in the GM kit: Low Tom)
    s.noteMax = 45;
    // Avanzini & Marogna pp. 896–899 (report only): R 16–20 cm, T₁ = 2000 / T₂ = 1800 N/m (beating) — R 0.165 m
    // (13″, dealer); shell depth 0.28 m (open)
    s.membranes = {fell(0.165, 2000.0), fell(0.165, 1800.0)};
    s.kettle.volumeM3 = kPi * 0.165 * 0.165 * 0.28;
    s.strikePositionRel = 0.4;  // open
    s.mallet = stock();
    s.toHz = 2500.0;
    // the reference: core::normalizeByTable (IK2-10 a); the modes are computed by `prepare` (the core on construction)
    return s;
}

DrumPerformance buildDefaultTimpani()
{
    DrumPerformance s;
    s.name = "Pauke";
    s.note = 48;  // 64 cm (25″): C3 … G3 (open)
    s.noteMax = 55;
    s.tunable = true;
    // Packer 1993 (report only, numbers only): a = 0.32 m, T = 5360 N/m, σ = 0.262 kg/m² (contradictory in itself: 1650 ×
    // 1.9·10⁻⁴ = 0.31); kettle L/a = 1.2 (p. 48) — as half an ellipsoid V = ⅔·π·a²·L (calculation, open)
    Fell f = fell(0.32, 5360.0, 0.262);
    s.membranes = {f};
    s.kettle.volumeM3 = 2.0 / 3.0 * kPi * 0.32 * 0.32 * 1.2 * 0.32;
    s.strikePositionRel = 0.75;  // ¼ radius from the rim (report only)
    s.mallet = timpaniMallet();
    s.tempoPp = 0.5;
    s.tempoFf = 5.0;  // Torin et al.: −5 m/s (report only)
    s.toHz = 3000.0;
    // the reference: core::normalizeByTable (IK2-10 a); the modes are computed by `prepare` (the core on construction)
    return s;
}

DrumPerformance buildDefaultBassDrum()
{
    DrumPerformance s;
    s.name = "Bassdrum";
    s.note = 36;
    s.noteMax = 36;
    // 22″ (dealer); tensions, depth, mallet **open** (no numbers found — report §2)
    s.membranes = {fell(0.279, 1200.0), fell(0.279, 1000.0)};
    s.kettle.volumeM3 = kPi * 0.279 * 0.279 * 0.4;
    s.strikePositionRel = 0.15;
    ImpulseExciter filz;
    filz.massKg = 0.12;  // open
    filz.q0 = 2.0;
    filz.p = 2.0;
    s.mallet = filz;
    s.tempoPp = 0.5;
    s.tempoFf = 4.0;
    s.toHz = 1200.0;
    // the reference: core::normalizeByTable (IK2-10 a); the modes are computed by `prepare` (the core on construction)
    return s;
}

DrumPerformance buildDefaultSnare()
{
    DrumPerformance s;
    s.name = "Snare";
    s.note = 38;
    s.noteMax = 38;
    // 14″ (dealer); batter membrane T 3325 N/m, 0.26 kg/m² (Bilbao et al., example — report only); resonant membrane
    // thinner (open); depth 0.14 m (open)
    s.membranes = {fell(0.178, 3325.0, 0.26), fell(0.178, 2500.0, 0.12)};
    s.kettle.volumeM3 = kPi * 0.178 * 0.178 * 0.14;
    s.strikePositionRel = 0.3;
    s.mallet = stock();
    s.snares = true;
    s.snaresLevel = 0.3;  // open
    s.bounces = 1;
    // the reference: core::normalizeByTable (IK2-10 a); the modes are computed by `prepare` (the core on construction)
    return s;
}

DrumPerformance buildDefaultTabla()
{
    DrumPerformance s;
    s.name = "Tabla";
    s.note = 62;  // dayan (open)
    s.noteMax = 62;
    // Sathej & Adhikari 2008 (report only): the syahi "approximately eight times as dense", a quarter of the area;
    // profile tanh with σ = 2.57, k = 0.492, ξ = 0.091 — interpreted here as density 1 + (σ² − 1)·½(1 − tanh((x − k)/ξ))
    // (σ² = 6.6 ≈ "eight"; open); radius 0.07 m, tension, kettle open
    Fell f = fell(0.07, 3000.0, 0.3);
    const Padding syahi{true, 2.57, 0.492, 0.091};
    f.padding = paddingFunction(syahi);
    s.membranes = {f};
    s.paddings = {syahi};
    s.kettle.volumeM3 = kPi * 0.07 * 0.07 * 0.25;
    s.strikePositionRel = 0.7;
    ImpulseExciter finger;
    finger.massKg = 0.01;  // open
    finger.q0 = 3.0;
    finger.p = 1.5;
    s.mallet = finger;
    s.tempoPp = 0.5;
    s.tempoFf = 4.0;
    s.toHz = 4000.0;
    // the reference: core::normalizeByTable (IK2-10 a); the modes are computed by `prepare` (the core on construction)
    return s;
}

DrumPerformance buildDefaultConga()
{
    DrumPerformance s;
    s.name = "Conga";
    s.note = 63;
    s.noteMax = 63;
    // 11¾″ (dealer); open shell: without an air spring, inner air mass half (open); tension open — no measurement
    // of the modes with an open shell found (F-7 a: built, unmeasured)
    Fell f = fell(0.149, 3000.0, 0.4);
    f.innerAir = 0.5;
    s.membranes = {f};
    s.strikePositionRel = 0.8;
    ImpulseExciter hand;
    hand.massKg = 0.3;  // open
    hand.q0 = 6.0;
    hand.p = 1.5;
    s.mallet = hand;
    s.tempoPp = 0.5;
    s.tempoFf = 4.0;
    // the reference: core::normalizeByTable (IK2-10 a); the modes are computed by `prepare` (the core on construction)
    return s;
}

DrumPerformance buildDefaultBongo()
{
    DrumPerformance s = buildDefaultConga();
    s.name = "Bongo";
    s.note = 60;
    s.noteMax = 60;
    s.membranes.front().radiusM = 0.089;  // 7″ (dealer)
    s.mallet.massKg = 0.15;       // open
    // the reference: core::normalizeByTable (IK2-10 a); the modes are computed by `prepare` (the core on construction)
    return s;
}

}  // namespace lumi::core_models::drum
