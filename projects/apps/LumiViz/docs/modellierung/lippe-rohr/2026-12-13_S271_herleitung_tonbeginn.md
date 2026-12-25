# Herleitung Klasse 7 (34m-8): der Tonbeginn

> **Sitzung:** S271 (2026-12-13), Untersitzung zu TB1 a, Opus 5.5.  
> **Zweck:** klären, warum der Kern `lipReed` nahe der Schwelle 10- bis 100-mal langsamer einschwingt als gemessen, und den Tonbeginn belegt modellieren; danach LR16 neu vorlegen (Konzept §6, 34m-8).  
> **Grundlage:** Bericht 43 der Werkbank ([recherche/2026-12-07_S271_blech_tonbeginn_werkbank.md](recherche/2026-12-07_S271_blech_tonbeginn_werkbank.md)), Messfall 34m-7f ([proben/2026-12-13_S270_messfall_34m.md](proben/2026-12-13_S270_messfall_34m.md)), Velut 2016 Tab. II, Berjamin u. a. Tab. 2 (beide wie im Bericht am Seitenbild gelesen).  
> **Probe:** [tonbeginn.cpp](proben/2026-12-13_S271_tonbeginn.cpp) mit dem Kern als Kopie [tonbeginn_blech.cpp](proben/2026-12-13_S271_tonbeginn_blech.cpp) (Schalter in [tonbeginn.hpp](proben/2026-12-13_S271_tonbeginn.hpp); ohne Schalter der Kern von `ec86ca0a`), Bau [tonbeginn_bau.bat](proben/2026-12-13_S271_tonbeginn_bau.bat), Auswertung [tonbeginn_auswertung.py](proben/2026-12-13_S271_tonbeginn_auswertung.py); Ausgaben `…_tonbeginn_zeiten.txt`, `…_sigma.txt`, `…_rohr.txt`, `…_varianten.txt`, `…_schwelle.txt`, `…_auswertung.txt` daneben.  
> **Nichts am Programmcode geändert**, kein Bau der Solution; gerechnet an der Stimmung aus `werte/blech_ic.txt` (34m-7f, Bezug 1), alle spielbaren Tasten (Posaune 35, Trompete 29, Alphorn 20) bei pp / mf / ff.

## 1. Ergebnis in Kürze

1. **Die Ursache liegt nicht in einem Wert, sondern im Anfang aus der Ruhe.** Ein Ton, der aus kleiner Auslenkung
   wächst, braucht ln(Endwert / Anfang) / σ; die lineare Wachstumsrate σ des Modells ist höchstens so groß wie die
   Bandbreite der Spitze der Eingangsimpedanz (σ · τ ≤ 1,1 mit τ = Q / (π f), §4). Im pp ist σ · τ ≈ 0,1–0,2: der Ton
   braucht heute 22–40 Füllzeiten τ. Das gilt ebenso für Velut 2016 (σ dort 1,8- bis 2,9-mal unseres, gleiche Größenordnung) und
   ändert sich mit keinem Lippenwert um mehr als rund 50 % (§4.3).
2. **Gemessen steht der Ton nach etwa einer Füllzeit.** Posaune ≈ 7 Perioden (Luce & Clark), das Modell hat τ = 7–16
   Perioden; Trompete ≈ 10 ms gegen τ = 16–45 ms. Das geht nur, wenn die Lippe vom ersten Zyklus an voll schwingt und das
   Rohr sich passiv füllt — genau das zeigen die Messungen der Lippe (Hruška 2015: „Lips are opening and fully closing
   from the very beginning“; Stevenson 2009, Bromage 2007: Anfangsschwingung der Lippe, Rückkehr nach der Laufzeit).
