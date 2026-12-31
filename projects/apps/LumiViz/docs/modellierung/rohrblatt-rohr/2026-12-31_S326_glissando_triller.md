# Klasse 8, Rohrblatt: Slide, Bend, Triller, Fall und Doit im Kern (37-8b)

> **Sitzung:** S326 (2026-12-31), Opus 5.6; zweiter Schritt der Schnittfolge 37-8 (RO23 a, RO25 a, [Konzept §6b](../../audio/Instrumente_IC_Konzept.md)).  
> **Stand:** erledigt; RO25 a hält, mit bekannten Abweichungen am Fagott und in der Tiefe von Alt und Tenor (§3).  
> **Code:** `Trill` in `InstrumentCore/ToneJob` (0.35.0), `woodwind/ReedPipe`, `woodwind/ReedPipeCore` (`InstrumentModels` 0.90.0); Tests `*37-8b*`.  
> **Proben:** `proben/2026-12-31_S326_gesten.cpp` (Tonhöhe gegen das Ziel), `…_lippe.cpp` (Reichweite der Lippe), `…_schritt.cpp` (Bindung je Schrittweite), `…_teile.cpp` (Anteile der
> Rechenzeit).

## 1. Was gebaut ist

- **Tonhöhe über den Takt der Rechnung:** Zwischen den Griffen zieht der Kern die Tonhöhe, indem er schneller oder langsamer rechnet. Sie folgt dem Ziel dann genau, und der Ton bleibt im Register.
  Die Klangfarbe wandert mit, eine höhere Tonhöhe kostet entsprechend mehr Rechenzeit.
- ***Slide*:** Die Finger laufen über die Zwischengriffe, 80 ms je Halbton, und kommen am Beginn der Zielnote an. Ist die Note davor zu kurz, läuft der Slide schneller. An Klarinette und
  Saxophonen gleitet die Tonhöhe stetig, an Oboe und Fagott hört man einen chromatischen Lauf.
- ***Fall* und *Doit*:** In den letzten 0,25 s der Note geht es fünf Halbtöne ab- oder aufwärts, erst langsam, dann schneller. Wo die Griffe enden, zieht an Klarinette und Saxophonen nur noch der Takt
  weiter; an Oboe und Fagott endet der Lauf dort.
- **Bend:** Er läuft über die vorhandene Linie *pitch*. Die Zuordnung der Bends an der Note gehört zu 37-8e.
- **Triller:** Eine Eigenschaft der Note mit Abstand (1 bis 4 Halbtöne), Tempo (0,5 bis 12 je Sekunde, einmal hin und zurück) und Beginn. Er endet immer auf der Note selbst. An Klarinette und Tenor
  bleibt die Lippe dabei wie an der Note.
- **Schritte bis zum Ganzton**, auch im *Legato*: Finger und Lippe brauchen 20 ms, an Sopran, Alt und Oboe mit 1,5-facher Dämpfung der Lippe, sonst ohne zusätzliche. Sprünge bleiben wie in 37-8a.

Die neuen Werte stehen in der Gruppe *Bound notes*. Sie gehen nicht in den Abdruck der Stimmung ein.

## 2. Belege

- Klarinette: Chen, Smith und Wolfe (JASA 126, 2009). Gleitende Finger auf Tonlöchern ziehen die Tonhöhe stetig, „over the range G3 (175 Hz) to G4 (349 Hz) and from D5 (523 Hz) upwards“ (notiert).
  Im Glissando liegt der Ton höchstens etwa einen Halbton neben dem Griff. **Zwischen G4 und D5 gleitet das Modell ebenfalls; das ist angenommen.**
- Die Lippe allein reicht nicht. Am Kern zieht sie im mf höchstens 20 bis 120 Cent abwärts, aufwärts meist unter 50. Spieler kommen mit dem Vokaltrakt weiter (dieselbe Arbeit: bis 400 Cent abwärts
  an C6), und den hat das Modell nicht. Deshalb geht der Bend über den Takt.
- Zeit je Halbton, Tiefe und Länge von *Fall* und *Doit* sowie das Gleiten der Saxophone sind angenommen.

## 3. Grenzen je Lage

Jede zweite Taste, pp, mf und ff, ohne Zufall. *Ziel:* Die Zielnote (beim Triller die Note selbst am Ende) klingt auf 60 Cent, an Oboe und Fagott beim Slide auf 110 Cent. *Weg:* In mindestens 80 %
der Messfenster unterwegs liegt die Tonhöhe so nah am Ziel; beim Triller zählen nur die Fenster nach dem Wechsel.

| | *Slide* 3, 7, 12 Halbtöne: Ziel | Weg | Triller, Halb- und Ganzton, 4, 6, 8 je s: Ziel | Weg |
|---|---|---|---|---|
| Klarinette | 234 von 234 | 206 | 287 von 288 | 275 |
| Sopran | 222 von 222 | 222 | 277 von 279 | 273 |
| Alt | 222 von 222 | 219 | 273 von 279 | 263 |
| Tenor | 214 von 222 | 203 | 265 von 279 | 261 |
| Oboe | 180 von 180 | 180 | 234 von 234 | 232 |
| Fagott | 198 von 222 | 200 | 251 von 279 | 200 |
| **zusammen** | **1270 von 1302 (97,5 %)** | **1230 (94,5 %)** | **1587 von 1638 (96,9 %)** | **1504 (91,8 %)** |

