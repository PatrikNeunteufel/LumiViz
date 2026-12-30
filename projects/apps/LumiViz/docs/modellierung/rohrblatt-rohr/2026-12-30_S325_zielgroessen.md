# Zielgrößen der Rohrblattinstrumente aus Aufnahmen (37-1)

> **Datum:** 2026-12-30 (Session 325, Opus 5.6)  
> **Stand:** gemessen; Schwellen der Klasse entschieden, RO6 a bis RO9 a (Patrik S325)  
> **Zahlen:** [Kennzahlen](proben/2026-12-30_S325_ziele_kennzahlen.md), je Ton `proben/2026-12-30_S325_ziele_toene.tsv`

## 1 Was gemessen ist

| Sammlung | Klarinette | Sopran | Alt | Tenor | Oboe | Fagott | Stärken |
|---|---|---|---|---|---|---|---|
| Iowa (MIS vor 2012), eine Position | 139 | 192 | 192 | — | 104 | 122 | pp, mf, ff |
| TinySOL, Raum des IRCAM, eine Position | 126 | — | 99 | — | 107 | 126 | pp, mf, ff |
| VCSL | — | — | — | 65 | — | — | zwei Lagen ohne Bezeichnung |
| TU Berlin, Schallleistung über 32 Mikrofone, fertige Tabelle | ja | — | ja | ja | ja | ja | pp, ff |

1272 eigene Töne, dazu die Tabelle der TU Berlin (Einzeltöne `_et_`). Sopran und Alt von Iowa liegen mit und ohne Vibrato vor; für
Lautheit und Klangfarbe zählen die ohne.

**Messkette:** `proben/2026-12-30_S325_ziele_messung.cpp`, eine Fassung des Programms der Streicher (S311) mit denselben Funktionen aus
`InstrumentMeasure` und `AudioCore`, mit denen später das Modell gemessen wird. Geändert sind Zerlegung und Suche der Tonhöhe: an Oboe und
Fagott ist der Grundton schwach, das Verfahren nahm dort die Oktave, die Quarte oder die Terz darüber und benannte Töne falsch (G♯2 als C3).
Jetzt bestimmt in einem vollständigen Lauf die Reihenfolge die Taste, und die Tonhöhe wird nur bis zwei Halbtöne über ihr gesucht. Eine
unabhängige Gegenprobe über zwölf Teiltöne bestätigt die Läufe von Iowa als lückenlos chromatisch
(`proben/2026-12-30_S325_laeufe_pruefen.py`; im pp und in der hohen Lage irrt sie selbst um Oktaven). **Folge:** am Modell muss die Tonhöhe weit
gesucht werden, sonst bliebe ein falsches Register unbemerkt.

## 2 Was nicht trägt

- **Iowa:** es fehlt ein Ton (Oboe pp, C♯4). Ob pp, mf und ff gleich ausgesteuert sind, lässt sich nicht prüfen.
- **Klarinette von Iowa, Dynamik:** pp nach ff nur 11,5 LU, gegen 26,7 (TinySOL) und 28,9 dB (TU Berlin). Ursache offen.
- **Fagott von Iowa:** die alte Notiz „nur mit Vibrato“ bestätigt sich nicht, nur 5 von 122 Tönen schwanken um 5 Cent oder mehr.
- **VCSL:** die Dateinamen zählen die Oktave eins zu tief. Ohne Vibrato liegen alle 46 Töne auf 0,6 Cent genau, sie sind nachträglich
  gestimmt: für Intonation und Schwankung nicht brauchbar. Die zwei Lagen liegen 5,1 LU auseinander; welche Stärken sie meinen, sagt die
  Sammlung nicht.
- **Einschwingen:** nur Töne mit 25 dB Abstand vor dem Einsatz. Für Oboe und Fagott von TinySOL und das Fagott von Iowa bleibt keine
  auswertbare Reihe. „Tonhöhe steht“ (die Größe von BO4) halten hier alle Töne und unterscheidet deshalb nichts.
- **Sopran** hat drei Stärken nur bei Iowa, also ohne Gegenprobe.

## 3 Lautheit über den Umfang

- **Klarinette:** steigt mit der Höhe, im mf und ff um 3,0 bis 4,4 LU je Oktave, in allen Sammlungen.
- **Die anderen** sind im Mittel fast eben: mf und ff −0,5 bis +3,1 LU je Oktave.
- **Der größte Sprung** liegt am Alt an allen drei Sammlungen am Registerwechsel (Tasten 62 bis 68), im mf und ff 7 bis 10 LU. Er gehört zum
  echten Instrument, ebenso schwache Einzeltöne am Fagott (G♯3 und F4, Iowa bis 13 LU, TinySOL bis 16 LU).
