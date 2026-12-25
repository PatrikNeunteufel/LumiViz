# Herleitung 34m-10g-2c: Blasdruck für pp und ff mit zwei Schwingungen der Lippe (Klasse 7)

> **Sitzung:** LumiViz_Session290 (2026-12-18), Fable 5.2 mit Patriks Freigabe für diesen Teilschritt, eigene Sitzung,
> betreut von S285  
> **Auftrag:** Teilschritt 34m-10g-2c (Konzept §6, nach LB1-2 a): der Blasdruck für pp und ff (LR14 a) an der Lippe
> mit zwei Schwingungen nach LW1 a, geprüft gegen die Dynamik (BD1 a – BD3 a) und die Lautheit über den Umfang (LP3 a,
> Klasse 7 mit 22 LU, LR21 a); nach LW2 a der Umfang des Alphorns nach oben am Blasdruck (Grenze 25 kPa); nach LW3 a
> gegen Gilbert der Blasdruck im pp; Vorlage  
> **Befund davor:** [2026-12-18_S288_herleitung_lippenwerte.md](2026-12-18_S288_herleitung_lippenwerte.md) (LW1 a – LW3 a),
> [2026-12-18_S287_herleitung_luft_resonanzen.md](2026-12-18_S287_herleitung_luft_resonanzen.md) (LF1 a, LF2 a),
> [2026-12-07_S250_herleitung.md](2026-12-07_S250_herleitung.md) §8 (LR14 a)  
> **Proben:** Messfall „34m-10g-2c Messfall: Blasdruck pp und ff …“ (`LUMIVIZ_34M10G2C_MEASUREMENT=<datei.md>`, in
> `tests/unit/UnitTests/test_InstrumentModelsBlech.cpp`; Variablen `…_NUR`, `…_FAKTOREN`, `…_LIPPE`, `…_SPALT`,
> `…_DECKEL`, `…_QUER`, `…_BREITE`, `…_TASTEN`), Ergebnisse `proben/2026-12-18_S290_blasdruck_messfall_*.md`, Auswerter
> [proben/2026-12-18_S290_blasdruck_auswertung.py](proben/2026-12-18_S290_blasdruck_auswertung.py), sein Bericht über
> alle Dateien [proben/2026-12-18_S290_blasdruck_auswertung.md](proben/2026-12-18_S290_blasdruck_auswertung.md); die
> wieder entfernte Probe im Kern als Patch `proben/2026-12-18_S290_blasdruck_probe_kessel.patch`  
> **Quellen:** Fréour 2013 (Dissertation McGill, Kap. 6: Aufgabe S. 159, Fig. 6.12 S. 160, Fig. 6.13 S. 162 — Text und
> Bildunterschrift in S290 an der Textebene des PDFs nachgelesen, die Zahlen aus der Recherche
> [recherche/2026-12-17_S281_blech_fluss_volumen_atemstellen.md](recherche/2026-12-17_S281_blech_fluss_volumen_atemstellen.md)
> §1.3, dort am Seitenbild abgelesen); Fréour, Caussé & Cossette 2010 (ebd. §1.1); Gilbert, Leblanc & Vergez 2018
> Abb. 4 und Doc, Vergez & Hannebicq 2023 Tab. I (Recherche S249 §10); Fletcher & Tarnopolsky 1999 (S. 875, Abb. 1);
> Weinzierl u. a. 2018 Tab. I und die Aufnahmen der TU Berlin (DepositOnce 19858), gemessen in S276
> ([proben/2026-12-15_S276_tu_posaune_pp_ff.md](proben/2026-12-15_S276_tu_posaune_pp_ff.md),
> [proben/2026-12-15_S276_trompete_dynamik.md](proben/2026-12-15_S276_trompete_dynamik.md), Pegel je Ton in
> `proben/2026-12-15_S276_tu_posaune_pegel.tsv`, `…_tu_trompete_pegel.tsv`)  
> **Stand:** entschieden (BF1 a, BF2 a, BF3 a; §11). Am Kern und an den Bibliotheken ist nichts geändert; neu sind der
> Messfall im Test und der Auswerter. Weiter mit 34m-10g-2e.

## 1. Ergebnis in Kürze

1. **Die Faktoren 1,25 / 3,4 von LR14 a passen zu drei unabhängigen Messungen des Blasdrucks.** Leisestes Spiel liegt
   beim 0,94- bis 1,48-Fachen der Schwelle S des Modells mit LW1 a (Fréour 2013 Posaune, Fréour u. a. 2010 Trompete),
   das piano bei Gilbert beim 1,24- bis 1,49-Fachen (1,25 · S trifft es auf 0,84–1,01, LW3 a hält). Lautestes Spiel
   liegt beim 1,8- bis 3,3-Fachen (ein Posaunist, „so laut wie bequem“) und beim 2,5-Fachen (drei Trompeter); 3,4 ist
   der Median der Extreme (LR14 a).
2. **Die Dynamik lässt sich mit dem Blasdruck nicht holen.** Über 1,5 · S steigt der Pegel im Modell um rund 1 dB je
   dB Blasdruck. Von 1,25 · S nach 3,4 · S (8,7 dB im Druck) gibt das am Dauerton 9,7 / 7,6 / 9,5 dB(K) (Posaune /
   Trompete / Alphorn, Median); gemessen sind zwischen „so leise wie möglich“ und „so laut wie möglich“ 32,5 / 23,4 dB
   (TU). Näher an der Schwelle wird es steiler (1,05 · S: 13,8 / 12,9 / 14,9 dB), dort liegt aber kein gemessener
   Blasdruck mehr, und die Schwankung des Blasdrucks nach AT1-1 a (5–7 % im pp) trägt den Ton unter die Schwelle.
3. **Die Lautheit über den Umfang liegt an der Posaune weit über der Grenze — und am Blasdruck liegt es nicht.**
   Einzelton bei Stufe −3 dB nach der Kette des Wächters LP3 a, am Kern gemessen: Posaune **33,1 LU** über alle Tasten,
   28,5 LU über jede dritte (Grenze 22 LU, LR21 a); Trompete 15,2 / 12,1; Alphorn 22,4 / 21,0. Die echte Posaune ist im
   ff über dieselben Tasten auf **8,4 dB** eben, im pp steigt sie um 20,0 dB (TU). Kein Blasdruck in der Größe der
   Messungen bringt das Modell dorthin (§6.3).
4. **Der Vergleich mit der Lippe mit einer Schwingung zeigt, woher es kommt.** Dieselbe Posaune, dieselbe Bohrung und
   Luft, die heutige Lippe mit einer Schwingung: **16,4 LU** über alle Tasten, ff gegen die TU-Messung bis F4 auf
   ±4 dB, Dynamik 14,7 dB(K), Luftfluss im ff das 1,2- bis 2,2-Fache der Messung. Mit zwei Schwingungen (LW1 a): 33,1 LU,
   ff gegen die Messung −13 … +18 dB, Dynamik 9,7 dB(K), **Fluss im ff in der Tiefe ein Fünftel der Messung** (B♭2:
   0,15 statt 0,78 l/s). Der Ton der tiefen Lage ist im ff dunkel (Schwerpunkt im Median 0,95 statt 2,4 kHz).
5. **Kein geprüfter Lippenwert behebt das.** Ruhespalt ∝ 1/f (Kipppunkt von LW1 a): Posaune 29,5 / 24,1 LU, Fluss
   unverändert, Schwellen schlechter (Trompete S / Messung 0,42–1,01). Ruhespalt verdoppelt bei leichter Lippe, Breite
   der Lippe 24 mm: 28–29 LU, Fluss unverändert. Auch die zweite Schwingung ohne statischen Anteil (vom Druck im Kessel
   getrieben, als Probe im Kern gebaut und wieder entfernt) ändert nichts: 32,7 LU. Die Ursache ist damit eingegrenzt
   (sie liegt an der Lippe mit zwei Schwingungen, nicht an Bohrung, Luft oder Blasdruck), aber nicht gefunden.
