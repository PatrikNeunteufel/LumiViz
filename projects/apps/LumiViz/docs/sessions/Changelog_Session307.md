# Changelog Session 307 (2026-12-23)

> Der Flügel klingt von Taste zu Taste gleichmäßiger: Sein Resonanzboden trägt jetzt die Last der Saiten und bremst sie.

## Neu

- **Bespannter Resonanzboden** (31i-8, LT2 a, LT3 a; ändert UF8 a): Die Saiten nehmen den Moden des Bodens Energie, und der Boden bremst jeden
  Teilton je nach Taste stärker oder schwächer. Der größte Lautheitssprung zwischen Nachbartasten fällt von 14,3 auf 6,9 LU, der Median von
  2,7 auf 1,3. Es gilt für die drei Flügel mit Körper, auch für das Mitschwingen.
- Hörliste `fluegel_31i_bespannt`: der Flügel heute gegen den Satz der Suche und gegen die Aufnahme, 42 blinde Paare.

## Geändert

- Alle Loops mit einem der drei Flügel klingen anders (Klangfassung 11).
- `InstrumentCore` 0.27.0 (`Saitenlast`, `KernTyp::saitenlastAus`), `InstrumentBody` 0.31.0 (`Saitenlast.hpp`), `InstrumentModels` 0.66.0
  (`hammer/Rueckwirkung`).

## Gemessen

- Suche der Saitenkurven an 30 Tasten mit dem Hammer seit S187, am bespannten Boden wiederholt; noch nichts eingetragen (FW1 a: erst nach dem
  Hören).
- Dämpfer je Teilton und Una corda an Taste 84 gerechnet, beides bekannte Abweichungen in `modell.md` §10.

## Doku

- Spielweisen_Konzept 0.152.0, Offene_Punkte 1.572.0, `modell.md` der Hammer-Saite, Bericht
  `2026-12-23_S307_lautheitsspruenge_am_boden.md`, Modul-Doku der drei Bibliotheken.

## Tests

- Zehn neue Fälle (2240). `UnitTests` ganz (1114) unter Release-clang, Leser des Geänderten unter Release-clang und Testing-MSVC. Kein voller
  Lauf.
- Rot bis 31i-6, weil sie den alten Klang festhalten: Loop-Werte, Klangfassung, Winkel der Saite an A0 und F♯1.
- Rechenzeit an Taste 40 höchstens 4,6 % der Echtzeit (Grenze 4,6 %).

## Offen / Plan für die nächste Session

- Hörtest auswerten, dann 31i-6 (Werte eintragen, Flügel, Pegel, Loop-Werte, Klangfassung neu) und 31i-7.
