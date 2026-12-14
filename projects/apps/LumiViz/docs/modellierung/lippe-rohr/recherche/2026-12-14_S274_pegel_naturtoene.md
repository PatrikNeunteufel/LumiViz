# Pegel über die Naturtöne — Alphorn, Naturhorn, Horn (LA1-1 a)

> **Sitzung:** LumiViz S274, Seitensitzung Recherche (LA1-1 a)  
> **Datum:** 2026-12-14  
> **Stand:** nur gelesen

## 0. Frage und Belegkraft

Das Modell des Alphorns (Fis, Naturtöne 2–21, Tasten 42–83) zeigt bei gleicher Stufe 23 LU Gefälle des eingeschwungenen
Pegels vom 4. bis zum 19. Naturton (27 LU mit dem 2.), mit einer Delle (8. Naturton 5 dB über dem 11.). Die Grenze im
Wächter (22 LU, LR21 a) stammt von Posaune und Trompete nach Fletcher & Tarnopolsky 1999 Abb. 1. Gesucht: gemessene
Pegel je Naturton oder je Lage bei gleicher Dynamik am Alphorn oder einem verwandten Naturinstrument, und ob die
Dynamikbreite je Lage belegt ist.

Gesucht in rund 30 min, mit zwei Agenten (WebSearch / WebFetch, nur HTML, kein PDF aus dem Netz) und einem lokalen
Dokument aus der Ablage. **[S]** = auf der Seite bzw. im lokalen PDF gelesen (Netzseiten über die Zusammenfassung des
Abrufwerkzeugs; zitierfähig nur, was in Anführungszeichen steht). **[L]** = im lokalen PDF selbst gelesen (Textebene über
`pdftotext`). **[Z]** = nur Suchergebnis oder Zusammenfassung — **kein Beleg**.

**Ergebnis vorweg:** Für das **Alphorn** ist in der gesuchten Reichweite **kein** gemessener Pegel je Naturton und keine
Dynamikbreite je Lage zu finden. Die nächste und beste Quelle ist ein **Naturhorn** in der reflexionsarmen
TU-Berlin-Datenbank, mit Schallleistung je Ton bei pp und ff. Dessen Zahlen sind **nicht gelesen**: Sie stecken in
einer ZIP-Datei und im PDF von Weinzierl u. a. 2018, beides nicht abgerufen.

## 1. Quellen

### 1.1 TU Berlin, Datenbank reflexionsarmer Einzeltöne — Naturhorn mit pp und ff (beste Spur)

- **Dokumentation**: S. Weinzierl, M. Vorländer, D. Ackermann u. a., DepositOnce, Version 3 vom 2024-02-12. Sie liegt
  lokal unter `…\cmake\quellen\koerper\Weinzierl_et_al_2017_DatabaseAnechoicMicrophoneArrayMeasurements_Documentation_DepositOnce19858.pdf`.
  - **Tab. 1 (gedruckt S. 6) [L]:** „List of modern (m) and historically informed (h) instruments whose individual
    directivities are available in the database in the indicated pitch range for the playing dynamics pianissimo (pp)
    and fortissimo (ff)“. Unter *Brass* stehen „Natural trumpet“, „French horn“, „Natural horn“, „Tenor trombone“,
    „Bass trombone“, „Alto trombone“ und „Tuba“.
  - Die Textebene der Tabelle ist verschoben, die Zuordnung von Name und Umfang daher unsicher. Die arXiv-Fassung
    (Ackermann, Brinkmann, Weinzierl, arXiv 2307.02110v1, Tab. 1 [S]) gibt die Zeilen so wieder:
    - „Natural horn | h | A1–B4 | A1–B4“
    - „French horn | m | D2–F#5 | D2–G5“
    - „Natural trumpet | h | D3–D6 | D3–D6“
