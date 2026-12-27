# Englische Codebasis und Sprachwahl der Oberfläche — Plan

> **Version:** 1.1.0  
> **Datum:** 2026-12-26 (Session 309)  
> **Typ:** Plan  
> **Status:** EN1 bis EN6 entschieden (§9), A1 und A2 erledigt 2026-12-23, A3 bis A6 und B0 bis B3 erledigt 2026-12-24, B4 bis B11 2026-12-25 (Teil B fertig, Lauf `13a29392a`), C1 bis C8 2026-12-25 (Teil C fertig, Lauf `6abc69ce2`); gemergt 2026-12-25 (`847e24dd`); Abnahme §7: Nr. 1 und 2 erledigt 2026-12-26, Nr. 3 offen (Patrik); Einzelheiten im [Journal](Englische_Codebasis_Journal.md)  
> **Sprache:** Deutsch

**Ziel:** (1) Bezeichner, Dateinamen, Kommentare und Testnamen im Code sind englisch. (2) Die Oberfläche ist umschaltbar, Deutsch als
Vorgabe und Englisch. (3) Vorher und nachher wird mit denselben Tests und Messungen geprüft und verglichen. (4) Die Umsetzung läuft in einer
Cloud-Sitzung durch, ohne dass Patrik zwischendurch antworten muss.

**Vorbilder:** Skinz (`code-englisch`, Umbenennen über den Syntaxbaum) und UART (`sprache/w3c-w7`, Oberflächentexte, Prüfung auf
GitHub Actions). Beide liefen in der Cloud; UART ist gemergt. Ihre Werkzeuge und Stolperfallen sind hier eingearbeitet.

---

## 1. Bestand (gemessen 2026-12-23, Stand `6bebf333`)

Ohne `externals/` und `harvest/`. „Deutsch“ ist über Wortlisten erkannt, die Zahlen sind Größenordnungen.

| Was | Umfang |
|---|---|
| C++-Dateien (einschließlich `templates/`, `tools/` und Proben unter `docs/`) | 1110 mit 467 000 Zeilen |
| Kommentarzeilen, davon in deutschen Kommentaren | 78 800, davon rund 49 900 (3,2 Mio. Zeichen ohne Proben) |
| Verschiedene Bezeichner, davon deutsch | 28 700, davon bis 9 300 an rund 190 000 Stellen (Obergrenze: Wörter wie `color` und `preset` zählen mit) |
| Dateien mit deutschem Namen | rund 340 von 1007 (Obergrenze) |
| Testfälle (`TEST_CASE`), davon mit deutschem Namen | rund 2250, davon rund 1440 |
| Python im Produkt und in Werkzeugen (`asset/`, `tools/`, `projects/`) | rund 110 Dateien, 42 000 Zeilen |
| Proben und Recherche-Skripte unter `docs/` | 461 Python-Dateien (41 600 Zeilen), 89 C++-Dateien (21 400 Zeilen) |
| Umgebungsvariablen `LUMIVIZ_…` | 369 |

**Oberfläche:** Sie ist schon englisch (Entscheid S83/S84). Von 4986 Aufrufen von `tr()` ist einer als deutsch erkannt; verschieden sind
rund 3500 Texte. Es gibt keinen `QTranslator` und keine `.ts`-Datei. Nicht über `tr()` laufen Texte in Tabellen, die 1785 Zeilen von
`FieldDocs.cpp`, die Referenzseiten und die Titel und Beschreibungen mitgelieferter Dateien. Höchstens 2900 Zeichenketten mit drei oder
mehr Wörtern stehen in `src/` außerhalb von `tr()`; darin stecken auch Log-Meldungen und Shader.

**Folge:** Die zwei Teile sind fast unabhängig. Beim Umbenennen bleibt jede Zeichenkette gleich, beim Übersetzen kommt Deutsch dazu, und
der englische Stand der Oberfläche vor der Umstellung ist genau die Referenz für den englischen Stand danach.

**Dateiformate** (`.lvloop`, `.lvinst`, `.lvkit`, `.lvcontour`, `.lvinstbody` …) tragen schon englische Schlüssel. Deutsche Kennungen
gibt es vereinzelt, etwa die Einstellung `kamera/aufnahmeDauer` und `milkdrop/pufferWechsel`.

## 2. Umfang

