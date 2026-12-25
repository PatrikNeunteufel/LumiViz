/**
 * @file Defaults.cpp
 * @brief InstrumentModels, core `struckString`: defaults for clavinet, hammered dulcimer, cimbalom (F-6 b: from
 *        literature and model, unmeasured)
 *
 * Taken over from IC `rechnung/klassen/01_hammer_saite/SaitenDefaults.cpp` (`bb7e6d6`), the values verbatim;
 * changed (Instrumente_IC_Konzept.md 34i-3): `normalize` is `core::normalizeByTable` (IK2-10 a, the reference is a
 * value of the table — set by `InstrumentTuneTool --reference`); the sources per curve (WZ1 a) are set by `withSources`.
 *
 * Evidence level as in `klassen/04_platte_stab/Defaults.cpp`: *source* = checked in the original (Gabrielli et al. 2013, IC
 * session 1), *report only* = wording in the report `recherche/2026-10-26_upright_honkytonk_cimbalom.md` or
 * `…_cp70_clavinet.md`, *calculation*, *open* (default with a reason). Table of all quantities:
 * `klassen/Klasse 1 - Hammer-Saite/modell.md`.
 */
#include "InstrumentModels/hammer/HammerString.hpp"
#include "InstrumentModels/struckstring/StruckString.hpp"

#include <cmath>
#include <initializer_list>
#include <numbers>
#include <string>

