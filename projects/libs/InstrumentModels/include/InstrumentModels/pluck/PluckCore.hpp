/**
 * @file ZupfKern.hpp
 * @brief InstrumentModels, Kern `pluckedString` (Klasse 2, gezupfte Saite) Rechenfassung 2: Tafel, Werte ↔ Spiel, Adapter,
 *        die Vorlagen der Instrumente (Instrumente_IC_Konzept.md IK2-3 a, IK2-8 a, IK2-10 a, IK2-11 a, GZ1-1 a, GZ5 a, GZ7 a,
 *        ZK1 a, ZK2 a, ZB1 a; Schnittfolge 34k-7d-4 (c), (e))
 *
 * **Ein Kern, fuenf Instrumente** (KS1 a): die Tafel traegt den moeglichen Umfang MIDI 21–108, jedes Instrument seinen
 * eigenen in `noteMin`/`noteMax` (Gruppe *Keys*). Gruppen: *Strings* (Harfe, Cembalo: die Saiten je Taste als Kurven; Gitarre,
 * Laute, Oud: der Saitensatz `stringSet` als Liste, ein Eintrag je Saite mit ihrem Chor, dazu Mensur und Buende), *Pluck*
 * (Ort, Auslenkung oder Kraft, Gesetz je Stufe, Winkel, Breite, Abloesetempo, Notenende), *Tunable* (die Tafel des
 * Umlauf-Filters `loopFilterTable`, gestimmt aus den Saiten — ZK1 a), *Output* (Bezug), seit 34k-7d-5 *Sympathetic strings*
 * (welche ungespielten Saiten mitschwingen), seit 34k-7d-6 *Key knock* (der Tastenstoss) *Buff stop* (der Lautenzug) und *Pedals* (das Diagramm der Harfe). Wie jeder Wert tragen die Kurven
 * der Saiten die Vorgabe der ersten Vorlage (das Cembalo); ein Instrument mit Saitensatz traegt sie, liest sie aber nicht —
 * der Satz geht vor (`ZupfSpiel::jeSaite`).
 *
 * **Adapter** (Rechenweg Note): die erste Note des Auftrags, Saite und Bund aus ihr (ZK2 a), gehalten bis zu ihrem Ende,
 * danach daempft der Daempfer am Sattel in `dampingTime` um 60 dB (ZN1 a). Der Kern rechnet den Koerper am Steg in seiner
 * Saitenschleife (`stegImAuftrag`, GZ5 a, GZ7 a): `rechneAmSteg` gibt die Kraft senkrecht zur Decke je Stegpunkt aus — den
 * der Note zuerst, dann die der mitschwingenden Saiten (34k-7d-5) — durch den Bezug geteilt; ohne `Steg` im Auftrag (oder
 * ohne den Stegpunkt der Note darin) rechnet er mit starrem Steg und ohne Mitschwingen (nichts koppelt die Saiten); eine
 * mitschwingende Saite ohne Stegpunkt faellt weg. `rechne` gibt die Summe der Kraefte als Ton (fuer Bezug und Proben). Der
 * Ton setzt `kVorlauf` nach dem Beginn der Note ein. Die Staerke kommt aus der Anschlagstufe (TM1 a). Am Ende der Note
 * daempft der Kern nur die gezupften Saiten, die mitschwingenden klingen frei aus (NF1 a). Der Tastenstoss (GZ10 a) trifft den
 * Boden am Stegpunkt der Note; mit starrem Steg gibt es keinen. Der Lautenzug (GZ11 a) sitzt an den gezupften Saiten. Die Pedale der Harfe
 * bestimmen die gespielte Saite und stimmen die mitschwingenden (PD2 a, PD3 a).
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/pluck/Pluck.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::pluck
{

/// Der Name des Kerns in der Fabrik und in der `.lvinst` (`"core"`, IK2-8 a: nach dem Verfahren).
inline constexpr std::string_view kCoreName = "pluckedString";
/// Die Fassung der Rechnung (ZB1 a: 2 seit 34k-7d-4).
inline constexpr int kAlgorithmVersion = 2;
/// Der Bezug des Ausgangs.
inline constexpr std::string_view kReference = "outputReference";

/// Die Art des Kerns: Tafel, Auskunft und `erzeuge`.
[[nodiscard]] const CoreType& coreType();

/// Die Werte eines Spiels in der Reihenfolge der Tafel (ohne Abdruecke).
[[nodiscard]] Values valuesFrom(const PluckPerformance& performance);
/// Das Spiel aus gerichteten Werten; fehlt ein Wert, bleibt die Vorgabe von `ZupfSpiel`.
[[nodiscard]] PluckPerformance performanceFrom(const Values& values);
/// 34k-8b (ZG2 a): der Saitensatz des Spiels fuer die App — je Chor die leere Saite, Mensur, Buende, bundlos; ohne Satz (Harfe,
/// Cembalo) leer.
[[nodiscard]] CoreStringSet stringSetOf(const PluckPerformance& performance);

/// Eine Vorlage: ein Instrument des Kerns — Name der Datei, Titel, die Werte ohne gestimmte Tafel und Bezug (die setzt
/// `InstrumentTuneTool`). Die Dateien kommen mit 34k-9.
struct Preset
{
    std::string name;
    std::string title;
    PluckPerformance performance;
    /// QM1 a: die Quellen der Werte ohne Kurve, die nicht die eigene Vorgabe (`lumiviz`) sind
    SourcesPerValue sources;
    /// mit Datei unter `asset/loop/instruments/` (wie KL1 a): seit 34k-9 alle fuenf (`test_LoopZupfInstrumente.cpp`)
    bool shipped = true;
    /// GS-4-2 a (S261): der Koerper unter `asset/loop/instrument_bodies/`, leer = derselbe Name (die Gitarre in D klingt am
    /// Koerper der Gitarre)
    std::string body;
};
/// Die Vorlagen (Cembalo, Harfe, Gitarre, Gitarre in D, Laute, Oud; GZ1 a, GZ1-1 a, GS-4-1 a).
[[nodiscard]] const std::vector<Preset>& templates();
/// Die Werte einer Vorlage mit ihren Quellen (QM1 a).
[[nodiscard]] Values valuesOf(const Preset& templateValue);

/// Eine gezupfte Saite hinter `Tonkern`.
class PluckCore final : public ToneCore
{
public:
    explicit PluckCore(PluckPerformance performance);

    /// Nach dem Ende der Note: Vorlauf, `dampingTime`, die langsamste Mode des Stegs im Auftrag bis −60 dB
    /// (ln 1000 / (π f η)), dazu 20 ms; mit Steg und mitschwingenden Saiten wenigstens bis die langsamste von ihnen ab dem
    /// Ende der Note um 60 dB gefallen ist (`freiBisStille`, NF1 a).
    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    /// Die Summe der Kraefte an den Stegpunkten als Ton (`auftrag.frames` Werte); ohne Note still.
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;
    /// Die Kraft je Stegpunkt: der der Note zuerst, dann die der mitschwingenden Saiten (ohne Note eine, Taste −1, still).
    void computeAtBridge(const ToneJob& job, std::vector<BridgeForce>& forces, InnerQuantities* innerQuantities = nullptr) const override;
    /// Dasselbe in Stuecken, zusammen Bit fuer Bit gleich (NK1 a).
    [[nodiscard]] std::unique_ptr<BridgeCalculation> beginAtBridge(const ToneJob& job) const override;

    [[nodiscard]] const PluckPerformance& performance() const { return m_performance; }

private:
    PluckPerformance m_performance;
};

}  // namespace lumi::kern::zupf
