/**
 * @file Defaults.cpp
 * @brief InstrumentModels, family 10: defaults — accordion (core first, F-8 a), harmonium, melodica, harmonica
 *        (straight tones; bending via the vocal tract not built — F-6 a, unmeasured)
 *
 * **Algorithm version 2** (34j-6, S191): the quantities per key as laws over the key range — value at C4 times
 * (f / f_C4)^exponent, per section; derived and computed on the test bench against all target quantities in
 * `docs/modellierung/zunge/2026-11-11_S190_vorgaben_je_taste.md` §3–§6 (decisions ZV4 a–ZV7 a, ZH1 a–ZH3 a), the sets
 * there: accordion D3 with weighted bass reeds, harmonium with ζ ∝ 1/f, harmonica after Millot & Baumann, melodica
 * like D3. Evidence level per curve after ZH1 a: *measured* in a source → `Source`, *derived* → `Calculation`, *assumption*
 * → `Open`; a curve with a measured value at C4 and a derived exponent is `Calculation`.
 *
 * The sample points: per section its ends and their neighbors — then the monotone cubic curve
 * (logarithmic) reads the law at every key, even at a kink between two sections (the slope at an
 * inner point is the harmonic mean of the secants left and right, both from the same law).
 *
 * Up to algorithm version 1 (IC `rechnung/klassen/10_zunge/Defaults.cpp`, `4409088`, J67): only the length graded (∝ 1/√f),
 * everything else fixed at the C4 reed after Adachi et al. 2026 tab. 1; the window of the pressure tuned per note (finding
 * S188).
 */
