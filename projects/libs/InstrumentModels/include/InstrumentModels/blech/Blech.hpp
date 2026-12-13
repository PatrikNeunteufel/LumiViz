/**
 * @file Blech.hpp
 * @brief InstrumentModels, Klasse 7 Lippe und Rohr, Rechenfassung 2 (34m-7b, LR28 a): ein Ton eines Blechblasinstruments —
 *        Lippe als nach aussen schlagendes Ventil mit einem Freiheitsgrad, das Rohr als Schleife mit Eingangsglied
 *        (Posaune, Trompete) oder als modaler Resonator (Alphorn), Vokaltrakt in Reihe, Growl als zweites Ventil
 *
 * Herleitung und Entscheide: `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md`, Konzept §6 (Teilplan 34m-7).
 *
 * **Rohr** (`Resonator`): *Schleife* (LR2 a fuer Posaune und Trompete) — Mundstueck und Mundrohr als Eingangsglied, der
 * Zylinder als Verzoegerung (Zug, Ventile, Schmettern), der Rest als Reflexion und Abstrahlung fester Laenge, zwei Saetze
 * nach Zug bzw. Griff gemischt (`gemeinsam/Wellenschleife`, §2, LR20 a, LR26 a); *modal* (LR2 a, LR23 a, LR24 a, LR27 a
 * fuer das Alphorn) — Pole aus der Uebertragung, komplexe Residuen der Eingangsimpedanz, Ausgang aus Bank und FIR 1024
 * (`gemeinsam/Modalresonator`), beim Vorbereiten aus der Bohrung gerechnet. Der Abschluss ohne Flansch ueber den ganzen
 * Bereich (LR20 a). Die Lippe loest ihre Gleichung im selben Takt: p_Lippe = vorher + D·U.
 *
 * **Lippe** (§3): ÿ + (ω_L/Q)·ẏ + ω_L²·y = Δp/µ, Δp = p_Mund − p_Lippe, nach aussen schlagend; Spalt h = max(0, H0 + y);
 * U = w·h·√(2|Δp|/ρ)·sgn Δp. Der Ruhespalt als Gesetz H0 = H_ref·(f_L/f_ref)^k (LR25 a): Posaune 0,141 m·Hz/f_L (LR8 a),
 * Trompete 0,448 mm bei 246,4 Hz, k = −0,608 (LR22 a), Alphorn 0,242 mm bei 235 Hz, k = −0,333 (Lippe D, LR15 a).
 *
 * **Schmettern** (§7, LR12 a, LR13 a): im Zylinder der Schleife mit c + β_eff·(p⁺ − p⁺₀)/(ρc), p⁺₀ der Gleichanteil
 * (Tiefpass 2 Hz); β_eff = β·V, V das Verhaeltnis des Brassiness-Potentials der ganzen Bohrung hinter dem Mundstueck zu dem
 * im Zylinder (Logie 2012 Gl. 2.19: B ∝ ∫ D₀/D dx — D₀ und L_ecl kuerzen sich im Verhaeltnis), je Zuglage bzw. Griff
 * gerechnet (Posaune 1. Lage 1,96, 7. Lage 1,63). Das Alphorn ohne Schmettern (B = 0,25, §7.3).
 *
 * **Blasdruck** (§8, LR14 a): P = S·1,25·(3,4/1,25)^e mit der Schwelle S des Modells am gestimmten Ton (Kurve, gestimmt),
 * hoechstens bis zum Ende der Kennlinie (Kurve, gestimmt; leer = ohne Grenze); ohne gestimmte Schwelle die Vorgabe
 * `schwelleOhneStimmungPa`.
 *
 * **Tasten** (LR17 a, LR22 a, LR19 a): die spielbaren Tasten als Liste mit dem Naturton (0 = gleichstufig; sonst klingt
 * die Taste auf n · `naturGrundHz`, LR10 a); leer = jede Taste von `noteMin` bis `noteMax` gleichstufig. Eine Taste
 * ausserhalb der Liste klingt nicht.
 *
 * **Je Note gestimmt** (seit 34m-7d durch den Stimmer der Rechenfassung 2, `InstrumentMeasure/BlechStimmen`): die Lippe
 * je Note bei pp, mf, ff, die Zusatzlaenge (Zuglage bzw. Griff; mit Ventilen der Griff der Taste), die Schwelle (an der
 * gestimmten mf-Lippe, BS2 a) und das Ende der Kennlinie.
 *
 * **Kette, Vibrato, Pitch, Fall, Doit, Growl, Daempfer, Wah-Wah** wie in Rechenfassung 1 (IC T2 a, T3a a, T3b a, T3c a);
 * der Daempfer als Helmholtz-Zweig am Schallstueck, nur an der Schleife.
 *
 * Reines C++ ohne Qt, deterministisch.
 */
