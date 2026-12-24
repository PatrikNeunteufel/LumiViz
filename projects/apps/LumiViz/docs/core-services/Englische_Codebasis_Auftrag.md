# Englische Codebasis und Sprachwahl — Auftrag für die Cloud-Sitzung

> **Version:** 1.0.0  
> **Datum:** 2026-12-24 (Session 308)  
> **Typ:** Auftrag, Schritt A5 aus dem [Plan](Englische_Codebasis_Plan.md)  
> **Branch:** `english/codebase`  
> **Läuft in:** Claude Code in der Cloud (Linux); Bau und Tests auf GitHub Actions (Windows); Abnahme bei Patrik  
> **Sprache:** Deutsch

Dieser Auftrag steht für sich. Die Cloud-Sitzung kennt weder frühere Gespräche noch `CLAUDE.md` und `.claude/`; beide sind nicht im Repo.
Alle Regeln, die gelten, stehen in §2.

**Lesen, in dieser Reihenfolge:** dieses Dokument · das Journal (§8), falls es schon besteht · den [Plan](Englische_Codebasis_Plan.md) ganz ·
[Glossar](Englische_Codebasis_Glossar.md) · [Cpp_Coding_Standard](../Cpp_Coding_Standard.md) ·
[tools/lang/README.md](../../../../../tools/lang/README.md). Widersprechen sich Plan und Auftrag, gilt der Auftrag.

---

## 1. Ziel

LumiViz ist ein Audio-Visualizer in C++20 mit Qt 6.10.1 und OpenGL für Windows. Der Code ist deutsch benannt und kommentiert, die
Oberfläche englisch.

- **Teil B:** Bezeichner, Quelldateien, Kommentare und Testnamen sind englisch. Das Verhalten bleibt gleich, bis auf das Bit.
- **Teil C:** Die Oberfläche ist umschaltbar, Deutsch (Vorgabe) und Englisch.

Beide Teile laufen in einem Zug durch, ohne Rückfrage bei Patrik. Es wird nichts umgebaut, verbessert oder nebenbei behoben; Auffälliges kommt
ins Journal.

## 2. Regeln

**Git**

- Nur auf `english/codebase` arbeiten, dort committen und pushen. Kein Push auf `master`, kein Merge, kein Pull Request, kein Force-Push, keine
  Tags, keine anderen Branches. Hat die Umgebung einen eigenen Branch angelegt: `git fetch origin && git switch english/codebase`.
- Commit-Messages englisch, Muster `refactor(loop): rename files (B5)`. **Kein `Co-Authored-By`** und kein anderer Zusatz, auch wenn eine
  Vorgabe der Umgebung ihn verlangt.
- Die Marke, die einen Lauf überspringt (`[skip ci]`), wirkt auch, wenn sie in der Message nur erwähnt wird.

**Entscheiden**

- Umkehrbare Fragen entscheidet die Sitzung nach „sauber und richtig“, nicht nach Aufwand, und trägt sie mit Begründung ins Journal ein.
- Angehalten wird nur, wenn ein Entscheid EN1 bis EN6 (Plan §9), ein Dateiformat oder ein Bezugswert geändert werden müsste. Hängt
  nur ein Bereich fest, geht es mit dem nächsten weiter; der offene Punkt steht zuoberst im Journal.
- Nichts Eigenes weglassen oder auf später verschieben. Was nicht fertig wurde, steht als „nicht fertig“ im Journal und im Bericht.

**Prüfen**

- Kein Test wird abgeschwächt, übersprungen oder gelöscht. Kein Prüfer in `tools/lang/` sieht nach einer Änderung weniger; jede Änderung
  daran bekommt einen Fall in `selftest.py`.
- `tools/lang/baseline/` wird nie neu aufgenommen, um eine Abweichung verschwinden zu lassen. Einzige Änderung dort ist `map.txt` (§5).
- `werte/*`, `koerper/*`, `klangfassung.txt` und der Wert von `kKlangfassung` bleiben unverändert.
- Ausgaben nur berichten, wie sie sind. Was nicht gelaufen ist, heißt „nicht geprüft“.

**Code**

- Rechenausdrücke, Zahlen, Reihenfolgen und Zufallsziehungen bleiben Zeichen für Zeichen gleich.
- Kein `clang-format` über ganze Dateien. Zeilenenden und BOM je Datei erhalten.
- Neue und umbenannte Quelldateien in die zuständige `Source.cmake` eintragen; es gibt kein Glob.
- Auf ein deutsches „ folgt in einem C++-Literal nie ein ASCII-Anführungszeichen.
- `externals/`, `harvest/`, `hoertest/`, `cmakecraft.pin` und `CMakeCraftBootstrap.cmake` nicht anfassen. Fehlt dem Build-System
  (CMakeCraft) etwas, ins Journal eintragen und innerhalb dieses Repos lösen.