3. **Am Kern gerechnet** (halber Hub im Schall, geometrisches Mittel in Perioden des Tons, pp / mf / ff):
   heute 269 / 94 / 62 (Posaune), 481 / 226 / 226 (Trompete); mit Drucksprung allein 192 / 64 / 41 und 384 / 165 / 151;
   mit dem Überschwinger nach LR16 a heute 100 / 34 / 22 und 218 / 98 / 99; **mit Drucksprung und der Lippe auf ihrer
   größten Öffnung beim Lösen 32 / 14 / 9 und 26 / 15 / 15**. Ton und Pegel im Dauerzustand bleiben (±1,5 Cent,
   ±0,1 dB) bis auf eine Taste am Ende der Kennlinie (§6).
4. **Bleibt:** im pp schwingt das Modell auch mit offener Lippe 2- bis 4-mal langsamer ein als gemessen (Posaune 1. Lage
   pp 116 ms bis zum halben Hub, gemessen ≈ 7 Perioden ≈ 12–57 ms); Ursache wie Punkt 1, ein Merkmal der Lippe mit einem
   Freiheitsgrad, nicht des Tonbeginns.

## 2. Die Messung als Zielgröße

Aus Bericht 43 (Kopf in S271 gegengelesen; Luce & Clark S. 1237, 1238, 1240 und Velut Tab. II am Seitenbild):

| Quelle | Wert | Definition |
|---|---|---|
| Luce & Clark 1967, Trompete | Grundton ≈ 10 ms, unabhängig von Tonhöhe und pp / mf / ff | Einschwingen der Amplitude des Grundtons (ohne Schwelle in %) |
| Luce & Clark 1967, Posaune | ≈ 7 Perioden des Grundtons, unabhängig von der Tonhöhe | wie oben |
| Luce & Clark 1967, alle außer Horn | 50 ± 20 ms | „significant frequency and amplitude changes“ |
| Stevenson 2009 | ≤ 50 ms bis zum stehenden Regime, auch ohne Zunge (Posaune B♭2 ≈ 60 ms ≈ 7 Perioden von der ersten Lippenbewegung) | Kamera, Mundstückdruck |
| Hruška u. a. 2015, Trompete F4 | mf scharf: halber Schall ≲ 10 ms, Lippen voll ab dem ersten Zyklus; p weich: Lippen ≈ 35 ms, Schall ≈ 50 ms | Ablesung |
| Hruška 2015, Stevenson 2009 | **kein Überschwinger des mittleren Mundrucks**; der Druck hinter der Zunge steht vor dem Lösen auf dem Wert des Dauertons | Ablesung |
| Velut 2016 Tab. II (Modell, Posaune f_L 90 Hz, 2. Regime) | t95 9,71 / 0,74 / 0,31 / 0,215 / 0,168 s bei 1,01 / 1,23 / 1,64 / 2,05 / 2,45 · S; Re(λ) 0,286 / 5,559 / 12,026 / 16,09 / 18,851 1/s | 95 % der Amplitude, Start auf der stationären Lösung |

**Definitionen angeglichen** (die Probe misst alle an Kessel und Schall, Fenster zwei Perioden, Schritt eine halbe
Periode, Endwert = Median der letzten 0,6 s):

- *halber Hub*: ab dann dauerhaft ≥ 50 % — die engste Entsprechung zu „Einschwingen des Grundtons“ (Luce & Clark) und
  „halber Endwert“ (Hruška); daneben dieselbe Größe wie `BlechMessung` (Fenster ≥ 25 ms), die der Messfall 34m-7f nennt.
- *t95*: zuerst ≥ 95 % (Velut).
- *steht*: ab dann dauerhaft auf ±10 % bzw. ±5 % (Stevenson „stehendes Regime“, Luce & Clark 50 ± 20 ms).

Zum Vergleich über die Tonhöhe hinweg in **Perioden des Tons**: Posaune ≈ 7, Trompete 10 ms ≈ 2–9 Perioden (185–930 Hz),
50 ± 20 ms ≈ 6–35 Perioden.

**Gegenprobe der Probe:** ohne Schalter misst sie den Messfall 34m-7f wieder (Posaune 46 pp halber Hub nach
`BlechMessung` 1,1375 s, Messfall 1,1375 s; Taste 48 pp 1,3500 / 1,35 s).

