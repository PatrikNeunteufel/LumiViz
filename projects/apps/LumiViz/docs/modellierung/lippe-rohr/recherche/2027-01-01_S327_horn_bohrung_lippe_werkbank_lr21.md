> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2027-01-01_lr21_horn_bohrung_lippe` (geschrieben in LumiViz S327),
> 1 Segment: 2027-01-01 00:33–00:50, claude-opus-5-5, 109 Runden, success, 5,72 USD; Status `fertig`.
> **Unverändert abgelegt in S327** — nur dieser Kopf ist dazugekommen.
> **Gegengelesen in S327:** Tab. 85 am Seitenbild, alle 14 Paare und die 16. Spitze gestopft stimmen; Abb. 88 im nativen Bild (Achsen, Absatz bei 3,74 m,
> kurze Aufweitungen, Becher) entspricht der Beschreibung. Die Angabe, dass die Bohrung schon im zweiten Bericht aus S202 steht, stimmt
> (`2026-11-16_S202_waldhorn_tuba_grundlagen_werkbank.md` §3.1).
> **Nicht gegengelesen:** die Ablesung Punkt für Punkt, die Gegenprobe (Wandverluste, Abstrahlung), Stevenson, Logie, Watts Table 1, der Satz Wachters zum Stimmzug.
> **Offen vor dem Bau des Horns:** Rechte an Wachter 2008 (kein Vermerk in der Arbeit); Pixelkonvention der Kontur (0,25 mm); Lippe und Blasdruck je Stärke
> ohne Messung am Horn.
> **Tabellen und Skripte** (unverändert, Pfade zeigen auf die Werkbank) im Ordner `2027-01-01_S327_horn_bohrung_lippe_werkbank_lr21/`; Seitenbilder und Abrufe bleiben in der Werkbank.

# Bericht: Bohrung, Mundstück und Lippe des Horns in Zahlen

**Vorweg (Hinweis zum Auftrag):** Der Auftrag führt Wachter 2008 nur unter „Stopfen, Mundstück“ und FL7 a sagt, der Bericht aus S202
habe „keine Bohrung in Zahlen“ gefunden. Der **zweite** Bericht aus S202 (`recherche/2026-11-16_S202_waldhorn_tuba_grundlagen_werkbank.md`,
§0 und §3.1) hat aber schon die **vollständige Mensur eines F-Horns** aus Wachter 2008 Abb. 88 digitalisiert, mit Mundstück und gemessenen
Spitzen am selben Instrument — dort „nicht gegengelesen“. Dieser Lauf hat diesen Satz deshalb zuerst geprüft und neu abgelesen, dann im Netz
nach Besserem gesucht.

- **Auftrag:** `auftraege/2027-01-01_lr21_horn_bohrung_lippe.md` (Reihe `lippe-rohr`)
- **Datum:** 2027-01-01
- **Modell:** claude-opus-5-5
- **Reichweite:** 12 Websuchen (Suchmaschine, US); 8 rohe Abrufe mit `curl` (2 Inhalte: Meek 2012, IWK-Seite; 1 × 404; 2 × 403 bei
  `core.ac.uk`; 1 × TLS-Fehler; 2 Schreibfehler meines Aufrufs, wiederholt). Kein Abrufwerkzeug (`WebFetch`) benutzt. Lokal gelesen, alle
  Stellen am Seitenbild: Wachter 2008 (PDF-S. 83, 87, 88, 89; das Bild der Abb. 88 verlustfrei aus dem PDF gezogen), Watts 2009 (S. 7),
  Stevenson 2009 (PDF-S. 54, 55, 200, 201, 202 Text), Logie 2012 (PDF-S. 97–101), Kruger u. a. 2006 (S. 2). Textsuche: Myers 1998, Bromage
  2007, Amann u. a. 2025, Fletcher 2000, Wolfe u. a. 2015, Chen/Smith/Wolfe. Im LumiViz-Repo gelesen: `lippe-rohr/README.md`, die drei
  Berichte `…_waldhorn_tuba_…` (S202 Bohrung vollständig, S202 Grundlagen §0–§5, S203 Nacharbeit vollständig), FL7 a im Konzept.
- **Nicht erreicht:** `test.historicbrass.org` (Norman 2011: `curl` Exit 35, schannel `SEC_E_ILLEGAL_MESSAGE`); `core.ac.uk`
  (Benoit & Chick 2005 und Bromage 2007: HTTP 403, Bot-Prüfung, nicht umgangen); IOA-PDF Goodwin (HTTP 404). Norman 2013 `AppendixB.zip`
  nach Auftrag nicht versucht.

## Ergebnis in einem Satz

**Baubar aus diesen Zahlen, mit zwei benannten Ersatzannahmen:** Für **ein** Instrument — das Engelbert-Schmid-Doppelhorn Nr. 777, F-Seite,
Ventilstellung 0 — liegen Mundstück (Wachter Abb. 52, `[wörtlich]`), Bohrung vom Mundstückrand bis zum Becherrand (Abb. 88, hier am
nativen Bild neu abgelesen, Ø ± 0,5 mm) und gemessene Spitzen 2–15 offen **und gestopft** (Tab. 85, `[wörtlich]`) vor; die Gegenprobe trifft
die Messung bei 20 °C im Mittel −43 Cent, mit dem von Wachter selbst genannten längeren Stimmzug (Hauptrohr −0,099 m) **±0 Cent bei
14,7 Cent Streuung**. Ersatz bleibt: (1) die Kürzung um 0,099 m (Stimmzug, Wachter S. 83), (2) Ort und Länge der Ventilzüge (ideal nach
G11 aus S202, im Hauptrohr). Die B-Seite und Naturhörner in B alto / G sind nur als Kürzung bzw. Verlängerung dieses Satzes baubar — das
ist Ersatz, nicht Beleg.

---

## 1. Bohrung — Schmid 777, F-Seite (Punkt 1)

### 1.1 Quelle

> Stefan Wachter: „Untersuchungen zum Stopfen bei Hörnern“, Diplomarbeit, Universität für Musik und darstellende Kunst Wien (IWK), 2008.
> Lokal `…\cmake\quellen\lippe-rohr\Wachter_2008_StopfenBeiHoernern_Diplomarbeit_mdw.pdf` (153 Seiten). **Rechtehinweis:** auf den Seiten
> 1–8 per Textsuche keiner gefunden („Copyright“, „Urheber“, „Lizenz“: 0 Treffer); Herkunft/URL steht weder in `HERKUNFT.md` noch im
> Index der Quellen — die LumiViz-Sitzung kennt sie aus S199/S202.

Was Abb. 88 ist — **neu geklärt** (S202 ließ es offen), Wachter S. 83 (PDF 88), am Seitenbild `[wörtlich]`:
„Bis 500 Hz konnte der berechnete Impedanzverlauf (Abbildung 89) an den gemessenen Impedanzverlauf angeglichen werden. Bei über 700 Hz waren
die gemessenen Resonanzspitzen des Hornes zu gering ausgebildet, da die Messung des Hornes ohne rechte Hand durchgeführt wurde. […] Die
berechneten Resonanzfrequenzen sind im Vergleich zum gemessenen Impedanzverlauf jeweils tiefer ausgebildet. […] Bei dieser Messung ist die
unterschiedliche Position des Stimmzuges ausschlaggebend, da am Tag der Abmessung des Instruments nicht die Eingangsimpedanz gemessen wurde.“
Abb. 89 trägt die Unterschrift „optimierte Impedanz (rot), gemessene Impedanz (grün)“ unter dem Titel „Optimierungsergebnis“; Abb. 88 steht
in 6.1.1 „Horn ohne Hand“. **Folgerung `[eigene Einschätzung]`:** Abb. 88 ist die mit dem „Optimierer“ (Kausel, Rosenbrock) angeglichene
Mensur, ohne Hand, mit dem Stimmzug vom Tag der Abmessung.

### 1.2 Ablesung (neu, am nativen Bild)

Abb. 88 ist **kein Vektorbild**, sondern ein Rasterbild im PDF (Objekt 667, **1245 × 728 px**, 4 Bit, Palette aus 7 Farben), hier
verlustfrei aus dem PDF gelesen (`pdf_seitenbilder.py` → `seiten/seite087_obj667_1245x728.ppm`, als PNG `seiten/abb88_nativ.png`).

| Größe | Wert | Herkunft |
|---|---|---|
| Teilstriche x | senkrechte Gitterlinien in Spalte 41 (−0,2 m) … 1226 (3,9 m), Abstand 28,9 px = 0,1 m; helle Linie x = 0 in Spalte 99 | `abb88_analyse.py` |
| Teilstriche r | waagrechte Gitterlinien Zeile 1 (+0,17 m) … 705 (−0,17 m), Abstand 20,7 px = 0,01 m; helle Linie r = 0 in Zeile 353 | dto. |
| Maßstab | **3,46 mm/px in x, 0,483 mm/px in r** | `[eigene Rechnung]` |
| Kontur | rot (255,0,0), 1 px breit; d = (untere − obere Konturzeile) × 0,483 mm | `abb88_digital.py` |
| Abschnittsgrenzen | gelbe/türkise Punkte auf der Nulllinie und rote Striche nach innen; 44 Grenzen | `horn_schmid777_F_abschnitte.tsv` |
| Symmetrie | Mitte der Konturen weicht ≤ 0,5 px von Zeile 353 ab | Spalte `versatz_mitte_px` |
| Ablesefehler | x ± 1,7 mm; **d ± 0,5 mm** (je Kontur ± ½ px); Becher zeilenweise x ± 3,5 mm | `[eigene Einschätzung]` |

**Korrektur zu S202:** Die dort genannte Auflösung „0,17 mm in r“ stammt aus einem auf 600 dpi hochgerechneten Bild; das Bild im PDF hat
nur **0,483 mm je Pixel in r**. Die Stufen 11,39 / 11,90 / 12,24 mm aus S202 sind Interpolation, keine Messung. Neue gegen alte Ablesung:
im engen Teil systematisch **+0,2 bis +0,37 mm** (alt: Konturkante, neu: Pixelmitte; welche Konvention die Zeichnung hat, ist offen), im
Becher ± 0,3 mm, bei 3,80 m +2,6 mm (steilster Teil).

### 1.3 Bohrung verdichtet (vollständig in den TSV-Dateien)

| x [m] ab Mundstückrand | Ø [mm] | Abschnitt | Herkunft, Marke |
|---|---|---|---|
| 0 → 0,0674 | 17,5 → 4,65 (Seele bei 31,5 mm) → 6,3 | Mundstück H. Ebner, 16 Wertepaare | Abb. 52 (S. 55, PDF 60) `[wörtlich]`, in S202 am Bild geprüft |
| 0,062 → 0,170 | 7,73 | Mundrohr, Anfang (zylindrisch gezeichnet) | Abb. 88 `[abgelesen]` |
| 0,170 → 0,270 | 7,73 → 10,62 | Mundrohr, konisch | dto. |
| 0,270 → 0,470 | 10,62 | | dto. |
| 0,470 → 2,41 | **11,59** (Stufen auf 12,07 in 1,23–1,73 m) | Hauptrohr mit Ventilen in Stellung 0 | dto. |
| 0,57–0,59; 0,90–0,92; 1,83–1,85; 2,11–2,13 m | je ≈ 2 cm auf 12,56 | kurze Aufweitungen | dto.; ob Muffen oder Ventilanschlüsse: `[eigene Einschätzung, offen]` |
| 2,41 → 2,78 | 12,07 → 12,56 → 13,52 | Übergang | dto. |
| 2,78 / 2,88 / 2,98 / 3,08 / 3,18 / 3,28 / 3,38 / 3,48 / 3,58 / 3,68 | 13,5 / 14,5 / 16,4 / 18,4 / 21,3 / 23,2 / 27,1 / 31,9 / 38,6 / 55,1 | Schallstück (Grenzen der Zeichnung) | dto. |
| 3,737 | **64,7 → 79,2 (Sprung)** | | dto. (in der Zeichnung ein Absatz; Ursache offen, wie in S202) |
| 3,80 / 3,862 | 120–134 / 299 | Becher, Rand | dto. (zeilenweise) |

**Plausibilität gegen eine zweite Quelle** — IWK Wien, Seite „The Viennese Horn“ (`https://www.mdw.ac.at/iwk/viennese-horn/`, abgelegt
`abrufe/iwk_viennese_horn.html`, Abruf 2027-01-01, Fuß „© 2027 Department of Music Acoustics – Wiener Klangstil (IWK)“) `[wörtlich]`:
„With the double horn, the length of this section is determined by the individual instrument's construction, and the diameter begins in a
range of only 7.5-8 mm.“ — „the double horn varies within a much larger diameter range, from 11.5 mm to 13 mm“ — „With the double horn the
player may choose between the 3.7meter long F-horn and the 2.7 meter Bb horn“. Schmid 777: Mundrohr ab 7,73 mm, Hauptrohr 11,59–12,07 mm,
3,86 m — **passt**.

