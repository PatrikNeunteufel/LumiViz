> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-30_rb21_bohrungen_tonloecher` (gestellt in LumiViz S324),
> Lauf vom 2026-12-30 (claude-opus-5-5).  
> **Unverändert abgelegt in S325** — nur dieser Kopf ist dazugekommen.  
> **Skripte, Seitenbilder, Abruflisten** liegen in der Werkbank unter `ergebnisse/2026-12-30_rb21_bohrungen_tonloecher/`; die PDFs unter
> `…\cmake\quellen\rohrblatt-rohr\` (`HERKUNFT.md` dort).  
> **Auswertung:** [Quellen und Lücken der Klasse 8](../2026-12-30_S324_quellen_und_luecken.md).
>
> **Gegengelesen in S325 (am Seitenbild, wo nichts anderes steht):**
>
> - **Gestimmt haben:** Nederveen & de Bruijn 1967 Tab. III (alle Zeilen der Lochdatei), Tab. II, Fig. 1, S. 48, 53, 55.
> - **Übersehen, Fagott:** „nicht gefunden“ und „nur ein Teil der Löcher“ stimmen nicht. Das Messblatt Heckel4 von Rachor (dort nur
>   Seite 1 gelesen) gibt auf zwei Seiten die **ganze Bohrung** mit 23 Stützstellen, alle Teillängen, den Becher und die **elf
>   Hauptlöcher** F3 bis C2 mit Ort, Durchmesser, Tiefe und Bohrung am Loch. Es ist ein deutsches Fagott um 1840–1850 mit 18 Klappen.
>   Es fehlen S-Bogen und Nebenlöcher; die Bohrung des Flügels ist laut Blatt „in bad state, too large“.
> - **Fagott nachgerechnet** mit dem S-Bogen und dem Ersatzvolumen 1,9 cm³ aus Grothe 2014: B♭1 bis C3 zwischen −19 und +53 Cent,
>   D3 bis F3 +79 bis +114 Cent (dort wirkt der zu weite Flügel am stärksten; Ursache nicht geprüft). Bezug 440 Hz, vom Blatt geschätzt.
> - **Tab. II der Oboe geklärt:** die „Durchmesser“ sind Radien. Nur so geben beide Kegel die 0,52 cm³ des Textes (gerechnet 0,53 und
>   0,52). Die Abstände zählen ab der Spitze des jeweiligen Kegels.
> - **Bohrung der Oboe:** zwischen 136 mm (Fig. 1) und 158 mm (Tab. III) macht die Datei einen Sprung von rund 0,3 mm. Mit dem Kegel aus
>   Tab. II ändern sich die Töne bis A4 um höchstens 17 Cent, darüber bis 24 Cent.
> - **Gegenprobe der Oboe bestätigt** mit dem Original `rohr.py` (numpy): B3 bis A♯4 mit 0,25 cm³ zwischen 0 und +23 Cent. Das obere Ende
>   (B4 bis D5) liegt −17 bis −62 Cent. Einen Beitrag des Blatts von 0,13 cm³ nennt Carral u. a. 2011 S. 8 (nach Nederveen).
> - **UNSW:** beide Dateien nach RO3 a geladen; eine Lizenz nennt die Seite nicht. Dazu Rachors Vergleich von vier Heckel-Fagotten: Heckel1 stimmt
>   besser als das hier genannte Heckel4 (−20 bis +56 Cent).
> - Nachgerechnet mit [2026-12-30_S325_bohrungen_oboe_fagott.py](../proben/2026-12-30_S325_bohrungen_oboe_fagott.py).

---

# Bericht — Bohrung und Tonlöcher von Fagott, Oboe und Saxophonen in Zahlen (rb21)

> **Auftrag:** `auftraege/2026-12-30_rb21_bohrungen_tonloecher.md` (Reihe `rohrblatt-rohr`, Voraussetzung rb11 — gelesen)  
> **Datum:** 2026-12-30 · **Modell:** claude-opus-5-5 · **Lauf:** ein Durchgang, ohne Unteragenten  
> **Reichweite:** 13 Websuchen (2 davon „extended“), rund 25 rohe Abrufe mit `curl` (14 PDFs, 4 HTML-Seiten — davon 2 Fehler- oder Sperrseiten —,
> 3 JSON-Antworten, 3 Abfragen nur der Kopfzeilen); 2 HAL-API-Abfragen. Gelesen am Seitenbild: Nederveen & de Bruijn 1967 S. 48, 53, 55, 56 (Tab. III zweimal, auch in 300 dpi),
> Jensch & Grothe 2021 S. 466–468, Kergomard u. a. 2019 S. 3, Rachor (zwei Blätter), Debut u. a. 2005 S. 22 und 24 (aus der Ablage).
> **Nicht erreicht:** McGill eScholarship (Lefebvre 2010, Bot-Prüfung „Anubis“), HAL-Volltexte (Colinot 2020, Bot-Prüfung „Anubis“),
> MSU `d.lib.msu.edu/etd/24036` (Bot-Prüfung „go-away“, HTTP 403), IOA-Aufsatz A. E. Brown (HTTP 404), Nederveen 1969 bei der TU Delft
> (73,6 MB, über der Grenze von 20 MB; „strictly personal use“). Nichts davon umgangen.  
> **Marken:** `[wörtlich]` am Ort gelesen (Seite; „Bild“ = am Seitenbild geprüft) · `[abgelesen]` aus einer Abbildung, mit Pixeln und Fehler ·
> `[Werkzeug]` / `[nur Zusammenfassung]` · `[eigene Rechnung]` (Skript und Ausgabedatei genannt) · `[eigene Einschätzung]`.  
> **Rechnungen:** reines Python ohne numpy. Das System-Python hat kein numpy, der Aufruf des Pythons aus `.venv` wurde abgewiesen. `rohr.py`
> aus rb11 ist deshalb nicht selbst gelaufen, sondern Formel für Formel nachgebaut (Abschnitt 3c). Nichts im LumiViz-Repo verändert.

Der Auftrag ist klar. Nicht vollständig geliefert sind Punkt 1 (Fagott), Punkt 2 (Alt), Punkt 4 (Impedanz für drei der fünf Instrumente) und
Punkt 5 (eine echte Grifftabelle); siehe Abschnitt 7.

---

## Ergebnis je Instrument in einem Satz

| Instrument | Ergebnis |
|---|---|
| **Fagott** | **nicht gefunden** — kein Satz in Zahlen für ein deutsches Fagott; Suchwege in Abschnitt 1. |
| **Altsaxophon** | **nicht gefunden** — gemessen ist ein Buffet Crampon Senzo, die Maße sind aber nicht gedruckt (Kergomard u. a. 2019; Petersen u. a. 2020 rechnen idealisiert). |
| **Tenorsaxophon** | **baubar mit Ersatz** — gemessene Eingangsimpedanz je Griff als Datei (UNSW, Yamaha Custom EX, ohne Lizenz); Maße: nur die Lochradien als Abbildung (Jensch & Grothe 2021), ohne Lochorte. |
| **Sopransaxophon** | **baubar mit Ersatz** — Impedanz je Griff als Datei (UNSW, Yamaha Custom EX, ohne Lizenz); keine weiteren Maße zu Szwarcberg 2025 Tab. 1. |
| **Oboe** | **baubar aus diesen Zahlen** — eine Mönnich-Oboe (Markneukirchen 1962, „conservatory system“, also französische Klappenmechanik): alle 22 Löcher mit Ort, Durchmesser, Kamin und Bohrung am Loch (Nederveen & de Bruijn 1967 Tab. III), Becher und Rohr aus Fig. 1 derselben Arbeit. |
| **Klarinette (Punkt 5)** | **teilweise** — Lochfolge nach Rechnung zugeordnet (Abschnitt 5), keine Grifftabelle gelesen. |

---

## 1. Fagott, deutsches System — nicht gefunden

**Gesucht und nichts in Zahlen gefunden:**

| Weg | Ergebnis | Marke |
|---|---|---|
| Houde-Turcotte 2019, ISMA, „Generation and conception of measuring tools for geometrical and acoustic properties for modern Almenräder-Heckel system bassoons“ | beschreibt Messbank und geplante Datenbank: „This bench will be able to measure the bore and tone-hole placements. Tone hole sizes and length will be measured with a set of graduated mandrels.“ (S. 408) — **keine Messwerte gedruckt**; Promotion an der Université de Montréal. | [wörtlich, S. 408] |
| Baumgart, Grothe & Grundmann 2010, DAGA, „Modellierung von Impedanzmessungen an Blasinstrumenten“ | FEM an einem Fagott mit allen Löchern zu (Abb. 4), Geometrie nicht gedruckt | [wörtlich, Treffer S. 108] |
| Hyronimus & Grothe 2019, DAGA (Richtung der Klangfarbe des Fagotts) | Abstrahlung, keine Maße | [wörtlich, Suche] |
| Rachor, Vermessung historischer Fagotte (davidrachor.com) | zwei Fagotte von **Johann Adam Heckel, um 1840–1850, 18 Klappen, Almenräder-Heckel** (Murry Collection); Messblatt mit Längen der Teile, einigen Loch-Durchmessern und Lochtiefen, z. B. B-Loch am Stiefel 5,9 / 5,7 mm. **Zählt nicht:** 18 Klappen von vor 1877, ob die Bohrung der heutigen gleicht, ist nicht belegt; dazu nur ein Teil der Löcher. | [wörtlich, Blatt S. 3 und Messblatt S. 1] |
| FHNW / Schola Cantorum, Zenodo (Fagottini, Tenoroons, CT) | nur kleine Fagotte, zählen nach Auftrag nicht (z. B. FT53, CC BY 4.0) | [wörtlich, Zenodo-API] |
| Keefe & Cronin 1996 | nur Abstracts (ASA 1996, auditory.org): Modell nach Plitnik & Strong „with several extensions“, deutsches Fagott | [nur Zusammenfassung] |
| A. E. Brown, IOA-Aufsatz zur Intonation des Fagotts | HTTP 404 (wie schon in rb11) | — |
| Nederveen 1969, TU Delft | 73,6 MB, über der Grenze; die Fassung aus rb01 ist bei 20 MB abgeschnitten und nicht lesbar (`pdfinfo` scheitert). Ob dort ein Fagott steht, ist **nicht geprüft**. | — |
| Suche nach CT-Datensätzen in voller Größe (Zenodo, Figshare, MIMO) | nichts gefunden | [Werkzeug] |

**Beste Spur bleibt** die Messung von Grothe 2014 (Wolf S2000, in der Dissertation nicht gedruckt) und, nach S324 neu, die Datenbank von
Houde-Turcotte (Montréal, CIRMMT), die nach ISMA 2019 Bohrung, Löcher und Impedanzen deutscher Fagotte sammeln wollte. Beides erreicht man
nur über eine Anfrage beim Autor; Anschreiben ist nicht Teil des Auftrags.

---

## 2. Saxophone

### 2a Altsaxophon — nicht gefunden

- Kergomard, Petersen, Colinot, Guillemain & Jousserand 2019 (ICA Aachen, „On the cutoff frequency of conical woodwind instruments“), S. 6454:
  „We measured the geometry of an alto saxophone Senzo, produced by Buffet Crampon.“ **Keine Zahlen** im Aufsatz. [wörtlich, Bild S. 3]
- Lefebvre, Scavone & Kergomard 2013 (arXiv 1207.5490v2): Impedanz eines Selmer Super Action Series II (#438024) gemessen, Geometrie nicht im
  Aufsatz; sie steht vermutlich in Lefebvres Dissertation (McGill 2010) — **gesperrt** durch Bot-Prüfung. [wörtlich, Treffer S. 13]
- Colinot 2020 (Dissertation, HAL `tel-03122454`): **gesperrt** durch Bot-Prüfung.

### 2b Tenorsaxophon — Lochradien als Abbildung, Impedanz je Griff als Datei

**Jensch & Grothe 2021**, DAGA Wien, „Tone Hole Adjustment for a Wooden Saxophone“:

- „the geometry of a Jupiter (JTS-789) tenor saxophone was obtained from computer tomography scans [2]“ (S. 466). [wörtlich, Bild]
- „The tone hole ratio δ = b/r for a wooden saxophone is 0.75 (±0.13) as compared to 0.54 (±0.08) for a normal saxophone“ (S. 467). [wörtlich, Bild]
- Abb. 4 (S. 468): Radius jedes Lochs von C♯5 bis B3 (metal, original radius), 5 bis gut 20 mm. **Nicht abgelesen**: ohne die Lochorte nützt das
  wenig, und Abb. 3 trägt den Hinweis „the tone hole scaling on the x-axis is not true to scale“.
- Die Daten stehen in Jensch 2019, Bachelorarbeit, Hochschule für nachhaltige Entwicklung Eberswalde („Tonlochpositionierung am Holzsaxophon“,
  Lit. [2]) — nicht gesucht, wohl nicht öffentlich.

**UNSW (Chen, Smith & Wolfe)** — Impedanz je Griff, Abschnitt 4.

### 2c Sopransaxophon — nur die Impedanz je Griff (UNSW)

Keine Maße über Szwarcberg u. a. 2025 Tab. 1 hinaus gefunden.

---

## 3. Oboe — ein vollständiger Satz von einem Instrument

### 3a Quelle

**C. J. Nederveen & A. de Bruijn, „Hole Calculations for an Oboe“**, Acustica 18 (1967) Heft 1, S. 47–57; Sonderdruck als TNO Centraal
Laboratorium Communication No. 259. URL `https://publications.tno.nl/publication/34620073/FEJbwS/nederveen-1967-hole.pdf`, abgelegt als
`abrufe/Nederveen_deBruijn_1967_Oboe_Loecher.pdf` (Scan, 14,8 MB). **Lizenz:** auf dem Scan nicht vermerkt, die Seite des TNO-Repositoriums
nicht geprüft; Zeitschrift © S. Hirzel. Die Maße sind als Messwerte in die TSV übernommen — ob das so bleiben darf, entscheidet die
LumiViz-Sitzung (Abschnitt 7).

