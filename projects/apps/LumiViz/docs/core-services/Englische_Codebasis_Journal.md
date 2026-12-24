# Englische Codebasis und Sprachwahl — Journal

> **Datum:** 2026-12-24  
> **Typ:** Journal der Cloud-Sitzung zum [Auftrag](Englische_Codebasis_Auftrag.md)  
> **Branch:** `english/codebase`  
> **Sprache:** Deutsch

## 1. Stand

Fertig: B0 bis B2. B3 liegt mit `[ci: all]` auf dem Branch, der Lauf steht aus; danach B4. Letzter Lauf: `f6cb1d52` (B2), Exit 0.

## 2. Offen für Patrik

Nichts.

## 3. Schritte

| Schritt | Status | Commits | Lauf |
|---|---|---|---|
| Referenz bestätigt | erledigt | `78df6f6e` | grün, 1240 Bilder ohne Unterschied |
| B0 Grundlage | erledigt | `a69374c2` bis `8dc8689a` | `980907cd` grün: 2252 Fälle, 9 rot wie in der Referenz; Schnappschuss, 1240 Bilder und 71 Schreiber ohne Unterschied |
| B1 AudioCore, InstrumentCore, InstrumentBody | erledigt | `02dd838f`, `0877c43e`, `665690f3`, `a5407343` | `eed9d223` grün, alles ohne Unterschied |
| B2 InstrumentModels, InstrumentMeasure | erledigt | `61b7d9b1`, `7aba2a50`, `659de2c0` | `f6cb1d52` grün, alles ohne Unterschied |
| B3 Bibliotheken, projects/exec, tools | Lauf steht aus | `9de66216`, `777af8ee`, `2e472711` | — |

## 4. Entscheide der Sitzung

1. **BASS-Köpfe unter Linux.** CMakeCraft sucht sie unter Linux in `externals/bass/<Paket>/linux`, das Paket von un4seen.com liegt unter
   `win/c`. `cloud_setup.sh` legt dafür Verweise an (nicht versioniert); ohne sie liest K2 fünf Quellen nicht.
2. **Eine Namenstabelle für alles, aufgeteilt nach Wellen** (`tools/lang/names/B1.txt` …). Ein Name steht in der Datei der ersten Welle, die ihn
   deklariert; `rename.py` bekommt immer alle Dateien und mit `--area` den Bereich. Die Abschnitte wählen nach der Datei der **Deklaration**.
   Die Zuordnung für `code_diff.py` schreibt `rename.py --write-map` aus dem Ergebnis und lehnt ab, was nicht in der Tabelle steht.
3. **Zusammenstöße vorab geprüft:** gleicher Name im selben Gültigkeitsbereich (44 gefunden, aufgelöst), Verdeckung durch lokale Namen (33,
   aufgelöst), gleicher Name im selben Namensraum in verschiedenen Dateien (keiner).
4. **Glossar §11** ergänzt die Wortteile, die in mindestens drei Bezeichnern vorkommen und fehlten.
5. **Deutsche Wörter, die der Wörter-Prüfer nicht kannte** (`kern`, `ton`, `takt`, `bild` …), sind mit umbenannt.
6. **`rand()` bleibt**, wo es die Zufallsfunktion meint (`NseelZufall.hpp`, EEL); der deutsche „Rand“ wird `rim` oder `border`.
7. **Schnittstelle der Sichttest-DLL** (`::sichttest::…` in `Anbindung.cpp`) bleibt deutsch, andere Programme teilen sie (Plan §2);
   `names/places.txt` hält die Stellen fest. Der Runner übersetzt diesen Zweig, Linux und K2 sehen ihn nicht.
8. **`tools/`:** C++ in B3, Skripte in B9 zusammen mit `asset/`.
9. **Stellen, die der Compiler nicht auflöst** (abhängige Namen in Schablonen, `using`), folgen dem Namen in derselben Datei. In einer Zwischenstufe
   kann eine solche Stelle zu spät folgen; K2 meldet sie als Fehler, sie wird dann im Commit der Welle nachgezogen (B1: zwei Stellen).
10. **`FieldBindings.cpp` ist erzeugt.** Namen darin wechseln erst mit der Welle, in der auch `harvest_field_docs.py` sie so schreibt (B7). Der
    erste Lauf zu B1 wurde deshalb durch `a5407343` ersetzt; seither läuft `writers.py` vor jedem Push auch hier.
11. **Abschnitte nur für Windows** (`_WIN32`, Sichttest): Der erste Lauf zu B2 (`b8938ba5`) brach beim Bau ab. In `Anbindung.cpp` hieß `Ergebnis`
    schon `Result`, der eigene Typ wechselt aber erst in B4. Berichtigt; seither sucht ein Skript vor jedem Push in den 18 Dateien mit solchen
    Abschnitten nach Namen, die zu früh oder zu spät wechseln. B3 war genauso betroffen, B1 und der Endstand nicht.

## 5. Befunde am Bestand

1. **Deutsche Schlüssel in Dateiformaten**, bleiben nach Plan §9 und Auftrag B10: `ChainSerializer.cpp` (`auswahlLabels`, `auswahlWerte`,
   `pufferFading`, `pufferWechsel`, `pufferAusblendSek`), `MilkdropSerializer.cpp` (`aspektOriginal`, `divVertragD3d9`, `gestalt…`,
   `kaltstartSaat`, `unormTrunkierung`).
2. **`inventory_docs.json` ist nicht auf dem Stand seines Erzeugers:** `harvest_field_docs.py` fügt zwei Vorgaben hinzu (`compYOriginal`,
   `warpYOriginal`), schon vor der Umstellung. Die Datei bleibt, wie sie ist.
