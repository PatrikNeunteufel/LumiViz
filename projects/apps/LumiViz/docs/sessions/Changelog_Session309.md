# Changelog Session 309 (2026-12-25 bis 2026-12-26)

> Die englische Codebasis ist auf Patriks Rechner geprüft: Klang, Bilder und Testergebnisse sind gleich geblieben.

## Geändert

- **README zweisprachig:** `README.md` ist englisch, `README.de.md` deutsch. Commit-Messages sind ab jetzt englisch.
- **Anleitungen nachgezogen:** Preset-Anleitung, Preset-Quickstart und ConfigPanel-Guide nennen die deutschen Namen der Oberfläche.
  `BUILDING.md` nennt BASSmix, den Bau von Lua 5.4.2 und CMake ab 4.2 für die Presets von Visual Studio.
- **Modul-Doku und Konzepte** nennen die englischen Namen aus dem Code (rund 536 Stellen in 37 Dokumenten).
- **CMakeCraft v0.16.4:** Das Preset `windows-vs-base` nennt den Generator „Visual Studio 18 2026“, die clang-Presets den IntelliSense-Modus.
- **Referenz-Klone** werden unter `../ref-2026-08-07` gesucht (vorher `../ref`): Tests, `AvsStandalone`, Startmenü, `tools/AvsRef`,
  `tools/MilkdropRef`.

## Behoben

- `Loop level 27c` brach ab, wenn `instrument_levels.py` mit CRLF im Arbeitsbaum liegt.
- Die Korpus-Tests liefen seit der Umbenennung der Referenz-Klone leer und prüfen wieder.

## Prüfung

Zahlen und Einordnung im [Plan §7](../core-services/Englische_Codebasis_Plan.md). Kurz: 2263 Fälle unter Release-clang, dieselben 5 rot wie vor der
Umstellung; 1878 Fälle unter Testing-MSVC, 2 rot, beide schon vorher bekannt; Debug baut.

## Offen / Plan für die nächste Session

- [Sichttest-Liste zur Sprachwahl](../ui/Sichttest_Sprachwahl.md), Neustart nach dem Sprachwechsel und Ton (Patrik).
- Weiter mit 31i: Hörtest `fluegel_31i_bespannt` auswerten, dann 31i-6.
