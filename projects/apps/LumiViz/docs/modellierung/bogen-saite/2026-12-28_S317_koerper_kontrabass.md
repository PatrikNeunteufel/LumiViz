# Körper des Kontrabasses (36-5): zwei gemessene Bässe

> **Datum:** 2026-12-28 (Session 317, Opus 5.6)  
> **Stand:** gebaut nach BO16 a, aber nicht im Repo: die Lizenz der Messdaten ist ungeklärt (§5)  
> **Programme:** `proben/2026-12-28_S317_rau_lesen.py`, `…_rau_abgleich.py`, `…_guettler_lesen.py`, `…_guettler_achse.py`, `…_bass_fit.py`,
> `…_bass_optionen.py`, `…_bass_abstrahlung.py`, `…_iowa_hochton.py`, `…_bass_gebaut.py`, `2026-12-27_S316_wolf.cpp`  
> **Messdaten:** `…\cmake\samples\Klasse 3 - Bogen-Saite\Rau_FA2023_Impulsantworten` (nur im Archiv, ohne genannte Lizenz)

## 1 Quellen

**Rau, Smith & Abel 2023** (Forum Acusticum, Aufsatz CC BY 3.0) veröffentlichen ihre Rohdaten, darunter ein Kontrabass, eine Viola, zwei Celli:
Kraft, Geschwindigkeit (Laser), Beschleunigung und Schalldruck, fünf Schläge je Instrument. bs22 kannte nur die Abbildungen.

- **Einheiten:** SI. Die Beschleunigung ist bis 1 kHz die Ableitung der Geschwindigkeit, am Bass auf −1,9 bis +0,5 dB.
- **Eingangsmessung:** am Bass Re Y ≥ 0 von 45 Hz bis 8 kHz, Kohärenz bis 4 kHz 0,99 und mehr.
- **Gegenprobe:** Raus Celli liegen im Mittel 3 bis 4 dB unter Mansour und Maestre, seine Viola 5 dB unter der von Maestre (125 Hz bis 1,5 kHz). Das können andere
  Instrumente sein oder die Messung; die Fassung „+ 4 dB“ unten zeigt, was daran hängt.
- **Nicht genannt:** Messort und Richtung am Steg, ob die Saiten gedämpft waren, Lizenz der Daten.
- Abb. 8 des Aufsatzes zeigt dieselbe Stegkurve (102, 113, 217, 566 Hz mit denselben Höhen): ihr Bezug ist 1 s/kg.

**Guettler, Buen & Askenfelt 2008**, Abb. 7: ein großer Fünfsaiter, 20 bis 500 Hz, Betrag und Phase als Vektorgrafik. **Die Achse meint 10 · log |Y|:** aus dem
Betrag folgt über die Hilbert-Transformation die gezeichnete Phase mit Steigung 1,00 und Korrelation 1,00 (je Band 0,91 bis 1,00); bei
20 · log wäre sie 0,5. Gezeichnet ist die Phase der Impedanz mit umgekehrtem Vorzeichen.

## 2 Moden und Abstrahlung

| | Rau | Guettler |
|---|---|---|
| Bereich des Fits | 45 Hz – 6 kHz | 40 – 497 Hz |
| Moden, Fehler des Betrags je Band | 118; 0,26 – 0,64 dB | 55; 0,27 – 0,82 dB |
| Luftmode A0 | 68 Hz (0,009 s/kg) | 63 Hz (0,009 s/kg) |
| Hauptmoden | 102, 114, 115 Hz (bis 0,041 s/kg) | 90, 93, 98 Hz (bis 0,014 s/kg) |

Askenfelt 1982 nennt an vier viersaitigen Bässen A0 58 bis 68 Hz und T1 82 bis 114 Hz: beide Bässe passen.

**Iowa ff** (Ecke abgetrennt, dB gegen 170 Hz bis 1,4 kHz; einzelne Tonhöhen ungenau erkannt, besonders `sulE.ff.C2B2` und `sulE.ff.C3E3`):

