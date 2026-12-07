# Rechenzeit der Harfe zerlegt (LS3 a, S253)

> **Stand:** 2026-12-07 (Session 253)  
> **Anlass:** Loops mit Harfe warten im Loop-Panel 12–30 s (Spielweisen_Konzept.md §4.2, Befund S253, LS3 a).  
> **Werkzeuge:** Messfall `InstrumentModels RK1 Messfall` (`LUMIVIZ_RK1_MESSUNG`, `test_InstrumentModelsZupfBezug.cpp`), Messfall
> `Loop Start S253` (`LUMIVIZ_START_MESSUNG`, `test_LoopStart.cpp`); Release-clang.

## 1. Wo die Zeit liegt (RK1, ein Thread, CCD2, 3,75 s gehalten, das Kleinere aus zwei Läufen)

| Instrument | Taste | gezupft / mitschwingend / Stegpunkte / Moden | Schleife wie im Programm | ohne Mitschwingen | starrer Steg | halbe Moden |
|---|---|---|---|---|---|---|
| Harfe | 25 | 1 / 0 / 1 / 167 | 3,5 % | 3,7 % | 1,5 % | 2,5 % |
| Harfe | 64 | 1 / 18 / 19 / 167 | **43,9 %** | 2,4 % | 0,6 % | 1,7 % |
| Harfe | 104 | 1 / 0 / 1 / 167 | 2,4 % | 2,4 % | 0,5 % | 1,5 % |
| Gitarre | 40 | 1 / 5 / 6 / 233 | 13,9 % | 4,8 % | 1,1 % | 2,6 % |
| Gitarre | 61 | 1 / 5 / 6 / 233 | 13,6 % | 3,3 % | 0,7 % | 2,1 % |

Prozent der Echtzeit; dazu je Note ein Aufbau von rund 0,12 s (Harfe) bzw. 0,08 s (Gitarre). Die Spalte „halbe Moden“ und
„ohne Mitschwingen“ messen je Fassung ohne Mitschwingen (Spalten des Messfalls).

**Befund:** Die Zeit liegt in der Kopplung der Stegpunkte an die Moden des Körpers. Je Takt projiziert der Modenschritt
(`zupf/ModenSchritt.cpp`) die Moden auf jeden Stegpunkt und die Kraft jedes Punkts zurück auf jede Mode — 2 · D · N
Multiplikationen (D Stegpunkte, N Moden), bei 96 kHz (SU1 a), doppelt genau, ohne FMA (RK2 a: AVX und skalar Bit für Bit
gleich). An Taste 64: 2 · 19 · 167 ≈ 6 300 je Takt. Jede mitschwingende Saite kostet rund 2,3 % der Echtzeit; die Saite
selbst (starrer Steg) 0,6 %. Die Harfe spielt schon mit der kleineren Auswahl (Oktaven, Quinten, Quarten nach PD2 a, 18–20
Saiten).

Ein Harfenton im Loop klingt 16–23 s nach (die mitschwingenden Saiten klingen frei aus, NF1 a) — bei 44 % der Echtzeit
rund 7–10 s Rechnung auf einem freien Kern.

## 2. Zahl der Threads (Messfall Loop Start, `plucked_strings_demo`, ohne Affinität wie die App)

| Threads | teuerster Harfenton | alles fertig (zwei Läufe) | Start nach LS2 a |
|---|---|---|---|
| 8 | 19,6 s | 34,0 / 26,6 s | 21,6 s |
| 15 | 22,9 s | 23,9 / 20,4 s | 20,4 s |
| 31 (heute, `Tonauftrag::rechenThreads`) | 37,2 s | 37,3 / 25,0 s | 25,0 s |

Auf 31 Threads (zwei je Kern, Wärme) braucht derselbe Ton fast doppelt so lange wie auf 15; die Wartezeit hängt am
längsten Ton, nicht an der Summe. Die Läufe streuen mit der Wärme (Taktprobe nicht gefahren).

## 3. Die Schleife zerlegt (Zyklenzähler, vorübergehend, nicht im Code)