Gemessenes Instrument [wörtlich, S. 55]: „the Mönnich oboe, conservatory system, in the possession and played by DE BRUIJN. Its lowest fundamental
is 233 Hz (B-flat).“ Laut S. 48: „a Mönnich (no. 1055, Markneukirchen, 1962)“. Wiener oder französisch: **conservatory system** = französische
Klappenmechanik, Instrument eines deutschen Herstellers. Gemessen wurde mit „cylindrical calibers of perspex in the wide end of the tube“ (S. 48).

### 3b Dateien und Herkunft der Spalten

- `oboe_moennich1055_loecher.tsv` — 22 Löcher (4b und 14b sind dieselben Löcher wie 4a und 14a in zweiter Aufgabe) und die Zeile für das Ende.
- `oboe_moennich1055_bohrung.tsv` — 44 Punkte Durchmesser über dem Abstand.

**Bezugspunkt:** Abstand ab der **Spitze des Rohrblatts**, mit Rohr und Hülse (staple) — „l_g is the distance measured from the reed tip to the
centre of the hole“ (S. 55). Rohr bis ~26 mm, Hülse bis ~65 mm, Oberstück bis ~299 mm, Unterstück bis ~523 mm (Teilstriche in Fig. 1), Becher bis **634 mm** (Fig. 1;
das Ende 634 mm steht wörtlich in Tab. III, Zeile „—“).

