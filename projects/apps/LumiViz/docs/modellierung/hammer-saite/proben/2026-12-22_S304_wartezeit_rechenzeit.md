# Wartezeit der Chopin-Loops und Rechenzeit der Hammer-Saite (31h)

> **Datum:** 2026-12-22 (S304, Claude, Opus 5.6)  
> **Auftrag:** Stufe 31h, Abschluss: Kipppunkte von UF16 a und MS1-2 a, Grenze P6 a (`docs/audio/Spielweisen_Konzept.md` §4.1)  
> **Messfälle:** `test_LoopStart.cpp` (`LUMIVIZ_START_MESSUNG`), `*31b-3 Rechenzeit*`, Release-clang  
> **Status:** gemessen; Wartezeit behoben mit MS1-4 a (Fenster höchstens 4 s, 1 s Überblendung)

## Wartezeit beim ersten Abspielen

15 Threads wie die App, leerer Tonspeicher, 48 kHz, je Loop ein Lauf. „Start“ nach der Regel LS2 a, danach hielt kein Loop an.

| Loop | Start nach | alles fertig nach | erstes Fenster: Rechnung / Klang | Punkte im Sustain-Pedal |
|---|---|---|---|---|
| `nocturne_demo` | 1,2 s | 22,1 s | nicht unter den fünf teuersten | 118 |
| `nocturne_cis_moll_demo` | 3,1 s | 35,4 s | 2,1 / 20,9 s | 10 |
| `ballade_op23_demo` | 6,1 s | 24,3 s | 4,9 / 34,8 s | 445, der erste in Schritt 124 |
| `etude_op10_4_demo` | **34,8 s** | 34,8 s | 29,2 / 114,1 s | 2, der erste in Schritt 1252 |

- **Ursache:** Den Start hält in allen vier Loops das erste Fenster des Mitschwingens auf; der erste Ton ist nach 0,3–0,4 s
  da. Ein Fenster reicht bis zum nächsten Treten des Sustain-Pedals (MS1 a). Fehlt das Pedal am Anfang, wird es lang: an der
  Étude reicht das erste über fast das ganze Stück, sein Klang ist 114 s lang.
- **Folge:** MS1-2 a („der Spieler wartet auf das erste Fenster“) ging von rund 1 s aus, gemessen an der Nocturne Op. 9 Nr. 2.
  An den anderen drei gilt das nicht. Die Kipppunkte von MS1 a, MS1-2 a und UF16 a nennen die störende Wartezeit.
- **Fehler in der App, behoben (S304):** `Tonauftrag::schaetze` gab einem laufenden Klang, der länger rechnet als der Mittelwert
  seiner Art, den Rest 0 — und 0 heißt „fertig“. Ein Fenster meldet keinen Anteil. Die Étude begann deshalb schon nach 8,4 s ohne
  ihr Mitschwingen und hielt auch nicht an. Jetzt zählt noch einmal das Verstrichene dazu; Fall „Loop Vorab LS1-1 a“.
- **Berichtigt am Messfall:** Er gab die Folge in Sekunden, seit 31e-2 zählt sie in Frames. Dadurch kamen alle Fenster zuletzt
  an die Reihe, und die Nocturne startete scheinbar erst nach 9,6 s. Die App übergab immer Frames.
- **Grenze der Messung:** Zeitweise liefen fremde Rechenläufe auf demselben Rechner. Die Sekunden können in Ruhe kleiner sein;
  dass die Étude auf ein Fenster von 114 s Klang wartet, hängt daran nicht.

## Rechenzeit (P6 a: im Bass höchstens 4,6 % der Echtzeit) — gehalten

Zehn Läufe hintereinander auf CCD2, ohne eigene Läufe daneben. Prozent der Echtzeit, kleinster und größter Wert:

| Taste, gehalten | zehn Läufe |
|---|---|
| 21, 500 ms | 2,90 … 2,99 |
| 21, 4000 ms | 2,83 … 3,00 |
| 40, 500 ms | 4,17 … 4,39 |
| 40, 4000 ms, Stufe −20 | 4,03 … 4,24 |