### 1.4 Dateien (je Instrument, nur Schmid 777)

| Datei | Spalten | Herkunft der Spalten |
|---|---|---|
| `horn_schmid777_F_bohrung.tsv` | abstand_m, durchmesser_mm, quelle, seite, marke, ablesefehler | 0–67,38 mm Abb. 52 `[wörtlich]`; ab 71 mm Abb. 88 je Bildspalte (Ø < 60 mm), darüber je Bildzeile |
| `horn_schmid777_F_abschnitte.tsv` | grenze_m, d_links_mm, d_rechts_mm, quelle, seite | Grenzmarken der Abb. 88 |
| `horn_schmid777_F_spitzen.tsv` | n, f_offen_Hz, n_gestopft, f_gestopft_Hz | Tab. 85 `[wörtlich, am Bild]` |
| `wachter777_F_abb88_spalten.tsv`, `…_becher_zeilen.tsv`, `…_knoten.tsv` | Rohablesung mit Pixelzeilen | `abb88_digital.py` |
| `wachter777_F_profil_rechnung.tsv` | Profil der Gegenprobe | `gegenprobe.py` |
| `seiten/` | Wachter PDF-S. 83, 87, 88, 89; Abb. 88 nativ und vergrößert (`abb88_links_x7.png`, `abb88_becher_x3.png`) | |