Je Takt bei 96 kHz: zwei Bahnen je Saite mit Umlauf-Filter, die Moden vor (Projektion auf jede Richtung), breite Dämpfer
des statistischen Teils, die Matrix des Durchgriffs (Bahnen × Bahnen), die Moden zurück, der Ring. An einem Stegpunkt
wirken zwei Richtungen (senkrecht, parallel): an Taste 64 sind es 38 Bahnen und 38 Richtungen.

| Instrument, Taste | Punkte | % der Echtzeit | Saiten | Moden vor | breite Dämpfer | Matrix | Moden zurück | Ring |
|---|---|---|---|---|---|---|---|---|
| Harfe 45 | 20 | 40,8 | 41,7 % | 21,2 % | 7,4 % | 8,1 % | 18,6 % | 3,1 % |
| Harfe 64 | 19 | 37,9 | 40,9 % | 21,4 % | 7,9 % | 8,4 % | 18,1 % | 3,2 % |
| Gitarre 45 | 6 | 16,7 | 38,5 % | 29,1 % | 6,9 % | 3,8 % | 19,1 % | 2,7 % |
| Gitarre 64 | 6 | 17,9 | 39,3 % | 28,3 % | 6,9 % | 3,7 % | 19,2 % | 2,6 % |

Die Kopplung an die Moden trägt rund 40 %, die Saitenschleifen selbst ebenso viel. Kein einzelner Teil bringt die Harfe in
die Nähe von 4,6 %: das Mitschwingen von 18 Saiten kostet je Saite ihre eigene Schleife und ihre Kopplung.

## 4. Wege, gerechnet (Messfall `InstrumentModels LS3 Messfall`, `LUMIVIZ_LS3_MESSUNG`)

Ton an zwei Hörorten über die genaue Übertragung der Moden, 3,75 s, gegen heute. *Abstand* = Energie des Unterschieds gegen
heute; *Schleife* geschätzt: der Teil der Moden (rund 40 %) mal dem Anteil der Kopplungen, die bleiben — der heutige dichte
Modenschritt überspringt keine Nullen, die Schätzung setzt einen Bau voraus, der es tut.

| Weg | Anteil der Kopplungen | Schleife (Taste 64, heute 33,5 %) | Abstand dB (Tasten 38–76) | Lautheit LU | Nachklang dB |
|---|---|---|---|---|---|
| ohne Mitschwingen (zum Vergleich) | 0 | 2,5 % | −0,7 … −14,7 | −2,4 … +3,3 | −30,6 … +3,6 |
| 2: \|Form\| ≥ 0,01 · größte | 0,64 | ≈ 28,7 % | −82 … −89 | 0,00 | 0,00 |
| 2: \|Form\| ≥ 0,03 · größte | 0,54–0,55 | ≈ 27,4 % | −54 … −76 | 0,00 | ≤ 0,08 |
| 2: \|Form\| ≥ 0,10 · größte | 0,38 | ≈ 25,2 % | −43 … −47 | ≤ 0,01 | ≤ 0,12 |
| 3: mitschwingend bis 1 kHz | 0,16–0,17 | ≈ 22,3 % | −30 … −35 | ≤ 0,08 | ≤ 0,50 |
| 3: mitschwingend bis 2 kHz | 0,32–0,33 | ≈ 24,5 % | −40 … −48 | ≤ 0,02 | ≤ 0,04 |
| 3: mitschwingend bis 4 kHz | 0,73 | ≈ 29,9 % | −52 … −62 | 0,00 | ≤ 0,02 |

**Weg 4** (float mit FMA): der Modenschritt allein mit D 38, N 167 bei 96 kHz in double 17,9 %, in float mit FMA 12,8 % der
Echtzeit (das 1,4-Fache, nicht das Doppelte); Fehler der Bewegung −105 dB über den Ton. Ob float den langen Nachklang
(16–23 s) trägt, sagt die Probe nicht (ihre Pole aus Frequenz und Verlust klingen zu schnell ab); ein Weg ohne Bit für Bit
(RK2 a) und mit neuen Bezügen.

