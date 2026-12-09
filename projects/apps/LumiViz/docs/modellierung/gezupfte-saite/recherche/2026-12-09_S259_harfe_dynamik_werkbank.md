# Bericht: Gemessene Lautstärkeabstände der Dynamikstufen im Harfenspiel

> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-09_47_harfe_dynamik` (gestellt in LumiViz S259 nach GS18 a), 1 Segment: 2026-12-09 13:18–13:31, claude-opus-5-5, 116 Runden, success, 4.31 USD; Status `fertig`.
> **Unverändert abgelegt in S259** — nur dieser Kopf ist dazugekommen. Skripte, die zehn WAVs der TU Berlin (CC0), Seitenbilder und die Liste der Abrufe liegen im Ordner gleichen Namens bei der Werkbank.
>
> **Gegengelesen in S259:**
> - **Weinzierl u. a. 2018, Tab. I (S. 1353, Seitenbild) — stimmt:** Harfe L_W,ff,max 91, L_W,pp,min 54 dB, ohne Mittelwerte. Auf derselben Seite: die gewichteten Mittel des Dynamikumfangs liegen über alle Instrumente zwischen 9 dB (Kontrafagott) und 33 dB (Klarinette); ein Wert für die Harfe steht dort nicht.
> - **Eigene Messung des Berichts — mit eigenem Skript nachgerechnet** (Kanalmittel von p², Zeitbewertung fast 0,125 s, Höchstwert der ersten 3 s, + 10 lg 54,63): ff − pp C2 34,2 · C3 28,7 · C4 41,5 · C5 31,9 · C6 34,6 dB, auf das Zehntel gleich.
> - **Chadefaux 2012 (Dissertation, `…\cmake\quellen\gezupfte-saite\`), vom Bericht empfohlen — durchsucht:** keine Pegel je Stärke. Das Crescendo ppp → fff steht nur im Spielprotokoll des Anhangs (PDF-S. 175); die Akkordpegel S. 42–43 vergleichen Spielerinnen bei einer Stärke („H2 plays about 4 dB louder“), nicht Stufen.
> - **Nicht gegengelesen:** Cella u. a. 2020 (OrchideaSOL) nur über den Bericht; Dangas (Wahrnehmung, nicht verwertbar).

> **Auftrag:** `auftraege/2026-12-09_47_harfe_dynamik.md`  
> **Datum:** 2026-12-09  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 13 Websuchen (12 standard, 1 extended); rund 30 Rohabrufe mit `curl`/Python (alle unter `abrufe/`,
> Liste mit SHA-256 in `abrufe/INDEX.md`); 10 WAV-Einzeltöne und 10 Markendateien als Einzeleinträge per HTTP-Range aus
> dem CC0-Archiv der TU Berlin (157 MB übertragen, jede Datei < 40 MB). **Nicht erreicht:** core.ac.uk und pubs.aip.org
> (403), HAL Sorbonne (Bot-Abfrage „Anubis“, nicht umgangen), zwei IOA-Proceedings (404), Meyer *Akustik und
> musikalische Aufführungspraxis* (Buch, nicht frei), Chadefaux u. a. 2013 *Acta Acustica* (Bezahlschranke),
> OrchideaSOL-Audio (Anmeldung im Ircam-Forum). Clark & Luce 1965 und Patterson 1974 nicht geöffnet (kein freier Volltext
> gesucht/gefunden) — dazu unten „Nicht geliefert“.

## Antwort in einem Satz

Belegt ist für die Konzertharfe **nur der Abstand der beiden Extremstufen** „so leise wie möglich“ (pp) gegen „so laut
wie möglich“ (ff) an derselben Tonhöhe: **rund 34 dB (29–42 dB über C2–C6, fünf Töne, eine Harfenistin, Höchstwert des
zeitbewerteten Pegels „fast“, kugelgemittelt über 32 Mikrofone)** — das ist eine eigene Messung an frei lizenzierten,
kalibrierten Aufnahmen und damit mittelfest (n = 5, eine Spielerin, ein Instrument); **für die Zwischenstufen p, mp, mf, f
wurde kein Messwert gefunden**.

## Tabelle

| Quelle | Art | Stufen und Werte | Lage | Verfahren | Marke |
|---|---|---|---|---|---|
| Weinzierl, Lepa, Schultz, Detzner, von Coler, Behler (2018), „Sound power and timbre as cues for the dynamic strength of orchestral instruments“, JASA 144(3), S. 1352–1353, Tab. I; Datei `abrufe/Weinzierl_2018_sound_power_dynamics.pdf` | Messung | Harfe: L_W,ff,max = **91 dB**, L_W,pp,min = **54 dB** (Differenz 37 dB); keine Mittelwerte L_W,ff,av / L_W,pp,av für die Harfe | höchster ff- und niedrigster pp-Wert **über den ganzen Tonumfang** (verschiedene Tonhöhen) | Schallleistung nach ISO 3745, 32-Kanal-Kugelarray, reflexionsarmer Raum; bei Harfe/Gitarre „fast“-Zeitbewertung vor der Mittelung (S. 1350, Gl. 5) | [wörtlich] (Tabellenwerte am Seitenbild S. 1353 geprüft) |
| dieselbe, S. 1351, Abschn. II.D | Wortlaut | „the ranges for one specific pitch are typically much narrower“ (am Beispiel Flöte: 28 dB Extremumfang, je Tonhöhe kaum mehr als 6 dB) | — | — | [wörtlich] (Seitenbild S. 1351) |
| Weinzierl u. a. (2017), Datenbank „A Database of anechoic microphone array measurements of musical instruments“, DOI 10.14279/depositonce-5861.2, CC0; Einzeltöne `Double_action_harp_modern_et_{pp,ff}_{c2…c6}.wav` in `abrufe/harfe_wav/` | **eigene Rechnung** an Messaufnahmen | ff − pp je Tonhöhe (fast-Höchstwert): **C2 34,2 · C3 28,7 · C4 41,5 · C5 31,9 · C6 34,6 dB**; Median 34,2 dB, Mittel 34,2 dB | C2, C3, C4, C5, C6 (Stimmung 443 Hz) | siehe „Eigene Messung“ unten | [eigene Rechnung] |
| dieselbe, mit Abzug des Grundgeräuschs vom pp-Pegel | eigene Rechnung | C2 35,4 · C3 29,5 · C4 42,4 · C5 33,0 · C6 35,7 dB; Median 35,4 dB | wie oben | Energie des leisesten 0,1-s-Fensters je pp-Datei abgezogen | [eigene Rechnung] |
| Philipp Dangas, „Sound character of the Harp“, Webseite, abgerufen 2026-12-09, `abrufe/dangas_harp-sound-character.html` | **Schätzung** (Wahrnehmung), keine Messung | ff 72 / pp 40 dB (hohe Lage), ff 72 / pp 34 dB (tiefe Lage); Überschrift „The achievable dynamic range of the harp is 32-38 decibels [dB]“ | hoch / tief | laut Seite „estimated dynamic effect … as judged (perceived) by the listener“ | [wörtlich] aus der abgelegten HTML; inhaltlich eine Tafel nach Gehör, **nicht verwertbar** im Sinne des Auftrags |
| VCSL Konzertharfe (bekannt aus dem Auftrag) | Messung der LumiViz-Sitzung | f gegen mf ≈ 9,6 dB | — | Teiltonamplituden | aus dem Auftrag, hier nicht wiederholt |

Rasterweite der eigenen Messung: eine Oktave (nur C-Töne), keine Interpolation zwischen den Tönen vorgenommen.

## Eigene Messung (Weinzierl u. a. 2017, CC0)

**Material.** In der TU-Berlin-Datenbank gibt es für die Harfe (Konzertharfe mit Doppelpedal, Instrument Klaus
Horngacher, Spielerin Lena Buchberger laut `Documentation_Musical_Instruments.pdf` S. 2 [Werkzeug: pdftotext-Zeile,
nicht am Bild geprüft]) nur die Kategorien **pp** und **ff** der Einzeltöne (`et`), dazu Tonleitern und Sondertöne. Die
Anweisung an die Spieler war „play as loud as possible without sounding unpleasant“ (ff) und „play as soft as possible
without allowing the sound to break up“ (pp) [wörtlich, Weinzierl 2018 S. 1350, am Seitenbild]. **pp und ff sind hier
also die Grenzen des Spielbaren, nicht die Zeichen einer Partitur.** Die WAV-Dateien sind laut Dokumentation kalibriert:
„a value of 1 corresponds to a pressure of 1 Pascal“ [wörtlich, `Documentation_Database.pdf` S. 2, am Seitenbild] —
damit sind die Verstärkungsänderungen während der Aufnahme (Weinzierl 2018 S. 1350: „The gain values were changed during
the recording … These transfer functions were used to normalize the recordings“) herausgerechnet; **eine Normalisierung
je Datei liegt nicht vor** — geprüft daran, dass die Pegel absolut plausibel sind (pp 38–42 dB SPL, ff 68–82 dB SPL in
2,1 m) und dass das Grundgeräusch in den ff-Dateien in Pa etwas höher liegt als in den pp-Dateien (38 gegen 32–36 dB SPL),
wie es nach einer Rückrechnung einer kleineren Verstärkung zu erwarten ist [eigene Einschätzung].

**Verfahren** (`harfe_wav.py`, `harfe_rauschen.py`):
1. Je Datei alle 32 Kanäle (Float, 44,1 kHz), p² über die Kanäle gemittelt (Kugelmittel, wie Gl. 3 der Quelle).
2. Zeitbewertung „fast“ (τ = 0,125 s, Tiefpass 1. Ordnung auf p²) wie Gl. 5 der Quelle; **Höchstwert** L_Fmax in den
   ersten 3 s.
3. Zum Vergleich: RMS der ersten 0,5 s ab Marke #1 und Spitzenwert |p| über alle Kanäle.
4. L_W = L + 10 lg(54,63) (Gl. 4 der Quelle).

**Ergebnis** [eigene Rechnung]:

| Ton | L_W,Fmax pp | L_W,Fmax ff | ff − pp (Fmax) | ff − pp (RMS 0,5 s) | ff − pp (Spitze) | Grundgeräusch pp-Datei (dB SPL) | pp-Fmax (dB SPL) |
|---|---|---|---|---|---|---|---|
| C2 | 59,7 | 93,9 | 34,2 | 33,9 | 33,1 | 36,1 | 42,3 |
| C3 | 58,5 | 87,2 | 28,7 | 30,4 | 35,2 | 33,3 | 41,2 |
| C4 | 57,4 | 99,0 | 41,5 | 40,4 | 40,7 | 32,7 | 40,1 |
| C5 | 57,4 | 89,3 | 31,9 | 32,5 | 36,9 | 33,6 | 40,1 |
| C6 | 55,9 | 90,5 | 34,6 | 32,6 | 36,5 | 32,0 | 38,5 |

Mediane: Fmax 34,2 dB; RMS 0,5 s 32,6 dB; Spitze 36,5 dB. Alle drei Maße liegen bei jedem Ton innerhalb von 6,5 dB
zueinander; das Ergebnis hängt also nicht wesentlich vom Maß ab.

**Abweichungen vom Verfahren der Quelle (Liste nach Regel 9):**
- Weinzierl 2018 mittelt den „fast“-bewerteten Pegel über einen von Hand gesetzten Abschnitt (−3-dB-Kriterium, S. 1350);
  ich nehme den **Höchstwert**. Für eine Anschlagstufe eines gezupften Tons ist der Anfangspegel das passende Maß
  [eigene Einschätzung]; die Folgerungen gelten für **meine Umsetzung**, nicht für die Tabellenwerte der Quelle.
- Die Korrekturen C1/C2 nach ISO 3745 (−0,17 / −0,13 dB) sind weggelassen; sie heben sich in der Differenz auf.
- Kein Bandpass 63 Hz–20 kHz (die Quelle wendet ihn auf die Rohsignale an); Grundgeräusch wurde stattdessen gemessen.
- Die Marken-Dateien nennen für alle zehn Dateien Marke #1 = Abtastwert 1 (Dateianfang); die RMS-0,5-s-Werte beginnen
  also am Dateianfang, nicht am eigentlichen Anschlag. Der Fmax-Wert ist davon unberührt.
- Nur fünf Töne (C2–C6) statt aller 78; keine Gewichtung nach Repertoire.

**Gegenprobe gegen Tab. I der Quelle** [eigene Rechnung]: Mein ff-C4 liegt mit L_W,Fmax = 99,0 dB über dem
Tabellen-Höchstwert 91 dB. Über die ganze Datei gemittelt (Leq) ergeben sich dagegen ff C2 87,6, ff C4 86,9, ff C6 79,2
und pp C4 55,4 dB — das passt zu 91 / 54 dB. Die Tabelle der Quelle beruht also auf einem längeren Mittelungsabschnitt; der
Abstand ff − pp bleibt bei beiden Maßen in derselben Größenordnung (C4: 41,5 dB Fmax, 31,5 dB Leq der ganzen Datei, wobei
die Dateien ungleich lang sind: pp 2,2 s, ff 4,8 s).

**Grenzen:** Die pp-Töne liegen nur 6–8 dB über dem Grundgeräusch der Aufnahme. Zieht man es ab, wächst ff − pp um
0,8–1,2 dB (zweite Zeile der Haupttabelle). Eine Spielerin, ein Instrument, je Stufe die vom Team ausgewählte Fassung
(„the softest or loudest and at the same time musically convincing version was selected manually“, S. 1350 [wörtlich]).

## Verworfener Weg: Direktivitäten (`2_Directivities.zip`)

Aus den Kugelflächen-Koeffizienten je Einzelton (25 × 10 Teiltöne × 78 Noten) lässt sich nach Parseval eine Größe
proportional zur abgestrahlten Leistung rechnen (`harfe_pp_ff.py`, `mat5.py`). Ergebnis für die Harfe: ff − pp im Median
1,2 dB, Streuung ±5 dB, oft negativ (`harfe_pp_ff_noncentered.csv`). Gegenprobe mit der Klarinette: 50,7 dB im Median
(weit über dem gewichteten Mittel 33 dB aus Tab. I) und an einzelnen Tönen bis 87,7 dB — mehr als ihr Extremumfang über
alle Lagen (57 dB) überhaupt zulässt. **Die Skala der Direktivitäts-Koeffizienten ist für Pegelabstände zwischen pp und ff nicht
brauchbar** [eigene Rechnung]; die Werte gehen nicht in die Antwort ein.

## Weitere Funde und Lücken

- **Frei lizenzierte Sample-Bibliotheken (Punkt 2):**
  - *Philharmonia Orchestra Sound Samples*: **keine Harfe** im vollständigen Spiegel `skratchdot/philharmonia-samples`
    (Ordnerliste in `abrufe/github_philharmonia_tree.json`, 0 Treffer für „harp“) [wörtlich, Dateiliste].
  - *University of Iowa MIS*: nicht geprüft; laut eigener Kenntnis keine Harfe — **nicht belegt**.
  - *Ircam SOL / OrchideaSOL*: Harfe mit Stufen pp, mf, ff; Cella u. a. (2020), „OrchideaSOL: a dataset of extended
    instrumental techniques for computer-aided orchestration“, arXiv:2007.00763, `abrufe/Cella_2020_OrchideaSOL_arXiv2007.00763.pdf`:
    „ordinario sounds were sampled at least at three levels of dynamics (usually pp, mf and ff)“ (S. 2) und „A subset of
    recordings (Alto Sax, Accordion, Harp, Guitar and Bass Tuba) had precise reports for such modifications … we reverted
    the volume modifications according to the reports“ (S. 3, Abschn. 3.3) [wörtlich, Seitenbild S. 3 geprüft; S. 2 nur
    Textebene]. Die frühere SOL-Fassung war je Datei normalisiert (S. 1, am Bild). Die Harfe in OrchideaSOL wäre damit **die
    einzige gefundene Quelle mit drei Stufen und rückgerechneten Pegeln** — aber nur nach Anmeldung im Ircam-Forum („free
    for non commercial usages after subscription to the Ircam Forum“, S. 1 [wörtlich, am Bild]) → Ladeliste. Die Autoren
    weisen selbst darauf hin, dass ein Teil der Pegel nur „family-wise“ geschätzt ist; für die Harfe gab es Berichte.
  - VCSL: bekannt (f, mf).
- **Messliteratur zur Harfe (Punkt 1):** keine Studie mit Pegel je Dynamikstufe gefunden. Spuren:
  - Chadefaux, Le Carrou, Fabre, Wanderley, Daudet (2013), „Experimental study of gestural strategies in a harp
    performance“ (Titel und Angaben nur aus der Suchzusammenfassung), *Acta Acustica united with Acustica* 99(6),
    986–996, DOI 10.3813/AAA.918677 — laut
    Suchzusammenfassung Akkordpegel (re 20 µPa) gegen Schulterbewegung [nur Zusammenfassung]; Volltext hinter
    Bezahlschranke. Der Konferenzbeitrag Chadefaux u. a. 2012 (IDMIL, `abrufe/Chadefaux_2012_acoustics_idmil.pdf`)
    enthält **keine** dB-Werte (Suche nach „dB“, „sound level“, „forte“: 0 Treffer — kein Beweis).
  - Chadefaux, Pothrat, Le Carrou (2020) CMBBE 23(S1), S58–S60, und Folgearbeit 2024 (DOI 10.1080/10255842.2023.2258252):
    Muskelaktivität je Dynamikstufe [nur Zusammenfassung]; HAL-Fassung hinter Bot-Abfrage.
  - Die Dissertation Chadefaux 2012 liegt in `cmake/quellen/gezupfte-saite/` — außerhalb der Leserechte dieses Laufs, nicht
    geöffnet; ihr Kapitel zu Gesten könnte die Akkordpegel des Acta-Aufsatzes enthalten.
- **Allgemeine Instrumententafeln (Punkt 3):**
  - Meyer, *Akustik und musikalische Aufführungspraxis*: Inhaltsverzeichnis (Verlagsauszug,
    `abrufe/Meyer_Akustik_Auffuehrungspraxis_Inhalt_lehmanns_1375115.pdf`) nennt „3.6. Harfe … 95“ [wörtlich, Textebene,
    gedruckte S. 7 des Auszugs]; ob dort Dynamik-Werte stehen, ist **nicht gelesen** (Buch nicht frei; die
    englische Ausgabe liegt auf einem Kursserver einer Universität, nicht als freie Lizenz — nicht geladen).
  - Weinzierl 2018 übernimmt Meyers Verfahren (Extremwerte, S. 1348 und 1351) und liefert die Harfenwerte oben.
  - Sengpiel, „Störquelle – Musikinstrument?“ (2006): keine Harfe (`abrufe/Sengpiel_StoerquelleMusikinstrument.pdf`,
    0 Treffer).
  - Clark & Luce (1965), Patterson (1974): nicht geöffnet. **Nicht gefunden.**

## Gelesene PDFs (Regel 12)

| Autor(en), Jahr, Titel wie auf S. 1 | URL | Datei |
|---|---|---|
| Stefan Weinzierl, Steffen Lepa, Frank Schultz, Erik Detzner, Henrik von Coler, Gottfried Behler (2018), „Sound power and timbre as cues for the dynamic strength of orchestral instruments“ | https://depositonce.tu-berlin.de/bitstreams/d7d0f7af-e49b-4b86-8e7d-4293aef0440a/download | `abrufe/Weinzierl_2018_sound_power_dynamics.pdf` |
| TU Berlin (Weinzierl u. a. 2017), Dokumentation der Datenbank (Database) | …/bitstreams/20a8f00f-b4a4-44d0-a839-fa180b921ddc/download | `abrufe/Weinzierl_2017_DB_Documentation_Database.pdf` |
| dieselbe, Documentation Musical Instruments | …/bitstreams/d774aa3c-50f6-4170-bc14-67d7ab1b44be/download | `abrufe/Weinzierl_2017_DB_Documentation_Musical_Instruments.pdf` |
| Carmine Emanuele Cella, Daniele Ghisi, Vincent Lostanlen, Fabien Lévy, Joshua Fineberg, Yan Maresz (2020), „OrchideaSOL: a dataset of extended instrumental techniques for computer-aided orchestration“ | https://arxiv.org/pdf/2007.00763 | `abrufe/Cella_2020_OrchideaSOL_arXiv2007.00763.pdf` |
| Chadefaux u. a. (2012), Acoustics-2012-Beitrag (Titel nicht am Bild geprüft) | https://www-media.idmil.org/media/2012/chadefaux_2012_acoustics.pdf | `abrufe/Chadefaux_2012_acoustics_idmil.pdf` |
| Sengpiel (2006), „Störquelle - Musikinstrument?“ | https://www.sengpielaudio.com/StoerquelleMusikinstrument.pdf | `abrufe/Sengpiel_StoerquelleMusikinstrument.pdf` |
| Meyer, *Akustik und musikalische Aufführungspraxis*, Inhaltsverzeichnis (Verlagsauszug) | https://www.lehmanns.ch/media/1375115/1 | `abrufe/Meyer_Akustik_Auffuehrungspraxis_Inhalt_lehmanns_1375115.pdf` |

Lizenz der Datenbank: CC0 1.0 (Link `creativecommons.org/publicdomain/zero/1.0/` auf der Eintragsseite,
`abrufe/depositonce_5861_2.html`) [wörtlich, Feldinhalt]; Weinzierl 2018: CC BY (OpenAlex-Feld `license: cc-by`,
`abrufe/openalex_weinzierl2018.json`) [wörtlich, Feldinhalt].

## Ladeliste (nicht geladen — Freigabe nötig)

| Vorschlag Dateiname | URL | Größe | Lizenz / Vermerk | wozu |
|---|---|---|---|---|
| `Weinzierl_2017_DB_3_Audio_Features.zip` (enthält nur `features_TTB.mat`) | https://depositonce.tu-berlin.de/bitstreams/38f856d3-79a1-4e62-8b85-caaf9299c712/download | 166,6 MB | CC0; über der 40-MB-Grenze des Auftrags | Schallleistung **aller 78 Harfentöne** in pp und ff nach dem Verfahren der Quelle — ersetzt meine Stichprobe von fünf Tönen |
| weitere Einzeltöne aus `1_Double_action_harp_modern.zip` | https://depositonce.tu-berlin.de/bitstreams/fdd57102-897e-4090-ace2-6e679f33ff62/download | 3,22 GB gesamt, je WAV 8–35 MB | CC0 | dieselbe Messung für alle Töne mit `harfe_wav.py <ziel> <ton> …` (Einzelabruf geht ohne Freigabe innerhalb der 40-MB-Grenze) |
| OrchideaSOL, Harfe ordinario pp/mf/ff | Ircam Forum (Anmeldung) | ? | Ircam Forum License, Anmeldung nötig | **einzige gefundene Quelle mit drei Stufen** (pp, mf, ff) und rückgerechneten Pegeln |
| Meyer, *Akustik und musikalische Aufführungspraxis*, Abschn. 3.6 Harfe, S. 95 | Buch (Bibliothek/Kauf) | — | urheberrechtlich geschützt | prüfen, ob Meyer Pegel je Stufe für die Harfe nennt |
| Chadefaux u. a. 2013, Acta Acust. 99(6) 986–996 | https://doi.org/10.3813/AAA.918677 | — | Bezahlschranke | Akkordpegel in einem Musikausschnitt mit Dynamikzeichen |

## Was nicht geliefert ist und was die LumiViz-Sitzung selbst prüfen muss

- **Nicht geliefert:** Pegelabstände der Zwischenstufen p, mp, mf, f für die Harfe — nirgends gemessen gefunden.
  Eine Tafel ppp…ff lässt sich aus den gefundenen Daten nur mit einer **eigenen Annahme** über die Verteilung zwischen den
  Extremen bauen; das ist ausdrücklich keine Quelle.
- **Nicht geliefert:** Clark & Luce 1965, Patterson 1974, Meyer S. 95 — nicht gelesen.
- **Zum Abgleich:** pp/ff der TU-Berlin-Daten sind Spielgrenzen. Der Abstand von rund 34 dB ist deshalb **eine Obergrenze**
  für pp → ff einer Partitur, nicht der Wert selbst; die Klaviertafel der Sitzung (pp −18 dB gegen ff) bezieht sich auf
  notierte Stufen. Die VCSL-Messung (f − mf ≈ 9,6 dB) ist mit 34 dB für die Extreme verträglich.
- **Nachprüfen:** (1) die Kalibrierung der WAVs an einem weiteren Ton, z. B. G1 oder A4, mit `harfe_wav.py`;
  (2) ob `features_TTB.mat` die Schallleistung je Note enthält (die Dokumentation S. 4–5 legt es nahe:
  „All features are stored in a Matlab cell array in the folder 3_Features“ [wörtlich, am Bild]);
  (3) die Dissertation Chadefaux 2012 in `cmake/quellen/gezupfte-saite/` auf Akkordpegel im Kapitel zu Gesten.

## Dateien dieses Laufs

- `abrufe/` — alle Rohabrufe, `INDEX.md` mit URL, Zeit, Größe, SHA-256; `abrufe/harfe_wav/` die zehn WAVs und Marken.
- `seiten/` — Seitenbilder (Weinzierl 2018 S. 5–8, Cella 2020 S. 1–3).
- Skripte: `harfe_wav.py` (Abruf + Messung), `harfe_rauschen.py` (Grundgeräusch, Leq), `zip_fern.py` (ZIP per Range),
  `mat5.py` + `harfe_pp_ff.py` + `terz_pp_ff.py` (Direktivitäten, verworfen), `html_liste.py`, `html_kontext.py`,
  `zip_inhalt.py`, `dspace_holen.py` (Fehlversuch), `index_schreiben.py`.
- `harfe_pp_ff_noncentered.csv` — Ergebnis des verworfenen Wegs.
