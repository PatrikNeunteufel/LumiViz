# Changelog Session 258 (2026-12-08)

> Die Harfe wechselt ihre Pedale jetzt über die Zeit. Ein Muster trägt dafür eine Spur, der Kern spielt jede Note auf
> der Saite, die das Diagramm an ihrem Anfang vorgibt, und lässt die passenden Saiten mitschwingen. Im Instrument-Editor
> zeigt die Zeile *Pedals* das Harfendiagramm an jedem Wechsel.

## Neu

- Zeile *Pedals* im Instrument-Editor (nur an Instrumenten mit Pedalmechanik): an jedem Wechsel das Diagramm, was sich
  ändert blau; ein Klick öffnet ein Fenster mit sieben Pedalen, *Suggest from notes* und *Remove change*. Eine Note,
  die unter dem Diagramm nicht spielbar ist, ist rot markiert.
- Schalter-Spuren eines Musters erreichen den Kern. Damit wirken auch *soft* und *practice* des Flügels im Loop.

## Geändert

- Ein Schalter kann jetzt auch −1 tragen (die Pedale stehen auf ♭, ♮ oder ♯); an und aus bleiben, wie sie waren.
- Bibliothek `InstrumentModels` 0.34.0.

## Befunde

- An 26 von 76 Stellen schreibt Fauré die Pedale enharmonisch zur Schreibweise der Noten (Sol♯ für As, Si♯ für C,
  Fa♭ für E). Die gedruckten Wechsel gehen deshalb vor; wo die Ausgabe schweigt, folgt die Spur der Schreibweise.
