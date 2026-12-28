# Abstrahlung je Band: warum die Körper am Kern falsch klingen (36-7)

> **Datum:** 2026-12-28 (Session 319, Opus 5.6)  
> **Stand:** Ursache gemessen, **BO25 a entschieden** (Patrik S319) und **gebaut** (S320, §7), BO25-1 a gebaut (S321, §7)  
> **Programme:** `proben/2026-12-28_S319_abstrahlung_zerlegt.py`, `…_abstrahlung_aus_stegkraft.py`, `…_abstrahlung_ursachen.py`,
> `…_abstrahlung_fassungen.py`, `…_abstrahlung_grenze.py`, `2026-12-28_S320_violinen_berichtigung.py`  
> **Vorgeschichte:** [Kern](2026-12-28_S319_kern_bowedstring.md) §4 und §5a

## 1 Verfahren

Die Körper von Viola, Cello und Kontrabass haben ihren Verlauf aus Aufnahmen: Pegel des Teiltons minus Sägezahn minus eine **geschätzte runde Ecke** der
Saite. Band und Ecke lassen sich so kaum trennen, denn ein hoher Teilton hat meist auch eine hohe Nummer. Der Kern liefert die Stegkraft jedes Tons. Zieht
man sie statt der Schätzung ab, bleibt je Ton eine Zahl und je Band ein Wert. Verwendet ist das ff wie in BO14 a; mit mf dazu trifft es schlechter (29 statt
32 Gruppen).

## 2 Es sind die Körper

Was dem gebauten Körper gegen die Mitte der Sammlungen fehlt (ff, dB, Bezug: mittlere Bänder):

| Band ab, Hz | 60 | 90 | 125 | 180 | 250 | 350 | 500 | 700 | 1000 | 1400 | 2000 | 2800 | 4000 | 5600 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Violine | – | – | – | −1,9 | 8,8 | −0,4 | 4,2 | −2,0 | −1,8 | −1,8 | −1,9 | 3,4 | 3,2 | 2,5 |
| Viola | – | – | 0,4 | 5,7 | 2,4 | −1,5 | −3,8 | 2,3 | 0,6 | 3,8 | 3,2 | 4,6 | 5,1 | 4,7 |
| Cello | −4,7 | −1,0 | −2,7 | 0,8 | 0,3 | −2,9 | −1,5 | 1,7 | 1,6 | 2,7 | 0,1 | −1,9 | −1,9 | −0,8 |
| Kontrabass | 11,5 | 5,0 | 6,3 | −2,3 | −1,9 | −1,1 | 0,4 | 1,7 | 3,3 | 3,1 | 5,9 | 6,5 | 7,3 | 11,0 |

**Gegenprobe:** Wäre es Bogen oder Saite, hinge der Verlauf an Stärke, Saite oder Nummer des Teiltons.

- **Violine und Kontrabass:** je Stärke und je Saite fast derselbe Verlauf, meist auf 2 dB. Es ist der Körper.
- **Viola:** je Stärke und Saite ebenso, aber ab 1 kHz fehlen den Teiltönen 7 bis 30 2 bis 5 dB mehr als 1 bis 6. Ein Teil gehört dort zur Saite.
- **Cello:** Der Verlauf hängt an der Stärke (4 bis 5,6 kHz: pp −5,2, mf −7,1, ff −1,9 dB). Dort überwiegt der Bogen, der Körper stimmt im ff.

## 3 Drei Ursachen

1. **Die runde Ecke ist doppelt gezählt** (Viola ab 4 kHz 3 bis 4 dB, Kontrabass ab 1,4 kHz 3 bis 5 dB): Die Schätzung nahm weniger Ecke weg, als die gerechnete Saite
   selbst mitbringt. Der Rest landete im Körper.
2. **Der Bezug:** TinySOL ist über 2,8 kHz an allen vier Instrumenten heller als Iowa, um 3 bis 8 dB, vermutlich durch Raum und Mikrofonort. Die Körper folgen Iowa allein,
   die Zielgröße BO3 a meint die Mitte beider. Am Cello geben 32 Mikrofone der TU Berlin Iowa recht (−6,5 gegen −7,2 dB bei 4 kHz, TinySOL −2,5).
