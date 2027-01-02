# Klasse 9, Luftstrahl: Anblasgeräusch, Mundtöne und Schwankung (38-6)

> **Sitzung:** S331 (2027-01-01), Opus 5.6; Schritt 38-6 des Teilplans 38.  
> **Stand:** gerechnet als Probe; FL27 a bis FL29 a entschieden (§7).  
> **Davor:** [Labialpfeife und Shakuhachi](2027-01-01_S330_pfeife_shakuhachi.md) (38-5), [Zielgrößen](2027-01-01_S327_zielgroessen.md) (38-1).  
> **Gebaut:** nichts in den Bibliotheken; alles steht in den Proben (§8).

## Ergebnis

- **Geräusch:** Eine Kraft am Labium, die mit ½ρU² und der Fläche des Strahls wächst, trifft Quer-, Alt- und Blockflöte in allen Oktaven auf höchstens
  5 dB (Schranke 8 dB). Je Instrument genügt **ein** Wert für alle Stärken.
- **Mundtöne:** Sie entstehen im Strahlmodell von selbst, sobald der Druck ansteigt. Der Oszillator der Vorlage (0,3 · U/W, halb physikalisch) entfällt.
- **Schwankung:** Die Querflöte hält die Schranke (Faktor 2) in allen Bändern. An der Blockflöte bewegt der Druck fast nur die Tonhöhe; ihr gemessener
  Pegelgang braucht einen eigenen Vorgang.
- **Druckanstieg:** 10 ms wie bisher lassen tiefe Töne der Querflöte im ff überblasen, sobald Geräusch oder Schwankung dazukommt. Mit 100 ms, höchstens
  70 Perioden, halten sie, und der Ansatz klingt zusammengesetzt wie in den Aufnahmen.
- **Nicht getroffen:** das Geräusch der Renaissance-Orgel über 1 kHz und unter 1 kHz (bis +22 und −14 dB). Am zweiten Orgelregister der Sammlung liegt die Pfeife höchstens 8 dB daneben.

## 1. Messen

Modelltöne werden als WAV geschrieben (Druck in 1 m, mit der Abstrahlung der Griffe) und laufen durch dasselbe Programm wie die Aufnahmen
(`2026-12-30_S326_atem.cpp`, Zielgrößen §8). TinySOL, Iowa und VCSL wurden neu gemessen. Für den Ansatz ist ein zweites Programm neu
(`2027-01-01_S331_ansatz.cpp`), wieder gleich für beide Seiten.

Der erweiterte Zeitschritt ist ohne die neuen Teile derselbe wie der des Prüfstands: größter Unterschied 3 · 10⁻¹² des Tons, an vier Instrumenten geprüft.

## 2. Geräusch

Quelle ist ein Dipol am Labium (Verge und Hirschberg 1995, Bericht ls22). Im Zeitschritt ist das ein Drucksprung über dem Mund:

p = κ · (S_Strahl / S_Mund) · ½ρU² · ξ, ξ durch ein Bandfilter mit der Mitte k · U/W und der Güte q.

S_Strahl ist die Öffnung der Lippen oder des Spalts, W der Weg bis zum Labium. Gesucht über k und q an allen Tasten:

| | k | q | κ pp / mf / ff | Restfehler der Form |
|---|---|---|---|---|
| Querflöte | 0,16 | 0,2 | 0,026 / 0,031 / 0,030 | 3,1 dB |
| Altflöte | 0,16 | 0,2 | 0,047 / 0,056 / 0,056 | 2,9 dB |
| Blockflöte | 0,16 | 0,2 | 0,044 | 3,7 dB |

Der bloße Faktor vor ½ρU² wächst vom pp zum ff auf das Drei- bis Vierfache. Mit der Fläche des Strahls bleibt davon höchstens ein Fünftel übrig. Das passt zu
FL19 a: Die Öffnung der Lippen trägt die Stärke, also auch die Kraft am Labium.

