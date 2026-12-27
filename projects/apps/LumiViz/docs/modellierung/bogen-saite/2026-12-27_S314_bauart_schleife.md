# Bauart der gestrichenen Saite: Umlauf-Filter oder Moden (36-4)

> **Datum:** 2026-12-27 (Session 314, Opus 5.6)  
> **Stand:** **BO10 a (Patrik S314): Saite als Moden**; gebaut als `InstrumentModels/bow/BowedString` (§4)  
> **Programme:** `proben/2026-12-27_S314_schleife/` (`platz`, `welle16`, `moden16`, `koppel.py`, `teiltoene.py`, `modal.inc` im Prüfstand S312)

Der Plan sah die Schleife der gezupften Saite vor: ein Umlauf-Filter am Sattel, davor eine reine Laufzeit, der Bogen in dieser
Laufzeit. Verglichen wird sie mit einer zweiten Bauart, der Saite als Summe ihrer Schwingungsmoden.

## 1 Der Bogen passt nicht in die Schleife

Der Bogen im Abstand x vom Steg braucht 2x/c reine Laufzeit neben dem Filter. In hohen Lagen steckt fast der ganze Umlauf in der
Allpass-Kette. Größter Bogenabstand mit den Filtern aus `bogen_umlauf.json` (seit BO10 a im Archiv, `S314_36-4_umlauf_bogen`):

| Lage | Violine G / D / A / E | Viola C / G / D / A | Cello C / G / D / A | Kontrabass E / A / D / G |
|---|---|---|---|---|
| leer | 256 / 269 / 229 / 251 mm | 218 / 266 / 283 / 283 mm | 481 / 573 / 568 / 571 mm | 438 / 614 / 638 / 773 mm |
| 12 Halbtöne | 108 / 114 / 86 / 97 mm | 79 / 107 / 118 / 110 mm | 197 / 257 / 252 / 253 mm | 106 / 212 / 231 / 328 mm |
| höchster Ton | 34 / 35 / **6 / 5** mm | **8** / 27 / 28 / **5** mm | 57 / 103 / 87 / 51 mm | **4 / 20 / 20** / 52 mm |

- An Violine A und E, Viola C und A und Kontrabass E, A und D bleibt am höchsten Ton zu wenig Platz für den Bogen.
- **Ursache:** Die steife Saite ist dispersiv, hohe Frequenzen laufen schneller. Auf dem Stück zwischen Bogen und Steg gilt das
  ebenso, eine reine Laufzeit bildet es nicht ab. Am höchsten Ton des Kontrabass E braucht der Umlauf bei 20 kHz nur 100 Takte, das
  entspricht 45 mm; auch ein neuer Entwurf mit mehr reiner Laufzeit stößt dort an eine Grenze.

## 2 Die Saite als Moden

Je Teilton ein gedämpfter Schwinger (bis 20 kHz: 5 bis 161 Quermoden, dazu 0 bis 59 Torsionsmoden), am Bogen mit sin(n π x / L)
gewichtet, die Kraft stückweise linear wie bei den Stegmoden des Zupfkerns. Der Steg treibt die Saite mit seiner Beschleunigung.

| Prüfung | Ergebnis |
|---|---|
| Platz für den Bogen | jeder Abstand an jeder Lage |
| Tonhöhe und Abklingen je Teilton | gleich der Vorgabe, kein Filterentwurf nötig |
| Vibrato 30 Cent (0,6 s), Bend 200 Cent hin und zurück | unter 10⁻⁸ dB je Teilton (verlangt GW5 a: 0 dB) |
| Kopplung an einen Körper gegen die geschlossene Lösung, zehn Fälle (Cello mit 55 Moden, Violine, Kontrabass mit je einer starken Mode) | höchstens 0,39 Cent und 0,8 % im Abklingen |
| Passivität (Eigenwerte eines Takts) | alle unter 1; ein Wert genau bei 1 gehört zum doppelt geführten Weg des Stegs |
| Galluzzo Abb. 3b, D-Saite mit Cellokörper, gleiche Gruppe | 88,9 % bei 96 kHz (Prüfstand S312: 89,7 % bei 192 kHz) |
| gegen den Prüfstand S312, G-Saite, thermische Reibung, 400 Punkte | 93,2 % gleiche Gruppe, Teiltöne 1 bis 20 der Stegkraft im Median 0,23 dB |
| gegen den Prüfstand, D-Saite, klassische Reibung, starr / mit Körper | 92,5 / 85,0 % |
| 48 statt 96 kHz (G-Saite) | 96,5 % gleiche Gruppe, 0,05 dB |

**Rechenzeit** (ein Thread, 96 kHz, ohne Reibung, Messung mit Schwankung bis zum Doppelten, wenn anderes läuft):

