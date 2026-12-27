# Changelog Session 314 (2026-12-27)

> Die gestrichene Saite rechnet: als Summe ihrer Schwingungsmoden, für alle 16 Saiten von Violine, Viola, Cello und Kontrabass.

## Neu

- **`InstrumentModels` 0.68.0, `bow/`:** die Saite mit dem Bogen an beliebiger Stelle, Vibrato, Slide, Sprung der Länge und Kopplung an einen
  Körper (`BowedString`); Werte, Umfang und Torsion der 16 Saiten (`Strings`). Noch kein Kern und kein Instrument im Programm (36-7, 36-10).
- Entscheide **BO9 a** (Umfang der Saiten) und **BO10 a** (Moden statt Schleife mit Umlauf-Filter), `docs/audio/Instrumente_IC_Konzept.md` §6b
  (0.200.0). Schritt 36-4 ist erledigt. Bericht `docs/modellierung/bogen-saite/2026-12-27_S314_bauart_schleife.md`.

## Geändert

- **`InstrumentMeasure` 0.35.0:** Grad der Reihen im Entwurf des Umlauf-Filters wählbar (Vorgabe 3), zwei Fehler im Entwurf behoben.
- Die Filtertafel der Streicher ist archiviert, der Kern braucht sie nicht.

## Prüfung

- `UnitTests` 1134 / 1134 unter Release-clang und Testing-MSVC, `ReferenceTests` unter beiden gebaut.
- Nicht gelaufen: `IntegrationTests`, `ReferenceTests` nach dem letzten Schritt, Debug, der GitHub-Lauf.

## Offen / Plan für die nächste Session

- 36-5: der Körper der Violine nach Messdaten, dann Cello, Viola, Kontrabass.
- Rechenzeit der Saite mit Vibrato bei 96 kHz bis 4,3 % ohne Reibung (Grenze des Kerns 4,6 %), zu lösen in 36-7.
- Der Umlauf-Filter dämpft hohe Teiltöne steifer Saiten zu stark; an den Zupfinstrumenten noch nicht gemessen.
