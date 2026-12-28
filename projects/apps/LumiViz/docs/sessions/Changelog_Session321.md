# Changelog Session 321 (2026-12-28)

> Editor, Creator und Klangweg können jetzt mit gestrichenen Saiten umgehen. Ein fertiges Streichinstrument liegt noch nicht bei, im Programm ist der Bogen deshalb noch nicht zu hören.

## Neu

- **Spielweisen des Bogens (36-8):** gebundene Noten, *Slide*, *Tasto*, *Ponticello*, Dämpfer, *Spiccato*, *Tremolo*, *Pizzicato*, *Col legno*.
- **Instrument-Editor:** Spur *Bow* mit den Strichen, Zeichen an den Noten, Menü und Tasten, Bogenwechsel in der Note. Zwei Noten auf Nachbarsaiten klingen als Doppelgriff, drei und vier werden gebrochen; was der Bogen nicht kann, trägt das rote „!“.
- **Instrument-Creator:** Gruppe *Playing* mit acht Werten, Wahl des Körpers, *Play as* mit den Spielweisen. *Retune* und `InstrumentTuneTool` stimmen mit dem Körper.

## Geändert

- **BO25-1 a:** Die Violinen *Levaggi* und *Klimke* strahlen nach der Mitte der Aufnahmen ab, je mit eigener Berichtigung.
- `.lvloop` Fassung 26. `InstrumentCore` 0.31.0, `InstrumentModels` 0.76.0. Benutzerhandbuch 1.224.0.

## Entschieden

- BO26 a bis BO35 a ([Konzept](../audio/Instrumente_IC_Konzept.md) §6b).

## Bekannte Abweichungen

- *Spiccato* bleibt im ff an Cello und Kontrabass leiser als das Ziel (−3,6 und −5,8 LU im Median, BO35 a).
- Für *Col legno* gibt es keine Messung; seine Werte sind Annahmen.

## Prüfung

- Unit 1135 / 1135 und Referenz (Auswahl) 35 / 35 unter beiden Compilern. Integration (Auswahl, 447 Fälle): rot nur „Loop core editor 31g: Retune on the harp“ (Zeitgrenze 2 s), unter clang allein grün. Kein voller Lauf.

## Offen / Plan für die nächste Session

- 36-9 Ensemble: zuerst die Rechenzeit für acht Stimmen messen und vorlegen. Danach 36-10, die mitgelieferten Streichinstrumente.
- Der Klang ist nicht gehört.