| Spalte | Herkunft | Marke |
|---|---|---|
| Lochabstand `abstand_mm` (l_g) | Tab. III, S. 56 | [wörtlich, Bild 300 dpi] |
| Lochdurchmesser `d_loch_mm` (d_H) | Tab. III; „The diameter of a hole, d_H, is not always defined uniquely“ (S. 55) | [wörtlich, Bild] |
| Kamin `kamin_mm` (l_H) | Tab. III; „We chose to specify the shortest length of the hole“ (S. 55) | [wörtlich, Bild] |
| Bohrung am Loch `d_bohrung_mm` (d₁) | Tab. III; „d₁ was found from Figs. 1 and 2“ (S. 55) | [wörtlich, Bild] |
| Klappe/Loch/unterschnitten, Ton zu/offen, R₁ | Tab. III | [wörtlich, Bild] |
| Radius | d_H / 2 | [eigene Rechnung] |
| Bohrung 0–136 mm (Rohr, Hülse, Anfang Oberstück) | Fig. 1, S. 48 | [abgelesen] |
| Bohrung 158–539 mm | d₁ aus Tab. III | [wörtlich] |
| Becher 545–634 mm | Fig. 1, rechte Skala | [abgelesen] |

**Ablesung Fig. 1** (Ausschnitt in 300 dpi `seiten/Nederveen_1967_Fig1_300dpi-03.png`, Pixel mit `fig1_pixel.py` aus
`seiten/Nederveen_1967_Fig1_300dpi_grau-03.pgm`): x-Teilstriche 100 / 300 / 400 / 500 mm bei px 160 / 375 / 486 / 595 → x = (px − 53,5) / 1,075 mm;
linke Skala d = 0 / 5 / 10 / 15 mm bei Zeile 476,5 / 342 / 209 / 72 → 26,97 px/mm; rechte Skala (Becher) Teilstriche alle 5 mm bei Zeile
102 … 371 → 10,76 px/mm. **Fehler:** Strichbreite ±1,5 px → d ±0,06 mm (links), ±0,15 mm (Becher), x ±1,5 mm. **Gegen Tab. III** liegt die Kurve
in Fig. 1 um 0,1 bis 0,3 mm tiefer (bei 158 mm 6,4 statt 6,7 mm); der Becher aus Fig. 1 schließt bei 539 mm mit 16,4 mm an d₁ = 16,5 mm an. Von
den zwei Linien in Fig. 1 ist die durchgezogene die gemessene; die gestrichelte ist laut Bildunterschrift „the ideal bore according to Russell“.

