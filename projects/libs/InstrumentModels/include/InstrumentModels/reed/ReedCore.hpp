/**
 * @file ZungeKern.hpp
 * @brief InstrumentModels, Kern `freeReed` (Klasse 10, durchschlagende Zunge): Tafel, Werte ↔ Spiel, Adapter, die
 *        Vorlagen der Instrumente (Instrumente_IC_Konzept.md 34j-2, IK2-3 a, IK2-4 a, IK2-8 a, IK2-10 a, IK2-11 a)
 *
 * **Ein Kern, vier Instrumente** (KS1 a): die Tafel traegt den moeglichen Umfang MIDI 21–108, jedes Instrument seinen
 * eigenen in `noteMin`/`noteMax` (Gruppe *Keys*, dazu `bassBelow`: darunter spielt die Bass-Seite des Akkordeons, 0 =
 * keine). Die Gruppen folgen den Abschnitten von `ZungenSpiel` (Keys, Reed, Chamber, Wind, Ranks, Bass ranks, Case,
 * Tunable, Output); die Choere sind Listen. **Rechenfassung 2** (34j-6): die Groessen der Zunge (*Reed*) und der Kanzelle
 * (*Chamber*) sind Kurven je Taste mit Belegkraft und Quellen je Kurve; *Wind* ist ein Druckbereich fuer alle Tasten
 * (`windMin`, `windMax`, ZV2 a). **Gestimmt** (IK2-11 a) sind f₀ der Zunge je Note (`reedFrequency`) am mittleren Druck
 * (ZV5 a), der Bend ueber das Ventil je Taste (ZV8 a: `bendStep1` … `bendStep7` bei den Oeffnungen 2^(−k/4), dazu
 * `bendLimitOpening`, `bendLimitCent`), Stufe → Staerke je Taste (ZV10 a: `strengthAtLevel2` … `strengthAtLevel20`) und
 * der Ausklang je Taste (ZV11 a: `releaseTime`) — der Stimmer `InstrumentMeasure/ZungeStimmen`. Bis Rechenfassung 1 stimmte er dazu ein Fenster des Drucks je
 * Note, in dem die Expression waehlte (IC); das Fenster ist jetzt Pruefgroesse („jede Taste deckt den Windbereich“).
 * Den Bezug `outputReference` setzt `kern::normiereNachTafel` mit der Probe von LumiViz (Mitte des Umfangs, 1 s).
 *
 * **Adapter** (Rechenweg Note): die erste Note des Auftrags; die Staerke ist die Staerke der Stufe an der gespielten
 * Taste (`staerkeBei`, ZV10 a) mal der Expression (Spur `expression`, ohne Spur 1 — SK4 a) und waehlt den Druck im
 * Windbereich; `vibrato` (Cent) moduliert den Druck mit 5 Hz; gehalten wird bis zum Ende der Note, danach setzt der Wind
 * in 30 ms ab. `pitch` (Cent, ZV9 a) schliesst das Ventil ueber die gestimmte Kurve der Taste (`ventilFuerCent`: nur
 * abwaerts, gekappt an ihrer Grenze; ZV7 a, ZV8 a). Laufen die Spuren (mehr als ein Punkt), liest der Kern sie ueber die
 * Zeit, dazu `bellows` (34j-7, ZV3 a). Die Tonhoehe kommt aus der Note, nicht aus `hz`. Der Nachklang ist der gestimmte
 * Ausklang der Taste (ZV11 a).
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/reed/Reed.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::reed
{

/// Der Name des Kerns in der Fabrik und in der `.lvinst` (`"core"`, IK2-8 a: nach dem Verfahren).
inline constexpr std::string_view kCoreName = "freeReed";

/// Die Namen der gestimmten Werte, in der Reihenfolge der Tafel.
inline constexpr std::string_view kNaturalFrequency = "reedFrequency";
/// ZV8 a: der Bend je Taste — `bendStep1` … `bendStep7` (Cent bei den Oeffnungen `bendStufe(k)`) und die Grenze.
inline constexpr std::string_view kBendLimitOpening = "bendLimitOpening";
inline constexpr std::string_view kBendLimitCent = "bendLimitCent";
[[nodiscard]] std::string bendStepName(int k);  ///< k = 0 … kBendStufen − 1
/// ZV10 a: Stufe → Staerke je Taste — `strengthAtLevel2` … `strengthAtLevel20` (die Staerke bei −2 … −20 dB).
[[nodiscard]] std::string strengthLevelName(int k);  ///< k = 0 … kStaerkeStufen − 1
/// ZV11 a: der Ausklang je Taste nach dem Wind (Sekunden).
inline constexpr std::string_view kTail = "releaseTime";
/// Alle gestimmten Werte in der Reihenfolge der Tafel.
[[nodiscard]] std::vector<std::string> tunedNames();
/// Die Spur der Balgrichtung (34j-7, ZV3 a): 0/1, am Wechsel bricht der Druck ein; im Loop erst mit 31g (wie `motor`).
inline constexpr std::string_view kLaneBellows = "bellows";
/// Der Bezug des Ausgangs.
inline constexpr std::string_view kReference = "outputReference";
/// Die innere Groesse: die Spitze der Auslenkung der ersten Zunge / ihre Laenge.
inline constexpr std::string_view kInnerTip = "reedTip";

/// Die Art des Kerns: Tafel, Auskunft und `erzeuge`.
[[nodiscard]] const CoreType& coreType();

/// Die Werte eines Spiels in der Reihenfolge der Tafel (ohne Abdruecke).
[[nodiscard]] Values valuesFrom(const ReedPerformance& performance);
/// Das Spiel aus gerichteten Werten; fehlt ein Wert, bleibt die Vorgabe von `ZungenSpiel`.
[[nodiscard]] ReedPerformance performanceFrom(const Values& values);

/// Der Anschlag fuer die erste Note eines Auftrags (siehe Kopf); die Stufe ueber die gestimmten Kurven des Spiels.
[[nodiscard]] ReedStroke strokeFrom(const ReedPerformance& performance, const ToneJob& job);

/// Eine Vorlage: ein Instrument des Kerns — Name der Datei, Titel, die Werte ohne gestimmte Werte und Bezug (die setzt
/// `InstrumentTuneTool`). Die Dateien kommen mit 34j-8 (IK2-8 a), soweit 34j-5 sie traegt.
struct Preset
{
    std::string name;
    std::string title;
    ReedPerformance performance;
    /// QM1 a: die Quellen der Werte ohne Kurve, die nicht die eigene Vorgabe (`lumiviz`) sind; die Tafel traegt die der
    /// ersten Vorlage; die Kurven tragen ihre Quellen selbst (34j-6)
    SourcesPerValue sources;
};
/// Die vier Vorlagen in der Reihenfolge der IC-Vorgaben (Akkordeon, Harmonium, Melodica, Mundharmonika).
[[nodiscard]] const std::vector<Preset>& templates();
/// Die Werte einer Vorlage mit ihren Quellen (QM1 a): `werteAus(spiel)`, dazu je Wert ohne Kurve die Quellen der
/// Vorlage, sonst `lumiviz`.
[[nodiscard]] Values valuesOf(const Preset& templateValue);

/// Eine Zunge hinter `Tonkern`.
class ReedCore final : public ToneCore
{
public:
    explicit ReedCore(ReedPerformance performance);

    /// Der gestimmte Ausklang der gespielten Taste (`releaseTime`, ZV11 a), hoechstens `hoechstens`.
    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    /// Eine Note (Rechenweg Note) mit `auftrag.frames` Werten; ohne Note still. Innere Groesse `reedTip`.
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;

    [[nodiscard]] const ReedPerformance& performance() const { return m_performance; }

private:
    ReedPerformance m_performance;
};

}  // namespace lumi::kern::zunge
