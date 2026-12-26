> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag
> `2026-12-26_bs23_bogenfuehrung_spielweisen` (gestellt in LumiViz S311), Lauf vom 2026-12-26 (claude-opus-5-5).  
> **Unverändert abgelegt in S311** — nur dieser Kopf ist dazugekommen.  
> **Skripte, Seitenbilder, Abruflisten** liegen in der Werkbank unter `ergebnisse/`; die PDFs unter
> `…\cmake\quellen\bogen-saite\`, einige unter anderem Namen (`HERKUNFT.md` dort).
>
> **Gegengelesen in S311:**
>
> - **Evangelista & Freire 2022** S. 6 und S. 10 am Seitenbild: Tab. 1 und 3 stimmen; die Umrechnung in dB nachgerechnet, sie
>   ist dieselbe wie 10 dB je Verdopplung der Lautheit.
> - **Pàmies-Vilà u. a. 2023** S. 2754 am Seitenbild: Bild 5 zeigt die Strichlängen wie beschrieben. Die Größe σ_contact dort
>   (17 bis 35 mm) ist **nicht** der Abstand zum Steg, sondern der kleinste Abstand zweier Linien (Frosch–Spitze gegen
>   Steg–Sattel).
> - **Su u. a. 2022** S. 6 am Seitenbild: die acht Werte stimmen.
> - **Hu u. a. 2025, offene Frage geklärt:** „depth“ ist die **halbe** Auslenkung von Spitze zu Spitze („half of the full
>   peak-to-peak depth“, Textebene).
> - **Lampis u. a. 2024:** Bogenort und Verfahren am Seitenbild (S. 113201-2) stimmen; Kraft und Beschleunigung „commonly used by
>   musicians“ sind eine Angabe der Autoren, keine Messung an Spielern.
> - **Nicht gegengelesen:** Verrel u. a. 2013, das Streichquartett (Wing u. a. 2014), die Händlerangaben. Mick 2025 und Rasch 1979
>   kennt der Bericht nur aus Zusammenfassungen, das ist kein Beleg.

---

# Bericht bs23 — Bogenführung je Stärke außerhalb der Violine, Dämpfer, Pizzicato, Bogenwechsel, Spielweisen, Vibrato, Ensemble

- **Auftrag:** `auftraege/2026-12-26_bs23_bogenfuehrung_spielweisen.md` (Reihe `bogen-saite`, Voraussetzung bs11 — liegt vor)
- **Datum:** 2026-12-26 (zugleich Abrufdatum) · **Modell:** claude-opus-5-5
- **Reichweite:** 20 Websuchen (alle „standard“), 3 Abrufe mit `WebFetch` (1 gelesen, 2 gesperrt), rund 27 Aufrufe mit `curl`
  (davon 3 Kopfabfragen ohne Ablage). Alles roh Gelesene liegt unter `abrufe/` mit `abrufe/INDEX.md` (URL, Abrufzeit,
  Größe, SHA-256), auch die Fehlerseiten. Seitenbilder: `seiten/`. Hilfsskripte: `html_text.py` (HTML → Text, Sätze mit
  Suchbegriff), `index_schreiben.py`.
- **Lokal gelesen:** die Berichte bs01 und bs11 mit Köpfen, `2026-12-26_S311_befund_gleitphasen.md`, §6b von
  `Instrumente_IC_Konzept.md`, `ic/recherche/2026-10-26_spielweisen_steuerung.md` und `…_korpus_daempfer_ensemble.md`
  (dort Belegtes wird unten nicht wiederholt, nur verwiesen); aus `…\cmake\quellen\bogen-saite\` Pàmies-Vilà u. a. 2024
  (ausgewertet, siehe Lücke 1) und `HERKUNFT.md` (keine neuen, von Hand geladenen Dateien für diesen Auftrag).
- **Nicht erreicht:** Acta Acustica (edpsciences) für Evangelista & Freire 2025 — HTTP 403 (`curl`); core.ac.uk 4403402 —
  HTTP 403 (`curl` und `WebFetch`); Cambridge-Repositorium für Mansour, Woodhouse & Scavone 2016 — HTTP 500 (`curl`,
  `/download`), 404 (REST-Adresse), 503 (`WebFetch`); Zenodo-API und Zenodo-Datei für 17207713 — HTTP 403 (`curl`, die
  Seite über `WebFetch` gelesen); QMUL-Server für Chudy, Dixon & Pérez 2013 — Verbindungsabbruch (curl-Fehler 56, zweimal);
  KTH DiVA (nur Skriptseite, kein Suchergebnis); Evangelista 2023 (Dissertation UFMG) — erreichbar, aber 22 592 726 Byte,
  über der 20-MB-Grenze, nicht geladen.

**Marken:** `[wörtlich]` Wortlaut oder Tabellenwert aus der Quelle selbst gelesen; `[Bild]` am Seitenbild geprüft;
`[abgelesen]` aus einer Abbildung (Ablesefehler genannt); `[Werkzeug]` nur aus der Antwort eines Abrufwerkzeugs;
`[nur Zusammenfassung]` aus einer Suchmaschinen-Zusammenfassung; `[eigene Rechnung]`; `[eigene Einschätzung]`.

---

## Kurzbefund

1. **Cello, p gegen mf (ein Spieler, leere Saiten):** mittlere Bogengeschwindigkeit etwa 0,10–0,16 m/s (p) gegen
   0,18–0,25 m/s (mf), also rund das 1,6-Fache — abgelesen aus Pàmies-Vilà u. a. 2023. Abstand zum Steg und Kraft je
   Stärke: **für Cello, Viola und Kontrabass nicht gefunden.** Der Aufsatz von 2024 (lokal) enthält keine Spielwerte je
   Stärke.
2. **Ansatz am Cello:** Lampis u. a. 2024 nennen als „commonly used by musicians“ Bogenkraft 1,15–3,5 N und Beschleunigung
   0,15–3,15 m/s² (G2-Saite, β = 0,0786) — eine Angabe der Autoren, keine Messung an Spielern.
3. **Bogenwechsel am Cello:** Fachspieler wechseln die Richtung zwischen ±50 % der Spitzengeschwindigkeit „in about 150 ms
   on average“, Anfänger in etwa der doppelten Zeit (Verrel u. a. 2013, zehn Fachspieler).
4. **Dämpfer (Violine, ein Instrument):** Lautheit −3,2 dB (Ebenholz 6,44 g), −5,4 dB (Ebenholz Viola-Größe 8,38 g),
   −0,6 bis −1,2 dB (ein Gummidämpfer 1,53 g je Saite), −2,3 bis −3,9 dB (zwei bis vier) — aus den Sone-Werten von
   Evangelista & Freire 2022 [eigene Rechnung]. Masse am Cello: Tourte ~6 g, Gummi-Übungsdämpfer ~66 g (Händlerangaben).
   dB **je Band** und die Arbeit von 2025: nicht erreicht.
5. **Pizzicato am Cello:** T60 der leeren Saiten 4,9 (A) · 6,46 (D) · 4,16 (G) · 8,72 s (C), ein Cello, zehn Zupfer je
   Saite (Su u. a. 2022, arXiv, nicht begutachtet). Zupfstelle, Kraft, Winkel, Finger: nicht gefunden.
6. **Vibrato:** Cello 6,48 ± 0,42 Hz (Aufnahmen) bzw. 5,26 ± 0,28 Hz (TinySOL), Tiefe 3–74 Cent je nach Lage (Hu u. a.
   2025); Kontrabass 5,17 Hz und 19 Cent (Mick 2025, nur über eine Zusammenfassung).
7. **Ensemble:** Streuung der Einsätze im Streichquartett 28,3 bzw. 24,4 ms (Standardabweichung, zwei Quartette, Haydn,
   Tonabstand ≈ 191 ms), mittlerer Vorlauf der ersten Geige 11,7 bzw. 3,2 ms (Wing u. a. 2014). Streuung der Stimmung und
   des Vibratos zwischen Spielern: nicht gefunden.
8. **Spielweisen an Cello und Kontrabass (Tremolo, Spiccato, Col legno, Ponticello, Tasto):** keine Zahlen gefunden; ein
   Datensatz mit Bewegungs- und Tonaufnahmen von sechs Cellisten (Zenodo 17207713, CC BY 4.0) steht in der Ladeliste.

---

## Gelesene PDFs und Seiten (Regel 12)

| Kurz | Autor(en), Jahr, Titel wie auf der ersten Seite | URL | Datei |
|---|---|---|---|
| PV24 | Montserrat Pàmies-Vilà, Alexander Mayer, Ewa Matusiak, Vasileios Chatziioannou (2024): „A method for the reproduction of cello bow kinematics using a robotic arm and motion capture“, Acta Acustica 8, 45 | (lokal) | `…\cmake\quellen\bogen-saite\PamiesVila_etal_2024_CelloBowKinematicsRoboticArm_ActaAcustica.pdf` |
| PV23 | Pàmies-Vilà, Matusiak, Chatziioannou, Mayer (2023): „A cello bowing playback device? Motion capture meets robotic arm“, Forum Acusticum 2023, Turin, S. 2749–2756 (Titel nach der Suchmaschine, Autoren und Seiten am PDF gesehen) | https://dael.euracoustics.org/confs/fa2023/data/articles/000609.pdf | `abrufe/PamiesVila_etal_2023_CelloBowingPlaybackDevice_FA2023.pdf` |
| LMC24 | Alessio Lampis, Alexander Mayer, Vasileios Chatziioannou (2024): „An experimental approach for comparing the influence of cello string type on bowed attack response“, JASA Express Lett. 4, 113201, CC BY | https://pub.mdw.ac.at/pubmdw/publication/50841b67-c7f9-43fa-b05d-8314c1edd2c1/pdf | `abrufe/Lampis_Mayer_Chatziioannou_2024_CelloStringTypeAttack_JASAEL.pdf` |
| LMC24b | Lampis, Mayer, Chatziioannou (2024): „Assessing playability limits of bowed-string transients using experimental measurements“, Acta Acustica 8, 44 (Titel aus den PDF-Metadaten; nur durchsucht) | https://pub.mdw.ac.at/pubmdw/publication/9056290a-503f-411f-82c9-13d16ef757d5/pdf | `abrufe/pubmdw_9056290a.pdf` → Vorschlag `Lampis_Mayer_Chatziioannou_2024_PlayabilityTransients_ActaAcustica.pdf` |
| EF22 | da Silva Evangelista, M. V.; Freire, S. (2022): „Analysis of the influence of different construction factors of violin mutes on their effects: a methodological prospection based on the controlled variation of physical characteristics of the devices“, FIA 2020/22, Florianópolis | https://musica.ufmg.br/sfreire/wp-content/uploads/sites/13/2022/09/marcus-vinicius-freire-fia-2022.pdf | `abrufe/Evangelista_Freire_2022_Surdinas_FIA2022.pdf` |
| SU22 | Li Su, Chen-Chieh Chang, Yu-Ming Lin, Li-Chun Lu, Yi-Wen Liu, Ming-Sian Bai, Chyh-Hong Chern (2022): „Preservation of the harmonic overtones in the violin family beyond Stradivari“, arXiv:2210.08920v1 (nicht begutachtet; ein Mitautor bei „String Bean Ltd.“, deren Zubehör „SB“ untersucht wird) | https://arxiv.org/pdf/2210.08920 | `abrufe/arXiv_2210.08920.pdf` → Vorschlag `Su_etal_2022_CelloPizzicatoT60_arXiv.pdf` |
| HU25 | Hu, Steven; Kim, Sophia H.; Kim, Helena H.; Mackay, Hugo; Heller, Eric J. (2025): „Influence of string register locations on vibratos among violoncellists“, arXiv:2512.18162 (Autoren nach dem IC-Bericht; erste Seite nicht als Bild geprüft) | https://arxiv.org/pdf/2512.18162 | `abrufe/Hu_etal_2025_CelloVibratoRegister_arXiv2512.18162.pdf` |
| VPW13 | Julius Verrel, Steven Pologe, … (2013): „Exploiting biomechanical degrees of freedom for fast and accurate changes in movement direction: coordination underlying quick bow reversals during continuous cello bowing“, Front. Hum. Neurosci., doi 10.3389/fnhum.2013.00157 (HTML) | https://pmc.ncbi.nlm.nih.gov/articles/PMC3636511/ | `abrufe/pmc_PMC3636511.html` |
| VW14 | Julius Verrel, Marjorie Woollacott, … (2014): „Articulated coordination of the right arm underlies control of bow parameters and quick bow reversals in skilled cello bowing“, Front. Psychol., doi 10.3389/fpsyg.2014.00885 (HTML; keine neuen Zahlen) | https://pmc.ncbi.nlm.nih.gov/articles/PMC4137756/ | `abrufe/pmc_PMC4137756.html` |
| W14q | „Optimal feedback correction in string quartet synchronization“ (Wing u. a. 2014, Autorenname nach der Suchmaschine; im gelesenen Text nur Titel) (HTML) | https://pmc.ncbi.nlm.nih.gov/articles/PMC3928944/ | `abrufe/pmc_PMC3928944.html` |
| S09 | Schoonderwaldt, E. (2009): „The player and the bowed string: coordination of bowing parameters in violin and viola performance“, JASA 126(5), 2709–2720 — **nur der PubMed-Abstract** | eutils.ncbi.nlm.nih.gov (PMID 19894847) | `abrufe/pubmed_abstracts_schoonderwaldt.txt` |

---

## Lücke 1 — Bogenparameter je Stärke für Cello, Kontrabass, Viola

**Antwort:** Für das Cello gibt es eine Bogengeschwindigkeit p gegen mf an einem Spieler (≈ 0,10–0,16 gegen 0,18–0,25 m/s)
und einen von Autoren genannten Kraftbereich beim Ansatz (1,15–3,5 N); Abstand zum Steg und Kraft je Stärke fehlen für
alle drei Instrumente.

| Instrument | Größe | Zahl mit Einheit | Messbedingung | Quelle, Seite | Datei | Marke |
|---|---|---|---|---|---|---|
| Cello (4/4) | Übungsfolge | „All strings were played 8 times using half-notes at 100 bpm; once at piano dynamics and once at mezzo-forte dynamics“ | ein Spieler, leere Saiten, Bewegungserfassung | PV23, gedr. S. 2752 | `abrufe/PamiesVila_…_FA2023.pdf` | [wörtlich] (Textebene) |
| Cello | Strichlänge, Frosch-Marker x_F (Spitze–Tal), **p** | 124–186 mm (A3 und D3 größer, G2/C2 kleiner) | wie oben; Strichdauer 1,2 s (Halbe bei 100 bpm) | PV23, Abb. 5 oben, gedr. S. 2754 | dto.; Bild `seiten/PV2023_S6_Fig5oben_300dpi-6.png` | [abgelesen] ±7 mm |
| Cello | dto., **mf** | 214–298 mm | dto. | dto. | dto. | [abgelesen] ±7 mm |
| Cello | mittlere Bogengeschwindigkeit p / mf | ≈ 0,10–0,16 / ≈ 0,18–0,25 m/s (Verhältnis ≈ 1,6) | Strichlänge / 1,2 s; x_F ist die Achse der Roboter-Welt, nicht genau die Bogenachse | aus PV23 Abb. 5 | — | [eigene Rechnung] |
| Cello | schnellste Geschwindigkeitswechsel | „from +200 mm/s to −150 mm/s in vx“ | Übungsfolge oben, Abb. 4 | PV23, gedr. S. 2752–2753 | dto. | [wörtlich] (Textebene) |
| Cello | Geschwindigkeit im Musikstück gegen Übung | „the passage shown in Figure 6 shows values of vx that double those found for the exercises in reference ([29], Fig. 4)“ | ein Spieler, Musikstück auf drei leeren Saiten | PV24, S. 9 | lokal | [wörtlich][Bild] |
| Cello | Ansatz: Kraft, Beschleunigung | „bow forces Fb = 1.15 − 3.5 N and accelerations a = 0.15 − 3.15 ms⁻² commonly used by musicians“ | Bogenroboter auf Monochord, G2-Saiten (vier Typen), Startgeschwindigkeit 0, x_bow 5,5 cm, L 70 cm, β 0,0786 | LMC24, S. 113201-1 und -2 | `abrufe/Lampis_…_JASAEL.pdf`; Bild `seiten/Lampis_Mayer_Chatziioannou_2024_CelloStr_S0002_110dpi.png` | [wörtlich][Bild] — Bereich der Autoren, **keine** Messung an Spielern |
| Violine, Viola | Versuchsplan | „four violin and viola players … détaché playing of notes of three durations (0.2, 2, and 4 s) at three dynamic levels (pp, mf, and f) on all four strings“ | — | S09, Abstract | `abrufe/pubmed_abstracts_schoonderwaldt.txt` | [wörtlich] — Zahlen nur im Volltext, nicht erreicht |

Ablesung PV23 Abb. 5 (Bild bei 300 dpi, Ausschnitt): Gitterlinien der y-Achse bei Pixel 42 (+200 mm), 126 (0), 210 (−200),
294 (−400) — 84 px je 200 mm, also 2,38 mm/px, lineare Achse; Spitzen und Täler auf ±3 px gelesen. Zeitachse 19,8 px/s; ein
Hin-und-Her dauert 46 px ≈ 2,3 s, passt zu zwei Halben bei 100 bpm.

Vergleich mit der Vorlage [eigene Einschätzung]: die Vorlage fährt v_B 0,08 (pp) bis 0,4 m/s (ff) (bs11 §7). Der eine
gemessene Cellist liegt bei p über 0,08 und bei mf unter dem mf-Wert der Vorlage (0,179 m/s nach bs11 §2b) nur knapp. Für
β und Kraft je Stärke bleibt nur die Violine (Askenfelt 1988, bs01). Chudy, Dixon & Pérez 2013 (Cello, Abstand im Mittel
5,89 cm, 16,62 cm/s; IC-Bericht) unterscheiden nach Tempo, nicht nach Stärke; das PDF war nicht erreichbar (curl-Fehler 56).

**Nicht gefunden** (Abstand zum Steg und Kraft je Stärke für Viola, Cello, Kontrabass): Websuchen zu Schoonderwaldt 2009,
Kontrabass-Bogenkraft, Cello-Dynamik, Pàmies-Vilà-Kraft (6 Anfragen); PubMed-Abstracts (keine Zahlen); KTH DiVA
(Skriptseite); avhandlingar.se (in bs01: 403); core.ac.uk 4403402 (403). Guettler zum Kontrabass: keine Arbeit mit Zahlen
gefunden. Zenodo 17207713 laut Auftrag nur die Beschreibung (Lücke 5).

---

## Lücke 2 — Dämpfer (con sordino)

**Antwort:** An einer Violine senkt ein Ebenholzdämpfer die Lautheit um 3,2 dB (6,44 g) bzw. 5,4 dB (8,38 g, Viola-Modell);
Bandwerte in dB und die Arbeit von 2025 sind nicht erreicht.

| Instrument | Dämpfer, Masse | Lautheit (sone) | Pegel gegen ohne [eigene Rechnung] | Quelle, Seite | Marke |
|---|---|---|---|---|---|
| Violine | ohne | 34,18 | 0 | EF22, Tab. 1, S. 6 | [wörtlich][Bild] |
| Violine | Ebenholz klein (Violin-Modell), 6,44 g | 27,33 (−31 % „intensity“) | −3,2 dB | EF22, Tab. 1, S. 6; Masse S. 3 | [wörtlich][Bild] |
| Violine | Ebenholz groß („viola model“), 8,38 g | 23,49 (−46,35 %) | −5,4 dB | dto. | [wörtlich][Bild] |
| Violine | Nachbau des kleinen in Epoxidharz, 6,45 g | 26,30 (−35,26 %) | −3,8 dB | dto. | [wörtlich][Bild] |
| Violine | Gummi-Einlochdämpfer, 1 Stück 1,53 g, auf G · D · A · E | 31,54 · 32,74 · 32,11 · 31,61 | −1,2 · −0,6 · −0,9 · −1,1 dB | EF22, Tab. 3, S. 10 | [wörtlich][Bild] |
| Violine | dto., 2 Stück 3,06 g (sechs Paare) | 26,52–29,21 | −3,7 … −2,3 dB | dto. | [wörtlich][Bild] |
| Violine | dto., 3 Stück 4,59 g | 26,18–27,54 | −3,9 … −3,1 dB | dto. | [wörtlich][Bild] |
| Violine | dto., 4 Stück 6,12 g | 26,39 | −3,7 dB | dto. | [wörtlich][Bild] |
| Violine | Spektrum (nur Worte) | Ebenholz: Energiezunahme „between approximately 196 and 280 Hz“, Verlust „between 400 and 5.000 Hz approximately“; Gummi: „gain over the without mute condition“ zwischen 6.200 und 6.700 Hz | — | EF22, S. 7 und S. 10 | [wörtlich] (Textebene) |
| Cello | Tourte-Einlochdämpfer (Aufführung) | „~ 6 grams“ | — | Händlerseite cellos2go.com/?p=3747, `abrufe/cellos2go_tourte_1hole.html` | [wörtlich], Händlerangabe |
| Cello | „Ultra Rubber Practice Mute“ | „Weight approximately 66 grams.“ | — | cellos2go.com, `abrufe/cellos2go_ultra_practice_mute.html` | [wörtlich], Händlerangabe, Hersteller nicht genannt |
| Violine | Grenze „schwerer“ Übungsdämpfer | > 35 g | — | Evangelista & Freire 2025 | [nur Zusammenfassung] |

Messbedingung EF22: eine Violine, ein Spieler, „eight glissandos per string, with four seconds in duration each“ (S. 4,
Textebene), Mikrofon am Instrument, 48 kHz; Lautheit nach ISO 532-1 (Zwicker) mit MATLAB `acousticLoudness` (S. 6).
Umrechnung [eigene Rechnung]: ΔL = 33,22 · log₁₀(N/N₀) — dieselbe Steigung wie die Formel der Quelle in Fußnote 9, S. 6
(„dBA = 33.22 × log (sones) + 28“, deren Achsenabschnitt bei Differenzen herausfällt); Probe: −3,22 dB entspricht der
Amplitude 0,69, also den „31 %“ der Tabelle. Die Werte gelten für das **Gemisch aller Töne einer Glissando-Folge**, nicht je
Band und nicht je Ton.

Bestand, nicht wiederholt: Elie u. a. 2014 (Violine, ≈ 1 g, −5 … −13 dB in 1–2,5 kHz) und Evangelista u. a. 2020 (1,85 g,
5,70 g, 44,9 g) im IC-Bericht `korpus_daempfer_ensemble.md` §5.

Autoren der Arbeit von 2025: in der Suchmaschine „Evangelista and Freire“ [nur Zusammenfassung]; die erste Seite war nicht
erreichbar (403), also **nicht geprüft**.

**Nicht gefunden:** dB je Band (alle Quellen nur als Grafik oder gesperrt), Dämpfermassen für Viola und Kontrabass beim
Hersteller (eine Suche; Treffer nur Händlerseiten, Wittner-Angaben nicht gefunden), Messungen an Viola, Cello, Kontrabass.

---

## Lücke 3 — Pizzicato

**Antwort:** Gefunden sind nur Abklingzeiten der vier leeren Cello-Saiten an einem Instrument (T60 4,2–8,7 s); Zupfstelle,
Auslenkung, Kraft, Winkel und Fingerbreite fehlen.

| Instrument | Saite | T60 (s), ohne Zubehör „0 SB“ | Messbedingung | Quelle, Seite | Datei | Marke |
|---|---|---|---|---|---|---|
| Cello | A3 · D3 · G2 · C2 | 4,9 · 6,46 · 4,16 · 8,72 | ein Berufscellist („professional cello soloist“), „standard pizzicato technique“, 10 Zupfer je Saite, „intensity 43.3 dB“ Grundgeräusch; T60 aus dem Abfall vom Spitzenwert hochgerechnet | SU22, Abb. 2c, S. 6 (Werte über den Säulen gedruckt); Verfahren S. 4–5, 7 | `abrufe/arXiv_2210.08920.pdf`; Bild `seiten/arXiv_2210_08920_S0006_130dpi.png` | [wörtlich][Bild] |
| Cello | A3 · D3 · G2 · C2 | Anstiegsrate „string reaction rate“ 142 · 68 · 51 · 31 dB/s | dto. | SU22, Abb. 2d | dto. | [wörtlich][Bild], Größe der Quelle nicht weiter geprüft |

Einschränkung [eigene Einschätzung]: nicht begutachtet; das gemessene T60 gilt für den Gesamtpegel im Raum, nicht je Teilton;
das Zubehör der Autorenfirma verlängert T60 „by 29% in average“ (S. 10) — für LumiViz zählt nur „0 SB“. Ob die Messung im
reflexionsarmen Raum lief, steht im Text (S. 7, „In the full anechoic chamber …“), nicht geprüft.

Bestand, nicht wiederholt: Melka 1970 „no tone build-up lasted longer than 4 ms“ (Violine) und Mansour u. a. (Q je Mode am
Cello, Abbildung) im IC-Bericht `spielweisen_steuerung.md` §3.

**Nicht gefunden:** Zupfstelle, Auslenkung, Kraft, Winkel, Fingerbreite für Streicher (Websuche „pizzicato … finger plucking
force displacement angle“: nur Harfe [Chadefaux 2012] und Gitarre); T60 für Violine, Viola, Kontrabass; Mansour, Woodhouse &
Scavone 2016 nicht erreicht (500/404/503).

---

## Lücke 4 — Bogenwechsel und Ansatz

**Antwort:** Fachcellisten kehren die Bogenrichtung (±50 % der Spitzengeschwindigkeit) in rund 150 ms um; Beschleunigungen
beim Ansatz nennen Lampis u. a. als üblich mit 0,15–3,15 m/s² (Cello).

| Instrument | Größe | Zahl | Messbedingung | Quelle, Stelle | Datei | Marke |
|---|---|---|---|---|---|---|
| Cello | Dauer der Umkehr ±50 % der Spitzengeschwindigkeit, Fachspieler | „in about 150 ms on average, while novices took about twice as long“ | 10 Fachspieler, 10 Anfänger; Legato, Striche 0,75 s vorgegeben (gewertet 0,5–1 s); Bewegungserfassung 60 Hz (Berlin 120 Hz, heruntergetastet), Tiefpass 20 Hz | VPW13, Abschnitt Discussion; Methode „Materials and methods“ | `abrufe/pmc_PMC3636511.html` | [wörtlich] (HTML) |
| Cello | Form der Umkehr | Fachspieler: „relatively flat velocity profile before and after the reversal, and a very succinct acceleration peak just before the time of bow reversal“; „a single acceleration peak“ | dto. | VPW13, Results / Discussion | dto. | [wörtlich] (HTML) |
| Cello | Ansatz | Kraft 1,15–3,5 N, Beschleunigung 0,15–3,15 m/s² (Startgeschwindigkeit 0) | siehe Lücke 1 | LMC24, S. 113201-1/-2 | siehe Lücke 1 | [wörtlich][Bild] |
| Violine | Strichwechsel bei Saitenwechsel | „systematic phase lead of bow inclination over bow velocity of about 15°“ | 22 Geiger | Schoonderwaldt & Altenmüller 2014, PLoS One, Abstract | `abrufe/pubmed_abstracts_schoonderwaldt.txt` | [wörtlich] (Abstract) |

Zur Ablesegenauigkeit [eigene Einschätzung]: bei 60 Hz Abtastung ist ein Takt 17 ms; „about 150 ms“ ist ein Mittel über
Spieler, die Abbildung 6F (mit Standardfehler) habe ich nicht abgelesen. Verlauf der **Kraft** beim Bogenwechsel: nicht
gemessen in diesen Arbeiten.

Bestand, nicht wiederholt: Annahmegrenzen 50 und 90 ms (Guettler 2002), Demoucron 2010 (Sautillé, Martelé), Guettler &
Askenfelt 1997 (Spiccato) — bs01 Lücke 3 und IC-Bericht.

**Nicht gefunden:** Demoucron 2015 „The performance of bow changes“ (Suche ohne Volltext); Kraftverlauf beim Wechsel;
Beschleunigung am Tonbeginn für Viola und Kontrabass.

---

## Lücke 5 — Tremolo, Spiccato, Col legno, Ponticello, Tasto an Cello und Kontrabass

**Antwort:** Keine Zahlen gefunden; es gibt einen frei lizenzierten Datensatz mit solchen Techniken am Cello, aus dem man sie
messen könnte.

| Instrument | Fund | Quelle | Marke |
|---|---|---|---|
| Cello | Datensatz „Motion-capture & audio recordings of contemporary bowing techniques on the cello by six experienced cellists“; „Six experienced cellists play contemporary/extended bowing techniques on the four open strings of the cello (without left-hand fingers on the strings) and on other parts of the cello, using either the hair of the bow or the stick of the bow.“ CC BY 4.0, 824,3 MB, veröffentlicht 26.09.2025, Pàmies-Vilà | Zenodo 17207713 (Seite über `WebFetch`; API und ReadMe 403) | [Werkzeug] |

**Nicht gefunden:** Tremolo-Rate in Hz (Websuche; nur Notation), Col legno in Zahlen, β für Ponticello und Tasto am Cello
oder Kontrabass (für die Violine: Askenfelt 1988 S. 28, schon in bs01), Spiccato am Cello oder Kontrabass.

---

## Lücke 6 — Vibrato je Instrument

**Antwort:** Für das Cello liegen Rate mit Streuung und Tiefe abhängig von der Lage vor; der Kontrabass nur über eine
Zusammenfassung; die Viola nur aus dem Bestand (MacLeod 2008, Abstract).

| Instrument | Größe | Zahl | Bedingung | Quelle, Seite | Datei | Marke |
|---|---|---|---|---|---|---|
| Cello | Rate, kommerzielle Aufnahmen | x̄ = 6,475 Hz, s = 0,4192 | 54 Ausschnitte aus Konzertaufnahmen | HU25, S. 22 | `abrufe/Hu_etal_2025_…pdf` | [wörtlich] (Textebene) |
| Cello | Rate, TinySOL | x̄ = 5,261 Hz, s = 0,2770 | 40 Ausschnitte | HU25, S. 22 | dto. | [wörtlich] (Textebene) |
| Cello | „Average Depth of Pitch Variation (cents)“ | ≈ 3–74 Cent; steigt mit der Lage x_c (Anteil der Saitenlänge): Fit kommerziell y = 116(x − 0,112)² + 3,85, TinySOL y = 56(x − 0,054)² − 0,953 | wie oben | HU25, Abb. 3 S. 12, Fits S. 12–13 | dto.; Bilder `seiten/Hu_etal_2025_CelloVibratoRegister_arXiv2_S0012_110dpi.png`, `…S0013…` | Spanne [abgelesen] ±2 Cent, lineare Achse (Gitter 10 Cent); Fits [wörtlich][Bild] |
| Kontrabass | Rate, Breite | 5,17 Hz, 19 Cent (schnelle Stücke 5,35 Hz / 20 Cent, langsame 4,94 Hz / 19 Cent); 40 Studierende, erste, vierte und Daumenlage | Mick, J. P. (2025): „An analysis of double bass vibrato“, String Research Journal 15(1), 55–72 (bibliographisch in HU25, S. 18 [wörtlich]) | [nur Zusammenfassung] |

Offen [eigene Einschätzung]: Ob „depth“ in HU25 halbe oder volle Auslenkung meint, steht auf S. 9 (nicht am Bild geprüft).
Bestand (Violine, Viola: MacLeod 2008/2010, Geringer & Allen 2004; alle [Werkzeug]) im IC-Bericht `spielweisen_steuerung.md`
§1, nicht wiederholt. Streuung für Viola und Kontrabass: nicht gefunden.

---

## Lücke 7 — Ensemble

**Antwort:** Gemessen ist nur die Streuung der Einsätze im Quartett (24–28 ms Standardabweichung); Streuung von Stimmung und
Vibrato zwischen Spielern einer Gruppe ist nicht gefunden.

| Ensemble | Größe | Zahl | Bedingung | Quelle | Datei | Marke |
|---|---|---|---|---|---|---|
| Streichquartett A / B | Standardabweichung der Einsätze von 2. Geige, Bratsche, Cello gegen 1. Geige | 28,3 ms (s.d. 3,2) / 24,4 ms (s.d. 5,1) | 48 Töne, 15 Wiederholungen, Haydn-Ausschnitt, mittlerer Tonabstand 191,5 / 191,8 ms | W14q, Results | `abrufe/pmc_PMC3928944.html` | [wörtlich] (HTML) |
| dto. | mittlerer Versatz gegen die 1. Geige | −11,7 ms (s.d. 3,1) / −3,2 ms (s.d. 1,6), „violin 1 leads“ | dto. | dto. | dto. | [wörtlich] (HTML) |
| dto. | Korrekturverstärkung | Mittel knapp unter 0,25 (optimal 1/N) | Modell erster Ordnung | dto. | dto. | [wörtlich] (HTML) |
| Streichtrio | Streuung der Einsätze | 49 ms bei 79 bpm | Rasch 1979 | Suchmaschine zu Wing u. a. | [nur Zusammenfassung] |

**Nicht gefunden:** Stimmungsstreuung in Cent und Vibrato-Unterschiede zwischen Spielern einer Streichergruppe (eine
Websuche; die Dissertation Tavani, UMD, zu Intonation in Quartetten ergab beim Abruf nur eine HTML-Seite, nicht gelesen).

---

## Gesperrte Dateien (zum Laden von Hand)

| Datei (Vorschlag) | DOI | geprüfte Adresse, Fehler | wozu |
|---|---|---|---|
| `Evangelista_Freire_2025_PracticeMutes_ActaAcustica.pdf` | 10.1051/aacus/2025029 | acta-acustica.edpsciences.org/articles/aacus/pdf/2025/01/aacus250004.pdf — 403 | Lücke 2: dB, Massen > 35 g |
| `Mansour_Woodhouse_Scavone_2016_EnhancedWaveBasedStrings_Part1_AAM.pdf` | (Acta Acustica united with Acustica 102) | repository.cam.ac.uk/bitstreams/7631cfc4-28a3-481a-8ae5-c622615aae96/download — 500 (curl), 503 (WebFetch) | Lücke 3: Saitengüte Cello, Pizzicato |
| `Chudy_Dixon_Perez_2013_CelloBowing_ICA2013.pdf` | — | webspace.eecs.qmul.ac.uk/s.e.dixon/pub/2013/Chudy-Dixon-Perez-ICA2013.pdf — Verbindungsabbruch (curl 56) | Lücke 1: Cello-Werte des Bestands gegenlesen |
| unbekannt (core.ac.uk 4403402) | — | core.ac.uk/download/4403402.pdf — 403 | erscheint bei Suchen zu Bogenparametern; Inhalt nicht gesehen |
| `Schoonderwaldt_2009_PlayerBowedString_JASA.pdf` | 10.1121/1.3203209 | nicht frei gefunden (Websuche, PubMed) | Lücke 1: Viola je Stärke |
| `Schoonderwaldt_2009_MechanicsAcousticsViolinBowing_Diss.pdf` | — (Trita-CSC-A 2008:20, ISBN 9789174152081 [nur Zusammenfassung]) | avhandlingar.se/avhandling/06685f96df/ (bs01: 403); DiVA nur Skriptseite | Lücke 1 |
| `Askenfelt_1989_BowingParametersII_JASA.pdf` | (JASA 86(2), bibliographisch aus PV23 S. 2756) | in diesem Lauf nicht nach einer freien Fassung gesucht (IC-Bericht: keine gefunden) | Lücke 1 (Violine, Abstand/Dynamik) |
| `Mick_2025_DoubleBassVibrato_SRJ.pdf` | String Research Journal 15(1) 55–72 | nicht gesucht nach freier Fassung über die eine Suche hinaus | Lücke 6 |
| `Evangelista_2023_SurdinasViolino_Tese_UFMG.pdf` | — | repositorio.ufmg.br/server/api/core/bitstreams/16f70d0c-f055-46d1-9404-c08357bbf8ee/content — erreichbar, 22 592 726 Byte (über 20 MB, nicht geladen) | Lücke 2: dB je Band vermutlich dort |

## Ladeliste Datensätze (nicht geladen)

| Datensatz | Adresse | Umfang, Größe | Lizenz | wozu |
|---|---|---|---|---|
| Pàmies-Vilà 2025, zeitgenössische Bogentechniken am Cello, sechs Cellisten | https://zenodo.org/records/17207713 | 824,3 MB (6 ZIP je Spieler, Partitur, ReadMe, CSV) | CC BY 4.0 [Werkzeug] | Lücke 5: Raten, Orte, Col legno; Lücke 1: Geschwindigkeit je Spieler |
| Pàmies-Vilà u. a. 2024, Bewegungs- und Tondaten zum Roboterbogen | https://doi.org/10.5281/zenodo.10696680 | nicht gesehen | „Creative Commons Attribution 4.0 International“ (PV24, S. 13) [wörtlich] | Lücke 1: Geschwindigkeit eines Cellisten |

---

## Liste der Abweichungen und Grenzen (Regel 9, 3, 10)

- PV23: Geschwindigkeit aus Strichlänge/Strichdauer, nicht aus der Kurve v_x (Abb. 4 nur für einen Ausschnitt); x_F ist
  eine Achse der Roboter-Welt, die Bogenachse steht leicht schräg — die wahre Geschwindigkeit liegt eher etwas höher.
- EF22: Lautheit des ganzen Glissando-Gemischs einer Violine; die dB-Werte sind meine Umrechnung der Sone-Spalte.
- SU22: T60 als hochgerechneter Gesamtpegel, ein Cello, nicht begutachtet, Interessenbindung (Zubehör der Autorenfirma).
- HU25: Spanne der Tiefe aus Abb. 3 abgelesen; Definition von „depth“ nicht geprüft.
- VPW13 und W14q als HTML gelesen; Zahlen aus dem Fließtext, Abbildungen nicht abgelesen.
- Mick 2025 und Rasch 1979 nur über Suchmaschinen-Zusammenfassungen.

## Was nicht geliefert ist — und was die LumiViz-Sitzung prüfen sollte

1. **Abstand zum Steg und Kraft je Stärke für Viola, Cello, Kontrabass:** nicht geliefert. Wege: Schoonderwaldt 2009
   (JASA, Viola) von Hand laden; Zenodo 17207713 und 10696680 (Cello, CC BY) selbst auswerten — für die Kraft taugen sie
   nicht (nur Bewegung und Ton), für Geschwindigkeit und Abstand wohl.
2. **Dämpfer in dB je Band und Massen je Instrument beim Hersteller:** nicht geliefert; Evangelista & Freire 2025 von Hand
   laden; die Dissertation 2023 (22,6 MB) braucht eine Freigabe über 20 MB.
3. **Pizzicato:** Zupfstelle, Kraft, Winkel, Finger nicht geliefert; T60 nur Cello und nur eine Quelle mit Vorbehalt.
4. **Kontrabass:** in keiner Lücke ein gemessener Wert außer dem Vibrato aus zweiter Hand.
5. **Nachprüfen:** die abgelesenen Strichlängen aus PV23 Abb. 5 (Bild liegt unter `seiten/`); die Lautheitstabellen EF22
   S. 6 und S. 10 (Bilder liegen bei); ob HU25 „depth“ als halbe oder volle Auslenkung meint (S. 9); die Autorenzeile von
   W14q und HU25 an der ersten Seite.
6. Benennung für die Ablage: `pubmdw_9056290a.pdf` → `Lampis_Mayer_Chatziioannou_2024_PlayabilityTransients_ActaAcustica.pdf`,
   `arXiv_2210.08920.pdf` → `Su_etal_2022_CelloPizzicatoT60_arXiv.pdf`; die Dateien mit 403/404 in `abrufe/` sind
   Fehlerseiten (siehe `INDEX.md`).
