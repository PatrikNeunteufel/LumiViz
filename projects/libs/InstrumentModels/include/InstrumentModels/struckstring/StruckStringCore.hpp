/**
 * @file SaiteKern.hpp
 * @brief InstrumentModels, Kern `struckString` (Klasse 1 Rest, angeschlagene Saite): Tafel, Werte ↔ Spiel, Adapter, die
 *        Vorlagen der Instrumente (Instrumente_IC_Konzept.md 34i-3, KL1 a, KL2 a, KL4 a, KL4-1 a)
 *
 * **Ein Kern, drei Instrumente** (KL1 a): das Clavinet (Tangente: Stoss und Klemme, zwei Tonabnehmer, Verstaerker) wird
 * ausgeliefert; Hackbrett und Cimbalom (Schlaegel, Mittelsteg, Mitschwingen je Clip) ziehen als Vorlagen mit, ohne
 * Datei (Deluxe, wie die Steeldrum in KS4 a). Die Tafel traegt den moeglichen Umfang A0–C8, jedes Instrument seinen in
 * `noteMin`/`noteMax` (Gruppe *Keys*, KS1 a); die Kurven reichen ueber die ganze Tafel (KL4-1 a). Die Gruppen folgen
 * `SaitenSpiel`: *Keys*, *String*, *Decay*, *Course*, *Excitation*, *Tangent*, *Damper*, *Pickups*, *Amp*, *Output*.
 * Den Bezug `outputReference` setzt `kern::normiereNachTafel` (IK2-10 a, eine Runde: der Bezug teilt nur den Ausgang).
 *
 * **Adapter** (Rechenweg Note): die erste Note des Auftrags; Stufe in dB und Tonhoehe von aussen; losgelassen am Ende der
 * Note (`ende − beginn`; Sustain steht in der Planung), der Daempfer wirkt, wo das Instrument einen hat. Spuren am Beginn
 * der Note (im Loop mit 31g): `damperSlider` (0 … 1, der Daempferschieber des Clavinets), `keyPressure` (Cent nach oben,
 * an der Grenze der Tafel gekappt — Grenze 0 bis zu einer Messung, IC F-4-1 a), `pickupSelection` (0 beide, 1 Steg,
 * 2 Mitte, 3 Gegenphase). Mitschwingen der anderen Choere gibt es nur je Clip (`rechneSaitenClip`; Rechenweg Clip mit
 * 31e/34k) — hier aus.
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/struckstring/StruckString.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::struckstring
{

/// Der Name des Kerns in der Fabrik und in der `.lvinst` (`"core"`, KL1 a).
inline constexpr std::string_view kCoreName = "struckString";

/// Die Spuren, die der Kern liest (§6a: der Editor zeigt genau diese; im Loop mit 31g).
inline constexpr std::string_view kLaneSlider = "damperSlider";    ///< 0 … 1 am Beginn der Note
inline constexpr std::string_view kLaneKeyPressure = "keyPressure";  ///< Cent nach oben am Beginn der Note
inline constexpr std::string_view kLanePickup = "pickupSelection"; ///< 0 … 3 (`AbnehmerWahl`) am Beginn der Note

/// Der Bezug des Ausgangs.
inline constexpr std::string_view kReference = "outputReference";

/// Die Art des Kerns: Tafel, Auskunft und `erzeuge`.
[[nodiscard]] const CoreType& coreType();

/// Die Werte eines Spiels in der Reihenfolge der Tafel.
[[nodiscard]] Values valuesFrom(const StringPerformance& performance);
/// Das Spiel aus gerichteten Werten; fehlt ein Wert, bleibt die Vorgabe von `SaitenSpiel`.
[[nodiscard]] StringPerformance performanceFrom(const Values& values);

/// Die Wahl der Tonabnehmer aus dem Wert einer Spur `pickupSelection` (gerundet, auf 0 … 3).
[[nodiscard]] PickupSelection pickupSelectionFrom(double value);
/// Der Anschlag fuer die erste Note eines Auftrags (siehe Kopf).
[[nodiscard]] StringStroke strokeFrom(const StringPerformance& performance, const ToneJob& job);

/// Eine Vorlage: ein mitgeliefertes Instrument des Kerns — Name der Datei, Titel, die Werte ohne Bezug (den setzt
/// `InstrumentTuneTool`), ob es ausgeliefert wird.
struct Preset
{
    std::string name;
    std::string title;
    StringPerformance performance;
    bool shipped = true;
    /// QM1 a: die Quellen der Werte ohne Kurve, die nicht die eigene Vorgabe (`lumiviz`) sind (die Kurven tragen ihre in
    /// `spiel`); die Tafel traegt die der ersten Vorlage
    SourcesPerValue sources;
};
/// Die Vorlagen in der Reihenfolge von IC `test_hammer_rest.cpp`: Clavinet, Hackbrett, Cimbalom (nur das Clavinet
/// ausgeliefert, KL1 a).
[[nodiscard]] const std::vector<Preset>& templates();
/// Die Werte einer Vorlage mit ihren Quellen (QM1 a).
[[nodiscard]] Values valuesOf(const Preset& templateValue);

/// Eine angeschlagene Saite hinter `Tonkern`.
class StringCore final : public ToneCore
{
public:
    explicit StringCore(StringPerformance performance);

    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    /// Eine Note (Rechenweg Note) mit `auftrag.frames` Werten; ohne Note still. Innere Groessen `contact` (Kontaktzeit
    /// in s, Kraftspitze in N) und `release` (Clavinet: der erste Teilton der ganzen Saite nach dem Loslassen, Hz).
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;

    [[nodiscard]] const StringPerformance& performance() const { return m_performance; }

private:
    StringPerformance m_performance;
};

}  // namespace lumi::kern::saite
