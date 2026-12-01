> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-11-30_38_cembalo_drahtverluste` (gestellt in LumiViz S228 nach WA1 a), 1 Segment: 2026-11-30 22:10–22:22, claude-opus-5-5, 110 Runden, success, 4.05 USD; Status `fertig`.  
> **Unverändert abgelegt in S229** — nur dieser Kopf ist dazugekommen. Hilfsskripte und Liste der Abrufe liegen im Ordner gleichen Namens, die neuen PDFs unter `…\cmake\quellen\gezupfte-saite\`.
>
> **Gegengelesen in S229** (Heptonstall u. a. 2015 S. 10–12, Karp 1986 S. 295–298, Barton 2012 S. 4, Thwaites & Fletcher 1981 S. 1479 am Seitenbild):
> - **Heptonstall, Tab. 4 und Abb. 5–7 — stimmen** (abgelesene Punkte im Rahmen der Angabe). **Barton, Formeln S. 4 — stimmen**, samt „D/φ“ und r². **Thwaites & Fletcher S. 1479 — stimmt.** **Karp, E-Werte und Saiten — stimmen.**
> - **Im Bericht nicht genannt — Karp S. 298:** der Stahldraht des Wolff-Cembalos ergab „after a lengthy period under tension on a rigid monochord“ rund 190 GPa für alle Durchmesser. Die 184–262 GPa am Instrument kommen nach Karp nicht vom Werkstoff („No explanation can be given here“). Alle E-Werte Karps stammen aus derselben Längsschwingung am Instrument, auch die 190 GPa des Originaleisens und die 109 GPa des Messings; sie tragen denselben Vorbehalt.
> - **Einschränkung zu „clamped“ (§1.3 des Berichts):** Karp rechnet die Spannung der Saite aus ihrem Grundton (S. 296: „calculated from the fundamental frequency of its transverse vibration by using eq. (2)“). Damit liegt der Grundton der unbelasteten Saite von selbst bei 0 Cent, und der gleichmäßige Anstieg aller Teiltöne beim Belasten des Stegs (Wolff rund 7, Sperrhake rund 5, Blüthner rund 16 Cent) ist der Unterschied zwischen nachgiebigem und festem Steg; dass er den Wert b₁ der Einspannung trifft, nennt Karp selbst „a coincidental effect“, das die gelenkige Kurve am freien Steg vortäuscht. Die Einspannung verschiebt alle Teiltöne um denselben Faktor; aus ihrem Abstand ist sie nicht zu erkennen. Karp ist ein Hinweis auf Einspannung, kein Beleg; der Kipppunkt von ZI1 a ist **nicht erfüllt** (Einschätzung S229).
> - **Punkt 1 in §8 („2a/L“):** LumiViz rechnet die Saite am Steg gelenkig (ZI1 a); der Endterm 2a/L ist nicht enthalten, der Biegeanteil ist n²B.
> - **Korrektur der Größenordnung (§6 des Berichts):** „mit n²B allein vernachlässigbar“ gilt nur für tiefe Teiltöne. Mit den Saiten des Kerns, gelenkig, ohne Boden, η = 0,001 gegen Zener + φ₀ = 1,5·10⁻⁴ (φ₀ vom Stahl-Musikdraht übertragen, für Messing und Eisen nicht belegt): T60 der Teiltöne bis 10 je nach Saite −2 … +4 % bis Taste 72, Teilton 20 −2 … +25 % bis Taste 72, an Taste 84 / 89 Teilton 10 +15 / +24 %; bei 16 kHz +30 bis +310 % (G1 0,20 → 0,83 s). Rechnung `../proben/2026-12-01_S229_cembalo_drahtverlust.py` / `.txt`. Wie viel davon am Steg hörbar bleibt (der Boden nimmt ab), ist nicht gerechnet.
> - **Nicht gegengelesen:** Brif 1999, Birkett & Poletti, Scholl, Aurubis-Datenblätter, Sankey, Dawid & Kawamura (nur Abstract), die Ladeliste. Simmons 1974 bleibt gesperrt.
>
> **Folgen für LumiViz (S229, zur Entscheidung):** η = 0,001 ist an hohen Teiltönen zu groß, weil der thermoelastische Verlust über der Spitze wieder fällt; die Werte von Messing und historischem Eisen sind gerechnet, nicht gemessen. E des Eisens: 170 GPa (Annahme) gegen 190 (Karp, Vorbehalt wie oben): Teilton 10 +0,1 … +1,6 Cent, Teilton 20 +0,5 … +6,2 Cent (ab Taste 48; zur Taste 89 hin mehr).

# Bericht: Cembalo — innere Verluste der Drahtsaiten (Messing, Eisen) und Ausklingen der Teiltöne

> **Auftrag:** `auftraege/2026-11-30_38_cembalo_drahtverluste.md`  
> **Datum:** 2026-11-30  
> **Modell:** claude-opus-5-5 (Lauf LVR, Recherche-Werkbank)  
> **Reichweite:** 14 Websuchen (4 davon „extended“), 17 Rohabrufe mit `holen.py` (14 abgelegt, 3 abgewiesen: Simmons 1974 PDF HTTP 403, MSU-Dissertation etd/8443 HTTP 403, GitHub-Codesuche 401); dazu lokal gelesen: Thwaites & Fletcher 1981, Suche in Fletcher & Beebe 2010, Di Veroli 2012, Donahue 2012. **Nicht erreicht:** Simmons 1974 (Volltext 403, wie in S203), Goodway & Savage 1992 und Goodway & Odell 1987 (Bezahlschranke bzw. Buch; die Zotero-Kopie auf isidore.co wie in S195 wegen unklarer Rechte nicht geöffnet), Huang & Saulson 1998, Dawid & Kawamura 1997, Cagnoli u. a. 1999, Kovalik & Saulson 1993, Cuesta & Valette 1988, Valette 1995 (alle ohne freien Volltext gefunden), Huang-Dissertation Syracuse 1996 (Landeseite lieferte 0 Bytes).

Der Auftrag ist klar. Vorweg, weil es die Lesart aller Zahlen bestimmt: In LumiViz ist 0,001 der **Biegeverlust η_E**
(`verlustBiegung`), der nur über den Biegeanteil in den Saitenverlust eingeht (Bericht S202 Grundlagen §4). Die hier
gesuchten Werkstoffverluste sind genau diese Größe: der Verlustfaktor des Werkstoffs bei **Biegung**. Die
Gravitationswellen-Literatur nennt ihn „loss angle“ φ und misst ihn an Drähten im Vakuum — das ist die ergiebigste
Quelle, die dieser Lauf gefunden hat.

---

## 1. Innere Verluste von Musikdraht als Zahlen

### 1.1 Formeln (thermoelastisch nach Zener)

| Nr. | Formel | Quelle, Seite | Marke |
|---|---|---|---|
| Z1 | φ_w(ω) = Δ ωτ̄ / (1 + ω²τ̄²); Maximum φ = Δ/2 bei ω = 1/τ̄ („Debye peak“) | Brif 1999, S. 4, Gl. (19) | [wörtlich, am Seitenbild geprüft] (Seite 5 als Bild; Gl. 19 im Text S. 4) |
| Z2 | Δ = E T α² / C_v (C_v Wärmekapazität je Volumen) | Brif 1999, S. 5, Gl. (20) | [wörtlich, am Seitenbild geprüft] `seiten/arXiv_physics9909015_MultiLoopPendulum_S0005_100dpi.png` |
| Z3 | Debye-Frequenz eines runden Drahts: f̄ = 1/(2πτ̄) ≃ **2,6** D/d² (D = κ/C_v) | Brif 1999, S. 5, Gl. (21) | [wörtlich, am Seitenbild geprüft] |
| Z3' | f_r = **2,16** κ / (ρ C d²) | Heptonstall u. a. 2015, S. 4, Gl. (6) | [wörtlich, am Seitenbild geprüft] `seiten/arXiv1506_03778_CryoMusicWire_S0004_100dpi.png` |
| Z2' | Δ = (αYT/ρC) — **so gedruckt, ohne Quadrat an α** | Heptonstall u. a. 2015, S. 4, Gl. (5) | [wörtlich, am Seitenbild geprüft]; Druckfehler: ihre eigenen Vorhersagen (Tab. 4: Δ = 2,0·10⁻³) ergeben sich nur mit α² — nachgerechnet, siehe 1.3 [eigene Rechnung] |
| Z4 | φ(f) = φ_struct + (Y T_W/ρ_V C)(α − σβ/Y)² · 2πfτΔ/(1+(2πfτ)²), β = (1/Y) dY/dT, σ = T/A; τ = 0,0732 C r² ρ_V / κ | Barton 2012 (LIGO-T1200418), S. 4 | [wörtlich, am Seitenbild geprüft] `seiten/LIGO_T1200418_SteelWireViolinModeQ_S0004_110dpi.png`. Der Term σβ/Y ist die Korrektur für den **gespannten** Draht. In τ steht „r²“; mit dem Radius läge die Spitze bei ≈ 8 kHz, mit dem Durchmesser bei ≈ 2 kHz — nur die zweite Lesart passt zur Lage der Spitze in Barton Abb. 1 und zu 0,0737·d²/D (Zener, erste Nullstelle von J₁′ = 1,841: τ = r²/(1,841² D) = 0,0737 d²/D) [eigene Rechnung]. Gemeint ist also wohl d. |
| Z5 | Verdünnung (Anteil der Biegeenergie) einer gespannten, **eingespannten** Saite: D = (2a/L)(1 + a(nπ)²/(2L)), a = √(YI/T); Q = 1/(D φ) | Barton 2012, S. 4 (Formel); Anhang „Out[48]“: φ_eff = D·φ = 4,97·10⁻⁶ | [wörtlich, am Seitenbild geprüft]. Ausmultipliziert: D = 2a/L + n²B mit B = π²EI/(TL²) [eigene Rechnung]. Der Text S. 4 schreibt „D/φ“, der Anhang rechnet D·φ. |

Abweichung zwischen den Quellen: Faktor 2,6 (Brif) gegen 2,16 (Heptonstall, Barton über 1/(2π·0,0737)). Die
Rechnung unten nimmt **2,16** — er folgt aus Zener für den runden Querschnitt und reproduziert die
Vorhersagen in Heptonstall Tab. 4 exakt; Tabelle Z1 führt 2,6 zum Vergleich mit.

### 1.2 Messungen

| Quelle | Seite / Abb. | Wert | Werkstoff | Durchmesser | Frequenz | Anordnung | Marke |
|---|---|---|---|---|---|---|---|
| Heptonstall, Waller, Robertson 2015 | S. 12, Tab. 4 | Materialverlust φ_m = 1,4 ± 0,6·10⁻⁴ (unbeh.), 0,6 ± 0,2·10⁻⁴ (kryo); Δ = 2,3 ± 0,1·10⁻³; f_r = 109 ± 9 Hz / 113 ± 9 Hz (vorhergesagt 129 / 134 Hz, Δ 2,0·10⁻³) | Stahl-Musikdraht (hoch C) | 465 / 457 µm | Moden ≈ 9 Hz – 2,2 kHz | einseitig eingespannt, **ohne Zug**, **im Vakuum**, Abklingen | [wörtlich, am Seitenbild geprüft] `seiten/…S0012_110dpi.png` |
| dto. | S. 12, Tab. 4 | φ_m = 1,4 ± 0,4·10⁻⁴ / 0,8 ± 0,4·10⁻⁴; Δ = 1,4 ± 0,2·10⁻³; f_r = 359 ± 54 Hz (vorhergesagt 719 Hz) | dto. | 197 µm | Moden ≈ 12 Hz – 3 kHz | dto. | [wörtlich, am Seitenbild geprüft] |
| dto. | S. 12, Text | Mittel ohne Kryo-Effekt: „1.1 ± 0.2×10⁻⁴“; Cagnoli u. a. [11] für ähnlichen Draht: „φ_mat = 1.9 ± 0.1×10⁻⁴“ | Stahl-Musikdraht | – | – | – | [wörtlich, am Seitenbild geprüft]; Cagnoli selbst nicht gelesen |
| dto. | S. 10, Abb. 5 | gemessene Verluste Draht 4: ≈ 2,3·10⁻⁴ bei ≈ 37 Hz, Spitze ≈ 9,2·10⁻⁴ bei ≈ 480 Hz, ≈ 5,3·10⁻⁴ bei ≈ 1,2 kHz, ≈ 2,1·10⁻⁴ bei ≈ 3 kHz | Stahl-Musikdraht, kryo | 197 µm | 37 Hz – 3 kHz | dto. | [aus Abbildung abgelesen] (log. Frequenzachse, Werte ± 10 %) `seiten/arXiv1506_03778_CryoMusicWire_S0010_110dpi.png` |
| dto. | S. 11, Abb. 6 | ≈ 1,25·10⁻³ bei ≈ 160 Hz; ≈ 5,6·10⁻⁴ bei ≈ 420 Hz; ≈ 6,5·10⁻⁴ bei ≈ 1 kHz; ≈ 3,8·10⁻⁴ bei ≈ 2,2 kHz (oberhalb der Fitkurve) | Stahl-Musikdraht, unbeh. | 465 µm | 9 Hz – 2,2 kHz | dto. | [aus Abbildung abgelesen] (± 10 %) `seiten/…S0011_110dpi.png` |
| dto. | S. 4 | E = 2,12 ± 0,01·10¹¹ Pa (unbeh.), 2,00 ± 0,12·10¹¹ (kryo); Zugversuch an 43 bzw. 7 Drähten, 20–1100 µm | Stahl-Musikdraht | 20–1100 µm | statisch | Zugprüfmaschine | [wörtlich, am Seitenbild geprüft] |
| Barton 2012 (LIGO-T1200418) | S. 3–5 | Violin-Mode gemessen 631,55 Hz, Q = 2,3·10⁵; Modell: φ_struct = 2·10⁻⁴, φ gesamt bei der Mode 9,9·10⁻⁴ („almost 5 times the structural term“), D = 0,00503 → Q = 2,01·10⁵ | Stahldraht (Kohlenstoffstahl, ρ 7800, Y 2,119·10¹¹) | r = 59,7 µm laut Anhang (Text: „0.047" in diameter, 597 µm in radius“ — widersprüchlich) | 632 Hz | **gespannt** (7,1 N), beidseitig eingespannt; Vakuum nicht genannt | Werte [wörtlich] (Text und Anhang); φ_struct ist ein **Modellwert**, nicht gemessen |
| dto., [eigene Rechnung] | – | aus Messung: φ = 1/(Q·D) = 1/(2,3·10⁵ · 0,00503) = **8,6·10⁻⁴** bei 632 Hz | dto. | dto. | 632 Hz | an der **schwingenden gespannten Saite**; Luft unklar | [eigene Rechnung] |
| Dawid & Kawamura 1997, Rev. Sci. Instrum. 68, 4600 | Abstract | „The measured QQs for the steel, tungsten, and titanium wire, which were approximately frequency independent for the first two to three modes, were found to be roughly proportional to the square root of the tension in the wire. This is consistent with the theory of violin mode losses due to frequency-independent intrinsic wire losses.“ | Stahl-Musikdraht u. a. | – | erste 2–3 Moden | gespannte Saite („guitar type apparatus“) | Abstract [wörtlich] (Caltech-Landeseite, `abrufe/caltech_Dawid1997_landing.html`); keine Zahlen |
| Brif 1999 über Huang & Saulson 1998 | S. 5 | Edelstahl: „in good agreement with predictions of thermoelastic damping“; Wolfram nahezu konstant | Edelstahl AISI 302, Wolfram | – | – | freihängende Drähte | [wörtlich] (Brif); Huang & Saulson selbst nicht gelesen |
| Cagnoli u. a. 1999 (Phys. Lett. A 255, 230) | – | Metalldrähte: frequenzunabhängiger Verlust „between 10⁻³ and 10⁻⁴“ | „metallic wires“ | – | – | eingespannt-frei | **[nur Zusammenfassung]** (Suchmaschine; Abstract nicht selbst gelesen) |
| Thwaites & Fletcher 1981 | S. 1479 | „The internal losses are very small for a plain brass string.“ | Messing (Clavichord) | – | – | – | [wörtlich, am Seitenbild geprüft]; keine Zahl |
| Birkett & Poletti (o. J., nach 2000) | S. 3 | historische Verfahren ergaben „a product with a significantly higher internal damping as compared to that of carbon steel wire (Goodway & Odell, 1987)“; Hypothese, Untersuchung angekündigt | historisches Weicheisen | 0,20–0,80 mm | – | – | [wörtlich] (pdftotext; Fließtext, keine Formel); **keine Zahl**, Goodway & Odell nicht gelesen |
| Zener 1938 (Phys. Rev. 53) über Bennewitz & Rötger | Abstract | Drähte aus Silber, Aluminium, **Messing**, Stahl, Glas als „striking demonstration of thermoelastic internal friction“ | Messing u. a. | – | – | – | **[nur Zusammenfassung]**; Zahlen nicht erreicht |

**Für Messing wurde keine Messung mit Zahlen gefunden**, und für historisches Eisen auch nicht. Gemessen und belegt
ist nur Stahl-Musikdraht.

### 1.3 Nachgerechnet: Zener für die Taskin-Drähte

Skript `zener.py` (abgelegt). Werkstoffwerte: Messing rot = CuZn15 (Aurubis PNA 223: ρ 8,75 g/cm³, c_p 0,38 kJ/kgK,
E 122 GPa, κ 159 W/mK, α 18,7·10⁻⁶/K — [wörtlich, am Seitenbild geprüft] `seiten/Aurubis_PNA223_CuZn15_S0001_90dpi.png`);
Messing gelb = CuZn30 (Aurubis PNA 226: 8,53; 0,377; 110; 121; 20,0 — [wörtlich, pdftotext], gleiche Tabellenform wie
CuZn15, nicht als Bild geprüft); Eisen: ρ 7800, c 486, α 11·10⁻⁶, κ 49 aus Heptonstall Tab. 3 (Musikdraht) mit dem
LumiViz-E 170 GPa; κ 80 W/mK als **Annahme** für reines Eisen (nicht belegt). Abweichungen von den Quellen: Die
Leitfähigkeit gilt laut Aurubis „nur für den weichen Zustand“ (gezogener Draht leitet etwas schlechter → f_r kleiner);
der Zugterm σβ/Y aus Z4 ist **nicht** eingerechnet (kein β aus gelesener Quelle); T = 293 K.

**Gegenprobe:** Mit Heptonstall Tab. 3 liefert das Skript Δ = 1,98·10⁻³ und f_r = 129 / 134 / 719 Hz für 465 / 457 /
197 µm — genau die „Predicted“-Spalten ihrer Tab. 4 [eigene Rechnung]. Formel und Umsetzung stimmen also.

**Tabelle Z1 (Auszug)** [eigene Rechnung]:

| Werkstoff | Δ | Spitze Δ/2 | f_r bei d = 0,62 / 0,46 / 0,34 / 0,27 / 0,213 mm (Faktor 2,16) |
|---|---|---|---|
| Messing rot (CuZn15) | 3,8·10⁻³ | 1,9·10⁻³ | 269 / 488 / 894 / 1417 / 2277 Hz |
| Messing gelb (CuZn30) | 4,0·10⁻³ | 2,0·10⁻³ | 211 / 384 / 703 / 1115 / 1791 Hz |
| Stahl-Musikdraht | 2,0·10⁻³ | 1,0·10⁻³ | 73 / 132 / 242 / 383 / 615 Hz |
| Eisen, E 170, κ 49 | 1,6·10⁻³ | 0,8·10⁻³ | 73 / 132 / 242 / 383 / 615 Hz |
| Eisen, E 170, κ 80 (Annahme) | 1,6·10⁻³ | 0,8·10⁻³ | 119 / 215 / 394 / 625 / 1005 Hz |

Mit Faktor 2,6 (Brif) liegen alle f_r um 20 % höher. Mit dem gemessenen E des Originaleisens (190 GPa, Karp, §2) wäre
Δ_Eisen = 1,8·10⁻³.

**Tabelle Z2 — je Drahtstufe des Taskin** (Durchmesser und Stufen aus `kTaskinDraht`, Länge wie `cembaloSaite`,
a′ = 440 Hz) [eigene Rechnung]. η_TE an den Teiltönen 1, 5, 20 (Frequenz mit Inharmonizität):

| bis Taste | Ton | f₀ Hz | d mm | Werkstoff | f_r Hz | η_TE(1) | η_TE(5) | η_TE(20) | 2a/L | n²B (n=1) | n²B (n=20) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 31 | G1 | 49,0 | 0,620 | Messing rot | 269 | 6,6·10⁻⁴ | 1,9·10⁻³ | 9,5·10⁻⁴ | 3,8·10⁻³ | 3,6·10⁻⁵ | 1,4·10⁻² |
| 36 | C2 | 65,4 | 0,518 | Messing rot | 385 | 6,2·10⁻⁴ | 1,9·10⁻³ | 1,0·10⁻³ | 2,5·10⁻³ | 1,6·10⁻⁵ | 6,4·10⁻³ |
| 38 | D2 | 73,4 | 0,463 | Messing rot | 482 | 5,6·10⁻⁴ | 1,8·10⁻³ | 1,1·10⁻³ | 2,3·10⁻³ | 1,3·10⁻⁵ | 5,2·10⁻³ |
| 40 | E2 | 82,4 | 0,463 | Messing gelb | 379 | 8,3·10⁻⁴ | 2,0·10⁻³ | 8,7·10⁻⁴ | 2,3·10⁻³ | 1,3·10⁻⁵ | 5,1·10⁻³ |
| 47 | H2 | 123,5 | 0,339 | Messing gelb | 707 | 6,8·10⁻⁴ | 2,0·10⁻³ | 1,1·10⁻³ | 1,7·10⁻³ | 7,0·10⁻⁶ | 2,8·10⁻³ |
| 51 | D♯3 | 155,6 | 0,339 | Eisen κ 49 | 243 | 7,2·10⁻⁴ | 4,5·10⁻⁴ | 1,2·10⁻⁴ | 2,3·10⁻³ | 1,3·10⁻⁵ | 5,1·10⁻³ |
| 56 | G♯3 | 207,7 | 0,300 | Eisen κ 49 | 310 | 7,3·10⁻⁴ | 4,4·10⁻⁴ | 1,2·10⁻⁴ | 2,3·10⁻³ | 1,3·10⁻⁵ | 5,2·10⁻³ |
| 64 | E4 | 329,6 | 0,269 | Eisen κ 49 | 386 | 7,9·10⁻⁴ | 3,5·10⁻⁴ | 9,2·10⁻⁵ | 3,0·10⁻³ | 2,2·10⁻⁵ | 8,7·10⁻³ |
| 75 | D♯5 | 622,3 | 0,244 | Eisen κ 49 | 469 | 7,6·10⁻⁴ | 2,3·10⁻⁴ | 5,9·10⁻⁵ | 5,1·10⁻³ | 6,3·10⁻⁵ | 2,5·10⁻² |
| 89 | F6 | 1396,9 | 0,213 | Eisen κ 49 | 615 | 5,9·10⁻⁴ | 1,4·10⁻⁴ | 3,4·10⁻⁵ | 8,1·10⁻³ | 1,6·10⁻⁴ | 6,5·10⁻² |

Alle 13 Stufen stehen in der Ausgabe von `zener.py`. Dazu kommt je Werkstoff ein frequenzunabhängiger Anteil φ₀:
für Stahl-Musikdraht gemessen 0,6–1,9·10⁻⁴; für Messing und historisches Eisen **nicht belegt**.

**Grenzen der Rechnung (aus den Messungen):** Bei Heptonstall lag die gemessene Spitze für dünnen Draht (197 µm) bei
**halber** vorhergesagter Frequenz (359 statt 719 Hz) und 0,7-facher Höhe (Δ 1,4 statt 2,0·10⁻³); bei 460 µm bei
0,85-facher Frequenz und 1,15-facher Höhe. Die Autoren: „material values for the thin wires measured here are different
from those quoted in the literature for bulk pieces“ (S. 12) [wörtlich, am Seitenbild geprüft]. Für Cembalodraht
(0,2–0,6 mm, kalt gezogen) ist dieselbe Unsicherheit zu erwarten: f_r bis Faktor 2 zu hoch, Δ ± 30 % [eigene
Einschätzung].

**Hinweis zum Biegeanteil** [eigene Rechnung, an die LumiViz-Sitzung zum Nachprüfen]: Nach Z5 ist der Biegeanteil
einer an den Enden **eingespannten** Saite D_n = 2a/L + n²B. Der Endterm 2a/L (Biegung in der Randschicht der
Länge a am Steg und am Sattel) beträgt beim Taskin 1,7–8·10⁻³ und ist bei Teilton 1 **100- bis 300-mal** größer als
n²B. Bericht S202 §4 nennt für LumiViz nur λ ≈ n²B. Ob die Enden einer Cembalosaite einspannen (Stegstift mit
Seitenzug) oder gelenkig lagern, entscheidet, welcher Term gilt. Karp 1986 fand bei belastetem, ruhiggestelltem Steg
Teiltöne auf der Kurve für „clamped“ (S. 296–297, Abb. 1–3) [wörtlich, am Seitenbild geprüft]. Größenordnung: η_E ≈ 10⁻³ ·
2a/L ≈ 3·10⁻³ ergibt ≈ 3·10⁻⁶. Das ist rund 1–5 % des Luftverlusts (0,5–7·10⁻⁴, S202). Bei Teilton 20 liegt
D_20 · η_TE(20) zwischen ≈ 1·10⁻⁶ (Eisen E4, ohne φ₀) und ≈ 1,7·10⁻⁵ (Messing G1).

**Antwort in einem Satz:** Gemessene Zahlen gibt es nur für Stahl-Musikdraht. Im Vakuum ohne Zug wurde ein
frequenzunabhängiger Anteil von 0,6–1,9·10⁻⁴ gemessen, dazu eine thermoelastische Spitze von 0,8–1,25·10⁻³ bei
110–360 Hz (Heptonstall u. a. 2015). An der gespannten Stahlsaite folgen ≈ 8,6·10⁻⁴ bei 632 Hz (Barton 2012). Für
Messing und Eisen liefert die Zener-Rechnung mit Datenblattwerten Spitzen von ≈ 2·10⁻³ (Messing, 200–2300 Hz) und
≈ 0,8·10⁻³ (Eisen, 70–1000 Hz); gemessen ist davon nichts.

---

## 2. Dichte und Elastizitätsmodul

| Quelle | Seite | Werkstoff | Durchmesser | E | ρ | Verfahren | Marke |
|---|---|---|---|---|---|---|---|
| Karp 1986, „The Inharmonicity of Strung Keyboard Instruments“, Acustica 60 | S. 297 | **Originalsaite Eisen**, Erard-Flügel 1811, C4 | 0,45 mm | **190 GPa** | angenommen 7850 | E = (2 f_l L)² ρ aus der Längsschwingung (Gl. 9, S. 296) | [wörtlich, am Seitenbild geprüft] |
| dto. | S. 297 | Originalsaite Eisen, Erard, C3 | 0,61 mm | **190 GPa** | angenommen 7850 | dto. | [wörtlich, am Seitenbild geprüft] |
| dto. | S. 297 | **Originalsaite Messing gelb**, Erard, C2 | 0,72 mm | **109 GPa** | angenommen 8750 | dto. | [wörtlich, am Seitenbild geprüft] |
| dto. | S. 297–298 | Stahl, Cembalo nach Wolff 1976, C4 | 0,27 mm | 262 GPa; Bereich an diesem Instrument 184–262 GPa, „clearly higher than might be expected for steel music wire“ | angenommen 7850 | dto. (in situ, „dynamic modulus“) | [wörtlich] (S. 297 am Bild; S. 298 pdftotext) |
| dto. | S. 296 | Stahl, Cembalo Sperrhake ≈ 1965, C4 / Blüthner-Flügel C4 | 0,23 / 0,97 mm | 192 / 198 GPa | angenommen 7850 | dto. | [wörtlich, am Seitenbild geprüft] |
| Heptonstall u. a. 2015 | S. 4, S. 9 Tab. 3 | Stahl-Musikdraht | 20–1100 µm | 212 ± 1 GPa (gemessen) | 7800 (Literatur, Tab. 3) | Zugversuch | [wörtlich, am Seitenbild geprüft] |
| Aurubis PNA 223 (2026) | S. 1 | CuZn15 (Rotmessing, Halbzeug) | – | 122 GPa | 8,75 g/cm³ | Datenblatt | [wörtlich, am Seitenbild geprüft] |
| Aurubis PNA 226 | S. 1 | CuZn30 (Gelbmessing, Halbzeug) | – | 110 GPa | 8,53 g/cm³ | Datenblatt | [wörtlich, pdftotext] |
| Goodway & Savage 1992 über Coulomb 1784 | – | Eisen / Messing („cuivre jaune“) | – | – | 7,71 / 8,31 Mg/m³ (Coulombs Annahme nach Musschenbroek), laut Autoren näher an den gemessenen Werten der Vater-Drähte als die modernen Normwerte | historisch | **[nur Zusammenfassung]** (Suchmaschine; Quelle nicht geöffnet, siehe Kopf) |
| Simmons 1974 | – | Eisen / Stahl | – | „3.13 x 10^12 dynes/cm^2“ / „3.61 x 10^12“ (= 313 / 361 GPa, unplausibel hoch) | – | – | **[nur Zusammenfassung]** (Suchmaschinen-Auszug aus dem gesperrten PDF); nicht verwendbar, bevor der Volltext gelesen ist |

Vergleich mit LumiViz [eigene Einschätzung]: Gelbmessing 110 GPa / 8500 passt zu Karp (109) und CuZn30 (110 / 8530).
Rotmessing 115 GPa / 8700 liegt zwischen CuZn15 (122 / 8750) und den Gelbwerten; eine Messung an rotem Cembalodraht
wurde nicht gefunden. Für Eisen nimmt LumiViz 170 GPa, gemessen am Originaleisen sind 190 GPa (Karp, zwei Saiten
eines Flügels von 1811, nicht eines Cembalos). Die Dichte ist in keiner gelesenen Quelle am Draht **gemessen**: Karp
nimmt sie an, und Coulomb/Goodway ist nicht gelesen.

**Antwort in einem Satz:** Gemessen sind E = 190 GPa für originalen Eisendraht (0,45 und 0,61 mm) und 109 GPa für
originalen Gelbmessingdraht (0,72 mm), beides Karp 1986 aus der Längsschwingung, dazu 212 GPa für heutigen
Stahl-Musikdraht. Eine gemessene Dichte historischer Drähte wurde nicht gelesen.

---

## 3. Ausklingen der Teiltöne am Cembalo

Neu gegenüber S195, S202 und S203 (Välimäki 2004 Abb. 8, Fletcher & Beebe Abb. 8.8, Bader u. a. 2025 sind dort
schon ausgewertet):

| Quelle | Seite | Instrument, Saite | Wert | Getrennt? | Marke |
|---|---|---|---|---|---|
| Thwaites & Fletcher 1981, „Some notes on the clavichord“, JASA 69(5) | S. 1478 | Clavichord, C4, **eine Saite** (Messing), andere Saite des Chors beiseite gehalten | Amplitude exponentiell, „decay time τ“ 0,27–0,36 s je nach Anschlag; Saitenpaar zweistufig, erste Stufe 0,15–0,19 s | nein (am Instrument, alle Teiltöne zusammen) | [wörtlich, am Seitenbild geprüft] `seiten/Thwaites_Fletcher_1981_NotesOnClavichord_S0003_120dpi.png` |
| dto. | S. 1479 | dto. | Einzelanteile (berechnet): Boden ≈ 0,19 s (Untergrenze), Luft nach Stokes ≈ 3,6 s, Tangente ≈ 1 s, filzgedämpfter Teil ≈ 2 s; zusammen ≈ 0,15 s für das Paar | gerechnet, nicht gemessen | [wörtlich, am Seitenbild geprüft] |
| [eigene Rechnung] | – | dto. | τ = 0,27–0,36 s (Amplitude) → T60 = 6,91 τ = 1,9–2,5 s | – | [eigene Rechnung] |
| Sankey 1999, „The Physics of Harpsichord Sound“ (Webseite) | – | eigenes Cembalo, c′ | Abklingrate des Klangs „2.6/s“ (Hüllkurve, Exponentialfit); Luft nach Formel „0.86/s at 260 Hz“ | nur Teilton 1 bzw. Summe; Energie oder Amplitude nicht eindeutig | [wörtlich] (`abrufe/sankey_energy.html`, 2026-11-30); keine Fachveröffentlichung |

**Nicht gefunden:** eine Tabelle T60 oder dB/s je Teilton 1–20 über mehrere Lagen, eine Messung an der starr
gelagerten Saite (Monochord) mit Cembalodraht und eine Trennung von Saite und Instrument. Gesucht wurde mit
Websuchen „harpsichord string decay time each partial measured T60 brass iron string rigid termination monochord“
(extended) und „harpsichord partials decay rates measured dB/s per partial several notes …“ (extended); lokal mit
`pdf_suche.py` („decay“, „damping“) in Fletcher & Beebe, Di Veroli, Donahue, Thwaites & Fletcher. Simmons 1974 misst
genau das (Abklingzeit über der Frequenz, Halterungen variiert, Vakuum), ist aber weiter gesperrt (HTTP 403 am
2026-11-30 über `pdxscholar…/viewcontent.cgi?article=2993`).

**Antwort in einem Satz:** Über die schon ausgewerteten Quellen hinaus gibt es nur die einsaitige Clavichord-Messung
(Messing, C4: τ 0,27–0,36 s, T60 ≈ 2–2,5 s, ohne Teiltöne); eine Tabelle je Teilton fehlt weiterhin.

---

## 4. Luftdämpfung dünner Drähte

| Quelle | Stelle | Inhalt | Marke |
|---|---|---|---|
| Thwaites & Fletcher 1981 | S. 1479 | Luftverlust für Clavichord-C4 „easily calculated from the work of Stokes“: Abklingzeit ≈ 3,6 s, „not an important loss mechanism in this case“ | [wörtlich, am Seitenbild geprüft]; gerechnet |
| Sankey 1999 | Literaturliste | Fletcher & Rossing: „There is an error in the viscosity damping equation in both their 1st and 2nd edition (a different error in each).“ | [wörtlich] (HTML); nicht nachgeprüft, welcher Fehler gemeint ist |
| Simmons 1974 (Abstract, S203) | – | „Energy losses to sound radiation and viscous damping greatly exceed all other modes of energy loss from the wire.“ | [wörtlich] (aus S203) |

**Nicht gefunden:** eine Messung der Luftdämpfung an Metalldraht 0,18–0,7 mm gegen Stokes. Gesucht wurde mit der
Websuche „air damping vibrating thin wire measured decay pressure dependence compared Stokes theory …“. Der einzige
passende Treffer, eine MSU-Dissertation über ein schwingendes, gespanntes Filament mit Vakuumvergleich
(`d.lib.msu.edu/etd/8443`), war gesperrt (HTTP 403). Die Anpassung von Woodhouse & Lynch-Aird 2019 (Zuschlag d + 0,2)
ist in S202 schon geprüft.

**Antwort in einem Satz:** Für Metalldraht im Cembalobereich wurde keine Messung der Luftdämpfung gefunden; die
Quellen rechnen sie nur nach Stokes.

---

## 5. Ladeliste freier Einzeltonaufnahmen (nichts geladen)

Sammlung: **Versilian Community Sample Library (VCSL)**, Lizenz laut Projektseite: „This collection is under a
**Creative Commons 0** (zero) license“ [wörtlich] (`abrufe/versilian_vcsl.html`, 2026-11-30). Dateien laut
GitHub-Baum `sgossner/VCSL`, Zweig `master` (`abrufe/gh_vcsl_baum.json`, Auswertung `vcsl_liste.py`). Welche
Instrumente, Mensuren und Drähte dahinter stehen, sagt die Quelle nicht.

| Ordner (`Chordophones/Zithers/…`) | Dateien | Größe | Beispiel | wozu |
|---|---|---|---|---|
| `Harpsichord, Flemish/Sustains/Low` | 28 | 65,8 MB | `HarpsiRH_Low_Far_A#0_rr1.wav` | Ausklingen je Teilton, flämisch, unteres Register |
| `Harpsichord, Flemish/Sustains/High` | 26 | 45,6 MB | `HarpsiRH_High_Far_A#1_rr1.wav` | dto., oberes Register |
| `Harpsichord, French/Sustains` | 30 | 87,8 MB | `Harpsi2_Normal_A#0_rr1_Main.wav` | französisch |
| `Harpsichord, Italian/Sustains/stop1` | 32 | 62,5 MB | `Harpsichord_stop1_A#0_1.wav` | italienisch |
| `Harpsichord, English/Sustains/Normal` und `/Lute` | 28 + 28 | 54,4 + 27,6 MB | `ZuckermannKitHarpsi_Normal_Sus_A#0_rr1.wav` | Zuckermann-Bausatz; mit **Lautenzug** (vgl. S202/S203) |
| `Harpsichord, Unk/Sustains` | 61 | 150,5 MB | `Harpsi4_Sus_Main_A#0_rr1.wav` | unbekanntes Instrument, dichtestes Raster |

