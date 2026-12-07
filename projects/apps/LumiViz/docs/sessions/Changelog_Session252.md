# Changelog Session 252 (2026-12-07)

> Diese Sitzung hat für die Blechblasinstrumente die Herleitung der nächsten Fassung des Kerns abgeschlossen (34m-6):
> wie die Expression zum Blasdruck wird, welche Tasten jedes Instrument trägt, wie der Schall abgestrahlt wird, welche
> Bohrung die Trompete bekommt und wie das Alphorn seine Resonanzen führt. Am Programm ist nichts geändert.

## Entschieden

- **LR14 a:** Der Blasdruck einer Taste ist ihre Anblasschwelle mal einem Faktor, 1,25 im Pianissimo bis 3,4 im
  Fortissimo. Der feste Höchstdruck entfällt.
- **LR15 a:** Das Alphorn bekommt die Lippe nach Doc u. a. 2023 unverändert.
- **LR16 a:** Der Tonbeginn bekommt einen Zungenstoß; die Einschwingzeit wird Zielgröße.
- **LR17 a:** Die Posaune wird mit dem Pedalton B♭1 und den Tasten F2 bis D5 ausgeliefert.
- **LR18 a, LR22 a:** Die Trompete wird die Smith-Watkins-B♭-Trompete nach Harrison-Harsley 2018, mit Standardgriffen.
- **LR19 a:** Das Alphorn wird mit den Naturtönen 2 bis 21 ausgeliefert; die Bohrung ist 3,457 m lang.
- **LR20 a, LR23 a:** Abstrahlfilter fester Länge, nach dem Zug gemischt; das Alphorn führt seine Resonanzen mit Polen
  aus der Übertragung und komplexen Residuen und strahlt über eine eigene Bank von Moden ab.
- **LR21 a:** Die Klasse bekommt im Wächter der Lautheit über den Umfang eine eigene Grenze von 22 LU.

## Neu

- Herleitung `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §8 (Weg der Expression), §9 (Umfang,
  Abstrahlung, Dynamik), §10 (Trompete, Alphorn).
- Proben mit Ausgabe unter `docs/modellierung/lippe-rohr/proben/2026-12-07_S252_*` (49 Dateien).

## Geändert

- `docs/audio/Instrumente_IC_Konzept.md` 0.148.0, Offene Punkte 1.489.0, README der Klasse.

## Befunde

- Posaune: F2 bis C5 klingen bei jeder Stärke auf ±1 Cent; Cis5 und D5 mit kleinerer Dynamik; E2 trägt nicht, weil der
  Zug dafür 35 cm zu kurz ist.
- Trompete: Die bisherige Bohrung stand nicht in B♭. Mit der vermessenen Bohrung klingen 28 von 29 Tasten im Pianissimo
  und alle im Fortissimo auf ±10 Cent; der Pegel über den Umfang ist 13 bis 14 dB.
- Alphorn: Die Naturtöne 3, 4 und 7 bis 21 klingen bei jeder Stärke auf ±10 Cent; der 2. liegt rund 60 Cent zu tief, der
  5. und 6. im Pianissimo 12 bis 16 Cent zu hoch; der 1. und der 22. sind nicht spielbar.
- Der Ton setzt steil ein: knapp über der Schwelle gibt es leise stehende Töne. Mit einem Zungenstoß stehen sie schnell;
  die Dynamik erreicht dann 13 bis 28 dB.
- Gegen gemessene Pegel einer Trompete (Fletcher & Tarnopolsky 1999) liegt das Modell im Fortissimo 3,5 bis 6,5 dB zu
  tief, und der Pegel wächst mit dem Blasdruck nur halb so steil. Beides ist als Lücke benannt.
- Die Resonanzen des Alphorns über 1 kHz waren bisher 40- bis 83-mal zu stark gedämpft; das Ergebnis im gespielten
  Umfang ändert sich mit der Korrektur um höchstens 4 Cent und 0,7 dB.

## Tests

- Keiner gelaufen (kein Programmcode). **2021 Cases.**
