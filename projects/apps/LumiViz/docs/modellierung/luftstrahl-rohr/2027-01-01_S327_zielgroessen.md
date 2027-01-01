# Zielgrößen der Luftstrahlinstrumente aus Aufnahmen (38-1)

> **Datum:** 2027-01-01 (Session 327, Opus 5.6)  
> **Stand:** gemessen; Schwellen der Klasse entschieden, FL10 a bis FL13 a (Patrik S327)  
> **Zahlen:** [Kennzahlen](proben/2027-01-01_S327_ziele_kennzahlen.md), je Ton `proben/2027-01-01_S327_ziele_toene.tsv`

## 1 Was gemessen ist

| Sammlung | Querflöte | Altflöte | Altblockflöte | Orgel | Shakuhachi | Stärken |
|---|---|---|---|---|---|---|
| Iowa (MIS vor 2012) | 113 ohne, 114 mit Vibrato | 99, alle mit Vibrato | — | — | — | pp, mf, ff |
| TinySOL, Raum des IRCAM | 116, ohne Vibrato (dazu C♯7 und D7 als *p*, nicht gezählt) | — | — | — | — | pp, mf, ff |
| VCSL | — | — | 12 ohne, 12 mit Vibrato | 27 (Renaissance-Orgel 8′), 20 (leises Manual) | — | keine genannt |
| UNSW | — | — | — | — | 7 | keine genannt |
| TU Berlin, Schallleistung über 32 Mikrofone, fertige Tabelle | modern und zwei historische | — | — | — | — | pp, ff |

Die Töne der UNSW nennen keine Lizenz. Ihre Messwerte liegen deshalb nur lokal neben den Aufnahmen (`messwerte_S327.md`), nicht im Repo.

**Messkette:** das Programm der Rohrblätter ohne Änderung (`../rohrblatt-rohr/proben/2026-12-30_S325_ziele_messung.cpp`), Schwankung und Geräusch
mit der Fassung aus S326 (`2026-12-30_S326_atem.cpp`, Fenster mit 0,2 s Abstand). Mit derselben Kette wird später das Modell gemessen.

**Prüfungen:**

- Alle 33 Läufe von Iowa haben so viele Töne, wie ihr Name nennt, und jeder liegt innerhalb von 100 Cent um seine Taste.
- **Die Gegenprobe über einen Kamm von zwölf Teiltönen (S325) taugt an Flöten nicht:** Sie haben zu wenige starke Teiltöne, der Kamm nimmt meist die
  Unteroktave oder die Duodezime darunter. Ersatz ist die Oktavprobe: Läge die Messung eine Oktave zu tief, wären alle ungeraden Teiltöne leer. Der
  schwächste Fall ist D♯5 ff mit −16 dB. Dort und an D5 und E5 trägt H2 den Ton, mit Vibrato an denselben Tasten nicht so stark. Beide
  Nachbarreihen sind lückenlos chromatisch, die Taste stimmt also; der Ton steht vermutlich kurz vor dem nächsten Register.
- Die Namen von VCSL zählen die Oktave eins zu tief, wie am Tenorsaxophon. Sonst weicht kein Name um mehr als 0,2 Halbtöne ab.

## 2 Was nicht trägt

- **VCSL, Tonhöhe:** Die Blockflöte liegt auf 1 Cent genau, also nachträglich gestimmt. Für Intonation nicht brauchbar.
- **VCSL, Stärke:** Blockflöte und Orgel haben eine Lage ohne Bezeichnung. Eine Dynamik der Blockflöte gibt es damit weiter nicht.
- **Leises Manual, C2:** nicht messbar (keine Tonhöhe an der Taste), weggelassen.
- **Einschwingen:** Für Blockflöte und Renaissance-Orgel bleibt keine auswertbare Reihe (zu wenig Ruhe vor dem Ton), an TinySOL nur 17 Töne.
- **Altflöte pp** endet bei G5. Ob Iowa pp, mf und ff gleich ausgesteuert hat, lässt sich nicht prüfen; an der Altflöte unterscheiden sich mf und ff
  nur um 0,3 LU.
