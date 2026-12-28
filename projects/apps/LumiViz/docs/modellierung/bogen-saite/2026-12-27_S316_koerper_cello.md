# Körper des Cellos (36-5): vier Angaben zur Wolfmode und der Wolfton am Baustein

> **Datum:** 2026-12-27 (Session 316, Opus 5.6)  
> **Stand:** **BO13 a entschieden** (Patrik, S316): der Körper von Mansour 2016 wie gemessen; gebaut wird er in S317  
> **Programme:** `proben/2026-12-27_S316_admittanz.py`, `…_wolf.cpp` (gebaut mit `…_wolf_bau.bat`), `…_wolf_karte.py`,
> `…_zielgroessen.py`, `…_iowa_lagen.py`; Karten `…_karte_C|G|D|C2.tsv`, Körperliste `…_koerper_liste.txt`; Körper aus `proben/2026-12-26_S312_koerper_cello.txt`

## 1 Was an den Quellen steht

| Quelle | Lage | Güte | Höhe s/kg | Zustand | gelesen |
|---|---|---|---|---|---|
| **Mansour 2016** Abb. 2.13a, 2.20b (S. 49, 61) | 188,4 und 199,5 Hz | 42 / 45 | 0,111 / 0,053 | Saiten **gedämpft**, Ecke der C-Saite, Hammer und Laser, kalibriert | Vektorkurve |
| dieselbe, S. 61 | 187,4 und 200,5 Hz | 63 / 88 | 0,173 / 0,108 | Saiten **frei** | Vektorkurve |
| Inácio u. a. 2004, S. 292 | 196 Hz | 71 (ζ 0,7 %) | 0,16 | Kraft an der A-Ecke, Aufnehmer an der C-Ecke; Dämpfung der Saiten nicht genannt | Text |
| Zhang & Woodhouse 2014 Tab. II | 171,7 bis 176,5 Hz | 18,1 / 18,5 im Gestell, 13,4 gehalten | 0,0525 | — | Bericht vom 2026-10-26; das Original war am 27.12. nicht erreichbar (HTTP 503 / 500) |
| Mansour 2016 S. 101, anderes Cello (Cambridge) | Wolf bei 171 bis 173 Hz | — | — | gespielt, C-Saite | Text |

**Der Widerspruch löst sich zum größeren Teil auf:**

- **Höhe und Güte bei Inácio passen zu freien Saiten.** Am selben Cello hebt das Freigeben der Saiten die Spitze von 0,111 auf
  0,173 s/kg und die Güte von 42 auf 63, an der zweiten Spitze auf 88. Bei 196 Hz liegen Teilton 3 der C- und Teilton 2 der G-Saite. Das ist
  ein Schluss, kein Beleg: Inácio nennt den Zustand der Saiten nicht. Die eigene Rechnung mit freien Saiten geht in dieselbe Richtung,
  übertreibt aber (0,247 s/kg, Güte 93).
- **Die Lage ist von Cello zu Cello verschieden:** F3 (172 bis 176 Hz) in Cambridge, F♯3 bis G3 bei Mansour und Inácio.
- **Offen** bleibt die niedrige Güte bei Zhang & Woodhouse (18 gegen 42).

**Fund:** Mansour 2016 misst den ganzen Körper von 90 Hz bis 7 kHz. Die 55 Moden aus S312 sind an das Modell der Quelle angepasst; gegen
die **gemessene** Kurve liegen sie je Band im Mittel −0,9 bis +1,1 dB daneben, Streuung höchstens 1,4 dB. bs22 hatte die Arbeit
nur für die Saiten ausgewertet.

## 2 Wolfton am Baustein

`BowedString` mit `BodyMode` bei 96 kHz, Reibung nach BO6 a, Bogen aus der Ruhe (1 m/s²), β 0,1, 0,1 m/s, C-Saite, Vierteltonschritte.
Gemeldet ist die kleinste Kraft, ab der der Grundton der Stegkraft hält (über 80 % der Helmholtz-Bewegung, Schwankung unter 10 %). „nie“ heißt
bis 3,2 N nicht. In Klammern die stärkste Schwebung in Hz, wo der Grundton um mehr als 30 % schwankt.

| Körper | 164,8 | 169,6 | **F3 174,6** | 179,7 | 185,0 | 190,4 | **G3 196,0** | 201,7 | 207,7 Hz |
|---|---|---|---|---|---|---|---|---|---|
| starr | 0,5 | 0,5 | 0,5 | 0,5 | 0,5 | 0,5 | 0,5 | 0,5 | 0,5 |
| Mansour | 0,8 | 0,5 | 0,5 | 0,8 | 1,25 (10) | **nie (6)** | **nie (2)** | 1,25 (2) | 0,5 |
| Mansour, Lagen × 0,9235 | 0,8 | 0,8 (11) | **nie (10)** | 2 (2) | 1,25 (11) | 0,8 | 0,8 (2) | 0,5 | 0,5 |
| nur Wolfmode Zhang | 1,25 (2) | **nie (2)** | **nie** | 1,25 | 0,8 (2) | 0,5 | 0,5 | 0,5 | 0,5 |
| nur Mode Inácio | 0,5 | 0,5 | 0,5 | 0,5 | 0,5 | 0,8 | **nie (8)** | 0,5 (34) | 0,5 |

