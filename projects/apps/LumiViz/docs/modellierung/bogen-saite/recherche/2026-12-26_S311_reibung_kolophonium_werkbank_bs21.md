> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag
> `2026-12-26_bs21_reibung_kolophonium` (gestellt in LumiViz S311), Lauf vom 2026-12-26 (claude-opus-5-5).  
> **Unverändert abgelegt in S311** — nur dieser Kopf ist dazugekommen.  
> **Skripte, Seitenbilder, Abruflisten** liegen in der Werkbank unter `ergebnisse/`; die PDFs unter
> `…\cmake\quellen\bogen-saite\`, einige unter anderem Namen (`HERKUNFT.md` dort).
>
> **Gegengelesen in S311:**
>
> - **Van Walstijn u. a. 2026** am Seitenbild (S. 6, 12, 15) und in der Textebene (S. 3): Tab. 1, Gl. (19) bis (25), Bild 6, 8
>   und 9 stimmen.
> - **Berichtigung Gl. (22):** Der erste Summand trägt die Kraft auch: a_τ F_b ∂_t τ + [b_τ √(|v|/F_b) + c_τ] F_b τ = Q_f. Im
>   Bericht fehlt F_b dort.
> - **Offene Frage 2 geklärt:** F_b ist die Kraft **je Meter Bogenbreite**, F_b = f_b / W_b (S. 3), mit W_b = 0,01 m also das
>   Hundertfache der Zahl in Newton. Gegenprobe: bei f_b = 2,15 N und v = 1 m/s gibt Gl. (22) im stationären Gleiten 29,8 K über
>   der Umgebung, Bild 6g zeigt rund 31 K; mit der Gesamtkraft wären es 3 K. Die Zeitkonstante im Haften bei v = 0 ist
>   a_τ/c_τ = 10 ms, unabhängig von der Kraft; bei 1 mm/s Restgeschwindigkeit 1,7 ms.
> - **η_F und η_B in Tab. 1 sind vertauscht, bestätigt:** nachgerechnet Q ≈ 4 für alle Teiltöne wie gedruckt, vertauscht
>   1328 / 1254 / 825 / 368 / 193 / 117 für n = 1 / 2 / 5 / 10 / 15 / 20; Bild 8b zeigt den zweiten Verlauf.
> - **Messdaten gefunden** (S. 19, im Bericht als „nicht gelesen“): Zenodo **17782538**, „A collection of bowed responses of
>   cello strings (part 5)“, CC BY 4.0, 28,1 GB. Nach der Beschreibung (über einen Lese-Agenten, sinngemäß): Cello-G2-Saiten an
>   starren Enden, β 0,02 bis 0,2, Kraft 0,1 bis 4 N, Bogengeschwindigkeit 0,05 / 0,1 / 0,2 m/s, je Punkt Bogenkraft,
>   Bogengeschwindigkeit, Steg- und Sattelkraft bei 50 kHz; acht Teile mit vier Saitentypen. Nicht geladen.
> - **Matusiak u. a. 2025** S. 7, Tab. 1 und 2 am Seitenbild: stimmt, auch der Widerspruch „cello D string“ gegen 98 Hz.
> - **Mansour 2016** S. 38 (Tab. 2.1) und S. 70 am Seitenbild: stimmt, die Güten nachgerechnet. Die Tabelle nennt dazu die
>   Inharmonizität B = 39,5 / 37,9 / 28,7 / 97,8 · 10⁻⁶ (A3 / D3 / G2 / C2); sie folgt aus EI, T und L.
> - **Nicht gegengelesen:** Smith & Woodhouse 1999, Matusiak & Chatziioannou 2024, Woodhouse & Galluzzo 2025, Pickering
>   S. 6–8, die abgelesenen Grenzlinien aus Bild 10. Vor Gebrauch nachholen; statt der Grenzlinien die Messdaten nehmen.

---

# Bericht bs21 — Thermische Reibung des Kolophoniums, Verlustmodell, Torsion, Prüffälle

> **Auftrag:** `auftraege/2026-12-26_bs21_reibung_kolophonium.md` (Reihe `bogen-saite`, Voraussetzung bs11 — liegt vor)  
> **Datum:** 2026-12-26 (zugleich Abrufdatum aller Dateien) · **Modell:** claude-opus-5-5  
> **Reichweite:** 15 Websuchen (alle „standard“), rund 60 rohe Abrufe mit Python (`hole.py`) und `curl`, davon 14 PDFs
> gelesen, 6 Webseiten im Wortlaut ausgewertet, 6 Anfragen an OpenAlex und Semantic Scholar sowie mehrere an die
> Wayback-API. Lokal gelesen: Berichte bs01 und bs11 mit Köpfen, `HERKUNFT.md` des Quellenordners, Galluzzo 2003,
> Pickering 1985.  
> **Nicht erreicht:** acta-acustica.edpsciences.org (403, Bot-Prüfung „captcha-delivery“), pure.qub.ac.uk (403,
> Cloudflare „Just a moment…“), pubs.aip.org (403), core.ac.uk (403), air.unimi.it (403), cameo.mfa.org (403),
> link.springer.com (503 „service unavailable“), repository.cam.ac.uk (Seiten zeitweise 503, alle Dateien 500
> „An internal read or write operation failed“, über rund 20 Versuche), ioa.org.uk (404),
> publications.eng.cam.ac.uk (Name wird nicht aufgelöst). **Woodhouse 2003 (Tab. 1) und Smith & Woodhouse 2000 — keine
> freie Fassung gefunden.**

**Marken:** `[wörtlich]` Wortlaut oder Tabellenwert selbst gelesen; `[Bild]` am Seitenbild geprüft; `[abgelesen]` aus
einer Abbildung (Ablesefehler genannt); `[Werkzeug]` nur aus der Antwort eines Abrufwerkzeugs; `[nur Zusammenfassung]`
aus einer Suchmaschinen-Zusammenfassung; `[eigene Rechnung]` (Skript `rechnung.py`, Ausgabe unten), `[eigene Einschätzung]`.

**Vorweg — Hinweis zur Beschaffung (bitte prüfen):** Van Walstijn u. a. 2026 (CC BY 4.0 laut OpenAlex und Semantic
Scholar) und die Dissertation Mansour 2016 habe ich, weil der Verlag bzw. das McGill-Repositorium automatische Abrufe
sperrt bzw. umgezogen ist, **als Kopie aus dem Internet Archive** (`web.archive.org/web/<Zeitstempel>id_/<URL>`) gelesen;
ebenso Smith & Woodhouse 1999 (IOA, heute 404), Mansour u. a. 2016 Teil 2 (Cambridge, heute Fehler 500) und die
Springer-Seite von Woodhouse & Galluzzo 2025. Die Bot-Prüfungen selbst habe ich nicht umgangen. Ob der Weg über das
Archiv für die Ablage zulässig ist, entscheidet die LumiViz-Sitzung; die Zeitstempel stehen in `abrufe/INDEX.md`.

---

## Kurzbefund

1. **Stoffwerte (Lücke 1):** Tab. 1 von Woodhouse 2003 bleibt unerreicht. Gefunden sind zwei **neuere, vollständige
   Parametersätze** desselben Modellstamms, beide für eine Cello-G2-Saite am Monochord der mdw Wien: van Walstijn u. a.
   2026 fassen die Wärmebilanz in drei Konstanten **a_τ = 1,0·10⁻⁶ m/K, b_τ = 0,22 W^½ m^−½ K⁻¹, c_τ = 1,0·10⁻⁴ m s⁻¹ K⁻¹**
   (empirisch gewählt) mit Formeln aus ρ_r, c_r, κ_r, δ_r; Matusiak u. a. 2025 nennen **ρ_r = 1010 kg/m³,
   c_r = 2,5·10⁴ J/(kg·K·m) (verteilt), κ_r = 11,3 W/(K·m²)** — ausdrücklich „chosen to be within a plausible range“, nicht
   gemessen. Zum Zweifel an der Wärmekapazität: Smith & Woodhouse 1999 schreiben, dass die Werte von Cobbold & Jackson
   für die Temperaturleitfähigkeit und damit die Wärmekapazität „not very accurate“ seien; vergleichbare Stoffe
   (Paraffin) lägen „an order of magnitude higher“; die Rechnung mit dem „falschen“ höheren Wert passte besser.
2. **Green-Funktion (Lücke 2):** Die Formel g(t) selbst steht in Smith & Woodhouse 2000 (gesperrt). Belegt sind:
   g = g₁ + g₂ (Leitung in die ruhende Saite und in das bewegte Bogenhaar), im stationären Gleiten bleibt nur g₂ mit
   dem Glied **κ_r·√(3v/(8 r_c D_r))**, D_r = κ_r/(ρ_r c_r) (van Walstijn u. a. 2026, Anh. A; Woodhouse & Galluzzo 2025,
   Gl. 5). Van Walstijn u. a. ersetzen die Faltung durch **eine gewöhnliche Differentialgleichung erster Ordnung** je
   Kontaktpunkt (Gl. 22), gerechnet mit Δt = 5 µs und 4 Kontaktpunkten; Matusiak u. a. 2025 mit Vorwärts-Euler bei 50 kHz.
3. **Verlustmodell (Lücke 3):** Definition im Wortlaut (Mansour 2016, Gl. 2.24, gleich van Walstijn u. a. 2026, Gl. 44)
   und **η_F, η_B, η_A für alle vier Cellosaiten** (D'Addario Kaplan Solutions, starre Granitbank, Mansour 2016 Tab. 2.1).
   Für Violine, Viola und Kontrabass nichts gefunden. **In Tab. 1 von van Walstijn u. a. 2026 sind η_F und η_B
   offenbar vertauscht:** wörtlich gelesen ergibt sich Q ≈ 4 für alle Moden, vertauscht Q₁ = 1328, Q₁₀ = 368, Q₂₀ = 117
   gegen abgelesen 1378 / 365 / 123 in derselben Arbeit (Abb. 8b).
4. **Torsion (Lücke 4):** Cello G (zwei Sätze: c_T 831–850 m/s, Z_T/Z₀ 1,25–1,31, Q_T 29–30), Cello D3 nylon/Darm/Stahl
   (c_R/c_T 5,14 / 4,7 / 3,94; Z₀R/Z₀T 3,27 / 2,39 / 2,07; Q 45 / 20 / 34; Woodhouse & Loach nach Mansour 2016).
   **Pickering „Damp.“** = Dämpfung aus dem **logarithmischen Dekrement der Pendelschwingungen** (Pendel 5,4016 Hz),
   Tabellenwerte mal 100. Viola und Violine (außer Pickering und Spannen von Schumacher) nicht gefunden.
5. **Prüffälle (Lücke 5):** van Walstijn u. a. 2026 liefern einen **vollständigen Satz mit gemessenem und simuliertem
   Schelleng-Diagramm** (Cello G2, v_b 0,1 m/s, 40 × 40 Bogenorte × Kräfte); die Grenzlinien sind an den Pixeln
   abgelesen: Helmholtz-Untergrenze **F = 7,29 mN·(x_b/L)^−1,60**, Obergrenze **F = 0,106 N·(x_b/L)^−1,59**.

---

## Gelesene PDFs (Regel 12)

| Kurz | Autor(en), Jahr, Titel wie auf der ersten Seite | URL (gelesen über) | Datei unter `abrufe/` |
|---|---|---|---|
| vW26 | Maarten van Walstijn, Vasileios Chatziioannou, Alessio Lampis, Ewa Matusiak (2026): „A thermal elasto-plastic friction model for bowed-string simulation“, Acta Acustica 10, 47, DOI 10.1051/aacus/2026042 | acta-acustica.edpsciences.org/articles/aacus/pdf/2026/01/aacus260048.pdf (über web.archive.org, Stand 2026-08-01) | `vanWalstijn_Chatziioannou_Lampis_Matusiak_2026_ThermalElastoPlastic_ActaAcustica.pdf` |
| MCV25 | Ewa Matusiak, Vasileios Chatziioannou, Maarten van Walstijn (2025): „A refined bow-string interaction model considering hysteresis“, POMA 58, 035014, DOI 10.1121/2.0002120 | pureadmin.qub.ac.uk/ws/files/664948977/poma.pdf | `POMA2025_RefinedBowStringHysteresis_qub.pdf` |
| MC24 | Ewa Matusiak, Vasileios Chatziioannou (2024): „Elasto-plastic friction modeling toward reconstructing measured bowed-string transients“, J. Acoust. Soc. Am. 156, 1135–1147, DOI 10.1121/10.0028228 | pub.mdw.ac.at/media/content_files/1135_1_10.0028228.pdf | `mdw_1135_10.0028228.pdf` |
| MCV25F | Ewa Matusiak, Vasileios Chatziioannou, Maarten Van Walstijn (2025): „Numerical modelling of elasto-plastic friction in bow–string interaction with guaranteed passivity“, Front. Signal Process. 5:1525044, DOI 10.3389/frsip.2025.1525044 | pub.mdw.ac.at/pubmdw/publication/e0518e7b-5d7d-4ff0-aaf1-83f35848189e/pdf | `mdw_e0518e7b.pdf` |
| M16D | Hossein Mansour (2016): „The bowed string and its playability: Theory, simulation and analysis“, Dissertation, McGill University | escholarship.mcgill.ca/downloads/q811kn41m (über web.archive.org, Stand 2024-04-18) | `Mansour_2016_BowedStringPlayability_Diss_McGill.pdf` |
| M16b | H. Mansour, J. Woodhouse, G. P. Scavone (2016): „Enhanced wave-based modelling of musical strings. Part 2: Bowed strings“, akzeptierte Fassung (Acta Acustica united with Acustica 102, 1094–1107) | repository.cam.ac.uk/bitstream/handle/1810/261227/Mansour_et_al-2016-Acta_Acustica_United_with_Acustica-AM.pdf (über web.archive.org, Stand 2022-03-01) | `Mansour_Woodhouse_Scavone_2016_EnhancedWaveBased_Part2_Bowed_AAM.pdf` |
| SW99 | J. H. Smith, J. Woodhouse (1999): „Modelling the Friction of Rosin“, Proc. I.O.A. Vol 21 Part 3, S. 183–187 | ioa.org.uk/system/files/proceedings/jh_smith_j_woodhouse_modelling_the_friction_of_rosin.pdf (über web.archive.org, Stand 2025-04-29; heute 404) | `Smith_Woodhouse_1999_ModellingFrictionRosin_IOA.pdf` |
| MSS14 | Esteban Maestre, Carlos Spa, Julius O. Smith III (2014): „A bowed string physical model including finite-width thermal friction and hair dynamics“, Proc. ICMC/SMC 2014, S. 1305–1311 | speech.di.uoa.gr/ICMC-SMC-2014/images/VOL_2/1305.pdf | `ICMC-SMC2014_1305.pdf` |
| G03 | Galluzzo 2003 (lokal, `…\quellen\bogen-saite\`) — nur S. 195 und 203 neu gelesen | — | — |
| P85 | Pickering 1985 (lokal) — S. 6–8 neu gelesen | — | — |

Webseiten im Wortlaut: Woodhouse & Galluzzo 2025, „Enhanced Tribological Modelling of Violin Rosin“, Tribology Letters 73,
128, DOI 10.1007/s11249-025-02062-4, Springer-Artikelseite über web.archive.org (Stand 2025-11-28) →
`springer_Woodhouse_Galluzzo_2025_TribolLett.html` (gzip-komprimiert abgelegt); J. Woodhouse, euphonics.org §9.6, §9.6.2,
§9.6.3 → `euphonics_9-6*.html`. Geladen, aber für den Bericht ohne Ertrag: DAFx-15 Beitrag 71 (`DAFx15_submission_71.pdf`,
kein thermisches Modell), arXiv 2609.14990 (`arxiv_2609.14990.pdf`, Sekundärarbeit ohne eigene Stoffwerte).
Die Dateinamen `mdw_…` sind von mir nicht umbenannt; die Angaben oben gelten für die Ablage.

---

## Lücke 1 — Stoffwerte des thermischen Modells

**Antwort in einem Satz:** Die Werte aus Woodhouse 2003 Tab. 1 sind nicht gefunden; es gibt zwei neuere vollständige,
aber **empirisch gewählte** Sätze (vW26 als drei Sammelkonstanten, MCV25 als ρ_r, c_r, κ_r), und der Zweifel an der
Wärmekapazität ist bei Smith & Woodhouse 1999 im Wortlaut belegt, ohne Zahl.

| Instrument | Größe | Zahl mit Einheit | Bedingung | Quelle, Seite | Datei | Marke |
|---|---|---|---|---|---|---|
| Cello G2 | a_τ = ρ_r c_r δ_r / p_b (Gl. 23) | 1,0·10⁻⁶ m K⁻¹ | „empirically chosen within a physically plausible range“ (***) | vW26 Tab. 1, S. 12 | vW26 | [wörtlich][Bild] |
| Cello G2 | b_τ = κ_r √(2/[π p_b D_r]) (Gl. 24) | 0,22 W^½ m^−½ K⁻¹ | dto. | vW26 Tab. 1, S. 12 | vW26 | [wörtlich][Bild] |
| Cello G2 | c_τ = κ_e/(p_b l_e) (Gl. 25) | 1,0·10⁻⁴ m s⁻¹ K⁻¹ | dto. | vW26 Tab. 1, S. 12 | vW26 | [wörtlich][Bild] |
| Cello G2 | τ_g (Glasübergang über Umgebung, Gl. 30) | 25 (K) | dto. | vW26 Tab. 1 | vW26 | [wörtlich][Bild] |
| Cello G2 | y_a, ξ, χ, μ_s, μ_d, σ₀ | 0,4 · 2,0 · 0,5 · 1,05 · 0,3 · 1,0·10⁶ m⁻¹ | dto. | vW26 Tab. 1 | vW26 | [wörtlich][Bild] |
| Cello G2 (Text: „cello D string“, siehe unten) | ρ_r Dichte Kolophonium | 1010 kg/m³ | „chosen to be within a plausible range to result in roughly similar temperature fluctuations as simulated in Ref. 14“ | MCV25 Tab. 2, S. 7 (PDF-S. 9); Text S. 6 | MCV25 | [wörtlich][Bild] |
| dto. | c_r verteilte spez. Wärmekapazität | 2,5·10⁴ J/(kg·K·m) | dto. | MCV25 Tab. 2 | MCV25 | [wörtlich][Bild] |
| dto. | κ_r verteilte Wärmeleitfähigkeit | 11,3 W/(K·m²) | dto. | MCV25 Tab. 2 | MCV25 | [wörtlich][Bild] |
| dto. | Kontaktfläche A | „πr W_b at 1 N normal bow force and was tuned according to the bow force value“, „somewhat arbitrarily“ | — | MCV25 S. 7 | MCV25 | [wörtlich][Bild] |
| Violin-Kolophonium | Glasübergang | „around 50 °C“ (Kalorimetrie) | — | Woodhouse & Galluzzo 2025, §2 | HTML | [wörtlich] |
| dto. | T₀ (Kreuzung der Kurvenanpassungen) | 26,2 K über Umgebung (46,2 °C) mit Bogen; 36,8 K (56,8 °C) mit Kolophoniumstab | — | Woodhouse & Galluzzo 2025, §3.3 | HTML | [wörtlich] |
| Kolophonium | Erweichen | Kerbe mit Messer ab ≈ 60 °C, „thick and sticky liquid by about 75 °C“, gießbar bei 93 °C | Erwärmen einer Probe | SW99 S. 185 | SW99 | [wörtlich][Bild] |
| Violin-Kolophonium | Schubmodul (Realteil) | „around 500 MPa for temperatures up to 40 °C“ | nach [12] = Galluzzo u. a. 2017 | vW26 S. 6 | vW26 | [wörtlich][Bild] |
| Bogen | Haarband-Spannung | 40–70 N (Violine), T_b = 4000–7000 N/m bei W_b = 0,01 m | — | vW26 S. 6 | vW26 | [wörtlich][Bild] |
| Kolophonium | Dichte | 1,07–1,10 g/ml | — | cameo.mfa.org (403, nicht gelesen) | — | [nur Zusammenfassung] |

**Zur zweifelhaften Wärmekapazität** (Auftrag: Gegenwerte suchen): SW99 S. 186 [wörtlich][Bild]: „the values for the
thermal properties of rosin used in this simulation were those given by Cobbold and Jackson [6], who pointed out that
their determination of the diffusivity, and hence the specific heat capacity, was not very accurate. Values listed for
apparently comparable materials such as paraffin wax are an order of magnitude higher [7]. As an experiment, the
simulation was re-run using a higher value for specific heat capacity.“ S. 187: „these results using the ‚wrong‘ specific
heat are better than those with the ‚right‘ value“. [6] = Cobbold & Jackson, Tectonophysics 210 (1992) 255–271;
[7] = Kaye & Laby, 15. Aufl. 1986. G03 S. 195 [wörtlich][Bild] bestätigt dasselbe. **Eine Zahl für c_pr habe ich in keiner
freien Quelle gefunden**; die Zahl von Cobbold & Jackson steht nur im (gesperrten) Original.

**Gleichungen dazu:**
- vW26 Gl. (22) [Bild]: a_τ ∂_t τ + [b_τ √(|v|/F_b) + c_τ] F_b τ = Q_f, mit Q_f = F_b σ₀ z ς (Gl. 21); dazu (23)–(25) wie
  in der Tabelle, D_r = κ_r/(ρ_r c_r), δ_r Dicke der Kontaktschicht, p_b, l_e, κ_e (effektive Leitfähigkeit „somewhere
  between the conductivity values for rosin and steel“, l_e „of the order of the string radius“) — S. 6–7 [wörtlich][Bild].
- MCV25 Gl. (14) und (24) [Bild]: A δ ρ_r c_r Ṫ = −κ_r W_b (T − T₀) + F v (punktförmig) bzw. verteilt mit f v.
- Woodhouse & Galluzzo 2025 Gl. (5) [wörtlich, HTML-Quelltext]: F_b μ(v) v = v a δ ρ_r c_r T + T A K_r √(3v/(8 a D_r)),
  a = √(A/π), „from Eq. (20) of [6]“ (= Smith & Woodhouse 2000). „the first term on the right-hand side … turns out to be
  small compared to the second term“.
- Massenströme ṁ: in keiner gelesenen Quelle als Zahl; in vW26 Anh. A und Woodhouse & Galluzzo 2025 als Advektionsglied
  v·r_c·δ_r·ρ_r·c_r·τ geschrieben (Breite 2r_c bzw. a mal Schichtdicke mal Geschwindigkeit) [Bild] — also aus Kontakt­
  radius, Schichtdicke und v, nicht als eigene Größe.

**Hinweis zu MCV25:** Der Text nennt die simulierte Saite „cello D string“ (S. 7); Tab. 1 (L 0,7 m, c 137,2 m/s) ergibt
f₀ = 98 Hz, und MC24 nennt dieselben Werte „G-cello string“, f₀ 98 Hz (Tab. I) [Bild]. Es ist die **G-Saite** [eigene
Einschätzung].

---

## Lücke 2 — Green-Funktion g(t) und Rechenweg

**Antwort in einem Satz:** Die geschlossene Formel g(t) steht nur in Smith & Woodhouse 2000 (nicht erreicht); belegt
sind ihr Aufbau g = g₁ + g₂, ihr stationärer Grenzwert und zwei faltungsfreie Ersatzformen (eine gewöhnliche
Differentialgleichung je Kontaktpunkt; eine Wärmeleitungsgleichung längs der Bogenbreite).

| Größe | Inhalt | Quelle, Seite | Marke |
|---|---|---|---|
| Wärmebilanz Punktbogen | f_b μ_ss(v) v = ρ_r A_c δ_r c_r d_tτ + v r_c δ_r ρ_r c_r τ + ∫ g(t−t′) τ(t′) dt′ | vW26 Gl. (A.1), S. 22 | [Bild] |
| Aufbau | „g(t) = g₁(t) + g₂(t) is a sum of two Green's functions, associated with heat conduction into the stationary surface (string) and the moving surface (bow hair)“ | vW26 S. 22 | [wörtlich][Bild] |
| stationär | f_b μ_ss v = v r_c δ_r ρ_r c_r τ + τ A_c κ_r √(3v/(8 r_c D_r)); „the square-root originates from truncating g₂(t) … while the conduction into the string vanishes due to the reduced dimensionality of the employed heat equation (e.g. radiative loss is neglected)“ | vW26 Gl. (A.2) | [wörtlich][Bild] |
| Ersatz ohne Faltung | Gl. (22) „simplified, non-convolutional form … reasonable first approximation“: nach Abschalten der Quelle fällt τ ohne Schwingen auf null — „first-order differential equation with a time-varying coefficient“ | vW26 S. 6 | [wörtlich][Bild] |
| Rechenschritte vW26 | Δt = 5 µs (200 kHz), N = 4 Kontaktpunkte; mehr Punkte „very little difference“ | vW26 S. 11–12 | [wörtlich][Bild] |
| Rechenschritte MCV25 | Vorwärts-Euler Gl. (25) je Kontaktpunkt, Abtastrate 50 kHz | MCV25 S. 6–7 | [wörtlich][Bild] |
| Ersatz längs der Bogenbreite | ∂T/∂t − α ∂²T/∂x² + C_C T |v_Δ| = C_H |F_s v_Δ|, „to avoid expensive convolutions“; explizit, Stabilität α Δt/Δx² < ½ | MSS14 Gl. (1)–(2), S. 1307 | [Bild]; **keine Zahlenwerte** in der Arbeit (Suche „parameter“, „value“, S. 4–6) |
| Annahme in Woodhouse 2003 | „g_Θ … is solved assuming one-dimensional heat transfer, and the torsional motion of the string … is ignored“ | M16D S. 81 | [wörtlich][Bild] |

**Eigene Rechnung (nur Größenordnung):** Gl. (22) hat im Haften (v = 0) die Zeitkonstante a_τ/(c_τ F_b). Ob F_b dort die
Gesamtkraft oder die Kraft je Meter Bogenbreite ist, habe ich nicht nachgelesen (Definition S. 3 nicht gelesen); mit
F_b = 1 N wären es 10 ms, mit F_b = 100 N/m (1 N auf 0,01 m) 0,1 ms. **Vor Gebrauch an vW26 S. 3 prüfen.**

---

## Lücke 3 — Verlustmodell nach Valette

**Antwort in einem Satz:** Definition im Wortlaut und η-Werte für alle vier Cellosaiten (Mansour 2016) sowie für eine
Cello-G2-Saite (vW26, mit vertauschten Spalten) sind belegt; für Violine, Viola und Kontrabass und für gegriffene Saiten
(außer GWM17, schon in bs11) nichts gefunden.

**Definition** (M16D Gl. 2.24, S. 37) [wörtlich][Bild]: Q_n = [T₀ + EI(nπ/L)²] / [T₀(η_F + η_A/ω_n) + EI η_B (nπ/L)²],
„where η_F, η_A and η_B are the coefficients determining ‚friction‘, ‚air‘ and ‚bending‘ damping respectively“; η_F
„internal friction, which puts a cap on the total Q value“, Luft „mainly active in low frequencies“, Visko- und
Thermoelastizität „progressively significant at higher frequencies“ (S. 16–17) [wörtlich][Bild]. vW26 Gl. (44) ist
dieselbe Form mit β_i = iπ/L und B = Biegesteife [Bild]. Messung: Güten der ersten 30 Moden an 7 Sätzen, „rigid granite
base“, Anpassung an die Obergrenze der Messwerte (M16D S. 37–38) [wörtlich][Bild].

| Instrument | Saite | f₀ Hz | T₀ N | m_s g/m | EI 10⁻⁴ N m² | Z₀ kg/s | η_F 10⁻⁵ | η_B 10⁻² | η_A s⁻¹ | Quelle | Marke |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Cello (Kaplan Solutions, L 0,69 m, leer) | A3 | 220 | 171 | 1,85 | 3,26 | 0,56 | 22 | 11,4 | 0,12 | M16D Tab. 2.1, S. 38 | [wörtlich][Bild] |
| dto. | D3 | 146,8 | 135,9 | 3,31 | 2,48 | 0,67 | 23 | 12,5 | 0,11 | dto. | [wörtlich][Bild] |
| dto. | G2 | 98 | 135,5 | 7,40 | 1,88 | 1,00 | 20 | 13 | 0,04 | dto. | [wörtlich][Bild] |
| dto. | C2 | 65,4 | 131,5 | 16,14 | 6,20 | 1,46 | 12 | 4,7 | 0,07 | dto. | [wörtlich][Bild] |
| Cello G2 (D'Addario, L 0,7 m, Monochord) | G2 | ≈ 98 | 161 | — | B 6,5 | — | Tab.: η_F 0,25 | Tab.: η_B 7,0·10⁻⁴ | 0,02 | vW26 Tab. 1, S. 12 | [wörtlich][Bild], siehe Befund |

(Die D3-Zeile von Mansour ist dieselbe wie GWM17 Tab. 1 in bs11 — T 111 N dort, 135,9 N hier: GWM17 gibt die Spannung des
Galluzzo-Prüfstands, die η-Werte stimmen überein.) [eigene Einschätzung]

**Güten daraus** (`rechnung.py`, R2) [eigene Rechnung]: Q_n für n = 1 / 2 / 3 / 5 / 10 / 20 / 30 — A3: 3214 / 3555 / 3456 /
2860 / 1478 / 501 / 242; D3: 2825 / 3242 / 3203 / 2690 / 1404 / 477 / 230; G2: 3722 / 4042 / 3918 / 3265 / 1728 / 595 / 288;
C2: 3391 / 4476 / 4589 / 3728 / 1693 / 529 / 255. Probe: Z₀ = √(T₀m_s) gibt 0,562 / 0,671 / 1,001 / 1,457 gegen Tabelle
0,56 / 0,67 / 1,00 / 1,46 ✓; Mansour: „the highest Q factor occurs at the second or the third mode, with the maximum values
ranging from 1200 to 3000“ (S. 38) [wörtlich] — die Anpassung liegt an der Obergrenze (bis 4589), wie beschrieben.

**Befund vW26 Tab. 1** (R1) [eigene Rechnung]: wörtlich (η_F 0,25; η_B 7,0·10⁻⁴) gibt Gl. (44) **Q ≈ 4 für alle Moden**.
Mit getauschten Werten (η_F 7,0·10⁻⁴; η_B 0,25) ergibt sich Q₁ 1328, Q₂ 1254, Q₅ 825, Q₁₀ 368, Q₁₅ 193, Q₂₀ 117. Die
angepasste Kurve in vW26 Abb. 8b [abgelesen, log-Achse, Teilstriche 200 / 400 / 800 / 1600 bei y = 270 / 210 / 150 / 90 px
im Bild `seiten/vW2026_S15_Fig8b_300dpi-15.png`, 60 px je Verdopplung, Ablesefehler ±5 px ≈ ±6 %]: n = 1 ≈ 1378, n = 10
≈ 365, n = 20 ≈ 123 — Abweichung zur getauschten Lesart 1–5 %. **Die Spalten η_F und η_B in vW26 Tab. 1 sind vertauscht**
[eigene Einschätzung, gestützt auf diese Rechnung]. Ebenfalls in Tab. 1: Einheit von ρ „kg m⁻¹“, Wert 11 503 — mit
r = 0,487 mm ergibt nur kg/m³ den Massenbelag 8,571 g/m und f₀ = 97,9 Hz (Text: „about 98 Hz“, S. 14) [eigene Rechnung].

---

## Lücke 4 — Torsion

**Antwort in einem Satz:** Für das Cello liegen jetzt G (zwei Sätze) und D3 (drei Kernmaterialien) mit
Geschwindigkeit, Impedanzverhältnis und Güte vor; Pickerings „Damp.“ ist das log. Dekrement der Pendelschwingung;
Viola fehlt, Violine nur als Spanne.

| Instrument | Saite | c_T m/s bzw. c_R/c_T | Z_T bzw. Z₀R/Z₀T | Güte Q_T | Messbedingung | Quelle, Seite | Marke |
|---|---|---|---|---|---|---|---|
| Cello | G (MC24, optimiert) | 849,53 m/s (Tab.); K_T 3,0312·10⁻⁴ N m², θ 4,2·10⁻¹⁰ kg m | 1,427 kg/s; Z_T/Z₀ 1,31 [eigene Rechnung] | 29 | inverse Anpassung an gemessene Stegkraft, Monochord, Roboterarm | MC24 Tab. I, S. 1140 (PDF-S. 7) | [wörtlich][Bild] |
| Cello | G (MC24, Startwerte „taken from the literature“) | 810 m/s; K_T 2,755·10⁻⁴ | 1,361 kg/s; 1,25 [eigene Rechnung] | 34 | — | MC24 Tab. II | [wörtlich][Bild] |
| Cello | G2 (vW26) | P_T 4,2·10⁻¹⁰ kg m, K_T 2,9·10⁻⁴ N m² → 830,9 m/s, c_T/c 6,06 [eigene Rechnung] | 1,472 kg/s; 1,25 [eigene Rechnung] | 30 | „adopted from the literature“ [45] = Woodhouse & Loach 1999 | vW26 Tab. 1 | [wörtlich][Bild] |
| Cello | D3 nylon / Darm / Stahl | 5,14 / 4,7 / 3,94 | 3,27 / 2,39 / 2,07 | 45 / 20 / 34 (Mittel der ersten Moden, „almost constant“) | Loach & Woodhouse [33] | M16D S. 70 | [wörtlich][Bild] (Sekundärzitat) |
| Violine | E5, D4 | „2 to 8 times faster“ | 1,4–3,44 | — | Schumacher [99] | M16D S. 70 | [wörtlich][Bild] (Sekundärzitat) |
| Cello | Bogenhaar (zum Vergleich) | 290 Haare, T₀b 70 N, m_b 0,0089 kg/m; längs f₀ 1950 Hz, Z 10 kg/s, Q 10; quer 75 Hz, 0,79 kg/s, Q 20 | — | — | Simulation | M16b Tab. 1, S. 6 | [wörtlich][Bild] |

Formeln: c_R = √(K_R/I_R), Z₀R = K_R c_R/r² (M16D Gl. 3.4 ff., S. 70) [Bild]; Torsionsdämpfung in MC24 Gl. (2):
θ ∂²_t w = K_T ∂²_x w − 2σ₂ θ ∂_t w + r f [Bild].

**Unstimmigkeit:** MCV25 Tab. 1 gibt für dieselbe Saite „γ₂ torsional damping [1/s] 0,0172“ [wörtlich][Bild]. Mit
Gl. (17) wäre das am ersten Torsionsmode (606,8 Hz) Q_T = ω/(2γ₂) ≈ 110 800 — unvereinbar mit Q 29 aus MC24; Q 29 gäbe
σ₂ ≈ 65,7 s⁻¹ [eigene Rechnung, R3]. Welche Größe 0,0172 ist, klärt die Quelle nicht.

**Pickering 1985, Spalte „Damp. Coeff.“** [wörtlich][Bild]: Messaufbau S. 6: „a small pendulum is clamped to the exact
center of the stretched string. It weighs 4.12 grams and has a pendulous frequency of 5.4016 Hz. and an effective torsional
stiffness of 30.355 gm-cm per radian … the number of swings for a specified drop in amplitude is a measure of the
logarithmic decrement, or damping coefficient.“ S. 8: „Damping is derived from the logarithmic decrement of the swings.“
Zeile „Scaling factor“ der Tabelle S. 7: „Damp. Coeff. 100“. Also: **log. Dekrement der Torsionsschwingung Pendel + Saite
(einige Hz), Tabellenwert = Dekrement × 100.** Liest man so, wäre Q ≈ π/δ: Dominant E 0,69 → Q ≈ 455; Dominant A 10,33 →
≈ 30; Dominant D 6,75 → ≈ 47; Dominant G 10,37 → ≈ 30 [eigene Rechnung, Lesart nicht in der Quelle bestätigt]. Das ist
die Dämpfung bei Pendelfrequenz, nicht die Güte der Torsionswellen bei mehreren hundert Hertz [eigene Einschätzung].

---

## Lücke 5 — Prüffälle mit Zahlen

**Antwort in einem Satz:** Ein vollständiger Prüffall mit Messung und Simulation im Schelleng-Diagramm liegt in vW26
(Cello G2, thermisch-elastoplastisch); drei weitere Fälle derselben Saite bzw. des Cello D3 ergänzen ihn.

| Fall | Saite, Parameter | Bogen | erwartetes Ergebnis | Quelle | Marke |
|---|---|---|---|---|---|
| P1 Schelleng-Raster | Cello G2, alle Werte vW26 Tab. 1 (η_F/η_B getauscht, siehe Lücke 3); 4 Kontaktpunkte, Δt 5 µs | konstante Beschleunigung (Wert für das Raster nicht gelesen; im Einzelfall P2 0,5 m/s² für 200 ms), dann v_b = 0,1 m/s konstant, dann linear auf null; x_b/L 0,02–0,2 × f_b 0,2–6,5 N, 40 × 40 = 1600 Striche | Regime je Punkt (Helmholtz, Doppelgleiten, Mehrfachgleiten, S-Bewegung, „raucous“) wie Abb. 10; Grenzlinien unten | vW26 S. 12–16 | [wörtlich][Bild] |
| P2 Einzelfall | dto. | x_b/L = 0,075, f_b = 2,15 N, Beschleunigung wie P1 | Stegkraft, Kontakttemperatur bis ≈ 65 °C (τ + 20), Hystereseschleife μ über v, Abb. 6 | vW26 S. 12 | [wörtlich][Bild] |
| P3 Kraftreihe | dto. | x_b/L = 0,0874; f_b 0,23 / 0,35 / 0,47 / 0,65 / 0,88 / 1,22 / 1,51 / 2,10 / 2,96 / 4,18 N | Stegkraft Messung und Simulation, Abb. 9; bei 0,65 N misst man Doppelgleiten, das Modell nicht; bei 4,18 N „raucous“ früher als gemessen | vW26 S. 15 | [wörtlich][Bild] |
| P4 Einschwingen | Cello G (MC24 Tab. I/III), elastoplastisch ohne Temperatur | β = 0,0786 (55 mm von 0,7 m), a = 0,8722 m/s², f_N = 2,3433 N/m, 0,39 s | gemessene Stegkraft (Abb. 3/4 dort) | MC24 S. 1140 | [wörtlich][Bild] |
| P5 dto. thermisch | wie P4, MCV25 Tab. 1/2, 50 kHz | wie P4, v_b 0,3439 m/s | Abb. 3–5 dort (Guettler-Diagramme) | MCV25 S. 7 | [wörtlich][Bild] |
| P6 Schelleng Cello D3 | Kaplan D3 offen (146,8 Hz), M16D Tab. 2.1; Bogen M16b Tab. 1 | 100 × 100 Raster β–F_N, je 1 s, Auswertung der letzten 0,5 s | Gleit/Haft-Verhältnis, Schwerpunkt, Abflachung; thermischer Fall „identical to those used by Woodhouse [22]“ (= Woodhouse 2003, Werte nicht genannt) | M16b S. 6 | [wörtlich][Bild] |

**Grenzlinien aus vW26 Abb. 10 links (Messung)** [abgelesen mit `linien_fig10.py` am Bild
`seiten/vW2026_S16_Fig10links_300dpi-16.ppm/.png`, 300 dpi]: Rahmen x = 124 px (x_b/L = 0,02) bis 892 px (0,2), y = 77 px
(6,5 N) bis 742 px (0,2 N); Achsen logarithmisch, 768 px je Dekade in x, 438 px je Dekade in y (Probe: Teilstrich „1“
gerechnet bei 434,4 px, im Bild bei ≈ 433 px). Geraden-Anpassung je Linie, größte Abweichung der Linienpunkte 0,4 %:

| Linie (Bildunterschrift: „approximate“) | Gültigkeit x_b/L | Gleichung | bei x_b/L = 0,05 / 0,1 |
|---|---|---|---|
| Helmholtz-Untergrenze | 0,020–0,125 | F = 7,29·10⁻³ N · (x_b/L)^−1,602 | 0,90 N / 0,30 N |
| Helmholtz-Obergrenze | 0,076–0,197 | F = 0,106 N · (x_b/L)^−1,586 | — / 4,08 N |
| Doppel-/Mehrfachgleiten | 0,020–0,075 | F = 2,09·10⁻³ N · (x_b/L)^−1,767 | 0,42 N / — |

Ablesefehler: die Lage des Rahmens ±1 px → ±0,3 % in x, ±0,5 % in F; die Linien sind laut Bildunterschrift nur
„approximate“ von den Autoren gezogen [eigene Rechnung]. Die Steigungen (−1,6) liegen zwischen Schellengs −2 und −1 —
anders als bei GWM17 (Cello D3, v_b 0,05 m/s; bs11-Berichtigung: −2 und −1); andere Saite, andere Geschwindigkeit
[eigene Einschätzung].

**Zu P4:** f_N = 2,3433 N/m ist eine verteilte Kraft; über W_b = 0,01 m wären das 23,4 mN [eigene Rechnung] — das liegt
weit unter den Kräften in P1 (0,2–6,5 N). Wie f_N gemeint ist, habe ich nicht geklärt.

---

## Liste der Abweichungen (Regel 9)

- Kein Verfahren nachgebaut; die Rechnungen (`rechnung.py`) werten nur Gl. (44)/(2.24) und Torsionsformeln mit den
  Tabellenwerten aus. Die stationäre Abhängigkeit k_y(Θ) bzw. y(τ), μ_ss(τ) (vW26 Gl. 30–31) ist nicht nachgerechnet.
- Die Lesart „η_F/η_B vertauscht“ ist aus der eigenen Rechnung gegen Abb. 8b geschlossen, nicht von den Autoren bestätigt.

## Was die LumiViz-Sitzung selbst prüfen muss

1. Ob das Lesen über das Internet Archive (vW26, M16D, M16b, SW99, Springer-Seite) für die Ablage taugt.
2. vW26 S. 3: Definition von F_b (Gesamtkraft oder je Meter) — davon hängen a_τ, b_τ, c_τ und die Zeitkonstante ab.
3. vW26 Tab. 1: η_F/η_B-Tausch an Abb. 8b selbst nachrechnen; „Data availability statement“ S. 19 (nicht gelesen) —
   vielleicht liegen die 1600 Messungen offen.
4. MCV25 γ₂ = 0,0172 s⁻¹ gegen Q_T 29.
5. Pickering „Damp.“: die Lesart Dekrement × 100 ist aus dem Kopf der Tabelle geschlossen.

## Nicht gefunden (mit Suchwegen)

- **Woodhouse 2003, Tab. 1 (ρ_r, c_pr, c_vr, Leitfähigkeiten, ṁ, Schichtdicke):** Websuchen nach Titel und Stichworten;
  OpenAlex findet eine IOA-Fassung (DOI 10.25144/18216 → ioa.org.uk 404; Wayback-CDX für `ioa.org.uk/…woodhouse*`: leer);
  `publications.eng.cam.ac.uk/335654/` (Name nicht auflösbar). Gesucht auch in M16D (nur Formel, S. 78–81), M16b („All
  parameter values used here are identical to those used by Woodhouse [22]“, S. 6), vW26, MCV25, SW99, euphonics.org
  §9.6/9.6.2/9.6.3 (Suche „heat capacity“, „conductiv“, „diffusiv“, „density“, „kg“, „thickness“): keine Zahl.
- **Smith & Woodhouse 2000 (Green-Funktion, Gl. 20):** keine freie Fassung (Suche wie bs01).
- **Cobbold & Jackson 1992 (Messwerte):** nur als Zitat (SW99, G03); Suche nach Werten über eine Vulkanologie-Seite
  (`googlesites_volcanologyanalogues_gumrosin.html`) ohne Zahl.
- **η-Werte Violine, Viola, Kontrabass; gegriffene Saiten** außer GWM17: in M16D nur Cello und Gitarre (S. 38–41).
- **Torsion Viola; Violine mit Güte:** nicht gefunden; Woodhouse & Loach 1999 selbst nicht gesucht (nur über M16D, vW26).
- **Woodhouse & Galluzzo 2025 als PDF:** Springer 503, Cambridge 500; nur die HTML-Seite über das Archiv gelesen.

## Gesperrte bzw. nicht ladbare Dateien (für Patriks Handabruf)

| Vorschlag | DOI / Fundort | geprüfte Adresse, Fehler | wozu |
|---|---|---|---|
| `Woodhouse_2003_ThermalFrictionModel_ActaAcustica.pdf` | Acta Acustica united with Acustica 89 (2003) 355–368 (DOI nicht geprüft); IOA-Fassung DOI 10.25144/18216 | doi.org → ioa.org.uk 404 | Tab. 1 Stoffwerte |
| `Smith_Woodhouse_2000_TribologyRosin_JMPS.pdf` | J. Mech. Phys. Solids 48 (2000) 1633–1681 (DOI nicht geprüft) | nicht frei gefunden | g(t), Gl. 20 |
| `Cobbold_Jackson_1992_GumRosin_Tectonophysics.pdf` | Tectonophysics 210 (1992) 255–271 | nicht gesucht über Verlag | Messwerte Kolophonium |
| `Woodhouse_Galluzzo_2025_EnhancedTribologicalRosin_TribolLett.pdf` | 10.1007/s11249-025-02062-4 (CC BY) | link.springer.com/content/pdf/… 503; repository.cam.ac.uk/bitstreams/5f4c1051-7ef1-492b-adf1-a0e799c218fb/download 500 | PDF statt HTML |
| `Mansour_Woodhouse_Scavone_2016_EnhancedWaveBased_Part1_AAM.pdf` | 10.3813/aaa.919021; Cambridge handle 1810/261228 | doi.org/10.17863/CAM.6399 503 | Saitenverluste, Moden |
| `Mansour_Woodhouse_Scavone_2017_MinimumBowForce_AAM.pdf` | 10.3813/aaa.919060 | repository.cam.ac.uk/bitstreams/bc3ae3fc-7071-49f6-bb3e-c34581df730e/download 500 | Verluste gegriffen? |
| `Chatziioannou_vanWalstijn_Lampis_2026_BowStringTransients_POMA.pdf` | 10.1121/2.0002404 (CC BY) | pubs.aip.org …/035003_1_2.0002404.pdf 403; pure.qub.ac.uk 403 (Cloudflare) | weiterer Prüffall |
| `Serafin_Avanzini_Rocchesso_2003_SMAC.pdf` | air.unimi.it/retrieve/dfa8b99e-…/serafin_smac03.pdf | 403 | Vergleich elastoplastisch–plastisch |
| `Woodhouse_Loach_1999_TorsionalCelloStrings_ActaAcustica.pdf` | Acta Acustica 85 (1999) 734–740 (Angabe aus vW26 Lit. 45) | nicht gesucht | Torsion je Cellosaite |

Aufnahmen und Messdaten: keine geladen. Hinweis: die 1600 Messungen hinter vW26 Abb. 10 — Datenzugang nicht geprüft.

## Was der Auftrag verlangt hat und nicht geliefert ist

- Lücke 1: die Werte aus Woodhouse 2003 Tab. 1 (statt dessen zwei empirische Sätze); ein Gegenwert zur Wärmekapazität als
  Zahl.
- Lücke 2: die Formel g(t) selbst.
- Lücke 3: Violine, Viola, Kontrabass; gegriffen.
- Lücke 4: Viola; Violine mit Geschwindigkeit, Impedanz und Güte je Saite.

## Eigene Rechnungen — Ausgabe `rechnung.py` (gekürzt)

```
R1 vW26 Cello G2: rho*A 8,571 g/m, c 137,1 m/s, f0 97,90 Hz, Z0 1,175 kg/s
   wörtlich   Q = 4 (alle n);  getauscht n1 1328, n2 1254, n5 825, n10 368, n15 193, n20 117
R3 Torsion: vW26 c_T 830,9 m/s (c_T/c 6,06, Z_T 1,472 kg/s, Z_T/Z0 1,25)
            MC24 c_T 849,5 m/s (6,17; 1,427; 1,31); Startwerte 809,9 m/s (5,89; 1,361; 1,25)
            Torsions-Grundton 606,8 Hz; Q 29 -> sigma_2 65,7 1/s; gamma_2 0,0172 -> Q 110835
R5 f_N 2,3433 N/m * 0,01 m = 23,4 mN; beta 0,0786 * 0,7 m = 55,0 mm
```

Skripte im Ergebnisordner: `hole.py`, `hole_wdh.py` (Abruf mit Ablage und `abrufe/INDEX.md`), `oa_orte.py`
(OpenAlex-Fundorte), `html_text.py`, `linien_fig10.py`, `rechnung.py`. Seitenbilder unter `seiten/`.
