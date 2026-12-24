/**
 * @file UmlaufTafel.hpp
 * @brief InstrumentModels, Kern `pluckedString` Rechenfassung 2: die Tafel des Umlauf-Filters als Liste der Parametertafel
 *        (Instrumente_IC_Konzept.md ZK1 a — ein gestimmter Wert; UL3 a, UL3-1 a; Teilplan 34k-7d-3)
 *
 * Der Stimmer (`InstrumentMeasure/ZupfStimmen`) entwirft die Tafel aus den Saiten, `InstrumentTuneTool` schreibt sie in
 * die `.lvinst`, der Kern liest sie. Eine Liste, ein Eintrag je Stelle des Entwurfs:
 *
 * - **je Taste** (Harfe, Cembalo; `taste` ≥ 0): die Kette als Biquads (r, θ), der Verlust (eine Stelle, b und a) und die
 *   Ordnung des Thiran-Glieds (5, 3 oder 1 — die erste, die UL2 a hielt).
 * - **je Saite und Pedal** (Harfe, PD4 a; dazu `saitenTaste` ≥ 0): die Saite einer weissen Taste in einer Stellung, die nicht
 *   die Saite der Taste ist — C♭ ist `taste` 59, `saitenTaste` 60 (das Pedal ist `taste` − `saitenTaste`). Ein Eintrag ohne
 *   `saitenTaste` ist die Saite der Taste (KQ22 a: die weisse Taste in ♮, die schwarze die Saite darunter in ♯).
 * - **je Saite** (Gitarre, Laute, Oud; `chor` ≥ 0, `saite` im Chor): je Biquad die Legendre-Reihen von logit(r / 0,99) und
 *   logit(θ / π), der Verlust an den Buenden und auf halbem Weg (Lage und b, a). Thiran 5.
 *
 * Jeder Eintrag traegt den Takt, fuer den er entworfen ist (`rate`, SU1 a: `Umlauffilter::rate` bzw. `Saitentafel::rate`;
 * immer geschrieben, ohne das Feld 48 000 — so entstanden die Tafeln bis S225); der Kern nimmt nur Eintraege seines Takts
 * (`kSchleifenRate`).
 *
 * N und D des Glieds stehen nicht darin: der Kern stimmt sie zur Laufzeit am Grundton (`umlauf::stimmeAmGrundton`,
 * Bit fuer Bit wie der Entwurf). Buende und Mensur kommen aus dem Saitensatz, nicht aus der Tafel. Zahlenfolgen stehen als
 * Listen von Eintraegen mit dem Feld `value`.
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentModels/common/RoundTrip.hpp"

#include <string_view>
#include <vector>

namespace lumi::core_models::pluck
{

/// Der Name des gestimmten Werts in der Tafel des Kerns.
inline constexpr std::string_view kRoundTripTable = "loopFilterTable";

/// Dieselbe Tafel fuer die Saiten des 4' am Cembalo (S304), je Taste; leer an Instrumenten ohne Register. Ein eigener gestimmter
/// Wert: sie haengt nur an den Kurven des 4', die Tafel der uebrigen Saiten bleibt gueltig.
inline constexpr std::string_view kFourFootTable = "fourFootFilterTable";

/// Ein Eintrag der Tafel.
struct RoundTripEntry
{
    int key = -1;  ///< je Taste: die Taste; sonst −1
    int stringKey = -1;  ///< Harfe: die weisse Taste der Saite, wenn es nicht die Saite der Taste ist (PD4 a); sonst −1
    int course = -1;   ///< je Saite: der Chor (Saite des Satzes, wie die App sie zaehlt); sonst −1
    int string = 0;   ///< je Saite: die Saite im Chor (Laute: 1 die Oktavsaite)
    /// je Taste: Takt, Kette, Verlust und Ordnung des Glieds; N und D bleiben 0 / 4,5 (der Kern stimmt sie)
    roundtrip::RoundTripFilter filter;
    /// je Saite: Takt, Grad, Reihen und Verlust; Buende und Mensur bleiben 0 (der Kern setzt sie aus dem Saitensatz)

    /// Der Takt des Eintrags (je Taste der des Filters, je Saite der der Tafel).
    [[nodiscard]] double rate() const { return key >= 0 ? filter.rate : table.rate; }
    roundtrip::StringTable table;

    [[nodiscard]] bool operator==(const RoundTripEntry&) const = default;
};

/// Die Angabe der Liste (ohne `gestimmt`, das setzt die Tafel des Kerns).
[[nodiscard]] ParameterSpec roundTripTableSpec();

/// Die Eintraege als Liste der Parametertafel und zurueck (verlustfrei). Die Liste steht immer nach Taste, Saitentaste,
/// Chor, Saite geordnet (S244) — der Kern sucht je Eintrag, die Ordnung macht die geschriebene Tafel eindeutig.
[[nodiscard]] List roundTripTableList(const std::vector<RoundTripEntry>& entries);
[[nodiscard]] std::vector<RoundTripEntry> roundTripTableEntries(const List& list);

}  // namespace lumi::kern::zupf
