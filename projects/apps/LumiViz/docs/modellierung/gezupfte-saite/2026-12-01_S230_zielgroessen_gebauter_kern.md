# Gezupfte Saite — Zielgrößen am gebauten Kern (34k-7f, erster Teil)

> **Version:** 1.5.0  
> **Datum:** 2026-12-03 (Session 232)  
> **Typ:** Messbericht, Vorlagen entschieden (§5), Abschluss (§6)  
> **Messfall:** `InstrumentModels 34k-7f Messfall` in `test_InstrumentModelsZupfBezug` (`LUMIVIZ_34K_MEASUREMENT=<datei.md>`)  
> **Rohdaten:** [ohne Feinzug](proben/2026-12-01_S230_messung_ohne_feinzug.md), [Probe Feinzug](proben/2026-12-01_S230_messung_feinzug.md), [Admittanz g34](proben/2026-12-01_S230_gitarre_admittanz_grundton.txt)

## 1 Was gemessen ist

Je Taste ein Ton, Stufe 0, 3,75 s gehalten, mit Mitschwingen, Tastenstoß und der Tafel `werte/zupf_umlauf.json`, gefaltet mit dem
Körper. Laute, Oud, Cembalo, Harfe am Prüfkörper mit 16 Hörorten in 2,06 m (KQ36 a), die Gitarre am mitgelieferten Körper (zwei Mikrofone im
Nahfeld). Der Prüfkörper der Harfe ist der aus S220, die drei anderen sind neu gerechnet. Die Lautheit misst dieselbe Kette wie
Prüfstand und TU-Tabelle; `AudioCore` (Fenster gleitet je Wert) liegt an denselben Kanälen höchstens 0,24 LU daneben.

## 2 Lautheit (KQ34 a, KQ36 a)

| Instrument | Spanne / größter / mittlerer Sprung (LU) | Prüfstand (Herleitung §11) | hält |
|---|---|---|---|
| Gitarre | 12,0 / 11,9 / 1,8 (68 / 71) | 12,7 größter | ja (≤ 13,3 an zwei Mikrofonen) |
| Laute | 13,2 / 8,4 / 2,2 | 12,9 / 8,4 / 2,4 | ja |
| Cembalo | 5,9 / 3,0 / 0,6 | 5,8 / 3,0 / 0,6 | ja |
| Oud | 18,5 / 14,3 / 3,0 | 19,8 / 14,3 / 2,9 | Spanne und größter Sprung verfehlt — bekannte Abweichung (KQ45 a) |
| Harfe ab D2 | 11,5 / 11,5 / 1,6 (54 / 57) | 12,4 / 11,6 / 1,6 | ja |

## 3 Tonhöhe

**Befund „Harfe mit starrem Steg“ (S224) geklärt:** Bell 1988 Tab. 2.1 / 2.2 nennt die Tonhöhen in ganzen Hertz, und der Zug jeder Saite
ist daraus gerechnet (T = 4 L² f² m). Der Rundungsfehler allein gibt die Abweichung: 61 Hz statt 61,74 Hz an H1 sind −20,7 Cent,
gemessen an Taste 36 −20,7; 35 statt 34,65 Hz +17,5; 77 statt 77,78 Hz −17,5. Sechs Tasten über 10 Cent, mit Körper an der Stegkraft
acht, am Druck zehn. Kern und Prüfstand rechnen gleich, deshalb sah kein Vergleich gegen den Bezug den Fehler. Dieselbe Ursache an der
Gitarre: Zug und Masse nach Woodhouse u. a. 2012 Tab. I sind gerundet, Saite 1 liegt bei +6,5 Cent, Saite 2 bei −3,1.

**Messgröße.** `fundamentalFromPartials` kippt, wenn eine Körpermode den Grundton verschiebt: die gewichtete Gerade gibt die Verschiebung
als Steife aus (Laute 59 −25, Oud 57 +28 am Druck). Nach GZ9 a ist die Tonhöhe die Lage der Teiltöne 2–4; der Messfall gibt sie und den
Grundton dagegen getrennt aus (Stegkraft des gespielten Punkts).

