# Englische Codebasis und Sprachwahl — Journal

> **Datum:** 2026-12-24  
> **Typ:** Journal der Cloud-Sitzung zum [Auftrag](Englische_Codebasis_Auftrag.md)  
> **Branch:** `english/codebase`  
> **Sprache:** Deutsch

## 1. Stand

Fertig: Teil B und Teil C. Der [Bericht](Englische_Codebasis_Bericht.md) fasst alles zusammen.
Letzter voller Lauf auf diesem Branch: `6abc69ce2` (Teil C), Exit 0.

## 2. Offen für Patrik

Siehe Bericht §7: Lokales nachziehen, Referenzprogramme neu bauen, Sichttest, Merge.

## 3. Schritte

| Schritt | Status | Commits | Lauf |
|---|---|---|---|
| Referenz bestätigt | erledigt | `78df6f6e` | grün, 1240 Bilder ohne Unterschied |
| B0 Grundlage | erledigt | `a69374c2` bis `8dc8689a` | `980907cd` grün: 2252 Fälle, 9 rot wie in der Referenz; Schnappschuss, 1240 Bilder und 71 Schreiber ohne Unterschied |
| B1 AudioCore, InstrumentCore, InstrumentBody | erledigt | `02dd838f`, `0877c43e`, `665690f3`, `a5407343` | `eed9d223` grün, alles ohne Unterschied |
| B2 InstrumentModels, InstrumentMeasure | erledigt | `61b7d9b1`, `7aba2a50`, `659de2c0` | `f6cb1d52` grün, alles ohne Unterschied |
| B3 Bibliotheken, projects/exec, tools | erledigt | `9de66216`, `777af8ee`, `2e472711` | `79a15cb0` grün, alles ohne Unterschied |
| B4 App: Kern, Dienste, Skripte, Audio, Paket, Shape, Sichttest | erledigt | `3f00445bd`, `461c97dba`, `a6a3d12b7` | `48c05949` grün, alles ohne Unterschied |
| B5 App: Loop | erledigt | `fe91a51c1`, `1a00a285f`, `cf56931d7` | `34302bf1` Tests, Bilder, Skripte; `d45fc31a` Schnappschuss: ohne Unterschied |
| B6 App: Composer, UI | erledigt | `326c5ffcf`, `25c18d724`, `26a930b95` | `377b2baf` Tests, Bilder, Skripte; `0f85620f` Schnappschuss: ohne Unterschied |
| B7 App: Visualizer | erledigt | `dd4226662`, `d5958ad89`, `0143e52d0` | `b53f05e0` Tests, Bilder, Skripte; `8671908d` Schnappschuss: ohne Unterschied |
| B8 Tests | erledigt | `5ab667534`, `36952e8ae`, `14665d965` | `44f76a1b` Tests, Bilder, Skripte; `ec9fbb29` Schnappschuss: ohne Unterschied (Tests nach Entscheid 20 neu verglichen) |
| B9 Skripte, Wortreste | erledigt | `769257719`, `b084b9c87`, `3dc2a3634`, `b8074598b`, `c4be98c52`, `1d6ea8d6d` | `7f538162` Unit- und Integrationstests, Bilder; `0d19b738` nach Entscheid 19 Referenztests, Schnappschuss, Skripte: ohne Unterschied |
| B10 Variablen, Optionen, Schlüssel der Einstellungen | erledigt | `b0de5930c` | `1ba7c463` Unit- und Integrationstests, Bilder; `2826331a` nach Entscheid 18 und 19 Referenztests, Schnappschuss, Skripte: ohne Unterschied |
| B11 Dokumentation, Reste, Prüfer ohne Befund | erledigt | `f5542fa27`, `8d4e7cb93`, `36be0001b` | `55da5385` grün, alles ohne Unterschied |
| **Teil B** `[part-B-complete]` | erledigt | alle oben | `13a29392a` grün: 2255 Fälle, 9 rot wie in der Referenz; Schnappschuss, 1240 Bilder und 71 Schreiber ohne Unterschied |
| C1 Logik von Anzeigetexten getrennt, alle Texte durch die Übersetzung | erledigt | `e5eb39dd3` | `0bba9dae` alles ohne Unterschied (nach Entscheid 27 neu verglichen) |
| C2 Sprachwahl in den Einstellungen | erledigt | `834ee741f` | `26dcbb92` voller Lauf ohne `test_SettingsLanguage`; `c3d1780b` nach Entscheid 26 Integrationstests: ohne Unterschied |
| C3 Übersetzung: Menüs, Einstellungen, Player, Playlist | erledigt | `55a480154` | mit C6 (Entscheid 25) |
| C4 Übersetzung: Loop, Instrumente, Composer | erledigt | `2fdab6c6f` | mit C6 |
| C5 Übersetzung: Effektkette, Karaoke, Referenzseiten | erledigt | `159eee3ca` | mit C6 |
| C6 Übersetzung: Tabellen, mitgelieferte Dateien, Prüfer | erledigt | `9365622c5` | `b4029983` voller Lauf ohne `test_SettingsLanguage`; `d160a63a` Integrationstests: ohne Unterschied |
| C7 Vorgabe Deutsch, Handbuch, Sichttest-Liste | erledigt | `18f73212f` | `3f50f752` voller Lauf ohne `test_SettingsLanguage`; `e10d8b30` Integrationstests: ohne Unterschied |
| **Teil C** `[part-C-complete]` (C8) | erledigt | alle oben | `6abc69ce2` grün: 2263 Fälle, 9 rot wie in der Referenz; Schnappschuss, 1240 Bilder und 71 Schreiber ohne Unterschied |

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
    Abschnitten nach Namen, die zu früh oder zu spät wechseln. B3 war genauso betroffen, B1 nicht.