6. **Deckel und Umfang oben.** Mit LW1 a und 3,4 · S läge ff an Posaune 74 bei 28,1 kPa, am Alphorn ab dem 17. Naturton
   bei 27,8 kPa und mehr. Mit einem Deckel von 25 kPa (LW2 a) stehen am Alphorn die Naturtöne bis 18 unter dem Deckel
   (pp 18,0 kPa, Dynamik bis zum Deckel 4,0 dB), 19–21 nicht (schon pp 31,8 kPa und mehr).
7. **Neu als Zielgrößen:** der gemessene Blasdruck von der leisesten zur lautesten Stärke und der Luftfluss je Ton
   (Fréour), der Verlauf des Pegels über den Umfang im pp und ff je Ton (TU). 2b hatte nur an den Schwellen gestimmt.

## 2. Zielgrößen und Quellen

### 2.1 Blasdruck

| Quelle | Was gemessen ist | Werte |
|---|---|---|
| Gilbert u. a. 2018 Abb. 4 (Tenorposaune, vier Spieler) | mittlerer Munddruck im *piano*, Naturtöne 2–8 | 944 / 1372 / 1779 / 2333 / 2888 / 3916 / 5109 Pa |
| Fréour 2013 Fig. 6.13 (Tenorposaune, ein Spieler) | Munddruck und Fluss über einen Ton mit wachsender und fallender Stärke | B♭2 0,78 … 2,06 kPa; F3 1,37 … 2,55; B♭3 1,77 … 3,53; D4 1,77 … 3,63; F4 2,35 … 4,22; B♭4 3,63 … 6,37 |
| Fréour 2013 Fig. 6.12 (derselbe) | Munddruck bei bequemer Stärke | B♭2 1,32; F3 1,91; B♭3 2,45; D4 2,99; F4 3,48; B♭4 4,61; D5 6,03 kPa |
| Fréour u. a. 2010 (B♭-Trompete, drei Spieler) | Munddruck pp / mf / ff | B♭3 1,07–1,5 / 1,42–2,63 / 2,05–3,67; D5 2,85 / 5,05 / 5,4–6,45; B♭5 5,22 / 7,15–7,75 / 8,75–9,07 kPa |
| Doc u. a. 2023 Tab. I (Trompete) | Schwelle, Register 2–6 | 1047 / 1788 / 2477 / 3158 / 4109 Pa |
| Fletcher & Tarnopolsky 1999 | größter Blasdruck von drei Trompetern | rund 25 / 15 / 7 kPa (S. 875); größter / kleinster je Ton 2,4–4,2 (Abb. 1, LR14 a) |

- Fréour 2013: der Text der Aufgabe nennt „from mp to ff back to mp“ (S. 159), die Unterschrift von Fig. 6.13 „from pp
  to ff and back to pp“; kleinster und größter Druck stehen im Text (8 cmH₂O bei 114 Hz, rund 65 cmH₂O bei 450 Hz).
  Hier gelesen als „leiseste bis lauteste Stärke dieser Aufgabe“; ein Spieler, Ablesung ±2 cmH₂O (±0,2 kPa).
- Fréour u. a. 2010: Mittel der Spieler mit lesbarem Druck (an D5 und B♭5 ist er bei Spieler 1 und teils 3
  unterschätzt, Recherche S281 §1.1).

### 2.2 Luftfluss

| Quelle | Werte (leise … laut, l/s) |
|---|---|
| Fréour 2013 Fig. 6.13, Posaune | B♭2 0,12 … 0,78; F3 0,19 … 0,78; B♭3 0,15 … 0,62; D4 0,17 … 0,61; F4 0,14 … 0,48; B♭4 0,12 … 0,49 |
| Fréour 2013 Fig. 6.12, Posaune, bequem | 0,32 / 0,345 / 0,323 / 0,308 / 0,262 / 0,257 / 0,197 (B♭2 … D5) |
| Fréour u. a. 2010, Trompete, Mittel aus drei Spielern | B♭3 0,134 … 0,477; D5 0,063 … 0,297; B♭5 0,028 … 0,187 |

Der Fluss fällt mit der Tonhöhe und wächst von leise nach laut auf das Vier- bis Siebenfache. Im Kern ist der Fluss
der Lippe eine innere Größe (`BrassInner::flow`); das Flussgesetz `airFlow` der Lunge (34m-10f-1) ist eine Tafel aus
denselben Messungen und geht nicht in den Ton ein — der Fluss des Kerns war bisher mit keiner Messung verglichen.

### 2.3 Pegel: Dynamik je Taste und Verlauf über den Umfang

TU Berlin (Weinzierl u. a.), reflexionsarm, 32 Mikrofone, je Ton „so leise wie möglich“ (pp) und „so laut wie möglich“
(ff); gemessen in S276 K-bewertet am gehaltenen Teil (`L_dauer`, nah am Maß `sustainedToneLevel` des Stimmers).

| Größe | Posaune (Tasten 41–74) | Trompete (Tasten 54–82) |
|---|---|---|
| ff − pp je Taste (kleinste … Median … größte) | 16,8 … 32,5 … 37,4 dB | 14,6 … 23,4 … 28,9 dB |
| Verlauf über den Umfang im ff (Spanne) | 8,4 dB | 10,1 dB |
| Verlauf über den Umfang im pp (Spanne) | 20,0 dB | 22,2 dB |

Die Dynamik fällt nach oben (Posaune 30–37 dB bis F4, 17–22 dB an 71–74); der Pegel im ff ist über den Umfang fast
eben, das Gefälle steckt im pp. Dazu passt Fletcher & Tarnopolsky Abb. 1 (Trompete: 12 dB(A) am größten, 30 am
kleinsten Blasdruck; Quelle der Grenze 22 LU, LR21 a). Für das Alphorn ist nichts gemessen (LA1-1 a).

### 2.4 Die übrigen Zielgrößen

| Zielgröße | Maß | Bezug |
|---|---|---|
| Lautheit über den Umfang | Einzelton 0,5 s bei Stufe −3 dB, Momentary-Maximum, Spanne über die Tasten; hier am Kern (48 kHz, über `levelAt` und `computeBrassTone`), der Wächter misst über die App an jeder dritten Taste | LP3 a, Klasse 7: 22 LU (LR21 a); Alphorn heute bekannte Abweichung 27,0 LU (LA1 a) |
| Dynamik pp → ff am Dauerton | `sustainedToneLevel` bei Expression 0 und 1, dB(K) (BD2 a); der Rest bis zur Stufe ist Pegel (BD3 a) | heute (eine Schwingung, S272) Posaune 6,2 … 14,6 … 18,5 dB |
| Tasten auf ±10 Cent | pp / mf / ff nach dem Stimmer | alle |
| höchster Blasdruck | – | 25 kPa (LW2 a) |
| Schwankung des Blasdrucks im pp | Standardabweichung, Vorgaben von *Breath* | Posaune 5 %, Trompete 6 %, Alphorn 7 % (AT1-1 a, S279) |
| Einschwingen | Zeit, bis der Hub im Kessel dauerhaft über dem halben Endwert liegt; die Lippe beginnt auf ihrer Öffnung (LR16 a) | 9–35 Perioden (S271) |

## 3. Messfall und Auswerter

