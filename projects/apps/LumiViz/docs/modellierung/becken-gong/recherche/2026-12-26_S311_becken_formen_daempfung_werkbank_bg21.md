> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag
> `2026-12-26_bg21_becken_formen_daempfung` (gestellt in LumiViz S311), Lauf vom 2026-12-26 (claude-opus-5-5).  
> **Unverändert abgelegt in S311** — nur dieser Kopf ist dazugekommen.  
> **Skripte, Seitenbilder, Abruflisten** liegen in der Werkbank unter `ergebnisse/`; die PDFs unter
> `…\cmake\quellen\becken-gong\`, einige unter anderem Namen (`HERKUNFT.md` dort).
>
> **Gegengelesen in S311:**
>
> - **Jossic u. a. 2017** S. 4569 und S. 4573 am Seitenbild: ξ ≈ 1,34 · 10⁻³ in Bild 9, die Schlägelimpulse und das Gleiten in
>   Bild 2b stimmen. **Offener Widerspruch:** Bild 2a und 2b zeigen die Grundmode über 5 s lang, ξ ergibt T60 = 1,8 s. Vor der
>   Übernahme als Dämpfung eines freien Gongs klären.
> - **Valderrama u. a. 2025** S. 426, Tab. 2 am Seitenbild: stimmt; am Ohr des Spielers, ohne Abstand.
> - **Nicht gegengelesen:** Kuratani 2017 (japanisch), Slamet 2021, die Patente, die Händlermassen und die vier abgelesenen
>   Spektren, auf denen die Ausklingzeiten von Ride und Crash beruhen. Das gehört in die erste Etappe von Stufe 40.

---

# Bericht bg21 — Formen und Dämpfung von Ride, Hi-Hat, China, Gong und Tamtam

- **Auftrag:** `auftraege/2026-12-26_bg21_becken_formen_daempfung.md` (Reihe `becken-gong`, Voraussetzung bg11)
- **Datum:** 2026-12-26 · **Modell:** claude-opus-5-5 · **Lauf:** LVR, Recherche-Auftrag
- **Zuerst gelesen:** `CLAUDE.md`, `reihen/becken-gong/REGELN.md`, Berichte bg01 und bg11; im LumiViz-Repo
  `docs/modellierung/becken-gong/2026-12-14_S274_bestandsaufnahme.md`, `…/anbindung-ic/2026-12-26_S311_befund_fuenf_vorlagen.md`
  (Abschnitt Klasse 6), `becken-gong/ic/recherche/2026-10-26_physik_rechenverfahren.md` (Abschnitte Material, Hi-Hat).
  `…\cmake\quellen\becken-gong\` gibt es nicht (wie in bg01/bg11).
- **Reichweite:** 24 Websuchen; 49 rohe Abrufversuche (Python `urllib`, Skript `skripte/hole.py`, Zeilen in
  `abrufe/INDEX.md`), davon 11 gescheitert (Liste „Gesperrt“ unten). Kein `WebFetch` in diesem Lauf. Gelesen: 7 PDFs mit
  Inhalt, 13 HTML-Seiten, 4 Spektrum-Grafiken (GIF), Seitenbilder unter `seiten/`.
- **Marken:** `[wörtlich]` selbst gelesen (Seite); `[Bild geprüft]` am Seitenbild; `[Abb. abgelesen]` mit Ablesefehler;
  `[Werkzeug]`; `[nur Zusammenfassung]` (Suchmaschinen-Antwort, Quelle nicht selbst gelesen); `[eigene Rechnung]`
  (`skripte/rechnung.py`, Ausgabe am Ende); `[eigene Übersetzung]` (japanischer Text); `[eigene Einschätzung]`.
- **Unklarheit im Auftrag:** keine. Der Auftrag nennt Jossic u. a. 2018 als Quelle für Lücke 3; die Arbeit bleibt gesperrt
  (HAL zeigt eine Bot-Prüfung, nicht umgangen). Statt ihrer liefert die Vorgängerarbeit derselben Gruppe (Jossic u. a. 2017)
  einen gemessenen Verlauf.

---

## Gelesene Quellen (Regel 12: Angaben von der ersten Seite)

| Nr. | Autor(en), Jahr, Titel (erste Seite) | URL | Datei unter `abrufe/` | Vermerk |
|---|---|---|---|---|
| R1 | Marguerite Jossic, Adrien Mamou-Mani, Baptiste Chomette, David Roze, François Ollivier, Christophe Josserand (2017): „Modal active control of Chinese gongs“, J. Acoust. Soc. Am. 141(6), 4567–4578 | https://yakari.polytechnique.fr/people/josserand/papier/Gong.pdf | `Josserand_Gong_yakari.pdf` (Vorschlag Ablage: `Jossic_etal_2017_ModalActiveControlGongs_JASA.pdf`) | „© 2017 Acoustical Society of America“ (S. 4567); Seite eines Mitautors |
| R2 | Fumiyasu Kuratani, Kento Kitabayashi, Wataru Ogawa, Tatsuya Yoshida, Kozo Osamura, Toshio Koide, Yoshiyuki Monju, Taiji Mizuta (2017): „How the hammering process of cymbals affects their vibration characteristics“ (シンバルの振動特性に及ぼすハンマリング加工の効果), Trans. JSME 83(851), DOI 10.1299/transjsme.17-00110 | https://u-fukui.repo.nii.ac.jp/record/23547/files/jsme-83_17-00110.pdf | `Kuratani_etal_2017_HammeringCymbals_TransJSME.pdf` | „© 2017 The Japan Society of Mechanical Engineers“; Text japanisch, Textebene nicht lesbar (fehlende Schrift), nur am Seitenbild gelesen |
| R3 | S. Slamet, S. Suyitno, I. Kusumaningtyas, I. M. Miasa (2021): „Effect of High-tin Bronze Composition on Physical, Mechanical, and Acoustic Properties of Gamelan Materials“, Archives of Foundry Engineering 21(1), 137–145, DOI 10.24425/afe.2021.136090 | https://journals.pan.pl/Content/119003/PDF/AFE%201_2021_20.pdf | `Slamet_etal_2021_HighTinBronzeGamelan_AFE.pdf` (dasselbe PDF liegt ein zweites Mal als `Slamet_2021_content_versuch.html` — Abruf über die Ordner-Adresse, die auf das PDF weiterleitete; Name falsch, Inhalt gleich, SHA-256 gleich laut INDEX) | nicht geprüft |
| R4 | Chiara Valderrama, Jorge P. Arenas, Jorge Cardenas (2025): „Noise Exposure During Regular Practice Sessions of Drummers and Their Risk for Hearing Loss“, Int. J. Acoust. Vib. 30(4), 423 ff. | https://www.iiav.org/ijav/content/volumes/30_2025_1559331743067129/vol_4/2202_fullpaper_1562941767042223.pdf | `IJAV_2025_DrummerNoiseExposure.pdf` (Vorschlag: `Valderrama_Arenas_Cardenas_2025_DrummerNoise_IJAV.pdf`) | nicht geprüft |
| R5 | John E. Johnson, Jr.: „Introduction to Cymbal Reviews“ und Einzeltests (Secrets of Home Theater and High Fidelity): Sabian 22″ APX Ride, Zildjian 22″ K Constantinople Medium Thin Low Ride, Sabian 18″ AA Medium Crash, Zildjian 18″ K Custom Dark Crash | hometheaterhifi.com, URLs in `abrufe/INDEX.md` | `hometheaterhifi_*.html`, Spektren `hometheaterhifi_*_spectrum.gif`; Einführung: bg01 `abrufe/hometheaterhifi_introduction_cymbal_reviews.html` | Webseite |
| R6 | Thomann: „Thomann Wuhan Tam Tam 45 / 50 / 70 / 80 / 90 / 100“ (Händlerseiten) | https://www.thomannmusic.com/thomann_wuhan_tam_tam_<NN>.htm | `thomann_wuhan_tamtam_<NN>.html` | Händlerangabe |
| R7 | Gongs Unlimited: „Paiste 40″ Symphonic Gongs“ (Händlerseite) | https://gongs-unlimited.com/products/paiste-40-symphonic-gongs | `gongsunlimited_paiste40symphonic.html` | Händlerangabe |
| R8 | Avedis A. Zildjian: US 2,559,143 „Cymbal“ (angemeldet 1948-05-18, erteilt 1951-07-03); Avedis Zildjian: US 2,189,095 „Cymbal“ | https://patents.google.com/patent/US2559143A/en · …/US2189095A/en | `googlepatents_US2559143A.html`, `googlepatents_US2189095A.html` | Patentschrift (Google-Patents-Text, OCR) |
| — | gelesen, ohne neue Zahl: Brezas u. a. 2023, Forum Acusticum, „Experimental and Computational Vibroacoustic Study of Cymbals“ (wieder das 8″-Splash aus bg01-Q4); Thomas, Touzé, Chaigne 2001, ISMA, „Nonlinear behavior of gongs through the dynamics of simple rods systems“ (Tamtam-Querschnitt nur als Skizze, Abb. 3); Chaigne, Touzé, Thomas 2005, Acoust. Sci. & Tech. 26(5) 403 ff., „Nonlinear vibrations and chaos in gongs and cymbals“ (kein Dämpfungs- oder Maßwert); Monteil u. a. 2012 ICSV (Steelpan, nicht einschlägig); Patente US 4,248,129, US 8,198,522, US 7,342,163 (Hi-Hat, kein Spalt, kein Pedalweg) | URLs in `abrufe/INDEX.md` | `FA2023_000309.pdf`, `Thomas_Touze_Chaigne_2001_GongsRods_ISMA.pdf`, `Chaigne_Touze_Thomas_2005_ChaosGongsCymbals_AST.pdf`, `Monteil_2012_ICSV.pdf`, `googlepatents_US*.html` | — |

---

## Lücke 1 — Form

| Instrument | Größe | Zahl mit Einheit | Messbedingung | Quelle, Seite | Datei | Marke |
|---|---|---|---|---|---|---|
| Crash/Becken (Koide Cymbals), Ø 404 mm (≈ 16″) | Durchmesser / Kuppe Ø / Mittelloch Ø | 404 / 120 / 13 mm | das untersuchte Becken; im FE-Modell **gleichmäßig 1,5 mm** dick | R2, S. 5 (PDF-S. 6), Abschn. 4 | `Kuratani_…pdf`, `seiten/Kuratani_…_S0006_100dpi.png` | [wörtlich, eigene Übersetzung], [Bild geprüft] |
| dasselbe | Aufbau | Kuppe (Bell) – Bogen (Bow) – Rand (Edge); „bei vielen Becken wird die Dicke vom Kuppenrand zum Rand allmählich dünner“ | allgemein | R2, S. 2, Abb. 1 | dto. `_S0003_` | [wörtlich, eigene Übersetzung] |
| dasselbe | Hämmern | Dellen Ø ≈ 10 mm, Tiefe ≈ 15 µm, über das ganze Becken | Herstellung | R2, S. 3 | dto. `_S0004_` | [wörtlich, eigene Übersetzung] |
| Becken (Zildjian, Patent, Größe nicht genannt) | Dicke am Mittelloch / am Rand | 0,060–0,080 in (1,52–2,03 mm) / 0,015–0,020 in (0,38–0,51 mm), „gradually decreasing from said hole to the peripheral edge“ | Patentanspruch | R8, US 2,559,143, Ansprüche | `googlepatents_US2559143A.html` | [wörtlich] (OCR-Text) |
| Becken mit aufgebogenem Rand („upturned edge portion“), 12″ | Dicke | „approximately twenty-five thousandths of an inch“ (0,64 mm), „increases slightly toward the center“ | Patentbeschreibung | R8, US 2,189,095, Beschreibung | `googlepatents_US2189095A.html` | [wörtlich] (OCR-Text); ob China-Typ: [eigene Einschätzung] — nur der aufgebogene Rand deutet darauf |
| Tamtam Wuhan 45 cm (18″) | Masse | „approx. 2.4 kg“ | Händler | R6 | `thomann_wuhan_tamtam_45.html` | [wörtlich] |
| Tamtam Wuhan 50 cm (20″) | Masse | „approx. 2.9 kg“ | Händler | R6 | `…_50.html` | [wörtlich] |
| Tamtam Wuhan 70 cm (28″) | Masse | „approx. 7.7 kg“ | Händler | R6 | `…_70.html` | [wörtlich] |
| Tamtam Wuhan 80 cm (32″) | Masse | „Approx. 13 kg“ | Händler | R6 | `…_80.html` | [wörtlich] |
| Tamtam Wuhan 90 cm (36″) | Masse | „Approx. 16 kg“ | Händler | R6 | `…_90.html` | [wörtlich] |
| Tamtam Wuhan 100 cm (40″) | Masse | „approx. 21 kg“ | Händler | R6 | `…_100.html` | [wörtlich] |
| Paiste Symphonic Gong 40″ | Masse | „Approximate Weight 38.5 lbs“ (17,46 kg) | Händler | R7 | `gongsunlimited_paiste40symphonic.html` | [wörtlich]; kg [eigene Rechnung] |
| Tamtam Wuhan (Museum Grinnell, Ø 35″ und 23,7″) | Krempe | „sharply turned back, but shallow, rim/flange (1.5 inches for the larger gong)“; Mittelplateau gut 1″ über der Krempenfalte | Sammlungsbeschreibung | Grinnell College Musical Instrument Collection, Objekt 1826 (Abruf 403) | — | [nur Zusammenfassung] |
| Xiaoluo (chinesischer Operngong) | Durchmesser | 23 cm; Mittelteil gewölbt (Xiaoluo) gegen flach (Daluo) | gemessenes Stück | R1, S. 4570 (Text zu Abb. 4), Abb. 1 S. 4568 | `Josserand_Gong_yakari.pdf` | [wörtlich], [Bild geprüft] S. 4568 |

**Mittlere Dicke aus der Masse** [eigene Rechnung; ρ = 8640 kg/m³ (C91300, bg01-Q7) angenommen — die Legierung der Tamtams ist
nicht angegeben; Krempe 38 mm nach Grinnell [nur Zusammenfassung] als Zylindermantel; ohne Wölbung, also obere Schranke]:

| Instrument | Masse | h als flache Scheibe | h mit 38-mm-Krempe | Vorlage |
|---|---|---|---|---|
| Wuhan 45 cm (≈ 17,7″) | 2,4 kg | 1,75 mm | 1,31 mm | Gong 17″: 2,0 mm |
| Wuhan 70 cm (28″) | 7,7 kg | 2,32 mm | 1,90 mm | Tamtam 28″: 1,6 mm |
| Wuhan 80 / 90 / 100 cm | 13 / 16 / 21 kg | 2,99 / 2,91 / 3,09 mm | 2,52 / 2,49 / 2,69 mm | — |
| Paiste Symphonic 40″ | 17,46 kg | 2,49 mm | 2,17 mm | — |

Gegenprobe R2 [eigene Rechnung]: eine flache Scheibe 404 mm × 1,5 mm × 8700 kg/m³ wiegt 1,67 kg; ein 16″ Medium Thin Crash
wiegt im Median 1,10 kg (cymbal.wiki, bg01) — die 1,5 mm des Modells sind eine Modellwahl, keine gemessene mittlere Dicke
(entspräche ≈ 1,0 mm).

**Antwort Lücke 1:** Ein Profil r → z(r) und h(r) für Ride, Hi-Hat, China, einen 17″-Gong oder ein Tamtam wurde nicht gefunden;
neu belegt sind ein 16″-Becken mit Kuppe Ø 120 mm (ohne Höhenangaben), ein Dickenverlauf als Patentanspruch (Loch 1,5–2,0 mm →
Rand 0,4–0,5 mm), Händlermassen für Tamtams 45–100 cm (2,4–21 kg, mittlere Dicke 1,3–3,1 mm) und der Durchmesser des gemessenen
Xiaoluo (23 cm).

---

## Lücke 2 — Dämpfung am Instrument

### Ride und Crash auf dem Ständer (R5)

Messaufbau [wörtlich, R5 Einführung]: „I place a cymbal stand at the other end of the room“; zwei Mikrofone Earthworks M30BX
„about 40% in from the edge of the cymbal, and about 5 inches distance from the surface“; „5B hickory drumstick with a nylon
tip“; Crash „from the front, at a 45 degree angle … at a strength that one would use when performing (relatively hard)“; je
Becken eine Kurve „peak sound, i.e., right at the beginning“ (magenta) und „the sound at the end of the sample, i.e.,
2 seconds“ (gelb); jede Aufnahme „normalize[d] … to 0 dB“ — die Achse „dB SPL“ ist deshalb **kein** absoluter Pegel.

Abgelesen: Median beider Kurven je Oktavband aus den GIF-Pixeln (`skripte/spektrum_ablesen.py`, GIF-Leser `skripte/gif_lesen.py`).
Kalibrierung aus den grünen Gitterlinien: waagrecht 19 Linien +140 … −40 dB, Abstand 16,4–16,6 px (1 px = 0,61 dB); senkrecht
log-Teilung, Linien bei x = 67 (20 Hz), 167 (100 Hz), 309 (1 kHz), 451 (10 kHz) — 142 px je Dekade (Lage je Bild in der
Skriptausgabe unten). Die Kurven sind Linienspektren; der Bandmedian schwankt mit der Bandgrenze, Ablesefehler ≈ ± 3 dB je
Band [eigene Einschätzung]. T60 = 60 dB · 2 s / Abfall unter der Annahme eines geraden dB-Abfalls ab dem Schlag [eigene Rechnung];
relativer Fehler ≈ 3 dB / Abfall (bei 8 dB ± 40 %, bei 25 dB ± 12 %).

| Instrument | Größe | Abfall in 2 s je Band (dB): 125 / 250 / 500 / 1 k / 2 k / 4 k / 8 k / 16 k Hz | T60 daraus (s) | Bedingung | Quelle | Datei | Marke |
|---|---|---|---|---|---|---|---|
| Zildjian K Constantinople Medium Thin Low Ride | 22″ | 8,5 / 6,1 / 7,9 / 9,1 / 10,9 / 26,1 / 45,3 / 42,6 | 14 / 20 / 15 / 13 / 11 / 4,6 / 2,6 / 2,8 | Ständer, Stockspitze auf dem Bogen („ping“), Mikro 5″ | R5 | `hometheaterhifi_zildjian22KConst_spectrum.gif` | [Abb. abgelesen] ± 3 dB; T60 [eigene Rechnung] |
| Sabian APX Ride | 22″ | 3,3 / 5,5 / 7,9 / 8,5 / 9,1 / 12,8 / 26,5 / 39,5 | 36 / 22 / 15 / 14 / 13 / 9,4 / 4,5 / 3,0 | dto. | R5 | `hometheaterhifi_sabian22APX_spectrum.gif` | dto. |
| Sabian AA Medium Crash | 18″ | 9,7 / 15,5 / 14,0 / 12,2 / 13,4 / 18,9 / 21,9 / 39,5 | 12 / 7,7 / 8,6 / 9,8 / 9,0 / 6,3 / 5,5 / 3,0 | Ständer, Rand, 45°, „relatively hard“ | R5 | `hometheaterhifi_sabian18AA_spectrum.gif` | dto. |
| Zildjian K Custom Dark Crash | 18″ | 10,9 / 14,6 / 22,2 / 19,5 / 16,7 / 23,7 / 31,9 / 50,5 | 11 / 8,2 / 5,4 / 6,2 / 7,2 / 5,1 / 3,8 / 2,4 | dto. | R5 | `hometheaterhifi_zildjian18KCD_spectrum.gif` | dto. |
| Vorlage ξ = 8·10⁻³ω^−0,4 | — | — | 16 / 10 / 6,9 / 4,5 / 3,0 / 2,0 / 1,3 / 0,9 | — | `Becken.cpp:257` (aus S274) | — | [eigene Rechnung] |

Ausnahmen in der Tabelle: das 125-Hz-Band des Sabian APX zeigt zum Teil eine gelbe Kurve über der magentafarbenen (gelb ist darüber
gezeichnet und verdeckt magenta); 63 Hz ist deshalb weggelassen, 125 Hz unsicher. Bei 16 kHz liegt die gelbe Kurve am Rauschboden
(≈ 5 dB): Abfall und T60 sind dort nur Schranken.

Befund [eigene Rechnung]: Beide Rides klingen zwischen 500 Hz und 2 kHz mit T60 ≈ 11–15 s aus, die Vorlage mit 3,0–6,9 s —
**2- bis 4-mal zu stark gedämpft**; bei 8 kHz 2,6–4,5 s gegen 1,3 s. Die Crashes liegen bei 5–10 s (1–2 kHz: 1,4- bis 3-mal länger
als die Vorlage). Der Abfall über 4 kHz ist steiler als die Form f^0,6 der Vorlage verlangt: zwischen 2 und 8 kHz fällt T60 bei den
Rides um den Faktor 3–4, f^0,6 gibt 2,3 [eigene Rechnung]. Der Zeitpunkt „Spitze“ fällt in den Aufbau der hohen Frequenzen
(bg01: Tamtam und Crash „blühen“ in den ersten 0,1–1 s auf) — ein Teil des frühen Abfalls über 4 kHz kann Energieumverteilung
sein, keine Dämpfung [eigene Einschätzung].

### Gong, frei hängend (R1)

| Instrument | Größe | Zahl | Bedingung | Quelle, Seite | Datei | Marke |
|---|---|---|---|---|---|---|
| Xiaoluo, Grundmode 449 Hz | ξ ohne Regelung | 1,34·10⁻³ (± 0,05·10⁻³) | „The gong was held by a cord and left to hang“ (S. 4571); Aktor und Sensor aufgeklebt („instrumentation slightly shifted the fundamental mode frequency from 451 to 449 Hz“, S. 4571); kleine Schwingweite, Schlägel, Bandpass um die Grundmode, lineare Regression der Hüllkurve (S. 4572–4573) | R1, Abb. 9 S. 4573 (gestrichelte Linie „Damping without control“); Text „ξ ∼ 10⁻³“ S. 4573 | `seiten/Josserand_Gong_yakari_S0007_120dpi.png` | [Abb. abgelesen]: lineare Achse, 0 bei y = 1209 px, 1,5·10⁻³ bei y ≈ 1124 px, Linie bei y ≈ 1133 px; Ablesefehler ± 2 px = ± 0,04·10⁻³ |
| dasselbe | Q / T60 | Q ≈ 373, σ = 3,78 s⁻¹, T60 ≈ 1,8 s; Vorlage bei 449 Hz ξ = 3,3·10⁻⁴ → gemessen **4,0-mal** größer | — | — | — | [eigene Rechnung] |
| Tamtam | Abklingen | „dying away over as long as 10 s“ | — | bg01-Q6 (Legge & Fletcher 1989), S. 2439 | bg01 | [wörtlich] (aus bg01, nicht neu) |

Einschränkung [eigene Einschätzung]: Das Spektrogramm R1 Abb. 2 zeigt die Grundmode über mehr als 5 s (Farbskala −50 … −90 dB/Hz);
mit T60 = 1,8 s wären 40 dB nach 1,2 s erreicht. Das ξ gilt für den Gong mit aufgeklebtem Aktor und für kleine Schwingweite; ob
das Spektrogramm (Mikrofon, große Schwingweite) mit demselben Gong ohne Aktor entstand, sagt der Text nicht.

**Antwort Lücke 2:** Gemessene Abklingzeiten am Ständer gibt es für zwei 22″-Rides und zwei 18″-Crashes nur als Pegelabfall in 2 s
je Band (Rides T60 11–15 s bei 0,5–2 kHz, Crashes 5–10 s), für einen frei hängenden 23-cm-Gong ein ξ = 1,34·10⁻³ bei 449 Hz;
für Tamtam, China und Hi-Hat wurde keine Dämpfungsmessung je Band gefunden.

---

## Lücke 3 — Gleiten der Tonhöhe über der Zeit

Jossic u. a. 2018 bleibt gesperrt (siehe unten). Den Inhalt kenne ich nur aus der Suchantwort: „a single nonlinear mode modeling
fails at describing the pitch glide of the instrument when played because of the presence of 1:2 internal resonances“
[nur Zusammenfassung].

Gemessen in R1, Abb. 2(b), S. 4569: Spektrogramm des Xiaoluo, „large amplitude regime (with pitch glide)“; Text S. 4568: „the
fundamental mode exhibits an upward pitch glide from 370 to 450 Hz“ [wörtlich]. Abgelesen aus einem Ausschnitt der Seite bei
300 dpi (`seiten/Jossic2017_Abb2b_300dpi-03.png`) mit `skripte/gleiten_ablesen.py`: je Pixelspalte der Schwerpunkt der Spur im
Band 260–660 Hz. Achsen aus der Beschriftung: t = 0,5 s bei x = 103 px, 1,0 s bei x = 175 px (144 px/s, lineare Achse);
f = 0 bei y = 454 px, 500 Hz bei y = 368 px (5,8 Hz/px, lineare Achse). Ablesefehler: Zeit ± 0,02 s, Frequenz ± 6 Hz
(± 25 c); die Spur endet bei 448–449 Hz, die Grundmode des Textes ist 449/451 Hz — die Achse trifft. Spalten an den Pfeilen der
Abbildung (rote und gelbe Pfeile bei 1,38/2,13 s und 1,65/2,55 s) verworfen. Schlag bei t ≈ 0,60 s.

| Zeit nach dem Schlag (s) | 0,07 | 0,20 | 0,30 | 0,41 | 0,49 | 0,62 | 0,70 | 0,82 | 0,95 | 1,12 | 1,5 | 2,0 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| f (Hz) | 374 | 384 | 395 | 404 | 411 | 422 | 429 | 436 | 438 | 448 | 448 | 449 |
| Abstand zu 449 Hz (Cent) | −316 | −271 | −222 | −183 | −153 | −107 | −79 | −51 | −43 | −5 | −2 | 0 |

Quelle R1 Abb. 2(b) [Abb. abgelesen], Cent [eigene Rechnung]; Datei `Josserand_Gong_yakari.pdf`, Seitenbild
`seiten/Josserand_Gong_yakari_S0003_110dpi.png`.

**Gegen die Rechnung aus bg11** [eigene Rechnung]: Das Ein-Moden-Rückgrat f(t) = f₀[1 + T A₀² e^{−2σt}] gibt mit dem gemessenen
ξ = 1,34·10⁻³ (σ = 3,78 s⁻¹) eine Halbwertszeit der Verschiebung von ln 2/(2σ) = 0,09 s. Gemessen ist die Hälfte (≈ 160 c) nach
≈ 0,48 s erreicht und das Ende nach ≈ 1,1 s — **rund 5-mal langsamer**. Der Verlauf ist über die ersten 0,8 s nahezu gerade in Cent
(≈ 330 c/s), nicht exponentiell. Das passt zur Aussage von Jossic 2018 (innere Resonanz 1:2) [eigene Einschätzung], ist aber an
einem einzigen Schlag abgelesen; Schlagstärke für Abb. 2(b) nennt der Text nicht.

**Antwort Lücke 3:** Ein gemessener Zeitverlauf liegt jetzt für einen 23-cm-Xiaoluo vor (+316 c in ≈ 1,1 s, Hälfte nach ≈ 0,5 s,
nahezu gerade in Cent), Jossic 2018 selbst blieb gesperrt.

---

## Lücke 4 — Werkstoff

| Werkstoff | Größe | Zahl mit Einheit | Messbedingung | Quelle, Seite | Datei | Marke |
|---|---|---|---|---|---|---|
| Beckenbronze (Koide Cymbals / Osaka Alloying Works) | E / ρ / ν / Wärmeausdehnung | 85,1 GPa / 8700 kg/m³ / 0,36 / 1,76·10⁻⁵ 1/°C | „als Werkstoffkennwerte verwendet“ im FE-Modell; ob gemessen, sagt die Seite nicht | R2, S. 5 (PDF-S. 6) | `Kuratani_…pdf`, `seiten/Kuratani_…_S0006_100dpi.png` | [wörtlich, eigene Übersetzung], [Bild geprüft] |
| dasselbe | Verlustfaktor | η = 0,001 (Dämpfungsmatrix proportional zur Steife, „da der Werkstoff Bronze ist und die Werkstoffdämpfung klein ist“) | Modellannahme, FRF bis 1,5 kHz, 76 Moden, Δf = 1,25 Hz, gegen gemessene FRF verglichen | R2, S. 3 Gl. (3), S. 5 | dto. `_S0004_`, `_S0006_` | [wörtlich, eigene Übersetzung], [Bild geprüft] |
| Cu20/22/24 wt.% Sn, Sandguss | Dichte | 8842 / 8826 / 8822 kg/m³ | Proben, Archimedes | R3, Tab. 2 S. 143 | `Slamet_…pdf`, `seiten/Slamet_…_S0007_110dpi.png` | [wörtlich], [Bild geprüft] |
| dasselbe | E aus Zugversuch | „decreased 12.2% (1.72 x10⁴ N.mm-2 to 1.51x10⁴ N.mm)“ (17,2 → 15,1 GPa) | Zugproben Shimadzu | R3, S. 142 (Textebene) | dto. | [wörtlich], Textebene |
| dasselbe | „E“ in Tab. 2 | 1,69E+09 / 1,68E+09 / 1,54E+09 „kg.m⁻²“; daraus „Speed of sound“ 436,9 / 436,7 / 417,2 m/s | aus Lit. [13] gerechnet | R3, Tab. 2 S. 143 | dto. | [wörtlich], [Bild geprüft] |
| dasselbe | ν | „Poisson's ratio (ʋ = 0.3)“ — angenommen für die FEA | — | R3, S. 139 | dto. | [wörtlich], Textebene |
| dasselbe | „damping capacity“ | Schallintensität über der Zeit 0–1,2 ms: Cu20 „y = 44.395e^−512.9x“ (R² 0,8975), Cu22 „y = 38.013e^−589.3x“ (0,9201), Cu24 „y = 41.657e^−1087x“ (0,8821) | Stab nach ASTM E1876-01, angeschlagen, Pegel in dB | R3, Abb. 11 S. 143 | dto. | [Bild geprüft]; kleine Schrift, Zuordnung der Gleichungen zu den Kurven nach Lage am Bild |
| dasselbe | Eigenfrequenz Stab | EMA 14 986 / 12 842 / 11 683 Hz; FEA 14 807 / 12 111 / 12 079 Hz | Stab 70 × 10 × 5 mm | R3, S. 143 | dto. | [wörtlich], [Bild geprüft] |

**Belegkraft** [eigene Einschätzung, Zahlen eigene Rechnung]: R3 taugt nicht als Werkstoffkennwert für ein Becken. E = 17 GPa
(Text) und 1,7 GPa (Tabelle) widersprechen sich um den Faktor 10 und liegen beide weit unter den Normwerten (C91300: 117 GPa,
bg01-Q7); eine Gegenprobe mit der gemessenen Stabfrequenz geht nicht, weil die Mode und die Lagerung des Stabs nicht genannt sind.
Die „damping capacity“ ist die Steigung einer dB-Größe über 1,2 ms an einem frisch angeschlagenen Stab — daraus folgt kein
Verlustfaktor η oder ξ (die Werte 513–1087 s⁻¹ wären, als Amplitudenrate gelesen, Q ≈ 30–90 bei 12–15 kHz, an einem
Sandgussstab mit Porosität). R2 nennt Werte, die ein Beckenhersteller und eine Gießerei mittragen, sagt aber nicht, ob gemessen;
E = 85,1 GPa senkt alle Plattenfrequenzen gegen C91300 um 268 c [eigene Rechnung].

**Antwort Lücke 4:** Eine Messung von E, ν und innerer Dämpfung an B20- oder B8-Proben aus einem Becken wurde nicht gefunden;
Slamet u. a. 2021 ist gelesen, liefert aber widersprüchliche Moduln (17 bzw. 1,7 GPa) und keine verwertbare Dämpfung, Kuratani u. a.
2017 nennt Modellwerte 85,1 GPa / 8700 kg/m³ / 0,36 / η 0,001 ohne Angabe der Herkunft.

---

## Lücke 5 — Anregung

| Fall | Größe | Zahl | Bedingung | Quelle, Seite | Datei | Marke |
|---|---|---|---|---|---|---|
| Schlägel am Xiaoluo (Pendel) | Impuls beim Schlag | 31 g·m/s (≈ 25°, kleine Schwingweite); 55 g·m/s (45°) bis 83 g·m/s (70°); Beispiele 69 (57°), 75 g·m/s (63°) | Schlägel als Pendel ausgelenkt, Gong an Schnur | R1, S. 4572–4573 | `Josserand_Gong_yakari.pdf`, `seiten/…_S0007_120dpi.png` | [wörtlich], [Bild geprüft] |
| dasselbe | Masse, Filz, Steife, Kontaktzeit | nicht genannt (Suche „kg“, „felt“ in R1 ohne Treffer zur Sache) | — | R1 | — | — |
| Gong-/Tamtamschlägel | Filzsteife K, Exponent p, Masse | **nicht gefunden** | Händlerseiten nennen nur „soft“/„medium hard“ | Suchantwort | — | [nur Zusammenfassung] |
| Stock–Becken | Kraft, Kontaktzeit | **nicht gefunden** (eine Messung mit Dehnmessstreifen-Stock, core.ac.uk 60467844, 403) | — | — | — | — |

**Antwort Lücke 5:** Neu ist nur der Schlägelimpuls am Gong (31–83 g·m/s); Kraft und Kontaktzeit Stock–Becken sowie Filzkennwerte
von Gong- und Tamtamschlägeln wurden nicht gefunden.

---

## Lücke 6 — Hi-Hat und Abstoppen

| Größe | Ergebnis | Wo gesucht |
|---|---|---|
| Spalt, Pedalweg, Schließzeit | **nicht gefunden** | Websuchen „hi-hat … gap pedal closing time“, „… separation mm thesis“; Patente US 4,248,129 (Löcher Ø ½″ im unteren Becken, 3″ von der Mitte, 14″ — [wörtlich], keine Spaltangabe), US 7,342,163, US 8,198,522 (keine Spaltangabe) |
| Abklingen geschlossen / halb offen | **nicht gefunden** als Messwert; Sekiguchi & Samejima 2023 (im LumiViz-Repo schon belegt) rechnet Spalt 5 µm gegen 0 | — |
| Abstoppen von Hand am Crash | **nicht gefunden** | Websuchen ohne Treffer zur Sache |

**Antwort Lücke 6:** Keine Messung von Spalt, Pedalweg, Schließzeit, Abklingen des Hi-Hats oder Abstoppen gefunden.

---

## Lücke 7 — Schalldruck

| Instrument | Größe | Zahl | Bedingung | Quelle, Seite | Datei | Marke |
|---|---|---|---|---|---|---|
| Crash 18″ (DW-Kit) | L_pk / L_pkC / L_eqA | 125,9 dB / 122,2 dBC / 108,9 dBA | Mikrofone B&K 4944-A „at the entrance of the left and right ear canals“ des Spielers (Helm), „wooden drumsticks, simulating a regular performance with moderate force“, Aufnahmeraum („live room“), kalibriert mit 1 kHz/114 dB | R4, Tab. 2 und Text S. 426 | `IJAV_2025_DrummerNoiseExposure.pdf`, `seiten/IJAV_…_S0004_100dpi.png` | [wörtlich], [Bild geprüft] |
| Hi-Hat offen | L_pk / L_pkC / L_eqA | 125,3 dB / 119,1 dBC / 101,5 dBA | dto. | dto. | dto. | dto. |
| Snare / Floor Tom 16″ (Bezug) | L_pk | 134,8 / 136,5 dB | dto. | dto. | dto. | dto. |
| Ride (Kit in kleinem Raum) | Pegel | ≈ 90 dBA | Hall & Dearing, zitiert | Suchantwort | — | [nur Zusammenfassung] |

Der Abstand Becken–Ohr ist in R4 nicht angegeben (Suche „distance“: 0 Treffer); die Mittelungszeit von L_eqA steht nicht in der
Tabelle. Je Schlagstärke gibt es keine Werte, nur „moderate force“.

**Antwort Lücke 7:** Ein Schalldruck in bekanntem Abstand je Schlagstärke wurde nicht gefunden; am Ohr des Spielers sind bei mäßigem
Schlag 125,9 dB Spitze (Crash 18″) und 125,3 dB (Hi-Hat offen) gemessen.

---

## Liste der Abweichungen (Regel 9)

Kein Verfahren einer Quelle nachgebaut. Eigene Auswertungen: (1) R5 — Bandmedian der Kurvenoberkante je Oktavband statt einer
Pegelmessung; T60 aus zwei Zeitpunkten mit gerader dB-Abnahme; (2) R1 Abb. 2(b) — Schwerpunkt der Farbe als Frequenz, nicht die
Spektralanalyse der Autoren; (3) Dicken aus Händlermassen als flache Scheibe mit angenommener Dichte und Krempe.

## Gesperrt oder nicht erreicht (zum Laden von Hand)

| Arbeit | DOI | geprüfte Adresse | Ergebnis |
|---|---|---|---|
| Jossic, Thomas, Denis, Chomette, Mamou-Mani, Roze (2018): „Effects of internal resonances in the pitch glide of Chinese gongs“, JASA 144(1) 431–442 | 10.1121/1.5038114 | https://hal.science/hal-01862794/document und https://hal.science/hal-01862794v1/file/jossic2018.pdf | Bot-Prüfung („Making sure you're not a bot!“, 12 552 B HTML, als `Jossic_etal_2018_PitchGlideGongs_hal.pdf` und `…_JASA.pdf` abgelegt — **keine Quellen**) |
| dieselbe | — | https://sam.ensam.eu/bitstream/10985/15360/3/LISPEN_JASA_2018_THOMAS.pdf | HTTP 403 |
| Perrin, Swallowe, Zietlow, Moore (2008): „The normal modes of cymbals“, Proc. IOA 30(2) (12″ und 18″) | 10.25144/17601 | https://www.ioa.org.uk/system/files/proceedings/r_perrin_gm_swallowe_sa_zietlow_tr_moore_the_normal_modes_of_cymbals.pdf · https://scholarship.rollins.edu/cgi/viewcontent.cgi?article=1020&context=stud_fac | 404 · 403 |
| Dehnmessstreifen-Stock (Titel nicht gelesen) | — | https://core.ac.uk/download/60467844.pdf | 403 |
| Harrison & Hill 2013, RS2013 (Richtwirkung; im LumiViz-Repo schon belegt) | — | repository.derby.ac.uk (URL in Suche) | 403 |
| Grinnell College, Tamtam Objekt 1826 | — | https://omeka-s.grinnell.edu/s/MusicalInstruments/item/1826 | 403 |
| Dissertation MSU (Inhalt unbekannt, Treffer zu Becken-FEM) | — | https://d.lib.msu.edu/etd/34568/OBJ/download | 403 |
| Slamet u. a. 2021 über die Verlagsseite | 10.24425/afe.2021.136090 | https://journals.pan.pl/dlibra/publication/136090/edition/119003/content | „High Load – Verifying Browser“ (Datei `…_journalspan.pdf`, 1701 B HTML, keine Quelle); das PDF kam über `/Content/119003/` |
| Ducceschi & Touzé 2015, JSV 344, 313–331 (Schlaggesetz, Dämpfungsgesetze) | 10.1016/j.jsv.2015.01.029 | HAL hal-01134639 | nicht versucht (Budget) |

Aufnahmen und Messdaten: keine neuen (nur die in bg01 genannten).

## Nicht gefunden (je Lücke, wo gesucht)

- Lücke 1: Profil z(r), h(r) von Ride, Hi-Hat, China, Gong 17″, Tamtam (Websuchen „ride cymbal geometry … profile“, „thickness
  measured along radius“, „3D scan … China cymbal“, „tam-tam cross-section“; Patente; cymbal.wiki hat keine Profilfelder).
- Lücke 2: Dämpfung je Mode oder Band an Tamtam, China, Hi-Hat (Suchen „tam-tam modal damping“, Chaigne 2005, Thomas 2001).
- Lücke 4: Messung E, ν, η an Beckenbronze (R3 unbrauchbar, R2 ohne Herkunft).
- Lücke 5: Kraft/Kontaktzeit Stock–Becken; Filzkennwerte Gongschlägel.
- Lücke 6: alles.
- Lücke 7: Pegel in bekanntem Abstand je Stärke.

## Was der Auftrag verlangt hat und nicht geliefert ist

Lücke 1 Profile (nur Massen, ein Durchmesser, ein Dickenverlauf als Patent); Lücke 2 Tamtam, China, Hi-Hat und eine Messung je
Mode am Ständer; Lücke 3 Jossic 2018 selbst; Lücke 4 jede brauchbare Messung; Lücke 5 Kraft und Filz; Lücke 6 ganz; Lücke 7
Abstand und Stärke.

## Was die LumiViz-Sitzung selbst nachprüfen muss

1. Die Ablesung der vier Spektren (R5): Skriptausgabe unten gegen die GIFs; vor allem, ob „peak sound“ ein kurzes Fenster am
   Anfang ist (sonst sind die Abfälle zu klein und die T60 zu lang).
2. Den Gleitverlauf (R1 Abb. 2b) am Ausschnitt `seiten/Jossic2017_Abb2b_300dpi-03.png`.
3. ξ = 1,34·10⁻³ (R1 Abb. 9) gilt mit aufgeklebtem Aktor — vor Übernahme als „Gong frei“ entscheiden.
4. Die japanischen Stellen in R2 (eigene Übersetzung) — vor allem, dass E/ρ/ν „verwendet“, nicht „gemessen“ heißt.
5. Die Händlermassen (R6, R7) sind Einzelangaben ohne Messprotokoll; die Dicken daraus hängen an ρ und an der Krempe
   (Grinnell nur aus der Suchantwort).

## Ausgabe der eigenen Rechnungen

`python skripte/spektrum_ablesen.py <gif> 140 20` (je Bild; Gitterlinien in Pixeln):

```
Zildjian 22 K Const: senkrecht [67, 92, 110, 124, 135, 145, 153, 160, 167, 209, 235, 252, 266, 277, 287, 295, 302, 309, 352, 377, 395, 409, 420, 429, 438, 445, 451, 494, 519, 537, 551, 562, 572, 580] = 20 Hz … 80 kHz
  waagrecht [15, 31, 47, … 311] = +140 … −40 dB
  Band | Spitze | 2 s | Abfall: 63 48.2/43.9/4.3 | 125 45.1/36.6/8.5 | 250 59.7/53.6/6.1 | 500 71.3/63.4/7.9 | 1000 70.7/61.6/9.1 | 2000 67.6/56.7/10.9 | 4000 71.3/45.1/26.1 | 8000 70.1/24.8/45.3 | 16000 47.6/5.0/42.6