Ob die Aufnahmen bis zum Verklingen reichen und ob die Dämpfer gehoben waren, wurde nicht geprüft (keine Datei
geladen). Die `Releases`-Ordner (Loslassgeräusch) sind nicht aufgeführt.

---

## 6. Ergebnis: Welcher Verlustfaktor gehört an Messing, welcher an Eisen?

Gemeint ist der Biegeverlust η_E des Werkstoffs, also die Größe, die LumiViz mit 0,001 ansetzt.

- **Messing (rot und gelb):** η_E ist **frequenzabhängig**: η_E(f) = φ₀ + Δ·(f/f_r)/(1+(f/f_r)²). Δ ≈ 3,8–4,0·10⁻³
  (Spitze ≈ 1,9–2,0·10⁻³). Für die Taskin-Bassdrähte liegt f_r bei ≈ 270–710 Hz (0,62–0,34 mm), nach Heptonstalls
  Befund an dünnem Draht eher bis halb so hoch. φ₀ für Messing ist **nicht belegt** (Stahl: 0,6–1,9·10⁻⁴). Über
  Teilton 1–20 der Töne G1–H2 liegt η_E zwischen ≈ 0,6·10⁻³ (Grundton) und ≈ 2·10⁻³ (Teiltöne um 300–700 Hz)
  [eigene Rechnung]. **η = 0,001 liegt damit bis Faktor 2 zu tief** (an den Teiltönen nahe der Spitze), am Grundton
  bis ≈ 1,8-mal zu hoch (η_TE 0,56–0,83·10⁻³ ohne das unbekannte φ₀), an Teilton 20 etwa richtig (0,87–1,1·10⁻³).
