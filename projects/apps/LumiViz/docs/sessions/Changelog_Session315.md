# Changelog Session 315 (2026-12-27)

> Die Violine hat einen gemessenen Körper, dazu zwei weitere Violinen für das Ensemble.

## Neu

- **Drei Körper** `violin_stoppani`, `violin_levaggi`, `violin_klimke` (`asset/loop/instrument_bodies/`, Schreiber `make_violin.py`): Modalfit an der
  Stegadmittanz aus dem CNSM Dataset (Zenodo 18696786, CC BY 4.0), Abstrahlung je Band nach Bissinger 2008, über 4 kHz der Abfall aus den
  schalltoten Aufnahmen TU-Note. Im Creator wählbar; ein Instrument, das sie benutzt, gibt es noch nicht (36-10).
- Entscheide **BO11 a**, **BO12 a**, **BO12-1 a**, `docs/audio/Instrumente_IC_Konzept.md` §6b (0.201.0). Bericht
  `docs/modellierung/bogen-saite/2026-12-27_S315_koerper_violine.md`.

## Prüfung

- `UnitTests` 1134 / 1134 unter Release-clang, unter Testing-MSVC die Wächter der Körper; `ReferenceTests` nur die zwei Fälle, die jeden Körper
  lesen (Release-clang).
- Nicht gelaufen: `IntegrationTests`, übrige `ReferenceTests`, Debug, der GitHub-Lauf.

## Offen / Plan für die nächste Session

- 36-5: Körper des Cellos mit dem Wolfton an F3, dann Viola und Kontrabass; je Instrument ein Haltepunkt.
- Abklingen gezupfter Töne mit Körper; Klang der Violine über 4 kHz mit Bogen und Saite gegen TU-Note.
- CNSM vor einer Auslieferung in den Quellen der Instrumente nennen.