- BASS ist proprietär: nie committen, nie in ein Artefakt oder einen Cache.

**Sprache**

- Antworten an Patrik auf Deutsch, knapp und in Klartext. `.md` deutsch, Code, Kommentare, Logmeldungen und Commits englisch.
- Markdown nach CommonMark: Jede `>`-Zeile eines Dokumentkopfs außer der letzten endet mit zwei Leerzeichen.

**Unteragenten** sind erlaubt, vor allem für Kommentare und Übersetzungen, höchstens vier zugleich. Jeder bekommt eigene Dateien, das Glossar
und die Namenstabelle; Commits macht nur die Hauptsitzung, nach eigener Prüfung.

## 3. Einrichten

```bash
bash tools/ci/cloud_setup.sh        # wiederholbar, legt alles unter ~/lumi_env ab (rund 3 GB)
source ~/lumi_env/activate.sh       # in jeder neuen Shell
```

Das Skript holt Clang 22, CMake und Qt 6.10.1 von conda-forge, die Köpfe von BASS von un4seen.com, konfiguriert `linux-clang-release` und fährt
den Selbsttest der Prüfer. Es ist unter Ubuntu mit einem frischen Klon erprobt. **Unter Linux wird nur gelesen, nicht gebaut:** Den Bau macht
GitHub.

- Meldet es einen gesperrten Host, fehlt eine Freigabe in der Umgebung (§9). Dann mit dem beginnen, was ohne K2 geht (Namenstabelle, Glossar
  ergänzen), nicht ohne K2 umbenennen, und Patrik in der Sitzung den Host nennen.
- Ist die Historie abgeschnitten (`git rev-parse --is-shallow-repository`), hilft `git fetch --unshallow`; `code_diff.py` braucht frühere Commits.
- Ein Befehl darf im Vordergrund höchstens 10 Minuten laufen. Längeres in den Hintergrund, mit Ausgabe in eine Datei.

**Fortsetzen nach einem Unterbruch:** Eine pausierte Umgebung kann verfallen; dann ist alles Ungepushte weg. Zuerst das Journal lesen, dann
`git log`, dann das Einrichten wiederholen und beim ersten nicht erledigten Schritt weitermachen.

## 4. Lauf auf GitHub

Jeder Push auf `english/**` startet den Workflow. Es zählt die Message des **letzten** Commits im Push.

| Marke | Wirkung | Dauer |
|---|---|---|
| keine | Bau, `unit`, `snapshot` | rund 60 min |
| `[ci: build]` | nur der Bau | rund 50 min |
| `[ci: integration, images]` | Bau und diese Prüfungen; möglich sind `unit`, `integration`, `reference`, `snapshot`, `images`, `writers` | Bau und die längste Prüfung |
| `[ci: all]` | alles | 85 bis 100 min |
| `[skip ci]` | kein Lauf | – |

- Ergebnis holen: `python tools/ci/result.py --commit <commit> --wait 9`. Exit 0 = wie die Referenz, 2 = Abweichung oder Abbruch, 4 = noch nicht
  fertig (nochmals aufrufen), 5 = kein Lauf. Die Dateien liegen danach in `out/ci_result/`, zuoberst `RESULT.txt`.
- **Ein Push mit Lauf bricht den laufenden Lauf ab.** Wird währenddessen weitergearbeitet, Zwischenstände mit `[skip ci]` in der letzten
  Message pushen; das startet nichts und bricht nichts ab.
- Bei einem roten Bau steht der Grund in `out/ci_result/build/build.txt`. Erst beheben, dann weiter.
- Ist ein Lauf aus Gründen des Runners gescheitert (Download, Abbruch), denselben Stand mit einem leeren Commit neu anstoßen.
- Darf die Sitzung `.github/workflows/` nicht pushen, den Workflow unverändert lassen und die Änderung unter `tools/ci/` lösen.

**Was rot sein muss:** 9 der 2252 Fälle sind in der Referenz rot (Plan §5) und müssen mit denselben Werten rot bleiben. Wird einer grün, ist
das eine Abweichung und wird untersucht. Schwankt eine Prüfung, die in keiner `*_varying.txt` steht, zweimal denselben Commit laufen lassen,
bevor sie dort mit Grund eingetragen wird. Ein abweichendes Bild hat der Runner vorher schon bis zu zweimal neu gezeichnet; was dann noch
gemeldet wird, ist zuerst als echte Änderung zu untersuchen.

