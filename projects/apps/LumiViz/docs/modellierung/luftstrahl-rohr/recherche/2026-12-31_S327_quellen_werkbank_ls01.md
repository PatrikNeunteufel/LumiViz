> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-11-17_ls01_luftstrahl_quellen` (gestellt in LumiViz S202),
> Lauf vom 2026-11-17 (claude-opus-5-5).  
> **Unverändert abgelegt in S327** — nur dieser Kopf ist dazugekommen.  
> **Skripte, Seitenbilder, Abruflisten** liegen in der Werkbank unter `ergebnisse/2026-11-17_ls01_luftstrahl_quellen/`; die PDFs unter
> `…\cmake\quellen\luftstrahl-rohr\`, einige unter anderem Namen (`HERKUNFT.md` dort).  
> **Auswertung:** [Quellen und Lücken der Klasse 9](../2026-12-31_S327_quellen_und_luecken.md).
>  
> **Gegengelesen in S327 (am Seitenbild, wo nichts anderes steht):**
>
> - **Gestimmt haben:** Wolfe & Smith 2003 Table I und II, Yoshikawa & Kajiwara 2015 Table 1, 2 und Formel (3) (Δ_E in der Textebene),
>   Blanc u. a. 2010 Table I, II und S. 647, Fletcher 1975 Gl. (1) bis (5) und Table I, Auvray u. a. 2015 Table 1 und Gl. (15),
>   Castellengo 1999 Table I, Abel u. a. 2006 Table I; Edskes u. a. 2022 und der Wind bei Abel in der Textebene.
> - **Übersehen, Blockflöte mit Löchern:** Rucz & Kégl-Tourneix 2026 (`FA2026_000081.pdf`, geladen, aber „nicht gelesen“) geben eine
>   vermessene Kernspaltflöte mit sechs Löchern, Griffen, gemessener Tonhöhe und Pegel je Ton. CC BY 3.0, „Preliminary document“.
> - **Doch ablesbar:** Blanc Fig. 8 (Munddruck je Note, fünf Flöten) und Fletcher Fig. 1 (Blasdruck je Spieler, Note und Stärke).
>   Abgelesen in [Blockflöte](2026-12-31_S327_blasdruck_blanc_2010.tsv) und [Querflöte](2026-12-31_S327_blasdruck_fletcher_1975.tsv).
> - **Ebenfalls ablesbar, noch nicht getan:** Fletcher Fig. 3 (Teiltöne laut und leise für C4, C5, C6), Blanc Fig. 6, 7 und 9.
> - **Kopfzeile von Lücke 2 nicht zu eng lesen:** Fletchers ±50 % sind die Streuung zwischen Spielern und Stärken zugleich.
> - **Ségoufin 2000** ist als Bild lesbar: Kernspalt der Blockflöte 35 bis 50 mm lang, Höhe in der Größenordnung 1 mm (S. 20).
>   Gelesen sind dort nur S. 1 bis 24.
> - **Nicht gegengelesen:** die VAO-Tabellen (Deutung der Kürzel, Rechte), die Zenodo-Angaben, die Ladeliste.

---

# Bericht: Luftstrahl-Rohr — Bohrungen, Strahl und Kante, Blockflöte, Shakuhachi, Labialpfeifen

> **Auftrag:** `auftraege/2026-11-17_ls01_luftstrahl_quellen.md` (Reihe `luftstrahl-rohr`). **Datum:** 2026-11-17.
> **Modell:** claude-opus-5-5 (Claude Agent SDK). **Ablage:** `ergebnisse/2026-11-17_ls01_luftstrahl_quellen/`.
> **Reichweite:** 23 Websuchen, 9 Abrufe mit WebFetch (davon 4 gescheitert: DNS, Anubis, 403, 404), 30 rohe Abrufe mit
> Python/curl (21 Dateien erhalten — PDFs, JSON —, 9 gescheitert oder nur HTML-Fehlerseiten; alles Gespeicherte in
> `abrufe/INDEX.md`). Lokale Ablage
> `…\cmake\quellen\` durchsucht: für Klasse 9 nur Ernoult u. a. 2021 (Trompete/Bohrungsrekonstruktion), nicht einschlägig.
> **Nicht erreicht:** HAL (`hal.science`, Anubis-Botschutz — Verge u. a. 1994 und 1997), Acta Acustica bei EDP (403 —
> Rucz u. a. 2025), IOA-Proceedings (404), Repositorio UC Chile (DNS), Bak 1976 (über 20 MB, nicht gespeichert).
> **Seitenbilder** (Gegenprüfung von Tabellen und Formeln) unter `seiten/`; Geometrien als Text in
> `geometrie_floeten.txt`, `geometrie_VAO_*_Pfeifen.tsv`; Rechnungen in `fletcher_rechnung.py`, `vao_mensur.py`
> (Ausgabe `vao_mensur_ergebnis.md`).

**Vorweg — drei Korrekturen an der IC-Doku**, die aus diesem Lauf folgen:

1. Die Formel δ_d = (4/π)·√(2hW) steht wörtlich bei Auvray u. a. 2015 (S. 11) und wird dort **Verge u. a. 1994**
   zugeschrieben (J. Acoust. Soc. Am. 95, „Jet formation and jet velocity fluctuations in a flue organ pipe“), **nicht
   Verge 1997**. Das Original von 1994 war nicht erreichbar.
2. Zenodo 13919050 (Blockflöte Druck/PIV) stammt von **Titas Lasickas und Giuseppe Carlo Alp Caridi** (mdw Wien,
   Betreuer V. Chatziioannou), nicht von „Lottermoser“.
3. Fletcher 1975 („gesperrt bis 2037“ in `ic/quellen.md`) ist im ANU-Repositorium **frei abrufbar** (HTTP 200,
   2026-11-17) und hier gelesen.

---

## Lücke 1 — Bohrung und Tonlöcher Böhm-Querflöte und Altflöte

**Antwort in einem Satz:** Für die Böhm-Querflöte (Pearl PF-661) gibt es eine gemessene Tabelle mit Lochdurchmessern,
Lochorten und Bohrung (Wolfe & Smith 2003, Table I), aber ohne Kaminhöhen, Fußende und Kopfstückverlauf; für die
Altflöte wurde **keine** Geometrie gefunden.

| Instrument | Größe | Zahl | Einheit | Quelle (Seite) | Marke |
|---|---|---|---|---|---|
| Querflöte (Pearl PF-661, C-Fuß) | Lochorte, Lochdurchmesser, Bohrung je Loch (17 Löcher + Kork) | Tabelle → `geometrie_floeten.txt` §1 | mm | Wolfe & Smith 2003, Table I, S. 2264 | [wörtlich] (Bild) |
| Querflöte | Mundloch, Durchmesser gleicher Fläche | 11,5 | mm | ebd. | [wörtlich] |
| Querflöte | Bohrung am Mundloch / Korpus | 17,5 / 19,0 | mm | ebd. | [wörtlich] |
| Querflöte | Bohrung am Kork | 15,7 | mm | ebd. | [wörtlich] |
| Querflöte | Kork vor Mitte Mundloch | 17,5 | mm | ebd. (Zeile cork, −17,5); Wolfe u. a. 2001, S. 132 | [wörtlich] |
| Querflöte | Stimmzug bei den Messungen | 4 | mm | Wolfe u. a. 2001, S. 132 | [wörtlich] (Textebene) |
| Querflöte | Tonlöcher Korpus/Fuß | 13,2 … 15,5 | mm | Wolfe & Smith 2003, Table I | [wörtlich] |
| Querflöte | Register-/Trillerlöcher tr2, tr1 | 8,0 / 7,7 bei 201,0 / 218,3 | mm | ebd. | [wörtlich] |
| Querflöte | letztes Loch (C) bei | 557,8 | mm ab Mundloch | ebd. | [wörtlich] |
| Klassische und Barockflöte | dieselben Größen | Tabelle → `geometrie_floeten.txt` §1 | mm | ebd. | [wörtlich] |
| Querflöte | Endkorrektur am Mundloch der modernen Flöte (für deren Entwurf benutzt) | ≈ 42 | mm | Yoshikawa & Kajiwara 2015, S. 319 (zitiert dort eine Fremdquelle) | [wörtlich] (Textebene) |
| Altflöte (G) | Bohrung, Löcher | — | — | nicht gefunden | — |

- **Lizenz:** Wolfe & Smith 2003 „© 2003 Acoustical Society of America“ (S. 2263), als Reprint auf der UNSW-Seite frei
  lesbar; die Zahlen sind Messwerte (Fakten), eine CC-Lizenz gibt es nicht. Wolfe u. a. 2001 (JSV): „Copyright ©
  Academic Press“ (UNSW-Seite `anatomy.html`, [Werkzeug]).
- **Fehlt für ein Bohrungsmodell:** Kaminhöhen der Tonlöcher (bei Böhmflöten gezogene Kamine), die Lage des offenen
  Fußendes (Rohrlänge hinter dem C-Loch), der Verlauf der Verjüngung im Kopfstück (nur „17,5 am Mundloch, 19 im
  Korpus“), Mundlochkamin und Unterschnitt. Gesucht: UNSW-Seiten, Botros u. a. 2003 (SMAC, gelesen — keine Maße),
  Suche nach „Boehm flute tone hole chimney“, OpenWInD (keine Flötendatei im Netz gefunden). Nederveen (1998, Buch)
  soll Tabellen haben — nicht frei.
- **Altflöte:** gesucht in UNSW, Websuche „alto flute bore … tone hole“ (nur Herstellerseiten ohne Maße und ein
  Rechner mit widersprüchlichen Angaben). Einziger belegter Bezug: Fletcher 1975, Gl. (1) gilt laut Quelle „also …
  for performance on the alto (G) flute“ (S. 233, [wörtlich]) — das betrifft den Blasdruck, nicht die Bohrung.

## Lücke 2 — Strahl und Kante

**Antwort in einem Satz:** An der Querflöte sind Blasdruck p ≈ 0,008·ν mbar und Strahllänge l ≈ 1,8 + 100·ν^(−1/2) mm
an vier Spielern gemessen (Fletcher 1975), die Lippenöffnung als Oval 10:1 bis 20:1 mit höchstens 12 mm Breite; die
Formel für δ_d ist wörtlich belegt (Auvray 2015 nach Verge 1994), das Original nicht gelesen.

| Instrument | Größe | Zahl | Einheit | Quelle (Seite) | Marke |
|---|---|---|---|---|---|
| Querflöte | Blasdruck (Median, über Atmosphäre) | p ≈ 0,008·ν, Abweichung „mostly ±50 %“ | mbar, ν in Hz | Fletcher 1975, Gl. (1), S. 233 | [wörtlich] (Bild) |
| Altflöte (G) | Blasdruck | dieselbe Beziehung (Spieler C) | — | ebd. S. 233 | [wörtlich] |
| Querflöte | Dynamik | Spieler B, C: gleicher Druck pp…ff; A, D: Faktor ≈ 2 | — | ebd. S. 233 | [wörtlich] |
| Querflöte | Blasdruck nach Bouhuys (zum Vergleich, von Fletcher bezweifelt) | 7,5–13 (C4), 27–40 (A6) | mbar | ebd. S. 233 | [wörtlich] |
| Querflöte | Strahllänge Lippe–Kante (Median) | l ≈ 1,8 + 100·ν^(−1/2), alle Messungen ±20 % | mm | ebd. Gl. (2), S. 234 | [wörtlich] (Bild) |
| Querflöte | davon „dead interval“ (abgeschirmt) | 1,8 | mm | ebd. S. 235 | [wörtlich] (Textebene) |
| Querflöte | Strahllänge kaum mit der Dynamik verändert | „little or no adjustment“ | — | ebd. S. 234 | [wörtlich] |
| Querflöte | unbedeckte Breite des Mundlochs (Coltman) | 6 (C4) … 3,5 (G6) | mm | ebd. S. 234 | [wörtlich] |
| Querflöte | Lippenöffnung: Oval, Achsverhältnis | 10:1 bis 20:1 | — | ebd. S. 234 | [wörtlich] |
| Querflöte | Lippenöffnung: größte Breite (tief, laut) / hoch und leise | ≈ 12 / ≈ 5 | mm | ebd. S. 234 | [wörtlich] |
| Querflöte | daraus Höhe der Lippenöffnung | 0,6 … 1,2 (12 mm breit); 0,25 … 0,5 (5 mm) | mm | aus den beiden Zeilen darüber | [eigene Rechnung] |
| Querflöte | Vibrato | ≈ 5 Hz, 10 % Druckschwankung | Hz, % | ebd. S. 233 (Abstract) | [wörtlich] |
| Querflöte | Strahlgeschwindigkeit „typically … 20 to 60“ | 20 … 60 | m/s | UNSW `fluteacoustics.html` | [Werkzeug] |
| Blockflöte (Labor) | δ_d = (4·√(2hW))/π | Formel | — | Auvray u. a. 2015, S. 11, Ref. [38] = Verge u. a. 1994 | [wörtlich] (Bild) |
| Blockflöte (Labor) | Quellterm Δp_src = −ρδ_d/(WH)·d/dt((Q_in − Q_out)/2) | Formel (15) | — | Auvray u. a. 2015, S. 11 | [wörtlich] (Bild) |
| Blockflöte (Labor) | c_p = 0,4⟨u⟩, α_i = 0,3/h (antisymm.); c_p = 0,8⟨u⟩, α_i = 0,2/h (symm.) | — | 1/m | Auvray u. a. 2015, Table 1, S. 12 | [wörtlich] (Bild) |
| Blockflöte (Labor) | α_vc, b, y0 | 0,6; 2h/5; 0,1 mm | — | ebd. | [wörtlich] (Bild) |

**Nachgerechnet** ([eigene Rechnung], `fletcher_rechnung.py`; ρ = 1,2 kg/m³, U_j = √(2p/ρ), Laufzeit τ = l/(0,4·U_j)
wie im IC-Modell; l einschließlich der 1,8 mm „dead interval“):

| Note | f [Hz] | p [Pa] | l [mm] | U_j [m/s] | τ [ms] | τ·f |
|---|---|---|---|---|---|---|
| G3 (Altflöte) | 196,0 | 157 | 8,94 | 16,2 | 1,383 | 0,271 |
| C4 | 261,6 | 209 | 7,98 | 18,7 | 1,068 | 0,280 |
| C5 | 523,3 | 419 | 6,17 | 26,4 | 0,584 | 0,306 |
| C6 | 1046,5 | 837 | 4,89 | 37,4 | 0,327 | 0,343 |
| C7 | 2093,0 | 1674 | 3,99 | 52,8 | 0,189 | 0,395 |

Die Werte gelten an den Noten selbst (aus den Gleichungen, nicht abgelesen). τ·f steigt von 0,27 auf 0,40 — mit der
Annahme c_p = 0,4·U_j des IC-Modells sind Fletchers Druck und Länge also nicht auf einem festen τ/T; Fletcher selbst nennt
„some discrepancy which may be significant“ (Abstract) [wörtlich]. Für die Vorgabe der Blockflöte (h = 1, W = 4 mm) ist
δ_d = 3,60 mm, für Blancs Sopran 3,11 mm, Alt 3,67 mm [eigene Rechnung].

- **Widerspruch in der UNSW-Seite** ([Werkzeug]): „typically a few tens of kPa: enough to support a few tens of cm
  height difference in a water manometer“ — einige zehn cm Wassersäule sind einige kPa, nicht einige zehn kPa; Fletcher
  misst 0,16 … 1,7 kPa. Nicht verwenden.
- **Nicht gefunden:** Verge 1994 und 1997 im Original (HAL gesperrt); de la Cuadra 2005 (Diss. Stanford) und de la
  Cuadra u. a. 2008 („Analysis of flute control parameters …“, Acta Acustica — Repositorium UC Chile nicht
  erreichbar); Coltman 1966/1968 (JASA, nicht frei). Strahlbreite an der Kante: nur indirekt (Lippenöffnung).
- **Flötenroboter** Hurtado u. a. 2023 (FA2023, CC BY 3.0): künstliche Lippen 13 mm breit, 3,5 mm hoch, ≈ 29 mm²
  (S. 2744, [wörtlich], Textebene) — Maschine, keine Spielerdaten.

## Lücke 3 — Blockflöte

**Antwort in einem Satz:** Kanal, Labium und Rohr von fünf Barockblockflöten (Blanc u. a. 2010) und zwei Altblockflöten
(Castellengo 1999) sind gemessen, ebenso der Munddruck eines Spielers über die chromatische Leiter (300 … 3000 Pa für
die ganze Familie); einen Druck je Note als Zahlentabelle gibt es nur als Abbildung.

| Instrument | Größe | Zahl | Einheit | Quelle (Seite) | Marke |
|---|---|---|---|---|---|
| Sopran (barock) | W, H, D, h | 4,45; 9,48; 13,2; 0,67 | mm | Blanc u. a. 2010, Table I, S. 645 | [wörtlich] (Bild) |
| Alt (barock) | W, H, D, h | 5,60; 12,24; 17,5; 0,74 | mm | ebd. | [wörtlich] (Bild) |
| alle fünf | Tabelle (W, He, H, Lc, D, he, h) | → `geometrie_floeten.txt` §3a | mm | ebd.; „h and he are less accurate“ | [wörtlich] |
| Alt Rahma / Aura | Fenster l×h; Kernspalt am Ausgang | 12×4 / 11×4; 12×0,75 / 11×0,85 | mm | Castellengo 1999, Table I, S. 390 | [wörtlich] (Bild) |
| Familie | Munddruck beim Spiel | „between 300 Pa and 3000 Pa“ | Pa | Blanc u. a. 2010, S. 647 | [wörtlich] (Bild) |
| je Flöte | log(Munddruck) etwa linear über der Tonhöhe, Sprung an den höchsten Noten | — | — | ebd. S. 647, Fig. 8 | [wörtlich] |
| je Flöte | Reynoldszahl an der „transition note“ | 2200 … 2700 | — | ebd. Table II | [wörtlich] (Bild) |
| Labor-Blockflöte | W, H, h, Innendurchmesser | 4; 12; 1; 19 | mm | Auvray u. a. 2015, S. 5 und S. 12 | [wörtlich] |
| Blockflöte (Mundtöne) | Drücke der Messung | 26 / 45 / 67 mm WS = 255 / 441 / 657 Pa | Pa | Castellengo 1999, S. 7 (PDF) | [wörtlich] (Textebene) |

- **Gegen die Vorgabe** ([eigene Rechnung]): die IC-Blockflöte (Sopran C5–C7) rechnet mit Rohr ⌀ 19 mm, h = 1 mm,
  W = 4 mm, Mund 12 mm und Druck 150 … 600 Pa. Die gemessene Sopran hat ⌀ 13,2 mm, h = 0,67 mm, W = 4,45 mm, Kanal
  9,48 mm; Auvrays 19 mm gehören zu einer Laborflöte in Alt-Größe. Die Familie spielt bei 300 … 3000 Pa —
  die obere Grenze 600 Pa der Vorgabe liegt im unteren Teil dieses Bereichs. Welche Sopran-Noten welchen Druck
  brauchen, steht nur in Fig. 8 (logarithmische Achse, nicht abgelesen).
- **Zenodo 13919050** (CC BY 4.0, Lasickas & Caridi 2024): 31 Dateien, 44,0 GB; davon die Druckdateien
  `TH*_pressure.wav` (8 Kanäle: Munddruck, 5 Druckorte im Rohr, Audio außen, Laser-Synchronisation) je 62–66 MB, zusammen
  ≈ 0,5 GB — das sind die Dateien, die den Druck setzen; die PIV-Felder (`ui*/vi*.mat`, je 2,7 GB) nicht. Inhalt aus der
  Zenodo-API (`abrufe/zenodo_13919050_record.json`) [wörtlich als Feldinhalt]. Druck je Note steht dort nicht als Zahl.
- **Bak 1976** („A physical and physiological study of blowing technique in recorder playing“, ARIPUC; Blasdruck je Note
  an F-Altblockflöten) — PDF über 20 MB, nicht gespeichert → Ladeliste.

## Lücke 4 — Shakuhachi

**Antwort in einem Satz:** Eine vollständige gemessene Bohrung mit allen fünf Tonlöchern (Ort, Durchmesser, Länge) und
die Endkorrektur am Mundende je Griff liegen vor (Yoshikawa & Kajiwara 2015); Abstand Lippe–Kante und Lippenspalt beim
Spiel wurden **nicht** gefunden.

| Instrument | Größe | Zahl | Einheit | Quelle (Seite) | Marke |
|---|---|---|---|---|---|
| Shakuhachi (Ranpo Yokoyama) | Bohrung in 14 Elementen + 5 Tonlöcher | Tabelle → `geometrie_floeten.txt` §2 | mm | Yoshikawa & Kajiwara 2015, Table 2, S. 320 | [wörtlich] (Bild) |
| ebd. | Länge der Bohrung | 540 | mm | ebd. | [wörtlich] |
| ebd. | Bohrung am Mundende / engste Stelle / Fuß | 20,3 / 15,6 / 17,8 | mm | ebd. | [wörtlich] |
| ebd. | Tonlöcher Innendurchmesser | 9,8 … 10 | mm | ebd. | [wörtlich] |
| ebd. | Tonlöcher Länge | 7,0 … 9,4 | mm | ebd. | [wörtlich] |
| ebd. | Endkorrektur Mundende Δ_E (Griffe A–G) | 37,1; 43,1; 33,9; 44,7; 48,4; 35,5; 41,6 | mm | ebd. S. 319 | [wörtlich] (Textebene) |
| ebd. | gespielte Frequenzen je Griff und Register (Griffe A–G, 1.–4. Register) | Tabelle | Hz | ebd. Table 1, S. 315 | [wörtlich] (Bild) |
| ebd. | Strahlungsimpedanz am Fuß: Z_c[0,25(ka0)² + ik(0,7a0)] | Formel (3) | — | ebd. S. 320 | [wörtlich] (Bild) |

- **Gegen die Vorgabe** ([eigene Rechnung]): die IC-Shakuhachi ist ein Zylinder r = 10,5 mm; die gemessene Bohrung
  wechselt zwischen 15,6 und 20,3 mm Durchmesser (Radius 7,8 … 10,15 mm), die Tonlöcher sitzen 119 … 320 mm über dem Fuß.
  Die Endkorrektur am Mundende (34 … 48 mm) ist groß gegen das Rohr — sie ersetzt in der Rechnung der Quelle das ganze
  Utaguchi.
- **Gesucht und nicht gefunden:** Utaguchi-Maße mit Quelle (nur ein Museumsdatensatz „nur Bericht“, schon in der IC-Doku),
  Abstand Lippe–Kante und Lippenspalt beim Spiel, Blasdruck. Gesucht: J-STAGE (Yoshikawa), Websuche „shakuhachi
  utaguchi dimensions“ (nur Bauer-Seiten ohne Messung).
- **Lizenz:** J-STAGE, „© 2015 by The Acoustical Society of Japan“ (laut IC-Doku; im PDF nicht gesondert geprüft).

## Lücke 5 — Labialpfeifen der Orgel

**Antwort in einem Satz:** Gemessene Pfeifenmaße liegen für zwei historische Orgeln je Pfeife vor (VAO Leipzig: 465
Pfeifen, darunter drei Prinzipal-Register aus Metall mit Halbierung der Mensur je 15,6 … 16,4 Halbtönen, Labiumbreite
0,24·Umfang, Aufschnitt 0,32 … 0,33·Labiumbreite); Kernspalt 0,4 mm und Winddruck 160 Pa an einer Pfeife, 5 … 10 cm WS
als üblicher Bereich; Töpfer im Original nicht gelesen.

| Instrument | Größe | Zahl | Einheit | Quelle (Seite) | Marke |
|---|---|---|---|---|---|
| Silbermann, Prinzipal 4′ (Metall) | Halbierung der Mensur | 15,6 | Halbtöne | VAO-Manifest 22151507 → `vao_mensur_ergebnis.md` | [eigene Rechnung] aus [wörtlich] (Feldinhalt) |
| Silbermann, Oktave 2′ | Halbierung | 16,4 | Halbtöne | ebd. | [eigene Rechnung] |
| Silbermann, Quinte 1⅓′ | Halbierung | 21,7 | Halbtöne | ebd. | [eigene Rechnung] |
| Silbermann, Prinzipal 4′ / Oktave 2′ | LB/(π·D) (Labiumbreite / Umfang) | 0,236 / 0,241 | — | ebd. | [eigene Rechnung] |
| Silbermann, Prinzipal 4′ / Oktave 2′ | AH/LB (Aufschnitt / Labiumbreite) | 0,318 / 0,329 | — | ebd. | [eigene Rechnung] |
| Silbermann, Prinzipal 4′, Taste 48 (2′-Pfeife) | Durchmesser Mitte gegen Normmensur | 45,5 gegen 55,0 → −4,4 | mm; Halbtöne | ebd.; Normmensur 155,5 mm an 8′ C, Halbierung je 16 HT | [eigene Rechnung] |
| Cuntz, Prinzipal 2′ | Halbierung; LB/(πD); AH/LB | 16,0; 0,232; 0,295 | — | VAO-Manifest 22151203 | [eigene Rechnung] |
| Gedackt (Holz), Schuke-Kleinorgel E3/F3 | Kernspalt; Aufschnitt; Aufschnittbreite; lichter Querschnitt | 0,4; 7; 37; 37 × 48 | mm | Abel u. a. 2006, Table I, S. 10 | [wörtlich] (Bild) |
| ebd. | Winddruck | 160 (σ = 6) | Pa | ebd. S. 10 | [wörtlich] (Textebene) |
| Prinzipal (Metall), zwei Pfeifen | ⌀; Länge; Mund l×h; Kernspalt | 28 / 26; 291 / 225,5; 20,5×5 / 20×4; < 0,5 | mm | Castellengo 1999, Table I, S. 390 | [wörtlich] (Bild) |
| offene Metallpfeifen | üblicher Winddruck | „usual blowing pressure of 7 cm water“; „regular … 5–10 cm water“ | cm WS | Edskes u. a. 2022 (arXiv 2203.15042), S. 1–2 und S. 7 | [wörtlich] (Textebene) |
| ebd. | Überblasen | „as little as < 20% higher pressure already leads to overblowing“ | % | ebd. S. 7 | [wörtlich] (Textebene) |
| offene Metallpfeifen | L; D | 562; 40 und 44 | mm | ebd. Fig. 1, S. 3 | [wörtlich] (Textebene) |
| Normmensur | 155,5 mm an 8′ C, Labiumbreite ¼ Umfang, Halbierung „on the 17th note“ | — | — | Wikipedia „Organ flue pipe scaling“ | [nur Zusammenfassung] |

- **Umrechnung** ([eigene Rechnung]): 5 / 7 / 8 / 10 cm WS = 490 / 686 / 785 / 981 Pa. Die Vorgabe 785 Pa (80 mm WS)
  liegt in Edskes' Bereich.
- **Gegen die Vorgabe** ([eigene Rechnung]): Halbierung je 16 HT — an den Metall-Prinzipalen der Silbermann-Orgel 15,6 und
  16,4 HT gemessen (Ausgleichsgerade log2 D über alle 48 Tasten 36–84; beim Prinzipal 4′ sind die tiefsten Pfeifen aus Holz
  und gehen mit dem flächengleichen Durchmesser ein; Quinten und Mixtur weichen ab, die Mixtur hat Repetitionen). Labiumbreite ¼ Umfang (0,25) — gemessen 0,236 … 0,241. Aufschnitt ⅓ der Breite — gemessen 0,318 …
  0,333. **Kernspalt 1 mm** — beide Messungen kleiner (0,4 mm; < 0,5 mm). Die VAO-Daten enthalten **keinen** Kernspalt
  und **keinen** Winddruck (Suche im Manifest nach „Winddruck“, „mm WS“, „Kernspalt“: nichts).
- **Deutung der VAO-Kürzel ist [eigene Einschätzung]** — das Manifest enthält keine Definition; die Messtabellen
  (Workbooks) liegen nur in den `.vao`-Containern. Gedeutet: GesL Gesamtlänge, KL Körperlänge, AH Aufschnitthöhe,
  LB Labiumbreite, B/T lichte Breite/Tiefe (Holz), MS Materialstärke (Holz 4,7–16 mm, Metall 0,3–0,5 mm), DmL/DmM
  Durchmesser am Labium / in der Mitte, U Umfang. Gestützt: U/(π·DmM) = 1,002 … 1,018 in allen Metallregistern.
  Für Holzpfeifen ist D = 2√(B·T/π) gerechnet (gleiche Fläche) — eine Annahme. Die Tastenzahl ist die Taste des
  Manuals; Silbermann hat eine kurze Oktave (48 Tasten 36–84).
- **Rechte der VAO-Daten — Widerspruch:** Zenodo und README nennen CC BY-SA 4.0 („Dominik Ukolov confirmed on
  2026-09-08 that all three complete datasets use CC BY-SA 4.0“, README S. 2 [wörtlich]); im Manifest steht beim
  Release-Protokoll: „Publication remains prohibited pending rights review and explicit approval.“ [wörtlich, Feld
  `scientific.protocols[release-build].procedure`]; das README nennt den Stand „Prepared correction candidate“. Vor einer
  Übernahme klären (F-5).
- **Nicht gelesen:** Töpfer (Lehrbuch der Orgelbaukunst 1855; Theorie und Praxis des Orgelbaues 1888) — Digitalisate
  laut Wikisource vorhanden, nicht abgerufen; Mahrenholz; Rucz u. a. 2025 (Acta Acustica, aacus240117 — 403);
  Woolley & Apostoli (IOA — 404); Angster/Miklós.

## Lücke 6 — Anblasgeräusch und Flatterzunge

**Antwort in einem Satz:** Weder ein gemessener Pegel des Anblasgeräuschs gegen den Ton (in dB) noch Rate und Tiefe der
Flatterzunge wurden gefunden.

- Gesucht: Websuchen „flute breath noise level dB“, „flutter tongue … modulation frequency Hz“, „frullato rate“;
  gelesen: Castellengo 1999 (Einschwingen, Mundtöne — nur Spektrogramme, ein Abstand „9 dB“ zwischen Linien der Darstellung,
  keine Rauschpegel), Fletcher 1975 (Vibrato, kein Geräusch). Nur Artikel ohne Messung (künstlerische Forschung, Lehrseiten).
- Was es gibt: Vibrato der Querflöte ≈ 5 Hz bei 10 % Druckschwankung (Fletcher 1975, S. 233, [wörtlich]) — das ist
  kein Flatterzungen-Wert. Ein Weg ohne Literatur: die Iowa- und VSCO-Aufnahmen (Ladeliste) selbst auswerten.

---

## Gelesene Quellen (Regel 12)

| Autor(en), Jahr, Titel (wie auf S. 1) | URL | Datei unter `abrufe/` |
|---|---|---|
| J. Wolfe, J. Smith (2003): „Cutoff frequencies and cross fingerings in baroque, classical, and modern flutes“, J. Acoust. Soc. Am. 114(4) 2263–2272 | https://newt.phys.unsw.edu.au/jw/reprints/crossfingering.pdf | `Wolfe_Smith_2003_CrossFingering_JASA.pdf` |
| J. Wolfe u. a. (2001): „Acoustic impedance spectra of classical and modern flutes“, JSV 243(1) 127–144 (Verlagsfassung) | https://www.phys.unsw.edu.au/jw/WST%26F2001.pdf | `Wolfe_2001_WSTF_Flutes.pdf` |
| dieselbe Arbeit, Manuskriptfassung | https://www.phys.unsw.edu.au/jw/JSV.pdf | `Wolfe_2001_JSV_ImpedanceFlutes.pdf` |
| A. Botros, J. Smith, J. Wolfe (2003): The Virtual Flute, SMAC 03 (keine Maße) | https://www.phys.unsw.edu.au/jw/reprints/TVFSMAC.pdf | `Botros_Smith_Wolfe_2003_VirtualFlute_SMAC03.pdf` |
| N. H. Fletcher (1975): „Acoustical correlates of flute performance technique“, J. Acoust. Soc. Am. 57(1) 233–237 | https://openresearch-repository.anu.edu.au/bitstream/1885/125582/1/Acoustical%20correlates%20of%20flute%20performance%20technique.pdf | `Fletcher_1975_AcousticalCorrelatesFlutePerformance_JASA_ANU_v2.pdf` (die Datei ohne `_v2` ist eine 341-Byte-Fehlerseite) |
| R. Auvray, A. Ernoult, S. Terrien, P.-Y. Lagrée, B. Fabre, C. Vergez (2015/2016): „Effect of changing the vocal tract shape on the sound production of the recorder …“, arXiv 1601.05545 | https://arxiv.org/pdf/1601.05545 | `Auvray_etal_2015_VocalTractRecorder_arXiv1601.05545.pdf` |
| F. Blanc, B. Fabre, N. Montgermont, P. de la Cuadra, A. Almeida (2010): „Scaling of Flute-Like Instruments: An Analysis from the Point of View of the Hydrodynamic Instability of the Jet“, Acta Acustica u. w. Acustica 96, 642–653 | https://dael.euracoustics.org/bin/EAA/aaua_dl?document_id=64972 | `Blanc_etal_2010_ScalingFluteLike_ActaAcust96.pdf` — Stempel „personal use only“ (DAEL) |
| M. Castellengo (1999): „Acoustical Analysis of Initial Transients in Flute Like Instruments“, Acustica 85, 387–400 | https://www.lam.jussieu.fr/Membres/Castellengo/publications/1999a1-Flute%20transients%20Analysis.pdf | `Castellengo_1999_FluteTransients_Acustica85.pdf` |
| S. Yoshikawa, K. Kajiwara (2015): „Cross fingerings and associated intonation anomaly in the shakuhachi“, Acoust. Sci. & Tech. 36(4) 314–325 | https://www.jstage.jst.go.jp/article/ast/36/4/36_E1410/_pdf | `Yoshikawa_Kajiwara_2015_CrossFingeringsShakuhachi_AST.pdf` |
| M. Abel, S. Bergweiler, R. Gerhard-Multhaupt (2006): „Synchronization of organ pipes: experimental observations and modeling“, arXiv physics/0506094v2 | https://arxiv.org/pdf/physics/0506094 | `Abel_etal_2006_SynchronizationOrganPipes_arXiv0506094.pdf` |
| B. H. Edskes, D. T. Heider, J. L. van Leeuwen, B. U. Seeber, J. L. van Hemmen (2022): „Tone generation in an open-end organ pipe: How a resonating sphere of air stops the pipe“, arXiv 2203.15042 | https://arxiv.org/pdf/2203.15042 | `arXiv2203.15042_OpenEndOrganPipe.pdf` |
| F. Hurtado, P. de la Cuadra, M. A. Torres, B. Fabre (2023): „Flutist Robot, an Environment to Experiment with Flute Acoustics“, Forum Acusticum 2023 (CC BY 3.0) | https://dael.euracoustics.org/confs/fa2023/data/articles/000243.pdf | `FA2023_000243_FlutistRobot.pdf` |
| D. Ukolov: Cuntz Positiv / Silbermann Brüstungspositiv — Virtual Acoustic Object (Zenodo 22151203, 22151507), Manifeste und README | https://zenodo.org/records/22151203/files/vao-manifest.json, …/22151507/files/vao-manifest.json, …/README.pdf | `VAO_Cuntz_4010243_vao-manifest.json`, `VAO_Silbermann_4010250_vao-manifest.json`, `VAO_Silbermann_4010250_README.pdf` |
| Zenodo-Datensätze (API) | https://zenodo.org/api/records/13919050, …/22151203, …/22151507 | `zenodo_*_record.json` |

Geladen, aber nicht einschlägig (bleiben liegen): `Segoufin_2000_These_LAM.pdf` (C. Ségoufin, Diss. LAM; Textebene
unlesbar, Type-3-Schrift — keine Werte entnommen), `FA2025_000964_Blockfloete.pdf` (N. Nordblom, R. Bader, „Vocal tract
turbulence and recorder sound – a CFD approach“, FA2025 — nicht gelesen), `FA2026_000081.pdf` (P. Rucz,
N. Kégl-Tourneix, „Acoustical analysis of a Hungarian folk flute“, FA2026 — nicht gelesen). Fehlabrufe:
`Verge_etal_1994_…_hal-01105552.pdf` ist eine HTML-Sperrseite, kein PDF.

## Ladeliste (gesperrt, zu groß oder Aufnahmen — nichts davon geladen)

| Vorschlag Dateiname | URL | Größe | Lizenz / Vermerk | wozu |
|---|---|---|---|---|
| `Verge_etal_1994_JetFormationFlueOrganPipe_JASA.pdf` | https://hal.science/hal-01105552 | ? | HAL, Anubis-Sperre für Skripte | δ_d im Original |
| `Verge_Hirschberg_Causse_1997_RecorderII_JASA.pdf` | https://hal.science/hal-01105554 | ? | HAL, gesperrt | Simulationsmodell, Rauschquelle |
| `Bak_1976_BlowingTechniqueRecorder_ARIPUC.pdf` | https://tidsskrift.dk/ARIPUC/article/download/131138/176737/279132 | > 20 MB | Zeitschrift frei lesbar, Lizenz nicht geprüft | Blasdruck je Note Altblockflöte |
| `Rucz_etal_2025_ActaAcustica_aacus240117.pdf` | https://acta-acustica.edpsciences.org/articles/aacus/pdf/2025/01/aacus240117.pdf | ? | Acta Acustica (open access, CC BY laut IC-Doku), hier 403 | Pfeifenfuß, Kernspalt, Aufschnitt |
| `Toepfer_1855_LehrbuchOrgelbaukunst.pdf` | über https://de.wikisource.org/wiki/Orgel (Google/IA/MDZ) | ? | gemeinfrei | Normmensur im Original |
| VAO bootstrap-Container (Workbooks mit Spaltendefinitionen) | https://zenodo.org/records/22151507 (`…-bootstrap-0.5.0-rc.2.vao`, 12 929 025 B), 22151203 (10 993 632 B) | 11–13 MB | CC BY-SA 4.0 / Manifest: „Publication remains prohibited …“ | Kürzel B, T, MS, SBH, SBB, DmL bestätigen |
| Zenodo 13919050 `TH*_pressure.wav` (8 Dateien) | https://zenodo.org/records/13919050 | je 62–66 MB, zus. ≈ 0,5 GB (ganzer Satz 44,0 GB) | CC BY 4.0 | Munddruck und Rohrdruck einer Blockflöte |
| VAO Cuntz / Silbermann (Aufnahmen) | Zenodo 22151203 / 22151507 | 6,41 / 6,12 GB | CC BY-SA 4.0 (Zenodo) — Rechte siehe Lücke 5 | Pfeifenmodell gegen gemessene Pfeife (225 / 240 Aufnahmen) |
| Iowa MIS Flöte, Altflöte | (siehe IC `aufnahmen.md`) | nicht nachgelesen | „without restrictions“ (IC-Doku, nachgelesen dort) | Bezug Querflöte, Altflöte |
| VCSL Blockflöten | (IC `aufnahmen.md`) | nicht nachgelesen | CC0 (IC-Doku) | Bezug Blockflöte |
| VSCO 2 CE Flöte | (IC `aufnahmen.md`) | nicht nachgelesen | CC0 (IC-Doku) | Vibrato, Crescendo |
| Lars Palo, GrandOrgue-Sets | familjenpalo.se/vpo/download | 0,1–2,1 GB (IC-Doku, nur Bericht) | CC BY-SA 2.5 / 4.0 (nur Bericht) — nur zum Setzen | Register über den Umfang |

## Was der Auftrag verlangt hat und nicht geliefert ist

- Altflöte: keine Bohrung, keine Löcher (nicht gefunden).
- Querflöte: Kaminhöhen, Fußende, Kopfstückverlauf fehlen; ohne sie ist die Tabelle kein vollständiges Bohrungsmodell.
- δ_d nach Verge im Original (gesperrt); Strahlbreite an der Kante; Blasdruck je Lage **und** Dynamik als Tabelle
  (Fletcher gibt die Punkte nur in Fig. 1, nicht abgelesen).
- Blockflöte: Druck je Note als Zahl (nur Abbildung bei Blanc; Bak über 20 MB).
- Shakuhachi: Utaguchi, Abstand Lippe–Kante, Kanal beim Spiel.
- Orgel: Töpfer/Mahrenholz im Original; Kernspalt und Winddruck je Pfeife einer Orgel.
- Anblasgeräusch (dB), Flatterzunge (Rate, Tiefe): nicht gefunden.
- Ladeliste der Aufnahmen: Größe und Umfang nur für VAO und Zenodo 13919050 nachgelesen; Iowa, VCSL, VSCO, Palo aus der
  IC-Doku übernommen, nicht neu geprüft.

## Was die LumiViz-Sitzung selbst nachprüfen muss

1. **Deutung der VAO-Kürzel** (B, T, MS, DmL, DmM, SBH, SBB) an den Workbooks im bootstrap-Container, bevor
   `vao_mensur_ergebnis.md` übernommen wird; und den **Rechte-Widerspruch** im Manifest.
2. Fletchers Gl. (1) und (2) gegen das Strahlmodell: mit c_p = 0,4·U_j ist τ·f nicht konstant (0,27 … 0,40) — ob das
   am Modell (c_p, „dead interval“ 1,8 mm) oder an der Messung liegt, ist offen.
3. Die Blockflöten-Vorgabe (⌀ 19 mm, h = 1 mm, Druck bis 600 Pa) gegen Blancs Sopran (⌀ 13,2 mm, h = 0,67 mm) und
   den gemessenen Druckbereich (300 … 3000 Pa) — welche Geometrie die Sopran-Vorgabe meint.
4. Kernspalt der Labialpfeife (Vorgabe 1 mm gegen gemessen 0,4 und < 0,5 mm).
5. `Blanc_etal_2010_…pdf` trägt den DAEL-Stempel „personal use only“ — vor dem Umzug nach `quellen\` prüfen, ob es dort
   liegen darf.
6. In `ic/quellen.md` und `ic/offen.md` die drei Korrekturen oben (Verge 1994, Lasickas & Caridi, Fletcher frei).
