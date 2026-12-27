# Changelog Session 313 (2026-12-27)

> Neues Build-System und neuer Sichttest-Tester sind eingebunden; für die gerechneten Streicher stehen die Werte der Saiten fest.

## Geändert

- **CMakeCraft v0.21.0** (vorher v0.20.0).
- **Deutsche Oberfläche:** die Übersetzung baut jetzt der Schritt von CMakeCraft (`LumiViz.Core_TRANSLATIONS`, UBS1 a). Der eigene
  Bauschritt `language/Language.cmake` ist entfallen. Am Programm ändert sich nichts.
- **Sichttest v0.5.0** (Schnittstelle S 2.0): `SichttestControl2.dll`, englische Namen, Schlüssel `value` statt `wert`.

## Neu

- **Werte der 16 Streichersaiten (36-4, begonnen):** Zug, Masse, Steife, Verlust und Torsion mit Quelle, Bericht
  `docs/modellierung/bogen-saite/2026-12-27_S313_saiten.md`. Entscheide BO7 a (Verlust nach der Regel der Cellosaiten) und BO8 a (Steife des
  Kontrabasses aus den gezupften Iowa-Tönen), `docs/audio/Instrumente_IC_Konzept.md` §6b (0.197.0). Noch kein Code im Programm.

## Prüfung

- Release-clang und Testing-MSVC ganz gebaut. `UnitTests` 1124 / 1124 unter beiden.
- Gezielt Sichttest-Start, Sprache, Loop-Spieler: 40 / 40 unter clang, 39 / 40 unter MSVC. Der rote Fall `Loop panel 29d` hängt an der
  Rechnerlast und ist mit freien Kernen dreimal grün.
- Die echte DLL v0.5.0 verbindet sich mit dem Tester (Release-clang).
- Umlauf-Filter: mit Reihen vierten Grades halten Cello D und Kontrabass G über 24 Lagen (höchstens 0,23 Cent, Abklingen 9,4 %).
- Nicht gelaufen: übrige `IntegrationTests`, `ReferenceTests`, Debug, der GitHub-Lauf, eine Sichttest-Liste am Bildschirm.

## Offen / Plan für die nächste Session

- 36-4 zu Ende: Filter aller 16 Saiten, Schleife mit der Bogenstelle, Vibrato ohne Pegeländerung.