- **Eisen:** η_E ist ebenfalls **frequenzabhängig**: Δ ≈ 1,6·10⁻³ (mit E 190 GPa ≈ 1,8·10⁻³), Spitze ≈ 0,8–0,9·10⁻³
  bei f_r ≈ 240–620 Hz (κ 49) oder 390–1000 Hz (κ 80, Annahme), dazu φ₀ ≈ 1–2·10⁻⁴, wenn es wie Stahl-Musikdraht
  ist. Historisches Eisen soll mehr dämpfen (Birkett & Poletti, ohne Zahl). Am Grundton der Eisentöne (156–1400 Hz)
  ergibt das ≈ 0,7–1,0·10⁻³ (η_TE 0,59–0,79·10⁻³ plus φ₀ 1–2·10⁻⁴), an Teilton 20 ≈ 1,3–3,2·10⁻⁴ [eigene Rechnung].
  Die Messung an Stahl-Musikdraht stützt das: ≈ 2,1·10⁻⁴ bei 3 kHz, 197 µm (Heptonstall Abb. 5). **η = 0,001 liegt
  am Grundton nahe** (bis ≈ 1,5-mal zu hoch), **an den hohen Teiltönen 3- bis 8-mal zu hoch**.
- **Konstant oder je Frequenz?** Je Frequenz. Ein konstanter Wert widerspricht beiden Messreihen an Stahldraht
  (Debye-Spitze mit Faktor 4–6 zwischen Spitze und Flanke, Heptonstall Abb. 5–7). Der fachlich belegte Ansatz ist
  Zener plus konstantes φ₀, wie in Heptonstall Gl. (7) und Cagnoli u. a. (über Brif Gl. 23).
