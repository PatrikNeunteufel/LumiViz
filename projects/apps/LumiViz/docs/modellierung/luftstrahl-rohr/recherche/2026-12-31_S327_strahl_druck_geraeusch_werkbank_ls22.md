> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-31_ls22_strahl_druck_geraeusch` (gestellt in
> LumiViz S327), Lauf vom 2026-12-31 bis 2027-01-01 (claude-opus-5-5).
> **Unverändert abgelegt in S327** — nur dieser Kopf ist dazugekommen.
> **Skripte, Seitenbilder, Abruflisten** liegen in der Werkbank unter `ergebnisse/2026-12-31_ls22_strahl_druck_geraeusch/`; die PDFs unter
> `…\cmake\quellen\luftstrahl-rohr\`, einige unter anderem Namen (`HERKUNFT.md` dort).
> **Auswertung:** [Quellen und Lücken der Klasse 9](../2026-12-31_S327_quellen_und_luecken.md).
>
> **Gegengelesen in S327 am Seitenbild:**
>
> - **Gestimmt haben:** Fletcher & Thwaites 1979 Gl. (14) bis (20), (37), Fig. 2, Fig. 9 und S. 333, auch der Hinweis, dass im letzten Absatz
>   kb gemeint ist; Price u. a. 2015 Gl. (7) bis (10); García u. a. 2011 Fig. 5
>   ([Tabelle](2026-12-31_S327_blasdruck_garcia_2011.tsv)), auch A6 im ff mit 2800 Pa.
> - **Der Satz „kein Tiefpass“ gilt nur mit dünnem Strahl.** Eine scharfe Grenze ist gemessen (2,1 bis 3,1 kHz bei 40 bis 100 Pa); wo sie an
>   einer Blockflöte liegt, hängt an der Breite b am Labium, und die ist nicht gemessen. Mit dem in Fig. 9 gemessenen b statt 2h/5 liegt sie
>   um fast die Hälfte tiefer.
> - **Price nennt das Strahlmodell selbst halb-empirisch** (S. 15) und braucht einen unerklärten Faktor 0,145.
> - **Nicht gegengelesen:** Thwaites & Fletcher 1982, Ernoult 2016, Hirschberg & Verge 1995 Fig. 1, Rucz 2023, Scavone 2005, die Rechnung
>   `strahl_verstaerkung.py` (nur ihre Formeln mit der Quelle verglichen).

---

# Bericht ls22: Strahl, Blasdruck und Geräusch der Flöten und Labialpfeifen

> **Auftrag:** `auftraege/2026-12-31_ls22_strahl_druck_geraeusch.md` (Reihe `luftstrahl-rohr`, Lücken L5 bis L9 aus S327)  
> **Datum:** 2026-12-31 / 2027-01-01  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 15 Websuchen (14 standard, 1 extended), 3 WebFetch (2 davon HTTP 403), 15 Abrufe mit `curl` (12 abgelegt,
> 2 × HTTP 403, 1 × Schreibfehler und Wiederholung); 7 lokale PDFs aus `…\cmake\quellen\luftstrahl-rohr\` durchsucht, 3 davon
> am Seitenbild gelesen. **Nicht erreicht:** de la Cuadra 2005 (Dissertation; CCRMA-Seite HTTP 403), Nolle 1998, Mattingly &
> Criminale 1971, Yoshikawa 1998, Verge 1994/1995, Blanc u. a. 2014 (HAL ohne Volltext), Rucz u. a. 2025 und ein Aufsatz von 2021
> in Acta Acustica (beide HTTP 403, Bot-Sperre nicht umgangen).  
> **Ergebnis in einem Satz:** Die Instabilität des Strahls gibt **keinen** Tiefpass bei 2,4 bis 4,3 kHz her. Ein belegter Ersatz
> mit derselben Steigung von −6 dB/Oktave ist aber der Ansatz von Fletcher, Nolle und Price: Der Strahl folgt der akustischen
> **Auslenkung**, nicht der Schnelle.

Der Auftrag ist klar. Abgearbeitet sind alle fünf Punkte. Die Punkte 3 und 4 sind nur mit Ersatz oder gar nicht belegt.

## Gelesene Quellen

| Kurz | Autor(en), Jahr, Titel (wie auf der ersten Seite) | URL | Datei |
|---|---|---|---|
| F&T 1979 | N. H. Fletcher and S. Thwaites, Acustica Vol. 42 (1979), „Wave Propagation on an Acoustically Perturbed Jet“ | https://openresearch-repository.anu.edu.au/bitstream/1885/213625/1/Fletcheretal1979a.pdf | `abrufe/Fletcher_Thwaites_1979_JetWaveAmplification_Acustica42.pdf` |
| T&F 1982 | S. Thwaites and N. H. Fletcher, „Wave Propagation on Turbulent Jets: II. Growth“ (Acustica 51, 1982, laut Eintrag im Repositorium) | https://openresearch-repository.anu.edu.au/bitstreams/8b210b1f-63af-4695-9c79-22867a30d5ed/download | `abrufe/Thwaites_Fletcher_1982_TurbulentJetsGrowth_Acustica51.pdf` |
| Price 2015 | John C. Price, William A. Johnston, Daniel D. McKinnon, „Linear-response reflection coefficient of the recorder air-jet amplifier“ (Revised version, Oct. 10, 2015; arXiv 1502.02170) | https://arxiv.org/pdf/1502.02170 | `abrufe/arXiv1502.02170_RecorderJetAmplifierReflection.pdf` |
| Ernoult 2016 | Augustin Ernoult, „Régimes non-stationnaires dans les instruments à embouchure de type flûte.“ (Dissertation, Université Pierre & Marie Curie, HAL tel-01430674) | https://hal.sorbonne-universite.fr/tel-01430674v1/file/these-augustin-ernoult.pdf | `abrufe/Ernoult_2016_These_RegimesNonStationnaires.pdf` |
| García 2011 | Francisco García, Leny Vinceslas, Josep Tubau, Esteban Maestre, „Acquisition and study of blowing pressure profiles in recorder playing“, NIME 2011, Oslo, S. 124–127 | https://zenodo.org/records/1178025/files/nime2011_124.pdf | `abrufe/Garcia_etal_2011_RecorderPressureDatabase_NIME.pdf` |
| V&H 1995 | A. Hirschberg, M.P. Verge, „Turbulence Noise in Flue Instruments“, ISMA 95, Dourdan 1995 (HAL hal-01157132) | https://hal.science/hal-01157132/document | `abrufe/Verge_Hirschberg_1995_TurbulenceNoiseFlue_hal-01157132.pdf` |
| Scavone 2005 | Scavone & da Silva, „Frequency Content of Breath Pressure and Implications for Use in Control“, NIME 2005, Vancouver (Autoren laut Suchtreffer; die erste Seite ist nicht am Bild gelesen) | https://www.nime.org/proceedings/2005/nime2005_093.pdf | `abrufe/Scavone_daSilva_2005_BreathPressureFrequency_NIME.pdf` |
| Rucz 2023 | Péter Rucz, Elena Esteve Fontestad, Judit Angster, András Miklós, „An improved scaling method for wooden flue organ pipes“, Forum Acusticum 2023, Turin, S. 4447–4454 (CC BY laut erster Seite) | https://dael.euracoustics.org/confs/fa2023/data/articles/000917.pdf | `abrufe/FA2023_000917.pdf` |
| Bak o. J. | Niels Bak, „Investigating the influence of blowing technique on pitch and tone in recorder playing“, ARIPUC, S. 307 ff. (Jahrgang auf S. 1 nicht gelesen) | https://tidsskrift.dk/ARIPUC/article/download/130919/176536/278619 | `abrufe/ARIPUC_130919_recorder.pdf` |
| Chin & Xia | Daniel Chin, Gus Xia, „Measuring a Six-hole Recorder Flute's Response to Breath Pressure Variations and Fitting a Model“ (arXiv 2107.08727) | https://arxiv.org/pdf/2107.08727 | `abrufe/arXiv2107.08727_SixHoleRecorderBreathPressure.pdf` |
| Auvray 2015 | lokal: `Auvray_etal_2015_VocalTractRecorder_arXiv1601.05545.pdf` (S. 8–10 gelesen) | – | `…\quellen\luftstrahl-rohr\` |
| Ségoufin 2000 | lokal: `Segoufin_2000_These_LAM.pdf` (S. 80–81, 99–100 gelesen; Textebene falsch kodiert) | – | `…\quellen\luftstrahl-rohr\` |
| dlC&V 2008 | lokal: `DelaCuadra_Vergez_2008_JetVisualization_arXiv0811.0333.pdf` (S. 1–2, 8–10 gelesen) | – | `…\quellen\luftstrahl-rohr\` |

Chin & Xia, Bak o. J. und Rucz 2023 waren für die Fragen kaum ergiebig (siehe Punkte 2 und 3). Die Prüfsummen stehen in
`abrufe/INDEX.md`.

---

## Punkt 1: Verstärkung des Strahls bei hohen Strouhal-Zahlen

### Was die Vorlage tut (Bezug)

`Luftstrahl.cpp` Z. 147–151 [wörtlich, Code]: η = (h/U_j)·v(t−τ)·e^(α_i·W) mit festem α_i = 350/m, danach ein Tiefpass erster
Ordnung bei f_j = 0,1·U_j/W. Der Druck folgt bei den Flöten aus κ = τ/T = 0,26 und c_p = 0,4·U_j (Z. 98). Daraus folgt
f₁ = 0,104·U_j/W, also **f_j/f₁ = 0,1/0,104 = 0,96**: Die Ecke des Tiefpasses liegt immer etwa auf dem Grundton der gespielten Note,
dort mit −45° Phase [eigene Rechnung]. Der Tiefpass dämpft also schon die zweite Harmonische um rund 7 dB und verschiebt die
Phase jeder Harmonischen um 63° bis 89°.

### Was die Quellen sagen

| Größe | Wert | Quelle, Stelle | Marke |
|---|---|---|---|
| Wachstumsrate, Bickley-Profil | μ·b ≈ 0,74·[1 − exp(−3·k·b)] − 0,37·k·b, gültig für 0,1 ≤ kb ≤ 2 (Gl. 14) | F&T 1979 S. 326 | [wörtlich], am Bild |
| dasselbe, Maximum und Nullstelle | Maximum μb = 0,396 bei kb = 0,597; μb(2) = −0,002 | aus Gl. 14 | [eigene Rechnung]; passt zu Fig. 2 (Spitze ≈ 0,4 nahe kb 0,6, null bei 2) |
| Phasengeschwindigkeit | u ≈ 0,65·(J·ω)^(1/3) für 0,4 ≤ kb ≤ 2 (Gl. 15); u ≈ 0,82·(J·ω/V)^(1/2) ≈ 0,95·(b·V·ω)^(1/2) für 0 ≤ kb ≤ 0,4 (Gl. 16); „take whichever … predicts the lower velocity“ | F&T 1979 S. 326 | [wörtlich], am Bild |
| Aufweitung des Strahls | b = 3,635·(ν²/J)^(1/3)·x^(2/3) (Gl. 12); V(0) = 0,4543·(J²/(νx))^(1/3) (Gl. 11); p₀ = ρJ/(4l) (Gl. 17); x₀ ~ 0,14·J^(1/2)·l^(3/2)/ν (Gl. 20) | F&T 1979 S. 325–326 | [wörtlich], am Bild |
| Gesamtverstärkung | G = ∫ μ(x) dx von x₀ bis x₀+L (Gl. 25); für festes L gibt es eine Frequenz mit größtem G, „decreasing for both higher and lower frequencies“ | F&T 1979 S. 327 | [wörtlich], am Bild |
| Auslenkung am Labium | y(L) ≈ (v/ω)·exp(G) (Gl. 37), v = Schnelle der Querströmung | F&T 1979 S. 333 | [wörtlich], am Bild |
| Grenze, gemessen | „propagation and growth ceases for values of kb lying between about 1.2 for the 1 mm jet and 2.5 for the slower of the two 0.5 mm jets“ | F&T 1979 S. 333 | [wörtlich], am Bild |
| Grenzfrequenz, gemessen | 2680 Hz (Schlitz 1 mm, b ≈ 0,7 mm, 100 Pa); 3130 Hz (0,5 mm, b ≈ 0,45 mm, 80 Pa); 2120 Hz (0,5 mm, 40 Pa); Strahl 8 mm lang | F&T 1979 Fig. 9, S. 333 | abgelesen, ±25 Hz; [Tabelle](strahl_grenze_fletcher_1979.tsv) |
| Verstärkung oberhalb kb ≈ 0,6, gemessen | μb steigt auf 0,5 bis 0,7 und bleibt dort „until the sharp drop to zero at the high frequency limit“; die Theorie fällt dort schon | F&T 1979 S. 333 | [wörtlich], am Bild |
| turbulenter Strahl | „μ b rises to a peak value near 0.5 for values of the Strouhal number k b near 0.6, then falls towards zero, or may even become negative, for k b greater than about 2“ | T&F 1982, Zusammenfassung S. 1 (Textebene aus OCR; die deutsche Fassung sagt dasselbe) | [wörtlich], nicht am Bild |
| Strahlmodell mit Auslenkung | ξ(s) = a·(1 − e^(μs)·e^(−iωs/c_p)) (Gl. 7), a = q/(iωWH) (Gl. 8), daraus J(ω) = −g·(U₀/W)·(1/iω)·(1 − e^(μW̃)e^(−iωW̃/c_p)) (Gl. 10); b = 2h/5, U₀ = √(2P/ρ) | Price 2015 S. 14–16 | [wörtlich], am Bild |
| Befund an einem Blockflötenkopf | die Spitzen im zweiten Bereich der Verstärkung sind im Modell zu hoch („for example see Fig. 8, 70 Pa, 1000-1500 Hz“), „suggesting that the modeled sinuous mode growth rate μ may be too large at higher frequencies“; Grenzen der Verstärkung im Modell „at frequencies that are too high, especially at higher Strouhal numbers“; nötiger Faktor g = 0,145 | Price 2015 S. 20–21 | [wörtlich], am Bild |
| Spanne aus Messungen | 0,2 < c_p/U_j < 0,6 und 0,2 < α_i·h < 0,6; gemessene Werte „moins dépendants du nombre de Strouhal que ce qui est prévu par la résolution de l'équation de Rayleigh [Cua06]“ | Ernoult 2016 S. 19 (PDF-S. 28) | [wörtlich], am Bild |
| Rayleigh, Bickley (gerechnet) | −α_i·b bis ≈ 0,28 bei ωb/⟨u⟩ ≈ 0,25, bei 0,8 noch ≈ 0,14; im Text „−α_i ∼ 0.3/h“, „c_p ∼ 0.4⟨u⟩“ | Auvray 2015 Fig. 7 und S. 10 | Kurve abgelesen, ±0,02, grob (110 dpi); Text [wörtlich] |
| Konvektion gemessen | c_p/U_b ≈ 0,4 (laminar, Re 500), ≈ 0,3 (turbulent, Re 3000), fast unabhängig von der Frequenz | dlC&V 2008 S. 9 | [wörtlich], am Bild |

**Unstimmigkeiten in den Quellen:**

- F&T 1979 S. 333, letzter Absatz, schreibt „μb ≲ 0.6“, „μb ≈ 2“, „0.6 < μb < 2“. Gemeint ist nach dem Absatz davor und Fig. 2
  **kb**.
- dlC&V 2008 S. 2 definiert St ≜ f·h/U_b. Die angegebenen Paare passen aber nur zu ω·h/U_b: 448 Hz ↔ St 0,367 bei h = 1 mm und
  U_b ≈ 7,5 m/s; 70 bis 1400 Hz ↔ 0,05 bis 1,15 [eigene Rechnung].
- Auvray Fig. 7 hat die Spitze bei −α_i·b ≈ 0,28, F&T Gl. 14 bei μb ≈ 0,40. F&T rechnet aus der zeitlichen Lösung um
  (μ = k·c_i/c_r, Fig. 2), Auvray löst räumlich. Die Lage der Spitze stimmt überein (kb 0,6 ↔ ωb/U ≈ 0,24 bei u ≈ 0,4·U)
  [eigene Einschätzung].

### Rechnung: Wachstumsrate in SI-Einheiten und Vergleich mit dem Tiefpass

**Formel** (F&T 1979 Gl. 14–16, mit b = 2h/5 und V = U_j nach Price 2015 S. 16):

    U_j = √(2P/ρ),   b = 0,4·h,   J = (4/3)·U_j²·b        [J für das Bickley-Profil: ∫sech⁴ = 4/3, eigene Rechnung]
    u(ω) = min( 0,65·(J·ω)^(1/3),  0,95·(b·U_j·ω)^(1/2) )      [m/s]
    kb   = ω·b/u(ω)
    μ(ω) = [0,74·(1 − e^(−3·kb)) − 0,37·kb] / b                [1/m],  gültig 0,1 ≤ kb ≤ 2 (darüber Dämpfung)

**Gültigkeit:** laminarer, ebener Strahl mit Bickley-Profil, kleine Auslenkung (≲ b, F&T S. 333), Strecke ohne nennenswerte
Aufweitung. F&T prüfen bis 3 kHz und bis etwa 100 Pa (Fig. 9); T&F 1982 finden für turbulente Strahlen dieselbe Form. Blockflöten
spielen nach V&H 1995 S. 3 bei 1000 < Re < 2000, also laminar bis zum Labium [wörtlich]; Querflöten und große Pfeifen liegen über
3000.

**Probe:** [strahl_verstaerkung.py](strahl_verstaerkung.py), Ergebnis in [strahl_verstaerkung.tsv](strahl_verstaerkung.tsv),
125 Hz bis 16 kHz. Gerechnet sind drei Fassungen der Quelle:

- **v:** Der Strahl folgt der Schnelle, so wie in der Vorlage und bei de la Cuadra (Ernoult Gl. 2.13). Verstärkung e^(μW).
- **a:** Der Strahl folgt der Auslenkung (F&T Gl. 37, Price Gl. 7): |1 − e^(μW)·e^(−iωW/u)|/ω, b fest.
- **a, aufweitend:** wie **a**, aber mit b(x) nach Gl. 12, 17, 20, 23, 24 und G nach Gl. 25.

Alle Werte in dB, bezogen auf 500 Hz:

| Fall | f | Vorlage (TP · e^(350W)) | Quelle **v** | Quelle **a** | **a**, aufweitend | kb (b fest) | μ (b fest) |
|---|---|---|---|---|---|---|---|
| Vorgabe der Vorlage, C5: h 1,0 mm, W 4,0 mm, U_j 20,1 m/s (244 Pa), f_j = 503 Hz | 0,5 kHz | 0 (TP −3,0 dB, −45°) | 0 | 0 | 0 | 0,26 | 766 /m |
| | 1 kHz | −4,0 | +4,6 | −1,5 | −2,4 | 0,37 | 900 /m |
| | 2 kHz | −9,3 | +7,7 | −4,9 | −6,1 | 0,55 | 987 /m |
| | 4 kHz | −15,1 | +4,8 | −13,4 | −14,6 | 0,88 | 904 /m |
| Sopran (Blanc 2010), C5: h 0,67 mm, W 4,45 mm, 373 Pa, f_j = 559 Hz | 0,5 kHz | 0 | 0 | 0 | 0 | 0,19 | 949 /m |
| | 1 kHz | −3,7 | +8,5 | +2,3 | +0,6 | 0,27 | 1169 /m |
| | 2 kHz | −8,8 | +16,0 | +3,8 | +0,3 | 0,39 | 1362 /m |
| | 4 kHz | −14,6 | +20,4 | +2,2 | −2,7 | 0,58 | 1476 /m |
| Sopran (Blanc 2010), C6: 811 Pa, f_j = 825 Hz | 0,5 kHz | 0 | 0 | 0 | 0 | 0,16 | 830 /m |
| | 1 kHz | −2,6 | +8,4 | +2,2 | +0,7 | 0,23 | 1046 /m |
| | 2 kHz | −7,0 | +16,6 | +4,4 | +1,2 | 0,32 | 1260 /m |
| | 4 kHz | −12,5 | +23,0 | +4,8 | +0,1 | 0,45 | 1425 /m |

Grenze des Wachstums nach der Formel (b fest) [eigene Rechnung]:

| Fall | kb = 1,2 (gemessene Untergrenze) | kb = 2 (Theorie) |
|---|---|---|
| Vorgabe der Vorlage, C5 | 6,4 kHz | 13,7 kHz |
| Sopran C5 | 11,8 kHz | 25,3 kHz |
| Sopran C6 | 17,3 kHz | 37,3 kHz |
| F&T Fig. 9a (zum Prüfen), b = 0,4 mm angesetzt | 4,1 kHz | 8,8 kHz |
| dasselbe mit dem gemessenen b = 0,7 mm (f_c ∝ 1/b) | 2,3 kHz | 5,0 kHz |

**Gegenprobe:** Mit dem gemessenen b schließt die Formel die gemessene Grenze von 2680 Hz (Fig. 9a) zwischen kb = 1,2 und 2 ein. Mit
b = 2h/5 liegt sie um das 1,5- bis 3,3-Fache zu hoch. **Wie breit der Strahl am Labium einer Blockflöte wirklich ist, ist nicht
belegt.** Damit die Grenze an der Sopranflöte bei C6 unter 4,3 kHz fällt, müsste b ≥ 1,07 mm sein (1,6·h), bei C5 b ≥ 0,73 mm
(1,1·h) [eigene Rechnung, f_c ∝ U_j/b].

### Abweichungen der eigenen Umsetzung von der Quelle (Regel 9)

1. **b fest = 2h/5** (Verge, Price), statt der Aufweitung nach F&T Gl. 12. Die aufweitende Fassung ist mitgerechnet. Dort ist
   b(x₀) = 0,33 mm (Sopran) bis 0,49 mm (h = 1 mm), x₀ = 37 bis 66 mm. Gl. 20 ist in der Quelle nur eine Abschätzung („~“).
2. **J aus dem Bickley-Profil** (4/3·U²·b) in der festen Fassung; F&T nehmen J aus dem Kolbenprofil (Gl. 17). In der aufweitenden
   Fassung ist Gl. 17 verwendet.
3. **Übergang zwischen Gl. 15 und 16** über „das kleinere u“ (so F&T S. 326), nicht über x_c nach Gl. 19.
4. Gl. 14 ist auch **unter kb = 0,1** verwendet (bei 125 Hz am Sopran). Die Quelle nennt dort „some uncertainty“.
5. Bei F&T gemessen, in Gl. 14 nicht enthalten: μb bleibt bei 0,5 bis 0,7 bis zur Grenze. Die Formel **unterschätzt** μ oberhalb
   kb ≈ 0,6. Price findet dagegen ein zu großes μ bei 1 bis 1,5 kHz. Die Messungen widersprechen sich hier.
6. Kein Ton gerechnet. Ob eine Fassung im Modell die Moden bei 2,4 bis 4,3 kHz unterdrückt, muss LumiViz am Modell prüfen.

### Antwort: Genügt eine Formel, um den Tiefpass zu ersetzen?

- **Die Wachstumsrate allein: nein.** Bei Flötenparametern steigt μ von 0,5 bis 4 kHz (kb 0,16 bis 0,9, unter dem Maximum). In der
  Fassung **v** wächst die Verstärkung dort um +5 bis +23 dB, statt wie in der Vorlage um 12 bis 15 dB zu fallen. Die Grenze der
  Instabilität liegt bei b = 2h/5 über 6 kHz. Das gilt für die Quelle mit b = 2h/5. Mit einem breiteren Strahl am Labium sinkt die
  Grenze (siehe oben).
- **Der Ansatz mit Auslenkung (F&T Gl. 37, Price Gl. 7–10): mit Einschränkung ja.** Er enthält einen belegten Faktor 1/ω, also
  dieselbe Steigung von −6 dB/Oktave wie der Tiefpass. Mit den Vorgaben der Vorlage (h 1 mm, U_j 20 m/s) liegt er bei 1, 2 und
  4 kHz 2,5, 4,4 und 1,7 dB über der Vorlage, also nahe am heutigen Tiefpass. Bei der Sopranflöte nach Blanc (dünnerer und
  schnellerer Strahl) gleicht das steigende μ den Faktor 1/ω bis 4 kHz aus, der Verlauf bleibt flach (0 bis +5 dB).
  Belegt ist dabei auch die **Phase**: Statt der festen −45° bis −89° des Tiefpasses kommt sie aus u(ω), denn c_p/U steigt mit der
  Frequenz von 0,14 auf 0,41 (Sopran C6, 0,5 bis 4 kHz).
- **Folge für LumiViz** [eigene Einschätzung]: Fachlich richtiger als der Tiefpass ist es, die Querströmung als Auslenkung
  einzukoppeln (a = v/(iω)) und μ(ω), u(ω) nach F&T Gl. 14–16 zu rechnen. Die Vorlage setzt heute η₀ = h·v/U_j (de la Cuadra).
  Ob das allein die hohen Moden unterdrückt, ist nicht belegt. Price zeigt an einem echten Blockflötenkopf, dass das Modell oberhalb
  1 kHz eher **zu viel** verstärkt. Das spricht für einen weiteren Verlust oberhalb 1 kHz, für den keine Quelle eine Formel gibt.
  Kandidaten aus den Quellen sind die Fasen (Blanc u. a. 2014, Faktor ≈ 2 bei 45°, Price S. 22) und die Impedanz des Fensters
  (L4).

---

## Punkt 2: Blasdruck je Note an der Blockflöte, pp und ff

Neu ist eine **dritte Messung zur Lage**, mit drei Stärken: García 2011 Fig. 5 („Full Legato“), eine Altblockflöte, ein
Berufsspieler, Mittelwert des Drucks im stabilen Teil jeder Note über die ganze Datenbank (rund 10 000 Noten).
**Instrument:** Altblockflöte, umgebaut von Josep Tubau, Druck im Mund über einen Kanal im Block gemessen (S. 125)
[wörtlich]. **Hersteller und Stimmton sind im Aufsatz nicht genannt** (gesucht nach 415, 440, Hersteller; kein Treffer).

Abgelesen aus Fig. 5 oben links (Seitenbild
[`seiten/Garcia2011_Fig5_FullLegato_400dpi_x1640_y40-4.png`](seiten/Garcia2011_Fig5_FullLegato_400dpi_x1640_y40-4.png); 0 Pa bei
y = 705 px, 3000 Pa bei y = 359 px; Ablesefehler ±26 Pa; ganze Tabelle mit Pixeln in
[blasdruck_garcia_2011.tsv](blasdruck_garcia_2011.tsv)):

| Note | pp | mf | ff | ff/pp | zum Vergleich: Blanc (Spieler, Alt) | Bak (rein, künstlich) |
|---|---|---|---|---|---|---|
| F♯4 | 113 Pa | 199 Pa | 251 Pa | 2,2 | F4: 464 Pa | F4: 55 Pa |
| C5 | 156 Pa | 260 Pa | 555 Pa | 3,6 | 665 Pa | 124 Pa |
| G5 | 251 Pa | 425 Pa | 763 Pa | 3,0 | – | – |
| C6 | 321 Pa | 529 Pa | 858 Pa | 2,7 | 1117 Pa | 178 Pa |
| F6 | 650 Pa | 806 Pa | 1474 Pa | 2,3 | 1601 Pa | 328 Pa |
| A6 | 902 Pa | 1153 Pa | 2800 Pa | 3,1 | – | – |

- **Lage:** Im *mf* liegt García beim 2,1- bis 3,6-Fachen von Bak und beim 0,4- bis 0,5-Fachen von Blanc. Das *ff* liegt nahe bei Blanc
  (C6: 858 gegen 1117 Pa). Baks „im Stück 200 bis 400 Pa um A5 bis D6“ passt zu Garcías *pp* bis *mf* [eigene Rechnung].
- **Spanne der Stärke:** ff/pp = 2,0 bis 3,6 über den Umfang, also etwa das Doppelte bis Dreifache. Das ist mehr, als Fletcher 1975
  bei drei von vier Querflötisten findet (0,9 bis 2,1; Spieler D bis 3,4; Tabelle in S327).
- **Anstieg:** Am stärksten oberhalb D6 (F6, A6), in allen drei Stärken. Die Autoren nennen den Verlauf „pitch-exponential“ (S. 127)
  [wörtlich].
- **Pegel im leisesten und lautesten Ton: nicht gefunden.** García gibt keine Schallpegel an (Suche nach „dB“: kein Treffer). Bak o. J.
  nennt nur 132,6 dB und 93,6 dB für den Grundton im Versuch mit künstlichem Mund (S. 311) [wörtlich], keinen Spielpegel.
- **Grenze:** ein Spieler, Mittel über alle Artikulationen der Datenbank derselben Kategorie, Mundraum-Druck (nicht im Kanal).

---

## Punkt 3: Labialpfeife, Prinzipal 8′, eine Reihe

**Nicht gefunden** für einen Prinzipal 8′. Gefunden ist nur ein Ersatz an Holzpfeifen:

| Größe | Wert | Quelle | Marke |
|---|---|---|---|
| Mundbreite | 4/16 des Umfangs einer zylindrischen Bezugspfeife (Diapason), in der Reihe 4/17 bis 4/20 | Rucz 2023 S. 4450 | [wörtlich], am Bild |
| Aufschnitt | 2/7 der Mundbreite (Bezugspfeife); 18,6 bis 25,1 mm in der ersten Reihe | ebd., Table 1 | [wörtlich], am Bild |
| Fußloch | ≈ 22 mm bei allen Pfeifen; Fußhöhe ≈ 72 mm | ebd. S. 4450 | [wörtlich], am Bild |
| Wind | 700 Pa im Windkasten, „the voicing wind pressure for the 1st series“ | ebd. S. 4452 | [wörtlich], Textebene |
| Kernspalt | nicht angegeben | ebd. | – |

**Warum nur Ersatz:** Es sind fünf Holzpfeifen **desselben Tons** (4′ C, ≈ 131 Hz) mit verschiedener Breite, keine Reihe über den
Umfang. Die Aufschnitt-Regel 2/7 = 0,29 der Mundbreite liegt etwas unter den VAO-Werten (0,32 bis 0,33). **Suchwege:** eine Websuche
(Principal 8′, cut-up, foot hole, wind, Rucz, Angster). Rucz u. a. 2025 (Acta Acustica 9, 10, DOI 10.1051/aacus/2024084, laut
Suchtreffer) handelt ebenfalls von Holzpfeifen; HTTP 403. Töpfer 1855 ist nicht gesucht.

---

## Punkt 4: Shakuhachi

**Nicht gefunden.** Weder Winkel und Breite der Anblaskante noch Lippenabstand, Lippenöffnung oder Blasdruck je Register sind in
einer gelesenen Quelle gemessen. Zwei Suchen (englisch; japanisch mit 尺八, 歌口, 吹奏圧) liefern nur Beschreibungen ohne Messung.
Dazu gehört ein Kantenschnitt „at about a 30-degree angle“ in einer Wikipedia-Kopie [nur Zusammenfassung, kein Beleg]. Ein Aufsatz
von 2021 in Acta Acustica (Querflötenkopf mit Spieler: Strahlwinkel, Versatz, Lippenabstand; aacus200035) wäre ein Ersatz für den
Lippenabstand, HTTP 403. Als Ersatz bleibt nach S327 der Druck der Querflöte. Ernoults Spanne 0,2 < c_p/U_j < 0,6 gilt für alle
Flöten mit Strahl, nicht für die Shakuhachi im Besonderen.

---

## Punkt 5: Geräusch und Flatterzunge

### Anblasgeräusch

| Größe | Wert | Quelle | Marke |
|---|---|---|---|
| Spektrum im Rohr, 2500 Pa, kleine Pfeife wie eine Blockflöte (0,283 m), 50,25 mm vor dem offenen Ende | stärkste Harmonische ≥ 150 dB (abgeschnitten), dann 144 dB (≈ 2,2 kHz), 120, 110, 108, 105 dB bis ≈ 6,5 kHz; Rauschboden ≈ 85 dB unter 2 kHz, ≈ 70 bis 75 dB um 3 bis 4 kHz, 75 bis 85 dB bis 8 kHz, über 8,1 kHz bis ≈ 95 dB (Quermoden) | V&H 1995 Fig. 1, S. 2 | abgelesen grob vom Seitenbild (100 dpi), ±2 dB, ±150 Hz |
| Abstand Harmonische zu Rauschboden | ≈ 60 dB bei der Spitze um 2,2 kHz, ≈ 25 bis 45 dB bei den vier folgenden Spitzen (3,2 bis 6,5 kHz) | aus der Zeile darüber | [eigene Rechnung]; **je Spektrallinie, Auflösung der FFT nicht angegeben**, daher kein Bandpegel |
| Gesetz der Quelle | Dipol, Amplitude ∝ U_j²; Maximum bei St = f·h/U_j ≈ 0,08 bis 0,03 (sinkt mit steigendem Druck, 400 bis 6080 Pa) | V&H 1995 S. 2 und 4, Fig. 3 | [wörtlich], am Bild |
| Laminar oder turbulent | Blockflöten 1000 < Re < 2000, Strahl laminar bis zum Labium; Querflöten und große Pfeifen Re ≫ 3000, Geräusch „very characteristic of the timbre“; 60 Pa ↔ 10 m/s ↔ Re 700 (h = 1 mm) | V&H 1995 S. 3 | [wörtlich], am Bild |

Die Amplitude der Quelle in Fig. 3 und 5 (Größenordnung 10⁻⁴) ist „dimensionless“, ihre Normierung wird im Aufsatz nicht genannt.
Ohne sie lässt sich kein Pegel in SI angeben. Vermutet ist Δp/(ρU_j²), **nicht belegt**. Brauchbar für LumiViz sind das Gesetz
(∝ U_j², Dipol am Mund, Spitze bei St ≈ 0,03 bis 0,08) und der Abstand im Spektrum. Der Bandpegel fehlt.

### Flatterzunge

| Größe | Wert | Quelle | Marke |
|---|---|---|---|
| Frequenz | „Flutter tongue rates are estimated to approach 50 Hz without excessive effort“; erzeugt von „vibrations of either the false vocal folds or the tongue“ | Scavone 2005 S. 94 | [wörtlich], am Bild; **Schätzung, keine Messung** |
| Frequenz (Modell) | ein Signal von 15 bis 30 Hz auf dem Blasdruck | ICMC 1996 (Waveguide-Modell der Holzbläser) | [nur Zusammenfassung] |
| Amplitudenmodulation | ≈ 20 Hz in aufgenommenen „timbre tremolos“ (nicht Flatterzunge) | ICMC 2004 | [nur Zusammenfassung] |
| Tiefe der Schwankung | nicht gefunden | – | – |

---

## Je Punkt ein Satz

1. **Strahl:** Mit Ersatz belegt. Die Wachstumsrate (F&T 1979 Gl. 14–16, gemessene Grenze kb 1,2 bis 2,5) ersetzt den Tiefpass
   nicht, sie verstärkt bei Flötenparametern bis über 6 kHz. Der belegte Ansatz mit Auslenkung (F&T Gl. 37, Price Gl. 7–10) gibt
   mit seinem 1/ω dieselbe Steigung, ob er die Moden bei 2,4 bis 4,3 kHz unterdrückt, ist am Modell zu prüfen.
2. **Blasdruck der Blockflöte:** Belegt für Druck je Note in pp, mf und ff an einer dritten Altflöte (García 2011, ff/pp 2,0 bis
   3,6; Lage zwischen Bak und Blanc). Pegel und Stimmton sind nicht gefunden (García: keine dB, kein Stimmton genannt).
3. **Labialpfeife:** Nicht gefunden für einen Prinzipal 8′. Ersatz sind fünf Holzpfeifen desselben Tons mit Mundbreite,
   Aufschnitt, Fußloch und 700 Pa Wind (Rucz 2023); Rucz u. a. 2025 ist gesperrt (HTTP 403).
4. **Shakuhachi:** Nicht gefunden. Gesucht in zwei Websuchen (englisch, japanisch), im lokalen Yoshikawa & Kajiwara 2015 und in
   Ernoult 2016; der einzige Ersatzkandidat (Acta Acustica 2021) ist gesperrt (HTTP 403).
5. **Geräusch und Flatterzunge:** Mit Ersatz belegt für das Geräusch (V&H 1995: Spektrum mit Rauschboden 25 bis 60 dB unter den
   Harmonischen je Linie, Quelle ∝ U_j², Normierung offen). Die Flatterzunge ist nur als Schätzung belegt („approach 50 Hz“,
   Scavone 2005), ihre Tiefe nicht gefunden.

## Gesperrte Dateien, nach Nutzen für Punkt 1

| Rang | Quelle | DOI / Kennung | geprüfte Adresse, Ergebnis |
|---|---|---|---|
| 1 | P. de la Cuadra, Dissertation Stanford 2005, „The sound of oscillating air jets: physics, modeling and simulation in flute-like instruments“ (Titel laut CV, [nur Zusammenfassung]); gemessene α_i und c_p gegen St (Ernoult [Cua06]) | keine DOI gefunden | https://ccrma.stanford.edu/~pdelac/ → HTTP 403 (WebFetch) |
| 2 | Blanc, François, Fabre, de la Cuadra, Lagrée 2014, „Modeling the receptivity of an air jet to transverse acoustic disturbance with application to musical instruments“, JASA 135 (6), 3221–3230; Fasen und Rezeptivität | 10.1121/1.4874598 (Feldinhalt im HAL-Eintrag, `abrufe/hal-01444528_Blanc_2014_record.html`) | https://hal.sorbonne-universite.fr/hal-01444528 → Eintrag ohne Volltext |
| 3 | Nolle 1998, „Sinuous instability of a planar air jet …“, JASA; Tabellen μb und c_p/U₀ gegen ωb/U₀ (von Price benutzt) | nicht geprüft | nicht abgerufen (keine freie Adresse gefunden) |
| 4 | Yoshikawa 1998, „Jet-wave amplification in organ pipes“, JASA 103 (5), 2706–2717 ([nur Zusammenfassung]: Verstärkung 0,18 bis 0,26 mm⁻¹, fällt und sättigt mit der Blasgeschwindigkeit) | nicht geprüft | keine freie Adresse in den Treffern |
| 5 | Mattingly & Criminale 1971, „Disturbance characteristics in a plane jet“, Phys. Fluids | nicht geprüft | nicht gesucht |
| 6 | Verge u. a. 1994, JASA 95 (2), 1119–1132 (laut Literaturliste dlC&V 2008 S. 11, [wörtlich]) | nicht geprüft | nicht gesucht |
| 7 | Rucz, Esteve Fontestad, Angster, Miklós 2025, Acta Acustica 9, 10 (Holzpfeifen, für Punkt 3) | 10.1051/aacus/2024084 ([nur Zusammenfassung]) | https://acta-acustica.edpsciences.org/articles/aacus/pdf/2025/01/aacus240117.pdf → HTTP 403 |
| 8 | Acta Acustica 2021, Querflötenkopf mit Spieler (für Punkt 4) | aacus200035 (Kennung aus der URL) | https://acta-acustica.edpsciences.org/articles/aacus/pdf/2021/01/aacus200035.pdf → HTTP 403 |

## Ladeliste (nichts geladen; Messdaten nach Auftrag nur beschreiben)

| Was | Wo | Lizenz / Vermerk | wozu |
|---|---|---|---|
| Datenbank Blasdruck und Ton, Altblockflöte (García 2011, „around 10000 notes“, pp/mf/ff, vier Artikulationen) | im Aufsatz keine Adresse genannt; nicht gesucht | unbekannt | Druck je Note und Stärke mit zugehörigem Ton (Pegel!) |
| Modellparameter und Daten von Chin & Xia (arXiv 2107.08727, „We release both our model parameters and our data analysis tools“) | nicht nachgesehen | unbekannt | Tonhöhe gegen Druck, Kunststoff-Flöte mit sechs Löchern; für ls22 kaum nötig |

## Was nicht geliefert ist, und was die LumiViz-Sitzung prüfen muss

- **Nicht geliefert:** Pegel im pp und ff der Blockflöte; Kernspalt und Wind je Pfeife einer Prinzipal-Reihe; alles zur Shakuhachi;
  Bandpegel des Geräuschs in SI; Tiefe der Flatterzunge; eine gemessene Breite b des Strahls am Labium einer Blockflöte.
- **Prüfen:**
  1. Die Tabelle zu Punkt 1 vergleicht nur Beträge des Strahlteils, **kein gerechneter Ton**. Ob die Fassung **a** im Modell die
     Moden bei 2,4 bis 4,3 kHz unterdrückt, zeigt erst ein Lauf mit LumiViz (Zielgrößen: Register je Note, Spektrum je Stärke).
  2. Der Faktor g = 0,145 bei Price, an einem echten Blockflötenkopf nötig, ist nicht erklärt. Er wirkt auf alle Frequenzen gleich,
     ändert die Steigung also nicht.
  3. García Fig. 5 ist von Hand abgelesen (±26 Pa). Die Werte gegen das Seitenbild prüfen, vor allem A6 im ff (2800 Pa).
  4. V&H 1995 Fig. 1 ist grob von einem 100-dpi-Bild abgelesen. Für eine Zahl im Modell bei 130 dpi nachlesen.
  5. `crop.py` in diesem Ordner ist ungenutzt (Python ohne PIL). Die Ausschnitte sind mit `pdftoppm -x -y -W -H` gemacht.
  6. In `abrufe/` liegen zwei Fehlerseiten mit 775 Bytes (`aacus240117.pdf`, `aacus200035.pdf`), keine PDFs. Verwerfen.

## Seitenbilder unter `seiten/`

`Auvray_etal_2015_…_S0008–S0010_110dpi.png`, `Segoufin_2000_These_LAM_S0080–S0082, S0099–S0100_100dpi.png`,
`DelaCuadra_Vergez_2008_…_S0008–S0010_110dpi.png`, `Fletcher_Thwaites_1979_…_S0011_130dpi.png`,
`FT1979_Fig9_260dpi_x1000_y380-11.png` (Ablesung Fig. 9), `FT1979_Fig9_260dpi_x1380_y230-11.png` (zu weit rechts, ungenutzt),
`Garcia2011_Fig5_FullLegato_400dpi_x1640_y40-4.png`.
