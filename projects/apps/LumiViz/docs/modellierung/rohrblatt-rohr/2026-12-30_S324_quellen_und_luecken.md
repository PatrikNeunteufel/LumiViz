# Klasse 8, Rohrblatt: was belegt ist und was fehlt

> **Sitzung:** S324 (2026-12-30), Opus 5.6; erster Schritt der Stufe 37 (FK5-2 a), Grundlage für den Teilplan.  
> **Gelesen:** die Berichte der Werkbank [rb01](recherche/2026-12-30_S324_quellen_werkbank_rb01.md) (Quellen) und
> [rb11](recherche/2026-12-30_S324_grundlagen_werkbank_rb11.md) (Rechnung), die tragenden Seiten am Bild; Befunde je Seite in deren Kopf.  
> **Nichts geändert** an Vorlage und Programmcode. Nachgerechnet wurde nur linear, an der Schwelle, nicht im Zeitbereich.

## Ergebnis

- **Klarinette:** vollständig genug für einen Bau. Bohrung und alle 24 Löcher sind belegt.
- **Sopran-, Alt- und Tenorsaxophon:** das Blatt mit Lippe ist belegt, am Tenor gemessen. Es fehlen die Tonlöcher.
- **Oboe:** Kennlinie des Rohrblatts und Bohrung sind belegt, dazu liegen gemessene Impedanzen vor. Es fehlen Becher, Tonlöcher und
  die Schwingung des Rohrblatts.
- **Fagott:** Rohrblatt, Lippe und Blasdruck sind seit der Dissertation von Grothe am besten von allen belegt. Es fehlt die Bohrung in
  Zahlen. Ohne sie gibt es kein Fagott.

## Stand je Instrument

| Instrument | Bohrung | Tonlöcher | Blatt | Blasdruck | Messung zum Vergleich |
|---|---|---|---|---|---|
| Klarinette | belegt (Debut 2005 Tab. 3) | belegt, 24 Löcher; echte Griffe fehlen | belegt, mehrere Sätze (Gaillard 2024 Tab. A6, A7) | belegt | Gitter 1150–1450 Hz (Petersen 2020) |
| Sopransaxophon | Kegel 1,74°, Anfang 4,6 mm (Szwarcberg 2025 Tab. 1) | nur die zwei Registerlöcher (dieselbe Tabelle) | Steife (Nederveen, aus zweiter Hand) | fehlt | fehlt |
| Altsaxophon | nur aus der Vorlage | fehlen in Zahlen; Lage und Größe als Zeichnung (Ukshini 2025 Abb. 2) | Satz des Tenorblatts, am Alt verwendet (Colinot 2020); Druck zum Schließen 7,35 kPa (Doc & Vergez 2015) | belegt | Impedanz von vier Griffen als Abbildung (Petersen 2020, Doc & Vergez 2015, Colinot 2020) |
| Tenorsaxophon | nur Bericht und Rechnung | fehlen | belegt mit Lippe (Gaillard 2024 Tab. A7) | fehlt | fehlt |
| Oboe | belegt ohne Becher (Mamou-Mani Abb. 11) | fehlen | Kennlinie belegt (Almeida 2007), ohne Lippe; Resonanz und Dämpfung fehlen | belegt | Impedanz für B3, E5, F6 als Abbildung (Mamou-Mani) |
| Fagott | vermessen, aber nicht gedruckt (Grothe 2014 S. 34); S-Bogen 2,1 → 4,4 mm Radius auf 328 mm | nur neun Löcher mit langem Kamin, französisches Fagott von 1903 | belegt mit Lippe (Grothe 2014), Kunststoffrohr | belegt (Grothe 2014 Fig. 5.9; Fuks & Sundberg, eine Zeile unbrauchbar) | Impedanz für B♭1, F3, F4, Formanten, Pegel (Grothe 2014); Gitter 400–600 Hz (Petersen 2021) |

„Blasdruck belegt“ heißt: Fuks & Sundberg 1996, je Ton und Stärke, Werte in
[blasdruck_fuks_sundberg_1996.tsv](recherche/2026-12-30_S324_rb01_blasdruck_fuks_sundberg_1996.tsv).

## Was das Gegenlesen am Bild der Berichte ändert

### Die Saxophone kippen vor allem wegen des Blatts

Nach rb11 startet am Altsaxophon in der Tiefe eine höhere Mode zuerst, weil die Vorlagenbohrung dort |Z₂| > |Z₁| hat. Ein echtes Alt
hat das auch: am tiefen G♯ liest man |Z₁| ≈ 14 und |Z₂| ≈ 15 (Petersen 2020 Fig. 5), am hohen C 20 gegen 10,5 (Fig. 4). Die Bohrung
allein ist also kein Fehler.

