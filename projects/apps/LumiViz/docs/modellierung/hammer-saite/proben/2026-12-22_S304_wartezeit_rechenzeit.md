# Wartezeit der Chopin-Loops und Rechenzeit der Hammer-Saite (31h)

> **Datum:** 2026-12-22 (S304, Claude, Opus 5.6)  
> **Auftrag:** Stufe 31h, Abschluss: Kipppunkte von UF16 a und MS1-2 a, Grenze P6 a (`docs/audio/Spielweisen_Konzept.md` §4.1)  
> **Messfälle:** `test_LoopStart.cpp` (`LUMIVIZ_START_MESSUNG`), `*31b-3 Rechenzeit*`, Release-clang  
> **Status:** gemessen; was aus der Wartezeit folgt, ist offen (Entscheid Patrik)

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
