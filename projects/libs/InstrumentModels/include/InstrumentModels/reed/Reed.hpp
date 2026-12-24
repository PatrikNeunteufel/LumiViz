/**
 * @file Zunge.hpp
 * @brief InstrumentModels, Klasse 10 Durchschlagende Zunge: ein Ton eines Akkordeons, Harmoniums, einer Melodica oder Mundharmonika —
 *        Wind × Zunge mit Kanzelle (`klassen/Klasse 10 - Durchschlagende Zunge/modell-entwurf.md`; Entscheide Patrik
 *        2026-10-29: F-1 … F-9 a ueber FRAGEN_KONSOLIDIERT T1, T2, T3a, T3b, T5, T7, T8, E2)
 *
 * **Zunge:** die erste Biegemode als Masse-Feder-Daempfer (Millot & Baumann 2007 — nur Bericht), Auslenkung y der
 * Spitze, Ruhelage y₀ ueber dem Schlitz; Kraft S_r·p₂ mit dem Druck an der Zunge p₂ = ½ρ(U/S_u)² (S_r = ½·L·W,
 * offen). **Stroemung** (Puranik & Scavone 2023 Gl. 1–5, nachgelesen S. 1811): die Kanzelle (Volumen V₁) haelt die
 * Masse — V₁/(ρc²)·ṗ₁ = U_ein − U − S_r·ẏ; die Stroemung zur Zunge traege — ρ·(L₂/S₂)·U̇ = p₁ − p₂ mit der Durchflussflaeche
 * S_u = W·√((y + y₀)² + a²) (ebd. S. 1812, nur Bericht; a der Seitenspalt); U_ein ueber das Ventil (Taste) aus dem Balg p₀.
 * Die Traegheit der Stroemung treibt die Schwingung („the inertial effect of the upstream air flow“, St. Hilaire nach
 * Puranik & Scavone, nachgelesen S. 1809). **Ausgang:** ρ/(4π)·dU/dt. Vierfach abgetastet (wie Puranik & Scavone:
 * „4 × 44100 Hz“, nachgelesen S. 1813).
 *
 * **Rechenfassung 2** (34j-6, ZV4 a, S191): die Gleichungen wie oben (aus IC, J67), aber jede Groesse der Zunge, des
 * Kanals, der Kanzelle und des Ventils ist eine Kurve ueber die Tonhoehe der Zunge (`ZungenSpiel`, Herleitung
 * `docs/modellierung/zunge/2026-11-11_S190_vorgaben_je_taste.md`): IC stufte nur die Laenge (∝ 1/√f), damit wuchsen
 * Schliessdruck und Ansprechschwelle mit f² (Befund S188). Ein Wind fuer alle Tasten (ZV2 a): `windMinPa` bei
 * Expression 0 bis `windMaxPa` bei 1, geometrisch; gestimmt wird f₀ am mittleren Druck (ZV5 a), die Tonhoehe folgt dem
 * Druck wie gemessen.
 *
 * **Bend** (Akkordeon, Melodica; F-2 a, ZV7 a–ZV9 a): die Ventiloeffnung wird kleiner (Adachi et al. 2026 — die
 * Tonhoehe faellt), nur abwaerts; welche Oeffnung welchen Bend gibt, misst der Stimmer je Taste am mittleren Druck, und
 * die Grenze der Taste kappt (bei hoeherem Druck wird derselbe Bend tiefer, wie gemessen).
 * **Choere** (F-4 a): je Chor eine eigene Zunge, gegeneinander verstimmt (Schwebung in Hz ueber den Umfang, Hergert); die
 * Groessen der Zunge gelten an ihrer eigenen Tonhoehe (Note plus Fusslage).
 *
 * Uebernommen aus IC `rechnung/klassen/10_zunge/` (`4409088`, Vorlage unter `harvest/`), die Rechnung wortgleich bis auf
 * die Groessen je Taste; geaendert (Instrumente_IC_Konzept.md 34j-2, 34j-6, Uebernahme-Journal J67, J70): Namensraum und
 * Includes; das Messen zieht aus dem Kern (IK2-2 a) — `ZungenMessung` traegt die innere Groesse `reedTip` und auf
 * Wunsch die Auslenkung, Tonhoehe und Ansprechen misst `InstrumentMeasure/ZungeStimmen`; `zungeDesChors` nennt f₀,
 * Ziel und Tonhoehe der Zunge eines Chors; der Chor ohne Namen und das Spiel ohne `kennzeichen` (IK2-9).
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentModels/common/Dynamics.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace lumi::core_models::reed
{

/// Ein Chor: Fusslage (Halbtoene gegen die Note) und Verstimmung als Schwebung gegen den Grundchor.
struct Course
{
    int semitones = 0;        ///< 16′ −12, 8′ 0, 4′ +12
    double beatingA4Hz = 0.0;  ///< Musette: die Schwebung an A4, ueber den Umfang ∝ √(f/440) steigend (offen)
    double level = 1.0;
};

/// Die Vorgaben eines Instruments. Die Kurven laufen ueber die Tonhoehe der Zunge (MIDI) und werden logarithmisch
/// gelesen; ausserhalb ihrer Stuetzpunkte gilt der Randwert.
struct ReedPerformance
{
    std::string name;
    int noteMin = 53;
    int noteMax = 93;
    // --- die Zunge je Taste ---
    Curve lengthM;          ///< wirksame Laenge
    Curve widthM;
    Curve arealMass;    ///< Masse je wirksamer Flaeche ½·L·W in kg/m² (∝ Dicke); die Masse ist sie mal ½·L·W
    Curve zeta;             ///< Daempfungsgrad
    Curve restM;            ///< Aufbiegung (Ruheoeffnung ueber dem Schlitz)
    Curve sideGapM;     ///< a
    // --- Kanzelle, Kanal, Ventil je Taste ---
    Curve reedChamberM3;
    Curve channelLengthM, channelAreaM2;  ///< L₂, S₂: die Traegheit der Stroemung treibt die Schwingung
    Curve valveAreaM2;               ///< die Klappe offen
    // --- Wind (ZV2 a): ein Druck fuer alle Tasten ---
    double windMinPa = 200.0, windMaxPa = 1600.0;
    std::vector<Course> courses{{0, 0.0, 1.0}};  // 8′
    int bassAb = 0;                                    ///< Noten darunter: Bass-Seite (Stradella, F-5 a); 0 = keine
    std::vector<Course> bassCourses;
    double housingLowPassHz = 0.0;                   ///< Harmonium/Cassotto (offen); 0 = ohne
    bool bendByValve = false;                      ///< ZV7 a: Akkordeon und Melodica; sonst ohne Bend
    Curve naturalFrequencyPerNote;                         ///< f₀ der Zunge je Note (Rechnung, Stimmer)
    /// ZV8 a: der Bend je Taste am mittleren Druck — die Tonhoehe gegen offen (Cent, ≤ 0) bei den Ventiloeffnungen
    /// `kBendStufen`; unter der Grenze der Taste traegt eine Stufe den Wert der Grenze
    std::vector<Curve> bendCentPerStep = std::vector<Curve>(7);  // kBendStufen
    Curve bendLimitOpening;  ///< die kleinste Oeffnung (gegen offen), bei der die Zunge noch anspricht; 1 = kein Bend
    Curve bendLimitCent;      ///< die Tonhoehe dort (Cent gegen offen, ≤ 0)
    /// ZV10 a: die Staerke (Expression 0 … 1), bei der die Taste um 2, 4 … 20 dB leiser klingt als bei voller Staerke
    /// (`kStaerkeStufen`); leiser als bei Staerke 0 kann sie nicht, dort 0
    std::vector<Curve> strengthPerLevel = std::vector<Curve>(10);  // kStaerkeStufen
    Curve dynamicsDb;  ///< BD3 a (S272): wie viel leiser die Taste bei Staerke 0 klingt als bei 1, dB (`gemeinsam/Dynamik`)
    Curve tailS;  ///< ZV11 a, ZV13 a: der laengste Ausklang nach dem Wind bis −60 dB unter der lautesten Stelle der Note
    double outputReference = 1.0;
};

/// Die Stufen der Kurven Stufe → Staerke (ZV10 a): −2, −4 … −20 dB.
inline constexpr int kStrengthLevels = dynamics::kLevels;
static_assert(kStrengthLevels == 10, "ZungenSpiel::staerkeJeStufe mitziehen");
[[nodiscard]] constexpr int strengthLevelDb(int k) { return dynamics::velocityLevelDb(k); }  ///< k = 0 … kStaerkeStufen − 1
/// Staerke und Pegel einer Taste bei einer Anschlagstufe in dB (ZV10 a, BD3 a; `dynamik::anStufe`): 1 bei 0 dB,
/// dazwischen linear zwischen den gestimmten Stufen bis (−Dynamik, 0), darunter Staerke 0 und der Rest als Pegel; ohne
/// gestimmte Kurven 1 und 1 (die Stufe wirkt nicht).
[[nodiscard]] dynamics::AtLevel levelAt(const ReedPerformance& s, int note, double velocityLevelDb);
/// Nur die Staerke aus `stufeBei`.
[[nodiscard]] double strengthAt(const ReedPerformance& s, int note, double velocityLevelDb);
/// Der Ausklang einer Taste nach dem Ende des Winds in Sekunden (ZV11 a); ohne gestimmte Kurve 1 s.
[[nodiscard]] double tailAt(const ReedPerformance& s, int note);

/// Die Ventiloeffnungen des Rasters (ZV8 a): 2^(−k/4), k = 1 … 7 (0,84 … 0,30; die tiefste Grenze liegt bei rund 0,26).
inline constexpr int kBendSteps = 7;
static_assert(kBendSteps == 7, "ZungenSpiel::bendCentJeStufe mitziehen");
[[nodiscard]] double bendStep(int k);  ///< k = 0 … kBendStufen − 1

/// Der Bend einer Taste, aus den gestimmten Kurven gelesen: die Punkte (Oeffnung, Cent) von offen bis zur Grenze.
struct KeyBend
{
    bool isBending = false;
    std::vector<double> opening;  ///< fallend, zuerst 1
    std::vector<double> cent;      ///< zuerst 0
};
[[nodiscard]] KeyBend bendAn(const ReedPerformance& s, int note);
/// Die Ventiloeffnung zu einem Bend in Cent (ZV9 a): nur abwaerts, gekappt an der Grenze der Taste, linear in
/// ln(Oeffnung); 1 ohne Bend.
[[nodiscard]] double openingFor(const KeyBend& b, double cent);
/// Dasselbe an einer Note: `oeffnungFuer(bendAn(s, note), cent)`.
[[nodiscard]] double valveForCent(const ReedPerformance& s, int note, double cent);

/// Die Groessen einer Zunge an ihrer Tonhoehe, wie der Kern sie aus den Kurven liest.
struct ReedAtKey
{
    double length = 0.0, width = 0.0, mass = 0.0;
    double zeta = 0.0, rest = 0.0, gap = 0.0;
    double reedChamber = 0.0, channelLength = 0.0, channelArea = 0.0, valve = 0.0;
};
[[nodiscard]] ReedAtKey reedAt(const ReedPerformance& s, int reedNote);

/// Der Druck des Balgs bei einer Expression (0 … 1): `windMinPa` · (`windMaxPa`/`windMinPa`)^e.
[[nodiscard]] double windAt(const ReedPerformance& s, double expression);
/// Der mittlere Druck (Expression 0,5), an dem gestimmt wird (ZV5 a).
[[nodiscard]] double windCenter(const ReedPerformance& s);

struct ReedStroke
{
    int note = 60;
    double pressurePa = 0.0;      ///< > 0: der Druck unmittelbar (fuer den Stimmer); 0 = aus Expression
    double expression = 0.5;
    double holdS = 1.0;
    double pitchCent = 0.0;     ///< Bend ueber das Ventil (ZV7 a, ZV9 a): nur abwaerts, ueber die Kurve der Taste, gekappt
    double valveFactor = 0.0;  ///< > 0: die Ventiloeffnung gegen offen unmittelbar (fuer den Stimmer); 0 = aus `pitchCent`
    double vibratoCent = 0.0;  ///< Druckmodulation (Balg-, Atemvibrato)
    double vibratoHz = 5.0;
    double bellowsChangeS = -1.0;  ///< ≥ 0: Druckeinbruch (F-3 a)
    double level = 1.0;          ///< BD3 a: der Faktor am Ausgang (der Rest einer Stufe unter der Dynamik der Taste)
    int rate = 48000;
    /// 34j-7 (ZV3 a): die Verlaeufe ueber die Zeit, in Frames ab dem Beginn des Tons (linear zwischen den Punkten wie
    /// `spurWert`); ohne Punkte gilt der feste Wert oben. `balg`: die Richtung des Balgs 0/1 — an jedem Wechsel (der
    /// Wert geht ueber 0,5) bricht der Druck ein wie bei `balgwechselS`.
    Lane expressionContour, pitchContour, vibratoContour, bellowsContour;
    Lane levelContour;  ///< XB1 a (S296): der Rest unter der Dynamik ueber die Zeit; leer = `pegel`
};

/// Die innere Groesse `reedTip`: die Spitze der Auslenkung in der zweiten Haelfte des Haltens; mit `auslenkung` die
/// Auslenkung der Spitze je Ausgangswert (fuer den Stimmer, IK2-2 a).
struct ReedMeasurement
{
    double amplitudeRel = 0.0;  ///< Spitze der Auslenkung / Zungenlaenge (Cottingham: ≈ 15 %)
    std::vector<double>* displacement = nullptr;
};

void computeReedTone(const ReedPerformance& s, const ReedStroke& a, std::vector<float>& mono, std::int64_t frames,
                     ReedMeasurement* measurement = nullptr);
/// Eine einzelne Zunge mit der Eigenfrequenz f₀ an der Tonhoehe `zungenNote` (fuer den Stimmer und Tests).
void computeOneReed(const ReedPerformance& s, double f0, int reedNote, const ReedStroke& a, std::vector<double>& out, std::int64_t frames,
                     ReedMeasurement* measurement);
/// Die Zunge eines Chors an einer Note: f₀ aus der Stimmung, um die Schwebung verschoben, die Zielfrequenz und die
/// Tonhoehe der Zunge (der Weg von `rechneZungenTon`; der Stimmer und die Tests rechnen damit die erste Zunge allein).
struct ReedOfCourse
{
    double f0 = 0.0;
    double hz = 0.0;
    int note = 60;  ///< Note plus Fusslage, auf den Umfang geklemmt — dort gelten die Groessen und f₀
};
[[nodiscard]] ReedOfCourse reedOfCourse(const ReedPerformance& s, const Course& c, int note);

/// Die Vorgaben ohne gestimmte Werte und Bezug (die setzt `InstrumentTuneTool`).
[[nodiscard]] ReedPerformance buildDefaultAccordion();
[[nodiscard]] ReedPerformance buildDefaultHarmonium();
[[nodiscard]] ReedPerformance buildDefaultMelodica();
[[nodiscard]] ReedPerformance buildDefaultHarmonica();

}  // namespace lumi::kern::zunge
