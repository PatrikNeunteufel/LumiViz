# Klasse 9: der Strahl an der Querflöte (38-4, erster Teil)

> **Datum:** 2027-01-01 (Session 328, Opus 5.6)  
> **Typ:** Messbericht mit Haltepunkt **Breite des Strahls** (FL18 a, entschieden S328)  
> **Probe:** [Strahl an der Querflöte](proben/2027-01-01_S328_strahl_querfloete.cpp); Bau mit `proben/2027-01-01_S327_strahl_bau.bat <quelle> <ziel.exe>`  
> **Davor:** [Prüfstand des Strahls](2027-01-01_S327_pruefstand_strahl.md) (38-3, FL16 a, FL17 a)

> **Nachtrag S331:** Der Filter des Rohrs im Prüfstand liegt an der Querflöte um 0,026 neben der genauen Reflexion. Die Register bleiben gleich, H3 bis H6 sind im pp 2 bis 6 dB
> zu stark angegeben ([Rohr und Strahl im Kern](2027-01-01_S331_rohr_und_strahl.md) §3).

## 1. Ergebnis

- **Der Kipppunkt von FL16 a greift, aber nicht an der Geschwindigkeit.** Mit den drei Werten aus 38-3 sitzen an der Querflöte 38 von 84 gemessenen
  Punkten im richtigen Register. Unter C5 springt der Ton auf die Resonanzen 3 bis 6.
- **Ursache ist die Breite des Strahls an der Kante.** 38-3 nahm das Doppelte der Breite am Spalt. Gemessen ist eine Breite, die mit dem Weg wächst
  (§3), und der Strahl der Querflöte ist 10- bis 12-mal so lang wie hoch statt 4- bis 7-mal.
- **Mit diesem Gesetz spielt ein Satz Werte alle drei Instrumente:** alle 37 Griffe der Querflöte, alle 27 Töne der Blockflöte (jeweils bei 0,7- bis
  1,4-fachem Druck) und alle 17 Griffe der Volksflöte. Die Geschwindigkeit 0,35 U bleibt.

## 2. Was gerechnet ist

Nichts ist an der Querflöte angepasst. Alle Maße standen vor dem ersten Lauf fest (Fletcher 1975, S. 234):

| Größe | Wert | Art |
|---|---|---|
| Länge des Strahls W | 1,8 + 100/√f mm (8,0 mm an C4, 4,0 an C7) | gemessen, ±20 % |
| Breite der Lippenöffnung | 12 mm an C4, 5 mm an C7 | Enden genannt, Verlauf dazwischen **angenommen** |
| Höhe der Öffnung | Breite / 15 | genannt 10 bis 20 |
| freies Mundloch | 6 mm an C4, 3,5 mm an G6 (Coltman, dort zitiert); als Kreisabschnitt | Verlauf dazwischen **angenommen** |
| Stärke der Quelle | mal Anteil des Mundlochs, den der Strahl deckt | **angenommen** |
| Druck | vier Spieler, sieben Töne, pp / mf / ff | abgelesen, ±5 % |

Bohrung und Mund sind die aus 38-2, mit fester Lippe (6 mm) für alle Tasten. Die Filter treffen die Minima der Bohrung auf 1 Cent; über rund 4 kHz, jenseits
der Grenzfrequenz der offenen Löcher, sind die Minima zu flach für den Vergleich. Jeder Ton beginnt aus der Stille. Als richtig zählt ein periodischer Ton
innerhalb von 90 Cent um die Resonanz seines Griffs.

## 3. Die Breite

| Quelle | Strahl | b an der Stelle x | Zuwachs je Länge |
|---|---|---|---|
| Thwaites & Fletcher 1982 Gl. 3 (S. 45, am Seitenbild), 400 bis 1500 Pa, Spalt 0,5 und 1 mm | turbulent | 0,11 x, ohne Einfluss des Drucks | 0,11 |
| Fletcher & Thwaites 1979 Fig. 9, 40 bis 100 Pa, 5 mm hinter dem Spalt | laminar | 0,7 mm (Spalt 1 mm), 0,45 mm (Spalt 0,5 mm) | 0,06 und 0,05, wenn b am Spalt 2h/5 ist |

