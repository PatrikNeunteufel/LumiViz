# *Tasto* und *Ponticello* an sechs Cellisten gemessen (BO33 a)

> **Datum:** 2026-12-28 (Session 321, Opus 5.6)  
> **Stand:** gemessen, im Kern gebaut (36-8c), BO34 a entschieden; nicht gehört  
> **Quelle:** M. Pàmies-Vilà u. a. (mdw Wien), Zenodo 17207713, CC BY 4.0, siehe
> [HERKUNFT](aufnahmen/PamiesVila_Zenodo17207713/HERKUNFT.md)  
> **Proben:** `proben/2026-12-28_S321_cello_abstand.py` (Abstand), `…_cello_klang.py` mit `…_cello_klang.tsv` (Klang),
> `…_stelle_kern.py` (Kern gegen die Aufnahmen)

Sechs Cellisten (P1 bis P6) streichen die vier leeren Saiten an verschiedenen Stellen. Marker an Bogen, Steg und Sattel geben die Lage des Bogens,
eine WAV den Ton.

## 1 Verfahren

- **Zeiten:** Die Tabelle des Datensatzes gilt für den Ton. Die Bewegungsdaten sind dagegen um mehrere Sekunden versetzt und wurden über die Klappe
  angeglichen; ohne das gehört der Abstand zu einem anderen Ton.
- **Nullpunkt:** die Übung, in der auf dem Steg gestrichen wird. Zwischen Nut und Steg messen die Marker 695 mm, die Saite ist mit 690 mm angegeben.
- **Klang:** je Spieler und Saite gegen *ordinario legato* desselben Spielers auf derselben Saite, also 24 Paare je Stelle.

## 2 Abstand vom Steg

Median je Spieler in mm:

| Stelle | P1 | P2 | P3 | P4 | P5 | P6 | Median |
|---|---|---|---|---|---|---|---|
| *molto sul tasto* | 191 | 240 | 188 | 206 | 177 | 208 | rund 199 |
| ***sul tasto*** | 132 | 132 | 138 | 154 | 110 | 122 | **132** |
| *ordinario*, legato | 83 | 80 | 96 | 91 | 80 | 86 | rund 85 |
| *ordinario*, détaché | 69 | 71 | 81 | 80 | 65 | 83 | rund 76 |
| *sul ponticello* (flautando) | 32 | 11 | 40 | 54 | 21 | 33 | rund 32 |
| ***extreme sul ponticello*** | 18 | 6 | 21,5 | 19 | 11 | 17 | **rund 18** |

Von der Violine übertragen waren 127 mm für *Tasto* und 17 mm für *Ponticello* (BO30 a). Beide liegen innerhalb der Spieler und bleiben. Der Kern nimmt
am Cello die gemessenen Mitten: 0,19 und 0,0253 der klingenden Länge. Der Bogen läuft an allen Stellen etwa gleich schnell, 0,10 bis 0,27 m/s.

## 3 Klang gegen *ordinario legato*

Median in dB, in Klammern 10 bis 90 % der 24 Paare, wo ausgewertet:

| Größe | *molto sul tasto* | *sul tasto* | *sul ponticello* | *extreme sul ponticello* |
|---|---|---|---|---|
| Lautheit | −6,7 (−11,9 … −1,6) | **−3,7** (−7,4 … −2,4) | −6,0 | **−3,6** (−9,3 … 0,5) |
| Grundton | −8,4 | −4,7 | −15,5 | −13,8 |
| Teiltöne 2 bis 4 | | −3,8 | | −8,0 |
| 0,5 bis 1 kHz | | −5,0 | | +3,1 |
| 1 bis 2 kHz | −10,4 (1 bis 4 kHz) | −5,0 | rund +2 (Höhen) | +8,1 |
| 2 bis 4 kHz | | −6,3 | | +10,4 |
| 4 bis 8 kHz | | −3,3 | | +12,0 |

*Tasto* wird also in allen Bändern leiser, *Ponticello* verliert den Grundton und gewinnt die Höhen. Das sind die Zielgrößen für 36-8c.

## 4 Der Kern dagegen

Wege für *Tasto* und Dämpfer an jeder Taste gestimmt; verglichen an vier Tasten je Saite und drei Stärken, durch den Körper, mit Schwankung, gegen den normalen Ort.