Der Messfall baut je Instrument das Spiel der Vorlage mit der Lippe nach LW1 a (µ 16,7 kg/m² bei 210 Hz, Ruhespalt
0,49 mm bei 210 Hz, beide ∝ f_L^(−0,6), Güte 9,5, Breite 12 mm, a₂ 1,1, f₂/f₁ 1,18, Q₂ = 1,2 · Q₁), der Luft nach LF1 a
(26,85 °C) und an der Trompete dem Stimmzug nach LF2 a (21 mm), stimmt es mit `brassTuning` und misst je Taste:

- die Tafel des Stimmers (Register, S, Ende der Kennlinie, Blasdruck, Cent und dB(A) bei pp / mf / ff);
- den Dauerton K-bewertet bei Expression 0 / 0,5 / 1 (`sustainedToneLevel`) und die gestimmte Dynamik (`dynamicRange`);
- die Lautheit des Einzeltons bei Stufe −3 dB (0,5 s und 2 s gehalten);
- **die Kennlinie** über dem Blasdruck bei 0,6 … 8 · S (17 Punkte) und am Deckel: A- und K-bewerteter Pegel in 1 m,
  Cent, Einschwingen, kleinster Kesseldruck, mittlerer Fluss, Schwerpunkt. Die Lippe und ihre Öffnung am Tonbeginn
  stehen dabei wie im Ton zwischen den gestimmten Stärken, unter pp und über ff die nächste — die Pegel sind
  belastbar, die Cent außerhalb von pp … ff nur ein Hinweis.

Je Lauf und Instrument 96–125 s auf 11 Threads. Der Auswerter rechnet aus der Kennlinie (linear über ln P) jede Regel
des Blasdrucks gegen die Zielgrößen; die Werte bei 1,25 · S und 3,4 · S stimmen mit denen des Stimmers überein.

**Die Fassungen der Lippe** (alle an der Bohrung nach LF1 a / LF2 a):

| Kürzel (Datei) | µ | Q | Ruhespalt | zweite Schwingung |
|---|---|---|---|---|
| **U** (`…_U`) | 16,7 · (f_L/210)^(−0,6) | 9,5 | 0,49 mm · (f_L/210)^(−0,6) | a₂ 1,1 |
| U, Ruhespalt ∝ 1/f (`…_U_spalt-1`) | wie U | 9,5 | 0,49 mm · (f_L/210)^(−1) | a₂ 1,1 |
| U, Breite 24 mm (`…_U_b24`) | wie U | 9,5 | wie U | a₂ 1,1 |
| U, vom Kessel getrieben (`…_U_kessel`) | wie U | 9,5 | wie U | a₂ 1,1, ohne statischen Anteil (§7) |
| Ruhespalt als Hebel (`…_HebelH`, Posaune) | 9,09 fest | 12 | 0,282 m·Hz / f_L | a₂ 1,1 |
| eine Schwingung (`…_eine`) | Posaune 9,09; Trompete 9 | 12; 20 | LR8 a (0,141 m·Hz / f_L); HP5 a | keine (a₂ 0) |

## 4. Die Kennlinie mit LW1 a

| Abschnitt der Kennlinie (dB(K) am Dauerton; kleinste … Median … größte über die Tasten) | Posaune | Trompete | Alphorn |
|---|---|---|---|
| 1,02 · S → 1,25 · S | 0,5 … 7,9 … 17,8 | −1,7 … 12,0 … 29,4 | 0,3 … 9,7 … 19,3 |
| 1,05 · S → 1,10 · S (5 % im Druck) | 0,1 … 2,6 … 5,5 | −0,6 … 2,8 … 4,4 | 0,0 … 2,8 … 3,3 |
| 1,25 · S → 3,4 · S (8,7 dB im Druck) | 6,6 … 9,6 … 13,3 | 4,7 … 7,6 … 13,0 | 5,6 … 9,5 … 10,3 |
| 3,4 · S → 8 · S (7,4 dB im Druck) | 6,4 … 10,9 … 13,1 | 7,1 … 8,7 … 10,2 | 6,7 … 7,5 … 7,8 |
| Tasten mit Ton bei 0,96 · S | 6 von 34 | 4 von 29 | 4 von 20 |

- **Unter der Schwelle steht an den meisten Tasten kein Ton**, auch wenn die Lippe offen beginnt (LR16 a): S ist eine
  Schwelle, kein Rand einer Hysterese. Wo ein Ton steht, liegt er wenige Prozent unter S (bis 0,9 · S).
- **An der Schwelle setzt der Ton je nach Taste hart oder weich ein.** An der Posaune liegt er an den Tasten 48–53
  schon bei 1,02 · S nur 0,3–5 dB(A) unter dem Pegel von 1,25 · S, an 44 / 47 wächst er bis dorthin um 23 dB, in der
  Höhe (66–74) um 8–13 dB. Der Kessel schwingt schon im pp auf das 0,5- bis 3-Fache (Trompete bis 4,7-Fache) des
  Blasdrucks ins Negative.
- **Über 1,5 · S folgt der Pegel dem Blasdruck fast linear** (rund 1 dB je dB). Das ist der Grund, weshalb ein
  Verhältnis von 2,7 im Druck nur 8–10 dB trägt.
- **Einschwingen** (mit offener Lippe am Tonbeginn): bei 1,25 · S höchstens 0,12 s an der Posaune und 0,05 s an der
  Trompete, am Alphorn unter 0,1 s außer an Taste 42 (0,77 s); bei 1,10 · S bis 0,30 s (Posaune 69–74 über 0,2 s);
  bei 1,05 · S bis 0,56 s an der Posaune (acht Tasten über 0,2 s), 0,23 s an der Trompete, 0,61 s am Alphorn.

## 5. Der Blasdruck gegen die Messung

Schwelle S mit U an der im mf gestimmten Lippe; gemessener Druck durch S:

| Ton (Taste) | S Pa | Gilbert piano / S | Fréour 2013 leise / S | bequem / S | laut / S | laut / leise |
|---|---|---|---|---|---|---|
| B♭2 (46) | 633 | 1,49 | 1,24 | 2,09 | 3,25 | 2,63 |
| F3 (53) | 961 | 1,43 | 1,43 | 1,99 | 2,65 | 1,86 |
| B♭3 (58) | 1293 | 1,38 | 1,37 | 1,89 | 2,73 | 2,00 |
| D4 (62) | 1881 | 1,24 | 0,94 | 1,59 | 1,93 | 2,06 |
| F4 (65) | 2029 | 1,42 | 1,16 | 1,72 | 2,08 | 1,79 |
| A♭4 (68) | 2865 | 1,37 | – | – | – | – |
| B♭4 (70) | 3606 | 1,42 | 1,01 | 1,28 | 1,77 | 1,76 |
| D5 (74) | 8277 | – | – | 0,73 | – | – |

| Trompete (Taste) | S Pa | Doc Schwelle / S | Fréour 2010 pp / S | ff / S | ff / pp |
|---|---|---|---|---|---|
| B♭3 (58) | 1059 | 0,99 | 1,21 | 2,51 | 2,08 |
| D5 (74) | 2298 | 1,37 | 1,24 | 2,58 | 2,08 |
| B♭5 (82) | 3531 | – | 1,48 | 2,52 | 1,71 |

- **pp:** leisestes Spiel bei 0,94–1,48 · S (Median 1,24, neun Stellen), Gilberts piano bei 1,24–1,49 · S. **1,25 · S
  liegt in der Mitte des leisesten Spiels**; LW3 a hält (1,25 · S / Gilbert 0,84–1,01), sein Kipppunkt greift nicht.
  1,05 · S läge unter jedem gemessenen leisesten Druck außer an D4 und B♭4 der Posaune.
