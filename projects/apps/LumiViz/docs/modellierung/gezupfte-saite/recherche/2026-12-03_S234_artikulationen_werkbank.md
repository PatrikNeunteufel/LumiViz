> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-03_39_artikulationen_zupfinstrumente` (gestellt in LumiViz S234 nach ZG1 a, ZG4 a, WA1 a), 1 Segment: 2026-12-03 20:46–21:02, claude-opus-5-5, 148 Runden, success, 7.43 USD; Status `fertig`.  
> **Unverändert abgelegt in S234** — nur dieser Kopf ist dazugekommen. Hilfsskripte und Liste der Abrufe liegen im Ordner gleichen Namens, die neuen PDFs unter `…\cmake\quellen\gezupfte-saite\`.
>
> **Gegengelesen in S234** (Lee 2024 PDF-S. 3 und Mores 2021 S. 1 am Seitenbild):
> - **Lee 2024, Tabelle der Saitenlage — stimmt** (Saite 1–6 low / medium / high 2,8 / 2,9 / 3,1 … 3,4 / 3,7 / 4,0 mm), ebenso der Wortlaut zur Geometrie („in proportion to that at the 12th position“).
> - **Mores 2021, Spalten — die Zuordnung des Berichts stimmt:** unter „action“ stehen 2–4 mm, unter „HSaT“ 6–13 mm; der Kopf ist gegen die Werte versetzt. Die Zeilen g24–g26 sind vertauscht (6,5 / 2,3; 8,3 / 3; 8,3 / 3,3), der Bericht lässt sie aus. Die Gitarre des LumiViz-Körpers (g34, Contreras 1971) steht mit 3,8 mm am 12. Bund und 10,2 mm am Steg in `mores_lage.py`; S. 2 habe ich dafür nicht am Bild nachgelesen.
> - **Nicht gegengelesen:** Scherrer 2013 S. 49–66, Perez-Carrillo 2019, Heijink & Meulenbroek 2002, Wiertlewski & Hayward 2012, die Lehrtexte zu Laute und Oud, die Zenodo-Einträge.
>
> **Folgen für LumiViz (S234, zur Entscheidung):**
> - **Saitenlage belegt:** damit ist h beim Hammer-on und Tapping eine Größe des Instruments. Aus Lee („0,2 mm über dem 1. Bund, wenn am 2. gegriffen“) folgt der Sattel 0,41 mm über der Bundebene (eigene Rechnung: 0,2 / 0,486).
> - **Tempo des Fingers, Auslenkung beim Pull-off, Lage der dämpfenden Hand, Liegedauer beim Flageolett, Verlust an der Fingerkuppe: nicht belegt.** Sie bleiben angepasste Werte oder Annahmen (Messfall S136 für Legato; ZG7 a mit 20–60 mm).
> - **Up gegen Down:** an der Oud gilt der Abschlag als lauter und schärfer (Lehrtext, ohne Zahl), an der Laute liegen Daumen und Mittelfinger auf den schweren Zeiten; für die Gitarre nichts. Der Kipppunkt von ZG6 a tritt nicht ein, eine Zahl je Instrument gibt es nicht.
> - **Pizzicato:** Pujol (über Scherrer 2013 S. 54) unterscheidet die Auflage auf den Saiten nahe am Steg vom *pizzicato ouvert* auf dem Steg selbst — in Worten, ohne Maß; der Kipppunkt von ZG7 a (schmale Auflage am Stegsattel) ist damit nicht belegt.

# Bericht — Artikulationen an Gitarre, Laute und Oud

> **Auftrag:** `auftraege/2026-12-03_39_artikulationen_zupfinstrumente.md`  
> **Datum:** 2026-12-03  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 27 Websuchen (Standard und erweitert), 29 rohe Abrufe mit Ablage unter `abrufe/` (Liste in
> `abrufe/INDEX.md`; zwei davon sind nur Fehlerseiten von Dartmouth, siehe unten). 14 lokale PDFs aus
> `cmake/quellen/gezupfte-saite/` und 6 abgelegte PDFs mit `pdftotext` nach `txt/` umgesetzt (Seitenmarken
> `=== PDF-Seite n ===`) und durchsucht; 5 Seiten als Bild gegengeprüft (`seiten/`; Mores S. 3 nur abgelegt). **Nicht erreicht:** mikeouds.com
> (Name lässt sich nicht auflösen, drei Versuche), cs.dartmouth.edu (Robinson- und Besard-Abschriften: „This system is
> currently unavailable“), Galliano-Lautenseiten auf irfu.cea.fr (404), Erkut u. a. AES-Preprint 5114 und Evangelista &
> Eckerholm 2010 (beide hinter Bezahlschranke, nicht versucht), Lundberg *Historical Lute Construction* (Buch, nur über
> ein Zitat in der Lute-Liste).

Der Auftrag ist klar. Abweichung im Werkzeug: `pdf_suche.py` brauchte für die Dissertation von Scherrer über zwei Minuten
und wurde abgebrochen; stattdessen `zu_text.py` (eigenes kleines Skript, `pdftotext -layout` je Seite mit Marke) und
`Grep`. Die gedruckten Seiten sind am Seitenbild bestimmt (Scherrer: gedruckte Seite = PDF-Seite − 33, geprüft an
PDF-S. 58 = S. 25).

Vorberichte, auf denen dieser aufbaut (nicht wiederholt): S134 (Palm mute, Up/Down, Tapping, Flageolett an E-Gitarren,
Bilbao/Torin 2014 „velocity 3 m/s“), S136 (Hammer-on/Pull-off, Mitsou 2023, Su 2019, Laurson 2001 S. 47), S229
(Laurson 2001 Abb. 8, Pizzicato).

## Gelesene Dokumente

| Kurz | Autor(en), Jahr, Titel wie auf der ersten Seite | URL | Datei |
|---|---|---|---|
| Mores21 | R. Mores, 2021, „List of guitars measured“ (Compiled by Robert Mores, Hamburg, March 2021) | Zenodo 4604576 | lokal `quellen/gezupfte-saite/Mores_2021_ListOfGuitarsPhysicalMeasures_ArchiveGuitars_Zenodo4604576.pdf` |
| Lee24 | Garrett Lee, luthier, 2024, „Handbook of Guitar Mechanics — Supplement for the CGC Summer School, June 2024“ | https://classicalguitarcorner.com/wp-content/uploads/Handbook-of-Guitar-Mechanics.pdf | `abrufe/Handbook_GuitarMechanics_ClassicalGuitarCorner.pdf` |
| Scherrer13 | B. Scherrer, 2013, Dissertation McGill (Angle of release, klassische Gitarre) | lokal | `quellen/gezupfte-saite/Scherrer_2013_AngleOfRelease_Diss_McGill.pdf` |
| PC19 | A. Perez-Carrillo, 2019, „Finger-String Interaction Analysis in Guitar Playing With Optical Motion Capture“, Frontiers in Computer Science (10.3389/fcomp.2019.00008) | https://repositori.upf.edu/server/api/core/bitstreams/d353f353-eb80-49ef-af49-4c7afbcf344a/content | `abrufe/PerezCarrillo_2019_FingerStringMocap_FrontComp.pdf` |
| EE08 | G. Evangelista, F. Eckerholm, 2008, „The PluckSynth touch string“, DAFx-08 | https://dafx.de/paper-archive/2008/papers/dafx08_39.pdf | `abrufe/Evangelista_Eckerholm_2008_PluckSynthTouchString_DAFx08.pdf` |
| WH12 | M. Wiertlewski, V. Hayward, 2012, „Transducer for mechanical impedance testing over a wide frequency range“, Rev. Sci. Instrum. 83, 025001 (Fassung der Autoren) | https://mwiertlewski.github.io/pdf/pub/2012-MW-VH-RSI.pdf | `abrufe/Wiertlewski_Hayward_2012_ImpedanceTransducer_RSI83.pdf` |
| SYY14 | L. Su, L.-F. Yu, Y.-H. Yang, 2014, „Sparse cepstral and phase codes for guitar playing technique classification“, ISMIR 2014 | https://archives.ismir.net/ismir2014/paper/000213.pdf | `abrufe/Su_Yu_Yang_2014_GuitarPlayingTechniques_ISMIR.pdf` |
| HM02 | H. Heijink, R. G. J. Meulenbroek, 2002, „On the complexity of classical guitar playing: functional adaptations to task constraints“, J. Motor Behavior 34(4) | https://www.socsci.ru.nl/meulenbroek/Publications/Heijink%20en%20Meulenbroek%202002.pdf | `abrufe/Heijink_Meulenbroek_2002_ComplexityClassicalGuitar_JMB34.pdf` |
| Zoll775, Laur01, Pak05, Bil14, Bil24, Ducc26 | lokal, wie in S134/S136/S229 | — | `quellen/gezupfte-saite/…` |

Titelzeile SYY14: aus der Textebene nicht ganz gelesen, Titel nach dem ISMIR-Archiv — **die Sitzung prüft ihn an S. 1.**

Webseiten (HTML, mit Wortlaut zitiert, alle unter `abrufe/`): Mottola „Tables of Typical Guitar Action Values“
(`mottola_action_tables.html`), Classical Guitar Academy „Classical Guitar Action Explained“ (`cga_action_explained.html`),
Vorreiter „Lute Neck Reset“ (`vorreiter_p629.html`), Lute-Liste, A. Hind 11.05.2008 mit Lundberg-Zitat
(`lutelist_msg24436.html`), M. Shepherd „Frets – Double vs Single“ (`luteshop_frets_double_single.html`) und
„Right-hand technique“ (`luteshop_rhtechnique.html`), T. Witmer, Research Catalogue, Kap. 3
(`researchcatalogue_rh_historical.html`), oud.gr „Technical construction of Oud“ (`oudgr_technical_construction.html`),
Aydin-Tutak-Werkstatt / handmadeinstrument.com (`handmadeinstrument_oud_setup.html`), Madinter Bunddraht
(`madinter_fretwire_2_50.html`), D. Niedt zwei Seiten zu Flageoletts (`niedt_*.html`), arabinstruments.com
(`arabinstruments_plucking.html`), oudforguitarists.com (`oudforguitarists_10ways.html`), Zenodo-API je Datensatz
(`zenodo_*.json`), NIME 2025 (`nime2025_49_egipt.html`).

---

## Lücke 1 — Saitenlage

| Quelle | Stelle | Wert | Instrument, Saite | Art | Marke |
|---|---|---|---|---|---|
| Mores21 | S. 1–2, Spalte „action“; Legende S. 3 | Lage am 12. Bund, „measured at the lower e-string“: **Median 2,8 mm**, P10 2,2, P90 3,8, Spanne 1,9–4,3 mm (n = 50) | 50 klassische Gitarren 1803–2018 (Museen, Werkstätten) | **Messung je Instrument** | [wörtlich] Tabellenwerte am Seitenbild geprüft; Statistik [eigene Rechnung] `mores_lage.py` |
| Mores21 | dto., Spalte „HSaT“ | Höhe der Saite über der Decke am Steg („from top plate to the lower bound of the string“): **Median 8,6 mm**, P10 7,1, P90 11,1, Spanne 5,6–13 mm | dto. | Messung | wie oben |
| Mores21 | dto., nur Baujahr ≥ 1950 (n = 32) | 12. Bund Median 2,73 mm (P10 2,41, P90 3,80); Steg Median 8,45 mm | dto. | Messung | [eigene Rechnung] |
| Lee24 | PDF-S. 3, Tabelle „Some typical action settings“ | 12. Bund, low/medium/high: Saite 1: 2,8/2,9/3,1 mm; 2: 3,1/3,2/3,3; 3: 3,2/3,3/3,5; 4: 3,3/3,5/3,8; 5: 3,4/3,6/3,9; **6: 3,4/3,7/4,0 mm** | klassische Gitarre, je Saite | Regel eines Gitarrenbauers | [wörtlich], am Seitenbild geprüft (`seiten/Handbook_GuitarMechanics_ClassicalGuitar_S0003_80dpi.png`) |
| Lee24 | PDF-S. 3 | „the action at other positions along the string will be in proportion to that at the 12th position“; „can feel a change of 0.2 mm. A change of 0.5 mm is considered very large.“ | klassisch | Regel | [wörtlich], am Seitenbild |
| Lee24 | PDF-S. 7 | „The gap for the 6th string is approximately 0.2 mm for most players“ — Abstand Saite/1. Bund, wenn die Saite am 2. Bund gegriffen ist (Prüfung des Sattels) | klassisch, 6. Saite | Regel | [wörtlich] |
| Lee24 | PDF-S. 4 | „changing the action height a desired distance at the 12th fret requires the luthier to add or remove twice that distance to the height of the saddle“ | klassisch | Regel | [wörtlich] |
| Mottola | HTML, Tabelle „Classical Guitar“ | 12. Bund, low E / high E: low 0.125″/0.095″ (3,18/2,41 mm); medium 0.155″/0.125″ (3,94/3,18 mm); high 0.185″/0.155″ (4,70/3,94 mm); je Saite „0.006″ inc.“ (0,15 mm) | klassisch, Bass/Diskant | Regel (Lehrbuchautor) | [wörtlich]; mm [eigene Rechnung] |
| CGA | HTML, „examples from guitars in its studio“ | Low E / High E: Picado Model 53 4/3 mm; Carillo Estudio 3,5/3; Bernabe M‑20 4,25/3,5; Keefe 3/2,5; Henderson-Smith 4,5/3,75; Ramirez 4/3 mm | 6 klassische Gitarren | Messung im Laden, „not targets to copy“ | [wörtlich] |
| Madinter | HTML, Fretwire Bar 2.50 mm 18 % | „Crown width: 0.098” (2.49mm) / Crown height: 0.046” (1.19mm) / Fret height: 0.116” (2.95mm)“; Tabelle: Kronenhöhe der Profile 0,58–1,47 mm | Bunddraht (nicht als „klassisch“ ausgewiesen) | Herstellerangabe | [wörtlich] |
| Suchzusammenfassung | Thomann, Presto, Amplified Parts | Bunddraht für klassische Gitarre 2,0 × 2,8 mm; Kronenhöhe 1,0 mm bei 2,0 mm Breite | klassisch | Herstellerangabe | [nur Zusammenfassung] |
| Lundberg (über Lute-Liste) | `lutelist_msg24436.html`, Zitat aus *Historical Lute Construction* | Darmbünde Renaissancelaute: „Fret 1 1.00mm / Fret 2 0.90mm / Fret 3- 0.85mm / Fret 4 0,82mm / Fret 5- 0.79mm / Fret 6- 0.76mm / Fret 7- 0.73mm / Fret 8- 0.70mm“; „very high action, that is, if the height of the strings above the fingerboard at the neck/body join is, for example, in the vicinity of 5mm“ | Laute, Bünde 1–8 | Regel des Baus | [wörtlich] im Forenzitat — **Buch selbst nicht gelesen** |
| Dowland 1610 (über Shepherd) | `luteshop_frets_double_single.html` | „let the two first frets neerest the head … be of the size if your countertenor, then the third and fourth … great meanes: the fift and sixt … small meanes: and all the rest sized with trebles“; Shepherd: „perhaps about .75mm … about .60mm … about .50mm … about .40mm“ | Laute | historische Regel; mm Schätzung Shepherds | [wörtlich] |
| Shepherd | dto. | „If the nut is high, thicker frets will be needed, but the height of the strings over the frets will be the same.“ | Laute | Regel | [wörtlich] |
| Vorreiter | `vorreiter_p629.html` | „A recommended string action for lute is considered to be **2.8mm on the treble side, and 4.5mm on the bass side**“; „String action is measured at the 9th fret“; eingegangene Laute 4,3/5,5 mm („dramatically higher than the norm“) | Laute, Diskant/Bass | Regel einer Werkstatt + Messung an einem Instrument | [wörtlich] |
| Aydin-Tutak-Werkstatt | `handmadeinstrument_oud_setup.html` | „1.0 mm at the nut“; „3.5 - 4.0 mm at the end of the fingerboard (body joint)“ — Abstand Saite/Griffbrett | Oud | Regel einer Werkstatt | [wörtlich] |
| oud.gr | `oudgr_technical_construction.html` | „the distance of the strings from the soundboard should not be more than 3 mm’s at the point where the neck is connected to the body“; „4-5 mm“ teuer zu beheben | Oud | Regel | [wörtlich] |
| Mike's Oud Forums | Suche | Sattel 0,3–0,5 mm; Halsansatz 2,0–2,5 / 2,5–4,5 / 3–5 mm (verschiedene Schreiber) | Oud | Forum | [nur Zusammenfassung] — Seite nicht erreichbar |

**Höhe über einem beliebigen Bund** [eigene Rechnung, Geometrie nach Lee24 PDF-S. 3–4]: Liegen die Bundoberkanten in einer
Ebene und läuft die Saite geradlinig vom Sattel (Abstand c über dem 1. Bund) zum Steg, ist die Höhe über Bund n
h_n ≈ c + (h₁₂ − c)·x_n/(L/2), x_n = L(1 − 2^(−n/12)). Mit h₁₂ = 2,8 mm (Mores-Median) und c = 0,3 mm: h₅ ≈ 1,55 mm,
h₇ ≈ 1,96 mm, h₁₂ = 2,8 mm. Für einen Hammer-on von Bund m auf Bund n zählt die Höhe der Linie Bund m → Steg über Bund n:
h ≈ (h₁₂ − c)·(x_n − x_m)/(L/2) (ohne Halskrümmung); von Bund 5 auf 7: ≈ 0,4 mm. c ist **nicht belegt** (Lee24 nennt
0,2 mm nur bei gegriffenem 2. Bund). Halskrümmung („relief“, Lee24 PDF-S. 9: „between 0.2-0.5 mm deviation from a dead-straight fingerboard“) nicht
eingerechnet.

**Antwort:** Klassische Gitarre am 12. Bund gemessen 1,9–4,3 mm, Median 2,8 mm an 50 Instrumenten (Mores21), Regeln
2,4–3,2 mm Diskant und 3,2–4,7 mm Bass; Laute 2,8 mm Diskant / 4,5 mm Bass am 9. Bund (Regel), Darmbünde 1,00 → 0,70 mm
(Lundberg); Oud 1,0 mm am Sattel und 3–4 mm am Halsansatz (zwei Werkstattregeln).

**Nicht gefunden:** Courtnall, Romanillos, Bogdanovich, Cumpiano & Natelson, van Edwards, Lute-Society-Pläne, Hankey,
Türünz im Volltext (Bücher; Suchen trafen nur Foren und Läden); Höhe der Saite am 1. Bund ohne Greifen (klassisch);
Bundhöhe ausdrücklich für klassische Gitarren mit Kronenhöhe; Saitenlage der Laute am Sattel; Oud-Messungen an
Instrumenten. Suchwege: Websuche „classical guitar string action height 12th fret …“, „lute gut frets diameter action …
Lundberg“, „lute action height … neck joint“, „oud string action height …“, „oud setup string height neck joint …“,
„classical guitar fret wire dimensions …“; lokal Mores21, Ducc26 (nur Mensuren), Woodhouse 2012/2017 (nichts).
**Achtung:** Mores schreibt „lower e-string“ — ob die tiefe (6.) oder die beim Spielen unten liegende hohe (1.) Saite
gemeint ist, steht nicht da; der Median 2,8 mm passt zu Lee24 Saite 1 (2,8–3,1 mm), nicht zu Saite 6 (3,4–4,0 mm)
[eigene Einschätzung]. Die Kopfzeile der Tabelle ist gegen die Legende um eine Zeile versetzt (Legende: „WSH … action at
the 12th fret“, im Kopf steht die Spalte mit 2–4 mm unter „action“) — die Zuordnung oben folgt den Werten.

## Lücke 2 — Finger der linken Hand beim Hammer-on, Pull-off und Tapping

| Quelle | Stelle | Wert | Instrument | Marke |
|---|---|---|---|---|
| Scherrer13 | PDF-S. 85 = S. 52 | Hammer-on: „A possible by-product … soft, short-lived and out-of-tune note … due to the vibration of the string portion between the nut and the stopping finger, … a bi-tone“; Pull-off: „very distinct, soft sound: it usually lacks the transient ‚thud‘ noise of normally plucked tones, since the excitation happens far away from the bridge“ | klassische Gitarre | [wörtlich] |
| HM02 | PDF-S. 6, Abb. 2 | Aufsetzen der Greiffinger mit OptoTrak bei 100 Hz gemessen („impact … where the acceleration was half of its local maximum“); Abb. 2D zeigt die Geschwindigkeit ohne Zahlenachse | klassisch, 6 Berufsgitarristen, 5 Töne/s | [wörtlich]; **keine Geschwindigkeit in m/s** |
| HM02 | PDF-S. 7 | Zeitstreuung der linken Hand „between 18 and 24 ms (9% and 12% of 200 ms)“ | dto. | [wörtlich] |
| EE08 | Textebene | Finger als „damped spring-mass system, defined by a mass M, a spring stiffness K and a damping coefficient R“, zeitlich veränderlich; Finger-am-Bund-Knoten für „tapping“ — **keine Zahlenwerte** | Modell | [wörtlich] |
| Bil24 | Textebene | Finger mit konstanter Kraft 0,9 N „similar to a finger tap sound“ (schon in S134) | Modell | [wörtlich] |
| Suchzusammenfassung | Frontiers in Psychology 2016 (Klarinettenstudie) | Gitarristen drücken mit „30–50 N“ | Gitarre | [nur Zusammenfassung] — Originalstudie nicht gesehen |
| Suchzusammenfassung | JHSS-Artikel E-Gitarre | Fingermasse 25 g, Bundsteifigkeit 589 N/m in einer Kraftschätzung | E-Gitarre | [nur Zusammenfassung] |

**Datensätze (Ladeliste, nichts geladen):**

| Datensatz | Signalweg | Instrument | Techniken | Lizenz | Größe | Adresse | Marke |
|---|---|---|---|---|---|---|---|
| GPT (Su, Yu, Yang 2014) | „We directly line-in the guitar to recording interface“ (PreSonus AudioBox USB); danach in Cubase auf „7 different guitar tones“ (Verzerrung, Hall, Delay, Chorus) | ESP MII, Seymour Duncan | normal, muting, vibrato, pull-off, hammer-on, sliding, bending; Hammer/Pull nur Halbton, Clips 0,6 s; 6 580 Clips | **nicht gefunden** | nicht genannt | http://mac.citi.sinica.edu.tw/ (Fußnote 2) | [wörtlich] SYY14 S. 2 |
| GOAT (Loth u. a. 2025) | „high-quality direct input audio recordings“, dazu Verstärker-Augmentierung | E-Gitarren, mehrere Spieler | Tabulatur mit „numerous playing techniques“ (Liste nicht gelesen) | CC BY 4.0 | 5,9 h DI, 29,5 h augmentiert | Zenodo 17706552 / 17811453 (beide enthalten nur das PDF; **Audioadresse nicht gefunden**) | [wörtlich] Zenodo-API |
| Guitar-TECHS (Pedroza u. a. 2025) | DI, Mikrofon am Verstärker, Ego- und Exo-Stereomikrofon | E-Gitarren, 3 Spieler | „Vibrato, harmonics, bendings, palm mute, pinch harmonics“ — **kein Hammer-on/Pull-off** | CC BY 4.0 | 4,13 GB, 9 ZIP | https://zenodo.org/records/14963133 | [wörtlich] Zenodo-API |
| EG-IPT (Fiorini u. a. 2025) | 5 Mikrofone am Verstärker + „DI BSS Audio AR-133 DI Box“; 96 kHz/24 bit | Gibson SG Standard 2005 | 19 Techniken (Liste nicht erreicht) | CC BY 4.0 | 23,76 GB, 1 ZIP | https://zenodo.org/records/15205644 | [wörtlich] Zenodo-API |
| aGPTset | — | — | — | — | — | **nicht gefunden** | — |
| Mitsou 2023, IDMT-SMT-Guitar | siehe S134/S136 | | | | | | |

**Antwort:** Tempo des Fingers, Zeit bis zum Bund, Kraft beim Aufschlag und die Auslenkung beim Pull-off sind in keiner
erreichten Quelle gemessen; es gibt nur Modellwerte (5 g, 3 m/s, 0,9 N) und die qualitative Beschreibung bei Scherrer13.
Ein sauberes DI-Signal mit Hammer-on und Pull-off steckt im GPT-Datensatz (Su u. a. 2014) vor den Effekten — ob die
unbearbeitete Fassung mitgeliefert wird, ist nicht geklärt.

**Nicht gefunden:** v des Fingers (m/s), Kraftsensoren im Griffbrett mit Werten beim Hammer-on (nur JHU-Sensorfeld als
Verfahren, [nur Zusammenfassung]), Pegel/Spektrum gebundener Töne gegen angeschlagene an sauberem Signal, Erkut u. a.
2000 (AES 5114, gesperrt), Cuzzucoli & Lombardo 1999, Bilbao & Torin 2015 (nicht gesucht über S136 hinaus). Suchwege:
„hammer-on finger velocity measurement guitar …“ (erweitert), „guitar fretting force measurement …“, „Erkut … 5114“,
„Heijink Meulenbroek …“ (gelesen: keine Zahlen), lokal Scherrer13, Laur01, Bil14, Bil24, EE08.

## Lücke 3 — Anschlagrichtung

### (a) Klassische Gitarre

| Quelle | Stelle | Wert | Marke |
|---|---|---|---|
| Scherrer13 (nach Pavlidou 1997, Fig. 6.21) | PDF-S. 58 = S. 25, Tab. 2.1 | Auslenkung bei 16 cm vom Steg: **„soft“ h = 0,8 × 10⁻³ m, „strong“ h = 4 × 10⁻³ m**; Neigung am Steg 5 × 10⁻³ bzw. 25 × 10⁻³ | [wörtlich], am Seitenbild geprüft (`seiten/Scherrer_2013_…_S0058_100dpi.png`) |
| Scherrer13 | PDF-S. 82 = S. 49 | „players will tend to displace the string more significantly from its rest position when producing loud sounds“; „Most often, the string is pushed toward the top plate rather than away from it“ | [wörtlich] |
| Scherrer13 | PDF-S. 95–96 = S. 62–63, Abb. 3.12 (nach Pavlidou 1997, Fig. 6.18) | Rest stroke (apoyando) „strong, full sound“, free stroke (tirando) „the most used in practice“; „labels of two extreme points on a continuum“; die AOR beider sind in Abb. 3.12 gezeichnet, **ohne Zahl im Text** | [wörtlich] |
| Scherrer13 | PDF-S. 94–95 = S. 61–62 (nach Townsend 1996) | umsponnene Saiten (IV–VI) „as perpendicularly as possible“ anschlagen, Diskantsaiten „with less of an angle (< 90°)“ — Winkel des Anschlags (AOA), nicht der Ablösung | [wörtlich] |
| Scherrer13 | PDF-S. 97 = S. 64 | steifer Finger → „more vertical excitation“, gebeugtes Mittelglied → „more horizontal“ | [wörtlich] |
| Scherrer13 | PDF-S. 99 = S. 66 | „extreme tirando (with very small AOR) when plucking very close to the bridge“ | [wörtlich] |
| PC19 | Textebene Abschn. 5 | Ablösewinkel aus Bewegungsmessung: „only the release angle is relevant in the production of the sound“; Winkel X‑Z „almost negligible“ — **keine Zahlen je Finger** | [wörtlich] |
| Niedt | `niedt_harmonics_louder.html` | Flageoletts mit dem Finger statt dem Daumen; künstliche mit „a“, „not the thumb“ — Hörversuch, keine Messung | [wörtlich] |

**Daumen (p) gegen Finger (i, m, a):** Winkel und Stärke im Vergleich **nicht gefunden**. Scherrer13 ordnet Ablösewinkel
und Anschlagart, aber nicht dem Daumen gegen die Finger zu.

### (b) Plektrum und Risha

| Quelle | Stelle | Wert | Marke |
|---|---|---|---|
| arabinstruments.com | `arabinstruments_plucking.html` | Risha „held between the fingers … with around 1cm protruding“; „downstrokes tend to produce more volume and a sharper ‚attack‘“; traditionell „an eagle's feather“ | [wörtlich] |
| oudforguitarists.com | `oudforguitarists_10ways.html` | „shorten the length that sticks out … You can play harder and stronger“; „Persian Style“: schmalere Risha „good for strong downstrokes“ | [wörtlich] |
| Zoll-1.5, Freire18, Barb14 | S134 | Ab-/Aufschlag beim Strum, Zahl der Saiten | siehe S134 |
| Suchzusammenfassung | Forum Troy Grady, T. Andress | Aufschlag „thinner“, Abschlag „richer“ (Erzählung) | [nur Zusammenfassung] |

### (c) Laute

| Quelle | Stelle | Wortlaut | Marke |
|---|---|---|---|
| Le Roy 1574 (über Witmer, Research Catalogue) | Fn. 22: S. 65–66 | „to strike dounewardes with the thombe, and upwardes with the fingers“ | [wörtlich] im Zitat |
| Robinson 1603 (dto.) | Fn. 21: S. B ij | „striking them with the thumb behind the fingers“, Übung „downward and upward“ | [wörtlich] im Zitat |
| Stobäus-Hs. um 1619 (dto., nach Eastwell 2012) | Fn. 23–25 | Daumen außen: „it sounds purer, sharper, and brighter, the other sounds quite rotten and muffled“ | [wörtlich] im Zitat |
| Besard/R. Dowland 1610 (dto.) | Fn. 27 | „they which have a short Thombe may imitate those which strike the strings with the Thombe under the other fingers, which though it be nothing so elegant, yet to them it will be more easie“ | [wörtlich] im Zitat |
| M. Shepherd | `luteshop_rhtechnique.html` | „The thumb and middle finger play on strong beats, the index finger weak beats.“ | [wörtlich] |

**Antwort:** Für die klassische Gitarre sind die Auslenkung (0,8 mm leise bis 4 mm laut, 16 cm vom Steg) und der
qualitative Unterschied apoyando/tirando belegt, nicht aber Winkel oder Stärke von Daumen gegen Finger. An der Oud gilt
der Abschlag als lauter und schärfer (Lehrtext, ohne Zahl). An der Laute liegen Daumen und Mittelfinger auf den
schweren Zählzeiten; eine Aussage, dass der Daumen stärker sei, wurde im Wortlaut nicht gefunden.

**Nicht gefunden:** gemessene Ablösewinkel je Finger (Pavlidou 1997 nicht im Volltext; Taylor 1978, Migneco & Kim 2011,
Cuzzucoli & Lombardo 1999 nicht erreicht); Länge und Werkstoff der Risha als Maß (außer „1cm protruding“); Pegel Ab
gegen Auf am Plektrum; Poulton, Lundgren. Suchwege: „classical guitar plucking measurement high-speed camera …“
(erweitert), „oud risha downstroke upstroke …“, „plectrum downstroke upstroke spectral difference …“ (erweitert),
„Robinson 1603 … thumb forefinger“; Dartmouth-Abschriften nicht erreichbar.

## Lücke 4 — Dämpfen mit der Hand am Steg (Nylon, Darm)

| Quelle | Stelle | Wert | Marke |
|---|---|---|---|
| Scherrer13 (nach Pujol 1983) | PDF-S. 87 = S. 54 | „in the normal pizzicato … one places the pad of the plucking hand on all the strings; in the pizzicato étouffé, the pad … is placed on a few strings close to the string being plucked; in the pizzicato ouvert, the pad of the plucking hand sits directly on the bridge, not on the vibrating portion of the strings“ | [wörtlich] |
| Scherrer13 (nach Schneider 1985) | PDF-S. 88 = S. 55 | Dämpfen nach dem Anschlag: Wirkung „close to a cut-off frequency sweep on a low-pass filter“; Hand nahe dem Steg auf der Decke dämpft die Decke | [wörtlich] |
| Scherrer13 (nach Schneider 1985) | PDF-S. 86 = S. 53 | Pizzicato der linken Hand: auf dem Bund statt daneben drücken (Tárrega) | [wörtlich] |
| Laur01 | S. 47, Abb. 8 | siehe S229 (Korrektur dort: 1. Teilton ≈ 18 dB/s, 2. ≈ 50 dB/s, 3. ≈ 160 dB/s) | [abgelesen] (S229) |

**Antwort:** Wo die Hand liegt, ist nur in Worten belegt (auf den Saiten nahe dem Steg; beim *pizzicato ouvert* auf dem
Steg selbst); Abstand und Breite in mm sowie Abklingen je Teilton an Nylon- oder Darmsaiten fand ich nur bei Laurson
2001 (ein Ton, Abb. 8).

**Nicht gefunden:** Abstand der Hand vom Steg in mm an Nylon/Darm; Pegel des gedämpften Anschlags gegen normal; Laute
und Oud; Stahlsaiten-Akustikgitarre mit Abstand und Abklingen (nur Lehrtexte und eine Dissertation zur E-Gitarre,
[nur Zusammenfassung]). Suchwege: „palm muting measurement acoustic guitar decay … nylon pizzicato“ (erweitert), „Erkut
classical guitar damping regimes …“; AES 5114 (Abstract: „damping regimes“, [nur Zusammenfassung]) gesperrt.

## Lücke 5 — Flageolett an der klassischen Gitarre

| Quelle | Stelle | Wortlaut | Marke |
|---|---|---|---|
| Niedt | `niedt_tech_tip_harmonics.html` | „pluck a few inches from the bridge“; „after you pluck the string, lift the finger off the string“; „if you leave the finger on the string too long, you're going to mute the nice harmonic“ | [wörtlich] |
| Niedt | dto., künstliche Flageoletts | „lightly touch the string at the nodal point with the right-hand index finger … pluck the string with the ‚a‘ finger or thumb … A split second after you pluck the string, lift the index finger off the string. If you lift the index finger too soon, you will hear the open string, not a harmonic.“ | [wörtlich] |
| Niedt | `niedt_harmonics_louder.html` | „Pluck natural harmonics about halfway between the soundhole and the bridge“; „Playing halfway between the soundhole and the bridge does not apply to artificial harmonics“; „Too strong of an attack only produces more percussive noise“ — Hörversuch eines Lehrers | [wörtlich] |
| Scherrer13 | PDF-S. 87 = S. 54 | künstliche Flageoletts: „the index is used to damp the string at a given position and the ring finger is used to pluck“; Zupfort „limited to the range of comfortable extension between the index and the ring finger“ | [wörtlich] |
| Pak05 | S. 4 | Modell: Finger „damped in the middle after 0.3 seconds“ (Beispiel des Modells, keine Messung) | [wörtlich] |

**Antwort:** Zupfort für natürliche Flageoletts „etwa halbwegs zwischen Schallloch und Steg“ bzw. „a few inches from the
bridge“, Finger „a split second“ nach dem Zupfen abheben — beides Lehrregel ohne Zahl; Pegel gegen die leere Saite an
der klassischen Gitarre nicht gefunden.

**Nicht gefunden:** Liegedauer in ms; Abstand Berührung/Zupf beim künstlichen Flageolett in mm (nur „Spannweite
Zeigefinger–Ringfinger“); Pegel. Suchwege: „classical guitar natural harmonics left finger lift … measurement“
(erweitert); lokal Pak05, Laur01, Scherrer13, Traube 2004 (Grep „harmonic … touch“ ohne Treffer zur Frage).

## Lücke 6 — Saite an einer Fingerkuppe

| Quelle | Stelle | Wert | Marke |
|---|---|---|---|
| WH12 | PDF-S. 6, Abb. 11 | Fingerkuppe, Normalkraft 0,6 N, Auslenkung „of the order of one millimeter“: Re(Z) ≈ 1,2 N·s/m bei 20 Hz, ≈ 0,8–0,9 N·s/m von 100 bis 500 Hz; \|Z\| ≈ 4 N·s/m bei 20 Hz; „behaved essentially like a spring, up to a frequency of 100 Hz. Damping … dominated above 150 Hz. The apparent mass … 0.2 g“; „the impedance varied according to the testing conditions“ | Text [wörtlich]; Zahlen [abgelesen] an `seiten/Wiertlewski_Hayward_2012_ImpedanceTransd_S0006_130dpi.png`, lineare Achse, Raster 2 N·s/m, Genauigkeit ≈ ±0,3 N·s/m |
| WH12 | dto. | Steifigkeit aus Im(Z) ≈ −3,8 N·s/m bei 20 Hz: k ≈ 3,8·2π·20 ≈ **0,5 kN/m** | [eigene Rechnung] |
| Woodhouse (JASA-Tutorial, über Suche) | — | am Finger könne die Saite „roll“, wichtiger als an einer Stegkerbe | [nur Zusammenfassung] |
| GitHub-Projekt Violin-Synthesizer | — | gegriffenes Pizzicato, Grundton „−91“ und „−56“ dB/s in der Aufnahme (Iowa-Aufnahmen) | [nur Zusammenfassung], keine Veröffentlichung |
| IRCAM, Demoucron 2009 (über Suche) | — | „decay times … much longer with an open string than with a fingered one“ | [nur Zusammenfassung] |
| Zoll775 | S. 7-84 | Kapodaster/Hand am Hals: „acts mainly as an additional damper, and it reduces the decay times especially in the high-frequency range“ (Strat, mit Bund) | [wörtlich] |

**Einordnung** [eigene Rechnung, nur Größenordnung]: Wellenwiderstand der hohen Nylonsaite Z₀ = √(T·μ) mit
d = 0,71 mm, ρ = 1140 kg/m³ (μ = 0,45 g/m), L = 0,65 m, f = 329,6 Hz → T ≈ 83 N, Z₀ ≈ 0,19 N·s/m. Ein Ende, das nur
aus dem Widerstand R ≈ 1 N·s/m bestünde, reflektierte r = (Z₀ − R)/(Z₀ + R) ≈ −0,68, also ≈ −3,4 dB je Reflexion.
Das ist **kein** Modell des gegriffenen Endes — dort drückt der Finger die Saite mit mehreren Newton auf Griffbrett
oder Bund (WH12 misst bei 0,6 N senkrecht zur Haut, die Saite bewegt sich aber quer), Werte sind Annahmen,
Saitendaten nicht aus einer Quelle dieses Laufs.

**Antwort:** Ein Verlust oder eine Abklingzeit gegriffener gegen leere Saiten an Oud, bundlosen Instrumenten oder beim
Pizzicato wurde nicht in einer lesbaren Messung gefunden; belegt ist nur die Impedanz einer Fingerkuppe allein
(≈ 1 N·s/m Widerstand, ≈ 0,5 kN/m Feder bei 0,6 N, WH12).

**Nicht gefunden:** Messung offen/gegriffen an Oud, Fretless, Geige/Cello-Pizzicato; Gleitverlust. Suchwege: „decay time
stopped string finger versus open string violin pizzicato …“ (erweitert), „‚stopped‘ string ‚finger‘ termination losses
… JASA“ (erweitert), „fingertip mechanical impedance … N s/m“, Wiertlewski-Liste; lokal Zoll775, Pak05, Bil14, Woodhouse
2017 (Grep ohne Treffer).

---

## Am Ende, je Größe

| Größe | belegt? | Wert und Quelle |
|---|---|---|
| **h je Instrument** | **belegt** (Gitarre gemessen, Laute und Oud als Regel) | Klassische Gitarre am 12. Bund Median 2,8 mm (1,9–4,3; n = 50; Mores21), Regel 2,8–4,0 mm je Saite (Lee24), Sattelabstand 0,2 mm (Lee24); Höhe über einem Bund nach h_n-Formel oben (eigene Rechnung, c nicht belegt). Laute 2,8 mm Diskant / 4,5 mm Bass am 9. Bund (Vorreiter), Darmbünde 1,00 → 0,70 mm (Lundberg, über Zitat). Oud 1,0 mm am Sattel, 3,5–4,0 mm am Halsansatz (Aydin Tutak), ≤ 3 mm (oud.gr). Bunddraht Kronenhöhe 1,19 mm (Madinter, nicht als klassisch ausgewiesen). |
| **v des Fingers** | **nicht belegt** | nur Modellwert 3 m/s (Bilbao & Torin 2014); Heijink & Meulenbroek 2002 messen das Aufsetzen, nennen keine Geschwindigkeit |
| **Auslenkung beim Pull-off** | **nicht belegt** | nur qualitativ: „soft“, ohne „thud“ (Scherrer13 S. 52) |
| **Winkel und Stärke Up gegen Down** | **nicht belegt** als Zahl | Gitarre: Auslenkung 0,8 mm leise / 4 mm laut (Pavlidou über Scherrer13 Tab. 2.1), apoyando/tirando nur qualitativ; Oud: Abschlag „more volume and a sharper attack“ (Lehrtext); Laute: Daumen und Mittelfinger auf schwere Zeiten (Shepherd) |
| **Lage der dämpfenden Hand** | **nicht belegt** in mm für Nylon/Darm | nur Worte (Pujol über Scherrer13 S. 54: auf allen Saiten / auf einigen nahe der gezupften / auf dem Steg); E-Gitarre 40 mm aus eigener Messung (S134) |
| **Liegedauer beim Flageolett** | **nicht belegt** | „a split second“ (Niedt, Lehrtext); Zupfort „halfway between the soundhole and the bridge“ |
| **Verlust an der Fingerkuppe** | **nicht belegt** für eine Saite | Fingerkuppe allein: Re(Z) ≈ 1 N·s/m, k ≈ 0,5 kN/m bei 0,6 N (WH12, abgelesen/eigene Rechnung) |

## Was nicht geliefert ist und was die LumiViz-Sitzung prüfen muss

- **Nicht geliefert:** Lundberg, Courtnall, Romanillos, Cumpiano & Natelson im Volltext (Bücher); Pavlidou 1997 (Rest/Free
  mit Winkelzahl); Erkut u. a. 2000 (gesperrt); Cuzzucoli & Lombardo 1999 (Fingerwerte des Modells; nicht erreicht);
  Liste der 19 EG-IPT-Techniken; Audioadresse von GOAT; Lizenz des GPT-Datensatzes; aGPTset.
- **Prüfen:** (1) Mores21 „lower e-string“ — welche Saite? Eine Rückfrage beim Verfasser oder die Datei `Method` /
  `Comments` desselben Zenodo-Eintrags (lokal vorhanden, in diesem Lauf nicht gelesen) könnte es klären. (2) Lee24
  ist ein Begleitheft eines Gitarrenbauers, keine Messung. (3) Titel von SYY14 an S. 1. (4) Die h_n-Formel setzt einen geraden
  Hals voraus; mit Halskrümmung 0,2–0,5 mm (Lee24) ändert sich h über den mittleren Bünden um bis zu diesen Betrag.
  (5) Die Abbildung WH12 ist eine einzelne Messung an einem Finger; die Autoren schreiben selbst, die Impedanz „varied
  according to the testing conditions“.
- Die Dartmouth-Dateien `dartmouth_robinson_hand.html` und `dartmouth_varietie_besard.html` unter `abrufe/` sind
  Fehlerseiten, keine Quellen.
- Werkzeuge dieses Laufs: `hole.py` (Abruf mit Ablage und INDEX), `zu_text.py`, `zenodo.py`, `mores_lage.py`; Texte
  unter `txt/`, Seitenbilder unter `seiten/`.