***Tasto*:** Median der Lautheit am Cello −4,4 bis −4,6 dB, an Violine und Viola −5,9 bis −6,3, am Kontrabass −3,2 bis −3,6. Auf den leeren Cellosaiten weichen einzelne Bänder stark ab, am meisten auf A (2 bis 4 kHz +3 bis +11 statt −7 dB; an der groben Stimmung gemessen).

**Dämpfer:** Violine −4,4 bis −4,9 dB, Viola −2,0 bis −2,8, Cello und Kontrabass unter 0,5 dB; über 2 kHz verliert die Violine 20 dB, das Cello 9, der Kontrabass 2.

**Wächter „eine Gleitphase je Periode“** (jede Taste bei −2, −8, −14 dB, ohne Schwankung), Töne, die halten:

| | Violine | Viola | Cello | Kontrabass |
|---|---|---|---|---|
| *Tasto* | 313 von 315 | 308 von 309 | 307 von 309 | 314 von 315 |
| Dämpfer | 303 von 315 | 296 von 309 | 302 von 309 | 315 von 315 |
| beides | 304 von 315 | 304 von 309 | 305 von 309 | 309 von 315 |

Die übrigen stehen in `bow_known_ways.txt`. *Ponticello* gleitet im Median 5- bis 11-mal je Periode, mit Dämpfer 4- bis 11-mal (BO30 a). Rechenzeit mit *Ponticello* und Dämpfer
höchstens 3,6 % der Echtzeit.

***Ponticello***, Wahl der Kraft: Median aller Töne in dB. „Weg“ ist der Anteil der Töne, bei denen Grundton **und** Teiltöne 2 bis 4 über 30 dB verlieren; sie
klingen dann höher als notiert (`proben/2026-12-28_S321_ponticello_kraft.py`).

| Abstand (Violine), Kraft | Lautheit Violine / Viola / Cello / Bass | Grundton | Cello 1–2 / 2–4 / 4–8 kHz | Weg |
|---|---|---|---|---|
| Aufnahmen (Cello) | −3,5 | −13,8 | 8,1 / 10,4 / 12,0 | |
| 8 mm, einfach (BO30 a) | −7,6 / −11,2 / −6,3 / −9,8 | −37 / −31 / −26 / −30 | 2,3 / 2,7 / 3,2 | 35 / 33 / 23 / 31 % |
| **8 mm, doppelt** | −1,8 / −2,6 / −2,4 / −7,2 | −15 / −22 / −15 / −23 | 6,0 / 6,5 / 8,4 | 6 / 6 / 6 / 15 % |
| 8 mm, vierfach | 3,9 / 0,8 / 1,7 / −1,9 | 3 / −5 / −5 / −16 | 8,1 / 8,6 / 11,8 | 0 / 2 / 0 / 0 % |
| 12 mm, einfach | −0,1 / −2,6 / −3,1 / −6,5 | −18 / −15 / −18 / −23 | 3,6 / 3,6 / 3,1 | 10 / 8 / 6 / 23 % |
| 12 mm, doppelt | 2,8 / 3,0 / 2,5 / −3,5 | 3 / 1 / −4 / −14 | 5,4 / 6,2 / 7,5 | 2 / 0 / 2 / 4 % |

Nur auf den vier leeren Cellosaiten liegt die einfache Kraft im Mittel der sieben Größen etwas näher an den Aufnahmen (Abstand 4,6 gegen 5,7 dB bei doppelter Kraft).

**Entschieden (BO34 a): 8 mm mit doppelter Kraft.** Bei lauten Tönen liegt sie über der größten Bogenkraft des Instruments (`forceLimit`): Violine bis 6 statt 3 N, Viola 7 statt
3,5, Cello 8 statt 4, Kontrabass 16 statt 8. Mit dieser Grenze sprängen 6 / 6 / 10 / 23 % der Töne hoch statt 6 / 6 / 6 / 15 %; der Klang bliebe ähnlich. Gebaut ist ohne Grenze.

## 5 Grenzen

- Nur Cello, nur leere Saiten, eine Stärke je Übung; die Kraft des Bogens ist nicht gemessen.
- Die Lautheit ist mit einer einfachen Gewichtung genähert (über 1,5 kHz +4 dB), am Kern mit derselben.