12. **Prüfzweige** (Patrik, 2026-12-24): Jede Welle ab B4 bekommt einen Zweig `english/pruef-…` mit eigenem vollem Lauf, damit die Läufe
    gleichzeitig arbeiten. Auf `english/codebase` kommt derselbe Stand. Die Prüfzweige und ihre Ergebniszweige werden danach gelöscht.
13. **Windows-Abschnitte vor dem Push übersetzen:** Die erste Runde der Prüfzweige scheiterte beim Bau. In `Connection.cpp` traf `root(…)` die
    gleichnamige Methode statt der freien Funktion; sie heißt jetzt `projectRoot`. Seither liest Clang die 18 Dateien mit Windows-Abschnitten
    hier mit MinGW-Headern und nachgebildeter Sichttest-Schnittstelle. Die Gegenprobe mit dem alten Stand findet den Fehler.
14. **K2 vergleicht alle Ziele eines Namens.** `new Fenster(…)` steht für Klasse und Konstruktor; welcher Ort zählte, hing vom Dateinamen ab und
    ergab in B5 671 falsche Befunde. Der berichtigte Vergleich liegt ab B11 im Repo, der Bezug ist damit neu aufgenommen und gleich dem alten.
15. **Deutsche Wörter, die englisch aussehen** (`was`, `form`, `miss`, `hole`, `male`, `still`, `um` …), kennt der Wörter-Prüfer nicht. Sie sind am Ende
    von B9 nach ihrer Bedeutung umbenannt, rund 2 100 Stellen.
16. **Tag und Prozessor im Schnappschuss.** Drei Stellen der Oberfläche zeigen das heutige Datum, zwei die Breite des Prozessors, auf dem Mesa
    zeichnet. Seit dem 2026-12-25 UTC meldete V1 sie bei jedem Lauf (B5, B6, B7: 6 oder 10 Zeilen, sonst nichts). `LangSnapshot.hpp` schreibt
    den heutigen Tag und `llvmpipe (LLVM 3.6, 256 bits)` jetzt wie in der Referenz, neben den Ordnern, die es schon ersetzt. Referenz und
    `snapshot_diff.py` sind unverändert. Ein anderer Tag als heute fällt weiter auf, ein Unterschied nur in der Prozessorbreite nicht mehr.
    B5 bis B7 haben deshalb einen vollen Lauf mit nur diesen Zeilen und danach einen eigenen Lauf für den Schnappschuss.
17. **Konsolentexte der Skripte** sind ab B9 englisch. Der Vergleich meldet das bei 44 Skripten; sie stehen in `expected_writers.txt`. Keine
    geschriebene Datei weicht ab.
18. **Optionen der Skripte (B10):** Der erste Lauf zu B10 fand vier Skripte, die eine Option noch unter dem alten Namen lasen. Berichtigt, dazu
    zwei, die der Runner nicht startet; ein Abgleich aller 42 Skripte mit Optionen findet nichts mehr.
19. **Texte, die ein Test in anderem Code sucht (B9):** Der erste Lauf zu B9 fand zwei Tests, die noch `BEZUG_LUFS` und „Zeile 2“ suchten, während
    Skript und Fehlertext schon englisch waren. Berichtigt, dazu Codezeilen zum Einfügen, die zwei Tests noch mit alten Feldnamen ausgaben. Ein
    Abgleich aller 1 216 Suchtexte der Tests mit dem übrigen Code findet nichts Weiteres.
20. **Zwei Vergleiche genauer, nicht weiter:** `tests_diff.py` setzt den neuen Namen eines Tests zusammen, dessen Name im Quelltext aus zwei
    Zeichenketten besteht (sieben Fälle, fielen in B8 auf). `snapshot_diff.py` hält Dateinamen nicht mehr für Klassennamen: `Fall Back.lvtrail`
    galt nach der Umbenennung der Testklasse `Fall` als umbenannt. Beides steht mit Gegenprobe in `selftest.py`.
