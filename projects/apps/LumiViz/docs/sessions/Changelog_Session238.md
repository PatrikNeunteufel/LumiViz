# Changelog Session 238 (2026-12-04)

> Diese Sitzung hat Up / Down am Kern gebaut (34k-8d-5) und mit dem Abschluss 34k-8d-6 begonnen. Ein Messfall aller
> Artikulationen im Weg des Programms fand zwei Befunde: Der glatte Slide der Oud rechnete langsamer als Echtzeit (behoben), und
> die linke Hand ist an Laute und Oud viel zu laut (offen, nächste Sitzung).

## Entschieden

- **UD1 a:** *Up level* −40 … 0 dB — Up schlägt höchstens so stark an wie Down.
- **M8d6 a:** 8d-6 baut einen Messfall aller Artikulationen an Gitarre, Laute und Oud mit Körper (Lautheit, Abklingen,
  Rechenzeit).
- **UB1 a:** der Grundton der Saite wird halbiert gesucht, und der Umlauf beim Gleiten kommt aus dem Raster, aus dem das Glied
  gestimmt ist.
- **LI1 a:** die linke Hand an Laute und Oud klärt die nächste Sitzung mit Fable; 8d-6 bleibt so lange offen.

## Befunde

- Am Kern mit Körper halten Palm mute (−3,2 … −10,3 LU gegen Down), Up (−0,46 … +0,43 LU), Bend und Vibrato (−0,2 … +1,4 LU) und
  der Slide mit Bünden.
- Der glatte Slide der Oud brauchte bis 156 % der Echtzeit, der Aufbau eines Slide bis 4 s: der Grundton wurde je Aufruf der Reihe
  nach auf einem 0,5-Hz-Raster gesucht, beim Gleiten alle 0,25 ms über die ganze Note.
- Die linke Hand liegt an Laute und Oud weit über der Messung S136: Hammer-on im Median +11,0 / +8,6 dB (gemessen +3,3),
  Pull-off +9,2 / +5,0 dB (+2,7), Tapping einzelner Saiten bis 20 LU lauter als der Zupf. An der Gitarre hält sie
  (+2,4 / +2,8 dB). Weder das Tempo des Fingers noch die Auslenkung des Zupfs bringt es allein ins Ziel.
- Das Flageolett liegt an vier Stellen nur 1–2 dB unter der leeren Saite.

## Neu

- *Up level* (`upLevel`) am Kern `pluckedString`; eine Note mit Richtung Up spiegelt den Winkel des Zupfs.
- Bezugsteil Up / Down in `proben/2026-12-03_S235_bezug_artikulationen.py`, `werte/zupf_artikulationen.txt` ergänzt.
- Messfall `LUMIVIZ_8D6_MESSUNG`, Ergebnis `docs/modellierung/gezupfte-saite/proben/2026-12-04_S238_artikulationen_messfall.md`;
  Messfälle `LUMIVIZ_8D6_ZEIT` und `LUMIVIZ_8D6_HAND`.
- Fälle „34k-8d-5 Up gegen den Bezug“, „34k-8d-5 Up am starren Steg, Harfe und Cembalo ohne“, „34k-8d-6 Grundton der Saite
  halbiert gesucht wie der Reihe nach“.

## Geändert

- Der glatte Slide der Oud rechnet wie die gehaltene Note (Oud 60: 1,8 statt 121 % der Echtzeit, Aufbau 0,15 statt 1,39 s);
  der Aufbau eines Slide mit Bünden an der Gitarre 0,08 statt 0,83 s.
- `InstrumentModels` 0.29.0 (Up / Down), 0.30.0 (UB1 a).
- Konzept 0.128.0, Herleitung der gezupften Saite 1.21.0 (§10a), Offene Punkte 1.468.0, Modul-Doku `InstrumentModels` 0.30.0.

## Tests

- Enger Filter unter Release-clang 169 / 169 und Testing-MSVC 169 / 169; kein voller Lauf; 1985 Cases.
