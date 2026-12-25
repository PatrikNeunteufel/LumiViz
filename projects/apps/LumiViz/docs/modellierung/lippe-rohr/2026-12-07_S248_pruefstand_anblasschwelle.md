# 34m-4: Prüfstand Anblasschwelle — Kern gegen Analyse, Ursache am Alphorn

> **Sitzung:** S248 (2026-12-07), Opus 5.5.  
> **Zweck:** Teilschritt 34m-4 des Teilplans 34m ([Konzept §6](../../audio/Instrumente_IC_Konzept.md)): die lineare
> Stabilitätsanalyse aus [proben/2026-12-06_S246_schwelle_linear.cpp](proben/2026-12-06_S246_schwelle_linear.cpp) als
> Messhilfe in `InstrumentMeasure`, der Kern `lipReed` mit der Lippe der Vorlage gegen die Analyse, die offene Frage am
> Alphorn (Spitzen 6–9) getrennt nach Filter, Kopplung und Schwellenmaß.  
> **Code:** `projects/libs/InstrumentMeasure/include/InstrumentMeasure/BlowingThreshold.hpp` (Bibliothek 0.15.0), Tests
> `test_InstrumentMeasureBlowingThreshold.cpp`.  
> **Rohausgaben:** [proben/2026-12-07_S248_anblasschwelle_zerlegung.md](proben/2026-12-07_S248_anblasschwelle_zerlegung.md)
> (Messfall `LUMIVIZ_34M4_MEASUREMENT`), [proben/2026-12-07_S248_alphorn_kessel.png](proben/2026-12-07_S248_alphorn_kessel.png)
> mit [Zahlen](proben/2026-12-07_S248_alphorn_kessel_zahlen.txt) (Messfall `LUMIVIZ_34M4_LANE`, Skripte daneben).  
> **Am Kern nichts geändert** (bis 34m-7 Bit für Bit wie die Belege).

## 1. Die Messhilfe

| Teil | Was | Quelle |
|---|---|---|
| **A** Analyse | 1/Z + A·G + B = 0 um das Gleichgewicht, je Lippenfrequenz die kleinste Schwelle, je Spitze das Tal über f_L | Probe S246 (Mattéoli u. a. 2021 Gl. 1–3); erweitert um einen Gleichanteil Z(0): P = Δp₀ + Z(0)·U₀ |
| **B / B0** Schleife | dieselbe Analyse an der Impedanz, die die Lippe im Kern sieht: die Schleife (Filter, Kessel, Zylinder) linear mit einem Flussimpuls angestoßen, der Kesseldruck durch die FFT; B mit dem einen Takt der Kopplung (der Kern liest den Kessel vor dem Fluss des Takts), B0 ohne | neu |
| **C** Kern | der Kern mit fester Lippe und festem Druck; über der Schwelle wächst der Kessel zwischen 0,30–0,60 und 1,20–1,50 s (um die Ausgleichsgerade) oder steht über 10 % des Blasdrucks; Raster von 13 Punkten in ln P, dann Halbierung | neu |
| **D** Stimmer | das Maß des Stimmers: Schwankung ≥ 0,3 nach 0,4 s | IC `voice` (34m-3) |

**Prüfung der Messhilfe gegen außen:** A trifft die Probe S246 in allen 44 Zeilen (Posaune, Trompete, Alphorn mit Lippe V,
Posaune mit Lippe M; Schwelle auf 0,5 % + 1 Pa, Ton auf 1 Cent). B und C sind zwei unabhängige Wege zur selben Zahl
(Frequenzbereich an der gemessenen Impulsantwort gegen Zeitschritt mit voller Lippe): sie stimmen an Posaune und Trompete
an jeder Spitze 2–8 auf 1,5 % in der Schwelle und auf 1–4 Cent im Ton (ohne Schmettern), am Alphorn mit dem Filter des Kerns
an allen 16 Spitzen.