- **mf:** das Modell bläst im mf 2,06 · S; „bequem“ bei Fréour 1,3–2,1 · S.
- **ff:** lautestes Spiel bei 1,8–3,3 · S an der Posaune (ein Spieler, fallend mit der Tonhöhe: laut / leise 2,6 → 1,8)
  und 2,5 · S an der Trompete (drei Spieler, kein Gang). Fletcher & Tarnopolsky und Velut / Doc geben für die Extreme
  2,4–4,4 mit dem Median 3,4 (LR14 a); ein Gang mit der Tonhöhe steht bei Velut / Doc (4,4 → 3,1) und Fréour 2013, bei
  Fletcher & Tarnopolsky und Fréour 2010 nicht.
- **Die zwei höchsten Tasten der Posaune (73 / 74, zehntes Register):** S 6,4 / 8,3 kPa. Fréour spielt D5 bei bequemer
  Stärke mit 6,03 kPa — unter der Schwelle des Modells; dessen mf liegt dort bei 13 / 17 kPa, ff bei 21,6 / 28,1 kPa.
  Gilberts Werte enden bei B♭4, 2b konnte das nicht sehen. Vorgemerkt für die Lippe (§8).

## 6. Dynamik und Pegel über den Umfang

### 6.1 Regeln des Blasdrucks gegen die Zielgrößen (U, aus der Kennlinie, ff höchstens 25 kPa)

Posaune (f_m = 226 Hz, die geometrische Mitte des Umfangs):

| Regel pp / ff | Dynamik dB(K) | Umfang pp | Umfang ff | ff gegen TU (Spanne der Abweichung) | pp gegen TU | größter Blasdruck | ff-Faktor |
|---|---|---|---|---|---|---|---|
| **1,25 · S / 3,4 · S (LR14 a)** | 6,6 … 9,7 … 13,3 | 30,1 | 32,5 | 31,5 | 14,9 | 25,0 kPa (Deckel an 74) | 3,0 … 3,4 |
| 1,10 / 3,4 | 7,3 … 11,6 … 18,4 | 34,0 | 32,5 | 31,5 | 19,3 | 25,0 | 3,0 … 3,4 |
| 1,05 / 3,4 | 8,1 … 13,8 … 23,8 | 38,4 | 32,5 | 31,5 | 23,8 | 25,0 | 3,0 … 3,4 |
| 1,25 / 4,5 | 8,7 … 13,3 … 15,9 | 30,1 | 31,0 | 30,2 | 14,9 | 25,0 | 3,0 … 4,5 |
| 1,25 / 3,4 · (f / f_m)^−0,3 | 8,4 … 9,6 … 13,4 | 30,1 | 28,9 | 28,2 | 14,9 | 21,1 | 2,6 … 4,5 |
| 1,25 / 3,4 · (f / f_m)^−0,6 | 5,6 … 9,7 … 15,4 | 30,1 | 23,3 | 23,1 | 14,9 | 15,9 | 1,9 … 6,0 |
| gemessen (TU) | 16,8 … 32,5 … 37,4 | 20,0 | 8,4 | – | – | – | – |

Trompete (f_m = 415 Hz):

| Regel pp / ff | Dynamik dB(K) | Umfang pp | Umfang ff | ff gegen TU | pp gegen TU | größter Blasdruck |
|---|---|---|---|---|---|---|
| **1,25 / 3,4** | 4,7 … 7,6 … 13,0 | 14,5 | 15,3 | 9,7 | 12,9 | 12,0 kPa |
| 1,10 / 3,4 | 4,8 … 11,0 … 15,8 | 10,8 | 15,3 | 9,7 | 16,9 | 12,0 |
| 1,05 / 3,4 | 5,9 … 12,9 … 19,2 | 9,1 | 15,3 | 9,7 | 19,8 | 12,0 |
| 1,25 / 4,5 | 7,2 … 10,3 … 16,4 | 14,5 | 15,4 | 10,8 | 12,9 | 15,9 |
| 1,25 / 3,4 · (f / f_m)^−0,3 | 4,4 … 7,4 … 15,9 | 14,5 | 11,5 | 12,2 | 12,9 | 9,4 |
| gemessen (TU) | 14,6 … 23,4 … 28,9 | 22,2 | 10,1 | – | – | – |

Alphorn (f_m = 300 Hz; ohne die Tasten 81–83, deren pp über dem Deckel liegt): 1,25 / 3,4 gibt 4,0 … 9,5 … 10,3 dB(K),
Umfang pp 20,1, ff 21,4; 1,05 / 3,4 gibt 6,1 … 14,9 … 16,9 und verliert Taste 42; ff fallend mit −0,3 gibt Umfang ff
16,5.

### 6.2 Dynamik

- Mit 1,25 / 3,4 fehlen zur Messung im Median 22,6 dB (Posaune) und 15,3 dB (Trompete). Diesen Rest trägt seit BD3 a
  der Pegel am Ausgang: die Stufe stimmt an jeder Taste, der Klang des pp ist der bei 1,25 · S.
- **pp näher an der Schwelle** holt im Median 2–5 dB (1,10: +1,9 / +3,4; 1,05: +4,1 / +5,3), an einzelnen Tasten bis
  10 dB. Dagegen steht: (1) bei 1,05 · S liegt der Blasdruck im pp bei 0,70–0,85 von Gilberts piano und unter dem
  leisesten Druck bei Fréour (§5); (2) dort ist die Kennlinie am steilsten — 5 % Druck sind im Median 2,6–2,8 dB, an
  einzelnen Tasten 4–5 dB; (3) die Schwankung des Blasdrucks im pp nach AT1-1 a hat 5–7 % Standardabweichung, bei
  1,05 · S läge der Druck damit in rund einem Fünftel der Zeit unter der Schwelle (bei 1,10 · S in 3–10 %, bei 1,25 · S
  unter 0,3 %); (4) der Ton braucht dort an der Posaune bis 0,56 s zum Einschwingen (§4) — ein Einzelton von 0,5 s
  steht dann nicht; (5) der Stimmer müsste das pp neu legen (in der Kennlinie liegen an der Posaune zwei, an der
  Trompete eine Taste über ±10 Cent).
- **ff höher** (4,5 · S) holt 3–4 dB, liegt aber über jedem gemessenen Verhältnis laut / leise außer zwei Werten der
  Extreme und drückt den Kessel der Trompete im ff auf bis zu −19 kPa.
- **Die Messung holt ihre Dynamik aus einem Druckverhältnis von 1,8–2,6.** Das Modell müsste dafür 2–3,5 dB je dB
  Blasdruck liefern; es liefert rund 1. Das ist keine Frage des Blasdrucks, sondern der Lippe (§6.4).

### 6.3 Pegel über den Umfang

Einzelton bei Stufe −3 dB (Kette LP3 a am Kern; 0,5 s und 2 s gehalten geben dasselbe):

| Fassung | Posaune alle / jede dritte | Trompete | Alphorn |
|---|---|---|---|
| U | **33,1 / 28,5 LU** | 15,2 / 12,1 | 22,4 / 21,0 |
| U, Ruhespalt ∝ 1/f | 29,5 / 24,1 | 9,6 / 7,5 | 16,7 / 14,2 |
| U, Breite 24 mm | 29,1 / 26,0 | – | – |
| U, vom Kessel getrieben | 32,7 / 28,7 | 13,9 / 12,6 | 27,1 / 23,5 |
| Ruhespalt als Hebel | 28,2 / 25,9 | – | – |
| eine Schwingung | **16,4 / 16,3** | (nicht gestimmt, s. u.) | – |

Je Taste gegen die TU-Messung (Posaune, ff bei 3,4 · S; Modell und Messung je um ihren Median verschoben):

