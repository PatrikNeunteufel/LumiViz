# Changelog Session 234 (2026-12-03)

> Diese Sitzung hat die Artikulationen am Kern der gezupften Saite hergeleitet (34k-8a): Up und Down, Palm mute, Flageolett,
> Tapping, Hammer-on, Pull-off und Slide — je mit Modell, Wert, Belegkraft und Probe. Kein Programmcode.

## Entschieden

- **ZG5 a:** Flageolett ohne Dämpfer im Ring — die Saite wird nur an den Teiltönen mit Knoten am Finger angeregt (n Bilder der
  Zupfkraft), der Rest läuft je Note mit den Moden des Körpers als kurzer Stoß dazu.
- **ZG6 a:** Up spiegelt den Winkel des Zupfs; *Up level* ist ein Versatz der Anschlagstärke (Auslenkung und Neigung), Vorgabe 0 dB.
- **ZG7 a:** Palm mute als Widerstand über die Auflage der Hand; der Ring der Saite nahe am Steg an drei Punkten geteilt.
- **ZG8 a:** Hammer-on und Tapping aus der Saitenlage des Instruments mit Fingertempo 2 m/s; Pull-off als Zupf am alten Bund
  (1,7 mm unter 60°); Slide mit 2 dB je Slide am Saitenende.

## Neu

- Prüfstand `docs/modellierung/gezupfte-saite/proben/2026-12-03_S234_artikulationen.py`: die Saite als Kette mit Dämpfern und
  Kräften an beliebigen Punkten; ohne Punkte gleich dem Bezug S222 auf 10⁻¹³. Ausgaben `…_S234_artikulationen_<teil>.txt`.
- Probe `2026-12-03_S234_legato_sprung.py`: der Sprung der Saitenlänge im Ring gegen die Saite.
- Bericht 39 der Werkbank (`recherche/2026-12-03_S234_artikulationen_werkbank.md`), gegengelesen an zwei Seitenbildern; sechs PDFs
  unter `…\cmake\quellen\gezupfte-saite\`, Index der Quellen neu.

## Geändert

- Herleitung der gezupften Saite 1.17.0: neuer Abschnitt §10a „Artikulationen“.
- Konzept 0.123.0 (ZG5 a–ZG8 a, 34k-8a erledigt), Offene Punkte 1.464.0.

## Befunde

- Der gespiegelte Anschlag ändert die Lautheit nicht (Gitarre Median 0,0 LU), einzelne Teiltöne bis 4,7 dB.
- Ein Punktdämpfer weit vom Steg trägt im Ring nicht: die Steifheit der Saite sitzt im Umlauf-Filter an einer Stelle, der Knoten
  hoher Teiltöne liegt bis rund 1 cm neben dem Finger.
- Beim Verlängern der Saite (Pull-off) liegt der Ring aus 34k-8c an einzelnen Teiltönen bis 6 dB neben der Saite; beim Verkürzen
  ist er im Mittel gleich.
- Bericht 39 belegt die Saitenlage (Gitarre, Laute, Oud). Fingertempo, Auslenkung beim Pull-off, Lage der dämpfenden Hand,
  Liegedauer beim Flageolett und der Verlust an der Fingerkuppe sind nicht belegt.

## Tests

- Kein Testlauf (kein Programmcode); 1969 Cases wie nach S233.
