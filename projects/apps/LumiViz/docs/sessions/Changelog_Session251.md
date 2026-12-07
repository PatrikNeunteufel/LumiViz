# Changelog Session 251 (2026-12-07)

> Diese Sitzung hat für die Blechblasinstrumente hergeleitet, auf welchen Tasten das Alphorn seine Naturtöne spielt und
> wie das Schmettern in der nächsten Fassung des Kerns gerechnet wird (34m-6, Punkte 6 und 7). Am Programm ist nichts
> geändert.

## Entschieden

- **LR10 a:** Zielton der Taste des n-ten Naturtons am Alphorn ist n · Fis1 (46,249 Hz); gestimmt wird am klingenden Ton
  im Dauerzustand.
- **LR11 a:** Der zweite Naturton (Taste Fis2) klingt so hoch, wie die Lippe ihn stellt, und wird als bekannte Abweichung
  geführt; ein Auftrag an die Werkbank sucht Messungen dazu.
- **LR12 a:** Das Schmettern rechnet die Geschwindigkeit der hinlaufenden Welle ohne ihren Gleichanteil.
- **LR13 a:** Die Stärke des Schmetterns folgt dem Brassiness-Potential der ganzen Bohrung, je Zuglage oder Griff.

## Neu

- Herleitung `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §6 (Naturtöne auf ihren Tasten) und §7
  (Schmettern).
- Drei Proben mit Ausgabe unter `docs/modellierung/lippe-rohr/proben/2026-12-07_S251_*` (Tasten des Alphorns,
  Schmettern, Brassiness-Potential).

## Geändert

- `docs/audio/Instrumente_IC_Konzept.md` 0.145.0, Offene Punkte 1.486.0, README der Klasse.

## Befunde

- Jeder Naturton des Alphorns bis zum 22. hat eine eigene Taste. Die Naturstimmung liegt bis 49 Cent neben der Taste
  (11. Naturton, Alphorn-Fa).
- Jeder Naturton außer dem zweiten lässt sich auf seine Tonhöhe stellen. Der zweite bleibt 43 bis 86 Cent zu tief, weil
  die Resonanz der Bohrung dort 115 Cent unter der Reihe liegt.
- Der klingende Ton liegt 5 bis 25 Cent unter dem Ton an der Anblasschwelle und wandert mit dem Blasdruck. Die Bohrung
  wird deshalb am klingenden Ton gestreckt; das führt auf 3,46 bis 3,47 m.
- Die Naturtöne 7 bis 9 sprechen nur in einem engen Bereich des Blasdrucks an, und die tiefen Naturtöne brauchen Sekunden
  bis zum stehenden Ton. Beides wird mit dem Weg der Expression (LR6) entschieden.
- Die Tonverschiebung des Schmetterns an der Schwelle kommt vom Gleichanteil der hinlaufenden Welle. Ohne ihn liegt der
  Ton wie im linearen Lauf, das Schmettern bleibt gleich.
- Das Brassiness-Potential der Posaune aus ihrer Bohrung ist 0,67 bis 0,69 (Quelle 0,70); die Schleife trägt davon im
  Zylinder nur 0,41 bis 0,51. Das Alphorn liegt bei 0,25.

## Tests

- Keiner gelaufen (kein Programmcode). **2021 Cases.**