## 3. Die Optionen am Tonbeginn

| | Blasdruck beim Lösen | Lippe beim Lösen | belegt durch |
|---|---|---|---|
| A0 | linear in 5 ms (Kern heute, `attackTime`) | in Ruhe | – |
| A1 | **Sprung in 1 ms** | in Ruhe | Druck steht hinter der Zunge vor dem Lösen (Hruška Abb. 4) |
| A2 | A1 + Überschwinger ×3, linear zurück in 20 ms (LR16 a heute) | in Ruhe | **gemessen nicht vorhanden** (Hruška, Stevenson; nur an der Klarinette, 1,1–2,3-fach über 0,3–1 s) |
| A3 | A1 | **auf ihrer größten Öffnung im Dauerzustand derselben Taste und Stärke**, v = 0 | Lippen voll ab dem ersten Zyklus (Hruška; Stevenson S. 185; Bromage) |
| A3h | A1 | halb so weit wie A3 | Empfindlichkeit von A3 |
| A3z | A1 | auf ihrer kleinsten Stellung (geschlossen) | Empfindlichkeit der Phase |
| A3b | A1 | Spalt 8 · H0, v = −4 m/s (Verhältnisse aus Berjamin u. a. Tab. 2) | gewählt „from trial and errors“ (Berjamin) |

Die größte Öffnung der Lippe im Dauerzustand ist je Taste und Stärke verschieden: y_max / H0 im Mittel 1,9 / 3,2 / 5,1
(pp / mf / ff), je Taste 1,05 … 11 (Alphorn), 1,55 … 6,8 (Posaune), 1,36 … 6,6 (Trompete). Ein fester Faktor je Stärke
träfe einzelne Tasten nur auf das 0,6- bis 1,6-Fache; A3h zeigt, dass die halbe Öffnung die Zeit rund verdoppelt.

## 4. Die Ursache: lineare Wachstumsrate gegen Füllzeit des Rohrs

### 4.1 Füllzeit der Spitze

Je Taste die Spitze der Eingangsimpedanz am nächsten am gespielten Ton (`impedanceInCore`, wie die Lippe sie sieht), Güte
aus der Halbwertsbreite, τ = Q / (π f) — die Zeit, in der eine Resonanz unter voller Anregung auf 1 − 1/e anwächst
(halber Hub nach ln 2 · τ, 95 % nach 3 τ):

| Gruppe | Q | τ ms | τ in Perioden | ln 2 · τ ms |
|---|---|---|---|---|
| Posaune 1. Lage (Zusatz < 10 cm) | 47 [24 … 48] | 37 [26 … 71] | 15 [9 … 16] | 26 [18 … 49] |
| Posaune 7. Lage | 20 [20 … 27] | 81 [66 … 82] | 7,5 [7,1 … 9,1] | 56 [46 … 57] |
| Posaune übrige | 37 | 50 | 12 | 35 |
| Trompete | 37 [24 … 46] | 29 [16 … 45] | 12 [8 … 15] | 20 [11 … 31] |
| Alphorn | 53 | 32 [9 … 229] | 17 | 22 |

(Median [kleinster … größter]; Ausreißer ohne Spitze: Pedalton 34, Alphorn 83.) **Die gemessenen ≈ 7 Perioden der
Posaune liegen bei ln 2 · τ des Modells (5–11 Perioden)** — also bei der Zeit, die das Rohr braucht, wenn die Lippe von
Anfang an voll anregt.

### 4.2 Lineare Wachstumsrate σ

Blasdruck fest, Anstieg als halbe Kosinuswelle in 0,2 s (so bleibt der Anfang nahe der Ruhelage), danach Steigung von
ln(Hub im Kessel) bis 1 % von P:

