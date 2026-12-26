# Zielgrößen der Streicher aus Aufnahmen (36-2)

> **Datum:** 2026-12-26 (Session 311, Opus 5.6)  
> **Stand:** gemessen; BO2 a bis BO5 a und BO3-1 a entschieden (Patrik S311)  
> **Zahlen:** [Kennzahlen](proben/2026-12-26_S311_ziele_kennzahlen.md), [Schwellen gegen echte Instrumente](proben/2026-12-26_S311_schwellen_proben.md),
> je Ton `proben/2026-12-26_S311_ziele_arco.tsv` und `…_pizz.tsv`

## 1 Was gemessen ist

| Sammlung | Instrumente | Raum | gestrichen | gezupft |
|---|---|---|---|---|
| Iowa (MIS 2012) | alle vier | reflexionsarm, eine Position | pp / mf / ff, je Saite, ohne Vibrato | pp / mf / ff |
| TinySOL | alle vier | Raum des IRCAM, eine Position | pp / mf / ff, mit leichtem Vibrato | — |
| TU-Note | Violine | schalltot, eine Position | pp / mp / mf / ff, ohne Vibrato | — |

2678 gestrichene und 1122 gezupfte Stücke. Der ganze Lauf dauert 5 min 52 s auf 11 Threads.

**Messkette:** `proben/2026-12-26_S311_ziele_messung.cpp` nutzt `InstrumentMeasure` und `AudioCore`, also dieselben Messfunktionen,
die später das Modell messen. Eigene Teile sind der AIFF-Leser, die Zerlegung der Iowa-Läufe und das Fenster des gehaltenen Tons
(Pegel über 0,3 s gemittelt, weil Vibrato ihn in kurzen Rahmen um 5 bis 10 dB schwanken lässt). An erzeugten Signalen mit bekannten
Werten trifft die Kette Tonhöhe auf 0,7 Cent, Teiltöne auf 0,1 dB, T60 auf 0,3 %, B auf 5 %, das Vibrato bis Taste 69 auf 0,2 Cent
(an Taste 96 misst sie 12,5 statt 15 Cent).

**Lautheit** ist das Maximum über 0,4 s (wie im Wächter LP3 a). Je Taste zählt die höchste Saite, die sie spielen kann. Sprünge sind
Paare bis 4 Halbtöne (wie KQ34 a), der mittlere ist der Median.

## 2 Was nicht trägt

- **Weggelassen:** 3 gestrichene und 48 gezupfte Stücke von Iowa, mehr als 20 LU unter dem Median ihrer Datei. Es sind kurze Bruchstücke
  zwischen den Tönen (nach den Werten, nicht abgehört).
- **Violine gezupft pp und mf (Iowa):** nicht brauchbar, Spannen von 38 und 35 LU. Über Dateigrenzen liegen 10 % der Schritte über
  15 LU, innerhalb der Dateien über 6,5 LU; die Dateien sind wahrscheinlich verschieden ausgesteuert.
- **Violine gestrichen (Iowa):** derselbe Verdacht, schwächer (Schritt über die Grenze 4,2 statt 2,3 LU, 20 Paare). Für die Violine zählen
  deshalb zuerst TinySOL und TU-Note.
- **Ob Iowa pp, mf und ff gleich ausgesteuert hat,** lässt sich nicht prüfen: die Pausen sind digital still, es gibt keinen Bodenpegel.
- **Ansatz:** nur Töne mit mindestens 25 dB Abstand vor dem Einsatz; am Cello und bei TinySOL bleiben wenige. TinySOL trägt Raumhall.
- **Steife B:** meist nur eine bis fünf Tasten je Saite, nicht als Zielgröße geeignet; dafür gelten die Werte aus bs22.
- **Nicht gemessen:** CNSM (Stegadmittanz, gehört zu 36-5), VSCO, Bogenwechsel, Ausklang nach dem Absetzen, Spiccato, Tremolo und die
  übrigen Spielweisen. Für die Pegel der Spielweisen zueinander (36-8) gibt es bisher nur gezupft gegen gestrichen.
