# Befund: die IC-Vorlagen der Klassen 3, 6, 8, 9 und 11 am gerechneten Ton

> **Sitzung:** S311 (2026-12-26), Opus 5.6; Grundlage für Reihenfolge und Umfang der fünf Klassen.  
> **Zweck:** vor jedem Teilplan messen, was die Vorlagen unter `harvest/instruments-calculation/rechnung/klassen/` am Ton
> tun (wie S188 für Klasse 10 und S245 für Klasse 7).  
> **Programm:** [proben/2026-12-26_S311_fuenf_klassen_messung.cpp](proben/2026-12-26_S311_fuenf_klassen_messung.cpp),
> gebaut mit [proben/2026-12-26_S311_bau.bat](proben/2026-12-26_S311_bau.bat) (clang, Schalter wie IC).  
> **Rohausgaben:** `proben/2026-12-26_S311_klasse<3|6|8|9|11>_*.txt` und `proben/2026-12-26_S311_rechenzeit.txt`.  
> **Nichts geändert** an Vorlagen und Programmcode. Läufe auf CCD2, ohne Taktprobe.

## Beleg des Baus

Zehn Abdrücke gleich `werte/abdruck_msvc.txt`: Violine, Viola, Cello, Kontrabass, Crash, Klarinette, Altsaxophon,
Blockflöte, Labialpfeife, Orgel. Der Bau rechnet wie IC.

## Was gemessen wurde

- **Klassen 3, 8, 9:** jede Taste bei Expression 0 / 0,5 / 1 (1 s). Tonhöhe dreifach: Messung des Kerns, YIN eng um den
  Sollton (f/1,6 bis 1,6·f), YIN weit (0,45·f bis 6,5·f; erkennt eine andere Periode). Lautheit nach BS.1770 über 0–1 s,
  Zeit bis 3 dB unter den Endpegel. Dazu Ketten, Vibrato, Pitch, die Raten 44,1 / 48 / 96 kHz.
- **„Trifft“:** der Ton schwingt, eng höchstens 10 Cent daneben, weit höchstens 50 Cent. Meldet die weite Messung die Oktave,
  zählt der Ton trotzdem, wenn die ungeraden Teiltöne höchstens 20 dB unter den geraden liegen (sonst klingt wirklich die Oktave).
- **Klasse 6:** sieben Becken, drei Schlagstellen, drei Stärken, 3 s; Kontakt über die Rate.
- **Klasse 11:** 61 Tasten mit und ohne Rotary, Schweller, volle Registrierung, Hochlauf des Horns.
- **Rechenzeit:** allein gerechnet. In den Klassen 3 und 8 abwechselnd 1 s und 3 s, je achtmal, davon der kleinste Wert.
  Der Takt schwankte zwischen den Läufen bis zum Doppelten; die Zahlen nennen die Größenordnung.

**Zum Vergleich:** Spanne über den Umfang höchstens 15 LU (LP3 a; Klasse 7: 22 LU), größter Sprung höchstens 12 LU
(GZ14 a, für gezupfte Instrumente), Rechenzeit höchstens 4,6 % der Echtzeit. Ob diese Grenzen für die fünf Klassen gelten,
entscheidet erst deren Teilplan.

## Überblick