| Bereich | Umstellung |
|---|---|
| Klassen, Funktionen, Variablen, Enum-Werte, Namensräume unter `projects/` und `tools/` | ja |
| Kommentare, Dateiköpfe, `Source.cmake`, `CMakeLists.txt`, Beschreibungen in `Solution.json` | ja; Verweise wie „S216“, „KQ18 a“, „Loop_Konzept §4r“ bleiben stehen |
| Quelldateien und Ordner (`paket/` → `package/`, `hammer/`, `zupf/` …) | ja, mit `git mv`, `Source.cmake` und `#include` |
| Testdateien, Testnamen, Testhilfen, Meldungen der Tests | ja, mit Zuordnung alt → neu |
| Python und Skripte des Produkts (`asset/`, `tools/`) | ja; erzeugte Daten bleiben byte-gleich |
| Log-Meldungen | englisch, in beiden Sprachen der Oberfläche |
| Alles unter `docs/`, auch Proben und Recherche-Skripte | nein (EN3 c); C++-Proben bauen danach nur noch gegen den Stand vor der Umstellung |
| Skripte, die Code erzeugen (etwa `harvest_field_docs.py`) | ja, und der erzeugte Code ist englisch (EN3 c) |
| Umgebungsvariablen, deutsche Schlüssel und Kennungen | ja, eigener Schritt B10 (EN4 a); gespeicherte Einstellungen werden beim ersten Start übernommen |
| Namen, die ein anderes Programm liest: Aktionen der Sichttest-Steuerung (`panel_zeigen`, `titel_laden`), Marken in Hörlisten | nein |
| `externals/`, `harvest/`, `hoertest/`, generierte Dateien (diese über ihren Erzeuger) | nein |
| Dokumentation (`.md`) | bleibt deutsch; geänderte Datei- und Klassennamen werden in der lebenden Doku nachgeführt (rund 180 Dateien), nicht in Changelogs und Berichten |
| Benutzerhandbuch | bleibt deutsch und nennt nach der Umstellung die deutschen Menünamen |

Es wird nichts nebenbei umgebaut oder behoben. Rechenausdrücke, Reihenfolgen und Zahlen bleiben Zeichen für Zeichen gleich; Auffälliges
kommt ins Journal.

**Namensregeln:** nach [Cpp_Coding_Standard](../Cpp_Coding_Standard.md) §6. Nur Bezeichner, die wegen der Sprache ohnehin einen neuen Namen bekommen, folgen der
Regel. Ein `m_pFpsLabel` bleibt also stehen.

## 3. Vergleich vorher und nachher

Drei Ebenen. Die erste beweist die Gleichheit des Codes, die zweite die des Verhaltens, die dritte zeigt die Vollständigkeit.

### 3.1 Beweis am Quelltext (in der Cloud, nach jedem Commit)

| Prüfung | Was gleich sein muss |
|---|---|
| **K1 Kommentar-Commit** | alle Token außerhalb von Kommentaren, Zeilenenden, BOM |
| **K2 Umbenennungs-Commit** | Tokenfolge nach Anwenden der Namenstabelle; jeder Bezeichner zeigt vorher und nachher auf dieselbe Deklaration (libclang). Das fängt Namen, die ohne Fehlermeldung auf eine andere Variable zeigen; Skinz hatte zwei solche Fälle |
| **K3 Zeichenketten** | alle Literale byte-gleich. Ausnahmen stehen einzeln in einer Liste: `#include`, Quellpfade, Testnamen, EN4 |
| **K4 Verdeckungen** | `-Wshadow` meldet nicht mehr als vorher |
| **K5 Zusammenstöße mit Windows** | neue Namen gegen die Makros aus `windows.h` und gegen Methoden der Qt-Basisklassen |

K2 braucht die Köpfe von Qt, BASS und den Externals; `tools/ci/cloud_setup.sh` richtet sie unter Linux ein. Erprobt am 2026-12-24 unter Ubuntu:
579 Quellen, 93 % der Namen aufgelöst, 0 Lesefehler nach fünf Typkorrekturen (Auftrag, B0). Unter Linux gehen Zweige hinter `_WIN32` am Syntaxbaum vorbei (neun Quelldateien);
sie prüft K3 und der Bau unter Windows.

### 3.2 Verhalten (GitHub Actions unter Windows)

V1 bis V3 sind die Fälle `Lang snapshot` der `IntegrationTests` (`test_LangSnapshotUi.cpp`, `test_LangSnapshotFiles.cpp`), gefahren mit
`tools/lang/snapshot.py`. Wie alle Prüfungen aufgerufen werden, steht in [tools/lang/README.md](../../../../../tools/lang/README.md).

