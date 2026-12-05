# Changelog Session 243 (2026-12-05)

> Diese Sitzung hat Teilschritt 34k-9 begonnen: Die fünf gezupften Instrumente (Cembalo, Harfe, Gitarre, Laute, Oud) bekommen
> eigene `.lvinst`-Dateien. Dateien und Quellen sind geschrieben. Cembalo und Gitarre sind gestimmt, Laute, Oud und Harfe folgen
> in der nächsten Sitzung. Am Klang des Kerns ändert sich nichts.

## Entschieden

- **UT1 a:** Das Werkzeug `InstrumentTuneTool` stimmt die Tafel des Umlauf-Filters selbst. Ein Wächter vergleicht sie Bit für
  Bit mit `werte/zupf_umlauf.json`.
- **QL1 a:** Werte, die LumiViz an IDMT-SMT-Guitar oder Iowa MIS gemessen hat, gelten als eigene Messung. Die Quelle steht mit
  ihrer Lizenz im Register, ist auslieferbar und wird in den Credits genannt.
- **QL2 a:** Die Verluste der Metallsaiten der Harfe stützen sich auf VCSL und Le Carrou u. a. 2009. Die TU-Harfe dient nur als
  Gegenprobe und bleibt gesperrt. Gegenrechnung nur gegen VCSL: Die Werte von HM2 a liegen mit 0,451 Oktaven gleichauf mit dem
  besten Kandidaten unter der Grenze von Le Carrou.

## Neu

- `asset/loop/instruments/harpsichord.lvinst`, `concert_harp.lvinst`, `classical_guitar.lvinst`, `lute.lvinst`, `oud.lvinst`.
- Wächter `test_LoopZupfInstrumente.cpp` („Loop Zupf 34k-9 …“). Mit `LUMIVIZ_ZUPF_INSTRUMENTE_SCHREIBEN=1` schreibt er die
  Dateien.
- 18 Quellen im Register `asset/loop/instrument_quellen.json`.
- `InstrumentTuneTool --threads <n>`.
- Probe `docs/modellierung/gezupfte-saite/proben/2026-12-05_S243_hm2_nur_vcsl/`.

## Geändert

- Alle fünf Vorlagen von `pluckedString` werden ausgeliefert. Jeder Wert und jede Kurve trägt seine Quellen nach QM1 a.
- Kurven, die ein Instrument nicht liest, tragen weiter die Zahlen des Cembalos, jetzt aber als Platzhalter mit eigener
  Herkunft.
- Katalog: fünf Einträge. Zahl der Instrumente im Test 137.
- `InstrumentModels` 0.32.0, Konzept 0.134.0, Offene Punkte 1.474.0.

## Tests

- Der Wächter der Quellen ist vor dem Stimmlauf gelaufen. Er meldete nur das Erwartete: Einträge in `CREDITS.md` fehlen, die
  Dateien waren noch ungestimmt.
- Nach den letzten Änderungen ist nichts gebaut und nichts getestet.
- Der Wächter 34k-9 und die Zahl 137 bleiben rot, bis alle fünf gestimmt sind. Die Tafeln von Cembalo und Gitarre sind noch nicht
  mit `zupf_umlauf.json` verglichen.