| Tasten | U: ff Modell − Messung | eine Schwingung |
|---|---|---|
| 41–50 (F2–D3) | −13,1 … −7,5 dB | −3,9 … +1,4 |
| 51–65 (E♭3–F4) | −7,1 … +2,0 | −2,8 … +1,6 |
| 66–70 (F♯4–B♭4) | +5,3 … +11,7 | +2,3 … +8,4 |
| 71–74 (B4–D5) | +14,2 … +18,5 | +10,0 … +12,6 |

- Mit U ist die tiefe Lage im ff 8–13 dB zu leise und die hohe 5–18 dB zu laut. An der Trompete liegt U auf
  −3,8 … +5,9 dB an der Messung (Spanne 9,7).
- **Was der Blasdruck dagegen kann:** ein ff-Faktor, der mit (f / f_m)^−0,3 fällt (die Neigung von laut / leise bei
  Fréour 2013), bringt die Posaune von 32,5 auf 28,9 dB(K) und verschlechtert die Trompete gegen die Messung (9,7 →
  12,2). Mit −0,6 käme die Posaune auf 23,3, mit Faktoren von 6,0 unten bis 1,9 oben — unten weit über jeder Messung,
  und die Trompete läuft auf 14,2 auseinander. Ein ff, das an der Posaune dem gemessenen Verlauf genau folgt, bräuchte
  an den Tasten 51–72 5,1–7,2 kPa an jeder Taste (7,2 · S bis 1,5 · S) und erreichte ihn unten auch mit 8 · S nicht
  (Rest 8,5 dB). **Mit Blasdrücken in der Größe der Messungen ist die Grenze von 22 LU an der Posaune nicht zu
  erreichen.**
- **Der Kipppunkt von LW1 a** („der Exponent des Ruhespalts auf −1, wenn 2c den Pegel über den Umfang der Posaune mit
  dem Blasdruck nicht unter die Grenze bringt“) greift dem Wortlaut nach. Gerechnet verfehlt er sein Ziel: 29,5 / 24,1
  LU, und die Schwellen laufen auseinander (Posaune S / Messung 0,59–0,86 statt 0,67–0,81, Trompete 0,42–1,01 statt
  0,67–1,01); der Fluss ändert sich nicht.

### 6.4 Der Luftfluss und der Vergleich mit einer Schwingung

Fluss des Kerns durch den gemessenen (Fréour), bei 3,4 · S gegen „laut“ und bei 1,25 · S gegen „leise“:

| Fassung | Posaune ff: B♭2 / F3 / B♭3 / D4 / F4 / B♭4 | Posaune pp | Trompete ff: B♭3 / D5 / B♭5 | Trompete pp |
|---|---|---|---|---|
| U | **0,19 / 0,25 / 0,40 / 0,49 / 0,68 / 1,15** | 0,72 / 0,58 / 0,89 / 0,96 / 1,24 / 2,08 | 0,17 / 0,34 / 0,89 | 0,39 / 1,27 / 5,36 |
| U, Ruhespalt ∝ 1/f | 0,25 / 0,27 / 0,39 / 0,39 / 0,55 / 0,87 | 0,97 / 0,65 / 0,88 / 0,85 / 1,01 / 1,49 | 0,17 / 0,22 / 0,46 | 0,38 / 0,79 / 2,39 |
| U, Breite 24 mm | 0,18 / 0,29 / 0,46 / 0,50 / 0,74 / 1,18 | 0,83 / 0,72 / 1,15 / 1,39 / 1,74 / 2,96 | – | – |
| U, vom Kessel getrieben | 0,21 / 0,29 / 0,45 / 0,52 / 0,77 / 1,42 | 0,78 / 0,64 / 0,97 / 1,08 / 1,41 / 2,43 | 0,22 / 0,39 / 1,05 | 0,43 / 1,41 / 6,11 |
| Ruhespalt als Hebel | 0,23 / 0,36 / 0,64 / 0,76 / 1,11 / 1,95 | 1,01 / 0,94 / 1,63 / 1,92 / 2,48 / 3,92 | – | – |
| eine Schwingung | **1,19 / 1,21 / 1,41 / 1,39 / 1,72 / 2,20** | 3,64 / 2,17 / 2,58 / 2,12 / 2,51 / 3,31 | – | – |

Dieselbe Posaune mit beiden Lippen, alle Zielgrößen nebeneinander (Blasdruck 1,25 · S / 3,4 · S):

| Zielgröße | eine Schwingung (heutige Lippe) | zwei Schwingungen (U, LW1 a) | Messung |
|---|---|---|---|
| Tasten auf ±10 Cent pp / mf / ff | 35 / 35 / 35 | 34 / 34 / 34 | – |
| Reichweite von *lip* an B♭3 (S286 / S288) | −74 / +74 Cent | −132 … −144 / +67 … +74 | −132 / rund +50 |
| S / Gilbert; 1,25 · S / Gilbert | 0,85–1,01; 1,06–1,27 | 0,67–0,81; 0,84–1,01 | – |
| Lautheit über den Umfang, alle / jede dritte | 16,4 / 16,3 LU | 33,1 / 28,5 LU | Grenze 22 LU |
| ff über den Umfang; Abweichung vom Verlauf der TU | 15,5; 16,6 dB(K) | 32,5; 31,5 dB(K) | 8,4 dB |
| Dynamik pp → ff am Dauerton | 7,7 … 14,7 … 18,7 dB(K) | 6,6 … 9,7 … 13,3 | 16,8 … 32,5 … 37,4 |
| Fluss im ff / Messung (B♭2 … B♭4) | 1,19 … 2,20 | 0,19 … 1,15 | 1 |
| Fluss im pp / Messung | 2,1 … 3,6 | 0,58 … 2,08 | 1 |
| Schwerpunkt im ff (kleinster … Median … größter) | 1,05 … 2,40 … 3,04 kHz | 0,64 … 0,95 … 3,00 kHz | – |

- **Mit zwei Schwingungen fließt in der tiefen Lage im ff ein Fünftel bis die Hälfte der gemessenen Luft**, und der
  Fluss wächst von pp nach ff nur auf das 1,7-Fache (gemessen auf das Vier- bis Siebenfache). Der Ton bleibt dunkel,
  der Pegel wächst mit dem Druck kaum schneller als dieser. Mit einer Schwingung liegt der Fluss im ff in der Größe
  der Messung (im pp darüber), der Schwerpunkt wandert von pp nach ff auf das Dreieinhalbfache, die Dynamik ist 5 dB
  größer und der Verlauf über den Umfang bis F4 der gemessene.
- An der Trompete ist derselbe Vergleich nicht möglich: an der Bohrung nach LF2 a stimmt die Lippe mit einer
  Schwingung nur 11 / 12 / 15 von 29 Tasten (das war der Befund von 2a). Der Fluss mit U zeigt dort dasselbe Bild
  wie an der Posaune (unten ein Sechstel, oben richtig).
- **S288 hat dieselbe Verschlechterung in dB(A) gesehen** (Pegel im mf über den Umfang der Posaune 25,9 → 35,4, Dynamik
  16,6 → 11,2) und nach 2c gegeben; dort fehlten der Vergleich mit der Messung je Taste und der Fluss.

## 7. Suche nach der Ursache: was geprüft und was widerlegt ist

1. **Ruhespalt ∝ 1/f** (größere Öffnung in der Tiefe; Kipppunkt von LW1 a): Fluss im ff unverändert (0,25 … 0,87),
   Umfang 29,5 / 24,1 LU. Nicht die Ursache.
2. **Ruhespalt verdoppelt bei leichter Lippe** (µ 9,09, Q 12, 0,282 m·Hz / f_L; Fassung c aus 2b): Fluss im ff unten
   0,23 der Messung, Umfang 28,2 / 25,9 LU, dazu 30 / 32 / 32 Tasten. Auch mit 2,4 mm Ruhespalt an B♭2 fließt kaum mehr.