Acht frühere Läufe am selben Tag streuten zwischen 3 und 12 % und zählen nicht: derselbe Code, der Rechner war belegt.

## Probe: Fenster mit Höchstlänge

Eine zusätzliche Grenze ohne Pedaltritt teilt ein langes Fenster in gleich lange Stücke, in dieser Probe mit hartem Schnitt. Die
Rechnung ist linear, die Summe bleibt dieselbe bis auf das Ende je Fenster bei −80 dB (MS1-1 a). Messfall `LUMIVIZ_MIT_KURZ`,
Kräfte im Speicher, 12 Threads; „Klang“ ist der Unterschied gegen die Fenster ohne Grenze, bezogen auf das Mitschwingen.

| Loop | höchstens | Fenster | Rechnung | längstes | Speicher | Klang |
|---|---|---|---|---|---|---|
| Étude | ohne | 2 | 33,1 s | 31,3 s | 48 MB | – |
| | 16 s | 8 | 25,5 s | 4,1 s | 63 MB | −97 dB |
| | 8 s | 16 | 30,0 s | 2,3 s | 81 MB | −85 dB |
| | 4 s | 30 | 37,0 s | 1,8 s | 119 MB | −83 dB |
| | 2 s | 59 | 55,7 s | 1,3 s | 200 MB | −84 dB |
| Ballade | ohne | 120 | 111,1 s | 11,7 s | 338 MB | – |
| | 8 s | 132 | 111,7 s | 2,1 s | 362 MB | −111 dB |
| | 4 s | 148 | 122,0 s | 1,4 s | 398 MB | −92 dB |
| | 2 s | 191 | 140,3 s | 1,4 s | 499 MB | −91 dB |
| Nocturne cis-Moll | ohne | 6 | 41,1 s | 26,8 s | 101 MB | – |
| | 8 s | 35 | 41,6 s | 1,6 s | 164 MB | −90 dB |
| | 4 s | 64 | 50,3 s | 1,2 s | 235 MB | −90 dB |
| | 2 s | 124 | 77,0 s | 1,2 s | 393 MB | −87 dB |

Wartezeit bis zum ersten Ton und bis alles fertig ist (15 Threads, leerer Tonspeicher, je ein Lauf):

| Loop | ohne Grenze | höchstens 8 s | höchstens 4 s | höchstens 2 s |
|---|---|---|---|---|
| Étude Op. 10 Nr. 4 | 30,7 / 30,7 s | 3,1 / 7,6 s | 2,0 / 8,0 s | 1,3 / 9,2 s |
| Ballade Nr. 1 | 5,5 / 21,4 s | 1,8 / 22,0 s | 1,2 / 22,4 s | 1,1 / 26,2 s |
| Nocturne Op. 9 Nr. 2 | 1,2 / 21,7 s | – | 1,0 / 14,1 s | – |
| Nocturne cis-Moll | 3,1 / 32,9 s | – | 1,2 / 9,8 s | – |
| Prélude Nr. 4 | 12,1 / 12,1 s | – | 1,0 / 5,8 s | – |
| Prélude Nr. 15 | 1,7 / 15,8 s | – | 1,5 / 16,1 s | – |
| Guilmant | 7,7 / 28,3 s | – | 1,3 / 28,1 s | – |
| Kühreihen | 62,9 / 62,9 s | – | 18,8 / 37,9 s | – |

Mit den Tönen allein (MS1-2 b) wäre die Étude nach 0,5 s bereit, ihr Mitschwingen käme aber erst nach 30,7 s dazu.

**Kühreihen, eigener Befund:** Dort hält mit kurzen Fenstern nicht mehr das Klavier den Start auf (sein erstes Fenster ist nach
3,1 s da), sondern das Alphorn: Sein erster Ton ist erst nach 17,6 s fertig. Behoben, siehe „Das Alphorn“ am Ende.

## Überblendung an den Teilungen (Vorschlag Patrik)

Zwei Nachbarn überlappen; ihre Kräfte tragen Gewichte, die zusammen 1 ergeben. Höchstens 4 s je Fenster. „Naht“ ist der größte
Unterschied in ±50 ms um eine Teilung gegen die Spitze des Mitschwingens dort, der schlechteste Fall je Stück:

