# Herleitung 34m-10g-2b: Lippenwerte beider Schwingungen an den gemessenen Schwellen (Klasse 7)

> **Sitzungen:** LumiViz_Session288 (2026-12-18, gemessen und gerechnet) und LumiViz_Session289 (2026-12-18, nachgeprüft,
> ergänzt, geschrieben); beide Fable 5.2 mit Patriks Freigabe für diesen Teilschritt  
> **Auftrag:** Teilschritt 34m-10g-2b (Konzept §6, nach LB1-2 a): die Werte der Lippe mit zwei Schwingungen (µ über der
> Lippenfrequenz, Q₁, a₂, f₂/f₁, Q₂, Ruhespalt) an den gemessenen Schwellen bestimmen; Vorlage  
> **Befund davor:** [2026-12-18_S286_herleitung_lippe_biegung.md](2026-12-18_S286_herleitung_lippe_biegung.md) §7a,
> [2026-12-18_S287_herleitung_luft_resonanzen.md](2026-12-18_S287_herleitung_luft_resonanzen.md) (Bohrung nach LF1 a / LF2 a)  
> **Proben:** Analyse — Messfall „34m-10g-2b Messfall: Lippensaetze an der Schwelle der Analyse“
> (`LUMIVIZ_34M10G2B_SAETZE`, in `tests/unit/UnitTests/test_InstrumentModelsBlech.cpp`), Sätze
> `proben/2026-12-18_S288_lippe_saetze1…4.txt`, Berichte `proben/2026-12-18_S288_lippe_schwellen_saetze1…4.md`, Auswerter
> [proben/2026-12-18_S288_lippe_schwellen_auswertung.py](proben/2026-12-18_S288_lippe_schwellen_auswertung.py);
> Zeitschritt — Messfall `LUMIVIZ_34M10G_MESSUNG` mit `…_LIPPE`, `…_SPALT`, Ergebnisse
> `proben/2026-12-18_S288_lippe_messfall_*.md` und `proben/2026-12-18_S289_lippe_messfall_*.md`, Auswerter
> [proben/2026-12-18_S287_luft_messfall_auswertung.py](proben/2026-12-18_S287_luft_messfall_auswertung.py)  
> **Quellen (PDFs unter `…\cmake\quellen\lippe-rohr\`):** Cullen, Gilbert & Campbell 2000 Tab. B (gedruckte S. 44,
> PDF-Seite 47; in S289 am Seitenbild gelesen); Gilbert, Leblanc & Vergez 2018 Abb. 4 und Doc, Vergez & Hannebicq 2023
> Tab. I / II (gegengelesen in der Recherche S249 §10, hier von dort übernommen); Fletcher & Tarnopolsky 1999 (ebd.);
> Boutin, Smith & Wolfe 2020 (Herleitung S286 §3.3)  
> **Stand:** entschieden (LW1 a, LW2 a, LW3 a; §9). Die Werte stehen noch in keiner Vorgabe; sie kommen mit
> Rechenfassung 4 in 34m-10g-3.

## 1. Ergebnis in Kürze

1. **Cullens Tabelle trifft die Posaune ohne Anpassung an einer Stelle.** Die Einstellungen 8 und 10 der künstlichen
   Lippe (f_L 209,5 / 216 Hz), unverändert übernommen, geben am vierten Naturton der Posaune (die Lippe steht dort bei
   211 Hz) eine Schwelle von 0,71 / 0,69 der Messung. Mit einer festen Einstellung über alle Naturtöne läuft das
   Verhältnis von 0,3 bis 2,7 auseinander: die Lippe muss sich je Register ändern.
2. **Ein Gesetz über der Lippenfrequenz reicht für alle drei Instrumente (Kandidat U):** Anker an Cullens Einstellungen
   8–10 bei f_L = 210 Hz (µ 16,7 kg/m², Ruhespalt 0,49 mm, Breite 12 mm), **µ und Ruhespalt ∝ f_L^(−0,6)**, Q₁ 9,5,
   a₂ 1,1, f₂/f₁ 1,18, Q₂ = 1,2 · Q₁. Schwelle zur Messung im Zeitschritt: Posaune 0,67–0,81 (sieben Naturtöne),
   Trompete 0,67–1,01 (fünf Register). Auf ±10 Cent gestimmt (pp / mf / ff): Posaune 34 / 34 / 34 von 35 (es fehlt der
   Pedalton), Trompete 29 / 29 / 29 von 29, Alphorn 18 / 19 / 19 von 20 (es fehlt der zweite Naturton, LF2 a).
3. **U ist die einzige gerechnete Fassung, die an allen drei Instrumenten trägt.** Eigene Gesetze je Instrument treffen
   die Schwellen von Posaune und Trompete einzeln etwas besser, am Alphorn (nichts gemessen) verlieren sie die oberste
   Lage (15–16 / 15–16 / 18). Der Ruhespalt allein als Hebel braucht das Zwei- bis Fünffache von Cullens gemessenem
   Spalt und verliert Tasten (Posaune 30 / 32 / 32, Trompete 27 / 25 / 25). Cullens Mediane als feste Werte lassen die
   Schwelle nach oben über die Messung laufen (Posaune bis 1,34, Trompete bis 1,38; Alphorn oben 60–230 kPa).
4. **Zwei Zielgrößen verschlechtern sich mit jeder Fassung mit zwei Schwingungen** und gehören zu 2c (Blasdruck): die
   Dynamik pp → ff (7–12 dB(A) statt 10–17) und der Pegel im mf über den Umfang (Posaune 29–35 dB(A) statt 26; mit U
   am größten, 35,4).
5. **Die Reichweite von *lip* unterscheidet die Fassungen nicht:** an B♭3 −132 … −144 / +67 … +74 Cent bei allen
   (gemessen −132 / rund +50).
6. **Das Alphorn in der höchsten Lage:** mit U liegt die Schwelle an den Naturtönen 18–21 bei 14 / 25 / 35 / 48 kPa, bis
   zum 16. Naturton bei höchstens 5,4 kPa. Der höchste gemessene Blasdruck an der Trompete ist 25 kPa (stärkster von
   drei Spielern, Fletcher & Tarnopolsky 1999).
7. **Berichtigung zu S286 §7a:** die gemessenen Schwellen der Tenorposaune an B♭3 / B♭4 sind 1779 / 5109 Pa (dort
   stand 1528 / rund 2890).

## 2. Zielgrößen und Quellen

### 2.1 Posaune: Gilbert, Leblanc & Vergez 2018 Abb. 4 (Tenor)

Aus der Recherche S249 §10 (Abbildung aus den Pixeln vermessen, Fehler unter ±10 Pa; Courtois 601, Mundstück Courtois 8):

| Naturton | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|
| gespielt Hz | 116,5 | 173,8 | 232,7 | 293,9 | 347,8 | 414,7 | 465,2 |
| Taste des Kerns | 46 | 53 | 58 | 62 | 65 | 68 | 70 |
| Munddruck Pa | 944 | 1372 | 1779 | 2333 | 2888 | 3916 | 5109 |

Gemessen ist der **mittlere Druck im Mund beim Spiel im piano** (vier Posaunisten), kein Einsetzen im strengen Sinn.
Die Schwelle S des Modells soll darunter liegen. Nach LR14 a bläst der Kern im pp mit 1,25 · S; S / Messung = 0,8
bedeutet also: der Blasdruck des Kerns im pp ist der gemessene Druck.

### 2.2 Trompete: Doc, Vergez & Hannebicq 2023 Tab. I

Register 2–6 (klingend B♭3, F4, B♭4, D5, F5; Tasten 58, 65, 70, 74, 77): **1047 / 1788 / 2477 / 3158 / 4109 Pa** —
Median von vier Trompetern, der kleinste Druck im Mund, bei dem der Ton noch steht (Yamaha YTR 1335, Bach 1½ C). Das
ist eine Schwelle; streng gelesen gehört S / Messung hier auf 1,0, nicht auf 0,8.

Wie genau diese Zielgröße ist: Fletcher & Tarnopolsky 1999 (S. 877) geben für drei weitere Spieler Schwellen von 7 / 8 /
4 Pa/Hz, Doc liegt bei 4,5–5,9 Pa/Hz. Zwischen Spielern liegt also ein Faktor 2. Unterschiede zwischen zwei Fassungen
der Lippe von 20 % in S / Messung liegen unter dieser Streuung.

Die Trompete des Kerns (Smith-Watkins nach Harrison-Harsley 2018, LR18 a / LR22 a) trägt ein flaches Mundstück, Doc
misst an einer anderen Trompete mit Bach 1½ C.

### 2.3 Cullen, Gilbert & Campbell 2000 Tab. B

20 Einstellungen („embouchure“ 0–19) künstlicher Lippen an einer Posaune, je Einstellung zwei Resonanzen der Lippe aus
der gemessenen mechanischen Antwort. Am Seitenbild gelesen:

| Größe | von Einstellung 0 bis 19 | Median |
|---|---|---|
| f_L1 | 182 → 237 Hz | – |
| Ruhespalt H₀ | 0,70 → 0,25 mm | – |
| Breite b | 18 → 9 mm | – |
| Q_L1 | 7,0–12,0 ohne Gang über f_L | 10,5 |
| 1/µ_L1 | 0,039–0,072 m²/kg, steigend (µ 22,7 → 13,9 kg/m²) | 0,0565 (µ 17,7) |
| f_L2 / f_L1 | 1,169–1,239 | 1,18 |
| Q_L2 | 8,0–16,0; Q_L2 / Q_L1 0,76–1,68 | Q_L2 / Q_L1 1,2 |
| a₂ = \|1/µ_L2\| / (1/µ_L1) | 0,81–2,0; bis 213 Hz 1,14–2,0, ab 219 Hz 0,81–1,0 | 1,1 |

- Die Einstellungen um 210 Hz: Nr. 8 (209,5 Hz; H₀ 0,51 mm, b 12 mm, Q 7,5, µ 15,6), Nr. 9 (213 Hz; 0,48 mm, 12 mm,
  Q 8,5, µ 16,9), Nr. 10 (216 Hz; 0,46 mm, 11 mm, Q 9,5, µ 17,9). Daraus der Anker von U: µ 16,7 kg/m², H 0,49 mm,
  b 12 mm.
- Fett gedruckte Zahlen der Tabelle sind aus Nachbarn inter- oder extrapoliert („estimated from extrapolating or
  interpolating neighbouring measured parameter values“). Das betrifft H₀ und b an 17 der 20 Einstellungen (gemessen an
  3, 7, 11) und die zweite Resonanz an jeder zweiten.
- Innerhalb der Tabelle fallen µ und H₀ steil mit f_L (µ ∝ f_L^(−1,9), H₀ ∝ f_L^(−3,9) zwischen den Enden): das ist
  eine Lippe, die zugedrückt wird, über 182–237 Hz. Die Exponenten von U (−0,6) beschreiben etwas anderes — den Gang
  über die Register von 109 bis 970 Hz — und sind an den Schwellen bestimmt (§3.4), nicht aus der Tabelle.
- Die Werte stammen von künstlichen Lippen an einer Posaune; für menschliche Lippen, Trompete und Alphorn sind sie eine
  Übertragung (S286 §8).

### 2.4 Alphorn

Nichts gemessen (HP5 a, Bericht 41 der Werkbank). Heute trägt es die Lippe der Trompete nach Doc Tab. II (LR15 a,
„übertragen“). Der ausgelieferte Umfang sind die Naturtöne 2–21 (LR19 a); die Quelle der Bohrung (Marcinnò u. a. 2026)
wertet die Naturtöne 2–16 aus.

### 2.5 Die übrigen Zielgrößen

| Zielgröße | Maß | Bezug |
|---|---|---|
| Tasten auf ±10 Cent | pp / mf / ff nach dem Stimmer; „erreichbar“ = Ziel im mf in der stetigen Reichweite von *lip* | alle |
| Reichweite von *lip* | Posaune B♭2 / B♭3, Cent zum Ziel | Boutin u. a. 2020: B♭2 −122 (geübt) … −239 (alle) / +67 … +161; B♭3 −132 / rund +50 |
| Pegel über den Umfang | Spanne des Pegels im mf über die tragenden Tasten, dB(A) am Dauerton | LP3 a misst in LU an Einzeltönen, Grenze der Klasse 22 LU (LR21 a); die dB(A) hier sind ein Vergleich zwischen den Fassungen |
| Dynamik pp → ff | Median über die Tasten, dB(A) | Tafel BD1 a – BD3 a; heute 10–17 dB(A) |
| neben den Teiltönen | Fälle über −40 dB (34m-K1) | 0 |
| höchster Blasdruck | – | rund 25 / 15 / 7 kPa, drei Trompeter (Fletcher & Tarnopolsky 1999 S. 875) |

### 2.6 Berichtigung zu S286 §7a

Die Zeile „Schwelle S“ der Tafel in S286 §7a nennt als Messung für B♭2 / B♭3 / B♭4 „944 / 1528 / rund 2890 Pa“.
Richtig sind **944 / 1779 / 5109 Pa** (Naturtöne 2, 4, 8 der Zeile Tenor oben). Die Lesart dort („Schwelle halbiert“)
bleibt: mit den Medianen lag S bei 0,37–0,47 der Messung.

## 3. Analyse an der Schwelle

**Werkzeug.** Der Messfall rechnet je Satz von Lippenwerten die lineare Analyse (`Anblasschwelle`) an der Bohrung nach
LF1 a / LF2 a (26,85 °C; Trompete Stimmzug 21 mm; Posaune in erster Lage mit 0,036 m Zusatz, dem ausgezogenen Stimmzug
bei Boutin). Je Naturton der Messung sucht er die Lippenfrequenz, bei der der Ton an der Schwelle auf dem gespielten
Ton liegt, und gibt dort S, S / Messung, µ, Ruhespalt und den Abstand zur Resonanz. 64 Sätze rechnen in rund 1 min.
Die Lippenfrequenz liegt bei allen Sätzen mit zwei Schwingungen rund 9 % unter dem gespielten Ton (f_L / Ton
0,88–0,95).

Grenzen des Werkzeugs: `schwelleBei` gibt je Lippenfrequenz nur die kleinste Schwelle über alle Töne; am zweiten
Register der Trompete spricht in der Analyse ein anderes Register zuerst an („kein Ort“), im Zeitschritt trägt B♭3 bei
jeder Fassung. Der Bereich „Schwelle ≤ 2,06 · S“ unterschätzt die Reichweite nach oben (Analyse +9, Zeitschritt +71
Cent an B♭3): Reichweiten nur am Zeitschritt lesen.

### 3.1 Cullens Einstellungen unverändert (Satz 2)

H₀, µ, b, Q, a₂, f₂/f₁, Q₂ je aus einer Zeile der Tabelle, fest über alle Naturtöne; S / Messung an der Posaune:

| Einstellung (f_L1) | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|
| 0 (182 Hz) | 0,57 | 0,87 | 1,26 | 1,67 | 1,93 | 2,35 | 2,66 |
| 8 (209,5 Hz) | 0,33 | 0,48 | **0,71** | 0,97 | 1,25 | 1,68 | 1,84 |
| 10 (216 Hz) | 0,31 | 0,46 | **0,69** | 0,97 | 1,26 | 1,68 | 1,95 |
| 19 (237 Hz) | 0,14 | 0,23 | 0,35 | 0,51 | 0,89 | 0,90 | 1,37 |

Am vierten Naturton steht die Lippe bei 211 Hz; die beiden Einstellungen mit dieser Lippenfrequenz geben dort 0,71 /
0,69 — ohne jede Anpassung. Das ist der Beleg, dass Cullens Werte an der Bohrung des Kerns in der richtigen Größe
liegen, und der Grund für den Anker. Über die Naturtöne läuft jede feste Einstellung um den Faktor 5–10 auseinander.

### 3.2 Die Werte von S286 / S287 und die Hebel einzeln (Satz 1, Posaune)

Ausgang: µ 9,09 kg/m², Q 12, H = 0,141 m·Hz / f_L (LR8 a) mit a₂ 1,1, f₂/f₁ 1,18, Q₂ = 1,2 · Q.

| Satz | S / Messung, Naturtöne 2–8 | Mittel | Streuung (Faktor) |
|---|---|---|---|
| Ausgang | 0,37–0,53 | 0,45 | 1,13 |
| a₂ 0,81 / 2,0 | 0,44–0,63 / 0,27–0,35 | 0,53 / 0,30 | 1,14 / 1,11 |
| f₂/f₁ 1,17 / 1,22 | 0,36–0,51 / 0,43–0,55 | 0,42 / 0,49 | 1,12 / 1,09 |
| Q₂/Q₁ 0,76 / 1,68 | 0,40–0,66 / 0,36–0,47 | 0,52 / 0,40 | 1,19 / 1,12 |
| Q 7 / 20 | 0,51–0,84 / 0,32–0,42 | 0,66 / 0,35 | 1,20 / 1,10 |
| µ 17,9, Q 10 | 0,81–1,60 | 1,11 | 1,26 |
| Ruhespalt verdoppelt (H = 0,282 / f_L) | 0,75–0,89 | 0,81 | 1,06 |

- S wächst mit der Masse etwa wie µ^1,3 und mit dem Ruhespalt etwa wie H^0,85; eine größere Güte senkt S.
- Eine feste schwerere Lippe (µ 17,9) hebt S unten auf die Messung und lässt es oben auf das 1,6-Fache laufen; µ muss
  mit f_L fallen.
- Der Ruhespalt allein trifft die Posaune am gleichmäßigsten (Streuung 1,06), braucht aber H = 2,6 mm am zweiten und
  0,67 mm am achten Naturton — das Zwei- bis Fünffache von Cullens Spalt bei 182–237 Hz (0,70–0,25 mm).
- a₂, f₂/f₁ und Q₂ verschieben S um höchstens den Faktor 1,7 und ändern den Gang über die Naturtöne kaum. Für sie
  bleiben die Mediane der Tabelle.

### 3.3 Ein Gesetz am Anker (Sätze 3 und 4)

Anker Cullen bei 210 Hz, µ(f_L) = 16,7 · (f_L / 210)^m, H(f_L) = 0,49 mm · (f_L / 210)^h, b 12 mm; Satz 4 rechnet
m ∈ {0; −0,2; −0,4; −0,6} × h ∈ {−0,6; −0,8; −1,0; −1,2} bei Q 9,5 und 12 an Posaune und Trompete (Trompete Register
3–6). Auszug, sortiert nach der gemeinsamen Streuung über beide Instrumente:

| m / h / Q | Posaune | Trompete | gemeinsam: Mittel, Streuung |
|---|---|---|---|
| −0,6 / −0,6 / 12 | 0,59–0,68 | 0,56–0,73 | 0,63, 1,07 |
| **−0,6 / −0,6 / 9,5 (U)** | **0,67–0,80** | **0,62–0,81** | **0,73, 1,09** |
| −0,4 / −0,8 / 9,5 | 0,66–0,91 | 0,64–0,82 | 0,75, 1,11 |
| −0,4 / −1,0 / 9,5 | 0,69–0,85 | 0,53–0,76 | 0,71, 1,14 |
| −0,4 / −0,6 / 9,5 | 0,59–0,98 | 0,79–0,89 | 0,80, 1,16 |
| −0,2 / −0,6 / 9,5 | 0,51–1,20 | 0,97–1,05 | 0,87, 1,29 |
| 0 / −1,0 / 9,5 | 0,57–1,30 | 0,86–0,92 | 0,85, 1,26 |

- U hat bei Q 9,5 die kleinste gemeinsame Streuung der 16 Paare; mit Q 12 streut dasselbe Paar noch etwas weniger,
  liegt aber im Mittel bei 0,63.
- **Zwei Lesarten des Ziels.** Liest man beide Messungen gleich (S unter der Messung, Ziel um 0,8), ist U das beste
  Paar. Liest man Doc streng als Schwelle (Ziel 1,0 an der Trompete, 0,8 an der Posaune), trifft kein gemeinsames Paar
  beide: an der Trompete passen m = −0,2 / h = −0,6 (0,97–1,05) oder m = 0 / h = −0,8 (0,98–1,09), an der Posaune laufen
  diese von 0,5 bis 1,2–1,4. Das beste gemeinsame Paar in dieser Lesart ist m = −0,4 / h = −0,6 (mittlerer Fehlerfaktor
  1,20; U 1,26). Der Unterschied liegt unter der Streuung zwischen Spielern (§2.2).
- **Wo U landet:** an der Posaune µ 24,7 → 11,0 kg/m², H 0,73 → 0,32 mm über f_L 109 → 420 Hz (Cullen: µ 25,6–13,9,
  H 0,70–0,25 mm bei 182–237 Hz; am unteren Ende ist H 0,03 mm über, am oberen µ 2,9 kg/m² unter Cullens Bereich). An
  der Trompete µ 13,0 → 8,6 kg/m², H 0,38 → 0,25 mm über f_L 318 → 636 Hz (Doc Tab. II, Modell mit einer Schwingung:
  µ 9, H 0,218 → 0,168 mm bei 340 → 703 Hz; der Spalt von U ist dort das 1,5- bis 1,75-Fache).
- **Je Instrument eigene Exponenten** (Satz 3): Posaune m = −0,5 / h = −1 / Q 9,5 gibt 0,68–0,81 (Streuung 1,06);
  Trompete m = 0 / h = −1 / Q 12 gibt 0,76–0,82 (1,03).
- Mediane Cullen fest (µ 17,7, Q 10,5) mit H nach LR8 a: Posaune 0,78–1,52, steigend.
- Alphorn (Naturtöne 2, 6, 8, 12, 16; Satz 3, m = −0,5 / h = −1 / Q 9,5): 826 / 1157 / 1424 / 1935 / 5510 Pa.

## 4. Im Zeitschritt

Messfall wie in S287 (`blechStimmung` aus der Vorlage, dann je Taste der Ton über den Weg der App), Luft 26,85 °C,
Trompete Stimmzug 21 mm, a₂ 1,1, f₂/f₁ 1,18, Q₂ = 1,2 · Q. S ist die Schwelle an der im mf gestimmten Lippe. Je Lauf
rund 2 min auf 11 Threads.

**Die Fassungen.**

| Kürzel | µ | Q | Ruhespalt |
|---|---|---|---|
| eine (heute) | Posaune 9,09; Trompete / Alphorn 9 | 12; 20 | LR8 a; HP5 a; LR15 a — eine Schwingung, 20 °C, alte Bohrung (S286) |
| Mediane S287 | wie heute | wie heute | wie heute |
| **U** | 16,7 · (f_L/210)^(−0,6) | 9,5 (auch 10,5, 12; Alphorn auch 20) | 0,49 mm · (f_L/210)^(−0,6) |
| ein Gesetz mit H ∝ 1/f | 16,7 · (f_L/210)^(−0,5) | 9,5 | 0,49 mm · (f_L/210)^(−1) |
| je Instrument | Posaune 16,7 · (f_L/210)^(−0,5); Trompete 16,7 fest | 9,5; 12 | beide 0,49 mm · (f_L/210)^(−1) |
| Trompete an Doc auf 1,0 | 16,7 · (f_L/210)^(−0,2) | 9,5 | 0,49 mm · (f_L/210)^(−0,6) |
| Ruhespalt als Hebel | wie heute | wie heute | Posaune 0,282 / f_L; Trompete und Alphorn das 1,75-Fache von heute |
| Mediane Cullen | 17,7 fest | 10,5 | wie heute |

### 4.1 Posaune (35 Tasten)

| Fassung | ±10 Cent pp / mf / ff · erreichbar | S / Messung, Naturtöne 2–8 | Pegel mf über den Umfang | pp → ff | *lip* B♭2 / B♭3 | über −40 dB |
|---|---|---|---|---|---|---|
| Messung | – | 1 | – | – | −122 … −239 / +67 … +161; −132 / rund +50 | – |
| eine (heute) | 35 / 35 / 35 · 35 | 0,84–1,00 | 25,9 | 16,6 | −148 / +81; −63 / +48 | 0 |
| Mediane S287 | 33 / 33 / 34 · 35 | 0,37–0,48 | 31,5 | 8,7 | −332 / +163; −141 / +80 | 0 |
| **U, Q 9,5** | 34 / 34 / 34 · 34 | 0,67–0,81 | 35,4 | 11,2 | −300 / +163; −132 / +71 | 0 |
| U, Q 10,5 | 34 / 34 / 34 · 34 | 0,64–0,68 | 33,2 | 10,9 | −299 / +163; −138 / +67 | 0 |
| U, Q 12 | 34 / 34 / 34 · 34 | 0,57–0,64 | 33,7 | 10,5 | −299 / +162; −133 / +70 | 0 |
| U mit m −0,4 / h −0,8 | 34 / 34 / 34 · 34 | 0,66–0,92 | 33,4 | 11,1 | −310 / +162; −132 / +70 | 0 |
| je Instrument (= ein Gesetz mit H ∝ 1/f) | 34 / 34 / 34 · 34 | 0,65–0,88 | 28,8 | 10,9 | −313 / +162; −133 / +70 | 0 |
| Ruhespalt als Hebel | 30 / 32 / 32 · 34 | 0,76–0,84 | 31,3 | 9,9 | −131 / +168; −144 / +70 | 0 |
| Mediane Cullen | 34 / 32 / 33 · 34 | 0,77–1,34 | 32,9 | 11,6 | −324 / +164; −134 / +74 | 0; Taste 74 im ff ohne Ton |

- In allen Fassungen mit zwei Schwingungen an der Bohrung nach LF1 a fehlt der Pedalton 34 (spricht nicht an; 2d). Mit
  U, „je Instrument“ tragen die Kanten 43 / 44 / 45; mit „Hebel“ fehlen 44 / 45, mit „Mediane Cullen“ 43 / 44.
- S je Naturton mit U (Q 9,5): 633 / 961 / 1293 / 1881 / 2029 / 2865 / 3606 Pa = 0,67 / 0,70 / 0,73 / 0,81 / 0,70 /
  0,73 / 0,71 der Messung; der Blasdruck im pp (1,25 · S) 0,84 … 1,01.
- Das Verhältnis S(B♭4) / S(B♭2): gemessen 5,4; U 5,7; je Instrument 4,5; Hebel 5,5; Mediane Cullen 9,4.
- Der Pegel über den Umfang hängt am Exponenten des Ruhespalts: mit H ∝ 1/f ist der Spalt unten größer (0,94 statt
  0,73 mm bei 109 Hz, die tiefen Töne lauter) und oben kleiner (die hohen leiser), die Spanne 6,6 dB(A) kleiner als mit
  U. Tiefster / höchster Pegel im mf: U 70,6 (Taste 41) / 106,0 (Taste 74); je Instrument 74,8 (47) / 103,6 (74).
- Die Reichweite nach unten an B♭2 (−300 … −330) geht bei allen Fassungen mit zwei Schwingungen über die gemessenen
  −239 hinaus; sie gleitet in den Naturton darunter (S286 §8: das gemessene Ende ist nicht nachgebildet).

### 4.2 Trompete (29 Tasten)

| Fassung | ±10 Cent pp / mf / ff · erreichbar | S / Messung, Register 2–6 | Pegel mf über den Umfang | pp → ff | *lip* B♭3 / B♭4 | über −40 dB |
|---|---|---|---|---|---|---|
| eine (heute) | 28 / 28 / 29 · 29 | 0,91–1,07 | 14,1 | 10,7 | −54 / +47; −50 / +18 | 0 |
| Mediane S287 | 25 / 24 / 24 · 28 | 0,41–0,55 | 22,2 | 6,6 | – | 0 |
| **U, Q 9,5** | 29 / 29 / 29 · 29 | 1,01 / 0,80 / 0,74 / 0,73 / 0,67 | 16,5 | 7,2 | −320 / +84; −222 / +53 | 0 |
| U, Q 10,5 | 29 / 29 / 29 · 29 | 0,99 / 0,76 / 0,70 / 0,69 / 0,71 | 16,3 | 7,0 | −320 / +101; −222 / +52 | 0 |
| U, Q 12 | 29 / 29 / 29 · 29 | 0,92 / 0,71 / 0,66 / 0,65 / 0,71 | 16,7 | 6,9 | −320 / +98; −222 / +65 | 0 |
| U mit m −0,4 / h −0,8 | 29 / 29 / 29 · 29 | 1,01 / 0,81 / 0,75 / 0,75 / 0,66 | 16,3 | 7,8 | −321 / +83; −226 / +64 | 0 |
| U mit a₂ 0,81 | 29 / 29 / 29 · 29 | 1,25 / 0,97 / 0,89 / 0,87 / 0,79 | 16,2 | 7,7 | −326 / +99; −212 / +66 | 0 |
| U mit a₂ 2,0 | 25 / 24 / 24 · 28 | 0,71 / 0,54 / 0,51 / 0,51 / 0,43 | 16,4 | 6,8 | −204 / +70; −52 / +56 | 0 |
| ein Gesetz mit H ∝ 1/f | 29 / 29 / 29 · 29 | 1,01 / 0,72 / 0,61 / 0,57 / 0,48 | 12,4 | 7,8 | −321 / +84; −228 / +63 | 0 |
| je Instrument | 29 / 29 / 29 · 29 | 0,92 / 0,79 / 0,80 / 0,86 / 0,78 | 18,4 | 8,5 | −321 / +97; −206 / +57 | 0 |
| Trompete an Doc auf 1,0 | 29 / 29 / 29 · 29 | 1,02 / 0,95 / 1,00 / 1,10 / 1,04 | 21,5 | 8,1 | −319 / +84; −222 / +67 | 0 |
| Ruhespalt als Hebel | 27 / 25 / 25 · 29 | 0,74 / 0,73 / 0,84 / 0,94 / 0,91 | 22,8 | 6,4 | −312 / +91; −61 / +66 | 0 |
| Mediane Cullen | 29 / 29 / 29 · 29 | 1,20 / 1,05 / 1,18 / 1,37 / 1,38 | 22,8 | 8,6 | −306 / +91; −222 / +64 | 0 |

- Mit einer schwereren ersten Schwingung (µ ab rund 13 kg/m² im Bereich der Trompete) stimmt der Stimmer auch die
  Tasten 59–62 und 72, die mit µ 9 fehlten (S287: 25 / 24 / 24); „Hebel“ behält µ 9 und verliert sie wieder.
- An der Trompete fällt S / Messung mit U nach oben (1,01 → 0,67). Eine Fassung, die Doc auf 0,95–1,10 trifft (m = −0,2),
  hat 5 dB(A) mehr Gefälle des Pegels über den Umfang (21,5 statt 16,5).
- a₂ in Cullens Bereich: 0,81 trägt alle Tasten und hebt S um 20 %; 2,0 verliert fünf Tasten. Der Median 1,1 bleibt.
  (a₂ an der Posaune mit U ist im Zeitschritt nicht gerechnet; in der Analyse am Ausgangssatz §3.2.)

### 4.3 Alphorn (20 Tasten, Länge unverändert 3,422 m)

| Fassung | ±10 Cent pp / mf / ff · erreichbar | S an den Naturtönen 16 / 17 / 18 / 19 / 20 / 21 (kPa) | Pegel mf über den Umfang | pp → ff | über −40 dB pp / mf / ff |
|---|---|---|---|---|---|
| eine (heute, 20 °C) | 20 / 20 / 20 · 20 | 2,7 / 3,7 / 5,4 / 8,0 / 11,6 / 16,8 | 35,3 | 9,8 | 0 / 1 / 0 |
| Mediane S287 | 18 / 19 / 19 · 19 | 2,2 / 3,2 / 5,3 / 8,4 / 12,8 / 17,3 | 44,8 | 10,0 | 0 / 0 / 2 |
| **U, Q 9,5** | 18 / 19 / 19 · 19 | 5,4 / 8,2 / 14,4 / 25,4 / 34,8 / 48,5 | 36,5 | 9,8 | 0 / 0 / 4 |
| U, Q 10,5 | 18 / 19 / 19 · 19 | 4,7 / 7,0 / 11,8 / 20,0 / 28,6 / 39,8 | 35,0 | 9,8 | 0 / 2 / 2 |
| U, Q 12 | 18 / 19 / 19 · 19 | 4,0 / 5,7 / 9,3 / 15,0 / 21,6 / 29,5 | 32,4 | 9,8 | 0 / 1 / 2 |
| U, Q 20 | 18 / 18 / 18 · 18 | 2,3 / 3,0 / 4,2 / 5,8 / 8,0 / 10,7 | 28,7 | 10,0 | 1 / 1 / 2 |
| je Instrument: Gesetz der Posaune | 16 / 16 / 18 · 17 | 5,5 / 9,1 / 17,4 / 29,4 / 42,5 / 57,6 | 30,2 | 9,7 | 0; Taste 81 im pp ohne Ton |
| je Instrument: Gesetz der Trompete | 15 / 15 / 18 · 16 | 11,0 / 20,1 / 40,2 / 63,5 / 102 / 177 | 34,1 | 9,4 | 0; Taste 80 im pp ohne Ton |
| Ruhespalt als Hebel | 19 / 19 / 19 · 19 | 3,1 / 4,3 / 6,4 / 9,4 / 13,6 / 19,4 | 43,9 | 9,7 | 1 / 1 / 3 |
| Mediane Cullen | 15 / 16 / 19 · 16 | 15,9 / 29,4 / 60,4 / 96,2 / 167 / 233 | 45,8 | 9,7 | 0; Taste 80 im pp ohne Ton |

- In allen Fassungen fehlt der zweite Naturton (Taste 42: die Reichweite endet 13–24 Cent unter dem Ziel; LF2 a stellt
  die Länge in 34m-10g-3 neu).
- Mit den Gesetzen von Posaune oder Trompete und mit den Medianen Cullen liegt das Ziel an zwei bis drei der Tasten
  81–83 nicht mehr in der Reichweite; mit dem Gesetz der Posaune / Trompete fällt dazu Taste 58 im mf aus ±10 Cent. Mit
  Q 20 fällt Taste 54.
- Die Fälle über −40 dB mit U (Q 9,5) liegen alle im ff: an den Tasten 74 / 76 (−37 dB; 76 auch mit den Medianen S287)
  und an 81 / 83 (−38 / −37 dB).

## 5. Das Alphorn in der höchsten Lage

Schwelle mit U (Q 9,5) je Naturton, dazu je Hertz und der Blasdruck nach LR14 a (pp 1,25 · S, ff 3,4 · S):

| Naturton (Taste) | Ton Hz | S kPa | S je Hz | pp kPa | ff kPa |
|---|---|---|---|---|---|
| 12 (73) | 555 | 2,4 | 4,4 Pa/Hz | 3,0 | 8,2 |
| 14 (76) | 648 | 3,1 | 4,8 | 3,9 | 10,7 |
| 15 (77) | 694 | 3,9 | 5,6 | 4,9 | 13,3 |
| 16 (78) | 740 | 5,4 | 7,2 | 6,7 | 18,2 |
| 17 (79) | 786 | 8,2 | 10,4 | 10,2 | 27,8 |
| 18 (80) | 832 | 14,4 | 17,3 | 18,0 | 49 |
| 19 (81) | 879 | 25,4 | 28,9 | 31,8 | 86 |
| 20 (82) | 925 | 34,8 | 37,7 | 43,6 | 118 |
| 21 (83) | 971 | 48,5 | 49,9 | 60,6 | 165 |

- Gemessen am Menschen: Schwelle 4–8 Pa/Hz an der Trompete (Fletcher, Doc), 8–11 Pa/Hz an der Tenorposaune (Gilbert);
  höchster Blasdruck 25 / 15 / 7 kPa bei drei Trompetern. Bis zum 16. Naturton liegt das Alphorn mit U in diesem
  Bereich; ab dem 18. liegt schon das Pianissimo, ab dem 19. die Schwelle selbst über dem höchsten gemessenen Blasdruck.
- Die Ursache ist die Bohrung, nicht das Gesetz: die Spitzen der Impedanz eines 3,4 m langen Horns sind bei 830–970 Hz
  niedrig. Die Trompete hat mit demselben Gesetz bei 932 Hz (B♭5) 3,5 kPa. Auch heute (eine Schwingung, Lippe nach Doc
  mit Q 20) liegen die Naturtöne 19–21 bei 8,0 / 11,6 / 16,8 kPa, das Fortissimo nach LR14 a rechnerisch bei 27–57 kPa;
  S287 hat das für 2c vorgemerkt.
- Hebel: die Güte. Q 12 senkt S oben um 35–40 % (9,3 … 29,5 kPa an 18–21), Q 20 auf 4,2 … 10,7 kPa — dort fällt aber
  Taste 54 und im pp und mf kommt je ein Fall über −40 dB dazu. Ein steilerer Ruhespalt (H ∝ 1/f) senkt S oben nicht
  (17 … 58 kPa), weil µ dort größer bleibt.

## 6. Der Kipppunkt von LB1-2 a

LB1-2 a kippt nach 2b zu „mit einer Schwingung abschließen“, wenn „die Schwellen der Posaune nicht im 0,8- bis
1,6-Fachen der Messung liegen“. Gerechnet mit U: S liegt bei 0,67–0,81 der Messung (an sechs von sieben Naturtönen
unter 0,8), der Blasdruck im pp (1,25 · S) bei 0,84–1,01.

- Gemessen ist bei Gilbert der Druck beim Spiel im piano, nicht das Einsetzen (§2.1). Der Größe nach entspricht ihm
  der Blasdruck des Kerns im pp, nicht S; S muss darunter liegen.
- Der Kipppunkt war in S286 geschrieben, als die Messwerte für B♭3 / B♭4 falsch notiert waren (§2.6) und die Mediane
  die Schwelle auf 0,37–0,47 halbierten, Cullens feste Lippe sie oben auf das 2,5-Fache hob. Sein Zweck: prüfen, ob
  Werte in Cullens Bereich die Schwellen in die Größe der Messung bringen.
- Wer wörtlich liest (S selbst ab 0,8), findet in Cullens Bereich Fassungen dafür: der Ruhespalt als Hebel (0,76–0,84),
  U mit a₂ 0,81 (Trompete 0,79–1,25; Posaune nicht gerechnet). Beide kosten anderes (§4).

## 7. Was offen bleibt und Hinweise für 2c, 2d und 34m-10g-3

- **2c (Blasdruck):** Dynamik pp → ff 7–12 dB(A) mit jeder Fassung mit zwei Schwingungen (eine: 10–17); die Faktoren
  1,25 … 3,4 von LR14 a sind für die Lippe mit einer Schwingung bestimmt. Pegel im mf über den Umfang an der Posaune
  29–35 dB(A) (eine: 26; LP3 a-Grenze 22 LU, andere Messkette) — mit U am größten; der Exponent des Ruhespalts ist dafür
  ein Hebel (−1 statt −0,6: −6,6 dB(A) an der Posaune, −4,1 an der Trompete). Alphorn oben (§5). Der Faktor 1,25 im pp
  trifft mit U den gemessenen piano-Druck der Posaune auf 0,84–1,01.
- **2d (Stimmer):** Pedalton 34 der Posaune; `schwelleBei` zählt einen Ton unter der Resonanz zur Spitze darunter;
  Alphorn Taste 42 (LF2 a) und, je nach Güte, 54.
- **34m-10g-3:** das Gesetz als Tafelwerte (Masse: Anker, Bezugsfrequenz, Exponent; Ruhespalt wie LR25 a; Güte; a₂,
  f₂/f₁, Q₂/Q₁) mit Quelle Cullen Tab. B und Belegkraft „Rechnung an der Messung“ für die Exponenten; die Bedeutung
  der Linie *lip* (Reichweite an B♭2 nach unten über der Messung).
- **Nicht gerechnet:** a₂ fallend mit f_L (wie in Cullens Tabelle über 182–237 Hz); die Breite b über f_L (Cullen
  18 → 9 mm; hier fest 12 mm, an der Trompete in der Analyse mit 10 mm ohne merklichen Unterschied: 0,43–0,67 gegen
  0,42–0,65); U mit a₂ 0,81 an Posaune und Alphorn; das Mundstück von Doc an der Trompete des Kerns.

## 8. Vorlage (S289)

Drei Fragen, Wortlaut im Gespräch der Sitzung S289 und nach dem Entscheid im Konzept
`docs/audio/Instrumente_IC_Konzept.md` §6 (34m-10g-2b):

1. **Das Lippengesetz** — a: U (ein Gesetz für alle drei, Anker Cullen, Exponenten −0,6, Q 9,5); b: Gesetze je
   Instrument; c: Ruhespalt als Hebel; d: Mediane Cullen fest. Dazu die Güte 9,5 / 10,5 / 12.
2. **Das Alphorn in der höchsten Lage** — a: das Gesetz gilt unverändert, der Umfang oben wird in 2c am Blasdruck
   entschieden (Grenze: höchster gemessener Blasdruck); b: der Umfang endet jetzt am 16. Naturton; c: eigene Güte 20 am
   Alphorn.
3. **Lesart des Kipppunkts von LB1-2 a** — a: verglichen wird der Blasdruck im pp mit der Messung, der Kipppunkt greift
   nicht; b: S selbst muss ab 0,8 liegen, eine Fassung mit höherer Schwelle; c: der Kipppunkt greift, mit einer
   Schwingung abschließen.

## 9. Entscheide (S289)

Patrik, „Alle nach Empfehlung“:

- **LW1 a** (ändert LR8 a, HP5 a, LR15 a): ein Lippengesetz für Posaune, Trompete und Alphorn — Anker Cullen Tab. B
  bei 210 Hz (µ 16,7 kg/m², Ruhespalt 0,49 mm, Breite 12 mm), µ und Ruhespalt ∝ f_L^(−0,6), Güte 9,5, a₂ 1,1,
  f₂/f₁ 1,18, Q₂ = 1,2 · Q₁.
- **LW2 a**: das Gesetz gilt am Alphorn unverändert; der Umfang nach oben wird in 34m-10g-2c mit dem Blasdruck
  entschieden (Grenze: höchster gemessener Blasdruck 25 kPa); bis dahin gilt LR19 a.
- **LW3 a** (präzisiert den Kipppunkt von LB1-2 a): gegen die Messung der Posaune zählt der Blasdruck im pp
  (1,25 · S); der Kipppunkt greift nicht.
- Wortlaut, verworfene Optionen und Kipppunkte: Konzept `docs/audio/Instrumente_IC_Konzept.md` §6 (34m-10g-2b).

Am Code ist in S289 nichts geändert. Im Kern liegt aus S288 die Masse als Gesetz als Probe
(`BlechSpiel::lippeMasseBeiHz`, `lippeMasseExponent`; 0 Hz = fest, Bit für Bit); die Werte von U kommen mit
Rechenfassung 4 in 34m-10g-3 in die Tafel.