3. **Breite der Lippe 24 mm** statt 12 mm: Fluss 0,18 … 1,18, Umfang 29,1 / 26,0 LU; die Schwelle sinkt auf 0,47–0,64
   der Messung.
4. **Die zweite Schwingung schließt die Lippe statisch.** In der gebauten Form (S286 Stufe 1) treibt der Druck über
   der Lippe die zweite Schwingung; der Blasdruck schließt sie damit statisch um a₂ · P / (µ ω₂²), das sind mit a₂ 1,1
   und f₂/f₁ 1,18 rund 79 % dessen, was die erste Schwingung öffnet (die Analyse rechnet das in `rest` mit). S286 §5.3
   hatte die andere Art — vom Druck im Kessel getrieben, derselbe Wechselanteil, kein statischer — nur an der Tonhöhe
   verglichen (1–4 Cent gleich). **Als Probe im Kern und in der Analyse gebaut** (`lippeQuerVomKessel`, abgeschaltet
   Bit für Bit: 10 / 10 Fälle der Abdrücke und der Analyse), gemessen, wieder entfernt: Posaune 34 / 34 / 34 Tasten,
   S / Messung 0,71–0,78, Fluss im ff 0,21 … 1,42, Umfang 32,7 / 28,7 LU, Dynamik 10,1 dB(K). **Widerlegt** — der
   statische Anteil ist es nicht.
5. **Was bleibt:** der Unterschied liegt im Wechselanteil der Lippe mit zwei Schwingungen. Sie spielt an der Spitze
   der Impedanz statt darüber; dort gehört zu einem gegebenen Druck im Kessel wenig Fluss, die Lippe gibt wenig Luft
   durch, und der Ton hat im ff wenig Obertöne. Das ist eine Beschreibung, keine Herleitung: welche Größe (a₂ je
   Lage, f₂/f₁, Q₂, die Form der Öffnung über der Auslenkung, ein Anschlag der Lippen) Fluss und Helligkeit zurückholt,
   ohne die Reichweite von *lip* zu verlieren, ist nicht gerechnet.

## 8. Deckel und Umfang nach oben

Mit U und LR14 a (aus der Kennlinie; „Dynamik bis zum Deckel“ = Dauerton am Deckel gegen 1,25 · S):

| Instrument, Taste | Ton Hz | S kPa | S je Hz | pp 1,25 · S | mf 2,06 · S | ff 3,4 · S | Deckel / S | Dynamik bis zum Deckel |
|---|---|---|---|---|---|---|---|---|
| Posaune 72 | 523 | 4,8 | 9,2 Pa/Hz | 6,0 kPa | 9,9 | 16,4 | 5,2 | 13,3 dB (unberührt) |
| Posaune 73 | 554 | 6,4 | 11,5 | 8,0 | 13,1 | 21,6 | 3,9 | 11,8 (unberührt) |
| Posaune 74 | 587 | 8,3 | 14,1 | 10,3 | 17,1 | 28,1 | 3,0 | 10,1 (ohne Deckel 10,8) |
| Alphorn 16. Naturton (78) | 740 | 5,4 | 7,2 | 6,7 | 11,0 | 18,2 | 4,7 | 10,2 (unberührt) |
| Alphorn 17 (79) | 786 | 8,2 | 10,4 | 10,2 | 16,8 | 27,8 | 3,1 | 10,0 (ohne Deckel 11,2) |
| Alphorn 18 (80) | 832 | 14,4 | 17,3 | 18,0 | 29,7 | 49,0 | 1,7 | 4,0 |
| Alphorn 19 (81) | 879 | 25,4 | 28,9 | 31,8 | 52,4 | 86,4 | 0,98 | – (pp über dem Deckel) |
| Alphorn 20 / 21 (82 / 83) | 925 / 971 | 34,8 / 48,5 | 37,7 / 49,9 | 43,6 / 60,6 | – | – | 0,72 / 0,52 | – |

- Die Trompete bleibt unberührt (ff höchstens 12,0 kPa an B♭5).
- Am Deckel steht der Ton an den Tasten 74, 79, 80 in der Kennlinie auf 0 Cent; gestimmt wird er dort vom Stimmer
  (heute stimmt er ff am Ende der Kennlinie, wenn es unter 3,4 · S liegt; sein fester Höchstwert ist 32 kPa).
- Gemessen am Menschen: Schwelle 4–11 Pa/Hz (Fletcher, Doc, Gilbert), höchster Blasdruck 25 / 15 / 7 kPa bei drei
  Trompetern. Der 18. Naturton braucht schon im pp 18 kPa — mehr als zwei der drei Trompeter überhaupt erreichen.
- Lautheit über den Umfang am Alphorn (Stufe −3 dB, alle Tasten): mit den Naturtönen bis 18 und dem Deckel rund 21 LU
  (ohne Taste 42, die nach LF2 a erst mit der neuen Länge trägt, rund 19 LU); bis 16: 18,3 LU.
- Die Zahlen hängen an der Lippe: mit Güte 12 liegt S an den Naturtönen 18–21 bei 9,3 / 15,0 / 21,6 / 29,5 kPa (2b).
  Die Regel lässt sich jetzt entscheiden, der Umfang wird mit der endgültigen Lippe neu abgelesen.

## 9. Vorlage (S290)

### BF1 — Faktoren des Blasdrucks für pp und ff

**Ort:** Konzept §6, LR14 a (S252) und LR16-1 a (S271); Kern `BrassPerformance::ppFactor`, `ffFactor`; Tafelwerte
`pressurePp`, `pressureFf`.

**Heutiger Wortlaut (LR14 a):** „Der Blasdruck einer Taste ist die Schwelle S des Modells am gestimmten Ton mal einem
Faktor — 1,25 im Pianissimo bis 3,4 im Fortissimo, geometrisch über die Expression.“

**Problem:** Mit der Lippe mit zwei Schwingungen trägt dieser Bereich am Dauerton im Median 9,7 / 7,6 / 9,5 dB(K)
Dynamik (Posaune / Trompete / Alphorn; mit einer Schwingung an der Posaune 14,7; gemessen 32,5 / 23,4). Den Rest bis
zur Stufe trägt der Pegel (BD3 a).

- **a (Empfehlung): 1,25 und 3,4 bleiben.** „Der Blasdruck einer Taste bleibt S · 1,25 im Pianissimo bis S · 3,4 im
  Fortissimo (LR14 a unverändert), jetzt mit der Schwelle der Lippe nach LW1 a. Belegt an drei weiteren Messungen:
  leisestes Spiel bei 0,94–1,48 · S (Fréour 2013, Fréour u. a. 2010), piano bei Gilbert 1,24–1,49 · S, lautestes Spiel
  1,8–3,3 · S und 2,5 · S; 3,4 ist der Median der Extreme. Die fehlende Dynamik ist eine bekannte Abweichung der Lippe
  (BF3), nicht des Blasdrucks.“
- **b: pp bei 1,10 · S.** Dynamik im Median 11,6 / 11,0 / 12,0 dB(K) (+1,9 / +3,4 / +2,5); Blasdruck im pp bei
  0,74–0,89 von Gilbert; die Schwankung des Blasdrucks (5–7 %) trägt den Ton in 3–10 % der Zeit unter die Schwelle;
  Einschwingen an der Posaune bis 0,30 s; am Alphorn fällt Taste 42.
