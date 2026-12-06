# Changelog Session 244 (2026-12-06)

> Diese Sitzung hat die Stufe 34k abgeschlossen. Die fünf gezupften Instrumente sind jetzt alle gestimmt und haben ihren Pegel:
> Cembalo, Harfe, Gitarre, Laute und Oud. Dazu kommen Loops, ein Beispiel, eine Hörliste und ein Fall für den Creator. Ein Fehler
> im Saitenplan ist behoben, und der volle Lauf ist unter beiden Compilern grün.

## Entschieden

- **LP4 a:** Für die Harfe gilt beim Wächter der Lautheit über den Umfang ab D2 die Grenze 22 LU, gemessen an der TU-Harfe
  (KQ34 a). Gemessen sind 20,7 LU.
- **ZL1 a:** Gitarre, Laute und Oud spielen im Muster *Techniques* alle Spielweisen nacheinander. Harfe und Cembalo haben kein
  *Techniques*, weil Artikulationen dort nicht wirken. Ihr Nachklingen kommt aus dem Sustain.
- **KR1 a:** Der Fall zur Rechenzeit meldet nur Zahlen und hat keine Grenze.
- **HA1 a:** Der Vergleich „Harfe Auswahl gegen alle Saiten“ ist nicht in der Hörliste. Die Messung aus S228 hat die Frage
  beantwortet.

## Neu

- Loops der Nuancen für alle fünf Instrumente unter `asset/loop/modelled_instruments/`.
- Das Beispiel `plucked_strings_demo.lvloop` (Folk), geschrieben von `make_zupf_loops.py`.
- Hörliste `zupf_34k` mit 75 Klängen und 64 Punkten. Sie löst die IC-Liste `02_zupf_saite` ab.
- Testfälle:
  - Hörproben und Rechenzeit der Zupfinstrumente
  - Spielweisen und Sustain in den Loops
  - Anschlagstufe am Kern mit Saitensatz
  - Creator der Laute
- Im Bericht der Klasse 2 der Abschnitt „Luftraum und Steg gegen `korpusImpulsantwort`“.

## Geändert

- Laute, Oud und Harfe sind gestimmt, damit alle fünf. Die Tafel des Umlauf-Filters ist geordnet (`InstrumentModels` 0.32.1).
- Die Pegel aller fünf liegen auf dem Bezug. `loop_werte.txt` und `klangfassung.txt` sind nachgeführt.
- Katalog und Credits haben die fünf Instrumente.
- `Solution.json`: `InstrumentBody` steht jetzt auf 0.29.0.
- Die IC-Vorlage der Klasse 2 unter `harvest/` ist gelöscht. Wer sie braucht, holt sie aus Commit `0829797b`.
- Konzept 0.137.0, Offene Punkte 1.477.0, Journal 0.29.0 (J88–J90).

## Behoben

- Der Saitenplan setzt jetzt die Anschlagstufe. Seit 34k-8e spielten Gitarre, Laute und Oud in einem Loop jede Note gleich stark
  in der Klangfarbe. Die Pegel der drei Instrumente sind neu gemessen.

## Tests

- Voller Lauf 2002 / 2002, 0 Skips, unter Release-clang und Testing-MSVC.