- **Wie viel das für das Ausklingen ausmacht** [eigene Rechnung, Größenordnung]: η_E wirkt nur über den Biegeanteil.
  Mit n²B allein ist es vernachlässigbar (S202). Mit dem Endterm 2a/L einer eingespannten Saite (§1.3) erreicht der
  Biegeverlust ≈ 1·10⁻⁶ bis 2·10⁻⁵. An den tiefen Teiltönen sind das wenige Prozent des Luftverlusts, und die Wahl
  von η_E verschiebt T60 dort kaum. Am stärksten wirkt sie an den **hohen Teiltönen der Eisensaiten**. Beispiel E4,
  Teilton 20 (≈ 6,6 kHz): D_20 = 1,2·10⁻² ergibt mit 0,001 einen Biegeverlust von ≈ 1,2·10⁻⁵, mit Zener + φ₀
  (≈ 2,4·10⁻⁴) nur ≈ 0,3·10⁻⁵. Bei einer Luft von grob 5·10⁻⁵ (Größenordnung aus S202, nicht für diesen Fall
  gerechnet) sind das ≈ 15 % Unterschied im T60 dieses Teiltons. Mit n²B allein (ohne 2a/L, 8,7·10⁻³ von
1,2·10⁻²) sind es ≈ 3/4 davon.

