# Changelog Session 304 (2026-12-22)

> Stimmen im Instrument-Editor, ein Cembalo mit Registern und zwei Manualen, und ganze Stücke beginnen nach höchstens drei Sekunden.

## Neu

- **Stimmen** (31g, HD2-2 a, HD2-3 a): Zeile *Voices* im Instrument-Editor mit Farbe, Auge und Namen je Stimme, Menü *Voice* an der Note;
  ausgeblendete Noten bleiben als Umriss und klingen weiter.
- **Register des Cembalos** (31g, RG1 a bis RG3 a, SK-RG1 a): hinteres und vorderes 8′, 4′, Koppel, Lautenzug, oberes und unteres Manual.
- **Hörliste `stufe_31h`** (Flügel, Glasflügel, Una corda, Geräusche, Register des Cembalos).

## Geändert

- **Mitschwingen** in Stücken bis 4 s mit 1 s Überblendung (MS1-4 a). Der Klang bleibt gleich; `kKlangfassung` 10, eingefrorene Clips
  sind neu einzufrieren.
- `.lvloop` Fassung 25 (Manual an der Note), `.lvinstbody` Fassung 9, `.lvinstbodyplan` Fassung 12. `InstrumentCore` 0.25.0,
  `InstrumentBody` 0.30.0, `InstrumentModels` 0.64.0, `InstrumentMeasure` 0.33.0.

## Behoben

- **Wartezeit beim ersten Abspielen:** Étude Op. 10 Nr. 4 30,7 → unter 3 s, Kühreihen 62,9 → 2,7 s. Lange Fenster des Mitschwingens, und die
  Vorbereitung eines Instruments lief auf jedem Thread einzeln (`loop/Einmal.hpp`).
- Ein Stück mit einem lange rechnenden Klang begann, bevor der Klang fertig war (`Tonauftrag::schaetze`).

## Doku

- Benutzerhandbuch 1.220.0, Spielweisen_Konzept 0.147.0, Offene_Punkte 1.566.0, Bericht zur
  [Wartezeit und Rechenzeit](../modellierung/hammer-saite/proben/2026-12-22_S304_wartezeit_rechenzeit.md), `modell.md` der Hammer-Saite.

## Tests

- 19 neue Fälle (2224). Die Leser des Geänderten unter Release-clang und Testing-MSVC grün. Kein voller Lauf.

## Offen / Plan für die nächste Session

- 31h: der volle Lauf; 31f: halbes Pedal; 31i: Feinabstimmung.