Sabian 22 APX: senkrecht [67, 92, …, 309, …, 452, …, 581]; waagrecht [18, 34, … 314]
  63 62.8/68.9/−6.1 (verdeckt) | 125 65.2/61.9/3.3 | 250 68.2/62.8/5.5 | 500 84.1/76.1/7.9 | 1000 73.7/65.2/8.5 | 2000 75.8/66.7/9.1 | 4000 85.3/72.5/12.8 | 8000 89.8/63.4/26.5 | 16000 56.1/16.6/39.5
Sabian 18 AA Medium Crash: senkrecht [66, 91, …, 311, …, 455, …, 585]; waagrecht [14, 30, … 310]
  63 78.6/69.5/9.1 | 125 78.6/68.9/9.7 | 250 80.7/65.2/15.5 | 500 102.9/88.9/14.0 | 1000 95.0/82.8/12.2 | 2000 97.7/84.4/13.4 | 4000 103.5/84.7/18.9 | 8000 93.8/71.9/21.9 | 16000 70.7/31.1/39.5
Zildjian 18 K Custom Dark Crash: senkrecht [67, 92, …, 309, …, 452, …, 581]; waagrecht [18, 34, … 314]
  63 82.8/74.3/8.5 | 125 87.7/76.8/10.9 | 250 84.1/69.5/14.6 | 500 100.5/78.3/22.2 | 1000 93.2/73.7/19.5 | 2000 94.4/77.7/16.7 | 4000 104.1/80.4/23.7 | 8000 98.0/66.1/31.9 | 16000 78.6/28.1/50.5
