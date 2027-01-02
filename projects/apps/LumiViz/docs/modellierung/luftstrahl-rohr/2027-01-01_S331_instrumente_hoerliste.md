# Klasse 9, Luftstrahl: vier Instrumente, Loops und Hörliste (38-9)

> **Sitzung:** S331 (2027-01-01 bis 2027-01-02), Opus 5.6; Stufe 38-9 ([Konzept §6b](../../audio/Instrumente_IC_Konzept.md)).  
> **Stand:** gebaut und gemessen, nicht gehört. Entschieden: FL39 a bis FL42 a (Namen, Umfang der Lieferung).  
> **Code:** vier `.lvinst`, `loop/MidiLoop`, `loop/MidiExport`; `asset/loop/make_modelled_loops.py`, `make_flute_loops.py`; Tests `*38-9*`.

## 1. Die Instrumente

Die Dateien entstehen aus den Vorlagen des Kerns `jetPipe` und den gestimmten Kurven (`werte/jet_pipe.txt`). Der Fall „Loop jet pipe 38-9“ vergleicht sie damit und schreibt sie mit
`LUMIVIZ_JET_PIPE_INSTRUMENTS_WRITE=1` neu; danach laufen `instrument_catalog.py` und `make_instrument_credits.py`.

| Datei | Umfang | gemessen bei Pegel 1 (LUFS) | Pegel | Spanne der Lautheit über den Umfang (LU) | Grenze |
|---|---|---|---|---|---|
| `flute` | C4–C7 | −6,9 | 0,4754 | 22,6 | 30 (FL10 a) |
| `alto_flute` | G3–G6 | −5,6 | 0,4079 | 21,1 | 30 (FL10 a) |
| `shakuhachi` | D4–D6 | −6,9 | 0,4726 | 14,5 | 15 |
| `pipe_organ` | C2–C7 | −4,7 | 0,3669 | 7,6 | 15 |

Die Zahlen gelten seit 38-9a (S331). Gemessen wird wie überall mit 0,5 s; vorher brauchten Shakuhachi und Orgel längere Messtöne.

Die früheren Klänge heißen `synth_flute`, `sampled_alto_flute` und `sampled_shakuhachi` (FL40 a). Alle drei Klänge und alle Loops, die sie nutzen, geben dieselben Zahlen wie vorher
(`loop_werte.txt`). Patriks fünf lokale Loops sind nachgezogen; die Fassung davor liegt unter `E:\archive\LumiViz\entfernt\S331_38-9_loops_vor_umbenennung`.

**Quellen:** TinySOL hat keine Altflöte; ihr Klangziel nennt seit 38-9 nur noch Iowa. Die Blockflöte ist nicht dabei (FL42 a).

## 2. MIDI

*Flute* → `flute`, *Shakuhachi* → `shakuhachi`, *Church Organ* → `pipe_organ`. Hat eine Stimme Noten außerhalb der gerechneten Griffe, bekommt sie `synth_flute`, `sampled_shakuhachi` oder `organ`.
*Piccolo*, *Recorder*, *Pan Flute* und *Whistle* spielen mit `synth_flute`, *Blown Bottle* und *Ocarina* mit `sampled_alto_flute`.

## 3. Loops

- Je Flöte ein Loop der Nuancen mit zwölf Spielweisen von je einem halben Takt, an der Orgel vier; jede ändert den Ton messbar (Fall „Modelled loops 38-9“).
- `flutes_demo.lvloop`: acht Takte, 72 bpm, d-Moll; erst Quer- und Altflöte, dann die Shakuhachi, darunter die Orgel mit Schweller und Tremulant. Eigene Komposition.

Alle fünf Loops stehen auf Lautstärke 1; der höchste erreicht rund −8,5 dBFS.

## 4. Hörliste `luftstrahl_38`

79 Klänge, 63 Punkte, alle bei −23 LUFS: je Flöte drei Lagen in pp, mf und ff, die Orgel in vier Lagen, die Spielweisen und `flutes_demo`, dazu Vergleiche mit 16 Aufnahmen (Iowa MIS, frei verwendbar; VCSL,
CC0; Lisa Lim, OLPC, CC BY 3.0). Die Tonhöhe jeder Aufnahme ist nachgemessen ([Skript](proben/2027-01-01_S331_aufnahmen_hoerliste.py)). `Hoertest.exe --liste-pruefen`: 0 Fehler, 0 Hinweise. Die Klänge liegen
am Hörort und im Archiv, nicht im Repo.