| Loop | Überblendung | Rechnung | Speicher | Klang im Ganzen | Naht |
|---|---|---|---|---|---|
| Étude | keine | 37,1 / 39,4 s | 119 MB | −83 dB | −46 dB |
| | 0,5 s | 39,9 s | 122 MB | −85 dB | −56 dB |
| | 1 s | 41,9 s | 125 MB | −86 dB | −57 dB |
| Nocturne cis-Moll | keine | 48,9 / 49,9 s | 235 MB | −90 dB | −41 dB |
| | 0,5 s | 51,7 s | 241 MB | −87 dB | −44 dB |
| | 1 s | 55,3 s | 248 MB | −85 dB | −52 dB |

Vermutung zur Ursache, nicht geprüft: Mit hartem Schnitt beginnt ein Fenster mit einem Sprung, und das Umsetzen von 6 kHz auf die
Rate der Ausgabe schneidet dessen Vorschwinger ab.

## Fertiger Bau (MS1-4 a: 4 s, 1 s Überblendung)

| Loop | Start nach, vorher | Start nach | alles fertig, vorher | alles fertig |
|---|---|---|---|---|
| Étude Op. 10 Nr. 4 | 30,7 s | 2,9 s | 30,7 s | 10,5 s |
| Ballade Nr. 1 | 5,5 s | 1,7 s | 21,4 s | 28,0 s |
| Nocturne Op. 9 Nr. 2 | 1,2 s | 1,3 s | 21,7 s | 17,4 s |
| Nocturne cis-Moll | 3,1 s | 1,5 s | 32,9 s | 12,5 s |
| Prélude Nr. 4 | 12,1 s | 1,4 s | 12,1 s | 7,2 s |
| Prélude Nr. 15 | 1,7 s | 1,8 s | 15,8 s | 18,4 s |
| Guilmant | 7,7 s | 1,5 s | 28,3 s | 30,2 s |
| Kühreihen | 62,9 s | 21,5 s | 62,9 s | 41,3 s |

Je ein Lauf; der Rechner war beim letzten Lauf insgesamt langsamer als bei der Probe (Ballade 28,0 statt 22,4 s), die Spalten
sind deshalb nur grob vergleichbar. Die festgehaltenen Klangwerte aller mitgelieferten Loops mit Flügel halten unverändert.

## Das Alphorn: die Vorbereitung lief 15-mal nebeneinander (behoben)

`tonkernFuer` merkt den Kern eines Instruments, baute ihn aber ohne die anderen Threads zu benachrichtigen: Beginnen 15 Threads
zugleich mit Tönen desselben Instruments, bereitete jeder die ganze Bohrung selbst vor, jeder wieder auf mehreren Threads. An
Instrumenten mit kurzer Vorbereitung fällt das nicht auf, am Alphorn (Pole der gestreckten Bohrung, LR24 a) schon. Messfall
`LUMIVIZ_ALPHORN_START`, je drei Läufe:

| | ein Thread | 15 Threads zugleich |
|---|---|---|
| vorher | 2,6 … 2,7 s | 16,3 … 16,8 s |
| jetzt | 2,4 … 2,5 s | 2,4 … 2,5 s |

Der erste Ton selbst (Taste 66, 395 ms) rechnet 0,012 s. Neu `loop/Einmal.hpp`: der erste Thread rechnet, die anderen warten auf
sein Ergebnis; benutzt vom Kern (`tonkernFuer`), vom Modell des Mitschwingens (`mitschwingModellFuer`) und vom Resonanzboden
(`bodenVon`), die alle dasselbe Muster trugen. Am Klang ändert sich nichts.

| Loop | Start nach, vorher | Start nach | alles fertig, vorher | alles fertig |
|---|---|---|---|---|
| Kühreihen | 21,5 s | 2,7 s | 41,3 s | 21,0 s |

Je ein Lauf. Im selben Durchgang: Étude 1,8 / 7,8 s, Arban 1,9 / 14,3 s, Guilmant 1,3 / 26,6 s.
