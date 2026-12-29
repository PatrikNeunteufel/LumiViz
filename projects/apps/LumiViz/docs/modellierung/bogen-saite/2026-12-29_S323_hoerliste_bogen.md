# Hörliste `bogen_36` (36-10f)

> **Datum:** 2026-12-29 (S323)  
> **Stufe:** 36-10f, Teilplan in `../../audio/Instrumente_IC_Konzept.md` §6b  
> **Stand:** geschrieben und geprüft, nicht gehört

## 1 Inhalt

115 Klänge, 88 Punkte (davon 27 Paare gegen Aufnahmen), alle bei −23 LUFS, gerechnet über Planung und Rechenkern aus den mitgelieferten Dateien.

| Teil | Klänge des Modells | Aufnahmen dagegen |
|---|---|---|
| Violine, Viola, Cello: drei Lagen in pp, mf, ff, keine leeren Saiten | 27 | 15: mittlere Lage in allen Stärken, die äußeren in mf (TinySOL) |
| ihre elf Spielweisen: Pizzicato, Spiccato, Tremolo, Legato, Slide, *Tasto*, *Ponticello*, Dämpfer, Col legno, Vibrato, Doppelgriff | 33 | 3: Pizzicato, Spiccato, Tremolo der Violine (VSCO 2 CE) |
| Gruppen: pp und ff, dazu Pizzicato, Spiccato, Tremolo, Legato, *Ponticello*, Dämpfer, geteilter Akkord | 27 | 9: Pizzicato, Spiccato, Tremolo je Gruppe (VSCO 2 CE) |
| `bowed_strings_demo` | 1 | — |

**Lizenzen:** TinySOL 6.0 steht unter CC BY 4.0 (Nennung in der Liste), VSCO 2 CE unter CC0. TU-Note fehlt, weil CC BY-ND keine Bearbeitung erlaubt. Die Klänge liegen
am Hörort, nicht im Repo. Die Dateinamen von VSCO zählen meist eine Oktave zu tief, das Pizzicato der Solovioline nicht; die Tonhöhe jeder gewählten Aufnahme ist gemessen.

**Kontrabass:** eigene Liste `bogen_36_kontrabass` (36 Klänge, 29 Punkte) nur am Hörort und im Archiv, nicht im Repo (BO16 a). Sie entsteht mit `LUMIVIZ_LOCAL_INSTRUMENTS=1`.

Geschrieben wird beides vom Fall `Loop bow 36-10f*` (`test_LoopBowListening.cpp`) mit `LUMIVIZ_36_10F_WAV` und `LUMIVIZ_36_10F_RECORDINGS`, in rund 80 s.
`Hoertest.exe --liste-pruefen`: 0 Fehler, 0 Hinweise an beiden Listen.

## 2 Befunde beim Nachmessen

Gemessen an den geschriebenen Dateien, nichts am Kern geändert.

**Das Tremolo klingt zu tief.** Median der Tonhöhe in Fenstern von 30 bis 40 ms (Autokorrelation), dieselbe Messung an Modell und Aufnahme:

| Klang | Abweichung | 10 bis 90 % |
|---|---|---|
| Violine C5, Modell | −28 Cent | −74 bis −19 |
| Violine C5, Aufnahme VSCO | −0,3 Cent | −5 bis +4 |
| Viola F4, Modell | −13 Cent | −30 bis +2 |
| Cello F3, Modell | −37 Cent | −56 bis −15 |
| Celli C4, Modell | −24 Cent | −35 bis −15 |
| Violine C5, gewöhnlicher Strich, Modell | −0,3 Cent | −10 bis +9 |

Gemessen ist je ein Ton in mf. Ursache, Abhilfe (BO48 a, gebaut; die Klänge der Liste sind neu geschrieben) und die Werte danach: [Bericht zur Tonhöhe des Tremolos](2026-12-29_S323_tremolo_tonhoehe.md).

***Tasto* und *Ponticello* ändern an zwei der drei Töne wenig.** Anteile der Energie in dB, 0,35 bis 0,85 s nach Beginn der Datei:

| Klang | 2 bis 4 kHz, gewöhnlich / *Tasto* / *Ponticello* | 4 bis 8 kHz |
|---|---|---|
| Violine C5 | −15,1 / −11,5 / −3,7 | −29,3 / −27,8 / −3,3 |
| Viola F4 | −11,2 / −10,8 / −12,7 | −25,8 / −26,0 / −23,3 |
| Cello F3 | −7,4 / −8,8 / −7,2 | −21,1 / −24,0 / −18,5 |

An den Cellisten gewinnt *Ponticello* dort 10 und 12 dB ([Bericht S321](2026-12-28_S321_tasto_ponticello.md) §3), am Kern im Median aller Töne 6,5 und 8,4 dB (Cello). Die zwei Töne der
Liste, zugleich die der Loops, liegen also darunter. Der gewöhnliche Strich ist hier an der Viola der erste Ton des Legatos und am Cello der Ton mit starkem Vibrato.
