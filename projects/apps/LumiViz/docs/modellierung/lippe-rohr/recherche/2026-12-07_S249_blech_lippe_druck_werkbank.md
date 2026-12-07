> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag `2026-12-07_41_blech_lippe_druck_schwelle` (gestellt in LumiViz S249, Teilschritt 34m-5), Lauf 2026-12-07 12:44–13:00, claude-opus-5-5.
> **Unverändert abgelegt in S249** — nur dieser Kopf ist dazugekommen. Die Skripte des Laufs liegen im Ordner gleichen Namens, die gelesenen PDFs unter `…\cmake\quellen\lippe-rohr\` (die zwei Beiträge des Forum Acusticum 2023 dort nach Autor benannt).
>
> **Gegengelesen in S249** (an den Seitenbildern des Laufs und am Text der abgelegten PDFs):
> - **Doc u. a. 2023 Tab. I (gedruckt S. 8) und Tab. II (gedruckt S. 30) — stimmen:** Schwellen 1047 / 1788 / 2477 / 3158 / 4109 Pa
>   (Median, vier Trompeter, Naturton 2–6); p_b 1256 … 4931 Pa, f_l 235 … 703 Hz, h0 0,242 … 0,168 mm, L 12 mm, Q 20, µ 9.
> - **Gilbert u. a. 2018 S. 1070 — stimmt:** vier Posaunisten, je zwei Folgen, *piano*, Sonde zwischen den Lippen; Abb. 4 grün
>   = Bass, blau = Tenor 601; die oberen Punkte am Bild bei rund 5750 und 5100 Pa. **Die acht Werte aus Mattéoli Abb. 4
>   (Bericht S249 §5) sind die der Bassposaune** — dort berichtigt.
> - **Fletcher & Tarnopolsky 1999 — Wortlaute in der Textebene gefunden** (7 / 8 / 4 Pa/Hz; 15 dB je Verdopplung; rund 25 kPa).
>   Die Punkte aus Abb. 1 und 4 sind nicht nachgemessen.
> - **Fréour u. a. 2020 Gl. (15) — stimmt** (Q 3, µ 2 kg/m², y0 0,1 mm, b 8 mm). **Myers u. a. 2010 Abb. 5 — stimmt** (zehn Werte).
> - Nicht nachgeprüft: Velut 2016 Abb. 12.3, Petiot u. a. 2023 Tab. 1 / 2, Fréour u. a. 2022 Tab. 3, die Händlerseite zum
>   Denis Wick 6BS.

# Bericht: Blechblasinstrumente — Lippenwerte, Blasdruck, Schwelle, Mundstück der Posaune, Pegel, Schmettern

> **Auftrag:** `auftraege/2026-12-07_41_blech_lippe_druck_schwelle.md`  
> **Datum:** 2026-12-07  
> **Modell:** claude-opus-5-5  
> **Reichweite:** 18 Websuchen (Suchmaschine), 4 Abfragen der HAL-Schnittstelle (`api.archives-ouvertes.fr`), 31 Abrufe
> mit `curl` (Liste mit Prüfsummen in `abrufe/INDEX.md`), davon 17 PDFs gelesen. **Nicht erreicht:** Elliott & Bowsher
> 1982 (nur hinter Bezahlschranke, kein freier Abzug gefunden); Myers u. a. 2012 (core.ac.uk antwortet `curl` mit 403);
> Fréour u. a. 2022 beim Verlag (403, dafür die HAL-Fassung gelesen); Campbell, Chick & Myers 2014 (HBSJ, TLS-Fehler);
> vier IOA-Proceedings (404, obwohl die Suchmaschine sie führt); Meyer, „Akustik und musikalische Aufführungspraxis“
> (Buch, nicht frei). Kein Browser, kein Unteragent. Die 30 lokalen Arbeiten aus S249 sind nicht noch einmal gelesen,
> außer Mattéoli u. a. 2021 für eine Stichwortsuche (welche Posaune).

## 0. Das Wichtigste in Kürze

| Lücke | Antwort in einem Satz |
|---|---|
| 1 Elliott & Bowsher 1982 | Nicht erreicht; aus zweiter Hand nur die Lippenwerte f_L 200 Hz, 1/µ 0,2 m²/kg, Q 0,5 „an der Wange gemessen“ (Velut u. a. 2017 Tab. 1). |
| 2 Lippe der Trompete | **Gefunden:** Doc, Vergez & Hannebicq 2023 (JASA 153) bringen gemessene Schwellen an vier Trompetern (Naturton 2–6) und einen vollständigen Satz für das Modell mit einem Freiheitsgrad, der an diese Schwellen angepasst ist; dazu drei weitere Sätze (Fréour 2020/2022, Petiot 2023) und gemessene Schwellen dreier Spieler bei Fletcher & Tarnopolsky 1999. |
| 3 Gilbert, Leblanc, Vergez 2018 | Gelesen: vier Posaunisten, je zwei Durchgänge, Naturton 1–8 in erster Lage, *piano*, statischer Mundruck über eine Sonde zwischen den Lippen, gemittelt — und **die acht Werte, die Mattéoli 2021 zeigt, sind die der Bassposaune**, nicht der Tenorposaune. |
| 4 Horn / Alphorn | Keine Lippenwerte, keine Schwelle, kein Blasdruck gefunden; der Bariton-Saxhorn wird bei Velut (2016, 2017) mit **demselben** Satz wie die Posaune gerechnet. |
| 5 Blasdruck je Ton und Stärke | Für die Trompete drei Messreihen am Spieler (Fletcher & Tarnopolsky 1999; Velut 2016 Kap. 12; Doc u. a. 2023), für die Posaune nur *piano* (Gilbert u. a. 2018); für das Horn nichts. |
| 6 Pegel über den Umfang | Nur Trompete: dB(A) in 1 m über dem Blasdruck je Ton (Fletcher & Tarnopolsky 1999 Abb. 1–3); Horn und Posaune nur aus Zusammenfassungen. |
| 7 Mundstück der Tenorposaune | Denis Wick 6BS: Engnis 6,66 mm, Kessel 25,40 mm, Rückbohrung „V-type“ — keine Längen, kein Verlauf der Rückbohrung gefunden. |
| 8 Schmettern | Myers u. a. 2012 nicht erreicht; Brassiness-Potential B für zehn tiefe Instrumente aus Myers u. a. 2010 (Vienna Talk) gelesen, nichts für Flügelhorn, Horn, Alphorn. |

**Schlussfrage (Abschnitt 9):** Für die **Trompete ja** — mit einer benannten Einschränkung (der Satz ist an dieselben
Schwellen angepasst, an denen er geprüft würde; unabhängig prüfen lässt er sich an Fletcher & Tarnopolsky 1999). Für das
**Alphorn nein**.

## 1. Elliott & Bowsher 1982

**Antwort:** Die Arbeit selbst war nicht zu bekommen; was andere über sie sagen, steht unten.

| Quelle | Seite | Angabe | Belegkraft | Marke |
|---|---|---|---|---|
| Velut, Vergez, Gilbert, Djahanbani 2017, Tab. 1 | PDF-S. 8 (Manuskript S. 7) | Elliott & Bowsher 1982: h0 N/A, W N/A, f_l 200 Hz, µ⁻¹ 0,2 m²·kg⁻¹, Q_l 0,5, „Q_l measured on cheek“ | aus zweiter Hand | [wörtlich] am Seitenbild |
| Fletcher & Tarnopolsky 1999 | S. 877 | „The measurements of Elliott and Bowsher suggest that m ∝ 1/T“ (Masse der Lippe umgekehrt zur Spannung) | aus zweiter Hand | [wörtlich] |
| Fletcher & Tarnopolsky 1999 | S. 879 | die berechnete Form des Flusses sei „in good qualitative agreement with the mouthpiece pressure measurements of Elliott and Bowsher“ | aus zweiter Hand | [wörtlich] |

Blasdruck, mittlerer Fluss und mittlerer Spalt je Ton und Stärke, Messkette und Zahl der Spieler: **nicht gefunden.**
Suchwege: Websuche nach Titel und Zitat (zwei Suchen; nur Literaturlisten, kein Volltext), IOA-Beitrag von Bowsher
„Towards an understanding of how brass instruments work“ (vom Suchindex geführt, beim Abruf 404). → Ladeliste.

## 2. Lippe der Trompete (Modell mit einem Freiheitsgrad)

**Antwort:** Es gibt einen vollständigen, an Messungen am Spieler angepassten Satz (Doc u. a. 2023) und drei weitere Sätze
von Modellwerten; gemessene Schwellen an der Trompete liegen aus zwei unabhängigen Gruppen vor.

### 2.1 Gemessene Schwellen an der Trompete

**Doc, Vergez & Hannebicq 2023**, Tab. I (PDF-S. 9, Manuskript S. 8), am Seitenbild gelesen
(`seiten/Doc_Vergez_Hannebicq_2023_InverseLipsTru_S0009_100dpi.png`):

| Naturton | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|
| Note (Tabelle, geschrieben, französische Oktavzählung) | C3 | G3 | C4 | E4 | G4 |
| klingend, gleichstufig A = 440 Hz [eigene Rechnung] | B♭3 233 Hz | F4 349 Hz | B♭4 466 Hz | D5 587 Hz | F5 698 Hz |
| Median der Schwelle p_mth^exp | **1047 Pa** | **1788 Pa** | **2477 Pa** | **3158 Pa** | **4109 Pa** |
| Spannweite min–max (Abb. 4, PDF-S. 10, abgelesen ±0,05 kPa) | 0,83–1,35 kPa | 1,40–2,07 kPa | 1,77–2,92 kPa | 2,48–4,10 kPa | 3,45–5,32 kPa |

- Messkette [wörtlich, PDF-S. 6]: Trompete Yamaha YTR 1335, Mundstück **Bach 1-1/2 C**; dünnes Röhrchen im Mundwinkel an
  einem Endevco 8510B-5, Druck im Kessel mit einem zweiten Sensor gleicher Bauart.
- Spieler [wörtlich, PDF-S. 7–8]: „four amateur trumpeters“, „experienced amateur musicians“; Aufgabe Crescendo und
  Decrescendo von *ppp* bis *fff* auf Naturton 2–6, mehrmals wiederholt; Ausreißer entfernt.
- Kriterium [wörtlich, PDF-S. 8]: „the minimum air pressure measured in the mouth of the musician that allows to sustain
  a sound“.
- Die Zuordnung „C3 = klingend B♭3“ folgt aus den Lippenfrequenzen der Tab. II (235 / 340 / 467 / 586 / 703 Hz) und aus
  „registers 2 to 6 of a B♭ trumpet“ [eigene Einschätzung].
- Marke der Belegkraft: **gemessen am Spieler**.

**Fletcher & Tarnopolsky 1999**, Abb. 4 (S. 876), Rasterbild aus dem Scan, Achsen aus den Gitterlinien, Punktmitte von
Auge (`seiten/fletcher_abb4_300dpi-3.png`; Rasterweite 0,73 px/Hz und 83 px/kPa, Fehler der Ablesung rund ±5 Hz und
±0,05 kPa):

| Spieler | Punkte (Frequenz Hz → Schwelle kPa) |
|---|---|
| GC (Berufsmusiker, schalltoter Raum) | 178 → 1,6; 264 → 2,0; 350 → 2,8; 522 → 4,0; 696 → 4,8; 1043 → 7,0 |
| NH (Amateur) | 236 → 1,6; 353 → 2,2; 493 → 4,0; 694 → 6,0; 927 → 7,0 |
| KB (Amateur) | 264 → 1,0; 394 → 1,5; 523 → 1,7; 782 → 2,4; 1043 → 4,0 |

- [wörtlich, S. 877]: Schwelle p0(f) ≈ K f mit „a value of about 7 Pa/Hz for K in the case of player GC, 8 Pa/Hz for NH,
  and 4 Pa/Hz for KB“.
- [wörtlich, S. 874]: drei Spieler, Standard-B♭-Trompeten; Katheter von etwa 2 mm im Mundwinkel, Bourdon-Manometer,
  gegen ein Wassermanometer geeicht; Notenfolge „CFCF …“ über den ganzen Umfang, je Ton von *pianissimo* bis zum
  *fortissimo*-Grenzwert.
- Marke: **gemessen am Spieler**.

**Vergleich an denselben Tönen** [eigene Rechnung, linear zwischen den Punkten von Fletcher interpoliert]:

| klingend | Doc 2023 Median | GC | NH | KB |
|---|---|---|---|---|
| B♭3 233 Hz | 1,05 kPa | 1,86 kPa | 1,6 kPa (236 Hz) | keine Messung (erster Punkt: 264 Hz → 1,0 kPa) |
| B♭4 466 Hz | 2,48 kPa | 3,61 kPa | 3,7 kPa | 1,61 kPa |
| F5 698 Hz | 4,11 kPa | 4,8 kPa | 6,0 kPa | 2,17 kPa |

Doc liegt in der Spanne der drei Spieler von Fletcher, eher am unteren Rand. Die Streuung zwischen Spielern ist rund ein
Faktor 2 (Fletcher S. 875: „a range of about a factor of 2 in the slope“).

**Velut 2016** (Dissertation), Abb. 12.3 (PDF-S. 125, gedruckt 124), vier Trompeter, Naturton 2–7: die untere Hülle der
Messpunkte (kleinster Mundruck, mit dem der Ton noch klingt), abgelesen am Seitenbild (±0,3 kPa): geschrieben C4 0,7 /
G4 1,4 / C5 2,1 / E5 2,8 / G5 3,4 / B♭5 5,2 kPa. Sehr nahe an Doc Tab. I — Doc dankt Velut ausdrücklich für die Versuche
„during the PhD of Lionel Velut“ (PDF-S. 32); vermutlich **dieselbe Messkampagne**, also keine unabhängige Bestätigung
[eigene Einschätzung].

**Fréour, Masuda, Cochelin, Vergez 2023** (FA 2023), Abb. 1 (S. 384): ein Spieler, B♭4 als Crescendo; der Ton setzt bei
rund **1,2 kPa** Mundruck ein (abgelesen, ±0,05 kPa), gemessen bis 3 kPa. Ein Spieler, ein Ton — unter der kleinsten
Schwelle bei Doc für B♭4 (1,77 kPa). Marke: gemessen am Spieler.

### 2.2 Lippensätze der Trompete

| Quelle | f_L | µ kg/m² | Q | Breite | Ruhespalt h0 | Herkunft je Wert | Marke |
|---|---|---|---|---|---|---|---|
| **Doc u. a. 2023 Tab. II** (PDF-S. 31) | 235 / 340 / 467 / 586 / 703 Hz (Naturton 2–6) | 9 | 20 | 12 mm | 0,242 / 0,218 / 0,190 / 0,172 / 0,168 mm | µ, Q, L **gewählt**; h0 und f_L je Ton durch lineare Stabilitätsanalyse so bestimmt, dass die Schwelle des Modells gleich der Messung (Tab. I) ist („least effort“: Minimum des U je Naturton) | Modellwert, **an gemessene Schwellen angepasst** |
| Fréour u. a. 2020 Gl. (15) (PDF-S. 11); dieselben Werte Fréour u. a. 2022 Tab. 2 | 382,18 Hz für B♭4 (aus der Stabilitätsanalyse) | 2 | 3 | 8 mm | 0,1 mm | „Following recent literature on the subject [17]“ = Velut u. a. 2017 | Modellwert |
| Fréour u. a. 2022 Tab. 3 (PDF-S. 16) | 414 Hz (B♭4) | 2,46 | 5,25 | 12,78 mm | 0,078 mm | einer von 100 Sätzen, ausgewählt, weil sein Verzweigungsdiagramm die Messung eines Spielers (‖p‖ über p0, 1–4 kPa) schneidet; Start der beschränkten Fortsetzung, entlang der Lösung dann Q 2,9–5 | Modellwert, an einen Spieler herangeführt |
| Petiot, Roatta, Fréour, Arimoto 2023 (FA 2023) Tab. 2 (S. 377) | je Naturton, ±30 Cent | **1,3** | [4; 6] | **10 mm** | **0,5 mm** | „adjusted manually by checking the convergence of the simulations“; dazu Pm 8000 Pa | Modellwert |
| Rodet & Vergez 1996 (aus Velut u. a. 2017 Tab. 1) | 428,4 Hz | 1,49 (µ⁻¹ 0,67) | 2,88 | N/A | N/A | „Trumpet; adjusted for simulation“ | aus zweiter Hand |
| Freour u. a. 2025 (ISMRA, künstliche Lippen eines Spielautomaten) | 350 Hz (für B♭4) | 0,83 | 4 | — | — | an künstliche Lippen angepasst, nicht menschliche | Modellwert, künstlicher Mund |

Am Seitenbild geprüft: Doc Tab. II, Fréour 2020 Gl. (15), Fréour 2022 Tab. 3, Petiot 2023 Tab. 1 und 2, Velut 2017 Tab. 1.

Hinweise zu den Sätzen:

- **Doc Tab. II, p_b:** die Zeile p_b (1256 / 2146 / 2973 / 3790 / 4931 Pa) ist **nicht** die Schwelle, sondern der Druck
  der Klangsynthese, „threshold values p_mth^exp obtained experimentally increased by 20%“ (PDF-S. 28); nachgerechnet:
  1047 · 1,2 = 1256, 1788 · 1,2 = 2146 [eigene Rechnung].
- **Doc, Wahl von µ und Q:** Abb. 9 (PDF-S. 22) zeigt, dass jedes Paar (Q, µ) auf einer Geraden die Schwelle eines
  Naturtons trifft — „choosing a large lip mass µ in the model implies a high quality factor Ql“ (PDF-S. 21). Der Satz
  µ 9 / Q 20 ist eine Wahl auf dieser Geraden, kein Messwert der Lippe. Die gemessene Güte menschlicher Lippen liegt bei
  0,5–2 (Velut u. a. 2017 PDF-S. 9, Manuskript S. 8, nach Gazengel 2007 und Newton 2008).
- **Petiot 2023, Ruhespalt:** Tab. 1 (S. 376, „typical value“) nennt 0,05 mm, Tab. 2 (S. 377, die verwendeten Werte)
  0,5 mm — ein Widerspruch in der Quelle.
- **Lippe V der Vorlage** (µ 1,3, Q 5, 10 mm, 0,29 mm; S249 §2.2: „ihr µ steht in keiner der gelesenen Arbeiten“):
  µ 1,3, Breite 10 mm und Q in [4; 6] stehen in **Petiot u. a. 2023 Tab. 2**; der Ruhespalt dort ist 0,5 mm, nicht 0,29 mm
  [eigene Einschätzung zur Herkunft].
- Velut u. a. 2017 PDF-S. 9 (Manuskript S. 8) begründet die hohe Güte (7) im Modell [wörtlich]: „preliminary analysis carried out with Ql ≈ 1
  showed very unrealistic pressure thresholds (order of magnitude: 10⁴ to 10⁵ Pa)“.

### 2.3 Nicht weiter verfolgt (Spuren aus dem Auftrag)

- Petiot & Gilbert 2013 (Acta Acustica 99): die HAL-Seite (hal-00810891) führt kein PDF; nicht gelesen. Die Lippenwerte
  der Gruppe stehen in Petiot 2023 (oben).
- Petiot u. a. Inter-Noise 2024, Tournemenne u. a., Kemp u. a., Cullen u. a. 2000 (Trompete): nicht gelesen. Cullen u. a.
  2000 ist als PDF abgelegt, die Textebene ist unlesbar (Typ-3-Schriften); laut Velut u. a. 2017 Tab. 1 betrifft sie
  künstliche Lippen an der **Posaune** (Werte unten in 4.).

## 3. Gilbert, Leblanc, Vergez 2018 — die Schwellen der Posaune

**Antwort:** Gemittelt über vier Posaunisten, je zwei Folgen der Naturtöne 1–8 in erster Lage, *piano*, als statischer
Mundruck; Mattéoli 2021 zeigt davon die Werte der **Bassposaune**.

[wörtlich, S. 1069–1070]: „il a été demandé à plusieurs trombonistes expérimentés (4) de jouer les 8 premiers régimes en
1ère position (du Bb1 au Bb4) à une nuance piano, soit un niveau sonore faible. La nuance était qualitativement contrôlée
par le tromboniste par l'observation en direct de l'amplitude du signal acoustique rayonné en champ proche (50 cm hors
pavillon). […] la prise de pression dans la bouche (sonde coincée entre les deux lèvres à côté de l'embouchure. […] Les
résultats sont obtenus après avoir moyenné sur les 4 trombonistes, chacun ayant réalisé 2 séquences.“ Vorher (S. 1069):
„Mesurer expérimentalement des fréquences et pressions de seuil avec exactitude est extrêmement difficile. Si ceci
semble même impossible avec un musicien, cela a été fait pour une petite plage de paramètre de contrôle avec une bouche
artificielle“.

Die Instrumente [wörtlich, Legende Abb. 2, S. 1068]: „TrbTenor Courtois 601 + embCourtois8“ und „TrbBasse Courtois +
embHolton181“; Bohrung 12 mm (Tenor) und 13,5 mm (Bass). Mattéoli u. a. 2021 S. 2 rechnet an einer „bass trombone
(A. Courtois Legend AC502)“ und nennt die Schwellen „for the exact same trombone“ (PDF-S. 5) [wörtlich, lokale Datei].

**Abb. 4 (S. 1070), vermessen:** Rasterbild bei 400 dpi (`seiten/cfa_abb4_400dpi-4.ppm`), Achsen aus dem Rahmen der
Abbildung (0–500 Hz, 0–6000 Pa), Kreise als farbige Pixelgruppen, Mitte des umschließenden Rechtecks
(Skript `cfa_abb4_raster.py`). Rasterweite 0,46 Hz und 7 Pa je Pixel; Fehler der Ablesung unter ±10 Pa.

| Naturton | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Abszisse „Freq [Hz]“ | 57 | 116,5 | 173,8 | 232,7 | 293,9 | 347,8 | 414,7 | 465,2 |
| **Tenor 601** (blau) Pa | 751 | 944 | 1372 | 1779 | 2333 | 2888 | 3916 | 5109 |
| **Bass** (grün) Pa | 656 | 1070 | 1460 | 2161 | 2761 | 3225 | 4737 | 5751 |
| S249 §5 aus Mattéoli Abb. 4 | 650 | 1060 | 1450 | 2140 | 2760 | 3210 | 4730 | 5750 |

- Die grünen Werte (Bass) decken sich mit S249 §5 auf ±25 Pa [eigene Rechnung]. **Die Tabelle in S249 §5 ist also die
  Bassposaune.** Für eine Tenorposaune gilt die blaue Zeile; sie liegt an den Naturtönen 2–8 um 6–18 % tiefer, am
  Naturton 1 um 14 % höher [eigene Rechnung].
- Die Abszisse ist hier die gespielte Frequenz (B♭1 bis B♭4), nicht die Lippenfrequenz wie bei Mattéoli.
- Belegkraft: **gemessen am Spieler** — aber kein Einsetzen im strengen Sinn, sondern der mittlere statische Mundruck beim
  *piano*-Spiel, über eine Sonde zwischen den Lippen.
- Lippenwerte der Rechnung in der Arbeit: „ils sont décrits et utilisés dans [1]“ (Velut u. a. 2017), also Tab. 2 dort
  (h0 0,5 mm, W 12 mm, 1/µ 0,11, Q 7).

## 4. Lippe für Horn und Alphorn

**Antwort:** Nichts Gemessenes gefunden; das Nächste ist der Bariton-Saxhorn, den Velut mit dem Satz der Posaune rechnet.

| Quelle | Seite | Angabe | Marke der Belegkraft |
|---|---|---|---|
| Velut 2016, Kap. 3 | PDF-S. 30–31 | „A l'exception de [Rodet and Vergez, 1996] et [Adachi and Sato, 1996] qui sont des paramètres de trompette, les paramètres sont estimés pour le jeu du trombone ou du saxhorn.“ Danach Tab. II (h0 5·10⁻⁴ m, W 12·10⁻³ m, 1/µ 0,11, Q 7) „utilisés dans cette thèse, sauf mention contraire“ — die Arbeit rechnet Tenorposaune, Bariton-Saxhorn und B♭-Trompete (PDF-S. 15) | Modellwert, [wörtlich] |
| Velut u. a. 2017 | PDF-S. 27 (Abbildung) | Verhältnis f_thresh / f_ac,1 für „Trombone“ und „Saxhorn“ in einer Abbildung, mit demselben Satz (Tab. 2) | Modellwert, [wörtlich] nur Legende; Textebene unlesbar |
| Velut u. a. 2017 Tab. 1 | PDF-S. 8 | Saneyoshi u. a. 1987 (in Velut 2016 Tab. I ergänzt): menschliche Lippen, h0 1,1–6,5 mm (so gedruckt), W 8–12 mm, f_l 70–510 Hz, Q 5 | aus zweiter Hand |
| Velut u. a. 2017 Tab. 1 | PDF-S. 8 | Cullen u. a. 2000, künstliche Lippen an der Posaune, drei Ansätze: h0 0,63 / 0,53 / 0,44 mm, W 18 / 12 / 11 mm, f_l 189 / 203,5 / 222 Hz, µ⁻¹ 0,07 / 0,11 / 0,09, Q 10,5 / 6 / 9 | gemessen am künstlichen Mund, aus zweiter Hand |
| Myers u. a. 2010 (Vienna Talk), Abb. 5 | S. 103 | Brassiness-Potential: Saxhorn basse in 8-ft C (Fischer) 0,48; Kaiserbaryton 0,37; Wagnertuba 0,37 (siehe 8.) | Rechnung aus der Bohrung |

**Nicht gefunden:** Lippenwerte, Schwellen oder Blasdrücke an Waldhorn, Naturhorn, Alphorn, Flügelhorn, Euphonium, Tuba.
Suchwege: Websuche „Yoshikawa 1995 … horn lip mass quality factor“ (nur Abstract, keine Zahlen in den Treffern; die
Arbeit selbst nicht frei), „horn player mouth pressure threshold … kPa“, „Alphorn Lippe Anblasdruck Messung“, „alphorn
acoustics player measurement mouth pressure“ (je ohne Treffer zur Sache; Treffer zu Musikgeschichte, zur
Dissertation Mauersberger 2016 über Lippenschwingungen — nicht gelesen —, und zu Chen, Smith & Wolfe, Horn und Pauke:
gelesen, nur Druck im Mundstück bei Paukenschlägen, kein Blasdruck). Hochschule Luzern: nur ein Projekt „Alphorn und
Jodel“ (Musikgeschichte). Mattéoli zu Euphonium/Saxhorn: die lokale Arbeit Mattéoli u. a. 2021 nennt nur die
Bassposaune (Stichwortsuche „tenor“: 0 Treffer, „bass trombone“: 2); nicht weiter gesucht.

## 5. Blasdruck je Ton und Stärke am Spieler

**Antwort:** Für die Trompete drei Messreihen (davon zwei vermutlich aus einer Kampagne), für die Posaune nur *piano*,
für das Horn nichts.

| Quelle | Instrument | Ton | Stärke | Druck im Mund | Spieler | Form | Marke |
|---|---|---|---|---|---|---|---|
| Fletcher & Tarnopolsky 1999 Abb. 4 | B♭-Trompete | 175–1047 Hz | Schwelle | Tabelle 2.1 | 3 | Abbildung | gemessen am Spieler |
| Fletcher & Tarnopolsky 1999 Abb. 1 (S. 875), GC | B♭-Trompete | F3 / C4 / F4 / C5 / F5 / C6 (klingend) | vom leisesten bis zum lautesten | F3 1,6 → rund 5,5 kPa; C4 2,0 → 6,6; F4 2,8 → 6,8; C5 3,3 → 12,6; F5 4,7 → 19,8; C6 6,8 → 23,4 kPa (erster und letzter Punkt, abgelesen ±5 %) | 1 | Abbildung | gemessen am Spieler |
| ebd. S. 875 | B♭-Trompete | alle | Höchstwert | GC „about 25 kPa“, KB „only about 7 kPa“, NH „up to about 15 kPa“ | 3 | Text | [wörtlich] |
| Velut 2016 Abb. 12.3 (PDF-S. 125) | B♭-Trompete, Ventile offen | geschrieben C4 / G4 / C5 / E5 / G5 / B♭5 | kleinster / größter (getrennte Noten) / größter (Schwelltöne) | min 0,7 / 1,4 / 2,1 / 2,8 / 3,4 / 5,2; max getrennt 4,6 / 6,4 / 7,3 / 10,8 / 12,7 / 13,3; max Schwellton 6,1 / 8,5 / 11,7 / 11,9 / 14,2 / 16,6 kPa (Hüllen abgelesen, ±0,3 kPa) | 4 | Abbildung | gemessen am Spieler |
| ebd. PDF-S. 124 | B♭-Trompete | alle | Spanne | „La plage dynamique globale de pb mesurée est de 28 dB“ | 4 | Text | [wörtlich] |
| Doc u. a. 2023 Tab. I, Abb. 4 | B♭-Trompete | Naturton 2–6 | Schwelle | 1047–4109 Pa (Tabelle 2.1) | 4 | Tabelle | gemessen am Spieler |
| Fréour u. a. 2023 Abb. 1 | B♭-Trompete | B♭4 | Crescendo | 1,2 → 3 kPa | 1 | Abbildung | gemessen am Spieler |
| Bouhuys 1965 nach Fletcher & Tarnopolsky 1999 S. 874 | Trompete | hohe Töne | *pp* / *ff* | „about 30 to 100 mm Hg (4 to 13 kPa)“ | — | Text | aus zweiter Hand |
| Fréour u. a. 2020 PDF-S. 11 (Manuskript S. 10) | Trompete | B♭4 | Obergrenze | „5 kPa is considered as a reasonable upper limit for B♭4 as measured in trumpet players' mouth [39, 40]“ (Velut 2016, Bouhuys 1965) | — | Text | aus zweiter Hand |
| Gilbert u. a. 2018 Abb. 4 | Tenor- und Bassposaune | B♭1–B♭4 | *piano* | Tabelle 3 | 4 | Abbildung | gemessen am Spieler |

Pegel über dem Druck (Trompete, für LR6): [wörtlich, Fletcher & Tarnopolsky 1999 S. 874, Kurzfassung] „an extended
region in which the sound output rises by about 15 dB for each doubling of blowing pressure, and (3) a saturation region
in which sound output rises by only about 3 dB for a doubling of blowing pressure.“ Zum Vergleich S249 §6: am künstlichen
Mund (Posaune E3) rund 8 dB je Verdopplung.

**Nicht gefunden:** Horn (ein Abstract einer japanischen Arbeit von 2000 misst nur die Kraft auf das Mundstück); die
Dissertation Fréour 2013 (McGill, Posaune, Mundruck) ist im Suchindex (`escholarship.mcgill.ca/downloads/n009w562d`),
aus Zeitgründen nicht geladen → Ladeliste. Bianco u. a., Vivona 1968: nicht gesucht.

## 6. Schallpegel über den Umfang

**Antwort:** Kalibriert gelesen nur für die Trompete (dB(A), 1 m); Horn und Posaune nur aus Zusammenfassungen.

| Quelle | Instrument | Ton | Pegel | Abstand / Raum | Marke |
|---|---|---|---|---|---|
| Fletcher & Tarnopolsky 1999 Abb. 1 (GC) | B♭-Trompete | F3 | 63 dB(A) bei 1,6 kPa → rund 100 dB(A) bei 5,5 kPa | „Equivalent SPL at 1 m“, schalltoter Raum (S. 874: gemessen in 1–1,5 m auf der Achse, auf 1 m umgerechnet) | gemessen am Spieler, abgelesen ±1 dB |
| ebd. | | C4 | 74 → 102 dB(A) | | |
| ebd. | | F4 | 82 → 103 dB(A) | | |
| ebd. | | C5 | 81 → 108 dB(A) | | |
| ebd. | | F5 | 88 → 112 dB(A) | | |
| ebd. | | C6 | 93 → 112 dB(A) | | |
| ebd. Abb. 2, 3 | B♭-Trompete, NH und KB | B♭3–B♭5, C4–C6 | 60–114 dB(A) | Wohnzimmer; „should not be compared between players more closely than ±3 dB“ (S. 875) | gemessen am Spieler |
| Meyer (1990) nach einem Springer-Kapitel | Horn | schnelle Tonleitern | *pp* 86 dB, *ff* 107 dB Leistungspegel; Dynamik 35–40 dB | — | [nur Zusammenfassung] |
| „Hüller 1970“ nach einem Wiener Scan (`muwidb … fri_klg_21_022.pdf`, beim Abruf 404) | Trompete | — | mittlere Dynamik *pp*–*ff* rund 21 dB, bis 25 dB | — | [nur Zusammenfassung] |

Abb. 1 ist ein Scan mit logarithmischer Druckachse; die Werte sind erster und letzter Punkt je Ton, von Auge an den
Gitterlinien gelesen (`seiten/fletcher_abb1_250dpi-2.png`).

**Nicht gefunden:** Posaune, Horn, Alphorn mit Pegel, Abstand und Raum im Wortlaut. Luce & Clark 1967 nicht gesucht
(Fletcher S. 876 nennt sie nur für die Form des Spektrums). Meyer, Buch, nicht frei.

## 7. Mundstück der Tenorposaune hinter dem Kessel

**Antwort:** Für Denis Wick 6BS nur Engnis-Durchmesser und Art der Rückbohrung; Längen und Verlauf fehlen weiterhin.

| Quelle | Modell | Angabe | Marke |
|---|---|---|---|
| mouthpieceexpress.com, Tabelle „Denis Wick tenor trombone mouthpiece specs“ (`abrufe/mouthpieceexpress_denis_wick_tenor_specs.html`, Zeile 8550) | Denis Wick 6BS | Zeile: „6BS / Med. Bore Trombone / 25.40mm / 6.66mm / V-type“ — nach der Zeilenfolge Kesseldurchmesser 25,40 mm, Engnis 6,66 mm, Rückbohrung „V-type“; die Spaltenköpfe sind im HTML nicht neben der Zeile wiedergefunden | Herstellerangabe über Händler, [wörtlich] im HTML |
| Suchmaschinen-Zusammenfassung (Thomann, Long & McQuade) | Denis Wick 6BS | Engnis 6,66 mm, Rand 6,26 mm, Kessel 25,30 oder 25,40 mm | [nur Zusammenfassung] |
| Gilbert u. a. 2018 Abb. 2 | Courtois 601 + Mundstück Courtois 8; Bassposaune + Holton 181 | nur die Namen | [wörtlich] |
| Doc u. a. 2023 S. 5 | Trompete: Bach 1-1/2 C | nur der Name | [wörtlich] |

Prüfstein [eigene Rechnung]: 6,66 mm Engnis gegen die 6,64 mm am Ende von Mundstück und Mundrohr bei Braden 2006 Tab. 5.1
(S249 §3) — gleiche Größenordnung; ob es dieselbe Stelle ist, sagt keine der Quellen.

**Nicht gefunden:** Länge des Engnisses, Verlauf der Rückbohrung, Kesseltiefe, Schaft für ein benanntes Modell. Suchwege:
eine Websuche nach Denis Wick 6BS (Händler, keine Zeichnung); Bach 6½ AL nicht gesucht; Braden 2006 nicht neu gelesen
(S249: der Inhalt des Glieds ist nicht abgedruckt).

## 8. Schmettern an weitenden Bohrungen

**Antwort:** Myers u. a. 2012 nicht erreicht; Brassiness-Potential für zehn Instrumente in 8–9 Fuß aus Myers u. a. 2010
gelesen.

Myers, Pyle, Gilbert, Campbell 2010, „The influence of bore size on brassiness potential“, Abb. 5 (S. 103), am
Seitenbild gelesen:

| Instrument | B |
|---|---|
| Tenor sackbut in 9-ft B♭ (Voigt) | 0,76 |
| Tenor trombone in 9-ft B♭ (Hawkes & Son) | 0,70 |
| Bass trombone in 9-ft B♭ (Rath) | 0,70 |
| Saxhorn basse in 8-ft C (Fischer) | 0,48 |
| Kaiserbaryton in 9-ft B♭ (Cerveny) | 0,37 |
| Cornophone ténor in 8-ft C, late (Besson) | 0,43 |
| Wagner tuba in 9-ft B♭ (Alexander) | 0,37 |
| Cornophone ténor in 8-ft C, early (Besson) | 0,36 |
| Tuba in 8-ft C (Couesnon) | 0,39 |
| Ophicleide, keyed for B (Gautrot) | 0,30 |

- Abb. 4 dort: Schwerpunkt des Spektrums am Becher über dem Effektivdruck im Mundrohr bei Anregung mit 2500 Hz durch
  einen Lautsprecher (bis 0,09 kPa): Sackbut und enge Posaune steigen auf 6–6,5, die weiten Instrumente bleiben unter 2.
  Die Reihenfolge folgt B nicht genau („absolute bore diameter makes an important contribution“, S. 103) [wörtlich].
- Abb. 2 / 3 dort: zwei Trompeten (Bohrung 11,66 und 11,13 mm), mittlere Frequenz des Spektrums über dem Schalldruck —
  die Achse „Sound Pressure (dB)“ ist ohne Bezug, nicht kalibriert.
- Spannen nach Campbell, Chick & Myers 2014 (HBSJ): Euphonien 0,37–0,47, Baritone und engere Saxhörner 0,47–0,6,
  Sackbuts und Posaunen 0,6–0,82 — [nur Zusammenfassung], Abruf mit TLS-Fehler gescheitert.

**Nicht gefunden:** B für Flügelhorn, Horn, Alphorn; Anstieg des Schwerpunkts über dem Pegel an einer kegeligen Bohrung von
Alphornlänge. Myers u. a. 2012 → Ladeliste.

## 9. Reichen die Funde für eine eigene Lippe der Trompete und des Alphorns?

| Instrument | Urteil | Begründung |
|---|---|---|
| **Trompete** | **ja** | Vollständiger Satz: Doc u. a. 2023 Tab. II (L 12 mm, Q 20, µ 9 kg/m², f_L und h0 je Naturton 2–6), Herkunft je Wert benannt (µ, Q, L gewählt; f_L, h0 durch Stabilitätsanalyse an Messungen). Gemessene Größe zum Prüfen: die Schwellen derselben Arbeit (Tab. I) und unabhängig davon Fletcher & Tarnopolsky 1999 (drei Spieler, K 4–8 Pa/Hz) sowie Mundruck über die ganze Dynamik (Velut 2016 Abb. 12.3). |
| | Einschränkung | (1) Der Satz ist **an** Tab. I angepasst — eine Prüfung an Tab. I prüft nur die Umsetzung, nicht den Satz; die unabhängige Prüfung ist Fletcher 1999 (Spannweite Faktor 2). (2) Die Anpassung gilt für eine bestimmte Bohrung (Yamaha YTR 1335, Bach 1-1/2 C); an einer anderen Bohrung verschieben sich die Schwellen. (3) Q 20 liegt weit über den gemessenen 0,5–2 der menschlichen Lippe; µ und Q sind nach Doc Abb. 9 nur als Paar bestimmt. (4) Der Ruhespalt wandert mit dem Naturton (0,242 → 0,168 mm) statt ∝ 1/f — ob das zu dem Ruhespalt der Vorlage passt, muss die LumiViz-Sitzung entscheiden. |
| **Alphorn** | **nein** | Keine Lippenwerte, keine Schwelle, kein Blasdruck an Alphorn, Horn oder einem anderen langen kegeligen Instrument gefunden. Das Nächste: der Bariton-Saxhorn wird bei Velut mit dem Satz der Posaune gerechnet (Modellwert, nicht gemessen). |

## 10. Was nicht geliefert ist, und was die LumiViz-Sitzung selbst prüfen muss

Nicht geliefert:

1. Elliott & Bowsher 1982 im Wortlaut (Druck, Fluss, Spalt je Ton und Stärke; Spielerzahl).
2. Lippe und gemessene Größen für Horn und Alphorn.
3. Pegel über den Umfang für Posaune, Horn, Alphorn mit Abstand und Raum im Wortlaut.
4. Engnislänge, Rückbohrung, Kesseltiefe eines benannten Posaunenmundstücks.
5. Myers u. a. 2012; B oder Messungen an Flügelhorn, Horn, Alphorn.
6. Fréour 2013 (Mundruck an der Posaune je Ton und Stärke) — gefunden, nicht geladen.

Selbst nachprüfen:

1. **S249 §5 ist die Bassposaune.** Rechnet LumiViz eine Tenorposaune, gilt die blaue Zeile in Abschnitt 3; dazu die
   Bohrung (Bass 13,5 mm, Tenor 12 mm). Mattéoli rechnet die Bassposaune AC502.
2. Ob die Werte der Gilbert-Messung (mittlerer Mundruck bei *piano*, Sonde zwischen den Lippen) als Schwelle im Sinne der
   Stabilitätsanalyse taugen; die Autoren selbst nennen den Vergleich „au moins qualitativement“ (S. 1070).
3. Die Lesart „C3 = klingend B♭3“ bei Doc Tab. I (französische Oktavzählung, geschriebene Noten).
4. Die Velut-2017-Datei ist die HAL-Fassung mit Zeilennummern (über `/document` geladen); die Verlagsfassung kann
   anders paginieren.
5. Alle abgelesenen Abbildungswerte (Fletcher Abb. 1 und 4, Velut Abb. 12.3, Doc Abb. 4, Fréour 2023 Abb. 1) sind von
   Auge an Gitterlinien gelesen; nur Gilbert 2018 Abb. 4 ist aus den Pixeln vermessen.

## 11. Gelesene PDFs

| Autor(en), Jahr, Titel (erste Seite) | URL | Datei unter `abrufe/` |
|---|---|---|
| J. Gilbert, L. Leblanc, C. Vergez 2018, „L'analyse de stabilité linéaire pour évaluer la facilité d'émission des cuivres – Etude comparative de trombones ténor et basse“, CFA 2018 Le Havre, S. 1067–1070 | https://www.conforg.fr/cfa2018/output_directory2/data/articles/000002.pdf | `Gilbert_etal_2018_CFA_StabiliteTrombones.pdf` |
| L. Velut, C. Vergez, J. Gilbert, M. Djahanbani 2017, „How well can linear stability analysis predict the behavior of an outward valve brass instrument model?“ (HAL-Fassung) | https://hal.science/hal-01245846/document | `Velut_etal_2017_LSA_OutwardValve_hal-01245846.pdf` |
| J. Cullen, J. Gilbert, D. M. Campbell 2000, „Brass Instruments: Linear Stability Analysis and Experiments with an Artificial Mouth“ (Textebene unlesbar, nur Metadaten der HAL-Seite) | https://hal.science/hal-00474993/document | `Cullen_Gilbert_Campbell_2000_LSA_ArtificialMouth_hal-00474993.pdf` |
| N. H. Fletcher, A. Tarnopolsky 1999, „Blowing pressure, power, and spectrum in trumpet playing“, JASA 105 (2), 874–881 | https://www.phys.unsw.edu.au/music/people/publications/Fletcheretal1999.pdf | `Fletcher_Tarnopolsky_1999_TrumpetBlowingPressure.pdf` |
| J.-F. Petiot, M. Roatta, V. Fréour, K. Arimoto 2023, „Contribution of machine learning and physics-based sound simulations for the characterization of brass instruments“, Forum Acusticum 2023, S. 375 ff. (gelesen S. 375–377) | https://dael.euracoustics.org/confs/fa2023/data/articles/000199.pdf | `FA2023_000199.pdf` |
| V. Fréour, H. Masuda, B. Cochelin, C. Vergez 2023, „Identification of lip-parameters associated to different trumpets using constrained continuation“, Forum Acusticum 2023, 383–385 | https://dael.euracoustics.org/confs/fa2023/data/articles/000279.pdf | `FA2023_000279.pdf` |
| J.-B. Doc, C. Vergez, J. Hannebicq 2023, „Inverse problem to estimate lips parameters values of outward-striking trumpet model for successive playing registers“, JASA 153 (1), 168–178 (HAL-Fassung) | https://hal.science/hal-04019734/file/VersionFinale.pdf | `Doc_Vergez_Hannebicq_2023_InverseLipsTrumpet_hal-04019734.pdf` |
| V. Fréour, L. Guillot, H. Masuda, S. Usa, E. Tominaga, Y. Tohgi, C. Vergez, B. Cochelin 2020, „Numerical continuation of a physical model of brass instruments: Application to trumpet comparisons“ (HAL-Manuskript) | https://hal.science/hal-03094997/file/Manuscript.pdf | `Freour_etal_2020_JASA148_TrumpetContinuation_hal-03094997.pdf` |
| V. Fréour, L. Guillot, H. Masuda, C. Vergez, B. Cochelin 2022, „Parameter identification of a physical model of brass instruments by constrained continuation“, Acta Acustica 6 (HAL-Fassung) | https://hal.science/hal-03837108/file/FREOUR_ACTA_2020_v5_final.pdf | `Freour_etal_2022_ActaAcustica6_ConstrainedContinuation_hal-03837108.pdf` |
| V. Fréour u. a. 2025, „Modelling the lips of an artificial trumpet player system“, ISMRA 2025 (nur Stichwortsuche) | https://hal.science/hal-05850425/file/%5BFreour2025%5DISMRA2025.pdf | `Freour_etal_2025_ISMRA_ArtificialTrumpetLips_hal-05850425.pdf` |
| L. Velut 2016, „Contrôle par le musicien des régimes d'oscillation des instruments de la famille des cuivres“, Dissertation Aix-Marseille | https://hal.science/tel-01475123/file/PhD_Thesis_Lionel_Velut_version_finale.pdf | `Velut_2016_These_ControleRegimesCuivres_tel-01475123.pdf` |
| A. Myers, R. W. Pyle, J. Gilbert, M. Campbell 2010, „The influence of bore size on brassiness potential“, 2nd Vienna Talk 2010 (gelesen S. 102–103) | https://viennatalk.mdw.ac.at/papers/Pap_01_85_Myers.pdf | `Myers_etal_2010_ViennaTalk_Brassiness.pdf` |
| J.-M. Chen, J. Smith, J. Wolfe, „Timpani-horn interactions at the player's lips“ (SMAC; nur Stichwortsuche, ohne Blasdruck) | https://www.phys.unsw.edu.au/jw/reprints/SMACtimpani.pdf | `Chen_Smith_Wolfe_SMAC_HornTimpani.pdf` |
| A. Almeida, D. George, J. Smith, J. Wolfe 2013, „The clarinet: How blowing pressure, lip force, lip position and reed "hardness" affect pitch, sound level, and spectrum“ (falscher Treffer, Klarinette) | https://www.phys.unsw.edu.au/jw/reprints/PlayingParameters.pdf | `UNSW_PlayingParameters.pdf` |
| A. Myers 1998, „Characterization and Taxonomy of Historic Brass Musical Instruments from an Acoustical Standpoint“ (Doppel der lokalen Datei, nicht gelesen) | https://era.ed.ac.uk/bitstreams/2a943b41-3bb4-4f23-82eb-bcd61e984d3b/download | `ERA_Edinburgh_bitstream_2a943b41.pdf` |

Dazu die HTML-Seite `mouthpieceexpress_denis_wick_tenor_specs.html` (Abschnitt 7) und Fehlerseiten (`*.html`, 403/404),
alle in `abrufe/INDEX.md`. Die Dateinamen `FA2023_000199.pdf` und `FA2023_000279.pdf` sind beim Ablegen nicht nach
Autor benannt worden; die Angaben oben sind die richtigen.

## 12. Ladeliste (nicht geladen)

| Vorschlag Dateiname | URL / Fundweg | Vermerk | wozu |
|---|---|---|---|
| `Elliott_Bowsher_1982_RegenerationBrass.pdf` | J. Sound Vib. 83 (2), 181–217, Elsevier/ScienceDirect; DOI nicht ermittelt | Bezahlschranke | Lücke 1 |
| `Myers_etal_2012_JASA131_NonlinearTimbreBrass.pdf` | https://core.ac.uk/download/28964818.pdf (Edinburgh Research Explorer über CORE; DOI 10.1121/1.3651093 laut Suchmaschine) | frei, aber CORE antwortet `curl` mit 403 | Lücke 8 |
| `Freour_2013_PhD_McGill_TrombonePressure.pdf` | https://escholarship.mcgill.ca/downloads/n009w562d (laut Suchmaschine Fréour 2013, „Acoustic and Respiratory Pressure Control in Brass Instrument Performance“) | frei; nicht geladen | Lücke 5, Posaune |
| `Campbell_Chick_Myers_2014_HBSJ_Brassiness.pdf` | https://test.historicbrass.org/edocman/hbj-2014/HBSJ_2014_JL01_005_Myers.pdf | TLS-Fehler beim Abruf | Lücke 8 (B je Familie) |
| `Yoshikawa_1995_BrassPlayersLips.pdf` | JASA 97, 1929–1939, DOI 10.1121/1.412066 | Bezahlschranke | Lücke 4 |
| `Hopkins_2023_MA_McGill_TrumpetLSA.pdf` | https://escholarship.mcgill.ca/downloads/q811kr086 (Abruf lieferte HTML) | frei, nicht als PDF erhalten | Lücke 2 (Stabilitätsanalyse Trompete) |
| `Velut_etal_2015_ViennaTalk_TrumpetInVivo.pdf` | HAL hal-01342875 (ohne Datei) | kein PDF bei HAL | Lücke 5 |
