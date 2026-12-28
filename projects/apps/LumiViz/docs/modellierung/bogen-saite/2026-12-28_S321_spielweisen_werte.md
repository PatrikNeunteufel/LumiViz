# Werte der Spielweisen am Bogen (36-8a)

> **Datum:** 2026-12-28 (Session 321, Opus 5.6)  
> **Stand:** gesichtet, gemessen und am Kern gegengerechnet; BO29 a bis BO32 a entschieden (Patrik S321)  
> **Proben:** `proben/2026-12-28_S321_spielweisen.py` (Aufnahmen), `…_spielweisen.cpp` mit `…_bau.bat` und `…_kern.py`, `…_suche.py`,
> `…_zufall.py` (Kern); Ausgaben `…_kern.txt`, `…_suche.txt`, `…_zufall.txt`, je Datei `…_vsco.tsv`

Die Probe steuert die gebaute Bibliothek von außen (`Bowing`, `BowedString`); am Kern ist nichts geändert. Gerechnet ist je Instrument an
vier Tasten, drei Halbtöne über jeder leeren Saite, mf und ff. Lautheit am Hörort, gegen denselben Ton normal gestrichen.

## 1 Vorschlag

| Spielweise | Wert | Woher |
|---|---|---|
| *Tasto* | 60 mm vom Steg (Violine), sonst im Verhältnis der Mensuren; Kraft neu gestimmt | Askenfelt 1988 S. 28; andere Instrumente übertragen |
| *Ponticello* | 8 mm (Violine), im Verhältnis der Mensuren; Geschwindigkeit bleibt, Kraft doppelt | Abstand am Cello gemessen (BO30 a, BO33 a), Kraft **gesetzt** (BO34 a) |
| Dämpfer | Punktmasse am Steg: Violine 6,4 g, Viola 8,4 g, Cello 6 g, Kontrabass 12 g | Violine Evangelista & Freire 2022; Viola: Masse des dortigen „viola model“; Cello Händlerangabe; Kontrabass **gesetzt** |
| Tremolo | 12,5 Striche/s (Violine), 10 (Viola, Cello, Kontrabass) | gemessen an VSCO, je ein Spieler oder eine Gruppe |
| Spiccato | Verlauf nach Guettler & Askenfelt 1997 S. 47, Kraft, Geschwindigkeit und Versatz je Taste gestimmt | Form Quelle; Werte BO29 |
| Pizzicato | Zupfstelle 0,25 der leeren Saite, Stärke nach dem gemessenen Pegel | Pegel Iowa (36-2 §7); Stelle **gesetzt** |
| Col legno | geschlagen, 43 g mit 0,5 m/s, ohne Reibung | Masse aus dem Trägheitsmoment (Guettler o. J.: 0,0053 kg m², 35 cm vom Drehpunkt); Geschwindigkeit **gesetzt**, BO32 |

## 2 Dämpfer: trifft die Messung ohne Anpassung

Violine, Masse am Stegpunkt des Körpers, Sägezahn über 52 Töne (je Saite eine Oktave), gemittelt in Sone wie in der Quelle:

| Masse | gemessen (dB) | gerechnet (dB) |
|---|---|---|
| 1,53 g | −0,6 bis −1,2 | −1,5 |
| 3,06 g | −2,3 bis −3,7 | −2,0 |
| 4,59 g | −3,1 bis −3,9 | −3,0 |
| 6,44 g | −3,2 | −3,7 |
| 8,38 g | −5,4 | −4,5 |

Auch der Verlauf passt: Die Quelle nennt mehr Energie bei 196 bis 280 Hz und weniger bei 400 bis 5000 Hz; gerechnet sind es +0,6 und +2,0 dB in
den Terzen um 200 und 280 Hz und −19 dB um 2,5 kHz (6,44 g). Die K-Bewertung ist hier genähert, die Quelle rechnet nach Zwicker.

An Viola, Cello und Kontrabass fehlt eine Messung. Dort ändert sich die Lautheit im Median kaum, der Klang wird dunkler (Schwerpunkt mal 0,6 / 0,8 / 1,0).
12 g sind am Kontrabass also fast wirkungslos; mit 40 g ist es 0,93 bis 0,96. An einzelnen Tasten hält der ungestimmte Bogen mit Dämpfer
keine Helmholtz-Bewegung (Violine ff und Viola mf je eine): **Der Weg der Stärke muss mit Dämpfer eigens gestimmt werden.**

## 3 Kontaktstelle

- **Am Cello gemessen** (BO33 a, [Bericht](2026-12-28_S321_tasto_ponticello.md)): *Tasto* 132 mm, *Ponticello* rund 18 mm; übertragen waren 127 und 17 mm.
- ***Tasto*, 60 mm:** Mit der Kraft des normalen Orts bricht die Schwingung im ff (Violine, Viola, Cello). Mit einem Viertel (ff) oder der Hälfte (mf) der
  Kraft hält sie, außer am Kontrabass im ff, der die Hälfte braucht. Die Töne sind dann 2 bis 9 LU leiser. Kraft je Taste stimmen wie bisher.
