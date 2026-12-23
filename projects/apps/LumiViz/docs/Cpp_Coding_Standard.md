# C++ Coding Standard — LumiViz (Projekt-Fassung)

> **Version:** 1.0.0  
> **Datum:** 2026-12-23 (Session 308)  
> **Typ:** Standard  
> **Status:** verbindlich, freigegeben von Patrik am 2026-12-23  
> **Sprache:** Deutsch  
> **Herkunft:** Projekt-Fassung von Communication Studio (2026-05-31), am Bestand von LumiViz gemessen

Gemessen an 992 C++-Dateien unter `projects/` mit 436 000 Zeilen. Wo der Bestand einheitlich ist, folgt der Standard dem Bestand. Zahlen in
Klammern sind Vorkommen am 2026-12-23.

---

## 1. Geltungsbereich

Gilt für allen C++-Code unter `projects/` (App, Bibliotheken, Programme, Tests) und für eigenen Code unter `tools/`. **Ausgenommen:**
`externals/`, `harvest/`, Proben unter `docs/` und erzeugte Dateien wie `FieldDocs.cpp`; bei diesen gilt der Standard für den Erzeuger.

**Grundprinzipien:** Lesbarkeit vor Cleverness · RAII vor manuellem Lifetime · modernes C++20 · keine stillen Truncations oder Casts ·
Rückgabewerte prüfen · Variablen initialisieren.

## 2. Sprachversion

- **C++20**, gebaut unter MSVC und clang. Jede Änderung muss unter beiden übersetzen.
- **Empfohlen:** `std::optional` (708), `std::unique_ptr` / `make_unique`, `override` (909), `explicit`, `enum class` (214),
  `std::span`, `std::string_view`, `auto` wo es die Lesbarkeit erhöht.
- **Vermeiden:** rohes `new` / `delete` außer mit Qt-Parent, C-Casts, `using namespace` im Header (8 Altfälle), Makros für Konstanten,
  Lambdas als Vorgabe von Feldern in Headern (MSVC nummeriert sie je Übersetzungseinheit, der Linker verwechselt sie; S306).

## 3. Datei-Kopf (Pflicht)

Jede Datei beginnt mit einem Doxygen-Block. Pflicht sind `@file` und `@brief`; darunter steht in Sätzen, was die Datei tut und warum
sie so gebaut ist, mit Verweis auf Konzept und Entscheid.

```cpp
/**
 * @file ToneState.hpp
 * @brief Loop: how far a tone has been computed, and whether to go on (Spielweisen_Konzept.md §4.2, LS1 a)
 *
 * A tone job computes one tone after another per thread. ...
 */
#pragma once
```

`@author` und `@date` sind nicht verlangt; Git führt beides.

## 4. Datei- und Modul-Organisation

- **Dateinamen `PascalCase`** auf Englisch, wie der Haupttyp. Testdateien heißen `test_<Subject>.cpp`.
- **Endungen:** `.hpp`, `.cpp`, `.tpp` bei Bedarf.
- **`#pragma once`** (406 von 411 Headern).
- **Neue Dateien** kommen in die zuständige `Source.cmake`; es wird nicht geglobbt.
- **Includes:** in der `.cpp` zuerst der eigene Header, dann andere Projekt-Header mit `"…"`, dann Qt, Externals und Standard mit `<…>`;
  Gruppen durch Leerzeile getrennt. Keine Pfade mit `../`.
- **Modul-Doku** liegt als `.md` neben dem Header (Format CppModuleDoc).
- **Richtung der Abhängigkeiten:** Bibliotheken unter `projects/libs/` kennen die App nicht. `InstrumentCore`, `InstrumentModels`,
  `InstrumentMeasure` und `AudioCore` sind frei von Qt. `loop/` bindet nichts aus `composer/` ein; ein Test wacht darüber.

## 5. Formatierung

- **Allman-Klammern** für Typen, Funktionen und Kontrollstrukturen. Bei Lambdas steht `{` auf derselben Zeile.
- **4 Leerzeichen**, keine Tabs. Inhalt von Namensräumen ist nicht eingerückt; geschachtelt als `namespace lumi::loop`.
- **Zeiger und Referenz links:** `QWidget* widget`, `const Loop& loop`.
- **Zeilenlänge höchstens 120.** Der Bestand liegt zu 95 % unter 104 Zeichen, rund 2 % der Zeilen sind länger als 120.
- **Einzeilige Rümpfe** ohne Klammern sind erlaubt: `if (!loop) return;`.
- **Kein `clang-format` über bestehende Dateien.** Die Konfiguration im Repo-Root (Zeilenlänge 80) entspricht dem Bestand nicht und würde
  ganze Dateien umschreiben.
