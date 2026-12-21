# Changelog Session 299 (2026-12-20 bis 2026-12-21)

> Stufe 34 ist abgeschlossen: Alle gerechneten Instrumente (Flügel und Klavier, Stabspiele, Trommeln, Clavinet, Zungen,
> Zupfinstrumente, Blech) sind im Handbuch beschrieben, die Doku der Bibliotheken ist auf dem Stand des Codes, und die
> übernommenen Vorlagen aus InstrumentsCalculation sind archiviert.

## Doku

- **Benutzerhandbuch 1.214.0:** neuer Abschnitt „Gerechnete Instrumente“ — welche Instrumente ein Kern rechnet, was jeder
  Kern über die Zeit liest, der Kasten *Core* im Instrument-Creator, die Spielweisen je Klasse (Pedale der Harfe; Fall, Doit,
  Growl, Dämpfer und Wah am Blech; Schläge der Trommeln), die ganzen Stücke. Die Zahl der mitgelieferten Instrumente stimmt
  wieder (141).
- Modul-Doku der Bibliotheken `InstrumentCore`, `InstrumentModels`, `InstrumentMeasure`, `AudioCore`, `InstrumentBody`
  gegen den Code abgeglichen (fehlende Köpfe, Tests, Abhängigkeiten).
- Dokumentations-Index und Übersicht der Modellierung auf dem Stand nach Stufe 34.

## Hörtests

- Die Hörlisten aus InstrumentsCalculation für Zupfinstrumente und Blech sind durch die eigenen Listen abgelöst; eine
  Übersicht der acht Listen der Stufe steht in `hoertest/README.md`.

## Aufgeräumt

- Die Vorlagen aus InstrumentsCalculation für Flügel und Klavier, Stabspiele und Trommeln sind archiviert und aus dem Repo
  genommen.

## Tests

- Keine neuen Fälle; der Wächter der Hörlisten kennt die zwei abgelösten Listen. Gebaut unter beiden Compilern, die
  geänderten Fälle grün; der volle Lauf von Session 298 lief auf demselben Code.

## Offen / Plan für die nächste Session

- Nach Stufe 34: die nächsten Themen (Effektgeräte, Plugins, MIDI, Texturen) — Reihenfolge offen.
