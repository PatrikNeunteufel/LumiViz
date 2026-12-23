# Die Lautheitssprünge des Flügels von Taste zu Taste (31i-8, LT1 a)

> **Datum:** 2026-12-23 (Session 307)  
> **Frage:** Warum springt die Lautheit benachbarter Tasten um bis zu 14 LU, und was behebt es?  
> **Stand:** Ursache belegt, Lösungen als Probe außerhalb der App gerechnet, am Kern nichts gebaut  
> **Rechnungen:** `proben/2026-12-23_S307_boden/` (Python, lesen die Klänge aus `LUMIVIZ_31I_KLAENGE`)

## 1. Rechenweg

Der Messfall `LUMIVIZ_31I_SPRUENGE` schreibt mit `LUMIVIZ_31I_KLAENGE=<ordner>` je Taste den Klang, mit `LUMIVIZ_31I_OHNE_BODEN=1` die
Kraft am Steg. `boden_weg.py` führt sie durch die Moden des `steinway_d.lvinstbody` und misst die Lautheit der ersten Sekunde nach
BS.1770. Gegen die App liegt die Rechnung an allen 73 Tasten (24–96) auf 0,1 LU. Der Abstand einer Taste vom Mittel ihrer Nachbarn
ist hier ohne Gate gemessen: größter 13,6 LU statt 14,3 im Messfall.

## 2. Ursache

Die lauten Tasten treffen mit einem Teilton **eine einzelne Bodenmode**:

| Taste | Teilton | Anteil an der Leistung | Mode |
|---|---|---|---|
| E2 (40), E3 (52) | 2., 1. | 92 %, 83 % | 164,9 Hz |
| C♯3 (49), C♯4 (61) | 2., 1. | 92 %, 96 % | 275,4 Hz |
| D♯5 (75) | 1. | 96 % | 620,8 Hz |

Nicht die Ursache sind der Hörort (links allein 11,3, rechts allein 15,9 LU) und die Form am Steg (über sieben Tasten gemittelt
12,2 LU). Es fehlen zwei Wirkungen, die im echten Flügel solche Treffer begrenzen:

1. **Der Boden ist ohne Saiten gerechnet.** Conklin misst mit Saiten rund 15 dB weniger an der tiefsten Mode, Plath rund 10 dB, nur bis
   350 Hz (Plath 2019, Diss., Kap. 3 und §6.3, nachgelesen; Conklin dort zitiert).
2. **Der Boden bremst die Saite nicht** (UF8 a: Rückwirkung zurückgestellt, weil die gemessenen Abklingzeiten den Verlust am Steg im
   Mittel schon enthalten). An E2 verlöre der zweite Teilton über den Steg rund 11 1/s, die Saite selbst 0,7 1/s.

## 3. Der bespannte Boden, ohne angepassten Wert

Über die Frequenz gemittelt ist der Realteil der Eingangsimpedanz einer Saite ihre Wellenimpedanz Z₀, gleich wie stark sie gedämpft
ist. Eine Bodenmode mit Masse 1 verliert an alle Saiten zusätzlich Δη = Σ Nᵢ·Z₀ᵢ·φₙ(i)² / ωₙ (zusammen 660 kg/s):

| Band | η blank | η bespannt | Spitze sinkt um | gemessen |
|---|---|---|---|---|
| 30–100 Hz | 2,4 % | 15,3 % | 17,1 dB | 15 dB (Conklin, tiefste Mode) |
| 100–200 Hz | 1,7 % | 6,2 % | 9,4 dB | rund 10 dB bis 350 Hz (Plath) |
| 200–400 Hz | 1,5 % | 2,6 % | 4,7 dB | rund 10 dB bis 350 Hz (Plath) |
| 400–800 Hz | 1,4 % | 1,8 % | 1,9 dB | keine Wirkung über 350 Hz (Plath) |

Dazu der Verlust bis 1200 Hz mindestens 2,3 % (Ege, Boutillon & Rébillat 2013, Mittel an einem bespannten Klavier; heute 1,5 %).

## 4. Die Rückwirkung

Je Teilton verliert die Saite über den Steg α = 2·f₁·N·Z₀·Re Y(f). Gerechnet wird nur die **Abweichung vom Median der Nachbartasten**
(±3 Tasten, ±6 Halbtöne), nach unten höchstens bis zum halben Verlust der Saite: So bleibt die gemessene Abklingzeit im Mittel
erhalten, und nichts zählt doppelt. Gegen die exakte Lösung von Saite und Boden liegt die erste Ordnung an 17 von 18 Tasten höchstens
0,4 LU daneben, an E2 0,7 LU (`boden_exakt.py`). Die Verschiebung der Tonhöhe ist nicht gerechnet.

## 5. Die Wege gegen das Ziel (Median ≤ 1,5, größter ≤ 5 LU)

| Fassung | Satz | Median | 90 % | größter | jede dritte Taste: Median / größter |
|---|---|---|---|---|---|
| wie gebaut | heute | 2,4 | 6,5 | 13,6 | 3,2 / 12,0 |
| nur Rückwirkung (Bezug Mittel) | heute | 1,4 | 3,8 | 6,5 | 2,6 / 8,2 |
| nur Boden bespannt | heute | 1,7 | 4,8 | 8,2 | 2,1 / 11,5 |
| nur Boden bespannt und 2,3 % | heute | 1,6 | 4,3 | 8,1 | 2,2 / 9,2 |
| **bespannt, 2,3 % und Rückwirkung (Bezug Median)** | heute | **1,2** | **3,0** | **5,0** | 1,7 / 5,9 |
| **dieselbe** | Suche | **1,4** | **3,1** | **5,3** | 1,8 / 6,6 |
| Verlust pauschal dreifach und Rückwirkung (Bezug Mittel) | heute | 0,8 | 2,5 | 3,4 | 2,2 / 5,1 |

*Salamander* misst jede dritte Taste (1,5 / 5,0); auf diesem Raster fehlen dem heutigen Satz noch 0,2 / 0,9 LU. Der Rest sitzt
an 75 und 76, wo auch die Abklingkurve springt (`decay` 8,0 s an 75 zwischen 2,1 und 2,9 s), mit der Suche an 48.

## 6. Folgen

- **Abklingen:** Im Median bleibt es gleich (Faktor 1,10 und 1,00 am ersten und zweiten Teilton). An 11 von 73 Tasten klingt der
  Grundton mehr als doppelt so schnell ab, an 24 mehr als 1,5-mal so lang. Das ist physikalisch richtig für diesen Boden, trifft
  aber andere Tasten als bei *Salamander*.
- **Die Suche aus 31i-1 ist ohne diese Wirkungen gelaufen** und müsste danach wiederholt werden (43 min).
- **Kern:** Der Verlust über den Steg steht schon je Teilton im Kern (`sigmaV` in `HammerTon.cpp`); der Kern braucht die Mobilität am
  Stegpunkt als Eingabe. Der bespannte Boden ändert nur die Verlustfaktoren der Moden, Frequenzen und Formen bleiben.
- **Nicht erfasst:** Saiten heben die tiefen Moden um rund 20 Hz (Plath). Verworfen als Lauf: 34 Hörorte (nach 20 % abgebrochen,
  weil die Ursache nicht am Hörort liegt).
