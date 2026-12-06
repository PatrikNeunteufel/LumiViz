# Befund: die IC-Vorlage der Klasse 7 am gerechneten Ton (vor dem Teilplan 34m)

> **Sitzung:** S245 (2026-12-06), Opus 5.5; der Teilplan 34m folgt in einer eigenen Sitzung mit Fable (M1 a).  
> **Zweck:** vor dem Teilplan messen, was die Vorlage unter `harvest/instruments-calculation/rechnung/klassen/07_lippe_rohr/`
> am Ton tut, und die Ursache des NaN am Alphorn eingrenzen (Memory `vorlage-am-ton-messen-vor-teilplan`).  
> **Programme:** [proben/2026-12-06_S245_ic_vorlage_messung.cpp](proben/2026-12-06_S245_ic_vorlage_messung.cpp) und
> [proben/2026-12-06_S245_alphorn_nan.cpp](proben/2026-12-06_S245_alphorn_nan.cpp), gebaut mit
> [proben/2026-12-06_S245_bau.bat](proben/2026-12-06_S245_bau.bat) (clang, Schalter wie IC).  
> **Rohausgaben:** [proben/2026-12-06_S245_ic_vorlage_messung.txt](proben/2026-12-06_S245_ic_vorlage_messung.txt),
> [proben/2026-12-06_S245_alphorn_nan.txt](proben/2026-12-06_S245_alphorn_nan.txt).  
> **Nichts im Repo geändert** außer diesem Ordner. Läufe mit Affinität auf CCD2, ohne Taktprobe.

## Beleg des Baus

Alle drei IC-Abdrücke gleich `werte/abdruck_msvc.txt`: `blech_Alphorn_m57_mf`, `blech_Posaune_m58_mf`,
`blech_Trompete_m70_mf`. Der Bau rechnet wie IC.

## Was gemessen wurde

- Je spielbarem Instrument (Posaune, Alphorn, Trompete) **jede Taste** bei Expression 0 / 0,5 / 1, 1 s gehalten, 1,2 s
  gerechnet.
- Je Ton:
  - endlich, und wenn nicht, ab wann;
  - die Tonhöhe zweifach: die Messung des Kerns (YIN über die zweite Hälfte des gehaltenen Teils) und unabhängig YIN über
    0,3–0,9 s;
  - die Lautheit nach BS.1770 über 0–1 s;
  - die Spitze;
  - die Schwankung des Kesseldrucks, bezogen auf den Blasdruck. Unter 0,3 zählt der Ton als stumm, das ist die Schwelle des
    Kerns selbst (`stimme`).
- Dazu die Spitzen der Eingangsimpedanz des Alphorns, die Spielweisen und die Rechenzeit.
- Tuba, Horn und Didgeridoo sind in der Vorlage nicht spielbar (T8 a) und klingen still. Sie sind nicht gemessen.

## Ergebnis je Instrument

| Instrument | Umfang | stumm (Kessel < 0,3) | nicht endlich | Lautheit über den Umfang bei 0,5 | Dynamik 0 → 1 je Taste | Tonhöhe > 10 Cent daneben (Kern) |
|---|---|---|---|---|---|---|
| Posaune | E2–F5 (40–77) | 7 von 114 | 0 | **45,5 LU** über die klingenden Tasten 40–75 (−50,8 … −5,3 LUFS) | 15–22 LU bis G♯4, ab D5 0 LU | 10 von 114 |
| Alphorn | F♯2–C♯5 (42–73) | **76 von 96** | **15 von 96** | — es klingen nur 72 und 73 | — | 78 von 96 |
| Trompete | F♯3–A♯5 (54–82) | 8 von 87 | 0 | **29,2 LU** über die klingenden Tasten (−46,7 … −17,5 LUFS) | bis 42,5 LU, oben 0 LU | 6 von 87 |

### Posaune

