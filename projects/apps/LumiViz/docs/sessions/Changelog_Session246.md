# Changelog Session 246 (2026-12-06)

> Diese Sitzung hat die Befunde an der IC-Vorlage der Klasse 7 nachgerechnet und den Teilplan 34m geschrieben.
> Am Programm ändert sich nichts.

## Entschieden

- **LR2 a:** Das Alphorn bekommt einen modalen Resonator; Posaune und Trompete behalten die Schleife.
- **LR3 a:** Die Bohrung des Alphorns nach den Quellen wird gestreckt und am gespielten Ton gestimmt.
- **LR4 a:** Das Alphorn spielt nur seine Naturtöne; die übrigen Tasten sind stumm und ausgewiesen.
- **LR5 a:** Lippen mit Quelle; die Posaune nach Mattéoli u. a. 2021 Tab. 1.
- **LR6 a:** Der Weg der Expression zum Blasdruck wird am Haltepunkt in 34m-6 entschieden.

## Neu

- Befund `docs/modellierung/lippe-rohr/2026-12-06_S246_gegenproben_vor_teilplan.md` mit zwei Programmen und Rohausgaben
  unter `docs/modellierung/lippe-rohr/proben/` (Zeitschritt der Vorlage; lineare Stabilitätsanalyse an der genauen
  Eingangsimpedanz).
- Teilplan 34m-1 bis 34m-11 im Konzept §6.

## Geändert

- `docs/audio/Instrumente_IC_Konzept.md` 0.138.0.
- Offene Punkte 1.479.0, README der Klasse 7.

## Befunde

- Die Bohrung ist passiv (|R| ≤ 0,9995); das |R| bis 1,09 entsteht im abgetasteten, gekürzten Filter der Schleife.
- Am Alphorn ist das Filter zu kurz: An den Spitzen 1–5 stellt die Schleife 20–60 % der Impedanz dar. Das Alphorn der
  Vorlage spricht auch an seinen eigenen Naturtönen 2–9 nicht an.
- Die Lippe der Vorlage ist siebenmal leichter als die von Mattéoli u. a. 2021; an der Posaune liegt die Schwelle unten
  mehr als zehnmal unter der gemessenen.
- Posaune und Trompete fehlt das Mundstück als Engstelle. Mit der Trompete nach Soares als Abschnitte spannt die Schwelle
  über die Spitzen 2–8 den Faktor 11 statt 77.
- Die Bohrung des Alphorns nach den Quellen wird auf Fis gestimmt 3,45 m lang; die Hersteller nennen 3,40–3,47 m.
- Offen: warum der Zeitschritt am Alphorn an den Spitzen 6–9 nicht anspricht.

## Tests

- Keiner gelaufen (keine Änderung am Programm). **2002 Cases.**