Daraus das Gesetz **b(W) = 2h/5 + κ · W**; der Anfangswert 2h/5 ist der des ebenen Kanalprofils. Der Impuls bleibt, die Mitte wird also mit der Breite langsamer.
Die Reynolds-Zahlen U · h / ν liegen an der Blockflöte bei 540 bis 1150, an der Querflöte bei 690 bis 1440, an der Volksflöte ab 2100. Der Umschlag liegt nach Fletcher &
Thwaites um 1000: die Querflöte spielt mitten darin.

## 4. Ein Satz für alle drei

Quelle · 0,145, 96 kHz. Querflöte: 84 Punkte am gemessenen Druck, dazu alle 37 Griffe am Median des mf (zwischen den sieben Tönen interpoliert) und bei 0,7- bis
1,4-fachem Druck. Blockflöte ebenso, 27 Töne.

| Breite | c / U | Querflöte 84 (ff / mf / pp von 28) | 37 Griffe: am Druck / in der Spanne | Volksflöte von 17 | Blockflöte: am Druck / in der Spanne |
|---|---|---|---|---|---|
| fest 2 · 2h/5 (38-3) | 0,35 | 38 (11 / 15 / 12) | 18 / 25 | 17 | 18 / 27 |
| κ = 0,06 | 0,35 | 57 (15 / 20 / 22) | 27 / 37 | 17 | 18 / 27 |
| **κ = 0,08** | **0,35** | **59 (15 / 22 / 22)** | **29 / 37** | **17** | **18 / 27** |
| κ = 0,11 | 0,35 | 63 (17 / 22 / 24) | 32 / 37 | 17 | 16 / 26 |
| κ = 0,08 | 0,33 | 64 (19 / 21 / 24) | 35 / 37 | 17 | 17 / 26 |
| κ = 0,11 | 0,33 | 64 (20 / 20 / 24) | 37 / 37 | 17 | 17 / 26 |
| κ = 0,06 | 0,30 | 58 (18 / 19 / 21) | 30 / 37 | 16 | 19 / 25 |
| κ = 0,11 | 0,30 | 64 (22 / 22 / 20) | 33 / 37 | 16 | 19 / 21 |
| κ = 0,06 | 0,40 | 38 (9 / 14 / 15) | 10 / 30 | 17 | 16 / 22 |
| κ = 0,11 | 0,40 | 34 (4 / 14 / 16) | 15 / 36 | 17 | 15 / 22 |

Die anderen Strahlen aus 38-3 an denselben 84 Punkten: Vorlage mit Tiefpass 0, Schnelle 23, Geschwindigkeit ganz nach Fletcher & Thwaites mit fester doppelter Breite 16.

**Wo es fehlt** (κ = 0,08): an den lauten Spielern A und B und im ff. Dort springt der Ton in die nächste Resonanz, in der Tiefe in die Oktave, wie eine zu stark
geblasene Flöte. Die leiseren Spieler C und D sitzen im mf an allen sieben Tönen richtig. Die 59 heißen also: das Fenster liegt beim Druck etwas zu tief, nicht an der falschen Stelle.

## 5. Wie fest das steht

Je eine Annahme geändert, κ = 0,08, c = 0,35 U, von 84 Punkten (Bezug 59):

| Änderung | Punkte |
|---|---|
| Lippenöffnung 10 : 1 / 20 : 1 | 61 / 56 |
| Strahl 0,8 mm länger / 0,8 mm kürzer / 1,8 mm kürzer | 59 / 40 / 10 |
| Lippenrohr 3,5 / 9 mm statt 6 mm | 57 / 56 |
| Versatz y₀ 0,3 statt 0,1 mm | 57 |
| Quelle · 0,07 / 0,3 / 1 | 39 / 55 / 54 |
| 48 / 192 kHz | 60 / 57 |

- **Die Länge des Strahls ist die empfindliche Größe.** Fletchers Streuung von ±20 % ist größer als die 0,8 mm, die hier ein Drittel der Punkte kosten.
  Für das Instrument gilt deshalb seine Gleichung, nicht eine kürzere Länge. Sein Abzug von 1,8 mm („dead interval“) passt nicht zu diesem Strahl.
