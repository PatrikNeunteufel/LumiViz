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
 * - **Alphorn (LR19 a):** Mundstueck nach Schneider 1995 S. 15–16, Kegel nach Marcinnò u. a. 2026 Tab. 3 Horn 3, Becher
 *   nach Abb. 3b (S249 §4); Kegel und Becher gestreckt mit 1,0964 · 0,9933 (3,457 m ohne Mundstueck, im mf gestimmt).
 *
 * Alle mit dem Abschluss ohne Flansch ueber den ganzen Bereich (`Abschluss::Unbeflanscht`, LR20 a).
 */
#pragma once

#include "InstrumentModels/gemeinsam/Wellenschleife.hpp"

namespace lumi::kern::blech
{

/// Die Posaune Conn 88H, Zug zu (die erste Lage); der Zug verlaengert den Zylinder um bis zu `kZugConn88HM` (hin und
/// zurueck: der Zylinder steht fuer den Weg durch beide Rohre des Zugs).
[[nodiscard]] GeteilteBohrung posauneConn88H();
inline constexpr double kZugConn88HM = 1.06;

/// Die Trompete Smith-Watkins mit dem Stimmzug 58,1 mm, Ventile offen.
[[nodiscard]] GeteilteBohrung trompeteSmithWatkins();
/// Der Zusatz aller drei Ventile (Griff 123 als Summe, Herleitung §10.1: L = c/(2·116,54 Hz) mal
/// (2^(2/12) − 1) + (2^(1/12) − 1) + (2^(3/12) − 1)) — fuer die Mischung der Saetze; die Ventile selbst in 34m-7b.
inline constexpr double kAlleVentileM = 0.1803 + 0.0876 + 0.2786;

/// Das Alphorn (ganze Bohrung, fuer den modalen Resonator).
[[nodiscard]] Bohrung alphorn();
/// Die Streckung von Kegel und Becher des Alphorns (LR19 a).
inline constexpr double kAlphornStreckung = 1.0964 * 0.9933;

}  // namespace lumi::kern::blech
