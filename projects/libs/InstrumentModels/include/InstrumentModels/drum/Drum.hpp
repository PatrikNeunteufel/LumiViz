/**
 * @file Trommel.hpp
 * @brief InstrumentModels, Klasse 5 Membran: ein Schlag auf eine Trommel — Felle modal mit Luftlast und Kessel (`gemeinsam/Membran`),
 *        Schlaegel bzw. Stock mit Hertz-Kontakt (`stosse`), Tonhoehengleiten aus der Energie, Teppich der Snare als
 *        Mischform, Spielweisen am Schritt, Wirbel ueber die Dauer (`klassen/Klasse 5 - Membran/modell-entwurf.md`;
 *        Entscheide Patrik 2026-10-29: F-1 … F-8 a ueber FRAGEN_KONSOLIDIERT T6, T7, T8)
 *
 * **Schlag:** der Kopf (Masse, Kontakt K·δ^α — Bilbao et al.: 0,028 kg, K = 1,6·10⁸, α = 2,54, nur Bericht) trifft
 * das Schlagfell an der Schlagstelle mit der Auftreffgeschwindigkeit der Staerke (F-2 a: gestuft im Namen, der Rest
 * Pegel); Kontakt am Modell (Dahl 2011: „5–8 ms for a mezzoforte stroke“, nachgelesen PDF-S. 2).
 *
 * **Tonhoehengleiten** (Marogna, Avanzini & Bank 2010 Gl. 20, nachgelesen): T_qs = E·h/(2πR²(1 − ν²)T₀)·E(t), die
 * Energie E(t) des Fells alle 32 Takte; jede Mode ×√(1 + T_qs/T₀).
 *
 * **Teppich** (F-6 a, Mischform — vereinfacht): ein Rauschen, getastet von der Bewegung des Resonanzfells in der Mitte
 * (die Draehte schlagen an, wenn das Fell sich entfernt), Band 2–8 kHz; **ohne** Drahtmoden (offen). **Hohe Frequenzen**
 * ueber `bisHz`: ein abklingendes Rauschen (statistischer Teil, KB1 a), Pegel mit der Kraft (offen).
 *
 * **Ausgang:** der Schall unter 45°: je Mode Beschleunigung × Fernfeld-Staerke × (−i)^m.
 *
 * Uebernommen aus IC `rechnung/klassen/05_membran/` (`bb7e6d6`) wortgleich bis auf Namensraum, Kopf und Includes;
 * geaendert (Instrumente_IC_Konzept.md 34h-3, TM1 a, TM2 a; Uebernahme-Journal J44): `kennzeichen` entfaellt (IK2-9);
 * `TrommelAnschlag::tempo` setzt die Geschwindigkeit von aussen (der Adapter: tempoFf · 10^(stufe/20)); das Glissando
 * folgt der Spur `pitch` (ohne Punkte die IC-Rampe `glissandoCent`); der Belag eines Fells steht als Werte in
 * `TrommelSpiel::belaege` (`belagFunktion` baut daraus `Fell::belag`); neu `trommelNachklang`.
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/Modal.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentModels/common/Membrane.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace lumi::core_models::drum
{

enum class Strike
{
    Normal,     ///< an der Schlagstelle der Art
    Center,      ///< in der Mitte (nur m = 0; an der Pauke ein tonloser Schlag — Packer, nur Inhalt)
    Rim,       ///< nahe am Rand (r = 0,85·a)
    Rimshot, ///< Rimshot: Fell und Reifen zugleich (Klick des Reifens offen)
    Hoop,     ///< Cross-Stick: nur der Reifen (Klick), das Fell schwach
    Damped,  ///< die Hand liegt auf: Daempfung ×6 (offen)
};

/// Der Belag eines Fells als Werte (IC: eine Funktion in `Fell::belag`, `Vorgaben.cpp` Tabla): die Dichte relativ zum
/// Fell 1 + (σ² − 1)·½(1 − tanh((x − kante)/breite)) ueber x = r/a (Sathej & Adhikari 2008 — nur Bericht; die Deutung
/// von σ² offen).
struct Padding
{
    bool an = false;
    double sigma = 1.0;
    double edge = 0.5;
    double width = 0.1;
};

/// Die Dichte des Belags ueber r/a als Funktion fuer `Fell::belag` (leer, wenn er nicht an ist).
[[nodiscard]] std::function<double(double)> paddingFunction(const Padding& padding);

struct DrumPerformance
{
    std::string name;
    int note = 36;                    ///< die Rolle im Kit (feste Note); Pauke: tiefste Note des Umfangs
    int noteMax = 36;                 ///< Pauke: hoechste Note (Pedal); sonst = note
    bool tunable = false;            ///< Pauke (F-5 a): die Note waehlt die Spannung, (1,1) auf der Note
    std::vector<Fell> membranes;          ///< Schlagfell, (Resonanzfell)
    std::vector<Padding> paddings;       ///< je Fell der Belag als Werte (kuerzer = ohne); `belag` der Felle folgt ihm
    Kettle kettle;
    double strikePositionRel = 0.4;     ///< r/a (Pauke ¼ Radius vom Rand: 0,75 — nur Bericht)
    ImpulseExciter mallet;
    double tempoPp = 1.0, tempoFf = 8.0;  ///< m/s (Dahl: Akzent ≈ doppelte Geschwindigkeit; Torin 5 m/s; offen)
    double toHz = 4000.0;
    // --- Gleiten (Marogna et al. 2010): E·h, ν des Fells ---
    double youngH = 3.5e9 * 0.2e-3;  ///< E·h in N/m (Avanzini & Marogna S. 898: 3,5 GPa, 0,2 mm — nur Bericht)
    double nu = 0.2;
    // --- Teppich (Snare) ---
    bool snares = false;
    // die Rauschanteile relativ zum normierten Ausgang (ein ff-Schlag hat die Spitze 0,5):
    double snaresLevel = 0.0;       ///< je Schnelle des Resonanzfells / Auftreffgeschwindigkeit (offen)
    double highLevel = 0.02;         ///< statistischer Teil ueber `bisHz`, je 100 N Kraft (offen)
    double clickLevel = 0.3;         ///< Reifen (Rimshot, Cross-Stick) bei ff — halbphysikalisch (offen)
    // --- Wirbel ---
    double rollHz = 14.0;          ///< Schlaege je s (offen)
    int bounces = 1;                 ///< Aufschlaege je Schlag (Snare-Buzz 4–9, Miura — nur Bericht)
    double outputReference = 1.0;
    /// die gerechneten Moden (bei der Spannung der Vorgabe); geteilt, damit Kopien billig sind
    std::shared_ptr<const std::vector<FellMode>> modes;
    double referenceHz = 0.0;         ///< Pauke: (1,1) bei der Spannung der Vorgabe
};

struct DrumStrike
{
    double strength = 0.5;     ///< 0 … 1 (Geschwindigkeit geometrisch zwischen pp und ff)
    double tempo = 0.0;       ///< > 0: die Geschwindigkeit des Kopfes in m/s statt aus `staerke` (TM1 a, der Adapter)
    Strike strike = Strike::Normal;
    int note = 0;             ///< Pauke: die Note; sonst egal
    double glissandoCent = 0.0;  ///< Pauke: Pedal ueber die Dauer (F-5 a, Pitch-Spur)
    Lane pitch;               ///< mit Punkten (Cent, Frames ab dem Schlag) statt `glissandoCent` (34h-3)
    double rollS = 0.0;     ///< > 0: Wirbel ueber diese Dauer (F-4 a)
    bool withoutSnares = false; ///< Snare: Teppich ab
    int rate = 48000;
};

struct DrumMeasurement
{
    double contactS = 0.0;
    double forcePeakN = 0.0;
    double glideCent = 0.0;  ///< die Tonhoehe der tiefsten Mode 10 ms nach dem Schlag gegen 1 s danach
};

/// Die Moden einmal rechnen (an der Spannung der Vorgabe).
void prepare(DrumPerformance& s);
void computeDrumTone(const DrumPerformance& s, const DrumStrike& a, std::vector<float>& mono, std::int64_t frames,
                      DrumMeasurement* measurement = nullptr);
/// So viele Frames klingt der Ton ab dem Schlag, bis die langsamste Mode um 60 dB gefallen ist (nach den Schlaegen
/// eines Wirbels), hoechstens `hoechstens` (34h-3; IC kennt keinen Nachklang).
[[nodiscard]] std::int64_t drumTail(const DrumPerformance& s, const DrumStrike& a, std::int64_t maximum);

[[nodiscard]] DrumPerformance buildDefaultTom();
[[nodiscard]] DrumPerformance buildDefaultTimpani();
[[nodiscard]] DrumPerformance buildDefaultBassDrum();
[[nodiscard]] DrumPerformance buildDefaultSnare();
[[nodiscard]] DrumPerformance buildDefaultTabla();
[[nodiscard]] DrumPerformance buildDefaultConga();
[[nodiscard]] DrumPerformance buildDefaultBongo();

}  // namespace lumi::kern::trommel