Mit der Bandmitte an der Dicke des Strahls (k · U/h) ist die Form an der Querflöte gleich gut, an der Altflöte fehlen im ff bei 8 kHz 9 dB. Deshalb U/W.

Abstand zum Mittel der Sammlungen mit den gewählten Werten, in dB:

| | κ | 250 | 500 | 1k | 2k | 4k | 8k |
|---|---|---|---|---|---|---|---|
| Querflöte pp | 0,029 | −5 | −1 | +4 | +4 | +2 | 0 |
| Querflöte mf | 0,029 | −3 | −1 | +1 | 0 | 0 | −1 |
| Querflöte ff | 0,029 | −3 | −2 | +1 | +2 | +1 | −2 |
| Altflöte pp | 0,053 | −5 | +4 | +4 | −2 | +4 | +2 |
| Altflöte mf | 0,053 | −2 | +3 | +1 | −1 | +1 | −4 |
| Altflöte ff | 0,053 | −2 | +2 | +2 | 0 | +1 | −5 |
| Blockflöte | 0,042 | −5 | −2 | +1 | 0 | 0 | +5 |
| Shakuhachi mf (7 Töne UNSW, tiefe Lage) | 0,15 | +3 | +2 | +4 | +5 | −3 | −2 |

**Labialpfeife** (k 0,1, q 1, κ 0,065): Die beiden Orgelregister der Sammlung widersprechen sich, bei 4 kHz um 14 dB. Gegen das ruhige Manual liegt das
Modell bei 250 Hz bis 4 kHz um −3 / −8 / −2 / +6 / −3 dB. Gegen die Renaissance-Orgel sind es −14 / −11 / −6 / +7 / +11 und +22 dB bei 8 kHz. Deren Geräusch fällt
über 1 kHz um 12 bis 15 dB je Oktave, und dieser Abfall kommt vermutlich nicht allein vom Labium (Raum, Abstand des Mikrofons); belegt ist das nicht.

## 3. Schwankung

Zwei langsame Vorgänge wie an den Rohrblättern (Ecke 1 Hz, dahinter Tiefpass 10 Hz): einer auf der Stärke, einer auf der Tonhöhe über die Luftmasse im Mund.
Verhältnis zum Mittel der Sammlungen ohne Vibrato:

| | gesetzt | Cent 0–2 / 2–8 / 8–20 Hz | dB 0–2 / 2–8 / 8–20 Hz |
|---|---|---|---|
| Querflöte pp | Stärke 0,105, 2,0 Cent | 1,04 / 1,17 / 0,75 | 1,37 / 1,28 / 0,93 |
| Querflöte mf | Stärke 0,08, 2,3 Cent | 1,07 / 1,37 / 0,66 | 1,25 / 1,84 / 0,95 |
| Querflöte ff | Stärke 0,08, 2,3 Cent | 1,19 / 1,14 / 0,64 | 0,94 / 1,36 / 0,87 |
| Altflöte pp / mf / ff | wie Querflöte | 0,83 / 0,67 / 0,66 (nur 0–2 Hz) | 0,75 / 0,71 / 0,48 (nur 0–2 Hz) |
| Shakuhachi mf | Stärke 0,14, 4 Cent | 0,69 / 0,92 / 0,90 | 0,83 / 1,08 / 0,86 |

- **Altflöte:** Alle Aufnahmen haben Vibrato, über 2 Hz gibt es kein Ziel. Die Werte sind von der Querflöte übertragen. Im ff liegt der Pegelgang mit 0,48 knapp
  unter der Schranke.
- **Shakuhachi:** an sieben Tönen einer Quelle gestellt, also eine schwache Grundlage.
- **Blockflöte:** Der Druck ändert die Tonhöhe um 40 Cent und den Pegel nur um 1,8 dB je Einheit von ln P. Die Aufnahmen zeigen ohne Vibrato 2,4 Cent und
  zugleich 0,8 dB. Ein Druck kann nicht beides liefern (FL28). Das Mittel der Sammlung mischt zwölf Töne mit und zwölf ohne Vibrato; verglichen wird in FL28 mit denen ohne.