Im Median liegt die Tonhöhe unterwegs 2 bis 18 Cent neben dem Ziel. Ein Bend von 400 Cent abwärts bis 400 aufwärts trifft an allen Tasten auf 1 Cent. Ausnahme ist F♯4 der Oboe im ff; dort steht auch der Ton ohne Bend zu Beginn noch nicht.

| Instrument | Wo es nicht trägt |
|---|---|
| Klarinette | Slides über den Wechsel der Register und in der oberen Lage im pp: Der Ton bricht unterwegs kurz ab und kommt dann richtig an. Ganztontriller ab D5 (klingend 74) im pp ab 6 je Sekunde |
| Sopran | A♭3 im ff, Triller ab 8 je Sekunde |
| Alt | D♭3 im ff in jedem Tempo, im pp ab 6 je Sekunde |
| Tenor | B♭2 bis D3: Der Ton springt beim Triller in die Oktave oder Duodezime. Slides von E3 bis B♭3 über eine Quinte oder Oktave abwärts, acht Fälle |
| Oboe | B♭3, Halbtontriller ab 8 je Sekunde |
| Fagott | Slides auf A2, F3 und B3 im ff und auf C♯3 im pp und mf springen in Oktave oder Duodezime. Triller unter G2 und mit C♯3 als oberer Note; dort ist die Messung selbst grob, denn ein halber Wechsel bei 8 je Sekunde dauert nur vier bis fünf Perioden |

Pegeleinbruch im Median beim Slide: Klarinette 7 bis 19 dB, Saxophone 5 bis 12, Oboe 3 bis 5, Fagott 3 bis 6. Beim Halbtontriller sind es 2 bis 5 dB, an der Klarinette 8, beim Ganztontriller 4 bis 12, an der
Klarinette 15.

**RO25 a hält:** Der Triller bleibt an fünf Instrumenten in 95 bis 100 % der Fälle im Register. Das Fagott liegt mit 90 % darunter, vor allem in der tiefsten Lage. Legato-Noten statt eines Trillers
(Option b) liefen durch denselben Griffwechsel und wären dort nicht sicherer.

## 4. Was ausprobiert wurde

- **Schritte bis zum Ganzton** mit 20 ms statt 2 ms und ohne vierfache Dämpfung: Der Einbruch beim Halbton sinkt an der Klarinette von 14 auf 6 dB, an den Saxophonen von 15 bis 17 auf 3 bis 5. Ab drei
  Halbtönen springen damit mehr Töne ins falsche Register, deshalb endet die Regel beim Ganzton.
- **Zeit je Halbton im Slide:** Bei 30, 50, 80 und 120 ms folgt die Tonhöhe am Fagott in 46, 76, 103 und 108 von 114 Fällen, am Tenor in 61, 88, 102 und 111. Gewählt sind 80 ms.
- **Finger im Slide:** Sie sind während 60 % der Zeit in Bewegung; 80 % klingt fast gleich und kostet mehr. Schnelle Finger (10 bis 20 %, bei 50 ms je Halbton) reißen den Ton am Tenor und Fagott um
  17 bis 29 dB ein.
- **Mehr Dämpfung** hilft Slide und Triller am Fagott nicht.

## 5. Rechenzeit

Zwei Rohre am selben Blatt kosten fast das Doppelte, und im Slide sind sie die meiste Zeit beide da. Zuerst lag der Slide bei 5,8 % der Echtzeit, über der Grenze von 4,6 %. Drei Änderungen an der Faltung
halfen. Der Ton bleibt gleich bis auf die letzte Rundung: Die Prüfsummen in `werte/reed_pipe_core.txt` sind neu, die Pegel darin auf 0,001 dB dieselben.

- Kurze FFTs (bis 4096 Punkte) halten ihren Plan je Thread bereit, 0,5 statt 1,9 µs. Gegen pocketfft Bit für Bit gleich, an 183 Längen geprüft (`proben/2026-12-31_S326_fftgleich.cpp`).
- Das Produkt der Spektren rechnet mit AVX.
- Das Skalarprodukt läuft über 128 statt 127 Werte und braucht keinen Rest mehr.

An der teuersten Lage, in Prozent der Echtzeit, kleinster von 25 Läufen (Median in Klammern):

| | Einzelton | Wechsel alle 100 ms | *Slide* über eine Oktave |
|---|---|---|---|
| Klarinette | 3,06 (3,16) | 3,62 (3,74) | 4,40 (4,53) |
| Sopran | 3,07 (3,19) | 3,68 (3,80) | 4,44 (4,57) |
| Alt | 3,01 (3,37) | 3,55 (3,99) | 4,31 (4,83) |
| Tenor | 3,00 (3,09) | 3,54 (3,69) | 4,34 (4,52) |
| Oboe | 3,22 (3,34) | 3,80 (3,91) | 4,11 (4,24) |
| Fagott | 3,26 (3,34) | 3,77 (4,07) | 4,52 (4,71) |

Vor den Änderungen brauchte der Einzelton 4,1 bis 4,5 %. Der kleinste Lauf hält die Grenze überall, der Median des *Slide* liegt an Alt und Fagott darüber. **Beim Slide bleibt wenig Spielraum**, vor allem,
wenn dazu die Tonhöhe über die Linie *pitch* steigt.

## 6. Offen

- Vergleich mit gespielten Glissandi, Trillern und Falls; bisher nur gegen das Ziel gerechnet.
- Mit Zufall sind Slide und Triller nicht gemessen.
- Bends an der Note, Oberfläche und Dateifassung: 37-8e.