**Nicht genommen:** Tab. II (S. 53, „Survey of dimensions of the two cones at the top of the oboe“) — die Werte (z. B. d₀ = 1,11 bei r₀ = 86 mm)
passen als Durchmesser nicht zu Fig. 1; die Abstände zählen dort vermutlich ab der Spitze des Ersatzkegels. Ungeklärt, deshalb nicht verwendet.

Die Löcher 1 und 2 (Oktavklappen, d_H = 0,3 mm, ohne d₁ und l_H) und Loch 5 sind „an aid for overblowing“ (S. 55).

### 3c Gegenprobe — erste Mode je Griff

`oboe_gegenprobe.py` → `oboe_gegenprobe_ausgabe.txt`. [eigene Rechnung]

- **Formeln** wie `rohr.py` aus rb11 (Luft, Wandverluste, Kegel als Stufen ≤ 1 mm, ungeflanschtes Ende, Loch nach Debut u. a. 2005 Gl. 8,
  11–16, 25–27), **Gl. (16) berichtigt** wie im Kopf von rb11: h_r = 0,82 b (1 + 0,77 k b) / (1 + (0,77 k b)²).
- **Griffe** aus Tab. III selbst abgeleitet: Griff(Ton offen) = Griff(Ton zu) + dieses Loch; A♯ = alle zu. Damit ist jeder Griff durch die
  Tabelle bestimmt, ohne fremde Grifftabelle.
