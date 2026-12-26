# LumiViz

[English](README.md) · **Deutsch**

**Audio-Visualizer und Loop-Studio für Windows — Qt 6 / OpenGL, C++20.**

LumiViz spielt Musik ab und rechnet dazu Bilder: klassische Visualisierungen
(Equalizer, Oszilloskop, Superscope, Waveform, Pulsing) und ein Knoten-basierter
Multieffekt-Host, der **AVS-** und **MilkDrop**-Presets importiert und
nachrechnet. Dazu kommen Shader-Knoten für **Shadertoy**-GLSL und das
**Interactive Shader Format (ISF)**, ein **Composer**, der Visuals und Songs
über der Zeit anordnet, eine **Karaoke-Ebene**, die den Songtext über
jedes Bild legt, und ein **Loop-Studio** mit Instrumenten, die ihren Ton aus
einem physikalischen Modell rechnen. Die Oberfläche gibt es auf Deutsch und
Englisch.

> **Status:** aktiv in Entwicklung, Einzelentwickler-Projekt. Fertige Binaries
> liegen unter [Releases](../../releases) für Windows x64; wer selbst bauen
> will, findet die Anleitung in [BUILDING.md](BUILDING.md).

---

## Wie das aussieht

**AVS-Presets**, in LumiViz gerechnet:

| | |
|:--:|:--:|
| ![Fractal Dreams](asset/img/screenshots/avs/fractal-dreams.png) | ![Flowers](asset/img/screenshots/avs/flowers.png) |
| ![Rings](asset/img/screenshots/avs/rings.png) | ![Wormhole](asset/img/screenshots/avs/wormhole.png) |

**MilkDrop-Presets**, dieselbe Anwendung:

| | |
|:--:|:--:|
| ![Rock The House](asset/img/screenshots/milkdrop/rock-the-house.png) | ![The Beauty and the Math](asset/img/screenshots/milkdrop/beauty-and-the-math.png) |
| ![Twisted](asset/img/screenshots/milkdrop/twisted.png) | ![Playaround](asset/img/screenshots/milkdrop/playaround.png) |

Alle acht sind Standbilder aus laufenden Presets — sie bewegen sich zur Musik,
und zwar buchstäblich: die Bilder entstanden zu einem echten Musikstück, nicht
zu einem Testton. Die gezeigten Presets liegen im Repository und werden beim
Bauen neben die Anwendung gelegt; du kannst sie also sofort selbst starten.

**Composer mit Karaoke-Ebene** — sechs Stellen aus einer Komposition von 23 Minuten:

| | |
|:--:|:--:|
| ![Komposition, Stelle 6:00](asset/img/screenshots/composer/glassworks.png) | ![Komposition, Stelle 7:20](asset/img/screenshots/composer/juggernaut.png) |
| ![Komposition, Stelle 8:45 — zwei Presets gemischt](asset/img/screenshots/composer/liquid-circuitry-cyberpunk-rain.png) | ![Komposition, Stelle 16:30](asset/img/screenshots/composer/stratospheric-turbulences.png) |
| ![Komposition, Stelle 19:30 — zwei Presets gemischt](asset/img/screenshots/composer/double-chase-gin-tonic.png) | ![Komposition, Stelle 1:00 — zwei Presets gemischt](asset/img/screenshots/composer/ghosts-frosty-caves.png) |

