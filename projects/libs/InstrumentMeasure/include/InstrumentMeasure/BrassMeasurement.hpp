/**
 * @file BlechMessung.hpp
 * @brief Die Messkette am Kern `lipReed` (Klasse 7, Rechenfassung 2; Instrumente_IC_Konzept.md 34m-7e): Grundton am Ende
 *        eines Laufs, Pegel des abgestrahlten Schalls in 1 m, Schwelle am Ton
 *
 * Aus den Proben S252 (`2026-12-07_S252_kennlinie.hpp`) und dem Test 34m-7b in die Bibliothek gezogen, damit Stimmer,
 * Waechter und Messfall dieselbe Kette messen:
 *
 * - **Grundton** (`grundtonAmEnde`): staerkste Linie 25–2000 Hz in einer FFT ueber die letzten 2^14 Takte (Hann, ohne
 *   Mittelwert), parabolisch, dann ueber die Phase zwischen zwei Fenstern von 0,15 s nachgeschaerft; traegt die halbe oder
 *   drittel Frequenz mehr als 15 % der Linie, ist sie der Grundton.
 * - **Pegel in 1 m** (`blechSchall`): der Kern gibt seit LR26 a den abgestrahlten Druck in 1 m aus (aus der Leistung ueber
 *   alle Richtungen, Pa; `BlechInnen::summe`) — gemessen wird an ihm, je Teilton bis 12 kHz (Hann), unbewertet, A- und
 *   K-bewertet (ITU-R BS.1770, 48 kHz), dazu der Schwerpunkt. Der Teilplan nannte noch „aus dem Fluss am offenen Ende“
 *   (Monopol, vor LR26 a).
 * - **Schwelle am Ton** (`schwelleAmTon`; Herleitung §4.3, §10.2: das Mass des Pruefstands traegt das Alphorn nicht): der
 *   Kern mit fester Lippe und festem Blasdruck; ueber der Schwelle waechst die Amplitude am erwarteten Ton (Kessel ohne
 *   Mittelwert, Hann) zwischen den Fenstern 20–40 % und 80–100 % der Laufzeit oder steht schon gross (Spitze–Spitze ueber
 *   5 % des Blasdrucks), und der Grundton aus den Nulldurchgaengen liegt auf ±50 Cent am Ton. Raster von 13 Punkten in ln P,
 *   dann zehnmal gehalbiert. Laufzeit am Alphorn 12 s (§10.2: in 3 s am 8. Naturton falsch positiv).
 *
 * Ohne Qt, deterministisch.
 */
#pragma once

#include "InstrumentMeasure/BlowingThreshold.hpp"
#include "InstrumentModels/brass/Brass.hpp"

#include <vector>

namespace lumi::messung
{

/// Der Grundton am Ende von `x` (48 kHz, siehe Kopf); 0 = keiner.
[[nodiscard]] double grundtonAmEnde(const std::vector<double>& x);
/// ST1-2 a (S282): die Tonhoehe nahe an einem bekannten Ziel — die staerkste Linie in ±150 Cent um `ziel` (Hann ueber die
/// letzten `dauerS` von `x`, 48 kHz), erst in 2 Cent, dann in 0,05 Cent um das Groesste, parabolisch. Ein Sprung der Messung
/// auf eine Oktave oder einen Oberton (wie `grundtonAmEnde` an tiefen Toenen, Probe S282) faellt so nicht ins Gewicht; fuer
/// kleine Verschiebungen eines Tons, dessen Lage man kennt. 0 = keine Linie.
[[nodiscard]] double tonhoeheNahe(const std::vector<double>& x, double ziel, double dauerS);

/// Der Pegel des abgestrahlten Schalls in 1 m, dB re 20 µPa.
struct BlechSchall
{
    double lz = -200.0;  ///< unbewertet
    double la = -200.0;  ///< A-bewertet
    double lk = -200.0;  ///< K-bewertet
    double schwerpunktHz = 0.0;
};

/// Aus dem abgestrahlten Druck `p` (Pa in 1 m, 48 kHz) an den Teiltoenen von `hz` im Fenster [vonS, bisS].
[[nodiscard]] BlechSchall blechSchall(const std::vector<double>& p, double hz, double vonS, double bisS);

/// Was ein Lauf des Kerns zeigt (aus seinen inneren Groessen mit `kesselMerken`), gemessen in den letzten 0,6 s.
struct BlechLauf
{
    bool endlich = false;      ///< kein NaN, kein Unendlich im Kessel
    bool steht = false;        ///< Hub im Kessel ueber dem halben Blasdruck, das letzte Fenster gegen das 1,2 s davor auf 3 %
    double hz = 0.0;           ///< Grundton des Flusses (`grundtonAmEnde`); 0 = keiner
    double hubRel = 0.0;       ///< Spitze–Spitze des Kessels im letzten Fenster ueber dem Blasdruck
    double kesselMinPa = 0.0;  ///< kleinster Druck im Kessel im letzten Fenster
    double einschwingS = -1.0; ///< ab hier bleibt der Hub dauerhaft ueber dem halben Endwert (−1: nie)
    BlechSchall schall;        ///< Pegel in 1 m im letzten Fenster
};

/// Misst einen Lauf von `dauerS` (48 kHz) bei Blasdruck `druckPa`.
[[nodiscard]] BlechLauf messeLauf(const core_models::blech::BlechInnen& innen, double dauerS, double druckPa);

/// Die Schwelle am Ton (siehe Kopf) bei Lippenfrequenz `lippeHz` und Zusatzlaenge `zusatzM`, gesucht zwischen `vonPa` und
/// `bisPa` mit Laeufen von `dauerS`.
[[nodiscard]] KernSchwelle schwelleAmTon(const core_models::blech::BlechSpiel& s, double lippeHz, double zusatzM, double zielHz, double vonPa,
                                         double bisPa, double dauerS = 12.0);

}  // namespace lumi::messung