- **Soll:** gleichstufig, a¹ = 440 Hz (S. 55 „frequencies f were chosen according to equal temperament“; R₁ = 170/f gibt für Loch 10 genau 440 Hz).

| Note (A♯ = B♭3) | Soll Hz | ohne Volumen: f₁ Hz | Cent | mit 0,25 cm³: f₁ Hz | Cent |
|---|---|---|---|---|---|
| A♯ | 233,1 | 238,3 | +38 | 235,4 | +17 |
| B | 246,9 | 249,9 | +21 | 246,4 | −4 |
| c | 261,6 | 266,4 | +31 | 262,0 | +2 |
| c♯ | 277,2 | 282,5 | +33 | 277,0 | −1 |
| d | 293,7 | 304,1 | +60 | 296,9 | +19 |
| d♯ | 311,1 | 322,5 | +62 | 313,6 | +14 |
| e | 329,6 | 342,5 | +66 | 331,3 | +9 |
| f (Loch 15) | 349,2 | 363,8 | +71 | 349,9 | +3 |
| f⁺ (Loch 14a) | 349,2 | 370,4 | +102 | 355,5 | +31 |
| f♯ | 370,0 | 387,1 | +78 | 369,7 | −2 |
| g | 392,0 | 414,8 | +98 | 392,4 | +2 |
| g♯ | 415,3 | 445,3 | +121 | 416,3 | +4 |
| a | 440,0 | 477,5 | +142 | 440,6 | +2 |
| a♯ | 466,2 | 517,9 | +182 | 468,9 | +10 |
| b | 493,9 | 548,4 | +181 | 489,1 | −17 |
| c¹ | 523,3 | 582,9 | +187 | 510,4 | −43 |
| c¹♯ | 554,4 | 650,6 | +277 | 548,6 | −18 |
| d¹ | 587,3 | 685,7 | +268 | 566,8 | −62 |

- **Ohne Volumen** liegt jede Note zu hoch, von +21 bis +277 Cent, wachsend mit der Tonhöhe (Mittel +113, σ 81 Cent, n = 17 ohne f⁺). Genau
  das beschreibt die Quelle: „the oboe is 2 cm to 5 cm shorter than expected from simple theory“, die Korrekturen „all together, lower the pitch
  about one half to a whole tone“ (S. 48). [wörtlich, Bild]
- **Mit einem Ersatzvolumen von 0,25 cm³ am Eingang** (ein angepasster Wert; Rohrblatt und Lippe fehlen sonst im Modell): B bis a♯ auf −4 bis
  +19 Cent, alle 17 Noten im Mittel −4 Cent, σ 21 Cent, Spanne −62 bis +19 Cent. 0,5 cm³ ist schon deutlich zu viel (Mittel −151 Cent). Die
  Oberstufe b bis d¹ fällt mit Volumen zu tief ab; dort spielen Gabel- und Hilfsgriffe, die die Kette aus Tab. III nicht kennt. Zum Vergleich:
  die Quelle maß das Volumen von Hülse und Rohr mit „0.55 cm³ to 0.61 cm³, depending on the lip pressure“ (S. 53) — das steckt hier schon in
  der Bohrung und ist nicht dasselbe wie das Ersatzvolumen.
- **Folgerung** [eigene Einschätzung]: Bohrung und Löcher sind in sich stimmig. Von B bis a♯ (B3 bis A♯4) trifft ein einziger angepasster Wert die Noten auf
  ±20 Cent, ohne Wert je Griff. Die Zielgröße ±10 Cent erreicht die lineare Rechnung so nicht; dafür braucht es das Rohrblatt-Modell im
  Zeitbereich.

**Abweichungen der Gegenprobe vom Verfahren der Quelle und von rb11 (Regel 9):**

1. `rohr.py` ist ohne numpy nachgebaut, nicht selbst gelaufen (Prüfung des Nachbaus: die Klarinette nach Debut Tab. 3 gibt alle zu −85 Cent
   gegen D3, rb11 und S324 nennen „rund −80 Cent“ — bei anderem Vorderteil, also nur grob).
2. Nederveen rechnet die Lochorte mit Längenkorrekturen (Gl. 43–57); hier wird die Kettenmatrix nach Debut gerechnet. Die Lochformeln sind
   für die zylindrische Bohrung hergeleitet und hier auf den Kegel angewandt.