- Jede Aufnahme hat **eine** Position. An Gitarre und Harfe fiel der größte Sprung im Mittel vieler Mikrofone um rund 1 und 3 LU kleiner
  aus (S207 §4). Die Werte in §3 sind deshalb eher obere Grenzen für die Messung nach KQ36 a.

## 3 Lautheit über den Umfang (gestrichen)

Spanne / größter / mittlerer Sprung in LU:

| Instrument | Sammlung | pp | mf | ff |
|---|---|---|---|---|
| Violine | Iowa | 17,3 / 13,3 / 3,4 | 19,3 / 18,8 / 3,7 | 18,6 / 13,4 / 3,0 |
| Violine | TinySOL | 15,3 / 15,3 / 3,1 | 11,0 / 9,9 / 2,6 | 11,5 / 9,4 / 2,5 |
| Violine | TU-Note | 17,3 / 17,3 / 3,7 | 12,7 / 9,7 / 3,0 | 13,8 / 11,4 / 2,8 |
| Viola | Iowa | 18,0 / 11,0 / 2,9 | 13,1 / 10,7 / 2,8 | 13,5 / 12,8 / 3,3 |
| Viola | TinySOL | 10,6 / 9,9 / 2,4 | 10,6 / 8,1 / 2,0 | 11,6 / 9,2 / 1,5 |
| Cello | Iowa | 14,7 / 14,7 / 2,5 | 11,1 / 11,0 / 2,2 | 10,2 / 7,9 / 2,4 |
| Cello | TinySOL | 11,3 / 9,9 / 2,6 | 12,2 / 8,8 / 2,4 | 11,4 / 9,1 / 2,2 |
| Kontrabass | Iowa | 15,2 / 9,5 / 3,8 | 16,1 / 10,1 / 3,4 | 12,7 / 10,8 / 3,5 |
| Kontrabass | TinySOL | 22,5 / 19,5 / 3,1 | 23,0 / 16,9 / 2,5 | 21,4 / 16,7 / 2,5 |

- **Violine, Viola und Cello** sind im Mittel über den Umfang fast gleich laut (−2,6 bis +0,9 LU je Oktave). Der **Kontrabass** wird nach
  oben leiser, 2,2 bis 3,9 LU je Oktave.
- **Kontrabass von TinySOL, Gis2 (Taste 44):** in sechs Aufnahmen (E-, D- und G-Saite, pp bis ff) 9 bis 14 LU lauter als die Nachbarn. Das
  ist wahrscheinlich eine Resonanz des Instruments oder des Raums, kein Messfehler; Iowa zeigt sie nicht. Ohne diese Taste: 18,4 / 10,8 / 3,0, 20,0 / 11,2 / 2,4
  und 16,5 / 8,4 / 2,4.
- Dieselbe Taste auf verschiedenen Saiten unterscheidet sich um 2,6 bis 4,4 LU (Median).

## 4 Dynamik und Klangfarbe

| Instrument | Sammlung | pp nach ff (LU) | H5 | H10 | Schwerpunkt ff : pp |
|---|---|---|---|---|---|
| Violine | Iowa / TinySOL / TU-Note | 15,1 / 21,7 / 18,0 | +3,5 / +1,6 / +6,6 | +5,5 / +5,7 / +10,2 | 1,13 / 1,28 / 1,30 |
| Viola | Iowa / TinySOL | 16,4 / 18,2 | +4,7 / +1,7 | +8,6 / +6,3 | 1,20 / 1,19 |
| Cello | Iowa / TinySOL | 14,5 / 18,9 | +6,5 / +1,1 | +10,1 / +4,4 | 1,29 / 1,25 |
| Kontrabass | Iowa / TinySOL | 10,0 / 23,4 | +1,1 / +4,8 | 0,0 / +5,7 | 0,99 / 1,21 |

