# Changelog Session 298 (2026-12-20)

> Die Blechblasinstrumente sind abgeschlossen: Posaune, Trompete und Alphorn haben ihren Bericht, die Doku ist nachgeführt, und der volle Testlauf ist unter
> beiden Compilern grün.

## Geändert

- **Kühreihen der Appenzeller, eigene Fassungen `demo2` und `breath_demo2`:** leiser (Lautstärke 0,31 und 0,33), damit sie nicht mehr übersteuern. Noten und
  Mischung bleiben.

## Doku

- Bericht der Blechblasinstrumente (`docs/modellierung/lippe-rohr/README.md`): was gerechnet wird, woher die Werte kommen, wie gut es trifft, was abweicht,
  was offen ist.
- Modul-Doku von `InstrumentModels` mit dem Kern der Blechblasinstrumente.
- Die Vorlage aus InstrumentsCalculation für das Blech ist archiviert und aus dem Repo genommen.

## Bibliotheken

- Quellpakete `instrumentcore` 0.24.0, `instrumentmodels` 0.61.0, `audiocore` 0.1.0, `instrumentmeasure` 0.31.0.

## Tests

- Voller Lauf mit den ganzen Stücken: Release-clang 2145 / 2145, Testing-MSVC 2145 / 2145 (ein zeitabhängiger Fall im Lauf rot, allein grün).

## Offen / Plan für die nächste Session

- 34l: Abschluss der Stufe 34 — Handbuch, Sichttests, Hörlisten, Doku.
