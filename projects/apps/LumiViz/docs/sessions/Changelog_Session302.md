# Changelog Session 302 (2026-12-21 bis 2026-12-22)

> Der Flügel schwingt mit: offene Saiten klingen über den Körper mit. Dazu Una corda, Kurven im Creator bearbeiten, zwei Glasflügel,
> die Marke *Deluxe*, gemessenes Tempo für Ballade und Nocturne cis-Moll — und Loops lassen sich als MIDI-Datei exportieren.

## Neu

- **Mitschwingen** (31e): Bei einem Flügel mit Körper (`grand_piano`, `grand_piano_glass`, `grand_piano_glass_thin`) schwingen die
  offenen Saiten mit — mit Pedal alle, ohne die gehaltenen Tasten und der Diskant ohne Dämpfer. Je Treten des Pedals ein Abschnitt,
  der einmal gerechnet und gemerkt wird; eine Änderung rechnet nur ihren Abschnitt neu.
- **Una corda** am Flügel (Spur *unaCorda*): der Hammer trifft eine Saite weniger.
- **Kurven im Creator bearbeiten**, *Retune* mit *Cancel*; mit Ctrl+Klick eine zweite Kurve zum Vergleich.
- **Glasflügel** `grand_piano_glass` und `grand_piano_glass_thin` (143 Instrumente); Marke ***Deluxe*** für Instrumente mit
  gerechnetem Körper (Flügel, Harfe, Laute, Oud, Gitarren, Cembalo).
- ***Export MIDI...*** (ganzer Loop) und ***Export track as MIDI...*** (ein Kanal): Noten, Tempo, Taktart, Pedale, Expression, Pitch,
  Fader, Pan und Instrument; LumiViz liest das Instrument beim Import wieder.
- Nach dem Laden einer MIDI-Datei schlägt *Save* ihren Namen als `.lvloop` vor.
- Der MIDI-Import setzt Una corda (Regler 67) jetzt auf die Spur.

## Geändert

- **Tempo** der Nocturne cis-Moll (♩ = 61) und der Ballade Nr. 1 (Largo ♩ = 57, Presto ♩ = 293) nach Messungen an Aufnahmen, mit
  Agogik; die Ballade dauert rund 476 statt 728 s.
- Lautstärke von Nocturne cis-Moll, Ballade, Guilmant und Prélude Nr. 15 neu (Spitze −1,05 dBFS).
- Klang der Flügel-Loops durch das Mitschwingen (Klangfassung 9).

## Doku

- Spielweisen_Konzept 0.142.0 (31e erledigt; MS1 a bis MS1-3 a, MS2 a, HP7 a, GR2 a, DX1 a), Loop_Konzept 0.146.0 (35f, ME1 a bis
  ME5 a), Benutzerhandbuch 1.217.0, Offene_Punkte 1.561.0, InstrumentModels 0.63.0, InstrumentMeasure 0.32.0.

## Tests

- 29 neue Fälle (2198): Una corda, Kurven-Editor, *Deluxe*, Mitschwingen, MIDI-Export. Je Schritt die betroffenen Fälle unter
  Release-clang und Testing-MSVC grün. Kein voller Lauf.

## Offen / Plan für die nächste Session

- Rest von Stufe 31: Geräusche, Register des Cembalos, halbes Pedal, Abschluss mit Hörproben und vollem Lauf.
- Im Programm ansehen und hören: Mitschwingen, Tempo der zwei Stücke, MIDI-Export.