3. Löcher 1 und 2 weggelassen (0,3 mm, ohne Kamin); „unterschnitten“ (u) nicht berücksichtigt; l_H (kürzeste Länge) als Kaminhöhe.
4. Bohrung vor 6 mm mit 1,2 mm gehalten (Annahme; die Spitze ist ein Spalt).
5. Kein Rohrblatt, keine Lippe; Volumen nur als Probe.
6. „b⁺“, „f⁺“, „a♯⁺“ wie b, f, a♯ behandelt; für f gerechnet über Loch 15, für f♯ über f⁺ (Loch 14a), wie Tab. III die Löcher verkettet.

---

## 4. Impedanz je Griff in Zahlen

| Instrument | Gefunden | Lizenz / Nutzung | Marke |
|---|---|---|---|
| Fagott | nichts in Zahlen (Grothe 2014: B♭1, F3, F4 als Abbildung, bekannt) | — | — |
| Oboe | nichts in Zahlen (Mamou-Mani: Abbildungen, bekannt) | — | — |
| Altsaxophon | nichts in Zahlen | — | — |
| **Tenorsaxophon** | **UNSW, `ImpedTenorSax.xlsx`**, 13 422 744 Byte, Stand 13.01.2023 (Header `Last-Modified`) | keine Lizenz genannt | [wörtlich, Seite und Header] |
| **Sopransaxophon** | **UNSW, `ImpedSorpranoSax.xlsx`**, 4 756 861 Byte, Stand 13.01.2023 | keine Lizenz genannt | [wörtlich, Seite und Header] |

**Wortlaut auf `https://newt.phys.unsw.edu.au/music/saxophone/`** (abgelegt als `abrufe/unsw_saxophone_index.html`): „The impedance measurements
Z(f) are available here for soprano: Download file; here for tenor: Download file. The top row lists the fingering names … Column 1 is always
frequency. … In the downloading Excel file, sheets 1, 2, 3 and 4 give respectively |Z|, arg(Z), Re(Z) and Im(z). … Reed compliance is not included
in the download files.“ Fußzeile: „© Joe Wolfe / J.Wolfe@unsw.edu.au“. Auf `…/tenor/methods.html`: „© 1997-2009 Music Acoustics UNSW“.
**Nutzungsbedingungen: keine** auf beiden Seiten — nur der Copyright-Vermerk. [wörtlich]

Gemessen: „a Yamaha Custom EX Soprano Saxophone and Yamaha Custom EX Tenor Saxophone“ (Chen, Smith & Wolfe 2009, Acoustics Australia 37,
S. 1). [wörtlich, Suche] Messkopf in der Mundstückspitze ohne Blatt, Rohr 7,8 mm; die Nachgiebigkeit des Blatts entspricht „1.5 ml for the soprano
and 3.25 ml for the tenor“ und ist nur in den Grafiken enthalten (methods.html). [wörtlich] Die Dateien sind **nicht geladen** (Auftrag: nichts laden).

---

## 5. Griffe der B-Klarinette zu den Löchern aus Debut Tab. 3 — nur nach Rechnung

**Was die Quelle sagt:** Debut u. a. 2005 nennt die Löcher nur nach Nummer („Tones holes are numbered from 1 to 24 in order of decreasing distance
from mouthpiece, the 24th being the register hole“, S. 22) und beschreibt den Weg: „Starting from fingering f with hole 1 open … Dealing with the
next tone f♯ …“ (S. 24–25); dieses Schema „fails for few situations such as cross-fingering“ (S. 25). **Eine Grifftabelle gibt der Aufsatz nicht.**
[wörtlich, Bild S. 22 und 24]

**Was hier geliefert ist:** `klarinette_lochfolge.tsv` (Rechnung `klarinette_lochfolge.py` → `_ausgabe.txt`): je Loch n die erste Mode mit den
Löchern 1…n offen, auf den nächsten Halbton gerundet. Ergebnis: Loch 1 → f (+7 Cent, wie Debut), 2 → f♯, 3 → g, 4 → g♯, 5 → a, 6 → a♯, 7 → b,
**8 und 9 → beide c¹**, 10 → c¹♯, 11 → d¹, **12 und 13 → d¹♯**, **14 und 15 → e¹**, 16 → f¹, **17 und 18 → f¹♯**, 19 → g¹, 20 → g¹♯, 21 → a¹,
22 → a¹♯, 23 → b¹. [eigene Rechnung] Die vier doppelten Stufen zeigen, wo im echten Griff ein Loch zu bleibt (Gabel-, Triller- oder Hilfsloch).
Welches, sagt nur eine Grifftabelle mit Zuordnung der Klappen — **nicht geliefert**.

---

## 6. Gesperrte Dateien und Ladeliste

**Gesperrte oder nicht erreichbare Dateien, nach Nutzen für Lücke L1 (Fagott):**

