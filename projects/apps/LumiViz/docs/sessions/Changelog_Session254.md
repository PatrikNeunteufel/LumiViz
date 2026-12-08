# Changelog Session 254 (2026-12-07/08)

> Die Harfe rechnet ein Viertel schneller: Ihre mitschwingenden Saiten koppeln nur noch an die Resonanzen des Körpers bis
> 2 kHz. An Gitarre, Laute und Oud hätte dieselbe Grenze den Klang zu stark verändert oder zu wenig gespart; sie rechnen wie
> bisher.

## Entschieden

- **LS3-2-1 a:** Die Grenze wird je Instrument bestimmt — die kleinste, die den Klang an allen gemessenen Tasten so wenig
  ändert wie an der Harfe (−40 dB, 0,02 LU, 0,1 dB im Nachklang).
- **LS3-2-2 a:** Die Grenze ist ein Wert des Instruments (*Sympathetic strings: body modes up to*), im Creator sichtbar.
- **LS3-2-3 a:** Nur die Harfe trägt eine Grenze (2 kHz); Laute und Oud hätten nur 7 bzw. 15 % gespart.

## Neu

- Wert *Sympathetic strings: body modes up to* (Hz, 20 000 = alle) am Kern der Zupfinstrumente.
- Messfälle LS3 über Harfe, Gitarre, Laute, Oud und LS3-2 Zeit (abwechselnd gemessene Rechenzeit).

## Geändert

- Die fünf mitgelieferten Zupfinstrumente tragen den neuen Wert (Harfe 2000, sonst 20 000).
- Bezüge mit Mitschwingen und Pedalen, Werte der Loops (Harfe, Demo der Zupfinstrumente) neu.
- `docs/audio/Spielweisen_Konzept.md` 0.110.0, Offene Punkte 1.492.0, Bericht Rechenzeit der Harfe §5.

## Befunde

- Harfe 45 / 64: 38 → 28 % bzw. 36 → 27 % der Echtzeit; am Hörort ändert sich der Klang um höchstens 0,08 LU.
- An Gitarre und Laute tragen die Resonanzen zwischen 2 und 4 kHz hörbar zum Mitschwingen bei (bis −25 dB Abstand), nicht der
  Einklang einzelner Saiten.

## Tests

- Eng unter Release-clang grün, Testing-MSVC und voller Lauf nicht gefahren; 2028 Cases.