namespace lumi::core_models::struckstring
{

namespace
{

constexpr double kPi = std::numbers::pi;

Curve constant(double w, EvidenceLevel b, const std::string& h, const StringPerformance& s)
{
    return constantCurve(w, b, h, s.noteMin, s.noteMax);
}

/// Transfer a curve of the grand piano to this key range (the same sample points).
Curve fromGrandPiano(const Curve& k, const std::string& what)
{
    Curve c = k;
    c.evidenceLevel = EvidenceLevel::Open;
    c.origin = what + " vom Fluegel uebertragen (Vorbild, an Salamander gemessen) — offen";
    return c;
}

/// The keys of the sources per curve (WZ1 a), per instrument from the origin above — explicit, not by names in the
/// text (the B of the clavinet names Gabrielli, but the value 10⁻⁴ is open). Whatever is set without a source carries
/// `lumiviz`; a curve transferred from the grand piano carries the measurement on *Salamander*.
void withSources(StringPerformance& s)
{
    for (Curve* k : {&s.lengthM, &s.diameterMm, &s.inharmonicity, &s.t60S, &s.t60LateS, &s.decayHigh, &s.course, &s.detuneCent,
                     &s.polarizationAngleDegrees, &s.polarizationCent, &s.horizontalRatio, &s.strikePosition, &s.damperT60S,
                     &s.yarnT60S, &s.sliderT60S})
        k->sources = {"lumiviz"};
    if (s.name == "Clavinet")
    {
        // T60 "20 s or more" (Gabrielli et al. 2013, report only): the limit from the source, set to 10 s
        s.t60S.sources = s.t60LateS.sources = {"gabrielli2013"};
        // CL1 a (S183): the gauges per key from two dealers (report only), the number of wound strings from Gabrielli
        s.diameterMm.sources = {"vintagevibe-clavinet-strings", "electrickeys-clavinet-strings", "gabrielli2013"};
        return;
    }
    // Hammered dulcimer, cimbalom: length, mass, B from the tension table (Peterson 2005, report only); the decay
    // transferred from the grand piano (measured on Salamander), because Peterson calls it "comparable to that of an
    // undamped piano"
    s.lengthM.sources = s.diameterMm.sources = s.inharmonicity.sources = {"peterson2005"};
    s.t60S.sources = s.t60LateS.sources = {"salamander", "peterson2005"};
    s.decayHigh.sources = {"salamander"};
}

/// Peterson 2005 (Acoustics Today, tension table right treble bridge; report only, wording in the report): tone, radius
/// (inches), length (inches), tension (lb) — G5 0.009/9/35, D5 0.010/12/43, G4 0.010/15/30, D4 0.011/18/29,
/// G♯3 0.012/21/21 — for the last row the report gives "G#3 196"; 196 Hz is G3, the frequency is used (MIDI 55). Steel
/// ρ = 7850 kg/m³, E = 2·10¹¹ Pa (textbook, open).
struct PetersonRow
{
    int note;
    double radiusInch, lengthInch, tensionLb;
};
constexpr PetersonRow kPeterson[] = {{55, 0.012, 21, 21}, {62, 0.011, 18, 29}, {67, 0.010, 15, 30}, {74, 0.010, 12, 43}, {79, 0.009, 9, 35}};

StringPerformance dulcimerLike(const std::string& name, int from, int to)
{
    StringPerformance s;
    s.name = name;
    s.noteMin = from;
    s.noteMax = to;
    const std::string peterson = "Peterson 2005, Spannungstabelle (nur Bericht)";
    for (const PetersonRow& z : kPeterson)
    {
        const double r = z.radiusInch * 0.0254;
        const double l = z.lengthInch * 0.0254;
        const double t = z.tensionLb * 4.44822;
        s.lengthM.points.push_back({z.note, l});
        s.diameterMm.points.push_back({z.note, 2.0 * r * 1e3});  // CL1 a (S183): the diameter; the core computes μ = ρπd²/4
        const double d = 2.0 * r;
        s.inharmonicity.points.push_back({z.note, kPi * kPi * kPi * 2e11 * d * d * d * d / (64.0 * t * l * l)});
    }
    s.lengthM.evidenceLevel = s.diameterMm.evidenceLevel = EvidenceLevel::Open;
    s.lengthM.origin = peterson + "; ausserhalb G♯3–G5 der Randwert (offen)";
    s.diameterMm.origin = "2r mit r aus " + peterson + "; ausserhalb G♯3–G5 der Randwert (offen)";
    s.inharmonicity.evidenceLevel = EvidenceLevel::Calculation;
    s.inharmonicity.origin = "B = π³Ed⁴/(64TL²) (Lehrbuch) mit d, T, L aus " + peterson + " (Rechnung)";
    const hammer::HammerString& f = hammer::defaultHammerString();
    s.t60S = fromGrandPiano(f.decayLateS, "„sustain … comparable to that of an undamped piano“ (Peterson 2005, nur Bericht): T60 der zweiten Stufe");
    s.t60LateS = s.t60S;
    s.decayHigh = fromGrandPiano(f.decayHigh, "hohe Teiltoene");
    s.course = constant(2.0, EvidenceLevel::Open, "offen: zwei Saiten je Chor (Bericht: 2–5)", s);
    s.detuneCent = constant(0.3, EvidenceLevel::Open,
                              "offen: 0,3 Cent — der doppelte Ausklang „can not be found in hammered dulcimers“ (Mayer & Rust 2010 nach "
                              "Peterson, nur Bericht), also eng gestimmt", s);
    s.polarizationAngleDegrees = constant(0.0, EvidenceLevel::Open, "offen: ohne zweite Ebene", s);
    s.polarizationCent = constant(0.01, EvidenceLevel::Open, "Untergrenze (L11)", s);
    s.horizontalRatio = constant(0.0, EvidenceLevel::Open, "offen", s);
    s.strikePosition = constant(0.15, EvidenceLevel::Open, "offen: nahe dem Steg (Einschaetzung)", s);
    s.excitation = Excitation::Mallet;
    // Mallet 8–12 g (Peterson 2005: "Standard wooden dulcimer hammers are much lighter (8-12 grams)", report only);
    // the stiffness of the wooden head from the Orff mallet (Rucz & Ulveczki 2021 tab. 1, transferred, open)
    s.mallet.massKg = 0.010;
    s.mallet.q0 = 5e7 * std::pow(1e-3, 1.5);
    s.mallet.p = 1.5;
    s.tempoMax = 4.0;
    s.oversampling = 32;
    s.bridgeDivision = 0.6;  // 3 : 2 (Peterson 1994, report only); the long part is struck
    s.centerBridgeCoupling = 0.5;  // open: half of the losses of the first stage goes via the bridge (estimate)
    s.damper = false;   // "hammered dulcimer without dampers" (report)
    // Sympathetic resonance of the other courses (deluxe, per clip — T2 a, K2 F-3 a); coupling as at the middle bridge
    // (open)
    s.sympatheticResonance = true;
    s.sympatheticCoupling = 0.5;
    s.damperT60S = constant(0.3, EvidenceLevel::Open, "ohne Daempfer", s);
    s.yarnT60S = constant(1.0, EvidenceLevel::Open, "ohne Bedeutung", s);
    s.sliderT60S = constant(1.0, EvidenceLevel::Open, "ohne Bedeutung", s);
    s.pickupPoint = PickupPoint::Bridge;
    s.label = "Deluxe, ungemessen (keine freie Aufnahme; F-1 a: Hackbrett und Cimbalom tragen die Marke Deluxe)";
    return s;
}

}  // namespace

StringPerformance buildDefaultClavinet()
{
    StringPerformance s;
    s.name = "Clavinet";
    s.noteMin = 29;  // F1–E6, 60 keys (open)
    s.noteMax = 88;
    s.lengthM = constant(0.5, EvidenceLevel::Open,
                      "offen: 0,5 m — bestimmt die Lage der Tonabnehmer relativ (Steg 4 cm fest); eine Laengentabelle je Taste fehlt (Remaggi 2012: "
                      "67,8 cm bei 161 Hz)", s);
    // CL1 a (S183): the gauges per key after Vintage Vibe (count 10/5/9/3/33) and Electric Keys — .032″ F1–D2, .028″
    // D♯2–G2, .022″ G♯2–E3, .011″ F3–G3, .009″ G♯3–E6 (report only; Gabrielli 2013: "the first 23 strings wound",
    // original .008″ instead of .009″); the winding computed as steel (the whole diameter counts at the pickup —
    // material not documented anywhere, open)
    s.diameterMm = curveFromPoints({{29, 0.8128}, {38, 0.8128}, {39, 0.7112}, {43, 0.7112}, {44, 0.5588}, {52, 0.5588},
                                       {53, 0.2794}, {55, 0.2794}, {56, 0.2286}, {88, 0.2286}},
                                      EvidenceLevel::Open,
                                      "Staerken je Taste .032/.028/.022/.011/.009 Zoll (Vintage Vibe, Electric Keys: nur Bericht; Gabrielli 2013: 23 "
                                      "umsponnen); Umspinnung als Stahl gerechnet (offen) — S183 CL1 a, Herleitung "
                                      "2026-11-09_S183_vorgaben_je_taste.md §4");
    s.inharmonicity = constant(1e-4, EvidenceLevel::Open, "offen: B je Taste bei Gabrielli et al. 2013 Tab. 1 (nur Bericht, Werte nicht im Repo)", s);
    s.t60S = constant(10.0, EvidenceLevel::Open, "offen: T60 „20 s or more“ (Gabrielli, nur Bericht) — 10 s", s);
    s.t60LateS = s.t60S;
    s.decayHigh = constant(0.3, EvidenceLevel::Open, "offen", s);
    s.course = constant(1.0, EvidenceLevel::Calculation, "eine Saite je Taste", s);
    s.detuneCent = constant(0.0, EvidenceLevel::Calculation, "eine Saite", s);
    s.polarizationAngleDegrees = constant(0.0, EvidenceLevel::Open, "offen: ohne zweite Ebene", s);
    s.polarizationCent = constant(0.01, EvidenceLevel::Open, "Untergrenze (L11)", s);
    s.horizontalRatio = constant(0.0, EvidenceLevel::Open, "offen", s);
    s.strikePosition = constant(0.0, EvidenceLevel::Calculation, "die Tangente trifft das Ende des klingenden Teils", s);
    s.excitation = Excitation::Tangent;
    s.tempoMax = 4.0;  // "1 to 4 m/s" (Gabrielli et al. 2013 p. 11, checked in the original)
    s.tangentTravelMm = 1.0;  // open
    s.oversampling = 32;
    s.damper = false;
    s.damperT60S = constant(0.3, EvidenceLevel::Open, "ohne Bedeutung (das Garn daempft)", s);
    s.wholePerSounding = std::exp2(3.0 / 12.0);  // −3 semitones after the release (Gabrielli p. 6, checked in the original)
    s.yarnT60S = constant(0.15, EvidenceLevel::Open, "offen: die Garnwicklung daempft die ganze Saite (Einschaetzung)", s);
    s.sliderT60S = constant(0.3, EvidenceLevel::Open, "offen: Daempferschieber in Stellung 1 (Einschaetzung)", s);
    s.keyPressureLimitCent = 0.0;  // decision after FRAGEN_KONSOLIDIERT / K1 F-4-1 a: limit 0 until there is a measurement
    s.pickupPoint = PickupPoint::Magnetic;
    s.pickupPositions = {0.10, 0.30};  // open: placements after Remaggi 2012 (4 cm and 6.5–18.5 cm from the end, report
                                       // only) on 0.5 m
    s.amplifier = true;  // shelf −3 dB/130 Hz, +3 dB/4 kHz (Gabrielli et al. 2013 p. 6, checked in the original); tone
                         // switches open
    s.label = "ungemessen (keine freie Aufnahme, F-6 b)";
    withSources(s);
    return s;
}

StringPerformance buildDefaultDulcimer()
{
    StringPerformance s = dulcimerLike("Hackbrett", 43, 86);
    withSources(s);
    return s;
}

StringPerformance buildDefaultCimbalom()
{
    StringPerformance s = dulcimerLike("Cimbalom", 38, 88);
    s.course = curveFromPoints({{38, 3.0}, {55, 3.0}, {56, 4.0}, {88, 4.0}}, EvidenceLevel::Open,
                             "vier Saiten im Diskant, drei im Bass (Wikipedia „Cimbalom“, nur Bericht); Grenze offen");
    // Mallets with cotton ("two sticks, often with cotton-wound tips", Wikipedia, report only): a soft felt —
    // Stulov as for the grand piano at MIDI 40 (transferred, open)
    s.mallet = ImpulseExciter{};
    s.mallet.massKg = 0.010;
    s.mallet.q0 = hammer::stulovHammerStiffness(20);
    s.mallet.p = hammer::stulovHammerExponent(20);
    s.mallet.eps = hammer::stulovHammerHysteresis(20);
    s.mallet.tauS = hammer::stulovHammerRelaxationUs(20) * 1e-6;
    s.damper = true;  // damper bar on the pedal; damped without the pedal (report)
    s.damperT60S = constant(0.3, EvidenceLevel::Open, "offen: Daempferleiste (Einschaetzung)", s);
    withSources(s);
    return s;
}

}  // namespace lumi::core_models::struckstring
