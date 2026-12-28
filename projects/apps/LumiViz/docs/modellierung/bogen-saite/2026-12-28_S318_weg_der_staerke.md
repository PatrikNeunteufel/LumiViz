# Bogenführung: der Weg der Stärke (36-6)

> **Datum:** 2026-12-28 (Session 318, Fable 5.2)  
> **Stand:** hergeleitet und an jeder dritten Taste gerechnet; **BO18 a entschieden** (Patrik S318, §6)  
> **Programme:** `proben/2026-12-28_S318_weg.cpp` (Bau `…_S318_weg_bau.bat <ordner>`); Laufskripte und Ergebnisse lokal unter
> `.claude/handover/s318/` (`weg.py`, `p2_raster.py`, `p4_weg.py`, `p5_weg.py`, `p4_aus.py`, `p4_<lauf>.json`)

## 1 Frage

Mit welchen Werten von Abstand zum Steg, Bogengeschwindigkeit und Bogenkraft spielt der Kern `bowedString` die fünf Stärken pp, p, mf,
f, ff (F-3 a: Expression ist ein Weg durch diese drei Größen)? Fertig ist 36-6, wenn jede Taste bei fünf Stärken Helmholtz spielt und
die Dynamik zu 36-2 passt (BO3-1 a: pp nach ff 14 bis 27 LU, Ziel rund 20).

## 2 Was gemessen ist

**Violine — Askenfelt 1988** (STL-QPSR 1/1988, zwei Spieler, leere G-Saite, Seiten am Bild gelesen):

| Aussage | Stelle |
|---|---|
| Der Abstand trägt die Stärke: er halbiert sich je +6 dB; die Geschwindigkeit bleibt bei ganzen Noten fast gleich (0,2 bis 0,3 m/s) | S. 15, 18, Abb. 4a, 4b |
| Die Kraft steigt um das Dreifache je +6 dB (piano rund 0,5 N, forte rund 2 N) | S. 18, Abb. 4d |
| Die Spieler halten über den ganzen Bereich einen gleichen Sicherheitsfaktor über der kleinsten Bogenkraft | S. 18–19, Abb. 4e |
| Tonleiter auf der G-Saite: Abstand 20 mm (leer) → 10 mm (Oktave), also derselbe Bruchteil der freien Länge; so lehren es Flesch, Galamian, Trendelenburg | S. 20 |
| Crescendo pp → ff in einem Strich: Abstand von rund 35 mm halbiert, Geschwindigkeit verdreifacht bis 0,3 m/s, Kraft bis rund 2,5 N; Spanne 20 dB, in der zweiten Fassung 25 dB (13 dB aus dem Abstand, 12 dB aus der Geschwindigkeit) | S. 21–22, Abb. 5 |
| Üblich: forte 10–20 mm, mezzoforte 20–30 mm, piano 30–50 mm; Geschwindigkeit 0,2–0,4 m/s | S. 28 (bs01) |

**Cello:** Abstand im Mittel 5,89 cm (β ≈ 0,085) bei 0,166 m/s, nach Tempo, nicht nach Stärke (Chudy u. a. 2013, aus dem IC-Bericht,
nicht am PDF gelesen); Geschwindigkeit p ≈ 0,10–0,16 und mf ≈ 0,18–0,25 m/s an einem Spieler (bs23); Kraft beim Ansatz 1,15–3,5 N
als „üblich“ genannt, nicht gemessen (Lampis u. a. 2024). **Viola, Kontrabass:** nichts (bs23).

## 3 Das Modell gegen die Messung (Violine, leere G-Saite, 0,25 m/s)

| Abstand | kleinste Helmholtz-Kraft des Modells | Askenfelt | Verhältnis |
|---|---|---|---|
| 40 mm | 0,24 N | 0,5 N | 2,1 |
| 30 mm | 0,49 N | 1 N | 2,0 |
| 20 mm | 0,78 N | 2 N | 2,6 |