**Weg 1** (Threads, §2): ein Harfenton auf 15 Threads 22,9 s, auf 31 Threads 37,2 s.

Befund: Weg 2 und 3 ändern den Klang um −30 bis −89 dB und sparen höchstens ein Drittel der Schleife; die Harfe bliebe
über 20 % der Echtzeit. Den größten Hebel auf die Wartezeit hat Weg 1, auf die Rechenzeit die Zahl der mitschwingenden
Saiten selbst (PD2 a, eine Frage des Klangs, nicht gerechnet).

## 5. Nachtrag S254: Weg 3 an allen Zupfinstrumenten, gebaut nur an der Harfe (LS3-2-1 a bis LS3-2-3 a)

Derselbe Messfall an Gitarre, Laute, Oud (`LUMIVIZ_LS3_NUR`; Weg 3 dazu mit 3 kHz und mit Saiten im Einklang bzw. in Oktaven an
allen Moden). Am ungünstigsten über die gemessenen Tasten:

| Instrument | Grenze | Abstand dB | Lautheit LU | Nachklang dB |
|---|---|---|---|---|
| Harfe | 2 kHz | −40,1 | 0,00 | 0,04 |
| Oud | 2 kHz | −45,7 | 0,01 | 0,06 |
| Laute | 2 kHz / 3 kHz | −24,7 (Taste 67) / −46,9 | 0,15 / 0,00 | 0,04 / 0,02 |
| Gitarre | 2 / 3 / 4 kHz | −29,1 (Taste 64) / −32,0 / −40,5 | 0,02 / 0,02 / 0,01 | 0,51 / 0,36 / 0,11 |

Nicht der Einklang trägt die Abweichung (an Gitarre 64 schwingt keine Saite im Einklang; Einklang oder Oktaven an allen Moden
ändern Gitarre 64 und Laute 67 nicht), sondern die Moden 2–4 kHz.

Gebaut (S254): `ModenFelder::laenge` (je Zeile vorne, skalar und AVX Bit für Bit, ohne Grenze wie vorher), `Schleife` setzt an
Punkten ohne gezupfte Saite die Formwerte über `Schleifenauftrag::mitschwingenBisHz` null (auch im Durchgriff), Kern-Wert
`sympatheticModesUpTo`. Rechenzeit gemessen (`InstrumentModels LS3-2 Zeit`, `LUMIVIZ_LS3_ZEIT=7`, abwechselnd, ein Thread,
Taktprobe ruhig 1,09–1,25 ms), Median:

| Taste | Grenze | alle Moden | mit Grenze | Ersparnis |
|---|---|---|---|---|
| Harfe 45 | 2 kHz | 38,2 % | 28,4 % | 25,7 % |
| Harfe 64 | 2 kHz | 36,1 % | 26,7 % | 26,0 % |
| Laute 55 / 67 | 3 kHz | 17,9 / 18,1 % | 16,7 / 16,7 % | 6,7 / 7,4 % |
| Oud 45 / 60 | 2 kHz | 19,1 / 19,2 % | 16,2 / 16,5 % | 15,2 / 13,8 % |

Nach dem Kipppunkt von LS3-2 a (unter 20 % → keine Grenze, je Instrument; LS3-2-3 a) trägt nur die Harfe eine Grenze (2 kHz).
Die Bezüge `werte/zupf_mitschwingen.txt` und `werte/zupf_pedale.txt` rechnen mit derselben Grenze (`begrenze` im Bezug S227):
gegen vorher am Hörort ≤ 0,08 LU, Teiltöne am gespielten Punkt ≤ 0,33 dB; an den Punkten der freien Saiten fallen die Bänder
4–20 kHz um bis 45 dB (dort koppelt nur noch der Dämpfer).

Aufgefallen, nicht gerechnet: an der Harfe schwingen Saiten mit Grundton über 2 kHz mit (Tasten 98, 103) — mit der Grenze ohne
Mode des Körpers, aber mit ihrer Saitenschleife.
