/**
 * @file Bausteine.hpp
 * @note Uebernommen aus IC `rechnung/messung/Bausteine.hpp` (bb7e6d6, IC Session 5; Instrumente_IC_Konzept.md
 *       34e-3, Journal J21): nur Namensraum (lumi::messung), Fft-Typ (lumi::kern::Fft) und Includes geaendert.
 * @brief Messkette: die neuen Bausteine fuer die Klassen ausser dem Fluegel (`gemeinsam/messkette.md` §3, B1–B8) —
 *        reines C++ gegen `gemeinsam/Fft`, geprueft an synthetischen Signalen mit bekannten Werten (AUFTRAG_BAU §5;
 *        Genauigkeit wie 31d-1: Zeiten 3 %, Pegel 0,5 dB, Schwebung 2 % — je Baustein im Test belegt)
 *
 * | Baustein | misst | Verfahren (hier gebaut) |
 * |---|---|---|
 * | B1 `verfolgeTeiltoene` | Frequenz und Amplitude je Teilton je Rahmen | Spitzen der Kurzzeit-FFT (Hann, parabolisch auf dB), Verfolgung nach McAulay & Quatieri (Fortsetzung zur naechsten Spitze im Fenster, sonst Tod) |
 * | B2 `tonhoehe` | f0(t), stimmhaft ja/nein | YIN (de Cheveigné & Kawahara 2002: kumulierte mittlere normierte Differenz, absolute Schwelle, parabolisch) |
 * | B3 `vibrato` | Rate (Hz), Tiefe (Cent), AM je Teilton und ihre Lage zur FM | Spektrum der Abweichung von f0(t) bzw. der Huelle im Suchbereich 3–10 Hz (Essentia: 4–8 Hz) |
 * | B4 `rest` | Pegel des Rests gegen das Periodische, in Baendern | Rest = Signal minus Resynthese aus B1 (SMS, Serra & Smith 1990) |
 * | B5 `einschwingen` | Dauer bis zum regelmaessigen Ton | Zeit vom Einsatz, bis der Effektivwert je Rahmen 3 dB unter dem gehaltenen Teil erreicht und f0 stimmhaft ist |
 * | B6 `modalfit` | Frequenz, Daempfung, Amplitude und Phase je Mode ohne Reihe | ESPRIT (reell, Kovarianz der Hankel-Matrix, Jacobi) nach Ege, Boutillon & David 2009 — ohne die Zerlegung in Baender und ohne ESTER (Ordnung fest; offen) |
 * | B7 `baenderUeberZeit` | Energie je Terzband je Rahmen, Schwerpunkt | Kurzzeit-FFT, Summe je Band |
 * | B8 `gleiten` | Frequenz der staerksten Mode ueber die ersten 100–300 ms | B1 auf der staerksten Spur |
 *
 * **Erkennung nur am Bezug** (L4, `gemeinsam/messkette.md` §3a): `amplitudenBei` misst ein Signal bei vorgegebenen
 * Frequenzen und Zeiten (der Struktur des Bezugs) ohne eigene Erkennung — so wird das Modell gemessen.
 *
 * Belegkraft der Verfahren: die Quellen stehen in `gemeinsam/messkette.md` als „nur Bericht“; gebaut wurde aus der
 * Beschreibung dort und aus dem Lehrbuch, geprueft wird an synthetischen Signalen.
 */
#pragma once

#include "InstrumentCore/Fft.hpp"

#include <complex>
#include <span>
#include <vector>

