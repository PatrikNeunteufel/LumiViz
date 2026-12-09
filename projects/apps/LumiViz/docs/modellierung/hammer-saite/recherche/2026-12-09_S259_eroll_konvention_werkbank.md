# Bericht: Zeitmaß der eRoll-MIDI-Scans — 400 oder 300 Ticks je Zoll Papier?

> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-09_48_eroll_konvention` (gestellt in LumiViz S259 nach GS9-1 a), 1 Segment: 2026-12-09 23:00–23:19, claude-opus-5-5, 76 Runden, success, 4.53 USD; Status `fertig`.
> **Unverändert abgelegt in S259** — nur dieser Kopf ist dazugekommen. Rollenscans (MIDI), Trachtmans Seiten und Dokumente, MMD-Beiträge, Skripte und die Liste der Abrufe liegen im Ordner gleichen Namens bei der Werkbank; ein PDF hat der Lauf nicht gelesen.
>
> **Gegengelesen in S259:**
> - **Prüfweg 3 (trägt die Antwort) — nachgerechnet:** `raster2.py` auf Ampico 62391 und Welte Licensee C1275 gibt 13,44 und 11,88 Ticks je Lochreihe (Kohärenz 0,70 / 0,68), bei 400 Ticks je Zoll 357,1 und 404,0 Reihen je Fuß — wie im Bericht.
> - **Stahnke, MMD 1997.02.09.24 — stimmt:** „Early Ampico rolls advance at 240 rows per foot; around 1921 this changed [to 360]“ und „Early Welte-Mignon Licensee rolls were perforated at 360 rows per foot“ stehen im abgelegten Beitrag.
> - **Trachtman, *Converting Piano Rolls to MIDI files* — stimmt:** „accuracy of 0.0025 inches“ steht in der abgelegten Seite.
> - **Nicht gegengelesen:** Prüfweg 1 (SUPRA-Paare), Backs Seite, die Viertel je Minute (aus Bericht 46 übernommen).

> **Auftrag:** `auftraege/2026-12-09_48_eroll_konvention.md`  
> **Datum:** 2026-12-09  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 5 Websuchen; 26 Dateien roh geladen (`abrufe/`, Liste mit Zeit und SHA-256 in `abrufe/INDEX.md`):
> 7 MIDI-Rollenscans (4 pianola.co.nz, 3 weitere SUPRA-Kontrollen) und 3 SUPRA-MIDI-Dateien zu den Vergleichsrollen,
> 5 Seiten/Dokumente von trachtman.org (Webarchiv, darunter 2 Word-Dokumente), D. Backs Seite zum Rollenscannen,
> 2 MMD-Beiträge von W. Stahnke, der SUPRA-Index, der Pianolatron-Katalog, Dateilisten aus dem Webarchiv (CDX) und
> von GitHub. Dazu wiederverwendet aus Lauf 46: 4 Scans und mehrere MMD-Seiten. **Kein PDF gelesen.** Nicht erreicht:
> *School of Ragtime* bei IMSLP (die Bestätigungsseite liefert statt des PDFs eine gepackte HTML-Seite, abgelegt als
> `abrufe/Joplin_1908_School_of_Ragtime_IMSLP05494.pdf`, 724 Bytes, **kein PDF**); Trachtmans Programmpaket
> `RollScanConverter_XML_2007June23.zip` nicht geladen (Archiv mit Programm, nach `CLAUDE.md` ausgeschlossen).

## Antwort in einem Satz

**Für die eRoll-Scans von pianola.co.nz gilt 400 Ticks je Zoll (bei 480 Ticks je Viertel und MIDI-Tempo = Rollentempo;
die Messungen liegen 0,2–0,8 % daneben), nicht 300 — fest durch zwei Rastermessungen an Perrys eigenen Scans aus
derselben Zeit gegen belegte Stanzungen, durch Trachtmans Beschreibung seines Wandlers und durch den Abgleich zweier
Perry-Scans mit SUPRA; daraus *Maple Leaf Rag* (Uni-Record 202705, Rollentempo 55) ♩ ≈ 122 (Strains 120,5–126,0)
und *The Entertainer* (QRS 30358, Rollentempo 70) ♩ ≈ 106 (105,3–105,8).**

Offen bleibt ein Widerspruch, der die Umrechnung nicht berührt: Perrys Angabe „408 rows per foot“ für die
Uni-Record-Rolle passt nur zu 300 Ticks je Zoll; mit 400 ergäbe das gemessene Raster ≈ 541 Reihen je Fuß
(Abschnitt 4).

---

## 1. Prüfweg 1 — dieselbe Rolle bei pianola.co.nz und in SUPRA

### 1.1 Gefundene Paare

Stanford SUPRA (GitHub `pianoroll/SUPRA`) enthält nur **Welte-Mignon rot (T-100)**, 478 Rollen; der
Pianolatron-Katalog nennt dazu 89 Rollen „88-note“, 7 „welte-licensee“, 6 „duo-art“ (`abrufe/supra_github_tree.json`,
`abrufe/pianolatron_catalog.json`) [wörtlich, Feldinhalt]. Abgleich der Rollennummern gegen die vollständige
Webarchiv-Liste von pianola.co.nz (`abrufe/cdx_pianola_midi.txt`) und von trachtman.org (`abrufe/cdx_trachtman.txt`;
Skript `abgleich.py` für die 88er-/Licensee-Rollen, für Welte über den SUPRA-Index): **kein 88er-Paar, kein
Licensee-Paar; zwei Welte-Paare**, beide mit Perrys Scan einer **amerikanischen Licensee-Pressung** und SUPRAs Scan der
**roten Welte-Rolle** desselben Titels:

| Paar | pianola.co.nz (Perry) | SUPRA | Marke |
|---|---|---|---|
| A | `Butterfly_Welte-C1275_pianola.co.nz.mid`: „Welte-Mignon Reproducing Record #C1275“, Grieg spielt *Butterfly* op. 43/1, `/roll_class: Welte-Licensee`, `/roll_tempo: 85`, `/notes: American DeLuxe 'Brown Box' issue from original Red Welte T-100 master`, `/date_scanned: 2011-01-25`, `/scanning_system: MK4 Bicolour with Direct Drive Capstan` | `Butterfly_Welte-1275_SUPRA_jw822wm2644_raw.mid` (Welte-Mignon 1275, `@LENGTH_DPI: 300.25ppi`, Division 591; die `_exp`-Datei derselben Rolle hat Division 570) | [wörtlich] Feldinhalte |
| B | `PeerGyntSuite2_Welte-D1480_pianola.co.nz.mid`: „Welte Mignon #D1480“, Olga Samaroff, `/roll_class: Welte Licensee`, `/roll_tempo: 80-90` (MIDI-Tempo 80), `/date_scanned: 2011-12-13` | `PeerGynt_Welte-1480_SUPRA_vz717bq6543_raw.mid` (Welte-Mignon 1480, „Peer Gynt suite“, Division 570) | [wörtlich] |

Nach der SUPRA-Spezifikation ist „Each MIDI tick … equivalent to one pixel row in the original image“ bei „300 DPI
(or more precisely 300.25 DPI)“, das Rollentempo = Division / 6 (`../2026-12-08_46_joplin_tempo/abrufe/stanford_supra_midi_spec.html`)
[wörtlich]. Die Division ist **kein Etikettwert**: dieselbe Rolle 1275 hat 591 (raw) und 570 (exp) [wörtlich,
Dateikopf]; im SUPRA-Index steht kein Tempo-Feld (`abrufe/supra_index.aton.txt`).

### 1.2 Messung

Verfahren (`vergleich.py`, `vergleich2.py`): Einsätze gleicher Tonhöhe in beiden Dateien (SUPRA: nur Notenkanäle 1/2,
nur Einsätze mit Anschlag 96 = vom Parser erkannter Notenbeginn), Suche des Maßstabs k = Perry-Ticks je SUPRA-Zeile
und des Versatzes, dann lineare Regression über alle Paare innerhalb ±40/±20/±10 Ticks. Keine Glättung, keine
Beschleunigungs-Korrektur (beide Tick-Achsen sind Papierlänge; SUPRAs Beschleunigung steckt nur in der Tempospur).

| Paar | Einsätze Perry / SUPRA | Paare (±40 / ±10 Ticks) | k (Perry-Ticks je SUPRA-Zeile) | k in den drei Dritteln | Rest-RMS (±10) | Marke |
|---|---|---|---|---|---|---|
| A Butterfly | 935 / 935 | 706 (±30) / 226 (±8) | **1,15798** | 1,15776 / 1,15788 / 1,15824 | 4,9 Ticks | [eigene Rechnung] |
| B Peer Gynt | 3367 / 3384 | 2397 / 665 | **1,11010** | 1,10991 / 1,11017 / 1,10989 | 6,0 Ticks | [eigene Rechnung] |

Der Maßstab ist über die ganze Rolle konstant (Abweichung der Drittel ≤ 0,04 %); die Notenzahl stimmt bei A exakt.

### 1.3 Rechnung

Die beiden Scans zeigen **verschiedene Papiere** (rote Rolle und Licensee-Pressung). Ticks je Zoll der Perry-Datei
folgen daraus nur, wenn man weiß, wie lang die Licensee-Pressung gegenüber der roten Rolle ist — das weiß ich nicht.
Fest ist dagegen die **Spielzeit der Aufnahme**: Grieg und Samaroff haben je einmal gespielt; jede Rolle soll das
bei ihrem Tempo wiedergeben.

Perry-Datei bei MIDI-Tempo T_P und 480 Ticks/Viertel: 8·T_P Ticks/s. In SUPRA-Zeilen je Sekunde: 8·T_P / k; als
SUPRA-Rollentempo (Zeilen/s ÷ 6):

| Paar | T_P | 8·T_P / k (Zeilen/s) | gleichwertiges SUPRA-Tempo bei **Lesart 400** | bei **Lesart 300** (× 0,75) | SUPRA-Division / 6 | Marke |
|---|---|---|---|---|---|---|
| A | 85 | 680 / 1,15798 = 587,2 | **97,9** | 73,4 | 98,5 (raw), 95,0 (exp) | [eigene Rechnung] |
| B | 80 | 640 / 1,11010 = 576,5 | **96,1** | 72,1 | 95,0 | [eigene Rechnung] |

Lesart 400 heißt: die Perry-Datei im Datei-Tempo gibt die Licensee-Rolle bei ihrem Rollentempo wieder; dann spielt sie
die Aufnahme so schnell wie SUPRA die rote Rolle bei 98,5 bzw. 95 — **Abweichung −0,6 % (A gegen raw), +3,0 % (A gegen
exp), +1,1 % (B)**. Lesart 300 hieße: die Licensee-Rolle bei ihrem Rollentempo spielte die Aufnahme **≈ 25 % langsamer**
als SUPRA die rote Rolle. Zum Vergleich der Welte-Papiergeschwindigkeit nennt eine Suchzusammenfassung eines
MMD-Beitrags von 1995 „48 mm/sec (9.45 feet/minute, or "Tempo 94.5")“ [nur Zusammenfassung, Beitrag nicht gelesen].

**Ergebnis Prüfweg 1:** stützt Lesart 400 deutlich (Abweichung ≤ 3 % gegen 25 %), **aber nur mittelbar** — es setzt
voraus, dass Perrys Rollentempo (85, „80-90“) und SUPRAs Konventionstempo (95–98,5) beide die Absicht der Hersteller
treffen. Ticks je Zoll lassen sich aus diesen Paaren nicht unmittelbar rechnen. Setzt man Lesart 400 ein, folgt
für die Licensee-Pressung eine Papierlänge von 1,15798·300,25/400 = 0,869 (A) bzw. 0,833 (B) der roten Rolle
[eigene Rechnung] — nicht nachgeprüft. **Marke: [eigene Rechnung], Belegkraft mittel.**

---

## 2. Prüfweg 2 — Beschreibung des Wandlers

| Aussage | Wortlaut | Fundstelle | Marke |
|---|---|---|---|
| Tick = 0,0025 Zoll | „The ScanImageMIDI is created using a MIDI Ticks-Per-QuarterNote (TPQN) value of 480. Using MIDI to represent the hole locations in this format corresponds to a physical resolution of the hole locations to an accuracy of 0.0025 inches.“ — und: „Note start/stop events are represented to an accuracy of 0.0025 inches.“ | W. Trachtman, *Converting Piano Rolls to MIDI files*, Abschnitt „Step 2“, `abrufe/trachtman_scanningbackground.htm` (Webarchiv von trachtman.org/rollscans/scanningbackground.htm) | [wörtlich] |
| daraus | 1 / 0,0025 = **400 Ticks je Zoll** | — | [eigene Rechnung] |
| eRoll aus ScanImageMIDI | „My PunchMasterMIDI to E-RollMIDI converter software shifts and stretches the PunchMasterMIDI file hole location information to account for the interaction of the holes in the paper piano roll with the physical slots on the player piano tracker bar.“ / „The eRollMIDI file can also be created directly from the ScanImageMIDI file …“ | ebd., „Step 4“ und Übersicht | [wörtlich] |
| Zwischenformat Punch-Raster | „each punch row is set equal to 24 MIDI ticks … The TPQN used for the PunchMasterMIDI file was set to 192 rather than 480.“ | ebd., „Step 3“ | [wörtlich] — passt zu Barcz’ „24 ticks per row“ im Perforation Editor (Lauf 46) |
| Scanner-Auflösung ≠ Tick | „my scans are produced at a resolution of 402 Lines/Inch in the direction of motion of the paper (vertical axis)“; „the horizontal axis resolution of 300 DPI is set by the Dyna CIS unit“ | ebd., „Step 1“ | [wörtlich] — **die 300 dpi sind die Querauflösung**; die Längsauflösung kommt vom Capstan |
| LPI im CIS-Kopf | „Lines Per Inch in the vertical axis. This describes the number of steps needed to move the paper roll or media 1 inch.“ | *CIS File Format*, `abrufe/trachtman_CIS_File_Format.doc` (Text mit `doctext.py` gezogen) | [wörtlich] |
| Wandler rechnet über LPI | „As expected I found that altering the number of lines per inch and re-processing the tune altered the playing tempo proportionally.“ — „The 85 bpm roll tempo indicated in the .CIS file was preserved by the RollScanConverter and reproduced in the e-roll midi file“ | D. Back, *Wurlitzer Paper Music Roll Scanning*, Abschnitt 4.3, `abrufe/midimusic_rollscan.html` | [wörtlich] |

Damit erklärt sich `/CIS_file_LPI: 360` in den Trachtman-Dateien: es ist die Zeilenzahl des Scanners je Zoll (MK3),
die der Wandler in Zoll und damit in Ticks zu 0,0025 Zoll umrechnet — weder 360 noch 300 erscheinen in der Datei als
Ticks je Zoll [eigene Rechnung aus den Zitaten]. Folge der Zitate: Bei falschem LPI im CIS-Kopf ist auch das
Tick-Maß falsch (Back fand bei einer Band-Orgel-Datei „about 120bpm, which is 40% too fast“) [wörtlich] — deshalb
zählt Prüfweg 3 mehr als die Beschreibung.

**Perrys Verfahren:** In Perrys Dateien steht nur `/scanning_system: MK4 Bicolour with Direct Drive Capstan`, kein
Wandler. Dass er Trachtmans Wandler nutzt, ist **nicht belegt** [eigene Einschätzung: wahrscheinlich — gleiches
Schlüsselwort-Schema `/roll_tempo:` usw., Back nennt den RollScanConverter „the only program that I know of which can
do this job effectively“ [wörtlich]]. **Ergebnis Prüfweg 2: 400 Ticks je Zoll für Trachtmans Wandler [wörtlich +
eigene Rechnung]; für Perry nur mittelbar.**

---

## 3. Prüfweg 3 — Raster bekannter Stanzung in Perrys Scans

### 3.1 Belegte Stanzungen

W. Stahnke, „Hole-for-Hole Replicating“, MMD 1997.02.09.24 (`abrufe/mmd_1997.02.09.24.html`) [wörtlich]:
„Early Duo-Art rolls used a row advance of (nominally) 256 rows per foot; in the mid-1920s this was upgraded to 384.
Early Ampico rolls advance at 240 rows per foot; around 1921 this changed to 360. … Stoddard-Ampico rolls (which used
400 rows per foot). Early Welte-Mignon Licensee rolls were perforated at 360 rows per foot using the Republic
perforators; in 1921 this too was changed, to 405.“
Trachtman, *Recovering Inherent Roll Punch Matrix Spacing Information* (`abrufe/trachtman_RecoveringPunchMatrixSpacing.doc`):
„corresponds to a punch matrix operating at about 353 steps per foot. This is very close to the expected 356 Ampico
spacing“ [wörtlich].

### 3.2 Messung

Verfahren (`raster2.py`): alle Abstände Einsatz–Einsatz und Ende–Ende gleicher Tonhöhe sowie aufeinanderfolgender
Einsätze (4–600 Ticks); Phasenkohärenz über Rasterweiten 5–40 Ticks, Schritt 0,01 Tick; genannt ist das Maximum.
Reihen je Fuß = 12 × Ticks-je-Zoll / Rasterweite.

| Scan (pianola.co.nz, Perry) | gescannt | Rasterweite (Kohärenz) | Reihen/Fuß bei 400 | bei 300 | belegte Stanzung | Marke |
|---|---|---|---|---|---|---|
| Ampico 62391 *Opera Waltz* (c1923), `OperaWaltz_Ampico-62391_pianola.co.nz.mid`, Tempo 80 | 2010-05-12 | **13,44** (0,70) | **357,1** | 267,9 | 360 ab ≈ 1921 (Stahnke); „356“ (Trachtman) | [eigene Rechnung]; Stanzung [wörtlich] |
| Welte Licensee C1275 *Butterfly* (DeLuxe „Brown Box“) | 2011-01-25 | **11,88** (0,68) | **404,0** | 303,0 | 405 ab 1921 (Stahnke) | [eigene Rechnung]; Stanzung [wörtlich] |
| Welte Licensee D1480 *Peer Gynt* | 2011-12-13 | 9,42 (0,36, schwach) | 509,6 | 382,2 | 360 oder 405 | [eigene Rechnung] — **passt zu keiner Lesart** |
| Uni-Record 202705 *Maple Leaf Rag*, Scan 2010 | 2010-03-30 | 8,84 (0,49) | 543,0 | 407,2 | **nicht belegt** (Perry: 408) | [eigene Rechnung] |
| dto., Scan 2007 | 2007-05-12 | 8,89 (0,54) | 539,9 | 404,9 | dto. | [eigene Rechnung] |
| QRS 30358 *The Entertainer* | 2010-09-15 | 39,85 (0,88) = 4 × 9,96 | 481,9 (Grundraster 9,96) | 361,4 | nicht belegt | [eigene Rechnung] |

Zum Vergleich ein Trachtman-Scan: QRS 9725/9726 (`../2026-12-08_46_joplin_tempo/abrufe/QRS-9725_MapleLeafRag_trachtman.mid`)
18,16 Ticks → 264,3 Reihen/Fuß bei 400 (= 2 × 132, Perrys Connorized-Wert), 198,2 bei 300 [eigene Rechnung]; ob die
QRS-Neuauflage das Connorized-Raster behielt, ist nicht belegt.

**Ergebnis Prüfweg 3:** Die beiden Scans mit belegter Stanzung treffen sie bei 400 Ticks je Zoll auf **−0,8 %
(Ampico) und −0,2 % (Licensee)**; bei 300 träfen sie keinen belegten Wert. Der Ampico-Scan stammt aus derselben Zeit
und von derselben Anlage wie der Uni-Record-Scan 2010 (6 Wochen Abstand). **Marke: [eigene Rechnung] auf
[wörtlich] belegten Stanzungen; Belegkraft hoch.** Rasterweite ±0,02 Ticks (Halbwertsbreite der Kohärenz größer;
die Nachbarwerte liegen innerhalb 0,01 der Spitze).

---

## 4. Prüfweg 4 — Lochvorschub der Uni-Record-Rollen 1916

**Nicht gefunden** neben Perrys Forenbeitrag. Gesucht: eine Websuche (Stanzung Aeolian/Duo-Art/Ampico/Welte, MMD);
gelesen Stahnke 1997 (nur Duo-Art 256/384, nicht Uni-Record) und Stahnke „Duo-Art Punch Advance“, MMD 1996.12.04.14
(`abrufe/mmd_1996.12.04.14.html`, nur abgelegt, nicht ausgewertet). Kein AMICA-Bulletin, kein Aeolian-Katalog erreicht.

Der Widerspruch: Perry, MMD 2007.08.14.05: „The Aeolian Uni-Record roll of "Maple Leaf Rag" has a punch advance of
408 rows per foot“ [wörtlich, `../2026-12-08_46_joplin_tempo/abrufe/mmd_2007.08.14.05.html`]. Das gemessene Raster
(8,84/8,89 Ticks) ergibt 407/405 Reihen je Fuß **nur bei 300** Ticks je Zoll; bei 400 sind es 540–543. Weder 256 noch
384 (Duo-Art) passen bei einer der Lesarten (bei 400: 18,75 bzw. 12,5 Ticks; bei 300: 14,06 bzw. 9,38). [eigene
Rechnung]
Deutung [eigene Einschätzung, nicht belegt]: Perrys Zahl stammt vermutlich aus seinem Scan mit einer Annahme von
300 Zeilen je Zoll (Scanner-dpi); die Rastermessung am Ampico-Scan derselben Zeit schließt aus, dass Perrys Dateien
2010 mit 300 Ticks je Zoll entstanden. Ebenso möglich: das Raster der Uni-Record-Rolle ist ein Mischraster der
BluesTone-Nachpressung (1995), keine Aeolian-Stanzung. **Für die Umrechnung ins Tempo ist das unerheblich**, weil
Prüfweg 3 das Tick-Maß an Perrys Anlage selbst festlegt.

---

## 5. Prüfweg 5 — Joplin, *School of Ragtime*

**Nicht geliefert.** IMSLP führt die Ausgabe als IMSLP05494 (`abrufe/imslp_school_of_ragtime.html`, Link
`ImagefromIndex/05494`) [wörtlich, Feldinhalt]; der Abruf über die Bestätigungsseite lieferte eine gepackte HTML-Seite,
kein PDF. Es bleibt bei Lauf 46: Wortlaut nur aus zweiter Hand (Slayton, MMD 2001.05.15.08), ohne Seite.

---

## 6. Ergebnis

| Prüfweg | Ergebnis Ticks/Zoll | Belegkraft |
|---|---|---|
| 1 SUPRA-Paare (Welte rot ↔ Licensee) | Lesart 400: Spielzeit ±0,6–3 % gleich; Lesart 300: 25 % Abweichung | mittelbar, [eigene Rechnung] |
| 2 Wandler (Trachtman) | 400 („0.0025 inches“ je Tick bei 480 TPQN) | [wörtlich] für Trachtman; für Perry nicht ausdrücklich |
| 3 Raster gegen Stanzung (Perrys Scans) | 400 (Ampico −0,8 %, Licensee −0,2 %) | hoch, [eigene Rechnung] auf [wörtlich] |
| 4 Uni-Record-Vorschub | widerspricht (Perrys 408 passt zu 300) | einzelner Forenbeitrag, Herkunft der Zahl unbekannt |

**Antwort:** 400 Ticks je Zoll; fest innerhalb ≈ 1 %, getragen von Prüfweg 3 und gestützt durch 1 und 2. Die Werte aus
Bericht 46 in „Lesart 400“ gelten:

| Rolle | Rollentempo | Viertel je Minute | Spanne | Rechnung | Marke |
|---|---|---|---|---|---|
| *Maple Leaf Rag*, Uni-Record 202705 (Juni 1916, BluesTone-Nachpressung) | 55 | **≈ 122** (A→A 64 Takte: 122,3) | 120,5–126,0 je Strain | Bericht 46, Tabelle 1.4 | [eigene Rechnung] |
| *The Entertainer*, QRS 30358 | 70 | **≈ 106** (105,6) | 105,3–105,8 | Bericht 46, Tabelle 3.1 | [eigene Rechnung] |

Die Unsicherheit aus der Konvention (≤ 1 %) ist kleiner als die Streuung zwischen den Strains. Nicht berührt sind die
Vorbehalte aus Bericht 46: das Rollentempo 55 stammt von der Nachpressung; ob der Karton von 1916 dasselbe Tempo
trug, ist nicht belegt; und das Rollentempo ist die Absicht des Herstellers, nicht das Tempo, mit dem ein Spieler
die Rolle tatsächlich lief.

---

## 7. Nicht geliefert, und was die LumiViz-Sitzung selbst prüfen muss

1. **Kein Paar mit demselben Papier** in beiden Archiven: SUPRA (GitHub) hat nur rote Welte-Rollen; die 88er-,
   Licensee- und Duo-Art-Rollen des Pianolatron-Katalogs stehen nicht in den Webarchiv-Listen von pianola.co.nz oder
   trachtman.org. Ein unmittelbares Maß „Ticks je Zoll aus Pixelzeilen“ fehlt deshalb.
2. Perrys Wandler ist nicht belegt (Prüfweg 2 gilt wörtlich nur für Trachtman).
3. Uni-Record-Vorschub (Prüfweg 4): keine zweite Quelle; Widerspruch zu Perrys 408 offen.
4. Peer-Gynt-Raster (9,42 Ticks) passt zu keiner belegten Stanzung; nicht weiter untersucht.
5. *School of Ragtime*: nicht gelesen. Ladeliste unten.
6. Zum Nachprüfen genügt: `python vergleich2.py` auf die Paare (Abschnitt 1.2) und `python raster2.py` auf
   `OperaWaltz_Ampico-62391_pianola.co.nz.mid` und `Butterfly_Welte-C1275_pianola.co.nz.mid` — Laufzeit je unter
   einer Minute.

## 8. Dateien

**PDFs gelesen:** keine.

**Rollenscans und MIDI** (`abrufe/`):

| Datei | Quelle (URL) | Inhalt / Lizenz |
|---|---|---|
| `Butterfly_Welte-C1275_pianola.co.nz.mid` | web.archive.org/web/20120805134157id_/http://www.pianola.co.nz/rollscans/midi/Butterfly(1886)_Welte-MignonReproducingRecord-C1275_TheComposer(EdwardGrieg).mid | Perry; „May NOT be EDITED or used for commercial purposes.“ |
| `PeerGyntSuite2_Welte-D1480_pianola.co.nz.mid` | web.archive.org/web/2012id_/http://www.pianola.co.nz/rollscans/midi/PeerGyntSuite2(1876)_WelteMignon-D1480_OlgaSamaroff.mid | Perry; dto. |
| `OperaWaltz_Ampico-62391_pianola.co.nz.mid` | web.archive.org/web/2012id_/http://www.pianola.co.nz/rollscans/midi/OperaWaltz(c1923)_AmpicoFavoriteFiftyRecording-62391_TheComposer(McNairIlgenfritz).mid | Perry; dto. |
| `Butterfly_Welte-1275_SUPRA_jw822wm2644_raw.mid`, `…_exp.mid` | raw.githubusercontent.com/pianoroll/SUPRA/master/welte-red/midi-raw/jw822wm2644_raw.mid (bzw. midi-exp/…_exp.mid) | SUPRA, CC BY-NC-SA 4.0 (laut Index) |
| `PeerGynt_Welte-1480_SUPRA_vz717bq6543_raw.mid`, `PeerGynt_Welte-1480_SUPRA_bf644yy6536_raw.mid` | dto., welte-red/midi-raw/ | SUPRA; mit bf644yy6536 fand `vergleich.py` nur 119 Treffer (k = 1,032, nicht verwertet; mit `vergleich2.py` nicht wiederholt) — Abschnitt 1 nutzt vz717bq6543 |
| `SUPRA_bb988jx6754_raw.mid`, `SUPRA_jx095ty1753_raw.mid`, `SUPRA_jy277ht0636_raw.mid` | dto. | nur zur Kontrolle der Division (591/570/570) |

Aus Lauf 46 wiederverwendet: `Joplin_1916_AeolianUSA-202705_MapleLeafRag_pianola.co.nz.mid`,
`MapleLeafRag_UniRecord-202705_pianola.co.nz_2007.mid`, `TheEntertainer_QRSArranged-30358_pianola.co.nz.mid`,
`QRS-9725_MapleLeafRag_trachtman.mid`, `mmd_2007.08.14.05.html`, `stanford_supra_midi_spec.html`.

**Seiten und Dokumente** (`abrufe/`): `trachtman_scanningbackground.htm`, `trachtman_mysoftware.htm`,
`trachtman_myscanner.htm`, `trachtman_CIS_File_Format.doc`, `trachtman_RecoveringPunchMatrixSpacing.doc` (alle über
web.archive.org/web/2010id_/http://www.trachtman.org:80/rollscans/…), `midimusic_rollscan.html`
(midimusic.github.io/tech/rollscan.html), `mmd_1997.02.09.24.html`, `mmd_1996.12.04.14.html`, `supra_index.aton.txt`,
`supra_github_tree.json`, `pianolatron_catalog.json`, `pianolatron_app_tree.json`, `pianolatron_data_tree.json`,
`cdx_pianola_midi.txt`, `cdx_trachtman.txt`, `imslp_school_of_ragtime.html`. Abrufzeiten und SHA-256 in `abrufe/INDEX.md`.

**Skripte** (nur lesend, außer `holen.py`, das nach `abrufe/` ablegt): `holen.py`, `tx.py`, `doctext.py`,
`abgleich.py`, `vergleich.py`, `vergleich2.py`, `raster2.py`; benutzt `midi_info.py` aus Lauf 46.

**Ladeliste** (nicht geladen): Joplin, *School of Ragtime* (1908), IMSLP05494, Seite
https://imslp.org/wiki/School_of_Ragtime_(Joplin,_Scott), gemeinfrei — Vorschlag `Joplin_1908_School_of_Ragtime.pdf`,
Größe unbekannt, für den Wortlaut zu Tempo mit Seite (der Abruf scheitert an der Bestätigungsseite; im Browser von
Hand laden).
