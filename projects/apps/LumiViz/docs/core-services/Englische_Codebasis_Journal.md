# Englische Codebasis und Sprachwahl — Journal

> **Datum:** 2026-12-24  
> **Typ:** Journal der Cloud-Sitzung zum [Auftrag](Englische_Codebasis_Auftrag.md)  
> **Branch:** `english/codebase`  
> **Sprache:** Deutsch

## 1. Stand

Fertig: B0 vorbereitet. Nächster Schritt: Lauf zu B0 mit `[ci: all]` abwarten, dann B1. Letzter Lauf: `78df6f6e`, Exit 0.

## 2. Offen für Patrik

Nichts.

## 3. Schritte

| Schritt | Status | Commits | Lauf |
|---|---|---|---|
| Referenz bestätigt | erledigt | `78df6f6e` | grün, 1240 Bilder ohne Unterschied |
| B0 Grundlage | Lauf steht aus | siehe `git log` | — |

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
7. **Schnittstelle der Sichttest-DLL** (`::sichttest::…` in `Anbindung.cpp`) bleibt deutsch, andere Programme teilen sie (Plan §2). Dieser Zweig wird
   weder unter Linux noch auf dem Runner übersetzt; er ist von Hand gelesen und in `names/places.txt` festgehalten.
8. **`tools/`:** C++ in B3, Skripte in B9 zusammen mit `asset/`.

## 5. Befunde am Bestand

1. **Deutsche Schlüssel in Dateiformaten**, bleiben nach Plan §9 und Auftrag B10: `ChainSerializer.cpp` (`auswahlLabels`, `auswahlWerte`,
   `pufferFading`, `pufferWechsel`, `pufferAusblendSek`), `MilkdropSerializer.cpp` (`aspektOriginal`, `divVertragD3d9`, `gestalt…`,
   `kaltstartSaat`, `unormTrunkierung`).