| Instrument | Saite allein (√(T/m)/2L) | Teiltöne 2–4, schlimmste | Grundton gegen sie, schlimmste | Tasten mit Grundton über 10 Cent |
|---|---|---|---|---|
| Gitarre | +6,5 | +7,0 (83) | −14,7 (42) | 2 |
| Laute | +2,0 (Chor) | −9,7 (40) | −25,9 (59) | 11 |
| Oud | +1,5 (Chor) | −7,7 (37) | −17,6 (56) | 6 |
| Cembalo | 0,0 | −0,5 (40) | +2,6 (88) | 0 |
| Harfe | −20,7 (36, 37) | nicht gemessen (nur mit Feinzug) | — | — |

Die Teiltöne 2–4 halten ±10 Cent an Gitarre, Laute, Oud und Cembalo; die Laute an Taste 40 nur knapp (Bass-Chor in Oktaven, dort
trennt die Messung die zwei Saiten nicht).

**Probe Feinzug** (jede Saite über ihren Zug so gestimmt, dass der erste Teilton mit Steife gleichstufig liegt; `LUMIVIZ_34K_FEINZUG=1`, mit der
heutigen Tafel, das Glied am Grundton gestimmt):

| | Harfe | Gitarre | Laute |
|---|---|---|---|
| starrer Steg, schlimmste (Cent) | −20,7 → −2,2 (104) | +6,4 → −0,3 | +2,8 → +2,1 (40) |
| Teiltöne 2–4, schlimmste | → −1,6 (39) | +7,0 → +5,0 (48) | −9,7 → −10,5 (40) |
| Grundton dagegen, schlimmste | → −2,5 (56) | −14,7 → −14,7 (42) | −25,9 → −25,9 (59) |
| Lautheit (LU) | 11,5 / 11,5 / 1,6 → 11,8 / 11,4 / 1,8 | 12,0 / 11,9 / 1,8 → 12,6 / 11,7 / 1,9 | 13,2 / 8,4 / 2,2 → gleich |

An der Harfe bleibt mit starrem Steg −2,2 Cent an Taste 104: dort ist f₀ = √(T/m)/2L gezählt, der erste Teilton liegt richtig.

**Nachtrag S231 — Cembalo und Oud mit Feinzug** ([Rohdaten](proben/2026-12-02_S231_messung_feinzug_cembalo_oud.md)): Cembalo am starren Steg
−0,1 → −0,2 Cent (89), Teiltöne 2–4 −0,5 → −0,6 (40), Grundton dagegen 2,6 → 2,6; Oud −0,6 → −0,7 (60), −7,7 → −7,7 (37), −17,6 → −17,6 (56).
Lautheit an beiden gleich (5,9 / 3,0 / 0,6 und 18,5 / 14,3 / 3,0 LU). Was am starren Steg bleibt, ist der Umlauf-Filter der heutigen Tafel,
gestimmt auf die bisherigen Saiten.

**Verstimmung des Grundtons (GZ9 a).** Offen war, ob die Verstimmung nahe A0 und T1 am Modell liegt. Gegen die an g34 gemessene Mobilität
(Mores 2021, sechs Paare; Verstimmung des Grundtons aus Im Y, Saite 5): 180–225 Hz gemessen −18,6 … +17,3 Cent, Modell −17,1 … +16,5
(Verhältnis der Spannen 0,94, rms 0,9 Cent); 85–115 Hz −12,5 … +11,2 gegen −11,0 … +7,7 (0,79, rms 1,6 Cent). Der Körper verstimmt im
Modell eher etwas weniger als gemessen; dass die Iowa-Gitarre weniger zeigt, liegt an der anderen Gitarre. Grenze: lineare Näherung,
Mittel der sechs Paare, Formwerte der sechs Saiten als Parabel an Schlagort und Aufnehmer.