3. **In der Tiefe trägt der Körper zu wenige, zu spitze Moden:** Beim Bau wird der Mittelwert des Drucks im Band gestellt; den bestimmen die Spitzen, die meisten Teiltöne liegen in
   den Tälern. Am Kontrabass kommt unter 170 Hz dazu, dass der Verlauf dort vom nahen Mikrofon bei Rau stammt und nicht aus Aufnahmen (BO16 a).

Streuung des Teiltonpegels innerhalb eines Bands, ff, in dB:

| | Kern | Aufnahmen |
|---|---|---|
| Violine 250 bis 500 Hz | **11,4** | 1,9 bis 3,3 |
| Cello 250 bis 500 Hz | 5,3 | 3,2 bis 4,1 |
| Kontrabass 125 bis 250 Hz | **8,7** | 5,1 bis 6,1 |
| alle ab 500 Hz | 2,7 bis 6,4 | 2,5 bis 5,5 |

Deshalb hilft es in der Tiefe nicht, das Band anzuheben: Es hebt die Spitzen mit, und einzelne Töne werden zu laut.

## 4 Fassungen

Die Abstrahlung wirkt nicht auf Saite und Bogen zurück. Die Korrektur ist deshalb als Filter auf die Messtöne gerechnet, die Lautheit je Grenze aus den Teiltönen geschätzt.
Für die zwei Fassungen mit allen Bändern ist beides am Klang gemessen: 31 und 28 Gruppen statt geschätzt 32 und 27, gleich viele Reihen, Spannen und Sprünge meist auf 0,1 LU.
a, b und c sind aus den Werten je Instrument zusammengesetzt (geschätzt, nicht am gebauten Körper).

| Fassung | BO3 a von 48, Violine / Viola / Cello / Kontrabass | BO2 a von 12 Reihen |
|---|---|---|
| heute | 2 / 1 / 7 / 1 = 11 | 5 |
| Mitte der Sammlungen, alle Bänder | 8 / 11 / 5 / 8 = 32 | 2 |
| nur reflexionsarme Aufnahmen, alle Bänder | 7 / 7 / 5 / 8 = 27 | 3 |
| **a** Mitte; Violine und Viola ab 350 Hz, Kontrabass ganz, Cello wie heute | 8 / 11 / 7 / 8 = **34** | **5** |
| **b** wie a, Kontrabass auch erst ab 350 Hz | 8 / 11 / 7 / 2 = **28** | **6** |
| **c** wie a, nur reflexionsarme Aufnahmen | 7 / 8 / 7 / 8 = **30** | **5** |

Spanne / größter Sprung in LU, mf und ff (Schwelle 15 / 12, Kontrabass 22 / 12):

| | heute | a | b | c |
|---|---|---|---|---|
| Violine | 17,6 / 15,5 und 12,7 / 11,9 | 15,6 / 12,7 und 11,9 / 9,1 | wie a | 17,0 / 12,9 und 12,9 / 9,2 |
| Viola | 15,9 / 10,4 und 17,2 / 15,2 | 12,3 / 10,2 und 15,3 / 15,3 | wie a | 14,3 / 10,9 und 15,8 / 15,8 |
| Cello | 17,6 / 15,1 und 14,2 / 13,1 | wie heute | wie heute | wie heute |
| Kontrabass | 13,7 / 13,1 und 13,9 / 13,9 | 21,9 / 15,4 und 21,7 / 14,4 | 12,6 / 12,1 und 13,2 / 13,2 | 23,6 / 15,6 und 23,1 / 14,6 |

- **Nicht nur an die Zielgröße angepasst:** Aus TinySOL allein gerechnet, steigen die Gruppen gegen Iowa von 9 auf 12; aus den reflexionsarmen allein, gegen TinySOL von 7 auf 17.
  Die Mitte trifft auch Iowa allein besser (27) als eine Korrektur nur aus den reflexionsarmen Aufnahmen (24).
- **Maßstab:** Eine Sammlung hält gegen die andere an denselben Schwellen nur 3, 5, 3 und 8 von 12 Gruppen.
- **Kaum verändert:** Dynamik (höchstens +0,5 LU) und das Kippen von pp nach ff (Kontrabass −3,9 auf −4,8 dB, sonst auf 0,3 dB gleich).
- **Pegel:** Damit kein Punkt mehr Leistung abstrahlt, als er aufnimmt, wird der Kontrabass im Ganzen rund 7 dB leiser. Der Betrag war nie gemessen; der Pegel des Instruments
  gleicht das aus.

