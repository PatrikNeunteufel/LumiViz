> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag
> `2026-11-17_bs11_bogen_saite_grundlagen` (gestellt in LumiViz S202), Lauf vom 2026-11-17 (claude-opus-5-5).  
> **Unverändert abgelegt in S311** — nur dieser Kopf ist dazugekommen.  
> **Skripte und Ausgaben** (`kern_nachbild.py`, `r1` bis `r9`) liegen in der Werkbank unter `ergebnisse/`; die PDFs unter
> `…\cmake\quellen\bogen-saite\`.
>
> **Gegengelesen in S311:**
>
> - **Galluzzo u. a. 2017** am Seitenbild: Gl. (1), Gl. (2) und Tab. 1 (S. 5), Abb. 3 (S. 7), Tab. 2 und die Zitate (S. 8):
>   stimmt.
> - **Schoonderwaldt u. a. 2008**, S. 619, Tab. VII am Seitenbild: stimmt. Dort auch: die kleinste Bogenkraft hängt zwischen 5
>   und 20 cm/s nicht an der Geschwindigkeit.
> - **Doppelgleiten am C++-Kern bestätigt** (Punkt 1 der Prüfliste): `../proben/2026-12-26_S311_gleitphasen.cpp`.
> - **Einwand zu Option B:** das Nachbild findet mit der Kurve Gl. (2) bei β ≥ 0,08 kein Helmholtz. In Abb. 3c der Quelle
>   füllt dieselbe Kurve das Gebiet, und S. 7 sagt, die untere Grenze treffe sie besonders gut. Die Quelle rechnet mit Torsion,
>   Biegesteife und dem Verlustmodell nach Tab. 1, das Nachbild und die Vorlage nicht; ohne Torsion fällt in der Quelle auch
>   der Ansatz aus der Reihe (S. 12, Abb. 12e). Der Schluss „die Reibkurve ist schuld“ trägt deshalb erst, wenn die Saite
>   vollständig ist.
> - **Galluzzo 2003** am Seitenbild: Gl. (1.12) S. 16, Abb. 6.6 und der Text S. 166: stimmt; Gl. (1.13) und (1.14) nur in der
>   Textebene. S. 166 nennt die Kurve k_y(Θ) selbst unsicher: gemessen nur bis 0,3 m/s.
> - **Berichtigung der Grenzlinien aus Abb. 3a** (an den Teilstrichen bei 600 dpi nachgemessen): **F_min = 8,6·10⁻⁴ N / β²**,
>   **F_max = 0,130 N / β**, die Steigungen sind also −2 und −1, nicht −1,75 und −1,17. Die Spalte „gemessen“ in §3b (Cello)
>   heißt damit bei β 0,030 / 0,057 / 0,080 / 0,130: 0,95–4,35 / 0,26–2,29 / 0,13–1,63 / 0,05–1,00 N. Die alten Werte lagen
>   bis 31 % daneben.
> - **Woodhouse 2014:** nur einzelne Zitate in der Textebene wiedergefunden, die Gleichungen S. 7 nicht am Bild gelesen.

---

# Bericht bs11 — Bogen-Saite: Berechnungsgrundlage für Reibung, Schelleng-Fenster, Korpus, Verluste, Rechenaufwand

- **Auftrag:** `auftraege/2026-11-17_bs11_bogen_saite_grundlagen.md` (Reihe `bogen-saite`, Voraussetzung bs01 — liegt vor)
- **Datum:** 2026-11-17 (zugleich Abrufdatum) · **Modell:** claude-opus-5-5
- **Reichweite:** 3 Websuchen, 1 `WebFetch` (Zenodo-Seite), 13 rohe Abrufe mit `curl` (5 PDFs gelesen, 3 Repositorien-Seiten,
  2 Fehlerseiten, 1 HEAD-Abfrage mit Bot-Sperre). Lokal gelesen: bs01-Bericht, IC-Doku (`ic/modell.md`, `modell-entwurf.md`,
  `offen.md`, `messplan.md`, `recherche/2026-10-26_physik_rechenverfahren.md`), Code `Bogen.hpp/.cpp`, `Vorgaben.cpp`,
  `Stimmung.inc`, `gemeinsam/Reibung.cpp`, `gemeinsam/Rohr.hpp/.cpp`; aus `…\cmake\quellen\` Woodhouse u. a. 2012 (hammer-saite).
- **Nicht erreicht:** core.ac.uk (403), Firth „The wolf in the cello“ bei ioa.org.uk (404), TU-Darmstadt-Dissertation zum Wolf
  (Bot-Prüfung „Anubis“ — nicht umgangen), Zenodo-API 13374477 (403; die Seite über `WebFetch` gelesen), Woodhouse 2003
  (thermische Stoffwerte) und Smith & Woodhouse 2000 — nicht erneut gesucht (bs01: keine freie Fassung).
- **Rechnungen:** ein Python-**Nachbild des Kerns** (`kern_nachbild.py`: `rechneStreichTon`, `reibung`, `RohrKern`, `Verlust`,
  `Ring::lies` Zeile für Zeile übertragen; nur Arco, eine Note, ohne Vibrato/Bogenwechsel) und die Skripte R1–R9; jede
  Ausgabe liegt als `<skript>.txt` daneben. Seitenbilder der geprüften Stellen unter `seiten/`.

**Marken:** `[wörtlich]` Wortlaut/Tabellenwert aus der Quelle; `[Bild]` am Seitenbild geprüft; `[abgelesen]` aus einer
Abbildung (Genauigkeit genannt); `[Werkzeug]` nur aus der Antwort eines Abrufwerkzeugs; `[Code]` aus dem Code der
Vorlage gelesen; `[eigene Rechnung]`, `[eigene Herleitung]`, `[eigene Einschätzung]`.

**Vorweg — ein Widerspruch im Auftrag:** Prüfstein M2 (`ic/messplan.md:27–31`) soll das Schelleng-Fenster gegen Lampis,
Zenodo 13374477 prüfen. Der Datensatz enthält laut Beschreibung aber Stegkraft „at different bow forces and bow
accelerations“ an Cello-G2-Saiten — also **Guettler-Diagramme** (Ansatz), kein Schelleng-Fenster (Kraft über β) [Werkzeug,
Zenodo-Seite; gleichlautend `daten/Lampis_Zenodo13374477/HERKUNFT.md` Z. 9–11]. β und v_B nennt die Seite nicht [Werkzeug].
M2 ist darum hier gegen die **gemessenen Schelleng-Diagramme** von Galluzzo u. a. 2017 (Cello D3) und Schoonderwaldt u. a.
2008 (Violine D) gerechnet; Lampis gehört zu M2b.

---

## Kurzbefund

1. **Das „Haften 0,82 statt 0,92“ ist kein runder Helmholtz-Knick, sondern Doppelgleiten.** Bei der mf-Kraft des Kerns
   (Cello D3, 0,473 N, v_B 0,179 m/s) gleitet die Saite im Nachbild **zweimal je Periode**, je ≈0,09 T, mit halber
   Gleitgeschwindigkeit (−1,08 statt −2,09 m/s); 1 − 2·0,09 = 0,82. Erst ab ≈1,0 N eine Gleitphase je Periode, Haften
   0,905–0,914 gegen ideal 0,921 [eigene Rechnung, R1/R1b].
2. **Das Fenster-Kriterium des Kerns (Haften > 50 %, ±50 Cent) lässt Mehrfachgleiten als „spielt“ durch.** Die echten
   Helmholtz-Fenster des Nachbilds sind schmal (Faktor 2–3) und liegen am oberen Rand; für Cello C/G und alle
   Kontrabass-Saiten gibt es bei 0,6-s-Tönen keines, bei langen Tönen erst ab 2–8 N [eigene Rechnung, R4/R4b].
3. **Viola C3** (pp schwingt nicht, mf Oktave): weder A0 noch Z₀ — die Kraft des Kerns liegt bei allen drei Stärken
   unter der Helmholtz-Untergrenze des Modells; die Saite gleitet zwei- (pp, mf) bzw. viermal (ff) je Periode, bei mf mit
   H2 **+19,4 dB über H1** — daher die Oktave. Steg starr ändert nichts [eigene Rechnung, R3].
4. **M2 verfehlt:** gegen Schoonderwaldt (Violine D, v_B 10 cm/s) liegt die Helmholtz-Untergrenze des Nachbilds beim
   1,5- bis 2,3-Fachen der gemessenen, die Obergrenze beim 0,2- bis 0,66-Fachen (Toleranz M2: ±20 %) [eigene Rechnung, R2c].
5. **96 kHz gegen 48 kHz:** im Helmholtz-Zustand Teiltöne 1–10 innerhalb ±1,6 dB (96) bzw. ±2,2 dB (48) gegen 192 kHz;
   Tonhöhe ohne Nachstimmen +1…+7 Cent (96) bzw. +6…+30 Cent (48). Die Lage der Fenstergrenzen hängt aber an der Rate
   (Violine E5 0,4 N: bei 96 kHz Unteroktave, bei 48 und 192 kHz Helmholtz) [eigene Rechnung, R8].
6. **Abklingen:** das Verlustfilter erster Ordnung trifft die Soll-Güte nur bei k = 1 und k = 8; dazwischen klingt der
   Teilton bis **48 % zu lang**, darüber bis **47 % zu kurz** (k = 20) — unabhängig von der Rate [eigene Rechnung, R5].
7. **Rechenaufwand:** ≈250 Multiplikationen und ≈38 transzendente Aufrufe je Ausgabetakt bei 48 kHz (intern 96 kHz);
   davon ≈36 (18 je internem Takt) allein für Steuerung und `kraftZiel`, die je Takt neu gerechnet werden
   [eigene Rechnung, Zählung am Code].

---

## Gelesene PDFs (Regel 12)

| Kurz | Autor(en), Jahr, Titel wie auf der ersten Seite | URL | Datei unter `abrufe/` |
|---|---|---|---|
| GWM17 | P. M. Galluzzo, J. Woodhouse, H. Mansour, „Assessing friction laws for simulating bowed-string motion“, akzeptierte Fassung vom „August 4, 2017“ (Acta Acustica 103) | repository.cam.ac.uk/bitstreams/d7446362-cc0c-4385-9030-9c1e745e5458/download | `Galluzzo_Woodhouse_Mansour_2017_FrictionLaws_AAM.pdf` |
| SGA08 | Erwin Schoonderwaldt, Knut Guettler, Anders Askenfelt, „An Empirical Investigation of Bow-Force Limits in the Schelleng Diagram“, Acta Acustica united with Acustica 94 (2008) 604–622 | knutsacoustics.com/files/schoonderwaldt-et-al.-empirical-schelleng.pdf | `Schoonderwaldt_Guettler_Askenfelt_2008_EmpiricalSchelleng.pdf` |
| W14 | Jim Woodhouse, „The acoustics of the violin: a review“, akzeptierte Fassung (Fußzeile „RepProgPhys violin … 13/8/14“) | repository.cam.ac.uk/bitstreams/8f1d3eee-bbd8-4c7a-b5ee-1b619930691a/download | `Woodhouse_2014_AcousticsViolinReview_AAM.pdf` |
| G03 | Paul M Galluzzo, „On the playability of stringed instruments“, Dissertation, Trinity College, 3 October 2003 | repository.cam.ac.uk/bitstreams/68830e1d-c0d7-4fb1-b88b-7cbe754d653e/download | `Galluzzo_2003_PlayabilityStringedInstruments_Diss.pdf` |
| W12 | Woodhouse u. a. (2012), „Perceptual thresholds …“, Acta Acustica united with Acustica 98 (lokal, `…\cmake\quellen\hammer-saite\Woodhouse_Manuel_Smith_Wheble_Fritz_2012_PerceptualThresholdsGuitarModels_ActaAcustica_LAM.pdf`; nur S. 477) | — | nicht neu geladen |

Prüfsummen und Abrufzeiten: `abrufe/INDEX.md`. Fehlerseiten: `Galluzzo_Woodhouse_Mansour_2017_FrictionLaws_core.pdf`
(HTML, 403), `Firth_oJ_WolfInTheCello_IOA_HTTP404.html`, `zenodo_13374477.json` (403).

---

## 1. Gleichungen (nummeriert)

| Nr. | Gleichung | Quelle, Seite | Marke |
|---|---|---|---|
| G1 | μ = 0,4·e^((v−v_b)/0,01) + 0,45·e^((v−v_b)/0,1) + 0,35 (v Saite am Bogenpunkt, v_b Bogen, m/s) | GWM17 Gl. (1), S. 5 | [wörtlich][Bild] |
| G2 | μ = 0,4·e^((v−v_b)/0,7) + 0,35 („reconstructed friction-curve model“) | GWM17 Gl. (2), S. 5 | [wörtlich][Bild] |
| G3 | v = f/2Z₀, Z₀ = √(Tm) (unendliche Saite) | W14 Gl. (1), S. 7 | [Bild] |
| G4 | v = v_h + f/2Z₀ (v_h: zurückkehrende Wellen aus h₁, h₂) | W14 Gl. (2), S. 7 | [Bild] |
| G5 | Hysterese (Friedlander-Mehrdeutigkeit): „the string continues to slip as long as possible, but when it decreases through the range it continues to stick as long as possible. The middle intersection … is unstable and is never chosen“ | W14 S. 9; GWM17 S. 5 | [wörtlich][Bild] |
| G6 | F_max = 2Z₀v_B / ((μ_s − μ_d)β) | SGA08 Gl. (1), S. 604 | [Bild] |
| G7 | F_min = Z₀²v_B / (2R(μ_s − μ_d)²β²) | SGA08 Gl. (2), S. 604 | [Bild] |
| G8 | μ = μ′_d + K/(z − z₀), z = v_B/β; F_min = Z₀²/(2R(μ_s−μ′_d)) · (v_B + βz₀)/β²; F_max = 2Z₀/(μ_s−μ′_d) · (v_B + βz₀)/β | SGA08 Gl. (3)–(5), S. 605 | [Bild] |
| G9 | Torsion: Z₀ in G6 durch Z_tot = Z₀Z_R/(Z₀+Z_R) ersetzen, Z_R „typically a factor 2 to 4 higher than Z₀“; in G7 Z₀² durch Z_tot·Z₀ | SGA08 S. 605 | [wörtlich][Bild] |
| G10 | c_upper = 2Z₀v_B/(μ_s−μ_d), c_lower = Z₀²v_B/(2R(μ_s−μ_d)), also F_max = c_upper/β, F_min = c_lower/β² | SGA08 Gl. (6)–(7), S. 611 | [Bild] |
| G11 | Q₁ = πf₁τ₁; R = Z₀·coth(T₁/2τ₁) ≈ 2Z₀τ₁/T₁ ≈ 2Z₀Q/π | SGA08 S. 617 und Anhang (A1)–(A3), S. 621 | [Bild] |
| G12 | Wärmebilanz am Kontakt: μN(v_b − v) = ṁ_out c_vr Θ_out − ṁ_in c_vr Θ_in + ρ_r V_r c_pr dΘ/dt + ∫ g(t−τ)Θ(τ)dτ | G03 Gl. (1.12), S. 16 | [Bild] |
| G13 | thermisch-viskos: f = Aγ(Θ)(v_b − v)/δ_r; thermisch-plastisch: f = A·k_y(Θ)·sgn(v − v_b) | G03 Gl. (1.13) S. 17, (1.14) S. 18 | [Bild] |
| G14 | Valette-Verlustmodell: η_n = [T(η_F + η_A/ω_n) + EIη_B(nπ/L)²] / [T + EI(nπ/L)²]; B = EIπ²/(TL²), f_n ≈ nf₀√(1+Bn²) | W12 Gl. (2)–(4), S. 477 | [Bild] |
| G15 | Mode des Kerns: Y(s) = C·s/(s² + (ω_n/Q)s + ω_n²), C = Y_max·ω_n/Q; Durchgriff D = ½ΣC_n/f_s | `gemeinsam/Rohr.cpp` Z. 53–60, 224–240 | [Code] |
| G16 | Modalmasse am Steg M = Q/(Y_max·ω_n) (aus G15: Y = (1/M)·s/(…)) | — | [eigene Herleitung] |
| G17 | Verlust über den Steg je Teilton: 1/Q_Steg,k = 2Z₀·Re Y(f_k)/(πk) (aus |λ|² ≈ 1 − 4Z₀ Re Y je Umlauf; für k = 1 gleich G11 mit R = 1/Re Y) | — | [eigene Herleitung] |
| G18 | Kopplung Saite–Mode: 2M(ω−ω_b)(ω−ω_n) = T/L ⇒ Aufspaltung ±√(T/(2ML)); Kennzahl ν = √(T/(2ML)) / (ω_b/2Q) | — | [eigene Herleitung], nicht gegengeprüft |
| G19 | Stegkraft der Helmholtzbewegung: Sägezahn mit Hub ΔF = 2Z₀v_B/β, Effektivwert ΔF/(2√3) | — | [eigene Rechnung] |

**Zahlenproben gegen Werte der Quellen:**
- G1: μ(0) = 1,2; μ(Δv = 0,5 m/s) = 0,353 — Abb. 2 von GWM17 zeigt die schwarze Kurve bei −0,5 m/s auf etwa 0,35 und den
  Haftbereich bis 1,2 [abgelesen ±0,02]. G2: μ(0) = 0,75 — rote Kurve Abb. 2 endet bei ≈0,75 [abgelesen].
- G7/G10/G11 gegen SGA08 Tab. VI/VII (Violine D offen, Z₀ 0,25, v_B 0,10, Δμ 0,55, R 65): c_lower = 0,25²·0,1/(2·65·0,55) =
  **0,087 mN** — Tab. VII „c_lower, Schelleng“ 0,088 mN [wörtlich][Bild] ✓. R = 2Z₀Q/π ergibt 76,4 / 65,3 / 44,7 / 108,3 kg/s
  gegen Tab. VI 76 / 65 / 45 / 108 kg/s ✓ (`r6_verluste.txt`).
- G19 gegen das Nachbild: Cello D3, Z₀ 0,55, v_B 0,179, β 0,079 → ΔF = 2,49 N, Effektivwert 0,72 N = −2,9 dB re 1 N;
  Nachbild im Helmholtz-Zustand −3,0 dB (`r9_pegel.txt`) ✓.
- G14: nur die Form am Bild geprüft; ein Zahlenwert der Quelle zum Gegenrechnen fehlt (W12 ist eine Gitarrenarbeit).

---

## 2. Frage 1 — Reibkurve, Haften, thermisches Modell

### 2a Schritt für Schritt: Reibung im Kern (Galluzzo Gl. 1, Friedlander, Hysterese)

Je Takt (`gemeinsam/Reibung.cpp`, [Code], gegen G1, G4, G5):
1. v_h = Summe der ankommenden Schnellewellen (vom Sattel, vom Steg) — G4.
2. Haftkraft f_H = 2Z₀(v_B − v_h). Haftet es und |f_H| ≤ μ_s·F_B (μ_s = 1,2): weiter haften (G5, zweite Hälfte).
3. Sonst Gleiten: Schnitt der Geraden v = v_h + f/2Z₀ mit f = −sgn·F_B·μ(|Δv|): Nullstelle von g(x) = x − d + (F_B/2Z₀)·μ(x),
   d = |v_h − v_B|, und zwar der **äußerste** Schnittpunkt (G5, erste Hälfte) — Newton ab dem letzten Gleitpunkt, sonst
   16-Punkte-Raster von x = d abwärts mit 30 Halbierungen.
4. Kein Gleitpunkt, aber Haften möglich → haften. Beides nicht (nur bei Sprüngen der Steuerung) → Kraft an der Haftgrenze.

Zahlenbeispiel (Cello D3 Helmholtz): Gleiten mit Δv ≈ v_B/β = 2,27 m/s gibt μ = 0,35 + 0,45·e^(−22,7) = 0,350; das
Nachbild zeigt im Gleiten v ≈ −2,25 m/s gegen ideal −v_B(1−β)/β = −2,09 m/s (`r1b_gleitphasen.txt`) [eigene Rechnung].

### 2b Warum der Kern 0,82 statt 0,92 haftet (nachgerechnet)

Nachbild, Cello D3, v_B = 0,179 m/s (Expression 0,5), Abstand 55 mm, Längenfaktor 1,009 (`Stimmung.inc`, Note 50),
F = 0,473 N (= `kraftZiel` bei mf aus den Fenstern in `Stimmung.inc`: u = √(0,0566·0,761), o = √(0,761·1,522), F = √(u·o)).
β = 0,0790, 1 − β = 0,921. Ausgabe `r1_haften.txt`, `r1b_gleitphasen.txt` [eigene Rechnung]:

| Fall | Haftanteil | Gleitphasen je Periode | Tonhöhe |
|---|---|---|---|
| A ideal (Q = ∞, Steg starr, ganzzahlige Verzögerung) | 0,821 | 4,0 | −11,0 Cent |
| B wie A mit Lagrange | 0,810 | 7,9 | −11,0 Cent |
| C wie B mit Verlust Q = 500 | 0,822 | 2,0 | −0,8 Cent |
| D wie C ohne Lagrange | 0,821 | 2,0 | +1,0 Cent |
| **E Kern** (Q 500, Lagrange, Korpus Cello) | **0,820** | **2,0** | −0,8 Cent |
| F wie E mit Reibkurve G2 | 0,760 | 4,2 | 0,0 Cent |

Kraftreihe im Fall E: 0,10 N → 0,537 (5 Gleitphasen) · 0,20 → 0,715 (3) · 0,30 → 0,735 (3) · **0,47 → 0,820 (2)** · 0,70 →
0,832 (2) · **1,00 → 0,874 (1,8)** · **1,50 → 0,910 (1,0)**. Gleitphasen einer Periode bei 0,47 N: bei 0,205 T und 0,714 T,
je 0,090 T lang, Mindestgeschwindigkeit −1,08 m/s; bei 1,0 N eine Phase von 0,093 T (−2,25 m/s); bei 1,5 N 0,087 T.

**Antwort:** 0,82 = 1 − 2 × 0,09 — **zwei Gleitphasen je Periode** (Raman: „higher type“; W14 S. 9: „two slips per cycle
instead of one, the result of a bow force just below the Schelleng minimum value“ [wörtlich][Bild]). Die Tonhöhe bleibt
richtig, weil die zwei Gleitphasen nicht symmetrisch liegen (0,51 T Abstand). Dass auch die verlustfreie Saite (A)
bei dieser Kraft nicht Helmholtz spielt, zeigt: Ursache ist die **Kraft unter der Helmholtz-Untergrenze des Modells**,
nicht der Verlust, nicht Lagrange, nicht der Korpus. Der Anteil des runden Knicks ist kleiner: mit einer Gleitphase
gleitet die Saite 0,087–0,093 T statt β = 0,079 T, also **10–18 % länger** als ideal (Woodhouse: „the more rounded the
waveform“ bei kleiner Kraft, W14 S. 5 [wörtlich]). Mit wachsender Kraft wird der Ton tiefer (−0,8 → −3,6 Cent von 0,47 auf
1,0 N), wie W14 S. 9–10 („the note may play progressively flat“) [wörtlich][Bild].

Die verlustfreie Saite wird oberhalb ≈1 N chaotisch (viele kurze Gleitphasen, −23 Cent) — als Bezug für „ideal“ taugt sie
mit G1 nur bei kleinen Kräften [eigene Einschätzung].

### 2c Thermisches Modell (Smith & Woodhouse, nach Galluzzo) — was belegt ist und was fehlt

1. Zustand: eine Kontakttemperatur Θ (Mittel über die Kontaktzone) — GWM17 S. 6 [wörtlich][Bild].
2. Wärmebilanz G12: erzeugte Leistung μN(v_b − v) = Konvektion + Speicherung + Leitung (Green-Funktion g) [Bild].
3. Reibgesetz plastisch G13: f = A·k_y(Θ)·sgn(v − v_b); Friedlander-Konstruktion mit waagrechten Geraden je Θ
   (G03 Abb. 1.13) [Bild]. Die plastische Fassung passte besser als die viskose (GWM17 S. 6, G03 S. 18) [wörtlich].
4. k_y(Θ) ist **nicht gemessen**, sondern so gewählt, dass das Modell die stationäre Gleitreibung (≈ G1) wiedergibt
   (G03 S. 166, GWM17 S. 6) [wörtlich][Bild]. Kurve G03 Abb. 6.6, μ über Θ (°C über Umgebung) [abgelesen, ±0,03 / ±1 °C]:
   Θ 0 → 1,20; 10 → 1,12; 20 → 0,95; 30 → 0,69; 40 → 0,45; 50 → 0,36; ≥ 60 → 0,35. Umrechnung k_y = μ·N/A mit
   N/A = 3,82 MPa bei A = 0,79 mm² [wörtlich][Bild, G03 S. 166].
5. Kontakt (GWM17 Tab. 2, S. 8) [wörtlich][Bild]: Kontaktradius 250 / 200 / 500 µm, Bezugskraft 1 / 1 / 3 N,
   Schichtdicke 1 / 1 / 10 µm (Galluzzo-Prüfstand / Schumacher / Gleichgewichtsgleiten); „Coulomb's law was assumed, so
   that the contact radius was proportional to the square root of the normal force“.
6. **Fehlt:** ρ_r, c_pr, c_vr, Wärmeleitung (g(t)), Massenströme ṁ — laut GWM17 „exactly as listed in Table 1 of [18]“
   (Woodhouse 2003), nicht erreicht. Ohne sie ist das Modell **nicht vollständig nach Quelle** baubar.
7. Urteil der Quellen: thermisch „significantly better“ (GWM17 Abstract) [wörtlich]; Schelleng-Diagramm „matches the red
   lines quite well, overflowing them a little“, aber „possibly a little too benign“ (GWM17 S. 8) [wörtlich][Bild].

---

## 3. Frage 2 — Schelleng-Fenster

### 3a Gemessene Bezüge für M2

**Cello D3, Galluzzo-Prüfstand, v_B = 0,05 m/s** (GWM17 Abb. 3a, „lines … simply intended as a guide to the eye“, S. 7)
[abgelesen aus dem Bild `seiten/Galluzzo2017_S7_Fig3a_300dpi-07.png`, log-Achsen, Genauigkeit ±10 %]: Untergrenze von
(β 0,0157; 2,57 N) bis (β 0,102; 0,098 N), Steigung −1,75; Obergrenze von (β 0,0469; 3,38 N) bis (β 0,183; 0,685 N),
Steigung −1,17.

**Violine D offen, v_B = 0,10 m/s** (SGA08 Tab. VII, S. 619) [wörtlich][Bild]: R 65 kg/s, c_upper 91 ± 8 mN, Δμ 0,55,
c_lower **0,69 ± 0,04 mN** (Schelleng-Vorhersage 0,088 mN). Monochord D: c_lower 0,47; gegriffen: 1,56; Monochord E: 0,17.
„The minimum bow force was found to be independent of bow velocity“ (S. 604) und c_lower ∝ R^−2,3 (S. 618) [wörtlich][Bild].

### 3b Nachbild gegen die Messung (M2)

Helmholtz = eine Gleitphase je Periode und ±50 Cent; „Kern-Kriterium“ = wie `stimme` (Haften > 50 %, ±50 Cent). Raster
2^(1/4) (Schritt 19 %), 5 mN–8 N. Ausgabe `r2_galluzzo_rig.txt`, `r2c_schoonderwaldt.txt` [eigene Rechnung].

| Bezug | β | gemessen F_min–F_max (N) | Nachbild Helmholtz (N) | Nachbild Kern-Kriterium (N) | Schelleng G6/G7 (Δμ 0,85, R = 2Z₀Q/π) |
|---|---|---|---|---|---|
| Cello D3, 0,05 m/s, Steg starr, Q 500 | 0,030 | 0,83–5,71 | 1,81–2,15 | 0,040–0,905 | 0,066–2,16 |
| dto. | 0,057 | 0,27–2,69 | 0,54–0,91 | 0,034–1,08 | 0,018–1,14 |
| dto. | 0,080 | 0,15–1,81 | 0,27–0,64 | 0,028–0,905 | 0,009–0,81 |
| dto. | 0,130 | 0,06–1,02 | 0,16–0,32 | 0,017–0,64 | 0,004–0,50 |
| Violine D, 0,10 m/s, Korpus Violine, Q 410 | 1/30 | 0,621–2,730 | 0,905–1,810 | 0,034–1,810 | (Schelleng F_min 0,079) |
| dto. | 1/20 | 0,276–1,820 | 0,453–0,761 | 0,024–1,076 | 0,035 |
| dto. | 1/13 | 0,117–1,183 | 0,269–0,640 | 0,020–0,761 | 0,015 |
| dto. | 1/8 | 0,044–0,728 | 0,095–0,226 | 0,020–0,538 | 0,0056 |
| dto. | 1/6 | 0,025–0,546 | 0,057–0,113 | 0,020–0,381 | 0,0032 |

Ergebnis: **Helmholtz-Untergrenze des Nachbilds 1,5–2,3 × gemessen, Obergrenze 0,2–0,66 × gemessen**; das gemessene
Verhältnis F_max/F_min ist (Violine) 4,4–22, im Nachbild 1,7–2,4. Das Kern-Kriterium dagegen liefert Untergrenzen weit **unter** der
Messung (es zählt Mehrfachgleiten mit). Mit der Kurve G2 erreicht das Nachbild bei β ≥ 0,08 gar kein Helmholtz
(`r2_galluzzo_rig_gl2.txt`). GWM17 sagt zur eigenen Simulation mit G1 Ähnliches: „the classical friction curve gives
results considerably at variance with the measurements“ (S. 8) [wörtlich][Bild].

### 3c Je Instrument: leere Saiten mit den Daten der Vorlage

Schelleng G6/G7 mit Δμ = 0,85 (G1), R = 2Z₀Q/π (G11, Q aus `Vorgaben.cpp`); „×7,8“ = F_min mal Verhältnis gemessen/Schelleng
der Violine D offen (0,69/0,088, SGA08 Tab. VII) — eine Übertragung, keine Messung. Nachbild: 0,45 s je Ton (tiefe Saiten
länger), Korpus der Vorlage. Ausgabe `r4_fenster_alle.txt`; „—“ = kein Helmholtz-Lauf; „(1 Pkt.)“ = ein einzelner
Rasterpunkt, am unteren Rand ein Übergangsartefakt [eigene Rechnung].

| Instrument | Saite | Z₀ kg/s | β | R kg/s | pp (0,08 m/s): Schelleng · ×7,8 · Nachbild H | ff (0,4 m/s): Schelleng · ×7,8 · Nachbild H |
|---|---|---|---|---|---|---|
| Violine | G3 | 0,337 | 0,0765 | 88 | 0,012–0,83 · 0,095 · 0,32–0,64 | 0,061–4,15 · 0,48 · 1,52–2,56 |
| Violine | D4 | 0,250 | 0,0765 | 65 | 0,009–0,62 · 0,071 · 0,23–0,45 | 0,045–3,08 · 0,35 · 0,76–2,15 |
| Violine | A4 | 0,188 | 0,0765 | 49 | 0,007–0,46 · 0,053 · 0,135–0,27 | 0,034–2,31 · 0,27 · 0,64–1,52 |
| Violine | E5 | 0,180 | 0,0765 | 47 | 0,007–0,44 · 0,051 · 0,067–0,38 | 0,033–2,22 · 0,26 · 0,64–1,52 |
| Viola | C3 | 0,490 | 0,0773 | 128 | 0,017–1,19 · 0,14 · 0,54–0,91 | 0,087–5,96 · 0,68 · — |
| Viola | G3 | 0,320 | 0,0773 | 84 | 0,011–0,78 · 0,089 · 0,27–0,64 | 0,057–3,90 · 0,44 · 1,28–2,15 |
| Viola | D4 | 0,223 | 0,0773 | 58 | 0,008–0,54 · 0,062 · 0,19–0,45 | 0,040–2,71 · 0,31 · 0,76–1,52 |
| Viola | A4 | 0,178 | 0,0773 | 47 | 0,006–0,43 · 0,049 · 0,11–0,38 | 0,032–2,17 · 0,25 · 0,64–1,28 |
| Cello | C2 | 1,483 | 0,0797 | 472 | 0,041–3,50 · 0,32 · — | 0,20–17,5 · 1,58 · — |
| Cello | G2 | 0,908 | 0,0797 | 289 | 0,025–2,14 · 0,19 · 1,52 (1 Pkt.) | 0,12–10,7 · 0,97 · — |
| Cello | D3 | 0,550 | 0,0797 | 175 | 0,015–1,30 · 0,12 · 0,45–0,91 | 0,075–6,49 · 0,59 · — |
| Cello | A3 | 0,576 | 0,0797 | 183 | 0,016–1,36 · 0,12 · 0,64–1,08 | 0,079–6,80 · 0,62 · 3,62–4,31 |
| Kontrabass | E1 | 3,706 | 0,0802 | 1180 | 0,10–8,70 · 0,78 · — | 0,50–43,5 · 3,91 · — |
| Kontrabass | A1 | 2,692 | 0,0802 | 857 | 0,073–6,32 · 0,57 · — | 0,36–31,6 · 2,84 · — |
| Kontrabass | D2 | 1,954 | 0,0802 | 622 | 0,053–4,59 · 0,41 · — | 0,26–22,9 · 2,06 · — |
| Kontrabass | G2 | 1,440 | 0,0802 | 458 | 0,039–3,38 · 0,30 · 2,15 (1 Pkt.) | 0,19–16,9 · 1,52 · — |

Gegenprobe mit langen Tönen (1,4 s, Auswertung ab 0,8 s; `r4b_tief_lang.txt`): Cello C2 Helmholtz erst bei **2 N**
(v_B 0,08), **4 N** (0,179), **8 N** (0,4); Kontrabass E1 nur bei **8 N** und v_B 0,08, sonst nicht bis 8 N. Zum Vergleich
der Spielbereich: Violine 0,5 N (piano) bis 2 N (forte) (Askenfelt 1988 nach bs01 [wörtlich dort]); Galluzzos
Cello-Guettler-Diagramme 0,4–3,2 N (GWM17 S. 8) [wörtlich][Bild].

Abhängigkeit von Z₀ (bs01-Bänder, G1): F_min ∝ Z₀², F_max ∝ Z₀. Viola C: Z₀ 0,485–0,619 → F_min-Faktor 1,6 über das Band;
Kontrabass E: 3,26–3,85 → 1,4 [eigene Rechnung].

---

## 4. Frage 3 — Korpus am Steg, Wolfton, Viola C3

### 4a Moden in der Form des Kerns (eine Richtung: Admittanz in Streichrichtung, G15)

| Instrument | Kern heute: Hz (Q, Y_max s/kg) | Belege aus bs01 (nur Frequenzen) | Güte / Stärke |
|---|---|---|---|
| Violine | 272,5 (50; 0,05) · 407 · 475 · 541 (je 50; 0,05) · 2300 (2; 0,05) | A0 275 ± 9, CBR 407 ± 31, B1− 475 ± 16, B1+ 541 ± 22 (17 Instr., Bissinger 2008 S. 1767) | offen; A0 Q ≈ 9,4 bzw. 16 im **abgestrahlten** Schall (Coffey 2013, nach bs01) — nicht die Stegadmittanz |
| Viola | 209,8 · 280,8 · 327,8 · 373,3 (je 50; 0,05) · 1495 (2; 0,05) | A0 208–244 an fünf Violen; 16½": A0 224, A1 390, 455, 950, 995 Hz (Coffey 2013, nicht begutachtet) | offen |
| Cello | 104 (20; 0,02) · **174,1 (13,4; 0,0525)** · 1000 (2; 0,03) | Wolf-Mode Zhang & Woodhouse Tab. II (Bestand) | nur die Wolf-Mode belegt |
| Kontrabass | 66 (20; 0,02) · 115 (13,4; 0,0525) | A0 58–68, T1 82–114 Hz (vier Bässe), typisch 65/110 (Askenfelt 1982, nach bs01) | offen; Güte/Stärke vom Cello übertragen |

Modalmassen nach G16 [eigene Rechnung]: Cello-Wolfmode **0,233 kg**; Viola A0 0,759 kg; Violine A0 0,584 kg; Kontrabass
T1 0,353 kg (übertragen). Eine zweite Richtung (senkrecht zur Decke) gibt es im Kern nicht; Werte dafür nicht gefunden.

### 4b Wolfton Cello F3

Bedingung (W14 S. 11–12) [wörtlich][Bild]: Verluste am nachgebenden Steg heben die Mindestkraft; trifft die Note eine
starke Mode, wächst die Korpusbewegung „with a timescale determined by the damping factor of the mode“, die Mindestkraft
überholt die Bogenkraft, es folgt Doppelgleiten, der Korpus klingt ab, Helmholtz setzt wieder ein — „warbling wolf“;
stärker auf den tiefen, schweren Saiten und bei leichter Bogenkraft; größere Instrumente sind „under-sized compared to a
scaled-up violin“, darum stärkere Kopplung. Eine Zahlenbedingung (Schelleng 1963, Firth) habe ich nicht erreicht.

Zahlen mit den Vorgaben (`r7_wolf.txt`) [eigene Rechnung nach G7, G11, G16–G18]:

| Instrument, Mode | Saite (Z₀) | Faktor F_min(Korpus)/F_min(starr) = 1 + R_Saite·Re Y | Kopplung ν (G18) |
|---|---|---|---|
| Cello 174,1 Hz | C (1,48) · G (0,91) · D (0,55) | **25,9 · 16,3 · 10,2** | 0,82 · 0,64 · 0,50 |
| Viola 209,8 Hz | C (0,49) · G (0,32) | 7,4 · 5,2 | 0,88 · 0,71 |
| Violine 272,5 Hz | G (0,34) · D (0,25) | 5,4 · 4,3 | 0,73 · 0,63 |
| Kontrabass 115 Hz (übertragen) | E · A · D | 63 · 46 · 34 | **1,29 · 1,10 · 0,94** |

Nachbild F3 (174,61 Hz), v_B 0,179, Abstand 55 mm, Anteil der 25-ms-Fenster mit Helmholtz [eigene Rechnung]:
- D-Saite: mit Korpus Helmholtz erst bei 1,6 N (87 %, dazwischen Fenster mit 4,6 Gleitphasen = Wechsel), starr schon bei
  0,8 N (87 %), bei 1,6 N 100 %.
- G-Saite: mit Korpus 1,6 N (100 %), starr 0,8 N (100 %).
- C-Saite: mit Korpus 0,8 N (100 %), aber 1,6 N **0 %** (1,8–2,3 Gleitphasen); starr 0,4 N (56 %), 0,8 N (100 %), 1,6 N 79 %.

Der Korpus verdoppelt im Nachbild die Helmholtz-Untergrenze an F3 (ein Rasterschritt ×2); Schelleng sagt ×10 (D-Saite).
Die Kern-Tests nennen 0,226 N an F3 gegen 0,057 N an C3 (`ic/modell.md` §4) — das sind Untergrenzen des Kern-Kriteriums,
also mit Mehrfachgleiten (§2b). **Auffällig:** mit den vom Cello übertragenen Werten ist der Kontrabass am stärksten
gekoppelt (ν > 1 auf E und A) — das folgt nur aus der Übertragung, nicht aus einer Messung [eigene Einschätzung].

### 4c Viola C3 — A0 nahe G3 oder Z₀? (`r3_viola_c3.txt`)

Kern-Kräfte aus `Stimmung.inc` Note 48: pp 0,415 N (v_B 0,08), mf 0,538 N (0,179), ff 0,698 N (0,4); β 0,0766 [eigene Rechnung]:

| Stärke | Kern | Steg starr | Z₀ = 0,619 (G1-Rand) | A0 auf 224 Hz |
|---|---|---|---|---|
| pp | 2,0 Gleitphasen, H2/H1 +10,8 dB | 2,0 · −5,7 dB | 2,0 · +17,1 dB | 1,3 · −6,8 dB |
| mf | 2,0 · **+19,4 dB** | 2,0 · +22,7 dB | 3,0 · +12,4 dB | 2,0 · +20,5 dB |
| ff | 4,0 · +4,3 dB | 4,0 · +9,6 dB | 3,0 · −1,7 dB | 3,0 · +3,8 dB |

Kraftreihe bei mf: Helmholtz (1 Gleitphase, Haften 0,906–0,917) erst ab **1,28 N**; 0,45–0,90 N zwei Gleitphasen; 1,08 N
Übergang. Re Y der Viola-Moden am Grundton 130,8 Hz und am 2. Teilton 261,6 Hz ist klein (A0 Q 50 liegt 8,4 Halbtöne über
C3); G3 (196 Hz) liegt 1,2 Halbtöne unter A0 [eigene Rechnung].

**Antwort:** Weder A0 noch Z₀ — **die Kraft des Kerns liegt unter der Helmholtz-Untergrenze des Modells**; die Saite
gleitet zweimal je Periode, bei mf so symmetrisch, dass H2 den Grundton um 19 dB überragt (die Oktave, +1198 Cent im
Kern-Test). Bei pp ist H2 +11 dB — dass der Kern dort „schwingt nicht“ meldet, ist vermutlich sein Tonhöhenmesser (am
Kern prüfen). Der Pegel springt beim Übergang zu Helmholtz um **+6 dB** (Effektivwert der Stegkraft) und **+27 dB** im
Grundton (0,54 → 1,28 N; `r9_pegel.txt`). Auch Viola G3 (mf, 0,199 N) gleitet dreimal je Periode, besteht den
±10-Cent-Test aber.

---

## 5. Frage 4 — Saitenverluste, Lagrange-Waveguide 96 gegen 48 kHz

### 5a Schleife der Saite als lineares System (`r5_lagrange.txt`) [eigene Rechnung]

Die Schleife im Kern liest `zumSattel` und `zumSteg` im selben Takt, in dem sie geschrieben wurden (je ein Takt weniger),
und zieht die Phasenlaufzeit des Verlusts einmal von dN ab, liest dN aber zweimal [Code, `Bogen.cpp` Z. 190, 230–239].
Folge ohne Nachstimmen: Grundton zu hoch um

| Note | 96 kHz | 48 kHz | `laengeJeNote` in `Stimmung.inc` |
|---|---|---|---|
| Kontrabass E1 | +11,7 Cent | +12,8 | 1,0082 (= +14 Cent) |
| Cello C2 / D3 | +12,4 / +14,6 | +14,2 / +18,9 | 1,0082 / 1,009 |
| Violine G3 / E5 | +17,2 / +31,3 | +23,0 / +53,3 | 1,0104 / 1,018 |
| Violine C7 | +81,0 | +160,9 | 1,046 (= +78 Cent) |

Die Feinstimmung von `stimme` gleicht also vor allem diesen **Schleifenfehler** aus, nicht Physik. Mit Korrektur
(Gesamtlaufzeit = f_s/f₀) bleiben Teiltonabweichungen gegen k·f₁ (Cent) und Abklingen (τ_ist/τ_soll, Soll e^(−πk/Q) je
Periode):

| Note | Rate | k = 2 | k = 5 | k = 10 | k = 15 | k = 20 |
|---|---|---|---|---|---|---|
| Cello D3 | 96 kHz | +0,02 c · 1,48 | +0,12 c · 1,34 | +0,47 c · 0,85 | +0,97 c · 0,64 | +1,55 c · 0,53 |
| Cello D3 | 48 kHz | +0,02 · 1,48 | +0,12 · 1,34 | +0,48 · 0,85 | +0,99 · 0,64 | +1,58 · 0,53 |
| Violine E5 | 96 kHz | +0,02 · 1,48 | +0,19 · 1,32 | +0,71 · 0,84 | +1,41 · 0,63 | +2,17 · 0,52 |
| Violine E5 | 48 kHz | +0,03 · 1,46 | +0,24 · 1,20 | +0,81 · 0,60 | +1,33 · 0,32 | +1,34 · 0,19 |
| Cello A5 | 96 kHz | +0,02 · 1,48 | +0,15 · 1,31 | +0,59 · 0,80 | +1,22 · 0,56 | +1,96 · 0,43 |
| Cello A5 | 48 kHz | +0,03 · 1,42 | +0,21 · 0,94 | +0,50 · 0,30 | −0,06 · 0,12 | −3,23 · 0,06 |
| Violine C7 | 96 kHz | +0,05 · 1,38 | +0,37 · 0,79 | +1,62 · 0,22 | +4,18 · 0,08 | +7,97 · 0,04 |
| Violine C7 | 48 kHz | +0,03 · 0,85 | −2,11 · 0,15 | +107 · 0,03 | (über 20 kHz) | |

Die Abklingfehler bei k = 2…5 (+33…48 %) und k ≥ 15 (−36…−47 %) kommen aus dem **Filter erster Ordnung**, das nur an k = 1
und k = 8 angepasst ist (`Verlust::setze`, [Code]) — gleich bei 96 und 48 kHz für tiefe Noten; bei hohen Noten kommt bei
48 kHz die Dämpfung der Lagrange-Interpolation dazu. Messplan M1 verlangt ±20 % je Teilton.

### 5b Physikalischer Verlust gegen konstante Güte (`r6_verluste.txt`)

Cello D3 nach G14 mit GWM17 Tab. 1 (Galluzzo-Prüfstand: T 111 N, EI 3,0·10⁻⁴, η_F 23·10⁻⁵ (gegriffen 69·10⁻⁵),
η_B 12,5·10⁻², η_A 0,11 s⁻¹) [wörtlich][Bild] — **Annahme:** Galluzzos Verweis „[7]“ benutzt dieselbe Form wie W12 G14
(gleiche Namen, [7] nicht gelesen) — plus Steg nach G17 mit den Cello-Moden des Kerns [eigene Rechnung]:

| k | f Hz | Q Valette offen | Q gegriffen | Q Steg | Q gesamt (offen) | τ gesamt s | Kern τ Soll (Q 500) | Kern τ tatsächlich |
|---|---|---|---|---|---|---|---|---|
| 1 | 147 | 2807 | 1225 | 1078 | 779 | 1,69 | 1,08 | 1,08 |
| 2 | 294 | 3149 | 1286 | 5675 | 2025 | 2,20 | 0,54 | 0,80 |
| 5 | 734 | 2335 | 1127 | 1225 | 803 | 0,35 | 0,22 | 0,29 |
| 10 | 1468 | 1067 | 717 | 3310 | 807 | 0,175 | 0,108 | 0,092 |
| 20 | 2937 | 337 | 292 | 53178 | 334 | 0,036 | 0,054 | 0,029 |

Der Prüfstand hat starre Enden; am Instrument kommen Finger/Sattel und Korpus dazu (SGA08 Tab. VI: Violine D Q₁ 480
Monochord, 410 Violine, 281 gegriffen [wörtlich][Bild]). Die Valette-Form gibt eine Güte, die zur Mitte steigt und für
hohe Teiltöne durch η_B fällt — der Kern nimmt Q konstant.

**Steifigkeit (nicht gebaut):** B = EIπ²/(TL²) = 5,6·10⁻⁵ für Cello D3 → Teilton k um 866·B·(k²−1) Cent zu hoch: k = 5
+1,2 · k = 10 +4,8 · k = 20 +19 Cent [eigene Rechnung, G14]. Das übersteigt ab k ≈ 7 die numerische Dispersion der Schleife.

### 5c Mit Reibung: 48 / 96 / 192 kHz (`r8_abtastung.txt`)

| Fall | Rate | Gleitphasen | Tonhöhe gg. 192 kHz | Teiltöne 1–10 gg. 192 kHz |
|---|---|---|---|---|
| Cello D3, 1,6 N (Helmholtz) | 96 | 1,00 | +1,0 Cent | −1,6 … +0,5 dB |
| dto. | 48 | 1,00 | +6,0 | −0,7 … +1,2 dB |
| Cello D3, 0,8 N (Doppelgleiten) | 96 | 2,00 | +2,4 | **−12,5 … +6,0 dB** |
| dto. | 48 | 2,00 | +6,7 | −4,8 … +5,6 dB |
| Violine E5, 0,8 N | 96 / 48 | 1,00 / 1,00 | +7,0 / +30,1 | −1,4 … +1,0 / −1,0 … +2,2 dB |
| Violine E5, 0,4 N | 96 | **2,00, f = 335,5 Hz (Unteroktave)** | −1189 | — |
| dto. | 48 / 192 | 1,00 / 1,00 | +29,5 / 0 | −0,4 … +1,7 dB (48 gg. 192) |
| Violine A6, 0,4 / 0,8 N | alle | 1,1–4,5 (kein stabiler Zustand) | bis +75 | bis ±22 dB |

Die Bogen-Steg-Strecke der Violine ist bei 48 kHz **2,78 Takte** lang (`Ring::lies` klemmt auf ≥ 2) — das ist der im Code
genannte Grund für die doppelte Abtastung.

---

## 6. Frage 5 — Rechenaufwand je Stimme (gezählt am Code, 48 kHz Ausgabe, intern 96 kHz)

Je interner Takt, Arco, eine Note [eigene Rechnung, Zählung an `Bogen.cpp` Z. 172–241, `Reibung.cpp`, `Rohr.cpp`]:

| Teil | Multiplikationen | transzendente Aufrufe |
|---|---|---|
| Steuerung (Längengleiten: log, log, exp; Vibrato: sin, exp2; Strecken, Bogenverlauf) | ≈ 18 | 5 |
| `kraftZiel` (vier `wertAn` auf Kurven, vier `pow`, `sqrt`) — **je Takt neu**, obwohl je Note fest | ≈ 10 | ≈ 13 (bei logarithmischer Interpolation je `wertAn` vermutlich 2 mehr) |
| 4 × `Ring::lies` (Koeffizienten neu je Aufruf: 12 Mult., Summe 4 Mult.) | 64 | 4 × `floor` |
| Reibung: Haften 3 Mult.; Gleiten Newton ≤ 6 Schritte × (2 exp + 7 Mult.); Gleitbeginn Raster + 30 Halbierungen ≈ 92 exp | ≈ 3 + β·40 | ≈ β·14 + 92·(Gleitbeginne/Takt) ≈ 1–2 |
| Verlust, Steg-Lösung, Ausgang | ≈ 13 | — |
| Korpus: je Mode komplex 6 Mult. (Violine 5, Cello 3, Kontrabass 2 Moden) | 12–30 | — |
| **Summe je interner Takt** | **≈ 120–140** | **≈ 19** |

Je Ausgabetakt (zwei interne): **≈ 250 Multiplikationen, ≈ 38 transzendente Aufrufe**, dazu eine Mittelung. Bei 48 kHz:
≈ 12 Mio. Multiplikationen und ≈ 1,8 Mio. transzendente Aufrufe je Sekunde und Stimme. Mit 20–40 Takten je
transzendentem Aufruf ≈ 50–90 Mio. Prozessortakte/s, ≈ 1,7–3 % eines 3-GHz-Kerns [eigene Einschätzung]; gemessen im IC
„1,9 %“ für Cello C2 ff (`ic/modell.md` §4, nur Doku). Einfach bei 48 kHz: etwa die Hälfte. `kraftZiel` je Note statt je
Takt spart ≈ 13 der 19 transzendenten Aufrufe je Takt.

---

## 7. Parametertabelle je Instrument (Vorlage gegen bs01)

| Größe | Violine | Viola | Cello | Kontrabass | Herkunft / Marke |
|---|---|---|---|---|---|
| Mensur | 327 mm | 375 mm (Katalog Dominant/Larsen: **370 mm**) | 690 mm | 1060 mm (Katalog: 104–106 cm) | `Vorgaben.cpp` [Code]; bs01 1a |
| Z₀ G·D·A·E bzw. C·G·D·A / E·A·D·G | 0,337 · 0,25 · 0,188 · 0,18 | 0,49 · 0,32 · 0,22 · 0,18 | 1,48 · 0,91 · 0,55 · 0,58 | 3,71 · 2,69 · 1,95 · 1,44 | [Code]; G1-Bänder in bs01 1b |
| Q Saite | 410 | 410 (übertragen) | 500 | 500 (übertragen) | [Code]; SGA08 Tab. VI: Violine D 410/480/281 |
| R = 2Z₀Q/π (tiefste…höchste Saite) | 88 … 47 | 128 … 47 | 472 … 175 | 1180 … 458 kg/s | [eigene Rechnung] |
| β (Abstand / Mensur) | 0,0765 (25 mm) | 0,0773 (29 mm) | 0,0797 (55 mm) | 0,0802 (85 mm) | [Code]; Askenfelt 1988: Violine 10–50 mm je Stärke (bs01) |
| v_B pp…ff | 0,08 … 0,4 | dto. | dto. | dto. | [Code]; Askenfelt 1988: 0,2–0,4 m/s üblich (bs01) |
| Kraft (Spielbereich) | 0,5 → 2 N (p → f) | nicht gefunden | 0,4–3,2 N (Prüfstand) | nicht gefunden | bs01 / GWM17 S. 8 |
| Helmholtz-Untergrenze im Nachbild (leere Saiten) | pp 0,07–0,32 N, ff 0,64–1,52 N | C3 mf 1,28 N | D3 mf 1,0–1,5 N, C2 mf 4 N | E1 mf > 8 N | [eigene Rechnung, R3/R1/R4/R4b] |
| Moden | §4a | §4a | §4a | §4a | |

---

## 8. Annahmen, die bleiben

1. Das Nachbild ist **Python, nicht der C++-Kern**: Rechenkern Zeile für Zeile übertragen; die Fenstergrenzen weichen vom
   gespeicherten `Stimmung.inc` ab (Cello D3 pp: Nachbild 0,040–1,28 N, Kern 0,057–0,761 N; ff 0,226–4,31 gegen
   0,761–1,522 N; `r2b_nachbild_pruefen.txt`), weil der Kern die Tonhöhe mit `messung::tonhoehe` an der 48-kHz-Ausgabe misst
   und ich mit Autokorrelation der Stegkraft. Die Befunde zu Gleitphasen hängen davon nicht ab.
2. „Helmholtz“ = genau eine Gleitphase je Periode (0,9–1,1 im Mittel); Rasterweite 2^(1/4) = 19 %.
3. Galluzzos η-Werte gehören zum Valette-Modell G14 (Name gleich, Quelle [7] nicht gelesen).
4. G16–G18 (Modalmasse, Stegverlust, Kopplung) sind eigene Herleitungen ohne Gegenprobe an einer Quelle.
5. Die Grenzlinien aus GWM17 Abb. 3a sind „guide to the eye“ der Autoren, abgelesen ±10 %.
6. „×7,8“ überträgt das Verhältnis gemessen/Schelleng der Violine D auf alle Saiten — keine Messung.

## 9. Optionen für LumiViz (gegen alle Zielgrößen; keine Empfehlung nach Aufwand)

**A — Kriterium für das Fenster in `stimme`.** (a) heute: Haften > 50 %, ±50 Cent; (b) Helmholtz: eine Gleitphase je
Periode (und Haftanteil ≈ 1 − β).
- Lautheit: (a) wählt Kräfte im Doppelgleiten; Übergang zu Helmholtz +6 dB Effektivwert, +10…+27 dB Grundton (R9) →
  Sprünge zwischen Nachbartasten, je nachdem, in welchem Zustand die Note landet. (b) Pegel nach G19 ∝ v_B/β, stetig.
- Tonhöhe ±10 Cent: (a) Oktavfehler (Viola C3) und Unteroktave (R8); (b) im Helmholtz-Zustand −0,8 … −3,6 Cent Abflachung.
- Einschwingen/Abklingen: ohne Unterschied gerechnet. Spektrum je Stärke: (a) H2/H1 −7…+23 dB je nach Zustand (Viola C3, R3).
- Rechenzeit: gleich je Ton; `stimme` gleich teuer. 48 kHz: siehe D.
- Kipppunkt: (b) liefert für Cello C/G und Kontrabass mit Reibkurve G1 Kräfte von 2–8 N und mehr — über dem Spielbereich.
  Das betrifft das Reibmodell (B), nicht das Kriterium.

**B — Reibmodell.** (a) G1 (heute); (b) G2; (c) thermisch-plastisch (G12/G13).
- M2 (Schelleng-Fenster ±20 %): (a) F_min ×1,5–2,3, F_max ×0,2–0,66 (§3b); (b) im Nachbild bei β ≥ 0,08 kein Helmholtz;
  (c) laut GWM17 Abb. 3d am nächsten an der Messung — **im Kern nicht nachgerechnet**, Stoffwerte fehlen (§2c, Punkt 6).
- Einschwingen: (c) „more benign … faster and more reliably“ (GWM17 S. 6) [wörtlich]; (a)/(b) nicht gerechnet.
- Rechenzeit: (c) ein Zustand Θ und eine Faltung g(t) je Takt — Aufwand nicht bezifferbar ohne g.

**C — Saitenverlust.** (a) Q konstant, Filter 1. Ordnung (heute); (b) Valette G14 + Steg G17 je Teilton (z. B. als
Filter höherer Ordnung). Abklingen: (a) +48 % (k = 2) … −47 % (k = 20) gegen das eigene Soll; (b) trifft sein Soll per
Konstruktion, die Werte sind aber vom Prüfstand (Cello D3) und für die übrigen Saiten nicht belegt. Tonhöhe: ohne Einfluss.

**D — Abtastrate.** (a) 96 kHz intern (heute); (b) 48 kHz; (c) 192 kHz. Tonhöhe (vor Nachstimmen): (a) +1…+7, (b) +6…+30
Cent gegen (c); Teiltöne im Helmholtz-Zustand (a) ±1,6 dB, (b) ±2,2 dB; Lage der Zustandsgrenzen hängt an der Rate
(Violine E5 0,4 N); Violinen-Strecke Bogen–Steg bei 48 kHz 2,78 Takte (Grenze 2); Rechenzeit (b) ½, (c) 2× von (a).

**E — Steifigkeit.** Inharmonizität Cello D3 +4,8 Cent (k = 10), +19 Cent (k = 20) fehlt heute (5b).

## 10. Was die LumiViz-Sitzung prüfen muss

1. **Am C++-Kern** die Gleitphasen je Periode zählen (Cello D3 mf, Viola C3 pp/mf/ff): bestätigt sich das Doppelgleiten?
2. Ob der Kern-Tonhöhenmesser bei Viola C3 pp wegen H2 > H1 „schwingt nicht“ meldet.
3. Die abgelesenen Grenzlinien aus GWM17 Abb. 3a am Bild `seiten/Galluzzo2017_S7_Fig3a_300dpi-07.png`.
4. Den Schleifenfehler (dN zweimal gelesen, Verlust-Laufzeit einmal abgezogen; zwei Lesungen im Schreibtakt) im Code.
5. Ob der Spielbereich der tiefen Instrumente (Kraft) belegt werden kann — gefunden nur Violine und Cello-Prüfstand.

## 11. Nicht gefunden

- Thermische Stoffwerte (Woodhouse 2003 Tab. 1) — nicht erneut gesucht; G03 nennt sie nicht (Suche „specific heat“,
  „W/m“, „J/kg“, „kg/m3“, „diffusivity“ in G03: nur die Formel).
- Zahlenbedingung des Wolfs (Schelleng 1963, Firth 1973): Firth-PDF bei IOA 404, TU-Darmstadt-Arbeit hinter Bot-Prüfung;
  W14 nur qualitativ (Suche „effective mass“, „criterion“, „strong coupling“).
- β und v_B des Lampis-Datensatzes (Zenodo-Seite nennt sie nicht [Werkzeug]; Aufsatz JASA EL 10.1121/10.0034330 nicht gesucht).
- Güte und Stärke der Korpusmoden Viola/Kontrabass, Admittanz in zweiter Richtung — wie bs01.

## 12. Liste der Abweichungen (Regel 9)

- Nachbild ohne Vibrato, Bogenwechsel, Spielweisen, Ensemble; Ansatz 50 ms wie im Kern, Ton 0,45–1,4 s.
- Tonhöhe mit Autokorrelation der Stegkraft (96 kHz bzw. gemittelt auf 48 kHz in R8), nicht mit `messung::tonhoehe`.
- `reibung`: wo `exp` in C++ überläuft (Newton mit x < −7), bricht das Nachbild den Newton ab wie der Kern über
  `gs = −inf`.
- R5 rechnet die Schleife ohne Bogen (lineares System, Steg starr); R6 nur Cello D3.

## Ladeliste (nichts davon geladen)

| Vorschlag | URL / Fundort | Größe | Vermerk | wozu |
|---|---|---|---|---|
| `Woodhouse_2003_ThermalFrictionModel_ActaAcustica.pdf` | Acta Acustica united with Acustica 89 (2003) 355–368 (nicht frei gefunden, bs01) | ? | Verlag | Stoffwerte Tab. 1 für das thermische Modell |
| `Firth_Buchanan_1973_WolfInTheCello_JASA.pdf` | doi 10.1121/1.1913343 | ? | ASA | Wolfbedingung mit Zahlen |
| `Lampis_2024_StringTypeAttack_JASAEL.pdf` | doi 10.1121/10.0034330 | ? | Lizenz nicht gesehen | β, v_B, Saiten des Datensatzes (M2b) |
| `Mansour_2016_Diss_McGill.pdf` | escholarship.mcgill.ca/downloads/q811kn41m | ? | nicht geprüft | Definition η_F, η_B, η_A (GWM17 Ref. [7]) |
