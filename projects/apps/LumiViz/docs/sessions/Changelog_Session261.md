# Changelog Session 261 (2026-12-10)

> Joplins *Maple Leaf Rag* und *The Entertainer* spielen als ganze Stücke auf dem Honky-tonk-Klavier, geprüft gegen die
> Erstausgaben. Für Tárregas *Capricho árabe* gibt es eine klassische Gitarre mit der sechsten Saite in D.

## Neu

- Beispiel `full/maple_leaf_rag_demo` (*Maple Leaf Rag*, Stark 1899) und `full/entertainer_demo` (*The Entertainer*,
  Stark 1902) auf `honky_tonk_piano`, mit der Dynamik und den Akzenten der Erstausgaben, *Repeat 8va* im Entertainer und
  Pedal nach dem Grundschlag.
- Instrument „Classical guitar (6th in D)“ (`classical_guitar_6d`): die klassische Gitarre mit der sechsten Saite auf
  D gestimmt, für Stücke in dieser Stimmung. Noch nicht gestimmt und eingepegelt.

## Geändert

- *The Entertainer* beginnt ohne Auftakt wie im Erstdruck; vorher lagen alle Taktstriche ein Viertel daneben.
- Gezupfte Instrumente mit Saitensatz führen je Saite ihren Platz am Steg des Körpers (neuer Wert *Bridge point per
  course*); in der üblichen Stimmung klingen sie wie vorher.
- Das Honky-tonk-Klavier trägt das Genre *Ragtime*, die Oud *World*.
- Bibliothek `InstrumentModels` 0.38.0.

## Befunde

- Beide Rags stimmen Ton für Ton mit den Erstausgaben überein; Trio und letzter Teil des *Maple Leaf Rag* tragen
  keine Dynamik.
