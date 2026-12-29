# Pizzicato, Spiccato, Tremolo und Col legno im Kern (36-8d)

> **Datum:** 2026-12-28 (Session 321, Opus 5.6)  
> **Stand:** gebaut und an allen Tasten gemessen; nicht gehört, in der App ab 36-8e  
> **Werte:** [2026-12-28_S321_spielweisen_werte.md](2026-12-28_S321_spielweisen_werte.md) (36-8a)  
> **Prüfung:** `test_InstrumentModelsBow.cpp`, Fälle `*36-8d*`; Probe `proben/2026-12-28_S321_pizz_pegel.py`

## 1 Was gebaut ist

Der Kern `bowedString` liest `ChainNote::bowStyle`. *Arco* rechnet Bit für Bit wie vorher.

| Spielweise | Rechnung | Stärke |
|---|---|---|
| Spiccato | ein Strich, Geschwindigkeit als Sinus, Kraft als Kosinus über einer Schwelle, die Geschwindigkeit eilt vor (Form nach Guettler & Askenfelt 1997) | je Taste im ff gestimmt; leiser sinkt die Kraft mit der Potenz 0,75 der Geschwindigkeit |
| Tremolo | der Bogen schwingt im Sinus mit 12,5 (Violine) oder 10 Strichen je Sekunde | Weg der Stärke wie *Arco*, Kraft doppelt, höchstens die größte Bogenkraft; **seit BO48 a (S323)** einfache Kraft und mittlere Geschwindigkeit wie *Arco* ([Bericht](2026-12-29_S323_tremolo_tonhoehe.md)) |
| Pizzicato | die Saite wird losgelassen; gerechnet ist die Gegenkraft aus der Ruhe | linear in dB |
| Col legno | die Stange als Masse mit Kontaktfeder, bis sie abprallt | linear in dB |

Spiccato, Pizzicato und Col legno nehmen ihre Stärke am Anfang der Note; eine spätere *Expression* ändert nur das Tremolo.

## 2 Spiccato

**Form (gesetzt):** Schwung 0,2 s, davon 0,6 an der Saite, 0,18 der klingenden Länge vom Steg. Verglichen sind rund zehn Fassungen an jeder zwölften Taste. Näher am Steg
gelingt weniger: Bei 0,08 liegt der Anteil der Perioden mit einer Gleitphase im Median bei 0,05 bis 0,33, bei 0,18 bei 0,43 bis 0,79. 0,18 liegt nahe am *Tasto* des Cellos (0,19); eine Messung
der Stelle beim Spiccato fehlt.

**Gestimmt (BO29 a):** Kraft, Geschwindigkeit und Vorlauf je Saite und Taste (`bowSpiccato`), 23 bis 30 s je Instrument. Gezählt wird ff, −8 und −16 dB und ff mit
einem Sechstel mehr und weniger Kraft; das Ziel im ff ist 8 LU unter *Arco*.

| Instrument | eine Gleitphase je Periode, Median ff / −8 / −16 dB | ff gegen *Arco* ff (LU) | Kraft im ff, Median (N) | Grenze (N) |
|---|---|---|---|---|
| Violine | 0,78 / 0,80 / 0,73 | −8,1 | 1,9 | 3,0 |
| Viola | 0,72 / 0,77 / 0,71 | −8,1 | 2,0 | 3,5 |
| Cello | 0,79 / 0,74 / 0,68 | −11,3 | 4,0 | 4,0 |
| Kontrabass | 0,60 / 0,57 / 0,53 | −10,1 | 7,9 | 8,0 |

**An Cello und Kontrabass begrenzt die größte Bogenkraft die Lautheit.** Mit anderer Grenze (jede fünfte Taste, Stegkraft, Abweichung vom Ziel im Median):

| Grenze | Cello | Kontrabass |
|---|---|---|
| wie *Arco* (gebaut) | −3,6 LU | −5,8 LU |
| mal 1,5 | −0,5 LU | −1,4 LU |
| mal 2,5 | 0,0 LU | −0,3 LU |

Die Sauberkeit ändert sich dabei kaum (0,51 bis 0,81). **BO35 a** (Patrik S321): Es bleibt bei der Grenze wie *Arco*; die Abweichung ist bekannt.

## 3 Tremolo

Rate und Tonhöhe halten an allen Instrumenten (Median höchstens 15 Cent daneben). Gegen *Arco* ff ist das ff −3,0 / −3,0 / −6,0 / −4,3 LU (Violine, Viola, Cello, Kontrabass).
Am Kontrabass bei −16 dB liegt ein Zehntel der Tasten 69 Cent oder mehr daneben. Die Gleitphasen sind nach BO31 a nicht geprüft.

## 4 Pizzicato

**Berichtigung zu 36-8a:** Die Kräfte dort stammten von vier Tasten je Instrument. Gepaart über gleiche Tasten und Saiten misst Iowa im ff gegen *Arco* ff −6,0 / −2,9 / −2,2 / +0,5 LU (66 bis 92 Tasten).
Die Violine bleibt bei 6 N, Viola 5 → 7, Cello 11 → 14, Kontrabass 24 → 27 N. Am Kern sind es dann −7,0 / −2,2 / −1,4 / +1,2 LU (jede vierte Taste, durch den Körper).

## 5 Col legno

−29,5 / −28,0 / −18,5 / −15,3 LU gegen *Arco* ff. Dagegen steht keine Messung (*Open*).

## 6 Rechenzeit

Tremolo 2,6 bis 4,5 % der Echtzeit, Pizzicato 1,1 bis 3,1 %. In demselben Lauf lagen auch die unveränderten Wege höher als zuletzt (bis 4,9 %, vorher 3,6 %); eine Taktprobe lief nicht daneben.
Die Zahl ist deshalb kein Beleg für eine Verschlechterung und auch keiner dagegen.

## 7 Grenzen

- Nichts gehört. Das Ziel von 8 LU für das Spiccato ist nur an der Violine gemessen, in einer Sammlung ohne Angabe der Aussteuerung.
- Spiccato, Pizzicato und Col legno nutzen eine feste Stelle; *Tasto* und *Ponticello* wirken auf Spiccato und Pizzicato nicht. Der Dämpfer wirkt, das Spiccato ist aber ohne ihn gestimmt.
- Kein Aufprall des Bogens beim Spiccato, kein Finger beim Zupfen vor dem Loslassen.