- **Lautheit:** Der Ton wird von unten nach oben rund 45 LU lauter, `LP3 a` verlangt höchstens 15 LU. Ursache ist der Weg
  der Expression: Der Druck folgt der Anblasschwelle je Taste (`schwelleJeNote`: 61 Pa an E2 bis 14 000 Pa an D5), also über
  einen Faktor 230.
- **Dynamik:** Bis G♯4 (68) liegen von pp nach ff 15–22 LU. Darüber fällt sie auf 1,2 LU an C♯5 (73) und genau 0 LU ab
  D5 (74). Dort hat die
  Suche keine Schwelle gefunden (sie steht am Höchstdruck von 14 000 Pa). Damit wird der Druck 1,3 · 14 000 = 18 200 Pa bei
  jeder Stärke, also über dem Höchstdruck.
- **Stumm:** E2 bei pp, E5 und F5 bei allen Stärken.
- **Tonhöhe:** E2 +33 / +71 / +83 Cent, C3 +17 … +26 Cent, A4 bei ff springt das Register (YIN +19 Cent, Kern daneben),
  E5 +91 / −47 Cent. Die übrigen Tasten treffen auf ±6 Cent.

### Alphorn

- **Es spielt fast nicht.**
  - F♯2 bis A2 (42–45) werden bei jeder Stärke nach 24–184 ms NaN, A♯2 bis C3 (46–48) bei mf nach 73–350 ms.
  - C♯3 bis H4 (49–71) schwingen nicht (Kesselschwankung 0,00–0,08).
  - Nur C5 und C♯5 (72, 73) klingen, und zwar weit über dem Bezug (Spitze 11,7 bzw. 10,8, Lautheit bis +16,7 LUFS).
- **Schwelle:** Die Suche hat von 42 bis 68 keine gefunden (14 000 Pa). Darum spielen pp und ff mit demselben Druck von
  18 200 Pa; die Zeilen für 0 und 1 sind gleich, weil auch `lippeJeNoteLeise` und `lippeJeNoteLaut` gleich sind.
- **Bezug:** `normiere` misst die Spitze an der mittleren Taste (A3, 57) bei ff. Die schwingt nicht; der Bezug ist damit der
  Einschwingstoß eines stummen Tons.
- **Register:** Die Spitzen der Eingangsimpedanz liegen 136–288 Cent über der Reihe n · 46,25 Hz (Fis-Horn). Ab der fünften
  liegen sie gleichmäßig rund 200–240 Cent hoch, unten nicht harmonisch (50,0 / 102,4 / 163,8 Hz). Die Bohrung der Vorlage
  ist 3,095 m lang.
- **Fall an A3:** NaN ab 1001 ms (Doit endlich).

### Trompete

- **Lautheit:** 29,2 LU über die klingenden Tasten, gleiche Ursache wie bei der Posaune (Druck folgt der Schwelle, 233 …
  13 695 Pa).
- **Stumm:** A3, G♯4, F♯5 bei pp, G5 bei pp und mf, A♯5 bei allen Stärken.
- **Tonhöhe:** G4 bei mf −85 Cent, F♯5 −13 … −32 Cent, G5 −31 / −39 Cent. Die übrigen treffen auf ±9 Cent.

### Spielweisen und Rechenzeit

- **Spielweisen:**
  - Die Kette sitzt (Posaune F3 → B3: 0 Cent, Trompete C4 → D4 mit Ventilwechsel: −2 Cent).
  - Growl macht F3 an der Posaune 8,4 LU leiser.
  - Die Dämpfer machen B3 um 6,7 LU (Cup) bis 10,1 LU (Straight) leiser.
  - Fall und Doit bleiben endlich, außer Fall am Alphorn (oben).
- **Rechenzeit**, tiefster Ton, 2 s, das Kleinste aus drei Läufen: Posaune E2 1,2 %, Alphorn F♯2 3,5 %, Trompete F♯3 0,9 %
  der Echtzeit. Ohne Taktprobe, nur die Größenordnung.