## 4 Rechenzeit

Ein Thread, Release-clang, drei Läufe, der kleinste; **nicht in Ruhe** (CCD2, Kühlung ungetauscht, Sensoren nicht erreichbar; dieselbe Gitarre
in drei Läufen 33–49 %). 3,75 s gehalten, % der Echtzeit: Harfe mit 20 Saiten 80–125, eine Saite 12–34, Gitarre 33–49, Laute 34–57, Oud
53–66, Cembalo 24–28. 0,5 s gehalten bis still in der App: Cembalo 0,5 s, Gitarre 1,1–3,8, Laute 1,2–2,5, Oud 1,8–4,7, Harfe 0,3–8,3 s. Die
Grenze aus GZ8 a (eine Saite ohne Mitschwingen 4,6 %) ist an Harfe und Cembalo damit verfehlt. Wie viel davon je Note fest ist (Quelle: FFT
2¹⁹ mit 262 000 Auswertungen; 0,3 s für eine Harfensaite von 1 s) und wie viel die Schleife trägt, ist nicht getrennt; die Probe S200 rechnete
bei 48 kHz ohne Umlauf-Filter, seit SU1 a läuft die Schleife bei 96 kHz.

## 5 Offene Vorlagen

### EK1 — Feinzug am Grundton: wie die Saiten gestimmt werden

**Entschieden: EK1 a (Patrik S231)**, nach der Messung von Cembalo und Oud mit Feinzug (§3, Nachtrag).

- **Ort:** `InstrumentModels/src/pluck/Strings.cpp` (`harpString`, `guitarStringSet`, `luteStringSet`, `oudStringSet`, `harpsichordString`) und der Prüfstand
  S199 / S200.
- **Heute:** Zug aus Bells ganzen Hertz bzw. aus den gerundeten T und m der Quelle; Laute, Oud, Cembalo aus der gleichstufigen Tonhöhe ohne Steife.
- **Problem:** Harfe bis −20,7 / +17,5 Cent, Gitarre Saite 1 +6,5 Cent — Rundung der Quelle, keine Eigenschaft des Instruments.
- **a (Empfehlung):** „Jede Saite wird über ihren Zug so gestimmt, dass ihr erster Teilton mit Steife am starren Steg auf der gleichstufigen Tonhöhe
  ihrer offenen Länge liegt; die Harfe in der Stellung ♭, die sie bei Bell trägt. Masse, Länge, Durchmesser, Biegung und Verluste bleiben. Alle fünf
  Instrumente gleich. Tafel, Bezugsdateien und Abdrücke neu. Im Chor bleibt die Verstimmung um die gestimmte Mitte.“
- **b:** „Wie a, aber der Grundton ohne Steife (√(T/m)/2L) — nur Harfe und Gitarre ändern sich.“
- **c:** „Ein gestimmter Faktor je Taste auf die schwingende Länge (Feinzug im Stimmer, mit Körper gemessen).“

*Warum die Empfehlung:* Ein Instrument wird am Zug gestimmt, am klingenden ersten Teilton. a gibt allen fünf dieselbe Festlegung und beseitigt den
Fehler an der Ursache; gemessen hält die Harfe danach ±2,5, die Gitarre ±5,0 Cent (Teiltöne 2–4), die Lautheit bewegt sich um ≤ 0,6 LU Spanne. Für b spricht,
dass Laute, Oud und Cembalo unverändert bleiben; der Unterschied zu a ist ≤ 2,3 Cent (Harfe oben), bleibt aber je Instrument verschieden
festgelegt. c stimmt gegen den Körper: je Bund ein eigener Faktor gibt es am Instrument nicht, und die Tafel hinge am Körper. Die Empfehlung kippt zu
b, wenn die Tafel an Cembalo oder Oud nach a UL2 a verfehlt; zu c, wenn Töne mit verstimmtem Grundton so nicht ausgeliefert werden sollen (VG1).

