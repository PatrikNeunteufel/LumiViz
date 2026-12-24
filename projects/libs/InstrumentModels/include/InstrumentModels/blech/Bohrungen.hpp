/**
 * @file Bohrungen.hpp
 * @brief Klasse 7: die vermessenen Bohrungen der Rechenfassung 2 (34m-7a; Herleitung
 *        `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §1.1, §4.1, §9.7 Punkt 6, §10.1)
 *
 * - **Posaune (LR7 a):** Conn 88H nach Braden 2006 (Dissertation Edinburgh), Tab. 5.1 (PDF S. 89, gedruckt 72) und das
 *   Glied 1 (Mundstueck und Mundrohr, 26,1 cm) aus den Vektordaten der Abb. 5.3 (PDF S. 88). Zielgroesse ist die gemessene
 *   Eingangsimpedanz der Abb. 8.3.
 * - **Trompete (LR22 a):** Smith-Watkins nach Harrison-Harsley 2018 Abb. 4.15 (PDF S. 152, gedruckt 130), 59 Punkte aus
 *   den Vektordaten, 1,3813 m; dazu der Stimmzug 58,1 mm (im mf am Dauerzustand gestimmt, §10.1) im Zylinder.
 * - **Alphorn (LR19 a, LR11-2 a):** Mundstueck nach Schneider 1995 S. 15–16 mit dem Kessel als Napf (Tiefe 23 mm, Weite
 *   18 mm, Paraboloid, 3,5 cm³; Form angenommen, Schneider nennt sie), Kegel nach Marcinnò u. a. 2026 Tab. 3 Horn 3,
 *   Becher nach Abb. 3b (S249 §4); die Verlaengerung auf Fis sitzt in Kegel 1 (0,787114 m statt 0,53992 m; 3,422 m ohne
 *   Mundstueck), die uebrigen Kegel und der Becher ungestreckt (Herleitung
 *   `docs/modellierung/lippe-rohr/2026-12-14_S273_herleitung_alphorn.md` §2.3, §6).
 *
 * Alle mit dem Abschluss ohne Flansch ueber den ganzen Bereich (`Abschluss::Unbeflanscht`, LR20 a).
 */
#pragma once

#include "InstrumentModels/gemeinsam/Wellenschleife.hpp"

namespace lumi::core_models::blech
{

/// Die Posaune Conn 88H, Zug zu (die erste Lage); der Zug verlaengert den Zylinder um bis zu `kZugConn88HM` (hin und
/// zurueck: der Zylinder steht fuer den Weg durch beide Rohre des Zugs).
[[nodiscard]] GeteilteBohrung posauneConn88H();
inline constexpr double kZugConn88HM = 1.06;

/// Der Stimmzug der Trompete nach LF2 a (S287, aendert LR22 a: 58,1 mm waren am Ton der Lippe mit einer Schwingung
/// gestellt): an der gemessenen Impedanz (Harrison-Harsley 2018 Abb. 4.16, Spitzen 2–6 der offenen Bohrung bei 20 °C auf
/// −7 … +9 Cent).
inline constexpr double kTrompeteStimmzugM = 0.021;
/// Die Trompete Smith-Watkins mit Stimmzug (Vorgabe 21 mm), Ventile offen.
[[nodiscard]] GeteilteBohrung trompeteSmithWatkins(double stimmzugM = kTrompeteStimmzugM);
/// Der Zusatz aller drei Ventile (Griff 123 als Summe, Herleitung §10.1: L = c/(2·116,54 Hz) bei 26,85 °C mal
/// (2^(2/12) − 1) + (2^(1/12) − 1) + (2^(3/12) − 1)) — fuer die Mischung der Saetze; die Ventile selbst in 34m-7b.
inline constexpr double kAlleVentileM = 0.1824 + 0.0886 + 0.2819;

/// Das Alphorn (ganze Bohrung, fuer den modalen Resonator) mit der Laenge von Kegel 1 (Vorgabe `kAlphornKegel1M`).
[[nodiscard]] Bohrung alphorn(double kegel1M);
[[nodiscard]] Bohrung alphorn();
/// Die Laenge von Kegel 1 des Alphorns mit der Verlaengerung auf Fis (LR11-2 a), gestellt nach LF2 a (S287, S293) mit der
/// Lippe mit zwei Schwingungen und der Luft nach LF1 a: im mf liegt der Ton auf der Mitte des klingenden Bereichs der
/// Lippe (Naturtoene 4–12 im Median 0 Cent; mit 0,787 m, 3,422 m, −16,5), in der Herstellerspanne 3,40–3,47 m: 3,400 m
/// ohne Mundstueck, der zweite Naturton erreichbar (Proben `2026-12-19_S293_alphorn_laenge_*`).
inline constexpr double kAlphornKegel1M = 0.76531;

}  // namespace lumi::kern::blech