- **Labialpfeife:** Winddruck ±1,2 %. Die Tonhöhe trifft in den Bändern bis 8 Hz (1,26 / 0,85), darüber 0,46; der Pegelgang bleibt mit 0,04 dB unter den gemessenen 0,08 bis 0,35 dB.

## 4. Ansatz und Mundtöne

Gemessen wird der Anteil neben den Teiltönen, wenn der Ton 20, 10 und 3 dB unter seinem gehaltenen Pegel liegt, dazu seine Spitze gegen den gehaltenen Ton.
Querflöte, Mediane in dB, Modell mit 100 ms und höchstens 70 Perioden gegen Iowa ohne Vibrato:

| Register, Stärke | Modell 20 / 10 / 3 | Iowa 20 / 10 / 3 | Spitze Modell / Iowa |
|---|---|---|---|
| 1, mf | −16 / −22 / −25 | −13 / −20 / −23 | −27 / −25 |
| 1, ff | −14 / −19 / −22 | −12 / −19 / −22 | −24 / −24 |
| 2, mf | −11 / −15 / −17 | −11 / −17 / −23 | −19 / −22 |
| 2, ff | −12 / −16 / −20 | −9 / −13 / −18 | −22 / −18 |
| 3, mf | −6 / −13 / −22 | −6 / −15 / −21 | −21 / −22 |
| 3, ff | −3 / −10 / −19 | −8 / −15 / −20 | −17 / −21 |

Ohne Geräusch fällt der Anteil beim Durchgang durch −20 dB auf −18 bis −27 dB, 8 bis 21 dB unter die Werte mit Geräusch. Mit Geräusch spricht
der Ton auch früher an (mf bei 40 ms Anstieg: Median 78 statt 92 ms). Ein Zusatz für die Mundtöne ist nicht nötig. Die Altflöte verhält sich ebenso; im dritten Register liegt ihre Spitze im Modell 5 bis 11 dB höher als in den Aufnahmen.

**Druckanstieg.** Töne im Register und Ansprache in 150 ms, mit Geräusch und Schwankung:

| Querflöte | 10 ms (2 Saaten) | 40 ms (2 Saaten) | 100 ms, höchstens 70 Perioden (4 Saaten) |
|---|---|---|---|
| pp | 72 von 74, 59 % | 72 von 74, 68 % | 145 von 148, 69 % |
| mf | 71 von 74, 95 % | 73 von 74, 96 % | 148 von 148, 98 % |
| ff | 67 von 74, 91 % | 69 von 74, 91 % | 148 von 148, 99 % |

Ohne Störung hält der Prüfstand mit 40 und 80 ms in mf und ff alle Tasten. Im ff sind also zwei Zustände möglich, und eine kleine Störung entscheidet am Anfang. Feste 100 ms
im dritten Register sind zu lang: H2 steht dann beim Einschwingen 20 dB zu hoch (Iowa 3 dB). Daher die Grenze in Perioden. 35, 50 und 70 Perioden halten die Register gleich gut; im
zweiten Register trifft 70 die Aufnahmen am besten. Ein Druckstoß am Anfang (Zunge, 50 % mehr Druck, Abfall in 30 ms) lässt im zweiten Register die meisten Töne umkippen und scheidet aus.

## 5. Gegenproben mit dem ganzen Satz

| | Töne im Register | Ansprache in 150 ms (FL13: 85 % in mf und ff) |
|---|---|---|
| Querflöte mf / ff | 148 / 148, 148 / 148 | 98 %, 99 % |
| Querflöte pp | 145 / 148 (Tasten 77, 80, 82 mit einzelnen Saaten) | 69 %, nur berichtet |
| Altflöte mf / ff | 111 / 111, 110 / 111 (Taste 88) | 91 %, 89 % |
| Altflöte pp | 111 / 111 | 48 %, nur berichtet |
| Blockflöte | 108 / 108 | 100 % |
| Labialpfeife | 122 / 122 | 75 %, tief langsamer wie in 38-5 |
| Shakuhachi mf / ff | 72 / 75, 73 / 75 (Taste 85) | 65 %, 91 %; ohne den Satz 76 %, 84 % |
| Shakuhachi pp | 66 / 75 (Tasten 83 bis 86); ohne den Satz 21 / 25 | 41 %, nur berichtet |

