> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-11-17_ls11_luftstrahl_grundlagen` (gestellt in LumiViz S202),
> Lauf vom 2026-11-17 (claude-opus-5-5).  
> **Unverändert abgelegt in S327** — nur dieser Kopf ist dazugekommen.  
> **Skripte, Seitenbilder, Abruflisten** liegen in der Werkbank unter `ergebnisse/2026-11-17_ls11_luftstrahl_grundlagen/`; die PDFs unter
> `…\cmake\quellen\luftstrahl-rohr\`, einige unter anderem Namen (`HERKUNFT.md` dort).  
> **Auswertung:** [Quellen und Lücken der Klasse 9](../2026-12-31_S327_quellen_und_luecken.md).
>  
> **Gegengelesen in S327 (am Seitenbild, wo nichts anderes steht):**
>
> - **Gestimmt haben:** Terrien u. a. 2014b Gl. (3) bis (11), Auvray u. a. 2015 Abb. 7 und 10 (Sprung hinauf bei rund 16,5, zurück bei
>   rund 12), Fletcher 1975 S. 233 bis 237, Wolfe & Smith 2003 Table II.
> - **Vorzeichen geklärt (dort offener Punkt 2):** in Terrien 2014b Gl. (7) ist die obere Grenze des Integrals y₀ − η. Die Ableitung bringt
>   ein zweites Minus, Gl. (9) ist mit Gl. (6) verträglich. Die Vorlage rechnet richtig.
> - **Druck je Note:** S3 mit festem θ gibt P ∝ f². Gemessen steigt der Druck nur etwa mit f: Blanc Fig. 8 f^0,9 bis f^1,0, Fletcher
>   ebenso. θ fällt an der Sopranblockflöte von 10,7 (C5) auf 7,9 (C6) und 6,8 (F6). Die Fenster von Option O2 liegen damit an C6 beim
>   Doppelten bis Vierfachen des gemessenen Drucks (1594 bis 3189 gegen 811 Pa).
> - **Vibrato zu klein angesetzt:** Fletcher nennt auf S. 237 eine **Amplitude** von rund 10 % des Blasdrucks, also ±10 %. Gerechnet ist
>   mit ±5 %; die Faktoren „10- bis 20-mal zu klein“ sind darum rund doppelt so groß wie bei gleicher Anregung.
> - **Abtastrate der Quellen:** Auvray u. a. rechnen mit 0,1 GHz und nennen das Verfahren empfindlich dafür (Table 1). Für den Kern zu
>   beachten.
> - **Nicht nachgerechnet:** der Nachbau der Vorlage und alle Fenster. Die Abweichung an D6 und Dis6 (dort Punkt 1) bleibt offen.

---

# Bericht: Luftstrahl-Rohr — Berechnungsgrundlage für Strahl, Druckfenster und Tonlöcher (ls11)

> **Auftrag:** `auftraege/2026-11-17_ls11_luftstrahl_grundlagen.md` (Reihe `luftstrahl-rohr`, Voraussetzung ls01).
> **Datum:** 2026-11-17. **Modell:** claude-opus-5-5 (Claude Agent SDK). **Ablage:** `ergebnisse/2026-11-17_ls11_luftstrahl_grundlagen/`.
> **Reichweite:** 4 Websuchen; 4 PDFs roh mit Python gelesen (`hole.py`, alle arXiv, alle erhalten), 3 HTML-Seiten
> mit curl (UNSW; eine davon 404), 1 Kopfabfrage (Größe einer UNSW-Messdatei, nichts geladen); kein WebFetch. Dazu
> die ls01-Ablage (Blanc 2010, Auvray 2015, Fletcher 1975, Wolfe & Smith 2003, VAO-Tabellen) und der Vorlagen-Code
> im LumiViz-Repo (nur gelesen). Alles Gespeicherte in `abrufe/INDEX.md`.
> **Nicht erreicht / nicht geladen:** die gemessenen Querflöten-Impedanzen der UNSW (`Cfoot.xlsx` u. a., Messdaten —
> nach `reihen/luftstrahl-rohr/REGELN.md` nicht laden, → Ladeliste); de la Cuadra 2005 (Diss., kein freies PDF gefunden);
> Auvray, Fabre & Lagrée 2012 (nur HAL; HAL war in ls01 für Skripte gesperrt, nicht erneut versucht); Verge 1994/1997
> (HAL, wie ls01); Fletcher & Douglas 1980 (weder lokal noch frei gefunden — die Vorlage nennt es „nachgelesen“).
> **Rechnungen:** Nachbau des Vorlagenmodells in Python (`ic_modell.py`), dazu die Skripte unten; jede Ausgabe liegt
> als `ausgabe_*.txt` daneben.

## Vorweg — die fünf Ergebnisse in je einem Satz

1. **Der Nachbau trifft die Vorlage** (Stimmung.inc) auf die Stelle genau — Fenster von A5, C6 (Register 2:
   2854–4036 Pa), G6 (106–178 Pa) und „kein Fenster“ für D6/E6 kommen gleich heraus; alle Rechnungen unten gelten also
   für den Vorlagen-Code, nicht für eine eigene Variante [eigene Rechnung].
2. **Strahl-Tiefpass:** Ohne ihn hat die Vorlage auf hohen Moden (2,4–4,3 kHz) eine **größere** lineare
   Schleifenverstärkung als auf dem Grundton; eine Quelle für einen Tiefpass des Strahls wurde **nicht** gefunden — die
   belegte Strahltheorie (Auvray u. a. 2015, Abb. 7) verstärkt hohe Frequenzen sogar **mehr**. Die Literaturmodelle
   kommen ohne Tiefpass aus, weil sie den Resonator auf **3–5 Moden** beschränken; mit 3 Moden und ohne Tiefpass spielt
   der Nachbau das erste Register genau im von Blanc u. a. 2010 gemessenen Bereich **7 < θ < 17**.
3. **Druckfenster je Note:** P = ρ/2·(θ·f·W)², erstes Register bei θ ≈ 7…17 (Blanc, [wörtlich]); die Vorlage legt ihr
   Fenster wegen des Tiefpasses bei **θ* = 15,7** (eigene Herleitung), also an den oberen Rand. C6/Cis6 überblasen, weil
   ihr Fenster erster Ordnung **über der festen Suchgrenze 2·pMax = 1200 Pa** liegt (gerechnet: 1200…4036 Pa); D6–E6
   haben unter 1200 Pa nur äolische Inseln (θ ≈ 2,4), und F6–C7 spielen **auf** solchen Inseln (106–300 Pa).
4. **Ausgleich des Spielers:** Fletcher 1975 belegt wörtlich, dass Flötenvibrato vor allem eine **Amplitudenmodulation
   der oberen Teiltöne** mit einer Frequenzmodulation **unter 1 %** ist (bei 10 % Druckschwankung) — die ±1,5…2,3 Cent
   des Modells sind also richtig, falsch ist die Abbildung „Vibrato-Cent → Druck“ der Vorlage. Lautstärke machen
   Flötisten über den Lippenquerschnitt, die Tonhöhe halten sie über die Abdeckung des Mundlochs.
5. **Orgelpfeifen:** Die gemessenen Pfeifen (VAO) liegen bei 785 Pa bei θ ≈ 9–12 (Median), die Vorlage bei 14,8; und
   **13 der 61 Pfeifen der Vorlage** (Taste 44 und 85–96) sind auf ein äolisches Regime (θ = 2,4) gestimmt.

---

## 1. Strahlmodell

### 1.1 Gleichungen mit Quelle

| Nr. | Gleichung | Quelle (Seite) | Marke |
|---|---|---|---|
| G1 | η(t) = (h/U_j)·e^(α_i W)·v_ac(t − τ), τ = W/c_v, c_v ≈ 0,4·U_j | Terrien u. a. 2014a, S. 4–5, Gl. (1) | [wörtlich] (Bild) |
| G2 | Δp_src = (ρ δ_d b U_j / W)·d/dt[tanh((η − y0)/b)] (aus G2′ mit Q_in = H·b·U_j·tanh(…); H kürzt sich) | ebd. Gl. (1) | [wörtlich] (Bild) |
| G2′ | Δp = −(ρ δ_d/(W H))·dQ_in/dt, Q_in = H ∫ U(y) dy, U(y) = U_j sech²(y/b), b = 2h/5 | Terrien u. a. 2014b (Flautas), S. 3, Gl. (6)–(9) | [wörtlich] (Bild) |
| G3 | δ_d ≈ (4/π)·√(2hW) („proposed by Verge [15]“) | ebd. S. 3 | [wörtlich] (Bild) |
| G4 | Δp_los = −(ρ/2)·(v_ac/α_vc)²·sgn(v_ac), α_vc ≈ 0,6 | Terrien 2014a Gl. (1); 2014b Gl. (10) | [wörtlich] (Bild) |
| G5 | Y(ω) = Σ a_m jω/(ω_m² − ω² + jω ω_m/Q_m) — **nur die ersten fünf Moden** (Flautas) bzw. **drei** (Auvray) | Terrien 2014b S. 3–4 und Table 1; Auvray u. a. 2015 S. 9 Gl. (8), S. 14 | [wörtlich] (Bild) |
| G6 | α_i ≈ 0,4/h „seems reasonable regarding the range of the Strouhal number“; 0,3 U_j ≤ c_p ≤ 0,5 U_j | Terrien 2014b S. 3, Gl. (3), (5) | [wörtlich] (Bild) |
| G7 | −α_i b und c_p/⟨u⟩ über ω_r = ωb/⟨u⟩ (Rayleigh, Bickley-Profil): −α_i^(a) b steigt von 0 auf **0,275 bei ω_r ≈ 0,25–0,3** und fällt bis ω_r = 0,8 auf ≈ 0,135; c_p^(a)/⟨u⟩ ≈ 0,37 (ω_r 0,05) … 0,55 (0,8) | Auvray u. a. 2015, S. 10, Abb. 7 links | [wörtlich] (Bild; Werte abgelesen, ±0,01, `seiten_Auvray2015_Fig7-10.png`) |
| G8 | „The Jet-Drive model is known to predict numerous unrealistic aeolian regimes“; „For clarity purpose, aeolian regimes have been discarded.“ | Auvray u. a. 2015, S. 14 (Text und Abb. 10) | [wörtlich] (Bild) |
| G9 | „Three modes to describe the admittance may not be enough to describe the filter behaviour of the resonator.“ | ebd. S. 14, Abschnitt 5.3 | [wörtlich] (Bild) |
| G10 | Zeitbereich der Literatur: Runge-Kutta 3. Ordnung bei f_s = 23 × 44 100 Hz | Terrien 2014a S. 6 | [wörtlich] (Bild) |

Werte der Literatur: Auvray 2015 Table 1 (W = 4 mm, H = 12 mm, h = 1 mm, b = 2h/5, y0 = 0,1 mm, α_vc = 0,6; aus ls01
[wörtlich]); Terrien 2014b Table 2 (α_i = 0,4/h = 400, b = 0,0004, y0 = 0,0002, h = 0,001, W = 0,01, c_p = 0,4 U_j,
α_vc = 0,6) [wörtlich] (Bild, S. 4). **Kein Literaturmodell hat einen Tiefpass auf η.** Die Vorlage entspricht G1–G4
bis auf drei Abweichungen: Tiefpass auf η (0,1·U_j/W, offen), 10 Moden statt 3–5, 48 kHz mit Ringpuffer statt RK3 bei
1 MHz; α_i = 350 1/m fest (= 0,35/h).

### 1.2 Lineare Schleife (eigene Herleitung aus Luftstrahl.cpp)

Mit y0 = 0 und tanh′(0) = 1 ist dQ/dη = H·U_j; U_j kürzt sich heraus. Die Schleife v → η → Q → Δp → u = Y·Δp → v = u/S_m:

  **S1:** L(jω) = Y(jω) · K · jω · e^(−jωτ) · T_j(jω),  K = ρ δ_d H h e^(α_i W) / S_m²,  T_j = 1/(1 + jω/ω_j), ω_j = 2π·0,1·U_j/W

(für y0 ≠ 0 kommt der Faktor 1/cosh²(y0/b) dazu). Blockflöte der Vorlage: K ≈ 92 (SI) [eigene Rechnung]. An der Spitze
einer Mode ist Y reell; L = 1 verlangt die Phase π/2 − ωτ − arg(1 + jω/ω_j) = −2πm. Mit θ = U_j/(fW) (Blanc 2010),
κ = τf = 1/(0,4 θ) und f/f_j = 10/θ:

  **S2:** 2,5/θ = 1/4 + m − atan(10/θ)/(2π)

| Ordnung m der Strahlwelle | θ* Vorlage (mit Tiefpass) | κ | θ* ohne Tiefpass | Bedeutung |
|---|---|---|---|---|
| 0 | **15,67** | 0,160 | 10,0 | normales Regime |
| 1 | **2,41** | 1,038 | 2,0 | äolisch (zweite Strahlmode) |
| 2 | 1,24 | 2,020 | 1,11 | äolisch |

[eigene Rechnung, `linear_schleife.py` → `ausgabe_linear.txt`]. Probe am Vorlagenergebnis: C5 spielt in der
Fenstermitte 600 Pa bei θ = 15,1; G6 (106–178 Pa) bei θ = 2,1–2,7 — beides wie S2 vorhersagt.

### 1.3 Warum die Vorlage ohne Tiefpass auf Moden um 3 kHz schwingt — Rechnung

|L| an der Phasen-Nullstelle je Mode, Blockflöte C5 (Rohr 0,3197 m; Moden 523, 1049, 1575, 2101, 2628, 3155, 3682,
4209, 4737, 5264 Hz), „–“ = keine Nullstelle im Band ±3/Q [eigene Rechnung, `ausgabe_linear.txt`]:

| Druck (θ₁) | A: Vorlage mit Tiefpass | B: ohne Tiefpass | C: ohne Tiefpass, α_i(St), c_p(St) nach Auvray Abb. 7 |
|---|---|---|---|
| 300 Pa (10,7) | **4,9** – – 2,3 1,3 – – 1,0 0,7 – | 8,3 2,6 – – **9,7** 5,1 – – 8,5 3,9 | 12,3 4,6 – – **32,6** 30,9 – … |
| 600 Pa (15,1) | **6,9** 1,3 – – 1,0 2,4 1,2 – – – | 7,1 8,9 – – – 2,2 **9,2** 7,3 – – | 7,8 15,7 – – – – 31,2 **33,8** 12,9 – |
| 1200 Pa (21,3) | **6,9** 6,0 – – – – 1,0 2,3 2,0 – | 5,5 **10,2** 8,6 2,2 – … 6,1 9,7 | 4,5 15,1 15,6 – … 19,3 **36,4** |

Im Zeitbereich (Nachbau, 0,6 s wie `stimme`): **ohne Tiefpass spielt C5–B5 bei keinem Druck von 75 Pa bis 6,8 kPa den
Grundton**, sondern Mode 4–8 (2,4–4,3 kHz); mit Tiefpass spielt C5 von 300 bis 1427 Pa auf der Mode 1 (−32…+35 Cent)
[eigene Rechnung, `ausgabe_blockfloete_ohne_tp.txt`, `…_vorlage.txt`]. Ursache: die Verstärkung wächst mit jω
(Quelle G2 ist eine Ableitung), die Admittanzspitzen eines offenen Zylinders fallen langsamer als 1/f (Spitzen
2,76·10⁻⁵ → 5,58·10⁻⁶ von Mode 1 zu 6, Faktor 5 bei Faktor 6 in f), und für jede Laufzeit trifft eine hohe Mode die
Phasenbedingung S2 mit m = 1 (κ_n ≈ 1,04 … 1,25). Das sind die äolischen Regime, die Auvray 2015 als bekannt nennt (G8).

### 1.4 Der Tiefpass „mit Quelle statt 0,1·U_j/W“ — Ergebnis

- **Nicht gefunden.** Gesucht in: Terrien 2013 (Toy model), Terrien 2014a/b, de la Cuadra u. a. 2008, Auvray 2015,
  Blanc 2010 (Suchbegriffe „low-pass“, „lowpass“, „Strouhal“, „amplification“, „Bickley“, „neutral“ mit
  `pdf_suche.py`). Kein Literaturmodell filtert η.
- **Die belegte Frequenzabhängigkeit des Strahls (G7)** ist kein Tiefpass im Bereich der Blockflöte: bei h = 1 mm,
  U_j = 30 m/s liegt der Grundton C5 bei ω_r = ωb/U_j ≈ 0,04, 3 kHz bei ≈ 0,25 — genau am Maximum der Anfachung.
  Variante C (Tabelle oben) macht die hohen Moden **4- bis 5-mal stärker** als den Grundton [eigene Rechnung]. Der
  Abfall von −α_i b jenseits ω_r ≈ 0,3 ist zu flach (0,275 → 0,135 bis 0,8), um das umzukehren.
- **Was die Literatur stattdessen tut:** 3 Moden (Auvray 2015) bzw. 5 Moden (Terrien 2014b), selbst als Grenze des
  Modells benannt (G9). Im Nachbau, ohne Tiefpass [eigene Rechnung, `ausgabe_blockfloete_ohne_tp_3moden.txt`,
  `…_5moden.txt`]:

| Note | 3 Moden: Mode-1-Fenster (Cent) | θ am Fenster | darüber | 5 Moden |
|---|---|---|---|---|
| C5 | 178–600 Pa (−15…+34) | 8,2–15,1 | Mode 2 ab 714 Pa (θ 16,5) | Mode 1 nur bei 2400 Pa |
| F5 | 357–1200 Pa (−12…+50) | 8,7–16,0 | Mode 2 ab 1427 Pa (θ 17,4) | nie Mode 1 |
| A5 | 600–2018 Pa (−10…+66) | 9,0–16,4 | Mode 2 ab 2400 Pa (θ 17,9) | nie Mode 1 |
| C6 | 1009–2854 Pa (+2…+77) | 9,8–16,4 | Mode 2 ab 3394 Pa (θ 17,9) | nie Mode 1 |
| E6 | 2400–4036 Pa (+37…+86) | 12,0–15,5 | Mode 2 ab 4800 Pa (θ 16,9) | nie Mode 1 |

  Mit 3 Moden liegt das erste Register bei θ ≈ 8–16,5 und das Überblasen bei θ ≈ 16,5–18 — das deckt sich mit Blanc
  „7 < θ < 17“ und mit Auvray Abb. 10 (Sprung 1 → 2 bei ⟨u⟩/(W f₁) ≈ 16, zurück bei ≈ 12; abgelesen). Mit 5 Moden
  reicht es nicht. Die Mode-Zahl ist also ein **Filter ohne physikalische Begründung**, aber derselbe, den die Quellen
  benutzen; der Tiefpass der Vorlage ist ein anderer Filter, der zusätzlich das Regime auf θ* = 15,7 verschiebt.
- **Was physikalisch fehlt, ist offen** [eigene Einschätzung]: die Impedanz des Fensters (Masse und Abstrahlung in
  Reihe zum Rohr; die Vorlage rechnet die Admittanz am Rohreingang ohne Fenster), die Grenze der linearen Strahltheorie
  nach wenigen h („only valid a few characteristic distances h downstream“, Auvray S. 10 [wörtlich]), Turbulenz bei
  Re ≈ 2000. Grob gerechnet hebt allein die Abstrahlung des Fensters (Kolben gleicher Fläche) R bei 3 kHz um ≈ 55 %,
  bei 523 Hz um ≈ 8 % — das senkt die hohen Spitzen um rund ⅓ und reicht nicht, um Faktor 1,3–1,9 (Variante B, 600–1200 Pa) oder
  4–5 (Variante C) umzukehren [eigene Rechnung, nicht im Nachbau geprüft].

## 2. Druckfenster je Note

### 2.1 Gleichung

  **S3:** P(f, θ) = (ρ/2)·(θ·f·W)²  mit θ = U_j/(f·W) (Blanc u. a. 2010, S. 643, Gl. (2), [wörtlich] (Bild))

Belegte Grenzen: „standard values are 7 < θ < 17, while θ may be as low as 3 for artificial blowing on the first
oscillating regime. For high θ values, jet velocity … eventually leads to a jump to the higher regime“; Phasenoptimum
nach Coltman θ_opt ≈ 6 (mit c_p ≈ 0,3 u_j) (ebd. S. 643, [wörtlich] (Bild)). Gemessener Munddruck der Familie
„between 300 Pa and 3000 Pa“, log P etwa linear über der Tonhöhe, Sprung an den höchsten Noten (Übergang zur Turbulenz,
Re = 2200–2700) (ebd. S. 647, [wörtlich] (Bild)). Modellschwellen einer Altblockflöte (Terrien 2014a S. 13):
statische Schwelle 1 → 2 **294 Pa (F4) und 314 Pa (G4)**, gegen 294,3 und 311,5 Pa aus der Kontinuation [wörtlich,
Textebene]; der Spieler erreicht Schwellen „at least 95 % higher and up to 240 %“ (S. 2, [wörtlich, Textebene]).

Fenster je Note nach S3 (Rasterweite: exakt an der Note gerechnet) [eigene Rechnung]:

| Note | f [Hz] | W = 4,0 mm (Vorlage): θ 7…17 [Pa] | Vorlage-Mitte θ* 15,7 [Pa] | W = 4,45 mm (Blanc Sopran): θ 7…17 [Pa] |
|---|---|---|---|---|
| C5 | 523,3 | 129–762 | 648 | 160–943 |
| G5 | 784,0 | 290–1711 | 1454 | 359–2118 |
| C6 | 1046,5 | 517–3049 | 2590 | 640–3773 |
| E6 | 1318,5 | 821–4840 | 4112 | 1016–5990 |
| G6 | 1568,0 | 1160–6844 | 5815 | 1436–8471 |
| C7 | 2093,0 | 2068–12195 | 10362 | 2559–15094 |

### 2.2 Warum C6/Cis6 überblasen und D6–E6 falsch spielen — Rechnung

`stimme` sucht das Fenster für Register 1 auf dem Raster 2^(1/4) von pMin/2 = 75 Pa bis **2·pMax = 1200 Pa** und
verwirft Fenster, die ganz unter pMin = 150 Pa liegen; dann Register 2 bis 2·pMax·4 = 4800 Pa. Nachbau von `stimme`
(`stimme_nachbau.py`, `ausgabe_stimme_vorlage.txt`) [eigene Rechnung]:

| Note | Register-1-Lauf bis 1200 Pa (Druck: Cent) | Ergebnis Nachbau | Stimmung.inc |
|---|---|---|---|
| A5 | Mode 4 bei 600–849 Pa, dann 1009: −32, 1200: −19 | Fenster 1009–1200 Pa | 1009–1200 ✓ |
| C6 | 75: +30, 89: +52 (äolisch, θ 2,0–2,2), dann Moden 2–4; 1200: −51 | kein Fenster → Register 2: **2854–4036 Pa** | Register 2, 2854–4036 ✓ |
| D6 | 75…126 Pa: +1…+69 (äolisch), unter pMin; 1009: −106, 1200: −81 | kein Fenster; Register 2 ebenfalls keins | kein Fenster ✓ |
| E6 | 75…150 Pa: −35…+71 (äolisch), darüber Mode 2/3 oder still | kein Fenster in beiden Registern | kein Fenster ✓ |
| G6 | 89–212 Pa: −10…+83 (äolisch, θ 2,0–2,9) | Fenster 106–178 Pa | 106–178 ✓ |

Das Register-1-Fenster im normalen Regime liegt für C6 bei **1200–4036 Pa** (−51…+47 Cent, eine Lücke bei 1009 Pa:
Mode 4), für D6 bei 1200–2018 Pa (−81…−22), für E6 bei 1427–2400 Pa (−98…−30) (Scan `ausgabe_blockfloete_vorlage.txt`) — also jeweils
über der Suchgrenze. **C6/Cis6 überblasen, weil die feste Grenze 1200 Pa unter θ* · f · W liegt** (S3: C6 braucht
θ 15,7 ↔ 2590 Pa); D6–E6 finden weder unten (äolisch, aber < pMin) noch in Register 2 einen zusammenhängenden Lauf.
Ab F6 wird das äolische Fenster (θ ≈ 2,4, m = 1 in S2) **angenommen**, weil es knapp über pMin reicht.

Nachspielen von D6–E6 mit den Werten aus Stimmung.inc (Expression 0,5, Drücke log-interpoliert zwischen Cis6 und F6)
[eigene Rechnung, `stimme_nachbau.py nachspiel`]:

| Note | Rohr (Spitze 1) | Druck | gespielt | Cent | Mode |
|---|---|---|---|---|---|
| D6 | 0,2849 m (586 Hz) | 1556 Pa | 598,1 Hz | −1169 | 1 |
| Dis6 | 0,2687 m (621 Hz) | 654 Pa | 616,9 Hz | −1215 | 1 |
| E6 | 0,2533 m (658 Hz) | 275 Pa | 2008,6 Hz | +729 | 3 |

Die Vorlage meldet „+700 … +1636 Cent“ (`ic/offen.md`); der Nachbau trifft die +700 (Duodezime auf dem Rohr der
Unteroktave), für D6/Dis6 die Unteroktave. Die Ursache ist in beiden dieselbe: **die Notenlänge ist die des Registers 2
(Rohr der Unteroktave), der Druck ein Mittel aus einem Register-2-Fenster (Cis6) und einem äolischen (F6)**. Die
Abweichung zwischen +1636 (Vorlage) und −1169/−1215 (Nachbau) ist nicht geklärt (Tonhöhenmessung der Vorlage oder
Druck bei anderer Expression) — prüfen.

Mit Grenzen aus S3 statt 1200 Pa (von ρ/2(7fW)²/2 bis 2·ρ/2(17fW)², `ausgabe_stimme_theta.txt`) findet der Nachbau
Register-1-Fenster für C5 474–948, A5 1229–2459, **C6 1594–3189, D6 1303–1549, E6 1641–2321 Pa**, G6 nur einen
Rasterpunkt (2321 Pa), C7 keines [eigene Rechnung]. Der Tiefpass bleibt dabei die Grenze nach oben: bei θ ≈ 16 ist
f/f_j = 10/θ ≈ 0,6 für den Grundton, für die hohen Noten mit W = 4 mm wird das Fenster schmal.

**Zur echten Blockflöte** [eigene Einschätzung, nicht belegt]: C6–D6 einer Sopranblockflöte werden im ersten Register
mit Gabelgriffen gespielt, ab E6 im zweiten mit halb geöffnetem Daumenloch — das Modell kennt keine Tonlöcher; ein
Zylinder je Note kann beides nicht abbilden.

## 3. Querflöte mit Tonlöchern

### 3.1 Was die Quelle liefert

Zu Table I (ls01) kommt **Table II** von Wolfe & Smith 2003 (S. 2267, [wörtlich] (Bild),
`seiten/Wolfe_Smith_2003_CrossFingering_JASA_S0005_130dpi.png`): Böhmflöte Bohrungsradius a = 9,5 ± 0 mm,
Lochradius b = 6,7 ± 1,1 mm, **Lochlänge t = 2,5 mm**, **wirksame Lochlänge t_e = 12,6 ± 1,2 mm** („includes an end
effect at each end“), Lochabstand 2s = 27 ± 5 mm, Grenzfrequenz f_c = 2050 ± 400 Hz (barock: t 5, t_e 9,2, f_c 1030;
klassisch: t 5, t_e 11,5, f_c 1430). Damit ist die in ls01 fehlende Kaminhöhe als **typischer Wert** belegt, nicht je Loch.

### 3.2 Rechnung (`querfloete_impedanz.py` → `ausgabe_querfloete.txt`)

Kettenmatrizen wie `Rohr.cpp` (Wandverluste), offenes Loch als Parallelzweig jωρt_e/(πb²) + Abstrahlung, geschlossenes
Loch als Volumen πb²t, Korkraum −17,5 mm geschlossen, Fußende offen. **Zwei Unbekannte** sind gesetzt: die Länge hinter
dem C-Loch (an C4 = 261,63 Hz gestellt) und die Masse des Mundlochs als Kanallänge l_m über πr² mit r = 5,75 mm.
Griffe vereinfacht (alle Löcher unter dem ersten offenen offen). Ergebnis, erstes Minimum gegen gleichstufig A = 440 Hz:

| l_m | Fußende hinter C-Loch | Abweichung C♯4 … C♯5 [Cent] | Spanne |
|---|---|---|---|
| 0 mm | 61,3 mm | +54 … +234 | 180 |
| 10 mm | 37,9 mm | −11 … +96 | 107 |
| **15 mm** | **26,5 mm** | **−43 … +34** (D♯4 −34, G4 −11, A4 −2, C5 +34) | 77 |
| 20 mm | 15,4 mm | −76 … −24 | 52 |
| 25 mm | 4,7 mm | −107 … −77 | 30 |

Bei l_m = 15 mm stehen die Minima 2–4 im Verhältnis 2,00–2,05 / 2,92–3,08 / 3,78–4,11 zum ersten (C4: 2,052 3,082
4,107; C♯5: 1,980 2,918 3,781); |Z| der Minima 1–3: 0,036–0,052 / 0,061–0,082 / 0,094–0,111 MΩ [eigene Rechnung].
Gegenprobe: Benades Grenzfrequenz mit den Mittelwerten aus Table II ergibt 2041 Hz gegen 2050 ± 400 Hz der Quelle
(die Form f_c = 0,11·c·b/(a·√(s·t_e)) ist **nicht** an Eq. (1) der Quelle gegengeprüft).
Die äquivalente Endkorrektur von l_m = 15 mm ist ≈ 15 mm · (8,75/5,75)² ≈ 35 mm; Yoshikawa & Kajiwara 2015 nennen
≈ 42 mm für das Mundloch der modernen Flöte (ls01, [wörtlich, Textebene]) [eigene Rechnung].

### 3.3 Gegen gemessene Impedanz — nicht geliefert

Die gemessenen Spektren je Griff liegen bei UNSW als Tabellen: „The impedance measurements Z(f) are available here
for B foot …; C foot …; Classical … Column 1 is always frequency … sheets 1, 2, 3 and 4 give respectively |Z|, arg(Z),
Re(Z) and Im(z)“ (`abrufe/unsw_flute_index.html`, [wörtlich]); `Cfoot.xlsx` 3 913 774 B (Kopfabfrage). Das sind
Messdaten → nach der Reihenregel **nicht geladen** (Ladeliste). In den Arbeiten selbst stehen die Minima nur als
Abbildung (Wolfe & Smith 2003 Fig. 5: G4/G5-Griff, Minima bei f₁…5f₁ der Böhmflöte, |Z|-Minimum f₁ um 0,05–0,1 MΩ
[wörtlich] (Bild, abgelesen)) — in der Größenordnung der Rechnung (0,044 MΩ an G4).

## 4. Ausgleich des Spielers: pp/ff und Vibrato

### 4.1 Belege (Fletcher 1975, `Fletcher_1975_…_ANU_v2.pdf`, alle [wörtlich] (Bild))

- „A study of vibrato shows that this normally consists of an amplitude modulation of the upper partials of the tone
  with little change in the fundamental. The vibrato frequency is consistently about 5 Hz and is associated with a 10 %
  variation in blowing pressure“ (S. 233, Abstract).
- „Analysis of the individual partials of flute tone with vibrato shows frequency modulation of less than 1 %, but
  substantial amplitude modulation“ (S. 236). Table I (S. 236), Modulationsindex δ_n in a_n(1 + δ_n sin Ωt):
  C4 δ₁…₄ = 0,1 / 0,2 / 0,4 / 0,7; C5 = 0,2 / 0,5 / 0,5 / 0,5.
- Dynamik: Spieler B und C „used substantially the same blowing pressure for a given note for dynamic levels from
  pianissimo to fortissimo, while A and D varied their blowing pressure by about a factor of 2“ (S. 233); „a universal
  adjustment of the lips to increase the cross section of the jet when a forte level is required“ (S. 235);
  „sensitive adjustment of embouchure hole coverage prevents increase in frequency“ und Spieler blasen „just short of
  the condition which would give overblowing“ (S. 235).
- Laufzeit: „particle travel time along the length of the jet of about 0.2 of an oscillation period“, Wellen­geschwindigkeit
  ≈ 0,4 der Teilchengeschwindigkeit mit zusätzlichem Phasensprung π; Gl. (3) l·p^(−1/2) = 2700 α ν⁻¹, Gl. (5)
  (l − 1,8)·p^(−1/2) = 1100 ν⁻¹ (l in mm, p in mbar, ν in Hz) (S. 235).

Aus Fletchers Gl. (1), (2) folgt für die Flöte θ_l = U_j/(f·l) = 8,9 (C4), 8,2 (C5), 7,3 (C6), 6,3 (C7)
[eigene Rechnung, l einschließlich 1,8 mm] — im unteren Teil von Blancs Bereich.

### 4.2 Rechnung im Nachbau

- **Tonhöhe über dem Druck:** Vorlage C5 −15/0/+15 Cent bei 424/600/849 Pa, also ≈ 30 Cent je Verdopplung; ohne
  Tiefpass, 3 Moden: −15/+9/+34 bei 178/327/600 Pa, ≈ 28 Cent je Verdopplung [eigene Rechnung, Raster 2^(1/4),
  Werte an den Rasterpunkten gemessen]. Das ist die Größe, die der Spieler ausgleicht: für ±15 Cent an C5 eine
  Änderung der wirksamen Länge um L·(2^(15/1200) − 1) ≈ 0,328 m · 0,0087 = **±2,9 mm** (Abdeckung des Mundlochs bei der
  Querflöte) [eigene Rechnung].
- **Vibrato als Druck ±5 % bei 5 Hz** (`vibrato.py`, 2 s, ausgewertet 0,5–2 s) [eigene Rechnung]:

| Variante | Hub Grundfrequenz | δ₁ | δ₂ | δ₃ | δ₄ |
|---|---|---|---|---|---|
| Vorlage, C5 600 Pa | ±1,6 Cent | 0,02 | (0,81) | 0,07 | 0,56 |
| ohne Tiefpass, 3 Moden, C5 327 Pa | ±1,5 Cent | 0,01 | (0,32) | 0,04 | 0,99 |
| Fletcher Querflöte C5 | < 1 % (< 17 Cent) | 0,2 | 0,5 | 0,5 | 0,5 |

  δ₂ in Klammern: der 2. Teilton liegt bei y0 = 0 rund 64 dB unter dem Grundton, sein Index ist bedeutungslos. Der Hub
  ist also mit Fletcher verträglich; die **Amplitudenmodulation ist im Modell kleiner** als an der Flöte — δ₁ 10- bis
  20-mal, δ₃ 7- bis 12-mal (Blockflöten-Geometrie gegen Querflöten-Messung — nur ein Hinweis).
- **Folgerung:** Die 2,3 Cent der Vorlage sind kein Fehler des Modells; die Zeile `mod = 1 + 0.002·vibratoCent·sin`
  setzt eine Cent-Angabe in Druck um, den Flötisten so nicht benutzen.

## 5. Orgelpfeifen

### 5.1 θ der gemessenen Pfeifen (`orgel_theta.py` → `ausgabe_orgel_theta.txt`)

θ = √(2P/ρ)/(f·AH) mit AH aus den VAO-Tabellen (ls01; Kürzel-Deutung dort [eigene Einschätzung]) [eigene Rechnung]:

| Register | Pfeifen | θ bei 490 Pa | 686 Pa | 785 Pa | 981 Pa |
|---|---|---|---|---|---|
| Silbermann Prinzipal 4′ | 48 | 5,0–15,4 (Median 8,7) | 6,0–18,2 (10,3) | 6,4–19,5 (**11,0**) | 7,1–21,8 (12,3) |
| Silbermann Oktave 2′ | 48 | 3,4–10,8 (6,8) | 4,0–12,8 (8,0) | 4,3–13,7 (**8,6**) | 4,8–15,3 (9,6) |
| Cuntz Prinzipal 2′ | 45 | 7,0–15,2 (9,3) | 8,3–17,9 (11,1) | 8,9–19,2 (**11,8**) | 10,0–21,5 (13,2) |
| **Vorlage** (Aufschnitt aus Stimmung.inc) | 61 | — | — | 2,4–19,2 (**14,8**) | — |

θ fällt an den gemessenen Pfeifen von der tiefen zur hohen Lage (Prinzipal 4′ bei 785 Pa: 15,3 an Taste 36 → 6,4 an
Taste 84); die Vorlage hält 13,6–17,6 und springt für **Taste 44 (Aufschnitt 144,7 mm) und 85–96 (13,5 → 7,2 mm)
auf θ = 2,4** — das äolische Regime m = 1 aus S2. Ihre Aufschnitte sind in der Mitte 0,64–0,84 der gemessenen (C4:
8,5 gegen 10,1 mm; C5: 4,7 gegen 6,0 mm; C6: 2,5 gegen 3,9 mm) [eigene Rechnung].

### 5.2 Mensur und Wind in der Form des Kerns (`StrahlSpiel`)

| Feld | heute | aus den Messungen | Herkunft |
|---|---|---|---|
| `radiusJeNote` | 155,5/2 mm an Note 36, halbiert je 16 HT | Prinzipal 4′ Silbermann: D 105,3 mm an Taste 36 (klingt C3), halbiert je **15,6** HT; auf 8′ C hochgerechnet 105,3·2^(12/15,6) = **179,6 mm** | ls01 `vao_mensur_ergebnis.md` [eigene Rechnung aus Feldinhalt] — 8′ selbst nicht gemessen |
| `mundJeUmfang` | 0,25 | 0,236 (P 4′), 0,241 (O 2′), 0,232 (Cuntz P 2′) | ebd. |
| Aufschnitt | `stimme` je Pfeife (θ ≈ 15) | AH/D = 0,242 (P 4′, O 2′), AH/LB 0,318–0,329 | ebd. |
| `kanalHoeheM` | 1 mm | 0,4 mm (Abel 2006), < 0,5 mm (Castellengo 1999) | ls01 [wörtlich] |
| `druckMaxPa` (Wind) | 785 Pa | 490–981 Pa üblich („regular … 5–10 cm water“), 160 Pa an einer Kleinorgel | ls01 (Edskes 2022, Abel 2006) |

Mit gemessenem AH statt `stimme` wäre der Wind die Stellgröße: Prinzipal 4′ bei θ* = 15,7 (Vorlage) bräuchte an C4
(AH 10,1 mm) 1,04 kPa, an C6 (AH 3,9 mm) 2,5 kPa — kein einzelner Wind trägt die gemessene Pfeifenreihe im Regime
der Vorlage; im Fenster θ 8–16,5 der 3-Moden-Variante liegen die gemessenen Pfeifen bei 785 Pa bis etwa Taste 72
[eigene Rechnung]. Kernspalt h geht in K ∝ h·√h ein und — bei α_i ≈ 0,3…0,4/h — in e^(α_i W): mit h = 0,4 mm,
W = 10 mm wird α_i W = 7,5–10 (e^(7,5…10) ≈ 1800–22000), weit über dem Bereich „a few characteristic distances h“ der
linearen Theorie [eigene Rechnung] — die Übertragung von α_i = 350 1/m der Blockflöte auf Pfeifen ist eine Annahme.

### 5.3 Rechenzeit

Vorlage: Labialpfeife C2, 2 s, **0,65 %** einer Echtzeit-Stimme bei 10 Moden (`ic/modell.md`). Der Aufwand je Takt
ist ein Ringpuffer-Lesen, eine tanh, eine exp und je Mode ein komplexer Zweipol; obere Schranke bei linearem Anteil der
Moden: 0,65 % · N/10 — 3 Moden ≤ 0,65 %, 30 Moden ≤ 2 %, 100 Moden ≤ 6,5 % [eigene Einschätzung, nicht gemessen].
Mit 10 Moden reicht der Resonator an C2 (65 Hz) bis ≈ 650 Hz; höhere Teiltöne entstehen nur über den Durchgriff
(Gleichanteil der Admittanz) — für das Spektrum einer 8′-Pfeife zu prüfen.

---

## Parametertabelle je Instrument (Vorlage gegen Quelle)

| Größe | Blockflöte Vorlage | Quelle | Labialpfeife Vorlage | Quelle | Querflöte | Quelle |
|---|---|---|---|---|---|---|
| W | 4 mm | Sopran 4,45 (Blanc T. I) | Aufschnitt per `stimme` | AH = 0,242 D (VAO) | l = 1,8 + 100 ν^−½ mm | Fletcher Gl. (2) |
| h | 1 mm | Sopran 0,67 (Blanc) | 1 mm | 0,4 / < 0,5 mm | Lippenspalt 0,25–1,2 mm | ls01 [eigene Rechnung] |
| H | 12 mm | Sopran 9,48 (Blanc) | ¼ Umfang | 0,236–0,241 Umfang | 5–12 mm (Lippenöffnung) | Fletcher S. 234 |
| Rohr | ⌀ 19 mm | Sopran 13,2 (Blanc) | Normmensur 16 HT | 15,6–16,4 HT (VAO) | Table I + t 2,5 / t_e 12,6 | Wolfe & Smith T. I/II |
| y0 | 0 | 0,1 mm (Auvray T. 1), 0,2 (Terrien 2014b) | 0 | — | — | — |
| α_i | 350 1/m | 0,3/h (Auvray), 0,4/h (Terrien) | 350 | — | — | — |
| c_p/U_j | 0,4 | 0,4 (0,3–0,5) | 0,4 | — | 0,4 | Fletcher S. 235 |
| Tiefpass | 0,1 U_j/W | **keiner** in der Literatur | dto. | — | — | — |
| Moden | 10 | 3 (Auvray), 5 (Terrien) | 10 | — | — | — |
| Druck | Fenster per `stimme`, Suche bis 1200 Pa | 300–3000 Pa Familie; θ 7–17 | 785 Pa | 490–981 Pa | 0,008·ν mbar ±50 % | Fletcher Gl. (1) |

## Zahlenbeispiele: Skripte und Ausgaben

| Skript | prüft | Ausgabe |
|---|---|---|
| `ic_modell.py` | Nachbau von `rechneStrahlTon`, `eingangsImpedanz`, `modenAusBetrag`, `RohrKern` | — |
| `pruefe_nachbau.py` | Nachbau gegen Stimmung.inc (C5 600 Pa: 523,3 Hz/+0 Cent; D5 650: −1; A5 1100: +1) | Bildschirm (im Text oben) |
| `rechnung_blockfloete.py <noten> vorlage/ohne_tp/ohne_tp_5moden/ohne_tp_3moden` | Druck-Scan 75 Pa–6,8 kPa, Raster 2^(1/4) | `ausgabe_blockfloete_*.txt` |
| `stimme_nachbau.py <noten> vorlage/theta/nachspiel` | Fenstersuche wie `stimme`; Nachspielen D6–E6 | `ausgabe_stimme_*.txt` |
| `linear_schleife.py` | S2, |L| je Mode für A/B/C | `ausgabe_linear.txt` |
| `spektrum_varianten.py`, `spektrum_versatz.py` | Teiltöne 2–10; Wirkung von y0 | `ausgabe_spektrum.txt`, `ausgabe_versatz.txt` |
| `vibrato.py` | Hub und δ_n bei ±5 % Druck | `ausgabe_vibrato.txt` |
| `querfloete_impedanz.py` | Minima je Griff | `ausgabe_querfloete.txt` |
| `orgel_theta.py` | θ der VAO-Pfeifen und der Vorlage | `ausgabe_orgel_theta.txt` |

Abweichungen des Nachbaus von der Vorlage (Regel 9): Tonhöhe per YIN-artiger Differenzfunktion (Schwelle 0,15,
60–4000 Hz) statt `messung::tonhoehe`; „schwingt“ = Schnelle-Effektivwert > 10⁻³ U_j und eine Tonhöhe gefunden statt
„> 50 % der Rahmen stimmhaft“; Moden aus einem Raster mit Verfeinerung statt Goldenem Schnitt; Rauschen aus numpy
statt xorshift; ohne Schneidenton (wie `stimme`). Die Treffer in Abschnitt 2.2 zeigen, dass das für die Fenster
nichts ändert; einzelne Tonhöhen-Werte können abweichen (D6/Dis6, siehe oben).

## Spektrum (für die Optionen)

Teiltöne in dB zum Grundton, Blockflöte C5, Fenstermitte (`ausgabe_spektrum.txt`, `ausgabe_versatz.txt`) [eigene Rechnung]:

| Variante | y0 | H2 | H3 | H4 | H5 | H6 |
|---|---|---|---|---|---|---|
| Vorlage, 600 Pa | 0 | −64,1 | −16,7 | −62,4 | −22,8 | −47,2 |
| Vorlage, 600 Pa | 0,1 mm | −12,5 | −18,4 | −24,2 | −21,5 | −28,5 |
| ohne Tiefpass, 3 Moden, 327 Pa | 0 | −67,0 | −10,2 | −74,8 | −32,0 | −80,6 |
| ohne Tiefpass, 3 Moden, 327 Pa | 0,1 mm | −12,5 | −10,8 | −26,0 | −36,2 | −33,1 |

Gerade Teiltöne fehlen bei y0 = 0 (Fletcher & Douglas nach `Luftstrahl.hpp`: „even harmonics are all identically
zero when the lip is symmetrically placed“); Auvray 2015 rechnet mit y0 = 0,1 mm.

## Annahmen, die bleiben

1. Ein Zylinder je Note (Blockflöte, Shakuhachi, Pfeife); keine Tonlöcher, kein Daumenloch, keine Gabelgriffe.
2. Admittanz am Rohreingang ohne Fenster-/Mundloch-Impedanz (Masse, Abstrahlung) — Wirkung nur grob abgeschätzt (§ 1.4).
3. α_i, c_p fest (keine Abhängigkeit von St); e^(α_i W) über die ganze Strecke W, auch bei W ≫ h.
4. Querflöte: Fußende und Mundloch-Masse an zwei Größen gesetzt (C4, gleichmäßige Abweichung); Kopfstück-Verjüngung
   linear; t und t_e für alle Löcher der Mittelwert aus Table II; Griffe vereinfacht.
5. Orgel: Kürzel-Deutung der VAO (ls01), Klangfußton 4′/2′ aus der Registerbezeichnung, Taste 36 = C; Wind der
   gemessenen Orgeln unbekannt.
6. Vibrato-Vergleich: Querflöten-Messung gegen Blockflöten-Geometrie.

## Optionen für LumiViz (gegen die Zielgrößen; keine Empfehlung nach Aufwand)

| Option | Tonhöhe ±10 Cent / Register | Druck/Lautheit über den Umfang | Spektrum | Einschwingen | Rechenzeit | Beleg |
|---|---|---|---|---|---|---|
| **O1** Vorlage (Tiefpass 0,1 U_j/W, 10 Moden, Suche bis 2·pMax) | C5–B5 Register 1; C6/Cis6 Register 2, D6–E6 kein Fenster, F6–C7 äolisch (θ 2,4); Orgel 13/61 äolisch | Mitte bei θ* 15,7 (Rand des Normalbereichs) | H3 −17, H5 −23 dB; H2 fehlt (y0 = 0) | nicht gerechnet | 0,65 % (C2) | Tiefpass ohne Quelle |
| **O2** O1, aber Suchgrenzen je Note aus S3 (θ 7…17) und äolische Fenster verworfen | C6 1594–3189, D6 1303–1549, E6 1641–2321 Pa in Register 1; G6 1 Rasterpunkt, C7 keines | Druck folgt P ∝ f² (θ fest) | wie O1 | nicht gerechnet | wie O1 | Grenzen belegt (Blanc), Tiefpass nicht |
| **O3** ohne Tiefpass, 3 Moden (wie Auvray 2015), Suchgrenzen aus S3 | C5–E6 Register 1 bei θ 8–16,5, Überblasen θ 16,5–18 (= Blanc 17, Auvray Abb. 10); Tonhöhe in der Mitte bis +53 Cent ohne eigene Stimmung (A5) — Stimmung neu nötig | Fenstermitte θ ≈ 11 | H3 −10, H5 −32 dB; H4/H6 −75…−81 (y0 = 0) | nicht gerechnet | < O1 (3 statt 10 Moden) | Modellform belegt (Auvray, Terrien); die Mode-Zahl ist laut Auvray eine Grenze (G9) |
| **O4** ohne Tiefpass, alle Moden, α_i(St), c_p(St) nach Auvray Abb. 7 | hohe Moden 4–5× stärker als Mode 1 (linear) → äolisch | — | — | — | wie O1 | Strahl belegt, Ergebnis falsch |
| **Z1** (zu jeder Option) y0 = 0,1 mm | ±1–4 Cent | — | H2 −12,5 dB statt −64 | — | — | Auvray T. 1 |
| **Z2** Vibrato als Druck ±5 % bei 5 Hz statt Cent → Druck | ±1,5 Cent Hub (Fletcher: < 1 %) | — | δ₁ 10–20×, δ₃ 7–12× kleiner als gemessen | — | — | Fletcher 1975 |
| **Z3** Dynamik der Querflöte über H (Lippenöffnung 5–12 mm) bei festem Druck, Tonhöhe über die Mundloch-Länge (±2,9 mm für ±15 Cent) | θ bleibt fest | Quellfluss ∝ H: +7,6 dB von 5 auf 12 mm [eigene Rechnung, linear] | Fletcher: ff/pp ändert vor allem die oberen Teiltöne — im Modell nicht geprüft | — | — | Fletcher 1975 S. 233–235 |

Nicht gerechnet: Lautheit je Taste über den ganzen Umfang (LU), Einschwingen je Teilton — beides bei keiner Option.

## Was die LumiViz-Sitzung prüfen muss

1. **D6/Dis6 im Original:** die Vorlage meldet bis +1636 Cent, der Nachbau −1169/−1215 Cent bei Expression 0,5 —
   welcher Druck und welche Tonhöhenmessung dort galten.
2. **Herleitung S1/S2** am Code: Vorzeichen der Schleife (Terrien 2014b Gl. (6) hat ein Minus, Gl. (9) nicht; die
   Vorlage rechnet ohne) und die Phasenbedingung π/2 − ωτ − atan(f/f_j) = −2πm.
3. Abgelesene Werte aus Auvray Abb. 7 (±0,01) und Abb. 10 (Schwellen ≈ 16 und ≈ 12) am Bild nachlesen.
4. Die Querflöten-Rechnung gegen `Cfoot.xlsx` (Ladeliste), sobald Patrik das Laden freigibt; dabei Fußlänge und
   Mundloch-Masse nicht setzen, sondern messen lassen.
5. VAO: Kürzel und Rechte (aus ls01 offen) vor jeder Übernahme der Mensur.
6. Rechenzeit je Moden-Zahl im C++-Kern messen (hier nur geschätzt).

## Nicht gefunden

- **Eine Quelle für einen Tiefpass des Strahls** (Abschnitt 1.4: gesucht in sechs Arbeiten mit den genannten Begriffen;
  de la Cuadra 2005 und Auvray 2012 nicht erreicht).
- **Gemessene Eingangsimpedanz als Zahl** in den gelesenen Arbeiten (nur Abbildungen; Tabellen bei UNSW, nicht geladen).
- **Druck je Note einer Blockflöte als Zahl** (weiter nur Blanc Fig. 8; Bak 1976 > 20 MB, ls01).
- **Tonhöhe über Druck einer realen Blockflöte** (Cent je Pa) — gesucht in Terrien 2014a (nur Abbildungen, nicht
  abgelesen) und Blanc 2010.
- **Wind der VAO-Orgeln** (ls01: nicht im Manifest).

## Was der Auftrag verlangt hat und nicht geliefert ist

- Punkt 1: Tiefpass mit Quelle — nicht gefunden; geliefert sind die Ursache (Rechnung) und die Literaturpraxis.
- Punkt 3: Vergleich gegen **gemessene** Impedanz — nicht geliefert (Messdaten nicht geladen); geliefert ist die
  Rechnung aus der Geometrie mit zwei gesetzten Größen.
- Punkt 5: Rechenzeit nur geschätzt, nicht gemessen.
- Optionen: Lautheit und Einschwingen nicht gerechnet.

## Gelesene Quellen (Regel 12)

| Autor(en), Jahr, Titel (wie auf S. 1) | URL | Datei |
|---|---|---|
| S. Terrien, R. Blandin, C. Vergez, B. Fabre (2014): „Regime change thresholds in flute-like instruments: influence of the mouth pressure dynamics“, arXiv 1403.7487v1 („Terrien 2014a“) | https://arxiv.org/pdf/1403.7487 | `abrufe/Terrien_etal_2014_RegimeChangeMouthPressure_arXiv1403.7487.pdf` |
| S. Terrien, C. Vergez, P. de la Cuadra, B. Fabre (2014): „Is the jet-drive flute model able to produce modulated sounds like Flautas de Chinos ?“, arXiv 1402.3143 („Terrien 2014b“) | https://arxiv.org/pdf/1402.3143 | `abrufe/Terrien_etal_2014_FlautasDeChinos_arXiv1402.3143.pdf` |
| P. de la Cuadra, C. Vergez, B. Fabre (2008): „Visualization and analysis of jet oscillation under transverse acoustic perturbation“, arXiv 0811.0333v1 (nur durchsucht) | https://arxiv.org/pdf/0811.0333 | `abrufe/DelaCuadra_Vergez_2008_JetVisualization_arXiv0811.0333.pdf` (Dateiname nennt zwei der drei Autoren) |
| S. Terrien, C. Vergez, B. Fabre (2013): „Flute-like musical instruments: a toy model investigated through numerical continuation“, arXiv 1207.7136v2 (nur durchsucht) | https://arxiv.org/pdf/1207.7136 | `abrufe/Terrien_Vergez_Fabre_2013_ToyModel_arXiv1207.7136.pdf` |
| UNSW „Flute acoustics“ (Index, G4-Seite der C-Fuß-Flöte), HTML | https://newt.phys.unsw.edu.au/music/flute/, …/modernC/G4.html | `abrufe/unsw_flute_index.html`, `abrufe/unsw_flute_modernC_G4.html` (G4-Seite: „Copyright © Academic Press. JSV+“) |
| aus ls01 (dort mit Herkunft): Auvray u. a. 2015; Blanc u. a. 2010; Fletcher 1975; Wolfe & Smith 2003 | siehe ls01-Bericht | `ergebnisse/2026-11-17_ls01_luftstrahl_quellen/abrufe/…` |

Zitiert aus der Textebene (nicht am Bild): Terrien 2014a S. 2 und S. 13 (Schwellen 294/314 Pa, „at least 95 % higher“).

## Ladeliste (nichts davon geladen)

| Vorschlag Dateiname | URL | Größe | Lizenz / Vermerk | wozu |
|---|---|---|---|---|
| `UNSW_Wolfe_2001_Cfoot_Z.xlsx` | https://www.phys.unsw.edu.au/music/flute/Cfoot.xlsx | 3 913 774 B | Seite: „Copyright © Academic Press. JSV+“; Messdaten zu Wolfe u. a. 2001 | Eingangsimpedanz je Griff, Böhmflöte C-Fuß (Punkt 3) |
| `UNSW_Wolfe_2001_Bfoot_Z.xlsx`, `…_Classical_Z.xlsx` | …/Bfoot.xlsx, …/Classical.xlsx | nicht abgefragt | wie oben | Vergleich, klassische Flöte |
| `Auvray_Fabre_Lagree_2012_RegimeChange_JASA.pdf` | https://hal.science/hal-01444566 | ? | HAL (in ls01 Anubis-Sperre) | Schwellen-Gleichungen der Blockflöte |