```

`python skripte/gleiten_ablesen.py seiten/Jossic2017_Abb2b_300dpi-03.png` (Auszug; verworfene Spalten an den Pfeilen markiert):

```
0.590 354.0 (Schlag) | 0.674 373.7 | 0.799 384.0 | 0.882 393.3 | 1.007 404.2 | 1.090 411.0 | 1.215 423.7 | 1.299 428.8
1.382 526.2 (Pfeil, verworfen) | 1.424 436.0 | 1.549 436.5 | 1.632/1.674 (Pfeil, verworfen) | 1.715 447.7 | 2.090 444.8
2.132 529.6 (Pfeil, verworfen) | 2.507 449.1 | 3.007 449.1 | 3.257 449.9
```

`python skripte/rechnung.py`:

```
Wuhan 45 cm: m 2.40 kg, h Scheibe 1.75 mm, mit 38-mm-Krempe 1.31 mm
Wuhan 50 cm: m 2.90 kg, h Scheibe 1.71 mm, mit 38-mm-Krempe 1.31 mm
Wuhan 70 cm (28in): m 7.70 kg, h Scheibe 2.32 mm, mit 38-mm-Krempe 1.90 mm
Wuhan 80 cm (32in): m 13.00 kg, h Scheibe 2.99 mm, mit 38-mm-Krempe 2.52 mm
Wuhan 90 cm (36in): m 16.00 kg, h Scheibe 2.91 mm, mit 38-mm-Krempe 2.49 mm
Wuhan 100 cm (40in): m 21.00 kg, h Scheibe 3.09 mm, mit 38-mm-Krempe 2.69 mm
Paiste Symphonic 40in: m 17.46 kg, h Scheibe 2.49 mm, mit 38-mm-Krempe 2.17 mm
Kuratani flach: 1.671 kg; cymbal.wiki 16in Medium Thin Crash Median 1,099 kg
Kuratani 85,1 GPa/8700/0,36 gegen C91300 117/8640/0,34: 0.8567 (-268 c)
Kuratani eta 0,001 -> Q 1000; T60 500 Hz 4.4 s, 1 kHz 2.2 s
Jossic 2017: Q 373; sigma 3.78 1/s; T60 1.83 s; Vorlage xi(449 Hz) 3.33e-04 -> Faktor 4.0
Halbwertszeit der Verschiebung nach Ein-Moden-Rueckgrat ln2/(2 sigma) = 0.092 s
Gleiten 374 -> 449 Hz: 316 c; 370 -> 450 (Text): 339 c
Zildjian 22in K Const. | 125: 14.1 s | 250: 19.7 s | 500: 15.2 s | 1000: 13.2 s | 2000: 11.0 s | 4000: 4.6 s | 8000: 2.6 s | 16000: 2.8 s
Sabian 22in APX       | 125: 36.4 s | 250: 21.8 s | 500: 15.2 s | 1000: 14.1 s | 2000: 13.2 s | 4000: 9.4 s | 8000: 4.5 s | 16000: 3.0 s
Sabian 18in AA Crash  | 125: 12.4 s | 250: 7.7 s | 500: 8.6 s | 1000: 9.8 s | 2000: 9.0 s | 4000: 6.3 s | 8000: 5.5 s | 16000: 3.0 s
Zildjian 18in KCD     | 125: 11.0 s | 250: 8.2 s | 500: 5.4 s | 1000: 6.2 s | 2000: 7.2 s | 4000: 5.1 s | 8000: 3.8 s | 16000: 2.4 s
Vorlage               | 125: 15.8 s | 250: 10.4 s | 500: 6.9 s | 1000: 4.5 s | 2000: 3.0 s | 4000: 2.0 s | 8000: 1.3 s | 16000: 0.9 s
```
