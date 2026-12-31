# Klasse 8, Rohrblatt: Spielweisen in der App (37-8e)

> **Sitzung:** S326 (2026-12-31), Opus 5.6; fünfter Schritt der Schnittfolge 37-8 (RO23 a, [Konzept §6b](../../audio/Instrumente_IC_Konzept.md)).  
> **Stand:** gebaut nach der gebilligten Skizze (RO24 a, RO25 a). *Spread* bleibt an den Rohrblättern aus (§5, RO27 a).  
> **Code:** `loop/Articulation`, `loop/Loop`, `loop/PedalPlan`, `loop/Instrument`, `loop/InstrumentEditor`; `CoreInfo::reedArticulation`, `CoreType::reedAirLawsFrom` (`InstrumentCore` 0.37.0,
> `InstrumentModels` 0.93.0); Tests `*37-8e*`.

## 1. An der Note und in der Datei

`.lvloop` **Fassung 28**. Die Note trägt vier neue Spielweisen als Bits: *Staccato* 131072, *Slap* 262144, *Flutter tongue* 524288, *Subtone* 1048576. *Legato*, *Slide*, *Soft tongue*, *Fall*, *Doit*
und *Growl* sind dieselben Bits wie am Blech. Der Triller steht als elfter Wert in der Notenzeile, nur wenn er gesetzt ist: `[Halbtöne, Mal je Sekunde, Sekunden davor]`. Grenzen: 1 bis 4 Halbtöne,
0,5 bis 12 je Sekunde, Beginn bis 10 s; das Tempo steht auf Hundertstel, der Beginn auf ganze Millisekunden, damit der Tonname genau das trägt, was gerechnet wird.

Im Tonnamen steht `:c` mit den Buchstaben `k`, `s`, `f`, `u` und `:j<Halbtöne>/<Tempo>/<ms>`, an einer gebundenen Note hinter `g` die Buchstaben `f`, `u` und `t<…>`. Ein Ton ohne diese Spielweisen
heißt wie bisher.

## 2. Planung

- Gebundene Noten klingen als ein Ton, wie am Blech. Eine Note mit *Slap* setzt immer neu an, und nach einer Staccato-Note beginnt die nächste neu: Die Zunge hat den Ton beendet.
- *Staccato* gehört zur letzten Note einer Kette, *Slap* zur ersten; Flatterzunge, Growl, Subtone und Triller gelten je Note.
- Ein Triller, dessen obere Taste das Instrument nicht spielt, entfällt.
- An einem Instrument ohne Rohrblatt bleiben die neuen Angaben stehen und wirken nicht.

Der Ton der App gleicht dem Kern Wert für Wert, geprüft an einer Kette aus vier Noten mit allen Spielweisen, gerechnet aus dem Tonnamen.

## 3. Luftverbrauch

*Staccato* verbraucht nur Luft, bis die Zunge das Blatt schließt (halbe notierte Länge, höchstens 0,2 s). *Subtone* folgt dem Flussgesetz bei seinem Anteil der Stärke, mal kleinerer Öffnung und
Wurzel des höheren Drucks. Gegen die in 37-8d am Kern gemessenen Flüsse, alle 188 Tasten bei mf und ff:

| Instrument | gemessen gegen das Gesetz ohne den Faktor des Spalts | Streuung je Taste (90 %) |
|---|---|---|
| Klarinette | 0,91 | 4 % |
| Sopransaxophon | 0,87 | 5 % |
| Altsaxophon | 0,86 | 6 % |
| Tenorsaxophon | 0,89 | 7 % |
| Oboe | 0,93 | 6 % |
| Fagott | 0,90 | 6 % |

Der Faktor des Spalts ist 0,92 (Oboe 0,90), trifft also auf 1 bis 7 % (`proben/2026-12-31_S326_luftfluss_subtone.py`). Ein fester Anteil am Fluss der einfachen Note läge an jeder zehnten Taste um 44 bis 96 % daneben, weil er sich mit der Stärke
ändert (mf 0,57 bis 0,63, ff 0,36 bis 0,43; Klarinette 0,86 und 1,14).

## 4. Editor

Rechtsklick auf eine Note: *Bind to the previous note* wie am Blech, dann *Tongue and sound*, dann *Trill* mit *Edit trill...* (Tempo und Beginn), dann *Fall*, *Doit*, *Growl*. Kürzel in der Note: ST, SL, •,
Slp, Fl, Sub, „tr ½“, „tr 1“, Gr, ↘, ↗. Was nicht wirkt, trägt das rote „!“, der Tooltip sagt den Grund; das gilt auch für den Triller ohne obere Taste. Wechselt der Triller zwischen Halb- und Ganzton,
bleiben Tempo und Beginn. Der Hinweis zur Linie *lip* heißt am Rohrblatt „loose −1 · as tuned 0 · firm +1“. Das Menü des Blechs ist unverändert.

Nicht dabei, weil die Skizze es nicht enthält: ein eigenes Menü *Bend* (der Bend läuft über die Spur *Pitch*) und *Play as* im Creator. Größere Triller als ein Ganzton kennt die Datei, das Menü nicht.

## 5. *Spread* fehlt an den Rohrblättern (RO27 a)

✅ **RO27 a** (Patrik S326): *Spread* bleibt aus, bis eine gemessene Streuung vorliegt.

*Spread* gibt am Blech jedem Vorkommen einer Note einen festen kleinen Versatz auf der Lippe, nach der Streuung von Trompetern (Bertsch 1998). An den Rohrblättern ist der Schalter ausgeblendet:

- Für Rohrblattspieler liegt keine Zahl vor. Die Berichte rb01 bis rb22 nennen keine, zwei Websuchen (S326, je eine Anfrage) auch nicht; das ist kein Beleg, dass es keine gibt.
- Die Linie *lip* kann den Versatz nicht tragen: Ganz fest und ganz locker ändern die Tonhöhe im Median um +3 und −4 Cent ([Kern](2026-12-30_S326_kern_reedpipe.md) §2). Er müsste über *pitch* gehen.

Jedes Vorkommen klingt trotzdem anders: Schwankung und Atemgeräusch laufen je Vorkommen mit eigener Saat (37-7e).
