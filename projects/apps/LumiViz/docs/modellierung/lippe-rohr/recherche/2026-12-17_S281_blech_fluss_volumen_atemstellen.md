# Blech: Luftfluss je Ton und Stärke, Lungenvolumen, Atemstellen

> **Sitzung:** LumiViz S281, 2026-12-17 (34m-10f, Entscheid AT4-1 b: Recherche in der Sitzung statt Auftrag 56)  
> **Vorlage:** `…\cmake\LumiViz_Research\_alt\zurueckgezogen_2026-12-17\2026-12-17_56_blech_fluss_atemstellen.md`  
> **Bezug:** Herleitung `../2026-12-14_S275_herleitung_ff_periodisch.md` §6.3, §6.4; Agentenbericht
> `2026-12-14_S275_atem_lippe_autoset_agent.md`  
> **Gelesen von:** Claude (Opus 5.5), jede Zahl aus Tabellen und Abbildungen am Seitenbild (pdftoppm, 110–150 dpi)  
> **Reichweite:** Volltexte unter `…\cmake\quellen\lippe-rohr\` (Fréour u. a. 2010, Boutin u. a. 2015, Cugell 1986,
> neu Fréour 2013, Kruger u. a. 2006, Türk-Espitalier u. a. 2024); Abstracts über OpenAlex (Bouhuys 1964) und die
> Seiten der Dissertation Fuks (KTH); Websuche nach Fluss je Ton an Horn, Tuba, Posaune, nach Vitalkapazität am Blech und
> nach Auszählungen von Atemstellen. Nicht erreicht: Bouhuys 1964 / 1965 / 1966 / 1968 / 1969 im Volltext,
> Fuks & Sundberg 1998 / 1999 im Volltext (Ladeliste §7).

Marken der Belegkraft: **A** am Seitenbild gelesen, **B** Abstract im Wortlaut, **C** Sekundärzitat, **D** Lehrwerk,
**E** eigene Rechnung aus A-Werten.

## 0. Zwei Berichtigungen an S275

1. **Fréour u. a. 2010, B♭3 ff, Spieler 2: Munddruck 3,67 kPa, nicht 2,67.** Der Text (§3.1) nennt 2,67 kPa. Fig. 3
   (Pm-Spur, dritter Ton ≈ 3,7 kPa), Fig. 5 (B♭3 Spieler 2, dritter Punkt ≈ 3,65 kPa) und Tabelle 1
   (R1 = 5,87 MΩ = Pm / 625,6 ml/s ⇒ Pm = 3,67 kPa) stimmen überein; die übrigen fünf Werte von Spieler 2 passen zu
   R1 auf 2 %. Druckfehler im Text. Die Herleitung S275 §6.3 trägt 2,67 kPa.
2. **Cugell 1986, Tabelle S. 20: Höchstfluss der Basstuba 1,68 l/s, nicht 2,67 l/s.** Am Seitenbild stehen die Zeilen
   sauber: Basstuba 78 mm Hg / 1,68 l/s, Posaune 126 / 0,78, Waldhorn 116 / 0,59, D-Trompete 132 / 0,40, Dudelsack
   66 / 2,67. Der Textabzug hatte die Spalte um eine Zeile verschoben; der Agentenbericht S275 und die Herleitung §6.3
   übernahmen 2,67 für die Tuba. Werte nach Bouhuys 1964 und Gibson 1979 (Fußnote der Tabelle), also **C**.

## 1. Fluss je Ton und Stärke

### 1.1 Trompete — Fréour, Caussé & Cossette 2010 (CFA Lyon, hal-00541405)

Drei Spieler (Master-Niveau oder höher), eine Yamaha-B♭-Trompete, eigene Mundstücke; B♭3 (233 Hz), D5 (587 Hz),
B♭5 (932 Hz) je pp / mf / ff „ohne besondere Anweisung“. Fluss Q1 mit einem Tachometer im Stimmzug, Q2 aus der
Brustwand (OEP). Gemittelt über den ruhigen Teil des Tons. Q1 ist der verlässlichere Wert im tiefen und mittleren
Register; die Autoren nennen für Q2 Fehler durch Kompression der Luft bei hohem Druck (§3.6, §4).

Q1 aus Fig. 6–8 abgelesen (Raster 0,05 bzw. 0,1 l/s, Unsicherheit ±0,005 l/s in Fig. 7 / 8, ±0,01 l/s in Fig. 6),
Munddruck aus Fig. 5 (±0,1 kPa), gegengeprüft über Tabelle 1 (R1 = Pm / Q1):

| Ton | Stärke | Spieler 1: Q1 l/s (Pm kPa) | Spieler 2 | Spieler 3 | Mittel Q1 (E) |
|---|---|---|---|---|---|
| B♭3 | pp | 0,155 (1,5) | 0,135 (1,27) | 0,115 (1,07) | 0,134 |
| B♭3 | mf | 0,335 (2,1) | 0,460 (2,63) | 0,245 (1,42) | 0,347 |
| B♭3 | ff | 0,380 (2,27) | 0,626 (3,67) | 0,425 (2,05) | 0,477 |
| D5 | pp | 0,055 (—) | 0,070 (2,85) | unter Erfassung | 0,063 |
| D5 | mf | 0,220 (—) | 0,210 (5,05) | 0,160 (Pm zu tief) | 0,197 |
| D5 | ff | 0,320 (—) | 0,300 (6,45) | 0,270 (5,4) | 0,297 |
| B♭5 | pp | unter Erfassung | 0,028 (5,22) | unter Erfassung | 0,028 |
| B♭5 | mf | 0,067 (Pm zu tief) | 0,124 (7,75) | 0,117 (7,15) | 0,103 |
| B♭5 | ff | 0,157 (Pm zu tief) | 0,214 (9,07) | 0,190 (8,75) | 0,187 |

Spieler 2 wörtlich im Text (§3.1), die übrigen **A** aus den Abbildungen. R1-Probe: jeder Q1 mit lesbarem Pm trifft
Tabelle 1 auf ≤ 3 %. „Unter Erfassung“: der Tachometer zeigt 0, die Autoren schreiben, er erfasse so kleine Flüsse nicht
(§3.6) — der Fluss ist dort klein, nicht null. Bei Spieler 1 (B♭5, D5) und Spieler 3 (D5 mf) ist Pm laut §3.5
unterschätzt (Katheter); der Fluss ist davon nicht betroffen.

**Achtung, Satz in der Schlussfolgerung:** §5 schreibt, der Fluss steige mit der Tonhöhe und falle eher mit der
Stärke. Das widerspricht den eigenen Abbildungen und Tabelle 1 (dort: der Widerstand steigt mit der Tonhöhe und fällt
mit der Stärke, §3.6). Gelesen als Verwechslung von Fluss und Widerstand; maßgeblich sind die Abbildungen.

### 1.2 Trompete — Kruger, McClean & Kruger 2006 (ICMPC9, S. 535–536)

Elf Spieler (3 Trompete, 2 Horn, 4 Posaune, 2 Tuba), Fluss mit Sensor am Schallstück (PTL-1, Glottal Enterprises),
Munddruck mit Schlauch. Ergebnis im Wortlaut (**A**): Munddruck steigt und „airflow decreases as pitch increases in each
of the four members of the brass family“; beide hängen auch an der Stärke; Instrumente mit weiter Bohrung brauchen im
gewohnten Umfang weniger Druck und mehr Fluss. Zahlen nur in Fig. 2 (eine Trompete, Arpeggio in B♭ aufwärts, „so nah wie
möglich an 85 dB“ — gezeigt 78–90 dB): der Fluss fällt von ≈ 0,27 l/s am ersten auf ≈ 0,08–0,1 l/s am letzten Ton
(±0,03, aus der Spur abgelesen). **Für Horn, Posaune und Tuba keine Zahl im Papier.**

### 1.3 Posaune — Fréour 2013 (Dissertation McGill, Kap. 6)

Ein Spieler (der Autor, rund 10 Jahre Berufserfahrung), Tenorposaune, Fluss aus der Brustwand (OEP) mit Korrektur der
Kompression (Gl. 6.4), Kalibrierung mit Pneumotachograph. Aufgabe 1: gehaltene Töne in bequemer Stärke, Naturtöne
aufwärts; Aufgabe 2: jeder Ton mp → ff → mp.

**Fig. 6.12 (S. 160, Seitenbild), bequeme Stärke** (Ablesung ±0,005 l/s, ±1 cmH₂O, f₀ ±5 Hz):

| f₀ Hz | ≈ Ton | Pm cmH₂O (kPa) | Ql l/s |
|---|---|---|---|
| 114 | B♭2 | 13,5 (1,32) | 0,320 |
| 170 | F3 | 19,5 (1,91) | 0,345 |
| 228 | B♭3 | 25 (2,45) | 0,323 |
| 283 | D4 | 30,5 (2,99) | 0,308 |
| 340 | F4 | 35,5 (3,48) | 0,262 |
| 450 | B♭4 | 47 (4,61) | 0,257 |
| 570 | D5 | 61,5 (6,03) | 0,197 |

Text S. 160–161 (**A**): Munddruck 1,4 bis 6,1 kPa, „particularly linear“ in f₀; Fluss fällt mit f₀, kleinster
gemittelter Fluss 0,2 l/s, größter 0,35 l/s.

**Fig. 6.13 (S. 162), Stärke über den Ton (pp → ff → pp)**, Spanne der Punkte (±0,02 l/s, ±2 cmH₂O):

| f₀ Hz | Ql l/s von … bis | Pm cmH₂O von … bis |
|---|---|---|
| 114 | 0,12 … 0,78 | 8 … 21 |
| 168 | 0,19 … 0,78 | 14 … 26 |
| 228 | 0,15 … 0,62 | 18 … 36 |
| 283 | 0,17 … 0,61 | 18 … 37 |
| 340 | 0,14 … 0,48 | 24 … 43 |
| 450 | 0,12 … 0,49 | 37 … 65 |

Text S. 161 (**A**): kleinster Fluss bei kleinster Stärke um 0,1 l/s, größter am tiefsten Ton bei größter Lautheit
0,8 l/s; deutliche Hysterese zwischen Crescendo und Decrescendo. Bei hohen Tönen steigt in der Spanne vor allem der
Druck, bei tiefen vor allem der Fluss.

### 1.4 Posaune — Boutin, Fletcher, Smith & Wolfe 2015 (JASA 137, 1195–1209)

Zehn Spieler, Naturtöne ab B♭2 in mp; mittlerer Fluss aus der akustischen Messung im Mundstück (**A**, S. 1201):
„140–250 mL s⁻¹“, nach den Autoren im Bereich, den Bouhuys 1968 und Fréour u. a. 2010 für eher leises Spiel messen.
Nicht je Ton aufgeschlüsselt. Munddruck B♭2 1,4 kPa (ein Spieler, S. 1203). Liegt unter Fréour 2013 bei bequemer
Stärke (0,2–0,35 l/s) — mp gegen „bequem“.

### 1.5 Horn, Tuba, Alphorn

| Größe | Wert | Quelle | Marke |
|---|---|---|---|
| Höchstfluss Waldhorn | 0,59 l/s | Cugell 1986, Tab. S. 20, nach Bouhuys / Gibson | A (Tabelle), C (Herkunft) |
| Höchstfluss Basstuba | 1,68 l/s | ebd. | A / C |
| Höchstfluss Posaune / D-Trompete | 0,78 / 0,40 l/s | ebd. | A / C |
| Fluss Tuba | 7 … über 120 l/min (0,12 … 2 l/s) | Jacobs nach Frederiksen 1996 (Bericht S275) | D |
| Richtung | weite Bohrung: weniger Druck, mehr Fluss; Fluss fällt mit der Tonhöhe auch an Horn, Posaune, Tuba | Kruger u. a. 2006 | A (Wortlaut, ohne Zahl) |

Die Höchstwerte der Tabelle liegen unter den gemessenen Einzelwerten von Fréour (Posaune ff 0,78 = gleich, Trompete
B♭3 ff 0,63 über 0,40): die Tabelle stammt aus einem Verfahren mit Spirometer (Fréour 2013 S. 142: Volumen nach dem
Ton aus 100 % VC), sie taugt als Größenordnung, nicht als Grenze. **Für Horn, Tuba und Alphorn ist kein Fluss je Ton und
Stärke gefunden.**

## 2. Ein Gesetz Fluss ↔ Ton, Stärke

Keine Quelle gibt ein Gesetz an. Aus den Tabellen oben (**E**), Ansatz Q = Q_ref(Stärke) · (f / f_ref)^(−a):

| Instrument | Stärke | a | Daten |
|---|---|---|---|
| Trompete | pp | ≈ 1,1 (unsicher: zwei von drei Spielern unter Erfassung) | Mittel §1.1, B♭3 → B♭5 |
| Trompete | mf | 0,88 | Mittel §1.1: 0,347 → 0,103 l/s über 2 Oktaven |
| Trompete | ff | 0,67 | Mittel §1.1: 0,477 → 0,187 l/s |
| Posaune | bequem | 0,30 | Fig. 6.12: 0,320 → 0,197 l/s über 2,32 Oktaven |
| Posaune | ff (Größtwert) | 0,34 | Fig. 6.13: 0,78 → 0,49 l/s über 1,98 Oktaven |

Stärke bei festem Ton: Trompete ff / pp B♭3 3,6-fach, B♭5 6,7-fach; Posaune ff / pp 4- bis 6,5-fach (Fig. 6.13). Der
Exponent der Posaune beruht auf **einem** Spieler und liegt weit unter der Trompete; ob das am Instrument oder am
Spieler liegt, ist aus den Daten nicht zu entscheiden.

**Gegen das Modell (S275 §6.3, Taste 58 / 82 der Trompete):** gemessenes Mittel B♭3 134 / 347 / 477 ml/s gegen Modell
107 / 148 / 223 — Modell beim 0,8- / 0,43- / 0,47-Fachen; B♭5 28 / 103 / 187 gegen 182 / 245 / 378 — beim 6,5- / 2,4- /
2,0-Fachen. Die benannte Lücke bleibt: im Modell steigt der Fluss mit der Tonhöhe.

## 3. Lungenvolumen am Blech

| Größe | Wert | Quelle | Marke |
|---|---|---|---|
| Vitalkapazität Berufstrompeter | 5,7 l (SD 0,7, n = 13) / 5,3 l (SD 0,5, n = 11), Männer 20–45 J. | Türk-Espitalier, Bertsch & Cossette 2024, Tab. 1 | A |
| VC der Blechbläser | „larger than expected from age and height in all brass players“ | Bouhuys 1964, Abstract | B |
| genutzter Anteil | „In some instruments nearly the whole vital capacity may be used during play“; am Blech begrenzt meist die Mechanik, an der Oboe die Atemhaltezeit | ebd. | B |
| Atemmuster | „rapid and deep inspirations are followed by prolonged expirations“ | ebd. | B |
| Volumen je gehaltenem Ton, Posaune | ΔVcw ≈ 3,5–3,8 l je Ton von ≈ 10 s (B♭2, F3, B♭3); passt zu 0,33 l/s · 10 s | Fréour 2013, Fig. 6.14 / 6.15 (S. 164 f.) | A (Ablesung ±0,2 l) |
| Anfangsvolumen, Posaune | „Most of the tasks … started around FRC or a bit above“; Anfangsvolumen steigt mit der Tonhöhe | Fréour 2013, S. 166, 178 | A — ein Spieler, Labor; widerspricht nicht dem Lehrwerk, sagt aber: nicht immer voll einatmen |
| längster Ton G4 mf, Trompete | 31,3 / 33,0 s (SD 5,7 / 8,2; n = 11 / 13), 90–95 dB(A) in 50 cm | Türk-Espitalier u. a. 2024, Fig. 3 | A |
| Atemgruppen, Rohrblatt (Ersatz) | Beginn bei 55–87 %, Ende bei 14–52 % der VC | Fuks & Sundberg 1998, Abstract | B |
| Flöte (Ersatz) | 72–83 % VC; Ende meist über FRC | Cossette u. a. 2000 / 2010 (Bericht S275) | B |

Probe (**E**): Mit dem Gesetz aus §2 (Trompete mf, a = 0,88) gibt G4 (392 Hz) 0,347 · (392 / 233)^−0,88 ≈ 0,22 l/s;
5,5 l VC reichen dann 25 s. Gemessen spielen 24 Trompeter G4 mf im Mittel 31–33 s lang — mit voller VC entspricht das
0,17 l/s. Gesetz und Messung liegen um den Faktor 1,3 auseinander; die Richtung passt (Spieler am längsten Ton atmen
ganz aus und spielen eher leise im mf).

**Nicht gefunden:** genutzter Anteil der VC am Blech in Zahlen, Einatemfluss beim Spielen am Blech.

## 4. Wo atmen Bläser

| Größe | Wert | Quelle | Marke |
|---|---|---|---|
| kürzeste Einatempause | „typically about 300 ms“ in einem sehr fordernden Stück | Fuks 1998 (Dissertation KTH), Schlussfolgerungen; Abstract von Paper IV: „In extreme cases … approximately 300 ms“ | B (Rohrblatt) |
| Pausen zwischen Tönen, Posaune | 6–8 s Ruhe zwischen 10-s-Tönen (Laboraufgabe, frei geatmet) | Fréour 2013, Fig. 6.15 | A, keine Regel |
| Einatmen in das Instrument | vor mf / ff B♭5 kurzer Einatemstoß durch die Trompete | Fréour u. a. 2010, §3.2 | A (eine Beobachtung) |
| wo atmen | an Kadenzen und Phrasenenden; in der Phrase nach Tönen in Ruhe; Spieler weiter Bohrung atmen am häufigsten an falscher Stelle | Fachartikel für Juroren (The Instrumentalist 2014), Websuche | D, nicht gelesen |

**Nicht gefunden:** eine Auszählung der Atemstellen von Blechbläsern in Stücken, eine gemessene kürzeste Atempause am
Blech, eine Vorhersage von Atemzeichen aus Noten.

## 5. Antwort in drei Sätzen

Gemessen je Ton und Stärke ist der Fluss für die **Trompete** (drei Spieler, drei Töne × pp / mf / ff, Fréour u. a.
2010; fällt mit der Tonhöhe etwa wie f^−0,7 … −0,9 und steigt von pp nach ff um das 3,5- bis 7-Fache) und für die
**Posaune** (ein Spieler, sieben Naturtöne bei bequemer Stärke und je Ton die Spanne pp … ff, Fréour 2013; fällt nur wie
f^−0,3), für **Horn, Tuba und Alphorn** gibt es nur Höchstwerte (Horn 0,59, Tuba 1,68 l/s) und die Richtung (weite
Bohrung: mehr Fluss, weniger Druck). Der nutzbare Vorrat liegt bei Berufstrompetern mit 5,3–5,7 l VC und nach Bouhuys
„nearly the whole vital capacity“ bei einigen Instrumenten, ein Posaunist verbraucht je gehaltenem Ton von 10 s rund
3,5 l; am Blech gemessene Anteile fehlen, an Rohrblattinstrumenten beginnen Atemgruppen bei 55–87 % und enden bei
14–52 % der VC. Über Atemstellen ist nur belegt, dass ein Einatmen in schnellen Stücken rund 300 ms dauert
(Rohrblatt); wo Blechbläser atmen, ist nicht ausgezählt gefunden.

## 6. Folgerungen für den Teilplan 34m-10f (Vorschlag, nicht entschieden)

- Fluss je Note: Q(Instrument, f, Stufe) = Q_ref(Stufe) · (f / f_ref)^−a. Trompete aus §1.1 (a je Stärke), Posaune aus
  §1.3 (a = 0,3, Spanne pp … ff je Ton aus Fig. 6.13). Alphorn: kein Messwert — Kandidaten sind die Werte der Posaune
  (ähnliche Lage und Mensur am Mundstück) oder eine Ableitung über den Widerstand R = Pm / Q aus den Drücken des Modells;
  beides wäre Annahme und als solche zu markieren.
- Vorrat: VC 5,5 l als Vorgabe (Trompeter), Beginn und Ende der Atemgruppe als Annahme nach Fuks (Rohrblatt).
- Einatmen: kürzeste Pause 0,3 s (Fuks, Rohrblatt; deckt sich mit dem Ersatz Sprache 0,3–0,45 s aus S275 §6.4).
- Die Herleitung S275 §6.3 ist zu berichtigen (§0 oben).

## 7. Ladeliste (nur Patrik kann laden; Ziel `LumiViz\dld\`)

| Titel | Adresse | Warum |
|---|---|---|
| Bouhuys 1964, „Lung volumes and breathing patterns in wind-instrument players“, J. Appl. Physiol. 19:967–975 | https://journals.physiology.org/doi/pdf/10.1152/jappl.1964.19.5.967 | Fluss je Instrument, genutzter Anteil der VC, Atemmuster — die wichtigste Lücke |
| Bouhuys 1965, „Sound-Power Production in Wind Instruments“, JASA 37:453–456 | https://doi.org/10.1121/1.1909350 | Druck und Fluss je Stärke, Leistung |
| Bouhuys 1966, „Airflow Control by Auditory Feedback: Respiratory Mechanics and Wind Instruments“, Science 154:797 | https://doi.org/10.1126/science.154.3750.797 | neu gefunden, Inhalt unbekannt |
| Bouhuys 1968, „Pressure-flow events during wind instrument playing“, Ann. N.Y. Acad. Sci. 155:264–275 | https://doi.org/10.1111/j.1749-6632.1968.tb56771.x | Posaune im Körperplethysmographen (Druck–Fluss je Stärke) |
| Bouhuys 1969, „Physiology and Musical Instruments“, Nature 221:1199–1204 | https://doi.org/10.1038/2211199a0 | Übersicht mit Abbildungen |
| Fuks & Sundberg 1998, „Respiratory inductive plethysmography measurements on professional reed woodwind instrument players“, KTH TMH-QPSR 39(1–2):19–42 | über https://www.speech.kth.se/music/publications/leofuks/thesis/included.html (Volltext dort nicht verlinkt; QPSR-Archiv der KTH) | Atempausen und Volumina in Stücken (Rohrblatt) |

## 8. Abgelegte Dateien (`…\cmake\quellen\lippe-rohr\`, Herkunft in `HERKUNFT.md`, archiviert unter `E:\archive\LumiViz\quellen\lippe-rohr`)

| Datei | sha256 |
|---|---|
| `Freour_2013_AcousticRespiratoryPressureControlBrass_PhD_McGill.pdf` | `3310276c20384a09f5f6fda5edbb0a0c358f8731b353807b810aef8e64a621e2` |
| `Kruger_McClean_Kruger_2006_AirSupportTrumpetHornTromboneTuba_ICMPC9.pdf` | `3a2b338ddf7897564de963c3dd10c979979cd9fc68574bbcb7d5410198b51fc9` |
| `TuerkEspitalier_Bertsch_Cossette_2024_EMSTTrumpetPlayers_MPPA.pdf` | `73735810f85dd6bd65c0ae2373de3c39a33352cc0a4b4be7693a7be503ec781f` |
