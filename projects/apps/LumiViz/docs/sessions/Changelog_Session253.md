# Changelog Session 253 (2026-12-07)

> Diese Sitzung hat den Bau der nächsten Fassung des Blech-Kerns geplant und die lange Wartezeit beim Abspielen der
> gezupften Beispiele behoben: Ein Loop beginnt jetzt, sobald die Rechnung dem Spielen sicher vorausläuft, und das
> Loop-Panel zeigt, wie lange es noch dauert. Die Rechenzeit der Harfe ist zerlegt; ein erster Hebel (Threads) ist gebaut.

## Entschieden

- **LR24 a, LR25 a** (34m-7): Die Resonanzen des Alphorns entstehen beim Laden aus der Bohrung; die Ruhespalte der Lippen
  stehen als Gesetz mit drei Werten in der Tafel.
- **LS1 a, LS1-1 a:** Beim Warten zeigt das Loop-Panel einen Balken nach der geschätzten Rechenzeit und die Restzeit.
- **LS2 a, LS2-1 a:** Die Töne werden in der Reihenfolge gerechnet, in der sie gebraucht werden; Play beginnt, sobald jeder
  Ton nach der Schätzung rechtzeitig fertig ist; fehlt doch einer, hält der Loop kurz an.
- **LS3-1 a:** Gerechnet wird auf so vielen Threads, wie der Rechner Kerne hat (weniger eins), nicht auf allen logischen.
- **LS3-2 a:** Die mitschwingenden Saiten koppeln nur an die Resonanzen des Körpers bis 2 kHz (noch nicht gebaut).

## Neu

- Loop-Panel: Balken und „Preparing sounds… 45 % · about 12 s left“, beim Spielen „computing sounds“ / „waiting for sounds“.
- Ein verworfener Auftrag hört mitten im Harfenton auf, statt ihn bis zu 30 s zu Ende zu rechnen.
- Tests `test_LoopVorab.cpp`, `test_LoopStart.cpp` (Messfall Wartezeit), Messfall LS3 in `test_InstrumentModelsZupfBezug.cpp`.
- Bericht `docs/modellierung/gezupfte-saite/2026-12-07_S253_rechenzeit_harfe.md`.

## Geändert

- `docs/audio/Instrumente_IC_Konzept.md` 0.149.0 (Teilplan 34m-7), `docs/audio/Spielweisen_Konzept.md` 0.109.0, Herleitung
  S250, Offene Punkte 1.491.0.

## Befunde

- Die Wartezeit hing an der Harfe: ein Ton klingt 16–23 s nach und braucht dafür 55–70 % der Echtzeit. Jetzt beginnen die
  Nocturne nach 0,2 s statt 7,9 s, Oud und Gitarre nach 1–2 s, die Demo der Zupfinstrumente nach rund 16 statt 20 s.
- Die Rechenzeit der Harfe verteilt sich auf die Saiten (41 %) und ihre Kopplung an den Körper (40 %); kein Weg ohne Änderung
  am Klang bringt sie unter 20 % der Echtzeit. Auf 15 statt 31 Threads rechnet ein Harfenton 23 statt 37 s.

## Tests

- Eng unter Release-clang und Testing-MSVC grün, kein voller Lauf; 2027 Cases.