| Rang | Datei | Adresse (geprüft) | DOI | Grund |
|---|---|---|---|---|
| 1 | Nederveen 1969/1998, *Acoustical Aspects of Woodwind Instruments* (TU Delft, `1302-7567.pdf`) | `repository.tudelft.nl` Datensatz aus rb01, Datei 73,6 MB | nicht geprüft | über 20 MB; „Other than for strictly personal use, it is not permitted to download …“ [wörtlich, `tudelft_nederveen.html` aus rb01]. Ob ein Fagott darin steht: nicht geprüft |
| 2 | unbekannter Titel, MSU-Dissertation `etd/24036` | `https://d.lib.msu.edu/etd/24036/OBJ/download` | — | Bot-Prüfung „go-away“, HTTP 403; tauchte bei der Suche nach Fagott-Impedanzen auf, Inhalt unbekannt |
| 3 | Lefebvre 2010, Dissertation McGill (Saxophon, für L2) | `https://escholarship.mcgill.ca/downloads/5999n368h` → `mcgill.scholaris.ca` | — | Bot-Prüfung „Anubis“ |
| 4 | Colinot 2020, Dissertation (Altsaxophon, für L2) | `https://theses.hal.science/tel-03122454/file/Colinot_2020_These_Numerical%20Simulation%20of%20Woodwind%20Dynamics_AMU.pdf` | — | Bot-Prüfung „Anubis“ (`abrufe/hal_colinot_these_anubis.html`) |
| 5 | A. E. Brown, „Some factors affecting intonation and tone-quality of the bassoon“ (IOA) | URL in `abrufe/INDEX.md` | — | HTTP 404 |

**Ladeliste (nichts geladen):**

| Vorschlag Name | URL | Größe | Lizenz / Vermerk | wozu |
|---|---|---|---|---|
| `UNSW_ImpedTenorSax.xlsx` | `https://www.phys.unsw.edu.au/music/saxophone/ImpedTenorSax.xlsx` | 13,4 MB | keine Lizenz, „© Joe Wolfe“ | Impedanz je Griff, Tenor — Maßstab und Ersatz |
| `UNSW_ImpedSopranoSax.xlsx` | `https://www.phys.unsw.edu.au/music/saxophone/ImpedSorpranoSax.xlsx` | 4,8 MB | wie oben | Impedanz je Griff, Sopran |
| `Nederveen_1969_Woodwind.pdf` | TU Delft (Datensatz aus rb01) | 73,6 MB | „strictly personal use“ | Tabellen zu Saxophon und Fagott, falls vorhanden |

---

## 7. Was fehlt und was die LumiViz-Sitzung prüfen muss

**Nicht geliefert:**

- Fagott: Bohrung und Löcher in Zahlen (Lücke L1 bleibt offen).
- Altsaxophon: Maße und Impedanz in Zahlen; Tenor: Lochorte; Sopran: übrige Löcher und Becher.
- Impedanz je Griff in Zahlen für Fagott, Oboe und Alt.
- Klarinette: Grifftabelle mit Zuordnung der Klappen; nur die Lochfolge nach Rechnung liegt vor.
- Gegenprobe der Klarinette mit der Lochfolge (nicht verlangt) und eine Gegenprobe mit `rohr.py` selbst (nur mit Nachbau gerechnet).

**Selbst nachprüfen:**

1. Tab. III der Oboe in den TSV-Zeilen gegen `seiten/Nederveen_1967_TabIII_oben_300dpi-11.png` und `…_unten_…` (die Textebene des Scans ist
   unbrauchbar: z. B. „285“ statt 289, „1.2“ statt 7.2).
2. Ob Messwerte aus einem Hirzel-Aufsatz von 1967 in die Ablage dürfen (Lizenz nicht vermerkt).
3. Den Nachbau von `rohr.py` in `oboe_gegenprobe.py` gegen das Original mit numpy laufen lassen (dieselbe Klarinette, dieselben Löcher).
4. Tab. II der Oboe (S. 53): Bedeutung der Abstände klären, falls das Vorderteil anders als aus Fig. 1 gebaut werden soll.
5. Die Lage des tiefen Bechers: Fig. 1 endet bei 633,9 mm, Tab. III nennt 634 mm — gleich innerhalb der Ablesung.

**Abgelegt unter `ergebnisse/2026-12-30_rb21_bohrungen_tonloecher/`:** `bericht.md`, `oboe_moennich1055_bohrung.tsv`, `oboe_moennich1055_loecher.tsv`,
`oboe_gegenprobe.py` + `_ausgabe.txt`, `klarinette_lochfolge.py` + `.tsv` + `_ausgabe.txt`, `fig1_pixel.py`, `kopfzeilen.py`, `ablage.py`,
`nederveen_s56_text.txt` (verrauschte Textebene, zum Vergleich), `seiten/` (Seitenbilder; die Namen der DAGA- und ICA-Bilder tragen noch die Namen
vor dem Umbenennen der PDFs), `abrufe/` mit `INDEX.md`.

