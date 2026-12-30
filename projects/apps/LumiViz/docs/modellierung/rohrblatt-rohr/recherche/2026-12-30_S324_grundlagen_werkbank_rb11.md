> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-11-17_rb11_rohrblatt_grundlagen` (gestellt in LumiViz S202),
> Lauf vom 2026-11-19 (claude-opus-5-5).  
> **Unverändert abgelegt in S324** — nur dieser Kopf ist dazugekommen.  
> **Skripte, Seitenbilder, Abruflisten** liegen in der Werkbank unter `ergebnisse/2026-11-17_rb11_rohrblatt_grundlagen/`; die PDFs unter
> `…\cmake\quellen\rohrblatt-rohr\`, einige unter anderem Namen (`HERKUNFT.md` dort).  
> **Auswertung:** [Quellen und Lücken der Klasse 8](../2026-12-30_S324_quellen_und_luecken.md).
>
> **Gegengelesen in S324 (am Seitenbild, wo nichts anderes steht):**
>
> - **Gestimmt haben:** Debut u. a. 2005 Gl. 11–15, 17, 18, 25–27, Silva u. a. 2008 Gl. 5–9 (S. 3).
> - **Fehler in Gl. (16):** im Aufsatz steht der Bruch hoch −1, der Bericht und `rohr.py` rechnen den Kehrwert. An fünf Griffen
>   nachgerechnet: höchstens 0,6 Cent am Grundton, f₂/f₁ um höchstens 0,002. Die Aussagen bleiben; der Kern nimmt die richtige Form.
> - **Bohrung und Löcher verschoben:** der Bericht zieht die Löcher um 12 mm vor, lässt den vorderen Zylinder aber bei 89 mm. Mit
>   77 mm: +38 Cent mit allen Löchern zu, sonst höchstens 3 Cent. Den Versatz von rund −80 Cent erklärt das nicht.
> - **„Keine gemessenen Impedanzen“ gilt nur für Zahlen:** für Altsaxophon und Oboe gibt es Abbildungen (Kopf von rb01).
> - **Ursache am Altsaxophon zu eng gefasst:** auch ein echtes Alt hat am tiefen G♯ |Z₂| ≥ |Z₁| (Petersen u. a. 2020 Fig. 5). Mit dem
>   ganzen Satz „Blatt mit Lippe“ (Gaillard Tab. A7) startet an den Tasten 57–65 die richtige Mode, an 49 und 53 je nach
>   Blattfläche. Der Bericht hatte Dämpfung und Resonanz nur einzeln geändert.
> - Nachgerechnet mit [2026-12-30_S324_pruefung_rb11.py](../proben/2026-12-30_S324_pruefung_rb11.py) und
>   [2026-12-30_S324_schwellen_blatt_mit_lippe.py](../proben/2026-12-30_S324_schwellen_blatt_mit_lippe.py).

---

# Bericht — Rohrblatt-Rohr: Berechnungsgrundlage für Tonlöcher, Doppelrohrblatt, Mehrstabilität, Gitterabstrahlung, Rechenzeit (rb11)

- **Auftrag:** `auftraege/2026-11-17_rb11_rohrblatt_grundlagen.md` (Reihe `rohrblatt-rohr`, Voraussetzung rb01 — gelesen)
- **Datum:** 2026-11-19 · **Modell:** claude-opus-5-5 · **Lauf:** ein Durchgang, ohne Unteragenten
- **Reichweite:** 3 Websuchen (standard), 2 HAL-API-Abfragen, 1 arXiv-API-Abfrage (leere Antwort), 7 Ladeversuche:
  **2 PDFs neu geladen und gelesen** (Debut u. a. 2005, Silva u. a. 2008); 5 gescheitert (Guillemain 2004: HAL mit
  Bot-Abfrage „Anubis“ — nicht umgangen —, Springer und SpringerOpen liefern nur eine HTML-Seite; CORE 403; A. E. Brown,
  IOA: 404). Aus rb01 bzw. der Ablage erneut gelesen: Almeida u. a. 2007 (S. 2, 8, 10 am Bild), Petersen u. a. 2020
  (S. 11 am Bild, Treffersuche), OpenWInD-Oboenbeispiel (3 Textdateien). Im LumiViz-Repo gelesen: `Rohrblatt.hpp/.cpp`,
  `Vorgaben.cpp`, `gemeinsam/Rohr.cpp` (Luftwerte `Rohr.hpp` Z. 48–52), `ic/modell.md`, `ic/offen.md`, `README.md`.
  14 Seiten als Bild gelesen. **Kein Code gebaut, nichts im LumiViz-Repo verändert.**
- **Marken:** `[wörtlich]` am Ort gelesen (Seite; „Bild“ = am Seitenbild geprüft) · `[Werkzeug]` / `[nur Zusammenfassung]`
  · `[eigene Rechnung]` (Skript und Ausgabedatei genannt) · `[eigene Einschätzung]` · `[Vorlage]` = so steht es im Code
  der Vorlage (kein Beleg).
- **Rechnungen:** Python (numpy) in diesem Ordner, je Skript eine Ausgabedatei `<skript>_ausgabe.txt` (erzeugt mit
  `python laufe.py <skript>`). Luft wie die Vorlage: ρ = 1,2041 kg/m³, c = 343,2 m/s, Wandverluste und Kettenmatrix
  wie `Rohr.cpp` (Kegel als Zylinderstufen ≤ 1 mm), damit Vorlage und Tonlochrechnung genau vergleichbar sind.

---

## Antwort je Punkt in einem Satz

1. **Tonlöcher einzeln:** Die Matrix je Loch (offen/geschlossen) steht vollständig in Debut u. a. 2005 Gl. (8), (11)–(16),
   (25)–(27) mit der **vollständigen Klarinettengeometrie** (Bohrung + 24 Löcher, Tab. 3); damit gerechnet trifft die
   Kette die Duodezime auf 2,978–3,000 und zeigt, dass das echte Registerloch die Mode 1 **verstimmt (f₂/f₁ 2,18–2,53),
   nicht schwächt** (Spitze 87–131 MPa·s/m³ statt ×0,1); für Altsaxophon, Oboe und Fagott fehlt eine gemessene
   Lochgeometrie weiter (nur Petersens idealisierte Saxophon-Gitter und ein ungemessenes OpenWInD-Beispiel), und
   gemessene Impedanzen zum Vergleich hat rb01 für keines der vier Instrumente als Zahlen gefunden.
2. **Doppelrohrblatt:** Kennlinie nach Almeida u. a. 2007 Gl. (4) (elementar, p_M = k_s S₀) mit Abweichung durch den
   Druckrückgewinn in der Hülse (Gl. 13, C_P ≈ 0,8, Flussmaximum bei ¼–⅕ p_M); die Oboe der Vorlage spielt ab E5 „über
   eine Oktave zu tief“, weil sie dort **Mode 1** spielt, die wegen des Ersatzvolumens statt des fehlenden Kegels
   **unharmonisch** liegt (f₂/f₁ = 2,11–2,37 → −1296 … −1374 Cent, genau der Befund), und weil das Klarinettenblatt der
   Vorlage die Mode 1 trotz ×0,1 schon ab 3,2–4,2 kPa anfacht.
3. **Mehrstabilität der Saxophone:** Die lineare Schwelle nach Silva u. a. 2008 Gl. (7)–(9) reproduziert den Befund:
   beim Altsaxophon der Vorlage hat für die Noten **49–61** eine höhere Mode die **niedrigere Schwelle** (Abstand
   Δγ = 0,006–0,09, d. h. 0,05–0,7 kPa), ab 63 Mode 1; beim Sopran n66 Mode 2 vor Mode 1 (γ 0,330 gegen 0,362); Ursache
   (a) die Spitzen der Vorlagenbohrung (Altsax n51: |Z₂| = 70 > |Z₁| = 47 MPa·s/m³), (b) die Blattresonanz 1500 Hz mit
   q_r = 0,4 hebt Re D bei Mode 2 um 21 % (Sopran n66); q_r = 0,8 behebt (b), nicht (a).
4. **Abstrahlung über das Gitter:** Mit den Lochflüssen aus der Tonlochrechnung strahlt das Gitter in den Terzen um und
   über der Grenzfrequenz **+3 … +11 dB** (kohärent) bzw. **+2 … +5 dB** (Leistungssumme) mehr ab als das offene Ende der
   wirksamen Länge, wie die Vorlage rechnet; bis ≈ 400 Hz stimmen beide auf 0,1–0,8 dB (kohärent), zwischen 400 Hz und
   f_c auf −3,3 … +3,6 dB überein — die „rund 11 dB“ der Vorlage liegen am oberen Rand dieser Spanne.
5. **Rechenzeit:** Die Zeitschleife der Vorlage kostet nach Zählung rund 400 Gleitkommaoperationen je Abtastwert
   (≈ 19 MFLOP/s bei 48 kHz, unter 1 % eines Kerns); die gemessenen ≈ 5 % stammen nach Abschätzung überwiegend aus der
   Moden­suche je Griff beim Start (≈ 8000 Impedanzauswertungen × 240 Stufen) — **nicht gemessen**, muss die LumiViz-Sitzung
   getrennt messen; Tonlöcher einzeln verteuern nur diese Vorberechnung (+≈ 10 %), nicht die Schleife.

---

## 1. Tonlöcher einzeln — Gleichungen, Klarinette gerechnet

### 1a Gleichungen (Debut, Kergomard, Laloë 2005, arXiv physics/0309051v2)

| Nr. | Gleichung | Quelle (Seite) | Marke |
|---|---|---|---|
| T1 | Loch als Kettenmatrix: (A B; C D) = 1/(1 − Y_s Z_a/4) · (1 + Y_s Z_a/4, Z_a; Y_s, 1 + Y_s Z_a/4) (Gl. 8); Z_a Reihen-, Y_s Parallelglied | S. 10 | [wörtlich, Bild] |
| T2 | offen: Z_a = jωρ ℓ_a^(o)/S (Gl. 11); Z_s = Y_s⁻¹ = j ρc/S_h (tan[k(h + h_m + h_r)] + jkh_s) (Gl. 12) | S. 11 | [wörtlich, Bild] |
| T3 | ℓ_a^(o) = −rδ²[1,78 tanh(1,84(h + h_m)/r) + 0,940 + 0,540δ + 0,285δ²]⁻¹ (13); h_m = rδ/8·(1 + 0,207δ³) (14); h_s = r(0,82 − 0,193δ − 1,09δ² + 1,27δ³ − 0,71δ⁴) (15); h_r = 0,82r·(1 + (0,77kr)²)/(1 + 0,77kr) (16); δ = r/R | S. 11 | [wörtlich, Bild] |
| T4 | Niederfrequent: Z_s = j ρc/S_h · k h′, h′ = h + h_m + h_s + h_r (Gl. 17, 18) | S. 11 | [wörtlich, Bild] |
| T5 | geschlossen: Z_s = ρc/S_h [−j cot k(h + h_m) + jkh_s] (25); Z_a = jωρ ℓ_a^(c)/S (26); ℓ_a^(c) wie (13) mit coth statt tanh (27) | S. 14 | [wörtlich, Bild] |
| T6 | Quelle der Lochformeln laut Debut: Ref. [17] (Dalmont u. a.) und [19], Korrektur [20] für h_s | S. 11 | [wörtlich, Bild] — Originale **nicht gelesen** |

**Lesart von Gl. (12)** [eigene Einschätzung]: „+ jkh_s“ in der Klammer macht den Term nach dem Vorfaktor j reell
(−kh_s·ρc/S_h), im Widerspruch zu Gl. (17)/(18), wo h_s als **Länge** zu h′ addiert wird. Gerechnet ist darum
Z_s = j ρc/S_h (tan k(h + h_m + h_r) + kh_s); am Original von Dalmont u. a. (Debut Ref. [17]) zu prüfen.
**Zugefügt** (nicht aus Debut): der Abstrahlwiderstand des offenen Lochs ρc/S_h·(kb)²/4 (Annahme, ungeflanscht) und keine
Wandverluste im Kamin. Keine gegenseitige Kopplung der Löcher, keine Klappen über den Löchern.

### 1b Geometrie Klarinette (Debut Tab. 3, S. 22, [wörtlich, Bild])

Bohrung „position/diameter (mm)“: 0/0 · 89/14,8 · 117,5/14,6 · 117,5/15,6 · 152,5/14,5 · 492,5/14,5 · 526/15,1 ·
565/16,9 · 578,2/18,4 · 598/22,2 · 664/60 — **dieselbe Tabelle, die `Vorgaben.cpp` als „nur Bericht“ führt; jetzt am
Original bestätigt**. Löcher Nr. 1–24 mit ℓ (mm ab Blattspitze), r, h (mm), z. B. Nr. 24 (Registerloch) 152,7 / 1,4 /
13,0; Nr. 1 543,7 / 5,8 / 4,4 (alle 24 Zeilen in `teil1_klarinette.py`, Liste `TAB3`). Tabellenunterschrift
[wörtlich, Bild]: „For the input impedance measurements the mouthpiece is replaced by a cylindrical tube of length 77 mm.
For the comparison with computations, a position correction of about −12 mm is introduced for the tone hole locations.“
— gerechnet mit −12 mm. Die Bohrung vor 89 mm ist wie in der Vorlage ein Zylinder 14,8 mm (das Mundstück fehlt in der
Quelle).

### 1c Ergebnis Klarinette (`teil1_klarinette.py` → `teil1_klarinette_ausgabe.txt`) [eigene Rechnung]

Griff k = Löcher 1 … k offen, übrige zu (**vereinfachter Griff**, keine echte Grifftabelle — Annahme); Raster 1 Hz,
Spitze parabolisch verfeinert. Auszug:

| Griff | f₁ (Hz) | nächste Note / Cent | f₂/f₁ | f₃/f₁ | \|Z₁\| (MPa·s/m³) | Moden < 6 kHz mit Q ≥ 5: Löcher / Vorlage |
|---|---|---|---|---|---|---|
| 0 (alle zu) | 139,5 | C♯3 +11 | 2,978 | 4,924 | 84,5 | 24 / 24 |
| 3 | 174,1 | F3 −5 | 2,996 | 4,994 | 94,2 | 21 / 5 |
| 5 | 196,2 | G3 +2 | 2,997 | 5,003 | 101,1 | 21 / 4 |
| 11 | 261,4 | C4 −1 | 2,992 | 4,925 | 118,3 | 21 / 3 |
| 19 | 348,7 | F4 −3 | 2,997 | 4,887 | 137,8 | 22 / 2 |
| 0 + Registerloch | 193,5 | — | **2,181** | 3,554 | 86,7 (Mode 2: 58,7) | 24 / 4 |
| 4 + Registerloch | 236,8 | — | **2,332** | 3,921 | 109,6 (59,5) | 22 / 3 |
| 10 + Registerloch | 290,0 | — | **2,525** | 4,220 | 130,9 (62,5) | 22 / 3 |

- **Tonhöhe:** Der tiefste Griff liegt mit 139,5 Hz 89 Cent unter D3 (146,8 Hz, klingend tiefster Ton); die Schritte von
  Griff zu Griff sind halbtonartig, einzelne Sprünge (Griff 7/8: Löcher 7 und 8 liegen 4,7 mm auseinander) zeigen, dass
  „1 … k offen“ nicht die wirklichen Griffe sind. Der Versatz von ≈ −80 Cent ist **nicht aufgelöst** (Kandidaten:
  Mundstück als 89-mm-Zylinder, 20 °C, ohne Blatt-Ersatzlänge) [eigene Einschätzung].
- **Duodezime:** ohne Registerloch f₂/f₁ = 2,978–3,000 (19 von 20 Zeilen ≥ 2,988) — die Vorlage stimmt hier mit
  wirksamer Länge; mit Tonlöchern ergibt sich die Stimmung aus der Geometrie.
- **Registerloch:** Mode 1 bleibt **so stark wie ohne Loch** (86,7 gegen 84,7 MPa·s/m³ bei Griff 0), sie wandert nur
  nach oben (f₂/f₁ 2,18–2,53, also nicht mehr harmonisch zur Clarion-Note). Die Vorlage bildet das als Spitze ×0,1 ab.
- **Spitzen über der Gittergrenze** (Griff 5, `teil1_klarinette_ausgabe.txt` unten): Löcher 1357 / 1742 / 2118 Hz mit
  35,7 / 26,2 / 16,3 MPa·s/m³ und Q 63–88; Vorlage (Gitter 1500 Hz, x⁸) dort 5,6 / 2,6 / 2,8 MPa·s/m³ mit Q 0,4–13. Die
  Vorlage dämpft also ab ≈ 1,4 kHz um 15–20 dB stärker als die Lochkette.

**Gittergrenze je Zelle** (`teil4b_grenzfrequenz.py`, Petersen 2020 Gl. 22 mit h_e = h + h_m + h_s + 0,82b) [eigene
Rechnung]: Klarinette Löcher 1–12: 1215–2485 Hz (Löcher 1–6: 1636–2390 Hz); Probe am Saxophon-Gitter von Petersen
Resonator 1: 723–869 Hz gegen die dort angegebenen f_c^G = 750 Hz — die Formel mit diesen Korrekturen trifft also.
Für die Klarinette liegen die Zellen über den „1150 Hz to 1450 Hz“ aus rb01 (Petersen 2020 S. 7) — vermutlich weil
Debuts Tabelle keine Klappen über den Löchern kennt (eine Klappe verlängert h_e) [eigene Einschätzung].

### 1d Schwelle mit echtem Registerloch (`teil1b_register.py`) [eigene Rechnung]

Blatt der Vorlage; Schwelle γ = P/p_M (p_M = 8 kPa) je Mode, Ziel Mode 2:

| Griff + Registerloch | Löcher, Z direkt: γ Mode 1 / 2 / 3 | Vorlage (ohne Loch, Mode 1 ×0,1): γ Mode 1 / 2 / 3 |
|---|---|---|
| 0 | **0,398** / 0,420 / 0,474 | 1,824 / **0,442** / 0,462 |
| 4 | **0,382** / 0,406 / 0,400 | 1,506 / 0,408 / **0,386** |
| 8 | 0,374 / 0,388 / **0,354** | 1,308 / 0,380 / **0,352** |

Mit dem echten Registerloch hat Mode 1 linear die **niedrigste** Schwelle; dass das Clarion trotzdem spricht, ist
nichtlinear (die verstimmte Mode 1 hat keine harmonischen Partner — Debut S. 5 nennt „good ‚impedance peak
cooperation‘ [14] ensures a stable sound emission“ [wörtlich, nur Textebene]). Die Vorlage erzwingt das Register linear
über ×0,1. Mode 3 nahe 0,9–1,1 kHz hat bei Griff 4/8 in beiden Fassungen die niedrigste Schwelle — die Blattresonanz
1500 Hz mit q_r = 0,4 hebt Re D dort an (Quietschneigung) [eigene Rechnung].

### 1e Altsaxophon, Oboe, Fagott

- **Altsaxophon:** keine gemessenen Löcher (rb01). Gerechnet mit Petersen 2020 Tab. A1 Resonator 1 (10 Löcher,
  [wörtlich, Bild S. 11]: a_in 6,25 mm, θ = 0,028, w_n/a_n/b_n/h_n z. B. Loch 1: 712,9/26,2/10,5/13,2 mm, „end 1188.0“):
  f₁ = 176,4 Hz gegen „f₁ = 177 Hz“ der Tabelle [eigene Rechnung, `teil4_abstrahlung_ausgabe.txt`]. Der Radius „395.2“
  in der Zeile „end“ ist ein Druckfehler (6,25 + 0,028·1188 = 39,5 mm) [eigene Rechnung]. Das ist **ein** idealisierter
  Griff („acoustically regular“), kein Instrument: die Quelle sagt [wörtlich, Bild] „they are necessarily different
  because the saxophone is not acoustically regular“.
- **Oboe:** nur das ungemessene OpenWInD-Beispiel (9 Löcher, Kamine je 5 mm, ohne Rohr). Gerechnet je Griff der
  Grifftabelle (`teil1c_oboe.py`): f₁ 270–615 Hz, f₂/f₁ 1,68–2,24 — ohne Rohr/Hülse unharmonisch, zur Prüfung des
  Verfahrens brauchbar, als Instrument nicht [eigene Rechnung/Einschätzung].
- **Fagott:** nicht rechenbar — nur 9 Löcher mit Kamin > 20 mm und ein Ersatzkegel (rb01); Gl. T5 deckt den langen
  geschlossenen Kamin ab (cot-Term, Resonanz bei k(h + h_m) = π/2).
- **Gegen gemessene Impedanzen:** nicht möglich — rb01 fand für keines der vier Instrumente Messkurven in Zahlen
  (Ernoult & Grothe, Petersen 2021 nur als Abbildung und ohne vollständige Geometrie).

## 2. Doppelrohrblatt (Oboe, Fagott)

### 2a Kennlinie und Parameter

| Nr. | Gleichung / Größe | Zahl | Quelle (Seite) | Marke |
|---|---|---|---|---|
| D1 | p_m + ½ρu_m² = p_r + ½ρu_r² (Gl. 2); q = S√(2(p_m − p_r)/ρ) (3) | — | Almeida u. a. 2007, S. 2 | [wörtlich, Bild] |
| D2 | elementar: q = (p_M − Δp_r)/k_s · √(2Δp_r/ρ) (4); p_M = k_s S₀; q̃ = (1 − p̃)p̃^{1/2} (7) | — | S. 2 | [wörtlich, Bild] |
| D3 | k_s = q_max⁻¹ (⅔ p_M)^{3/2} ρ^{−1/2} (12) | — | S. 8 | [wörtlich, Bild] |
| D4 | Hülse als Diffusor: p_in + ½ρ(q/S_in)² = p_out + ½ρ(q/S_out)² (13) | — | S. 8 | [wörtlich, Bild] |
| D5 | Lage des Flussmaximums | „usually situated between 1/4 p_M and 1/5 p_M“ (elementar 1/3) | S. 8 | [wörtlich, Bild] |
| D6 | Druckrückgewinn, Hülse | „C_P ≃ 0.8“; Kegelwinkel der Hülse „θ = 5.2°“; „L/d = 20“ | S. 10 | [wörtlich, Bild] |
| D7 | Gültigkeit | „Given the 7 cm of the mouthpiece and the 50 cm of a typical wavelength, this is questionable. Should the staple be considered as part of the resonator?“ | S. 10 | [wörtlich, Bild] |
| D8 | Oboe p_M / k_s / Fagott p_M / S₀ | 35 (27) kPa / 1,04·10¹⁰ (8,86·10⁹) / 17 kPa / Oboe ≈ 2, Fagott ≈ 7 mm² | rb01 (Almeida S. 7–8) | [wörtlich, Bild] dort |
| D9 | Resonanz und Dämpfung des Doppelrohrblatts | **nicht gefunden**; Fagott 700–1000 Hz (A. E. Brown, IOA) | Websuche | [nur Zusammenfassung] — PDF 404 |

**Abbildung auf die Vorlage** [eigene Rechnung]: Die Vorlage hat dieselbe elementare Form (q = w(H − y)√(2Δp/ρ),
statisch y = H·Δp/p_M); dimensionslos zählt A₀ = S₀√(2/(ρp_M)):

| Blatt | S₀ (mm²) | p_M (kPa) | A₀ (10⁻⁸ m³ s⁻¹ Pa⁻¹) | q_max = S₀·⅔·√(2p_M/(3ρ)) (l/s) | P bei Flussmaximum (kPa) |
|---|---|---|---|---|---|
| Vorlage (Klarinette übertragen) | 4,92 | 8 | 7,09 | 0,218 | 2,7 (⅓ p_M) |
| Oboe Almeida A1 | 2,0 | 33 | 1,42 | 0,18 | 11 (⅓) bzw. 6,6–8,3 (¼–⅕) |
| Oboe Almeida A2 (Fig. 13) | 3,37 | 35 | 2,32 | 0,31 | 11,7 bzw. 7,0–8,8 |
| Fagott Almeida | 7 | 17 | 6,92 | 0,58 | 5,7 bzw. 3,4–4,3 |

Gemessener Blasdruck (Fuks & Sundberg, rb01): Oboe pp 3,4–5,0 kPa, ff bis 11,8 kPa; Fagott pp 1,3–3,2 kPa. Mit dem
elementaren Modell liegt die Schwelle für eine verlustarme Mode bei ≈ ⅓ p_M; mit Almeidas p_M (ohne Lippe gemessen)
also 11–12 kPa für die Oboe, **über** dem gemessenen pp. Nachgerechnet mit den Moden der Vorlage (Teil 3, Blatt A1/A2):
Schwelle der Zielmode 11,5–15,7 kPa von B♭3 bis C♯6, bei E6 21,7–35,1 kPa [eigene Rechnung]. Entweder senkt die Lippe p_M im Spiel (aus pp ≈ 3,4–3,8 kPa und
γ ≈ ⅓ folgt p_M ≈ 10–11 kPa; mit dem Maximum bei ¼–⅕ p_M sogar 14–19 kPa) — oder das elementare Modell gilt nicht
[eigene Rechnung/Einschätzung]; welches, ist **nicht belegt**.

### 2b Warum die Oboe mit dem Klarinettenblatt ab E5 „über eine Oktave zu tief“ spielt

[eigene Rechnung, `teil3_schwellen_ausgabe.txt`, Abschnitt Oboe]

| Note | Ziel (Mode 2) Hz | Mode 1 Hz | f₂/f₁ | Mode 1 gegen Ziel | γ Mode 1 (×0,1) / Mode 2 (Ziel), Blatt Vorlage | dto. Almeida A2 |
|---|---|---|---|---|---|---|
| n76 E5 | 659,3 | 311,8 | 2,114 | **−1296 Cent** | 0,530 (4,2 kPa) / 0,318 (2,5 kPa) | 1,414 (49 kPa) / 0,342 (12,0 kPa) |
| n79 G5 | 784,0 | 363,2 | 2,159 | **−1332 Cent** | 0,476 (3,8 kPa) / 0,308 | 1,068 (37 kPa) / 0,330 |
| n82 A♯5 | 932,3 | 421,5 | 2,212 | **−1374 Cent** | 0,442 (3,5 kPa) / 0,300 | 0,872 (31 kPa) / 0,328 |
| n85 C♯6 | 1108,7 | 485,5 | 2,284 | −1430 Cent | 0,416 (3,3 kPa) / 0,302 | 0,746 (26 kPa) / 0,358 |
| n88 E6 | 1318,5 | 556,1 | 2,371 | −1495 Cent | 0,396 (3,2 kPa) / 0,358 | 0,658 (23 kPa) / 0,620 |

1. **„Über eine Oktave“** ist genau der Abstand Mode 1 → Ziel: die Vorlage stimmt die wirksame Länge so, dass Mode 2 die
   Note trifft; Mode 1 liegt dann nicht bei f/2, sondern bei f/2,11 … f/2,37. Spielt das Modell Mode 1, klingt es
   1296–1495 Cent tiefer — der Befund „ab E5 über eine Oktave zu tief“ (`offen.md`).
2. **Unharmonisch** sind die Moden, weil Rohr und Hülse (157 mm fehlender Kegel) als **Volumen** eingesetzt sind; das
   gilt nur für k·L ≪ 1, bei E5 ist k·L = 2π·659/343·0,157 = **1,9** [eigene Rechnung]. Almeida D7 stellt dasselbe für
   die 7 cm des Mundstücks fest. Ein vollständiger Kegel hätte f₂/f₁ = 2.
3. **Angefacht** wird Mode 1 trotz ×0,1, weil das Klarinettenblatt auf der engen Oboe (Z_c am Eingang ≈ 3,3·10⁷ Pa·s/m³
   bei r = 2 mm) mit A₀ = 7,1·10⁻⁸ fünfmal stärker koppelt als Almeidas Oboenrohr (1,4·10⁻⁸): Mode 1 wird ab γ = 0,40–0,53
   (3,2–4,2 kPa) instabil, also mitten im Blasbereich der Vorlage (bis 1,5 p_M = 12 kPa) und der Oboisten (3,4–11,8 kPa).
   Welche der dann zwei instabilen Moden gewinnt, sagt die lineare Rechnung nicht; die Vorlage zeigt Mode 1 [eigene
   Einschätzung]. Mit Almeidas Rohr (A2) liegt Mode 1 bei 23–49 kPa, außerhalb jedes gemessenen Blasdrucks.
4. Die Abweichung im unteren Register („−11 … −65 Cent“) ist hier **nicht** untersucht.

## 3. Mehrstabilität der Saxophone — Schwellen als Gleichung

### 3a Gleichung (Silva, Kergomard, Vergez [Gilbert] 2008, arXiv 0810.2870)

| Nr. | Gleichung | Seite | Marke |
|---|---|---|---|
| M1 | Blatt: ÿ + q_r ω_r ẏ + ω_r²(y − y₀) = (ω_r²/K)(p − P_m) (Gl. 1); Fluss u = W y √(2/ρ) √(P_m − p) (4) | S. 2 | [wörtlich, Bild] |
| M2 | θ = ω/ω_r, 𝒴_e = Z_c/𝒵_e, D(θ) = 1/(1 + j q_r θ − θ²) (5); γ = P_m/(K y₀), ζ = Z_c W √(2y₀/(Kρ)) (6) | S. 3 | [wörtlich, Bild] |
| M3 | 𝒴_e(θ) = ζ√γ {D(θ) − (1 − γ)/(2γ)} (7); Im 𝒴_e = ζ√γ Im D (8); Re 𝒴_e = ζ√γ (Re D − (1 − γ)/(2γ)) (9) | S. 3 | [wörtlich, Bild] |
| M4 | „the threshold observed experimentally by increasing the blowing pressure is the one having the minimum value of γ“ | S. 3 | [wörtlich, Bild] |
| M5 | stark gedämpftes Blatt: Vorzug für das tiefste Register; schwach gedämpft: höhere Register „the natural frequency of which being the closest to the reed resonance“ | S. 3 | [wörtlich, Bild] |

**Zusatz für die Vorlage** [Vorlage + eigene Rechnung]: die Vorlage rechnet den Fluss des Blatts S_r·ẏ mit
(S_r = m ω_r² H/p_M = 1,48·10⁻⁵ m²); linear kommt − jω (S_r H/p_M) D zur rechten Seite von (7) (absolut geschrieben, Z_c
kürzt sich). **Abweichung von Silva:** im Skript nur bis γ = 2, je Mode die Lösung der Im-Gleichung, die der Spitze am
nächsten liegt; Moden der Vorlage (16, Q < 5 entfernt, im Register Mode 1 ×0,1) als Summe von Resonanzen, nicht die
geschlossene Formel (2) des Zylinders. Raster γ 0,002.

### 3b Zahlen (`teil3_schwellen.py`, `teil3b_spitzen.py`) [eigene Rechnung]

Altsaxophon der Vorlage (Kegel 6,25 mm + 0,028·x, 1,05 m, Mundstück 9,1 cm³), **Blatt der Vorlage** (ω_r = 2π·1500, q_r
= 0,4, W = 12 mm, H = 0,41 mm, p_M = 8 kPa); γ je Mode, Ziel *:

| Note | γ Mode 1 | γ Mode 2 | γ Mode 3 | zuerst | Δγ (Ziel − beste andere) | in kPa |
|---|---|---|---|---|---|---|
| n49 | *0,514 | 0,428 | 0,424 | Mode 3 | +0,090 | +0,72 |
| n51 | *0,468 | 0,410 | 0,420 | Mode 2 | +0,058 | +0,46 |
| n55 | *0,420 | 0,392 | 0,424 | Mode 2 | +0,028 | +0,22 |
| n59 | *0,396 | 0,382 | 0,472 | Mode 2 | +0,014 | +0,11 |
| n61 | *0,384 | 0,378 | 0,618 | Mode 2 | +0,006 | +0,05 |
| n63 | *0,374 | 0,380 | — | Mode 1 | −0,006 | −0,05 |
| n65 | *0,366 | 0,392 | — | Mode 1 | −0,026 | −0,21 |
| n67 (Reg.) | — | *0,392 | 0,422 | Mode 2 | −0,030 | −0,24 |
| n76 (Reg.) | 1,176 | *0,376 | 1,110 | Mode 2 | −0,734 | −5,9 |

Alle 7 Noten 49–61 der Tabelle (gerechnet: 49, 51, 53, 55, 57, 59, 61) „falsch“, 63 und 65 richtig — deckt sich mit dem
Befund „51–61 überbläst“. Spitzen der Vorlagenbohrung (Altsax n51): 46,6 / **70,1** / 56,3 MPa·s/m³ (155,7 / 314,0 /
480,2 Hz); n57: 79,0 / 82,6; n63: 118,0 / 66,5 — die Reihenfolge der Schwellen folgt den Spitzen.

Varianten (gleiche Tabelle in der Ausgabedatei):

| Blatt | Noten mit falscher Mode zuerst (von 49, 51, …, 65) | Register (67–79) |
|---|---|---|
| Vorlage | 49–61 (7 von 9) | alle richtig |
| q_r = 0,8 (Lippe) | 49–57 (5 von 9) | alle richtig |
| Tenorblatt Tonetti 250 g (ω_r 9,59·10³ s⁻¹, q_r = 2ξ = 0,108, K = 1,54·10⁷ Pa/m) | 49–65 (9 von 9) | alle richtig |
| K_a Alt nach Nederveen 8,33·10⁶ (p_M = 3,4 kPa) | 49–61 (7 von 9) | alle richtig |

**Sopran n66** (Vorlage): γ Mode 1 = 0,362, Mode 2 = **0,330** (2,90 / 2,64 kPa) — Mode 2 zuerst, obwohl |Z₁| = 141,6 >
|Z₂| = 121,4 MPa·s/m³; Grund: Re D(θ = 787/1500) = 1,274 gegen Re D(370/1500) = 1,053 [eigene Rechnung]. Mit q_r = 0,8:
Mode 1 0,370 vor Mode 2 0,388 (Δ 0,14 kPa — weniger als ein Rasterschritt 2^{1/4} der Vorlage, passend zu „ein
Rasterpunkt“).

**Fenster:** Linear ist nur die **untere** Grenze (Schwelle) bestimmt. Oberhalb der Schwelle der nächsten Mode sind zwei
Moden instabil; welches Regime bleibt, ist nichtlinear (Silva S. 1 kündigt dafür Reihenentwicklungen nahe der Schwelle
an [wörtlich, nur Textebene]; Abschn. IV nicht gelesen). Als Maß für die Breite eignet sich Δγ zwischen Ziel und nächster Mode: im Grundregister der Vorlage
0,006–0,09 (0,05–0,7 kPa), im zweiten Register wegen ×0,1 0,03–0,73 [eigene Rechnung].

## 4. Abstrahlung über das Tonlochgitter (`teil4_abstrahlung.py`) [eigene Rechnung]

**Gleichung** (Annahme, nicht aus einer Quelle gelesen): Fernfeld in 1 m als Summe von Monopolen
p = jωρ/(4π)·(U_Ende + Σ U_offenes Loch), U je Loch = Flussdifferenz vor/hinter dem Loch aus der Kettenrechnung (T1),
ohne Laufzeitunterschiede und gegenseitige Kopplung („kohärent“); daneben die Leistungssumme √Σ|…|² (diffuses Feld).
Die Vorlage rechnet `abstrahlJeEingang` = jωρ/(4π)·U_Ende/p_in am offenen Ende der wirksamen Länge **ohne** Gitter
[Vorlage, Rohrblatt.cpp Z. 49–61, 113–117]. Verglichen wird H(f) = p_fern/p_Eingang in Terzbändern (Leistungsmittel).

| Terz (Hz) | Klar. Griff 5 (G3): koh. / Leist. − Vorlage (dB) | Klar. Griff 12 (C♯4) | Petersen Resonator 1 (f_c 750 Hz) |
|---|---|---|---|
| 250 | +0,6 / −3,2 | +0,3 / −5,7 | +0,4 / −6,8 |
| 630 | +1,1 / −2,9 | −3,3 / −9,5 | **+6,7** / −2,4 |
| 794 | +1,1 / −3,1 | +1,3 / −5,1 | **+10,9** / +2,1 |
| 1000 | +3,3 / −1,4 | +5,3 / −1,6 | +3,2 / +0,9 |
| 1587 | +2,3 / −1,5 | +6,4 / −2,2 | +0,3 / +0,5 |
| 2000 | **+5,4 / +3,9** | **+9,6 / +4,7** | −0,2 / −0,2 |
| 2520 | **+7,7 / +3,8** | +4,2 / +2,7 | −3,6 / −1,2 |
| 3175 | +2,7 / +4,5 | +0,4 / +2,0 | −7,2 / −1,5 |
| 5040 | +1,1 / +1,3 | −0,6 / +0,1 | −1,3 / +0,3 |

- Bis ≈ 400 Hz stimmen Vorlage und kohärente Lochsumme auf 0,1–0,8 dB (Massenerhaltung), zwischen 400 Hz und f_c auf
  −3,3 … +3,6 dB; die Leistungssumme liegt unten 3–7 dB tiefer (kohärent addieren sich die gleichphasigen Flüsse).
- Um und über der Gittergrenze (Klarinette hier 1,6–2,4 kHz, Resonator 1 0,72–0,87 kHz) strahlt das Gitter
  **+3 … +11 dB** (kohärent) bzw. **+2 … +5 dB** (Leistung) mehr ab; weit darüber nähern sich beide wieder (±1–7 dB).
  Die „rund 11 dB“ der Vorlage sind damit der obere Rand, gültig in einem Band von etwa einer Terz bis Oktave um f_c.
- Die Vorlage **mit** Gitterübergang im Abschluss (Spalte in der Ausgabedatei) läge noch 5–12 dB tiefer — gut, dass
  sie ihn für die Gewichte nicht benutzt.
- Nicht enthalten: Richtwirkung, Interferenz der Lochquellen (Laufwege), Abstrahlung des Bechers als Kolben, Klappen.

## 5. Rechenzeit je Stimme [eigene Rechnung, aus dem Code gezählt — nicht gemessen]

| Teil | je Abtastwert (Vorlage) | Gleitkommaop. |
|---|---|---|
| `RohrKern::nachher`, 16 Moden + Trakt: m_pol·(z + g·u) | 17 × ≈ 10 | ≈ 170 |
| `vorher` (Σ Re z) + `ausgang` (Σ Re g·z) | 16 × ≈ 5 | ≈ 80 |
| Blatt, 4 Teilschritte (Wurzel, Kräfte, Bahn, Zunge) | 4 × ≈ 30 | ≈ 120 |
| Rauschen, Hülle | — | ≈ 20 |
| **Summe** | | **≈ 400** → 19 MFLOP/s bei 48 kHz |

Bei skalar ≈ 1–3 GFLOP/s je Kern sind das **0,6–2 % Echtzeit**. Die Vorberechnung je Griff (`grifModen` +
Abstrahlgewichte): Raster 20–9000 Hz in 2 Hz = 4490 Auswertungen, je Mode Goldener Schnitt (≈ 32) und Halbwertsbreite
(≤ 2 × 92) ≈ 3460 für 16 Moden, Gewichte 48 → ≈ **8000 Impedanzauswertungen × 240 Zylinderstufen** (Klarinette D3:
Abschnitte 1 + 29 + 1 + 35 + 1 + 34 + 39 + 14 + 20 + 66) = 1,9·10⁶ Stufen mit komplexem cosh/sinh — bei ≈ 100 ns je Stufe
≈ 0,2 s, für einen Ton von 2 s ≈ 10 % [eigene Einschätzung, Größenordnung]. Die gemessenen ≈ 5 % (`modell.md` §4) sind
damit eher Vorberechnung als Schleife; **die LumiViz-Sitzung muss beides getrennt messen.**
Tonlöcher einzeln: +24 Lochmatrizen auf 240 Stufen ≈ +10 % Vorberechnung; die Schleife bleibt gleich, solange die Zahl
der Moden gleich bleibt (16). Mit den Lochmoden bis 6 kHz (21–24 mit Q ≥ 5, Teil 1c) +30–50 % in den Zeilen „nachher“ und
„ausgang“, Summe ≈ 520 statt 400.

---

## Parametertabelle je Instrument

| Instrument | Bohrung + Löcher | Blatt (Kennlinie) | Blattdynamik | Blasdruck (Fuks & Sundberg, rb01) | Gittergrenze |
|---|---|---|---|---|---|
| Klarinette | Debut Tab. 3: Bohrung 11 Punkte, 24 Löcher [wörtlich, Bild] | Vorlage: W·H = 4,92 mm², p_M 8 kPa [Vorlage, unbelegt] | Vorlage ω_r 2π·1500, q_r 0,4 (Silva 2007, nur Bericht); Blatt allein 1,5–2,4 kHz, Q 30–50 (Gaillard, rb01) | 2,3–6,4 kPa | Zellen 1,2–2,5 kHz (Debut, ohne Klappen) [eigene Rechnung]; 1,15–1,45 kHz (Petersen 2020, rb01) |
| Altsaxophon | Vorlage-Kegel; Löcher **fehlen**; idealisiert Petersen A1 (10 Löcher, f_c^G 750/1000 Hz) [wörtlich, Bild] | Vorlage; K_a 8,33·10⁶ N m⁻³ (Nederveen über Gaillard, rb01) | **nicht gefunden** (nur Tenor, Tonetti) | 1,6–6,0 kPa | 0,85–1,1 kHz (rb01) |
| Oboe | Vorlage: Kegel (Mamou-Mani Abb. 11) + Volumen; Löcher **fehlen** (OpenWInD ungemessen) | Almeida: p_M 27–35 kPa, S₀ 2–3,4 mm², k_s 0,89–1,04·10¹⁰ [wörtlich, Bild] | **nicht gefunden** | 3,4–11,8 kPa | **nicht gefunden** |
| Fagott | **fehlt** (9 Löcher, Ersatzkegel; rb01) | Almeida: p_M ≈ 17 kPa, S₀ ≈ 7 mm² [wörtlich, Bild, rb01] | 700–1000 Hz [nur Zusammenfassung] | 1,2–6,4 kPa | 400–600 Hz (rb01) |

## Zahlenbeispiele — Skripte und Ausgaben (alle in diesem Ordner)

| Skript | Ausgabe | Inhalt |
|---|---|---|
| `rohr.py` | — | Bausteine: Zylinder (wie `Rohr.cpp`), Lochmatrix (T1–T5), Abschluss, Flüsse je Loch, Moden, Schwellen (M3 + Blattfluss) |
| `teil1_klarinette.py` | `teil1_klarinette_ausgabe.txt` | Klarinette je Griff, Register, Spitzenlisten gegen Vorlage |
| `teil1b_register.py` | `teil1b_register_ausgabe.txt` | Schwellen mit echtem Registerloch |
| `teil1c_oboe.py` | `teil1c_oboe_ausgabe.txt` | OpenWInD-Oboe je Griff |
| `teil3_schwellen.py`, `teil3b_spitzen.py` | `…_ausgabe.txt` | Altsax, Sopran, Oboe: γ je Mode, vier bzw. drei Blätter; Spitzen |
| `teil4_abstrahlung.py`, `teil4b_grenzfrequenz.py` | `…_ausgabe.txt` | Abstrahlung Gitter gegen Vorlage; f_c je Zelle |
| `laufe.py`, `laden.py`, `hal_suche.py` | — | Starter mit Ausgabedatei; Laden mit INDEX; HAL-Suche |

Prüfungen der Rechnung: Petersen Resonator 1 f₁ 176,4 gegen 177 Hz und f_c je Zelle 723–869 gegen 750 Hz; Klarinette
ohne Registerloch f₃/f₁ ≈ 5 und f₂/f₁ ≈ 3; Vorlage ohne Gitter und Lochsumme unter f_c auf ±0,6 dB gleich.

## Annahmen, die bleiben

1. Gl. (12) Debut mit „+ kh_s“ gelesen (siehe 1a); Abstrahlwiderstand (kb)²/4 je Loch; keine Kaminverluste, keine
   Klappen, keine Kopplung der Löcher.
2. Griffe der Klarinette als „Löcher 1 … k offen“ — keine echte Grifftabelle (Debut nennt die Griffe nur als Notennamen
   in Abbildungen; nicht gesucht).
3. Monopolsumme ohne Laufwege für die Abstrahlung.
4. Lineare Schwelle sagt nur, welche Mode zuerst instabil wird; die Wahl des Regimes darüber ist nichtlinear.
5. Blattmasse 3,25 mg der Vorlage für den Blattfluss in allen Varianten; für das Doppelrohrblatt ω_r = 2π·1500, q_r = 0,4
   übernommen (kein Wert gefunden).
6. Die Mundstücke: Klarinette Zylinder 89 mm (Vorlage), Saxophone und Oboe Ersatzvolumen (Vorlage).

## Optionen für LumiViz (gegen alle Zielgrößen; keine Empfehlung nach Aufwand)

**A — Griff aus Tonlöchern (T1–T5), Moden je Griff vorberechnet (wie heute modal).**
Tonhöhe: folgt aus der Geometrie; die gestimmte wirksame Länge entfällt oder wird Feinstimmung; mit Debut-Geometrie und
vereinfachten Griffen −49 … +48 Cent um einen Versatz von ≈ −80 Cent — echte Griffe und Mundstück nötig für ±10 Cent.
Register: das Registerloch ergibt die Verstimmung der Mode 1 statt ×0,1; linear wird Mode 1 dann **zuerst** instabil
(Teil 1d) — ob das Clarion im Modell spricht, ist **nicht nachgerechnet** (Zeitbereich nötig). Spektrum: Gittergrenze je
Griff aus der Geometrie, Abstrahlung +2 … +11 dB um f_c (Teil 4), Spitzen über f_c bleiben mit Q 40–90 erhalten (keine
Q < 5-Regel nötig). Lautheit/Einschwingen: nicht nachgerechnet. Rechenzeit: Schleife gleich (16 Moden) oder ≈ +30 % (24
Moden), Vorberechnung +10 %. 48 kHz: unverändert. **Daten:** vollständig nur für die Klarinette.

**B — Heutiges Verfahren mit belegten Werten je Instrument** (f_c Fagott 400–600, Altsax 850–1100, Klarinette 1150–1450
Hz aus rb01; Gewichte der Abstrahlung mit einem Zuschlag um f_c).
Tonhöhe wie heute (gestimmt); Register weiter ×0,1 (linear robust, Teil 3: Register alle richtig); Spektrum: Übergang
x⁸ und Zuschlag ohne Quelle; Oboe-Fehler bleibt (Volumen). Rechenzeit wie heute. Zahlen gegen die Zielgrößen
**nicht nachgerechnet** außer Teil 3/4.

**C — Oboe/Fagott: Rohr und Hülse als Teil der Bohrung** (Almeida D7) statt Ersatzvolumen; Blatt nach Almeida (S₀, p_M),
p_M im Spiel aus dem Blasdruck. Tonhöhe: f₂/f₁ des vollständigen Kegels → 2 (heute 2,11–2,37, Fehler 1296–1495 Cent im
Register); Schwelle der Zielmode mit Almeidas p_M 11,5–15,7 kPa (bis C♯6) über dem gemessenen pp (3,4–5,0 kPa) — braucht p_M aus
dem Spiel oder den Lippeneinfluss. **Daten fehlen:** Maße von Rohr und Hülse (nur θ = 5,2°, L/d = 20, „7 cm“).

**D — Saxophone: Ursache der Mehrstabilität beheben.** D1 Lippendämpfung q_r = 0,8: behebt Sopran n66 und Altsax 59–61,
nicht 49–57 (Teil 3). D2 gemessenes Blatt (Tonetti, Tenor): linear schlechter (alle tiefen Noten falsch). D3 gemessene
Bohrung/Impedanz je Griff des Altsaxophons (Spitzenhöhen bestimmen die Reihenfolge): **nicht nachrechenbar**, Daten
fehlen. [eigene Einschätzung: Nach Teil 3b liegt die Ursache bei 49–57 in den Spitzen der Vorlagenbohrung (|Z₂| > |Z₁|);
ob ein echtes Altsaxophon dort dieselbe Reihenfolge hat, entscheidet zwischen D1 und D3 — erst messen bzw. Daten
beschaffen.]

## Was die LumiViz-Sitzung prüfen muss

1. Debut Gl. (12): Vorzeichen/Faktor von h_s am Original Dalmont u. a. (Debut Ref. [17]).
2. Den Versatz ≈ −80 Cent der Klarinette (Mundstück, Temperatur, Blatt-Ersatzlänge) und echte Griffe.
3. Die Rechenzeit getrennt messen: Vorberechnung (`grifModen`, Gewichte) gegen Zeitschleife.
4. Ob das Clarion mit echtem Registerloch (Option A) im Zeitbereich spricht.
5. Ob echte Altsaxophone im tiefen Register |Z₂| > |Z₁| haben (gemessene Impedanzen, etwa die Sammlung von Chen, Smith,
   Wolfe — in diesem Lauf nicht gesucht).
6. Den Schluss „Oboe spielt Mode 1“ am Modell (Spielfrequenz der Vorlage gegen 311,8 / 363,2 / 421,5 Hz).
7. `abrufe/Guillemain_2004_Doppelrohrblatt_Synthese.pdf` ist **kein PDF**, sondern eine HTML-Seite von 3038 Bytes
   (Springer); `abrufe/INDEX.md` führt auch die gescheiterten Abrufe (Silva zuerst als HAL-Bot-Seite 12 523 Bytes, dann
   ersetzt durch das arXiv-PDF).

## Nicht gefunden

- Resonanz und Dämpfung eines Doppelrohrblatts (Oboe, Fagott) — Websuche, Almeida 2002/2007 (Treffersuche „Hz“ in rb01);
  A. E. Brown (IOA) 404.
- Guillemain 2004 (Doppelrohrblatt-Synthese, Rechenzeit) — HAL mit Bot-Abfrage, Springer/SpringerOpen nur HTML, CORE 403.
- Vergez u. a. 2003 (Verluste im Ansatz, Doppelrohrblatt) — HAL hal-00088314/hal-01105844 **ohne Datei**.
- Keefe 1982/1990, Dalmont u. a. 2002 im Original (nicht gesucht; Formeln über Debut).
- Lochgeometrie Altsaxophon, Oboe, Fagott (rb01 und dieser Lauf).
- Gemessene Eingangsimpedanzen in Zahlen für die vier Instrumente.

## Gelesene Dokumente (Regel 12)

| Autor(en), Jahr, Titel (erste Seite) | URL | Datei | erste Seite geprüft |
|---|---|---|---|
| V. Debut, J. Kergomard, F. Laloë: „Analysis and optimisation of the tuning of the twelfths for a clarinet resonator“, arXiv:physics/0309051v2, 30 Jun 2004 (Applied Acoustics 2005) | https://arxiv.org/pdf/physics/0309051 | `abrufe/Debut_Kergomard_Laloe_2005_Klarinette_Duodezimen.pdf` | ja (Textebene `kopf_debut.txt`); S. 10, 11, 14, 22 am Bild |
| F. Silva, J. Kergomard, C. Vergez (J. Gilbert laut Adressen): „Interaction of reed and acoustic resonator in clarinet-like systems“, arXiv 0810.2870 (2008) | https://arxiv.org/pdf/0810.2870 | `abrufe/Silva_Kergomard_Vergez_Gilbert_2008_Blatt_Resonator.pdf` | ja (Textebene `kopf_silva.txt`); S. 2–3 am Bild |
| A. Almeida, C. Vergez, R. Caussé: „Quasi-static non-linear characteristics of double-reed instruments“ (2007) — aus rb01 | https://arxiv.org/pdf/physics/0607011 | `…/2026-11-17_rb01_rohrblatt_quellen/abrufe/Almeida_Vergez_Causse_2007_Doppelrohrblatt_Kennlinie.pdf` | S. 2, 8, 10 am Bild |
| E. Petersen, T. Colinot, J. Kergomard, P. Guillemain: „On the tonehole lattice cutoff frequency of conical resonators: applications to the saxophone“, Acta Acustica 2020, 4, 13 (Zitierzeile S. 11) | lokal | `…\cmake\quellen\rohrblatt-rohr\Petersen_et_al_2020_ActaAcustica_4_13_Saxophon.pdf` | S. 11 am Bild |
| OpenWInD, `examples/frequential/Oboe_instrument.txt`, `Oboe_holes.txt`, `Oboe_fingering_chart.txt` (GPL v3) — aus rb01 | GitLab Inria (rb01) | `…/rb01…/abrufe/openwind/` | gelesen |
| HAL-API-Antworten | api.archives-ouvertes.fr | `abrufe/hal_doppelrohr.json`, `abrufe/hal_schwelle.json` | — |

Ladeliste: keine neuen Aufnahmen oder großen Dateien. Seitenbilder unter `seiten/`.