- Zeilenenden und BOM einer Datei bleiben, wie sie sind.

## 6. Namenskonventionen

Namen sind **englisch**. Das Wort gibt das [Glossar](core-services/Englische_Codebasis_Glossar.md) vor.

| Entität | Konvention | Beispiel |
|---|---|---|
| Namensraum | klein | `lumi::loop`, `lumi::audio` |
| Klasse, Struct | `PascalCase` | `LoopPlayer`, `StringSet` |
| Interface | `I` + `PascalCase` | `IAudioEngine` |
| Enum und Enum-Werte | `PascalCase`, immer `enum class` | `EffectKind::Reverb` |
| Funktion, Methode | `camelCase`, beginnt mit einem Verb, wenn sie etwas tut | `setLevel()`, `computeTone()` |
| Funktion, die nur liefert | Substantiv, `…From` oder `…At` | `level()`, `valueAt()` |
| Ja/Nein | `is…`, `has…`, `can…` | `isEmpty()`, `hasStrings()` |
| Parameter, lokale Variable | `camelCase` | `filePath`, `stringIndex` |
| Member einer Klasse | `m_` | `m_loop`, `m_timer` |
| Feld eines `struct` ohne Invarianten | `camelCase` ohne Präfix | `note.length` |
| Konstante (`constexpr`, `const` im Namensraum) | `k` + `PascalCase` | `kSoundRevision` |
| Statische, globale, thread-lokale Variable | `s_`, `g_`, `t_` | `s_instance`, `t_state` |
| Makro | `UPPER_CASE` mit `LUMI_` | `LUMI_X64` |

- **Einheit am Ende**, wo sie nicht aus dem Typ folgt: `lengthMs`, `cutoffHz`, `levelDb`, `durationS`.
- **Kein Zeiger-Präfix.** Neue Member heißen `m_label`, nicht `m_pLabel`. Die 927 Stellen unter `UI/` bleiben, bis sie ohnehin geändert
  werden; die englische Umstellung fasst sie nicht an.
- **Formelzeichen** dürfen heißen wie in der Quelle (`f0`, `B`, `omega`), wenn die Quelle im Kommentar steht.

## 7. Klassen und Strukturen

- **`struct`** für Daten ohne Invarianten, **`class`** für alles mit Invarianten oder Logik.
- **Reihenfolge:** öffentliche Schnittstelle zuerst, private Member zuletzt.
- **`explicit`** für Konstruktoren mit einem Argument, **`override`** für jede überschriebene virtuelle Methode.
- **`[[nodiscard]]`** für jede Funktion, die nur einen Wert liefert oder deren Ergebnis Erfolg meldet (4033 im Bestand).
- Felder werden an der Deklaration initialisiert.

## 8. Besitz und Lebensdauer

- **RAII immer.** Besitz über `std::unique_ptr`; `std::shared_ptr` nur, wo mehrere Threads oder Halter denselben unveränderlichen Wert
  teilen (Klänge, Rechenkerne).
- **Qt-Parent** ist der zweite zulässige Besitz: ein Widget mit Parent ist ein roher Zeiger ohne `delete`.
- Rohe Zeiger sind sonst nur Beobachter.
- **Reihenfolge beim Ein- und Abschalten** von Threads und Pipelines nach
  [Bootstrap_Integration §6](core-services/Bootstrap_Integration.md). Panels sterben vor den Diensten.
- Keine Referenz auf Teile eines temporären Objekts, auch nicht in `for (… : f(x).front().parts)`.

## 9. Fehlerbehandlung

- **Exceptions sparsam** (45 `throw`), nicht über Thread- oder Bibliotheksgrenzen und nicht für erwartbare Fälle.
- **Erwartbares Scheitern:** `std::optional`, `bool` oder ein Ergebnistyp mit Meldung. Der Aufrufer prüft.
- Divisor vor `/` und `%` prüfen, Eingaben aus Dateien richten oder ablehnen.
- **Protokoll** über `BasicLogger`, englisch; kein `std::cout` außer in Kommandozeilenprogrammen und Tests.