| Gruppe | 1,1 · S | 1,25 · S | 1,5 · S | 2,06 · S | 3,4 · S |
|---|---|---|---|---|---|
| Posaune 1. Lage | 2,3 | 5,5 | 9,6 | 16,7 | 28,0 |
| Posaune 7. Lage | 1,2 | 2,7 | 4,5 | 6,7 | 8,4 |
| Trompete | 1,7 | 3,9 | 6,4 | 8,5 | 8,5 |
| Alphorn | 1,6 | 2,9 | 4,2 | 5,0 | 6,2 |

σ in 1/s, Median. **σ · τ**: 1,25 · S 0,11–0,21, 2,06 · S 0,31–0,60, 3,4 · S 0,28–1,05 (Median je Gruppe), größter
Wert 1,11. Das Wachsen ist durch die Bandbreite des Rohrs gedeckelt.

**Gegen Velut** (Posaune, Regime 2 bei rund 90–110 Hz): Tasten 41–45 (87–110 Hz) σ = 2,3–3,1 bei 1,25 · S und
5,5–8,8 bei 2,06 · S; Velut 5,56 bei 1,23 · S, 16,09 bei 2,05 · S. Das Modell wächst 1,7- bis 3-mal langsamer als Veluts,
aber in derselben Größenordnung; Veluts eigene t95 (0,74 s bei 1,23 · S) liegt wie unsere in Zehntelsekunden. **Ein
Fehler der Rechnung ist es nicht** — beide Modelle (eine Lippe mit einem Freiheitsgrad an einer gemessenen Bohrung)
wachsen aus der Ruhe so langsam.

### 4.3 Lippenwerte, Güte, Ruhespalt, Breite

Je Variante die Schwelle bei fester Lippenfrequenz neu gesucht (Halbierung über das Vorzeichen von σ), dann σ bei 1,25 /
2 / 3,4 · S (`…_varianten.txt`; Posaune 46, 58, 47; Trompete 58, 65, 77; Alphorn 54, 61, 70):

- µ und H0 verschieben vor allem die Schwelle (µ · 2: S ×1,9 … 2,5; H0 / 2: S ×0,5 … 0,6). σ bei gleichem P / S hängt
  nur am Produkt µ · H0 (µ · 2 und H0 / 2 geben σ auf drei Stellen gleich) und ändert sich bei 1,25 · S um das
  0,70- bis 1,13-Fache, bei 3,4 · S bis hinab auf das 0,1-Fache (Trompete 65).
- Güte der Lippe · 2: σ bei 1,25 · S ×0,94 … 1,65, bei 3,4 · S bis ×2,55 (Trompete 65); Güte / 2: σ meist kleiner,
  Schwelle ×1,4 … ×4.
- Breite · 2: σ meist kleiner (bei 3,4 · S bis ×0,25); einzig Alphorn 70 ×2,7 … 3,2.
- **Keine Variante bringt σ · τ über 1,2** (größter Wert Posaune 58, Güte · 2, 3,4 · S). Ein Faktor 10 im Einschwingen
  ist mit den Werten der Lippe nicht zu holen.

### 4.4 Folgerung

Aus kleiner Auslenkung wächst der Ton um den Faktor A_end / A_0; das kostet ln(A_end / A_0) / (σ · τ) Füllzeiten. Mit
dem heutigen Anstieg in 5 ms braucht A0 im pp 22 (Posaune), 30 (Alphorn), 40 (Trompete) τ bis zum halben Hub
(geometrische Mittel 269 / 509 / 481 Perioden gegen τ ≈ 12 / 17 / 12 Perioden), bei σ · τ ≈ 0,1–0,2 also ein
Anfang um 0,5–1 % des Endwerts; ein Drucksprung macht den Anfang größer, aber nicht groß (A1: −30 %). Die Messung
(≈ 1 τ) ist nur erreichbar, **wenn der Ton nicht aus kleiner Auslenkung wächst**: die Lippe muss beim Lösen schon voll
schwingen. Ein Überschwinger des Drucks verkürzt das Wachsen nur über σ (A2: Faktor 2–3), und ein solcher ist gemessen
nicht vorhanden.

