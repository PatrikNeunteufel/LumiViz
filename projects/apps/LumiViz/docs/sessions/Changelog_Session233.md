# Changelog Session 233 (2026-12-03)

> Diese Sitzung hat 34k-8 (Spielweisen am Kern) bis zum Abschluss geplant, die Spielweise und den Saitensatz in den Auftrag
> gebracht und Legato, Slide, Bend und Vibrato in den Kern der gezupften Saite gebaut.

## Entschieden

- **ZG1 a:** Up / Down, Palm mute, Harmonic, Tapping am Kern erst herleiten (34k-8a), dann bauen (34k-8d).
- **ZG2 a:** der Saitensatz eines Kern-Instruments (leere Saiten, Mensur, bundlos) kommt aus den Werten des Kerns.
- **ZG3 b:** der Weg der Hand in `InstrumentCore`; die Note sagt `Bindung` (neu, Legato, Slide), der Bend kommt als Spur.
- **ZG4 a:** die Anregung beim Legato und der Verlust eines Slide kommen zu 34k-8a / 8d.

## Neu

- `InstrumentCore/Handweg` (aus der App, Bit für Bit): Legato, Slide mit *Slide time* und Bundstufen, Bend, Vibrato.
- `InstrumentCore` 0.12.0 / 0.13.0: `KettenNote` mit Richtung, Palm mute, Tapping, Teilton und `Bindung`; `KernAuskunft::saitensatz`,
  `KernSaitensatz`, `KernTyp::saitensatzAus`; Spur `bend`.
- `InstrumentModels` 0.25.0 / 0.26.0: `pluckedString` meldet seinen Saitensatz (`fretless` für die Oud) und rechnet eine Kette —
  `Lagelauf` gibt der Saite ihre Lage über die Zeit, die Schleife wechselt das Umlauf-Filter alle 0,25 ms; Gruppe *Left hand*
  (`slideTime`, `vibratoRate`, `vibratoOnset`).
- Tests: „InstrumentCore 34k-8b …“, „InstrumentCore 34k-8c …“, „InstrumentModels 34k-8b …“, vier Fälle „InstrumentModels 34k-8c …“.

## Geändert

- Die App ruft `Handweg` aus dem Core; Saiten-Schicht und *Follow string* klingen Bit für Bit wie vorher.
- `zupf/Schleife`: Ring mit eigenem Lesezeiger; `gemeinsam/Umlauf`: `gliedZielAmGrundton`, Beiwerte tauschen bei behaltenem Zustand.
- Konzept 0.121.0, Offene Punkte 1.463.0, Herleitung 1.15.0 (§10), Journal 0.26.0 (J84, J85), Modul-Doku `InstrumentCore` 0.11.0,
  `InstrumentModels` 0.26.0, `Solution.json`.

## Befunde

- Am starren Steg trifft das Ziel eines Bend, Slide oder Legato den frisch angeschlagenen Ton auf 0,04 Cent (Gitarre, Laute, Oud).
- Die Schleife braucht am starren Steg mit Vibrato 1,0 statt 0,7 % der Echtzeit; der Aufbau je Note 4–9 ms mehr.

## Tests

- Eng 141 / 141 nach 34k-8b und 269 / 269 nach 34k-8c (darin `Loop Werte`, Klangfassung, Spielweisen, Saiten, alle Kerne) unter
  Release-clang und Testing-MSVC; kein voller Lauf; 1969 Cases.