### VG1 — Verstimmung des Grundtons durch den Körper (Kipppunkt von GZ9 a)

**Entschieden: VG1 b (Patrik S231)**, nachdem der Kipppunkt von a gegriffen hat: die Stegadmittanz der Laute zwischen Chor 1 und 2 liegt
zwischen den Spitzen 7–10 dB über Woodhouse 2021 Abb. 1 (Taste 59, 247 Hz: Modell −16,9, gemessen −24,7 dB; an 131 und 277 Hz ≤ 1 dB),
die Senke bei 160 Hz fehlt ([Probe](proben/2026-12-02_S231_laute_admittanz.txt)). Für die Oud nennt Abdallah u. a. 2026 Abb. 6 keine Höhe
der Stegadmittanz (Anregung unbekannt). Wortlaut im Konzept §6. Die Vorlage darunter ist der Stand vor der Prüfung.

- **Ort:** GZ9 a, Konzept §6: „Kippt, wenn die Prüfung die Stegadmittanz von g34 bestätigt und die Verstimmung so nicht ausgeliefert werden soll.“
- **Heute:** Grundton gegen die Teiltöne 2–4 bis −14,7 Cent (Gitarre), −17,6 (Oud), −25,9 (Laute 59, starke Mode am Steg).
- **Problem:** Die Prüfung bestätigt die Admittanz der Gitarre; zu entscheiden ist, ob die Verstimmung bleibt.
- **a (Empfehlung):** „Sie bleibt. ±10 Cent gelten für die Teiltöne 2–4 (Median, Stegkraft); der Grundton dagegen steht im Bericht ohne Schwelle.“
- **b:** „Sie bleibt an der Gitarre (gemessener Körper); an Laute und Oud werden die Stegadmittanzen um die betroffenen Moden zuerst gegen
  die Quellen geprüft.“

*Warum die Empfehlung:* Am gemessenen Körper ist die Größe bestätigt (0,94 / 0,79 der Messung), und Aufnahmen zeigen sie (Iowa bis 12,7 / 17 Cent). Für b spricht, dass
Laute und Oud aus Bauplänen stammen und dort die größten Werte liegen (elf und sechs Tasten); ihre Stegspitzen sind in Lage und Höhe an den Quellen
geprüft (Laute vier Spitzen, Oud fünf Lagen), nicht als Verstimmung. Kippt zu b, wenn die Stegadmittanz der Laute um 247 Hz (Taste 59) über der gemessenen liegt.

### RK1 — Rechenzeit einer Saite

Gemessen S232 (Messfall `InstrumentModels RK1 Messfall`, `LUMIVIZ_RK1_MEASUREMENT=<datei.md>`; Release-clang, ein Thread auf CCD2, das
Kleinste aus drei Läufen, 3,75 s gehalten; [Tabelle](proben/2026-12-03_S232_rk1_rechenzeit_vorher.md)). **Nicht in Ruhe:** Tctl 92–99 °C, CCD2
83–96 °C bei 4 % Last (Kühlung ungetauscht) — die Sekunden streuen, die Verhältnisse im selben Lauf tragen.

- **Getrennt.** Aufbau je Note (`beginAtBridge`: Quelle per FFT 2¹⁹, Durchgriff) rund 0,1 s je gezupfter Saite (2,5–3,9 % von 3,75 s), gleich
  mit und ohne Körper — die Quelle allein 0,09–0,14 s. Die Schleife einer Saite am starren Steg 0,4–1,6 %, auf dem Körper ohne Mitschwingen
  Laute 3,9–4,7 %, Harfe 6,6–7,9 %, Oud 8,5–9,1 %, Gitarre 9,2–10,1 %, Cembalo 15,2–19,5 % — linear in den Moden der Körperdatei
  (87 / 167 / 194 / 233 / 389), rund 0,045 % je Mode. Der statistische Teil (bis 3460 Moden) geht nicht in die Schleife, er sitzt dort als
  sieben breite Dämpfer je Punkt. Mit Mitschwingen (wie im Programm): Laute 26 %, Gitarre 30 %, Oud 32 %, Harfe an Taste 64 (18 freie
  Saiten, 19 Punkte) 66 %.
