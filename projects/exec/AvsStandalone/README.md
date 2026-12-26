# AvsStandalone — der LumiViz-AVS-Renderpfad ohne App

**Zweck:** Treibt den echten `MultiEffectVisualizer` (`loadAvsFile` →
übersetzte Chain) in einem eigenen GL-3.3-Fenster, ohne Docking, Panels oder
Render-Thread (Session 43). Er ist unsere Seite jedes AVS-Referenzvergleichs;
die Gegenseite ist [`tools/AvsRef`](../../../tools/AvsRef/README.md) (der
originale vis_avs-Kern). Beide binden dasselbe synthetische Audio ein
(`projects/exec/common/SynthAudio.hpp`).

**Exe (Release-clang, wie die Harnesse sie erwarten):**
`out/build/windows-ninja-release-clang/exec/AvsStandalone/bin/Release/AvsStandalone.exe`

Welches Werkzeug wofür, und welche Fallen es gibt: `projects/apps/LumiViz/docs/Werkzeug_Wegleitung.md`.
Die Mess-Skripte, die diese Exe aufrufen: [`asset/calibration/avs/README.md`](../../../asset/calibration/avs/README.md).

## Aufruf

```bash
AvsStandalone [preset.avs|ordner] [--auto] [--frames N] [--out DIR] [--size WxH] [Optionen]
```

Ohne Preset nimmt er den Referenz-Korpus (`../ref-2026-08-07/vis_avs/avs/vis_avs/presets`,
vom Exe-Pfad aufwärts gesucht), fehlt der, die Beispiele in `asset/examples`. Ein Ordner liefert alle `.avs`, `.lvfx`,
`.lvfx2` und `.milk` darin (nach Namen sortiert); die Endung entscheidet den
Ladeweg (`.lvfx*` = eingefrorene Chain, `.milk` = MilkDrop-Knoten im Host wie
in der App). `--help` listet alle Optionen mit Kurztext.

**Interaktiv** (ohne `--auto`): ←/→ Preset wechseln · R neu laden ·
S Screenshot · Esc beenden.

**Fenster sichtbar lassen:** Der Stapellauf braucht ein sichtbares Fenster
(Merkregel S44) — die Harnesse lassen es kurz aufblitzen. Mit
`LUMIVIZ_REF_SCREEN` (unten) blitzt es immer auf demselben Monitor.

## Startmenü

`Start_AvsStandalone.bat` neben der Exe fragt nach Presets, Laufart, Audio und Fenstergröße, zeigt den fertigen Aufruf und startet ihn. Enter nimmt
jeweils die erste Wahl. Bilder eines Stapellaufs landen im Ordner `screenshots` neben der Exe. Der Build legt die `.bat` und diese Anleitung
(als `AvsStandalone.md`) dort ab; geändert wird beides nur unter `projects/exec/AvsStandalone/`.

## Varianten

| Ziel | Aufruf |
|---|---|
| Beispiele ansehen, wenn `ref` fehlt | `AvsStandalone` |
| Einen Ordner ansehen | `AvsStandalone asset/effectchain/shadertoys` |
| Klassisches Preset im großen Fenster | `AvsStandalone datei.avs --size 1920x1080 --render-scale 2` |
| Mit eigener Musik | `AvsStandalone datei.avs --audio-file lied.mp3 --audio-start 30 --audio-gain 3` |
| Alle Presets eines Ordners als Bild | `AvsStandalone ordner --auto --frames 120 --out bilder` |
| Jedes 30. Bild speichern | `AvsStandalone datei.avs --auto --frames 300 --save-every 30 --out bilder` |
| Vergleich mit AvsRef | `AvsStandalone datei.avs --auto --beat-period 30 --audio-pattern music` |
| Übersetzte Kette als JSON | `AvsStandalone datei.avs --auto --frames 1 --dump` |

## Argumente

### Lauf und Ausgabe

| Argument | Vorgabe | Wirkung |
|---|---|---|
| `preset` | Referenz-Korpus, sonst `asset/examples` | eine Datei oder ein Ordner (s. oben) |
| `--auto` | aus | Stapel: jedes Preset N Frames, Screenshot `<datei_mit_unterstrich>_auto.png` + Pixel-Statistik + Import-Report, dann Ende. Exit 1, wenn ein Preset nicht lädt |
| `--frames N` | 120 | Frames je Preset (`--auto`) |
| `--out DIR` | `%TEMP%/lumiviz_avs_standalone` | Screenshot-Verzeichnis |
| `--size WxH` | 800x600 | Fenstergröße. **Logische** Pixel: ohne `QT_ENABLE_HIGHDPI_SCALING=0` rendert das Werkzeug auf einem skalierten Monitor größer (150 % → 480×360 für 320x240). Die Harnesse setzen die Variable |
| `--save-every M` | 0 | im `--auto`-Lauf zusätzlich jeden M-ten Frame speichern (`…_f<NNNN>.png`, Zählung wie AvsRef) |
| `--dump` | aus | übersetzte Chain nach dem Laden als JSON ausgeben (Quelle der `.lvfx`-Zwillinge) |
| `--render-scale N` | 1 | Divisor des Import-Render-Scale-Knotens — Gegenstück zur App-Einstellung `import/avsRenderScaleDivisor` (S73); klassische Presets brauchen 2 oder 4, sonst zerfällt das Bild bei großen Fenstern |
| `--edit-after DATEI` | — | nach der halben Lauflänge die Parameter aus DATEI übernehmen, ohne Runtime-Reset (bildet einen Panel-Edit nach, S55); Struktur muss gleich sein |

