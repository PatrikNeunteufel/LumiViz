# Bericht 34m-10g-3: die Lippe mit zwei Schwingungen in den Instrumenten, Rechenfassung 4 (Klasse 7)

> **Sitzung:** LumiViz_Session293 (2026-12-19 / 20), Opus 5.5, gestartet von S285  
> **Auftrag:** Teilschritt 34m-10g-3 (Konzept §6): die entschiedenen Werte in Tafel und Vorlagen, Posaune, Trompete und Alphorn
> schreiben, stimmen und prüfen  
> **Entscheide davor:** LF1 a, LF2 a (S287), LW1 a (S289), BF1 a, BF2 a (S290), NG1 a, NG2 a (S292)  
> **Proben:** `proben/2026-12-19_S293_alphorn_laenge_*`, `proben/2026-12-20_S293_streuung_messung.md`,
> `proben/2026-12-20_S293_balance_stuecke.py`  
> **Stand:** gebaut; LL1 a und LL2 a entschieden (Patrik 2026-12-20, §8)

## 1. Ergebnis in Kürze

1. **Alle drei Instrumente spielen mit der neuen Lippe**, ein Satz Werte für alle drei, jeder Wert mit Quelle und Belegkraft.
2. **Das Alphorn ist 3,400 m lang** (vorher 3,422) und spielt die Naturtöne 2–18. Seine Lautheit über den Umfang liegt erstmals
   unter der Grenze: 15,9 LU statt 27,0 (Grenze 22).
3. **Die Schwankung im Ton musste neu gestellt werden.** Die neue Lippe gibt ihr Zittern nur zum Teil an den Ton weiter; mit den
   alten Werten schwankte er an Trompete und Posaune nur halb so stark wie in den Aufnahmen.
4. **Kein Ton kippt** in den Stücken (Kühreihen 730, Guilmant 536, Arban 720 gemessene Töne).
5. **Die Balance der ganzen Stücke** hat sich um 1,6–2,1 dB verschoben und ist nachgestellt.

## 2. Quellen am Seitenbild gegengelesen

- **Newton 2009** (S. 109–119): die Zahlen aus der Herleitung S291 §4 stimmen. In die Tafel geht nur die Richtung ein (zweite
  Schwingung an tiefen Lippen schwächer), kein Wert.
- **Boutin u. a. 2015** (S. 1201, 1203, 1205): mittlerer Fluss 140–250 mL/s, Lippe geschlossen 10 % (B♭2) und 6 % (F4) stimmen.
  **Zu berichtigen ist der Zusammenhang in LQ2 a:** der Druck von 1,4 kPa gehört zu *einem* Spieler (Abb. 6), der Bereich des Flusses
  zu allen Versuchen, und „seven subjects“ auf S. 1203 beschreibt, welche Lippe vorausläuft. Der Vergleichswert 0,14–0,25 l/s
  bleibt, die Angabe „sieben Spieler bei 1,4 kPa“ nicht.

## 3. Was in der Tafel steht

| Größe | Wert | Beleg | Belegkraft |
|---|---|---|---|
| Luft der gespielten Bohrung | trocken 26,85 °C | Harrison-Harsley 2018 Tab. 2.4, Boutin u. a. 2013 (LF1 a) | Quelle |
| Masse und Ruhespalt der Lippe | 16,7 kg/m², 0,49 mm bei 210 Hz | Cullen u. a. 2000 Tab. B (LW1 a) | Quelle (künstliche Lippen) |
| … ihr Gang über der Lippenfrequenz | ∝ f^(−0,6) | gerechnet an Gilbert 2018 und Doc 2023 | Rechnung |
| Güte, zweite Schwingung | 9,5; a₂ 1,1, f₂/f₁ 1,18, Q₂ 11,4 | Cullen u. a. 2000 Tab. B | Quelle |
| Gesetz für a₂ | 155 Hz, Exponent 2, höchstens 1,1, Rundung 3 | angepasst (NG1 a) | Rechnung |
| höchster Blasdruck | 25 kPa | Fletcher & Tarnopolsky 1999 S. 875 (BF2 a) | Quelle |
| Zug der Posaune beim Stimmen | 2 %, 30 Cent | angepasst (NG2 a) | Rechnung |
| Stimmzug der Trompete | 21 mm | Harrison-Harsley 2018 Abb. 4.16 (LF2 a) | Quelle |

## 4. Länge des Alphorns (LF2 a)

Kriterium: im mf liegt der Ton in der Mitte des Bereichs, in dem die Lippe klingt (Naturtöne 4–12, Median), in der Spanne der
Hersteller 3,40–3,47 m, der zweite Naturton erreichbar.