**Gewollte Unterschiede** stehen Zeile für Zeile, wie das Werkzeug sie ausgibt, unter einer `#`-Zeile mit dem Grund. Ein Eintrag, der nicht
eintritt, ist ein Fehler.

| Datei in `tools/lang/` | Für |
|---|---|
| `expected_changes.txt` | V1 bis V3 (Schnappschuss) |
| `expected_tests.txt` | V4: neue Testfälle, andere Meldungen |
| `expected_writers.txt` | V7: übersetzte Konsolentexte der Python-Skripte, nie erzeugte Daten |
| `allowed.txt` | R1: deutsche Wörter, die bleiben |

## 5. Teil B — Code auf Englisch

### B0 — Grundlage

1. **Fünf Typkorrekturen**, eigener Commit `fix: same integer type on both sides`. `long long` und `std::int64_t` sind unter Linux verschiedene
   Typen, dort kann K2 diese Stellen sonst nicht lesen; unter Windows ändert sich nichts:
   `std::max<std::int64_t>(` in `InstrumentCore/src/Handweg.cpp:34` und `loop/Psola.cpp:279`, `std::min<std::int64_t>(` in
   `loop/WaveKlang.cpp:261`, `:292`, `:300`.
2. **Bezug von K2** aufnehmen:
   `python tools/lang/bindings.py --take ~/lumi_env/base.json.gz --build out/build/linux-clang-release --jobs 4`. Erwartet: 579 Quellen, 0 Fehler,
   rund 942 000 Namen. Der Lauf brauchte 45 min Rechenzeit, auf vier Kernen also rund 12 min oder mehr: im Hintergrund.
3. **Journal** anlegen (§8).
4. **Werkzeug zum Umbenennen** unter `tools/lang/rename.py` bauen, mit Fällen in `selftest.py`. Es nimmt eine Namenstabelle im Format
   von `code_diff.py` und die Fakten aus `bindings.py` und ersetzt nur Bezeichner-Token, nie Literale und Kommentare. Namen mit mehreren
   Bedeutungen (`alt a|b`) löst es über die Deklaration auf. Kein Suchen-und-Ersetzen über den Text.
5. **Namenstabelle** für alle Bezeichner und Dateien aus Glossar und Syntaxbaum erzeugen und unter `tools/lang/names/<welle>.txt` ablegen. Was das
   Glossar nicht deckt, wird nach dessen §1 entschieden und dort ergänzt. Vor der ersten Welle die ganze Tabelle auf Zusammenstöße prüfen
   (`code_diff.py`, `windows_macros.txt`, Methoden der Qt-Basisklassen).
6. Push mit `[ci: all]`. Der Lauf muss ohne Abweichung enden. Erst dann beginnt B1.

### B1 bis B9 — Wellen

Reihenfolge und Bereiche nach Plan §6. Je Bereich drei Commits:

| Commit | Inhalt | Prüfung vor dem Commit |
|---|---|---|
| **1 Dateien** | `git mv`, `#include`, `Source.cmake`, Pfade in Skripten; sonst nichts | `code_diff.py --base HEAD --mode names --map <schritt>` |
| **2 Bezeichner** | im selben Commit an allen Stellen, auch in Tests | dasselbe; dazu `bindings.py` vorher und nachher mit `--compare … --map <schritt>` |
| **3 Kommentare** | sinngemäß, nicht Wort für Wort | `code_diff.py --base HEAD --mode comments` |

- `<schritt>` enthält nur die Namen dieses Commits. Nach jedem Commit gehen sie in `tools/lang/baseline/map.txt` ein, im selben Commit:
  Diese Datei führt vom Stand der Referenz zum heutigen. Wird ein Name zweimal geändert, steht dort alt → neueste Fassung.
- Nach Commit 1 neu konfigurieren (`cmake --preset linux-clang-release`), bevor `bindings.py` läuft.
- `bindings.py --only <Text im Pfad>` liest nur einen Bereich und reicht zwischendurch. Vor jedem Push läuft es einmal ganz: 0 Fehler heißt
  zugleich, dass jede Quelle sich übersetzen lässt. Während es läuft, keine Quelle ändern.
