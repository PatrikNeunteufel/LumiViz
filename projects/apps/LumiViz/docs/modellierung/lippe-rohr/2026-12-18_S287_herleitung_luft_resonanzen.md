# Herleitung 34m-10g-2a: Luft in der gespielten Bohrung und Resonanzen gegen die Ziele (Klasse 7)

> **Sitzung:** LumiViz_Session287 (2026-12-18), Fable 5.2, eigene Sitzung mit Patriks Freigabe für diesen Teilschritt  
> **Auftrag:** Teilschritt 34m-10g-2a (Konzept §6, nach LB1-2 a): mit welcher Luft ist die gespielte Bohrung anzusetzen,
> wie liegen die Resonanzen der Bohrungen von Trompete und Alphorn zu den Zielen, wie viele Tasten kommen mit zwei
> Schwingungen der Lippe auf ±10 Cent; Vorlage  
> **Befund davor:** [2026-12-18_S286_herleitung_lippe_biegung.md](2026-12-18_S286_herleitung_lippe_biegung.md) §7a  
> **Proben:** Messfall `LUMIVIZ_34M10G_MEASUREMENT` (in `tests/unit/UnitTests/test_InstrumentModelsBlech.cpp`) mit den neuen
> Variablen `LUMIVIZ_34M10G_AIR=<°C>`, `…_STIMMZUG=<m>`, `…_NURSPITZEN=1`; Ergebnisse `proben/2026-12-18_S287_luft_*.md`,
> Auswerter [proben/2026-12-18_S287_luft_messfall_auswertung.py](proben/2026-12-18_S287_luft_messfall_auswertung.py)  
> **Quellen (PDFs unter `…\cmake\quellen\lippe-rohr\`; am Seitenbild gelesen, wo nicht anders vermerkt):** Boutin, Smith &
> Wolfe 2013 (SMAC, S. 3), 2015 (JASA 137, S. 1198), 2020 (JASA 147, S. 4134); Velut 2016 (Dissertation, S. 117);
> Fréour u. a. 2020 (hal-03094997, Z. 102, Textebene); Petiot u. a. 2023 (FA2023, S. 377, Textebene); Newton u. a. 2014
> (FA2014, S. 6); Braden 2006 (Anhang D, S. 148); Harrison-Harsley 2018 (Tab. 2.4, S. 30; Abb. 4.15 / 4.16)  
> **Stand:** entschieden (LF1 a, LF2 a) und gebaut: die Luft je Instrument ist durchgereicht, mit der Vorgabe 20 °C Bit
> für Bit wie vorher (§7); die Werte der gespielten Bohrung kommen mit Rechenfassung 4 in 34m-10g-3.

## 1. Ergebnis in Kürze

1. **Die Lücke hat eine einfache Ursache.** Der Stimmzug der Trompete (58,1 mm, LR22 a) und die Länge des Alphorns
   (3,422 m, LR19 a / LR11-2 a) sind in S252 / S274 **am gespielten Ton der Lippe mit einer Schwingung** gestellt worden.
   Diese Lippe spielt 50 … 130 Cent über der Resonanz; damit ihr Ton auf der Taste lag, wurden die Bohrungen so lang
   gemacht, dass ihre Resonanzen entsprechend weit unter den Zielen liegen. Mit 58,1 mm liegt die Trompete des Kerns
   36 … 59 Cent unter der gemessenen Impedanz desselben Instruments (Harrison-Harsley 2018 Abb. 4.16), die nach LR22 a
   die Zielgröße ist.
2. **Die Luft.** In einer gespielten Bohrung steigen Temperatur, Feuchte und CO₂ zugleich; CO₂ senkt die
   Schallgeschwindigkeit, die beiden anderen heben sie. Gemessen an der Posaune (Boutin u. a. 2013): nach 3 s / 10 s
   Spielen liegen die Resonanzen 0,48 % / 0,62 % **unter** denen der trockenen Bohrung bei Raumluft 26,8 °C, nach 4 min
   wieder auf ihr (+0,02 %). Als trockene Luft gerechnet sind das 25,0 °C (10 s) bis 28,8 °C (4 min). Die Literatur zur
   Trompete setzt 27 °C an (Fréour u. a. 2020, Petiot u. a. 2023, beide nach Gilbert, Ruiz & Gougeon 2006) oder das
   Mittel aus Raum und Atem (Velut 2016). Die beiden Quellen der Bohrungen des Kerns (Braden 2006, Harrison-Harsley
   2018) rechnen selbst mit den Konstanten bei 26,85 °C (300 K). 20 °C trocken, wie heute im Kern, ist die Luft eines
   ungespielten Instruments in einem kühlen Raum.
3. **Mit der gemessenen Bohrung und warmer Luft stimmt die Trompete.** Stimmzug 21 mm (damit liegen die Spitzen 2 – 6
   der offenen Bohrung bei 20 °C auf −7 … +9 Cent an der gemessenen Impedanz), Luft 26,85 °C, zwei Schwingungen mit den
   Medianen aus Cullens Tabelle: **bei allen 29 Tasten liegt das Ziel im mf in der stetigen Reichweite der Lippe**; der
   Stimmer stimmt 25 / 25 / 25 (pp / mf / ff) auf ±10 Cent. Die vier übrigen (59 – 62, Griffe 123, 13, 23, 12 am dritten
   Naturton) haben ihre Resonanz 23 … 56 Cent **über** dem Ziel — die bekannte Schärfe der Ventilkombinationen —, die
   Lippe reicht dort bis −250 … −320 Cent hinunter, der Stimmer sucht aber nicht unter der Resonanz (Teilschritt 2d).
   Stand S286 (20 °C, 58,1 mm): 14 / 7 / 5, erreichbar 16.
4. **Das Alphorn** trägt mit 26,85 °C bei unveränderter Länge 18 / 19 / 19 von 20, erreichbar 19; es fehlt der zweite
   Naturton (Taste 42, Resonanz 60 Cent unter dem Ziel, Reichweite endet 15 Cent darunter). Mit 15 mm weniger in Kegel 1
   (3,407 m) sind alle 20 erreichbar. Die drei Tasten 66 / 68 / 70 aus S286 („falsches Register“) tragen mit warmer
   Luft von selbst.
5. **Die Posaune** ist gegen die Luft unempfindlich, weil der Zug stimmt: 33 / 33 / 33 von 35 (S286: 34 / 32 / 32), alle
   35 erreichbar. B♭2 steht in erster Lage 46 Cent über seiner Resonanz — am gemessenen Instrument liegt diese
   Resonanz 40 … 53 Cent unter B♭2 (Boutin u. a. 2013: 113,0 … 113,9 Hz).
6. **a₂ innerhalb von Cullens Bereich (0,81 … 2,0) ändert die Zahl der tragenden Tasten nicht** (Trompete 25 / 25 / 23,
   25 / 25 / 25, 27 / 25 / 25; je 29 erreichbar), wohl aber die Schwelle (B♭4: 1401 / 1184 / 834 Pa) und die
   Reichweite. a₂ ist damit kein Hebel für die Stimmung, sondern für die Schwellen (Teilschritt 2b). Ohne die
   berichtigte Bohrung hilft auch der untere Rand nicht: a₂ = 0,81 bei 20 °C und 58,1 mm gibt 18 / 10 / 7, erreichbar 20.
7. **Der Kipppunkt aus LB1-2 a greift nicht:** die Ziele der Trompete sind mit wärmerer Luft und den Medianen aus
   Cullens Tabelle erreichbar.

## 2. Die Luft in der gespielten Bohrung

### 2.1 Was gemessen ist

**Boutin, Smith & Wolfe 2013** (SMAC, §3 „Temperature and gas effects on the resonances of the bore“, S. 3) messen
die Eingangsimpedanz einer Posaune vor dem Spielen (trocken, mit Raumluft gespült; Raum 26,8 °C, 57 % relative
Feuchte) und innerhalb von 3 s nach 3 s, 10 s, 30 s und 4 min Spielen:

- „after playing for 3 s and 10 s, the peak frequencies decrease in average by 0.48% and 0.62% respectively. Because
  humidity and temperature both increase the speed of sound, we conclude that, in these experiments, increased
  concentration in CO₂ in the bore more than compensates for the increases in temperature and humidity.“
- Nach 30 s (die Spieler atmen zwischen den Tönen) steigen die Frequenzen wieder leicht; nach 4 min: „resonant
  frequencies differed little from the dry, ambient conditions: an average increase of 0.02 %“.
- Wiederholte Messungen an verschiedenen Tagen liegen innerhalb 0,26 % (Standardabweichung 0,09 %).
- Die Spitzen 2 – 4 in erster Lage liegen bei 113,0 – 113,9 / 170,9 – 172,1 / 227,7 – 229,4 Hz.

**Boutin u. a. 2015** (S. 1198): „the combined effect of variations in composition and temperature after playing for
several seconds is modest: it appears that the flattening effect of increased CO₂ is compensated to a large extent by
the sharpening effect of temperature and humidity“. **Boutin u. a. 2020** (S. 4134) rechnen deshalb mit der Impedanz
„after the instrument, initially at ambient temperature and flushed with dry air, had played a sustained note for
10 s“; Labor 26,3 ± 0,3 °C, 55 ± 6 %.

**Newton u. a. 2014** (S. 6): die Impedanz unmittelbar vor und nach einem Lauf mit Lippen unterscheidet sich um rund
10 Cent.

**Velut 2016** (§11.2, S. 117) vergleicht gespielte Töne einer Trompete mit den Resonanzen und rechnet die gemessene
Impedanz auf die Luft im Instrument um: Dehnung der Frequenzachse um √(T₂/T₁), T₂ „supposée uniforme sur toute la
longueur de l’instrument [Gilbert et al., 2006] et égale à la moyenne entre la température ambiante et la température
de l’air soufflé par le musicien“. Ergebnis dort: der gespielte Ton liegt **über** der Resonanz, um 35 Cent am
notierten E4 (Ventile 1 + 2) und um 15 Cent am notierten G4 (offen).

**Fréour u. a. 2020** (Z. 102) und **Petiot u. a. 2023** (S. 377): „the frequency axis corrected to 27 °C, an
estimate of the temperature inside the instrument“ (nach Gilbert, Ruiz & Gougeon 2006, CFA Tours; diese Quelle liegt
nicht vor).

### 2.2 Als gleichwertige trockene Luft

Schallgeschwindigkeit eines idealen Gasgemischs (trockene Luft, Wasserdampf, CO₂ an Stelle von O₂), gegen trockene Luft
bei 20 °C:

| Zustand | c | Cent | gleichwertig trocken |
|---|---|---|---|
| trocken, 26,85 °C | 347,2 m/s | +20,0 | 26,85 °C |
| Labor Boutin 2013 (26,8 °C, 57 %) | 348,3 | +25,3 | 28,7 °C |
| 26,8 °C, gesättigt, 4,5 % CO₂ (frische Ausatemluft im kalten Rohr) | 345,0 | +9,2 | 23,1 °C |
| 30 °C, gesättigt, 4,5 % CO₂ | 347,3 | +20,4 | 27,0 °C |
| 30 °C, gesättigt, 2 % CO₂ | 349,5 | +31,7 | 30,9 °C |

Boutins Messung in dieser Skala: trockene Bohrung im Labor +25,3 Cent; nach 10 s Spielen 0,62 % (10,7 Cent) darunter,
also **+14,6 Cent ≙ 25,0 °C trocken**; nach 4 min +25,6 Cent ≙ **28,8 °C trocken**. Dazwischen liegen 27 °C (Fréour,
Petiot) und das Mittel aus Raum (20 – 22 °C) und Atem (rund 34 °C). **26,85 °C trocken** liegt in der Mitte dieser
Spanne (±8 Cent), ist der Bezugspunkt der Konstanten nach Benade / Keefe und der Wert, mit dem Braden 2006 (Posaune,
LR7 a) und Harrison-Harsley 2018 (Trompete, LR22 a) ihre Bohrungen rechnen:

| Größe | 26,85 °C (Harrison-Harsley Tab. 2.4, ΔT = 0) | heute im Kern (`core_models::Air`, 20 °C) |
|---|---|---|
| Schallgeschwindigkeit c | 347,23 m/s | 343,2 |
| Dichte ρ | 1,1769 kg/m³ | 1,2041 |
| Zähigkeit η | 1,846 · 10⁻⁵ Pa·s | 1,8205 · 10⁻⁵ |
| Verhältnis der Wärmen γ | 1,4017 | 1,4 |
| Prandtl-Zahl | 0,8410² = 0,7073 | 0,71 |

(Bradens Gl. D.1 druckt für c den Beiwert 0,001166 je Kelvin, Harrison-Harsley 0,00166; richtig ist 1 / (2 · 300 K) =
0,00167. Bei ΔT = 0 spielt er keine Rolle.)

Die Temperatur ist in Wahrheit nicht gleichmäßig (am Mundstück wärmer, am Becher Raumluft) und hängt von Spieldauer und
Raum ab; für Alphorn (3,4 m Holz, im Freien gespielt) und Trompete ist nichts gemessen. Die Spanne der Messung an der
Posaune (25,0 … 28,8 °C) entspricht ±7 Cent — kleiner als die Reichweite der Lippe und kleiner als das, was ein Spieler
am Stimmzug ausgleicht.

### 2.3 Wo der Kern die Luft setzt, und was eine andere Luft mitzieht

`lumi::core_models::Air` (`InstrumentModels/common/Tube.hpp` Z. 49) trägt fünf Werte mit Vorgabe 20 °C. Alle Bausteine der
Bohrung nehmen sie als Argument mit Vorgabe `{}` (`chainMatrix`, `inputImpedance`, `inputTerm`,
`fixedLoopFiltersPerLength`, `WaveLoop`, `polesFromTransfer`, `RadiationPerFlow`). Niemand übergibt heute eine
andere; fest eingebaut ist die Vorgabe an diesen Stellen:

| Stelle | was |
|---|---|
| `brass/Brass.cpp` `simulate` (Z. 131) | Schleife, Strömung am Spalt √(2Δp/ρ), Nachgiebigkeit des Mundraums V/(ρc²), Strahlrauschen |
| `brass/Brass.cpp` `prepareAt` (Z. 700) | Eingangsglied, Schleifenfilter, Pole und Ausgang des Alphorns |
| `brass/Brass.cpp` `registerPeaks` (Z. 663), `impedanceInCore` (über die Vorgabe von `loopImpedance`) | Analyse |
| `brass/Brass.cpp` `partialAt` (Z. 547) | Teilton aus Grundton und Zug (`Air{}.schall`) |
| `brass/Defaults.cpp` Z. 177 | Ventillängen der Trompete aus L = 343,2 / (2 · 116,54 Hz) |
| `InstrumentMeasure/BlowingThreshold.cpp` Z. 151, 173, 270 | Raster der Impedanz, Schwelle (ρ), Schleife der Messung |
| `InstrumentMeasure/BrassTuning.cpp` Z. 426 | Nachstellen des Zugs aus der wirksamen Länge |

Außerhalb der Klasse 7 benutzt kein Kern diese Bausteine (`gemeinsam/Rohr` hat heute nur das Blech als Nutzer); die
Luft gehört deshalb an das Instrument (`BrassPerformance`), nicht in die Vorgabe der Struktur.

Was eine wärmere Luft bewirkt (26,85 °C gegen 20 °C):

- **Resonanzen aller Bohrungen +20,2 Cent** (c +1,17 %). Das ist die ganze hörbare Wirkung.
- Wellenwiderstand ρc/S −1,2 % (Schwelle und Pegel unter 0,1 dB), Wandverluste +2 % (Güte der Spitzen −2 %), Strömung am
  Spalt +1,2 %, Abstrahlung (ka) −1,2 %; Nachgiebigkeit des Mundraums und Schmettern hängen an ρc² = γ·p₀ und bleiben.
- **Stimmung der Bohrungen:** Stimmzug der Trompete und Länge des Alphorns sind auf 20 °C und die alte Lippe gestellt
  (§3) und müssen ohnehin neu. Die Posaune stimmt der Zug.
- **Ventillängen der Trompete:** bleiben 2 / 1 / 3 Halbtöne der wirksamen Länge, gerechnet mit der Luft des
  Instruments (sonst wären die Ventile 20 Cent zu kurz gegen die offene Bohrung).
- **`naturalFundamentalHz` des Alphorns (LR10 a, Fis1 = 46,249 Hz)** ist ein Ziel, keine Eigenschaft der Luft, und bleibt.
- Alle gestimmten Kurven, Abdrücke, Bezüge und Dateien der drei Instrumente (ohnehin Gegenstand von 34m-10g-3).

## 3. Die Resonanzen gegen die Ziele

### 3.1 Trompete: der Stimmzug war am Ton der alten Lippe gestellt

Herleitung S250 §10.1 (LR22 a): die Bohrung aus Abb. 4.15 (1,3813 m) rechnet 22 … 36 Cent über der gemessenen
Impedanz aus Abb. 4.16; gestimmt wurde der Stimmzug „im mf am Dauerzustand“ auf 58,1 mm (Bohrung 1,4394 m), weil der
Ton der Lippe mit einer Schwingung im Tal 72 … 104 Cent über dem Ziel lag. 58,1 mm senken die Resonanzen um 71 Cent.
Lage der offenen Spitzen bei 20 °C zur Messung (81,3 / 230,3 / 347,5 / 461,9 / 582,2 / 694,2 / … / 906,5 Hz):

| Spitze (Taste) | gemessen zu n · 116,54 Hz | Kern, Stimmzug 58,1 mm | Kern, Stimmzug 21 mm | 21 mm zur Messung |
|---|---|---|---|---|
| 2 (58) | −21 | −77,2 | −27,5 (229,40 Hz) | −7 |
| 3 (65) | −11 | −53,4 | −10,9 (347,03) | −2 |
| 4 (70) | −16 | −51,9 | −6,9 (464,32) | +9 |
| 5 (74) | −1 | −59,6 | −16,7 (581,70) | −1 |
| 6 (77) | −12 | −52,6 | −10,7 (694,17) | 0 |
| 8 (82) | −49 | −75,2 | −34,7 (913,81) | +14 |

Mit **21 mm** (der Zug rund 10 mm ausgezogen) trifft die Bohrung des Kerns die gemessene Impedanz an den Spitzen 2 – 6
auf −7 … +9 Cent. Bei welcher Temperatur und Zugstellung J. Chick gemessen hat, steht in der Quelle nicht; die Zahl gilt
für eine Messung bei 20 °C und verschiebt sich um 1,2 mm je Kelvin.

Je Taste (Standardgriffe; Cent der nächsten Resonanz zum Ziel, Rohdaten `proben/2026-12-18_S287_luft_spitzen_*.md`):

| Tasten | Naturton | 20 °C, 58,1 mm (heute) | 26,85 °C, 58,1 mm | 26,85 °C, 21 mm |
|---|---|---|---|---|
| 54 – 58 | 2 | −127 … −77 | −106 … −57 | −64 … −7 |
| 59 – 65 | 3 | +3 … −53 | +23 … −33 | +56 … +9 |
| 66 – 70 | 4 | −37 … −54 | −17 … −34 | +18 … +6 |
| 71 – 74 | 5 | −48 … −60 | −28 … −40 | +10 … +2 |
| 75 – 77 | 6 | −44 … −53 | −24 … −33 | +15 … +9 |
| 78 – 82 | 8 | −35 … −75 | −15 … −55 | +19 … −15 |

Innerhalb eines Naturtons liegen die Griffe mit mehr Ventilen höher (die Summe der Ventilzüge ist zu kurz: +11 / +16 /
+30 / +54 Cent an 12 / 23 / 13 / 123, S252), am zweiten Naturton tiefer (der längere Zylinder zieht die zweite
Resonanz nach unten). Die Spanne über alle Tasten (rund 120 Cent) ist eine Eigenschaft der Bohrung mit Ventilen und
ändert sich mit Luft und Stimmzug nicht; beide verschieben nur alle Tasten gemeinsam.

### 3.2 Alphorn

Die Länge ist nach LR19 a „im mf an der Mitte des klingenden Bereichs“ gestimmt (Kegel mal 0,9933) und nach LR11-2 a
in Kegel 1 auf Fis verlängert (3,422 m ohne Mundstück), beides mit der Lippe mit einer Schwingung. Die Resonanzen zum
Ziel n · Fis1:

| Naturton (Taste) | 20 °C (heute) | 26,85 °C | 26,85 °C, Kegel 1 −15 mm (3,407 m) |
|---|---|---|---|
| 2 (42) | −80 | −60 | −52 |
| 3 (49) | −45 | −25 | −15 |
| 4 (54) | −23 | −3 | +5 |
| 5 – 7 (58, 61, 64) | 0 … +4 | +20 … +24 | +28 … +31 |
| 8 – 10 (66, 68, 70) | −3 … −19 | +17 … +1 | +23 … +8 |
| 11 – 16 (72 – 78) | −27 … −41 | −7 … −21 | −1 … −14 |
| 17 – 21 (79 – 83) | −21 … −2 | −1 … +18 | +8 … +26 |

Die Reihe ist nicht harmonisch: der zweite Naturton liegt 80 Cent tiefer als der fünfte. Das ist die Form der Bohrung
(Marcinnò u. a. 2026 Horn 3 mit Schneiders Mundstück), nicht die Luft.

### 3.3 Der gespielte Ton zur Resonanz: Messung gegen Modell

| | gemessen | eine Schwingung (heute) | zwei Schwingungen (Mediane Cullen) |
|---|---|---|---|
| Trompete, Ton über der Resonanz | +15 (G4 notiert, offen), +35 (E4 notiert, 1 + 2) — Velut 2016 | +53 (G4), +35 (E4) am Ziel; über alle Tasten bis +127 | Reichweite im mf bis +47 (G4) / +37 (E4) über und bis −250 unter der Resonanz (Lauf 26,85 °C, 37 mm) |
| Posaune B♭2, Ton über der Resonanz | 114,8 Hz gespielt (Boutin 2020 Abb. 3) gegen Spitze 113,0 … 113,9 Hz (Boutin 2013): +14 … +27; Sollton +40 … +53 | +237 (der Zug stellt die Spitze dorthin) | +46 in erster Lage |

Mit einer Schwingung liegt der Ton zwei- bis viermal so weit über der Resonanz wie gemessen; deshalb mussten die
Bohrungen länger werden als das Instrument. Mit zwei Schwingungen liegt der gemessene Abstand in der Reichweite.

## 4. Nachgerechnet: Tasten auf ±10 Cent

Messfall wie in S286 (`brassTuning` aus der Vorlage mit a₂ = 1,1, f₂/f₁ = 1,18, Q₂ = 1,2 · Q; dann je Taste der Ton
über den Weg der App). Zwei Zahlen je Lauf: **gestimmt** = Tasten, die der heutige Stimmer auf ±10 Cent bringt
(pp / mf / ff); **erreichbar** = Tasten, deren Ziel im mf in der stetigen Reichweite der Linie *lip* liegt (von Versatz 0
aus ohne Lücke und ohne Sprung über 60 Cent). Die zweite Zahl hängt nicht davon ab, ob der Stimmer die Stelle findet
(Teilschritt 2d).

**Die Probe.** Wärmere Luft ist im Messfall als gleichwertig kürzere Bohrung gerechnet (alle Längen mal √(293,15 K / T),
Radien unverändert): die Resonanzen liegen wie mit c(T) (nachgemessen: +20,2 Cent an jeder Taste). Nicht nachgebildet
sind ρc −1,2 % und die Wandverluste +2 %. Für Trompete und Alphorn sind Luft und Länge damit **derselbe Hebel**: 26,85 °C
mit Stimmzug 21 mm rechnet in der Probe genau wie 20 °C mit Stimmzug 4,9 mm. Die Tastenzahlen entscheiden deshalb über
die Lage der Resonanzen, nicht über die Temperatur; über die Temperatur entscheiden §2 und die Frage, welche Länge das
Instrument dann hat.

### 4.1 Trompete (29 Tasten)

| Lauf | Spitze zum Ziel (Median, Spanne) | gestimmt pp / mf / ff | erreichbar (mf) | nicht erreichbar | Pegel über die tragenden, mf |
|---|---|---|---|---|---|
| eine Schwingung, 20 °C, 58,1 mm (heute) | −53 (−127 … +3) | 28 / 28 / 29 | 29 | – | 14,1 dB(A) |
| zwei, 20 °C, 58,1 mm (S286) | −49 | 14 / 7 / 5 | 16 | 54, 55, 65 – 69, 71 – 75, 78 | 21,8 |
| zwei, 26,85 °C, 58,1 mm | −32 (−106 … +23) | 15 / 12 / 12 | 23 | 71 – 73 (enden 12 … 21 Cent unter dem Ziel); 75 – 77 (Register, 2d) | 21,1 |
| zwei, 26,85 °C, 37 mm | −5 (−82 … +42) | 21 / 21 / 20 | 23 | 71, 73 – 77 (Register, 2d) | 20,7 |
| zwei, 26,85 °C, 29 mm | 0 (−73 … +49) | 24 / 23 / 22 | 26 | 72 – 74 (Register, 2d) | 21,5 |
| **zwei, 26,85 °C, 21 mm** | +9 (−64 … +56) | **25 / 25 / 25** | **29** | – | 23,1 |

- Bei 21 mm sind nur 59 – 62 nicht gestimmt: ihr Ton steht 12 … 55 Cent über dem Ziel an der Resonanz, die Reichweite
  geht bis −320 Cent hinunter. Der Stimmer sucht das Kennfeld „vom Ort bis zum Tal“ ab; mit zwei Schwingungen liegt das
  Tal der Schwelle am Rand des Suchfensters (70 … 100 Cent über dem Ziel, unabhängig vom Stimmzug), und Stellen unter der
  Resonanz kommen nicht vor. Dieselbe Ursache hat „Register“ in der Tafel: `nearestValley` wählt nach dem Tal, das mit
  zwei Schwingungen nichts mehr über die Lage des Naturtons sagt (bei 37 mm an 71, 73 – 77 der Naturton darunter).
  Das gehört zu 2d; die Zahl „erreichbar“ zeigt, dass die Lippe selbst es kann.
- Schwelle (mf-Lippe) an B♭3 / B♭4 / B♭5: eine Schwingung (heute) 956 / 2518 / 4604 Pa; zwei Schwingungen bei 20 °C und
  58,1 mm 459 / 1170 / 3096 Pa, bei 26,85 °C und 21 mm 466 / 1184 / 3200 Pa. Die Luft ändert sie nicht merklich, die
  zweite Schwingung halbiert sie (2b).
- Pegel im mf über die tragenden Tasten: 14 dB(A) mit einer, 21 … 23 dB(A) mit zwei Schwingungen, gleich bei jeder Luft
  und jedem Stimmzug — das ist die Lippe mit dem Blasdruck nach LR14 a (2b / 2c), nicht die Bohrung.
- Neben den Teiltönen über −40 dB: bei 20 °C sieben Fälle im pp (71 – 77), bei 26,85 °C und 58,1 mm drei, ab 37 mm keiner.

### 4.2 Alphorn (20 Tasten)

| Lauf | Spitze zum Ziel (Median, Spanne) | gestimmt pp / mf / ff | erreichbar (mf) | nicht erreichbar |
|---|---|---|---|---|
| eine Schwingung, 20 °C (heute) | −19 (−80 … +4) | 20 / 20 / 20 | 20 | – |
| zwei, 20 °C (S286) | −19 | 13 / 14 / 14 | 17 | 42, 49, 54 (enden 11 … 33 Cent unter dem Ziel); 66, 68, 70 im Register darunter |
| zwei, 26,85 °C, Länge unverändert (3,422 m) | +1 (−60 … +24) | 18 / 19 / 19 | 19 | 42 (endet 15 Cent darunter) |
| zwei, 26,85 °C, Kegel 1 −15 mm (3,407 m) | +8 (−52 … +31) | 17 / 18 / 19 | 20 | – |

- Der zweite Naturton (42) bleibt die Grenze: seine Resonanz liegt 52 … 60 Cent unter dem Ziel, die Lippe reicht im mf
  45 Cent über die Resonanz. Bei 3,407 m ist er erreichbar (Reichweite bis −7 Cent), gestimmt −10 / −23 / −30.
- 83 im pp (−40) und 82 / 83 an einzelnen Stärken: Schwelle 13 … 18 kPa — der Blasdruck (2c).
- Pegel im mf über die tragenden: 35 dB(A) mit einer, 41 … 45 dB(A) mit zwei Schwingungen (LA1-1 a führt heute 27,0 LU
  als bekannte Abweichung) — 2b / 2c.

### 4.3 Posaune (35 Tasten)

| Lauf | gestimmt pp / mf / ff | erreichbar (mf) | Zusatz am Zug B♭2 / F3 / B♭3 / D4 / F4 | B♭2: Ton über der Resonanz |
|---|---|---|---|---|
| eine Schwingung, 20 °C (heute) | 35 / 35 / 35 | 35 | 0,249 / 0,201 / 0,142 / 0,107 / 0,134 m | +237 |
| zwei, 20 °C (S286) | 34 / 32 / 32 | 34 (nicht: 34) | 0,000 / 0,028 / 0,028 / 0,017 / 0,056 | +67 |
| zwei, 26,85 °C | 33 / 33 / 33 | 35 | 0,000 / 0,063 / 0,063 / 0,049 / 0,090 | +46 |

- Mit warmer Luft spricht der Pedalton (34) an (−36 … −41 Cent, Lippe reicht hin); 44 neu daneben, 43 / 45 tragen —
  die Kanten bleiben Sache von 2d.
- Die Töne der ersten Lage stehen mit warmer Luft 3 … 4,5 cm Zug (Zusatz 0,05 … 0,09 m Rohr) draußen. Am gemessenen
  Instrument (Boutin: Stimmzug 18 mm ausgezogen, also 36 mm Rohr) wäre das die erste Lage; die Bohrung nach Braden trägt
  keinen ausgezogenen Stimmzug. Für den Klang ist das gleich, der Zug gleicht es aus.

## 5. Die Rolle von a₂ in Cullens Bereich

Trompete bei 26,85 °C, Stimmzug 21 mm (f₂/f₁ = 1,18, Q₂ = 1,2 · Q):

| a₂ | gestimmt pp / mf / ff | erreichbar | Schwelle B♭3 / B♭4 / B♭5 | Reichweite zum Ziel im mf an 65 / 72 / 79 |
|---|---|---|---|---|
| 0,81 | 25 / 25 / 23 | 29 | 520 / 1401 / 3670 Pa | −290 … +61 / −149 … +29 / −16 … +83 |
| 1,1 (Median) | 25 / 25 / 25 | 29 | 466 / 1184 / 3200 Pa | −306 … +49 / −163 … +19 / −26 … +70 |
| 2,0 | 27 / 25 / 25 | 29 | 313 / 834 / 2351 Pa | −94 … +47 / −151 … +10 / −34 … +65 |

- Kleineres a₂: höhere Schwelle (näher an der Lippe mit einer Schwingung), mehr Reichweite nach oben; größeres a₂:
  Schwelle auf 60 %, weniger Reichweite nach oben.
- An der zu langen Bohrung hebt a₂ = 0,81 den Ton weiter über die Resonanz, aber nicht weit genug:

  | Trompete, a₂ = 0,81 | gestimmt pp / mf / ff | erreichbar |
  |---|---|---|
  | 20 °C, 58,1 mm | 18 / 10 / 7 (a₂ = 1,1: 14 / 7 / 5) | 20 (16) |
  | 26,85 °C, 58,1 mm | 23 / 17 / 14 (15 / 12 / 12) | 27 (23) |
  | 26,85 °C, 37 mm | 20 / 19 / 18 (21 / 21 / 20) | 22 (23) |
  | 26,85 °C, 21 mm | 25 / 25 / 23 (25 / 25 / 25) | 29 (29) |

- Alphorn bei 26,85 °C, Länge unverändert: a₂ = 0,81 gibt 17 / 18 / 18 (erreichbar 19; der zweite Naturton reicht
  jetzt bis −7 Cent, dafür fällt 54 im Register daneben), a₂ = 2,0 gibt 16 / 18 / 19 (erreichbar 18; der zweite Naturton
  endet 22 Cent unter dem Ziel). Schwelle am sechsten Naturton (61): 312 / 255 / 173 Pa für a₂ = 0,81 / 1,1 / 2,0.
- Für die Stimmung zählt also die Lage der Resonanzen; a₂ verschiebt innerhalb seines Bereichs den Ton um 10 … 20 Cent
  und die Schwelle um den Faktor 1,7. Der Wert gehört zu 2b (Schwellen gegen Gilbert u. a. 2018 und Doc u. a. 2023).

## 6. Was offen bleibt und Hinweise für 2b – 2d

- **2b (Lippenwerte):** Schwelle und Pegel über den Umfang hängen an der Lippe, nicht an der Luft: Trompete 21 … 23
  statt 14 dB(A) im mf über den Umfang, Alphorn 41 … 45 statt 35. a₂ stellt die Schwelle um den Faktor 1,7 über seinen
  Bereich. Die Trompete des Kerns trägt ein flaches Lead-Mundstück (Kelly Screamer), Doc misst mit Bach 1½C (S252).
- **2c (Blasdruck):** Alphorn 82 / 83 mit Schwellen von 13 … 18 kPa.
- **2d (Stimmer):** (1) `nearestValley` und das Suchfenster „vom Ort bis zum Tal“ taugen mit zwei Schwingungen nicht:
  das Tal liegt am Rand des Fensters. Das Register sollte aus der Resonanz der Taste folgen (Griff bzw. Naturton sind
  vorgegeben), das Feld um die Resonanz liegen und **beide Seiten** absuchen. (2) Ventilkombinationen am dritten
  Naturton (59 – 62) brauchen Stellen 12 … 55 Cent unter der Resonanz. (3) Posaune 44, Pedalton 34.
- **Stimmzug der Posaune:** eine feste Länge von rund 36 mm Rohr (Boutin: 18 mm ausgezogen) brächte die erste Lage auf
  Zug 0 … 2,7 cm; ohne Wirkung auf den Klang, nur auf die Bedeutung der Zuglage. Nicht Teil dieser Vorlage.
- **Nicht nachgerechnet:** die Luft als echte `Air` im Kern (ρc, Verluste) statt als Länge — folgt mit dem Bau und
  wird am Messfall gegen die Probe verglichen; Temperaturverlauf längs der Bohrung; eine eigene Messung an Trompete oder
  Alphorn gibt es in den vorliegenden Quellen nicht (Gilbert, Ruiz & Gougeon 2006 liegt nicht vor).

## 7. Entscheide und Bau (S287)

- **LF1 a** (Patrik): die Luft in der gespielten Bohrung der Klasse 7 ist trockene Luft bei 26,85 °C mit den Werten
  aus §2.2, ein Wert des Instruments; die Ventillängen der Trompete rechnen mit ihr. Verworfen: b (20 °C bleibt,
  Ausgleich über die Länge), c (Gemisch aus drei Werten).
- **LF2 a** (Patrik; ändert LR22 a): Stimmzug der Trompete an der gemessenen Impedanz, 21 mm; Länge des Alphorns nach
  dem Kriterium von LR19 a in 34m-10g-3 neu, in der Herstellerspanne 3,40–3,47 m mit erreichbarem zweitem Naturton;
  Posaune unverändert. Verworfen: b (am gespielten Ton stellen), c (Bohrungen bleiben).
- Wortlaut, Zielgrößen und Kipppunkte: Konzept `docs/audio/Instrumente_IC_Konzept.md` §6 (34m-10g-2a).

**Gebaut:** `gemeinsam/Rohr` `airAt(celsius)`; `BrassPerformance::air` (Vorgabe 20 °C) in Kern, Analyse und Stimmer statt
der fest eingebauten Vorgabe (alle Stellen aus §2.3); `trumpetSmithWatkins(tuningSlideM)`, `alphorn(kegel1M)`. Die Werte
26,85 °C und 21 mm stehen noch in keiner Vorgabe: die Lippe mit einer Schwingung erreicht an der berichtigten Bohrung
ihre Ziele nicht, sie kommen deshalb zusammen mit der zweiten Schwingung (Rechenfassung 4, 34m-10g-3).

**Gegenprobe echte Luft gegen die Längen-Probe** (Messfall mit `LUMIVIZ_34M10G_AIR=26.85` als `BrassPerformance::air`;
Rohdaten `proben/2026-12-18_S287_luft_echt_*.md`; die Probe von vorher mit `LUMIVIZ_34M10G_AIR_AS_LENGTH=1`):

| | Längen-Probe (§4) | echte Luft |
|---|---|---|
| Resonanzen der offenen Trompete und des Alphorns | +20,2 Cent | 0,0 … +0,5 Cent darüber (c 347,23 statt 347,19 m/s) |
| Resonanzen der Trompete mit Ventilen | wie offen | 1,9 … 6,3 Cent tiefer (Griff 2 … 123): die Ventile rechnen nach LF1 a mit der Luft des Instruments und sind 1,17 % länger |
| Trompete, 21 mm: gestimmt · erreichbar | 25 / 25 / 25 · 29 | 25 / 24 / 24 · 28 (72: der Stimmer wählt das Register darunter, 2d) |
| Trompete, Schwelle B♭3 / B♭4 / B♭5 | 466 / 1184 / 3200 Pa | 439 / 1190 / 3205 Pa |
| Trompete, Spitze zum Ziel | +9 (−64 … +56) | +9 (−70 … +50) |
| Alphorn: gestimmt · erreichbar | 18 / 19 / 19 · 19 | 18 / 19 / 19 · 19 |
| Posaune: gestimmt · erreichbar | 33 / 33 / 33 · 35 | 33 / 33 / 34 · 35 |

Die Probe trägt: an den offenen Bohrungen unter einem halben Cent; die Ventilkombinationen liegen mit der Regel aus
LF1 a 2 … 6 Cent weniger zu hoch (Griff 123: +50 statt +56). Der eine Unterschied in der Zahl der Tasten (72) ist die
Wahl des Registers im Stimmer, nicht die Luft.
