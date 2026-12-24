/**
 * @file Blech.hpp
 * @brief InstrumentModels, Klasse 7 Lippe und Rohr, Rechenfassung 4 (34m-10g-3): ein Ton eines Blechblasinstruments —
 *        Lippe mit zwei Schwingungen, eine nach aussen, eine nach innen schlagend, das Rohr als Schleife mit Eingangsglied
 *        (Posaune, Trompete) oder als modaler Resonator (Alphorn), Vokaltrakt in Reihe, Growl als zweites Ventil
 *
 * Herleitung und Entscheide: `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md`, Konzept §6 (Teilplan 34m-7).
 *
 * **Luft** (LF1 a): die gespielte Bohrung, trocken 26,85 °C (`BlechSpiel::luftC`), je Instrument.
 *
 * **Rohr** (`Resonator`): *Schleife* (LR2 a fuer Posaune und Trompete) — Mundstueck und Mundrohr als Eingangsglied, der
 * Zylinder als Verzoegerung (Zug, Ventile, Schmettern), der Rest als Reflexion und Abstrahlung fester Laenge, zwei Saetze
 * nach Zug bzw. Griff gemischt (`gemeinsam/Wellenschleife`, §2, LR20 a, LR26 a); *modal* (LR2 a, LR23 a, LR24 a, LR27 a
 * fuer das Alphorn) — Pole aus der Uebertragung, komplexe Residuen der Eingangsimpedanz, Ausgang aus Bank und FIR 1024
 * (`gemeinsam/Modalresonator`), beim Vorbereiten aus der Bohrung gerechnet. Der Abschluss ohne Flansch ueber den ganzen
 * Bereich (LR20 a). Die Lippe loest ihre Gleichung im selben Takt: p_Lippe = vorher + D·U.
 *
 * **Lippe** (§3; seit Rechenfassung 4 mit zwei Schwingungen, LB1-1 a nach Cullen, Gilbert & Campbell 2000):
 * ÿ + (ω_L/Q)·ẏ + ω_L²·y = Δp/µ nach aussen, ÿ₂ + (ω₂/Q₂)·ẏ₂ + ω₂²·y₂ = −a₂·Δp/µ nach innen, Δp = p_Mund − p_Lippe;
 * Spalt h = max(0, H0 + y + y₂); U = w·h·√(2|Δp|/ρ)·sgn Δp. Ein Gesetz fuer alle drei Instrumente (LW1 a, NG1 a):
 * µ = 16,7 kg/m² und H0 = 0,49 mm bei 210 Hz, beide ∝ f_L^(−0,6) (LR25 a), Breite 12 mm, Q 9,5, ω₂ = 1,18·ω_L, Q₂ 11,4,
 * a₂ = 1,1·(1 + (155 Hz/f_L)⁶)^(−1/3). Mit ihr spielt die Lippe durch die Resonanz der Bohrung nach unten; a₂ = 0 ist
 * die Lippe mit einer Schwingung (Rechenfassung 2 und 3).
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
 * **Vibrato, Pitch, Fall, Doit, Growl, Daempfer, Wah-Wah** wie in Rechenfassung 1 (IC T3a a, T3b a, T3c a);
 * der Daempfer als Helmholtz-Zweig am Schallstueck, nur an der Schleife.
 *
 * **Kette** (IC T2 a: eine Kette verbundener Noten ist ein Ton; 34m-10h-1, Herleitung
 * `docs/modellierung/lippe-rohr/2026-12-20_S294_herleitung_bindung.md`): am Wechsel springt die Lippe auf die gestimmte der
 * neuen Note (BH2 a). Schwelle, Ende der Kennlinie, Staerke und Rest gelten je Glied (`BlechAnschlag::jeGlied`); Blasdruck
 * und Rest gehen in 200 ms ueber (`kDruckUebergangS`, Mitte am Wechsel, halber Kosinus, logarithmisch). Ventile gleiten in
 * `ventilZeitS` ab dem Wechsel; der Zug braucht die Zeit der Hand, T = 2 · √(Weg / a) mit Weg = halbe Aenderung der
 * Zusatzlaenge und a = `handBeschleunigung`, halber Kosinus, Mitte am Wechsel, fruehestens ab dem vorigen. Folgen Wechsel
 * dichter als ihre Uebergaenge, blendet jeder vom laufenden Stand aus. Ein Ton mit einem Glied rechnet nichts davon.
 *
 * **Bindung je Glied** (34m-10h-2; BH1 a, BH3 a): *Legato* bindet ohne Zunge — am Zug mit einem leichten Stoss
 * (`legatoStossTiefe`), wo der Zug laeuft (seine Bewegung verstimmte den Ton um mehr als `kZugLaeuftCent`); *Weich* mit einem
 * weichen Stoss (`stossTiefe`): der Blasdruck sinkt am Wechsel um den Anteil ab, eine Kosinus-Mulde der Breite `stossBreiteS`.
 * *Slide* gleitet: Lippe (geometrisch), Blasdruck und Zug gehen im halben Kosinus gemeinsam und kommen am Beginn der Note an,
 * `glissandoS` je Halbton (am Zug wenigstens die Zeit der Hand), fruehestens ab dem vorigen Wechsel. Der Zug bleibt auf dem
 * Teilton der vorigen Note: liegt die neue gestimmt auf ihm, in ihrer gestimmten Lage, sonst in der Ausweichlage (wirksame
 * Laenge mal f1 / f2, die Lippe behaelt ihr Verhaeltnis zum Ton); reicht er nicht, bindet die Note wie Legato. An fester
 * Bohrung gleitet die Lippe ueber die Naturtoene; die Ventile wechseln in der Mitte des Wegs. `Neu` in einer Kette liest der
 * Kern wie Legato.
 *
 * **Schwankung und Geraeusch** (34m-10d-1; AT1-1 a, AT1-2 a, AT2-1 a, SA1 a): mit einer Saat (`BlechAnschlag::saat`) zwei
 * langsame Zufallsprozesse an Blasdruck und Lippenfrequenz, Staerke und Ecke ueber der Expression wie die Lippe, und
 * das Geraeusch der Turbulenz im Kessel als Drucksprung ε · ½ρU² · ξ neben dem Fluss am Spalt (AT2-3 a; ξ durch einen
 * Bandpass mit der Mitte K · U, `gemeinsam/Schwankung`; ε ueber der Expression). Ohne Saat oder mit allen Werten 0
 * Bit fuer Bit wie vorher. Gemessen in `docs/modellierung/lippe-rohr/proben/2026-12-16_S279_at1_at2_messung.md`.
 *
 * Reines C++ ohne Qt, deterministisch.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentModels/common/Dynamics.hpp"
#include "InstrumentModels/common/ModalResonator.hpp"
#include "InstrumentModels/common/Tube.hpp"
#include "InstrumentModels/common/WaveLoop.hpp"

#include <map>
#include <mutex>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace lumi::core_models::brass
{

/// Ein Daempfer als Satz (T3b a): ein Helmholtz-Resonator am Schallstueck.
struct Mute
{
    double hz = 0.0;            ///< Resonanz des Daempfers (0 = kein Daempfer)
    double q = 5.0;
    double remainingArea = 1.0;   ///< Anteil der Flaeche des Schallstuecks, der noch abstrahlt
    /// Wah-Wah (T3b a): die Restflaeche, wenn die Hand den Daempfer schliesst (0 = kein Wah-Wah an diesem Daempfer)
    double restZu = 0.0;
    /// 34m-8 (Skizze S271): die Art (`straight`, `cup`, `harmon`, `plunger`, `bucket`, `practice`) — der Name der Stufe in
    /// der Spur `mute`
    std::string art = "straight";
};

/// Eine spielbare Taste (LR17 a, LR22 a, LR19 a).
struct Key
{
    int note = 60;
    int naturalTone = 0;  ///< 0 = gleichstufig; n > 0: die Taste klingt auf n · `naturGrundHz` (LR10 a)
    /// Mit Ventilen der Griff der Taste (Bit k = Ventil k gedrueckt; LR22 a Standardgriffe), −1 = keiner vorgegeben (der
    /// Stimmer waehlt das naechste Tal; 34m-7d)
    int grip = -1;
};

/// Die Art des Rohrs (LR2 a).
enum class Resonator
{
    Loop,
    Modal,
};

/// Was `bereite` aus Bohrung und Daempfern rechnet.
struct BrassPrepared
{
    InputTerm term;
    /// je Daempfer (Index 0 = offen) zwei Saetze: Zug zu bzw. Ventile offen, Zug ganz bzw. alle Ventile
    std::vector<LoopFilter> zu;
    std::vector<LoopFilter> whole;
    /// … dieselben bei geschlossener Hand (Wah-Wah; leer, wo keiner)
    std::vector<LoopFilter> handZu;
    std::vector<LoopFilter> handWhole;
    double extraWholeM = 0.0;  ///< die Zusatzlaenge des zweiten Satzes
    ModeSum impedance;       ///< modal: die Eingangsimpedanz
    OutputFilter output;    ///< modal: p(1 m) je Fluss der Lippe
    int rate = 48000;          ///< S273 (Rate, Option b in Rechnung): die Rate, fuer die die Filter entworfen sind
    /// S273: die Saetze fuer andere Raten, beim ersten Ton bei dieser Rate gerechnet (`vorbereitetBei`)
    mutable std::mutex perRateLock;
    mutable std::map<int, std::shared_ptr<const BrassPrepared>> jeRate;
};

/// 34m-10f-1: ein Messpunkt des Luftflusses — der Fluss in l/s bei einer Frequenz des Tons, je Staerke pp / mf / ff;
/// 0 = bei dieser Staerke dort nicht gemessen (jede Staerke ist ein eigenes Gesetz ueber ihren Punkten).
struct FlowPoint
{
    double hz = 0.0;
    double pp = 0.0;
    double mf = 0.0;
    double ff = 0.0;
};

/// 34m-10f-3 (FS1 a): die gemessene Dynamik einer Taste — der Pegel von pp, mf, ff in dB gegen ff (ff = 0).
struct DynamicsPoint
{
    int note = 60;
    double pp = -20.0;
    double mf = -9.0;
    double ff = 0.0;
};

/// 34m-10f-5 (ST1-1 a): die Streuung der Intonation an einem Teilton — Standardabweichung in Cent.
struct SpreadPoint
{
    int partial = 2;
    double cent = 0.0;
};

struct BrassPerformance
{
    std::string name;
    int noteMin = 40;
    int noteMax = 77;
    std::vector<Key> keys;           ///< leer = noteMin … noteMax gleichstufig
    double naturalFundamentalHz = 46.249302838954; ///< Grundton der Naturtoene (Alphorn: Fis1)
    // --- Rohr ---
    Resonator resonator = Resonator::Loop;
    SplitBore bore;
    double mouthpieceM = 0.08;           ///< Laenge des Mundstuecks im Eingangsglied (ab dort zaehlt das Brassiness-Potential)
    double slideMaxM = 0.0;                ///< so viel laenger hoechstens (Posaune: zweimal der Aussenzug)
    std::vector<double> valveM;         ///< Zusatzlaengen je Ventil (im Zylinder)
    int modalPole = 32;                  ///< modal: Pole der Eingangsimpedanz (LR23 a)
    /// LF1 a (S287, S293): die Temperatur der trockenen Luft in der gespielten Bohrung, °C — Kern, Analyse und Stimmer
    /// rechnen mit `luft()`. Wer sie aendert, ruft danach `bereite`; die Ventillaengen gelten fuer die Luft der Vorlage.
    double airC = 26.85;
    [[nodiscard]] Air air() const { return airAt(airC); }
    // --- Lippe ---
    double lipMassPerArea = 9.0;    ///< µ, kg/m²
    /// 34m-10g-2b (S288): die Masse als Gesetz ueber der Lippenfrequenz, µ(f_L) = µ · (f_L / `lippeMasseBeiHz`)^Exponent
    /// (`lippenMasse`); 0 Hz = fest wie bisher (kein Schritt anders)
    double lipMassAtHz = 0.0;
    double lipMassExponent = 0.0;
    double lipQFactor = 20.0;
    double lipWidthM = 0.012;
    double lipGapM = 2.42e-4;        ///< H_ref
    double lipGapAtHz = 235.0;      ///< f_ref
    double lipGapExponent = -0.333;  ///< k
    /// 34m-10g (LB1-1 a, S286): die zweite Schwingung der Lippe, nach innen schlagend (Cullen, Gilbert & Campbell 2000
    /// Tab. B): y2'' + (w2/Q2) y2' + w2² y2 = −a2 · Δp/µ mit w2 = Verhaeltnis · w_L; der Spalt ist H0 + y + y2. Staerke
    /// a2 = |1/µ_L2| / (1/µ_L1); 0 = ohne (kein Schritt anders als mit einer Schwingung)
    double lipTransverseStrength = 0.0;
    double lipTransverseRatio = 1.18;  ///< f_L2 / f_L1
    double lipTransverseQFactor = 24.0;        ///< Q_L2
    /// 34m-10g-2e (LQ1 a, S291): die Staerke der zweiten Schwingung als Gesetz ueber der Lippenfrequenz,
    /// a2(f_L) = a2 · (f_L / `lippeQuerBeiHz`)^Exponent, hoechstens `lippeQuerHoechstens`; 0 Hz = fest (kein Schritt anders).
    /// Die Vorlagen tragen NG1 a (S292): 155 Hz, Exponent 2, hoechstens 1,1, Rundung 3.
    double lipTransverseAtHz = 0.0;
    double lipTransverseExponent = 0.0;
    double lipTransverseMax = 5.0;
    /// 34m-10g-2d (S292): wie rund das Gesetz in seinen Hoechstwert laeuft — p > 0: a2 = (x^(−p) + Hoechstwert^(−p))^(−1/p) mit
    /// x = a2 · (f_L / bei)^Exponent; 0 = der harte Knick min(x, Hoechstwert) (kein Schritt anders)
    double lipTransverseRounding = 0.0;
    // --- Druck ---
    double ppFactor = 1.25;              ///< P bei e = 0 in Vielfachen der Schwelle (LR14 a)
    double ffFactor = 3.4;               ///< … bei e = 1
    double thresholdWithoutTuningPa = 1000.0;
    /// 34m-10g-2d (BF2 a): der hoechste Blasdruck, Pa — der Stimmer laesst das Ende der Kennlinie hoechstens dort liegen und stimmt
    /// ff dort; 0 = ohne (das Ende der Kennlinie prueft er dann bis 32 kPa). Die Vorlagen tragen 25 kPa
    double pressureMaxPa = 0.0;
    /// 34m-10g-2d (S292): der Zug beim Stimmen (nur mit Zug und mit der zweiten Schwingung): vom Tal der Schwelle aus laenger,
    /// solange die Schwelle auf der Taste hoechstens um diesen Anteil steigt und der Ton hoechstens `zugLageCent` ueber der
    /// Spitze liegt; 0 = im Tal. Die Posaune traegt NG2 a: 0,02 und 30 Cent
    double slideExtra = 0.0;
    double slidePositionCent = 30.0;
    double anblasS = 0.001;              ///< LR16 a (neu): der Druck springt beim Loesen der Zunge in 1 ms
    double detachS = 0.05;
    double slideMotionS = 0.05;          ///< der Zug innerhalb einer Note (*pitch*): die ganze Zusatzlaenge in dieser Zeit
    /// 34m-10h-1: in einer Kette — Zeit der Ventile und Beschleunigung der Hand am Zug (siehe Kopf)
    double valveTimeS = 0.01;           ///< BH4 a (S297): mit 20 ms brachen leise Bindungen ein (25 von 192 Paaren der Trompete)
    double handAcceleration = 13.0;    ///< m/s²
    /// 34m-10h-2 (BH1 a, BH3 a): Stoss und Glissando gebundener Noten (siehe Kopf)
    double tonguingDepth = 0.5;
    double tonguingWidthS = 0.06;
    double legatoTonguingDepth = 0.3;       ///< nur am Zug; 0 = ohne
    double glissandoS = 0.05;            ///< s je Halbton
    // --- Schmettern ---
    double beta = 1.2;                   ///< (γ + 1)/2; β_eff = β · V (LR13 a); 0 = linear
    double brassinessCornerHz = 2.0;        ///< Tiefpass des Gleichanteils (LR12 a)
    // --- je Note gestimmt ---
    Curve lipPerNote;                   ///< f_L/f_Note bei mf (linear)
    Curve lipPerNoteSoft;              ///< … bei pp
    Curve lipPerNoteLoud;               ///< … bei ff
    Curve slidePerNote;                     ///< Zusatzlaenge des Zylinders, m (linear)
    Curve thresholdPerNote;                ///< Schwelle des Modells am gestimmten Ton, Pa (log)
    Curve endPerNote;                    ///< Ende der Kennlinie, Pa (log); leer = ohne Grenze
    /// LR16 a (neu, S271): die groesste Oeffnung der Lippe im Dauerzustand ueber dem Ruhespalt (y_max / H0, linear) bei mf,
    /// pp, ff — dort steht die Lippe beim Loesen der Zunge; leer = in Ruhe
    Curve openingPerNote;
    Curve openingPerNoteSoft;
    Curve openingPerNoteLoud;
    Curve tailPerNote;               ///< BW4 a: Ausklang nach dem Ende des Haltens im pp bis −60 dB, s (log)
    /// BD1 a (S272): die Expression, bei der die Taste am Dauerton 2, 4 … 20 dB leiser klingt als bei 1 (`dynamik::kStufen`)
    std::vector<Curve> strengthPerLevel = std::vector<Curve>(10);
    Curve dynamicsDb;                     ///< BD3 a: wie viel leiser die Taste am Dauerton bei Expression 0 klingt als bei 1, dB
    /// ST1-2 a (S282): gespielte Cent je Cent Versatz der Lippe bei mf (linear); leer = 1. Geht nicht in den Ton ein
    Curve lipSharePerNote;
    // --- Schwankung und Geraeusch (34m-10d-1; AT1-1 a, AT1-2 a, AT2-1 a; wirken nur mit einer Saat, SA1 a) ---
    /// Lippenfrequenz mal (1 + s_L · x_L) bei pp, mf, ff (x_L ein Ornstein-Uhlenbeck-Prozess mit Varianz 1); dazwischen wie
    /// die Lippe (`zwischenStaerken`); 0 = keine
    double lipSpreadPp = 0.0, lipSpreadMf = 0.0, lipSpreadFf = 0.0;
    /// Blasdruck mal (1 + s_P · x_P) bei pp, mf, ff; 0 = keine
    double pressureSpreadPp = 0.0, pressureSpreadMf = 0.0, pressureSpreadFf = 0.0;
    /// die gemeinsame Ecke beider Prozesse bei pp, mf, ff, Hz
    double spreadCornerPp = 1.0, spreadCornerMf = 1.0, spreadCornerFf = 1.0;
    /// Turbulenz im Kessel (AT2-3 a): ein Drucksprung ε · ½ρU² · ξ mit der geglaetteten Strahlgeschwindigkeit U, ξ Rauschen
    /// durch einen Bandpass mit Mitte K · U (`gemeinsam/Schwankung`), als Fluss Δp / d neben dem Fluss am Spalt in die
    /// Bohrung; ε bei pp, mf, ff, dazwischen wie die Lippe; 0 = keines
    double jetNoisePp = 0.0, jetNoiseMf = 0.0, jetNoiseFf = 0.0;
    double jetNoiseQ = 1.4;
    double jetNoisePerU = 8.0;  ///< K, Hz je m/s
    /// 34m-10f-1 (AT4 a, FG1 a): der gemessene Luftfluss je Ton und Staerke (`flussBeiHz`); er geht nicht in den Ton ein, die
    /// Planung fuehrt mit ihm die Lunge. Leer = ohne Lunge
    std::vector<FlowPoint> flow;
    /// 34m-10f-3 (FS1 a): die gespielte Dynamik je Taste, an der der Fluss seine Staerke liest (`flussBeiPegel`); leer = die
    /// Staerke des Kerns (wie 34m-10f-1)
    std::vector<DynamicsPoint> dynamicsTable;
    /// 34m-10f-5 (ST1-1 a): der Grundton des offenen Rohrs ohne Zug und Ventile, Hz — mit der gestimmten Zusatzlaenge
    /// (`zugJeNote`) nennt er den Teilton einer Taste (`teiltonAn`). 0 = keiner (dann nur der Naturton der Taste). Geht nicht
    /// in den Ton ein
    double tubeFundamentalHz = 0.0;
    /// 34m-10f-5 (ST1 a, ST1-1 a): die Streuung der Intonation je Teilton (`streuungCent`); geht nicht in den Ton ein, die
    /// Planung legt je Vorkommen einen festen Versatz auf die Linie *lip*. Leer = keine Streuung
    std::vector<SpreadPoint> spread;
    // --- Vokaltrakt (T5 a, normal null) ---
    double vowelWeight = 0.0;
    double vowelHz1 = 1500.0, vowelHz2 = 2500.0, vowelQ = 10.0, vowelPeakPa = 2e6;
    // --- Growl ---
    double growlAreaM2 = 2e-5;
    double mouthM3 = 5e-5;
    double growlInterval = -12.0;       ///< gesungen relativ zum Ton, Halbtoene (34m-8, BW2 a: Wert des Instruments)
    // --- Fall und Doit (34m-8, BW1 a: Werte des Instruments) ---
    double endDepth = 5.0;              ///< Halbtoene
    double endLengthS = 0.25;
    std::vector<Mute> dampers;
    /// 34m-8 (BW3 a): ohne Spur `mute` der Daempfer des Instruments (0 = offen, k = der k-te der Liste) und ohne Spur `wah`
    /// die Hand (1 = offen … 0 = zu; wirkt nur an einem Daempfer mit Wah-Wah)
    int defaultMute = 0;
    double defaultWah = 1.0;
    std::shared_ptr<const BrassPrepared> prepared;
    double outputReference = 1.0;
};

/// Eine Note einer Kette (T2 a: eine Kette verbundener Noten ist ein Ton).
struct ChainLink
{
    double abS = 0.0;
    int note = 60;
    double hz = 261.63;
    bool growl = false;  ///< 34m-8 (BW2 a): Growl an dieser Note
    Slur slur = Slur::Legato;  ///< 34m-10h-2: an die vorige; am ersten Glied ohne Wirkung
};

/// Die Art einer Note am Ende (T3c a).
enum class EndKind
{
    Normal,
    Fall,
    Doit,
};

/// 34m-10h-1: Staerke und Rest eines Glieds der Kette (wie die Felder gleichen Namens am Anschlag).
struct LinkStrength
{
    double expression = 0.5;
    double level = 1.0;
    Lane expressionContour, levelContour;  ///< Frames ab dem Beginn der Kette; leer = der feste Wert
};

/// 34m-10h-1: so lange geht der Blasdruck ueber einen Wechsel der Kette, Mitte am Wechsel (Logie 2012 Abb. 4.3, Horn).
inline constexpr double kPressureTransitionS = 0.2;
/// 34m-10h-2: ab dieser Verstimmung durch die Bewegung des Zugs „laeuft“ er (so weit zaehlt die Messkette `Bindung` noch
/// denselben Ton).
inline constexpr double kSlideRunningCent = 25.0;

struct BrassStroke
{
    std::vector<ChainLink> chain;  ///< mindestens eine Note
    /// 34m-10h-1: je Glied Staerke und Rest; leer = jedes Glied mit `expression`, `pegel` und ihren Verlaeufen unten
    std::vector<LinkStrength> perLink;
    double expression = 0.5;        ///< 0 … 1
    double holdS = 1.0;           ///< bis zum Absetzen
    double vibratoCent = 0.0;
    double vibratoHz = 5.0;
    double pitchCent = 0.0;         ///< Bend der ganzen Kette
    /// 34m-8 (ZV3 a wie die Zunge): laufende Spuren in Frames ab dem Beginn der ersten Note; ohne Punkte gilt der feste Wert
    /// oben (Bit fuer Bit wie 34m-7). `expressionVerlauf` 0 … 1 waehlt Blasdruck und Lippe je Frame (LR14 a),
    /// `pitchVerlauf` und `vibratoVerlauf` in Cent
    Lane expressionContour, pitchContour, vibratoContour;
    /// 34m-10e (AT3 a): die Linie *Lippe* — die Abweichung der Lippenfrequenz von der gestimmten in Cent, fest und als Verlauf
    /// wie oben; der Zug folgt ihr nicht. Der *Atem* steckt in `expression` und `expressionVerlauf` (AT3-2 a).
    double lipCent = 0.0;
    Lane lipContour;
    EndKind end = EndKind::Normal;   ///< am Ende der Kette (BW1 a); Tiefe und Laenge aus dem Spiel
    double vowel = 0.0;             ///< Spur „Vokal“ 0 … 1 (nur mit Vokaltrakt)
    int dampers = -1;              ///< Index in `BlechSpiel::daempfer`, −1 = offen
    /// Wah-Wah: die Oeffnung der Hand ueber die Zeit — Stuetzpunkte (s, 0 = zu … 1 = offen); leer = offen
    std::vector<std::pair<double, double>> wah;
    bool outputCup = false;    ///< statt des abgestrahlten Drucks den Druck an der Lippe ausgeben (Messung)
    double level = 1.0;             ///< BD3 a: der Faktor am Ausgang (der Rest einer Stufe unter der Dynamik der Taste)
    /// SB1-1 a (S284): der Rest ueber die Zeit, wenn ein laufender Schub (Faktor ueber 1) ihn aendert, in Frames ab dem Beginn
    /// der ersten Note; leer = `pegel` fest (Bit fuer Bit wie vorher)
    Lane levelContour;
    int rate = 48000;
    /// 34m-10d-1 (SA1 a): die Saat von Schwankung und Strahlrauschen; 0 = ohne (Stimmer, Bezug, Messung: Bit fuer Bit wie
    /// ohne die Werte des Zufalls)
    std::uint32_t seed = 0;
};

/// 34m-10d-1: rechnet das Spiel mit einer Saat Zufall (eine Streuung oder das Strahlrauschen ueber 0)?
[[nodiscard]] bool withRandom(const BrassPerformance& s);

/// Die inneren Groessen eines Tons fuer das Messen (IK2-2 a).
struct BrassInner
{
    bool rememberCup = false;     ///< auch den Druck an der Lippe je Frame merken
    std::vector<double> sum;     ///< der Ausgang je Frame vor Bezug und Ausblende
    std::vector<double> cup;    ///< der Druck an der Lippe (im Mundstueck) je Frame, Pa (nur mit `kesselMerken`)
    std::vector<double> flow;     ///< der Fluss der Lippe je Frame, m³/s (nur mit `kesselMerken`)
    std::vector<double> gap;     ///< der Spalt der Lippe je Frame, m (nur mit `kesselMerken`; 34m-10g-2e)
    double cupMin = 1e300;      ///< im letzten Fuenftel des gehaltenen Teils
    double cupMax = -1e300;
    double lipMax = -1e300;      ///< groesste Auslenkung der Lippe im letzten Fuenftel des gehaltenen Teils, m (LR16 a)
    double pressureMax = 0.0;         ///< der Blasdruck im gehaltenen Teil, Pa
};

/// 34m-10h-2: wie ein Glied der Kette an das vorige bindet.
struct LinkChange
{
    double glideS = 0.0;  ///< so lange gleiten Lippe, Blasdruck und Zug bis zum Beginn des Glieds; 0 = die Lippe springt
    double tonguing = 0.0;     ///< um diesen Anteil sinkt der Blasdruck am Wechsel
    int lipNote = 60;     ///< die Taste, deren Lippe gilt (in der Ausweichlage die der vorigen Note)
};

/// Was der Ton je Note der Kette braucht (aus den Kurven oder beim Stimmen und Messen vorgegeben).
struct BrassController
{
    std::vector<double> lipPerNote;  ///< f_L/f
    std::vector<double> extra;       ///< m
    double pressurePa = 0.0;             ///< > 0: der Blasdruck fest (sonst aus Schwelle und Expression)
    /// LR16 a (neu): die Lippe beim Loesen der Zunge auf y_max / H0 (am Beginn der Kette, Geschwindigkeit null); 0 = in Ruhe
    double lipStart = 0.0;
    /// 34m-10h-2: je Glied der Wechsel auf es (das erste ohne Wirkung); leer = jede Lippe springt, kein Stoss
    std::vector<LinkChange> changes = {};
};

/// Die groesste Oeffnung der Lippe im Dauerzustand ueber dem Ruhespalt bei `expression` (LR16 a; aus den drei gestimmten
/// Kurven wie die Lippe, 0 ohne sie).
[[nodiscard]] double openingAt(const BrassPerformance& s, int note, double expression);

/// Ist die Taste spielbar (in der Liste bzw. im Umfang)?
[[nodiscard]] bool playable(const BrassPerformance& s, int note);
/// Der Zielton einer Taste (gleichstufig oder Naturton).
[[nodiscard]] double targetToneHz(const BrassPerformance& s, int note);
/// Der Ruhespalt bei Lippenfrequenz f_L (LR25 a).
[[nodiscard]] double restGap(const BrassPerformance& s, double lipHz);
/// Die Masse der Lippe je Flaeche bei der Lippenfrequenz `lippeHz` (34m-10g-2b; ohne Gesetz `lippeMasseJeFlaeche`).
[[nodiscard]] double lipMass(const BrassPerformance& s, double lipHz);
/// Die Staerke a2 der zweiten Schwingung bei der Lippenfrequenz `lippeHz` (LQ1 a; ohne Gesetz `lippeQuerStaerke`).
[[nodiscard]] double transverseStrength(const BrassPerformance& s, double lipHz);
/// Das Gesetz allein (Kern und Analyse teilen es): `staerke` · (lippeHz / beiHz)^exponent, in `hoechstens` laufend (`rundung`).
[[nodiscard]] double transverseLaw(double strength, double atHz, double exponent, double maximum, double rounding, double lipHz);
/// β_eff bei Zusatzlaenge `zusatzM` (LR13 a; 0 am modalen Resonator).
[[nodiscard]] double effectiveBeta(const BrassPerformance& s, double extraM);
/// Der Blasdruck einer Taste bei Expression e aus Schwelle, Faktoren und Ende (LR14 a).
[[nodiscard]] double blowingPressure(const BrassPerformance& s, int note, double expression);
/// Staerke und Pegel einer Taste bei einer Anschlagstufe in dB (BD1 a, BD3 a; `dynamik::anStufe`): ohne gestimmte Kurven
/// 1 und 1.
[[nodiscard]] dynamics::AtLevel levelAt(const BrassPerformance& s, int note, double velocityLevelDb);

/// 34m-10f-1: hat das Spiel ein Flussgesetz (jede Staerke pp, mf, ff mit wenigstens einem Punkt)?
[[nodiscard]] bool withFlow(const BrassPerformance& s);
/// 34m-10f-1: der Luftfluss in l/s bei Frequenz `hz` und Staerke `staerke` (0 = pp, 0,5 = mf, 1 = ff wie `zwischenStaerken`).
/// Je Staerke log Q linear ueber log f zwischen den gemessenen Punkten; ausserhalb mit der Neigung der Ausgleichsgeraden
/// ueber alle Punkte dieser Staerke (ein Punkt: fest). Zwischen den Staerken log Q linear (pp → mf → ff). Ohne Gesetz 0.
[[nodiscard]] double flowAtHz(const BrassPerformance& s, double hz, double strength);
/// … an einer Taste (Zielton `zieltonHz`); eine nicht spielbare Taste 0.
[[nodiscard]] double flowLs(const BrassPerformance& s, int note, double strength);
/// 34m-10f-3 (FS1 a): der Pegel eines Tons in dB gegen ff an der Taste — Stufe `stufeDb` und Faktor der Spuren `faktor`
/// (Expression × Atem) ergeben die Staerke des Kerns (AT3-2 a); die gestimmten Kurven Stufe → Staerke rueckwaerts gelesen
/// geben ihren Pegel, dazu der Rest unter der Dynamik (BD3 a). Bei Faktor 1 genau die Stufe. Ohne gestimmte Kurven Stufe +
/// 40 · lg Faktor (SK9 a). SB1-1 a (S284): ein Faktor ueber 1 ist ein Schub auf der Stufe (`stufeMitFaktor`), hoechstens ff.
[[nodiscard]] double levelDbAt(const BrassPerformance& s, int note, double velocityLevelDb, double factor);
/// SB1 a, SB1-1 a (S284): so gross darf der Faktor der Spuren (Expression × Atem) werden — die Linie *Atem* reicht bis 2.
inline constexpr double kBreathFactorMax = 2.0;
/// SB1-1 a (S284): Staerke und Rest einer Taste bei Stufe `stufeDb` und Faktor der Spuren `faktor` (Expression × Atem, auf
/// 0 … `kAtemFaktorMax` geklemmt). Bis 1 die Staerke der Stufe mal dem Faktor und ihr Rest (AT3-2 a). Ueber 1 ein Schub auf der
/// Stufe in dB — Stufe + 40 · lg Faktor (das Spiegelbild von Expression 0,5 = −12 dB), hoechstens 0 dB (ff) — Staerke und Rest
/// aus den gestimmten Kurven dort.
[[nodiscard]] dynamics::AtLevel levelWithFactor(const BrassPerformance& s, int note, double velocityLevelDb, double factor);
/// 34m-10f-3 (FS1 a): die Staerke des Flussgesetzes (0 = pp, 0,5 = mf, 1 = ff) eines Tons mit dem Pegel `pegelDb` an der
/// Taste: gegen die Tafel `dynamikTafel` (zwischen den Tasten linear, ausserhalb die naechste) — bis pp 0, dazwischen linear
/// in dB, ab ff 1. Ohne Tafel −1.
[[nodiscard]] double flowStrengthAtLevel(const BrassPerformance& s, int note, double levelDb);

/// 34m-10f-5 (ST1-1 a): der Teilton, auf dem eine Taste klingt — der Naturton der Taste, sonst gerundet Zielton / f mit dem
/// Grundton des Rohrs samt Zusatzlaenge f = 1 / (1 / `rohrGrundHz` + 2 · Zusatz / c) (Zusatz aus `zugJeNote`, ohne Stimmung
/// 0; c der Luft). Wenigstens 1. 0 = unbekannt (keine spielbare Taste, kein Naturton und kein Grundton).
[[nodiscard]] int partialAt(const BrassPerformance& s, int note);
/// 34m-10f-5 (ST1-1 a): die Streuung der Intonation an einer Taste in Cent — der Wert ihres Teiltons (`teiltonAn`) in
/// `streuung`; unter dem kleinsten Teilton der Tafel dessen Wert, ueber dem groessten dessen, dazwischen ohne Eintrag linear.
/// 0 ohne Tafel, an einer nicht spielbaren Taste und bei unbekanntem Teilton.
[[nodiscard]] double spreadCent(const BrassPerformance& s, int note);
/// ST1-2 a (S282): so weit darf ein Versatz der Lippe fuer die Streuung hoechstens streuen (SD in Cent, von Claude gesetzt:
/// ab rund ±100 Cent springt der Ton auf einen anderen Naturton, Probe S281 `lippe_und_kanaele` §1).
inline constexpr double kSpreadLipMaxCent = 50.0;
/// ST1-2 a (S282): die Standardabweichung des Versatzes auf der Linie *lip*, damit der gespielte Ton mit `streuungCent`
/// streut — `streuungCent` durch den Betrag des gestimmten Anteils (`lippenAnteilJeNote`; ohne Stimmung 1), hoechstens
/// `kStreuungLippeMaxCent`. 0 ohne Streuung.
[[nodiscard]] double spreadOnLip(const BrassPerformance& s, int note);

/// 34m-10h-1: die Zeit der Hand fuer eine Aenderung der Zusatzlaenge um `aenderungM` (der Aussenzug bewegt sich um die
/// Haelfte), erst beschleunigen, dann bremsen.
[[nodiscard]] double handTimeS(const BrassPerformance& s, double changeM);

/// Die Steuerung eines Anschlags aus den gestimmten Kurven (je Note der Kette).
[[nodiscard]] BrassController controllerFrom(const BrassPerformance& s, const BrassStroke& a);

/// Einen Ton rechnen (`frames` Werte Mono, in Einheiten von `ausgangBezug`); eine nicht spielbare erste Taste: still.
void computeBrassTone(const BrassPerformance& s, const BrassStroke& a, std::vector<float>& mono, std::int64_t frames,
                    BrassInner* inner = nullptr);

/// Dasselbe mit vorgegebener Steuerung (je Glied der Kette ein Eintrag) — der Weg des Stimmers und der Messung.
void computeBrassToneControlled(const BrassPerformance& s, const BrassStroke& a, const BrassController& st, std::vector<float>& mono,
                             std::int64_t frames, BrassInner* inner = nullptr);

/// Die ganze Bohrung bei Zusatzlaenge `zusatzM`.
[[nodiscard]] Bore wholeBore(const BrassPerformance& s, double extraM);

/// Die Spitzen der Eingangsimpedanz bei Zusatzlaenge `zusatzM` bis `bisHz` (die Register).
[[nodiscard]] std::vector<double> registerPeaks(const BrassPerformance& s, double extraM, double toHz);

/// Die Impedanz, die die Lippe sieht, bei Zusatzlaenge `zusatzM` (Schleife: an den abgetasteten Filtern, gemischt wie im
/// Ton; modal: die Modensumme) — fuer die Analyse am Kern.
[[nodiscard]] Complex impedanceInCore(const BrassPerformance& s, double extraM, double hz, int dampers = -1);

/// Filter, Eingangsglied bzw. Pole, Residuen und Ausgang vorab rechnen (nach jeder Aenderung an Bohrung oder Daempfern;
/// 48 kHz).
void prepare(BrassPerformance& s);
/// S273: der vorbereitete Satz fuer `rate` — bei 48 kHz der von `bereite`, sonst einmal je Rate aus der Bohrung gerechnet
/// und im Satz von `bereite` gemerkt. Der Ton rechnet mit dem Satz seiner Rate.
[[nodiscard]] std::shared_ptr<const BrassPrepared> preparedAt(const BrassPerformance& s, int rate);

/// Grenzen (danach `bereite`).
void sanitizeBrassPerformance(BrassPerformance& s);

/// Die Vorgaben (Rechenfassung 2), ungestimmt, vorbereitet.
[[nodiscard]] BrassPerformance buildDefaultTrombone();
[[nodiscard]] BrassPerformance buildDefaultAlphorn();
[[nodiscard]] BrassPerformance buildDefaultTrumpet();

}  // namespace lumi::kern::blech
