# Klasse 8, Rohrblatt: die sechs Instrumente, Loops und Hörliste (37-9)

> **Sitzung:** S326 (2026-12-31), Opus 5.6; Stufe 37-9 ([Konzept §6b](../../audio/Instrumente_IC_Konzept.md)).  
> **Stand:** gebaut und gemessen, nicht gehört. Entschieden: RO28 a bis RO30 a (Namen).  
> **Code:** sechs `.lvinst`, `loop/MidiLoop`, `loop/MidiExport`; `asset/loop/make_modelled_loops.py`, `make_woodwind_loops.py`; Tests `*37-9*`.

## 1. Die Instrumente

Die Dateien entstehen aus den Vorlagen des Kerns `reedPipe` und den gestimmten Kurven (`werte/reed_pipe.txt`). Der Fall „Loop reed pipe 37-9“ vergleicht sie damit und schreibt sie mit
`LUMIVIZ_REED_PIPE_INSTRUMENTS_WRITE=1` neu; danach laufen `instrument_catalog.py` und `make_instrument_credits.py`. Der Pegel ist auf den gemeinsamen Bezug gestellt.

| Datei | Umfang | gemessen bei Pegel 1 (LUFS) | Pegel | Spanne der Lautheit über den Umfang (LU, Grenze 15) |
|---|---|---|---|---|
| `clarinet` | D3–C6 (seit 37-10; vorher D3–A♯5) | −10,1 (vorher −10,8) | 0,686 (vorher 0,7435) | 11,0 |
| `soprano_saxophone` | G♯3–D♯6 | −7,6 | 0,5117 | 4,3 |
| `alto_saxophone` | C♯3–G♯5 | −9,3 | 0,6202 | 5,6 |
| `tenor_saxophone` | G♯2–D♯5 | −9,3 | 0,6263 | 5,0 |
| `oboe` | A♯3–C6 | −6,5 | 0,4540 | 2,0 |
| `bassoon` | A♯1–F4 | −13,0 | 0,9539 | 4,6 |

*Spread* ist aus (RO27 a). Der bisherige Klang „Sax“ heißt `synth_sax`, die Aufnahme „Alto Sax“ `sampled_alto_sax`; beide klingen Wert für Wert wie vorher (`loop_werte.txt`).

**Bezug der Lautheit** (berichtigt 2026-12-31, 37-11): Die Dateien trugen ihn auf sechs Stellen gerundet. Der Schreiber rechnet ihn jetzt aus den Werten der Datei, wie der Wächter „Instrument tuning 34f“.

## 2. MIDI

Der Import legt Sopran-, Alt- und Tenorsaxophon, Oboe, Fagott und Klarinette auf die neuen Instrumente. Baritonsaxophon, Englischhorn und Shanai haben kein eigenes Modell und bekommen
`synth_sax`.

**Umfang:** Hat eine Stimme Noten außerhalb der gerechneten Griffe, bekommt sie `synth_sax`; sonst gingen Noten verloren, die vor 37-9 klangen. Beim Export stehen `synth_sax` und
`sampled_alto_sax` als *Alto Sax*.

## 3. Loops

- Je Instrument ein Loop der Nuancen mit 16 Spielweisen von je einem halben Takt: gewöhnlich, Legato, *Soft tongue*, Slide, Staccato, Slap, Flatterzunge, Growl, Subtone, Triller, Fall,
  Doit, Vibrato, weicher Ansatz, *breath*, *lip*. Jede ändert den Ton messbar (90 Paare, die Änderung liegt über −40 dB des Tons).
- `woodwinds_demo.lvloop`: acht Takte, 88 bpm, F-Dur; erst Oboe, Klarinette und Fagott, dann die drei Saxophone. Eigene Komposition.

## 4. Hörliste `rohrblatt_37`

144 Klänge, 113 Punkte, alle bei −23 LUFS: je Instrument drei Lagen in pp, mf und ff, die Spielweisen und `woodwinds_demo`, dazu Vergleiche mit Aufnahmen (TinySOL, CC BY 4.0; Iowa MIS, frei
verwendbar; VCSL, CC0). Die Tonhöhe jeder Aufnahme ist nachgemessen ([Skript](proben/2026-12-31_S326_aufnahmen_hoerliste.py)). VCSL nennt am Tenorsaxophon keine Stärke; `vl2` und `vl3` stehen
für mf und ff. `Hoertest.exe --liste-pruefen`: 0 Fehler, 0 Hinweise. Die Klänge liegen am Hörort und im Archiv, nicht im Repo.

Geschrieben vom Fall „Loop reed pipe 37-9“ in `test_LoopReedPipeListening.cpp` mit `LUMIVIZ_37_9_WAV` und `LUMIVIZ_37_9_RECORDINGS`.

**Beim Hören zuerst:** *Slap*, *Flutter tongue*, *Growl* und *Subtone* stehen auf angenommenen Werten ([Bericht 37-8c](2026-12-31_S326_zunge_klang.md)). An der Oboe gleitet der weiche Ansatz.

## 5. Befund: die Dynamik springt von Taste zu Taste

Abstand der Lautheit zwischen pp und ff je Taste, beim Bau der Liste gemessen:

| Instrument | Dynamik (dB) | Tasten unter 9 dB |
|---|---|---|
| Klarinette | 18,2–25,8 | 0 |
| Sopransaxophon | 11,6–15,8 | 0 |
| Altsaxophon | 9,1–17,6 | 0 |
| Tenorsaxophon | 7,5–15,0 | 3 |
| Oboe | 8,2–17,8 | 2 |
| Fagott | 8,6–17,0 | 1 |

An der Oboe liegen Nachbartasten weit auseinander (Taste 74: 8,8 dB, Taste 71: 14 dB). Auf Taste 74 klingen pp und mf fast gleich; die Liste nimmt deshalb Taste 71 als mittlere Lage.
Am Kern ist nichts geändert.