- Zwischen den Stärken kippt an der Querflöte je Stärke ein Ton von 148 (80 zwischen pp und mf, 61 zwischen mf und ff).
- Taste 85 der Shakuhachi (im pp 83 bis 86) fällt auch ohne Geräusch und Schwankung durch: Die Prüfung verlangt hier mehr Abstand zum Geräusch als in S330 und hört kürzer.
- Die Shakuhachi verfehlt FL13 im mf schon ohne den Satz, mit ihm um weitere 11 Prozentpunkte (mit höchstens 50 Perioden 69 %).
- Bei 48 kHz hält die Querflöte mf und ff alle 148 Töne (feste 100 ms, mit Geräusch, ohne Schwankung).
- Die Blockflöte rechnet mit einem Druck in ihrem Fenster (§1 im Bericht zu 38-5); die Drücke der lokalen Stimmtabelle liegen bei den tiefen Tönen darüber.

## 6. Für 38-7

- Der Stimmer muss ff je Taste **mit** Geräusch und Schwankung suchen, mit mehreren Saaten. Dasselbe gilt für das pp der Querflöte von 77 bis 83.
- Geräusch und Schwankung bekommen eine Saat je Vorkommen wie an Blech und Rohrblatt.
- Die Rechenzeit ist nicht gemessen. Während des Druckanstiegs braucht der Kern den Strahl zu mehreren Geschwindigkeiten (in der Probe 32 Filter je Ton).

## 7. Entscheide

✅ **FL27 a, FL28 a, FL29 a** (Patrik S331, 2027-01-01).

- **FL27 a** Geräusch: κ steht je Instrument (Querflöte 0,029, Altflöte 0,053, Blockflöte 0,042, Labialpfeife 0,065, Shakuhachi 0,15), ein Wert für alle
  Stärken. Das Geräusch der Renaissance-Orgel ist eine bekannte Abweichung. Verworfen: b (0,045 für alle; der Shakuhachi fehlen dann bei 4 und 8 kHz 12 bis
  13 dB). Kippt an der Shakuhachi, sobald es bessere Aufnahmen gibt.
- **FL28 a** Blockflöte: Der Druck schwankt um 8 %, ein zweiter, unabhängiger Vorgang bewegt den Pegel um 0,85 dB. Verworfen: b (nur der Druck; Pegelgang 0,2
  der Messung), c (Druck 30 %; Tonhöhe das Vierfache, 103 von 108 Tönen im Register). Kippt auf b, wenn andere Aufnahmen den Pegelgang nicht zeigen.
- **FL29 a** (geändert mit FL45 a, [Tonbeginn](2027-01-02_S331_tonbeginn.md)) Druckanstieg: an Quer-, Altflöte und Shakuhachi 100 ms, höchstens 70 Perioden; Blockflöte und Labialpfeife 40 ms. Verworfen: b (40 ms überall), c
  (10 ms, ff gesenkt). Kippt auf b, wenn der Ansatz in der Hörprobe zu weich wirkt.

## 8. Proben

- `proben/2027-01-01_S331_atem_floeten.cpp`: Geräusch, Schwankung und Druckanstieg auf dem Prüfstand (`same`, `render`, `register`).
- `proben/2027-01-01_S331_ansatz.cpp` mit `…_ansatz_bau.bat` und `…_ansatz_auswerten.py`: Ansatz an Aufnahmen und Modelltönen.
- `proben/2027-01-01_S331_atem_anpassen.py`: Suche und Vergleich gegen die Sammlungen.
- Die Werte je Taste der Querflöten und der Shakuhachi und die Maße der Blockflöte liegen lokal.