- **Warum langsam.** Rund 3,4 ns je Mode und Takt für etwa 20 Rechenschritte: die Schleifen laufen skalar. clang vektorisiert die
  Rekursion der Moden nicht (die Felder könnten sich überlappen), die Projektion mit vier festen Bahnen nicht (Reihenfolge der
  Gleitkommarechnung); der Bau kennt nur SSE2.
- **Prüfstand** ([Quelle](proben/2026-12-03_S232_rk1_modenschleife.cpp), [Ergebnis](proben/2026-12-03_S232_rk1_modenschleife.txt)): die
  Modenschleife allein, Prüfsumme Bit für Bit gegen heute. Schleifen zusammenlegen bringt nichts; lokale `__restrict`-Zeiger und die vier
  Bahnen als Lanes geben unter SSE2 die Hälfte, mit AVX2 rund ein Drittel der Zeit (389 Moden: 13–17 % → 6–8 % bzw. 4–5,5 %), Bit für Bit
  gleich. AVX-512 bringt über AVX2 nichts.
- **Abgeschätzt für den Kern** (Moden rund 65–85 % der Schleife einer Saite): mit `restrict` unter SSE2 Laute 2,5–3 %, Harfe 3,7–5 %,
  Oud und Gitarre um 5,3 %, Cembalo 9–12,5 %; mit AVX2 alle außer dem Cembalo (6–10 %) unter 4,6 %. Nicht gemessen am Kern.

**Entschieden: RK1 a (Patrik S232), gebaut** — Konzept §6. Nachher ([Tabelle](proben/2026-12-03_S232_rk1_rechenzeit_nachher.md), vorher [hier](proben/2026-12-03_S232_rk1_rechenzeit_vorher.md)): eine Saite ohne Mitschwingen Laute 2,1–2,7 %, Harfe 3,0–4,2 %, Oud 4,2–5,0 %, Gitarre 4,3–4,8 %, Cembalo 6,6–10,7 %; mit Mitschwingen Laute 19 %, Gitarre 18 %, Oud 22 %, Harfe an Taste 64 42 %. Bit für Bit gleich unter beiden Compilern. Offen RK2: Oud, Gitarre, Cembalo über 4,6 %, der Aufbau je Note.

**Entschieden: RK2 a (Patrik S232), gebaut** — Konzept §6. Zerlegt ([vorher](proben/2026-12-03_S232_rk2_rechenzeit_sse2.md)): eine FFT 2¹⁹ 5 ms, der Aufbau sind die Auswertungen der Quelle (davon 20–35 % Merkwerte), die Dämpfer kosten nichts Messbares, an Cembalo T29 hat das Umlauf-Filter 101 Glieder. Nachher ([Tabelle](proben/2026-12-03_S232_rk2_rechenzeit_nachher.md); Quelle mit Merkwerten je Saite, Moden mit AVX zur Laufzeit, Bit für Bit gleich): Aufbau 0,075 s je gezupfter Saite; eine Saite ohne Mitschwingen Laute 1,8–2,5 %, Harfe 2,2–3,4 %, Gitarre 3,1–3,7 %, Oud 3,4–4,2 %, Cembalo 4,8–5,3 % und T29 9,1 % (bekannte Abweichung); mit Mitschwingen Laute 17 %, Gitarre 13 %, Oud 18 %, Harfe an Taste 64 32 %.

## 6 Abschluss S232: Zielgrößen am heutigen Kern

