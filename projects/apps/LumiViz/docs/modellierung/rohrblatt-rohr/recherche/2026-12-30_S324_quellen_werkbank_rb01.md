> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-11-17_rb01_rohrblatt_quellen` (gestellt in LumiViz S202),
> Lauf vom 2026-11-19 (claude-opus-5-5).  
> **Unverändert abgelegt in S324** — nur dieser Kopf ist dazugekommen.  
> **Skripte, Seitenbilder, Abruflisten** liegen in der Werkbank unter `ergebnisse/2026-11-17_rb01_rohrblatt_quellen/`; die PDFs unter
> `…\cmake\quellen\rohrblatt-rohr\`, einige unter anderem Namen (`HERKUNFT.md` dort).  
> **Auswertung:** [Quellen und Lücken der Klasse 8](../2026-12-30_S324_quellen_und_luecken.md).
>
> **Gegengelesen in S324 (am Seitenbild, wo nichts anderes steht):**
>
> - **Gestimmt haben:** Debut u. a. 2005 Tab. 3 (alle 24 Löcher, 11 Punkte der Bohrung), Almeida u. a. 2007 S. 7–8, Tonetti & Piana
>   Tab. 1, Ernoult & Grothe Tab. I, Petersen u. a. 2020 S. 7 und Tab. A1, Petersen u. a. 2021 S. 401 und 403, Gaillard u. a. 2024
>   Tab. A1–A6, Gazengel u. a. 2025 Fig. 14–16.
> - **Übersehen, Blatt mit Lippe:** Gaillard u. a. 2024 **Tab. A7** (S. 29) gibt für ein **Tenorsaxophon** in Spiellage den ganzen Satz:
>   K_a 4,8·10⁶ N/m³, M_a 0,269 kg/m², 672 Hz, q_r 0,88 (nach Muñoz Arancón u. a. 2016). Werte in sich nachgerechnet.
> - **Übersehen, Oboe:** Mamou-Mani u. a. (lag schon in der Ablage) enthält gemessene Eingangsimpedanzen von fünf Oboen für B3, E5
>   und F6 (Abb. 3, 7, 8, 10; Achsen in MΩ) und das Volumen im Rohrholz, 253 mm³.
> - **Übersehen, Altsaxophon:** Petersen u. a. 2020 Fig. 4 und 5 sind **gemessene** Impedanzen zweier Griffe.
> - **Übersehen, Sopransaxophon:** Szwarcberg u. a. 2025 Tab. 1 gibt beide Registerlöcher, an einem Instrument gemessen.
> - **Fagott:** Ernoult & Grothe messen ein **französisches** Fagott (Buffet Crampon 1903), Petersen u. a. 2021 ein deutsches (Heckel).
>   Der Ersatzkegel ist an den Griff C♯3 angepasst, gespielt wurde mit künstlichem Mund und Kunststoffrohr.
> - **Almeida:** Fig. 11 und Fig. 13 zeigen verschiedene Rohre, gemessen **ohne Lippen** und mit aufgeklebten Massen.
> - **Fuks & Sundberg Tab. A8, Bn2 mp:** in der HTML-Fassung gleich Tab. A7 (Bn1) und lauter als mf. Die Zeile nicht verwenden.

---

# Bericht — Rohrblatt-Rohr: Bohrung und Tonlöcher (Fagott, Oboe, Altsaxophon); Blatt, Gitter, Blasdruck mit Quelle

- **Auftrag:** `auftraege/2026-11-17_rb01_rohrblatt_quellen.md` (Reihe `rohrblatt-rohr`)
- **Datum:** 2026-11-19 · **Modell:** claude-opus-5-5 · **Lauf:** ein Durchgang, ohne Unteragenten
- **Reichweite:** 11 Websuchen (davon 1 „extended“), 1 HAL-API-Suche zu Saxophonblättern (32 Treffer gesichtet), 2 HAL-API-Abfragen
  zu Kennungen, 1 GitLab-Baum (OpenWInD, 535 Einträge) und 6 Dateien daraus, 2 Zenodo-API-Suchen, 7 HTML-Seiten; **12 PDFs**
  roh geladen (eines davon abgeschnitten, ungelesen), von den 11 übrigen 3 nur über Kopf oder Treffersuche; 2 lokale PDFs
  (`…\quellen\rohrblatt-rohr\`) gelesen; 16 Seiten als Bild gelesen.
  **Nicht erreicht:** Grothes Dissertation (DNB-Server `d-nb.info` Zeitüberschreitung, zweimal; `nbn-resolving.org` mit
  falschem Zertifikat), Nederveen 1969 (über 20 MB, Abruf an der Grenze abgebrochen), Benade 1960/1976 und Keefe 1982/1990
  (nicht frei), Plitnik & Strong, Sharp u. a. (Fagott-S-Bogen) nicht neu versucht (laut `ic/quellen.md` ohne digitale Daten).
- **Marken:** `[wörtlich]` am Ort gelesen (Seite genannt; „Bild“ = am Seitenbild geprüft) · `[abgelesen]` aus einer
  Abbildung derselben Quelle, mit Ablesegenauigkeit · `[Werkzeug]` / `[nur Zusammenfassung]` · `[eigene Rechnung]` ·
  `[eigene Einschätzung]`.
- **Heutige Vorgaben** (zum Vergleich, aus `harvest/instruments-calculation/rechnung/klassen/08_rohrblatt_rohr/Rohrblatt.hpp`
  Z. 60–77, gelesen): `gitterGrenzeHz = 1500`, Blatt `m = 3,25e-6 kg`, ω_r = 2π·1500 s⁻¹, q_r = 0,4, H (Ruhespalt)
  = 0,41 mm, w = 12 mm, p_M = 8000 Pa — für alle Instrumente der Klasse gleich (Klarinette übertragen).

---

## Antwort je Lücke in einem Satz

1. **Fagott:** Eine vollständige gemessene Bohrung in Zahlen wurde **nicht** gefunden; belegt sind die neun längsten
   Tonlöcher (Ort, Kaminhöhe, Radius) eines Buffet-Crampon-Fagotts von 1903, ein angepasster Ersatzkegel 2,15 → 11 mm über
   940 mm und für das Heckel-Fagott „4 to 40 mm over a length of 2.5 m“ — die vollständigen Maße stehen vermutlich in
   Grothes Dissertation (nicht erreicht).
2. **Oboe:** Für die **Kennlinie des Doppelrohrblatts** liegt jetzt ein gemessener Satz vor (Almeida u. a. 2007: p_M ≈ 33 kPa
   Oboe, ≈ 17 kPa Fagott, k_s, Öffnung, Lage des Flussmaximums bei ¼–⅕ p_M); eine gemessene Oboenbohrung mit Becher und
   Tonlöchern wurde **nicht** gefunden (OpenWInD hat nur ein ungemessenes Lehrbeispiel).
3. **Altsaxophon:** Länge mit/ohne Mundstück bleibt offen; Ukshini & Dirckx 2025 zeigen die Tonlöcher nur als Punkte in
   Abb. 2 (keine Zahlen), Petersen u. a. 2020 verweisen für die Geometrie auf eine nicht enthaltene Quelle [1].
4. **Saxophonblatt:** Gemessen gefunden für das **Tenor**blatt (Resonanz 1,11–1,78 kHz, ξ 0,040–0,077, k_r 0,6–1,95·10⁷ Pa/m je
   Lippenlast; Schließdruck 8,9–11,9 kPa für 10 Rohrblätter) und eine Steife je Fläche für das **Alt**saxophon (8,33·10⁶ N m⁻³,
   Nederveen, nur über eine Übersicht); Resonanz und Dämpfung eines Altsaxophonblatts **nicht** gefunden.
5. **Tonlochgitter:** Die Grenzfrequenz ist instrumentabhängig — Fagott 400–600 Hz, Altsaxophon um 0,85–1,1 kHz (Zellen
   0,5–1,5 kHz), Klarinette 1150–1450 Hz —, die Vorgabe 1500 Hz liegt also nur für die Klarinette am oberen Rand; eine Quelle
   für den Übergang x⁸/(1+x⁸) gibt es nicht, Petersen 2020 definiert stattdessen ein Übergangsband über |R| (−3 dB bis
   −6 dB). Benades Gleichung im Original nicht gelesen.
6. **Blasdruck:** Vollständige Tabellen je Ton und Stärke (pp/mp/mf/ff, je zwei Berufsspieler) für Klarinette, Altsaxophon,
   Oboe und Fagott aus Fuks & Sundberg 1996 im Wortlaut gefunden und als `blasdruck_fuks_sundberg_1996.tsv` abgelegt.

---

## 1. Fagott — Bohrung und Tonlöcher

Datei: **`geometrie_fagott.txt`** (alle Zahlen dieses Abschnitts, mit Herkunft im Kopf).

| Instrument | Größe | Zahl | Einheit | Quelle (Seite) | Marke |
|---|---|---|---|---|---|
| Buffet Crampon, franz., 1903 | 9 Tonlöcher mit Kamin > 20 mm: Abstand vom Eingang, Kaminhöhe, Innenradius, f_chim | E-hole 490 / 45,5 / 2,1 / 1,76 … G-key 1008 / 31,5 / 4,0 / 2,43 (Tabelle in der Datei) | mm, kHz | Ernoult & Grothe, Tab. I, PDF-S. 4 | [wörtlich, Bild] |
| dto. | Messung der Bohrung | „split ball probes … accuracy about 0.1 mm, and a caliper“ — die Maße selbst stehen **nicht** im Aufsatz | — | Ernoult & Grothe, PDF-S. 3, Abschn. II A | [wörtlich, Bild] |
| dto., Griff C♯3 | Ersatzkegel (an gemessene Impedanz angepasst) | Eingangsradius 2,15; Ausgangsradius 11; Länge 940 | mm | Ernoult & Grothe, PDF-S. 4 | [wörtlich, Bild] |
| dto. | Ausgang des Rohrblatts (Ersatzzylinder) | Innendurchmesser 5,3 | mm | Ernoult & Grothe, PDF-S. 6 | [wörtlich, nur Textebene] |
| Heckel (deutsch) | Bohrung | Durchmesser „approximately 4 to 40 mm over a length of 2.5 m“ | mm, m | Petersen u. a. 2021, S. 404 | [wörtlich, Bild] |
| Heckel | Kaminhöhen | „from 0.2 cm to more than 3 cm“ (S. 404); Abstract „from 3 to 31 mm“ | cm, mm | Petersen u. a. 2021, S. 404 / PDF-S. 2 | [wörtlich, Bild] / [wörtlich, Textebene] |
| allgemein | Kamine beim deutschen Fagott | „about 5 mm shorter on average“ als beim französischen | mm | Ernoult & Grothe, PDF-S. 3 (zitiert Kergomard & Heinrich 1975, Nederveen 1998) | [wörtlich, Bild] |

**Rechnung zur Brauchbarkeit** [eigene Rechnung]: Der Ersatzkegel 2,15 → 11 mm über 0,94 m hat den Öffnungswinkel
(11 − 2,15)/940 = 0,0094 (halber Winkel 0,54°); der Kegel nach Petersen (Durchmesser 4 → 40 mm über 2,5 m) hat
(20 − 2)/2500 = 0,0072 im Radius je Länge. Beide sind **nur** Kegel ohne Tonlöcher und ohne S-Bogen-Knick; für eine
Rechnung „modal je Griff“ fehlen die übrigen Löcher (Zahl nicht belegt; Ernoult & Grothe nennen nur die mit Kamin
> 20 mm) und die Bohrung zwischen den Löchern. Mit den neun Löchern
allein lässt sich kein Griff vollständig schließen.

**Wo gesucht, nicht gefunden:** HAL (Ernoult, Petersen, Grothe), OpenWInD-Repository (535 Dateien: **keine**
Fagott-Geometrie, nur Oboe als Beispiel, Trompete „Besson“, Zylinder), Ernoults Begleitseite (keine Dateien), Zenodo (103
Treffer „bassoon“: nur historische Fagottini/Tenorfagotte der FHNW, CC BY 4.0 — siehe Ladeliste), Websuche (Kausel,
Lefebvre/Scavone: nur Tonloch-Theorie, keine Fagottbohrung).

## 2. Oboe — Bohrung und Doppelrohrblatt

### 2a Kennlinie des Doppelrohrblatts

Quelle: Almeida, Vergez, Caussé, arXiv physics/0607011 (JASA 121(1), 2007), Seiten 7–8 am Bild geprüft.

| Instrument | Größe | Zahl | Einheit | Quelle (Seite) | Marke |
|---|---|---|---|---|---|
| Oboe (Naturrohr, Glotin) | Schließdruck p_M (Anpassung, steigender Druck) | 35 | kPa | Fig. 13, S. 8 | [wörtlich, Bild] |
| dto. | k_s (steigend) | 1,04·10¹⁰ | kg m⁻³ s⁻² | Fig. 13, S. 8 | [wörtlich, Bild] |
| dto. | p_M (fallender Druck, Hysterese) | 27 | kPa | Fig. 13, S. 8 | [wörtlich, Bild] |
| dto. | k_s (fallend) | 8,86·10⁹ | kg m⁻³ s⁻² | Fig. 13, S. 8 | [wörtlich, Bild] |
| dto. | größter Fluss q_max (steigend / fallend) | ≈ 0,31 / ≈ 0,25 | l/s | Fig. 13, S. 8 | [abgelesen, ±0,01 l/s] |
| Oboe (zweites Rohr, Vergleich) | Schließdruck | „near 33 kPa“ | kPa | S. 7, Abschn. III B 1 | [wörtlich, Bild] |
| Fagott | Schließdruck | „about 17 kPa“ | kPa | S. 7 | [wörtlich, Bild] |
| Oboe / Fagott | Öffnungsfläche in Ruhe | „around 2 mm²“ / „typically 7 mm²“ | mm² | S. 7 | [wörtlich, Bild] |
| Oboe / Fagott | größter Fluss (Fig. 11, zwei Kurven je Rohr) | ≈ 0,22 und 0,19 / ≈ 0,41 und 0,34 | l/s | Fig. 11, S. 7 | [abgelesen, ±0,02 l/s] |
| Doppelrohrblatt | Druck beim Flussmaximum | „usually situated between 1/4 p_M and 1/5 p_M“ (Elementarmodell: 1/3) | — | S. 8, Abschn. IV A | [wörtlich, Bild] |
| Doppelrohrblatt | Ursache der Abweichung | Druckrückgewinn im konischen „staple“ (Diffusor), Gl. (13) | — | S. 8, Abschn. IV B | [wörtlich, Bild] |
| Modell | Zusammenhang | p_M = k_s·S₀; k_s = q_max⁻¹·(2/3·p_M)^{3/2}·ρ^{−1/2} (Gl. 12) | — | S. 2, S. 8 | [wörtlich, Bild] |

**Gegenrechnung** [eigene Rechnung, ρ = 1,2 kg/m³ angenommen — der Wert der Quelle nicht gelesen]: Aus Gl. (12) folgt
q_max = (2/3·35 000)^{1,5}·1,2^{−0,5}/1,04·10¹⁰ = **0,313 l/s** (abgelesen ≈ 0,31) und für den fallenden Ast **0,249 l/s**
(abgelesen ≈ 0,25) — Tabelle und Abbildung passen zusammen. S₀ = p_M/k_s = **3,37 mm²** (steigend) bzw. **3,05 mm²**
(fallend); der Text nennt „around 2 mm²“ für die Oboe — Widerspruch in der Quelle oder unterschiedliche Rohre (Fig. 11
gegen Fig. 9/13), nicht aufgelöst.

**Gegen die heutige Vorgabe** [eigene Rechnung]: Das Klarinettenblatt der Vorlage schließt bei p_M = 8 kPa; das Oboenrohr
nach Almeida bei 27–35 kPa (Faktor 3,4–4,4), das Fagottrohr bei 17 kPa (Faktor 2,1). Die heutige Öffnung w·H = 12 mm ·
0,41 mm = 4,92 mm² liegt über den 2–3,4 mm² der Oboe und unter den 7 mm² des Fagotts. Der gemessene Blasdruck der Oboe
(Abschnitt 6: 3,4–11,8 kPa) ergibt mit p_M = 8 kPa γ = p_m/p_M = 0,43–1,47, also bei ff **über dem Schließdruck**; mit
p_M = 33 kPa γ = 0,10–0,36. Ob das den Befund „ab E5 über eine Oktave zu tief“ erklärt, muss die LumiViz-Sitzung am Modell
prüfen [eigene Einschätzung].

**Nicht gefunden:** Resonanzfrequenz und Dämpfung eines Doppelrohrblatts als Zahl. Almeida u. a. 2002 (HAL-01161426)
beschreibt Blattresonanz und Masse nur qualitativ (Suche nach „Hz“: 0 Treffer). Eine Websuche nannte 700–1000 Hz für das
Fagottrohr (A. E. Brown, IOA) [nur Zusammenfassung — nicht gelesen].

### 2b Oboenbohrung

- OpenWInD (GitLab Inria, GPL v3) hat `examples/frequential/Oboe_instrument.txt` und `Oboe_holes.txt`; abgelegt als
  **`geometrie_oboe_openwind_beispiel.txt`**. **Nicht gemessen** [eigene Einschätzung]: runde Werte, alle Kamine 5 mm,
  Radius 2 → 8,5 mm bis 0,45 m, dann Sprung auf 10 mm; keine Herkunft in den Dateien.
- Die bisherige Bohrung (Mamou-Mani u. a., Abb. 11) bleibt die einzige gemessene; der **Becher fehlt weiter**.
- **Wo gesucht:** OpenWInD-Baum, Websuche (Plitnik & Strong, Mamou-Mani: schon bekannt), HAL nicht eigens nach Oboe.

## 3. Altsaxophon — Länge, Tonlöcher

| Instrument | Größe | Zahl | Einheit | Quelle (Seite) | Marke |
|---|---|---|---|---|---|
| Selmer Series II Alt, Mundstück Selmer Concept | Gesamtlänge | „about 105 cm“ | cm | Ukshini & Dirckx 2025, S. 3 | [wörtlich, Textebene] |
| dto. | Bezug der Ortsangaben | „measured along the center bore of the instrument, following the curves“; erster Messpunkt „30 mm from the tip of the mouthpiece“ | — | S. 3 | [wörtlich, Textebene] |
| dto. | Registerventile R1, R2 | R1 ≈ 145, R2 ≈ 310 (Abstand von der Mundstückspitze) | mm | Abb. 2, S. 6 | [abgelesen, ±10 mm] |
| dto. | übrige Tonlöcher | eine Reihe von Punkten zwischen ≈ 370 und ≈ 930 mm (Zahl am Bild mit 120 dpi nicht sicher zählbar); Größe nur als Punktdurchmesser „proportionally scaled“ | mm | Abb. 2, S. 6 | [abgelesen, ±10 mm; nicht als Geometrie brauchbar] |

**Antwort:** Ob „about 105 cm“ das Mundstück einschließt, sagt der Satz nicht eindeutig (er steht hinter dem Mundstück im
selben Satz); die Achse der Abb. 2 reicht von der Mundstückspitze bis gut 1000 mm [abgelesen], was für „mit Mundstück“
spricht [eigene Einschätzung]. Radien, Kaminhöhen und genaue Orte der Tonlöcher stehen **nicht** im Aufsatz. Petersen u. a.
2020 rechnen mit „the geometry of a Buffet Crampon alto saxophone [1]“ (S. 6, [wörtlich, Bild]); [1] ist Moers & Kergomard
(Klarinetten-Grenzfrequenz) — die Altsaxophon-Geometrie ist dort also nicht zu erwarten; der Verweis wirkt fehlerhaft
[eigene Einschätzung, Literaturliste S. 10 nur Textebene].

**Wo gesucht:** lokal Ukshini & Dirckx, Petersen 2020; HAL-Liste (Colinot, Doc & Vergez 2015, Kergomard u. a.: nur Titel
gesichtet, nicht gelesen — Doc & Vergez „Oscillation regimes produced by an alto saxophone“ HAL-01229842 könnte Maße
enthalten, siehe Ladeliste).

## 4. Blatt der Saxophone

| Instrument | Größe | Zahl | Einheit | Quelle (Seite) | Marke |
|---|---|---|---|---|---|
| **Tenor**, synth. Blatt Légère 3, künstl. Lippe | Modell | ÿ + 2ξω_r ẏ + ω_r² y = (ω_r²/k_r)·p (Gl. 1) | — | Tonetti & Piana, FA 2025, S. 2871 | [wörtlich, Bild] |
| dto., Lippenlast 0 g | k_r / ω_r / ξ | 6,01·10⁶ / 6,97·10³ / 3,95·10⁻² | Pa/m, rad/s, — | Tab. 1, S. 2874 | [wörtlich, Bild] |
| dto., 250 g | k_r / ω_r / ξ | 1,54·10⁷ / 9,59·10³ / 5,40·10⁻² | dto. | Tab. 1 | [wörtlich, Bild] |
| dto., 500 g | k_r / ω_r / ξ | 1,50·10⁷ / 9,92·10³ / 6,24·10⁻² | dto. | Tab. 1 | [wörtlich, Bild] |
| dto., 750 g | k_r / ω_r / ξ | 1,78·10⁷ / 1,04·10⁴ / 6,27·10⁻² | dto. | Tab. 1 | [wörtlich, Bild] |
| dto., 1000 g | k_r / ω_r / ξ | 1,95·10⁷ / 1,12·10⁴ / 7,71·10⁻² | dto. | Tab. 1 | [wörtlich, Bild] |
| dto., ohne Lippe | zwei Resonanzen | 1104 und 2549 | Hz | S. 2874, Abschn. 4 | [wörtlich, Bild] |
| **Tenor**, 10 Naturrohrblätter (Stärke 2,5 und 3), Mundstück Vandoren TL5 (Bahnöffnung 2,05 mm) | Schließdruck P_M der „generalisierten“ Kennlinie | ≈ 89–119 | hPa | Gazengel u. a. 2025, Fig. 16, S. 12 | [abgelesen, ±2 hPa] |
| dto. | Knickdruck P_e | ≈ 34–46 | hPa | Fig. 16 | [abgelesen, ±1 hPa] |
| dto. | Öffnung in Ruhe S₀₀ (extrapoliert) | ≈ 20–25 | mm² | Fig. 15 | [abgelesen, ±0,5 mm²] |
| dto. | äquivalente Lippenfläche A_r | ≈ 3,2–3,6 | cm² | Fig. 15 | [abgelesen, ±0,1 cm²] |
| **Alt** / Tenor / Sopran / Klarinette | Steife je Fläche K_a (Nederveen) | 8,33·10⁶ / 3,33·10⁶ / 10⁷ / 10⁷ | N m⁻³ | Gaillard u. a. 2024, Tab. A4, S. 28 (nach Nederveen [56]) | [wörtlich, Bild — aus zweiter Hand] |
| Klarinette, Blatt allein | f₁ / Q₁ / K₁ | 1890–2270 (Bank), 2140–2440 trocken, 1530–1890 nass / 30–50 / 2,5–6,7·10⁷ | Hz, —, N m⁻³ | Gaillard u. a. 2024, Tab. A6, S. 28 | [wörtlich, Bild — aus zweiter Hand] |
| Klarinette | Blattbreite | 13,15 | mm | Gaillard u. a. 2024, Tab. A1 | [wörtlich, Bild] |
| Klarinette (Modell) | Blattdämpfung, wirksame Fläche, Bahnsteife | c = 3000 s⁻¹, S_r = 98,6 mm², k_lay = 1,97·10⁶ N/m² | — | Chatziioannou u. a. 2024, JASA EL 4, 033201, PDF-S. 3 | [wörtlich, nur Textebene — nicht gegengeprüft] |

**Umrechnung und Vergleich** [eigene Rechnung]: f_r = ω_r/2π = **1109, 1526, 1579, 1655, 1783 Hz** (0–1000 g). In der
Schreibweise der Vorlage (Dämpfungsterm q_r·ω_r) ist q_r = 2ξ = **0,079 / 0,108 / 0,125 / 0,125 / 0,154**; die Vorgabe
q_r = 0,4 ist 2,6- bis 5-mal größer. Die Steife je Fläche der Vorlage ist p_M/H = 8000/0,41·10⁻³ = **1,95·10⁷ Pa/m** —
gleich dem Tenor-Wert bei 1000 g und 2,3-mal der Altsaxophon-Angabe nach Nederveen (8,33·10⁶). Die Resonanz 1500 Hz der
Vorlage liegt im gemessenen Tenor-Bereich (250–500 g Lippenlast). Gazengels P_M 8,9–11,9 kPa (Tenor, Naturrohr) liegt
über den 8 kPa der Vorlage.

**Vorbehalte** [wörtlich, Bild, Tonetti S. 2875]: „Significant discrepancies are found with the resonance frequency,
stiffness and damping with [18], where inverse modeling similar to [6] was performed on a tenor saxophone reed“; die
Resonanz steigt mit der Lippenlast, „in contrast with the measurements obtained in [5]“ (Dalmont u. a. 1995). Ein
synthetisches Blatt, eine künstliche Lippe, ein Exemplar. Gazengels P_M gehört zur generalisierten Kennlinie (Luftdruck +
Lippen„druck“) und ist nicht ohne Weiteres der Schließdruck im Spiel.

**Nicht gefunden:** gemessene Resonanz und Dämpfung eines **Alt**saxophonblatts; Breite des Saxophonblatts; Muñoz Arancón
u. a. 2016 „Estimation of saxophone reed parameters during playing“ (HAL-01877649, **ohne Datei** auf HAL).

## 5. Tonlochgitter — Grenzfrequenz und Übergang

| Instrument | Größe | Zahl | Einheit | Quelle (Seite) | Marke |
|---|---|---|---|---|---|
| Fagott (Heckel), 1. Register C2–F3 | Grenzfrequenz, vier Verfahren | „nearly constant trend, between 400 and 600 Hz“; früher „typically cite 500 Hz“ | Hz | Petersen u. a. 2021, S. 403 | [wörtlich, Bild] |
| Fagott | Frequenzbänder der Eingangsimpedanz | bis ≈ 500 Hz; 500–2200 Hz; ab ≈ 2200 Hz | Hz | Petersen u. a. 2021, S. 401 | [wörtlich, Bild] |
| Fagott, geschlossene Kamine | Viertelwellen-Resonanz der Kamine | f_chim 1,76–3,33 kHz (9 Löcher, Tab. I); „near 2 kHz“ | kHz | Ernoult & Grothe, Tab. I; PDF-S. 2 | [wörtlich, Bild] / [Textebene] |
| Fagott | Resonanz eines geschlossenen Kamins | f_res ≈ c / (4(h + h_m + h_s) − t_a(S_b/S_a)) (Gl. 6) | — | Petersen u. a. 2021, S. 404 | [wörtlich, Bild] |
| Altsaxophon (Buffet Crampon) | Zellen-Grenzfrequenz f_c^Π | „ranging from 500 Hz for cells near the end of the lattice up to 1500 Hz for the highest cells“ | Hz | Petersen u. a. 2020, S. 7 | [wörtlich, Bild] |
| Altsaxophon, Griff hohes C (geschr. 311 Hz) | Übergangsband f_t^R | ≈ 820–850 | Hz | Petersen 2020, Fig. 4, S. 7 | [abgelesen, ±20 Hz] |
| Altsaxophon, Griff G♯ (geschr. 246 Hz) | Übergangsband f_t^R | ≈ 880–1000 | Hz | Fig. 5, S. 7 | [abgelesen, ±20 Hz] |
| Altsaxophon, hohes C / G♯ | asymmetrische T-Zellen | „between 940 and 1120 Hz“ / „between 930 and 1140 Hz“ | Hz | Petersen 2020, S. 9 | [wörtlich, nur Textebene] |
| Klarinette | Zellen-Grenzfrequenz | „typically range from 1150 Hz to 1450 Hz [8]“ | Hz | Petersen 2020, S. 7 | [wörtlich, Bild] |
| allgemein | Definition Übergangsband | f_min ≤ f_t^R ≤ f_max mit \|R(2πf_min)\| = √2/2, \|R(2πf_max)\| = 1/2 („−3 and −6 dB roll off“) (Gl. 19–21) | — | Petersen 2020, S. 6 | [wörtlich, Bild] |
| allgemein | T-Zelle (Benade-Form) | f_c^T = c/(2πℓ_n) · [2(h_n/ℓ_n)(S_n/s_n)]^{−1/2} (Gl. 22); h_n Kamin, ℓ_n halber Abstand, S_n Hauptbohrung, s_n Loch | — | Petersen 2020, S. 6 | [wörtlich, Bild] |
| allgemein | Π-Zelle | f_c^Π = c/(2πd_n) · [2(K_n + K′_{n+1})]^{−1/2}, K_n = (h_n/d_n)(S_n/s_n) (Gl. 25), zweite Näherung Gl. (26) | — | Petersen 2020, S. 6–7 | [wörtlich, Bild] |

**Antwort zur Vorgabe** [eigene Rechnung/Einschätzung]: 1500 Hz trifft die Klarinette am oberen Rand (1150–1450 Hz), liegt
beim Altsaxophon 35–75 % über den gemessenen Bändern (0,85–1,1 kHz) und beim Fagott beim Dreifachen (400–600 Hz). Für das
Saxophon gibt die Quelle **keine** feste Grenze, sondern einen Verlauf mit dem Griff („the cutoff increases substantially
with increasing notes on the scale“, S. 7, [wörtlich, Bild]). Für den Exponenten 8 des Übergangs gibt es in den gelesenen
Quellen **keinen** Beleg; messbar ist das Band zwischen −3 dB und −6 dB des Reflexionsfaktors. **Oboe:** keine Grenzfrequenz
als Zahl gefunden (Websuche: Benades Buch nenne Werte [nur Zusammenfassung]). **Benade 1960, Keefe 1982/1990** im Original
nicht gelesen (nicht frei); die Gleichungen oben sind Petersens Fassung.

## 6. Blasdruck am Spieler je Dynamik

Quelle: Fuks & Sundberg, „Blowing pressures in reed woodwind instruments“, KTH TMH-QPSR 3/1996, 41–57, Volltext als HTML
(Dissertation Fuks, Teil 1). Messung: Drucksonde (Gaeltec 7Sb) im Mundwinkel, je **zwei Berufsspieler**, Arpeggio legato
in pp/mp/mf/ff. Alle Tabellen A1–A8 (Mittel und Streuung je Ton) [wörtlich, HTML] → **`blasdruck_fuks_sundberg_1996.tsv`**
(erzeugt mit `fuks_tabellen.py`; 1 cm H₂O = 0,0980665 kPa).

| Instrument (Spieler) | pp | mp | mf | ff | Einheit | Marke |
|---|---|---|---|---|---|---|
| Klarinette Cl1 (Tab. A1, 19 Töne) | 2,26–2,84 | 2,55–3,33 | 3,04–4,31 | 3,63–6,37 | kPa | [eigene Rechnung aus wörtlich] |
| Klarinette Cl2 (A2) | 2,45–3,24 | 2,75–3,43 | 3,04–4,22 | 3,92–5,88 | kPa | dto. |
| Altsaxophon Sx1 (A3, 15 Töne) | 1,96–2,55 | 1,96–2,94 | 2,06–3,92 | 2,45–5,98 | kPa | dto. |
| Altsaxophon Sx2 (A4) | 1,77–2,26 | 1,77–2,45 | 1,57–2,75 | 2,45–5,30 | kPa | dto. |
| Oboe Ob1 (A5, 15 Töne) | 3,82–4,90 | 3,43–5,20 | 3,73–6,08 | 4,02–7,85 | kPa | dto. |
| Oboe Ob2 (A6) | 3,82–5,00 | 3,73–5,59 | 3,73–7,65 | 4,90–11,77 | kPa | dto. |
| Fagott Bn1 (A7, 19 Töne) | 1,27–3,24 | 1,47–3,73 | 1,47–4,71 | 2,26–6,37 | kPa | dto. |
| Fagott Bn2 (A8) | 1,27–2,75 | (1,47–3,73 — siehe unten) | 1,18–2,84 | 1,67–4,31 | kPa | dto. |

Dazu [wörtlich, HTML]: Klarinette „The pressure ranges from 20 to 55 cm H₂O“, Stufen „3 to 9 cm H₂O“ (ff bis 15);
Altsaxophon Stufen „approximately from 4.0 to 6.0 cm H₂O“; Oboe „35 to 95 cm H₂O and from 41 to 124 cm H₂O“; Fagott „12 to
90 cm H₂O and from 13 to 52 cm H₂O“; Doppelrohr: „pressure tends to be increased continuously with pitch“. Instrumente
(Tab. B1): Cl Buffet-Crampon Prestige; Sx Yamaha YAS855 bzw. Super Action II, Blätter 3,5; Ob Marigaux bzw. deutsches
System; Bn Fox bzw. Heckel (österr. System).

**Auffälligkeiten in der Quelle** [aus der eigenen Tabelle gezählt]: (a) Tab. A8, Zeile **mp** von Bn2 ist in allen 19
Mittelwerten **identisch** mit der mp-Zeile von Bn1 (A7) und liegt bei 17 von 19 Tönen über der mf-Zeile von Bn2 (2 gleich)
— sehr wahrscheinlich ein Kopierfehler der HTML-Fassung; die Streuungen unterscheiden sich. (b) Bei Sx2 liegt pp bei 6 von
15 Tönen über oder gleich mp (die tiefsten und die letzten Töne des Arpeggios). (c) Ob die Tonnamen der Saxophone klingend oder notiert sind, sagt die Seite
nicht; „Eb3“ als tiefster Ton passt zu klingend (notiert wäre das unter dem Umfang) [eigene Einschätzung].

**MIPCAT:** nicht neu gelesen; Stand nach `rohr/ic/recherche/2026-10-26_aufnahmen_blaeser.md` B7 (Lizenz cc-by-4.0
[wörtlich dort], Inhalt [nur Zusammenfassung dort]).

---

## Gelesene Dokumente (Regel 12)

| Autor(en), Jahr, Titel | URL | Datei | erste Seite geprüft |
|---|---|---|---|
| A. Ernoult, T. Grothe: „Experimental study of the effects of the long chimney of a closed tonehole on the sound of a bassoon“ (HAL v4, „6 September 2024“; JASA 2023) — CC BY 4.0 (HAL) | https://hal.science/hal-03789436/document | `abrufe/Ernoult_Grothe_2023_Fagott_Kamine.pdf` | Titel aus HAL-Metadaten; S. 3–4 am Bild |
| E. A. Petersen, T. Colinot, F. Silva, V. H.-Turcotte: „The bassoon tonehole lattice: Links between the open and closed holes and the radiated sound spectrum“, JASA 150(1), July 2021 — hal-authorisation-v1 | https://hal.science/hal-03365402/document | `abrufe/Petersen_2021_Fagott_Tonlochgitter.pdf` | Titel HAL; Kopfzeile S. 401–404 am Bild |
| A. Almeida, C. Vergez, R. Caussé: „Quasi-static non-linear characteristics of double-reed instruments“ (arXiv physics/0607011; HAL-00083699; JASA 121(1) 2007) | https://arxiv.org/pdf/physics/0607011 | `abrufe/Almeida_Vergez_Causse_2007_Doppelrohrblatt_Kennlinie.pdf` | Titel HAL; S. 7–8 am Bild |
| A. Almeida, C. Vergez, R. Caussé, X. Rodet: „Physical study of double-reed instruments for application to sound-synthesis“, 2002 | https://hal.science/hal-01161426/document | `abrufe/Almeida_2002_Doppelrohrblatt_Synthese.pdf` | nur Treffersuche; Titel HAL |
| D. Tonetti, E. Piana: „Imaging-based saxophone reed modelling“, Forum Acusticum/Euronoise 2025, S. 2871–2875, DOI 10.61782/fa.2025.0442 — CC BY 3.0 (S. 2871) | https://dael.euracoustics.org/confs/fa2025/data/articles/000442.pdf | `abrufe/FA2025_000442.pdf` | ja, Bild |
| B. Gazengel, J.-P. Dalmont, A. Gaillard, E. Brasseur, P.-A. Taillard: „Characterization of single reed mouthpiece interaction in quasi-static regime“, Acta Acustica 2025, 9, 5 — CC BY 4.0 (HAL) | https://hal.science/hal-04899039/document | `abrufe/Gazengel_2025_Blatt_Mundstueck_quasistatisch.pdf` | Kopfzeile S. 12 am Bild; Titel HAL |
| A. Gaillard, V. Koehl, B. Gazengel: „Theoretical and experimental studies about single cane reeds: a review“, Acta Acustica 2024, 8, 63 — CC BY 4.0 (HAL) | https://hal.science/hal-04792444/document | `abrufe/Gaillard_2024_Blatt_Uebersicht.pdf` | Kopfzeile S. 28 am Bild; Titel HAL |
| B. Gazengel, J.-P. Dalmont: „Mechanical response characterization of saxophone reeds“, 2011 (Forum Acusticum Aalborg) | https://hal.science/hal-00607928/document | `abrufe/Gazengel_Dalmont_2011_Saxophonblatt_mechanisch.pdf` | nur Treffersuche (14 Tenorblätter; Werte nur relativ) |
| B. Gazengel, J.-P. Dalmont: „Experimental characterisations of single cane reeds“, 2019 | https://hal.science/hal-02466913/document | `abrufe/Gazengel_Dalmont_2019_Blatt_Charakterisierung.pdf` | nur Treffersuche, keine Zahlen gefunden |
| V. Chatziioannou, M. Pàmies-Vilà, A. Hofmann: „Physics-based playability maps for single-reed woodwind instruments“, JASA Express Lett. 4, 033201 (2024) — CC BY (Textebene) | https://pub.mdw.ac.at/media/content_files/033201_1_10.0025281.pdf | `abrufe/mdw_033201_10.0025281.pdf` | Kopf nur Textebene |
| M. Pàmies-Vilà, A. Hofmann, V. Chatziioannou: „Strain to Displacement Calibration for Single-Reeds Using a High-Speed Camera“, ISMA 2017 | https://isma2017.cirmmt.mcgill.ca/proceedings/pdf/ISMA_2017_paper_8.pdf | `abrufe/ISMA2017_paper8.pdf` | Kopf nur Textebene; Klarinette, keine Blattparameter — nicht verwendet |
| L. Fuks, J. Sundberg: „Blowing pressures in reed woodwind instruments“, KTH TMH-QPSR 3/1996, 41–57 (HTML) | https://www.speech.kth.se/music/publications/leofuks/thesis/paper1/ifuks4.html | `abrufe/kth_fuks_paper1.html` | ja (Kopfzeile des HTML) |
| lokal: Petersen, Colinot, Kergomard, Guillemain, Acta Acustica 2020, 4, 13 | — | `…\quellen\rohrblatt-rohr\Petersen_et_al_2020_ActaAcustica_4_13_Saxophon.pdf` | S. 3, 6, 7 am Bild |
| lokal: Ukshini, Dirckx, Acoustics 2025, 7, 15 | — | `…\quellen\rohrblatt-rohr\Ukshini_Dirckx_2025_Acoustics_7_15_Altsaxophon.pdf` | S. 6 am Bild |

Seitenbilder liegen unter `seiten/`, Hilfsskripte (`owbaum.py`, `owholen.py`, `laden.py`, `pruefsummen.py`,
`fuks_tabellen.py`) und Zwischentexte (`eg_s14.txt`, `kth_fuks_text.txt`, `kopf_*.txt`) im Ergebnisordner.

## Ladeliste (gesperrt, zu groß oder Aufnahmen — nichts davon geladen)

| Dateiname (Vorschlag) | URL | Größe | Lizenz / Vermerk | wozu |
|---|---|---|---|---|
| `Grothe_2014_Fagott_Dissertation.pdf` | https://d-nb.info/1068447982/34 (URN urn:nbn:de:bsz:14-qucosa-150193) | unbekannt | Qucosa/DNB, nicht gelesen | **wahrscheinlich die vollständige Fagottbohrung** („one bassoon bore was measured …“ [nur Zusammenfassung]) — Server antwortete nicht |
| `Nederveen_1969_Woodwind.pdf` | https://repository.tudelft.nl/file/File_93634b71-ef90-4077-bbcb-57bf56007471 | > 20 MB | „strictly personal use“ (TU Delft, wörtlich) | Tabellen zu Holzblasinstrumenten, Blattsteife (Quelle von Tab. A4 bei Gaillard) |
| `Doc_Vergez_2015_Altsaxophon.pdf` | https://hal.science/hal-01229842/document | unbekannt | hal-authorisation-v1 | Altsaxophon-Modell, evtl. Blatt- und Rohrwerte (nicht gelesen) |
| `Colinot_2020_Altsaxophon_Zweistufig.pdf` | https://hal.science/hal-02549931/document | unbekannt | hal-authorisation-v1 | Altsaxophon-Parameter (nicht gelesen) |
| FHNW Fagottini/Tenorfagotte (z. B. Zenodo 7699966, 3311979, 4460187) | https://zenodo.org/records/… | je Datensatz | CC BY 4.0 (Zenodo-Feld, API) | Bohrungen **historischer** kleiner Fagotte — kein modernes Fagott |
| Aufnahmen Iowa MIS, TinySOL, VSCO 2 CE, VCSL, MIPCAT | siehe `rohr/ic/recherche/2026-10-26_aufnahmen_blaeser.md` (A1, A2, B1, B3, B7) | TinySOL 1,03 GB; MIPCAT-Beispiel 449 MB; Iowa/VSCO/VCSL je Instrument | Iowa „without restrictions“; TinySOL cc-by-4.0; VSCO 2 CE, VCSL CC0; MIPCAT cc-by-4.0 (alle wörtlich dort) | Bezug M1–M5 — **in diesem Lauf nicht neu geprüft**, Angaben aus dem älteren Bericht |

## Was nicht geliefert ist

- **Fagott:** vollständige Bohrung und alle Tonlöcher (nur die 9 Löcher mit Kamin > 20 mm, dazu Ersatzkegel).
- **Oboe:** gemessene Bohrung mit Becher; Tonlöcher; Resonanz und Dämpfung des Doppelrohrblatts; Grenzfrequenz des Gitters.
- **Altsaxophon:** Länge ohne Mundstück; Tonlöcher in Zahlen (Ort, Radius, Kamin).
- **Saxophonblatt:** Resonanz und Dämpfung eines **Alt**blatts; Blattbreite.
- **Tonlochgitter:** Benade und Keefe im Original; eine Quelle für die Form des Übergangs.

## Was die LumiViz-Sitzung selbst nachprüfen muss

1. Ernoult & Grothe, Tab. I: die Spalte „distance“ ist Abstand „to the entrance“ — Eingang des Fagotts (S-Bogen-Ansatz) oder
   Rohrblatt? Der Text sagt es nicht deutlicher.
2. Almeida 2007: Widerspruch S₀ = p_M/k_s = 3,0–3,4 mm² gegen „around 2 mm²“; die Luftdichte der Quelle.
3. Fuks & Sundberg Tab. A8 (Bn2, mp): Kopierfehler gegen die PDF-Fassung des TMH-QPSR prüfen, bevor die Zeile benutzt wird.
4. Die Ablesungen aus Abbildungen (Ukshini Abb. 2, Petersen 2020 Fig. 4/5, Almeida Fig. 11/13, Gazengel Fig. 15/16) bei
   Bedarf an größerem Bild nachmessen.
5. Die Werte zu Abschnitt 4 sind für **Tenor** gemessen; die Übertragung auf Alt und Sopran ist eine Entscheidung der Sitzung.
6. Petersen 2021 S. 9 und Petersen 2020 S. 9 (Werte der asymmetrischen T-Zellen) nur aus der Textebene — am Bild prüfen.
