/**
 * @file Defaults.cpp
 * @brief InstrumentModels, family 4: the defaults of the ten instruments (`buildDefaults…()`), with origin per
 *        quantity, and the limits (`sanitizeToneBarPerformance`)
 *
 * Taken over from IC `rechnung/klassen/04_platte_stab/Defaults.cpp` (`bb7e6d6`), the values verbatim; changed
 * (Instrumente_IC_Konzept.md 34g-3, adoption journal): the level of the partner is not searched here through the model
 * but is a tuned value with a target (`partnerTargetNote`, `partnerTargetDb`; KS2 a, tuner in
 * `InstrumentMeasure/ToneBarTuning`); `normalize` is `core::normalizeByTable` (IK2-10 a); the windows of the bow are tuned by
 * the tuner (KS3 a, instead of `Tuning.inc`); the label "unmeasured" follows from the origin (IK2-9). The sources
 * per value (WZ1 a) are set by `withSources` at the end of each default.
 *
 * **Origin** (AUFTRAG_BAU §4 item 2): *source* = checked in the original ourselves (IC session 1 in full text, noted as
 * such in the design; Rucz & Ulveczki 2021 was in the cache of the session, not in the repo); *report only* = from an
 * agent report under `recherche/` with wording, not checked against the source — evidence level "open"; *calculation* =
 * derived, the calculation is given here; *open* = default with a reason, to be set by the measured quantity from
 * `messplan.md`. The table of all quantities is in `klassen/Klasse 4 - Platte und Stab/modell.md`, the open points in
 * `offen.md`.
 *
 * Order after F-1 a (T8 a): core on marimba, xylophone, vibraphone, glockenspiel → tubular bells, celesta,
 * kalimba → Rhodes, Wurlitzer with pickup → steel drum as deluxe; nothing postponed, marked as
 * unmeasured.
 */
#include "InstrumentModels/tonebar/ToneBar.hpp"

#include "InstrumentModels/common/Beam.hpp"
#include "InstrumentModels/hammer/HammerString.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <utility>

