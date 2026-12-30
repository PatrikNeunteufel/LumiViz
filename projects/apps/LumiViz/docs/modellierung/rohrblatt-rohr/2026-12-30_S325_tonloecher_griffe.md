# Klasse 8, Rohrblatt: Tonlöcher und Griffe (37-2)

> **Sitzung:** S325 (2026-12-30), Opus 5.6; Schritt 37-2 des Teilplans 37 (RO4 a).  
> **Gebaut:** Tonlöcher in `InstrumentModels/common/Tube`, die Bohrungen und Griffe von Klarinette, Oboe und Fagott in
> `InstrumentModels/woodwind/Bores` (`InstrumentModels` 0.82.0).  
> **Noch kein Kern:** gerechnet ist nur das Rohr, linear, ohne Blatt. Kein Instrument klingt dadurch anders.

## Ergebnis

- **Klarinette:** alle 33 Griffe von D3 bis A♯5 (klingend) liegen auf −33 bis +20 Cent, das erste Register im Mittel auf −5, das zweite auf −1.
  Die Weite der Duodezime trifft die Messung von Debut u. a. auf 7 Cent (rms), deren eigene Rechnung auf 9.
- **Oboe:** 27 Griffe von B♭3 bis C6. Das erste Register liegt auf +12 ± 13 Cent, mit einem angepassten Wert, dem Ersatzvolumen des Rohrblatts.
  Oben im zweiten Register ist sie zu hoch, bis +103 Cent an C6.
- **Fagott:** zwölf Griffe von B♭1 bis F3 auf −1 bis +72 Cent, ohne Anpassung. Die acht Töne dazwischen fehlen, weil Rachors Blatt die
  Löcher unter den Nebenklappen nicht nennt. Beides ist in [37-3](2026-12-30_S325_loecher_saxophon_fagott.md) weitergeführt.
- **Der alte Versatz der Klarinette ist erklärt.** Er betraf nur den tiefsten Ton (−89 Cent in rb11): 38 Cent, weil dort die Löcher um 12 mm
  verschoben waren, die Bohrung aber nicht; 20 Cent, weil mit 20 °C statt mit gespielter Luft gerechnet wurde. Es bleiben −33.

## 1. Das Tonloch

Ein Loch ist ein Seitenzweig der Bohrung, offen oder geschlossen. Die Matrix folgt Debut, Kergomard & Laloë 2005 Gl. (8) mit den Längen
(13) bis (15), (27). Registerloch und Klappe sind dasselbe Glied mit anderen Maßen. Vier Festlegungen:

| Stelle | Festlegung | Grund |
|---|---|---|
| Mündung | Flansch als Zylinder, b · (0,822 − 0,47 · (b/R)^0,8), R = Bohrung + Kamin | Grothe 2014 Gl. (2.23) nach Dalmont u. a. 2001; der Körper ist keine unendliche Wand |
| Gl. (16) bei Debut | nicht benutzt | gedruckt steht (1 + x)/(1 + x²), das steigt mit der Frequenz. Richtig ist (1 + x)/(1 + x + x²) (Grothe Gl. 2.22 ff.). Auch die Fassung aus S324 war falsch; bei tiefen Tönen wirkt es kaum |
| Verluste | Wandverluste im Kamin, Strahlungswiderstand Z · (kb)²/4 | Noreland u. a. 2013 Gl. (12) |
| Teller über dem Loch | Zuschlag `mouthExtraM`, Vorgabe 0 | keine Tabelle nennt die Höhe der Teller |

Die Löcher hören einander außen nicht (Lefebvre u. a. 2013), das ist eine bekannte Vereinfachung. Ohne Löcher rechnet `Tube` wie vorher.

**Abstrahlung:** `openingFlows` gibt den Fluss aus jedem offenen Loch und aus dem Becher, je Pa am Eingang. `radiatingFlow` fasst sie zu einer
Quelle gleicher Leistung zusammen. Am C4 der Klarinette kommen im Grundton 59 % aus dem ersten offenen Loch und nichts aus dem Becher; beim
achten Teilton (2093 Hz) trägt der Becher am meisten.

