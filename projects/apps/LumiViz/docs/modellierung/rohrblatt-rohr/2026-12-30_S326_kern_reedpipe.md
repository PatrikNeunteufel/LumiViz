# Klasse 8, Rohrblatt: der Kern `reedPipe` (37-7d)

> **Sitzung:** S326 (2026-12-30), Opus 5.6; vierter Schritt des [Teilplans des Kerns](2026-12-30_S326_teilplan_kern.md).  
> **Stand:** erledigt; der Kern ist ungestimmt, bis 37-7f die Kurven je Taste sucht.  
> **Code:** `woodwind/ReedPipe`, `woodwind/ReedPipeCore`, eingetragen in `Cores.cpp`; Tests `*37-7d*`.  
> **Proben:** lokal unter `.claude/handover/s326/pipe/` (`core`, `core.py`, `lip.py`, `zeit`).

## Ergebnis

| Prüfung | Ergebnis |
|---|---|
| Fabrik nimmt den Kern an, Werte hin und zurück gleich | ja, alle sechs Vorlagen |
| Töne im Register, gewöhnlicher Ansatz | 920 von 940 |
| Töne im Register, weicher Ansatz (RO21 a) | 909 von 940, wie in 37-7c |
| *pitch* | +200 Cent trifft auf 0,1 Cent; bei −1200 Cent weichen 5 % der Töne um mehr als 3 Cent ab |
| *expression*, *breath*, Stufe | eine gemeinsame Stärke nach RO14 a |
| *lip* | fester: dunkler und leiser; lockerer: heller und lauter (§2) |
| Rechenzeit, Ton von 2 s auf einem Kern | 1,6 bis 2,0 % der Echtzeit, mit geteiltem Rohr 3,9 bis 4,3 % (Grenze 4,6 %) |

Gemessen mit den Lippen aus 37-5 und 37-6 als Startkurven. Sie sind nicht gestimmt: Die Töne liegen im Median 8 bis 24 Cent zu tief. Das richtet der Stimmer (37-7f).

## 1. Was der Kern rechnet

- **Tafel:** Griffe, Bohrung, Tonlöcher, Kanal des Rohrblatts, Blatt, Blasen; jeder Wert mit Quelle oder als „angenommen“ gekennzeichnet. Vorlagen `clarinet`,
  `soprano_saxophone`, `alto_saxophone`, `tenor_saxophone`, `oboe`, `bassoon`.
- **Gestimmte Kurven je Taste:** Blasdruck, Schließdruck, Öffnung und Dämpfung im pp und ff, Resonanz, Stimmkorrektur im pp, mf und ff, Stärke je Stufe, Dynamikumfang,
  Ausklang. Ohne sie bleibt der Kern still.
- **Stärke (RO14 a):** Stufe, *expression* und *breath* ergeben zusammen eine Stärke, 40 · lg(*expression* · *breath*) dB auf der Stufe, höchstens ff. Unter pp sinkt nur
  noch der Pegel.
- **Tonhöhe:** *pitch*, *vibrato*, Stimmkorrektur und Stimmung der App ändern den Takt der Rechnung, nicht das Rohr. Das Register bleibt dadurch sicher; das Blatt wandert
  mit. Das ist eine Vereinfachung: Am Instrument biegt die Lippe den Ton.
- **Weicher Ansatz (RO21 a):** Schalter `softAttack`, Vorgabe aus.

**Abweichung vom Wortlaut von RO20 a:** Der Kern rechnet bei 96 kHz, setzt den Ton aber selbst auf die Rate der Ausgabe um. `CoreInfo::fixedRate` beachtet die App nur bei
Kernen, die den Körper am Steg rechnen. Entschieden war die Rate, und die gilt.

## 2. Die Linie *lip*

Die Lippe schließt oder öffnet das Blatt. Offen war, welche Größen dabei mitgehen. Gemessen an 564 Tönen (Stärke 0, 0,5 und 1; ohne Lippe 548 im Register), beide Enden der Linie bei Faktor 0,87:

| Was sich ändert | im Register, fester / lockerer | Schwerpunkt der Teiltöne | Pegel |
|---|---|---|---|
| **nur die Öffnung** | **542 / 542** | **×0,91 / ×1,10** | ∓1 dB |
| Öffnung und Schließdruck | 540 / 551 | ×0,96 / ×1,04 | ∓1,8 dB |
| Dämpfung | 517 / 503 | | |
| Resonanz | 533 / 540 | | |

„Nur die Öffnung“ wirkt am stärksten auf die Klangfarbe. Der Schließdruck bleibt, das Blatt wird mit kleinerer Öffnung also steifer. Bei der gewählten Reichweite 1,25 über alle
940 Töne:

| | fester (+1) | lockerer (−1) |
|---|---|---|
| im Register (ohne Lippe 920) | 892 | 901 |
| Schwerpunkt im Median | ×0,86 | ×1,16 |
| Pegel im Median | −1,7 dB | +1,6 dB |
| Tonhöhe im Median | +3 Cent | −4 Cent |
| Töne, deren Klangfarbe wie gemeint wandert | 98 % | 98 % |

An der Oboe und am Fagott ist die Wirkung etwa halb so groß wie an Klarinette und Saxophon.

## 3. Rechenzeit

Der erste Bau brauchte mit geteiltem Rohr bis 7,2 %. Rund 3 Prozentpunkte davon kostete das Umsetzen von 96 kHz auf die Ausgabe in zwei Schritten: erst die Tonhöhe, dann die
Rate. Jetzt liest ein einziges Filter den Klang gleich an den Stellen der Ausgabe, als Skalarprodukt mit AVX. Pegel und Register blieben dabei gleich.

Gemessen allein auf CCD2, zweimal, mit gleichmäßiger Taktprobe daneben (1,1 bis 1,2 ms). Laufende Linien kosten nichts dazu. Der Kipppunkt von RO20 a ist nicht erreicht; für
Schwankung und Atemgeräusch (37-7e) bleiben am Fagott 0,3 Prozentpunkte.

## 4. Offen

- **37-7e:** die Reserve der Rechenzeit ist klein; das Atemgeräusch darf im geteilten Rohr höchstens 0,3 Prozentpunkte kosten.
- **37-7f:** die 20 Töne außerhalb ihres Registers; dazu, ob die Tonhöhe beim weichen Ansatz hörbar gleitet (Kipppunkt von RO21 a). Das lässt sich erst messen, wenn pp und ff
  gestimmt sind.
- **37-8:** Der Hinweis zur Linie *lip* im Instrument-Editor (`InstrumentEditorLanes.cpp`) beschreibt nur das Blech.
- Die Fläche der Oboe, Fläche und Breite der Saxophone, Kontakt und Zeiten der Zunge sind angenommen und in der Tafel so gekennzeichnet.