- **Shakuhachi:** Sieben Einzeltöne eines Spielers. Sie zeigen Klang und Richtung von *kari* und *meri*, aber keinen Umfang und keine Dynamik.

## 3 Lautheit über den Umfang

- **Querflöte und Altflöte werden nach oben deutlich lauter:** im mf und ff um 5,5 bis 7,9 LU je Oktave, in allen Sammlungen (TU Berlin im ff 7,0 dB).
  Das ist rund doppelt so steil wie an der Klarinette. Über drei Oktaven ergibt das eine Spanne von 22 bis 34 LU.
- **Die Blockflöte** steigt noch steiler, 10 bis 12 LU je Oktave, gemessen an einem einzigen Instrument über zwei Oktaven.
- **Die Orgeln** sind eben (−2,0 und +1,1 LU je Oktave), aber von Pfeife zu Pfeife ungleich: Sprünge bis 14 LU, im Mittel 3,5 bis 5. Jede Pfeife hat dort
  ihre eigene Intonation und ihren eigenen Platz im Raum.

Um die Ausgleichsgerade gezählt, Reihen moderner Flöten (Quer- und Altflöte), die halten:

| Spanne / größter / mittlerer Sprung | pp | mf | ff |
|---|---|---|---|
| 12 / 9 / 3 | 1 von 5 | 1 von 4 | 3 von 5 |
| 15 / 12 / 3 | 2 von 5 | 1 von 4 | 5 von 5 |
| 18 / 14 / 3 | 3 von 5 | 3 von 4 | 5 von 5 |
| 20 / 17 / 3,5 | 5 von 5 | 4 von 4 | 5 von 5 |

Im mf verfehlen einzelne Töne der dritten Oktave die engere Zeile: An Iowa liegt der größte Sprung bei F6 bis A6, bis E6 halten beide Reihen. Bei TinySOL
bleibt er auch darunter (12,7 LU). Die TU Berlin, deren Mittel über viele Orte dem Modell am nächsten steht (KQ36 a), ist viel glatter: 6,4 / 5,7 / 1,2 im
pp, 6,1 / 4,4 / 1,0 im ff.

## 4 Dynamik

Median je Taste, pp nach ff:

| Instrument | Iowa | TinySOL | TU Berlin (dB) |
|---|---|---|---|
| Querflöte modern | 11,7 und 12,2 LU | 23,1 LU | 6,1 |
| Klappenflöte, Traversflöte | — | — | 12,1 und 12,5 |
| Altflöte | 12,2 LU | — | — |

Die drei Sammlungen gehen an der modernen Querflöte um den Faktor vier auseinander. An Iowa und TinySOL ist der Umfang in der zweiten
Oktave am kleinsten.

## 5 Klangfarbe

- **Erstes Register:** im pp fast ein Sinus (H2 und H3 14 bis 23 dB unter dem Ton), im mf und ff tragen H1 bis H3 gemeinsam; im ff ist H2 oft stärker als
  H1. Der Schwerpunkt steigt pp nach ff um den Faktor 2,0 bis 2,3.
- **Zweites Register:** H1 trägt den Ton (−0,2 bis −1 dB), an der Altflöte ist H2 noch stark (−4,6 dB im ff).
- **Drittes Register:** H1 allein, alles andere rund 17 dB oder mehr darunter. Die Stärke ändert den Klang kaum noch.
- **Blockflöte:** H1 trägt den Ton in beiden Registern, H2 und H3 20 bis 31 dB darunter.
- **Orgeln:** beide klingen wie gedackt: H3 liegt bis zur Mitte des Umfangs 21 bis 27 dB **über** H2. Sie taugen damit **nicht als Ziel für ein offenes
  Prinzipal 8′**, wohl aber für eine gedackte Pfeife. Welches Register aufgenommen ist, nennt der Dateiname nicht.