**Prüfung der Rechnung:** 20 Werte der Impedanz gegen dieselben Formeln, ein zweites Mal in Python geschrieben
([Bezug](proben/2026-12-30_S325_tonloch_bezug.py)). Ohne Wandverluste verlässt die Leistung am Eingang das Rohr vollständig durch die
Öffnungen (bis 10⁻⁶).

## 2. Klarinette

**Griffe:** nach der Tafel des Woodwind Fingering Guide. Welches Loch eine Klappe oder ein Ring bewegt, sagt keine Quelle; die Zuordnung ist ein
**Schluss** aus Lage, Kaminhöhe und Stimmung. Damit ist L7 geschlossen, mit dieser Belegkraft.

Abweichung von gleichstufiger Stimmung (440 Hz) in Luft von 26,85 °C, ohne Nachgiebigkeit des Blatts:

| Taste | Resonanz | Cent | f₂/f₁ | f₃/f₁ |
|---|---|---|---|---|
| D3 | 1 | −33 | 2,973 | 4,909 |
| D♯3 | 1 | −20 | 2,987 | 4,977 |
| E3 | 1 | −3 | 2,990 | 4,988 |
| F3 | 1 | +19 | 2,991 | 4,996 |
| F♯3 | 1 | +14 | 2,992 | 5,004 |
| G3 | 1 | +9 | 2,988 | 4,981 |
| G♯3 | 1 | 0 | 2,989 | 4,997 |
| A3 | 1 | −2 | 2,981 | 4,936 |
| A♯3 | 1 | +5 | 2,989 | 4,988 |
| B3 | 1 | −6 | 2,983 | 4,931 |
| C4 | 1 | −2 | 2,983 | 4,886 |
| C♯4 | 1 | −6 | 2,987 | 4,857 |
| D4 | 1 | −9 | 2,987 | 4,796 |
| D♯4 | 1 | −17 | 2,984 | 4,701 |
| E4 | 1 | 0 | 2,975 | 4,496 |
| F4 | 1 | −7 | 2,996 | 4,418 |
| F♯4 | 1 | −7 | 2,986 | 4,189 |
| G4 | 1 | −6 | 2,979 | 3,967 |
| G♯4 | 1 | −15 | 2,889 | 3,767 |
| A4 | 2 | −23 | 2,218 | 3,617 |
| A♯4 | 2 | −9 | 2,254 | 3,733 |
| B4 | 2 | +2 | 2,287 | 3,813 |
| C5 | 2 | +20 | 2,324 | 3,899 |
| C♯5 | 2 | +13 | 2,355 | 3,969 |
| D5 | 2 | +5 | 2,385 | 4,017 |
| D♯5 | 2 | −4 | 2,420 | 4,094 |
| E5 | 2 | −10 | 2,452 | 4,108 |
| F5 | 2 | +3 | 2,503 | 4,227 |
| F♯5 | 2 | −8 | 2,536 | 4,237 |
| G5 | 2 | 0 | 2,584 | 4,261 |
| G♯5 | 2 | +3 | 2,632 | 4,290 |
| A5 | 2 | +4 | 2,678 | 4,289 |
| A♯5 | 2 | −1 | 2,719 | 4,251 |