| Band ab, Hz | 60 | 85 | 120 | 170 | 240 | 340 | 480 | 680 | 1000 | 1400 | 2000 | 2800 | 4000 | 5600 | 8000 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Iowa | 7,8 | 8,9 | 6,0 | 4,3 | −4,9 | 0,7 | −2,7 | −3,4 | 1,5 | −0,6 | −5,2 | −9,1 | −8,8 | −8,6 | −5,9 |
| Rau, eigener Schall | −2,0 | 6,8 | −3,3 | 7,4 | 2,4 | 2,7 | −1,8 | −7,4 | −2,5 | −1,7 | −10,4 | −13,1 | – | – | – |

**Gegenprobe des Verfahrens (BO14 a, BO15 a):** Raus Schalldruck je Kraft weicht vom Verlauf nach Iowa an der Viola um 4,0 dB ab (rms), an den Celli um 3,9 und 5,0 dB,
am Bass um 4,6 dB. Es sind andere Instrumente und ein nahes Mikrofon. Der Körper der Viola bleibt, wie er ist.

## 3 Die möglichen Körper

Schwelle BO2 a für den Kontrabass 22 / 12 / 4 LU, Tasten 28 bis 72. Abklingen gegen Iowa pizz. (1220 Teiltöne).

| | a: Rau, eigener Schall bis 340 Hz | Rau, nur Iowa | b: Guettler, Iowa | c: Cello × 0,6, Iowa |
|---|---|---|---|---|
| Spanne | **13,7** | 18,5 | 16,3 | 20,3 |
| größter Sprung | **11,9** | 17,3 | 15,4 | 19,7 |
| mittlerer Sprung | 3,0 | 3,6 | 3,0 | 3,5 |
| Abklingrate, Rechnung / Messung | 0,39 | 0,39 | 0,32 | 1,50 |
| davon in Faktor 1,5 / 2 | 21 / 35 % | 21 / 35 % | 20 / 34 % | 24 / 39 % |
| Wolfton | A♯2 (E- und A-Saite), G3 (A-Saite) | gleich | B1 (E-Saite), A3 (A-Saite) | nicht gerechnet |

Spalten mit Iowa: Mittel aus sechs Ziehungen der Vorzeichen; a: eine Rechnung, unter 340 Hz ist nichts gezogen.

- **Die gemessenen Kurven selbst springen in dieser Schätzung:** der Bass bis 13,2 LU, die Celli bis 12,3 und 16,1 LU, die Viola bis 6,4 LU. Die Schätzung (gleiche
  Stegkraft, kein Bogen, keine Rückwirkung) ist strenger als die gespielten Töne, an denen die Schwelle gesetzt ist. Das entlastet auch den Körper des Cellos (12,9 LU).
- **Gezogene Vorzeichen tragen in der Tiefe nicht:** unter 340 Hz liegen wenige starke Moden, ihr Zusammenspiel entscheidet. Bei Rau folgen Vorzeichen und Stärke je Mode aus dem
  Mikrofon (Fehler 33 %, Laufzeit 0,6 ms). Bis 240 Hz wird es 15,3 / 13,2 / 2,9 LU, bis 480 Hz 14,4 / 12,6 / 3,0 LU.
- **Energie:** bei a gehen höchstens 74 % der aufgenommenen Leistung in den Schall (bei 1,2 kHz), wenn das Mikrofon 0,21 m entfernt stand (Laufzeit des Fits). Der Schall
  beginnt aber erst nach 0,9 bis 1,2 ms, das wären 0,3 bis 0,4 m und mehr Leistung, als die Saite abgibt. Der Betrag ist also nicht gemessen; §5.