### Beat und Audio

| Argument | Vorgabe | Wirkung |
|---|---|---|
| `--beat-period N` | 0 = Detektor | deterministischer Beat alle N Frames — Gegenstück zu AvsRef `--beat-period` |
| `--audio-pattern classic\|music` | `classic` | synthetisches Signal; **beide** Muster erzeugt AvsRef identisch. Im Muster `music` kommt der Beat aus der Beat-Spur der Vorlage (sofern kein `--beat-period`) |
| `--stereo-spectrum` | aus | linken/rechten Spektrumkanal verschieden füllen (für Kanalfelder, S55). **Kein Gegenstück in AvsRef** |
| `--audio-file PFAD` | — | echte Musik. **Nur für Augenschein — jeder Referenzvergleich damit ist wertlos** (AvsRef erzeugt sein Audio selbst; `compare_avsref.py` sperrt den Schalter) |
| `--audio-start SEK` | 0 | Startversatz in der Datei |
| `--audio-gain F` | 1 | Faktor auf Wellenform und Spektrum der Datei |
| `--audio-mute` | aus | Datei nicht hörbar ausgeben (im `--auto`-Lauf ohnehin) |
| `--audio-profile-write DATEI` | — | aus `--audio-file` ein Musik-Profil als C++-Kopf schreiben (Ziel `projects/exec/common/MusicProfile.hpp`), dann Ende — kein Fenster |
| `--audio-profile-duration SEK` | 20 | Länge des Ausschnitts dafür (auf ganze Schläge gerundet) |

Für Referenzvergleiche taugen nur `--audio-pattern` und `--beat-period`: Nur
sie haben ein Gegenstück in AvsRef.

### Messläufe Kamera/Video (S71)

| Argument | Vorgabe | Wirkung |
|---|---|---|
| `--camera-allow` | aus | Kamera für diesen Lauf freigeben (nur Messläufe; ohne bleibt der Standalone gerätefrei) |
| `--feed-teardown-measure` | aus | Dauer von `LiveVideoFeed::shutDown()` ausgeben |

**Nicht vorhanden:** `--no-ape`. Die Methode `setNoApe()` und die Ausgabe
„--no-ape: … APE-Knoten abgeschaltet" stehen im Code, der Schalter ist aber
nicht im Parser registriert — ein Aufruf mit `--no-ape` bricht mit „Unknown
option" ab (Stand S81).

## Umgebungsvariablen

| Variable | Wirkung |
|---|---|
| `LUMIVIZ_REF_SCREEN` | Fenster auf einen **festen Monitor** (S81): `DISPLAY2` (Gerätename, bevorzugt) oder Index `1` (0-basiert). Oben links im Arbeitsbereich; Log `[Standalone] Bildschirm DISPLAY2 (…)`. Unbekannter Wert → Warnung mit Monitorliste, Standardort. Derselbe Wert wie bei MilkdropRef/MilkdropStandalone; Bestimmung des Monitors in [`tools/MilkdropRef/README.md`](../../../tools/MilkdropRef/README.md) |
| `QT_ENABLE_HIGHDPI_SCALING=0` | liest Qt, nicht das Werkzeug: logische = physische Pixel. Anders als der MilkdropStandalone setzt AvsStandalone sie **nicht** selbst — `compare_avsref.py` tut es für seine Läufe |
| `LUMIVIZ_MEDIA_THREAD=1` | Medien-Pipeline des Video-/Kamera-Feeds auf eigenem Thread (Vorgabe: Main-Thread; Befund S71) |
| `LUMIVIZ_MILKDROP_*` | gelten für `.milk`-Presets (derselbe `MilkdropVisualizer`), Tabelle in [`projects/exec/MilkdropStandalone/README.md`](../MilkdropStandalone/README.md). Achtung: AvsStandalone setzt `LUMIVIZ_MILKDROP_NOSEED` **nicht** selbst — `.milk` läuft hier mit App-Saat |