**Gegen die Messung von Debut u. a.** (f₂ gegen 3 f₁, 18,5 °C, geschrieben e bis a'):

| Rechnung | Abb. 13, ohne Registerloch: Mittel / rms | Abb. 14, mit Registerloch: Mittel / rms |
|---|---|---|
| hier, echte Griffe, Flansch als Zylinder | +0,3 / 7,1 Cent | −1,2 / 11,0 Cent |
| unendlicher Flansch | −0,4 / 7,4 | −2,1 / 11,7 |
| Löcher schrittweise offen statt echter Griffe | +5,2 / 8,3 | +4,6 / 10,3 |
| Rechnung der Autoren | −6,0 / 9,3 | – |

Der letzte Ton (a'♯, mit offenem Registerloch) liegt gemessen bei −63,6, hier bei −63,9 Cent.

**Gegen Petersen u. a.:** das Gitter der offenen Löcher sperrt ab A♯3 bis 1522 bis 1624 Hz (halbe Reflexion). Petersen 2020 nennt 1150 bis
1450 Hz, Petersen 2021 mit derselben Definition 1400 bis 1600. Unter A♯3 sind nur wenige Löcher offen, dort greift die Definition nicht
(2054 bis 2690 Hz). Verglichen ist damit die Grenze, nicht die Kurve je Griff.

## 3. Oboe

Nederveens Tabelle zählt ab der Spitze des Rohrblatts. Die Bohrung beginnt deshalb erst hinter ihm (26 mm); das Blatt ist ein Volumen am Eingang.
Die Probe aus rb21 rechnete beides zugleich, die 0,25 cm³ dort sind damit hinfällig.

| Ersatzvolumen | erstes Register: Mittel, σ | zweites Register: Mittel, σ |
|---|---|---|
| 0,25 cm³ (echtes Volumen, Mamou-Mani 253 mm³) | +81, 42 Cent | +149, 45 |
| 0,35 cm³ | +47, 20 | +91, 39 |
| 0,40 cm³ | +29, 12 | +63, 37 |
| **0,45 cm³** | **+12, 13** | **+36, 36** |

Gewählt sind 0,45 cm³, **angepasst**: rund das Doppelte des echten Volumens, wie Grothe es am Fagott findet. Der Wert gilt vorläufig. In 37-6
kommt das Rohrblatt als Teil des Kerns, dann muss es selbst nachgeben und auch das zweite Register richten.

| Taste | Resonanz | Cent | f₂/f₁ | f₃/f₁ |
|---|---|---|---|---|
| A♯3 | 1 | +30 | 2,023 | 3,018 |
| B3 | 1 | +11 | 2,024 | 3,042 |
| C4 | 1 | +17 | 2,018 | 3,037 |
| C♯4 | 1 | +11 | 2,012 | 3,035 |
| D4 | 1 | +32 | 2,007 | 3,052 |
| D♯4 | 1 | +24 | 2,004 | 3,087 |
| E4 | 1 | +17 | 1,995 | 3,080 |
| F4 | 1 | +10 | 1,997 | 3,166 |
| F♯4 | 1 | +4 | 1,994 | 3,197 |
| G4 | 1 | +8 | 2,000 | 3,267 |
| G♯4 | 1 | +11 | 2,010 | 3,314 |
| A4 | 1 | +10 | 2,018 | 3,223 |
| A♯4 | 1 | +22 | 2,064 | 3,320 |
| B4 | 1 | 0 | 2,091 | 2,955 |
| C5 | 1 | −20 | 2,147 | 3,147 |
| C♯5 | 1 | +23 | 2,229 | 2,920 |
| D5 | 1 | −10 | 2,245 | 2,797 |
| D♯5 | 2 | +28 | 1,982 | 3,055 |
| E5 | 2 | +13 | 1,972 | 3,049 |
| F5 | 2 | +8 | 1,974 | 3,136 |
| F♯5 | 2 | −1 | 1,973 | 3,168 |
| G5 | 2 | +9 | 1,980 | 3,240 |
| G♯5 | 2 | +20 | 1,992 | 3,287 |
| A5 | 2 | +27 | 1,984 | 3,168 |
| A♯5 | 2 | +78 | 2,030 | 3,267 |
| B5 | 2 | +77 | 2,057 | 2,905 |
| C6 | 2 | +103 | 2,113 | 3,098 |

**Gegen Mamou-Mani u. a.** (B♭3, alle Löcher zu, 253 mm³ am Eingang, 20 °C; Abb. 10 abgelesen): zehn Resonanzen hier wie dort. Die Höhen
treffen auf −0,3 ± 1,4 dB. Die Lagen sind im Mittel 58 Cent höher, mit einer Streuung von 17 Cent. Gemessen sind Oboen von Howarth, gerechnet
ist eine Mönnich; die Hülse ist dort 47 mm lang, hier 39,5 mm. Das erklärt einen Teil, der Rest ist **nicht geklärt**.

**Gitter:** 1334 bis 2350 Hz, Petersen nennt 1100 bis 1600. Sieben der zwölf Griffe liegen darüber.

Die Kamine der beiden Oktavlöcher sind nicht gedruckt; 6 mm wie bei den Nachbarn sind eine Annahme.

## 4. Fagott

| Taste | Cent | f₂/f₁ | f₃/f₁ |
|---|---|---|---|
| B♭1 | +31 | 2,083 | 3,088 |
| C2 | +17 | 2,130 | 3,102 |
| D2 | +31 | 2,139 | 3,106 |
| E2 | +23 | 2,110 | 3,137 |
| F2 | −1 | 2,091 | 3,147 |
| G2 | +8 | 2,023 | 3,111 |
| A2 | +28 | 1,962 | 3,014 |
| B2 | +38 | 1,929 | 2,873 |
| C3 | +63 | 1,942 | 2,826 |
| D3 | +72 | 1,938 | 2,537 |
| E3 | +28 | 1,994 | 2,335 |
| F3 | +24 | 2,018 | 2,210 |

Mit dem Ersatzvolumen 1,9 cm³ nach Grothe, 26,85 °C.

**Gegen Grothe 2014 Abb. 2.13** (vier heutige Fagotte, S-Bogen ohne Rohr; Spitzen aus den
[Vektordaten der Abbildung](proben/2026-12-30_S325_grothe_abb2_13.py)):

| Griff | die ersten zwölf Spitzen: Lage | Höhe |
|---|---|---|
| B♭1, alle zu | +56 ± 11 Cent | +4,6 ± 2,2 dB |
| F3, elf Löcher offen | −6 ± 62 Cent | +5,4 ± 4,2 dB |

- **Lage an B♭1:** ein gleichmäßiger Versatz. Eine Überschlagsrechnung mit einem glatten Kegel und 24 geschlossenen Löchern statt elf senkt die
  erste Spitze um rund 45 Cent. Die fehlenden Nebenlöcher erklären also den größeren Teil.
- **F3** ist damit nicht vergleichbar: gemessen sind mehr Spitzen, weil am heutigen Instrument andere Löcher offen stehen.
- **Dämpfung, in 37-3 geklärt:** die tiefste Spitze hat gemessen die Güte 8,7, im Modell 22; ihre Höhe ist gemessen 24, im Modell 51 MPa·s/m³.
  Am Verlustmodell liegt es nicht: Grothes Messung liegt schon am glatten Eichrohr 3,4 dB zu niedrig, und seine gerechnete Kurve hat zu wenige
  Punkte für diese Spitze ([37-3 §5](2026-12-30_S325_loecher_saxophon_fagott.md)). Ab 300 Hz fehlen 1 bis 1,7 dB.

**Gitter:** 378 bis 484 Hz, Petersen 2021 nennt 400 bis 600.

**Es fehlen** B1, C♯2, D♯2, F♯2, G♯2, A♯2, C♯3 und D♯3 sowie alles über F3; ergänzt in [37-3](2026-12-30_S325_loecher_saxophon_fagott.md) (RO12 a).

## 5. Was die nächsten Schritte übernehmen

- **37-3:** die Nebenlöcher und die hohe Lage des Fagotts zusammen mit den Löchern der Saxophone; Dämpfung des Fagotts.
- **37-4:** `fingeredBore` und `openingFlows` geben Impedanz und Abstrahlung je Griff.
- **37-6:** Ersatzvolumen der Oboe durch das Rohrblatt ersetzen, zweites Register prüfen.

Proben: [Messprogramm](proben/2026-12-30_S325_bohrungen_messung.cpp) mit [Bau](proben/2026-12-30_S325_bohrungen_bau.bat), alle Teile zusammen in
wenigen Sekunden. Test: `test_InstrumentModelsWoodwind` (`*37-2*`).