- **c: pp bei 1,05 · S.** Dynamik 13,8 / 12,9 / 14,9 dB(K); Blasdruck im pp bei 0,70–0,85 von Gilbert und unter dem
  leisesten gemessenen Druck an sieben von neun Stellen; in rund einem Fünftel der Zeit unter der Schwelle; 5 % Druck
  sind dort bis 5,5 dB; Einschwingen an der Posaune bis 0,56 s.
- **d: ff fällt mit der Tonhöhe, 3,4 · (f / f_m)^−0,3.** Umfang im ff an der Posaune 28,9 statt 32,5 dB(K), am
  Alphorn 16,5 statt 21,4; die Trompete liegt schlechter an der Messung (12,2 statt 9,7 dB); Dynamik im Median gleich;
  belegt nur an einem Posaunisten und bei Velut / Doc, bei Fletcher & Tarnopolsky und drei Trompetern nicht.

*Warum die Empfehlung:* Den Ausschlag gibt, dass der Blasdruck die einzige Größe dieser Frage ist, die am Spieler
gemessen wurde, und dass 1,25 und 3,4 diese Messungen treffen — der Blasdruck soll der gemessene bleiben, auch wenn
der Pegel des Modells daraus zu wenig macht. Für b und c spricht die Dynamik (bis +5 dB im Median); das wiegt hier
weniger, weil der Gewinn gegen 23 dB Abstand zur Messung klein ist, das Pianissimo dafür unter die gemessenen
Blasdrücke rückt, mit der gemessenen Schwankung des Atems (AT1-1 a) abreißt und in der Höhe der Posaune erst nach
0,3–0,6 s steht. Für d spricht der gemessene Gang bei
Fréour 2013 und der ebenere Umfang; dagegen, dass er an der Trompete nicht gemessen ist und sie von ihrer Messung
entfernt. Die Empfehlung kippt zu b, wenn die Lippe nach BF3 an der Schwelle weich einsetzt und die Schwankung im pp
kleiner angesetzt wird; zu d, wenn ein zweiter Posaunist oder eine Messung am Alphorn den Gang bestätigt.

### BF2 — Deckel des Blasdrucks und Umfang nach oben

**Ort:** Konzept §6, LW2 a (S289), LR14 a („der feste Deckel 14 kPa entfällt“), LR19 a (Alphorn Naturtöne 2–21),
LR17 a (Posaune bis Taste 74); Stimmer `BrassTuning.cpp` (`kMaxPa` 32 kPa für das Ende der Kennlinie).

**Heutiger Wortlaut (LW2 a):** „Grenze: ein Naturton wird ausgeliefert, wenn sein Blasdruck unter dem höchsten
gemessenen von 25 kPa bleibt (Fletcher & Tarnopolsky 1999 S. 875, stärkster von drei Trompetern); bis dahin gilt
LR19 a.“

**Problem:** Offen ist, welcher Blasdruck zählt. Mit LW1 a liegt am Alphorn ff ab dem 17. Naturton, mf ab dem 18. und pp
ab dem 19. über 25 kPa; an der Posaune liegt ff an Taste 74 bei 28,1 kPa.

- **a (Empfehlung): Deckel für alle drei, ausgeliefert wird, was im Pianissimo darunter spielt.** „Der Blasdruck
  endet an Posaune, Trompete und Alphorn bei 25 kPa: das Ende der Kennlinie (`blowingEnd`) liegt höchstens dort, das
  Fortissimo wird dort gestimmt. Eine Taste wird ausgeliefert, wenn ihr Pianissimo (1,25 · S) unter 25 kPa liegt. Mit
  LW1 a: Alphorn Naturtöne 2–18 (die Tasten 81–83 entfallen, ändert LR19 a), am 17. und 18. endet das Fortissimo am
  Deckel (Dynamik 10,0 / 4,0 dB); Posaune 74 mit 25 statt 28,1 kPa (−0,7 dB); Trompete unberührt. Der Umfang wird mit
  der endgültigen Lippe (BF3) neu abgelesen.“
- **b: wie a, aber ausgeliefert nur, was auch im Mezzoforte (2,06 · S) unter dem Deckel liegt.** Alphorn Naturtöne
  2–17; der 18. (mf 29,7 kPa) entfällt.
- **c: ausgeliefert nur, was im Fortissimo (3,4 · S) unter 25 kPa liegt, ohne Deckel.** Alphorn Naturtöne 2–16;
  an der Posaune entfiele Taste 74 (ändert LR17 a).
- **d: Grenze an der Schwelle je Hertz, höchstens 11 Pa/Hz** (gemessen am Menschen 4–11). Alphorn 2–17; an der
  Posaune entfielen 73 und 74 (11,5 / 14,1 Pa/Hz).

*Warum die Empfehlung:* Den Ausschlag gibt, dass a die Regel von LW2 a ohne zweite, erfundene Grenze anwendet: ein Ton
ist spielbar, wenn es unter dem höchsten gemessenen Blasdruck einen Ton gibt, und er wird nie lauter geblasen als
gemessen. Dass die Dynamik nach oben schrumpft, ist gemessen (TU: 17–22 dB an den höchsten Tönen der Posaune gegen
31–37 darunter). Für b spricht, dass der 18. Naturton schon im pp 18 kPa braucht, mehr als zwei von drei gemessenen
Spielern erreichen, und nur 4 dB Dynamik behält; das wiegt weniger, weil b eine eigene Grenze („mf muss gehen“) ohne
Quelle setzt und die Zahl ohnehin an der Lippe hängt. c nimmt der Posaune einen Ton, den sie mit 10 kPa im pp spielt;
d nimmt ihr zwei und überträgt eine Schwelle, die an tieferen Tönen gemessen ist. Die Empfehlung kippt zu b, wenn der
18. Naturton im Hörtest nicht brauchbar ist oder eine Messung am Alphorn kommt; zu d, wenn die Schwellen des Modells
in der Höhe an einer Messung über B♭4 hinaus geeicht sind.

### BF3 — Lautheit über den Umfang, Dynamik und Fluss: die Lippe mit zwei Schwingungen verfehlt drei gemessene Größen

**Ort:** Konzept §6, LB1-1 a / LB1-2 a (S286), LW1 a mit seinem Kipppunkt (S289), LR21 a (Wächter LP3 a, 22 LU);
Teilplan 34m-10g-2d, 34m-10g-3.

**Heutiger Wortlaut (LW1 a, Kipppunkt):** „Kippt: der Exponent des Ruhespalts auf −1, wenn 2c den Pegel über den
Umfang der Posaune mit dem Blasdruck nicht unter die Grenze von LP3 a bringt (−6,6 dB(A) an der Posaune)“. (LB1-2 a:)
„Teilschritte 34m-10g-2a bis -2d, jeder mit eigener Vorlage, dann 34m-10g-3“.

**Problem:** Mit LW1 a liegt die Posaune bei 33,1 LU über alle Tasten (28,5 über jede dritte; Grenze 22), ihr ff
weicht vom gemessenen Verlauf um −13 … +18 dB ab, die Dynamik ist 9,7 dB(K) (gemessen 32,5), der Luftfluss im ff in
der Tiefe ein Fünftel des gemessenen. Dieselbe Posaune mit einer Schwingung: 16,4 LU, bis F4 auf ±4 dB am gemessenen
Verlauf, 14,7 dB(K), Fluss das 1,2- bis 2,2-Fache. Der Blasdruck behebt es nicht (§6.3), der Kipppunkt von LW1 a auch
nicht (29,5 / 24,1 LU, Schwellen schlechter), ebenso wenig Ruhespalt, Breite und der statische Anteil der zweiten
Schwingung (§7). Die Ursache ist eingegrenzt, nicht gefunden.

