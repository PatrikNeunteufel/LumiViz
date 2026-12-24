/**
 * @file HammerKern.hpp
 * @brief InstrumentModels, Kern `hammerString`: der Fluegel als erster Kern hinter `Tonkern` — Tafel, Werte ↔ Spiel,
 *        Adapter (Instrumente_IC_Konzept.md 34d, IK2-3 a, IK2-4 a, FU1 a, FU2 a)
 *
 * Die Tafel traegt den Umfang je Instrument (Gruppe *Keys*, `noteMin`/`noteMax`, KL4 a — die Kurven reichen ueber die
 * ganze Tafel A0–C8, KL4-1 a), die 22 Kurven aus `kurvenAngaben()` (Gruppen *String*, *Choir*, *Decay*, *Hammer*, *Damper*) und
 * die Gruppe *Pedals* (FU2 a): `undampedFrom`, `softFactor`, `moderatorStiffness`, `moderatorExponent`. Der
 * Resonanzboden steht nicht in der Tafel, sondern an der Schicht (FU1 a) — die App faltet ihn.
 *
 * Der Adapter haelt das Spiel (`HammerSaite`, `Pedalwerte`) und rechnet je Auftrag eine Note mit `rechneHammerTon`.
 * Getreten werden *Soft*, *Practice* und *Una corda* ueber die Spuren `soft`, `practice` und `unaCorda` (Wert ≥ 0,5 am
 * Beginn der Note);
 * Sustain und Sostenuto stehen in der Planung (`halten`); ein halb getretenes Sustain kommt als Spur `damper` (S306).
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentModels/hammer/HammerString.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"
#include "InstrumentCore/ToneCore.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lumi::core_models::hammer
{

/// Der Name des Kerns in der Fabrik und in der `.lvinst` (`"core"`).
inline constexpr std::string_view kCoreName = "hammerString";

/// Die Spuren, die der Kern liest (FU2 a): Pedal *Soft* und *Practice* getreten (0/1).
inline constexpr std::string_view kLaneSoft = "soft";
inline constexpr std::string_view kLanePractice = "practice";
/// Seit 31f (UF11 a): *Una corda* getreten (0/1) — der Hammer trifft N − 1 Saiten des Chors.
inline constexpr std::string_view kLaneUnaCorda = "unaCorda";
/// Seit S306 (HP7-3 a): die Stellung des Daempfers ueber der Saite, 0 (liegt an) … 1 (frei), auf `kDaempferStufen` Stufen
/// gerundet. Eine Treppe: jeder Punkt gilt bis zum naechsten. Der erste Punkt ist das Loslassen der Taste (spaetestens das
/// Ende der Note); ohne die Spur liegt der Daempfer ab dem Ende der Note an. Die Planung bildet sie aus *Sustain*.
inline constexpr std::string_view kLaneMute = "damper";

/// Die erste Taste ohne Daempfer in der Vorgabe: F6 — die obersten 20 Tasten (SFZ von *Salamander*: *Notes without
/// dampers* ab `lokey=89`; D1 a, S152).
inline constexpr int kDefaultUndampedFrom = 89;

/// Die Werte der Gruppe *Pedals* (FU2 a; aus IC `Tastatur`, Klasse 1 Rest).
struct PedalValues
{
    /// die erste Taste ohne Daempfer; `kTasteMax` + 1 = jede hat einen
    int undampedFrom = kDefaultUndampedFrom;
    /// *Soft*: so viel langsamer trifft der Hammer (1 = wie ohne; offen, IC K1 F-4-1 a)
    double softFactor = 1.0;
    /// *Practice*: der Filz des Moderators in Reihe, F = Q_m·δ_m^p_m (offen, IC Entwurf §2.1)
    double moderatorStiffness = 2.0;
    double moderatorExponent = 2.0;

    [[nodiscard]] bool operator==(const PedalValues&) const = default;
};

/// Die Art des Kerns: Tafel, Auskunft und `erzeuge`.
[[nodiscard]] const CoreType& coreType();

/// Die Werte einer Hammer-Saite (der Umfang `noteMin`/`noteMax` nach KL4 a, alle Kurven, dazu die Pedalwerte) in der
/// Reihenfolge der Tafel.
[[nodiscard]] Values valuesFrom(const HammerString& stringIndex, const PedalValues& pedals = {},
                             std::pair<int, int> keyRange = {kKeyMin, kKeyMax});
/// Die Hammer-Saite aus gerichteten Werten (`richteWerte` ohne Fehler); fehlt eine Kurve, bleibt sie leer.
[[nodiscard]] HammerString stringFrom(const Values& values);
/// Die Pedalwerte aus gerichteten Werten; fehlt einer, gilt die Vorgabe.
[[nodiscard]] PedalValues pedalValuesFrom(const Values& values);

/// Eine Vorlage: ein mitgeliefertes Instrument des Kerns neben dem Fluegel (34i, KL2 a) — Name der Datei, Titel, Saite
/// und Pedalwerte, ob es ausgeliefert wird. Der Fluegel selbst ist die Tafel (`hammerSaiteVorgabe`), keine Vorlage.
struct Preset
{
    std::string name;
    std::string title;
    HammerString stringIndex;
    PedalValues pedals;
    /// der Tastenumfang des Instruments (KL4 a), tiefste und hoechste Taste
    std::pair<int, int> keyRange{kKeyMin, kKeyMax};
    bool shipped = true;
    /// QM1 a: die Quellen der Werte ohne Kurve, die nicht die eigene Vorgabe (`lumiviz`) sind (die Kurven tragen ihre
    /// in `saite`)
    SourcesPerValue sources;
};
/// Die Vorlagen aus IC `VorgabenRest.cpp` in dessen Reihenfolge: Upright, Honky-tonk, CP-70 (34i-1).
[[nodiscard]] const std::vector<Preset>& templates();
/// Die Werte einer Vorlage mit ihren Quellen (QM1 a): `werteAus(saite, pedale)`, dazu je Wert ohne Kurve die Quellen
/// der Vorlage, sonst `lumiviz`.
[[nodiscard]] Values valuesOf(const Preset& templateValue);

/// Der Anschlag fuer die erste Note eines Auftrags: Taste, Tonhoehe, Stufe, Haltezeit (Ende − Beginn), Daempfer nach
/// `ungedaempftAb`, Rate; Soft, Practice und Una corda aus den Spuren am Beginn der Note.
[[nodiscard]] HammerStrike strokeFrom(const ToneJob& job, const PedalValues& pedals);

/// Der Fluegel hinter `Tonkern`.
class HammerCore final : public ToneCore
{
public:
    HammerCore(HammerString stringIndex, PedalValues pedals);

    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    /// Eine Note (Rechenweg Note): der Ton von `rechneHammerTon` mit `auftrag.frames` Werten, in Einheiten von
    /// `kHammerKraftBezug` Newton am Steg. Ohne Note bleibt er still. Innere Groesse `contact`: Kontaktzeit in s und
    /// Kraftspitze in N. Mit einem Koerper im Auftrag (`Tonauftrag::steg`) bremst er die Saite (31i-8, `rueckwirkung`).
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;

    [[nodiscard]] const HammerString& stringIndex() const { return m_string; }
    [[nodiscard]] const PedalValues& pedals() const { return m_pedals; }

private:
    /// Die Bremsung einer Taste durch diesen Koerper, je Koerper und Taste einmal gerechnet und gemerkt.
    [[nodiscard]] std::vector<double> brakingFor(const std::shared_ptr<const Bridge>& bridge, int key) const;

    HammerString m_string;
    PedalValues m_pedals;
    mutable std::mutex m_mutex;
    mutable std::map<std::pair<std::shared_ptr<const Bridge>, int>, std::vector<double>> m_braking;
};

}  // namespace lumi::kern::hammer