## 5 Entscheid BO25 a (Patrik S319)

**Die Abstrahlung folgt der Mitte der Sammlungen im ff, mit der gerechneten Stegkraft statt der geschätzten Ecke: Violine und Viola ab 350 Hz, der Kontrabass über alle
Bänder, das Cello bleibt.** Verworfen: b (Kontrabass erst ab 350 Hz), c (nur reflexionsarme Aufnahmen), d (erst die TU Berlin laden).

Kippt auf c, wenn die Aufnahmen der TU Berlin auch an Viola oder Kontrabass Iowa bestätigen; auf b, wenn einzelne tiefe Basstöne beim Hören herausstechen.
Am gebauten Körper wird neu gemessen, die Zahlen in §4 sind geschätzt.

## 6 Was offen bleibt

- **Die spitzen Moden in der Tiefe** (Violine unter 350 Hz, Viola unter 250 Hz, Kontrabass unter 250 Hz): eigene Frage, noch nicht untersucht. Kandidaten sind die gezogenen
  Vorzeichen, die zwischen zwei Moden Nullstellen erzeugen, und die Güten.
- **Das Cello:** zu hell im pp, zu dunkel im ff (H5 bis H10 +3,9 und −3,0 dB). Das liegt am Bogen oder an der Saite.
- **Violine, Viola und Kontrabass der TU Berlin** (32 Mikrofone, zusammen 4,9 GB) sind nicht geladen. Sie wären der unabhängige Zeuge zwischen Iowa und TinySOL.

## 7 Gebaut (S320)

**Wie:** `make_violin.py`, `make_viola.py` und `make_double_bass.py` tragen die Zeile „fehlt gegen die Mitte“ aus §2 als `CORRECTION`. Der Faktor je Mode ist ein glatter
Verlauf über der Frequenz. Weil die Ausläufer starker Moden den Schall in Nachbarbändern mittragen, wird er abgeglichen, bis sich der Pegel jedes Bands um den
gewünschten Wert ändert. Wo sich die Moden mit Vorzeichen addieren (Violine unter 660, Viola unter 570, Kontrabass unter 340 Hz), geschieht das nicht: Mehr Faktor hebt dort
nur die Spitzen, nicht die Täler. Danach wird der ganze Körper so laut, dass keine Frequenz mehr Leistung abstrahlt, als sie aufnimmt
(Violine −1 dB, Viola +3 dB, Kontrabass −8 dB). Die Moden am Steg sind unverändert.

**Der gestimmte Weg bleibt Zeichen für Zeichen gleich**, auch die Prüfzahl: Sie hängt nur an den Moden am Steg. Eine andere Abstrahlung braucht deshalb kein neues Stimmen.

Was danach noch gegen die Mitte der Sammlungen fehlt (ff, dB):

| Band ab, Hz | 60 | 90 | 125 | 180 | 250 | 350 | 500 | 700 | 1000 | 1400 | 2000 | 2800 | 4000 | 5600 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Violine | – | – | – | −1,2 | 9,0 | −0,7 | 0,6 | −0,2 | 0,3 | 0,0 | −0,4 | 0,9 | 1,3 | 1,2 |
| Viola | – | – | 0,2 | 5,7 | 2,2 | −0,1 | −1,6 | 0,6 | −1,0 | 0,2 | −0,1 | 0,1 | 1,2 | 1,0 |
| Kontrabass | 1,2 | −0,8 | 5,3 | −1,0 | 0,0 | −0,9 | −0,3 | 0,8 | 1,3 | −0,1 | 0,0 | 0,2 | 0,4 | 1,3 |

**Am Klang gemessen** (jede Taste, vier Stärken):

