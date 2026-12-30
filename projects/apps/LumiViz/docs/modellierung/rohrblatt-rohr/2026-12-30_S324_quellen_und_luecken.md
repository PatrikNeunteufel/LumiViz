# Klasse 8, Rohrblatt: was belegt ist und was fehlt

> **Sitzung:** S324 und S325 (2026-12-30), Opus 5.6; erster Schritt der Stufe 37 (FK5-2 a), Grundlage für den Teilplan.  
> **Gelesen:** die Berichte der Werkbank [rb01](recherche/2026-12-30_S324_quellen_werkbank_rb01.md) (Quellen) und
> [rb11](recherche/2026-12-30_S324_grundlagen_werkbank_rb11.md) (Rechnung),
> [rb21](recherche/2026-12-30_S325_bohrungen_werkbank_rb21.md) (Bohrungen, Tonlöcher) und
> [rb22](recherche/2026-12-30_S325_blatt_lippe_werkbank_rb22.md) (Blatt, Lippe, Blasdruck), die tragenden Seiten am Bild; Befunde in deren Kopf.  
> **Nichts geändert** an Vorlage und Programmcode. Nachgerechnet wurde nur linear, an der Schwelle, nicht im Zeitbereich.

## Ergebnis

- **Klarinette:** vollständig genug für einen Bau. Bohrung und alle 24 Löcher sind belegt.
- **Oboe:** Bohrung, Becher und alle Tonlöcher sind belegt (Nederveen & de Bruijn 1967). Es fehlt die Schwingung des Rohrblatts; dafür gibt
  es nur den gemessenen Satz vom Fagott.
- **Fagott:** Rohrblatt, Lippe und Blasdruck sind am besten von allen belegt (Grothe 2014). Bohrung und elf Hauptlöcher gibt es in Zahlen von
  vier frühen Heckel-Fagotten (Rachor); das erste stimmt ohne Anpassung auf −20 bis +56 Cent.
- **Sopran-, Alt- und Tenorsaxophon:** das Blatt mit Lippe ist belegt, am Tenormundstück gemessen. Die Tonlöcher fehlen weiter. Für Sopran und
  Tenor gibt es gemessene Impedanzen je Griff als Datei (UNSW, ohne Lizenzangabe, nur lokal), für das Alt nur Abbildungen.

## Stand je Instrument

| Instrument | Bohrung | Tonlöcher | Blatt | Blasdruck | Messung zum Vergleich |
|---|---|---|---|---|---|
| Klarinette | belegt (Debut 2005 Tab. 3) | belegt, 24 Löcher; echte Griffe fehlen | belegt, mehrere Sätze (Gaillard 2024 Tab. A6, A7) | belegt | Gitter 1150–1450 Hz (Petersen 2020) |
| Sopransaxophon | Kegel 1,74°, Anfang 4,6 mm (Szwarcberg 2025 Tab. 1) | nur die zwei Registerlöcher (dieselbe Tabelle) | Steife (Nederveen, aus zweiter Hand) | fehlt | Impedanz für 56 Griffe (UNSW, nur lokal) |
| Altsaxophon | nur aus der Vorlage | fehlen in Zahlen; Lage und Größe als Zeichnung (Ukshini 2025 Abb. 2) | Satz des Tenorblatts, am Alt verwendet (Colinot 2020); Druck zum Schließen 7,35 kPa (Doc & Vergez 2015); Lippenkraft je Note am künstlichen Mund (Ukshini 2023 Fig. 7) | belegt | Impedanz von vier Griffen als Abbildung (Petersen 2020, Doc & Vergez 2015, Colinot 2020) |
| Tenorsaxophon | nur Bericht und Rechnung | nur Radien als Abbildung (Jensch & Grothe 2021), Orte fehlen | belegt mit Lippe (Muñoz Arancón 2017, Quelle von Gaillard Tab. A7); schließt bei 4,0 bis 6 kPa | ein Beispiel im mf, 29 bis 40 hPa je Ton (Petiot 2017); am Zylinder p bis f 19 bis 36 hPa | Impedanz für 83 Griffe (UNSW, nur lokal) |
| Oboe | belegt mit Becher (Nederveen & de Bruijn 1967) | belegt, 22 Löcher, Griffe aus derselben Tabelle | Kennlinie belegt (Almeida 2007), ohne Lippe; Resonanz und Dämpfung fehlen; Rohr und Hülse belegt | belegt | Impedanz für B3, E5, F6 als Abbildung (Mamou-Mani); Gitter 1100–1600 Hz (Petersen 2021) |
| Fagott | belegt an vier frühen Heckel-Fagotten (Rachor), Vorgabe Heckel1; S-Bogen 2,1 → 4,4 mm Radius auf 328 mm (Grothe 2014) | elf Hauptlöcher belegt (Rachor), Nebenlöcher fehlen | belegt mit Lippe (Grothe 2014), Kunststoffrohr | belegt (Grothe 2014 Fig. 5.9; Fuks & Sundberg, eine Zeile unbrauchbar) | Impedanz für B♭1, F3, F4, Formanten, Pegel (Grothe 2014); Gitter 400–600 Hz (Petersen 2021) |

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