Die Vorlage nimmt ein Klarinettenblatt mit 1500 Hz und q_r 0,4. Unter der Lippe eines Tenorspielers sind es 672 Hz und q_r 0,88
(Gaillard Tab. A7). Eingesetzt in die Rechnung von rb11, kleinstes γ je Mode 1 / 2 / 3:

| Taste | Zielmode | Vorlage | mit Lippe, Blattmasse der Vorlage | mit Lippe, Blattfläche 1 cm² |
|---|---|---|---|---|
| 49 | 1 | 0,514 / 0,428 / 0,424 falsch | 0,410 / 0,380 / 0,428 falsch | 0,418 / 0,418 / 0,574 gleichauf |
| 53 | 1 | 0,446 / 0,400 / 0,420 falsch | 0,384 / 0,382 / 0,602 falsch, knapp | 0,396 / 0,456 / 1,056 richtig |
| 57 | 1 | 0,404 / 0,386 / 0,436 falsch | 0,368 / 0,422 / – richtig | 0,388 / 0,576 / – richtig |
| 61 | 1 | 0,384 / 0,378 / 0,618 falsch | 0,362 / 0,644 / – richtig | 0,396 / 1,150 / – richtig |
| 65 | 1 | 0,366 / 0,392 / – richtig | 0,364 / – / – richtig | 0,420 / – / – richtig |
| 70 | 2 | – / 0,384 / 0,438 richtig | 0,830 / 0,424 / – richtig | 0,842 / 0,576 / – richtig |
| 76 | 2 | 1,176 / 0,376 / 1,110 richtig | 0,634 / 0,852 / – falsch | 0,698 / 1,580 / – falsch |

- **Ein fester Satz reicht nicht.** Was die Tiefe richtet, verdirbt die Höhe: Taste 76 liegt mit 659 Hz an der Resonanz des Blatts.
  Naheliegend ist, dass Spieler die Lippe nach oben fester stellen; belegt ist das hier nicht.
- **Vorbehalte:** Blattfläche in Tab. A7 nicht genannt (1 cm² ist angenommen), Registerloch wie in der Vorlage ×0,1. Der Druck zum
  Schließen ist aus diesem Satz mit 2 kPa viel zu klein (gemessen 7,35 kPa). Die Reihenfolge der Moden hängt an ζ, und das liegt mit
  0,48 nahe an den gemessenen 0,31 bis 0,45 (Doc & Vergez 2015).
- **Bestätigt am echten Alt (Colinot 2020):** am tiefen B (klingend D3, Taste 50) ist die erste Spitze der gemessenen Impedanz niedriger
  als die drei nächsten, abgelesen 6,6 / 8,6 / 10,3 / 9,2. Der Aufsatz nennt das erste Register dort oft schwer zu spielen. Ein Modell mit
  demselben Blattsatz (ω_r 4224 rad/s, q_r 1) bringt die gemessenen Schwingungsformen.
- Probe: [proben/2026-12-30_S324_schwellen_blatt_mit_lippe.py](proben/2026-12-30_S324_schwellen_blatt_mit_lippe.py).

### Die Oboe hat einen Maßstab

Mamou-Mani u. a. messen fünf Oboen mit Hülse, das Rohrholz ersetzt durch 253 mm³. Für B3 sind die Spitzen fast harmonisch, rund 235, 465
und 705 Hz mit 210, 320 und 335 MΩ (abgelesen). Die Vorlage hat f₂/f₁ zwischen 1,68 und 2,24, weil sie Rohr und Hülse als ein einziges
Volumen rechnet. Ein neues Modell lässt sich an diesen Kurven prüfen, bevor es einen Ton spielt.

### Das Fagott ist bis auf die Bohrung belegt

Grothe 2014 misst an einem Kunststoffrohr (Selmer 270M) mit künstlichem Mund und an fünf deutschen Fagotten:

| Größe | Wert | Stelle |
|---|---|---|
| Maße des Rohrs, Breite × Höhe bei 0 / 26,5 / 34 / 55 mm | 14,4 × 1,6 / 7,2 × 4,4 / 5,6 × 4,6 / 5,3 × 5,3 mm | S. 62 |
| Öffnung, Druck zum Schließen (aus dem Fluss) | 8,4 mm², 7,1 kPa | Tab. 3.2, S. 51 |
| Resonanz, Güte, Fläche, Masse | 1306 Hz, 4,3, 26 mm², 0,28 kg/m²; Güte und Fläche bis Faktor 2 unsicher | Tab. 3.2, S. 51 |
| Fluss und Druck zum Schließen über Lippenkraft und Lippenort | Formel mit Beiwerten für fünf Orte | Tab. 4.1, 4.2, S. 90 |
| Ersatzvolumen des Rohrs | 1,9 cm³, rund das Doppelte des echten | S. 35 |
| Blasdruck, Lippenkraft je Ton | 1,1 bis 12 kPa, 0 bis 7 N | Fig. 5.9, S. 106; Tab. 5.1, S. 119 |
| Pegel in 1,5 m, Formanten | 72 bis 95 dB; 540, 1200, 1900, 3100 Hz | Tab. 5.1, S. 119 |

Alle Seiten am Bild gelesen, nur S. 34 und 35 in der Textebene. Die Bohrung stammt von einem Wolf S2000; eine Anfrage beim Autor wäre der
kürzeste Weg zu den Maßen.

### Zwei Rechenfehler in rb11 ohne Folgen

Gl. (16) ist als Kehrwert gerechnet, der vordere Zylinder ist 12 mm zu lang. Zusammen höchstens 3 Cent, nur mit allen Löchern zu
38 Cent. Der Versatz der Klarinette von rund −80 Cent bleibt ungeklärt. Probe:
[proben/2026-12-30_S324_pruefung_rb11.py](proben/2026-12-30_S324_pruefung_rb11.py).

## Lücken, nach Gewicht

| Nr. | Lücke | Betrifft | Beste Spur |
|---|---|---|---|
| L1 | Bohrung und alle Löcher des Fagotts in Zahlen | Fagott | Grothe 2014 hat sie vermessen, aber nicht gedruckt: Autor anfragen; Auftrag `2026-12-30_rb21` |
| L2 | Tonlöcher der Saxophone, sonst Impedanz je Griff in Zahlen | Sopran, Alt, Tenor | Doc & Vergez und Colinot geben nur Abbildungen; Chen, Smith & Wolfe 2009 (UNSW), Lizenz ungeklärt; Auftrag rb21 |
| L3 | Tonlöcher und Becher der Oboe | Oboe | Nederveen 1969; Plitnik & Strong 1979; der Datensatz in OpenWInD trägt keine Messangabe und steht unter GPL v3; Auftrag rb21 |
| L4 | Resonanz und Dämpfung des Oboenrohrblatts, Wirkung der Lippe | Oboe | am Fagott geschlossen (Grothe 2014); Auftrag `2026-12-30_rb22` |
| L5 | Maße von Oboenrohr und Hülse | Oboe | am Fagott geschlossen (Grothe 2014 S. 62); Auftrag rb22 |
| L6 | Blatt am Alt und Sopran unter der Lippe, Verlauf über die Lage | Saxophone | Muñoz Arancón u. a. 2016 (Quelle von Tab. A7) im Original; dort auch der Widerspruch beim Druck zum Schließen; Auftrag rb22 |
| L7 | Echte Griffe der Klarinette | Klarinette | Grifftabellen; die Nummern der Löcher aus Debut Tab. 3 zuordnen; Auftrag rb21 |
| L8 | Blasdruck an Sopran und Tenor | Saxophone | Fuks & Sundberg 1999 (Alt vorhanden); Auftrag rb22 |
| L9 | Bezugsaufnahmen aller sechs Instrumente | alle | Iowa, TinySOL (1,03 GB, CC BY 4.0), VSCO 2 CE und VCSL (CC0), MIPCAT |

RO1 a (Patrik S324): erst die drei freien Arbeiten lesen, dann Aufträge für den Rest. L1 bis L5 entscheiden, ob Oboe und Fagott in dieser Stufe gebaut werden können. Für das Zurückstellen gilt FK5-2 a: je Instrument
einzeln vorlegen, erst nach der Suche.

## Was für den Teilplan schon feststeht

- **Klarinette zuerst.** Sie ist belegt, und an ihr lässt sich der Weg „Griffe aus Tonlöchern“ (rb11 Option A) prüfen.
- **Registerloch:** ein echtes Loch verstimmt die erste Mode (f₂/f₁ 2,18 bis 2,53 nach rb11), statt sie nur zu schwächen. Ob das obere
  Register damit sicher anspricht, zeigt erst der Zeitbereich.
- **Am Ton gemessen (S311):** Dynamik 2,2 bis 3,2 LU, Vibrato und Pitch ohne Wirkung. Beides liegt an der Vorlage, nicht an
  fehlenden Quellen, und gehört in den Teilplan.