namespace lumi::core_models::tonebar
{

namespace
{

constexpr double kPi = std::numbers::pi;

/// Rucz & Ulveczki 2021, tab. 1 (p. 5), Orff xylophone F4 made of rosewood: bar 348.8 Hz, ξ_m,1 = 2.57·10⁻⁴, 96.7 g;
/// resonator 349.1 Hz, ξ_a,1 = 8.8·10⁻³; mallet 25 g, K_M = 5·10⁷ N/m^1.5 (Hertz, eq. 6), contact 0.6 ms at
/// 1 m/s (checked in the original, IC session 1, `modell-entwurf.md` §3, §5).
constexpr double kRuczToneBarHz = 348.8;
constexpr double kRuczXiToneBar = 2.57e-4;
constexpr double kRuczMassKg = 0.0967;
constexpr double kRuczTubeHz = 349.1;
constexpr double kRuczXiTube = 8.8e-3;
constexpr double kRuczMalletKg = 0.025;
constexpr double kRuczMalletK = 5e7;  // N/m^1,5
/// "by as much as 15 dB" (Rucz p. 7): a tuned resonator raises the level by this much.
constexpr double kRuczResonatorDb = 15.0;
const std::string kRucz = "Rucz & Ulveczki 2021, ICSV27, Tab. 1 S. 5 (nachgelesen IC Session 1)";

/// The keys of the sources per curve (WZ1 a) from the origin that IC keeps per quantity: a table from names in the text
/// to keys of the register (`asset/loop/instrument_quellen.json`); a curve without a named source (calculation,
/// estimate, open) carries `lumiviz`. The guard `*Instrument sources*` checks every key.
void withSources(Curve& k)
{
    static const std::pair<const char*, const char*> kTable[] = {
        {"Rucz", "rucz2021"},           {"Chapman", "chapman2006"},       {"Falaize", "falaize2015"},
        {"Soenderbo", "soenderbo2024"}, {"Pfeifle", "pfeifle2017"},       {"Thomas, Monteil", "thomas2014"},
        {"CCRMA", "ccrma"},
        // S183 (LP2 b): the reeds per key from dealer and forum reports and the service manual (all report only)
        {"Vintage Vibe", "vintagevibe-wurlitzer-reeds"}, {"DocWurly", "epforum-wurlitzer-reeds"}, {"Paleophone", "paleophone-wurlitzer-reeds"},
        {"Service Manual", "wurlitzer-manual-200"},     {"cmuse", "cmuse-kalimba"},
    };
    // not in the table: La Favre (torsion "without a number") and the patent (damper "unclear") — the values there are
    // estimates, not from the source; likewise Iowa (named only as the target of a later measurement)
    k.sources.clear();
    for (const auto& [name, key] : kTable)
        if (k.origin.find(name) != std::string::npos) k.sources.emplace_back(key);
    if (k.sources.empty()) k.sources.emplace_back("lumiviz");
}

void withSources(ToneBarPerformance& s)
{
    for (Curve* k : {&s.fundamentalPerNote, &s.ratio2, &s.ratio3, &s.t60S, &s.dampingExponent, &s.massKg, &s.torsionRatio,
                     &s.torsionT60S, &s.radiationExponent, &s.partnerRatio, &s.partnerXi, &s.couplingPerCritical, &s.partnerRadiation,
                     &s.strikePosition, &s.transverseOffset, &s.damperT60S, &s.pickupPosition})
        withSources(*k);
    for (Curve& k : s.bowForceLow) withSources(k);
    for (Curve& k : s.bowForceHigh) withSources(k);
}

Curve constant(double w, EvidenceLevel b, const std::string& h, const ToneBarPerformance& s)
{
    return constantCurve(w, b, h, s.noteMin, s.noteMax);
}

double hzOf(int note)
{
    return 440.0 * std::exp2((note - 69) / 12.0);
}

/// T60 at a constant damping ratio ξ over the key range: T60 = ln1000/(ξ·2πf); points at the edges and the middle (in
/// ln T60 linear in the note — exact for f = 440·2^((n−69)/12)).
Curve t60AtXi(double xi, const ToneBarPerformance& s, EvidenceLevel b, const std::string& h)
{
    Curve k;
    for (const int n : {s.noteMin, (s.noteMin + s.noteMax) / 2, s.noteMax}) k.points.push_back({n, kLn1000 / (xi * 2.0 * kPi * hzOf(n))});
    k.evidenceLevel = b;
    k.origin = h;
    return k;
}

ImpulseExciter ruczMallet()
{
    ImpulseExciter a;
    a.massKg = kRuczMalletKg;
    a.q0 = kRuczMalletK * std::pow(1e-3, 1.5);  // N/m^1,5 → N/mm^1,5
    a.p = 1.5;
    return a;
}

// --- S183 (LP2 b): the tongues of Wurlitzer and kalimba per key — derivation with sources and probes in
// `docs/modellierung/anbindung-ic/2026-11-09_S183_vorgaben_je_taste.md` ---------------------------------------------

constexpr double kSteelE = 200e9;     // Pa, spring steel (textbook)
constexpr double kSteelRho = 7850.0;  // kg/m³
constexpr double kInch = 0.0254;
/// Modal mass of the first mode of the cantilever per total mass with shape 1 at the tip — this is how the core
/// normalizes its shapes.
constexpr double kOverhangModalShare = 0.2427;
/// f₁ = 0.1615·t/L²·√(E/ρ) of the uniform cantilever ((β₁L)²/(2π·√12), β₁L = 1.8751).
constexpr double kOverhangFrequencyFactor = 0.1615;

/// The Wurlitzer reed no. n = MIDI − 32 (WU1 a): total length 3″ − n/20″ up to #20 (2″), from #21 on 1/44″ less each
/// down to
/// #64 (1″) — DocWurly (EP-Forum 2017) and Paleophone agree (report only); width per group .155/.129/.120/.110/.097″
/// (Vintage Vibe, Case Study 200A, report only); thickness of the reed .020″ up to #20, .026″ from #21 on (Vintage Vibe
/// 200A text, report only; the EP-Forum measures .024–.026″ on the 140B up to #42 and .022″ above); steel "Swedish
/// Sandvik" (service manual p. 2). Clamping c from reed #64 without solder (assumption); stiffness at the tip k =
/// E·w·t³/(4·L_free³); the solder from f₀: m_solder = k/(2πf₀)² − 0.2427·m_reed, not below 0 (the reed sounds in the
/// fundamental mode, Pfeifle 2017 p. DAFX-21); the mass that the core expects as a uniform bar: m = m_reed +
/// m_solder/0.2427 — 3.2 g (A1) … 0.2 g (C7), today 2 g fixed.
double wurlitzerMassKg(int n)
{
    const auto total = [](int k) { return (k <= 20 ? 3.0 - k / 20.0 : 2.0 - (k - 20) / 44.0) * kInch; };
    const auto width = [](int k) { return (k <= 14 ? 0.155 : k <= 20 ? 0.129 : k <= 42 ? 0.120 : k <= 50 ? 0.110 : 0.097) * kInch; };
    const auto thickness = [](int k) { return (k <= 20 ? 0.020 : 0.026) * kInch; };
    const double root = std::sqrt(kSteelE / kSteelRho);
    const double lFree64 = std::sqrt(kOverhangFrequencyFactor * thickness(64) * root / hzOf(96));
    const double c = total(64) - lFree64;
    const double l = total(n) - c;
    const double w = width(n);
    const double t = thickness(n);
    const double k = kSteelE * w * t * t * t / (4.0 * l * l * l);
    const double mReed = kSteelRho * w * t * l;
    const double omega = 2.0 * kPi * hzOf(32 + n);
    const double mSolder = std::max(0.0, k / (omega * omega) - kOverhangModalShare * mReed);
    return mReed + mSolder / kOverhangModalShare;
}

Curve wurlitzerMass()
{
    Curve k;
    for (const int n : {1, 7, 14, 15, 20, 21, 27, 33, 39, 42, 43, 50, 51, 57, 64}) k.points.push_back({32 + n, wurlitzerMassKg(n)});
    k.evidenceLevel = EvidenceLevel::Open;
    k.origin = "Rechnung je Zunge (wurlitzerMasseKg) aus Laenge (DocWurly, Paleophone), Breite und Dicke (Vintage Vibe 200A) — nur "
                 "Bericht — und dem Lot aus f0 (Grundmode nach Pfeifle 2017; Stahl nach dem Service Manual): 3,2 g (A1) … 0,2 g (C7); "
                 "S183 WU1 a, Herleitung 2026-11-09_S183_vorgaben_je_taste.md §2";
    return k;
}

/// The tongue of the kalimba (KA1 a): free length a(f) = A/√f with A = 91.8 cm·√Hz from Chapman 2006 tab. 1 p. 27
/// (a·√f₀ = 89 … 94 for the five tongues D3 … D4, checked in the original S183; cantilever f ∝ 1/a²), spring steel 1.2
/// × 5 mm ("around 1.2 millimeters is typical", cmuse, report only — with the uniform cantilever within 10–20 % of
/// Chapman's f₀, the rest is taken by the section behind the bridge): m = ρ·w·t·a — 3.6 g (D3) … 1.3 g (D6), today 3 g
/// fixed.
constexpr double kChapmanARootF = 0.918;  // m·√Hz
constexpr double kKalimbaThicknessM = 1.2e-3;
constexpr double kKalimbaWidthM = 5.0e-3;

Curve kalimbaMass(const ToneBarPerformance& s)
{
    Curve k;
    for (const int n : {s.noteMin, 62, 74, s.noteMax})
        k.points.push_back({n, kSteelRho * kKalimbaWidthM * kKalimbaThicknessM * kChapmanARootF / std::sqrt(hzOf(n))});
    k.evidenceLevel = EvidenceLevel::Open;
    k.origin = "Rechnung: m = ρ·w·t·a mit a(f) = 91,8 cm·√Hz/√f aus Chapman 2006 Tab. 1 (nachgelesen S183), Federstahl 1,2 × 5 mm "
                 "(cmuse, nur Bericht): 3,6 g (D3) … 1,3 g (D6); S183 KA1 a, Herleitung 2026-11-09_S183_vorgaben_je_taste.md §3";
    return k;
}

/// Common defaults of a wooden bar with an undercut (marimba, xylophone).
ToneBarPerformance woodToneBar(const std::string& name, int from, int to, double r2, double r3, const std::string& tuning)
{
    ToneBarPerformance s;
    s.name = name;
    s.noteMin = from;
    s.noteMax = to;
    s.fundamentalPerNote = constant(1.0, EvidenceLevel::Calculation, "der Stab klingt auf seiner ersten Biegemode", s);
    s.ratio2 = constant(r2, EvidenceLevel::Source, tuning, s);
    s.ratio3 = constant(r3, EvidenceLevel::Source, tuning, s);
    s.t60S = t60AtXi(kRuczXiToneBar, s, EvidenceLevel::Open,
                      "ξ_1 = 2,57e-4 aus " + kRucz + " (F4, Palisander); ueber den Umfang offen: fester ξ (T60 ∝ 1/f); "
                      "zu setzen an Iowa (M2)");
    s.dampingExponent = constant(0.0, EvidenceLevel::Open,
                                "offen: fester Verlustfaktor; Rucz S. 7: hoehere Teiltoene „significantly greater“ — erwartet "
                                "κ > 0; zu setzen an Iowa (M2)", s);
    s.massKg = constant(kRuczMassKg, EvidenceLevel::Open, "96,7 g aus " + kRucz + " (F4); ueber den Umfang offen (M4)", s);
    s.torsionRatio = constant(3.0, EvidenceLevel::Open,
                                 "offen, Platzhalter ohne Wirkung bei Versatz 0 (La Favre misst die erste Torsion — nur Bericht, "
                                 "ohne Zahl); zu setzen am Modalfit (M1)", s);
    s.torsionT60S = s.t60S;
    s.torsionT60S.origin = "offen: wie die erste Biegemode";
    s.radiationExponent = constant(0.0, EvidenceLevel::Open, "offen: alle Moden gleich gewichtet (Ausgang ist q̈, die Hoehen schon ∝ ω²); M3", s);
    s.partner = PartnerKind::TubeClosed;
    s.partnerRatio = constant(kRuczTubeHz / kRuczToneBarHz, EvidenceLevel::Source, "Resonator 349,1 Hz gegen Stab 348,8 Hz, " + kRucz, s);
    s.partnerXi = constant(kRuczXiTube, EvidenceLevel::Source, "ξ_a,1 = 8,8e-3, " + kRucz + "; ueber den Umfang offen (M5)", s);
    s.couplingPerCritical = constant(1.2, EvidenceLevel::Open,
                                 "offen: ueber der kritischen Kopplung (Rucz: T60 des Grundtons 0,7 s = Mittel der Daempfungen, das "
                                 "verlangt κ ≥ κ_c); 1,2 meidet die Entartung bei 1 (L11) und haelt die Schwebung unter 2 Hz; M5", s);
    s.partnerRadiation = constant(1.0, EvidenceLevel::Calculation, "gesetzt: +15 dB Pegel mit Rohr an F4 („by as much as 15 dB“, Rucz S. 7)", s);
    s.mallet = ruczMallet();
    s.strikePosition = constant(0.5, EvidenceLevel::Open, "offen: Mitte (messplan M3: „Mitte üblich“, Einschaetzung); Spur Schlaegel-Ort (T3b a)", s);
    s.transverseOffset = constant(0.0, EvidenceLevel::Open, "offen: auf der Laengsachse (dann ohne Torsion); M1", s);
    s.tempoMax = 5.0;
    s.damperT60S = constant(0.2, EvidenceLevel::Open, "ohne Daempfer", s);
    s.pickupPosition = constant(0.5, EvidenceLevel::Open, "akustisch — ohne Bedeutung", s);
    return s;
}

}  // namespace

ToneBarPerformance buildDefaultMarimba()
{
    // key range C2–C7 as in Iowa MIS (report only, instrument page)
    ToneBarPerformance s = woodToneBar("Marimba", 36, 96, 4.0, 10.0, "Unterschnitt „1 : 4 : 10“, Rucz & Ulveczki 2021 S. 1 (nachgelesen); CCRMA nennt 9,2 (nur Bericht)");
    // IC label "unmeasured" (IK2-9: follows from the origin here)
    s.partnerTargetNote = 65;  // KS2 a: the tuner sets the level through the model
    s.partnerTargetDb = kRuczResonatorDb;
    withSources(s);  // the reference: core::normalizeByTable (IK2-10 a)
    return s;
}

ToneBarPerformance buildDefaultXylophone()
{
    // key range F4–C8 as in Iowa MIS (report only); Rucz computed an Orff xylophone — the values apply here directly
    ToneBarPerformance s = woodToneBar("Xylophon", 65, 108, 3.0, 9.0, "„1 : 3 : 9“, Rucz & Ulveczki 2021 S. 1 (nachgelesen)");
    s.mallet = ruczMallet();
    s.partnerTargetNote = 65;  // KS2 a: the tuner sets the level through the model
    s.partnerTargetDb = kRuczResonatorDb;
    withSources(s);  // the reference: core::normalizeByTable (IK2-10 a)
    return s;
}

ToneBarPerformance buildDefaultVibraphone()
{
    // key range C3–F6 as in Iowa MIS (report only)
    ToneBarPerformance s = woodToneBar("Vibraphon", 48, 89, 4.0, 4.0 * 5.4039 / 2.7565, "1 : 4 (CCRMA, nur Bericht)");
    s.ratio3.evidenceLevel = EvidenceLevel::Open;
    s.ratio3.origin = "offen: ueber der zweiten Mode der Abstand des gleichfoermigen Balkens (4·5,404/2,757)";
    s.t60S = t60AtXi(1e-4, s, EvidenceLevel::Open,
                      "offen: ξ = 1e-4 (Aluminium daempft schwaecher als Palisander mit 2,57e-4, Einschaetzung); M2 an Iowa „Sustain“");
    s.massKg = constant(kRuczMassKg, EvidenceLevel::Open, "offen: wie der Palisanderstab bei Rucz (keine Masse eines Vibraphonstabs mit Quelle)", s);
    s.partnerXi.evidenceLevel = EvidenceLevel::Open;
    s.partnerXi.origin = "ξ_a aus " + kRucz + " uebertragen (dort Xylophon); M5";
    s.damper = DamperKind::Bar;
    s.damperT60S = constant(0.3, EvidenceLevel::Open,
                           "offen: Filzleiste (Patent: „halbe Amplitude in 1,5 s“ — nur Bericht, unklar ob gedaempft); M7 an Iowa „Dampen“", s);
    s.motor = true;
    s.residualOpening = 0.0;
    s.runUpS = 0.5;
    // bowed (T1 a, K4 F-4 a): the bow at the end of the bar; friction, static friction and path v_B transferred from
    // family 3 (open), the windows of the force on the model (the tuner, KS3 a)
    s.bow = true;
    s.bowPosition = 0.0;
    s.partnerTargetNote = 65;  // KS2 a: the tuner sets the level through the model
    s.partnerTargetDb = kRuczResonatorDb;
    withSources(s);  // the reference: core::normalizeByTable (IK2-10 a)
    return s;
}

ToneBarPerformance buildDefaultGlockenspiel()
{
    // key range G5–C8 (CCRMA, report only)
    ToneBarPerformance s = woodToneBar("Glockenspiel", 79, 108, 2.7565, 5.4039, "gleichfoermiger Stahlstab ohne Unterschnitt: frei–frei 1 : 2,757 : 5,404 (Rechnung, Balken)");
    s.ratio2.evidenceLevel = s.ratio3.evidenceLevel = EvidenceLevel::Calculation;
    s.t60S = t60AtXi(1e-4, s, EvidenceLevel::Open, "offen: ξ = 1e-4 (Stahl, Einschaetzung); M2 an Iowa „Bells“");
    s.dampingExponent = constant(1.0, EvidenceLevel::Open, "offen: CCRMA „All but the lowest transverse mode die out quickly“ (nur Bericht) → κ = 1", s);
    s.massKg = constant(0.05, EvidenceLevel::Open, "offen: 50 g (Einschaetzung, kleiner Stahlstab); M4", s);
    s.partner = PartnerKind::None;
    s.mallet = ruczMallet();
    withSources(s);  // the reference: core::normalizeByTable (IK2-10 a)
    return s;
}

ToneBarPerformance buildDefaultTubularBells()
{
    // key range C3–F4 as in Freesound sgossner (report only)
    ToneBarPerformance s = woodToneBar("Roehrenglocken", 48, 65, 2.7565, 5.4039, "frei–freies Rohr (Biegung wie ein Balken): 1 : 2,757 : 5,404 (Rechnung)");
    s.ratio2.evidenceLevel = s.ratio3.evidenceLevel = EvidenceLevel::Calculation;
    const std::vector<double> v = freeFreeRatios(4);
    s.fundamentalPerNote = constant(2.0 / v[3], EvidenceLevel::Open,
                          "gehoert wird eine Oktave unter Mode 4 (CCRMA, nur Bericht): f_1 = 2·f_Note/(f_4/f_1), f_4/f_1 = 8,933 (Rechnung)", s);
    s.t60S = t60AtXi(5e-5, s, EvidenceLevel::Open, "offen: ξ = 5e-5 (Messingrohr klingt lang, Einschaetzung); M2");
    s.massKg = constant(1.0, EvidenceLevel::Open, "offen: 1 kg (Einschaetzung, Messingrohr um 1,5 m)", s);
    s.strikePosition = constant(0.02, EvidenceLevel::Open, "offen: am oberen Rand (Stopfen, CCRMA nur Bericht)", s);
    s.partner = PartnerKind::None;
    s.damper = DamperKind::Bar;
    s.damperT60S = constant(0.5, EvidenceLevel::Open, "offen: Pedal-Daempfer (Einschaetzung)", s);
    withSources(s);  // the reference: core::normalizeByTable (IK2-10 a)
    return s;
}

ToneBarPerformance buildDefaultCelesta()
{
    // key range C4–C8 open (no technical source, design §4)
    ToneBarPerformance s = woodToneBar("Celesta", 60, 108, 2.7565, 5.4039, "offen: gleichfoermiger Stahlstab (keine Fachquelle)");
    s.ratio2.evidenceLevel = s.ratio3.evidenceLevel = EvidenceLevel::Open;
    s.t60S = t60AtXi(1e-4, s, EvidenceLevel::Open, "offen: ξ = 1e-4 (Stahl, Einschaetzung)");
    s.massKg = constant(0.03, EvidenceLevel::Open, "offen: 30 g (Einschaetzung)", s);
    s.partner = PartnerKind::SingleMode;  // the wooden box per tone as an air cavity with one mode (T4 a)
    s.partnerRatio = constant(1.0, EvidenceLevel::Open, "offen: der Kasten auf den Grundton gestimmt (Entwurf §4: „wie Kalimba oder Rohr“)", s);
    s.partnerXi = constant(kRuczXiTube, EvidenceLevel::Open, "offen: wie das Rohr bei Rucz", s);
    // the hammer: felt after Stulov & Kartofelev 2009 eq. 9 (via the model it follows), at the key — transferred from
    // the grand piano; ε and Q0 since HS-3 a (S187) after Kartofelev & Stulov 2014, the contact 32-fold (τ0 ≈ 1.8 µs,
    // like the grand piano)
    s.mallet.massKg = hammer::stulovHammerMassG(88 - 20) * 1e-3;
    s.mallet.q0 = hammer::stulovHammerStiffness(88 - 20);
    s.mallet.p = hammer::stulovHammerExponent(88 - 20);
    s.mallet.eps = hammer::stulovHammerHysteresis(88 - 20);
    s.mallet.tauS = hammer::stulovHammerRelaxationUs(88 - 20) * 1e-6;
    s.oversampling = 32;
    s.damper = DamperKind::Single;
    s.damperT60S = constant(0.2, EvidenceLevel::Open, "offen: wie der Daempfer des Fluegels im Diskant (Vorbild 0,2 s)", s);
    s.partnerTargetNote = 84;  // KS2 a: the tuner sets the level through the model
    s.partnerTargetDb = kRuczResonatorDb;
    // the target +15 dB is transferred from the tube in Rucz (open) — in IC this was noted at the level that was set
    withSources(s);  // the reference: core::normalizeByTable (IK2-10 a)
    return s;
}

ToneBarPerformance buildDefaultKalimba()
{
    ToneBarPerformance s;
    s.name = "Kalimba";
    s.noteMin = 50;  // D3 … open (Chapman measures D3 and D4)
    s.noteMax = 86;
    s.cantilever = true;
    s.excitation = Excitation::Pluck;
    s.fundamentalPerNote = constant(1.0, EvidenceLevel::Calculation, "die Zunge klingt auf ihrer ersten Mode", s);
    // Chapman's note names are piano notes: his "D3" is 293.7 Hz = MIDI 62, "D4" 587.3 Hz = MIDI 74 (until S182 at 50/62)
    s.ratio2 = curveFromPoints({{62, 5.86}, {74, 5.30}}, EvidenceLevel::Source,
                                     "Chapman 2006, Tab. 1 S. 27: D3 (293,7 Hz) 5,86, D4 (587,3 Hz) 5,30 (nachgelesen S183)");
    s.ratio3 = curveFromPoints({{62, 5.86 * 2.8}, {74, 5.30 * 2.8}}, EvidenceLevel::Open,
                                     "offen: Abstand des Kragbalkens (β3/β2)² = (7,855/4,694)² = 2,80 (Rechnung)");
    s.t60S = constant(2.0, EvidenceLevel::Open, "offen: 2 s (Chapman: „two exponentially damped sinusoids“ ohne Zahl)", s);
    s.dampingExponent = constant(0.0, EvidenceLevel::Open, "offen", s);
    s.massKg = kalimbaMass(s);  // KA1 a (S183): per key from Chapman's lengths, instead of 3 g fixed
    s.torsionRatio = constant(0.0, EvidenceLevel::Open, "ohne Torsion", s);
    s.torsionT60S = s.t60S;
    s.radiationExponent = constant(0.0, EvidenceLevel::Open, "offen", s);
    s.strikePosition = constant(1.0, EvidenceLevel::Open, "an der freien Spitze gezupft", s);
    s.transverseOffset = constant(0.0, EvidenceLevel::Open, "auf der Achse", s);
    s.tempoMax = 5.0;     // without meaning when plucking (KA1 a: the force)
    s.pluckForceN = 3.0;   // open: a strong thumb (estimate); the reference cancels the magnitude, what counts is the
                           // shape δ ∝ a³
    s.damperT60S = constant(0.2, EvidenceLevel::Open, "ohne Daempfer", s);
    s.pickupPosition = constant(1.0, EvidenceLevel::Calculation, "ohne Bedeutung: die Kraft an der Einspannung (KA1 a)", s);
    // KA1 a (S183): the board radiates, driven by the force at the clamping — not the acceleration of the tongue; with
    // a fixed pluck force this force is even over the key range (probe S183: 1.3 LU instead of 37.4)
    s.pickupPoint = PickupPoint::Bridge;
    s.partner = PartnerKind::None;  // box open (mass and volume without a source): the default is the board kalimba
    withSources(s);  // the reference: core::normalizeByTable (IK2-10 a)
    return s;
}

namespace
{

/// The Rhodes tine after Falaize & Hélie 2015 (p. 5, report only, wording in the report): steel r = 2 mm,
/// ρ = 7750 kg/m³, E = 180 GPa, 440 Hz at l = 7.83 cm; the length per note from f ∝ 1/l² (cantilever, calculation).
double tineLength(double hz)
{
    return 0.0783 * std::sqrt(440.0 / hz);
}

}  // namespace

ToneBarPerformance buildDefaultRhodes()
{
    ToneBarPerformance s;
    s.name = "Rhodes";
    s.noteMin = 28;  // Mark I 73: E1–E7 (open)
    s.noteMax = 100;
    s.cantilever = true;
    s.fundamentalPerNote = constant(1.0, EvidenceLevel::Calculation, "die Tine klingt auf ihrer ersten Mode", s);
    const std::vector<double> beta = cantileverBetaL(3);
    s.ratio2 = constant(std::pow(beta[1] / beta[0], 2), EvidenceLevel::Open,
                           "offen: Kragbalken (β2/β1)² = 6,267 (Rechnung); die Stimmfeder senkt es (Pfeifle 2017, nur Bericht)", s);
    s.ratio3 = constant(std::pow(beta[2] / beta[0], 2), EvidenceLevel::Open, "offen: Kragbalken (β3/β1)² = 17,55 (Rechnung)", s);
    // Damping after Soenderbo 2024 tab. 3.1 p. 9 (report only): σ = σ0 + σ1·β², σ0 = 1e-4 1/s, σ1 = 0.005 m²/s, with the
    // length of the tine per note (calculation)
    s.t60S.evidenceLevel = EvidenceLevel::Open;
    s.t60S.origin = "Soenderbo 2024 Tab. 3.1 (nur Bericht): σ = 1e-4 + 0,005·(1,8751/l)², l nach Falaize & Hélie (Rechnung)";
    for (const int n : {s.noteMin, 64, s.noteMax})
    {
        const double l = tineLength(hzOf(n));
        const double sigma = 1e-4 + 0.005 * std::pow(beta[0] / l, 2);
        s.t60S.points.push_back({n, kLn1000 / sigma});
    }
    s.dampingExponent = constant(0.0, EvidenceLevel::Calculation, "σ1·β² ∝ f: fester ξ (Rechnung aus Soenderbo)", s);
    s.massKg.evidenceLevel = EvidenceLevel::Calculation;
    s.massKg.origin = "ρ·π·r²·l mit den Werten von Falaize & Hélie (nur Bericht), l je Note (Rechnung)";
    for (const int n : {s.noteMin, 64, s.noteMax}) s.massKg.points.push_back({n, 7750.0 * kPi * 0.002 * 0.002 * tineLength(hzOf(n))});
    s.torsionRatio = constant(0.0, EvidenceLevel::Open, "ohne Torsion (runde Tine)", s);
    s.torsionT60S = s.t60S;
    s.radiationExponent = constant(0.0, EvidenceLevel::Open, "ohne Bedeutung (Tonabnehmer)", s);
    s.partner = PartnerKind::SingleMode;  // die Tonebar
    s.partnerRatio = constant(1.0, EvidenceLevel::Open, "offen: Tonebar auf den Grundton gestimmt (Pfeifle 2017: gekoppelt, nur Bericht)", s);
    s.partnerXi = constant(1e-3, EvidenceLevel::Open, "offen: ξ = 1e-3 (Einschaetzung, Messingleiste)", s);
    s.couplingPerCritical = constant(1.2, EvidenceLevel::Open, "offen: wie der Resonator", s);
    s.partnerRadiation = constant(0.0, EvidenceLevel::Calculation, "die Tonebar wird nicht abgenommen", s);
    // the hammer: neoprene after Hunt–Crossley, Soenderbo 2024 tab. 3.2 p. 14 (report only): M = 0.011 kg, α = 2.8,
    // k = 1.5e11 N/m^2.8, λ = 9e10 (λ/k = 0.6 s/m); v up to 4 m/s
    s.mallet.massKg = 0.011;
    s.mallet.p = 2.8;
    s.mallet.q0 = 1.5e11 * std::pow(1e-3, 2.8);
    s.mallet.huntCrossley = true;
    s.mallet.lambdaHc = 0.6 * 1e-3;  // s/mm
    s.tempoMax = 4.0;
    s.oversampling = 32;
    s.strikePosition = constant(2.35 / 7.83, EvidenceLevel::Open, "Falaize & Hélie 2015 S. 5: Hammer bei z_h = 2,35 cm von 7,83 cm (nur Bericht)", s);
    s.transverseOffset = constant(0.0, EvidenceLevel::Open, "auf der Achse", s);
    s.damper = DamperKind::Single;
    s.damperT60S = constant(0.15, EvidenceLevel::Open, "offen: Filzdaempfer (Einschaetzung)", s);
    s.pickupPoint = PickupPoint::Magnetic;
    s.pickupPosition = constant(1.0, EvidenceLevel::Calculation, "an der Spitze der Tine", s);
    s.pickupDistanceM = 1e-3;  // Falaize & Hélie: "pickup 1 mm distance" (report only)
    s.pickupOffsetM = 0.5e-3;  // open: voicing — at 0 the fundamental was missing (Φ even in y)
    // IC label "unmeasured (recording only NC, F-7 c)" (IK2-9: follows from the origin here)
    withSources(s);  // the reference: core::normalizeByTable (IK2-10 a)
    return s;
}

ToneBarPerformance buildDefaultWurlitzer()
{
    ToneBarPerformance s = buildDefaultRhodes();
    s.name = "Wurlitzer";
    s.noteMin = 33;  // 64 keys A1–C7 (open)
    s.noteMax = 96;
    s.ratio2.origin = "offen: Kragbalken 6,267 (Rechnung); das Lot an der Spitze hebt das Verhaeltnis (Pfeifle 2017: Zunge mit Lot, "
                              "ohne Zahl)";
    s.t60S = t60AtXi(5e-4, s, EvidenceLevel::Open, "offen: ξ = 5e-4 (Einschaetzung)");
    s.massKg = wurlitzerMass();  // WU1 a (S183): per reed from the dimensions, instead of 2 g fixed
    s.partner = PartnerKind::None;
    // Hammer (WU2 a, S183): three-ply maple with thin felt (service manual p. 2), small and hard — without a sourced
    // dimension and stiffness, an estimate for the component after Hunt–Crossley: 3 g, Hertz exponent 1.5, 300
    // N/mm^1.5, damping 0.3 ms/mm (open until M8). Until S182 the grand piano hammer at C4 (Stulov, 8.3 g, p 4.3), in
    // WU1 a the one from the grand piano treble (n = 100, 4.7 g, p 5.2): both too heavy and too soft for a reed of 0.2
    // … 3 g — the treble stayed 14 … 21 dB below the middle (probe S183: 3 g works, 4 g does not; a felt with p = 5.2
    // gives the light reed hardly any momentum)
    s.mallet = ImpulseExciter{};
    s.mallet.massKg = 0.003;
    s.mallet.q0 = 300.0;
    s.mallet.p = 1.5;
    s.mallet.huntCrossley = true;
    s.mallet.lambdaHc = 0.3e-3;  // s/mm
    s.oversampling = 16;
    // open (estimate, to be set by a recording M8): blow distance 1 5/64″ (service manual p. 17), in the bass the reed
    // travels 5 … 8 mm — the slot saturates this, it does not clip (WU1 a)
    s.tempoMax = 1.5;
    s.strikePosition = constant(0.3, EvidenceLevel::Open, "offen", s);
    // WU1 a, WU2 a (S183): the pickup is a cutout in the charged plate (Pfeifle 2017 Fig. 2): width of the bell
    // T = 1.5 mm (plate thickness, estimate), working point y0 = 0.5·T (for tones that are too loud the service manual
    // p. 43 bends the plate end open by 1/32″ … 1/16″); probe S183 with the hammer above: span 10.8 LU over the key
    // range instead of 34 with the plate capacitor (T shifts the level, hardly the span: 1 mm 11.9, 2 mm 11.0)
    s.pickupPoint = PickupPoint::Slot;
    s.pickupDistanceM = 1.5e-3;
    s.pickupOffsetM = 0.75e-3;
    // IC label "unmeasured" (IK2-9: follows from the origin here)
    withSources(s);  // the reference: core::normalizeByTable (IK2-10 a)
    return s;
}

ToneBarPerformance buildDefaultSteelDrum()
{
    ToneBarPerformance s = woodToneBar("Steeldrum", 60, 88, 2.0, 4.0, "Thomas, Monteil & Touzé 2014: G3 „1:2:2:4:4:6:8“ (nur Bericht, Wortlaut im Bericht)");
    s.fixedRatios = {1.0, 2.0, 2.0, 4.0, 4.0, 6.0, 8.0};
    s.ratio2.evidenceLevel = s.ratio3.evidenceLevel = EvidenceLevel::Open;
    s.t60S = constant(1.5, EvidenceLevel::Open, "offen: 1,5 s (Einschaetzung)", s);
    s.massKg = constant(0.05, EvidenceLevel::Open, "offen: modale Masse eines Tonfelds (Einschaetzung)", s);
    s.partner = PartnerKind::None;
    s.strikePosition = constant(0.3, EvidenceLevel::Open, "offen: die Formen sind Platzhalter (Balken statt Schale)", s);
    s.quadraticCoupling = 0.0;  // decision after FRAGEN_KONSOLIDIERT T8 a: unmeasured, limit 0 until there is a
                                // measurement; deluxe
    // IC label "deluxe, unmeasured (recording only NC, F-7 c)" (IK2-9: follows from the origin here)
    withSources(s);  // the reference: core::normalizeByTable (IK2-10 a)
    return s;
}

std::vector<ToneBarPerformance> allToneBarPerformances()
{
    return {buildDefaultMarimba(), buildDefaultXylophone(), buildDefaultVibraphone(), buildDefaultGlockenspiel(), buildDefaultTubularBells(),
            buildDefaultCelesta(), buildDefaultKalimba(), buildDefaultRhodes(), buildDefaultWurlitzer(), buildDefaultSteelDrum()};
}

void sanitizeToneBarPerformance(ToneBarPerformance& s, const ToneBarPerformance& v)
{
    // KL4-1 a (S181): to the key range of the table, not that of the instrument (IC sanitizes to `s.noteMin`/`s.noteMax`;
    // the fingerprints from IC stay bit for bit, because no default there moves a sample point within the sound)
    const auto r = [&](Curve& k, double from, double to, const Curve& e) { sanitizeCurve(k, from, to, e, kToneBarKeyRangeMin, kToneBarKeyRangeMax); };
    r(s.fundamentalPerNote, 0.05, 2.0, v.fundamentalPerNote);
    r(s.ratio2, 1.5, 20.0, v.ratio2);
    r(s.ratio3, 2.0, 60.0, v.ratio3);
    r(s.t60S, 0.01, 200.0, v.t60S);
    r(s.dampingExponent, 0.0, 3.0, v.dampingExponent);
    r(s.massKg, 1e-4, 10.0, v.massKg);
    r(s.torsionRatio, 0.0, 20.0, v.torsionRatio);
    r(s.torsionT60S, 0.01, 200.0, v.torsionT60S);
    r(s.radiationExponent, -2.0, 2.0, v.radiationExponent);
    r(s.partnerRatio, 0.8, 1.25, v.partnerRatio);
    r(s.partnerXi, 1e-5, 0.2, v.partnerXi);
    r(s.couplingPerCritical, 0.0, 10.0, v.couplingPerCritical);
    // rule out the degeneracy at κ = κ_c (L11): 0.95 … 1.05 to the nearest edge
    for (auto* list : {&s.couplingPerCritical.points, &s.couplingPerCritical.deviations})
        for (NoteValue& p : *list)
            if (p.value > 0.95 && p.value < 1.05) p.value = p.value < 1.0 ? 0.95 : 1.05;
    r(s.partnerRadiation, 0.0, 1e6, v.partnerRadiation);
    r(s.strikePosition, 0.0, 1.0, v.strikePosition);
    r(s.transverseOffset, -0.5, 0.5, v.transverseOffset);
    r(s.damperT60S, 0.01, 10.0, v.damperT60S);
    r(s.pickupPosition, 0.0, 1.0, v.pickupPosition);
    s.residualOpening = std::clamp(s.residualOpening, 0.0, 1.0);
    s.runUpS = std::clamp(s.runUpS, 0.01, 10.0);
    s.tempoMax = std::clamp(s.tempoMax, 0.01, 20.0);
    s.pluckForceN = std::clamp(s.pluckForceN, 1e-3, 100.0);
    s.oversampling = std::clamp(s.oversampling, 1, 256);
    s.quadraticCoupling = std::clamp(s.quadraticCoupling, 0.0, 10.0);
}

}  // namespace lumi::core_models::tonebar
