# Changelog Session 319 (2026-12-28)

> 36-6 ist abgeschlossen (Ansatz und Bogenwechsel entschieden), und der Kern der gestrichenen Saite ist gebaut (36-7). Im Programm ist er noch nicht zu hören.

## Neu

- **BO19 a:** Der Stimmer bestimmt je Taste und Stärke, wie schnell der Bogen anfährt. Kraft und Abstand bleiben beim Ansatz gleich.
- **BO20 a:** ff ist je Taste die größte Stärke, die hält und rechtzeitig anspricht (ergänzt BO18 a).
- **BO21 a:** Beim Bogenwechsel kehrt der Bogen mit der Beschleunigung des Ansatzes um.
- **BO22 a:** Die Bogenkraft wächst mit der Stärke, vom 1,4-Fachen (pp) bis zum 4-Fachen (ff) der kleinsten Kraft; alle Tasten neu gestimmt.
- **BO23 a:** Die Kraftgrenzen von Cello und Kontrabass sind recherchiert (Bericht bs24): Cello schwach belegt, Kontrabass ohne Zahl.
- **BO24 a:** Es bleibt bei 4 N am Cello und 8 N am Kontrabass (bekannte Annahme).
- **BO25 a:** Die Abstrahlung von Violine, Viola und Kontrabass folgt der Mitte der Aufnahmen; das Cello bleibt. Entschieden, noch nicht gebaut.
- **Kern `bowedString`** (`InstrumentModels` 0.70.1): thermische Reibung, Bogenführung, Tafel mit Quellen, vier Vorlagen, laufende *expression*, *pitch*
  und *vibrato*, Schwankung je Vorkommen.
- **Stimmer `BowTuning`** (`InstrumentMeasure` 0.36.0): der Weg der Stärke je Saite und Taste, mit dem Körper am Steg.
- Bezugsdateien `werte/bow_path.json`, `bow_core.txt`, `bow_known.txt`. Die des Kontrabasses liegen neben seinem Körper außerhalb des Repos (BO16 a).
- Berichte `2026-12-28_S319_ansatz_bogenwechsel.md`, `2026-12-28_S319_kern_bowedstring.md` und `2026-12-28_S319_abstrahlung_je_band.md` unter `docs/modellierung/bogen-saite/`.

## Geändert

- `BowedString`: Die Moden des Körpers rechnen mit AVX oder skalar, Bit für Bit gleich.
- `tuneAndNormalize` nimmt auf Wunsch den Körper am Steg; für die übrigen Kerne ändert sich nichts.
- Deutsche Texte des Kerns in `lumiviz_de.ts`.

## Prüfung

- Unit 1135 / 1135 unter beiden Compilern.
- Nach BO22 a noch einmal: 36-7 12 / 12 und Leser 12 / 12 unter beiden, Integration 29 / 29 (Release-clang), Rechenzeit höchstens 3,9 %.
- Referenz gezielt: 36-7 12 / 12 unter beiden, Leser des geänderten Codes 19 / 19 (Release-clang) und 15 / 15 (Testing-MSVC).
- Integration gezielt 32 / 32 (Release-clang; Sprache, Snapshots, Kern-Editor, Creator). Kein voller Lauf.
- Rechenzeit höchstens 4,3 % der Echtzeit (Grenze 4,6 %).

## Offen / Plan für die nächste Session

- BO25 a bauen: Körper von Violine, Viola und Kontrabass, danach neu stimmen und messen.
- Dann 36-8: der Kern in der App, zuerst die Skizze.
- Klang und Bogenwechsel sind nicht gehört.
