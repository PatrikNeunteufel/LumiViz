# Die Lautheitssprünge des Flügels von Taste zu Taste (31i-8, LT1 a)

> **Datum:** 2026-12-23 (Session 307)  
> **Frage:** Warum springt die Lautheit benachbarter Tasten um bis zu 14 LU, und was behebt es?  
> **Stand:** Ursache belegt, Lösung nach LT2 a gebaut und gemessen (§7), ohne Mindestverlust (LT3 a)  
> **Rechnungen:** `proben/2026-12-23_S307_boden/` (Python, lesen die Klänge aus `LUMIVIZ_31I_SOUNDS`)

## 1. Rechenweg

Der Messfall `LUMIVIZ_31I_JUMPS` schreibt mit `LUMIVIZ_31I_SOUNDS=<ordner>` je Taste den Klang, mit `LUMIVIZ_31I_WITHOUT_SOUNDBOARD=1` die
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
- **Kern:** Der Verlust über den Steg steht schon je Teilton im Kern (`sigmaV` in `HammerTone.cpp`); der Kern braucht die Mobilität am
  Stegpunkt als Eingabe. Der bespannte Boden ändert nur die Verlustfaktoren der Moden, Frequenzen und Formen bleiben.
- **Nicht erfasst:** Saiten heben die tiefen Moden um rund 20 Hz (Plath). Verworfen als Lauf: 34 Hörorte (nach 20 % abgebrochen,
  weil die Ursache nicht am Hörort liegt).

## 7. Gebaut und gemessen (LT2 a)

`koerper::stringUp` gibt den Moden den Verlust an die Saiten dazu, `hammer::backReaction` rechnet je Teilton die Abweichung vom Median,
der Kern legt sie auf den Verlust am Steg. Abweichend von §4 ist die Untergrenze der innere Verlust der Saite (die zweite Stufe), nicht
ihr halber Verlust. Der Kern liest Masse und Länge der Saiten logarithmisch zwischen den Stützpunkten; die Last beträgt damit 589 kg/s
statt der 660 aus §3 (linear gelesen).

Am Kern über den Weg der App, Stufe −12, erste Sekunde mit Gate, LU (Median / 90 % / größter):

| Fassung | heute | Suche | jede dritte Taste: heute | jede dritte Taste: Suche |
|---|---|---|---|---|
| ohne Boden (Saite und Hammer allein) | 0,2 / 1,0 / 2,1 | 0,2 / 0,7 / 2,7 | 1,3 / 2,5 / 6,2 | 1,0 / 1,8 / 6,3 |
| **gebaut: Last und Rückwirkung** | **1,3 / 3,8 / 6,9** | **1,8 / 4,3 / 7,0** | 2,2 / 5,7 / 9,7 | 2,3 / 5,1 / 7,6 |
| dazu Mindestverlust 2,3 % bis 1200 Hz (Probe) | 1,5 / 3,8 / 6,6 | 1,8 / 3,7 / 6,5 | 2,3 / 5,2 / 8,7 | 2,2 / 4,1 / 7,7 |
| dazu Mindestverlust 3 % (Probe) | 1,3 / 3,3 / 6,0 | 1,6 / 3,3 / 5,3 | 2,2 / 5,1 / 8,1 | 1,6 / 3,7 / 7,8 |
| Untergrenze halber Verlust, ohne Mindestverlust (Probe) | 1,2 / 3,8 / 7,0 | 1,6 / 3,8 / 6,0 | 2,2 / 5,7 / 9,8 | 2,3 / 5,3 / 7,6 |
| *Salamander* | — | — | 1,5 / 2,9 / 5,0 | 1,5 / 2,9 / 5,0 |

- Das Ziel von 5 LU ist nicht erreicht, der Kipppunkt von 7 LU knapp eingehalten. Der Rest sitzt an 75 / 76 und 48 / 49. An 75 (heute)
  und 48 (Suche) springt schon die Kurve: auf jeder dritten Taste sind es dort auch ohne Boden 6,2 und 6,3 LU.
- Die Probe aus §5 kam auf 5,0 / 5,3 LU. Sie maß ohne Gate, las die Saitenkurven linear und legte die Bremsung auf den fertigen Klang
  statt auf die Moden des Chors; welcher Anteil den Unterschied macht, ist nicht getrennt.
- **Der Mindestverlust** ist nicht gebaut (LT3 a). Er stützt sich auf das Mittel von 2,3 % an einem **bespannten** Klavier. Die Last der Saiten ist jetzt gerechnet;
  ein Mindestwert darüber zählte einen Teil davon ein zweites Mal. Zwischen 400 und 800 Hz liegt der bespannte Boden bei 1,8 %, im
  gemessenen Bereich von 1 bis 3 %.
- Die Lautheit über den Umfang (Wächter LP3 a): `grand_piano` 13,5 LU, `grand_piano_glass_thin` 12,9, `grand_piano_glass` 16,4 (vorher
  19,1). Rechenzeit an Taste 40, dreimal: 4,1 / 4,6 / 4,1 % der Echtzeit.
- Die Winkel der Saite am Steg (31d-4, 31i-2) sind am blanken Boden gestellt; an A0 und F♯1 liegen die Phantome jetzt 3,8 und 5,3 dB
  neben der Messung (Grenze 3). Sie werden nach der neuen Suche neu gestellt (31i-6).