21. **Zuordnung ab B10 vollständig:** `map.txt` führt jetzt auch die Umgebungsvariablen, Optionen und die Namen aus B11. Der Quelltext von Teil B
    gleicht damit der Referenz bis auf: die Übernahme alter Einstellungen (`SettingNames`), die Prüfwerkzeuge selbst, `LangSnapshot.hpp`
    (Entscheid 16), drei Suchmuster, die alte und neue Schreibweise lesen, und einzelne Python-Zeichenketten, die die Zuordnung nicht
    aufnimmt (`'takte'` → `'bars'` in zwei Dateien, `'unsicher'`, vier Teile zusammengesetzter Meldungen).
22. **Texte aus Tabellen** (Instrumente, Kerne, Kits, Effekte, Feldhilfen) übersetzt `trTable` beim Anzeigen, statt jede Stelle mit
    `QT_TRANSLATE_NOOP` zu markieren. `test_LanguageGerman.cpp` geht alle Tabellen durch und meldet jeden Text ohne deutschen Eintrag.
23. **Englisch bleiben auch auf Deutsch:** Namen von Effekten, Presets, Farbverläufen, Akkorden und Rollen eines Kits. In Feldern zum Bearbeiten
    steht der gespeicherte Name. Gleich in beiden Sprachen ist ein Text nur mit Grund in `same_ok.txt`.
24. **Wortwahl:** *Publish* heißt „Weitergeben“, *Tap* „Klopfen“; alles Weitere im Glossar §12.
25. **C3 bis C6 in einem Lauf:** C3 bis C5 bringen nur deutsche Texte und ändern mit `en` nichts. Die Tests laufen mit `en`.
26. **`test_SettingsLanguage.cpp` hing auf dem Runner:** Der Test verlangte die Qt-Plattform `offscreen`, die dort nicht mitliegt; Qt wartet dann
    mit einem Fenster auf eine Antwort. Die Zeile ist entfallen. C2, C6 und C7 haben deshalb einen vollen Lauf ohne diesen Test und danach
    einen eigenen Lauf der Integrationstests.
27. **Erwartungslisten zu C:** Der Fall „Interface texts are English“ prüft jeden Text einmal und zählt deshalb 15 Prüfungen mehr. Vier Zeilen der
    Aufklappliste, die nur Linux hat, standen zu Unrecht in `expected_changes.txt`. Beides ist berichtigt und an den Ergebnissen der Läufe
    nachgerechnet.

## 5. Befunde am Bestand

1. **Deutsche Schlüssel in Dateiformaten**, bleiben nach Plan §9 und Auftrag B10: `ChainSerializer.cpp` (`auswahlLabels`, `auswahlWerte`,
   `pufferFading`, `pufferWechsel`, `pufferAusblendSek`), `MilkdropSerializer.cpp` (`aspektOriginal`, `divVertragD3d9`, `gestalt…`,
   `kaltstartSaat`, `unormTrunkierung`).
2. **`inventory_docs.json` ist nicht auf dem Stand seines Erzeugers:** `harvest_field_docs.py` fügt zwei Vorgaben hinzu (`compYOriginal`,
   `warpYOriginal`), schon vor der Umstellung. Die Datei bleibt, wie sie ist.
3. **Deutsche Texte in der englischen Oberfläche:** Quellenangaben der Rechenkerne („offen: …“, z. B. `tonebar/Defaults.cpp`), „Mapping
   (Bandwerte)“, deutsche Kommentare in GLSL-Vorlagen. Sie bleiben, weil die englische Oberfläche der Referenz gleichen muss.
4. **Berichte einiger Skripte** bleiben deutsch oder nennen alte Dateinamen, weil ihre Ausgabedateien gleich bleiben müssen (`messlauf.py`,
   `maesstro_ablesen.py`, `make_gitarre.py`, `make_saiten_instrumente.py`, `archiv_index.py`, `ic_nachregeln.py`, `hoerproben_umzug_s182.py`).
5. **`Solution.json`** nennt in einer Bemerkung `Luftraum.hpp`; die Datei heißt jetzt anders. Eine Bemerkung ohne Wirkung.
6. **`test_InstrumentTuning.cpp`** rät zu `InstrumentTuneTool --bezug`; diese Option gibt es nicht.
7. **`test_LoopChord.cpp`** durchläuft in einer Schleife einen Teil eines Objekts, das schon gelöscht ist. Unter Linux fällt der Fall dadurch um,
   auf dem Runner nicht.
8. **Neustart mit Ungespeichertem:** Das neue Programm startet, bevor das alte fragt (schon bei der Wahl der Grafikkarte).
9. **`panel_zeigen` im Sichttest** sucht auch nach dem Titel; der hängt nach Teil C von der Sprache ab. Die Kennung geht immer.