**Erste Fassung von C verworfen:** Fenster bei 0,25–0,40 und 0,55–0,70 s um den Mittelwert. Am Alphorn wächst die
Schwingung knapp über der Schwelle nur mit σ ≈ 1–3 1/s (Posaune 10–14 1/s); der abklingende Einschwingrest und der
langsam sinkende Gleichdruck überdeckten das (Bild). Ein Rest unter 10⁻⁹ des Blasdrucks gilt als abgeklungen (sonst
entscheidet das Rundungsrauschen über das Vorzeichen von σ).

## 2. Posaune und Trompete: der Kern gegen die Analyse

Lippe der Vorlage, je Spitze an der Lippenfrequenz der kleinsten Schwelle nach A:

| Spitze | Posaune A Pa / Cent | Posaune C | Trompete A | Trompete C | Trompete C mit β = 0 |
|---|---|---|---|---|---|
| 2 | 72 / +214 | 79 / +212 | 300 / +195 | 296 / +194 | 296 / +193 |
| 3 | 177 / +96 | 202 / +94 | 639 / +78 | 668 / +81 | 667 / +80 |
| 4 | 334 / +66 | 361 / +64 | 1153 / +71 | 1144 / +70 | 1142 / +69 |
| 5 | 615 / +48 | 716 / +47 | 2521 / +44 | 2318 / +43 | 2308 / +40 |
| 6 | 1176 / +34 | 1269 / +31 | 5824 / +27 | 5230 / +28 | 5179 / +24 |
| 7 | 2253 / +25 | 2713 / +25 | 10 294 / +23 | 8838 / +26 | 8719 / +19 |
| 8 | 3401 / +23 | 3712 / +22 | 22 997 / +19 | 19 957 / **+31** | 18 604 / +15 |

- **Schwelle:** überall im Faktor 1,5 (Posaune 1,08–1,20 × A, Trompete 0,86–1,05 × A). Die Posaune liegt höher, weil die
  Schleife die Spitzen 2–9 um 10–20 % zu niedrig darstellt (S246 §1).
- **Ton:** ±10 Cent an 13 von 14 Stellen. **Trompete Spitze 8: +11,3 Cent** gegen A. Ohne Schmettern (β = 0) −4 Cent.
  Das Schmettern verschiebt den Ton also schon an der Schwelle, wo die Schwingung verschwindend klein ist — physikalisch
  wirkt es erst bei großer Amplitude. **Vermutung, nicht gemessen:** über den Gleichanteil der Welle im Zylinder
  (p⁺ ≈ Z_c·U₀/2 ≈ 3,5 kPa an Spitze 8 → Schall 3 % schneller im Zylinder). Dieselbe Richtung an der Posaune
  (Spitze 9 / 10: C +22 / +24, mit β = 0 +18 / +15 Cent).
- **Maß des Stimmers (D):** 1,17–1,52 × C an der Posaune, 1,09–1,34 × C an der Trompete. Die gestimmte Schwelle
  `blowingThreshold` liegt damit über der Schwelle des Modells; pp (1,3 × Schwelle) liegt am Kern 1,4–2,0 × über C.
  Betrifft den Weg der Expression (Haltepunkt LR6 in 34m-6).

## 3. Alphorn: die Ursache an den Spitzen 6–9

| Spitze | A Pa / Cent | B (Filter des Kerns, 2048 Takte) | C Kern | B 8192 | C 8192 | Phase von Z am Ton von A: genau / 2048 / 8192 |
|---|---|---|---|---|---|---|
| 6 | 1077 / +45 | keine | keine | 1025 / +45 | 1044 / +45 | −52° / −33° / −53° |
| 7 | 1470 / +44 | 4416 / **+268** | 4353 / +269 | 1384 / +43 | 1412 / +44 | −52° / −39° / −53° |
| 8 | 1809 / +45 | 3822 / **+240** | 3788 / +241 | 1684 / +43 | 1707 / +44 | −53° / −45° / −54° |
| 9 | 2320 / +45 | 3808 / **+212** | 3777 / +212 | 2116 / +43 | 2130 / +43 | −53° / −48° / −55° |