## 2. Mundstück (Punkt 2)

| Instrument | Werte | Quelle | Marke |
|---|---|---|---|
| **Schmid 777 (dasselbe Instrument)** | Mundstück H. Ebner, trichterförmig: Ø 17,5 mm am Rand innen, Seele 4,65 mm bei 31,5 mm, Rückbohrung bis 67,38 mm auf 6,3 mm (16 Wertepaare) | Wachter Abb. 52, S. 55 | `[wörtlich]` (S202 am Bild geprüft; hier nicht wiederholt) |
| durchsichtiges Messmundstück (Edinburgh), Maße „taken from a Paxman 4C“ | Rand außen Ø 28 mm, innen Ø 18 mm, Tiefe 16 mm, Fenster 22° | Stevenson 2009, Abb. 3.2, S. 28 (PDF 55); Text S. 27 | `[wörtlich, am Bild]`; anderes Instrument, Seele nicht bemaßt |

## 3. Gemessene Impedanz am selben Instrument (Punkt 3)

Wachter Tab. 85 (S. 78, PDF 83), **am Seitenbild gelesen, alle 14 Werte offen und gestopft** `[wörtlich]` — die Werte aus S202 stimmen.

| n | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| offen [Hz] | 85,3 | 131,8 | 173,9 | 220,4 | 262,4 | 305,6 | 352,1 | 397,5 | 437,4 | 482,8 | 526 | 572,5 | 621,8 | 661,8 |
| gestopft [Hz] | 54,5 | 92 | 141,7 | 184,9 | 230,3 | 277,9 | 321,1 | 365,4 | 415,2 | 459,5 | 500,5 | 549,2 | 596,8 | 639,6 |

