# Herleitung 34m-10g-2e: Fluss und Helligkeit der Lippe mit zwei Schwingungen (Klasse 7)

> **Sitzung:** LumiViz_Session291 (2026-12-18), Fable 5.2 mit Patriks Freigabe für diesen Teilschritt (Merkmal:
> Fehlschlag ohne Ursache), eigene Sitzung, betreut von S285  
> **Auftrag:** Teilschritt 34m-10g-2e (Konzept §6, BF3 a): herleiten, warum die Lippe mit zwei Schwingungen nach LW1 a
> wenig Luft durchlässt und im ff dunkel bleibt, und mit welcher Größe sie Fluss, Verlauf über den Umfang und Dynamik
> zurückbekommt, ohne Reichweite von *lip* und Stimmung an der gemessenen Bohrung zu verlieren; Vorlage; danach BF1 / BF2
> am Messfall nachprüfen  
> **Befund davor:** [2026-12-18_S290_herleitung_blasdruck.md](2026-12-18_S290_herleitung_blasdruck.md) (BF1 a – BF3 a),
> [2026-12-18_S288_herleitung_lippenwerte.md](2026-12-18_S288_herleitung_lippenwerte.md) (LW1 a),
> [2026-12-18_S286_herleitung_lippe_biegung.md](2026-12-18_S286_herleitung_lippe_biegung.md) (LB1-1 a)  
> **Proben:** Messfall `LUMIVIZ_34M10G2C_MEASUREMENT` (in `tests/unit/UnitTests/test_InstrumentModelsBlech.cpp`), in S291
> erweitert um sieben innere Größen je Punkt der Kennlinie und um die Schalter `…_VERH`, `…_GUETE2`, `…_ANSCHLAG`,
> `…_FLAECHE`, `…_SCHWENK`, `…_QUERGESETZ`, `…_MASSEMAX`; Ergebnisse `proben/2026-12-18_S291_fluss_messfall_*.md`
> (43 Läufe), Reichweite `proben/2026-12-18_S291_lippe_messfall_*_G1.md`; Auswerter
> [proben/2026-12-18_S291_fluss_blick.py](proben/2026-12-18_S291_fluss_blick.py) (`--kurz`),
> [proben/2026-12-18_S291_fluss_gleicher_druck.py](proben/2026-12-18_S291_fluss_gleicher_druck.py), die Übersicht aller
> Fassungen an acht Tasten [proben/2026-12-18_S291_fluss_acht_tasten.md](proben/2026-12-18_S291_fluss_acht_tasten.md)  
> **Quellen (PDFs unter `…\cmake\quellen\lippe-rohr\`, in S291 an der Textebene gelesen, nicht am Seitenbild):** Boutin,
> Smith & Wolfe 2015 (JASA 137 (3), 1195–1209: S. 1200 Höhe der Spitzen, S. 1201 mittlerer Fluss, S. 1203 B♭2, S. 1205
> F4); Fréour 2013 (Dissertation McGill, Kap. 6: S. 150 Flussmessung, S. 160–162 Fig. 6.12 / 6.13); Newton 2009
> (Dissertation Edinburgh, Kap. 4.4, gedruckt S. 110–119: mechanische Antwort menschlicher Lippen); Cullen, Gilbert &
> Campbell 2000 Tab. B (Bereiche nach S288 §2.3); Aufnahmen der TU Berlin (S276)  
> **Stand:** entschieden (LQ1 a, LQ2 a; §10). Im Kern und in der Analyse bleibt das Gesetz für a₂, abgeschaltet (kein
> Schritt anders: 14 / 14 Fälle der Abdrücke und der Analyse); die vier widerlegten Proben sind wieder entfernt (Patch
> `proben/2026-12-18_S291_fluss_proben_kern.patch`). In keiner Vorgabe steht ein neuer Wert. Weiter mit 34m-10g-2d.

## 1. Ergebnis in Kürze

1. **Die Ursache ist gemessen.** Mit zwei Schwingungen nach LW1 a öffnet die Lippe in Phase mit dem Druck im Kessel;
   der Ton sitzt dadurch an der Spitze der Impedanz. Am Grundton sieht die Lippe der Posaune dort eine Last von
   15–27 MΩ (Betrag p₁ / u₁ an den Tasten F2 … B♭4; die Spitzen der echten Posaune haben 17–26 MΩ, Boutin u. a. 2015), mit einer Schwingung
   sind es 2,7–10 MΩ, weil der Ton dort weit über der Spitze liegt. Der Druck im Kessel reicht in beiden Fällen bis an
   den Blasdruck und nicht darüber; der Fluss ist dann, was die Bohrung bei diesem Druck annimmt — bei sechsfacher
   Last ein Sechstel.
2. **Deshalb wirkten Ruhespalt, Breite und statischer Anteil nicht** (S290 §7), und deshalb wirken auch drei der fünf
   Größen des Auftrags nicht: die **Fläche der Öffnung** über der Auslenkung (^1,5, ^2), der **Anschlag der Lippen**
   (drei Härten) und der **Schwenkfluss** der Lippe (Boutins „sweeping flow“, 5 und 10 mm). Der Anschlag hebt den Fluss
   um 30–80 % und macht den Ton dunkler; die beiden anderen ändern nichts.
3. **Es wirkt nur, was die zweite Schwingung am gespielten Ton schwächt:** a₂ kleiner, f₂/f₁ größer, Q₂ kleiner. Die
   drei sind eine Familie mit einer Richtung: Fluss, Helligkeit und Dynamik steigen, das Gefälle über den Umfang
   fällt, die Schwelle steigt, und der Ton rückt von der Spitze weg nach oben.
4. **An der festen Bohrung kostet dieselbe Richtung die Stimmung.** Mit f₂/f₁ = 1,5 stimmt die Trompete 16 / 18 / 19
   von 29 Tasten, das Alphorn 13 / 14 / 14 von 20 (mit LW1 a: 29 / 29 / 29 und 18 / 19 / 19). Ein Wert für alle drei
   Instrumente, der die Posaune richtet, gibt es in dieser Familie nicht.
5. **Ein Gesetz über der Lage trägt an allen drei:** a₂ = 1,1 · (f_L / 185 Hz)², höchstens 1,1 — die zweite
   Schwingung ist unter 185 Hz schwächer, darüber wie LW1 a. Posaune: 35 / 35 / 35 Tasten (der Pedalton B♭1 stimmt zum
   ersten Mal), Lautheit über den Umfang 21,4 / 19,9 LU (LW1 a: 33,1 / 28,5; Grenze 22), ff gegen den gemessenen
   Verlauf 22,7 statt 31,5 dB, Dynamik 11,8 statt 9,7 dB(K). Trompete unverändert (29 / 29 / 29; 15,2 / 12,1 LU).
   Alphorn 19 / 20 / 20 Tasten (Taste 42 auf −7 statt −25 Cent), 18,1 / 16,7 LU (22,4 / 21,0).
6. **Es kostet:** die Schwelle der Posaune steigt an den Tasten 41–47 auf das 1,11-Fache von Gilberts piano (sonst
   0,70–0,82), der Ton liegt dort 107–155 Cent über der Resonanz (gemessen rund +14 … +27), die Reichweite von *lip*
   nach unten ist an B♭2 −201 statt −300 Cent (gemessen rund −240), an den Tasten 54–56 ist sie kurz (−32 … −81). Für
   das Gesetz gibt es keine Quelle; es ist angepasst.
7. **Die Messungen des Flusses streuen um mehr als das Doppelte.** Boutin u. a. 2015 (sieben Spieler, B♭2, Blasdruck
   1,4 kPa): 0,14–0,25 l/s. Fréour 2013 (ein Spieler): 0,32 l/s bei 1,32 kPa, 0,78 l/s bei 2,06 kPa. LW1 a liegt mit
   0,10 l/s bei 1,4 kPa unter beiden, das Gesetz mit 0,23 l/s in Boutins Bereich, die Lippe mit einer Schwingung mit
   0,54 l/s über Boutin und an Fréour. „Ein Fünftel der Messung“ (S290) galt gegen Fréours lautes Spiel.
8. **Menschliche Lippen sind anders als Cullens künstliche** (Newton 2009): Güte der Resonanz nach außen 1,5–2,4
   (künstlich 7–12), die zweite Resonanz bei 1,2–1,45 der gespielten Frequenz mit Güte 2,8–5, f₂/f₁ rund 2–3 (künstlich
   1,18). Sechs Sätze in dieser Richtung gerechnet: die Schwelle liegt beim 2- bis 14-Fachen der Messung. Das Modell
   mit zwei gedämpften Schwingern trägt diese Werte nicht.
9. **BF1 a und BF2 a halten** am Messfall mit dem Gesetz (§7).

## 2. Was gemessen wurde

### 2.1 Neue innere Größen im Messfall

Je Punkt der Kennlinie (Taste × Blasdruck), über ganze Perioden der letzten 0,6 s: Anteil der Periode mit offenem
Spalt, größter und mittlerer Spalt, größter Kesseldruck durch den Blasdruck, Spitze des Flusses, und am Grundton die
Phase von p₁ gegen u₁ (positiv: der Fluss eilt vor, die Last ist nachgiebig, der Ton liegt über der Spitze) und der
Betrag p₁ / u₁. Dafür merkt der Kern mit `rememberCup` auch den Spalt je Frame (`BrassInner::gap`).

### 2.2 Proben im Kern (alle abgeschaltet, kein Schritt anders; nach dem Entscheid bleibt nur „a₂ über der Lage“)

| Probe | Feld in `BrassPerformance` | Was sie tut |
|---|---|---|
| Anschlag der Lippen | `lippeAnschlagSteife`, `lippeAnschlagGuete` | unter dem Spalt null eine Rückstellkraft Steife · ω_L² · (−h) und eine Dämpfung auf beide Schwingungen |
| Fläche der Öffnung | `lippeFlaecheExponent` | A = b · H₀ · (h / H₀)^Exponent statt b · h |
| Schwenkfluss | `lippeSchwenkM` | die nach außen schwingende Lippe verdrängt Luft im Kessel, u = b · ℓ · ẏ neben dem Fluss am Spalt |
| a₂ über der Lage | `lipTransverseAtHz`, `lipTransverseExponent`, `lipTransverseMax` | a₂ · (f_L / Bezug)^Exponent, höchstens ein Wert; auch in der Analyse (`LipLinear`) |
| Grenze der Masse | `lippeMasseHoechstens` | die Masse nach dem Gesetz von LW1 a höchstens so groß; auch in der Analyse |

Die Schwelle S rechnet die Analyse. Sie kennt Anschlag, Fläche und Schwenkfluss nicht; an der Schwelle ändern die
ersten beiden nichts (die Lippe schließt dort nicht), der Schwenkfluss verschiebt sie um wenige Prozent.

## 3. Die Ursache

### 3.1 Am Kern gemessen (Posaune, Blasdruck 3,4 · S)

| Taste | Fassung | P kPa | Fluss l/s | p₁ / u₁ MΩ | Phase ° | Kessel max / min durch P | offen | größter Spalt mm | Schwerpunkt Hz | dB(K) |
|---|---|---|---|---|---|---|---|---|---|---|
| B♭2 (46) | LW1 a | 2,15 | 0,146 | 16,6 | +50 | 1,00 / −2,56 | 0,60 | 3,2 | 809 | 82,1 |
| | eine Schwingung | 2,73 | 0,925 | 2,7 | +70 | 0,96 / −2,09 | 0,61 | 7,3 | 1864 | 96,6 |
| B♭3 (58) | LW1 a | 4,40 | 0,247 | 22,9 | +16 | 0,98 / −1,73 | 0,61 | 2,1 | 949 | 94,9 |
| | eine Schwingung | 6,13 | 0,877 | 6,1 | +63 | 0,90 / −1,60 | 0,62 | 3,7 | 2004 | 101,1 |
| B♭4 (70) | LW1 a | 12,26 | 0,565 | 15,2 | +33 | 0,86 / −0,87 | 0,60 | 1,5 | 2393 | 107,2 |
| | eine Schwingung | 16,03 | 1,079 | 9,1 | +58 | 0,75 / −0,84 | 0,62 | 2,0 | 2891 | 110,1 |

- **Der Kessel ist gesättigt.** Solange die Lippe offen ist, steht der Druck im Kessel am Blasdruck (im ff an den
  Tasten 41–70 0,86–1,02 · P; nur an D5 0,47);
  über der Lippe liegt dann fast kein Druck, und durch den Spalt fließt nur, was die Bohrung bei diesem Druck annimmt.
  Der Spalt begrenzt den Fluss nicht: mit 3,2 mm größtem und 1,2 mm mittlerem Spalt gingen an B♭2 bei vollem
  Druckabfall 0,85 l/s durch, es fließen 0,146. Das erklärt, warum Ruhespalt × 2, Breite × 2 (S290) und die Fläche
  ^2 (§4) nichts ändern. Boutin u. a. 2015 messen dasselbe am Spieler: der Bernoulli-Term ist bei offener Lippe „close
  to zero“, der große negative Druck liegt in der geschlossenen Phase (S. 1203).
- **Der Unterschied ist die Last am Grundton.** Mit zwei Schwingungen 15–27 MΩ bei 8–51° (Tasten 41–70, pp und ff;
  an D5 9–11 MΩ), mit einer 2,7–10 MΩ bei 52–72°. Der Hub im Kessel ist fast gleich (an B♭2 7,7 gegen 8,4 kPa); zum selben Druck gehört
  an der kleineren Last der drei- bis sechsfache Fluss. Mit dem Fluss kommt die Leistung: an B♭2 im ff Blasdruck mal
  Fluss 0,31 W gegen 2,5 W (Fréour: 1,6 W), über die Tasten 46–70 wächst sie mit LW1 a um 13,5 dB, mit einer Schwingung
  um 8,4 dB, in Fréours Messung um 3 dB. Das ist das Gefälle über den Umfang.
- **Warum zwei Schwingungen an die Spitze führen.** Die Öffnung folgt dem Druck über der Lippe mit
  G(ω) = (1/µ) · [1/(ω₁² − ω² + iωω₁/Q₁) − a₂/(ω₂² − ω² + iωω₂/Q₂)]. Liegt der Ton zwischen den beiden Resonanzen, sind
  beide Glieder reell von gleichem Vorzeichen und ihre Phasen heben sich auf: die Lippe ist am weitesten offen, wenn
  der Druck im Kessel am größten ist. Die Schwingbedingung verlangt dann eine reelle Last — die Spitze. Mit einer
  Schwingung eilt die Öffnung nach, und der Ton muss über die Spitze, wo die Last nachgiebig und klein ist (S286 §3.1).
  Die Lippe mit zwei Schwingungen ist damit der wirksamere Erreger: die Schwelle ist kleiner (0,67–0,81 von Gilbert
  gegen 0,85–1,01), der Fluss auch.

### 3.2 Gegenproben: was es nicht ist

Posaune, acht Tasten (41, 46, 53, 58, 62, 65, 70, 74); Fluss bei Fréours lautestem Blasdruck durch seinen Fluss,
Tasten 46 … 70:

| Fassung | Fluss / Fréour laut | B♭2 bei 1,4 kPa l/s | offen (B♭2 ff) | Schwerpunkt ff 46 / 58 / 70 Hz | Dynamik dB(K) | Umfang, jede dritte LU |
|---|---|---|---|---|---|---|
| LW1 a | 0,18 … 0,64 | 0,101 | 0,60 | 809 / 949 / 2393 | 9,6 | 25,0 |
| Fläche ^1,5 | 0,18 … 0,73 | 0,098 | 0,60 | 747 / 1089 / 2846 | 10,6 | 26,9 |
| Fläche ^2 | 0,18 … 0,83 | 0,095 | 0,60 | 830 / 1420 / 2981 | 10,9 | 27,2 |
| Anschlag weich (Steife 1, Güte 3) | 0,23 … 0,67 | 0,137 | 0,75 | 584 / 820 / 1299 | 9,7 | 22,1 |
| Anschlag (3, 1) | 0,28 … 0,67 | 0,166 | 0,84 | 484 / 677 / 999 | 8,6 | 19,7 |
| Anschlag hart (10, 0,5) | 0,33 … 0,67 | 0,183 | 0,90 | 449 / 636 / 932 | 8,4 | 18,4 |
| Schwenkfluss 5 mm | 0,19 … 0,65 | 0,111 | 0,61 | 792 / 890 / 2154 | 8,8 | 25,3 |
| Schwenkfluss 10 mm | 0,20 … 0,65 | 0,121 | 0,61 | 764 / 901 / 1996 | 10,2 | 25,0 |
| Schwenkfluss 5 mm + Anschlag weich | 0,25 … 0,67 | 0,150 | 0,74 | 607 / 763 / 1245 | 9,8 | 21,0 |

- **Fläche:** kein Fluss mehr in der Tiefe (gesättigt), nur oben etwas.
- **Anschlag:** die Lippe ist länger offen (bis 90 %; gemessen sind an B♭2 10 % und an F4 6 % geschlossen, Boutin S. 1205)
  und der Fluss an B♭2 kommt in Boutins Bereich, aber der Ton wird dunkel (Schwerpunkt im ff an B♭4 932 statt 2393 Hz)
  und die Dynamik fällt. Das Schließen der Lippe macht die Obertöne; ein weiches Aufsetzen nimmt sie.
- **Schwenkfluss:** Boutin misst an B♭2 180 cm³/s von Spitze zu Spitze bei 400 cm³/s Gesamtfluss (S. 1203), an F4
  wenig; aus dem verdrängten Volumen (210 und 40 mm³) folgt eine wirksame Länge von rund 5 mm. Im Kern dreht er die
  Phase an B♭2 von +50° auf +31° (5 mm) und +15° (10 mm) und ändert den Fluss um 5–10 %.

### 3.3 Was wirkt: die zweite Schwingung am gespielten Ton schwächen

| Fassung (sonst LW1 a) | Fluss / Fréour laut | B♭2 bei 1,4 kPa l/s | S / Gilbert | Phase 46 / 58 / 70 ° | Schwerpunkt ff Hz | Dynamik dB(K) | Umfang, jede dritte LU |
|---|---|---|---|---|---|---|---|
| LW1 a (a₂ 1,1; f₂/f₁ 1,18; Q₂ 1,2 · Q₁) | 0,18 … 0,64 | 0,101 | 0,67–0,81 | +50 / +16 / +33 | 809 / 949 / 2393 | 9,6 | 25,0 |
| a₂ 0,8 | 0,18 … 0,67 | 0,109 | 0,79–0,87 | +50 / +12 / +41 | 810 / 1000 / 2792 | 10,5 | 25,1 |
| a₂ 0,5 | 0,20 … 0,73 | 0,126 | 1,00–1,12 | +50 / +37 / +46 | 831 / 1688 / 2931 | 12,8 | 24,1 |
| a₂ 0,3 | 0,38 … 0,90 | 0,228 | 1,20–1,37 | +64 / +51 / +50 | 1817 / 2402 / 2982 | 14,1 | 12,9 |
| f₂/f₁ 1,10 | 0,17 … 0,61 | 0,096 | 0,56–0,84 | +50 / +14 / +20 | 796 / 891 / 1774 | 8,7 | 24,4 |
| f₂/f₁ 1,30 | 0,32 … 0,70 | 0,178 | 0,93–1,05 | +62 / +48 / +48 | 1110 / 1587 / 2852 | 13,2 | 14,8 |
| f₂/f₁ 1,50 | 0,41 … 0,78 | 0,256 | 1,16–1,35 | +67 / +55 / +51 | 1264 / 2076 / 2950 | 14,8 | 15,1 |
| Q₂ 0,5 · Q₁ | 0,21 … 0,65 | 0,120 | 0,86–0,96 | +54 / +38 / +42 | 828 / 1280 / 2808 | 12,3 | 22,5 |
| Q₂ 0,3 · Q₁ | 0,30 … 0,67 | 0,165 | 1,05–1,18 | +60 / +46 / +44 | 1054 / 1717 / 2909 | 13,3 | 15,8 |
| Q₂ 2,5 · Q₁ | 0,18 … 0,62 | 0,099 | 0,44–0,62 | +50 / −67 / +17 | 798 / 866 / 2051 | 10,3 | 24,6 |
| eine Schwingung (LR8 a) | 0,71 … 0,93 | 0,539 | 0,85–1,01 | +70 / +63 / +58 | 1864 / 2004 / 2891 | 14,5 | 13,6 |

Alle drei Größen ziehen in dieselbe Richtung, und mit ihr steigt die Schwelle: Die Masse muss nachgezogen werden, um
Gilbert zu halten. Innerhalb von Cullens Messbereich (a₂ 0,81–2,0, f₂/f₁ 1,169–1,239, Q₂/Q₁ 0,76–1,68) liegt die
schwächste Ecke bei a₂ 0,81, f₂/f₁ 1,24, Q₂ = 0,76 · Q₁; mit µ 13,9 kg/m² bei 210 Hz (Cullens leichtestes) ist das
Kandidat **E** in §5. Darüber hinaus — f₂/f₁ 1,5 mit µ 10 — Kandidat **V**.

## 4. Was am Spieler gemessen ist

| Größe | Quelle | Wert | LW1 a | eine Schwingung |
|---|---|---|---|---|
| Höhe der Spitzen der Impedanz, Posaune | Boutin 2015 S. 1200 | 17–26 MΩ | p₁ / u₁ 15–27 MΩ | 2,7–10 MΩ |
| Ton zur Spitze, B♭2 | Boutin 2015 (S287 §4) | +14 … +27 Cent, Last nachgiebig | meist 4–21 Cent darüber (S286 §8) | 18–279 Cent darüber (S286 §8) |
| mittlerer Fluss, B♭2, Blasdruck 1,4 kPa, sieben Spieler | Boutin 2015 S. 1201, 1203 | 0,14–0,25 l/s | 0,10 | 0,54 |
| Fluss bei bequemer Stärke, B♭2 … B♭4, ein Spieler | Fréour 2013 Fig. 6.12 | 0,32 … 0,26 l/s bei 1,32 … 4,61 kPa | 0,30 … 0,98 davon | 1,21 … 1,62 davon |
| Fluss bei lautestem Spiel, B♭2 … B♭4, derselbe | Fréour 2013 Fig. 6.13 | 0,78 … 0,49 l/s bei 2,06 … 6,37 kPa | 0,18 … 0,64 davon | 0,71 … 0,93 davon |
| Anteil der Periode mit geschlossener Lippe | Boutin 2015 S. 1205 | B♭2 10 %, F4 6 % | 15–40 % | 18–43 % |
| Kessel bei offener Lippe | Boutin 2015 S. 1203 | am Munddruck (Bernoulli-Term nahe null) | 0,86–1,02 · P (D5 0,47) | 0,75–0,99 · P (D5 0,46) |
| Verlauf des ff über den Umfang | TU (S276) | 8,4 dB | Abweichung 31,5 dB | 16,6 dB |

- **Lage und Sättigung sprechen für die Lippe an der Spitze** (LW1 a), der Fluss bei lautem Spiel und der Verlauf
  des ff für die Lippe darüber. Fréours Fluss misst das Volumen des Brustkorbs (S. 150), Boutins den Fluss im Mund;
  Boutin ordnet seine Werte „relatively quiet playing“ zu.
- **Bei gleichem, gemessenem Blasdruck** (Fréours lautes Spiel, sechs Tasten) weicht der Pegel vom gemessenen Verlauf
  ab um: LW1 a 15,9 dB, E 7,7, V 10,7, das Gesetz G (§5) 8,9, eine Schwingung 6,9. Ein Teil des Gefälles über den
  Umfang kommt also nicht aus der Lippe, sondern aus der Regel 3,4 · S an Tasten, deren Schwelle über der Messung
  liegt (oben) oder darunter (unten).
- **Menschliche Lippen (Newton 2009, zwei Spieler, Posaunenansatz, Antwort der ruhenden Lippe):** Ziel B♭1 (58 Hz):
  Resonanz nach außen 38 Hz, Güte 1,5–2,4; Ziel B♭2 (116 Hz): 55–58 Hz, Güte 1,6–2,4, zweite Resonanz 165–173 Hz
  (ein Spieler) und 140 Hz (der andere), Güte 2,8–5; Ziel F3 (gespielt 170 Hz): 100 Hz, Güte 1,7, zweite um 200 Hz,
  Güte 4–5. Der gespielte Ton liegt zwischen den Resonanzen. Cullens künstliche Lippen, auf denen LW1 a steht: Güte
  7–12, f₂/f₁ 1,17–1,24. Sechs Sätze mit Güte 1,8 und 3, f₂/f₁ 2–3, a₂ 0,2–1, µ 3–5 kg/m² gerechnet
  (`…_trombone_N1` … `N6`): Schwelle 2,05–13,6-mal Gilbert (ein Satz 18–51-mal), ff-Druck 7–36 kPa und mehr, an einer
  bis allen acht Tasten kein gestimmter Ton. Mit dem Lippenmodell des Kerns sind diese Werte nicht spielbar; das stützt die Richtung „zweite
  Schwingung weiter weg und schwächer“, gibt aber keinen Satz.

## 5. Kandidaten über alle Tasten und Instrumente

- **LW1 a:** a₂ 1,1, f₂/f₁ 1,18, Q₂ = 1,2 · Q₁, µ 16,7 kg/m² · (f_L/210)^−0,6 (S290).
- **E** (schwache Ecke in Cullens Bereich): a₂ 0,81, f₂/f₁ 1,24, Q₂ = 0,76 · Q₁, µ 13,9 kg/m² bei 210 Hz.
- **V** (darüber hinaus): f₂/f₁ 1,5, µ 10 kg/m² bei 210 Hz, sonst LW1 a.
- **G** (Gesetz über der Lage): a₂ = 1,1 · (f_L / 185 Hz)², höchstens 1,1; sonst LW1 a. An B♭2 (Lippe um 105 Hz) rund
  0,35, an F2 rund 0,2, ab rund 185 Hz 1,1.
- **Gm:** G und die Masse höchstens 18 kg/m² (der Wert des Gesetzes von LW1 a bei 185 Hz).
- **eine Schwingung** (heute ausgeliefert; S290).

### 5.1 Posaune (35 Tasten)

| Zielgröße | LW1 a | E | V | **G** | Gm | eine Schwingung | Messung |
|---|---|---|---|---|---|---|---|
| Tasten auf ±10 Cent pp / mf / ff | 34 / 34 / 34 | 34 / 34 / 34 | 35 / 34 / 33 | **35 / 35 / 35** | 34 / 34 / 34 | 35 / 35 / 35 | – |
| S / Gilbert (sieben Naturtöne) | 0,67–0,81 | 0,77–0,89 | 0,57–0,75 | 0,70–1,11 | 0,70–0,81 | 0,85–1,01 | 1 |
| pp-Druck (1,25 · S) / Gilbert piano | 0,84–1,01 | 0,96–1,12 | 0,71–0,94 | 0,88–1,39 | 0,88–1,01 | 1,06–1,27 | 1 |
| Lautheit über den Umfang, alle / jede dritte LU | 33,1 / 28,5 | 42,0 / 40,7 (ohne den Pedalton 32,1) | 25,5 / 24,1 (ohne den Pedalton 24,0) | **21,4 / 19,9** | 26,3 / 24,8 | 16,4 / 16,3 | Grenze 22 |
| ff: Abweichung vom Verlauf der TU dB(K) | 31,5 | 29,6 | 25,0 | 22,7 | 25,0 | 16,6 | 0 |
| dasselbe bei Fréours lautem Druck, sechs Tasten | 15,9 | 7,7 | 10,7 | 8,9 | 10,7 | 6,9 | 0 |
| Dynamik pp → ff am Dauerton dB(K), Median | 9,7 | 13,0 | 13,6 | 11,8 | 10,9 | 14,7 | 32,5 |
| Fluss / Fréour laut, am gemessenen Druck (46 … 70) | 0,18 … 0,64 | 0,31 … 0,72 | 0,45 … 0,84 | 0,39; 0,24 … 0,64 | 0,36; 0,21 … 0,64 | 0,70 … 0,93 | 1 |
| Fluss B♭2 bei 1,4 kPa l/s | 0,10 | 0,18 | 0,27 | 0,23 | – | 0,54 | 0,14–0,25 (Boutin) |
| Ton zur Spitze, Tasten 41–47 / 48–53 / ab 57 Cent | +17 … +47 (Taste 47: 55 darunter) / +7 … +19 / +1 … +9 | nicht gemessen | nicht gemessen | +107 … +155 / +21 … +47 / wie LW1 a | – | 18 … 279 | rund +14 … +27 (B♭2) |
| *lip* an B♭2; an B♭3 Cent | −300 / +163; −132 / +71 | nicht gemessen | nicht gemessen | −201 / +121; −132 / +71 | – | – ; −74 / +74 | B♭2 rund −240 / +120; B♭3 −132 / rund +50 |
| Energie neben den Teiltönen über −40 dB | 0 | – | – | 0 (Alphorn: vier Stellen im ff wie mit LW1 a) | – | – | – |

- Im ff gegen die TU je Taste (Modell und Messung je um ihren Median verschoben): G liegt an 34–46 bei +0,6 … +5,1 dB,
  an 47–65 bei −6,9 … −0,3, an 66–74 bei +2,6 … +15,8. Die obere Lage ist in **allen** Fassungen zu laut (eine
  Schwingung +5,6 … +11,5 an 68–74): dort liegt der ff-Druck des Modells (3,4 · S) bei 9–28 kPa, Fréours lautestes
  Spiel an B♭4 bei 6,4 kPa.
- G an den Tasten 54–56: die Lippe liegt dort am Knick des Gesetzes, der Ton steht 36–81 Cent **unter** der Spitze,
  *lip* reicht nach unten nur −32 … −81 Cent (LW1 a −127 … −145), Taste 55 ist 4 LU leiser als ihre Nachbarn.
- Gm zeigt, woher ein Teil des Gewinns von G kommt: nimmt man der tiefen Lage die höhere Schwelle wieder
  (S / Gilbert an B♭2 0,81 statt 1,11), steigt das Gefälle auf 26,3 LU. G bläst B♭2 im ff mit 3,57 kPa (LW1 a 2,15;
  Fréours lautestes 2,06).

### 5.2 Trompete (29 Tasten) und Alphorn (20 Tasten)

| Zielgröße | LW1 a | E | V | **G** | Gm |
|---|---|---|---|---|---|
| Trompete: ±10 Cent pp / mf / ff | 29 / 29 / 29 | 29 / 29 / 29 | 16 / 18 / 19 | 29 / 29 / 29 | (wie G) |
| Trompete: S / Doc | 0,67–1,01 | 0,88–1,40 | 0,71–1,51 | 0,67–1,01 | |
| Trompete: Lautheit über den Umfang LU | 15,2 / 12,1 | 20,1 / 17,7 | 19,4 / 18,8 | 15,2 / 12,1 | |
| Trompete: ff gegen TU dB(K) | 9,7 | 16,5 | 11,2 | 10,1 | |
| Trompete: Dynamik dB(K) | 7,6 | 8,7 | 8,3 | 7,6 | |
| Alphorn: ±10 Cent pp / mf / ff | 18 / 19 / 19 | 19 / 19 / 19 | 13 / 14 / 14 | 19 / 20 / 20 | 19 / 19 / 19 |
| Alphorn: Lautheit über den Umfang LU | 22,4 / 21,0 | 18,8 / 14,8 | 25,6 / 25,6 | 18,1 / 16,7 | 18,9 / 17,3 |
| Alphorn: Dynamik dB(K) | 9,1 | 9,4 | 10,3 | 9,5 | 9,1 |
| Alphorn: Taste 42 Cent pp / mf / ff | −11 / −25 / −30 | – | – | −7 / −6 / −7 | – |

- **V und die Lippe mit einer Schwingung scheitern an der festen Bohrung** — dort liegen Ziele auf oder unter den
  Spitzen (S286 §1 Punkt 7, S287), und eine Lippe, die nur über der Spitze spielt, erreicht sie nicht. Die Posaune
  stellt die Spitze mit dem Zug dorthin, wo die Lippe sie braucht.
- **E hält die Stimmung, verschlechtert aber die Trompete** (Umfang 20,1 statt 15,2 LU, ff gegen die TU 16,5 statt
  9,7 dB) und richtet die Posaune nicht (32,1 LU).
- **G lässt die Trompete unberührt**, weil ihre Lippe über 185 Hz liegt, und hilft dem Alphorn in der Tiefe.

## 6. Lesart

1. Die zweite Schwingung ist an der Tonhöhe richtig und an der Luft sparsam: sie setzt den Ton auf die Spitze, wo die
   Bohrung am wenigsten Fluss annimmt. Gegen Boutin (Lage, Sättigung, Höhe der Last) ist das die gemessene
   Betriebsart; ihr Fluss liegt bei mittlerer Stärke knapp unter Boutins Bereich, bei lautem Spiel weit unter Fréour.
2. In der tiefen Lage der Posaune (41–50) ist sie damit im ff 8–13 dB zu leise und dunkel. Dort — und nur dort — ist
   eine schwächere zweite Schwingung nötig, um unter die Grenze von 22 LU zu kommen; in der Mittellage und an der
   Trompete liegt LW1 a schon im Rahmen.
3. Ein Gesetz über der Lage ist die einzige gerechnete Fassung, die alle drei Instrumente stimmt und die Posaune
   unter die Grenze bringt. Es hat keine Quelle (Cullens Tabelle zeigt über 182–237 Hz den umgekehrten Gang: a₂ unter
   213 Hz 1,14–2,0, darüber 0,81–1,0); die Richtung stützt Newton (am Menschen liegt die zweite Resonanz weiter weg
   und ist schwach).
4. Die Dynamik bleibt in jeder Fassung bei 10–15 dB(K) (gemessen 32,5 / 23,4): im pp bei 1,25 · S ist der Kessel
   schon gesättigt. Das ändert keine der geprüften Größen; der Rest bleibt Pegel (BD3 a).
5. Die obere Lage der Posaune (66–74) ist im ff in allen Fassungen 3–16 dB zu laut; das hängt an der Schwelle dort
   (S an D5 8,3 kPa, Fréour spielt D5 bequem mit 6,0 kPa) und gehört zur Lippe oben oder zum Stimmer (2d).

## 7. BF1 a und BF2 a am Messfall mit dem Gesetz G nachgeprüft

- **BF1 a (1,25 · S / 3,4 · S) hält.** Regeln des Blasdrucks an G, Posaune: 1,25 / 3,4 Dynamik 11,8 dB(K), Umfang ff
  20,7, ff gegen TU 22,7; pp 1,10: Dynamik 15,2, aber pp gegen TU 12,8 statt 9,9; ff fallend mit (f / f_m)^−0,3:
  Umfang ff 18,8, ff gegen TU 20,9, an der Trompete 12,5 statt 10,1. Dieselben Gewichte wie in S290 §9; die Kipppunkte
  greifen nicht. An den Tasten 41–47 liegt der pp-Druck mit G beim 1,39-Fachen von Gilberts piano (B♭2), Fréours
  leisester Druck an B♭2 (0,78 kPa) liegt unter der Schwelle (1,05 kPa).
- **BF2 a (Deckel 25 kPa, ausgeliefert was im pp darunter spielt) hält.** Das Gesetz ändert über 185 Hz nichts: am
  Alphorn bleiben die Schwellen der Naturtöne 16–21 bei 5,4 / 8,2 / 14,4 / 25,4 / 34,8 / 48,5 kPa (Naturtöne 2–18),
  Posaune 74 bei 28,1 kPa im ff.

## 8. Vorlage (S291)

### LQ1 — Die zweite Schwingung der Lippe in der tiefen Lage

**Ort:** Konzept §6, LW1 a (S289: a₂ 1,1, f₂/f₁ 1,18, Q₂ = 1,2 · Q₁ für alle drei Instrumente), BF3 a (S290), LR21 a
(Grenze 22 LU im Wächter LP3 a); Kern `BrassPerformance::lipTransverseStrength`; Teilplan 34m-10g-2d, 34m-10g-3.

**Heutiger Wortlaut (LW1 a):** „Ein Lippengesetz für Posaune, Trompete, Alphorn: Anker Cullen bei 210 Hz (µ 16,7 kg/m²,
Ruhespalt 0,49 mm, Breite 12 mm), µ und Ruhespalt ∝ f_L^(−0,6), Güte 9,5, a₂ 1,1, f₂/f₁ 1,18, Q₂ = 1,2 · Q₁.“

**Problem:** Mit diesen Werten sitzt der Ton an der Spitze der Impedanz, wo die Bohrung am wenigsten Luft annimmt. In
der tiefen Lage der Posaune ist das ff dadurch 8–13 dB zu leise und dunkel; über den Umfang sind es 33,1 LU (Grenze
22). Fläche der Öffnung, Anschlag der Lippen und Schwenkfluss ändern das nicht; eine überall schwächere zweite
Schwingung verstimmt Trompete und Alphorn.

- **a (Empfehlung): a₂ als Gesetz über der Lippenfrequenz.** „Die Stärke der zweiten Schwingung folgt der
  Lippenfrequenz: a₂ = 1,1 · (f_L / 185 Hz)², höchstens 1,1 (ändert LW1 a; f₂/f₁ 1,18, Q₂ = 1,2 · Q₁, Masse, Ruhespalt
  und Güte bleiben). Belegkraft: angepasst an Lautheit über den Umfang und Stimmung, Richtung nach Newton 2009.
  Gerechnet: Posaune 35 / 35 / 35 Tasten mit dem Pedalton, 21,4 / 19,9 LU, ff gegen die TU 22,7 dB, Dynamik
  11,8 dB(K); Trompete unverändert; Alphorn 19 / 20 / 20, 18,1 / 16,7 LU. Bekannte Abweichungen mit Wert: Schwelle der
  Posaune an den Tasten 41–47 beim 1,11-Fachen von Gilbert (pp 1,39), der Ton dort 107–155 Cent über der Resonanz,
  *lip* an den Tasten 54–56 nach unten −32 … −81 Cent, Fluss in der Mittellage 0,24–0,45 von Fréours lautem Spiel,
  obere Lage im ff 3–16 dB über dem gemessenen Verlauf. Bezugsfrequenz, Exponent und der Knick an 54–56 werden in
  34m-10g-2d mit dem Stimmer nachgestellt; Maß ist die Grenze von 22 LU bei S / Gilbert höchstens 1,0 an B♭2.“
- **b: LW1 a bleibt, die Posaune als bekannte Abweichung.** Posaune 33,1 / 28,5 LU im Wächter LP3 a mit Wert, ff in der
  Tiefe −8 … −13 dB, Fluss 0,18–0,64 von Fréours lautem Spiel (0,10 l/s gegen Boutins 0,14–0,25), Dynamik 9,7 dB(K);
  dafür der Ton an der Resonanz (4–21 Cent darüber, gemessen +14 … +27), *lip* an B♭2 −300 / +163, S / Gilbert
  0,67–0,81; der Pedalton und Alphorn 42 stimmen nicht (2d).
- **c: die schwache Ecke in Cullens Messbereich für alle drei** (a₂ 0,81, f₂/f₁ 1,24, Q₂ = 0,76 · Q₁, µ 13,9 kg/m²
  bei 210 Hz). Jeder Wert liegt in der Tabelle der Quelle. Posaune 34 / 34 / 34, 32,1 LU ohne den Pedalton (er spricht
  an, 24 LU unter der Mitte), Dynamik 13,0, Fluss an B♭2 0,18 l/s (in Boutins Bereich), S / Gilbert 0,77–0,89; Trompete
  29 / 29 / 29, aber 20,1 / 17,7 LU und ff gegen die TU 16,5 statt 9,7 dB; Alphorn 19 / 19 / 19, 18,8 / 14,8 LU.
  Reichweite von *lip* nicht gemessen.
- **d: je Instrument — die Posaune mit f₂/f₁ 1,5 und µ 10 kg/m², Trompete und Alphorn nach LW1 a.** Posaune
  35 / 34 / 33, 24,0 LU ohne den Pedalton (25,5 mit), Dynamik 13,6, Fluss 0,45–0,84 von Fréours lautem Spiel, S / Gilbert
  0,57–0,75; an Trompete und Alphorn dieselben Werte nicht spielbar (16 / 18 / 19 und 13 / 14 / 14 Tasten). Hebt „ein
  Lippengesetz für alle drei“ (LW1 a) auf; Reichweite von *lip* nicht gemessen.
- **e: a mit der Masse höchstens 18 kg/m².** Schwelle wieder 0,70–0,81 von Gilbert, dafür 26,3 / 24,8 LU, 34 / 34 / 34
  Tasten, Dynamik 10,9; Alphorn 19 / 19 / 19, 18,9 / 17,3 LU.
- **f: zurück zur Lippe mit einer Schwingung** (LB1-1 b). Posaune 16,4 LU, Dynamik 14,7, Fluss 0,70–0,93 von Fréours
  lautem Spiel; *lip* −74 / +74 Cent; an der gemessenen Bohrung der Trompete 11 / 12 / 15 von 29 Tasten (S290).

*Warum die Empfehlung:* Den Ausschlag gibt, dass a als einzige gerechnete Fassung alle Tasten aller drei Instrumente
stimmt und die Posaune unter die Grenze bringt, ohne der Trompete etwas zu nehmen — und dass sie den Fehler dort
behebt, wo er liegt: in der tiefen Lage, nicht überall. Für b spricht, dass LW1 a in Lage, Sättigung und Last die
Betriebsart ist, die Boutin am Spieler misst, und dass kein Wert angepasst ist; das wiegt weniger, weil die Posaune
dann mit 33 LU ausgeliefert wird, ihr ff in der Tiefe 8–13 dB unter dem gemessenen Verlauf liegt und das in jedem
Stück zu hören ist, während die 107–155 Cent zwischen Ton und Resonanz im Programm niemand sieht oder hört (der Zug
ist eine innere Größe). Für c spricht die Quelle je Wert; es richtet die Posaune nicht und verschlechtert die
Trompete gegen ihre Messung. d hat an der Posaune den größeren Fluss und die größere Dynamik, bleibt aber mit 24,0 LU
über der Grenze, gibt das eine Gesetz auf und verliert zwei Tasten im ff. e hält die Schwelle und verfehlt die Grenze — es zeigt, dass a seinen Gewinn zum Teil über den höheren
Blasdruck in der Tiefe holt. f widerspricht der gemessenen Bohrung. Die Empfehlung kippt zu b, wenn der Ton an der
Resonanz als Zielgröße vor der Lautheit steht (etwa, weil 34m-10h die Bindung über die Naturtöne aus der Lage zur
Resonanz rechnet); zu d, wenn ein Lippengesetz je Instrument wieder zulässig ist; zu e mit einem Zwischenwert der
Masse, wenn die Schwelle an B♭2 höchstens 1,0 von Gilbert sein muss und 22 LU damit nicht erreichbar sind.

### LQ2 — Der Luftfluss als Zielgröße: welche Messung gilt

**Ort:** Konzept §6, BF3 a (S290: „Zielgrößen: Fluss je Ton von leise nach laut (Fréour 2013 / 2010)“); Merker im
Steckbrief („der Fluss des Kerns … gehört zu den Zielgrößen jeder Lippenfassung“).

**Heutiger Wortlaut (S290 §1):** „Fluss im ff in der Tiefe ein Fünftel der Messung (B♭2: 0,15 statt 0,78 l/s).“

**Problem:** Die zwei Messungen des Flusses an der Posaune liegen um mehr als das Doppelte auseinander: sieben Spieler
bei Boutin 0,14–0,25 l/s an B♭2 bei 1,4 kPa, ein Spieler bei Fréour 0,32 l/s bei 1,32 kPa und 0,78 l/s bei 2,06 kPa.
Gegen Fréours lautes Spiel trifft nur die Lippe weit über der Resonanz (0,70–0,93), die an der festen Bohrung nicht
stimmt; gegen Boutin liegt sie beim Doppelten.

- **a (Empfehlung): ein Bereich aus beiden Messungen, Fréours lautes Spiel als bekannte Abweichung.** „Der Fluss des
  Kerns wird je Lippenfassung an zwei Stellen berichtet: an B♭2 bei 1,4 kPa gegen 0,14–0,25 l/s (Boutin u. a. 2015,
  sieben Spieler) und an den sieben Tönen bei Fréours bequemer Stärke (Fig. 6.12) — Ziel ist das 0,5- bis 1,5-Fache.
  Fréours lautestes Spiel (Fig. 6.13) wird mitberichtet; die Abweichung dort ist bekannt (mit LQ1 a 0,24–0,64 der
  Messung, an B♭2 0,39).“
- **b: Fréours lautes Spiel bleibt das Ziel.** Keine Fassung mit zwei Schwingungen erreicht es (LW1 a 0,18–0,64,
  LQ1 a 0,24–0,64, LQ1 d 0,45–0,84); die Lippe müsste weit über die Resonanz, und Trompete und Alphorn verlieren die
  Stimmung.
- **c: der Fluss ist nur Bericht, keine Zielgröße.** Dann zählen Pegel und Stimmung allein; der Fluss war aber die
  Größe, an der die Ursache sichtbar wurde.

*Warum die Empfehlung:* Den Ausschlag gibt, dass Boutin an sieben Spielern misst und dazu die Lage des Tons, die Last
und die Sättigung des Kessels — die Größen, an denen das Modell gebaut ist —, während Fréour einen Spieler über den
Brustkorb misst. Für b spricht, dass nur Fréour lautes Spiel misst und dass dort der Pegel fehlt; das wiegt weniger,
weil das Ziel dann nur mit einer Lippe erreichbar ist, die der gemessenen Lage widerspricht. c verliert eine
unabhängige Prüfgröße. Die Empfehlung kippt zu b, wenn eine zweite Messung (Bouhuys 1968 liegt nicht vor) Fréours
Fluss bei lautem Spiel bestätigt.

**Programmläufe nach dem Entscheid (gemessen in S291):** Messfall 2c je Instrument über alle Tasten 135–170 s, an acht
Tasten 60–130 s; Messfall 34m-10g (Stimmung und Reichweite) je Instrument 110–195 s; Bau der Unit-Tests unter
Release-clang nach einer Änderung am Kern 3–5 min. Das Nachstellen des Gesetzes in 2d sind je Wert drei Läufe 2c und
zwei bis drei Läufe 34m-10g, rund 15 min; länger wird es, wenn mehrere Werte durchzugehen sind (fünf Werte rund 75 min
in Stücken).

## 9. Was offen bleibt

- Reichweite von *lip* für E und V ist nicht gemessen (beide sind nicht empfohlen).
- Das Gesetz G ist mit einem Wertepaar (185 Hz, Exponent 2) und einem zweiten (233 Hz, Exponent 2: zwei Tasten ohne
  Ton) gerechnet; Bezugsfrequenz, Exponent und die Masse in der Tiefe sind nicht durchgestimmt.
- Sätze nach Newton mit kleinerem Ruhespalt oder anderer Kopplung sind nicht gerechnet; die Messung gilt der ruhenden
  Lippe ohne Blasdruck.
- Die Dynamik (10–15 dB(K) gegen 32,5 / 23,4) und die obere Lage der Posaune im ff (§6 Punkte 4, 5).
- Die Quellen dieser Sitzung sind an der Textebene gelesen; die Zahlen aus Boutin 2015 und Newton 2009 vor dem
  Eintrag in die Tafel am Seitenbild gegenlesen. Tabelle 4.2 bei Newton ist in der Textebene verschoben und hier nicht
  benutzt.
- Die Schalter `…_ANSCHLAG`, `…_FLAECHE`, `…_SCHWENK`, `…_MASSEMAX` des Messfalls gibt es nach dem Entscheid nicht mehr;
  wer diese Läufe wiederholen will, spielt den Patch `proben/2026-12-18_S291_fluss_proben_kern.patch` ein.

## 10. Entscheide (S291)

Patrik, 2026-12-18, „Alle nach Empfehlung“:

- **LQ1 a** (ändert LW1 a): Die Stärke der zweiten Schwingung folgt der Lippenfrequenz, a₂ = 1,1 · (f_L / 185 Hz)²,
  höchstens 1,1; f₂/f₁ 1,18, Q₂ = 1,2 · Q₁, Masse, Ruhespalt und Güte bleiben. Belegkraft: angepasst an Lautheit über
  den Umfang und Stimmung, Richtung nach Newton 2009. Bekannte Abweichungen mit Wert: Schwelle der Posaune an den
  Tasten 41–47 beim 1,11-Fachen von Gilbert (pp 1,39), der Ton dort 107–155 Cent über der Resonanz, *lip* an den
  Tasten 54–56 nach unten −32 … −81 Cent, Fluss in der Mittellage 0,24–0,45 von Fréours lautem Spiel, obere Lage im
  ff 3–16 dB über dem gemessenen Verlauf. Bezugsfrequenz, Exponent und der Knick an 54–56 werden in 34m-10g-2d mit
  dem Stimmer nachgestellt; Maß ist die Grenze von 22 LU bei S / Gilbert höchstens 1,0 an B♭2. Die Werte kommen mit
  Rechenfassung 4 in 34m-10g-3 in die Tafel.
- **LQ2 a** (präzisiert BF3 a): Der Fluss des Kerns wird je Lippenfassung an zwei Stellen berichtet — an B♭2 bei
  1,4 kPa gegen 0,14–0,25 l/s (Boutin u. a. 2015, sieben Spieler) und an den sieben Tönen bei Fréours bequemer Stärke
  (Fig. 6.12), Ziel das 0,5- bis 1,5-Fache. Fréours lautestes Spiel (Fig. 6.13) wird mitberichtet; die Abweichung
  dort ist bekannt (mit LQ1 a 0,24–0,64 der Messung).
- BF1 a und BF2 a bleiben (§7).

Nach dem Entscheid: Anschlag, Fläche, Schwenkfluss und Massengrenze aus Kern, Analyse und Messfall entfernt; das
Gesetz bleibt als `BrassPerformance::lipTransverseAtHz`, `lipTransverseExponent`, `lipTransverseMax` und in `LipLinear`,
abgeschaltet (0 Hz); `InstrumentModels` 0.55.0, `InstrumentMeasure` 0.28.0.