Das Modell (Reibung BO6 a, Saite BO10 a, Körper BO11 a, Finger BO17 a) zeigt denselben Gang wie die Messung, rund das Dreifache je
Halbierung des Abstands. Der Grundton der Stegkraft folgt v / β auf 0,1 dB (−15,1 / −7,0 / −1,0 / +8,6 dB bei v / β = 0,78 / 2,04 /
4,09 / 12,3 m/s). Daraus: **v / β ist das Maß der Stärke, die Kraft ist das Doppelte der kleinsten Helmholtz-Kraft.**

## 4 Was das Raster zeigt (acht Tasten, 8 Abstände × 6 Geschwindigkeiten × 25 Kräfte)

- **Violine:** Fenster der Kraft Faktor 4 bis 8 breit von β = 1/6,5 bis 1/20.
- **Tiefe Saiten:** an Cello C und Kontrabass E öffnen sich die Fenster erst in Läufen von 3 s (Einschwingen 0,3 bis 1 s bei einem
  Ansatz mit 1 m/s² aus der Ruhe). Cello C bei β = 1/10 und 0,25 m/s: 1,6 bis 4 N.
- **Enge Abstände an tiefen Saiten** verlangen Kräfte über 6 N (Cello C ab β = 1/16) oder halten nicht (Kontrabass E ab 1/16). Der Weg
  der Violine lässt sich nicht unverändert übertragen.
- **Bei großem Abstand** heben sich die Teiltöne um 1/β um rund 10 dB über den Sägezahn (Wellen zwischen Bogen und Steg); bei
  β = 1/n fehlt der n-te Teilton.

## 5 Drei Fassungen an allen Saiten

Jede dritte Taste jeder Saite und die höchste (BO9 a), 150 Tasten, fünf Stärken, 750 Fälle. „Hält“: Anteil der Perioden mit genau
einer Gleitphase über 0,9, Hüllkurve des Grundtons ruhig, und die Kraft hat nach unten den Faktor 2, nach oben mindestens √2 Luft.
Kraftgrenzen (gesetzt): Violine 3 N, Viola 3,5 N, Cello 4 N, Kontrabass 8 N; Geschwindigkeit höchstens 1 m/s.

| | a | b | c |
|---|---|---|---|
| v / β je Stärke | 0,8 · 1,5 · 2,5 · 4,3 · 7,0 m/s | wie a | wie a |
| Abstand β des Wegs | 1/8 · 1/10 · 1/12,5 · 1/16 · 1/20 | 1/7,5 · 1/9,5 · 1/12,5 · 1/15,5 · 1/19,5 | fest 1/10,5 |
| hält der Weg nicht | nächstgrößerer Abstand, mehr Geschwindigkeit | wie a; an der Kraftgrenze √2 statt 2 über der Mindestkraft | — |
| hält gesamt | 681 von 750 | **690 von 750** | 471 von 750 |

Haltende Tasten je Stärke (pp · p · mf · f · ff):

| Instrument | b | c |
|---|---|---|
| Violine (38) | 38 · 38 · 38 · 35 · 30 | 28 · 29 · 29 · 31 · 0 |
| Viola (37) | 37 · 37 · 37 · 35 · 26 | 27 · 31 · 30 · 30 · 0 |
| Cello (37) | 37 · 37 · 36 · 36 · 27 | 36 · 34 · 34 · 31 · 1 |
| Kontrabass (38) | 38 · 38 · 38 · 34 · 17 | 29 · 25 · 23 · 18 · 4 |

Fassung b gegen die Zielgrößen (Pegel: Teiltöne der Stegkraft mal Abstrahlung des Körpers an den Hörorten, K-bewertet — eine Näherung
der Lautheit am gehaltenen Ton, keine Messung am Kern):

