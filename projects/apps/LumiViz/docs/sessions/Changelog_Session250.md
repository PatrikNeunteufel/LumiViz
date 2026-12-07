# Changelog Session 250 (2026-12-07)

> Diese Sitzung hat für die Blechblasinstrumente hergeleitet, wie Mundstück, Lippe und Resonator in der nächsten Fassung
> des Kerns gerechnet werden (34m-6, Punkte 1 bis 5). Am Programm ist nichts geändert.

## Entschieden

- **LR7 a:** Die Posaune wird die Conn 88H nach Braden 2006, mit Mundstück und Mundrohr; ihre gemessene Eingangsimpedanz
  wird Zielgröße.
- **LR8 a:** Die Lippe der Posaune bekommt Güte 12 und den Ruhespalt 0,141 m·Hz / f_L, bestimmt an den gemessenen
  Schwellen der Tenorposaune.
- **LR9 a:** Das Alphorn bekommt die Lippe der Trompete.

## Neu

- Herleitung `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md`.
- Fünf Proben mit Ausgabe unter `docs/modellierung/lippe-rohr/proben/2026-12-07_S250_*` (Mundstück der Posaune,
  Eingangsglied, Zeitschritt, Ruhespalt der Lippe, Alphorn) und zwei Skripte, die Kurven aus den Vektordaten einer
  PDF-Seite vermessen.

## Geändert

- `docs/audio/Instrumente_IC_Konzept.md` 0.144.0, Offene Punkte 1.485.0, README der Klasse.

## Befunde

- Braden 2006 vermisst eine Posaune vollständig, samt Mundstück und Mundrohr, und zeigt ihre gemessene Impedanz. Die
  Rechnung von LumiViz trifft Bradens eigene Rechnung an dieser Bohrung in der Lage auf 0,1–0,5 %.
- Mundstück und Mundrohr lassen sich als Glied vor dem Zylinder rechnen, mit der Lippe im selben Takt gelöst. Die
  Schwelle im Zeitschritt liegt dann bei 0,98–1,06 der Analyse, der Ton auf 2 Cent.
- Der heutige Kern kürzt die Reflexion zu früh (bis 17 % der Höhe einer Resonanz) und rechnet die Verluste des Zugs für
  eine mittlere Länge (bis 22 Cent an den Enden).
- Die Trompete braucht an der Bohrung von LumiViz einen Ruhespalt von 0,59 bis 0,30 mm an den Naturtönen 2 bis 6, um die
  gemessenen Schwellen zu treffen.
- Am Alphorn trifft die Summe der Moden die genaue Impedanz auf 0,0 Cent und 8,3 %, wenn ihre Gewichte angepasst und nicht
  negativ sind. Das Alphorn wird 3,486 m lang; der zweite Naturton liegt 59 Cent zu tief.
- Das Maß des Prüfstands Anblasschwelle aus S248 übersieht am Alphorn einen langsam wachsenden Ton; am erwarteten Ton
  gemessen trifft der Zeitschritt die Analyse auf 0,7 %.

## Tests

- Keiner gelaufen (kein Programmcode). **2021 Cases.**