## 10. Nebenläufigkeit

- **Widgets nur im GUI-Thread.** Zurück dorthin über Signale oder `QMetaObject::invokeMethod` ohne blockierendes Warten.
- Rechnungen laufen auf dem gemeinsamen Pool; wer selbst auf dem Pool läuft, startet keinen zweiten.
- **Teure Vorbereitungen**, die mehrere Threads zugleich verlangen, über `EinmalJe` (S304), nicht über „suchen, außerhalb der Sperre bauen,
  ablegen“.
- Signale außerhalb einer Sperre senden. Lange Rechnungen fragen nach Abbruch.
- Im Audio-Callback keine Sperre, auf die ein langsamer Thread warten lässt, und keine Allokation.

## 11. Rechnen

- **Gleiche Eingabe, gleiche Ausgabe:** kein `std::random_device` und keine `std::uniform_*_distribution` im Klang; Zufall aus einer Saat.
- Rechenausdrücke werden nicht nebenbei umgeformt, auch nicht „mathematisch gleich“.
- Ändert sich der Klang bei gleicher Eingabe, steigt `kKlangfassung`.
- Ein Wert aus der Literatur nennt im Code seine Quelle, eine Annahme heißt Annahme.

## 12. Texte und Dateiformate

- **Sichtbare Texte** englisch in `tr()`, Deutsch kommt aus der Übersetzungsdatei. Kein Code vergleicht oder speichert einen angezeigten Text.
- **Schlüssel** in Dateien und Einstellungen englisch in `camelCase`, neue Felder immer schreiben.
- In C++-Literalen folgt auf „ nie ein ASCII-Anführungszeichen.

## 13. Kommentare und Dokumentation

- **Code, Kommentare und Testnamen sind englisch**, Dokumentation (`.md`) ist deutsch. Bis zum Abschluss der
  [Umstellung](core-services/Englische_Codebasis_Plan.md) ist der Bestand noch gemischt; neuer Code auf `master` wird englisch geschrieben.
- Öffentliche Typen und Funktionen bekommen `///` mit dem Zweck, Felder `///<` mit Einheit und Bereich. `@param` und `@return` nur, wo der
  Name nicht reicht.
- Kommentare sagen **warum**, nicht was. Entscheide werden mit Kürzel genannt (`KQ18 a`, `S216`).

## 14. Tests

- **doctest** in drei Programmen: `UnitTests` (ein Baustein), `IntegrationTests` (Fenster, Dateien, GL, Engine), `ReferenceTests`
  (gerechnete Klänge gegen Bezugswerte).
- Testnamen englisch, beginnen mit Bereich und Kürzel: `"SPT-3 tempo map: ramp against the integration"`. Kein Komma, es trennt bei doctest
  zwei Filter.
- Kein `skip` und keine abgeschwächte Schwelle ohne Entscheid. Eine bekannte Abweichung steht mit Wert im Test.

## 15. Abweichungen von der Fassung von Communication Studio

| Punkt | Dort | Hier | Grund |
|---|---|---|---|
| Datei-Kopf | Banner mit `@author`, `@date` | `@file`, `@brief`, Text | 435 von 992 Dateien tragen `@author`, 985 `@file` und `@brief`; Git führt Autor und Datum |
| Zeilenlänge | 100 | 120 | Bestand |
| Konstanten | `UPPER_CASE`, `k` nur in einer Datei | `k` überall | 1457 gegen 52 |
| `[[nodiscard]]` | erwünscht | verlangt | 4033 im Bestand |
| Include-Reihenfolge | Qt vor Projekt | Projekt vor Qt | 290 von 305 Quelldateien |
| Tests | GoogleTest, geplant | doctest, drei Programme | Bestand |
| Neu | — | §11 Rechnen, §12 Texte und Formate, Bibliotheksgrenzen, Einheiten im Namen | Eigenheiten von LumiViz |

## 16. Siehe auch

- [Plan Englische Codebasis](core-services/Englische_Codebasis_Plan.md) und [Glossar](core-services/Englische_Codebasis_Glossar.md)
- [Bootstrap_Integration](core-services/Bootstrap_Integration.md) — Lebenszyklus und Verdrahtung
- Vorlagen aus CMakeCraft: `.externals/cmakecraft/<Version>/docs/de/autorenwerk/standards/`