- **Der Wolf entsteht von selbst**, an der Mode des jeweiligen Körpers und rund einen Ganzton breit.
- **Auf den höheren Saiten ist er schwächer:** mit dem Körper von Mansour hält die G-Saite dort ab 1,25 N, die D-Saite ab 0,5 N.
- **Weniger Güte nimmt ihn nicht weg:** Mansour mit Q × 0,74 (Verhältnis gehalten zu Gestell nach Zhang & Woodhouse) hält G3 ab 1,25 N, 190 Hz nie.
- Eine zweite Bogenführung (β 0,07, 0,2 m/s) hebt die Kräfte überall, auch am starren Steg; der gesperrte Bereich liegt an derselben Stelle.

Verworfen als Maß: die Zahl der Gleitphasen (zählt am starren Steg eine kurze zweite Gleitphase im sauberen Ton mit) und die Schwebung
über 3,2 N (dort wird auch der starre Steg rau).

## 3 Weitere Zielgrößen

| Körper | Abklingen gegen Percival, drei Celli: Mittel, in 1,5 | gegen Iowa, früh: Mittel, in 1,5 | Leistung in den Körper: Spanne / größter / mittlerer Sprung |
|---|---|---|---|
| starr | 0,15, 0 % | 0,07, 1 % | — |
| **Mansour** | **0,78, 38 %** | **0,44, 31 %** | **10,1 / 5,9 / 1,7 LU** |
| Mansour auf F3 | 0,75, 21 % | 0,51, 26 % | 13,4 / 8,0 / 2,6 LU |
| Vorlage IC (3 Moden, nur die Wolfmode belegt) | 0,43, 17 % | 0,27, 17 % | 11,5 / 4,9 / 1,2 LU |
| nur Wolfmode Zhang | 0,21, 0 % | 0,10, 2 % | 38,4 / 7,6 / 1,8 LU |
| nur Mode Inácio | 0,24, 0 % | 0,08, 1 % | 51,1 / 18,4 / 3,4 LU |

- Das Abklingen ist die Rate der Rechnung durch die Rate der Messung (24 Werte bei Percival, 819 bei Iowa).
- **Je Teilton trifft kein Körper gut.** Die drei Celli von Percival liegen untereinander zu 82 % innerhalb des Faktors 1,5.
- **Offen für BO7 a:** An den leeren Saiten von Iowa ist das frühe Abklingen rund doppelt so schnell wie gerechnet (Median 0,51), das späte
  stimmt im Median (0,97). Berichtigt in S317: An gegriffenen Tönen ist der Abstand doppelt so groß, dort fehlt der Verlust am Finger ([Bericht](2026-12-28_S317_abklingen_finger.md)); der Rest an leeren Saiten ist nicht geklärt.
- Die Leistung ist keine Lautheit: gleiche Bogenführung, K-bewertet, **ohne Abstrahlung**. Schwelle BO2 a: 15 / 12 / 3 LU.

## 4 Was dem Körper noch fehlt

- **Abstrahlung:** für das Cello gibt es keine lesbare Kurve (bs22 Lücke 3). Ein Weg wäre die TU-Schallleistung aus 36-2 je Band.
- **Gerechnet** geht nicht: es gibt kein vermessenes Cello mit Umriss, Dicken und Holzwerten (bs22 Lücke 4).
- Die zweite Richtung (Y_XY, Y_YY) steht in derselben Abbildung und ist nicht gelesen.
- Herkunft: Zahlen aus einer Abbildung einer Dissertation, keine offenen Messdaten.

## 5 Entscheid BO13 a (Patrik, 2026-12-27)

**Der Körper des Cellos ist der von Mansour 2016 gemessene, mit seinen Lagen.** Fertig, wenn der Wolfton an der stärksten Mode des
Körpers da ist (F♯3 bis G3); das ersetzt „Wolfton an F3“ in Schritt 36-5.

Nicht gewählt: b derselbe Körper, alle Lagen × 0,9235, Wolf bei F3; c zurückstellen. Den Ausschlag gibt der vollständige,
zusammenhängend gemessene Satz; b verschiebt alle übrigen Moden ohne Messung und liegt bei den Teiltönen und Sprüngen dahinter.
**Kippt auf c**, wenn sich die Abstrahlung nicht an den TU-Aufnahmen stellen lässt.
