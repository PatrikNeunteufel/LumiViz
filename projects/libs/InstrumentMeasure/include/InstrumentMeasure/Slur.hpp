/**
 * @file Bindung.hpp
 * @brief Messen des Uebergangs zwischen zwei gebundenen Noten eines geblasenen Tons (34m-10h-1; uebernommen aus der Probe
 *        `docs/modellierung/lippe-rohr/proben/2026-12-20_S294_bindung_auswertung.py`, Herleitung
 *        `…/2026-12-20_S294_herleitung_bindung.md` §4)
 *
 * Gemessen wird an einem Ton aus zwei Noten mit dem Wechsel bei `wechselS`: der Pegel am abgestrahlten Schall, die Tonhoehe
 * am Druck im Kessel.
 *
 * - **Pegel:** gleitender Effektivwert ueber zwei Perioden des tieferen Tons (wenigstens 10 ms), Schritt 1 ms; die Dauertoene
 *   aus 0,28 s vor dem Wechsel und 0,28 s am Ende.
 * - **Tonhoehe:** Autokorrelation ueber vier Perioden von 0,45 mal dem tieferen Ton, Schritt 2 ms; der erste Gipfel ueber 0,8
 *   des hoechsten, parabolisch; kein Gipfel ueber 0,5 = kein Ton. An der Oktave kippt sie waehrend des Uebergangs zwischen
 *   Grundton und Oktave — dort ist `anMs` unsicher (Herleitung §4).
 *
 * Ohne Qt, deterministisch.
 */
#pragma once

#include <vector>

namespace lumi::measure
{

/// Der Uebergang (siehe Kopf).
struct SlurMeasure
{
    double level1Db = 0.0, level2Db = 0.0;  ///< die Dauertoene vor dem Wechsel und am Ende (dB re 1)
    double hz1 = 0.0, hz2 = 0.0;            ///< ihre Tonhoehen (Median; 0 = kein Ton)
    double dipDb = 0.0;                   ///< tiefster Pegel ab 50 ms vor dem Wechsel gegen den leiseren Dauerton
    double below10Ms = 0.0;                 ///< so lange mehr als 10 dB unter dem leiseren Dauerton …
    double below20Ms = 0.0;                 ///< … mehr als 20 dB
    double anMs = -1.0;                     ///< ab dem Wechsel, bis die zweite Tonhoehe bleibend auf ±25 Cent steht; −1 = nie
    double settledMs = 0.0;                   ///< ab dem Wechsel, bis der Pegel in ±3 dB des zweiten Dauertons bleibt
    double peakDb = 0.0;                  ///< groesster Betrag in den 60 ms nach dem Wechsel gegen den der Dauertoene
    double jumpDb = 0.0;                  ///< groesster Schritt von Takt zu Takt um den Wechsel gegen den der Dauertoene (Knack)

    /// Reisst der Ton ab (laenger als 20 ms mehr als 20 dB unter dem leiseren Dauerton)?
    [[nodiscard]] bool breaksOff() const { return below20Ms > 20.0; }
};

/// Misst einen Ton von `schall.size() / rate` Sekunden (`schall` abgestrahlt, `kessel` gleich lang) mit den Zieltoenen `f1`
/// und `f2` beiderseits des Wechsels. Vor dem Wechsel und danach braucht es wenigstens 0,35 s; sonst bleibt alles auf der Vorgabe.
[[nodiscard]] SlurMeasure measureSlur(const std::vector<double>& soundPressure, const std::vector<double>& cup, int rate, double changeS, double f1,
                                       double f2);

/// Pegel (dB re 1) und Tonhoehe der letzten 0,28 s eines Tons mit denselben Verfahren — die Note allein als Vergleich. Die
/// Tonhoehe sucht wie `messeBindung` mit den Zieltoenen `f1` und `f2`.
struct EndTone
{
    double levelDb = -300.0, hz = 0.0;
};
[[nodiscard]] EndTone measureEnd(const std::vector<double>& soundPressure, const std::vector<double>& cup, int rate, double f1, double f2);

}  // namespace lumi::messung
