# Changelog Session 327 (2026-12-31 bis 2027-01-01)

> Stufe 38, die Flöten, ist begonnen (38-1 bis 38-3). Zu hören ist im Programm noch nichts davon.

## Neu

- **Mund, Bohrungen und Griffe** von Querflöte, Altflöte, Shakuhachi und Labialpfeife in der Bibliothek `InstrumentModels` (`woodwind/Flutes`),
  gegen Messungen geprüft ([Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S327_mund_griffe.md)).
- **Zielgrößen** der Klasse aus Aufnahmen ([Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S327_zielgroessen.md)).
- **Prüfstand für den Strahl** als Probe ([Bericht](../modellierung/luftstrahl-rohr/2027-01-01_S327_pruefstand_strahl.md)): eine veröffentlichte
  Rechnung nachgestellt; mit einem Strahl, der der Auslenkung der Luft folgt, spielt eine vermessene Volksflöte alle 17 Griffe im gemessenen Register.
- **Quellen und Lücken** je Instrument, Berichte der Recherche zu Strahl, Blasdruck und Horn.

## Geändert

- **Bibliotheken:** `InstrumentModels` 0.95.0.

## Entschieden

- FL1 a bis FL15 a ([Konzept §6b](../audio/Instrumente_IC_Konzept.md)).

## Prüfung

- 38-2: Unit-Tests unter Release-clang 1181 / 1181, unter Testing-MSVC die betroffenen 15 / 15. Integration und Referenz nicht gefahren.
- 38-3 ändert keinen Programmcode, kein Testlauf.

## Offen / Plan für die nächste Session

- Entscheid FL16 (Strahl) und FL17 (Bauart des Rohrs).
- Danach 38-4: der Weg der Stärke an Alt-, Quer- und Blockflöte.
