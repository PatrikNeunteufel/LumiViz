/**
 * @file Defaults.cpp
 * @brief InstrumentModels, family 7, algorithm version 4 (34m-10g-3): defaults — trombone, alphorn, trumpet
 *
 * Derivation and decisions: `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md`, concept §6 (partial plan 34m-7).
 * Lip and air the same for all three (LW1 a, NG1 a, LF1 a; derivations S287 – S292 in the same place).
 * Bores in `blech/Bohrungen` (LR7 a, LR22 a, LF2 a). The mutes of the trombone and the vocal tract as in algorithm version
 * 1 (IC, values open).
 */
#include "InstrumentModels/brass/Brass.hpp"
#include "InstrumentModels/brass/Bores.hpp"

#include <cmath>

namespace lumi::core_models::brass
{

namespace
{

/// F♯1, the fundamental of the alphorn's natural tones (LR10 a, key 30).
const double kFis1Hz = 440.0 * std::exp2((30 - 69) / 12.0);

double hzOf(int note) { return 440.0 * std::exp2((note - 69) / 12.0); }

/// 34m-10f-1: the air flow of the trombone after Fréour 2013 (dissertation McGill, one player, tenor trombone), read
/// off the page image (report `lippe-rohr/recherche/2026-12-17_S281_blech_fluss_volumen_atemstellen.md` §1.3): Fig.
/// 6.12 the comfortable strength as mf (±0.005 l/s, f₀ ±5 Hz), Fig. 6.13 the span pp → ff → pp, its smallest value as
/// pp, its largest as ff (±0.02 l/s). The assignment "comfortable = mf" and "span = pp … ff" is by Claude (S281).
std::vector<FlowPoint> tromboneFlow()
{
    return {
        // Fig. 6.12, comfortable strength (mf)
        {114.0, 0.0, 0.320, 0.0},
        {170.0, 0.0, 0.345, 0.0},
        {228.0, 0.0, 0.323, 0.0},
        {283.0, 0.0, 0.308, 0.0},
        {340.0, 0.0, 0.262, 0.0},
        {450.0, 0.0, 0.257, 0.0},
        {570.0, 0.0, 0.197, 0.0},
        // Fig. 6.13, smallest and largest flow per tone (pp, ff)
        {114.0, 0.12, 0.0, 0.78},
        {168.0, 0.19, 0.0, 0.78},
        {228.0, 0.15, 0.0, 0.62},
        {283.0, 0.17, 0.0, 0.61},
        {340.0, 0.14, 0.0, 0.48},
        {450.0, 0.12, 0.0, 0.49},
    };
}

/// 34m-10f-3 (FS1 a): the played dynamics of the trombone per key — pp and mf from the Iowa recording 1997 against ff
/// on the same key, averaged over five neighboring keys (DT2 a, S276:
/// `lippe-rohr/proben/2026-12-15_S276_dynamiktafel_posaune.py`; the same numbers as `STEPS_TROMBONE` in
/// `asset/loop/make_whole_pieces.py`).
std::vector<DynamicsPoint> tromboneDynamics()
{
    return {
        {34, -20.2, -9.4, 0.0}, {41, -20.6, -9.1, 0.0}, {42, -21.1, -9.2, 0.0}, {43, -21.9, -9.0, 0.0},
        {44, -21.9, -8.8, 0.0}, {45, -21.7, -8.8, 0.0}, {46, -21.8, -8.7, 0.0}, {47, -21.3, -8.7, 0.0},
        {48, -21.5, -8.7, 0.0}, {49, -22.4, -9.1, 0.0}, {50, -22.9, -9.5, 0.0}, {51, -23.2, -9.8, 0.0},
        {52, -23.5, -10.0, 0.0}, {53, -23.6, -9.9, 0.0}, {54, -23.7, -10.0, 0.0}, {55, -24.0, -10.0, 0.0},
        {56, -24.2, -9.9, 0.0}, {57, -24.7, -9.5, 0.0}, {58, -24.3, -9.2, 0.0}, {59, -24.3, -8.9, 0.0},
        {60, -24.2, -8.8, 0.0}, {61, -23.8, -8.7, 0.0}, {62, -23.9, -8.8, 0.0}, {63, -23.4, -8.9, 0.0},
        {64, -22.3, -8.6, 0.0}, {65, -21.1, -8.4, 0.0}, {66, -20.3, -8.2, 0.0}, {67, -19.0, -7.7, 0.0},
        {68, -18.5, -7.6, 0.0}, {69, -18.0, -7.4, 0.0}, {70, -17.6, -7.2, 0.0}, {71, -17.4, -7.1, 0.0},
        {72, -17.1, -7.2, 0.0}, {73, -17.1, -7.2, 0.0}, {74, -17.1, -7.2, 0.0},
    };
}

/// 34m-10f-5 (ST1-1 a): the spread of the intonation per partial after Bertsch 1998 tab. 1 (35 trumpeters, sounding
/// F3–F5, SD per tone against equal temperament), averaged per partial (S281); above 6 like 6, partial 1 like 2
/// (`spreadCent`). On trombone and alphorn as an assumption.
std::vector<SpreadPoint> spreadAfterBertsch() { return {{2, 14.0}, {3, 9.9}, {4, 7.4}, {5, 6.7}, {6, 8.3}}; }

/// 34m-10g-3 (S293): lip, air and blowing pressure of family 7 — one set for trombone, trumpet and alphorn.
void lipAndAir(BrassPerformance& s)
{
    s.airC = 26.85;  // LF1 a: dry air (Harrison-Harsley 2018 tab. 2.4; by measurement equivalent to 25.0–28.8 °C,
                     // Boutin et al. 2013)
    // LW1 a (S289): Cullen, Gilbert & Campbell 2000 tab. B, settings 8–10 at f_L = 210 Hz; the exponents −0.6 computed
    // from the measured thresholds of trombone (Gilbert et al. 2018) and trumpet (Doc et al. 2023)
    s.lipMassPerArea = 16.7;
    s.lipMassAtHz = 210.0;
    s.lipMassExponent = -0.6;
    s.lipGapM = 0.49e-3;
    s.lipGapAtHz = 210.0;
    s.lipGapExponent = -0.6;
    s.lipQFactor = 9.5;
    s.lipWidthM = 0.012;
    // the second oscillation: medians of the table (a2 1.1, f2/f1 1.18, Q2 = 1.2 · Q1)
    s.lipTransverseStrength = 1.1;
    s.lipTransverseRatio = 1.18;
    s.lipTransverseQFactor = 11.4;
    // NG1 a (S292): a2 = 1.1 · (1 + (155 Hz / f_L)⁶)^(−1/3), fitted
    s.lipTransverseAtHz = 155.0;
    s.lipTransverseExponent = 2.0;
    s.lipTransverseMax = 1.1;
    s.lipTransverseRounding = 3.0;
    s.pressureMaxPa = 25000.0;  // BF2 a (S290): the highest measured blowing pressure (Fletcher & Tarnopolsky 1999 p. 875)
}

}  // namespace

BrassPerformance buildDefaultTrombone()
{
    BrassPerformance s;
    s.name = "Posaune";
    // LR17 a: the pedal tone B♭1 (34) and E2 … D5 without E2 (41 … 74)
    s.noteMin = 34;
    s.noteMax = 74;
    s.keys.push_back({34, 0});
    for (int n = 41; n <= 74; ++n) s.keys.push_back({n, 0});
    s.resonator = Resonator::Loop;
    s.bore = tromboneConn88H();
    s.mouthpieceM = 0.07897;  // Braden fig. 5.3: the leadpipe from x = 7.897 cm (derivation §7.3)
    s.slideMaxM = kSlideConn88HM;
    lipAndAir(s);
    // NG2 a (S292): longer from the valley of the threshold on, as long as the threshold rises by at most 2 %, at most
    // 30 cents beyond the peak
    s.slideExtra = 0.02;
    s.slidePositionCent = 30.0;
    s.beta = 1.2;
    // Mutes (T3b a, IC): Straight around 77 Hz, Cup −20 dB around 1 kHz, Harmon with wah-wah — values open
    s.dampers = {{77.0, 5.0, 0.1, 0.0, "straight"}, {1000.0, 2.0, 0.1, 0.0, "cup"}, {1500.0, 3.0, 0.05, 0.01, "harmon"}};
    // 34m-10d-2 (AT1 a, AT1-1 a, AT1-2 a): fluctuation set against Iowa pp / ff and TU ff (16 seeds); mf as the mean
    // of pp and ff (AT1-2 a). Probes `docs/modellierung/lippe-rohr/proben/2026-12-16_S279_at1_at2_messung.md`
    // S293 (algorithm version 4): set anew — the lip with two oscillations passes only part of its offset on to the tone
    s.lipSpreadPp = 0.0055, s.lipSpreadMf = 0.0045, s.lipSpreadFf = 0.0035;
    s.pressureSpreadPp = 0.09, s.pressureSpreadMf = 0.06, s.pressureSpreadFf = 0.02;
    s.spreadCornerPp = 1.0, s.spreadCornerMf = 1.0, s.spreadCornerFf = 1.0;
    // AT2-3 a: turbulence in the cup, set against Iowa pp / mf / ff and TU pp / ff per octave 250 Hz – 2 kHz (4 seeds,
    // RMS 5.1 dB; measurement report §3g)
    s.jetNoisePp = 0.005, s.jetNoiseMf = 0.003, s.jetNoiseFf = 0.005;
    s.jetNoiseQ = 3.0;
    s.jetNoisePerU = 8.0;
    s.flow = tromboneFlow();
    s.dynamicsTable = tromboneDynamics();
    s.tubeFundamentalHz = 440.0 * std::exp2((34 - 69) / 12.0);  // ST1-1 a: B♭1, the tenor trombone in B♭ with the slide
                                                                // closed
    s.spread = spreadAfterBertsch();
    prepare(s);
    return s;
}

BrassPerformance buildDefaultAlphorn()
{
    BrassPerformance s;
    s.name = "Alphorn";
    // BF2 a (S290, changes LR19 a): the natural tones 2 … 18 on their keys (derivation §6.1) — what plays below 25 kPa
    // at pp; they sound at n · F♯1 (LR10 a)
    constexpr int keys[17] = {42, 49, 54, 58, 61, 64, 66, 68, 70, 72, 73, 74, 76, 77, 78, 79, 80};
    s.noteMin = 42;
    s.noteMax = 80;
    for (int n = 2; n <= 18; ++n) s.keys.push_back({keys[n - 2], n});
    s.naturalFundamentalHz = kFis1Hz;
    s.resonator = Resonator::Modal;
    // the whole bore as input (the modal resonator does not split it)
    s.bore.input = alphorn();
    s.bore.cylinderRadiusM = s.bore.input.sections.back().radiusOutM;
    s.bore.cylinderLengthM = 0.0;
    s.bore.rest = Bore{};
    s.bore.rest.end = Termination::Unflanged;
    s.bore.origin = s.bore.input.origin;
    s.mouthpieceM = 0.100;  // Schneider 1995
    s.modalPole = 115;      // RT3 e: all poles below 6 kHz of the bore after LF2 a with the air after LF1 a (like the
                            // bank of the output); until S292 117 (3.422 m, 20 °C)
    lipAndAir(s);
    s.beta = 0.0;  // without brassiness (B = 0.25, derivation §7.3)
    // 34m-10d-2: against the natural horn of the TU (pp / ff, settled, 4 seeds) — no alphorn measured, the values follow
    // the natural horn only in order of magnitude (known deviation); mf as the mean of pp and ff
    // S293 (algorithm version 4): set anew — the lip with two oscillations passes only part of its offset on to the tone
    s.lipSpreadPp = 0.007, s.lipSpreadMf = 0.006, s.lipSpreadFf = 0.005;
    s.pressureSpreadPp = 0.07, s.pressureSpreadMf = 0.09, s.pressureSpreadFf = 0.07;
    s.spreadCornerPp = 0.5, s.spreadCornerMf = 0.5, s.spreadCornerFf = 0.5;
    // AT2-3 a: turbulence in the cup, against the natural horn of the TU pp / ff per octave 250 Hz – 2 kHz (only > 10
    // dB above the floor; 4 seeds, RMS 3.7 dB); mf as the mean of pp and ff (measurement report §3g)
    s.jetNoisePp = 0.002, s.jetNoiseMf = 0.006, s.jetNoiseFf = 0.010;
    s.jetNoiseQ = 1.0;
    s.jetNoisePerU = 16.0;
    // FG1 a (S281): no flow has been measured on the alphorn — the law of the trombone (closest in mouthpiece and
    // range), assumption
    s.flow = tromboneFlow();
    // FS1 a (S281): no recording of the alphorn measured — per natural tone −21.5 / −9 / 0 dB, the mean of the trombone
    // (assumption)
    for (const Key& t : s.keys) s.dynamicsTable.push_back({t.note, -21.5, -9.0, 0.0});
    s.spread = spreadAfterBertsch();  // ST1-1 a: the partial is the natural tone of the key
    prepare(s);
    return s;
}

BrassPerformance buildDefaultTrumpet()
{
    BrassPerformance s;
    s.name = "Trompete";
    s.noteMin = 54;  // LR22 a: F♯3 … A♯5, standard fingerings
    s.noteMax = 82;
    // the standard fingerings of the B♭ trumpet per sounding key (written two semitones higher, G♯3 … C6; bit k = valve k
    // with valve 1 = two, 2 = one, 3 = three semitones), like the probe 2026-12-07_S252_trompete_sw2.cpp (derivation §10.1)
    constexpr int grips[29] = {6, 3, 1, 2, 0, 7, 5, 6, 3, 1, 2, 0, 6, 3, 1, 2, 0, 3, 1, 2, 0, 1, 2, 0, 6, 3, 1, 2, 0};
    for (int n = 54; n <= 82; ++n) s.keys.push_back({n, 0, grips[n - 54]});
    s.resonator = Resonator::Loop;
    s.bore = trumpetSmithWatkins();
    s.mouthpieceM = 0.08739;  // Harrison-Harsley fig. 4.15: the leadpipe starts behind the jump at 87.4 mm
    lipAndAir(s);
    // the valves: 2 / 1 / 3 semitones from the effective length L = c/(2 · 116.54 Hz) = 1.4898 m (derivation §10.1)
    // LF1 a (S287): with the air of the instrument — otherwise the valves would be out of tune with the open bore
    const double l = s.air().speedOfSound / (2.0 * 116.54);
    s.valveM = {l * (std::exp2(2.0 / 12.0) - 1.0), l * (std::exp2(1.0 / 12.0) - 1.0), l * (std::exp2(3.0 / 12.0) - 1.0)};
    s.beta = 1.2;
    // 34m-10d-2 (AT1 a, AT1-1 a, AT1-2 a): fluctuation set against Iowa pp / mf / ff and TU ff (16 seeds)
    // S293 (algorithm version 4): set anew — the lip with two oscillations passes only part of its offset on to the tone
    s.lipSpreadPp = 0.0045, s.lipSpreadMf = 0.0045, s.lipSpreadFf = 0.006;
    s.pressureSpreadPp = 0.09, s.pressureSpreadMf = 0.075, s.pressureSpreadFf = 0.05;
    s.spreadCornerPp = 0.5, s.spreadCornerMf = 0.3, s.spreadCornerFf = 0.5;
    // AT2-3 a: turbulence in the cup, set against Iowa pp / mf / ff and TU pp / ff per octave 250 Hz – 2 kHz (4 seeds,
    // RMS 3.8 dB; the Q factor 8 … 40 equal within 0.1 dB; measurement report §3g)
    s.jetNoisePp = 0.003, s.jetNoiseMf = 0.003, s.jetNoiseFf = 0.008;
    s.jetNoiseQ = 20.0;
    s.jetNoisePerU = 32.0;
    // 34m-10f-1: the air flow after Fréour, Caussé & Cossette 2010 (hal-00541405), Q1 in the tuning slide, mean over the
    // players with a measured value (report S281 §1.1; "below detection" does not count)
    s.flow = {
        {hzOf(58), 0.134, 0.347, 0.477},  // B♭3
        {hzOf(74), 0.063, 0.197, 0.297},  // D5
        {hzOf(82), 0.028, 0.103, 0.187},  // B♭5
    };
    // FS1 a (S281): the played dynamics per key — the distance pp–ff from the TU trumpet (Weinzierl et al.), averaged
    // over five neighboring keys, mf at 0.61 of the way as on the Iowa trombone (AR3-1 a, S276:
    // `lippe-rohr/proben/2026-12-15_S276_dynamiktafel_trompete.py`; the same numbers as `STEPS_TRUMPET`)
    s.dynamicsTable = {
        {54, -25.6, -10.0, 0.0}, {55, -24.5, -9.6, 0.0}, {56, -24.0, -9.4, 0.0}, {57, -22.9, -8.9, 0.0},
        {58, -22.7, -8.9, 0.0}, {59, -22.2, -8.7, 0.0}, {60, -22.8, -8.9, 0.0}, {61, -24.1, -9.4, 0.0},
        {62, -24.6, -9.6, 0.0}, {63, -26.0, -10.1, 0.0}, {64, -26.6, -10.4, 0.0}, {65, -26.8, -10.5, 0.0},
        {66, -26.1, -10.2, 0.0}, {67, -25.5, -9.9, 0.0}, {68, -25.2, -9.8, 0.0}, {69, -24.8, -9.7, 0.0},
        {70, -24.5, -9.6, 0.0}, {71, -24.3, -9.5, 0.0}, {72, -24.1, -9.4, 0.0}, {73, -23.1, -9.0, 0.0},
        {74, -23.0, -9.0, 0.0}, {75, -22.7, -8.8, 0.0}, {76, -22.5, -8.8, 0.0}, {77, -21.6, -8.4, 0.0},
        {78, -20.7, -8.1, 0.0}, {79, -18.8, -7.3, 0.0}, {80, -17.2, -6.7, 0.0}, {81, -15.8, -6.2, 0.0},
        {82, -15.3, -6.0, 0.0},
    };
    s.tubeFundamentalHz = 116.54;  // ST1-1 a: B♭2, like the valves (derivation §10.1)
    s.spread = spreadAfterBertsch();
    prepare(s);
    return s;
}

}  // namespace lumi::core_models::brass
