# Changelog Session 242 (2026-12-05)

> Diese Sitzung hat den Bericht 40 der Recherche-Werkbank abgeholt („Laute und Oud — Auslenkung oder Kraft des Zupfs“) und die
> Frage aus LI3 a neu entschieden: Laute und Oud zupfen weiter mit 4 mm. Am Klang ändert sich nichts.

## Entschieden

- **LI3 a bestätigt:** Für Laute und Oud ist weder Auslenkung noch Kraft des Zupfs gemessen. Die 4 mm der Gitarre bleiben
  übertragen. Gleiche Energie (5,8 / 5,7 mm) und gleiche Kraft (8,4 mm fest oder 2,2 N je Saite) sind am Kern gerechnet und
  verworfen. Kippt, sobald eine Messung an Laute oder Oud vorliegt oder der Volltext von Chadefaux u. a. 2020 / 2023 zeigt, dass
  dieselben Spieler über Saiten verschiedenen Zugs die Kraft halten.

## Neu

- Bericht der Werkbank mit Kopf: `docs/modellierung/gezupfte-saite/recherche/2026-12-05_S242_zupf_laute_oud_werkbank.md`.
- Probe mit allen Zahlen: `docs/modellierung/gezupfte-saite/proben/2026-12-05_S242_li3_optionen.md`, Skript
  `2026-12-05_S242_li3_spanne.py` (Lautheit über den Umfang je Übertragung aus der Messung S232).
- Der Messfall `LUMIVIZ_8D6_HAND` nimmt `LUMIVIZ_8D6_HAND_MM=<mm,…>` und `LUMIVIZ_8D6_HAND_KRAFT=<N>`.

## Geändert

- Kopfkommentar von `Zupf.hpp`: Laute und Oud 4 mm (stand noch auf 2 mm).
- Konzept 0.133.0, Herleitung 1.24.0, Offene Punkte 1.473.0.

## Befunde

- Nur 4 mm halten die linke Hand beider Instrumente im Band der Messung S136 (Hammer-on / Pull-off Laute +1,8 / +2,1 dB, Oud
  +3,9 / +3,7 dB); mit 5,8 mm oder 2,2 N je Saite fällt der Hammer-on der Laute auf +0,4 / +0,3 dB, mit 8,4 mm an beiden unter
  null.
- Die Kraft je Saite brächte die Spanne der Laute unter 15 LU (14,2 statt 15,4) und öffnete die der Oud von 18,5 auf 21,1 LU.
- Der Zupfwinkel steht gegen die Senkrechte der Decke: mit 8,4 mm läge die Laute am 9. Bund rechnerisch an den Bünden.
- Chadefaux u. a. 2012 S. 852 passt in sich nicht (4 mm an 260 N geben wenigstens 8,5 mJ, genannt ist 1 mJ).

## Tests

- Der erweiterte Messfall unter Release-clang mit Variablen 1 / 1 (403 Prüfungen), ohne Variablen unter beiden Compilern
  1 / 1; kein weiterer Lauf; 1995 Cases.