- **+ 4 dB** an Rau: Abklingrate 0,55, der Wolfton bei A♯2 stärker und auch auf der D-Saite.
- **Wolfton:** β 0,1, 0,1 m/s, 3 s, Halbtonschritte; Kräfte E 2 bis 8 N, A 1,25 bis 5 N, D 0,8 bis 3,2 N, G 0,5 bis 2 N. E2 auf der E-Saite hält schon am starren Steg nicht und zählt nicht.
- **Abklingen:** alle gemessenen Körper lassen gezupfte Töne zwei- bis dreimal zu lange klingen, wie am Cello (BO7 a, offen).

## 4 Was offen bleibt

- Lizenz der Rohdaten: anfragen (Mark Rau, Adresse in der README der Daten). Der Betrag der Stegkurve steht auch in Abb. 8 des Aufsatzes (CC BY 3.0),
  der Schalldruck des Basses nicht.
- Unter 60 Hz ist die Abstrahlung unsicher: keine Teiltöne bei Iowa, Kohärenz des Mikrofons 0,4.

## 5 Gebaut (BO16 a, Patrik 2026-12-28)

`asset/loop/instrument_bodies/make_double_bass.py <Rau-Ordner> --ziel <Ordner>` (rund 75 s). Das Skript trägt nur das Verfahren und liest die Messdaten; ins Repo schreibt
es nicht. **Körper und Beschreibung liegen neben den Messdaten** unter `Rau_FA2023_Impulsantworten/body/` und im Archiv.

- **Moden:** 127 gefittete (45 Hz bis 6 kHz, Fehler des Betrags 0,26 bis 0,74 dB je Band), eine stumme bei 22 Hz (2,9 kg), 62 gezogene bis 10 kHz, darüber der statistische
  Teil. In §2 waren es 118: der Fit läuft dort über ein etwas anderes Raster.
- **Abstrahlung:** bis 340 Hz ein reelles Gewicht je Mode aus dem Mikrofon (Fehler 35 %), darüber der Verlauf nach Iowa. **Betrag wie bei Cello und Viola:** der
  größte ohne Energiegewinn (Anteil 0,97 bei 1,2 kHz; unter 340 Hz höchstens 0,21). Das entspricht einem Mikrofon in 0,23 m.
- **Über 10 kHz** −8,8 dB, das Mittel von 2,8 bis 8 kHz: Annahme, Iowa zeigt dort keine Teiltöne.

| | gebaut | Schwelle |
|---|---|---|
| Spanne / größter / mittlerer Sprung | 15,4 / 11,9 / 3,0 LU | 22 / 12 / 4 LU |
| Abklingrate, Rechnung / Messung; in Faktor 1,5 / 2 | 0,39; 21 / 36 % | – (BO7 a) |
| Wolfton | A♯2 (E- und A-Saite), G3 (A-Saite); sonst nirgends | – |

**Prüfen:** der Fall `Loop body 31c-5d Guard` prüft mit `LUMIVIZ_EXTRA_BODIES=<Ordner>` auch Körper außerhalb des Repos und wird rot, wenn `double_bass` unter
`asset/loop/instrument_bodies` liegt.

**Seit 36-10d (S323)** liegen Kopien von Körper, Beschreibung und `bow_path.json` samt `double_bass.lvinst` und `double_bass_section.lvinst` in `asset/loop/local/`: von Git ignoriert, nicht in der Liste des Mitgelieferten, vom Programm dazugelesen. Der Fall `Instrument sources 36-10d` hält sie aus Repo und Paket.

**Wenn die Lizenz geklärt ist:** die Einträge in `.gitignore` und den Fall `Instrument sources 36-10d` entfernen, beide Instrumente mit dem Fall `Loop bow 36-10b` nach `asset/loop/instruments` schreiben (Katalog, Pegel, Zähler der Tests), beide Dateien des Körpers nach `asset/loop/instrument_bodies` kopieren, die Sperre im Skript und die Zeile `CHECK_FALSE` im Wächter ersetzen, README der
Körper, Kommentare in den zwei `Body.hpp`, `instrument_quellen.json` (`rau2023`, `shippable`). **Lehnt Mark Rau ab:** „a ohne Mikrofon“ aus BO16.