- **Ein fester Satz reicht nicht.** Was die Tiefe richtet, verdirbt die Höhe: Taste 76 liegt mit 659 Hz an der Resonanz des Blatts. Mit der
  anderthalbfachen Resonanz (1008 Hz) startet sie in der Bohrung der Vorlage richtig, und die Tasten 53 bis 70 bleiben richtig (S325).
  An echten Saxophonen reicht das oben nicht, siehe den nächsten Abschnitt.
- **Belegt ist die Spielregel dazu (S325):** Guillemain u. a. 2010 S. 10 messen am Alt, dass der Lippendruck im ersten Register mit der Note
  steigt, im zweiten im Mittel höher liegt und dass der Spieler vor jedem tiefen Ton die Lippe fast ganz löst, weil sonst das zweite Register
  zuerst anspricht. Eine Resonanz je Note hat niemand gemessen; ihr Verlauf ist im Modell zu stimmen.
- **Druck zum Schließen (S325):** die 2 kPa aus S324 entstanden mit einer angenommenen Öffnung. Gemessen schließt das Tenorblatt im *mf* bei
  rund 4,0 kPa (Muñoz Arancón 2017 Fig. 2.5c), dazu gehört H = 0,64 mm; bei zwei weiteren Spielern bei 4,5 bis 6 kPa (Fig. 3.18). Colinots
  „H = 17·10⁻⁵ m“ ist in der Quelle keine Öffnung. Von 4,0 bis 7,35 kPa bleibt die Reihenfolge der Moden gleich: 53 bis 70 richtig, 49
  gleichauf, 76 falsch.
- **Vorbehalte:** Blattfläche nicht genannt (1 cm² ist angenommen), Registerloch wie in der Vorlage ×0,1, der Blattsatz stammt von einem Spieler
  an einem Zylinder. ζ liegt je nach Druck zum Schließen bei 0,39 bis 0,53, gemessen sind 0,31 bis 0,45 (Doc & Vergez 2015).
- **Bestätigt am echten Alt (Colinot 2020):** am tiefen B (klingend D3, Taste 50) ist die erste Spitze der gemessenen Impedanz niedriger
  als die drei nächsten, abgelesen 6,6 / 8,6 / 10,3 / 9,2. Der Aufsatz nennt das erste Register dort oft schwer zu spielen. Ein Modell mit
  demselben Blattsatz (ω_r 4224 rad/s, q_r 1) bringt die gemessenen Schwingungsformen.
- Proben: [S324](proben/2026-12-30_S324_schwellen_blatt_mit_lippe.py), [S325](proben/2026-12-30_S325_schwellen_schliessdruck.py).

### An echten Saxophonen entscheidet die lineare Schwelle das Register nicht

Gerechnet an den gemessenen Impedanzen der UNSW (Chen, Smith & Wolfe 2009; 56 Griffe Sopran, 83 Tenor) mit dem Blattsatz des Tenors,
Druck zum Schließen 4,0 kPa ([Probe](proben/2026-12-30_S325_saxophon_unsw.py), S325). Tasten klingend; „richtig“ heißt, die gespielte Mode
hat die kleinste Schwelle.