| Prüfung | Inhalt | Stand |
|---|---|---|
| **V1 Oberfläche** | alle Panels, Dialoge, Fenster und Menüs offscreen öffnen; je Element Objektname, Text, Tooltip, Kürzel, Auswahllisten als Textdatei | gebaut |
| **V2 Dateien** | jede mitgelieferte Datei laden und schreiben, SHA-256 der Ausgabe; ebenso Publish-Paket und Datensicherung | gebaut |
| **V3 Kennungen** | alle Schlüssel der Einstellungen, Kennungen der Knoten und Kerne, Tonnamen als Liste | gebaut |
| **V4 Testlauf** | je Fall Name (über die Zuordnung), Ergebnis **und Zahl der Prüfungen**; ein roter Fall muss mit derselben Meldung rot bleiben | gebaut |
| **V5 Klang** | Prüfsummen Bit für Bit über `LUMIVIZ_LOOP_WERTE_GENAU`, am Anfang und am Ende mit ganzen Stücken | vorhanden |
| **V6 Bild** | GL-Fälle der `IntegrationTests` über Software-GL (Mesa), dazu Bilder ausgewählter Presets aus den Standalones, soweit zwei Läufe gleich sind (`tools/lang/images.py`) | gebaut |
| **V7 Werkzeuge** | die Python-Schreiber in einer Kopie laufen lassen, Ausgaben byte-gleich | gebaut |

**Regeln:**

- Die Referenz wird auf demselben Rechnertyp aufgenommen, auf dem verglichen wird (Runner gegen Runner). Zwei Läufe auf dem unveränderten
  Stand müssen gleich sein; was schwankt (Zeiten, Pfade), wird vorher ausgenommen und benannt.
- Referenzen werden nie neu aufgenommen, um eine Abweichung verschwinden zu lassen. Gewollte Änderungen stehen Zeile für Zeile mit Grund in
  `expected_changes.txt`; ein Eintrag, der nicht eintritt, ist ein Fehler.
- Jeder Prüfer wird mit einem absichtlichen Fehler gegengeprüft.
- `werte/*`, `klangfassung.txt` und `kKlangfassung` bleiben unverändert. Auf dem heutigen Stand ist der Fall „Loop Freeze 30d“ rot, bis
  31i-6 den neuen Klang des Flügels einträgt; er muss mit denselben Werten rot bleiben, wenn die Umstellung davor beginnt.
- `bindings.py` nimmt die libclang neben dem Compiler des Baus und lehnt Aufnahmen mit Lesefehlern ab; während es läuft, wird nicht gebaut.
- V1 öffnet kein Fenster und kein Menü auf dem Bildschirm und nimmt keinen Fokus. Dafür gehen im Programm alle Kontextmenüs über
  `lumi::ui::zeigeMenue`; ein Popup, das trotzdem aufgeht, lässt den Fall durchfallen.
- V1 sieht nicht, was ein Widget selbst zeichnet, und keine Meldungen, die einen bestimmten Zustand brauchen; dort zählt K3. V3 sieht von den
  Einstellungsschlüsseln nur die beim Lauf geschriebenen, die übrigen deckt K3.
- V7 lässt 28 Skripte aus, die Referenz-Renderer oder Aufnahmen außerhalb des Repos brauchen (`NOT_RUN` in `writers.py`, mit Grund).
- V6 zeichnet mit der Software-GL, die Qt mitbringt (`opengl32sw.dll`, Mesa 11.2.2). Sie meldet GL 3.0; mit
  `MESA_GL_VERSION_OVERRIDE=3.3` und `MESA_GLSL_VERSION_OVERRIDE=330` laufen 25 der 26 GL-Testdateien grün. In `test_ComposerBildquelle.cpp`
  bleibt die Reihenfolge des Anlaufs rot, sie hängt an der Rechenzeit. Es läuft immer nur ein Fenster. Windows schickt einem neuen Fenster
  manchmal keinen ersten Malauftrag, `images.py` stößt ihn deshalb selbst an.
- V6 speist kein echtes Audio ein, sondern ein gerechnetes Signal, das nur von der Bildnummer abhängt. Die Beat-Erkennung des AVS-Werkzeugs
  liest dagegen die Uhr; V6 gibt ihm deshalb alle 10 Bilder einen festen Beat (`--beat-period`). Festgehalten werden Bild 6 und Bild 30. Was
  trotzdem oft schwankt, steht in `images_varying.txt` und muss nur da sein. Weicht ein anderes Bild ab, zeichnet der Runner es bis zu
  zweimal neu (`--like`); es zählt nur, wenn es dann genau der Referenz entspricht. Anlass: Im Bestätigungslauf zu `d6527b71` wichen
  bei unverändertem Programmcode vier andere Bilder ab.