| | Moden mit Torsion, feste Lage | Moden mit Torsion, laufendes Vibrato | Umlauf-Filter allein, ohne Torsion und Bogen |
|---|---|---|---|
| Violine, Viola | 0,2 bis 0,9 % | 0,2 bis 1,3 % | 0,2 bis 0,3 % |
| Cello | 0,4 bis 1,5 % | 0,5 bis 2,2 % | 0,2 bis 0,3 % |
| Kontrabass | 0,4 bis 1,4 % | 0,5 bis 2,1 % | 0,3 bis 0,5 % |

**In der Probe nicht geprüft:** der Sprung der Länge (Legato, Pizzicato mit Griffwechsel; seit dem Bau in §4); Messdaten Zenodo; der Anteil über
20 kHz; ein thermischer Löser auf Tempo (36-7).

## 3 Nebenbefund: Dämpfung steifer Saiten im Umlauf-Filter

Die Vorgabe des Umlaufs dämpft die Welle mit k · (1 − i η / 2). Rechnet man die Güte je Teilton (Q = 1 / η, wie Mansour 2016 und van
Walstijn u. a. 2026), gehört dazu ω η / (2 v_g). Beide unterscheiden sich um k v_g / ω: am letzten zählenden Teilton Violine 1,03
bis 1,11, Cello 1,03 bis 1,17, Viola 1,04 bis 1,26, Kontrabass 1,13 bis 1,49. Hohe Teiltöne steifer Saiten klingen mit dem Umlauf-Filter
also zu schnell aus, am Kontrabass über die Grenze von UL2 a hinaus. Dieselbe Vorgabe tragen die Zupfinstrumente; wie viel es
dort ausmacht, ist nicht gerechnet.

## 4 Gebaut (S314)

`BowedString` (die Saite), `bow/Strings` (die 16 Saiten mit Umfang und Torsion). Getestet in
`tests/unit/UnitTests/test_InstrumentModelsBowedString.cpp`, zehn Fälle, rund 2 s.

| Prüfung am klingenden Baustein | Ergebnis |
|---|---|
| jeder zählende Teilton aller 16 Saiten an der leeren Saite, der Oktave und dem höchsten Ton | innerhalb 0,5 Cent (verlangt 3) und 0,5 1/s der Vorgabe |
| Vibrato 30 Cent, Bend 200 Cent hin und zurück, ohne Verlust | unter 10⁻⁶ dB je Teilton |
| Sprung der Länge um 1, 2, 7, 12 Halbtöne, auf und ab, drei Zeitpunkte | nie mehr Energie; bis 42 dB weniger |
| Körper am Steg gegen die geschlossene Lösung, vier Fälle | höchstens 0,04 Cent, Abklingen 1,0 % (dicht neben der Körpermode nur `koppel.py`) |
| klassische Reibung, Cello G, 1 N, aus der Ruhe, gegen den Prüfstand als Wellenleiter | eine Gleitphase je Periode, 1,8 Cent, Teiltöne 1 bis 10 der Stegkraft höchstens 0,74 dB |
| skalar gegen AVX | Bit für Bit gleich |

- **Sprung der Länge:** Auslenkung und Schnelle werden auf die Moden der neuen Länge projiziert. Beim Verkürzen geht verloren, was
  jenseits des Fingers schwingt; steht der Knick der Welle gerade dort, ist es fast alles. Der Bogen baut den Ton neu auf. Wie
  das klingt, ist nicht gehört.
- **Abklingen gegen 36-2:** Die Saite allein klingt an allen 16 Saiten länger als die Aufnahmen (Grundton gezupft, Iowa). Mehr lässt
  sich ohne Körper nicht sagen; der Vergleich auf den Faktor 1,5 gehört nach BO7 a zu 36-5.

**Rechenzeit des Bausteins** (ein Thread, 96 kHz, mit Torsion und Stegkraft, ohne Reibung und Körper; AVX ohne FMA):

| | feste Lage | laufendes Vibrato |
|---|---|---|
| Violine, Viola | 0,6 bis 1,5 % | 0,9 bis 2,2 % |
| Cello | 1,1 bis 3,1 % | 1,7 bis 4,3 % |
| Kontrabass | 1,7 bis 2,9 % | 2,7 bis 3,9 % |

Das ist an Cello und Kontrabass rund das Doppelte der Probe (§2). Die Probe rechnete mit AVX2 und FMA und ohne die Stegkraft. Mit
der thermischen Reibung (allein 4,6 % bei 48 kHz im Prüfstand) reicht das bei 96 kHz nicht unter die Grenze von 4,6 %; in 36-7
stehen 48 kHz (halbe Rechenzeit, 96,5 % gleiche Gruppe) und ein schnellerer Löser zur Wahl.