## Das NaN am Alphorn: eingegrenzt, nicht klein

Gerechnet an F♯2 und A2 bei mf (E1–E5 in `2026-12-06_S245_alphorn_nan.cpp`):

| Versuch | F♯2 (42) | A2 (45) |
|---|---|---|
| Vorlage (Druck 18 200 Pa) | NaN ab 24,9 ms | NaN ab 53,5 ms |
| volles Filter der Reflexion (statt gekürzt auf 2048 Takte) | NaN ab 24,9 ms | NaN ab 53,8 ms |
| ohne Schmettern (β = 0) | endlich, quietscht +5321 Cent, Kessel **23-mal** der Blasdruck | endlich, +5021 Cent, Kessel 11,5-mal |
| Lippe f_L/f = 0,9 statt gestimmt | NaN ab 17,8 ms | NaN ab 26,9 ms |
| Druck fest 2000 Pa | endlich, schwingt nicht | endlich, schwingt nicht |
| Druck fest 3000 / 5000 / 8000 / 11 000 / 14 000 / 18 200 Pa | endlich, still / NaN ab 180 / 64 / 38 / 31 / 25 ms | — |
| Lippe zehnmal so schwer (µ 13 kg/m²) | endlich, schwingt nicht | — |
| Eingang weiter (Zylinder r 8 mm, Z_c / 8,5) | NaN ab 20,3 ms | — |

- **Die Kürzung des Filters ist es nicht.** Die Schleife allein (ohne Lippe, ein Stoß Fluss) klingt bei allen drei
  Instrumenten ab, mit gekürztem und mit vollem Filter (E2).
- **Die Kette:**
  1. Die Suche findet keine Schwelle, deshalb ist der Druck 18 200 Pa.
  2. Zwischen 3000 und 5000 Pa kippt der Ton. Ohne Schmettern wächst der Kesseldruck auf ein Vielfaches des Blasdrucks und
     quietscht bei rund 2 kHz. Mit Schmettern wird daraus NaN, je höher der Druck, desto früher.
  3. Eine schwerere Lippe hält den Ton endlich, ein weiterer Eingang nicht.
- **Eigene Rechnung, obere Schranke:** Die statische Öffnung der Lippe ist y = Δp / (µ ω_L²).
  - An F♯2 (f_L = 1,0433 · 92,5 Hz = 96,5 Hz, µ = 1,3 kg/m²) sind das bei 18 200 Pa rund **38 mm**, bei 3000 Pa rund
    6 mm. Der Ruhespalt H0 ist 0,29 mm.
  - Zum Vergleich die Posaune an B3 bei mf (f_L = 210 Hz, rund 1260 Pa): 0,56 mm.
  - Die Lippe der Posaune (µ, Q, Breite, H0 von Willemsen 2021 und Petiot 2023, übertragen) trägt die tiefe Lage des Alphorns
    nicht. Ob danach die Kopplung von Lippe und Kessel numerisch versagt (Fluss aus dem Kesseldruck des vorigen Takts) oder
    das Modell selbst instabil ist, ist **nicht** geklärt.
- **Zweiter Befund, unabhängig davon: die Bohrung ist nicht passiv.** Die Reflexion am Ende des Zylinders erreicht beim
  Alphorn |R| = 1,09 (bei 147 Hz gekürzt, 1,088 bei 46 Hz voll; ohne Verluste 1,17 bei 99 Hz). Bei einer passiven Bohrung
  und reellem Z_c ist |R| ≤ 1 (Re Z ≥ 0).
  - Die vier Kegel allein geben 1,054, der Becher allein 0,9999.
  - Auch die Posaune liegt hinter 1 cm Zylinder bei 1,02 (bei 0 Hz); mit ihrem Zylinder von 2,1 m kommt sie unter 1.
  - Wo in `kettenmatrix` bzw. `wellenzahl` der Fehler sitzt, ist nicht gesucht.

