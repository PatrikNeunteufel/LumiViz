# Changelog Session 230 (2026-12-01)

> Diese Sitzung hat 34k-7f begonnen: Tonhöhe, Lautheit, Abklingen und Rechenzeit der fünf gezupften Instrumente am gebauten Kern.

## Neu

- Messfall „InstrumentModels 34k-7f Messfall“ (`LUMIVIZ_34K_MESSUNG=<datei.md>`, dazu `LUMIVIZ_34K_NUR`, `LUMIVIZ_34K_KOERPER`, Probe `LUMIVIZ_34K_FEINZUG=1`).
- Bericht `docs/modellierung/gezupfte-saite/2026-12-01_S230_zielgroessen_gebauter_kern.md` mit den offenen Vorlagen EK1 und VG1.
- Proben `proben/2026-12-01_S230_messung_*.md`, `proben/2026-12-01_S230_gitarre_admittanz_grundton.py` / `.txt`.

## Befunde

- Lautheit nach KQ36 a: Gitarre 12,0 / 11,9 / 1,8, Laute 13,2 / 8,4 / 2,2, Cembalo 5,9 / 3,0 / 0,6, Harfe ab D2 11,5 / 11,5 / 1,6 LU — halten; Oud
  18,5 / 14,3 / 3,0 LU verfehlt wie bekannt (KQ45 a).
- Harfe mit starrem Steg (S224) geklärt: Bells Tabelle nennt ganze Hertz (61 statt 61,74 Hz gibt die −20,7 Cent an Taste 36); dieselbe Ursache
  an der Gitarre (Saite 1 +6,5 Cent). Nicht behoben, EK1 offen.
- GZ9 a an g34 geprüft: die gemessene Mobilität verlangt die Verstimmung des Grundtons (Modell 0,94 der Messung um 200 Hz, 0,79 um 98 Hz).
- Rechenzeit einer Saite über der Grenze aus GZ8 a (nicht in Ruhe gemessen).

## Geändert

- Konzept 0.106.0, Offene Punkte 1.450.0, Herleitung S205 1.14.0, `CLAUDE.md`. Kein Programmcode.