- **Zwei echte Querflöten gegeneinander** (Iowa gegen TinySOL, halber Abstand, eine Größe daneben): 3 dB / 5 dB / Faktor 1,22 halten 15 von 18 Gruppen, die
  Schwelle der Rohrblätter (dort 29 von 33).

## 6 Einschwingen

Anteil der Töne, die vom Einsatz (30 dB unter dem Pegel) bis 3 dB unter den Pegel höchstens so lange brauchen:

| Reihe | 120 ms | 150 ms | Median |
|---|---|---|---|
| Querflöte Iowa ohne Vibrato, mf / ff | 87 % / 81 % | 97 % / 84 % | 58 / 53 ms |
| Querflöte Iowa mit Vibrato, mf / ff | 71 % / 85 % | 79 % / 91 % | 64 / 52 ms |
| Querflöte TinySOL, mf / ff (17 Töne) | 100 % / 100 % | 100 % / 100 % | 44 / 34 ms |
| Altflöte Iowa, mf / ff | 62 % / 67 % | 67 % / 67 % | 86 / 83 ms |
| Leises Manual | 53 % | 53 % | 98 ms |

An der Altflöte dehnt das Vibrato die Messung: Der Pegel schwankt um 1,3 dB (wirksam), der Ton erreicht die 3-dB-Marke zum Teil erst in der nächsten Welle.

## 7 Tonhöhe über der Stärke

Der Strahl zieht die Flöte mit der Stärke nach oben, wenn der Spieler nicht gegensteuert. An Iowa liegt ff gegen pp 11 bis 16 Cent höher im ersten und 31 bis
37 Cent im zweiten und dritten Register, an TinySOL nur 2 bis 6 Cent. **Für 38-4:** Die Gegensteuerung (Lippe, Winkel, Abstand) gehört zum Weg der
Stärke; das Modell hält jede Stärke auf Tonhöhe, wie der Stimmer der Rohrblätter.

## 8 Vibrato, Schwankung, Geräusch

- **Vibrato:** 4,7 bis 5,0 Hz; Tonhöhe 9 bis 15 Cent, dazu Pegel 1,2 bis 1,8 dB (wirksam, 2 bis 8 Hz). Es ist an der Flöte also auch eine Schwankung des
  Pegels, nicht nur der Tonhöhe. An der Blockflöte: 3,8 Cent und 1,2 dB.
- **Schwankung ohne Vibrato,** Bänder 0–2 / 2–8 / 8–20 Hz: Tonhöhe 1,4 bis 2,4 / 0,7 bis 1,3 / 0,3 bis 0,7 Cent, Pegel 0,4 bis 0,8 / 0,2 bis 0,5 / 0,06 bis 0,2 dB. Die
  Orgeln schwanken in der Tonhöhe um höchstens 0,7 Cent.
- **Geräusch je Oktave gegen den Ton:** an der Querflöte in den Oktaven um 1 und 2 kHz −37 bis −44 dB, dort am stärksten, im ff 4 bis 5 dB stärker als im pp. Das ist
  mehr als an den meisten Rohrblättern. An der Blockflöte −41 bis −43 dB.

Das sind die Zielwerte für 38-6, je Stärke in den Kennzahlen, Abschnitt 8. Die Grenzen des Blechs und der Rohrblätter (Faktor 2 an der Schwankung, 8 dB am
Geräusch) gelten weiter.

## 9 Schwellen der Klasse (FL10 a bis FL13 a, Patrik S327)