Dazu gestopft 16. max 689,9 Hz (untere Tafel). „Offen“ = ohne Stopfdämpfer; nach S. 82–83 **ohne rechte Hand** gemessen (die Messung, an
die Abb. 88 angeglichen ist). **Lizenz:** kein Vermerk in der Arbeit (s. 1.1). Höhen der Spitzen nur als Kurve (Abb. 89; in S202
digitalisiert, hier nicht wiederholt).

### 3.1 Gegenprobe (Kettenmatrizen mit Wandverlusten)

`gegenprobe.py`, Ausgabe `gegenprobe_ausgabe.txt`. Profil 1.4, Kegelstümpfe als Treppe ≤ 1 mm (wie der Kern, `Rohr.cpp`), Verluste Keefe
1. Ordnung (Formel des Kerns), Abstrahlung ohne Flansch nach Silva u. a. 2009 Tab. 1 (Beiwerte aus dem S202-Bericht G6), Spitzen auf 0,5 Hz
mit Parabel. Cent gegen Tab. 85 und gegen die F-Naturtonreihe n · 43,654 Hz (a′ = 440) `[eigene Rechnung]`:

| n | A: 20 °C [Hz] | Cent gg. Messung | C: 26,85 °C (Luft des Kerns) | Cent | D: 20 °C, Hauptrohr −0,099 m | Cent gg. Messung | Cent gg. Naturton |
|---|---|---|---|---|---|---|---|
| 2 | 83,77 | −31 | 84,70 | −12 | 86,57 | +26 | −15 |
| 3 | 129,16 | −35 | 130,61 | −16 | 132,47 | +9 | +20 |
| 4 | 172,44 | −15 | 174,39 | +5 | 176,49 | +26 | +19 |
| 5 | 214,27 | −49 | 216,69 | −29 | 220,19 | −2 | +15 |
| 6 | 257,31 | −34 | 260,23 | −14 | 264,13 | +11 | +15 |
| 7 | 301,54 | −23 | 304,98 | −4 | 308,63 | +17 | +17 |
| 8 | 341,11 | −55 | 345,01 | −35 | 349,68 | −12 | +2 |
| 9 | 382,44 | −67 | 386,82 | −47 | 392,63 | −21 | −1 |
| 10 | 427,50 | −40 | 432,40 | −20 | 437,58 | +1 | +4 |
| 11 | 467,52 | −56 | 472,89 | −36 | 479,20 | −13 | −4 |
| 12 | 509,53 | −55 | 515,40 | −35 | 523,90 | −7 | 0 |
| 13 | 556,07 | −50 | 562,48 | −31 | 568,35 | −13 | +3 |
| 14 | — (nicht getrennt) | — | 606,16 | −44 | 617,24 | −13 | +17 |
| 15 | 641,97 | −53 | 649,36 | −33 | 658,40 | −9 | +10 |
| **Mittel / Streuung** | | **−43 / 15** (ohne n = 14) | | **−25 / 15** | | **0,0 / 14,7** | |