| Instrument | Dynamik pp → ff (Median, 10 %–90 %) | H5 | H10 | Kraft mf / ff (Median) | Lautheit über den Umfang mf: Spanne / größter / mittlerer Sprung |
|---|---|---|---|---|---|
| Violine | 18,6 (16,9–19,5) dB | 0,0 | +5,1 dB | 0,53 / 1,8 N | 11,4 / 8,1 / 2,3 |
| Viola | 18,9 (16,8–19,8) | +0,1 | +5,0 | 0,62 / 1,75 | 14,1 / 11,3 / 3,2 |
| Cello | 18,5 (16,1–19,3) | −0,1 | +1,1 | 2,0 / 4,0 | 16,4 / 13,6 / 3,2 |
| Kontrabass | 17,6 (16,0–18,7) | −1,7 | −1,0 | 6,8 / 8,0 | 15,3 / 14,5 / 4,9 |
| Ziel (36-2) | 14 bis 27, rund 20 | +1,1 … +6,6 | 0 … +10,2 | Violine 1 / 2 N (Askenfelt) | BO2 a: 15 / 12 / 3, Kontrabass 22 / 12 / 4 |

- **Stufen** in b: pp–p 5,5 · p–mf 4,5 · mf–f 4,4 · f–ff 4,1 dB an allen vier Instrumenten.
- **ff hält nicht überall.** Mit v / β = 5,5 statt 7,0 halten 31 / 33 / 34 / 27 statt 30 / 26 / 27 / 17 Tasten. Die Tasten ohne ff
  liegen an der C-Saite von Viola und Cello, an E-, A- und D-Saite des Kontrabasses und über der Oktave der A- und E-Saite der Violine.
- **Helligkeit:** die Stegkraft bleibt in allen Stärken nahe am Sägezahn. H5 ändert sich nicht, H10 an Violine und Viola um +5 dB;
  an Cello und Kontrabass frisst das Ausweichen auf größere Abstände den Gewinn. BO3 a wird damit in 36-7 voraussichtlich an H5
  verfehlt (Ziel der Mitte +1,1 bis +6,6 dB, Toleranz 5 dB).
- **Lautheit über den Umfang:** am Cello liegt der größte Sprung bei 13,6 dB (Schwelle 12), wie in S317 geschätzt; das misst 36-7 an
  16 Hörorten nach.
- **Einschwingen** (Median / 90 %): Violine 28 / 139 ms bei mf, Cello 118 / 342 ms, Kontrabass 246 / 556 ms — mit festem Ansatz 1 m/s².
  Das ist Sache von Ansatz und Bogenwechsel (F-4 a), nicht des Wegs.

## 6 Entscheid BO18 a (Patrik S318)

Es gilt Fassung b aus §5 mit dem Zusatz: **ff ist je Taste die größte Stärke, die hält, höchstens v / β = 7,0 m/s; die Stufen darunter
teilen den Bereich bis pp gleichmäßig in dB.** An den Tasten ohne festes ff sinkt die Dynamik von rund 18,5 auf 16,5 dB (bei 5,5 m/s),
im schlechtesten Fall auf 14,6 dB (bei 4,3 m/s). Verworfen: festes ff mit Tasten ohne Helmholtz als bekannte Abweichung; nur
Geschwindigkeit (Fassung c). Wortlaut und Kipppunkte: `Instrumente_IC_Konzept.md` §6b.

## 7 Offen und Grenzen

- Die Kraftgrenzen sind gesetzt. Für das Cello stützt sie Lampis u. a. (3,5 N, eine Angabe der Autoren), für Viola und Kontrabass
  nichts.
- v / β je Stärke ist an der Violine belegt (Askenfelt) und auf die anderen übertragen; am Cello passen Chudy (β) und Pàmies-Vilà (v).
- Gerechnet ist jede dritte Taste; die Kraft je Taste und Stärke bestimmt in 36-7 der Stimmer an jeder Taste.
- Vier Läufe zählten eine fast ruhende Saite als haltend (Pegel 40 dB und mehr unter den anderen); die Auswertung verwirft sie. Der
  Wächter „eine Gleitphase je Periode“ in 36-7 braucht deshalb eine Prüfung des Pegels.
- Die Probe rechnet einen Bogen als Punkt. Die Breite der Haare (8 mm) glättet die Auslöschung bei β = 1/n und die Hebung um 1/β.
- Der Ansatz (Beschleunigung je Stärke, Schwelle BO4 a) und der Bogenwechsel sind nicht hergeleitet.
