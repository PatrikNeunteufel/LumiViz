/**
 * @file Dauerton.hpp
 * @brief Messen eines gehaltenen Tons: Schwankung von Tonhoehe und Pegel und das Geraeusch zwischen den Teiltoenen
 *        (34m-10d, AT1 a / AT2 a; uebernommen aus der Probe `docs/modellierung/lippe-rohr/proben/2026-12-16_S279_at1_messung.cpp`,
 *        Messbericht `…/2026-12-16_S279_at1_at2_messung.md` §1)
 *
 * Fuer Aufnahmen und Modell dieselbe Kette:
 * - **Fenster:** das gehaltene Fenster ist die laengste Strecke mit Pegel (50-ms-Rahmen, Leistung ueber alle Kanaele) bis
 *   6 dB unter dem hoechsten Rahmen, an beiden Enden 0,15 s ab (`gehaltenesFenster`).
 * - **Tonhoehe:** B2 `tonhoehe` (YIN, 40 ms, Schritt 5 ms) am Kanal, Standardabweichung in Cent gegen den Median, dazu der
 *   Effektivwert in den Baendern 0–2, 2–8, 8–20, 20–100 Hz.
 * - **Pegel:** Standardabweichung der dB in 50-ms-Rahmen ueber alle Kanaele und am Kanal; Baender aus einer Huelle mit
 *   Rahmen von drei Perioden (mindestens 20 ms), Schritt 5 ms.
 * - **Geraeusch:** Kamm an k · f0 (f0 je Rahmen aus B2), Rahmen 12 Perioden (mindestens 46 ms), Blackman-Harris, doppelt
 *   aufgefuellt; Geraeusch = mittlere Leistung der Bins zwischen den Teiltoenen mal Zahl der Bins des Bandes, gegen den
 *   ganzen Ton — in den Baendern 0,1–2, 2–8, 8–16 kHz und in Oktaven 125 Hz … 16 kHz; wahlweise gegen einen Boden.
 *
 * Ohne Qt.
 */
#pragma once

#include "InstrumentMeasure/BuildingBlocks.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace lumi::measure
{

/// Die Baender des Kamms 0,1–2, 2–8, 8–16 kHz.
[[nodiscard]] const std::vector<double>& sustainedToneCombBands();
/// Die Oktaven des Kamms 125 Hz … 16 kHz.
[[nodiscard]] const std::vector<double>& sustainedToneOctaves();

/// Effektivwert je Band [von, bis) Hz einer Reihe mit Schritt `schrittS` (Mittel abgezogen, Parseval, ohne Fenster).
[[nodiscard]] std::vector<double> effectivePerBand(const std::vector<double>& series, double stepS, const std::vector<double>& limits);

/// Das Geraeusch zwischen den Teiltoenen je Band.
struct NoiseInComb
{
    std::vector<double> hnDb;             ///< je Band Ton gegen Geraeusch
    std::vector<double> againstToneDb;       ///< je Band Geraeusch gegen den ganzen Ton (alle Baender)
    std::vector<double> noiseBinMean;  ///< je Band mittlere Leistung je Bin zwischen den Teiltoenen
    std::size_t length = 0;               ///< Rahmenlaenge (fuer den Boden mit derselben)
};

/// Der Kamm ueber das Stueck `x` mit der Tonhoehe je Rahmen `th` aus B2 (f0 als Ersatz, wo ein Rahmen nicht stimmhaft ist).
[[nodiscard]] NoiseInComb noiseInComb(const std::vector<double>& x, int rate, const Pitch& th, double f0,
                                              const std::vector<double>& limits);

/// Mittlere Leistung je Bin je Band ueber alle Rahmen der Strecke [von, bis) mit Rahmenlaenge `laenge` (ohne Teiltoene).
[[nodiscard]] std::vector<double> floorPerBin(const std::vector<double>& x, std::size_t from, std::size_t to, int rate, std::size_t length,
                                             const std::vector<double>& limits);

/// Der Boden einer Datei: die leiseste Strecke von 0,25 s (fuenf 50-ms-Rahmen), Leistung gemittelt.
struct SustainedToneFloor
{
    double db = 0.0;
    std::size_t from = 0, to = 0;
};

/// Das gehaltene Fenster (siehe Kopf) und der Boden aus der Leistung je Abtastwert (`mittelLeistung`, ueber die Kanaele
/// gemittelt); leer, wenn das Signal kuerzer als zehn Rahmen oder das Fenster kuerzer als 0,3 s ist.
struct HeldWindow
{
    std::size_t from = 0, to = 0;
    SustainedToneFloor noiseFloor;
};
[[nodiscard]] std::optional<HeldWindow> heldWindow(const std::vector<double>& meanPower, int rate);

/// Das Ergebnis einer Messung.
struct SustainedTone
{
    bool valid = false;  ///< mindestens die Haelfte der Rahmen stimmhaft
    double f0 = 0.0, windowS = 0.0, voiced = 0.0;
    double sdCent = 0.0, sdDbMean = 0.0, sdDbChannel = 0.0;
    std::vector<double> centBand, dbBand;  ///< 0–2, 2–8, 8–20, 20–100 Hz
    NoiseInComb comb;                  ///< in `dauertonKammBaender()`
    NoiseInComb octaves;               ///< in `dauertonOktaven()`
    /// nur mit Boden: Geraeusch im Ton gegen den Boden je Band und Oktave (NaN = digitale Stille), Ton gegen Boden
    std::vector<double> aboveFloorDb, octavesAboveFloorDb;
    double toneAboveFloorDb = 0.0;
};

/// Misst das Stueck [von, bis) (Abtastwerte): `kanal` fuer Tonhoehe und Geraeusch, `mittelLeistung` je Abtastwert fuer den
/// Pegel ueber alle Kanaele (mono: `kanal²`). `sollHz` begrenzt die Suche der Tonhoehe auf eine Oktave darunter und darueber.
[[nodiscard]] SustainedTone measureSustainedTone(const std::vector<double>& channel, const std::vector<double>& meanPower, std::size_t from,
                                     std::size_t to, int rate, double expectedHz, const SustainedToneFloor* noiseFloor = nullptr);

}  // namespace lumi::messung