- In A (und B, nur Abb. 88 mit dem gezeichneten Mundstück) hat die Spitzensuche bei 20 °C die 14. Spitze nicht als eigenes Maximum
  gefunden; die Zuordnung griff auf die 15. (641,97 Hz). Mittel A ohne n = 14: −43,2 Cent; B: −42,7 Cent `[eigene Rechnung]`. Mundstück
  aus Abb. 52 statt aus der Zeichnung: ≤ 1,2 Cent.
- Die Kürzung für Mittel 0 ist **0,099 m** — dieselbe Größe wie in S202 (0,10 m), obwohl die Ablesung im engen Teil um ≈ 0,25 mm weiter ist.
- Die Kürzung ist **Ersatz**: Wachter nennt den Stimmzug als Ursache, gibt aber keine Länge. Temperatur der Messung: nicht genannt
  (Wachter S. 83 nennt „Temperaturunterschiede“ als zweite mögliche Ursache); +6,85 K schieben um ≈ +18 Cent (A → C).
- Streuung 14,7 Cent bleibt auch nach der Kürzung: Zielgröße „Tonhöhe ± 10 Cent“ hält dieser Satz für die **Impedanzspitzen** nicht ganz
  (Spitzen 2 und 4: +26 Cent); die gespielte Tonhöhe liegt ohnehin nicht genau auf den Spitzen.