- **Im pp** sind alle ungleichmäßiger, am stärksten die Klarinette (Spanne 18,9 bis 41,6), weil sie manche Töne fast bis zur Stille spielt.

Ohne die Neigung (Abstand von der Ausgleichsgeraden) passt die Klarinette in dieselbe Schwelle wie die anderen. Gezählt sind die Reihen
moderner Instrumente, die halten:

| Spanne / größter / mittlerer Sprung | pp | mf | ff |
|---|---|---|---|
| 12 / 9 / 3 | 2 von 14 | 2 von 9 | 7 von 14 |
| 15 / 12 / 3 | 4 von 14 | 6 von 9 | 10 von 14 |
| 18 / 14 / 3 | 8 von 14 | 8 von 9 | 12 von 14 |
| 20 / 17 / 3,5 | 13 von 14 | 9 von 9 | 13 von 14 |

Mit der Neigung halten 15 / 12 / 3 im mf 4 von 9 und im ff 10 von 14 Reihen; im mf verfehlen beide Reihen der Klarinette.

Dem Modell am nächsten steht die TU Berlin, weil es wie dort über viele Hörorte gemittelt wird (KQ36 a). Ihre fünf Reihen im ff halten
15 / 12 / 3 alle (höchstens 11,4 / 9,5 / 1,8), im pp halten vier von fünf 18 / 14 / 3, nur die Klarinette nicht (31,7 / 24,5 / 5,3).

## 4 Dynamik

Median je Taste, pp nach ff (TU Berlin in dB Schallleistung, sonst LU):

| Instrument | Iowa | TinySOL | TU Berlin modern |
|---|---|---|---|
| Klarinette | 11,5 | 26,7 | 28,9 |
| Sopran | 9,4 | — | — |
| Alt | 13,9 | 14,4 | 13,9 |
| Tenor | — | — | 17,1 |
| Oboe | 13,3 | 18,0 | 12,1 |
| Fagott | 12,1 | 17,5 | 12,4 |

Die Klarinette hat rund doppelt so viel Dynamik wie die übrigen. Die Vorlage aus IC hat 2,2 bis 3,2 LU (S311).

## 5 Klangfarbe

- **Klarinette, erstes Register:** H2 liegt im mf und ff im Median 22 bis 34 dB unter H3, im pp 15 bis 16 dB.
- **Saxophon, erstes Register:** H1 und H2 etwa gleich stark, darüber fällt es ab. **Zweites Register:** H1 trägt den Ton.
- **Oboe und Fagott, erstes Register:** der Grundton ist schwach (Oboe mf/ff −13 bis −17 dB, Fagott −19 bis −22 dB gegen die Summe), am
  stärksten sind H3 bis H6. Im zweiten Register führt H2.
- **Lauter heißt heller,** aber verschieden stark: der Schwerpunkt steigt pp nach ff an Klarinette und Alt um den Faktor 1,4 bis 2,5, am Sopran
  um 1,2, an Oboe und Fagott nur um 1,1 bis 1,3.
- **Zwei echte Instrumente gegeneinander** (Iowa gegen TinySOL, je Register und Stärke): gegen ihre Mitte halten H1–H4 3 dB, H5–H10 5 dB,
  Schwerpunkt Faktor 1,22, mit einer Größe daneben, 29 von 33 Gruppen (pp 8 von 11, mf 10 von 11, ff 11 von 11).

## 6 Einschwingen

Zeit vom Einsatz (30 dB unter dem Pegel) bis 3 dB unter den Pegel. Anteil der Töne, die sie in 120 ms erreichen:

| Instrument | Iowa mf | Iowa ff | TinySOL mf | TinySOL ff |
|---|---|---|---|---|
| Klarinette | 94 % | 96 % | — | — |
| Sopran | 100 % | 100 % | — | — |
| Alt | 93 % | 100 % | 70 % (10 Töne) | 100 % (10 Töne) |
| Oboe | 81 % | 100 % | — | — |

Im pp lassen die Spieler den Ton oft anschwellen (Alt von TinySOL im Median 504 ms). Für das Fagott gibt es nur den **Anstieg** von −15 auf
−3 dB (`proben/2026-12-30_S325_ansatz_anstieg.py`, an Rampen auf 6 ms geprüft): im Median 20 bis 28 ms, wie an der Oboe (14 bis 30 ms); an der
Klarinette 26 bis 67 ms, am Alt 20 bis 268 ms.

