# Bericht: Tempo und Agogik für Chopins Ballade Nr. 1 Op. 23 und das Nocturne cis-Moll op. posth.

> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-13_54_chopin_ballade_nocturne_tempo` (gestellt in LumiViz S268 nach BA4 a), 1 Segment: 2026-12-21 12:17–12:37, claude-opus-5-5, 135 Runden, success, 7.16 USD (ein erster Start um 11:46 scheiterte am API-Schlüssel, 0 USD); Status `fertig`.
> **Unverändert abgelegt in S300** — nur dieser Kopf ist dazugekommen. Drucke, Aufnahmen (MP3), Seitenbilder, Messskripte und Schlagzeiten liegen im Ordner gleichen Namens bei der Werkbank.
> **Noch nicht gegengelesen** (S300): vor einer Vorlage der Tempi sind Messung und Seitenbilder stichprobenweise zu prüfen, dazu die Fassung des Nocturnes ab Takt 33.

> **Auftrag:** `auftraege/2026-12-13_54_chopin_ballade_nocturne_tempo.md`  
> **Datum:** 2026-12-21  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 9 Suchabfragen an die Such-API von archive.org (Antworten unter `abrufe/suche/`), 3 Websuchen, 1
> Abruf bei der Jagiellonen-Bibliothek (jbc.bj.uj.edu.pl: **Zeitüberschreitung**, nicht erreicht); 21 Metadaten-Abrufe
> bei archive.org (`abrufe/ia_meta/`); 4 Notenausgaben (PDF) und 9 Tonaufnahmen roh geladen (`abrufe/INDEX.md` mit
> SHA-256).  
> **Nicht erreicht:** IMSLP (nicht versucht; Bot-Prüfung laut Auftrag), Polona/JBC (Zeitüberschreitung), die
> Chopin Online Variorum Edition (nicht versucht). Keine Seite hinter Anmeldung oder Bezahlschranke angefasst.

Der Auftrag ist klar. **Eine Einschränkung gilt für das Nocturne:** Alle drei gefundenen Aufnahmen folgen ab T. 33
einer Fassung, deren Mittelteil und Schluss vom Notentext Benicke 1875 abweichen. Gemessen ist deshalb nur T. 1–32
(Abschnitt „Nocturne“).

## Antwort je Stück in einem Satz

- **Ballade Op. 23:** Eine gedruckte Metronomzahl wurde **nicht gefunden**: Wessel (London), Scholtz (Peters) und
  Joseffy (Schirmer 1916) haben keine; Mikuli und Klindworth sind nicht gelesen. Am besten belegt ist das Grundtempo
  des *Moderato* T. 8–30 durch zwei Aufnahmen, die fast gleich liegen:
  - **Cortot 1933: 122,0 ♩/min, Moiseiwitsch 1939: 123,6 ♩/min**, also ♩. ≈ 41 [eigene Rechnung aus Messung].
  - Hambourg (HMV, ohne Datum) liegt mit 182 ♩/min weit darüber.
  - *Presto con fuoco* T. 208–251: 249,5 / 258,6 / 262,0 ♩/min, also 𝅗𝅥 ≈ 125–131. Das ist fest; die drei Aufnahmen
    liegen innerhalb von 5 %.
  - *Largo* T. 1–7: 52 ♩/min bei Cortot und Moiseiwitsch, 79 bei Hambourg.
- **Nocturne cis-Moll:** Eine gedruckte Metronomzahl wurde **nicht gefunden**. Der Peters-Band (Platte 9462) enthält
  das Stück nicht; andere Ausgaben sind nicht gelesen. Gemessen ist das *Lento* T. 5–31 an drei Aufnahmen:
  - **Jonas 1946: 63,4 ♩/min**, Dumont 2018: 65,9, Munteanu 2016: 57,3, also eine Spanne von **57–66 ♩/min**
    [eigene Rechnung aus Messung].
  - Die frühe Aufnahme (Jonas) ist nur mittelfest: Nur 59 der 120 Zählzeiten T. 1–32 sind „sicher“.
  - Für Mittelteil, Adagio und Schluss (T. 33–64) ist **nichts bestimmt**.

## 1. Metronomzahlen in Ausgaben

| Ausgabe | Verlag, Ort, Jahr, Platte | Fundort / Datei | Seite | Gedruckt |
|---|---|---|---|---|
| Ballade, englische Erstausgabe-Linie: „La Favorite“, Ballade … Op. 23 | Wessel & C°, London; Band mit Katalogdatum 1853 (Feld `date`); Platte am Seitenfuß „W & C° N° 1644“ (Bild unscharf) | Royal Academy of Music, archive.org `gb-lam-121062-1001` (CC BY-NC-ND 4.0); `abrufe/RAM_121062_1853_Nocturnes_Ballades_text.pdf` | PDF-S. 202 (gedruckt 2) | „Largo.“, „Moderato.“ — **keine Zahl** [wörtlich, Seitenbild 110 dpi] |
| Ballade, Scholtz | C. F. Peters, Leipzig, [187-?] (Feld `date`), Edition Peters, Platte 9056 (Seitenfuß) | BYU, `balladenundimpro00chop`; `abrufe/Scholtz_Peters_187x_Balladen_Impromptus.pdf` | PDF-S. 7 (gedr. 3), 17 (13), 18 (14) | „Largo.“, „Moderato.“, „Meno mosso.“, „Presto con fuoco.“ — **keine Zahl** [wörtlich, Seitenbilder 70/50 dpi] |
| Ballade, Joseffy | G. Schirmer, New York, © 1916, Platte 25646 | NYPL, `balladesforpiano00chop`; `abrufe/Schirmer_1916_Ballades_NYPL.pdf` | PDF-S. 13 (gedr. 3), 24 (14) | „Largo“, „Moderato“, „Meno mosso“, „Presto con fuoco“ — **keine Zahl** [wörtlich, Seitenbilder 110/50 dpi] |
| Nocturnes, Scholtz (neuere Peters-Auflage) | C. F. Peters, Leipzig, [19--?], Platte 9462 | UMass, `frchopinssmtli00chop`; `abrufe/Scholtz_Peters_19xx_Walzer_Mazurkas_Polonaisen_Nocturnes.pdf` | PDF-S. 12 (Inhalt) | Nocturnes 1–19 (bis Op. 72 Nr. 1), **das cis-Moll-Nocturne op. posth. fehlt** [wörtlich, Inhaltsverzeichnis] |
| Ballade, deutsche Erstausgabe B&H 1836 und Gesamtausgabe B&H 1878 | — | laut Auftrag | — | keine Zahl (Angabe des Auftrags, nicht neu geprüft) |
| Nocturne, Benicke 1875 | — | `cmake/quellen/ganze-stuecke/Chopin_1875_Nocturne_cis-moll_B49_Benicke_IMSLP1005676.pdf` | PDF-S. 2–3 | „poco più mosso.“, „Adagio.“, „a tempo“, „rallent.“ — keine Zahl auf diesen Seiten [wörtlich, Seitenbild 75 dpi] |

- Bei 50–70 dpi kann eine kleine Zahl übersehen sein. Gelesen sind bei Scholtz und Joseffy die Seiten mit
  Largo/Moderato, Meno mosso und Presto. Die Seiten dazwischen (*ritenuto*, *agitato* …) sind **nicht** gelesen.
- **Nicht gelesen** (Ladeliste unten): Mikuli (Kistner 1879/80), Klindworth (Bote & Bock um 1880), Schlesinger 1836
  sowie jede Ausgabe des Nocturnes außer Benicke.
  - Laut Suchzusammenfassung liegt bei IMSLP ein Scan der Kistner-Ausgabe (Mikuli, *Chopins Pianoforte-Werke*
    Bd. 4 Nr. 1, gescannt von PL-Kj) und einer Klindworth-Ausgabe (Bote & Bock, Bd. 1, S. 2–11, „n.d. [1880]“)
    [nur Zusammenfassung].
  - Der Weg über die Jagiellonen-Bibliothek lief in eine Zeitüberschreitung.
- Henle (Kritischer Bericht HN 867) soll vermerken, dass dem Autographfragment das Wort „Moderato“ bei T. 8 fehlt
  [nur Zusammenfassung, PDF nicht gelesen].

## 2. Aufnahmen

| Stück | Spieler | Jahr | Label / Nr. | Matrize (Feld) | Fundort | Datei (`abrufe/`) | Dauer | Überspielung, Stimmung |
|---|---|---|---|---|---|---|---|---|
| Ballade | Alfred Cortot | 1933 (Feld `date`) | His Master's Voice | Seite 1: `urn:matrix_no:32-3874`, Seite 2: `32-3875` | archive.org `78_ballade-no-1-in-g-minor-g-moll-op-23_alfred-cortot-chopin_gbia7002997a` / `…b` (Great 78, „Digitized at 78 revolutions per minute“) | `Cortot_HMV_1933_32-3874_Ballade1_T1.mp3`, `…32-3875_Ballade1_T2.mp3` | 265,9 + 260,5 s | 78 U/min; 0 Cent (Seite 1) |
| Ballade | Benno Moiseiwitsch | 1939-06 (Feld) | His Master's Voice | `2EA6725` / `2EA6726` | `78_ballade-no-1-part-1_benno-moiseiwitsch-chopin_gbia7003812a` / `…part-2…b` | `Moiseiwitsch_HMV_1939_2EA6725_Ballade1_T1.mp3`, `…2EA6726_Ballade1_T2.mp3` | 230,5 + 267,7 s | 78 U/min; +20 Cent |
| Ballade | Mark Hambourg | **kein Datum im Eintrag** | His Master's Voice | `05942` / `05943` (im Feld als Matrize; die Form entspricht eher einer Katalognummer [eigene Einschätzung]) | `78_ballade-no-1-in-g-minor-op-23-first-record_mark-hambourg-chopin_gbia7040575a` / `…second-record…b` | `Hambourg_HMV_05942_Ballade1_T1.mp3`, `…05943_Ballade1_T2.mp3` | 234,9 + 194,2 s | 78 U/min; +10 bis +20 Cent; **gekürzt** (7:09 gegen 8:40–8:46) |
| Nocturne | Maryla Jonas | 1946 (Feld) | Columbia album MM 626, Seite 4 („Nocturne No. 20 in C-sharp minor“) | nicht genannt | archive.org `chopin_Jonas` (hifidelity; Entzerrung und Entrauschen laut Beschreibung) | `Jonas_Columbia_MM626_1946_Nocturne_cis_posth.mp3` | 243,8 s | +10 Cent |
| Nocturne | François Dumont | 2018 (Feld `date` des Albums) | OnClassical, Jamendo-Album 175039, **CC BY-NC-SA 3.0** | — | `jamendo-175039`, Spur 06 | `Dumont_OnClassical_2018_Nocturne_cis_posth.mp3` | 242,4 s | +10 Cent |
| Nocturne | Miguel Ángel Munteanu | 2016 (Feld) | Jamendo-Album 264028, **CC BY-ND 3.0** | — | `jamendo-264028` | `Munteanu_Jamendo_2016_Nocturne_cis_posth.mp3` | 277,8 s | 0 Cent |

- Die Angaben stehen so in `abrufe/ia_meta/*.json` [wörtlich, Feldinhalt]. Die Stimmung ist eigene Rechnung
  (`diag54.py`).
- Bei den Ballade-Seiten 2 ist die Stimmung mehrdeutig: ±200 Cent sind fast gleich gut. Angenommen ist dieselbe
  Geschwindigkeit wie bei Seite 1. Bei ±20 Cent liegt der Tempofehler unter 1,2 %; **die Tempi sind nicht
  korrigiert**.
- Zum Rechtsstand: Die Great-78-Überspielungen sind ohne Lizenzfeld. Die Aufnahmen 1933, 1939 und 1946 sind nach dem
  Schutzrecht der EU (50 Jahre, vor 2013 abgelaufen) gemeinfrei, in den USA nicht [eigene Einschätzung, nicht
  rechtlich geprüft].
- **Gesucht, nicht gefunden:**
  - Koczalski: 11 Treffer bei archive.org, keine Ballade, kein Nocturne.
  - Pachmann: ein LP-Eintrag ohne diese Stücke; 78er Nocturne H-Dur.
  - Rosenthal: Sammeleintrag 1935, nicht geöffnet.
  - Ballade Paderewski: Duo-Art-Rolle auf Everest-LP, keine Lizenz; nicht geladen.
  - Ballade Schiøler (Dänemark), zwei Einträge: nicht geladen.
  - Frühe Aufnahmen des Nocturnes vor 1946: keine gefunden (Suchen `noct78`, `noct78b`, `musopen`; eine Websuche
    ohne Treffer zu Koczalski/Pachmann/Rosenthal).

## 3. Verfahren (Skripte im Ordner, reines Python, Dekodierung mit ffmpeg)

1. **Messung:** `schlaege54.py` ist das Verfahren von Lauf 53 (`schlaege.py`). Es liest die Notendaten von LumiViz
   (`asset/loop/ballade_op23.py`, `nocturne_cis_moll.py`), ohne `.pyc` zu schreiben, und rechnet in denselben Takten.
   - Spektrum: 8 kHz, Fenster 128 ms, Schritt 10 ms.
   - Ausrichtung: DTW über Halbtöne mit Oktavlage und einen Einsatz-Term.
   - Feinlage je Zählzeit: Anstieg an den Teiltönen; „sicher“ bei z > 5, sonst Breitband-Einsatz oder „geschätzt“.
2. **Neu gegenüber Lauf 53:**
   - Bei Plattenseiten ist der Notenbereich frei: Seite 1 hat ein offenes Ende in den Noten, Seite 2 einen offenen
     Anfang.
   - Die Seitengrenze ergibt sich aus dem Lauf. Takte, die die DTW am Seitenende auf wenige Zehntelsekunden
     zusammendrückt, sind verworfen: Ausgewertet ist Cortot T. 1–107 / 107–264, Moiseiwitsch T. 1–95 / 93–264,
     Hambourg T. 1–124 / 132–264.
   - Die Optionen `--frei_audio` und `--frei_audio_ende` (Noten dürfen später beginnen oder früher enden als die
     Aufnahme) wurden am Nocturne versucht und **verworfen** (Abschnitt 5).
3. **Auswertung (`auswertung54.py`, Ausgabe `auswertung_ausgabe.txt`):**
   - Tempo = Viertel zwischen zwei Taktanfängen / Zeitdifferenz × 60.
   - Fehlt auf Zählzeit 1 ein Anschlag (Ballade T. 4, 6, 8, 251, 255), ist der Taktanfang linear zwischen den nächsten
     gemessenen Zählzeiten (± 6 Viertel) interpoliert.
   - Viertel je Takt: Ballade 4 (T. 1–7, 208–264) bzw. 6 (T. 8–207); Nocturne 4, T. 33–43 3.
4. **Prüfung von Hand:** Nur an den Schlüssen (`schluss_ballade.py`, `schluss_einsaetze.py` über `einsaetze54.py`).
   Die Tonhöhen dort sind wenig brauchbar: Viele Spitzen liegen ±40 Cent neben einem Halbton. Spektrogramme wurden
   nicht angesehen.

**Abweichungen vom Verfahren von Lauf 53:**

- Es gibt keine Korrekturdateien von Hand und keine Endfassung je Zählzeit (`endfassung.py` nicht übernommen). Die
  TSV sind die automatische Fassung.
- Keine Eichung des Einsatzversatzes (in Lauf 53 rund +20 ms).

**Genauigkeit [eigene Einschätzung]:** Mittel über Abschnitte von mehreren Takten sind belastbar. **Einzelne
Takttempi sind Anhaltswerte**: Die DTW verschiebt einzelne Taktanfänge um bis zu etwa 1 s, auch bei Zählzeiten mit der
Marke „sicher“. Beispiel: Dumont T. 6, alle vier Zählzeiten in 0,6 s. Werte über etwa 1,6× oder unter 0,6× der
Nachbartakte sind meist solche Fehler. Das verlangte ±30 ms gilt **nicht** für die automatischen Zeiten.

## 4. Ballade Op. 23

### Grundtempo je Abschnitt (♩/min, Zeiten der Datei, unkorrigiert)

Alle Werte sind [eigene Rechnung aus Messung]; Art = Messung, Bezug = Viertel.

| Abschnitt (Takte) | Cortot 1933 | Moiseiwitsch 1939 | Hambourg o. J. |
|---|---|---|---|
| *Largo* 1–7 | 52,3 | 51,9 | 78,9 |
| *Moderato* 8–30 | **122,0** (♩. 40,7) | **123,6** (♩. 41,2) | 182,4 (♩. 60,8) |
| 31–39 (*ritenuto* …) | 126,2 | 115,9 | 175,5 |
| *agitato* 40–44 | 239,4 | 261,6 | 293,2 |
| *sempre più mosso* 45–62 | 300,3 | 291,2 | 328,1 |
| *calando* / *ritenuto* 63–67 | 162,5 | 130,7 | 150,9 |
| *meno mosso* 68–91 (Seitenthema) | 148,0 | 194,0 | 188,2 |
| 94–125 (*a tempo*) | 94–106: 143,4; 107–124: 208,5 (über die Seitengrenze) | 186,5 | 94–123: 223,1 |
| *sempre più animato* 126–135 | 360,0 (T. 125–127 unsicher) | 422,5 (unsicher) | — (Seitenwechsel, 125–131 fehlen) |
| *più vivo* / *scherzando* 136–165 | 306,3 | 319,5 | 303,7 |
| 166–190 | 169,5 | 223,7 | 252,0 |
| *riten.* / *rallent.* 191–193 | 126,9 | 103,3 | 220,9 (unsicher) |
| *meno mosso* 194–205 (Wiederkehr) | 137,7 | 153,3 | 175,3 |
| *appassionato* / *poco ritenuto* 206–207 | 107,6 | 110,1 | 133,8 |
| ***Presto con fuoco* 208–251** | **249,5** (𝅗𝅥 124,8) | **258,6** (𝅗𝅥 129,3) | **262,0** (𝅗𝅥 131,0) |
| 252–258 (*ritenuto* / *accelerando*) | 72,0 | 79,7 | 92,2 |
| 259–261 (*accelerando*) | 246,6 | 254,4 | 220,2 |

- Werte von 94–106/107–124 bei Cortot und die Zeilen 252–258 und 259–261 sind aus den Taktanfängen in
  `auswertung_ausgabe.txt` gerechnet [eigene Rechnung].
- In T. 240–243 legt die DTW in allen drei Aufnahmen die Sextolenläufe auf 0,3–0,4 s je Takt, danach folgt ein Sprung
  von etwa 3 s. Das ist ein Fehler der Zuordnung. Das Mittel 208–251 berührt er nicht, die Takttempi dort schon.

### Tempo je Takt an den Stellen (♩/min, Taktanfang → nächster Taktanfang; Anhaltswerte)

| Stelle | Cortot | Moiseiwitsch | Hambourg |
|---|---|---|---|
| T. 5–9 (Largo → Moderato) | 5:47 6:48 7:83 8:72 9:145 | 5:48 6:56 7:119 8:131 9:129 | 5:68 6:76 7:190 8:153 9:176 |
| T. 29–32 (*ritenuto* 31) | 29:108 30:165 31:108 32:102 | 29:102 30:123 31:110 32:92 | 29:164 30:217 31:103 32:144 |
| T. 38–46 (*agitato* 40, *sempre più mosso* 45) | 38:217 39:237 40:194 41:242 42:205 43:316 44:283 45:308 46:303 | 38:151 39:206 40:209 41:237 42:216 43:350 44:383 45:237 46:288 | 38:273 39:305 40:242 41:295 42:300 43:277 44:387 45:424 46:456 |
| T. 61–68 (*calando* 63, *ritenuto* 66, *meno mosso* 67/68) | 61:279 62:242 63:237 64:188 65:174 66:159 67:109 68:114 | 61:261 62:202 63:159 64:209 65:172 66:160 67:66 68:137 | 61:222 62:336 63:196 64:132 65:346 66:321 67:69 68:141 |
| T. 90–95 (*rallent.* 92, *a tempo* 94) | 90:114 91:123 92:149 93:106 94:85 95:126 | 90:187 91:185 92:134 93:60 94:125 95:148 | 90:153 91:157 92:150 93:90 94:145 95:196 |
| T. 189–195 (*riten.* 191, *rallent.* 192, *meno mosso* 194) | 189:111 190:159 191:167 192:185 193:82 194:75 195:147 | 189:208 190:197 191:171 192:134 193:63 194:120 195:145 | 189:238 190:269 191:554 192:507 193:102 194:135 195:184 |
| T. 204–209 (*appassionato* 206, *poco rit.* 207, *Presto* 208) | 204:228 205:95 206:177 207:77 208:209 209:358 | 204:194 205:149 206:134 207:93 208:158 209:320 | 204:271 205:171 206:277 207:88 208:273 209:286 |

Takte mit nur einem Wert über 2× der Nachbarn sind Zuordnungsfehler (etwa Hambourg 191/192, Moiseiwitsch 254: 800).

**Gemeinsam in allen drei Aufnahmen** [eigene Rechnung]:

- T. 67 (Ende des *ritenuto*, *meno mosso* ab Schritt 20) ist der langsamste Takt der Stelle: 66–109 ♩/min, also
  40–60 % des Tempos davor.
- T. 93 (*rallent.*) sinkt auf 60–106.
- T. 193 sinkt auf 63–102.
- T. 207 (*poco ritenuto*) sinkt auf 77–93, unmittelbar vor dem *Presto*.

### Schluss T. 262–264, Fermate

Die DTW legt T. 264 auf das Ende der Datei; diese Zeiten taugen nicht. Die stärksten Einsätze vor dem Ausklang
(`schluss_ballade.py`) zeigt die Tabelle:

| Aufnahme | starke Einsätze (s, z-Wert) | Klang bis (Ende der Datei) | Dauer nach dem letzten starken Einsatz |
|---|---|---|---|
| Cortot | 251,68 (22,7), 253,48 (37,4); schwach 255,29 (7,8) | 260,29 | 6,8 s (geschätzt) |
| Moiseiwitsch | 258,69 (19,9), 260,92 (22,7); 263,38 (11,2) | 267,63 | 6,7 s ab 260,92 (geschätzt) |
| Hambourg | 181,60 (19,3), 183,50 (15,4); 190,73 (11,3) | 192,72 | — (nicht zuzuordnen) |

Die beiden starken Einsätze im Abstand von 1,8–2,2 s passen zu den Schlägen T. 262 und 263 (Oktave G, dann der
Akkord). Ob T. 264 (G-Oktaven mit Fermate) ein eigener erkennbarer Einsatz ist, ist **nicht bestimmt**. Die Tonhöhen
der Einsätze sind zu unscharf, um das zu entscheiden.

**Schlagzeiten je Stelle:** in `stellen_ball_cortot.md`, `stellen_ball_moiseiwitsch.md`, `stellen_ball_hambourg.md`
(Takt, Zählzeit, Sekunde, Seite, Sicherheit). Alle Zählzeiten stehen in `schlaege_ball_<spieler>_T1*.tsv` / `_T2*.tsv`.
Gültig sind die Taktbereiche aus Abschnitt 3, Punkt 2. Für Moiseiwitsch gelten die Dateien `…_T1b` / `…_T2b`, für
Hambourg Seite 2 `…_T2b`.

## 5. Nocturne cis-Moll

### Warum nur T. 1–32

- In allen drei Aufnahmen legt die DTW T. 33–43 (3/4) auf etwa 10–15 s und T. 46–58 auf wenige Sekunden. Danach dehnt
  sie einen Takt auf 20–50 s.
- Ein Lauf nur über T. 32–64 (Dumont, `schlaege_ncis_dumont_2018_ab32.tsv`) und Läufe mit freiem Anfang in der
  Aufnahme (`…_C.tsv`) zeigen dasselbe.
- Die Einsatzlisten zeigen: Der Satz der Aufnahmen ist in diesem Bereich dicht (bei Dumont ab etwa 121 s Einsätze im
  Abstand von 0,1–0,5 s). Am Schluss hat Munteanu von 253 bis 266 s eine melodische Linie mit Einsätzen alle 0,5 s.
- Benicke hat in T. 33–43 halbe und punktierte Noten über Achteltriolen (Seitenbild S. 10) und in T. 60–62 ganze Noten
  (S. 11).
- **Folgerung [eigene Einschätzung, nicht am Notentext der gespielten Fassung geprüft]:** Die Spieler spielen ab T. 33
  eine andere Fassung. T. 1–32 passt (Kosten der DTW unauffällig, Dumont 115 und Munteanu 116 von 120 Zählzeiten
  „sicher“, Jonas 59).
- Die Läufe mit freiem Ende (`…_A.tsv`) brachen bei Jonas und Dumont nach wenigen Sekunden ab. Sie sind verworfen;
  es gelten die Gesamtläufe `schlaege_ncis_<spieler>.tsv`, ausgewertet bis T. 32.

### Grundtempo je Abschnitt (♩/min, Zeiten der Datei)

Alle Werte sind [eigene Rechnung aus Messung]; Art = Messung, Bezug = Viertel (4/4).

| Abschnitt (Takte) | Jonas 1946 | Dumont 2018 | Munteanu 2016 |
|---|---|---|---|
| Einleitung 1–4 | 58,5 | 51,0 | 32,6 |
| *Lento* 5–15 | 67,1 | 60,2 | 57,2 |
| T. 16 (Fermate über A4) | 87,9 (Takt kürzer als die Nachbarn?) | 75,0 | 57,3 |
| 17–20 | 69,8 | 60,9 | 55,1 |
| *poco più mosso* 21–31 | 57,0 | 74,4 | 58,2 |
| **5–31 gesamt** | **63,4** | **65,9** | **57,3** |
| T. 32 (Fermate), 33–64 | nicht bestimmt | nicht bestimmt | nicht bestimmt |

**Takttempi an den Stellen** (Anhaltswerte):

| Stelle | Jonas | Dumont | Munteanu |
|---|---|---|---|
| T. 1–6 | 1:57 2:61 3:75 4:47 5:40 6:107 | 1:62 2:53 3:52 4:41 5:46 6:81 | 1:39 2:28 3:43 4:26 5:46 6:65 |
| T. 14–17 | 14:86 15:109 16:88 17:81 | 14:84 15:59 16:75 17:81 | 14:77 15:62 16:57 17:59 |
| T. 19–22 | 19:70 20:55 21:58 22:49 | 19:57 20:56 21:75 22:75 | 19:52 20:58 21:60 22:62 |
| T. 30–31 | 30:54 31:55 | 30:74 31:71 | 30:45 31:55 |

- Die Fermate in T. 16 ist in keiner Aufnahme als Dehnung des Takts zu sehen: T. 16 ist nicht langsamer als
  T. 14–17 [eigene Rechnung]. Ob die Fermate dort am Taktende liegt und in den Anfang von T. 17 fällt, ist nicht
  geprüft.
- Bei T. 21 (*poco più mosso*) steigt das Tempo nur bei Dumont (56 → 75); bei Jonas fällt es (55 → 58 → 49), bei
  Munteanu bleibt es (58 → 60).
- T. 5/6 sind bei allen dreien unsicher: T. 5 ist lang, T. 6 kurz, bei Dumont liegen alle Zählzeiten von T. 6 in 0,6 s.
  Für die Einleitung gilt deshalb nur das Mittel über T. 1–4.

**Schlagzeiten je Stelle:** `stellen_ncis_jonas.md`, `stellen_ncis_dumont.md`, `stellen_ncis_munteanu.md` (nur T. 1–32).

## 6. Fachliteratur

**Nicht gefunden / nicht gelesen.**

- Eigeldinger (*Chopin vu par ses élèves*), die Kommentare der Nationalausgabe (Ekier, PWM 1997, Serie A Bd. I laut
  Suchzusammenfassung) und Kallberg zum Nocturne liegen nicht frei vor (zwei Websuchen, archive.org nicht durchsucht).
- Es gibt kein Zitat mit Seite.
- Einziger Hinweis: Henle HN 867, Kritischer Bericht — dem Autographfragment fehlt „Moderato“ bei T. 8 [nur
  Zusammenfassung, Quelle nicht gelesen].

## Ladeliste (nicht geladen)

| Vorschlag Dateiname | Quelle | wozu |
|---|---|---|
| `Mikuli_1880_Ballade1_Kistner.pdf` | IMSLP, Seite „Ballade No.1, Op.23 (Chopin, Frédéric)“ (https://imslp.org/wiki/Ballade_No.1,_Op.23_(Chopin,_Frederic)), Scan PL-Kj; IMSLP-Nummer nicht gelesen | Metronomzahl Mikuli |
| `Klindworth_1880_Ballade1_BoteBock.pdf` | dieselbe IMSLP-Seite, *Oeuvres complètes*, Bd. 1, S. 2–11 | Metronomzahl Klindworth |
| `Schlesinger_1836_Ballade1.pdf` | IMSLP oder Chopin Online Variorum Edition | französische Erstausgabe |
| `Henle_HN867_KB.pdf` | https://www.henle.de/media/0a/08/a8/1756813235/0867en.pdf (Verlags-PDF, urheberrechtlich geschützt; Freigabe nötig) | Wortlaut zu „Moderato“ |
| Ausgaben des Nocturnes mit Zahl (Mikuli-Nachträge, Joseffy/Schirmer Nocturnes, Paderewski-Ausgabe) | IMSLP, Seite „Nocturne in C-sharp minor, B.49“ | Metronomzahl Nocturne |
| Notentext der **gespielten Fassung** des Nocturnes (Kobylańska / Nationalausgabe) | — | Messung T. 33–64 |

## Was nicht geliefert ist, und was die LumiViz-Sitzung prüfen muss

1. **Keine gedruckte Metronomzahl** für beide Stücke. Mikuli, Klindworth, Schlesinger 1836 und alle Ausgaben des
   Nocturnes außer Benicke und Peters 9462 sind nicht gelesen. Bei Scholtz und Joseffy sind nur die Seiten mit Largo,
   Moderato, Meno mosso und Presto gelesen.
2. **Nocturne T. 32–64** (Fermate T. 32, 3/4-Teil, *rallent.* T. 41–43, *Adagio* T. 44–46, Schluss T. 60–64): nicht
   bestimmt.
   - Grund: Die drei Aufnahmen spielen dort eine andere Fassung (eigene Einschätzung, oben).
   - Nachzuprüfen ist, welche Fassung LumiViz spielt. Ist es Benicke, braucht es eine Aufnahme genau dieser Fassung.
     Keine gefunden.
3. **Frühe Aufnahme des Nocturnes vor 1946:** nicht gefunden. Koczalski, Pachmann, Cortot und Rosenthal: keine freie
   Aufnahme dieses Stücks gefunden.
4. **Ballade, Schluss T. 262–264 und Fermate:** nur Kandidaten (Tabelle oben). Das Ende der Fermate fällt bei Cortot
   und Moiseiwitsch mit dem Ende der Seite zusammen; das Abklingen könnte abgeschnitten sein.
5. **Einzelne Zählzeiten:** Die TSV sind die automatische Fassung, ohne Prüfung von Hand. Das verlangte ±30 ms ist
   nicht erreicht. Für die Rampen in LumiViz taugen die Takttempi nur als Anhalt; belastbar sind die Mittel je
   Abschnitt.
6. **Hambourg:**
   - Ohne Jahr im Eintrag.
   - Gekürzt: Zwischen den Seiten fehlen T. 125–131. Auch T. 252–256 ist in der Zuordnung gestört (12 s für zwei
     Takte des Presto).
   - Das Tempo liegt im Moderato 50 % über Cortot und Moiseiwitsch.
   - Bitte am Klang prüfen, ob die Überspielung zu schnell läuft; die Stimmung (+10 bis +20 Cent) spricht dagegen.
7. **Regelverstöße dieses Laufs:**
   - Ein Shell-Aufruf war mit `;` verkettet und enthielt `head` (Anzeige des Dateikopfs von `ballade_op23.py`, nur
     lesend).
   - Der Abruf der Jagiellonen-Bibliothek (`html_holen.py`) ging ins Leere; es wurde nichts abgelegt.
   - Im LumiViz-Repo wurde nichts geschrieben. Gelesen wurden nur `asset/loop/*.py` und das Benicke-PDF unter
     `cmake/quellen` (Seitenbilder unter `seiten/`).

## Dateien dieses Laufs

- **Ergebnisse:**
  - `bericht.md`, `auswertung_ausgabe.txt`
  - `stellen_*.md` (6 Dateien), `schlaege_*.tsv` (automatische Fassung)
  - Logs der Ballade-Läufe unter `cache/*.log`
- **Skripte:**
  - Messung: `schlaege54.py`, `diag54.py`, `einsaetze54.py`
  - Auswertung: `auswertung54.py`, `auswertung_alle.py`
  - Läufe: `ballade_alle.py`, `nocturne_teile.py`, `stimmung_alle.py`
  - Schlüsse: `schluss_ballade.py`, `schluss_einsaetze.py`
  - Abrufe: `suche.py`, `ia_meta.py`, `laden.py`, `alle_laden.py`, `html_holen.py`
- **Abrufe:** `abrufe/` (4 PDFs, 9 MP3 mit `INDEX.md`), `abrufe/ia_meta/`, `abrufe/suche/`.
- **Sonstiges:**
  - `seiten/` (Seitenbilder der Ausgaben)
  - `cache/` (Spektren, entbehrlich)
- **Überholte Läufe, nicht auswerten:** `schlaege_ball_moiseiwitsch_T1.tsv`, `_T2.tsv`, `schlaege_ball_hambourg_T2.tsv`,
  `schlaege_ncis_*_A.tsv`, `_C.tsv`, `schlaege_ncis_dumont_2018_ab32.tsv`.
