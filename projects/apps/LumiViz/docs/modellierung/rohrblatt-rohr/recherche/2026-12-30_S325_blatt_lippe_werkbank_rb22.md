> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-30_rb22_blatt_lippe_blasdruck` (gestellt in LumiViz S324),
> Lauf vom 2026-12-30 (claude-opus-5-5).  
> **Unverändert abgelegt in S325** — nur dieser Kopf ist dazugekommen.  
> **Skripte, Seitenbilder, Abruflisten** liegen in der Werkbank unter `ergebnisse/2026-12-30_rb22_blatt_lippe_blasdruck/`; die PDFs unter
> `…\cmake\quellen\rohrblatt-rohr\` (`HERKUNFT.md` dort).  
> **Auswertung:** [Quellen und Lücken der Klasse 8](../2026-12-30_S324_quellen_und_luecken.md).
>
> **Gegengelesen in S325 (am Seitenbild, wo nichts anderes steht):**
>
> - **Gestimmt haben:** Muñoz Arancón 2017 Gl. 2.3, Tab. 2.1, 2.3 bis 2.6, 4.1, 4.2, Colinot 2020 S. 13, Ukshini & Dirckx 2023 Tab. 2 und
>   Fig. 7, Carral u. a. 2011 S. 8. Die Rechnung zu ζ bei Colinot (0,20 statt 0,58) stimmt.
> - **Schließdruck zu weit gefolgert:** die 7,8 kPa aus der *piano*-Zeile sind eine Fortsetzung über die Messung hinaus. Fig. 2.5b zeigt,
>   dass das Blatt im *piano* bei 48 hPa noch 0,11 mm offen ist. **Gemessen** schließt es im *mf* bei rund 40 hPa (Fig. 2.5c), bei zwei
>   weiteren Spielern bei rund 45 bis 60 hPa (Fig. 3.18, abgelesen). Der Weg K·H + k_c·y_c² gibt für *mf* 4,0 kPa mit H = 0,64 mm.
>   Gegen 7,35 kPa (Doc & Vergez 2015) bleibt also ein Unterschied, er heißt aber anderes Mundstück und andere Lippe, nicht Rechenfehler.
> - **Blasdruck am Zylinder falsch zusammengefasst:** Fig. 4.11 gibt p / mp / mf / f bei rund 19 / 25 / 31 / 36 hPa (abgelesen), nicht
>   „25–40 hPa“.
> - **Petiot Abb. 2:** Einheit hPa bestätigt. Die Werte des Berichts sind die Spitzen am Tonbeginn; gehalten sind es rund
>   33 / 36 / 35 / 40 / 38 / 37 / 29 hPa (±3). Es ist ein Beispiel aus 20 Blättern und zwei Spielern.
> - **Lippenkraft (Ukshini Fig. 7):** C♯4 am Spirit im Median rund 9 N, nicht 5 N; 5 N gilt für S80 und Concept. Im zweiten Register braucht
>   der künstliche Mund **weniger** Kraft als bei C♯4. Bei Guillemain u. a. 2010 drückt der Spieler dort im Mittel stärker.
> - **Nicht ausgewertet, Guillemain u. a. 2010 S. 10 (Textebene):** bei hohem Lippendruck gehört die erste Schwelle zum zweiten
>   Register; im ersten Register lässt der Spieler die Lippe vor jedem Ton fast ganz los. Das ist die Spielregel zu L6.
> - Nachgerechnet mit [2026-12-30_S325_schwellen_schliessdruck.py](../proben/2026-12-30_S325_schwellen_schliessdruck.py).

---

# Bericht rb22 — Blatt unter der Lippe, Oboenrohrblatt, Blasdruck an Sopran und Tenor

- **Auftrag:** `auftraege/2026-12-30_rb22_blatt_lippe_blasdruck.md` (Reihe `rohrblatt-rohr`, Voraussetzung rb11)
- **Datum:** 2026-12-30 · **Modell:** claude-opus-5-5 · **Lauf:** ein Durchgang, ohne Unteragenten
- **Reichweite:** 12 Websuchen (3 davon „extended“), 1 `WebFetch` (HTTP 403), 3 HAL-API-Abfragen (Muñoz Arancón; Titel Oboe/Doppelrohrblatt, 38 Treffer
  gesichtet; Almeida, 19 Treffer). **13 PDFs roh geladen und abgelegt** (alle unter `abrufe/`, Liste in `abrufe/INDEX.md`), davon 9
  gelesen (Treffersuche, Seitenbilder), 4 nur durchsucht ohne Zahl zur Frage. 7 HTML-Seiten abgelegt. 4 lokale PDFs der Ablage
  (`…\cmake\quellen\rohrblatt-rohr\`) durchsucht: Colinot 2020, Ukshini & Dirckx 2025, Almeida u. a. 2007, Mamou-Mani u. a., Petersen
  u. a. 2021. 10 Seiten als Bild gelesen (`seiten/`; drei weitere dort abgelegt, aber nicht angesehen: Diss. PDF-S. 55, Colinot S. 15,
  Guillemain PDF-S. 10).
  **Nicht erreicht:** Muñoz Arancón u. a. 2016 im JASA-Original (Verlag, Bezahlschranke; der Inhalt steht aber als Kapitel 2 in der
  Dissertation, s. u.); Almeida, Dissertation Paris 6 (2006) — einzige Fassung ein Entwurf auf Scribd (Anmeldung nötig, nicht
  versucht); Ukshini & Dirckx 2022 (Appl. Acoust. 199, kein Repositorium gefunden); Fuks & Sundberg 1999 (Acta Acustica 85, nicht frei);
  das Duduk-Papier in Acta Acustica 2024 (edpsciences antwortet `curl` und `WebFetch` mit **HTTP 403**); Fuks’ Dissertation nur die
  Übersichtsseiten (Index 404).
- **Marken:** `[wörtlich]` am Ort gelesen (Seite; „Bild“ = am Seitenbild geprüft, sonst „Textebene“) · `[abgelesen]` aus einer
  Abbildung mit Ablesefehler · `[Werkzeug]` / `[nur Zusammenfassung]` · `[eigene Rechnung]` (Skript `nachrechnung.py`, Ausgabe unten) ·
  `[eigene Einschätzung]`.
- **Seiten** sind gedruckte Seiten; dahinter in Klammern die PDF-Seite, wo sie abweicht.

---

## Antwort je Lücke in einem Satz

1. **Muñoz Arancón u. a. 2016 / Widerspruch K·H:** Der „Tenorsatz“ (K 4,8·10⁶ Pa/m, M 0,269 kg/m², R 1,0·10³ Pa·s/m → 672 Hz,
   q_r 0,88) stammt aus **einer** Messung, **ein** Spieler, **ein** Tenorblatt auf einem **Tenor-Mundstück an einem 40-cm-Zylinder**
   (nicht am Saxophon), mezzoforte, gemessen 2 mm hinter der Blattspitze; eine Öffnung H nennt die Quelle für diesen Satz nicht.
   **Colinots „H = 17·10⁻⁵ m“ ist in der Quelle der Knickpunkt y_c** der nichtlinearen Steife aus der *piano*-Zeile von Tab. 2.5 —
   kein Spalt. Der Schließdruck des Modells ist K·H **plus** k_c·y_c², das sind beim *piano*-Satz allein 7,8 kPa; damit fällt der
   Widerspruch zu 7,35 kPa weg.
2. **Verlauf über die Lage:** Eine Resonanz oder Dämpfung des Blatts **je Note** wurde nicht gefunden. Gefunden wurden für das
   **Alt** (künstlicher Mund, Kunststoffblatt) Lippenkraft und Blasdruck je Note D3–D5: im ersten Register steigt die Lippenkraft mit
   der Note, beim Übergang C♯4 → D4 fällt sie um 4 N (klassische Mundstücke) bis 7 N (Jazz-Mundstück); der Blasdruck im gestimmten
   Bereich steigt von 2,2–2,9 kPa (D3) auf 4,2–5,5 kPa (D4) (Ukshini & Dirckx 2023). Dazu die Öffnung H unter der Lippe von zwei
   Spielern: 0,10 bis 0,35 mm (Muñoz Arancón 2017, Abschn. 3.4.2).
3. **Doppelrohrblatt der Oboe:** **Keine Zahl gefunden** für Resonanz, Dämpfung oder wirksame Fläche, auch nicht für die Wirkung der
   Lippe; in den gelesenen Quellen steht nur, dass die Lippe die Resonanz stark dämpft und dass die Kennlinie bei Almeida **ohne**
   Lippe gemessen ist.
4. **Maße von Rohr und Hülse:** Rohr samt Hülse 69–72,5 mm, Hülse 45–47 mm (Hersteller, nach Carral u. a. 2011 Tab. 2); Breite an der
   Spitze ≈ 7 mm (Carral u. a.; 7–7,1 mm bei Ryon); Hülse Chiarugi 2: oben 2,4 × 1,9 mm, unten 4,6 mm (Händlerangaben). Öffnung an der
   Spitze in mm: **nicht gefunden** (nur als Fläche, Almeida 2007: ≈ 2 mm²).
5. **Blasdruck Sopran und Tenor:** Für das **Sopran** keine Zahl. Für das **Tenor** zwei Zahlen aus Le Mans: eine Folge von sieben
   Tönen mf mit Munddruck um 35–45 hPa (Petiot u. a. 2017, Abb. 2, abgelesen) und die Vorgabe 31,5 hPa „für mp und mf“ (Muñoz Arancón
   2017, Abschn. 2.9.1). Je Ton und Stärke wie bei Fuks & Sundberg: nicht gefunden.
6. **Tonlochgitter der Oboe:** gemessen **≈ 1100–1600 Hz** über die Griffe einer Buffet-Crampon-Oboe (Petersen u. a. 2021, S. 408,
   lag schon in der Ablage).

---

## 1. Muñoz Arancón u. a. 2016 im Original — über die Dissertation

**Fundort.** Die Dissertation ist frei auf HAL: A. Muñoz Arancón, *New techniques for the characterisation of single reeds in playing
conditions*, Thèse, Université du Maine (Le Mans), 2017, `tel-01661430` [wörtlich, Titelblatt PDF-S. 1–2]. Kapitel 2 „contains the
article ‚Estimation of saxophone reed parameters during playing‘, published in the Journal of the Acoustical Society of America [3],
and two complements“ [wörtlich, S. 27 (PDF 46), Textebene]. Das JASA-Original selbst ist nicht gelesen; ob Tabellen dort anders
beschriftet sind, ist offen.

### 1a Messbedingung

| Größe | Wert | Stelle | Marke |
|---|---|---|---|
| Blatt | „A tenor saxophone reed“ (eins) | Abstract, S. 29 (PDF 48) | [wörtlich, Textebene] |
| Resonator | „a simplified clarinet consisting in a 40 cm long cylindrical pipe with 1.4 cm of inner diameter“, „played by a musician“ | S. 41 (PDF 60) | [wörtlich, Textebene] |
| Mundstück | Prototyp, 3D-Druck aus Nylon PA12 nach der Tomografie eines Handelsmundstücks (Kap. 4: „commercial tenor saxophone mouthpiece (Vandoren V16)“) | S. 38 (PDF 57); S. 104 (PDF 123) | [wörtlich, Textebene] |
| Messort der Auslenkung | „Two photointerruptors placed on each side of the mouthpiece at about 2 mm from the reed tip“ | S. 51 (PDF 70) | [wörtlich, Bild] |
| Bezug von y | „y = 0 represents the closing position and y = H represents the maximal opening of the reed tip“; „y = 0 must not be mistaken with the rest position“ | S. 36, S. 28 | [wörtlich, Textebene] |
| Stärken | pp am künstlichen Mund (1 m Zylinder), p, mf, f am Spieler; Pegel im Mundstück 146 / 153 / 158 / 162 dB SPL | S. 40–41 | [wörtlich, Textebene] |
| Lippenkraft, Lippenort | **nicht gemessen, nicht angegeben** | Kap. 2 | — |
| Feuchte | Naturrohr, gespielt (feucht); Kalibrierung je Blatt nötig wegen Reflexion | S. 52 | [wörtlich, Textebene] |

### 1b Alle Werte des Kapitels

| Satz | K (Pa/m) | R (Pa·s/m) | M (kg/m²) | k_c (Pa/m²) | y_c (m) | Stelle | Marke |
|---|---|---|---|---|---|---|---|
| RK_nl, piano | 6,4·10⁶ | 1,9·10³ | — | 2,7·10¹¹ | 17,0·10⁻⁵ | Tab. 2.5, S. 50 (PDF 69) | [wörtlich, Bild] |
| RK_nl, mezzoforte | 4,5·10⁶ | 1,2·10³ | — | 14·10¹¹ | 2,4·10⁻⁵ | Tab. 2.5 | [wörtlich, Bild] |
| MRK_nl, mezzoforte | 4,8·10⁶ | 1,0·10³ | 26,9·10⁻² | 7,0·10¹¹ | 0,36·10⁻⁴ | Tab. 2.6, S. 51 (PDF 70) | [wörtlich, Bild] |

- Die Einheit von M steht in Tab. 2.6 als „(10⁻² Pa·s/m²)“ [wörtlich, Bild]; dimensionsrichtig ist Pa·s²/m = kg/m² — Druckfehler in
  der Quelle [eigene Einschätzung].
- **H** wird geschätzt (Tab. 2.1), steht aber in **keiner** der beiden Wertetabellen [wörtlich, Bild S. 37, 50, 51]. Die Unsicherheit
  von H ist ohne Aufschlag 17–23 % (Tab. 2.3), mit Aufschlag ≈ 3,3 % (Tab. 2.2) [wörtlich, Textebene S. 46–47].
- Modellgleichung: M ÿ + R ẏ + K (y − H) = −ΔP (Gl. 2.1), „the closing pressure being P_C = KH“; nichtlinear K_nl = K − k_c (y_c − y)^α
  / (y − H) für y < y_c, α = 2 (Gl. 2.3) [wörtlich, Bild S. 36–37 (PDF 55–56)].
- Wertung der Quelle: bei mf „the mass is not accurately estimated because a linear modelling of the inertial effects is employed. This
  result is presented as an insight into the value of the mass“ [wörtlich, Bild S. 50]; „Including the mass in the model does not
  significantly improve the model quality“ [wörtlich, Bild S. 51].
- Am Tenorsaxophon (Ergänzung 2.9, 20 Blätter, ein Spieler, Vorgabe 31,5 hPa) werden **nur Fehlermaße** der Modelle gezeigt, keine
  Parameter [wörtlich, Textebene S. 55–58].
- In Kap. 3 (7 Spieler, 20 Blätter, Mundstück V16, 50-cm-Zylinder) werden H, K, R je Blatt geschätzt, aber **nicht tabelliert**; nur
  für „musician 4“ verwertbar; y_c 0,01–0,1 mm oder 0,03 H–0,25 H; Unsicherheit 7,5 % für K, 2,9 % für R [wörtlich, Textebene
  S. 86]. Öffnung je Spieler (Abb. 3.18, im Text): „‚musician 3‘ adapts slightly the reed aperture imposed by the lip (from 0.25 mm to
  0.20 mm) whereas ‚musician 4‘ changes radically the aperture (from 0.35 mm to 0.10 mm) and produces a greater pressure difference (from
  -55 hPa to -70 hPa)“ [wörtlich, Textebene S. 95].

**Nachgerechnet** [eigene Rechnung]: Tab. 2.6 gibt ω_r = √(K/M) = **4224 rad/s**, f_r = **672,3 Hz**, q_r = R/(M ω_r) = **0,880** —
genau der Satz bei Gaillard Tab. A7 und das ω_r von Colinot. Die Zahlen von Gaillard und Colinot sind also die mf-Zeile mit Masse.

### 1c Der Widerspruch K·H ≈ 1,1 kPa gegen 7,35 kPa

| Befund | Stelle | Marke |
|---|---|---|
| Colinot: „Following the values of reed channel height at rest H = 17 × 10⁻⁵ m and reed stiffness K = 6.4 × 10⁶ Pa.m provided in (Muñoz Arancón et al., 2016)“ | Colinot 2020, S. 13 (PDF 14), Z. 163–164 | [wörtlich, Bild] |
| In der Quelle sind 6,4·10⁶ und 17,0·10⁻⁵ die Spalten **K** und **y_c** der Zeile *piano* (Tab. 2.5); H steht nicht in der Tabelle | Diss. S. 50 | [wörtlich, Bild] |
| Bei y = 0 wirkt aus Gl. 2.1 mit 2.3 die Kraft K(0 − H) − k_c y_c²; der Druck zum Schließen ist **P_C = K·H + k_c·y_c²** (die Quelle nennt nur den linearen Teil K·H) | Gl. 2.1, 2.3 | [eigene Rechnung, Gleichung am Bild geprüft] |
| k_c·y_c² = **7,80 kPa** (p), **0,81 kPa** (mf, RK_nl), **0,91 kPa** (mf, MRK_nl) | Tab. 2.5, 2.6 | [eigene Rechnung] |
| Mit H = 0,10–0,35 mm (Kap. 3): P_C = 8,4–10,0 kPa (Satz p) bzw. 1,4–2,6 kPa (Satz mf mit Masse) | — | [eigene Rechnung] |
| Bei mf schlägt das Blatt bei ΔP ≈ 40 hPa auf („in y = 0 mm and ∆P = −40 hPa it is the rebound“); mit Tab. 2.6 folgt dafür H ≈ **0,64 mm** am Messort; freie Schwingung „at around y = 0.5 mm“ | S. 42, 48; Rechnung | [wörtlich, Textebene] + [eigene Rechnung] |
| Colinots ζ = Z_c w √(2H/(ρK)) mit seinen Zahlen (Z_c 3·10⁶, w 10 mm, H 0,17 mm, K 6,4·10⁶, ρ 1,2) ergibt **0,20**, nicht die genannten 0,58; 0,58 verlangt H ≈ 1,44 mm | Colinot S. 13; Rechnung | [eigene Rechnung, ρ angenommen] |

**Antwort zur Frage „welche Größe meint H, bei welcher Lippenkraft“:** In der Quelle ist H „the maximal opening imposed by the lip“
am Messort 2 mm (Kap. 2) bzw. 4 mm (Kap. 4) hinter der Spitze, ein vom Spieler gesetzter, langsam veränderlicher Wert — keine
Ruhelage des freien Blatts [wörtlich, S. 28, S. 104]. Die Lippenkraft ist nirgends gemessen; bekannt ist nur der Blasdruck (Kap. 4:
25–40 hPa). Colinots H ist y_c, also kein Spalt; K·H mit diesem Wert unterschätzt den Schließdruck, weil der nichtlineare Anteil
k_c·y_c² fehlt, der beim *piano*-Satz allein größer ist als die 7,35 kPa von Doc & Vergez [eigene Rechnung]. **Vorbehalt:** K, k_c
und y_c sind auf den Messort bezogen und am Zylinder geschätzt; ob die *piano*-Zeile (y_c groß, Unsicherheit von y_c 77 % ohne
Aufschlag, Tab. 2.3) einen tragfähigen Schließdruck liefert, ist nicht gesichert [eigene Einschätzung].

### 1d Künstlicher Mund und Spieler, ein Ton (Kap. 4; laut Diss. „submitted to Acta Acustica united with Acustica“, HAL führt den Artikel `hal-01921285` von 2018 ohne Datei)

Mundstück wie oben, Lippe aus Silikon (Copsil GES-30, 14 × 22 × 9 mm), Resonator 50 cm × 16 mm, Auslenkung 4 mm hinter der Spitze;
Lippenort (x_L, y_L) mit Mikrometerschrauben [wörtlich, Textebene S. 102–104].

| P_m (hPa) | f₀ Spieler (Hz) | PPP Spieler (hPa) | y₁PP / y₂PP Spieler (mm) | Lippe künstl. (x_L, y_L) (mm) | f₀ / PPP / y₂PP künstl. | Stelle | Marke |
|---|---|---|---|---|---|---|---|
| 25 | 166,4 | 36,9 | 0,50 / 0,42 | (4,57; 1,54) | 170,2 / 36,2 / 0,38 | Tab. 4.1, 4.2, S. 112, 115 | [wörtlich, Textebene] |
| 30 | 166,7 | 48,1 | 0,57 / 0,49 | (4,57; 1,54) | 169,2 / 47,5 / 0,49 | dto. | [wörtlich, Textebene] |
| 35 | 168,5 | 59,3 | 0,61 / 0,52 | (5,57; 1,44) | 169,1 / 62,5 / 0,61 | dto. | [wörtlich, Textebene] |
| 40 | 168,5 | 70,5 | 0,61 / 0,52 | (5,57; 1,44) | 169,7 / 69,1 / 0,67 | dto. | [wörtlich, Textebene] |

Weiter [wörtlich, Textebene S. 107–111]: Schwingung nur zwischen (x_L, y_L) ≈ (3,0; 1,6) und (8,0; 0,6) mm als obere Grenze; „lip
position xL controls the pressure amplitude, while … yL does not affect much“; die Frequenz hängt vor allem an y_L, Spanne fast
100 Cent; lockerer Ansatz des Spielers ≈ 162 Hz gegen ≈ 167 Hz normal, „around 50 cents“, Auslenkung +50 %. Tabellen nicht am Bild
gegengeprüft.

## 2. Verlauf über die Lage

### 2a Altsaxophon, künstlicher Mund: Lippenkraft und Blasdruck je Note

Ukshini & Dirckx 2023, Appl. Acoust. 206, 109309 (Autorfassung). Selmer-Alt, Mundstücke S80 C* (Spitze 1,55 mm), Concept (1,47 mm),
Spirit (2,1 mm), Kunststoffblätter Légère Signature 2,00 / 2,75 / 3,50, Silikonlippe (Shore ≈ 0, 10 mm dick), Luft 35 °C; Blasdruck
0–8 kPa in 0,2-kPa-Schritten, Lippenkraft 1–15 N in 1-N-Schritten; Noten D3, F♯3, A3, C♯4, D4, F♯4, A4, D5 (notiert); Lippe 10, 9,
8, 7 mm von der Spitze; „gestimmt“ = ±15 Cent (CTPA) [wörtlich, Textebene Z. 96–188].

| Größe | Zahl | Art | Stelle | Marke |
|---|---|---|---|---|
| Blasdruck, Median im gestimmten Bereich, D3 → D4, Blatt 3,50 | S80 2,5 → 5,5 kPa; Spirit 2,9 → 5,5 kPa; Concept 2,2 → 4,2 kPa | künstl. Mund | Z. 482–486 (Abb. 7) | [wörtlich, Textebene] |
| Blasdruck, Median über alle Noten (spielbarer Bereich) | 3,4 kPa (klassisch), 4 kPa (Spirit); tiefste Noten ≈ 1 kPa unter dem zweiten Register | künstl. Mund | Z. 428–436 | [wörtlich, Textebene] |
| Lippenkraft | im ersten Register steigend mit der Note; C♯4 gestimmt: Median 5 N; Sprung C♯4 → D4: −4 N (S80, Concept), −7 N (Spirit) | künstl. Mund | Z. 474–478, 553–555, 565–567 | [wörtlich, Textebene] |
| Mittel über Noten und Lippenorte (gestimmt), Blatt 2,00 / 2,75 / 3,50, S80 | Lippenkraft 1,1 ± 0,8 / 1,8 ± 1,0 / 2,6 ± 1,4 N; Blasdruck 2,3 ± 0,6 / 2,6 ± 0,6 / 3,7 ± 0,9 kPa; SPL 100,6 / 102,1 / 104,8 dB(A) | künstl. Mund | Tab. 2 | [wörtlich, Textebene; Tabelle nicht am Bild] |
| dto. Concept | 1,5 / 1,6 / 2,2 N; 2,2 / 2,7 / 3,4 kPa | künstl. Mund | Tab. 2 | dto. |
| dto. Spirit | 2,5 / 4,3 / 5,1 N; 2,6 / 3,5 / 3,9 kPa | künstl. Mund | Tab. 2 | dto. |
| Anblasdruck bei 2 N, Blatt 2,00, Note A3 | 1,3 / 0,9 / 1,4 kPa (S80 / Concept / Spirit) | künstl. Mund | Z. 214–215 | [wörtlich, Textebene] |
| Löschdruck, S80, Blatt 3,50 | fällt mit steigender Lippenkraft von 7,7 auf 2,0 kPa | künstl. Mund | Z. 216–217 | [wörtlich, Textebene] |

Die Kästen in Abb. 6 und 7 (je Note) sind nicht abgelesen; der Text nennt die Mediane oben.

### 2b Altsaxophon, Spieler: Lippendruck über die Tonleiter (nur Verlauf)

Guillemain u. a. 2010 (Yamaha YAS-275, instrumentiertes Mundstück, Lippe mit FSR-Sensor in Volt, nicht kalibriert): „in the first
register, the maximum lip pressure is increasing from note to note, as well as the mean value. … in the second register … the
increase of the lip pressure with respect to the note played is less important than in the first register but … the average lip
pressure is still more important“ [wörtlich, Bild S. 10 (PDF 11)]. Keine Zahl in physikalischer Einheit.

### 2c Altsaxophonblatt mit künstlicher Lippe: Schwingungsbild (keine Resonanz je Note)

Ukshini & Dirckx 2021, JASA 150, 3730 (Autorfassung): Alt, Kunststoffblatt, künstliche Lippe, 4 kPa; Einsatz stabiler Schwingung bei
3,4 kPa (höchste) bzw. 2,4 kPa (niedrigste Lippenkraft); Spirit verlangt mindestens 9,6 N [wörtlich, Textebene PDF-S. 15, 18, 20].
Keine Resonanzfrequenz oder Dämpfung.

**Nicht gefunden:** Resonanz, Dämpfung oder Steife eines Einzelblatts **je Note** — weder am Alt noch an Tenor, Sopran oder
Klarinette. Gesucht: HAL (Muñoz Arancón, Gazengel, Dalmont), Antwerpen (Ukshini), Websuchen zu Pàmies-Vilà/Chatziioannou (nur
Klarinette, schon in der Ablage), Guillemain 2010.

## 3. Doppelrohrblatt der Oboe

| Größe | Zahl / Wortlaut | Quelle, Stelle | Marke |
|---|---|---|---|
| Lippe und Resonanz | „In normal playing, with your lips touching the reed, you damp (ie reduce the strength of) the reed's resonance(s) considerably.“ — Resonanz „usually higher in frequency than the notes you play (though this is not true in the highest ranges, especially in double reeds)“ | UNSW, *Double reed acoustics* (`abrufe/unsw_double-reed-acoustics.html`, abgerufen 2026-12-30) | [wörtlich, HTML] |
| Lippe bei Almeida | „Artificial lips, allowing to adjust the initial opening area of the reed were not used here“ | Almeida u. a. 2007, S. 4 | [wörtlich, Textebene] |
| Lippe im Modell | „Lips may also affect the other parameters of the reed, such as the effective mass or damping“ | Almeida u. a. 2004, S. 2 (Fußnote) | [wörtlich, Textebene] |
| Masse der Lippe (Analogie) | 0,1 g Kaugummi auf einem Dudelsack-Rohrblatt senkt den Ton um „more than 15 cents“ | Fuks, Diss. 1998, Kap. 5 (HTML) | [wörtlich, HTML] |

**Keine Zahl gefunden** für Resonanz, Güte, wirksame Fläche eines Oboenrohrblatts mit oder ohne Lippe. Gesucht: HAL-API (38 Titel
zu Oboe/Doppelrohrblatt; geladen und durchsucht Almeida 2004, Carral 2010 und 2011 — „resonance“, „Hz“ ohne Treffer zur Blattresonanz),
lokale Almeida 2007 und Mamou-Mani, UNSW, acoustics.org (Kurosawa u. a., Stroboskop, keine Zahl), Websuchen. Almeidas Dissertation
(der wahrscheinlichste Ort) nur als Scribd-Entwurf, nicht gelesen. Das Duduk-Papier (Acta Acustica 2024) setzt laut Suchzusammenfassung
Q ≈ 3 und f_r ≈ 2000 Hz für ein Duduk-Rohr [nur Zusammenfassung — HTTP 403, nicht gelesen; kein Oboenwert].

## 4. Maße von Oboenrohr und Hülse

| Größe | Zahl | Art | Quelle, Stelle | Datei | Marke |
|---|---|---|---|---|---|
| Länge Rohr + Hülse / Hülse | 72 mm / 47 mm „standard“, bis 69 mm für höhere Stimmung | Herstellerumfrage | Carral u. a. 2011, S. 9, Tab. 2 | `Carral_Vergez_Nederveen_2011_Oboe_Einfachblatt.pdf` | [wörtlich, Bild] |
| je Hersteller | britanniareeds 45–47 / 69–72,5; girardreeds 47 / 72; chaseoboereeds 47 / 72; reedmaker 45–47 / 70–72 mm | Herstellerangaben | dto. Tab. 2 | dto. | [wörtlich, Bild] |
| Breite des Rohrs | „approximately 7 mm for oboe reeds“ | Lehrbuchwert | Carral u. a. 2011, S. 8 | dto. | [wörtlich, Bild] |
| Breite an der Spitze (Fasson) | „Most successful shaper tips tend to fall in the range of 7 to 7 .1 mm width at the point just below the ears“ | Rohrbau-Anleitung (J. Ryon, UNT) | Ryon, *A Brief Reed Making Guide*, PDF-S. 3 | `Ryon_IDRS_Reed_Clinic.pdf` | [wörtlich, Textebene] |
| Holz | Rohr ≈ 10,5 mm Durchmesser; Mitte der Ausstechung 0,59–0,61 mm, Rand 0,45–0,5 mm | dto. | Ryon, PDF-S. 2 | dto. | [wörtlich, Textebene] |
| Hülse Chiarugi 2 (Messing) | oben 2,4 × 1,9, unten 4,6 (Einheit im Kopf nicht genannt, mm nach Größe) | Händler „exact measurements“ | oboe-shop.de, *Oboe Staple List* | `oboe-shop_staple_list.html` | [wörtlich, HTML] |
| Hülse Chiarugi 2+ / Chiarugi 1 | 2,6 × 2,0 / 4,8; 2,4 × 1,8 / 4,6 | dto. | dto. | dto. | [wörtlich, HTML] |
| Hülse Chiarugi 2+ M (vergoldet) | oben 2,50 × 2,00 mm, unten 4,70 mm, Länge 47 mm | Händler | reedsnstuff.com, Produktseite | `reedsnstuff_chiarugi2plusM.html` | [wörtlich, HTML] |
| Fehlendes Kegelstück | halber Winkel des Hauptkegels 0,82°, Länge des fehlenden Kegels 82,4 mm | Rechnung der Autoren | Carral u. a. 2010 (Poster), S. 1 | `Carral_2010_ViennaTalk_Doppelrohrblatt.pdf` | [wörtlich, Textebene] |
| V_c (fehlender Kegel) | 0,248 / 0,119 / 0,134 cm³ (Nederveen-Abb., Campbell u. a., eigene Oboe) | Rechnung/Messung | Carral u. a. 2011, S. 7 | s. o. | [wörtlich, Bild] |

[eigene Rechnung] Aus 2,4 × 1,9 / 4,6 mm über 47 mm: gleichwertiger Durchmesser oben 2,14 mm, voller Kegelwinkel **3,0°**, Volumen
der Hülse ≈ 437 mm³. Almeida u. a. 2007 nennen 5,2° (Tabelle oben im Auftrag) — beide Sätze nicht mischen; die Abweichung ist nicht
aufgeklärt (anderer Hülsentyp oder anderer Winkelbegriff) [eigene Einschätzung].

**Nicht gefunden:** Öffnung an der Spitze in mm (Ryon: nur „football shaped“, keine Zahl; Almeida 2007: Fläche ≈ 2 mm²).

## 5. Blasdruck an Sopran- und Tenorsaxophon

| Instrument | Größe | Zahl | Art | Bedingung | Quelle, Stelle | Datei | Marke |
|---|---|---|---|---|---|---|---|
| Tenor | Munddruck, absteigendes Arpeggio C5–G4–E♭4–C4–G3–E♭3–C3 (klingend), mf, Atemeinsatz | ≈ 35 / 39 / 42 / 44 / 42 / 40 / 37 hPa | Spieler | ein Beispiel, ein Blatt, eigenes Instrument; Achse „Mouth pressure (hPa)“ | Petiot u. a. 2017, Abb. 2, S. 816 | `Petiot_2017_AAUA_Saxophonblaetter.pdf`, `seiten/Petiot_…_S0005_130dpi.png` | [abgelesen, ±5 hPa; Einheit am Bild klein, als hPa gelesen] |
| Tenor | vorgegebener mittlerer Blasdruck | 31,5 hPa, „ensures obtaining mezzopiano and mezzoforte playing dynamics“ | Spieler | 20 Blätter, ein Spieler, Ton nicht genannt | Muñoz Arancón 2017, S. 55 (PDF 74) | `MunozArancon_2017_Diss_LeMans.pdf` | [wörtlich, Textebene] |
| Tenor-Mundstück am Zylinder | Blasdruck je Stärke (Spieler) | p, mp, mf, f im Bereich 25–40 hPa (Klassen) | Spieler | Tab. 4.1, ein Ton ≈ 167 Hz | Muñoz Arancón 2017, S. 110–112 | dto. | [wörtlich, Textebene] |
| Alt (Vergleich) | Blasdruck | „typically about 2kPa for soft playing, but may rise as high as 8kPa in the middle register for very loud playing“ | Übersicht nach Fuks & Sundberg 1996 | — | Fletcher 2000, S. 53 | `Fletcher_2000_…pdf` | [wörtlich, Textebene] |

**Sopran: keine Zahl gefunden.** Gesucht: Websuche „tenor/soprano saxophone mouth pressure kPa“ (extended), UNSW (Chen u. a. 2011,
Li u. a. 2015: Tenor/Sopran, aber nur Vokaltrakt-Impedanz, „kPa“ 0 Treffer), Fletcher 2000 (nur Alt), Fuks’ Dissertation (nur
Übersicht online). Fuks & Sundberg 1999 behandelt laut Titel Fagott, Klarinette, Oboe, Saxophon — welches Saxophon, ist nicht
gelesen [nur Zusammenfassung].

## 6. Tonlochgitter der Oboe

| Größe | Zahl | Art | Quelle, Stelle | Marke |
|---|---|---|---|---|
| Grenzfrequenz, über die Griffe des ersten Registers | ≈ **1100–1600 Hz** (Fagott 400–600, Alt 600–1500, Klarinette 1400–1600) | gemessene Eingangsimpedanz, „professional model oboe … manufactured by Buffet Crampon“, Abstand der Impedanzspitzen | Petersen u. a. 2021, S. 407–408, Abb. 8 | [wörtlich, Bild S. 408] |
| dto., Lehrseite | „roughly 1500 Hz* for the oboe“, „* These are very approximate values and vary considerably over the range“ | Übersicht | UNSW, *Double reed acoustics* | [wörtlich, HTML] |
| Nebenfund Saxophone | Tenor „around 760 ± 250 Hz“, Sopran „1340 ± 240 Hz“ (nach Chen u. a. 2009b) | Übersicht | Chen, Smith & Wolfe 2011, S. 415 | [wörtlich, Textebene; „±“ in der Textebene als „6“] |

---

## Stimmigkeit der Sätze [eigene Rechnung, `nachrechnung.py`]

```
Tab. 2.6 (MRKnl, mf): omega_r = 4224 rad/s, f_r = 672.3 Hz, q_r = 0.880; kc*yc^2 = 907 Pa
Tab. 2.5 p: kc*yc^2 = 7803 Pa (yc = 0.170 mm); mf: 806 Pa (yc = 0.024 mm)
P = K*H + kc*yc^2:  H 0.10 mm -> 1387 Pa (Tab. 2.6) / 8443 Pa (Tab. 2.5 p)
                    H 0.35 mm -> 2587 Pa / 10043 Pa;  H fuer 4000 Pa (Tab. 2.6): 0.64 mm