**Gelesene PDFs (Regel 12), Autor, Jahr, Titel wie auf Seite 1:**

| Datei unter `abrufe/` | Autor(en), Jahr, Titel | URL |
|---|---|---|
| `Nederveen_deBruijn_1967_Oboe_Loecher.pdf` | C. J. Nederveen, A. de Bruijn, 1967, „Hole Calculations for an Oboe“ (Acustica 18, Heft 1) | `https://publications.tno.nl/publication/34620073/FEJbwS/nederveen-1967-hole.pdf` |
| `Jensch_Grothe_2021_DAGA_Holzsaxophon_Tonloecher.pdf` | Theresa Jensch, Timo Grothe, 2021, „Tone Hole Adjustment for a Wooden Saxophone“ (DAGA 2021 Wien) | `https://pub.dega-akustik.de/DAGA_2021/data/articles/000210.pdf` |
| `HoudeTurcotte_2019_ISMA_Fagott_Messwerkzeuge.pdf` | Vincent Houde-Turcotte, 2019, „Generation and conception of measuring tools for geometrical and acoustic properties for modern Almenräder-Heckel system bassoons.“ (ISMA 2019) | `https://www.pub.dega-akustik.de/ISMA2019/data/articles/000080.pdf` |
| `Kergomard_Petersen_Colinot_Guillemain_Jousserand_2019_ICA_Grenzfrequenz.pdf` | J. Kergomard, E. A. Petersen, T. Colinot, P. Guillemain, M. Jousserand, 2019, „On the cutoff frequency of conical woodwind instruments“ (ICA 2019) | `https://pub.dega-akustik.de/ICA2019/data/articles/000755.pdf` |
| `Chen_Smith_Wolfe_2009_AcousticsAustralia_Saxophon.pdf` | Jer-Ming Chen, John Smith, Joe Wolfe, 2009, „Saxophone Acoustics: Introducing a Compendium of Impedance and Sound Spectra“ | `https://www.phys.unsw.edu.au/jw/reprints/ChenetalAA.pdf` |
| `Lefebvre_Scavone_Kergomard_2013_arXiv_externe_Tonlochkopplung.pdf` | Antoine Lefebvre, Gary P. Scavone, Jean Kergomard, 2013 (arXiv v2), „External Tonehole Interactions in Woodwind Instruments“ | `https://arxiv.org/pdf/1207.5490` |
| `Baumgart_Grothe_Grundmann_2010_DAGA_Impedanz_FEM.pdf` | Johannes Baumgart, Timo Grothe, Roger Grundmann, 2010, „Modellierung von Impedanzmessungen an Blasinstrumenten“ | `https://www.pub.dega-akustik.de/DAGA_2010/data/articles/000340.pdf` |
| `Hyronimus_Grothe_2019_DAGA_Fagott_Richtung.pdf` | Winfried Hyronimus, Timo Grothe, 2019, „Untersuchung der Richtungsabhängigkeit der Klangfarbe des Fagotts im Anwendungskontext der Musikübertragung“ | `https://pub.dega-akustik.de/DAGA_2019/data/articles/000205.pdf` |
| `Rachor_2024_Heckel1_OMurry_General_Information.pdf`, `…Heckel4…` (zwei Blätter) | David Rachor, 2024, „Heckel, Johann Adam, 18 key bassoon; Heckel1-O-Murry“ / „Heckel4-O-Murry“ | in `abrufe/INDEX.md` |
| `Noreland_etal_2013_arXiv_logische_Klarinette.pdf` | D. Noreland, J. Kergomard, F. Laloë, C. Vergez, P. Guillemain, A. Guilloteau, 2013 (arXiv v2), „The logical clarinet: numerical optimization of the geometry of woodwind instruments.“ | `https://arxiv.org/pdf/1209.3637v2` |
| `Bowen_Buys_Dart_Sharp_2019_AppliedAcoustics_Bassklarinette.pdf` | D. Keith Bowen, Kurijn Buys, Mathew Dart, David Sharp, 2019, „Assessing the sound of a woodwind instrument that cannot be played“ (Applied Acoustics 143) | in `abrufe/INDEX.md` |
| `Ziegenhals_2026_DAGA_Akustik_Instrumentenbau.pdf` | Gunter Ziegenhals, 2026, „Musikalische Akustik im Kontext des klassischen Instrumentenbaus“ — für den Auftrag ohne Nutzen | `https://pub.dega-akustik.de/DAGA_2026/files/upload/paper/638.pdf` |

Aus der Ablage `…\cmake\quellen\rohrblatt-rohr\` gelesen: `Debut_Kergomard_Laloe_2005_Klarinette_Duodezimen.pdf` (S. 22, 24).