---

## 7. Abgelegte Dateien

Unter `abrufe/` (Zeilen in `abrufe/INDEX.md`, von `holen.py` geschrieben):

| Datei | Autor(en), Jahr, Titel wie auf der ersten Seite | URL |
|---|---|---|
| `arXiv1506.03778_CryoMusicWire.pdf` | A Heptonstall, M Waller, N A Robertson (arXiv 2015; LIGO P1400229): „Investigation of mechanical properties of cryogenically treated music wire“ | https://arxiv.org/pdf/1506.03778 |
| `LIGO_T1200418_SteelWireViolinModeQ.pdf` | Mark Barton, 28 August 2012: „LLO MC2 Violin Mode Q“, LIGO-T1200418-v1 | https://dcc-llo.ligo.org/public/0095/T1200418/001/T1200418-v1.pdf |
| `arXiv_physics9909015_MultiLoopPendulum.pdf` | Constantin Brif, 1999: „Optimization of thermal noise in multi-loop pendulum suspensions for use in interferometric gravitational-wave detectors“ | https://arxiv.org/pdf/physics/9909015 |
| `Karp_1986_InharmonicityStrungKeyboard.pdf` | C. Karp, Acustica 60 (1986), Research Notes: „The Inharmonicity of Strung Keyboard Instruments“ | https://loopholes.blog/wp-content/publications/Karp-Inharmonicity-1986.pdf |
| `Birkett_HistoricalSoftIronWire.pdf` | Stephen Birkett & Paul Poletti (o. J.): „Reproduction of Authentic Historical Soft Iron Wire for Musical Instruments“ | http://www.fortepianos.com/iron%20wire.pdf |
| `Scholl_StringingTheHarpsichord.pdf` | Klaus Scholl: „Stringing the Harpsichord — Some Physical Considerations“ (nur durchsucht; keine Verlustwerte) | https://www.vogel-scheer.de/images/pdf/Infos/Saiten-Scholl-StringingTheHarpsichord-en.pdf |
| `Aurubis_PNA223_CuZn15.pdf`, `Aurubis_PNA226_CuZn30.pdf` | Aurubis Stolberg, Werkstoff-Datenblätter CuZn15 / CuZn30 | aurubis.com (vollständige URL in INDEX.md) |
| `sankey_energy.html`, `caltech_Dawid1997_landing.html`, `pdxscholar_etd1993.html`, `versilian_vcsl.html`, `gh_vcsl_baum.json`, `syr_phy_etd99_Huang1996.html` (0 Bytes) | Webseiten und Landeseiten | siehe INDEX.md |