- Was am Runner nicht geht (Ausgabegerät, Mikrofon, echte GPU), wird als „nicht geprüft“ geführt und bleibt für die Abnahme (§7).

### 3.3 Vollständigkeit

- **R1:** Ein Wörter-Prüfer meldet deutsche Wörter in Bezeichnern, Dateinamen und Kommentaren. Ausnahmen stehen einzeln in einer Liste.
- **R2 Englisch:** V1 mit Sprache `en` ist gleich der Referenz von vorher.
- **R3 Deutsch:** Jeder Text hat eine Übersetzung oder steht mit Grund in `same_ok.txt`. Platzhalter (`%1`, `%n`), Zeilenumbrüche und
  Tastenkürzel passen, kein Kürzel ist in einem Menü doppelt.
- **R4:** V1 mit `de` meldet Texte, die breiter sind als ihr Element. In V2, V3 und V5 ist kein Unterschied zwischen `de` und `en`.

## 4. Sprachwahl der Oberfläche

- **Quellsprache bleibt Englisch**, Deutsch kommt aus `lumiviz_de.ts` (Qt Linguist, als Ressource in der Exe; seit S313 über den
  Bauschritt von CMakeCraft, `LumiViz.Core_TRANSLATIONS` in `src/Source.cmake`, UBS1 a), dazu `qtbase_de.qm` für die
  Texte von Qt. Es gibt keine Datei für Englisch.
- **Einstellung** *Settings ▸ Language*: `Deutsch` (Vorgabe) und `English`, gespeichert als `ui/language`. Der Wechsel
  gilt nach einem Neustart, den das Programm anbietet (EN5 a).
- **Tabellentexte** werden mit `QT_TRANSLATE_NOOP` markiert und beim Anzeigen übersetzt. Texte in statischen Variablen entstehen vor
  dem Laden der Sprache und bleiben sonst englisch; UART hatte drei solche Stellen, deshalb ein eigener Test.
- **Bibliotheken ohne Qt** (Namen und Beschreibungen der Kernwerte): Die App übersetzt beim Anzeigen, die Bibliothek bleibt frei von Qt.
- **`FieldDocs.cpp`** wird erzeugt; der Erzeuger schreibt die Texte so, dass `lupdate` sie findet.
- **Mitgelieferte Dateien:** Titel und Beschreibungen erscheinen in der Sprache der Oberfläche, die Dateien bleiben unverändert. Eigene Namen
  bleiben, wie der Benutzer sie schrieb. In UART kam genau das als Befund nach.
- **Logik an Anzeigetexten:** Vor dem Übersetzen wird jede Stelle gesucht, an der Code einen angezeigten Text vergleicht oder speichert, und auf
  Kennungen umgestellt. Ein Fund dieser Art ist `KitFenster.cpp:534` (Rolle aus dem Text der Tabelle).
- **Tests** laufen mit `en`, damit die heutigen Erwartungen gelten (rund 530 Vergleiche mit Texten); dazu kommen eigene Fälle für `de`.
- **Fachwörter:** Eine Glossarspalte legt fest, was im Deutschen englisch bleibt (Loop, Clip, Sample, Pitch, Mute …).

## 5. Was die Cloud kann

| Aufgabe | Wo |
|---|---|
| Ändern, K1 bis K5, R1, `lupdate`/`lrelease` (aus `PySide6-Essentials` 6.10.1) | Cloud-Sitzung (Linux; laut Doku rund 4 vCPU, 16 GB RAM, 30 GB Platte) |
| Bau, V1 bis V7 | GitHub Actions unter Windows, ausgelöst durch den Push |
| Bildschirm, Ton, GPU, Release-clang mit Clang 22, Debug | Patrik (§7) |

- **BASS** liegt aus Lizenzgründen nicht im Repo. Der Runner lädt die drei Pakete bei jedem Lauf von un4seen.com. Weil das Repo öffentlich ist,
  kommen BASS-Dateien weder in ein Artefakt noch in den Cache, auch nicht neben den Testprogrammen.
- **Der Workflow** ist `.github/workflows/lumiviz-windows.yml` mit `tools/ci/`. Er läuft bei jedem Push auf `english/**`. Die Commit-Message
  bestimmt den Umfang: ohne Marke Bau, `unit`, `snapshot`; `[ci: all]` alles; `[ci: integration, images]` einzelne Prüfungen; `[ci: build]` nur
  der Bau, `[skip ci]` nichts (etwa für reine Doku; GitHub sucht diese Marke in der ganzen Message, auch
  eine bloße Erwähnung überspringt den Lauf). Das Ergebnis steht als Text auf `ci-results/<Branch>`, zuoberst `RESULT.txt`. Die Referenz liegt unter `tools/lang/baseline/`.