- **Summiert man das Wachstum der Welle längs des Wegs** statt es mit der Breite an der Kante zu rechnen, gehen mit κ = 0,06 nur 17, mit κ = 0,11 46 Punkte. Der dünne
  Strahl gleich hinter dem Spalt verstärkt dann die hohen Resonanzen. Die Fassung mit der Breite an der Kante ist also eine **Vereinfachung, die besser trifft**.
  Warum, ist nicht geklärt; in der Messung bei Fletcher & Thwaites fällt die Verstärkung bei hohen Frequenzen ebenfalls anders aus als die Theorie.
- **κ zwischen 0,06 und 0,11** ändert an der Querflöte 6 Punkte. Der Wert ist gutmütig.

## 6. Grenzen

- c = 0,35 U ist weiter an Volks- und Blockflöte gewählt. An der Querflöte liegt das Beste zwischen 0,30 und 0,35 U: das bestätigt die Größe, nicht die zweite Stelle.
- Das Gesetz der Breite ist **nach** dem Fehlschlag an der Querflöte gesucht. Seine Werte kommen aus Messungen ohne Flöte, die Form (Anfangswert plus Gerade) ist eine Annahme.
  Eine weitere unabhängige Prüfung sind Shakuhachi und Labialpfeife in 38-5.
- Die geraden Teiltöne sind wie in 38-3 schwach (H2 an G4 −16 dB, sonst meist unter −30), gemessen trägt H2 im ff der Tiefe mit. Das gehört zum Versatz y₀ und damit zum Weg
  der Stärke.
- Die Tonhöhe läuft von −30 Cent in der Tiefe bis +50 Cent an C7. Das stellt die Lippe je Taste (38-2), noch nicht gerechnet.
- Altflöte nicht gerechnet.

## 7. Haltepunkt

✅ **FL18 a** (Patrik S328, 2027-01-01).

### FL18 — Wie breit ist der Strahl an der Kante?

- **Ort:** FL16 a; im Prüfstand `jetValues` (`proben/2027-01-01_S327_strahl_volksfloete.cpp`), später der Kern der Klasse 9 (38-7).
- **Heutiger Wortlaut (FL16 a):** „Breite 2 · 2h/5“.
- **Problem:** Mit diesem festen Faktor spielt die Querflöte nur 38 von 84 gemessenen Punkten im richtigen Register, unter C5 fast keinen. Ihr Strahl ist viel länger als der
  der Instrumente, an denen der Faktor gewählt wurde.
- **a (Empfehlung):** Die Breite wächst mit dem Weg, b = 2h/5 + 0,08 · W, ein Wert für alle Flöten; Geschwindigkeit 0,35 U und Quelle · 0,145 bleiben.
- **b:** dasselbe Gesetz mit 0,11, dem gemessenen Wert des turbulenten Strahls.
- **c:** Der feste Faktor bleibt, je Instrument ein eigener (Blockflöte und Volksflöte 2, Querflöte 3 bis 4).

**Warum die Empfehlung:** a spielt alle 37 Griffe der Querflöte und alle 27 Töne der Blockflöte in der Spanne, am gemessenen Druck 59 von 84 und 18 von 27, dazu alle 17 Griffe der
Volksflöte (dort ist kein Druck gemessen). b ist
an der Querflöte besser (63) und ganz gemessen, verliert aber Töne der Blockflöte (16 und 26), deren Strahl meist laminar ist. 0,08 liegt zwischen den
beiden gemessenen Werten, 0,05 bis 0,06 laminar und 0,11 turbulent, und ist selbst nicht gemessen: das spricht gegen a. Es wiegt weniger, weil sich zwischen 0,06 und
0,11 wenig ändert und die Querflöte genau im Umschlag spielt. c hat keine Quelle und müsste für Altflöte, Shakuhachi und Pfeife neu geraten werden. a kippt auf b, wenn
Shakuhachi und Labialpfeife in 38-5 mit 0,08 ihr Register verfehlen und mit 0,11 halten.