H5 und H10 sind die Änderung von pp nach ff gegen die Summe der Teiltöne in dB. H1 bis H3 ändern sich höchstens um 1,6 dB: **lauter
heißt heller, aber nur in den oberen Teiltönen.** Die Teiltöne je Saite und Stärke stehen in den Kennzahlen §4.

**Zwei echte Instrumente liegen weit auseinander:** je Saite und Stärke (Median über die Tasten) meist 0,3 bis 2,6 dB an H1 bis H4 und
1 bis 6,5 dB an H5 bis H10, an einzelnen Tasten auch 10 bis 17 dB. Die Körperresonanzen treffen je Instrument andere Tasten. Eine
Zielgröße je Taste kann deshalb nur die Form über alle Tasten sein, nicht der einzelne Teilton.

## 5 Ansatz

Zeit, bis die Tonhöhe steht, Median [10. bis 90. Perzentil], bei mf und ff:

- Violine 13 bis 58 ms, Viola 0 bis 8 ms, Kontrabass 54 bis 55 ms [24 … 114], Cello ff 104 ms [53 … 203] (33 Töne, 12 Perioden).
- Bis 90 ms steht sie bei Violine und Viola an 84 bis 100 % der Töne, beim Kontrabass an 76 bis 83 %, beim Cello ff an 39 %. Zählt man
  bei tiefen Tönen 18 Perioden, sind es an Cello und Kontrabass 85 bis 95 %.
- Bis 3 dB unter den gehaltenen Pegel dauert es 70 bis 650 ms. Das ist die Bogenführung des Spielers, keine Eigenschaft der Saite.

## 6 Schwankung und Geräusch im gehaltenen Ton

- **Ohne Vibrato** (Iowa, TU-Note): Tonhöhe 1,6 bis 4,9 Cent, Pegel 1,3 bis 2,5 dB, fast ganz unter 2 Hz. An der Violine ist sie bei
  TU-Note mit 1,7 bis 2,1 Cent halb so groß wie bei Iowa.
- **TinySOL** spielt mit Vibrato: 5,0 bis 5,8 Hz, 6 bis 15 Cent, mit der Stärke zunehmend.
- **Geräusch zwischen den Teiltönen:** 0,1–2 kHz −24 bis −36 dB, 2–8 kHz −22 bis −44 dB, 8–16 kHz −40 bis −53 dB gegen den Ton. An der
  Violine in 0,1–2 kHz gilt es nur bis etwa zu den Tasten, deren Grundton in diesem Band liegt.

## 7 Gezupft (Iowa)

- **Lautheit gegen gestrichen:** Kontrabass −0,8 bis +0,6 LU, Cello −2 LU (mf, ff) und −9,6 LU (pp), Viola −2,7 bis −5,9 LU,
  Violine nur ff brauchbar, −3,9 LU.
- **Spanne** ohne die unbrauchbaren Reihen 13,4 bis 22,3 LU, größter Sprung 8,7 bis 22,3 LU, mittlerer 2,0 bis 3,4 LU.
- **Abklingen (T60, breitbandig)** an der leeren Saite bis +4 Halbtöne: Violine 0,4 bis 1,3 s, Viola 0,5 bis 1,3 s, Cello 1,7 bis 3,2 s,
  Kontrabass 1,7 bis 5,3 s; über der Oktave meist 0,2 bis 1,5 s. Je Saite streuen die Töne um das Zwei- bis Achtfache, weil die
  Körperresonanzen einzelne Töne schneller dämpfen.

## 8 Schwellen der Klasse (BO2 a bis BO5 a, Patrik S311)

Jede Schwelle ist gegen die Aufnahmen geprüft: was echte Instrumente nicht halten, taugt nicht als Forderung an das Modell.