- **Dauer je Job**, erster voller Lauf am 2026-12-24 (`090ecfdd`), zusammen 96 min vom Push bis zum Ergebnis:

  | Job | Dauer |
  |-----|------:|
  | build | 55 min |
  | reference 1 bis 4 | 13, 24, 36, 40 min |
  | integration 1 und 2 | 13, 16 min |
  | images | 7 min |
  | unit, snapshot | je 3 min |
  | writers | 2 min |

  Die Dauer je Testdatei aus diesem Lauf steht in `tools/ci/durations.json`, danach werden die Jobs aufgeteilt.
- **Rot im ersten Lauf** sind 9 von 2252 Fällen. Erwartet bis 31i-6 (Flügel): `Loop Werte`, `Klangfassung` 30d, `31d-4`. Auch lokal rot:
  `Loop Pegel 27c`. Am Runner: `.avs: wie loadAvsFile` (Preset nicht im Repo), `ComposerBildquelle C2a` und `Kern-Editor 31g` (Rechenzeit,
  können schwanken), `S105 Aktionen der App` und `Instrument-Creator: Regler …` (Ursache offen).
- **Bilder** sind nur Runner gegen Runner vergleichbar: 117 der 1240 weichen von denen auf Patriks Rechner ab, trotz derselben Software-GL.
- **Referenz des Runners (A4)** ist der zweite volle Lauf vom 2026-12-24 (`b8e247c6`), abgelegt unter `tools/lang/baseline/`. Gegen den ersten
  Lauf waren gleich: 2251 von 2252 Testfällen und der ganze Schnappschuss. Der eine Fall (`Kern-Editor 31g`, eine Zeit) steht in
  `tests_varying.txt`. Bei `writers` hing die Konsolenausgabe von 8 Skripten am Namen des temporären Ordners; behoben, die Dateien waren
  gleich. Der dritte Lauf (`cbd134e9`) hielt gegen die Referenz bei allen 2252 Testfällen, dem Schnappschuss und den Schreibern bis auf eine
  Datei, in der ebenfalls dieser Ordner stand (`avi/resolvedPath.lvfx`); ihr Wert in der Referenz ist berichtigt, er gleicht dem von Patriks
  Rechner. Die Bilder stammen aus dem dritten Lauf, mit festem Beat und zweimal gezeichnet: 1236 von 1240 gleich. Fehlt
  `baseline/images.json`, zeichnet der Runner sie wieder zweimal und meldet Unterschiede in `images_twice.txt`.
- **Referenz auf Patriks Rechner (A4)** liegt unter `.claude/lang_reference/`, nicht im Repo, weil sie Presets und Stücke enthält, die nur dort
  sind: `tests/` (alle Testprogramme unter Release-clang mit ganzen Stücken, `local_run.py`), `tests/sounds.txt` (Prüfsummen von 550 Klängen,
  im zweiten Lauf Bit für Bit gleich) und `images_rtx.json` (3829 Presets auf der RTX, darin `asset/avs`, `asset/Milkdrop3` und eine feste
  Stichprobe aus `VisualsPresets`; 8 schwanken, `images_rtx_varying.txt`). Der zweite Durchgang der Unit- und Integrationstests war gleich. Lokal ist zusätzlich `Loop Spitze LV1 a` rot: Ballade Op. 23 und Nocturne cis-Moll liegen über −1 dBFS, wohl
  durch den bespannten Boden (31i-8); die Pegel setzt 31i-6.
- **Lua** steht wie BASS nicht im Repo (`.gitignore`). Der Runner baut 5.4.2 aus der amtlichen Quelle, mit Prüfsumme.
- **BASS wechselt unter gleicher Adresse die Fassung.** Jeder Lauf schreibt die Prüfsummen ins Ergebnis und meldet, wenn sie nicht die der
  Referenz sind.
- **Die Cloud** braucht die Köpfe von BASS für K2. `un4seen.com` steht nicht in der Vorgabeliste, Patrik trägt es ein (§6, A6). Qt und
  Clang kommen über conda-forge; `conda.anaconda.org` und GitHub stehen in der Vorgabeliste.
- **`CLAUDE.md` und `.claude/` sind nicht im Repo**, die Cloud sieht sie nicht. Der Auftrag aus A5 steht deshalb für sich und enthält alle
  Regeln, die gelten.