## 7 Schwankung und Geräusch im gehaltenen Ton

Median ohne Vibrato: Tonhöhe 1,4 bis 4,2 Cent, Pegel 0,5 bis 1,6 dB, fast alles langsamer als 2 Hz. Je Instrument und Stärke in den Kennzahlen,
Abschnitt 7; das sind die Zielwerte für 37-5. **Berichtigt in 37-7e (S326):** Die Pegelwerte von Iowa sind zu groß, das Fenster reichte bis in die Stille;
es gelten die Werte aus [Schwankung und Atemgeräusch](2026-12-30_S326_schwankung_atem.md) §1. Vibrato (Sopran, Alt): rund 5 Hz, 6 bis 9 Cent.

## 8 Schwellen der Klasse (RO6 a bis RO9 a, Patrik S325)

| Größe | Schwelle | Was echte Instrumente halten |
|---|---|---|
| RO6 Lautheit über den Umfang, Abstand von der Ausgleichsgeraden (Spanne / größter / mittlerer Sprung) | mf und ff 15 / 12 / 3 LU, pp 18 / 14 / 3 | mf 6 von 9, ff 10 von 14, pp 8 von 14; TU Berlin im ff 5 von 5 |
| RO6 Neigung im mf und ff | Klarinette 3 bis 4,5 LU je Oktave, die anderen −1 bis +3 | Klarinette 3,0 bis 4,4, die anderen −0,5 bis +3,1 |
| RO7 Teiltöne je Register und Stärke gegen die Mitte der Sammlungen | H1–H4 3 dB, H5–H10 5 dB, Schwerpunkt Faktor 1,22, eine Größe darf daneben liegen | 29 von 33 Gruppen |
| RO7 mit nur einer Sammlung (Sopran, Tenor) | 6 dB / 10 dB / 1,5 | nicht gegengerechnet, das Doppelte der Zeile darüber |
| RO7 Klarinette, erstes Register, mf und ff | H2 mindestens 20 dB unter H3 | im Median 22 bis 34 dB |
| RO8 Dynamik pp nach ff | Klarinette 22 bis 30 LU, Ziel 27; die anderen 12 bis 18, Ziel 14 | Klarinette 2 von 3 modernen Reihen, die anderen 10 von 11 |
| RO9 Einschwingen im mf und ff | 85 % der Töne in 120 ms bis 3 dB unter den Pegel, gezählt ab 30 dB darunter; pp nur berichten | 8 von 10 Reihen |

- **RO6:** gemessen wird das Modell nach KQ36 a im Mittel über 16 Hörorte. Im pp hält die echte Klarinette nicht; verfehlt das Modell dort,
  ist es eine bekannte Abweichung. Kippt auf 18 / 14 / 3 für alle Stärken, wenn schwache Einzeltöne aus der belegten Bohrung kommen.
- **RO7:** kommt eine zweite Aufnahme von Sopran oder Tenor dazu, gilt auch dort die enge Fassung.
- **RO8:** für den Sopran ist der Bereich eine Annahme (Iowa allein: 9,4 LU); er kippt, wenn eine zweite Aufnahme den Wert bestätigt.
- **RO9:** für das Fagott übertragen, weil nur der Anstieg gemessen ist. Kippt auf 150 ms, wenn tiefe Töne von Fagott oder Tenor im
  Zeitbereich nachweislich mehr Perioden brauchen.

## 9 Nachrechnen

```text
proben\2026-12-30_S325_ziele_bau.bat <ziel.exe>                     (braucht den Bau windows-ninja-release-clang)
python proben/2026-12-30_S325_ziele_liste.py "<samples>/Klasse 8 - Rohrblatt" liste.tsv
<ziel.exe> liste.tsv toene 9                                        (rund 2,5 min auf 12 Threads)
python proben/2026-12-30_S325_ziele_auswerten.py toene_arco.tsv 3_Audio_Features.csv
```

`3_Audio_Features.csv` liegt im Archiv unter `samples\Klasse 3 - Bogen-Saite\TU_Berlin_Weinzierl_DepositOnce19858` (CC BY-NC-SA: nur messen,
die Tabelle gehört nicht ins Repo). Aufnahmen: Iowa ohne Einschränkung, TinySOL CC BY 4.0 (Cella u. a., Zenodo 3685367), VCSL CC0.