#pragma once

#include "InstrumentCore/Kurve.hpp"
#include "InstrumentModels/gemeinsam/Modalresonator.hpp"
#include "InstrumentModels/gemeinsam/Rohr.hpp"
#include "InstrumentModels/gemeinsam/Wellenschleife.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace lumi::kern::blech
{

/// Ein Daempfer als Satz (T3b a): ein Helmholtz-Resonator am Schallstueck.
struct Daempfer
{
    double hz = 0.0;            ///< Resonanz des Daempfers (0 = kein Daempfer)
    double q = 5.0;
    double restFlaeche = 1.0;   ///< Anteil der Flaeche des Schallstuecks, der noch abstrahlt
    /// Wah-Wah (T3b a): die Restflaeche, wenn die Hand den Daempfer schliesst (0 = kein Wah-Wah an diesem Daempfer)
    double restZu = 0.0;
};

/// Eine spielbare Taste (LR17 a, LR22 a, LR19 a).
struct Taste
{
    int note = 60;
    int naturton = 0;  ///< 0 = gleichstufig; n > 0: die Taste klingt auf n · `naturGrundHz` (LR10 a)
    /// Mit Ventilen der Griff der Taste (Bit k = Ventil k gedrueckt; LR22 a Standardgriffe), −1 = keiner vorgegeben (der
    /// Stimmer waehlt das naechste Tal; 34m-7d)
    int griff = -1;
};

/// Die Art des Rohrs (LR2 a).
enum class Resonator
{
    Schleife,
    Modal,
};

/// Was `bereite` aus Bohrung und Daempfern rechnet.
struct BlechVorbereitet
{
    Eingangsglied glied;
    /// je Daempfer (Index 0 = offen) zwei Saetze: Zug zu bzw. Ventile offen, Zug ganz bzw. alle Ventile
    std::vector<SchleifenFilter> zu;
    std::vector<SchleifenFilter> ganz;
    /// … dieselben bei geschlossener Hand (Wah-Wah; leer, wo keiner)
    std::vector<SchleifenFilter> handZu;
    std::vector<SchleifenFilter> handGanz;
    double zusatzGanzM = 0.0;  ///< die Zusatzlaenge des zweiten Satzes
    Modensumme impedanz;       ///< modal: die Eingangsimpedanz
    Ausgangsfilter ausgang;    ///< modal: p(1 m) je Fluss der Lippe
};

struct BlechSpiel
{
    std::string name;
    int noteMin = 40;
    int noteMax = 77;
    std::vector<Taste> tasten;           ///< leer = noteMin … noteMax gleichstufig
    double naturGrundHz = 46.249302838954; ///< Grundton der Naturtoene (Alphorn: Fis1)
    // --- Rohr ---
    Resonator resonator = Resonator::Schleife;
    GeteilteBohrung bohrung;
    double mundstueckM = 0.08;           ///< Laenge des Mundstuecks im Eingangsglied (ab dort zaehlt das Brassiness-Potential)
    double zugMaxM = 0.0;                ///< so viel laenger hoechstens (Posaune: zweimal der Aussenzug)
    std::vector<double> ventilM;         ///< Zusatzlaengen je Ventil (im Zylinder)
    int modalPole = 32;                  ///< modal: Pole der Eingangsimpedanz (LR23 a)
    // --- Lippe ---
    double lippeMasseJeFlaeche = 9.0;    ///< µ, kg/m²
    double lippeGuete = 20.0;
    double lippeBreiteM = 0.012;
    double lippeSpaltM = 2.42e-4;        ///< H_ref
    double lippeSpaltBeiHz = 235.0;      ///< f_ref
    double lippeSpaltExponent = -0.333;  ///< k
    // --- Druck ---
    double ppFaktor = 1.25;              ///< P bei e = 0 in Vielfachen der Schwelle (LR14 a)
    double ffFaktor = 3.4;               ///< … bei e = 1
    double schwelleOhneStimmungPa = 1000.0;
    double anblasS = 0.005;
    double absetzenS = 0.05;
    double zugBewegungS = 0.05;
    // --- Schmettern ---
    double beta = 1.2;                   ///< (γ + 1)/2; β_eff = β · V (LR13 a); 0 = linear
    double schmetternEckHz = 2.0;        ///< Tiefpass des Gleichanteils (LR12 a)
    // --- je Note gestimmt ---
    Kurve lippeJeNote;                   ///< f_L/f_Note bei mf (linear)
    Kurve lippeJeNoteLeise;              ///< … bei pp
    Kurve lippeJeNoteLaut;               ///< … bei ff
    Kurve zugJeNote;                     ///< Zusatzlaenge des Zylinders, m (linear)
    Kurve schwelleJeNote;                ///< Schwelle des Modells am gestimmten Ton, Pa (log)
    Kurve endeJeNote;                    ///< Ende der Kennlinie, Pa (log); leer = ohne Grenze
    // --- Vokaltrakt (T5 a, normal null) ---
    double vokalGewicht = 0.0;
    double vokalHz1 = 1500.0, vokalHz2 = 2500.0, vokalQ = 10.0, vokalSpitzePa = 2e6;
    // --- Growl ---
    double growlFlaecheM2 = 2e-5;
    double mundM3 = 5e-5;
    std::vector<Daempfer> daempfer;
    std::shared_ptr<const BlechVorbereitet> vorbereitet;
    double ausgangBezug = 1.0;
};

/// Eine Note einer Kette (T2 a: eine Kette verbundener Noten ist ein Ton).
struct Glied
{
    double abS = 0.0;
    int note = 60;
    double hz = 261.63;
};

/// Die Art einer Note am Ende (T3c a).
enum class Endart
{
    Normal,
    Fall,
    Doit,
};

struct BlechAnschlag
{
    std::vector<Glied> kette;  ///< mindestens eine Note
    double expression = 0.5;        ///< 0 … 1
    double haltenS = 1.0;           ///< bis zum Absetzen
    double vibratoCent = 0.0;
    double vibratoHz = 5.0;
    double pitchCent = 0.0;         ///< Bend der ganzen Kette
    Endart ende = Endart::Normal;
    double endeTiefe = 5.0;         ///< Halbtoene
    double endeLaengeS = 0.25;
    bool growl = false;
    double growlIntervall = -12.0;  ///< gesungen relativ zum Ton, Halbtoene
    double vokal = 0.0;             ///< Spur „Vokal“ 0 … 1 (nur mit Vokaltrakt)
    int daempfer = -1;              ///< Index in `BlechSpiel::daempfer`, −1 = offen
    /// Wah-Wah: die Oeffnung der Hand ueber die Zeit — Stuetzpunkte (s, 0 = zu … 1 = offen); leer = offen
    std::vector<std::pair<double, double>> wah;
    bool kesselAusgeben = false;    ///< statt des abgestrahlten Drucks den Druck an der Lippe ausgeben (Messung)
    int rate = 48000;
};

/// Die inneren Groessen eines Tons fuer das Messen (IK2-2 a).
struct BlechInnen
{
    bool kesselMerken = false;     ///< auch den Druck an der Lippe je Frame merken
    std::vector<double> summe;     ///< der Ausgang je Frame vor Bezug und Ausblende
    std::vector<double> kessel;    ///< der Druck an der Lippe (im Mundstueck) je Frame, Pa (nur mit `kesselMerken`)
    std::vector<double> fluss;     ///< der Fluss der Lippe je Frame, m³/s (nur mit `kesselMerken`)
    double kesselMin = 1e300;      ///< im letzten Fuenftel des gehaltenen Teils
    double kesselMax = -1e300;
    double druckMax = 0.0;         ///< der Blasdruck im gehaltenen Teil, Pa
};

/// Was der Ton je Note der Kette braucht (aus den Kurven oder beim Stimmen und Messen vorgegeben).
struct BlechSteuerung
{
    std::vector<double> lippeJeNote;  ///< f_L/f
    std::vector<double> zusatz;       ///< m
    double druckPa = 0.0;             ///< > 0: der Blasdruck fest (sonst aus Schwelle und Expression)
};

/// Ist die Taste spielbar (in der Liste bzw. im Umfang)?
[[nodiscard]] bool spielbar(const BlechSpiel& s, int note);
/// Der Zielton einer Taste (gleichstufig oder Naturton).
[[nodiscard]] double zieltonHz(const BlechSpiel& s, int note);
/// Der Ruhespalt bei Lippenfrequenz f_L (LR25 a).
[[nodiscard]] double ruhespalt(const BlechSpiel& s, double lippeHz);
/// β_eff bei Zusatzlaenge `zusatzM` (LR13 a; 0 am modalen Resonator).
[[nodiscard]] double betaWirksam(const BlechSpiel& s, double zusatzM);
/// Der Blasdruck einer Taste bei Expression e aus Schwelle, Faktoren und Ende (LR14 a).
[[nodiscard]] double blasdruck(const BlechSpiel& s, int note, double expression);

/// Die Steuerung eines Anschlags aus den gestimmten Kurven (je Note der Kette).
[[nodiscard]] BlechSteuerung steuerungAus(const BlechSpiel& s, const BlechAnschlag& a);

/// Einen Ton rechnen (`frames` Werte Mono, in Einheiten von `ausgangBezug`); eine nicht spielbare erste Taste: still.
void rechneBlechTon(const BlechSpiel& s, const BlechAnschlag& a, std::vector<float>& mono, std::int64_t frames,
                    BlechInnen* innen = nullptr);

/// Dasselbe mit vorgegebener Steuerung (je Glied der Kette ein Eintrag) — der Weg des Stimmers und der Messung.
void rechneBlechTonGesteuert(const BlechSpiel& s, const BlechAnschlag& a, const BlechSteuerung& st, std::vector<float>& mono,
                             std::int64_t frames, BlechInnen* innen = nullptr);

/// Die ganze Bohrung bei Zusatzlaenge `zusatzM`.
[[nodiscard]] Bohrung ganzeBohrung(const BlechSpiel& s, double zusatzM);

/// Die Spitzen der Eingangsimpedanz bei Zusatzlaenge `zusatzM` bis `bisHz` (die Register).
[[nodiscard]] std::vector<double> registerSpitzen(const BlechSpiel& s, double zusatzM, double bisHz);

/// Die Impedanz, die die Lippe sieht, bei Zusatzlaenge `zusatzM` (Schleife: an den abgetasteten Filtern, gemischt wie im
/// Ton; modal: die Modensumme) — fuer die Analyse am Kern.
[[nodiscard]] Komplex impedanzImKern(const BlechSpiel& s, double zusatzM, double hz, int daempfer = -1);

/// Filter, Eingangsglied bzw. Pole, Residuen und Ausgang vorab rechnen (nach jeder Aenderung an Bohrung oder Daempfern;
/// 48 kHz).
void bereite(BlechSpiel& s);

/// Grenzen (danach `bereite`).
void richteBlechSpiel(BlechSpiel& s);

/// Die Vorgaben (Rechenfassung 2), ungestimmt, vorbereitet.
[[nodiscard]] BlechSpiel baueVorgabePosaune();
[[nodiscard]] BlechSpiel baueVorgabeAlphorn();
[[nodiscard]] BlechSpiel baueVorgabeTrompete();

}  // namespace lumi::kern::blech