**Benannt: das Filter der Schleife.** Mit dem Filter des Kerns (2048 Takte) findet schon die Analyse an der Impedanz der
Schleife an Spitze 6 keine Schwelle und an 7–9 nur eine an der nächsten Spitze (+212 … +268 Cent) — der Kern tut genau
das. Mit 8192 Takten spricht der Kern an seiner Spitze an, bei 0,92–0,97 × A und ±2 Cent gegen A.

- **Woran es liegt:** nicht an Höhe und Lage der Spitze (die Schleife trifft dort 79–121 % der Höhe und −15 … −4 Cent,
  S246 §1), sondern an der **Phase zwischen den Spitzen**. Der Ton liegt 45 Cent über der Spitze; dort zeigt das gekürzte
  Filter −33° … −48° statt −52° … −53°, an den Spitzen 1–4 sogar ein Vorzeichen verkehrt (+11° … +50°). Die Schwelle
  hängt am Imaginärteil von Y = 1/Z am Ton.
- **Nicht die Kopplung:** B0 (ohne den Takt) und B (mit) geben dasselbe Bild; C trifft B an jeder Spitze.
- **Nicht das Schwellenmaß:** C (Wachstum) und B (Analyse) stimmen überein; das Maß des Stimmers (D) findet an 6–8 keine
  Schwelle, an 9 erst 11,5 kPa, ist aber nicht die Ursache. Das Bild des Kessels zeigt mit 2048 Takten an den Spitzen 2–9
  bei 1,5 × A keinen Rest einer Schwingung (σ ≈ −27 1/s an 2–5, −1 … −7 1/s an 6–9).
- **Nicht das Schmettern:** C mit 8192 Takten und β = 0 gleicht C mit 8192 Takten (am Zylinder von 1 cm).
- Der Gleichanteil der Schleife ist negativ: Z(0) = −1,9·10⁵ Pa·s/m³ (2048) bzw. −4,9·10⁴ (8192) — die Schleife
  reflektiert bei 0 Hz nicht genau −1; der Kessel steht beim Spielen 100–550 Pa unter null. In B0 und B ist das über
  Z(0) mitgerechnet; es erklärt die fehlenden Schwellen nicht (dort fehlt der Nulldurchgang selbst).

Für 34m-6 trägt das LR2 a (modaler Resonator für das Alphorn): der Haltepunkt dort („die Modensumme trifft die genaue
Impedanz an den Spitzen 1–16 auf ±5 Cent und ±10 % der Höhe“) prüft Höhe und Lage — **dazu gehört die Phase am Ton**
(oder gleich die Schwelle B gegen A mit dieser Messhilfe).

## 4. Offen

- **Alphorn, Spitzen 4–5 mit 8192 Takten:** die Analyse an der Schleife findet Schwellen (1083 / 1455 Pa), der Kern
  schwingt bis 8 × A nicht an (σ −0,3 … −2 1/s bei 1,5 und 3 × A). Lippenfrequenz dort 0,74 × Spitze (sonst 0,80–0,89).
  Nicht geklärt; nach LR2 a ersetzt der modale Resonator die Schleife des Alphorns — an ihm neu messen.
- **Alphorn, Spitze 1 (unter dem Umfang, Taste 42 = Spitze 2):** der Kern meldet schon bei A/8 ein Wachstum, ohne Ton.
  Nicht geklärt.
- **Trompete Spitze 9:** der Kern 95 kPa / −54 Cent gegen A 68 kPa / +16 Cent, ohne Schmettern 57 kPa / +13 Cent
  (außerhalb der Spitzen 2–8; dasselbe Schmettern).
- Die Vermutung zum Schmettern (Gleichanteil) ist nicht gemessen — nach AS1 a Punkt (7) in 34m-6.

## 5. Entscheide

- **AS1 a** (Patrik S248): der Kern bleibt bis 34m-7 unverändert, die Trompete an Spitze 8 ist im Prüfstand eine bekannte Abweichung mit Wert; die Ursache wird in 34m-6 (7) gemessen und behoben.
- **AS2 a** (Patrik S248): der Haltepunkt von 34m-4 ist erreicht; die Spitzen 4–5 und 1 des Alphorns sind eine Lücke und werden am modalen Resonator in 34m-6 neu gemessen, der Haltepunkt LR2 prüft dazu die Schwelle.