Hier laufen dreizehn Bild-Clips in vier Kanälen und sechs Songs in vier Audio-Kanälen;
wo sich Clips überlagern, mischt der Composer sie, und die Songs blenden
ineinander. Die Zeilen unten im Bild schreibt die Karaoke-Ebene: die laufende
Zeile des Songtexts, das gesungene Wort hervorgehoben, darunter die nächste.
**Diese sechs Bilder zeigen fremde Werke:** die MilkDrop-Presets stammen aus der
MilkDrop3-Sammlung (Autoren u. a. martin, cope, shifter, MilkDrop2077, Flexi),
die Musik und ihre Texte von den jeweiligen Künstlern. Weder Presets noch
Musik liegen im Repository — siehe [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

---

## Was es kann

**Audio.** Wiedergabe über [BASS](https://www.un4seen.com/) (MP3, FLAC, WAV u. a.),
Playlist mit M3U-Unterstützung, FFT- und Waveform-Analyse als Signalquelle für
alles Visuelle, Beat-Erkennung.

**Visualisierung.** Fünf eigenständige Visualizer plus ein **Multieffekt-Host**,
in dem sich Effekt-Knoten zu Ketten verschalten lassen — Renderer, Transformationen,
Puffer-Rückkopplung, Skript-Knoten. Skripte laufen in EEL-Schreibweise
(nach Lua übersetzt) oder direkt in Lua, in einer abgeschotteten Umgebung.

**Composer.** Eine Komposition (`.lvcomp`) ordnet Presets als Clips in
Bild-Kanälen und Songs in Audio-Kanälen über der Zeit an — wie das Arrangement
in einem Sequenzer. Clips überlagern sich mit wählbarer Mischart, jeder hat
Blenden und eine Pegelkurve (Curve Editor), die ganze Komposition ihre eigenen
Master-Zeilen für Bild, Ton und Karaoke; die Schleife kann Ende und Anfang
überlappen. Bearbeitet wird auf einer Zeitachse mit Zoom, Einrasten und Undo.

**Loop.** Ein Loop (`.lvloop`) ist ein kleines Arrangement in Takten: Drums,
Instrumente und Tonaufnahmen in Kanälen, mit Effekten, Tempo-Spur und
Spielweisen je Note. Mitgeliefert sind über 140 Instrumente und 15 Drum-Kits.
Sechsunddreißig der Instrumente **rechnen** ihren Ton Taste für Taste aus einem
physikalischen Modell — Flügel, Cembalo, Gitarre, Harfe, Marimba, Pauken,
Akkordeon, Trompete und andere. Dazu kommen ein Instrument-Creator,
Akkorde und Tabs, MIDI-Import und -Export und der Export als WAV. Ein Loop
läuft auch als Clip im Composer.

**Songtext und Karaoke.** LumiViz liest Songtexte mit Zeitmarken (`.lrc`, auch
Wort für Wort) und stellt sie den Presets als Knoten und in Skripten zur
Verfügung. Die **Karaoke-Ebene** legt den Text über jedes laufende Bild — auch
über eine Komposition — und ist selbst eine Effektkette, die sich als
Karaoke-Preset (`.lvkar`) speichern lässt.

**Oberfläche.** Andockbare Panels (Qt Advanced Docking System), frei belegbare
Hotkeys, Vollbildmodus, Screenshot-Ablage, gespeicherte Layouts. Die Sprache —
Deutsch oder Englisch — steht in den Einstellungen. Wird LumiViz mit
einem Preset oder einer Komposition als Datei gestartet und läuft schon, öffnet
das laufende LumiViz sie.

---

## Fremde Presets importieren

Das ist der Kern des Projekts: LumiViz spielt **Presets aus zwei Visualizern
der 2000er Jahre** ab, die es so nicht mehr gibt — und macht sie bearbeitbar.

### AVS (Winamp Advanced Visualization Studio)

Eine `.avs`-Datei ist ein Baum aus Effekten mit eingebetteten Formeln. LumiViz
liest den Container, übersetzt jeden Effekt in einen eigenen Knoten und die
EEL-Formeln nach Lua. Danach ist das Preset eine ganz normale LumiViz-Kette:
jeder Knoten einzeln abschaltbar, jeder Wert veränderbar, alles speicherbar.

**Abdeckung:** 44 eingebaute Effekte und 17 APEs (Erweiterungen). Die Treue
wird nicht geschätzt, sondern gemessen — gegen **AvsRef**, den originalen
Winamp-Renderer, der als Vergleichswerkzeug im Repository liegt. Bild gegen
Bild, Effekt für Effekt.

### MilkDrop

Eine `.milk`-Datei ist etwas ganz anderes: ein Gitter, das jedes Bild verzerrt,
plus Shader-Stufen für Warp und Composite. LumiViz rechnet das Gitter nach,
übersetzt die Preset-Shader von HLSL nach GLSL und führt sie aus.

**Gemessen gegen MilkdropRef**, dem originalen MilkDrop3-Kern — ebenfalls im
Repository.

### Shader

**Shadertoy**-GLSL läuft in einem eigenen Knoten, mit den Audiodaten an den
`iChannel`-Eingängen. **ISF**-Dateien (Interactive Shader Format) führt LumiViz
**unverändert** aus, inklusive Vertex-Stufe und Multipass — von 327 Dateien der
Vidvox-Bibliothek übersetzen und linken 321.

### Was mitgeliefert wird — und was nicht

Im Repository liegt eine **kleine Auswahl eigener Presets** (10 AVS, 22
MilkDrop), die beim Bauen neben die Anwendung kopiert wird. Damit hat LumiViz
sofort etwas zu zeigen.

**Fremde Preset-Sammlungen sind bewusst nicht dabei** — sie sind Werke ihrer
Autoren. LumiViz lädt sie aus jedem beliebigen Ordner; mitgeliefert werden sie
nicht. Begründung: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), Abschnitt
„Nicht enthaltene Inhalte".

---

## Eigene Presets bauen

Der Import ist nur der Einstieg — Ketten lassen sich auch von Grund auf bauen:
über 90 Knotentypen, Puffer-Rückkopplung, und in jedem Skriptfeld stehen die
Audiodaten zur Verfügung.

- **[Preset-Quickstart](projects/apps/LumiViz/docs/Preset_Quickstart.md)** —
  eine Seite, fünf Schritte zum ersten eigenen Visual
- **[Preset-Anleitung](projects/apps/LumiViz/docs/Preset_Anleitung.md)** —
  wie eine Kette denkt, die Knotentypen, Rückkopplung, Formeln, Fehlersuche
- **[Benutzerhandbuch](projects/apps/LumiViz/docs/Benutzerhandbuch.md)** —
  die vollständige Bedienung, auch von Composer und Loop

Alle drei sind deutsch und landen beim Bauen als `docs/` neben der Anwendung.

---

## Bauen

Kurzfassung für Windows:

```bash
git clone https://github.com/PatrikNeunteufel/LumiViz.git
```

Danach **BASS beschaffen** (proprietär, darf nicht mitgeliefert werden — Anleitung:
[`externals/bass/SETUP.md`](externals/bass/SETUP.md)), Lua einmal bauen, `QT_ROOT` setzen und:

```bash
cmake --preset windows-vs-x64-debug_dynamic
```

```bash
cmake --build --preset build-vs-x64-Debug
```

**Die vollständige Anleitung mit allen Voraussetzungen steht in
[BUILDING.md](BUILDING.md)** — bitte dort anfangen, der Build braucht drei
Vorbereitungsschritte.

---

## Aufbau des Repositorys

| Pfad | Inhalt |
|---|---|
| `projects/apps/LumiViz/` | die Anwendung — `audio/`, `visualizers/`, `composer/`, `loop/`, `UI/`, `services/`, `scripting/` |
| `projects/libs/` | wiederverwendbare Bibliotheken: Import (`EelTranspiler`, `HlslTranspiler`, `AvsParser`, `MilkParser`), gerechnete Instrumente (`InstrumentCore`, `InstrumentModels`, `InstrumentBody`, `InstrumentMeasure`), `AudioCore`, `BasicLogger` |
| `projects/exec/` | Programme ohne die App: `AvsStandalone`, `MilkdropStandalone` (Presets ansehen und prüfen), Werkzeuge für Instrumente |
| `projects/apps/LumiViz/docs/` | Architektur- und Anwenderdokumentation, Einstieg: [`docs/INDEX.md`](projects/apps/LumiViz/docs/INDEX.md) |
| `tools/AvsRef`, `tools/MilkdropRef` | Referenz-Renderer der Originale, dienen als Vergleichsmaßstab der Kalibrierung |
| `.sichttest/`, `asset/sichttest/` | Projektdatei und festes Material (Vorlagen, Presets, Testsignale) für die Sichttests |
| `asset/` | eigene Presets, Effektketten, Shader, Instrumente, Loops und Kalibrier-Material |
| `externals/` | mitgelieferte Fremdbibliotheken (doctest, glad, miniz, pocketfft, signalsmith-stretch, Eigen, Spectra, CDT) |
| `Solution.json` | Beschreibung der Solution: Targets, Abhängigkeiten, Externals |

Code, Kommentare und Commit-Messages sind englisch, die Dokumentation unter `docs/` ist deutsch.

Das Build-System ist ausgelagert:
**[CMakeCraft](https://github.com/PatrikNeunteufel/CMakeCraft)** — ein
JSON-gesteuerter CMake-Aufbau, der beim Konfigurieren automatisch in der in
`cmakecraft.pin` festgelegten Version geholt wird.

## Tests

```bash
ctest --preset ctest-vs-x64-Testing -R "UnitTests|IntegrationTests"
```

Über 2200 doctest-Fälle in drei Programmen: Unit-Tests, Integrationstests und Referenztests (gerechnete Klänge
gegen Bezugswerte; lang, laufen gezielt). Voraussetzung: Konfiguration mit dem Testing-Preset
(siehe [BUILDING.md](BUILDING.md)). Einige Fälle öffnen ein Fenster oder spielen
ein paar Sekunden sehr leisen Ton.

Was sich nur ansehen und anhören lässt, prüfen **Sichttests**: Listen von
Prüfpunkten, die das Werkzeug
[Sichttest](https://github.com/PatrikNeunteufel/SichtTest_Helper) anzeigt. Mit
`LumiViz.exe --testing` verbindet sich LumiViz mit ihm, und der Tester stellt den
Ausgangszustand eines Abschnitts selbst her (Vorlage laden, Composer einschalten,
Panels zeigen). Beschrieben für Entwickler in
[Sichttest_Steuerung.md](projects/apps/LumiViz/docs/Sichttest_Steuerung.md).

---

## Lizenz

LumiViz steht wahlweise unter **MIT** ([LICENSE-MIT](LICENSE-MIT)) oder
**Apache-2.0** ([LICENSE-APACHE](LICENSE-APACHE)) — such dir aus, was besser passt.

Das gilt für den LumiViz-eigenen Code. Die Anwendung nutzt und portiert
Fremdkomponenten mit eigenen Bedingungen — darunter das **proprietäre BASS**,
das für nicht-kommerzielle Nutzung kostenlos ist, für kommerzielle Nutzung aber
eine Lizenz von un4seen erfordert. Vollständige Aufstellung:
**[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)**.

Sofern du nicht ausdrücklich etwas anderes erklärst, gilt jeder Beitrag, den du
zur Aufnahme einreichst, als unter denselben beiden Lizenzen stehend.
