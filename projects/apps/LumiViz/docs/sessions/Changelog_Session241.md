# Changelog Session 241 (2026-12-05)

> Diese Sitzung hat 34k-8 abgeschlossen (34k-8g): die Spielweisen der gezupften Instrumente sind über den Weg der App gemessen,
> ein Ton mit dem Körper am Steg rechnet nicht mehr über sein Ende hinaus, und der Code aus 34k-8e und 34k-8f ist unter beiden
> Compilern geprüft. Dazu ist der Auftrag 40 an die Recherche-Werkbank angelegt.

## Entschieden

- **RA1 a:** Endet ein Ton am Abdämpfen, rechnet ein Kern mit dem Körper am Steg nur bis 0,1 s hinter das Ende; was der Ton
  behält, bleibt Bit für Bit dasselbe.
- **Auftrag 40 an die Werkbank** „Laute und Oud — Auslenkung oder Kraft des Zupfs“ angelegt (mit der Frage, ob ein Spieler über
  Saiten verschiedenen Zugs die Auslenkung oder die Kraft festhält); nicht gestartet.

## Neu

- Messfall `LUMIVIZ_8G_MESSUNG=<datei.md>`: alle Spielweisen an Gitarre, Laute und Oud über Planung und Rechenkern — Lautheit,
  Spitze, lautester Einzelton, Rechenzeit zerlegt in Kern, Faltung und Ton
  (`docs/modellierung/gezupfte-saite/proben/2026-12-05_S241_spielweisen_app_messfall.md`).
- Prüffall „34k-8g-1b RA1 a“: der Ton mit Ende gegen den Ton ohne Ende, von Hand abgedämpft.

## Geändert

- Gezupfte Töne mit dem Körper am Steg rechnen 3,8- bis 6,8-mal schneller, wenn sie ein Ende haben (Gitarre: eine Note 0,43 statt
  1,28 s, ein Strum aus fünf Tönen 2,2 statt 5,1 s auf einem Thread). Der Klang ändert sich nicht.
- Die Quelle von *Displacement at release* nennt für Laute und Oud 4 mm (`InstrumentModels` 0.31.1).
- Konzept 0.132.0 (Teilplan 34k-8g, RA1 a, 34k-8 erledigt), Herleitung 1.23.0, Übernahme-Journal 0.28.0 (J87), Offene Punkte
  1.472.0.

## Befunde

- Der Weg der App trifft den Kern-Messfall 8d-6 auf 0,1 LU (Palm mute, Tapping, Flageolett, Up, Hammer-on, Pull-off).
- Rechenzeit der Kette mit Taktprobe: fest 0,71 %, Bend 1,12 %, Vibrato 1,22 % der Echtzeit.
- Für 34k-9 vorgemerkt: an der Gitarre liegt die Spitze des Strum Up 3,7 dB über der des Strum Down.

## Tests

- Release-clang über das in 8g Geänderte 37 / 37; Testing-MSVC über die Leser von 8e und 8f 473 / 473 (530 454 Prüfungen);
  kein voller Lauf; 1995 Cases.
