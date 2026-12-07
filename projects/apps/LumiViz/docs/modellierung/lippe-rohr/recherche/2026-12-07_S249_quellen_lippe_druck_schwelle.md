# 34m-5: Was die vorhandenen Quellen zu Lippe, Mundstück, Blasdruck und Schwelle tragen

> **Sitzung:** S249 (2026-12-07), Fable 5.2.  
> **Zweck:** Teilschritt 34m-5 des Teilplans 34m ([Konzept §6](../../../audio/Instrumente_IC_Konzept.md)), erster Teil:
> die Arbeiten unter `…\cmake\quellen\lippe-rohr\` (30 PDFs, Archiv `E:\archive\LumiViz\quellen\lippe-rohr`) auf die
> Größen gelesen, die LR5 a und LR6 a brauchen, und der Becher des Alphorns an Marcinnò u. a. 2026 Abb. 3b gegengelesen.  
> **Verfahren:** Textebene mit `pdftotext` durchsucht; jede Zahl unten an der genannten PDF-Seite gelesen, Tabellen und
> Formeln am Seitenbild (`pdftoppm`). Zwei Abbildungen sind vermessen, nicht geschätzt: Mattéoli Abb. 3 / 4 aus den
> Vektordaten der Seite (`pdftocairo -svg -f 6 -l 6`, dann
> [proben/2026-12-07_S249_svg_punkte.py](../proben/2026-12-07_S249_svg_punkte.py)), Marcinnò Abb. 3b aus den eingebetteten
> Rasterbildern (`pdfimages -png -f 4 -l 4`, Bilder 4 und 5, dann
> [proben/2026-12-07_S249_becher_abb3b.py](../proben/2026-12-07_S249_becher_abb3b.py) `<radius.png> <mittellinie.png> auswerten`;
> Gitterlinien als Achsen).  
> **Reichweite:** nur die 30 lokalen Arbeiten. Was dort fehlt, steht in §8 und geht als Auftrag 41 an die Werkbank
> (`…\cmake\LumiViz_Research\auftraege\2026-12-07_41_blech_lippe_druck_schwelle.md`, nicht gestartet).  
> **Belegkraft:** *gemessen* = Messung am Spieler oder Instrument in der Quelle; *Modellwert* = von den Autoren für eine
> Rechnung gesetzt; *abgelesen* = in dieser Sitzung aus einer Abbildung der Quelle bestimmt.

## 1. Antwort in Kürze

**Stand der Tabelle: nur die lokalen Arbeiten.** Was der Bericht 41 der Werkbank daran ändert (Schwellen der
Tenorposaune, Lippe und Schwellen der Trompete), steht in §10; das Urteil zum Haltepunkt in §11.

| Frage | Befund |
|---|---|
| Lippe der Posaune | Mattéoli u. a. 2021 Tab. 1 bestätigt (LR5 a). Die Güte 7 ist ein Modellwert; gemessen sind an Posaunisten 1,5–2,4 (Newton 2009). |
| Lippe der Trompete | Zwei Sätze von Modellwerten (Adachi & Sato 1995, Harrison-Harsley 2018), keine Messung, keine gemessene Schwelle. Der Satz, auf den Petiot u. a. 2025 verweisen, liegt nicht vor. |
| Lippe für Horn / Alphorn | Kein Satz von Lippenwerten. Gemessen sind Öffnungsflächen und Drücke im Mundstück am Horn (Stevenson 2009). |
| Mundstück der Posaune | Kesselvolumen und Kesseldurchmesser belegt; Engnis und Rückbohrung fehlen. |
| Gemessene Schwellen | Posaune: acht Werte aus Mattéoli Abb. 4 vermessen (0,65–5,75 kPa). Trompete, Horn, Alphorn: nichts. |
| Blasdruck je Ton und Stärke | Einzelwerte (Posaune 1,4 kPa an B♭2; Trompete mf 2,0–5,0 kPa je Lage als Modellwert). Die Messreihe dahinter ist Elliott & Bowsher 1982 und liegt nicht vor. |
| Schallpegel über den Umfang | Nichts Brauchbares. |
| Schmettern kegeliger Bohrungen | Die Formel des Brassiness-Potentials liegt vor (Logie 2012 Gl. 2.19); Myers u. a. 2012 selbst nicht. |
| Becher des Alphorns | Gegengelesen: Bogenlänge 591 mm (Werkbank 590 mm), Radius 51,5 mm bis 290 mm, dann auf 89,5 mm. |

## 2. Lippenwerte

### 2.1 Posaune

| Größe | Wert | Quelle | Belegkraft |
|---|---|---|---|
| 1 / µ | 0,11 m²/kg (µ 9,1 kg/m²) | Mattéoli u. a. 2021 Tab. 1, S. 6 | Modellwert, „mostly taken from Velut et al., 2017“ |
| Güte | 7,0 | ebd. | Modellwert |
| Breite | 12 mm | ebd. | Modellwert |
| Ruhespalt konstant | 0,5 mm | ebd. | Modellwert (Velut u. a. 2017) |
| Ruhespalt ∝ 1 / f | 0,074 m·Hz / f | ebd. | an Elliott & Bowsher 1982 angepasst |
| Ruhespalt je Ton | 0,55 / 0,43 / 0,38 / 0,29 / 0,24 / 0,21 / 0,20 mm bei 116 / 175 / 233 / 294 / 349 / 415 / 466 Hz | Mattéoli Abb. 3 (schwarze Punkte, dort aus Elliott & Bowsher 1982) | abgelesen aus den Vektordaten, ±0,005 mm |
| Güte der nach außen schlagenden Resonanz | 1,5–2,4, Mittel rund 1,8 | Newton 2009 §4.4.1–4.4.2 (PDF S. 132–136), Tab. 4.2 (PDF S. 141, gedruckt 119) | gemessen, zwei Posaunisten, Lippen im Mundstück, ohne Blasdruck |
| Lage dieser Resonanz | 38 Hz für den Pedalton 58 Hz; 55–58 Hz für B♭2 116 Hz; rund 100 Hz für F3 170 Hz | ebd. | gemessen |
| zweite, nach innen schlagende Resonanz | Güte 1,2–5, über dem gespielten Ton | ebd. | gemessen |
| Güte, andere Arbeiten | Elliott & Bowsher 0,5; Saneyoshi u. a. 5; Gazengel u. a. 2007 (Lippe am Klarinettenmundstück) 1,4–1,6 | Newton 2009 Tab. 4.2 | Angabe aus zweiter Hand |
| Güte im Modell mit zwei Freiheitsgraden | 1,5; Masse 1,5-mal die der Trompete, Breite 10 mm | Newton u. a. 2014 §2.3 (S. 3) | Modellwert, gewählt, um das gemessene Ziehen des Tons zu treffen |
| Breite der Öffnung | 11–15 mm (B♭2), 11–13 mm (F4) | Boutin u. a. 2015 S. 9, 11 | gemessen |
| Zeit geschlossen je Periode | 10 % (B♭2), 6 % (F4) | ebd. S. 11 | gemessen |

Zwei Dinge fallen auf. Die gemessene Güte liegt beim Drei- bis Vierfachen unter dem Modellwert. Und die gemessene
Resonanz der Lippe liegt bei rund der Hälfte bis zwei Dritteln des gespielten Tons, im Modell mit einem Freiheitsgrad
dagegen 5 % darunter (die roten Punkte in Abb. 4 stehen bei 0,95-mal dem Naturton). Das Modell mit einem
Freiheitsgrad ist also eine wirksame Beschreibung, deren Werte an Schwellen angepasst sind, kein Abbild der gemessenen
Lippe. Für LR5 a heißt das: geprüft wird an den gemessenen Schwellen (§5), nicht an den Lippenmessungen.

### 2.2 Trompete

| Größe | Adachi & Sato 1995 Tab. I (PDF S. 21, gedruckt 20) | Harrison-Harsley 2018 Tab. 6.1 (PDF S. 183, gedruckt 161) |
|---|---|---|
| Modell | zwei Freiheitsgrade (Schwenken und Strecken) | ein Freiheitsgrad, nach außen schlagend |
| Masse | m = 1,5 / ((2π)² · f_L) kg | 5,37 · 10⁻⁵ kg |
| Steife | k = 1,5 · f_L N/m | aus f_L |
| Fläche | Breite 7 mm, Lippenlänge 4 mm (Gelenk bei (0; 4) mm), Dicke 2 mm | 1,46 · 10⁻⁵ m² |
| Masse je Fläche | 5,9 / 2,9 / 1,9 kg/m² bei f_L 232 / 466 / 700 Hz (**umgerechnet in dieser Sitzung** als m / (7 mm · 4 mm), grob) | 3,7 kg/m² (m / Fläche) |
| Güte / Dämpfung | 3,0 offen, 0,5 geschlossen | „Lip damping“ 5 (Einheit nicht genannt) |
| Ruhespalt | Ruhelage x 1 mm, y −0,1 … 2,0 · 10⁻³ (als „cm“ gedruckt), je Ton so gestellt, dass die Lippen eben nicht anliegen | 0,29 mm |
| Breite | 7 mm | 10 mm |
| Lippenfrequenz | 60–700 Hz | 400–1000 Hz |
| Blasdruck | 2,0–5,0 kPa | 2,5–5,0 kPa |
| Belegkraft | Modellwerte; Geometrie „selected to be consistent with the dimensions of the lips put to a trumpet mouthpiece“ (S. 9); m ∝ 1 / f_L nach Elliott & Bowsher (S. 6) | Modellwerte, „found through a process of trial and error“ |

- Petiot u. a. 2025 und Soares u. a. 2025 tragen **keine** Lippenwerte. Petiot verweist auf Petiot & Gilbert 2013 (Acta
  Acustica 99) und zwei Tagungsbeiträge (FA 2023, Inter-Noise 2024); Soares regt die Trompete erzwungen an.
- Newton u. a. 2014 nennt für die Trompete Güte 5 „as used in previous work“ (Kemp u. a.); die Arbeit liegt nicht vor.
- Die Lippe V der Vorlage (µ 1,3, Güte 5, 10 mm, 0,29 mm) teilt Ruhespalt, Breite und die 5 mit Harrison-Harsley;
  ihr µ steht in keiner der gelesenen Arbeiten.

### 2.3 Horn und Alphorn

| Größe | Wert | Quelle | Belegkraft |
|---|---|---|---|
| Öffnungsfläche, Schwingweite | 12–13 mm² (zwei Spieler), 5,5 mm² (ein Spieler), Horn, F3 | Stevenson 2009 PDF S. 64 | gemessen |
| Druck im Mundstück, Hub je Periode | rund 2 kPa ohne Schmettern, 6–8 kPa mit (Horn F3, C4); Posaune 3 kPa und 8–10 kPa | Stevenson 2009 PDF S. 113–116 | gemessen (Mundstück, nicht Mund) |
| Mundstück des Versuchs | Schaft, Engnis und Rückbohrung eines Paxman 4C | Bromage 2007 PDF S. 114; Stevenson 2009 PDF S. 54 | Angabe ohne Maße |
| Lippenwerte für die Rechnung am Horn | „estimated to allow the lip model to oscillate“, keine Zahlen | Logie 2012 §4.2.2 (PDF S. 99) | — |
| Mundstück des Alphorns | Kessel 18,0 mm weit, 23 mm tief, Engnis 4,8 mm auf 15 mm | Schneider 1995 S. 15–16 (S246) | gemessen |

Für das Alphorn gibt es keine Arbeit mit Lippenwerten. Die Lage spricht für die Lippe der Posaune als Ausgang: Das
Fis-Alphorn spielt von 92 Hz (Naturton 2) bis rund 740 Hz, der Kessel ist enger als der der Posaune (18 gegen 25 mm)
und etwas weiter als der der Trompete (17,1 mm aus der Eingangsfläche 2,3 · 10⁻⁴ m², Adachi & Sato 1995 Tab. I). Das ist
eine Einordnung, kein Beleg.

## 3. Mundstück der Posaune

| Größe | Wert | Quelle |
|---|---|---|
| Kesselvolumen | 11,6 cm³ | Boutin u. a. 2013 S. 2 (das Versuchsmundstück „having the same cup volume …, diameter … and throat geometry as the original“) |
| Kesseldurchmesser | 25,3 mm | ebd. |
| Eingangsradius der Schablone | 12,86 mm; Mundstück und Mundrohr zusammen 261,45 mm, Ende 6,64 mm | Braden 2006 Tab. 5.1 (PDF S. 89, gedruckt 72); der Inhalt des Glieds ist nicht abgedruckt |
| Versuchsmundstück Edinburgh | nach Denis Wick 6BS, durchsichtig 12 ml gegen 9 ml des Vorbilds | Bromage 2007 PDF S. 65; Newton 2009 PDF S. 100 |
| Kesselvolumen, Kesseldurchmesser, Schaft historischer Mundstücke | Tabellen in Anh. D, E (Scan, Textebene unlesbar) | Myers 1998 Kap. 7; die Rückbohrung ist dort ausdrücklich nicht erfasst (PDF S. 68–69) |
| Resonanz eines Posaunenmundstücks | 565 Hz (Besson, EUCHMI 2830) | Myers 1998 Abb. 7.3 |

Es fehlen Durchmesser und Länge des Engnisses und der Verlauf der Rückbohrung. Ohne sie lässt sich das Mundstück nicht
als Abschnitte bauen (34m-6 Punkt 1). Als Prüfstein taugt die Resonanz: Kessel und Engnis müssen bei 500–600 Hz liegen.

## 4. Becher des Alphorns (Marcinnò u. a. 2026 Abb. 3b, S. 4)

Abgelesen aus den beiden eingebetteten Rasterbildern (geglättete Kurven, schwarze Linie; Achsen aus den Gitterlinien,
Auflösung rund 1 mm je Pixel in x, 0,12 mm im Radius). Die Abszisse der Abbildung ist die waagrechte Koordinate der
Form, nicht die Bogenlänge; die Bogenlänge ist aus der Mittellinie gerechnet.

| x mm | Mittellinie y mm | Bogenlänge s mm | Radius mm |
|---|---|---|---|
| 0 | 0 | 0 | 51,5 |
| 100 | 0 | 100 | 51,5 |
| 200 | 7 | 200 | 51,7 |
| 275 | 18 | 276 | 51,6 |
| 300 | 27 | 303 | 52,1 |
| 325 | 37 | 330 | 53,8 |
| 350 | 50 | 358 | 56,5 |
| 375 | 68 | 389 | 59,2 |
| 400 | 92 | 424 | 62,0 |
| 425 | 124 | 465 | 66,7 |
| 450 | 161 | 508 | 74,0 |
| 475 | 205 | 560 | 85,2 |
| 491 | 231 | 590 | 89,5 |

- Bogenlänge gesamt **591 mm**; die Werkbank hatte 590 mm abgelesen (S203). Die Pixelstufen der Mittellinie machen die
  Bogenlänge um höchstens 1 % zu lang.
- Der Becher ist die ersten 290 mm ein Rohr von 51,5 mm Radius (gleich R5, S. 7) und weitet sich erst dann. Bis 465 mm
  wächst der Radius fast gleichmäßig (rund 0,09 mm je mm), danach schneller. Das Ende hat 179 mm Durchmesser.
- Für 34m-6 Punkt 5 ist die Form damit nicht mehr angenommen. Offen bleibt, ob die Spitze 2 damit näher an die Reihe rückt
  (S246: einen Halbton oder mehr zu tief).

## 5. Gemessene Schwellen

**Posaune** — Mattéoli u. a. 2021 Abb. 4 oben (S. 6), rote Punkte, „experimental values of minimal threshold pressures
given by [Gilbert et al., 2018]“, an derselben Posaune wie die Rechnung. Aus den Vektordaten der Seite (Achsen aus den
Gitterlinien, logarithmische Ordinate), Fehler der Ablesung unter 1 %:

| Naturton | 1 (Pedal) | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Abszisse f_L Hz | 55,1 | 111,1 | 166,2 | 221,3 | 279,3 | 331,5 | 394,2 | 442,7 |
| Schwelle kPa | 0,65 | 1,06 | 1,45 | 2,14 | 2,76 | 3,21 | 4,73 | 5,75 |

**Berichtigt nach Bericht 41 (§10): Diese acht Werte gehören zur Bassposaune** (Courtois AC502, Bohrung 13,5 mm), an der
Mattéoli rechnet. Für die Tenorposaune gilt die Zeile in §10.

Die Abszisse ist die Lippenfrequenz am Tal, 0,95-mal der Naturton (Naturton 7: 0,97). Die Schwelle wächst vom zweiten
zum achten Naturton um den Faktor 5,4. Gegen die Analyse aus S246 an der Bohrung der Vorlage (Lippe M: 0,73 / 1,35 /
2,29 / 4,22 / 9,35 / 22,3 kPa an den Spitzen 2–7) heißt das: unten stimmt es, oben läuft die Rechnung um den Faktor 3–5
davon — das fehlende Mundstück (S246 §3). Die Tabelle ist die Zielgröße „Schwelle gegen die Messung“ der Posaune in
34m-6.

Wie die Schwellen gemessen sind (Spieler, künstlicher Mund, Kriterium), steht nur in Gilbert u. a. 2018 (französisch,
CFA); die Arbeit liegt nicht vor.

**Trompete, Horn, Alphorn:** keine gemessene Schwelle in den vorhandenen Arbeiten. Petiot u. a. 2025 rechnet Schwellen
(lineare Stabilitätsanalyse nach Velut u. a. 2017) und nennt keine Zahl außer „around 70 Pa“ Unterschied zweier Mundrohre.

## 6. Blasdruck und Pegel

| Instrument, Ton, Stärke | Druck im Mund | Quelle | Belegkraft |
|---|---|---|---|
| Posaune B♭2 | 1,4 kPa (Fehler unter 10 %) | Boutin u. a. 2015 S. 9 | gemessen, ein Beispiel, Stärke nicht genannt |
| Posaune B♭2, „normal playing“ | mittlerer Druckabfall über die Lippe rund 1,3 kPa | Boutin u. a. 2020 S. 11 | gemessen, im Text beiläufig genannt |
| Trompete mf, Lagen 1–6 (Pedal, B♭3, F4, B♭4, D5, F5) | 2,0 / 2,5 / 3,0 / 3,5 / 4,0 / 5,0 kPa | Adachi & Sato 1995 S. 9 | Modellwert, „chosen so as to match the measurements of mouth pressures“ nach Elliott & Bowsher 1982 (Lit. 19 → 5), „great variety among the trials and players“ |
| Trompete | 2,5–5,0 kPa | Harrison-Harsley 2018 Tab. 6.1 | Modellwert |
| künstlicher Mund an der Posaune, E3 | 0,7 / 1,2 / 1,4 / 1,6 / 2,2 / 3,0 kPa → 85 / 92 / 95 / 97 / 100 / 103 dB | Bromage 2007 Abb. 4.19 / 4.20 rechts, Legende (PDF S. 81–82); Abb. 4.13 zeigt dazu den mittleren Spalt über dem Druck (PDF S. 77) | gemessen am künstlichen Mund; Abstand des Mikrofons nicht nachgelesen |
| Posaune B♭1 mf | 98 dB bei einem, 102 dB bei einem anderen Spieler | Bromage 2007 PDF S. 72 | im Text als Beispiel genannt |

Am künstlichen Mund bringt eine Verdopplung des Drucks rund 8 dB (0,7 → 1,4 kPa: +10 dB; 1,4 → 3,0 kPa: +8 dB). Das
ist ein erster Anhalt für den Weg der Expression (LR6), aber an einem Ton und nicht am Spieler.

Eine Messreihe Druck je Ton und Stärke am Spieler und ein Pegel über den Umfang fehlen. Die Arbeit, auf die sich
Adachi & Sato und Mattéoli stützen, ist Elliott & Bowsher 1982 (J. Sound Vib. 83 (2), 181–217).

## 7. Schmettern

- **Brassiness-Potential:** B = (1 / L_ecl) · ∫ D₀ / D(x) dx mit L_ecl = c / (2 f₁), f₁ der Nenngrundton; B = 1 für ein
  zylindrisches Rohr, kleiner für weitende Bohrungen (Logie 2012 Gl. 2.19, PDF S. 45, gedruckt 24, am Seitenbild gelesen;
  dort nach Gilbert 2007 und Myers 2007). Aus der Bohrung des Alphorns lässt sich B damit rechnen.
- **Abstand bis zum Stoß** im Zylinder nach Hirschberg u. a. 1996 (Logie Gl. 2.16, nicht nachgelesen).
- Stevenson 2009 Kap. 4 misst Schmettern an Posaune und Horn (Druck im Mundstück, Öffnungsfläche); Werte in §2.3.
- Myers u. a. 2012 (die Zielgröße in 34m-6) liegt nicht vor; ebenso keine Messung an einer kegeligen Bohrung von der
  Länge eines Alphorns.

## 8. Was fehlt (Auftrag 41 an die Werkbank)

1. **Lippe der Trompete** für das Modell mit einem Freiheitsgrad, mit Quelle: Petiot & Gilbert 2013; Velut u. a. 2017;
   Fréour u. a. (Trompetenvergleich mit numerischer Fortsetzung); Kemp u. a.; gemessene Schwellen an der Trompete.
2. **Lippe für Horn / Alphorn:** Lippenwerte oder gemessene Schwellen und Blasdrücke am Horn, Alphorn oder einem
   anderen langen kegeligen Instrument.
3. **Elliott & Bowsher 1982:** Blasdruck, mittlerer Fluss und Lippenspalt je Ton und Stärke an Posaune und Trompete.
4. **Gilbert u. a. 2018:** wie die Schwellen der Posaune gemessen sind, Zahlen als Tabelle.
5. **Mundstück der Tenorposaune:** Engnis (Durchmesser, Länge), Rückbohrung, Kesseltiefe; ein benanntes Modell.
6. **Blasdruck je Ton und Stärke am Spieler** und **Schallpegel über den Umfang** für Trompete, Posaune, Horn, Alphorn.
7. **Myers u. a. 2012** und Schmettern an weitenden Bohrungen (Flügelhorn, Horn, Alphorn).

## 9. Haltepunkt nach den lokalen Arbeiten (Stand vor Bericht 41 — überholt durch §10)

| Instrument | Urteil | Begründung |
|---|---|---|
| Posaune | **ja** | Mattéoli Tab. 1 mit Ruhespalt nach Elliott & Bowsher, dazu acht gemessene Schwellen als Prüfung. Lücke benannt: die Güte 7 liegt über der gemessenen (1,5–2,4). |
| Trompete | **noch nicht** | Zwei Sätze von Modellwerten, die sich in Modell, Masse und Breite unterscheiden; keine gemessene Schwelle zum Prüfen. Der Satz hinter Petiot 2025 ist der naheliegende und fehlt. |
| Alphorn | **nein** | Keine Lippenwerte, keine Schwelle, kein Blasdruck. Ohne Fund der Werkbank bleibt die Lippe nach Mattéoli mit benannter Lücke (Kipppunkt LR5 a). |

## 10. Nachtrag nach Bericht 41 der Werkbank

Der Bericht liegt unverändert mit Kopf unter
[2026-12-07_S249_blech_lippe_druck_werkbank.md](2026-12-07_S249_blech_lippe_druck_werkbank.md); gegengelesen sind die
Stellen, die unten tragen (Kopf dort). Was sich an diesem Bericht ändert:

**Schwellen der Posaune (ändert §5).** Gilbert, Leblanc, Vergez 2018 (CFA, S. 1067–1070) messen an zwei Posaunen; Abb. 4
dort ist aus den Pixeln vermessen (Fehler unter ±10 Pa):

| Naturton | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| gespielt Hz | 57 | 116,5 | 173,8 | 232,7 | 293,9 | 347,8 | 414,7 | 465,2 |
| **Tenor** (Courtois 601, Mundstück Courtois 8, Bohrung 12 mm) Pa | 751 | 944 | 1372 | 1779 | 2333 | 2888 | 3916 | 5109 |
| Bass (Courtois, Mundstück Holton 181, 13,5 mm) Pa | 656 | 1070 | 1460 | 2161 | 2761 | 3225 | 4737 | 5751 |
| Tenor / Bass | 1,14 | 0,88 | 0,94 | 0,82 | 0,84 | 0,90 | 0,83 | 0,89 |

- Die Zeile Bass ist die aus §5 (auf ±25 Pa). **Zielgröße der Tenorposaune in 34m-6 ist die Zeile Tenor.**
- Gemessen ist der mittlere statische Druck im Mund beim *piano*-Spiel (vier Posaunisten, je zwei Folgen, Sonde zwischen
  den Lippen neben dem Mundstück), kein Einsetzen im strengen Sinn; die Autoren nennen den Vergleich mit der Analyse
  „au moins qualitativement“ (S. 1070, am Seitenbild). Die Schwelle der Analyse muss also **nicht über** diesen Werten
  liegen, darf aber deutlich darunter liegen.
- Die Lippe nach Mattéoli Tab. 1 ist an der Bassposaune gerechnet. Die Tenorposaune liegt an den Naturtönen 2–8 um
  6–18 % tiefer.

**Trompete (ändert §2.2 und §9).**

| Größe | Wert | Quelle |
|---|---|---|
| gemessene Schwelle, Naturton 2–6 (klingend B♭3, F4, B♭4, D5, F5) | 1047 / 1788 / 2477 / 3158 / 4109 Pa (Median, vier Trompeter, kleinster Druck im Mund, bei dem der Ton noch steht; Yamaha YTR 1335, Mundstück Bach 1-1/2 C) | Doc, Vergez & Hannebicq 2023 Tab. I (gedruckt S. 8) |
| Lippe, daran angepasst | µ 9 kg/m², Güte 20, Breite 12 mm; f_L 235 / 340 / 467 / 586 / 703 Hz; Ruhespalt 0,242 / 0,218 / 0,190 / 0,172 / 0,168 mm | ebd. Tab. II (gedruckt S. 30) |
| Schwelle, drei weitere Spieler | p ≈ K · f mit K 7 / 8 / 4 Pa/Hz | Fletcher & Tarnopolsky 1999 S. 877 |
| Pegel über dem Druck | rund 15 dB je Verdopplung des Blasdrucks, in der Sättigung rund 3 dB | ebd. S. 874 |
| höchster Blasdruck | rund 25 / 15 / 7 kPa (drei Spieler) | ebd. S. 875 |
| andere Sätze von Modellwerten | µ 2, Güte 3, 8 mm, 0,1 mm (Fréour u. a. 2020 Gl. 15, nach Velut u. a. 2017); µ 1,3, Güte 4–6, 10 mm, 0,5 mm (Petiot u. a. 2023 Tab. 2, „adjusted manually“) | Bericht 41 §2.2 |

- Doc gibt 4,5–5,9 Pa/Hz und liegt damit in der Spanne der drei Spieler von Fletcher (4–8 Pa/Hz). Das ist die
  unabhängige Prüfung; die Streuung zwischen Spielern ist ein Faktor 2.
- µ und Güte sind bei Doc nur als Paar bestimmt (Abb. 9 dort): jede Wahl auf einer Geraden trifft die Schwelle. Güte 20
  liegt weit über der gemessenen der Lippe (§2.1). Das Produkt Ruhespalt · f_L wächst von 57 auf 118 mm·Hz, der Ruhespalt
  folgt also **nicht** 1 / f wie an der Posaune.
- Die Anpassung gilt für die Bohrung der Messung. An der Trompete von LumiViz (Bohrung nach Soares u. a. 2025) wird der
  Ruhespalt je Naturton mit demselben Verfahren neu bestimmt oder die Abweichung der Schwelle ausgewiesen.
- Die Lippe V der Vorlage (µ 1,3, Breite 10 mm, Güte um 5) entspricht Petiot u. a. 2023 Tab. 2; dort von Hand gestellt,
  bis die Rechnung konvergiert.

**Horn und Alphorn (bestätigt §2.3).** Nichts gefunden: keine Lippenwerte, keine Schwelle, kein Blasdruck. Das Nächste
ist das Bariton-Saxhorn, das Velut (2016, 2017) mit dem Satz der Posaune rechnet (Modellwert).

**Mundstück der Posaune (ergänzt §3).** Denis Wick 6BS: Kessel 25,40 mm, Engnis 6,66 mm, Rückbohrung „V-type“
(Händlertabelle, Spaltenköpfe nicht neben der Zeile gefunden). Länge des Engnisses, Kesseltiefe und Verlauf der
Rückbohrung fehlen weiter.

**Schmettern (ergänzt §7).** Brassiness-Potential nach Myers u. a. 2010 Abb. 5 (am Seitenbild): Tenorposaune 0,70,
Bassposaune 0,70, Saxhorn basse 0,48, Wagnertuba 0,37, Tuba 0,39. Für Horn, Flügelhorn und Alphorn kein Wert; für das
Alphorn aus der Bohrung zu rechnen (Gl. 2.19).

**Weiter offen:** Elliott & Bowsher 1982 und Myers u. a. 2012 (nicht frei erreichbar), Fréour 2013 (McGill, Blasdruck an
der Posaune — frei, nicht geladen), Pegel über den Umfang für Posaune, Horn, Alphorn.

## 11. Haltepunkt: reichen die Quellen für eine eigene Lippe?

| Instrument | Urteil | Begründung |
|---|---|---|
| Posaune | **ja** | Mattéoli Tab. 1 mit Ruhespalt ∝ 1 / f, geprüft an der Zeile Tenor aus §10. Lücken benannt: Güte 7 gegen gemessene 1,5–2,4; der Satz ist an der Bassposaune gerechnet. |
| Trompete | **ja** | Doc u. a. 2023 Tab. II, an gemessene Schwellen angepasst; unabhängig geprüft an Fletcher & Tarnopolsky 1999. Lücken benannt: µ und Güte nur als Paar bestimmt, Ruhespalt je Naturton an der Bohrung der Messung. |
| Alphorn | **nein** | Keine Lippenwerte, keine Schwelle, kein Blasdruck. Es bleibt die Lippe nach Mattéoli mit benannter Lücke (Kipppunkt LR5 a). |
