# Bericht: Belegtes Tempo für Joplins *Maple Leaf Rag* und *The Entertainer*

> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-08_46_joplin_tempo` (gestellt in LumiViz S255 nach GS9 a), 1 Segment: 2026-12-09 16:37–16:52, claude-opus-5-5, 66 Runden, success, 3.61 USD; Status `fertig`.
> **Unverändert abgelegt in S259** — nur dieser Kopf ist dazugekommen. Die sieben Rollenscans (MIDI), Forenbeiträge, Skripte und die Liste der Abrufe liegen im Ordner gleichen Namens bei der Werkbank; ein PDF hat der Lauf nicht gelesen.
>
> **Gegengelesen in S259** (Feldinhalte der MIDI-Dateien mit eigenem Skript):
> - **Uni-Record 202705, beide Scans — stimmt:** `/roll_tempo: 55`, Tempo-Ereignis 1 090 909 µs (55,0), Teilung 480, `/roll_authenticity` Recut BluesTone 137282, `/roll_date: June 1916`.
> - **QRS 30358 — stimmt:** `/roll_tempo: 70`, 857 142 µs, `/roll_authenticity: Original`, `/roll_date: ?`. **QRS 9725 / 9726 — stimmt:** `/roll_tempo: 90`, 666 667 µs.
> - **Perry, MMD 2007.08.14.05:** „408 rows per foot“ steht im abgelegten Beitrag. **Joplin, *School of Ragtime*:** „never play ragtime fast at any time“ steht im Beitrag MMD 2001.05.15.08 — Wortlaut aus zweiter Hand, das Heft selbst nicht gelesen.
> - **Nicht nachgerechnet:** die Messung der Form (`form.py`) und die Viertel je Minute; **offen bleibt der Faktor 4/3 zwischen den Lesarten 400 und 300 Ticks je Zoll** (§1.4, §5).

> **Auftrag:** `auftraege/2026-12-08_46_joplin_tempo.md`  
> **Datum:** 2026-12-09  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 13 Websuchen; 48 Dateien roh geladen (`abrufe/`, Liste in `abrufe/INDEX.md`): 7 MIDI-Rollenscans,
> rund 35 HTML-Seiten (Mechanical Music Digest, midimusic.github.io, Wikipedia/Commons, Stanford SUPRA, Sethares),
> 4 Listen aus dem Webarchiv. **Kein PDF gelesen.** Nicht erreicht: die Discord-Links von P. Barcz (MMD 2021.04.29.01,
> HTTP 404), die Seite `mmdigest.com/Sounds/benjamin1.html` (404), der Aufsatz der Library of Congress zur Geschichte
> des Ragtime (403), weitere Listen im Webarchiv (503). Keine Bücher (Berlin, Blesh, Schafer & Riedel, Rifkin,
> Lawrence) frei erreichbar; *School of Ragtime* nicht im Original gelesen.

## Kurzantwort

- **Maple Leaf Rag:** Am besten belegt ist Joplins eigene Rolle **Uni-Record 202705 (Juni 1916)**, Rollentempo
  **55** (Kopfdaten zweier unabhängiger Scans von Robert Perry, 2007 und 2010). Daraus gemessen: **≈ 122 Viertel je
  Minute** (Spanne der einzelnen Strains 120,5–126,0) — **unter der Bedingung**, dass die eRoll-MIDI-Konvention
  „MIDI-Tempo = Rollentempo“ den Papiervorschub richtig abbildet. Eine Gegenrechnung aus Perrys Angabe zum Lochraster
  (408 Reihen je Fuß) ergibt stattdessen **≈ 92 Viertel je Minute**. Wie fest: **der Rollenwert (55) ist belegt, die
  Umrechnung in Viertel je Minute ist es nicht** — sie hängt an einer Konvention, die hier nicht abschließend geprüft
  werden konnte (Abschnitt 1.4). Die Connorized-Rolle 10265: gedrucktes Tempo **nicht gefunden**.
- **The Entertainer:** Ein belegter Wert aus der Zeit: die Arrangeur-Rolle **QRS 30358** („QRS Arranged“, Chicago,
  Datum unbekannt), Rollentempo **70**, gemessen **≈ 105,6 Viertel je Minute** (alternative Lesart ≈ 79). Keine
  Aufnahme vor 1930 gefunden; die Literatur zu „Not fast“ nennt keine Zahl.

Die beiden Lesarten verhalten sich wie 4 : 3. **Was die LumiViz-Sitzung entscheiden muss, ist nicht das Tempo,
sondern welche Konvention die Scan-Dateien haben** — dafür reicht ein Scan derselben Rolle mit bekannter Auflösung
(Abschnitt 5).

---

## 1. Maple Leaf Rag

### 1.1 Rollentempo der beiden Joplin-Rollen von 1916

| Rolle | Rollentempo | Quelle | Marke |
|---|---|---|---|
| Uni-Record 202705 (Aeolian), Juni 1916, „Played by the Composer“ | **55** | Textfeld `/roll_tempo: 55` in `abrufe/Joplin_1916_AeolianUSA-202705_MapleLeafRag_pianola.co.nz.mid` (Scan R. Perry, 2010-03-30) und gleich in `abrufe/MapleLeafRag_UniRecord-202705_pianola.co.nz_2007.mid` (Scan 2007-05-12); MIDI-Tempo-Ereignis in beiden 1 090 909 µs = 55,000 | [wörtlich] (Feldinhalt) |
| dto. — Vorlage des Scans | — | `/roll_authenticity: Recut (Bluestone #137282)` bzw. `Recut - BluesTone 137282`, `/roll_copyright: 1995, Rob DeLand`: gescannt wurde die **Nachpressung** von BluesTone (Rob DeLand), nicht das Original von 1916 | [wörtlich] |
| Connorized 10265, April 1916 | **nicht gefunden** | kein Scan des Originals erreichbar (Discord-Links tot); kein Foto, keine Sammlerliste mit Tempo gefunden | — |
| QRS 9725/9726 (QRS-Neuauflage der Connorized-Rolle) | **90** | `abrufe/QRS-9725_MapleLeafRag_trachtman.mid` (Scan W. Trachtman, 2005-06-08): `/roll_number: 9726`, `/performer: Joplin, Scott`, `/roll_tempo: 90`, `/play_tempo: 90`; Dateiname nennt 9725 | [wörtlich] |

Zur QRS-Neuauflage: Laut T. Baxter (MMD 1997.11.13.07) ist „the QRS recut of the Maple Leaf Rag roll, purportedly
"played" by Joplin and originally recorded on the Connorized label, … an "adulterated" version, with extra syncope added
at some point by J. Lawrence Cook“; R. DeLand (MMD 1997.11.14.08): „The QRS roll is the JLC updated version, with
swinging rhythms. The Connorized roll is straight rhythm.“ M. Goodman (MMD 2007.08.27.02): QRS habe die
Connorized-Rolle später neu gemastert, „QRS now uses the newly-remastered, more accurate versions for both 9725 and
Q-1004“. Welche Fassung Trachtman 2005 scannte, steht nicht in der Datei. [wörtlich] — **Das Tempo 90 ist das der
QRS-Neuauflage, nicht nachweislich das des Connorized-Kartons von 1916.**

Zur Genauigkeit des Connorized-Stempels: R. Perry (MMD 2007.08.14.05) zitiert den Karton-Hinweis „Owing to the fact
that it is impossible for any two motors to run at exactly the same speed, we, on our part, can only approximate the
proper tempo for the various different motors. Try the selection at the designated tempo and should it not suit,
increase or decrease the speed …“ [wörtlich, als Zitat im Forenbeitrag]. B. Cather (MMD 2007.08.13.01): die
gestempelten Zahlen „merely indicate rate of paper travel“ [wörtlich].

### 1.2 Lochraster („Notenabstand“) der Rollen

- R. Perry (MMD 2007.08.14.05): „The Aeolian Uni-Record roll of "Maple Leaf Rag" has a punch advance of 408 rows per
  foot“; „the Joplin Connorized rolls have an extremely coarse punch advance rate of 132 rows per foot“. [wörtlich]
- Im Scan Uni-Record 202705 liegen die Abstände aufeinanderfolgender Einsätze gehäuft bei 8–9, 16–19, 24–28, 34–36,
  42/44 und 52 Ticks, also auf Vielfachen von **≈ 8,7 Ticks** (`raster.py`). [eigene Rechnung] Das wäre die
  Lochreihe. Einschränkung: Abstände von 8 Ticks sind in **allen** Scans häufig, auch im Connorized-Medley 2966, wo
  sie keine Lochreihe sein können; ein Teil des Musters kann vom Scanner stammen.
- Taktlänge im Scan (Uni-Record): 1 Takt (2/4) = 0,981 s × 440 Ticks/s = **432 Ticks** (≈ 49,6 Reihen zu 8,7 Ticks).
  Auf dem Papier: **1,08 Zoll (27,4 mm)** bei 400 Ticks/Zoll, **1,44 Zoll (36,6 mm)** bei 300 Ticks/Zoll. [eigene
  Rechnung] — dieselbe offene Konvention wie in 1.4.

### 1.3 Messung an den Scans (Verfahren)

Werkzeuge: `midi_info.py` (Kopf, Textfelder, Tempo, Noten), `form.py` (Tonart je 8-s-Fenster über die Häufigkeit
von Ges/G und Des/D; Wiederkehr je 6-s-Fenster durch Vergleich der Tonhöhenmengen auf einem 20-ms-Raster, ±40 ms
Toleranz), `tempo_mess.py` (Autokorrelation der Einsätze, Wiederkehr des Anfangs). Alle Zeiten gelten für die
Wiedergabe im Datei-Tempo. **Takte werden nicht aus der Pulsfolge geraten, sondern aus der Form abgelesen:** der
Abstand zwischen einem Strain und seiner Wiederholung sind 16 Takte zu 2/4, also 32 Viertel; Viertel je Minute
= 32 × 60 / Abstand(s).

**Form des Uni-Record-Scans** (aus `form.py`): Blöcke von ≈ 16 s — 0 s A, 16 s A (Wiederkehr +15,8/15,9 s), 32 s B,
48 s B (+15,2/15,4 s), 64 s A (Wiederkehr des Anfangs −62,82 s), 80 s C (Ges tritt auf, Des-Dur), 96 s D, 112 s D
(+15,7/15,9 s), Ende 127,2 s. Also **A A B B A C D D = 128 Takte**; C einmal. [eigene Rechnung]
Das widerspricht Perrys Satz „Joplin fails to take any of the repeats, resulting in a very short performance of just
over two minutes“ (MMD 2007.08.14.05) [wörtlich] — die Dauer (2:07) stimmt, die Form nicht. Mit „keine
Wiederholungen“ (A B A C D = 80 Takte) ergäben 127 s nur ≈ 75 Viertel/min, und dann dürfte kein Strain nach 16 s
wiederkehren; er tut es dreimal.

Kontrolle am Arrangeur-Scan Starr 148 (`abrufe/MapleLeafRag_Starr-148_pianola.co.nz.mid`): Wiederkehr 16,96 s
durchgehend, Anfang kehrt nach 67,86 s wieder (64 Takte, A A B B → A), Dauer 152,6 s = 9 × 16,96 s → **A A B B A C C D D
= 144 Takte**. Die Methode liefert dort die vollständige Form, die ein Arrangeur stanzt. [eigene Rechnung]

### 1.4 Tabelle Maple Leaf Rag

Datei-Tempo = Rollentempo in allen Zeilen außer Connorized 2966. „Lesart 400“: eRoll-MIDI-Tempo = Rollentempo
(400 Ticks/Zoll bei 480 Ticks/Viertel). „Lesart 300“: 300 Ticks/Zoll (Wert × 0,75).

| Quelle | Art | Abstand (s) / Takte | Viertel/min Lesart 400 | Lesart 300 | Rechnung | Marke |
|---|---|---|---|---|---|---|
| Joplin, Uni-Record 202705, Juni 1916 (BluesTone-Recut), Rollentempo 55 | Rollentempo + Messung | A→A′ 15,80–15,94 / 16 | 120,5–121,5 | 90,4–91,1 | 1920 / Abstand | [wörtlich] Tempo 55; [eigene Rechnung] Rest |
| dto. | Messung | B→B′ 15,24–15,40 / 16 | 124,7–126,0 | 93,5–94,5 | 1920 / Abstand | [eigene Rechnung] |
| dto. | Messung | D→D′ 15,66–15,90 / 16 | 120,8–122,6 | 90,6–92,0 | 1920 / Abstand | [eigene Rechnung] |
| dto. | Messung | A(0 s)→A(62,82 s) / 64 | **122,3** | **91,7** | 7680 / 62,82 | [eigene Rechnung] |
| Joplin (zugeschrieben), QRS 9725/9726 = Neuauflage Connorized 10265, Rollentempo 90 | Rollentempo + Messung | 14,46–14,54 / 16; 43,48 / 48 | 132,0–132,8; 132,5 | 99,0–99,6 | 1920 / Abstand; 5760 / 43,48 | [wörtlich] Tempo 90; [eigene Rechnung]; **Fassung mit Cooks Zusätzen möglich** |
| Starr 148, Arrangeur-Rolle, Datum unbekannt | Messung, Tempo **nicht markiert** (Perry setzt 80) | 16,96 / 16 | 113,2 | 84,9 | 1920 / 16,96 | [wörtlich] „80 (not marked)“; Wert **kein Beleg** |
| Connorized 2966 „A Bunch of Rags“ (1911), Medley | nicht ausgewertet | — | — | — | Tempo „80 (not indicated)“, Datei aber 70 | [wörtlich]; offen |
| Sethares, Beat-Tracking „S. Joplin Tap-Maple1916“ | Messung an einer Tonaufnahme | mittlerer Schlagabstand 0,34 s | 176 Schläge/min; als Achtel 88 Viertel/min | — | unbekannt, welche Rolle, welche Abspielgeschwindigkeit, welche Pulsebene | [wörtlich] Tabellenwert (`abrufe/sethares_allmaples.html`); Deutung [eigene Einschätzung] |

**Warum die Lesart offen ist** [eigene Rechnung]:
- Für „Lesart 400“ spricht: In allen fünf eRoll-Dateien ist das MIDI-Tempo gleich dem Feld `roll_tempo`; P. Barcz
  (MMD 2024.05.29.04): „Piano roll scans made with Warren Trachtman's methods have a MIDI tempo the same as the roll
  tempo. In Perforation Editor, after converting the scan to PunchMIDI, the roll tempo is set automatically and the
  music speed matched the MIDI.“ [wörtlich]. D. Back (midimusic.github.io/tech/speed.html): „the roll tempo which, if
  it has been correctly calculated and inserted in the midi file, is the playing tempo to which the midi file should be
  set“ [wörtlich]. Rollentempo T heißt T/10 Fuß je Minute (ebd.: „the units are (feet per minute) X 10“ [wörtlich]),
  also 1,2·T Zoll/min; bei 480 Ticks/Viertel und MIDI-Tempo T sind das 400 Ticks je Zoll.
- Für „Lesart 300“ spricht: Perrys 408 Reihen/Fuß = 34 Reihen/Zoll; das gemessene Raster von ≈ 8,7 Ticks ergibt
  34 × 8,7 ≈ 296 Ticks je Zoll, nahe den üblichen 300 dpi der Scanner (SUPRA: „most rolls are scanned at 300 DPI (or
  more precisely 300.25 DPI)“ [wörtlich], `abrufe/stanford_supra_midi_spec.html`). Dann liefe die Datei im Tempo 55
  um 4/3 zu schnell gegenüber der Rolle bei 55. Die Trachtman-Dateien nennen dagegen `/CIS_file_LPI: 360` — auch
  das ist weder 300 noch 400; wie der Wandler auf Ticks umrechnet, steht nicht in der Datei.
- Einordnung der Lesarten [eigene Einschätzung]: Lesart 400 ist die erklärte Absicht des Formats und durch zwei
  Aussagen aus der Szene gestützt; Lesart 300 stützt sich auf eine Zahl aus einem Forenbeitrag (408 Reihen/Fuß) und
  ein Raster, das zum Teil Scanner-Artefakt sein kann. Ich halte Lesart 400 für wahrscheinlicher, **belegt ist sie
  nicht**.

Weitere Hinweise zum Uni-Record-Scan:
- midimusic.github.io/tech/speed.html, Note 2: „Some piano rolls, in particular Maple Leaf Rag Uni-Record 202705 have
  been wrongly converted to midi. All the note durations are out by a factor of two. This means roll tempo and the bpm
  displayed by Cakewalk are also out by the same factor. This does not affect the music when the file is played at the
  right speed.“ [wörtlich] Welche Datei gemeint ist, steht dort nicht. Die beiden hier gelesenen Scans haben beide
  Tempo 55 und dieselbe Dauer (127,6 bzw. 128,1 s Spieldauer); eine Verdopplung **zwischen** ihnen gibt es nicht.
  Ein Faktor 2 auf die Messung ist durch die Form ausgeschlossen (16 Takte je Wiederholung, nicht 8 oder 32).
- Gleichmaß: Die Strains liegen zwischen 120,5 und 126,0 (B am schnellsten); kein Trend zum Ende hin, der auf
  fehlende Beschleunigungs-Korrektur deuten würde (Dyer, MMD 2020.03.10.02: Beschleunigung „about 0.01% per linear
  foot“ [wörtlich]; bei ≈ 12 Fuß vernachlässigbar). [eigene Rechnung]
- Der Scan stammt von der BluesTone-Nachpressung (1995). Ob BluesTone das Tempo vom Original übernahm, steht nicht in
  der Datei. [eigene Einschätzung: üblich, nicht belegt]

### 1.5 Antwort Maple Leaf Rag

**Am besten belegt ist Joplins Uni-Record-Rolle 202705 mit Rollentempo 55; gemessen ergibt das ≈ 122 Viertel je
Minute (Lesart 400; Spanne der Strains 120,5–126), bei Lesart 300 ≈ 92 — fest ist die Rollenangabe und die Form
(A A B B A C D D), nicht die Umrechnung in Viertel je Minute.** Die zweite Joplin-Rolle (Connorized 10265) ist nur als
QRS-Neuauflage mit Tempo 90 greifbar (≈ 132 bzw. ≈ 99), möglicherweise mit Cooks Zusätzen.

---

## 2. Literatur zu Joplins Tempo

| Quelle | Wortlaut / Inhalt | Wo gelesen | Marke |
|---|---|---|---|
| Joplin, *School of Ragtime* (1908) | „Play slowly until you catch the swing, and never play ragtime fast at any time.“ — „We wish to say here, that the "Joplin ragtime" is destroyed by careless or imperfect rendering, and very often good players lose the effect entirely, by playing too fast.“ | nur als Zitat bei P. Slayton, MMD 2001.05.15.08 („Exact quote, including punctuation“); **Seite unbekannt, Original nicht gelesen** | [wörtlich] im Forenbeitrag; am Original **nicht gegengeprüft** |
| dto. | „Slow march tempo“ | **nicht gefunden** (Suche: eine Websuche; nicht im Original gesucht) | — |
| Blesh, Einleitung zu *Scott Joplin: Complete Piano Works* (Lawrence, Hg., 1971), S. xxviii | „Beginning with 'Leola' Joplin began adding the warning … "Note: Do not play this piece fast. It is never right to play 'Ragtime' fast. Composer." … Joplin's concept of 'slow' was probably relative to the destructive prestos of the day.“ | nur als Zitat bei R. Rhodes, MMD 2001.05.15.10 | [wörtlich] im Forenbeitrag; Buch **nicht gelesen** |
| Berlin (*King of Ragtime*) | Uni-Record-Rolle „painfully bad“, aber wohl die treueste Spur von Joplins Spiel | Wikipedia-Artikel *Maple Leaf Rag* (Suchergebnis), Wortlaut im Buch nicht gelesen | [nur Zusammenfassung] |
| Berlin, Schafer & Riedel, Rifkin, Lawrence: Zahlen zum Tempo der Rollen oder zu „Not fast“/„Tempo di marcia“ | **nicht gefunden** | Bücher nicht frei erreichbar; Websuchen ohne Treffer mit Wortlaut | — |
| D. Back, midimusic.github.io | „Eugenia is annotated Slow March 72bpm“, „Sugar Cane and Pineapple Rag are annotated Slow March 100bpm“ | `abrufe/midimusic_speed.html` | [wörtlich] — **Herkunft der Zahlen nicht genannt** (Ausgaben? spätere Bearbeitungen?); kein Beleg für Joplins Zeit ohne Prüfung an den Erstausgaben |

---

## 3. The Entertainer

### 3.1 Tabelle

| Quelle | Art | Wert | Rechnung / Verfahren | Marke |
|---|---|---|---|---|
| QRS 30358 „QRS Arranged“, „The Entertainer — Two-step“, Arrangeur ungenannt, `/roll_city: Chicago, IL`, `/original_price: 0.65`, `/roll_date: ?`, `/roll_authenticity: Original`; Scan R. Perry 2010-09-15 (`abrufe/TheEntertainer_QRSArranged-30358_pianola.co.nz.mid`) | Rollentempo | **70** (`/roll_tempo: 70`, MIDI 857 142 µs) | — | [wörtlich] |
| dto. | Messung | **105,6** Viertel/min (Lesart 400; Strains 18,14–18,24 s → 105,3–105,8; Einleitung 4 Takte 4,56 s → 105,3); **79,2** (Lesart 300) | Form aus `form.py`: Einleitung 0–4,6 s, A A, B B, A (Wiederkehr −54,6 s), C C, Überleitung 4 Takte, D D; 4 + 9 × 16 + 4 = 152 Takte; 152 × 2 × 60 / 105,6 = 172,7 s gegen gemessene 172,5 s | [eigene Rechnung] |
| dto. | Lochraster | Abstände auf Vielfachen von ≈ 9,9 Ticks; 318 Ticks je Viertel = **32 Reihen je Viertel** (8 je Sechzehntel) — passt zu einer metrisch gestanzten Arrangeur-Rolle (Dyer, MMD 2020.03.10.02: „metrically constructed … fixed number of steps per beat“ [wörtlich]) | `raster.py` | [eigene Rechnung] |
| Frühe Tonaufnahmen des *Entertainer* vor 1930 | — | **nicht gefunden** (zwei Websuchen) | — | — |
| Ampico 40121 (Bill Flynt, © 1974), Ampico 30013 (FA Player Roll Co.) | Rollen, aber nach 1970 | außerhalb des Zeitraums | MMD 2000.04.11.04/05 | [wörtlich] |
| Joplin-Diskografie (jazzdisco.org): „December 29, 1902 … The Entertainer“ | Suchergebnis zu einer Biograph-LP; Joplin hat 1902 keine Rolle eingespielt | nicht abgerufen | [nur Zusammenfassung]; **nicht verwertbar** |
| R. Waring (MMD 2001.05.21.05): „The Entertainer, sound much more effective at a moderate pace“ | Meinung eines Spielers | — | [wörtlich]; kein Beleg |

Datum von QRS 30358: nicht belegt. QRS saß in Chicago bis zum Verkauf an Max Kortlander und dem Umzug nach New York
(1931) [eigene Einschätzung aus allgemeinem Wissen, hier nicht nachgeschlagen]; die Ortsangabe Chicago spricht für
eine Rolle **vor 1931**. Die 30000er-Nummern der QRS-Arrangeur-Rollen gehören vermutlich in die 1910er Jahre
[eigene Einschätzung, unbelegt].

### 3.2 Antwort The Entertainer

**Am besten belegt ist das Rollentempo 70 der QRS-Arrangeur-Rolle 30358 (Chicago, Datum unbekannt, wohl vor 1931),
gemessen ≈ 106 Viertel je Minute (Lesart 400) bzw. ≈ 79 (Lesart 300) — ein Wert aus einer Rolle, nicht aus Joplins
Spiel oder einer Angabe zu „Not fast“; eine Zahl zu „Not fast“ selbst wurde nicht gefunden.**

---

## 4. Maple Leaf Rag in Aufnahmen bis 1930 (Teil 4)

Nur teilweise bearbeitet, weil Teil 1 einen Wert ergab: Starr 148 (≈ 113 bei unmarkiertem, von Perry gesetztem Tempo
80) und QRS 9725 (≈ 132) stehen in Tabelle 1.4. Die Aufnahmen der U.S. Marine Band und von Vess Ossman wurden nicht
gesucht; das Medley Connorized 2966 (1911) liegt als Datei vor, ist aber nicht ausgewertet.

---

## 5. Nicht geliefert, und was die LumiViz-Sitzung selbst prüfen muss

1. **Die Konvention der eRoll-Dateien (400 oder 300 Ticks je Zoll) entscheidet über den Faktor 4/3.** Prüfweg:
   eine Rolle, die sowohl als eRoll-Scan (pianola.co.nz / Trachtman) als auch in SUPRA (Stanford, 1 Tick = 1 Pixelzeile
   bei 300,25 dpi, Tempo im Kopf) vorliegt, an derselben Stelle vergleichen; oder in einem eRoll-Scan einer
   metrischen Rolle mit bekannter Stanzung (Reihen je Zoll aus Herstellerangabe) das Raster in Ticks messen. Ich
   habe keine Rolle gefunden, die in beiden Archiven liegt (nicht gezielt gesucht).
2. Perrys Angabe 408 Reihen/Fuß (Uni-Record) ist ein Forenbeitrag; an einer Quelle zur Aeolian-Stanzung nicht
   gegengeprüft.
3. Connorized 10265: Rollentempo des Originals von 1916 nicht gefunden; QRS-Tempo 90 ist das der Neuauflage.
4. *School of Ragtime*: Wortlaut nur aus zweiter Hand, ohne Seite; „Slow march tempo“ nicht gefunden. Das gemeinfreie
   Heft (IMSLP, „School of Ragtime (Joplin, Scott)“) wäre zu laden und mit `pdf_suche.py` zu durchsuchen.
5. Literatur (Berlin 1980/1994, Blesh, Schafer & Riedel, Rifkin, Lawrence 1971): kein Wortlaut zu Tempo-Zahlen
   gelesen.
6. Bluestone-Recut statt Original: ob das Tempo 55 auf dem Original-Karton von 1916 steht, ist nicht belegt.
7. Der Widerspruch zu Perrys „no repeats“ (Abschnitt 1.3) — beim Hören der Datei in 10 Sekunden zu klären (Strain A
   beginnt bei 0 s und bei ≈ 16 s neu).

## 6. Dateien

**Gelesene PDFs:** keine.

**Rollenscans** (`abrufe/`, gemeinfreie Musik, Scans „Freely made available for NON-commercial purposes“ laut Kopf):

| Datei | URL (Webarchiv) | Inhalt |
|---|---|---|
| `Joplin_1916_AeolianUSA-202705_MapleLeafRag_pianola.co.nz.mid` | web.archive.org/web/20110926215701id_/…/MapleLeafRag(1899)_AeolianUSA-202705_TheComposer(ScottJoplin).mid | Joplin, Uni-Record 202705, Scan Perry 2010 |
| `MapleLeafRag_UniRecord-202705_pianola.co.nz_2007.mid` | web.archive.org/web/20071021175154id_/…/MapleLeafRag(1899)_UniRecord-202705_ComposerScottJoplin.mid | dieselbe Rolle, Scan 2007 |
| `QRS-9725_MapleLeafRag_trachtman.mid` | web.archive.org/web/20060421101613id_/http://www.trachtman.org:80/rollscans/midifiles/QRS-9725_MapleLeafRag(1899)_eRollMIDI.mid | QRS 9725/9726 „Joplin“ |
| `QRS-7308_MapleLeafRag_trachtman.mid` | …/QRS-7308_MapleLefRag(1899)_eRollMIDIWexp.mid | J. Lawrence Cook, Tempo 70, Datum der Rolle unbekannt — nicht ausgewertet |
| `MapleLeafRag_Starr-148_pianola.co.nz.mid` | web.archive.org/web/20071021175001id_/…/MapleLeafRag(1899)_Starr-148.mid | Starr 148 |
| `BunchOfRags_Connorized-2966_1911_pianola.co.nz.mid` | web.archive.org/web/20090804070038id_/…/ABunchOfRagsMedley-…(1911)_Connorized-2966.mid | Medley 1911, nicht ausgewertet |
| `TheEntertainer_QRSArranged-30358_pianola.co.nz.mid` | web.archive.org/web/20120812215002id_/…/TheEntertainer(1902)_QRSArranged-30358_(UncreditedArranger).mid | QRS 30358 |

Gefunden über die Commons-Seite der Datei „Maple Leaf Rag - played by Scott Joplin 1916 sample.ogg“
(`abrufe/commons_mlr_1916.html`), die als Vorlage `http://www.pianola.co.nz/rollscans/midi/MapleLeafRag(1899)_AeolianUSA-202705_TheComposer(ScottJoplin).mid`
nennt — **die Commons-Aufnahme ist also eine Wiedergabe genau dieses Scans** (Dauer 2:11), keine unabhängige Messung.

**Webseiten:** alle MMD-Beiträge als `abrufe/mmd_<Nummer>.html`; dazu `midimusic_speed.html`,
`midimusic_joplin_rolls.html`, `midimusic_rolls_discussion.html`, `stanford_supra_midi_spec.html`,
`sethares_allmaples.html`, `wp_maple_leaf_rag.html`, `wp_the_entertainer.html`, `commons_mlr_1916.html`,
`pianola_batch_2007/2010/2011.htm`, Webarchiv-Listen `wayback_*.txt`. Abrufzeiten und SHA-256 in `abrufe/INDEX.md`.

**Skripte** (nur lesend): `holen.py` (Abruf mit Ablage und INDEX-Zeile), `pre.py` (Beitragstext aus MMD-Seiten),
`midi_info.py`, `tempo_mess.py`, `form.py`, `raster.py`.

**Ladeliste** (nicht geladen): Joplin, *School of Ragtime* (1908), IMSLP-Seite „School_of_Ragtime_(Joplin,_Scott)“,
gemeinfrei — Vorschlag `Joplin_1908_School_of_Ragtime.pdf`, Größe unbekannt, für den Wortlaut zu Tempo mit Seite.
