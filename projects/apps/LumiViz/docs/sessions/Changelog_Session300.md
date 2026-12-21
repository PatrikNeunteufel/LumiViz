# Changelog Session 300 (2026-12-21)

> Der Import von MIDI-Dateien ist im Kern fertig: LumiViz liest sie und macht daraus einen Loop. Das Fenster dazu fehlt noch,
> im Programm ist der Import deshalb noch nicht erreichbar.

## Neu

- **MIDI-Dateien lesen** (`loop/MidiDatei`): Format 0 und 1, auch in der RIFF-Hülle und mit Zeit in Sekunden. Eine beschädigte
  Datei gibt, was bis zum Schaden lesbar ist.
- **MIDI-Dateien in einen Loop umsetzen** (`loop/MidiLoop`): Noten mit genauen Zeiten oder eingerastet, Stärke, Tempo mit
  Wechseln, Sustain, Sostenuto, Expression, Pitch Bend, Volume und Pan. Schlagzeug wird ein Drum-Muster nach Rollen; Stücke
  über 64 Takte werden an günstigen Taktstrichen geteilt. Raster, Instrumente und Kit werden vorgeschlagen. Spuren lassen sich
  auch in einen offenen Loop setzen.

## Doku

- `Loop_Konzept.md` §4r: Entscheide, Skizze des Fensters, Aufbau und die Tabelle der 128 MIDI-Programme.
- `Offene_Punkte.md`: Reihenfolge der Arbeiten nach Stufe 34.
- Recherche-Bericht zum Tempo von Chopins Ballade Nr. 1 und dem Nocturne cis-Moll abgelegt (noch nicht gegengelesen).

## Tests

- 20 neue Fälle (`test_LoopMidiDatei`, `test_LoopMidiLoop`), grün unter Release-clang und Testing-MSVC; an 19 echten Dateien
  geprüft. Kein voller Lauf.

## Offen / Plan für die nächste Session

- Das Import-Fenster, *Load...* für `.mid`, *Import MIDI tracks...* und Undo; danach Handbuch und Beispiel.