- ***Ponticello*:** Die Saite gleitet mehrmals je Periode, der Klang wird hell und verliert Grundton. So beschreibt es Guettler 2002: „more than one slipping
  interval“ mit geschwächtem Grundton. 8 mm geben 4 bis 6 Gleitphasen je Periode (Kontrabass 10 bis 11), 5 mm 6 bis 16. Der Wächter
  „eine Gleitphase je Periode“ gilt hier nicht.

## 4 Tremolo und Spiccato

**Gemessen (VSCO 2 CE):** Violine solo laut 12,2 bis 13,5 Striche/s an zwölf von 14 Dateien; zwei zeigen 6,0 bis 6,2. Das ist sehr wahrscheinlich die halbe Rate
(Auf- und Abstrich verschieden laut). Kontrabass solo laut 10,2 an drei von acht, sonst 4 bis 5, ebenso Bratschen 10,3 und Celli 10,0 (sechs von 13 Dateien
deutlich). Leise ist nicht eindeutig. Spiccato fällt an der Violine in 172 ms um 20 dB und ist 7 bis 9 LU leiser als gestrichen; die übrigen
Gruppen liegen zwischen −7 und +2 LU. VSCO nennt keine Aussteuerung, die Pegel sind deshalb nur ein Hinweis.

**Am Kern:** Mit den Werten aus Demoucron 2010 (Kraft, Geschwindigkeit) klingt Spiccato 135 bis 145 ms nach und ist an der Violine 6 bis 14 LU leiser, gleitet aber
meist mehrmals je Periode. Eine Zufallssuche (450 Punkte je Saite, neun Saiten) findet auf **jeder** Saite saubere Spiccati, aber nur an 0,2 bis 4 % der Punkte und meist
bei einem Versatz um 90° statt der 53° der Quelle. Feste Werte reichen also nicht.

Beim Tremolo (200 Punkte je Saite) gibt es saubere Striche auf Violine, Viola und Cello ab etwa Taste 62, darunter keine. Bei 10 Strichen je Sekunde dauert ein
Strich auf A1 nur 5,5 Perioden; für eine stehende Schwingung reicht das nicht. Ob Aufnahmen tiefer Töne ebenso rau sind, ist nicht gemessen.

## 5 Pizzicato

- **Zupfstelle:** An Iowa nicht bestimmbar. Der Vergleich gezupft gegen gestrichen je Teilton läuft an vier von sechs Reihen an den Rand des Suchbereichs; an erzeugten Werten
  trifft das Verfahren. Percival 2013 nennt 0,25 bis 0,5 als üblich, ohne Messung. Am Kern ändert die Stelle zwischen 0,15 und 0,45 den Pegel im
  Median um höchstens 3 LU und den Schwerpunkt um höchstens ein Viertel.
- **Kraft:** Damit ff so laut ist wie bei Iowa (Violine −3,9 LU gegen gestrichen, Viola −4,3 als Mitte, Cello −2, Kontrabass 0), braucht der Kern rund 6, 5, 11 und 24 N (an vier Tasten; berichtigt in 36-8d: 6, 7, 14 und 27 N, [Bericht](2026-12-28_S321_vier_spielweisen.md) §4). Das sind
  Auslenkungen von etwa 7, 6, 10 und 16 mm (überschlagen). Eine Messung dazu fehlt.
- **Nachklang** bis −20 dB am Kern gegen VSCO solo: Violine 0,19 gegen 0,20 bis 0,24 s, Kontrabass 0,9 gegen 0,7 bis 0,8 s.

## 6 Col legno

Der Schlag mit dem Holz ist am Kern 20 bis 32 LU leiser als ein gestrichener ff-Ton. Dagegen steht keine Messung. Das Modell schlägt in Streichrichtung; in Wirklichkeit trifft
das Holz die Saite von oben. Der freie Cello-Datensatz Zenodo 17207713 hilft hier nicht: Seine Partitur und die Liste der Übungen (gelesen S321) nennen nur mit der Stange
*gestrichene* Töne. Col legno bleibt *Open* (Kipppunkt von BO32 a). Für §3 ist er die Quelle: sechs Cellisten auf den vier leeren Saiten, *molto sul tasto* bis *extreme sul pont*,
mit Ton und mit Markern an Bogen, Steg und Sattel (BO33 a, [Bericht](2026-12-28_S321_tasto_ponticello.md)).

## 7 Grenzen

- Vier Tasten je Instrument, zwei Stärken; nichts gehört.
- Der Körper der Violine ist *Stoppani*. Der Kontrabass rechnet mit dem Körper, der nicht im Repo liegt.
- Tremolo-Raten stammen aus einer Sammlung.