#include "InstrumentModels/reed/Reed.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace lumi::core_models::reed
{

namespace
{

double hzOf(int note)
{
    return 440.0 * std::exp2((static_cast<double>(note) - 69.0) / 12.0);
}

/// A section of a law: from … to (MIDI, the pitch of the reed), value at C4, exponent.
struct Section
{
    int from = 0, to = 0;
    double c4 = 0.0, highDamping = 0.0;
};

Curve law(std::initializer_list<Section> sections, EvidenceLevel b, std::string origin, std::vector<std::string> sources)
{
    Curve k;
    for (const Section& a : sections)
        for (const int n : {a.from, a.from + 1, a.to - 1, a.to})
            if (n >= a.from && n <= a.to && std::none_of(k.points.begin(), k.points.end(), [&](const NoteValue& p) { return p.note == n; }))
                k.points.push_back({n, a.c4 * std::pow(hzOf(n) / hzOf(60), a.highDamping)});
    std::sort(k.points.begin(), k.points.end(), [](const NoteValue& x, const NoteValue& y) { return x.note < y.note; });
    k.evidenceLevel = b;
    k.origin = std::move(origin);
    k.sources = std::move(sources);
    return k;
}

/// A law over the whole key range of a performance.
Curve law(const ReedPerformance& s, double c4, double highDamping, EvidenceLevel b, std::string origin, std::vector<std::string> sources)
{
    return law({{s.noteMin, s.noteMax, c4, highDamping}}, b, std::move(origin), std::move(sources));
}

const std::string kDerivation = " (S190 34j-5, docs/modellierung/zunge/2026-11-11_S190_vorgaben_je_taste.md)";

/// The laws of the accordion treble D3 (§3) on the key range of `s`; the melodica carries them as an assumption (ZH2 a).
void trebleD3(ReedPerformance& s, const std::string& who)
{
    s.lengthM = law(s, 32.8e-3, -0.42, EvidenceLevel::Calculation,
                       who + "length 32.8 mm at C4 (Adachi et al. 2026 Tab. 1), exponent -0.42 through the reeds 42 mm / 142.7 Hz and "
                             "37 mm / 226.4 Hz (Llanos-Vazquez et al. 2014 Tabla 3)" + kDerivation,
                       {"adachi2026", "llanosvazquez2014"});
    s.widthM = law(s, 3.45e-3, -0.2, EvidenceLevel::Calculation,
                       who + "width 3.45 mm at C4 (Adachi et al. 2026 Tab. 1), exponent -0.2 through a bass reed 60 x 6 mm (forum "
                             "accordionists.info, low weight)" + kDerivation,
                       {"adachi2026", "accordionists-info"});
    s.arealMass = law(s, 2.92, -0.7, EvidenceLevel::Calculation,
                             who + "mass per area 2.92 kg/m2 at C4 ((2/3) x 0.248 g over half of 32.8 x 3.45 mm, Adachi et al. 2026 Tab. 1), "
                                   "exponent -0.7 derived from the threshold: closing pressure = mass per area x w0^2 x rest opening" +
                                 kDerivation,
                             {"adachi2026", "fletcher1993"});
    s.restM = law(s, 0.3e-3, -0.7, EvidenceLevel::Calculation,
                     who + "rest opening 0.30 mm at C4 (Adachi et al. 2026 Tab. 1), exponent -0.7 derived — keeps the opening about the "
                           "reed thickness (workshop rule, report only)" + kDerivation,
                     {"adachi2026"});
    s.sideGapM = law(s, 0.14e-3, -0.7, EvidenceLevel::Calculation,
                            who + "side gap 0.14 mm at C4 (Adachi et al. 2026 Tab. 1), exponent -0.7 derived" + kDerivation, {"adachi2026"});
    s.zeta = law(s, 0.003, 0.0, EvidenceLevel::Source, who + "damping ratio 0.003 (Adachi et al. 2026 Tab. 1)", {"adachi2026"});
    s.channelLengthM = law(s, 60e-3, -0.42, EvidenceLevel::Calculation,
                            who + "channel length 60 mm at C4, with the reed length; derived from the build-up time at A4, 60-90 ms "
                                  "(Llanos-Vazquez et al. 2014)" + kDerivation,
                            {"llanosvazquez2014"});
    s.channelAreaM2 = law(s, 3.45e-3 * 2e-3, 0.0, EvidenceLevel::Open, who + "channel area 3.45 x 2 mm2 (open, IC)", {"lumiviz"});
    s.valveAreaM2 = law(s, 6e-6, -0.9, EvidenceLevel::Calculation,
                               who + "pallet 6 mm2 at C4, exponent -0.9; derived from the pitch over the pressure at C4, -16 cent/kPa "
                                     "measured (Adachi et al. 2026 Fig. 5) — gives -11 (ZV5 a)" + kDerivation,
                               {"adachi2026"});
    s.reedChamberM3 = law(s, 1e-6, -0.9, EvidenceLevel::Calculation, who + "chamber 1 cm3 at C4, exponent -0.9, derived with the pallet" + kDerivation,
                          {"adachi2026"});
}

}  // namespace

ReedPerformance buildDefaultAccordion()
{
    ReedPerformance s;
    s.name = "Akkordeon";
    s.noteMin = 29;  // bass side F1 … E3, treble F3 … A6 (41 keys; open)
    s.noteMax = 93;
    s.bassFrom = 53;
    trebleD3(s, "accordion F1-A6 (treble D3; the bass side below F3 with the same law): ");
    // the bass side (§4): weighted reeds below F3 (Llanos-Vazquez et al. 2014: (f/f')² = 0.98 + 3.7·M/m, measured) —
    // mass per area ∝ f^−1.2, set-up of the tongue ∝ f^−0.8, side gap ∝ f^−0.4; length, width, channel, valve as in the
    // treble
    constexpr int kF3 = 53;
    s.arealMass = law({{s.noteMin, kF3 - 1, 2.388, -1.2}, {kF3, s.noteMax, 2.92, -0.7}}, EvidenceLevel::Calculation,
                             "accordion: treble D3 from F3, 2.92 kg/m2 at C4 ((2/3) x 0.248 g, Adachi et al. 2026 Tab. 1), exponent -0.7 "
                             "derived from the threshold; bass reeds below F3 loaded (Llanos-Vazquez et al. 2014: (f/f')^2 = 0.98 + "
                             "3.7 M/m, measured): exponent -1.2, continuous at F3" + kDerivation,
                             {"adachi2026", "llanosvazquez2014", "fletcher1993"});
    s.restM = law({{s.noteMin, kF3 - 1, 0.288e-3, -0.8}, {kF3, s.noteMax, 0.3e-3, -0.7}}, EvidenceLevel::Calculation,
                     "accordion: treble 0.30 mm at C4 (Adachi et al. 2026 Tab. 1), exponent -0.7; below F3 exponent -0.8, continuous "
                     "at F3 (derived)" + kDerivation,
                     {"adachi2026"});
    s.sideGapM = law({{s.noteMin, kF3 - 1, 0.14e-3, -0.4}, {kF3, s.noteMax, 0.14e-3, -0.7}}, EvidenceLevel::Calculation,
                            "accordion: treble 0.14 mm at C4 (Adachi et al. 2026 Tab. 1), exponent -0.7; below F3 exponent -0.4 "
                            "(derived; 0.165 mm against 0.186 mm at F3)" + kDerivation,
                            {"adachi2026"});
    s.windMinPa = 200.0;  // assumption (bellows pressure not measured anywhere; laboratory axis in Adachi 0–2.5 kPa)
    s.windMaxPa = 1600.0;
    // Musette (F-4 a, Hergert, checked in the original p. 4460): A4 beating 2.00 Hz = 7.9 ct, increasing with the pitch
    s.courses = {{0, 0.0, 1.0}, {0, 2.0, 0.9}};  // M, M+
    // bass side 8′ and 4′ (ZV6 a): the 16′ of F1 would lie at 21.8 Hz, the lowest real reed around E1
    s.bassCourses = {{0, 0.0, 1.0}, {12, 0.0, 0.7}};
    s.bendByValve = true;  // ZV7 a: the half-pressed key
    // f₀ and reference: InstrumentTuneTool (IK2-10 a, IK2-11 a)
    return s;
}

ReedPerformance buildDefaultHarmonium()
{
    ReedPerformance s;
    s.name = "Harmonium";
    s.noteMin = 48;  // C3 … F6 (Indian hand harmonium, open)
    s.noteMax = 89;
    const std::string who = "harmonium (C3-F6), laws through the measured reeds C3 (Cottingham 1998: 150 N/m, 0.21 g, 4 mm wide, about "
                            "4 cm, zeta 0.006) and B5 (Puranik & Scavone 2023: 16 x 2 x 0.4 mm brass, rest 0.1 mm): ";
    s.lengthM = law(s, 29.6e-3, -0.463, EvidenceLevel::Calculation, who + "length 29.6 mm at C4, exponent -0.463" + kDerivation,
                       {"cottingham1998", "puranik2023"});
    s.widthM = law(s, 3.19e-3, -0.35, EvidenceLevel::Calculation, who + "width 3.19 mm at C4, exponent -0.35 (4 mm, 2 mm)" + kDerivation,
                       {"cottingham1998", "puranik2023"});
    s.arealMass = law(s, 5.81, -0.187, EvidenceLevel::Calculation,
                             who + "mass per area 5.81 kg/m2 at C4, exponent -0.187 (C3 M/S_r 6.56, B5 (4/3) rho h 4.53)" + kDerivation,
                             {"cottingham1998", "puranik2023"});
    s.restM = law(s, 0.296e-3, -0.81, EvidenceLevel::Calculation,
                     who + "rest opening 0.296 mm at C4, exponent -0.81: B5 0.1 mm measured, C3 0.5 mm derived from threshold and pitch "
                           "minimum (Cottingham, Reed, Busha 1999 Fig. 3)" + kDerivation,
                     {"puranik2023", "cottingham-reed-busha1999"});
    s.sideGapM = law(s, 0.1e-3, -0.5, EvidenceLevel::Open, who + "side gap 0.10 mm at C4, exponent -0.5 (assumption)" + kDerivation,
                            {"lumiviz"});
    s.zeta = law(s, 0.00314, -1.0, EvidenceLevel::Open,
                    who + "damping 0.006 at C3 measured (Cottingham 1998); falling as 1/f is an assumption — with 0.006 for all keys the "
                          "thick brass reed B5 cannot speak below 2 zeta x closing pressure, about 210 Pa, but sounds at 0.2 kPa (Puranik & "
                          "Scavone 2023)" + kDerivation,
                    {"cottingham1998", "puranik2023"});
    s.channelLengthM = law(s, 120e-3, -0.42, EvidenceLevel::Calculation, who + "channel length 120 mm at C4, derived from the build-up" + kDerivation,
                            {"lumiviz"});
    s.channelAreaM2 = law(s, 3.45e-3 * 2e-3, 0.0, EvidenceLevel::Open, who + "channel area 3.45 x 2 mm2 (open)", {"lumiviz"});
    s.valveAreaM2 = law(s, 4e-6, -0.6, EvidenceLevel::Calculation,
                               who + "pallet 4 mm2 at C4, exponent -0.6; derived from the pitch over the pressure at C3, about -24 cent/kPa "
                                     "measured (Cottingham, Reed, Busha 1999)" + kDerivation,
                               {"cottingham-reed-busha1999"});
    s.reedChamberM3 = law(s, 1e-6, -0.9, EvidenceLevel::Calculation, who + "chamber 1 cm3 at C4, exponent -0.9, derived with the pallet" + kDerivation,
                          {"lumiviz"});
    // reed chamber pressure 0.2–1.5 kPa "in a real harmonium" (Puranik & Scavone 2023, checked in the original p. 1810)
    s.windMinPa = 200.0;
    s.windMaxPa = 1500.0;
    s.housingLowPassHz = 3000.0;  // DAFx23: 10 biquads (values not available) — open
    // f₀ and reference: InstrumentTuneTool (IK2-10 a, IK2-11 a)
    return s;
}

ReedPerformance buildDefaultMelodica()
{
    ReedPerformance s;
    s.name = "Melodica";
    s.noteMin = 53;  // F3 … C6 (32 keys, open)
    s.noteMax = 84;
    // ZH2 a: the laws of the accordion D3, one rank, breath pressure like the bellows — all assumption, "unmeasured"
    trebleD3(s, "melodica (F3-C6) as the accordion treble D3 (ZH2 a, assumption, unmeasured): ");
    s.windMinPa = 200.0;
    s.windMaxPa = 1600.0;
    s.bendByValve = true;  // ZV7 a
    // f₀ and reference: InstrumentTuneTool (IK2-10 a, IK2-11 a)
    return s;
}

ReedPerformance buildDefaultHarmonica()
{
    ReedPerformance s;
    s.name = "Mundharmonika";
    s.noteMin = 60;  // diatonic in C (Richter): blow C4 … C7, draw D4 … A6
    s.noteMax = 96;
    const std::string who = "harmonica (C4-C7), anchor the reed of Millot & Baumann 2007 (Lee Oskar, 444 Hz: 12.95 x 2.1 mm, 47.9 N/m, "
                            "rest 0.528 mm, gap 50 um, Q = 95, reed 110 um, plate 900 um — Tab. 2 p. 14): ";
    s.lengthM = law(s, 16.2e-3, -0.427, EvidenceLevel::Calculation,
                       who + "length 16.2 mm at C4, exponent -0.427 through the slot lengths 17 ... 7 mm (Harp-L, D. Payne 2009, low "
                             "weight); gives 13.6 mm at 444 Hz against 12.95 measured" + kDerivation,
                       {"millot2007", "harp-l-seydel"});
    s.widthM = law(s, 2.1e-3, 0.0, EvidenceLevel::Source, who + "width 2.1 mm over the range", {"millot2007"});
    s.arealMass = law(s, 0.656, -0.7, EvidenceLevel::Calculation, who + "mass per area 0.656 kg/m2 at C4, exponent -0.7" + kDerivation,
                             {"millot2007"});
    s.restM = law(s, 0.765e-3, -0.7, EvidenceLevel::Calculation,
                     who + "rest opening 0.765 mm at C4, exponent -0.7 (rest plus half the thickness, 0.583 mm, at 444 Hz); the "
                           "amplitude lies at 25-35 % of the length at C4 — workshops gap 0.15-0.2 mm (forums), not taken" + kDerivation,
                     {"millot2007"});
    s.sideGapM = law(s, 0.05e-3, 0.0, EvidenceLevel::Source, who + "side gap 50 um", {"millot2007"});
    s.zeta = law(s, 1.0 / (2.0 * 95.0), 0.0, EvidenceLevel::Source, who + "Q = 95", {"millot2007"});
    s.channelLengthM = law(s, 60e-3, -0.42, EvidenceLevel::Calculation, who + "channel 60 mm at C4 with the length, derived" + kDerivation,
                            {"lumiviz"});
    s.channelAreaM2 = law(s, 3.45e-3 * 2e-3, 0.0, EvidenceLevel::Open, who + "channel area 3.45 x 2 mm2 (open)", {"lumiviz"});
    s.valveAreaM2 = law(s, 3e-4, 0.0, EvidenceLevel::Open, who + "the mouth channel open, no pallet (3 cm2)", {"lumiviz"});
    s.reedChamberM3 = law(s, 14.8e-3 * 14.6e-3 * 20e-3, 0.0, EvidenceLevel::Open, who + "chamber 4.3 cm3 (open, IC)", {"lumiviz"});
    // breath pressure 150–1 000 Pa — assumption (Millot computes with 570 and 783 Pa; the measured reed chokes above
    // 1.9 kPa)
    s.windMinPa = 150.0;
    s.windMaxPa = 1000.0;
    // f₀ and reference: InstrumentTuneTool (IK2-10 a, IK2-11 a)
    return s;
}

}  // namespace lumi::core_models::reed
