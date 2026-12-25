# Englische Codebasis und Sprachwahl — Bericht

> **Datum:** 2026-12-25  
> **Typ:** Bericht der Cloud-Sitzung zum [Auftrag](Englische_Codebasis_Auftrag.md)  
> **Branch:** `english/codebase`  
> **Bezug:** [Plan](Englische_Codebasis_Plan.md) · [Glossar](Englische_Codebasis_Glossar.md) · [Journal](Englische_Codebasis_Journal.md)  
> **Sprache:** Deutsch

## 1. Ergebnis

Der Code ist englisch, die Oberfläche gibt es deutsch (Vorgabe) und englisch. Das Verhalten ist gleich geblieben: Tests, Schnappschuss der Oberfläche,
Bilder und erzeugte Dateien stimmen auf dem Windows-Runner mit der Referenz überein, bis auf die gewollten Änderungen in
`tools/lang/expected_*.txt`.

| Teil | Commit | Lauf |
|---|---|---|
| B | `[part-B-complete]` `895b78da0` | `13a29392a`, [Lauf 51722076225](https://github.com/PatrikNeunteufel/LumiViz/actions/runs/51722076225), Exit 0 |
| C | `[part-C-complete]`, der Commit mit diesem Bericht | `6abc69ce2`, [Lauf 51741482551](https://github.com/PatrikNeunteufel/LumiViz/actions/runs/51741482551), Exit 0 |

## 2. Was umgestellt ist

| Was | Vorher deutsch | Jetzt |
|---|---|---|
| Bezeichner, Vorkommen | 300 981 | 0 ohne Eintrag in `allowed.txt` |
| Kommentare | 28 174 | 0 ohne Eintrag |
| Dateinamen | 589 | 0 ohne Eintrag |
| Testnamen | 2 755 | 0 ohne Eintrag |
| Umgebungsvariablen | 312 | umbenannt, [Liste](Englische_Codebasis_Variablen.md) |
| Schlüssel der Einstellungen | 5 | umbenannt, der alte Wert wird beim ersten Start übernommen |

`allowed.txt` nennt jede Ausnahme mit Grund: Dateiformate, die Schnittstelle des Sichttests, fremder Quelltext, Namen fremder Dateien und
Programme. Meldungen im Log sind englisch.

Zur Sprachwahl: 7 338 Texte haben einen deutschen Eintrag oder stehen mit Grund in `same_ok.txt`. Dazu kommen die Titel und Beschreibungen der
mitgelieferten Instrumente und Kits, die Werte der Rechenkerne samt Quellenangaben, alle Feldhilfen und die Hilfeseiten der Skripte. Das Handbuch
nennt die deutschen Namen.

## 3. Wie geprüft ist

| Prüfung | Umfang | Ergebnis |
|---|---|---|
| Voller Lauf je Welle auf dem Windows-Runner | 2252 Testfälle, 71 211 Zeilen Oberfläche und Dateien, 1240 Bilder, 71 Skripte | 0 Unterschiede im Schlusslauf; dieselben 9 Fälle rot wie in der Referenz. Je Welle: Journal §3 |
| Namen im Quelltext (`code_diff.py`) | alle Quellen gegen den Stand vor B1 | gleich bis auf die Namenstabelle und die in Entscheid 21 genannten Stellen |
| Bedeutung der Namen (`bindings.py`) | 941 889 Namen in 990 Dateien, je Welle vor dem Push | jeder Name zeigt auf dieselbe Deklaration |
| Wörter (`audit.py --check`) | ganzer Code | sauber |
| Deutsche Texte (`ts.py --check`) | vollständig, Platzhalter, Kürzel, Breite | 0 Befunde |
| Deutsche gegen englische Oberfläche (`german.py`) | 66 442 Stellen, unter Linux ohne Bildschirm | 0 Befunde |
| Bau unter Linux (Clang) | Programmteile und alle Tests, Endstand | baut |

## 4. Was nicht geprüft ist

- **Aussehen der deutschen Oberfläche:** Geprüft sind Texte und Längen, nicht das Bild; der Vergleich auf dem Runner läuft auf Englisch. Dafür ist die [Sichttest-Liste](../ui/Sichttest_Sprachwahl.md).
- **Ton über ein echtes Gerät, echte Grafikkarte, Release-clang und Debug unter Windows** (Plan §7).
- **`tools/AvsRef` und `tools/MilkdropRef`:** umgestellt, aber nirgends gebaut. Patrik muss sie einmal neu bauen.
- **Neustart nach dem Wechsel der Sprache:** Die Rückfrage ist getestet, der Neustart selbst nicht.
- **Unterschiede nur in der Prozessorbreite** meldet der Schnappschuss nicht mehr (Entscheid 16).
- **`build_icons.py`** läuft nur auf dem Runner, hier fehlt PySide6.
- **Zusammenspiel mit dem echten Sichttest-Programm:** Die Schnittstelle übersetzt auf dem Runner; verbunden hat sich niemand.
- **Skripte und Presets, die nicht im Repo liegen.**
- **Die Skripte unter `docs/modellierung/**/proben`** sind eingefroren: Sie nennen alte Namen und Pfade und laufen nur auf dem alten Stand.

## 5. Eigene Entscheide

Begründung und Einzelheiten je Nummer im [Journal](Englische_Codebasis_Journal.md) §4.

**Namen und Wörter**

- Eine Namenstabelle für alles, aufgeteilt nach Wellen (2); Zusammenstöße vorab geprüft und aufgelöst (3); Glossar um fehlende Wortteile ergänzt (4).
- Deutsche Wörter, die der Wörter-Prüfer nicht kennt oder für englisch hält (`kern`, `was`, `form` …), sind ebenfalls umbenannt (5, 15).
- `rand()` bleibt, wo es die Zufallsfunktion meint (6). Die Schnittstelle der Sichttest-DLL bleibt deutsch (7).

**Ablauf**

- C++ aus `tools/` kam in B3, die Skripte in B9 (8); Stellen, die der Compiler nicht auflöst, folgen dem Namen in derselben Datei (9); der erzeugte
  `FieldBindings.cpp` wechselte erst in B7 (10).
- Abschnitte nur für Windows werden hier vor dem Push übersetzt (11, 13). BASS-Köpfe liegen unter Linux als Verweise (1).
- Prüfzweige `english/pruef-…` für gleichzeitige Läufe, mit deiner Erlaubnis (12). C3 bis C6 liefen zusammen (25).

**Prüfwerkzeuge.** Die Referenzwerte sind unverändert, diese Stellen solltest du kennen:

- K2 vergleicht alle Ziele eines Namens, der Bezug dafür ist neu aufgenommen und gleich dem alten (14).
- Der Schnappschuss schreibt den heutigen Tag und die Breite des Prozessors wie in der Referenz. Ein Unterschied nur in der Prozessorbreite fällt
  deshalb nicht mehr auf (16).
- Die geänderten Konsolentexte von 44 Skripten stehen in `expected_writers.txt` (17); sechs Skripte lasen eine Option noch unter dem alten Namen,
  das ist berichtigt (18). Zwei Tests suchten Texte, die schon englisch waren; auch das ist berichtigt (19).
- `tests_diff.py` setzt zusammengesetzte Testnamen zusammen, `snapshot_diff.py` hält Dateinamen nicht mehr für Klassennamen (20). Die Zuordnung
  `map.txt` ist vervollständigt (21).
- `test_SettingsLanguage.cpp` verlangt die Qt-Plattform `offscreen` nicht mehr, sie fehlt auf dem Runner (26). Zwei Erwartungslisten zu C sind berichtigt (27).

**Oberfläche**

- Texte aus Tabellen übersetzt `trTable` beim Anzeigen, ohne Marke an jeder Stelle; ein Test geht dafür alle Tabellen durch (22).
- Namen von Effekten, Presets, Farbverläufen, Akkorden und Rollen eines Kits bleiben auch auf Deutsch englisch. In Feldern zum Bearbeiten steht der
  gespeicherte Name, auch wenn die Liste daneben den deutschen Titel zeigt (23).
- Aus *Publish* wird „Weitergeben“, aus *Tap* „Klopfen“ (24).

## 6. Befunde am Bestand

Nichts davon ist geändert. Orte und Einzelheiten stehen im [Journal](Englische_Codebasis_Journal.md) §5.

- **Deutsche Texte in der englischen Oberfläche:** Quellenangaben einiger Rechenkerne („offen: …“), Beispielcode in den Vorlagen, einzelne Hinweise.
- **Deutsche Schlüssel in Dateiformaten** bleiben, sonst wären alte Dateien nicht lesbar.
- **Neustart mit Ungespeichertem:** Das neue Programm startet, bevor das alte fragt. Das galt schon für die Wahl der Grafikkarte.
- **Bilder im Handbuch** zeigen die englische Oberfläche.

## 7. Was du nachziehen musst

1. `CLAUDE.md`, lokale Skripte, Verknüpfungen und Notizen: neue Dateinamen, Testnamen und Umgebungsvariablen
   ([Variablen](Englische_Codebasis_Variablen.md); Dateien und Testnamen in `tools/lang/baseline/map.txt`, alt links, neu rechts).
2. `tools/AvsRef` und `tools/MilkdropRef` neu bauen.
3. Lokale Referenz mit eigenen Presets und Stücken vergleichen, danach die [Sichttest-Liste](../ui/Sichttest_Sprachwahl.md).
4. Sichttest-Listen, die ein Panel beim englischen Titel nennen, auf die Kennung umstellen.
5. Mergen.