## 5. Die Optionen am Kern

Alle Tasten, je pp / mf / ff; geometrisches Mittel in Perioden des Tons (aus `…_zeiten.txt`):

| halber Hub im Schall, Perioden | A0 | A1 | A2 | A3 | A3h | A3z | A3b |
|---|---|---|---|---|---|---|---|
| Posaune pp / mf / ff | 269 / 94 / 62 | 192 / 64 / 41 | 100 / 34 / 22 | **32 / 14 / 9** | 71 / 24 / 16 | 41 / 15 / 11 | 2 / 3 / 5 |
| Trompete | 481 / 226 / 226 | 384 / 165 / 151 | 218 / 98 / 99 | **26 / 15 / 15** | 82 / 39 / 39 | 37 / 19 / 19 | 3 / 4 / 7 |
| Alphorn | 509 / 214 / 160 | 408 / 152 / 110 | 210 / 81 / 57 | **35 / 22 / 21** | 71 / 34 / 32 | 43 / 25 / 25 | 15 / 9 / 11 |

| Schall steht ±10 %, Perioden | A0 | A1 | A2 | A3 | A3h | A3z | A3b |
|---|---|---|---|---|---|---|---|
| Posaune | 292 / 106 / 76 | 215 / 76 / 55 | 123 / 46 / 41 | **54 / 25 / 21** | 94 / 35 / 28 | 63 / 27 / 22 | 25 / 18 / 22 |
| Trompete | 508 / 248 / 250 | 409 / 185 / 205 | 244 / 118 / 145 | **53 / 34 / 46** | 108 / 58 / 76 | 62 / 38 / 50 | 19 / 19 / 33 |
| Alphorn | 566 / 239 / 183 | 464 / 176 / 132 | 267 / 108 / 88 | **85 / 45 / 44** | 149 / 66 / 60 | 105 / 51 / 45 | 68 / 36 / 38 |

In Millisekunden (Median je Gruppe, halber Hub im Schall | steht ±10 %):

| | A0 pp / mf / ff | A3 pp / mf / ff | gemessen |
|---|---|---|---|
| Posaune 1. Lage | 936 / 286 / 208 \| 1039 / 335 / 336 | 116 / 47 / 26 \| 223 / 95 / 81 | ≈ 7 Perioden: 12–57 ms |
| Posaune 7. Lage | 1568 / 654 / 451 \| 1665 / 719 / 501 | 168 / 97 / 65 \| 265 / 155 / 119 | ≈ 7 Perioden: 50–80 ms |
| Trompete | 1297 / 627 / 622 \| 1354 / 687 / 727 | 87 / 51 / 60 \| 146 / 106 / 100 | ≈ 10 ms (halber Schall ≲ 10 ms, F4 mf) |
| Alphorn | 1311 / 682 / 445 \| 1427 / 732 / 479 | 92 / 65 / 64 \| 225 / 113 / 101 | nicht gemessen |

**Gegen die Füllzeit** (halber Hub im Schall / (ln 2 · τ), geometrisches Mittel, Posaune / Trompete / Alphorn):
A0 38 / 58 / 71 im pp, 9 / 27 / 22 im ff; **A3 4,4 / 3,2 / 4,9 im pp, 1,9 / 1,8 / 3,2 im mf, 1,3 / 1,9 / 3,0 im ff** —
im ff an der Posaune nahe am passiven Boden 1. **A3b liegt an Posaune und Trompete mit 0,27–0,85 unter dem Boden**: sein
„halber Hub“ ist der Stoß des Anfangs (Auslenkung 7 · H0, an der Posaune 41 im pp 11,8 mm; im pp das 2,4- bis
4,5-Fache der größten Auslenkung im Dauerzustand an der Posaune), nicht der gefüllte Ton. Bis der Ton auf ±10 % steht, ist A3b im mf und ff etwa so schnell
wie A3 und im pp rund doppelt so schnell — mit einem Anfang, der überdreht und nicht belegt ist.