| Länge | Ton zur Mitte | ±10 Cent pp / mf / ff | 2. Naturton: Lippe trägt bis | Resonanz zum Ziel (Median) |
|---|---|---|---|---|
| **3,400 m** | **0 Cent** | **17 / 17 / 17** | **+7 Cent** | +9 |
| 3,407 m | −5,5 | 17 / 17 / 17 | +34 | +5 |
| 3,422 m (bis S292) | −16,5 | 17 / 17 / 17 | −5 | −3 |
| 3,437 m | −20 | 16 / 16 / 16 | −11 | −10 |

Bekannt: an den Naturtönen 14–16 liegt der Ton am unteren Rand des Bereichs (25–50 Cent Lippe bis zum nächsten Naturton).

## 5. Schwankung und Streuung

- **Schwankung** (34m-10d, dieselben Aufnahmen und dieselbe Messkette wie S279), Tonhöhe in Cent / Pegel in dB:

| | Aufnahme | alte Werte, neue Lippe | neu gestellt |
|---|---|---|---|
| Trompete pp | 2,75 / 0,72 | 1,95 / 0,30 | 2,78 / 0,57 |
| Trompete mf | 2,09 / 0,46 | 0,94 / 0,29 | 2,06 / 0,44 |
| Trompete ff | 2,69 … 3,08 / 0,34 … 0,47 | 1,17 / 0,33 | 2,78 / 0,48 |
| Posaune pp | 2,69 / 0,86 | 2,00 / 0,48 | 2,60 / 0,85 |
| Posaune mf | 1,96 / 0,71 | 1,44 / 0,35 | 2,16 / 0,67 |
| Posaune ff | 1,34 … 2,60 / 0,23 … 0,81 | 1,22 / 0,18 | 2,13 / 0,28 |
| Alphorn pp (Naturhorn) | 2,31 / 0,65 | 1,89 / 0,64 | 2,16 / 0,64 |
| Alphorn mf | 2,29 / 0,54 | 2,07 / 0,29 | 2,11 / 0,40 |
| Alphorn ff | 2,27 / 0,43 | 2,73 / 0,32 | 2,16 / 0,40 |

  Das Atemgeräusch ist nicht neu gestellt; es liegt bis 5 dB unter den Aufnahmen (Grenze 8 dB).
- **Streuung der Intonation** (ST1-2 a): im 0,8- bis 1,25-Fachen des Ziels 48 von 62 Proben (S282: 54 von 64); kein Versatz über 50 Cent
  nötig (S282: 6). Größter Ausreißer Alphorn 80 (2,3-fach), 79 (0,25-fach) — der 17. und 18. Naturton am Rand des Blasdrucks.

## 6. Bekannte Abweichungen mit Wert

- **Neben den Teiltönen über −40 dB** (`blech_periodisch.txt`): Alphorn 61 pp −39,1, 74 ff und 76 ff −37,5 dB; 83 mf entfällt.
- **Pegel des Kerns gegen die Übertragung:** Posaune bis 0,75, Trompete bis 1,20 dB am höchsten Teilton unter 6 kHz — die
  bekannte Dämpfung der Hülle (J98), bei 5,6 kHz rechnerisch 1,2 dB je Umlauf.
- **Trompete B♭3** beim 1,32-Fachen von Docs Schwelle (NG1 a).
- **Dämpfer der Posaune:** im Median 1,6–8,3 dB leiser als offen; einzelne Töne sprechen nicht an (Straight B♭4 im pp, Cup B♭3 im pp,
  Harmon F3 im pp und mf). Gestimmt wird ohne Dämpfer; die Werte der Dämpfer sind offen (IC). Ob das mit der alten Lippe
  schon so war, ist nicht geprüft. `brass_demo` klingt an jedem gedämpften Ton.

## 7. Loops

- `alphorn.lvloop` war der einzige Loop mit einer entfallenden Taste (eine Note auf 83); zwei Noten seines Laufs sind neu.
- Solo gegen Begleitung (Median / 10 % / 90 %): Guilmant +1,7 / −5,5 / +7,0 statt +3,8 / −3,5 / +11,0 (GL1 a) → Posaune +16 statt
  +14 dB; Kühreihen +5,8 / +4,8 / +9,1 statt +4,2 / +1,7 / +8,3 (KH3 a) → Alphorn +10 statt +12 dB; Arban +3,7 / −5,4 / +7,6 statt
  +4,3 / −4,4 / +8,6 (AR4 a), unverändert.

## 8. Vorlage (S293)

✅ **Entschieden (Patrik 2026-12-20, „alle nach Empfehlung“): LL1 a, LL2 a.** Eingetragen in S294 im Konzept §6.

### LL1 — Was eine Zahl auf der Linie *lip* bedeutet

**Ort:** Instrument-Editor, Spur *lip* am Blech (AT3-1 a); Handbuch „Spuren über der Zeit“.