- **Fortsetzen nach Unterbruch:** Eine pausierte Umgebung kann verfallen, dann ist alles Ungepushte weg. Nach jedem geprüften Schritt wird
  gepusht und das Journal nachgeführt, sodass jede neue Sitzung am letzten Commit weitermacht. **Nicht dokumentiert ist, ob eine
  Sitzung nach einem erreichten Nutzungslimit selbst weiterläuft.** Allein die deutschen C++-Kommentare sind grob eine Million Token
  Ausgabe; mit einem Limit unterwegs ist zu rechnen. „Vollständig in Abwesenheit“ ist damit angestrebt, nicht zugesichert.

## 6. Ablauf

### Teil A — Vorbereitung, lokal mit Patrik

| Schritt | Inhalt | Fertig, wenn |
|---|---|---|
| **A1** | Glossar (§8), Coding-Standard an LumiViz anpassen | von Patrik freigegeben; danach fragt die Cloud nicht mehr nach Namen |
| **A2** | V1 bis V4 und V7 bauen, Prüfer aus UART (`tools/lang`) und Skinz übernehmen, Gegenproben. **Erledigt 2026-12-23** | zwei Läufe auf unverändertem Code gleich |
| **A3** | Workflow `lumiviz-windows.yml` nach dem Muster von UART: Bau `windows-ninja-testing-msvc`, Testprogramme auf Jobs verteilt, Ergebnis als Text auf einen eigenen Branch; Software-GL erproben | ein Lauf auf GitHub ist durch, die Dauer je Job gemessen |
| **A4** | Referenz auf dem Runner aufnehmen, dazu lokal unter Release-clang mit ganzen Stücken | zweiter Lauf ohne Abweichung |
| **A5** | Auftrag für die Cloud schreiben: [Englische_Codebasis_Auftrag](Englische_Codebasis_Auftrag.md). **Erledigt 2026-12-24** | aus sich heraus verständlich |
| **A6** | Patrik: committen, Branch `english/codebase` pushen, `un4seen.com` in der Umgebung erlauben, `master` auf GitHub schützen. **`master` geschützt 2026-12-24** (Regel `protect master`: kein Löschen, kein Force-Push; die Pflicht zum Pull Request galt bis zum Merge, seit PM1 a vom 2026-12-25 ist der direkte Push erlaubt). **Erledigt 2026-12-24** | der Branch steht auf GitHub |

A2 bis A4 gehören bewusst nicht in die Cloud: Hängt die Prüfung am Runner, soll das auffallen, solange Patrik da ist.

### Teil B — Code auf Englisch, Cloud

Reihenfolge entlang der Abhängigkeiten. Je Bereich drei Commits: **(1)** Dateien umbenennen, nur mit `#include` und `Source.cmake`,
**(2)** Bezeichner, **(3)** Kommentare. So erkennt Git jede Umbenennung, und `git log --follow` reicht über die Umstellung zurück.

| Welle | Bereich |
|---|---|
| **B0** — erledigt | Referenz bestätigen; vollständige Namenstabelle aus Glossar und Syntaxbaum erzeugen, auf Zusammenstöße prüfen |
| **B1** — erledigt | `AudioCore`, `InstrumentCore`, `InstrumentBody` |
| **B2** — erledigt | `InstrumentModels`, `InstrumentMeasure`, je Klasse |
| **B3** — erledigt | `EelTranspiler`, `HlslTranspiler`, `AvsParser`, `MilkParser`, `projects/exec`, `tools/` |
| **B4** — erledigt | App: `core`, `services`, `scripting`, `audio`, `paket`, `shape`, `sichttest` |
| **B5** — erledigt | App: `loop` |
| **B6** — erledigt | App: `composer`, `UI` |
| **B7** — erledigt | App: `visualizers` |
| **B8** — erledigt | Tests: Hilfen, Testdateien, Testnamen, Meldungen; Zuordnung alt → neu als Tabelle im Repo |
| **B9** — erledigt | Python und Skripte |
| **B10** — erledigt | Umgebungsvariablen und deutsche Kennungen nach EN4, eigener Schritt mit eigener Liste gewollter Änderungen |
| **B11** — erledigt | Namen in der lebenden Doku nachführen; R1 ohne Befund; voller Vergleich |