Was A3 im pp noch fehlt: die frei schwingende Lippe klingt mit ihrer eigenen Güte ab (Q_L / π = 3,8 Perioden an der
Posaune, 6,4 an Trompete und Alphorn), schneller als sich das Rohr füllt, und die Rückkopplung ist nahe der Schwelle
schwach (σ · τ ≈ 0,2). Wie die Spielerin die Lippe in dieser Zeit hält, steht in keiner gelesenen Quelle.

## 6. Die übrigen Zielgrößen

**Ton und Pegel im Dauerzustand** (letzte 0,6 s, Ton über die Autokorrelation am Schall, gegen A0): A1, A3, A3h, A3z
höchstens 1,5 Cent und 0,1 dB an allen Tasten außer **Trompete 78 ff** (+80 Cent, +0,9 dB, steht nicht auf ±10 %): dort
ist ff = 3,4 · S zugleich das Ende der Kennlinie, und schon der Drucksprung allein (A1) kippt den Lauf in das andere
Schwingungsbild. A3b dazu Alphorn 64 pp −14 Cent / −1,0 dB, Trompete 79 ff +40 Cent. A2: Posaune 73 ff +2,4 Cent.
**Der Naturton bleibt** in allen 84 · 3 Läufen außer Trompete 78 ff (kein Nachbarton, ein anderes Schwingungsbild).

**Schwelle** (`…_schwelle.txt`, Lippe des pp, Lauf wie der Messfall): der Drucksprung allein (A1) lässt unter S keinen
Ton stehen (0 von 84 bei 0,9 und 0,97 · S). Mit der offenen Lippe (A3) **hält der Ton bei 0,9 · S an 9 Tasten** (Posaune
34, 41; Trompete 54–58, 65; Alphorn 49), bei 0,97 · S an 22 — der Einsatz des Modells ist hart (unterkritisch, §8.2 der
Herleitung S250; Hub im Kessel an diesen Tasten bei 0,9 · S 3,5–6,0 · P). Die Schwelle S selbst (die der Stimmer misst,
gegen Gilbert / Doc) ändert sich nicht; gespielt wird nie unter 1,25 · S (LR14 a), die Wirkung bleibt also ohne Folge
für den Klang. Bei 1,03 · S steht der Ton mit A3 an 80 von 84 Tasten im Lauf, mit A1 an 16 (15 davon am Alphorn).

**Lautheit über den Umfang:** unverändert (Pegel im Dauerzustand gleich).

**Rechenzeit:** A3 kostet nichts (ein Anfangswert); die größte Öffnung kommt aus der Stimmung (drei Kurven), nicht aus
einem Vorlauf.

## 7. Der Faktor für pp (LR14 a: „1,25 vorläufig, wird mit LR16 a am Einschwingen festgelegt“)

Mit A3 bei 1,25 / 1,5 / 1,75 · S (Lippe nach der Expression zwischen pp und mf), halber Hub im Schall | steht ±10 % in ms,
Pegel gegen pp heute:

| Gruppe | 1,25 · S | 1,5 · S | 1,75 · S |
|---|---|---|---|
| Posaune 1. Lage | 116 \| 223 | 70 \| 131, +2,6 dB | 49 \| 102, +4,7 dB |
| Posaune 7. Lage | 168 \| 265 | 130 \| 205, +3,2 dB | 112 \| 177, +5,8 dB |
| Trompete | 87 \| 146 | 61 \| 115, +1,8 dB | 52 \| 107, +3,4 dB |
| Alphorn | 92 \| 225 | 64 \| 142, +1,7 dB | 64 \| 116, +3,1 dB |