Seitenbilder unter `seiten/`; Skripte `holen.py`, `zener.py`, `vcsl_liste.py`; Textauszüge `*.txt`.
Thwaites & Fletcher 1981 liegt schon unter `cmake\quellen\gezupfte-saite\`.

---

## 8. Nicht geliefert, und was die LumiViz-Sitzung selbst prüfen muss

**Verlangt und nicht geliefert:**
- Messwerte des inneren Verlusts für Messing und für Eisen, historisch oder nachgebaut (Rose, Vogel, P-Draht). Nur
  Stahl-Musikdraht ist gemessen; Messing und Eisen sind nur gerechnet.
- Valette 1995, Cuesta & Valette: kein freier Volltext gefunden; deshalb auch keine Parameter des Modells von Valette.
- Gemessene Dichte historischer Drähte (Goodway & Savage / Coulomb nicht geöffnet).
- T60 je Teilton 1–20 über mehrere Lagen; Monochord-Messungen; eine Luftdämpfungsmessung im Bereich 0,18–0,7 mm.

**Für die LumiViz-Sitzung zum Nachprüfen:**
1. Ob der Biegeanteil in LumiViz den Endterm **2a/L** enthält oder nur n²B (Z5, §1.3). Bei eingespannten Enden ist
   2a/L am Grundton 100- bis 300-mal größer.
2. Ob die Freigabe für die Zotero-Kopie von Goodway & Savage 1992 erteilt wird (Dichte, Steifigkeit,
   Torsionsdämpfung der Vater-Drähte).
3. Simmons 1974: 403 für Skriptabrufe. Ob die Datei von Hand im Browser ladbar ist, kann nur Patrik prüfen. Sie ist
   die einzige gefundene Messung an Cembalodrähten (Eisen, Stahl, Messing, Bronze; 20 Hz – 12 kHz; Vakuum).
4. Den Zugterm (α − σβ/Y)² aus Z4 für gespannten Draht: Dafür fehlt β = (1/E) dE/dT aus einer gelesenen Quelle.
5. Die Wärmeleitfähigkeit für historisches Eisen (hier 49 W/mK vom Stahl-Musikdraht, 80 als Annahme).
