# Changelog Session 301 (2026-12-21)

> MIDI-Dateien lassen sich jetzt im Programm importieren, als neuer Loop oder in einen offenen. Damit ist Stufe 35 erledigt.

## Neu

- ***Load...*** im Panel Loop nimmt auch `.mid`, `.midi` und `.rmi` und macht daraus einen neuen Loop.
- ***Import MIDI tracks...*** (Rechtsklick auf eine freie Stelle der Achse) setzt Spuren einer MIDI-Datei in den offenen Loop, ein
  Schritt für Undo.
- **Das Fenster *Import MIDI***: Spuren wählen und anspielen, Instrument oder Kit je Spur, *As played* oder *Snap to grid*, Raster,
  Anfangstakt. Was der Import anders macht als die Datei, steht vorher da.
- **Beispiel** `asset/loop/midi/band_demo.mid`: eigene Komposition für E-Piano, Bass, Saxophon, Streicher und Schlagzeug.

## Doku

- Benutzerhandbuch 1.215.0: §16 „MIDI-Dateien importieren“.
- `Loop_Konzept.md` §4r (0.145.0): Aufbau des Fensters, Beispiel, Stufe 35 erledigt. `Offene_Punkte.md` 1.559.0.

## Tests

- 4 neue Fälle (`test_LoopMidiFenster`), durch das Panel bedient. Dazu die Fälle, die Loop-Panel und Taktachse benutzen: 166 / 166 unter
  Release-clang und Testing-MSVC. Kein voller Lauf.

## Offen / Plan für die nächste Session

- Im Programm ansehen und hören; eine fremde MIDI-Datei mit Band prüfen.
- Bericht zum Tempo von Ballade und Nocturne gegenlesen; danach der Rest von Stufe 31.