Ein größerer Faktor verkürzt das pp um ein Drittel bis die Hälfte, erreicht die Messung aber auch bei 1,75 · S nicht
(Posaune 1. Lage 49 ms halber Hub, 102 ms steht), und er nimmt dem Modell Dynamik, die ihm schon fehlt: pp → ff heute
6,5–21 dB(A) an der Posaune, 8,6–11,8 an der Trompete, gemessen an der Trompete 19–37 dB(A) (Fletcher & Tarnopolsky,
LR14 a). Der Faktor 1,25 · S hängt an der Messung „pp ≈ gemessene Schwelle“ (LR14 a), nicht am Einschwingen.

## 8. Was offen bleibt

- **pp-Einschwingen 2- bis 4-mal über der Messung** (§5) — Ursache die Lippe mit einem Freiheitsgrad (σ · τ ≈ 0,2 nahe
  der Schwelle, §4); eine Lippe mit zwei Freiheitsgraden oder gemessene Wachstumsraten wären der nächste Schritt. Die
  einzige gefundene Spur zu Druck und Lippe am Einsatz an vielen Spielern ist Amann u. a., Acta Acustica 2026
  (31 Posaunisten, beim Abruf gesperrt; Ladeliste von Bericht 43).
- **Ohne Zunge** (Stevenson: auch dann ≈ 7 Perioden) erklärt das Modell den schnellen Einsatz nicht; der Kern kennt nur den
  gestoßenen Beginn einer Kette.
- Trompete 78 ff am Ende der Kennlinie (§6): der Stimmer muss nach dem Einbau das Ende der Kennlinie mit dem neuen Beginn
  messen.

## 9. Entscheid (Patrik S271, „Alle nach Empfehlung“)

- **LR16 a (neu, ersetzt LR16 a aus S252):** Der Tonbeginn einer Kette ist das Lösen der Zunge: der Blasdruck springt in
  1 ms auf den Druck des Tons, ohne Überschwinger; die Lippe beginnt auf ihrer größten Öffnung im Dauerzustand derselben
  Taste und Stärke, Geschwindigkeit null — die Öffnung stimmt der Stimmer als drei Kurven (pp, mf, ff). Zielgröße ist der
  halbe Hub im Schall in Perioden des Tons; bekannte Abweichung im pp das 2- bis 4-Fache der Messung (Lippe mit einem
  Freiheitsgrad, σ · τ ≈ 0,2). Verworfen: b (Überschwinger, Prämisse gefallen, 3- bis 8-mal langsamer), c (Anfangszustand
  nach Berjamin, überdreht, unbelegt, verschiebt Ton und Pegel an zwei Tasten), d (nur Drucksprung, −30 %). Kipppunkt:
  eine Quelle zeigt gestoßene Einsätze mit über mehrere Perioden aufschwingender Lippe (dann d), oder eine Lippe mit zwei
  Freiheitsgraden bringt σ · τ deutlich über 1.
- **LR16-1 a:** Der Faktor für pp bleibt 1,25 · S, endgültig (schließt die Vormerkung aus LR14 a); das langsamere
  pp-Einschwingen ist bekannte Abweichung nach LR16 a. Verworfen: 1,5 · S und 1,75 · S (erreichen die Messung nicht,
  kosten 1,7–5,8 dB Dynamik, die schon fehlt). Kipppunkt: Spieler blasen im pp gemessen deutlich über der Einsatzschwelle.

## 10. Folgen für den Einbau (nach dem Entscheid, nicht hier)

- Kern: Anstieg `attackTime` Vorgabe 1 ms; am Beginn jeder Kette (nicht an Gliedern eines Legatos) y = y_max der Taste bei
  der Stärke, v = 0.
- Stimmer (34m-7d): drei neue gestimmte Kurven der größten Öffnung (y_max / H0 bei pp, mf, ff), aus den Läufen, die er
  ohnehin rechnet; Schwelle und Ende der Kennlinie mit dem neuen Beginn neu.
- `werte/blech_ic.txt` neu schreiben (alle Abdrücke ändern sich), Messfall 34m-7f mit der Einschwingzeit je Gruppe in
  Perioden als Zielgröße, Wächter auf die Werte aus §5.
