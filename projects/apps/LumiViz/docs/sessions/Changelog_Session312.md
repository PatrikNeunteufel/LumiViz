# Changelog Session 312 (2026-12-26)

> Für die gerechneten Streicher steht fest, wie der Bogen an der Saite reibt; am Programm selbst hat sich nichts geändert.

Session 312 lief neben der Übersichtssitzung 311 und bearbeitete nur den Teilschritt 36-3.

## Neu

- **Prüfstand der gestrichenen Saite (36-3):** ein eigenes Programm unter `docs/modellierung/bogen-saite/proben/`, kein Code im
  Programm. Es rechnet die Saite mit Torsion, Biegesteife und Verlust und darauf drei Reibgesetze. Bericht:
  `docs/modellierung/bogen-saite/2026-12-26_S312_pruefstand_reibung.md`.
- **Entscheid BO6 a:** der Kern `bowedString` rechnet die Reibung thermisch-elastoplastisch nach van Walstijn u. a. 2026
  (`docs/audio/Instrumente_IC_Konzept.md` §6b, 0.196.0).
- **Messdaten Zenodo 17782538** verdichtet abgelegt (`…\cmake\samples\Klasse 3 - Bogen-Saite\Lampis_Zenodo17782538\verdichtet_S312`,
  Archiv und Index nachgezogen).

## Prüfung

Die Saite ohne Bogen liegt höchstens 0,006 Cent und 0,8 % in der Güte neben der Formel (44,1 / 48 / 96 kHz). Abb. 3b und 3c aus
Galluzzo u. a. 2017 sind zu 89,7 % und 85,6 % der Zellen getroffen, mit dem Cellokörper der Quelle am Steg. An 6400 gemessenen
Strichen trifft das thermische Gesetz 79 bis 83 % der Punkte, die klassische Kurve 69 bis 77 %, die rekonstruierte 68 bis 76 %.
Kein Bau und kein Testlauf des Programms: es wurde nichts daran geändert.

## Offen / Plan für die nächste Session

- 36-4 (Saiten der vier Instrumente) nach dem Teilplan, mit Opus.
- Aus 36-3 offen: Rechenzeit des thermischen Lösers (im Prüfstand 4,6 % der Echtzeit allein für die Reibung, vorzulegen in 36-7),
  Konstanten für andere Saiten als die Cello-G-Saite, Ansatz nach Lampis und Guettler-Diagramme, Werte der gemessenen Saite Typ B.
- Auftrag Patrik: den neuesten Stand von CMakeCraft verwenden (v0.21.0) und prüfen, ob am Sichttest-Helper oder an der DLL der
  Sichttest-Steuerung etwas anzupassen ist, seit der Code englisch ist. Im Sync `sync_sichttest` liegen acht ungelesene
  Nachrichten für LV.