- **Ohne pp:** Querflöte F♯6 und Shakuhachi D4. Dort gibt die Stärke nur 8,2 und 1,2 dB her; im pp klingen sie wie im mf, nur leiser.
- **Orgel nur in einer Stärke:** Sie hat festen Wind, ihre Klangfarbe ist in jeder Stärke dieselbe.
- **Die Aufnahme der Shakuhachi** nennt keine Stärke.

Geschrieben vom Fall „Loop jet pipe 38-9“ in `test_LoopJetPipeListening.cpp` mit `LUMIVIZ_38_9_WAV` und `LUMIVIZ_38_9_RECORDINGS`.

**Beim Hören zuerst:** *Flutter tongue*, *swell*, *tremulant* und der leisere Klang bei *meri* stehen auf angenommenen Werten.

## 5. Befund: kurze gestoßene Töne kommen kaum heraus

**Behoben mit 38-9a** ([Tonbeginn](2027-01-02_S331_tonbeginn.md)); hier der Stand davor.

Größte *Momentary*-Lautheit eines einzelnen Tons (LUFS, Stärke wie Velocity 0,7). Das Messfenster von 400 ms allein kostet bei 250 ms rund 2 LU und bei 120 ms rund 5 LU.

| Instrument, Taste | 1 s | 500 ms | 250 ms | 120 ms |
|---|---|---|---|---|
| Querflöte C4 | −27 | −31 | −57 | −85 |
| Querflöte C5 | −15 | −17 | −25 | −70 |
| Querflöte C6 | −12 | −12 | −16 | −23 |
| Querflöte C7 | −4 | −7 | −28 | −72 |
| Altflöte G4 | −19 | −20 | −30 | −73 |
| Shakuhachi B4 | −16 | −16 | −20 | −27 |
| Shakuhachi D5 | −15 | −16 | −22 | −64 |
| Orgel C4 | −17 | −18 | −23 | −42 |
| Orgel C2 | −27 | −57 | −71 | −75 |

Sechzehntel bei 120 bpm dauern 125 ms. Gestoßen sind sie an den Flöten in den meisten Lagen kaum zu hören; gebunden sind sie davon nicht betroffen, weil der Strahl weiterläuft.

**Ursache, Gegenprobe am Druckanstieg** (Kopie der Instrumente außerhalb des Repos, sonst alles gleich), Töne von 120 ms:

| Druckanstieg | Querflöte C4 / C5 / C6 / C7 | Altflöte G3 / G4 / G6 | Shakuhachi D4 / D5 / D6 |
|---|---|---|---|
| 100 ms, heute (FL29 a) | −85 / −70 / −23 / −72 | −86 / −73 / −86 | −93 / −64 / −97 |
| 40 ms | −72 / −42 / −20 / −72 | −72 / −48 / −85 | −72 / −32 / −96 |
| 10 ms | −57 / −28 / −19 / −52 | −56 / −34 / −69 | −53 / −25 / −89 |

Der Druckanstieg erklärt einen großen Teil, aber nicht alles: Auch bei 10 ms wächst die Schwingung an den Rändern des Umfangs zu langsam. FL29 a hat 40 ms an den Flöten verworfen; ob ein kürzerer
Anstieg das Register hält, ist hier nicht neu gemessen. Am Kern ist nichts geändert.

## 6. Prüfung

- **Release-clang:** Unit 1207 / 1207; Integration 470 / 470 (Loop-, Instrument-, Handbuch- und Hörlisten-Fälle); Referenz: `*38-*` mit `*37-9*` 16 / 16, *Modelled loops* mit Stimmung und Pegel 13 / 13, Töne der
  Instrumente, LP3 a für die vier Instrumente, Spitze und Loop-Werte der geänderten Loops, Klangfassung, alle grün.
- **Testing-MSVC:** Unit 1207 / 1207, Integration 101 / 101, Referenz 24 / 24 an denselben Stellen.
- **Kein voller Lauf:** Integration und Referenz liefen nur, soweit sie die neuen und umbenannten Dateien lesen; die ganzen Stücke nutzen keinen der Klänge.
