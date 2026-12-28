# Körper der Violine (36-5): Modalfit an CNSM und Abstrahlung

> **Datum:** 2026-12-27 (Session 315, Opus 5.6)  
> **Stand:** drei Körper gebaut (`violin_stoppani`, `violin_levaggi`, `violin_klimke`); BO11 a und BO12 a entschieden; BO12-1 a ist seit S317 durch BO12-2 a ersetzt
> ([Bericht](2026-12-28_S317_abstrahlung_cello.md) §7), die Körper sind neu gerechnet  
> **Zahlen:** [Moden](proben/2026-12-27_S315_cnsm_moden.json), Proben `proben/2026-12-27_S315_*.py`

## 1 Was CNSM enthält

Zenodo 18696786 (CC BY 4.0), 21 Messungen der Stegadmittanz an drei Violinen (`Klimke`, `Levaggi`, `Stoppani`), je zwei Reihen (`Phase 1`,
`Phase 2`). Die Daten liegen nur im Archiv und wurden von dort gelesen, die Prüfsummen der 22 Dateien stimmen.

- **Die Messkette hat eine Laufzeit von 1,22 ms.** In den Rohdaten ist Re Y zwischen 400 Hz und 10 kHz an 41 bis 65 % der Stellen negativ.
  Mit dieser Laufzeit herausgerechnet ist Re Y von 180 Hz bis 6 kHz an jeder Stelle positiv, an allen sechs Reihen. Die Gegenprobe mit
  einer erfundenen Transfermobilität bleibt an 42 % der Stellen negativ. Die Messung verhält sich also wie an einem Antriebspunkt.
- **Einheit:** H = Geschwindigkeit / Kraft. Dass es m/s je N sind, sagt der Datensatz nicht; die Höhe (B1+ bei −14 bis −18 dB) spricht dafür.
- **Nicht enthalten:** Schalldruck zur Kraft, Ort und Richtung von Schlag und Aufnahme, ein zweiter Stegpunkt. Unter 180 Hz streuen die
  Messungen stark (Aufhängung).

## 2 Modalfit

Pole mit Residuum als Quadrat (von selbst passiv), Laufzeit frei, 180 Hz bis 6 kHz. Die Gegenprobe an einem erfundenen Körper mit Rauschen
trifft unter 1,1 kHz alle Frequenzen auf 0,3 Hz und die Formwerte auf 4 %; sie setzt zwei schwache Moden dazu, die es nicht gibt.

| Reihe | Messungen | Moden | Fit gegen Mittel, je Band | Messungen gegen Mittel, je Band |
|---|---|---|---|---|
| Klimke 1 | 4 | 89 | 0,27–0,70 dB | 0,60–1,31 dB |
| Klimke 2 | 5 | 73 | 0,34–0,64 dB | 0,57–1,47 dB |
| Levaggi 1 | 4 | 85 | 0,30–0,92 dB | 0,75–1,15 dB |
| Levaggi 2 | 2 | 86 | 0,40–0,75 dB | 0,22–0,59 dB |
| Stoppani 1 | 4 | 83 | 0,31–1,05 dB | 0,52–0,97 dB |
| Stoppani 2 | 2 | 97 | 0,40–0,80 dB | 0,29–0,96 dB |

Hauptmoden: A0 265 bis 276 Hz, B1− 428 bis 456 Hz, B1+ 526 bis 545 Hz (Güte 22 bis 25). Einzelne eng benachbarte Moden können einen
Gipfel des Mittels nachbilden, der zwischen den Messungen wandert; sie sind keine Aussage über das Instrument.

## 3 Abstrahlung

Quelle: Bissinger 2008 (JASA 124(3), S. 1766), Fig. 2: Schalldruck je Kraft im Mittel über 17 Violinen, 266 Punkte in 1,2 m, schalltot,
Schlag an der G-Ecke des Stegs parallel zur Decke, Bänder von 250 Hz bis 4 kHz.