**Heutiger Wortlaut:** „**lip** ist die Lippe in Cent gegen ihre gestimmte Frequenz (Vorgabe 0, ±1200 um eine Mittellinie).“

**Problem:** −100 auf der Linie senkt den Ton nicht um 100 Cent, sondern um rund 20–50. Weiter weg springt er auf den nächsten
Naturton. Wer „Cent“ liest, erwartet Cent am Ton.

- **a (Empfehlung): die Zahl bleibt die Lippe.** „**lip** ist die Lippe in Cent gegen ihre gestimmte Frequenz. Der Ton folgt ihr nur
  zum Teil; weiter weg springt er auf den nächsten Naturton.“ Das Handbuch nennt die Zahlen (1.212.0). Alle Loops bleiben gültig.
- **b: die Zahl wird der gespielte Ton.** „**lip** ist die Änderung der gespielten Tonhöhe in Cent, so weit die Lippe trägt.“ Der
  Kern rechnet über den gestimmten Anteil um (0,24–1,7 an der Posaune, 0,23–1,0 an der Trompete, 0,27–2,7 am Alphorn) und
  begrenzt an der Reichweite.

| | a | b |
|---|---|---|
| −100 an B♭3 der Posaune | Ton −26 Cent | Ton −100 Cent |
| größte Wirkung nach oben in der Höhe (Posaune ab 66) | +17 … +28 Cent, dann Sprung | dieselben, dann Anschlag |
| Wechsel auf einen anderen Naturton über *lip* | geht | geht nicht |
| gilt bei jeder Stärke | ja | nur bei mf genau (Anteil im ff 0,7- bis 2-mal so groß) |
| bestehende Loops mit *lip* (`Alphorn_PN_edit_lip_F4`, `trumpet_experiment`) | unverändert | klingen anders |

*Warum die Empfehlung:* Den Ausschlag gibt, dass a genau das steuert, was ein Spieler mit der Lippe tut, samt dem Sprung auf den
nächsten Naturton — den braucht die Lippenbindung in 34m-10h. Für b spricht die Erwartung an das Wort Cent; das wiegt weniger,
weil für eine genaue Tonhöhe schon *Pitch* da ist und b ein Versprechen gibt, das nur bei mittlerer Stärke und in einem
engen Bereich hält. Die Empfehlung kippt zu b, wenn *lip* im Alltag nur zum Nachstimmen gebraucht wird und 34m-10h die Bindung
ohne die Linie löst.

### LL2 — Wie weit der Pegel der hohen Teiltöne abweichen darf

**Ort:** Test „34m-7b Kern gegen die Analyse“; SS1-1 a (S277).

**Heutiger Wortlaut (SS1-1 a):** Pegel der Trompete gegen die lineare Analyse bis 1,0 dB als bekannte Abweichung, Posaune und
Alphorn bis 0,6 dB.

**Problem:** Mit der neuen Lippe sind es 1,20 dB an der Trompete und 0,75 dB an der Posaune, jeweils am höchsten Teilton unter
6 kHz. Die Ursache ist dieselbe (J98): die Rechnung der Stoßfront dämpft je Umlauf mit cos²(πf/f_s).

- **a (Empfehlung): die Grenze folgt der Ursache.** „An Posaune und Trompete höchstens die Dämpfung eines Umlaufs bei 6 kHz, 1,4 dB; am
  Alphorn 0,6 dB.“ So steht es im Test.
- **b: die Dämpfung ausgleichen.** „Die Filter der Schleife heben die Höhen um 1 / cos²(πf/f_s) an, Grenze wieder 0,6 dB.“ Rechenfassung 5,
  alle drei Instrumente neu stimmen. Nicht gerechnet: ob die Schleife dabei passiv bleibt und der Dauerton periodisch
  (Wächter 34m-K1, vor S277 62 Fälle über der Grenze).

*Warum die Empfehlung:* Den Ausschlag gibt, dass die Abweichung erklärt und begrenzt ist und 0,8 dB erst ab rund 4,9 kHz erreicht. Für b
spricht, dass es den Fehler behebt statt ihn zu dulden; es ist der sauberere Weg, sobald die Schleife ohnehin wieder angefasst
wird, greift aber in den Teil ein, der die Nebentöne aus Befund K1 beseitigt hat. Die Empfehlung kippt zu b, wenn der Hörtest das
Blech im ff zu dumpf findet.

**Programmläufe nach dem Entscheid:** für a / a keine. LL1 b: ein enger Satz je Compiler (gemessen 7–10 min). LL2 b: Bezug und
Stimmen (gemessen 10 min je Durchgang, mehrere sind zu erwarten), danach alle abhängigen Dateien (rund 30–40 min).