| Klasse | Instrument | trifft | Spanne (LU, je Stärke) | größter Sprung (LU) | Dynamik, Median (LU) | Rechenzeit |
|---|---|---|---|---|---|---|
| 3 | Violine | 125 / 126 | 6,8 / 7,2 / 7,9 | 4,5 | 12,1 | 1,8 bis 17 % |
| 3 | Viola | 119 / 123 | 7,8 / 5,6 / 5,8 | 6,5 | 12,2 | wie Violine |
| 3 | Cello | 134 / 138 | 8,9 / 8,2 / 8,4 | 7,6 | 12,4 | 2,6 bis 20 % |
| 3 | Kontrabass | 117 / 120 | 15,4 / 13,2 / 16,0 | 9,6 | 11,1 | wie Cello |
| 8 | Klarinette | 98 / 99 | 13,0 / 10,6 / 10,4 | 6,6 | 2,6 | 0,5 %, dazu 26–58 ms je Ton |
| 8 | Sopransaxophon | 82 / 96 | 18,0 / 14,0 / 14,8 | 14,3 | 2,4 | 0,6 %, dazu 62–259 ms |
| 8 | Altsaxophon | 59 / 96 | 10,8 / 10,2 / 11,9 | 11,1 | 3,2 | 0,6 %, dazu 88–421 ms |
| 8 | Tenorsaxophon | 65 / 96 | 11,1 / 10,9 / 11,8 | 7,1 | 2,2 | 0,3–2,3 %, dazu 118–333 ms |
| 8 | Oboe, Fagott | nicht spielbar | — | — | — | — |
| 9 | Labialpfeife | 178 / 183 | 13,2 / 17,3 / 18,4 | 17,3 | 20,9 | 0,4 % |
| 9 | Blockflöte | 34 / 75 | 35,8 / 39,1 / 37,9 | 36,5 | 1,9 | 0,4 % |
| 9 | Shakuhachi | 7 / 75 | 41,1 / 39,1 / 37,2 | 30,3 | 0,0 | 0,4 % |
| 9 | Querflöte, Altflöte | nicht spielbar | — | — | — | — |
| 11 | Orgel | alle 61 | 23,7 (ohne Rotary 21,3) | 9,5 | Schweller 30 | 0,9 % (10 Tasten 2,7 %) |
| 11 | Hausorgel | alle 61 | 26,6 (ohne Rotary 24,8) | 10,8 | Schweller 34 | 1,0 % (10 Tasten 2,7 %) |
| 6 | sieben Becken und Gongs | ohne Tonhöhe | — | — | 22 bis 41 je Stelle | 84 bis 569 % |

## Klasse 3, Bogen und Saite

- **Tonhöhe und Pegel sind brauchbar.** Kein stummer Ton, kein NaN. Zwölf Töne von 507 treffen nicht; bei neun davon klingt
  die Oktave (ungerade Teiltöne 24 bis 38 dB unter den geraden), etwa Violine A4 mf, Cello F3 mf, Kontrabass D♯2 mf.
- **Spielweisen wirken:** Vibrato 30 Cent verlangt, 27,5 bis 27,8 gemessen; Pitch auf 3 Cent; Ketten auf 1 Cent.
- **Die Saite haftet zu kurz.** An der tiefsten leeren Saite müsste sie rund 92 % der Periode haften (1 − β). Gemessen bei
  Expression 0 / 0,5 / 1: Violine 74 / 67 / 66 %, Viola 89 / 83 / 73 %, Cello 81 / 74 / 66 %, Kontrabass 73 / 67 / 67 %. Das
  passt zum Bericht bs11 der Werkbank, der am Python-Nachbild zwei Gleitphasen je Periode findet. Am C++-Kern sind die
  Gleitphasen noch nicht gezählt.
- **Bei 96 kHz verstimmt:** Violine C7 −35 Cent, Viola E6 −24, Cello A5 −13, Kontrabass G4 −7.
- **Pegel der Spielweisen ungleich:** Pizzicato der Violine 16 LU unter Arco, am Kontrabass 13 LU darüber (Spitze 4,9).
- **Rechenzeit:** in der Mitte des Umfangs 17 bis 20 %, mit fester Bogenkraft 1,3 bis 1,5 %. Ursache: der Kern wertet vier
  Kurven der Kraft in jedem Takt neu aus, obwohl sie je Note fest sind. Einmal je Note gerechnet hält die Klasse die Grenze.

## Klasse 6, Becken und Gong

- **Zu teuer:** 1 s Ton braucht 0,8 s (Gong) bis 5,7 s (China), dazu 0,25 bis 1,2 s Vorabrechnung.
- **Es fehlen die Höhen:** die höchste Mode liegt zwischen 1188 Hz (Tamtam) und 3002 Hz (Splash). Das volle Band kostet nach
  bg11 rund 140-fache Echtzeit.
- **Lauter wird heller,** wie es sein soll (Tamtam Fläche ff 245 → 452 → 535 Hz über die erste Sekunde). Der Kontakt ist über
  die Rate stabil (rund 3 %), der Pegel auf 1,1 dB.