- **Die Achse von Fig. 2 ist in sich widersprüchlich:** Die Beschriftung „0.2“ liegt nach den Teilstrichen bei rund 0,11. Unter 0,5 Pa/N
  unterscheiden sich die Lesarten um bis zu 4 dB.
- **Die Energie spricht für die Beschriftung:** Mit ihr strahlt der Körper zwischen 300 Hz und 1,5 kHz 9 bis 20 % der zugeführten Leistung ab, mit den
  Teilstrichen 4 bis 13 %. Bissinger nennt in Fig. 4 dort 17 bis 40 %. Beide Lesarten liegen im Mittel darunter.
- **Über 4 kHz** nennt Bissinger nichts; in dieser Schätzung ist der letzte Wert fortgesetzt. §6 widerlegt das.
- An einzelnen Frequenzen erreicht die abgestrahlte Leistung im Mittel der Ziehungen bis 1,24-mal die zugeführte (Stoppani 1). Beim Bau
  braucht es dort eine Grenze.

## 4 Lautheit über den Umfang, geschätzt

Sägezahn gleicher Stegkraft an den Tasten 55 bis 100, K-gewichtet, 16 Hörorte, sechs Ziehungen, Lesart nach der Beschriftung. Ohne Rückwirkung auf die Saite und ohne
Bogenführung. Schwelle BO2 a für mf und ff: 15 / 12 / 3 LU.

| Reihe | Spanne (schlechteste Ziehung) | größter Sprung (schlechteste) | mittlerer Sprung |
|---|---|---|---|
| Klimke 1 | 14,2 (14,7) | 8,2 (8,5) | 1,7 |
| Klimke 2 | 14,5 (16,4) | 8,3 (9,1) | 1,9 |
| Levaggi 1 | 13,6 (14,3) | 10,0 (12,3) | 1,8 |
| Levaggi 2 | 13,0 (14,2) | 9,8 (11,8) | 1,6 |
| Stoppani 1 | 12,9 (13,3) | 6,9 (7,6) | 1,5 |
| Stoppani 2 | 12,3 (13,0) | 5,7 (5,9) | 1,3 |

Alle steigen um rund 2 LU je Oktave; die Aufnahmen liegen für Violine, Viola und Cello zwischen −2,6 und +0,9 (36-2 §3).

## 5 Entscheide

- **BO11 a (Patrik, S315):** Der Körper der Violine ist *Stoppani*, Reihe 2. *Levaggi* und *Klimke* werden mit demselben Skript als weitere
  Körper gebaut, für das Ensemble in 36-9. Verworfen: Levaggi 2 als Violine, nur Stoppani. Kippt auf Levaggi, wenn Stoppani mit Bogen und
  Saite die Schwelle nicht hält.
- **BO12 a (Patrik, S315):** Der Betrag der Abstrahlung folgt je Band Bissinger 2008 Fig. 2, gelesen nach der Beschriftung, die Phase wird
  gezogen. Kein Punkt strahlt mehr Leistung ab, als hineingeht. Über 4 kHz gilt der letzte Wert weiter, geprüft an den schalltoten Aufnahmen
  von TU-Note (dieser Satz ist durch BO12-1 a ersetzt). Kippt auf die Lesart nach den Teilstrichen, wenn die tiefen Töne gegen TU-Note um mehrere dB zu laut werden.
- **BO12-1 a (Patrik, S315, nach der Prüfung in §6; ersetzt durch BO12-2 a, S317):** Über 4 kHz fällt der letzte Wert so, wie es die schalltoten Aufnahmen von TU-Note im ff
  zeigen: um 6,3 / 8,5 / 11,1 / 14,8 / 16,7 dB bei 4–5, 5–6, 6–8, 8–10 und ab 10 kHz. Verworfen: der letzte Wert nur mit Energiegrenze; ein
  fester Anteil der Leistung wie bei 3 bis 4 kHz (hängt am Leitwert, der ab 8 kHz nicht trägt). Kippt, wenn die Violine mit Bogen und Saite
  über 4 kHz um mehr als etwa 3 dB dunkler ist als TU-Note: dann ist die runde Ecke der Saite doppelt gezählt, und der Abfall wird um diesen
  Anteil verkleinert.