| Größe | Schwelle | Was echte Instrumente halten |
|---|---|---|
| FL10 Lautheit, Abstand von der Ausgleichsgeraden (Spanne / größter / mittlerer Sprung) | mf und ff 15 / 12 / 3 LU, pp 18 / 14 / 3 | mf 1 von 4, ff 5 von 5, pp 3 von 5; TU Berlin 2 von 2 |
| FL10 Neigung im mf und ff | Quer- und Altflöte 5 bis 8 LU je Oktave, Blockflöte 7 bis 13, Labialpfeife −3 bis +3; Shakuhachi nur berichten | 5,5 bis 7,9; 10,2 und 11,6; −2,0 und +1,1 |
| FL10 Wächter LP3 a (Spanne über alle Tasten) | Quer-, Alt- und Blockflöte eigene Grenze 30 LU statt 15 | Querflöte 22 bis 34, Altflöte 24 bis 27, Blockflöte 23 bis 25 |
| FL11 Dynamik pp nach ff | Quer- und Altflöte 10 bis 16 LU, Ziel 12; Blockflöte und Shakuhachi nur berichten | 3 von 5 modernen Reihen, beide historischen |
| FL12 Teiltöne je Register und Stärke gegen die Mitte der Sammlungen | Querflöte H1–H4 3 dB, H5–H8 5 dB, Schwerpunkt Faktor 1,22, eine Größe daneben; Altflöte und Blockflöte 6 / 10 / 1,5 | 15 von 18 Gruppen |
| FL12, geändert durch FL24 a (S330) | Querflöte: mf und ff gegen die TU-Flöte an ihrem Pegel, pp gegen die Mitte von Iowa und TinySOL; Grenzen wie oben ([Bericht](2027-01-01_S330_ziele_tu_berlin.md) §6) | – |
| FL12 Orgel und Shakuhachi | nur berichten, bis eine passende Aufnahme da ist | — |
| FL13 Einschwingen im mf und ff | alle 85 % der Töne in 150 ms, ohne Vibrato gemessen; pp nur berichten | Querflöte 4 von 6 Reihen, die übrigen 79 und 84 %; Altflöte 67 %, aber mit Vibrato |

- **FL10:** gemessen wird das Modell nach KQ36 a im Mittel über 16 Hörorte. Kippt beim Abstand auf 18 / 14 / 3 für alle Stärken, wenn schwache
  Einzeltöne aus der belegten Bohrung kommen, und auf 12 / 9 / 3, wenn das Modell ohne Mühe darunter bleibt. Die Neigung der Blockflöte steht auf einem
  einzigen Instrument.
- **FL11:** kippt auf 18 bis 25 LU, Ziel 23 (TinySOL), wenn die Flöte in den Hörproben zu wenig Ausdruck hat.
- **FL12:** kippt auf 4 dB / 6 dB / 1,3, wenn das Modell nur im dritten Register an H2 scheitert.
- **FL13:** für Altflöte, Blockflöte, Orgel und Shakuhachi eine Annahme. Kippt an der Altflöte auf 200 ms, wenn tiefe Töne im Prüfstand nachweislich mehr
  Zeit brauchen.

## 10 Nachrechnen

```text
..\rohrblatt-rohr\proben\2026-12-30_S325_ziele_bau.bat <ziel.exe>   und   …\2026-12-30_S326_atem_bau.bat <atem.exe>
python proben/2027-01-01_S327_ziele_liste.py "<samples>/Klasse 9 - Luftstrahl-Rohr" "<TinySOL>/Winds/Flute" liste.tsv
<ziel.exe> liste.tsv toene 9          (52 s)
<atem.exe> aufnahmen liste.tsv 7 > atem.tsv   (43 s)
python proben/2027-01-01_S327_ziele_auswerten.py toene_arco.tsv atem.tsv 3_Audio_Features.csv [lokal]
```

`TinySOL.tar.gz` liegt im Archiv unter `samples\Klasse 8 - Rohrblatt\TinySOL`, `3_Audio_Features.csv` unter
`samples\Klasse 3 - Bogen-Saite\TU_Berlin_Weinzierl_DepositOnce19858` (CC BY-NC-SA: nur messen, die Tabelle gehört nicht ins Repo). Aufnahmen: Iowa ohne
Einschränkung, TinySOL CC BY 4.0 (Cella u. a., Zenodo 3685367), VCSL CC0. Das vierte Argument `lokal` gibt die Shakuhachi mit aus.