## 4. Lippe und Blasdruck am Horn (Punkt 4)

| Quelle | Stelle | Instrument, Note | Wert | Marke |
|---|---|---|---|---|
| Stevenson 2009 (Samuel D. F. Stevenson, „Experimental Investigations of Lip Motion in Brass Instrument Playing“, PhD Edinburgh) | Abb. 6.7, S. 174 (PDF 201) | „horn“, F3, ohne Ventil, Spieler JC | Munddruck Gleichanteil ≈ 2,3 kPa, Schwingung ≈ 1,4 … 3,2 kPa; Lippenfläche Spitzen ≈ 6–7 mm²; Mundstückdruck ≈ −1,8 … +0,8 kPa | `[abgelesen ± 0,2 kPa, ± 1 mm²]` |
| dto. | S. 175 (PDF 202), Text | dto., auch mit Ventilen 2+3 (Abb. 6.8) | „the mouthpiece pressure increases steadily until approximately 2kPa when the acoustic oscillation begins. In both measurements on the horn the pressure rise is approximately the same: 10Pa/s.“ (gemeint ist nach Abb. 6.7 der **Munddruck**) | `[wörtlich, Textebene]`; „10Pa/s“ so gedruckt — passt nicht zu ≈ 0,5 kPa in 100 ms der Abbildung |
| Logie 2012 (Shona Mary Logie, „An Acoustical Study of the Playing Characteristics of Brass Wind Instruments“, PhD Edinburgh) | Abb. 4.3, S. 79 (PDF 100) | „Horn“, Bindung D3 → D4 und D4 → D3, je 30 ms | gemessener Munddruck: D3 ≈ 233 Pa, Senke ≈ 188 Pa, D4 ≈ 340 Pa; abwärts 359 → ≈ 216–225 Pa | `[abgelesen ± 5 Pa]`; Instrument auf S. 77–80 nicht genannt — laut Abschnitt 3.4 vermutlich das Meinl & Lauber/Paxman „baroque“ horn in D `[eigene Einschätzung]` |
| dto. | Abb. 4.4, S. 80 (PDF 101) | dto. | „Resonant freq of lip as model input“ ≈ 147 → 295 Hz = gemessene Spielfrequenz | `[abgelesen]`; **keine Messung der Lippenresonanz**, Modellannahme |
| dto. | S. 78 (PDF 99) | — | „Values for the mass, damping, surface area and quality factor of the lips were estimated to allow the lip model to oscillate“ — **keine Zahlen** auf S. 76–80 | `[wörtlich, am Bild]` |

**Zur Einordnung `[eigene Einschätzung]`:** Logies Werte (0,2–0,36 kPa) liegen eine Größenordnung unter Stevensons (≈ 2 kPa) bei
ähnlicher Lage (D3/F3); die Dynamik ist in beiden Quellen nicht angegeben. Masse, Güte und Lippenfrequenz gegen Ton für Hornisten: **nicht
gefunden** (Yoshikawa & Muto 2003 und Yoshikawa 1995, JASA 97, DOI 10.1121/1.412066, nur in Suchergebnissen, nicht frei). Blasdruck je
Note in pp, mf, ff: **nicht gefunden**. Kruger u. a. 2006 (ICMPC9) nennt zwei Hornisten, zeigt aber nur die Trompete (S. 2, am Bild).

