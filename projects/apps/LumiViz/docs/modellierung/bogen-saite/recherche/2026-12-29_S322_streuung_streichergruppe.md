# Streuung der Stimmen in einer Streichergruppe (36-9)

> **Stand:** 2026-12-29 (Session 322, Opus 5.6)  
> **Zweck:** Belegte Werte für Einsatz, Tonhöhe und Vibrato der Stimmen. Die Vorlage hatte sie nur gesetzt (±6 Cent, 0 bis 40 ms, ±0,4 Hz).  
> **Reichweite:** drei Suchen im Netz, Publikationsliste der Aalto-Gruppe, OpenAlex. Drei Arbeiten gelesen, die Zahlen unten am Seitenbild oder im Text geprüft.

## 1 Einsatz: gemessen

Pätynen 2011 (Dissertation Aalto), §7.2, Tab. 7.1 (S. 88), Standardabweichung der Einsätze gegen das Mittel der Gruppe:

| Weg | Stück | Gruppe | Standardabweichung | 2,5 % / 97,5 % |
|---|---|---|---|---|
| Video, Berufsorchester | Prokofjew | 3 Violinen | 40,1 ms | −98 / 102 ms |
| Video, Berufsorchester | Prokofjew | 3 Violen | 48,7 ms | −133 / 179 ms |
| Video, Berufsorchester | Prokofjew | 3 Celli | 45 ms | −86 / 103 ms |
| Video, geringere Auflösung | Dvořák | 7 Violinen | 82,1 ms | −140 / 142 ms |
| Kontaktmikrofone, Amateure | Sibelius | 12 Violinen | 40,4 ms | −102 / 84 ms |

- Die Verteilung ist annähernd normal (S. 86 f.). Für den Kontrabass gibt es keine Messung.
- Das Video misst die Bogenhand, die Kontaktmikrofone den Ton. Beide geben denselben Wert.
- Die Vorlage (0 bis 40 ms gleichverteilt, Standardabweichung rund 12 ms) streute also gut dreimal zu wenig.

## 2 Tonhöhe: an Gruppen gemessen, nicht je Spieler

- Pätynen 2011, S. 92: ±10 bis 12 Cent, **nach Gehör** eingestellt; mehr klinge nach einem schlechten Orchester.
- Dort S. 36 nach Meyer 2009: Die 3-dB-Breite der Teiltöne eines Ensembles reicht bis ±20 Cent. Aus zweiter Hand, Meyer nicht gelesen.
- Mattheij 2010 (AES 8016, S. 2 f.) misst die Breite des Teiltons erster Violinen im über 1,5 s gemittelten Spektrum: **ohne Vibrato 36 bis 54 Cent, mit
  Vibrato 82 bis 149 Cent**; ein einzelner Spieler gibt rund 10 und 60 Cent. Bei welcher Schwelle die Breite gelesen ist, steht dort nicht.
- Dort nach van Besouw u. a. 2008 (nicht selbst gelesen): Annehmbar ist eine Spanne der Tonhöhen von 24 Cent ohne und 34 Cent mit Vibrato.

Nachgerechnet mit 12 Stimmen ([Optionen](../proben/2026-12-29_S322_teiltonbreite_optionen.py), [Grundrechnung](../proben/2026-12-29_S322_teiltonbreite.py); Median
aus 80 Ziehungen, ohne / mit Vibrato). Beide Schwellen rahmen den Einzelton der Arbeit ein (7 / 61 und 11 / 74 Cent):

| Verstimmung je Stimme | bei −10 dB | bei −15 dB |
|---|---|---|
| normal, 10 Cent | 34 / 74 | **38 / 89** |
| normal, 10 Cent, höchstens 17 | 29 / 70 | 31 / 85 |
| gleichverteilt ±12 (Pätynen) | 24 / 67 | 27 / 83 |
| gleichverteilt ±6 (Vorlage) | 14 / 62 | 18 / 76 |

Bei −10 dB träfe erst eine Streuung von rund 14 Cent beide Bereiche (14 Stimmen: 48 / 84). Belegt sind damit 10 bis 14 Cent, nicht ein einzelner Wert. Raum und
Gleichlauf der Aufnahmen verbreitern die gemessenen Werte zusätzlich; das spricht für das untere Ende.

## 3 Vibrato: je Spieler gemessen

Li, Dinesh, Sharma, Duan 2017 (ISMIR), Abb. 9 und 10 (S. 128), Mediane aus der Abbildung abgelesen (±0,05 Hz, ±1 Cent):

| Violinist | P1 | P2 | P3 | P4 | Standardabweichung |
|---|---|---|---|---|---|
| Rate (Hz) | 5,15 | 4,7 | 5,75 | 5,9 | 0,55 |
| Breite (Cent) | 25 | 21 | 25 | 28 | 2,9 |

- Nur vier Spieler, Kammermusik, verschiedene Stücke. Rate und Breite gehen zusammen: Wer langsamer schwingt, schwingt schmaler.
- Je Instrument (Abb. 9): Violine 5,7 Hz und 26 Cent, Viola 5,6 und 26, Cello 5,75 und 24, Kontrabass 5,25 und 10.
- Dass die Phasen in einer Gruppe unabhängig sind, ist nicht gemessen gefunden, sondern Annahme.

## 4 Pegel und Klangfarbe

- Pätynen 2011, S. 90: Pegelschwankung mit 1 dB Standardabweichung bei 5 Hz, gewählt, nicht gemessen.
- Hörtest mit elf Personen (S. 89 bis 91): Alle drei Fassungen mit einzeln versetzten Stimmen wirkten stärker als Gruppe als ein Chorus-Effekt. Verschiedene Aufnahmerichtungen je
  Stimme verbesserten den Eindruck weiter; zufällige Filter je Violine (±6 dB in vier Bändern) taten es nicht.

## 5 Noch gesperrt

| Arbeit | wozu | Adresse |
|---|---|---|
| Meyer 2009, *Acoustics and the Performance of Music*, Abschnitt zum Chorklang der Streicher | Tonhöhe | https://doi.org/10.1007/978-0-387-09517-2 |
| Pätynen, Tervo, Lokki 2012, *Temporal Differences in String Bowing…* | Einsatz je Gruppe und Tempo | https://doi.org/10.1080/09298215.2012.708048 |
| Pätynen, Tervo, Lokki 2011 (WASPAA) | deckt sich mit §7 der Dissertation | https://doi.org/10.1109/ASPAA.2011.6082305 |
