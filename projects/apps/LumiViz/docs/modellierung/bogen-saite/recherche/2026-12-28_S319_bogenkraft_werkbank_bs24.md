> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag
> `2026-12-28_bs24_bogenkraft_cello_kontrabass` (gestellt in LumiViz S319, BO23 a), Lauf vom 2026-12-28 (claude-opus-5-5).
> **Unverändert abgelegt in S319** — nur dieser Kopf ist dazugekommen.
> **Skripte, Seitenbilder, Abruflisten** liegen in der Werkbank unter `ergebnisse/`; die PDFs unter
> `…\cmake\quellen\bogen-saite\`, einige unter anderem Namen (`HERKUNFT.md` dort).
>
> **Gegengelesen in S319:**
>
> - **Askenfelt 1988** S. 21 am Seitenbild: Wortlaut und Abb. 5 stimmen. Die Kraft beginnt bei 0,3 bis 0,4 N, erreicht im Aufstrich rund 2,6 N, im
>   Abstrich den Rand des Felds bei 3 N.
> - **Ó Néill u. a. 2025** S. 2848 und 2849 am Seitenbild: Wortlaut und Abb. 7 stimmen (Martelé bis rund 4 N, Legato um 1 N). **Dazu:** Die
>   Kalibrierung steht für eine Saite von **20 cm** (Textebene), gestrichen wurde nach der Spur r_b nahe der Saitenmitte. Das ist weit von einem
>   Cello entfernt; die 4 N sagen, was ein Cellist mit dem Arm gibt, nicht, was eine Cellosaite braucht.
> - **Mores 2015** S. 160 am Seitenbild: Wortlaut stimmt. Die 5 N gelten für seinen Aufbau.
> - **Die offene Rechnung des Berichts (Lücke 3)** ist mit dem Kern gemacht (`proben/2026-12-28_S319_kraft_je_staerke.py`): An der tiefsten
>   Violinsaite führt der Weg nach BO22 a von 0,26 N (pp) auf 3,0 N (ff), der alte (überall das Doppelte) von 0,38 auf 1,5 N. Askenfelts Crescendo liegt
>   damit beim neuen Weg. Die Tabelle „Kraft / F_min“ im Bericht rechnet mit Formeln, nicht mit dem Kern.
> - **Nicht gegengelesen:** Guettlers Arbeiten, Arbizu u. a. 2026, Pantelić, die Patente. Angaben mit `[nur Zusammenfassung]` sind kein Beleg.

---

# Bericht bs24 — Bogenkraft an Cello und Kontrabass (größte Kraft im f–ff, Verlauf pp–ff)

> **Auftrag:** `auftraege/2026-12-28_bs24_bogenkraft_cello_kontrabass.md` (Reihe `bogen-saite`, Voraussetzung bs23 — liegt vor)  
> **Datum:** 2026-12-28  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 24 Websuchen (16 „standard“, 8 „extended“), kein `WebFetch`; 43 Abrufe mit `holen.py` (Python, legt jede
> Antwort ab, auch Fehlerseiten) und 2 mit `curl`, alle in `abrufe/INDEX.md` (URL, Zeit, Größe, SHA-256, Status). Lokal
> durchsucht (Archiv `E:\archive\LumiViz\quellen\bogen-saite\` war lesbar): Askenfelt 1988, Brown 2004, Pantelić 2017,
> Guettler 2010, Schoonderwaldt 2010, Demoucron 2010, Guettler/Buen/Askenfelt 2008, Galluzzo 2003, Desvages 2018,
> Percival 2013, Woodhouse 2014, Schoonderwaldt/Guettler/Askenfelt 2008. Seitenbilder unter `seiten/`, Hilfsskripte
> `holen.py`, `html_saetze.py`, `titelseiten.py`, `ablesen_askenfelt.py` (letzteres ohne brauchbares Ergebnis, siehe Lücke 3).  
> **Nicht erreicht:** QMUL (Chudy 2016 Dissertation, Chudy/Dixon/Pérez 2013 — Verbindung zurückgesetzt, curl-Fehler 56),
> QMRO (JavaScript-Prüfung), KTH DiVA (HTTP 403), HAL (Bot-Prüfung „Making sure you're not a bot!“), CORE (Cloudflare,
> HTTP 403), MIT DSpace (HTTP 405 „Human Verification“), UniBw München (Zeitüberschreitung, WinError 10060), IOA-Archiv
> (Schumacher & Garoff: HTTP 404), phaidra (0 Byte). Liste mit Adressen am Schluss.

**Marken:** `[wörtlich]` Wortlaut oder Tabellenwert aus der Quelle selbst gelesen (Textebene); `[Bild]` am Seitenbild
geprüft; `[abgelesen]` aus einer Abbildung, Ablesefehler genannt; `[nur Zusammenfassung]` aus einer
Suchmaschinen-Zusammenfassung, Quelle nicht selbst gelesen; `[eigene Rechnung]`; `[eigene Einschätzung]`.

## Ergebnis in Kürze

1. **Kontrabass (Lücke 1): keine Zahl gefunden** — weder an Spielern gemessen noch von Autoren genannt noch als
   mechanische Schranke. Auch die Arbeiten des Kontrabassisten Guettler (Lehrwerk Kap. 10, Dissertation, EMG-Studie,
   „Bow notes“) beschreiben den Bogendruck nur in Worten („arm weight“).
2. **Cello (Lücke 2):** Eine Messung an **einem** Cellisten, aber auf einem Messmonochord, nicht am Cello: Spitzen
   „around 4N during martelé“, Legato um 1 N (Ó Néill, van Walstijn & Ortiz 2025). Eine Streichmaschine mit
   Cellobogen am Cello stellt Kräfte „from zero to 5 N“ ein, „typically limited by the bow stiffness“ (Mores 2015) —
   eine Schranke von oben, kein Spielwert.
3. **Verlauf über die Stärke (Lücke 3):** Neu ist nur die **Violine**: Askenfelt 1988, Abb. 5, misst einen
   Crescendo-Diminuendo **pp → ff → pp** mit Kraftspur. Die Kraft steigt von ≈ 0,3–0,4 N (pp, Beginn) auf ≈ 2,6 N
   (Aufstrich) bzw. ≥ 3 N (Abstrich, Spur am Feldrand abgeschnitten); dabei halbiert sich der Abstand zum Steg etwa,
   die Geschwindigkeit verdreifacht sich. Ob das Verhältnis zur kleinsten Kraft wächst, hängt am Modell der kleinsten
   Kraft (Rechnung unten). Viola, Cello, Kontrabass: nichts gefunden.
4. **Mechanische Schranke (Lücke 4):** Nur Violinbogen belegt (Haarspannung ca. 60 N, Steife der Stange); für Cello die
   5 N aus Mores 2015; für den Kontrabassbogen nur „zwei- bis dreimal“ die Masse eines Violinbogens (Guettler 2002).

## Gelesene PDFs und Seiten (Regel 12)

| Kurz | Autor(en), Jahr, Titel wie auf der ersten Seite | URL | Datei |
|---|---|---|---|
| ONW25 | Eoghan Ó Néill, Maarten van Walstijn, Miguel Ortiz (2025): „Real-time bowing parameter sensing methods for articulated bow-string physical modelling“, Forum Acusticum / Euronoise 2025, Málaga (gelesene Seiten gedr. 2848–2849; Anfangsseite nicht geprüft), DOI 10.61782/fa.2025.0726 | https://dael.euracoustics.org/confs/fa2025/data/articles/000726.pdf | `abrufe/ONeill_vanWalstijn_Ortiz_2025_BowingSensing_FA2025.pdf` |
| ON26 | Ó Néill u. a. (2026): „Bring Your Own Bow: Real-Time Bowing Parameter Estimation from String Sensor Data“, NIME ’26 (Titel aus den PDF-Metadaten; nur durchsucht) | https://nime.org/proceedings/2026/nime2026_99.pdf | `abrufe/ONeill_etal_2026_BringYourOwnBow_NIME.pdf` |
| MO15 | Robert Mores (2015): „Precise cello bowing pendulum“, Proceedings of the Third Vienna Talk on Music Acoustics, 16–19 Sept. 2015, Wien (invited paper) | https://viennatalk2015.mdw.ac.at/proceedings/ViennaTalk2015_submission_66.pdf | `abrufe/ViennaTalk2015_sub66.pdf` → Vorschlag `Mores_2015_PreciseCelloBowingPendulum_ViennaTalk.pdf` |
| AS88 | Anders Askenfelt (1988): „Measurement of the bowing parameters in violin playing“, STL-QPSR 29(1), 1–30 | (lokal) | `E:\archive\LumiViz\quellen\bogen-saite\Askenfelt_1988_BowingParametersViolin_QPSR.pdf` |
| SGA08 | Schoonderwaldt, Guettler, Askenfelt (2008): „An empirical investigation of bow-force limits in the Schelleng diagram“, Acta Acustica united with Acustica 94, 604–622 (nur Abstract S. 604 gelesen) | (lokal) | `…\Schoonderwaldt_Guettler_Askenfelt_2008_EmpiricalSchelleng.pdf` |
| GU97 | Knut Guettler (1997): „Bow notes“, Proceedings of the Institute of Acoustics | http://www.knutsacoustics.com/files/Bow-notes--I.O.A-1997-.pdf | `abrufe/Guettler_1997_BowNotes_IOA.pdf` |
| GU02 | Knut Guettler (2002): „The Bowed String — On the Development of Helmholtz Motion and On the Creation of Anomalous Low Frequencies“, Doctorate thesis, KTH Stockholm | https://knutsacoustics.com/files/thesis-guettler-020607.pdf | `abrufe/Guettler_2002_Thesis_KTH.pdf` |
| GUc | Knut Guettler (o. J.): „Some Physical Properties of the Modern Violin Bow“ (CISM-Beitrag nach dem Dateinamen; Jahr auf S. 1 nicht genannt) | https://knutsacoustics.com/files/some-bow-properties-cism.pdf | `abrufe/Guettler_oJ_SomeBowProperties_CISM.pdf` |
| GU92g | Knut Guettler (1992): „A Guide to Advanced Modern Double Bass Technique“, Yorke Edition — Kap. 10–11 (Scan; Seiten 2, 9–16 angesehen, gedruckt S. 84–98) | https://knutsacoustics.com/files/a-guide-chapter-10-11.pdf | `abrufe/Guettler_1992_GuideDoubleBass_Ch10-11.pdf` |
| GU92e | Knut Guettler (1992): „Electromyography and Muscle Activities in Double Bass Playing“, Music Perception 9(3), 303–310 (Scan; S. 303 angesehen) | https://knutsacoustics.com/files/guettler_1992_-emg-and-muscle-activities.pdf | `abrufe/Guettler_1992_EMGDoubleBass_MusicPerception.pdf` |
| AR26 | Diego Arbizu, Aimar Yeregui, Igor Saenz, Alicia Martínez-Ramírez, Montserrat Pàmies-Vilà (2026): „Force-sensing glove with real-time visual feedback for cello right-hand technique instruction“, Front. Psychol., DOI 10.3389/fpsyg.2026.1856906 | https://www.frontiersin.org/journals/psychology/articles/10.3389/fpsyg.2026.1856906/pdf | `abrufe/Frontiers_2026_CelloForceGlove.pdf` |
| PP13 | Filip Pantelić, Jurij Prezelj (2013): „Sound Generating Mechanism of the Double Bass“, Telfor Journal 5(2), 140ff. | https://journal.telfor.rs/Published/Vol5No2/Vol5No2_A11.pdf | `abrufe/Telfor_2013_Vol5No2_A11.pdf` → Vorschlag `Pantelic_Prezelj_2013_SoundGeneratingDoubleBass_Telfor.pdf` |
| BC26 | Homayoon Beigi, Grace Conneely (2026): „Learned Bow Control on a Measured Bowed-String Model …“, arXiv:2609.14990v4 (Modell, keine Spielermessung; nur durchsucht) | https://arxiv.org/pdf/2609.14990 | `abrufe/arXiv_2609.14990.pdf` |

Nur durchsucht, ohne verwertbare Zahl: Rasamimanana 2008 (Diss. Paris 6, Kraft nur in willkürlichen Einheiten,
`abrufe/Rasamimanana_2008_PhD_Paris6.pdf`), Mizuho & Sugiura 2024 (Violine, keine Stärkestufen,
`abrufe/Mizuho_Sugiura_2024_…pdf`), Guettler 2010 „Table for Rossing“, Guettler & Thelin ISMA 2010 (`ISMA2010_p15.pdf`,
Mehrklänge am Kontrabass, Kraft nur qualitativ), Bader & Mores 2018 (arXiv 1804.05695), vier Patente (US 5038662,
8109146, 7605317, 8084678; Text bei Google Patents: keine Kraftzahl), Becker/Rynar „On the Physiology of Bowing“
(Cello-Lehrwerk, nur Hebel und Pronation, keine Zahl), UNSW-Seite „Bows and strings“.

## Lücke 1 — Gemessene Bogenkraft am Kontrabass

**Antwort:** Keine Zahl gefunden; es gibt weder eine Messung an Spielern noch eine Angabe von Autoren noch eine
mechanische Schranke in Newton.

| Instrument | Größe | Zahl | Art der Zahl | Spieler | Bedingung | Quelle, Stelle | Datei | Marke |
|---|---|---|---|---|---|---|---|---|
| Kontrabass | Bogendruck | „BOW PRESSURE (arm weight)“ — keine Zahl | Lehrwerk, qualitativ | — | Abschnitt 10.8 „Choosing the point of contact“ | GU92g, gedr. S. 97 (PDF-S. 15) | `abrufe/Guettler_1992_GuideDoubleBass_Ch10-11.pdf`; Bild `seiten/Guettler_1992_GuideDoubleBass_Ch10_11_S0015_60dpi.png` | [Bild] |
| Kontrabass | Saitenimpedanz gegen Bogenmasse | „Double bass strings normally have characteristic transverse wave impedances ranging between 1.3 and 5.3 kg/s—that is 3.5 to 14 times higher than the 0.37 kg/s of the ‚heavy‘ violin G-string above—while the mass of a double bass bow is only two to three times higher than the mass of a violin bow.“ | Angabe des Autors | — | — | GU02, PDF-S. 17 | `abrufe/Guettler_2002_Thesis_KTH.pdf` | [wörtlich] |
| Kontrabass | Haarspannung des Bogens | nur in Schraubenschritten: Schraube „u koracima od po pola kruga“ (in halben Umdrehungen), „Jedan korak prouzrokuje pomeraj kobilice od oko 0,35 mm“ (ein Schritt verschiebt um etwa 0,35 mm) — keine Kraft | Messaufbau | — | Kap. 6.4 | Pantelić 2017 (Diss. Belgrad), gedr. S. 82 (PDF-S. 89) | lokal `…\Pantelic_2017_KorrelacijaKontrabas_Diss_Beograd.pdf` | [wörtlich] |
| Kontrabass | Messgerät | Mores’ Streichpendel: „facilitates bowing of all four classical instruments from violin to double bass“ — gemessen nur am Cello | Maschine | — | — | MO15, PDF-S. 5 (Abschnitt 3.2) | `abrufe/ViennaTalk2015_sub66.pdf`; Bild `seiten/ViennaTalk2015_sub66_S0005_110dpi.png` | [Bild] |

**Wo gesucht, ohne Zahl:** lokale PDFs Brown 2004, Pantelić 2017 (auch serbische Begriffe „sila pritiska gudala“,
„njutn“), Guettler/Buen/Askenfelt 2008; Guettlers Publikationsliste (`abrufe/knutsacoustics_publication-list.html`)
und daraus Dissertation, EMG-Studie (betrifft die linke Hand und den Rücken, S. 303), „Bow notes“, Lehrwerk Kap. 10
(Seiten 84–98 angesehen; Kap. 11 und das übrige Buch nicht); Pantelić & Prezelj 2013; Websuchen englisch, deutsch
(„Bogendruck Kontrabass Gramm“), französisch („pression d’archet contrebasse newtons“), japanisch („コントラバス 弓圧“)
und zu Streichmaschinen am Kontrabass. Die Suchmaschine fasste eine Stelle in ONW25 als „double the maximum bowing
force“ zusammen; am Seitenbild heißt der Satz „up to 13N at the centre – double the maximum bowing forces measurable at
the ends of the string“ — eine Messgrenze der Kraftdosen, **keine** Spielerkraft [Bild].

## Lücke 2 — Gemessene Bogenkraft am Cello

**Antwort:** Ein Cellist erreichte auf einem Messmonochord Spitzen um 4 N im Martelé und rund 1 N im Legato; am Cello
selbst ist nur die Schranke einer Streichmaschine belegt (bis 5 N, begrenzt durch die Steife des Bogens).

| Instrument | Größe | Zahl | Art der Zahl | Spieler | Bedingung | Quelle, Stelle | Datei | Marke |
|---|---|---|---|---|---|---|---|---|
| „Cello-Haltung“ am Monochord | Spitzenkraft Martelé | „the bowing force peaks at around 4N during martelé playing, well away from our saturation range of 6.5N“ | an einem Spieler gemessen | 1 (dritter Autor, „who is a cellist“) | Monochord mit Kraftdosen unter den Saitenlagern, in „upright angled cello orientation“ auf einem NS-Design-Cellostativ; vier kurze Passagen (sautillé, staccato, martelé, legato); Saite und Saitenlänge auf S. 2848 nicht genannt (ON26 S. 2: die frühere Kalibrierung „carried out on a 20 cm string“) | ONW25, S. 2848 (Abschnitt 3.2) und Abb. 7, S. 2849 | `abrufe/ONeill_…_FA2025.pdf`; Bilder `seiten/ONeill_vanWalstijn_Ortiz_2025_BowingSens_S0006_120dpi.png`, `…_S0007_120dpi.png` | [Bild] |
| dto. | Kraft je Strichart | Martelé ≈ 3,9 N (Spitze), Sautillé/Staccato ≈ 2 N (Spitzen), Legato ≈ 0,8–1,2 N | dto. | 1 | dto. | ONW25, Abb. 7, Feld F_b | dto. | [abgelesen] ±0,2 N |
| Cello (Cellobogen am Cello) | einstellbare Bogenkraft | „Bow forces can be adjusted from zero to 5 N and is typically limited by the bow stiffness.“ | Maschine / mechanische Schranke | — | Streichpendel, Gewicht als Bogenkraft, Waage misst | MO15, S. 5, Abschnitt 3.2 | `abrufe/ViennaTalk2015_sub66.pdf`; Bild `seiten/ViennaTalk2015_sub66_S0005_110dpi.png` | [Bild] |
| dto. | benötigter Messbereich | „a weight impulse of 10 N has been applied to S3 (1/60 of its operational range but twice the range needed for instrumentation)“ — also 5 N | Angabe des Autors | — | — | MO15, S. 5 | dto. | [Bild] |
| Cello | Griffkraft Zeigefinger/Daumen am Bogen (**nicht** Kraft auf die Saite) | Tab. 2: Übung 1 (Bogen ruhig halten) Zeigefinger max 7,33 ± 3,72 N, Daumen max 6,80 ± 6,18 N; Übung 2 (ausgehaltener Ton) 5,19 ± 2,69 / 6,69 ± 3,78 N | an Spielern gemessen, andere Größe | 5 Cellostudierende | Handschuh mit Kraftsensoren (FSR), leere G-Saite; Messbereich „2–7.5 N“ | AR26, S. 8 und Tab. 2 S. 11 | `abrufe/Frontiers_2026_CelloForceGlove.pdf` | [wörtlich] (Textebene) — nicht verwendbar als Bogenkraft |

Ablesung ONW25 Abb. 7 (120 dpi, ganze Seite): Teilstriche des Felds F_b bei Pixel y ≈ 346 (4 N), 366 (2 N), 387 (0 N),
also ≈ 10 px je N; Martelé-Spitze y ≈ 347, Legato-Band y ≈ 375–379. Ablesefehler ±2 px ≈ ±0,2 N. Die 4 N im Text der
Autoren decken sich damit.

**Wo gesucht, ohne Zahl:** Chudy (QMUL) mit Kraftdose am Cello — gesperrt (Liste unten); Pàmies-Vilà u. a. und das
Projekt „Beyond cello bowing“ (mdw) messen Bewegung, nicht Kraft (`abrufe/mdw_beyondcellobowing.html`); MRI-taugliches
Sensor-Cello (Hollinger u. a.) nur aus einer Suchmaschinen-Zusammenfassung: Bogenkraftsensor „good linearity in the 1–5
Newton range“ [nur Zusammenfassung], nicht abgerufen; Becker/Rynar (Lehrwerk Cello, keine Zahl); Patente; lokale
Dissertationen Galluzzo, Desvages, Percival.

## Lücke 3 — Verlauf über die Stärke

**Antwort:** Gemessen ist nur ein Crescendo pp → ff an der Violine (Askenfelt 1988, Abb. 5): die Kraft steigt etwa um
das 4- bis 9-Fache, während der Abstand zum Steg sich halbiert und die Geschwindigkeit sich verdreifacht; für Viola,
Cello und Kontrabass nichts gefunden.

| Instrument | Größe | Zahl | Art der Zahl | Spieler | Bedingung | Quelle, Stelle | Datei | Marke |
|---|---|---|---|---|---|---|---|---|
| Violine | Ablauf | „The up-bow crescendo was started with the bow about 35 mm from the bridge, the distance of which was roughly halved during the bow stroke. In combination with an accompanying threefold increase in bow velocity up to 0.3 m/s, a span in vibration level of approximately 20 dB was achieved. … reaching approximately 2.5 N at a maximum.“ | an einem Spieler gemessen | 1 (Name auf der Seite nicht genannt; Studie mit zwei Spielern) | Aufstrich-Crescendo, Abstrich-Diminuendo; Notenbild: Ganze, pp < ff > pp; Saite auf S. 21 nicht genannt (nach dem Notenbild tiefes G — [eigene Einschätzung]) | AS88, gedr. S. 20–21 (PDF-S. 22–23), Abschnitt C, Abb. 5 | lokal; Bilder `seiten/Askenfelt_1988_BowingParametersViolin_QP_S0022_110dpi.png`, `…_S0023_110dpi.png` | [Bild] |
| Violine | Abstrich-Variante | „In the reversed version starting with a down-bow, the changes in bow-bridge distance and bow velocity were more pronounced, which resulted in a slightly larger dynamic span of 25 dB.“ | dto. | 1 | dto. | AS88, gedr. S. 21 | dto. | [Bild] |
| Violine | Kraft, Aufstrich-Crescendo (Abb. 5 links) | pp-Beginn ≈ 0,3 N; nach dem Ansatz ≈ 0,7 N; ff-Spitze (am Frosch) ≈ 2,6 N; pp-Ende ≈ 0,5 N | dto. | 1 | dto. | AS88, Abb. 5, Feld „Bow force“ | Ausschnitt `seiten/Askenfelt1988_S23_Fig5_Kraftfeld_220dpi-23.png` | [abgelesen] ±0,1 N |
| Violine | Kraft, Abstrich-Crescendo (Abb. 5 rechts) | pp-Beginn ≈ 0,4 N; ff-Spitze (gegen die Spitze des Bogens) **≥ 3 N** — Spur oben flach am Rand des Felds (3 N), vermutlich abgeschnitten; pp-Ende ≈ 0,75 N | dto. | 1 | dto. | dto. | dto. | [abgelesen] ±0,1 N; Spitze nur als Untergrenze |
| Violine | kleinste Kraft (Maschine) | „The minimum bow force was found to be independent of bow velocity, which is in clear contradiction to Schelleng’s prediction.“ | Maschine | — | Streichmaschine, Violinsaiten | SGA08, S. 604 (Abstract) | lokal | [wörtlich] (Textebene) |

Ablesung AS88 Abb. 5 (Ausschnitt bei 220 dpi, Ursprung x = 280, y = 1350 der Seite): Teilstriche „3“, „2“, „1“, „0“ N
bei y ≈ 44, 75, 110, 140 Pixel, also ≈ 32 px je N, linear. Kurvenpunkte auf ±3 px gelesen (±0,1 N). Ein Versuch, die
Linien per Skript zu finden (`ablesen_askenfelt.py`), traf die Rasterlinien nicht sauber und wurde nicht verwendet.

**Steigt das Verhältnis zur kleinsten Kraft? [eigene Rechnung, nur für Abb. 5, Violine]** Gemessen: Kraft von pp nach
ff × 3,7 (ab 0,7 N nach dem Ansatz) bis × 8,7 (ab 0,3 N am Beginn), Abstand zum Steg × ½, Geschwindigkeit × 3 (Wortlaut
oben). Wie sich die kleinste Kraft F_min dabei ändert, hängt am Modell:

| Annahme über F_min | F_min pp → ff | Kraft / F_min, ff gegen pp |
|---|---|---|
| Schelleng klassisch, F_min ∝ v / β² | × 12 | × 0,3 bis 0,7 — fällt |
| gemessen unabhängig von v (SGA08), ∝ 1/β² beibehalten | × 4 | × 0,9 bis 2,2 — gleich bis leicht steigend |
| zum Vergleich F_max ∝ v / β | × 6 (F_max) | Kraft / F_max × 0,6 bis 1,5 — etwa gleich |

LumiViz rechnet seit BO22 a mit 1,4 (pp) bis 4 (ff), also einem Anstieg um × 2,9. Das liegt **über** allen drei Zeilen;
nur mit der mittleren Annahme und dem größten Kraftverhältnis kommt man in die Nähe (× 2,2). Belastbar ist das nicht:
ein Spieler, zwei Striche, Abstand und Geschwindigkeit nur als „roughly halved“ und „threefold“, und die β²-Abhängigkeit
der kleinsten Kraft ist für die gemessene Grenze hier nicht geprüft. Welche Zeile gilt, muss die LumiViz-Sitzung mit
der kleinsten Kraft **ihres** Kerns nachrechnen (dieselbe Änderung von β und v einsetzen).

**Wo gesucht, ohne Zahl:** Schoonderwaldt 2009 (Violine und Viola, pp/mf/f an denselben Tönen) — Dissertation bei DiVA
gesperrt (HTTP 403), JASA-Aufsatz nicht frei; Askenfelt 1989 (JASA 86, Teil II „dynamic range, and limits of bow
force“) — nicht frei gefunden; Rasamimanana 2008 (pp/mf/ff, aber nur Beschleunigung, Einheiten willkürlich); Young 2007
(MIT, gesperrt); Mizuho & Sugiura 2024 (keine Stärkestufen); Chudy/Dixon/Pérez 2013 (Cello, Kraft „increasing with
increasing dynamics“, aber „arbitrary units“ [nur Zusammenfassung]).

## Lücke 4 — Mechanische Obergrenze

**Antwort:** Belegt ist nur der Violinbogen und die 5-N-Grenze der Cello-Streichmaschine; für Haarspannung, Steife und
Gewicht von Cello- und Kontrabassbögen in Newton nichts gefunden.

| Instrument | Größe | Zahl | Art der Zahl | Quelle, Stelle | Datei | Marke |
|---|---|---|---|---|---|---|
| Violinbogen | Haarspannung | „With the hair tightened to normal tension (ca 60 N), the respective loads were 0.77, 1.26, and 1.85 N“ (für 1, 2, 3 mm Durchbiegung, Last nahe der Mitte; ohne Haar 0,77 / 1,49 / 2,26 N; nach Askenfelt 1995, „a student’s bow of Chinese origin“) | mechanische Messung, aus zweiter Hand | GUc, S. 7, Abschnitt 4.1 | `abrufe/Guettler_oJ_SomeBowProperties_CISM.pdf` | [Bild] |
| Violinbogen | Masse | Stange ohne Frosch und Haar „typically 36 to 41 grams“; Frosch „typically 15 – 19 grams“; Beispiel „a 60 gram bow“ | Angabe des Autors | GUc, S. 6–8 | dto. | [wörtlich] (S. 7 [Bild]) |
| Cellobogen am Cello | einstellbare Bogenkraft | „from zero to 5 N … typically limited by the bow stiffness“ | Maschine / mechanische Schranke | MO15, S. 5 | `abrufe/ViennaTalk2015_sub66.pdf` | [Bild] |
| Kontrabassbogen | Masse | „only two to three times higher than the mass of a violin bow“ | Angabe des Autors | GU02, PDF-S. 17 | `abrufe/Guettler_2002_Thesis_KTH.pdf` | [wörtlich] |
| Violine | übliche Kraft | „Normal bow forces range between 0.5 and 1.5 N for the violin“ | Angabe des Autors | GU97, S. 2 | `abrufe/Guettler_1997_BowNotes_IOA.pdf` | [wörtlich] (Textebene) |

Die Kraft, bei der die Haare an der Stange anliegen, fand ich für keinen Bogen als Zahl. Mit 60 g ≈ 0,59 N wäre das
Eigengewicht eines Violinbogens [eigene Rechnung]; für Cello- und Kontrabassbögen keine Masse aus einer Quelle gelesen.

## Am Schluss je Instrument ein Satz

- **Kontrabass:** Keine Zahl gefunden — weder gemessen noch genannt noch als Schranke; gesucht in Guettlers Arbeiten
  (Lehrwerk Kap. 10, Dissertation, EMG, „Bow notes“), Pantelić 2013 und 2017, Brown 2004, Patenten und Websuchen in vier
  Sprachen; die 8 N von LumiViz bleiben unbelegt.
- **Cello:** Gemessen ist eine Spitze um 4 N (Martelé, ein Cellist, Monochord statt Cello) und eine Maschinengrenze von
  5 N durch die Steife des Cellobogens; beides ist schwach (ein Spieler, kein Instrument bzw. keine Spielerkraft) und
  ist hier **nicht** gemittelt. Die heutigen 4 N von LumiViz liegen auf der gemessenen Spitze, 6 N über der
  Maschinengrenze von Mores [eigene Einschätzung].
- **Viola:** Nichts Neues (Schoonderwaldt 2009 nicht erreicht).
- **Violine:** Im Crescendo pp → ff an einem Spieler 2,6 N und ≥ 3 N als Spitze [abgelesen], also etwas über dem
  bekannten Bereich 0,5–2 N.

## Gesperrte Dateien zum Laden von Hand (geordnet nach Nutzen für Lücke 2, dann 3; für Lücke 1 keine)

| Rang | Quelle | Adresse (geprüft) | Fehler | wozu |
|---|---|---|---|---|
| 1 | Magdalena Chudy (2016): „Discriminating music performers by timbre: on the relation between instrumental gesture, tone quality and perception in classical cello performance“, PhD QMUL (Titel nach Suchmaschine) | https://webspace.eecs.qmul.ac.uk/s.e.dixon/phd/MagdalenaChudy-PhD-Thesis.pdf; https://qmro.qmul.ac.uk/xmlui/handle/123456789/18378 | curl-Fehler 56 / JavaScript-Prüfung | Kraftdose am Cello, sechs Cellisten [nur Zusammenfassung] — ob die Kraft in Newton steht, ist offen |
| 2 | Chudy, Dixon, Pérez (2013), ICA 2013 | https://webspace.eecs.qmul.ac.uk/s.e.dixon/pub/2013/Chudy-Dixon-Perez-ICA2013.pdf (DOI nicht geprüft) | Verbindung zurückgesetzt (wie in bs23) | Cello-Kraft je Stärke, laut Zusammenfassung „arbitrary units“ |
| 3 | Hollinger u. a., „The Design, Implementation, and Testing of a Sensorized MRI-Compatible Cello“ (NIME, Jahr nicht geprüft) | nur ResearchGate 281313156 gesehen, nicht abgerufen | — | Bogenkraftsensor am Cello, Bereich 1–5 N |
| 4 | Schoonderwaldt (2009): „The player and the bowed string: Coordination of bowing parameters in violin and viola performance“, JASA 126(5), 2709–2720, doi 10.1121/1.3203209 (so in ON26, Literatur [16]); Dissertation „Mechanics and acoustics of violin bowing“, KTH 2009 | http://kth.diva-portal.org/smash/get/diva2:133385/FULLTEXT01.pdf | HTTP 403 | Lücke 3: Viola und Violine, pp/mf/f an denselben Tönen |
| 5 | Askenfelt (1989): „Measurement of the bowing parameters in violin playing. II: Bow-bridge distance, dynamic range, and limits of bow force“, JASA 86(2), 503–516 (DOI 10.1121/1.398230 nur aus Zusammenfassung) | nicht frei gefunden | — | Lücke 3 |
| 6 | Demoucron (2008): „On the control of virtual violins“, Diss. KTH/Paris 6 | https://hal.science/tel-00349920/document; KTH urn:nbn:se:kth:diva-9424 | Bot-Prüfung (HAL) | Lücke 3, Violine |
| 7 | Demoucron, Askenfelt, Caussé (2009): „Measuring bow force in bowed string performance: Theory and implementation of a bow force sensor“, Acta Acust. united Acust. 95, 718–732 | https://hal.archives-ouvertes.fr/hal-00444903/file/DemBowForce.pdf | Bot-Prüfung (HAL) | Lücke 3 |
| 8 | Young (2007): „A methodology for investigation of bowed string performance through measurement of violin bowing technique“, PhD MIT | https://dspace.mit.edu/bitstreams/7d0f24a1-5cf6-434b-995f-649dd3068729/download | HTTP 405 „Human Verification“ | Lücke 3, Violine |
| 9 | Pantelić, Prezelj (2014): „Hair tension influence on the vibroacoustic properties of the double bass bow“, JASA EL 136(4), EL288, doi 10.1121/1.4896408 (DOI aus Suchtreffer) | nicht versucht (Verlag) | — | Lücke 4, Haarspannung Kontrabassbogen |
| 10 | UniBw München, `cello_2009_2.pdf` (Inhalt unbekannt) | https://www.rz.unibw-muenchen.de/lrt4/veroeffentlichungen/cello_2009_2.pdf | Zeitüberschreitung | unklar |

**Ladeliste Datensätze:** keine neuen gefunden (Zenodo 17207713 steht schon in bs23).

## Was nicht geliefert ist, und was die LumiViz-Sitzung nachprüfen muss

- **Nicht geliefert:** jede Zahl zum Kontrabass; Cello-Kraft am Instrument je Stärke und Saite; Bogenart (französisch,
  deutsch) und Ort am Bogen für Cello und Kontrabass; Haarspannung, Steife und Masse von Cello- und Kontrabassbögen.
- **Nachprüfen:** (1) die Ablesung in AS88 Abb. 5 am Ausschnitt `seiten/Askenfelt1988_S23_Fig5_Kraftfeld_220dpi-23.png`,
  besonders ob die rechte Spitze am Feldrand abgeschnitten ist; (2) die Rechnung „Kraft / F_min“ mit der kleinsten
  Kraft des eigenen Kerns und denselben Änderungen (β × ½, v × 3); (3) in ONW25, welche Saite und welche Länge das
  Monochord hatte — davon hängt ab, wie weit die 4 N auf ein Cello übertragbar sind; (4) ob Mores’ „typically limited by
  the bow stiffness“ für einen Cellobogen allgemein gilt oder nur für seinen Aufbau.
- **Dateien unter `abrufe/` mit Endung `.pdf`, die HTML-Fehlerseiten sind,** stehen in `abrufe/INDEX.md` unten markiert;
  sie gehören nicht in die Quellenablage.