- Code hinter `_WIN32` und in Makros sieht `bindings.py` nicht; dort prüfen `code_diff.py` und der Bau unter Windows. Diese Stellen selbst lesen.
- `tools/AvsRef` und `tools/MilkdropRef` baut der Runner nicht. Eigenen Code dort umstellen und als „nicht gebaut“ führen; `patched/` ist fremder
  Quelltext, dort nur unsere Kommentare.
- **Push je Welle** mit `[ci: all]`; bei B5, B6 und B8 zusätzlich dazwischen, wenn ein Bereich fertig ist.

**Was wie behandelt wird**

| Fall | Regel |
|---|---|
| Zeichenketten | byte-gleich. Ausnahmen: `#include`, Pfade umbenannter Quelldateien, Testnamen und Testmeldungen (B8), Logmeldungen, Konsolentexte der Skripte (B9), Kennungen (B10). Jede steht als `"alt" "neu"` in der Namenstabelle |
| Namen von Datendateien und ihren Ordnern (`asset/`, `werte/`, `koerper/`) | bleiben: Formate, Dokumentation und Skripte außerhalb des Repos verweisen darauf |
| `.md` neben einem Header | heißt mit dem Header um; der Text bleibt deutsch, Namen darin werden nachgeführt |
| Verweise in Kommentaren (`S216`, `KQ18 a`, `Loop_Konzept §4r`) | bleiben |
| `FieldDocs.cpp`, `FieldBindings.cpp` | nie von Hand. `harvest_field_docs.py` erzeugt sie; V7 verlangt, dass Datei und Ausgabe des Skripts gleich sind. Das Skript liest Kommentare und Namen aus C++; ändert sich dadurch ein angezeigter Text oder `inventory_docs.json`, ist der Kommentar falsch übersetzt |
| `windows_ci.py`, `plan.py`, `durations.json`, `snapshot.py` | nennen Testdateien und Programme; im selben Commit nachführen |
| Aktionen der Sichttest-Steuerung, Marken der Hörlisten, `.sichttest/` | bleiben, andere Programme lesen sie |
| Testnamen | Verfahrenskürzel vorn behalten, kein Komma im Namen |

**Gesamtbeweis nach B9**, bevor B10 neuen Code bringt: `code_diff.py --base <letzter Commit vor B1> --mode names --map
tools/lang/baseline/map.txt` und K2 gegen `base.json.gz` aus B0, beides ohne Befund. Ist `base.json.gz` verloren, aus einem Auszug jenes Commits
neu aufnehmen (`bindings.py --tree`). `code_diff.py` meldet jede neue Quelldatei; neue Werkzeuge gehören deshalb in B0.

### B10 — Umgebungsvariablen und Kennungen (EN4 a)

- Alle `LUMIVIZ_…` mit deutschen Teilen auf Englisch, überall zugleich: C++, Python, `tools/`, Workflow. Zuordnung alt → neu als Tabelle in
  `docs/core-services/Englische_Codebasis_Variablen.md`, weil Patriks lokale Skripte sie nachziehen müssen.
- Deutsche Schlüssel der Einstellungen (etwa `kamera/aufnahmeDauer`): Beim ersten Start wird der alte Wert übernommen, mit eigenem Testfall.
- Dateiformate behalten ihre Schlüssel. Findet sich ein deutscher Schlüssel in einem Format, bleibt er und kommt ins Journal.
- Die Zeilen in `expected_changes.txt` sind hier die einzigen erlaubten Abweichungen.

### B11 — Abschluss von Teil B

1. Geänderte Namen in der lebenden Dokumentation nachführen (Modul-Doku, Konzepte, `INDEX.md`, `Offene_Punkte.md`, Coding-Standard), nicht in
   Changelogs, Berichten, Proben und Recherchen.
2. `audit.py --check` mit Exit 0. Jede Ausnahme einzeln und mit Grund in `allowed.txt`.
3. `[ci: all]` ohne Abweichung. Danach ein eigener Commit mit `[part-B-complete]` und den Zahlen des Laufs in der Message.

## 6. Teil C — Sprachwahl

Bauweise nach Plan §4, Wellen C1 bis C8 nach Plan §6. Dazu:

- `lupdate` und `lrelease` liegen nach dem Einrichten im Pfad. Auf dem Runner und bei Patrik kommen sie mit Qt; fehlen sie beim Bau, bricht er mit
  klarer Meldung ab.
- **V1 mit `en` bleibt bis zum Schluss gleich der Referenz.** Die Tests stellen die Sprache fest auf `en`; das kommt in C2, bevor sich eine
  Vorgabe ändert. Neue Fälle für `de` stehen in `expected_tests.txt`, neue Elemente der Oberfläche (die Einstellung *Language*) in
  `expected_changes.txt`.