Derselbe Messfall über alle fünf nach EK1 a, LK5 a / LK6 a, RK1 a und RK2 a (Release-clang, CCD2; Laute, Oud, Cembalo, Harfe an
Prüfkörpern mit 16 Hörorten, die bis auf die Hörorte dem mitgelieferten Bauplan gleichen; die Gitarre am mitgelieferten Körper;
[Rohdaten](proben/2026-12-03_S232_messung_abschluss.md)).

| | Lautheit: Spanne / größter / mittlerer Sprung (LU) | Saite / starrer Steg, schlimmste (Cent) | Stegkraft / Druck, schlimmste (Cent; über 10) |
|---|---|---|---|
| Cembalo | 5,9 / 3,0 / 0,6 — hält | −0,1 / −0,2 | 1,0 / −1,2 (0 / 0) |
| Harfe ab D2 | 11,8 / 11,4 / 1,7 — hält | −1,8 / −1,8 | −2,1 / 7,7 (0 / 0) |
| Gitarre | 12,6 / 11,7 / 1,9 — hält | −0,1 / −0,3 | −12,2 / −24,7 (2 / 3) |
| Laute | 15,4 / 10,7 / 2,7 — Spanne bekannte Abweichung (LH1 a) | 2,0 / 2,1 | −10,5 / −43,3 (1 / 3) |
| Oud | 18,5 / 14,3 / 3,0 — bekannte Abweichung (KQ41 a) | 1,5 / −0,7 | −12,2 / 28,1 (2 / 7) |

Gegen S230 (§2, §3): die Harfe ist durch EK1 a gestimmt (Stegkraft schlimmste −20,7 → −2,1 Cent); die Laute nach LK6 a wie im
Messfall S232; die Rechenzeit nach RK1 a / RK2 a (§5). Die Verstimmung des Grundtons an Gitarre, Laute und Oud trägt der Körper — sie
bleibt nach VG1 b; Laute Taste 60 ist die Kopplung an die Deckenmode bei 264 Hz (Konzept §6, Befund zu LH1 a).

**Prüfung am Stufenende (MT1 a, nach der Regel „wer liest das Geänderte“).** Seit dem Bereichslauf S229 änderten sich nur der Kern
`pluckedString` (EK1 a, RK1 a, RK2 a) und der Körper der Laute. Den Kern lesen seine Fälle und der Creator — der enge Filter
`*34k-7*,*InstrumentModels 34d*,*Instrument Quellen*,*Instrument Stimmen*,*Instrument-Creator*,*34k-3*,*VL7 a*,*InstrumentModels 34k*,*InstrumentCore*,*HM2 a*,*RK2 a*`
87 / 87 unter Release-clang und Testing-MSVC; den Körper der Laute `*Loop Body*` (ohne `*KQ18 Drehfeder*,*KQ20*`) 83 / 83 unter beiden.
Kein mitgeliefertes Instrument und kein Loop liest `pluckedString` — keine Stelle blieb ungeprüft, kein weiterer Lauf. 34k-7f ist
erledigt; der volle Lauf gehört nach 34k-11.

## Changelog

| Version | Datum | Änderung |
|---|---|---|
| 1.5.0 | 2026-12-03 | §6 Abschluss: Zielgrößen am heutigen Kern, Prüfung am Stufenende (Session 232) |
| 1.4.0 | 2026-12-03 | §5 RK2 a entschieden und gebaut (Session 232) |
| 1.3.0 | 2026-12-03 | §5 RK1 a entschieden und gebaut, Rechenzeit nachher (Session 232) |
| 1.2.0 | 2026-12-03 | §5 RK1 gemessen: Aufbau, Schleife, Körper und Mitschwingen getrennt, Prüfstand der Modenschleife (Session 232) |
| 1.1.0 | 2026-12-02 | §3 Nachtrag Cembalo und Oud mit Feinzug, §5 EK1 a und VG1 b entschieden (Session 231) |
| 1.0.0 | 2026-12-01 | Erstfassung (Session 230) |
