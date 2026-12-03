# Changelog Session 232 (2026-12-03)

> Diese Sitzung hat den Körper der Laute nach LK5 a gebaut, den Bass der Laute geschlossen, die Rechenzeit der gezupften
> Saite ohne Änderung am Klang etwa halbiert und 34k-7f abgeschlossen — damit ist die Schnittfolge 34k-7 fertig.

## Entschieden

- **LK6 a:** Dämpfung und Güte der Luft der Laute am Netz des Körpers neu angepasst (ändert LK5 a).
- **LH1 a:** Spanne der Lautheit der Laute 15,4 LU bekannte Abweichung mit Wert; Bass der Laute als offener Punkt.
- **LH2 a:** Woodhouse 2017 vor dem Abschluss des Bassbefunds lesen — gelesen, nichts je Chor an der Laute, Bass geschlossen.
- **RK1 a:** die Schleife ohne Änderung am Ergebnis schneller bauen; Grenze 4,6 % für eine Saite ohne Mitschwingen bleibt.
- **RK2 a:** Merkwerte der Quelle je Saite, Moden skalar und mit AVX zur Laufzeit; Reste über 4,6 % bekannte Abweichung.

## Neu

- `zupf/ModenSchritt` (`InstrumentModels` 0.24.0): die Moden der Schleife skalar oder mit AVX (256-Bit-Intrinsics, CPUID, kein
  FMA), Bit für Bit gleich; `welleBei` mit den Merkwerten in der Hand.
- Tests: „Luftraum die mitgelieferte Laute“ prüft LK1 a ganz (Terzbänder, Spitzen, Breiten, bekannte Abweichungen mit Wert);
  „RK2 a: die Moden skalar und mit AVX Bit fuer Bit gleich“; Messfall „RK1 Messfall“ (`LUMIVIZ_RK1_MESSUNG`, `LUMIVIZ_RK1_MAL`).
- Proben `proben/2026-12-03_S232_laute_feinnetz.*`, `…_messung_laute_koerper_alt|neu.*`, `…_laute_taste60.*`,
  `…_rk1_modenschleife.*`, `…_rk1_rechenzeit_vorher|nachher.md`, `…_rk2_rechenzeit_sse2|avx2|nachher.md`,
  `…_messung_abschluss*`.
- Quelle `Woodhouse_2017_DampingNonlinearityPluckedStrings_ActaAcust103.pdf` unter `…\cmake\quellen\gezupfte-saite\` (Index neu).

## Geändert

- `make_laute.py`, Bauplan und Körper der Laute (87 Moden); README der Körper.
- `zupf/Schleife.cpp` (RK1 a: `__restrict`, lokale Grenzen, Lanes; RK2 a: Moden über `ModenSchritt`, Merkwerte je Saite).
- `werte/zupf_pruefstand.txt`, `werte/zupf_mitschwingen.txt` (nur die Lautenfälle); SR1 a mit den Stichproben der neuen Laute.
- Konzept 0.116.0, Offene Punkte 1.460.0, Bericht S230 1.5.0, `InstrumentModels.md` 0.24.0, `Solution.json`.

## Befunde

- Laute Taste 60: der Grundton koppelt an die Deckenmode 264 Hz (η 0,024); am gemessenen Instrument läge das an Taste 61.
- Rechenzeit: fast alles in den Moden der Körperdatei (rund 0,045 % je Mode vorher); der Aufbau je Note sind die Auswertungen der
  Quelle, nicht die FFT; an Cembalo T29 hat das Umlauf-Filter 101 Glieder.
- Am heutigen Kern halten Cembalo, Harfe, Gitarre GZ14 a; Saite und starrer Steg ≤ 2,1 Cent überall.

## Tests

- Eng `*34k-7*,*InstrumentModels 34d*,*Instrument Quellen*,*Instrument Stimmen*,*Instrument-Creator*,*34k-3*,*VL7 a*,*InstrumentModels 34k*,*InstrumentCore*,*HM2 a*,*RK2 a*`
  87 / 87 unter Release-clang und Testing-MSVC; `*Loop Koerper*` ohne `*KQ18 Drehfeder*,*KQ20*` 83 / 83 unter beiden; kein
  voller Lauf; 1962 Cases.
