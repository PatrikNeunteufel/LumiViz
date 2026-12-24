/**
 * @file Vorgaben.cpp
 * @brief InstrumentModels, Kern `struckString`: Vorgaben fuer Clavinet, Hackbrett, Cimbalom (F-6 b: aus Literatur und
 *        Modell, ungemessen)
 *
 * Uebernommen aus IC `rechnung/klassen/01_hammer_saite/SaitenVorgaben.cpp` (`bb7e6d6`), die Werte wortgleich;
 * geaendert (Instrumente_IC_Konzept.md 34i-3): `normiere` ist `kern::normiereNachTafel` (IK2-10 a, der Bezug ist ein
 * Wert der Tafel — gesetzt von `InstrumentTuneTool --reference`); die Quellen je Kurve (WZ1 a) setzt `mitQuellen`.
 *
 * Belegkraft wie in `klassen/04_platte_stab/Vorgaben.cpp`: *Quelle* = nachgelesen (Gabrielli et al. 2013, IC Session 1),
 * *nur Bericht* = Wortlaut im Bericht `recherche/2026-10-26_upright_honkytonk_cimbalom.md` bzw. `…_cp70_clavinet.md`,
 * *Rechnung*, *offen* (Vorgabe mit Grund). Tabelle aller Groessen: `klassen/Klasse 1 - Hammer-Saite/modell.md`.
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

/// Eine Kurve des Fluegels auf diesen Umfang uebertragen (dieselben Stuetzpunkte).
Curve fromGrandPiano(const Curve& k, const std::string& was)
{
    Curve c = k;
    c.evidenceLevel = EvidenceLevel::Open;
    c.origin = was + " vom Fluegel uebertragen (Vorbild, an Salamander gemessen) — offen";
    return c;
}

/// Die Schluessel der Quellen je Kurve (WZ1 a), je Instrument aus der Herkunft oben — ausdruecklich, nicht nach Namen im
/// Text (das B des Clavinets nennt Gabrielli, der Wert 10⁻⁴ ist aber offen). Was ohne Quelle gesetzt ist, traegt
/// `lumiviz`; eine vom Fluegel uebertragene Kurve die Messung an *Salamander*.
void withSources(StringPerformance& s)
{
    for (Curve* k : {&s.lengthM, &s.diameterMm, &s.inharmonicity, &s.t60S, &s.t60LateS, &s.decayHigh, &s.course, &s.detuneCent,
                     &s.polarizationAngleDegrees, &s.polarizationCent, &s.horizontalRatio, &s.strikePosition, &s.damperT60S,
                     &s.yarnT60S, &s.sliderT60S})
        k->sources = {"lumiviz"};
    if (s.name == "Clavinet")
    {
        // T60 „20 s or more“ (Gabrielli et al. 2013, nur Bericht): die Grenze aus der Quelle, gesetzt 10 s
        s.t60S.sources = s.t60LateS.sources = {"gabrielli2013"};
        // CL1 a (S183): die Staerken je Taste von zwei Haendlern (nur Bericht), die Zahl der umsponnenen Saiten aus Gabrielli
        s.diameterMm.sources = {"vintagevibe-clavinet-strings", "electrickeys-clavinet-strings", "gabrielli2013"};
        return;
    }
    // Hackbrett, Cimbalom: Laenge, Masse, B aus der Spannungstabelle (Peterson 2005, nur Bericht); das Abklingen vom
    // Fluegel uebertragen (an Salamander gemessen), weil Peterson es „comparable to that of an undamped piano“ nennt
    s.lengthM.sources = s.diameterMm.sources = s.inharmonicity.sources = {"peterson2005"};
    s.t60S.sources = s.t60LateS.sources = {"salamander", "peterson2005"};
    s.decayHigh.sources = {"salamander"};
}

/// Peterson 2005 (Acoustics Today, Spannungstabelle rechter Diskantsteg; nur Bericht, Wortlaut im Bericht): Ton, Radius
/// (Zoll), Laenge (Zoll), Spannung (lb) — G5 0,009/9/35, D5 0,010/12/43, G4 0,010/15/30, D4 0,011/18/29,
/// G♯3 0,012/21/21 — der Bericht nennt bei der letzten Zeile „G#3 196“; 196 Hz ist G3, genommen ist die Frequenz (MIDI 55). Stahl ρ = 7850 kg/m³, E = 2·10¹¹ Pa (Lehrbuch, offen).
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
        s.diameterMm.points.push_back({z.note, 2.0 * r * 1e3});  // CL1 a (S183): der Durchmesser; μ = ρπd²/4 rechnet der Kern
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
    // Schlaegel 8–12 g (Peterson 2005: „Standard wooden dulcimer hammers are much lighter (8-12 grams)“, nur Bericht);
    // die Steife des Holzkopfs vom Orff-Schlaegel (Rucz & Ulveczki 2021 Tab. 1, uebertragen, offen)
    s.mallet.massKg = 0.010;
    s.mallet.q0 = 5e7 * std::pow(1e-3, 1.5);
    s.mallet.p = 1.5;
    s.tempoMax = 4.0;
    s.oversampling = 32;
    s.bridgeDivision = 0.6;  // 3 : 2 (Peterson 1994, nur Bericht); angeschlagen der lange Teil
    s.centerBridgeCoupling = 0.5;  // offen: die Haelfte der Verluste der ersten Stufe geht ueber den Steg (Einschaetzung)
    s.damper = false;   // „Hackbrett ohne Daempfer“ (Bericht)
    // Mitschwingen der anderen Choere (Deluxe, je Clip — T2 a, K2 F-3 a); Kopplung wie am Mittelsteg (offen)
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
    s.noteMin = 29;  // F1–E6, 60 Tasten (offen)
    s.noteMax = 88;
    s.lengthM = constant(0.5, EvidenceLevel::Open,
                      "offen: 0,5 m — bestimmt die Lage der Tonabnehmer relativ (Steg 4 cm fest); eine Laengentabelle je Taste fehlt (Remaggi 2012: "
                      "67,8 cm bei 161 Hz)", s);
    // CL1 a (S183): die Staerken je Taste nach Vintage Vibe (Zaehlung 10/5/9/3/33) und Electric Keys — .032″ F1–D2, .028″ D♯2–G2,
    // .022″ G♯2–E3, .011″ F3–G3, .009″ G♯3–E6 (nur Bericht; Gabrielli 2013: „the first 23 strings wound“, Original .008″ statt .009″);
    // die Umspinnung als Stahl gerechnet (der ganze Durchmesser zaehlt am Tonabnehmer — Material nirgends belegt, offen)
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
    s.tempoMax = 4.0;  // „1 to 4 m/s“ (Gabrielli et al. 2013 S. 11, nachgelesen)
    s.tangentTravelMm = 1.0;  // offen
    s.oversampling = 32;
    s.damper = false;
    s.damperT60S = constant(0.3, EvidenceLevel::Open, "ohne Bedeutung (das Garn daempft)", s);
    s.wholePerSounding = std::exp2(3.0 / 12.0);  // −3 Halbtoene nach dem Loslassen (Gabrielli S. 6, nachgelesen)
    s.yarnT60S = constant(0.15, EvidenceLevel::Open, "offen: die Garnwicklung daempft die ganze Saite (Einschaetzung)", s);
    s.sliderT60S = constant(0.3, EvidenceLevel::Open, "offen: Daempferschieber in Stellung 1 (Einschaetzung)", s);
    s.keyPressureLimitCent = 0.0;  // Entscheid nach FRAGEN_KONSOLIDIERT / K1 F-4-1 a: Grenze 0 bis zu einer Messung
    s.pickupPoint = PickupPoint::Magnetic;
    s.pickupPositions = {0.10, 0.30};  // offen: Lagen nach Remaggi 2012 (4 cm bzw. 6,5–18,5 cm vom Ende, nur Bericht) auf 0,5 m
    s.amplifier = true;  // Shelf −3 dB/130 Hz, +3 dB/4 kHz (Gabrielli et al. 2013 S. 6, nachgelesen); Klangschalter offen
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
    // Schlaegel mit Baumwolle („two sticks, often with cotton-wound tips“, Wikipedia, nur Bericht): ein weicher Filz —
    // Stulov wie der Fluegel an MIDI 40 (uebertragen, offen)
    s.mallet = ImpulseExciter{};
    s.mallet.massKg = 0.010;
    s.mallet.q0 = hammer::stulovHammerStiffness(20);
    s.mallet.p = hammer::stulovHammerExponent(20);
    s.mallet.eps = hammer::stulovHammerHysteresis(20);
    s.mallet.tauS = hammer::stulovHammerRelaxationUs(20) * 1e-6;
    s.damper = true;  // Daempferleiste am Pedal; ohne Pedal gedaempft (Bericht)
    s.damperT60S = constant(0.3, EvidenceLevel::Open, "offen: Daempferleiste (Einschaetzung)", s);
    withSources(s);
    return s;
}

}  // namespace lumi::kern::saite
