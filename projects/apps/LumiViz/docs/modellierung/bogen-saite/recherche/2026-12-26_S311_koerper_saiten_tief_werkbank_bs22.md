> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag
> `2026-12-26_bs22_koerper_saiten_tief` (gestellt in LumiViz S311), Lauf vom 2026-12-26 (claude-opus-5-5).  
> **Unverändert abgelegt in S311** — nur dieser Kopf ist dazugekommen.  
> **Skripte, Seitenbilder, Abruflisten** liegen in der Werkbank unter `ergebnisse/`; die PDFs unter
> `…\cmake\quellen\bogen-saite\`, einige unter anderem Namen (`HERKUNFT.md` dort).
>
> **Gegengelesen in S311:**
>
> - **Guettler u. a. 2008** am Seitenbild (PDF-S. 3 und 7): Achsen und Kurvenverlauf stimmen, Spitze bei 94 Hz knapp −18 dB.
>   **Die Lesart 10·log₁₀ hält:** Bild 1 derselben Arbeit schreibt „1000 kg/s (30 dB)“; als Masse gelesen gibt das 8 kg bei
>   20 Hz und 16 kg bei 100 Hz, mit 20·log wären es 0,25 und 0,16 kg. Damit ist die Kontrabass-Stärke der Vorlage bei T1
>   3,3-mal zu groß.
> - **Inácio u. a. 2004** S. 292 am Seitenbild: stimmt (196 Hz, ζ 0,7 %, 0,16 s/kg, Kraft an der A-Ecke, Aufnehmer an der
>   C-Ecke).
> - **Percival 2013** S. 76 und S. 81 am Seitenbild: Werte stimmen. **Berichtigung:** Nach der Bildunterschrift zu Tab. 3.5
>   sind einige r₁₀ nicht gemessen, sondern nach Gl. (3.10) geschätzt; welche, steht nicht dort. Gl. (3.9) und der Satz
>   darunter bestätigen r_n als Abklingrate der Amplitude. **Beide Tabellen enthalten auch fünf Violinen**, im Bericht nicht
>   übertragen: B in 10⁻⁵ E 4,46–5,13, A 16,01–25,19, D 22,59–45,96, G 19,48–37,25; r₁ in 1/s E 2,8–3,7, A 1,7–2,5, D 1,0–1,7,
>   G 0,4–1,0.
> - **Lampis u. a. 2024** S. 113201-2 am Seitenbild, Tab. 1 in der Textebene: stimmt.
> - **Zum Widerspruch bei der Biegesteife:** Drei Messungen an starren Enden (Mansour 2016 Tab. 2.1, Lampis 2024, Galluzzo 2017)
>   geben für die Cellosaiten B = 29 bis 98 · 10⁻⁶, Percival am Instrument bei der A-Saite das 1,5-Fache, bei D, G und C das 2-
>   bis 8-Fache. Als Eigenschaft der Saite zählen die Messungen an starren Enden; entschieden wird in 36-4.
> - **Nachtrag S316 zu Lücke 4:** Mansour 2016, hier nur für die Saiten ausgewertet, misst in §2.3.4 (Abb. 2.13, 2.20) die ganze
>   Stegadmittanz eines Cellos kalibriert, 90 Hz bis 7 kHz; daraus der Körper nach BO13 a
>   ([Bericht](../2026-12-27_S316_koerper_cello.md)).
> - **Nachtrag S317 zu §1d (Viola):** Abb. 4 von Maestre u. a. 2013 ist eine Vektorgrafik mit Betrag, Phase und Kohärenz; der fehlende Bezug
>   ist 1 s/kg, geprüft an Violine und Cello derselben Abbildung. Daraus der Körper nach BO15 a
>   ([Bericht](../2026-12-28_S317_koerper_viola.md)).
> - **Nachtrag S317 zu §1a und §1b (Kontrabass):** die Lesart 10·log₁₀ bei Guettler Abb. 7 ist bewiesen (Phase aus dem Betrag gerechnet), die Phase ist die der
>   Impedanz. Die Achse bei Rau 2023 ist dB re 1 s/kg mit 20·log; die Rohdaten sind veröffentlicht und geladen
>   ([Bericht](../2026-12-28_S317_koerper_kontrabass.md)).
> - **Nicht gegengelesen:** Rau 2023, Brown 2004, Desvages 2018, Pantelić 2017, Schleske, Guettler Bild 8 und Tab. 1, die
>   Güten aus Bild 7.

---

# Bericht bs22: Korpus und Saiten von Viola, Cello und Kontrabass in Zahlen

- **Auftrag:** `auftraege/2026-12-26_bs22_koerper_saiten_tief.md` (Reihe `bogen-saite`, Voraussetzung bs11 liegt vor)
- **Datum:** 2026-12-26 (zugleich Abrufdatum aller Quellen) · **Modell:** claude-opus-5-5
- **Reichweite:** 18 Websuchen (eine davon „extended“), 1 Versuch mit `WebFetch` (IOA, 404), 48 rohe Abrufe (3 mit `curl`,
  45 mit `hol.py` über Python): 12 PDFs (9 ausgewertet, 1 Fehlgriff, 2 nicht ausgewertet), dazu Webseiten, vier Bilder,
  eine Wayback-CDX-Liste; der Rest sind Fehler- oder Weiterleitungsseiten (wiederholte Abrufe unter gleichem Namen
  überschreiben die Datei, `INDEX_lauf.md` führt jeden Abruf). Alles liegt unter `abrufe/` mit `abrufe/INDEX.md` (Datei, Bytes, SHA-256,
  URL) und `abrufe/INDEX_lauf.md` (Abrufzeit, Status). Seitenbilder unter `seiten/`, eigene Rechnungen als Skripte im
  Ergebnisordner (`ablesen_guettler2.py`, `ablesen_rau2.py`, `biegesteife.py`, `percival_q.py`).
- **Nicht erreicht:** Cambridge-Repositorium (HTTP 500/503 bei drei Versuchen über den Lauf verteilt), core.ac.uk (403),
  Southampton ePrints (401), TU Darmstadt (403), IOA-Server direkt (404 für alle Proceedings; drei davon über das Internet
  Archive gelesen), Forum Acusticum 2026 (404), McGill eScholarship (leitet ohne PDF weiter). Liste mit DOI am Ende.
- **Zuerst gelesen:** bs01 und bs11 mit Köpfen, `2026-12-26_S311_befund_gleitphasen.md`, §6b von
  `Instrumente_IC_Konzept.md`, `ic/quellen.md`, `ic/modell.md`; lokal Maestre u. a. 2013 (`…\quellen\bogen-saite\`).
  Was dort belegt ist (Zhang & Woodhouse 2014 Tab. II, Askenfelt 1982 nur relativ, G1-Bänder, Thomastik-Züge), steht
  hier nicht noch einmal.

**Marken:** `[wörtlich]` Wortlaut oder Tabellenwert selbst gelesen; `[Bild]` am Seitenbild geprüft; `[abgelesen]` aus
einer Kurve abgelesen, mit Fehler; `[Werkzeug]` nur aus der Antwort eines Abrufwerkzeugs; `[nur Zusammenfassung]` nur
aus einer Suchzusammenfassung; `[eigene Rechnung]`, `[eigene Einschätzung]`.

Der Auftrag ist klar. Eine Einschränkung vorweg: Die einzige absolute Stegmobilität eines Kontrabasses (Guettler u. a.
2008) trägt die Achse „dB, 10log₁₀ (0 dB = 1,0 s/kg)“. Ob damit 10·log₁₀|Y| gemeint ist, entscheidet über einen Faktor 8
im Betrag. Die Gründe für 10·log stehen in Lücke 1.

---

## Gelesene PDFs (Regel 12)

| Kurz | Autor(en), Jahr, Titel wie auf der ersten Seite | URL | Datei unter `abrufe/` |
|---|---|---|---|
| GBA08 | K Guettler, A Buen, A Askenfelt: „An in-depth analysis of the double bass-stage floor contact“, Proceedings of the Institute of Acoustics Vol. 30 Pt. 3, 2008 (Fußzeile) | web.archive.org/web/2022id_/https://www.ioa.org.uk/system/files/proceedings/k_guettler_a_buen_a_askenfelt_an_in-depth_analysis_of_the_double_bass-stage_floor_contact.pdf | `Guettler_Buen_Askenfelt_IOA_DoubleBassFloor.pdf` |
| IAW04 | O Inácio, J Antunes, M C M Wrigth [sic]: „On the violin family string/body dynamical coupling“, Proc. IOA Vol. 26 Pt. 2, 2004, S. 291 ff. | web.archive.org/web/2024id_/https://www.ioa.org.uk/system/files/proceedings/o_inacio_j_antunes_mcm_wright_on_the_violin_family_string-body_dynamical_coupling.pdf | `Inacio_Antunes_Wright_IOA_StringBodyCoupling.pdf` |
| RSA23 | Mark Rau, Julius O. Smith, Jonathan S. Abel: „A comparison of modal parameter extraction methods when applied to measurements of stringed instruments“, Forum Acusticum 2023, S. 2425 ff., DOI 10.61782/fa.2023.0418, CC BY 3.0 (S. 1) | dael.euracoustics.org/confs/fa2023/data/articles/000418.pdf | `FA2023_000418.pdf` (Doppel von `…\quellen\koerper\Rau_Smith_Abel_2023_ModalParameterExtraction_FA2023.pdf`) |
| B04 | Andrew William Brown: „Acoustical Studies on the Flat-backed and Round-backed Double Bass“, Dissertation, Universität für Musik und darstellende Kunst Wien, April 2004 | web.archive.org/web/2022id_/https://doublebassblog.org/downloads/2004_Brown_WEB_Dissertation.pdf (direkt: 404) | `Brown_2004_FlatRoundBackedDoubleBass_Diss.pdf` |
| LMC24 | Alessio Lampis, Alexander Mayer, Vasileios Chatziioannou: „An experimental approach for comparing the influence of cello string type on bowed attack response“, JASA Express Letters 4(11), 113201 (2024), CC BY (S. 1) | pub.mdw.ac.at/pubmdw/publication/50841b67-c7f9-43fa-b05d-8314c1edd2c1/pdf | `Lampis_Mayer_Chatziioannou_2024_CelloStringAttack_JASAEL.pdf` |
| P13 | Graham K. Percival: „Physical modelling meets machine learning: performing music with a virtual string ensemble“, PhD, University of Glasgow, 2013 (laut Literaturliste Desvages und Repositorium; Titelblatt nicht gelesen) | theses.gla.ac.uk/4253/1/2013percivalphd.pdf | `Percival_2013_PhysicalModellingMeetsML_PhD_Glasgow.pdf` |
| D18 | Charlotte G. M. Desvages: „Physical Modelling of the Bowed String and Applications to Sound Synthesis“, PhD, University of Edinburgh, 2018 | era.ed.ac.uk/bitstreams/339a88bd-99b0-4a6d-b0f4-3dff86a836b2/download | `Desvages_2018_PhD_Edinburgh.pdf` |
| ZW14i | A Zhang, J Woodhouse: „Motion of the cello bridge“, Proc. IOA Vol. 36 Pt. 3, 2014, S. 304–311 — **keine Admittanzwerte**, nur Drehpunkt des Stegs | web.archive.org/web/2022id_/https://www.ioa.org.uk/system/files/proceedings/a_zhang_j_woodhouse_motion_of_the_cello_bridge.pdf | `Zhang_Woodhouse_2014_IOA_MotionCelloBridge.pdf` |
| PA17 | Filip Pantelić: „Analiza korelacije između mehaničkih i akustičkih osobina kontrabasa“, doktorska disertacija, Univerzitet u Beogradu, Elektrotehnički fakultet, 2017 | phaidrabg.bg.ac.rs/open/o:17244 | `Pantelic_2017_KorrelacijaKontrabas_Diss_Beograd.pdf` |
| MSS13 | Maestre, Scavone, Smith 2013 (lokal, siehe bs01) | — | `…\quellen\bogen-saite\Maestre_…_SMAC2013.pdf` |
| — | Houssay & Fouilhé 2015, „Modal analysis of violoncello tailpieces …“, Vienna Talk 2015 — Saitenhalter, **nicht ausgewertet** | viennatalk2015.mdw.ac.at/proceedings/ViennaTalk2015_submission_61.pdf | `ViennaTalk2015_sub61.pdf` |
| — | Archives of Acoustics, Content/104462 (Saitenhalter des Cellos, Fouilhé u. a. laut Suche) — **nicht ausgewertet** | journals.pan.pl//Content/104462/PDF/03_paper.pdf | `pan_03_paper_tailpiece.pdf` |
| — | Helmut Fleischer: „Dead spots of electric basses I. Structural Vibrations“, UniBw München, Heft 2/99 — **Fehlgriff** (E-Bass) | unibw.de/…/1999_2_Basses_I.%20Vibrations.pdf | `unibw_1999_2_Basses_I_Vibrations.pdf` |

Webseiten: Schleske, „Sound analysis – method“ (Wayback-Kopie vom 2024-07-12, `schleske_method_wayback.html`), dazu
vier Abbildungen als Miniaturen (`schleske_*.jpg/.gif`); Maestre, Begleitseite SMAC 2013 (`ccrma_esteban_adm_smac13.html`,
nur Klangbeispiele, keine Daten).

---

## Lücke 1 — Stegadmittanz mit Bezug

**Antwort:** Für den **Kontrabass** gibt es jetzt eine absolute Stegmobilität (GBA08, 5-Saiter, 20–500 Hz). Für das
**Cello** gibt es eine absolute Transfermobilität mit Zahlen im Text (IAW04) und eine weitere Kurve ohne genannten
Bezug (RSA23). Für die **Viola** gibt es nur die Kurve von MSS13 ohne genannten Bezug, darunter keine Zahl.

### 1a Kontrabass — Guettler, Buen & Askenfelt 2008, Abb. 7 (S. 43 der Proceedings, PDF-S. 7)

Messung [wörtlich, PDF-S. 6, Bild]: „the instrument's bridge impedance was found by use of a force hammer and
accelerometer on the low-string side of the bridge“; „the bridge mobility of the 5-string bass was measured in BwH
[Berwald Hall] under four different conditions“: (1) auf dem nachgiebigen Bodenteil, (2) auf dem alten Felsboden,
(3) auf einer Sperrholzplatte über dickem Schaumstoff, (4) liegend auf Schaumstoff, Stachel frei. Die Richtung der
Anregung am Steg nennt der Text nicht. Fußnote: Kurve 2 ist gerechnet, nicht gemessen.

**Achse:** „Mobility [dB, 10log₁₀] (0 dB = 1.0 s/kg)“ [wörtlich][Bild]. Dieselbe Arbeit schreibt für die Impedanz
„1000 kg/s (30 dB)“ und „10000 kg/s (40 dB)“ (PDF-S. 3, Text zu Abb. 1) [wörtlich]. Das ist 10·log₁₀|Z|, also auch hier
10·log₁₀|Y|. Gegenprobe [eigene Rechnung]: die liegende Bassgeige (Kurve 4) hat bei 40 Hz etwa −29 dB. Mit 10·log ist das
|Y| = 1,3·10⁻³ s/kg, also eine wirksame Masse von 3,2 kg am Steg. Mit 20·log wären es 0,035 s/kg und 0,11 kg. Ein
starrer Körper von rund 10 kg, seitlich in Steghöhe angestoßen, hat eine wirksame Masse von 1 bis 3 kg
[eigene Einschätzung: Trägheitsmoment um die Längsachse angenommen, nicht gemessen]. Die Tabelle nimmt deshalb 10·log;
die 20·log-Lesart steht zum Vergleich daneben.

**Ablesung** (`ablesen_guettler2.py`, Bild `seiten/Guettler2008_S7_Fig7_300dpi-7.png`, 300 dpi). Achse x: Gitterlinien
gefunden bei 20/30/40/50/70/80/90/100/200/300/400/500 Hz = x 273,5 / 392,5 / 476,5 / 542,0 / 640,5 / 680,0 / 714,5 / 745,5 /
948,5 / 1067,5 / 1152,0 / 1217,0 px. Ausgleich x = −604,88 + 675,11·log₁₀ f, größter Rest 0,26 px (= 0,09 %). Achse y:
−10/−15/−20/−30/−35/−40 dB bei y 78,5/156,0/233,5/388,5/466,0/543,5 px, also 15,50 px je dB. Abgelesen ist der obere Rand
der grünen Kurve („Bass on pliant section“). Die Linie ist rund 6 px breit, der Wert ist deshalb bis +0,2 dB zu hoch.
Breite bei −1,5 dB (halbe Leistung, weil die Achse 10·log|Y| ist), Q = f/Breite. Über 130 Hz überlappen die Moden, Q ist
dort eine untere Schranke.

| Instrument | f Hz | Pegel dB | \|Y\| s/kg (10·log) | (20·log) | Breite −1,5 dB Hz | Q | Quelle | Marke |
|---|---|---|---|---|---|---|---|---|
| Kontrabass 5-Saiter, Steg tiefe Seite | 63,5 | −21,5 | 0,0071 | 0,084 | 58,5–65,2 | ≈ 9 | GBA08 Abb. 7 | [abgelesen ±0,3 dB, ±1 Hz] |
| dto. | 93,9 | −17,9 | **0,016** | 0,127 | 91,4–97,5 | ≈ 15 | dto. | [abgelesen] |
| dto. | 118,9 | −21,8 | 0,0066 | 0,081 | 116,9–121,7 | ≈ 24 | dto. | [abgelesen] |
| dto. | 135,3 | −26,4 | 0,0023 | 0,048 | 133,9–138,1 | ≈ 32 | dto. | [abgelesen] |
| dto. | 163,2 | −22,5 | 0,0056 | 0,075 | 160,5–166,0 | ≈ 29 | dto. | [abgelesen] |
| dto. | 188,4 | −22,7 | 0,0054 | 0,073 | 180,8–191,6 | ≈ 17 | dto. | [abgelesen] |
| dto. | 215,9 | −20,4 | 0,0091 | 0,095 | 211,5–219,6 | ≈ 27 | dto. | [abgelesen] |
| dto. | 236,7 | −19,8 | 0,0105 | 0,103 | 233,5–242,5 | ≈ 26 | dto. | [abgelesen] |
| dto. | 288,5 | −21,8 | 0,0066 | 0,081 | 281,7–298,5 | ≈ 17 | dto. | [abgelesen] |
| dto. | 337,5 | −23,5 | 0,0045 | 0,067 | 325,1–345,7 | ≈ 16 | dto. | [abgelesen] |
| dto. | 444,9 | −20,9 | 0,0082 | 0,090 | 435,9–489,5 | ≈ 8 | dto. | [abgelesen] |
| dto., Einfluss des Bodens | 20–100 | Kurven 1–4 bis 10 dB auseinander; 100–500 Hz deckungsgleich | | | | | GBA08 S. 6, Abb. 7 | [wörtlich][Bild] |

Zitat [wörtlich, Bildunterschrift Abb. 7]: „The string's damping is a function of these values, and the loss at bridge
varies nearly proportionally with the bridge mobility.“ Auffällig: die Phase liegt in der Abbildung zwischen −90° und
−270°. Für eine Mobilität erwartet man ±90°; die Vorzeichenwahl der Autoren ist nicht erklärt.

### 1b Kontrabass und Cello — Rau, Smith & Abel 2023, Abb. 8 und 9 (PDF-S. 5)

Gemessen „with the impact hammer method“, Laborgeräte „force hammer …, a laser Doppler vibrometer (LDV), an accelerometer“
(S. 2426) [wörtlich]. Messort, Richtung und Bezug der dB-Achse nennt der Aufsatz nicht. Ablesung (`ablesen_rau2.py`,
`seiten/Rau2023_S5_Fig8_9_300dpi-5.png`): Gitter 30…90 Hz bei x 184,5…313,0, 100 Hz bei x 325,5, 1 kHz bei x 594,5 px
(269 px je Dekade); y −10 dB oben, 9,13 px je dB. Die schwarze Messkurve wird teils von der violetten Fitkurve
verdeckt; eine Breite ließ sich nicht ablesen.

| Instrument | f Hz | Pegel dB (Bezug nicht genannt) | Marke |
|---|---|---|---|
| Kontrabass | 67 | −40 | [abgelesen ±1 dB, ±2 %] |
| Kontrabass | **113** | **−26** | dto. |
| Kontrabass | 217 | −31 | dto. |
| Kontrabass | 556 | −36,5 | dto. |
| Cello | 162 | −29 | dto. |
| Cello | 175–185 (Hauptspitze, von der violetten Kurve überdeckt) | ≈ −29 | [abgelesen, unsicher] |
| Cello | 339 / 398 / 818 | −32 / −25 / −31 | [abgelesen ±1 dB] |

Liest man die Achse als dB re 1 s/kg mit 20·log, hat die Hauptspitze des Basses 0,050 s/kg und das Cello bei 398 Hz
0,056 s/kg [eigene Rechnung]. Das ist nicht belegt.

### 1c Cello — Inácio, Antunes & Wright 2004, Abschnitt 2 und Abb. 1 (S. 292)

[wörtlich][Bild]: „Figure 1 shows a typical mobility frequency response function measured at the bridge in the horizontal
direction as shown in Figure 2, through impact excitation, the bridge response being sensed by an accelerometer. The
main body resonance occurs at approximately 196 Hz with a relatively low damping ratio (ζ = 0.7%) when compared with the
majority of the other peaks which reveal damping ratios of the order of 2%. This high amplitude mobility peak
(1.6x10⁻¹ ms⁻¹N⁻¹) is responsible for … the wolf note.“ Abb. 2: Kraft waagrecht an der Ecke der A-Saite, Beschleunigungs-
aufnehmer waagrecht an der Ecke der C-Saite. Das ist eine **Transfermobilität** über den Steg, keine Eingangsmobilität.
Abb. 1: Betrag 10⁻⁴ bis 1 s/kg logarithmisch, 0–1600 Hz linear, im Bereich 200–1600 Hz meist 10⁻² bis 10⁻¹ s/kg
[abgelesen, grob, Faktor 2; Teilstriche 1 / 10⁻¹ / 10⁻² / 10⁻³ / 10⁻⁴ bei y ≈ 1037 / 1108 / 1175 / 1240 / 1307 px im Bild
`seiten/Inacio_Antunes_Wright_IOA_StringBodyCoup_S0002_130dpi.png`].

| Instrument | Größe | Zahl | Messbedingung | Quelle | Marke |
|---|---|---|---|---|---|
| Cello | Hauptmode | 196 Hz | waagrecht, A-Ecke → C-Ecke | IAW04 S. 292 | [wörtlich][Bild] |
| Cello | \|Y\| an der Spitze | 0,16 s/kg | dto. | dto. | [wörtlich][Bild] |
| Cello | ζ Hauptmode / übrige | 0,7 % / „of the order of 2%“ | dto. | dto. | [wörtlich][Bild] |
| Cello | Q daraus | 71 / ≈ 25 | Q = 1/(2ζ) | — | [eigene Rechnung] |
| Cello | Modalmasse Hauptmode | 0,36 kg | M = Q/(\|Y\|·2πf), Einzelmode angenommen | — | [eigene Rechnung] |

Vergleich mit dem Bestand [eigene Rechnung]: Zhang & Woodhouse Tab. II (Wolfmode 174 Hz, Q 13,4, 0,0525 s/kg) gibt
0,233 kg (bs11 §4a). IAW04 hat dreimal mehr Mobilität und fünfmal mehr Güte an einer Mode 22 Hz höher. Es sind andere
Celli, und IAW04 misst eine Transfermobilität.

### 1d Viola — Maestre, Scavone & Smith 2013, Abb. 4 Mitte (lokal, PDF-S. 3)

Kalibrierter Hammer PCB 086E80 und Polytec LDV-100 (S. 2) [wörtlich]. Die Achse heißt „Magnitude (dB)“, einen Bezug
nennt der Aufsatz nicht (Suche nach „re 1“, „m/s“, „units“: kein Treffer). Unter 100 Hz liegen Spitzen der Halterung,
nicht des Instruments (S. 3: „these peaks must correspond to modes of the holding structure“) [wörtlich][Bild]. Im
Bereich 200 Hz–1 kHz liegt Y_hh der Viola bei etwa −40 bis −25 dB (`seiten/Maestre2013_S3_Fig4_Viola_300dpi-3.png`; x:
10 / 100 / 1000 Hz bei x 401 / 620 / 835 px) [abgelesen, ±3 dB]. Einzelne Moden habe ich nicht abgelesen, weil Bezug und
Halterung unklar sind.

**Nicht gefunden für die Viola:** eine Admittanz mit genanntem Bezug. Gesucht: 5 Websuchen (Viola-Admittanz, Viola
A0/B1, Datensätze Zenodo), Bissingers Seite (Wayback-Liste aller Dateien unter `strad3d.org/files/bissinger/`: nur
Violine), MSS13, RSA23 (nennt eine Viola unter den gemessenen Instrumenten, zeigt sie aber nicht).

---

## Lücke 2 — Güte und Stärke je Mode

**Antwort:** Für den Kontrabass sind Frequenz, Güte und Stärke von elf Spitzen zwischen 63 und 445 Hz abgelesen
(Tabelle 1a). Für das Cello gibt es eine Mode mit Güte und Stärke (IAW04) neben der aus dem Bestand und eine Pauschalgüte
„≈ 2 %“ für den Rest. Für die Viola: nicht gefunden. Frequenzen allein ergänzt Brown 2004.

| Instrument | Mode | f Hz | Q | \|Y\| s/kg | Modalmasse kg | Quelle | Marke |
|---|---|---|---|---|---|---|---|
| Kontrabass (5-Saiter) | A0 | 63,5 | ≈ 9 | 0,0071 | 3,3 | GBA08 Abb. 7 | [abgelesen] + M [eigene Rechnung] |
| Kontrabass | Hauptspitze (T1?) | 93,9 | ≈ 15 | 0,016 | 1,6 | dto. | dto. |
| Kontrabass | nächste | 118,9 | ≈ 24 | 0,0066 | 4,9 | dto. | dto. |
| Kontrabass | 216 / 237 | 215,9 / 236,7 | ≈ 27 / 26 | 0,0091 / 0,0105 | 2,2 / 1,7 | dto. | dto. |
| Cello | Hauptmode | 196 | 71 | 0,16 (Transfer) | 0,36 | IAW04 | [wörtlich] + [eigene Rechnung] |
| Cello | übrige Spitzen | — | ≈ 25 | — | — | IAW04 | [wörtlich] („of the order of 2%“) |
| Cello | A0 / T1 / C2 / C3 / C4 / A2 | 102 / 203 / 170 / 219 / 195 / 302 | — | — | — | B04 Tab. 6.1, S. 83 (PDF-S. 94) | [wörtlich][Bild], Herkunft der Cellowerte dort nicht genannt |
| Kontrabass (zwei Instrumente Brown) | A0 / T1 / C2 / C3 / C4 / A2 | 65 / 115 / 145 (Flachboden) / 155 / 130 (Rundboden) / 150 | — | — | — | B04 Tab. 6.1 | [wörtlich][Bild] |
| Kontrabass (Brown) | A0 aus Abstrahlung und Admittanz | 67 | — | — | — | B04 S. 81 | [wörtlich] (Textebene) |
| Kontrabass, typisch | Helmholtz | „ca 60 Hz“ | — | — | — | GBA08 S. 1 | [wörtlich] |

Die Spitze bei 94 Hz liegt 12 Hz unter dem „T1 115 Hz“, das Brown und Askenfelt nennen. Ob sie T1 ist, sagt GBA08
nicht [eigene Einschätzung: der Bass ist ein großer Fünfsaiter, Askenfelt 1982 nennt T1 82–114 Hz an vier Bässen, nach
bs01].

**Gegen die Vorgabe der Vorlage** (bs11 §4a: Kontrabass 66 Hz Q 20, 0,02 s/kg; 115 Hz Q 13,4, 0,0525 s/kg — vom Cello
übertragen) [eigene Rechnung]: gemessen 63,5 Hz Q ≈ 9, 0,0071 s/kg und 94 Hz Q ≈ 15, 0,016 s/kg. Damit ist die Stärke
der Vorlage an der T1-Stelle 3,3-mal zu groß, wenn die 10·log-Lesart gilt; mit 20·log wäre sie 2,4-mal zu klein. Bei
10·log fällt die Kopplungskennzahl ν aus bs11 G18 (∝ 1/√M) für die E-Saite von 1,29 auf etwa 1,29·√(0,353/1,6) ≈ 0,61
[eigene Rechnung, Formel G18 aus bs11, nicht gegengeprüft]. Der Bass wäre dann schwächer gekoppelt als das Cello.

---

## Lücke 3 — Abstrahlung

**Antwort:** Für den Kontrabass gibt es Schalldruck je Stegkraft in Terzbändern, im Saal und am Podium (GBA08 Abb. 8). Für
das Cello gibt es Schleskes Abstrahlkarte mit absolutem Bezug re 1 Pa/N, aber nur als unlesbare Miniatur. Für die Viola:
nicht gefunden.

### 3a Kontrabass — GBA08 Abb. 8 (PDF-S. 7)

[wörtlich][Bild]: „By use of a force hammer and microphone the ratios between sound pressure and excitation force were
measured in BwH with the bass (a) standing on the pliant floor section, and (b) insulated from it by use of the pad
arrangement … (1) in the hall's first row, some seven meters away from the bass, (2) on the podium, at a point comparable
to the position of the player's head.“ Achse „Transfer: Sound Pressure/Bridge force [dB]“, ohne Bezug (vermutlich
re 1 Pa/N; ob 10·log oder 20·log wie in Abb. 1 und 7, ist offen). Abgelesen nach Augenmaß am Bild
`seiten/Guettler2008_S7_Fig8_300dpi-7.png` (300 dpi): 20 dB bei y ≈ 91, −30 dB bei y ≈ 728 px (12,7 px je dB); 10 / 100 /
500 Hz bei x ≈ 160 / 668 / 1022 px (508 px je Dekade); Lage der Teilstriche ±3 px. [abgelesen ±1 dB]

| Terz Hz | 20 | 25 | 31,5 | 40 | 63 | 80 | 100 | 125 | 160 | 200 | 250 | 315 | 400 | 500 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Saal, Bass auf Boden (rot) | −12 | −16,5 | −22,5 | −23,5 | +4 | — | +8,7 | +4,5 | −1,7 | +5,3 | +0,7 | +3,3 | +4,8 | +11,5 |
| Saal, Bass auf Polster (schwarz) | −18,5 | −18 | −22,7 | −25,8 | +6 | +5,7 | +7,3 | +4,4 | +1 | +7,3 | +1,4 | +3,8 | +10,3 | +10,8 |
| Podium, Bass auf Boden (grün) | −12 | −14,2 | −11,5 | −15,1 | +15,9 | +15,8 | +14,6 | +9,4 | +10,2 | +13,9 | +15,0 | +13,5 | +15,6 | +17,4 |

Text [wörtlich, S. 7]: „In all cases the transmission is rather week [sic] below 50 Hz.“ Raum: Berwald Hall, Stockholm
(S. 2). Leistungsbilanz Tab. 1 (S. 6) [wörtlich][Bild]: in die Brücke eingespeiste Leistung beim lauten Spiel von B0 bis
A2 (f, je 2,2 s) 1,07 mW (20 Hz) … 328,78 mW (100 Hz); davon in den Boden 35,8 % (20 Hz), 2,6 % (50 Hz), 1,3 % (100 Hz).

### 3b Cello — Schleske (Webseite, Wayback 2024-07-12)

[wörtlich]: „Sound radiation map for a cello by Domenico Montagnana (1740) "Isserlis" … The color scale reflects the
sound level divided by the excitation force. Note: Absolute value (re 1 Pa/N) in dB = Caption color (dB) + 76 dB.“
Anregung „using a miniature impact hammer … at the upper edge of the bridge in the direction of bowing“; Mikrofon auf
einem drehbaren Arm um das Instrument; „In the range up to 1500 Hz, we measured 61 individual modes“; Helmholtz „just
below 100 Hz“, senkrecht zur Decke „almost 10 dB above the minimum level perpendicular (180°) to the back plate“;
Plattenresonanz 440 Hz „about 10 dB“ Unterschied Decke gegen Boden. Abstand des Mikrofons im gelesenen Text nicht
genannt. Die Bilder liegen im Archiv nur als Miniaturen (380×265 px); Zahlen sind darauf nicht lesbar
(`schleske_03f5d337ef.jpg`, `schleske_de0300534d.gif`).

**Nicht gefunden:** Abstrahlung je Kraft oder Abstrahlgrad für Viola und Kontrabass außer 3a; für das Cello eine lesbare
Kurve. Für die Violine liegt Bissinger 2008 lokal vor (bs01) — hier nicht ausgewertet. Die TU-Berlin-Datenbank
(`…\quellen\koerper\Weinzierl_et_al_2017_…`) enthält gespielte Töne mit Richtwirkung, aber keine Kraft.

---

## Lücke 4 — Bauplan als Ersatz

**Antwort:** Nicht gefunden: kein vermessenes Cello, keine Viola und kein Kontrabass mit Umriss, Wölbung, Dickenkarte und
Holzwerten; auch kein Finite-Elemente-Modell eines ganzen Körpers mit Modenliste. Einziger Teilfund:

| Instrument | Größe | Zahl | Quelle | Marke |
|---|---|---|---|---|
| Kontrabass (Holzprobe, Art und Richtung nicht gelesen) | E aus Mode 2 / 3 / 4 | 5,36 / 6,72 / 6,68 GPa | PA17 Tab. 7.1, S. 103 | [wörtlich] (Textebene, nicht am Bild) |
| dto. | Maße, Masse | 225 × 15 × 6 mm, 9,3 g | dto. | [wörtlich] (Textebene) |
| dto. | Dichte | 459 kg/m³ | — | [eigene Rechnung] |

PA17 rechnet in Tab. 7.4/7.5 nur Moden einer Platte, nicht des Körpers (nicht ausgewertet). B04 hat einen Abschnitt zu
Finite Elementen (Kap. 3.5, Überblick), nicht ausgewertet. Gesucht: 2 Websuchen (FE-Modelle Kontrabass, Viola, Cello),
B04, PA17.

---

## Lücke 5 — Saiten

**Antwort:** Biegesteife: gemessen für vier Cello-G-Saiten (LMC24) und als B für je zwei Violen und drei Celli auf dem
Instrument (P13). Für den Kontrabass nicht gefunden. Güte je Teilton der gezupften Saite für Viola und Cello (P13,
Teiltöne 1–5 und 10) und gemittelt für die Cello-G-Saiten (LMC24). Für die gestrichene Saite und den Kontrabass nicht
gefunden. Lampis: Saiten, Bogenort und Beschleunigung stehen in 5c.

### 5a Biegesteife

**LMC24 Tab. 1 (S. 113201-3)** [wörtlich][Bild], Monochord, L = 70 cm, Saiten „all commercially available G2 cello
strings“:

| Saite | d mm | T N | μ g/m | Z kg/s | EI (10⁻⁴ N m²) | Q̂ (Mittel über die ersten 30 Teiltöne) |
|---|---|---|---|---|---|---|
| A D'Addario Prelude | 1,092 | 149,6 ± 1,3 | 7,94 ± 0,07 | 1,09 ± 0,01 | 6,85 ± 0,14 | 419 |
| B D'Addario Helicore | 0,877 | 153,2 ± 0,8 | 8,14 ± 0,03 | 1,12 ± 0,005 | 4,32 ± 0,16 | 503 |
| C Thomastik Dominant | 1,15 | 116,3 ± 0,7 | 6,2 ± 0,06 | 0,85 ± 0,007 | 3,03 ± 0,07 | 1064 |
| D D'Addario Kaplan | 0,895 | 153,5 ± 0,9 | 8,2 ± 0,04 | 1,13 ± 0,005 | 3,1 ± 0,42 | 521 |

Daraus B = π²EI/(TL²) = 4,1·10⁻⁵ bis 9,2·10⁻⁵; Teilton 10 um +3,5 bis +7,9 Cent, Teilton 20 um +14 bis +31 Cent zu
hoch [eigene Rechnung, `biegesteife.py`].

**P13 Tab. 3.3 (S. 76, PDF-S. 95)** [wörtlich][Bild], B nach f_n = n·f₀·√(1+Bn²) (P13 Gl. 1.1), Saiten auf dem
Instrument, gezupft 1 cm vor dem Sattel (S. 71):

| Saite | f₀ Hz | B (10⁻⁵) | Teilton 10 Cent [eigene Rechnung] |
|---|---|---|---|
| Viola A I / II | 439,0 / 444,8 | 5,96 / 9,66 | 5,1 / 8,2 |
| Viola D I / II (II: A-Saite heruntergestimmt, Fußnote b) | 291,7 / 292,8 | 13,41 / 6,20 | 11,4 / 5,3 |
| Viola G I / II | 195,5 / 196,9 | 14,04 / 16,27 | 11,9 / 13,8 |
| Viola C I / II (II: R² 0,82, „phantom“-Spitzen) | 130,0 / 130,6 | 37,79 / 17,23 | 31,8 / 14,6 |
| Cello A I / II / III | 219,2 / 220,0 / 218,6 | 6,28 / 5,69 / 6,02 | 5,4 / 4,9 / 5,1 |
| Cello D I / II / III | 146,1 / 146,5 / 145,9 | 16,75 / 24,91 / 12,79 | 14,2 / 21,1 / 10,9 |
| Cello G I / II / III | 97,1 / 97,2 / 97,4 | 19,99 / 23,40 / 21,74 | 17,0 / 19,8 / 18,4 |
| Cello C I / II / III | 64,7 / 65,1 / 64,5 | 62,64 / 58,20 / 53,52 | 52,0 / 48,5 / 44,7 |

Die Saitenmarken nennt P13 in dieser Tabelle nicht. Zug und Mensur fehlen in der Tabelle, EI lässt sich daraus nicht
rechnen.

**Widerspruch:** Die Cello-G-Saiten haben bei P13 B ≈ 2,0–2,3·10⁻⁴, bei LMC24 (Monochord) 0,4–0,9·10⁻⁴. Die Cello-D-Saiten
haben bei P13 1,3–2,5·10⁻⁴, bei Galluzzo 2017 5,6·10⁻⁵ (bs11). Der Faktor ist 2 bis 5. P13 selbst warnt, dass Lagerung an
Steg und Sattel und „phantom“-Peaks die Schätzung verfälschen können (S. 73–76) [wörtlich, Textebene]. Welche Zahl für
LumiViz gilt, kann ich nicht entscheiden; nachgemessen ist nur der Monochord.

**D18, Tabelle S. xxix–xxx** [wörtlich][Bild]: Radius und E-Modul für Viola (L = 38 cm) und Cello (L = 69 cm) „extracted
from the work of two authors. Pickering [82] … Percival [81]“; Kontrabass nach Guettler mit E = 200 GPa
„assumed to have a solid steel core“; für umsponnene Saiten „only the string core contributes … approximated as half of
the total string radius“. Gerechnet [eigene Rechnung, `biegesteife.py`]:

| Saite | r mm | E GPa | EI voller Radius | EI Kern r/2 |
|---|---|---|---|---|
| Viola A4 · D4 · G3 · C3 | 0,18 · 0,22 · 0,335 · 0,36 | 81,3 · 55,3 · 8,01 · 18,1 | 6,7·10⁻⁵ · 1,0·10⁻⁴ · 7,9·10⁻⁵ · 2,4·10⁻⁴ | ÷ 16 |
| Cello A3 · D3 · G2 · C2 | 0,375 · 0,44 · 0,605 · 0,72 | 25,0 · 25,0 · 8,6 · 22,4 | 3,9·10⁻⁴ · 7,4·10⁻⁴ · 9,0·10⁻⁴ · 4,7·10⁻³ | ÷ 16 |
| Kontrabass G2 · D2 · A1 · E1 | 0,518 · 0,699 · 0,95 · 1,286 | 200 (angenommen) | 1,1·10⁻² … 4,3·10⁻¹ | 7,1·10⁻⁴ … 2,7·10⁻² |

Gegenprobe: Cello G2 mit vollem Radius 9,0·10⁻⁴ ist 1,3- bis 3-mal höher als LMC24, mit r/2 5,7·10⁻⁵ ist es 5- bis 12-mal
tiefer. Die Kontrabasswerte beruhen auf einer Annahme und sind nicht gemessen. Mit vollem Radius gäbe die E1-Saite +678
Cent am 10. Teilton, das ist offensichtlich falsch. **Biegesteife Kontrabass: nicht gefunden.** Gesucht wurde in
3 Websuchen, D18, Wollman u. a. 2010 (Bestand, nur Torsion), G2 „String stiffness“ (Bestand).

### 5b Güte und Abklingen der Saite

**P13 Tab. 3.5 (S. 81, PDF-S. 100)** [wörtlich][Bild]: Abklingraten r_n in 1/s, Amplitude ∝ e^(−r_n t) (Gl. 3.9 aus der
Textebene; griechische Zeichen fehlen dort, Form nicht am Bild geprüft). Die Saiten sind auf dem Instrument gezupft,
gemessen elektromagnetisch an der Saite. Daraus Q_n = π f_n / r_n [eigene Rechnung, `percival_q.py`]:

| Saite | r₁ · r₂ · r₃ · r₄ · r₅ · r₁₀ (1/s) | Q₁ · Q₂ · Q₃ · Q₄ · Q₅ · Q₁₀ | τ₁ s (1/e) |
|---|---|---|---|
| Viola A I | 2,9 · 3,1 · 6,1 · 8,3 · 7,2 · 21,6 | 476 · 890 · 678 · 665 · 958 · 640 | 0,34 |
| Viola A II | 2,3 · 2,3 · 5,3 · 4,7 · 5,4 · 15,7 | 608 · 1215 · 791 · 1190 · 1295 · 894 | 0,43 |
| Viola D I | 1,3 · 4,2 · 2,9 · 4,5 · 6,0 · 17,5 | 705 · 436 · 949 · 815 · 765 · 527 | 0,77 |
| Viola G I | 1,4 · 1,1 · 3,3 · 3,2 · 3,9 · 18,2 | 439 · 1117 · 559 · 769 · 789 · 340 | 0,71 |
| Viola G II | 0,9 · 0,7 · 1,4 · 1,7 · 3,2 · 10,4 | 687 · 1768 · 1326 · 1457 · 968 · 600 | 1,11 |
| Viola C I | 0,6 · 1,8 · 3,4 · 4,2 · 6,3 · 11,5 | 681 · 454 · 361 · 390 · 326 · 362 | 1,67 |
| Viola C II | 0,6 · 2,1 · 1,3 · 3,1 · 3,5 · 8,1 | 684 · 391 · 948 · 530 · 587 · 511 | 1,67 |
| Cello A I / II / III | 2,5 · 2,5 · 4,7 · 4,0 · 6,8 · 15,7 / 1,6 · 3,3 · 2,8 · 2,9 · 3,1 · 6,7 / 1,7 · 2,4 · 3,5 · 3,9 · 3,9 · 8,3 | 275–432 · 419–572 · 440–741 · 689–954 · 507–1116 · 440–1034 | 0,40–0,62 |
| Cello D I / II / III | 0,8 · 1,8 · 3,8 · 4,1 · 4,9 · 17,8 / 1,3 · 2,9 · 4,2 · 5,0 · 7,7 · 17,6 / 1,8 · 1,5 · 3,4 · 2,4 · 2,9 · 10,2 | 255–574 · 318–611 · 329–405 · 369–765 · 300–792 · 260–452 | 0,56–1,25 |
| Cello G I / II / III | 0,3 · 1,1 · 1,5 · 2,0 · 1,3 · 6,6 / 0,6 · 2,4 · 1,2 · 1,8 · 2,6 · 7,6 / 0,5 · 2,1 · 1,4 · 2,2 · 2,8 · 7,5 | 509–1017 · 255–555 · 611–764 · 557–680 · 548–1176 · 406–467 | 1,67–3,33 |
| Cello C I / II / III | 0,4 · 2,2 · 2,8 · 2,7 · 4,0 · 15,3 / 0,4 · 1,3 · 1,6 · 2,7 · 3,3 · 16,2 / 0,4 · 1,4 · 1,3 · 2,1 · 3,1 · 11,3 | 507–511 · 185–315 · 218–469 · 303–388 · 256–329 · 130–184 | 2,50 |

Viola D II ist weggelassen (Ersatzsaite, P13 Fußnote b). Einordnung [eigene Einschätzung]: Die Güten auf dem Instrument
liegen mit 250–1000 in derselben Größenordnung wie Q 500 (Cello) bzw. 410 (Viola) der Vorlage. Sie streuen aber je
Teilton um den Faktor 2–3 und fallen bei der C-Saite des Cellos bis Teilton 10 auf 130–184. Eine konstante Güte gibt das
nicht wieder.

**LMC24 Abb. 1 links (S. 113201-2)** [abgelesen, grob]: Q über der Teiltonnummer 1–30 auf logarithmischer Achse; im
130-dpi-Bild `seiten/Lampis_…_S0003_130dpi.png` liegen die Teilstriche 1600 / 400 / 100 bei y ≈ 1038 / 1070 / 1103 px
(32,5 px je Faktor 4). Saite A fällt von ≈ 1300 (n = 1) auf ≈ 150 (n ≈ 27), B ähnlich, C (Dominant) von ≈ 1300 auf ≈ 400,
D von ≈ 1500 auf ≈ 250; Ablesefehler ±30 %. Monochord, starre Enden — ohne Verluste am Korpus.

**Nicht gefunden:** Güte der gestrichenen Saite je Teilton (alle Instrumente); Kontrabass transversal (nur Torsion, W10
im Bestand). Gesucht: P13, LMC24, D18 (dessen Verlustparameter für Cello D und Kontrabass A sind an ein Modell gefittet,
nicht gemessen, S. 66), 2 Websuchen.

### 5c Lampis u. a. 2024 — Saiten, Bogenort, Geschwindigkeit (PDF-S. 3)

[wörtlich][Bild]: Saiten A D'Addario Prelude, B D'Addario Helicore, C „Thomastik Infeldt [sic] Dominant Cello“,
D D'Addario Kaplan, alle G2. „Initial bow stroke velocity was zero, and the bowing position was fixed at x_bow = 5.5 cm
from the bridge. With a playing length of L = 70 cm, the relative bow-bridge distance β = x_bow/L was β = 0.0786.“
Bogenkraft „F_b ≈ 1.15–3.5 N“, Beschleunigung „a ≈ 0.15–3.15 m s⁻²“ (S. 2), Bogen „moves in linear motions perpendicular
to the string“; Kraft am Steg über eine Messbrücke; sechs Guettler-Diagramme je Saite, zwei davon nach Neuaufziehen einen
Monat später. Eine konstante Bogengeschwindigkeit gibt es nicht: Der Strich beginnt aus der Ruhe mit fester
Beschleunigung. Das ergänzt bs11 §11 („β und v_B des Lampis-Datensatzes nicht gefunden“).

---

## Eigene Rechnungen und Abweichungen (Regel 9, 3, 10)

- Alle Kurvenwerte sind an Pixeln der Seitenbilder gemessen; die Kalibrierung steht je Tabelle. Werte zwischen
  Rasterpunkten sind nicht interpoliert, sondern pixelweise gelesen: Rasterweite 1 px ≈ 0,34 % in f (GBA08) bzw. 0,86 %
  (RSA23), 0,065 dB (GBA08) bzw. 0,11 dB (RSA23).
- Die Güten aus GBA08 sind Breiten bei −1,5 dB an einer überlagerten, 6 px breiten Linie. Ein Modalfit war das nicht.
  Über 130 Hz überlappen die Moden; Q ist dort eher zu klein.
- Modalmasse M = Q/(|Y|·2πf) nach bs11 G16, Einzelmode angenommen; für IAW04 an einer Transfermobilität.
- Die 10·log-Lesart von GBA08 stützt sich auf den eigenen Text der Quelle (Abb. 1) und auf eine Plausibilitätsrechnung mit
  angenommenem Trägheitsmoment; die Quelle sagt es nicht ausdrücklich für Abb. 7.
- RSA23 und MSS13 nennen keinen Bezug der dB-Achse. Ihre Zahlen sind nur relativ oder unter Annahme 20·log re 1 s/kg
  verwendbar.
- P13 Gl. 3.9 stammt aus der Textebene ohne griechische Zeichen; die Deutung „r_n = Abklingkonstante der Amplitude in 1/s“
  folgt aus dem Satz „The only important parameter … is the decay constant α₀; this is the estimate for r_n“ und der
  Zeitachse in Sekunden (Abb. 3.8).
- D18-Tabelle: Werte sind übernommen aus Percival (auf dem Instrument) und Pickering (lose Saite); welche Zeile woher
  stammt, sagt D18 nicht.

---

## Gesperrte oder nicht erreichte Dateien (zum Laden von Hand)

| Werk | DOI / Fundstelle | geprüfte Adresse → Ergebnis | wozu |
|---|---|---|---|
| Zhang, Woodhouse, Stoppani 2016, „Motion of the cello bridge“, JASA 140, 2636 | 10.1121/1.4964609 [nur Zusammenfassung] | repository.cam.ac.uk/bitstreams/197ed526-2c6c-4c8d-9045-cf35c404dc87/download → 500, 503, 500, 503 (Server, vermutlich vorübergehend); core.ac.uk/download/77596296.pdf → 403 | Admittanz an fünf Stegpunkten, drei Celli |
| Zhang & Woodhouse 2014 (Bestand) — angenommene Fassung | Cambridge 1810/246474 | bitstreams/3126595a-b666-480a-8dcc-bf2907a40373/download → 500, 503 | nur falls Tab. II neu gelesen werden soll |
| Bissinger 2003, „Modal analysis of a violin octet“, JASA 113, 2105–2113 | 10.1121/1.1555614 [nur Zusammenfassung] | strad3d.org/files/bissinger/ → 403; Wayback-Liste dieses Ordners enthält das Werk nicht | Moden und Dämpfung von Viola-, Cello-, Bassgrößen |
| Inácio, Antunes, Wright 2008, „Computational modelling of string–body interaction for the violin family and simulation of wolf notes“, JSV 310, 260–286 | Eintrag eprints.soton.ac.uk/377847 [nur Zusammenfassung] | nicht geladen (Verlag) | gemessene Modaldaten des Cellos am Steg |
| Inácio, PhD Southampton, „A Modal Method for the Simulation of Nonlinear Dynamical Systems …“ | eprints.soton.ac.uk/65914 | …/65914/1/P2509.pdf → 401 | dto. |
| Mansour, Woodhouse, Scavone 2016, „Enhanced wave-based modelling of musical strings“, Part 1 und 2, Acta Acustica u. A. 102 | Part 2: 10.3813/AAA.919026 [nur Zusammenfassung] | core.ac.uk/download/83938784.pdf und …83938783.pdf → 403 (bs01), Wayback → 404 | gemessene Dämpfung von Cellosaiten, Korpusantwort eines Cellos |
| Mansour 2016, Dissertation McGill | escholarship.mcgill.ca/downloads/q811kn41m | → Weiterleitung auf mcgill.scholaris.ca, kein PDF | dto. |
| Forum Acusticum 2026, Beitrag 000295 (neun Cellostege, Admittanz) | — | dael.euracoustics.org/confs/fa2026/data/articles/000295.pdf → 404 | Cello-Admittanz mit Roboterhammer |
| Firth, „The wolf in the cello“, IOA | — | ioa.org.uk/system/files/publications/I%20FIRTH%20THE%20WOLF%20IN%20THE%20CELLO.pdf → Wayback 404 (direkt 404 in bs11) | Wolfbedingung |
| TU Darmstadt, tuprints 28668 (Wolf) | tuprints.ulb.tu-darmstadt.de/28668/1/2965_1_online.pdf | → 403 (Bot-Prüfung, nicht umgangen) | Wolfbedingung |
| Askenfelt 2010, „Double Bass“, in Rossing (Hg.), The Science of String Instruments | 10.1007/978-1-4419-7110-4_15 [nur Zusammenfassung] | nicht versucht (Verlag) | Admittanz und Moden des Kontrabasses |
| Schleske, Abstrahlkarte und Richtdiagramme Montagnana-Cello in voller Größe | Wayback-Kopie von schleske.de/en/research/…/method.html | nur Miniaturen im Archiv; die heutige Seite leitet auf eine neue Website ohne diese Inhalte um | Abstrahlung re 1 Pa/N, Cello |

Aufnahmen oder Messdaten wurden nicht geladen. Einen neuen Datensatz habe ich nicht gefunden: Gesucht wurde auf Zenodo
(Websuche); gefunden wurden nur Rabab, Lampis' Messbrücke und gestrichene Aufnahmen, die alle schon bekannt sind.

---

## Was nicht geliefert ist — und was die LumiViz-Sitzung prüfen sollte

1. **Viola:** keine Admittanz mit Bezug, keine Güte je Mode, keine Abstrahlung, kein Bauplan. Belegt sind nur die
   Saitenwerte (B und Abklingen aus P13).
2. **Kontrabass:** Biegesteife und Saitengüte nicht gefunden; der Bauplan fehlt. Die Moden kommen nur aus einer
   abgelesenen Kurve (ein Fünfsaiter); ein Modalfit fehlt.
3. **Cello:** Güte und Stärke liegen nur für die Hauptmode vor (zwei Quellen, die sich um Faktor 3 bzw. 5 unterscheiden);
   der Rest ist pauschal „ζ ≈ 2 %“. Zhang, Woodhouse & Stoppani 2016 nachladen, wenn Cambridge wieder liefert.
4. **Nachprüfen:**
   - die Lesart 10·log₁₀|Y| in GBA08 Abb. 7 — sie bestimmt, ob die Vorgabe des Basses 3,3-mal zu stark oder 2,4-mal zu
     schwach ist;
   - die abgelesenen Spitzen in GBA08 am Bild `seiten/Guettler2008_S7_Fig7_300dpi-7.png`;
   - welche Biegesteife für die Cellosaiten gilt (P13 auf dem Instrument gegen LMC24 und Galluzzo auf dem Monochord, Faktor
     2–5);
   - die Form von P13 Gl. 3.9 am Seitenbild (PDF-S. 98).
5. **Nicht ausgewertet, aber geladen:** die beiden Arbeiten zum Saitenhalter des Cellos (Houssay & Fouilhé 2015, Archives
   of Acoustics 104462), B04 Kap. 9.5 (alle Admittanzkurven, nur relativ), PA17 Kap. 7 (Plattenmoden).