- **Schallleistung [L], gedruckt S. 4, Abschnitt 3 „Audio Features“:**
  - „The sound power was calculated according to the enveloping surface method“ nach DIN EN ISO 3745, gemittelt über
    32 Mikrofone im stationären Teil.
  - Bezogen auf „spherical surface areas S1 = 54.63 m2“.
  - Die Features stehen laut Datenstruktur (Abb. 2) in `3 Audio Features.csv`.
- **Lizenz [L], gedruckt S. 2:** „The database is provided under a Creative Commons BY-NC-SA licence“. Als
  Messgröße zum Vergleichen genügt das; eine Weitergabe der Daten ist eine andere Frage.
- **Ältere Fassung [S]** (https://depositonce.tu-berlin.de/handle/11303/6305.2):
  - Dateien `1_Natural_horn_historical.zip`, `1_French_horn_modern.zip`, `1_Natural_trumpet_historical.zip`.
  - `3_Audio_Features.zip` (158,9 MB): https://depositonce.tu-berlin.de/bitstreams/38f856d3-79a1-4e62-8b85-caaf9299c712/download
  - Dazu `0_Documentation_Musical_Instruments.pdf`, darin vermutlich Erbauer, Stimmung und Bogen des Naturhorns [Z].
  - Die Landeseite nennt keine Lizenz [S].
- **Ob jeder Halbton aufgenommen ist, ist offen.** Der Text sagt nur „recordings of single notes within the playable
  range of each instrument“ [S, arXiv]. Am Naturhorn wären Töne zwischen den Naturtönen gestopft, also für den
  Vergleich auszusondern.
- **Warum sie passt:**
  - Ein Naturhorn in F hat den Grundton F1 ≈ 43,7 Hz, das Alphorn in Fis 46,25 Hz: fast dieselbe Reihe.
  - A1–B4 (MIDI 33–71) deckt beim Horn in F etwa die Naturtöne 2–11 ab. Für das Alphorn entspricht das grob den
    Tasten 42–72 (Naturton 2 bis 11).
  - Die Naturtöne 12–21 des Modells bleiben damit ungedeckt.

### 1.2 Weinzierl u. a. 2018 — Schallleistung je Ton bei pp und ff

- **Angabe:** S. Weinzierl, S. Lepa, F. Schultz, E. Detzner, H. von Coler, G. Behler: „Sound power and timbre as cues for
  the dynamic strength of orchestral instruments“, J. Acoust. Soc. Am. 144(3), 2018, 1347–1355, DOI 10.1121/1.5053113.
- **Abstract [S], über die Semantic-Scholar-API:**
  - „the sound power of 40 musical instruments“, „according to ISO 3745“.
  - „Single notes were recorded at the extremes of the dynamic range (pp and ff) over the entire pitch range.“
- **Volltext:** nur als PDF (https://core.ac.uk/download/224999829.pdf), **nicht gelesen**. Lizenz „CC BY“ nur [Z].
  Die Verlagsseite leitete falsch um, core.ac.uk/works antwortete mit 403.
- **Werte für Horn oder Naturhorn je Lage:** offen.

### 1.3 Meyer, *Acoustics and the Performance of Music*, Springer 2009, Kap. 3 (Horn) — nur [Z]

- **Zugang:** Springer leitet auf eine Anmeldung um. Die Sätze unten stammen aus einer Suchzusammenfassung und sind
  **nicht am Buch geprüft**.
- **Dynamikbreite:** „a practically realizable dynamic range of 35–40 dB can be considered as typical for the horn.
  However, for the highest notes a genuine pp can hardly be expected.“
- **Pegel:** „For rapidly performed scales, the horn reaches power levels of 107 dB for ff, while for pp 86 dB are
  produced. For individual notes, the lowest values of 65 dB are reached.“
- **Wenn das so im Buch steht:**
  - Die Dynamikbreite wird zur Höhe hin enger, weil das pp steigt.
  - Bei pp nimmt der Pegel über die Lage also eher zu, bei ff ist er flacher.
  - Eine Zahl je Lage gibt dieser Satz nicht.
- **Einwand [Z]:** Nach Weinzierl 2018 ist Meyers Spanne die vom leisesten pp bis zum lautesten ff über alle Töne, kein
  Maß je Lage.

### 1.4 Clark & Luce 1965 — nur [Z]

- **Angabe:** „Intensities of orchestral instrument scales played at prescribed dynamic markings“, J. AES 13(2), 151.
  Die AES-Seiten antworteten mit 403.
- **Abstract laut Suchzusammenfassung:** mittlere Dynamikbreite der nicht perkussiven Orchesterinstrumente „about
  11 db“ zwischen pp und ff, mittlerer Pegel in 10 m etwa 59 dB.
- **Horn je Lage:** keine Zahlen gefunden. Die Scans der Abbildungen (muwidb, Univ. Wien) sind PDFs, nicht geöffnet.

### 1.5 Patterson 1974, „Musical Dynamics“, Sci. Am. 231(5), 78

- **[S] (Teaser):** „Many performers do not, however, produce the variations composers expect from them“.
- **Hornzahlen:** keine; eine HTML-Fassung der Abbildung nicht gefunden. Hyperphysics nennt nur allgemeine Werte nach
  Backus.

### 1.6 Fletcher & Tarnopolsky 1999 (Trompete) — Stand im Repo

- **Laut Suchzusammenfassung des Abstracts [Z]:**
  - Die Schwelle des Blasdrucks ist etwa proportional zur Frequenz.
  - Je Verdopplung des Drucks gibt es im Wachstumsbereich etwa +15 dB, in der Sättigung etwa +3 dB.
  - Es geht **nur um die Trompete**.
- **Abb. 1:** im Repo bereits ausgewertet (`2026-12-07_S250_herleitung.md` §8.2, §10). Sie ist die Herkunft der 22 LU.

### 1.7 Alphorn

- **arXiv 2607.22823 [S]** (Marcinnò, Froidevaux, Bocchieri, Tenderini, Pot, Deparis): „Can the perfect Swiss alphorn
  be designed? …“
  - Gerechnet werden nur Eingangsimpedanz und Resonanzfrequenzen (Tab. 1/2: f_peak, Abweichung in Cent).
  - Gemessen wird nur die Tonhöhe. **Keine Pegel.**
- **Forum Acusticum 2026, Beitrag 000836:** Titel nicht ermittelt, PDF nicht abgerufen. Ob er Pegel enthält, ist offen:
  https://dael.euracoustics.org/confs/fa2026/data/articles/000836.pdf
- **Sonst nichts gefunden:** zu Kammermann 2020 (Galpin Society Journal, Geschichte und Form), Fehlmann 1994
  (Simulation) und der HKB Bern keine Pegelmessung; die Reichweite war eine Suche.
- **Natur- und Jagdhorn:** in zwei Suchen keine Pegel je Naturton. Zum Brassiness (Campbell, Myers) gibt es nur
  qualitative Aussagen zur spektralen Anreicherung.

## 2. Was die Zahlen nahelegen

- **Keine Zahl in LU** zwischen dem 4. und 19. Naturton lässt sich aus dem Gelesenen ableiten. Es gibt keine gemessene
  Kurve je Naturton am Alphorn, und die einzige passende Messung (TU-Naturhorn) ist nicht gelesen.
- **Richtung [Z]:** Meyers Satz (35–40 dB Breite, in der Höhe kein echtes pp) deutet an, dass am Horn bei pp die hohen
  Töne lauter sind als die tiefen. Das Gefälle über die Lage hinge damit stark an der Stufe: bei pp groß, bei ff klein.
  Clark & Luce (Mittel 11 dB pp–ff über alle Instrumente) sprechen für eine kleinere Breite, als die Notation verspricht.
  Beide sind nicht am Text geprüft.
- **Das Gefälle des Modells:** Ob 23 LU über 3,4 Oktaven bei gleicher Stufe zu viel sind, bleibt offen. Die Grenze von
  22 LU stammt von der Trompete und gilt nicht ohne Weiteres für ein Rohr mit 46 Hz Grundton.
- **Die Delle (8. Naturton 5 dB über dem 11.):** Dazu ist keine Quelle gefunden.
- **Kleinster Schritt zu echten Zahlen:** Die Schallleistung des TU-Naturhorns je Ton bei pp und ff. Grundton und Reihe
  entsprechen fast dem Alphorn, sie deckt allerdings nur die Naturtöne 2–11 ab. Dafür muss Patrik eine der folgenden
  Dateien von Hand nach `LumiViz\dld\` laden:
  - `3_Audio_Features.zip` (158,9 MB, Link in §1.1), Dateiname `TU_depositonce5861v2_3_Audio_Features.zip`. Darin
    vermutlich die Schallleistung als Tabelle, nicht geprüft.
  - oder das PDF Weinzierl u. a. 2018 (https://core.ac.uk/download/224999829.pdf), Dateiname
    `Weinzierl_et_al_2018_SoundPowerDynamicStrength_JASA144.pdf`. Für die Abbildung des Horns.
  - dazu `0_Documentation_Musical_Instruments.pdf` derselben Landeseite, für Bogen und Stimmung des Naturhorns.
  - Wer die Leistung selbst messen will, nimmt `1_Natural_horn_historical.zip` (Einzeltöne mit 32 Mikrofonen;
    Größe nicht gesehen).

## 3. Offen

- Die Werte des TU-Naturhorns je Ton: Steigung über die Naturtöne 2–11 bei pp und bei ff, und die Breite pp–ff je Lage.
- Naturtöne 12–21: Messung an einem Naturinstrument in dieser Lage fehlt, auch am Waldhorn nur bis etwa G5.
- Meyers Sätze am Buch (Kap. 3, Abbildungen zum Dynamikumfang je Lage) prüfen.
- Forum Acusticum 2026 Nr. 000836: Titel und Inhalt.
- Wie die Spieler der TU-Aufnahmen pp und ff festgelegt haben, steht nicht im Text [S].

## 4. Reichweite der Suche

- **Netz (HTML):**
  - arXiv 2307.02110v1 (HTML) und arXiv 2607.22823 (HTML)
  - DepositOnce-Landeseite 11303/6305.2 mit README
  - Semantic-Scholar-API (Abstract Weinzierl 2018)
  - Scientific American (Patterson)
  - Hyperphysics `dba2.html`
  - swissinfo
  - Aalto-Seite zu Pätynen & Lokki 2010 (Horn nicht genannt)
- **Gesperrt oder umgeleitet:** AES-Bibliothek (403), Springer (Anmeldung), core.ac.uk/works (403), ANU-Portal (403),
  Verlagsseite JASA (Fehlumleitung).
- **Nicht abgerufen (PDF):** Weinzierl 2018, Fletcher & Tarnopolsky 1999, Pätynen & Lokki 2010, muwidb-Scans
  Clark & Luce, Forum Acusticum 2026 Nr. 000836.
- **Lokal:** TU-Dokumentation v3, mit `quelle_suchen.py` nach „horn“ und „sound power“ durchsucht, dazu die Seiten 2–7
  mit `pdftotext -layout`.
- **Suchwörter u. a.:**
  - „alphorn sound pressure level harmonics“
  - „natural horn sound level per harmonic“
  - „Clark Luce 1965 intensities … prescribed dynamic markings horn“
  - „Meyer Akustik und musikalische Aufführungspraxis Dynamikumfang Horn“
  - „Weinzierl 2017 database anechoic … natural horn sound power“
- Kein Treffer ist kein Beweis. Insbesondere sind e-rara und Schweizer Hochschulberichte nicht gezielt durchsucht.
