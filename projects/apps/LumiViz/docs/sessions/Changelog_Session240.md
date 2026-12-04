# Changelog Session 240 (2026-12-04)

> Diese Sitzung hat die gezupften Instrumente des Kerns in die App gebracht (34k-8e) und ihre Fenster nachgezogen (34k-8f):
> Gitarre, Laute und Oud nehmen ihren Saitensatz aus dem Kern, Spielweise und Ketten gehen als ein Auftrag an den Kern, und
> Editor, *Chords* und Creator kennen die Grenze der Bünde. Offen ist der Abschluss 34k-8g.

## Entschieden

- **EX1 a:** Expression wirkt an einem Kern, der die Saiten spielt, nicht — wie an einer Saite ohne Tonabnehmer (SF6 a).
- **GR1 a:** Laute und Oud bekommen gerechnete Griffbilder nach S-T4 a bis zum 12. Bund; ein Wächter bindet ihre Stimmung an den
  Kern.
- Skizze der Zeile *Tuning* eines Instruments des Kerns gebilligt (Konzept §6a).

## Neu

- Ein Instrument mit einer Kern-Schicht `pluckedString` (Gitarre, Laute, Oud) übernimmt beim Laden leere Saiten, Mensur,
  bundlos und die Grenze der Bünde aus dem Kern; die `.lvinst` trägt davon nur Capo, Saitenwahl und Strum.
- Der Kern bekommt je Ton Richtung, Palm mute, Tapping und Flageolett; eine Kette mit Hammer-on, Pull-off und Slide geht als ein
  Auftrag mit mehreren Noten, Bend und Vibrato als Spuren.
- Akkord-Sammlungen `lute` und `oud` (je 468 Griffbilder).
- Zeile *Tuning* im Creator: „From core: …“, der Satz gesperrt, *Frets* angezeigt; Capo und *String choice* bleiben frei.
- Tests: `test_LoopZupfKern.cpp` (sieben Fälle), Hilfe `ZupfInstrument.hpp`; Bilder mit `LUMIVIZ_EDITOR_KERN_BILD`,
  `LUMIVIZ_CHORD_KERN_BILD`, `LUMIVIZ_CREATOR_KERN_BILD`.

## Geändert

- Eine Note ist bis zur Grenze des Instruments greifbar (ohne Grenze wie bisher 24 Bünde ab dem Capo) — Saitenwahl, Tabs,
  Flageolett, Griffbilder.
- Der Bund eines Flageoletts geht mit der gegriffenen Stelle an den Kern (vorher die klingende).
- Schichten mit *Follow string* gleiten und schwingen mit *Slide time* und Vibrato des Kerns, wenn ein Kern die Saite ist.
- Die Lanes im Editor folgen bei einem Kern, der die Saiten spielt, seiner Auskunft (Vibrato ja, Pitch und Expression nein).
- Keine mitgelieferte Datei klingt anders: `Loop Werte`, `Klangfassung` und Flügel-Bezug unverändert.
- Konzept 0.131.0, Offene Punkte 1.471.0.

## Tests

- Enger Filter über die Leser unter Release-clang 443 / 443 (nach 8e) und 365 / 365 (nach 8f); kein Testing-MSVC, kein voller
  Lauf; 1993 Cases.