Ein Bezeichner wird im selben Commit überall umbenannt, auch in Tests; jeder Commit baut. Der Wechsel von B nach C ist ein eigener
Commit mit der Marke `[part-B-complete]` in der Message (EN6 a), das Ende von C trägt `[part-C-complete]`. Echte Git-Tags kann die Cloud
laut Doku nicht pushen; Patrik setzt sie bei Bedarf auf diese Commits. Der Stand nach B lässt sich für sich mergen.

### Teil C — Sprachwahl, Cloud, auf demselben Branch

| Welle | Inhalt |
|---|---|
| **C1** — erledigt | Logik von Anzeigetexten trennen; Texte außerhalb von `tr()` erfassen und anschließen; V1 mit `en` bleibt gleich |
| **C2** — erledigt | Laden der Sprache, Einstellung, `lumiviz_de.ts` im Bau, eigene Tests |
| **C3** — erledigt | Übersetzen: Menüs, Einstellungen, Player, Playlist |
| **C4** — erledigt | Übersetzen: Loop, Instrumente, Composer |
| **C5** — erledigt | Übersetzen: Effektkette, Feld-Tooltips, Referenzseiten |
| **C6** — erledigt | Übersetzen: Titel und Beschreibungen mitgelieferter Dateien |
| **C7** — erledigt | Vorgabe auf Deutsch; R2 bis R4; Handbuch mit deutschen Menünamen; Sichttest-Liste |
| **C8** — erledigt | voller Vergleich, Bericht |

Die Vorgabe wechselt erst in C7, damit bis dahin jeder Stand mit der Referenz vergleichbar bleibt.

### Regeln für die Cloud

- Umkehrbare Fragen entscheidet die Sitzung nach „sauber und richtig“ und trägt sie mit Begründung ins Journal ein. Angehalten wird nur, wenn
  ein Entscheid EN1 bis EN6, ein Dateiformat oder ein Bezugswert geändert werden müsste. Hängt nur ein Bereich fest, geht es
  mit dem nächsten weiter, und der offene Punkt steht zuoberst im Journal.
- Nichts Eigenes weglassen oder aufschieben. Kein Test wird abgeschwächt, kein Prüfer sieht danach weniger.
- Kein `clang-format` über ganze Dateien, Zeilenenden je Datei erhalten.
- Commit-Messages englisch, kein `Co-Authored-By`.

## 7. Abnahme durch Patrik

1. `UnitTests` und `IntegrationTests` ganz unter beiden Compilern. Gemessen in S304 unter Release-clang: 34 s und rund 8 min.
2. `ReferenceTests` und Klang-Prüfsummen mit ganzen Stücken gegen die lokale Referenz aus A4. Aufruf
   `local_run.py`, vorher `tests/sounds.txt` der Referenz in den neuen Ordner legen; dann `tests_diff.py --compare`. Gemessen in S308 unter
   Release-clang: rund 1 h für die Referenztests (sechs Prozesse zugleich) und 12 min für die übrigen. Dazu die Bilder auf der RTX
   (`images.py --gpu NVIDIA`, je Durchgang rund 25 min).
3. Sichttest-Liste auf Deutsch und Englisch: abgeschnittene Texte, Begriffe, Umschalten.
4. Merge über einen Pull Request (damals Pflicht nach der Regel `protect master`, seit PM1 a nicht mehr), **mit Merge-Commit**, nicht zusammengefasst; sonst verliert Git die Umbenennungen. Die reinen Umbenennungen kommen in
   `.git-blame-ignore-revs`.
   **Gemergt 2026-12-25, vor den Punkten 1 bis 3**; 1 und 2 sind seit 2026-12-26 erledigt (unten), 3 ist offen.
5. Danach lokal nachziehen, weil nicht im Repo: `CLAUDE.md`, Handover-Skripte und Memory (Testnamen, Filter, Pfade, Variablen). Variablen und
   Dateinamen sind seit S308 nachgezogen, Bezeichner und Testfilter bei Gebrauch.

### Ergebnis zu Nr. 1 und 2 (S309, 2026-12-25 bis 2026-12-26)

**Die Umstellung hat Klang, Bilder und Testergebnisse nicht verändert.** Kein Bezugswert wurde neu geschrieben.