namespace lumi::measure
{

// --- B6 Modalfit ohne Reihe --------------------------------------------------------------------------------

struct ModalfitMode
{
    double hz = 0.0;
    double sigma = 0.0;      ///< 1/s (T60 = ln1000/σ)
    double amplitude = 0.0;  ///< zur Zeit `ab` (dem Anfang des Ausschnitts)
    double phase = 0.0;
};

/// Die Moden eines abklingenden Signals im Ausschnitt [ab, ab + laenge): `ordnung` reelle Moden (2·ordnung komplexe
/// Pole, hoechstens 16), Hankel-Zeilen `zeilen`. Nach Frequenz sortiert; Moden mit σ < 0 (wachsend) fallen weg.
[[nodiscard]] std::vector<ModalfitMode> modalfit(std::span<const double> signal, int rate, std::size_t ab, std::size_t length,
                                                 int order, int rows = 96);

// --- B1 Teiltonverfolgung ----------------------------------------------------------------------------------

struct Track
{
    std::size_t start = 0;            ///< erster Rahmen
    std::vector<double> hz;           ///< je Rahmen ab `start`
    std::vector<double> levelDb;
};

struct Tracking
{
    double stepS = 0.0;
    double windowS = 0.0;
    std::vector<Track> lanes;
};

/// Spitzen ueber `schwelleDb` (gegen die groesste des Rahmens), je Rahmen; eine Spur setzt sich fort, wenn eine Spitze
/// innerhalb `sprungCent` liegt, sonst endet sie; neue Spitzen beginnen eine Spur. Spuren unter `mindestRahmen` fallen
/// weg.
[[nodiscard]] Tracking trackPartials(std::span<const double> signal, int rate, const lumi::core_models::Fft& fft, double windowS = 0.046,
                                           double stepS = 0.01, double thresholdDb = -60.0, double jumpCent = 50.0,
                                           std::size_t minimumFrames = 5);

// --- B2 Tonhoehe (YIN) -------------------------------------------------------------------------------------

struct Pitch
{
    double stepS = 0.0;
    std::vector<double> hz;       ///< 0 = nicht stimmhaft
    std::vector<double> qFactor;    ///< das Minimum der normierten Differenz (0 = periodisch)
};

[[nodiscard]] Pitch pitch(std::span<const double> signal, int rate, double minHz, double maxHz, double windowS = 0.04,
                                double stepS = 0.005, double threshold = 0.15);

// --- B3 Vibrato --------------------------------------------------------------------------------------------

struct Vibrato
{
    bool detected = false;
    double rateHz = 0.0;
    double depthCent = 0.0;       ///< halbe Spitze-Spitze-Abweichung
    double amDepthDb = 0.0;       ///< halbe Spitze-Spitze-Schwankung der Huelle
    double amPhaseDegrees = 0.0;     ///< Lage der AM gegen die FM (0 = gleichphasig)
};

/// Aus f0(t) (B2) und der Huelle in dB je Rahmen (gleicher Schritt): die staerkste Periodizitaet in [vonHz, bisHz].
/// `fensterS`: das Fenster, ueber das f0 und Huelle gemittelt sind — die Tiefe wird um dessen Daempfung
/// sinc(π·Rate·Fenster) berichtigt (ein Fenster von 40 ms nimmt einem Vibrato von 5,5 Hz 8 % der Tiefe).
[[nodiscard]] Vibrato vibrato(const std::vector<double>& f0Hz, const std::vector<double>& envelopeDb, double stepS, double fromHz = 3.0,
                              double toHz = 10.0, double windowS = 0.0);

// --- B4 Rest -----------------------------------------------------------------------------------------------

struct Rest
{
    double periodicDb = 0.0;  ///< Effektivwert der Resynthese
    double restDb = 0.0;        ///< Effektivwert des Rests
    double distanceDb = 0.0;     ///< periodisch − Rest (wie HNR)
    std::vector<double> restSignal;
};

/// Der Rest nach Abzug der Resynthese aus der Verfolgung (Phasen durch Integration der Frequenz, Amplituden linear
/// zwischen den Rahmen; die Phase je Spur so gewaehlt, dass sie im ersten Rahmen zum Signal passt).
[[nodiscard]] Rest rest(std::span<const double> signal, int rate, const Tracking& v, const lumi::core_models::Fft& fft);

// --- B5 Einschwingen ---------------------------------------------------------------------------------------

/// Die Zeit vom Einsatz (1 % der Spitze) bis der Effektivwert je 10 ms auf 3 dB an den Median der zweiten Haelfte
/// heranreicht — fuer gehaltene Toene. In s.
[[nodiscard]] double attackTransient(std::span<const double> signal, int rate);

// --- B7 Baender ueber der Zeit -----------------------------------------------------------------------------

struct Bands
{
    double stepS = 0.0;
    std::vector<double> centers;               ///< Terzmitten (Hz)
    std::vector<std::vector<double>> levelDb; ///< je Rahmen je Band
    std::vector<double> centroidHz;        ///< je Rahmen
};

[[nodiscard]] Bands bandsOverTime(std::span<const double> signal, int rate, const lumi::core_models::Fft& fft, double windowS = 0.02,
                                       double stepS = 0.01);

// --- B8 Gleiten --------------------------------------------------------------------------------------------

/// Die Frequenz der staerksten Spur ueber die ersten `bisS` Sekunden (je Rahmen von B1).
[[nodiscard]] std::vector<double> glide(const Tracking& v, double toS = 0.3);

// --- Messung an der Struktur des Bezugs (L4) ----------------------------------------------------------------

/// Die Amplitude (dB) des Signals bei `hz` in Fenstern der Laenge `fensterS` um die Zeiten `zeitenS` (Hann, DFT bei
/// genau dieser Frequenz) — ohne eigene Erkennung; stetig in den Parametern des Modells.
[[nodiscard]] std::vector<double> amplitudesAt(std::span<const double> signal, int rate, double hz, const std::vector<double>& timesS,
                                                double windowS);

}  // namespace lumi::messung