| | vorher | geschätzt (§4, a) | gemessen |
|---|---|---|---|
| BO3 a, Gruppen von 48, Violine / Viola / Cello / Kontrabass | 2 / 1 / 7 / 1 = 11 | 8 / 11 / 7 / 8 = 34 | 5 / 10 / 7 / 6 = **28** |
| BO2 a, Reihen von 12 | 5 | 5 | **5** |
| Violine, Spanne / größter Sprung mf und ff (LU) | 17,6 / 15,5 und 12,7 / 11,9 | 15,6 / 12,7 und 11,9 / 9,1 | 17,4 / 13,9 und 13,4 / 10,3 |
| Viola | 15,9 / 10,4 und 17,2 / 15,2 | 12,3 / 10,2 und 15,3 / 15,3 | 12,1 / 10,1 und 15,2 / 15,2 |
| Kontrabass | 13,7 / 13,1 und 13,9 / 13,9 | 21,9 / 15,4 und 21,7 / 14,4 | 21,3 / 16,0 und 21,6 / 15,1 |
| Dynamik Median, Violine / Viola / Kontrabass (LU) | 17,8 / 17,1 / 13,2 | höchstens +0,5 | 17,9 / 16,8 / 13,7 |

- **Weniger Gruppen als geschätzt:** Die Schätzung rechnete mit einem Filter auf den fertigen Ton. Am Körper wirkt der Faktor auf Moden, zwischen ihnen ändert sich der Pegel
  anders als an ihnen. Ob das den ganzen Unterschied erklärt, ist nicht zerlegt; schon zwei gleiche Läufe streuen um bis zu 2 Gruppen.
- **BO2 a:** Die Viola gewinnt mf, der Kontrabass verliert −18 dB (größter Sprung 12,9 statt höchstens 12 LU, Tasten 37 / 40). Seine Spanne bleibt unter 22 LU.
- **Schwankung:** Viola ff im Pegel 1,32 statt 1,26 (Grenze 1,25), sonst wie vorher oder besser.
- Der Kipppunkt auf b (einzelne tiefe Basstöne stechen heraus) ist nur beim Hören zu prüfen; gehört ist noch nichts.

**Die beiden anderen Violinen:** Gegen dasselbe Soll fehlt `violin_levaggi` und `violin_klimke` ab 350 Hz fast dasselbe wie `violin_stoppani` (Unterschied im Mittel 1,7 und 2,0 dB,
höchstens 3,5 dB). **BO25-1 a (Patrik S320), gebaut in S321:** Jede bekommt ihre eigene Berichtigung
gegen dasselbe Soll. Verworfen: b (die Werte von Stoppani, Rest 1,7 und 2,0 dB), c (unverändert, 3,1 und 3,0 dB). Kippt auf c, wenn die drei im Ensemble zu ähnlich klingen.

Was den drei Violinen danach noch gegen das Soll fehlt (ff, dB; `2026-12-28_S320_violinen_berichtigung.py` mit den Tönen des Kerns nach BO25 a):

| Band ab, Hz | 180 | 250 | 350 | 500 | 700 | 1000 | 1400 | 2000 | 2800 | 4000 | 5600 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Stoppani | −1,2 | 9,0 | −0,7 | 0,6 | −0,2 | 0,3 | 0,0 | −0,4 | 0,9 | 1,3 | 1,2 |
| Levaggi | −9,8 | 5,7 | −1,2 | 0,7 | 0,8 | −0,3 | −1,1 | −0,7 | 1,1 | 0,4 | −0,3 |
| Klimke | −4,9 | 7,3 | −0,7 | 0,6 | 0,1 | −0,1 | −1,3 | 0,3 | −0,3 | 0,6 | 0,2 |

- Ab 350 Hz bleiben im Mittel 0,8 dB (Levaggi, vorher 3,1) und 0,6 dB (Klimke, vorher 3,0), höchstens 1,3 dB. Darunter ist nichts berichtigt.
- Der ganze Körper wird 0,8 dB (Levaggi) und 2,2 dB (Klimke) leiser, damit keine Frequenz mehr Leistung abstrahlt, als sie aufnimmt.
- Lautheit über den Umfang, geschätzt mit einem Sägezahn (Spanne / größter Sprung, LU): Levaggi 13,1 / 8,3 → 11,6 / 8,0, Klimke 14,2 / 8,0 → 15,0 / 9,2.
  Klimke liegt damit an der Grenze von BO2 a (15 LU). Am Kern gemessen ist weiter nur *Stoppani*.
- Die Moden am Steg sind unverändert.