| Prüfung | Ergebnis |
|---|---|
| Bau | Release-clang frisch 605 s, Testing-MSVC 1968 s, Debug frisch 270 s (CMakeCraft v0.16.4), alle ohne Fehler; Startmenüs und Anleitungen liegen neben den Exen |
| Alle Tests unter Release-clang mit ganzen Stücken, gegen die lokale Referenz | 2263 Fälle (2252 und 11 neue), 5 rot, dieselben 5 wie in der Referenz |
| `UnitTests`, `IntegrationTests` unter Testing-MSVC | 1878 Fälle, 2 rot: `Loop Freeze 30d` (wie in der Referenz) und `Loop core editor 31g` (Zeitgrenze 2 s, gemessen 3,4 bis 3,5 s; auf dem Runner schon vor der Umstellung rot) |
| Bilder auf der RTX, 3829 Presets | 78 Abweichungen von der Referenz; die alte Exe weicht heute ebenso ab (unten) |
| `tools/AvsRef`, `tools/MilkdropRef` | bauen mit Visual Studio 18; Bilder gleich wie die alten Exen, bis auf ein Preset, das auch mit der alten Exe schwankt |
| Startmenüs | beide durchgespielt, Stapel (133 und 8 Bilder) und Ansehen |

- **Die fünf roten Fälle** unter Release-clang: `Loop values`, `Loop peak LV1 a`, `Loop Salamander 31d-4`, `Loop level 27c`,
  `Loop Freeze 30d`.
- **Bilder:** Die meisten Abweichungen (74) liegen in der MilkDrop-Stichprobe aus `VisualsPresets`. Zur Gegenprobe wurde der Stand vor der
  Umstellung (`4c0e5227`) neu gebaut und im Wechsel mit dem heutigen gezeichnet. In dieser Stichprobe (500 Presets) unterscheiden sich alte und
  neue Exe in 0 bis 1 Bildern, die alte Exe weicht aber selbst in 74 von der Referenz ab. Geändert hat sich also die Umgebung seit der Aufnahme;
  was, ist nicht geklärt. In den Ordnern der übrigen Abweichungen (490 Presets) unterscheiden sich alte und neue Exe in 3 bis 5 Bildern, zwei
  Läufe derselben Exe in 4. `images_rtx.json` taugt damit nicht mehr als Bezug; alte und neue Exe im Wechsel zeichnen.
- **Unter Last schwanken die Bilder stärker** (120 statt 83 Abweichungen, roh gezählt): Bildvergleiche allein laufen lassen.
- **Ein Fehler der Umstellung behoben:** `Loop level 27c` suchte in `instrument_levels.py` nach Zeilen mit LF; seit der Umbenennung liegt die
  Datei hier mit CRLF. Der Test liest sie jetzt im Textmodus.
- **Korpus-Tests liefen leer:** Die Klone der Referenz-Repos heißen seit ihrer Archivierung `../ref-2026-08-07`. Die Tests suchten `../ref`,
  schon bei der Aufnahme der Referenz, und meldeten grün mit null Prüfungen. Der Name ist überall nachgezogen; danach unter beiden Compilern
  grün mit 35 AVS-, 558 Winamp- und 327 ISF-Dateien (`UnitTests` 485 550 Prüfungen, vorher 482 041). Einen Vergleich mit dem Stand vor der
  Umstellung gibt es für sie nicht.

## 8. Glossar

Eigene Datei: [Englische_Codebasis_Glossar](Englische_Codebasis_Glossar.md), mit Regeln, Namensräumen und den Begriffen zum Durchsehen
(dort §3). Freigegeben von Patrik am 2026-12-23.

## 9. Entscheide

Entschieden von Patrik am 2026-12-23 (Session 308).

| Nr. | Frage | Status |
|---|---|---|
| EN1 | Darf die Cloud auf `english/codebase` committen und pushen? | **a** — ja, nur auf diesem Branch; `master`, Merge und Force-Push bleiben bei Patrik |
| EN2 | Wann startet die Umstellung gegenüber Stufe 31i? | **b** — sofort, 31i ruht bis nach dem Merge. Patrik wollte a nur, wenn 31i ohne Hörtest geht; 31i-6 braucht ihn (FW1 a). Der Code auf `master` ruht ab der Referenz (A4). Die drei erwartet roten Punkte müssen mit denselben Meldungen rot bleiben |
| EN3 | Werden Proben und Recherche-Skripte unter `docs/` übersetzt? | **c** — nur Code; Dokumentation und Recherche bleiben in der ursprünglichen Sprache; Skripte, die Code erzeugen, erzeugen ihn englisch |
| EN4 | Was geschieht mit deutschen Kennungen und Umgebungsvariablen? | **a** — englisch, eigener Schritt B10 |
| EN5 | Wirkt die Sprachwahl sofort oder nach einem Neustart? | **a** — nach einem Neustart |
| EN6 | Wo endet der Lauf: Teil B und C in einem Zug oder Halt nach Teil B? | **a** — in einem Zug, der Wechsel ist in den Commits markiert |
