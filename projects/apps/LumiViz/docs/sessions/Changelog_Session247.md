# Changelog Session 247 (2026-12-06)

> Diese Sitzung hat die Klasse 7 aus der IC-Vorlage nach LumiViz gebracht: Beleg, Kern `lipReed` und Stimmer, alles Bit
> für Bit wie die Vorlage (34m-1 bis 34m-3).

## Entschieden

- **BS1 a:** Der Stimmer wird Bit für Bit gegen IC `stimme` unter MSVC geprüft (zweiter Beleg), gegen `Stimmung.inc` nur
  gemeldet — die Datei der Vorlage ist auf einer anderen Plattform entstanden.

## Neu

- Kern `lipReed` (Klasse 7) in `InstrumentModels/blech/` mit den Vorlagen `trombone`, `alphorn`, `trumpet` (ohne Datei),
  Rechenweg Kette; `gemeinsam/Rohr` und `gemeinsam/Rohrschleife`.
- `InstrumentMeasure/BlechStimmen`: Messen am Kern und der Stimmer `blechStimmer`.
- Belege `docs/modellierung/anbindung-ic/abdruck_blech.cpp` (Töne, Bezüge, Kurven, `werte/blech_ic.txt`) und
  `abdruck_blech_stimme.cpp` (Stimmung unter MSVC, `werte/blech_stimmung_ic.txt`).
- Test `test_InstrumentModelsBlech.cpp`.

## Geändert

- `InstrumentModels` 0.33.0, `InstrumentMeasure` 0.14.0.
- `docs/audio/Instrumente_IC_Konzept.md` 0.141.0, Übernahme-Journal 0.32.0 (J91–J93), Offene Punkte 1.482.0.

## Befunde

- Die Vorlage hat Töne, an denen Expression 0 und 1 gleich klingen, und der IC-Abdruck des Alphorns spricht nicht an.
- `Stimmung.inc` trifft unter Windows niemand Bit für Bit, auch IC nicht (Abweichungen bis 4,6e-8 relativ).

## Tests

- Eng 23 / 23 unter Release-clang und Testing-MSVC, kein voller Lauf. **2017 Cases.**