- C1 zuerst: Wo Code einen angezeigten Text vergleicht oder speichert (`KitFenster.cpp:534` ist ein Fund), kommt eine Kennung. Texte in
  statischen Variablen entstehen vor dem Laden der Sprache und bleiben sonst englisch; dafür ein eigener Test.
- **Deutsche Texte:** kurz, in der Anrede der bestehenden Handbuchtexte, dieselben Wörter wie im
  [Benutzerhandbuch](../Benutzerhandbuch.md). Fachwörter, die im Deutschen englisch bleiben (Loop, Clip, Sample, Pitch, Mute …), stehen in einer
  neuen Glossarspalte. Was in beiden Sprachen gleich ist, steht mit Grund in `tools/lang/same_ok.txt`.
- Prüfer für R3 und R4 (fehlende Übersetzung, Platzhalter, doppelte Kürzel, zu breite Texte) bauen und mit absichtlichen Fehlern gegenprüfen.
- Im Handbuch stehen danach die deutschen Menünamen. `test_HandbuchBeispiele` liest seine Skriptbeispiele; sie bleiben gleich.
- C7 legt die Sichttest-Liste für Deutsch und Englisch unter `docs/ui/Sichttest_Sprachwahl.md` ab, je Punkt *Vorbereiten*, *Tun*, *Erwartet*.
- C8: `[ci: all]` ohne unerwartete Abweichung, danach der Commit mit `[part-C-complete]`.

## 7. Fertig heißt

- `[part-B-complete]` und `[part-C-complete]` sind gepusht, der letzte Lauf mit `[ci: all]` hat Exit 0.
- `audit.py --check` ist sauber; R2 bis R4 sind ohne Befund.
- Der Plan trägt den Stand je Welle (Stufe ersetzt, nicht angehängt), das Journal ist vollständig.
- Der Bericht `docs/core-services/Englische_Codebasis_Bericht.md` nennt: was umgestellt ist, mit Zahlen; was wie geprüft wurde; **was nicht
  geprüft ist**; alle selbst getroffenen Entscheide; Befunde am Bestand; was Patrik lokal nachziehen muss (`CLAUDE.md`, Skripte und Notizen mit
  alten Testnamen, Pfaden und Variablen).

**Bleibt für Patrik** (Plan §7): Release-clang und Debug, Ton, echte Grafikkarte, die lokale Referenz mit Presets und Stücken, die nicht im
Repo sind, Sichttest, Merge.

## 8. Journal

`docs/core-services/Englische_Codebasis_Journal.md`, nach jedem Commit-Paket nachgeführt und mitgepusht. Aufbau, von oben:

1. **Stand** — eine Zeile: letzter fertiger Schritt, nächster Schritt, Commit und Ergebnis des letzten Laufs. Wird ersetzt.
2. **Offen für Patrik** — nur, was wirklich seinen Entscheid braucht; je Punkt Ort, Problem, Optionen, Empfehlung mit Grund.
3. **Tabelle der Schritte** — Schritt, Status, Commits, Lauf.
4. **Entscheide der Sitzung** — nummeriert, mit Begründung.
5. **Befunde am Bestand** — nicht geändert, mit Datei und Zeile.

## 9. Start durch Patrik

1. Schritt A6 erledigen: In den Einstellungen der Cloud-Umgebung unter *Network access* die Stufe *Limited* lassen, *Allow package managers*
   angehakt lassen und unter *Allowed domains* eintragen: `un4seen.com` und `*.un4seen.com`. `master` ist seit
   2026-12-24 auf GitHub geschützt (Regel `protect master`), weil die Cloud laut Doku sonst auf jeden Branch pushen könnte.
2. Neue Cloud-Sitzung mit diesem Repository und dem Branch `english/codebase`, Modus *Accept edits*.
3. Diesen Text einfügen:

```text
Lies projects/apps/LumiViz/docs/core-services/Englische_Codebasis_Auftrag.md auf dem Branch english/codebase und führe ihn vollständig aus: zuerst Teil B, dann Teil C, in einem Zug und ohne Rückfrage bei mir. Commits und Pushes sind dir nur auf english/codebase erlaubt. Besteht das Journal schon, mach dort weiter, wo es aufhört.
```

Bleibt die Sitzung stehen, etwa nach einem erreichten Nutzungslimit, genügt „Mach weiter“ oder derselbe Text in einer neuen Sitzung. Ob sie nach
einem Limit von selbst weiterläuft, ist nicht dokumentiert.