| Bereich | Blatt 672 Hz | Blatt mit 0,5- bis 3-facher Resonanz |
|---|---|---|
| Tenor 45 | falsch (zweite Mode) | bei keinem Wert richtig |
| Tenor 46–50 | falsch (zweite Mode) | richtig nur tiefer, 0,5- bis 0,85-fach |
| Tenor 51–59 | richtig | |
| Tenor 60–64, zweites Register | richtig | |
| Tenor 65–71, zweites Register | falsch (erste Mode) | richtig nur höher, ab 1,25- bis 3-fach |
| Tenor 72–76, zweites Register | falsch (erste Mode) | bei keinem Wert richtig |
| Sopran 56–71 | richtig | |
| Sopran 72–88, zweites Register | falsch (erste Mode) | nur 72 (ab 2-fach) und 73 (3-fach) richtig |

- **Folge:** Diese Töne spielt jedes echte Instrument. Die kleinste lineare Schwelle ist im oberen Register also **kein** Maß dafür, was
  klingt. Das Registerloch schwächt die erste Mode nur (|Z₁| bleibt groß) und verstimmt sie: f₂/f₁ fällt am Tenor von 2,0 auf 1,79 bis 1,92,
  am Sopran bis auf 1,64. Welche Mode sich hält, muss der Zeitbereich zeigen, mit Ansatz und Zungenstoß.
- **Unten** passt das Bild zur Spielregel: der tiefe Bereich verlangt eine losere Lippe.
- **Stimmung:** mit der Nachgiebigkeit des Blatts nach UNSW (3,25 ml) liegen die Moden des Tenors auf −11 bis +17 Cent. Am Sopran (1,5 ml)
  fallen sie von −3 Cent unten auf −159 Cent an Taste 71, ohne Blatt liegen sie bis Taste 86 auf −27 bis +39 Cent. Warum, ist **offen**;
  beim Sopran gilt bis zur Klärung nur die Impedanz selbst.
- **Vorbehalt:** ein Blattsatz (Tenor) für beide, die Blattfläche von 1 cm² ist angenommen.

### Die Oboe hat einen Maßstab

Mamou-Mani u. a. messen fünf Oboen mit Hülse, das Rohrholz ersetzt durch 253 mm³. Für B3 sind die Spitzen fast harmonisch, rund 235, 465
und 705 Hz mit 210, 320 und 335 MΩ (abgelesen). Die Vorlage hat f₂/f₁ zwischen 1,68 und 2,24, weil sie Rohr und Hülse als ein einziges
Volumen rechnet. Ein neues Modell lässt sich an diesen Kurven prüfen, bevor es einen Ton spielt.

**Bohrung und Löcher (S325):** Nederveen & de Bruijn 1967 geben eine Mönnich-Oboe (Nr. 1055, 1962) vollständig, Dateien
[Bohrung](recherche/2026-12-30_S325_rb21_oboe_moennich1055_bohrung.tsv) und
[Löcher](recherche/2026-12-30_S325_rb21_oboe_moennich1055_loecher.tsv). (**Überholt durch 37-2:** diese Rechnung zählt das Rohrblatt doppelt, richtig sind 0,45 cm³ hinter dem Blatt.) Mit einem einzigen angepassten Wert, 0,25 cm³ am Eingang, liegen die
Töne B3 bis A♯4 zwischen 0 und +23 Cent, B4 bis D5 zwischen −17 und −62 Cent. An B3 stehen die Moden bei 1 : 2,01 : 2,90.
Probe: [proben/2026-12-30_S325_bohrungen_oboe_fagott.py](proben/2026-12-30_S325_bohrungen_oboe_fagott.py).

### Das Fagott ist belegt, die Bohrung nur an frühen Heckel-Fagotten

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

Alle Seiten am Bild gelesen, nur S. 34 und 35 in der Textebene. Die Bohrung des Wolf S2000 hat Grothe vermessen, aber nicht gedruckt.

**Bohrung in Zahlen (S325):** Rachors Vergleichsblatt gibt vier frühe Heckel-Fagotte vollständig, mit den elf Hauptlöchern F3 bis C2
([Tabelle](recherche/2026-12-30_S325_fagott_vier_heckel.tsv), am Seitenbild gelesen). Gerechnet mit S-Bogen und Ersatzvolumen aus Grothe 2014,
bezogen auf 440 Hz und ohne Anpassung ([Probe](proben/2026-12-30_S325_fagott_vier_heckel.py)), Abweichung in Cent:

| Ton | B♭1 | C2 | D2 | E2 | F2 | G2 | A2 | B2 | C3 | D3 | E3 | F3 | σ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Heckel1 | +15 | −2 | +11 | +2 | −20 | −12 | +7 | +18 | +44 | +56 | +11 | +6 | 21 |
| Heckel2 | +41 | +44 | +44 | +20 | +2 | +24 | +54 | +67 | +71 | +70 | +16 | −6 | 26 |
| Heckel3 | +49 | +41 | +41 | +12 | +1 | +23 | +37 | +33 | +18 | +12 | −36 | +0 | 24 |
| Heckel4 | +38 | +25 | +25 | −5 | −20 | −1 | +12 | +30 | +62 | +117 | +79 | +105 | 43 |

- **Heckel1 trägt am besten:** f₂/f₁ liegt zwischen 1,93 und 2,13, die Bohrung an den Löchern trifft das Profil auf 0,2 mm (am Loch C2
  0,8 mm). An Heckel4 ist der Flügel laut Einzelblatt „in bad state, too large“; das passt zu D3 bis F3.
- **Grenzen:** frühe Instrumente; ob die heutige Bohrung gleicht, ist nicht belegt. S-Bogen und Volumen stammen von einem anderen Fagott, die
  Nebenlöcher fehlen, 440 Hz ist auf dem Blatt eine Schätzung.

### Zwei Rechenfehler in rb11 ohne Folgen

Gl. (16) ist als Kehrwert gerechnet, der vordere Zylinder ist 12 mm zu lang. Zusammen höchstens 3 Cent, nur mit allen Löchern zu
38 Cent. **Nachtrag S325 (37-2):** auch der Druck von Gl. (16) ist falsch, richtig ist (1 + x)/(1 + x + x²). Der Versatz von rund −80 Cent
betraf nur den tiefsten Ton und ist erklärt: 38 Cent der Zylinder, 20 Cent die Luft (20 statt 26,85 °C), −33 bleiben
([Tonlöcher und Griffe](2026-12-30_S325_tonloecher_griffe.md)). Probe:
[proben/2026-12-30_S324_pruefung_rb11.py](proben/2026-12-30_S324_pruefung_rb11.py).

## Lücken, nach Gewicht

| Nr. | Lücke | Betrifft | Beste Spur |
|---|---|---|---|
| L1 | Bohrung eines **heutigen** Fagotts; Nebenlöcher | Fagott | zum Bauen reicht Heckel1 (Rachor). Orte aller 32 Löcher eines heutigen Heckel aus Petersen u. a. 2021 Abb. 7, Größen nur für zehn ([37-3](2026-12-30_S325_loecher_saxophon_fagott.md)); Anfrage bei Grothe |
| L2 | Tonlöcher der Saxophone | Sopran, Alt, Tenor | **Tenor geschlossen** (Jensch & Grothe 2021 Abb. 3, 4), Alt nur Orte (Ukshini & Dirckx 2025 Abb. 2), Sopran nicht gefunden; Ersatz: Orte aus der Tonhöhe ([37-3](2026-12-30_S325_loecher_saxophon_fagott.md), RO10 a). In rb21 nicht gefunden. Impedanz je Griff bei UNSW als Prüfgröße für Sopran und Tenor (ohne Lizenzangabe, daher nur lokal). Alt: Dissertationen Lefebvre 2010 und Colinot 2020 (für die Werkbank gesperrt), Nederveen 1969 |
| L3 | Tonlöcher und Becher der Oboe | Oboe | **geschlossen** (Nederveen & de Bruijn 1967) |
| L4 | Resonanz und Dämpfung des Oboenrohrblatts, Wirkung der Lippe | Oboe | in rb22 nicht gefunden; Ersatz: Satz des Fagotts (Grothe 2014). Letzte Spur: Dissertation Almeida 2006 |
| L5 | Maße von Oboenrohr und Hülse | Oboe | **geschlossen** bis auf die Höhe der Öffnung: 72 mm mit Hülse von 47 mm (Carral 2011 Tab. 2), Breite 7 mm, Fläche rund 2 mm² (Almeida 2007) |
| L6 | Blatt je Note unter der Lippe | Saxophone | Richtung belegt (Guillemain 2010), Lippenkraft je Note am Alt (Ukshini 2023), Resonanz je Note nicht gefunden: im Modell stimmen |
| L7 | Echte Griffe der Klarinette | Klarinette | [Lochfolge gerechnet](recherche/2026-12-30_S325_rb21_klarinette_lochfolge.tsv), vier Stufen doppelt. **Geschlossen in 37-2:** Griffe nach dem Woodwind Fingering Guide, die Zuordnung der Klappen ist ein Schluss aus Lage, Kamin und Stimmung |
| L8 | Blasdruck an Sopran und Tenor | Saxophone | Sopran nicht gefunden; Tenor nur im *mf*. Ersatz: Verlauf des Alts (Fuks & Sundberg 1996) |
| L9 | Bezugsaufnahmen aller sechs Instrumente | alle | Iowa, TinySOL (1,03 GB, CC BY 4.0), VSCO 2 CE und VCSL (CC0), MIPCAT |

