/**
 * @file BlechStimmen.hpp
 * @brief Messen und Stimmen am Kern `lipReed` (Klasse 7): Tonhoehe, Ansprechen und Schwankung des Kessels eines
 *        Blechblasinstruments, der Stimmer (Instrumente_IC_Konzept.md 34m-2, 34m-3, IK2-2 a, IK2-11 a)
 *
 * Uebernommen aus IC `rechnung/klassen/07_lippe_rohr/Blech.cpp` (Vorlage unter `harvest/`), der Messteil von `simuliere`
 * wortgleich: IC mass im Kern (`BlechMessung`), hier misst `InstrumentMeasure` an den inneren Groessen des Kerns
 * (`BlechInnen`, IK2-2 a) — die Schwankung als Spitze–Spitze des Kesseldrucks im letzten Fuenftel des Haltens ueber dem
 * Blasdruck (mindestens 1 Pa), die Tonhoehe mit YIN (B2, 25 … 2000 Hz) als Median der stimmhaften Rahmen im gehaltenen
 * Teil der letzten Note (ab 0,1 s nach ihrem Beginn, fruehestens ab der Haelfte des Haltens, mindestens 0,1 s, mehr als
 * die Haelfte stimmhaft) am Ausgang vor Bezug und Ausblende.
 *
 * **Der Stimmer** (34m-3; IC `Blech.cpp` `stimme` wortgleich, je Note ein Stuetzpunkt): die Register aus den Spitzen der
 * Eingangsimpedanz mit Kessel (mit Zug auf einem Raster von 22 Zuglagen), mit Ventilen der Griff je Note am Modell
 * (jeder Griff bei mf mit f_L/f = 0,82, je gedruecktes Ventil 3 Cent Aufschlag) und ein Stimmzug fuer das ganze
 * Instrument (das obere Quartil der Abweichung an jeder zweiten Note); je Note die Anblasschwelle (Halbierung in ln P
 * zwischen 50 Pa und dem Hoechstdruck, neun Schritte, Kriterium Schwankung ≥ 0,3 nach 0,4 s mit der Lippe 0,9), dann
 * die Lippe bei mf, pp, ff durch das Modell auf 3 Cent (mit Zug stimmt bei mf die Zuglage, mit Ventilen die Lippe im
 * Sekantenverfahren je Griff). Die Noten rechnen unabhaengig voneinander und laufen auf dem Pool (`parallelJe`), die
 * Kurven sind dieselben wie der Reihe nach. Gestimmt wird immer aus dem ungestimmten Spiel: die gestimmten Kurven der
 * Werte wirken dabei nicht (IC stimmte die frische Vorgabe — mit einer alten Schwelle waehlte der Griff anders).
 *
 * **Seit 34m-7b (LR28 a)** rechnet der Stimmer an der Rechenfassung 2 nur weiter (die Register aus der Eingangsimpedanz
 * ohne Kessel, je spielbare Taste auf ihren Zielton, die Schwelle mit festem Blasdruck bis 32 kPa statt bis zum
 * Hoechstdruck); das Ende der Kennlinie stimmt er nicht. Der Stimmer der Rechenfassung 2 kommt mit 34m-7d.
 *
 * Ohne Qt.
 */
#pragma once

#include "InstrumentMeasure/Stimmen.hpp"
#include "InstrumentModels/blech/Blech.hpp"

#include <cstdint>
#include <vector>

namespace lumi::messung
{

/// Was IC `BlechMessung` am Ton mass.
struct BlechTon
{
    double spielHz = 0.0;  ///< die Tonhoehe der letzten Note im gehaltenen Teil (YIN)
    bool schwingt = false;
    /// Spitze–Spitze des Kesseldrucks im letzten Fuenftel des gehaltenen Teils, bezogen auf den Blasdruck — die Schwelle
    /// (Stimmer) verlangt 0,3: darunter steht nur ein kleiner Rest, kein Ton
    double kesselSchwankung = 0.0;
};

/// Misst einen gerechneten Ton aus seinen inneren Groessen wie IC: `a` und `frames` wie beim Rechnen.
[[nodiscard]] BlechTon messeBlechTon(const kern::blech::BlechInnen& innen, const kern::blech::BlechAnschlag& a, std::int64_t frames);

/// Einen Ton rechnen (`rechneBlechTon`) und messen; mit `ton` der Ton dazu.
[[nodiscard]] BlechTon messeBlech(const kern::blech::BlechSpiel& spiel, const kern::blech::BlechAnschlag& a, std::int64_t frames,
                                  std::vector<float>* ton = nullptr);

/// Dasselbe mit vorgegebener Steuerung (`rechneBlechTonGesteuert`) — der Weg des Stimmers.
[[nodiscard]] BlechTon messeBlechGesteuert(const kern::blech::BlechSpiel& spiel, const kern::blech::BlechAnschlag& a,
                                           const kern::blech::BlechSteuerung& st, std::int64_t frames, std::vector<float>* ton = nullptr);

/// Die gestimmten Kurven eines Spiels (Belegkraft *Rechnung*, je Note `noteMin` … `noteMax` ein Stuetzpunkt).
struct BlechStimmung
{
    kern::Kurve lippe;       ///< `lipRatio` (mf)
    kern::Kurve lippeLeise;  ///< `lipRatioPp`
    kern::Kurve lippeLaut;   ///< `lipRatioFf`
    kern::Kurve zug;         ///< `slideExtension`
    kern::Kurve schwelle;    ///< `blowingThreshold`
};

/// Stimmt ein Spiel ueber seinen Umfang (siehe Kopf); die gestimmten Kurven in `spiel` wirken dabei nicht.
[[nodiscard]] BlechStimmung blechStimmung(const kern::blech::BlechSpiel& spiel);

/// Der Stimmer des Kerns `lipReed`.
[[nodiscard]] Stimmer blechStimmer();

}  // namespace lumi::messung