- **a (Empfehlung): eigener Teilschritt 34m-10g-2e vor 2d — Fluss und Helligkeit der Lippe mit zwei Schwingungen
  herleiten.** „Neuer Teilschritt 34m-10g-2e nach 2c: Herleitung, warum die Lippe mit zwei Schwingungen wenig Luft
  durchlässt und im ff dunkel bleibt, und mit welcher Größe sie Fluss, Verlauf über den Umfang und Dynamik der Lippe
  mit einer Schwingung zurückbekommt, ohne die Reichweite von *lip* und die Stimmung an der gemessenen Bohrung zu
  verlieren. Zielgrößen: Fluss je Ton von leise nach laut (Fréour 2013 / 2010), Verlauf im pp und ff und Dynamik je
  Taste (TU), dazu die von 2b (Schwellen, ±10 Cent, Reichweite). Zu rechnen: a₂ je Lage, f₂/f₁ und Q₂, die Fläche
  der Öffnung über der Auslenkung, ein Anschlag der Lippen. 2d und 34m-10g-3 warten; BF1 und BF2 werden danach am
  Messfall nachgeprüft. Fable-Kandidat (Fehlschlag ohne Ursache), nur mit Freigabe für diesen Fall. Der Kipppunkt von
  LW1 a (Ruhespalt ∝ 1/f) wird nicht gezogen.“
- **b: mit LW1 a weiter (2d, 34m-10g-3), die Abweichungen benannt.** Posaune im Wächter LP3 a als bekannte Abweichung
  mit Wert (rund 28,5 LU an jeder dritten Taste, am gebauten Instrument zu bestätigen), Fluss und Dynamik ebenso; ein
  Teilschritt „Fluss“ nach 34m-10h, vor 34m-11 — dann mit Rechenfassung 5 und allen Instrumenten, Bezügen, ganzen
  Stücken ein zweites Mal.
- **c: eine Pegelkurve je Taste am Ausgang nach dem gemessenen Verlauf (TU, ff)** für Posaune und Trompete, das
  Alphorn nach der Posaune oder ohne. Die Lautheit über den Umfang wird die gemessene (Posaune 8,4 dB im ff); Fluss,
  Helligkeit und Dynamik bleiben, wie sie sind, und die Kurve muss weg, sobald die Ursache behoben ist.
- **d: der Kipppunkt von LW1 a, Ruhespalt ∝ 1/f.** Posaune 29,5 / 24,1 LU (weiter über 22), Trompete 9,6 / 7,5,
  Alphorn 16,7 / 14,2; Schwellen: Posaune S / Messung 0,59–0,86, Trompete 0,42–1,01; Alphorn 16 / 18 / 19 Tasten; Fluss
  unverändert.
- **e: zurück zur Lippe mit einer Schwingung** (LB1-1 b: saubere Wände für *lip*). Posaune 16,4 LU, Fluss und
  Dynamik wie oben; aber die Reichweite von *lip* bleibt −74 / +74 Cent, und an der gemessenen Bohrung der Trompete
  (LF2 a) stimmt diese Lippe 11 / 12 / 15 von 29 Tasten — LF1 a und LF2 a müssten zurück.

*Warum die Empfehlung:* Den Ausschlag gibt, dass drei gemessene Größen in dieselbe Richtung zeigen und alle drei mit
einer Schwingung stimmten: Die Lippe mit zwei Schwingungen ist an der Tonhöhe richtig (Reichweite, gemessene Bohrung)
und an der Luft falsch. 34m-10g-3 schreibt ohnehin alle Instrumente, Bezüge und ganzen Stücke neu (Rechenfassung 4) —
das ist der Zeitpunkt, an dem die Lippe stimmen sollte; b baut auf einer Lippe, von der bekannt ist, dass sie neu
gefasst werden muss, und macht den ganzen Bau zweimal. Für b spricht, dass 34m-10g damit zum Abschluss käme und der
Umfang der Herleitung offen ist; das wiegt weniger, weil die Posaune dann 12 LU schlechter ausgeliefert würde als
heute und das in jedem ganzen Stück zu hören ist. Für c spricht, dass es eine Messung einsetzt; es richtet aber nur
eine von drei Größen und verdeckt die Ursache. d ist gerechnet und verfehlt. e gibt auf, wofür 34m-10g begonnen wurde,
und widerspricht der gemessenen Bohrung. Die Empfehlung kippt zu b mit c als Zwischenstand, wenn 2e nach einer
Sitzung keine Größe findet, die Fluss und Verlauf zurückholt — dann ist die Lippe mit zwei Freiheitsgraden in dieser
Form am Ende, und die Frage ist eine nach einem anderen Lippenmodell (Adachi & Sato, LB1-1 c), die ihren eigenen Plan
braucht.

**Programmläufe in 2e (gemessen in S290):** Messfall 2c je Instrument und Fassung 96–125 s (mit mehr stehenden Tönen
bis 227 s); Bau der Unit-Tests unter Release-clang nach einer Änderung am Kern rund 5 min, nach einer am Test rund
3 min; Analyse an der Schwelle (Messfall 2b) 64 Sätze in rund 1 min. Länger wird es, wenn eine Fassung alle drei
Instrumente und mehrere Werte braucht: ein Raster von 10 Fassungen mal 3 Instrumenten sind rund 60–100 min in Stücken.

## 10. Was offen bleibt

- Die Ursache des kleinen Flusses (§7 Punkt 5).
- Die Schwelle der Posaune im zehnten Register (Tasten 73 / 74) liegt über dem gemessenen Druck bei bequemer Stärke
  (§5); für die Lippe in 2e oder den Stimmer in 2d.
- Für das Alphorn ist weder Blasdruck noch Fluss noch Pegel gemessen; die Aufnahmen des Naturhorns der TU-Datenbank
  (Recherche S274) sind nicht ausgewertet.
- Der Wächter LP3 a misst über die App bei 44,1 kHz; die Zahlen hier sind am Kern bei 48 kHz gemessen und am gebauten
  Instrument zu bestätigen (LR21 a).
- Nicht gerechnet: a₂ je Lage, f₂/f₁, Q₂; Fläche der Öffnung über der Auslenkung; Anschlag der Lippen.

## 11. Entscheide (S290)

Patrik, 2026-12-18, „Alle nach Empfehlung“:

- **BF1 a:** Der Blasdruck bleibt S · 1,25 im Pianissimo bis S · 3,4 im Fortissimo (LR14 a unverändert), mit der
  Schwelle der Lippe mit zwei Schwingungen. Die fehlende Dynamik ist eine bekannte Abweichung der Lippe.
- **BF2 a** (ändert LR19 a, präzisiert LW2 a): Der Blasdruck endet an Posaune, Trompete und Alphorn bei 25 kPa (das
  Ende der Kennlinie liegt höchstens dort, das Fortissimo wird dort gestimmt). Ausgeliefert wird eine Taste, deren
  Pianissimo (1,25 · S) unter 25 kPa liegt — mit LW1 a am Alphorn die Naturtöne 2–18. Der Umfang wird mit der
  endgültigen Lippe neu abgelesen; gebaut wird in 34m-10g-2d (Stimmer) und 34m-10g-3.
- **BF3 a** (ergänzt LB1-2 a): neuer Teilschritt **34m-10g-2e** vor 2d — Herleitung von Fluss und Helligkeit der
  Lippe mit zwei Schwingungen gegen Fluss (Fréour), Verlauf über den Umfang und Dynamik (TU) und die Zielgrößen von
  2b. 2d und 34m-10g-3 warten; BF1 und BF2 werden danach am Messfall nachgeprüft. Der Kipppunkt von LW1 a
  (Ruhespalt ∝ 1/f) wird nicht gezogen. Fable-Kandidat, nur mit Freigabe für diesen Fall.