- **Die Gleichung ist die falsche:** die Vorlage rechnet eine flache Platte. Nach bg11 liegen die tiefen Moden des Crash
  dadurch 190 bis 1756 Cent neben der Messung; als flache Schale gerechnet −297 bis +415 Cent. Hier nicht nachgemessen.
- **Formen fehlen:** für Tamtam, Vorlage-Gong, Ride, China und Hi-Hat hat die Werkbank kein Profil gefunden.

## Klasse 8, Rohrblatt

- **Die Klarinette trägt.** Ein Ton verfehlt (D4 mf springt um 1926 Cent).
- **Die Saxophone kippen in der Tiefe:** Altsaxophon F3–C♯4 und Tenorsaxophon A2–F♯3 spielen die Oktave, Altsaxophon C♯3 noch höher. Nach rb11 hat
  dort eine höhere Mode der Vorlagenbohrung die niedrigere Schwelle. Das Tenorsaxophon braucht 235 bis 445 ms zum Einschwingen.
- **Kaum Dynamik:** 2,2 bis 3,2 LU von pp bis ff.
- **Vibrato und Pitch wirken nicht:** 30 Cent verlangt, 0,1 bis 2,3 gemessen; −100 Cent verlangt, −4 bis −7 gemessen.
- **Rechenzeit:** die Schleife ist billig, die Modensuche je Griff nicht. Sie lässt sich je Taste vorab rechnen.
- **Oboe und Fagott** spielen nicht: das Doppelrohrblatt und Maße von Rohr und Hülse fehlen.

## Klasse 9, Luftstrahl

- **Die Labialpfeife trägt** bis auf einen Sprung von 12,8 bis 17,3 LU an C♯6. Nach ls11 sind Taste 44 und 85–96 auf ein
  falsches Regime gestimmt, das passt zur Lage des Sprungs. Ketten liegen 9 bis 16 Cent zu tief.
- **Die Blockflöte stimmt nur bei mf:** pp und ff liegen meist 10 bis 80 Cent daneben, weil der Druck die Tonhöhe zieht; D6–E6
  spielen eine falsche Mode, die Kette C6→G6 läuft auf NaN.
- **Die Shakuhachi spielt nur D4–G4 bei mf;** C♯6 läuft auf NaN.
- **Querflöte und Altflöte** spielen nicht: die Bohrung liegt nur bei der UNSW, ohne Lizenz.

## Klasse 11, Tonrad

- **Die Tonhöhe stimmt** auf 0,71 Cent an den Rädern und 1,2 Cent am Ton. Nichts ist stumm.
- **Das Gefälle über den Umfang** (23,7 und 26,6 LU) kommt überwiegend aus den Pegeln der Räder. Der Sprung am 8′ zwischen
  F♯4 und G4 (rund 11 LU) steht so im Handbuch. Die Vorlage nimmt aber nur sieben Stützpunkte der 91 Werte und liegt nach
  tr11 bis 8,3 dB daneben.
- **Kerbe bei 800 Hz:** mit Rotary verliert der 8′ bei C5–F♯5 6 bis 7 LU, weil sich Tief- und Hochpass der Weiche dort auslöschen.
- **Übersteuerung:** 888888888 mit acht Tasten und vollem Schweller ergibt Spitze gegen Effektivwert 0,9 dB, fast ein Rechteck.
- **Rechenweg:** der Kern rechnet ganze Clips; diesen Weg gibt es im Programm noch nicht.

## Was die Werkbank dazu hat

Je Klasse liegen zwei Berichte unter `…\cmake\LumiViz_Research\ergebnisse\2026-11-17_{bs,bg,rb,ls,tr}{01,11}_*`. Keiner ist im
Repo oder gegengelesen. Aussagen oben mit „nach bs11 / bg11 / rb11 / ls11 / tr11“ stammen von dort und sind hier nicht geprüft.

## Was nicht gemessen ist

Kein Vergleich mit Aufnahmen, kein Hören. Aufnahmen liegen nur für Klasse 3 im Archiv (Iowa, TinySOL, TU-Note, VSCO, CNSM,
Lampis). Bei Klasse 6 endet das Fenster nach 3 s, bevor irgendein Becken um 60 dB abgeklungen ist.