## Geometrie des Alphorns: die Vorlage gegen die Quellen

Die Werkbank hat die Geometrie in S202 und S203 schon nachgeprüft, gegengelesen in S202 und S203:
[2026-11-16_S202_alphorn_nachpruefung_werkbank.md](recherche/2026-11-16_S202_alphorn_nachpruefung_werkbank.md),
[2026-11-17_S203_alphorn_nacharbeit_werkbank.md](recherche/2026-11-17_S203_alphorn_nacharbeit_werkbank.md).
**Die Vorlage nutzt davon nichts.**

| Größe | Vorlage | Quelle |
|---|---|---|
| R1 (Anfang Kegel 1) | 2,75 mm (Seele des Mundstücks) | **6,5 mm** — Marcinnò u. a. 2026 S. 7, R_min (in S202 an der Textebene gegengelesen) |
| R5 (Ende Kegel 4) | 44 mm, Kegel 4 als Zylinder | **51,5 mm** — Marcinnò S. 7, R_max |
| Becher | 0,5 m, 44 → 90 mm als Bessel-Horn (angenommen) | Abb. 3b: r ≈ 51,5–52 mm bis x ≈ 300 mm, dann auf ≈ 89,5 mm (Ablesung der Werkbank, **nicht gegengelesen**) |
| Mundstück | keins (1 cm Zylinder), Kessel als Halbkugel 19 mm | Schneider 1995 S. 14–17 (gegengelesen S203): Mundstück ca. 10 cm, Kessel 18,0 mm, 23 mm tief, Engnis 4–5 mm, ragt 80–86 mm heraus |
| Länge | 3,095 m | Horn 3 nach Tab. 3 mit Becher ≈ 3,17 m ohne Mundstück; Hersteller Fis 3,40–3,47 m. Ohne gegen ohne Mundstück **+119 … +154 Cent** Lücke (S203) |

- Die Lücke von rund 120–150 Cent zwischen der Bohrung nach Marcinnò und den Herstellerlängen ist in S203 offen geblieben.
  Das Mundstück erklärt sie nicht.

## Was das für den Teilplan 34m heißt (Fragen, keine Entscheide)

1. **Alphorn-Bohrung neu** nach den Quellen (R1, R5, Becher nach Abb. 3b, Mundstück nach Schneider), und die Längenlücke
   klären. Bis dahin ist jede Messung am Alphorn eine Messung an einer anderen Bohrung.
2. **Lippe:** Die Werte sind von der Posaune bzw. Trompete übertragen. An der tiefen Lage öffnet die Lippe rechnerisch auf
   Zentimeter. Gebraucht werden Lippenwerte je Lage aus einer Quelle oder eine Grenze der Öffnung (Kontakt), und die Frage,
   ob die Kopplung Lippe–Kessel im Takt stabil ist.
3. **Anblasschwelle:** Wo die Suche nichts findet, spielt der Kern über dem Höchstdruck und bei jeder Stärke gleich laut
   (Alphorn 42–68, Posaune 74–77). Außerdem sucht `stimme` die Schwelle mit der Lippe 0,9, nicht mit der gestimmten.
4. **Lautheit über den Umfang:** Posaune 45,5 LU, Trompete 29,2 LU gegen 15 LU nach `LP3 a`. Das folgt aus dem Weg
   „Druck 1,3 … 6 × Schwelle“ (T3a a), die Faktoren 1,3 und 6 sind in der Vorlage als offen markiert.
5. **Bohrung nicht passiv** (|R| bis 1,09): vor dem Umzug in die Bibliothek klären, sonst trägt jede Bohrung mit Kegeln
   einen Fehler in sich.
6. **Bezug des Pegels** (`normiere`) an einem Ton, der klingt.
7. **Stumme Ränder** an Posaune (E2 pp, E5, F5) und Trompete (A♯5): Umfang oder Modell.