## 6 Prüfung an TU-Note: über 4 kHz fällt die Abstrahlung

Probe `proben/2026-12-27_S315_abstrahlung_tunote.py`: Pegel jedes Teiltons plus 20 lg n, 84 Töne je Stärke, Mikrofon BuK, zerlegt in eine Zahl
je Ton und einen Wert je Band. dB gegen 1 bis 3 kHz:

| Band ab, Hz | 300 | 500 | 750 | 1000 | 1500 | 2000 | 2500 | 3000 | 4000 | 5000 | 6000 | 8000 | 10000 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Bissinger | −5,4 | −5,6 | −2,6 | −2,5 | −1,0 | 2,4 | 1,1 | −0,6 | | | | | |
| TU-Note ff | 0,4 | −1,9 | −0,2 | 0,4 | −4,9 | −0,2 | 4,7 | 1,9 | −4,4 | −6,6 | −9,2 | −12,9 | −14,8 |
| TU-Note mf | 2,0 | −2,1 | 0,9 | 1,3 | −4,8 | −0,8 | 4,4 | 1,1 | −5,9 | −8,2 | −10,6 | −15,2 | −17,2 |

- **Der letzte Wert gilt über 4 kHz nicht weiter.** Gegen 3 bis 4 kHz fällt der Verlauf im ff um 6,3 / 8,5 / 11,1 / 14,8 / 16,7 dB (4–5, 5–6,
  6–8, 8–10, ab 10 kHz). Mit dem fortgesetzten Wert strahlten die Körper über 6 kHz drei- bis sechsmal so viel Leistung ab, wie hineingeht.
- **Was die Messung nicht trennt:** Die runde Ecke der Saite nimmt oben ebenfalls etwas weg, der Abfall ist also höchstens so groß wie
  gemessen. Im mf fällt er um 1 bis 2 dB mehr als im ff, deshalb gilt das ff. Es ist eine andere Violine.
- **Der Kipppunkt von BO12 a greift nicht:** Die tiefen Töne (300 bis 750 Hz) sind im Modell gegen TU-Note 4 bis 6 dB leiser, nicht lauter.
  Das erklärt den Anstieg der Lautheit über den Umfang in §4 mit.
- **Der Leitwert trägt nur bis 8 kHz**, darüber wird Re Y negativ. Er hängt dort stark an der Laufzeit: 3 µs machen am Levaggi 4 mS aus.

## 7 Die gebauten Körper

`asset/loop/instrument_bodies/make_violin.py`, rund 1 min. Bis 6 kHz gefittete Moden, 6 bis 10 kHz gezogene (als Moden geschrieben, weil die
Abstrahlung dort fällt), darüber der statistische Teil. Neu gegenüber der Probe: die Bänder über 4 kHz nach §6 und eine stumme Mode bei
40 Hz (Güte 2) für die Bewegung der ganzen Violine.

| Körper | gefittete / gezogene Moden | Fehler am Steg je Band | größter Anteil abgestrahlter Leistung | Spanne / größter / mittlerer Sprung, LU |
|---|---|---|---|---|
| `violin_stoppani` | 93 / 48 | 0,41–1,08 dB | 0,62 | 13,4 / 5,5 / 1,4 |
| `violin_levaggi` | 90 / 34 | 0,37–0,78 dB | 0,93 | 13,2 / 8,3 / 1,7 |
| `violin_klimke` | 75 / 33 | 0,30–0,98 dB | 0,75 | 14,2 / 8,1 / 2,1 |

Die Lautheit ist weiter eine Schätzung wie in §4 (Mittel über alle Richtungen, eine Ziehung). Annahmen: vier Stegpunkte mit demselben Wert,
weil nur ein Punkt gemessen ist; die gemessene Richtung ist die des Bogens; welche Mode innerhalb eines Bandes wie stark abstrahlt, ist nicht
gemessen. Bis 1 kHz liegt der abgestrahlte Anteil bei 11 bis 32 %.
