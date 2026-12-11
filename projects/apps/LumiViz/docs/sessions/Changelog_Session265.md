# Changelog Session 265 (2026-12-11)

> Die Spuren über der Zeit sind Linien mit Sprüngen, im Instrument-Editor nach der gebilligten Skizze bedienbar; die
> Tempo-Spur ist geplant. Dazu ein berichtigter Bass in der Nocturne und ein belegtes Tempo für zwei Préludes.

## Neu

- **Spuren als Linien (SPT-1):** Sustain, Sostenuto, Expression, Vibrato und Pitch eines Musters und die Expression am
  Clip laufen als Linie zwischen ihren Punkten; zwei Punkte an einer Stelle sind ein Sprung. Vor dem ersten Punkt gilt
  die Vorgabe (Pedale oben, Expression voll, Pitch 0, Vibrato wie die Schicht). Ein Pedal kann jetzt auch langsam kommen
  oder gehen. Schalter (*Una corda*, die Pedale der Harfe) bleiben Stufen. `.lvloop` Fassung 19; ältere Dateien werden
  beim Lesen umgestellt und klingen gleich.
- **Spuren im Instrument-Editor (SPT-2):** die Vorgabe gestrichelt auf ihrer Höhe und beschriftet, der letzte Wert
  gepunktet bis zum Ende; Shift+Klick auf einen Punkt macht einen Sprung, ein Griff des Sprungs zieht senkrecht, der
  Strich dazwischen beide waagrecht; Doppelklick öffnet ein Feld für den Wert, Rechtsklick auf einen Punkt löscht ihn;
  Zeiger je nach Lage und ein Hinweis rechts unter dem Raster, was die Maus gerade tut.

## Geändert

- `full/nocturne_demo`: Chopin, Nocturne Op. 9 Nr. 2 — der Bass auf Schlag 2 der Takte 4, 8, 16 und 24 ist B♭1 (wie in
  der Gesamtausgabe 1880 und der Erstausgabe 1833), nicht A♭1. Gefunden mit einer zweiten Lesung durch Notenerkennung.
- `full/prelude_op28_4_demo` ♩ = 59, `full/prelude_op28_15_demo` ♩ = 75: Tempo nach Alfred Cortots Aufnahmen 1926–1933;
  keine Ausgabe des 19. Jahrhunderts nennt eine Metronomzahl. Den Mittelteil von Nr. 15 spielt Cortot mit ♩ = 87 — er
  kommt mit der Tempo-Spur.

## Geplant

- **Tempo-Spur:** eine Zeile *Tempo* unter dem Lineal des Loop-Panels mit Sprung und Rampe (Rampen nach Friberg &
  Sundberg 1999), Fermaten als Tempopunkte; Wave-Clips mit *Follow tempo* und Echos folgen ihr. Teilplan SPT-3 bis SPT-7.

## Intern

- Release-clang baut mit dem Clang aus Visual Studio (`tools\bau_clang.bat`, `--neu` konfiguriert frisch).