Colinot: zeta = 0.200 (genannt 0.58); K*H = 1088 Pa; H fuer zeta 0.58: 1.44 mm
Oboenhuelse 2.4 x 1.9 / 4.6 mm, 47 mm: d_oben 2.14 mm, voller Kegelwinkel 3.00 Grad, V = 437 mm^3
```

Sätze verschiedener Quellen sind oben nicht gemischt; q_r und ω_r sind nur für Tab. 2.6 berechenbar (nur dort steht M).

## Gesperrte oder nicht erreichte Dateien (nach Nutzen für L1–L3)

| Nutzen | Werk | DOI / Adresse | Befund |
|---|---|---|---|
| L1 | Muñoz Arancón, Gazengel, Dalmont, Conan 2016, JASA 139(5), 2754 | DOI nicht ermittelt; HAL `hal-01877649` ohne Datei (API, `fileMain_s` fehlt) | Inhalt als Kap. 2 der Diss. gelesen; Original nicht |
| L3 | A. Almeida, *The Physics of Double-reed Wind Instruments and its Application to Sound Synthesis*, Diss. Paris 6, 2006 | Scribd `document/551675106` (Entwurf 22.05.2006) | Anmeldung, nicht versucht; nicht auf HAL (API) |
| L3 | Duduk-Papier, Acta Acustica 2024 (aacus240044) | `acta-acustica.edpsciences.org/articles/aacus/full_html/2024/01/aacus240044/…` | HTTP 403 für `curl` und `WebFetch` (Open Access, aber Bot-Sperre) |
| L2 | Ukshini & Dirckx 2022, Appl. Acoust. 199, 109011 | DOI 10.1016/j.apacoust.2022.109011 | kein Repositorium gefunden |
| L5 | Fuks & Sundberg 1999, Acta Acust. 85, 267–277 | — | nicht frei |

## Ladeliste (nicht geladen)

Keine Aufnahmen oder Messdaten in diesem Lauf gefunden. Ukshini & Dirckx 2025: „raw data … available by the authors upon request“
[wörtlich, Textebene S. 15] — Anfrage beim Autor, keine Datei.

## Gelesene PDFs (Regel 12)

| Autor(en), Jahr, Titel (erste Seite) | URL | Datei |
|---|---|---|
| Alberto Muñoz Arancón, 2017, *New techniques for the characterisation of single reeds in playing conditions* (Thèse, Univ. du Maine) | https://theses.hal.science/tel-01661430/document | `abrufe/MunozArancon_2017_Diss_LeMans.pdf` |
| Enis Ukshini, Joris J.J. Dirckx, 2023, *Objective characterization of saxophone mouthpiece playability* (Autorfassung) | https://repository.uantwerpen.be/docstore/d:irua:17006 | `abrufe/Ukshini_Dirckx_2023_Mundstueck_Spielbarkeit.pdf` |
| Enis Ukshini, Joris J.J. Dirckx, 2021, *3D vibration patterns of alto saxophone reeds measured on different mouthpieces under mimicked realistic playing conditions* (Autorfassung) | https://repository.uantwerpen.be/docstore/d:irua:9642 | `abrufe/Ukshini_Dirckx_2021_Blattschwingung_3D.pdf` |
| Ph. Guillemain, Ch. Vergez, D. Ferrand, A. Farcy, 2010, *An instrumented saxophone mouthpiece and its use to understand how an experienced musician play* (HAL-Fassung) | https://hal.science/hal-00445517/document | `abrufe/Guillemain_2010_Saxophonmundstueck_instrumentiert.pdf` |
| S. Carral, Ch. Vergez, C. J. Nederveen, 2011, *Toward a Single Reed Mouthpiece for the Oboe* | https://hal.science/hal-01342859/document | `abrufe/Carral_Vergez_Nederveen_2011_Oboe_Einfachblatt.pdf` |
| S. Carral, Ch. Vergez, C. Nederveen, 2010, *The characteristic sound of the oboe: Can it be played with a single reed and still maintain its tone colour?* (Poster, Vienna Talk) | https://viennatalk.mdw.ac.at/addons/Add_01_101_Carral.pdf | `abrufe/Carral_2010_ViennaTalk_Doppelrohrblatt.pdf` |
| A. Almeida, Ch. Vergez, R. Caussé, X. Rodet, 2004, *Physical model of an oboe: comparison with experiments* | https://hal.science/hal-01161130/document | `abrufe/Almeida_2004_Oboe_Modell_Experiment.pdf` |
| James Ryon, o. J., *A Brief Reed Making Guide* (UNT, archiviert 2016-05-11) | https://webarchive.library.unt.edu/web/20160511073243id_/http://ryon.music.unt.edu/IDRS.Reed.Clinic.pdf | `abrufe/Ryon_IDRS_Reed_Clinic.pdf` |
| Jean-François Petiot, Pierric Kersaudy, Gary Scavone, Stephen McAdams, Bruno Gazengel, 2017, *Investigation of the Relationships Between Perceived Qualities and Sound Parameters of Saxophone Reeds* (Acta Acust. united Acust. 103, 812–829, DOI 10.3813/AAA.919110; Textebene S. 1) | https://www.mcgill.ca/mpcl/files/mpcl/petiot_2017_aaua.pdf | `abrufe/Petiot_2017_AAUA_Saxophonblaetter.pdf` |
| N. H. Fletcher, 2000, *The physiological demands of wind instrument performance* (Acoustics Australia 28) | https://www.acoustics.asn.au/journal/2000/2000_28_2_Fletcher.pdf | `abrufe/Fletcher_2000_AcoustAust_Physiologie_Blasinstrumente.pdf` |
| J.-M. Chen, J. Smith, J. Wolfe, 2011, *Saxophonists tune vocal tract resonances in advanced performance techniques* (JASA 129) | https://newt.phys.unsw.edu.au/jw/reprints/SaxJASA.pdf | `abrufe/Chen_Smith_Wolfe_2011_Saxophon_Vokaltrakt.pdf` |
| W. Li u. a., 2015, Saxophon-Spektrum und Vokaltrakt (nur durchsucht, Titel nicht am Bild gelesen) | https://newt.phys.unsw.edu.au/jw/reprints/SaxTimbre.pdf | `abrufe/Li_2015_Saxophon_Klangfarbe.pdf` |
| A. Muñoz Arancón u. a., 2018, *Caractérisations objectives et subjectives d'anches simples en situation de jeu* (CFA; nur durchsucht) | https://hal.science/hal-01877789/document | `abrufe/MunozArancon_2018_CFA_anches.pdf` |

Lokal gelesen: Colinot u. a. 2020 (S. 13–14 am Bild), Petersen u. a. 2021 (S. 407–408 am Bild), Ukshini & Dirckx 2025, Almeida u. a.
2007, Mamou-Mani u. a. (Treffersuche). Lizenzen der geladenen PDFs nicht geprüft (HAL, Repositorien, Autorenseiten).

## Was nicht geliefert ist, was die LumiViz-Sitzung prüfen muss

- **Nicht geliefert:** Resonanz und Dämpfung des Einzelblatts je Note oder Register; jede Zahl zur Schwingung des Oboenrohrblatts
  (Resonanz, Güte, Fläche, Wirkung der Lippe); Öffnung an der Spitze des Oboenrohrs in mm; Blasdruck am Sopran; Blasdruck am Tenor je
  Ton **und** Stärke.
- **Prüfen:** (1) ob das JASA-Original 2016 die Spalten wie die Dissertation beschriftet (sonst könnte Colinot dort ein „H“ gelesen
  haben); (2) dass der Satz 672 Hz / q_r 0,88 **am Zylinder** und am Messort 2 mm hinter der Spitze geschätzt ist — als „Tenor in
  Spiellage“ ist er nur bedingt richtig etikettiert; (3) ob für LumiViz der Schließdruck als K·H + k_c·y_c² übernommen werden soll
  (Entscheid der Sitzung); (4) die Ablesung Petiot Abb. 2 (Einheit, Werte) am Bild; (5) den Kegelwinkel der Hülse (3,0° aus
  Händlermaßen gegen 5,2° bei Almeida).

Unteragenten: keine. Hilfsskripte im Ordner: `nachrechnung.py`, `umbenennen.py`, `html_text.py`, `index_schreiben.py`; Textauszüge
`diss_*.txt`, `ukshini_*.txt`, `irua*.txt`, `petersen2021_s11.txt`.