## 5. Hand im Becher (Punkt 5)

| Quelle | Instrument | Wert | Marke |
|---|---|---|---|
| Wachter 2008 Tab. 85 (s. 3) | Schmid 777, gestopft mit Stopfdämpfer | 14 Spitzenpaare offen/gestopft | `[wörtlich]` |
| Adam Watts, „Acoustical Investigations of the French Horn and the Effects of the Hand in the Bell“, Phys498POM, UIUC, Spring 2009 (lokal `Watts_2009_FrenchHornImpedance_UIUC_Phys498POM.pdf`; URL laut Suche `https://courses.physics.illinois.edu/phys406/sp2017/Student_Projects/Spring09/Adam_Watts/A_Watts_Phys498POM_Spring09_Final_Report.pdf`) | Conn 8D, künstliche Hand; Table 1, S. 7, am Bild | F-Seite, Verschiebung durch die Hand je Spitze („Change“, Cent): −13,0 / −19,3 / −23,2 / −26,0 / −27,9 / −29,3 / −30,4 / −27,4 / −21,4 / −29,2 / −30,0 / −16,8 / −33,7 / −46,0 / −43,2 (Spitzen F2 … F5, ohne Hand 85,5 … 770,5 Hz); B-Seite (Mode 1 = B♭2, 121,5 Hz, bis Mode 11 = F5) 0 / −9,4 / −21,4 / −23,1 / −33,6 / −32,9 / −21,8 / −28,8 / −23,1 / −46,8 / −52,3 (Grundton 45,5 Hz: 0) | `[wörtlich, am Bild]`; kein Rechtehinweis gefunden; Studentenbericht |
| Wachter 2008 Abb. 55, 57, 60 (Textebene) | Schmid 777, mit und ohne Hand, ohne Schallbecher | nur Kurven | `[Textebene]`, nicht abgelesen |
| Dell u. a. 2010 | — | schon bekannt (Auftrag) | — |

Eine Hand als **Maß** (Geometrie im Becher) wurde nicht gefunden.

## 6. Liste der gesperrten oder nicht erreichten Dateien (geordnet nach Nutzen für Punkt 1)

| # | Was | DOI / Kennung | geprüfte Adresse, Ergebnis |
|---|---|---|---|
| 1 | Norman 2013, `AppendixB.zip` (Bohrungen von > 100 Hörnern) | handle 1842/8860 | nach Auftrag nicht versucht (S203/2027-01-01: 401) |
| 2 | Norman 2011, „An Acoustical Approach to the Question of Early Horn Technique“, HBSJ 23, 67–88 | 10.2153/0120110011004 (laut Suchergebnis) | `https://test.historicbrass.org/edocman/hbj-2011/HBSJ_2011_JL01_004_Norman.pdf` — `curl` Exit 35 (TLS), 2027-01-01 |
| 3 | Benoit & Chick 2005, Paxman 40 (ParCo, NIC Series 33, 423–430) | — | `https://core.ac.uk/download/35010128.pdf` — HTTP 403 (`abrufe/core_35010128_Antwort403.html`); Jülicher Ablage nicht gefunden (1 Suche) |
| 4 | Widholm 2016, HBSJ 28, 163–178 (Wiener Horn / Doppelhorn) | 10.2153/0120160011010 | `test.historicbrass.org/edocman/hbj-2016/HBSJ_2016_JL01_010_Widholm.pdf` — in diesem Lauf nicht neu versucht (gleicher Server wie 2) |
| 5 | Campbell, Gilbert, Myers 2021, *The Science of Brass Instruments* | 10.1007/978-3-030-55686-0 | Buch, nicht versucht |
| 6 | Goodwin, „Impulse methods in brass instrument measurement“ (IOA; Paxman-Horn, eigens gebaut) | — | `https://www.ioa.org.uk/system/files/publications/J%20GOODWIN%20IMPULSE%20METHODS%20IN%20BRASS%20INSTRUMENT%20MEASUREMENT.pdf` — HTTP 404 |
| 7 | Yoshikawa 1995, „Acoustical behavior of brass player's lips“, JASA 97 | 10.1121/1.412066 | nur Suchergebnis (Lippe, Punkt 4) |

