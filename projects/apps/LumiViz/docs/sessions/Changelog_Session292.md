# Changelog Session 292 (2026-12-18 / 19)

> Der Stimmer der Blechblasinstrumente kann jetzt mit der Lippe mit zwei Schwingungen umgehen. Das Gesetz für die zweite
> Schwingung ist nachgestellt: Die Posaune klingt über den Umfang gleichmäßiger, spricht in der Tiefe so leicht an wie
> gemessen, und drei Tasten in der Mitte landen nicht mehr im falschen Register. Am Klang ändert sich noch nichts; die
> Werte kommen mit dem Bau der Instrumente.

## Neu

- Herleitung unter `docs/modellierung/lippe-rohr/2026-12-19_S292_herleitung_stimmer.md`.
- Kern `lipReed` und die Analyse der Anblasschwelle: das Gesetz für die zweite Schwingung läuft auf Wunsch rund in seinen
  Höchstwert (`lippeQuerRundung`).
- Stimmer: höchster Blasdruck (`druckHoechstPa`, BF2 a) und eine Regel für den Zug der Posaune (`zugZugabe`,
  `zugLageCent`). Alles ist abgeschaltet vorbelegt — jeder Ton klingt wie vorher.
- Ein dauerhafter Testfall für Gesetz, Zugregel und Deckel; zwei Messfälle: Landkarte aus Stärke und Zuglage, Schnellprobe
  vieler Gesetze.

## Entschieden

- **NG1 a:** a₂ = 1,1 · (1 + (155 Hz / f_L)⁶)^(−1/3) — unten wie 1,1 · (f_L / 155 Hz)², rund in den Höchstwert 1,1. Das ändert
  LQ1 a.
- **NG2 a:** der Zug wird etwas länger gestellt als bei der leichtesten Ansprache, solange die Schwelle höchstens 2 % steigt und
  der Ton höchstens 30 Cent über der Resonanz liegt.

## Befund

- Der Knick an den Tasten 54–56 der Posaune kam vom harten Höchstwert des Gesetzes: genau dort nahm der Stimmer das falsche
  Register.
- Um die leichteste Ansprache herum ändert sich die Schwelle kaum, der Pegel aber um 2–3 LU je 5–10 Cent am Zug.
- Posaune alle 35 Tasten gestimmt, 19,6 LU über den Umfang (vorher 21,4, Grenze 22), Schwelle an B♭2 beim 0,99-Fachen der
  Messung (vorher 1,11). Trompete alle 29 Tasten, 12,9 LU. Alphorn Naturtöne 2–18 alle gestimmt, 17,1 LU.
- Es kostet: an der Trompete liegt die Schwelle von B♭3 beim 1,32-Fachen der Messung (vorher 1,01).

## Geändert

- Mit zwei Schwingungen ordnet der Stimmer an Trompete und Alphorn einen Ton der nächsten Resonanz zu, nicht mehr der
  darunter.
- `InstrumentModels` 0.56.0, `InstrumentMeasure` 0.29.0; Konzept 0.179.0, Offene Punkte 1.545.0.

## Offen / Plan für die nächste Session

- 34m-10g-3: die Werte in die Tafel, Rechenfassung 4, die drei Instrumente schreiben und stimmen.
- Testing-MSVC ist in dieser Sitzung nicht gebaut.
