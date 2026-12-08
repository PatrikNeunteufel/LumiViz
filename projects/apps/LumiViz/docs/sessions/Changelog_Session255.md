# Changelog Session 255 (2026-12-08)

> Ganze Stücke für vier Instrumente mit Kern sind geplant und begonnen: zwei Rags von Joplin für das Honky-tonk, Faurés
> Impromptu op. 86 für die Harfe, Tárregas Capricho árabe für die Gitarre und ein Peşrev für die Oud. Die Noten werden aus
> gemeinfreien Ausgaben übertragen und gegen den Scan geprüft; von Fauré stehen die ersten drei von dreizehn Seiten.

## Entschieden

- **GS1 a + b bis GS11 a** (Spielweisen_Konzept §5): Stücke, Quellen und Lizenzen, Begleitung (solo, die Oud mit Usul),
  Mutopia als Grundlage wo frei, Tempo der Rags belegt, Pedal der Rags, Notenerkennung mit Audiveris und Gegenlesen am Scan.

## Neu

- Gemeinsamer Schreiber der ganzen Stücke (`asset/loop/ganzes_stueck.py`); die Nocturne bleibt Byte für Byte gleich.
- Leser für MIDI und MusicXML; Rückprojektion mit Abgleich Lage für Lage gegen die erkannten Notenköpfe.
- Daten: *Maple Leaf Rag* und *The Entertainer* (aus Mutopia, noch nicht gegen die Erstausgaben geprüft), Fauré Takte 1–49.
- Zwei Aufträge an die Research-Werkbank: arabische Oud-Stücke mit freier Ausgabe, belegtes Tempo der Rags.

## Geändert

- `make_fluegel_loops.py` schreibt die Nocturne über den gemeinsamen Schreiber.
- `docs/audio/Spielweisen_Konzept.md` 0.111.0 (§5 Ganze Stücke), Offene Punkte 1.493.0.

## Befunde

- Die Notenerkennung findet bei Fauré die meisten Köpfe an der richtigen Lage, verliert aber rund 15 % der Töne und fast alle
  Sechzehntelpausen; der Rhythmus der Figuren wird von Hand gesetzt.
- Die Harfe kann im Loop ihre Pedale nicht über die Zeit umstellen und spielt keine Flageoletts — Vorlagen dazu folgen.