## 7. Gelesene Dateien (Grundlage der Ablage)

| Datei | Autor(en), Jahr, Titel (erste Seite) | URL | Nutzen |
|---|---|---|---|
| `abrufe/Meek_2012_ImpedanceOptimisation_MSc.pdf` | Craig Meek, „Computational Impedance Generation and Bore Optimisation for Matlab“, MSc AMT Edinburgh (2012 laut URL) | `https://www.acoustics.ed.ac.uk/wp-content/uploads/AMT_MSc_FinalProjects/2012__Meek__AMT_MSc_FinalProject_ImpedanceOptimisation.pdf` | negativ: Instrument 2,38 m (S. 21), kein Horn |
| `abrufe/iwk_viennese_horn.html` | IWK Wien, „The Viennese Horn“ | `https://www.mdw.ac.at/iwk/viennese-horn/` | 1.3 |
| `abrufe/Goodwin_IOA_ImpulseMethodsBrass.pdf` | **kein PDF** — HTML-Fehlerseite 404 unter diesem Namen (nicht umbenennbar ohne Löschen) | s. 6 | — |
| lokal `quellen/lippe-rohr/…` | Wachter 2008, Watts 2009, Stevenson 2009, Logie 2012, Kruger u. a. 2006 | — | 1–5 |

`abrufe/INDEX.md` nennt Größe und SHA-256.

## 8. Was nicht geliefert ist — und was die LumiViz-Sitzung selbst prüfen muss

**Nicht geliefert:** Ventilzüge (Ort, Länge, Weite) und B-Seite des Schmid-Horns; eine zweite Hornbohrung in Zahlen (alle Wege gesperrt,
s. 6); Lippenmasse, Güte, Lippenfrequenz gegen Ton am Horn; Blasdruck je Note in pp/mf/ff; Hand als Maß; Lizenzen im Wortlaut für Wachter,
Watts, Stevenson, Logie (in den Dokumenten keine gefunden).

**Selbst prüfen:**

1. Die Pixelkonvention der Kontur (Mitte gegen Kante): ändert den engen Teil um ≈ 0,25 mm Ø (≈ 2 %); in der Gegenprobe zusammen mit dem
   Stimmzug wirksam. `seiten/abb88_links_x7.png` zeigt die 1-px-Linie.
2. Der Sprung bei 3,737 m (64,7 → 79,2 mm) — in Bild und Grenzmarken vorhanden, Ursache offen.
3. Die kurzen Aufweitungen (1.3) als möglicher Hinweis auf die Lage der Ventile — nicht belegt.
4. Stevenson S. 175 „10Pa/s“ gegen die Abbildung (≈ 5 kPa/s); und welches Horn Logie in Kap. 4 rechnet.
5. Ob Hörner in B alto / G (KV 550) aus diesem F-Satz durch Kürzen/Verlängern des Hauptrohrs gebaut werden dürfen — das ist ein Entscheid,
   kein Beleg (Bonet 2014 zeigt, dass Naturhörner andere Becher und Stufen haben).

Hilfsdateien: `pdf_stroeme.py`, `pdf_seitenbilder.py`, `abb88_analyse.py`, `abb88_digital.py`, `gegenprobe.py`, `gegenprobe_ausgabe.txt`,
`tsv_bauen.py`, `html_text.py`, `index_schreiben.py`, `stevenson_s202.txt`.
