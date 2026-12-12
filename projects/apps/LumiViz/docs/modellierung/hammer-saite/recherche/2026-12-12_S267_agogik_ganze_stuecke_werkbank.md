# Bericht: Agogik der ganzen Stücke an Aufnahmen gemessen

> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-12_53_agogik_ganze_stuecke` (gestellt in LumiViz S267 nach AG1 a), 1 Segment: 2026-12-12 18:03–18:26, claude-opus-5-5, 210 Runden, success, 8.99 USD; Status `fertig`.
> **Unverändert abgelegt in S267** — nur dieser Kopf ist dazugekommen. Aufnahmen (MP3), Schlagzeiten (`schlaege_*.tsv`, Zeiten der Datei, unkorrigiert), Korrekturen von Hand, Spektrogramme und Messskripte liegen im Ordner gleichen Namens bei der Werkbank. Abgelegt unter `hammer-saite`, weil alle Messungen am Klavier sind; der Bericht gilt für alle ganzen Stücke.
>
> **Gegengelesen in S267** (eigene Rechnung aus den TSV):
> - **Prélude 4, Tempo je Takt T. 13–22 und T. 1–22, Dauer 23.1 → 24.1 — stimmt** für alle drei Aufnahmen (bis auf 0,8 ♩/min in T. 1–22, andere Endpunkte).
> - **Prélude 15 (1933) Abschnitte A / B und T. 77–79, T. 86–88 — stimmt;** 1926 fehlt in der Endfassung T. 1.1 oder T. 28.1 (Abschnitte dort nicht nachgerechnet).
> - **Nocturne T. 1–31 und Tempo davor T. 8–10 — stimmt** auf 0,5 ♪/min; Cortot T. 11 135 und T. 12 erste Hälfte 145 nach dem *poco ritard.*: schneller als vor der Stelle (auch Godowsky T. 11 108 gegen 90) — ein *Tempo I* über dem Tempo davor, Rubato (TP1-7 a), nicht Teil der Spur.
> - **Étude T. 1–79 — stimmt.**
> - **Nicht geprüft:** die Stimmung der Überspielungen (Cortot 1930 +110 Cent, Godowsky −100 Cent) — für Verhältnisse von Tempi ohne Belang, für absolute Tempi der Nocturne-Aufnahmen schon; die Handkorrekturen am Spektrogramm.
> - **Regelverstoß des Laufs (§ 7 des Berichts):** zwei Dateien im Ordner von Lauf 52 (`abrufe/ia_meta/FranciscoTrregaCaprichorabe.json`, `…/Capricho_Arabe.json`), Doppel derselben Daten in Lauf 53.
> - **Entscheide:** AG3 bis AG5 (vorgelegt S267).


> **Auftrag:** `auftraege/2026-12-12_53_agogik_ganze_stuecke.md`  
> **Datum:** 2026-12-12  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 12 Suchabfragen an die Such-API von archive.org (Antworten unter `abrufe/suche/`), 1 an Gallica
> (SRU: **403**, gesperrt), 3 Websuchen; 14 Metadaten-Abrufe bei archive.org (`abrufe/ia_meta/`); 6 Tonaufnahmen roh
> geladen (`abrufe/INDEX.md` mit SHA-256), 5 Cortot-Aufnahmen der Préludes aus Lauf 52 benutzt (nicht neu geladen).
> **Nicht erreicht:** Gallica (403), CREM-Archiv (Zugang beschränkt laut Suchzusammenfassung), DAHR (nicht versucht,
> in Lauf 52 403). Keine Seite hinter Anmeldung oder Bezahlschranke angefasst.

Der Auftrag ist klar. Abgearbeitet sind die vier Chopin-Stücke. Für **Capricho árabe, Fauré op. 86 und Touchiat Remel
Maia wurde keine frei liegende Aufnahme gefunden** (Abschnitt „Nicht gefunden“).

## Antwort je Stück in einem Satz

- **Nocturne Op. 9/2:** gemessen sind Cortot (HMV 1930), Godowsky (Columbia 1913) und Moiseiwitsch (HMV C 3197).
  - Takt- und Stellentempi T. 1–31 liegen für alle drei vor, Moiseiwitsch am festesten (272 von 393 Zählzeiten mit
    Anschlag „sicher“).
  - Kadenz und Schluss (T. 32–34) sind nur bei Moiseiwitsch von Hand bestimmt.
  - Cortot und Godowsky laufen in der Überspielung rund einen Halbton zu hoch bzw. zu tief; ihre Tempi brauchen die
    Korrektur der Geschwindigkeit (unten).
- **Prélude Nr. 4:** gemessen sind die drei Cortot-Aufnahmen aus Lauf 52.
  - Die Taktanfänge T. 13–25 sind fest: automatisch, am Spektrogramm geprüft, Schluss T. 23–25 von Hand.
  - Das Ende der Schlussfermate ist nur geschätzt.
- **Prélude Nr. 15:** gemessen sind die beiden Cortot-Aufnahmen 1926 und 1933.
  - T. 77–86 sind fest (automatisch, „sicher“), T. 88–89 von Hand.
  - T. 87 ist nicht bestimmt.
  - Das Ende der Fermate ist 1933 nicht vom Ende der Überspielung zu trennen.
- **Étude Op. 10/4:** gemessen sind Backhaus (HMV 1929), Cortot (HMV 1933) und Cortot (Gramophone W 1531, 1942).
  - Der Schluss T. 79–82 ist von Hand an Einsatzliste und Spektrogramm bestimmt.
  - Die Läufe in T. 79–80 sind nicht Schlag für Schlag bestimmt.

## Aufnahmen

| Stück | Spieler | Jahr | Label / Nr. | Matrize | Fundort | Datei (`abrufe/`) | Dauer | Überspielung |
|---|---|---|---|---|---|---|---|---|
| Nocturne | Alfred Cortot | 1930 (Feld `date`) | His Master's Voice | 2-05751 (Feld `external-identifier`) | archive.org `78_nocturne-in-e-flat-major-op-9-no-2_alfred-cortot-chopin_gbia7040751b` (Great 78, „Digitized at 78 revolutions per minute“) | `Cortot_HMV_1930_2-05751_Nocturne9-2.mp3` | 246,6 s | 78 U/min laut Eintrag; **klingt ~110 Cent zu hoch** |
| Nocturne | Leopold Godowsky | 1913-12-31 (Feld) | Columbia (LoC National Jukebox, „Public Domain Mark“) | nicht gelesen | `loc-jukebox-750803-nocturne-in-e-flat` (eine zweite Aufnahme 750802 nicht geladen) | `Godowsky_Columbia_1913_jukebox750803_Nocturne9-2.mp3` | 281,6 s | **klingt ~100 Cent zu tief** |
| Nocturne | Benno Moiseiwitsch | im CHARM-Eintrag kein Datum; ein zweiter Eintrag derselben Aufnahme nennt 1938 [Werkzeug] | HMV C 3197 | 2EA 8892-1 | `78_nocturne-in-eb-op-92_moiseiwitsch-benno` (CHARM, `speed` 78) | `Moiseiwitsch_HMV_C3197_2EA8892-1_Nocturne9-2.mp3` | 257,7 s | 78; Stimmung ±10 Cent |
| Étude | Wilhelm Backhaus | 1929 (Feld) | HMV DB 1133 (Datei; Feld `METS_DB_1132`) | Cc 12404-1 | `78_etudes-op-10-no-8-in-f-maj-no-4-in-c-sharp-min_backhaus` (CHARM) | `Backhaus_HMV_DB1133_Cc12404-1_Etude10-8-10-4.mp3` (Nr. 4 ab 139,2 s, nach Nr. 8) | 251,6 s | 78; +20 Cent |
| Étude | Alfred Cortot | 1933 („Recorded July 4, 5, 15, 1933“) | HMV DB 2027–2029 … | nicht genannt | `CHOPINEtudes-Cortot-NEWTRANSFER`, Überspielung F. Reeder, **CC BY-NC-SA 3.0** | `Cortot_HMV_1933_Reeder_Etude10-4.mp3` | 122,2 s | unbekannt; +20 Cent |
| Étude | Alfred Cortot | 1942 (Feld) | Disque Gramophone W-1531 | 2LA 3865-1 | `78_etudes-op-10-no-1-no-4_alfred-cortot` (Sammler-Upload) | `Cortot_Gramophone_W1531_2LA3865-1_Etude10-1-10-4.mp3` (Nr. 4 ab 121,7 s, nach Nr. 1) | 246 s | unbekannt; +30 Cent |
| Prélude 4 | Cortot | 1926 / 1928? / 1933 | HMV DB 957, DB 2015 | Cc 8157-3, CR 2046-2, 2B 5215-1 | Lauf 52 | `../2026-12-11_52_chopin_preludes_tempo/abrufe/Cortot_HMV_*_Nr4-6.mp3` | siehe Bericht 52 | Stimmung 0 bis +10 Cent |
| Prélude 15 | Cortot | 1926 / 1933 | HMV DB 959, DB 2017 | Cc 8169-2, 2B 5218-1 | Lauf 52 | `…/Cortot_HMV_DB959_Cc8169-2_Nr15.mp3`, `…/Cortot_HMV_DB2017_2B5218-1_Nr15.mp3` | siehe Bericht 52 | 0 bis +10 Cent |

Die Angaben stehen so in den abgelegten Metadaten `abrufe/ia_meta/*.json` [wörtlich, Feldinhalt].

Die Spalte „Überspielung“ nennt die Stimmung, die `diag.py` ermittelt [eigene Rechnung]. Gemessen wird die beste
Verschiebung der Partiturtöne gegen das Spektrum der ganzen Aufnahme.

**Geschwindigkeit der Überspielung** [eigene Rechnung, Annahme a′ ≈ 435–440 Hz und Spiel in Es-Dur]:

- Cortot 1930 klingt rund **E-Dur statt Es-Dur**, Godowsky 1913 rund **D-Dur**.
- Bei dieser Annahme sind die Zeiten der Dateien bei Cortot um den Faktor 2^(110/1200) = 1,066 zu kurz und bei
  Godowsky um 2^(−100/1200) = 0,944 zu lang.
- In den Tabellen unten steht deshalb je Tempo der **Wert der Datei** und **korrigiert** (Cortot × 0,938,
  Godowsky × 1,059).
- Die TSV-Dateien enthalten die Zeiten der Datei, unkorrigiert.
- Ob die Abweichung von der Überspielung oder vom Instrument kommt, ist nicht belegt.

## Verfahren (Skripte im Ordner, reines Python, Dekodierung mit ffmpeg)

1. **Partitur:** `schlaege.py` liest die Notendaten von LumiViz (`asset/loop/nocturne_op9_2.py`, `chopin_preludes.py`,
   `etude_op10_4.py`), ohne `.pyc` zu schreiben. Die Takte zählen damit **genau wie die Ausgaben in LumiViz**.
2. **Spektrum:** dekodiert mit 8000 Hz, Fenster 1024 (128 ms), Schritt 10 ms. Abgezogen wird je Frequenz der
   Rauschboden (20-%-Quantil).
3. **Ausrichtung (DTW):**
   - Merkmal je 40 ms: Spektralspitzen als Halbtöne mit Oktavlage (MIDI 36–96).
   - Gegenstück aus der Partitur: klingende Töne mit Obertönen 2–4.
   - Dazu ein Einsatz-Term: Anschlag in der Partitur gegen Neuheit der Aufnahme.
   - Eine erste Fassung mit 12 Tonklassen verwechselte in Prélude 4 Akkorde, die sich nur um Halbtöne
     unterscheiden; sie ist verworfen.
4. **Feinlage je Zählzeit:**
   - Im Fenster ±150 ms um die DTW-Zeit wird das Maximum des Anstiegs an den Teiltönen der dort angeschlagenen Noten
     gesucht. Es gilt als **„sicher“ bei z > 5** gegen die Umgebung (±1,5 s).
   - Sonst wird die nächste Spitze der Breitband-Neuheit innerhalb ±100 ms genommen. Auch sie gilt als „sicher“, wenn
     der Schlagabstand dort > 0,3 s ist; sonst ist sie „geschätzt“.
   - Bleibt beides ohne Ergebnis, steht die DTW-Zeit da („geschätzt“).
5. **Endfassung (`endfassung.py`):**
   - Korrekturen von Hand (`korrektur/*.tsv`, je Zeile mit Begründung) ersetzen Zeilen; ihre Sicherheit lautet
     „sicher (von Hand)“ bzw. „geschätzt“ / „nicht bestimmt“.
   - Verletzt eine Zeit die Zeitfolge (weniger als 30 % des örtlichen Schlagabstands nach der vorigen), fällt die
     weniger sichere der beiden heraus („verworfen“, Rohzeit in der Bemerkung).
   - Die Rohfassungen liegen unter `roh/`.
6. **Prüfen von Hand:**
   - An den Schlüssen und Fermaten mit `einsaetze.py` (Einsätze mit z-Wert und neu einsetzenden Tonhöhen).
   - Mit `spektro.py`: Spektrogramm-Bilder unter `seiten/`, ffmpeg `showspectrumpic`. Die Bilder verschmieren die
     Zeit um mehrere Zehntelsekunden; sie dienen **nur der Zuordnung der Töne, nicht der Zeit**.
   - Mit `ende.py`: Pegel nach dem Schlussakkord, steilster Abfall = Abdämpfen, −20/−30-dB-Punkte.
7. **Eichung (`anstieg.py`, 7 Einsätze bei Backhaus und Cortot 1942):** Der Pegel (10-ms-Raster, Hochpass 300 Hz)
   steigt jeweils **20 ± 10 ms nach** der gemessenen Zeit. Die Zeiten liegen also gleichmäßig um etwa 20 ms früh.
   Abstände und Tempi berührt das nicht.
8. **Tempo:**
   - Zählzeiten je Strecke / Zeitdifferenz × 60. Fehlt ein Endpunkt, wird die nächste gemessene Zählzeit
     (höchstens 2 entfernt) genommen.
   - **Das kleinste Tempo in einer Stelle ist je punktierte Viertel (Nocturne) bzw. je Halbe (sonst) gerechnet.**
     Einzelne Achtel- und Viertelabstände streuen zu stark (Ausreißer bis 750/min in der Rohausgabe
     `auswertung.py`). Sie stehen nicht im Bericht.

**Einheiten:** Nocturne in Achteln/min (gedruckt ♪ = 132), Préludes und Étude in Vierteln/min.

**Abweichungen vom Auftrag:**

- Die Tabellen enthalten **alle** Zählzeiten des ganzen Stücks (Obermenge der verlangten Abschnitte).
- „Kleinstes Tempo“ ist auf ♩./Halbe gerechnet, nicht je Zählzeit (Begründung oben).

## Nocturne Op. 9 Nr. 2 (Achtel/min; „Datei → korrigiert“)

| Stelle | Aufnahme | Tempo davor (2 Takte) | kleinstes je ♩. in der Stelle | Tempo danach (1 Takt) |
|---|---|---|---|---|
| T. 10 poco ritard. → T. 11 | Cortot | 104,2 → 97,8 | 58,6 → 55,0 (ab T. 10.1) | 135,1 → 126,8 |
| | Godowsky | 89,5 → 94,8 | 57,9 → 61,3 (ab T. 10.1) | 108,4 → 114,9 |
| | Moiseiwitsch | 108,4 | 114,6 (kein Abfall unter das Tempo davor messbar) | 120,8 |
| T. 12, 2. Hälfte poco rallent. → T. 13 | Cortot | 138,6 → 130,1 | 96,3 → 90,4 (ab T. 12.10) | 100,6 → 94,4 |
| | Godowsky | 104,2 → 110,4 | 54,9 → 58,2 (ab T. 12.10) | 89,0 → 94,3 |
| | Moiseiwitsch | 116,5 | 72,0 (ab T. 12.10) | 105,0 |
| T. 20, 2. Hälfte poco rall. → T. 21 | Cortot | 134,5 → 126,2 | 102,9 → 96,6 (ab T. 20.10) | 101,7 → 95,4 |
| | Godowsky | 110,1 → 116,6 | 56,8 → 60,2 (ab T. 20.10) | 85,7 → 90,8 |
| | Moiseiwitsch | 106,6 | 77,3 (ab T. 20.10) | 100,7 |
| T. 30 Schlag 4 stretto | Cortot | 123,0 → 115,4 | — | — |
| | Godowsky | 98,9 → 104,8 | — | — |
| | Moiseiwitsch | 104,4 | — | — |

- „Tempo davor“: bei T. 10 von T. 8.1 bis 10.1, bei den Hälften von x.7 zwei Takte zurück.
- **Mittleres Tempo T. 1–31** (bis zur Kadenz):
  - Cortot 109,1 → **102,4**;
  - Godowsky 90,6 → **96,0**;
  - Moiseiwitsch **103,5**.

  Alle drei liegen deutlich unter dem gedruckten ♪ = 132 [eigene Rechnung].
- **Kadenz T. 32 und Schluss (nur Moiseiwitsch, von Hand):**
  - Beginn der Kadenz (Arpeggio) 219,56 s, Tempo I T. 33.1 bei 234,45 s → **Kadenz 14,9 s**.
  - Die Lage der 15 Gruppen ist **nicht bestimmt**: Die Läufe liegen um Cb7 (≈ 2 kHz) und sind in der Überspielung
    nicht getrennt sichtbar.
  - T. 33 (12 Achtel) 234,45 → 241,92 s = 96,4 ♪/min. T. 34.1 ist geschätzt; die Alternative 239,08 s ergäbe
    155 ♪/min und ist deshalb verworfen.
  - T. 34: 34.1 → 34.4 2,45 s (73,5 ♪/min), 34.4 → 34.7 3,50 s (51,4 ♪/min).
  - **Schlussakkord** 247,87 s; Abdämpfen bei ≈ 253,5 s → **5,6 s = 9,0 Achtel des Tempos von T. 33**.
- **Cortot, Godowsky T. 32–34:** nicht bestimmt.
  - Bei Cortot ist die Kadenz am Spektrogramm etwa von 208 bis 224,5 s zu sehen (≈ 16 s Datei, ≈ 17 s korrigiert),
    der Schluss danach aber nicht eindeutig.
  - In den TSV stehen diese Takte als „nicht bestimmt“.
- **Wie fest:**
  - Moiseiwitsch fest auf Taktebene, die Stellen auf ♩.-Ebene.
  - Cortot und Godowsky (Godowsky: akustische Aufnahme, nur 110 von 393 Zählzeiten „sicher“) sind auf ♩.-Ebene nur
    Anhaltswerte.
  - Bei Cortot ist der Sprung „davor 104 → danach 135“ an T. 10/11 auffällig und nicht nachgeprüft.

## Prélude Op. 28 Nr. 4 (Viertel/min; drei Cortot-Aufnahmen)

**Taktanfänge** (s, Datei) und **Tempo je Takt** (240 / Taktdauer):

| Takt | Cc 8157-3 (1926) | ♩/min | CR 2046-2 | ♩/min | 2B 5215-1 (1933) | ♩/min |
|---|---|---|---|---|---|---|
| 13 | 59,41 | 56,2 | 53,92 | 63,7 | 55,56 | 60,3 |
| 14 | 63,68 | 75,9 | 57,69 | 75,8 (T. 14–16, T. 15.1 verworfen) | 59,54 | 75,2 |
| 15 | 66,84 | 80,5 | — | | 62,73 | 69,6 |
| 16 (stretto) | 69,82 | **84,5** | 64,02 | **85,7** | 66,18 | **88,6** |
| 17 | 72,66 | 68,6 | 66,82 | 60,8 | 68,89 | 70,4 |
| 18 | 76,16 | 54,5 | 70,77 | 51,1 | 72,30 | 54,2 |
| 19 | 80,56 | 55,9 | 75,47 | 59,0 | 76,73 | 57,7 |
| 20 | 84,85 | 58,3 | 79,54 | 65,0 | 80,89 (geschätzt) | 62,8 |
| 21 (smorz.) | 88,97 | 53,3 | 83,23 | 59,3 | 84,71 | 54,1 |
| 22 | 93,47 | 43,8 | 87,28 | 44,8 | 89,15 | 46,4 |
| 23.1 | 98,95 (Hand) | | 92,64 (Hand) | | 94,32 (Hand) | |
| 24.1 | 103,40 (Hand) | | 97,07 (Hand) | | 99,10 (Hand) | |
| 24.3 | 106,54 (Hand) | | 100,10 (Hand) | | 101,86 (Hand) | |
| 25.1 | 110,16 (Hand) | | 103,24 (Hand) | | 105,08 (Hand) | |
| Ende (geschätzt) | 114,9 | | 108,6 | | 108,6 | |

| Stelle | Aufnahme | Tempo davor | kleinstes je Halbe | Tempo danach | Fermate |
|---|---|---|---|---|---|
| T. 16 stretto | 1926 | 78,2 (T. 14–16) | — (Spitze 84,5 in T. 16) | 54,5 (T. 18) | — |
| | CR 2046 | 75,8 | — (85,7) | 51,1 | — |
| | 1933 | 72,3 | — (88,6) | 54,2 | — |
| T. 21 smorz. | 1926 | 57,1 (T. 19–21) | 36,7 (ab T. 22.3) | — | — |
| | CR 2046 | 61,9 | 37,6 (ab T. 22.3) | — | — |
| | 1933 | 60,2 | 38,7 (ab T. 22.3) | — | — |
| T. 23 Halbe + Halbe Pause mit Fermate | 1926 | 48,1 (T. 21–23) | — | — | 23.1 → 24.1: 4,45 s = **3,6 Viertel** (notiert 4) |
| | CR 2046 | 51,0 | — | — | 4,43 s = **3,8** |
| | 1933 | 49,9 | — | — | 4,78 s = **4,0** |
| T. 24–25 Schluss | 1926 | 48,3 | T. 24: 38,2 / 33,1 (je Halbe) | — | 25.1 → Ende: 4,74 s ≈ 3,8 Viertel (Ende geschätzt) |
| | CR 2046 | 49,0 | 39,6 / 38,2 | — | 5,36 s ≈ 4,4 (geschätzt) |
| | 1933 | 48,2 | 43,5 / 37,3 | — | 3,52 s ≈ 2,8 (geschätzt) |

- **Mittleres Tempo T. 1–22:** 56,8 / 59,4 / 58,8 ♩/min. Das passt zu Lauf 52 (Kern 56,8 / 60,2 / 59,3).
- Das Ende der Schlussfermate ist schwach belegt: Kein Abdämpfen ist eindeutig; der Klang reicht bis zum Einsatz von
  Nr. 5 (116,8 / 110,4 / 111,2 s). Angegeben ist der −20-dB-Punkt bzw. ein Pegelknick (`korrektur/p4_*.tsv`).
- Bemerkenswert [eigene Rechnung]: Die **Fermate in T. 23 verlängert die notierten 4 Viertel bei Cortot nicht**
  (3,6–4,0 Viertel des schon langsamen Tempos davor). Die Dehnung steckt im Ritardando T. 21–22.
- **Wie fest:** Taktanfänge T. 13–22 automatisch „sicher“ und am Spektrogramm (1926) bestätigt (T. 15 ≈ 66,4 s,
  T. 17 ≈ 72,9 s gelesen); T. 23–25 von Hand.

## Prélude Op. 28 Nr. 15 (Viertel/min; Cortot 1926 und 1933)

| Takt | 1926 (s) | 1933 (s) |
|---|---|---|
| 77.1 | 226,03 | 228,23 |
| 79.1 (smorzando) | 232,00 | 234,38 |
| 81.1 (slentando) | 238,82 | 242,46 |
| 82.3 (Ges, Melodie allein) | 244,81 | 252,71 |
| 83.1 | 246,04 | 253,99 |
| 84.1 | 248,82 | 257,26 |
| 86.1 | 255,71 | 264,82 |
| 88.1 (ritenuto) | 261,32 (Hand) | 271,90 (Hand, geschätzt) |
| 88.3 | — | 275,70 (Hand, geschätzt) |
| 89.1 (Fermate) | 265,61 (Hand) | 277,62 (Hand) |
| Ende | 270,9 (−30 dB; danach Ende der Überspielung) | ≥ 283,3 (Klang bis zum Abbruch der Überspielung bei 284,8) |

| Stelle | Aufnahme | Tempo davor | in der Stelle | danach | Fermate |
|---|---|---|---|---|---|
| T. 79 smorzando | 1926 | 80,4 (T. 77–79) | T. 79–81: 70,4; kleinstes je Halbe 46,3 (ab T. 79.3) | — | — |
| | 1933 | 78,0 | T. 79–81: 59,4; je Halbe 43,6 (ab T. 79.3) | — | — |
| T. 81 slentando | 1926 | 70,4 (T. 79–81) | 81.1 → 82.3 (6 Viertel): 60,1; T. 81–84: 72,0; T. 84–86: 69,7 | — | — |
| | 1933 | 59,4 | 81.1 → 82.3: 35,1; T. 81–84: 48,6; T. 84–86: 63,5 | — | — |
| T. 88 ritenuto | 1926 | 85,6 (T. 86–88) | T. 88: 56,0 | — | — |
| | 1933 | 67,8 | T. 88: 42,0 | — | — |
| T. 89 Fermate | 1926 | 56,0 (T. 88) | — | — | 89.1 → Ende ≥ 5,3 s |
| | 1933 | 42,0 | — | — | ≥ 5,7 s |

- **Mittleres Tempo:**

  | Abschnitt | 1926 | 1933 |
  |---|---|---|
  | A T. 1–27 | 73,8 | 71,2 |
  | B T. 28–75 | 85,3 | 86,9 |
  | A′ T. 76–80 | 73,9 | 66,9 |

  Das ist nah an Lauf 52 (76,0/73,5; 87,1/87,1), dort mit anderen Grenzen gerechnet.
- **Wie fest:** T. 77–86 automatisch (mehrheitlich „sicher“). T. 87 nicht bestimmt (DTW widersprüchlich).
  T. 88–89 von Hand; 1933 sind T. 88.1 und 88.3 geschätzt.

## Étude Op. 10 Nr. 4, Schluss T. 79–82 (Viertel/min; Presto, gedruckt 𝅗𝅥 = 88 entspricht 176 ♩/min)

| Zeitpunkt | Backhaus 1929 | Cortot 1933 | Cortot 1942 |
|---|---|---|---|
| 78.1 | — | 112,65 (geschätzt) | — |
| 79.1 | 240,32 | 114,11 | 235,72 (geschätzt) |
| 80.1 | 241,66 | 115,51 (geschätzt) | 237,15 (geschätzt) |
| 81.1 | 243,16 (geschätzt) | 116,96 (geschätzt) | 238,45 (geschätzt) |
| 81.3 (Akkord) | 244,16 | 117,72 | 239,29 |
| 82.1 (Fermate) | 245,38 | 118,60 | 240,03 |
| Ende (Abdämpfen) | 249,10 | 120,38 | 241,86 |

| Strecke | Backhaus | Cortot 1933 | Cortot 1942 |
|---|---|---|---|
| Tempo davor T. 79 (1 Takt) | 179,1 | 171,4 | 167,8 |
| T. 80 | 160,0 | 165,5 | 184,6 |
| T. 81, 1. Hälfte | 120,0 | 157,9 | 142,9 |
| T. 81, 2. Hälfte (bis 82.1) | 98,4 | 136,4 | 162,2 |
| Fermate 82.1 → Ende | **3,72 s = 11,1 Viertel (5,5 Halbe)** | **1,78 s = 5,1 Viertel** | **1,83 s = 5,1 Viertel** |
| mittleres Tempo T. 1–79 | 186,2 | 165,3 | 164,3 |

- Die Fermate ist in Vierteln des Tempos von T. 79 gerechnet (notiert: Ganze = 4 Viertel).
- Bei Cortot 1933 ergibt das Tempo davor über T. 78–80 167,8.
- Bei Backhaus liegen zwischen 81.1 und 81.3 ein weiterer Einsatz (243,80 s, C♯4/C♯5) und im Schlussklang Linien bei
  ≈ 175/349 Hz (Eis?). Beides ist nicht geklärt.
- **Wie fest:** Die Zeiten der Tabelle sind von Hand.
  - 82.1 und 81.3 sind überall sicher (z 9–24).
  - 81.1 und bei Cortot 1942 auch 79/80.1 sind geschätzt (z 4–5).
  - Die 16tel-Läufe in T. 79–80 sind „nicht bestimmt“.

## Nicht gefunden (frei liegende Aufnahmen)

- **Tárrega, Capricho árabe:**
  - archive.org: drei Suchen (`capricho`, `capricho2`, `capricho3`). Gefunden sind nur moderne Uploads ohne Lizenz.
    `Capricho_Arabe` nennt im Feld `description` Segovia, „The Art of Segovia Disc 1“ [wörtlich, Feld]; Dauer 326,6 s,
    zu lang für eine 78er-Seite; nicht frei, nicht geladen.
  - 78er (`collection:78rpm`): kein Capricho; nur andere Segovia-Titel.
  - Websuche [nur Zusammenfassung]: DAHR-Einträge Victor BAVE-60971 (Martínez Oyanguren), XVE-53158 (Salinas
    Vellalva), BVE-57509 (Francis L. Diaz), Brunswick HV547 (Ezequiel Cuevas), Decca L 13023 (Vicente Gómez). Ob es
    Ton dazu gibt, ist nicht geprüft.
- **Fauré, Impromptu op. 86:** archive.org (drei Suchen, auch Grandjany, Laskine, Renié, Salzedo, Zabaleta): nichts.
  Websuche [nur Zusammenfassung]: Laskine auf LP (Musical Heritage Society, um 1965), keine Vorkriegs-78.
- **Touchiat Remel Maia:**
  - archive.org (drei Suchen: touchia, rmel/raml, maya, nouba, Yafil, Fekhardji, Sfindja): nichts Passendes. Die
    zweite Suche lieferte nur Fremdes.
  - Gallica: 403.
  - Websuche [nur Zusammenfassung]: CREM-Eintrag „Touchia raml-maya“ (RTA 1967, 33 U/min, Zugang beschränkt).

**Ladeliste (nicht geladen, nicht frei oder nicht erreichbar):**

- Fortea, Regal DK-8569 (Bericht 50);
- die DAHR-Matrizen oben;
- CREM CNRSMH (Touchia raml-maya);
- Laskine-LP (Fauré).

## Gelesene / benutzte Dateien

- Abgelegt unter `abrufe/` sind die 6 Tonaufnahmen (Tabelle „Aufnahmen“). Je Datei stehen URL, Zeit, Größe und
  SHA-256 in `abrufe/INDEX.md`.
- Metadaten liegen unter `abrufe/ia_meta/`, Suchantworten unter `abrufe/suche/`.
- Keine PDFs gelesen, keine wörtlichen Zitate außer den Feldinhalten der Metadaten.

## Was nicht geliefert ist, und was die LumiViz-Sitzung prüfen muss

1. **Capricho árabe, Fauré op. 86, Touchiat Remel Maia:** keine Messung (keine freie Aufnahme gefunden).
2. **Nocturne:** Kadenz und Schluss bei Cortot und Godowsky sind nicht bestimmt. Bei Moiseiwitsch fehlt die Lage der
   15 Gruppen. T. 34.1 ist geschätzt.
3. **Geschwindigkeit Cortot 1930 / Godowsky 1913:** Die Korrektur (±6 %) beruht auf der Annahme a′ ≈ 435–440 Hz und
   Es-Dur; bitte am Klang prüfen. Die TSV tragen unkorrigierte Zeiten.
4. **Einzelschläge:** Die Spalte „sicher“ ist ein automatisches Kriterium (z > 5 bzw. Einsatz ±100 ms bei Abstand
   > 0,3 s), nicht von Hand gehört.
   - Für die Anpassung der Rampen empfiehlt sich die Ebene ♩. bzw. Halbe [eigene Einschätzung].
   - Wo die Rohausgabe von `auswertung.py` Einzelabstände über 200/min zeigt, liegen Fehlzuordnungen vor.
5. **Enden der Schlussfermaten:** P4 überall und P15 1933 nur geschätzt (kein klares Abdämpfen, Übergang in das
   nächste Stück bzw. in das Ende der Überspielung).
6. **Moiseiwitsch, Jahr:** Im CHARM-Eintrag steht kein Datum; „1938“ steht nur im Titelfeld eines anderen Eintrags.
7. **Regelverstoß dieses Laufs:**
   - Ein Aufruf des Metadaten-Skripts aus Lauf 52 hat zwei Dateien **in den Ordner von Lauf 52** geschrieben:
     `ergebnisse/2026-12-11_52_chopin_preludes_tempo/abrufe/ia_meta/FranciscoTrregaCaprichorabe.json` und
     `…/Capricho_Arabe.json`. Sie gehören nicht zu Lauf 52 und können dort gelöscht werden.
   - Dieselben Daten liegen in `abrufe/ia_meta/` dieses Laufs.
   - Außerdem wurde ein Aufruf mit `;` verkettet (ein nicht vorhandenes Skript, ohne Wirkung).

## Dateien dieses Laufs

- `schlaege_<stück>_<spieler>_<jahr|matrize>.tsv` (11 Dateien, Endfassung).
- `roh/` (automatische Fassung), `korrektur/` (Eingriffe von Hand mit Begründung).
- Skripte: `schlaege.py`, `endfassung.py`, `auswertung.py`, `einsaetze.py`, `spektro.py`, `ende.py`, `anstieg.py`,
  `diag.py`, `stille.py`, `profil.py`, `partitur_zeigen.py`, `alle.py`, `suche.py`, `gallica.py`, `ia_meta.py`,
  `laden.py`.
- Sonstiges: `seiten/` (Spektrogramme), `cache/` (Spektren, Testausgaben; entbehrlich).