RO3 a (Patrik S325): Rachors Vergleichsblatt und beide UNSW-Dateien geladen und ausgewertet.
RO1 a (Patrik S324): erst die drei freien Arbeiten lesen, dann Aufträge für den Rest. RO2 a (Patrik, 2026-12-30): beide Aufträge gestartet, die
Berichte sind da. **Oboe und Fagott lassen sich in dieser Stufe bauen**, kein Instrument muss nach FK5-2 a wegen fehlender Quellen sofort
zurückgestellt werden; am schwächsten steht das Altsaxophon.

## Aufnahmen für 37-1

Abgefragt am 2026-12-30 (S325). **Geladen** nach RO5 a sind Iowa vor 2012, TinySOL und VCSL (`samples\Klasse 8 - Rohrblatt\`), gemessen im
[Bericht 37-1](2026-12-30_S325_zielgroessen.md). Die übrigen drei Sammlungen sind nicht geladen.

| Sammlung | Instrumente | Stärken | Größe | Lizenz |
|---|---|---|---|---|
| Iowa MIS vor 2012, Tonleiterstücke | Klarinette, Sopran, Alt (beide mit und ohne Vibrato), Oboe, Fagott | pp, mf, ff | 279 MB, 82 Dateien | „without restrictions“ |
| Iowa MIS 2012, Einzeltöne stereo | dieselben fünf | nur ff | 192 MB, 248 Dateien | wie oben |
| TinySOL (Zenodo 3685367) | Klarinette, Alt, Oboe, Fagott, zusammen 458 Töne | pp, mf, ff | 1027 MB, nur als Ganzes | CC BY 4.0 |
| VCSL | Tenor, Tasten G♯1 bis E5 im Namen, jeder zweite Halbton | zwei Lagen ohne Bezeichnung (`vl2`, `vl3`) | 140 MB, 105 Dateien | CC0 |
| Good-Sounds (Zenodo 4588740) | auch Tenor und Sopran | nicht geprüft | 13,9 GB, nur als Ganzes | CC BY 4.0 |
| MIPCAT (Zenodo 7042528) | Klarinette mit Blasdruck und Blattlage, für 37-4 und 37-5 | ein Musikstück | 449 MB | CC BY 4.0 |

- **Tenor:** Iowa und TinySOL haben keines. Die alte Notiz „VCSL ohne Stufen“ (`ic/aufnahmen.md`) stimmt nicht, es sind zwei Lagen; welche
  Stärken sie meinen, sagt die Sammlung nicht; sie liegen im Median 5,1 LU auseinander. pp und ff hat der Tenor in der Tabelle der TU Berlin
  (Schallleistung, schon im Archiv), Good-Sounds ist dafür nicht nötig.
- **Sopran:** drei Stärken nur bei Iowa, also ohne Gegenprobe.

## Was für den Teilplan schon feststeht

- **Klarinette zuerst.** Sie ist belegt, und an ihr lässt sich der Weg „Griffe aus Tonlöchern“ (rb11 Option A) prüfen.
- **Registerloch:** ein echtes Loch verstimmt die erste Mode (f₂/f₁ 2,18 bis 2,53 nach rb11), statt sie nur zu schwächen. Ob das obere
  Register damit sicher anspricht, zeigt erst der Zeitbereich.
- **Am Ton gemessen (S311):** Dynamik 2,2 bis 3,2 LU, Vibrato und Pitch ohne Wirkung. Beides liegt an der Vorlage, nicht an
  fehlenden Quellen, und gehört in den Teilplan.