| Entscheid | Schwelle | halten echte Instrumente |
|---|---|---|
| BO2 Lautheit, Violine / Viola / Cello, mf und ff | 15 / 12 / 3 LU (wie KQ34 a) | 11 von 14 Reihen; die drei anderen sind von Iowa |
| BO2, pp | 18 / 15 / 4 LU | 5 von 8 (pp und mp) |
| BO2, Kontrabass | 22 / 12 / 4 LU | 3 von 6, ohne Gis2 von TinySOL 6 von 6 |
| BO2, gezupft | 20 / 15 / 4 LU | 8 von 10 brauchbaren Reihen |
| BO3 Teiltöne je Saite und Stärke gegen die Mitte der Sammlungen | H1–H4 3 dB, H5–H10 5 dB, Schwerpunkt Faktor 1,22, einer darf daneben liegen | 93 % der 72 Gruppen |
| BO3-1 Dynamik pp nach ff | 14 bis 27 LU, Ziel rund 20 (vorher 14 bis 22) | 14 von 17 Reihen, mit denen aus §9 |
| BO4 Tonhöhe steht | 90 ms oder 18 Perioden, das längere, an 85 % der Töne | 10 von 11 Reihen, die letzte (Violine Iowa mf) 84 % |

Die Mitte zweier Instrumente liegt von jedem halb so weit weg wie sie voneinander. Deshalb gilt für BO3 die Zeile 6 / 10 dB / Faktor 1,5 der
Probe (Paar gegen Paar, 93 %) mit den halben Werten. Bei der Violine mit drei Sammlungen ist das eine Näherung.

Zu BO4 a gehören außerdem: Schwankung ohne Vibrato 0,8- bis 1,25-mal der Median der Aufnahmen; Abklingen gezupft je Saite im Median auf
Faktor 1,5. Beide Faktoren sind gesetzt, nicht an Aufnahmen gegengerechnet. BO2 a misst nach KQ36 a im Mittel über 16 Hörorte.

**Lücke (BO5 a, geschlossen in §9):** ob BO2 im Mittel vieler Mikrofone richtig liegt, zeigt erst die TU-Berlin-Datenbank (32 Mikrofone, vier Streicher je modern und
historisch, pp und ff). Ihre Tabelle `3_Audio_Features.csv` (8 MB) nennt die Schallleistung je Ton, die Aufnahmen der vier modernen
Instrumente sind zusammen 7,8 GB groß (BO5).

## 9 Gegenprobe an 32 Mikrofonen (BO5 a)

Schallleistung je Einzelton aus `3_Audio_Features.csv` der TU Berlin, vier Streicher je modern und historisch, pp und ff
([Tabelle](proben/2026-12-26_S311_tu_schallleistung.md)). Es ist Schallleistung im gehaltenen Ton ohne Gehörbewertung, nicht Lautheit.

- **BO2 a hält:** 11 von 16 Reihen halten die Schwelle. Drei der fünf anderen liegen 0,2 bis 0,4 dB darüber (Violine modern ff, Cello ff
  zweimal), zwei am historischen Kontrabass (größter Sprung 12,8 und 14,4 dB). Die Sorge, BO2 sei zu locker, bestätigt sich nicht. Auch der
  Abfall des Kontrabasses zeigt sich (modern −2,9 und −3,2 dB je Oktave, historisch rund −1).
- **Die Dynamik ist größer als in BO3 a:** pp nach ff im Median 19,9 bis 31,0 dB, nur drei von acht Instrumenten liegen in 14 bis 22. Mit
  den neun Reihen aus §4 sind es 17: 14 bis 22 halten 10, 14 bis 27 halten 14, der Median aller ist 20,7. Woher der Unterschied kommt, ist
  offen; möglich ist, dass die Spieler hier so leise und laut wie möglich spielten. **BO3-1 a (Patrik S311):**
  14 bis 27 LU, Ziel in der Mitte bei rund 20.
